#!/usr/bin/env python3
"""Swap every file of ZZZZ.dat with platform/common/asset_swap.c and compare with a second description of the formats.

Usage: python3 tests/headless/test_asset_swap.py [--jobs N] [part of a name]

asset_swap.c is compiled to wasm32 and runs in Node.js. asset_view.py says which bytes hold which values. The test fails if
a value was not swapped, was swapped twice, or if any other byte changed. It also reports data that has no known type.
Needs clang with wasm32 and wasm-ld (or CLANG and WASM_LD) and orig/GYQE01/files/ZZZZ.dat, and is skipped without them.
"""

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import asset_view
from check_portable import FLAGS, write_placeholders
import gen_asset_types

ARCHIVE = ROOT / "orig/GYQE01/files/ZZZZ.dat"
SCRIPT = Path(__file__).with_name("asset_swap.mjs")
TARGET = "--target=wasm32-unknown-unknown"
SKIPPED = 77
SOURCE_FILE = re.compile(rb"[\w./ -]{4,}(\0+[\w./ -]{4,})*")  # names from the tools that made the files


def linker():
    path = os.getenv("WASM_LD", "wasm-ld")
    return [path, "wasm-ld"] if Path(path).stem == "zig" else [path]


def missing_requirement():
    clang = os.getenv("CLANG", "clang")
    if not ARCHIVE.is_file():
        return f"{ARCHIVE.relative_to(ROOT)} is missing (see docs/getting_started.md)"
    for tool in ("node", clang, linker()[0]):
        if not shutil.which(tool):
            return f"{tool} was not found"
    if subprocess.run([clang, TARGET, "-x", "c", "-c", "-o", os.devnull, "-"], input=b"int x;", capture_output=True).returncode:
        return f"{clang} cannot compile for wasm32 (set CLANG)"
    return None


def build(work):
    write_placeholders(work / "include")
    subprocess.run([os.getenv("CLANG", "clang"), TARGET, *FLAGS, f"-I{work}/include", "-Iplatform/common", "-O1", "-c",
                    "-o", str(work / "swap.o"), "platform/common/asset_swap.c"], cwd=ROOT, check=True)
    subprocess.run([*linker(), "--no-entry", "--export=assetToHost", "--export=__heap_base", "--import-undefined",
                    "-o", str(work / "swap.wasm"), str(work / "swap.o")], check=True)
    return work / "swap.wasm"


def files():
    """Yield index, name, offset, compressed size, size with flag, and the bits of a distance and a count."""
    index = 0
    for line in gen_asset_types.ASSETS.read_text().splitlines():
        fields = line.split()
        if fields and not line.startswith("#") and fields[0] != "aram_chunk" and not fields[0].startswith("movie/"):
            yield index, fields[0], *(int(field, 0) for field in fields[1:6])
            index += 1


def check(module, group):
    names = {file[0]: file[1] for file in group}
    problems, unexplained, other_model = [], [], 0
    with tempfile.TemporaryDirectory() as folder:
        request = json.dumps([[file[0], *file[2:]] for file in group])
        output = subprocess.run(["node", str(SCRIPT), str(module), str(ARCHIVE), folder], input=request, text=True,
                                capture_output=True, check=True).stdout
        answer = json.loads(output)
        if "Unknown file" not in (answer["unknown"] or ""):
            problems.append(f"an unknown offset gave {answer['unknown']}")
        for index, error in answer["results"]:
            name = names[index]
            before = (Path(folder) / f"{index}.before").read_bytes()
            after = (Path(folder) / f"{index}.after").read_bytes()
            if error:
                problems.append(f"{name}: {error}")
                continue
            try:
                view = asset_view.view(name, before)
            except (asset_view.Mismatch, IndexError, KeyError, ValueError) as reason:
                problems.append(f"{name}: asset_view.py: {type(reason).__name__} {reason}")
                continue
            other_model += view.other_model
            if after != view.expected:
                wrong = [i for i, (a, b) in enumerate(zip(after, view.expected)) if a != b]
                problems.append(f"{name}: {len(wrong)} wrong bytes, the first at {', '.join(hex(i) for i in wrong[:6])}")
            unexplained += [(name, at, size, SOURCE_FILE.fullmatch(before, at, at + size) is not None)
                            for at, size in view.unexplained()]
    return problems, unexplained, len(group), other_model


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("name", nargs="?", default="")
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    if problem := missing_requirement():
        print("SKIPPED: " + problem)
        sys.exit(SKIPPED)
    if gen_asset_types.OUTPUT.read_text() != gen_asset_types.generate():
        sys.exit("asset_types.inc is out of date: run python3 tools/gen_asset_types.py")
    chosen = [file for file in files() if args.name in file[1]]
    groups = [chosen[i::32] for i in range(32) if chosen[i::32]]
    problems, unexplained, count, other_model = [], [], 0, 0
    with tempfile.TemporaryDirectory() as work, ProcessPoolExecutor(args.jobs) as pool:
        module = build(Path(work))
        for bad, gaps, done, others in pool.map(check, [module] * len(groups), groups):
            problems += bad
            unexplained += gaps
            count += done
            other_model += others
    sizes = Counter()
    for name, _, size, text in unexplained:
        if not text:
            sizes[name] += size
    print(f"Without a known type and left alone: {sum(text for *_, text in unexplained)} file names, "
          f"and {sum(sizes.values())} other bytes in {len(sizes)} files")
    for name, size in sizes.most_common(20):
        places = [f"{at:#x}+{length:#x}" for file, at, length, text in unexplained if file == name and not text]
        print(f"  {name}: {size} ({', '.join(places[:4])}{', ...' if len(places) > 4 else ''})")
    print(f"{other_model} vertex copies of morph files fit no model in their file")
    for problem in problems[:60]:
        print(problem)
    print(f"{count} files, {len(problems)} problems")
    sys.exit(bool(problems) or not count)


if __name__ == "__main__":
    main()
