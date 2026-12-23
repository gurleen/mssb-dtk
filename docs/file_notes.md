# Notes on source files

What is still unknown or worth knowing about each file: values that look like an enum, fields and globals without a clear name, types that could be shared, and forms that must stay for the file to match. Useful for naming and cleanup.

Remove a note when it is settled. Add one when you find something you can't resolve.

## libs/C3/src/actor/act.c

- `void*` parameters of ACTBuildBoneChainMatrices (all three) and ACTBuildBoneMatrices (the second) come from code generation; the original parameter types are unknown.
- ACTBuildBoneMatrices uses `parentMtx` without setting it when the bone has no parent or does not inherit. The target does the same.
- The 0xFFFF "no file" value of `geoFileID` and `skinFileID` has no enum or constant.

## libs/C3/src/anim/animPipe.c

- The target has one 48-byte sIdentityQuat0 symbol covering the three identity quaternions. objdiff marks about eight `lwz 0x10-0x2c(r31)` rows in DoScaleAnimation because of it. The report and the sha1 check are unaffected. A symbols.txt split for sIdentityQuat1 and sIdentityQuat2 would clear those rows.
- DoScaleAnimation never reads `blendScale`, its fourth parameter. ANIMTick passes its own second parameter there (`Actor.blendScale`) and uses it nowhere else.
- github.com/doldecomp/dolcp-apr2001 has the April 2001 version of this file. It has no licence, so it was not opened or used here.

## libs/C3/src/control/frustum.c

- setCullFrustum builds an off-centre perspective matrix. minZ and maxZ are view-space z, so callers pass negative numbers and minZ is the far plane.
- checkPlaneIntersection takes `face` as Vec*, but the body indexes it as a four-element array. That matches the target, so it is left as is.

## libs/Dolphin/src/os/OSExec.c

- Reference: doldecomp/ttyd libs/dolsdk2004/src/os/OSExec.c (same text in TeamOrre/xd-decomp and ACreTeam/ac-decomp), ported with SDK_REVISION >= 1 (no OSGetTime timeouts).
- lbl_8010BFC0 is the "2004/02/01" string literal in IsNewApploader and lbl_803CB920 the "%d" literal in __OSBootDol; symbols.txt keeps dtk's labels for both.
- CachedApploaderAddr is a function-local static `apploaderPosition` in the reference; kept at file scope under its existing name.

## libs/HVQM4/src/hvqm4dec.c

**Build**

`mw_version="GC/1.2.5"`, no extra flags (auto-inlining is on).

**Before editing**

- `getBit` is the only bit reader. Its `next` local (the byte read at a refill) sets the saved registers of
  fn_800E46D4: without it `seq` takes r31 where the target has r19.
- decodeHuff is inlined where a function calls it directly (Ipic_BasisNumDec, decode_PB_cc) and called with `bl` from
  inside the inline helpers. decodeSymbol is the same loop without the `value` local; GetAotBasis, GetMCAotBasis and
  the run lengths of decode_PB_cc need it.
- fn_800E20A0 and fn_800E2310 have their 16 multiply-adds written out. A loop makes them small enough to inline.
- fn_800E46D4 keeps the macroblock's type and mode in two HVQM4RunDecoder locals, as fn_800E423C does. The target only
  shows that 13 to 20 bytes of locals without a register are declared ahead of the cursor array; the two structs are
  the fit where every local is used. Two unused structs, or four unused s32 locals, give the same bytes.

**Reference**

The same library version is decompiled in github.com/PattyTrish/unending-occlusion (`src/hvqm4dec/hvqm4dec.c`, Eternal
Darkness, CC0), adapted from github.com/projectPiki/pikmin (CC0), which has a later version with a 32-bit bit reader.
Built with this unit's flags, 20 of the 26 functions compared are byte-identical to ours; the other six have the same
length. github.com/Tilka/hvqm4 lists the function names of the debug SDK build (`symbols.inc`).

- Names: the reference has fn_800E10B4 IpicDcvDec, fn_800E2AB0 IpicPlaneDec, fn_800E2C18 _MotionComp, fn_800E32E8
  MotionComp, fn_800E3860 PrediAotBlock, fn_800E3E3C MCBlockDecMCNest, fn_800E423C spread_PB_descMap and fn_800E46D4
  BpicPlaneDec. The tables are lbl_800E82D8 mcbtypetrans, lbl_80328DA0 clipTable, lbl_80328FA0 divTable, lbl_80328FE0
  mcdivTable, lbl_803CC3F8 readTree_signed and lbl_803CC3FC readTree_scale. The renames need symbols.txt.
- fn_800DFDD4 is the IMA ADPCM audio decoder. movie.h declares it as (void*, void*, u8, u32, u32, void*); ours is
  (u8*, s16*, s32, u32, u32, HVQM4AudioState*), compatible at the ABI level.
- Mode 6 is the raw block path in IntraAotBlock and fn_800E3E3C. No HVQM4 mode enum is in the headers.
- HVQM4Stream matches the first 0x10 bytes of HVQM4Reader. In the reference the reader is a {stream, tree} pair.

## libs/Musyx/src/hardware.c

- lbl_803CC35C is a 4-byte .sbss flag that hwEnableCompressor sets to 1. No repo name.
- sndCos and sndSqrt are declared locally as f32(f32). snd_service.c defines `asm f64 sndSqrt(register f64 v)`, so the prototypes disagree. Proposal: one shared prototype in a snd_service header.
- Enum-shaped values with no enum: DSPvoice.state (0 off, 1 startup, 2 playing), the `changed[]` bit masks (0x1..0x800), the 0x80000000 ITD flag in DSPvoice.flags, and the smp_info.compType cases.

## libs/Musyx/src/hw_aramdma.c

- aramSetUploadCallback, aramAllocateStreamBuffer and aramFreeStreamBuffer are in our .o but not in the target. Their callers (hwSetSaveSampleCallback, hwInitStream, hwExitStream) are also absent from symbols.txt, so the original link dead-stripped them; the trial flip showed mwld strips them here too, and .text linked at the right addresses.
- aramTop is 8 bytes in symbols.txt (`.sbss:0x803CC3C0; size:0x8`), and the .sbss range ends at 0x803CC3C8. Ours is `static unsigned long aramTop`, 4 bytes. Either the 4 bytes are a dtk gap, or the object is 8 bytes. aramTop is `static` here but global in the target.
- aramStoreData's third argument points at the {aramBase, aramEnd, aramBase2} triple at SDATA_STACK+0x60C (s_data.c) and is indexed as u32[3]. The shared prototype in libs/Musyx/include/musyx/musyx_priv.h takes void *; a named type would need agreement with s_data.c and hardware.c.

## libs/Musyx/src/hw_dspctrl.c

- lbl_801133E0 (the compressor table, 21 runs of 160 values) keeps its placeholder: no upstream name is known; dspCompressorTable would fit next to dspCompressorOn.
- dspCompressorOn is a descriptive name (set by hwEnableCompressor, read as an on/off flag), not one from upstream MusyX.
- Compressor command words 0x8000 and 10 are unexplained.
- salDeactivateStudio, AddDpop, salReconnectVoice, salAddStudioInput and salRemoveStudioInput stay in the source: hardware.c's unused hw* wrappers call four of them, AddDpop is inlined into HandleDepopVoice, and the linker strips all five from main.dol.
- The readability pass (enums and names for literals such as the AX mixer-control bits and sample formats) has not been done.

## libs/Musyx/src/hw_volconv.c

- `musyx_vol_tab`, `pan_tab`, and `pan_tab_dpl2` are local names. The original symbol is `lbl_80114E38`.

## libs/Musyx/src/s_data.c

- `SDATA_STACK` is a linked list through `next`, headed by `lbl_803CC330`, with `lbl_803CC32C` as the stack groups are pushed to. Only one stack is ever set up in this unit. `lbl_803CC328` and `unk4` (-2) have no reader here, so they keep their placeholder names.
- Enum-shaped values with no enum: the `dataType` argument of InsertData (0 macro, 1 sample, 2 keymap, 3 layer, 4 curve) and `GROUP_DATA.type` (0 song group, 1 FX group).

## libs/Musyx/src/snd_midictrl.c

- Enum-shaped values with no enum in the headers: the controllers without a SND_MIDICTRL_ name (6 and 38 data entry, 11 expression, 31 and 79 filter, 96 and 97 RPN decrement and increment, 100 and 101 RPN number, 160 to 164 the ex-controls), the dirty-flag masks in inpGet*, CTRL_SOURCE.combine (0 set, 1 add, 2 multiply, 3 subtract, 0x10 variable) and the 0xFF "no channel" sentinel.
- The INP_RPN_ macros and inpDefaultLPFLowerFrq / inpDefaultLPFUpperFrq are our names, taken from the fields they set.
- inpSetRPNLo and inpSetLPFDefaultRange have no address in the game: they are inlined, and mwld strips the standalone copies. The inlined copies match.

## libs/Musyx/src/stream.c

- `lbl_803CC294` is one 8-byte object, a u8 at 0x0 and a u32 at 0x4. Only streamInit touches it (it clears both), so its purpose and names are unknown.
- Enum-shaped values with no enum in the headers: STREAM_INFO.state (0 free, 1 starting, 2 playing, 3 allocated but inactive), STREAM_INFO.type (0 PCM16, 1 ADPCM), SAMPLE_INFO.compType (2, 4), and the stream flags 0x1 (ADPCM), 0x10000 (don't activate on allocation) and 0x20000 (no automatic flush).
- SetHWMix and the sndStream* functions have no address in the game: mwld strips them from the DOL as unreferenced. They are unscored, so their code is unverified.

## libs/Musyx/src/synth.c

- The `0xFF` literals in `synthFXStart`, `synthInit`, `synthAddJob` (the `0xff` jobTabIndex sentinel) and `synthAuxAMIDI` are "no value" sentinels. No enum was found in the headers, so they stay literals.
- `id & 0xC000` in synthStartSound selects the sound type (0 macro, 0x4000 keymap, 0x8000 layer). No enum exists.

## libs/Musyx/src/synth_vsamples.c

- Six functions in the .c have no target asm (`sndVirtualSampleAllocateBuffers`, `sndVirtualSampleFreeBuffers`, `sndVirtualSampleSetCallback`, `vsARAMDMACallback`, `sndVirtualSampleARAMUpdate`, `sndVirtualSampleEndPlayback`). They are unreferenced and dead-stripped from the linked DOL.
- Enum-shaped values with no enum in the repo, left literal: `smpType` 5/6, `VS_BUFFER.state` 0-3, callback reason 0-3 (start, update, end, ARAM DMA done), and the `0xFF` no-buffer sentinel in `vs.voices`.

## libs/Musyx/src/synthdata.c

- dataAddSampleReference uses `sdir` and `tab` without a NULL check, so a sample ID that is in no directory, or only unreferenced outside `dataLatestSDir`, dereferences NULL. The target does the same.
- `dataLatestSDir` is our name for the directory given to the latest dataInsertSDir (or an earlier one passed again). MusyX's own name is not known.
- The `dataMacMainTab` loops keep a bare 512: `(s32)ARRAY_SIZE(dataMacMainTab)` drops the loop-entry test in dataInit (89.54).

## libs/Musyx/src/synthmacros.c

- Enum-shaped values with no enum in the headers: the macro opcodes in macHandleActive's switch (0x00-0x71), the SYNTH_VOICE.cFlags bits, the op and cmp selectors of mcmdVarCalculation and mcmdIfVarCompare, the trap event index (0 key off, 1 sample end, 2 message), the hwSetADSR mode (0 linear, 1 DLS, 2 DLS from controllers), the 0x80000000 "no scale" ascale/dscale value, and the 0xFFFF loop, curve and sampleId sentinels.
- CHANNEL_DEFAULTS (libs/Musyx/include/musyx/musyx_priv.h) is a packed 9-byte record: macHandleActive and inpResetChannelDefaults access words at 0x1 and 0x5, and snd_midictrl indexes its tables with mulli 0x9. The header expresses it with pack(push, 1).
- mcmdPitchSweep, mcmdSetPitch, mcmdSetupLFO and the other static mcmd functions with no target symbol are inlined in macHandleActive; mwld strips their standalone copies.
- The two gotos stay. Structured forms measured: mcmdLoop's skip label 92.71-97.94, mcmdPortamento's init_port label 75.22-82.69 (duplicated block, inline helper, reordered cases, block after the switch).

## libs/Musyx/src/synthvoice.c

- No symbol in the target for `voiceBlock`, `voiceRemovePriority`, `voiceInitPrioSort` and `voiceInitFreeList`. All but `voiceBlock` are static inline here. `voiceBlock` is declared in `libs/Musyx/include/musyx/synth.h` and called by `stream.c`, so its home in the original is unclear; the DOL linker strips ours.
- Enum-shaped sentinels with no enum: `0xFF` list index and midi sentinels (`voiceList`, `voicePrioSortVoices`, `midi`, `midiSet`) and the `0xFFFF` root sentinel in `voicePrioSortRootList`. Left as literals.

## src/game/animation/animation_dispatch.c

- Enum-shaped values with no enum: the body-check states in `AnimSlot.state` (0, 4, 8, 9) and the animation IDs 0x1A / 0x1B, 0x21 and 0x23..0x25.

## src/game/animation/animation_init.c

- Enum-shaped values with no enum: the animation IDs 0x69..0x74 that ignore the fielder's throwing hand in fn_3_24ADC, and the script bytes 0xFD (random extra delay) and 0xFE (end of list) in fn_3_24F24.

## src/game/animation/scene_effects.c

- In the contact word effect table, identify the file role for each index. The table has 44 offsets. The model table has seven entries. The loader assigns six model slots and ten effect entries.
- The star hit overlay uses the first actor in slots 0 through 8 with a matching pitcher character ID. Check the actor order when two slots share an ID. A matching model with both draw flag bits 0 and 3 clear makes the overlay transparent.
- The batter trail checks slots 0 through 12. At game.rel .text+0xC017C the loop selects the first actor whose character byte at +0x252 matches the batter ID. The trail uses part 25 from .data+0x11614. The halfword at actor +0x162 + 2 × part is a bone index. Index 0xFFFF skips the sample.

## src/game/ball/ball_fielder_collision.c

- checkFielderCollisionPotential: the copy inlined into processBallFielderCollision uses the target's or./beq/li idiom. The standalone function needs the full 0/1 normalize, and the log marks this as an inliner-context difference. No single source form matched both.
- The log's rodata-label rows (anonymous @N vs lbl_3_rodata_XXXX) predate the report, which now shows .rodata 100%. Recheck before acting on them.

## src/game/ball/ball_physics.c

- ballBounceConstants (.data 0x4388, 7 stadiums of 0x14 bytes) has no header declaration. Field layout: +0x00 y1stBounceSpeedKept, +0x04 yOtherBouncesSpeedKept, +0x08 x1stBounceSpeedKept, +0x0C xOtherBouncesSpeedKept, +0x10 rollingSpeedKept. lbl_3_data_4414 is one row of the same type.

## src/game/ball/ball_visuals.c

- The local storage at .bss+0x16AC..0x1727 has no known references. The trail table passes the address at header + 4 + 0x20 * index to SetDisplayStateTexture. Its byte at +0x0D is wrapT in TextureBody.

## src/game/baserunning/runner.c

- Identify baseRoundingState values 1 and 2. The overrun stage uses a separate enum.
- running_updateForceStatus and ccs_updateRunnerAngles stay calls because they are just over the inlining limit of 30 statements. A shorter form of either is inlined into its caller.
- Identify the signed byte at g_RunningLogic +0x1F. The runner sets it to -1 at the start of a play.
- GameScoresControlsStruct 0x9C is an s16 RBI counter, reached through `_pad_50[0x4C]`. Not modelled.
- tagUpInd is compared against 3 in four places, but TAG_UP_TYPE defines only 0..2. The enum is incomplete. No value invented.
- Session 1 note: running_transferRunnerToNextIndex writes order[4] on a four-int array. Later logs do not revisit this.

## src/game/batting/at_bat_results.c

- Enum-shaped values with no enum: infield-fly state 2 and the base numbers.
- `DETAILED_RESULT` follows Ghidra's atBatResult except where the code says otherwise: 0xA and 0xF are hits whose base is not settled (Ghidra: fielder's choice), and 0x14 is a force at another base with the batter safe at first (Ghidra: ground ball, out on the batter).

## src/game/batting/batter.c

**Forms that stay**

- `#pragma dont_inline` on calculateIfHitBall: without it `-inline auto` inlines the function into ifSwing and ifBunt. It has 27 statements and needs 31, so it is short by 4 (cost 219). Tried with the pragma removed: a single-expression interpolation, a helper for the interpolation, one test for bunt and hittable frame, a positive reach test, and locals for the offset and for the charged swing.
- `goto haveLaunchAngle` in calculateVerticalAngle: a second Barrel Batter test in place of the jump makes the function longer.
- `goto buttonHeld` / `buttonReleased` in batterHumanControlled: two conditions share each block.
- calculateVerticalAngle, batterInBoxMovement and batterHumanControlled write out selectBattingInput: the inline changes the registers (22 lines in calculateVerticalAngle in every declaration order tried) or the order of the code.
- `f32* p = batPositionOffsets` in batterUpdateChargeAndSwing: reading the array directly changes atBat_batter too.
- hitTrajOptions keeps one array of four options: two pairs change the index arithmetic.

- g_Batter `_8C`, `_95` and `_9C` are only ever set to 0, but the code reads them.
- `lbl_3_bss_34` is keyed off after a captain star swing and never set.

## src/game/batting/batter_ai.c

**Forms that stay**

- batterAIPlanNextPitch writes out the steal roll (`do { } while (0)`): an inline shared with batterAIRollSteal swaps registers (26 lines) in every declaration order.
- batterAIControlled writes out batterAIBuntDecision: the shared inline comes out shorter.

## src/game/batting/charge_effects.c

**Forms that stay**

- The `do { } while (i-- != 0)` loops: `for (i = 1; i >= 0; i--)` changes them.
- The unused `sin()` call in applyChargeAnimationEffect is in the original.

## src/game/batting/star_hit_sprites.c

**Forms that stay**

- updatePitcherChargeEffect stays a call because it is just over the inlining limit of 30 statements. The two early returns at its end count towards it.

- The end of updateAtBatEffects is spawnContactWordSprite from ball_visuals.c. If the two files were one, a call would inline there.

## src/game/camera/camera.c

- Enum-shaped values with no enum: `_0015` (0 or 1) and camera_getViewPathAngles's first argument, which picks the view angle (0 the yaw, unwrapped across the half turn; 1 the pitch).
- `#pragma dont_inline` on bOD_Cam_liveBall: without it the function is inlined. It has 30 statements and needs 31. Only a repeated `return;` or a local used once adds one, so the pragma stays.

## src/game/camera/camera_script.c

- Check camera tracking in a replay with cloned Bowser or Petey. The table at game.rel .data+0x3B4C holds 54 part IDs. Character 9 uses part 78. Character 38 uses part 52. The other 52 slots use part 9. Slots 0 through 8 use the fielder ID at +0x17A. Slots 9 through 12 use the runner ID at +0xE2. If the model has no bone for the selected part, the camera retries with part 4.
- CamSpline is embedded in CamScript at 0x1C. camSpline_sampleCurve builds its samples: control points from the script keys at CamScript +0x9C, steps per segment from the table at +0x128, B-spline weights when curveType is 0 and Catmull-Rom weights otherwise. The meanings of its fields at 0x08, 0x24 and 0x2C to 0x44 are unknown. Nothing in this file sets curveType to anything but 0.
- The readability pass was not recorded per function. Check each function before relying on it.

## src/game/challenge/star_missions.c

- The retail target lookup sets found only when a matching character has a nonzero flag limit. An explicit FALSE initializer changes two instructions in shouldScoutMissionBeEnabled. Keep the existing behavior for matching. Do not assume a defined result for a missing target.

## src/game/fielding/fielder.c

- Identify the standingStillInd and clamberStatus values used by updateFielderDirectionFacing. The field types are bytes.
- divingCatch shares one dash ownership check across failed attempts. Duplicating that check at each exit scores 92.99%.
- runOffBaseOverride keeps the two shared exits. A loop break followed by a base check scores 25.89%. Testing the mound first scores 80.93%. Inlining only the mound exit scores 81.52%.
- Position codes in battingOrderAndPositionMapping carry +10 and +20 offsets (resetInMemFielders, line ~840 too); enum-shaped, no enum exists.
- Header types read by initFielders were checked against the target (full-build report per change): lockoutDuration u8 (s8 drops 18 matched fielder/fielder_ai functions), teamAIInd u8 (s8 drops 11 across 3 units), home/awayTeamBattingInd int (u32 drops ~20 per field), aiLockoutExtraFramesRange u8 (s8 adds extsb); fielderLockout s8, rosterLoc_skippingCap s8 and range as u8[4], u8[2][2] or a {min,max} struct all compile identically, so they stay as declared.
- fielderAutoMovementCode values (0, 1, 2, 7, 8, 9, 10, 11 in fielding_reassignBaseCoverage) are enum-shaped; no enum exists.
- `#pragma dont_inline` on updateFielderValuesSubFunction3_empty: the function is empty in the target, so nothing shows what kept it a call. The original body probably compiled to nothing but had over 30 statements or a cost over 512.
- Several functions here are close to an inlining limit (docs/matching/inlining.md, "How MWCC decides"). setFieldersAutoCoordsToStartingPositions has to cost at most 512 and minigameDashUpdateFieldingVals more. fielderAI_sendClosestToBall and assignFielderToPresetLocation have to keep at most 30 statements and cost more than 512, which keeps liveBallUpdateFieldingValues, aITeam_sendCornerOutfieldersToPresets and setDeepFlyCornerOutfielderPresets calls.

## src/game/hud/hud_scoreboard.c

- The result HUD at game .text+0x94760 reads the first byte of each captain pair in .data+0xF430. All 12 retail pairs are 00 01. Other HUDs read the second byte. The variant is a separate 16.16 frame.
- The scout HUD sign-extends the achieved byte at .text+0x94D3C. Keep the shared storage unsigned. Changing the shared field to signed moves a load in assignScoutFlagRewardToTarget.
- HudScene unk1A (rows shown) and unk1C (copied from g_HudEventQueue._07; 2 skips the row loop) have no names yet.

## src/game/match_setup/match_transitions.c

- Enum-shaped values with no enum: the object slots 9..12 passed to releaseAnimObject and loadRunnerActor (one per base runner), and slot 12 in championshipScreen_loadCaptain.
- `g_MatchHudState[0x9A]` / `[0x9B]` are per-transition step counters and `[0x9E]`, `[0xA0]`, `[0xA2]` are s16 character IDs. `g_MatchHudState` is still a byte array here.

## src/game/match_setup/versus_screens.c

- g_pCutsceneState is a pointer to the VsScreenState struct (declared only in this .c). The symbol size 0x288 is probably the pointee size.
- g_Scores._pad_AC is a real u8 field (also used by batter_ai.c). Rename proposal: not applied, because it touches another unit.
- Naming proposals, not applied, medium confidence: cutscene_crossfadeTask is the camera fade-out draw process; cutscene_holdPictureTask is the matching fade-in; cutscene_moveActorsToTargets is per-entry logic for the vs, star-chance and homerun screens.

## src/game/minigame/barrel_batter.c

- Only offsets 5 and 6 in g_SimulationControl have known uses here.
- bB_barrelConsts[2] sets the X and Z hit boundaries. The physical half-width is unconfirmed.
- The meaning of GAME_STATUS_MINIGAME_NEW_ROUND (0x19) is uncertain.
- Sound IDs 0x2E4 and 0x2E5 depend on the Y coordinate of the barrel.

## src/game/minigame/chain_chomp_sprint.c

- Confirm names for the Chomp states and the runner hit states in `ChainChompSprintStruct`. The item-selection code uses item states 2 through 4.
- Identify the 14 cases of `ccsAI[i].state` before assigning names to the AI states.
- `#pragma dont_inline` on ccs_updatePowerupOnField: without it the function is inlined. It has 26 statements and needs 31 (cost 229).

## src/game/minigame/minigame_effects.c

- `MG_BOMB_PARAMS_BURST` and `MG_BOMB_PARAMS_RING` are repo-invented names for the two 10-entry blocks of `piranhaPanic_bombExplosionParams`. The rows need enum-typed constants to match. The original names are unknown.

## src/game/minigame/minigame_framework.c

- The skipped slot in minigameCharSelectUpdate has a separate jump to the loop increment. The readiness assignment reproduces that branch. It has no observable result. The original expression is unknown.

## src/game/minigame/minigame_models.c

- Actor slot 0xE9 is the first of the four pipes (mm_SetPipeFrame, the loop over 0xE9 + i, mm_LoadModelAsset and FX(0xE9)). No name exists for the slot base or the pipe count, and mm_pipeTextureFrames maps pipe 0 to 3 to a mesh frame with entry 4 as the fallback. Enum-shaped, none invented.
- Star Dash dispatches Thwomp states 1 and 5 to Hover and Rise. The shared header has no corresponding enum.
- The machine recoil float uses .bss 0xB6BC. The word at 0xB6B8 and the 64 bytes at 0xB6C0 have no direct references.
- The .rodata split ends at 0x3448, but the last 4 bytes are zero padding that the object does not emit, so objdiff scores `[.rodata-0]` 99.35 while the section is 100%. The linked build passes the sha1 check. Ending the split at 0x3444 would clear the row.
- `#pragma dont_inline` on mm_LoadBobombDerbyModels: the function costs 420 and needs 513, or 31 for each of its three calls to mm_LoadModelAsset (cost 115). The other loaders cost more than 512. An inline for the three allocation lines and PM_ENTRY(i) in mm_LoadModelAsset gave 443.

## src/game/minigame/star_dash.c

- sD_UpdateStar reads the sweep start's Z (`probe.src.z`) through `hit`, past its end. The compiler gives such a read no alias, so it is scheduled after the reflection's stores, as in the target; `probe.src.z` itself is tracked and scheduled early. The developers' exact spelling is unknown.
- sD_UpdateStar passes STAR_MISSION_MINIGAME_EVENT_CHAIN_CHOMP_SPRINT (3), the same event chain_chomp_sprint.c sends, so the enum name may cover more than one minigame.
- The unreferenced `.bss` block at `0xB784` reaches chain_chomp_sprint.c's start at `0xB790`. Its last 8 bytes could be the start of that unit instead (docs/splits.md, fifth pass).
- `#pragma dont_inline` on sD_FireBarZone: without it the function is inlined. It has 23 statements and needs 31 (cost 95). An else-if chain is still inlined, and a result local changes the code.

## src/game/minigame/toy_field.c

- The exact names of slot events 0, 3, 4 and 5 and the special score rows 20 and 21 are unknown.

## src/game/minigame/toy_field_hud.c

- The direction codes in `dir` (-1 none, 2/5 + 1/2) and the `4` argument to getCharacterPartPosition have no enum.

## src/game/minigame/wall_ball.c

- Identify `WALL_BALL_AI_STATE_UNKNOWN_9` in `game/minigame/wall_ball.h`. The throw types already have names in that header.
- The wall state byte at +0x28 takes values 0 through 4. States 1 and 2 both lead to 3 (standing). A hit changes 3 to 4 (broken). These states lack an enum.
- The sound IDs in `callSfx(0x2E1)` and `callSfx(0x2F4)` lack names.
- The special wall positions at 0x1A7C and 0x1A7D behave as an array. The shared header still exposes two scalars. Check the other consumers before adding an array view.
- The seven walls use a stride of 0x2C. They are `WallBallWall` in `wall_ball.h`; nothing reads +0x2B.

## src/game/practice/guided_practice.c

- `practiceCompletionMenu_actions` is two 5-byte rows (entry count, then four action codes) and is typed that way. symbols.txt sizes it 0xC, which includes two bytes of padding before `guidedPracticeThresholds`; `.data` stays 100%.
- Enum-shaped values with no enum: the pause-menu states written to `pauseControl.state` (4, 6, 0xA, 0xC) and the action codes 0..3 in `practiceCompletionMenu_actions`.

## src/game/replay/replay_inputs.c

- `#pragma dont_inline` on useReplayInputs: without it the function is inlined. It has 23 statements and needs 31, or a cost of 513 (now 488, so 25 short). A helper for the stick magnitude changes the code. A helper for the restore makes replaceGameStructs_postReplay inline where the target calls it.

## src/game/sound/m_sound.c

- include/game/sound/m_sound.h, struct SoundCrowdEffects: `_0C` is commented `/* 0x08 */`. It should read `/* 0x0C */`.
- sndEmitter (.bss 0x2138, owned by another TU, declared extern here): the 0x64 gap at 0x1FD0 and the 0xA0 tail at 0x2098 are sized, but their contents are unknown.
- Magic values with no named constant: 0x3f and 0x7f as sound-control arguments, the 0xa0 time argument in fn_3_903B8, the 3000 default in fadeOutMusicOverFrames, 0xff as a volume in fn_3_902FC, and the 0-4 replay command states in processStreamCommandQueue.
- someCountDown (0x33, u8) is named from store order, not confirmed.

## src/game/sound/sound_bank_loading.c

- `sound_crowd_EffectsStruct._2C` is the load step counter and `_2D` the character being loaded; neither is named.

## src/game/stadium/sta_c0.c

- bss base lbl_3_bss_9F38. Statics are declared in reverse address order: 9F38 u32 (unused), 9F3C seaScrollDelay, 9F40 emitterID, 9F44 seagullEmitterID, 9F48 noiseTex, 9F4C noiseTexObj, 9F6C emitterPaused, 9F70 marioSeaMorph (0x5C).

## src/game/stadium/sta_c1.c

- CastleFireObj.pos starts at 0x9C. StadiumObject.pos starts at 0xA0. Check which other hazards use the earlier offset.
- Identify body part 4 in getAnimationCollisionOffset. The game status enum does not name 0x29.
- Check hazard types 4, 5 and 6, animation frames 0x19 and 0x1A, and the resource offset 0x3C4.

## src/game/stadium/sta_c2.c

**Note**

objdiff's function view still marks four loadWarioPalace rows that touch palaceFirstNadoRing and palaceNadoRingCount, which symbols.txt lacks; report.json and sha1 are unaffected.

- `currentStarSwing2` is compared to raw 3, 4, 0xB and 0xC. No enum covers 0xB or 0xC.
- PalaceChompState names (asleep, awake, waking, stalking, attacking, hopping home) are Ghidra guesses. The values match chomp_update's switch.
- Zone bit names customZMode, zCompare, zAlways, zUpdate and the `_90b1` bit name are guesses.
- PalaceStarActor `_1A` is unnamed.
- Inlined chainChomp_initChains and palaceNado_reset copies in loadWarioPalace use `@NNN` rodata names where the target uses `lbl_3_rodata_*`.

## src/game/stadium/sta_c3.c

- Confirm whether `plantType` at +0xC8 is the field Ghidra calls `activePlantType`.

## src/game/stadium/sta_c4.c

- The spray pause flag ends at .bss 0xB665. The use of the next four words at 0xB668 is unknown.
- The loader sets objectCount to 52. The placement table holds 50 entries. The last two group reads overlap the object type list and first camera slot.
- The first group reads the entries before boxObjectStarts and hazardData. Confirm how the cleared allocation groups all four arrays.

## src/game/stadium/sta_c5.c

**Jungle draw order**

At game.rel .text+0xF6154, the first shadow test reads byte +0x9D from the incoming view address. At +0xF61F0, the loop sets the base for the next object. The only caller passes the view from getCameraByMode(0). The first read, if the last object has a shadow, is at cameras[1].proj + 0x35 in bytes. It does not identify a stadium object. Keep the incoming address until the loop advances.

- Identify the enum names for the Klaptrap and cannon states.
- `act` in loadDKJungle holds one actor for one call. Writing boneParam through it as well drops the function to 99.07%, so the second statement calls getJungleActor again.
- `barrelBase` is always 0. The barrel loop indexes with `barrelBase + i` in the way the Klaptrap loop uses `klapAnim + i`.

## src/game/stadium/stadium_draw.c

- drawInningScores walks the two byInning rows with `s16* runs[2]`, indexed 2 and 21 from `(s16*)&g_Scores`. The original spelling is unknown. The spellings through the struct fields (`&g_Scores.scores[t].byInning[i - 1]`) scored 93.78 to 98.64.

## src/game/stats/stat_tracking.c

- The value 4 of `runnersTargetedWhileBatterForceable` has no name. `update_runnersBeingTargetedWhileBatterCanBeForcedOut` sets it when the targeted runner is safe or has scored and the batter is safe and unforced. A later call can change `REACHED_BASE_TBD` to `REACHED_BASE_FIELDERS_CHOICE_ERROR`.
- MVPPointWeights at game.rel .data +0x60F8 has ten byte weights and two trailing zeros. The byte at +3 gives five points per unit of StatisticsBatter._22. Its meaning remains unknown.
- On a tie the retail MVP routine leaves the roster side at -1. At .text +0x75AF4 through +0x75B0C it uses a random side for the captain slot but reads the character from the preceding 0x5A0 bytes. Check whether this initial choice can affect the final award.
- winningPitcher reads the winning side's starter through `readStarter` and writes the unchanged byte back after the relief-pitcher loop. Both are needed for the match; the original source shape behind them is unknown.

## src/main/challenge/cap_application.c

- `ChallengeState.gamesPlayed` (0x42EC): menus increment it (challenge/challenge_common.c) and reset it (challenge/challenge_board.c). Its low byte selects the stat bonus (values 0..4, enum-shaped, no enum).

## src/main/challenge/challenge_progress.c

- The first test of recruitmentStatus in the second pass uses the last character from the first pass.

## src/main/effects/ball_water.c

- Names kept as placeholders. updateFielderSplash is the fielder's water splash (the standing, Toad and ordinary-step cases). `smallSplashCharacters` is the small characters and `lowSplashThresholdCharacters` the same list again for the Toad foot height; `largeSplashCharacters` is the large characters, `noSplashCharacters` the floating ones that never splash, `highSplashThresholdCharacters` a one-entry list holding CHAR_ID_NONE.
- List sizes: the loops use 5 entries of `largeSplashCharacters` and 3 of `noSplashCharacters`, and the bytes after them are zero alignment. `noSplashCharacters` is still `[8]` in the source because symbols.txt and the .sdata split say so. With `[3]` here, symbols.txt sizes 0x5 and 0x3, and the .sdata split ending at 0x803CB8CB, every section is 100% and all four hashes pass.
- The foot nodes (0x23, 0x1F) and footFlags bits (4, 2) are named A and B: which is left and which is right is not established. scene_effects.c sets the same bits from nodes 0x22 and 0x1E.
- loadDefaultMinigameRecords (resets the mini-game records `g_MinigameRecords` from default tables) has no tie to this unit's code: no shared literal pool, and its tables are in the first .data block (0x800E869C-0x800E8AA8), not this unit's .data. Placement here is the default rule only (docs/splits.md, 2026-12-10); it may belong to its own unit or to minigame code.
- `MinigameRecords` is typedef'd both here and in src/game/minigame/minigame_framework.c; it belongs in include/game/minigame/minigame_framework.h.

## src/main/effects/dust.c

- The FootDustData fields phase, end, period and limit are named from how the frame is compared and reduced. The names are inferred.
- Left as literals: animation ids 0x12 and 0x48, node 4, and byte +0x25D.
- Not done: a symbols.txt split would make the .data row 100%. `defaultDustParamsData` goes from 0x170 to 0x50. Objects are added at 0x800FC770, 0x800FC77C, 0x800FC788 and 0x800FC794 (0xC each), and at 0x800FC7A0 (0xF0).

## src/main/effects/dust_window_effect.c

- onFireOffsets is 163 words of zeros. It is modelled as 54 EffectOffset entries plus one pad word, and forced into .data with an explicit section attribute.
- spawnOnFireEffect has no named caller. It is probably reached through a function-pointer table.

## src/main/effects/foot_effect.c

- The animation IDs in the two switches have no enum.

## src/main/effects/hand_foot_effects.c

- HandEffectParams (0x50 bytes at knockbackDustParamsData, texture at 0, colour at 0x40) is an inferred name.

## src/main/effects/particle_effects.c

- Particle group type ids (0xF, 0xC, 0xA, 9, 6, 5, 4, ...) and priorities (0x80, 0x11, 0x12, 0x10) are enum-shaped; no enum exists.
- ParticleNode field names beyond pos/vel/acc/size/color are guesses from use; _28.._34 are unknown. The type-9 and type-0xA groups have no payload struct (raw +0x18/+0x24/+0x30/+0x40).
- `((u8*)&g_d_GameSettings)[0x55]` has no named field.
- screenBlurState (updateFireworkLight) is the fog/lighting block that debug/character_viewer.c views as a local `DbgFog`; no shared type.
- spawnChargeParticles and spawnParticleRing take s32 where callers pass pointers.
- `#pragma dont_inline` on randomDirectionInRange: without it the function is inlined. It has 29 statements and needs 31, or a cost of 513 (now 400). An `if` in place of the `?:` for the elevation changes the code, and so does particleCos.

## src/main/effects/slide_effect.c

- The colour table surfaceDustColors is the same table that spawnSlideDust reaches as slideDustParams+0x1EC. The split between units needs checking.
- The symbols.txt split is not applied: walkDustParams (0x198) becomes 0x50 plus objects at 0x800FC8E0 and 0x800FC930 (0x50), and 0x800FC980 and 0x800FC9D4 (0x54).

## src/main/effects/terrain_effects.c

- `.sdata2` scores 66.67% in objdiff: our 0.5f pool is 4 bytes and dtk sized `lbl_803CC8D0` 8. The linker's alignment fills the tail, so the unit links and all four sha1 checks pass.
- flareBurstEffect is spawnActorFlareBurst inlined: it repeats the flag test, and spawnActorFlareBurst's counter is its own local while flareBurstEffect's comes from an inline. At `-inline auto` a later function is not inlined, so `spawnBoneBurst` repeats the body. With `-inline deferred` (the flag mb_subfunc.c, sound.c and particle_effects.c use), the functions in reverse address order and flareBurstEffect simply calling spawnActorFlareBurst, the whole object is byte-identical to this one (.text, .data, .sdata2, extab, extabindex), and `findBurstBone`, `spawnBurstAtBone` and `spawnBoneBurst` are not needed. That is strong evidence for the flag but not proof, since the flag-free source also matches, so the flag was not changed. User to decide.
- The 0x27C-byte animation object still has a private struct in each file that uses it.
- The first argument of runAnimEffectOfType (the characterAnimEffectTypes byte) is a particle-type index, where 0xB means none.
- 0x80062F38-0x80063028 (magikoopaMirrorBoneCallback, setMagikoopaMirrorCallback) joined by the default rule. They fit here: setMagikoopaMirrorCallback installs magikoopaMirrorBoneCallback as `Actor.mirrorBoneCallback` and callers (challenge/challenge_map_models.c, model.c, character_viewer.c) call it beside setShyGuyMirrorBones, which sets `sBone.mirrorTurnAxis` on the same actor. No evidence against the split.

## src/main/file/aram_stack.c

- `aramStack` is an arena with two stacks of address and size pairs: `values1` grows up from 0x00804000, `values2` grows down from 0x01000000, and `tempValue` is the space left between them. The fields and functions still have placeholder names.
- `-common on` is the original's setting for this struct: it lies in the common `.bss` region (docs/common_bss.md, splits.txt) and `movie.c` reads it too.

## src/main/file/character_files.c

- Readability pass pending: fn_80021AC8, fn_80021ADC, loadCharacterSelectAnimFile, queueHandItemSecondPart, queueModelVariantPart, fn_80022620, updateCharacterFileLoad, fn_800229CC, fn_80022A24, waitForStadiumFile, fn_80022B68, fn_80022CB4, fn_80022D58.
- Placement: fn_80021AA0 (calls mcardInit, called once from system/main's boot sequence), fn_80021AC0 (empty, (port, state), called from the team-select menus) and fn_80021AC4 (empty) share nothing with the file loader; no data or field evidence either way. The mcardInit call hints at the memory-card code, not this unit (weak).

## src/main/file/disk_read.c

**Build**

DecompressDiskData matches with 7 inline `asm` instructions, approved by the project owner on 2026-12-21.
The unit builds with `-common on` because the split owns gDataDecompressorValues as common `.bss` (docs/common_bss.md);
`decompressThreadStack`, the thread stack, is `static`.

**DecompressDiskData**

The committed form has 7 asm instructions and no pragma or fake code. Keep the order of its locals: most other orders
don't match. What each asm line is for:

| asm | in C |
|---|---|
| `lis v` / `addi v` | `lis r3; addi r31, r3` |
| `mr r27, lookBack`, `subf src, r27` | r30 holds the distance and only r30/r31 are saved. The `mr` emits nothing: MWCC merges `lookBack` into r27, and naming r27 saves r27-r31. Without the `subf` reading r27 the `mr` is dropped. |
| `mtctr` / `bdnz` | `addic.` / `bne` |
| `subf bytesLeft` | register numbers only (8 diff lines); C with `#pragma global_optimizer off` |

Evidence that the original had some asm:
- The copy loop is an unguarded `bdnz` loop with a variable count. In mwcc-tools' gc2/src, rewriteunknownloopwithBDNZ
  (LoopOptimization.c) is the only C path to a variable-count `bdnz`, and it always appends the zero-trip guard. About
  6,900 C-loop compiles over all 19 GC compilers, many settings and 12 loop forms gave no unguarded one. In the game,
  only this function and 11 hand-written asm functions (C3 skinning, PSMTXMultVecArray, PSMTX44MultVecArray) have one.
- It is a C function: it has an extabindex entry, and an `asm` function gets none.

How much asm the original had is not known. These also match (all measured at 0 diff lines):
- A C pointer, `register DataVars *v = &gDataDecompressorValues;`, and one asm block for the rest with r0, r3-r6 and r27
  by number. An asm `bl` makes every volatile register live back to entry, so the C address load lands in r31. One
  assumption covers everything, but the unsigned compare idiom then had to be written in asm.
- The ReadBits calls and the if/else in C and the rest in asm (commit ef31624c).
- `#pragma optimization_level 2` and 4 asm instructions (lis/addi, mtctr/bdnz), with four locals that do nothing: at
  level 2 a local that is read before a call and used only by dead code keeps a saved register. Not used, because the
  locals are fake.
- 8 asm instructions with `addi r27, r3, 1` in place of the C `lookBack` (commit 99b4dd31).

Not evidence, though it looks like it:
- `lis r31; addi r31, r31`: at least 11 functions matched from plain C have such a pair, where every volatile register
  was taken. This function has no such pressure at entry.
- r28-r30 saved and unused: naming r27 in asm does it, and so can dead C values. 13 other matched functions save a
  register they don't use.

dead ends:
- Dropping the `(u8 *)` cast on BytesToRead without a pragma: about 13,000 tries, one register short.
- Any asm-free form. The best is 10 diff lines (level 2 and the fake locals): the address pair and the loop.
- `opt_unroll_factor_limit` and `register_coloring` are not pragmas GC 2.6 knows, so tests with them showed nothing.
- Removing `volatile` from DataWriteBottom and DataWriteTop in the header lowers the score.

- Format reference: no other GameCube decomp has this decompressor; nlopez99/mssb-decomp holds the same asm draft (the source of ours). The format is the game's own bit-stream LZSS, not Yaz0 or LZ10: 1-bit flag (1 = literal), 8-bit literal, N-bit distance + 1, M-bit length + 2, and a field that spans two words keeps the leftover bits as its high part. MSSB-Editor's `crates/mssb-core/src/lzss.rs` implements it.

- `compressedFlag - 1` in case 0 of ReadDataFromDisk looks like a compression-type enum. No enum exists in the repo, so it stays literal.
- Literals with no named constant: priority 0x1f, the detached flag, segment size 0x20000, align 32, and the 0x8000 read-window size.
- The header is also included by dvdsys.c, file/dvd_cancel_callback1.c, file/dvd_init.c and sound/sound_setup.c (scores now: .text 71.40, 100, 99.65, 100).
- `volatile` on DataWriteBottom/DataWriteTop (and ReadOffset, segmentCount) in DataVars: only this file touches the write pointers, so it is unproven whether another thread polls them; removing it costs DecompressDiskData about 1 point.
- fn_800A6870, aramWriteChunkCallback and fn_800A68D4 (gap functions placed by default) touch only the loader state g_DiskLoader (0x6D0, 0x6D8, 0x6F0, 0x714, 0x630 semaphore, thread2), never gDataDecompressorValues. The same state is used by dvdsys.c, which starts right after at 0x800A6900, and the two ARQ callbacks are passed only by diskChunkThread (file/dvd_init.c). They may be the head of dvdsys.c rather than the tail of this file.
- The byte at loader state 0x714 is a load-state value (0..4 here and in dvdsys.c); enum-shaped, no enum exists. 0x6D0/0x6D4/0x6D8 look like a retry reload count, a countdown and its enable flag; left as LS() offsets like dvdsys.c.

## src/main/file/dvdsys.c

- LoadState.cancel at +0x714 aliases a volatile u16, two u8 flags and two s8 bytes. The loader reads the state and completion as unsigned bytes. Other clients read completion as signed. The original type is unknown. See main_main_file_dvdsys.md for the state transitions.

**Resolution**

- Merging alone gave .bss thread2Stack 0, loaderFileInfo 0x1000, readThreadStack 0x103C (as the earlier probe predicted).
- Adding an unreferenced `static void createReadThread(void)` just before initializeDVDSystem, which passes readThreadStack to OSCreateThread, gave the target order thread2Stack 0, readThreadStack 0x1000, loaderFileInfo 0x2000. MWCC emits the function and mwld dead-strips it, so the DOL sha1 matches. A non-static version is stripped the same way.
- A version calling OSCreateThread made extab 96.55% (its own extab entry); a leaf body that only returns `readThreadStack + sizeof(readThreadStack)` has no extab entry (extab 100), with no pragma.
- dvdsys's old .rodata 99.67% was one byte of linker padding; lbl_800E7730 is now size 0x97 in symbols.txt (.rodata 100).
- The stripped function's real name and body are unknown; createReadThread is a guess that only needs to reference readThreadStack.

- lbl_802EAF80 is this TU's static pool. manageFileReadingProcess (dvdsys.c, earlier in .text) also uses it. So the original TU spans at least 0x800A6900..0x800A7AD8. The .bss ownership cannot be settled by this split alone.
- diskChunkThread and diskReadCallback belong with dvdsys.c: manageFileReadingProcess recreates the thread2 thread with diskChunkThread and passes diskReadCallback as its DVD read callback; all three use the same LoadState offsets (0x6C0..0x708) through the same `LS` macro. They also post ARQ requests with aramWriteChunkCallback/fn_800A68D4 (file/disk_read range) as callbacks. Supports merging the split, not a placement against it.
- LoadState.loadType (0x717) values 0..4 select the transfer mode (0/3 decompress paths, 2 to ARAM, 3 from ARAM, 1/4 plain read); enum-shaped, no enum exists.
- ARQ owner id 0x7D0 is a bare constant in dvdsys.c and here; no name exists.
- LoadState fields 0x630 (OSSemaphore), 0x63C (ARQRequest[4]), 0x6BC..0x6C8 and 0x6E4..0x708 are still addressed by offset (`LS` macro); naming them means editing the shared header and re-diffing every includer.
- The LoadState header gained readThread, thread2, driveStatusHandlers and _6D8. All other objects are byte-identical outside the debug sections.

- Merged with convert_path, dvd_cancel, dvd_cancel_callback1/2 and dvd_init on 2026-12-19; see main_main_file_dvd_init.md for the .bss order and the stripped createReadThread.
- The last byte of .rodata is linker padding; lbl_800E7730 is sized 0x97 in symbols.txt so objdiff scores it 100.
- LoadState.cancel at +0x714 has three views. flags[0] reads the unsigned loader state and flags[1] reads completion. Other callers read bytes[1] as signed. A halfword store sets both bytes. The original declaration is unknown.
- State 1 retries a read after a decode error. State 2 tracks a pending transfer. State 4 refills the stream. State 3 releases the pending block. Its trigger is unknown. These are loader states, separate from DVDGetDriveStatus().

## src/main/frontend/game_settings_init.c

- lbl_803C5EF8: only the first 8 bytes are written (zeroed).
- gameSettings (GameSettingsScreenState) has no named fields at 0x36, 0x3B..0x64, 0x65..0x6C; reached through the `GS` byte view, 0x3E as s8 (shared layout question with frontend/start_game, frontend/control_options_screen, frontend/game_settings_input).
- `inningSetting._pad_6[0]` is written 0; the byte needs a real field name.
- Enum-shaped literals with no enum: `g_Challenge.currentNode == 0x2A`, `g_d_GameSettings._06 == 2`, gameSettings.step values 1 and 3.
- Static_Stats_Tables.gameSettingsInitialized holds FALSE/TRUE (set FALSE in captain_select.c, TRUE here); unnamed.

## src/main/frontend/boot_scenes.c

- Enum-shaped values with no enum in the repo, left as literals: the state machine in item+0x34, scene ids in changeScene(1/3, ...), loadUIContainer id 0x16, boot-sequence step numbers, and the descriptor tag 0x16 (texture container id).
- DrawingSceneStruct fields +0x14 to +0x3C have no names. fn_80069B68, bootScenes_removeWhenResultRead, bootScenes_updateTitleScreen and fn_8006C088 use raw item offsets.
- symbols.txt sizes: BootSequenceFiles should be 0x10 with a 0x10 object at 0x801092D8; demoOverlayUIRecords should be 0x40 with a 0xC object at 0x801093B8. Until those change, objdiff shows the two .data rows at 66.67% and 86.86%.

## src/main/frontend/control_options_screen.c

- gameSettings (GameSettingsScreenState) has no named fields at 0x36 or 0x65..0x6C; frontend/game_setup_screen.c's SetUpSelection suggests mode at 0x36, selected[4] at 0x65, target[4] at 0x69. Readers sign-extend the 0x65 bytes (here, frontend/game_settings_input, frontend/game_settings_values), so s8 is likely. Typed fields (`u8` at 0x36, `s8 [4]` at 0x65 and 0x69) also give 100% here; adding them means rewriting the `unk33[...]` users (frontend/game_settings_values, menus/main_menu/title_screen).
- The input struct must be zeroed through a pointer local. A plain zero, `{ 0 }`, memset or an inline clear helper all lose the stores, so the original may have had another shape there.
- gameSetUpStep currentCharacterSelectProcess codes 0x30 and 0x2C have no CHAR_SELECT_PROCESS names.
- menuNumber[0], [8] and [9] hold the 0x14 and 0x6 values. These look like a menu-id enum, which the repo does not define.
- g_d_GameSettings._06 compared with 2 ("in game" per its comment) has no enum.
- playMenuInputSound ids (0x8, 0x4, 0x200), the sndFXStartEx id 0x1B7 and its pan 0x3F are literals. No SND_FXID names found.

## src/main/frontend/game_settings_input.c

- `MenuLabel` (menuHeaderScreens entries, label at +8, size 0x10) is declared locally here and in frontend/control_options_screen.c; it belongs in a shared header once the table is named.
- The gameSettings byte at 0x65 is read signed (s8) everywhere; a typed `s8` field would replace the `((s8 *)&gameSettings)[0x65]` view, but frontend/game_settings_values and menus/main_menu/title_screen index `unk33[...]` across those offsets, so the header was not changed (frontend/control_options_screen matches either way).
- Static_Stats_Tables._48B0 is only written here, so its purpose isn't known.
- Enum-shaped values left as literals: updateCharacterSelectProcessCode codes 0x2A, 0x2B, 0x30, 0x31; playMenuInputSound and sndFXStartEx ids; changeScene(0xF, 6); menuNumber 0x7 and 0x15; gs[0x34], gs[0x35], gs[0x36], gs[0x65] and gs[0x69] are unnamed.

## src/main/frontend/game_settings_values.c

- The gameSettings struct (include/main/frontend/game_settings_screen.h) has no named fields for 0x36 (mode flag), 0x37+port (last direction), 0x3B/0x40 (slot counters and their copies), 0x45/0x55 (4x4 per-port tables and their copies), 0x65/0x69 (per-port value and its copy). The unit reads them through the local `GS(off)` byte macro.
- Process code 0x30 (updateCharacterSelectProcessCode) is not in CHAR_SELECT_PROCESS; playMenuInputSound(0x2) is a sound id. Both stay literals.
- Unit boundaries are by default rule (docs/splits.md). gameSettings_noOp's only caller is in frontend/game_settings_update (the next unit); resetGameSettingsToDefaults's callers are in menus/main_menu/title_screen. All three functions work on gameSettings, which frontend/game_settings_screen defines. Nothing here proves which unit either function belongs to.
- gameSettings_noOp ends in a loop with no body (bound 4 in Toy Field, else 2); the body was presumably compiled out in the retail build.

## src/main/frontend/game_setup_screen.c

- Process ids 0x29-0x31 are not in `CHAR_SELECT_PROCESS` (that enum has 0x01-0x21 and 0x38-0x45). Left as literals; likely a game settings screen range.
- The gameSettings bytes used here sit in a SetUpSelection view struct local to this file: 0x36 mode (0/1), 0x37[port] flag, 0x3B[5] and 0x40[5] value tables, 0x45[port][4] and 0x55[port][4], 0x65[port] selected, 0x69[port] target. Placeholder names. The shared GameSettingsScreenState is untouched.
- gameSetup_finishChange leaves `selection` and `previousSelection` uninitialized, as the target does: on row zero the playing step compares whatever r8 and r9 hold. In case 0x30 gameSetup_startChange runs just before it; a retail check of 900 input states found the start step loads both values on every path, so r8 and r9 hold them in practice.
- gameSetup_init passes the first option-label frame as `i + 2U`. The target recomputes `i + 2` for each of the two calls; with matching signedness MWCC keeps one copy in a saved register. A cleaner source form that blocks the CSE would be better.
- The step helpers above gameSetup_update are named from what they animate; startProcess31/finishProcess31 (process 0x31) need a real name.
- Numeric element indices (0x106, 0x107, ...) have no enum.

## src/main/frontend/menu_graphics_load.c

- Unit ownership: no file-local data or statics. The pair shares g_TeamManagement bytes 0xCF69-0xCF6F only with team_management/team_management (sets scoutFlagHelpCloseRequested when the challenge resume prompt is dismissed); no other asm touches scoutFlagHelpInitialized/unkCF6A/scoutFlagHelpTextBlocks. scoutFlagHelpUIRecords (7 UIRecordDescriptors, 0xE0) is in the unowned menu .data block, so the real neighbours are still unknown.
- scoutFlagHelp_update sets scoutFlagHelpInitialized and unkCF6A together, the first time it runs. Nothing reads unkCF6A.
- text_initializeNewChannel string indices 0x1C1-0x1C4 (bank 0) and justify = 1 (center) have no enum.

## src/main/frontend/menu_header.c

- `menuNumber` (0x8034E978, 0x28 bytes) is typed as the `MenuNumber` struct in this unit only; every other unit declares it `u8[0x28]`. A shared header would let the others use field names (`[5]` closeRequest, `[0x24]` closing, `[0x26]` removeNow).
- `menuHeaderScreens` entries are typed `MenuScreenInfo` here and `MenuLabel` in other units; fields +0x0, +0x4, +0x6, +0xE have no names yet.
- Records 0-8 of `menuHeaderUIRecords` (banner, icon, label records) have no names; only the ticker records have defines.

## src/main/frontend/process_code_update.c

- The row count must stay a plain signed 14: `ARRAY_COUNT(gameSetUpStep.stepFlags)`, cast to s32 or not, drops the loop guard.

## src/main/frontend/set_menu_number.c

- `g_d_GameSettings._06 != 2`: the header says 1 is Menu and 2 is InGame, Minigame or Practice. No enum exists for the field.
- Menu values 0x16, 3 and 4 and the insertSceneTask priority 0x3000 have no enum or name in the repo.
- `g_TeamManagement.scoutFlagHelpOpen` and `superstarUnlocked[0xE4]` are not identified.
- The `superstarUnlocked[0..53]` scan uses NUM_CHOOSABLE_CHARACTERS. challenge_state.h describes `charIsSuperstar[54]` as its CHAR_ID-indexed counterpart.

## src/main/frontend/start_game.c

- gameSettings bytes 0x34, 0x35 (step), 0x3C..0x3F (read as s8) and the per-player option block at 0x45 + 4*i are unnamed; they go through the `GS` byte view. Naming them needs a GameSettingsScreenState layout shared with frontend/control_options_screen and frontend/game_settings_input.
- g_MatchInfo byte 0x0F has no named field.
- Enum-shaped literals with no enum: currentCharacterSelectProcess code 0x31, unregisterUIContainer ids 0xF/0x12/0x9/0x6, changeScene(0xF, 6), fn_80042D38 screens 4/0xB/0xC, menuNumber indices and the menu id 5.
- MenuLabel is declared locally here and in two sibling units.

## src/main/frontend/stat_rating.c

- The record is probably a character or team stat block. Field names are unknown, so raw offsets stay.
- grandPrixTotalFactor is 8 bytes (s16 15, then zeros), but only [0] is read. It is modelled as s16[4] to fill the sdata slot.

## src/main/graphics/camera_projection.c

- The unit links with a never-called static function ahead of isWorldPosOnScreen that uses 0.0f and then 0.25f. The original pool starts with those two values, which no function before isWorldPosOnScreen uses, so the original had code there that the final image dropped. Its real body is unknown; replace the stand-in if the function is ever identified.
- fn_80052634 starts the fade task in model/actor_fade. Check its unit boundary and return type. The caller in character_viewer stores the result but model.c and challenge/challenge_map_models.c declare a void return.

## src/main/graphics/debug_font.c

- Placement: fn_800A7BAC sets g_Graphic.drawPhase and wakes g_Graphic.wakeQueue, the draw thread's private state that only graphic.c's drawThreadMain (the next function, 0x800A7C08) reads. It shares nothing with fn_800A7AD8. It is likely the head of graphic.c; evidence is fields of a shared global, so medium, not file-local data.
- fn_800A7AD8 builds a debug ASCII font (glyph 0 = '!', 0x21; 94 blank, 95 solid block); nothing else in the DOL references lbl_802ECFC0, so the code that drew with it was likely dead-stripped; texCoords/tlut/texObj are descriptive names, not recovered ones.
- g_Graphic's type is `GraphicState` in include/main/graphics/graphic_state.h.

## src/main/graphics/graphic.c

- configure.py builds the unit as Matching with `-cpp_exceptions on` and `-common on`: the unit owns g_Graphic as a common symbol (the split's `.bss ... common` range is the evidence, as for system/controller).
- objdiff shows extab 92.31% and extabindex 0% (7 entries against the target's 6, all index rows shifted): the plain static `configureDisplayCopy` gets an out-of-line copy with its own extab entry, which mwld dead-strips from the DOL. The helper has to stay a plain static defined above drawThreadMain, because its int-to-float conversion is what puts the bias double first in .sdata2. Believed inherent (the original most likely had the same stripped copy). Measured without success:
  - MWCC gives an extab entry to every function with a stack frame (the target's two frameless leaves have none). Every int-to-float conversion stores through the stack, so any earlier function doing it gets a frame and an entry: a leaf `static f32` y-scale helper above drawThreadMain kept extab 92.31 / extabindex 0.
  - An unreferenced static with the conversion is still emitted, with an entry (same scores).
  - `static inline` or non-static `inline` configureDisplayCopy above drawThreadMain: not compiled until inlined, .sdata2 50%, DOL fails.
  - drawThreadMain's viewport calls in a `static inline` helper (taking rmode, or taking the converted width/height): .sdata2 stays 50%; the literals are still pooled before the bias.
  - No real function precedes drawThreadMain in the split, so no game function can do the conversion earlier.
- Optional splits tidy (not applied): ending graphic's `.rodata` at 0x800E77FB and `.sdata` at 0x803CBAD4 (the rest is padding before the next unit) gave 100% in the objdiff unit view with 4 files OK; the report already scores both 100 without it.
- Draw callbacks receive the current node. Some menu callbacks still use a void parameter list.
- 0xFFFFFF in GXSetCopyClear is the max 24-bit Z value; libs/Dolphin/include/Dolphin has no GX_MAX_Z24 constant.

## src/main/graphics/gx_perf_overlay.c

- gxPerfOverlayEnabled: symbols.txt says size 0x8, but it is one u32 with padding after it. A size fix to 0x4 would make .sbss 100%.

## src/main/graphics/screen_capture.c

- screenBlurState is declared as DbgFog in include/debug/character_viewer.h, with 6 fields known. The UIBlurState layout in this file is fuller (width and height at 0x10 and 0x12, textMode 0x18, repeat 0x19, tint 0x1A to 0x1C, flags 0x1D). A shared header would be better.

## src/main/graphics/shadow_blob.c

- `.bss` scores 50%. TexSlotTable is 0xD3C bytes, and dtk sized `lbl_802D3D80` 0xD40 because of alignment padding. The link is still sha1-exact.

## src/main/graphics/shadow_map.c

- computeShadowBoundsFromFrustum matches with `pts[0].y = 0.0f;` written before the four half extents and the rest of point 0 after them. The early zero store is what puts the zero constant in f31 ahead of the parameters; the half extents must be computed near x, near y, far x, far y. The original statement order around that store is not known.
- initShadowMaps reads the word at drawShadows +0x04 as the texture buffer pointer table and the word at +0x10 as the TLUT data; ShadowState has no fields for them (`_01` and `_10` cover the bytes), and the floats at ShadowCamera +0x24 and +0x28 are separate values inside `_24`. Naming them is a shared-header change.
- The shadow callback at +0x18 gets the address of a local actor table pointer in r3. At the call, r4 holds the shadow state. The registered callback shadowMapBeginCallback ignores both. Check for other consumers before relying on the second parameter.
- drawActorTableShadows matches only with a typed local copy of the table made through a `(void*)` cast and declared before the counter. A plain parameter puts the table below the counter (r28 and r29, target r29 and r28). The original parameter was probably `void*` or another pointer type; changing it means changing the prototype in include/main/graphics/shadow_map.h, after which the cast can go.
- Readability pass not done for: fn_800BDEA0, drawModelShadow, addShadowBoundsPoint, fn_800BEB3C, getShadowTexMtx, isShadowMapEnabled, GetDrawShadows, DrawShadows, setShadowLightDir, setShadowUpFlipped, loadShadowTlut, setShadowCopyCallback, fn_800BF048, fn_800BF058, getShadowState.

## src/main/graphics/sprt.c

**Build flags**

The unit builds with `-inline deferred` and `-common on` as well as `-cpp_exceptions on`, and defines its functions in
reverse address order. Keep new definitions in that order.

- `-inline deferred`:
  - The .bss layout comes out of plain definitions. MWCC lays the six static objects out in reverse definition order,
    so lbl_802FEBB8, which no function references, sits in the middle as in the target. At `-inline auto` the same
    definitions come out in first-use order with lbl_802FEBB8 last. Moving them below their users fixes that order but
    loses the shared base register (flushSpriteLayers 84.9, initSpriteSystem 80.4). Only six unreferenced accessor functions
    gave both.
  - setCurrentSpriteProjection and setSpriteZMode come later in `.text` than clearSpriteLayerZ and are inlined into it. `-inline auto` inlines
    only an already defined function. This alone does not prove the flag: shared `static inline` helpers defined above
    all three match at `-inline auto` too.
  - movie.c and sound.c, a few files earlier in the link, use the same flag.
- `-common on`: the split owns a common `.bss` object, spriteFanVertices (0x803C8A24-0x803CB1FC), as movie.c, graphic.c and
  controller.c own theirs (docs/common_bss.md). Only drawColoredSpriteFan uses it. The unit's other `.bss` objects are `static`.

**The inferred helper and extab**

objdiff shows extab at 96.77 and extabindex at 0. The plain static `setSpriteProjection` gets an out-of-line copy with
its own extab entry, which mwld dead-strips (the DOL is byte-identical). graphics/graphic and model/model have the same
case.

- The target's .sdata2 has the signed int-to-float constant (lbl_803CCF38) after clearSpriteLayerZ's 1.0f and before
  DrawSprite's "sprt.c". No function in between converts, so a stripped function did.
- The helper must stay a plain static, defined between DrawSprite and clearSpriteLayerZ. Its name and signature are ours. Its
  body is the code setCurrentSpriteProjection and initSpriteSystem share.
- An int-to-float conversion needs a stack frame, and a function with a frame gets an extab entry. Measured without
  success:
  - `inline`, `static inline`, `extern inline` or `__inline`, defined at the top of the file or in place: no copy is
    compiled, extab 100 but .sdata2 75.
  - The plain static at the top or the end of the file, or on the other side of clearSpriteLayerZ: .sdata2 67 to 75.
  - An unused or dead conversion in DrawNullSprite or clearSpriteLayerZ: removed before the constant is made, .sdata2 75.
  - An uncalled static with a conversion, in the right place: same scores as the helper.

- 510 vertices fill spriteFanVertices's 0x27D8 bytes exactly, but the size may include other unreferenced common objects
  (inflation bug, docs/common_bss.md).
- spriteStates and previousSpriteStates are probably one 48-entry array: the code reaches the second half as
  `&spriteStates[idx] + 24`. Merging them needs a symbols.txt change (0x1B00).
- The 0x40 bytes before the render states (lbl_802FEBB8) have no confirmed type; nothing in the DOL reads them.

## src/main/mcard/mcard_message_box.c

- Flip to Matching pending: needs `Object(Matching, ...)` in configure.py (kept `-cpp_exceptions on`: the unit has extab/extabindex). The target .data split ends at 0x800FB798 but the table is 0x1D4 bytes (78 six-byte entries) plus 4 bytes of alignment padding; if the sha1 check fails after the flip, end the .data split at 0x800FB794.
- lbl_800FB5C0 entry fields: `style` 10 shows the message without a box task; `type` 0..3 picks the task (mcardMessageBox_buttonTask / mcardMessageBox_yesNoTask / mcardMessageBox_okTask / mcardMessageBox_yesNoTask at priority 1). Both are enum-shaped with no enum in the repo.
- cardCheck is declared as `u8[0x5C]` in the menus units; this unit uses a field view (MessageBoxOwner). Fields 0x3E..0x50 and the owner's `port` at 0x03 are named from this unit only.
- MessageBoxOwner.unk3E states 0/1/2 are enum-shaped (idle / open / claimed by mcardClaimMessageBox) with no enum.

## src/main/mcard/mcard_scene.c

**Note**

readability pass pending: memoryCardTask

**Save helpers**

- memoryCardTask step 16 goes through `createSave(task)`: initializeSaveFile, then slot, mask and the
  challengeSlotUsed pointer in locals, passed with the save base to `copySaveBlocks`. storeSaveSlots is the same
  copySaveBlocks call without the initialisation. Passing task fields or the global member directly at either call
  loses the global base registers.
- Check ARQ arguments at 0x8003CFA0 and 0x8003DCA0 for backups. Check 0x8003D334 and 0x8003E0B4 for restores. Only restores pass the ARAM address in r7.

**Save validation**

- Start at 0x8003FDB8 in memoryCardCheckTask. Each of the three blocks starts at image offset 0x5F8 + slot * 0x450C. The state follows its four-byte header.
- The flag at image offset 0x8E + slot must be 0 or 1. It does not select the lineup check. The check runs when state byte 0x1606 or 0x441B is nonzero.
- Keep the nine signed IDs at state offset 0x40B8 distinct. The stride is six bytes. This check ignores the other four bytes of each row. It also requires difficulty below 4 and the signed value at 0x43BC in 0..1000.
- Use indexed blocks and read the occupancy flags through the global image. Advancing a separate block pointer changes the order of the inner loop registers.

- Enum-shaped values with no enum in the repo: SceneNode.step (per-task state machines), result1C (scene result: 1 ok, 2 error, 5, 7, 8, 9, 0xA to 0xD), mcardState.status codes, mcardShowMessage message ids.

**Card resources**

DTK extracts the icon, banner and text from the local DOL. The include path in configure.py points to the generated headers. The source-only build substitutes placeholders. config.yml blocks relocations over sCardIcon: one pixel word reads as a .bss pointer, and the target object would otherwise carry a relocation there.

## src/main/mcard/save_data.c

- mcard callback status 0x11 (ok) / 0xB (bad CRC) have no enum; the same values appear in mcard.c and mcard/mcard_scene.c
- fn_80041150 `mode` bits (0/2 options, 1 Challenge slot) and fn_80041348 limits (difficulty >= 4, captain >= 6, _43BC 0..1000) have no enum or named count
- SaveOptions _000 (0x36 bytes, per character) and _148 (= g_MinigameRecords, 0x454) have no known meaning
- recruitVariantGroups [10][5] s8 table: rows 0-6 map to a variant family base, rows 7-9 are characters used as-is

## src/main/model/actor_draw_table.c

- attachShadowDisplayObjects (gap function, placed here by default rule) is a per-actor twin of ProcessActorBonesForShadows in libs/C3/src/actor/act.c (same drawFlags & ACT_BONE_SHADOW_MASK test, same geoFileID 0xFFFF sentinel, same DOSetShadowTexObj(.., getShadowState()->texObjs) call) but takes an ActorObjectEntry, which fits this unit; placement still unproven.

## src/main/model/actor_fade.c

- Which animation ids are 0x47, 0x48, 0x60 and 0x67 is unknown. There is no enum for them.

## src/main/model/morph_tracks.c

**Data**

- defaultMorphKeys is the default track's two keys (`MorphKey[2]`: times 0 and 100, weight 100), which defaultMorphTrack points to.
- morphBias is a 4-byte `s32` and lbl_803CC5D0 a single 0.5f. symbols.txt had both at 8 bytes, with the padding; their splits now end at the last real byte (0x803CBC6C, 0x803CC5D4).

- advanceMorphTrack, applyMorphTrack and getHandTrackFlags are declared differently in other headers. stadium_framework.h has `void advanceMorphTrack(u8*)` and `applyMorphTrack(StadiumModel*, void*, u8*, int)`. model/hand_items.h has getHandTrackFlags(void*). No prototypes were added to model/morph_tracks.h, and the definitions use void* params.
- ActorBindTargets looks like the C3 DODisplayObj (a position, b colour, c texture, d lighting data) and ActorBindExtra like the skin header, whose lists give extraVal; the types are not shared yet.
- applyMorphTrack blends an actor's vertex arrays between two keys. For a kind of 8 or more it flushes the previous record's range, as the target does.
- morphBias is added to every integer blend, shifted to the fixed point; nothing writes it.

## src/main/model/body_physics.c

- Names kept as placeholders. The rod functions are fn_80037768 and fn_800385F0 (set up), fn_80037054 (step with a spring ground, y up), fn_80037BAC (step with bounces, y down), rodUpdateMatrices (rebuild matrices), fn_80037AA0 (hold at a bone, then release). The rope is fn_80038E2C (default tuning), fn_80038CD0 (set up) and fn_80038B48 (step). The tracked bone is startTrackedBody, fn_80038F08, fn_80039310 and fn_80039A4C (stop).
- fn_80037B18 takes a third f32 from debug/test_scenes.c that it never reads (it always uses 1.0, so the force lands on endA).
- The structs (`RigidBody`, `RigidBodyTuning`, `RopeNode`, `RopeParams`, `TrackCapture`) are local to the .c. debug character_viewer, test_scenes and bat_sim reach the same records through raw offsets and their own externs; a shared header would serve all four.
- `HAND_TRACK_RELEASE` (0x10000000 from getHandTrackFlags) is named from its use here. model/hand_items.c reads the same bit to show or hide the hand model.
- TrackCapture.srcBone 0x19 and dstBone 0x24 are bone ids with no enum yet. `unk84`, `RigidBodyTuning._08`, `lbl_803CB818`, `lbl_803CB820` and `lbl_803CBCA2` are never read in this unit.

## src/main/model/bone_callbacks.c

- Flip to Matching pending (configure.py edit not made by the match run): `-cpp_exceptions on` is already on the Object; extab, extabindex, .text and .sdata are 100%.
- Flip-axis arguments (`1`, `4`, `paratroopaFlipAxes`) are bit sets (bit 0 = X, bit 1 = Y, bit 2 = Z, from fn_80063028/fn_800633AC in model/bone_matrix.c); no enum or macro exists for them in a shared header.
- Bone IDs in the callbacks (`'@'`, `'A'`, `'G'`, `'J'`, `'K'`) are written as characters like magikoopaMirrorBoneCallback; no bone-ID enum exists.

## src/main/model/bone_look_at.c

- objdiff scores .rodata at 85.71%. boneForwardAxis is defined as a 12-byte Vec, but dtk sized it 0x10 because of the gap. The link is sha1-exact with the 12-byte Vec, so the last 4 bytes are alignment padding before the next unit's .rodata. A `const f32[4]` with a fourth element reaches 100% in objdiff, but it invents an element, so it was not kept.

## src/main/model/bone_matrix.c

- BoneXform, the BONE_* and FLIP_* names are placeholders inferred from the asm. They may match a Ghidra or Rio structure for animation nodes.

## src/main/model/hand_items.c

- Param type `CharacterStateActor` is a local draft in include/main/model/hand_items.h. Its layout agrees with the debug REL's `DbgActor` (0x27C pool object of `hugeAnimStruct`: 0x30 pointer, 0x62 halfword, `partIdx` at 0x162, 0x252/0x254 s8, 0x25A/0x25B/0x278 u8); unify once a main-DOL type for that object exists.
- `a->_030` points at a block with two 0x64-byte hand-track records at +0x10 and +0x74 (enable byte at +0x4D of each); no repo struct, raw offsets kept.
- `specialBatAttachSlots` (.data 0x800FC388) declared `u16 [4][2]`, indexed Petey 0, Goomba 1, Paragoomba 2, Monty 3 (same slots as `initSpecialHandBones`' constants). Still owned by dtk's auto data unit; this unit has no .data, so which TU defines it is unproven.
- Hand-track flags 0x20000000 (Goomba) and 0x10000000 (Bowser Jr, updateBowserJrHandParts), part ids partIdx[75]/[76] (Bowser Jr), `_062` range 0x69..0x74 / -1, the player-index threshold 9 and the part ids 20/26/60/61/74/75 have no enum; literals.

## src/main/model/model.c

- Two reads stay as casts because the typed form changes the code: `FILE_ENTRY_SIZE`, and the `ACTGetBonePosition` call that takes its actor from `actorTables[0]` with raw offsets. barrelBatter_attachExplosionToBone in minigame_effects.c has the same kind of read, for the same reason.

**Scale matrix copies**

The [matrix split](splits.md#model-y-scale-matrices) preserves the four exact copies.
A const declaration in this file moves the loads in applyYScale14Over15, billboardModelBone,
makeBillboardMtx and makeBillboardRotation. Check those four functions before changing the external types.

**Function order**

model.c is built with `-inline auto`, so functions are emitted in source order. All functions are defined in
ascending address order after the file's types, data, macros and helpers, with a forward-declaration block.
Function-scoped macro views are re-applied around each function. Keep new definitions in address order.

- objdiff shows extab 99.42% and extabindex 0%: the plain static `fadeColorChannel` gets an out-of-line copy with its
  own extab entry, which mwld dead-strips (the DOL is byte-identical). The target's .sdata2 has the u8/u32-to-float bias
  between billboardModelBone's 0.0f and LoadModel's "model.c", and no function there converts, so a stripped function did.
  The helper must stay a plain static between makeBillboardRotation and LoadModel. Its name and shape are ours (from
  drawActorShadow's fade). graphics/graphic has the same case.
- drawShadowMap tests `if (mag)`: comparing with a 0.0f literal swaps the fcmpu operands (99.94).
- The practice effect step is two inline functions. As one, its inline cost is 587 against the limit of 512 and it
  stays a call.
- fn_80011000, fn_80011140 and fn_800111B4 touch only screenTextArray / TextBank (font-page textures, block and channel
  clear, TextBank relocation called from menus text code); they read like text_init.c code (text_init.c ends at
  0x80011000), not model code. The split was moved on hugeAnimStruct evidence, which only the other three show.
- hugeAnimStruct+0x64 is now `actorTables[1]` (25 entries, BALL_MODEL_COUNT); attachPropToBone36 uses entries 21 + hand
  (hand 0-3, 4 = clear): the 21 is enum-shaped, no enum exists.
- screenTextArray+0x780..0x797 is now unk780 (file of four offsets), unk784[4], unk794; TextBank+0 is `u16 count`.
- HA_SLOTS.flags is s8 now (every read was already cast to s8; stores write -1). releaseFielderObjects and releaseAnimObject matched.
- The byte at `*HA(0x307A)` is compared with 0, 3 and 5 (a mode value); no enum exists.
- hugeAnimStruct.loadState takes the values 1-6 in loadSingleCharacter, loadPoolCharacter and loadLineupCharacters; no enum exists.
- ballModelFileSets: symbols.txt size 0x54, but initBallModels reads 25 entries. One table or two is not provable.
- Literals left: 13 object slots, 54 characters, 19 files per character, handPoseBlocks sentinels.
- Reference: nlopez99/mssb-decomp 407dbcb, src/static/model.c (drawScene3D is fn_8001E784 there).

## src/main/model/objinit.c

- Not flipped yet. `.rodata` scores 97.72% because symbols.txt has one 0x70 object, `lbl_800E6698`, where our object has three strings: 0x3A bytes at +0x0, "objinit.c" (0xA) at +0x3C and the bone-count message (0x23) at +0x48. Split it into three `data:string` symbols (sizes without padding, as for `koopaStreamPath`), then flip. With `Object(Matching)` the link already uses our objinit.o and all four hashes pass.
- `handItemActorBuffers` (.bss, 0x70 = 28 pointers) and `lbl_803CBC58` (.sbss, 4 bytes, the memset size for initHandItemActorEntry) keep placeholder names. They are defined in objinit.c.
- A skin ID of 0xFFFF skips the lookup. For any other ID at or above the palette descriptor count, the retail code reports an error at 0x80023358 and reads the null display object at 0x800233A0. Verify this ID before pairing a skeleton with a palette.
- fn_80023AA4 (gap function placed by default) is a twin of initActorArray in model/actor_array.c, which starts right after it: same allocate-and-chain loop over the other .bss pool (actorBuffers, 0x86A0 each), then ActorObjectInitTable. Both pools sit in this unit's .bss split and are used by initHandItemActorEntry and initCharacterActorEntry here, so the boundary between the two files is not settled.
- fn_80023AA4 does not set lbl_803CBC58 (the memset size in initHandItemActorEntry), unlike initActorArray, which sets actorSize. OBJ_BUFFER_SIZE (0x1BC0) is a local name; lbl_803CBC58 presumably holds the same value, set elsewhere.

## src/main/movie/movie.c

**Build flags**

The unit builds with `-inline deferred` and `-common on` as well as `-cpp_exceptions on`, and defines its functions in
reverse address order.

- `-inline deferred`: movie_getStatus is inlined into movie_update, which comes before it in `.text`. At `-inline auto` only
  an already defined function is inlined, and defining movie_getStatus first swaps the two in the linked DOL. The `.data`
  order is also the reverse of the code order. sound.c, two files later in the link, uses the same flag.
- `-common on`: the split owns a common `.bss` object, `movieTexObj` (a GXTexObj at 0x803C78A4-0x803C78C4), as
  movie_stream.c and mcard.c own theirs (docs/common_bss.md). The unit's other `.bss` buffers are `static`.

With `-common on` alone the DOL also links byte-identical, but only if movie_getStatus's body is written twice.

**Evidence for the cache flush asm**

YUV2RGB and YUV2RGB_ flush the finished tile's cache lines with `asm { dcbf 0, line }` (approved 2026-12-21).

- MWCC skips its IRO passes for a function with an asm statement that has side effects (`DisableDueToAsm` in gc2's
  IroLinearForm.c). That gives the target's `li r0, 0` / `cmplw` null tests and the `add`/`add`/`lbz 0xa00` clamp
  loads. No pragma, compiler version or `-O` level does. `__dcbf` keeps the optimizer on.
- Both functions have extab entries, and an `asm` function gets none, so both are C.
- With the IRO passes off, the code follows the source closely. Inline helpers in the loop change the registers.

- Check the range of the colour table for extreme chroma values. Playback is untested.

## src/main/sound/jukebox.c

- The lbl_803CC1xx names are placeholders; they are not confirmed names.

## src/main/sound/menu_sound.c

- The pan value 0x3F is kept as a raw number. No named constant exists.

## src/main/sound/sound_setup.c

- `.sbss` scores 50%. `lbl_803CBC40` is a 4-byte pointer that dtk sized 8 because of the gap after it. The link is still sha1-exact.
- Names: all `fn_` names are placeholders. `getFxReverbLevel` returns `lbl_800EFBC0[6]` (a stream or pool size?).
- Left as literals: the audio file sizes and ARAM addresses, the `lbl_800EFBC0` values (200000, 10000, 50000, 100000, 0, 80000, 127, 0, 120, 0), and the `menuFxVolumes` volumes.
- Nothing writes `audioFileDescriptors._399` (when set, file 1 loads to a fixed ARAM address). `inningSetting._pad_23[0..1]` have no field names. `audioFileDescriptors.soundModeSetting` has no name.
- `audioFileDescriptors._000` is never accessed. `files` starts at 0x4 and has one pointer per `audioFileTable` entry (48): every indexed read in the DOL and the three RELs uses displacement 4 on `base + index * 4`, the lowest direct access is 0x4, and the index passed to `fn_800216F8` is the index later read from `files`.
- `sndTestPushMinigameGroup` in debug/sound_test reads `files[0x31]` (0xC8) for group 0x33, one word past the 48 entries and inside `reverb`. The game REL reads the same group from `files[0x2E]`. The debug sound test may predate a shorter file list.

## src/main/system/main.c

- `.sbss` scores 97.6% and `.sbss2` scores 50%. dtk sized `lbl_803CBBC2` (u8 plus pad) and `shadowClearColor` (u32 plus pad) by the gap.
- main passes fn_80008E08 as `void (*)(void)`, but fn_80008E08 returns int, so a cast is needed.
- The fn_80009018 prototype elsewhere is `void(void*)`, but the function returns the previous pointer.

## src/main/system/memory_stack.c

**Link evidence**

The split assigns the 12 bytes at 0x803C7898–0x803C78A4 to common `.bss`.
Define `g_MemoryStack` as a `MemoryStack` in this unit.
Without `-common on`, the linker puts it at 0x802F93A0 and all four checksums fail.
With the flag, it links at 0x803C7898 and all four checksums pass.
The eight functions match with either setting.

- The name `_OSAllocFromHeap` suggests a Dolphin SDK function. This function advances the low end of the game's memory stack. Consider `stackAllocLo` in a separate naming pass.

## src/main/system/merge_sort.c

- `-cpp_exceptions on` is the original setting: the target has an extab/extabindex entry for fn_800C07BC (`0x80006C40`, `0x80008DC0`).
- The body compares and divides unsigned (`cmplwi`, `cmplw`, `srwi`), so `count` and `size` are `u32`. `particle_effects.c` passes them as `int`, through its `MERGE_SORT` macro, and gives different registers otherwise.
- Unit is ready for the Matching flip in configure.py (not done here).

## src/main/system/scene_task_list.c

- `resetAllDrawingStructs_tonop` probably calls `resetAllDrawingStructs()` in the original. With `-inline deferred` (probe only, not in configure.py), the definitions in reverse order and the list loop written once, in `resetAllDrawingStructs`, the plain call gives identical .text for all six functions, in the target's order. `-inline auto` leaves a `bl` to a function defined later, so the source keeps the loop in `initDrawingLists` as well. `resetAllDrawingStructs` can't use that helper: it loses `addi r0; mr r7, r0` and changes size.
- `-common on` is a build fact, not a codegen lever: `DSS_Head1` is in the common `.bss` region (splits.txt), and .text is the same without the flag.
- `unk_18` to `unk_38` can't be u64. `DSS_Head1` is at `0x803C7A24`, 4-aligned, and a u64 member moves it to `0x803C7A28`. Each pair is cleared second word first, so the two-word shape is seen only in that store order.
- DrawingStructArray_Count2 is not a count. It only selects which list insert appends to (DSS_Head1[Count2 * 2]). Reset sets it to 0, and nothing in this file increments it. Find the writer before renaming it (proposed: DrawingStructArray_ActiveList).
- DSS_Head1 names the whole 64-entry array. The DrawingStructArray_* sibling names suggest the array was DrawingStructArray. Not applied.
- Struct field 0x0C is named currentDrawingItem, the same as the global. Insert stores the creator's item there, and src/menus/system/yd_step.c reads `currentDrawingItem->currentDrawingItem->state`. parent or owner would be clearer. The rename touches the 100% yd_step.c and needs its own verified pass.
- File rename proposal, not applied: src/drawing/drawing_scene.c and include/drawing/drawing_scene.h.

## src/main/system/sub.c

- `VecRing` (sub.h) is a repo-invented name for the point ring buffer used by fn_80023D4C..fn_80023EEC; `advance` (0x18) is 0 until the first push.

## src/main/team_management/check_stars_exit_view.c

- Literals with no name: 0x31, 0x45, 35 (scene record handle offsets), 0x10000 (frame 1.0 in 16.16), text IDs 0x1C5 and 0x1C6.
- The aiPosSwapInputs byte at 0xCF7C, passed as a text block index, has no field; it is kept as textBlocks[2] in the local view.

## src/main/team_management/check_stars_move.c

- The signature changed from void(void) to (MenuScene* scene), matching the sibling checkStarsMenu_exitCharView in team_management/check_stars_exit_view.c. Nothing else in the tree calls this function.
- No enum exists for the scene record handle offsets (35, starIndex + 0x27/0x31/0x45) or the text IDs 0x1C5 and 0x1C6.

## src/main/team_management/check_stars_menu.c

- drawStarProgressionMenu and checkStarsMenu_moveInStarList are declared void(void) in their own headers (include/main/team_management/star_progression_menu.h and include/main/team_management/check_stars_move.h). The compiler resolves them to a MenuScene* prototype from an included header. The target passes the scene in r3 at every call, so the MenuScene* form is right. The per-file headers need a decision from their owners.
- In the aiPosSwapInputs local view, byte 0xCF94 is named unkCF94 here (set TRUE on scene exit, then the scene is removed). textBlocks[3] at 0xCF7A holds the three u8 values passed to text_freeBlock. Both names are local to this file's view.
- Case enum names come from CHECK_STARS_SCENE in include/main/team_management/team_state.h. Case 4 mapping to MOVE_IN_STAR_LIST and case 3 to MOVE_IN_CHAR_LIST are inferred, not confirmed.
- Scene record indices (0, 1, 3, 30, 35, 69) and stopUIRecordAtFrame frame arguments (0x0A, 0x14) have no names.

## src/main/team_management/scout_flag_menu.c

- `teamName[1]` (0x470E in Static_Stats_Tables) is used as `(x % 4) << 16` for the frame of the opponent-captain record. The codegen matches; the field name is a guess from the header and was not renamed.
- `scoutFlagMenuUIRecords` is declared `UIRecordDescriptor scoutFlagMenuUIRecords[]` in this file's header. The name comes from symbols.txt; the real name is unknown.
- scoutFlagMenu_update was placed in this unit by the default gap rule (docs/splits.md). Nothing in it contradicts that: it is scoutFlagMenu's per-frame callback (scoutFlagMenu stores it in currentDrawingItem->func) and uses the same g_TeamManagement scout-flag fields and flag-record layout. A real name for it needs evidence beyond that.
- Sound id 0x1B1 (vol 0x7F, pan 0x3F) has no name; team_management_screens.c uses the same call.

## src/main/team_management/star_progression_menu.c

- The variantClassification-to-star-class mapping in drawStarProgressionMenu (classes 0..3 → 3, 2, 1, 0, with 10, 8, 6, 4 stars) is enum-shaped; no enum exists for it.
- Text IDs 0x1C5/0x1C6 (mission description fallbacks, shared with team_management_screens) and the `charID + 8` name-text offset have no names.

## src/main/team_management/team_management_load.c

- isSecondTeamPanel's second Bowser Jr. test is dead (the first returns on the same condition) but the target evaluates it; the original likely had a different-looking but equivalent condition there. User decision (2026-12-11): keep the dead repeat; it reproduces the target's double compare.
- g_d_GameSettings._06 == 2 selects the in-game pause layout; no enum found.
- Record handles (16, 17, 0x164, 0x1D2, ...), element indexes (0x1E, 0x28, 0x47) and overrideUIPartTexture arguments (0x10A, 1, 0x83) are unnamed.

## src/main/text/text.c

- The `lbl_` data symbols have known contents but no names: altFontWidths and fontWidths are glyph widths (alternate and normal font), altFontYOffsets and fontYOffsets their vertical offsets, textRecolorTable the text colours, discErrorTextureFile the disc-error screen's font texture, discErrorDisplayLists and discErrorLayouts its display lists and layouts, and discErrorScreens the layout for each DVD error.
- fn_8000F3E8 (shows a disc-error screen) and its draw callback drawDiscErrorScreen, fn_8000F4B8 (sets which ports can skip typing), updateTextBlockFromRecord (updates a record's text block) and detachSceneText (frees a scene's channels) have clear roles but no names.
- Control codes 0x4023 to 0x4026 index past `ScreenText.substringIndices`. Whether any string uses them is not checked.
- `ScreenText.unk33` and `TextChannel.unk6` (passed to getUIPartRecord) have no known meaning.

## src/main/ui/bezier.c

- The type of uiSprite and the meaning of its word at +0x88 are unknown.
- The names hasPrev and hasNext describe the two conditional writes to the outer control points.

## src/main/ui/match_transition.c

- loadingScreenWeights (0x34 bytes) is typed `s8 [][3]`: 17 entries of {stadium or -1 for any, weight, weight once seen}, plus one byte that is probably padding. No name yet.
- g_d_GameSettings._00 is a bitmask of the table entries already picked (bit i = entry i); the header field is now u32 (the target compares it with cmplwi). No name yet.
- isLoadingTransitionActive and fn_8002024C (gap functions placed by default) touch only SceneChangeState sceneTransition (state SCENE_TRANSITION_LOADING_IN..OUT, texture) and call unkLoadingCleanupRelated; ui/scene_transition.c, which starts right after, owns that state and loads the texture. They may be the head of that file. isLoadingTransitionActive is called from match_loading.c, fn_8002024C from match_flow.c.
- The state values are SCENE_TRANSITION (include/main/ui/scene_transition.h).

## src/main/ui/scene_transition.c

- A named enum for the 16 transition states would help. The requests that changeScene accepts are 1, 3, 4, 6, 7, 9, 10, 12, 13 and 15. These are the begin and end of the same overlay. The scene numbers 0..15 stay literal because no enum exists. Their meanings are inferred.
- `randomTransitionElements` = {0x15, 9}: the element index of overlay record 1, picked at random.
- The `stadiumUIFileIndex` table values 0..6 are file offsets, not STADIUM_ID. They are the identity for stadium ids 0..6.
- The file indices 0x2D, 0x26 and 0xD and the text channel ids stay literal.

## src/main/ui/spani_default.c

- getUIContainerSlot is the out-of-line findTextureContainerSlot (a TEXTURE_TAG_COUNT-entry scan). The report still names it getUIContainerSlot.
- initUISystem's render-pass table values 9 to 0xD, the layer bounds 0xF, 0x15 and 0x16 in updateAndDrawUIRecords, and the getUIPartRecord frame numbers have no enum.
- fn_80036C88 (rebalances 0x17 pass sizes to 0x22800 total) was placed here by the default split rule (splits 2026-12-10). Supporting evidence for this unit: 0x17 is initUISystem's render-pass count and 0x22800 is half its 0x45000 spriteBufferMemory buffer. Its only caller is game_rel_entry.c, whose header declares it `void fn_80036C88(void*, void*)`; the definition here returns BOOL and takes s32*. The 0x17, 0x22800 and 0x1800 values have no names.
- lbl_800F78E0 (0xC0 bytes in symbols.txt) is four Mtx objects here: uiProjIdentity, uiProj511, uiProj2, uiProj256. The names are ours, from their values.
- LayoutFrameInfo.unk4 is tested against 0 in setUIPartTexture before the texture index is replaced; its meaning is unknown.
- ui/ui_draw.c reads the same element and part tables through its own UIPartList, with 0x28-byte records for layouts whose unk6 is 0. The two sets of types could be merged in a header.

## src/main/ui/transition_portrait_draw.c

- SceneChangeState.state values are SCENE_TRANSITION (include/main/ui/scene_transition.h).
- `SceneChangeState.textureEnd` (+0x04) is passed as the texture object to DrawSprite_TexObj; the name may be wrong.

## src/main/ui/ui_draw.c

- The two updaters with a keyframe loop copy a type 3 record through `keys`, the timeline pointer, which is free after the key search. A separate destination local gives other saved registers (docs/matching/registers.md, "reuse an earlier local for the later live range").
- `drawUIAnimDisc` reads `center.z` and `pt.z` before any write. The source keeps them unset, as the original game does.
- The disc and sprite drawers read bit 0x80 of `UIAnimRecord` byte 0x25 and of `UIKeyframe` byte 0x29 (`u.disc._29`) through `SpriteFlagByte` casts. Neither flag has a field name yet.

## src/main/ui/ui_keyframe.c

- UIKeyframe (0x50 bytes) and LayoutFrameInfo (ui_draw.h) are the same record: getUIPartRecord copies one out. They could be merged; LayoutFrameInfo has only the fields its callers read.
- Field names come from this unit's arithmetic and from the draw functions in ui/ui_draw.c. Still unnamed: the flagNN bits, UIKeyframe `_1A` (a disc's extra z) and the disc `unk1C`. fn_8000A3EC tests `from->u.disc.unk1C != to->u.disc.radius` before it blends the two radii; fn_8000AF1C compares the radii.
- UIKeyframe.mode, UIKeyframe.renderMode and UIAnimRecord.drawOp are enum-shaped; no enum exists, so the tested values are macros.
- `sinCos` in fn_8000AF1C has a 0x10-byte slot, and fn_8000E764 writes two floats. Why it is four long is not known.
- fn_8000B9C8 (gap function placed by default) relocates a UILayout (ui/ui_draw.h) and is called only from spani_default.c (registerUIContainer, loadUIContainer). It shares nothing with the interpolation functions here; the UILayout handlers in ui/ui_draw.c, which starts right after it, are a closer fit.
- The word at UILayout+0xC is relocated only when unk6 is 0. drawUIAnimElement passes it to fn_8000AF1C as the colour table. UILayout has no field there yet.

## src/menus/captain_select/captain_model_load.c

- Identify the animation sequence 0x6B that marks the captain preview as settled.

## src/menus/captain_select/captain_select.c

- captainSelect_handleInputs: the button that closes the debug camera menu (`INPUT_BUTTON_START`) is a guess. Retail never runs that arm, and its test was deleted after register allocation. The bytes only show that it loaded something, so it was not the flag cleared just before.
- captainSelect_handleInputs: the repeated `input.newInput == 0` test copies the target's second branch on one compare. The original condition behind it is unknown.
- Readability pass not yet done: captainSelect_setupCameraProjection, captainSelect_loadLights, captainSelect_transformLights, captainSelect_updateCamera, onlySetPort1ToActiveOnInitialCapSSLoad, captainSelectScreenInputs, stepCursorLeftRight, captainSelect_requestModelLoadWhenCursorRests, captainSelect_requestModelLoad, captainSelect_randomizeCaptainForSlot, captainSelect_handleCursor, captainSelect_setModelAnim, captainSelect_debugMoveCamera. captainSelect_handleInputs was checked: the menu screen ID (0xA) and the sound IDs (0x1B7, 0x1B9) have no enum yet.

## src/menus/challenge/challenge_common.c

- The saved lineup check in `challenge_checkPlayedWithoutKoopaGreen` sets `ChallengeState.playedWithoutKoopaGreen` when the lineup has no green Koopa.
- Keep a local pointer to challengeRecruitMask and keep challenge_buildRecruitMask above 30 statements, or the compiler inlines it into challenge_prepareToyField. The menus module uses high and low relocations at .text+0x4C3FA and +0x4C406 for 0x80361C18; it clears 54 bytes, the tracker stride is 0x34, the saved unlock bytes start at 0x80361B20, and the load at 0x800411BC sets a copy length of 0xF7 that excludes the mask.
- `challenge_applyCaptainMatchResult` reads the two totals and clamps them to 99. Only the first total has a lower bound check. The final use of the totals is unknown. The local loop tests the cap in reverse team order. MWCC removes the loop. Several different tests give identical output, so do not infer a scoring rule from the loop.

## src/menus/challenge/challenge_message.c

- `menuWork->glyphStrings` holds two `u16 *` glyph strings, one per window (menuMessage_countGlyphs counts their glyphs and fn_2_5135C copies them). Nothing found writes them.
- The three statics at `.bss 0x55E8` (`lbl_2_bss_55E8` text pointers, `lbl_2_bss_55F0`/`lbl_2_bss_55F8` from the `1F3E0`/`1F3E8` tables) are written only by fn_2_5135C. No name yet.

## src/menus/challenge/challenge_movie.c

- The two rows at .rodata 0x7F0 have identical values. The layout of each row and the last four bytes of the movie work area remain unknown.

## src/menus/challenge/challenge_player_growth.c

- The record screen reads a signed byte at 0x197843. Name this field when its writer is known.
- challenge_playerGrowthTask traverses CHALLENGE_SHOP_ITEM_COUNT with an empty body before the item scan. The first loop has no observable work. Its original purpose is unknown.

## src/menus/challenge/challenge_save_select.c

- The unit is still `NonMatching`; flipping it needs a `configure.py` change (see `docs/matching/flip-to-matching.md`).
- `.data` is split to `0x1F8F0`, but the unit's last object ends at `0x1F8EC`. objdiff scores `[.data-0]` 99.82% on the 4-byte difference, so a flip may need the split to end at `0x1F8EC` (alignment padding left outside both splits).
- Readability pass not recorded for the functions matched before the boundary move.

## src/menus/challenge/challenge_save_select_ui.c

- saveSelect_setFileRecords clears three bytes with memset. The stack slot fits s32 unused[3], but no later read proves the element type or length.

## src/menus/challenge/challenge_screen.c

- challengeDebug_editStarMissionsTask case 3 matches only when the state store's base is a comma expression (`DRAW_STATE((removeCurrentDrawingItem(), node)) = 0;`, found by decomp-permuter as `(0, node)`). Casts, `+ 0`, `&*`, a pass-through inline, a statement-level comma and a typed ChallengeSelectionTask store all leave node and the case 2 pad base swapped. The original probably had a different shape here (a macro or helper that evaluates to node); replace the comma if one is found.

## src/menus/challenge/challenge_shop.c

- The per-message flags in FLAGS still need names.

## src/menus/challenge/challenge_map_models.c

- `#pragma dont_inline` on mapModels_allocActors: without it the function is inlined. It has 26 statements and needs 31, or a cost of 513 (now 440). Writing out the four runnerCharId lines as rep_08E8.c does gives the same code and 25 statements, cost 444.

## src/menus/challenge/challenge_map_warp.c

- The step byte at node+0x28 and the timer at node+0x14 have no field in DrawingSceneStruct; they are read through the SCENE_STEP/SCENE_TIMER macros.
- Values with no enum: ChallengeState targetNode/currentNode values 0x12, 0x30, 0x32; mapObject_setState arguments 0x19/0x1A; mapActor_setState arguments 0x13, 0x14, 4.

## src/menus/challenge/challenge_popups.c

- TextHandleRec.state values 0x25, 0x26, 3, 6, 7 look like a handle-state enum shared across the menus text handlers; no enum exists, so they stay literals.

## src/menus/challenge/challenge_map_object_states.c

- `mapObjects_updateTask` returns early in three values of `ChallengeState.screenMode` (enum ChallengeScreenMode).

## src/menus/character_select/character_select.c

- `lbl_80353B98` (a second lineup table, fully written here) has no name yet. Only css_fillSlotRandomly shows that its roster slot is unsigned; the menus never read the table.
- `#pragma dont_inline` guards css_updateStartMatchConfirm. Without it that function inlines into teamSelectScreenMain (39.69%). It has 27 statements and needs 31 (cost 119). It may belong to another unit: it is at the start of this unit's `.text`, it alone uses cssStartMatchConfirmStep, which is one byte at the start of the unit's `.bss` with a gap to the next multiple of 8, and there are two header tables (`.rodata` 0x318 and 0x398) and only one unit. Against it: this unit's `.data` uses the strings after the first table, so the second table is the spare one, and a unit in front of this one would have the first.

**Challenge presets and saved lineup**

- The menus loader at 0x554 reads 0x46E0 bytes from ZZZZ.dat +0x06CF8800 into Static_Stats_Tables at 0x8034E9A0. The first 54 records have a 0xA0 stride. Each record holds its character ID at +0x24.
- The presets start at ZZZZ.dat +0x06CFCB80, or 0x80352D20 in memory. Add 0x48 per captain group and 0x12 per preset. There are 12 groups and four presets per group. Bytes 0 through 8 hold character IDs. A value of 0xFF marks an empty slot. All nine trailing bytes are 0x0A in each retail preset. Preserve those bytes.
- Use the 12-byte table at 0x80108EC4 to map a captain ID to a group. The first slot can differ. For group 11, preset 0 starts with gray Dry Bones (48). Presets 1 through 3 start with Bowser Jr. (19). Preset 0 has no players for groups 6 through 10. Preset 3 contains only the captain for all groups.
- fn_2_6AF4 and css_applyChallengeOpponentPreset require an opponent ID from the captain table. The retail comparison sign-extends the byte at g_Challenge +0x441F. The unsigned view remains available to other callers.
- css_checkPresetsAgainstCaptain checks slots 1 through 8 of presets 1 and 2 for a captain conflict. css_loadPresetRosters uses the resulting flags to choose a preset. css_applyChallengeOpponentPreset clears both preset selectors and reads preset 0 for the opponent.
- The player's saved Challenge lineup lives at g_Challenge +0x40B8 (0x80365D08). Each of the nine slots has a six-byte stride. Read the signed 16-bit character ID at +0, batting order at +2, fielding position at +3 and handedness at +4. The preset bytes do not specify batting order or fielding position.

**Saved fielding positions**

- Use the signed position at cursorPositions +0x14 for css_confirmTeam and css_updateLineupEditor. Each team has nine one-byte slots. Both functions copy the character ID, batting order and fielding position to the saved Challenge lineup. The stores also update the in-memory roster and lineUpInfoStruct.
- Preserve the unsigned views. Changing the two fields globally changes setupChallengeTeams in the DOL and css_startUnreadyAnim in the menus REL.

## src/menus/options/options_screen.c

- OPTIONS.soundMode 0/1/2 (strings MONAURAL/STEREO/SURROUND) looks like musyx SND_OUTPUTMODE (MONO/STEREO/SURROUND); not renamed without a second signal on fn_80021228's parameter.

## src/menus/stadium_select/stadium_select.c

- stadiumSelectFlags[0] is the randomizer-active flag and [1] the remaining re-roll count; no names yet.
- Not flipped yet. `Object(Matching)` alone links with all four hashes passing. Folding the placeholder `.bss 0x758-0xAE0` into this unit also needs `.bss start:0x00000758 end:0x00000AE0` in its splits.txt entry and `u8 stadiumSelectLoadingMatch[0x388];` defined here in place of the `extern` (docs/splits.md, round 6 menus).

## src/menus/system/menu_camera.c

- The camera object at menuCamera and the 0x76xx CAM_F offsets still need typed fields.

## src/menus/system/menu_music.c

- lbl_2_bss_D958 holds the current song per slot with -1 as "none"; no enum or define exists for that sentinel.
- `insertSceneTask(..., 0x8000)` priority has no named constant.

## src/menus/system/menu_utils.c

- `stadiumRandomizer` generates an inclusive random integer between either pair of endpoints. Its caller in captain_select.c passes 0 and 0x13.

## src/menus/system/model_state_reset.c

- `hugeAnimStruct._000C[21]` and `_00BC[21]` have no named count, so their loops use the literal 21.
- clearModelState zeroes the animation bookkeeping block (hugeAnimStruct), not settings. The name may be wrong, but there is no evidence for a better one.
