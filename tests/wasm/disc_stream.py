"""Compare disc decompression with the GYQE01 DOL and its three original RELs."""

import json
from pathlib import Path
import random
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

from harness import GAME, GameCube, ROOT, compile_wasm, original

sys.path.insert(0, str(ROOT))
from decompress import LOOKBACK_BITS, REL_NAMES, REPETITION_BITS, find_rels

ARCHIVE = GAME / "files/aaaa.dat"

HEADER, SRC, DST = 0x80B00000, 0x80C00000, 0x80D00000


def encode(fields):
    # Fields start in the low bits of a big-endian word. A split field
    # stores its high part at the end of one word and its low part in the next.
    word = used = 0
    data = bytearray()
    for value, width in fields:
        count = min(width, 32 - used)
        word |= (value >> (width - count)) << used
        used += count
        if used == 32:
            data.extend(word.to_bytes(4, "big"))
            used = width - count
            word = value & ((1 << used) - 1)
    if used:
        data.extend(word.to_bytes(4, "big"))
    return bytes(data)


def streams(game):
    # SetReadParameters normally wakes a worker. Call the decoder synchronously.
    game.cpu.mem_write(game.address["OSResumeThread"], bytes.fromhex("4e800020"))
    state = game.address["gDataDecompressorValues"]
    guard = b"\xa5" * 32
    rng = random.Random(631)
    for i in range(1024):
        distance_bits, length_bits = ((11, 4), (5, 3), (8, 5), (12, 4))[i % 4]
        widths = length_bits << 8 | distance_bits
        mode = (i // 4) % 4
        fields = []
        expected = bytearray()
        for j in range(1 + i % 31):
            if not expected or rng.randrange(3) == 0:
                value = rng.randrange(256)
                fields.extend(((1, 1), (value, 8)))
                expected.append(value)
            else:
                distance = rng.randint(1, min(len(expected), 1 << distance_bits))
                length = rng.randrange(1 << length_bits) + 2
                fields.extend(((0, 1), (distance - 1, distance_bits), (length - 2, length_bits)))
                for _ in range(length):
                    expected.append(expected[-distance])
            if mode == 2 and len(expected) >= 1 << (distance_bits - 1):
                break

        size = len(expected)
        if mode == 2:  # Reach before the start of the output.
            fields.extend(((0, 1), ((1 << distance_bits) - 1, distance_bits), (0, length_bits)))
            size += 2
        elif mode == 3:  # The run would exceed the requested output size.
            fields.extend(((0, 1), (0, distance_bits), (1, length_bits)))
            size += 1

        data = encode(fields)
        game.cpu.mem_write(SRC, data)
        game.cpu.mem_write(DST - 32, guard + b"\xa5" * size + guard)
        game.cpu.mem_write(HEADER, struct.pack(">4I", widths, 0x40000000 | size, 0, len(data)))
        game.call("SetReadParameters", HEADER, SRC, DST, 0)
        game.call("DecompressDiskData")
        block = game.cpu.mem_read(state, 0x368)
        left, _, offset, bits = struct.unpack_from(">iIII", block, 0x338)
        written = struct.unpack_from(">I", block, 0x358)[0] - DST
        output = game.cpu.mem_read(DST - 32, size + 64)
        if (output != guard + expected + b"\xa5" * (size - len(expected)) + guard
                or block[0x364] != int(mode >= 2) or written != len(expected)):
            raise AssertionError((i, size, written))
        yield [widths, size, data.hex(), expected.hex(), left, offset, bits, block[0x361], block[0x364]]


def archives():
    rows = find_rels(original("sys/main.dol"), ARCHIVE.stat().st_size)
    for name, (offset, compressed, size) in zip(REL_NAMES, rows, strict=True):
        if len(original("files/" + name)) != size:
            raise AssertionError(name)
        yield [REPETITION_BITS << 8 | LOOKBACK_BITS, offset, compressed, str(GAME / "files" / name)]


def main():
    with TemporaryDirectory() as folder:
        module = compile_wasm(Path(folder), ["src/main/file/disk_read.c"],
                              ["SetReadParameters", "DecompressDiskData", "gDataDecompressorValues",
                               "__heap_base"], imports=True)
        cases = [list(streams(GameCube())), str(ARCHIVE), list(archives())]
        subprocess.run(["node", Path(__file__).with_suffix(".mjs"), module],
                       input=json.dumps(cases).encode(), check=True)


if __name__ == "__main__":
    main()
