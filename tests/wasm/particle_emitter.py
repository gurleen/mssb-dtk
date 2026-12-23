"""Check the growth, fade and removal of effect 0x26 against the game REL."""

import json
from pathlib import Path
import random
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_CODE
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_FPR1, UC_PPC_REG_LR, UC_PPC_REG_PC


def cases(game):
    cpu = game.cpu
    emitter, pool = 0x81604000, 0x81604100
    events = []

    def index(ptr):
        if not ptr:
            return -1
        offset = ptr - pool
        assert 0 <= offset < count * 80 and offset % 80 == 0
        return offset // 80

    def word(ptr):
        return int.from_bytes(cpu.mem_read(ptr, 4), "big")

    def float_bits(reg):
        value, = struct.unpack(">d", struct.pack(">Q", cpu.reg_read(UC_PPC_REG_FPR1 + reg)))
        return int.from_bytes(struct.pack(">f", value), "big")

    def callback(cpu, address, size, name):
        a, b, c, d = (cpu.reg_read(UC_PPC_REG_3 + j) for j in range(4))
        if name == "sortParticleList":
            assert 0 < b <= count
            events.append(["sort", index(a), b])
            if reverse:
                prev = 0
                for _ in range(b):
                    next_ptr = word(a)
                    cpu.mem_write(a, struct.pack(">I", prev))
                    prev, a = a, next_ptr
                assert not a
                cpu.reg_write(UC_PPC_REG_3, prev)
        elif name == "GXSetZMode":
            events.append(["depth", a, b, c])
        elif name == "GXSetBlendMode":
            events.append(["blend", a, b, c, d])
        elif name == "setParticleQuadSize":
            events.append(["size", float_bits(0), float_bits(1)])
        else:
            assert b == emitter
            events.append(["draw", index(a)])
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    for fn in ("sortParticleList", "GXSetZMode", "GXSetBlendMode", "setParticleQuadSize", "drawParticleQuad"):
        pc = game.address[fn]
        cpu.hook_add(UC_HOOK_CODE, callback, fn, begin=pc, end=pc)

    def snapshot():
        result = []
        for i in range(count):
            fields = struct.unpack(">I4xI4xI36xII3xB4xhhB3x", cpu.mem_read(pool + 80 * i, 80))
            result.append([index(fields[0]), *fields[1:]])
        return result

    rng = random.Random(0x14737C)
    params = game.address["piranhaPanic_bombExplosionParams"]
    # Retain the original 896 single updates and 32 complete 36-frame effects.
    # Both original starting sizes are zero and both targets are 250000.
    for case in range(896 + 32 + 256):
        full = 896 <= case < 928
        sizes = []
        if case >= 928:
            # Differentiate both table rows and exercise growth in both directions.
            sizes = [(rng.randint(1, 150000), rng.randint(180000, 250000)),
                     (rng.randint(350000, 500000), rng.randint(260000, 320000))]
            for row, pair in enumerate(sizes):
                cpu.mem_write(params + 4 * (10 * row + 4), struct.pack(">ii", *pair))
        count = 11 if full else 1 + case % 11
        if sizes:
            count = 2
        cpu.mem_write(emitter + 12, struct.pack(">IIH", pool, emitter, 0xA000 | count))
        for i in range(count):
            # The two groups in piranhaPanic_initBombExplosion have four and seven particles.
            kind = (1 if i < 4 else 2) if full else 1 + (case + i) % 2
            life, grow = (30, 5) if kind == 1 else (20, 2)
            delay = 2 * i if kind == 1 else 5
            scale = 3 if i == 0 else 1.5
            width = height = alpha = 0
            if not full:
                scale, width, height = (rng.uniform(0, 5) for _ in range(3))
                delay = rng.choice((-1, 0, 0, 0, 1, 3))
                alpha = rng.choice((0, 1, 254, 255, rng.randrange(256)))
                if sizes:
                    delay = 0
                    life -= case % grow
                else:
                    life = rng.choice((1, 2, life, life - grow + 1, life - grow, rng.randint(1, life)))
            nxt = pool + (i + 1) * 80 if i + 1 < count else 0
            node = struct.pack(">I4xf4xf36xff3xB4xhhB3x", nxt, rng.uniform(-50, 50), scale,
                               width, height, alpha, delay, life, kind)
            cpu.mem_write(pool + i * 80, node)
        initial = snapshot()
        frames = []
        for frame in range(36 if full else 1):
            # Control the sort order on both sides, including a changed list head.
            reverse = (case + frame) % 2
            events.clear()
            done = game.call("piranhaPanic_updateBombExplosion", emitter)
            head, state = struct.unpack(">I4xH", cpu.mem_read(emitter + 12, 10))
            frames.append([reverse, done, index(head), state, snapshot(), events.copy()])
            if full:
                assert done == (frame == 35)
        yield [initial, frames, sizes]


def main():
    game = GameCube()
    game.load_game()
    samples = list(cases(game))
    with TemporaryDirectory() as folder:
        unit = Path(__file__).with_suffix(".c").resolve()
        exports = ["piranhaPanic_updateBombExplosion", "setup", "countWord", "piranhaPanic_bombExplosionParams"]
        module = compile_wasm(Path(folder), [unit], exports, imports=True)
        subprocess.run(["node", unit.with_suffix(".mjs"), module],
                       input=json.dumps(samples), text=True, check=True)


if __name__ == "__main__":
    main()
