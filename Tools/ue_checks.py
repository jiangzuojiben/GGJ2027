"""Verify UE tools against GGJ2027 and optionally play the current map."""
import argparse
import base64
import json
from datetime import datetime
from pathlib import Path
import struct
import time

from ue_mcp import EDITOR, OUT, PYTHON, ROOT, SKILLS, TESTS, Unreal, value

CAPTURE = "SceneCaptureToolset.SceneCaptureToolset"
METAHUMAN = "metahuman_toolset.metahuman.MetaHumanToolset"
MH_TOOLS = {"create", "begin_edit", "end_edit", "get_skin_tone", "set_skin_tone",
            "get_eye_color", "set_eye_color", "get_body_shape", "set_body_shape"}
FAB = "FabToolset.FabToolset"
FAB_TOOLS = {"SearchFabListings", "SearchFabSellers", "GetFabListingDetails",
             "SearchFabMyLibrary", "InstallFabListing", "FabSignIn"}


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def check_metahuman(c, report):
    registered = value(c.meta("list_toolsets"))
    report["metahuman_generator"] = METAHUMAN in registered
    available = value(c.call(PYTHON, "execute_python", script={
        "content": "unreal.MetaHumanGeneratorSubsystemWrapper.is_optional_content_installed()"
    }))["returnValue"]
    report["metahuman_core_data"] = str(available).lower() == "true"
    names = set()
    if report["metahuman_generator"]:
        groups = value(c.meta("describe_toolsets", toolset_names=[METAHUMAN]))["toolsets"]
        names = {tool["name"].split(".")[-1] for tool in groups[METAHUMAN]["tools"]}
    report["metahuman_tools"] = sorted(names)
    report["metahuman_missing_tools"] = sorted(MH_TOOLS - names)
    if not report["metahuman_core_data"]:
        return "Install MetaHuman Creator Core Data for this UE version and restart the editor."
    if not report["metahuman_generator"]:
        return "MetaHuman Generator not registered. Restart the editor and check the plugin log."
    if MH_TOOLS - names:
        return "Missing MetaHuman tools: " + ", ".join(report["metahuman_missing_tools"])


def check_fab(c, report, *, live=False, require_sign_in=False):
    registered = value(c.meta("list_toolsets"))
    report["fab_toolset"] = FAB in registered
    names = set()
    if report["fab_toolset"]:
        groups = value(c.meta("describe_toolsets", toolset_names=[FAB]))["toolsets"]
        names = {tool["name"].split(".")[-1] for tool in groups[FAB]["tools"]}
    report["fab_tools"] = sorted(names)
    report["fab_missing_tools"] = sorted(FAB_TOOLS - names)
    if not report["fab_toolset"]:
        return "FabToolset not registered. Check that the Fab and ToolsetRegistry plugins are loaded."
    if FAB_TOOLS - names:
        return "Missing Fab tools: " + ", ".join(report["fab_missing_tools"])
    if not live:
        return None

    listings_raw = value(c.call(FAB, "SearchFabListings", Keywords="rock", bFreeOnly=True, Count=1))["returnValue"]
    listings = json.loads(listings_raw)
    listing_items = listings.get("results") or []
    report["fab_catalog_ok"] = bool(listing_items and listing_items[0].get("listingId") and listing_items[0].get("fabUrl"))
    if listing_items:
        first = listing_items[0]
        report["fab_sample_listing"] = {
            "listingId": first.get("listingId"),
            "title": first.get("title"),
            "fabUrl": first.get("fabUrl"),
        }
    if not report["fab_catalog_ok"]:
        return "Fab catalog search returned no valid listings."

    sellers_raw = value(c.call(FAB, "SearchFabSellers", SellerName="Quixel", Count=1))["returnValue"]
    sellers = json.loads(sellers_raw)
    seller_items = sellers.get("results") or []
    report["fab_sellers_ok"] = bool(seller_items and seller_items[0].get("sellerId"))
    if seller_items:
        first_seller = seller_items[0]
        report["fab_sample_seller"] = {
            "sellerId": first_seller.get("sellerId"),
            "sellerName": first_seller.get("sellerName"),
            "profileUrl": first_seller.get("profileUrl"),
        }
    if not report["fab_sellers_ok"]:
        return "Fab seller search returned no valid sellers."

    try:
        lib_raw = value(c.call(FAB, "SearchFabMyLibrary", Count=1))["returnValue"]
        lib = json.loads(lib_raw)
        report["fab_signed_in"] = True
        report["fab_library_sample_count"] = len(lib.get("results") or [])
    except Exception as exc:
        msg = str(exc)
        report["fab_signed_in"] = False
        if "Not signed in to Fab" in msg:
            report["fab_sign_in_hint"] = "Sign in via FabToolset.FabToolset.FabSignIn, UE console Fab.Login, or the Fab tab."
            if require_sign_in:
                return "Not signed in to Fab. Sign in via FabSignIn, Fab.Login, or the Fab tab and re-run."
        else:
            report["fab_library_error"] = msg[:500]
            return f"Fab library check failed: {msg[:300]}"

    c.call(TESTS, "DiscoverTests")
    fab_tests = sorted(
        set(value(c.call(TESTS, "ListTests", nameFilter="Fab."))["returnValue"]["tests"])
        | set(value(c.call(TESTS, "ListTests", nameFilter="FabToolset."))["returnValue"]["tests"])
    )
    if not fab_tests:
        return "No Fab or FabToolset automation tests discovered."
    run = value(c.call(TESTS, "RunTests", testNames=fab_tests))["returnValue"]
    report["fab_automation"] = {
        "passed": run["passed"],
        "failed": run["failed"],
        "skipped": run["skipped"],
        "total": run["total"],
        "duration": run["duration"],
    }
    if run["failed"] or run["passed"] != run["total"]:
        return f"Fab automation tests failed: {run['passed']}/{run['total']} passed, {run['failed']} failed."
    return None


def check(c, report):
    def result(group, tool, **args):
        return value(c.call(group, tool, **args))["returnValue"]

    require(not result(EDITOR, "IsPIERunning"), "Existing PIE session left intact")
    skills = result(SKILLS, "ListSkills")
    report["skills_available"] = len(skills)
    chosen = []
    for key in ("Skill_PCGGraphGeneration", "BlueprintBasicsSkill", "/Skills/Project/ggj-project"):
        chosen.append(next(p for p in skills if key in p))
    loaded = result(SKILLS, "GetSkills", skillPaths=chosen)
    report["skills_read"] = {key: len(loaded[key]["instructions"]) for key in chosen}
    require(all(report["skills_read"].values()), "Missing skill instructions")

    result(PYTHON, "read_me")
    result(PYTHON, "search_symbols", pattern="get_project_file_path")
    result(PYTHON, "get_symbol", name="Paths.get_project_file_path")
    result(PYTHON, "get_symbol", name="Paths.convert_relative_path_to_full")
    project = result(PYTHON, "execute_python", script={
        "content": "unreal.Paths.convert_relative_path_to_full(unreal.Paths.get_project_file_path())"
    })
    require(Path(project).resolve() == ROOT / "GGJ2027.uproject", "Python project mismatch")
    report["python_project"] = project
    report["pcg_native_nodes"] = len(result("PCGToolset.PCGToolset", "ListNativeNodes"))
    result(PYTHON, "get_symbol", name="EditorAssetLibrary.list_assets")
    report["pcg_primitives"] = int(result(PYTHON, "execute_python", script={
        "content": "len(unreal.EditorAssetLibrary.list_assets('/PCGPrimitives', recursive=True, include_folder=False))"
    }))
    require(report["pcg_primitives"] > 0, "PCG Primitives content not mounted")
    hits = result("KnowledgeBaseToolset.KnowledgeBaseTools", "QueryKnowledgeBase",
                  alias="GGJ2027", text="GGJ2027", tags=[], limit=5)
    report["knowledge_docs"] = [h["id"] for h in hits]
    require(hits, "Docs not indexed by KnowledgeBase")
    tools = c.rpc("tools/list", {})["tools"]
    report["debugview_tools"] = [t["name"] for t in tools if t["name"].startswith("debugview_")]
    require("debugview_find_actors" in report["debugview_tools"], "Live Debug View MCP unavailable")
    geometry = "geometry_toolset.geometry_ops.GeometryTools"
    groups = value(c.meta("describe_toolsets", toolset_names=[geometry]))["toolsets"]
    report["geometry_tools"] = len(groups[geometry]["tools"])
    require(report["geometry_tools"], "Geometry tools unavailable")
    if warning := check_metahuman(c, report):
        print(warning)
    if fab_error := check_fab(c, report, live=False):
        raise RuntimeError(fab_error)
    graphs = result("BlueprintToolsets.BlueprintToolset", "ListGraphs",
                    blueprint="/Engine/EngineSky/BP_Sky_Sphere.BP_Sky_Sphere")
    report["sky_graphs"] = [g["refPath"].split(":")[-1] for g in graphs]
    require(graphs and report["pcg_native_nodes"], "Missing Blueprint or PCG data")
    report["canvas_bridge"] = value(c.meta("GetStatus"))
    require(report["canvas_bridge"].get("ready"), "Canvas bridge unavailable")
    report["worlds"] = result(CAPTURE, "ListWorlds")
    result(TESTS, "DiscoverTests")
    name = "AIAssistant.ToolsetRegistry.MarkdownSkills.Parse"
    tests = result(TESTS, "ListTests", nameFilter=name)["tests"]
    require(name in tests, f"Test not found: {name}")
    run = result(TESTS, "RunTests", testNames=[name])
    report["automation"] = run
    require(run["passed"] == 1 and not run["failed"], "Automation test failed")


def play(c, report, folder):
    def running():
        return value(c.call(EDITOR, "IsPIERunning"))["returnValue"]

    require(not running(), "Existing PIE session left intact")
    c.call(EDITOR, "StartPIE")
    try:
        time.sleep(2)
        worlds = value(c.call(CAPTURE, "ListWorlds"))["returnValue"]
        world = next((w for w in worlds if w["worldType"] == "PIE" and w["bCanCapture"]), None)
        require(world, "PIE world missing")
        report["play_world"] = world["mapPath"]
        parts = c.call(CAPTURE, "CaptureGameViewport", world=world["world"], maxResolution=1280)
        image = next(p for p in parts if p["type"] == "image")
        raw = base64.b64decode(image["data"], validate=True)
        require(raw.startswith(b"\x89PNG\r\n\x1a\n"), "Expected PNG screenshot")
        report["size"] = struct.unpack(">II", raw[16:24])
        (folder / "Play.png").write_bytes(raw)
    finally:
        if running():
            c.call(EDITOR, "StopPIE")
        report["stopped"] = not running()
    require(report["stopped"], "PIE did not stop")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["Check", "Play", "MetaHuman", "Fab"], nargs="?", default="Check")
    parser.add_argument("--require-sign-in", action="store_true")
    args = parser.parse_args()
    action = args.action
    folder = OUT / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder.mkdir(parents=True)
    report = {"action": action, "passed": False}
    try:
        c = Unreal()
        report.update(port=c.url.port, project=c.instance["projectFile"],
                      engine=c.instance["engineVersion"], editor_pid=c.instance["processId"])
        if action == "MetaHuman":
            c.call(PYTHON, "read_me")
            if error := check_metahuman(c, report):
                raise RuntimeError(error)
        elif action == "Fab":
            if error := check_fab(c, report, live=True, require_sign_in=args.require_sign_in):
                raise RuntimeError(error)
            if not report.get("fab_signed_in"):
                print(report.get("fab_sign_in_hint", "Not signed in to Fab."))
        else:
            check(c, report)
        if action == "Play":
            play(c, report, folder)
        report["passed"] = True
    except Exception as exc:
        report["error"] = repr(exc)
        raise
    finally:
        path = folder / "Report.json"
        path.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
        print("PASS" if report["passed"] else "FAIL", path)


if __name__ == "__main__":
    main()
