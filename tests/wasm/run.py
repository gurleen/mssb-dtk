#!/usr/bin/env python3
"""Run the WebAssembly comparison tests, or only the ones named on the command line."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import time

from harness import SKIPPED

FOLDER = Path(__file__).resolve().parent
TESTS = sorted(p.stem for p in FOLDER.glob("*.py") if p.stem not in ("harness", "run"))
JOBS = 3


def run(name):
    start = time.monotonic()
    result = subprocess.run([sys.executable, FOLDER / f"{name}.py"], stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors="replace")
    return result.returncode, result.stdout.strip(), time.monotonic() - start


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tests", nargs="*", metavar="test", help="a test name, such as pitch_replay")
    names = [Path(name).stem for name in parser.parse_args().tests] or TESTS
    if unknown := sorted(set(names) - set(TESTS)):
        parser.error("unknown test: " + ", ".join(unknown))

    counts = {"PASS": 0, "FAIL": 0, "SKIP": 0}
    with ThreadPoolExecutor(JOBS) as pool:
        for name, (code, output, seconds) in zip(names, pool.map(run, names)):
            status = {0: "PASS", SKIPPED: "SKIP"}.get(code, "FAIL")
            counts[status] += 1
            print(f"{status} {name} ({seconds:.1f} s)")
            print("".join(f"    {line}\n" for line in output.splitlines()), end="", flush=True)
    print(f"{counts['PASS']}/{len(names)} passed, {counts['FAIL']} failed, {counts['SKIP']} skipped")
    return bool(counts["FAIL"])


if __name__ == "__main__":
    sys.exit(main())
