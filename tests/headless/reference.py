#!/usr/bin/env python3
"""Run the original GYQE01 program without a console, up to and through the demo match, and write down its state.

The original main.dol, menus.rel and game.rel run in Unicorn, a PowerPC emulator. The SDK functions that need
hardware are replaced by the behaviour of platform/headless, so that both runs see the same world. See README.md.

    python3 tests/headless/reference.py --frames 600 --dump build/reference/dump.jsonl
"""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import time

try:
    import unicorn
except ImportError:
    print("SKIPPED: needs the Python package unicorn")
    sys.exit(77)
from unicorn import Uc, UC_ARCH_PPC, UC_HOOK_BLOCK, UC_HOOK_MEM_WRITE, UC_MODE_BIG_ENDIAN, UC_MODE_PPC32
from unicorn import ppc_const as ppc
from unicorn.unicorn_py3 import unicorn as binding

import cards
import pads
import state

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CONFIG = ROOT / "config/GYQE01"
GAME = ROOT / "orig/GYQE01"
OUTPUT = ROOT / "build/reference"

RAM, RAM_SIZE = 0x80000000, 0x2000000  # more than the console's 24 MB
ARENA_LOW, ARENA_HIGH = 0x80400000, 0x81C00000
RETURN = 0x81FFFF00  # an address that ends a call from here
FIFO = 0xCC000000
LOCKED_CACHE = 0xE0000000
STACK, SMALL_DATA_2, SMALL_DATA = 0x803F0000, 0x803D4400, 0x803D3740
ARAM_SIZE = 0x1000000
CLOCK_START, TICKS_PER_RETRACE = 0x0010_0000_0000_0000, 675000
NONE = 0xFFFFFFFF
FRAME = "simulate1FrameOfTheGame"
MODULES = {2: "menus", 3: "game"}
LOAD_STEP = 4  # of g_SimulationControl
SCORE_FIELDS = (("i", 0), ("B", 0xAD), ("h", 4), ("h", 0x2A))  # of g_Scores: inning, half, runs of both teams
DISC_FILES = {1: "aaaa.dat", 2: "ZZZZ.dat"}

OTHER_FILE = 3  # the entry number of every other file, such as the streamed songs

# Unused opcodes that stand for instructions which must leave Unicorn. gekko.c has the same numbers.
T_HOST, T_FRSQRTE, T_FRES, T_FCTIWZ, T_MADDS, T_MTGQR = 1, 2, 5, 6, 9, 22
BLR, NOP = 0x4E800020, 0x60000000

# The behaviour of platform/headless, by the value returned. None: a function without a result.
RETURNS = {
    None: """AIInit AIInitDMA AIResetStreamSampleCount AISetStreamPlayState AISetStreamTrigger AISetStreamVolLeft
        AISetStreamVolRight ARQInit ARQFlushQueue ARQSetChunkSize DCFlushRange DCFlushRangeNoSync DCInvalidateRange
        DCStoreRange DCStoreRangeNoSync DVDDumpWaitingQueue DVDInit
        GXBegin GXCallDisplayList GXClearGPMetric GXClearPixMetric GXClearVCacheMetric GXClearVtxDesc GXCopyDisp GXCopyTex
        GXDrawDone GXDrawSphere1 GXFlush GXInvalidateTexAll GXInvalidateVtxCache GXLoadLightObjImm GXLoadNrmMtxImm
        GXLoadPosMtxImm GXLoadTexMtxImm GXLoadTexObj GXLoadTlut GXPixModeSync GXSetAlphaCompare GXSetAlphaUpdate GXSetArray
        GXSetBlendMode GXSetChanAmbColor GXSetChanCtrl GXSetChanMatColor GXSetColorUpdate GXSetCopyClear GXSetCopyFilter
        GXSetCurrentMtx GXSetDispCopyDst GXSetDispCopyGamma GXSetDispCopySrc GXSetFog GXSetGPMetric GXSetIndTexCoordScale
        GXSetIndTexMtx GXSetIndTexOrder GXSetNumChans GXSetNumIndStages GXSetNumTevStages GXSetNumTexGens GXSetPixelFmt
        GXSetScissorBoxOffset GXSetTevAlphaIn GXSetTevAlphaOp GXSetTevColor GXSetTevColorIn GXSetTevColorOp GXSetTevDirect
        GXSetTevIndWarp GXSetTevKColor GXSetTevKColorSel GXSetTevOp GXSetTevOrder GXSetTexCoordGen2
        GXSetTexCoordScaleManually GXSetTexCopyDst GXSetTexCopySrc GXSetVCacheMetric GXSetVtxAttrFmt GXSetVtxDesc
        GXSetVtxDescv GXSetZCompLoc GXSetZMode
        LCEnable LCQueueWait OSCancelThread OSSetProgressiveMode OSSetSoundMode PADControlMotor PPCSync SISetSamplingRate
        StartThreadForReadingFromDisk VIConfigure VIFlush VIInit VISetBlack VISetNextFrameBuffer
        handleDVDCancelAndARQRemoval sndAuxCallbackChorus sndAuxCallbackReverbHI sndMasterVolume sndOutputMode sndQuit
        sndSeqStop sndSeqVolume sndSetAuxProcessingCallbacks sndSetHooks sndSilence sndVolume""",
    0: """AIGetDMAStartAddr AIGetDSPSampleRate AIRegisterDMACallback AIRegisterStreamCallback ARQRemoveOwnerRequest
        DVDGetCommandBlockStatus DVDGetDriveStatus GXReadGP0Metric GXReadGP1Metric GXSetDispCopyYScale
        OSGetProgressiveMode OSGetResetButtonState OSGetResetCode OSIsThreadSuspended OSReceiveMessage
        OSSignalSemaphore OSSuspendThread PPCMfhid2 VIGetDTVStatus VIGetNextField VIGetTvFormat setDiskReadTimeout
        sndAddEmitter sndAddListener sndCheckEmitter sndFXCtrl sndFXCtrl14 sndFXKeyOff sndInit sndRemoveEmitter
        sndRemoveListener sndSeqGetValid sndSeqLoop sndUpdateEmitter sndUpdateListener""",
    1: """DVDCheckDisk DVDClose OSCreateThread OSDisableInterrupts OSEnableInterrupts OSGetSoundMode OSRestoreInterrupts
        OSResumeThread OSWaitSemaphore PADInit PADRecalibrate PADReset sndAuxCallbackPrepareChorus
        sndAuxCallbackPrepareReverbHI sndPopGroup sndPushGroup""",
    0x4000: "ARInit",
    NONE: "sndFXCheck sndFXStartEx sndSeqPlayEx",
    ARENA_HIGH: "GXInit GXSetCurrentGXThread GXGetCurrentGXThread OSGetCurrentThread",  # any address outside the arena
}

# Everything that is neither here nor a do_ function below nor in cards.py runs as it is in the original: the matrix and quaternion library,
# the C library, OSLink, the GX functions that only compute, and so on. What they write to the FIFO goes to plain memory.


class Stopped(Exception):
    """The run has reached the end that the arguments ask for."""


class GameError(Exception):
    pass


def original(path):
    data = (GAME / path).read_bytes()
    name = Path(path).name
    checksum = next(line.split()[0] for line in (CONFIG / "build.sha1").read_text().splitlines()
                    if line.endswith("/" + name))
    if hashlib.sha1(data).hexdigest() != checksum:
        raise ValueError(f"Expected the unmodified GYQE01 {name}")
    return data


def read_symbols(module):
    """Read (name, section, address or offset, size, is function, unit) of every symbol of a module."""
    folder = CONFIG if module == "main" else CONFIG / module
    units, unit = [], None
    for line in (folder / "splits.txt").read_text().splitlines():
        if re.match(r"\S.*:$", line):
            unit = Path(line[:-1]).stem
        elif match := re.match(r"\s+(\.\w+)\s+start:(0x\w+) end:(0x\w+)", line):
            units.append((match[1], int(match[2], 16), int(match[3], 16), unit))
    symbols = []
    for line in (folder / "symbols.txt").read_text().splitlines():
        match = re.match(r"^(\S+) = (\.\w+):(0x[\da-fA-F]+);(.*)$", line)
        if match:
            size = re.search(r"size:(0x[\da-fA-F]+)", match[4])
            symbols.append((match[1], match[2], int(match[3], 16), int(size[1], 16) if size else 0, "type:function" in match[4]))
    units.sort()
    return symbols, units


def build_helper():
    """Compile gekko.c for this computer, if it has changed."""
    source, library = HERE / "gekko.c", OUTPUT / "gekko.so"
    if not library.exists() or library.stat().st_mtime < source.stat().st_mtime:
        OUTPUT.mkdir(parents=True, exist_ok=True)
        new = library.with_suffix(f".{os.getpid()}")
        subprocess.run([os.getenv("CC", "cc"), "-O2", "-Wall", "-ffp-contract=off", "-shared", "-fPIC", "-o", new, source, "-lm"], check=True)
        new.replace(library)
    return ctypes.CDLL(str(library))


class HelperUnicorn(ctypes.Structure):
    _fields_ = [(name, ctypes.c_void_p) for name in ("start", "stop", "read", "write", "engine")] + \
               [(name, ctypes.c_int) for name in ("gpr0", "fpr0", "cr", "lr", "ctr", "pc")]


WRITE_CALLBACK = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32)


class Console:
    """The memory, the CPU and the replaced functions."""

    def __init__(self, quiet=False):
        self.quiet = quiet
        self.buffer = (ctypes.c_uint8 * RAM_SIZE)()
        self.ram = memoryview(self.buffer).cast("B")
        self.cache = (ctypes.c_uint8 * 0x4000)()
        self.aram = bytearray(ARAM_SIZE)
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        self.cpu.ctl_set_cpu_model(ppc.UC_CPU_PPC32_750CL_V2_0)
        self.cpu.mem_map_ptr(RAM, RAM_SIZE, 7, ctypes.addressof(self.buffer))
        self.cpu.mem_map_ptr(LOCKED_CACHE, 0x4000, 3, ctypes.addressof(self.cache))
        self.cpu.mem_map(FIFO, 0x10000)
        self.load_helper()

        self.address, self.sizes, self.functions = {}, {}, {}  # by module, then by name
        self.modules = {}
        dol = original("sys/main.dol")
        offsets, addresses, lengths = (struct.unpack_from(">18I", dol, i) for i in (0, 0x48, 0x90))
        for offset, address, length in zip(offsets, addresses, lengths):
            self.ram[address - RAM:address - RAM + length] = dol[offset:offset + length]
        self.add_symbols("main", None)
        for address, length in zip(addresses[:7], lengths[:7]):
            if length:
                self.patch(address, length)

        self.write32(0x80000028, 0x1800000)    # memory size
        self.write32(0x800000F8, 162000000)    # bus clock
        self.write32(0x800000FC, 486000000)    # CPU clock
        self.write32(self["__OSArenaLo"], ARENA_LOW)
        self.write32(self["__OSArenaHi"], ARENA_HIGH)
        self.replace_functions()
        self.write32(RETURN, T_HOST << 26)
        for register, value in ((ppc.UC_PPC_REG_1, STACK), (ppc.UC_PPC_REG_2, SMALL_DATA_2),
                                (ppc.UC_PPC_REG_13, SMALL_DATA), (ppc.UC_PPC_REG_MSR, 0x2000)):
            self.cpu.reg_write(register, value)

        self.clock, self.retraces, self.frames = CLOCK_START, 0, 0
        self.before_retrace = self.after_retrace = 0
        self.woken = None
        self.progress = None
        self.last_retrace = self.last_frame = float("inf")
        self.on_before_frame = self.on_retrace = lambda: None
        self.frame_actions, self.link_actions = [], []
        self.disc = {}
        self.watch = self.script = self.state = None
        self.use_cards(cards.Library(self))

    def at_frame(self, action):
        self.frame_actions.append(action)

    def at_link(self, action):
        self.link_actions.append(action)

    def load_helper(self):
        self.helper = build_helper()
        library = binding.uclib
        info = HelperUnicorn.in_dll(self.helper, "unicorn")
        for field, name in (("start", "uc_emu_start"), ("stop", "uc_emu_stop"), ("read", "uc_reg_read_batch"),
                            ("write", "uc_reg_write_batch")):
            setattr(info, field, ctypes.cast(getattr(library, name), ctypes.c_void_p).value)
        info.engine = self.cpu._uch.value if hasattr(self.cpu._uch, "value") else self.cpu._uch
        info.gpr0, info.fpr0, info.cr = ppc.UC_PPC_REG_0, ppc.UC_PPC_REG_FPR0, ppc.UC_PPC_REG_CR
        info.lr, info.ctr, info.pc = ppc.UC_PPC_REG_LR, ppc.UC_PPC_REG_CTR, ppc.UC_PPC_REG_PC
        ctypes.c_void_p.in_dll(self.helper, "ram").value = ctypes.addressof(self.buffer)
        ctypes.c_uint32.in_dll(self.helper, "ramSize").value = RAM_SIZE
        ctypes.c_void_p.in_dll(self.helper, "lockedCache").value = ctypes.addressof(self.cache)
        self.helper.unpack.argtypes = [ctypes.c_char_p, ctypes.c_uint32, ctypes.c_void_p] + [ctypes.c_uint32] * 3
        self.helper.catchSignals()

    # ---- Memory, registers and symbols

    def __getitem__(self, name):
        return self.address["main"][name][0][0]

    def read32(self, address):
        return struct.unpack_from(">I", self.ram, address - RAM)[0]

    def write32(self, address, value):
        struct.pack_into(">I", self.ram, address - RAM, value & NONE)

    def text(self, address):
        end = address - RAM
        while self.ram[end]:
            end += 1
        return bytes(self.ram[address - RAM:end]).decode("shift_jis", "replace")

    def argument(self, i):
        return self.cpu.reg_read(ppc.UC_PPC_REG_3 + i)

    def add_symbols(self, module, starts):
        """Place a module's symbols. starts: the address of each section, for a REL."""
        symbols, units = read_symbols(module)
        if starts is not None:  # one REL at a time: they load at the same place
            self.functions = {"main": self.functions["main"]}
            self.address = {"main": self.address["main"]}
        found, functions = {}, []
        for name, section, value, size, is_function in symbols:
            unit = next((u for s, a, b, u in units if s == section and a <= value < b), "") if not is_function else ""
            if starts is not None:
                if section not in starts:
                    continue
                value += starts[section]
            found.setdefault(name, []).append((value, size, unit))
            if is_function:
                functions.append((value, size, name))
        self.address[module] = found
        self.functions[module] = sorted(functions)
        self.starts = {a: n for list_ in self.functions.values() for a, _, n in list_}

    def function_at(self, address):
        for module, functions in self.functions.items():
            for start, size, name in functions:
                if start <= address < start + max(size, 4):
                    return f"{name}+0x{address - start:X}" if address != start else name
        return f"{address:08X}"

    def patch(self, start, size):
        """Prepare a range of code: see the opcodes above, and drop saves of whole paired registers on the stack."""
        code = self.ram[start - RAM:start - RAM + size]
        words = list(struct.unpack(f">{size // 4}I", code[:size // 4 * 4]))
        for i, word in enumerate(words):
            opcode = word >> 26
            new = None
            if opcode == 63:
                if word & 0xFC1F07FE == 0xFC000034:
                    new = T_FRSQRTE
                elif word & 0xFC1F07FE in (0xFC00001E, 0xFC00001C):  # fctiw is not handled, so it stops the run
                    new = T_FCTIWZ if word & 2 else 0
            elif opcode == 59:
                if word & 0xFC1F07FE == 0xEC000030:
                    new = T_FRES
                elif word >> 1 & 31 in (28, 29, 30, 31):
                    new = T_MADDS
            elif word & 0xFC1F_FFFF in range(0x7C10_E3A6, 0x7C18_E3A6, 0x1_0000):  # mtspr GQR0 to GQR7
                new = T_MTGQR
            elif opcode in (56, 60) and word >> 16 & 31 == 1 and word >> 21 & 31 >= 14:
                words[i] = NOP  # psq_l, psq_st of a saved register: lfd or stfd does the first half
            elif opcode == 4 and word >> 1 & 63 in (6, 7) and word >> 16 & 31 == 1 and word >> 21 & 31 >= 14:
                words[i] = NOP
            if new is not None:
                words[i] = word & 0x03FFFFFF | new << 26
        struct.pack_into(f">{len(words)}I", self.ram, start - RAM, *words)

    def flush_code(self):
        self.cpu.ctl_flush_tb()

    # ---- Replacing functions

    def replace_functions(self):
        for value, names in RETURNS.items():
            code = [BLR]
            if value is not None:
                code = [0x3C600000 | value >> 16, 0x60630000 | value & 0xFFFF, BLR]
                if value in (0, 1, NONE, 0x4000):
                    code = [0x38600000 | value & 0xFFFF, BLR]
            for name in names.split():
                struct.pack_into(f">{len(code)}I", self.ram, self[name] - RAM, *code)
        self.hosts = [None]
        for name in dir(self):
            if name.startswith("do_"):
                self.trap(self[name[3:]], getattr(self, name))
        # GXSetDrawSync: the token is in the register that GXReadDrawSync reads.
        struct.pack_into(">3I", self.ram, self["GXSetDrawSync"] - RAM, 0x3C80CC00, 0xB064100E, BLR)
        struct.pack_into(">3I", self.ram, self["GXReadDrawSync"] - RAM, 0x3C80CC00, 0xA064100E, BLR)

    def use_cards(self, library):
        self.cards = library
        for name, (function, count) in library.functions().items():
            self.trap(self[name], lambda function=function, count=count: function(*map(self.argument, range(count))))

    def trap(self, address, function):
        self.hosts.append(function)
        self.write32(address, T_HOST << 26 | len(self.hosts) - 1)

    def call(self, address, *arguments):
        """Run a function of the game. Only from a replaced function, where the caller expects changed registers."""
        cpu = self.cpu
        back = cpu.reg_read(ppc.UC_PPC_REG_LR)
        for i, value in enumerate(arguments):
            cpu.reg_write(ppc.UC_PPC_REG_3 + i, value)
        cpu.reg_write(ppc.UC_PPC_REG_LR, RETURN)
        self.run(address)
        cpu.reg_write(ppc.UC_PPC_REG_LR, back)
        return cpu.reg_read(ppc.UC_PPC_REG_3)

    def run(self, address):
        number, stopped = ctypes.c_uint32(), ctypes.c_uint32()
        while True:
            result = self.helper.run(address, ctypes.byref(number), ctypes.byref(stopped))
            if result == 1:
                word = ctypes.c_uint32.in_dll(self.helper, "errorWord").value
                error = ctypes.c_int.in_dll(self.helper, "lastError").value
                raise GameError(f"stopped at {self.function_at(stopped.value)}, instruction {word:08X}, Unicorn error {error}\n{self.backtrace()}")
            if result == 2:
                raise GameError(f"interrupted at {self.function_at(stopped.value)}\n{self.backtrace()}")
            if number.value == 0:
                return
            value = self.hosts[number.value]()
            if value is not None:
                self.cpu.reg_write(ppc.UC_PPC_REG_3, value & NONE)
            address = self.cpu.reg_read(ppc.UC_PPC_REG_LR)

    def backtrace(self):
        lines = [f"  called from {self.function_at(self.cpu.reg_read(ppc.UC_PPC_REG_LR))}"]
        frame = self.cpu.reg_read(ppc.UC_PPC_REG_1)
        for _ in range(12):
            if not RAM <= frame < RAM + RAM_SIZE - 8:
                break
            frame = self.read32(frame)
            if not RAM <= frame < RAM + RAM_SIZE - 8:
                break
            lines.append(f"  {self.function_at(self.read32(frame + 4))}")
        return "\n".join(lines)

    # ---- The replaced functions. They return the new r3, or None to leave it.

    def format(self, first):
        """The text of a printf call. first: the number of the format's argument."""
        integers = first + 1
        floats = 1
        overflow = self.cpu.reg_read(ppc.UC_PPC_REG_1) + 8

        def convert(match):
            nonlocal integers, floats, overflow
            kind = match[2]
            if kind == "%":
                return "%"
            if kind in "feg":
                bits = self.cpu.reg_read(ppc.UC_PPC_REG_FPR0 + floats)
                floats += 1
                return ("%" + match[1] + kind) % struct.unpack(">d", struct.pack(">Q", bits))[0]
            if integers < 8:
                value = self.argument(integers)
                integers += 1
            else:
                value = self.read32(overflow)
                overflow += 4
            if kind == "s":
                return self.text(value)
            if kind == "c":
                return chr(value & 0xFF)
            if kind in "di":
                value -= value >> 31 << 32
            return ("%" + match[1].replace("l", "").replace("h", "") + ("x" if kind == "p" else kind)) % value

        return re.sub(r"%([-0-9.lh]*)([a-zA-Z%])", convert, self.text(self.argument(first)))

    def do_OSReport(self):
        if not self.quiet:
            print(self.format(0), end="")

    def do_OSPanic(self):
        raise GameError(f"OSPanic in {self.text(self.argument(0))}:{self.argument(1)}: {self.format(2)}\n{self.backtrace()}")

    def do_OSResetSystem(self):
        raise GameError("OSResetSystem")

    def do_OSGetTime(self):
        self.cpu.reg_write(ppc.UC_PPC_REG_3, self.clock >> 32)
        self.cpu.reg_write(ppc.UC_PPC_REG_4, self.clock & NONE)

    def do_OSGetTick(self):
        return self.clock & NONE

    def do_VISetPreRetraceCallback(self):
        old, self.before_retrace = self.before_retrace, self.argument(0)
        return old

    def do_VISetPostRetraceCallback(self):
        old, self.after_retrace = self.after_retrace, self.argument(0)
        return old

    def do_VIWaitForRetrace(self):
        self.retrace()

    def do_OSWakeupThread(self):
        self.woken = self.argument(0)

    def do_OSSleepThread(self):
        """The main thread only sleeps for a retrace, on a queue that the pre-retrace callback wakes."""
        queue, self.woken = self.argument(0), None
        while self.woken != queue:
            self.retrace()

    def retrace(self):
        self.on_retrace()
        self.skip_opening()
        self.clock += TICKS_PER_RETRACE
        self.retraces += 1
        self.cards.retrace()
        for callback in (self.before_retrace, self.after_retrace):
            if callback:
                self.call(callback, self.retraces)
        self.report_progress()
        if self.state:
            self.state.retrace(self.retraces, struct.unpack_from(">H", self.ram, self["relLoaderNode"] - RAM + 0x18)[0])
        if self.retraces >= self.last_retrace:
            raise Stopped

    def do_ICInvalidateRange(self):
        """The loader calls this after OSLink, before the module's first function."""
        if self.argument(0) == self.read32(self["relLoaderNode"] + 0x14):
            self.after_link(self.argument(0))
        self.flush_code()

    def do_LCLoadBlocks(self):
        self.copy(self.argument(0), self.argument(1), (self.argument(2) or 128) * 32)

    do_LCStoreBlocks = do_LCLoadBlocks

    def do_LCLoadData(self):
        size = self.argument(2) + 31 & ~31
        self.copy(self.argument(0), self.argument(1), size)
        return (size // 32 + 127) // 128

    do_LCStoreData = do_LCLoadData

    def copy(self, destination, source, size):
        def place(address):
            if address >= LOCKED_CACHE:
                return ctypes.addressof(self.cache) + address - LOCKED_CACHE
            return ctypes.addressof(self.buffer) + address - RAM
        self.written(destination, size)
        ctypes.memmove(place(destination), place(source), size)

    def do_PADRead(self):
        address = self.argument(0) - RAM
        states, motors = self.script.read() if self.script else (pads.EMPTY_PORT * 4, 0)
        self.ram[address:address + 48] = states
        return motors

    def do_ARQPostRequest(self):
        request, _, kind, _, source, destination, size = (self.argument(i) for i in range(7))
        callback = self.argument(7)
        if kind == 0:
            self.aram[destination:destination + size] = self.ram[source - RAM:source - RAM + size]
        else:
            self.written(destination, size)
            self.ram[destination - RAM:destination - RAM + size] = self.aram[source:source + size]
        if callback:
            self.call(callback, request)

    # Performance counters: the pointers get zeros.
    def zeros(self, count):
        for i in range(count):
            self.write32(self.argument(i), 0)

    def do_GXReadGPMetric(self):
        self.zeros(2)

    def do_GXReadPixMetric(self):
        self.zeros(6)

    def do_GXReadVCacheMetric(self):
        self.zeros(3)

    # The disc

    def do_DVDConvertPathToEntrynum(self):
        """Any other file counts as present. jukeboxQueueTrack leaves the loader on entry -1 when a song is missing."""
        name = self.text(self.argument(0)).lstrip("/")
        return next((entry for entry, file in DISC_FILES.items() if file == name), OTHER_FILE)

    def do_DVDFastOpen(self):
        return int(self.argument(0) < 0x80000000)

    def do_DVDOpen(self):
        return 1

    def finish_stream(self, callback, owner):
        if callback:
            self.call(callback, 0, owner)
        return 1

    def do_DVDPrepareStreamAsync(self):
        return self.finish_stream(self.argument(3), self.argument(0))

    def do_DVDCancelStreamAsync(self):
        return self.finish_stream(self.argument(1), self.argument(0))

    do_DVDStopStreamAtEndAsync = do_DVDCancelStreamAsync
    do_DVDGetStreamErrorStatusAsync = do_DVDCancelStreamAsync
    do_DVDGetStreamPlayAddrAsync = do_DVDCancelStreamAsync

    def do_OSSendMessage(self):
        """Do the work of the movie threads, as platform/headless/os.c does: a movie ends as soon as it starts."""
        message, movie = self.argument(1), self.read32(self["currentMovie"])
        if message == 0:  # MOVIE_MSG_OPEN: the size and the sampling of MovieDecoder.video
            self.cpu.mem_write(movie + 0xA4, bytes((0, 16, 0, 16, 2, 2)))
            self.cpu.mem_write(self["movieOpened"], b"\1")
        elif message in (1, 2) and movie:  # MOVIE_MSG_PLAY, MOVIE_MSG_STOP
            self.cpu.mem_write(movie + 0x1BA, b"\4")  # flags = MOVIE_STOPPED
            self.write32(self["currentMovie"], 0)
        elif message == 3:  # MOVIE_MSG_CLOSE
            self.cpu.mem_write(self["movieOpened"], b"\0")
        elif message == 4:  # MOVIE_MSG_QUIT
            self.cpu.mem_write(self["movieInitialized"], b"\0")
        return 0

    def read_disc(self, entry, offset, size):
        if entry not in DISC_FILES:
            raise GameError(f"a load from file {entry:X}, frame {self.frames}\n{self.backtrace()}")
        if entry not in self.disc:
            self.disc[entry] = open(GAME / "files" / DISC_FILES[entry], "rb")
        file = self.disc[entry]
        file.seek(offset)
        return file.read(size).ljust(size, b"\0")

    def do_ARAMTransfer(self):
        """As in platform/headless/dvd.c: a load is finished when this returns."""
        file, destination, mode, source = (self.argument(i) for i in range(4))
        constants, flags, location, packed = struct.unpack_from(">4I", self.ram, file - RAM)
        packed = packed + 31 & ~31
        loader = self["g_DiskLoader"] - RAM
        unpack = mode in (0, 3)
        size = flags & 0x0FFFFFFF if unpack else packed
        struct.pack_into(">3I", self.ram, loader + 0x6E0, flags, location, 0)
        struct.pack_into(">I", self.ram, loader + 0x6EC, packed)
        struct.pack_into(">HBB", self.ram, loader + 0x714, 1, self.ram[loader + 0x716], mode)
        entry, = struct.unpack_from(">I", self.ram, loader + 0x718)
        struct.pack_into(">IH", self.ram, loader + 0x71C, file, constants & 0xFFFF)
        data = self["gDataDecompressorValues"] - RAM
        struct.pack_into(">I", self.ram, data + 0x33C, flags & 0x0FFFFFFF)
        self.ram[data + 0x365], self.ram[data + 0x366] = flags >> 30, 0

        if mode == 2:
            self.aram[destination:destination + packed] = self.read_disc(entry, location, packed)
            return destination
        if destination == 0:
            destination = self.call(self["_OSAllocFromHeap"], 0x20, size + 31 & ~31)
        content = bytes(self.aram[source:source + packed]) if mode in (3, 4) else self.read_disc(entry, location, packed)
        self.written(destination, size)
        if unpack and flags >> 30 == 1:
            target = ctypes.addressof(self.buffer) + destination - RAM
            if not self.helper.unpack(content, len(content), target, size, constants & 0xFF, constants >> 8 & 0xFF):
                raise GameError(f"bad compressed data at {location:x} of {DISC_FILES[entry]}")
        else:
            self.ram[destination - RAM:destination - RAM + size] = content[:size].ljust(size, b"\0")
        return destination

    # ---- Modules. The original OSLink does the work.

    def after_link(self, header):
        number, = struct.unpack_from(">I", self.ram, header - RAM)
        count, table = struct.unpack_from(">2I", self.ram, header - RAM + 12)
        name = MODULES[number]
        starts, bss = {}, None
        names = ("", ".text", ".ctors", ".dtors", ".rodata", ".data", ".bss")
        for i in range(1, min(count, 7)):
            address, size = struct.unpack_from(">2I", self.ram, table - RAM + 8 * i)
            starts[names[i]] = address & ~3
            if i == 1:
                self.patch(address & ~3, size)
        self.add_symbols(name, starts)
        if name == "game":
            self.trap_frame()
        for action in self.link_actions:
            action(name)

    def trap_frame(self):
        """Replace the call to the simulation step, so that the state can be read when it returns."""
        target = self.address["game"][FRAME][0][0]
        start, size = next((a, s) for a, s, n in self.functions["game"] if n == "gameSimulationFunction")
        calls = [a for a in range(start, start + size, 4)
                 if (word := self.read32(a)) >> 26 == 18 and word & 3 == 1 and a + (word & 0x3FFFFFC) - ((word & 0x2000000) << 1) & NONE == target]
        assert len(calls) == 1
        site = calls[0]

        def step():
            self.on_before_frame()
            self.call(target)
            self.frames += 1
            for action in self.frame_actions:
                action()
            if self.frames >= self.last_frame:
                raise Stopped
            self.cpu.reg_write(ppc.UC_PPC_REG_LR, site + 4)
        self.trap(site, step)
        self.frame_site = site

    # ---- Finding out where two runs part

    def start_trace(self, out):
        """Write each function that is entered, with the address it returns to, until stop_trace."""
        def entered(cpu, address, size, _):
            name = self.starts.get(address)
            if name is not None:
                out.write(f"{name} from {self.function_at(cpu.reg_read(ppc.UC_PPC_REG_LR))}\n")
        self.trace_hook = self.cpu.hook_add(UC_HOOK_BLOCK, entered)
        self.flush_code()

    def stop_trace(self):
        self.cpu.hook_del(self.trace_hook)
        self.trace_hook = None
        self.flush_code()

    def start_watch(self, address, size, label):
        """Print each write to a range of memory, with the place in the code."""
        self.watch = address, address + size
        helper_start, helper_end = (ctypes.c_uint32.in_dll(self.helper, name) for name in ("watchStart", "watchEnd"))
        helper_start.value, helper_end.value = self.watch

        def written(pc, at, count):
            where = self.function_at(pc) if pc else "a replaced function"
            print(f"[frame {self.frames}, retrace {self.retraces}] {label}+0x{at - address:X}, {count} bytes, by {where}")
        self.on_write = written
        self.keep = WRITE_CALLBACK(written)
        ctypes.c_void_p.in_dll(self.helper, "onWrite").value = ctypes.cast(self.keep, ctypes.c_void_p).value

        def hook(cpu, access, at, count, value, _):
            pc = cpu.reg_read(ppc.UC_PPC_REG_PC)
            print(f"[frame {self.frames}, retrace {self.retraces}] {label}+0x{at - address:X} = {value & (1 << 8 * count) - 1:0{2 * count}X}"
                  f" by {self.function_at(pc)}, LR {self.function_at(cpu.reg_read(ppc.UC_PPC_REG_LR))}")
        self.cpu.hook_add(UC_HOOK_MEM_WRITE, hook, begin=address, end=address + size - 1)
        self.flush_code()

    def skip_opening(self):
        """The title screen comes first, in place of the health warning, the logos and the movie."""
        entry = self["g_System"] - RAM + 0x29
        if self.ram[entry] == 0:
            self.ram[entry] = 2
        self.write32(self["attractPlaysDemoNext"], 1)  # after a demo match the title would play the movie
        # The skipped screens also load the character pack to ARAM, one step of the queue per frame. The title waits for it.
        if self.ram[self["g_FileLoader"] - RAM + 0x1E9] and self.read32(self["g_DiskLoader"] + 0x718) == self.read32(self["s32DataId"]):
            self.call(self["updateFileLoadQueue"])

    def report_progress(self):
        """Print the state of the loader and the score, each time one of them changes. As platform/headless/frame.c."""
        system = self["g_System"] - RAM
        loader, = struct.unpack_from(">H", self.ram, self["relLoaderNode"] - RAM + 0x18)
        now = [loader, self.ram[system + 0x1D], 0, self.ram[system + 0x2A], 0, 0, 0, 0]
        frame = 0
        if loader == 14:
            game = {name: self.address["game"][name][0][0] - RAM for name in ("g_SimulationControl", "g_Scores", "FrameCountOfEntireGame")}
            now[2] = self.ram[game["g_SimulationControl"] + LOAD_STEP]
            now[4:] = [struct.unpack_from(">" + kind, self.ram, game["g_Scores"] + offset)[0] for kind, offset in SCORE_FIELDS]
            frame, = struct.unpack_from(">I", self.ram, game["FrameCountOfEntireGame"])
        if now != self.progress:
            self.progress = now
            print("[retrace %d] loader state %d, menu entry %d, load step %d, demo state %d, frame %d, inning %d.%d, score %d-%d"
                  % (self.retraces, *now[:4], frame, *now[4:]), flush=True)

    def written(self, address, size):
        if self.watch and address < self.watch[1] and address + size > self.watch[0]:
            self.on_write(0, address, size)

    def boot(self):
        self.call(self["main"])
        raise GameError("main returned")


KINDS = {"u8": "B", "s8": "b", "u16": "H", "s16": "h", "u32": "I", "s32": "i", "f32": "I"}  # f32: the bits


def set_dump(console, fields, path):
    """Write the fields after each simulated frame, one line of JSON each. run.mjs writes the same lines."""
    path.parent.mkdir(parents=True, exist_ok=True)
    out = open(path, "w")
    readers = []

    def find(module):
        if module != "game":
            return
        readers.clear()
        for field in fields:
            place, symbol = ("main", field["original"]) if "original" in field else (field["module"], field["symbol"])
            found = [entry for entry in console.address[place].get(symbol, ()) if field.get("unit") is None or "original" in field
                     or Path(entry[2]).stem == field["unit"]]
            if len(found) != 1:
                raise SystemExit(f"{place} has {len(found)} variables called {symbol}")
            address, size, _ = found[0]
            count = field.get("count", 1)
            values = struct.Struct(f">{count}{KINDS[field['type']]}")
            offset = int(str(field.get("offset", 0)), 0)
            if offset + values.size > size:
                raise SystemExit(f"{field['name']} is outside {symbol}")
            readers.append((field["name"], values.unpack_from, address + offset - RAM, count > 1))

    def frame():
        ram = console.ram
        values = {name: list(read(ram, at)) if many else read(ram, at)[0] for name, read, at, many in readers}
        out.write(json.dumps({"frame": console.frames, "values": values}, separators=(",", ":")) + "\n")
    console.at_link(find)
    console.at_frame(frame)
    return out


def set_memory(console, where):
    number, path = where.split(":", 1)
    console.at_frame(lambda: Path(path).write_bytes(console.ram) if console.frames == int(number) else None)


def set_trace(console, when, path):
    out = open(path, "w")
    if when.startswith("r"):
        def retrace():
            if console.retraces == int(when[1:]):
                console.start_trace(out)
            elif console.retraces == int(when[1:]) + 1:
                console.stop_trace()
                out.close()
        console.on_retrace = retrace
        return

    def frame():
        if console.frames == int(when):
            console.stop_trace()
            out.close()
    console.on_before_frame = lambda: console.start_trace(out) if console.frames + 1 == int(when) else None
    console.at_frame(frame)


def set_watch(console, places):
    if len(places) > 1:
        raise SystemExit("one --watch at a time")
    match = re.fullmatch(r"(?:(main|menus|game):)?(\w+)(?:\+(\w+))?(?:,(\w+))?", places[0])
    module, symbol, offset, size = match.groups()

    def start(name):
        if module not in (None, name) or symbol not in console.address[name] or console.watch:
            return
        address, length, _ = console.address[name][symbol][0]
        console.start_watch(address + int(offset or "0", 0), int(size, 0) if size else length - int(offset or "0", 0), places[0])
    console.at_link(start)
    start("main")


def main():
    parser = argparse.ArgumentParser(description="Run the original game without a console.")
    parser.add_argument("--input", type=Path, metavar="FILE.pad", help="the controllers: a script from tests/headless/scenarios")
    parser.add_argument("--retraces", type=int, help="stop after this many video frames (default: the script's stop, or 100000)")
    parser.add_argument("--frames", type=int, help="stop after this many simulated frames, counted over all matches")
    parser.add_argument("--dump", type=Path, help="write the fields after each simulated frame to this file, one JSON line each")
    parser.add_argument("--fields", type=Path, default=HERE / "state_fields.json", help="the fields for --dump")
    parser.add_argument("--memory", metavar="N:FILE", help="write the whole memory after simulated frame N")
    parser.add_argument("--state-hash", type=Path, metavar="FILE", help="write a hash of each variable that changes, one line per video frame")
    parser.add_argument("--state-dump", action="append", default=[], metavar="N:FILE", help="write all variables at video frame N")
    parser.add_argument("--layout", type=Path, default=ROOT / "build/headless/state_layout.json",
                        help="the variables for both, from tools/build_headless.py (default: build/headless/state_layout.json)")
    parser.add_argument("--card", metavar="SOURCE", help="the memory card in slot A: empty, other, unformatted, full, crowded or a file (default: what the script says, or none)")
    parser.add_argument("--card-out", type=Path, metavar="FILE", help="write the card to a file at the end")
    parser.add_argument("--quiet", action="store_true", help="leave out the game's own reports")
    parser.add_argument("--trace", metavar="N", help="write the functions that run in simulated frame N; rN: from retrace N to the next")
    parser.add_argument("--trace-file", help="where to (default build/reference/trace-N.txt)")
    parser.add_argument("--watch", action="append", default=[], metavar="[MODULE:]SYMBOL[+OFFSET][,SIZE]",
                        help="print the writes to a variable (default module: the one that has it)")
    parser.add_argument("--stall", type=int, default=0, help="stop and show the call stack after this many seconds")
    args = parser.parse_args()

    for file in ("sys/main.dol", "files/aaaa.dat", "files/ZZZZ.dat"):
        if not (GAME / file).exists():
            print(f"SKIPPED: needs {GAME / file}")
            return 77
    console = Console(args.quiet)
    if args.input:
        console.script = pads.Script(args.input)
    if args.card or console.script:
        console.use_cards(cards.Library(console, args.card or console.script.card, console.script))
    console.last_retrace = args.retraces or (console.script and console.script.stop) or 100000
    if args.state_hash or args.state_dump:
        console.state = state.Tracker(console, state.Layout(args.layout), args.state_hash, args.state_dump)
    if args.frames:
        console.last_frame = args.frames
    dump = set_dump(console, json.loads(args.fields.read_text()), args.dump) if args.dump else None
    if args.memory:
        set_memory(console, args.memory)
    if args.trace:
        set_trace(console, args.trace, args.trace_file or OUTPUT / f"trace-{args.trace}.txt")
    if args.watch:
        set_watch(console, args.watch)
    if args.stall:
        import signal
        signal.alarm(args.stall)
    start = time.perf_counter()
    try:
        console.boot()
    except Stopped:
        failed = False
    except GameError as error:
        print(error, file=sys.stderr)
        failed = True
    if dump:
        dump.close()
    if console.state:
        console.state.close()
    if args.card_out:
        args.card_out.write_bytes(console.cards.bytes[0])
    digest = hashlib.sha256(console.ram).hexdigest()[:16]
    stops, steps = (ctypes.c_uint64.in_dll(console.helper, name).value for name in ("stops", "steps"))
    print(f"{console.retraces} retraces, {console.frames} simulated frames, {time.perf_counter() - start:.1f} s, memory {digest}, "
          f"{stops} stops, {steps} instructions outside Unicorn")
    return failed


if __name__ == "__main__":
    sys.exit(main())
