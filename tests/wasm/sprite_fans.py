"""Compare sprite fan vertices and colors to the original GameCube draw call."""

import json
from pathlib import Path
import random
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_CODE
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_FPR26, UC_PPC_REG_FPR27, UC_PPC_REG_LR, UC_PPC_REG_PC


def main():
    game = GameCube()
    shape, matrix, style = 0x81604000, 0x81604100, 0x81604200
    draws = []

    # Unicorn has no Gekko paired singles. Skip only the redundant paired
    # stack saves/restores. The stfd/lfd pairs still preserve all scalar FPRs.
    for offset, opcode in ((0x14, 0x1001000E), (0x420, 0x1001000C)):
        for i in range(8):
            pc = game.address["drawUIAnimDisc"] + offset + 12 * i
            assert game.cpu.mem_read(pc, 4) == struct.pack(">I", opcode | ((31 - i) << 21))
            game.cpu.mem_write(pc, bytes.fromhex("60000000"))

    def draw(cpu, address, size, data):
        vertices, colors, count = (cpu.reg_read(UC_PPC_REG_3 + i) for i in range(3))
        assert 2 <= count <= 257
        xyz = struct.unpack(f">{count * 3}f", cpu.mem_read(vertices, count * 12))
        rgba = struct.unpack(f">{count}I", cpu.mem_read(colors, count * 4))
        draws.append([xyz, rgba])
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    pc = game.address["drawColoredSpriteFan"]
    game.cpu.hook_add(UC_HOOK_CODE, draw, begin=pc, end=pc)
    rng = random.Random(0xE2D4)
    samples = []
    for i in range(4096):
        segments = (1, 3, 4, 6, 8, 32, 61, 255)[i // 4 % 8]
        extent = (0, 0, segments, rng.randrange(segments + 1))[i % 4]
        hidden = i % 4 == 1
        offsets = [rng.randrange(-500, 501) for _ in range(2)]
        colors = [rng.getrandbits(32), rng.getrandbits(32)]
        transform = [rng.uniform(-5, 5) for _ in range(12)]
        game.cpu.mem_write(shape + 0x14, struct.pack(">hh", *offsets))
        game.cpu.mem_write(shape + 0x25, bytes([0x80 if hidden else 0]))
        game.cpu.mem_write(style + 0x20, struct.pack(">II", *colors))
        game.cpu.mem_write(style + 0x34, struct.pack(">HB", segments, extent))
        game.cpu.mem_write(matrix, struct.pack(">12f", *transform))
        # The original uses incoming saved FPRs as Z. The C for other compilers sets 1, which applies the translation.
        for reg in (UC_PPC_REG_FPR26, UC_PPC_REG_FPR27):
            game.cpu.reg_write(reg, struct.unpack(">Q", struct.pack(">d", 1.0))[0])
        draws.clear()
        game.call("drawUIAnimDisc", shape, matrix, style)
        assert len(draws) == int(not hidden)
        if draws:
            assert len(draws[0][1]) == extent + 2
        samples.append([segments, extent, hidden, offsets, colors, transform, draws.copy()])

    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), ["src/main/ui/ui_draw.c"], ["drawUIAnimDisc", "__heap_base"], imports=True)
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(samples), text=True, check=True)


if __name__ == "__main__":
    main()
