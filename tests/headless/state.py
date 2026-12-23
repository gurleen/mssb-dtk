"""The state of all the game's variables, for reference.py and compare.py. state.mjs does the same for run.mjs.

tools/gen_state_layout.py describes the variables. A variable's bytes are first put in a common form: numbers as on the
console, bit-fields from the top bit down, a pointer as 1 or, if it is NULL, 0, and unused bytes as 0. The two programs then write a hash of each variable that has changed since the last retrace.
"""

import base64
import collections
import ctypes
import json
from pathlib import Path
import re
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
from gen_state_layout import chosen, load_types, size_of  # noqa: E402

KINDS = {"p": 100, "b": 101, "x": 102}
RAM_START = 0x80000000
MENUS_RUN, GAME_RUNS = 10, (13, 14)  # relLoaderNode's states with a module in memory: see REL_LOADER in rel_loader.h


class Layout:
    def __init__(self, path):
        stored = json.loads(Path(path).read_text())
        self.variables, self.types, self.signature = stored["variables"], load_types(stored["types"]), stored["signature"]
        self.by_key = {variable["key"]: variable for variable in self.variables}


class Variable(ctypes.Structure):
    _fields_ = [("address", ctypes.c_uint32), ("size", ctypes.c_uint32), ("runs", ctypes.c_uint32), ("runCount", ctypes.c_uint32),
                ("old", ctypes.c_uint32), ("hash", ctypes.c_uint32), ("known", ctypes.c_uint32)]


class Tracker:
    """Hashes the variables in the memory of reference.py's console. gekko.c does the work."""

    def __init__(self, console, layout, hash_file=None, dumps=()):
        self.console, self.layout = console, layout
        self.dumps = {int(number): Path(path) for number, path in (d.split(":", 1) for d in dumps)}
        self.order = [i for m in ("main", "menus", "game") for i, v in enumerate(layout.variables) if v["module"] == m]
        runs, old = [], 0
        self.table = (Variable * len(self.order))()
        self.ranges = {}
        for at, i in enumerate(self.order):
            variable = layout.variables[i]
            entry = self.table[at]
            entry.size, entry.runs, entry.runCount = variable["size"], len(runs) // 3, len(variable["runs"])
            entry.old = old
            old += variable["size"]
            for kind, offset, count in variable["runs"]:
                runs += [KINDS.get(kind, kind), offset, count]
            first, _ = self.ranges.get(variable["module"], (at, at))
            self.ranges[variable["module"]] = first, at + 1
        self.runs = (ctypes.c_uint32 * len(runs))(*runs)
        self.old = (ctypes.c_uint8 * old)()
        words = sum(count for v in layout.variables for kind, _, count in v["runs"] if kind == "x")
        self.text = ctypes.create_string_buffer(24 * (len(self.order) + words) + 1)
        self.place("main")
        self.loaded = {"main"}
        self.out = None
        if hash_file:
            Path(hash_file).parent.mkdir(parents=True, exist_ok=True)
            self.out = open(hash_file, "w")
            keys = [layout.variables[i]["key"] for i in self.order]
            self.out.write(json.dumps({"signature": layout.signature, "variables": keys}) + "\n")

    def place(self, module):
        """Find the variables of a module that has just been loaded."""
        first, last = self.ranges[module]
        for at in range(first, last):
            variable = self.layout.variables[self.order[at]]
            places = [p for p in self.console.address[module].get(variable["name"], ()) if p[2] == variable["unit"]]
            if len(places) != 1:
                raise SystemExit(f"{len(places)} places for {variable['key']}")
            self.table[at].address = places[0][0]
            self.table[at].known = 0

    def retrace(self, number, loader_state):
        loaded = {"main"} | ({"menus"} if loader_state == MENUS_RUN else {"game"} if loader_state in GAME_RUNS else set())
        for module in loaded - self.loaded:
            self.place(module)
        self.loaded = loaded
        helper = self.console.helper
        if self.out:
            line = b""
            for module in ("main", "menus", "game"):
                if module in loaded:
                    first, last = self.ranges[module]
                    helper.hashState(self.table, first, last, self.runs, self.old, self.text)
                    line += self.text.value
            if line or number % 1000 == 0:
                self.out.write(f"{number}{line.decode()}\n")
        if number in self.dumps:
            values = {}
            for module in loaded:
                for at in range(*self.ranges[module]):
                    buffer = ctypes.create_string_buffer(self.table[at].size + 4)
                    helper.commonForm(ctypes.byref(self.table[at]), self.runs, buffer)
                    values[self.layout.variables[self.order[at]]["key"]] = base64.b64encode(buffer.raw[:self.table[at].size]).decode()
            self.dumps[number].parent.mkdir(parents=True, exist_ok=True)
            self.dumps[number].write_text(json.dumps({"signature": self.layout.signature, "retrace": number, "variables": values}))

    def close(self):
        if self.out:
            self.out.close()


# Each effect lays out its particles in its own way, and some set only three bytes of a word: the fourth is left from another effect.
LEFTOVER_BYTES = {"main:particleNodes"}


def same_word(a, b, key):
    """Whether two words of changing use agree. a: the original's, b: the C build's, read as a u32. key: the variable."""
    if RAM_START <= a < RAM_START + 0x1C00000:
        return b != 0  # an address. A function of the C build has a small number.
    left, right = sorted(a.to_bytes(4, "big")), sorted(b.to_bytes(4, "big"))
    if key in LEFTOVER_BYTES and sum((collections.Counter(left) & collections.Counter(right)).values()) == 3:
        return True
    return left == right or sorted(divmod(a, 0x10000)) == sorted(divmod(b, 0x10000))


def changes(path):
    """Read a --state-hash file: the first line, then (retrace, {variable or (variable, offset): hash or word}) of each line."""
    file = open(path)
    head = json.loads(file.readline())

    def lines():
        for line in file:
            number, *pairs = line.split()
            values = {}
            for pair in pairs:
                if "=" in pair:
                    place, word = pair.split("=")
                    i, offset = place.split("+")
                    values[int(i, 16), int(offset, 16)] = int(word, 16)
                else:
                    i, value = pair.split(":")
                    values[int(i, 16)] = value
            yield int(number), values
    return head, lines()


def compare_hashes(expected, actual, allowed=()):
    """Compare two --state-hash files. Returns (last retrace of both, {variable: [first retrace that differs, retraces that differ]}).

    allowed: (first retrace, last retrace, variable or variable+0xOFFSET) of differences that do not count."""
    (left_head, left), (right_head, right) = changes(expected), changes(actual)
    if left_head != right_head:
        raise SystemExit("The files were made with different variables. Run both programs again.")
    names, sides, found, open_, now = left_head["variables"], ({}, {}), {}, {}, 0
    excused = {}  # differences in an allowed range, by the retrace where it ends
    streams = [left, right]

    def name(i):
        return f"{names[i[0]]}+0x{i[1]:X}" if isinstance(i, tuple) else names[i]
    heads = [next(stream, None) for stream in streams]
    last = [0, 0]
    while any(heads):
        now = min(head[0] for head in heads if head)
        touched = set()
        for i, head in enumerate(heads):
            if head and head[0] == now:
                sides[i].update(head[1])
                touched |= head[1].keys()
                last[i] = now
                heads[i] = next(streams[i], None)
        if any(heads) and not all(heads) and now > min(last):
            break  # one file has ended
        for end in [end for end in excused if end < now]:
            touched |= excused.pop(end)
        for i in touched:
            a, b = sides[0].get(i), sides[1].get(i)
            if a != b and not (isinstance(i, tuple) and None not in (a, b) and same_word(a, b, names[i[0]])):
                ends = [end for start, end, which in allowed if start <= now <= end and which in (name(i), name(i).split("+")[0])]
                if ends and i not in open_:
                    excused.setdefault(max(ends), set()).add(i)
                    continue
                found.setdefault(name(i), [now, 0])
                open_.setdefault(i, now)
            elif i in open_:
                found[name(i)][1] += now - open_.pop(i)
    for i, start in open_.items():
        found[name(i)][1] += now - start + 1
    return min(last), found


def number(kind, data):
    """A number as text. data: its bytes in the common form. kind: "u", "s", "f" or "p"."""
    value = int.from_bytes(data, "big")
    if kind == "p":
        return "a pointer" if value else "NULL"
    if kind == "f" and len(data) in (4, 8):
        return f"{struct.unpack('>f' if len(data) == 4 else '>d', data)[0]:.9g} ({value:0{2 * len(data)}X})"
    if kind == "s" and value >> 8 * len(data) - 1:
        return f"{value - (1 << 8 * len(data))} ({value:X})"
    return f"{value} ({value:X})" if value > 9 else str(value)


def number_at(type_, offset, name=""):
    """The member at a byte: (name, its first byte, size, kind). A bit-field gives the whole run of them, with kind "b"."""
    if type_[0] in "np":
        return name, 0, size_of(type_), type_[2] if type_[0] == "n" else "p"
    if type_[0] == "a":
        i = offset // type_[3]
        inner = number_at(type_[2], offset - i * type_[3], f"{name}[{i}]")
        return inner[0], inner[1] + i * type_[3], *inner[2:]
    for member in [chosen(type_)] if type_[0] == "u" else type_[3]:
        if len(member) > 3:
            if member[1] // 8 <= offset <= (member[1] + member[3] - 1) // 8:
                return f"{name}.{member[0]}", offset, 1, "b"
        elif member[1] <= offset < member[1] + size_of(member[2]):
            inner = number_at(member[2], offset - member[1], f"{name}.{member[0]}" if member[0] else name)
            return inner[0], inner[1] + member[1], *inner[2:]
    return f"{name} (unused)", offset, 1, "u"


def bit_fields(type_, bit, name=""):
    """Every bit-field of a type: (name, first bit, bits)."""
    if type_[0] == "a":
        return [f for i in range(type_[1]) for f in bit_fields(type_[2], bit + 8 * i * type_[3], f"{name}[{i}]")]
    if type_[0] not in "su":
        return []
    found = []
    for member in type_[3]:
        if len(member) > 3:
            found.append((f"{name}.{member[0]}", bit + member[1], member[3]))
        else:
            found += bit_fields(member[2], bit + 8 * member[1], f"{name}.{member[0]}" if member[0] else name)
    return found


def compare_dumps(expected, actual, layout, only=None):
    """Compare two --state-dump files. Yields (variable, member, offset, expected, actual) of each number that differs."""
    a, b = (json.loads(Path(path).read_text()) for path in (expected, actual))
    if a["signature"] != b["signature"] or a["retrace"] != b["retrace"]:
        raise SystemExit("The dumps are of different retraces, or were made with different variables.")
    if a["signature"] != layout.signature:
        raise SystemExit("The dumps do not belong to this state_layout.json (--layout names another)")
    for key in a["variables"]:
        if only and key != only and key.split(":")[1].split("/")[-1] != only:
            continue
        left, right = (base64.b64decode(side["variables"].get(key, "")) for side in (a, b))
        if left == right:
            continue
        if len(left) != len(right):
            yield key, " (loaded in one program only)", 0, str(len(left)), str(len(right))
            continue
        type_, at, fields = layout.types[layout.by_key[key]["type"]], 0, None
        words = {offset + 4 * i for kind, offset, count in layout.by_key[key]["runs"] if kind == "x" for i in range(count)}
        while at < len(left):
            if at in words:
                a_word, b_word = (int.from_bytes(side[at:at + 4], "big") for side in (left, right))
                if not same_word(a_word, b_word, key):
                    yield key, number_at(type_, at)[0], at, f"{a_word:08X}", f"{b_word:08X}"
                at += 4
                continue
            if left[at] == right[at]:
                at += 1
                continue
            name, start, size, kind = number_at(type_, at)
            if kind == "b":
                fields = bit_fields(type_, 0) if fields is None else fields
                for field, bit, width in fields:
                    if bit // 8 == at:
                        values = [int.from_bytes(side, "big") >> 8 * len(side) - bit - width & (1 << width) - 1 for side in (left, right)]
                        if values[0] != values[1]:
                            yield key, field, at, *map(str, values)
            else:
                yield key, name, start, number(kind, left[start:start + size]), number(kind, right[start:start + size])
            at = start + size


def other_types(left, right, layout):
    """Find words that differ only because the C type hides what they are. Yields (variable, member or "", offset, size, type)."""
    for key in left:
        a, b = (base64.b64decode(side.get(key, "")) for side in (left, right))
        found = []
        for at in range(0, len(a) - 3, 4) if a != b and len(a) == len(b) else ():
            x, y = a[at:at + 4], b[at:at + 4]
            if x == y or any(kind == "x" and offset <= at < offset + 4 * count for kind, offset, count in layout.by_key[key]["runs"]):
                continue
            forms = {x, x[::-1], x[2:] + x[:2], bytes((x[1], x[0], x[3], x[2]))}  # the C build's bytes, read as numbers of another size
            address = int.from_bytes(x, "big")
            values = {int.from_bytes(f, "big") for f in (y, y[::-1], y[2:] + y[:2])}
            # The order in the C build's memory: undo what the declared type has done.
            kinds = {kind for kind, offset, count in layout.by_key[key]["runs"] if kind != "b" and offset <= at < offset + count * (4 if kind in ("p", "x") else kind)}
            size = kinds.pop() if kinds else 1
            raw = y if size == 1 else bytes((y[1], y[0], y[3], y[2])) if size == 2 else y[::-1]
            if RAM_START <= address < RAM_START + 0x1C00000 and any(0x400 <= v < 0x4000000 for v in values):
                kind = "pointer"
            elif x == raw:
                kind = "u8"
            elif x == bytes((raw[1], raw[0], raw[3], raw[2])):
                kind = "u16"
            elif x == raw[::-1]:
                kind = "u32"
            else:
                kind = "different" if y not in forms else "mixed"
            name, start, _, _ = number_at(layout.types[layout.by_key[key]["type"]], at)
            if name and not name.endswith(" (unused)"):
                name = re.sub(r"\[\d+\]", "[*]", name)
                name = re.sub(r"\[\*\]$", "", name) if size == 1 and "." in name else name  # an array of bytes that holds something else
                if [name, 0, 0, kind] not in found:
                    found.append([name, 0, 0, kind])
            elif found and found[-1][0] == "" and found[-1][3] == kind and found[-1][1] + found[-1][2] == at:
                found[-1][2] += 4
            else:
                found.append(["", at, 4, kind])
        for name, first, count, kind in found:
            yield key, name, first, count, kind
