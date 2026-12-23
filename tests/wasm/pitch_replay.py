"""Check pitcher decisions and both random streams across a WebAssembly restore."""

import json
from pathlib import Path
from random import Random
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


ACTIONS = ("resetPitcherPreAB", "pitcherAINewBatter", "pitcherAISelectMoundLocation", "pitcherAISelectPitch", "pitcherAISetCurve")
SOURCES = ("src/game/pitching/pitcher_ai.c", "src/game/math/game_math.c",
           "src/game/match_setup/ai_tables.c", "src/game/batting/at_bat_results.c",
           "src/game/match_setup/gameplay_tables.c", "src/game/replay/replay_inputs.c",
           "src/game/practice/batting_practice.c", "src/game/challenge/star_missions.c",
           "src/main/team_management/character_tables.c",
           "libs/PowerPC_EABI_Support/src/MSL_C/MSL_Common/rand.c")

# Byte offsets in the game REL or DOL. Keep the single-precision results
# as bit patterns, so rounding differences fail even if values are close.
INPUTS = {
    "g_d_GameSettings": [(7, 1), (8, 1), (0x11, 1)],
    "g_Practice": [(0x193, 1), (0x194, 1), (0x1C2, 1)],
    "g_GameLogic": [(8, 4), (12, 4), (16, 4), (20, 4), (24, 4), (0x14A, 1), (0x14B, 1)],
    "g_AiLogic": [(0x51, 1)],
    "g_Ball": [(0x1B4C, 4), (0x1B50, 4), (0x1B64, 2)],
    "g_Pitcher": [(0x149, 1), (0x159, 1)],
    "g_RunningLogic": [(0, 2), (2, 2)],
    "g_Scores": [(0, 4), (0xAA, 1), (0xAB, 1), (0xAD, 1)],
    "g_BallsStrikesOuts": [(0, 4), (8, 4)],
    "scoutState": [(0x46, 1)],
}
OUTPUTS = {
    "g_AiLogic": [(0x34, 4), (0x38, 4), (0x40, 2)] + [(i, 1) for i in range(0x49, 0x55)],
    "g_Ball": [(0x1B4C, 4), (0x1B50, 4)],
    "g_Pitcher": [(0x161, 1), (0x164, 1)],
}


def cases(game):
    rng = Random(12345)
    pick = rng.randrange
    a = game.address
    read = game.cpu.mem_read
    write = game.cpu.mem_write
    fields = [(a[k] + off, size) for k, group in INPUTS.items() for off, size in group]
    for i in range(4096):
        # Exhibition, practice, challenge and minigame RNG paths.
        mode = (0, 2, 5, 7)[i % 4]
        team = i // 4 % 2
        difficulty = i // 8 % 5
        pitch_class = i // 40 % 4
        bases = rng.choice([1, 0x11, 0x101, 0x1001, 0x1101, 0x1111])
        seed = rng.getrandbits(32)
        # Same order as INPUTS, with different difficulty settings for the two teams.
        initial = [
            mode, int(mode == 0), int(mode == 7),
            pick(6), pick(5), rng.choice([0, 255]),
            team, team, 1 - team, difficulty, 4 - difficulty, pick(6), pick(6),
            pick(7), pick(-1000000, 1000000), pick(-1000000, 1000000), pick(30000),
            pitch_class, pick(4), bases, bases,
            pick(1, 12), 9, 9, team, pick(3), pick(3), pick(2),
        ]
        write(a["g_AiLogic"], bytes(0xBC))
        write(a["g_Pitcher"], bytes(0x178))
        write(a["lbl_803CBA80"], seed.to_bytes(4, "big"))
        for (addr, size), value in zip(fields, initial, strict=True):
            write(addr, value.to_bytes(size, "big", signed=value < 0))
        for action in ACTIONS:
            game.call(action)
        result = [int.from_bytes(read(a[k] + off, size), "big")
                  for k, group in OUTPUTS.items() for off, size in group]
        yield [seed, initial, result, game.call("rand")]


def main():
    game = GameCube()
    game.load_game()
    exports = [*ACTIONS, *INPUTS, "srand", "rand", "__data_end"]
    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), SOURCES, exports)
        data = [ACTIONS, INPUTS, OUTPUTS, list(cases(game))]
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(data), text=True, check=True)


if __name__ == "__main__":
    main()
