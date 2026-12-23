#!/usr/bin/env python3

###
# Compares structure layouts between the console and a port's target. The game
# reads its files straight into C structures, so a size or an offset that
# changes breaks loading. Needs no game files and no code generation: Clang
# only parses each source file and prints the layouts it computed.
#
# Usage:
#   python3 tools/check_layouts.py [--target TRIPLE] [--disc-only]
#
# Two checks:
#   1. The structures in DISC (see docs/asset_formats.md) have the sizes and
#      offsets of the real files, on the console target and on TRIPLE.
#   2. Every structure in the game's own code has the same layout on both.
#
# Exits with 1 when a check fails. A 64-bit target always fails: its pointers
# are 8 bytes, and the files hold 4-byte offsets that loaders turn into
# pointers in place.
#
# A bit-field keeps its bit number in this output, but not its place in the
# file: PowerPC counts from the top bit of a byte and little-endian targets
# from the bottom one. The disc structures with bit-fields are listed at the
# end for that reason. CLANG overrides the compiler.
###

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from check_portable import FLAGS, MODULES, ROOT, sources, write_placeholders

CONSOLE = "powerpc-unknown-eabi"
BAR = re.compile(r"^\s*(\d+)(?::(\d+)-(\d+))? \|( +)(.*)$")
SIZE = re.compile(r"^\s*\| +\[sizeof=(\d+), align=(\d+)")

# file: {type: (size, {field: offset})}. A size counts one entry of a trailing array.
DISC = {
    "include/main/file/disk_read.h": {
        "AssetLoadInstructions": (0x10, {"compressionConstants": 0, "flagsAndSize": 4, "diskLocation": 8, "compressedSize": 0xC}),
    },
    "include/game/match_setup/match_loading.h": {"MatchFileDescriptor": (0x10, {})},
    "include/main/ui/ui_records.h": {
        "TextureRecord": (0x20, {"pixels": 4, "tlut": 8, "height": 0xC, "width": 0xE, "lodBias": 0x14, "gxFormat": 0x1B, "tlutEntries": 0x1C, "tlutFormat": 0x1E}),
    },
    "libs/C3/include/C3/actor.h": {
        "ActorLayout": (0x20, {"totalBones": 6, "hierarchy": 8, "geoPaletteName": 0x10, "skinFileID": 0x14, "userDataSize": 0x18, "userData": 0x1C}),
        "ActorBone": (0x1C, {"orientationCtrl": 0, "branch": 4, "geoFileID": 0x14, "boneID": 0x16, "inheritanceFlag": 0x18, "drawFlags": 0x1A}),
        "ActorLayoutFile": (0x3C, {"bones": 0x20}),
    },
    "libs/C3/include/C3/geoPalette.h": {
        "DODisplayData": (0x14, {"userDataSize": 4, "userData": 8, "numDescriptors": 0xC, "descriptorArray": 0x10}),
        "DODescriptor": (8, {"layout": 0, "name": 4}),
        "DODisplayLayout": (0x34, {"colorData": 4, "textureData": 8, "lightingData": 0xC, "displayData": 0x10, "numTextureChannels": 0x14, "minX": 0x1C, "maxZ": 0x30}),
        "PositionData": (8, {}), "ColorData": (8, {}), "TextureData": (0x10, {}), "LightingData": (0xC, {}),
        "DisplayData": (0xC, {"numStateEntries": 8}), "DisplayStateList": (0x10, {}),
    },
    "libs/C3/src/anim/animBank.c": {
        "ANIMBank": (0x18, {"animSequences": 4, "bankID": 8, "numSequences": 0xA, "numTracks": 0xC, "numKeyFrames": 0xE, "userDataSize": 0x10, "userData": 0x14}),
        "ANIMSequences": (0xC, {"sequenceName": 0, "trackArray": 4, "totalTracks": 8}),
        "struct ANIMAnimTrack": (0x10, {"keyFrames": 4, "totalFrames": 8, "trackID": 0xA, "quantizeInfo": 0xC, "animType": 0xD, "interpolationType": 0xE}),
    },
    "libs/C3/include/C3/unktypes.h": {"KeyFrame": (0xC, {"time": 0, "setting": 4, "interpolation": 8})},
    "libs/C3/src/skinning/SKNControl.c": {
        "sHdr": (0x24, {"posNrmShift": 6, "sk1ListArray": 8, "sk2ListArray": 0xC, "skAccListArray": 0x10, "skBzeroBase": 0x14, "skBzeroSize": 0x18, "flushIndices": 0x1C, "flushCount": 0x20}),
        "SK1List": (0x40, {"vertSrc": 0x30, "vertDst": 0x34, "boneIndex": 0x38, "count": 0x3A, "vertSrcOffset": 0x3C}),
        "SK2List": (0x74, {"m1": 0x30, "vertSrc": 0x60, "weights": 0x64, "vertDst": 0x68, "bone0Index": 0x6C, "count": 0x70, "vertSrcOffset": 0x72}),
        "SKAccList": (0x44, {"vertSrc": 0x30, "vertIndices": 0x34, "vertDst": 0x38, "weights": 0x3C, "boneIndex": 0x40, "count": 0x42}),
    },
    "include/main/ui/ui_keyframe.h": {
        "UIKeyframe": (0x50, {"time": 2, "mode": 4, "textureIndex": 6, "scale": 0xC, "pivot": 0x10, "pos": 0x14, "z": 0x18, "discZ": 0x1A, "u": 0x1C}),
        "UIAnimRecord": (0x28, {"index": 2, "pos": 4, "color": 8, "time": 0xC, "rot": 0xE, "scale": 0x10, "pivot": 0x14, "u": 0x18}),
    },
    "src/main/ui/ui_draw.c": {
        "UILayout": (0x10, {"recordWords": 5, "format": 6, "elementTable": 8, "colorTable": 0xC}),
        "UIPointerTable": (0xC, {"entries": 8}),
        "UITimeline": (0x10, {"keys": 4}),
        "UITimelineKey": (0xC, {"endAction": 2, "payload": 4}),
        "UIPartHeader": (4, {"subSize": 2}),
    },
    "include/main/text/text.h": {"TextBank": (8, {"count": 0, "strings": 4})},
    "include/main/model/morph_tracks.h": {
        "ActMorphSet": (0x10, {"groupCount": 2, "entryCount": 4, "groups": 8, "entries": 0xC}),
        "RelocFile": (0x14, {"seqCount": 2, "entryCount": 4, "seqs": 8, "entries": 0xC, "_10": 0x10}),
        "ActMorphGroup": (0xC, {"recordCount": 2, "recordStride": 4, "records": 8}),
        "ActMorphRecord": (0x10, {"id": 4, "comps": 6, "elemSize": 7, "spans": 8, "keyData": 0xC}),
        "ActMorphSpan": (4, {}),
        "ActMorphEntry": (0x10, {"index": 0, "current": 4, "buf": 8}),
        "ActorBindTrack": (0x10, {"index": 0, "ptr": 4, "value": 8, "unk0C": 0xC}),
        "MorphFileHeader": (0x10, {"tracks": 4, "categories": 8, "categoryCount": 0xC}),
        "EffectTrack": (8, {"keyCount": 2, "keys": 4}),
        "MorphKey": (4, {"weight": 2, "slot": 3}),
    },
    "src/main/model/model.c": {"BallModelArchive": (0x140, {"animBank": 0x120, "morphs": 0x130})},
    "src/game/stadium/stadium_draw.c": {
        "StadiumFileHeader": (0x34, {"skyLayout": 4, "collision": 8, "stadiumGeometry": 0xC, "skyGeometry": 0x10, "textures": 0x14, "sunTextures": 0x28, "sunBlockers": 0x2C, "extraTexture": 0x30}),
    },
    "src/game/camera/camera_script.c": {
        "CamMotionHdr": (0x10, {"length": 4, "numTracks": 6, "streams": 8}),
        "CamTimeTable": (8, {"entries": 4}),
        "CamChannel": (0x10, {"count": 4, "type": 6, "flags": 7, "target": 8, "keys": 0xC}),
        "CamTrackKey": (0x34, {"position": 4, "data": 0x10}),
    },
    "include/game/character_stats.h": {
        "StatTable": (0x3B, {"FieldingStats": 0x20, "CharID": 0x24, "FieldingArm": 0x26}),
        "CharacterStats": (0xA0, {"chemistry": 0x3B, "UnusedShorts": 0x74}),
    },
    "include/main/team_management/roster_data.h": {"ChallengeRoster": (0x48, {})},
    "include/main/sound/sound_setup.h": {
        "AudioGroupHeader": (0x1C, {"projectData": 0, "sampleDir": 8, "pool": 0x10, "samples": 0x18}),
    },
    "include/main/movie/movie.h": {
        "MovieDecoder": (0x1C0, {"blockCount": 0x18, "frameCount": 0x1C, "frameInterval": 0x24, "videoCapacity": 0x28, "audioCapacity": 0x30, "videoHeader": 0x34, "channels": 0x3C, "sampleRate": 0x40}),
    },
    # Memory card.
    "include/main/mcard/save.h": {
        "SaveBlockHeader": (4, {"size": 2}),
        "SaveOptions": (0x5B0, {"soundMode": 0x4C, "superstarUnlocked": 0x4F, "minigameUnlockLevel": 0x59C, "loadingTipsShown": 0x5AC}),
        "ChallengeTrackingStruct": (0x34, {"challengeCaptain": 4, "recruitmentStatus": 0x31}),
        "ChallengeState": (0x4508, {"carriedCharacters": 0xAF8, "mapActors": 0x1610, "mapObjects": 0x21E0, "savedLineup": 0x40B8, "mapNodes": 0x40EE, "gamesPlayed": 0x42EC, "coins": 0x43BC}),
        "SaveChallengeSlot": (0x450C, {"state": 4}),
        "SaveImage": (0x10000, {"header": 0x44, "options": 0x48, "challenge": 0x5F8, "padding": 0xD51C}),
    },
    "src/main/mcard/mcard.c": {
        "OpeningBnr": (0x1960, {"pixels": 0x20, "shortTitle": 0x1820, "comment": 0x18E0}),
        "TEXPalette": (0xC, {"descriptorArray": 8}),
        "TEXDescriptor": (8, {"CLUTHeader": 4}),
        "TEXHeader": (0x24, {"format": 4, "data": 8, "wrapS": 0xC, "LODBias": 0x1C}),
        "CLUTHeader": (0xC, {"format": 4, "data": 8}),
    },
}


class Layout:
    """One structure: its size, and its fields as (depth, offset, bits, text)."""

    def __init__(self, name):
        self.name, self.size, self.align, self.fields = name, None, None, []

    def key(self):
        return self.size, self.align, self.fields

    def top(self):
        """Offsets of the direct members, and of those in unnamed members."""
        found, stack = {}, []
        for depth, offset, _, text in self.fields:
            while stack and stack[-1] >= depth:
                stack.pop()
            unnamed = text.endswith(")") and "(anonymous" in text
            if not stack:
                if not unnamed:
                    found.setdefault(text.split()[-1], offset)
            if not unnamed:
                stack.append(depth)
        return found


def parse(output):
    layouts, current = [], None
    for line in output.splitlines():
        if line.startswith("*** Dumping AST Record Layout"):
            current = None
            continue
        if match := SIZE.match(line):
            if current:
                current.size, current.align = int(match[1]), int(match[2])
                layouts.append(current)
            current = None
        elif match := BAR.match(line):
            offset, low, high, indent, text = match.groups()
            text = text.replace(str(ROOT) + "/", "").strip()
            if current is None:
                current = Layout(text)
            else:
                current.fields.append((len(indent), int(offset), (low, high) if low else None, text))
    return layouts


def dump(unit, target, extracted):
    """Parse one file. A target with other pointer sizes gives errors in the code, but still the layouts."""
    module = Path(unit).parts[1] if unit.startswith("src/") else ""
    defines = [f"-D{name}={module}{name}" for name in ("_prolog", "_epilog", "_unresolved")] if module in MODULES else []
    command = [os.getenv("CLANG", "clang"), f"--target={target}", *[f for f in FLAGS if not f.startswith("-Werror")],
               f"-I{extracted}", *defines, "-I.", "-fsyntax-only", "-Xclang", "-fdump-record-layouts-complete"]
    result = subprocess.run([*command, unit], cwd=ROOT, capture_output=True, text=True)
    return parse(result.stdout), result.returncode, result.stderr


def probes(folder):
    """Write one unit for each file in DISC, with a structure around each type so that it is in the output by name."""
    units = {}
    for number, (file, types) in enumerate(DISC.items()):
        path = folder / f"probe{number}.c"
        lines = ['#include "types.h"', f'#include "{ROOT / file}"']
        lines += [f"struct Probe{index} {{ {name} value; }};" for index, name in enumerate(types)]
        path.write_text("\n".join(lines) + "\n")
        units[file] = path
    return units


def check_disc(file, types, layouts):
    """Return the wrong types and the types with bit-fields."""
    found = {layout.name: layout for layout in layouts}
    wrong, bits = {}, []
    for index, (name, (size, fields)) in enumerate(types.items()):
        layout = found.get(f"struct Probe{index}")
        if layout is None:
            wrong[name] = ["not found; was it renamed?"]
            continue
        # The first field is the probed type itself.
        layout.fields = layout.fields[1:]
        problems = [] if layout.size == size else [f"size 0x{layout.size:X}, not 0x{size:X}"]
        offsets = layout.top()
        for field, offset in fields.items():
            if field not in offsets:
                problems.append(f"no field {field}; was it renamed?")
            elif offsets[field] != offset:
                problems.append(f"{field} at 0x{offsets[field]:X}, not 0x{offset:X}")
        if problems:
            wrong[name] = problems
        if any(field[2] for field in layout.fields):
            bits.append(name)
    return wrong, bits


def reversed_bit_fields(old, new):
    """True if only bit-fields differ: LITTLE_ENDIAN_CPU (types.h) reverses some on purpose."""
    def rest(layout):
        return [field[:2] + field[3:] for field in layout.fields if not field[2]]
    if all(field[2] for field in old.fields + new.fields if "::" not in field[3]):
        return True  # only a view of a word's flags, such as UIRecordFlags
    return old.size == new.size and old.align == new.align and rest(old) == rest(new)


def first_difference(old, new):
    if old.size != new.size:
        return f"size 0x{old.size:X} becomes 0x{new.size:X}"
    for a, b in zip(old.fields, new.fields):
        if a != b:
            return f"{a[3]} moves from 0x{a[1]:X} to 0x{b[1]:X}"
    return f"alignment {old.align} becomes {new.align}"


def main():
    parser = argparse.ArgumentParser(description="Compare structure layouts between the console and a port's target.")
    parser.add_argument("--target", default="wasm32-unknown-unknown")
    parser.add_argument("--disc-only", action="store_true", help="check only the structures of the disc and memory card formats")
    args = parser.parse_args()
    failed = False

    with TemporaryDirectory() as work, ThreadPoolExecutor(os.cpu_count()) as pool:
        extracted = Path(work) / "include"
        write_placeholders(extracted)

        def both(unit):
            return [dump(unit, target, extracted) for target in (CONSOLE, args.target)]

        units = probes(Path(work))
        bit_fields, count = [], sum(map(len, DISC.values()))
        wrong = ({}, {})
        for file, results in zip(units, pool.map(both, map(str, units.values()))):
            for side, (layouts, code, errors) in enumerate(results):
                if not layouts or code and not side:
                    sys.exit(f"{file} does not compile for {(CONSOLE, args.target)[side]}:\n{errors[:2000]}")
                bad, bits = check_disc(file, DISC[file], layouts)
                wrong[side].update({f"{file}: {name}": problems for name, problems in bad.items()})
                if not side:
                    bit_fields += bits
        for side, target in enumerate((CONSOLE, args.target)):
            print(f"{target}: {count - len(wrong[side])} of {count} file structures have the right layout")
            for name, problems in wrong[side].items():
                print(f"  {name}: {'; '.join(problems)}")
            failed |= bool(wrong[side])

        if not args.disc_only:
            seen, different, broken = set(), {}, []
            files = [str(source) for source in sources()]
            for file, ((old, code, errors), (new, new_code, new_errors)) in zip(files, pool.map(both, files)):
                if code or not new:
                    broken.append((file, (errors or new_errors).strip().splitlines()[:1]))
                by_name = {layout.name: layout for layout in new}
                for layout in old:
                    if "__NSConstantString" in layout.name or "__va_list" in layout.name:
                        continue
                    seen.add((layout.name, str(layout.key())))
                    other = by_name.get(layout.name)
                    if other is None:
                        different[layout.name] = f"missing on {args.target} ({file})"
                    elif other.key() != layout.key() and not reversed_bit_fields(layout, other):
                        different[layout.name] = first_difference(layout, other)
            print(f"{len(seen)} structures in {len(files)} source files: {len(different)} differ between {CONSOLE} and {args.target}")
            for name in sorted(different):
                print(f"  {name}: {different[name]}")
            for file, error in broken:
                print(f"  {file} does not compile: {error}")
            failed |= bool(different or broken)

    if bit_fields:
        print("Bit-fields whose order in memory follows the byte order:", ", ".join(bit_fields))
    sys.exit(failed)


if __name__ == "__main__":
    main()
