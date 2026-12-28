"""End-to-end E-01-T9 3C feel regression & LiveDebugView verification suite for L_ActionRPG_Arena."""
from __future__ import annotations

import base64
import csv
import json
import math
import sys
import time
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ue_checks import CAPTURE
from ue_mcp import EDITOR, OUT, PYTHON, ROOT, TESTS, Unreal, value

ARENA_MAP = "/Game/ActionRPG/Maps/L_ActionRPG_Arena"
CSV_PATH = ROOT / "Docs/Reference/GoW_3C/03_Combat_FrameData.csv"
LOG_PATH = ROOT / "Saved/Logs/GGJ2027.log"


def call(client: Unreal, group: str, name: str, **kwargs):
    return value(client.call(group, name, **kwargs)).get("returnValue")


def ue_py(client: Unreal, body: str):
    script = (
        "import unreal as ue, json, asyncio\n"
        "e = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)\n"
        + body
    )
    return call(client, PYTHON, "execute_python", script={"content": script})


def is_pie(client: Unreal) -> bool:
    return bool(call(client, EDITOR, "IsPIERunning"))


def ensure_clean_arena(client: Unreal):
    if is_pie(client):
        raise RuntimeError("Existing PIE session left intact")
    state = json.loads(
        ue_py(
            client,
            """
w = e.get_editor_world()
dm = [p.get_path_name() for p in ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
da = [p.get_path_name() for p in ue.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
json.dumps({"world": w.get_name() if w else "", "dirty_maps": dm, "dirty_assets": da})
""",
        )
    )
    if state["dirty_maps"] or state["dirty_assets"]:
        raise RuntimeError(f"Unsaved packages found: {state}")
    if state["world"] != "L_ActionRPG_Arena":
        loaded = ue_py(
            client,
            f"ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level('{ARENA_MAP}')",
        )
        if not loaded:
            raise RuntimeError(f"Failed to load {ARENA_MAP}")
        time.sleep(1.5)


def start_pie(client: Unreal, settle_s: float = 1.2):
    ensure_clean_arena(client)
    call(client, EDITOR, "StartPIE")
    time.sleep(settle_s)
    if not is_pie(client):
        raise RuntimeError("PIE failed to start")


def stop_pie(client: Unreal):
    if is_pie(client):
        call(client, EDITOR, "StopPIE")
    deadline = time.monotonic() + 20.0
    while is_pie(client) and time.monotonic() < deadline:
        time.sleep(0.25)
    if is_pie(client):
        raise RuntimeError("PIE failed to stop")
    time.sleep(0.45)


def capture_viewport(client: Unreal, dest: Path, max_res: int = 1280) -> Path:
    worlds = call(client, CAPTURE, "ListWorlds")
    world = next((w for w in worlds if w["worldType"] == "PIE" and w["bCanCapture"]), None)
    if not world:
        raise RuntimeError("No capturable PIE world")
    parts = client.call(CAPTURE, "CaptureGameViewport", world=world["world"], maxResolution=max_res)
    img = next(p for p in parts if p["type"] == "image")
    raw = base64.b64decode(img["data"], validate=True)
    dest.write_bytes(raw)
    return dest


def debug_pawn(client: Unreal) -> dict:
    spec = {
        "select": {"class": "ActionRPGPawn"},
        "columns": [
            {"name": col, "expr": col}
            for col in (
                "CameraState",
                "CameraFOV",
                "ShoulderOffset",
                "CameraClearance",
                "Stance",
                "Evade",
                "AimPitch",
            )
        ],
    }
    return value(client.meta("debugview_query", Spec=spec))


def tap(key: str, t: float = 0.0, hold: float = 0.06):
    return [(t, f"+key {key}"), (t + hold, f"-key {key}")]


def sim_py(client: Unreal, body: str):
    return ue_py(
        client,
        """
w = e.get_game_world()
g = ue.GameplayStatics
p = g.get_player_pawn(w, 0)
c = p.combat
a = p.axe
t = g.get_actor_of_class(w, ue.ActionTrainingTarget)
pc = g.get_player_controller(w, 0)
cam = g.get_player_camera_manager(w, 0)
def key(k):
    ue.SystemLibrary.execute_console_command(w, 'Input.' + k, pc)
def enum_name(x):
    s = str(x)
    return s.split('.')[1].split(':')[0] if '.' in s else s
"""
        + body,
    )


def run_automation_tests(client: Unreal) -> dict:
    call(client, TESTS, "DiscoverTests")
    names = sorted(
        set(call(client, TESTS, "ListTests", nameFilter="GGJ2027.ActionRPG.")["tests"])
        | set(call(client, TESTS, "ListTests", nameFilter="GGJ2027.Starter.")["tests"])
    )
    if not names:
        raise RuntimeError("No GGJ2027 automation tests discovered")
    res = call(client, TESTS, "RunTests", testNames=names)
    return {"tests": names, "result": res, "passed": res["failed"] == 0 and res["passed"] == res["total"]}


def test_camera_and_live_debug_view(client: Unreal, out_dir: Path) -> dict:
    start_pie(client)
    try:
        actors = value(client.meta("debugview_find_actors", Select={"class": "ActionRPGPawn"}))
        targets = value(client.meta("debugview_find_actors", Select={"class": "ActionTrainingTarget"}))
        axes = value(client.meta("debugview_find_actors", Select={"class": "LeviathanAxeActor"}))
        views_before = value(client.meta("debugview_list_views"))
        described = value(client.meta("debugview_describe_actor", Name="$Viewer", Filter="Camera", Depth=2))

        states = {}
        # Explore baseline
        time.sleep(0.5)
        states["Explore"] = debug_pawn(client)
        capture_viewport(client, out_dir / "01_Camera_Explore.png")

        # Sprint
        sim_py(client, "key('+key Gamepad_LeftThumbstick')")
        time.sleep(0.55)
        states["Sprint"] = debug_pawn(client)
        sim_py(client, "key('-key Gamepad_LeftThumbstick')")

        # AimAxe (OTS zoom + crosshair)
        sim_py(client, "key('+key RightMouseButton')")
        time.sleep(0.55)
        states["AimAxe"] = debug_pawn(client)
        capture_viewport(client, out_dir / "02_Camera_AimAxe.png")
        sim_py(client, "key('-key RightMouseButton')")

        # Combat (Guard)
        sim_py(client, "key('+key Q')")
        time.sleep(0.55)
        states["CombatGuard"] = debug_pawn(client)
        capture_viewport(client, out_dir / "03_Camera_CombatGuard.png")
        sim_py(client, "key('-key Q')")

        # QuickTurn 180
        turn_rows = json.loads(
            sim_py(
                client,
                """
s = g.get_time_seconds(w)
key('+key X')
rows = []
while g.get_time_seconds(w) - s < 0.48:
    await asyncio.sleep(0)
    rows.append([round(g.get_time_seconds(w) - s, 4), round(cam.get_camera_rotation().yaw, 2), round(p.get_actor_rotation().yaw, 2)])
key('-key X')
json.dumps(rows)
""",
            )
        )
        time.sleep(0.25)
        final_q = debug_pawn(client)

        def row(name):
            return states[name]["rows"][0]

        checks = {
            "live_debug_actors_found": bool(actors) and bool(targets) and bool(axes),
            "explore_fov_76": abs(row("Explore")["CameraFOV"] - 76.0) < 0.5,
            "explore_shoulder_44": abs(row("Explore")["ShoulderOffset"] - 44.0) < 1.0,
            "sprint_state_and_fov_82": row("Sprint")["CameraState"] == "Sprint" and abs(row("Sprint")["CameraFOV"] - 82.0) < 0.5,
            "aim_state_fov_58_shoulder_58": row("AimAxe")["CameraState"] == "AimAxe"
            and abs(row("AimAxe")["CameraFOV"] - 58.0) < 0.5
            and abs(row("AimAxe")["ShoulderOffset"] - 58.0) < 1.0,
            "combat_guard_stance_and_fov_81": row("CombatGuard")["CameraState"] == "Combat"
            and row("CombatGuard")["Stance"] == "Shield"
            and abs(row("CombatGuard")["CameraFOV"] - 81.0) < 0.5,
            "quick_turn_180_completed": abs(abs(turn_rows[-1][1]) - 180.0) < 1.5
            and abs(abs(turn_rows[-1][2]) - 180.0) < 2.0,
            "no_stuck_camera_clearance": final_q["rows"][0]["CameraClearance"] > 0.95,
            "returned_to_axe_stance": final_q["rows"][0]["Stance"] == "Axe",
        }
        return {
            "passed": all(checks.values()),
            "checks": checks,
            "live_debug_states": {k: v["rows"][0] for k, v in states.items()},
            "final_state": final_q["rows"][0],
            "quick_turn_end": turn_rows[-1],
            "views_count": len(views_before) if isinstance(views_before, list) else views_before,
            "describe_camera_present": "CameraState" in str(described),
        }
    finally:
        stop_pie(client)


def test_locomotion_and_evade(client: Unreal, out_dir: Path) -> dict:
    start_pie(client)
    try:
        # Movement + UAF trajectory + Step Evade + 6-Way Roll + Stance toggle
        data = json.loads(
            sim_py(
                client,
                """
async def run_events(events, duration):
    ev = sorted(events)
    s = g.get_time_seconds(w)
    rows = []
    while True:
        dt = g.get_time_seconds(w) - s
        while ev and ev[0][0] <= dt:
            key(ev.pop(0)[1])
        loc = p.get_actor_location()
        rows.append({
            "t": round(dt, 4),
            "x": round(loc.x, 2),
            "y": round(loc.y, 2),
            "yaw": round(p.get_actor_rotation().yaw, 2),
            "evade": enum_name(p.evade),
            "stance": enum_name(p.stance),
            "pred": round(p.predicted_travel.length(), 2),
        })
        if dt >= duration:
            break
        await asyncio.sleep(0)
    return rows

move_rows = await run_events([(0.0, '+key W'), (0.45, '-key W'), (0.50, '+key D'), (0.95, '-key D')], 1.15)
step_rows = await run_events([(0.0, '+key SpaceBar'), (0.06, '-key SpaceBar')], 0.55)
roll_rows = await run_events([(0.0, '+key SpaceBar'), (0.06, '-key SpaceBar'), (0.19, '+key SpaceBar'), (0.25, '-key SpaceBar')], 1.05)
stance_rows = await run_events([(0.0, '+key One'), (0.06, '-key One'), (0.25, '+key Q'), (0.45, '-key Q'), (0.60, '+key One'), (0.66, '-key One')], 0.90)
json.dumps({"move": move_rows, "step": step_rows, "roll": roll_rows, "stance": stance_rows})
""",
            )
        )
        final_dbg = debug_pawn(client)
        capture_viewport(client, out_dir / "04_Locomotion_AfterEvade.png")

        move = data["move"]
        step = data["step"]
        roll = data["roll"]
        stance = data["stance"]

        dx_move = move[-1]["x"] - move[0]["x"]
        dy_move = move[-1]["y"] - move[0]["y"]
        max_pred = max(r["pred"] for r in move)
        step_dist = math.hypot(step[-1]["x"] - step[0]["x"], step[-1]["y"] - step[0]["y"])
        roll_dist = math.hypot(roll[-1]["x"] - roll[0]["x"], roll[-1]["y"] - roll[0]["y"])
        step_states = {r["evade"] for r in step}
        roll_states = {r["evade"] for r in roll}
        stance_seq = [r["stance"] for i, r in enumerate(stance) if i == 0 or stance[i - 1]["stance"] != r["stance"]]

        checks = {
            "mover_forward_and_strafe": dx_move > 50.0 and dy_move > 50.0,
            "uaf_predicted_travel_active": max_pred > 25.0,
            "step_evade_triggered_and_cleared": "STEP" in step_states and step[-1]["evade"] == "NONE" and step_dist > 140.0,
            "roll_evade_triggered_and_cleared": {"STEP", "ROLL"} <= roll_states
            and roll[-1]["evade"] == "NONE"
            and roll_dist > step_dist + 100.0,
            "stance_cycle_axe_bare_shield_axe": "BARE" in stance_seq and "SHIELD" in stance_seq and stance[-1]["stance"] == "AXE",
            "live_debug_evade_none_no_stuck": final_dbg["rows"][0]["Evade"] == "None"
            and final_dbg["rows"][0]["Stance"] == "Axe",
        }
        return {
            "passed": all(checks.values()),
            "checks": checks,
            "metrics": {
                "move_dx_cm": round(dx_move, 2),
                "move_dy_cm": round(dy_move, 2),
                "max_predicted_travel_cm": round(max_pred, 2),
                "step_distance_cm": round(step_dist, 2),
                "roll_distance_cm": round(roll_dist, 2),
                "stance_transitions": stance_seq,
                "final_live_debug": final_dbg["rows"][0],
            },
        }
    finally:
        stop_pie(client)


def sample_combat(client: Unreal, events: list, duration: float, extra_loop: str = "", snap_at: tuple[float, Path] | None = None):
    rows = json.loads(
        sim_py(
            client,
            f"""
events = {repr(sorted(events))}
rows = []
start = g.get_time_seconds(w)
pressed = False
while True:
    elapsed = g.get_time_seconds(w) - start
    while events and events[0][0] <= elapsed:
        key(events.pop(0)[1])
    {extra_loop}
    a_loc = p.get_actor_location()
    b_loc = t.get_actor_location()
    rows.append({{
        "t": round(elapsed, 4),
        "move": str(c.move),
        "frame": int(c.frame),
        "phase": enum_name(c.phase),
        "cancel": bool(c.cancel_open),
        "stop": int(c.stop_frames),
        "hits": int(c.confirmed_hits),
        "hero_x": round(a_loc.x, 2),
        "target_x": round(b_loc.x, 2),
        "stun": round(t.stun_time, 3),
        "evade": enum_name(p.evade),
        "defense": str(c.last_defense),
        "parry": int(c.parry_frames),
        "windup": round(t.windup, 3),
        "red": bool(t.red),
        "guard": bool(t.guard),
        "breaks": int(t.breaks),
        "fov": round(p.camera_fov, 2),
        "p_dil": round(p.custom_time_dilation, 2),
        "t_dil": round(t.custom_time_dilation, 2),
        "cam_roll": round(cam.get_camera_rotation().roll, 4),
    }})
    if elapsed >= {duration}:
        break
    await asyncio.sleep(0)
json.dumps(rows)
""",
        )
    )
    return rows


def test_axe_combo_and_framedata(client: Unreal, out_dir: Path, ref_csv: dict) -> dict:
    L = "LeftMouseButton"
    results = {}

    # 1. Full 4-hit Axe Light Combo (M01 -> M02 -> M03 -> M04)
    start_pie(client)
    try:
        rows = sample_combat(client, tap(L, 0.0) + tap(L, 0.41) + tap(L, 1.02) + tap(L, 1.78), 3.6)
        capture_viewport(client, out_dir / "05_Combat_AxeComboEnd.png")
        final_dbg = debug_pawn(client)
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        hit_events = [r for i, r in enumerate(rows) if i > 0 and r["hits"] > rows[i - 1]["hits"]]
        aligned = []
        for ev in hit_events:
            mid = ev["move"]
            exp_s = int(ref_csv[mid]["Startup_60f"])
            exp_hs = int(ref_csv[mid]["Hitstop_60f"])
            aligned.append(
                {
                    "move": mid,
                    "actual_hit_frame": ev["frame"],
                    "ref_startup_60f": exp_s,
                    "startup_delta": ev["frame"] - exp_s,
                    "actual_hitstop_60f": ev["stop"],
                    "ref_hitstop_60f": exp_hs,
                    "hitstop_delta": ev["stop"] - exp_hs,
                }
            )
        hitstop_shake_ok = any(r["p_dil"] == 0 and r["t_dil"] == 0 and abs(r["cam_roll"]) > 0.0001 for r in rows)
        recovered_ok = (
            rows[-1]["phase"] == "IDLE"
            and rows[-1]["move"] == "None"
            and rows[-1]["p_dil"] == 1.0
            and rows[-1]["t_dil"] == 1.0
            and final_dbg["rows"][0]["Stance"] == "Axe"
        )
        ok = (
            moves == ["M01", "M02", "M03", "M04"]
            and len(hit_events) == 4
            and all(a["startup_delta"] == 0 and a["hitstop_delta"] == 0 for a in aligned)
            and hitstop_shake_ok
            and recovered_ok
        )
        results["axe_4hit_combo"] = {
            "passed": ok,
            "moves": moves,
            "confirmed_hits": rows[-1]["hits"],
            "frame_alignment": aligned,
            "hitstop_with_live_camera_shake": hitstop_shake_ok,
            "recovered_idle": recovered_ok,
            "target_knockback_dx_cm": round(rows[-1]["target_x"] - rows[0]["target_x"], 2),
        }
    finally:
        stop_pie(client)

    # 2. Switch-Stance M06 (R1 -> pause 610ms -> R1)
    start_pie(client)
    try:
        rows = sample_combat(client, tap(L, 0.0) + tap(L, 0.61), 2.8)
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        hit_events = [r for i, r in enumerate(rows) if i > 0 and r["hits"] > rows[i - 1]["hits"]]
        ok = (
            moves == ["M01", "M06"]
            and rows[-1]["hits"] == 3
            and not any(r["move"] == "M06" and r["frame"] >= 75 and r["phase"] == "ACTIVE" for r in rows)
            and rows[-1]["phase"] == "IDLE"
        )
        results["switch_stance_m06"] = {
            "passed": ok,
            "moves": moves,
            "confirmed_hits": rows[-1]["hits"],
            "hit_frames": [[e["move"], e["frame"], e["stop"]] for e in hit_events],
            "recovered_idle": rows[-1]["phase"] == "IDLE",
        }
    finally:
        stop_pie(client)

    # 3. Heavy Executioner Cleave M05 (Hold E 400ms)
    start_pie(client)
    try:
        rows = sample_combat(client, tap("E", 0.0, 0.40), 3.0)
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        hit_events = [r for i, r in enumerate(rows) if i > 0 and r["hits"] > rows[i - 1]["hits"]]
        ok = (
            moves == ["M05"]
            and len(hit_events) == 1
            and hit_events[0]["frame"] == int(ref_csv["M05"]["Startup_60f"])
            and hit_events[0]["stop"] == int(ref_csv["M05"]["Hitstop_60f"])
            and rows[-1]["phase"] == "IDLE"
        )
        results["heavy_cleave_m05"] = {
            "passed": ok,
            "moves": moves,
            "confirmed_hits": rows[-1]["hits"],
            "hit_frames": [[e["move"], e["frame"], e["stop"]] for e in hit_events],
            "ref_m05_startup_hitstop": [int(ref_csv["M05"]["Startup_60f"]), int(ref_csv["M05"]["Hitstop_60f"])],
            "recovered_idle": rows[-1]["phase"] == "IDLE",
        }
    finally:
        stop_pie(client)

    return {"passed": all(v["passed"] for v in results.values()), "cases": results}


def test_parry_and_defense(client: Unreal, out_dir: Path, ref_csv: dict) -> dict:
    results = {}

    # 1. Perfect Parry -> Light Counter M15
    start_pie(client)
    try:
        rows = sample_combat(
            client,
            tap("W", 0.0, 0.25),
            4.5,
            extra_loop=(
                "if not pressed and 0.03 < t.windup < 0.14:\n"
                "        key('+key Q'); pressed = True\n"
                "        events.extend([(elapsed + 0.06, '-key Q'), (elapsed + 0.31, '+key LeftMouseButton'), (elapsed + 0.42, '-key LeftMouseButton')])"
            ),
        )
        capture_viewport(client, out_dir / "06_Combat_ParryCounterLight.png")
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        defenses = sorted({r["defense"] for r in rows if r["defense"] != "None"})
        hit_events = [r for i, r in enumerate(rows) if i > 0 and r["hits"] > rows[i - 1]["hits"]]
        ok = (
            "Parry" in defenses
            and "M15" in moves
            and len(hit_events) == 1
            and hit_events[0]["move"] == "M15"
            and hit_events[0]["frame"] == int(ref_csv["M15"]["Startup_60f"])
            and hit_events[0]["stop"] == int(ref_csv["M15"]["Hitstop_60f"])
            and rows[-1]["phase"] == "IDLE"
        )
        results["parry_light_m15"] = {
            "passed": ok,
            "moves": moves,
            "defenses": defenses,
            "hit_frames": [[e["move"], e["frame"], e["stop"]] for e in hit_events],
            "ref_m15_startup_hitstop": [int(ref_csv["M15"]["Startup_60f"]), int(ref_csv["M15"]["Hitstop_60f"])],
            "recovered_idle": rows[-1]["phase"] == "IDLE",
        }
    finally:
        stop_pie(client)

    # 2. Perfect Parry -> Heavy Counter M16
    start_pie(client)
    try:
        rows = sample_combat(
            client,
            tap("W", 0.0, 0.25),
            5.2,
            extra_loop=(
                "if not pressed and 0.03 < t.windup < 0.14:\n"
                "        key('+key Q'); pressed = True\n"
                "        events.extend([(elapsed + 0.06, '-key Q'), (elapsed + 0.31, '+key E'), (elapsed + 0.42, '-key E')])"
            ),
        )
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        defenses = sorted({r["defense"] for r in rows if r["defense"] != "None"})
        hit_events = [r for i, r in enumerate(rows) if i > 0 and r["hits"] > rows[i - 1]["hits"]]
        ok = (
            "Parry" in defenses
            and "M16" in moves
            and len(hit_events) == 1
            and hit_events[0]["move"] == "M16"
            and hit_events[0]["frame"] == int(ref_csv["M16"]["Startup_60f"])
            and hit_events[0]["stop"] == int(ref_csv["M16"]["Hitstop_60f"])
            and rows[-1]["phase"] == "IDLE"
        )
        results["parry_heavy_m16"] = {
            "passed": ok,
            "moves": moves,
            "defenses": defenses,
            "hit_frames": [[e["move"], e["frame"], e["stop"]] for e in hit_events],
            "ref_m16_startup_hitstop": [int(ref_csv["M16"]["Startup_60f"]), int(ref_csv["M16"]["Hitstop_60f"])],
            "recovered_idle": rows[-1]["phase"] == "IDLE",
        }
    finally:
        stop_pie(client)

    # 3. Shield Bash M14 Guard Break on enemy GUARD
    start_pie(client)
    try:
        rows = sample_combat(
            client,
            tap("W", 0.0, 0.25),
            4.8,
            extra_loop=(
                "if not pressed and t.guard:\n"
                "        key('+key Q'); pressed = True\n"
                "        events.extend([(elapsed + 0.06, '-key Q'), (elapsed + 0.14, '+key Q'), (elapsed + 0.22, '-key Q')])"
            ),
        )
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        ok = "M14" in moves and rows[-1]["breaks"] >= 1 and rows[-1]["hits"] >= 1 and rows[-1]["phase"] == "IDLE"
        results["shield_bash_m14"] = {
            "passed": ok,
            "moves": moves,
            "breaks": rows[-1]["breaks"],
            "confirmed_hits": rows[-1]["hits"],
            "recovered_idle": rows[-1]["phase"] == "IDLE",
        }
    finally:
        stop_pie(client)

    return {"passed": all(v["passed"] for v in results.values()), "cases": results}


def run_axe_case(client: Unreal, events: list, duration: float, aim_yaw: float, aim_pitch: float, capture_at: list[tuple[float, Path]] | None = None):
    rows = json.loads(
        sim_py(
            client,
            f"""
events = {repr(sorted(events + [(0.35, 'view')]))}
now = g.get_time_seconds(w)
rows = []
while True:
    dt = g.get_time_seconds(w) - now
    while events and events[0][0] <= dt:
        cmd = events.pop(0)[1]
        if cmd == 'view':
            pc.set_control_rotation(ue.Rotator(yaw={aim_yaw}, pitch={aim_pitch}))
        else:
            key(cmd)
    def vec(v): return [round(x, 2) for x in (v.x, v.y, v.z)]
    rows.append({{
        "dt": round(dt, 4),
        "state": enum_name(a.state),
        "stance": enum_name(p.stance),
        "move": str(c.move),
        "phase": enum_name(c.phase),
        "frozen": bool(t.frozen),
        "heavy": bool(a.heavy),
        "windup": round(a.windup, 4),
        "weight": round(a.catch_weight, 3),
        "axe": vec(a.get_actor_location()),
        "hand": vec(p.hero.get_socket_location('hand_r')),
        "attached": str(a.get_attach_parent_actor()),
        "trail": bool(a.frost_trail.is_active()),
        "dilation": round(p.custom_time_dilation, 2),
        "cam_roll": round(cam.get_camera_rotation().roll, 4),
        "fov": round(p.camera_fov, 2),
    }})
    if dt >= {duration}:
        break
    await asyncio.sleep(0)
json.dumps(rows)
""",
        )
    )
    return rows


def test_axe_throw_and_recall(client: Unreal, out_dir: Path) -> dict:
    L = "LeftMouseButton"
    aim = tap("RightMouseButton", 0.0, 1.15)
    results = {}

    # 1. Heavy Throw -> Freeze Embed -> Recall -> Catch -> Follow-up M01
    start_pie(client)
    try:
        rows = run_axe_case(client, aim + tap("E", 0.56) + tap("R", 1.62) + tap(L, 2.32), 3.1, -10.0, -7.0)
        final_dbg = debug_pawn(client)
        states = [r["state"] for i, r in enumerate(rows) if i == 0 or rows[i - 1]["state"] != r["state"]]
        stances = [r["stance"] for i, r in enumerate(rows) if i == 0 or rows[i - 1]["stance"] != r["stance"]]
        moves = list(dict.fromkeys(r["move"] for r in rows if r["move"] != "None"))
        recall_rows = [r for r in rows if r["state"] == "RECALLING"]
        catch_row = next((r for r in rows if r["weight"] > 0), None)
        grip_err = (
            max(abs(math.dist(r["hand"], r["axe"]) - math.sqrt(65.0)) for r in rows if r["weight"] > 0)
            if catch_row
            else 999.0
        )
        return_s = round(catch_row["dt"] - recall_rows[0]["dt"], 3) if (catch_row and recall_rows) else -1.0
        ok = (
            "AIMING" in states
            and "FLYING" in states
            and "EMBEDDED" in states
            and states.count("RECALLING") == 1
            and states[-1] == "IN_HAND"
            and "BARE" in stances
            and stances[-1] == "AXE"
            and any(r["frozen"] for r in rows)
            and catch_row is not None
            and not catch_row["frozen"]
            and any(r["trail"] for r in recall_rows)
            and grip_err < 0.2
            and 0.30 <= return_s <= 1.25
            and "M01" in moves
            and final_dbg["rows"][0]["Stance"] == "Axe"
        )
        results["heavy_freeze_recall_followup"] = {
            "passed": ok,
            "states": states,
            "stances": stances,
            "moves": moves,
            "return_time_s": return_s,
            "grip_error_cm": round(grip_err, 4),
            "target_frozen_observed": any(r["frozen"] for r in rows),
            "target_thawed_on_recall": bool(catch_row and not catch_row["frozen"]),
            "frost_trail_active": any(r["trail"] for r in recall_rows),
            "catch_hitstop_observed": any(r["dilation"] == 0 for r in rows if r["weight"] > 0),
        }
    finally:
        stop_pie(client)

    # 2. Capture visual moments: Frozen target & Recall Return
    start_pie(client)
    try:
        sim_py(
            client,
            """
pc.set_control_rotation(ue.Rotator(yaw=-10, pitch=-7))
key('+key RightMouseButton')
await asyncio.sleep(0.55)
key('+key E'); await asyncio.sleep(0.07); key('-key E')
await asyncio.sleep(0.75)
key('-key RightMouseButton')
""",
        )
        capture_viewport(client, out_dir / "07_Axe_HeavyFrozenEmbed.png")
        sim_py(
            client,
            """
key('+key R'); await asyncio.sleep(0.07); key('-key R')
await asyncio.sleep(0.22)
""",
        )
        capture_viewport(client, out_dir / "08_Axe_RecallInFlight.png")
        sim_py(client, "await asyncio.sleep(0.65)")
        capture_viewport(client, out_dir / "09_Axe_CaughtInHand.png")
    finally:
        stop_pie(client)

    # 3. Light Throw -> Mid-Air Recall (with duplicate R press + strafe D)
    start_pie(client)
    try:
        light = aim + tap(L, 0.58)
        rows = run_axe_case(client, light + tap("R", 0.91) + tap("R", 1.06) + tap("D", 0.95, 0.47), 2.1, 42.0, -7.0)
        states = [r["state"] for i, r in enumerate(rows) if i == 0 or rows[i - 1]["state"] != r["state"]]
        stances = [r["stance"] for i, r in enumerate(rows) if i == 0 or rows[i - 1]["stance"] != r["stance"]]
        recall_rows = [r for r in rows if r["state"] == "RECALLING"]
        catch_row = next((r for r in rows if r["weight"] > 0), None)
        ok = (
            "FLYING" in states
            and "EMBEDDED" not in states
            and states.count("RECALLING") == 1
            and states[-1] == "IN_HAND"
            and stances[-1] == "AXE"
            and catch_row is not None
            and any(r["trail"] for r in recall_rows)
        )
        results["light_midair_recall"] = {
            "passed": ok,
            "states": states,
            "stances": stances,
            "return_time_s": round(catch_row["dt"] - recall_rows[0]["dt"], 3) if (catch_row and recall_rows) else -1.0,
        }
    finally:
        stop_pie(client)

    return {"passed": all(v["passed"] for v in results.values()), "cases": results}


def audit_log(start_offset: int) -> dict:
    if not LOG_PATH.exists():
        return {"passed": False, "error": "GGJ2027.log missing"}
    with LOG_PATH.open("rb") as f:
        f.seek(start_offset)
        delta = f.read().decode("utf-8", errors="replace")
    error_lines = []
    for line in delta.splitlines():
        if any(
            marker in line
            for marker in (
                ": Error:",
                "Ensure condition failed",
                "LogAssetRegistry: Error",
                "Fatal error",
                "Assertion failed",
            )
        ):
            error_lines.append(line.strip())
    return {
        "passed": len(error_lines) == 0,
        "bytes_scanned": len(delta.encode("utf-8")),
        "error_count": len(error_lines),
        "errors": error_lines[:30],
    }


def main():
    out_dir = OUT / "E01T9"
    out_dir.mkdir(parents=True, exist_ok=True)
    log_offset = LOG_PATH.stat().st_size if LOG_PATH.exists() else 0
    ref_csv = {r["MoveID"]: r for r in csv.DictReader(CSV_PATH.open(encoding="utf-8-sig"))}

    client = Unreal()
    call(client, PYTHON, "read_me")
    ensure_clean_arena(client)

    report = {
        "timestamp": datetime.now().isoformat(timespec="seconds"),
        "project": client.instance["projectFile"],
        "engine": client.instance["engineVersion"],
        "map": ARENA_MAP,
        "passed": False,
        "sections": {},
    }

    report["sections"]["automation_tests"] = run_automation_tests(client)
    print("automation_tests:", report["sections"]["automation_tests"]["passed"], flush=True)

    report["sections"]["camera_live_debug"] = test_camera_and_live_debug_view(client, out_dir)
    print("camera_live_debug:", report["sections"]["camera_live_debug"]["passed"], flush=True)

    report["sections"]["locomotion_evade"] = test_locomotion_and_evade(client, out_dir)
    print("locomotion_evade:", report["sections"]["locomotion_evade"]["passed"], flush=True)

    report["sections"]["axe_combo_framedata"] = test_axe_combo_and_framedata(client, out_dir, ref_csv)
    print("axe_combo_framedata:", report["sections"]["axe_combo_framedata"]["passed"], flush=True)

    report["sections"]["parry_defense"] = test_parry_and_defense(client, out_dir, ref_csv)
    print("parry_defense:", report["sections"]["parry_defense"]["passed"], flush=True)

    report["sections"]["axe_throw_recall"] = test_axe_throw_and_recall(client, out_dir)
    print("axe_throw_recall:", report["sections"]["axe_throw_recall"]["passed"], flush=True)

    report["sections"]["log_audit"] = audit_log(log_offset)
    print("log_audit:", report["sections"]["log_audit"]["passed"], flush=True)

    report["passed"] = all(s["passed"] for s in report["sections"].values())
    out_json = out_dir / "RegressionReport.json"
    out_json.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    print("OVERALL:", "PASS" if report["passed"] else "FAIL", out_json)
    if not report["passed"]:
        sys.exit(1)


if __name__ == "__main__":
    main()
