# Tests

`tests/wasm` checks the C code against the original game. Each test

1. compiles some of the C code to WebAssembly and runs it in Node,
2. runs the same functions from the original `main.dol` or REL in a PowerPC emulator, and
3. compares the results for many inputs.

A pass means that the C code gives the same results when built with another compiler, for a little-endian machine. The matching build does not show that.

## Requirements

- The original GYQE01 files in `orig/GYQE01`: `sys/main.dol`, and `aaaa.dat`, `game.rel`, `menus.rel` and `debug.rel` in `files`. See [Getting started](../docs/getting_started.md).
- Python 3 with the `unicorn` package (tested with 2.1.4)
- Node
- Clang with wasm32 support. Set `CLANG` to use a certain one.
- `wasm-ld`. Set `WASM_LD` to use a certain one. A path to `zig` also works.

If something is missing, the tests stop with a message that starts with `SKIPPED:` and exit code 77.

## Running

```sh
python3 tests/wasm/run.py                   # everything, three at a time
python3 tests/wasm/run.py pitch_replay      # only some tests
python3 tests/wasm/pitch_replay.py          # one test, directly
```

`run.py` prints the output of each test and a summary. It exits with 1 if a test failed.

All 17 pass. [Controller input and replay](../docs/input_and_replay.md#comparing-webassembly-with-the-original) says what each test covers.

## Adding a test

A test is a `.py` file and a `.mjs` file with the same name. `run.py` finds it by itself. `runner_distances` is the smallest example.

In the Python file:

- Import `harness` first, before `unicorn`. It checks the requirements.
- Create a `GameCube()`. It loads the DOL. Call `load_game()` for `game.rel`, or `load_rel(name, base, bss)` for another REL.
- Write the inputs with `game.cpu.mem_write` and run a function with `game.call(name, ...)`. `game.address` has the address of each symbol.
- Build the C code with `compile_wasm(folder, sources, exports)`. With `imports=True`, functions that none of the sources define are left for the JavaScript file to supply.
- Pass the inputs and the original results to Node as JSON.

The JavaScript file runs the module on the same inputs and compares with `assert`.

If a test needs a static function or has to define variables, add a `.c` file that includes the source file, as `roster_cancel.c` does.

Do not add game files or data copied from them. Read them from `orig` when the test runs.
