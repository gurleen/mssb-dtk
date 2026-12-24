"""Which functions of the game the scenarios enter, for scenarios.py --coverage. See README.md."""

import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
CONFIG = ROOT / "config/GYQE01"


def game_functions():
    """The functions of each file in src that the original has: {"src/main/x.c": {name: size}}."""
    found = {}
    for module in ("main", "menus", "game"):
        folder = CONFIG if module == "main" else CONFIG / module
        ranges, unit = [], None
        for line in (folder / "splits.txt").read_text().splitlines():
            if re.match(r"\S.*:$", line):
                unit = line[:-1]
            elif match := re.match(r"\s+(\.text|\.init)\s+start:(0x\w+) end:(0x\w+)", line):
                ranges.append((match[1], int(match[2], 16), int(match[3], 16), unit))
        for line in (folder / "symbols.txt").read_text().splitlines():
            match = re.match(r"^(\S+) = (\.\w+):(0x[\da-fA-F]+);.*type:function.*size:(0x[\da-fA-F]+)", line)
            if match:
                address = int(match[3], 16)
                unit = next((u for s, a, b, u in ranges if s == match[2] and a <= address < b), None)
                if unit and unit.startswith(("main/", "menus/", "game/")):
                    found.setdefault(f"src/{unit}", {})[match[1]] = int(match[4], 16)
    return found


def plain(name):
    """A name without what a compiler adds to that of a static function."""
    return re.sub(r"(\$|\.)\d+$", "", name)


def combine(build, results):
    """results: {scenario: its --coverage file}. Returns {file: {function: (size, [the scenarios that enter it])}} and the original's functions that are missing in the C build."""
    built = {file: {plain(name) for name in entry["functions"]} for file, entry in json.loads((build / "coverage.json").read_text()).items()}
    entered = {}
    for scenario, path in results.items():
        for file, names in json.loads(Path(path).read_text()).items():
            for name in names:
                entered.setdefault((file, plain(name)), []).append(scenario)
    files, missing = {}, []
    for file, functions in sorted(game_functions().items()):
        prefix = file.split("/")[1]
        for name, size in functions.items():
            # build_headless.py renames these.
            ours = prefix + name if prefix != "main" and name in ("_prolog", "_epilog", "_unresolved") else plain(name)
            ours = "gameMain" if (file, name) == ("src/main/system/main.c", "main") else ours
            if ours not in built.get(file, ()):
                missing.append(f"{file}: {name}")
            else:
                files.setdefault(file, {})[name] = size, entered.get((file, ours), [])
    return files, missing


def table(rows):
    """Lines of (name, functions entered, functions, bytes entered, bytes)."""
    width = max(len(row[0]) for row in rows)
    lines = [f"{'':{width}}  functions entered        bytes of code in them"]
    for name, some, all_, some_bytes, all_bytes in rows:
        lines.append(f"{name:{width}}  {some:5} of {all_:5}  {100 * some / max(all_, 1):3.0f}%    {some_bytes:8} of {all_bytes:8}  {100 * some_bytes / max(all_bytes, 1):3.0f}%")
    return lines


def count(name, functions):
    done = [size for size, scenarios in functions if scenarios]
    return name, len(done), len(functions), sum(done), sum(size for size, _ in functions)


def report(build, results, output):
    """Write the report to the folder output. Returns the lines of the summary."""
    files, missing = combine(build, results)
    folders = {}
    for file, functions in files.items():
        folders.setdefault(str(Path(file).parent), []).extend(functions.values())
    everything = [entry for functions in files.values() for entry in functions.values()]
    rows = [count(folder, functions) for folder, functions in sorted(folders.items())]
    modules = [count(f"src/{module}", [e for folder, functions in folders.items() if folder.split("/")[1] == module for e in functions])
               for module in ("main", "menus", "game")]
    lines = [f"{len(results)} scenarios: {' '.join(sorted(results))}", "", *table([*modules, count("all", everything)]), "",
             "FOLDERS", *table(rows), "", "FILES", *table([count(file, list(functions.values())) for file, functions in files.items()]), "",
             "NEVER ENTERED, the largest first in each file (size in bytes)"]
    for file, functions in files.items():
        never = sorted(((size, name) for name, (size, scenarios) in functions.items() if not scenarios), reverse=True)
        if never:
            lines += ["", f"{file}: {len(never)} of {len(functions)}", *(f"  {size:6}  {name}" for size, name in never)]
    if missing:
        lines += ["", f"NOT COUNTED: {len(missing)} functions of the original that the C build does not have (platform/headless replaces their file, or the code leaves them out for other compilers)",
                  *(f"  {name}" for name in missing)]
    output.mkdir(parents=True, exist_ok=True)
    new = output / "coverage.txt.new"
    new.write_text("\n".join(lines) + "\n")
    new.replace(output / "coverage.txt")
    new = output / "coverage.json.new"
    new.write_text(json.dumps({file: {name: scenarios for name, (_, scenarios) in functions.items()} for file, functions in files.items()}, indent=1) + "\n")
    new.replace(output / "coverage.json")
    return [*table([*rows, *modules, count("all", everything)]), "",
            f"{output / 'coverage.txt'}: by file, and every function that no scenario enters",
            f"{output / 'coverage.json'}: which scenarios enter each function"]
