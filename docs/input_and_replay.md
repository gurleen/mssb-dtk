# Controller input and replay

The game records the controllers during every play and can play them back. This page describes how the code reads the controllers, what the built-in replay saves, and what else a full replay would have to save. It also describes the tests that compare the C code, built for WebAssembly, with the original PowerPC code.

Addresses and offsets are for the USA version (GYQE01). "`game` `.bss`" offsets are relative to that section of `game.rel`.

## From controller to simulation

1. [The main loop](../src/main/system/main.c) calls [`readControllers`](../src/main/system/controller.c) before [`runSceneTasks`](../src/main/system/scene_task_run.c). It runs `PADRead` and `PADClamp`, then updates four 32-byte [pad records](../include/main/system/controller.h), `g_PadInput`, at `0x803C77B8`. Button edges and repeats depend on earlier polls.
2. [`initMatchAndStartSimulation`](../src/game/match_setup/match_main.c) starts a match. It calls [`resetInputTrackers`](../src/game/match_setup/controller_input.c), which clears the four `g_Controls` records and calls `setStickDeadZone(16, 30)`.
3. [`gameSimulationFunction`](../src/game/match_setup/match_main.c) runs once per frame. It adds one to `g_d_GameSettings.FrameCountWhileNotAtMainMenu` even when a pause or delay skips `simulate1FrameOfTheGame`. A trace should record both the poll and the simulation step.
4. [`UpdateControllerInputs`](../src/game/match_setup/controller_input.c) turns the four ports into 16-byte [`InputStruct`](../include/main/system/input_types.h) records, `g_Controls`, at `game` `.bss` `0x32848`. `repeatButtonInput` comes directly from the pad. An analog L or R value of at least 120 counts as a press. `InterpretControllerInputsIntoMagnitude` computes the stick angle and magnitude.
5. [`checkForButtonPressToSkip`](../src/game/match_setup/scene_skip.c) and its helper `isSkipButtonPressedForPlayer` look for a skip button. `rumblePlayer`, in the same file, does nothing during a replay or when rumble is off (`g_System.rumbleOn`).

The match options also affect a play. [`inningSetting`](../include/main/frontend/game_settings_types.h) takes 0x28 bytes at `0x800E8754`. `controlOptions` starts at offset 0x07 and has seven bytes per port, among them `autoRunning`, `autoFielding`, `dropSpot` and `easyBatting`. [The settings screen](../src/main/frontend/game_settings_update.c) finds a player's port through `g_d_GameSettings.PlayerPorts`, so record that too.

[Minigames](../src/game/minigame/minigame_framework.c) can replace a controller with generated input. The records are `g_Minigame.aiInputs` at 0x1D7C. Four flag arrays follow in [`minigame_types.h`](../include/game/minigame/minigame_types.h): `isAIControlled` (0x1DBC), `ccs_aiControlledInd` (0x1DC0), `portOfAIBeingProcessed` (0x1DC4) and `aiDrivenInputInd` (0x1DC8). [Chain Chomp Sprint](../src/game/minigame/chain_chomp_sprint.c) clears the second in `ccsAI_clearControlled`. [Wall Ball](../src/game/minigame/wall_ball.c) clears the third in `wallBallClearAIControlled`.

### Menu and lineup input

Menu animations can block input. [`makeCursorUnmovable`](../src/main/frontend/cursor_lock.c) adds one to the port's counter in `framesUntilCursorMovable` (`0x803C663C`) and sets its flag in `gameSetUpStep.preventCursorMovement`. `makeCursorMovable` takes one away. At zero it clears the flag and `currentCharacterSelectProcess`. In a one-player game (`P2_CPU_CODE_1_PLAYER_GAME`) both functions use flag 0 for every port, but the counters stay separate.

`Static_Stats_Tables` (`0x8034E9A0`) holds `playerNumberByPort`, four signed bytes at 0x46F8. On each call [`menuInput_updatePortInputs`](../src/menus/system/menu_boot.c) fills `controllerInputs` at 0x472C, six bytes per slot: held, new and repeating buttons. A blocked slot, or one whose player number is -1, gets zeros.

[`gameSetUpStep`](../include/main/frontend/game_set_up_step.h) is at `0x803C66B0`. Its `stepFlags` array has 14 rows of 6 animation states. [`resetGameSetupState`](../src/menus/main_menu/main_menu.c) clears all 84 bytes. `mainMenu_update` clears them too, and then the first six again.

[`updateGameSettingsScreen`](../src/main/frontend/game_settings_update.c) runs its input handler for team 0 and then team 1. [`gameSettingsControllerInputs`](../src/main/frontend/game_settings_input.c) moves a shared cursor and accepts a port that belongs to either player. [`controlOptionsScreen`](../src/main/frontend/control_options_screen.c) moves one cursor per team and accepts that team's port only. Both return early while either port has an animation running. So the first team's input can block the second team's input in the same frame, and the call order matters.

### Pause input

[`positionSwap`](../src/game/match_setup/pause_menu.c) runs the lineup screens of the pause menu. It writes the screen type to `g_TeamManagement.teamMenuType` and calls `positionSwapScreenInputs` in the state `PAUSE_LINEUP_STATE_INPUT`. [`g_TeamManagement`](../include/main/team_management/team_state.h) (`0x803297E0`) starts with four six-byte `playerInputs` records.

`positionSwapScreenInputs` fills the record of `pauseControl.port` and clears the other three. The input comes from `g_Controls[g_GameLogic.teamPort[pauseControl.port]]`. When `pauseControl.cpuInControl` is set, a script supplies one button mask for held, new and repeating buttons. The script uses `cpuInputDelay`, `cpuSwapStep` and `cpuSwapStepCount` (0x206 to 0x208 of [`pauseControl`](../include/game/match_setup/pause_menu.h)). A pad trace alone cannot reproduce it.

## What the built-in replay preserves

[`replay_state.c`](../src/game/replay/replay_state.c) records a play and [`replay_inputs.c`](../src/game/replay/replay_inputs.c) plays it back. `g_Stats` holds the state at the start of the play (at offset 0x44) and the ports of both teams (`replayPort`, 0x3F). `g_ReplayCopies` holds the live state while a replay runs.

[`g_ReplayLogic`](../include/game/replay/replay_state.h) holds 1,200 frames. Each frame has two `ReplayPadFrame` records:

| Offset | Type | Field              | Meaning                           |
| ------ | ---- | ------------------ | --------------------------------- |
| 0x0    | s16  | `controlStickAngle` | Stick angle                      |
| 0x2    | u16  | `buttonInput`      | Held buttons, without Start       |
| 0x4    | u16  | `newButtonInput`   | Newly pressed buttons, without Start |
| 0x6    | s8   | `right_left`       | Stick X                           |
| 0x7    | s8   | `up_down`          | Stick Y                           |

`useReplayInputs` computes the stick magnitude again during playback. The records leave out the analog trigger values, repeating buttons and controller connections. They do not cover everything that reaches the menus or the game.

### Replay and camera objects

| `game` `.bss` | Bytes    | Object                | Contents                                                |
| ------------- | -------- | --------------------- | ------------------------------------------------------- |
| `0x0D714`     | `0x780`  | `g_StadiumDetails`    | Stadium details                                         |
| `0x0DE94`     | `0x240`  | `g_CamScriptContext`  | State of the [camera script](../src/game/camera/camera_script.c) |
| `0x10988`     | `0x4`    | `g_pCamera`           | Pointer to the camera                                   |
| `0x1098C`     | `0x28B0` | `g_Camera`            | Camera state                                            |
| `0x1323C`     | `0x4`    | `g_pCutsceneState`    | Pointer to the cutscene state                           |
| `0x134C4`     | `0x284`  | `cutsceneStateStorage` | [Cutscene state](../include/game/camera/cutscene_state.h) |
| `0x13748`     | `0x45F0` | `g_ReplayCopies`      | Live state saved before playback. The object itself is larger (0x114BC); only these bytes are copied. |
| `0x24C04`     | `0x4B00` | `g_ReplayLogic`       | Recorded controllers                                    |
| `0x29704`     | `0x4634` | `g_Stats`             | Replay counters and flags, then the start of the play at `0x29748` |

`initGameState` points `g_pCutsceneState` at `cutsceneStateStorage`. The camera script writes positions and speeds into its `walks` entries. The replay copies below do not include the camera or the cutscene.

### Live state and replay offsets

Both copies of a play have the layout of [`PlaySnapshot`](../include/game/replay/replay_state.h). The order of its members differs from the order of the live objects, so compare each one separately.

| `game` `.bss` | Live variable        | Replay offset | Snapshot member     |    Bytes |
| ------------: | -------------------- | ------------: | ------------------- | -------: |
|     `0x2DD38` | `g_Runners`          |      `0x3838` | `runners`           | `0x0550` |
|     `0x2E288` | `g_Fielders`         |      `0x2290` | `fielders`          | `0x15A8` |
|     `0x2F830` | `g_Batter`           |      `0x1FB4` | `batter`            | `0x00B0` |
|     `0x2F8E0` | `g_Pitcher`          |      `0x1E3C` | `pitcher`           | `0x0178` |
|     `0x2FA58` | `g_Ball`             |      `0x0244` | `ball`              | `0x1BF8` |
|     `0x31650` | `g_RunningLogic`     |      `0x2270` | `runningLogic`      | `0x0020` |
|     `0x31670` | `g_FieldingLogic`    |      `0x2120` | `fieldingLogic`     | `0x0150` |
|     `0x317C0` | `g_Scores`           |      `0x017C` | `scores`            | `0x00C8` |
|     `0x31888` | `g_BallsStrikesOuts` |      `0x0158` | `ballsStrikesOuts`  | `0x0024` |
|     `0x318AC` | `g_GameLogic`        |      `0x0000` | `gameLogic`         | `0x0158` |
|     `0x31A04` | `g_AiLogic`          |      `0x2064` | `aiLogic`           | `0x00BC` |
|     `0x32234` | `g_PlayAnimState`    |      `0x3D88` | `g_PlayAnimState`   | `0x0006` |
|     `0x32230` | `g_PitcherAnimState` |      `0x3D8E` | `g_PitcherAnimState` | `0x0004` |
|     `0x32220` | `g_BatterAnimState`  |      `0x3D92` | `batterAnim`        | `0x000E` |
|     `0x31ACC` | `g_ThrowAnimState`   |      `0x3DA0` | `throwAnim`         | `0x0014` |
|     `0x31EAC` | `g_FielderAnimSlots` |      `0x3DB4` | `fielderAnimSlots`  | `0x02F4` |
|     `0x321A0` | `g_RunnerAnimSlots`  |      `0x40A8` | `runnerAnimSlots`   | `0x0080` |

Two more members come from the DOL:

| DOL address  | Live variable        | Replay offset | Snapshot member |    Bytes |
| ------------ | -------------------- | ------------: | --------------- | -------: |
| `0x803537E4` | `BatterStats_P1_P2`  |      `0x4128` | `batterStats`   | `0x02AC` |
| `0x803535C8` | `PitcherStats_P1_P2` |      `0x43D4` | `pitcherStats`  | `0x021C` |

The same 19 members are saved and restored for the start of a play (`initializeReplayState`, `replay_start`) and for the live state (`replay_saveLiveState`, `replaceGameStructs_postReplay`).

These things are not among the 19 copies:

- `g_SimulationControl`, 12 bytes at `0x31AC0`: the random number state and the delay counters.
- `g_ThrowAnimState[1]` to `[3]`. Only the first 20-byte record is copied, although [the animation code](../src/game/animation/animation_dispatch.c) also clears the type of the other three. Whether they affect a later frame is unknown.
- `g_MatchHudState` (`0x32724`), `abResultList` (`0x32888`) and [`scoutState`](../include/game/challenge/scout_state.h) (`0x37400`).
- Stadium objects, which the game saves and restores separately (see below).

[`copyAnimationStructures`](../src/main/model/model.c) also copies the model pool, `hugeAnimStruct.pool`, to `destAnimStructs` (0x204C bytes at `0x8036C4FC`). `restoreAnimationStructures` copies it back and restarts the animations of the fielders and of any model that is not hidden. These records contain pointers, so their bytes depend on where things were loaded.

## Random state and frame order

**Menus.** [`menuRel_init`](../src/menus/system/menu_boot.c) adds `OSGetTick()` to `menuRandomSeed`. [`randRangeInclusive`](../src/main/team_management/orderchange.c) and [`randomRange`](../src/menus/system/menu_utils.c) both step this seed and use its high 16 bits. They do not step it when the two bounds are equal. A replay that starts in the menus must record the tick value or the seed after the addition.

**Ball.** [`UpdateRandomInts`](../src/game/ball/ball_physics.c) runs before `UpdateControllerInputs` in each simulated frame. `gameSimulationFunction` copies the two values to `FrameCountOfEntireGame` every frame, but adds one to its `frameCount` only when the simulation runs.

**Game.** `initGameState` sets `g_SimulationControl.randomCounter` from `FrameCountWhileNotAtMainMenu`. [`RandomInt_Sim`](../src/game/math/game_math.c) mixes that counter with the frame count, both ball values and the requested bound. For a bound of 0, 1 or -1 it returns 0 and leaves the counter alone. The recorded controllers contain none of this state.

- [`pitcherRelief_pickReliever`](../src/game/pitching/pitcher_stamina.c) uses `RandomInt_Sim` when the CPU changes its pitcher. It lists the players with enough stamina and prefers a different character class.
- [`minigames_setupChallengeRoster`](../src/game/minigame/minigame_framework.c) draws once per CPU player, with a smaller bound each time. `minigames_pickOpponentsAndLoadStats` shuffles its pool with [`shuffleIntArray`](../src/game/batting/at_bat_results.c). These draws happen before the first pitch.

**Stadium objects.** `rng` in [the stadium code](../src/game/stadium/stadium_framework.c) computes `(5 * seed + 1) % 32768`. The seed is `rngState`, at 0x66 of `stadiumObjectCollision`. `saveStadiumObjectsForReplay` keeps a copy in `savedRngState` (0x68) and `loadStadiumObjectsForReplay` restores it.

**Sound.** MusyX has its own random state. [`sndRand`](../libs/Musyx/src/snd_service.c) steps `last_rnd` (`0x803CBB70`). [Sound macros](../libs/Musyx/src/synthmacros.c) call it, for example once or twice in `mcmdRandomKey`. The sound code also measures real time: [`salGetStartDelay`](../libs/Musyx/src/hw_dolphin.c) returns the microseconds since the last tick, and [the DSP code](../libs/Musyx/src/hw_dspctrl.c) charges a delay of 200 or more against the frame's cycle budget. No effect on gameplay is known.

## State shared between modules

`inMemRoster` (`0x80353BE0`) holds nine characters per team and `lineUpInfoStruct` (`0x80354720`) holds the lineup. `g_GameLogic.battingOrderAndPositionMapping` keeps the order in use, with row 0 for the pitcher. Compare all three after a substitution.

Three tables in the DOL also change during play and are not among the replay copies. [`stat_tracking.c`](../src/game/stats/stat_tracking.c) resets them for a new game and fills them in.

| DOL address  | Bytes    | Object               | Contents                                                 |
| ------------ | -------- | -------------------- | -------------------------------------------------------- |
| `0x80353260` | `0x0048` | `playerAppearances`  | Position and first and last inning of each player         |
| `0x803532A8` | `0x0320` | `plateAppearanceLog` | Plate appearances of each team                           |
| `0x80353A90` | `0x0108` | `StatsScreenScores`  | Runs and hits, home run hitters, pitchers, catchers, MVP |

`stats_recordHomeRunHitter` searches 50 entries of `StatsScreenScores.homeRunHitters`, but the array has 30. Later entries overlap `pitcherLog`.

[`hud_ScoreUpdate_ToyFieldOffScreenPlayers`](../src/game/hud/toyfield_score_update.c) uses three bytes of [`g_MatchHudState`](../include/game/hud/match_hud_state.h). `MATCH_HUD_LIVE_BALL_SHOWN` (0x97) stops it from adding a second live-ball task. Outside Practice, `MATCH_HUD_RUN_SCORED` (0x99) makes it add the score popup, or set `MATCH_HUD_SCORE_POPUP` (0x98) to 2 when one is already on screen.

The DOL and the RELs share [`g_System`](../include/main/system/system_state.h) at `0x80366158`. Its first three words are the bounds of the heap, written by [`rel_loader.c`](../src/main/system/rel_loader.c) and `main.c`. Compare offsets from the heap base rather than raw addresses. `animationsFrozen` is at 0x28.

## Fielding during a throw

[`fielder.c`](../src/game/fielding/fielder.c) calls `setPlayerWhoCanInterceptThrow` when `framesSinceThrowStarted` is 2 and the throw does not go to the cutoff man. The function takes the first two infielders (positions 0 to 5) who are not throwing or covering a base. If one of them is close enough, it gets the movement `AUTO_MOVEMENT_READY_TO_INTERCEPT_THROW` and `g_FieldingLogic.interceptThrowFielder` holds its position.

**Port hazard.** The distance check reads both candidates even when the second one is -1. In the original memory layout, `g_Fielders[-1].distanceFromBall` falls inside `g_Runners[2]`. The result does not matter, because the check can only set the entry to -1 again. A port should skip negative entries.

## Comparing WebAssembly with the original

The [tests](../tests/README.md) build the C code for WebAssembly, run the original functions in a PowerPC emulator, and compare the results. Run them with:

```sh
python3 tests/wasm/run.py
```

Three of the tests found code that depended on the GameCube's CPU or compiler. It is fixed, and the sections below explain it because a port can meet the same problems elsewhere.

### Disc decompression

[`disc_stream.py`](../tests/wasm/disc_stream.py) runs [the decompressor](../src/main/file/disk_read.c) on 1,024 generated streams and on the three RELs in `aaaa.dat`. It compares the output, the read position, the remaining bits, the error state and the number of semaphore signals. All input is in memory; it does not test disc reads or threads.

The words on the disc are big-endian. `ReadBits` reads them through `BE32`, which swaps the bytes on a little-endian CPU.

### Runner distances

[`runner_distances.py`](../tests/wasm/runner_distances.py) compares `ccsAI_compareDistF32` and `ccsAI_compareTargetDist` in [Chain Chomp Sprint](../src/game/minigame/chain_chomp_sprint.c) on 2,048 pairs of distances.

Both compute `100.0f * a - 100.0f * b`. The original uses a fused multiply-subtract, which does not round the left product. Rounding both products changes 376 of the 2,048 results, for example 11 instead of 10 for 3.219 and 3.109, and that can change which target a CPU runner picks. `MUL_SUB` in `include/types.h` rounds once on every compiler.

### Sprite fans

[`sprite_fans.py`](../tests/wasm/sprite_fans.py) compares the vertices and colors that `drawUIAnimDisc` in [`ui_draw.c`](../src/main/ui/ui_draw.c) sends to be drawn. Its 4,096 cases cover partial, closed and hidden fans.

- `drawUIAnimDisc` never sets the Z coordinate of its points. The original uses whatever the caller left in two registers. The C code sets 1 for other compilers, which is a guess: it applies the matrix's translation. The test puts 1 in the two registers too.
- `MultVecRound` uses `MUL_ADD`, which rounds once as the original does.

### Rosters and menus

- [`roster_cancel.py`](../tests/wasm/roster_cancel.py) compares 2,212 calls to [`characterSelectBPress`](../src/menus/character_select/character_select.c). A full reset also handles empty slots (-1 and 54), and writes just outside the 54 bytes of `charOnCharacterGridSelected` for them: to `saveSelectMode` before it and to the first byte of `captainChemistryOrder` after it. Removing one player skips -1 but not 54. A port has to keep these fields next to each other or guard the writes.
- [`options_replay.py`](../tests/wasm/options_replay.py) compares 5,184 pairs of inputs on the game settings screens. It also predicts no input for the second team, restores memory and runs the real input. The prediction was wrong in 1,074 cases and the restored result matched in all of them.
- [`challenge_slots.py`](../tests/wasm/challenge_slots.py) compares 2,017 calls to `charView_extraHandTask` in [`character_viewer.c`](../src/debug/character_viewer.c), from `debug.rel`.
- [`mission_replay.py`](../tests/wasm/mission_replay.py) compares [the Challenge Mode missions](../src/main/challenge/challenge_progress.c) for 384 rosters: four difficulties, six teams and 16 rosters each. It then restores memory and repeats the updates.

### Gameplay

- [`pitch_replay.py`](../tests/wasm/pitch_replay.py) runs five functions of [the pitcher AI](../src/game/pitching/pitcher_ai.c) on 4,096 cases. It saves memory after the mound position is chosen, runs a pitch with other runners on base, restores, and runs the real pitch. It also compares the next value of `rand`.
- [`player_parameters.py`](../tests/wasm/player_parameters.py) compares 13 tables of player data, and 2,160 cases of [the hit-by-pitch check](../src/game/pitching/pitcher.c) for all characters and both batting sides.
- [`practice_replay.py`](../tests/wasm/practice_replay.py) runs the scripted controllers of [the guided practice](../src/game/practice/guided_practice.c) for 512 sequences of seven frames. It predicts one frame wrongly, restores and corrects it.

### Graphics and video

These tests replace the graphics and model calls with stubs. They do not draw anything.

- [`particle_emitter.py`](../tests/wasm/particle_emitter.py) compares 2,304 updates of one effect in [`minigame_effects.c`](../src/game/minigame/minigame_effects.c): sizes, alpha, timers, list links and draw calls.
- [`charge_texture.py`](../tests/wasm/charge_texture.py) compares 2,048 updates of the texture and timers in [`charge_effects.c`](../src/game/batting/charge_effects.c). The WebAssembly side uses `Math.sin`.
- [`stadium_models.py`](../tests/wasm/stadium_models.py) compares 336 runs of `loadDKJungle` in [`sta_c5.c`](../src/game/stadium/sta_c5.c): model loads, animations, draw slots and the generated texture.
- [`stadium_visibility.py`](../tests/wasm/stadium_visibility.py) compares 1,024 cases each of `palaceFlame_isOnScreen` and `castleFlame_isOnScreen` ([`sta_c1.c`](../src/game/stadium/sta_c1.c), [`sta_c2.c`](../src/game/stadium/sta_c2.c)).
- [`minigame_frames.py`](../tests/wasm/minigame_frames.py) compares 284 frame selections in [`minigame_models.c`](../src/game/minigame/minigame_models.c).
- [`video_blocks.py`](../tests/wasm/video_blocks.py) compares 4,096 predicted blocks of [the HVQM4 decoder](../libs/HVQM4/src/hvqm4dec.c).
- [`movie_tiles.py`](../tests/wasm/movie_tiles.py) compares 1,024 textures from the two converters in [`movie.c`](../src/main/movie/movie.c). The code writes packed 32-bit words, so on a little-endian machine the four bytes of each word are reversed. The test swaps them back before it compares. A port has to do the same before it reads the result as GX tiles.
