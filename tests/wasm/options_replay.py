"""Check team options input against the original dispatcher, including same-frame locks."""

import base64
import itertools
import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm
from unicorn import UC_HOOK_CODE
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_LR, UC_PPC_REG_PC


SOURCES = ("src/main/frontend/game_settings_input.c", "src/main/frontend/control_options_screen.c",
           "src/main/frontend/game_settings_values.c", "src/main/frontend/start_game.c",
           "src/main/frontend/menu_state.c", "src/main/frontend/menu_header.c",
           "src/main/frontend/process_code_update.c",
           "src/main/frontend/cursor_lock.c", "src/main/sound/menu_music.c", "src/main/sound/sound_setup.c",
           "src/main/team_management/character_tables.c", "src/main/team_management/roster_data.c")
HANDLERS = {2: "gameSettingsControllerInputs", 3: "controlOptionsScreen"}
# State read or written by the two handlers. Keep the large, unrelated roster out of each snapshot.
REGIONS = {
    "settings": ("g_d_GameSettings", 0, 0x58),
    "ports": ("Static_Stats_Tables", 0x46F8, 4),
    "pads": ("Static_Stats_Tables", 0x472C, 12),
    "flags": ("Static_Stats_Tables", 0x48B0, 4),
    "screen": ("menuNumber", 0, 0x28),
    "cursors": ("gameSetupScreenState", 0, 0x16),
    "menu": ("gameSettings", 0, 0x70),
    "lock": ("gameSetUpStep", 0, 0x64),
    "sounds": ("menuMusic", 0, 0x10),
    "back": ("lbl_803CBCF0", 0, 4),
}
BUTTONS = (0, 1, 2, 4, 8, 12, 0x20, 0x40, 0x100, 0x200, 0x300, 0x208)
# Configured player ports and signed assignments in TeamSetup.
MAPPINGS = (((0, 1), (0, 1)), ((1, 0), (0, 1)), ((0, 1), (1, 0)),
            ((255, 1), (255, 1)), ((0, 255), (0, 255)), ((3, 2), (3, 2)))


def trace_calls(game):
    calls = []

    def intercept(cpu, address, size, info):
        name, count = info
        calls.append([name, *(cpu.reg_read(UC_PPC_REG_3 + i) for i in range(count))])
        cpu.reg_write(UC_PPC_REG_PC, cpu.reg_read(UC_PPC_REG_LR))

    for name, count in [("playMenuInputSound", 1), ("sndFXStartEx", 4), ("changeScene", 2)]:
        pc = game.address[name]
        game.cpu.hook_add(UC_HOOK_CODE, intercept, (name, count), begin=pc, end=pc)
    return calls


def encode(state):
    # Convert the nonzero multibyte fields to the wasm32 representation. The back flag
    # starts at -1 and can only become zero, so its four bytes are endian independent.
    for key, start, end in [("pads", 0, 12), ("menu", 0x30, 0x32)]:
        data = state[key]
        for i in range(start, end, 2):
            data[i], data[i + 1] = data[i + 1], data[i]
    return {k: base64.b64encode(v).decode("ascii") for k, v in state.items()}


def scenario(game, calls, phase, mode, mapping, first, second):
    players, ports = mapping
    state = {k: bytearray(size) for k, (_, _, size) in REGIONS.items()}
    seed = BUTTONS.index(first) * 17 + BUTTONS.index(second) * 7 + MAPPINGS.index(mapping)
    state["settings"][6:8] = bytes([2 if seed % 11 == 0 else 0, mode])
    state["settings"][0x50:0x52] = bytes(players)
    state["ports"][:2] = bytes(ports)
    for i, mask in enumerate((first, second)):
        struct.pack_into(">HHH", state["pads"], 6 * i, mask, mask & ~15, mask & 15)
    menu = state["menu"]
    struct.pack_into(">H", menu, 0x30, phase)
    menu[0x36] = phase - 2
    menu[0x3B:0x40] = bytes([0, seed % 2, 1, seed % 5, 0])
    menu[0x45:0x4D] = bytes((seed + i) % 2 for i in range(8))
    rows = 5 if phase == 2 else (2 if mode == 6 else 4)
    menu[0x65:0x67] = bytes([seed % rows, (seed + 1) % rows])
    state["screen"][8] = 0x7F
    state["back"][:] = b"\xff" * 4
    state["lock"][1:0x55] = bytes(range(1, 0x55))
    if seed % 13 == 0:
        state["lock"][0x5D + seed % 2] = 0x30

    for key, (name, offset, _) in REGIONS.items():
        game.cpu.mem_write(game.address[name] + offset, bytes(state[key]))
    calls.clear()
    game.call("updateGameSettingsScreen")
    result = {key: game.cpu.mem_read(game.address[name] + offset, size)
              for key, (name, offset, size) in REGIONS.items()}
    return dict(phase=phase, mode=mode, mapping=mapping, buttons=[first, second],
                initial=encode(state), expected=encode(result), calls=calls.copy())


def main():
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        exports = sorted({name for name, _, _ in REGIONS.values()}) + list(HANDLERS.values())
        module = compile_wasm(work, SOURCES, exports, imports=True)
        game = GameCube()
        calls = trace_calls(game)
        cases = work / "inputs.jsonl"
        modes = (0, 5, 6)
        total = len(HANDLERS) * len(modes) * len(MAPPINGS) * len(BUTTONS) ** 2
        with cases.open("w") as out:
            print(json.dumps(dict(regions=REGIONS, handlers=HANDLERS, total=total)), file=out)
            for args in itertools.product(HANDLERS, modes, MAPPINGS, BUTTONS, BUTTONS):
                print(json.dumps(scenario(game, calls, *args)), file=out)
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module, cases], check=True)


if __name__ == "__main__":
    main()
