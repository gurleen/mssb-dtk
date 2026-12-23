# `splits.txt`

This file contains file splits for a module.

Example:

```yaml
path/to/file.cpp:
	.text       start:0x80047E5C end:0x8004875C
	.ctors      start:0x803A54C4 end:0x803A54C8
	.data       start:0x803B1B40 end:0x803B1B60
	.bss        start:0x803DF828 end:0x803DFA8C
	.bss        start:0x8040D4AC end:0x8040D4D8 common
```

## Format

```yaml
path/to/file.cpp: [file attributes]
    section     [section attributes]
    ...
```

- `path/to/file.cpp` The name of the source file, usually relative to `src`. The file does **not** need to exist to start.  
  This corresponds to an entry in `objects.py` for specifying compiler flags and other options.

### File attributes

- `comment:` Overrides the `mw_comment_version` setting in [`config.yml`](/config/GYQE01/config.example.yml) for this file. See [Comment section](comment_section.md).  

`comment:0` is used to disable `.comment` section generation for a file that wasn't compiled with `mwcc`.  
Example: `TRK_MINNOW_DOLPHIN/ppc/Export/targsupp.s: comment:0`  
This file was assembled and only contains label symbols. Generating a `.comment` section for it will crash `mwld`.

### Section attributes

- `start:` The start address of the section within the file. For DOLs, this is the absolute address (e.g. `0x80001234`). For RELs, this is the section-relative address (e.g. `0x1234`).
- `end:` The end address of the section within the file.
- `align:` Specifies the alignment of the section. If not specified, the default alignment for the section is used.
- `rename:` Writes this section under a different name when generating the split object. Used for `.ctors$10`, etc.
- `common` Only valid for `.bss`. See [Common BSS](common_bss.md).
- `skip` Skips this data when writing the object file. Used for ignoring data that's linker-generated.

## Game REL: pairing header-only units with un-split `.text` gaps

In the game REL (and likely the other RELs), every original translation unit
that includes `header_rep_data.h` begins its `.rodata` with the same 80-byte
(0x50) `repHeaderData` block. That block turns the `.rodata` layout into a map
of TU boundaries, and two consequences follow:

1. **A `data_only/rep_*` unit that owns exactly 0x50 bytes of `.rodata` and no
   `.text` is a TU whose code has not been split yet.** Because units appear
   in the same order in every section, its code is the un-split `.text` gap
   (`auto_00_*_text`) between the text of its rodata-order neighbours. If that
   gap references no `lbl_3_rodata_*` at all, the pairing is consistent: a
   header-only TU has no float constants of its own. Give the unit that
   `.text` range (and rename it once its functions say what it is).
2. **A `.text` gap that references no `.rodata` of its own is not a TU by
   itself.** It belongs to an adjacent unit, or to a header-only unit as
   above. A gap that does reference `.rodata` ties itself to whichever unit
   owns those constants: MWCC pools float constants per TU, so shared
   constants mean the same TU.

Done so far with this method:

| header-only unit | `.text` gap | became |
|---|---|---|
| `rep_3BD8` | `0x15C5F4-0x15F574` | `match_setup/stat_book.c` |
| `rep_1720` | `0x97144-0x993A8` | `match_setup/match_scene.c` |
| `rep_1668` | `0x9143C-0x91520` | `hud/toyfield_score_update.c` |
| `rep_1A80` | `0xAC9F8-0xAFDC0` | `match_setup/pause_menu.c` |
| `rep_1AD0`, `rep_1B20` | `0xAFDC0-0xB1CB0` | `practice/batting_practice.c` (to `0xB0B5C`) and `practice/fielding_practice.c`, one jump table each |
| `rep_1B70` | `0xB1CB0-0xB49D4` | `practice/guided_practice.c`. In the European release the jump table of `practiceSimulation` follows the ones before `transitionToPlayerControl` with no 8-byte alignment, so all of this is one file. It was three until then, and each had taken the header table of a neighbour |
| `rep_31A0` | `0x106DFC-0x110634` | `minigame/minigame_framework.c` |
| `rep_1C68` | `0xB707C-0xB79AC` | `practice/baserunning_practice.c` (grouping supported by names/call graph and section order; original TU boundary inferred) |
| `rep_1BC8` | `0xB49D4-0xB5E7C` | `practice/practice_menu.c`. The 4-byte pad between its tables and the one before it is the linker's 8-byte alignment of a new file |
| `rep_1C18` | `0xB5E7C-0xB707C` | `practice/pitching_practice.c` (owns the jump table at `.data 0x10A90`; boundary after `practiceMenu`, where the pitching-practice state references begin) |
| `rep_3A98` | `0x15AD94-0x15B79C` | `practice/free_fielding_practice.c`, split off the tail of `practice_scene.c` (owns the three jump tables at `.data 0x26F00-0x26F78`) |
| `rep_CC8`, `rep_D18`, `rep_D68`, `rep_DB8` | `0x59918-0x60768` | `match_setup/match_loading.c`, `match_main.c`, `match_end.c`, `match_flow.c`: the old `match_flow.c` was three TUs (see [the 2026-10-18 section](#the-match-units-between-fielderc-and-animation_dispatchc-2026-10-18)) |

By rule 2, gap `0x20A60-0x20CEC` was folded into `batting/batter_ai.c`,
since it shares batter_ai's pooled constants at `.rodata` 0x930-0x93C.

Boundary fixes from the 2026-10-08 gap review (every function's local
`.rodata`/`.data`/`.bss` references were checked against its unit; only
`fn_3_C1930` disagreed):

- `0x1104A8-0x110634` (`minigameClearAIControlled`, `bOD_UpdateBatterAIInputs`)
  moved from `minigame_framework.c` to the start of `bobomb_derby.c`.
  bobomb_derby already inlines both bodies, and every minigame TU opens with
  its own clear-AI routine (cf. `wallBallClearAIControlled`).
- Gap `0x1608F0-0x161588` (`starMissionsMinigamesSpecialAction`,
  `starMissionsMinigamesTotalPoints`) folded into `match_setup/star_missions.c`.
- Gap `0xC1930-0xC1964` (`fn_3_C1930`) folded into `batting/charge_effects.c`;
  it references charge_effects' `.data` 0x17260.

Later on 2026-10-08:

- `rep_9B0` paired with `0x219CC-0x21C90` as `hud/runner_items.c` (the name
  is provisional; its functions may sit closer to animation or the versus
  screens). `rep_A78` paired with `0x249E8-0x251E4` as
  `animation/animation_init.c`.
- New code-only units (no rodata of their own): `match_setup/match_transitions.c`
  (`0x6B4C8-0x6BEA4`) and `match_setup/character_loading.c` (`0x90754-0x912B4`, now
  `sound/sound_bank_loading.c`).
- Gap `0xFBD58-0xFC448` (camera scene switching) joined `math/rep_3090.c`,
  which also takes `.data 0x1C0A8-0x21268`. That data is only used by the
  camera functions and rep_3090, and sits between its neighbours' data, so
  both belong to one TU.
- Gap `0x167CC4-0x168414` (`starSparks_startForFieldingAbility` and helpers) joined
  `animation/magikoopa_star_anim.c` for the same data-contiguity reason
  (`.data 0x28508-0x285A8`). `fn_3_1665E4` (`0x1665E4-0x1666B0`) joined
  `data_only/rep_3E00.c` (now `practice/practice_model_load.c`) with `.data 0x284E8-0x28508`.
- Small gaps folded into the unit before them: `0xFF4C` -> `ball_physics.c`,
  `0x8B094` -> `m_sound.c`, `0xBA150` -> `scene_effects.c`; `0x6F4E8` into
  `pitcher.c` as its start.
- The last tiny gaps had no local data references, so the call graph decided,
  and a gap next to a Matching unit went to the other side:
  `0x5985C` -> `fielder.c`, `0x674E0` -> `animation_dispatch.c`, `0x6A160` ->
  `ball_visuals.c`, `0x6AEC0` -> `fielder_orientation.c`, `0x6C410` ->
  `offence_animation.c` (whose functions call these animation resets),
  `0xB7EF0` (`vecDotProduct`, `CrossProduct`, `rng`) -> `stadium_framework.c`,
  `0xCABB4` and `0xCB344` -> `perfect_pitch_gfx.c`, `0xCB6B4` ->
  `pitcher_fire_effect.c`, `0x16C410` -> `kinoko.c`, `0xC0810` ->
  `scene_effects.c`. No game REL `.text` is unowned any more.

### Unowned game REL `.data` (2026-10-08)

Data sections link in splits.txt order, so an unowned `.data` block belongs to
a unit that sits between its neighbours in link order. Blocks used by exactly
one unit went to that unit: `0x118-0x1D0` -> `rep_0.c`, `0x273E0-0x27C98` ->
`stat_book.c`, `0x281F0-0x28418` -> `rep_3D50.c`, `0x17898-0x17B98` ->
`rep_21F8.c` (now `animation/keyframed_sprite_effect.c`; one 0x300-byte `spriteFxKeys`; the seven sub-symbols were
merged because `fn_3_C937C`'s codegen depends on the full size),
`0x2A448-0x2A4A8` -> `rep_4138.c`, `0x10AB0-0x111A8` (per-stadium tables) ->
`stadium_framework.c`, `0xF4A8-0xF4E0` -> `hud_gauges.c`, and `.bss
0x9FD0-0xA018` -> `pitcher_fire_effect.c`.

Four large shared tables have no code unit between their link-order
neighbours, so each became a data-only unit (two were later found to be code
units' `.data`; see the 2026-10-15 entry below), named by
address: `data_only/data_1880.c` (pitcher/batter AI tables, after `camera.c`; now
`match_setup/ai_tables.c`),
`gameplay_tables.c` (field coordinates, hit and fielding constants, after
`match_loading.c`; it also owns `0x5FF4-0x6510`, the challenge and match-end
tables formerly in `match_flow_data.c`: an object at the 4-aligned `0x5FF4`
cannot start a unit, since MWCC 8-aligns every unit's `.data`), `data_69C0.c` (batter/fielder hitboxes, runner constants,
after `ball_visuals.c`; now `match_setup/character_constants.c`), `data_8D88.c` (HUD layouts, after `m_sound.c`; now
part of `hud_scoreboard.c`).
All are 100%.

Left unowned on purpose: common `.bss` from `0xD714` (shared globals used by
almost every unit), the 4-byte alignment gaps, `0x228`
`FrameCountOfEntireGame` (no clear owner), `0x6804-0x6820` and `0x27EAC`.

### Data-only units that were really a code unit's `.data` (2026-10-15)

A pooled `.data` base cannot span translation units: MWCC addresses a TU's own
`.data` objects off one `lis/addi` of the TU's first object plus an offset,
and a reference from another TU goes through the object's own symbol. So every
offset a function reaches off one base belongs to the unit that owns the
function.

- `data_1880.c` -> `versus_screens.c` (`.data 0x1D28-0x3C40`).
  `chooseVsScreenSituation` reaches `+0x228`, `+0x670`, `+0xEB0` and
  `postReplayBatterCelebration` `+0x3AC`, `+0x488`, `+0x564` off one
  `animSetupScriptEntries` base, so `0x1D28` up to `versus_screens`'s old start
  `0x3A40` is its `.data`. The 0x37AC/0x3888/0x3964 tables are 0xDC `s32[55]`
  like 0x3A40. `animation_init.c` and `camera_script.c` reach
  `animSetupScriptEntries`, `lbl_3_data_1F40`, `vsSituations` and 0x37AC-0x3964 by
  symbol, so those stay global. `0x1880-0x1D28` stays in `data_1880.c` (now
  `match_setup/ai_tables.c`): it is
  referenced only by symbol (no pooled base), from `pitcher_ai.c`
  (`0x1880-0x1934`), `batter_ai.c` and `ai_defaults.c` (`0x193C-0x1D10`). The
  pitcher tables come before the batter tables although `batter_ai.c` links
  first, so they are not in their code units' own `.data`.
  Blobs split at the pooled offsets: `homerun_cameraSceneIDs` (0x370) into four
  `s32[55]` (`0x1FF8`, `0x20D4`, `0x21B0`, `0x228C`); `vsSituations` (0x1414)
  into `VsSituation[33]` (0x840) and `u8 lbl_3_data_2BD8[55][55]`;
  `lbl_3_data_1F40` (0x34) into `u8 *[4]` and `s8 vsSituationExhibitionOnly[33]`.
  Objects are defined in address order (`.data` keeps declaration order) and
  our object's offsets equal the target's.
- `data_8D88.c` -> `hud_scoreboard.c` (`.data 0x8D88-0xF4A4`; `data_8D88.c`
  removed). `inGameEventBanner_init` reaches `+0x30C8`-`+0x31A4`
  and `manageScoreboardGraphic` `+0x60D4`-`+0x66A8` off one `toyFieldBasesMiniMapRecords`
  base. The units between (`sound_bank_loading`, `outs_indicator`,
  `toyfield_score_update`) have no `.data`. The minigame, practice and HUD
  tables in the range stay global: `minigame_hud.c`, `practice_scene.c`,
  `toy_field_hud.c`, `match_scene.c`, `hud_gauges.c`, `outs_indicator.c` and
  `stat_book.c` reach them by symbol. Blobs split at the pooled offsets:
  `lbl_3_data_BE50` (0x11C) into `HudEventTiming[25]` (0xC8),
  `u16 homeRunBannerElements[10]` and `UIRecordDescriptor hudEventBannerRecords[2]`;
  `lbl_3_data_EC1C` (0x5E4) into `UIRecordDescriptor[18]`,
  `UIRecordDescriptor lbl_3_data_EE5C[29]` and `u16 scoreboardOneDigitElements[2]`;
  `scoreboardColumnCloseFrames` (0x24) into `u8[12]` and `u8 wideScoreboardAnchorSubs[24]`. The
  `HudEventData` overlay is gone.

### Reorganisation after full `.text` ownership (2026-10-08)

With every game REL `.text` byte owned, each unit was reviewed against what
its code does. Links in older text above refer to the names before this pass.

Edge functions moved into the adjacent unit they serve (only boundaries
between link-order neighbours can move; each moved function was already
100%, and its data either stays global or moves with it):

| functions | from -> to | evidence |
|---|---|---|
| `aIPickoff`, `pitcherAIDecidePickoff` (`0x20B30`) | `batter_ai` -> `pitcher_ai` | pitcher pickoff state and `pickOffProb`, also rolled by `pitcherAINewBatter`; no batter rodata |
| `batterAIRollBuntIntent` (`0x1E3EC`) | `at_bat_setup` -> `batter_ai` | sets the flag `batterAIBuntDecision` reads; shares `batterAIBuntProb` with `batterAIPlanNextPitch` |
| `resetInputTrackers` (`0x6D4A0`) | `stat_lookups` -> `controller_input` | clears `g_Controls` |
| `determineIfReplayShouldPlay`, `fn_3_7C190`, `checkReplaySkipButton` (`0x7BC20`) + `.data 0x8110` jump table | `stat_tracking` -> `replay_inputs` | replay trigger; the jump table is its switch |
| `fn_3_910F4`, `fn_3_911A8` (`0x910F4`) | `sound_bank_loading` (then `character_loading`) -> `outs_indicator` | outs-lamp update, installed as the per-frame func by `fn_3_912B4` |
| `matchHudDrawingControl` (`0x9C578`) | `run_scoring` -> `hud_gauges` | only registers `hud_gauges`' own draw functions |
| `parkPlant_setupShadowTev`, `parkPlant_drawShadows` (`0xE1C60`) | `minigame_fielder_anim` -> `sta_c3` | only data is `sta_c3`'s `plantPlacements` |
| `camScript_loadMotionFile`, `camScript_allocMotionBuffers` (`0x106DFC`) | `minigame_framework` -> `camera_script` | camera-script heap and its data file (`cameraDataFileDescriptor`) |

Considered and **rejected** because the data says otherwise: the charge-glow
tail of `scene_effects.c` (`0xC0134-0xC0854`; its `.bss` is at the *start* of
`scene_effects`' range and it shares pooled floats with `drawSun`), and the
Toy Field coin functions at the start of `minigame_fielder_anim.c` (their
data is shared with `toyFieldInitCoinModels` in the same unit).

Units renamed or re-foldered (link order unchanged):

| was | now |
|---|---|
| `math/rep_3090.c` | `camera/camera_script.c` |
| `hud/rep_1610.c` | `hud/outs_indicator.c` |
| `baserunning/runner_base_rounding.c` | `math/spline.c` |
| `data_only/rep_3C80.c` | `ball/ball_collision_burst.c` |
| `data_only/rep_3C28.c` | `batting/star_swing_bowser.c` |
| `data_only/rep_3D50.c` | `batting/star_swing_wario_waluigi.c` |
| `hud/rep_4138.c` | `stadium/stadium_scoreboard_digits.c` |
| `hud/stadium_draw.c` | `stadium/stadium_draw.c` |
| `match_setup/rep_0.c` | `match_setup/game_rel_entry.c` |
| `match_setup/player_control_transition.c` | `practice/player_control_transition.c`, later part of `practice/guided_practice.c` |
| `fielding/fielder_orientation.c` | `animation/defence_animation.c` |
| `fielding/offence_animation.c` | `animation/offence_animation.c` |
| `animation/magikoopa_star_anim.c` | `animation/star_sparks.c` |
| `practice/practice_modes.c` | `practice/batting_fielding_practice.c`, later split into `batting_practice.c` and `fielding_practice.c` |
| `match_setup/replay_inputs.c`, `replay_state.c` | `replay/` |
| `match_setup/stat_tracking.c`, `stat_book.c`, `result_stats.c`, `stat_lookups.c`, `run_scoring.c` | `stats/` |
| `match_setup/star_missions.c` | `challenge/star_missions.c` |
| `data_only/data_1880.c` | `match_setup/ai_tables.c` (2026-10-18) |
| `data_only/data_69C0.c` | `match_setup/character_constants.c` (2026-10-18) |
| `data_only/rep_3B70.c` | `batting/star_effect_glow.c` (2026-10-18) |
| `data_only/rep_3CE0.c` | `minigame/minigame_winner_spotlight.c` (2026-10-18) |
| `data_only/rep_3E00.c` | `practice/practice_model_load.c` (2026-10-18) |
| `hud/rep_21F8.c` | `animation/keyframed_sprite_effect.c` (2026-10-18) |
| `data_only/gameplay_tables.c` | `match_setup/gameplay_tables.c` (2026-12-23) |

Kept on purpose: `kinoko.c`, `m_sound.c` and `sta_c0/2/4/5/6.c` are original
filenames (their `OSPanic` `__FILE__` strings are in the binary).

TU-count check: the target REL holds exactly **92** `repHeaderData` tables,
and every unit with `.rodata` has exactly one. So `fielder.c` (214 KB),
`match_scene.c`, `versus_screens.c` and `star_missions.c` are each one
original TU, and the theme-based splits proposed for them were not made: the pause UI half of `match_scene.c`
(`0x978DC-0x993A8`), the home-run celebrations in `versus_screens.c`
(`0x23890-0x24598`), scout flags out of `star_missions.c` (from `0x163948`).
Nine code units have no table and no `.rodata` at all, and use no float
constants, so the test cannot place them: `at_bat_results`, `at_bat_setup`,
`sound_bank_loading`, `match_transitions`,
`scene_skip`, `pitcher_stamina`, `replay_state`, `run_scoring`,
`stat_lookups`. Each is either a TU that never
included the shared header or the tail of its link-order predecessor; all
were cut from unowned gaps. `result_stats`, `play_result_tracking` and `stat_tracking` turned out to be one
TU (now `stat_tracking.c`): the demos inline functions across the two boundaries.
(`match_loading` and
`match_flow` were on this list until 2026-10-18, when they took the last four
header-only tables; see below.)
`kinoko_startPulseGlow` is declared `(s8 charID, u8 alt)` in `star_dash.c` but defined
`(void* model, u8 alt)` in `kinoko.c`; the first argument is really a player ID.

Where several header-only units share one window, split the window at
function boundaries so that each TU's functions stay contiguous; the call
graph and function names usually show where the themes change.

Nothing is open any more: the last four header-only units were paired on
2026-10-18 (next section).

### The match units between `fielder.c` and `animation_dispatch.c` (2026-10-18)

The 2026-10-08 table guessed that `rep_CC8`, `rep_D18`, `rep_D68` and `rep_DB8`
(`.rodata 0xCC8-0xE08`) held part of `fielder.c`, so that its 214 KB `.text` would be
several TUs. It is not:

- **`fielder.c` is one TU, up to `0x59918`.** Its `.rodata 0xAC8-0xCC8` holds one table
  (at `0xAC8`) and a float pool that runs right up to `0xCC4`. The last pool user is
  `initFielders` (`0x596F8`); `initializeFielderConstants` reads `0xCC4`. The two
  functions after it belong to fielder by other evidence: `ifCurrentFielderIsTakingOverBaseCovering`
  (`0x5985C`) reads `autoMovementFunctions`, the first object of fielder's `.data`
  and used by no other unit, and `fielderMainFunction` (`0x598D0`) uses no constants
  and only calls fielder functions. (It does not read fielder's `.rodata`.) So no
  other TU's code is in fielder's range.
- **The four tables belong to the code after it:** `match_loading.c` (`0x59918`) and
  the old `match_flow.c` (`0x5A684-0x60768`), which had no `.rodata`, include the
  header like almost every unit, and come next in link order (`.data`: fielder
  `0x3C40`, match_loading `0x3D60`, `gameplay_tables` `0x4290`, match_flow `0x6510`,
  animation_dispatch `0x65F0`).
- **`match_flow.c` was three TUs.** *(a)* In the whole game REL, no leaf function of 40
  instructions or less is called with `bl` from its own unit (MWCC's
  `-inline deferred` inlines them), except `resetCount` (7 instructions) and
  `SetGameStatus` (10) in `match_flow`, which needed `#pragma dont_inline` scaffolding.
  (The only other case is fielder's one-instruction `updateFielderValuesSubFunction3_empty`.)
  Their callers (`matchEndGameScreenFunction`, `inningChange`, `switchHalfInning`,
  `initNewInning`, `gameStartMovie_update`, ...) are therefore in another TU.
  *(b)* Inlined copies tie functions together: `configureTeamsForGame_Unused` (`0x5A6A0`)
  is inlined into `initGameState` (`0x5A87C`), so the first TU runs at least to `0x5ACA0`.
  `fn_3_5B220` and `fn_3_5B41C` are inlined into `matchEndGameScreenFunction`
  (`0x5BD40`), so its TU starts at `0x5B220` or earlier. `demo_checkForExit` is inlined into
  `baseballMatchSimulation`, and so are `settingGameStatus`, `fn_3_5D9F8`,
  `simulateLiveBallCore` and `fn_3_5FE88`, so `0x5C418-0x60768` is one TU. *(c)* That
  makes four TUs with four tables. `gameplay_tables.c` gets none, like the other two
  shared-table blobs `ai_tables.c` and `character_constants.c` (then `data_1880.c` and `data_69C0.c`): every table in their stretches
  of `.rodata` belongs to a code unit. *(d)* The `.data` is consistent. A unit's
  data objects always come before its jump tables (true in all 19 game units that have
  both), so `gameplay_tables` (`0x4290`) cannot be `match_loading`'s. The new
  `match_end`/`match_flow` boundary `0x6540` is 8-aligned. `jumptable_3_data_6510` is one
  12-entry table (`cmplwi r6, 0xb`), so its size was fixed to 0x30 (dtk had cut it into
  `0xC` plus a `gap_04_0000651C_data`, which scored `.data` 40% once it was in its own unit).

| unit | `.text` | `.rodata` | `.data` | evidence / confidence |
|---|---|---|---|---|
| `match_setup/match_loading.c` (+`rep_CC8`) | `0x59918-0x5A684` | `0xCC8-0xD18` | `0x3D60-0x4290` | next TU after fielder in every section; high |
| `match_setup/gameplay_tables.c` | — | — | `0x4290-0x6510` | no table (see (c)); medium |
| `match_setup/match_main.c` (+`rep_D18`) | `0x5A684-0x5B220` | `0xD18-0xD68` | — | (a), (b): high that it is its own TU; the end could be anywhere in `0x5ACA0-0x5B220` (call chain `gameSimulationFunction` -> `simulate1FrameOfTheGame` -> `exitToMenuControl` and `fn_3_5AE0C` -> `initGameState` keeps the whole top level together); medium |
| `match_setup/match_end.c` (+`rep_D68`) | `0x5B220-0x5C418` | `0xD68-0xDB8` | `0x6510-0x6540` | (a), (b) fix it as separate from `match_main`; its separation from `match_flow` rests on the table count (c) and the theme change; medium |
| `match_setup/match_flow.c` (+`rep_DB8`) | `0x5C418-0x60768` | `0xDB8-0xE08` | `0x6540-0x65EC` | (b); high |

`match_main.c` is 100% and `Matching`; the `dont_inline` pragmas are gone (nothing in
it calls `SetGameStatus` or `resetCount`). Every moved function kept its score.

Left open:

- **The alternative count.** If `gameplay_tables` did carry a table, `match_end` and
  `match_flow` would be one TU (nothing inlines across `0x5C418`, and neither half calls
  a small function of the other). The table rule (c) is the only argument against that.
- **Who owns `gameplay_tables`.** It may be `match_main`'s `.data`: that unit has none, and in
  link order its `.data` would sit exactly at `0x4290`. Or the match-end tail may be
  `match_end`'s own data: `CommonUIFiles_matchEnd` (`0x6130`, 8-aligned) is used only by
  `matchEndGameScreenFunction`, much as `match_loading` owns `CommonUIFiles_inGame`, and
  `lbl_3_data_5FF4`/`6074` only by `startChallengeModeMatch`. But all of these are globals
  read by symbol (no pooled base), the rest of the tail (`starPowerCosts`, `0x60F8`, `0x610C`)
  is read by other units, and `0x5FF4` cannot start a unit. So `gameplay_tables` stays one data-only unit.

## Main DOL: the Challenge translation unit (2026-10-12)

Main-DOL code has no `repHeaderData` signature, so the boundaries below come
from how the linker lays the unit's data out (`.data` objects are 4-aligned
inside a unit but every unit's `.data` starts 8-aligned; MWCC emits functions
in source order and does not share literal pools between units).

`challenge/challenge_progress.c` replaces five `Unknown/` units:

| section | range | was |
|---|---|---|
| `.text` | `0x8006C48C-0x8006CEBC` | `File_0x8006c48c` (`0x8006C48C-0x8006C5CC`), unowned gap `0x8006C5CC-0x8006C7C4` (`challenge_hasRecruitedEnoughNonBowserCharacters`, `challenge_countRecruitedCharacters`, `fn_8006C79C`), `File_0x8006c7c4`, `File_0x8006c9d8`, `File_0x8006cbe4`, `File_0x8006cca4` |
| `extab` / `extabindex` | `0x800065B0-0x800065C8` / `0x800083E8-0x8000840C` | the three units that had any |
| `.data` | `0x80109420-0x8010B610` | `File_0x8006c48c` + `File_0x8006c9d8` |
| `.sdata` | `0x803CB8F0-0x803CB8F8` | `File_0x8006c7c4` |

Evidence:

- **`.data` is one 8-aligned run.** Inside `0x80109420-0x8010B610` the objects
  `starMenuSizes` (`0x8010B42C`), `starRankByMissionCount` (`0x8010B444`) and
  `challengeIntermediateStarBuffs` (`0x8010B4B4`) start on 4-aligned,
  non-8-aligned addresses, so no unit boundary can be there. The old
  `File_0x8006c9d8` split started its `.data` at `0x8010B4B4`, which no real
  unit can do. The table order also reverses the text order
  (`starRankByMissionCount` at `0xB444`, used by `challenge_getStarRank`
  `0x8006CBE4`, sits *below* `challengeIntermediateStarBuffs` at `0xB4B4`,
  used by `intermediateStatBuffForCompletedMissions` `0x8006CAC8`), which two
  units in text order could not produce. Everything from the first Challenge
  function to `challenge_getStarRank` is therefore one unit.
- **Neighbours.** The `.data` run begins where the title-screen unit's data
  ends (`minigameScoreCaps`, `0x80109420`; its code `0x80069AD4-0x8006C488`, which
  also owns `.sdata 0x803CB8D8-0x803CB8F0` and `.sbss 0x803CBD30-0x803CBD40`)
  and ends at the 4-byte pad after `challengeInnings` (`0x8010B60C`), where
  `Dolphin/os/OS.c` starts. `.sdata` begins at `challengeCaptainCharIDs`
  (`0x803CB8F0`) and ends 2 bytes of pad before `__OSVersion`. The unit has no
  `.sdata2`, `.sbss` or `.rodata`.
- **Gap functions.** `challenge_hasRecruitedEnoughNonBowserCharacters`, `challenge_countRecruitedCharacters` and `fn_8006C79C` only read
  `g_Challenge` (they count characters whose recruitment byte
  is 1) and sit between two members of the unit, so they belong to it.

Left out on purpose: `scoutFlagHelp_update`/`scoutFlagHelp_open` (`0x8006CEBC-0x8006D024`,
menu-graphics load/unload pair; `scoutFlagHelp_open` is installed by `SetMenuNumber`
and reads `scoutFlagHelpUIRecords` from the menu `.data` block, so it is menu glue, not
Challenge logic), and `fn_8006C488` (empty function, no evidence either way).

The unit is `NonMatching` for now: `challenge_hasRecruitedEnoughNonBowserCharacters` (87%) and `challenge_countRecruitedCharacters`
(91%) are drafts whose loop unroll factor differs from the target, the two
`File_0x8006cca4` functions are still stubs, and
`challenge_leftoverTeammatesJoinBowserJr` is at 96.9%. `fn_8006C79C` is 100%
and renamed `challenge_isCharRecruited` (it returns whether
`characters[charID]._31` is `CHALLENGE_RECRUITMENT_CD_RECRUITED`; the menu REL
calls it with fixed character IDs). Before the merge
`File_0x8006c48c` and `File_0x8006cbe4` were `Matching`; every function's score
is unchanged.

### What sits next to the Challenge unit, and what does not belong to it (2026-10-12)

- **`mb_subfunc.c`** (`0x80064754-0x80069A68`) is a real original filename: the
  string `"mb_subfunc.c"` opens its `.rodata` (`0x800E69B8`) and
  `findCharacterID`, its last function, asserts with it. Its code is
  main-menu support (character select, rosters, team logos, draft demo), not
  Challenge. Its `.data` ends with `findCharacterID`'s jump table at
  `0x8010924C`, followed by the 4-byte pad to the next unit's 8-aligned start
  (`0x80109250`), and its `.sbss` ends at `0x803CBD30`.
- **`endDemo`** (`0x80069A98`) is not `mb_subfunc`'s: it shares `.sbss
  0x803CBD30` with `fn_80069B68`, which reads
  `titleScreenTexturesFileDescriptor`. It belongs to the title/boot-screen
  code `0x80069A68-0x8006C488` (data `0x8010924C-0x80109420`, `.sdata
  0x803CB8D8-0x803CB8F0`, `.sdata2 0x803CC8F8-0x803CC940`, `.sbss
  0x803CBD30-0x803CBD40`), which ends where Challenge starts. That unit is
  still unsplit.
- **`resetFielderSplashState`, `handleBallRollInWater`,
  `spawnScaledWaterSplash`** (`0x80063958-0x80064534`) sit in front of `mb_subfunc`.
  They share `.sbss 0x803CBD0C` with `updateFielderSplash` and `spawnFlareBurstAtPos`/`C60`/`D94`
  and read the small `.data` tables `0x80108D30-0x80108DB8`; they are
  field-terrain effects with no Challenge links. Left as they are.
- **Challenge menu functions** (`0x80056AE4-0x80059B38`: `drawStarProgressionMenu`,
  `checkStarsMenu_exitCharView`/`2`, `challengeCheckStarsMenuLoading`, `starMenu`,
  `scoutFlagMenu`, `zMenuLoadStarMovesPageInGame`, `starMissionMenu_open`) do **not** form a
  Challenge-only unit; they are part of a much larger menu unit, and no split was made.
  Why: (1) `jumptable_80108AA8` (`zMenu_setAbilityIcons`) and `jumptable_80108ADC`
  (`teamManagementGraphics_steadyState`, `0x80060184`) are adjacent and the
  second starts on a 4-aligned address, so everything from `0x80059458` through
  `0x80060184` (including `starMissionMenu_open`, `battingOrderProcessInputs` and
  the `teamManagementGraphics_*` functions) is one unit; (2) the tables read by
  `scoutFlagMenu` (`scoutFlagMenuUIRecords`) and `starMenu` (`starMissionMenuUIRecords`) lie *after*
  the ones read by `teamManagementGraphics_initialLoad` (`0x801000A8`,
  `0x801041C8`) although their code lies before it, which units in text order
  could not produce, so `0x80057C08-0x8006236C` is one unit; (3)
  `menuHeaderScreens` is read by `menuHeader_updateTicker`, `menuHeader_update`, `fn_80053FE8`,
  `gameSetup_startControlsOpen`, `controlOptionsScreen`, `gameSettingsControllerInputs`,
  `exitGameSettings`, `updateMenuNumbers` and `SetMenuNumber`, which stretches
  the same unit back to the options screens at `0x800531D0`. The star and
  scout screens are therefore one slice of a shared menu unit that also holds
  non-Challenge screens, and its start and end are not pinned down.
  `scoutFlagHelp_update`/`scoutFlagHelp_open` (`0x8006CEBC-0x8006D024`) are menu glue of the
  same family (`SetMenuNumber` installs `scoutFlagHelp_open`, which loads
  `scoutFlagHelpUIRecords` from this menu data block), which is why they stay out of
  `challenge_progress.c`.

## Main DOL: the charPipeline (C3) translation units (2026-10-12)

The Dolphin SDK "Character Pipeline" code in the main DOL sits in two places: the `structures`
and `texPalette` modules at `0x80091450` (inside the SDK libraries, between `GXPerf` and
`TRK_MINNOW_DOLPHIN`) and the rest of the pipeline at `0x800B2AC8-0x800C0770`, interleaved with
the game's own engine code (sound, draw list, sprites, shadows). Boundaries below come from
how the linker laid out each section; SDK file names (from the headers in `libs/C3/include/C3/` and
`libs/C3/include/charPipeline/`) are used for pieces that carry no data of their own and are marked
"SDK layout" where the binary gives no further evidence.

Evidence used, in decreasing order of strength:

- **Duplicate `.sdata2` constants.** MWCC pools each literal once per translation unit, so the
  same value (`1.0f`, `0.0f`, ...) appearing twice in `.sdata2` means a unit boundary lies between
  the two copies. `.sdata2` starts every unit 8-aligned, so a 4-byte hole before an 8-aligned
  constant is a boundary too (`0x803CCF14`, between `makeLookAtMatrix` and the sound unit).
- **`__FILE__` strings** the code passes to `OSPanic`: `"sound.c"` (`.sdata2 0x803CCF28`),
  `"sprt.c"` (`0x803CCF40`), `"act.c"` (`0x803CCF70`), `"animPipe.c"` (`.rodata 0x800E7D88`),
  `"DisplayObject.c"` (inside the warning at `0x800E7F20`).
- **Which functions touch which data object**, laid out in link order in every section
  (`.data`, `.rodata`, `.sdata`, `.sbss`, `.bss`).
- **`extab`/`extabindex`** rows only exist for non-leaf functions of a `-cpp_exceptions on` unit, and
  the hand-written asm skinning routines have none.
- For text-only runs with no data of their own, the SDK file layout decides.

### Structures and texPalette (`0x80091450-0x80091608`)

`Unknown/File_0x80091450.c` (6 functions, all 100% under `mw_version="GC/1.2.5n"`) is four SDK
translation units. No data, so this follows the SDK file layout only (the header names in
`libs/C3/include/charPipeline/structures/` are the SDK's file names):

| new unit | `.text` | functions |
|---|---|---|
| `C3/texPalette/texPalette.c` | `0x80091450-0x80091460` | `TEXGet` |
| `C3/structures/List.c` | `0x80091460-0x8009150C` | `DSInitList`, `DSInsertListObject` |
| `C3/structures/dolphinString.c` | `0x8009150C-0x8009155C` | `Strcmp` (the SDK declares it in `dolphinString.h`; `Strcat`/`Strcpy`/`Strlen` were dead-stripped) |
| `C3/structures/Tree.c` | `0x8009155C-0x80091608` | `DSInitTree`, `DSInsertBranchBelow` |

All four are `Matching` (the old unit was one `Matching` file, so the linked count goes up by 3).

### Actor: `act.c` and `actorAnim.c` (`0x800B2AC8-0x800B4E9C`)

Twelve `Unknown/File_0x800b2ac8 ... 4908` units plus six unowned gaps become two translation units.

| unit | `.text` | other sections | boundary evidence |
|---|---|---|---|
| `C3/actor/act.c` | `0x800B2AC8-0x800B4A44` | `.rodata 0x800E7D28-0x800E7D58`, `.data 0x80111640-0x80111670`, `.sdata2 0x803CCF58-0x803CCF78`, extab `0x80006990-0x80006A28` | the `"act.c"` string (`0x803CCF70`) is the `OSPanic` file name of `ACTCreate` ("Incorrect number of bones in actor", `.rodata 0x800E7D34`); the `.rodata` run `0x800E7D28-0x800E7D58` starts where the sprite unit's `"SPRITE BUFFER OVERFLOW"` ends and ends 8-aligned; `.data 0x80111640` (a 0x30 matrix) is read by `ACTBuildMatrices` and `ACTCancelRootMotion` only |
| `C3/actor/actorAnim.c` | `0x800B4A44-0x800B4E9C` | `.sdata2 0x803CCF78-0x803CCF80` | its pool is `0.0f` (`0x803CCF78`) and `1.0f` (`0x803CCF7C`); `act.c` already pooled both at `0x803CCF58`/`0x803CCF5C`, and MWCC pools a literal once per unit, so the two pools belong to different units. First user of the second pool is `ACTGetBoneAnimTimeLeft` (bone time), which starts the per-bone animation functions (`AnimateActorBones`, `setActorAnimFrame`, `ACTSetAnimation`) |

The boundary between `act.c` and `actorAnim.c` can sit anywhere in `0x800B4724-0x800B4A44`
(`ACTDrawLayout`, `haveActLayoutPointToGeoHeader`, `LoadActorLayout`, `AdjustActorPointers` have no
constants of their own); it was put after `AdjustActorPointers`, i.e. as late as the pools allow, because
those four are layout/render code, not animation. The file names are the SDK's (`actor.c`/`actorAnim.c`
in `libs/C3/include/C3/actor.h`) except that the binary's own `__FILE__` string says `act.c`. The start at
`0x800B2AC8` is the first `Actor`-field accessor after the sprite unit's last data user
(`initSpriteSystem`, `.sdata2 0x803CCF38`).

`actorAnim.c` links as `Matching` (it was the 99.7% `File_0x800b4908` minus `LoadActorLayout`, which
is 98% and went to `act.c`). `act.c` is `NonMatching`: it holds six functions that have no C yet
(`ACTBuildBoneMatrices`, `ACTBuildMatrices`, `ACTRender`, `ACTGetVisibility`, `ACTCancelRootMotion`, `ACTFree`) and five stubs. The
eight small gap functions (`fn_800B2BA8`, `fn_800B2BE4`, `ACTSetRootMotionBones`, `ACTSetBoundsBone`, `fn_800B2C10`,
`fn_800B2C88`, `ACTApplySkinning` (the skinning step: `GQRSetup5`, then `SKNIt` or `SKNItS16` on
the skin object's position array) and `fn_800B4724`) were written in this pass and are 100%; `SKNIt`
and `SKNItS16` therefore take the vertex array as a third argument. Five previously `Matching`
units became part of it (`ProcessActorBonesForShadows`, `ACTSetBlendStep`, `ACTSetBoneBlendFlags`, `ACTSetMirrorBoneMap`, `ACTAppendToDrawList`,
`ACTSort`, `ACTCreateWithID`).

`.sbss 0x803CC1E8` (8 bytes) is written by `ACTBuildMatrices` (`act.c`) and read by `CTRLBlend` (`control.c`);
which of the two units defines it is not decidable from the binary, so it stays unowned.

### Anim: `animBank.c`, `animPipe.c` and `boneAnim.c` (`0x800B4E9C-0x800B7D3C`)

| unit | `.text` | other sections | evidence |
|---|---|---|---|
| `C3/anim/animBank.c` | `0x800B4E9C-0x800B516C` | extab `0x80006A28-0x80006A38` | no data of its own, so SDK layout (`libs/C3/include/C3/anim.h` lists `ANIMGet`, `ANIMGetSequence`, `ANIMGetTrackFromSeq`, `ANIMGetKeyFrameFromTrack` under `animBank.c`). The edges are fixed by neighbours: `actorAnim.c`'s last constant user is `ACTSetAnimation` (ends `0x800B4E9C`), `animPipe.c`'s first is `Squad` (`0x800B516C`) |
| `C3/anim/animPipe.c` | `0x800B516C-0x800B79D0` | `.rodata 0x800E7D58-0x800E7E78`, `.sdata 0x803CBB48-0x803CBB58`, `.sdata2 0x803CCF80-0x803CCFB8` | the string `"animPipe.c"` (`.rodata 0x800E7D88`) is the `OSPanic` file name of `DoTranslationAnimation` and `DoQuatAnimation`; the `.sdata2` pool `0x803CCF80-0x803CCFB4` is shared by `Squad`, `GetData`, the four `Do*Animation` functions and `ANIMTick`. `ANIMBind` (`0x800B79A0`) is the SDK's `animPipe.c` too and ends the unit |
| `C3/actor/boneAnim.c` | `0x800B79D0-0x800B7D3C` | `.sdata2 0x803CCFB8-0x803CCFC0` | `ACTSetBoneTrack` pools `0.0f`/`1.0f` at `0x803CCFB8`/`0x803CCFBC`; the anim pool already holds both (`0x803CCF90`, `0x803CCF84`) and the frustum unit after it holds another `1.0f`, so a unit boundary lies on each side of this pair |

`animBank.c`, `animPipe.c` and `boneAnim.c` all link `Matching`. The order of files matches the SDK
(`actor.c`, `actorAnim.c`, `animBank.c`, `animPipe.c`, `boneAnim.c`, `control.c`: case-insensitive
alphabetical, with the frustum unit sitting between `boneAnim` and `control`).

### Frustum culling is not part of `control.c` (`0x800B7D3C-0x800B845C`)

`C3/control/control.c` was cut as `0x800B7D3C-0x800B993C` and held three stubs
(`checkObjectVisibility`, `setCullFrustum`, `checkPlaneIntersection`) at the start of its `.text`. Their
data does not belong to the CTRL functions:

- Their `.sdata2` pool is `-1.0f, 1.0f, 2.0f, 0.0f, -2.0f` at `0x803CCFC0-0x803CCFD4`; the CTRL pool at
  `0x803CCFD8` repeats `1.0f`, `0.0f`, `-1.0f`, and the `boneAnim.c` pool at `0x803CCFB8` repeats `1.0f`
  and `0.0f`. One unit pools a literal once, so both boundaries are certain.
- `.bss 0x803CB1FC-0x803CB49C` (four 0xA8-byte frustums, written by `setCullFrustum`, read by
  `checkObjectVisibility`) and `.data 0x80111670-0x801116A0` (two 0x18-byte tables read by
  `checkPlaneIntersection` / `checkObjectVisibility`) are touched by nothing in the CTRL group; the CTRL
  `.data` starts at `flipYMatrix` (`0x801116A0`).

`control.c` is now `0x800B845C-0x800B993C` (`CTRLGetScaleQuat` through `CTRLSetScale`), with
`.data 0x801116A0-0x80111700` and `.sdata2 0x803CCFD8-0x803CCFF8`; it has no `.bss`. The 16 functions
that have C are 100%; only `CTRLBlend` (the quaternion blend helper, which reads the `.sbss
0x803CC1E8` flag that `act.c`'s `ACTBuildMatrices` writes) is a stub. The new
`C3/control/frustum.c` (`.text 0x800B7D3C-0x800B845C`, `.data 0x80111670-0x801116A0`, `.bss
0x803CB1FC-0x803CB49C`, `.sdata2 0x803CCFC0-0x803CCFD8`) is a stub unit.

**Name is a proposal.** `setCullFrustum(slot, ...)` fills a frustum from seven floats and
`checkObjectVisibility(slot, corners, mtx)` tests eight corners against it, hence `frustum.c`. The
binary gives no file name. Link order puts the unit between `boneAnim.c` and `control.c`; if the SDK
list is case-insensitive alphabetical (as `act`, `actorAnim`, `animBank`, `animPipe`, `boneAnim`,
`control` are), the real name sorts in `bo...-co...`, so `frustum.c` is likely not it (`clip...`,
`cam...`, `collision...` would fit).

### DisplayObject and normalTable (`0x800B993C-0x800BCB44`)

`Unknown/DisplayObject.c` moved to `C3/geoPalette/DisplayObject.c` (the SDK keeps `displayObject.c`
in the geoPalette module, `libs/C3/include/C3/geoPalette.h`; the binary's file name, from the warning
`"Warning: DisplayObject.c: User TevMode %d not handled."`, is `DisplayObject.c`). Its split is unchanged
and it still builds with `mw_version="GC/2.6"`: a sweep over the range showed only `SetFog` and
`setShadowLightDir` (the latter in the shadow unit) change under `GC/1.3.2` (`SetFog` 100% -> 77%),
while `CTRLGetScaleQuat` in `control.c` needs `GC/1.3.2` (75% under 2.6). So the pipeline code is not one
compiler: `control.c` is 1.3.2 and `DisplayObject.c` is 2.6. The other pipeline units (act, anim, geo,
light) are insensitive to the version.

`C3/geoPalette/normalTable.c` is the data-only unit that follows it: `.data 0x80111750-0x80112338`
(the 0xBE8-byte table of 254 unit normals, which `DOVARender` hands to `GXSetArray`) and `.sdata
0x803CBB60-0x803CBB68` (`normalTableQuantizeInfo`, the byte `DOVARender` reads; dtk sizes it 8 because of
the 7 pad bytes). Both directly continue `DisplayObject.c`'s own `.data`/`.sdata`, and no text
function touches them except through `DOVARender`. It is `Matching` (data 99.7%: the 7 `.sdata` pad
bytes). The table has 254 entries; the SDK header declared 252.

### geoPalette, GQRSetup and light (`0x800BCB44-0x800BD478`)

| unit | `.text` | other sections | evidence |
|---|---|---|---|
| `C3/geoPalette/geoPalette.c` | `0x800BCB44-0x800BD1F0` | extab `0x80006B48-0x80006B68` | no data; SDK layout (`geoPalette.c` holds `GEOGetPalette` = `LoadGeoPalette` and its pointer-fixup helpers) and the neighbours: `DisplayObject.c` ends at `DOGet` (its string at `.rodata 0x800E7F8C` is 4-aligned directly after `DOVARender`'s, which a new unit could not do, see `DisplayObject.c` above) and `GQRSetup.c` starts at the first asm helper. `DOSetShadowStageCallback` (a setter for `DisplayObject.c`'s `.sbss 0x803CC20C` callback) sits at its end |
| `C3/skinning/GQRSetup.c` | `0x800BD1F0-0x800BD2B0` | - | SDK layout (`GQRSetup.c`, `libs/C3/include/C3/skinning.h`): `__MTGQR5/6/7` (asm) then `GQRSetup7/6/5`; the SDK's `GQRSetup0-4` were dead-stripped |
| `C3/light/light.c` | `0x800BD2B0-0x800BD478` | `.sbss 0x803CC220-0x803CC228`, `.sdata2 0x803CD058-0x803CD060` | `LITAlloc` pools `0.0f`/`1.0f` at `0x803CD058`, a pool that `DisplayObject.c` (`0x803CCFFC`, `0x803CD004`) and the next unit (`0x803CD060`, `0x803CD064`) repeat. The `.sbss` pair is the `LITGetAmbientOverride`/`LITSetAmbientOverride`/`fn_800BD2DC` ambient-colour override (the engine's addition in front of the SDK `LIT*` functions) |

`light.c` and `GQRSetup.c` link `Matching`. `LITXForm` was a stub; its body is the SDK one
(`CTRLBuildMatrix`, `PSMTXConcat` with parent and camera, `PSMTXMultVec`, `PSMTXInverse`,
`PSMTXTranspose`, `PSMTXMultVec`) and came out 100% first try. `ambientOverrideEnabled` and
`ambientOverrideColor` are now `static` definitions in the unit; the colour needs
`__attribute__((aligned(4)))` (the target keeps it in a 4-aligned word at `0x803CC224`) and must be
declared before the flag so the flag lands at `0x803CC220`. `geoPalette.c` is `NonMatching`
(`LoadGeoPalette` and `AdjustGPLDataPointers` are stubs; `fn_800BCDBC` has no C yet). Merging
`LoadGeoPalette` into the same unit as `convertGeometryAndSknHeader` let the stub inline into it
(`convertGeometryAndSknHeader` fell from 100% to 44%); the stub is marked `dont_inline`.

### Skinning: `SKNControl.c` and `SKNAsm.c` (`0x800BF074-0x800C0770`)

| unit | `.text` | other sections | evidence |
|---|---|---|---|
| `C3/skinning/SKNControl.c` | `0x800BF074-0x800BFE90` | `.bss 0x803CB6FC-0x803CB734`, extab `0x80006C20-0x80006C40` | `SKNInit`, `SKNIt` and `SKNItS16` are the only users of `SKAccBuffers` (`0x803CB6FC`, 0x28) and `SKBuffers` (`0x803CB724`, 0x10); `SKNLoadFile` calls `SKNInit`, and `SKNFlushByIndex1/2`/`SKNBzero32B` (`asm`) are `SKNIt`'s helpers. `libs/C3/include/C3/skinning.h` files `SKNIt`, `SKNInit` and `SKNBzero32B` under `SKNControl.c` |
| `C3/skinning/SKNAsm.c` | `0x800BFE90-0x800C0770` | - | the six vertex kernels `SKN1Vecs16Norms16`, `SKN2Vecs16Norms16NoTouch`, `SKNAccVecs16Norms16Iu16` and their second copies (`SKN1Vecs16Norms16GQR6`, `SKN2Vecs16Norms16NoTouchGQR6`, `SKNAccVecs16Norms16Iu162`). **Name and the boundary are proposals**: the kernels carry no data, and `asm` functions also sit inside `SKNControl.c` (`SKNFlushByIndex1/2`), so extab absence proves nothing. They come in X/Y pairs in the order 1V, 2V, Acc, while the two C drivers come Y, X (`SKNItS16` calls `GQRSetup6` and the `SKN1Vecs16Norms16GQR6`/`SKN2Vecs16Norms16NoTouchGQR6` copies, `SKNIt` calls `GQRSetup7` and the others), which looks like two different generators, so they were kept apart |

`convertTextureHeader` (`0x800C0770-0x800C07BC`), which used to be the tail of
`File_0x800bfe90.c`, is a C function (a header fixup loop with a 0x20 stride) that has nothing to do with
the kernels; it became `graphics/texture_header.c`. The merge sort `fn_800C07BC` after it
(`0x800C07BC-0x800C0A8C`) got its own unit, `system/merge_sort.c` (2026-12-11).

`SKNControl.c` is `NonMatching` (the two driver copies are stubs, now with the SDK's
`(sBone**, sHdr*)` signature); `SKNLoadFile`, the three flush/zero helpers and `SKNInit` are 100% but
four `Matching` units were absorbed. `SKNAsm.c` is six stubs.

### The game's sound wrapper: `sound/sound.c` (`0x800B07FC-0x800B0A14`)

`File_0x800b07fc` (`soundQuit`), `File_0x800b0834` (`initSound`, was a stub), the unowned `SndFreeNop`
(an empty function) and `File_0x800b0938` (`SndFree`, `SndAlloc`) are one unit; the binary names it:
`initSound` passes `"sound.c"` (`.sdata2 0x803CCF28`) to `OSPanic`.

- `.sdata2 0x803CCF18-0x803CCF30`: `soundQuit` and `initSound` each copy a two-pointer `SND_HOOKS`
  aggregate out of the pool (`{SndAlloc, SndFreeNop}` at `0x803CCF20`, `{SndAlloc, SndFree}` at
  `0x803CCF18`) and the file name string follows. The pool holds initSound's table *first* although
  `soundQuit` comes first in `.text`; building the unit with `-inline deferred` and defining the
  functions in reverse address order (helpers first, which is also what lets `initSound` use `SndAlloc`
  and `SndFree` without prototypes) reproduces that, the same way `control.c` is written. The two 4-byte
  labels `lbl_803CCF18`/`lbl_803CCF1C` were merged into one 8-byte local object.
- `.sdata 0x803CBB10` (pointer to the sound heap descriptors) is read by `initSound`, `SndFree` and
  `SndAlloc`; `.data 0x801112F0` is `initSound`'s default `sndInit` configuration (the `0x40, 0x30,
  0x10, 1` voice counts and an 8 MB ARAM size); `.rodata 0x800E7CB0-0x800E7D10` are the three panic
  messages (`0x800E7CB0` was unowned before).
- Boundaries: `makeLookAtMatrix` (`0x800B0724`) is a separate unit, since its `.sdata2` (`0x803CCF08-0x803CCF14`)
  ends with a 4-byte hole before this unit's 8-aligned pool, and the draw-list unit starts at
  `removeCurrentDrawingItem` (`0x800B0A14`), the first user of `.sbss 0x803CC1B0`.
- The heap descriptors (`musyxHeaps`, 0x18 bytes) cannot be claimed in `.bss`: the unowned `.bss`
  between `SIBios` and `aram_stack` is a single auto object, and splitting it for one unit makes
  dtk's link-order resolution cyclic (every unit between has its `.bss` elsewhere). The symbol stays
  `extern` in the unit.

The unit links as `Matching`. `initSound` was written from the asm (100% on the first structural
attempt after the register order of the parameter reuse): the default config is the `config == NULL`
fallback, `sndInit` takes the config fields in order, and the failure path is `OSPanic("sound.c", 278, ...)`.
`SndFreeNop` is the empty free hook that `soundQuit` installs. Two `Matching` units became one; linked
DOL units 265 -> 264.

### The sprite renderer: `graphics/sprt.c` (`0x800B0D28-0x800B2AC8`)

Six `Unknown` units and fifteen unowned functions (`setSpriteLayerSizes`, `setSpriteLayerMode`, `setSpriteAlphaTestDisabled`,
`clearSpriteLayerZ`, `fn_800B12DC`, `fn_800B1388`, `drawColoredSpriteFan`, `drawTexturedSpriteQuad`, `loadSpriteTexture`, `drawSpriteLayer`,
`fn_800B24D4`, `flushSpriteLayers`, `setSpriteTexCoordShift`, `setCurrentSpriteProjection`, `initSpriteSystem`) form one unit, again named by
its own `OSPanic` string: `DrawSprite` and `loadSpriteTexture` both pass `"sprt.c"` (`.sdata2 0x803CCF40`)
with the message `"SPRITE BUFFER OVERFLOW\n"` (`.rodata 0x800E7D10`).

- One `.sdata2` pool spans the whole range: `1.0f` (`0x803CCF30`, `clearSpriteLayerZ`), the int-to-float
  magic double (`0x803CCF38`, `setCurrentSpriteProjection`/`initSpriteSystem`), the file name, `0.0f` (`0x803CCF48`, shared by
  `DrawSprite` and `drawSpriteLayer`) and the unsigned magic double (`0x803CCF50`, `DrawSprite`/`loadSpriteTexture`).
  `drawSpriteLayer` and the functions after it share these with `DrawSprite`, so there is no unit boundary in
  `0x800B1500-0x800B2AC8`; the start is fixed from below by the draw-list unit's last function
  (`RunDrawScripts_with_stack_variables`, ends `0x800B0D28`) and `setSpriteLayerSizes`/`setSpriteLayerMode` (the
  per-slot setters for `.data 0x80111340` and `.sbss 0x803CC1D8`), which belong to the sprite arrays.
- `.sdata 0x803CBB18-0x803CBB48` (the sprite buffer pointers, `lbl_803CBB34` is read by nearly every
  function), `.sbss 0x803CC1C0-0x803CC1E8` and `.data 0x80111340-0x80111640` (the per-slot tables; their
  ends meet `act.c`'s `0x80111640`) are used by these functions only.
- The sprite buffers in `.bss` (`0x802FE8B8-0x803009F8`, and the common `0x803C8A24-0x803CB1FC`) were claimed
  later (see "the common `.bss` region").

The unit is `Matching` since 2026-12-21, built with `-inline deferred` and `-common on` (evidence in
[file_notes.md](file_notes.md)). It was `NonMatching` when it was merged: `AllocateSprite` and
`DrawSprite` were stubs and most of the gap functions had no C. Four
previously `Matching` units (`DrawNullSprite`, `renderSprite`, `DrawSprite_TexObj` and the three
`setTextRenderingMode` helpers) were absorbed; linked DOL units 264 -> 260. They were only `Matching`
because nothing else of the unit was in front of them; the pool evidence makes them part of it.
The draw-list functions before it (`0x800B0A14-0x800B0D28`) share `.data 0x80111300` and `.sbss
0x803CC1B0` among themselves but no pool with `sprt.c`, so they were left as they are.

### The shadow pass: `graphics/shadow_map.c` (`0x800BDE8C-0x800BF074`)

`File_0x800bea04` (`addShadowBoundsPoint`), `File_0x800beb3c`, `File_0x800bf008` (`loadShadowTlut`),
`File_0x800bf038` (`getShadowState` and the callback setters) and the unowned `setShadowDrawFlags`,
`fn_800BDEA0`, `drawModelShadow`, `drawActorTableShadows`, `fn_800BE09C`, `fn_800BE158`, `computeShadowBoundsFromFrustum` and
`initShadowMaps` are one unit: every one of them reads or writes the 0x50-byte `drawShadows` state
(`.bss 0x803009F8`) and the `.sdata2` pool `0x803CD068-0x803CD0E0` runs through `fn_800BDEA0`,
`fn_800BE09C`, `fn_800BE158`, `computeShadowBoundsFromFrustum`, `fn_800BEB3C` and `initShadowMaps` (`0.0f` at `0x803CD070` is
shared by five of them, `1.0f` at `0x803CD07C` by three). Its `1e8`/`-1e8` bounds, `0.0f` and `1.0f`
repeat the previous unit's pool (`0x803CD060`/`0x803CD064`), which is what fixes the boundary with
`model/actor_object.c`; the other end is `getShadowState` (`0x800BF068`), directly followed by
`SKNLoadFile`. Other data: `.rodata 0x800E8030-0x800E8060` (six floats read by `initShadowMaps`) and
`.sdata 0x803CBB68-0x803CBB70` (`fn_800BE158`).

The role (a shadow-map pass: `GXCopyTex`, `GXInitTexObjCI` with a TLUT, ortho/light matrices and the
min/max point accumulator `addShadowBoundsPoint`) is clear, the file name is not, so the unit keeps an
address name. `drawShadows` itself (`.bss`) stays unowned for the same reason as the sound heap.

`NonMatching`: eight functions (about 0x1600 bytes) have no C yet. Three `Matching` units were
absorbed (`addShadowBoundsPoint`, `loadShadowTlut`, the four `File_0x800bf038` helpers); `File_0x800beb3c` was
already `NonMatching` although all its functions are 100%. Linked DOL units 260 -> 257.

Not merged (considered): the actor-object unit `model/actor_object.c` (`0x800BD8C4-0x800BDE8C`,
`.rodata 0x800E7FC8`, `.data 0x80112380`, `.sdata2 0x803CD060`) keeps its split, and the three
functions in front of it (`fn_800BD478`, `fn_800BD548`, `fn_800BD670`, `0x800BD478-0x800BD8C4`, jump
tables `0x80112338` and `0x8011235C`) stay unowned: the tables are 4-aligned, so those two functions share a
unit, but nothing in the data says whether that unit is `model/actor_object.c`'s, `light.c`'s or its own, and
merging them would turn a `Matching` unit into a `NonMatching` one for a guess.

### Renames

Only placeholders whose function, signature and place in the module all agree with the SDK were renamed
(`config/GYQE01/symbols.txt` and every use; the demo configs are untouched):

| was | now | evidence |
|---|---|---|
| `fn_800B3A78` | `ACTRender` | collects a `va_list` (`stfd f1-f8` behind the `bne cr1`, `r3-r10` spilled) and forwards it to `DOVARender`/`DOVARenderSkin` after `SKNIt`; every caller passes `(actor, camera, numLights, extra args...)`, which is `ACTRender(Actor *actor, MtxPtr camera, u8 numLights, ...)` in `libs/C3/include/C3/actor.h` |
| `fn_800B4C04` | `ACTSetSpeed` | writes `ANIMPipe::speed` for every bone; its callers pass the literal `1.0f` or a field named `animSpeed`; in `actorAnim.c` the functions run `ACTSetAnimation`, `setActorAnimFrame` (= `ACTSetTime`), `fn_800B4C04`, `AnimateActorBones` (= `ACTTick`) in reverse address order, which is exactly the SDK's source order `ACTSetAnimation, ACTSetTime, ACTSetSpeed, ACTTick` with the engine's extras interleaved |

`setActorAnimFrame` and `AnimateActorBones` already carry descriptive names and were left alone. Their
callers needed `(Actor*)` casts at the eight `ACTSetSpeed` sites because `libs/C3/include/C3/actor.h` declares the SDK
prototype.

Named later (2026-12-22): `ACTBuildMatrices` (the SDK name; the engine added its bone blending), and
`ACTApplySkinning`, `ACTGetVisibility` and `DOSetEnvMapOffset`, which are our names in the SDK's style. `SKNItS16` is the second
`SKNIt` copy, used when the positions are not f32 (quantizeInfo is not `0x40`).

Candidates that were **not** renamed for lack of evidence: `LoadGeoPalette` (the SDK's
`GEOGetPalette` takes a name, this one takes the loaded file).

### Summary of the charPipeline pass (2026-10-12)

Main-DOL linked (`Matching`) units 280 -> 257, no function score fell (15 functions that were stubs
or had no C are now 100%: `initSound`, `SndFreeNop`, `LITXForm` and the small `act.c` and `sprt.c` gap
functions; `checkObjectVisibility` rose from 0.5% to 0.7% with its real prototype). Old unit -> new unit:

| new unit | status | replaces |
|---|---|---|
| `C3/texPalette/texPalette.c`, `C3/structures/List.c`, `dolphinString.c`, `Tree.c` | all `Matching` | `File_0x80091450` |
| `sound/sound.c` | `Matching` | `File_0x800b07fc`, `0834`, `0938`, `SndFreeNop` |
| `graphics/sprt.c` | `Matching` | `File_0x800b0d68`, `12a4`, `1314`, `1350`, `1500`, `2160` + 15 gap functions |
| `C3/actor/act.c` | `Matching` | `File_0x800b2ac8`, `2b4c`, `2b74`, `2c44`, `2cbc`, `34b4`, `37a4`, `4048`, `4084`, `43a0`, `472c`, `4908` (first part) + gaps |
| `C3/actor/actorAnim.c` | `Matching` | `File_0x800b4908` (second part) |
| `C3/anim/animBank.c` | `Matching` | `File_0x800b4e9c`, `4f9c`, `4fec`, `508c` |
| `C3/anim/animPipe.c` | `Matching` | `File_0x800b516c`, `560c`, `5da8`, `63dc`, `6e0c`, `71c0`, `7718`, `79a0` |
| `C3/actor/boneAnim.c` | `Matching` | `File_0x800b79d0` |
| `C3/control/frustum.c` | `Matching` | first 0x720 bytes of `C3/control/control.c` |
| `C3/control/control.c` | `NonMatching` | (shrunk to `0x800B845C-0x800B993C`) |
| `C3/geoPalette/DisplayObject.c`, `normalTable.c` | `Matching` | `Unknown/DisplayObject.c` (moved), new data-only unit |
| `C3/geoPalette/geoPalette.c` | `NonMatching` | `File_0x800bcb44`, `bcd60`, `bce38`, `bcef8`, `bd190` (first part) + gap |
| `C3/skinning/GQRSetup.c` | `Matching` | `File_0x800bd190` (second part), `bd208`, `bd240`, `bd278` |
| `C3/light/light.c` | `Matching` | `File_0x800bd2b0`, `bd300`, `bd3a0`, `bd3cc`, `bd3ec` |
| `graphics/shadow_map.c` | `NonMatching` | `File_0x800bea04`, `beb3c`, `bf008`, `bf038` + 8 gap functions |
| `C3/skinning/SKNControl.c`, `SKNAsm.c` | `NonMatching` | `File_0x800bf074`, `bf1a4`, `bf204`, `bf2a8`, `bf89c`, `bfe90` |
| `graphics/texture_header.c` | `NonMatching` | tail of `File_0x800bfe90` |

`Matching` units that became part of a `NonMatching` unit: `ProcessActorBonesForShadows`,
`ACTSetBlendStep`, `ACTSetBoneBlendFlags`, `ACTSetMirrorBoneMap`, `ACTAppendToDrawList`, `ACTSort`, `ACTCreateWithID` (act.c); `ANIMBind`
(animPipe.c); `convertGeometryAndSknHeader`, `AdjustGEOPalettePointers`, `UpdateTexturePalettePointers`
with `DOSetShadowStageCallback` (geoPalette.c); `SKNLoadFile`, the flush/zero helpers, `SKNInit` (SKNControl.c);
`DrawNullSprite`, `renderSprite`, `DrawSprite_TexObj`, `setTextRenderingMode` with its two helpers
(sprt.c); `addShadowBoundsPoint`, `loadShadowTlut`, the `File_0x800bf038` helpers (`graphics/shadow_map.c`).

Left in `Unknown/` on purpose:

- `graphics/look_at` (`makeLookAtMatrix`): its own unit by the `.sdata2` hole at `0x803CCF14`; game math,
  not charPipeline.
- `system/scene_task_list` + `system/scene_task_run` (draw list, `0x800B0A14-0x800B0D28`): the boundaries on both
  sides are fixed (sound unit before, sprite unit after) but nothing says whether the seven functions are
  one unit or two (they share `.data 0x80111300` and `.sbss 0x803CC1B0`, which are globals, not pooled
  literals); merging would also cost a `Matching` unit.
- `model/actor_object` and the unowned `0x800BD478-0x800BD8C4` (the actor-object functions): see the shadow
  section above.
- `graphics/texture_header` (`convertTextureHeader`) and the merge sort `fn_800C07BC` (`0x800C07BC-0x800C0A8C`,
  unowned): no data, and nothing ties them to a neighbour.

Open questions: who defines `.sbss 0x803CC1E8` (written by `act.c`, read by `control.c`); the real file
name of the frustum unit and of the six skinning kernels; whether the draw-list functions are one unit; whether
`0x800BD478-0x800BD8C4` belongs to `model/actor_object.c`; the `.bss` of the sound heap, sprite buffers and
`drawShadows` (low `.bss`, unowned auto object) would need the whole auto object split before any
unit can claim it.

## Main DOL: Unknown units merged on linker evidence (2026-10-14)

Same method as the Challenge and charPipeline passes above: the main DOL has no
`repHeaderData` signature, so a unit boundary can only be proved wrong when two
`Unknown/` units (or an unowned gap function) share something a single
translation unit would own: a `.sdata2` literal pool (MWCC pools a literal once
per unit, so one pool with no repeated values is one unit), a string whose
`__FILE__`-style name matches, a `.data` run with 4-aligned object starts, or a
jump table that is not 8-aligned. The unowned gap functions between the units
are part of the unit by the same argument. Gap functions have no C yet; the
merged units are `NonMatching` and link from the original asm, so only the
functions that already had C are scored.

### `model/objinit.c` (`0x80022DAC-0x80023AA4`)

| section | range | was |
|---|---|---|
| `.text` | `0x80022DAC-0x80023AA4` | `File_0x80022dac` (`f_InitBone`), gap `f_InitDisplayObj`, `File_0x800232e0` (`f_InitActorWithLayout`), `File_0x8002360c` (`BuildBoneSkinOrientationMatrix`), gap `initHandItemActorEntry`, `File_0x8002399c` (`initCharacterActorEntry`) |
| `extab` / `extabindex` | `0x80005B08-0x80005B38` / `0x800073EC-0x80007434` | the four units' entries plus the two gap functions' |
| `.rodata` | `0x800E6698-0x800E6708` | unowned (`lbl_800E6698`, 0x70 bytes) |
| `.sdata2` | `0x803CC560-0x803CC568` | unowned (`0.0f`, `1.0f`) |

Evidence:

- **The binary names the unit.** `lbl_800E6698` is a string pool that holds
  `"objinit.c"` at `+0x3C` between its two panic messages ("Display object id %d
  is greater than number of objects %d" and "Incorrect number of bones in
  actor"), and both `f_InitBone` and `f_InitActorWithLayout` read it.
- **One `.sdata2` pool.** `f_InitBone`, `f_InitActorWithLayout`,
  `initHandItemActorEntry` and `initCharacterActorEntry` read only
  `0x803CC560`/`0x803CC564`, with no repeated value. The next unit
  (`model/character_lighting`, `0x803CC568`) repeats `0.0f`, so the pool ends here.
- **Boundaries.** `model/actor_array` (`initActorArray`, `Matching`) is not
  part of it: it has no constants of its own, and the unowned gap function
  `fn_80023AA4` between them is left alone. `model/character_lighting` has its own
  pool and `.rodata`.

`.sbss 0x803CBC58`/`actorSize (0x803CBC5C)` is read by both `initHandItemActorEntry`/
`initCharacterActorEntry` and `initActorArray` (`Matching`, outside the
unit), so no `.sbss` is claimed. The `f_InitActorWithLayout` stub is wrapped in
`#pragma dont_inline`: the old one-function unit saw it as an external call, and
a visible `return NULL` body would be inlined into
`initCharacterActorEntry`.

Four `NonMatching` units became one; no function score changed
(`initCharacterActorEntry` stays 100%). Linked DOL units 260 -> 260.

### `effects/particle_effects.c` (`0x800263FC-0x80034BCC`)

Six `Unknown/` units (`File_0x800263fc`, `33794`, `33f64`, `34220`, `3452c`,
`348c8`) and 57 unowned functions between them form one unit. The name is a
proposal: the range holds `allocParticleEffect`, `setParticleXform`,
`spawnDaisyStarEffect`, `spawnPeachStarEffect`, `setDaisyStarEffectTarget` and
`setPeachStarEffectTarget`, plus the minigame setup helpers
(`resetParticleSystem`, `updateAndDrawParticles`, `initParticleSystem`)
that sit at its end; the binary carries no file name for it.

| section | range | was |
|---|---|---|
| `.text` | `0x800263FC-0x80034BCC` | the six units and the gaps `0x80026998-0x80033794` (51 functions), `0x80033B58-0x80033F64` (`loadParticleTexture`, `drawParticleQuad`), `0x8003403C-0x80034220` (`setParticleQuadSize`, `fn_800340F4`, `fn_80034120`, `setParticleViewMtx`) |
| `extab` / `extabindex` | `0x80005BC8-0x80005D98` / `0x8000750C-0x800077C4` | the entries of every function in the range (the small leaf functions have none) |
| `.rodata` | `0x800E6778-0x800E68A8` | unowned: eleven float vectors and the `"...particle err."` string |
| `.data` | `0x800F7840-0x800F78E0` | unowned (`particleWhiteTexture`, `7860`, `787C`, `78C0`) |
| `.sdata` | `0x803CB7F8-0x803CB810` | unowned (six 4-byte constants read by `updateAndDrawBouncingParticles`, `initParticleBurst`, `initParticleRing`, `initAlignedParticleBurst`, `updateAndDrawDaisyStarEffect`, `initBallTrailParticles`) |
| `.sbss` | `0x803CBC70-0x803CBC90` | unowned (`fireworkLightTask-activeParticleGroups`) |
| `.sdata2` | `0x803CC5F0-0x803CC6E8` | unowned (50 literals) |

The list head at `0x803CBC84` holds two pointers. The initialization stores
clear offsets 0 and 4. The list traversal reads the second pointer.
The last four bytes before `uiContainerLoadStep` at `0x803CBC90` align the next
section. An eight-byte symbol matches the .sbss object and preserves all
addresses in a test link. The section boundaries stay the same.

Evidence:

- **One `.sdata2` pool, no duplicates.** `0x803CC5F0-0x803CC6E8` is read by
  functions from `updateAndDrawSparkParticles` to `initParticleSystem`
  and holds each value once (`0.5f` at `0x803CC5F0`, `0.0f` at `0x803CC5F4`,
  the two magic doubles, ..., `pi`, `1025.0`). The pool before it
  (`0x803CC5D8-0x803CC5F0`, `fn_80026134`) already holds `0.0f` and `0.5f`, and
  the one after it (`0x803CC6E8`, `allocateGraphicsSlot`) starts with `0.0f`
  again, so a boundary lies on each side and none inside.
- **`.rodata` runs in reverse function order.** `lbl_800E6778` is read by
  `randomDirectionInRange`, `lbl_800E6784` by `updateAndDrawBouncingParticles`, ... `lbl_800E685C` by
  `updateAndDrawChargeParticles` and the string at `0x800E688C` by
  `updateAndDrawSparkParticles` (first function of the unit) and its later users
  `updateAndDrawWaterSplash`, `updateAndDrawBurstParticles` and `sortParticleList`; each function's vector was
  emitted when the function was compiled and the objects are laid out last to
  first, which only one unit produces. The range ends with the 8-alignment pad
  after the 0x15-byte string.
- **`.sbss 0x803CBC70-0x803CBC90`** (`particleNodeFreeList`, `particleGroupFreeList`,
  `activeParticleGroups` are read by dozens of functions across the range, including
  four of the six former units, `particleResetPending`/`7C` by the three minigame helpers).
- **`.data` and `.sdata`** objects are read by gap functions of this range
  only (`particleQuadTexCoords` by `updateAndDrawSparkParticles` and five gap functions,
  `flareParams` by `spawnFlareBurst/284/4EC`, `particleWhiteTexture` by
  `updateAndDrawParticles`).

The unit is compiled with `-cpp_exceptions on`: `setParticleXform` (the only
function with C beyond stubs, 100%) needed it, and a unit has one flag set. 58 of the
69 functions have an `extabindex` entry, the others are small and sit between
functions that do. All six former units were
`NonMatching`; `setParticleXform` stays 100%, nothing else changed. The 21 files
that include the old headers now include `effects/particle_effects.h`.
Linked DOL units 260 -> 260 (the merged unit is `NonMatching`, like all of its parts).

### `graphics/graphic.c` (`0x800A7C08-0x800A84C4`)

| section | range | was |
|---|---|---|
| `.text` | `0x800A7C08-0x800A84C4` | `File_0x800a7c08` (`someGFXRenderingFn`), gap `fn_800A7D4C`, `fn_800A7D7C`, `fn_800A7DB0`, `setNtsc480iMode`, `applyRenderMode`, `File_0x800a80e8` (`initRenderMode`) |
| `extab` / `extabindex` | `0x80006698-0x800066C0` / `0x80008544-0x80008580` | the two units' entries plus the gap functions' |
| `.rodata` | `0x800E77C8-0x800E7800` | unowned (`"graphic.c"` and the `"sNp_InitRenderMode: invalid TV format"` message) |
| `.sdata` | `0x803CBAD0-0x803CBAD8` | unowned (read by `initRenderMode` only) |
| `.sdata2` | `0x803CCED0-0x803CCEE0` | unowned |

Evidence:

- **The binary names the unit.** `lbl_800E77C8` is the string `"graphic.c"`,
  read by `initRenderMode`, directly followed by its panic message.
- **One `.sdata2` pool** (`0x803CCED0` the int-to-float magic double,
  `0x803CCED8` `0.0f`, `0x803CCEDC` `1.0f`) is read by `someGFXRenderingFn`,
  `setNtsc480iMode`, `applyRenderMode` and `initRenderMode`, so the unowned functions
  between the two units belong to it. The pool ends 8-aligned where `mcard.c`'s
  `"mcard.c"` string starts (`0x803CCEE0`).
- **Not included:** `fn_800A7AD8` reads `0x803CCEC8` (its own `0.0f`, a different
  pool, with `.data 0x8010F460`), so the unit starts at `someGFXRenderingFn`.
  `fn_800A7BAC` (before) and `fn_800A84C4` (after) read only the shared `.bss`
  object `0x803C7420` and carry no constants; they were left unowned.

The unit is compiled with `-cpp_exceptions on` (what `File_0x800a7c08` used; the
stub `initRenderMode` is flag-independent). Two `NonMatching` units became one; no
score changed. Linked DOL units 260 -> 260.

### `file/dvdsys.c` (`0x800A6900-0x800A750C`, core only)

| section | range | was |
|---|---|---|
| `.text` | `0x800A6900-0x800A750C` | `File_0x800a6900` (`manageFileReadingProcess`), gaps `cancelDiskStream`, `consumeDiskStream`, `startDiskStream`, `diskStreamReadCallback`, `File_0x800a70dc` (`ARAMTransfer`) |
| `extab` / `extabindex` | `0x80006618-0x80006648` / `0x80008484-0x800084CC` | the two units' entries plus the gap functions' |
| `.rodata` | `0x800E7730-0x800E77C8` | unowned (`lbl_800E7730`, 0x98 bytes) |

Evidence:

- **The binary names the unit.** `lbl_800E7730` is one string pool holding
  `"Decode Error Retry : EntryNo%d %x Err:%d"`, `"dvdsys.c"` and the two Shift-JIS
  ARAM address messages. Both `manageFileReadingProcess` and `ARAMTransfer`
  read the pool, so one unit owns it.
- **Shared `.bss`:** both functions and all four gap functions between them use
  `g_DiskLoader` (0x708 bytes; unowned like the other big `.bss` objects).

Not included (suggestive only): `file/convert_path`, `7568`, `75ec` and `7670`
(`Matching`) also touch `g_DiskLoader`, but share no pool with the core, so
they stay separate units, as does the one-function gap `fn_800A750C`. The merge
costs no `Matching` unit. Compile flag `-cpp_exceptions on` was taken from the
former units' extab (both have entries; both were stubs). Linked DOL units
260 -> 260. The 19 files that include the old headers now include
`file/dvdsys.h`.

### `movie/movie.c` (`0x800AD070-0x800B0724`)

The widest range the evidence supports; `makeLookAtMatrix` (`graphics/look_at`,
`Matching`) starts the next unit and `system/memory_stack` (`0x800ACF14-0x800AD070`,
98%) the previous one, so no `Matching` unit is absorbed.

| section | range | was |
|---|---|---|
| `.text` | `0x800AD070-0x800B0724` | `File_0x800adf60` (`YUV2RGB`), `File_0x800ae298` (`YUV2RGB_`), `File_0x800aeb18` (`MovStreamThread`), `File_0x800aed34` (`MovDecodeThread`) and 32 unowned functions (`movie_update` ... `fn_800B05E4`) |
| `extab` / `extabindex` | `0x80006808-0x800068E8` / `0x8000876C-0x800088BC` | entries of the functions that have one (28 of 36) |
| `.rodata` | `0x800E7B50-0x800E7CB0` | unowned: the two `"YUV->RGB Conv ... Addr"` strings and the 0x118-byte `lbl_800E7B98` |
| `.data` | `0x801101C0-0x801112F0` | unowned: `movieVolumeCurve` (0x100), `yuvToRgbTable` (0x1000), `movieQuadDisplayList`, `movieDrawCallbacks` |
| `.sdata` | `0x803CBAD8-0x803CBB10` | unowned: nine small tables (`yuv2rgbConverters`, `movieTexFormats`...`movieQuadVerts`) |
| `.sbss` | `0x803CC170-0x803CC1B0` | unowned: the movie state (`currentMovie`...`movieStreamFileSize`) |
| `.sdata2` | `0x803CCEE8-0x803CCF08` | unowned: the YUV constants and the `"movie.c"` string |

Evidence:

- **The binary names the unit.** `"movie.c"` (`.sdata2 0x803CCF00`) is read by
  `movie_controlThread`, `MovStreamThread` and `MovDecodeThread`, i.e. by gap and `Unknown` code
  alike.
- **One error-string pool.** The two YUV strings at `0x800E7B50`/`0x800E7B74`
  are shared by `YUV2RGB`, `YUV2RGB_` and `MovStreamThread`; `lbl_800E7B98` is
  read by `movie_controlThread` and `MovDecodeThread`. The three objects end exactly at
  `sound.c`'s `.rodata` (`0x800E7CB0`) and start where `mcard.c`'s ends (`0x800E7B50`).
- **`.data` in reverse code order**: `movieDrawCallbacks` (`movie_update`), `movieQuadDisplayList`
  (`movie_draw`), `yuvToRgbTable` (`YUV2RGB_`), `movieVolumeCurve` (`movie_audioDMACallback`),
  contiguous from `mcard.c`'s last jump table to `sound.c`'s `.data` (`0x801112F0`).
- **`.sbss 0x803CC170-0x803CC1B0`** is the shared movie state:
  `currentMovie` is read by `movie_update`, `movie_isStopped`, `movie_stop`,
  `MovDecodeThread`..., `movieStreamFileSize` by `movie_open`, `movie_read` and the last
  gap functions up to `fn_800B05E4`. It starts where `mcard.c`'s ends and the
  draw-list unit (`system/scene_task_list`, `0x803CC1B0`) takes over.
- **`.sdata` / `.sdata2` pools** are contiguous between the neighbours:
  `.sdata` from `graphic.c`'s end (`0x803CBAD8`) to `sound.c` (`0x803CBB10`),
  `.sdata2` from `mcard.c`'s `"mcard.c"` (`0x803CCEE0`) to `makeLookAtMatrix`'s pool.

Compile flag `-cpp_exceptions on` was taken from the extab entries (the four
former units were stubs). Linked DOL units 260 -> 260.

### `team_management/team_management_screens.c` (`0x80059458-0x80061B9C`)

The team-management / batting-order / fielding-alignment screens. The name is a
proposal (from `battingOrderProcessInputs`, `teamManagementGraphics_*` and
`teamManagementGraphics_challengeInfo`); the binary carries no file name.

| section | range | was |
|---|---|---|
| `.text` | `0x80059458-0x80061B9C` | `File_0x80059b38` (`starMissionMenu_open`), `5a350` (`battingOrderProcessInputs`), `5af68` / `5bf40` (`teamManagementGraphics_fieldingAlignmentScreen` / `Info`), `5b298` / `5c2b0` (`..._battingOrderScreen` / `Info`), `5bb5c` (`teamManagementGraphics_challengeInfo`), `60184` (`teamManagementGraphics_steadyState`) and 13 unowned functions (`zMenu_setAbilityIcons`, `starMissionMenu_moveCursor`, `teamManagement_startEnterRosterInGame`, `teamManagement_startExit` ... `teamManagement_startLoad`) |
| `extab` / `extabindex` | `0x800062D8-0x80006380` / `0x80007FA4-0x800080A0` | all 21 functions have an entry |
| `.data` | `0x80108AA8-0x80108B18` | unowned: `jumptable_80108AA8` (0x34) and `jumptable_80108ADC` (0x3C) |

Evidence:

- **Two jump tables, one unit.** `jumptable_80108AA8` (0x34 bytes) is read by the
  unowned `zMenu_setAbilityIcons`; the very next object, `jumptable_80108ADC`, starts at the
  non-8-aligned `0x80108ADC` and is read by `teamManagementGraphics_steadyState`
  (`File_0x80060184`). Objects only start 4-aligned inside a unit, never at a
  unit's first `.data` byte (MWCC 8-aligns every unit's `.data`), so both
  functions lie in one unit and so does everything between them: the seven
  `Unknown/` units `59b38`-`5c2b0` and the gap functions around them. The
  table run ends where `menuVoiceVolumes` (`playPlayerSelectedSound`, `Matching`
  `File_0x800628d4`) begins.
- **Not in the unit:** the `.text` before `zMenu_setAbilityIcons` (`zMenuLoadMainPageInGame`,
  `zMenuLoadStarMovesPage`, `zMenuLoadMainPage`) and `team_management/star_menu` (`Matching`) have no
  evidence tying them in, and `team_management/team_management_load` (`0x80061B9C`, next) starts the
  following unit.

The task description gave the range as ending at `0x80060184`; since
`jumptable_80108ADC` belongs to `File_0x80060184`, that whole function
(`0x1A18` bytes) is part of the unit and the end is `0x80061B9C`. No `Matching`
unit is absorbed; all eight former units were `NonMatching` stubs. The unit
uses `-cpp_exceptions on` (all 21 functions have extab entries). Linked DOL
units 260 -> 260.

### The text engine is one unit: `text/text.c` (`0x8000F150-0x80010F2C`)

`File_0x8000f48c`, `text_channel`, `text_width`, `text_block`, `text_alloc`,
`sprite_draw` and `text_draw` were cut as separate units, each starting at its
first named function; the five unowned functions in front of them (`drawDiscErrorScreen`,
`fn_8000F3E8`, `fn_8000F4B8`, `updateTextBlockFromRecord`, `detachSceneText`) have no `.data`
of their own to go by. The linker evidence says they are one translation unit
(`text_draw_conditional` and `text_init` are not part of it, see below).

| section | range | was |
|---|---|---|
| `.text` | `0x8000F150-0x80010F2C` | the seven units and the five gap functions |
| `extab` / `extabindex` | `0x800056D8-0x80005720` / `0x80006DA4-0x80006E10` | the entries of the units plus the gap functions' |
| `.data` | `0x800EE6A0-0x800EE800` | `text_draw.c` had `0x800EE6D4-0x800EE800`; `jumptable_800EE6A0` (0x34 bytes, `fn_8000F3E8`) was unowned |
| `.sdata` | `0x803CB760-0x803CB790` | unowned (`discErrorScreens`, `discErrorVertexColor`/`784`/`788`, read by `fn_8000F3E8` and `drawDiscErrorScreen` only) |
| `.sbss` | `0x803CBBE8-0x803CBBF0` | unowned (`discErrorTexturePalette`) |
| `.sdata2` | `0x803CC490-0x803CC4B8` | unowned (seven literals) |

Evidence:

- **One `.sdata2` pool.** `drawDiscErrorScreen` reads `0x803CC490-0x803CC4A0` (`0.0f`,
  the constants `448.0f`, `640.0f`, `2.0f`, and the int-to-float magic double at
  `0x803CC4A0`) and `drawTransformedSprite` reads `0x803CC490` (`0.0f`),
  `0x803CC4A0` (the same double), `0x803CC4A8` (`1.0f`) and `0x803CC4B0` (the
  unsigned magic double). Each value appears once, so the gap function and the
  sprite function were compiled in the same unit. The pool ends at
  `0x803CC4B8`, where the next pool starts with `0.0f` again (`billboardModelBone`), and
  begins after a pool (`0x803CC458-0x803CC490`, `drawUIKeyframeElement` and its
  neighbours) that already holds `0.0f` (`0x803CC47C`): a boundary on each side.
- **Jump tables.** `jumptable_800EE6A0` (`fn_8000F3E8`) is directly followed by
  `jumptable_800EE6D4` (`DrawText`). The second starts at a 4-aligned, non-8-aligned
  address, which no unit's first `.data` byte can be, so the old `text_draw.c`
  `.data` start was impossible: `fn_8000F3E8` and `DrawText` are one unit and
  so is everything in between.
- **`.sbss`.** `discErrorTexturePalette` (the texture-header pointer) is written by
  `initDiscErrorTexture` and read by `drawDiscErrorScreen`.

Left out on purpose: `text_draw_conditional` (`drawTextGroup`) and
`text_init` (`initTextRendering`) are `Matching`, share no pool with the engine and
only touch `screenTextArray`; `fn_80011000`/`fn_80011140` next to them likewise.

Cost: `File_0x8000f48c`, `text_channel`, `text_block` and `text_alloc` were
`Matching`, so linked DOL units 260 -> 256 (the merged unit is `NonMatching`: `calculateTextBlockWidth`
93.3%, `drawTransformedSprite` 99.4%, `DrawText` 88.2%, five gap functions have no C).
Every function that had C keeps exactly its old score, including the nine at 100%.

Source notes: sources are in address order (the unit's literal pool is in ascending order).
The units differed in flags: `text_block.c` was built without `-cpp_exceptions on` and
the other six with it; the merged unit uses `-cpp_exceptions on`, and the six
`text_block` functions, which are frameless leaves, still compile to the same bytes (no
extab entries, 100%). `text_width.c` and `text_draw.c` declared `altFontWidths` with different types
(`u8[][4]` and `FontMetricsTables`); the merged file uses the struct, and
`calculateTextBlockWidth` reads `altFontWidths.altWidths[(u16)glyph][style]`, which
generates the same code. `initDiscErrorTexture` no longer includes
`C3/skinning/SKNAsm.h`, which redeclared `LCStoreBlocks` against `OSCache.h` in the merged
translation unit and was not needed. The seven headers became `include/main/text/text.h`
(37 files include it).

## Main DOL: units merged on shared literal pools (2026-11-20)

A union-find over every main-DOL function's `@sda21`/`@ha`/`@l` references to
`.sdata2` and `.rodata` symbols (functions joined when they read the same
address) gave sixteen groups that touch unsplit (`auto_*`) code. MWCC pools a
TU's float literals once, in first-use order, and the linker never merges two
TUs' pools, so two functions that read the same anonymous literal were compiled
together. Each shared symbol below was checked to be an anonymous literal (an
`lbl_` float/double, a magic int-to-float double, or a `__FILE__`/message string
read by `OSPanic`-style calls) rather than a named table, and each pool was
checked for repeated values: a repeated `0.0f` or `1.0f` means a second pool, so
the pool boundaries are where a value comes back. The other sections were then
checked for TU order (each unit's `.rodata`/`.data`/`.sdata`/`.sbss`/`.bss` must
sit between its neighbours' and start 8-aligned) and for jump tables that start
4-aligned (never a unit's first `.data` byte).

As in the 2026-10-14 pass, gap functions keep no C: a merged unit is
`NonMatching` unless all its parts were `Matching`, and links from the original
asm. Merged sources keep their functions in address order. Unless noted, every
function that had C keeps its score.

### `ui/ui_keyframe.c` (`0x8000A0AC-0x8000B9C8`)

| section | range | was |
|---|---|---|
| `.text` | `0x8000A0AC-0x8000B9C8` | `File_0x8000a1e8` (`interpolatePointsBezier_Vec2s`) and the unowned `fn_8000A0AC`, `fn_8000A3EC`, `fn_8000AF1C` |
| `extab` / `extabindex` | `0x80005640-0x80005660` / `0x80006CC0-0x80006CF0` | the four functions' entries |
| `.sdata2` | `0x803CC420-0x803CC458` | unowned |

- **One pool.** The int-to-float magic double at `0x803CC420` is read by all four
  functions; `fn_8000A3EC` and `fn_8000AF1C` also share `1.0f`, `0.0f`, `1/1024`,
  `4096.0f` and the unsigned magic double. The pool (`magic, 1, 0, 1/1024, 4096,
  2pi, umagic, 360, 0.5, pi/2, pi/180`) holds no value twice.
- **Boundaries.** The pool before it (`0x803CC400-0x803CC420`,
  `ui/bezier`'s `computeBezierControlPoints`/`BezierInterpolate`) already
  holds `1.0f` (`0x803CC418`), and the next one starts with `1.0f` again
  (`0x803CC458`), so `ui/bezier` is its own TU and the unit ends with the
  pool. `fn_8000B9C8` (a frameless pointer-fixup leaf, no constants, no extab,
  called from `registerUIContainer` and `loadUIContainer`) is left unowned.

The file is renamed to its new start address (`File_0x8000a1e8.c/.h` ->
`ui/ui_keyframe.c/.h`). Units 1030 -> 1028 in the report.

### `ui/ui_draw.c` (`0x8000BA3C-0x8000F150`)

| section | range | was |
|---|---|---|
| `.text` | `0x8000BA3C-0x8000F150` | `ui/ui_draw` (`runUIElementAttachCallbacks`), `c194` (`drawUIKeyframeElement`), `d164` (`drawUIAnimElement`), `d838` (`drawUIElement`, `Matching`), `e900` (`SetSpriteRect`), `ef1c` (`AddVec2iToQuad`) and nine unowned functions (`setUIPartField`, `getUIPartRecord`, `drawUIRing`, `drawUIAnimRing`, `drawUIDisc`, `drawUIAnimDisc`, `fn_8000E764`, `buildUIAnimQuad`, `buildUIAnimSprite`) |
| `extab` / `extabindex` | `0x80005660-0x800056D8` / `0x80006CF0-0x80006DA4` | all 15 functions have an entry |
| `.rodata` | `0x800E65D0-0x800E6600` | unowned (`zeroMtx`, a 0x30-byte matrix read by `drawUIKeyframeElement`) |
| `.sbss` | `0x803CBBD8-0x803CBBDC` | unowned (`uiSpriteTexture`, read by `drawUIKeyframeElement`, `drawUIAnimElement`, `SetSpriteRect`, `buildUIAnimSprite` only) |
| `.sdata2` | `0x803CC458-0x803CC490` | unowned |

- **One pool, read across the whole range.** `0x803CC458-0x803CC490` holds
  `1, magic, umagic, 1280, 1/1280, -1, 0, 256, 128, 2pi/65536` once each.
  `IntToDouble` (`0x803CC460`) is the pool's int-to-float double that someone
  named; it is read only by functions of this range. Sharers:
  `runUIElementAttachCallbacks`, `drawUIKeyframeElement`, `drawUIAnimElement`,
  `drawUIRing`...`buildUIAnimQuad`, `SetSpriteRect`, `buildUIAnimSprite` and
  `AddVec2iToQuad` (the last function before `text.c`).
- **The functions in between** (`setUIPartField`, `getUIPartRecord`, `drawUIElement`,
  `fn_8000E764`) read no constants; they sit between pool users, so the
  contiguous unit includes them. `drawUIElement` was `Matching` and stays 100%.
- **Order.** `.rodata 0x800E65D0` sits between `handleLoadingProcess`'s strings
  and the next unit's `yScale15Over14Mtx`; `.sbss 0x803CBBD8` precedes `text.c`'s
  `0x803CBBE8`; the pool runs from the previous unit's pool to `text.c`'s
  (`0x803CC490`). `.bss uiSprite` (the UI sprite buffer) is shared with
  `ui/bezier` and later code and is not claimed.

Source notes: the six files declared the sprite buffer `uiSprite` as
`u8[]`, `HUDSprite` and `SpriteRectBuf`; the merged file declares `u8[]` and
casts where a struct view is used. `fn_8000A0AC`/`fn_8000A3EC` had two
prototypes (`Vec*` / `f32*` context); the merged one takes `void*`.
`drawUIAnimElement` called `DrawSprite_TexObj` with two arguments through
a private prototype while `sprt.h` declares three; the call now goes through a
cast function pointer, which emits the same `bl`. `drawUIKeyframeElement` rose
39.68% -> 41.52% (the struct accesses through the cast compile closer to the
target); nothing dropped. The six headers became `ui/ui_draw.h`.
One `Matching` unit (`File_0x8000d838`) is absorbed. Units 1028 -> 1015.

### `model/morph_tracks.c` (`0x80024D2C-0x80026134`)

| section | range | was |
|---|---|---|
| `.text` | `0x80024D2C-0x80026134` | the unowned `getHandTrackFlags`, `advanceMorphTrack`, `applyMorphTrack`, then `File_0x80025c58` (`bindMorphTracksToActor`, `Matching`) and `File_0x80025ddc` (`relocateMorphFile`, `selectMorphTrack`, `bindMorphFile`, `fn_80026130`) |
| `extab` / `extabindex` | `0x80005BA0-0x80005BC0` / `0x800074D0-0x80007500` | the four functions that have an entry (`File_0x80025ddc`'s are frameless) |
| `.sdata` | `0x803CB7F0-0x803CB7F8` | unowned (read by `selectMorphTrack`/`bindMorphFile` only) |
| `.sbss` | `0x803CBC68-0x803CBC70` | unowned (`applyMorphTrack`) |
| `.sdata2` | `0x803CC5A8-0x803CC5D8` | unowned |

- **One pool.** `0x803CC5A8-0x803CC5D8` (`umagic, 0, 1, 100, 2^24, 65536, magic,
  0.5`) holds each value once. `0.0f` (`0x803CC5B0`) is read by `advanceMorphTrack`,
  `applyMorphTrack`, `selectMorphTrack` and `bindMorphFile`; the unsigned magic double by
  the three gap functions. `sub.c`'s pool ends at `0x803CC5A8` (it already has
  `0.0f`/`1.0f`), and `fn_80026134`'s pool starts with `0.0f` at `0x803CC5D8`,
  so `fn_80026134` (with `.rodata 0x800E6768`) is the next TU and stays unowned.
- `bindMorphTracksToActor` reads no constants but sits between pool users.
- **Order.** `.sdata`/`.sbss` sit between `sub.c`/objinit's objects and
  `particle_effects.c`'s (`0x803CB7F8`, `0x803CBC70`).

`File_0x80025ddc` was built without `-cpp_exceptions on`; its functions have no
extab entries and compile to the same code with it. The two headers became
`model/morph_tracks.h`. One `Matching` unit is absorbed.

### `ui/spani_default.c` (`0x80034BCC-0x80036C88`)

| section | range | was |
|---|---|---|
| `.text` | `0x80034BCC-0x80036C88` | `File_0x80034cec` (`removeGraphicsElementFromScene`, `Matching`), `34e20` (`addGraphicsElementToScene`), `34f50` (`allocateGraphicsSlot`), `35168` (`updateAndDrawUIRecords`), `35838` (`loadUIContainer`), `35ca4` (`unregisterUIContainer`, `Matching`), `363d8` (`overrideUIPartTexture`, `Matching`), `3649c` (`setUIPartTextureFromElement`) and 18 unowned functions (`fn_80034BCC`, `resetUIRecords`, `registerUIContainer`, `unregisterTransientUIContainers` ... `initUISystem`) |
| `extab` / `extabindex` | `0x80005D98-0x80005E40` / `0x800077C4-0x800078C0` | every function's entry (the leaves have none) |
| `.rodata` | `0x800E68A8-0x800E6910` | unowned: `" SabNo = %d not to add"`, then `"spani_default.c"` + `"gasSpani No Empty"` and `"It is a number not registered."` |
| `.data` | `0x800F78E0-0x800F79A0` | unowned (`lbl_800F78E0`, `updateAndDrawUIRecords`) |
| `.bss` | `0x801F8640-0x8023DD80` | unowned (`uiWorldProjection`, `uiProjection`, `spriteBufferMemory`, `textureContainerTags`) |
| `.sdata` | `0x803CB810-0x803CB818` | unowned (`loadUIContainer`, `uiDrawLoopEnd`) |
| `.sbss` | `0x803CBC90-0x803CBCA0` | unowned (`uiContainerLoadStep` ... `currentUIRecord`) |
| `.sdata2` | `0x803CC6E8-0x803CC720` | unowned |

- **The binary names the unit.** `lbl_800E68C4` is `"spani_default.c"`
  followed by `"gasSpani No Empty \n"`, read by `getUIPartFrame`, `setUIPartTexture` and
  `getUIElementFrameTexture`, all inside the pool span below.
- **One pool.** `0x803CC6E8-0x803CC720` (`0, 256.5, 511, 2, 1, magic, -0.175,
  0.175, 0.25, -0.25, 512, 1280`) has no repeated value; its readers run from
  `allocateGraphicsSlot` to `initUISystem`. The next pool repeats `0.0f`
  (`0x803CC728`).
- **`.rodata` and `.bss` in TU order.** `lbl_800E68A8` is read by `registerUIContainer`
  and `loadUIContainer`, the `spani_default.c` strings by the later functions;
  the run starts where `particle_effects.c`'s ends. `.bss` follows
  `particle_effects.c`'s minigame buffer (`0x801F8040`); `textureContainerTags`
  is read only by functions of this range.
- **The head, `0x80034BCC-0x80034F50`.** `fn_80034BCC` is called only by
  `updateAndDrawUIRecords`, and its one data object, `.sbss currentUIRecord`, sits
  in this unit's `.sbss` run after `uiContainerLoadStep` and `uiDrawLoopStart`, where
  an earlier TU's object cannot be. So it is in the unit and so are the two
  graphics-element functions between it and `allocateGraphicsSlot`. The unit
  starts where `particle_effects.c` ends.
- **Not included:** `fn_80036C88` (no data; called from the game and menus REL
  entry points) is left unowned.

The eight headers are kept; `ui/spani_default.h` includes them (merging
them made 85 includers see each other's prototypes, which clash with local
redeclarations in a dozen REL files). Three `Matching` units are absorbed.

### `model/body_physics.c` (`0x80037054-0x80039AA8`)

Fifteen unowned functions and no source: a new `NonMatching` unit with an empty
source file.

| section | range |
|---|---|
| `.text` | `0x80037054-0x80039AA8` (`fn_80037054` ... `fn_80039A4C`) |
| `extab` / `extabindex` | `0x80005E48-0x80005EE8` / `0x800078CC-0x800079BC` |
| `.data` | `0x800F79A0-0x800F7A40` (`trackedBodyAddedVel`, `trackedBody`) |
| `.sdata` | `0x803CB818-0x803CB828` |
| `.sbss` | `0x803CBCA0-0x803CBCA8` |
| `.sdata2` | `0x803CC720-0x803CC7A0` |

- **One pool, no repeats** (`1/60, 100000, 0, 0.5, magic, -9.80665, 1, 0.25,
  12, 9.80665, 10, 20, 2, 60, -1, 0.8, ...`). `0.0f` (`0x803CC728`) alone is read
  by eleven functions from `fn_80037054` to `fn_80039310`.
- **`fn_80039A4C` closes the unit:** it reads both `.data` objects (with
  `fn_80038F08`/`startTrackedBody`), `.sdata 0x803CB818/0x803CB820` and `.sbss
  0x803CBCA1` (with `fn_80039310`).
- **Order.** Every section starts exactly where `spani_default.c`'s ends
  (`.data 0x800F79A0`, `.sdata 0x803CB818`, `.sbss 0x803CBCA0`, `.sdata2
  0x803CC720`) and ends where `graphics/screen_capture`'s `UITexture` user
  `uiTextureObj`, and the next pool (`0x803CC7A0`, `drawBlurOverlay`), begin.

Units 1015 -> 970 in the report after these three.

### `mcard/mcard_scene.c` (`0x8003AE64-0x80040FE0`)

The memory-card / save screen TU. No literal pool: the evidence is a shared
string plus the `.data`, `.bss` and `.sbss` layout.

| section | range | was |
|---|---|---|
| `.text` | `0x8003AE64-0x80040FE0` | `File_0x8003c00c` (`memoryCardTask`) and the unowned `clearSaveBackupBusy`, `fn_8003AE70`, `unused_loadSaveTask`, `writeSaveTask`, `fn_8003BB90`, `startMemoryCardTask`, `unused_loadSaveSlotTask`, `startMemoryCardCheck`, `memoryCardCheckTask`, `checkCardTask`, `readSaveTask` |
| `extab` / `extabindex` | `0x80005F60-0x80005FB0` / `0x80007A70-0x80007AE8` | the entries from `unused_loadSaveTask` to `readSaveTask` |
| `.rodata` | `0x800E6910-0x800E6920` | unowned (`"MarioBaseball"`) |
| `.data` | `0x800F7B00-0x800FB3F8` | unowned: `lbl_800F7B00` (0x32A0) and 25 jump tables |
| `.bss` | `0x802D4AC0-0x802E4B00` | unowned (`saveBackupRequest`, `cardSerials`, `lbl_802D4B00`) |
| `.sdata` | `0x803CB830-0x803CB838` | unowned (`memoryCardTask`) |
| `.sbss` | `0x803CBCB8-0x803CBCC0` | unowned (`clearSaveBackupBusy` + `memoryCardTask`, `memoryCardTask`) |

- **One string literal.** `"MarioBaseball"` (`.rodata 0x800E6910`, the card file
  name) is read by `writeSaveTask`, `memoryCardTask`, `memoryCardCheckTask`,
  `checkCardTask` and `readSaveTask`. It sits between `spani_default.c`'s strings
  and `orderchange.c`'s `"orderchange.c"` (`0x800E6920`).
- **One `.data` run.** `lbl_800F7B00` (read by `writeSaveTask` and
  `memoryCardTask`) is followed directly by the jump tables of `unused_loadSaveTask`,
  `writeSaveTask`, `fn_8003BB90`, `memoryCardTask`, `unused_loadSaveSlotTask`,
  `memoryCardCheckTask`, `checkCardTask` and `readSaveTask`, in that order, up to
  `orderchange.c`'s first table at `0x800FB3F8`. Several start 4-aligned
  (`0x800FAF14` after `fn_8003BB90`'s, `0x800FB164` after `unused_loadSaveSlotTask`'s). The
  object comes first and the tables follow in function order, as in the other
  units (an earlier TU's tables cannot come after a later TU's object), so
  `unused_loadSaveTask` is in the unit.
- **`.bss` and `.sbss` place the head.** `.bss` runs `saveBackupRequest`
  (`memoryCardTask`), `cardSerials` (`unused_loadSaveTask` and nine others) and
  `lbl_802D4B00` (`fn_8003AE70` and six others), directly after
  `File_0x8003a688`'s `lbl_802D3D80`. In `.sbss`, `File_0x8003a688`'s
  `setupFlatShadowTev` shares `shadowGreyLevel` with `getShadowGreyLevel`/`setShadowGreyLevel`, and the
  next object, `saveBackupBusy`, is shared by `clearSaveBackupBusy` and
  `memoryCardTask`. So the unit starts at `clearSaveBackupBusy`; `getShadowGreyLevel` and
  `setShadowGreyLevel` stay unowned (they belong with `File_0x8003a688`, which this pass
  does not change).
- **Not included:** `0x80040FE0-0x8004207C` (`fn_80040FE0` ... `fillChallengeOpponentRoster`)
  has no object of its own in these runs; `memoryCardTimer` (`fn_8004157C`,
  `fn_800415A0`) directly follows the unit's `.sbss`, which fits either side.

The file is renamed `File_0x8003c00c` -> `mcard/mcard_scene` (`.c` and `.h`).

### `graphics/camera_projection.c` (`0x8005268C-0x800531D0`)

The camera / scissor / projection TU.

| section | range | was |
|---|---|---|
| `.text` | `0x8005268C-0x800531D0` | `graphics/camera_projection` (`getCurrentDrawView`), `52694` (`setScissorAndProjection`), `52734` (`getDrawCamera`, `fn_80052768_getCamera`, `setScissorMode`, `getScissorMode`), all `Matching`; `527c4` (`isWorldPosOnScreen`), `52968` (`updateCameraMatrices`), `52f98` (`initCameraTask`), and the unowned `fn_800528AC`, `fn_800528B4`, `fn_800528C0`, `initCameras` |
| `extab` / `extabindex` | `0x800061F8-0x80006228` / `0x80007E54-0x80007E9C` | |
| `.sdata` | `0x803CB880-0x803CB888` | unowned (`scissorMode`) |
| `.sbss` | `0x803CBD10-0x803CBD18` | unowned (`cameraShakeCallback`, `currentDrawView`) |
| `.sdata2` | `0x803CC870-0x803CC8D0` | unowned |

- **One pool, no repeats** (`0, 0.25, -1, 1, 320, 224, -0.175, 0.175, -0.25, 512,
  -240, 240, -320, -512, 1280, 0.375, -0.125, -160, 160, 0.125, -0.375, -5, -4,
  -pi`), read by `isWorldPosOnScreen`, `fn_800528C0`,
  `updateCameraMatrices`, `initCameras` and `initCameraTask`.
  `fn_800528AC`/`fn_800528B4` share `.sbss cameraShakeCallback` with the last three.
- **The head.** `.sbss` holds `cameraShakeCallback` (the pool functions) and then
  `currentDrawView` (read only by `getCurrentDrawView` and `setScissorAndProjection`).
  If `0x8005268C-0x800527C4` were its own earlier TU, `currentDrawView` would come
  before `cameraShakeCallback`; so the three small `Matching` units are the head of this
  unit. `scissorMode` (`.sdata`) is read by both halves.
- `.bss` (`lbl_803C60BC`, `cameras`) lies in the block after the SDK's `.bss`;
  claiming it creates a link-order cycle, so it is left unowned (the 2026-10-14
  units leave their late `.bss` objects alone for the same reason).

The headers were merged into `camera_projection.h` on 2026-12-22. It
declares `currentDrawView` as `int`, so the duplicate `extern u32` went.
Three `Matching` units are absorbed (all nine functions keep their scores).

### Four new units for gap-only TUs

| unit | `.text` | other sections | evidence |
|---|---|---|---|
| `model/actor_fade.c` | `0x800521B0-0x80052634` (`fn_800521B0`, `updateBooFade`) | `extab 0x800061E0-0x800061F0`, `extabindex 0x80007E30-0x80007E48`, `.data 0x800FEB08-0x800FEB30`, `.sdata2 0x803CC860-0x803CC870` | both read `255.0f` and the magic double at `0x803CC860/0x803CC868` and the `.data` object `actorFadeKeyframes` |
| `model/bone_matrix.c` | `0x80063028-0x80063718` (`fn_80063028`, `fn_800633AC`) | `extab 0x80006418-0x80006428`, `extabindex 0x80008184-0x8000819C`, `.sdata2 0x803CC8D8-0x803CC8F0` | both read the whole pool (`1, -1, pi, 0, pi/180`); `flareBurstEffect`'s `0.5f` (`0x803CC8D0`) is before it and `updateFielderSplash`'s `0.0f` (`0x803CC8F0`) after it |
| `frontend/boot_scenes.c` | `0x80069B68-0x8006C0D0` (`fn_80069B68` ... `fn_8006C088`, 16 functions) | `extab 0x80006510-0x80006580`, `extabindex 0x800082F8-0x800083A0`, `.data 0x80109250-0x801093E8`, `.sdata 0x803CB8D8-0x803CB8E0`, `.sbss 0x803CBD34-0x803CBD38`, `.sdata2 0x803CC8F8-0x803CC938` | one pool with no repeats (`0, 608, 448, -1, 1, 255, umagic, 220, -23, -100, 100, 640, -0.5, 30`) read from `bootScenes_drawHealthWarning` to `bootScenes_updateHealthWarning`; `.data videoModeInterlaced` is read by `bootScenes_drawHealthWarning`...`bootScenes_drawRedLogo`, `bootScenes_load` and `fn_8006C088`, and the run continues with `BootSequenceFiles` (`fn_8006AF9C`), `titleScreenTexturesFileDescriptor` and `demoOverlayUIRecords` (`fn_80069B68`), `titleScreenUIRecords` (`bootScenes_updateTitleScreen`) and ends with `bootScenes_updateLogos`'s jump table |
| `frontend/stat_rating.c` | `0x8006C100-0x8006C398` (`getGrandPrixRank`, `calcGrandPrixTotal`, `sumGrandPrixPoints`, `calcGrandPrixPoints`) | `extab 0x80006588-0x80006598`, `extabindex 0x800083AC-0x800083C4`, `.data 0x801093E8-0x80109420`, `.sdata 0x803CB8E0-0x803CB8F0`, `.sdata2 0x803CC938-0x803CC940` | `calcGrandPrixTotal`/`calcGrandPrixPoints` share the magic double `0x803CC938`, `.data minigameScoreFactors`/`minigameScoreCaps` and both `.sdata` objects; `getGrandPrixRank`'s `grandPrixRankThresholds` sits between their two `.data` objects. The run starts 8-aligned after the previous unit's jump table, and ends at `challenge_progress.c` (`0x80109420`) |

Left out at the edges: `endDemo` (`frontend/end_demo`, `Matching`) shares `.sbss
demoOverlayScene` with `fn_80069B68`, which fits both "same TU" and "global of the
next TU", so it and the unowned `demoOverlay_removeWhenEnded`/`demoOverlay_showWhenRunning` stay as they are;
`startBootScenes` (between the two new units, no data), `fn_80052634` and
`fn_8006C398` are unowned.

### `model/model.c` (`0x80011468-0x8001FE00`)

The character model / animation / stadium-load TU, 58 KB and 102 functions: the
27 `Unknown/File_0x800127f8` ... `File_0x8001fc4c` units and 75 unowned
functions between them. The binary names it.

| section | range | was |
|---|---|---|
| `.text` | `0x80011468-0x8001FE00` | `File_0x800127f8` (`LoadModel`), `13680`, `14d4c`, `14e50`, `14f40`, `1594c`, `18024`, `18270`, `1a6b0`, `1b2d0`, `1b728`, `1b80c`, `1b918`, `1c588`, `1c67c`, `1c920`, `1cbd4`, `1ce74`, `1d0d0`, `1d110`, `1d148`, `1d180`, `1e460`, `1f228`, `1f4c0`, `1f5e8`, `1fc4c` (`initMirrorBoneMap`) and the gaps `updateSpecialCharacterParts` ... `setCharacterLight` |
| `extab` / `extabindex` | `0x80005740-0x800059D0` / `0x80006E40-0x80007218` | |
| `.rodata` | `0x800E6600-0x800E6698` | unowned: `yScale15Over14Mtx`, `yScale14Over15Mtx` (`fn_80011640`), `LoadModel`'s two "Character ... Data None" messages |
| `.data` | `0x800EE800-0x800EEFD0` | unowned: `lbl_800EE800`, `BallModelFiles`, `MinigameCommonFiles`, ..., `handPoseFileByCharacter`, then 14 jump tables |
| `.sdata` | `0x803CB790-0x803CB7C8` | unowned |
| `.sbss` | `0x803CBBF0-0x803CBC40` | unowned (`characterLoadIndex` ... `highLevelSimulationFlag`) |
| `.sdata2` | `0x803CC4B8-0x803CC530` | unowned |

- **The binary names the unit.** The pool holds `"model.c"` (`0x803CC4C8`,
  read by `LoadModel`'s panic call) between its floats.
- **One pool, no repeats:** `0, umagic, "model.c", 0.5f, 0.5, 3.0, 0.0, 1, 2,
  -30, -0.5, 30, 0.125, magic, 180/pi, 1280, -0.175, 0.175, 0.25, -0.25, 512`
  (float and double zero/half are different literals). `0.0f` alone is read
  from `billboardModelBone` to `initBallModels`; `1.0f`, `0.5f` and the three doubles tie
  `setupCharacterModel`, `initMatchModelsTask`, `lineupModelLoadTask`, `countHalfUnitStepsToGround` and
  `resetAnimObjects` together. `text.c`'s pool ends right before it; the next
  pool (`drawLoadingTipTexture`, `0x803CC530`) repeats `0.0f` and `1.0f`.
- **One `.data` run.** It starts at `text.c`'s end with `lbl_800EE800`, which
  `initMirrorBoneMap` (the last unit, `File_0x8001fc4c`)
  addresses as the base of its unit's `.data` (its source already defined the
  objects ahead of its tables for that reason). The file-scope objects
  (`BallModelFiles` for `loadBallModelsTask`, `MinigameCommonFiles` for `initMinigameModelsTask`,
  `handItemFileBase` for `LoadModel` and five others) come first, then the jump
  tables of `updateSpecialCharacterParts`, `fn_80012B90`, `setupCharacterModel`, ... `fn_8001E784` and
  `initMirrorBoneMap` in function order, eight of them
  starting 4-aligned. The last one ends at `CommonUIFiles_main` (`0x800EEFD0`,
  next unit).
- **`.sdata`, `.sbss`, `.rodata`** are contiguous runs read only by functions of
  this range (`drawingActorObject` by `getDrawingActorObject` and `drawCharacterActors`, the far ends),
  each between `text.c`'s objects and the next unit's.
- **Edges.** The unit starts at `updateSpecialCharacterParts`, the first function whose data
  (its jump table) is in the run. `fn_80011000` ... `attachPropToBone36` (after
  `text_init.c`) use only `screenTextArray` and the common `hugeAnimStruct`, so
  they stay unowned. `setCharacterLight` (no data) is included: it is called only by
  `stepCharacterModelLoad` and `setupToyFieldSecondaryModel` and sits before the next pool's first user.
  `.sbss2 0x803CD308-0x803CD30E` (read only by `selectHandItems`) is left unowned.

Source notes. The 27 sources were concatenated in address order; their headers
are kept and included. They declared nine globals with clashing types, above
all `hugeAnimStruct` (17 different views). The merged file declares each global
once; a former unit whose view differs gets a typedef and a `#define NAME
(*(View*)&NAME)` for its stretch, `#undef`'d at its end. Two kinds of change
were needed to keep codegen: the cast changes MWCC's operand order for indexed
struct members, so the declared `HugeAnimStruct` carries the fields the
`Matching` users index directly (`actorTable`, `modelEntries`, `objects`) and
their element casts move to the loaded value; and a view of an `.sdata` scalar
through a cast changes addressing, so identical declarations are never viewed.
`setupStadiumAndPropLights`'s light types are declared once at the top.
`initMirrorBoneMap`'s `.data` objects go first in the file
(before any jump table). Duplicate typedefs were dropped, differing ones renamed
with the former unit's address, and each former unit's macros are `#undef`'d at
its end. `getCharacterPartPosition` now takes `VecXYZ*`, the type
the shared header gives it. 14 `Matching` units are absorbed; every function
keeps its score and `LoadModel` rises 76.43% -> 80.22%. Units 941 -> 848.

### Groups not applied

- **`0x8004AE18-0x8004B1B8` and `0x8004C19C-0x8004C5F8`.** Each pair shares a
  pool (`0x803CC80C-0x803CC818`, `0x803CC840-0x803CC850`), but the region
  `0x8004AC00-0x8004C9FC` contradicts itself: the pools of `updateKnockbackDust`,
  `spawnSlideDust`, `spawnOnFireEffect`, `spawnMontyMoleDust` and `spawnFootstepDust` each repeat
  `0.0f` and the magic double (four TUs by the pool rule), while the `.data` run
  `0x800FB798-0x800FC0FC` interleaves those same functions' objects
  (`spawnSlideDust` x12, `spawnOnFireEffect`, `hitByPitchEffect`, `runAnimEffect`,
  `batterHitByPitchEffect`, `startKnockbackDust`, `updateKnockbackDust`, `getStadiumSurface`'s jump
  table, `spawnSlideDust` again), which only one TU produces. Until that is
  resolved no boundary here can be trusted, so neither pair became a unit.
  (Resolved on 2026-11-21, below: the run is two TUs' `.data`.)

Units 970 -> 941 after this batch; `Matching` units 313 -> 310.

## Main DOL: library tails and leftover gaps (2026-11-21)

A follow-up to the 2026-11-20 pass, aimed at the ~117 KB of main-DOL code still
in `auto_*` units. Evidence per group is given as in the earlier sections:
shared anonymous literals, section order (a TU's objects start where the
previous unit's end and are read only by its code), embedded file names, and
known SDK layouts. No function gained C; every check below is "build `ok`,
report has every function of `rep_c19` at the same or a higher score".

Result: main-DOL code in `auto_*` units 117,120 bytes / 287 functions ->
27,512 bytes / 87 functions; main units in the report 611 -> 430; 32
old `Unknown` sources folded into merged units (21 of them `Matching`, so
complete units drop 296 -> 277 even with `__start.c` and `__exception.s`
added); every function keeps its score and eight rise (the six `__start.c`
functions, the TRK vector table, `initTeamManagementScreen`).

### SDK `.init` code: `Dolphin/os/__start.c` and `TRK_MINNOW_DOLPHIN/__exception.s`

Both sources were already in `src/` but not split, so `.init`
`0x80003100-0x80003400` and `0x800034AC-0x800053E0` were the units
`auto_00_80003100_init` and `auto_00_800034AC_init`.

| unit | sections | evidence |
|---|---|---|
| `Dolphin/os/__start.c` (`Matching`) | `.init 0x80003100-0x80003400` (`__check_pad3`, `__set_debug_bba`, `__get_debug_bba`, `__start`, `__init_registers`, `__init_data`), `.sbss 0x803CBE10-0x803CBE18` (`Debug_BBA`) | the SDK file, in the SDK's `os` order: `OSTime.c` -> `__start.c` -> `__ppc_eabi_init.cpp`; `Debug_BBA` sits in the 8-byte `.sbss` slot between `OSThread.c` and `db.c` that `OSTime.c`/`__ppc_eabi_init.cpp` (no `.sbss`) leave. |
| `Dolphin/TRK_MINNOW_DOLPHIN/__exception.s` (`Matching`) | `.init 0x800034AC-0x800053E0` (`gTRKInterruptVectorTable` .. `gTRKInterruptVectorTableEnd`) | the TRK vector table, between `mem_TRK.c`'s `.init` (`TRK_memset`/`TRK_memcpy`) and `dolphin_trk.c`'s (`__TRK_reset`); split directly before `dolphin_trk.c`. |

Both match byte for byte as written. `__exception.s` gained three `.set`
labels (`lbl_80003800`, `lbl_80004400`, `lbl_80004800`, at table offsets
`0x354`/`0xF54`/`0x1354`) because dtk resolves pointer-shaped words in
`auto_08_800E8F08_data` to them. Seven functions rise to 100%.

### The HVQM4 movie decoder: `HVQM4/hvqm4dec.c`

`.text 0x800DFDD4-0x800E6330` (33 functions, `auto_03_800DFDD4_text`) is the
last code in the DOL, after `Musyx/chorus_fx.c`. It calls nothing outside
itself and is called only from `movie/movie.c` (`MovStreamThread`,
`movie_setWorkBuffer`, `movie_decodePacket`, `movie_decodeFrame`, ...), whose strings check an
`"HVQM4 1.3"` header, so it is Hudson's HVQM4 decoder. One unit:

- **Section order.** Its data is the tail of every data section, starting
  exactly where the last MusyX unit's ends: `.rodata lbl_800E82D8` (read by
  `fn_800E423C`) at `Musyx/hardware.c`'s end `0x800E82D8`; `.data
  lbl_80117FE0`/`lbl_80118020` (read by `fn_800DFDD4`) at `chorus_fx.c`'s end
  `0x80117FE0`; `.sbss lbl_803CC3F8`/`lbl_803CC3FC` at `hw_dolphin.c`'s end
  `0x803CC3F8`. No other code reads any of them.
- **Shared statics.** The two `.sbss` words are read by `fn_800E0904` and by
  `fn_800E4FF4`/`fn_800E5940` at the other end of the range; `.bss
  lbl_80328DA0` by `fn_800E0488`, `fn_800E156C`, `IntraAotBlock` and
  `fn_800E3860`.
- No extab, no `.sdata2`. The `.bss` objects (`lbl_80328DA0`,
  `lbl_80328FA0`) sit in the block after the SDK `.bss` and stay unowned, as in
  the earlier passes.

The binary gives no file name, so the unit is address-named (empty source,
links from the original asm). It may be more than one file of the HVQM4
library; nothing here can split it further.

### `0x80039AA8-0x8003AE64`: two units on data order

The stretch between `model/body_physics.c` and `mcard/mcard_scene.c` was three small
`Matching` units (`graphics/screen_capture`: `GetUITexture`/`getUITextureObj`;
`File_0x8003a538`: `getShadowMapSuppressed`/`setShadowMapSuppressed`/`setFlatDrawStateCallback`;
`File_0x8003a688`) and twelve unowned functions. Its objects, in section
order:

| section | objects (reader) |
|---|---|
| `.data` | `0x800F7A40` (`getUITextureObj`, `drawBlurOverlay`, `captureFrameCallback`, `fn_8003A090`, `captureFullFrame`, `blurOverlayTask`), `0x800F7A60` (`blurOverlayTask`), `0x800F7AC0` (`initStadiumRampTexObj`), `0x800F7AE0` (`fn_8003A37C`), then `mcard/mcard_scene` at `0x800F7B00` |
| `.sdata` | `0x803CB828` (`fn_8003A848`), `0x803CB82C` (`fn_8003A550`), then `mcard/mcard_scene` |
| `.sbss` | `0x803CBCA8` (`setFlatDrawStateCallback`, `drawDisplayObjectFlat`), `0x803CBCAC` (`initStadiumRampTexObj`), `0x803CBCB0` (`getShadowMapSuppressed`/`setShadowMapSuppressed`), `0x803CBCB4` (`setupFlatShadowTev`, `getShadowGreyLevel`, `setShadowGreyLevel`), then `mcard/mcard_scene` |
| `.sdata2` | `0x803CC7A0-0x803CC7D0` (`drawBlurOverlay`: `640, 1280, 0.5, 0.125, 448, 255, 0, -1`, both magic doubles), `0x803CC7D0` (`initScreenBlur`: `30, 1`), `0x803CC7D8-0x803CC7E8` (`fn_8003A688`/`setShadowBlobTexture`/`initStadiumRampTexObj`: `0.5`, magic) |

- **Two pools.** `0.5f` and the magic double come back at `0x803CC7D8`, so the
  `File_0x8003a688` functions are not in `drawBlurOverlay`'s TU; `0.5f`
  (`0x803CC72C`) also separates `drawBlurOverlay`'s pool from
  `model/body_physics`'s.
- **The second TU starts at `fn_8003A37C`.** An object read by an earlier TU
  cannot come after a later TU's object, yet `getShadowMapSuppressed`'s `.sbss` word
  follows `initStadiumRampTexObj`'s, `fn_8003A550`'s `.sdata` byte follows
  `fn_8003A848`'s, and `fn_8003A37C`'s `.data` object follows
  `initStadiumRampTexObj`'s. So `fn_8003A37C` ... `setShadowGreyLevel` are one TU (with
  `setFlatDrawStateCallback`, whose word is the TU's first `.sbss` object, and
  `getShadowGreyLevel`/`setShadowGreyLevel`, which share `setupFlatShadowTev`'s). `fn_8003A37C`
  and `fn_8003A4C8` reach `UITexture` through `GetUITexture()`, while
  `captureFrameCallback` ... `initScreenBlur` read it directly.
- **The first TU** runs from `GetUITexture` to `initScreenBlur`: `getUITextureObj`
  returns the `.data` object the gap functions read, and `initScreenBlur`'s
  `30, 1` cannot be in the next pool's TU (it reads `UITexture` and
  `screenBlurState` directly, like `fn_8003A090`).

| unit | sections | was |
|---|---|---|
| `graphics/screen_capture.c` (now `NonMatching`) | `.text 0x80039AA8-0x8003A37C`, `extab 0x80005EE8-0x80005F20`, `extabindex 0x800079BC-0x80007A10`, `.data 0x800F7A40-0x800F7AC0`, `.sdata2 0x803CC7A0-0x803CC7D8` | `graphics/screen_capture` (`Matching`) + `drawBlurOverlay` ... `initScreenBlur` |
| `graphics/shadow_blob.c` (`NonMatching`) | `.text 0x8003A37C-0x8003AE64`, `extab 0x80005F20-0x80005F60`, `extabindex 0x80007A10-0x80007A70`, `.data 0x800F7AC0-0x800F7B00`, `.sdata 0x803CB828-0x803CB830`, `.sbss 0x803CBCA8-0x803CBCB8`, `.sdata2 0x803CC7D8-0x803CC7E8` | `File_0x8003a538` + `File_0x8003a688` (both `Matching`) + `fn_8003A37C`, `fn_8003A4C8`, `fn_8003A550`, `getShadowGreyLevel`, `setShadowGreyLevel` |

The merged source is the two old files in address order (their headers are
kept and included; a duplicate `extern` dropped). Three `Matching` units are
absorbed; every function keeps its score.

### `Dolphin/gd/GDTexture.c` (`0x800A1A70-0x800A2B5C`)

Eleven functions between `Dolphin/OdemuExi2/DebuggerDriver.c` and
`Dolphin/exi/EXIBios.c` (`auto_03_800A1A70_text`). They call nothing outside
the range and are called only from `graphics/sprt.c` (`DrawSprite`,
`loadSpriteTexture`, `initSpriteSystem`); all but `fn_800A1A70` read `.sbss
lbl_803CC0F0`, and eight call the helper `fn_800A1B80`. Their objects fill
exactly the unowned slots between the two SDK units in every section:
`.data 0x8010F158-0x8010F160` (`fn_800A1F40`), `.sdata 0x803CBA98-0x803CBAC0`
(five 8-byte objects of `fn_800A1F40`, `fn_800A2194`, `fn_800A2294`,
`fn_800A237C`), `.sbss 0x803CC0F0-0x803CC0F8`, `.sdata2
0x803CCEC0-0x803CCEC8` (`32.0f`, `16.0f`, `fn_800A1F40`; the next float,
`0x803CCEC8`, is `fn_800A7AD8`'s). One gap-only unit, empty source.

### Data for existing units

- `challenge/cap_application.c` gets `.sdata2 0x803CC7E8-0x803CC7F8` (`100.0f`
  and the magic double, read only by its `capApplicationFunction`, between
  `graphics/shadow_blob`'s pool and `File_0x8004ac00`'s).
- `.sbss2`: `0x803CD300-0x803CD308` (read only by `main`) goes to
  `main`'s unit (now `system/main.c`, below) and `0x803CD308-0x803CD30E` (read only by
  `selectHandItems`) to `model/model.c`, in their `.text` order.

### A rule used below: a unit's data starts 8-aligned

Of the 300-odd `.data`/`.rodata`/`.sdata`/`.sbss`/`.sdata2` ranges in
`splits.txt` before this batch, all but three start on an 8-byte boundary,
and 4-byte holes sit at the boundaries (`0x803CC8D4`, `0x80108D2C`). A run of
objects that has no 8-aligned break (an object starting at `4 mod 8`, or a
byte object) therefore cannot be split between two TUs. The three exceptions
are each wrong or doubtful: `File_0x8004ad54`'s `.data` (`0x800FBEF4`, in the
contradictory `0x8004AC00` region), `Musyx/hardware.c`'s `.sdata2`
(`0x803CD27C`) and `frontend/boot_scenes`'s `.sbss` (fixed below).

### `0x80062764-0x80064534`: three units

| unit | sections | was | evidence |
|---|---|---|---|
| `sound/menu_sound.c` (`NonMatching`) | `.text 0x80062764-0x80062948`, `extab 0x80006398-0x800063D8`, `extabindex 0x800080C4-0x80008124`, `.data 0x80108B18-0x80108B90` | `File_0x800628d4` (`playPlayerSelectedSound`, `Matching`) + `fn_80062764`, `fn_80062794`, `pushDictionaryAudioGroup`, `pushChallengeSoundGroup`, `pushCharacterSelectSoundGroupWhenLoaded`, `pushCharacterSelectSoundGroup`, `fn_80062890` | the `.data` run after `team_management_screens.c`'s (`0x80108B18`) is `menuVoiceVolumes` (`playPlayerSelectedSound`), `challengeSoundVolumes` (`fn_80062890`), `menuSoundGroupRequest` (`fn_80062764`): the reverse of their readers' order, with no 8-aligned break before `0x80108B90`, so one TU holds all three readers and the sound helpers between them |
| `effects/terrain_effects.c` (`NonMatching`) | `.text 0x80062BE4-0x80062F38`, `extab 0x800063E8-0x80006410`, `extabindex 0x8000813C-0x80008178`, `.data 0x80108B90-0x80108D30`, `.sdata2 0x803CC8D0-0x803CC8D8` | `spawnFlareBurstAtPos`, `spawnFadingFlareAtPos`, `flareBurstEffect`, `spawnActorFlareBurst`, `runCharacterAnimEffect`, `setShyGuyMirrorBones` | the rest of that `.data` run, up to the 4-byte hole at `0x80108D2C`, is read only by this code: `flareBurstParams` (`spawnFlareBurstAtPos`, `flareBurstEffect`, `spawnActorFlareBurst`), `flareBurstBones` (`flareBurstEffect`, `spawnActorFlareBurst`), `characterAnimEffectTypes` (`runCharacterAnimEffect`) and `setShyGuyMirrorBones`'s jump table last; `flareBurstEffect`'s `0.5f` is the 8-byte pool between `graphics/camera_projection`'s and `model/bone_matrix`'s. `magikoopaMirrorBoneCallback`/`setMagikoopaMirrorCallback` (no data) stay unowned: they may open `model/bone_matrix`'s TU |
| `effects/ball_water.c` (`NonMatching`) | `.text 0x800639BC-0x80064534`, `extab 0x80006448-0x80006460`, `extabindex 0x800081CC-0x800081F0`, `.data 0x80108D30-0x80108DB8`, `.sdata 0x803CB898-0x803CB8D0`, `.sdata2 0x803CC8F0-0x803CC8F8` | `updateFielderSplash` + `File_0x80064344` (`handleBallRollInWater`) + `File_0x80064430` (`spawnScaledWaterSplash`, `Matching`) | the pool `0x803CC8F0` (`0.0f`, `updateFielderSplash`), `0x803CC8F4` (`3.0f`, `handleBallRollInWater`) is followed by `frontend/boot_scenes`'s at `0x803CC8F8`; `0x803CC8F4` cannot start a TU, so both readers share one; `.data splashParams` is read by `handleBallRollInWater` and `spawnScaledWaterSplash`, after `updateFielderSplash`'s `smallSplashCharacters` and before `mb_subfunc.c`'s `0x80108DB8`; the `.sdata` run `0x803CB898-0x803CB8D0` is read only by `updateFielderSplash` and ends at `mb_subfunc.c`'s |

`effects/fielder_terrain` (`resetFielderSplashState`) and `resetAllFielderSplashes` share
only the `.bss` object `fielderSplashes` with `updateFielderSplash`, so they stay out;
`loadDefaultMinigameRecords` (globals only) stays unowned. Two `Matching` units are absorbed.

### `frontend/boot_scenes.c`'s `.sbss` starts at `0x803CBD30`

The 2026-11-20 unit started its `.sbss` at `0x803CBD34` (`currentVideoMode`,
`fn_8006C088`), which no TU can. `demoOverlayScene` (read by `fn_80069B68` and by
`endDemo`) is the unit's first `.sbss` word. `endDemo`, `demoOverlay_removeWhenEnded` and
`demoOverlay_showWhenRunning` still stay out: `endDemo` may read the word as an `extern`.

`mb_subfunc.c`'s `.sbss` (`0x803CBD18-0x803CBD30`) and `.bss`
(`0x802E4CE8-0x802E5200`) are read only by its code too, but it is
`Matching` and declares them `extern`; claiming them needs the definitions in
C first (tried: the link fails with the objects undefined).

### `system/main.c`: `main`'s TU (`0x80008E00-0x800096DC`)

The first `.text` TU. The `.sbss` section opens with a packed run that only
this code reads:

| object | readers |
|---|---|
| `0x803CBBA0`, `0x803CBBA4` (byte) | `fn_80008E08`, `fn_80009028`, `fn_800090B4`, `main` |
| `0x803CBBA8`, `0x803CBBAC` | `main`; `fn_80008E08`, `PostRetraceCallback`, `fn_8000900C`, `main` |
| `0x803CBBB0`, `0x803CBBB4` (byte) | `fn_80008E08`, `main` |
| `0x803CBBB8`, `0x803CBBBC` | `fn_80008E00`, `main`; `fn_80009018`, `main` |
| `0x803CBBC0` (byte, `drawStadiumRelated`), `0x803CBBC1`, `0x803CBBC2`, `0x803CBBC4`, `0x803CBBCC` (`menuControlVariables`) | many; `fn_80008E08`, `main`; `fn_80008E08`, `PostRetraceCallback`, `main`; none; many |

Each 8-byte slot pairs a `main`-only (or `main` + helper) word with a helper
word, and the byte objects cannot start a TU, so `main` and the helpers before
it share the run (`fn_80009144` calls `fn_80009094` and `fn_800090B4`, `main`
calls `fn_80008E08` and `PostRetraceCallback`). `.bss lbl_801181A0` (read only
by `main`) is the first `.bss` object; `.sbss2 0x803CD300` (read only by
`main`, claimed for `File_0x80009180` earlier today) moves with it.
`s32DataId`/`s32ProgId` (`0x803CBBD0`, read by `PrepFilesToBeLoaded` and
`handleLoadingProcess`) follow it, and so does `PrepFilesToBeLoaded`
(`0x800096DC-0x800097A0`), which was `system/loader_files.c` until 2026-12-23.
In both demos `s32DataId` is at `0x803C39CC`, right after the last word of
`main`. A new object would start at a multiple of 8, so they are one TU.

| section | range |
|---|---|
| `.text` | `0x80008E00-0x800096DC` (`File_0x80008fd0` (`PostRetraceCallback`, `Matching`) + `File_0x80009180` (`main`) + `fn_80008E00`, `fn_80008E08`, `fn_8000900C`, `fn_80009018`, `fn_80009028`, `fn_80009094`, `fn_800090B4`, `fn_80009144`) |
| `extab` / `extabindex` | `0x80005600-0x80005630` / `0x80006C60-0x80006CA8` |
| `.bss` / `.sbss` / `.sbss2` | `0x801181A0-0x80118220` / `0x803CBBA0-0x803CBBD0` / `0x803CD300-0x803CD308` |

Source: the two files in address order; `File_0x80008fd0.c`'s
`Dolphin/OS/OSReset.h` include clashed with `main`'s own `extern`s for
`OSGetResetButtonState`/`OSResetSystem`, so it was dropped and
`PostRetraceCallback` uses `main`'s `extern s32 OSGetResetButtonState(void)`
(same code, still 100%).

### `sound/jukebox.c`: the jukebox (`0x800A8518-0x800A94C4`)

`jukeboxQueueTrack` (`File_0x800a8cbc`, `Matching`) and the 18 unowned functions around
it (`jukeboxTryCmd`, `jukeboxCmd`, ..., `jukeboxInit`, ..., `jukeboxErrorStatusCallback`) all
work the DVD-stream queue in `.sbss 0x803CC128-0x803CC158`, which sits exactly
between `SISamplingRate.c`'s `.sbss` and `mcard.c`'s and is read by nothing
else: `jukeboxQueueHead`, `jukeboxQueueTail` and `lbl_803CC154` by `jukeboxQueueTrack`,
`jukeboxClearQueue`, `jukeboxRemoveTrack`, `jukeboxQueueTrackUnchecked`, `jukeboxInit`, `jukeboxClearQueueCallback`,
...; the bytes `0x803CC134`/`0x803CC135` (which cannot start a TU) by
`fn_800A8864`, `fn_800A8878`, `jukeboxSetTransport`, `jukeboxInit` and `jukeboxPreparedCallback`.
The unit takes `extab 0x800066C8-0x80006750`, `extabindex
0x8000858C-0x80008658` and that `.sbss`. Left out: `fn_800A84C4` (reads only
`lbl_803C7420`, like `graphic.c` and `fn_800A7BAC`), and the PAD functions
`fn_800A94C4` ... `fn_800A97EC` (`AtBat_ButtonInput1`, `.data
lbl_80110080`, which `PrepFilesToBeLoaded` also reads) before
`initInputDevices`. One `Matching` unit is absorbed.

### `frontend/character_select.c`: the character-select TU (`0x8004C9FC-0x80052188`)

The `.data` run `0x800FCA60-0x800FEB08` and the `.sdata` run
`0x803CB870-0x803CB880` are read only by the character-select code between
`spawnFootstepDust` and `model/actor_fade`, and their small objects come in the
*reverse* of their readers' `.text` order:

| `.data` object | reader |
|---|---|
| `0x800FCA60` (0x1400) | `messageBox_init`, `challengeCaptainGrid_init`, `captainSelect_processCursorMovement_getCharID`, `captainGrid_init`, `charGrid_moveCursor`, `charGrid_init` |
| `0x800FDE60`, `0x800FDE84` (`characterIconsOnCSS`) | `charGrid_update`; `fn_8004FD64` ... `charGrid_update` |
| `0x800FE5C8`, `0x800FE5D4` (`mapCaptainCursorPositionToCharID`), `0x800FE924` | `captainGrid_update`; `captainGrid_setCursors`, `captainGrid_setSlotTeam`, `captainGrid_initValues`; `challengeCaptainGrid_update` |
| `0x800FE930` (`challengeCaptainCharIDArray`), `0x800FE93C` (`variantCharIDs`), `0x800FEAAC` | `challengeCaptainGrid_setCursor` ... `challengeCaptainGrid_initValues`; `challengeCaptainSelect_returnsCharID`; `messageBox_draw` |

`.sdata`: `0x803CB870` (`challengeCaptainGrid_init`) before `0x803CB874`/`0x803CB878`
(`messageBox_resetAutoConfirm`, `messageBox_setAutoConfirm`, `messageBox_handleInput`).

Within each row the later objects start at `4 mod 8` (`0x800FDE84`,
`0x800FE5D4`, `0x800FE924`, `0x800FE93C`, `0x800FEAAC`, `0x803CB874`), so
each row is one TU's data, and the rows run backwards against `.text`
(`charGrid_update` > `captainGrid_update` > `challengeCaptainGrid_update` > `messageBox_draw`;
`challengeCaptainGrid_init` > `messageBox_resetAutoConfirm`). Separate TUs would put them in ascending
order, so `messageBox_resetAutoConfirm` ... `charGrid_update` is one TU. Its ends:
`spawnFootstepDust`'s jump table (`0x800FCA28`) and a 4-byte hole come right before
`0x800FCA60`, so the previous TU ends at `0x8004C9FC`; `model/actor_fade`'s
`.data` follows at `0x800FEB08`. `charGrid_init` (reads `0x800FCA60`) is the
last reader; `resetCharGridTransitions` (reads only `charSelectStruct`) stays unowned.

| section | range |
|---|---|
| `.text` | `0x8004C9FC-0x80052188`: `File_0x8004ca6c` (`messageBox_handleInput`), `8004cc18`, `8004d57c`, `8004d93c`, `8004e504`, `8004e5b4`, `8004e62c`, `8004ee84`, `80050138`, `800506e8`, `80050760`, `80050fe8` and 18 unowned functions (`messageBox_resetAutoConfirm`, `messageBox_setAutoConfirm`, `messageBox_setText`, `messageBox_setSubstrings`, `messageBox_draw`, `messageBox_init`, `challengeCaptainGrid_setCursor`, `challengeCaptainGrid_setSlotTeam`, `challengeCaptainGrid_update`, `challengeCaptainGrid_init`, `captainGrid_update`, `captainGrid_init`, `fn_8004FD64`, `fn_8004FDA0`, `charGrid_separateCursors`, `charGrid_close`, `charGrid_update`, `charGrid_init`) |
| `extab` / `extabindex` | `0x80006150-0x800061E0` / `0x80007D58-0x80007E30` |
| `.data` / `.sdata` | `0x800FCA60-0x800FEB08` / `0x803CB870-0x803CB880` |

Source: the twelve files concatenated in address order (headers kept and
included, duplicate `extern`s dropped). `File_0x80050fe8.c` declared
`charSelectStruct` as `s8[0x94]` against the `CharSelectState` of
`character_select.h`; its stretch now reads it through `#define
charSelectStruct (*(s8(*)[0x94])&charSelectStruct)`, `#undef`'d at the end.
Five of the units were built without `-cpp_exceptions on`; the merged unit
uses it. Five `Matching` units are absorbed; every function keeps its score.

### `0x8004ABD8-0x8004C9FC`: the region left open on 2026-11-20, resolved

The 2026-11-20 pass saw five pools that each repeat `0.0f` (five TUs) against
one `.data` run that seemed to mix all of their objects. The run is not one
TU's: `fn_8004AD54`'s jump table `0x800FBEF4` is followed by more objects
(`slideDustParams`, `surfaceDustColors`) and then `spawnSlideDust`'s two jump tables,
and no proven unit here has an object after a jump table, so a TU boundary
sits at `0x800FBF10` and the 0x6C-byte effect templates before it
(`0x800FB798` ... `0x800FBDEC`, read by `spawnSlideDust`, `spawnOnFireEffect`,
`hitByPitchEffect`, `runAnimEffect`) are defined in the first TU and read from later
ones. With that, every section agrees on five TUs plus the CSS unit above:

| unit | `.text` | data | evidence |
|---|---|---|---|
| `effects/hand_foot_effects.c` (`NonMatching`) | `0x8004ABD8-0x8004B284`: `effects/hand_foot_effects` (`setAnimEffectsEnabled`, `getMarioHandFireStarted`, `marioHandOnFire_endFireAnimation`; `Matching`), `File_0x8004ac00` (`pitcherTakesMoundEffect`, `Matching`), `File_0x8004ad54` (`getStadiumSurface`) and `takeDryBonesHitByPitch`, `takePeteyHitByPitch`, `batterHitByPitchEffect`, `updateKnockbackDust`, `startKnockbackDust`, `fn_8004B1B8`, `runAnimEffectOfType`, `runAnimEffect`, `fn_8004B270` | `extab 0x800060C0-0x800060F0`, `extabindex 0x80007C80-0x80007CC8`, `.data 0x800FB798-0x800FBF10`, `.sdata 0x803CB848-0x803CB860`, `.sbss 0x803CBCF8-0x803CBD10`, `.sdata2 0x803CC7F8-0x803CC818` | pool `0.5f` (`batterHitByPitchEffect`) + `0.0f`/`1.0f` at `0x803CC80C` (`updateKnockbackDust`, `startKnockbackDust`), which cannot start a TU; `.sdata` `animEffectsEnabled` (`setAnimEffectsEnabled`, `runAnimEffect`) + `0x803CB84C` (`updateKnockbackDust`, `startKnockbackDust`) at `4 mod 8`, then `pitcherTakesMoundEffect`'s `0x803CB850` *after* them; `.sbss` `setHandOnFireAsPitcher` (`marioHandOnFire_endFireAnimation`, `pitcherTakesMoundEffect`) + `0x803CBD04` (`takeDryBonesHitByPitch`, `batterHitByPitchEffect`, `fn_8004B270`); the jump table `0x800FBEF4` (`4 mod 8`) shares a TU with `updateKnockbackDust`/`startKnockbackDust`'s `0x800FBE90`/`0x800FBEA4` |
| `effects/foot_effect.c` | `0x8004B284-0x8004B6EC` (`spawnSlideDust`) | `extab 0x800060F0-0x800060F8`, `extabindex 0x80007CC8-0x80007CD4`, `.data 0x800FBF10-0x800FC388`, `.sdata2 0x803CC818-0x803CC828` | own pool (`0.0f` again, magic); `.data` `slideDustParams`, the shared table `surfaceDustColors`, its two jump tables, then a 4-byte hole |
| `effects/dust_window_effect.c` | `0x8004BEB0-0x8004C094` (`spawnOnFireEffect`) | `extab 0x80006120-0x80006128`, `extabindex 0x80007D10-0x80007D1C`, `.data 0x800FC488-0x800FC720`, `.sdata2 0x803CC828-0x803CC840` | own pool (`100000, 0, 1`, magic); `.data` `0x800FC488` + `0x800FC494` |
| `effects/dust.c` (now `NonMatching`) | `0x8004C094-0x8004C5F8`: `spawnDust` (`Matching`) + `spawnColoredDust`, `spawnMontyMoleDust`, `hitByPitchEffect` | `extab 0x80006128-0x80006148`, `extabindex 0x80007D1C-0x80007D4C`, `.data 0x800FC720-0x800FC890`, `.sdata 0x803CB860-0x803CB870`, `.sdata2 0x803CC840-0x803CC850` | pool `100000, 0`, magic read by `spawnMontyMoleDust`/`hitByPitchEffect`; `.sdata 0x803CB860` read by `spawnDust`, `spawnColoredDust` and `hitByPitchEffect`, with `spawnColoredDust`'s `0x803CB864` at `4 mod 8` |
| `effects/slide_effect.c` | `0x8004C5F8-0x8004C9FC` (`spawnFootstepDust`) | `extab 0x80006148-0x80006150`, `extabindex 0x80007D4C-0x80007D58`, `.data 0x800FC890-0x800FCA60`, `.sdata2 0x803CC850-0x803CC860` | own pool (`0.5, 1024, pi, 0`); `.data walkDustParams` + its jump table, then the hole before the CSS unit |

Left unowned: `updateBowserJrHandParts`, `hideBowserJrSpareHandPart` (no data), and
`updateSpecialBatAttach`/`initSpecialHandBones` (only the named
`specialBatAttachSlots` links them to `model/hand_items`), with `.data
0x800FC388-0x800FC488`. `File_0x8004ac00.c` declared `setHandOnFireAsPitcher`
`s32` against `effects/hand_foot_effects.c`'s `BOOL`; the merged file keeps `BOOL`.
Three `Matching` units are absorbed; every function keeps its score.

### `0x80020278-0x80021AA0`: the UI-scene and sound-setup TUs

Both rest on the same reading as above: an object read by one function only
is that function's TU's, so an object of a *later* function that sits
*before* an earlier function's object ties the two into one TU.

**`ui/scene_transition.c`** (`0x80020278-0x80021188`, `NonMatching`):
`File_0x800203e0` (`changeSceneWithPortrait`) and
`File_0x800204cc` (`changeScene`), both `Matching`, plus `fn_80020278`,
`fn_80020388`, `transitionOverlayTask`, `startTransitionOverlayTask`, `updateSceneTransition`, `fn_80021064`.

- `.sdata` after `model.c`'s: `0x803CB7C8` (`updateSceneTransition`) then
  `0x803CB7CC` (`fn_80020388`, `4 mod 8`, so the same TU's).
- `.data` after `model.c`'s: `CommonUIFiles_main` (`0x800EEFD0`,
  `fn_80020278`, `fn_80020388`), `0x800EF3B0` (`fn_80021064`), `0x800EF470`
  (`startTransitionOverlayTask`), `0x800EF4B0` and the jump table `0x800EF4C8`
  (`updateSceneTransition`), then `audioFileTable` (next unit). `fn_80021064`'s object
  comes before `startTransitionOverlayTask`'s and `updateSceneTransition`'s.
- Takes `extab 0x800059E8-0x80005A28`, `extabindex 0x8000723C-0x8000729C`,
  `.data 0x800EEFD0-0x800EF508`, `.sdata 0x803CB7C8-0x803CB7D8`.
- Left out: `drawLoadingTipTexture` (its own pool `0x803CC530-0x803CC548`, called by
  `updateSceneTransition`), `ui/match_transition` (`pickLoadingTip`),
  `isLoadingTransitionActive`, `fn_8002024C`: they share only the `.bss` word
  `sceneTransition` with this code. `fn_80021188`/`fn_800211BC`
  (`sndMasterVolume` wrappers, no data) are left between the two units.

**`sound/sound_setup.c`** (`0x800211F0-0x80021AA0`, `NonMatching`):
`File_0x80021308` (`initSoundHooksAndEffects`), `File_0x80021410`
(`popAllButCommonSoundGroup`) and `File_0x800219b4` (`f_initSound`), all
`Matching`, plus `getFxReverbLevel`, `fn_80021204`, `fn_80021228`,
`fn_8002128C`, `fn_800213F4`, `fn_800213F8`, `fn_8002149C` ...
`fn_80021980` (13 functions).

- `.data`: `audioFileTable` (`0x800EF508`: `fn_800215F8`,
  `audioFileLoaderTask`), `audioFileDescriptors` (`0x800EF808`), then
  `menuFxVolumes` and `f_initSound`'s `0x800EFBB4`, both at `4 mod 8` (so in
  `audioFileDescriptors`' TU), then `getFxReverbLevel`'s `0x800EFBC0`: the first
  function's object after the last one's.
- `.sdata 0x803CB7D8` and the first `.sbss` word after `model.c`'s,
  `0x803CBC40`, are read by `initSoundHooksAndEffects` (the latter also by
  `fn_800213F8`); its pool `0x803CC548-0x803CC560` was already its own.
- Takes `extab 0x80005A38-0x80005AA8`, `extabindex 0x800072B4-0x8000735C`,
  `.data 0x800EF508-0x800EFBE8`, `.sdata 0x803CB7D8-0x803CB7E0`, `.sbss
  0x803CBC40-0x803CBC48`, `.sdata2 0x803CC548-0x803CC560`. `StadiumFiles`
  (`0x800EFBE8`) starts the next TU's `.data`.

Five `Matching` units are absorbed; every function keeps its score.

### The first `.bss` block is in TU order; `file/character_files.c`

`.bss 0x801181A0-0x8023DD80` (before the SDK's) holds one run of objects per
TU in `.text` order, each read only by its TU's code: `0x801181A0` (`main`),
`0x80118220` (`model.c` only), `0x80118740`/`0x80158740`/`0x8015C740`
(`initSoundHooksAndEffects`, `f_initSound`), `0x8017E320` (`fn_800227E4`),
`0x8017EB40`/`0x8017EBB0` (`objinit.c`'s `initHandItemActorEntry` and
`initCharacterActorEntry`; also `fn_80023AA4`, `initActorArray`),
`0x8017EC00` ... `0x801F8040` (only `particle_effects.c`), and from
`0x801F8640` `spani_default.c`'s, which was already split. So:

| unit | `.bss` added |
|---|---|
| `model/model.c` | `0x80118220-0x80118740` |
| `sound/sound_setup.c` (sound setup) | `0x80118740-0x8017E320` |
| `file/character_files.c` (below) | `0x8017E320-0x8017EB40` |
| `model/objinit.c` | `0x8017EB40-0x8017EC00` |
| `effects/particle_effects.c` | `0x8017EC00-0x801F8640` |

**`file/character_files.c`** (`0x80021AC8-0x80022DAC`, `NonMatching`): the
character / stadium file loader between the sound unit and `objinit.c`:
`File_0x80021ca4` (`loadCharacterHandItem`), `File_0x80022634`
(`updateCharacterFileLoad`, `Matching`) and `fn_80021AC8`, `fn_80021ADC`,
`loadCharacterSelectAnimFile`, `loadCharacterModelFile`, `queueHandItemSecondPart`, `queueModelVariantPart`, `fn_80022620`,
`fn_800227A0`, `fn_800227E4`, `fn_800229CC`, `fn_80022A24`, `waitForStadiumFile`,
`fn_80022B68`, `fn_80022CB4`, `fn_80022D58`. All read the `.bss` queue
`g_FileLoader`. Its `.data` follows the sound unit's: `StadiumFiles`
(`loadCharacterHandItem`, `loadCharacterModelFile`, `fn_80022A24`),
`AramCharacterFiles` (`fn_80021ADC` ... `fn_800227E4`), `fn_800227E4`'s
`0x800F1D68`, then `CharacterFiles` (`loadCharacterSelectAnimFile`), `CharacterHandFiles`,
`HandPoseEventSetFiles` (`fn_80021ADC`) and the hand-item tables up to
`inputParams` (`0x800F7478`, read by `model.c` and defined later): the last
function's object before the first ones' tables. `.sdata 0x803CB7E0`
(`fn_800227E4`) follows the sound unit's; `.bss` as above. Takes `extab
0x80005AB0-0x80005B08`, `extabindex 0x80007368-0x800073EC`, `.data
0x800EFBE8-0x800F7478`, `.bss 0x8017E320-0x8017EB40`, `.sdata
0x803CB7E0-0x803CB7E8`. `fn_80021AA0`, `fn_80021AC0`, `fn_80021AC4` (no data)
stay unowned. `File_0x80022634.c` declared `g_FileLoader` as an anonymous
ARAM-queue struct against `File_0x80021ca4.c`'s `HandItemQueue`; its stretch
now uses the typedef `AramQueue_80022634` through a `#define` view, as in
`model.c`. One `Matching` unit is absorbed.

Not merged: `fn_80023AA4` and `model/actor_array` (`initActorArray`) share
`objinit.c`'s `.bss` (and `actorSize`, which is packed with `objinit.c`'s
`.sbss` word `0x803CBC58`), a lead for a later pass.

### `0x8004617C-0x800569C8`: team management, its neighbour, and the menu-number code

The second `.bss` block (`0x802E4B00-0x802E5200`, after `mcard/mcard_scene`'s
and before the SDK's) starts with `orderchange.c`'s pair at `0x802E4B00`
and `0x802E4B14`. The next objects start at `0x802E4B28`
(`fn_80048C28`, `setGXPerfCounter`), `0x802E4BB0` (`gameSetup_init`),
`0x802E4BC0` (`resetAllFielderSplashes`, `resetFielderSplashState`,
`updateFielderSplash`), `0x802E4CE8` (`mb_subfunc.c`). The `0x8023DD80` block
confirms the 2026-11-21 split of `0x80039AA8-0x8003AE64`: `UITexture` (read
only by `GetUITexture` ... `initScreenBlur`) then `lbl_802D3D80` (only
`fn_8003A550` ... `fn_8003A85C`); those two units get `.bss
0x8023DD80-0x802D3D80` and `0x802D3D80-0x802D4AC0`.

| unit | sections | was | evidence |
|---|---|---|---|
| `team_management/orderchange.c` (`Matching`) | `.bss 0x802E4B00-0x802E4B28` | from `team_management/team_management.c` | The Star Player and chemistry buffers share this unit. See the 2026-12-12 link tests below. |
| `team_management/team_management.c` (`Matching`) | `.text 0x8004617C-0x800486E0`, `extab 0x80006018-0x80006038`, `extabindex 0x80007B84-0x80007BB4`, `.data 0x800FB488-0x800FB4C8`, `.sbss 0x803CBCC8-0x803CBCD8` | `team_management/team_management` (`teamManagement_takeInputs`), `File_0x80047ce0` (`initTeamManagementScreen`), `File_0x80047fe4` (`updateTeamManagementProcess`) + `teamManagement_pickOrSwapCharacter` | `.sbss` bytes `0x803CBCC8` (`teamManagement_takeInputs`), `0x803CBCC9` (`updateTeamManagementProcess`) and the words `0x803CBCCC`/`0x803CBCD0` (`teamManagement_pickOrSwapCharacter`) are packed in one 8-byte slot, `updateTeamManagementProcess`'s before `teamManagement_pickOrSwapCharacter`'s. `updateTeamManagementProcess`'s jump table is the run's only `.data`, right after `orderchange.c`'s |
| `graphics/gx_perf_overlay.c` | `.text 0x80048C14-0x80048EB8`, `extab 0x80006050-0x80006068`, `extabindex 0x80007BD8-0x80007BFC`, `.data 0x800FB4C8-0x800FB5B0`, `.bss 0x802E4B28-0x802E4BB0`, `.sdata 0x803CB838-0x803CB848`, `.sbss 0x803CBCE8-0x803CBCF0` | `fn_80048C14`, `drawGXPerfOverlay`, `fn_80048C28`, `fn_80048D4C`, `setGXPerfCounter`, `fn_80048EA8` | every object is read only by these six and shared among them (`.sbss 0x803CBCE8`: four of them; `.sdata 0x803CB838`/`0x803CB83C`; `.bss 0x802E4B28`; `.data 0x800FB4C8`/`0x800FB554`), each run starting where the previous unit's ends; `fn_80048820`/`fn_80048BEC` (no data) stay unowned |
| `frontend/game_setup_screen.c` (`NonMatching`) | `.text 0x800542C4-0x800569C8`, `extab 0x80006240-0x80006278`, `extabindex 0x80007EC0-0x80007F14`, `.data 0x800FF540-0x801000A8`, `.bss 0x802E4BB0-0x802E4BC0` | `File_0x80056120` (`gameSetup_init`) + `gameSetup_animateRowValue`, `gameSetup_finishChange`, `gameSetup_startChange`, `gameSetup_startControlsOpen`, `gameSetup_startOpen`, `gameSetup_update` | `gameSetup_init`'s `.data gameSetupUIRecords` comes before `gameSetup_update`'s jump table, the last object before the 4-byte hole; `gameSetup_update` is called only by `gameSetup_init`, `gameSetup_finishChange`/`gameSetup_startChange`/`gameSetup_startControlsOpen`/`gameSetup_startOpen` only by `gameSetup_update`, `gameSetup_animateRowValue` only by `gameSetup_startChange` |

`menuHeader_updateTicker`/`menuHeader_update`/`fn_80053FE8` (a call chain ending in
`updateMenuNumbers`, `.data 0x800FEB30`) stay unowned: they may open this
unit or close `graphics/camera_projection`'s. `team_management/create_team_management_ingame`/`team_management/create_team_management_pregame` (the
`createTeamManagementScreen_*` pair, `Matching`, no data) stay separate.

Source of `team_management/team_management.c`: the three files in address order.
Every unit in `src/main/team_management` reads `g_TeamManagement` through the
shared `TeamManagementState_s` in `include/main/team_management/team_state.h`. The
type ends at `0xCFA8`, although the object is `0x24C98` bytes: MWCC 2.6 moves
loads of other globals past stores into an object declared larger than `0xFFFF`
bytes, and nothing is known to use the rest. Only
`team_management/team_state.c`, which defines the object at its full size,
defines `TEAM_MANAGEMENT_LOCAL_VIEW` in that folder. The macro leaves out the
header's `extern`. The private views that `team_management.c`, `File_0x80047fe4.c`
and `File_0x80047ce0.c` had when these files were joined are gone. No
`Matching` unit is absorbed in this group.

### Four more gap-only units

| unit | sections | evidence |
|---|---|---|
| `model/bone_look_at.c` | `.text 0x80026134-0x800263FC` (`fn_80026134`), `extab 0x80005BC0-0x80005BC8`, `extabindex 0x80007500-0x8000750C`, `.rodata 0x800E6768-0x800E6778`, `.sdata2 0x803CC5D8-0x803CC5F0` | its own pool (`0, 1e-6, 1, 0.4pi, 0.5, 0.3pi`): `model/morph_tracks`'s before it holds `0.0f` and `0.5`, `particle_effects.c`'s after it starts with `0.5f`, `0.0f`; its `.rodata` matrix sits between `sub.c`'s and `particle_effects.c`'s (the 2026-11-20 lead) |
| `model/actor_draw_table.c` | `.text 0x800BD548-0x800BD8C4` (`fn_800BD548`, `fn_800BD670`), `extab 0x80006BA0-0x80006BB0`, `extabindex 0x80008CD0-0x80008CE8`, `.data 0x80112338-0x80112380` | their jump tables are packed (`0x8011235C` at `4 mod 8` follows `0x80112338`), so one TU; the run sits between `normalTable.c`'s `.data` and `model/actor_object`'s jump table. `fn_800BD478` (no data) stays unowned |
| `effects/frame_effect_hooks.c` | `.text 0x8006C3F0-0x8006C488` (two getter/setter pairs), `extab 0x800065A0-0x800065B0`, `extabindex 0x800083D0-0x800083E8`, `.sbss 0x803CBD38-0x803CBD40` | `0x803CBD38` (`setAnimEventLoopHook`/`runAnimEventLoopHook`) and `0x803CBD3C` (`setAnimEventOneShotHook`/`runAnimEventOneShotHook`) share an 8-byte slot after `frontend/boot_scenes`'s; `fn_8006C398` (no data) and the `blr` stub `fn_8006C488` stay out |
| `system/progressive_mode.c` | `.text 0x80023CF4-0x80023D4C` (`fn_80023CF4`, `fn_80023D3C`, `fn_80023D44`), `extab 0x80005B50-0x80005B58`, `extabindex 0x80007458-0x80007464`, `.sbss 0x803CBC60-0x803CBC68` | the three access the `.sbss` word between `objinit.c`'s slot and `model/morph_tracks`'s; `fn_80023D4C` ... `fn_80023F0C` (no data) may open `sub.c` and stay unowned |

### MusyX: unowned data given to its `NonMatching` units

Each object below is read only by the named unit's functions and sits in the
slot between that unit's neighbours in link order. `Matching` units
(`synth_adsr.c`, `snd_service.c`, ...) are left alone: their sources declare
these objects `extern`.

| unit | added | objects (reader) |
|---|---|---|
| `stream.c` | `.sbss 0x803CC290-0x803CC2A0` | `streamCallDelay`, `streamCallCnt` and two words (`streamInit`, `streamHandle`) |
| `synthmacros.c` | `.data 0x801123F8-0x80112840`, `.sdata2 0x803CD158-0x803CD180` | `mask$874`/`dirty$875`/`mask$894`/`dirty$895`, `DoSetPitch`'s and `mcmdSetADSRFromCtrl`'s tables, `macHandleActive`'s jump table; the `mcmdSetADSR`/`mcmdSetPitchADSR`/`macHandleActive` pool |
| `s_data.c` | `.sbss 0x803CC328-0x803CC338` | three words read by `dataInitStack`, `InsertData`, `sndPushGroup`, `sndPopGroup`, `seqPlaySong`, `sndSeqPlayEx` |
| `hw_dspctrl.c` | `.sbss` now `0x803CC338-0x803CC378` (was from `0x803CC330`, `s_data.c`'s word), `.rodata 0x800E8060-0x800E8098`, `.data 0x801133E0-0x80114E38` | `salBuildCommandList`'s tables |
| `hw_volconv.c` | `.sdata2 0x803CD1C0-0x803CD1F8` | `salCalcVolume`'s pool |
| `snd3d.c` | `.bss 0x8031E3D0-0x8031F620`, `.sbss 0x803CC378-0x803CC398`, `.sdata2 0x803CD1F8-0x803CD248` | the emitter/listener state and pool (`CalcEmitter` ... `s3dInit`, `maxVolume`) |
| `snd_midictrl.c` | `.rodata 0x800E8098-0x800E81B0`, `.data 0x80115060-0x801150F0`, `.sbss 0x803CC398-0x803CC3A0` | `inpResetMidiCtrl`'s tables, `inpGetAuxA`/`inpGetAuxB`'s objects and three jump tables, `inpResetChannelDefaults`/`inpInit`'s words |
| `hardware.c` | `.sdata2` now from `0x803CD270` (was `0x803CD27C`, which cannot start a TU) | `hwLowPassFrqToCoef`'s `2, 2pi, 32000` |
| `hw_dolphin.c` | `.data 0x80115900-0x801177C0`, `.sdata 0x803CBB88-0x803CBB8A` | `dspSlave`, `dspSlaveLength` (`salInitDsp`) |

**2026-12-10:** `dspSlave`/`dspSlaveLength` moved to their own unit,
`Musyx/dsp_import.c` (`Matching`), which is where MusyX defines them (the
repo's `musyx/dsp_import.h` declares them). Its order fits:
`hardware.c`'s `.sdata` ends at `0x803CBB88`, and `snd_service.c`'s `.data`
ends at `0x80115900`. The microcode is extracted from the DOL at build time
(`extract` in `config.yml`, into `build/GYQE01/include/musyx/dspSlave.inc`),
so the binary is not in git. `hw_dolphin.c` is now 100% in `.text` and
`.sbss`, but stays `NonMatching`. Its `.bss` (`dsp_task`, `dram_image`,
`0x80326D40-0x80328DA0`) cannot be claimed until the common `.bss` region is
split per TU (see "Leads checked and not applied", round 4): the claim makes
the link order cyclic.

**2026-12-10:** `Musyx/synth.c` hit the same wall. All 27 functions and its
`.sbss`/`.sdata2` are at 100%, but its 13 `.bss` globals (`synthTicksPerSecond`
through `inpAuxA`, `0x8030E388-0x8030F970`) have no range in its split, so a
`Matching` flip collides with the auto `.bss` object (multiply-defined).
Adding `.bss start:0x8030E388 end:0x8030F970` was tested and reverted. dtk
reported `Cyclic dependency encountered while resolving link order:
file/aram_stack.c -> ... -> Musyx/seq.c -> Musyx/synth.c ->
auto_09_8030F970_bss`. Everything from `0x802E9F80` up to the common region
is one auto object. A claim inside it leaves an auto remainder that must
follow `synth.c`. That remainder must also precede `file/aram_stack.c`'s
common `.bss` at `0x803C6780`, and `file/aram_stack.c` is earlier in `.text`.
`synth.c` stays `NonMatching` until the high `.bss` is split per TU.
`Musyx/hw_aramdma.c` is in the same state: 12/12 functions and `.sbss` at
100%, and its `.bss` (`aramQueueLo`, `aramQueueHi`, `aramStreamBuffers`,
`0x80326430-0x80326D40`) has no range. Those objects are `static`, so a flip
links but fails all four sha1 checks (two copies, `.sbss` shifted).

Resolved the same day by marking the common region (next section): `synth.c`,
`hw_aramdma.c` and `hw_dolphin.c` now own their `.bss` and are `Matching`.

### Data for existing game units

| unit | added | evidence |
|---|---|---|
| `text/text.c` | `.data` now `0x800E8F60-0x800EE800` (was from `0x800EE6A0`) | after `handleLoadingProcess`'s jump table and a 0x1C hole come `altFontWidths` (`drawDiscErrorScreen`, `calculateTextBlockWidth`, `DrawText`), `fontWidths` (`calculateTextBlockWidth`), `discErrorDrawEntries` (`fn_8000F3E8`), `discErrorTextureFile` (`initDiscErrorTexture`) and thirteen unreferenced font tables, then `text.c`'s own jump tables; no TU between `system/rel_loader` and `text.c` has `.data`, and an earlier TU's objects cannot follow `text.c`'s |
| `system/rel_loader.c` | `.data 0x800E8F08-0x800E8F60`, `.rodata 0x800E6588-0x800E65D0` | `handleLoadingProcess`'s jump table, and the two `.rodata` objects only it reads, between `system/loader_files`'s and the next unit's |
| `ui/bezier.c` | `.sdata2 0x803CC400-0x803CC420` | the pool of `computeBezierControlPoints`/`BezierInterpolate`, noted on 2026-11-20 but not claimed |
| `file/dvd_init.c` | `.data 0x8010F420-0x8010F460` | read only by `initializeDVDSystem`, right after `SISamplingRate.c`'s |
| `frontend/start_game.c` | `.rodata 0x800E6950-0x800E6970` | `exitGameSettings`'s `"Goto Game ..."` string, between `orderchange.c`'s and `frontend/process_code_update`'s |

Not claimed: `.data 0x801000A8-0x80108AA8` (`teamManagementGraphics_initialLoad`,
`scoutFlagHelp_open`, `scoutFlagMenu`, `starMenu`) holds objects whose readers come
in the order `0x80061B9C`, `0x8006CF6C`, `0x80058050`, `0x80057C08`, so they
are globals of one or more TUs before `team_management_screens.c`'s jump
tables, not their readers' statics.

### Leads left open (2026-11-21)

- `fn_80011000` ... `attachPropToBone36` (`0x80011000-0x80011468`): no data of their
  own; `screenTextArray` and `hugeAnimStruct` only.
- `0x80040FE0-0x8004207C` (save/roster code): `.sbss memoryCardTimer` follows
  `mcard/mcard_scene`'s, but nothing ties it to either neighbour.
- `menuHeader_updateTicker`/`menuHeader_update`/`fn_80053FE8` and `.data 0x800FEB30-0x800FF540`:
  either the head of `frontend/game_setup_screen` or the tail of `graphics/camera_projection`;
  `fn_80053FE8` is called only by `updateMenuNumbers`.
- `fn_80023AA4` and `model/actor_array` (`initActorArray`) share `objinit.c`'s
  `.bss` and `actorSize`; `effects/fielder_terrain` and `resetAllFielderSplashes` share
  `effects/ball_water`'s `.bss fielderSplashes`.
- `mb_subfunc.c` (`Matching`) should own `.sbss 0x803CBD18-0x803CBD30` and
  `.bss 0x802E4CE8-0x802E5200` once its source defines them.
- `Dolphin/os/OS.c`'s `.sbss` should start at `0x803CBD40`: `BI2DebugFlag`
  (`0x803CBD44`) cannot start a TU.
- The PAD functions `fn_800A94C4` ... `fn_800A97EC`, `fn_800A84C4`,
  `diskChunkThread` ... `fn_800A7BAC` (with `.data 0x8010F460-0x80110080` and
  pool `0x803CCEC8`), `drawLoadingTipTexture` (own pool `0x803CC530`), and
  `.data 0x801000A8-0x80108AA8` (globals, see above).
- `fn_8000B9C8`, `fn_80036C88`, `fn_800C07BC`, `scoutFlagMenu_update`,
  `zMenuLoadMainPageInGame` ... `zMenuLoadMainPage`, `mcardClaimMessageBox` ... `mcardMessageBox_buttonTask`: globals
  only, no evidence either way.

## 2026-12-04 round 3

A third pass over the 87 main-DOL functions (27,512 bytes) still in `auto_*`
units, with the evidence rules of the two earlier rounds plus one more: a
function that reaches three or more of a TU's objects through one base
register shares that TU (MWCC only knows the relative layout of objects it
defines). The cross-reference was rebuilt from the split asm: every
function's `@ha`/`@l`/`@sda21` references, branch targets and base-register
offsets, every object's pointers, and the owner of each address in
`splits.txt`. Gap functions keep no C: each new unit is a `NonMatching` stub
that links from the original asm. Every check is "build `ok`, `4 files OK`,
every function of the previous report present with the same or a higher
score".

The base-register scan finds nothing new for the gaps: the only gap function
with a multi-object base is `aramWriteChunkCallback`/`diskChunkThread` on `g_DiskLoader`,
which `dvdsys.c`, `movie.c` and four other units reach the same way, so it is
one large struct, not one TU's objects.

### Batch 1: four new main-DOL units

| unit | sections | evidence |
|---|---|---|
| `ui/transition_portrait_draw.c` | `.text 0x8001FE00-0x80020048` (`drawLoadingTipTexture`), `extab 0x800059D0-0x800059D8`, `extabindex 0x80007218-0x80007224`, `.sdata2 0x803CC530-0x803CC548` | its own six-literal pool, read by nothing else, sits exactly between `model.c`'s pool (ends `0x803CC530`) and the sound unit's (`0x803CC548`); `ui/match_transition` and `ui/scene_transition` have no pool. It repeats `0.0f`/`1.0f` of `model.c`'s pool (2026-11-20), so `model.c` ends at `0x8001FE00`. Whether `pickLoadingTip` (`ui/match_transition`, after it) is in the same TU is open: the two share only the `.bss` word `sceneTransition`. |
| `mcard/mcard_message_box.c` | `.text 0x8004A328-0x8004ABD8` (`mcardClaimMessageBox`, `mcardShowMessage`, `mcardMessageBox_okTask`, `mcardMessageBox_yesNoTask`, `mcardMessageBox_buttonTask`), `extab 0x800060A0-0x800060C0`, `extabindex 0x80007C50-0x80007C80`, `.data 0x800FB5C0-0x800FB798` | `.data lbl_800FB5C0` (0x1D8, 8-aligned) is read only by `mcardShowMessage` and sits between `skyPanoramaFileDescriptor` (`0x800FB5B0`, read by `updateGameSettingsScreen` of `frontend/game_settings_update`) and `effects/hand_foot_effects`'s `.data` (`0x800FB798`). `mcardShowMessage` opens the memory-card message box on `cardCheck` (sets the state byte `+0x3E` to 1) and registers `mcardMessageBox_okTask`, `mcardMessageBox_yesNoTask` and `mcardMessageBox_buttonTask` as its draw callbacks; nothing else references those three. `mcardClaimMessageBox` is the box's acknowledge step: called with `cardCheck` by `memoryCardCheckTask`, it tests the same `+0x3E` byte and sets it to 2. The struct protocol, not a call, ties it to the unit; it has no data of its own. |
| `graphics/debug_font.c` | `.text 0x800A7AD8-0x800A7BAC` (`fn_800A7AD8`), `extab 0x80006688-0x80006690`, `extabindex 0x8000852C-0x80008538`, `.data 0x8010F460-0x80110080`, `.sdata2 0x803CCEC8-0x803CCED0` | `fn_800A7AD8` is the only reader of `.data debugFontPixels` (0xC00) and `debugFontPalette`, which follow `file/dvd_init`'s `lbl_8010F420`, and of the pool word `0x803CCEC8` (`0.0f`), between `Dolphin/gd/GDTexture`'s pool and `graphic.c`'s. `graphic.c`'s pool holds `0.0f` again, so it is not `graphic.c` (as noted on 2026-10-14). Its `.bss` (`lbl_802ECFC0`, read only by it, between `initializeDVDSystem`'s `lbl_802EAF80` and `initRenderMode`'s `drawThreadStack`) is in the right per-TU slot but cannot be claimed: dtk reports a link-order cycle through `aram_stack`/`file/disk_read`, which own `.bss` in the late `0x803C6xxx` block. |
| `system/controller.c` | `.text 0x800A9520-0x800A983C` (`fn_800A9520`, `fn_800A97D0`, `fn_800A97EC`), `extab 0x80006758-0x80006760`, `extabindex 0x80008664-0x80008670`, `.data 0x80110080-0x80110090` | `.data lbl_80110080` (0x10, 8-aligned) sits between `graphics/debug_font`'s `.data` and `mcard.c`'s jump tables. Its readers are these three (`PADRead`/`PADClamp`/rumble code) and `PrepFilesToBeLoaded`, whose own `.data` slot is at `0x800E8EE8`, far earlier; `graphic.c`, the jukebox and `initInputDevices` (the units between the two `.data` neighbours) do not read it. |

Not included, with the reason:

- `fn_800A94C4` (`PADRecalibrate` of the unplugged pads, reads only the common
  `AtBat_ButtonInput1`) is either the jukebox's tail or this PAD unit's head;
  nothing but the API it calls picks one. `initInputDevices`
  (`system/controller_init`, `PADInit`, `Matching`) may also belong to the PAD unit and
  is left alone.
- `diskChunkThread`, `diskReadCallback`, `ignoreDriveStatus` and `fn_800A7BAC` have no data of
  their own. `diskChunkThread` is the second DVD thread that `initializeDVDSystem`
  and `manageFileReadingProcess` start; `ignoreDriveStatus` (`blr`) fills
  `file/dvd_init`'s handler table `lbl_8010F420`. A pointer to a function is
  no proof of a shared TU, so both stay unowned.
- `effects/dust_window_effect`'s `.data` should start at `0x800FC398`, not `0x800FC488`:
  the three 0x50-byte `ParticleBurstParams` at `0x800FC398`/`3E8`/`438` are
  referenced only by its own pointer table `onFireParams`. The unit is
  `Matching` and declares them `extern`, so they stay unowned until its source
  defines them. `specialBatAttachSlots` (`0x800FC388`) then sits in the slot of
  a TU between `effects/foot_effect` and `effects/dust_window_effect`; both its readers
  (`updateGoombaBatAttach`, `updateSpecialBatAttach`) are in that
  window, but a named table proves nothing about which of them defines it.
  (2026-12-04: done. The three objects are defined in `effects/dust_window_effect.c` and
  its `.data` now starts at `0x800FC398`; `auto_08_800FC388_data` holds only
  `specialBatAttachSlots`.)

Result: main-DOL code in `auto_*` units 87 functions / 27,512 bytes -> 77 /
23,696. Ten functions moved, every function keeps its score.

### Batch 2: the menus REL entry, `menus/system/menu_rel.c`

`.text 0x0-0x110` of the menus REL (`fn_2_0`, `fn_2_3C`, `_epilog`, `_prolog`)
was `auto_00_00000000_text`. It becomes `menus/system/menu_rel.c` (`NonMatching`
stub), with `.rodata 0x0-0x10` and `.data 0x0-0xC8`; `menu_boot.c`'s `.data`
now starts at `0xC8`.

- **`.data`.** `menuRelUIPassSizes` (0xC0) is read only by `_prolog`, and
  `lbl_2_data_C0` only by `_prolog` and `fn_2_3C`. The next object,
  `rosterFileDescriptorMenus` (`0xC8`), is read only by `fn_2_554`
  (`menu_boot.c`), and is followed by `menu_boot`'s two jump tables
  (`0xD8`, `0x100`); a TU's jump tables come after its other data, so `0xC8`
  is `menu_boot`'s first object and the entry code's data ends there.
- **`.rodata`.** `0x0-0x10` (`lbl_2_rodata_0`, unreferenced) sits before the
  first `repHeaderData` copy (`rep_0010.c`, `0x10-0x60`). The game REL has the
  same layout inside one unit: `game_rel_entry.c` owns `.rodata 0x0-0x60`, the
  weak `dolsqrtf` statics followed by its header. So the menus entry code,
  this block and `rep_0010.c`'s header are one TU, as in the game REL (and as
  `debug/debug_menu.c`, which owns the debug REL's entry code, shows). It stays a
  separate unit because `rep_0010.c` is `Matching` and the four functions have
  no C; merging them is the next step once they do.
- **Not claimed.** `.bss 0x0-0x4` (unreferenced) and `lbl_2_bss_4` (read by
  `menu_boot.c`'s `bPressOnStadSelectScreen`, `fn_2_328`, `fn_2_554`). Menus
  `.data` units start at `4 mod 8` in many places (dtk warns about seventeen),
  so the 8-alignment rule of the main DOL does not apply in this REL, and
  nothing says whether the word at `0x0` is the entry TU's or `menu_boot`'s.
- **`0x13BA4-0x14574`** lacked a separate `.rodata` header. The six functions
  now link in `menus/captain_select/teamselect.c`. See 2026-12-12 below.

Four functions moved; every function keeps its score.

### What is left, and why (2026-12-04)

At this point 77 main-DOL functions (23,696 bytes) remained in `auto_*`
units. None of the main-DOL ones reads an
anonymous literal, a `.rodata` object or a `.data`/`.sdata` object of its
own; what they touch is common `.bss` (`hugeAnimStruct`, `g_TeamManagement`,
`cardCheck`, `g_DiskLoader`, ...) or named globals, which say nothing about
TU membership. One more test came up empty: with `-inline auto` (not
deferred), MWCC inlines a small leaf into later callers in its own TU, and
no established game unit `bl`s an earlier leaf of 0x40 bytes or less (the
hits are `Dolphin/gd/GDTexture`, built with another compiler, and asm units), but
no gap function is such a leaf with a later caller next to it. Per range:

- `fn_80011000` ... `attachPropToBone36`, `fn_80023D4C` ... `fn_80023F0C`,
  `fn_80048820`/`fn_80048BEC`, `gameSettings_noOp`, `resetGameSettingsToDefaults`, `resetCharGridTransitions`,
  `fn_80052634`, `scoutFlagMenu_update`, `zMenuLoadMainPageInGame` ... `zMenuLoadMainPage`,
  `fn_80062948`, `magikoopaMirrorBoneCallback`/`setMagikoopaMirrorCallback`, `loadDefaultMinigameRecords`,
  `startBootScenes`, `fn_8006C398`, `fn_8006C488`, `scoutFlagHelp_update`/`scoutFlagHelp_open`,
  `fn_800BD478`, `fn_800C07BC`, `fn_8000B9C8`, `fn_80036C88`,
  `isLoadingTransitionActive`/`fn_8002024C`, `fn_80021188`/`fn_800211BC`,
  `fn_80021AA0`/`fn_80021AC0`/`fn_80021AC4`: no data of their own; callers
  only. `loadDefaultMinigameRecords` reads four unowned `.data` objects
  (`lbl_800E869C`, `defaultMinigameScores`, `defaultToyFieldScores`, `defaultGrandPrixScores`), but they
  sit in the first `.data` block, before `system/loader_files`'s, so they belong
  to a TU linked before `0x800096DC` and are `extern` here.
- `0x80040FE0-0x8004207C`: `.sbss memoryCardTimer`, read only by the
  counter getter/setter `fn_8004157C`/`fn_800415A0`, is theirs and comes right
  after `mcard/mcard_scene`'s `.sbss`, but that fits both "tail of
  `mcard/mcard_scene`" and "a TU of its own". `fn_8004153C` writes the three
  `.sbss` words at `0x803CBC48`, whose slot is far earlier (after the sound
  unit's), so they are globals of another TU. The functions now have C in
  `src/main/mcard/save_data.c`.
- `paratroopaMirrorBoneCallback`, `setParatroopaMirrorCallback`, `setParagoombaMirrorCallback`, `donkeyKongMirrorBoneCallback`, `setDonkeyKongMirrorCallback`,
  `resetAllFielderSplashes`: `.sdata paratroopaFlipAxes`, read only by `paratroopaMirrorBoneCallback`, sits after
  `sound/menu_music`'s `.sdata` (`menuMusicStartVolume` and the byte after it,
  which that `Matching` unit does not claim) and before `effects/ball_water`'s,
  which fits this gap or the tail of `model/bone_matrix`. The worker/wrapper
  pairs (`magikoopaMirrorBoneCallback`/`setMagikoopaMirrorCallback`, `paratroopaMirrorBoneCallback`/`setParatroopaMirrorCallback`,
  `donkeyKongMirrorBoneCallback`/`setDonkeyKongMirrorCallback`) share a template, not data.
- `updateBowserJrHandParts`, `hideBowserJrSpareHandPart`, `updateSpecialBatAttach`,
  `initSpecialHandBones`: see batch 1 (`specialBatAttachSlots`).
- `menuHeader_updateTicker`, `menuHeader_update`, `fn_80053FE8`: `menuHeaderUIRecords` (read only by
  `fn_80053FE8`) and `menuHeaderScreens` (shared with the menus REL and four other
  units) are both addressed by their own symbols, so the base-register rule
  does not apply; head of `frontend/game_setup_screen` or tail of `graphics/camera_projection`, as on
  2026-11-21.
- `pushTitleSoundGroup`, `demoOverlay_removeWhenEnded`, `demoOverlay_showWhenRunning`: `frontend/boot_scenes`'s own `.data`
  object `titleSoundGroupRequest` (reached off that unit's `videoModeInterlaced` base by
  `bootScenes_load`) holds a pointer to `pushTitleSoundGroup`, and `fn_80069B68` calls
  `demoOverlay_showWhenRunning`, which calls `demoOverlay_removeWhenEnded`. Taking them would also take
  `endDemo` (`frontend/end_demo`, `Matching`) between them, and a function
  pointer or a call proves no shared TU, so they stay out.
- `fn_800A6870`, `aramWriteChunkCallback`, `fn_800A68D4`, `fn_800A750C`,
  `diskChunkThread`, `diskReadCallback`, `ignoreDriveStatus`, `fn_800A7BAC`, `fn_800A84C4`,
  `fn_800A94C4`: only the shared `g_DiskLoader`/`lbl_803C7420` structs and
  `AtBat_ButtonInput1`; see batch 1.
- `fn_80023AA4`: it and `initActorArray` each fill one of `objinit.c`'s two
  `.bss` pools (`0x8017EB40`, `0x8017EBB0`) that `objinit.c`'s
  `initHandItemActorEntry`/`initCharacterActorEntry` allocate from, and
  `actorSize` (written by `initActorArray`) is packed with `objinit.c`'s
  `.sbss` word `0x803CBC58` (read only by `initHandItemActorEntry`). Strong hints that
  `0x80022DAC-0x80023B90` is one TU, but each object is also reachable as a
  global, and `model/actor_array` is `Matching`.

## 2026-12-08 round 4

A fourth pass over the 77 main-DOL functions (23,696 bytes) left in `auto_*`
units, after the data round (`386ffcd..6c9969f`) put most `.data`, `.sdata`,
`.sbss` and `.bss` into C-owned ranges. The cross-reference of round 3 was
rebuilt from the current split asm and `symbols.txt`, and every unowned data
object was listed with its readers and the owner of each reader. The evidence
rules are those of round 3. The new test this round is the one the data round
made possible: an unowned data object whose only readers are gap functions,
sitting in a hole between two owned ranges whose order fits the gap's place in
`.text`. The object then belongs to the TU of its reader. This is the same
evidence that created `mcard/mcard_message_box.c` and `graphics/debug_font.c` in round 3.
Each check is: build `ok`, `4 files OK`, and every function of
`rep_n2v.json` present with the same or a higher score.

### Batch 1: three gap units that own the data only they read

| unit | sections | evidence |
|---|---|---|
| `mcard/save_data.c` | `.text 0x80040FE0-0x8004207C` (`fn_80040FE0`, `fn_80041074`, `fn_80041150`, `fn_80041348`, `fn_8004153C`, `fn_8004157C`, `fn_800415A0`, `fillChallengeOpponentRoster`), `extab 0x80005FB0-0x80005FD8`, `extabindex 0x80007AE8-0x80007B24`, `.sbss 0x803CBCC0-0x803CBCC8` | `.sbss memoryCardTimer` (8 bytes, 8-aligned) is read only by the getter/setter pair `fn_8004157C`/`fn_800415A0`. It sits between `mcard/mcard_scene`'s `.sbss` (ends `0x803CBCC0`) and `team_management/team_management`'s (starts `0x803CBCC8`). No unit between those two in `.text` owns `.sbss`, so the order fits. |
| `frontend/menu_header.c` | `.text 0x800531D0-0x800542C4` (`menuHeader_updateTicker`, `menuHeader_update`, `fn_80053FE8`), `extab 0x80006228-0x80006240`, `extabindex 0x80007E9C-0x80007EC0`, `.data 0x800FEB30-0x800FEF70` | `.data menuHeaderUIRecords` (0x440, 8-aligned) is read only by `fn_80053FE8`. It sits between `model/actor_fade`'s `.data` (ends `0x800FEB30`) and the shared `menuHeaderScreens`, which comes before `frontend/game_setup_screen`'s `.data` (`0x800FF540`). `menuHeaderScreens` is not claimed. Its readers are the three gap functions, `gameSetup_startControlsOpen` (`frontend/game_setup_screen`), `SetMenuNumber`, `controlOptionsScreen`, `gameSettingsControllerInputs` and `exitGameSettings`, so it is a global of one of them. |
| `model/bone_callbacks.c` | `.text 0x80063718-0x80063958` (`paratroopaMirrorBoneCallback`, `setParatroopaMirrorCallback`, `setParagoombaMirrorCallback`, `donkeyKongMirrorBoneCallback`, `setDonkeyKongMirrorCallback`, `resetAllFielderSplashes`), `extab 0x80006428-0x80006440`, `extabindex 0x8000819C-0x800081C0`, `.sdata 0x803CB890-0x803CB898` | `.sdata paratroopaFlipAxes` (8 bytes, 8-aligned) is read only by `paratroopaMirrorBoneCallback`. It sits after `sound/menu_music`'s unclaimed `.sdata` (`menuMusicStartVolume` and the 7 bytes after it, `0x803CB888`) and before `effects/ball_water`'s (`0x803CB898`). `effects/fielder_terrain` is `Matching` and has no data, so the object is not its. |

What these units do not settle: in each case the data proves only that the
reader and the object are in one TU. The edge on the neighbour side is still
open. `mcard/save_data` may be the tail of `mcard/mcard_scene`.
`frontend/menu_header` may be the tail of `graphics/camera_projection` or the head of
`frontend/game_setup_screen`. `model/bone_callbacks` may be the tail of `model/bone_matrix`.
All of those neighbours are `NonMatching`, so a later merge costs nothing;
round 3 gave the same caveat for `graphics/debug_font`. Each unit takes its whole
`auto_*` range, because no function inside the range has evidence for a
boundary.

Result: main-DOL code in `auto_*` units goes from 77 functions / 23,696 bytes
to 60 / 14,528. Seventeen functions moved, and every function keeps its
score.

### Leads checked and not applied

- **The HVQM4 tables, `.bss 0x80328DA0-0x803297E0`** (`lbl_80328DA0`,
  `lbl_80328FA0`). Only `HVQM4/hvqm4dec` functions read them. They start
  right where `Musyx/hw_dolphin.c`'s `dram_image` ends, and the four MusyX
  units after `hw_dolphin` in `.text` (`hw_memory`, `reverb_fx`, `reverb`,
  `chorus_fx`) read no `.bss` past `dram_image` (`hw_memory` reads only
  `salHooks`, `0x80326420`). So the evidence puts them in
  `HVQM4/hvqm4dec`, the last code in the DOL, and not in an earlier file.
  The link-order cycle has another cause. Everything from `g_TeamManagement`
  (`0x803297E0`) to the end of `.bss` is common `.bss`: globals read from all
  over `.text` (`g_TeamManagement`, `inMemRoster`, `hugeAnimStruct`,
  `cardCheck`, `menuNumber`, ...), laid out again per TU in link order
  (`charSelectStruct` for `frontend/character_select`, `cameras` for
  `graphics/camera_projection`, ..., `cullFrustums` for the frustum unit). Four units
  own `.bss` in that region without the `common` flag: `aram_stack`
  (`0x803C6780`), `file/disk_read` (`0x803C6990`), `C3/control/frustum.c`
  (`0x803CB1FC`) and `C3/skinning/SKNControl.c` (`0x803CB6FC`). Each of them
  is earlier in `.text` than `HVQM4/hvqm4dec`, so a non-common claim at
  `0x80328DA0` makes the order cyclic. Test: marking those four ranges
  `common` and giving `HVQM4/hvqm4dec` `.bss 0x80328DA0-0x803297E0` removes
  the cycle, but the sha1 check fails. The rest of the common region is
  unowned and stays in non-common `auto_*` units, and the linker places all
  common `.bss` after those, so for example `gDataDecompressorValues` moved to
  `0x803C698C` and `cullFrustums` to `0x803CEFF4`. The change was taken back.
  Claiming these tables needs the whole common region from `0x803297E0` split
  into per-TU `common` ranges first. The same fix would also free
  `graphics/debug_font`'s `.bss` (`lbl_802ECFC0`) and the other objects of the
  second per-file `.bss` block (`0x802E9F80-0x80328DA0`), which is one
  `auto_*` object today.
- **`pushTitleSoundGroup`.** `frontend/boot_scenes`'s `.data` `titleSoundGroupRequest` is
  `{0x2F, pushTitleSoundGroup, 0}`, a script entry with a callback (`bootScenes_load`
  reaches it at `videoModeInterlaced+0x168`). A function pointer is no proof of a
  shared TU. Even with that proof, `endDemo` (`frontend/end_demo`,
  `Matching`) lies between the two. `frontend/boot_scenes`'s `.sbss`
  `demoOverlayScene` is also read by `endDemo`. That fits either "`endDemo` is in
  this TU" or "`demoOverlayScene` is a global". Neither can be acted on while
  `endDemo` is a separate `Matching` unit. `demoOverlay_removeWhenEnded`/`demoOverlay_showWhenRunning` (called
  only from `fn_80069B68`) have callers only.
- **`specialBatAttachSlots` (`0x800FC388`).** It is alone in its slot now:
  `effects/foot_effect`'s `.data` ends with its two jump tables, and
  `effects/dust_window_effect`'s `.data` starts at `0x800FC398`. So it belongs to a TU in
  `0x8004B6EC-0x8004BEB0`. Its two readers, `updateGoombaBatAttach`
  (`model/hand_items`) and `updateSpecialBatAttach` (gap), are twins: both call
  `setHandModelAttached`/`getHandTrackFlags`, and both are called from
  `updateSpecialCharacterParts`/`fn_8001D2D4` (`model.c`), as is `updateBowserJrHandParts`. Likewise,
  `hideBowserJrSpareHandPart` and `initSpecialHandBones` are both called from
  `setupCharacterModel`/`fn_80017DBC`. That pattern suggests one TU for the whole
  `0x8004B6EC-0x8004BEB0` window around `model/hand_items`. But the table is a
  named global that either function can define, and the rest is caller
  evidence, so nothing was merged.
- **`.data 0x801000A8-0x80108AA8`** (five unowned objects before
  `team_management_screens.c`'s jump tables). Their readers are
  `teamManagementGraphics_initialLoad` (`team_management/team_management_load`), `scoutFlagHelp_open`,
  `scoutFlagMenu` (`team_management/scout_flag_menu`) and `starMenu` (`team_management/star_menu`,
  `Matching`), and the objects are laid out in that order, not in `.text`
  order. So they cannot each be their reader's. They are one TU's data (that
  TU is somewhere in `0x80057C08-0x80061B9C`), read as `extern` elsewhere.
  `scoutFlagHelp_open` comes after `challenge_progress.c`, whose `.data` starts at
  `0x80109420`, so `scoutFlagHelpUIRecords` is not its. Nothing here places
  `scoutFlagMenu_update` or `0x80058644-0x80059458`.
- **`lbl_802D4B00`** (the 64 KB `.bss` buffer in `mcard/mcard_scene`'s
  first-block slot) is read by `fn_80041150` as well as by seven
  `mcard/mcard_scene` functions. That fits "`mcard/save_data` is the tail of
  `mcard/mcard_scene`" but does not prove it: the buffer may be the head of the
  next TU's `.bss`, or a global.
- **`fielderSplashes`** (first-block `.bss` after `frontend/game_setup_screen`'s) is read by
  `resetAllFielderSplashes` (now `model/bone_callbacks`), `resetFielderSplashState`
  (`effects/fielder_terrain`, `Matching`, no data) and `updateFielderSplash`
  (`effects/ball_water`). It belongs to `model/bone_callbacks` or `effects/ball_water`,
  and nothing picks one.
- The `g_DiskLoader` base: since the data round, `diskChunkThread` reaches
  `g_DiskLoader`, `currentReadPtr` and `lbl_803C7408` through one base. But
  `dvdsys.c` (five functions), `movie.c` and four more units do the same.
  These are common `.bss`, so it is one struct, as in round 3.

Data-only leads for existing units, not applied because they are not code
assignments: `.sbss lbl_803CBC58` is read only by `objinit.c`'s
`initHandItemActorEntry` and sits just before `system/progressive_mode`'s `.sbss`.
`.sbss lbl_803CBCF0` is read only by `gameSettingsControllerInputs`
(`frontend/game_settings_input`) and sits between `graphics/gx_perf_overlay`'s `.sbss` and
`effects/hand_foot_effects`'s.

### What is left, and why (2026-12-08)

At this point 60 main-DOL functions (14,528 bytes) remained in `auto_*`
units. Apart from the leads above,
none of them reads an anonymous literal, a `.rodata` object, a jump table or
a `.data`/`.sdata`/`.sbss` object of its own. What they touch is common
`.bss` or globals that belong to other TUs. Per range:

- `fn_8000B9C8`; `fn_80011000` ... `attachPropToBone36`; `isLoadingTransitionActive`/`fn_8002024C`;
  `fn_80021188`/`fn_800211BC`; `fn_80021AA0`/`fn_80021AC0`/`fn_80021AC4`;
  `fn_80023D4C` ... `fn_80023F0C`; `fn_80036C88`; `fn_80048820`/`fn_80048BEC`;
  `gameSettings_noOp`; `resetGameSettingsToDefaults`; `resetCharGridTransitions`; `fn_80052634`;
  `scoutFlagMenu_update`; `zMenuLoadMainPageInGame` ... `zMenuLoadMainPage`; `fn_80062948`;
  `magikoopaMirrorBoneCallback`/`setMagikoopaMirrorCallback`; `startBootScenes`; `fn_8006C398`; `fn_8006C488`;
  `scoutFlagHelp_update`/`scoutFlagHelp_open`; `fn_800BD478`; `fn_800C07BC`: callers and
  common `.bss` only (unchanged from round 3).
- `fn_80023AA4`: writes `objinit.c`'s first-block `.bss` pool `handItemActorBuffers`,
  as in round 3. A strong hint that it is `objinit.c`'s tail, but the pool is
  reachable as a global.
- `updateBowserJrHandParts`, `hideBowserJrSpareHandPart`, `updateSpecialBatAttach`,
  `initSpecialHandBones`: see `specialBatAttachSlots` above.
- `loadDefaultMinigameRecords`: its four `.data` objects are in the first `.data` block,
  before `system/loader_files`'s. That block is one TU of initialised globals
  (`g_d_GameSettings`, `inningSetting`, `streamDescriptors`,
  `relFileTable`, ...), whose readers come from all over `.text`.
- `pushTitleSoundGroup`, `demoOverlay_removeWhenEnded`, `demoOverlay_showWhenRunning`: see above.
- `fn_800A6870` ... `fn_800A7BAC`, `fn_800A84C4`, `fn_800A94C4`: only the
  common `g_DiskLoader`/`lbl_803C7420`/`AtBat_ButtonInput1`.
- The menu functions at `0x13BA4-0x14574` use the shared `capSelectState`
  (`.bss`) and main-DOL globals. They now belong to `teamselect.c`.

## 2026-12-10: gap functions placed by default

The evidence search above (rounds 3 and 4) left 60 main-DOL functions in
`auto_*` units with no evidence either way. To get them drafted, they are now
placed by a default rule rather than evidence. **These placements are not
evidence-backed boundaries.** If a later lead shows a function belongs
elsewhere, move it.

Rules, in order:

1. Evidence wins where it exists.
   - `fn_80011000` ... `attachPropToBone36` go to `model.c`. Their only data is
     `hugeAnimStruct` (model's), and `text_init.c` before them is `Matching`.
     Drafting showed this holds only from `getAnimObjectActor` (`0x800111D8`) on.
     `fn_80011000`, `fn_80011140` and `fn_800111B4` touch only
     `screenTextArray`/`TextBank` (font-page textures, block clear, TextBank
     relocation), so they look like the tail of `text_init.c`. They stay in
     `model.c` until they match, because `text_init.c` is `Matching`.
   - `fn_80023AA4` goes to `objinit.c`, whose `.bss` pool it writes.
   - `scoutFlagHelp_update`/`scoutFlagHelp_open` stay out of `challenge_progress.c` (menu
     glue, see above). The next unit is the Dolphin SDK, so the pair gets its
     own unit, `frontend/menu_graphics_load.c`.
2. Default: no evidence, so the function goes to the unit **before** it.
3. If the unit before is `Matching` and the one after is `NonMatching` game
   code, the function goes to the unit **after** it. Extending a `Matching`
   unit with undrafted code would break the build.
4. If both neighbours are `Matching`, the split is left alone for now. The
   function is drafted into the unit before it (rule 2), and the split is
   extended only once it matches, so the unit stays `Matching`.

| functions | unit | rule |
|---|---|---|
| `fn_8000B9C8` | `ui/ui_keyframe` | 2 |
| `fn_80011000`, `fn_80011140`, `fn_800111B4`, `getAnimObjectActor`, `selectToyFieldActor`, `attachPropToBone36` | `model` (head) | 1 |
| `isLoadingTransitionActive`, `fn_8002024C` | `ui/match_transition` | 2 |
| `fn_80021AA0`, `fn_80021AC0`, `fn_80021AC4` | `file/character_files` (head) | 3 |
| `fn_80023AA4` | `objinit` | 1 |
| `fn_80023D4C`, `vecRingPrev`, `fn_80023DFC`, `vecRingPush`, `fn_80023EEC`, `fn_80023F0C` | `sub` (head) | 3 |
| `fn_80036C88` | `spani_default` | 2 |
| `gameSettings_noOp` | `frontend/game_settings_values` (head) | 3 |
| `resetGameSettingsToDefaults` | `frontend/game_settings_values` | 2 |
| `updateBowserJrHandParts`, `hideBowserJrSpareHandPart` | `model/hand_items` (head) | 1, moved after drafting |
| `updateSpecialBatAttach`, `initSpecialHandBones` | `model/hand_items` | 2 |
| `resetCharGridTransitions` | `frontend/character_select` | 2 |
| `fn_80052634` | `graphics/camera_projection` (head) | 3 |
| `scoutFlagMenu_update` | `team_management/scout_flag_menu` (head) | 3 |
| `zMenuLoadMainPageInGame`, `zMenuLoadStarMovesPage`, `zMenuLoadMainPage` | `team_management/z_menu` | 2 |
| `magikoopaMirrorBoneCallback`, `setMagikoopaMirrorCallback` | `effects/terrain_effects` | 2 |
| `loadDefaultMinigameRecords` | `effects/ball_water` | 2 |
| `fn_800A6870`, `aramWriteChunkCallback`, `fn_800A68D4` | `file/disk_read` | 2 |
| `fn_800A750C` | `dvdsys` | 2 |
| `diskChunkThread`, `diskReadCallback`, `ignoreDriveStatus` | `file/dvd_init` | 2 |
| `fn_800A7BAC` | `graphics/debug_font` | 2 |
| `graphicPreRetraceCallback` | `graphic` | 2 |
| `fn_800A94C4` | `system/controller` (head) | 3 |
| `fn_800BD478` | `model/actor_draw_table` (head) | 3 |
| `scoutFlagHelp_update`, `scoutFlagHelp_open` | new `frontend/menu_graphics_load` | 1 |

Each unit's `extab`/`extabindex` ranges were extended over the moved
functions' entries; all were contiguous.

`updateBowserJrHandParts`/`hideBowserJrSpareHandPart` first went to `effects/foot_effect` (rule 2) and were
moved to `model/hand_items` once drafted. They are Bowser Jr bat-part
handlers: they use the same `CharacterStateActor` fields and
`getHandTrackFlags` as that unit, and `model.c` calls them from the same
per-character switches as its Goomba handler. `effects/foot_effect` is an
impact-effect spawner and shares nothing with them.

Both neighbours `Matching` (rule 4). Each was drafted into the unit before
it, and that unit's split was extended only once the function matched, so
every unit stays `Matching`:

| functions | unit | placement evidence |
|---|---|---|
| `fn_80021188`, `fn_800211BC` | `ui/scene_transition` | none |
| `fn_80048820`, `fn_80048BEC` | `team_management/create_team_management_pregame` | none (debug-menu input handler and draw pass) |
| `fn_80062948` | `sound/menu_sound` | weak, for the next unit: it requests the voice-2 stop that `sound/menu_music` consumes |
| `pushTitleSoundGroup` | `mb_subfunc` | none |
| `demoOverlay_removeWhenEnded`, `demoOverlay_showWhenRunning` | `frontend/end_demo` | `demoOverlay_removeWhenEnded` waits for the value `endDemo` (this unit) sets; `demoOverlay_showWhenRunning` is referenced only from `frontend/boot_scenes` (weak, for the next unit) |
| `startBootScenes` | `frontend/boot_scenes` | strong: it starts `bootScenes_load`, defined in this unit |
| `fn_8006C398` | `frontend/stat_rating` | fills the record layout this unit's `calcGrandPrixPoints`/`calcGrandPrixTotal` read |
| `fn_8006C488` | `effects/frame_effect_hooks` | none (empty function) |

`fn_800C07BC` (`0x800C07BC-0x800C0A8C`, a stable merge sort) was placed
in its own unit `system/merge_sort.c` on 2026-12-11 (user decision:
nothing ties it to `graphics/texture_header`), with its extab/extabindex lines and
`-cpp_exceptions on`.

## menus: `text_5597C.c` merged into `dictionary.c` (2026-12-10)

After this merge `dictionary.c` covered `.text 0x54BB0-0x579B4` and `.data 0x208A0-0x20BEC`.
The 17 functions of the former `text_5597C.c` are `fn_2_54BB0`'s row-widget
callbacks: it installs them in its row tables and calls `dictionary_getSelectedCategory`. Their
five jump tables start at `.data 0x208F4`, 4 mod 8, straight after
`fn_2_54BB0`'s `0x54`-byte table. As a separate unit, MWCC aligned that
`.data` to 8, and menus.rel came out 8 bytes long when it was flipped. In one
unit the tables follow with no gap (844 bytes on both sides). The merged
unit stays `NonMatching` until `fn_2_54BB0` (86.64%) matches.

## The options / settings gap in the menus REL (2026-10-21)

`.text` `0x194BC-0x1A4C8` (13 functions, `auto_00_000194BC_text`) sat between
`captain_select/captain_model_load.c` (`.rodata 0x568-0x5F0`) and `menu_tables_init.c` (`.rodata 0x730-`).
Between them are four header-only units, `rep_05F0`, `rep_0640`, `rep_0690` and `rep_06E0` (one 0x50
`repHeaderData` table each, no `.text`), so by the method above the gap holds up to four TUs. The gap
references no `.rodata` of its own (no float constants), so the test cannot place a boundary by
constants; the boundaries come from the call graph, the `.data` ownership and the inlining pattern.

Result: **three code units and one code-less table**, paired in order.

| header-only unit | `.text` | `.data` | became |
|---|---|---|---|
| `rep_05F0` | `0x194BC-0x19F2C` | `0x2798-0x2B78` (debug-menu table, labels, jump table) | `options_screen.c` |
| `rep_0640` | `0x19F2C-0x1A1B4` | none | `model_state_reset.c` |
| `rep_0690` | `0x1A1B4-0x1A4C8` | `0x2B78-0x2E40` | `after_match.c` |
| `rep_06E0` | none | none | stays a header-only unit (the code-less TU) |

Evidence, in the order it carries weight:

- **`0x194BC-0x19F2C` is one TU.** `fn_2_197AC` and `optionsScreen` contain, expanded inline, the bodies of
  `options_saveSettings`, `options_revertSettings`, `options_haveSettingsChanged` and `options_loadCurrentSettings`; none of those four, nor `options_setActorLight` or the empty
  `fn_2_195D8`, is called or referenced by name anywhere in the REL. They are the out-of-line copies of inlined
  helpers (the "inlined and also kept standalone" case in [matching/inlining.md](matching/inlining.md)), and a helper can only be inlined
  where its definition is visible, so the callers and the helpers are one TU. The unit's only `.data` is the
  jump table of `optionsScreen`'s switch (`jumptable_2_data_2B5C`, targets `optionsScreen+0x38..0x1E0`), which is
  the last object before the next debug-menu table.
- **`clearModelState` and `afterMatchScreen` are different TUs from the options screen.** The 0x2C4-byte
  debug-menu text table at `.data 0x2B78` follows the jump table directly, and `afterMatchScreen` reads
  `afterMatchClearColor`, the first object after that table (a zero `GXColor`, the `GXSetCopyClear` colour). So the
  options jump table ends one TU's `.data` and `afterMatchScreen` starts the next one's. `.data 0x2E40` onward
  is read by units far later in the REL (`0x4C9E0`, `0x6826C`), so the new unit takes `0x2B78-0x2E40` only; the
  rest stays unowned.
- **`clearModelState` is a TU of its own (weak).** It is the only function in the gap that is called from other
  units (`main_menu.c`, `teamselect.c`, `character_select/character_select.c`, always as a plain `bl`), uses no `.data` and shares no
  inlined helper with either neighbour. Merging it into `after_match.c` would leave two code-less tables
  instead of one; there is no evidence either way beyond that count.
- **`afterMatchScreen`, `fn_2_1A2AC`, `challenge_applyResultAndCheckCleared`** share `changeScene(3, 6)`, `sceneTransition`,
  `lbl_2_bss_1A82xx` (the challenge screen's working blocks) and the file-select state; kept together.

### Settled later the same day: the options screen is its own TU

The first pass left open whether `0x194BC-0x19F2C` was the tail of `captain_model_load.c`. It is not:

- **dtk had merged three objects into `captainAnimHandSeqs` (0x3C8).** Its first 4 bytes (`00 01 02 00`) are
  the table `captainSelectLoad_playModelAnim` indexes. At `0x2798`, which is 8-aligned, a byte-identical copy of the 0x2C4-byte
  debug-menu table begins (the same bytes as the copy at `0x1E28`). Then come 0x100 bytes of
  options labels, `char[8][0x20]` = "MUSIC", "SOUND", "VIBRATION", "MONAURAL", "STEREO", "SURROUND", "ON",
  "OFF": exactly the options screen's three items and their values. The jump table at `0x2B5C` follows.
- **A debug-menu table always opens a TU's `.data` in this block.** That holds at `0x180` (main_menu), `0x720`
  (character select), `0x1000` (stadium select), `0x15C8` (teamselect), `0x19E8` (captain_select), `0x1E28`
  (captain_model_load), `0x2798` (options) and `0x2B78` (challenge file select). Every one of these addresses is
  8-aligned, and MWCC gives every object's `.data` 8-byte alignment (checked on our objects). Where the end of
  the previous TU is not 8-aligned, there is a pad (`0x1E24`, `0x19E4`). Code never reads the table's
  own contents. Its address appears only as the pooled base for the statics after it (`main_menu` at
  `debugMenuText_mainMenu + 0x2C4..`, `captain_select` at `debugMenuText_captainSelect + 0x418..`). So it is most likely a static from a
  header that each of these TUs includes, emitted whether or not it is used.
- So `.data 0x2798-0x2B78` is one TU: table, its own option labels, then its jump table. Its code is the options
  screen, and `captain_model_load.c`'s `.data` ends at `0x2798`. That settles the question with high confidence.
  The jump-table placement alone (4-aligned `0x2B5C`, directly after another unit's statics) was misleading:
  the "statics" before it were the options TU's own.
- The other three kinds of evidence asked for agree, but none of them would decide it alone. *Inlining:* nothing
  is inlined across `0x194BC`. The options code inlines only its own helpers (`options_saveSettings`/`19520`/`19554`/`19778`).
  captain_model_load's uncalled `captainSelectLoad_checkModelAnimsSettled`/`fn_2_18650`/`captainSelectLoad_updateModels` are inlined into its own functions, and its uncalled
  `captainSelectLoad_applyVisibleActorAnims`/`fn_2_1937C` read its float pool, while the options code uses no `.rodata` at all. *Pooled bases:* neither side reads the other's `.data` or `.bss` (`lbl_2_bss_1033C` against
  `lbl_2_bss_100B8`/`1224`/`1228`/`122C`), and neither uses pooled offsets into the other. *Call graph:* no call
  crosses the boundary in either direction.
- **Changes:** `options_screen.c` `.data` became `0x2798-0x2B78`, and it defines the table and the labels (`debugMenuText_optionsScreen`,
  `optionsScreenLabels`). `captain_model_load.c` got `.data 0x1E28-0x2798`, defined in C. `captainModelScreenOffsets` (0x324) was
  also two objects: the two team model positions (`f32[2][3]`), then an unreferenced 0x30C-byte table of u16/u8
  indices and f32 scales (`lbl_2_data_2110`, kept as raw words). Both `.data` sections are 100%.

**Which table is code-less, and `model_state_reset.c`.** Options keeps `rep_05F0`: it is the first TU after
captain_model_load (`0x568`-`0x5F0`, which closes with that unit's float pool), and the options TU is now confirmed.
Two code units remain, `clearModelState` (`0x19F2C`) and the challenge file select (`0x1A1B4`), and three tables
(`0x640`, `0x690`, `0x6E0`). None of the three code units uses a `.rodata` constant, and a code-less TU leaves
nothing in `.text` or `.data`. So which table is the code-less one cannot be read from the binary.
`rep_06E0` stays header-only by convention (it is last), at low confidence. `model_state_reset.c` stays its own TU
(weak, unchanged). It has no `.data`, inlines nothing and is inlined nowhere, and it is called with `bl` from
`afterMatchScreen`. In this REL, single-call functions of `0x19C` bytes and more stay out of line even
within one TU (`fn_2_195DC` and `fn_2_197AC` in `optionsScreen`), so that call does not show it is in another
TU. Folding it into `options_screen.c` or `after_match.c` would be equally consistent. In that case two
of the three tables would be code-less.

## The character-select / stadium boundary, and teamselect / captain_model_load (2026-10-21)

**`text_110B0.c` was two TUs.**

- `teamSelectScreenMain` (`0x110B0-0x112F4`) belongs to the character-select TU (`character_select/character_select.c`). The evidence is
  high. *(a)* Its jump table `0xFDC` is the last of that TU's `.data` run. That run is the debug-menu table at
  `0x720`, `MenuCommonTexFiles_text0323C`, `lbl_2_data_E14`/`E64`/`E88`, then the jump tables of `css_updateLineupEditor`
  (`EAC`-`F20`), `css_moveLineupCursor` (`F44`-`FB8`) and `teamSelectScreenMain` (`FDC`), ending at `0x1000`. A new TU's
  debug-menu table starts at `0x1000`. *(b)* Its case 1 is instruction for instruction the body of `fn_2_86EC`, a css function
  that nothing calls. That function is the standalone copy of an inlined helper, so the two are in one TU. Written as
  a plain `fn_2_86EC()` call, MWCC inlines it and the function is 100%. *(c)* It shares the global `.bss`
  (`lbl_2_bss_F468`, `100B4`) with the css code. Of its five single-call callees, `cssChangeScreens`,
  `cssSelectCPUDifficulty`, `characterSelectScreenControlable` and `css_loadScreen` are too large to inline, as in
  the target. `css_updateStartMatchConfirm` is small enough to inline and the target calls it, so it needs
  `#pragma dont_inline`. That is some evidence that it is in a unit of its own; [file_notes.md](file_notes.md) has
  the rest, for and against.
- **`stadium_select.c`** (`0x112F4-0x12238`, now `0x112F4-0x11EA8`) takes `.data 0x1000-0x15C8`: debug-menu table, a 0x28-byte table and a
  0x20-byte object, `cursorToStadIDMapping` (6 bytes), 16 stadium file descriptors, twelve stadium/scene names, and the
  jump table of `selectStadiumScreen`. It also takes `.rodata 0x3E8-0x438`, the former `rep_03E8`: it is the last
  table before teamselect's `0x438`, and the stadium code uses no constants, so only order places it (medium).
  `.text`, `.data` and `.rodata` are 100% (`stadiumSelectControls` matched 2026-12-21), and the unit is
  Matching. It reads only global `.bss`.
- **The other tables in this stretch.** `rep_0318` belongs to the css TU (high). Its 0x30 bytes after the table are
  ten short strings, and the only pointers to them are in `lbl_2_data_E14`, inside the css TU's `.data`. That fits:
  the menu REL builds with `-str readonly`, so string literals go to `.rodata`. It is now part of
  `character_select/character_select.c`. `rep_0398` (now `stadium_select/empty_file_4.c`) is unexplained. It is either
  code-less or the table of a second TU inside `0x323C-0x112F4` that has neither a debug-menu table nor a `switch`.

**`teamselect.c` owns `.data 0x15C8-0x19E4`** (high): the debug-menu table at the 8-aligned `0x15C8`, a 0x28-byte
table, the same 16 stadium file descriptors, then its jump table `0x19B4`, followed by the pad to captain_select's `0x19E8`.
It had only the jump table and scored 0%. It is now 95.44%; the rest is that table's targets in the unmatched
`captainSelectScreen_manager`.

**`.text 0x16870-0x16A98` is the head of `captain_model_load.c`** (high). `captainSelectLoad_updateModels` is uncalled. It is the
out-of-line copy of the block that `fn_2_188EC` runs `if (STATE[0x19])`, and it contains inlined copies of `fn_2_18650`
and `captainSelectLoad_checkModelAnimsSettled`, both captain_model_load functions. Calling it from `fn_2_188EC` reproduces the target's inlining
(99.44 -> 99.68). The four leaf accessors after it (`captainSelect_getShowModelOnLoad`, `captainSelect_setShowModelOnLoad`, `captainSelect_isModelVisible`, `captainSelect_setModelVisible`, 5-9
instructions) are `bl`'d from `captain_select.c`, `teamselect.c` and `character_select/character_select.c`. By the leaf rule
(`-inline deferred` inlines such leaves within their own TU), that keeps them out of `captain_select`'s TU, so they
stay with `captainSelectLoad_updateModels`. All five are drafted: four at 100%, `captainSelectLoad_updateModels` at 99.51%.

**Captain-select debug menu.** `menus/captain_select/debug_unlocks.c` (part of `teamselect.c` since the European release was matched) now owns
`.text 0x13BA4-0x14574`. The neighbouring `.rodata` ranges each contain one
table and local constants. `teamselect.c` owns `0x438-0x4B0` and
`captain_select.c` owns `0x4B0-0x568`. Neither table identifies the original
owner of the debug menu. See the 2026-12-12 split below.

## 2026-12-10: the common `.bss` region

Everything from `g_TeamManagement` (`0x803297E0`) to the end of `.bss` is
common `.bss` (round 4, "Leads checked and not applied"). Four units owned
`.bss` inside it without the `common` flag (`aram_stack`,
`file/disk_read`, `C3/control/frustum`, `C3/skinning/SKNControl`), so any
non-common claim between `0x802E9F80` and the region made dtk's link order
cyclic. That blocked `synth.c`, `hw_aramdma.c` and `hw_dolphin.c`.

`config.yml` now sets `common_start: 0x803297E0`. dtk marks every split from
there on as common and skips the non-common to common edge when it resolves
the link order, so the cycle is gone.

**The inflation bug is real here.** The linker is GC/1.3.2. It sets the size of
the first common symbol in each object to the size of all of that object's
common symbols, and moves the rest after it (docs/common_bss.md). A first test
with `common_start` alone put the tail out of place by `0x3DF8`, because
`g_DiskLoader` was the first of 16 commons in one auto object. So each object in
the region has to hold exactly one original TU's commons, with the first
symbol at its true size. The original layout shows the same bug:

- `sceneLights` is `StadiumLightInput[4]`, 0x40 bytes, but takes 0x51E4. That
  is 0x40 + `destAnimStructs` (0x204C), aligned to 8, + `hugeAnimStruct` (0x3154).
  (Corrected in the 2026-12-20 fifth pass: the object is 0x44 bytes and there
  is no alignment.)
  The three are one TU; `model.c` is their only common reader.
- `g_TeamManagement` is listed at 0x24C98. The 15 objects after it, up to
  `g_Challenge`, add up to 0x17CE0, which leaves 0xCFB8 for the struct. Its
  known fields end at 0xCFA6.

**What is split.** The chunk `0x803297E0-0x803C6780` stays one non-common auto
object. Its auto split starts below `common_start`, so dtk does not mark it, and
it links byte for byte as before. Splitting it per TU is still open: claiming
the HVQM4 tables (`HVQM4/hvqm4dec`, `0x80328DA0-0x803297E0`) ends the auto
object at `0x803297E0`. That makes the chunk common, and `g_TeamManagement`
inflates over all 48 symbols (tested, and the claim was taken back). The tail
from `0x803C6780` is split by TU:

| range | owner | objects | evidence |
|---|---|---|---|
| `0x803C6780-0x803C6990` | `file/aram_stack.c` | `data` | existing claim |
| `0x803C6990-0x803C6CF8` | `file/disk_read.c` | `gDataDecompressorValues`, now `align:8` | existing claim; the 4 bytes before it are alignment |
| `0x803C6CF8-0x803C7420` | auto | `g_DiskLoader` (`LoadState`), now 0x728 | `LoadState` has fields up to 0x722, and `movie.c` reads `g_DiskLoader[0x722]`. `currentReadPtr` (+0x708) and `lbl_803C7408` (+0x710) were dtk labels for fields of it and are removed. The owner is `dvdsys.c` or `file/dvd_cancel.c`, so it stays auto. |
| `0x803C7420-0x803C77B8` | `graphic.c` | `g_Graphic` | `GraphicState`, 0x398 |
| `0x803C77B8-0x803C7838` | `system/controller.c` | `g_PadInput` | the only reader between `graphic.c` and `mcard.c` |
| `0x803C7838-0x803C7898` | auto | `mcardState` | `mcard.c` is `Matching` and declares it `extern` |
| `0x803C7898-0x803C78A4` | `system/memory_stack.c` | `g_MemoryStack` | the reader between `mcard.c` and `movie.c` |
| `0x803C78A4-0x803C7A24` | `movie.c` | `movieTexObj`, now 0x180 | `movie.c` is the only reader. Eight separate commons would inflate the first by 0x160, and the layout shows no gap, so it is one object. The labels at +0x20, +0xF0, +0x130, +0x15C, +0x16C, +0x170 and +0x178 are removed. |
| `0x803C7A24-0x803C8A24` | `system/scene_task_list.c` | `DSS_Head1` | declared in its header |
| `0x803C8A24-0x803CB1FC` | `sprt.c` | `spriteFanVertices` | the only reader |
| `0x803CB1FC-0x803CB49C` | `C3/control/frustum.c` | `cullFrustums` | existing claim |
| `0x803CB49C-0x803CB6FC` | auto | `doTlutObjs` (now 0x60), `doTexObjs` | `GXTlutObj[8]` is 0x60. One TU, inflated by 0x100. `DisplayObject.c` is `Matching` and declares them `extern`. |
| `0x803CB6FC-0x803CB734` | `C3/skinning/SKNControl.c` | `SKAccBuffers` (now 0x18), `SKBuffers` | `sAccBuffers[2]` is 0x18. One TU, inflated by 0x10. |

The [2026-12-12 movie split](#movie-playback-and-streaming-in-the-dol)
supersedes the entry for `0x803C78A4-0x803C7A24`.

objdiff does not score common symbols as a section. The `.bss` scores of the
four existing owners went from a number to none; no function changed.

**Claims this unblocked.** `Musyx/synth.c` `.bss 0x8030E388-0x8030F970`,
`Musyx/hw_aramdma.c` `.bss 0x80326430-0x80326D40` and `Musyx/hw_dolphin.c`
`.bss 0x80326D40-0x80328DA0`. All three are `Matching`. These symbol changes
went with them:

- `lbl_8030EE1C` is renamed `synthJobTable`: MusyX's name, at the same offset
  and size as the C.
- `inpAuxA` (0x484), `aramStreamBuffers` (0x408) and `dsp_task` (0x60) are
  trimmed to their real sizes (0x480, 0x400, 0x50). The rest was alignment
  padding.
- `hw_aramdma.c`'s `.bss` follows first use in the emitted code. A plain
  `static aramQueueInit` (inlined, and its out-of-line copy dead-stripped)
  puts `aramQueueLo` first.
- `hw_dolphin.c`'s `.sbss` needed its statics uninitialised and declared
  last-to-first.
- Later, `Musyx/hardware.c` took `.bss 0x80326420-0x80326430` (`salHooks`,
  an `SND_HOOKS2`, trimmed from 0x10 to its real 0xC; the last 4 bytes are
  padding before `aramQueueLo`). Without the range the `Matching` link failed
  with "multiply-defined: 'salHooks'". It is not common: it sits below
  `common_start`.

## 2026-12-11: `common_start` moved to the split tail; HVQM4 `.bss` claimed

`config.yml` now sets `common_start: 0x803C6780`, the start of the per-TU
common tail (`file/aram_stack.c`). The block `0x803297E0-0x803C6780` is still
common in the original (the inflation evidence above), but its owners are not
known yet, and objdiff does not score common symbols anyway. Leaving it
below `common_start` keeps it one non-common auto object, which links byte for
byte as before, whatever split ends right below it.

That unblocks the HVQM4 tables: `HVQM4/hvqm4dec.c` gets
`.bss start:0x80328DA0 end:0x803297E0` (`lbl_80328DA0` 0x200, `lbl_80328FA0`
0x840). With `common_start` at `0x803297E0` the same claim made the block
common and inflated `g_TeamManagement` over all 48 symbols. The tail splits
are unchanged and still common. The DOL matches.

Splitting the block per TU is still open. Known groups, from the inflation
arithmetic: `g_TeamManagement` and the 15 objects up to `superstarUnlocked`
(true size 0xCFB8); `sceneLights`, `destAnimStructs`, `hugeAnimStruct`
(`model.c`); `lbl_803C60BC` (`lbl_803c60bc_s`, 0x40) and `cameras`. The owners
of these groups, and the grouping of the rest, need evidence first.

## 2026-12-11: `Musyx/synthdata.c` owns its `.bss`

`Musyx/synthdata.c` gets `.bss start:0x80311370 end:0x8031BBA8` and is
`Matching`. The compiled object lays its seven tables and three function-local
`key` statics out in the target's order, at the same offsets. Symbol changes:

- `dataSmpDirNum` is renamed `dataSmpSDirNum` (Ghidra's and the C's name) and
  trimmed from 0x8 to its real 0x2. The rest was end-of-section padding.
- `key$618` (dataGetFX) is trimmed from 0xC to 0xA, the size of an `FX_TAB`.
- `lbl_803CC2E4` is renamed `dataLatestSDir`.

## 2026-12-11: `Musyx/synthvoice.c` and `synthmacros.c` own their `.bss`

`Musyx/synthvoice.c` gets `.bss start:0x8031BBC8 end:0x8031CB88` and is
`Matching`. The `vidList` symbol (0xE00) was four arrays, at the same offsets
as in the compiled object: `vidList` (0x800), `voicePrioSortVoices` (0x100),
`voicePrioSortVoicesRoot` (0x100) and `voicePrioSortRootList` (0x400).

The 0x20 bytes before it (`newsmp$391`) are mcmdStartSample's static
`SAMPLE_INFO`, so `Musyx/synthmacros.c` gets `.bss 0x8031BBA8-0x8031BBC8`. That unit is now
`Matching` too, with no further splits or symbols changes.

## 2026-12-11: `Musyx/stream.c` owns its `.bss`

`Musyx/stream.c` gets `.bss start:0x8030F970 end:0x80311370` and is
`Matching`. The range is `streamInfo` alone (64 entries of 0x68), between
`synth.c`'s `.bss` and `synthdata.c`'s. Symbol changes:

- `lbl_803CC290` is renamed `nextPublicID` (the C's name): it is the unit's
  only single-word static, and streamInit clears it.
- `lbl_803CD150` (the 4096.0f in streamHandle) is trimmed from 0x8 to 0x4. The
  rest was end-of-section padding.

## 2026-12-11: `aramStack` is a global

`.bss 0x803C6780` was the local symbol `data`. `movie.c` reads it as well, so
it is now the global `aramStack`, defined in `file/aram_stack.c` and
declared in its header. The unit builds with `-common on`, since its range is
in the common `.bss` region, and is `Matching`. The splits are unchanged.

## 2026-12-11: `Musyx/snd_midictrl.c` owns its `.bss`

`Musyx/snd_midictrl.c` gets `.bss start:0x8031F620 end:0x80326420` and is
`Matching`. The compiled object lays its seven arrays out in the target's order,
at the same offsets, and the range ends where `hardware.c`'s `.bss` starts.

Its `.rodata` now ends at `0x800E81A8`, not `0x800E81B0`. The last 8 bytes are the
floats 3.0 and 0.5, which only `sndSqrt` in `snd_service.c` reads (at fixed
offsets from `lbl_800E81B0@ha`). They stay in an auto object with the other
`snd_service.c` constants, which that unit doesn't claim yet. Symbol changes:

- `lbl_8031F820` is renamed `midi_ctrl`, `lbl_80323B20` `inpChannelDefaults`,
  `lbl_80323FA0` `fx_ctrl` and `lbl_80326120` `inpFXChannelDefaults` (the C's
  names; the sizes agree).
- `lbl_800E8098` is renamed `inpColdMIDIDefaults` and trimmed from 0x88 to 0x86.
  `lbl_800E8120` is renamed `inpWarmMIDIDefaults` and trimmed from 0x90 to 0x86.
  Both are 134-byte tables. The rest was padding, plus the two floats after the
  warm table, now `lbl_800E81A8` and `lbl_800E81AC`.
- `lbl_803CC39C` is named `inpDefaultLPFLowerFrq` and `lbl_803CC398`
  `inpDefaultLPFUpperFrq`: inpInit sets them to 80 and 16000, and
  inpResetChannelDefaults copies them to the channel's filter range. These two
  names are ours.

## 2026-12-12 — roster buffers, REL alignment and menu code

Ranges exclude the end address. DOL addresses are absolute. REL offsets
start at the beginning of each section.

### Main DOL

- `team_management/orderchange.c` owns `.bss 0x802E4B00-0x802E4B28`. Each buffer
  has two rows of nine bytes. `transferStatsToInMemRoster` copies the Star
  Player flags to `0x802E4B00`. `teamManagement_pickOrSwapCharacter` in `team_management/team_management.c`
  uses that buffer and the chemistry buffer at `0x802E4B14` during a swap.
  Defining both in the swap unit reversed their addresses. Moving only the
  first added four bytes of padding. Keeping both in `orderchange.c`
  reproduces both addresses and leaves the next object at `0x802E4B28`.
- `Musyx/snd3d.c` owns `.bss 0x8031E3D0-0x8031F620`. Its temporary emitter
  `tmp_em` occupies `0x50` bytes. The arrays `startGroup`, `runList` and
  `startList` take `0x400`, `0x600` and `0x800` bytes. Together they fill
  the range up to `snd_midictrl.c`. The call counter stays in `.sbss`.

### Game REL

| Unit | Range | Evidence |
|---|---|---|
| `hud/hud_gauges.c` | `.data 0xF4A8-0xF4E0` | The first table has 40 bytes. Including the four zeros at `0xF4A4` duplicated the linker's alignment padding. |
| `match_setup/pause_menu.c` | `.data 0xF510-0xFA68` | The first 40-byte table starts on an eight-byte boundary. `CommonUIFiles_pauseMenu` follows at `0xF538`. Leave `0xF50C-0xF510` unassigned. |
| `stadium/sta_c0.c` | `.bss 0x9F38-0x9FCC` | `marioSeaMorph` is the last object. |
| `pitching/pitcher_fire_effect.c` | `.bss 0x9FD0-0xA018` | Nothing reads the 12 bytes before the texture array at `0x9FDC`. In the demos there are 8 bytes there, so the unit starts at `0x9FD0`: the next multiple of 8 would leave no room for them. |
| `minigame/bobomb_derby.c` | `.bss 0xB698-0xB6B8` | The unused byte at `0xB698` and firework toggle at `0xB699` come first. The unreferenced rest was added in the fifth pass (2026-12-20). |
| `minigame/star_dash.c` | `.rodata 0x3520-0x36D4`, `.bss 0xB700-0xB790` | The last constant ends at `0x36D4`, and `chain_chomp_sprint.c`'s 8-aligned pool starts at `0x36D8`. The last referenced `.bss` objects, `sD_thwompCount` and `sD_thwompDifficulty`, end at `0xB782`. The unreferenced rest up to `chain_chomp_sprint.c` was added in the fifth pass (2026-12-20). |
| `batting/star_effect_glow.c` | `.data 0x271A8-0x273DC` | The last eight-byte object starts at `0x273D4`. The compiled section ends at `0x273DC`. |
| `stats/stat_book.c` | `.data 0x273E0-0x27C98` | The first UI record starts at `0x273E0`. An explicit four-byte pad in this unit shifts every record. Leave `0x273DC-0x273E0` unassigned so both compiled sections match. |

### Menu REL

`menus/captain_select/debug_unlocks.c` takes `.text 0x13BA4-0x14574`
from the generated object. `captain_select.c` calls `fn_2_14220`, which
dispatches the root page and the character, Star Player, stadium and
difficulty pages. All six functions use the same menu state. The signed
fields at `CapSelectState` offsets `0x4C-0x51` hold the selections, page
and cursor. All six stadium rows toggle the Bowser's Castle flag. Keep
`capSelectState` shared. The six functions link together, but the link
cannot establish the original filename.

| Unit in `menus/` | Range | Evidence |
|---|---|---|
| `main_menu.c` | `.data 0x180-0x71C` | The debug table, three single-file descriptors, a 13-entry group and menu names precede the jump tables at `0x624`. The compiler places the first jump table at the correct offset when all four descriptor arrays precede it. |
| `challenge_window_ui.c` | `.text 0x35EC0-0x37460`, `.data 0x12040-0x12170` | The two `0x98`-byte jump tables end at the first movie descriptor. The movie code starts at `0x37460`. |
| `challenge/challenge_movie.c` | `.text 0x37460-0x37D98`, `.rodata 0x7F0-0x840`, `.data 0x12170-0x12298`, `.bss 0x15A0-0x15B8` | The movie descriptors, cues and callback table precede the jump table at `0x12274`. The callbacks point into this code. The decoder uses `MovieWork` at `0x15A0`. The last four bytes of that structure and the meaning of the two identical constant rows remain unknown. |
| `challenge_windows.c` | `.text 0x37D98-0x399C0` | The timer after the movie belongs with the Challenge screen tasks. The record grid table at `0x122B8-0x12304` moves to the next unit. This unit has no `.data`. |
| `challenge_player_growth.c` | `.text 0x399C0-0x3BD88`, `.data 0x122B8-0x12350` | The two record grids use consecutive `0x4C`-byte jump tables. Starting an eight-byte-aligned section at the second table would move it from `0x12304`. Keep both in the section that starts at `0x122B8`. |
| `challenge/challenge_message.c` | `.text 0x4D960-0x512C0`, `.bss 0x55E8-0x9E08` | The script interpreter inlines the glyph loops when built with their helpers. All 37 functions match. The two pairs of `u16` lengths at `0x9600` and `0x9604` index the text buffers at `0x9608` and `0x9A08`, respectively. |
| `challenge_save_select.c` | `.text 0x512C0-0x53408` | This is the remaining code after the glyph helpers. The unit is `NonMatching`. The link uses the extracted object, so `0x512C0` remains a provisional start for this unit. |
| `challenge/challenge_map_actors.c` | `.data 0x2A340-0x2A3C0` | Selection code reads and writes the 12-byte vector at `0x2A340`. Its initial value is zero. The first jump table follows at `0x2A34C`. |

The offsets in `challenge_windows.c`, `challenge_player_growth.c` and `challenge_save_select.c` identify
the earlier cuts. Keep these paths for the headers, build entries and
matching checkpoints. Use `config/GYQE01/menus/splits.txt` to look up
the current boundaries.

## 2026-12-12 — file loading, streaming, minigame HUD and menu tables

Ranges exclude the end address. DOL addresses are absolute. REL offsets
start at the beginning of each section. A `NonMatching` unit still links
from the extracted object. Its internal boundaries remain provisional.

### Loader descriptors in the DOL

`system/rel_loader.c` now owns `.data 0x800E8AA8-0x800E8F44`.
`handleLoadingProcess` indexes three groups of 16-byte descriptors.
`relFileTable` has three entries at `0x800E8AA8`, `textFileTable` has
three at `0x800E8AD8` and `loaderFileTable` has 62 at `0x800E8B08`.
The last group ends at `0x800E8EE8`. Two file entries follow, then the
jump table at `0x800E8F08`. `system/main.c` keeps the paths
in `.rodata`. Its `PrepFilesToBeLoaded` reads those two entries through
externs. It no longer owns `.data 0x800E8EE8-0x800E8F08`.

### Movie playback and streaming in the DOL

| Section | `movie/movie.c` | `movie/movie_stream.c` |
|---|---|---|
| `.text` | `0x800AD070-0x800AFBF0` | `0x800AFBF0-0x800B0724` |
| `extab` | `0x80006808-0x800068A8` | `0x800068A8-0x800068E8` |
| `extabindex` | `0x8000876C-0x8000885C` | `0x8000885C-0x800088BC` |
| `.sbss` | `0x803CC170-0x803CC1A8` | `0x803CC1A8-0x803CC1B0` |
| Common `.bss` | `0x803C78A4-0x803C78C4` | None |

`movie_read` calls the stream helpers. Across the boundary, `fn_800AFC10`
and `preloadMovieAram` inline the buffer refill. The stream flag and length
start at `0x803CC1A8` and `0x803CC1AC`. The 12 streaming functions and
their exception tables link from C. `movie.c` remains `NonMatching`.

Compare `extab` across the original range. The old C object emitted 232
bytes for a 224-byte target. The target section scored 95.17544%. The
new objects emit 160 bytes at 95% and 64 bytes at 100%. The weighted
score is 96.43%. Only bytes `+0x58` and `+0x60` differ from the target.
Both differed before the split.

The first common object is one `0x20`-byte `GXTexObj`. Keep the next four
commons in a generated object at `0x803C78C4-0x803C7A24`. Their sizes are
`0x40`, `0x40`, `0x2C` and `0x24`. The linker reserves their sum, `0xD0`,
for the first symbol. The second pair of ARQ requests starts at `0x803C7994`,
the ARAM ring at `0x803C79D4` and the output buffer at `0x803C7A00`.
Compiling the four commons in first-use order puts the ring first and
moves the draw list from `0x803C7A24` to `0x803C7A38`.

The comparison used the movie routines in nlopez99/mssb-decomp
(`3c097e8fb`, `7bcbda553`, `c9a48723f`) and Cjericho4/mssb-dtk
(`c2d15ba6e`, `66b1966ab`). The addresses above are from GYQE01.

### Minigame HUD in game.rel

| Unit in `game/minigame/` | `.text` | `.data` |
|---|---|---|
| `minigame_models.c` | `0x11669C-0x11D780` | `0x225F0-0x226E0` |
| `minigame_hud.c` | `0x11D780-0x12DB54` | `0x226E0-0x2650C` |

Eight functions move from models to the HUD. `mm_LoadCommonArchiveStep`
ends the model code. HUD tasks schedule `mm_DrawResultCode`.
It calls `mm_EncodeResultCode`, which calls `mm_Crc16`. The model offset at `0x226DC`
ends just before `hudPlayerPositions`. The HUD indexes that table by the
number of participants and the player slot. Both units remain `NonMatching`.

### Character selection, Challenge and records in menus.rel

| Unit in `menus/` | Ranges | Evidence |
|---|---|---|
| `character_select/character_select.c` | `.data 0x720-0x1000`, `.bss 0x3A0-0x758` | Leave the four alignment bytes at `0x71C` unassigned. The file lists start at `0xD14`. The ten position pointers at `0xE3C` refer to the unit's own `.rodata` (once `rep_0318.c`). The eight bytes at `0x3A0` place `cssHandedness` at `0x3A8` and the two nine-slot rows of `cssRosterCharIDs` at `0x3E4`. A single byte shifts the arrays four bytes early. |
| `challenge_shop.c` and `challenge_map_events.c` | `.text` boundary `0x3E058`, `.data` boundary `0x12430` | The phase switch in `mapEvent_finalAreaCutsceneAsBowser` uses the first of two consecutive `0x3C`-byte jump tables. The second starts at `0x1246C`. Both functions and tables now share the second unit. |
| `challenge/challenge_script.c` | `.text 0x4078C-0x42708`, `.data 0x12CE8-0x12EA8`, `.bss 0x15B8-0x55B8` | `fn_2_42270` copies the script selected through `0x12CE8` to a `0x4000`-byte buffer. The script runner's jump table at `0x12CEC` ends at `0x12EA4`. Four padding bytes precede the next unit. |
| `challenge_common.c` | `.text 0x42708-0x4EB9C`, `.rodata 0x8E8-0x9B8`, `.data 0x12EA8-0x13460`, `.bss 0x55B8-0x55E8` | See [2026-12-22](#2026-12-22-menusrel-files-put-back-together). The two angles at `0x55B8` precede the number formatter's state. The 16 halfwords of `numberGlyphs` at `0x55C8` end at the next script buffer. |
| `challenge_save_select.c` | `.data 0x1F8A4-0x1F8F0` | The `0x48`-byte jump table ends at `0x1F8EC`. The last four bytes align the dictionary data. |
| `dictionary.c` | `.text 0x535B0-0x5853C`, `.data 0x1F8F0-0x20BEC` | `fn_2_54BB0` schedules `fn_2_549B4`. Keep this callback and its table at `0x20884` with the dictionary's debug labels and other tables. |
| `records_screen.c` | `.text 0x5853C-0x6832C`, `.data 0x20BF0-0x2A1E4` | The records callbacks share a sequence of `0x98`-byte tables. The former cuts at `0x29994`, `0x29DBC` and `0x2A01C` would require padding at each separate eight-byte-aligned start. Merge the former `text_5E84C.c`, `text_60F7C.c`, `text_636A4.c` and `text_65E50.c` into this unit. All 89 functions link together. |
| `team_select_ui.c` | `.data 0x2B0F0-0x2D998` | The selection labels and file descriptors precede the icon tables and the first jump table at `0x2D79C`. |
| `stadium_select/stadium_select_ui.c` | `.text 0x82EC0-0x854B0`, `.data 0x2D998-0x2E328`, `.bss 0xABC0-0xB298` | The stadium selection code uses the cursor bytes at `0x2E2EC` and `0x2E2ED`. The jump table at `0x2E2F0` ends before the next set of labels. A flag and alignment precede the `0x6D4`-byte work area at `0xABC4`. |
| `progressive_scan.c` | `.text 0x854B0-0x8563C`, `.rodata 0xD90-0xDE0`, `.data 0x2E328-0x2E608` | `fn_2_854B0` checks the memory card. Its jump table at `0x2E5EC` follows a separate set of debug labels. |

The units named above that were `NonMatching` here are now `Matching`.

In `challenge_common.c`, the descriptor block has a relocation at
`0x13320` to `drawMenuActorTable`. Its pointer at `0x13374` refers to the particle record
at `0x13324`.

## 2026-12-13: debug `movie_player.c` owns `.data 0x112D8-0x112E8`

`movie1FileDescriptorDebug` (one 16-byte movie descriptor) is read only by
`movie_player.c`, which links between `particle_editor.c` and `bat_sim.c`, the units on
either side of the range. The 24 zero bytes after it are alignment padding (2026-12-23). `bat_sim.c` has a GX
display list, which has to be aligned to 32 bytes. In the demos the padding is 8 bytes,
and it ends on a multiple of 32 there too.

The 16 zero bytes at `.data 0x1F0-0x200` are alignment padding before
`collision_draw.c` (2026-12-20, fifth pass). The attempt here to give that split
`align:32` failed because the colour table in the source was not aligned.

`stadiumView_relocateCollision` (`0x4DD8-0x4E98`) is the first function of `collision_draw.c`, not the last of
`stadium_viewer.c` (2026-12-22). It has 9 statements, so MWCC inlines it into `stadiumView_relocateStadium` when both
are in one file ([matching/inlining.md](matching/inlining.md), "How MWCC decides"), and the target calls it. It sits
on the boundary between the two files and sets the collision list and box count that `collision_draw.c` reads.

## 2026-12-13: menus.rel `.data` owners

Merged with PR 112's re-splits: its layout wins where the two overlap.
`challenge/challenge_script` keeps PR 112's `0x12CE8-0x12EA8` (so `0x124A8-0x12CE8` is
unowned again), `menu_tables`'s range went to `dictionary`, `team_select_ui`
starts at `0x2B0F0`, `stadium_select/stadium_select_ui` ends at `0x2E328` (`progressive_scan` has the
rest), `character_select/character_select_overlay` has no `.data` (it is `Matching`, so `0x2A3C0-0x2B0F0`
stays unowned), and `challenge_save_select` ends at `0x1F8F0`. The rows below are
otherwise in effect.

Thirteen of the fifteen auto `.data` units were given to their units (all
`4 files OK`, no score drops). Evidence per range is which unit's code reads
the objects, plus link order:

| Range | Owner | Evidence |
|---|---|---|
| `0x128-0x138`, `0x138-0x180` | `menu_music`, `yd_step` | song table and voice id read by `menu_music`; screen-function table read by `yd_step` |
| `0x720-0x1000` | `character_select/character_select` | the 0x2C4 debug-menu table opens a TU at `0x720` (data not yet in C) |
| `0x4B90-0x4C64` | `challenge/challenge_screen` (start moved) | only it reads `4B90`/`4BA0`/`4BA8` |
| `0x4C68-0x11F10` | `challenge/challenge_board` (start moved) | read almost only by `challenge/challenge_board` |
| `0x124A8-0x133CC` | `challenge/challenge_script` (start moved) | reached only through `12C0C`/`12CE8` |
| `0x13460-0x1F4D8` | `challenge/challenge_message` | 641 scripts reached only through its table `1E99C` |
| `0x1F4D8-0x1F8EC` | `challenge_save_select` | debug-menu table opens a TU at `1F4D8` |
| `0x1F8F0-0x208A0` | `menu_tables` (now in `dictionary`) | debug-menu table opens a TU at `1F8F0`; `dictionary`'s `fn_2_54BB0` uses it as a pooled base, so the two are likely one TU |
| `0x20BF0-0x29768` | `records/records_screen` | only its functions and `challenge_player_growth` read it |
| `0x2A1E8-0x2A3C0` | `challenge/challenge_map_actors` | its state-function tables |
| `0x2A3C0-0x2D33C` | `character_select/character_select_overlay` | debug-menu table opens a TU (data not yet in C) |
| `0x2D33C-0x2D920` | `team_select_ui` (start moved) | `2D33C` read only by it |
| `0x2D998-0x2E608` | `stadium_select/stadium_select_ui` (start moved) | pooled base reaching `2DC84`/`2E2EC` (data not yet in C) |
| `0x2F990-0x2FFF8` | `challenge/challenge_map_models` (start moved) | every object read by it |
| `0x2FFF8-0x307EC` | `title_screen` | same layout as main_menu's header block; `rep_0FD8` would link the same (medium confidence) |
| `0x307F0-0x30918` | `challenge/challenge_map_objects` | its function tables; `challenge_map_object_states`'s tables hold functions of both, so they are likely one TU |
| `0x30918-0x312A4` | `options/options_ui` | debug-menu table opens a TU; only it reads `30D04`/`311E4` |

Left unassigned (low confidence, user decision): `0x2E40-0x4B90` (shared tables,
no reader in the slot; `rep_06E0`, `menu_tables_init` or `after_match` all
link the same) and `0x12298-0x12350`'s first 0x10 (`challenge_windows` or
`challenge_player_growth`). The 4-byte gaps at `0x71C`, `0x4C64`, `0x1F8EC`, `0x20BEC`,
`0x2A1E4`, `0x2F98C` and `0x307EC` are alignment padding.

Lessons: objdiff can score `.data` 100% while the REL fails (a missing 8-align pad,
or a byte object split off its neighbour), so `4 files OK` decides. Claiming
leading data that is not yet defined in C drops a NonMatching unit's `.data`
score until it is defined.

## 2026-12-13: two more menus.rel `.data` owners

Both units are `Matching`, so each claim is tested by the link (`4 files OK`,
no unit, section or function score dropped).

| Range | Owner | Evidence |
|---|---|---|
| `0x124A8-0x12CE8` | `challenge/challenge_script` (start moved to `0x124A8`) | 55 `s32` dialogue scripts and their pointer table `12C0C`, which `fn_2_422FC` copies into `lbl_2_bss_15B8`. `12CE8` points at the script `12558`. No other code reads any of them. `challenge_map_events` (ends at `0x124A8`) reads none of them. |
| `0x2A3C0-0x2AC5C` | `character_select/character_select_overlay` | The debug-menu table opens a TU at `0x2A3C0`. After it come the settings labels, 16 file descriptors and the `0x28`-byte table (the same objects as in `character_select/character_select`), then the UI list `2AADC`, which `fn_2_72594` reads. `2AADC` is not 8-aligned, so `0x2A3C0-0x2AC5C` comes from one object. The list ends with its terminator at `0x2AC3C`, so `lbl_2_data_2AADC` is `0x180` bytes, not `0x42C`. |

`0x2AC60-0x2B0EC` is now `menus/captain_select/captain_select_overlay.c` (`Matching`). The old
`character_select/character_select_overlay` `.text` held three TUs, split as follows:

| Unit | `.text` | `.data` |
|---|---|---|
| `character_select/character_select_overlay` | `0x71EC4-0x72814` (was `-0x744C8`) | `0x2A3C0-0x2AC5C` (unchanged) |
| `captain_select/captain_select_overlay` (new) | `0x72814-0x73994` | `0x2AC60-0x2B0EC` |
| `team_select_ui` | `0x73994-0x76874` (start moved from `0x744C8`) | `0x2B0F0-0x2D920` (unchanged) |

Evidence:

- `.data`: a copy of the debug-menu table opens each TU at `0x2A3C0`,
  `0x2AC60` and `0x2B0F0`. The 4 bytes at `0x2AC5C` and `0x2B0EC` are the
  padding before an 8-aligned TU start. `captain_select/captain_select_overlay`'s data is the table copy,
  the unreferenced `0x28`-byte table `0x2AF24` and the 13-entry UI list
  `0x2AF4C`. dtk's `captainIconIndexes_captainSelectOverlay` (`0x44`) was the table's `u8[12]` at
  `+0x2A8` plus the next two arrays.
- `0x72814` start: the functions from `captainSelect_endOverlayExitAnim` to `fn_2_738C8` form one
  screen. `fn_2_7308C` (dispatcher) calls `captainSelect_endOverlayExitAnim` through `captainSelect_startOverlayShowAnim`,
  `fn_2_73758` (init) reads `0x2AF4C` and installs `fn_2_7308C`, and
  `fn_2_738C8` is the exit, and `teamselect` calls it. `captainSelect_startOverlayCaptainChangeAnim`, `captainSelect_startOverlayShowAnim`
  and `fn_2_7308C` read `0x2AF08`. `character_select/character_select_overlay` has the same shape: its CSS-slot
  handlers, the dispatcher `fn_2_7207C`, the init `fn_2_72594` (reads `0x2AADC`),
  `fn_2_72630` (schedules the init) and the exit `css_startMenuHeader`,
  then `0x72814`. `fn_2_72630` and `css_startMenuHeader` are both
  called from `character_select/character_select`. Neither reads data, so the link does not decide this:
  a start at `0x7265C` also gave `4 files OK` with every score unchanged. The
  boundary went to `0x72814` because of the matching shape.
- `0x73994` start: `captainSelect_setCaptainIcons` reads `0x2B3A4`, the `+0x2B4` array of
  `team_select_ui`'s own table copy, as `captainSelect_animateChallengeCaptainIcons` and `captainSelect_animateCaptainIcons` do. Each TU reads
  its own copy, as `captain_select/captain_select_overlay` reads `0x2AF08`. `fn_2_73CBC` and `fn_2_73EFC`
  are called only from `team_select_ui`'s `fn_2_747FC`, and `fn_2_73CBC` and
  `fn_2_747FC` both write `.bss 0xA844`. `mainMenu_getCursorPlayMode`, `mainMenu_getCursorEndFrame` and
  `mainMenu_getCursorStartFrame` are called only by `fn_2_73CBC` and `fn_2_73EFC`. Nothing from
  `captainSelect_setCaptainIcons` on reads `captain_select/captain_select_overlay`'s data.

Source changes, needed to keep every function at 100%:

- `captain_select/captain_select_overlay` defines its table copy as separate `static` arrays, the same as
  `team_select_ui`, and its functions index `captainIconIndexes_captainSelectOverlay` directly. With a
  `DebugMenuText` at `0x2AC60`, the `.unk2A8[found]` reads dropped
  `captainSelect_startOverlayShowAnim` to 79.32%, `captainSelect_startOverlayCaptainChangeAnim` to 90.07% and `fn_2_7308C` to 91.05%.
  `symbols.txt` now has the eleven arrays (`scope:local`) instead of
  `captainIconIndexes_captainSelectOverlay` (`0x44`).
- `team_select_ui.c` declared `extern int mainMenuCursorShown`. With that
  declaration, the moved `fn_2_73CBC` fell to 97.12% and `fn_2_73EFC` to 99.46%.
  The `s32` (`long`) declaration from `character_select/character_select_overlay.c` restores 100%. The type
  changes what MWCC assumes may alias. `menuCursors` can stay `int`.

Result: `4 files OK`. All three units are `Matching`, at 100% `.text` and
`.data`. Every function keeps its score (all 100%). `captainStarIconFrames` is
global because files cut from the same original file read it.

## 2026-12-17: menus.rel `.bss` from `0xB298`; the rest is common

### Regular `.bss` up to `0xB644`

| Unit | Range | Evidence |
|---|---|---|
| `records_trophy_scene.c` | `.bss 0xB298-0xB2A8` | Its floats at `0xB29C`/`0xB2A0` and bytes at `0xB2A4`/`0xB2A5`. MWCC emits a REL `.bss` section 8-aligned, so the section starts at `0xB298` and the unreferenced word there is its first object. Starting the split at `0xB29C` linked the floats 4 bytes late. `trophyCameraMode` is a `u8` (size `0x1`). The split ends at `0xB2A8`: dtk refuses an auto split at the 2-aligned `0xB2A6`. |
| (unowned) | `0xB2A8-0xB2B8` | `lbl_2_bss_B2A8`, unreferenced. It is the tail of `records_trophy_scene` or a section of `rep_0F10`/`challenge/challenge_save_select_ui`; nothing decides. |
| `challenge/challenge_map_models.c` | `.bss 0xB2B8-0xB2C0` | One f32 (sized 4); the next word is alignment. |
| `title_screen.c` | `.bss 0xB2C0-0xB640` | The `TitlePrompt` pointer, then an unreferenced `0x37C` block (`static`, as `stadium_select/stadium_select_ui`'s `0x6D4` block). `team_select_ui` (`mainMenuCursorShown` + `mainMenuHeldCursor`) and `main_menu` (`mainMenuStep`) have the same `0x380` shape. |
| `challenge/challenge_map_objects.c` | `.bss 0xB640-0xB644` | One f32. |

With these flags MWCC orders `.bss` by reverse declaration order, referenced or
not: an unreferenced global declared last is emitted first.

### `0xB644` to the end (`0x340DDC`) is common `.bss`

`menuRelBootStartTick` is read only by `menu_boot` (early in link order) but sits
after `challenge/challenge_map_objects`'s `.bss` (late), so it cannot be regular `.bss`. From there on
the readers rise in link order again (`menu_boot`, `menu_music`, `character_select/character_select`,
the captain units, `options_screen`, `challenge/challenge_screen`, ..., `challenge/challenge_save_select_ui`,
`title_screen`), which is how mwld lays out commons object by object. The
GC/1.3.2 inflation bug (docs/common_bss.md) fits exactly:

- `savedLineUpInfo` is `LineUpInfo[2][9]` (team stride `0x24`), `0x48` bytes,
  but takes `0xBE4` = `0x48` + `savedInMemRoster` (`0xB44`) + `menuCursors`
  (`0x58`). One object, `character_select/character_select`'s.
- `teamStarTexture` takes `0x197E88` = `0x510` + `menuCamera` (`0x5C`) +
  the eight words `0x1A8230-0x1A824C` + `lbl_2_bss_1A8250`. The code memsets
  `lbl_2_bss_1A8250` with `0x1978FC`, so it ends at `0x33FB4C`, where the next
  reader's object starts. So there is one 1.6 MB buffer, not two.
- `cssWork` uses `0x00-0x66` and takes `0xC4C` = `0x68` + `0xBE4`, the
  `savedLineUpInfo` group again. This fits if its object also has those three
  as tentative definitions from a header, which count toward the inflated size
  but were already placed.
- `menuRelBootStartTick` is one `u32` (`OSGetTick`) but takes `0x2314`; its group is
  not known.

See the 2026-12-19 entry for the separate definition of `menuWorkBuffer`.

Not applied. objdiff does not count common symbols, so owning these ranges takes
the bytes out of the data total; it does not match them. A `Matching` owner
needs `-common on` (as `replay_inputs.c` and `camera.c` in game.rel). A partial
claim does not link: the auto objects around it stay non-common and move ahead
of every common. So the whole area has to become common at once, with owners
where the arithmetic proves them and one-symbol `common_bss_<addr>.s` objects
for the rest (the game.rel method).

## 2026-12-13: menus.rel `challenge/challenge_message` / `challenge_save_select` boundary moved to `0x5163C`

The `.text` boundary between `menus/challenge/challenge_message.c` (`Matching`) and
`menus/challenge/challenge_save_select.c` moved from `0x512C0` to `0x5163C`. `.data` and `.bss`
are unchanged. `menuMessage_countGlyphs` through `fn_2_515DC` now link in `challenge/challenge_message`.

Evidence:

- `fn_2_5135C` stores to three `u32[2]` arrays at `.bss 0x55E8`, `+8` and
  `+0x10`. It reaches them from the `0x55E8` section base, the same base that
  `fn_2_4EB9C` and `menuMessage_appendNumberBuffer` use for `challenge/challenge_message`'s `.bss`. MWCC shares a
  section base only inside one TU, so these are file statics of `challenge/challenge_message`.
  Declared there as `static` arrays, the function matches (it was 55.78% before).
- `menuMessage_countGlyphs` through `fn_2_515DC` read only `challenge/challenge_message`'s data (`.data
  0x1F3A0`, `0x1F3B0`, `0x1F3E0`, `0x1F3E8` and the script state's glyph
  counters and text bank). From `saveSelect_initFileMenu` on, the code reads
  `challenge_save_select`'s data (`.bss 0x9E08`, `.data` from `0x1F4D8`).
- `saveSelect_loadSavedTeam` reads no data from either unit. It links in either unit (both
  `0x51890` and `0x5163C` gave `4 files OK` with every score unchanged). It went
  to `challenge_save_select` because its only caller, `saveSelect_chooseFileOption`, is there. Like the rest
  of that unit, it handles the Challenge save (it restores the saved lineup
  from `g_Challenge`).

`symbols.txt` changes, both required for the Matching link:

- `fn_2_51358`, `fn_2_5146C` and `fn_2_51568` were removed. They were the
  unreachable trailing `blr` of `menuMessage_countGlyphs`, `fn_2_513E8` and `menuMessage_getStringWidth`
  (each is a `for (;;)` loop that exits only by `return`). Those three
  functions grow by 4 bytes to `0x9C`, `0x88` and `0xFC`. Nothing references
  the removed symbols.
- `lbl_2_bss_55E8` (`0x18`, global) became three 8-byte locals,
  `lbl_2_bss_55E8`, `lbl_2_bss_55F0` and `lbl_2_bss_55F8`. These are the file
  statics above, and the split clears the linker's FORCEACTIVE warning for the
  old global.

Result: `4 files OK`. `challenge/challenge_message` stays at 100% for every section. `challenge_save_select`
`.text` went from 99.19% to 100%. `fn_2_5135C` (55.78%), `menuMessage_countGlyphs`
(97.37%), `fn_2_513E8` (96.97%) and `menuMessage_getStringWidth` (98.39%) all reached 100%. No
function dropped. The three removed stubs were already at 100%, and their
bytes now belong to the functions above them.

## 2026-12-17: DOL `.bss`, `.sbss` and `.data` given to their units

Each claim below adds one range to a unit that already exists, plus the
definitions in its source. Every step gave `4 files OK` with no function score
change. Project data went from 40.43% to 43.48%.

| Unit | Range added | Objects |
|---|---|---|
| `frontend/mb_subfunc.c` | `.bss 0x802E4CE8-0x802E5200`, `.sbss 0x803CBD18-0x803CBD30` | `unqueuedStreamTracks[16][0x50]`, nine small globals |
| `file/disk_read.c` | `.bss 0x802E9F80-0x802EAF80` | disk-read thread stack |
| `file/dvd_init.c` | `.bss 0x802EAF80-0x802ECFC0` | `thread2Stack`, `readThreadStack`, `loaderFileInfo` |
| `graphics/graphic.c` | `.bss 0x802ED140-0x802EF140` | draw-thread stack (`static`, the unit uses `-common on`) |
| `sound/jukebox.c` | `.bss 0x802EF140-0x802EF2C0` | eight `DVDCommandBlock`s |
| `mcard/mcard.c` | `.bss 0x802EF2C0-0x802F93A0` | card work area, stat, comment, file name, serial numbers |
| `movie/movie.c` | `.bss 0x802F93A0-0x802FE8A0` | volume tables, audio buffers, two threads, message queue, stacks |
| `sound/sound.c` | `.bss 0x802FE8A0-0x802FE8B8` | two `SndHeap`s |
| `graphics/sprt.c` | `.bss 0x802FE8B8-0x803009F8` | sprite pool, projections, render states, display lists |
| `graphics/shadow_map.c` | `.bss 0x803009F8-0x80300A48` | `drawShadows` |
| `Musyx/seq.c` | `.bss 0x80300A48-0x8030E388` | `seqMIDIPriority`, `seqInstance`, `seqNote` |
| `Musyx/synth_vsamples.c` | `.bss 0x8031CB88-0x8031D6D8` | `vs` |
| `Musyx/s_data.c` | `.bss 0x8031D6D8-0x8031DCF0` | the SDATA stack |
| `frontend/game_settings_update.c` | `.data 0x800FB5B0-0x800FB5C0` | `skyPanoramaFileDescriptor` |
| `model/hand_items.c` | `.data 0x800FC388-0x800FC398` | `specialBatAttachSlots` |
| `frontend/game_settings_input.c` | `.sbss 0x803CBCF0-0x803CBCF8` | `lbl_803CBCF0` |
| `sound/menu_music.c` | `.sdata 0x803CB888-0x803CB890` | menu music start volumes |
| `model/objinit.c` | `.sbss 0x803CBC58-0x803CBC60` | `lbl_803CBC58`, `actorSize` |
| `C3/geoPalette/DisplayObject.c` | `.sdata 0x803CBB58-0x803CBB60`, `.sbss 0x803CC1F0-0x803CC220` | `sphereMapEnabled`, eleven callback and skinning words |

`objinit.c` and `mcard/mcard_scene.c` also define objects that were already in
their ranges but only declared `extern`. `lbl_802D3D80` was trimmed from
`0xD40` to `0xD3C`, the size of its `TexSlotTable`, which took
`graphics/shadow_blob`'s `.bss` from 50% to 100%.

Each claimed range sits between two ranges of other units, or between a
unit's range and the next one, and nothing outside the unit reads the
objects. Where another unit also reads one (for example `actorSize`, read by
`model/actor_array.c`), that reader is an `extern`, and the address rules out
any other owner: `0x803CBC5C` is 4 mod 8, so it cannot start a TU's `.sbss`.

### Getting MWCC to lay out `.bss` in address order

MWCC places a `.bss` object by first reference in emitted code when it is
defined before its users. Changing the order of the definitions at the top of
the file does not change that. What works: keep the `extern`s at the top and
put the definitions at the end of the file, after every user, in reverse
address order (highest address first). This reproduced the target layout for
`sound/jukebox.c`, `mcard.c`, `seq.c`, `movie.c`, `sprt.c`, `objinit.c`,
`mcard/mcard_scene.c` and `DisplayObject.c`. `.sbss` follows the same rule.
`sprt.c` has since moved to `-inline deferred`, where definitions in reverse
address order at the top of the file are enough.

Use `ATTRIBUTE_ALIGN(32)` only where the target has the gap: `movie.c`'s
audio buffers and volume tables, and `mcard.c`'s work area.

### objdiff scores a data section all or nothing

objdiff pairs `.bss` symbols by name and size, and a section with one size
mismatch scores 0 matched bytes. `mcard.c`'s `.bss` was 99.87% when
`mcardStat` was trimmed to `0x6C` and gave no credit. It is back at `0x70`,
the size of the repo's `CARDStat`. Several symbols that dtk sized to the next
symbol had to be split or trimmed to the object's real size:

- `movie.c`: `movieDecodeThreadObj` (`0x650`) is two `OSThread`s; `lbl_802FB870`
  (`0x3030`) is a message queue and two stacks.
- `sprt.c`: `spriteProjections` and `previousSpriteStates` each hold a second array.
- `file/dvd_init.c`: `lbl_802EAF80` (`0x2040`) is two `0x1000` stacks and
  `loaderFileInfo`.
- `mb_subfunc.c`: `unqueuedStreamTracks` `0x518` to `0x500`; `lbl_803CBD24` `0xC` to `0x8`.

### `dvdsys.c` and `file/dvd_init.c` are probably one TU

`initializeDVDSystem` (in `dvdsys.c`) passes `thread2Stack` to
`OSCreateThread`. The stack is in `file/dvd_init.c`'s `.bss`, where that
unit's C declares it `static` beside `readThreadStack` and `loaderFileInfo`.
A file static read from another unit means the two are one TU. Merged on 2026-12-19:
`dvdsys.c` now spans `.text 0x800A6900-0x800A7AD8` and holds the former
`file/convert_path`, `file/dvd_cancel`, `file/dvd_cancel_callback1`,
`file/dvd_cancel_callback2` and `file/dvd_init` units. The `.bss` order also needs a
stripped function that used `readThreadStack` (see [file_notes.md](file_notes.md)).

### Left open

- `.data 0x801000A8-0x80108AA8` (`35,328` bytes): five `UIRecordDescriptor`
  tables. `teamManagementUIRecords` and `teamManagementInGameUIRecords` are read by
  `team_management/team_management_load.c`, `scoutFlagHelpUIRecords` by `frontend/menu_graphics_load.c`, `scoutFlagMenuUIRecords`
  by `team_management/scout_flag_menu.c` and `starMissionMenuUIRecords` by `team_management/star_menu.c`. They hold
  no relocations, and their order follows no single unit's `.text` order.
  `team_management_screens.c`, whose `.data` starts at `0x80108AA8`, is the
  likeliest owner, but nothing proves it. Every break between tables is
  8-aligned, so a split among several units is also possible.
- `.data 0x80112C40` (`dspAttenuationTab`, `dspScale2IndexTab`,
  `dspDLSVolTab`): MusyX's `synth_dbtab.c`, a data-only unit between
  `synth_vsamples.c` and `s_data.c`. It needs a new unit.
- `.bss 0x802E4BC0` (`fielderSplashes`, `0x128`): read by `model/bone_callbacks.c`,
  `effects/fielder_terrain.c` and `effects/ball_water.c`. No reader proves the owner.
  (Settled in the 2026-12-20 fifth pass: the three readers are one TU.)
- `graphics/camera_projection.c`: every function is at 100%, but its `.sdata2`
  pool is in a different order. The target order probably comes from a
  dead-stripped function.
- The common block from `0x803297E0`: objdiff does not score commons.

## 2026-12-19 menu work buffer in menus.rel

Define `menuWorkBuffer` in `menus/system/menu_work_buffer.c`. This data-only unit
covers `.bss` from `0x1A8250` up to, but excluding, `0x33FB4C`.
The Challenge, Records and Dictionary screens share the allocation.

| Evidence | Layout |
| --- | --- |
| `challenge_initWork` at `.text+0x1C0D4`, `recordsScreen` and `dictionaryScreen` | All three clear `0x1978FC` bytes. The next symbol starts at `0x1A8250 + 0x1978FC = 0x33FB4C`. |
| `challenge_updateCallLakituPromptGroup` at `.text+0x1C3B8` | The byte load at `menuWork + 0x1978FB` reads the final byte. |
| `menuWork_reset` and `menuTables_reset` | The large table has 70 groups. The small table has 10. Each group holds 864 entries of 24 bytes each. |
| The three screen entry points | `menuWork` and `largeMenuTable` point to the start. `smallMenuTable` points to offset `0x162998`. |
| `challenge_playMovie2Task` | The cue frame at `+0x1976B0` advances when `movie_lastDecodeOk()` returns 1. The tick count at `+0x1976B4` advances on each playback update. The next two words hold the cue index and active flag. |
| `challengeModeScreen` and `challenge_boardMain` | Both increment the word at `+0x1976C0`. |

The 2026-12-17 common BSS analysis still applies. The data-only unit gives
the shared buffer one definition in the existing ordinary `.bss` layout.
It does not establish which original source file supplied a tentative
definition. Keep the generated ranges `0xB644–0x1A8250` and
`0x33FB4C–0x340DDC`. Do not treat the inflated size of `teamStarTexture`
as a second buffer. A future conversion to common symbols must account
for the entire tail together.

Check the addresses and sizes in `menus.plf` as well as the REL hash.
The REL stores the size of the zero-initialized section. It does not
store a copy of the workspace.

## 2026-12-19: DOL menu layouts and shared state

These data-only units group shared objects by use. Their boundaries are
link-tested. The original source file names are unknown.

| Unit under `main/` | Range (end exclusive) | Evidence |
|---|---|---|
| `team_management/menu_layouts.c` | `.data 0x801000A8–0x80108AA8` | Five lists of 0x20-byte `UIRecordDescriptor` entries. Each list ends with one type 3 record. |
| `team_management/team_state.c` | `.bss 0x803297E0–0x8034E478` | The existing `TeamManagementState_s` covers the physical allocation. Its last identified field ends at +0xCFA6. |
| `team_management/roster_data.c` | `.bss 0x8034E9A0–0x80354768` | The static stats, two auxiliary tables, pitching and batting totals, scores, two lineups and live roster use the layouts in `roster_data.h` and `game/character_stats.h`. Each lineup has two teams of nine four-byte records. |
| `mcard/save_state.c` | `.bss 0x80354768–0x80366158` | `save_data.c` copies the three Challenge slots into `SaveMirror` and 0x454 bytes from `options._148`. Two alignment bytes follow the 54 recruit flags before `g_Challenge`. |
| `text/text_pools.c` | `.bss 0x80366218–0x80367318` | `text_init.c` writes halfwords. The distance to `screenTextArray` gives a capacity of 0x480. The text state ends at +0x800. |
| `model/animation_pools.c` | `.bss 0x8036E548–0x8037169C` | The shared `HugeAnimStruct` header describes the 0x3154-byte actor and animation state. |
| `ui/ui_pools.c` | common `.bss 0x80371C30–0x803C5090` | The handle table, UI records and texture slots reproduce the linker expansion below. |

The first two descriptor lists start at 0x801000A8 and 0x801041C8.
`teamManagementGraphics_initialLoad` selects between them. They have 521
and 415 entries. The other three start at 0x801075A8, 0x80107688 and
0x80108048. The menu graphics loader, scout flags and star menu use 7,
78 and 83 entries respectively. Counts include the terminator. The macros
preserve the order of anchors and parent handles within each row.

### DOL common boundary

Start the common tail at 0x80371C30. The UI allocator in `spani_default.c`
iterates over 864 handles. The three tentative definitions occupy
`864 * 8 + 864 * 0xC0 + 20 * 0x3C = 0x2A7B0` bytes. GC/1.3.2 reserves
that sum for the first symbol. The records and slots therefore start at
0x8039C3E0 and 0x803C4BE0. Keep the next 17 symbols in individual common
splits up to the previous boundary at 0x803C6780. Grouping unrelated
symbols would expand the first one again.

The earlier groups retain ordinary BSS. The 0x24C98 team allocation
includes a likely 0x17CE0 bytes of linker expansion (see the December 11
analysis). Do not infer gameplay fields from that space. The proposed
light and animation group still needs evidence. A trial with four
`StadiumLightInput` entries, the 0x204C-byte animation copy and
`hugeAnimStruct` produced a first symbol of 0x51E0. Retail needs 0x51E4.
Keep the first two symbols generated until the four bytes are explained.

The [fifth pass](#fifth-pass-main-dol) supersedes this section and the
`text_pools.c` and `animation_pools.c` rows above: commons start at 0x80366158,
and the four bytes belong to the light object, which is 0x44 bytes.

## 2026-12-19: Reproduce the menus common allocation

This supersedes the ordinary BSS split above. Start the common tail at
0x1034C. Keep 0xB644–0x1034C generated. The earlier groups still have
uncertain owners. Use the same common storage mode as the game REL.
The order of tentative definitions in each object determines the order
of the linked symbols.

| Range | Source | Evidence |
|---|---|---|
| 0x1034C–0x33FB4C | `menu_work_buffer.c` | GC/1.3.2 expands the team-star symbol. The camera, eight pointers and one workspace follow it. |
| 0x33FB4C–0x33FBF0 | Two generated common objects | Keep the 0x80 and 0x24 allocations separate. |
| 0x33FBF0–0x33FBF8 | `records_flags.c` | Records writes four flag bytes and clears the selector. `records_trophy_scene.c` uses the flags for actor control and the selector for a table index. |
| 0x33FBF8–0x340DDC | Six generated common objects | The first 0x4A4 bytes have no known owner. Keep the next five symbols at their original addresses. |

`challenge_loadTeamStarModelTask` sets the texture at +4 and the file
pointer at +8. The 0x510 input size follows from the group boundaries.
The bytes from +0xC remain unknown. The camera writes a word at +0x58
in `menu_camera.c`, so the block occupies 0x5C bytes.
`challengeModeScreen` assigns the two tables, the Challenge state and
its +0x1610 view, the unlock flags, the menu control and the workspace.
Records assigns the saved records pointer.

Check the common sizes in the object and the final addresses in
`menus.plf`. The first allocation is
`0x510 + 0x5C + 8 * 4 + 0x1978FC = 0x197E88`.
This places the camera at 0x1A81D4 and the workspace at 0x1A8250.
There is only one workspace.

The same rule expands the first Records symbol from four bytes to five.
The selector then starts at 0x33FBF5. Separate common objects place the
selector at 0x33FBF8 and fail the REL checksum. The next aligned
address after the selector is 0x33FBF8. Keep the remaining space
unassigned there.

Objdiff excludes common symbols. The DOL and menus conversions remove
346,960 and 3,345,040 bytes from its denominator. The latter includes
the 1,669,372 bytes previously scored for the workspace. Compare reports
on the same ranges. Check the BSS addresses separately from the hashes.

## 2026-12-19 — Character, menu, audio and viewer data

The ranges below exclude the end address. The REL offsets are relative
to the specified section. These groups reproduce the layout. Some may
span more than one original source file.

### DOL

| Source | Range | Evidence |
|---|---|---|
| `main/team_management/character_tables.c` | `.data 0x800E8300–0x800E8AA4`, `.rodata 0x800E63A0–0x800E6550` | See the field counts below. |
| `main/model/stadium_lights.c` | `.data 0x800F7478–0x800F76E0` | `model.c` reads 14 sets. Each has four 10-byte inputs to `unpackLightParams` and one ambient color. This does not resolve the output storage at 0x80367318. |
| `main/frontend/menu_header.c` | Extend `.data` from 0x800FEF70 to 0x800FF540 | The screen number selects one of 93 16-byte descriptors after the UI list. |
| `Musyx/synth_dbtab.c` | `.data 0x80112C40–0x801133C8` | `synth_dbtab.h` declares 194 halfwords, 1024 bytes and 129 floats. The last array takes 0x204 bytes. Leave the next 24 bytes unassigned. |
| `main/frontend/menu_state.c` | `.bss 0x8034E478–0x8034E9A0` | The 0x50-byte file nodes have room for 16 entries before the 0x28-byte menu number. The stream table has only 15 entries. |
| `main/model/animation_pools.c` | Extend `.bss` from 0x8037169C to 0x80371C30 | The scene state uses 0x1C bytes. The hand item queue uses the 0x578-byte extent of the ARAM view. The last 0x18 bytes have no known queue fields. |

The two 54-entry character tables share the roster index. The Records
screen maps 32 indices back to character IDs. Match transitions select
triples. The game defaults start at 0x800E86FC. Use the existing
`GameInitVariables`, `InningSettings` and `MenuControl` layouts. Preserve
the nonzero bytes in fields with unknown roles.

The 15 stream descriptors at 0x800E87B4 refer to the 15 paths in
`.rodata`. The sound code reads the following volume bytes in pairs.
Keep these tables with the character data. Separate objects align the
defaults and descriptors to eight bytes and move their addresses by four.

`loadDefaultMinigameRecords` copies six groups of five records and two more groups of
five. Each record has three words. The last group at 0x800E8A68 uses
0x3C bytes, like the group at 0x800E8A2C. Its last word ends before
0x800E8AA4. The next four bytes are zero. The file table starts at
0x800E8AA8. The linker supplies the alignment here. This removes four
bytes from the report total.

### RELs

| Source | Range | Evidence |
|---|---|---|
| `menus/camera_presets.c` (now part of `menus/challenge/challenge_tables.c`) | `.data 0x38E0–0x3BF8` | The camera reads 20 presets and three sets of six spring values. |
| `menus/main_menu/main_menu.c` | `.bss 0x20–0x3A0` | The screen advances a state byte. The existing allocation covers 0x380 bytes. |
| `menus/character_select/team_select_ui.c` | `.bss 0xA840–0xABC0` | The cursor code reads a word and the next array. The two allocations span 0x380 bytes as in the title screen. |
| `menus/character_select/grid_state.c` (removed 2026-12-21, see the fifth pass below) | `.bss 0xF410–0x100B4` | The cursor block takes 0x58 bytes. Only offsets through 0x66 have known uses in the 0xC4C-byte CSS block. See the common allocation analysis above. |
| `menus/captain_select/captain_state.c` (removed 2026-12-21, see the fifth pass below) | `.bss 0x100B8–0x1034C` | The select state, camera and light block precede four 0x64-byte buffers and 0x10 bytes of options state. |
| `debug/viewer_state.c` (removed 2026-12-20: these are `sound_test.c`'s commons, see the third pass below) | `.bss 0x47698–0x4BC30` | The 2D viewer reset covers the first 13 bytes of the 0x22D8-byte allocation. The listener, emitter and sound state precede a 0x21B8-byte selection block. Only its first 0x50 bytes have identified fields. |

This updates the earlier instruction to leave 0xB644–0x1034C generated.
The generated ranges 0xB644–0xF410 and 0x100B4–0x100B8 were folded on
2026-12-21 (fifth pass below).

## 2026-12-20 — MetroTRK file traps

Keep the DOL range `[0x80095CB0, 0x80095CD0)` in one unit.
The source is `Dolphin/TRK_MINNOW_DOLPHIN/targsupp.s`.
Align the section to 16 bytes. Each of the four entry points occupies eight bytes.

The C wrapper emitted one 32-byte function and four labels of type `NOTYPE`.
The assembly source gives each existing trap and return pair its own function symbol.
The section address, size, alignment and all 32 instruction bytes stay the same.
The preceding function ends at `0x80095CAC`.
Aligning each function to 16 bytes inserts gaps between entries.
Removing the section alignment loses the four bytes of padding before the unit.

## 2026-12-20: data-only placeholders folded into their units

The report had 77 data-only units with no source: 37 `auto_*` gaps and 40
`common_bss_*` objects. 14 are gone (9 `auto_*`, 5 `common_bss_*`), and
menus `0x9E08` shrank to `0xA170-0xA840`; the commits on `splits/fold-placeholders` give the evidence
for each. In short:

| Placeholder | Now in | Evidence |
|---|---|---|
| `.sdata 0x803CB7E8` | `model/morph_tracks.c` | only reader; its `.sdata` starts right after |
| `.sbss 0x803CBBDC-0x803CBBE8` | `ui/ui_draw.c` | `0x803CBBDC` is 4 mod 8, so it cannot start a TU; the three objects are set together |
| `.sbss 0x803CBBD0` (`s32DataId`, `s32ProgId`) | `system/loader_files.c` (C) | `PrepFilesToBeLoaded` sets and prints them; its declaration order gives the target order |
| `.sdata 0x803CBA88` (`__float_nan`) | new `Dolphin/MSL_C/MSL_Common/float.c` | MSL's own object; mwld strips the rest of `float.c` |
| `.data 0x80111300`, `.sbss 0x803CC1B0` | `system/scene_task_list.c` (C) | only the draw list reads them; it inits the counters and roots every list at `relLoaderNode` |
| `.data 0x800F7830`, `.data 0x801133C8` | padding before `particle_effects.c` and `Musyx/hw_dspctrl.c` | both start with an object that needs 32-byte alignment (a GX texture, a DSP DMA table); the splits say `align:32` |
| menus `.bss 0x9E08-0xA170` | `challenge_save_select.c`, `dictionary.c`, `records_screen.c` (C) | each run is read only by its unit, starts 8-aligned and is in link order |
| game `.bss 0xD714` (`g_StadiumDetails`) | `stadium/stadium_draw.c`, common | it comes before `camera.c`'s commons, so its TU links earlier; `stadium_draw` is its main reader there |
| menus commons `0x340140`, `0x3401BC`, `0x3401C0` | `challenge/challenge_map_models.c`, common | inflation: the pointer at `0x340140` takes `0x7C = 4 + 4 + 0x74` |
| game commons `g_SceneEffects`, `scoutState` | `scene_effects.c`, `star_missions.c`, common | first and main reader after `m_sound.c`'s commons; `scoutState` is the last common |

### Lessons

- A placeholder can be removed without a new owner when it is alignment
  padding. If the next unit's first object needs 32-byte alignment (a GX
  texture, anything handed to the DSP or DMA), give that unit's split
  `align:32`, and for a `Matching` unit add `ATTRIBUTE_ALIGN(32)` to the
  object. dtk then treats the gap as padding.
- When a `Matching` owner defines `.bss`/`.sbss` objects, uninitialised
  globals come out in reverse declaration order (`s32DataId` is declared
  after `s32ProgId` and comes first), and `= 0` ones in declaration order.
  `-common on` is covered in the second pass below.
- Trim each folded symbol to its real size. The padding to the next unit's
  8-aligned start was counted in the old symbol and costs the data score.
- A `Matching` unit can only take a common range if it is built with
  `-common on`. AGENTS.md now allows that per-file flag with evidence; the
  second pass below uses it.

### Second pass: `-common on` per file

Each owner below now builds with `extra_cflags=["-common on"]` and its
splits entry has a `.bss ... common` line. The commits on
`splits/fold-placeholders` give the evidence per fold.

| Common | Owner | Evidence |
|---|---|---|
| DOL `screenBlurState` | `graphics/screen_capture.c` | only reader in its slot |
| DOL `stadiumRampTexObj` + `stadiumRampTlutObj` | `graphics/shadow_blob.c` | `GXTexObj` takes `0x2C = 0x20 + 0xC`; only reader |
| DOL `lbl_803C5EF8` | `frontend/game_settings_init.c` | only reader |
| DOL `messageBox` + `charSelectStruct` | `frontend/character_select.c` | `0xB4 = 0x20 + 0x94`; only unit reading both |
| DOL `lbl_803C60BC` + `cameras` | `graphics/camera_projection.c` | `0x2E0 = 0x40 + 0x2A0`; only reader |
| DOL `framesUntilCursorMovable` + `gameSetUpStep` | `frontend/cursor_lock.c` | `0x74 = 0x10 + 0x64` |
| DOL `menuMusic` | `frontend/menu_music.c` | only reader |
| DOL `cursorPositions` | `frontend/mb_subfunc.c` | only reader after `menu_music.c` |
| DOL movie ring commons (`0x803C78C4`) | `movie/movie_stream.c` | `0xD0 = 0x40 + 0x40 + 0x2C + 0x24`; reads all four |
| DOL `doTlutObjs` + `doTexObjs` | `C3/geoPalette/DisplayObject.c` | `0x160 = 0x60 + 0x100`; only reader |
| menus `lbl_2_bss_34009C` | `challenge/challenge_save_select_ui.c` | only reader, between the neighbours' owners |
| menus `titleScreenWork` | `title_screen.c` | only reader; last common |
| game `g_pCutsceneState` + `134C4` | `match_setup/match_main.c` | `0x288 = 4 + 0x284`; sets the pointer to the block |
| game `stadiumObjectCollision` | `stadium/stadium_framework.c` | only reader between `m_sound.c` and `scene_effects.c` |
| debug `gHandTrackSlots` + `4C6F8` | `hand_track.c` | `0xAC8 = 0xAA0 + 0x28`; only reader |

Lessons from this pass:

- `-common on` makes every large uninitialised non-static global in the
  file a common, which moves the file's other `.bss`. Make globals read
  only in that file `static` (screen_capture's `UITexture`, shadow_blob's
  `g_ShadowBlobTable`, mb_subfunc's `unqueuedStreamTracks`, hand_track's u16 pair,
  title_screen's `titlePrompt`). In the DOL, globals of 8 bytes or less
  stay in `.sbss`. The RELs have no small data, so there every
  non-static global turns common.
- Commons in one object come out of mwld in first-use order for the DOL
  compiler. When the first common isn't the first one used, an unreferenced
  `static` leaf near the top that uses them in target order fixes it; mwld
  dead-strips the leaf. With the REL compiler (`match_main.c`) the commons
  came out in reverse declaration order.
- The inflated first common's real size is the slot minus the later
  commons. Some types had been padded to the slot (`MessageBoxState`,
  `ViewerResetState`); the real struct is smaller.

### Third pass (round 5)

Twenty more placeholders and `debug/viewer_state.c` are folded. Each
owner builds with `-common on` unless noted; the commits on `match/r5-15`
give the evidence per fold.

| Range | Owner | Evidence |
|---|---|---|
| game `0x3223C-0x32B20` (seven commons) | `baserunning/runner.c` | only unit between `replay_state.c` and `m_sound.c`, so it owns them whoever reads them (`star_hit_sprites.c`, the only reader of the first, is linked later); `g_CameraYawWhenUpdated` takes `0x4DC = 0xD4 + 0x408` (the other six) |
| game `pauseControl` | `match_setup/pause_menu.c` | slot = `PauseControl` size; main reader |
| game `g_Practice` | `practice/batting_practice.c` | slot = `PracticeStruct` size; first and main reader after `pause_menu.c` |
| game `g_Minigame` | `minigame/minigame_framework.c` | only common between `scene_effects.c` and `star_missions.c`; main reader |
| menus `saveSelectMessageBox` + `33FBCC` | `challenge_save_select.c` | `0x80 = 0x5C + 0x24`; the only file that reads both (evidence in the 2026-12-22 section) |
| menus `lbl_2_bss_33FBF8` | `challenge/challenge_save_select_ui.c` | `0x4A4 = 0x400 + 0xA4` (`lbl_2_bss_34009C`); no reader, so the 0x400 size is inferred |
| debug `0x472B0-0x472B4` | `bat_sim.c` (ordinary `.bss`) | `gBatSimCamera` is a `DbgCam`, `0xDC` bytes |
| debug `gStadiumView`, `gViewer2D` | `stadium_viewer/stadium_viewer.c`, `viewer_2d.c` | lone commons; main and only reader |
| debug `0x47698-0x4BC30` (five commons) | `sound_test.c` | `0x22D8 = 0x18 + 0x10 + 0x14 + 0xE4 + 0x21B8`; replaces `viewer_state.c` |
| DOL `cardCheck` | `mcard/save_data.c` | lone common; reader in the slot (`mcard_scene.c` can't take the flag, see below) |
| DOL `gameSettings` | `frontend/game_settings_values.c` | lone common; first and main reader after `game_settings_init.c` |
| DOL `g_DiskLoader` | `file/dvdsys.c` | lone `LoadState` (`0x724`, then 4 bytes aligning `g_Graphic`); only reader in the slot |
| DOL `mcardState` | `mcard/mcard.c` | lone common; only reader in the slot |
| DOL `.rodata 0x800E81A8`, `.sdata2 0x803CD268` | `Musyx/snd_service.c` (no flag) | only reader; the sqrt constants are one 12-byte array, read as `(lbl_800E81A8+8)@l` |

Notes:

- `cardCheck` could also be `mcard_scene.c`'s if `g_SaveImage` moved to
  `save_data.c` and `mcard_scene.c`'s two other buffers became `static`
  with the extern-then-static idiom. Nothing in the binary picks between
  the two layouts; the one used changes no other definition.
- `mcard.c`'s card buffers are only read there, so they are `static`. They
  keep reverse definition order through `extern` declarations at the top
  and `static` definitions at the end (docs/common_bss.md).
- The previous pass's `viewer_2d`/`viewer_state` option lost `0x4598`
  bytes of matched data only because objdiff doesn't count commons:
  `viewer_state.c`'s matched `.bss` left both totals.
- The three ordering leaves (`camera_projection.c`, `movie_stream.c`,
  `DisplayObject.c`) stay. Tests found no header or declaration-order
  cause: the DOL compiler orders commons by first use in code, so an
  order that differs means a stripped function (what the leaves model) or
  a file built with `-inline deferred`, whose source would then be in
  reverse address order. That was not tried.

### Fourth pass (round 6): menus

Ten menus ranges are folded. Four of the nine menus placeholders are gone,
and `0x758` shrank to `stadium_select`'s part. The commits on `match/r6-3`
give the evidence per fold. "The rule" below is the one used for
`title_screen`, `team_select_ui` and `stadium_select_ui`: an unreferenced block
belongs to the unit whose objects come before it. Where other units sit in
the same link slot, the rule picks the owner and the binary does not.

| Range | Owner | Evidence |
|---|---|---|
| `.bss 0x0-0x8` | `menu_boot.c` | only reader of `stadiumLoadQueue` (`0x4`); `0x4` is 4 mod 8, so the section starts at `0x0` |
| `.bss 0x8-0x18` | `menu_boot.c` | the rule only; `menu_music` links next and would link the same |
| `.bss 0x18-0x20` | `menu_music.c` | only reader of `menuSoundEffectVolume` and `menuSoundEffectFadeActive` |
| `.bss 0xAE0-0x1220` | `captain_select/teamselect.c` | only reader of the `u16` at `0xAE0`; the `0x73C` block by the rule (`captain_select` in the slot) |
| `.bss 0x1220-0x1598` | `captain_select/captain_model_load.c` | only reader of `0x1224`, `0x1228`, `0x122C`; `0x1224` is 4 mod 8, so the section starts at `0x1220`; the `0x368` block by the rule (`options_screen`, `model_state_reset`) |
| `.bss 0x1598-0x15A0` | `system/after_match.c` | only reader of the `int`; the next word is alignment |
| `.bss 0xA170-0xA840` | `challenge/challenge_map_actors.c` | only reader of the f32; the `0x6CC` block by the rule (`rep_0C50`, `rep_0CA0`, both overlays) |
| `.bss 0xB2A8-0xB2B8` | `records_trophy_scene.c` | the rule only (`rep_0F10`, `challenge/challenge_save_select_ui`) |
| `.data 0x12298-0x122A8` | `challenge_windows.c` | tie-break: it shows `TEXT_BANK_CHALLENGE` text, the bank this descriptor loads, and `challenge_player_growth` never does |
| `.data 0x122A8-0x122B8` | `challenge_player_growth.c` | only reader; a TU's file data come before its jump tables |

Left in menus (all folded in the fifth pass below, which corrects the
`0x2310` and `0xBE4` readings):

- `.bss 0x758-0xAE0`. `stadium_select` is the only reader of the flag at
  `0x758`, and the `0x384` bytes after it go with it by the rule. Another
  agent was matching `stadium_select.c`, so neither its split nor its
  source changed. With the split line `.bss start:0x00000758
  end:0x00000AE0`, the file must define the flag and the block (a `static
  u8` of `0x384` declared before the flag, or the current `u8[0x388]`).
- `.data 0x2E40-0x38E0` and `0x3BF8-0x4B90`. Shared Challenge tables read
  by more than ten units, none in the slot. The candidates are the tail of
  `after_match`'s `.data` (no jump tables; its last object ends
  at `0x2E40`), `camera_presets`' TU, `rep_06E0`, `menu_tables_init` and
  the head of `challenge_screen`'s `.data`. A data-only unit would link
  them, as `camera_presets.c` does, but most readers declare them as `u8[]`,
  so their types are not known.
- `.bss 0xB644-0xF410` and `0x100B4-0x100B8`, in the common area below.

The menus common area `0xB644-0x1034C`, with the mwld rules from
docs/common_bss.md:

- `menuMusicCurrentSong` takes `0x1C = 8 + 0x10 + 4`, so it,
  `menuMusicSequenceIds` and `menuMusicGroupData` are `menu_music.c`'s only
  commons, defined in the order GroupData, SequenceIds, CurrentSong. This
  is proven.
- `menuRelBootStartTick` (read only by `menu_boot`) is a `u32` that takes
  `0x2314`. It is the first common, and the next one (`0xD958`) starts
  `menu_music`'s group. So the `0x2310` extra can only be tentative
  definitions in its object of globals that are defined for real
  elsewhere (or DOL globals, if the original REL link could see them; this
  build's cannot). Which globals they are is unknown, and a `0x2314`-byte
  object would be a guess. Every ordinary `.bss` object below `0xB644` is
  read only by its own unit. That fits a REL built
  with `-common on` throughout: globals went to common and ordinary `.bss`
  holds only statics. On that reading `menuRelBootStartTick` cannot be the
  ordinary `.bss` of a late unit, and the `0x2310` are tentative
  definitions of initialised globals.
- `0xD988-0xDCE8` (`0x360`, unreferenced) belongs to an object linked
  between `menu_music` and `character_select`: `yd_step`, `rep_0278` to
  `rep_0398`, `menu_utils` or `main_menu`. `0x360` is 864, the UI handle
  count.
- `savedLineUpInfo` takes `0xBE4 = 0x48 + 0xB44 + 0x58`
  (`savedInMemRoster` and `menuCursors`, or `0xB40` + a 4-byte common at
  `0xF40C` + `0x58`). `character_select` is the only reader of `DCE8` and
  `E8CC`. `main_menu` reads `menuCursors` but links earlier, so it only has
  an `extern`.
- `cssWork` takes `0xC4C = 0x68 + 0xBE4`: it is the first common of a later
  object that also defines the `DCE8` group (already placed). That object
  links after `character_select` and before the owner of
  `captainLoadFlags`; `stadium_select` is the first reader in that range.
- `capSelectState`, `captainSelectCamera`, `10164`, `101AC` and `optionsWork`
  keep their own sizes. Each is the only new common of its object, or its
  object's first common was placed by an earlier object (then nothing is
  inflated). Readers and link order point to the captain units and
  `options_screen`.
- `menu_work_buffer.c`'s group must then link after the `optionsWork` owner
  and before `challenge_save_select`; `challenge_screen` is its likely real owner.
  `grid_state.c` and `captain_state.c` become commons too.

So the conversion waits for `character_select.c` and `stadium_select.c`
(being matched by others in round 6) and for an explanation of
`menuRelBootStartTick`'s `0x2310`.

### Fifth pass: game and debug

The last three placeholders in game.rel and debug.rel are gone, and both
modules have no generated objects left.

| Range | Now | Evidence |
|---|---|---|
| debug `.data 0x1F0-0x200` | padding before `stadium_viewer/collision_draw.c` | its GX colour table `gCollisionColors` (`0x240`, passed to `GXSetArray`) is `ATTRIBUTE_ALIGN(32)`; see below |
| game `.bss 0xB6A0-0xB6B8` | `minigame/bobomb_derby.c`, as part of a `0x1C`-byte block at `0xB69C` | the rule and the layout habit below; the binary does not decide |
| game `.bss 0xB788-0xB790` | `minigame/star_dash.c`, as part of a `0xC`-byte block at `0xB784` | the same |

**debug `0x1F0`.** `collision_draw.c` had an unreferenced 16-byte zero array at
`0x230`, just before the colour table. Aligning the table to 32 bytes replaces
both blocks of zeros: the compiler pads `0x230-0x240`, and the linker pads
`0x1F0-0x200` because the section is now 32-aligned. The demo builds confirm
it. Their `debug_menu.c` data end at `0xE4` (a `0x38`-byte jump table at
`0xAC`) and `collision_draw.c`'s start at `0x100`, a gap of `0x1C`, which
8-byte alignment cannot give. One object of fixed size cannot fill both gaps
either (9 to 16 bytes in retail, 21 to 28 in the demos). A function-local
`static` array is ruled out: MWCC emits it with the file's other data, before
the jump tables.

**game `0xB6A0` and `0xB788`.** Nothing references these bytes, and several
layouts link the same game.rel. All of these were built and pass the sha1:

- `0xB6A0`: a block of `0x15`-`0x1C` bytes declared first in `bobomb_derby.c`
  (it starts at `0xB69C`, since MWCC aligns arrays to 4); `0x11`-`0x18` bytes
  as `wall_ball.c`'s only `.bss`; `0x1C` bytes declared last in
  `minigame_models.c` (which must own at least `0xB6B8`, because
  `machineRecoil` at `0xB6BC` is 4 mod 8); or `0xC` bytes in each of the first
  two.
- `0xB788`: `5`-`0xC` bytes declared first in `star_dash.c` (from `0xB784`), or
  8 bytes declared last in `chain_chomp_sprint.c`.

Two things favour the unit before the gap. "The rule" of the fourth pass gives
it the block. And unreferenced bytes sit at the end of a unit's `.bss`, not at
the start. Of the 34 game units with their own `.bss`, none starts with more
than 4 unreferenced bytes. Besides these two, 11 end in an unreferenced block
of 5 bytes or more, and in 13 more the code uses only the first part of the
last object. No unit is known whose `.bss` is wholly unreferenced, as
`wall_ball.c`'s would be. The block sizes are upper bounds: each block runs to
the next unit's start.

Ruled out:

- Alignment before `minigame_models.c`. Its unreferenced `0x40` bytes at
  `0xB6C0` look like the 32-aligned 4x4 textures of `star_dash.c`,
  `piranha_panic.c` and `kinoko.c`, which would start the section at `0xB6A0`.
  In both demos `machineRecoil` is at `0xB6B4` and the block at `0xB6B8`, so
  the section is only 8-aligned.
- Alignment before `chain_chomp_sprint.c`. A 32-aligned object moves the unit
  to `0xB7A0`. A 16-aligned one links, but nothing in the game uses that
  alignment.
- `machineRecoil` as the last member of a larger struct or array: the code
  for `mm_PlacePitchingMachine` changes.

A shared header with a `static` object is neither shown nor excluded. The test
was whether every unit that uses a file's functions or data has room for the
same 9 to 12 bytes at the end of its `.bss`. No file that `bobomb_derby.c` uses
passes it. `stadium/sta_c4.c` passes for `wall_ball.c`, and `kinoko.c` and
`stadium/sta_c1.c` pass for `star_dash.c`, but so do about 20 others, mostly
graphics files, so passing means little.

Lesson: `config/US_DEMO/*/symbols.txt` and `config/JP_DEMO/*/symbols.txt` list
the referenced addresses of two other builds, and no disc is needed to read
them. Where the units before a gap changed size, the gap's size in the demos
shows whether it is alignment or an object.

### Fifth pass: menus

The last four generated menus ranges are folded, so menus.rel has no
data-only gap left. The common area `0xB644-0x1034C` is built as commons, and
`menus/character_select/grid_state.c`, `menus/captain_select/captain_state.c`
and `menus/camera_presets.c` are gone. "Demos" below are the symbol lists in
`config/US_DEMO` and `config/JP_DEMO`, which agree with each other in every
case here.

| Range | Owner | Evidence |
|---|---|---|
| common `.bss 0xB644-0xD958` | `menu_boot.c` | `menuRelBootStartTick` is a `u32` that takes `0x2314 = 4 + 0x1188 + 0x1188`: its own size plus the unreferenced `0x1188` bytes as inflation, then those bytes themselves |
| common `.bss 0xD958-0xD988` | `menu_music.c` | `0x1C = 8 + 0x10 + 4`; only reader of all three |
| common `.bss 0xD988-0xDCE8` | `main_menu.c` | unreferenced `0x360`. It cannot be `menu_music.c`'s, whose inflation counts only its three. `main_menu.c` is the only unit in the slot with any uninitialised data. The binary doesn't pick, so this is a tie-break |
| common `.bss 0xDCE8-0xF468` | `character_select/character_select.c` | `0xBE4 = 0x48 + 0xB40 + 4 + 0x58`; only reader of the first two |
| common `.bss 0xF468-0x100B4` | `stadium_select/stadium_select.c` | `cssWork` takes `0xC4C = 0x68 + 0xBE4`; first reader linked after `character_select.c` |
| common `.bss 0x100B4-0x1010C` | `captain_select/teamselect.c` | first and main reader of `captainLoadFlags` and `capSelectState` in the slot (tie-break) |
| common `.bss 0x1010C-0x101AC` | `captain_select/captain_select.c` | only reader of `lbl_2_bss_10164`, main reader of `captainSelectCamera` |
| common `.bss 0x101AC-0x1033C` | `captain_select/captain_model_load.c` | only reader |
| common `.bss 0x1033C-0x1034C` | `options/options_screen.c` | main reader; `options_ui.c` links much later |
| `.data 0x2E40-0x4B8C` | `challenge/challenge_tables.c`, a data-only file | see below |

**The unreferenced `0x1188` bytes.** The fourth pass looked for `0x2310` bytes
of tentative definitions that are defined elsewhere. Half of that is enough,
because an object's other commons are placed after the inflated first one, so
unreferenced commons count twice. `0x1188` is exact only if none of
`menu_boot.c`'s commons is also defined for real in another file. What the
block holds is unknown. No header group was found that adds up to it, and
the demos have the same `0x2314`.

**The team-select globals.** `character_select/css_globals.h` defines
`menuCursors`, `lbl_2_bss_F40C`, `savedInMemRoster` and `savedLineUpInfo` without
`extern`. `character_select.c`'s copy links, and `stadium_select.c`'s copy
gives `cssWork` its `0xC4C`. The demos confirm it. There the group is `0xBE8`
(`menuCursors`' slot is `0x5C`) and `cssWork` takes `0xC44 = 0x5C + 0xBE8`.
`teamselect.c` also includes the header, after its own two commons.
`captain_select.c` has a tentative `cssWork`. Both need an object's first
common to be one that an earlier object placed, because `captainLoadFlags` and
`captainSelectCamera` are not inflated. The 4 bytes at `0xF40C` have no reader.
They could also be the end of `savedInMemRoster`.

**The Challenge tables.** The three ranges `0x2E40-0x38E0`, the camera presets
and `0x3BF8-0x4B8C` are one object:

- In the demos `menuCameraPresets` starts at `0x392C` and the table after the
  camera data at `0x3C44`. Both are 4 mod 8, and an object's `.data` starts
  8-aligned, so neither can be a boundary.
- In retail the last table ends at `0x4B8C` (six captains times 51 map nodes
  times 10 bytes). The 4 bytes up to `challenge_screen.c`'s data at `0x4B90`
  are alignment padding, so the tables are not the head of that file.
- The start is weaker. `after_match.c`'s data ends at an 8-aligned
  address in all three builds, so the tables could link as its tail. It reads
  none of them, and neither does any other unit in the slot, so they stay in
  a file of their own.

`challenge/challenge_tables.h` has the types. They come from how the readers
index each table, and all 15 readers match with that one header. The map
positions have three decimals up to node 50 and two after it, which puts the
end of that table at 51 entries. The unreferenced tables have the types their
values suggest.

**A lead for the DOL.** `team_management.c`'s extra `0xBE4` is not the
team-select group. In the demos it is `0xBDC` while the group is `0xBE8`. It
does equal `lineUpInfoStruct` + `inMemRoster` + `cardCheck` in all three
builds: `0x48 + 0xB40 + 0x5C` in retail and `0x48 + 0xB40 + 0x54` in the
demos, where `cardCheck` is `0x54`.

### What is left, and why

Commons still generated:

None in the DOL. The fifth pass below folded the last three.

Generated objects with no provable owner:

- Nothing. See the fifth passes, and "The build date" below.

### Fifth pass: main DOL

The 12 DOL placeholders are gone. The commits on
`splits/dol-placeholders` give the evidence per fold. "Demos" are the symbol
lists in `config/US_DEMO` and `config/JP_DEMO`. They agree with each other in
every case here.

| Range | Now in | Evidence |
|---|---|---|
| common `0x803C5144-0x803C5EE0` | `team_management/team_management.c` | inflation, see below |
| common `0x803C5EE0-0x803C5EF8` | `frontend/start_game.c` | lone common; first of its two readers in the slot (tie-break, `game_settings_input.c` is the other). `stadiumSelect` clears `0x16` bytes, which is its size |
| common `0x80366158-0x80366188` | `system/main.c` | lone common, `0x28` in the demos; first reader, and it initialises the block. `loader_files.c` and `rel_loader.c` would link the same |
| common `0x80366188-0x80366218` | `ui/ui_draw.c` | lone common; main reader. `bezier.c`, the other reader in the slot, only sets one word |
| common `0x80366218-0x80367318` | `text/text.c` | `glyphRemapTable` takes `0x900 = 0x100 + 0x800`. The demos have no such table and `screenTextArray` alone at `0x800` |
| common `0x80367318-0x8037169C` | `model/model.c` | `sceneLights` takes `0x51E4 = 0x44 + 0x204C + 0x3154`, and `0x517C = 0x44 + 0x2018 + 0x3120` in the demos |
| common `0x8037169C-0x803716B8` | `ui/scene_transition.c` | lone common; main reader. `transition_portrait_draw.c` and `match_transition.c` would link the same |
| common `0x803716B8-0x80371C30` | `file/character_files.c` | lone common; main reader and the only one in the slot |
| `.bss 0x802E4BC0-0x802E4CE8` | `effects/ball_water.c` | a file static, see below |
| `.sdata 0x803CB740-0x803CB754` | `team_management/character_tables.c` | it owns the first `.data` and the first `.rodata`, so the first `.sdata` is its too |
| `.sdata 0x803CB754-0x803CB760` | padding before `text.c` | `text.c` hands `discErrorVertexColor` to `GXSetArray`, like the two arrays it already aligns to 32 |
| `.data 0x801101B0-0x801101C0` | padding before `movie.c` | `movie.c` hands `movieQuadDisplayList` to `GXCallDisplayList`, which needs 32-byte alignment |
| `.sbss 0x803CBC48-0x803CBC58` | `file/character_files.c` | `sound_setup.c`'s `.sbss` ends at `0x803CBC44`, so a new TU starts at `0x803CBC48`; the same check rules out `objinit.c`. `character_files.c` is the only other file with code in the slot |
| `.sbss 0x803CBCD8-0x803CBCE8` | `team_management/team_management.c` | tie-break only: read by menus alone, so it goes to the unit whose objects come before it. `create_team_management_ingame.c` and `_pregame.c` would link the same |
| `.sbss 0x803CC1E8-0x803CC1F0` | `C3/control/control.c` | tie-break: the only file that reads it. `act.c` stores it, as `geoPalette.c` stores `DisplayObject.c`'s `shadowStageCallback`. Both files compile the same with the definition |

The ranges from `0x80366158` had to move together, because commons follow all
ordinary `.bss`. That removed the data-only `text/text_pools.c` and
`model/animation_pools.c`. objdiff doesn't count commons, so their `18408`
bytes leave both the matched and the total data.

**`swapCharacterStats`.** Its slot is `0xD60 = 0x140 + 0x3C + 0xB40 + 0x48 + 0x5C`:
itself, `g_MatchInfo`, and tentative definitions of `inMemRoster`,
`lineUpInfoStruct` and `cardCheck`, which other files own. In the demos
`cardCheck` is `0x54` and the slot is `0xD58`. The fourth pass's idea that the
extra `0xBE4` is the menus team-select group is wrong. That group is `0xBE8`
in the demos, which would give `0xD64`.

**`fielderSplashes`.** In the DOL's game code every ordinary `.bss` object is
read only by its own unit, with four exceptions, and each of those is shared
only by units next to each other. So the DOL was built with `-common on`, and
ordinary `.bss` holds file statics. The four are one-TU evidence:

| Object | Units that are one TU |
|---|---|
| `fielderSplashes` | `resetAllFielderSplashes`, `fielder_terrain.c`, `ball_water.c`: merged into `ball_water.c` |
| `actorBuffers` | `model/objinit.c`, `model/actor_array.c` |
| `g_SaveImage` | `mcard/mcard_scene.c`, `mcard/save_data.c` |
| `swapCharIsStarred`, `swapHighChemTeammates` | `team_management/orderchange.c`, `team_management/team_management.c` |

`model/bone_callbacks.c` now ends at `0x800638CC`. Its `.sdata` word is
followed by 4 bytes of alignment, not by `ball_water.c`'s next float, so a TU
ends there. The array has nine elements (`0x120` bytes) in a `0x128` slot. The
last 8 bytes have no reader. They can't be an object of their own, because
MWCC puts objects of 8 bytes or less in `.sbss`, so they are kept as the tail
of this one.

**The build date.** `system/build_date.c` holds the stamp as a string in
`.BINARY`. `mwldeppc` 1.3.2 has a built-in section of that name, so the
original was probably a raw file that the build passed to the linker, not
source. The command-line driver ignores raw files, and `INCLUDE` in a linker
script doesn't take one. The string is fixed text, like the SDK's version
strings, because a real build time would never match. `#pragma section` only
declares the section, and `force_active` in config.yml keeps the string, which
nothing reads.

**Leads.**

- The game code was probably built with `-inline deferred` throughout. No new
  flag but `-common on` was allowed in this pass, so nothing here uses it.
  With it, commons come out in reverse definition order, and
  `team_management.c`, `text.c` and `model.c` all have the order that gives:
  the file's own objects first, then the ones from headers. Without it each
  needs an unreferenced ordering leaf, as `camera_projection.c`,
  `movie_stream.c` and `DisplayObject.c` do. `ball_water.c` also matches with
  the flag and its functions reversed, and then both `static inline` helpers
  go away: callers inline `resetFielderSplashState` and
  `spawnScaledWaterSplash`, which follow them in `.text`.
- `0x803297E0-0x80366158` is one TU's commons (`g_TeamManagement`'s slot
  counts all 16 objects). It is the first TU in link order, which fits
  `character_tables.c`: 16 definitions there with `-common on` would replace
  `team_state.c`, `menu_state.c`, `roster_data.c` and `save_state.c`.
  `g_TeamManagement` would then be `0xCFB8` bytes. Likewise `ui/ui_pools.c`
  would fold into `ui/spani_default.c`. Not tried.

## 2026-12-20 GYQE01 section and relocation checks

The build date at 0x800E6380 occupies a separate DOL section. Use
`.BINARY` for this read-only section. The previous name was `.data6`.
The file offset, address and 32-byte alignment stay the same.

At menus.rel .text+0x1480, `40 82 FF DC` branches back 0x24 bytes.
The destination is the first instruction of `glyphStringEquals` at
0x145C. Both instructions belong to the same function. Block relocation
inference for this instruction only. Keep the original branch displacement.

The three common ranges at 0x803C5144, 0x803C5EA4 and 0x803C5EE0 have owners
since the fifth pass (`team_management.c` and `start_game.c`).

### Model Y scale matrices

| Range in main.dol | Source | Evidence |
|---|---|---|
| 0x800E6600–0x800E6630 | `main/model/y_scale.c` | 3-by-4 matrix for scale 15/14 |
| 0x800E6630–0x800E6660 | `main/model/y_scale.c` | 3-by-4 matrix for scale 14/15 |
| 0x800E6660–0x800E6698 | `main/model/model.c` | The LoadModel strings follow the matrices. |

Range ends are exclusive. Both .rodata objects match byte for byte. The
boundary at 0x800E6660 is a reconstruction. The link proves the placement
of the data. It cannot prove the original source file boundary.

The definitions are const. The consumer uses unqualified external matrix
declarations and copies through const views. Do not write to the matrices.
The different qualifications are a limitation of this reconstruction.
Declaring the external matrices const in the consumer lets MWCC move the
first three loads ahead of the argument moves. A writable definition in
.rodata produces a section permission warning.

## 2026-12-22: menus.rel files put back together

Two facts settle most of these. `menus.rel` has 42 header tables (`header_rep_data.h`) and 18 copies of the debug-menu table in every version. Each original file has one header table, in link order, and each of those 18 files opens its `.data` with a copy of the debug-menu table. And MWCC inlines only within one file.

| File | Ranges | Evidence |
|---|---|---|
| `challenge/challenge_common.c` | `.text 0x42708-0x4EB9C`, `.rodata 0x8E8-0x9B8`, `.data 0x12EA8-0x13460`, `.bss 0x55B8-0x55E8` | One `.data` block is read from `challenge_showMinigameAndCoinMissions` (`0x13378`) up to `loadChallengeMapTextures` (`0x1323C`). The function before it reads the script tables (`0x12C0C`), and the one after it, `menuMessage_step`, reads the message tables (`0x1E99C`) and `.bss 0x55E8`. The copies of the coin, scout flag and star mission functions that its functions contain are inlined calls to the functions of this file. |
| `challenge/challenge_save_select.c` | `.text` ends at `0x535B0`, common `.bss 0x33FB4C-0x33FBF0` | `challengeSaveSelectScreen` (`0x53408`) reads this file's texture descriptors (`0x1F884`, `0x1F894`) and `saveSelectState`. See below for `-common on`. |
| `challenge/challenge_message.c`, `challenge/challenge_save_select.c` | `.rodata 0x9B8-0xA08`, `.rodata 0xA08-0xA58` | The tables follow the files in order. `0xA58` is `dictionary.c`'s. |
| `dictionary/dictionary.c` | `.text 0x535B0-0x5853C`, `.bss 0x9E10-0xA168` | `dictionary_openUI` and `dictionary_updateUITask` read this file's layout and UI records, and the debug menu is the dictionary's. Header tables and debug-menu copies leave no room for another file between `challenge_save_select.c` and this one. Only `dictionaryRowLayout` points at the eight callbacks from `0x579B4`, and the first reads `dictionaryEntryPageCounts`. |
| `records/records_screen.c` | `.text` from `0x5853C`, `.data` from `0x20BF0` | `records_menuTask` starts the debug menu, and its functions read the layout and the tables. `records_loadSelectedGrandPrixRecord` has no caller; its body is inlined in the Grand Prix page. |
| `captain_select/teamselect.c` | `.text` from `0x11EA8` | It is the only caller of `copyTeam0RosterToInMemRoster`. `captainSelect_resetForMainMenu` and `captainSelect_initGridCursors` have no callers, and their bodies are inlined there. |
| `character_select/character_select.c` | `.rodata 0x318-0x398` | Only its position pointers (`0xE3C`) use the ten strings after the table. |
| `character_select/team_select_ui.c`, `stadium_select/stadium_select_ui.c`, `main_menu/progressive_scan.c` | `.rodata 0xCF0`, `0xD40`, `0xD90` | Between the tables of `captain_select_overlay.c` and `records_trophy_scene.c` there are three tables and three copies of the debug-menu table (`0x2B0F0`, `0x2D998`, `0x2E328`). Nothing reads the header tables, so the order decides. |

`challenge_save_select.c` builds with `-common on`, as `menu_tables.c` did before. Its two large globals, `saveSelectMessageBox` and `saveSelectWork`, lie in the module's common `.bss` (`0x33FB4C`, `0x33FBCC`). The first takes `0x80 = 0x5C + 0x24` bytes, the size of the two together, which is what the linker does with the first common of an object. No other file reads `saveSelectMessageBox`. `saveSelectState` is in ordinary `.bss` (`0x9E08`) and only this file reads it, so it is `static`.

### The character select panels were one file

`character_select/team_select_ui.c` is `.text 0x73994-0x82EC0`, `.rodata 0xCF0-0xD40`, `.data 0x2B0F0-0x2D998`, `.bss 0xA840-0xABC0`.

- `captainStarIconFrames` (`0x2B3A4`) is read from functions at both ends of that `.text`. `menuBackground_initTask` (`0x82DE8`) reads `menuBackgroundLayout` (`0x2B4DC`).
- `css_updateTeamPanels` holds the inlined bodies of functions from all over the file. In `GYQJ01` it holds `css_endExitAnim` as well.

### Which functions the compiler inlines

These files match without `#pragma dont_inline` because of two limits in MWCC. A function without the `inline` keyword is inlined only if it has at most 30 statements. A call is expanded only if the function's cost (about one per expression node and statement, with the functions it inlines) is within 512, and that limit is halved until the caller's expanded size fits in 7000. `menuTables_reset` and `challenge_buildRecruitMask` are over the first limit. The second decides what `css_updateTeamPanels` inlines.
