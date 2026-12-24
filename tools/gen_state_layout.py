#!/usr/bin/env python3

###
# Describes every variable of the game's own code (main, menus, game), so that
# the memory of the original and of the C build can be compared as a whole.
#
# Clang compiles each file with debug information and writes LLVM text. The
# types in it say which bytes of a variable are one number, a pointer or a
# bit-field. A variable is listed if config/GYQE01 has a symbol of that name in
# the same file. If the C variable is larger (Clang and MWCC pad differently), the
# console's size counts.
#
# Usage:
#   python3 tools/gen_state_layout.py [--build DIR] [--report]
#
# build_headless.py calls this, so it rarely has to be run by hand. The output is
# DIR/state_layout.json (default DIR: build/headless):
#   variables: module, name, unit, size, wasm (address), type, runs, key (the name that dumps use)
#   structures: the type of each structure that the code names, in a variable or not
#   types:     for the names of members, see member_at() below
#   signature: changes when a variable or its runs change, but not when only its address does
# A run is [kind, offset, count]. The kinds are 1, 2, 4 and 8 (numbers of that
# size), "p" (pointers), "x" (words of changing use) and "b" (one bit-field: its first bit and its width, with
# bits counted from the top of each byte as the console does).
# tests/headless/state_ignore.json changes this. An entry has a variable, a reason
# and perhaps "as":
#   {"variable": "game:g_Ball.a.b[1]", "reason": "..."}             left out
#   {"variable": "main:g_X._12", "as": "u16", "reason": "..."}     the type hides these numbers: u8, u16, u32, u64, pointer
#   {"variable": "main:g_Y", "like": "MinigameRecords", "reason": "..."}   the bytes are this structure, or an array of it
#   {"variable": "main:g_Z.work", "as": "any", "reason": "..."}    words of changing use: an address counts as a pointer,
#                                                                  and of another word the order of its bytes is not compared
#   {"type": "_GXTexObj", "reason": "..."}                         left out in every variable
#   {"type": "CharacterModel", "member": "mirrorBones", "as": "u16", "reason": "..."}   for every variable with such a structure
# The variable may also be "game:name[*].member", "game:unit/name" or "game:name+0x10,8" (offset and size).
# After a change to it, run this program for each build that you use.
#
# --report lists the variables that are left out.
###

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from check_portable import FLAGS, MODULES, ROOT, sources

CONFIG = ROOT / "config/GYQE01"
TARGET = "wasm32-unknown-unknown"
IGNORE = ROOT / "tests/headless/state_ignore.json"
READ_AS = {"u8": (1, 1), "u16": (2, 2), "u32": (4, 4), "u64": (8, 8), "pointer": ("p", 4), "any": ("x", 4)}
VARIABLE_SECTIONS = (".data", ".sdata", ".bss", ".sbss")
# dvd.c of platform/headless does the work of these files.
REPLACED = ("src/main/file/dvdsys.c", "src/main/file/disk_read.c")


def console_symbols(module):
    """Read (name, unit, size) of the variables of a module from config/GYQE01."""
    folder = CONFIG if module == "main" else CONFIG / module
    units, unit, symbols = [], None, []
    for line in (folder / "splits.txt").read_text().splitlines():
        if re.match(r"\S.*:$", line):
            unit = line[:-1]
        elif match := re.match(r"\s+(\.\w+)\s+start:(0x\w+) end:(0x\w+)", line):
            units.append((match[1], int(match[2], 16), int(match[3], 16), unit))
    for line in (folder / "symbols.txt").read_text().splitlines():
        match = re.match(r"^(\S+) = (\.\w+):(0x[\da-fA-F]+);.*type:object.*size:(0x[\da-fA-F]+)", line)
        if match and match[2] in VARIABLE_SECTIONS:
            address = int(match[3], 16)
            unit = next((u for s, a, b, u in units if s == match[2] and a <= address < b), "")
            symbols.append((match[1], Path(unit).stem, int(match[4], 16)))
    return symbols


class DebugInfo:
    """The variables and types in LLVM text."""

    def __init__(self, text):
        self.nodes, self.globals = {}, []
        for line in text.splitlines():
            if line.startswith("!"):
                match = re.match(r"!(\d+) = (?:distinct )?!(\w*)[({](.*)[)}]$", line)
                if match:
                    self.nodes[int(match[1])] = match[2], match[3]
            elif line.startswith("@"):
                match = re.match(r'@"?([^" ]+)"? = .*!dbg !(\d+)', line)
                if match:
                    self.globals.append((match[1], int(match[2])))
        self.cache = {}

    def field(self, text, name):
        match = re.search(rf'(?:^|, ){name}: (?:!(\d+)|"((?:[^"\\]|\\.)*)"|([^,]+))', text)
        return match and (int(match[1]) if match[1] else match[2] if match[2] is not None else match[3])

    def number(self, text, name):
        value = self.field(text, name)
        return int(value) if value and str(value).lstrip("-").isdigit() else 0

    def elements(self, number):
        return [int(n) for n in re.findall(r"!(\d+)", self.nodes[number][1])]

    def variable(self, number):
        """The type of a global: !DIGlobalVariableExpression(var: ...)."""
        kind, text = self.nodes[number]
        if kind == "DIGlobalVariableExpression":
            kind, text = self.nodes[self.field(text, "var")]
        return self.type(self.field(text, "type"))

    def type(self, number):
        """A type as nested lists: ["n", size, "u", "s" or "f"], ["p"], ["a", count, element, element size] or ["s", size, name, members].

        A member is [name, offset, type], or [name, bit, type, width] for a bit-field."""
        if number in self.cache:
            return self.cache[number]
        kind, text = self.nodes[number]
        tag, base = self.field(text, "tag"), self.field(text, "baseType")
        size = self.number(text, "size") // 8
        if kind == "DIBasicType":
            encoding = self.field(text, "encoding")
            result = ["n", size, "f" if encoding == "DW_ATE_float" else "s" if encoding in ("DW_ATE_signed", "DW_ATE_signed_char") else "u"]
        elif kind == "DISubroutineType":
            result = ["n", 0, "u"]
        elif tag == "DW_TAG_typedef" and isinstance(base, int):
            result = self.type(base)
            if result[0] in "su" and not result[2]:
                result[2] = self.field(text, "name")
        elif tag in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type", "DW_TAG_restrict_type"):
            result = self.type(base) if isinstance(base, int) else ["n", 0, "u"]
        elif tag == "DW_TAG_pointer_type":
            result = ["p"]
        elif tag == "DW_TAG_enumeration_type":
            result = ["n", size, "u" if "DIFlagEnumClass" in text or not isinstance(base, int) else self.type(base)[2]]
        elif tag == "DW_TAG_array_type":
            result = self.type(base)
            counts = [self.number(self.nodes[n][1], "count") for n in self.elements(self.field(text, "elements"))]
            for count in reversed(counts):
                result = ["a", count, result, size_of(result)]
        elif tag in ("DW_TAG_structure_type", "DW_TAG_union_type"):
            members = []
            result = ["s" if tag == "DW_TAG_structure_type" else "u", size, self.field(text, "name") or "", members]
            self.cache[number] = result
            elements = self.field(text, "elements")
            for n in self.elements(elements) if isinstance(elements, int) else []:
                member = self.nodes[n][1]
                offset = self.number(member, "offset")
                name = self.field(member, "name") or ""
                inner = self.type(self.field(member, "baseType"))
                if "DIFlagBitField" in member:
                    members.append([name, offset, inner, self.number(member, "size")])
                else:
                    members.append([name, offset // 8, inner])
        else:
            raise ValueError(f"unknown type {kind} {text}")
        self.cache[number] = result
        return result


def size_of(type_):
    return {"p": lambda: 4, "n": lambda: type_[1], "a": lambda: type_[1] * type_[3]}.get(type_[0], lambda: type_[1])()


def detail(type_):
    """How much a type says about its bytes. A union is read as its most detailed member."""
    if type_[0] == "n":
        return type_[1] if type_[1] > 1 else 0
    if type_[0] == "p":
        return 5
    if type_[0] == "a":
        return type_[1] * detail(type_[2])
    if type_[0] == "u":
        return max([detail(m[2]) for m in type_[3]], default=0)
    return sum(m[3] / 8 if len(m) > 3 else detail(m[2]) for m in type_[3])


def chosen(type_):
    """The member of a union that is compared."""
    return max(type_[3], key=lambda m: (detail(m[2]), size_of(m[2])))


def union_runs(type_, changes):
    """The runs of a union, from its start. Where its members have different numbers in a word, the word has a changing use.
    Words with bit-fields follow the most detailed member instead: their order cannot be told from the bytes."""
    preferred = chosen(type_)
    numbers, users, conflicts, fields = {}, {}, set(), set()
    for member in type_[3]:
        for kind, offset, count in runs_of(["s", 0, "", [member]], 0, changes):
            size = 4 if kind in ("p", "x") else kind
            for number in [("b", offset, count)] if kind == "b" else [(kind, offset + size * i, size) for i in range(count)]:
                numbers.setdefault(number, set()).add(member[0])
                first, last = (offset // 32, (offset + count - 1) // 32) if kind == "b" else (number[1] // 4, (number[1] + size - 1) // 4)
                if kind == "b":
                    fields.update(range(first, last + 1))
                for byte in range(offset // 8, (offset + count - 1) // 8 + 1) if kind == "b" else range(number[1], number[1] + size):
                    if users.setdefault(byte, number) != number and not kind == users[byte][0] == "b":
                        conflicts.update(range(first, last + 1))
    if type_[1] % 4:
        conflicts, fields = set(), {0} if conflicts else set()  # too small for words
    found = []
    for number, members in sorted(numbers.items(), key=lambda item: item[0][1] / (8 if item[0][0] == "b" else 1)):
        kind, offset, size = number
        words = range(offset // 32, (offset + size - 1) // 32 + 1) if kind == "b" else range(offset // 4, (offset + size - 1) // 4 + 1)
        if fields.intersection(words):
            if preferred[0] in members:
                found.append([kind, offset, size if kind == "b" else 1])
        elif conflicts.intersection(words):
            conflicts.update(words)
        else:
            found.append([kind, offset, 1])
    found += [["x", 4 * word, 1] for word in conflicts - fields]
    return sorted(found, key=lambda run: run[1] / (8 if run[0] == "b" else 1))


def runs_of(type_, offset=0, changes={}):
    """List [kind, offset, count] in order, without joining neighbours.

    changes: what to read a member as, by (structure, member). None leaves it out. (structure, "") is the structure itself."""
    kind = type_[0]
    if kind in "su" and (type_[2], "") in changes:
        return []
    if kind == "n":
        return [[type_[1], offset, 1]] if type_[1] else []
    if kind == "p":
        return [["p", offset, 1]]
    if kind == "a":
        if type_[2][0] in "np":
            inner = "p" if type_[2][0] == "p" else type_[2][1]
            return [[inner, offset, type_[1]]] if inner and type_[1] else []
        element = join(runs_of(type_[2], 0, changes))
        shift = [(k, o, c) for k, o, c in element]
        return [[k, (o + 8 * (offset + i * type_[3])) if k == "b" else o + offset + i * type_[3], c]
                for i in range(type_[1]) for k, o, c in shift]
    if kind == "u" and len(type_[3]) > 1:
        return [[k, (o + 8 * offset) if k == "b" else o + offset, c] for k, o, c in join(union_runs(type_, changes))]
    found = []
    for member in type_[3]:
        if kind == "s" and (type_[2], member[0]) in changes:
            if changes[type_[2], member[0]]:
                as_, size = READ_AS[changes[type_[2], member[0]]]
                found.append([as_, offset + member[1], size_of(member[2]) // size])
        elif len(member) > 3:
            found.append(["b", 8 * offset + member[1], member[3]])
        else:
            found += runs_of(member[2], offset + member[1], changes)
    return found


def join(runs):
    joined = []
    for kind, offset, count in runs:
        size = 4 if kind in ("p", "x") else kind
        if joined and kind != "b" and joined[-1][0] == kind and joined[-1][1] + joined[-1][2] * size == offset:
            joined[-1][2] += count
        else:
            joined.append([kind, offset, count])
    return joined


def clip(runs, size):
    """Leave out what lies behind the console's size."""
    clipped = []
    for kind, offset, count in runs:
        if kind == "b":
            if offset + count <= 8 * size:
                clipped.append([kind, offset, count])
            continue
        fits = min(count, (size - offset) // (4 if kind in ("p", "x") else kind))
        if fits > 0:
            clipped.append([kind, offset, fits])
    return clipped


def member_at(type_, offset, bit=None):
    """The name and size of the number at an offset: (".pos.x", 4). bit: a bit offset in the variable, for a bit-field."""
    kind = type_[0]
    if kind in "np":
        return "", size_of(type_)
    if kind == "a":
        index = offset // type_[3] if type_[3] else 0
        name, size = member_at(type_[2], offset - index * type_[3], None if bit is None else bit - 8 * index * type_[3])
        return f"[{index}]{name}", size
    for member in [chosen(type_)] if kind == "u" and type_[3] else type_[3]:
        if len(member) > 3:
            if bit is not None and member[1] <= bit < member[1] + member[3]:
                return "." + member[0], 0
            if bit is None and member[1] // 8 <= offset <= (member[1] + member[3] - 1) // 8:
                return f".{member[0]} (bit-field)", 0
        elif member[1] <= offset < member[1] + size_of(member[2]):
            name, size = member_at(member[2], offset - member[1], None if bit is None else bit - 8 * member[1])
            return ("." + member[0] if member[0] else "") + name, size
    return " (padding)", 1


def split_path(text):
    """Take "main:g_Ball.pos[*].x" or "main:g_Ball+0x10,4" apart: the variable, the steps, the raw range."""
    match = re.fullmatch(r"(\w+:(?:\w+/)?[\w$]+)(?:\+(\w+),(\w+)|((?:\.\w+|\[[\d*-]+\])*))", text)
    if not match:
        raise ValueError(f"not a variable: {text}")
    raw = (int(match[2], 0), int(match[3], 0)) if match[2] else None
    return match[1], re.findall(r"\.\w+|\[[\d*-]+\]", match[4] or ""), raw


def select(type_, steps, bit=0):
    """Find the members that the steps name: a list of (first bit, bits, type)."""
    if not steps:
        return [(bit, 8 * size_of(type_), type_)]
    step = steps[0]
    if step[0] == "[":
        if type_[0] != "a":
            return []
        first, _, last = step[1:-1].partition("-")
        indices = range(type_[1]) if first == "*" else range(int(first), int(last or first) + 1)
        return [found for i in indices if i < type_[1] for found in select(type_[2], steps[1:], bit + 8 * i * type_[3])]
    if type_[0] not in "su":
        return []
    for member in type_[3]:
        start = bit + (member[1] if len(member) > 3 else 8 * member[1])
        if member[0] == step[1:]:
            if len(member) > 3:
                return [(start, member[3], member[2])] if len(steps) == 1 else []
            return select(member[2], steps[1:], start)
        if member[0] == "" and len(member) == 3 and (found := select(member[2], steps, start)):
            return found
    return []


def correct(variable, type_, entries, structures, changes):
    """Apply the entries of state_ignore.json to a variable's runs."""
    # One list item for each number: [kind, first bit, bits].
    numbers = []
    for kind, offset, count in variable["runs"]:
        if kind == "b":
            numbers.append(["b", offset, count])
        else:
            size = 4 if kind in ("p", "x") else kind
            numbers += [[kind, 8 * (offset + size * i), 8 * size] for i in range(count)]
    for entry, steps, raw in entries:
        found = [(8 * raw[0], 8 * raw[1])] if raw else [f[:2] for f in select(type_, steps)]
        if not found:
            raise SystemExit(f"state_ignore.json: {entry['variable']} names nothing")
        gone = set()
        for bit, bits in found:
            gone.update(range(bit, bit + bits))
        numbers = [n for n in numbers if n[1] not in gone]
        if "like" in entry:
            if entry["like"] not in structures:
                raise SystemExit(f"state_ignore.json: no file has a structure called {entry['like']}")
            like = structures[entry["like"]]
            for bit, bits in found:
                # The last one, or the only one, may be cut off.
                for at in range(bit // 8, (bit + bits) // 8, size_of(like)):
                    for kind, offset, count in clip(join(runs_of(like, at, changes)), (bit + bits) // 8):
                        size = 4 if kind in ("p", "x") else kind
                        numbers += [["b", offset, count]] if kind == "b" else [[kind, 8 * (offset + size * i), 8 * size] for i in range(count)]
        if "as" in entry:
            if entry["as"] not in READ_AS:
                raise SystemExit(f"state_ignore.json: {entry['variable']}: \"as\" is one of {', '.join(READ_AS)}")
            kind, size = READ_AS[entry["as"]]
            numbers += [[kind, at, 8 * size] for bit, bits in found for at in range(bit, bit + bits, 8 * size)]
        numbers.sort(key=lambda n: n[1])
    variable["runs"] = join([[kind, bit, bits] if kind == "b" else [kind, bit // 8, 1] for kind, bit, bits in numbers])


def compile_unit(source):
    module = source.parts[1] if source.parts[0] == "src" and source.parts[1] in MODULES else None
    names = [f"-D{name}={module}{name}" for name in ("_prolog", "_epilog", "_unresolved")] if module else []
    command = [os.getenv("CLANG", "clang"), f"--target={TARGET}", *FLAGS, "-Ibuild/GYQE01/include", "-Iplatform/include", *names, "-g", "-fno-eliminate-unused-debug-types", "-S",
               "-emit-llvm", "-Xclang", "-disable-llvm-passes", "-o", "-", str(source)]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f"{source}:\n{result.stderr[-3000:]}")
    info = DebugInfo(result.stdout)
    structures = {}  # every one by name, used or not: run.mjs reads structures in the heap with them
    for number, (kind, text) in info.nodes.items():
        tag, name = info.field(text, "tag"), info.field(text, "name")
        if name and (tag == "DW_TAG_typedef" and isinstance(info.field(text, "baseType"), int) or tag == "DW_TAG_structure_type"):
            type_ = info.type(number)
            if type_[0] == "s" and size_of(type_):
                structures[name] = type_
    return module or "main", source.stem, [(name, info.variable(node)) for name, node in info.globals], structures


def generate(build, report=False, partial=False):
    """Write state_layout.json into the folder of a build, which has symbols.json. partial: the build may lack variables that state_ignore.json names."""
    addresses = json.loads((build / "symbols.json").read_text())
    files = [f for f in sources() if f.parts[0] == "src" and f.parts[1] != "debug" and str(f) not in REPLACED]
    entries = json.loads(IGNORE.read_text())
    changes = {(e["type"], e.get("member", "")): e.get("as") for e in entries if "type" in e}
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        units = list(pool.map(compile_unit, files))

    found, structures = {}, {}
    for module, unit, variables, its_structures in units:
        structures.update(its_structures)
        for name, type_ in variables:
            found[module, unit, re.sub(r"\.\d+$", "", name)] = type_
    layout, missing = [], []
    for module in ("main", "menus", "game"):
        symbols = console_symbols(module)
        for name, unit, size in symbols:
            plain = re.sub(r"\$\d+$", "", name)
            # A static in a function is "function.name" for Clang and "name$number" for MWCC.
            names = [name] if (module, unit, name) in found else \
                [n for m, u, n in found if m == module and u == unit and "." in n and n.split(".")[-1] == plain]
            if len(names) != 1:
                missing.append((module, unit, name, size, "no C variable" if not names else "several C variables"))
                continue
            type_ = found[module, unit, names[0]]
            places = addresses[module].get(names[0], [])
            if len(places) > 1: # one name for several statics. One place in another unit is a COMMON variable.
                places = [p for p in places if p[2].split(".")[-1] == unit]
            if len(places) != 1:
                missing.append((module, unit, name, size, "not in the C build" if not places else "several addresses"))
                continue
            smaller = min(size, size_of(type_))
            layout.append({"module": module, "name": name, "unit": unit, "size": smaller, "wasm": places[0][0], "type": type_,
                           "runs": clip(join(runs_of(type_, 0, changes)), smaller)})
    # A name that several files use for a static needs the file's name too.
    count = {}
    for entry in layout:
        key = entry["module"], entry["name"]
        count[key] = count.get(key, 0) + 1
    for entry in layout:
        entry["key"] = f"{entry['module']}:{entry['unit'] + '/' if count[entry['module'], entry['name']] > 1 else ''}{entry['name']}"

    by_key, corrections = {entry["key"]: entry for entry in layout}, {}
    for entry in entries:
        if "type" in entry:
            continue
        key, steps, raw = split_path(entry["variable"])
        if key not in by_key and partial:
            continue
        if key not in by_key:
            raise SystemExit(f"state_ignore.json: there is no {key}")
        corrections.setdefault(key, []).append((entry, steps, raw))
    for key, found_entries in corrections.items():
        correct(by_key[key], by_key[key]["type"], found_entries, structures, changes)

    signature = hashlib.sha256(json.dumps([[e["key"], e["size"], e["runs"]] for e in layout]).encode()).hexdigest()[:16]
    types, numbers = [], {}

    def shared(type_):
        """Store each type once: nested types become numbers."""
        if id(type_) not in numbers:
            number = numbers[id(type_)] = len(types)
            types.append(None)
            types[number] = [type_[0], type_[1], shared(type_[2]), type_[3]] if type_[0] == "a" else \
                [*type_[:3], [[m[0], m[1], shared(m[2]), *m[3:]] for m in type_[3]]] if type_[0] in "su" else type_
        return numbers[id(type_)]
    for entry in layout:
        entry["type"] = shared(entry["type"])
    structures = {name: shared(type_) for name, type_ in structures.items()}
    new = build / f"state_layout.{os.getpid()}"
    new.write_text(json.dumps({"signature": signature, "types": types, "variables": layout, "structures": structures}, separators=(",", ":")))
    new.replace(build / "state_layout.json")
    known, lost = sum(e["size"] for e in layout), sum(m[3] for m in missing)
    print(f"state layout: {len(layout)} variables, {known} bytes; left out: {len(missing)} symbols, {lost} bytes", file=sys.stderr)
    if report:
        for module, unit, name, size, reason in sorted(missing, key=lambda m: -m[3]):
            print(f"{module:6} {size:7} {unit}/{name}: {reason}")


def load_types(stored):
    """Undo the sharing: the types of state_layout.json as member_at() takes them."""
    types = [list(t) for t in stored]
    for type_ in types:
        if type_[0] == "a":
            type_[2] = types[type_[2]]
        elif type_[0] in "su":
            type_[3] = [[m[0], m[1], types[m[2]], *m[3:]] for m in type_[3]]
    return types


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Describe the game's variables.")
    parser.add_argument("--build", type=Path, default=ROOT / "build/headless")
    parser.add_argument("--report", action="store_true")
    options = parser.parse_args()
    generate(options.build.resolve(), options.report)
