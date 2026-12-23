"""Compile decompiled C and run the original GYQE01 functions for comparison.

Import this module before unicorn. The import stops the test with exit code 77
if a tool or a game file is missing.
"""

import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
CONFIG = ROOT / "config/GYQE01"
GAME = ROOT / "orig/GYQE01"
GAME_FILES = ("sys/main.dol", "files/aaaa.dat", "files/game.rel", "files/menus.rel", "files/debug.rel")
SKIPPED = 77
TARGET = "--target=wasm32-unknown-unknown"

sys.path.insert(0, str(ROOT / "tools"))
from check_portable import FLAGS, write_placeholders


def clang():
    return os.getenv("CLANG", "clang")


def wasm_ld():
    linker = os.getenv("WASM_LD", "wasm-ld")
    return [linker, "wasm-ld"] if Path(linker).stem == "zig" else [linker]


def missing_requirement():
    """Describe the first thing the tests need and cannot find, or return None."""
    for name in GAME_FILES:
        if not (GAME / name).is_file():
            return f"orig/GYQE01/{name} is missing (see docs/getting_started.md)"
    try:
        import unicorn  # noqa: F401
    except ImportError:
        return "the Python package unicorn is not installed"
    if not shutil.which("node"):
        return "node is not installed"
    if not shutil.which(clang()):
        return f"{clang()} was not found (set CLANG)"
    probe = subprocess.run([clang(), TARGET, "-x", "c", "-c", "-o", os.devnull, "-"],
                           input=b"int probe;", capture_output=True)
    if probe.returncode:
        return f"{clang()} cannot compile for wasm32 (set CLANG)"
    if not shutil.which(wasm_ld()[0]):
        return f"{wasm_ld()[0]} was not found (set WASM_LD)"
    return None


if problem := missing_requirement():
    print("SKIPPED: " + problem)
    sys.exit(SKIPPED)

from unicorn import Uc, UC_ARCH_PPC, UC_MODE_BIG_ENDIAN, UC_MODE_PPC32
from unicorn.ppc_const import (
    UC_PPC_REG_1, UC_PPC_REG_2, UC_PPC_REG_3, UC_PPC_REG_13, UC_PPC_REG_FPR1,
    UC_PPC_REG_LR, UC_PPC_REG_MSR, UC_PPC_REG_PC,
)

RETURN_PC = 0x80002000


def compile_wasm(work, sources, exports, *, imports=False):
    """Link source files, given relative to the repository root, into one module.

    Unused functions are dropped, so a file that only supplies a variable can be listed too.
    With imports, functions that no source defines are left for the test to supply.
    """
    extracted = work / "include"
    write_placeholders(extracted)
    objects = []
    for i, source in enumerate(sources):
        objects.append(work / f"unit{i}.o")
        subprocess.run([clang(), TARGET, "-O2", *FLAGS, f"-I{extracted}", "-c", source, "-o", objects[-1]],
                       check=True, cwd=ROOT)

    module = work / "test.wasm"
    options = ["--import-undefined"] if imports else []
    subprocess.run([*wasm_ld(), *options, "--no-entry", "--gc-sections", "--export-memory",
                    *("--export=" + name for name in exports), *objects, "-o", module],
                   check=True, cwd=ROOT)
    return module


def original(path):
    data = (GAME / path).read_bytes()
    name = Path(path).name
    checksum = next(line.split()[0] for line in (CONFIG / "build.sha1").read_text().splitlines()
                    if line.endswith("/" + name))
    if hashlib.sha1(data).hexdigest() != checksum:
        raise ValueError(f"Expected the unmodified GYQE01 {name}")
    return data


class GameCube:
    """Run original routines in isolation with no console devices."""

    def __init__(self):
        dol = original("sys/main.dol")
        symbols = re.findall(r"^(\w+) = \.\w+:(0x[0-9a-fA-F]+);",
                             (CONFIG / "symbols.txt").read_text(), re.MULTILINE)
        self.address = {name: int(value, 16) for name, value in symbols}

        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x80000000, 0x1800000)
        offsets, addresses, lengths = (struct.unpack_from(">18I", dol, i) for i in (0, 0x48, 0x90))
        for offset, address, length in zip(offsets, addresses, lengths):
            if length:
                self.cpu.mem_write(address, dol[offset:offset + length])
        self.cpu.reg_write(UC_PPC_REG_1, 0x817FFF40)   # stack
        self.cpu.reg_write(UC_PPC_REG_2, 0x803D4400)   # .sdata2
        self.cpu.reg_write(UC_PPC_REG_13, 0x803D3740)  # .sdata
        self.cpu.reg_write(UC_PPC_REG_MSR, 0x2040)     # enable floating point

    def load_game(self):
        """Map the original game REL at its in-game address without running startup code."""
        self.load_rel("game", 0x8063EFC0, 0x808610E0)

    def load_rel(self, name, base, bss):
        """Load a single GYQE01 module that imports only the DOL and itself."""
        rel = bytearray(original(f"files/{name}.rel"))
        module, _, _, count, table = struct.unpack_from(">5I", rel)
        imports, size = struct.unpack_from(">II", rel, 0x28)
        offsets = [struct.unpack_from(">I", rel, table + 8 * i)[0] & ~3 for i in range(count)]
        starts = [base + offset for offset in offsets]
        starts[6] = bss
        names = ("", ".text", ".ctors", ".dtors", ".rodata", ".data", ".bss")
        symbols = (CONFIG / name / "symbols.txt").read_text()
        for symbol, section, offset in re.findall(r"^(\w+) = (\.\w+):(0x[\da-fA-F]+);", symbols, re.M):
            self.address[symbol] = starts[names.index(section)] + int(offset, 16)

        for owner, cursor in struct.iter_unpack(">II", rel[imports:imports + size]):
            if owner not in (0, module):
                raise ValueError(f"Unexpected {name} import {owner}")
            position = 0
            while True:
                delta, kind, section, addend = struct.unpack_from(">HBBI", rel, cursor)
                cursor += 8
                if kind == 203:  # R_DOLPHIN_END
                    break
                if kind == 202:  # R_DOLPHIN_SECTION
                    position = offsets[section]
                    continue
                position += delta
                if kind == 201:  # R_DOLPHIN_NOP extends the next patch's distance.
                    continue
                address = addend if owner == 0 else starts[section] + addend
                if kind == 1:  # R_PPC_ADDR32
                    struct.pack_into(">I", rel, position, address)
                elif kind == 4:  # R_PPC_ADDR16_LO
                    struct.pack_into(">H", rel, position, address & 0xFFFF)
                elif kind == 6:  # R_PPC_ADDR16_HA
                    struct.pack_into(">H", rel, position, (address + 0x8000) >> 16)
                elif kind == 10:  # R_PPC_REL24
                    opcode = struct.unpack_from(">I", rel, position)[0] & 0xFC000003
                    displacement = (address - base - position) & 0x03FFFFFC
                    struct.pack_into(">I", rel, position, opcode | displacement)
                else:
                    raise ValueError(f"Unsupported {name} relocation type {kind}")
        self.cpu.mem_write(base, bytes(rel[:imports]))

    def call(self, name, *args, floating=False):
        for i, value in enumerate(args):
            self.cpu.reg_write(UC_PPC_REG_3 + i, value)
        self.cpu.reg_write(UC_PPC_REG_LR, RETURN_PC)
        self.cpu.emu_start(self.address[name], RETURN_PC, count=200000)
        if self.cpu.reg_read(UC_PPC_REG_PC) != RETURN_PC:
            raise RuntimeError(f"{name} did not return")
        if floating:
            value = self.cpu.reg_read(UC_PPC_REG_FPR1)
            return struct.unpack(">d", struct.pack(">Q", value))[0]
        return self.cpu.reg_read(UC_PPC_REG_3)
