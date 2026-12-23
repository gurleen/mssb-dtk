# Roadmap

The USA release (`GYQE01`) is fully matched: all 6,472 functions match. The Japanese and European releases and both demos are matched too, and every file of every version is linked from source. This page says what comes next and in what order. It is a draft plan: change it by pull request.

Counts are from 2026-12-22.

## Goals

- Build every version of the game we can check: the USA, Japanese and European releases and the two demos.
- Make the source read like the code the developers would have written, so people can understand it and mod it.

These hold throughout:

- `GYQE01` stays at 100%. Every change keeps the sha1 check at `4 files OK` and lowers no score.
- A name, a file boundary or a cleaner form needs evidence. A placeholder is better than a wrong guess.
- Game files never go in this repository.

## Order

| Phase | Work | Done when |
|---|---|---|
| 1 | [Version support](#1-version-support) | our source compiles for `GYQJ01`, and CI checks every version |
| 2 | [Organization, round 1](#2-organization) | done: every file in `src/menus` is in a folder named for what it does |
| 3 | A trial of [naming](#4-naming) and [cleanup](#5-cleanup) on `src/game/batting` | done |
| 4 | [The other versions](#3-the-other-versions) | done: all five versions pass their sha1 checks with our source linked |
| 4 | Naming and cleanup for the rest | first pass done for every folder. What is left is in each section |
| 5 | Organization, round 2 | file names, merges and headers use what naming found |

Round 1 of the organization comes early and stays short, because moving files disturbs every other branch, and the layout files of each new version list the source files by name. The two parts of phase 4 can run at the same time.

## 1. Version support

One repository and one source tree build every version, as in the Wind Waker and Twilight Princess decomps. `configure.py --version <VERSION>` picks the version, and each has its own folder in `config/`. Where the code differs, the source uses `#if` on `VERSION`, with the names in `include/BuildSettings.h`. The versions are numbered in build date order, so `#if VERSION >= VERSION_US` works.

| Version | Build date | Functions with the same code as `GYQE01` |
|---|---|---|
| `GYQJ01`, Japanese release | 2005-06-22 | 97.6% |
| `GYQP01`, European release | 2005-09-23 | 92.1% |
| `US_DEMO`, USA and Europe demo | 2005-06-07 | 87.9% |
| `JP_DEMO`, Japanese demo | 2005-06-07 | 87.9% |

The last column counts functions of `GYQE01` that appear in the same order with the same instructions, ignoring addresses, load and store offsets and other values that move when data does. It is an estimate.

What exists:

- All five versions split and rebuild, and pass their sha1 checks.
- All five versions are linked from our source. [versions.md](versions.md) lists the differences and what is left.
- `tools/carry_symbols.py` carries the splits, symbol names and asset records from `GYQE01` to another version. It pairs functions by order and code.
- `MatchingFor(...)` in `objects.py` lists the versions a file matches in.
- `decompress.py` finds the RELs of any version from the table in its DOL.
- CI has a job for the other versions. It skips each one until its files are in the private build container ([github_actions.md](github_actions.md)).

## 2. Organization

**Round 1, done for menus (2026-12-21).** Every file in `src/menus` has a folder, and the files whose purpose was clear have real names. [file_map.md](file_map.md) lists the folders and the old names. Files with weak evidence kept their placeholder names.

**Round 2, after naming.** Names for the functions and data show what is left.

- **File names:** correct names that turned out wrong ([naming.md](naming.md)).
- **File boundaries:** [splits.md](splits.md) lists more merges that the data layout suggests, such as `mcard_scene.c` with `save_data.c`. Merge only where there is evidence.

Move files in their own pull request, with one commit per folder and no other changes in it, and update [file_map.md](file_map.md) in the same one.

## 3. The other versions

Done. The Japanese and European releases and both demos are linked from source ([versions.md](versions.md)).

The other versions also test the USA source. A form that matches one version by luck often fails on another.

Version differences go behind `#if` in the shared file. `src/main/system/build_date.c` is one example: every version has its own date stamp.

## 4. Naming

- Every folder has had a pass. 120 of the 6,472 functions defined in `src` still have placeholder names, down from 1,989, and so do 216 global variables, down from about 2,200. Nothing in the code says what these do.
- Most names come from reading the code. Three reviewers who had not chosen the names checked 370 at random: 333 held, 22 were vague or claimed too much, 7 were wrong and 8 could not be judged from code. The wrong ones were fixed and the other names searched for the same mistakes, but expect about one name in fifty to be wrong. If a name disagrees with what you see, trust the code and change the name.
- `config/GYQE01` also lists constants, strings and jump tables with placeholder names. Most need none.
- Names live in the shared source, so one good name serves every version.

To name what is left, or to check a name, follow [agents/label-symbols.md](agents/label-symbols.md). Unnamed struct fields (`_1C`) are the largest group left.

Playing the game gives evidence that reading can't. If a tool can show which functions run, or which variables change, during a known event such as a bunt or a star hit, that is strong support for a name. Record what was done in the game along with the name, so that others can repeat it.

A folder is done when each symbol in it has a name with evidence, or a note of what is missing.

## 5. Cleanup

Code that matches but that a person is unlikely to have written:

| What | How much | Before the first pass | Where to start |
|---|---|---|---|
| Raw offsets into memory (`((u8*)obj + 0x2F)`) in place of struct fields | 84 lines | 1,290 | read the comment beside it first: some were tried and are needed to match |
| Plain numbers for states, kinds and counts | about 440 numbered `case` labels | about 1,450 | see the Numbers section of [naming.md](naming.md). Most of what is left has no clear meaning in the code |
| `goto` | 300 lines in 35 files | 447 in 40 | `fielder.c` has 62. Many were tried and are needed to match |
| `#pragma dont_inline` | 10 uses in 10 files | 40 in 23 | [inlining.md](matching/inlining.md), "How MWCC decides", and `tools/match_inline.py`. [file_notes.md](file_notes.md) says what is short for each |
| Several views of one global through macros and casts | not counted | | `#define` lines that cast a global another file owns. A `.c` file declares something another file defines only when it has to, with a comment saying why |
| Unused functions that only set the order of variables | not counted | | `-inline deferred` may remove the need (see [splits.md](splits.md)) |
| Inline `asm` | `movie.c` and `disk_read.c` | | approved, with the evidence in [file_notes.md](file_notes.md) |

`// BUG:` comments (110) mark what look like mistakes in the original game. They come from reading the code, and the code has to keep them to match.

Fix the types first. A correct struct in a shared header usually removes the casts, offsets and repeated views together.

A folder is done when it has no raw offsets where a struct is known, and each remaining pragma, `goto` or odd form has a note on why it stays.

Naming and cleanup need the same reading of the code, so do both for a folder at once. Keep them in separate commits.

## Open questions

- How much `#if` is acceptable in one file before the versions should have separate files?
- How far should cleanup go when the only form that matches is an odd one?
