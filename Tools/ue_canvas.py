"""Query local UE + Canvas without exposing keys or submitting any provider job."""
import json
from ue_mcp import Unreal, OUT, value

c = Unreal()
bridge = "UnrealCanvasBridge"
tools = value(c.meta("describe_toolsets", toolset_names=[bridge]))["toolsets"]
if bridge not in tools or not tools[bridge]["tools"]:
    raise SystemExit("Open Tools > Unreal Canvas and run UnrealCanvas.RefreshToolset in UE.")

def canvas(tool, **params):
    result = json.loads(value(c.call(bridge, tool, **params))["text"])
    if isinstance(result, dict) and result.get("ok") is False:
        raise RuntimeError(f"Canvas {tool} failed")
    return result

extension = canvas("get_extension_status", id="ggj.meshy")
models = canvas("list_models", category="mesh-generator")
eligible = sorted(m["modelId"] for m in models if m.get("modelId", "").startswith("ggj.meshy."))
report = {
    "project": c.instance["projectFile"], "port": c.url.port,
    "canvas_tools": len(tools[bridge]["tools"]),
    "bridge_ready": value(c.meta("GetStatus"))["ready"],
    "extension": extension["status"], "problems": extension["problems"],
    "not_loaded": extension["models"]["notLoaded"],
    "eligible_meshy_models": eligible,
    "generation_tested": False,
}
OUT.mkdir(parents=True, exist_ok=True)
text = json.dumps(report, ensure_ascii=False, indent=2)
(OUT / "Canvas.json").write_text(text, encoding="utf-8")
print(text)
if not report["bridge_ready"] or extension["status"] != "live" or extension["problems"] or report["not_loaded"]:
    raise SystemExit("Inspect the extension in Unreal Canvas.")
if not {"ggj.meshy.image", "ggj.meshy.text"}.issubset(eligible):
    raise SystemExit("Check Settings > Providers > Meshy Direct and Model Catalog approval in Canvas.")
