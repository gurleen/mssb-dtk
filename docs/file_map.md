# Source file map

What each translation unit in `src/game` — and each named unit in `src/menus` — is for. **`src/game` is the match REL**
— one of the game's four modules; see [Modules](#modules) for the other three and
for where their code does (and does not) live. Since the reorganisation the
**folder is the category**, so this document is mostly a record of *why* each
file sits where it does, and how much that placement is worth trusting.

## How each entry was derived, and how much to trust it

Three kinds of evidence, in descending strength:

1. **Named functions in the file.** After the Ghidra name import, 663 of 1769
   `src/game` functions (37%) carry real names. Where most of a file is named
   and the names agree on a theme, the purpose is not really in doubt.
2. **Call graph.** For files that are still mostly placeholders, what they call
   is very diagnostic — 181 calls to `overrideUIPartTexture` says "icon/HUD management"
   regardless of what the functions are called.
3. **Section layout.** A unit with `text=0` has no code at all and cannot be a
   gameplay file whatever its neighbours do.

Every row is tagged:

| tag | meaning |
|---|---|
| **high** | most functions named, names agree on one theme |
| **med** | a minority named, but consistent and corroborated by the call graph |
| **inferred** | no names at all; placement read off the call graph or section layout |

Files at `high`/`med` confidence were given real names. **`inferred` files
either keep their original `rep_*` names or get a deliberately generic,
descriptive one** (e.g. `star_effect_glow.c`, `practice_model_load.c`) that says
what the code does without claiming specifics the evidence does not support;
the `inferred` tag marks them, so a guess is never buried in something that
reads like a fact.

The **was** column carries each file's original split-tool name, so anything
that still refers to a file as `rep_720` -- Ghidra, older commits, notes --
can be looked up here. Counts are `functions (named)` and total function bytes.

---

## ball/ — 7 files, 82 fns (59 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `ball_collision_burst.c` | `rep_3C80` | 1 (0) | 556 | Particle burst and emitter when the ball hits the stadium (water roll, burst by collision type); sole caller `ballCollisionLogic`. Was `ball_contact_burst.c` until 2026-12-17. | med |
| `ball_fielder_collision.c` | `rep_4090` | 5 (2) | 4,808 | Ball↔fielder collision detection. | med |
| `ball_physics.c` | `rep_540` | 44 (34) | 40,344 | Core ball state machine: bounce/roll, air→landed, fair/foul, dead ball, ground-rule double, hit classification, throw-time estimation. | high |
| `ball_trajectory.c` | `rep_17E0` | 1 (1) | 672 | `categorizeBallTrajectory` only. | high |
| `ball_visuals.c` | `rep_EA0` | 20 (11) | 11,672 | Trail effect, spin, animation sub-passes. | high |
| `collision_primitives.c` | `rep_D0` | 4 (4) | 2,960 | Bounding boxes, triangles, stadium hazards. | high |
| `foul_detection.c` | `rep_1CB8` | 7 (7) | 1,348 | Foul determination and terrain/fielder catchability tests. | high |

## batting/ — 9 files, 92 fns (all named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `at_bat_results.c` | `auto_00_0009CD90` | 17 (17) | 7,508 | At-bat result codes (`DETAILED_RESULT`): outs, strikeouts/walks, bunts, forced runners; `setAtBatResult`, `iterateBatter`; array shuffles and weighted random picks. | high |
| `batter.c` | `game_batter` | 25 (25) | 16,184 | Batter at-bat: swing/bunt decisions, contact and hit-type calculation, launch angle and power, star swings. Nearly fully named. | high |
| `batter_ai.c` | `rep_8C8` + `auto_00_00020A60` | 18 (18) | 10,052 | The CPU batter: `batterAIPlanNextPitch` rolls its plan before each pitch (swing type, bunt, steal, where to stand), then it reads and follows the pitch in the box, decides whether to offer (`batterAIRollSwingAtPitch`) and picks the swing frame and stick. Its tables are in `match_setup/ai_tables.c`, described in `batter_ai.h`. | high |
| `charge_effects.c` | `rep_1F58` | 13 (13) | 4,368 | The charge-up effect of batters and pitchers: particles drawn in (`chargeEffect_*`), the pulsing colour on the model (`chargeTex_*`) and the glow at full charge (`chargeGlow_*`). | high |
| `star_effect_glow.c` | `data_only/rep_3B70` | 2 (2) | 964 | An additive glow quad at the captain star-effect position (shared effects block `+0x440`, set by `scene_effects.c` for star swings and star pitches): `starEffectGlow_queue` builds it, smaller before contact and larger once the ball is hit, and `starEffectGlow_draw` is its draw callback. Nothing calls `starEffectGlow_queue`, so it looks like leftover code; which captain it served is unknown (it links between `star_swing_peach_daisy.c` and `stat_book.c`). `.data 0x271A8-0x273DC` ends at the last eight-byte object. Leave the next four bytes unassigned for alignment. | inferred |
| `star_hit_sprites.c` | `rep_F80` | 9 (9) | 3,100 | `updateAtBatEffects` runs the at-bat effects each frame: swing trail, batter and pitcher charge, captain star swing/pitch effect, contact word, and the replacement model of a Dry Bones hit by a pitch (`dryBonesHitByPitch_*`). It may be the same original file as `ball/ball_visuals.c`, whose `.text` ends where this starts: that file clears the same Dry Bones models and has a copy of the contact word code. | med |
| `star_swing_bowser.c` | `rep_3C28` | 1 (1) | 212 | Bowser / Bowser Jr. branch of the captain star-swing effect dispatch in `scene_effects.c`: an emitter along the ball path. | med |
| `star_swing_peach_daisy.c` | `rep_3AE8` | 5 (5) | 2,708 | The Peach and Daisy star swing and star pitch effect: finds where the ball will be, spawns the effect towards it, and tells `ball_physics.c` when Daisy's hidden ball reappears. | high |
| `star_swing_wario_waluigi.c` | `rep_3D50` | 2 (2) | 888 | Wario / Waluigi branch of the captain star-swing effect dispatch: the garlic trail, the burst when the ball splits, and the decoy's trail. | high |

## pitching/ — 5 files, 69 fns (39 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `perfect_pitch_gfx.c` | `rep_2308` | 8 (1) | 2,040 | Perfect-pitch graphics. | med |
| `pitcher.c` | `rep_1200` | 42 (23) | 25,812 | Windup, release, curve, physics constants, pickoffs, count/at-bat reset. | high |
| `pitcher_ai.c` | `rep_940` | 10 (10) | 3,740 | Pitch selection, curve direction, mound movement, and the AI pickoff roll and execution (`pitcherAIDecidePickoff`, `aIPickoff`). | high |
| `pitcher_fire_effect.c` | `rep_2390` | 4 (1) | 908 | Hand-on-fire effect (`animatePitchersHandOnFire`) and the Mario/Luigi star-swing fire trail (`fn_3_CB538`). `.bss 0x9FD0-0xA018` begins three words before the texture array at `0x9FDC`. | med |
| `pitcher_stamina.c` | `auto_00_0001D86C` | 5 (4) | 1,612 | Reliever swap on low stamina (`pitcherRelief_pickReliever`), lineup copy, `trackLastPitchInfo`, AI urgency tracker. | med |

## baserunning/ — 1 file, 78 fns (48 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `runner.c` | `rep_13B8` | 78 (48) | 55,544 | Human and AI baserunning: direction input, base rounding, overrun, slide/body-check, position and RBI tracking. | high |

## fielding/ — 2 files, 284 fns (196 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `fielder.c` | `rep_AC8` | 225 (165) | 214,836 | Largest gameplay unit. Fielder behaviour end to end: per-frame movement and position, the 29-entry `autoMovement` dispatch table, fielder selection, catches (dive/run/jump/bobble), throw interception and cutoff positioning, wall jumps and clambers, knockouts, minigame fielding. | high |
| `fielder_ai.c` | `rep_18E8` | 59 (31) | 51,548 | Which runner to target, throw-vs-chase, tag plays, throw/run timing estimates. | high |

## camera/ — 2 files, 130 fns (126 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `camera.c` | `rep_720` | 76 (74) | 36,024 | All in-match camera work: live-ball tracking, replay cameras, fielder-action zoom, pause-menu angles, Bob-omb Derby camera. | high |
| `camera_script.c` | `rep_3090` + gap `0xFBD58` (camera scene switching) | 54 (52) | 45,400 | Camera-script interpreter: per-scene scripts (`camSceneScripts`) of `CAM_CMD` commands and their arguments, run by `camScript_runCommands` (state in `CamScript`; some commands call `animation_init` setups and `scene_effects`), scene switching (`camera_switchScene`, `camera_replay`), filter steps, and the script heap and data-file load (`camScript_allocMotionBuffers`, `camScript_loadMotionFile`). Also evaluates the camera motion files, samples splines and follows fielders, runners and the ball. Formerly misread as transform math. | high |

## animation/ — 8 files, 131 fns (57 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `actor_transform.c` | `rep_3F60` | 9 (2) | 3,432 | Actor transform/animation update, chemistry-link graphics. | med |
| `animation_dispatch.c` | `rep_E08` | 29 (28) | 28,068 | Central dispatcher — per-role entry points for fielder, runner, batter, pitcher, minigame, match. | high |
| `animation_init.c` | `rep_A78` | 7 (1) | 2,044 | `initVsSituations` plus the helpers that apply animation setup-table entries; the camera-script VM calls them. | med |
| `defence_animation.c` | `rep_FE0` | 4 (3) | 1,544 | `animateDefence` (writes `hugeAnimStruct` objects 0–8 for the fielders), `computeAdjustedFielderOrientation`, `hideAllFielderModels`. | high |
| `offence_animation.c` | `rep_1090` | 6 (4) | 1,092 | `animateOffence`: writes `hugeAnimStruct` objects 9–12 from `g_Runners`; called next to `animateDefence` in the per-frame chain. | high |
| `keyframed_sprite_effect.c` | `hud/rep_21F8` | 3 (3) | 952 | A 16-frame keyframed sprite effect drawn through `scene_effects.c`'s sprite-animation player (`fn_3_BF8F8`) with its own node evaluator (scale, X translate, Y/Z rotation, alpha), the shared effects textures and a SRCALPHA/DSTALPHA blend. Nothing calls `keyframedSpriteEffect_draw`/`_stop` or writes its state, so it looks like leftover code; not a HUD element, hence `animation/`. What it showed is unknown. | inferred |
| `scene_effects.c` | `rep_1E08` | 57 (13) | 26,372 | Sprites, dust clouds, sun, fireworks, contact-word sprites, pause-state visuals. | med |
| `star_sparks.c` | `rep_3E58` | 16 (3) | 7,524 | Star-spark particle effects over a shared template: `fieldingSpawnSpark`/`starSparks_startForFieldingAbility` (used by fielders and runners), star-swing transforms (`starSparks_spawnAtBall`), and the Magikoopa catch animation. | med |

## hud/ — 5 files, 66 fns (33 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `hud_gauges.c` | `rep_1770` | 15 (9) | 13,292 | Star gauge, score/inning HUD, ball-strike-out counter, on-base chemistry links, and `matchHudDrawingControl`, which registers those draws. `.data 0xF4A8-0xF4E0` starts at the first table. The linker supplies the four alignment bytes at `0xF4A4`. | high |
| `hud_scoreboard.c` | `rep_16B8` | 43 (23) | 23,588 | Scoreboard, RBI score updates, star-chance HUD, diamond minimap, end-of-game animation. Owns `.data 0x8D88-0xF4A4`, the HUD, minigame and practice UI descriptor tables formerly in `data_only/data_8D88.c`. | high |
| `outs_indicator.c` | `rep_1610` + 2 fns from `character_loading.c` (now `sound/sound_bank_loading.c`) | 3 (0) | 840 | Outs indicator: creates the two out lamps and updates them each frame from `g_BallsStrikesOuts.outs` (Toy Field: outs remaining) via `setUIPartTextureFromElement`. | med |
| `runner_items.c` | `rep_9B0` | 4 (0) | 708 | Small helpers used by the versus screens and replay (a `VsFadeItem` callback, an `AnimScreenState` setter, fielder roster-slot setup). No HUD drawing; the name is provisional. | inferred |
| `toyfield_score_update.c` | `rep_1668` + `auto_00_0009143C` | 1 (1) | 228 | `hud_ScoreUpdate_ToyFieldOffScreenPlayers`: queues the off-screen-player and RBI score-update drawing functions. Matching. | high |

## math/ — 2 files, 34 fns (31 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `game_math.c` | `rep_1838` | 26 (24) | 5,524 | Angle and vector library: short-angle↔radian conversion, `atan2`, normalisation, line intersection, clamping, game RNG. | high |
| `spline.c` | `rep_140` | 8 (7) | 8,496 | Generic 2D/3D spline build, resample and evaluate; `spline2D_evaluatePoints` is the baserunning wrapper. Also used by the camera, scene effects and Star Dash. | high |

## sound/ — 2 files, 56 fns (20 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `m_sound.c` | *(unchanged)* | 39 (19) | 22,208 | Stadium emitters, ball-bounce SFX, height-based adjustment, at-bat cues, replay transition. | high |
| `sound_bank_loading.c` | gap `0x90754` | 17 (1) | 2,464 | Match-load steps that load, push and free sound banks: per-character voice banks, per-stadium banks and minigame banks (`audioFileDescriptors`, `fn_800216F8`/`fn_80021518`/`fn_800214D0`), called from `match_loading.c`. Was `match_setup/character_loading.c` until 2026-12-17. | med |

## match_setup/ — 19 files, 122 fns (91 named)

The glue that stands a match up and tears it down — loading and transition state,
controller input, the versus/championship/home-run screens and pause entry — plus the
match top level, end-of-game screen and state machine (`match_main.c`, `match_end.c`,
`match_flow.c`; one original unit each, see
[the 2026-10-18 re-split](splits.md#the-match-units-between-fielderc-and-animation_dispatchc-2026-10-18)). Replay, stat bookkeeping and challenge-mode units
moved out to `replay/`, `stats/` and `challenge/` on 2026-10-08.

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `ai_defaults.c` | `rep_868` | 1 (1) | 668 | `setDefaultAIValues`. | high |
| `ai_tables.c` | `data_only/data_1880.c` | 0 (0) | — | Data-only TU: the AI probability tables and constants (`.data 0x1880-0x1D28`): pitcher AI (`invertAILevels`, `chargePitchProb`, `perfectPitchProb`, `changeUpProb`, `pickOffProb`, ...), then batter AI, `aiDashProbabilities`, fielder-AI, runner and batter-steal tables. Users (`batter_ai`, `pitcher_ai`, `fielder`, `fielder_ai`, `runner`, `ai_defaults`) all reach it by symbol; the pitcher tables come before the batter tables although `batter_ai.c` links first, so it is not any code unit's own `.data`. The versus-screen tables from `0x1D28` belong to `versus_screens.c`. | med |
| `at_bat_setup.c` | `auto_00_0001E154` | 3 (3) | 664 | Between-at-bat setup: `betweenABSetPitcherBatter`, lineup/batting-order snapshot (`copyLineupsForPauseMenu`), `initializeAIConstants`. | med |
| `character_constants.c` | `data_only/data_69C0.c` | 0 (0) | — | Data-only TU of per-character / per-actor constants (`.data 0x69C0-0x8088`), mostly 54-row tables indexed by character: `BatterHitbox`, `ChargePowerConstants`, `hitByPitchHitboxes`, `runnerCharConsts`, `FielderHitboxConsts`, `throwWindupReleaseFrames`, `bodyCheckAnimFrames`, `characterHeightsCm`; also a few per-fielder-position flag bytes and a minigame `UIRecordDescriptor` table. Users across batting, pitching, baserunning, fielding, animation, `roster_init` and the minigames all reach it by symbol. | med |
| `gameplay_tables.c` | `data_428C` | 0 (0) | — | Field coordinates, bounce, hit-trajectory, fielding and bobble constants; challenge coin tables, `CommonUIFiles_matchEnd` and star power costs (0x5FF4-0x6510, formerly `match_flow_data.c`). Has no `repHeaderData` of its own, like `match_setup/ai_tables.c` and `match_setup/character_constants.c`; whether it is a separate data file or `match_main.c`'s / `match_end.c`'s `.data` is open (no pooled reference decides it). | inferred |
| `controller_input.c` | `rep_10E8` | 3 (3) | 2,012 | Controller input reading and magnitude interpretation; `resetInputTrackers`. | high |
| `game_rel_entry.c` | `rep_0` | 0 (0) | — | REL `_prolog`/`_epilog`; a leftover debug mode/stadium picker (`fn_3_258`, whose data still lists Japanese NPB stadium names) and the roster ARAM load (`debugLoadRosters`). | med |
| `loading_state.c` | `rep_60` | 1 (1) | 632 | `manageLoadingState`. | high |
| `match_end.c` | `match_flow.c` `0x5B220-0x5C418` + `rep_D68` | 8 (4) | 4,600 | End-of-game screen (`matchEndGameScreenFunction`, `endOfGame_menuControl`), the shared exit-menu helpers used by the pause, practice and minigame menus (`exitMenu_main`, `fn_3_5B220`/`5B368`/`5B408`), challenge coin award (`fn_3_5B41C`) and `startChallengeModeMatch`. Owns the 12-entry jump table at `.data 0x6510`. | med |
| `match_flow.c` | `auto_00_0005985C` (`0x5C418-0x60768`) + `rep_DB8` | 30 (26) | 17,232 | The in-play state machine: `baseballMatchSimulation`, `newPitch`, `checkIfPlayOver`, `handleDeadBall`, `processScoreChanges`, `inningChange`, `switchHalfInning`, `endOfMatch`, `initializeGame`. | high |
| `match_loading.c` | `auto_00_0005985C` + `rep_CC8` | 9 (3) | 3,436 | Step-wise in-game / match-end file and ARAM loaders keyed on game mode; `QueueTextToDisplay` event queue; Toy Field character files. | med |
| `match_main.c` | `match_flow.c` `0x5A684-0x5B220` + `rep_D18` | 9 (8) | 2,972 | Match top level: `gameSimulationFunction` -> `simulate1FrameOfTheGame` -> `exitToMenuControl`, `initGameState`, `initMatchSettingsAndStartLoad`, and the tiny `SetGameStatus`/`resetCount`/`configureTeamsForGame_Unused` used across the REL. `Matching`. | med |
| `match_scene.c` | `rep_1720` + `auto_00_00097144` | 15 (14) | 8,804 | In-match scene orchestration: `manageEventStates` (event/text queue), `animateMatchScene` (per-frame HUD, pause, MVP and scoreboard dispatch), `initMatchHud`, HUD teardown, and the pause menu (controls screen, option list, sub-panel, page indicator, team management). Code-only gap adopted by the header-only `rep_1720` TU. | high |
| `match_transitions.c` | gap `0x6B4C8` | 6 (5) | 2,524 | Transition loaders used by `match_flow`/`versus_screens` (`loadMVPCharacter`, `loadRunnerActors`, `loadFieldingTeamGraphics`) and `animateShadows_nonBall`. | med |
| `pause_menu.c` | `rep_1A80` | 22 (9) | 13,256 | Pause controls, position swaps and pitcher and catcher loading. `.data 0xF510-0xFA68` starts at the first table. Leave `0xF50C-0xF510` unassigned for alignment. | high |
| `roster_init.c` | `rep_1188` | 7 (7) | 7,700 | Roster setup — stats into the in-memory batter/pitcher/fielder structs. | high |
| `scene_skip.c` | `auto_00_0006C854` | 3 (3) | 1,332 | `checkForButtonPressToSkip` (first player to press a skip button, human/CPU and minigame-slot aware), its inlined per-player test `isSkipButtonPressedForPlayer`, and `rumblePlayer`. No .rodata of its own, so it may originally belong to a neighbouring TU. | med |
| `transition_init.c` | `rep_1038` | 7 (5) | 1,388 | Transition initialisation, inning-end reset, non-minigame graphics. | med |
| `versus_screens.c` | `rep_A00` | 20 (9) | 11,608 | Versus screen, championship screen, home-run trot, post-replay celebrations. Owns `.data 0x1D28-0x3C40` (`AnimSetupEntry` table, home-run camera scene IDs, `vsSituations`, matchup table). | high |

## replay/ — 2 files, 13 fns (12 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `replay_inputs.c` | `rep_1330` | 7 (6) | 4,720 | Replay trigger and playback: `determineIfReplayShouldPlay`, skip button, restore the `g_Stats` snapshot, save live structs, per-frame input playback (`useReplayInputs`). | high |
| `replay_state.c` | `auto_00_0007CE90` | 6 (6) | 2,316 | `replay_update`, snapshot of every game struct into `g_Stats` at the start of the play (`PlaySnapshot`), last-play stats, per-frame replay input recording. | high |

## stats/ — 4 files, 49 fns (42 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `run_scoring.c` | `auto_00_0009C578` | 1 (1) | 860 | `runScored`: score, go-ahead/comeback, pitcher runs-allowed bookkeeping. | high |
| `stat_book.c` | `rep_3BD8` + `auto_00_0015C5F4` | 11 (11) | 12,160 | Post-game stat book: `compileStatsForBook` (per-player batting/pitching page totals), `drawBookNumbers`, the page/team/scroll state machine (`statBook_init`/`_update`), MVP banner and MVP scoreboard scenes, `animateMVP_GameEnd`. `rep_3BD8` owned only the repHeaderData .rodata block; this code-only gap sits at the matching place in .text order and uses no float constants, so it is that TU's code. `.data 0x273E0-0x27C98` starts at the first UI record. `0x273DC-0x273E0` is an alignment gap. | high |
| `stat_lookups.c` | `auto_00_0006D4A0` | 3 (3) | 368 | Per-player stat lookups: `getAdjustedPitcherStamina`, `checkFieldingStat`, `calculateChemistry`. | high |
| `stat_tracking.c` | `auto_00_000759BC` + `rep_12D0` + `auto_00_0007976C` | 34 (27) | 25,188 | Everything the match counts: stats per at-bat result, steals and pickoffs, MVP, winning/losing/save pitcher, bookkeeping after a play (errors, forced-out targeting, total bases), pitch counts, new-inning resets, `initializeStats`. One file, because the demos inline functions across the three parts. | high |

## challenge/ — 1 file, 22 fns (20 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `star_missions.c` | `rep_3DA8` + `auto_00_001658F0` | 22 (20) | 23,384 | Challenge-mode star missions (quantity-based, offensive, whole-game, per-pitch tracking, mercy recruiting) and scout-flag missions (`shouldScoutMissionBeEnabled`, `decideScoutFlagMission`, reward assignment). | high |

## stadium/ — 11 files, 373 fns (120 named)

**The five `sta_c*.c` filenames are CONFIRMED original filenames, not
inferences.** Each of those units emits its own source filename as an
`OSPanic`/assert `__FILE__` string in its own `.rodata` — `"sta_c0.c"` in
`.rodata:0x64` of the Mario Stadium unit, and likewise `"sta_c2.c"`,
`"sta_c4.c"`, `"sta_c5.c"`, `"sta_c6.c"` in the Wario Palace, Peach Garden, DK
Jungle and Toy Field units. That is the same evidence tier as `yd_step.c` and
`teamselect.c` in the menu REL (see below): direct evidence from the shipped
binary rather than any inference tier in this document, so these files were
renamed from their earlier descriptive repo labels (`stadium_mario.c`,
`stadium_wario_palace.c`, `stadium_peach_garden.c`, `stadium_dk_jungle.c`,
`stadium_toy_field.c`) to the names the developers actually used, per the
"official/known names beat repo-invented labels" rule. `stadium_framework.c` has
**no** such string in its own `.rodata`, so it keeps its descriptive repo name.

**`sta_c1.c` (Bowser Castle) and `sta_c3.c` (Yoshi Park) are INFERRED names, not
confirmed.** Neither unit contains a `__FILE__` string (no assert calls), and
`sta_c1`/`sta_c3` appear nowhere in `game.rel` or `main.dol`. The names follow
from the pattern of the five confirmed files: each is `sta_c<N>.c` where `N` is
the stadium's `STADIUM_ID` (Mario 0, Bowser 1, Wario 2, Yoshi 3, Peach 4, DK 5,
Toy 6), which leaves exactly 1 and 3 for these two. They were previously
`stadium_bowser_castle.c` / `stadium_yoshi_park.c` (originally `rep_1FD8` /
`rep_2998`). If a filename string for either ever turns up, it overrides this.

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `sta_c0.c` | `sta_c0` | 8 (4) | 5,232 | Mario Stadium (`loadMarioStadium`, fan animation). `.bss 0x9F38-0x9FCC` ends where `pitcher_fire_effect.c` begins. | high |
| `sta_c1.c` | `rep_1FD8` | 49 (14) | 31,256 | Bowser Castle — thwomps, fireballs, star pads, screen shake. Filename inferred from the `sta_c<STADIUM_ID>` pattern. | high (name: inferred) |
| `sta_c2.c` | `sta_c2` | 88 (23) | 53,608 | Wario Palace — chain chomp state machine, sand/star hazards, haze texture. | high |
| `sta_c3.c` | `rep_2998` | 32 (15) | 15,388 | Yoshi Park — piranha plants (catch/spit/aim), nado. Filename inferred from the `sta_c<STADIUM_ID>` pattern. Also the park-plant draw (`parkPlant_drawShadows`). | high (name: inferred) |
| `sta_c4.c` | `sta_c4` | 27 (2) | 14,612 | Peach Garden (`loadPeachGarden`). | med |
| `sta_c5.c` | `sta_c5` | 72 (28) | 42,004 | DK Jungle — Klaptrap AI (roam/chase/launched), barrel cannon, barrel physics. | high |
| `sta_c6.c` | `sta_c6` | 32 (4) | 14,496 | Toy Field (`loadToyField`, object collisions). | med |
| `stadium_draw.c` | `rep_1C0` | 14 (3) | 9,564 | Stadium and stadium-object drawing, inning score display. | med |
| `stadium_framework.c` | `rep_1D58` | 39 (23) | 8,800 | Shared framework: object/hazard loading, bounding boxes, collision triangles, lighting. Used by all stadiums. | high |
| `stadium_scoreboard_digits.c` | `rep_4138` | 9 (2) | 2,964 | In-stadium scoreboard digits: world-space quads for score, inning and ball/strike/out (`scoreboardDigits_update`); only Mario Stadium (`sta_c0`) calls it. | med |
| `stadium_star.c` | `rep_23E8` | 3 (2) | 368 | The stadium star: `stadiumStar_award` (called by every hazard stadium — Wario Palace, Peach Garden, DK Jungle, Bowser Castle, Yoshi Park) spawns the star at the hit position, plays the star sound and gives the batting team a star (max 5); `stadiumStar_update` drifts and spins it for 80 frames. No filename string in the binary, so the name is descriptive. | high |

## minigame/ — 15 files, 648 fns (601 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `barrel_batter.c` | `rep_34B0` | 39 (19) | 21,384 | Barrel selection/replacement, hit scoring. | high |
| `bobomb_derby.c` | `rep_31F0` + 2 fns from `minigame_framework.c` | 28 (28) | 12,016 | Scoring, batter AI (incl. its clear-AI and AI-input routines at `0x1104A8`), pitch transitions, load. `.bss 0xB698-0xB6B8` holds an unused byte, the firework toggle and an unreferenced block that could also belong to a neighbour. | high |
| `chain_chomp_sprint.c` | `rep_36D8` | 37 (37) | 21,684 | Chain Chomp Sprint. | med |
| `kinoko.c` | `stadium/kinoko.c` | 15 (14) | 13,260 | The power-up ribbon effect: six colour-cycling ribbons trail from a powered-up minigame player's hands, torso, head and feet, plus a pulsing TEV glow layer. Called only by Star Dash and Chain Chomp Sprint. | high |
| `minigame_effects.c` | *(unchanged)* | 125 (125) | 68,304 | Shared effects and pitching-machine animation: 187 `rand`, `allocParticleEffect`, `GXSetBlendMode`/`ZMode`, `sin`/`cos`, 17 calls to `pitchingMachinePitching`. Named functions span Barrel Batter, Wall Ball and Bob-omb Derby, so this is common effect code rather than one minigame. | inferred |
| `minigame_fielder_anim.c` | `rep_2940` | 9 (8) | 5,624 | Minigame fielder animations, Toy Field coin models, character-select and results fielder placement. | med |
| `minigame_framework.c` | `rep_31A0` | 59 (58) | 38,392 | Shared minigame state machine: mode dispatch on `GAME_STATUS`, character select, stadium load, grand-prix ordering, rankings and coin awards, and the per-minigame constant tables in its `.data`. | high |
| `minigame_winner_spotlight.c` | `data_only/rep_3CE0` | 7 (7) | 3,332 | Minigame results spotlight: the screen dims, then up to four light beams (sized per character) with ground discs come down on the winners. `minigame_fielder_anim.c` starts it (`minigameWinnerSpotlight_start`, `_show` next to `minigameWinnerStars_spawn`), `scene_effects.c` queues the draw each frame while it is active (`_queue` -> `_draw`), and `minigame_framework.c` / `toy_field.c` stop it next to `minigameWinnerStars_stop`. `_clearDepth` resets the depth buffer with a full-screen quad. | med |
| `minigame_hud.c` | `hud/rep_3448` | 70 (65) | 66,516 | Score panels, timers, banners and icons. The result display and its encoder now start this unit at `.text 0x11D780`. The first table is `hudPlayerPositions` at `.data 0x226E0`. | high |
| `minigame_models.c` | `rep_3310`, then `pitching_machine.c` | 60 (60) | 28,900 | Load, update and unload models for all minigames. The shared archive loader ends at `.text 0x11D780`. The last model constant at `.data 0x226DC` precedes the HUD tables. | med |
| `piranha_panic.c` | `rep_37A8` | 36 (36) | 22,292 | Piranha Panic. | med |
| `star_dash.c` | `rep_3520` | 71 (71) | 39,092 | Star Dash. | med |
| `toy_field.c` | `rep_28A8` | 37 (36) | 31,832 | Toy Field gameplay — points, ball state, inning transitions, pause. | high |
| `toy_field_hud.c` | `rep_2BF8` | 26 (8) | 20,112 | Toy Field off-screen character indicator. | high |
| `wall_ball.c` | `rep_3290` | 29 (29) | 13,060 | Wall breaking/replacement, AI pitching, pitcher rotation. | high |

The [minigame split](splits.md#minigame-hud-in-gamerel) moves eight functions
from the model unit to the HUD. Both units remain `NonMatching`. The split
follows the result screen calls and the table references.

## practice/ — 10 files, 105 fns (91 named)

Every practice function is now in a practice unit: menus, the
practice modes (batting, fielding, pitching, baserunning, free fielding),
guided instructions and pause handling, and the scene/HUD code.

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `baserunning_practice.c` | `rep_1C68` + unassigned `.text` | 6 (4) | 2,352 | Baserunning practice setup, control, level completion and transition helpers. The contiguous code and header table support this grouping; the original TU boundary is inferred. | med |
| `batting_practice.c` | `rep_1AD0` + unassigned `.text` | 12 (12) | 3,484 | Batting practice state machine, play setup, success tests and completion tracking. Owns `g_Practice`. | high |
| `fielding_practice.c` | `rep_1B20` + unassigned `.text` | 16 (15) | 4,436 | Fielding practice state machine, the hit of each play, AI swing decision and completion tracking. | high |
| `free_fielding_practice.c` | `rep_3A98` + tail of old `practice_scene.c` | 8 (8) | 2,568 | Free fielding practice: load, switcher, control, memory reset. | high |
| `guided_practice.c` | `rep_1B70` + unassigned `.text` | 28 (28) | 11,556 | Guided instructions, practice pause/menu controls, input reset and CPU input playback, `transitionToPlayerControl`, the per-frame dispatcher `practiceSimulation`, and practice screen, roster and character loading. | high |
| `pitching_practice.c` | `rep_1C18` + unassigned `.text` | 14 (4) | 4,608 | Pitching practice ball control and state machine. | med |
| `practice_menu.c` | `rep_1BC8` + unassigned `.text` | 9 (8) | 5,288 | Practice main/sub menu state handling, character-select menu and its cursor update, menu screen switching. Owns the three jump tables at `.data 0x10A30-0x10A90`. | med |
| `practice_model_load.c` | `data_only/rep_3E00` | 2 (2) | 616 | Practice-mode model load: `practiceModel_loadStep` (polled by the practice loading flow `loadPracticeFiles` in `match_loading.c`, which `match_main.c` installs only for `GAME_TYPE_PRACTICE`) ARAM-loads one packed file (actor layout, geometry, texture, animation) and `practiceModel_setup` unpacks it into a one-actor `hugeAnimStruct` model table. Which model it is has not been identified. | inferred |
| `practice_scene.c` | `rep_3A48` + unassigned `.text` | 20 (20) | 12,140 | Practice instructions, goal HUD, menus' scene updates and HUD drawing. | high |

## src/menus — the menu REL

### Folders (2026-12-21)

| Folder | Holds |
|---|---|
| `system/` | what every screen shares: REL entry, boot, screen switching, music, camera, menu tables, work area |
| `main_menu/` | the progressive scan question, the title screen and the main menu |
| `options/`, `dictionary/`, `records/` | one screen each |
| `captain_select/`, `character_select/`, `stadium_select/` | the three selection screens; `character_select/` also has the team panels it shares with captain select |
| `challenge/` | Challenge mode: save files, map, shop, messages, movies, star missions, results |

Four files hold only the table of `header_rep_data.h`: `system/empty_file_1.c` to `empty_file_3.c`, between `menu_rel.c` and `menu_boot.c`, and `stadium_select/empty_file_4.c`, between `character_select.c` and `stadium_select.c`. Each marks an original file that no code is known to belong to. The linker keeps uncalled and empty functions in this module, so these files probably had no code in this build. Their names are made up. They were `data_only/rep_0060`, `rep_00B0`, `rep_0100` and `rep_0398`, which is how other notes here still refer to them.

Files that got a new name in this round:

| file | folder | was |
|---|---|---|
| `model_state_reset.c` | `system/` | `settings_reset.c` |
| `after_match.c` | `system/` | `challenge/challenge_file_select.c` |
| `progressive_scan.c` | `main_menu/` | `memory_card_check.c` |
| `challenge_windows.c` | `challenge/` | `text_37F04.c` |
| `challenge_window_ui.c` | `challenge/` | `text_35EC0.c` |
| `challenge_player_growth.c` | `challenge/` | `text_3A8FC.c` |
| `challenge_shop.c` | `challenge/` | `text_3C03C.c` |
| `challenge_map_events.c` | `challenge/` | `text_3E38C.c` |
| `challenge_save_select.c` | `challenge/` | `text_50898.c` |
| `challenge_save_select_ui.c` | `challenge/` | `challenge/challenge_map_hud.c` |

Merges and renames of 2026-12-22 ([evidence](splits.md#2026-12-22-menusrel-files-put-back-together)):

| file | folder | was | confidence |
|---|---|---|---|
| `challenge_common.c` | `challenge/` | `challenge_star_missions.c`, `challenge_character_progress.c`, `rep_08E8.c`, `challenge_results.c` and the first functions of `challenge_message.c` | merge high, name low: the helpers and rules the other Challenge, dictionary and records files call |
| `dictionary.c`, `records_screen.c` | `dictionary/`, `records/` | `text_579B4.c`, one half each | high |
| `character_select.c` | `character_select/` | `position_labels.c` (once `rep_0318.c`) is now part of it | high |
| `stadium_select_ui.c`, `progressive_scan.c` | `stadium_select/`, `main_menu/` | took the tables `rep_0D40` and `rep_0D90` | high, by order |
| `team_select_ui.c` | `character_select/` | `text_744C8.c`, `lineup_and_z_menu.c`, `text_78F78.c`, `text_7BFF8.c`, `text_7E380.c`, `team_panels.c` (once `text_8082C.c`) and the first three functions of `stadium_select_ui.c` | merge high, name medium |
| `dictionary.c`, `challenge_save_select.c` | `dictionary/`, `challenge/` | `menu_tables.c` (once `text_53408.c`): `challengeSaveSelectScreen` went to `challenge_save_select.c`, the rest to `dictionary.c` | high |

Thirteen more table-only files were folded into files that lacked the table: `rep_0010` into
`menu_rel.c`, `rep_0150` into `menu_boot.c`, `rep_0278` into `menu_utils.c`, `rep_02C8` into
`main_menu.c`, `rep_06E0` into `challenge_tables.c`, `rep_0898` into `challenge_shop.c`, `rep_09B8`
into `challenge_message.c`, `rep_0A08` into `challenge_save_select.c`, `rep_0C50` into
`character_select_overlay.c`, `rep_0CA0` into `captain_select_overlay.c`, `rep_0F10` into
`challenge_save_select_ui.c`, `rep_0FD8` into `title_screen.c`, `rep_11C0` into `options_ui.c`. For
`rep_0010`, `rep_0F10`, `rep_0FD8`, `rep_11C0` the owner is the only file in the gap without a
table. The others went to the first files in link order, which the binary does not decide.

The rest of this section is the older record, with file names brought up to date. A file keeps its
`rep_XXXX` or `text_XXXXX` name until its evidence clears the same bar used for `src/game` above.

On 2026-10-19 every remaining unclaimed `.text` gap except `0x0-0x110`
(`_prolog`/`_epilog`) and `0x13BA4-0x14574` (now
`captain_select/debug_unlocks.c`) was cut into 35 `text_XXXXX.c` stub units, named by
`.text` offset like `text_01254.c`. These are address-window cuts of roughly
8-10 KB at function boundaries, not recovered TU boundaries: a single gap may
belong to the neighbouring `rep_XXXX` unit or to one of the rodata-only
`repHeaderData` slots next to it, so expect merges and renames later.

The split then had 75 units. Of these, 55 contained code and 20 had
only `.rodata`. The latter are `rep_0010`, `rep_0060`, `rep_00B0`,
`rep_0100`, `rep_0150`, `rep_0278`, `rep_02C8`, `rep_0318`, `rep_0398`,
`rep_06E0`, `rep_0898`, `rep_09B8`, `rep_0A08`, `rep_0C50`, `rep_0CA0`,
`rep_0D40`, `rep_0D90`, `rep_0F10`, `rep_0FD8` and `rep_11C0`.
The former `.rodata` units `rep_07F0.c` (now `challenge/challenge_movie.c`) and `rep_0CF0.c` (then `progressive_scan.c`; the table is now `team_select_ui.c`'s) contain
movie playback and a memory card check, respectively.

The table below records the original priority list from the 2026-08
objdiff report. For current scores, use the build report.

| unit | fuzzy % | fns | notes |
|---|---|---|---|
| `challenge/challenge_map_objects` (was `rep_1028`) | 2.72% | 88 | large, unnamed |
| `challenge/challenge_map_actors` (was `rep_0B08`) | 1.33% | 132 | large, 1/132 named (`mapActor_runAway`) |
| part of `challenge/challenge_common` (was `rep_08E8`) | 1.02% | 45 | unnamed |
| `records_trophy_scene` | 0.78% | 17 | the 3D scene on the records screen (was `rep_0DE0`) |
| `challenge/challenge_board` (was `rep_0788`) | 0.65% | 150 | unnamed; likely the character-select engine (its largest function calls `changeScreenVariables` with team-select/challenge-map/main-menu targets, the css transition set) |
| `challenge/challenge_map_models` (was `rep_0F60`) | 0.61% | 25 | unnamed |
| `challenge_map_warp` | 0.58% | 1 | the challenge map's warp task, single function (was `rep_0840`) |
| `menu_camera` (was `rep_10C0`) | 0.53% | 11 | menu-scene camera: presets, spring smoothing, debug free-look |
| `records_screen` (was `rep_0AB0`) | 0.23% | 12 | 1/12 named (`recordsScreen`) |
| `menu_tables_init` (was `rep_0730`) | 0.12% | 1 | unnamed, single function |

The 2026-08 report also placed `menu_music` (then `rep_01A0`) at 98.50% fuzzy with 9/10
functions matched. This menu sound unit now links as `Matching`.

### Menu code and data boundaries

Use `config/GYQE01/menus/splits.txt` for the current offsets. The filenames
`challenge_windows.c`, `challenge_player_growth.c`, `challenge_map_events.c` and
`challenge_save_select.c` retain their earlier offsets so that headers, build entries
and checkpoints use the same paths. For `NonMatching` units, the final
link uses the extracted object. The boundaries remain provisional.
See [the split history](splits.md) for the link evidence.

| File | Section ranges | Purpose |
|---|---|---|
| `main_menu.c` | `.data 0x180-0x71C` | The debug table, file descriptors and menu names precede the jump tables at `0x624`. |
| `character_select/character_select.c` | `.data 0x720-0x1000`, `.bss 0x3A0-0x758` | Character selection tables, handedness and saved roster IDs. |
| `challenge_window_ui.c` | `.text 0x35EC0-0x37460`, `.data 0x12040-0x12170` | Challenge screen controls and their two jump tables, up to the first movie descriptor. |
| `challenge/challenge_movie.c` | `.text 0x37460-0x37D98`, `.rodata 0x7F0-0x840`, `.data 0x12170-0x12298`, `.bss 0x15A0-0x15B8` | Movie playback, constants, file descriptors, callback table and decoder work area. |
| `challenge_windows.c` | `.text 0x37D98-0x399C0` | Challenge screen tasks, starting with the timer after the movie. The record grid table at `0x122B8-0x12304` now belongs to `challenge_player_growth.c`. |
| `challenge_player_growth.c` | `.text 0x399C0-0x3BD88`, `.data 0x122B8-0x12350` | Both record grids and the adjacent jump tables at `0x122B8` and `0x12304`. |
| `challenge_shop.c` | `.text 0x3C03C-0x3E058`, `.data 0x12370-0x12430` | Ends before the pair of map task jump tables. |
| `challenge_map_events.c` | `.text 0x3E058-0x4078C`, `.data 0x12430-0x124A8` | Map tasks with adjacent phase switches at `0x3E058` and `0x3E38C`. |
| `challenge/challenge_script.c` | `.text 0x4078C-0x42708`, `.data 0x12CE8-0x12EA8`, `.bss 0x15B8-0x55B8` | Challenge script runner, source pointer, jump table and script buffer. |
| `challenge_common.c` | `.text 0x42708-0x4EB9C`, `.rodata 0x8E8-0x9B8`, `.data 0x12EA8-0x13460`, `.bss 0x55B8-0x55E8` | Shared Challenge code: star missions, scout flags and recruits, coins, match and minigame setup and results, menu lists, the character preview and its lights, number and glyph strings, angle helpers, and loading and freeing the shared textures. |
| `challenge/challenge_message.c` | `.text 0x4EB9C-0x5163C`, `.rodata 0x9B8-0xA08`, `.data 0x13460-0x1F4D8`, `.bss 0x55E8-0x9E08` | Script interpreter, glyph helpers, script storage and text buffers. |
| `challenge_save_select.c` | `.text 0x5163C-0x535B0`, `.rodata 0xA08-0xA58`, `.data 0x1F4D8-0x1F8F0`, `.bss 0x9E08-0x9E10`, common `.bss 0x33FB4C-0x33FBF0` | The Challenge save file screen. Its jump table precedes the dictionary data. |
| `dictionary.c` | `.text 0x535B0-0x5853C`, `.data 0x1F8F0-0x20BEC`, `.bss 0x9E10-0xA168` | Dictionary task, main screen, row callbacks and debug menu, and the menu table functions that the Records and Challenge screens also call. |
| `menu_work_buffer.c` | common `.bss 0x1034C-0x33FB4C` | Team-star state, camera, eight pointers and the Challenge, Records and Dictionary workspace. High confidence in the linked layout. The team-star fields past +8 remain unknown. |
| `records_flags.c` | common `.bss 0x33FBF0-0x33FBF8` | Four actor control flags and a signed selector. High confidence from the writers in Records and the reads in `records_trophy_scene.c`. |
| `records_screen.c` | `.text 0x5853C-0x6832C`, `.data 0x20BF0-0x2A1E4` | Records screen, its layout and callbacks, and its debug menu. Includes the former `text_5E84C.c`, `text_60F7C.c`, `text_636A4.c` and `text_65E50.c`. |
| `challenge/challenge_map_actors.c` | `.data 0x2A340-0x2A3C0` | Selection code uses the 12-byte vector before the jump tables at `0x2A34C`. |
| `captain_select/captain_select_overlay.c` | `.text 0x72814-0x73994`, `.data 0x2AC60-0x2B0EC` | Team-select overlay states (dispatcher `fn_2_7308C`, init `fn_2_73758` scheduled by `teamselect`, exit `fn_2_738C8`), with its debug-menu table copy and UI list. |
| `team_select_ui.c` | `.text 0x73994-0x82EC0`, `.rodata 0xCF0-0xD40`, `.data 0x2B0F0-0x2D998`, `.bss 0xA840-0xABC0` | The team panels of the captain and character select, with every animation step of the two screens, the lineup and Z menus, stat bars and chemistry stars. Also the main menu's button scene and the shared menu background. |
| `stadium_select/stadium_select_ui.c` | `.text 0x82EC0-0x854B0`, `.rodata 0xD40-0xD90`, `.data 0x2D998-0x2E328`, `.bss 0xABC0-0xB298` | Stadium selection, animation and cursor state. |
| `progressive_scan.c` | `.text 0x854B0-0x8563C`, `.rodata 0xD90-0xDE0`, `.data 0x2E328-0x2E608` | The progressive scan question and its jump table after the debug labels. |

### Early menu screens

The former ~69 KB unclaimed block (`.text:0x1254`-`0x12238`) that held most of
the menu REL's well-known named functions -- `mainMenuScreen`, `optionsScreen`
callers, `teamSelectScreenMain`, `selectStadiumScreen`, `stadiumRandomizer`, and
the whole `css*` family -- was chunked into three stub units so it could be
scored (2026-09). A rodata-correlation heuristic
could not split it (no rodata references at all), so the chunks were
address-window cuts at named-function family boundaries, **not** recovered
TU boundaries, named by `.text` offset rather than a `repHeaderData` slot to
make that explicit. Once fully implemented, one of the three cuts (`text_01254.c`, now `menu_utils.c`)
turned out to straddle a real boundary and was split again -- see below; the
other two are still address-window cuts, unconfirmed as real TUs:

| unit | .text | fns (named) | bytes | what the names say |
|---|---|---|---|---|
| `menu_utils.c` | `0x1254`-`0x1578` | 11 (0) | 660 | generic utility grab-bag: saturating-add helpers, a wide-string compare, an insertion sort, an LCG. No data references, no theme, no callers/callees outside the unit. |
| `main_menu.c` | `0x1578`-`0x323C` | 15 (4) | 7,364 | `cursorSndFx`, `mainMenu_update`, `mainMenuScreen`, `randomizeMatchSetup` -- a two-level main-menu state machine (`mainMenuScreen` drives states 0-12 and delegates to `mainMenu_update`, states 0-10) |
| `character_select/character_select.c` | `0x323C`-`0x112F4` | 67 (21) | 57,528 | the character-select engine: every `css*`/`characterSelect*`/`randChar*` symbol, and (since 2026-10-21) `teamSelectScreenMain`, the screen's top-level state machine |
| `stadium_select.c` | `0x112F4`-`0x11EA8` | 3 (3) | 2,996 | the stadium-select screen: `selectStadiumScreen` and `stadiumSelectControls`, plus the uncalled `setElementIndexOnLastFrame`. Was `text_110B0.c` without `teamSelectScreenMain` (2026-10-21) |

`menu_utils.c` / `main_menu.c` split at `0x1578` (2026-09), once four grind
sessions confirmed the boundary directly: everything below it has zero data
references and no relationship to anything above it (and vice versa), while
everything from `0x1578` on shares state through `mainMenuScreen`. This is a
real, evidence-backed split rather than a guess, unlike the original
address-window cuts -- see `main_menu.c`'s own entry below for the naming
rationale.

**2026-10-21 re-split** (see `splits.md`, "The character-select / stadium boundary"): `text_110B0.c`
was two TUs. `teamSelectScreenMain` closes the character-select TU (its jump table is the last of
that TU's `.data` run, `0xEAC-0xFDC`, and its case 1 is an inlined copy of the uncalled css function
`fn_2_86EC`), so it moved to the end of `character_select/character_select.c`. The stadium functions from `0x112F4` are
`stadium_select.c`, which owns `.data 0x1000-0x15C8` and the table that was `rep_03E8`
(`.rodata 0x3E8-0x438`); its `.data` and `.rodata` are 100%.

`stadium_select.c` now owns the former `rep_03E8` table. `character_select/character_select.c` owns
`rep_0318`'s table and the ten position labels after it, at `.rodata 0x368-0x38C`.

`character_select/character_select.c` is still one unit for 56 KB. Its `.data` shows a single TU from `0x720` to `0x1000`
(one debug-menu table, then the jump tables of `css_updateLineupEditor`, `css_moveLineupCursor` and
`teamSelectScreenMain`), but a TU that includes neither the debug-menu header nor a `switch`
would leave no trace there.

### top level — 3 files, 43 fns (7 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `yd_step.c` | `rep_0200` | 7 (3) | 344 | Scene-dispatch state machine for the whole menu REL. `currentScreenFunctionChooser` steps the active screen by indexing the 18-entry `pCurrentScreenControlFunction` table (`.data:0x138`) with the current screen ID; `changeScreenVariables` performs a transition by shifting the current screen/state into the previous screen/state slots and resetting the state. Also holds the small step stubs the table points at, including `removedStep`, the panic stub wired into the two table slots whose screens were cut. | high |
| `main_menu.c` | `text_01254.c` (`0x1578` half) | 15 (4) | 7,364 | The main-menu screen (screen-table slot 5). `mainMenuScreen` is a 13-state dispatcher over the menu's top-level options (start/records/options/etc.); `mainMenu_update` is an 11-state sub-dispatcher it delegates to. Also holds `randomizeMatchSetup` (attract-mode demo playback) and `cursorSndFx` (cursor-move sound effect, called from both dispatchers). | med |
| `dictionary.c` | `rep_0A58` + `text_5597C` + tail of `text_53408` | 21 (0) | 12,288 | Dictionary screen, slot 7. `fn_2_54BB0` implements 11 kana tabs over 231 entries. It schedules `fn_2_549B4`. Three functions now precede the dispatcher and 17 row callbacks follow it. See the naming note below. | high (external verification) |

`yd_step.c` is the one file in the tree whose name is not an inference at all: the
original filename survives verbatim in the shipped binary, as the first argument of
this unit's own `OSPanic("yd_step.c", 76, "Removed step was called.\n")`. That is
direct evidence rather than the strongest tier of inference, so it sits above even
the `high` bar the tag denotes. The same trick should name more menu units as they
are split -- panic and assert strings are the cheapest source of original filenames
in this REL.

**`dictionary.c`'s naming note.** This screen was initially misread from internal
evidence alone as a developer settings/parameter editor -- the 11-tab/231-row
structure and the fact that it directly touches `g_Challenge`,
`superstarUnlocked`, and other global progress state all looked consistent with a
dev tool. That conclusion was wrong. The user built and ran a Gecko code (derived
from this session's addressing work: `changeScreenVariables(7)` hooked in from the
main menu) on real hardware/an emulator, and it launched a screen the user
independently recognised: the Dictionary/Glossary, a known Japanese-release
feature absent from the USA disc. This is stronger evidence than any internal
inference tier in this document, since it is direct behavioural confirmation
rather than a read of the code -- every other piece of evidence (the kana tabs,
the progress-state reads/writes as likely unlock-gating rather than editing) is
consistent with it in hindsight. `src/menus/challenge/challenge_map_objects.c` shares this screen's
`lbl_2_bss_1A8230-1A8250` object-array neighbourhood, which briefly looked like
it might connect the two (a dictionary screen paired with a 3D model-viewer
pane, which `challenge/challenge_map_objects.c`'s "29-object animation state machine with lighting
fade and stick-driven anchor movement" resembles) -- **checked and refuted**:
neither `dictionary.c` nor its 17 row-widget callbacks reference any of
`challenge/challenge_map_objects.c`'s functions or data, so the two are not directly wired together;
the shared scratch-memory neighbourhood is real but unexplained (REL `.bss` is
commonly time-shared between screens that are never simultaneously active).
See `challenge/challenge_map_objects.c`'s own checkpoint for the full test. `menuControlVariables->currentState` value 9 in
`src/menus/main_menu/main_menu.c` (`mainMenu_update`) is the only place anywhere in the
menu REL that transitions into this screen, and no code path anywhere in the
decompiled USA build reaches that state -- so the screen is compiled in,
correctly wired to the dispatch table, and unreachable in retail, consistent
with a menu item that existed in the Japanese build and was removed (rather
than the underlying screen code being stripped) for the USA release.

`main_menu.c` sits at `med`, not `high`: 4 of its 15 functions are named and they
agree on one theme (corroborated by the call graph -- `mainMenuScreen` is
screen-table slot 5 in `yd_step.c`'s dispatch table, and its case bodies are
verbatim copies of `mainMenu_update`'s and `cursorSndFx`'s own bodies, confirming
the relationship), but it is still one piece of a three-way address-window cut
(see `src/menus — the menu REL` above) rather than a filename-confirmed or
fully-named TU, so it stays unfoldered at top level like `yd_step.c` rather than
getting a `menus/main_menu/` folder of its own.

### Options / challenge file-select units (2026-10-21)

Split from the un-split `.text` gap `0x194BC-0x1A4C8` (`auto_00_000194BC_text`) by pairing it with the
header-only units `rep_05F0`, `rep_0640` and `rep_0690` (see `splits.md`, "The options / settings gap
(2026-10-21)"). `rep_06E0` stays header-only. A later pass the same day confirmed `options_screen.c` as
its own TU: its `.data` starts at `0x2798` with its own copy of the debug-menu table and the options
labels. These three are top-level files for now: none of them has a
category sibling in this REL.

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `options_screen.c` | `rep_05F0` + `0x194BC-0x19F2C` | 9 (1) | 2,672 | The options (sound) screen: `optionsScreen` is the screen's state machine (`.data 0x2798-0x2B78`: debug-menu table, the unreferenced labels "MUSIC" ... "OFF", then the jump table at `0x2B5C`), `fn_2_197AC` reads the controller and edits music on/off, sound mode (mono/stereo/surround) and rumble in the `lbl_2_bss_1033C` working copy, `fn_2_195DC` applies the edited item, and `options_saveSettings`/`19520`/`19554`/`19778`/`194BC`/`195D8` are the out-of-line copies of helpers `197AC`/`optionsScreen` inline. | med |
| `model_state_reset.c` | `rep_0640` + `0x19F2C-0x1A1B4` | 1 (1) | 648 | `clearModelState`: zeroes the `hugeAnimStruct` actor tables (called by `main_menu`, `teamselect` and `character_select/character_select` when a screen is torn down). The name is the existing symbol; it is the only function of the unit. | low |
| `after_match.c` | `rep_0690` + `0x1A1B4-0x1A4C8` | 3 (1) | 788 | `afterMatchScreen` (screen steps, `changeScene(3, 6)` then `changeScreenVariables`), `fn_2_1A2AC` (the file-select drawing task: waits for the scene change, then A) and `challenge_applyResultAndCheckCleared` (challenge-state predicate). Owns `.data 0x2B78-0x2E40` (the shared debug-menu text table and a zero `GXColor`). | med |

### captain_select/ — 3 files, 58 fns (18 named)

| file | was | fns (named) | bytes | purpose | conf |
|---|---|---|---|---|---|
| `captain_select.c` | `rep_04B0` | 17 (10) | 8,956 | Captain Select screen: per-port cursor movement, A/B press handling, new-player/controller detection, swapping the displayed captain model as the cursor moves, and initial port activation on first load of the screen. | high |
| `teamselect.c` | `rep_0438` | 10 (3) | 6,508 | Owns `.data 0x15C8-0x19E4` (debug-menu table, a 0x28-byte table and 16 stadium file descriptors that `stadium_select.c` also has, then the jump table). Captain-select support functions: `captainSelect_loadChallengeCaptainRoster`, `captainSelect_initState`, `captainSelectScreen_manager` (the menu REL's screen-table slot 9 main loop), plus 7 unnamed helpers. | high (filename) |
| `captain_model_load.c` | `rep_0568` + `0x16870-0x16A98` | 25 (5) | 11,340 | `.text 0x16870-0x194BC`, `.data 0x1E28-0x2798`. Loads the captain models for the Captain Select screen: `captainSelectLoadScreen` starts the load-screen drawing task (`fn_2_188EC`), which allocates the model buffers, queues one load task per port (`fn_2_18650`/`captainSelectLoad_loadQueuedModelsTask`/`captainSelectLoad_loadInitialModelsTask`: ARAM transfer, `fn_2_16F78` unpacks the model files and sets up the actor, hand models and bone flags), then per-frame helpers apply the pending animation state and draw the 3D previews (`captainSelectLoad_applyActorAnims`, `captainSelectLoad_applyVisibleActorAnims`, `fn_2_1937C`). | med |

`captainSelect*` is a distinct symbol family from the much larger
`characterSelect*`/`css*` one — `characterSelectBPress` (the CSS B handler) can return *to* captain
select *from* the character select screen, so those are two adjacent screens
rather than one category.

`teamselect.c` (renamed from `rep_0438`, 2026-09) is the module's second
`yd_step.c`-style case: its own `OSPanic` calls
(`captainSelect_loadChallengeCaptainRoster`, `captainSelect_initScreen`, `captainSelectScreen_manager`)
all pass the literal string `"teamselect.c"` as `__FILE__`, which is
direct evidence of the original filename rather than an inference -- the
same standard `yd_step.c` was named under, confirmed by a sweep of every
`OSPanic`/`OSReport` call in the whole menu REL (only these two filenames
turned up anywhere in it). It is filed under `captain_select/` rather than
kept at top level because, unlike `yd_step.c`'s dispatcher, its functions
are all `captainSelect*`-family code and belong with that category; the
original developer filename and the repo's category-folder convention
are two different, non-conflicting things. `captain_model_load.c` (renamed from `rep_0568`) is a
`med` name. Its five named functions cover `captainSelectLoadScreen`,
model loading and visibility. `teamselect.c` calls `captainSelectLoadScreen`.
The loading tasks call `captainSelect_setModelAnim`, `captainSelect_loadLights`,
`captainSelect_setupCameraProjection` and `captainSelect_updateCamera` in `captain_select.c`.
The two files share `capSelectState`. The loader follows `captain_select.c`
in `.text` and `.rodata`. Its `.rodata` starts at `0x568`.
Since 2026-10-21 it also holds the former gap `0x16870-0x16A98`: `captainSelectLoad_updateModels` is
the standalone copy of a block `fn_2_188EC` inlines, and it inlines `fn_2_18650` and `captainSelectLoad_checkModelAnimsSettled` itself.

`teamselect.c` also holds the debug menu that unlocks things (`debugUnlocks_update` and its five pages,
`.text 0x13BA4-0x14574`), formerly `debug_unlocks.c`. In the European release its variables are inside
`teamselect.c`'s `.bss`, with no 8-byte alignment between, so the two are one file.

One further unit holds a `captainSelect*` symbol and would belong in this folder once its own evidence
supports a name: whichever unit holds `captainSelect_updateLeaveAnim` at
`.text:0x000800B0`.

### Units renamed in the 2026-12-17 naming round

Renames and moves only: no unit boundary changed. The evidence is in each unit's own symbols. Paths are under `src/menus` unless they start with `game/`, `src/` or `libs/` (the DOL units that were in `src/Unknown`, and the debug.rel units under `src/debug`). Merges the
`.data` layout suggests (for example `challenge_popups`/`challenge_window_ui` into `challenge/challenge_board.c`) are still to be link-tested in their own change.

| file | was | conf | purpose |
|---|---|---|---|
| `menu_rel.c` | `text_00000.c` | inferred | `_prolog`/`_epilog` and the two draw-setup helpers they call |
| `menu_boot.c` | `text_00110.c` | med | REL boot task, port input latching and the stadium-load request queue |
| `menu_music.c` | `rep_01A0.c` | high | menu song table, `playMenuMusic` and the per-slot music state |
| `menu_utils.c` | `text_01254.c` | med | saturating adds, insertion sort, glyph-string compare/width, `randomRange` |
| `menu_tables_init.c` | `rep_0730.c` | inferred | one function that clears the menu-table records |
| `records_screen.c` | `rep_0AB0.c` | high | `recordsScreen` (screen 8) and its element callbacks |
| `title_screen.c` | `text_8ED4C.c` | high | `titleScreen` (screen 1), demo-match setup, memory-card check start |
| `progressive_scan.c` | `rep_0CF0.c` | high | `progressiveScanScreen` (screen 17) |
| `character_select/character_select.c` | `text_0323C.c` | high | the character-select engine and `teamSelectScreenMain` (screen 10) |
| `character_select/character_select_overlay.c` | `text_71EC4.c` | med | overlay init/dispatcher started by `teamSelectScreenMain` |
| `captain_select/captain_select_overlay.c` | `text_72814.c` | med | overlay init/dispatcher/exit used by `teamselect.c` |
| `stadium_select/stadium_select.c` | `stadium_select.c` | med | `selectStadiumScreen` (screen 12) |
| `stadium_select/stadium_select_ui.c` | `text_82CF0.c` | med | stadium-select scene tasks |
| `options/options_screen.c` | `options_screen.c` | med | `optionsScreen` |
| `options/options_ui.c` | `text_94854.c` | med | options labels and UI; its first function `fn_2_94854` is `menu_camera.c`'s `menuCamera_setPreset` (not moved yet) |
| `system/after_match.c` | `challenge_file_select.c` | med | `afterMatchScreen` |
| `challenge/challenge_screen.c` | `text_1B1BC.c` | med | `challengeModeScreen` (screen 16) and its loading tasks |
| `challenge/challenge_board.c` | `rep_0788.c` | med | the board main loop `challenge_boardMain` and its layout tables |
| `challenge/challenge_movie.c` | `rep_07F0.c` | med | movie2/movie3 decoder tasks and `movieWork` |
| `challenge/challenge_script.c` | `text_4078C.c` | high | `challengeScript_*`, `challengeScriptTable`, dialogue text loader |
| part of `challenge/challenge_common.c` | `text_4B1AC.c`, then `challenge_results.c` | med | `StatsScreenScores`, `challenge_leftoverTeammatesJoinBowserJr` |
| `challenge/challenge_message.c` | `text_4D960.c` | med | message-script interpreter `menuMessage_*` and text/file loaders |
| `challenge/challenge_map_actors.c` | `rep_0B08.c` | inferred | map actor behaviour state machines (`Rep0B08Slot`) |
| `challenge/challenge_save_select_ui.c` | `text_8782C.c` | inferred | `ChallengeMapSceneFiles` and the scene task `saveSelect_initFileMenuScene` |
| `challenge/challenge_map_models.c` | `rep_0F60.c` | med | `ChallengeMapCharacterFiles`, `challengeMapModelsFileDescriptor`, `cupModels` |
| `challenge/challenge_map_objects.c` | `rep_1028.c` | inferred | the 29 map objects at `g_Challenge+0x21E0` and their state tables |
| `game/sound/sound_bank_loading.c` | `game/match_setup/character_loading.c` | med | match-load steps that load and free sound banks; no model or animation loading |
| `game/ball/ball_collision_burst.c` | `game/ball/ball_contact_burst.c` | med | burst on ball-vs-stadium collision, not bat-ball contact |
| `src/main/system/main.c` | `Unknown/File_0x80008e00.c` + `system/loader_files.c` | high | main, PostRetraceCallback, checkResetRequested, PrepFilesToBeLoaded; main's TU by its .sbss |
| `src/main/system/rel_loader.c` | `Unknown/File_0x800097a0.c` | high | handleLoadingProcess: OSLink/OSUnlink, "Load dll. (%d) at %x", relFileTable (rel_loader.md) |
| `src/main/sound/sound_setup.c` | `Unknown/File_0x800211f0.c` | high | f_initSound, sndSetHooks allocator, audio groups, audioFileLoaderTask |
| `src/main/file/character_files.c` | `Unknown/File_0x80021ac8.c` | med | CharacterFiles/StadiumFiles/HandPoseEventSetFiles tables and the ARAM file-load queue |
| `src/main/system/progressive_mode.c` | `Unknown/File_0x80023cf4.c` | high | OSSetProgressiveMode setter/getters and the .sbss flag |
| `src/main/system/sub.c` | `Unknown/sub.c` | high | own "sub.c" literal; mixed helpers (gOz_GXSetTexture, VecRing, LERP); move only |
| `src/main/mcard/mcard_scene.c` | `Unknown/File_0x8003ae64.c` | med | memoryCardTask, startMemoryCardCheck, mcard* scene tasks; sCardIcon/sCardBanner |
| `src/main/mcard/save_data.c` | `Unknown/File_0x80040fe0.c` | med | save image CRC stamp/check, apply loaded data, validation (comments) |
| `src/main/mcard/mcard_message_box.c` | `Unknown/File_0x8004a328.c` | med | memory-card message box with its .data table (file comment) |
| `src/main/sound/menu_sound.c` | `Unknown/File_0x80062764.c` | med | menu sound helpers: group pushes, playChallengeSound, playPlayerSelectedSound (file comment) |
| `src/main/sound/menu_music.c` | `Unknown/File_0x8006295c.c` | med | the fx-484 menu music routine ("sound end"), startMenuMusic (menu_music.md) |
| `src/main/file/aram_stack.c` | `Unknown/File_0x800a6304.c` | high | the two-ended ARAM stack `aramStack` and its allocators |
| `src/main/file/disk_read.c` | `Unknown/File_0x800a64e0.c` | high | SetReadParameters, StartThreadForReadingFromDisk, ReadDataFromDisk, DecompressDiskData, ReadBits |
| `src/main/file/dvdsys.c` | `Unknown/dvdsys.c`, `Unknown/File_0x800a7544.c`, `Unknown/File_0x800a7568.c`, `Unknown/File_0x800a75ec.c`, `Unknown/File_0x800a7670.c`, `Unknown/File_0x800a76bc.c` | high | own "dvdsys.c" literal; one TU with the former convert_path, dvd_cancel, dvd_cancel_callback1/2 and dvd_init units (shared .bss pool, merged 2026-12-19) |
| `src/main/sound/jukebox.c` | `Unknown/File_0x800a8518.c` | high | jukeboxCmd, jukeboxInit, jukeboxQueueTrack, DVD streaming (custom_music.md) |
| `src/main/system/controller.c` | `Unknown/File_0x800a9520.c` | high | readControllers, rumble, stick dead zone |
| `src/main/system/controller_init.c` | `Unknown/File_0x800a983c.c` | inferred | initInputDevices only (merge candidate with controller.c) |
| `src/main/mcard/mcard.c` | `Unknown/mcard.c` | high | own "mcard.c" literal; move only |
| `src/main/system/memory_stack.c` | `Unknown/File_0x800acf14.c` | high | the two-ended stack allocator (allocate/free/resize, lo/hi setters) |
| `src/main/movie/movie.c` | `Unknown/movie.c` | high | own "movie.c" literal; move only |
| `src/main/movie/movie_stream.c` | `Unknown/movie_stream.c` | inferred | move only |
| `src/main/sound/sound.c` | `Unknown/sound.c` | high | own "4sound.c" literal; move only |
| `src/main/system/scene_task_list.c` | `Unknown/File_0x800b0a14.c` | high | insertSceneTask, removeCurrentDrawingItem, resetAllDrawingStructs |
| `src/main/system/scene_task_run.c` | `Unknown/File_0x800b0cb8.c` | high | runSceneTasks only (merge candidate with scene_task_list.c) |
| `src/main/system/merge_sort.c` | `Unknown/File_0x800c07bc.c` | high | the stable merge sort (comment), used by particle zsort and collision sorts |
| `src/main/ui/bezier.c` | `Unknown/File_0x80009e94.c` | med | computeBezierControlPoints, BezierInterpolate; used by the UI keyframe code |
| `src/main/ui/ui_keyframe.c` | `Unknown/File_0x8000a0ac.c` | med | keyframe path and blend helpers, relocateUILayout (comments) |
| `src/main/ui/ui_draw.c` | `Unknown/File_0x8000ba3c.c` | med | runUIElementAttachCallbacks, drawUIKeyframeElement, drawUIAnimElement, drawUIElement, SetSpriteRect |
| `src/main/model/model.c` | `Unknown/model.c` | high | own "model.c" literal; move only |
| `src/main/ui/transition_portrait_draw.c` | `Unknown/File_0x8001fe00.c` | inferred | one sprite/text draw (DrawSprite_TexObj, sceneTransition transition state); called only by the transition code |
| `src/main/ui/match_transition.c` | `Unknown/File_0x80020048.c` | inferred | pickLoadingTip + two sceneTransition helpers |
| `src/main/ui/scene_transition.c` | `Unknown/File_0x80020278.c` | med | changeScene, changeSceneWithPortrait, transition texture and overlay tasks |
| `src/main/model/objinit.c` | `Unknown/objinit.c` | high | own "objinit.c" literal; move only |
| `src/main/model/actor_array.c` | `Unknown/File_0x80023b04.c` | inferred | initActorArray only |
| `src/main/model/character_lighting.c` | `Unknown/File_0x80023b90.c` | inferred | unpackLightParams only (rotates light dirs) |
| `src/main/model/morph_tracks.c` | `Unknown/File_0x80024d2c.c` | inferred | morph tracks: getHandTrackFlags, advanceMorphTrack, applyMorphTrack, bindMorphTracksToActor, relocateMorphFile, selectMorphTrack, bindMorphFile |
| `src/main/model/bone_look_at.c` | `Unknown/File_0x80026134.c` | med | aimBoneAtTarget (head look-at, comment) |
| `src/main/effects/particle_effects.c` | `Unknown/particle_effects.c` | med | move only |
| `src/main/ui/spani_default.c` | `Unknown/spani_default.c` | high | own "spani_default.c" literal; move only |
| `src/main/model/body_physics.c` | `Unknown/File_0x80037054.c` | med | rigid rod, rope and tracked-body simulations (file comment) |
| `src/main/graphics/screen_capture.c` | `Unknown/File_0x80039aa8.c` | med | GetUITexture, captureBlurFrame, frame-copy overlay (file comment) |
| `src/main/graphics/shadow_blob.c` | `Unknown/File_0x8003a37c.c` | med | shadow-texture capture and blob queue (file comment) |
| `src/main/graphics/gx_perf_overlay.c` | `Unknown/File_0x80048c14.c` | med | GXPerf counter overlay (file comment) |
| `src/main/effects/hand_foot_effects.c` | `Unknown/File_0x8004abd8.c` | inferred | effect-spawn parameters, hand/foot effect state, setAnimEffectsEnabled, marioHandOnFire_endFireAnimation |
| `src/main/effects/foot_effect.c` | `Unknown/File_0x8004b284.c` | inferred | stadium-coloured foot/impact effect spawner (file comment) |
| `src/main/model/hand_items.c` | `Unknown/File_0x8004b7f4.c` | inferred | updateGoombaBatAttach, updateSpecialBatAttach, initSpecialHandBones |
| `src/main/effects/dust_window_effect.c` | `Unknown/File_0x8004beb0.c` | inferred | dust/impact effect in a per-character frame window (file comment) |
| `src/main/effects/dust.c` | `Unknown/File_0x8004c094.c` | inferred | spawnDust and three siblings (file comment) |
| `src/main/effects/slide_effect.c` | `Unknown/File_0x8004c5f8.c` | inferred | landing/slide effect spawner (file comment) |
| `src/main/model/actor_fade.c` | `Unknown/File_0x800521b0.c` | med | actor fade task and updateActorFade (file comment) |
| `src/main/graphics/camera_projection.c` | `Unknown/File_0x8005268c.c` | med | getCamera, setScissorAndProjection, isWorldPosOnScreen, worldToScreen, camera shake callback |
| `src/main/effects/terrain_effects.c` | `Unknown/File_0x80062be4.c` | inferred | small particle front ends skipped when paused, bone callback (file comment) |
| `src/main/model/bone_matrix.c` | `Unknown/File_0x80063028.c` | med | two bone matrix builders (file comment) |
| `src/main/model/bone_callbacks.c` | `Unknown/File_0x80063718.c` | inferred | two bone callbacks and their installers (file comment) |
| `src/main/effects/ball_water.c` | `Unknown/File_0x800639bc.c` | inferred | handleBallRollInWater, spawnScaledWaterSplash, updateFielderSplash (fielder splashes) and the resets of the per-fielder splash state |
| `src/main/effects/frame_effect_hooks.c` | `Unknown/File_0x8006c3f0.c` | inferred | two per-frame effect hooks (file comment) |
| `src/main/graphics/debug_font.c` | `Unknown/File_0x800a7ad8.c` | inferred | debug font texture setup and wakeDrawThread |
| `src/main/graphics/graphic.c` | `Unknown/graphic.c` | high | own "graphic.c" literal; move only |
| `src/main/graphics/look_at.c` | `Unknown/File_0x800b0724.c` | inferred | makeLookAtMatrix only |
| `src/main/graphics/sprt.c` | `Unknown/sprt.c` | high | own "sprt.c" literal; move only |
| `src/main/model/actor_draw_table.c` | `Unknown/File_0x800bd548.c` | med | stores/replays the draw args of ActorObjectEntry and draws the table (file comment) |
| `src/main/model/actor_object.c` | `Unknown/File_0x800bd8c4.c` | inferred | drawActorObjectEntry, initActorObjectEntry, ActorObjectInitTable |
| `src/main/graphics/shadow_map.c` | `Unknown/File_0x800bde8c.c` | med | addShadowBoundsPoint, DrawShadows, GetDrawShadows, shadow projection and buffers |
| `src/main/graphics/texture_header.c` | `Unknown/File_0x800c0770.c` | inferred | convertTextureHeader only |
| `src/main/challenge/cap_application.c` | `Unknown/File_0x8004207c.c` | inferred | capApplicationFunction only (Challenge stat buffs) |
| `src/main/team_management/orderchange.c` | `Unknown/orderchange.c` | high | own "orderchange.c" literal; move only |
| `src/main/team_management/team_management.c` | `Unknown/File_0x8004617c.c` | med | teamManagement_takeInputs, initTeamManagementScreen, updateTeamManagementProcess |
| `src/main/team_management/create_team_management_ingame.c` | `Unknown/File_0x800486e0.c` | inferred | createTeamManagementScreen_inGame only |
| `src/main/team_management/create_team_management_pregame.c` | `Unknown/File_0x80048764.c` | inferred | createTeamManagementScreen_preGame plus the debug-menu input/draw pair (odd neighbours; see needs a person) |
| `src/main/frontend/start_game.c` | `Unknown/File_0x80048eb8.c` | inferred | exitGameSettings ("Goto Game ..... option end") |
| `src/main/frontend/control_options_screen.c` | `Unknown/File_0x80049220.c` | inferred | controlOptionsScreen only |
| `src/main/frontend/game_settings_input.c` | `Unknown/File_0x800494cc.c` | inferred | gameSettingsControllerInputs only |
| `src/main/frontend/game_settings_init.c` | `Unknown/File_0x80049878.c` | high | `initGameSettingsScreenState` only |
| `src/main/frontend/stadium_select_dol.c` | `Unknown/File_0x80049c80.c` | inferred | stadiumSelect only |
| `src/main/frontend/game_settings_values.c` | `Unknown/File_0x80049d8c.c` | inferred | gameSettingsLeftRightPressed plus two gameSettings helpers |
| `src/main/frontend/game_settings_update.c` | `Unknown/File_0x8004a1bc.c` | inferred | updateGameSettingsScreen only (the per-frame step switch of the game settings screen) |
| `src/main/frontend/game_settings_screen.c` | `Unknown/File_0x8004a2bc.c` | inferred | gameSettingsScreen only |
| `src/main/frontend/character_select.c` | `Unknown/File_0x8004c9fc.c` | med | the character-select (CSS) unit by its .data (file comment); captainSelect, charSelectStruct |
| `src/main/frontend/menu_header.c` | `Unknown/File_0x800531d0.c` | med | menu header scene (file comment) and two siblings |
| `src/main/frontend/game_setup_screen.c` | `Unknown/File_0x800542c4.c` | inferred | gameSetup_init and gameSetUpStep/gameSettings screen functions |
| `src/main/frontend/menu_numbers.c` | `Unknown/File_0x800569c8.c` | inferred | updateMenuNumbers only |
| `src/main/team_management/star_progression_menu.c` | `Unknown/File_0x80056ae4.c` | inferred | drawStarProgressionMenu only |
| `src/main/team_management/check_stars_exit_view.c` | `Unknown/File_0x80056f70.c` | inferred | checkStarsMenu_exitCharView only: leaves the character view |
| `src/main/team_management/check_stars_move.c` | `Unknown/File_0x800572c0.c` | inferred | checkStarsMenu_moveInStarList only |
| `src/main/team_management/check_stars_menu.c` | `Unknown/File_0x800576f0.c` | inferred | challengeCheckStarsMenuLoading only |
| `src/main/team_management/star_menu.c` | `Unknown/File_0x80057c08.c` | inferred | starMenu only |
| `src/main/team_management/scout_flag_menu.c` | `Unknown/File_0x80058050.c` | inferred | scoutFlagMenu plus its task |
| `src/main/team_management/z_menu.c` | `Unknown/File_0x80058394.c` | inferred | zMenuLoadStarMovesPageInGame and three batting-order draw helpers |
| `src/main/team_management/team_management_screens.c` | `Unknown/team_management_screens.c` | high | already named; move only |
| `src/main/team_management/team_management_load.c` | `Unknown/File_0x80061b9c.c` | inferred | teamManagementGraphics_initialLoad only |
| `src/main/frontend/set_menu_number.c` | `Unknown/File_0x8006236c.c` | inferred | SetMenuNumber only |
| `src/main/frontend/process_code.c` | `Unknown/File_0x80062578.c` | inferred | noActiveProcessInd only |
| `src/main/frontend/process_code_update.c` | `Unknown/File_0x800625a4.c` | inferred | updateCharacterSelectProcessCode ("(%d) Step No %d") |
| `src/main/frontend/cursor_lock.c` | `Unknown/File_0x80062674.c` | med | makeCursorMovable, makeCursorUnmovable, resetCursorFramesTillMovable |
| `src/main/frontend/mb_subfunc.c` | `Unknown/mb_subfunc.c` | high | own "mb_subfunc.c" literal; move only |
| `src/main/frontend/end_demo.c` | `Unknown/File_0x80069a98.c` | inferred | endDemo plus two scene tasks |
| `src/main/frontend/boot_scenes.c` | `Unknown/File_0x80069b68.c` | med | title / boot-sequence scenes (file comment), BootSequenceFiles |
| `src/main/frontend/stat_rating.c` | `Unknown/File_0x8006c100.c` | inferred | derived-rating helpers for minigame result records (file comment) |
| `src/main/frontend/menu_graphics_load.c` | `Unknown/File_0x8006cebc.c` | inferred | menu-graphics load/unload pair (file comment) |
| `libs/Dolphin/src/gd/GDTexture.c` | `Unknown/File_0x800a1a70.c` | high | the SDK GD library (GDBase, GDPixel and GDTexture code in one unit; splitting it along the SDK files needs a splits change) |
| `libs/HVQM4/src/hvqm4dec.c` | `Unknown/File_0x800dfdd4.c` | med | the HVQM4 1.3 decoder (strings in movie.c, SDK function names); the SDK file name is unknown |
| `src/debug/debug_menu.c` | `debug/rep_0010.c` | high | the debug.rel root menu: `debugMenu_init`/`debugMenu_update` launch the 10 tools; shared GX helpers `debugSetupVtxFormat`, `debugDrawGrid` |
| `src/debug/stadium_viewer/collision_draw.c` | `debug/rep_00B0.c` | high | collision prims, boxes and test ray drawn as a GD display list ("Gd Buffer overflow:%d"); used only by the stadium viewer, shares `gStadiumView` with it |
| `src/debug/stadium_viewer/stadium_viewer.c` | `debug/rep_0138.c` | high | root menu row 0: stadium/variant select (`StadiumFiles_stadiumViewer`), fog editor, free camera, collision ray tool |
| `src/debug/viewer_2d.c` | `debug/rep_0250.c` | high | root menu row 1: "2D VIEWER" (`DebugTexFiles` pages) and "MOVIE VIEWER" ("TEST MOVIE 0..2") |
| `src/debug/sound_test.c` | `debug/rep_02A8.c` | high | root menu row 6: "Voice Test", "Voice Test2", "Training Se Test", "SE Test", "Surround Test" screens |
| `src/debug/character_viewer.c` | `debug/rep_0610.c` | med | root menu row 2: character select over CHAR_ID, the 2052-row model/motion file table, motion categories, lights and camera pages; mostly a motion viewer |
| `src/debug/skin_test.c` | `debug/rep_74A0.c` | med | root menu row 4: "test/obj/skin/*/model11.dat" models in BONE_ONLY/MODEL_ONLY/MIX modes, plus its particle demo |
| `src/debug/test_scenes.c` | `debug/rep_7730.c` | inferred | root menu rows 5 and 7: a sprite file viewer ("spr.c") and a 4-entry test menu (body sim, cos/rand test, chain sim, stadium texture test) |
| `src/debug/debug_camera.c` | `debug/rep_7978.c` | high | `DbgCam` init, matrices, load and free-fly control used by three tools |
| `src/debug/particle_editor.c` | `debug/rep_7A28.c` | high | root menu row 3: "Fire 0", "Fire 1", "Smoke", "Fireball" preset editor with a 3D preview |
| `src/debug/movie_player.c` | `debug/rep_7BA0.c` | high | root menu row 8: plays `movie1FileDescriptorDebug` through `movie/movie.c` |
| `src/debug/bat_sim.c` | `debug/rep_7BF0.c` | high | root menu row 9: bat rigid-body sim ("BAT MENU", "SIM NUM", "LENGTH", "MASS", "A:Sim Start X:Sim Step") |

---

## Modules

The disc has one DOL and three RELs. The DOL is always resident; it loads exactly
one REL at a time, and the match and menu RELs occupy the same arena slot
(both based at `0x8063F094`), so their code can never be co-resident. Measured on
the symbol tables: of 2406 `game` `.text` functions and 1233 `menus` functions,
only 12 share an offset and **none** share offset *and* size — the two images are
completely disjoint, with nothing shared or common between them.

| module | what it is | units | source tree | state |
|---|---|---|---|---|
| `main` | the DOL | 480 named + ~600 `auto_*` | `libs/` (`Dolphin`, `PowerPC_EABI_Support`, `TRK_MINNOW_DOLPHIN`, `Musyx`, `C3`, `HVQM4`) and the game's DOL folders under `src/` | SDK libraries decompiled; every DOL unit holding a hand-named function now has a source file (see below) |
| `game` | match REL | 92 | `src/game/**` | all 92 units have a file, sorted into the 14 folders documented above |
| `menus` | menu REL | 75 | `src/menus/**` | 55 units with code, 1,233 functions in total. The four `captain_select/` units include the debug unlock menu. |
| `debug` | the game's unused developer debug menu | 13 | `src/debug/**` | all 13 units match; named for the root menu's tools in the 2026-12-17 naming round (the table of renamed units above), with the stadium viewer's two files in `stadium_viewer/`; `hand_track.c` was `rep_7920.c` until 2026-12-22 |

### DOL loader and movie playback

See [the loader split](splits.md#loader-descriptors-in-the-dol) and
[the movie split](splits.md#movie-playback-and-streaming-in-the-dol)
for the exception tables and common symbol layout.

| File in `src/` | Ranges | Purpose and evidence | Confidence |
|---|---|---|---|
| `system/rel_loader.c` | `.text 0x800097A0-0x80009E94`, `.data 0x800E8AA8-0x800E8F44` | `handleLoadingProcess` uses descriptor groups of 3, 3 and 62 entries. Two file entries and the jump table follow. | high |
| `movie/movie.c` | `.text 0x800AD070-0x800AFBF0`, common `.bss 0x803C78A4-0x803C78C4` | Movie decoding, colour conversion and playback. The texture object precedes four stream commons in a generated object at `0x803C78C4-0x803C7A24`. `Matching`, `-inline deferred -common on`. | med |
| `movie/movie_stream.c` | `.text 0x800AFBF0-0x800B0724`, `.sbss 0x803CC1A8-0x803CC1B0` | `fn_800AFC10` primes the circular buffer. `fn_800B0230` reads from ARAM and `fn_800B03F4` writes to ARAM. The name describes these 12 functions. The original filename is unknown. | inferred |

### DOL roster and emitter buffers

`team_management/orderchange.c` owns `.bss 0x802E4B00-0x802E4B28`. The Star Player
buffer starts at `0x802E4B00` and the chemistry buffer at `0x802E4B14`.
`team_management/team_management.c` uses both during swaps. It retains its own
`.sbss 0x803CBCC8-0x803CBCE8`.

`Musyx/snd3d.c` owns `.bss 0x8031E3D0-0x8031F620`. The temporary emitter
`tmp_em` and the `startGroup`, `runList` and `startList` arrays fill this
range up to `snd_midictrl.c`.

### The menu REL and debug.rel

Originally, `configure.py` declared `Object(NonMatching, "menus/rep_XXXX.c")` for
every menu unit and the splits gave each one its address range, but not one of
those files existed — the link consumed objects extracted from the original REL
instead. `debug.rel` was worse off: splits and 2353 symbols, but no entry in
`configure.py` at all.

Both started with a source tree in the `src/game` style — one `.c` per unit with a
`return;` stub per function, one `.h` of prototypes, the `.text` offset, size and
(for menus) mapped address on every stub. That is what makes a unit *scoreable*:
objdiff can diff the compiled stub against the original, so progress on these
RELs is now visible instead of invisible. The four menu units that were in the
splits but missing from `configure.py` (`rep_0398`, `rep_03E8`, `rep_0438`,
`rep_04B0`) are wired in, and `debug.rel` has a `Rel()` entry.

**On the name.** This REL was called `challenge.rel` from early in the
project's history, on the theory that it was tied to Challenge Mode. That name
was never authoritative: it came from `decompress.py`'s own hardcoded output
filename when splitting the raw archive `aaaa.dat` by byte offset — there is no
filename table in that archive, so nothing about the string "challenge" ever
came from the game's data. The "official name always wins" rule that used to
be invoked here does not apply, because there was no official name to defer
to. Research has since independently identified this REL as the game's unused
developer debug menu, and the module has been renamed to `debug` throughout
the repo (`src/debug/`, `config/*/debug/`, and the disc-extracted file is now
written as `debug.rel`) to reflect that. Nothing here ties it to Challenge
Mode, and it may still be dead/unused code in the sense that it never shipped
active, but its identity as a debug menu is no longer in question the way its
name once implied.

**Why it's invisible in retail.** `debug.rel` is genuinely the developer
debug menu — it is force-loadable via Gecko and, once loaded, its
input-handling and menu-dispatch machinery runs correctly (cursor
movement, submenu entry, sound triggering are all wired up). But nothing
ever draws its menu-item text on screen in a retail build, and live
hardware testing plus DOL analysis has now confirmed why: its per-row
menu-text renderer is DOL function `fn_80048BEC`, and in the retail DOL
that function is a **compiled-out stub** — the shell (prologue/epilogue
and an empty countdown loop) survives, but the loop body that would
actually draw anything was physically stripped at build time. A sibling
DOL function, `0x80026130`, is likewise reduced to a bare `blr` stub.
Both are called from real, live call sites inside `debug.rel` (three for
`fn_80048BEC`, two for `0x80026130`) — the REL is functional, it is only
the DOL-side developer-only renderers it depends on that were removed
from the shipped game.

Debug menu entry 3 (`particle_editor.c`) is a particle/effect parameter editor
(fire/smoke/fireball/tail presets across 4 tunable-field tables), not a
camera viewer; its grid+sphere 3D view is a live preview pane for whichever
preset is being edited.

The mapped addresses are not assumed. The menu REL loads at `0x8063F094`, the
same slot as the match REL, and every generated address was checked against the
`AtGameSettingsScreen` snapshot — `menu_music`'s four functions land on
`FUN_8063fb04`, `FUN_8063fbcc`, `FUN_8063fcac`, `FUN_8063fd08` with matching
sizes. `debug.rel` is resident in neither snapshot, so its load address is
unknown and its stubs carry offset and size but **no** `mapped:` comment; add it
to `REL_LOAD` in `tools/cvt_rel_addr_to_mapped_addr.py` once it can be measured.
That unsolved base is also why its symbols are the only ones absent from the
modding address reference -- `SyncFromDecomp.py` never guesses a base.

What else is known about the menu REL:

- **Ghidra** — the `AtGameSettingsScreen` snapshot has 1011 functions in the menu
  REL's text range `0x8063F094`–`0x806D5E30`, 77 of them with real names.
- **The decomp** — those names are already imported into
  `config/GYQE01/menus/symbols.txt` at matching offsets (`bPressOnStadSelectScreen`
  at Ghidra `0x8063F370` = REL offset `0x2DC`), covering `mainMenuScreen`,
  `characterSelectScreenControlable`, `cssChangeScreens`, `css_loadScreen`,
  `stadiumRandomizer`, `randomizeMatchSetup` and the rest of the `css*` family.

A consequence worth knowing when reading `src/game`: because no menu code is
decompiled, anything in the match REL that sounds menu-ish
(`versus_screens.c`, `pauseMenuCameraAngle`, the `PracticeStruct` pause/practice
menu fields in `include/game/practice/practice_types.h`) is genuinely match-REL code —
in-match screens, the pause menu, practice mode — not menu-REL code that ended up
in the wrong folder. The split config assigns every one of those units to the
`game` module, and no split path is declared by two modules.

## src/main/text — the DOL text engine (3 files, 17 fns incl. 5 without C)

The pool of 30 `ScreenText` blocks at `0x80366B18` and everything that fills,
measures, draws and frees them (main.dol `.text` 0x8000F150-0x80011000).
Identified from the Ghidra-named functions, the shared `screenTextArray`
accesses, and Rio's live-RE documentation of the engine. `text.c` is one
translation unit (see `docs/splits.md`, "The text engine is one unit"); 9 of its
17 functions are fully matched, 5 have no C yet.

| file | was | fns | bytes | purpose | conf |
|---|---|---|---|---|---|
| `text.c` | `File_0x8000f48c.c`, `text_channel.c`, `text_width.c`, `text_block.c`, `text_alloc.c`, `sprite_draw.c`, `text_draw.c` and five unowned functions | 17 | 7644 | `initDiscErrorTexture`, `text_initializeNewChannel` (claims a block for a graphics object's glyph string; the header defines the engine's core types `ScreenText`, `ScreenTextPool`, `TextChannel`, `TextBank`), `calculateTextBlockWidth`, the per-block setters (`text_setSubstringIndices`, `text_setInsertedValues`, `text_startLetterReveal`, `text_setPtrToWhereCharsAreStored`, `text_freeAllBlocks`, `text_freeBlock`), `initializeTextParameters`, `drawTransformedSprite` and `DrawText`. | high |
| `text_draw_conditional.c` | `File_0x80010f2c.c` | 1 | 116 | `drawTextGroup` — gating wrapper around the draw pass. | high |
| `text_init.c` | `File_0x80010fa0.c` | 1 | 96 | `initTextRendering`. | high |

## Outside `src/game`

| tree | files | contents |
|---|---|---|
| `libs/Dolphin/src` | 189 | GameCube SDK, organised by library: `os` (24), `MSL_C` (59), `TRK_MINNOW_DOLPHIN` (28), `card` (16), `gx` (15), `dvd` (8), `mtx` (7), `Runtime` (6), `gba` (4), `dsp` (3), plus `ai`/`ar`/`exi`/`si`/`vi`/`pad`/`thp`/`gd`/`db`/`base`. |
| `libs/Musyx/src` | 26 | MusyX audio engine — synth (`synth*.c`, `seq*.c`), hardware/DSP (`hw_*.c`), effects (`reverb*.c`, `chorus_fx.c`), streaming. |
| `libs/C3/src/texPalette`, `libs/C3/src/structures` | 4 | The SDK `texPalette.c` (`TEXGet`) and `structures` modules (`List.c`: `DSInitList`/`DSInsertListObject`; `dolphinString.c`: `Strcmp`; `Tree.c`: `DSInitTree`/`DSInsertBranchBelow`), main.dol `.text` `0x80091450-0x80091608`; replaces `Unknown/File_0x80091450.c`. |
| `libs/C3/src/actor` | 2 | `act.c` (the actor: `ACTSort`, layout loading, bone matrices, shadow-pass bone update; main.dol `.text` `0x800B2AC8-0x800B4A44`, `NonMatching`) and `actorAnim.c` (per-bone animation control: `AnimateActorBones`, `ACTSetAnimation`; `0x800B4A44-0x800B4E9C`, `Matching`). Replace `Unknown/File_0x800b2ac8 ... 4908.c`. |
| `libs/C3/src/anim` | 2 | `animBank.c` (`ANIMGet`, `ANIMGetSequence`, `ANIMGetTrackFromSequence`, `ANIMGetKeyFrameFromTrack`; `Matching`) and `animPipe.c` (the `Do*Animation` interpolators, `ANIMTick`, `ANIMBind`; main.dol `.text` `0x800B516C-0x800B79D0`; `Matching`). The binary names the second one: its `OSPanic` strings say `animPipe.c`. |
| `libs/C3/src/actor/boneAnim.c` | 1 | `ACTSetBoneTrack` (`0x800B79D0-0x800B7D3C`, stub). Listed with `libs/C3/src/actor` above. |
| `libs/C3/src/geoPalette` | 3 | `DisplayObject.c` (the display-object renderer, `0x800B993C-0x800BCB44`, 21 functions, `Matching`, built with `GC/2.6`), `normalTable.c` (the 254-normal table and its quantize byte, `Matching`) and `geoPalette.c` (`LoadGeoPalette`, the geometry-palette pointer fixups, `0x800BCB44-0x800BD1F0`, `NonMatching`). |
| `libs/C3/src/skinning`, `libs/C3/src/light` | 4 | `GQRSetup.c` (`__MTGQR5-7`, `GQRSetup7/6/5`, `0x800BD1F0-0x800BD2B0`) and `light.c` (the ambient override plus `LITXForm`, `LITInit*`, `LITAlloc`, `0x800BD2B0-0x800BD478`); both `Matching`, and `SKNControl.c` (`SKNLoadFile`, `SKNInit`, the flush/zero helpers and the two skinning drivers, `0x800BF074-0x800BFE90`) and `SKNAsm.c` (the six vertex kernels, `0x800BFE90-0x800C0770`, stubs; name is a proposal). |
| `libs/C3/src/control` | 2 | `control.c` — the CTRL actor/transform layer stadium and minigame code calls into (`CTRLSetScale`, `CTRLSetRotation`, `CTRLSetQuat`; main.dol `.text` `0x800B845C-0x800B993C`) and `frustum.c`, the view-frustum setup and culling stubs (`setCullFrustum`, `checkObjectVisibility`; `0x800B7D3C-0x800B845C`, name is a proposal). |
| `src/main/challenge` | 1 | `challenge_progress.c` — the Challenge-mode star mission and scout flag tables (`.data 0x80109420-0x8010B610`), star drawing on the mission menu, recruitment, intermediate stat buffs and star rank (main.dol `.text` `0x8006C48C-0x8006CEBC`); replaces `Unknown/File_0x8006c48c/7c4/9d8/be4/ca4.c`. The REL half of Challenge mode is `src/game/challenge`. |
| `src/main/graphics/sprt.c` | 1 | the sprite renderer (`AllocateSprite`, `DrawSprite` and its wrappers `DrawNullSprite`, `renderSprite`, `DrawSprite_TexObj`, `setTextRenderingMode`, the render-state and projection setters and the per-frame draw callback `drawSpriteLayer`; main.dol `.text` `0x800B0D28-0x800B2AC8`, 23 functions, `Matching`, `-inline deferred`); named by its own `OSPanic` file string. |
| `src/main/graphics/shadow_map.c` | 1 | the shadow-map pass (`addShadowBoundsPoint`, `DrawShadows`/`GetDrawShadows`/`getShadowState`, `loadShadowTlut` and eight functions without C; main.dol `.text` `0x800BDE8C-0x800BF074`, `NonMatching`); address-named because the binary gives no file name. |
| `src/main/sound/sound.c` | 1 | the game's MusyX wrapper (`initSound`, `soundQuit`, `SndAlloc`, `SndFree`; main.dol `.text` `0x800B07FC-0x800B0A14`, `Matching`, `-inline deferred`); named by its own `OSPanic` file string. |
| `src/main/model/model.c` | 1 | the character model / animation / stadium-load TU (`LoadModel`, the disk-load helpers, `loadLineupCharacters`, `QueueCharacterAnimation`/`AnimateCharacter`, `loadAndAnimateCharacter`, stadium lighting and scale setters, `initMirrorBoneMap`; main.dol `.text` `0x80011468-0x8001FE00`, 102 functions, `Matching`); named by its own `"model.c"` literal; replaces 27 `Unknown/File_0x800127f8 ... 1fc4c.c` units (docs/splits.md, 2026-11-20). |
| `src/main/ui/spani_default.c` | 1 | the UI graphics-slot / icon TU (`removeGraphicsElementFromScene`, `addGraphicsElementToScene`, `allocateGraphicsSlot`, `updateAndDrawUIRecords`, `loadUIContainer`, `unregisterUIContainer`, `overrideUIPartTexture`, `setUIPartTextureFromElement`; main.dol `.text` `0x80034BCC-0x80036C88`, `NonMatching`); named by its own `OSPanic` file string; replaces eight `Unknown/File_0x*.c` units, whose headers it gathers. |
| `src/main/system`, `file`, `graphics`, `model`, `effects`, `ui`, `sound`, `movie`, `mcard`, `frontend`, `team_management` | 105 | the game's own DOL code, sorted by subsystem in the 2026-12-17 naming round (the table of renamed units above lists each file with its old `Unknown/` name): `system` (boot, main loop, REL loader, scene task list, memory stack, controllers), `file` (DVD/ARAM loading and file tables), `graphics` (render setup, sprites, shadows, screen capture, camera projection), `model` (models, actors, bones, lighting), `effects` (particles and effect spawners), `ui` (the 2D UI record pool, keyframes, scene transitions), `sound` (MusyX wrapper, sound setup, jukebox, menu sound and music), `movie` (movie playback), `mcard` (memory card and save data), `frontend` (DOL-side menu and set-up screens shared by the RELs; menus.rel itself is `src/menus`) and `team_management` (pause and team management screens with the Challenge star and scout menus). `challenge/cap_application.c` joined `src/main/challenge`. Two keep their address names because their purpose is unclear: `frontend/game_settings_init.c` and `file/aram_stack.c`. The SDK GD library and the HVQM4 decoder moved to `libs/Dolphin/src/gd/GDTexture.c` and `libs/HVQM4/src/hvqm4dec.c`. |

The MetroTRK file traps are in `libs/TRK_MINNOW_DOLPHIN/src/targsupp.s`.
The DOL entry points are `TRKAccessFile` at `0x80095CB0`, `TRKOpenFile` at `0x80095CB8`,
`TRKCloseFile` at `0x80095CC0` and `TRKPositionFile` at `0x80095CC8`.
Each entry contains one trap and one return. See [the split notes](splits.md#2026-12-20--metrotrk-file-traps).

---

### The DOL

The DOL is 916,032 bytes of text across `.init` (`0x80003100`) and `.text`
(`0x80008E00`). Every byte of it is claimed by a unit — the report accounts for
915,824 of them — so nothing is missing from the repo; the question was only how
much had a *source file*.

Originally 40% did (the SDK: `Dolphin`, `Musyx`, `C3`, and two hand-written
`Unknown/File_0x*.c`). The remaining 60% sat in `auto_*` units, dtk's
automatically-generated splits for unclaimed ranges, which have no source file at
all. **281 of those units contained at least one hand-named function** —
`main`, `handleLoadingProcess`, `PostRetraceCallback`, `BezierInterpolate` and 329
others — so they were promoted into real split units under the existing
`Unknown/File_0xADDR.c` convention: 207,844 bytes, 382 functions, 333 of them
named.

The ~600 remaining `auto_*` code units hold only placeholder-named functions and
were deliberately **left as auto**. (Later passes in docs/splits.md assigned most
of them from linker evidence instead: by 2026-11-21 the main DOL's `auto_*`
code is down to 27,512 bytes in 87 functions, from 117,120 bytes in 287 the day
before.) Promoting them would freeze dtk's guessed
boundaries into `splits.txt` as though they were real translation-unit
boundaries, and unlike the RELs there is nothing to derive real ones from: the
40-byte `repHeaderData` signature that gives the RELs their `rep_XXXX` boundaries
occurs 184 times in `game.rel` and **zero** times in `main.dol`. They are already
fully accounted for in the build and the report, so a stub file would add a
frozen guess and no information.

### Ghidra has nothing left to give the DOL

Measured against the `in_game` snapshot, the decomp is ahead, not behind:

| DOL text range | functions | hand-named |
|---|---|---|
| Ghidra `in_game` | 2,504 | 1,758 |
| decomp `symbols.txt` | 2,490 | **1,781** |

Of the 64 addresses Ghidra has that the decomp lacks, 40 are labels *inside*
functions the decomp already has (`__DBVECTOR`, `__OSEVSetNumber` and `__OSEVEnd`
inside `OSExceptionVector`, and so on) and the other 24 are all `FUN_*`
placeholders. Exactly **two** real name upgrades exist — `selectToyFieldActor` →
`stanceCode` and `updateCharacterActors` → `g_MatchHudState`. On the data side Ghidra has
786 hand-named DOL variables to the decomp's 605, and 377 of the 563-symbol
difference are field-level labels inside objects the decomp already has, which
belong in struct definitions rather than in `symbols.txt`.

So a Ghidra import is not the way to more DOL addresses. The addresses are
already here.

## Earlier work estimates

Use `build/GYQE01/report.json` for current counts. The following ranking
predates the minigame and HUD splits.

Ranked by un-decompiled bytes in files that contain code, the largest gaps are
`minigame/minigame_effects.c` (123 fns, 4 named), `camera/camera_script.c` (56/6),
`minigame/minigame_hud.c` (38/1), `minigame/minigame_models.c` (55/2) and
`minigame/star_dash.c` (69/5).

Four of those five are also the weakest-evidence rows in this document — the
uncertainty and the work have the same cause, and naming them would firm up the
map as much as it would advance the decomp.

## Shared DOL data

| File under `src/main/` | Confidence | Use |
|---|---|---|
| `team_management/menu_layouts.c` | high | Five UI lists for the team screens, menu loader, scout flags and star menu. |
| `team_management/team_state.c` | med | Team management state. The physical range includes linker space. |
| `team_management/roster_data.c` | high | Static and runtime stats, lineups and scores. |
| `mcard/save_state.c` | high | Save mirror, records, unlocks and active Challenge state. |
| `ui/ui_pools.c` | high | Handles, UI records and texture slots. |

### Character and viewer data (2026-12-19)

Use the paths relative to `src/` unless the path starts with `libs/`.
See the corresponding entry in `docs/splits.md` for the limits of each layout.

| File | Confidence | Use |
|---|---|---|
| `main/team_management/character_tables.c` | high | Character scales and indices, game defaults, audio stream descriptors, initial records and the random number state. |
| `main/model/y_scale.c` | low | Two 3-by-4 scale matrices at 0x800E6600. The data matches. The original file boundary is uncertain. |
| `main/model/stadium_lights.c` | high | Four lights and one ambient color per set. |
| `main/frontend/menu_header.c` | high | Title and ticker descriptors for 93 screens. |
| `main/frontend/menu_state.c` | med | Jukebox nodes and current screen. |
| `libs/Musyx/src/synth_dbtab.c` | high | Attenuation, scale index and volume tables. |
| `menus/challenge/challenge_tables.c` | high | The Challenge mode's tables: map nodes, shop prices, minigame coins, movie cues and camera presets (was `menus/camera_presets.c`). |
| `menus/main_menu/main_menu.c`, `menus/character_select/team_select_ui.c` | med | Menu state and cursor storage. |
