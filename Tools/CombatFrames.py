"""Run in the UE editor to create DT_Melee from the T1 60 Hz reference. Never overwrite an existing table."""
import csv
import json
from pathlib import Path

import unreal as ue

path = "/Game/ActionRPG/Combat/DT_Melee"
source = Path(ue.Paths.project_dir()) / "Docs/Reference/GoW_3C/03_Combat_FrameData.csv"
with source.open(encoding="utf-8-sig", newline="") as stream:
    reference = {r["MoveID"]: r for r in csv.DictReader(stream)}

rows = []
columns = ["Startup", "Active", "Hitstop", "Cancel", "Recovery", "Total"]
fields = ["Startup", "Active", "Hitstop", "CancelWindow_Start", "Recovery", "Total_Actionable"]


def add(name, advance, reach, push, stun, shake, *, angle=60, early=0, shield=False, link="None", second=0, timing=None):
    base = reference[name[:3]]
    times = timing or [int(base[f + "_60f"]) for f in fields]
    assert len(times) == 6 and times[3] < times[5]
    rows.append(dict(Name=name, **dict(zip(columns, times)), Advance=advance, Reach=reach,
                     Push=push, Stun=stun, Shake=shake, HalfAngle=angle, EarlyDefense=early,
                     bShield=shield, NextLight=link, SecondActive=second))


# Distances in cm. Reaction strength and unmeasured submove tails are training values.
add("M01", 72, 180, 30, 22, .65, early=4, link="M02")
add("M02", 88, 185, 35, 24, .7, link="M03")
add("M03", 92, 195, 48, 35, 1, link="M04")
add("M04", 110, 380, 220, 68, 1.6, early=25, angle=180)
add("M05", 115, 185, 180, 80, 1.7, early=55)
add("M06", 72, 280, 50, 34, .8, angle=180, second=50, link="M02")
add("M13", 0, 0, 0, 0, .45, shield=True)
add("M14", 94, 150, 80, 70, 1, early=6, shield=True)
add("M15", 90, 260, 160, 52, 1.15, angle=105, shield=True)
add("M16", 90, 330, 240, 80, 1.65, angle=180, shield=True)
add("M17", 55, 135, 15, 24, .5, early=48, link="M17B")
add("M17B", 60, 140, 18, 24, .55, early=48, link="M17C")
add("M17C", 65, 140, 25, 30, .6, early=45, link="M17D", shield=True, timing=[10, 7, 3, 18, 28, 45])
add("M17D", 75, 175, 145, 55, 1, early=60, angle=105, shield=True, timing=[8, 12, 8, 50, 40, 60])
add("M18", 110, 235, 72, 65, 1.3, early=25, shield=True, second=105)
add("M19", 220, 0, 0, 0, 0)
add("M19Strike", 145, 195, 65, 35, 1, timing=[20, 25, 5, 63, 32, 77])
add("M19Back", 45, 370, 50, 30, .95, timing=[15, 48, 5, 63, 18, 81])

assert not ue.EditorAssetLibrary.does_asset_exist(path)
factory = ue.DataTableFactory()
factory.set_editor_property("struct", ue.ActionCombatRow.static_struct())
table = ue.AssetToolsHelpers.get_asset_tools().create_asset("DT_Melee", path.rsplit("/", 1)[0], ue.DataTable, factory)
assert table and ue.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows))
assert set(map(str, table.get_row_names())) == {row["Name"] for row in rows}
assert ue.EditorAssetLibrary.save_loaded_asset(table)
