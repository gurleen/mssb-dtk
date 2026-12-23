"""Check the player tables and hit-by-pitch bounds against the original game REL."""

from itertools import product
import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


CHECK = "pitch_checkHitByPitch"
STATE = ("g_Batter", "g_Pitcher", "g_GameLogic", "g_Practice", "g_Minigame")
# Element width and count. Compare float bit patterns as well as the integer tables.
TABLES = {
    "characterStaticIndexes": (1, 54 * 6),
    "BatterHitbox": (4, 54 * 9),
    "ChargePowerConstants": (1, 54 * 2),
    "hitByPitchHitboxes": (1, 32 * 3),
    "batterRunDelayFrames": (1, 1),
    "runnerCharConsts": (1, 54 * 5),
    "runnerAnimFrames": (2, 54 * 3),
    "FielderHitboxConsts": (2, 55 * 8),
    "throwWindupReleaseFrames": (1, 54 * 5),
    "bodyCheckAnimFrames": (1, 54 * 4),
    "wallJumpAnimLeadFrames": (1, 1),
    "characterHeightsCm": (2, 54),
    "celebrationVoiceFrames": (2, 32 * 4),
}


def tables(game):
    result = {}
    for name, (width, count) in TABLES.items():
        data = game.cpu.mem_read(game.address[name], width * count)
        result[name] = b"".join(data[i:i + width][::-1] for i in range(0, len(data), width)).hex()
    return result


def cases(game):
    read = game.cpu.mem_read
    write = game.cpu.mem_write
    batter, pitcher, logic, practice, minigame = (game.address[key] for key in STATE)
    for char_id, hand in product(range(54), range(2)):
        group = read(game.address["characterStaticIndexes"] + 6 * char_id + 2, 1)[0]
        front, right, left = read(game.address["hitByPitchHitboxes"] + 3 * group, 3)
        # Sample just inside and just outside each edge, including fractional
        # negative centimeters which truncate toward zero on the console.
        positions = [(0, 0), (0, -0.75), (0, -1.25)]
        for delta in (-0.25, 0, 0.75, 1.25):
            positions.extend(((right + delta, 0), (-left - delta, 0), (0, front + delta)))
        inputs = [(x, z, 0) for x, z in positions] + [(0, 0, mode) for mode in range(1, 6)]
        write(batter, struct.pack(">ff", 0.25, -0.5))
        write(batter + 0x62, struct.pack(">h", char_id))
        write(batter + 0x7B, bytes([hand]))
        for x, z, mode in inputs:
            pitch_x = 0.25 + (-x if hand else x) / 100
            pitch_z = -0.5 + z / 100
            write(pitcher, struct.pack(">fff", pitch_x, 1.0, pitch_z))
            write(logic + 0x121, bytes([11 if mode in (1, 2) else 0]))
            write(practice + 0x1DB, bytes([mode == 2]))
            write(minigame + 0x1A2A, bytes([2 if mode == 3 else 0]))
            write(batter + 0x66, struct.pack(">h", mode == 4))
            write(pitcher + 0x156, bytes([mode == 5]))
            write(batter + 0x93, b"\0")
            game.call(CHECK)
            hit = read(batter + 0x93, 1)[0]
            if x == z == 0 and hit != int(mode in (0, 2)):
                raise AssertionError((char_id, hand, mode, hit))
            yield [char_id, hand, pitch_x, pitch_z, mode, hit]


def main():
    game = GameCube()
    game.load_game()
    sources = ("src/game/pitching/pitcher.c", "src/game/match_setup/character_constants.c",
               "src/game/replay/replay_inputs.c", "src/game/practice/batting_practice.c",
               "src/game/minigame/minigame_framework.c", "src/main/team_management/character_tables.c")
    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), sources, [CHECK, *STATE, *TABLES])
        data = [tables(game), list(cases(game))]
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(data), text=True, check=True)


if __name__ == "__main__":
    main()
