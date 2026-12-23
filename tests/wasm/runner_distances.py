"""Compare Chain Chomp Sprint's two distance callbacks with the original game REL."""

import json
from pathlib import Path
import random
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


CALLBACKS = ("ccsAI_compareDistF32", "ccsAI_compareTargetDist")


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def distances():
    # Include close finishes where a single rounding step changes the integer result.
    rng = random.Random(37)
    for i in range(2048):
        left = f32(rng.randrange(-1000, 4001) * 0.001)
        if i % 2:
            right = f32(left + rng.randrange(-12, 13) * 0.01)
        else:
            right = f32(rng.randrange(-1000, 4001) * 0.001)
        yield left, right


def main():
    game = GameCube()
    game.load_game()
    a, b = 0x81604000, 0x81604010
    pairs = []
    for left, right in distances():
        game.cpu.mem_write(a, struct.pack(">fI", left, 0x10321915))
        game.cpu.mem_write(b, struct.pack(">fI", right, 0x1439111A))
        results = [game.call(name, a, b) for name in CALLBACKS]
        # Catch missing relocations and accidental changes to both callbacks.
        expected = int(f32(100 * left - f32(100 * right))) & 0xFFFFFFFF
        if results != [expected, expected]:
            raise AssertionError((left, right, expected, results))
        pairs.append([left, right, results])

    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), ["src/game/minigame/chain_chomp_sprint.c"], [*CALLBACKS, "__heap_base"])
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps([CALLBACKS, pairs]), text=True, check=True)


if __name__ == "__main__":
    main()
