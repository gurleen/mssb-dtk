#!/usr/bin/env python3

###
# Builds the game as one WebAssembly program without graphics, sound or a
# console: the game's own C, a few C library sources and platform/headless.
# Run it with tests/headless/run.mjs. Needs the headers that a normal build
# (ninja) extracts from the game into build/GYQE01/include.
#
# Usage:
#   python3 tools/build_headless.py [--build DIR] [--debug]
#
# --build puts the result elsewhere than in build/headless, and "run.mjs --build DIR" runs it.
# --debug reports undefined behaviour that UBSan finds, once for each place. It does not fuse
#   multiply-adds, so its results drift away from the console's.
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


def compile_unit(source, output, extra, debug):
    """Compile a C file to an object. LLVM's text form lies between, for multiply_add to change."""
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
        optimise = [clang, *flags, "-O1", "-finline-functions", "-mllvm", "-sink-common-insts=false", "-Wno-override-module", *emit, "-x", "ir", "-"]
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
    parser.add_argument("--build", type=Path, default=OUTPUT)
    parser.add_argument("--debug", action="store_true")
    args = parser.parse_args()
    if not EXTRACTED.exists():
        raise SystemExit("Run ninja first: it extracts headers from the game.")

    # Two builds at the same time each have their own directory. The last one stays.
    output = args.build.resolve()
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
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        # The linker lays variables out in this order, so each module's lie between its two edges.
        linked = list(pool.map(lambda job: compile_unit(*job, args.debug), jobs))

    linker = os.getenv("WASM_LD", "wasm-ld")
    command = [linker, "wasm-ld"] if Path(linker).stem == "zig" else [linker]
    module, map_file = work / "game.wasm", work / "game.map"
    run([*command, "--no-entry", "--export=gameMain", "--export-memory", "--fatal-warnings", "--no-gc-sections", "--stack-first",
         "-z", "stack-size=1048576", f"--Map={map_file}", "--error-limit=0", "-o", str(module), *map(str, linked)], "wasm-ld")
    found = symbols(map_file)
    (work / "symbols.json").write_text(json.dumps(found, separators=(",", ":")))
    gen_state_layout.generate(work)
    shutil.rmtree(output / "obj", ignore_errors=True)
    for file in work.iterdir():
        file.replace(output / file.name)
    print(f"{output / module.name}: {len(jobs)} files, {sum(map(len, found.values()))} variables", file=sys.stderr)


if __name__ == "__main__":
    main()
