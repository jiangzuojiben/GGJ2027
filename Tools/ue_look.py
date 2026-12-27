"""Run the two fixed Agent Look views inside an isolated PIE session."""
from datetime import datetime
from pathlib import Path
import json
import time
import shutil

from ue_mcp import EDITOR, OUT, PYTHON, ROOT, Unreal, value


def run(client, folder, report):
    def running():
        return value(when_ready("IsPIERunning"))["returnValue"]

    def when_ready(tool):
        # The editor explicitly declines calls while it is compiling shaders.
        deadline = time.monotonic() + 180
        while True:
            try:
                return client.call(EDITOR, tool)
            except RuntimeError as exc:
                if "Not run: the Unreal Editor is running a slow task" not in str(exc) or time.monotonic() >= deadline:
                    raise
                time.sleep(5)

    if running():
        raise RuntimeError("Existing PIE session left intact")
    plan = json.loads((ROOT / "Tools/AgentLook.json").read_text(encoding="utf8"))
    if plan.get("exit") or plan.get("capture") != "engine" or not plan["views"]:
        raise ValueError("Use engine captures with exit disabled")
    for index, view in enumerate(plan["views"], 1):
        view["name"] = f"GGJ_{folder.name}_{index}"
    source = folder / "views.json"
    source.write_text(json.dumps(plan, indent=2), encoding="utf8")
    client.call(PYTHON, "read_me")
    for name in ["Paths.screen_shot_dir", "Paths.convert_relative_path_to_full"]:
        client.call(PYTHON, "get_symbol", name=name)
    result = value(client.call(PYTHON, "execute_python", script={
        "content": "unreal.Paths.convert_relative_path_to_full(unreal.Paths.screen_shot_dir())"
    }))
    screenshots = Path(result["returnValue"])
    report["images"] = []
    client.call(EDITOR, "StartPIE")
    try:
        time.sleep(1)
        if not running():
            raise RuntimeError("No PIE world")
        report["pawns"] = value(client.meta("debugview_find_actors", Select={"class": "Pawn"}))
        report["views"] = value(client.meta("debugview_list_views"))
        command = 'Look.Run "' + source.as_posix() + '"'
        client.meta("RunConsoleCommand", command=command)
        deadline = time.monotonic() + 240
        for view in plan["views"]:
            png = screenshots / (view["name"] + ".png")
            while time.monotonic() < deadline:
                if png.exists() and png.stat().st_size > 64:
                    with png.open("rb") as stream:
                        stream.seek(-8, 2)
                        if stream.read(4) == b"IEND":
                            break
                time.sleep(0.25)
            else:
                raise TimeoutError(f"Missing Agent Look capture: {png}")
            shutil.copy2(png, folder / png.name)
            report["images"].append(png.name)
    finally:
        if running():
            when_ready("StopPIE")
        report["stopped"] = not running()
        if not report["stopped"]:
            raise RuntimeError("PIE did not stop")


if __name__ == "__main__":
    folder = OUT / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder.mkdir(parents=True)
    data = {"passed": False}
    try:
        client = Unreal()
        data["project"] = client.instance["projectFile"]
        run(client, folder, data)
        data["passed"] = True
    except Exception as exc:
        data["error"] = repr(exc)
        raise
    finally:
        (folder / "Look.json").write_text(json.dumps(data, indent=2), encoding="utf8")
        print(folder, data)
