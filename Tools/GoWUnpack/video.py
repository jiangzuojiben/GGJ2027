"""Sequential, silent Bink 2 decoding with the Windows game's own runtime."""
import ctypes as c
import os
import struct

from PIL import Image, ImageDraw, ImageFont


class Bink:
    def __init__(self, root):
        if os.name != "nt" or c.sizeof(c.c_void_p) != 8:
            raise RuntimeError("Win64 Python required")
        self.dll = c.WinDLL(str(root / "bink2w64.dll"))
        ptr, uint = c.c_void_p, c.c_uint32
        for name, result, args in [
            ("BinkOpen", ptr, [c.c_char_p, uint]),
            ("BinkGetError", c.c_char_p, []),
            ("BinkDoFrame", c.c_int, [ptr]),
            ("BinkCopyToBuffer", c.c_int, [ptr, ptr, c.c_int, uint, uint, uint, uint]),
            ("BinkNextFrame", None, [ptr]),
            ("BinkClose", None, [ptr]),
        ]:
            fn = getattr(self.dll, name)
            fn.argtypes, fn.restype = args, result

    def frames(self, path, info):
        dll = self.dll
        handle = dll.BinkOpen(str(path).encode("mbcs", "strict"), 0)
        if not handle:
            raise RuntimeError(f"{path.name}: {dll.BinkGetError()!r}")
        try:
            # Public BINK prefix: width, height, frames, current, last, rate, divisor.
            state = (c.c_uint32 * 7).from_address(handle)
            width, height, count, rate, divisor = info
            if state[:3] + state[5:7] != list(info):
                raise ValueError(f"{path.name}: DLL/header mismatch")
            pixels = c.create_string_buffer(width * height * 4)
            for number in range(1, count + 1):
                dll.BinkDoFrame(handle)
                if state[3] != number or state[4] != number:
                    raise RuntimeError(f"{path.name}: failed to decode frame {number}")
                # BINKCOPYALL | BINKSURFACE32 (BGRX) forces a full surface copy.
                if dll.BinkCopyToBuffer(handle, pixels, width * 4, height, 0, 0, 0x80000003):
                    raise RuntimeError(f"{path.name}: copy {number}: {dll.BinkGetError()!r}")
                yield number, Image.frombytes("RGB", (width, height), pixels.raw, "raw", "BGRX")
                if number < count:
                    dll.BinkNextFrame(handle)
        finally:
            dll.BinkClose(handle)


def header(path):
    with path.open("rb") as file:
        magic, size, count, _, _, width, height, rate, divisor = struct.unpack("<4s8I", file.read(36))
    info = width, height, count, rate, divisor
    if magic != b"KB2j" or size + 8 != path.stat().st_size or not all(info):
        raise ValueError(f"Invalid or truncated PC BK2: {path}")
    return info


def extract(runtime, root, path, output):
    info = header(path)
    width, height, count, rate, divisor = info
    folder = output / "frames" / path.stem
    folder.mkdir(parents=True, exist_ok=True)
    sheet_path = output / "contact_sheets" / (path.stem + ".jpg")
    sheet_path.parent.mkdir(parents=True, exist_ok=True)
    samples = sorted({1 + round(i * (count - 1) / 15) for i in range(16)})
    tile = (320, 180)
    sheet = Image.new("RGB", (1280, 40 + 180 * ((len(samples) + 3) // 4)), "#101721")
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.load_default(size=18)
    draw.text((12, 8), path.stem, font=font)
    draw.text((1266, 8), f"{width} x {height}    {rate / divisor:g} fps    {count} frames",
              anchor="ra", fill="#9ce4ff", font=font)
    for number, frame in runtime.frames(path, info):
        frame.save(folder / f"{number:06d}.jpg", quality=95, subsampling=0)
        if number in samples:
            row, column = divmod(samples.index(number), 4)
            x, y = column * tile[0], 40 + row * tile[1]
            sheet.paste(frame.resize(tile, Image.Resampling.LANCZOS), (x, y))
            draw.rectangle((x + 6, y + 149, x + 87, y + 175), fill="#101721")
            draw.text((x + 11, y + 150), f"#{number:04d}", font=font, fill="#ffffff")
    sheet.save(sheet_path, quality=94)
    return dict(source=path.relative_to(root).as_posix(), width=width, height=height,
                frame_count=count, decoded_frames=number, fps_num=rate, fps_den=divisor,
                duration_seconds=count * divisor / rate,
                frames=folder.relative_to(output).as_posix() + "/%06d.jpg",
                contact_sheet=sheet_path.relative_to(output).as_posix(), sheet_frames=samples)


def videos(root, output):
    paths = sorted(root.rglob("*.bk2"))
    if len(paths) != 129 or len({p.stem.lower() for p in paths}) != len(paths):
        raise ValueError(f"Expected 129 uniquely named BK2 files, found {len(paths)} under {root}")
    runtime = Bink(root)
    entries = []
    for i, path in enumerate(paths, 1):
        print(f"[{i}/{len(paths)}] {path.name}", flush=True)
        entries.append(extract(runtime, root, path, output))
    return entries
