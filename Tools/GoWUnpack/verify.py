"""Read back a completed extraction. No game DLL or editor required."""
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageStat


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Saved/Reference/GoW"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_tile(sheet, frame, i, number, source):
    x, y = (i % 4) * 320, 40 + (i // 4) * 180
    tile = sheet.crop((x, y, x + 320, y + 180))
    label = Image.new("RGB", (82, 27), "#101721")
    ImageDraw.Draw(label).text((5, 1), f"#{number:04d}", font=ImageFont.load_default(size=18))
    error = ImageChops.difference(label.convert("L"), tile.crop((6, 149, 88, 176)).convert("L"))
    require(ImageStat.Stat(error).mean[0] < 3, f"{source}: incorrect label {number}")
    # Compare the picture above the label, allowing for two different JPEG encodes.
    expected = frame.resize(tile.size, Image.Resampling.LANCZOS)
    error = ImageChops.difference(tile, expected).crop((4, 4, 316, 144))
    require(max(ImageStat.Stat(error).mean) < 8, f"{source}: wrong picture {number}")


def check_video(entry):
    count = entry["frame_count"]
    require(entry["decoded_frames"] == count, entry["source"])
    paths = [OUTPUT / (entry["frames"] % n) for n in range(1, count + 1)]
    require(set(paths[0].parent.glob("*.jpg")) == set(paths), entry["frames"])
    samples = entry["sheet_frames"]
    require(samples == [1 + round(i * (count - 1) / 15) for i in range(16)], entry["source"])
    sheet = OUTPUT / entry["contact_sheet"]
    with Image.open(sheet) as contact:
        contact.load()
        require(contact.size == (1280, 760), sheet)
        for number, path in enumerate(paths, 1):
            with Image.open(path) as image:
                image.load()
                require(image.size == (entry["width"], entry["height"]), path)
                if number in samples:
                    check_tile(contact, image, samples.index(number), number, sheet)
    require(paths[0].read_bytes() != paths[count // 2].read_bytes(), entry["source"])
    return count


def main():
    index = json.loads((OUTPUT / "index.json").read_bytes())
    videos = index["videos"]
    require(len({v["source"] for v in videos}) == len(videos) == index["video_count"] == 129,
            "Incomplete video list")
    require({p.name for p in (OUTPUT / "contact_sheets").glob("*.jpg")} ==
            {Path(v["contact_sheet"]).name for v in videos}, "Contact sheet mismatch")
    data = {k: json.loads((OUTPUT / v).read_bytes()) for k, v in index["catalogs"].items()}
    wads = data["animations"]["wads"]
    groups = data["animations"]["stream"]["groups"]
    stream = {g["offset"]: g["name"] for g in groups}
    links = {g["stream_offset"]: g["name"] for g in wads[0]["groups"] if "stream_offset" in g}
    require(links == stream and len(stream) == 447, "Hero AS links")
    specials = [v for v in videos if "wad" in v]
    require(len(specials) == 16 and all(stream[v["stream_offset"]] == v["animation_group"]
            and v["animation_group"].lower() == Path(v["source"]).stem
            and v["wad"] in {w["source"] for w in wads} for v in specials), "Frost specials")
    lua = data["lua_states"]
    require("LuaHook_AxeLightTurn180" in lua["definitions"] and
            "LuaHook_MomentumAxeIncrease" in lua["dcb_hooks"], "Axe hooks")
    camera = data["camera"]
    require("camera.camera_aiming" in camera["dcb_references"] and
            any(s["script"].endswith("/camera_frostslam.lua") and
                any(f["symbol"] == "Distance" and f.get("assigned_literals") == [4.25]
                    for f in s["fields"]) for s in camera["scripts"]), "Camera fields")
    total = sum(check_video(entry) for entry in videos)
    require(total == index["decoded_frames"] == 21686, "Frame count mismatch")
    report = dict(videos=len(videos), frames=total, sheets=len(videos), frost_links=len(specials),
                  hero_stream_groups=len(groups), stream_clips=sum(len(g["clips"]) for g in groups),
                  wad_clips=sum(len(g.get("clips", [])) for w in wads for g in w["groups"]),
                  dcbs=len(data["dcb"]), lua_chunks=len(lua["scripts"]),
                  hook_names=len(lua["dcb_hooks"]), camera_symbols=len(camera["dcb_references"]))
    path = ROOT / "Saved/AgentChecks/GoWUnpack.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(report)


if __name__ == "__main__":
    main()
