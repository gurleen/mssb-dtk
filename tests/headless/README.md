# Headless runs

These programs run the whole game without a console, graphics or sound: once from the C code, built with Clang for WebAssembly, and once from the original files in a PowerPC emulator. Both boot to the title, wait for the demo match and play it. After each simulated frame they write down the same variables, so the first difference shows where the C code (or a layer below it) goes wrong.

| File | Purpose |
| --- | --- |
| `reference.py`, `gekko.c` | Run the original `main.dol`, `menus.rel` and `game.rel` |
| `run.mjs` | Run `build/headless/game.wasm`, made by `tools/build_headless.py` |
| `state_fields.json` | The variables that both write down |
| `compare.py` | Find the first difference between two dumps |
| `test_maths.py`, `paired_singles.py` | Compare the matrix library and the C library's maths with the original, function by function |
| `test_asset_swap.py`, `asset_view.py`, `asset_swap.mjs` | Check the byte swapping of the asset files |

## Requirements

- The original GYQE01 files in `orig/GYQE01`: `sys/main.dol`, and `aaaa.dat` and `ZZZZ.dat` in `files`
- Python 3 with the `unicorn` package (tested with 2.1.4)
- For `reference.py`: a C compiler for this machine (`cc`). It builds `gekko.c` the first time.
- For the C build: Node, Clang with wasm32 support and `wasm-ld` (`CLANG` and `WASM_LD` choose others), and the headers in `build/GYQE01/include` from a normal build

## Comparing a match

```sh
python3 tests/headless/reference.py --quiet --frames 600 --dump build/reference/dump.jsonl

python3 tools/build_headless.py
node tests/headless/run.mjs --quiet --frames 600 --dump build/headless/dump.jsonl

python3 tests/headless/compare.py build/reference/dump.jsonl build/headless/dump.jsonl
```

600 frames take about 15 seconds in `reference.py` and give a dump of 34 MB. The first demo match has 7737 frames, and it takes about four minutes. After each match the next one starts. The dumps hold values from the game's files, so keep them in `build`.

A dump has one JSON line for each call of `simulate1FrameOfTheGame`, written when it returns: `{"frame": 1, "values": {...}}`. A float is written as its 32 bits.

## Finding a cause

`compare.py` names the first frame and the fields. Then:

```sh
# The functions that the original enters in frame 812, with their callers (r8900 instead of 812: in retrace 8900)
python3 tests/headless/reference.py --quiet --frames 812 --trace 812

# Every write to a variable, with the place in the original code
python3 tests/headless/reference.py --quiet --frames 812 --watch g_Ball+0x1B4C,4

# The whole memory after frame 812
python3 tests/headless/reference.py --quiet --frames 812 --memory 812:build/reference/812.bin
```

`--fields` takes another list of variables. An entry in the list has `name`, `module`, `symbol`, `offset`, `type` and, for an array, `count`. The symbols are those of `config/GYQE01` and the offsets are the console's. If several files have a variable of that name, `unit` is the name of the file. `original` is the name in `symbols.txt` when it differs from the name in the C code.

## The world that both runs see

- No controllers and no memory card. Sounds never start.
- The clock starts at a fixed value and advances by one video frame (675000 ticks) at each retrace.
- A load is finished as soon as it is asked for.
- The game starts at the title screen, without the health warning, the logos and the opening movie. After a demo match the title would play the movie. It starts another match instead.

`reference.py` replaces the SDK functions that need hardware. The rest of the SDK is the original code, such as the matrix library, the C library and `OSLink`.

Unicorn has no paired singles, and some of its results differ from the console's CPU. `gekko.c` carries out these instructions:

- Paired singles, and quantised loads and stores
- `frsqrte` and `fres`, which give rough estimates on the console and exact results in Unicorn
- Single-precision multiply-add, which the console rounds once and Unicorn twice
- `fctiwz` of a large number: the console gives 0x7FFFFFFF, Unicorn 0x80000000

## What it proves, and what it does not

If the dumps are equal, the C code computed the same values for these variables as the original program in every compared frame, on another compiler and a little-endian machine. That covers the match code that the demo uses, and the loading and conversion of the files it reads.

It does not show that:

- A console gives the same run. The emulator is not one. Loads take no time here, so the match starts at another moment, and the random numbers depend on that.
- Code that the demo match does not reach works: menus, minigames, Challenge Mode, players with controllers, the memory card and movies.
- Drawing is right. Nothing reads what the game sends to the graphics chip.
- Variables outside `state_fields.json` are equal. The list leaves out pointers, unused members and most of the long arrays.
- Very small floats are right. The console turns single-precision results below 1.2e-38 into zero. `gekko.c` does so for the instructions it carries out, but Unicorn and the C build do not.

Unicorn gives results of its own if it has a fault that nobody has found. An equal dump makes that unlikely, since the C build does not use it.

`g_Ball.physicsSubstruct.twoFrameLookback` is not in the list. The original copies a variable to it that it has not set, so it shows what was left on the stack.

## Results

On 23 December 2026 the dumps of three demo matches were equal: 16000 video frames, 15132 simulated frames, 1820 values in each.
