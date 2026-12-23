# Matching a file

The guide for anyone, AI or person, bringing a source file to a full match. It assumes you can read and edit files and run shell commands; nothing in it depends on a particular AI. The build commands and the rules for every change are in [AGENTS.md](../../AGENTS.md).

## Job

One run = one source file (`src/**/*.c`), all of its functions below 100%. Fixes in one function can move others that share a code path or literal pool, so judge every change against the whole unit. Never have two agents on the same file. A run may end before the file is done; the checkpoint is how the next run picks up.

## Start of a run

1. Read the unit's checkpoint, `docs/match_grind/<unit name with / as _>.md`. Don't repeat a listed dead end as it was; combine it with another change or retry it after the code around it has changed. If there is no checkpoint, check whether the `.c` is still stubs or already a draft, draft any stubs from the target asm, and create the checkpoint in the format below.
2. For a symptom you don't recognise, grep `docs/matching/` (index: `docs/matching/README.md`) before inventing a fix.
3. Rebuild and record the baseline for every function and section.
4. Run `tools/match_types.py UNIT` and fix what the evidence supports before any register work (see "Types first").
5. Look for a matched twin of each unmatched function: similar code often already matches in a sibling file, and its source shows the types, helpers and statement shapes to use. `docs/matching/diagnostics.md` ("Stuck function may have a twin") says how to find one.
6. Look for outside reference source. Library code often has a public decomp or source release built with a nearby compiler: MusyX (doldecomp/ttyd, the Star Fox Adventures and Pokémon Colosseum decomps), the Dolphin SDK (`os/`, `gx/`, `dvd/` and the rest in the SDK decomps), and HVQM4 (public decoders of the same format). Port the reference function, adapt it to this game's version, then match the differences. A full port is fine when it scores higher than the current draft: measure it, and keep the old text in `build/.match_grind/` until it does. Record the reference (repo and path) in the checkpoint's Open questions or worked lines. Porting MusyX's `salBuildCommandList` from TTYD took it from 30% to 82% in one step.

## Building and measuring

- Build with `ninja`, filtered to errors. The sha1 check at the end must keep printing `4 files OK`; a header edit can break a unit that is already Matching.
- Rebuild before every diff: `objdiff-cli` reads the existing `.o` and silently shows a stale result otherwise.
- Function scores: `python tools/match_progress.py FUNCTION --unit UNIT` (`--save-baseline` at the start of a run). It runs `ninja all_source` first, so its numbers are never stale.
- Instruction and section detail: `build/tools/objdiff-cli diff -p . -u UNIT -o - --format json` (`objdiff-cli.exe` on Windows). Section % is at `left.sections[i].match_percent` (skip null entries); don't average function scores instead.
- Keep context small: extract the numbers you need with a script, look at one function's diff at a time, and never read a whole unit's diff JSON.
- `report generate` (used by `match_progress.py`) can fail project-wide while the per-unit diff still works; check each on its own.
- Regression check for the whole project: save `build/GYQE01/report.json` (from `ninja all_source progress build/GYQE01/report.json`) before your first edit, then after your changes run `python tools/report_compare.py BEFORE.json build/GYQE01/report.json`. It must print `OK` with 0 regressed. It keys functions by address, so renames don't confuse it; `--same` expects zero change.

## Tools

Pick what fits the problem. Run each with `--help` for usage.


- `tools/match_survey.py scan` / `show FUNCTION [--unit UNIT]`: why each function differs (size, order, relocation, register swap), with TARGET | OURS rows. `show` re-diffs the function's unit before printing; `scan` reads the cache, so run `dump` after a rebuild.
- `tools/match_divisors.py UNIT`: decodes the integer divisions on both sides (MWCC turns `x / 7` into a multiply by a magic number). A different divisor, or a missing or extra division, means the draft's logic is wrong, so fix that before any register work.
- `tools/match_types.py UNIT`: variables and functions declared with different types in different files, and reads through casts and literal offsets. Without a unit it ranks every unfinished file.
- `tools/match_pool.py UNIT`: relocation-only failures are a file-level literal-pool problem; fix them first.
- `tools/match_families.py --no-pool`: functions failing in the same window share one cause; solve the smallest.
- `tools/match_sweep.py SRC FUNCTION`: automatic respellings, most useful once types and structure are settled (`--perm` adds permutations). It logs to `build/.match_grind/sweep/<unit>.md` and skips what it already tried, so a rerun only helps after the code has changed.
- `tools/match_variants.py`: measure your own candidate rewrites in one run; it reports regressions and restores the file.
- `tools/match_inline.py SRC [CALLER]`: why a call is inlined or kept, with the cost and limit of each callee, or a function's statement count. The rule is in docs/matching/inlining.md, "How MWCC decides".
- `tools/match_classify.py`, `tools/match_progress.py`: category and score summaries.

## Register-only differences

When a function's instructions, order, stack slots and constants already match and only register numbers differ, statement and declaration orders are usually spent. Do structural work first: a function at 95% with the wrong loop or block shape is a better use of time than a 99.9% register tie. These are the levers that have worked; log each attempt in the checkpoint:

1. **Inline helpers.** The original often called a small `static inline` accessor or vector helper whose inlined temporaries change the register numbering. Look for matched code that reads the same data and copy its helpers. The parameter type matters: `runner.c`'s `running_triggerSlideOrBodyCheck` matched only once its fielder getter took an `s32` index (`int` left one register pair swapped). Try the helper for one use as well as for all of them.
2. **decomp-permuter.** For a function whose structure already matches, at about 98% or more with only register or ordering differences left. Set it up with `tools/permuter/README.md` and start with a 5-minute test (`-j 4`). **Permuter time is capped at 30 minutes per function**, restarts included, in every file: no overnight runs. Stop your own runs by their process ids. Before trusting a run, check that its base score agrees with the real build (0 for a matched function, the same marked instructions as objdiff otherwise); `setup.py` keeps the bodies of the callees MWCC inlined, so `base.c` needs no hand edits. If a run finds a better candidate, copy it into the source by hand and confirm it in the real build: a lower permuter score doesn't always mean a higher objdiff %, because the permuter ignores literal-pool label names. Re-run `tools/permuter/setup.py` after any edit to the source or its headers.
   - **Read the best result even when it can't be used.** A candidate that changes what the code does (stadium_select's best stopped the cursor wrapping) still shows the register pattern the original has. Diff it against the source, work out which value it moves into which register, and write correct code that does the same. stadiumSelectControls went from 98.48% to 99.39% this way.
   - **Restart from the best, and stop stalled runs.** A run rarely builds on its own best candidate, so when a run stops improving, start a new one with that candidate (confirmed in the real build first) as the base, inside the same 30 minutes.
3. **Combine near misses.** Before starting on a function, merge `main`: someone else may have improved it. When two changes each fix different registers, measure them together. pitchSetPhysicsConstants first matched the USA release when a helper found by the permuter (99.84%) met a separate change from another branch (99.85%).
4. **Compiler version: skip it.** In 2026-12, building three register-swap functions with every GC/2.x and 3.x compiler changed none of them: 2.5 and 2.7 give the same code as 2.6, 2.0p1 breaks matched functions, and 3.0 breaks almost everything.

A pragma probe (try one, learn from it, remove it) still helps to locate the cause: `opt_propagation off` fixing a swap means the original kept a value in its own variable.

## Hard rules

- **Never revert with git** (checkout, restore, stash, reset, clean). The tree holds uncommitted work; a `git checkout` once destroyed a finished function. Undo your own edits by restoring the exact prior text. When a function reaches 100%, copy the `.c` to `build/.match_grind/` so a cut-off run can't lose it.
- **No regressions.** Re-diff the whole unit after every change, and drop any change that lowers another function. If you edit a header, re-diff every unit that includes it.
- **No compiler tricks in committed code.** No `#pragma`, `asm`, or per-file compiler flag (`extra_cflags`, `mw_version`, `-inline`, `-O`) to force a match. You may try one to learn what the original source looked like ("with dont_inline it matches → the original didn't inline this helper"), then remove it and find the source that matches. Exception: settings the original build provably used, such as `-cpp_exceptions on` for DOL units with extab, `-common on` for a unit whose globals the linker put in common `.bss` (docs/common_bss.md), or `mw_version="GC/1.2.5n"` for Dolphin SDK code; state the evidence in the checkpoint or the commit. Two `asm` exceptions are approved (2026-12-21). The first is the `asm { dcbf }` cache flushes in main/movie/movie.c's YUV2RGB and YUV2RGB_. The evidence that the original had them is in that file's checkpoint. The second is DecompressDiskData in main/file/disk_read.c, which has 7 inline `asm` instructions; its checkpoint has the evidence. Any other `asm` statement needs the same kind of evidence and the user's approval. Existing pragmas in `src/` are known debt (listed in `docs/matching/README.md`); don't add new ones.
- **Modding-priority exception** (decided 2026-12-18): these files block Gecko codes and need to reach Matching soon: game/pitching/pitcher.c, game/baserunning/runner.c, game/fielding/fielder.c, menus/stadium_select/stadium_select.c, menus/character_select/character_select.c, main/team_management/team_management_screens.c. In them, once a function's source-shape leads, inline helpers and the permuter have been tried and logged (see "Register-only differences"), a `#pragma` may be committed to finish it. Scope it to that one function with `#pragma push` / `#pragma pop`, prefer the narrowest optimization switch that works, and add it to the known-debt list in `docs/matching/README.md` with the function name. No `asm` and no per-file flags. The pragma is debt to remove later.
- **No match narrative in source comments** (percentages, registers, "to match the target"). A comment explains the code to a reader, like the `SQRT2_LINKAGE` note in `z_menu.c`.
- **Never invent a struct or array shape to make a byte count fit.** A documented gap beats a guess.
- In objdiff JSON, `left` = target and `right` = ours. Say which side you mean whenever you compare.

## Writing the C

- **Enums and names over literals.** Check every literal and mask against the headers: `CHAR_ID` / `CHAR_ID_NONE`, `INPUT_BUTTON`, the `E(storage, ENUM)` fields in the `*_types.h` headers under `include/game/`, stadium/mini-game/ball/runner states. `E()` expands to the storage type, so retyping a field with it is free. Use a name only when the value plainly belongs to that enum; if a value looks enum-shaped and no enum exists, note it in the checkpoint. Official game names beat repo-invented ones.
- **Write what the developer wrote, not what the compiler made of it.** Magic-number multiplies are `/` and `%`. Arithmetic on a clock, bit field or fixed-point value is often an expanded SDK macro (`OSTicksToMicroseconds(OSGetTime() - start)`), so grep `libs/Dolphin/include/Dolphin` for its constants. A local that only caches a global, a value stored back unchanged, a walking pointer or a hand-unrolled loop is usually the compiler's own work: try the plain form first.
- **Booleans.** `BOOL` (int) for locals, parameters and returns; never bare `bool` (u8) in game code. A struct field's width comes from its access opcode (`lbz`/`stb` 1, `lhz`/`sth`/`lha` 2, `lwz`/`stw` 4); write a 1-byte flag as `E(u8, BOOL)`. Call something a boolean only if it demonstrably holds 0/1.
- **goto** where the target has one block reached from several places and every structured form duplicates or reorders it: a shared exit, jumps between the arms of an if/else, a retry loop, continuing an outer loop from an inner one, and the like. Measure the structured forms first and log their scores in the checkpoint; commit the goto in its own commit. `docs/matching/control-flow.md` has worked examples.

## Types first

A wrong type looks like a register or scheduling problem, and no respelling fixes it. Check these before any register work, and again when a function is stuck:

- **Raw offsets.** Replace `*(s16*)(p + 0x162)` and `obj[0x252]` with a struct that has named fields. MWCC can schedule a member read differently from the same read through a cast pointer. Reuse the struct another file already has for that object.
- **Signedness and width.** The target's load shows the width, and an `extsb`/`extsh` after it shows a signed value. `(s8)p[off]` on a `u8*` usually means the member is an `s8`.
- **Declarations in other files.** When two files disagree, the defining file and finished files are the best evidence, but check the target's instructions: a finished file that never reads a value can declare it wrongly.
- **Prototypes.** A wrong argument or return type changes the code at every call.
- **Object boundaries.** Several matrices or tables declared as one array, or one object declared as several, changes how addresses are formed.

Prefer fixing a shared header over adding another local `extern`, and re-diff every unit that includes it.

## Check behaviour against the binary

Before register work, check that the C does what the target does: the direction of every comparison, the number and order of arguments at each call, and which field each load and store uses. A near-match can hide a real bug: an inverted `<` and a call missing its second argument have both turned up in functions at 98% and above. Mods build on this C, so a behaviour fix matters even when it doesn't change the score. Fix it, and list it under **Behaviour fixes** in your report.

## When logic matches but registers don't

Once the types are settled, these are the usual causes:
1. A temporary used once (remove it, or add one).
2. A missed inline in either direction (wrap a repeated chain in `static inline`, or expand a helper by hand). This is the most common cause; compare the caller's size with the target's.
3. An implicit cast or width change in an operand.
4. A local reused for several values, or several locals where the original reused one.

5. Statement order and declaration order.

**Try changes in pairs.** Two changes are often needed together when neither helps alone. Before giving up on a function, use `tools/match_variants.py` to measure its logged dead ends combined with each other, starting with any that changed the diff without changing the score. A dead end is only ruled out for the code it was tried on, so retry it after a type or structure change.

## After a function reaches 100%

Re-read it once for readability: replace every bare value that has a name (character IDs, other enums, TRUE/FALSE, sentinels, array counts, struct fields instead of raw offsets, real names for `lbl_`/`fn_` references). Do initialised `.data` tables too. List what exists first: `grep -n "typedef enum" include/mssbTypes.h include/game/*.h include/static/*.h`. Keep storage widths. Rebuild and confirm it is still 100%.

## Data sections

Check `.data`/`.bss`/`.rodata` %, not just `.text`. Before blaming a size mismatch on declarations, run the common-BSS disproof checklist in `docs/common_bss.md`. dtk's auto-generated data labels can span several real objects; split the `symbols.txt` entries at real boundaries.

## Checkpoint

`docs/match_grind/<unit>.md`, tracked in git. Update it after every function, not at the end. Format:

```
# <unit>  (.text NN.NN%, N/M functions matched)
readability pass pending: <100% functions not yet given the readability pass>
| function | status | pct | what is left (one line) |
<only functions below 100%; status is always pending>

## <function>
dead ends:
- <one line per structurally distinct attempt that did not help>
worked:
- <one line per change that moved it>
next: <best untried lead>

## Open questions
- <file-level unknowns: data layout, enum-shaped values, suspect names>
```

No narrative, dates, session history, or intermediate scores; omit empty lines. There is no `exhausted` status: a function stays `pending` until it matches, so nobody skips it because of a label: in 2026-12 a contributor matched 24 functions that checkpoints had marked exhausted. Before you stop on a function in a run, its checkpoint logs a try at each of these, or why it doesn't apply:

1. types checked, with typed structs in place of raw offsets;
2. a matched twin looked for;
3. helpers added or expanded by hand (`static inline`);
4. earlier dead ends retried in pairs.

Its `next:` line names the best untried idea, or says `needs a fresh reader` when you have none. Put scratch files (backups, diff JSON, scripts) in the gitignored `build/.match_grind/`.

When every function is 100%: check that the functions are defined in the right order for the link (a wrong order leaves `extabindex` at 0%; DOL and REL units differ, see `docs/matching/flip-to-matching.md`), move any lesson that would help another file into `docs/matching/<topic>.md` (format in `docs/matching/README.md`), move its open questions to `docs/file_notes.md`, delete the checkpoint, and flip the unit to Matching per `docs/matching/flip-to-matching.md`.

## Names and files

- **Symbols**: rename a placeholder at any match %, with high confidence from more than one signal; follow [label-symbols.md](label-symbols.md) and [naming.md](../naming.md). Correct an existing real name only on evidence that contradicts it, and report it separately. A rename must leave every score unchanged.
- **Files**: move a `rep_XXXX` file to a real name only at the `high`/`med` tiers in `docs/file_map.md` ("How each entry was derived"); treat borderline cases as `inferred` (folder only, no name). Update the include guard, includes, `objects.py`, the `splits.txt` key, the checkpoint name and `docs/file_map.md`; the rebuild must be byte-identical.

## Commits and PRs

- One commit per unit, or per function in a large unit, with its checkpoint update. A checkpoint change with no source change gets its own commit.
- A change a reviewer might reject goes in its own commit, so it can be dropped: an unusual idiom (a goto, a comma expression, a stand-in function), a shared header or type edit, a data layout change.
- The PR lists before and after per function, the units flipped to Matching, the `tools/report_compare.py` result against `main` (0 regressed) and the sha1 result.
- Add a **Behaviour fixes** section for any change that makes the C do something different, and a **Worth a look** section for anything unusual.

## Stop and report

Stop on a function when its checkpoint logs all four checks and a `next:` line; move on to the next function. Stop the run when there is no room for another function, after making the checkpoint current. Report: before → after % per function and per section, what's left and the next lead, any renames (old → new, evidence, scores unchanged), and anything that applies beyond this file.

When you leave a function at `next: needs a fresh reader`, say so in the report, so whoever started the run can get a second opinion before parking the unit. The best one comes from a reviewer that hasn't seen your attempts: a new session, another model or a person, given the checkpoint and the current diff.
