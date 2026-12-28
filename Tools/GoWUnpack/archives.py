"""Read PC little-endian WAD, animation stream and DCB tables."""
from collections import Counter, defaultdict
import mmap
import re
import struct

import lua52


def name_at(data, offset, width=56):
    return data[offset:offset + width].split(b"\0", 1)[0].decode("ascii")


def records(data):
    pos = 0
    while pos < len(data):
        kind, size = struct.unpack_from("<II", data, pos)
        start = pos + 96
        end = (start + size + 15) & ~15
        if end > len(data):
            raise ValueError(f"Truncated record at {pos}")
        yield kind, name_at(data, pos + 24), start, size
        pos = end


def clips(data, group, end):
    count, = struct.unpack_from("<I", data, group + 112)
    table_size = 120 + count * 8
    if group + table_size > end:
        raise ValueError(f"Invalid clip table at {group}")
    for relative, in struct.iter_unpack("<Q", data[group + 120:group + table_size]):
        pos = group + relative
        if relative < table_size or pos + 98 > end:
            raise ValueError(f"Invalid clip offset {pos} in group {group}")
        seconds, index = struct.unpack_from("<fH", data, pos + 92)
        yield dict(name=name_at(data, pos + 8), offset=pos, clip_id=index,
                   duration_seconds_estimate=round(seconds, 6))


def animation_sets(data, start, size, name):
    count, = struct.unpack_from("<H", data, start + 50)
    end = start + size
    if size < 72 + count * 8:
        raise ValueError(f"Truncated ANM table at {start}")
    for rel in struct.unpack_from(f"<{count}Q", data, start + 72):
        pos = start + rel
        kind, marker, stream, length = struct.unpack_from("<4I", data, pos + 16)
        group = dict(container=name, offset=pos, name=name_at(data, pos + 40))
        if pos + 120 > end:
            raise ValueError(f"Invalid ANM group at {pos}")
        if (kind, marker) == (4, 0xF1F1F1F1):
            group["clips"] = list(clips(data, pos, end))
        elif (kind, marker) == (5, 0xE2E2E2E2):
            group.update(stream_offset=stream, stream_size=length)
        else:
            raise ValueError(f"Unknown ANM layout at {pos}")
        yield group


def read_wad(path, scripts, links):
    groups = []
    counts = Counter()
    with path.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
        for kind, name, start, size in records(data):
            counts[hex(kind)] += 1
            if kind == 0x720001 and path.name != "r_perm.wad":
                for group in animation_sets(data, start, size, name):
                    groups.append(group)
                    if "stream_offset" in group:
                        pos = group["offset"]
                        links[group["stream_offset"]] = data[pos + 24:pos + 96]
            elif kind == 0x24:
                scripts.append(lua52.summarize(data, start, size, path.name))
    return dict(source=path.name, records=counts, groups=groups)


def read_stream(path, links):
    groups = []
    with path.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
        pos = 0
        while pos < len(data):
            kind, marker, offset, size = struct.unpack_from("<4I", data, pos + 16)
            if ((kind, marker, offset) != (3, 0xE2E2E2E2, pos) or
                    size < 120 or pos + size > len(data) or
                    data[pos + 24:pos + 96] != links.get(pos)):
                raise ValueError(f"Invalid AS block or WAD mismatch at {pos}")
            groups.append(dict(offset=pos, size=size, name=name_at(data, pos + 40),
                               clips=list(clips(data, pos, pos + size))))
            pos += (size + 65535) & ~65535
        if pos != len(data) or len(groups) != len(links):
            raise ValueError("AS alignment or WAD link count mismatch")
    return dict(source=path.name, groups=groups)


def read_dcb(path):
    data = path.read_bytes()
    blocks = {kind: (start, size) for kind, _, start, size in records(data)}
    base, length = blocks[0x10000C]
    table, size = blocks[0x10000F]
    count, = struct.unpack_from("<I", data, table)
    if size != 4 + count * 4:
        raise ValueError(f"{path.name}: invalid relocation table")
    symbols = defaultdict(list)
    for rel, in struct.iter_unpack("<I", data[table + 4:table + size]):
        slot = base + rel
        delta, = struct.unpack_from("<q", data, slot)
        target = slot + delta
        if rel + 8 > length or not base <= target < base + length:
            raise ValueError(f"{path.name}: invalid relative pointer at {slot}")
        if not (65 <= data[target] <= 90 or 97 <= data[target] <= 122):
            continue
        end = data.find(b"\0", target, min(base + length, target + 192))
        if end < target + 4 or not re.fullmatch(rb"[\w. #:/-]+", data[target:end]):
            continue
        symbol = data[target:end].decode("ascii")
        if (lua52.CAMERA.search(symbol) or symbol.startswith("LuaHook") or
                "frostspecial" in symbol.lower()):
            symbols[symbol].append([slot, target])
    return dict(source=path.name, relocations=count, symbols=symbols)


def catalog(root):
    wad = root / "exec/wad/pc_le"
    dc = root / "exec/dc/pc_le"
    frost = sorted(wad.glob("r_frostspecial*.wad"))
    files = sorted(dc.glob("*.dcb"))
    required = {"wad_r_heroa.dcb", "wad_r_perm.dcb", "recipes.dcb", "resources.dcb"}
    missing = required.difference(p.name.lower() for p in files)
    if missing or len(frost) != 16:
        raise ValueError(f"Missing DCBs: {missing}, frost WADs: {len(frost)}/16")
    scripts, links = [], {}
    archives = [read_wad(path, scripts, links)
                for path in [wad / "r_heroa00.wad", *frost, wad / "r_perm.wad"]]
    stream = read_stream(wad / "r_heroa00.as", links)
    databases = [read_dcb(path) for path in files]
    hooks = Counter()
    presets = Counter()
    for db in databases:
        for symbol, refs in db["symbols"].items():
            if symbol.startswith("LuaHook"):
                hooks[symbol] += len(refs)
            if lua52.CAMERA.search(symbol):
                presets[symbol] += len(refs)
    definitions = defaultdict(list)
    camera_scripts = []
    for script in scripts:
        for state in script["states"]:
            if state["kind"] == "definition":
                definitions[state["symbol"]].append([script["script"], state["line"]])
        fields = script.pop("camera")
        if fields:
            camera_scripts.append(dict(script=script["script"], source=script["source"], fields=fields))
    if not (links and hooks and presets and definitions and camera_scripts):
        raise ValueError("Incomplete reference catalog")
    return {
        "animations": dict(wads=archives, stream=stream),
        "dcb": databases,
        "camera": dict(dcb_references=presets, scripts=camera_scripts),
        "lua_states": dict(dcb_hooks=hooks, definitions=definitions, scripts=scripts),
    }
