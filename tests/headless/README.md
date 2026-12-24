# Headless runs

These programs run the whole game without a console, graphics or sound: once from the C code, built with Clang for WebAssembly, and once from the original files in a PowerPC emulator. Both boot to the title and play the demo match, or follow a script of controller input through the menus into any mode. They write down the same variables, so the first difference shows where the C code (or a layer below it) goes wrong.

| File | Purpose |
| --- | --- |
| `reference.py`, `gekko.c` | Run the original `main.dol`, `menus.rel` and `game.rel` |
| `run.mjs` | Run `build/headless/game.wasm`, made by `tools/build_headless.py` |
| `scenarios.py`, `scenarios/` | Play scripts of controller input in both and compare every variable of the game's code |
| `game.mjs` | Lets a driver read the game's variables and press buttons, to make such a script |
| `pads.py`, `pads.mjs` | Read the scripts |
| `cards.py`, `cards.mjs` | Make the memory cards. `cards.py` also has the CARD functions for `reference.py` |
| `coverage.py` | Reports which functions of the game the scenarios enter |
| `state.py`, `state.mjs` | Hash and compare all variables, which `tools/gen_state_layout.py` describes |
| `state_ignore.json` | Variables that cannot be compared or have another type than the C code says, with reasons |
| `state_fields.json` | The variables that `--dump` writes down |
| `compare.py` | Find the first difference between two files of either kind |
| `test_maths.py`, `paired_singles.py` | Compare the matrix library and the C library's maths with the original, function by function |
| `test_asset_swap.py`, `asset_view.py`, `asset_swap.mjs` | Check the byte swapping of the asset files |

## Requirements

- The original GYQE01 files in `orig/GYQE01`: `sys/main.dol`, and `aaaa.dat` and `ZZZZ.dat` in `files`
- Python 3 with the `unicorn` package (tested with 2.1.4)
- For `reference.py`: a C compiler for this machine (`cc`). It builds `gekko.c` the first time.
- For the C build: Node, Clang with wasm32 support and `wasm-ld` (`CLANG` and `WASM_LD` choose others), and the headers in `build/GYQE01/include` from a normal build

## Scenarios

```sh
python3 tools/build_headless.py
python3 tests/headless/scenarios.py                      # all of them
python3 tests/headless/scenarios.py title_to_menu        # or some, or the path of a .pad file
```

A scenario passes if all variables are equal at the end of every video frame. If not, the output names the variables that differ, the retrace where each one starts to, and the members with both values in the first such retrace. The original's result is kept in `build/reference/scenarios` until the script, the variables or `reference.py` change. The original runs at about 40 video frames a second in a match and at several hundred in the menus, the C build at more than 1000.

Several people or agents can work at the same time, each with a build of their own: `tools/build_headless.py --build DIR` and `--build DIR` for `run.mjs` and `scenarios.py`.

### The script

```
port 0 connected
stop 575
allow 1126 main:hugeAnimStruct+0xC6C reads an animation that has been freed
135 0 START
137 0 -
443 0 A+UP stick 0,-80 c 10,0 l 200 r 0
```

- `port N connected`: a controller in port N, 0 to 3.
- `stop N`: the last retrace.
- `allow FIRST[-LAST] VARIABLE REASON`: a difference in these retraces that does not count. The variable is written as in the output of `scenarios.py`.
- `POLL PORT BUTTONS ...`: what the port holds from this call of `PADRead` on, counted from 1. Each port keeps its state until its next line. Sticks are -128 to 127 and triggers 0 to 255, as the controller sends them, before `PADClamp`.
- `card 0 ...`: see [Memory cards](#memory-cards). Without such a line both slots are empty.
- `#` starts a comment.

### Writing one

Write a driver, `scenarios/NAME.mjs`, and record the script from it. The driver looks at the C build's variables to decide what to press. The script has only the presses, so the original gets the same input even if it goes another way.

```js
export const ports = [0];                       // the ports with a controller
export const extra = 60;                        // how many retraces to go on after the driver ends
export const allow = ["1126 main:x reason"];    // lines for "allow", if any

export default function* (pad) {
  const { game } = pad;
  yield* pad.passTitle();                       // Start, on without a memory card, to the main menu
  yield* pad.mainMenu("MINIGAMES");             // to this row, and A
  yield* pad.until(() => game.loaded("game") && game.gameStatus === "MINIGAME_SELECT", "the list of minigames");
  yield* pad.tap("A A DOWN", { on: 2, off: 10 });
}
```

```sh
cd tests/headless
node run.mjs --quiet --status --driver scenarios/NAME.mjs --record scenarios/NAME.pad --print main.g_MenuControl
```

Each `yield` ends one poll. `game.mjs` has all helpers:

| Helper | What it does |
| --- | --- |
| `hold("A+UP", {port, stick, c, l, r})` | Holds this from now on |
| `wait(n)`, `press(buttons, n, {...})`, `tap("DOWN DOWN A", {on, off})` | Waits, or holds for n polls, or presses one after the other |
| `menu("DOWN A")` | The same as `tap`, but waits before each press until the menu takes one |
| `until(test, what, limit)`, `tapUntil(buttons, test)` | Waits, or presses, until a test is true. Stops with an error after the limit |
| `screen("CAPTAIN_SELECT", state)`, `answer(yes)`, `passTitle({answers})`, `mainMenu(row)` | Menus and message boxes |
| `cardMessages(test, {ASK_CREATE_FILE: false})`, `withoutCard(test)` | Answers the messages about the memory card until the test is true. The names are those of `MCARD_MESSAGE`. The answer to all others is yes |
| `removeCard()`, `insertCard()`, `insertCard("full")` | Takes the memory card out, or puts it or another one in |
| `together(a, b)` | Runs generators side by side, such as one for each player |
| `note(text)` | Prints a line and puts it in the script as a comment |
| `game.read("game.g_Ball+0x10:f32")`, `game.read("main.g_d_GameSettings.StadiumID")` | A number, or an array of all numbers in a structure |
| `game.member(address, "BootScene.step")`, `game.peek(address, "u16")` | Data in the heap |
| `game.screen`, `game.screenState`, `game.mode`, `game.gameStatus`, `game.minigame`, `game.loader`, `game.menuReady`, `game.status()` | What the game is doing |

`--status` prints a line each time the screen, the mode or the state of the match changes. `--print PATH` prints a variable each time it changes, and may be repeated. A structure prints the members that changed. Both also work with `--input`. If the driver stops with an error, `--record` still writes how far it came.

### Memory cards

A card is the raw image of a GameCube memory card, as Dolphin keeps it in a `.raw` file. Only slot A can have one.

```
card 0 empty
card 0 damage 0xD700
card 0 out 798-903
card 0 swap 2035 full
```

- `card 0 SOURCE`: the card in the slot from the start. `empty` is formatted and has 59 free blocks. `other` is the same with another serial number. `unformatted`, `full` (no free block) and `crowded` (127 files, the most there can be) are what they say. Anything else is a file, from the root of the repository. The program works on a copy.
- `card 0 damage OFFSET [BITS]`: inverts bits of a byte of that card (default 0xFF).
- `card 0 out FIRST-LAST`: the slot is empty in these retraces.
- `card 0 swap RETRACE SOURCE`: from this retrace on it is another card.

In a driver, write `export const card = "empty"` and `export const damage = [0xD700]`. Use `removeCard()` and `insertCard()` for the rest. `run.mjs` and `reference.py` take `--card SOURCE` in place of the script's card, and `--card-out FILE` writes the card at the end.

`build/reference/cards/NAME.raw` is the card that scenario NAME leaves in the original. `scenarios.py` makes it when a script asks for it. Do not track such a file: it has the game's icon in it.

`scenarios.py` compares the bytes of both cards after a run. They must be equal, except for the addresses of functions in a saved Challenge game, where both must be addresses, and the checksums over them, which must be right on both cards.

Both sides follow the SDK's rules (`libs/Dolphin/src/card`) but have their own timing: to mount takes 5 retraces, to read one for each 0x2000 bytes, to write one more than that. An operation ends at the start of a retrace, before the game's callbacks.

`run.mjs --record` adds an `allow` line for each time the save is read: the C build has it big-endian for two retraces, until the game has tested it.

### Coverage

```sh
python3 tools/build_headless.py --coverage               # writes build/headless-coverage
python3 tests/headless/scenarios.py --coverage [NAME ...]
```

This plays the scripts in a C build that marks each function it enters. It prints a table by source folder. `build/coverage/coverage.txt` has the table by file and lists every function that no script enters, the largest first. `coverage.json` says which scripts enter each function. `--report DIR` writes to another folder. The percentages count functions, and bytes of the original code.

A function counts once it is entered, however little of it ran. The original does not take part, and the marks can change what the compiler joins, so do not compare this build with it.

### When it fails

A variable that is first in the list is nearest to the cause. For later retraces:

```sh
node tests/headless/run.mjs --quiet --input X.pad --retraces 1200 --state-dump 1200:port.state
python3 tests/headless/reference.py --quiet --input X.pad --retraces 1200 --state-dump 1200:original.state
python3 tests/headless/compare.py original.state port.state [--symbol main:g_System]
```

`reference.py --watch` and `--trace` (see "Finding a cause") take `--input` too.

A difference is one of these:

- **An address in a number.** The C code keeps an address in an `s32` or `u32`. `scenarios.py` prints an entry for `state_ignore.json`. Look at the code before you add it, and give a reason.
- **Another type than the C code says**, such as shorts in an array of `u8`. The same applies, but look for code that reads the bytes with the wrong size: that is a bug in the port.
- **Something the original never set**: garbage from the stack, freed memory, or bytes after the end of a table. Use an entry without `as`, or an `allow` line if it is only for a few frames.
- **A bug** in the C code or in `platform/headless`. Leave the scenario failing.

`state_ignore.json` is described at the top of `tools/gen_state_layout.py`. `scenarios.py` brings the list of variables up to date after a change to it, and then plays the original again.

### What is compared

Every variable in `main`, `menus` and `game` that the C code defines and `config/GYQE01` names: about 3100 variables, 4.8 MB. Clang's debug information says what each byte is. A pointer only counts as NULL or not, bit-fields are compared by value, and padding is left out. Where the members of a union disagree about a word, its value counts but the order of its bytes does not.

Not compared: data in the heap, such as models, their animation state and the interface's records, the variables of the libraries (SDK, C3, MusyX), and what goes to the graphics chip.

## Comparing the fields of a match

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

- No memory card and no controllers without a script.
- A sound or a song ends as soon as it starts, and so does a movie. Nothing waits for the length of one.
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
- Code that neither the demo match nor a scenario reaches works. No run reaches the movies.
- The memory card library works. Both sides replace it, by code that was written together. No console and no Dolphin has read a card made here.
- Drawing is right. Nothing reads what the game sends to the graphics chip.
- Data in the heap is equal, or variables outside `state_fields.json` if you use `--dump`.
- Very small floats are right. The console turns single-precision results below 1.2e-38 into zero. `gekko.c` does so for the instructions it carries out and `platform/headless/mtx.c` in the matrix library, but Unicorn and the rest of the C build do not.

Unicorn gives results of its own if it has a fault that nobody has found. An equal dump makes that unlikely, since the C build does not use it.

`g_Ball.physicsSubstruct.twoFrameLookback` is not in the list. The original copies a variable to it that it has not set, so it shows what was left on the stack.

## Results

On 23 December 2026 the dumps of three demo matches were equal: 16000 video frames, 15132 simulated frames, 1820 values in each.

On the same day the hashes of every compared variable were equal in the demo from the title screen to video frame 9000, and in `title_to_menu`.

All 53 scenarios pass: every variable is equal in every frame, except where the script has an `allow` line, which gives the reason. Together they play 302472 video frames and enter 3323 of the game's 4490 functions, which hold 83% of its code. Most of the code that they leave out is in the menus, above all in Challenge mode and the dictionary. Each `.mjs` file in `scenarios/` says what it plays:

| Scenarios | What they play |
| --- | --- |
| `match_*` | Whole matches or parts of them with one or two players and with the CPU, in Mario Stadium, Peach Garden, Wario Palace, Yoshi Park and DK Jungle. Pause menu, extra innings, results and stat book |
| `menus_*` | The options, the records, the way to an exhibition match with one to four controllers, and demo matches |
| `challenge_*` | Challenge mode with Mario, Donkey Kong, Peach, Wario and Yoshi: the map, the shop, a minigame and matches against captains |
| `minigame_*` | All six minigames, Mario Grand Prix and the pause menu |
| `toy_field_*` | Toy Field with one and four players, and its pause menu |
| `practice_*` | A lesson of each kind, free play and the pause menu |

No scenario plays in Bowser's Castle: a save has to unlock it first.

The `card_*` scenarios are equal too, and so are their cards (15541 video frames in all):

| Scenario | What happens |
| --- | --- |
| `card_options` | Creates the save at boot, changes the options and saves them, twice |
| `card_challenge` | Creates the save, starts a Challenge game, saves it, leaves with another save and goes on with it |
| `card_files` | Loads the save of `card_challenge` at boot, then copies, overwrites and deletes Challenge files |
| `card_damaged` | A save with a wrong byte: keeps it at first, then deletes it and makes a new one |
| `card_format`, `card_encoding` | A card that was never formatted, or was for Japanese names: refuses to format it at first, then does |
| `card_full`, `card_crowded` | No free block, or no room for another file: goes on without saving |
| `card_swap` | Takes the card out while the game checks it or saves, and puts in a card without a save, with another serial number, without free blocks and with too many files |

The original also loaded the card that the C build leaves in `card_challenge`. It then played `card_files` with no difference from the C build.
