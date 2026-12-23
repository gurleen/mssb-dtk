"""Compare minigame model frame selection with the original game REL."""

import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


# Callback, first actor, count, first selector in g_Minigame, stride, table size.
GROUPS = (
    ("mm_SetBarrelColour", 0, 15, 0x891, 0x34, 4),
    ("mm_SetPiranhaBallColour", 0x85, 50, 0x1B84, 1, 4),
    ("mm_SetPiranhaColour", 0x82, 3, 0x2C, 0x38, 8),
)


def cases(game):
    write = game.cpu.mem_write
    table = 0x81000000
    frames = table + 0x8500
    write(game.address["hugeAnimStruct"] + 0x68, struct.pack(">I", table))
    for name, first, count, offset, stride, size in GROUPS:
        for i in range(count):
            actor = first + i
            # Only the selected actor has a model. The last group operates on
            # the model itself while the others select its first child.
            links = [
                (0x34 + 0x90 * actor, 0x8000),
                (0x8018, 0x8100), (0x8100, 0x8200),
                (0x8014 if name == "mm_SetPiranhaColour" else 0x8214, 0x8300),
                (0x8308, 0x8400), (0x840C, 0x8500),
            ]
            for field, target in links:
                write(table + field, struct.pack(">I", table + target))
            selector = offset + i * stride
            for value in range(size):
                write(game.address["g_Minigame"] + selector, bytes([value]))
                write(frames, b"\xa5" * 128)
                game.call(name, actor)
                result = game.cpu.mem_read(frames, 128)
                yield [name, actor, links, selector, value, result.hex()]
            write(table + links[0][0], bytes(4))
            write(table + links[3][0], bytes(4))


def main():
    game = GameCube()
    game.load_game()
    exports = [row[0] for row in GROUPS] + ["hugeAnimStruct", "g_Minigame", "__heap_base"]
    with TemporaryDirectory() as folder:
        sources = ("src/game/minigame/minigame_models.c", "src/game/minigame/minigame_framework.c", "src/main/model/model.c")
        module = compile_wasm(Path(folder), sources, exports)
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(list(cases(game))), text=True, check=True)


if __name__ == "__main__":
    main()
