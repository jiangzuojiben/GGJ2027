"""Validate a character FBX batch, then run the UE editor importer through project-bound MCP."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from ue_mcp import EDITOR, OUT, PYTHON, SKILLS, Unreal, value


def require(ok, message):
    if not ok:
        raise ValueError(message)


def vector(v):
    require(isinstance(v, list) and len(v) == 3 and all(
        type(x) in (int, float) and math.isfinite(x) for x in v), f"Bad XYZ vector: {v}")


def manifest(path):
    base = path.resolve().parent
    data = json.loads(path.read_text("utf-8-sig"))

    def source(item, key, extensions):
        file = (base / item[key]).resolve(strict=True)
        require(file.is_relative_to(base) and file.suffix.lower() in extensions
                and file.is_file() and file.stat().st_size, f"Invalid input: {file}")
        item[key] = file.as_posix()
        with file.open("rb") as stream:
            item[key + "_sha256"] = hashlib.file_digest(stream, "sha256").hexdigest()

    require(set(data["meshes"]) == {"Hero", "Enemy", "Axe", "Shield"}, "Four mesh roles required")
    for role, mesh in data["meshes"].items():
        source(mesh, "file", {".fbx"})
        source(mesh, "color", {".png", ".tga"})
        require(mesh["kind"] in ("skeletal", "static") and
                (mesh["kind"] == "skeletal" or role in ("Axe", "Shield")), f"Invalid mesh kind: {role}")
        vector(mesh["rotation"])
        require(math.isfinite(mesh["scale"]) and mesh["scale"] > 0, f"Invalid scale: {role}")
        if role in ("Axe", "Shield"):
            socket = mesh["socket"]
            require(socket["bone"].strip(), f"Missing bone: {role}")
            vector(socket["offset"])
            vector(socket["rotation"])

    names, hashes = set(), set()
    for clip in data["clips"]:
        name = clip["name"]
        require(re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,80}", name) and name.lower() not in names,
                f"Invalid or duplicate clip: {name}")
        names.add(name.lower())
        require(clip["group"] in ("Combat", "Locomotion") and type(clip["root_motion"]) is bool,
                f"Missing group or root motion policy: {name}")
        source(clip, "file", {".fbx"})
        require(clip["file_sha256"] not in hashes, f"Duplicate FBX content: {name}")
        hashes.add(clip["file_sha256"])
        vector(clip["delta_cm"])
        require(math.isfinite(clip["tolerance_cm"]) and clip["tolerance_cm"] >= 0,
                f"Invalid root tolerance: {name}")
    combat = sum(c["group"] == "Combat" for c in data["clips"])
    require(20 <= combat < len(data["clips"]), "Need 20+ combat clips and locomotion")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    args = parser.add_mutually_exclusive_group(required=True)
    args.add_argument("--check", type=Path)
    args.add_argument("--import-batch", type=Path)
    args.add_argument("--smoke", action="store_true")
    args.add_argument("--inspect", action="store_true")
    opts = parser.parse_args()
    batch = manifest(opts.check or opts.import_batch) if opts.check or opts.import_batch else None
    if opts.check:
        print(f"Validated four mesh inputs and {len(batch['clips'])} unique clip files")
        return

    client = Unreal()
    require(client.url.port == 8028 and client.instance["engineVersion"].startswith("5.9."), "Expected UE 5.9 on 8028")
    groups = [EDITOR, SKILLS, PYTHON]
    registered = value(client.meta("list_toolsets"))
    require(all(g in registered for g in groups), "Editor tools unavailable")
    client.meta("describe_toolsets", toolset_names=groups)
    names = [EDITOR + ".IsPIERunning", SKILLS + ".ListSkills", PYTHON + ".read_me", PYTHON + ".execute_python"]
    tools = value(client.meta("describe_tools", tool_names=names))
    require(not tools.get("errors"), tools.get("errors"))
    require(not value(client.call(EDITOR, "IsPIERunning"))["returnValue"], "PIE active")
    client.call(SKILLS, "ListSkills")
    client.call(PYTHON, "read_me")
    mode = "smoke" if opts.smoke else "inspect" if opts.inspect else "import"
    OUT.mkdir(parents=True, exist_ok=True)
    report = OUT / f"E01T3-{mode}.json"
    params = dict(mode=mode, batch=batch, output=report.as_posix())
    script = (HERE / "editor.py").read_text("utf-8") + f"\nawait run(**{params!r})"
    response = value(client.call(PYTHON, "execute_python", script={"content": script}))
    require(response.get("returnValue") == "done", str(response)[:2000])
    print(report)
    result = json.loads(report.read_text("utf-8"))
    if not result["success"]:
        raise SystemExit(result.get("error", "Import check failed").strip().splitlines()[-1])
    print(f"{mode}: {len(result['assets'])} assets, {len(result['missing_game_packages'])} missing game packages")


if __name__ == "__main__":
    main()
