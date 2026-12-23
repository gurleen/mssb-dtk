"""Compare Challenge Mode code built for wasm32 against the original GYQE01 DOL."""

import base64
import itertools
import json
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from harness import GameCube, compile_wasm


SOURCES = ("src/main/challenge/challenge_progress.c", "src/main/mcard/save_state.c", "src/main/system/sub.c",
           "src/main/team_management/character_tables.c", "src/main/team_management/roster_data.c")
UPDATES = ("challenge_checkRecruitment", "challenge_leftoverTeammatesJoinBowserJr", "challengeDrawStarsOnMissionMenu")
COUNTS = ("challenge_countRecruitedCharacters", "challenge_hasRecruitedEnoughNonBowserCharacters", "intermediateStatBuffForScoutFlags")
BY_CHARACTER = ("challenge_isCharRecruited", "countStarMissionsCompleted", "challenge_getStarRank",
                "determineIfMissionDescriptionIsShown", "intermediateStatBuffForCompletedMissions")
GLOBALS = ("g_Challenge", "g_d_GameSettings", "Static_Stats_Tables", "scoutFlagTables")


def encode(state):
    return base64.b64encode(state).decode("ascii")


def scenario(game, level, team, seed):
    """Vary the opponent, eligibility flags, recruitment and mission statuses."""
    addr = game.address
    cpu = game.cpu
    captains = cpu.mem_read(addr["challengeCaptainCharIDs"], 6)
    scouts = cpu.mem_read(addr["scoutFlagTables"], 54 * 28)
    opponent = (team + 1 + seed % 5) % 6
    rival = 19 if seed & 1 else captains[opponent]
    captain = 9 if seed & 2 else rival
    mode = 0 if seed == 15 else 5
    cpu.mem_write(addr["g_d_GameSettings"] + 7, bytes([mode]))
    cpu.mem_write(addr["g_d_GameSettings"] + 0x37, bytes([level]))
    cpu.mem_write(addr["Static_Stats_Tables"] + 0x46E4, struct.pack(">I", captain))

    state = bytearray(0x4508)
    state[0x4415] = level
    state[0x441C:0x4420] = bytes([team, captains[team], opponent, rival])
    state[0x4422] = seed % 7
    state[0x44EF:0x44F1] = bytes([seed >> 2 & 1, seed >> 3 & 1])
    for i in range(54):
        slot, row = i * 0x34, i * 28
        flags = scouts[row + 4 + level * 6 + team]
        struct.pack_into(">I", state, slot, addr["scoutFlagTables"] + row)
        state[slot + 4:slot + 6] = scouts[row:row + 2]
        state[slot + 6] = flags if (i + seed) % 3 else 0
        state[slot + 49] = 1 if seed == 14 else (i + seed) % 3
        for j in range(10):
            status = [0, 255, 254, 1, (i + j) % 12][(i * 7 + j * 3 + seed) % 5]
            state[slot + 9 + 2 * j] = status

    ptr = addr["g_Challenge"]
    cpu.mem_write(ptr, bytes(state))
    for name in UPDATES:
        game.call(name)
    expected = cpu.mem_read(ptr, len(state))
    counts = [game.call(name, floating=name == "intermediateStatBuffForScoutFlags") for name in COUNTS]
    values = [[game.call(name, i, floating=name == "intermediateStatBuffForCompletedMissions") for name in BY_CHARACTER] for i in range(54)]
    stars = [[game.call("isStarMissionComplete", i, j) for j in range(10)] for i in range(54)]
    if cpu.mem_read(ptr, len(state)) != expected:
        raise RuntimeError("A PowerPC query changed the mission state")
    return dict(level=level, team=team, seed=seed, mode=mode, captain=captain,
                input=encode(state), expected=encode(expected),
                counts=counts, values=values, stars=stars)


def main():
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        exports = GLOBALS + UPDATES + COUNTS + BY_CHARACTER + ("isStarMissionComplete",)
        module = compile_wasm(work, SOURCES, exports)
        game = GameCube()
        cases = work / "cases.jsonl"
        with cases.open("w") as out:
            print(json.dumps(dict(scouts=game.address["scoutFlagTables"], updates=UPDATES,
                                  counts=COUNTS, functions=BY_CHARACTER)), file=out)
            for args in itertools.product(range(4), range(6), range(16)):
                print(json.dumps(scenario(game, *args)), file=out)
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module, cases], check=True)


if __name__ == "__main__":
    main()
