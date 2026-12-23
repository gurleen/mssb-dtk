"""Compare Challenge animation slot selection with the original PowerPC callback."""

from itertools import product
import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_CODE
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_LR, UC_PPC_REG_PC


def cases(game):
    cpu, symbols = game.cpu, game.address
    model, destination = 0x81600000, 0x81601000
    lists = [0x81602000 + i * 0x100 for i in range(4)]
    timers = [0x81603000, 0x81603100]
    world = symbols["hugeAnimStruct"]
    actor = world + 0xC04
    cancel = symbols["gStopCharacterTask"]
    events = []

    def write_pointer(address, value):
        cpu.mem_write(address, struct.pack(">I", value))

    def callback(cpu, address, size, name):
        a, b, c, d = (cpu.reg_read(UC_PPC_REG_3 + i) for i in range(4))
        if name == "removeCurrentDrawingItem":
            events.append(["remove"])
        elif name == "getHandTrackFlags":
            index = timers.index(a)
            events.append(["timer", index])
            cpu.reg_write(UC_PPC_REG_3, 0x20000000 if states[index] == 2 else 0)
        else:
            assert a == lists[3]
            events.append(["bind", b, lists.index(c) if c else -1, d])
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    for fn in ("removeCurrentDrawingItem", "getHandTrackFlags", "ACTShareBoneDisplayObject"):
        cpu.hook_add(UC_HOOK_CODE, callback, fn, begin=symbols[fn], end=symbols[fn])

    write_pointer(world + 0x60, destination)
    write_pointer(destination + 0x34, lists[3])
    write_pointer(symbols["gHandModels"], model)
    cpu.mem_write(actor + 0x162, struct.pack(">120H", *(0x1200 + 3 * i for i in range(120))))
    cpu.mem_write(symbols["gCharViewSlot"], bytes(1))
    nodes = []
    for row in range(3):
        links = 0x81604000 + 0x10 * row
        write_pointer(model + 0x34 + 0x90 * row, lists[row])
        cpu.mem_write(lists[row] + 6, struct.pack(">H", 3))
        write_pointer(lists[row] + 0x18, links)
        for j in range(3):
            nodes.append(0x81605000 + 0x200 * len(nodes))
            write_pointer(links + 4 * j, nodes[-1])

    # The caller queues this routine for these four character IDs. Each timer
    # is absent, inactive or active. Each three-bit mask selects usable nodes.
    for character, hand, mode, first, second, masks in product(
            (18, 38, 40, 41), range(2), range(7), range(3), range(3),
            (0, 0o421, 0o734, 0o340)):
        states = first, second
        for i, timer in enumerate(timers):
            write_pointer(symbols["gHandTracks"] + 4 * (i + 1), timer if states[i] else 0)
        for i, node in enumerate(nodes):
            write_pointer(node + 0x14, actor if masks & (1 << i) else 0)
        cpu.mem_write(symbols["gLeftHanded"], bytes([hand]))
        cpu.mem_write(symbols["gCharViewScene"] + 0x40, bytes([character]))
        cpu.mem_write(symbols["gMotionSelection"] + 0x44, bytes([mode]))
        cpu.mem_write(actor + 0x25A, b"\xff")
        events.clear()
        game.call("charView_extraHandTask")
        side = cpu.mem_read(actor + 0x25A, 1)[0]
        assert side in (0, 1) and not cpu.mem_read(cancel, 1)[0]
        yield [character, hand, mode, first, second, masks, 0], side, events.copy()

    cpu.mem_write(cancel, b"\x01")
    cpu.mem_write(actor + 0x25A, b"\xff")
    events.clear()
    game.call("charView_extraHandTask")
    assert events == [["remove"]] and not cpu.mem_read(cancel, 1)[0]
    yield [18, 0, 0, 0, 0, 0, 1], cpu.mem_read(actor + 0x25A, 1)[0], events


def main():
    game = GameCube()
    # Separate test addresses for this relocatable module and its zeroed BSS.
    game.load_rel("debug", 0x80600000, 0x80700000)
    samples = list(cases(game))
    with TemporaryDirectory() as folder:
        unit = Path(__file__).with_suffix(".c").resolve()
        exports = ["charView_extraHandTask", "setup", "side", "cancelled", "listAddress", "timerAddress"]
        module = compile_wasm(Path(folder), [unit], exports, imports=True)
        subprocess.run(["node", unit.with_suffix(".mjs"), module],
                       input=json.dumps(samples), text=True, check=True)


if __name__ == "__main__":
    main()
