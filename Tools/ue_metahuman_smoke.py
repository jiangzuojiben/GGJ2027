"""Exercise the registered MetaHuman MCP tools on one disposable GGJ2027 character."""
from datetime import datetime
import json
from uuid import uuid4

from ue_checks import METAHUMAN, MH_TOOLS, check_metahuman, require
from ue_mcp import EDITOR, PYTHON, OUT, Unreal, value

TARGETS = {
    "skin_tone": {"lightness": 0.48, "redness": 0.68},
    "eye_color": {"temperature": 0.8, "brightness": 0.6},
    "body_shape": {"masculine_feminine": 0.3, "fat": 0.4, "muscularity": 0.6, "height_cm": 175.0},
}


def exercise(c, report):
    def python(content):
        return value(c.call(PYTHON, "execute_python", script={"content": content}))["returnValue"]

    require(not value(c.call(EDITOR, "IsPIERunning"))["returnValue"], "PIE active")
    require(not value(c.call(EDITOR, "GetOpenAssets"))["returnValue"], "Asset editors open")
    c.call(PYTHON, "read_me")
    if reason := check_metahuman(c, report):
        raise RuntimeError(reason)
    for symbol in ("EditorLoadingAndSavingUtils.get_dirty_content_packages",
                   "EditorLoadingAndSavingUtils.get_dirty_map_packages",
                   "EditorAssetLibrary.does_asset_exist", "EditorAssetLibrary.delete_asset",
                   "EditorAssetLibrary.list_assets"):
        c.call(PYTHON, "get_symbol", name=symbol)
    dirty = ("e = unreal.EditorLoadingAndSavingUtils\n"
             "[x.get_name() for x in e.get_dirty_content_packages()+e.get_dirty_map_packages()]")
    require(json.loads(python(dirty)) == [], "Unsaved content or map present")
    textures = python("len(unreal.EditorAssetLibrary.list_assets('/MetaHumanCharacter/Optional/BodyTextures', recursive=False, include_folder=False))")
    report["body_textures"] = int(textures)
    require(report["body_textures"] > 0, "MetaHuman body textures not mounted")
    detail = value(c.meta("describe_tools", tool_names=[METAHUMAN + "." + t for t in sorted(MH_TOOLS)]))["tools"]
    require(all(METAHUMAN + "." + t in detail for t in MH_TOOLS), "Incomplete tool descriptions")

    def call(name, **args):
        print("Calling", name, flush=True)
        response = value(c.call(METAHUMAN, name, **args))
        report["calls"].append(name)
        return response.get("returnValue") if isinstance(response, dict) else response

    def read(session):
        return {key: call("get_" + key, session=session) for key in TARGETS}

    path = "/Game/MH_AgentCheck_" + uuid4().hex
    report.update(temporary_asset=path, calls=[], requested=TARGETS)
    exists = f"unreal.EditorAssetLibrary.does_asset_exist('{path}')"
    require(str(python(exists)).lower() == "false", "Temporary name already in use")
    report["created"] = call("create", asset_path=path)
    try:
        require(str(python(exists)).lower() == "true", "Character not found after create")
        report["class"] = python(f"unreal.load_object(None, '{path}').get_class().get_name()")
        require(report["class"] == "MetaHumanCharacter", "Unexpected asset type")
        session = call("begin_edit", object_path=path)
        try:
            report["before"] = read(session)
            for key, fields in TARGETS.items():
                call("set_" + key, session=session, **{key: fields})
            report["after"] = read(session)
        finally:
            call("end_edit", session=session)
        session = call("begin_edit", object_path=path)
        try:
            report["reopened"] = read(session)
        finally:
            call("end_edit", session=session)
        require(set(report["calls"]) == MH_TOOLS, "Some tools were not called")
        for stage in ("after", "reopened"):
            for key, fields in TARGETS.items():
                for field, expected in fields.items():
                    actual = report[stage][key][field]
                    tolerance = 0.5 if field == "height_cm" else 0.05 if key == "body_shape" else 0.005
                    require(abs(actual - expected) <= tolerance, f"{stage} {field}: {actual} vs {expected}")
    finally:
        if str(python(exists)).lower() == "true":
            python(f"unreal.EditorAssetLibrary.delete_asset('{path}')")
        report["removed"] = str(python(exists)).lower() == "false"
        require(report["removed"], f"Cleanup failed: {path}")
        report["dirty_after"] = json.loads(python(dirty))
    require(not report["dirty_after"], "Unexpected dirty packages")


def main():
    folder = OUT / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder.mkdir(parents=True)
    output = folder / "MetaHuman.json"
    print(output, flush=True)
    report = {"passed": False}
    try:
        c = Unreal()
        report.update(project=c.instance["projectFile"], engine=c.instance["engineVersion"],
                      editor_pid=c.instance["processId"], port=c.url.port)
        exercise(c, report)
        report["passed"] = True
    except Exception as exc:
        report["error"] = repr(exc)
        raise
    finally:
        output.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
        print("PASS" if report["passed"] else "FAIL", output)


if __name__ == "__main__":
    main()
