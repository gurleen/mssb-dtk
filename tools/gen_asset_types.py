#!/usr/bin/env python3

###
# Writes platform/common/asset_types.inc, the type of each file in ZZZZ.dat for
# platform/common/asset_swap.c. Uses only the names and offsets in
# config/GYQE01/assets.txt. Needs no game files.
#
# Usage:
#   python3 tools/gen_asset_types.py [--check]
#
# --check fails if the file is out of date, and writes nothing.
###

import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "config/GYQE01/assets.txt"
OUTPUT = ROOT / "platform/common/asset_types.inc"

# The first pattern that matches the whole name counts.
KINDS = [(re.compile(pattern), kind) for pattern, kind in (
    (r"movie/.*", "RAW"),
    (r"char/shared/handpose_event_set_29", "RAW"),  # an older format that nothing reads
    (r"(aram/)?char/shared/handpose_.*", "MORPH"),
    (r"aram/char/\w+/handpose_.*", "MORPH"),
    (r"aram/char/monty_mole/glove_r", "MORPH"),  # a track file, in spite of its name
    (r"aram/char/\w+/textures", "TEXTURE_FILE"),
    (r"(aram/)?char/\w+/model(_lod)?", "CHARACTER_MODEL"),
    (r"(aram/)?char/\w+/anim_.*", "ANIMATION"),
    (r"(aram/)?char/\w+/(hand|glove)_.*", "HAND_ITEM"),
    (r"hand/debug_viewer/.*", "DEBUG_HANDS"),
    (r"text/.*", "TEXT"),
    (r"audio/sequenced_songs.*", "SONGS"),
    (r"audio/.*", "SOUND_GROUP"),
    (r"tex/menu_font_pages", "FONT_PAGES"),
    (r"tex/debug_menu_icons_5", "TEXTURES_ONLY_KNOWN"),
    (r"tex/.*|stadium/previews", "TEXTURES"),
    (r"stadium/props/(\w+)", r"PROPS_\1"),
    (r"stadium/\w+", "STADIUM"),
    (r"prop/challenge_map/ground", "CHALLENGE_GROUND"),
    (r"prop/(challenge_map|captain_select)/.*", "MAP_MODEL"),
    (r"prop/skin_test/.*", "SKIN_TEST"),
    (r"prop/(toy_)?ball", "BALL_MODELS"),
    (r"prop/ball_shadow", "COMMON_MODELS"),
    (r"prop/coin", "MODEL_TRIPLE"),
    (r"prop/mushroom_cup", "CUPS"),
    (r"prop/(pitching_machine|team_star|contact_words|chain)", r"\1"),
    (r"data/camera_data_sets", "CAMERA"),
    (r"data/character_stats_and_lineups", "STATS"),
)]


def assets():
    """Yield the name and the offset in ZZZZ.dat of each file."""
    for line in ASSETS.read_text().splitlines():
        fields = line.split()
        if not fields or line.startswith("#"):
            continue
        if fields[0] == "aram_chunk":  # the offsets below it already include it
            continue
        yield fields[0], int(fields[1], 0)


def kind_of(name):
    stem = name.removesuffix(".dat")
    for pattern, kind in KINDS:
        if match := pattern.fullmatch(stem):
            return "ASSET_" + match.expand(kind).upper()
    raise ValueError(f"No type for {name}")


def generate():
    lines = ["/* Written by tools/gen_asset_types.py from config/GYQE01/assets.txt. */"]
    last = -1
    for name, offset in sorted(assets(), key=lambda asset: asset[1]):
        if offset == last:
            raise ValueError(f"Two files at {offset:#x}")
        last = offset
        lines.append(f"{{ 0x{offset:08X}, {kind_of(name)} }}, /* {name} */")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description="Write platform/common/asset_types.inc.")
    parser.add_argument("--check", action="store_true", help="only compare")
    args = parser.parse_args()
    text = generate()
    if args.check:
        if not OUTPUT.exists() or OUTPUT.read_text() != text:
            sys.exit(f"{OUTPUT.relative_to(ROOT)} is out of date: run python3 tools/gen_asset_types.py")
        return
    OUTPUT.write_text(text)


if __name__ == "__main__":
    main()
