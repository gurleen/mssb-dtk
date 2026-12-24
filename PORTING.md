# Porting guide

For anyone, person or AI agent, who wants to run this game on another platform. It says how the game is put together, what it asks of the hardware libraries, and in which order to replace them.

A port is a fork. This repository stays a matching decompilation: every change to `src/`, `include/` or `libs/` here must still build the original files.

Paths are relative to the repository root. The text describes the US release (`GYQE01`); other releases differ inside `#if VERSION` blocks ([docs/versions.md](docs/versions.md)). Most of it comes from reading the source. The [headless spec](#headless-spec) has been carried out: [platform/](platform/README.md) runs the game without a console up to and through demo matches. There is no port with graphics, sound or input. Statements marked **Guess** go further than the source shows.

| If you want to | Go to |
|---|---|
| Get the simulation running without graphics | [Headless spec](#headless-spec) |
| Know what to replace | [The boundary](#the-boundary) |
| Avoid the known mistakes | [Traps](#traps) |
| Pick a target and an order | [Order of work](#order-of-work) |
| Check your work | [How to verify](#how-to-verify) |

Other guides that help: [docs/portability_notes.md](docs/portability_notes.md) (what is not portable in the source), [docs/asset_formats.md](docs/asset_formats.md) (the files on the disc), [docs/file_map.md](docs/file_map.md) (what each source file does), [docs/input_and_replay.md](docs/input_and_replay.md) (controller input, random state and replays).

## The boundary

Keep `src/main`, `src/game`, `src/menus`, `libs/C3` (actors, bones, skinning, display objects) and `libs/HVQM4` (video decoder). They compile with Clang.

Replace `libs/Dolphin` (console SDK) and `libs/Musyx` (sound). Keep their headers. The C library in `libs/PowerPC_EABI_Support` is partly worth keeping, see [Randomness and floating point](#randomness-and-floating-point).

The kept code needs 346 symbols from outside. They are all listed under [Subsystems](#subsystems). `__frsqrte` is the console's estimate of 1/sqrt, which `sqrtf` starts from; `platform/headless/estimate.c` has the exact version. `python3 tools/check_portable.py --link --imports` prints the current list. You can leave out `src/debug`, because the game never loads `debug.rel`. A few of the symbols are used only there.

Libraries that reimplement the Dolphin SDK for PC exist. This project has not tried any of them.

## Programs and modules

The game is one program and three relocatable modules (RELs) that share it.

| Binary | Source | Holds |
|---|---|---|
| `main.dol` | `src/main`, `libs` | Boot, frame loop, disc, sound, UI, text, models, memory card, team data |
| `menus.rel` | `src/menus` | Title logic, menus, Challenge map, records |
| `game.rel` | `src/game` | Matches, minigames, practice, stadiums, AI |
| `debug.rel` | `src/debug` | Viewers and test scenes. Never loaded |

On the disc the RELs are compressed inside `aaaa.dat`. Almost all assets are in `ZZZZ.dat`. `PrepFilesToBeLoaded` (`src/main/system/main.c`) finds both files and stores their entry numbers in `s32ProgId` and `s32DataId`.

### Loading and switching

One state machine does it all: `handleLoadingProcess` in `src/main/system/rel_loader.c`. It runs once per frame on the node `relLoaderNode`, before every other task.

1. `REL_LOADER_START` to `REL_LOADER_GLYPHS`: load fonts, icons, text, portraits and the common sound group. These stay resident.
2. `REL_LOADER_RESIDENT_DONE`: remember the bottom of the heap (`g_System.heapLo`), choose `g_System.menuEntry` and `g_System.bootEntry`, and call `registerBaseSceneTasks`.
3. `REL_LOADER_LOAD_MENU`, `REL_LOADER_LINK_MENU`: reset the heap to `heapLo`, load `menus.rel` with `ARAMTransfer`, then `linkRel` (`OSLink`, `ICInvalidateRange`, call `_prolog`).
4. `REL_LOADER_RUN_MENU`: wait for `node->childResult`. A value of 1 means "start a match".
5. `REL_LOADER_LOAD_GAME`, `REL_LOADER_LINK_GAME`: the same for `game.rel`.
6. `REL_LOADER_GAME_ENDING`, `REL_LOADER_RUN_GAME`: wait for `g_System.matchExitCode`, stop the music, `unlinkRel`, go to 3 with a new `menuEntry`.

`unlinkRel` drops the module's sounds and drawing, puts the base tasks back, calls `_epilog`, then `OSUnlink`.

Each module's `_prolog` inserts its first scene task:

- `src/menus/system/menu_rel.c` inserts `menuRel_init` and points `menuControlVariables` at the module's own `g_MenuControl`.
- `src/game/match_setup/game_rel_entry.c` inserts `initMatchSettingsAndStartLoad`.

### What a statically linked port must do

- **Reset the module's data on every load.** The console reads a fresh `.data` from the disc and `OSLink` clears `.bss`. The code relies on it. Before each `_prolog`, clear that module's `.bss` and restore a saved copy of its `.data`. In practice: give each module its own output sections, or save and restore its whole range. In WebAssembly you can also make each module its own instance over shared memory.
- **Never reset `main.dol` data.** It carries results across the switch: `g_System`, `g_d_GameSettings`, `Static_Stats_Tables`, `inMemRoster`, `lineUpInfoStruct`, `inningSetting`, `g_Challenge`, `g_TeamManagement`, `g_MinigameRecords`, `BatterStats_P1_P2`, `PitcherStats_P1_P2`.
- **Rename the entry points.** All modules define `_prolog`, `_epilog` and `_unresolved`. `tools/check_portable.py` compiles each with `-D_prolog=game_prolog` and so on. No other global name is defined in two modules.
- **Do not keep pointers into a module after it leaves.** `main.dol` holds several, such as `menuControlVariables` and the stadium draw hooks. The epilogs and `resetAllDrawingStructs` clear them. In a static port a stale pointer still works, which hides bugs.

The modules never refer to each other. `game.rel` uses 441 functions and 55 variables from `main.dol`, `menus.rel` 272 and 70 (counted from the symbol tables of the built objects). `main.dol` reaches a module only through function pointers.

## From power-on to a match and back

`main` in `src/main/system/main.c` sets everything up, then loops until a reset.

**Setup order:** `initRenderMode`, `initShadowMaps`, error and debug textures, `initializeDVDSystem`, `StartThreadForReadingFromDisk`, `f_initSound`, `initInputDevices`, `initMemoryCards` (only `CARDInit`), `initUISystem`, `VISetPostRetraceCallback`, `initParticleSystem`, `loadDefaultMinigameRecords`.

**Title:** `menuRel_init` and `menuRel_bootStep` (`src/menus/system/menu_boot.c`) load the menu sounds and rosters. The screen chooser reaches `titleScreen` (`src/menus/main_menu/title_screen.c`), which starts `bootScenes_load` (`src/main/frontend/boot_scenes.c`). From there `g_System.bootEntry` decides:

| `bootEntry` | Sequence |
|---|---|
| `BOOT_ENTRY_COLD` | Health warning, logos, opening movie, title |
| `BOOT_ENTRY_RESET` | Logos, opening movie, title |
| `BOOT_ENTRY_TITLE` | Title at once (used after a demo match) |

The health warning ends by itself. Start or A on the title screen leads through a memory card check to the main menu.

**Attract mode:** when the title voice has ended (`sndFXCheck` returns `SND_ID_ERROR`) and nobody pressed anything, the title starts a match by itself, or replays the movie. The two alternate and the match comes first (`attractPlaysDemoNext`). `title_setupDemoMatch` picks random teams, computer against computer.

**Menus to match:** screens call `changeScreenVariables` with a `MENU_SCREEN_` value from `include/menus/system/menu_screen.h`. `MENU_SCREEN_EXIT` ends the module, and the match reads its setup from the shared variables above.

**Match load:** `initMatchSettingsAndStartLoad` in `src/game/match_setup/match_main.c`, then `loadMatchFiles` in `src/game/match_setup/match_loading.c`: loading screen, match sounds, 18 character banks, stadium, UI, songs. Then `gameSimulationFunction` runs every frame.

**Match to menus:** `exitToMenuControl` counts 30 frames, then sets `g_System.matchExitCode`.

### One frame

The loop in `main`, without the disc-error branches:

| Step | Call | What it does |
|---|---|---|
| 1 | `applyCharacterActorControls`, `drawShadowMap` | Skins characters, draws the shadow map. Both use the previous step's state |
| 2 | `wakeDrawThread(1)`, wait for `doneSemaphore` | Draw thread runs the callbacks of phase 1 |
| 3 | `drawScene3D` | Draws stadium, characters and particles. **Also updates particles** |
| 4 | `wakeDrawThread(0)` | Draw thread draws the 2D callbacks while the main thread goes on |
| 5 | `drawBufferIndex ^= 1` | Swaps the double-buffered draw records |
| 6 | `readControllers` | Fills `g_PadInput` |
| 7 | `runSceneTasks` | **All game and menu logic**, then `flushSpriteLayers` |
| 8 | Wait for `doneSemaphore`, `captureBlurFrame` | |
| 9 | `waitRetraceAndCopyDisp` | Sleeps until the next retrace, then copies the picture |

The picture is one frame behind the logic. That is why the draw records are double-buffered.

### Scene tasks

`src/main/system/scene_task_list.c` keeps a list of up to 64 tasks sorted by a 16-bit priority, low first. `runSceneTasks` (`src/main/system/scene_task_run.c`) calls each one with `currentDrawingItem` pointing at it. A task changes its own `func` to move to its next state. A child reports to its parent through the parent's `state`.

Two tasks are always there: `modelAnimationTask` (0x6000, calls `updateModelAnimations`) and `uiDrawTask` (0x7000, calls `updateAndDrawUIRecords`). Game logic runs before both.

`insertSceneTask` waits for a free slot in an endless loop. If you leak tasks, it hangs.

### Timing

- One loop is one simulation step. There is no delta time, no catch-up and no frame skipping. A slow frame slows the game.
- The rate is 60 Hz. `graphicPreRetraceCallback` (`src/main/graphics/graphic.c`) wakes `g_Graphic.retraceQueue`, on which `waitRetraceAndCopyDisp` sleeps. `retraceInterval` can make it wait for more retraces and is 0 at start.
- It does not wake the queue while `g_Graphic.drawing` is set.
- To show more than 60 pictures a second, interpolate. Do not run the logic faster.
- Movies, memory card timestamps and one random seed read the clock. Nothing else in a match does.

### Threads

On this SDK a lower number means a higher priority. `main` has 16. Sizes are stack bytes.

| Thread | Start function | Priority | Size | Work |
|---|---|---|---|---|
| Draw | `drawThreadMain`, `src/main/graphics/graphic.c` | 15 | 0x2000 | Runs the draw callbacks of one phase |
| Disc chunks | `diskChunkThread`, `src/main/file/dvdsys.c` | 14 | 0x1000 | After each 32 KB chunk, asks for the next |
| Disc manager | `manageFileReadingProcess`, same file | 30 | 0x1000 | Once per retrace: finishes loads, retries errors |
| Decompressor | `ReadDataFromDisk`, `src/main/file/disk_read.c` | 31 | 0x1000 | LZSS decoding |
| Movie control | `movie_controlThread`, `src/main/movie/movie.c` | 20 | | Takes commands from `movieMessageQueue` (8 entries) |
| Movie decode | `MovDecodeThread`, same file | 31 | | Decodes frames. Busy-loops when the movie is not playing |

Semaphores: `g_Graphic.doneSemaphore` (starts at 0), `gDataDecompressorValues.s[0]` (3 free buffer chunks), `g_DiskLoader.aramSem` (3). `src/main/sound/jukebox.c`, the movie code and the disc code guard shared state by disabling interrupts.

All game logic runs on the main thread. The threads below priority 16 work only while the main thread sleeps, so a preemptive port with real cores exposes races that the console cannot have. Prefer cooperative switching.

## Memory

The game does not use the SDK heaps. It has its own two-ended stack.

- `initRenderMode` takes the whole arena: frame buffer (width × height × 2), 0x40000 bytes of graphics FIFO, and the rest as `g_MemoryStack`. It then sets the arena to empty. `initShadowMaps` carves its textures from the bottom.
- `src/main/system/memory_stack.c`: `_OSAllocFromHeap` takes from the low end, `allocateAlignedMemoryBlock` from the high end. Blocks have 8-byte headers and must be freed in reverse order. The loader resets the low end when it switches modules.
- Addresses are kept in `u32` and `int` all over the code, so the heap must have 32-bit addresses.
- The console has 24 MB of main memory and `main.dol` takes about 4. Your `OSGetArenaLo` and `OSGetArenaHi` should give the game 20 MB or more.
- MusyX gets its own fixed heap, `musyxHeapBuffer` (0x21BE0 bytes), and `sndHeapBuffer` (0x40000) for reverb and chorus, both in `src/main/sound`. Running out is an endless loop in `src/main/sound/sound.c`.
- The opening movie allocates a 4 MB stream buffer.

**ARAM** is a separate 16 MB, reachable only by DMA:

| Range | Owner |
|---|---|
| 0 to 0x800000 | MusyX samples (`gameSndConfig`) |
| 0x804000 to 0x1000000 | The game's second two-ended stack, `src/main/file/aram_stack.c`: character file cache, sounds, movie data, save backup |

A port can use one 16 MB array and `memcpy`. Its addresses are plain numbers, not pointers, and 0 is not a valid source for a load.

## Subsystems

Every imported symbol appears once in this section.

### Disc (DVD, ARQ)

Code: `src/main/file/dvdsys.c` and `src/main/file/disk_read.c` for files, `src/main/sound/jukebox.c` for music streams, `src/main/mcard/mcard.c` for `opening.bnr`.

- Files: `DVDInit`, `DVDConvertPathToEntrynum`, `DVDFastOpen`, `DVDOpen`, `DVDClose`, `DVDReadAsyncPrio`, `DVDReadPrio`, `DVDCancel`, `DVDCancelAsync`, `DVDGetCommandBlockStatus`, `DVDGetDriveStatus`, `DVDCheckDisk`, `DVDDumpWaitingQueue`
- Music streams: `DVDPrepareStreamAsync`, `DVDCancelStreamAsync`, `DVDStopStreamAtEndAsync`, `DVDGetStreamPlayAddrAsync`, `DVDGetStreamErrorStatusAsync`
- ARAM transfers: `ARInit`, `ARQInit`, `ARQPostRequest`, `ARQRemoveOwnerRequest`, `ARQFlushQueue`, `ARQSetChunkSize`

`ARAMTransfer(descriptor, destination, mode, aramAddress)` starts every file load. It returns the destination at once. The caller polls `g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING` on later frames. Only one load runs at a time.

| Mode | From, to |
|---|---|
| `DISK_LOAD_DECOMPRESS` (0) | Disc to memory, decompressed |
| `DISK_LOAD_RAW` (1) | Disc to memory |
| `DISK_LOAD_TO_ARAM` (2) | Disc to ARAM |
| `DISK_LOAD_ARAM_DECOMPRESS` (3) | ARAM to memory, decompressed |
| `DISK_LOAD_ARAM_RAW` (4) | ARAM to memory |

A destination of `NULL` allocates from the low end of the heap. Descriptors (`AssetLoadInstructions`) are constants in the source: compression settings, flags and size, offset in the `.dat` file, compressed size.

**Callback rules** if you keep these files and their threads:

- Do not call the `DVDReadAsyncPrio` or `ARQPostRequest` callback from inside the call. `diskChunkThread` posts a request and then suspends itself. `OSResumeThread` on a thread that is not suspended does nothing, so an early callback is lost and the load never ends. Deliver it at the next thread switch.
- `DVDCancelAsync` is the opposite. `ARAMTransfer` spins right after it until the callback has run. Call it inline, and drop the cancelled read.
- The movie code spins on its ARAM requests, so those must finish inline or by preemption.
- `DVDGetDriveStatus` 0 means "idle, all well". Values for no disc, wrong disc or open cover stop the game with an error screen.

### Graphics (GX, GD, VI)

Drawing is spread over more than 50 files. The main ones are `libs/C3/src/geoPalette/DisplayObject.c` (all models), `src/main/graphics/sprt.c` (all 2D), `src/main/text/text.c`, `src/main/effects/particle_effects.c`, `src/main/model/model.c`, `src/main/graphics/shadow_map.c`, `src/main/graphics/screen_capture.c`, `src/game/stadium/stadium_draw.c` and the stadium files `sta_c0.c` to `sta_c6.c`.

- Setup and sync: `GXInit`, `GXFlush`, `GXDrawDone`, `GXPixModeSync`, `GXSetDrawSync`, `GXReadDrawSync`, `GXSetCurrentGXThread`, `GXGetCurrentGXThread`, `GXInvalidateVtxCache`, `GXInvalidateTexAll`
- Output: `GXAdjustForOverscan`, `GXSetDispCopySrc`, `GXSetDispCopyDst`, `GXSetDispCopyYScale`, `GXSetDispCopyGamma`, `GXSetCopyFilter`, `GXSetCopyClear`, `GXCopyDisp`, `GXSetPixelFmt`, `GXSetViewport`, `GXSetViewportJitter`, `GXSetScissor`, `GXSetScissorBoxOffset`
- Render modes (variables): `GXNtsc480IntDf`, `GXNtsc480Int`, `GXPal528IntDf`, `GXMpal480IntDf`
- Copies from the frame buffer to a texture: `GXSetTexCopySrc`, `GXSetTexCopyDst`, `GXCopyTex`
- Vertices: `GXClearVtxDesc`, `GXSetVtxDesc`, `GXSetVtxDescv`, `GXSetVtxAttrFmt`, `GXSetArray`, `GXBegin`, `GXCallDisplayList`, `GXSetLineWidth`, `GXSetCullMode`, `GXDrawSphere1` (debug only)
- Matrices: `GXSetProjection`, `GXSetProjectionv`, `GXLoadPosMtxImm`, `GXLoadNrmMtxImm`, `GXLoadTexMtxImm`, `GXSetCurrentMtx`, `GXProject`
- Light and colour: `GXSetNumChans`, `GXSetChanCtrl`, `GXSetChanAmbColor`, `GXSetChanMatColor`, `GXInitLightAttn`, `GXInitLightColor`, `GXInitLightDir`, `GXInitLightPos`, `GXLoadLightObjImm`
- Textures: `GXInitTexObj`, `GXInitTexObjCI`, `GXInitTexObjLOD`, `GXLoadTexObj`, `GXInitTlutObj`, `GXLoadTlut`, `GXSetNumTexGens`, `GXSetTexCoordGen2`, `GXSetTexCoordScaleManually`
- Texture stages: `GXSetNumTevStages`, `GXSetTevOp`, `GXSetTevOrder`, `GXSetTevColorIn`, `GXSetTevColorOp`, `GXSetTevAlphaIn`, `GXSetTevAlphaOp`, `GXSetTevColor`, `GXSetTevKColor`, `GXSetTevKColorSel`
- Indirect textures: `GXSetNumIndStages`, `GXSetIndTexMtx`, `GXSetIndTexOrder`, `GXSetIndTexCoordScale`, `GXSetTevIndWarp`, `GXSetTevDirect`
- Pixels: `GXSetAlphaCompare`, `GXSetAlphaUpdate`, `GXSetColorUpdate`, `GXSetBlendMode`, `GXSetZMode`, `GXSetZCompLoc`, `GXSetFog`
- Reading state back: `GXGetProjectionv`, `GXGetViewportv`, `GXGetScissor`, `GXGetTexBufferSize`, `GXGetTexObjWidth`, `GXGetTexObjHeight`, `GXGetCullMode`, `GXGetLineWidth`
- Performance overlay (`src/main/graphics/gx_perf_overlay.c`, off by default, may be empty): `GXSetGPMetric`, `GXReadGPMetric`, `GXReadGP0Metric`, `GXReadGP1Metric`, `GXClearGPMetric`, `GXClearPixMetric`, `GXReadPixMetric`, `GXSetVCacheMetric`, `GXReadVCacheMetric`, `GXClearVCacheMetric`
- Display list builder: `__GDCurrentDL` (variable), `GDInitGDLObj`, `GDOverflowed`, `GDPadCurr32`, `GDLoadTlut`, `GDSetAlphaCompare`, `GDSetBlendMode`, `GDSetTexCoordScale2`, `GDSetTexImgAttr`, `GDSetTexImgPtr`, `GDSetTexLookupMode`, `GDSetTexTlut`
- Video output: `VIInit`, `VIConfigure`, `VIFlush`, `VIWaitForRetrace`, `VISetBlack`, `VISetNextFrameBuffer`, `VISetPreRetraceCallback`, `VISetPostRetraceCallback`, `VIGetNextField`, `VIGetTvFormat`, `VIGetDTVStatus`

Features a renderer must have:

- **Vertices:** only `GX_VTXFMT0`. Positions as `f32`, `s16` or `u16`; model data uses whatever type and scale its file names (`quantizeInfo`). Direct and indexed attributes. Quads are the most common primitive, then lines, strips and triangles.
- **Vertex data does not go through functions.** `GXPosition3f32` and its relatives are inline functions in `libs/Dolphin/include/Dolphin/GX/GXFifo.h` that write to the address 0xCC008000. Off the console that is a crash. Redefine `GXWGFifo` or the inline functions first, even if you draw nothing.
- **Display lists hold GX commands as bytes.** Models, balls, blob shadows, text and movies call lists stored in the source or the assets. `sprt.c` builds its own lists each frame, with matrices and raw register writes (`GX_CMD_LOAD_XF_REG`, `GX_CMD_LOAD_BP_REG`). A renderer needs either an interpreter for these commands or a new back end for `sprt.c`. `sprt.c` writes some values with `*(u32*)` and some through the GD functions, so the byte order is mixed on a little-endian machine.
- **Texture stages:** hand-written drawing uses one or two. `DOVARender` and its helpers in `DisplayObject.c` build more for models, from the layers and lights they have.
- **Texture formats** named in the code: CMPR, C4, C8, C14X2, I4, IA8, RGB565, RGB5A3, RGBA8, with IA8 and RGB5A3 palettes. Assets can name others. All are tiled.
- **Frame buffer copies** (four places): the scoreboard texture (`updateStadiumScoreboardTexture`, `GX_CTF_R4`), the shadow map (`GX_CTF_R4`, then read as `GX_TF_C4` with a palette), the blob shadows, and the screen blur (`GX_TF_RGB565`). The code does `GXCopyTex` and then uses the memory as a texture. A port should map the target address to a render texture. The shadow map uses the visible frame buffer and clears it with the copy.
- **Indirect textures:** `sta_c0.c`, `sta_c4.c` (water) and `sta_c5.c` (distortion). You can leave them out at first.
- **Fog** in `DisplayObject.c`. `sprt.c` turns it off for 2D.

### Matrices and vectors

These are real maths and the simulation uses them. Implement all of them, even headless.

- `PSMTXIdentity`, `PSMTXCopy`, `PSMTXConcat`, `PSMTXTranspose`, `PSMTXInverse`, `PSMTXTrans`, `PSMTXTransApply`, `PSMTXScale`, `PSMTXScaleApply`, `PSMTXRotRad`, `PSMTXRotAxisRad`, `PSMTXQuat`, `PSMTXReorder`, `PSMTXMultVec`, `PSMTXMultVecArray`, `PSMTXMultVecSR`
- `PSMTX44Identity`, `PSMTX44Copy`, `PSMTX44Concat`, `PSMTX44MultVec`, `PSMTX44MultVecArray`, `PSMTX44RotRad`, `C_MTX44Inverse` (debug only)
- `C_MTXFrustum`, `C_MTXOrtho`, `C_MTXLookAt`, `C_MTXLightOrtho`
- `PSVECAdd`, `PSVECSubtract`, `PSVECScale`, `PSVECNormalize`, `PSVECMag`, `PSVECDotProduct`, `PSVECCrossProduct`, `PSVECDistance`, `PSVECSquareDistance`
- `PSQUATAdd`, `PSQUATScale`, `PSQUATMultiply`, `PSQUATDotProduct`, `PSQUATNormalize`, `C_QUATMtx`, `C_QUATRotAxisRad`, `C_QUATSlerp`

The `PS` versions in `libs/Dolphin/src/mtx` are assembly. Outside MWCC their bodies are empty or incomplete, so linking those files gives silent garbage. Write C versions from the assembly. Source and destination may be the same matrix or vector.

### Input (PAD, SI)

`PADInit`, `PADRead`, `PADClamp`, `PADReset`, `PADRecalibrate`, `PADControlMotor`, `SISetSamplingRate`

`src/main/system/controller_init.c` starts it. `readControllers` in `src/main/system/controller.c` is the only reader. It fills the four `g_PadInput` records (held, pressed, repeated, sticks, connection). Everything else reads those, or the match's own copy from `UpdateControllerInputs`. `PADClamp` must behave like the original, because its dead zones and limits reach the simulation. An absent controller has error `PAD_ERR_NO_CONTROLLER`.

### Sound (MusyX, AI)

- Set up: `sndInit`, `sndQuit`, `sndSetHooks`, `sndPushGroup`, `sndPopGroup`, `sndOutputMode`, `sndVolume`, `sndMasterVolume`, `sndSilence`
- Effects: `sndFXStartEx`, `sndFXCheck`, `sndFXCtrl`, `sndFXCtrl14`, `sndFXKeyOff`
- Sequenced music: `sndSeqPlayEx`, `sndSeqStop`, `sndSeqVolume`, `sndSeqGetValid`, `sndSeqLoop`
- 3D sound: `sndAddEmitter`, `sndUpdateEmitter`, `sndRemoveEmitter`, `sndCheckEmitter`, `sndAddListener`, `sndUpdateListener`, `sndRemoveListener`
- Reverb and chorus: `sndSetAuxProcessingCallbacks`, `sndAuxCallbackReverbHI`, `sndAuxCallbackPrepareReverbHI`, `sndAuxCallbackChorus`, `sndAuxCallbackPrepareChorus`
- Disc music and movie sound: `AIInit`, `AIInitDMA`, `AIGetDMAStartAddr`, `AIGetDSPSampleRate`, `AIRegisterDMACallback`, `AIRegisterStreamCallback`, `AIResetStreamSampleCount`, `AISetStreamPlayState`, `AISetStreamTrigger`, `AISetStreamVolLeft`, `AISetStreamVolRight`

There are three kinds of sound. Effects and some songs go through MusyX (`src/main/sound/sound_setup.c`, `src/game/sound/m_sound.c`, `src/menus/system/menu_music.c`). Most match music is streamed from the disc by hardware (`src/main/sound/jukebox.c`). Movies feed the audio DMA (`src/main/movie/movie.c`). Sound IDs are in [docs/sounds.md](docs/sounds.md).

- `jukeboxCmd` spins until the state leaves `JUKEBOX_STATE_BUSY`. The state is set before each asynchronous call, so calling the callback inline is safe and is the simplest choice. Never calling it hangs the game.
- `libs/Musyx` is the full decompiled library. Replace its hardware part and keep the rest, or write a small new player. Its sample and project data are big-endian.

### Memory card (CARD)

`CARDInit`, `CARDProbeEx`, `CARDMount`, `CARDMountAsync`, `CARDUnmount`, `CARDCheck`, `CARDCheckAsync`, `CARDFormat`, `CARDFormatAsync`, `CARDOpen`, `CARDClose`, `CARDCreate`, `CARDCreateAsync`, `CARDDelete`, `CARDDeleteAsync`, `CARDRead`, `CARDReadAsync`, `CARDWrite`, `CARDWriteAsync`, `CARDGetStatus`, `CARDSetStatus`, `CARDSetStatusAsync`, `CARDSetAttributes`, `CARDSetAttributesAsync`, `CARDFreeBlocks`, `CARDGetSerialNo`, `CARDGetResultCode`, `CARDGetXferredBytes`

Only `src/main/mcard/mcard.c` calls these. It polls `CARDGetResultCode` and passes no callbacks, so every operation may finish at once. The dialogs are in `src/main/mcard/mcard_scene.c`. The save is one structure, `g_SaveImage`, with checksums. On a little-endian machine `platform/common/save_swap.c` writes it big-endian, as the console does. `platform/headless/card.c` implements all these functions on the image of a card, which the host can keep in a file.

Without a card the game shows a message and waits for a button. To skip all card dialogs, set `cardCheck.cardDeclined` to `TRUE`: each task then reports `MCARD_RESULT_DECLINED`. The main menu sets it when the player chooses to go on without saving.

### Movies (HVQM4)

`libs/HVQM4/src/hvqm4dec.c` is plain C. `src/main/movie/movie.c` opens, times and converts movies. `src/main/movie/movie_stream.c` moves data from disc to ARAM to memory. They have no SDK calls of their own beyond those listed under other headings. Frames are timed with `OSGetTime`, sound comes from the DMA callback. The movie's worst habits are the busy loops listed [below](#every-loop-that-can-hang). For a port it is easier to rewrite these two files around the decoder.

### Operating system (OS)

- Threads: `OSCreateThread`, `OSResumeThread`, `OSSuspendThread`, `OSCancelThread`, `OSIsThreadSuspended`, `OSGetCurrentThread`, `OSInitThreadQueue`, `OSSleepThread`, `OSWakeupThread`
- Semaphores and messages: `OSInitSemaphore`, `OSWaitSemaphore`, `OSSignalSemaphore`, `OSInitMessageQueue`, `OSSendMessage`, `OSReceiveMessage`
- Interrupts: `OSDisableInterrupts`, `OSEnableInterrupts`, `OSRestoreInterrupts`
- Memory and modules: `OSGetArenaLo`, `OSGetArenaHi`, `OSSetArenaLo`, `OSLink`, `OSUnlink`
- Time: `OSGetTick`, `OSGetTime`, `OSTicksToCalendarTime`
- Console: `OSReport`, `OSPanic`, `OSResetSystem`, `OSGetResetCode`, `OSGetResetButtonState`, `OSGetSoundMode`, `OSSetSoundMode`, `OSGetProgressiveMode`, `OSSetProgressiveMode`
- Caches (may all be empty): `DCFlushRange`, `DCFlushRangeNoSync`, `DCInvalidateRange`, `DCStoreRange`, `DCStoreRangeNoSync`, `ICInvalidateRange`, `PPCSync`, `PPCMfhid2`
- Locked cache, used by skinning in `libs/C3/src/skinning/SKNControl.c`: `LCEnable`, `LCLoadData`, `LCLoadBlocks`, `LCStoreData`, `LCStoreBlocks`, `LCQueueWait`. The load and store functions must really copy. Outside MWCC a normal array stands in for the locked cache. The `Blocks` functions count in 32-byte blocks.

`OSPanic` must not return. The clock runs at 40.5 million ticks per second.

### C library

- Memory and strings: `memcpy`, `memmove`, `memset`, `memcmp`, `strlen`, `strncmp`, `strncpy`
- Maths: `sin`, `sinf`, `cos`, `cosf`, `tan`, `acos`, `asin`, `atan2`, `pow`, `sqrt`, `fabs`, `fabsf`, `rand`, and the constant `__float_nan`

`rand` must be the console's. See the next section.

## Randomness and floating point

The game has several independent random sources. For the same result as the console, all must match in value and in the number and order of draws.

| Source | Where | Seed |
|---|---|---|
| `rand` | `libs/PowerPC_EABI_Support/src/MSL_C/MSL_Common/rand.c` | 1. The game never calls `srand` |
| `StaticRandomInt1`, `StaticRandomInt2` in `g_Ball` | `UpdateRandomInts` in `src/game/ball/ball_physics.c`, once per step | Frame counters |
| `g_SimulationControl.randomCounter` | `RandomInt_Sim`, `RandomInt_Game` in `src/game/math/game_math.c` | `FrameCountWhileNotAtMainMenu`, in `initGameState` |
| `menuRandomSeed` | `src/menus/system/menu_utils.c`, `src/main/team_management/orderchange.c` | `OSGetTick` in `menuRel_init` |
| Stadium objects | Their own generator, started from `rand` | |

`rand` is `next = next * 1103515245 + 12345` and returns `(next >> 16) & 0x7fff`. Graphics and simulation share it: 64 calls are in `particle_effects.c`, others are in stadium hazards, the camera, the ball and at-bat results. **If you skip an effect that draws a random number, the match changes.**

The menu seed takes `OSGetTick`, so teams chosen at random depend on the boot time. Give a fixed clock for repeatable runs. More detail is in [docs/input_and_replay.md](docs/input_and_replay.md).

Floating point, if you want results equal to the console bit for bit:

- The original was built with `-fp_contract on`. Many `a * b + c` are one fused operation with a single rounding. Clang without FMA rounds twice. WebAssembly has no scalar FMA, so it has to be emulated. The compiler chose which expressions fuse. `tools/multiply_add.py` repeats that choice from rules found with small examples. In 4443 of 4484 functions it gives the same number of fused operations as the original assembly. The others that were looked at differ only by inlining and unrolling.
- `f32` arithmetic runs in double-width registers but is rounded to single after each operation. Build without extended precision (no x87).
- `dolsqrtf`, `PSVECNormalize` and `PSVECMag` start from the `frsqrte` estimate, a table lookup. `platform/headless/estimate.c` has it. An exact start can change the last bit of the result.
- `sin`, `cos`, `atan2` and the others are Sun's fdlibm, in `libs/PowerPC_EABI_Support/src/MSL_C/MSL_Common_Embedded/Math/Double_precision`. Compile those files rather than using your platform's library. The `f` versions call the `f64` versions.
- Converting a float that is out of range to an integer saturates on PowerPC and is undefined in C. It happens in normal play (`src/game/baserunning/runner.c:2746`). Clang does the same for WebAssembly with `-mnontrapping-fptoint`. x86 gives the smallest integer instead.

You do not need any of this for a playable port. You need it to replay console input or to compare a long match with an emulator.

## Headless spec

The goal: run the real `main`, with no graphics, no sound and no threads, until a computer-against-computer match is being played. This is the best first step, because it proves loading, memory, byte order and the module switch before any renderer exists.

This exists for wasm32. The code is in [platform/](platform/README.md):

```sh
python3 tools/build_headless.py                         # build/headless/game.wasm. Needs a normal build first
node tests/headless/run.mjs --frames 7737               # the title and the first demo match
node tests/headless/run.mjs --frames 600 --dump build/headless/dump.jsonl
python3 tools/build_headless.py --debug                 # reports undefined behaviour while it runs
```

What was checked: over the first 30000 simulated frames (four whole demo matches and most of a fifth), about 1800 values of the match state are equal, bit for bit, to those of the original program running in an emulator ([tests/headless/README.md](tests/headless/README.md)). At four frames, every named variable of `main.dol` and `game.rel` that both sides have was compared too. What differs there is byte order of bitfields and colours, addresses and texture objects. Not checked: drawing, sound and a real console. Scripts of input compare other modes and the memory card.

The sections below describe what the layer does. Use them for another target.

### Path

1. Boot with every controller absent or idle.
2. After `REL_LOADER_RESIDENT_DONE`, change `g_System.bootEntry` from `BOOT_ENTRY_COLD` to `BOOT_ENTRY_TITLE`. This skips the health warning, the logos and the movie. The loader sets the value once, so do it from your retrace function on every tick. This alone is not enough: the skipped screens also copy the character pack to ARAM, and the title waits for it forever. On each tick, call `updateFileLoadQueue` while `g_FileLoader.aramCachePending` is set and `g_DiskLoader.entryNum` is `s32DataId`. See `platform/headless/frame.c`.
3. `sndFXCheck` returns `SND_ID_ERROR`, so the title voice counts as ended. The title chooses the demo match.
4. `childResult` becomes 1, `game.rel` starts, `loadMatchFiles` runs, `gameSimulationFunction` begins.

No button press and no memory card is needed. With loads that finish at once, the first simulated frame comes at retrace 247. After the match the title would play the movie. Set `attractPlaysDemoNext` to 1 on each tick to get another match instead.

For other modes, script the pad: Start or A in `g_PadInput[0].trg` on the title. Set `cardCheck._00[0]` and `cardCheck.cardDeclined` to `TRUE` first to avoid the card dialogs.

### Replace two files, not the threads

Without threads, the original loader cannot work: the main thread would wait for a decompressor that never runs. Leave out `src/main/file/dvdsys.c` and `src/main/file/disk_read.c` and write a synchronous version:

- `ARAMTransfer`: handle all five modes and the `NULL` destination as the original does. Read `compressedSize` bytes at `diskLocation` in the `.dat` file that `g_DiskLoader.entryNum` names. Decompress if the mode asks for it. Leave `loadStatus.bytes[1]` at `DISK_LOAD_NONE_RUNNING` and `gDataDecompressorValues.ShouldWriteDataFlag` at 0. Return the destination. Callers poll on a later step, so finishing at once is fine.
- Round the ARAM transfer size up to 32 bytes, and allocate as much as the original does. Later allocations depend on it.
- LZSS as in `DecompressDiskData` and `ReadBits`: big-endian 32-bit words, bits taken from the low end. When a value crosses into the next word, the bits already read are its high part. Flag 1 is a literal byte. Flag 0 is a copy: distance bits (`LookBackSize`) plus 1, then length bits (`RepetitionSize`) plus 2.
- `initializeDVDSystem` must still set `g_DiskLoader.fileInfo` and the idle status. Keep `ConvertPathToEntryNum`, `openFileByEntryNum` (return `TRUE`; the music player uses it too. If a song cannot be opened, `jukeboxQueueTrack` leaves `g_DiskLoader.entryNum` at -1 and the next load fails) and `handleDVDCancelAndARQRemoval`. `setDiskReadTimeout` and `StartThreadForReadingFromDisk` can be empty. The stream functions are only for movies.

In `rel_loader.c`, let the two REL loads go, and replace `linkRel` and `unlinkRel` by "restore `.data`, clear `.bss`, call that module's prolog" and "call its epilog". Keep the other calls in `unlinkRel`.

The other choice is to keep all files and provide fibers with the [callback rules](#disc-dvd-arq). That changes less code and is needed for the movie anyway, but it is harder to debug and needs Asyncify in WebAssembly.

### What each stub must do

| Function | Behaviour |
|---|---|
| `OSCreateThread`, `OSResumeThread`, `OSWakeupThread`, `OSSignalSemaphore` | Nothing. The draw thread never runs, so `g_Graphic.drawing` stays 0 |
| `OSWaitSemaphore` | Return at once |
| `OSSleepThread` | One frame passes: advance the clock by 1/60 s, call the pre-retrace and post-retrace callbacks, return. Stop your run here after N frames |
| `VIWaitForRetrace` | The same |
| `OSGetTick`, `OSGetTime` | Your own counter, advanced only by the two above |
| `OSDisableInterrupts`, `OSRestoreInterrupts` | Return a value, do nothing |
| `OSGetArenaLo`, `OSGetArenaHi` | A 32-byte aligned block of 20 MB or more |
| `OSGetResetCode`, `OSGetResetButtonState`, `OSGetProgressiveMode` | 0 |
| `OSPanic` | Print and stop |
| `VIGetTvFormat` | 0 (NTSC). An unknown format is a panic |
| `VIGetDTVStatus` | 0, or the progressive scan question can appear |
| `VIGetNextField` | 0 |
| `GXReadDrawSync` | The last token given to `GXSetDrawSync` |
| `GXInit` | Any pointer that is not `NULL` |
| `GXNtsc480IntDf` and the other modes | Real values. `initRenderMode` computes the frame buffer size from them |
| `GXAdjustForOverscan` | Copy the mode and apply the change. At least copy it |
| `GXSetProjection`, `GXSetProjectionv`, `GXSetViewport`, `GXSetScissor` | Remember the values |
| `GXGetProjectionv`, `GXGetViewportv`, `GXGetScissor` | Return them. `camera.c` and `model.c` use the results |
| `GXProject` | Real maths |
| `GXInitTexObj`, `GXGetTexObjWidth`, `GXGetTexObjHeight`, `GXGetTexBufferSize` | Remember and return real sizes. The last one sizes a heap block |
| `GXSetCurrentGXThread`, `GXGetCurrentGXThread`, `OSGetCurrentThread` | Any constant, the same for all. The game panics if they differ |
| `GXWGFifo` in the header | A dummy variable |
| `GDInitGDLObj` | Real. `sprt.c` measures its lists by the pointers. The other `GD` functions must advance the pointer as the originals do, or do nothing consistently |
| All other `GX`, `VI`, cache functions | Nothing |
| `PADRead` | Error `PAD_ERR_NO_CONTROLLER` for all four, or zeros with error 0. Return 0 |
| `PADInit`, `PADReset`, `PADRecalibrate` | `TRUE` |
| `ARInit` | 0x4000 |
| `ARQPostRequest` | Copy between memory and the ARAM array, then call the callback inline. Safe once the two disc files are replaced |
| `AIGetDSPSampleRate`, `AIGetDMAStartAddr` | 0. Movies only |
| `DVDPrepareStreamAsync`, `DVDCancelStreamAsync`, `DVDStopStreamAtEndAsync` | Return `TRUE` and call the callback inline with 0, or `jukeboxCmd` never returns |
| `DVDGetStreamPlayAddrAsync`, `DVDGetStreamErrorStatusAsync` | Only reached from the AI stream callback. Never call that |
| `DVDGetDriveStatus` | 0. Anything else can stop the game with a disc error |
| `sndInit` | 0. Anything else is a panic |
| `sndPushGroup`, `sndPopGroup` | `TRUE` |
| `sndFXStartEx`, `sndSeqPlayEx`, `sndFXCheck` | `SND_ID_ERROR` (0xFFFFFFFF) |
| `sndSeqGetValid`, `sndCheckEmitter`, `sndFXCtrl`, `sndFXCtrl14` | `FALSE` |
| `CARDInit` | Nothing. The demo path calls no other `CARD` function |
| Matrices, vectors, quaternions, C library, `LC` copies | Real |

### Which code to keep

The logic and the drawing are not cleanly separated. Stub at the SDK, not at the drawing functions.

**Must run, although it looks like drawing:**

- `drawScene3D` (`src/main/model/model.c`). It calls `updateAndDrawParticles`, which ages particles and draws from `rand`. It also calls the stadium and minigame hooks, some of which update state, and clears them.
- `updateModelAnimations`, called from `modelAnimationTask`. Bone positions feed the match: the throw release point (`ball_physics.c`), the pitcher's hand (`pitcher.c`), the bat (`batter.c`) and `getAnimationCollisionOffset` (`ball_fielder_collision.c`) all read them.
- `updateAndDrawUIRecords`. Menus and banners wait for UI animation frames.
- `cameraControl` and the scene transition code (`src/main/ui/scene_transition.c`). Loading waits for `sceneTransition.done`, and the HUD waits for screen positions.
- `drawShadowMap`. With `GX` stubs it costs little and it runs a one-time hook.

**Safe to leave out:**

- `applyCharacterActorControls`: only skins vertices.
- The draw thread and so all functions given to `addDrawCallback`. None of them calls `rand`. They were not all checked for other effects, so if a headless and a normal run differ, look here.
- `captureBlurFrame`: grabs the screen. It calls `rand` for the blur jitter, but only when a blur is active. Keep it (the `GX` stubs make it harmless) if you compare random state with the console.
- `gx_perf_overlay.c`, `src/debug`.

**The simulation itself**, in the order `simulate1FrameOfTheGame` (`src/game/match_setup/match_main.c`) runs it: `UpdateRandomInts`, `UpdateControllerInputs`, `replay_update`, `updateFielderAndBatterAnimState`, then one of `baseballMatchSimulation`, `practiceSimulation`, `toyfieldSimulation`, `minigameSimulation`, then `matchAnimations` or `minigameAnimations`, `updateSceneEffects`, `updateStadiumObjects`. After it, `gameSimulationFunction` calls `graphicsFunction_nonMiniGame` (hands state to the model layer), `cameraControl` and `soundControl`.

**Guess:** a simulation without `main` is possible by filling the shared setup variables and calling `gameSimulationFunction` directly, but the match still needs the loaded models for bone positions.

### Every loop that can hang

Places that wait inside one frame. With the table above none of them spun in the demo matches that were run.

| Place | Waits for |
|---|---|
| `src/main/system/main.c` | `doneSemaphore`, `g_Graphic.drawing`, the draw sync token at exit |
| `src/main/graphics/graphic.c` | `retraceQueue`, retraces |
| `src/main/file/dvdsys.c` (`ARAMTransfer`, `startDiskStream`) | The cancelled load |
| `src/main/file/disk_read.c` (`ReadBits`) | The next chunk |
| `src/main/sound/jukebox.c` (`jukeboxCmd`) | A stream callback |
| `src/main/sound/sound.c` | Never ends. The MusyX heap is full |
| `src/main/movie/movie_stream.c`, `movie.c` | ARAM requests, stream data, the decode thread |
| `src/main/graphics/gx_perf_overlay.c` | A draw sync token. Off by default |
| `insertSceneTask` | A free task slot |
| `src/menus/character_select/character_select.c` | A bug in the original: it searches for a free character and can loop forever if Mario is taken |
| `src/menus/challenge/challenge_screen.c` | Assertions |

Waits over several frames look like a freeze too. If the game stops making progress, print `relLoaderNode.loaderState`, the current task's `func`, `g_SimulationControl.loadStep`, `g_DiskLoader.loadStatus` and `sceneTransition`.

### Done when

- `relLoaderNode.loaderState` reaches `REL_LOADER_RUN_GAME` and `g_System.demoState` is `DEMO_STATE_RUNNING`.
- `FrameCountOfEntireGame.frameCount` rises, and innings and scores change.
- The match ends, `menus.rel` starts again and a second match starts. This tests the data reset.
- Two runs give the same state hash.

## Traps

- **Reads past an array.** Several loops run past the end of a declared array into the next member, and a few tables are read at index -1. The list is in [docs/portability_notes.md](docs/portability_notes.md#found-by-running-the-game). An optimiser may use such an index to delete code.
- **Old stack data.** `checkCollision` leaves its result unset when nothing was hit, and callers read it.
- **Little-endian: words read as bytes.** `loadStatus`, colours, file descriptors and the decompressor's input are handled (`BE16`, `BE32` and `RGBA_CHANNEL` in `include/types.h`). Use the same macros for others you find.
- **Little-endian: bitfields.** MWCC puts the first field in the top bits, Clang for little-endian targets in the low bits. `DrawLink`, `AssetLoadInstructions` and `FireworkHeader` declare their fields in reverse for little-endian (`LITTLE_ENDIAN_CPU`). The ones that come from files are left for the loader: see [docs/portability_notes.md](docs/portability_notes.md).
- **Little-endian: assets.** Every multi-byte value in a file has to be swapped, and the files have no common format. Loaders then turn offsets into pointers in place. Swap once, right after loading, by type. See [docs/asset_formats.md](docs/asset_formats.md).
- **Little-endian: colours and unions.** Some code uses the same colour as one `u32` and as four bytes, for example `rgba` and `channels` in the UI records.
- **64-bit pointers.** Structures have fixed layouts and hold pointers, and addresses go through `u32`. A 64-bit port must keep all game memory below 4 GB and use 32-bit pointer types, or rewrite a lot.
- **Draw callback nodes** use the two lowest bits of an address as flags. They must be 4-byte aligned.
- **Function pointers with the wrong type.** `runSceneTasks` calls `void (*)(void)` functions with an argument. `restoreMasterVolume`, `blackScreenCallback` and the stadium object hooks do similar things. PowerPC does not care. WebAssembly traps on it (`indirect call type mismatch`). Search for `Cast:` comments, though not every case has one.
- **Missing return values.** Some functions end without a `return` and callers use the result. `MISSING_RETURN` in `include/types.h` marks the known ones.
- **SDK headers define variables** at fixed addresses. Off the console `AT_ADDRESS` makes them weak variables. Nothing fills them in. `__OSBusClock` is one: set it to 162000000, or `OSTicksToMicroseconds` divides by zero.
- **Heap order.** Frees must happen in reverse order of allocation. A stub that skips an allocation but not its free corrupts the heap much later.
- **Zeroed memory.** `.bss` is zero only after a module load, and heap memory is never cleared. A port whose allocator clears memory can hide this. **Guess:** some original code reads stale heap memory.
- **Time is counted in frames** everywhere. Do not change the 60 Hz rate of the logic.

## Order of work

**First target: a 32-bit little-endian one, `wasm32`.** Reasons: pointers stay 4 bytes, so the structures and addresses fit unchanged. `tools/check_portable.py` already compiles and links the code for it. `tests/wasm` already runs single functions in Node next to the original. Byte order is the real work, and every current platform needs it. WebAssembly also traps on wrong function types and out-of-range accesses instead of going on quietly. For a debugger, use a native 32-bit build (i686 or armv7) with the same platform code.

Big-endian PowerPC Linux in an emulator avoids byte order and can serve as a reference. As a product it is a dead end. Go to 64-bit only after the 32-bit port plays a match.

1. **Build.** Run the checks below. Link the code with a platform file in which every function stops with its name.
2. **Headless, resident files.** Matrix and C library functions, arena, synchronous loader, byte order for text and UI files. Goal: `REL_LOADER_RESIDENT_DONE`.
3. **Headless, title.** Rosters, menu UI, module switch. Goal: the demo match is chosen.
4. **Headless, match.** Characters, stadium, animation. Goal: the [end conditions](#done-when). Save the state hashes: they are your regression test from here on. Steps 1 to 4 are done for wasm32 in `platform/`.
5. **2D.** `sprt.c`, text, textures. Menus become usable with a pad.
6. **3D.** `DisplayObject.c`, display lists, lights. Then stadium effects, particles, shadows, blur, indirect textures.
7. **Input and saves.** A file in place of the memory card: `platform/headless/card.c` with your own host functions.
8. **Sound.** Effects first, then streams, then sequenced songs.
9. **Movies.** They can be skipped until now.
10. **Extras.** Wide screen, higher frame rate by interpolation, 64-bit.

Keep all platform code in its own directory, behind the SDK headers. Do not spread `#ifdef` for a platform over the game code. Then you can still merge fixes from this repository.

## How to verify

| Check | Command or file | Shows |
|---|---|---|
| Matching build | `ninja`, must end with `4 files OK` ([docs/getting_started.md](docs/getting_started.md)) | The shared source still is the original game. Needs your own copy of it |
| Portable compile | `python3 tools/check_portable.py` | Every unit compiles with Clang. No game files needed |
| Portable link | `python3 tools/check_portable.py --link` | No two units disagree on a function, no symbol is defined twice |
| Imports | `python3 tools/check_portable.py --link --imports` | What the platform layer must provide |
| Structure layouts | [tools/check_layouts.py](tools/check_layouts.py) | Sizes and offsets are the same as on the console |
| Function tests | `python3 tests/wasm/run.py` | Single functions in WebAssembly give the same results as the original PowerPC code. Needs the game files, Node and the Python package `unicorn` |
| Headless match | [tests/headless/README.md](tests/headless/README.md) | The whole program computes the same state as the original in an emulator, frame by frame, in demo matches and in the scripted runs of every game mode |
| State comparison | [docs/input_and_replay.md](docs/input_and_replay.md) | Which memory to compare between your port and an emulator |

When your port and the console disagree, feed one function the same input on both sides. The tests in `tests/wasm` show how: `harness.py` compiles the C code and runs the original in an emulator.

Rules for work in this repository are in [AGENTS.md](AGENTS.md). Never commit game files, and do not distribute them with a port. Load them from the user's own disc.
