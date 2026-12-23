# Portability notes

Where the source depended on MWCC and the PowerPC, what was changed so that another compiler gives the same result, and what is still open. For how to build a port, see [PORTING.md](../PORTING.md). For the files on the disc, see [asset_formats.md](asset_formats.md).

Everything here was found with Clang diagnostics over the 301 files that `tools/check_portable.py` compiles, plus scripts that compared data declarations and indirect calls between units. The code that a demo match uses has run on wasm32 (see [platform/](../platform/README.md)). The rest of the non-MWCC code has not been executed. Line numbers are for the US release and will drift.

## Rules for a port

- **Build for 32 bits first** (wasm32, or 32-bit x86 or ARM). All files also compile for x86-64, but the game cannot work there yet. See [Pointers in 32-bit fields](#pointers-in-32-bit-fields).
- **Pass `-fno-strict-aliasing`.** The code reads the same memory through different types everywhere.
- **Pass `-fsigned-char` on ARM.** MWCC's `char` is signed here. `src/menus/character_select/character_select.c` compares and indexes with `char` values.
- **Do not sort or drop sections** if you rely on [neighbouring objects](#out-of-bounds-reads-that-remain).
- **Turn on `-fsanitize=array-bounds,null,alignment`** in the first runs. The compiler only sees constant indexes. An index computed at run time that leaves its table shows up only when the code runs.

## Macros in `include/types.h`

All of them do nothing, or give the plain value, under MWCC.

| Macro or type | Meaning elsewhere |
|---|---|
| `MISSING_RETURN(value)` | Returns `value` from a function that has no `return` |
| `UNSET(value)` | Start value of a local that the original can read before it sets it |
| `uptr` | Integer that holds a pointer. `u32` under MWCC |
| `LITTLE_ENDIAN_CPU` | Defined on little-endian targets only |
| `BE16(value)`, `BE32(value)` | Byte swap on little-endian targets |
| `RGBA_CHANNEL(channel)` | The byte of an RGBA word that holds a channel, 0 red to 3 alpha |
| `LATE_STATIC`, `COMMON`, `WEAKFUNC`, `DECL_SECT` | Linkage details |

## What was fixed

### Calls through the wrong function type

PowerPC ignores a wrong function type. WebAssembly traps on it. These now agree, checked by comparing every indirect call with the functions in the table of a linked `game.wasm`:

- Scene tasks: `RUN_TASK` in `src/main/system/scene_task_run.c`.
- Draw list callbacks: they take the node (`src/main/graphics/graphic.c` and the callers of `addDrawCallback`).
- Stadium object hooks: `onHit`, `preDraw` and the update functions (`src/game/stadium/sta_c0.c` to `sta_c6.c`, `stadium_framework.h`).
- Particle, trail and animation callbacks (`src/game/animation/`, `src/main/effects/hand_foot_effects.c`, `slide_effect.c`, `terrain_effects.c`).
- Sound step functions (`src/game/sound/sound_bank_loading.c`, `src/debug/sound_test.c`).
- Some smaller ones: thread entry points, shadow map callbacks, `stat_book.c`, `bat_sim.c`, `test_scenes.c`.

One function is still stored with the wrong type: `checkResetRequested` (`src/main/system/main.c:395` and `:399`). `restoreMasterVolume` and `muteMasterVolume` ignore the argument, so nothing calls it. Casts that change only a pointer type are harmless.

Functions that return 8 or 16 bits but whose callers use an `int` got matching declarations or a cast (`animation_dispatch.c`, `minigame_hud.c`, `options_screen.c`, `challenge_board.c`, `stadium_draw.c`, `particle_effects.c`).

### Values that were never set

The console's result was read from the disassembly where that was possible.

| Place | Elsewhere it now gives |
|---|---|
| `src/game/camera/camera_script.c:2804` | The console's values: x is 0, y and z come from the bone's x and y |
| `src/menus/character_select/character_select.c:2121` | The port number, as on the console |
| `src/menus/character_select/team_select_ui.c:3784`, `src/game/camera/camera.c:1804` | A return value for the case without one |
| `src/game/fielding/fielder.c:7807`, `:7845` | The value carried over between bases, starting at 0 |
| `src/main/model/model.c:4501` | Animation -1 |
| `src/main/ui/ui_draw.c:1349` | **Guess:** z is 1, as in the quads. The console uses whatever the caller left in a register |
| `src/menus/challenge/challenge_map_actors.c:199` | **Guess:** the normal turn step for a difference of exactly one degree |
| `hit.position.y` after `checkCollision`: `src/game/ball/ball_physics.c`, `src/game/pitching/pitcher.c`, `src/game/animation/animation_dispatch.c` | 0. `checkCollision` sets nothing when nothing was hit, and the console reads old stack data. The first two only place the ball's shadow |
| Other `UNSET` uses | **Guess:** 0. The console reads leftover stack or register data |

### Reads and writes past an object

- `src/main/frontend/mb_subfunc.c:68`: the CPU difficulty menu has four options and the table three entries. On the console the fourth reads padding, which is 0. Elsewhere the table has a fourth entry of 0. This happens in normal play.
- `src/menus/challenge/challenge_map_actors.c:49`: a table of step functions that runs into the next table.
- `src/game/stadium/sta_c4.c:194`, `src/main/frontend/mb_subfunc.c:745`, `src/main/frontend/character_select.c:301`, `src/game/sound/m_sound.c:1216`, `src/game/animation/keyframed_sprite_effect.c:133`, `src/game/minigame/toy_field.c:1624`, `src/menus/challenge/challenge_common.c:227`: tables indexed outside their range.
- `src/game/camera/camera_script.c:3105`: a 4x4 matrix written into a 3x4 one.
- `src/menus/challenge/challenge_save_select_ui.c:232`: a write through a null-based pointer. It is left out elsewhere, because low memory is not writable on most systems.
- `src/game/animation/animation_dispatch.c:2453`: a read through a null pointer.
- `src/game/stadium/sta_c2.c:3201`, `src/main/team_management/team_management_screens.c:82`, `src/menus/character_select/team_select_ui.c:3101`: `memset` calls with a size that is too small.
- `src/debug/test_scenes.c:535`, `:597`: undersized objects in debug scenes.
- `libs/HVQM4/src/hvqm4dec.c:1374`: a contrast table read at a negative index.

### Declarations that disagreed

- `libs/Musyx/include/musyx/musyx_priv.h` turned on 4-byte packing and Clang never turned it off, so later structures got another layout. Only MWCC packs now. The structures inside are private to MusyX, which a port replaces.
- `g_MinigameRecords` was declared as bytes in one place and as a structure in another. It now has 4-byte alignment.
- `libs/Dolphin/include/Dolphin/OS/OSFastCast.h`: float to integer conversions now saturate as the console's store instructions do.

The other mismatches are arrays against structures of the same members. They have the same layout.

### Addresses

About 130 lines of casts used in address arithmetic now use `uptr`, mostly in `libs/C3`, `texture_header.c`, `mcard.c`, `morph_tracks.c`, `shadow_map.c` and `memory_stack.c`. `src/game/minigame/minigame_winner_spotlight.c` wrote to the graphics FIFO by its address. It now uses `GXWGFifo`, so a port has one place to redirect: `libs/Dolphin/include/Dolphin/GX/GXFifo.h:57`.

### Byte order

These work on both byte orders now:

- `loadStatus` of the disc loader, written as a halfword and read as bytes (`include/main/file/dvd_cancel.h`, `src/main/file/dvdsys.c`).
- `AssetLoadInstructions` (`include/main/file/disk_read.h`): the bitfields share a word with `flagsAndSize`.
- `ReadBits` (`src/main/file/disk_read.c:205`): the packed input stays big-endian and each word is swapped as it is read.
- `DrawLink` (`src/main/graphics/graphic.c`): bitfields that share a word with a pointer.
- `FireworkHeader` (`src/main/effects/particle_effects.c:447`): bitfields over the first word of a table in the source.
- Colours used both as a word and as bytes: particles, UI keyframes, contact effects, sprites, screen blur, scoreboard digits, clear colours.
- `src/menus/captain_select/captain_model_load.c:246`: two words read as eight bytes.
- `__HI` and `__LO` in `libs/PowerPC_EABI_Support/include/stl/fdlibm.h`.
- The sprite display list that `src/main/graphics/sprt.c` builds. It is big-endian like the lists in the files, so the replacement for `GXCallDisplayList` has one format to read.

**Convention for colours:** a `u32` colour is `0xRRGGBBAA` as a number. A `u8[4]` or `GXColor` has red in its first byte. Use `BE32` to go from one to the other, and `RGBA_CHANNEL` for the bytes of a union with a `u32`.

## What remains

### Pointers in 32-bit fields

This is why a first port should be 32-bit. Files hold offsets, and the loaders add the file's address and store the result in the same 4 bytes. The structures would have to be converted to new ones on a 64-bit target.

**Offsets turned into pointers in place:**

| Data | Where |
|---|---|
| Actor layouts | `libs/C3/src/actor/act.c:890-931` |
| Geometry | `libs/C3/src/geoPalette/geoPalette.c:16-167` |
| Animation banks | `libs/C3/src/anim/animBank.c:75-90` |
| Skinning | `libs/C3/src/skinning/SKNControl.c:17-39` |
| Textures | `src/main/graphics/texture_header.c:12-15` |
| Memory card icon palette | `src/main/mcard/mcard.c:1112-1128` |
| Morph files | `src/main/model/morph_tracks.c:632-653` |
| UI layouts | `src/main/ui/ui_keyframe.c:340-354` |
| Stadium files | `src/game/stadium/stadium_framework.c:358`, `:374` |
| Camera motion | `src/game/camera/camera_script.c:3044-3046` |
| Animation sets | `src/main/model/model.c:1083` |
| Sound groups | `src/main/sound/sound_setup.c:140` |
| Boot screens | `src/main/frontend/boot_scenes.c:1064-1106` |
| Contact words | `src/game/animation/scene_effects.c:1557` |
| Pitcher's fire effect | `src/game/pitching/pitcher_fire_effect.c:213-216` |
| Challenge screens | `src/menus/challenge/challenge_screen.c:1009`, `challenge_save_select_ui.c:1181-1186` |
| Debug viewers | `src/debug/debug_menu.c:186`, `:655`, `character_viewer.c:2707`, `:3653`, `stadium_viewer/collision_draw.c:134` |

**Pointers kept in `u32` or `s32`:**

- `texture` in the particle groups and their parameters (`include/main/effects/particle_effects.h`, `include/game/minigame/minigame_effects.h`, `include/game/stadium/stadium_hazards.h`, `sta_c5.h`).
- `extraShadowCallback`, `slotAnimBanks` and `sourceWords` in `include/HugeAnimStruct.h`. `tevCallback` in `include/main/model/character_model.h:98`.
- Heap bounds: `heapLo` and its neighbours (`include/main/system/system_state.h:26`), `memoryLow` and `memoryHigh` (`include/menus/system/menu_work_buffer.h:159`), `setMemoryStackRange` (`include/main/system/memory_stack.h:29`).
- Function parameters: `ARAMTransfer`, `storeActorDrawArgs`, `actorSetAnimBank`, `setActorTevCallback`, `setShadowedObject`, `setCrowdTextureSwapFunc`. Also the ARAM and DVD requests in `src/main/file/dvdsys.c` and `src/main/movie/movie_stream.c`.
- `DrawLink.next`: 30 bits of an address.

For the full list of about 370 places, compile for `x86_64-linux-gnu` with `-Wint-to-pointer-cast -Wpointer-to-int-cast -Wint-to-void-pointer-cast -Wvoid-pointer-to-int-cast`. `src/main/model/model.c` has the most.

### Byte order

**Bitfields in structures that come from files.** `platform/common/asset_swap.c` puts the bits where Clang expects them for the declarations as they are, so do not reverse the fields. Code that reads the whole word instead of the fields needs its own little-endian branch, as in `getHandTrackFlags` (`src/main/model/morph_tracks.c`).

| Structure | Where |
|---|---|
| `ActorBindTrack`, `MorphKey`, `ActMorphRecord`, `ActMorphEntry` | `include/main/model/morph_tracks.h:74`, `:126`, `:190`, `:210` |
| `UIKeyframe`, `UIAnimRecord` | `include/main/ui/ui_keyframe.h:49`, `:100` |

Other bitfields (`isVisible`, `count`, `active` and the like in the stadium and particle structures, `PlayerAppearance`, `PlateAppearanceRecord`) are only used by field name in memory, and no fix is needed.

**Reads of file data as words or halfwords.** They expect native order, so the loader has to swap first:

- Movies: `src/main/movie/movie.c:285`, `:571`, `:612`, and `libs/HVQM4/src/hvqm4dec.c:915-924`.
- Vertex data: `libs/C3/src/geoPalette/DisplayObject.c:881-913`, `src/game/stadium/sta_c6.c:1111-1234`, `src/main/model/morph_tracks.c:430-463`.
- Display lists read by the debug viewer: `src/debug/stadium_viewer/stadium_viewer.c:1448-1513`. These lists stay big-endian for the GX replacement, so swap at the read.
- UI delta records: `src/main/ui/ui_draw.c:71`, `:278`, `:473`, `:677`. They patch bytes at console offsets. `platform/common/asset_swap.c` handles them.

**Pixels written by the game.** `src/main/movie/movie.c:987-1009` writes texture tiles as native words. `src/game/batting/charge_effects.c:143` writes bytes and is safe.

**Save files.** `src/main/mcard/mcard.c:1542` and `:1586` store a native checksum. Saves work on the machine that wrote them. To share saves with a console, swap the fields first.

### Out-of-bounds reads that remain

| Where | What happens |
|---|---|
| `src/main/model/model.c:311` | Reads past `slotOwner` on purpose, inside the same structure |
| `include/menus/character_select/css_work.h:198` | `modelAnimSettled[2]` is indexed up to 3, inside the same structure |
| `src/main/mcard/save_data.c:156`, `src/main/mcard/mcard_scene.c:2334` | A copy runs past `saveSlots`, inside `g_TeamManagement` |
| `src/game/stats/stat_tracking.c:2000` | Can write past the 30 home run entries. The game does the same |
| `src/main/frontend/mb_subfunc.c:1277` | Indexes the team roster by character id. The console's result depends on what follows |
| `src/menus/challenge/challenge_common.c:1861`, `:1902-1914` | Steps far past the table. Dead code: nothing starts `menuPreview_loadCharacterTask` |
| `src/menus/records/records_trophy_scene.c:468` | Dead scene |
| `src/game/stadium/stadium_draw.c:146` | Only for a practice match outside Mario Stadium, which the menus do not offer |
| `src/game/stadium/sta_c4.c:799`, `sta_c5.c:618`, `sta_c6.c:733` | Reads element -1. It is inside the same allocation and gives the right value |
| `src/debug/movie_player.c:66`, `viewer_2d.c:252`, `particle_editor.c:280`, `sound_test.c:1056`, `character_viewer.c:2624` | Debug menus |
| `src/main/model/model.c:4262`, `src/game/stadium/sta_c4.c:915` | Demo versions only |

Comments in `minigame_winner_spotlight.c`, `ball_collision_burst.c` and `star_effect_glow.c` say that objects follow each other in memory. The code does not depend on it, as far as the reading showed.

### Found by running the game

`python3 tools/build_headless.py --debug` builds with Clang's undefined behaviour sanitizer. During one demo match it reported the places below. The normal build gives the console's results in all of them today, because the memory layout is the same.

| Where | What happens |
|---|---|
| `src/game/ball/ball_physics.c:134`, `:193`, `:1077`, `:1738` | Loops over 60 entries of `g_Ball.pastCoordinates`, which is declared shorter. They continue into the members behind it |
| `src/game/fielding/fielder_ai.c:330`, `:747` | `fielderAssignedLocationIndex` is read at -1 and 6 |
| `src/game/fielding/fielder_ai.c:2615` | `fielderDesperationLevel` is read at -1 |
| `src/game/batting/batter.c:158` | Reads one entry past a row of `hittableFrameInd`, which is the next row |
| `src/game/baserunning/runner.c:364` | The address of runner -1 |
| `src/game/baserunning/runner.c:2746`, `:2768` | Infinity converted to an integer, when a runner's speed is 0 |
| `src/main/model/model.c:711`, `:749`, `:753`, `:2248` | Reads and writes past `slotOwner`, inside the same structure |
| `src/main/frontend/mb_subfunc.c:1277` | See the table above |
| `src/game/replay/replay_inputs.c:69`, `src/game/replay/replay_state.c:158`, `src/main/model/model.c:1387`, `libs/C3/src/actor/act.c:766` and others | Offsets computed with a null pointer. Harmless |

### Smaller items

- `src/game/animation/scene_effects.c:2858`: a colour's red is never set. It keeps the old value of that memory, as on the console.
- `src/debug/skin_test.c:219-222`: compares string literals by address. This needs a compiler that merges equal strings in a unit.
- Floating point: the source alone does not say which multiply-adds are fused, and has no `frsqrte`. `tools/multiply_add.py` and `platform/headless/estimate.c` supply both for the headless build. See [PORTING.md](../PORTING.md#randomness-and-floating-point).

### Skipped

- `-Wconditional-uninitialized`, about 150 warnings: the ones read were searches that always succeed or repeated conditions. The rest were judged by pattern and not followed one by one. Clang's stricter `-Wsometimes-uninitialized` still reports 14 places. They were read and look unreachable.
- Comparisons that are always true or false (`mb_subfunc.c:879`, `spani_default.c:470`, `piranha_panic.c:500` and `:1203`, `fielder.c:10370`): MWCC gives the same answer.
- Sign-compare, unused code and formatting warnings.
