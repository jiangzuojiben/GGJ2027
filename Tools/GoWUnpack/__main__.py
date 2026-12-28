"""Run from the repository root with python Tools/GoWUnpack."""
import argparse
import json
import os
from pathlib import Path
import re

from archives import catalog
from video import videos


OUTPUT = Path(__file__).resolve().parents[2] / "Saved/Reference/GoW"


def steam_game():
    import winreg

    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
        steam = Path(winreg.QueryValueEx(key, "SteamPath")[0])
    config = (steam / "steamapps/libraryfolders.vdf").read_text("utf-8")
    for path in [steam, *re.findall(r'"path"\s+"([^"]+)"', config)]:
        game = Path(path) / "steamapps/common/GodOfWar"
        if (game / "GoW.exe").is_file():
            return game
    raise FileNotFoundError("GodOfWar not found. Supply --game-dir pointing to the folder with GoW.exe.")


def save(name, value):
    target = OUTPUT / (name + ".json")
    temp = target.with_suffix(".json.tmp")
    with temp.open("w", encoding="utf-8") as file:
        json.dump(value, file, ensure_ascii=False, indent=2, allow_nan=False)
        file.write("\n")
    temp.replace(target)
    return target.name


def link_specials(entries, animations):
    groups = {g["name"].lower(): g for g in animations["stream"]["groups"]}
    wads = {w["source"] for w in animations["wads"]}
    linked = 0
    for entry in entries:
        stem = Path(entry["source"]).stem.lower()
        if stem.startswith("frostspecial"):
            wad = f"r_{stem}.wad"
            if wad not in wads or stem not in groups:
                raise ValueError(f"Missing frost special reference for {stem}")
            entry.update(wad=wad, animation_group=groups[stem]["name"],
                         stream_offset=groups[stem]["offset"])
            linked += 1
    if linked != 16:
        raise ValueError(f"Expected 16 frost specials, linked {linked}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-dir", type=Path, default=os.environ.get("GOW_GAME_DIR"),
                        help="Trusted local GodOfWar installation (defaults to Steam)")
    args = parser.parse_args()
    root = (args.game_dir or steam_game()).resolve(strict=True)
    print(f"Reading {root}\nWriting {OUTPUT}", flush=True)
    references = catalog(root)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    entries = videos(root, OUTPUT)
    link_specials(entries, references["animations"])
    files = {key: save(key, data) for key, data in references.items()}
    total = sum(video["decoded_frames"] for video in entries)
    save("index", dict(video_count=len(entries), decoded_frames=total, first_frame=1,
                       videos=entries, catalogs=files))
    print(f"Complete: {len(entries)} videos, {total} frames, {len(references['dcb'])} DCBs")


if __name__ == "__main__":
    main()
