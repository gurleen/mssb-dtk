"""Verify HVQM4 half-pixel prediction against the original GYQE01 DOL."""

import json
from pathlib import Path
import random
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


PREDICT = "fn_800E2C18"
SRC, DST = 0x80C00000, 0x80C08000


def cases(game):
    rng = random.Random(515)
    for i in range(1024):
        src_stride = rng.choice([5, 6, 7, 8, 16, 32, 64, 80])
        dst_stride = rng.choice([4, 5, 6, 8, 16, 32, 63, 80])
        if i % 3:
            samples = rng.randbytes(src_stride * 5)
        else:
            # Include rounding ties and values on both sides of the sign bit.
            edges = (0, 1, 2, 125, 126, 127, 128, 253, 254, 255)
            samples = bytes(rng.choice(edges) for _ in range(src_stride * 5))
        game.cpu.mem_write(SRC, samples)
        results = []
        for mode in range(4):
            dx, dy = mode & 1, mode >> 1
            size = (1 + dx) * (1 + dy)
            block = bytearray([0xA5] * (4 * dst_stride + 16))
            game.cpu.mem_write(DST - 8, bytes(block))
            game.call(PREDICT, DST, dst_stride, SRC, src_stride, dx, dy)
            for y in range(4):
                for x in range(4):
                    total = sum(samples[(y + j) * src_stride + x + k]
                                for j in range(1 + dy) for k in range(1 + dx))
                    block[8 + y * dst_stride + x] = (total + size // 2) // size
            actual = game.cpu.mem_read(DST - 8, len(block))
            if actual != block or game.cpu.mem_read(SRC, len(samples)) != samples:
                raise AssertionError((i, mode, src_stride, dst_stride))
            results.append(actual.hex())
        yield samples.hex(), src_stride, dst_stride, results


def main():
    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), ["libs/HVQM4/src/hvqm4dec.c"], [PREDICT, "__heap_base"])
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(list(cases(GameCube()))).encode(), check=True)


if __name__ == "__main__":
    main()
