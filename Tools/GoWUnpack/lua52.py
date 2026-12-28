"""Read the PC Lua 5.2 chunk layout without executing scripts or exporting code."""
import re
import struct


HEADER = b"\x1bLua\x52\x00\x01\x04\x08\x04\x04\x00\x19\x93\r\n\x1a\n"
STATE = re.compile(r"LuaHook|State|OnEnter|OnExit|OnUpdate|Transition|^OnGO", re.I)
CAMERA = re.compile(r"camera|^PLYR_|^AIM_|^CamTarg|^FSE_sway|FOV|Orbit|Pitch|Yaw|Framing|Damping", re.I)


class Chunk:
    def __init__(self, data, start, end):
        self.data = data
        self.pos = start
        self.end = end
        self.functions = []
        if self.take(len(HEADER)) != HEADER:
            raise ValueError(f"Unexpected Lua header at {start}")
        self.prototype()
        if self.pos != end:
            raise ValueError(f"Lua end {self.pos} != {end}")

    def take(self, size):
        start = self.pos
        self.pos += size
        if self.pos > self.end:
            raise ValueError(f"Truncated Lua data at {start}")
        return self.data[start:self.pos]

    def uint(self):
        return int.from_bytes(self.take(4), "little")

    def string(self):
        size = int.from_bytes(self.take(8), "little")
        if not size:
            return ""
        raw = self.take(size)
        if raw[-1]:
            raise ValueError(f"Invalid Lua string at {self.pos - size}")
        return raw[:-1].decode("utf-8", "replace")

    def constant(self):
        tag = self.take(1)[0]
        if tag == 0:
            return None
        if tag == 1:
            return bool(self.take(1)[0])
        if tag == 3:
            return struct.unpack("<f", self.take(4))[0]
        if tag == 4:
            return self.string()
        raise ValueError(f"Unexpected constant {tag} at {self.pos - 1}")

    def prototype(self):
        fn = dict(offset=self.pos, line=self.uint(), last_line=self.uint())
        self.functions.append(fn)
        self.take(3)  # parameter count, vararg, stack size
        code = self.take(self.uint() * 4)
        constants = []
        strings = {}
        for _ in range(self.uint()):
            offset = self.pos
            value = self.constant()
            constants.append(value)
            if isinstance(value, str):
                strings[value] = offset + 9
        children = [self.prototype() for _ in range(self.uint())]
        self.take(self.uint() * 2)  # upvalues
        self.string()  # debug path
        self.take(self.uint() * 4)
        for _ in range(self.uint()):
            self.string()
            self.take(8)
        for _ in range(self.uint()):
            self.string()
        fn["strings"] = strings
        fn["literals"] = {}
        # RK can only encode the first 256 constants. Large hook tables use
        # LOADK for the key just before CLOSURE, then SETTABUP/SETTABLE.
        loads = {}
        closures = {}
        for word, in struct.iter_unpack("<I", code):
            op, a, b, c = word & 63, (word >> 6) & 255, word >> 23, (word >> 14) & 511
            if op in (1, 37):  # LOADK / CLOSURE
                loads.pop(a, None)
                closures.pop(a, None)
                if op == 1:
                    loads[a] = constants[word >> 14]
                else:
                    closures[a] = children[word >> 14]
                continue
            if op in (8, 10):
                key = constants[b - 256] if b >= 256 else loads.get(b)
                value = constants[c - 256] if c >= 256 else loads.get(c)
                if isinstance(key, str):
                    if isinstance(value, (int, float)):
                        fn["literals"].setdefault(key, []).append(value)
                    elif c in closures:
                        closures[c]["name"] = key
            # No propagation across branches, calls or unmodelled instructions.
            loads.clear()
            closures.clear()
        return fn


def summarize(data, start, size, source):
    script = data[start:start + 512].split(b"\0")[0].decode("ascii")
    chunk = Chunk(data, start + 516, start + size)
    camera_script = "/camera/" in script.lower()
    states, fields = [], []
    for fn in chunk.functions:
        name = fn.get("name")
        context = dict(line=fn["line"], function=name, prototype_offset=fn["offset"])
        if name and STATE.search(name):
            states.append(dict(context, symbol=name, kind="definition"))
        for symbol, offset in fn["strings"].items():
            if not re.fullmatch(r"[\w. :/-]{2,128}", symbol):
                continue
            if STATE.search(symbol):
                states.append(dict(context, symbol=symbol, offset=offset, kind="constant"))
            if camera_script or CAMERA.search(symbol):
                field = dict(context, symbol=symbol, offset=offset)
                if symbol in fn["literals"]:
                    field["assigned_literals"] = fn["literals"][symbol]
                fields.append(field)
    return dict(source=source, script=script, offset=start + 516, version="5.2",
                prototypes=len(chunk.functions), states=states, camera=fields)
