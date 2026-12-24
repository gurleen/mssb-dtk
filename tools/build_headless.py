#!/usr/bin/env python3

###
# Builds the game as one WebAssembly program without graphics, sound or a
# console: the game's own C, a few C library sources and platform/headless.
# Run it with tests/headless/run.mjs. Needs the headers that a normal build
# (ninja) extracts from the game into build/GYQE01/include.
#
# Usage:
#   python3 tools/build_headless.py [--build DIR] [--debug] [--coverage] [--jobs N]
#
# --build puts the result elsewhere than in build/headless, and "run.mjs --build DIR" runs it.
# --debug reports undefined behaviour that UBSan finds, once for each place. It does not fuse
#   multiply-adds, so its results drift away from the console's.
# --coverage writes to build/headless-coverage a program that remembers which functions ran, for
#   "tests/headless/scenarios.py --coverage". Do not compare its results: the marks can change what gets joined and inlined.
# CLANG and WASM_LD override the tools. WASM_LD may be the zig executable.
###

import argparse
import atexit
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

from check_portable import FLAGS, MODULES, ROOT, sources
import gen_state_layout
import multiply_add

OUTPUT = ROOT / "build/headless"
COVERAGE_OUTPUT = ROOT / "build/headless-coverage"
EXTRACTED = ROOT / "build/GYQE01/include"
TARGET = "wasm32-unknown-unknown"
MSL = "libs/PowerPC_EABI_Support/src/MSL_C"
LIBRARY = [
    *(f"{MSL}/MSL_Common/{name}.c" for name in ("rand", "float")),
    "libs/Dolphin/src/gd/GDTexture.c", "libs/Dolphin/src/pad/Padclamp.c",
]
# platform/headless does the work of these.
REPLACED = ("src/main/file/dvdsys.c", "src/main/file/disk_read.c")
# w_pow.c and w_atan2.c call the function they wrap without its arguments. clib.c has both, and a shorter sqrt.
NOT_MATHS = ("w_pow.c", "w_atan2.c", "e_sqrt.c", "e_fmod.c", "w_fmod.c")
LINKED_MODULES = ("menus", "game")
# The program calls this function and then reports a simulated frame. Renaming it in the compiled code leaves src alone.
FRAME = "simulate1FrameOfTheGame"


def run(command, name, text=None):
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, input=text)
    if result.returncode:
        raise SystemExit(f"{name}:\n{result.stderr[-4000:]}")
    return result.stdout


def keep_statics(text):
    """Name every static variable in llvm.compiler.used. Otherwise the optimiser splits, shrinks or drops some of them, and
    they could not be compared with the original's."""
    names = re.findall(r"^@(\S+) = internal (?:unnamed_addr )?global ", text, re.M)
    if names and "@llvm.compiler.used" not in text:
        text += f"\n@llvm.compiler.used = appending global [{len(names)} x ptr] [{', '.join('ptr @' + n for n in names)}], section \"llvm.metadata\"\n"
    return text


def marks_name(source):
    return "covered." + source.with_suffix("").as_posix()


def add_marks(text, source):
    """Make each function set a byte of its own when it is entered. Runs before the optimiser, so inlined functions count too.
    Returns the new text and the names of the functions, in the order of the bytes."""
    names, lines, waiting = [], [], None
    for line in text.splitlines():
        if waiting is not None and not re.match(r"[\w.$-]+:|\s*#dbg_|\s*$", line):
            lines.append(waiting)
            waiting = None
        lines.append(line)
        match = re.match(r'define (?!available_externally).*?@"?([^"( ]+)"?\(.*\{$', line)
        if match:
            waiting = f'  store volatile i8 1, ptr getelementptr (i8, ptr @"{marks_name(source)}", i32 {len(names)}), align 1'
            names.append(match[1])
    if names:
        lines.append(f'@"{marks_name(source)}" = external global [{len(names)} x i8]')
    return "\n".join(lines) + "\n", names


def compile_marks(functions, output):
    """Define the bytes. They are not in the objects of the files, because the variables of a module start again when it loads."""
    listing = output.with_suffix(".ll")
    listing.write_text(f'target triple = "{TARGET}"\n' + "".join(
        f'@"{marks_name(source)}" = global [{len(names)} x i8] zeroinitializer, align 1\n' for source, names in functions.items()))
    run([os.getenv("CLANG", "clang"), f"--target={TARGET}", "-Wno-override-module", "-fdata-sections", "-c", "-o", str(output), str(listing)], "coverage")
    return output


def compile_unit(source, output, extra, debug, functions=None):
    """Compile a C file to an object. LLVM's text form lies between, for multiply_add to change.
    functions: a dictionary that gets the names of the functions, for --coverage."""
    module = source.parts[1] if source.parts[0] == "src" and source.parts[1] in MODULES else None
    flags = [f"--target={TARGET}", "-mbulk-memory", "-mnontrapping-fptoint"]
    front = [*flags, *FLAGS, "-ffp-contract=off", f"-I{EXTRACTED}", "-Iplatform/include", "-Iplatform/common", *extra]
    if module:
        front += [f"-D{name}={module}{name}" for name in ("_prolog", "_epilog", "_unresolved")]
    if source.name == "main.c" and source.parts[:2] == ("src", "main"):
        front += ["-Dmain=gameMain"]
    if "Double_precision" in source.parts:
        front += ["-D__fabs=__builtin_fabs"]
    if source.parts[0] == "platform":
        front += ["-Wall", "-Werror=undef"]
    if debug:
        front += ["-fsanitize=undefined", "-fno-sanitize=alignment,function,shift,signed-integer-overflow", "-fsanitize-recover=undefined", "-mllvm", "-inlinehint-threshold=20000"]
    clang = os.getenv("CLANG", "clang")
    emit = ["-S", "-emit-llvm", "-o", "-"]
    if debug or source.parts[0] == "platform":
        text = run([clang, *front, "-O1", "-finline-functions", *emit, str(source)], source)
    else:
        text = run([clang, *front, "-O1", "-Xclang", "-disable-llvm-passes", *emit, str(source)], source)
        if functions is not None and source.parts[0] == "src":
            text, names = add_marks(text, source)
            if names:
                functions[source] = names
        optimise = [clang, *flags, "-O1", "-finline-functions", "-mllvm", "-sink-common-insts=false", "-mllvm", "-hoist-common-insts=false", "-Wno-override-module", *emit, "-x", "ir", "-"]
        text = multiply_add.fuse(run(optimise, source, multiply_add.mark(keep_statics(text))))
    if source.parts[0] == "src" and (f"define hidden void @{FRAME}(" in text or f"define void @{FRAME}(" in text):
        text = re.sub(rf"^(define (?:hidden )?void )@{FRAME}\(", r"\1@gameSimulate1Frame(", text, flags=re.M)
        text += f"\ndeclare void @{FRAME}()\n"
    listing = output.with_suffix(".ll")
    listing.write_text(text)
    run([clang, *flags, "-O1", "-Wno-override-module", "-c", "-o", str(output), str(listing)], source)
    return output


def symbols(map_file):
    """Read the address and size of every variable from the linker's map. A static has the name of its section. Of a variable
    that several files define (COMMON in types.h) the map has all copies, but names the symbol only under the one in use."""
    found, module = {}, "main"
    lines = map_file.read_text().splitlines()
    for line, following in zip(lines, [*lines[1:], ""]):
        match = re.match(r"\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+(\S.*)$", line)
        if not match:
            continue
        section = re.match(r"(\S+?):\(\.(?:data|bss|rodata)\.(\S+)\)$", match[3])
        if section:
            path, name = section.groups()
            if following.split()[-1:] != [name]:
                continue
            module = next((m for m in MODULES if f"/src.{m}." in path), "main" if "/src.main." in path else "platform")
            unit = Path(path).stem
            found.setdefault(module, {}).setdefault(name, []).append([int(match[1], 16), int(match[2], 16), unit])
    return found


def main():
    parser = argparse.ArgumentParser(description="Build the game without a console.")
    parser.add_argument("--build", type=Path)
    parser.add_argument("--debug", action="store_true")
    parser.add_argument("--coverage", action="store_true")
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    args = parser.parse_args()
    if args.debug and args.coverage:
        raise SystemExit("--debug or --coverage, not both")
    if not EXTRACTED.exists():
        raise SystemExit("Run ninja first: it extracts headers from the game.")

    # Two builds at the same time each have their own directory. The last one stays.
    output = (args.build or (COVERAGE_OUTPUT if args.coverage else OUTPUT)).resolve()
    work = output / f"build-{os.getpid()}"
    atexit.register(shutil.rmtree, work, ignore_errors=True)
    objects = work / "obj"
    objects.mkdir(parents=True)
    maths = [f"{MSL}/MSL_Common_Embedded/Math/Double_precision/{p.name}"
             for p in sorted((ROOT / MSL / "MSL_Common_Embedded/Math/Double_precision").glob("*.c")) if p.name not in NOT_MATHS]
    platform = [p.relative_to(ROOT) for p in sorted((ROOT / "platform").rglob("*.c")) if p.name != "module_edge.c"]
    files = [f for f in sources() if str(f) not in REPLACED and f.parts[1] != "debug"]
    main_files = [f for f in files if f.parts[1] not in MODULES] + [Path(f) for f in LIBRARY + maths] + platform

    jobs = [(f, objects / (".".join(f.with_suffix("").parts) + ".o"), []) for f in main_files]
    edge = Path("platform/headless/module_edge.c")
    for module in LINKED_MODULES:
        jobs.append((edge, objects / f"{module}.start.o", [f"-DMODULE={module}", "-DEDGE=Start"]))
        jobs += [(f, objects / (".".join(f.with_suffix("").parts) + ".o"), []) for f in files if f.parts[1] == module]
        jobs.append((edge, objects / f"{module}.end.o", [f"-DMODULE={module}", "-DEDGE=End"]))
    functions = {} if args.coverage else None
    with ThreadPoolExecutor(args.jobs) as pool:
        # The linker lays variables out in this order, so each module's lie between its two edges.
        linked = list(pool.map(lambda job: compile_unit(*job, args.debug, functions), jobs))
    if functions:
        linked.insert(0, compile_marks(functions, objects / "coverage.o"))

    linker = os.getenv("WASM_LD", "wasm-ld")
    command = [linker, "wasm-ld"] if Path(linker).stem == "zig" else [linker]
    module, map_file = work / "game.wasm", work / "game.map"
    run([*command, "--no-entry", "--export=gameMain", "--export-memory", "--fatal-warnings", "--no-gc-sections", "--stack-first",
         "-z", "stack-size=1048576", f"--Map={map_file}", "--error-limit=0", "-o", str(module), *map(str, linked)], "wasm-ld")
    found = symbols(map_file)
    if functions:
        marks = found["platform"]
        (work / "coverage.json").write_text(json.dumps({
            source.as_posix(): {"address": marks[marks_name(source)][0][0], "functions": names} for source, names in sorted(functions.items())}))
    (work / "symbols.json").write_text(json.dumps(found, separators=(",", ":")))
    gen_state_layout.generate(work, partial=args.debug)  # --debug drops the variables that nothing uses
    shutil.rmtree(output / "obj", ignore_errors=True)
    for file in work.iterdir():
        file.replace(output / file.name)
    print(f"{output / module.name}: {len(jobs)} files, {sum(map(len, found.values()))} variables", file=sys.stderr)


if __name__ == "__main__":
    main()
