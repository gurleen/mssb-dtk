#!/usr/bin/env python3
"""Find the first difference between two state dumps, of reference.py (the original game) and run.mjs (the port).

    python3 tests/headless/compare.py build/reference/dump.jsonl build/headless/dump.jsonl [--context N] [--ignore REGEX] [--all]

    python3 tests/headless/compare.py build/reference/a.hash build/headless/a.hash
    python3 tests/headless/compare.py build/reference/a.state build/headless/a.state [--symbol NAME]

The first form takes files of --dump, the second of --state-hash and the third of --state-dump.

For --dump: prints every field that differs in the first frame with a difference, and those fields in the frames before it. It also lists
which fields part later, by frame: with one cause they follow from the first. Exits with 1 when the dumps differ.
A dump that ends earlier is compared as far as it goes.
"""

import argparse
import collections
import json
from pathlib import Path
import re
import struct
import sys
from itertools import zip_longest

import state

HERE = Path(__file__).resolve().parent


def as_list(value):
    return value if isinstance(value, list) else [value]


def shown(value, kind):
    if kind != "f32":
        return str(value)
    number, = struct.unpack(">f", struct.pack(">I", value))
    return f"{number:.9g} ({value:08X})"


def distance(a, b):
    """How many representable numbers lie between two floats, given as bits."""
    a, b = (value if value < 0x80000000 else 0x80000000 - value for value in (a, b))
    return abs(a - b)


def differences(expected, actual, kinds, ignore):
    """(field, index or None, expected, actual) of each value that differs."""
    found = []
    for name in expected.keys() | actual.keys():
        if ignore and ignore.search(name):
            continue
        if name not in expected or name not in actual:
            raise SystemExit(f"{name} is in one dump only: they were made with different field lists")
        if expected[name] != actual[name]:
            pairs = zip_longest(as_list(expected[name]), as_list(actual[name]))
            many = isinstance(expected[name], list)
            found += [(name, i if many else None, a, b) for i, (a, b) in enumerate(pairs) if a != b]
    order = {name: i for i, name in enumerate(kinds)}
    return sorted(found, key=lambda item: (order.get(item[0], len(order)), item[1] or 0))


def show_hashes(expected, actual, everything):
    last, found = state.compare_hashes(expected, actual)
    if not found:
        print(f"all variables are equal in {last} video frames")
        return 0
    order = sorted(found.items(), key=lambda item: item[1][0])
    print(f"{len(found)} variables differ in {last} video frames, first in retrace {order[0][1][0]}:")
    for key, (first, count) in order[:None if everything else 40]:
        print(f"  from retrace {first}, in {count} of them: {key}")
    if len(order) > 40 and not everything:
        print(f"  and {len(order) - 40} more (--all)")
    print(f"For their members: run both programs again with --state-dump {order[0][1][0]}:FILE and compare the two files.")
    return 1


def show_dumps(expected, actual, layout, symbol, everything):
    count = collections.Counter()
    for key, member, offset, a, b in state.compare_dumps(expected, actual, state.Layout(layout), symbol):
        count[key] += 1
        if count[key] <= 12 or everything or symbol:
            print(f"  {key}{member} (+0x{offset:X}): expected {a}, got {b}")
        elif count[key] == 13:
            print(f"  {key}: and more (--symbol {key})")
    print(f"{sum(count.values())} numbers differ in {len(count)} variables")
    return int(bool(count))


def suggest(expected, actual, layout):
    """Print entries for state_ignore.json where the bytes of both sides suggest another type than the C code has."""
    layout = state.Layout(layout)
    left, right = (json.loads(Path(path).read_text())["variables"] for path in (expected, actual))
    for key, member, first, count, kind in state.other_types(left, right, layout):
        print(json.dumps({"variable": f"{key}{member}" if member else f"{key}+0x{first:X},{count}", "as": kind, "reason": "TODO"}) + ",")


def main():
    parser = argparse.ArgumentParser(description="Find the first difference between two state dumps.")
    parser.add_argument("expected", type=Path)
    parser.add_argument("actual", type=Path)
    parser.add_argument("--fields", type=Path, default=HERE / "state_fields.json")
    parser.add_argument("--context", type=int, default=3, help="frames to show before the difference (default 3)")
    parser.add_argument("--ignore", help="leave out the fields whose names match this regular expression")
    parser.add_argument("--all", action="store_true", help="read on to the end and list every field that ever differs")
    parser.add_argument("--symbol", help="for --state-dump files: show all of this variable's differences, and no other's")
    parser.add_argument("--layout", type=Path, default=HERE.parents[1] / "build/headless/state_layout.json", help="for --state-dump files")
    parser.add_argument("--suggest", action="store_true", help="for --state-dump files: print entries for state_ignore.json that would explain differences")
    args = parser.parse_args()
    with open(args.expected) as file:
        start = file.read(300)
    if start.startswith('{"signature"'):
        if args.suggest:
            return suggest(args.expected, args.actual, args.layout)
        if '"retrace"' in start:
            return show_dumps(args.expected, args.actual, args.layout, args.symbol, args.all)
        return show_hashes(args.expected, args.actual, args.all)
    kinds = {field["name"]: field["type"] for field in json.loads(args.fields.read_text())}
    ignore = re.compile(args.ignore) if args.ignore else None

    before, first, later, count = collections.deque(maxlen=args.context), None, {}, 0
    with open(args.expected) as left, open(args.actual) as right:
        for left_line, right_line in zip(left, right):
            count += 1
            if left_line == right_line and first is None:
                before.append((left_line, right_line))
                continue
            a, b = json.loads(left_line), json.loads(right_line)
            if a["frame"] != b["frame"]:
                raise SystemExit(f"line {count}: frame {a['frame']} against frame {b['frame']}")
            found = differences(a["values"], b["values"], kinds, ignore)
            if first is None and not found:
                before.append((left_line, right_line))
                continue
            if first is None:
                first = a["frame"], found
            for name, *_ in found:
                later.setdefault(name, a["frame"])
            if not args.all and a["frame"] >= first[0] + 30:
                break
        else:
            ends = [bool(next(file, None)) for file in (left, right)]
            if any(ends):
                print(f"{(args.expected, args.actual)[ends.index(False)]} ends after {count} frames, the other goes on")

    if count == 0:
        raise SystemExit("nothing to compare")
    if first is None:
        print(f"{count} frames are equal")
        return 0

    frame, found = first
    print(f"The first difference is in frame {frame}: {len(found)} values")
    history = [(json.loads(a), json.loads(b)) for a, b in before]
    for name, index, a, b in found[:40]:
        kind = kinds.get(name)
        apart = f", {distance(a, b)} steps apart" if kind == "f32" and None not in (a, b) else ""
        label = name if index is None else f"{name}[{index}]"
        print(f"  {label}: expected {shown(a, kind)}, got {shown(b, kind)}{apart}")
        past = [as_list(line["values"][name])[index or 0] for line, _ in history]
        if past:
            print(f"      equal before: {', '.join(shown(value, kind) for value in past)}")
    if len(found) > 40:
        print(f"  and {len(found) - 40} more")
    after = [(when, name) for name, when in later.items() if when > frame]
    if after:
        print("Then:")
        for when, name in after[:None if args.all else 40]:
            print(f"  frame {when}: {name}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
