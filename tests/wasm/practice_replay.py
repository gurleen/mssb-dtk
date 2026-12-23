"""Compare both practice input streams with the original game REL, frame by frame."""

from itertools import product
import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


SCRIPT = 0x81604000
STEP = "playPracticeCPUInputs"


def trace(game, batting, attack, defense):
    write = game.cpu.mem_write
    read = game.cpu.mem_read
    practice = game.address["g_Practice"]
    scene = game.address["g_System"] + 0x28
    controls = game.address["g_Controls"]
    port = (attack ^ defense) & 3

    # Give both teams a new button and a direction. Hold them for two and four
    # frames, then pause for an A press before ending the script.
    commands = [0x1100, 0x100, 0x1200, attack, 2, 0x1300, 0x200, 0x1400, defense, 4,
                0x100, 4, 0x300, 0x7F00]
    write(SCRIPT, struct.pack(f">{len(commands)}H", *commands))
    write(game.address["g_GameLogic"] + 4, struct.pack(">II", batting, 1 - batting))
    write(practice, bytes(0x1F0))
    write(practice + 0x20, struct.pack(">II", SCRIPT, port))
    write(controls, bytes(0x40))
    write(scene, bytes(1))

    frames = []
    for frame in range(7):
        if frame == 5:
            write(practice + 0x1CC, b"\x01")
            write(controls + 16 * port + 6, struct.pack(">H", 0x100))
        game.call(STEP)
        state = read(practice, 0x1F0)
        # Convert the two input records, slot number and active timers to
        # little-endian. Pointers are specific to each runtime.
        for start, end in ((0, 10), (16, 26), (0x174, 0x180)):
            for i in range(start, end, 2):
                state[i], state[i + 1] = state[i + 1], state[i]
        state[0x20:0x28] = struct.pack("<II", 0, port)
        frames.append((state + read(scene, 1)).hex())
    if not state[0x1CE]:
        raise AssertionError("Practice script did not finish")
    return [batting, port, commands, frames]


def main():
    game = GameCube()
    game.load_game()
    sources = ("src/game/practice/guided_practice.c", "src/game/practice/batting_practice.c",
               "src/game/replay/replay_inputs.c", "src/game/baserunning/runner.c",
               "src/game/camera/camera.c", "src/main/system/main.c")
    exports = [STEP, "g_Practice", "g_GameLogic", "g_Controls", "g_System", "__heap_base"]
    cases = [trace(game, *case) for case in product(range(2), range(16), range(16))]
    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), sources, exports)
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(cases), text=True, check=True)


if __name__ == "__main__":
    main()
