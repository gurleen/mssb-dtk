"""Check the two movie texture converters against the original GYQE01 DOL."""

import json
from pathlib import Path
import random
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_INTR
from unicorn.ppc_const import UC_PPC_REG_PC


SRC, DST = 0x80C00000, 0x80C08000
FORMATS = (("YUV2RGB_", 2), ("YUV2RGB", 4))


def frame(rng, width, height, saturated):
    # Keep all component lookups inside the conversion table. For vivid
    # colors, vary luma near the value associated with the chroma pair.
    colors = [(16, 128, 128), (235, 128, 128), (81, 90, 240), (145, 54, 34),
              (41, 240, 110), (210, 16, 146), (170, 166, 16), (106, 202, 222)]
    luma = bytearray(width * height)
    u, v = bytearray(), bytearray()
    for row in range(0, height, 2):
        for col in range(0, width, 2):
            if saturated:
                level, cb, cr = rng.choice(colors)
                lo, hi = level - 16, level + 16
            else:
                cb, cr = rng.randint(108, 148), rng.randint(108, 148)
                lo, hi = 0, 255
            u.append(cb)
            v.append(cr)
            offset = row * width + col
            for i in (0, 1, width, width + 1):
                luma[offset + i] = rng.randint(lo, hi)
    return bytes(luma + u + v)


def cases(game):
    # PPCSync issues a system call after the final GX cache flush.
    def sync(cpu, number, _):
        if number != 8 or cpu.reg_read(UC_PPC_REG_PC) != game.address["PPCSync"] + 4:
            raise AssertionError("Unexpected PowerPC exception")

    game.cpu.hook_add(UC_HOOK_INTR, sync)
    rng = random.Random(622)
    dims = (4, 8, 12, 16, 20, 28, 32, 48)
    for i in range(512):
        width, height = dims[i % 8], dims[(i // 8) % 8]
        samples = frame(rng, width, height, (i // 64) % 2)
        game.cpu.mem_write(SRC, samples)
        results = []
        for name, depth in FORMATS:
            size = width * height * depth
            guard = bytes([0xA5]) * 32
            game.cpu.mem_write(DST - 32, guard + bytes([0xA5]) * size + guard)
            game.call(name, SRC, DST, width, height)
            data = game.cpu.mem_read(DST - 32, size + 64)
            if data[:32] != guard or data[-32:] != guard or game.cpu.mem_read(SRC, len(samples)) != samples:
                raise AssertionError((name, width, height, i))
            results.append(data[32:-32].hex())
        yield width, height, samples.hex(), results


def main():
    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), ["src/main/movie/movie.c"], ["YUV2RGB_", "YUV2RGB", "__heap_base"], imports=True)
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(list(cases(GameCube()))).encode(), check=True)


if __name__ == "__main__":
    main()
