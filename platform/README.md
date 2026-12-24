# Platform layer

What the game's C code needs from outside, for a run without a console: no picture, no sound, and controllers and memory cards only from a script. It is the first of the steps in [PORTING.md](../PORTING.md) and a place to start a real port from.

```sh
ninja                                   # once: extracts headers from your copy of the game
python3 tools/build_headless.py         # writes build/headless/game.wasm
node tests/headless/run.mjs             # boots to the title and plays the demo match
```

[tests/headless/README.md](../tests/headless/README.md) says how to compare a run with the original program.

## Files

| File | Holds | In a real port |
|---|---|---|
| `include/platform.h` | The functions the host must provide, and what the files here share | Replace the host functions |
| `common/asset_swap.c`, `.h`, `asset_types.inc` | Converts each loaded file to little-endian | Keep |
| `common/save_swap.c` | Converts the save between the card's byte order and the computer's | Keep on a little-endian machine. Its console address is for GYQE01 |
| `headless/dvd.c` | `ARAMTransfer` and the rest of the game's loader, finished at once, and the `DVD` functions. Replaces `src/main/file/dvdsys.c` and `disk_read.c` | Keep, or load in the background. Movies and songs need real streams |
| `headless/ar.c` | ARAM as an array | Keep |
| `headless/modules.c`, `module_edge.c` | Puts the variables of `menus.rel` or `game.rel` back to their first values when the game links that module | Keep. The linker must place each module's variables between its two edges |
| `headless/mtx.c`, `estimate.c` | The matrix library, `frsqrte`, `fres` and a fused multiply-add, with the console's rounding | Keep. Use the processor's own fused multiply-add if it has one |
| `headless/clib.c`, `calendar.c` | C library functions that the repository has only as assembly, and calendar time | Use your platform's `memcpy` and `memset`. Keep the maths |
| `headless/os.c` | Text output, the 24 MB arena, one thread, interrupts that do nothing. A movie ends as soon as it starts | Threads or fibers for the draw and movie threads |
| `headless/vi.c` | The clock and the retrace. Each wait for a retrace returns at once and adds one frame to the clock | Wait for the display, 60 times a second |
| `headless/pad.c` | Asks the program around it for the four controllers. `run.mjs` answers from a script, or that there are none | Read real ones |
| `headless/gx.c` | Remembers what the game reads back (projection, viewport, texture sizes). Drawing does nothing | The renderer. This is most of the work |
| `headless/snd.c` | No sound starts | A sound driver |
| `headless/card.c` | The CARD functions, on a card image that the host keeps. They follow the SDK's rules, and `run.mjs` says what is in the slot | Keep, with a file of 0x80000 bytes behind the three host functions. Or store only `g_SaveImage` |
| `headless/frame.c` | Skips the opening, always starts a demo match after the title, reports progress | Leave out |
| `headless/sanitizer.c` | Prints what the sanitizer finds in a `--debug` build | Leave out |

## Rounding

`tools/multiply_add.py` changes the code between Clang's front end and its back end. The original compiler joined many `a * b + c` into one instruction that rounds once. The script finds the same ones and calls `platformMultiplyAdd` for them. Without it, a match drifts away from the console's. A port that does not need equal results can leave the script and `estimate.c` out.

## Limits

- Only wasm32 has been built. The host functions use WebAssembly's import attributes, and `clib.c` its memory instructions.
- Movies have not run. [tests/headless/README.md](../tests/headless/README.md) says which other parts have been compared with the original.
