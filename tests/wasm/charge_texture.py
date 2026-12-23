"""Compare charge textures, timers and callbacks against the original game REL."""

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
    cpu, addr = game.cpu, game.address
    actor, task = 0x81604000, 0x81604800
    texture = addr["chargeTexData"]
    flags = addr["g_SceneEffects"] + 0x477
    events = []

    # Unicorn does not implement paired singles. Leave the scalar FPR saves in place.
    for i in range(2):
        for offset, opcode in ((0x10, 0xF3E10058), (0x408, 0xE3E10058)):
            pc = addr["applyChargeAnimationEffect"] + offset + 8 * i
            assert cpu.mem_read(pc, 4) == struct.pack(">I", opcode - i * 0x200010)
            cpu.mem_write(pc, bytes.fromhex("60000000"))

    def callback(cpu, address, size, name):
        r3, r4, r5, r6 = (cpu.reg_read(UC_PPC_REG_3 + j) for j in range(4))
        if name == "getCharacterPartPosition":
            assert (r3, r4, r5) == (actor_id, 4, selected + 4)
            events.append("position")
        elif name == "spawnChargeParticles":
            assert (r3, r4, r5) == (selected + 16, selected + 4, addr["chargeBurstParams"])
            assert cpu.reg_read(UC_PPC_REG_FPR1) == 0x4004000000000000  # 2.5
            events.append(r6)
        elif name == "DCStoreRange":
            assert (r3, r4) == (texture, 64)
            events.append("flush")
        else:
            assert r3 == addr["chargeGlow_update"] and r4 == 1
            cpu.reg_write(UC_PPC_REG_3, task)
            events.append("trail")
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    for name in ("getCharacterPartPosition", "spawnChargeParticles", "DCStoreRange", "insertSceneTask"):
        pc = addr[name]
        cpu.hook_add(UC_HOOK_CODE, callback, name, begin=pc, end=pc)

    rng = random.Random(0xC1344)
    edge = (0, 0.125, 94.99999, 95, 99.99999, 100, 100.00001, 125)
    for i in range(2048):
        actor_id, slot = i % 13, i % 2
        full, flagged = (i >> 1) & 1, (i >> 2) & 1
        mode = (i // 8) % 4 if i < 64 else 0
        timer = (i // 64) % 3
        up = edge[(i // 8) % 8] if i < 512 else rng.uniform(0, 150)
        down = rng.uniform(0, 100)
        selected = addr["chargeSlots"] + slot * 32
        cpu.mem_write(addr["g_System"] + 40, bytes([mode == 1]))
        cpu.mem_write(addr["hugeAnimStruct"] + 0x2C50 + actor_id * 4, struct.pack(">I", 0 if mode == 2 else actor))
        cpu.mem_write(addr["chargeSlots"], b"\xff" * 64)
        cpu.mem_write(selected, struct.pack(">hh24xf", -1 if mode == 3 else actor_id, timer, -1))
        cpu.mem_write(flags + slot, bytes([flagged]))
        cpu.mem_write(addr["chargeDrawItems"], bytes(8))
        cpu.mem_write(actor + 0x5C, bytes(4))
        cpu.mem_write(texture, b"\xa5" * 64)
        cpu.mem_write(task, b"\xa5" * 36)
        events.clear()
        for j, value in enumerate((up, down)):
            rounded, = struct.unpack(">f", struct.pack(">f", value))
            bits, = struct.unpack(">Q", struct.pack(">d", rounded))
            cpu.reg_write(UC_PPC_REG_FPR1 + j, bits)
        game.call("applyChargeAnimationEffect", actor_id, full)
        result = cpu.mem_read(texture, 64).hex()
        time, charge = struct.unpack(">h24xI", cpu.mem_read(selected + 2, 30))
        effect, = struct.unpack(">I", cpu.mem_read(actor + 0x5C, 4))
        assert effect in (0, addr["chargeTex_addTevStage"])
        state = cpu.mem_read(flags + slot, 1)[0] | (bool(effect) << 1)
        trail = struct.unpack(">3IB", cpu.mem_read(task + 20, 13))
        yield [actor_id, slot, timer, flagged, mode, up, down, full,
               result, time, charge, state, events.copy(), trail]


def main():
    game = GameCube()
    game.load_game()
    samples = list(cases(game))
    with TemporaryDirectory() as folder:
        exports = ["applyChargeAnimationEffect", "setup", "slots", "flags", "task", "texture"]
        unit = Path(__file__).with_suffix(".c").resolve()
        module = compile_wasm(Path(folder), [unit], exports, imports=True)
        subprocess.run(["node", unit.with_suffix(".mjs"), module],
                       input=json.dumps(samples), text=True, check=True)


if __name__ == "__main__":
    main()
