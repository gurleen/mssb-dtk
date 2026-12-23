#!/usr/bin/env python3
"""Find the first difference between two state dumps, of reference.py (the original game) and run.mjs (the port).

    python3 tests/headless/compare.py build/reference/dump.jsonl build/headless/dump.jsonl [--context N] [--ignore REGEX] [--all]

Prints every field that differs in the first frame with a difference, and those fields in the frames before it. It also lists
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


def main():
    parser = argparse.ArgumentParser(description="Find the first difference between two state dumps.")
    parser.add_argument("expected", type=Path)
    parser.add_argument("actual", type=Path)
    parser.add_argument("--fields", type=Path, default=HERE / "state_fields.json")
    parser.add_argument("--context", type=int, default=3, help="frames to show before the difference (default 3)")
    parser.add_argument("--ignore", help="leave out the fields whose names match this regular expression")
    parser.add_argument("--all", action="store_true", help="read on to the end and list every field that ever differs")
    args = parser.parse_args()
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
