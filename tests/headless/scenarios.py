#!/usr/bin/env python3
"""Play the scripts of tests/headless/scenarios in the original game and in the C build, and compare all variables. See README.md.

    python3 tests/headless/scenarios.py [NAME ...] [--build DIR] [--jobs N]

NAME is a scenario ("title_to_menu") or a .pad file anywhere. Default: all of tests/headless/scenarios.
The original's hashes are kept in build/reference/scenarios, since they only change with the script, the list of variables
and reference.py. Several copies of this program can run at the same time.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SCENARIOS = HERE / "scenarios"
KEPT = ROOT / "build/reference/scenarios"
GAME = ROOT / "orig/GYQE01"
GAME_FILES = ("sys/main.dol", "files/menus.rel", "files/game.rel", "files/aaaa.dat", "files/ZZZZ.dat")
REFERENCE_CODE = ("reference.py", "gekko.c", "state.py", "pads.py")
SHOWN = 30
printing = threading.Lock()


def run(command):
    """Returns (whether it worked, the last lines it printed)."""
    result = subprocess.run([str(part) for part in command], cwd=ROOT, capture_output=True, text=True)
    lines = (result.stdout + result.stderr).strip().splitlines()
    return result.returncode == 0, lines


def original(script, layout, extra):
    return run([sys.executable, HERE / "reference.py", "--quiet", "--input", script, "--layout", layout, *extra])


def port(script, layout, build, extra):
    return run(["node", HERE / "run.mjs", "--quiet", "--input", script, "--layout", layout, "--build", build, *extra])


def key_of(script, signature):
    """Names what the original's hashes depend on. Comments and "allow" lines in the script do not count."""
    lines = (line.split("#")[0].split() for line in script.read_text().splitlines() if not line.startswith("allow"))
    digest = hashlib.sha256(json.dumps([signature, [line for line in lines if line]]).encode())
    for name in REFERENCE_CODE:
        digest.update((HERE / name).read_bytes())
    return digest.hexdigest()[:20]


def original_hashes(script, layout, signature, folder):
    """Returns (file, "" or what went wrong)."""
    kept = KEPT / f"{script.stem}-{key_of(script, signature)}.hash"
    if kept.exists():
        return kept, ""
    new = folder / "original.hash"
    worked, lines = original(script, layout, ["--state-hash", new])
    if not worked:
        return new, "\n".join(lines[-12:])
    KEPT.mkdir(parents=True, exist_ok=True)
    place = kept.with_suffix(f".{os.getpid()}")
    shutil.copyfile(new, place)
    place.replace(kept)
    for old in KEPT.glob(f"{script.stem}-{'?' * 20}.hash"):
        if old != kept and old.stat().st_mtime < kept.stat().st_mtime - 7 * 86400:
            old.unlink(missing_ok=True)
    return kept, ""


def play(script, build, layout_file, layout, folder):
    """Returns (passed, report)."""
    import pads
    import state
    folder = folder / f"{script.stem}-{os.urandom(4).hex()}"
    folder.mkdir()
    worked, lines = port(script, layout_file, build, ["--state-hash", folder / "port.hash"])
    report = [] if worked else ["  the C build stopped:", *("    " + line for line in lines[-12:])]
    kept, trouble = original_hashes(script, layout_file, layout.signature, folder)
    if trouble:
        report += ["  the original stopped:", *("    " + line for line in trouble.splitlines())]
    if not (folder / "port.hash").exists() or not kept.exists():
        return False, "\n".join(report)
    last, found = state.compare_hashes(kept, folder / "port.hash", pads.Script(script).allowed)
    if not found and not report:
        return True, f"{last} video frames"
    if not found:
        return False, "\n".join([*report, f"  all variables are equal in {last} video frames before that"])

    order = sorted(found.items(), key=lambda item: item[1][0])
    first = order[0][1][0]
    report.append(f"  {len(found)} of {len(layout.variables)} variables differ, first in retrace {first} of {last}:")
    report += [f"    from retrace {start}, in {count} of them: {key}" for key, (start, count) in order[:SHOWN]]
    if len(order) > SHOWN:
        report.append(f"    and {len(order) - SHOWN} more")
    dumps = [folder / "original.state", folder / "port.state"]
    original(script, layout_file, ["--retraces", first, "--state-dump", f"{first}:{dumps[0]}"])
    port(script, layout_file, build, ["--retraces", first, "--state-dump", f"{first}:{dumps[1]}"])
    if all(dump.exists() for dump in dumps):
        report.append(f"  In retrace {first}:")
        members = list(state.compare_dumps(*dumps, layout, None))
        report += [f"    {key}{member} (+0x{offset:X}): expected {a}, got {b}" for key, member, offset, a, b in members[:SHOWN]]
        if len(members) > SHOWN:
            report.append(f"    and {len(members) - SHOWN} more")
        left, right = (json.loads(dump.read_text())["variables"] for dump in dumps)
        hidden = [item for item in state.other_types(left, right, layout) if item[4] in ("pointer", "u8", "u16", "u32", "mixed")]
        if hidden:
            report.append("  These may only have another type than the C code says. If the code confirms it, add to state_ignore.json:")
            for key, member, at, count, kind in hidden[:SHOWN]:
                name = f"{key}{member}" if member else f"{key}+0x{at:X},{count}"
                report.append("    " + json.dumps({"variable": name, "as": "any" if kind == "mixed" else kind, "reason": "TODO"}) + ",")
    return False, "\n".join(report)


def newest(*places):
    return max((file.stat().st_mtime for place in places for file in (ROOT / place).rglob("*") if file.suffix in (".c", ".h")), default=0)


def main():
    parser = argparse.ArgumentParser(description="Compare the C build with the original in scripted games.")
    parser.add_argument("names", nargs="*", metavar="NAME")
    parser.add_argument("--build", type=Path, default=ROOT / "build/headless", help="the folder of tools/build_headless.py (default build/headless)")
    parser.add_argument("--jobs", type=int, default=3, help="how many scenarios to play at a time (default 3)")
    args = parser.parse_args()

    missing = [str(GAME / name) for name in GAME_FILES if not (GAME / name).exists()]
    missing += [name for name, there in (("the Python package unicorn", importlib.util.find_spec("unicorn")), ("node", shutil.which("node")),
                                         (f"{args.build}/game.wasm (tools/build_headless.py)", (args.build / "game.wasm").exists())) if not there]
    if missing:
        print(f"SKIPPED: needs {', '.join(missing)}")
        return 77
    scripts = [SCENARIOS / f"{name}.pad" if (SCENARIOS / f"{name}.pad").exists() else Path(name).resolve() for name in args.names] or sorted(SCENARIOS.glob("*.pad"))
    for script in scripts:
        if not script.is_file():
            raise SystemExit(f"There is no scenario {script}")

    sys.path.insert(0, str(ROOT / "tools"))
    import gen_state_layout
    import state
    build = args.build.resolve()
    if newest("src", "include", "platform") > (build / "game.wasm").stat().st_mtime:
        print("Note: the C code is newer than the build. tools/build_headless.py brings it up to date.")
    layout_file = build / "state_layout.json"
    makers = HERE / "state_ignore.json", ROOT / "tools/gen_state_layout.py"
    if not layout_file.exists() or max(file.stat().st_mtime for file in makers) > layout_file.stat().st_mtime:
        gen_state_layout.generate(build)
    failed = 0
    with tempfile.TemporaryDirectory(prefix="mssb-scenarios-") as folder, ThreadPoolExecutor(args.jobs) as pool:
        # The programs read a copy, so that a new layout from another copy of this program does no harm.
        copy = Path(folder) / "state_layout.json"
        shutil.copyfile(layout_file, copy)
        layout = state.Layout(copy)

        def job(script):
            try:
                passed, report = play(script, build, copy, layout, Path(folder))
            except (Exception, SystemExit) as error:
                passed, report = False, f"  {type(error).__name__}: {error}"
            with printing:
                print(f"PASS {script.stem}: {report}" if passed else f"FAIL {script.stem}\n{report}", flush=True)
            return passed
        failed = sum(not passed for passed in pool.map(job, scripts))
    print(f"{len(scripts) - failed} of {len(scripts)} scenarios are equal")
    return int(failed > 0)


if __name__ == "__main__":
    sys.exit(main())
