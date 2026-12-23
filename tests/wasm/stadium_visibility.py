"""Compare the two stadium clipping routines and their projection inputs with PowerPC."""

import json
from pathlib import Path
import random
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_CODE
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_FPR1, UC_PPC_REG_LR, UC_PPC_REG_PC


ROUTINES = (("src/game/stadium/sta_c2.c", "palaceFlame_isOnScreen"), ("src/game/stadium/sta_c1.c", "castleFlame_isOnScreen"))


def cases(game):
    camera, position = 0x81604000, 0x81604100
    corners = []
    for _, name in ROUTINES:
        # Unicorn lacks paired singles. The scalar stfd/lfd instructions still
        # preserve FPR29..31. Check every redundant save/restore before skipping it.
        for i in range(3):
            for offset, opcode in ((0x10, 0xF3E10088), (0x1A8, 0xE3E10088)):
                pc = game.address[name] + offset + 8 * i
                assert game.cpu.mem_read(pc, 4) == struct.pack(">I", opcode - i * 0x200010)
                game.cpu.mem_write(pc, bytes.fromhex("60000000"))

    def camera_call(cpu, address, size, name):
        r3, r4, r5 = (cpu.reg_read(UC_PPC_REG_3 + j) for j in range(3))
        if name == "getCurrentDrawView":
            cpu.reg_write(UC_PPC_REG_3, 2)
        elif name == "getDrawCamera":
            assert r3 == 2
            cpu.reg_write(UC_PPC_REG_3, camera)
        elif name == "PSMTXMultVec":
            assert (r3, r4, r5) == (camera + 0x40, position, position)
            cpu.mem_write(r5, struct.pack(">3f", *view))
        else:
            assert r3 == camera
            cpu.mem_write(r5, struct.pack(">3f", *projected[len(corners)], 0))
            corners.append(struct.unpack(">3I", cpu.mem_read(r4, 12)))
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    for name in ("getCurrentDrawView", "getDrawCamera", "PSMTXMultVec", "PSMTX44MultVec"):
        pc = game.address[name]
        game.cpu.hook_add(UC_HOOK_CODE, camera_call, name, begin=pc, end=pc)

    rng = random.Random(0xCD968)
    depths = (-0.99999994, -1, -1.00000012, -128, -511.99997, -512, -512.00006, 0)
    outside = ((-1.00000012, 0), (1.00000012, 0), (0, -1.00000012), (0, 1.00000012))
    for i in range(1024):
        view = [rng.uniform(-20, 20), rng.uniform(-20, 20), depths[i % len(depths)]]
        dimensions = [rng.uniform(0, 10), rng.uniform(0, 10)] if i % 3 else [6, 4]
        projected = [outside[(i // 8) % 4]] * 4
        first_inside = (i // 32) % 5
        if first_inside < 4:
            projected[first_inside] = (-1, 1)
        for _, name in ROUTINES:
            corners.clear()
            game.cpu.mem_write(position, bytes(12))
            for j, value in enumerate(dimensions):
                rounded, = struct.unpack(">f", struct.pack(">f", value))
                bits, = struct.unpack(">Q", struct.pack(">d", rounded))
                game.cpu.reg_write(UC_PPC_REG_FPR1 + j, bits)
            visible = game.call(name, position)
            assert game.cpu.mem_read(position, 12) == struct.pack(">3f", *view)
            yield name, view, dimensions, projected, corners.copy(), visible


def main():
    game = GameCube()
    game.load_game()
    samples = list(cases(game))
    with TemporaryDirectory() as folder:
        for source, name in ROUTINES:
            module = compile_wasm(Path(folder), [source], [name, "__heap_base"], imports=True)
            rows = [row[1:] for row in samples if row[0] == name]
            subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module, name],
                           input=json.dumps(rows), text=True, check=True)


if __name__ == "__main__":
    main()
