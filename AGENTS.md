# MSSB Decomp

Instructions for any AI agent (or person) working in this repo: a matching decompilation of Mario Superstar Baseball (GameCube), built with MWCC and decomp-toolkit. The goal is C that reads like what the developers wrote and compiles to the same bytes.

## Guides

| Task | Read first |
|---|---|
| Match a source file with functions below 100% | [docs/agents/match.md](docs/agents/match.md), in full |
| Give a symbol or source file a real name | [docs/agents/label-symbols.md](docs/agents/label-symbols.md), [docs/naming.md](docs/naming.md) |
| Look up a mismatch symptom | [docs/matching/README.md](docs/matching/README.md) |
| Find what a source file is for | [docs/file_map.md](docs/file_map.md) |
| See what is still unknown about a file | [docs/file_notes.md](docs/file_notes.md) |
| Change `splits.txt` or `symbols.txt` | [docs/splits.md](docs/splits.md), [docs/symbols.md](docs/symbols.md) |
| Pick what to work on next | [docs/roadmap.md](docs/roadmap.md) |
| Touch on-screen text, text IDs or the Challenge scripts | [docs/text.md](docs/text.md) |
| Port the game to another platform | [PORTING.md](PORTING.md) |

## Build and check

```
python configure.py
ninja all_source progress build/GYQE01/report.json && ninja
```

You need your own copy of the game in `orig/GYQE01` (see [docs/getting_started.md](docs/getting_started.md)). The build ends with a sha1 check, which must print `4 files OK`. Use `python3` where `python` isn't available.

## Rules for every change

- Never commit game assets, or anything from `orig/` or `build/`.
- A change must not lower any other function's score. A header edit can break a file that already matches, so rebuild everything after one.
- No new `#pragma`, `asm` or per-file compiler flag to force a match. A per-file flag that reproduces how the original file was built is allowed, with the evidence written down: for example `-common on` for a file whose globals sit in common `.bss` ([docs/common_bss.md](docs/common_bss.md)). `docs/agents/match.md` has the details and the modding-priority exception.
- Never undo work with git (checkout, restore, stash, reset, clean): the tree may hold someone's uncommitted work.
- Only one agent works on a source file at a time, and only one edits `splits.txt` and `symbols.txt` at a time.

## Checkpoints

A file with functions below 100% has a checkpoint, `docs/match_grind/<objdiff unit name with / as _>.md` (unit `game/game/batting/charge_effects` → `game_game_batting_charge_effects.md`). It lists only what is left: unmatched functions, their dead ends and the next lead. Commit it with the source changes it describes. When the file reaches 100%, delete the checkpoint: lessons that help other files move to `docs/matching/`, and open questions about the file move to `docs/file_notes.md`. Scratch files go in the gitignored `build/.match_grind/`.
