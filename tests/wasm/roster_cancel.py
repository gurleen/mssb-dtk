"""Compare individual roster cancellations and two-port resets with the menus REL."""

from itertools import product
import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_CODE
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_LR, UC_PPC_REG_PC


# Symbol, byte offset, length and element width. Only the cursors, captains
# and scene substep need byte swapping when passed to the browser build.
REGIONS = [
    ("g_d_GameSettings", 7, 1, 1),
    ("g_d_GameSettings", 0x10, 1, 1),
    ("Static_Stats_Tables", 0x46E0, 8, 4),
    ("Static_Stats_Tables", 0x46F8, 4, 1),
    ("Static_Stats_Tables", 0x4756, 56, 1),
    ("cursorPositions", 0, 0x5C, 1),
    ("gameSetUpStep", 0x55, 8, 1),
    ("cssWork", 0, 0x10, 4),
    ("cssWork", 0x10, 0x58, 1),
    ("capSelectState", 0x2E, 2, 1),
    ("captainLoadFlags", 0, 2, 1),
    ("menuFxVolumes", 3, 1, 1),
    ("scene", 4, 2, 2),
]
CALLS = {"updateCharacterSelectProcessCode": 2, "sndFXStartEx": 4, "charGrid_setSlotTeam": 3,
         "setVariantsSelected": 3, "cursorSndFx": 1}


def scenarios():
    for args in product(range(2), (9, 10), (1, 5), range(4), range(4), range(4), range(2)):
        yield (*args, 0)
    # Rotate the position map so that each cursor can point at each roster slot.
    for port, cursor, mode, rotation in product(range(2), range(9), (1, 5), range(9)):
        slot = (cursor - rotation) % 9
        choices = (None,) if slot == 0 else (255, 54, 0, 53)
        for character in choices:
            yield port, cursor, mode, 0, 0, character, 0, rotation


def cases(game):
    cpu, symbols = game.cpu, game.address
    symbols["scene"] = 0x81600000
    cpu.mem_write(symbols["menuControlVariables"], struct.pack(">I", symbols["scene"]))
    sound = bytes(cpu.mem_read(symbols["menuFxVolumes"] + 3, 1))
    events = []

    def callback(cpu, address, size, name):
        args = [cpu.reg_read(UC_PPC_REG_3 + i) for i in range(CALLS[name])]
        events.append([name, *args])
        cpu.reg_write(UC_PPC_REG_3, 0)
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    for fn in CALLS:
        cpu.hook_add(UC_HOOK_CODE, callback, fn, begin=symbols[fn], end=symbols[fn])

    def snapshot():
        return [cpu.mem_read(symbols[name] + offset, length).hex()
                for name, offset, length, _ in REGIONS]

    # -1 and 54 are empty slots. Exercise the two bytes adjacent to the
    # availability array as well as real characters on the other team.
    resets = [0, 0]
    single_removals = [0, 0]
    for port, cursor, mode, active, ready, roster, locked, rotation in scenarios():
        captains = (3, 17)
        teams = [[cap, *range(22 + 8 * i, 30 + 8 * i)] for i, cap in enumerate(captains)]
        if cursor >= 9:
            teams[port][1:] = ([255] * 8, [54] * 8, [54, 255] * 4, [1, 255] * 4)[roster]
        elif roster is not None:
            teams[port][(cursor - rotation) % 9] = roster
        selection = bytearray(0x5C)
        selection[2:0x14] = bytes(teams[0] + teams[1])
        selection[0x14:0x26] = bytes((i + rotation) % 9 for i in range(9)) * 2
        selection[0x26:0x38] = bytes(range(1, 19))
        selection[0x4A:] = bytes(range(19, 37))
        lineup = bytearray(0x68)
        struct.pack_into(">4i", lineup, 0, cursor, cursor, 2, 4)
        for offset in (0x37, 0x3D, 0x45, 0x5F):
            lineup[offset:offset + 2] = b"\x01\x01"
        lineup[0x3F] = locked
        ports = bytes((ready & 1, ready >> 1))
        flags = bytes((active & 1, active >> 1, 0, 0, 1, 2, 0, 0))
        table = bytearray([0xA5] + [0] * 54 + [0x5A])
        for char in teams[0] + teams[1]:
            if char < 54:
                table[char + 1] = 1
        values = (bytes([mode]), b"\x01", struct.pack(">2i", *captains), bytes((2, 3, 0, 1)),
                  table, selection, flags, lineup[:16], lineup[16:], ports, bytes(2), sound, bytes(2))
        for (name, offset, length, _), data in zip(REGIONS, values, strict=True):
            assert len(data) == length
            cpu.mem_write(symbols[name] + offset, bytes(data))
        initial = snapshot()
        events.clear()
        game.call("characterSelectBPress", port)
        changed = any(event[0] == "charGrid_setSlotTeam" for event in events)
        if cursor < 9:
            assert changed == (roster not in (None, 255))
            single_removals[port] += changed
            if roster == 54:
                assert cpu.mem_read(symbols["Static_Stats_Tables"] + 0x478D, 1)[0] == 0
        elif changed:
            resets[port] += 1
            start = symbols["Static_Stats_Tables"] + 0x4756
            assert cpu.mem_read(start, 1)[0] == (0 if roster in (0, 2) else 0xA5)
            assert cpu.mem_read(start + 55, 1)[0] == (0 if roster in (1, 2) else 0x5A)
        yield port, initial, snapshot(), events.copy()
    assert resets == [18, 18]
    assert single_removals == [432, 432]


def main():
    game = GameCube()
    game.load_rel("menus", 0x80600000, 0x80900000)
    samples = list(cases(game))
    with TemporaryDirectory() as folder:
        unit = Path(__file__).with_suffix(".c").resolve()
        exports = ["characterSelectBPress", *dict.fromkeys(name for name, *_ in REGIONS)]
        module = compile_wasm(Path(folder), [unit], exports, imports=True)
        subprocess.run(["node", unit.with_suffix(".mjs"), module],
                       input=json.dumps([REGIONS, samples]), text=True, check=True)


if __name__ == "__main__":
    main()
