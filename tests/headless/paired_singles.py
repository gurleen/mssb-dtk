"""Run the console's paired-single and estimate instructions, which Unicorn does not have or gets wrong.

Unicorn stops at a paired single. `start` carries it out here, then goes on through the floating-point instructions that
follow it, so that a function sees both halves of its registers, and hands the rest back to Unicorn.
Unicorn does run frsqrte and fres, but exactly. `trap_estimates` replaces them in the code with instructions it stops at.
"""

import math
import struct

from unicorn import UcError
from unicorn.ppc_const import UC_PPC_REG_0, UC_PPC_REG_CR, UC_PPC_REG_FPR0, UC_PPC_REG_PC

SQRT_LINES = [
    (0x3FFA000, 0x7A4), (0x3C29000, 0x700), (0x38AA000, 0x670), (0x3572000, 0x5F2), (0x3279000, 0x584), (0x2FB7000, 0x524),
    (0x2D26000, 0x4CC), (0x2AC0000, 0x47E), (0x2881000, 0x43A), (0x2665000, 0x3FA), (0x2468000, 0x3C2), (0x2287000, 0x38E),
    (0x20C1000, 0x35E), (0x1F12000, 0x332), (0x1D79000, 0x30A), (0x1BF4000, 0x2E6), (0x1A7E800, 0x568), (0x17CB800, 0x4F3),
    (0x1552800, 0x48D), (0x130C000, 0x435), (0x10F2000, 0x3E7), (0x0EFF000, 0x3A2), (0x0D2E000, 0x365), (0x0B7C000, 0x32E),
    (0x09E5000, 0x2FC), (0x0867000, 0x2D0), (0x06FF000, 0x2A8), (0x05AB800, 0x283), (0x046A000, 0x261), (0x0339800, 0x243),
    (0x0218800, 0x226), (0x0105800, 0x20B)]
RECIPROCAL_LINES = [
    (0x7FF800, 0x3E1), (0x783800, 0x3A7), (0x70EA00, 0x371), (0x6A0800, 0x340), (0x638800, 0x313), (0x5D6200, 0x2EA),
    (0x579000, 0x2C4), (0x520800, 0x2A0), (0x4CC800, 0x27F), (0x47CA00, 0x261), (0x430800, 0x245), (0x3E8000, 0x22A),
    (0x3A2C00, 0x212), (0x360800, 0x1FB), (0x321400, 0x1E5), (0x2E4A00, 0x1D1), (0x2AA800, 0x1BE), (0x272C00, 0x1AC),
    (0x23D600, 0x19B), (0x209E00, 0x18B), (0x1D8800, 0x17C), (0x1A9000, 0x16E), (0x17AE00, 0x15B), (0x14F800, 0x15B),
    (0x124400, 0x143), (0x0FBE00, 0x143), (0x0D3800, 0x12D), (0x0ADE00, 0x12D), (0x088400, 0x11A), (0x065000, 0x11A),
    (0x041C00, 0x108), (0x020C00, 0x106)]
FRACTION = (1 << 52) - 1


def to_bits(value):
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def from_bits(bits):
    return struct.unpack(">d", struct.pack(">Q", bits))[0]


def single(value):
    try:
        return struct.unpack(">f", struct.pack(">f", value))[0]
    except OverflowError:
        return math.copysign(math.inf, value)


def frsqrte(x):
    if not 0 < x < math.inf:
        return math.nan if x < 0 or x != x else math.copysign(math.inf, x) if x == 0 else 0.0
    bits = to_bits(x)
    exponent, fraction = bits >> 52, bits & FRACTION
    while exponent <= 0 and not fraction >> 52:  # a denormal
        fraction <<= 1
        if fraction >> 52:
            fraction &= FRACTION
            break
        exponent -= 1
    at = fraction >> 37
    start, slope = SQRT_LINES[at // 2048 + (0 if exponent & 1 else 16)]
    return from_bits((0x3FF - math.ceil((exponent - 0x3FE) / 2)) << 52 | (start - slope * (at % 2048)) << 26)


def fres(x):
    if x == 0 or x != x or abs(x) == math.inf:
        return math.nan if x != x else math.copysign(math.inf if x == 0 else 0.0, x)
    bits = to_bits(x)
    exponent, at = bits >> 52 & 0x7FF, bits >> 37 & 0x7FFF
    if exponent < 895 or exponent >= 1149:
        return math.copysign(3.4028234663852886e+38 if exponent < 895 else 0.0, x)
    start, slope = RECIPROCAL_LINES[at // 1024]
    return from_bits(bits >> 63 << 63 | (0x7FD - exponent) << 52 | (start - (slope * (at % 1024) + 1) // 2) << 29)


def cut(value):
    """The second factor of a single-precision product keeps 25 bits."""
    bits = to_bits(value)
    return from_bits((bits & 0xFFFFFFFFF8000000) + (bits & 0x8000000))


def product(a, c):
    return a * cut(c)


def divide(a, b):
    try:
        return a / b
    except ZeroDivisionError:
        return math.nan if a == 0 or a != a else math.copysign(math.inf, a) * math.copysign(1, b)


ARITHMETIC = {  # by the last five bits of the instruction: d = f(a, c, b)
    18: lambda a, c, b: divide(a, b), 20: lambda a, c, b: a - b, 21: lambda a, c, b: a + b, 25: lambda a, c, b: product(a, c),
    28: lambda a, c, b: math.fma(a, cut(c), -b), 29: lambda a, c, b: math.fma(a, cut(c), b),
}


FRSQRTE, FRES = 1, 5  # unused primary opcodes that stand for the two in patched code


def trap_estimates(cpu, start, size):
    """Patch frsqrte and fres in a range of code."""
    code = bytearray(cpu.mem_read(start, size))
    for at in range(0, size, 4):
        word, = struct.unpack_from(">I", code, at)
        for pattern, opcode in ((0xFC000034, FRSQRTE), (0xEC000030, FRES)):
            if word & 0xFC1F07FE == pattern:
                struct.pack_into(">I", code, at, word & 0x03FFFFFF | opcode << 26)
    cpu.mem_write(start, bytes(code))


class PairedSingles:
    def __init__(self, cpu):
        self.cpu = cpu
        self.second = {}  # register: (bits of the first half when the second was set, second half)

    def get(self, register):
        bits = self.cpu.reg_read(UC_PPC_REG_FPR0 + register)
        first, (known, second) = from_bits(bits), self.second.get(register, (None, None))
        # A scalar instruction that ran in Unicorn since then has set both halves. If it left the same first half, the
        # second one here is out of date. `forget` avoids that at the start of a function.
        return first, second if known == bits else first

    def put(self, register, first, second):
        bits = to_bits(first)
        self.cpu.reg_write(UC_PPC_REG_FPR0 + register, bits)
        self.second[register] = bits, second

    def forget(self):
        self.second.clear()

    def compare(self, field, a, b):
        value = 8 if a < b else 4 if a > b else 2 if a == b else 1
        shift = 28 - 4 * field
        cr = self.cpu.reg_read(UC_PPC_REG_CR)
        self.cpu.reg_write(UC_PPC_REG_CR, cr & ~(15 << shift) & 0xFFFFFFFF | value << shift)

    def step(self, word):
        """Carry out one instruction. False: it is not one of these."""
        opcode, d, a, b, c = word >> 26, *(word >> shift & 31 for shift in (21, 16, 11, 6))
        short, long = word >> 1 & 31, word >> 1 & 0x3FF
        if opcode in (56, 57, 60, 61) or opcode == 48:
            if opcode == 48:
                offset, one = word & 0xFFFF, False
                offset -= offset >> 15 << 16
            else:
                offset, one = word & 0xFFF, word >> 15 & 1
                offset -= offset >> 11 << 12
                if word >> 12 & 7:
                    raise ValueError("a quantised load or store")
            base = self.cpu.reg_read(UC_PPC_REG_0 + a) if a else 0
            address = base + offset & 0xFFFFFFFF
            if opcode in (60, 61):
                values = [single(x) for x in self.get(d)][:1 if one else 2]
                self.cpu.mem_write(address, struct.pack(f">{len(values)}f", *values))
            else:
                size = 1 if one or opcode == 48 else 2
                values = struct.unpack(f">{size}f", self.cpu.mem_read(address, 4 * size))
                self.put(d, values[0], values[0] if opcode == 48 else 1.0 if one else values[1])
            if opcode in (57, 61):
                self.cpu.reg_write(UC_PPC_REG_0 + a, address)
            return True
        if opcode in (FRSQRTE, FRES):
            value = (frsqrte if opcode == FRSQRTE else fres)(self.get(b)[0])
            self.put(d, value, value)
            return True
        if opcode == 63 and long == 12:
            value = single(self.get(b)[0])
            self.put(d, value, value)
            return True
        if opcode not in (4, 59):
            return False

        (a0, a1), (b0, b1), (c0, c1) = map(self.get, (a, b, c))
        negative = 1
        if short in (30, 31):
            short, negative = short - 2, -1
        if short in ARITHMETIC:
            run = ARITHMETIC[short]
            first = negative * single(run(a0, c0, b0))
            second = first if opcode == 59 else negative * single(run(a1, c1, b1))
        elif short == 24:
            first = fres(b0)
            second = first if opcode == 59 else fres(b1)
        elif opcode == 59:
            return False
        elif short in (10, 11):
            first, second = (single(a0 + b1), c1) if short == 10 else (c0, single(a0 + b1))
        elif short in (12, 13):
            factor = c0 if short == 12 else c1
            first, second = single(product(a0, factor)), single(product(a1, factor))
        elif short in (14, 15):
            factor = cut(c0 if short == 14 else c1)
            first, second = single(math.fma(a0, factor, b0)), single(math.fma(a1, factor, b1))
        elif short == 23:
            first, second = c0 if a0 >= 0 else b0, c1 if a1 >= 0 else b1
        elif long in (0, 32, 64, 96):
            self.compare(d >> 2, *((a0, b0) if long < 64 else (a1, b1)))
            return True
        elif long == 40:
            first, second = -b0, -b1
        elif long == 72:
            first, second = b0, b1
        elif long in (528, 560, 592, 624):
            first, second = a1 if long in (592, 624) else a0, b1 if long in (560, 624) else b0
        else:
            return False
        self.put(d, first, second)
        return True

    def start(self, begin, until):
        """Like Uc.emu_start."""
        while begin != until:
            try:
                self.cpu.emu_start(begin, until)
                return
            except UcError:
                begin = self.cpu.reg_read(UC_PPC_REG_PC) - 4  # Unicorn has moved past the unknown instruction
                word = int.from_bytes(self.cpu.mem_read(begin, 4), "big")
                if not self.step(word):
                    raise ValueError(f"cannot run {word:08x} at {begin:08x}")
            begin += 4
            while begin != until and self.step(int.from_bytes(self.cpu.mem_read(begin, 4), "big")):
                begin += 4
            self.cpu.reg_write(UC_PPC_REG_PC, begin)
