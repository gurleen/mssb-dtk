#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_minigameFramework
#include "game/minigame/minigame_framework.h"
#include "main/challenge/unlocks.h"
#include "game/challenge/scout_state.h"
#include "game/challenge/star_mission_data.h"
#include "game/hud/match_hud_state.h"
#include "header_rep_data.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "game/camera/camera.h"
#include "game/character_stats.h"
#include "game/math/game_math.h"
#include "game/match_setup/pause_menu.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_end.h"
#include "game/match_setup/scene_skip.h"
#include "game/challenge/star_missions.h"
#include "game/match_setup/match_scene.h"
#include "game/batting/at_bat_results.h"
#include "game/minigame/bobomb_derby.h"
#include "game/minigame/wall_ball.h"
#include "game/minigame/barrel_batter.h"
#include "game/minigame/chain_chomp_sprint.h"
#include "game/minigame/piranha_panic.h"
#include "game/minigame/star_dash.h"
#include "game/minigame/minigame_models.h"
#include "game/minigame/minigame_effects.h"
#include "game/minigame/minigame_fielder_anim.h"
#include "game/sound/m_sound.h"
#include "game/stadium/stadium_framework.h"
#include "game/stadium/stadium_draw.h"
#include "game/animation/animation_dispatch.h"
#include "game/animation/scene_effects.h"
#include "game/batting/star_hit_sprites.h"
#include "game/minigame/minigame_winner_spotlight.h"
#include "musyx/musyx.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "main/ui/scene_transition.h"
#include "main/system/main.h"
#include "main/frontend/character_select.h"
#include "main/ui/spani_default.h"
#include "main/effects/particle_effects.h"
#include "main/graphics/shadow_blob.h"
#include "main/graphics/camera_projection.h"
#include "main/sound/menu_music.h"
#include "main/sound/menu_sound.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "game/camera/camera_script.h"
#include "main/system/memory_stack.h"
#include "main/system/scene_task_list.h"
#include "main/system/sub.h"
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/text/text.h"
#include "game/match_setup/loading_state.h"
#include "game/sound/sound_bank_loading.h"
#include "game/minigame/toy_field.h"
#include "game/minigame/minigame_tables.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "main/sound/sound_ids.h"
#include "game/data_only/gameplay_tables.h"
#include "game/hud/hud_scoreboard.h"
#include "main/frontend/stat_rating.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/character_tables.h"

// minigameParticipantCounts has this many entries per game: 4 solo difficulty rows, then the multiplayer row.
#define MINIGAME_PARTICIPANT_ROWS 5
// minigameChallengeOpponentPools has this many entries per game: the opponent count, then the pool.
#define MINIGAME_OPPONENT_POOL_STRIDE 7
// The European release's row for the toy field when Bowser is the Challenge captain.
#define MINIGAME_BOWSER_OPPONENT_POOL 6
// The row for the challenge game being set up.
#define MINIGAME_CHALLENGE_POOL_ROW EU_VALUE(poolRow, g_Minigame.GameMode_MiniGame)
// Frames a screen ignores input after it opens. Used by character select, the results screen and the end-of-game screen.
#define MINIGAME_INPUT_DELAY_FRAMES FRAMES(30)
// Frames the results wait takes before the unlock screens or the exit check.
#define MINIGAME_RESULTS_WAIT_FRAMES FRAMES(300)

// battingHandedness: left-handed fielding adds 2, left-handed batting adds 1
#define CHARACTER_HANDEDNESS(charID)                                         \
    (((CharacterStats*)&Static_Stats_Tables)[charID].stats.FieldingArm * 2 + \
     ((CharacterStats*)&Static_Stats_Tables)[charID].stats.BattingStance)

// A challenge or exhibition opponent pool holds this many CHAR_IDs per row.
#define MINIGAME_OPPONENT_POOL_SIZE 6
// Highest hit power a bob-omb result entry keeps in its count field.
#define BOD_RECORD_HIT_POWER_CAP 999

// Common .bss owned by this TU (0x355D4-0x37400): the only common between
// scene_effects.c's and star_missions.c's, and its slot is its own size.
// This file is its main reader.
MiniGameStruct g_Minigame;


#define CHAR_SELECT_BYTE(off) (((s8*)&charSelectStruct)[off])
#define CHAR_SELECT_UBYTE(off) (((u8*)&charSelectStruct)[off])

#define CAMSCRIPT_G(i) (*(CamScript*)((u8*)&g_Camera + 0x120 + (i) * 0x9BC))


E(u8, MINI_GAME_ID) minigameSelectMenuGameIDs[8] = {
#if VERSION >= VERSION_JP // the demos have Barrel Batter in second place
    MINI_GAME_ID_BOBOMB_DERBY, MINI_GAME_ID_WALLBALL, MINI_GAME_ID_CHAINCHOMP_SPRINT, MINI_GAME_ID_PIRANHA_PANIC,
    MINI_GAME_ID_BARREL_BATTER, MINI_GAME_ID_STAR_DASH, MINI_GAME_ID_MARIO_GRAND_PRIX, MINI_GAME_ID_NONE,
#else
    MINI_GAME_ID_BOBOMB_DERBY, MINI_GAME_ID_BARREL_BATTER, MINI_GAME_ID_WALLBALL, MINI_GAME_ID_CHAINCHOMP_SPRINT,
    MINI_GAME_ID_PIRANHA_PANIC, MINI_GAME_ID_STAR_DASH, MINI_GAME_ID_MARIO_GRAND_PRIX, MINI_GAME_ID_NONE,
#endif
};
u8 lbl_3_data_21270[8] = { 1, 4, 1, 4, 0, 3, 1, 0 };
u8 minigameIntroFrames[VIDEO_RATES][2] = {
    { 30, 60 },
#if VERSION >= VERSION_EU // 50 Hz
    { 25, 50 },
#endif
};
u8 minigameAIStrengthTable[8][5] = {
    { 0, 1, 2, 3, 0 },
    { 0, 1, 2, 2, 0 },
    { 0, 1, 2, 2, 0 },
    { 0, 1, 2, 2, 0 },
    { 0, 1, 2, 2, 0 },
    { 0, 1, 2, 2, 0 },
    { 0, 1, 2, 2, 0 },
    { 2, 2, 2, 2, 0 },
};
E(u8, CHAR_ID) minigame_exhibitionOpponentCharIDs[104] = {
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_PEACH, CHAR_ID_DAISY, CHAR_ID_DK, CHAR_ID_DIDDY,
    CHAR_ID_TOAD_RED, CHAR_ID_KOOPA_GREEN, CHAR_ID_BIRDO, CHAR_ID_PIANTA_BLUE, CHAR_ID_NOKI_BLUE, CHAR_ID_TOADSWORTH,
    CHAR_ID_YOSHI, CHAR_ID_DAISY, CHAR_ID_BABYMARIO, CHAR_ID_BABYLUIGI, CHAR_ID_PETEY, CHAR_ID_WALUIGI,
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_DK, CHAR_ID_PEACH, CHAR_ID_BOWSER, CHAR_ID_WARIO,
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_DK, CHAR_ID_PEACH, CHAR_ID_BOWSER, CHAR_ID_WARIO,
    CHAR_ID_PARAGOOMBA, CHAR_ID_MARIO, CHAR_ID_DAISY, CHAR_ID_BOO, CHAR_ID_WARIO, CHAR_ID_BRO_HAMMER,
    CHAR_ID_PARATROOPA_RED, CHAR_ID_TOADETTE, CHAR_ID_DIDDY, CHAR_ID_LUIGI, CHAR_ID_DRYBONES_GRAY, CHAR_ID_WALUIGI,
    CHAR_ID_BABYMARIO, CHAR_ID_BABYLUIGI, CHAR_ID_TOAD_RED, CHAR_ID_YOSHI, CHAR_ID_MONTY, CHAR_ID_DIXIE,
    CHAR_ID_BABYMARIO, CHAR_ID_BABYLUIGI, CHAR_ID_TOAD_RED, CHAR_ID_YOSHI, CHAR_ID_MONTY, CHAR_ID_DIXIE,
    CHAR_ID_BIRDO, CHAR_ID_SHYGUY_RED, CHAR_ID_BABYLUIGI, CHAR_ID_BOWSERJR, CHAR_ID_TOADSWORTH, CHAR_ID_GOOMBA,
    CHAR_ID_YOSHI, CHAR_ID_PETEY, CHAR_ID_PIANTA_BLUE, CHAR_ID_BOO, CHAR_ID_BABYMARIO, CHAR_ID_DAISY,
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_DK, CHAR_ID_PEACH, CHAR_ID_BOWSER, CHAR_ID_WARIO,
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_DK, CHAR_ID_PEACH, CHAR_ID_BOWSER, CHAR_ID_WARIO,
    CHAR_ID_GOOMBA, CHAR_ID_BIRDO, CHAR_ID_SHYGUY_RED, CHAR_ID_BOO, CHAR_ID_DIDDY, CHAR_ID_WARIO,
    CHAR_ID_KOOPA_GREEN, CHAR_ID_KINGBOO, CHAR_ID_BRO_HAMMER, CHAR_ID_PARATROOPA_RED, CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_WALUIGI,
    CHAR_ID_PARAGOOMBA, CHAR_ID_DK, CHAR_ID_PETEY, CHAR_ID_BOWSER, CHAR_ID_BOWSERJR, CHAR_ID_DRYBONES_GRAY,
    CHAR_ID_PARAGOOMBA, CHAR_ID_DK, CHAR_ID_PETEY, CHAR_ID_BOWSER, CHAR_ID_BOWSERJR, CHAR_ID_DRYBONES_GRAY,
    CHAR_ID_MARIO, CHAR_ID_MARIO,
};
f32 resultsFielderMinigameOffsets[7][4] = {
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f },
};
s16 minigameResultsFrames[VIDEO_RATES][2] = {
    { 120, 60 },
#if VERSION >= VERSION_EU // 50 Hz
    { 100, 50 },
#endif
};
VecXYZ bOD_bB_pitchBallPos = { 0.0f, 1.6f, 18.0f };
f32 bOD_bB_maxMovement[4] = { 0.005f, 0.005f, 0.005f, 0.005f };
u8 minigamePitchSpeeds_base[8] = { 120, 140, 160, 170, 190, 0, 0, 0 };
u8 bOD_pitchSpeedWeights[48] = {
    0, 100, 0, 0, 0, 0, 50, 50,
    0, 0, 0, 40, 0, 60, 0, 0,
    30, 10, 20, 40, 10, 20, 0, 20,
    50, 0, 0, 0, 65, 0, 0, 10,
    25, 30, 40, 0, 15, 15, 20, 20,
    20, 20, 20, 0, 0, 0, 50, 50,
};
u8 soloBODPitchSelectionType[8] = { 0, 0, 1, 2, 2, 3, 0, 0 };
u8 bOD_multiPitchSelectionTypes[4] = { 0, 2, 4, 0 };
u8 bOD_fireworkTimerRanges[VIDEO_RATES][4] = {
    { 25, 55, 15, 30 },
#if VERSION >= VERSION_EU // 50 Hz
    { 21, 46, 13, 25 },
#endif
};
u8 bOD_multiInningsAndPitches[8] = { 3, 3, 3, 3, 3, 3, 0, 0 };
s16 bOD_scoreConsts[10] = {
    50, 60, 70, 80, 90, 100, 25, 200,
    15, 0,
};
s16 bOD_challenge_nPitches_Points[4][2] = {
    { 10, 1000 },
    { 10, 1500 },
    { 10, 2000 },
    { 10, 0 },
};
s16 bODPowerThresholdsForVertAngles[6] = { 250, 260, 270, 280, 300, 0 };
s16 bOD_hitVertAngleRanges[7][2] = {
    0, 150, 270, 290, 280, 300, 290, 320,
    310, 340, 330, 360, 350, 380,
};
BODBallConsts bOD_ballConsts = { 0.001f, 1.7e+02f, 1.5f, 1.3e+02f };
s16 bOD_frameConsts[VIDEO_RATES][10] = {
    { 90, 30, 160, 90, 90, 128, 64, 10, 30, 90 },
#if VERSION >= VERSION_EU // 50 Hz
    { 75, 25, 133, 75, 75, 128, 64, 10, 25, 75 },
#endif
};
u16 minigameHudBodHomeRunPointsDelays[VIDEO_RATES][2] = {
    { 20, 70 },
#if VERSION >= VERSION_EU // 50 Hz
    { 17, 58 },
#endif
};
u8 bOD_bB_pitchRouletteTypes[8] = { 0, 1, 2, 4, 3, 5, 3, 0 };
u8 bOD_bB_pitchRouletteWeights[24] = {
    60, 30, 10, 0, 0, 0, 30, 40,
    10, 0, 10, 10, 20, 20, 20, 0,
    20, 20, 15, 10, 10, 0, 25, 40,
};
u8 bOD_bB_pitchRouletteWeightsDefault[8] = { 20, 20, 20, 0, 20, 20, 0, 0 };
u8 bOD_aiBaseWeights[8][3] = {
    { 0, 100, 0 },
    { 0, 100, 0 },
    { 0, 100, 0 },
    { 0, 100, 0 },
    { 0, 100, 0 },
    { 0, 100, 0 },
    { 0, 100, 0 },
    { 0, 100, 0 },
};
s8 bOD_aiTimingOffsetRanges[VIDEO_RATES][4][6] = {
    {
        { 0, 0, -6, 4, 0, 0 },
        { 0, 0, -4, 3, 0, 0 },
        { 0, 0, -3, 2, 0, 0 },
        { 0, 0, -3, 1, 0, 0 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 0, 0, -5, 3, 0, 0 },
        { 0, 0, -3, 2, 0, 0 },
        { 0, 0, -2, 1, 0, 0 },
        { 0, 0, -2, 1, 0, 0 },
    },
#endif
};
s8 bOD_aiChargeWeightsPerStreak[4][3] = {
    { 15, -10, 10 },
    { 10, -10, 10 },
    { 5, -10, 5 },
    { 5, -10, 5 },
};
s8 bOD_aiTimingWeightsPerStreak[4][3] = {
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
};
s8 bOD_aiChargeWeightsKingBomb[4][3] = {
    { 22, -20, 20 },
    { 15, -20, 20 },
    { 10, -20, 10 },
    { 5, -20, 10 },
};
s8 bOD_aiTimingWeightsKingBomb[4][3] = {
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
};
s8 bOD_aiChargeWeightsRandomPitch[4][3] = {
    { 35, -30, 30 },
    { 30, -30, 30 },
    { 20, -30, 20 },
    { 15, -30, 20 },
};
s8 bOD_aiTimingWeightsRandomPitch[4][3] = {
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
    { 0, 0, 0 },
};
f32 wallBall_pitcherWaitingOffsets[8] = { 0.0f, 0.0f, -5.0f, 25.0f, 5.0f, 25.0f, 1e+01f, 25.0f };
VecXYZ wallBall_wallPosTable[14] = {
    { 0.0f, 0.0f, 10.2f },
    { 0.0f, 0.0f, 8.5f },
    { 0.0f, 0.0f, 6.8f },
    { 0.0f, 0.0f, 5.1f },
    { 0.0f, 0.0f, 3.4f },
    { 0.0f, 0.0f, 1.7f },
    { 0.0f, 0.0f, 0.0f },
    { 0.0f, 2e+01f, 0.0f },
    { 0.0f, 23.0f, 0.0f },
    { 0.0f, 26.0f, 0.0f },
    { 0.0f, 29.0f, 0.0f },
    { 0.0f, 32.0f, 0.0f },
    { 0.0f, 35.0f, 0.0f },
    { 0.0f, 38.0f, 0.0f },
};
f32 wallBall_wallStateOffsets[VIDEO_RATES][6] = {
    { 0.0f, -0.5f, 0.0f, 0.0f, 0.0f, 0.2f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.0f, -0.6f, 0.0f, 0.0f, 0.0f, 0.24f },
#endif
};
VecXYZ wallBall_coinSpawnPositions[7] = {
    { 0.0f, 1.5f, 10.2f },
    { 0.0f, 1.5f, 8.5f },
    { 0.0f, 1.5f, 6.8f },
    { 0.0f, 1.5f, 5.1f },
    { 0.0f, 1.5f, 3.4f },
    { 0.0f, 1.5f, 1.7f },
    { 0.0f, 1.5f, 0.0f },
};
f32 wallBall_coinPhysicsConsts[VIDEO_RATES][5] = {
    { 0.2f, 0.1f, 0.0044f, 0.5f, 0.3f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.24f, 0.12f, 0.00528f, 0.6f, 0.36f },
#endif
};
u32 wallBall_nCoinsToGenerate[3] = { 0x1, 0x2, 0x5 };
s16 wallBall_pitchPowerAndCoinTable[12] = {
    30, 123, 150, 10, 17, 22, 17, 5,
    10, 15, 100, 50,
};
u8 wallBall_inningLimits[5] = { 3, 3, 3, 3, 3 };
u8 wallBall_inningLimitThreshold = 3;
s16 wallBall_lastInningMultiplier = 1;
f32 wallBall_wallBounceConsts[2] = { 0.1f, 0.1f };
s16 wallBall_frameConsts[VIDEO_RATES][5] = {
    { 90, 60, 90, 30, 60 },
#if VERSION >= VERSION_EU // 50 Hz
    { 75, 50, 75, 30, 50 },
#endif
};
f32 wallBall_wallMotionConsts[VIDEO_RATES][3] = {
    { 0.1f, 0.3f, 1.0f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.12f, 0.36f, 1.2f },
#endif
};
s8 wallBall_aiOffsetChance[4][7] = {
    { 90, 95, 100, 100, 100, 100, 80 },
#if VERSION >= VERSION_JP // 5 percent higher in the demos
    { 75, 80, 85, 85, 85, 90, 65 },
    { 55, 60, 65, 65, 65, 70, 40 },
    { 55, 60, 65, 65, 65, 70, 40 },
#else
    { 80, 85, 90, 90, 90, 95, 70 },
    { 60, 65, 70, 70, 70, 75, 45 },
    { 60, 65, 70, 70, 70, 75, 45 },
#endif
};
s8 wallBall_aiOffsetRange[4][2] = {
    { -40, 40 },
    { -30, 30 },
    { -20, 20 },
    { -15, 15 },
};
s8 wallBall_aiPerfectMissChance[4] = { 80, 60, 40, 30 };
VecXYZ barrelBaseCoordinates[15] = {
    { -8.4f, 0.0f, 25.0f },
    { -8.4f, 4.5f, 25.0f },
    { -8.4f, 9.0f, 25.0f },
    { -4.2f, 0.0f, 25.0f },
    { -4.2f, 4.5f, 25.0f },
    { -4.2f, 9.0f, 25.0f },
    { 0.0f, 0.0f, 25.0f },
    { 0.0f, 4.5f, 25.0f },
    { 0.0f, 9.0f, 25.0f },
    { 4.2f, 0.0f, 25.0f },
    { 4.2f, 4.5f, 25.0f },
    { 4.2f, 9.0f, 25.0f },
    { 8.4f, 0.0f, 25.0f },
    { 8.4f, 4.5f, 25.0f },
    { 8.4f, 9.0f, 25.0f },
};
f32 bB_barrelConsts[VIDEO_RATES][6] = {
    { 2e+01f, -1.0f, 2.1f, 4.5f, 0.2f, 0.1f },
#if VERSION >= VERSION_EU // 50 Hz
    { 20.0f, -1.0f, 2.1f, 4.5f, 0.24f, 0.12f },
#endif
};
s16 bB_dropConsts[VIDEO_RATES][3] = {
    { 3, 5, 10 },
#if VERSION >= VERSION_EU // 50 Hz
    { 3, 4, 10 },
#endif
};
s16 bB_challengePointsRequired[4] = { 1000, 1500, 2000, 0 };
u8 bB_turnConsts[12] = {
    15, 15, 15, 15, 5, 3, 3, 0,
    63, 0, 0, 0,
};
s16 bOD_bB_frameConsts[VIDEO_RATES][11] = {
    { 20, 30, 80, 180, 45, 4, 20, 30, 120, 130, 90 },
#if VERSION >= VERSION_EU // 50 Hz
    { 17, 25, 67, 150, 38, 4, 17, 25, 100, 130, 75 },
#endif
};
s8 bBAI_swingFrameOffsetByColumn[8] = { 1, 0, -1, -3, -4, 0, 0, 0 };
u8 bBAI_canPreferFewestBarrels[4] = { 1, 1, 1, 1 };
s8 bBAI_chanceToPreferFewestBarrels[4] = { 15, 20, 30, 50 };
s8 bBAI_chanceToMissTimeSwing[4] = { 70, 55, 45, 30 };
s8 bBAI_framesMistimedBy[VIDEO_RATES][4] = {
    { 3, 2, 2, 1 },
#if VERSION >= VERSION_EU // 50 Hz
    { 3, 2, 2, 1 },
#endif
};
s8 bBAI_chanceToOverrideVertAngleToMiddleRow[4] = { 30, 25, 15, 15 };
f32 ccs_resultsRunnerOffsets[4][2] = {
    { 1.5f, 0.0f },
    { 0.5f, 0.0f },
    { -0.5f, 0.0f },
    { -1.5f, 0.0f },
};
VecXYZ ccs_chompStartPos = { 0.0f, 0.0f, 18.5f };
s16 ccs_chompJumpRollWeights[5][9] = {
    { 50, 90, 110, 150, 150, 150, 150, 150, -1 },
    { 70, 110, 120, 140, 140, 140, 140, 140, -1 },
    { 100, 100, 100, 140, 140, 140, 140, 140, -1 },
    { 100, 100, 100, 140, 140, 140, 140, 140, -1 },
    { 100, 100, 100, 140, 140, 140, 140, 140, -1 },
};
u8 ccs_runnerStartBases[5][4] = {
    { 0, 1, 2, 3 },
    { 0, 1, 2, 3 },
    { 0, 1, 2, 3 },
    { 0, 1, 2, 3 },
    { 0, 1, 2, 3 },
};
u8 ccs_timeLimitSeconds[8] = { 60, 60, 60, 90, 60, 0, 0, 0 };
u8 ccs_itemWeightsByPhase[4][2] = {
    { 95, 5 },
    { 90, 10 },
    { 80, 20 },
    { 0, 0 },
};
CCSGemType ccs_itemGemCounts[4] = {
    { 1, 1 },
    { 5, 1 },
    { 1, 10 },
    { 0, 0 },
};
f32 ccs_coinPhysicsConsts[VIDEO_RATES][7] = {
    { 0.1f, 0.3f, 0.1f, 0.3f, -0.01f, 0.7f, 0.5f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.12f, 0.36f, 0.12f, 0.36f, -0.012f, 0.84f, 0.6f },
#endif
};
s16 ccs_coinLifetimeFrames = 120;
u8 ccs_chompTargetThresholds[5][3] = {
    { 180, 160, 150 },
    { 160, 140, 140 },
    { 130, DEMO_VALUE(100, 110), 100 },
    { 130, 120, 110 },
    { 150, 130, 110 },
};
CcsGameplayConsts ccs_gameplayConsts[VIDEO_RATES] = {
    {
        4.0f, 0.3f, 0.07f, 0.3f, 0.2f, 0.2f, 0.04f, 0.5f,
        { 0.05f, 0.05f, 0.1f, 0.1f },
        { 15.0f, 3e+01f },
        { 0.1f, 0.2f },
        0.04f, 1.8f,
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        4.0f, 0.36f, 0.084f, 0.36f, 0.24f, 0.24f, 0.048f, 0.6f,
        { 0.05f, 0.05f, 0.1f, 0.1f },
        { 12.0f, 24.0f },
        { 0.1f, 0.2f },
        0.048f, 2.16f,
    },
#endif
};
CcsTimingConsts ccs_timingConsts[VIDEO_RATES] = {
    { 90, 120, 60, 90, 180, 10, 20, 30, 50, 120, 10 },
#if VERSION >= VERSION_EU // 50 Hz
    { 75, 100, 50, 75, 150, 10, 20, 30, 50, 100, 10 },
#endif
};
CcsSpeedMults ccs_speedMults = { 0.85f, 2.0f };
s16 ccs_powerupTimers[VIDEO_RATES][3] = {
    { 545, 300, 180 },
#if VERSION >= VERSION_EU // 50 Hz
    { 454, 250, 150 },
#endif
};
s8 ccsAI_bPressDelayRanges[VIDEO_RATES][4][2] = {
    {
        { 30, 40 },
        { 10, 20 },
        { 5, 10 },
        { 5, 10 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 25, 33 },
        { 8, 17 },
        { 4, 8 },
        { 4, 8 },
    },
#endif
};
f32 ccsAI_targetDistThresholds[4] = { 0.7f, 0.6f, 0.5f, 0.4f };
s8 ccsAI_decisionDelayRanges[VIDEO_RATES][4][2] = {
    {
        { 30, 40 },
        { 20, 30 },
        { 15, 20 },
        { 10, 15 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 25, 33 },
        { 17, 25 },
        { 13, 17 },
        { 8, 13 },
    },
#endif
};
s16 ccsAI_evadeLeadRanges[VIDEO_RATES][4][2] = {
    {
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
    },
#endif
};
s16 ccsAI_evadeLeadRangesBehind[VIDEO_RATES][4][2] = {
    {
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
        { 0, 0 },
    },
#endif
};
s8 ccsAI_dodgeDelayRanges[VIDEO_RATES][4][2] = {
    {
        { 70, 80 },
        { 50, 60 },
        { 20, 30 },
        { 10, 20 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 58, 67 },
        { 42, 50 },
        { 17, 25 },
        { 8, 17 },
    },
#endif
};
s8 ccsAI_dodgeDelayRangesSpecial[VIDEO_RATES][4][2] = {
    {
        { 80, 90 },
        { 60, 70 },
        { 30, 40 },
        { 20, 30 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 67, 75 },
        { 50, 58 },
        { 25, 33 },
        { 17, 25 },
    },
#endif
};
s8 ccsAI_stopChances[4] = { 10, 20, 30, 30 };
s8 ccsAI_earliestStopCycles[4] = { 4, 5, 6, 7 };
u8 sD_timeLimitSeconds[8] = { 60, 60, 60, 90, 60, 0, 0, 0 };
VecXZ sD_fielderStartPositions[4] = {
    { 0.0f, 1e+01f },
    { -1e+01f, 2e+01f },
    { 1e+01f, 2e+01f },
    { 0.0f, 3e+01f },
};
VecXYZ sD_starSpawnPos = { 0.0f, 4.0f, 2e+01f };
f32 sD_coinPhysicsConsts[VIDEO_RATES][19] = {
    {
        0.28f, 0.3f, 0.05f, 0.18f, 0.03f, 0.25f, 0.55f, 0.5f,
        0.5f, 0.05f, 0.15f, -0.01f, 0.5f, 0.5f, 0.45f, 0.3f,
        0.05f, 0.08f, 0.25f,
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        0.336f, 0.36f, 0.06f, 0.216f, 0.036f, 0.3f, 0.66f, 0.6f,
        0.6f, 0.06f, 0.18f, -0.012f, 0.6f, 0.6f, 0.45f, 0.3f,
        0.06f, 0.096f, 0.3f,
    },
#endif
};
SDCoinConsts sD_coinConsts[VIDEO_RATES] = {
    { 15, 30, 1, 420, 128, 1, 10, 10 },
#if VERSION >= VERSION_EU // 50 Hz
    { 12, 24, 1, 336, 128, 1, 10, 10 },
#endif
};
f32 sD_starConsts[7] = { 14.0f, 15.0f, 1e+01f, 13.0f, 1.4f, 1.5f, 1.05f };
s16 sD_starTimings[VIDEO_RATES][6] = {
    { 480, 420, 600, 90, 100, 10 },
#if VERSION >= VERSION_EU // 50 Hz
    { 400, 350, 500, 75, 83, 10 },
#endif
};
s16 sD_fireBarWaveTimes[2][2] = {
    { 500, 505 },
    { -1, -1 },
};
s16 sD_fireBarAngleStep = 2;
VecXYZ sD_fireBarCenter = { 0.0f, 0.5f, 2e+01f };
f32 sD_fireBarRadii[3] = { 2.0f, 13.0f, 0.4f };
s16 sD_fireBarGrowParams[2] = { 60, 10 };
f32 sD_thwompConsts[VIDEO_RATES][9] = {
    { 3e+01f, 1.5f, 0.4f, 0.7f, 5e+01f, 0.5f, 6e+01f, 1.2e+02f, 3e+02f },
#if VERSION >= VERSION_EU // 50 Hz
    { 30.0f, 1.8f, 0.48f, 0.84f, 60.0f, 0.6f, 50.0f, 100.0f, 300.0f },
#endif
};
s16 sD_thwompSectorDivisors[4] = { 2, 3, 4, 4 };
s16 sD_thwompTimingRanges[4][4][2] = {
    {
        { 3, 5 },
        { 3, 5 },
        { 2, 5 },
        { 2, 5 },
},
    {
        { 3, 5 },
        { 2, 5 },
        { 2, 4 },
        { 2, 4 },
},
    {
        { 3, 5 },
        { 2, 4 },
        { 1, 3 },
        { 1, 3 },
},
    {
        { 3, 5 },
        { 2, 4 },
        { 1, 3 },
        { 1, 3 },
},
};
s16 sD_thwompHoverSeconds[4][4] = {
    { 4, 4, 3, 3 },
    { 4, 3, 2, 2 },
    { 4, 3, 2, 1 },
    { 4, 3, 2, 1 },
};
s16 sD_cameraShakeDuration[VIDEO_RATES] = {
    20,
#if VERSION >= VERSION_EU // 50 Hz
    16,
#endif
};
f32 sD_cameraShakeAmplitude = 0.2f;
SDPowerupConsts sD_powerupConsts[VIDEO_RATES] = {
    { 0.3f, 0.15f, -0.01f, 0.85f, 1.5f, 0.5f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.36f, 0.18f, -0.012f, 0.85f, 1.5f, 0.5f },
#endif
};
s16 sD_powerupTimers[VIDEO_RATES][3] = {
    { 60, 300, 300 },
#if VERSION >= VERSION_EU // 50 Hz
    { 50, 250, 250 },
#endif
};
u8 sD_powerupRollThreshold = 80;
f32 sD_stunPushFactors[VIDEO_RATES][2] = {
    { 0.1f, 0.95f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.12f, 0.96f },
#endif
};
s16 sD_frameConsts[VIDEO_RATES][4] = {
    { 90, 120, 180, 10 },
#if VERSION >= VERSION_EU // 50 Hz
    { 75, 100, 150, 10 },
#endif
};
f32 sD_aiSprintThresholds[4] = { 1.0f, 1.2f, 1.3f, 1.3f };
f32 sD_aiHolderChaseRadii[4] = { 3.0f, 4.0f, 5.0f, 6.0f };
f32 sD_aiThwompAvoidRadii[4] = { 2.0f, 3.0f, 5.0f, 6.0f };
f32 sD_aiPowerup2Radii[4] = { 2.0f, 3.0f, 4.0f, 5.0f };
f32 sD_aiPowerup1Radii[4] = { 3.0f, 4.0f, 6.0f, 7.0f };
f32 sD_aiCoinBagRadii[4] = { 3.0f, 4.0f, 6.0f, 7.0f };
s8 sD_aiFireBarWideAvoidChance[4] = { 30, 20, 10, 5 };
s16 sD_aiTurnDivisors[VIDEO_RATES][4] = {
    { 15, 10, 9, 8 },
#if VERSION >= VERSION_EU // 50 Hz
    { 13, 8, 7, 6 },
#endif
};
VecXYZ pP_fielderStartPositions[4] = {
    { -7.5f, 0.0f, 0.0f },
    { -2.5f, 0.0f, 0.0f },
    { 2.5f, 0.0f, 0.0f },
    { 7.5f, 0.0f, 0.0f },
};
PPSpawnerTable pP_spawnerPositions = {
    {
        { { 14.0f, 0.0f, 18.0f }, { 14.0f, 6.0f, 18.0f }, { 1e+01f, 5.0f, 15.0f }, { 14.0f, 7.0f, 18.0f } },
        { { 0.0f, 0.0f, 3e+01f }, { 0.0f, 6.0f, 3e+01f }, { 0.0f, 5.0f, 25.0f }, { 0.0f, 7.0f, 3e+01f } },
        { { -14.0f, 0.0f, 18.0f }, { -14.0f, 6.0f, 18.0f }, { -1e+01f, 5.0f, 15.0f }, { -14.0f, 7.0f, 18.0f } },
        { { 14.0f, 0.0f, 18.0f }, { 14.0f, 6.5f, 18.0f }, { 13.5f, 7.5f, 17.5f }, { 14.0f, 1e+01f, 18.0f } },
        { { 0.0f, 0.0f, 3e+01f }, { 0.0f, 6.5f, 3e+01f }, { 0.0f, 7.5f, 25.0f }, { 0.0f, 1e+01f, 3e+01f } },
        { { -14.0f, 0.0f, 18.0f }, { -14.0f, 6.5f, 18.0f }, { -13.5f, 7.5f, 17.5f }, { -14.0f, 1e+01f, 18.0f } },
        { { 0.0f, 0.0f, -1e+01f }, { 0.0f, 0.0f, -1e+01f }, { 0.0f, 0.0f, -1e+01f }, { 0.0f, 0.0f, -1e+01f } },
    },
    { 1.5f, 1.75f },
};
f32 pP_spawnerYRanges[4] = { 0.35f, 1.0f, 0.35f, 1.0f };
f32 pP_standYOffsets[2] = { 0.0f, 1.0f };
VecXYZ pP_goalBallPositions[4][3] = {
    { { -7.5f, 1.0f, -2.0f }, { -7.5f, 0.5f, -4.0f }, { -7.5f, 0.0f, -6.0f } },
    { { -2.5f, 1.0f, -2.0f }, { -2.5f, 0.5f, -4.0f }, { -2.5f, 0.0f, -6.0f } },
    { { 2.5f, 1.0f, -2.0f }, { 2.5f, 0.5f, -4.0f }, { 2.5f, 0.0f, -6.0f } },
    { { 7.5f, 1.0f, -2.0f }, { 7.5f, 0.5f, -4.0f }, { 7.5f, 0.0f, -6.0f } },
};
s16 pP_spawnDelayRange[VIDEO_RATES][2] = {
    { 30, 45 },
#if VERSION >= VERSION_EU // 50 Hz
    { 25, 38 },
#endif
};
s16 pP_bigPiranhaTimes[5][6] = {
    { 20, 30, 20, 50, 60, 50 },
    { 20, 30, 20, 50, 60, 50 },
    { 20, 30, 20, 50, 60, 50 },
    { 40, 60, 40, 70, 90, 70 },
    { 20, 30, 20, 50, 60, 50 },
};
s16 lbl_3_data_21E04[VIDEO_RATES][2] = {
    { 180, 240 },
#if VERSION >= VERSION_EU // 50 Hz
    { 150, 200 },
#endif
};
u8 pP_timeLimitSeconds[8] = { 60, 60, 60, 90, 60, 0, 0, 0 };
u8 pP_hitsRequiredByKind[8] = { 5, 5, 5, 5, 30, 40, 0, 0 };
u8 pP_piranhaPoints[4] = { 1, 1, 2, 2 };
u8 pP_throwFramesRange[VIDEO_RATES][2] = {
    { 45, 30 },
#if VERSION >= VERSION_EU // 50 Hz
    { 38, 25 },
#endif
};
s8 pP_opponentRankWeights[3] = { 70, 20, 10 };
f32 pP_ballPhysicsConsts[VIDEO_RATES][17] = {
    {
        0.5f, 2.0f, 0.25f, 1.0f, 0.75f, 1.0f, 0.75f, 1.0f,
        0.3f, 0.3f, 0.2f, -0.01f, 0.99f, 0.75f, 1.0f, 3.0f,
        0.01f,
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        0.5f, 2.0f, 0.25f, 1.0f, 0.75f, 1.0f, 0.75f, 1.0f,
        0.36f, 0.36f, 0.24f, -0.012f, 1.0f, 0.75f, 1.2f, 3.6f,
        0.012f,
    },
#endif
};
s16 pP_frameConsts[VIDEO_RATES][25] = {
    {
        90, 10, 30, 15, 5, 30, 30, 30,
        40, 15, 180, 30, 115, 15, 30, 60,
        10, 90, 30, 0, 150, 50, 80, 60,
        3,
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        75, 10, 25, 13, 4, 25, 25, 25,
        33, 13, 150, 25, 96, 13, 25, 50,
        8, 75, 25, 0, 125, 42, 67, 50,
        3,
    },
#endif
};
u8 pP_aiActionWeights[4][4] = {
    { 0, 10, 20, 70 },
    { 15, 15, 30, 40 },
    { 40, 20, 20, 20 },
    { 50, 20, 20, 20 },
};
s16 pP_aiActionDelayRanges[VIDEO_RATES][4][2] = {
    {
        { 30, 60 },
        { 20, 35 },
        { 8, 15 },
        { 8, 15 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 25, 50 },
        { 17, 29 },
        { 7, 13 },
        { 7, 13 },
    },
#endif
};
s8 pP_aiAnyThrowChance[4] = { 70, 40, 20, 15 };
s8 pP_aiBombPlayerChance[4] = { 30, 50, 70, 85 };
u8 minigameGrandPrixRankPoints[4] = { 10, 6, 3, 0 };
u32 CommonUIFiles_minigame[62][4] = {
    { ASSET_TEX_IN_GAME_HUD_TEXT_COUNTS_TEAM_NAMES_RESULTS },
    { ASSET_TEX_HUD_FRAMES },
    { ASSET_TEX_CONTROLS_SCREEN },
    { ASSET_TEX_RESULTS_AND_RANKING_SCREENS },
    { ASSET_TEX_PLAY_CALL_TEXT_DOUBLE_LIGHTNING },
    { ASSET_TEX_MENU_BARS_AND_CURSORS },
    { ASSET_TEX_HELP_SCREENS_BATTING_MARIO },
    { ASSET_TEX_HELP_SCREENS_PITCHING_BOWSER },
    { ASSET_TEX_HELP_SCREENS_3 },
    { ASSET_TEX_HELP_SCREENS_4 },
    { ASSET_TEX_HELP_SCREENS_5 },
    { ASSET_TEX_HELP_SCREENS_6 },
    { ASSET_TEX_HELP_SCREENS_7 },
    { ASSET_TEX_HELP_SCREENS_8 },
    { ASSET_TEX_PRACTICE_ICONS_BALL_BAT_GOOD_JOB },
    { ASSET_TEX_TEXT_GLYPH_SHEETS },
    { ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS },
    { ASSET_TEX_TEAM_NAME_LOGOS_MARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_LUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_PEACH },
    { ASSET_TEX_TEAM_NAME_LOGOS_DAISY },
    { ASSET_TEX_TEAM_NAME_LOGOS_YOSHI },
    { ASSET_TEX_TEAM_NAME_LOGOS_BIRDO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR },
    { ASSET_TEX_HELP_TEXT_PAGES },
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
    { ASSET_TEX_RECORDS_BOOK },
    { ASSET_STADIUM_PREVIEWS },
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
    { ASSET_TEX_TITLE_SCREEN_LOGO_AND_ARTWORK },
    { ASSET_TEX_TITLE_SCREEN_MARIO_AND_DK_ARTWORK },
    { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP },
    { ASSET_TEX_CHARACTER_PORTRAITS_DOTTED },
    { ASSET_TEX_BLANK_TEXTURE_1 },
    { ASSET_TEX_BLANK_TEXTURE_2 },
    { ASSET_TEX_BLANK_TEXTURE_3 },
    { ASSET_TEX_BLANK_TEXTURE_4 },
    { ASSET_TEX_BLANK_TEXTURE_5 },
    { ASSET_TEX_BLANK_TEXTURE_6 },
    { ASSET_TEX_BLANK_TEXTURE_7 },
    { ASSET_TEX_LOADING_TIP_WELCOME_TO_MARIO_SUPERSTAR_BASEBALL },
    { ASSET_TEX_LOADING_TIP_WHAT_S_A_STAR_CHANCE },
    { ASSET_TEX_LOADING_TIP_STAR_CHANCE },
    { ASSET_TEX_LOADING_TIP_WHAT_S_CHEMISTRY },
    { ASSET_TEX_LOADING_TIP_WATCH_YOUR_STAMINA },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_BLOCKS },
    { ASSET_TEX_LOADING_TIP_WATCH_OUT_FOR_BARRELS },
    { ASSET_TEX_LOADING_TIP_CAREFUL_WHEN_YOU_CROSS_THE_RIVER },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_A_KLAPTRAP },
    { ASSET_TEX_LOADING_TIP_STAY_AWAY_FROM_CHAIN_CHOMPS },
    { ASSET_TEX_LOADING_TIP_FORECAST_SANDSTORMS },
    { ASSET_TEX_LOADING_TIP_TEAM_STARS_ARE_HIDDEN_IN_THE_SAND },
    { ASSET_TEX_LOADING_TIP_PIRANHA_PLANT_INFESTATION },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_STAR_PIRANHA_PLANT },
    { ASSET_TEX_LOADING_TIP_THWOMPS_CAN_BE_A_PAIN },
    { ASSET_TEX_LOADING_TIP_DON_T_GET_BURNT },
    { ASSET_TEX_LOADING_TIP_AIM_FOR_THE_STAR_PANEL },
};

void minigameSimulation(void) {

    if (g_Minigame.pauseInd != 0) {
        minigamePause();
        return;
    }

    g_GameLogic.hudElementLoadingInd = 0;
    g_GameLogic.hudHiddenBetweenPlays = 0;
    SATURATING_INCREMENT(g_Ball.totalFramesAtPlay);

    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_0x1B:
        minigames_0x1B();
        break;
    case GAME_STATUS_MINIGAME_SELECT:
        minigameSelectSwitcher();
        break;
    case GAME_STATUS_TOY_STADIUM_LOAD:
        toyFieldStadiumLoad();
        break;
    case GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT:
        toyFieldCharSelectSwitcher();
        break;
    case GAME_STATUS_MINIGAME_READY:
        minigameReadySwitcher();
        break;
    case GAME_STATUS_GAME_START_MOVIE:
        minigameStartSwitcher();
        break;
    case GAME_STATUS_0x23:
        minigames_0x23();
        break;
    case GAME_STATUS_MVP_END_GAME:
        minigameEndSwitcher();
        break;
    case GAME_STATUS_0x24:
        minigameResultsSwitcher();
        break;
    case GAME_STATUS_MINIGAME_POST_MENU:
        postMinigame();
        break;
    case GAME_STATUS_0x26:
        minigames_0x26();
        break;
    case GAME_STATUS_0x28:
        minigames_0x28();
        break;
    case GAME_STATUS_0x29:
        minigameGrandPrixNextRound();
        break;
    case GAME_STATUS_0x27:
        minigames_0x27();
        break;
    case GAME_STATUS_0x25:
        minigames_0x25();
        break;
    default:
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            bobOmbDerbySwitcher();
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
            wallBallSituationSwitcher();
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            barrelBatterSwitcher();
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
            chainChompSprintSwitcher();
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
            piranhaPanicSwitcher();
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
            starDashSwitcher();
        }
        if (g_Minigame.minigameFramesRemaining == FRAMES_PER_SECOND * 10) {
            callSfx(SFX_MINI_TEN_SECONDS_LEFT);
        }
        break;
    }
}

void minigames_init(void) {
    int i;

    g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_MINI_GAME_MENU;
    insertSceneTask(initCameraTask, 2);
    insertSceneTask(drawStadium, 4);
    g_Scores.inningLimit = 5;
    g_Scores.maxNumberOfExtraInnings = 5;
    g_Minigame.nextGameStatus = GAME_STATUS_MINIGAME_SELECT;
    g_Minigame.selectMenuCursor = 0;
    g_Minigame._19E2 = 0;
    g_Minigame.extraOpponentCursor = 0;
    g_Minigame.targetParticipantCount = 1;
    g_Minigame.joinedPlayerCount = 1;
    g_Minigame.GameMode_MiniGame = MINI_GAME_ID_BOBOMB_DERBY;
    g_Minigame.soloMinigameDifficulty = MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_EASY;
#if VERSION < VERSION_JP // the demos always play the solo game for points
    g_Minigame.soloMinigameDifficulty = MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE;
#endif
    g_Minigame.loadedStadiumID = -1;
    g_Minigame.charLoadSlot = -1;
    g_Minigame._19A7 = 4;
    g_Minigame.pauseInd = FALSE;
    g_Minigame.grandPrixInd = FALSE;
    g_Minigame.grandPrixWonInd = FALSE;
    g_Minigame.challengeModeInd = FALSE;
    g_Minigame.starDashStarHolderSigned = -1;
    g_Minigame.minigameInactiveInd = TRUE;
    g_Minigame.challenge_minigame_haven_tWonYetIndicator = TRUE;
    g_Minigame.endSequencePhase = END_SEQUENCE_PHASE_IDLE;

    g_Minigame.grandPrixFinalHumanCount = 0;
    g_Minigame.charReselectInd = 0;
    g_Minigame.retryInd = FALSE;
    g_Minigame.nextDifficultyInd = 0;
    g_Minigame.grandPrixNewBestInd[0] = FALSE;
    g_Minigame.menuMusicStartedInd = FALSE;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_EMPTY;
        g_Minigame.selectSlots[i].charID = CHAR_ID_NONE;
        g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
        g_Minigame.selectSlots[i].pendingCharID = CHAR_ID_NONE;
        g_Minigame.selectSlots[i].charReadyInd = FALSE;
        g_Minigame.selectSlots[i].charReadyPrevInd = 0;
        g_Minigame.charLoadQueue[i] = -1;
        g_Minigame.charChangeFrames[i] = FRAMES(20);
        g_Minigame.charLoadPending[i] = FALSE;
        g_Minigame.playerSlots.aiStrength[i] = 0;
        g_Minigame.playerSlots.superstarBoostInd[i] = 0;
    }
    g_Minigame.charLoadStartedInd = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xB9)] = 0;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        g_Minigame.challengeModeInd = TRUE;
        g_Minigame.selectSlotState[g_d_GameSettings.humanMinigameSlot] = scoutState.humanTeam = g_d_GameSettings.humanMinigameSlot;
        g_Minigame.GameMode_MiniGame = g_d_GameSettings.minigameID;
        clearScoutState();
        g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
        SetGameStatus(GAME_STATUS_0x1B);
    } else {
        SetGameStatus(GAME_STATUS_0x1B);
    }
}

// g_GameLogic.gameStatusStep in minigames_0x1B (the step after GAME_STATUS_0x1B)
typedef enum _MINIGAME_PREP_STEP {
    MINIGAME_PREP_STEP_RESET_HUD = 0,
} MINIGAME_PREP_STEP;

void minigames_0x1B(void) {
    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_PREP_STEP_RESET_HUD:
        g_MatchHudState[MATCH_HUD_BYTE(0xD8)] = 0;
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        g_GameLogic.gameStatusStep++;
        break;
    }
    hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
    SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
}

// g_GameLogic.gameStatusStep in minigames_0x25
typedef enum _MINIGAME_CHALLENGE_PREP_STEP {
    MINIGAME_CHALLENGE_PREP_STEP_SETUP_ROSTER = 0,
} MINIGAME_CHALLENGE_PREP_STEP;

void minigames_0x25(void) {
    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_CHALLENGE_PREP_STEP_SETUP_ROSTER:
        minigames_setupChallengeRoster();
        g_MatchHudState[MATCH_HUD_BYTE(0xD8)] = 0;
        g_GameLogic.gameStatusStep++;
        break;
    }
    minigames_fillRoster();
    SetGameStatus(GAME_STATUS_MINIGAME_READY);
}

void minigames_setupChallengeRoster(void) {
    int pool[MINIGAME_OPPONENT_POOL_SIZE];
    int i;
    int opponentCount;
    int slot;
    int pick;
    int k;
#if VERSION >= VERSION_EU
    int poolRow;
#endif

    g_Minigame.GameMode_MiniGame = g_d_GameSettings.minigameID;
    g_Minigame.selectSlotState[g_d_GameSettings.humanMinigameSlot] = 0;
    opponentCount = 0;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_d_GameSettings.humanMinigameSlot == i) {
            g_Minigame.selectSlots[i].charID = (s8)g_d_GameSettings.humanMinigameCharID;
            g_Minigame.selectSlots[i].confirmedInd = TRUE;
        } else {
            g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_CPU;
            opponentCount++;
            g_Minigame.playerSlots.aiStrength[i] = minigameChallengeAIStrength[g_d_GameSettings.challengeDifficulty];
            if (opponentCount >= minigameChallengeOpponentCounts[g_Minigame.GameMode_MiniGame]) {
                break;
            }
        }
    }

    g_Minigame.miniGameNumberOfParticipants = minigameChallengeOpponentCounts[g_Minigame.GameMode_MiniGame] + 1;
    g_Minigame.humanPlayerCount = 1;
    g_Minigame.multiPlayerInd = TRUE;
    g_Minigame.soloMinigameDifficulty = MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_EASY;
#if VERSION >= VERSION_EU
    poolRow = g_Minigame.GameMode_MiniGame;
    if (poolRow == 0 && g_Challenge.captain == CHALLENGE_CAPTAIN_BOWSER) {
        poolRow = MINIGAME_BOWSER_OPPONENT_POOL;
    }
#endif
    for (k = 0; k < MINIGAME_OPPONENT_POOL_SIZE; k++) {
        pool[k] = (minigameChallengeOpponentPools + MINIGAME_CHALLENGE_POOL_ROW * MINIGAME_OPPONENT_POOL_STRIDE)[k + 1];
    }
    for (i = 0, slot = 0; i < minigameChallengeOpponentCounts[g_Minigame.GameMode_MiniGame]; i++) {
        for (;;) {
            if (g_Minigame.selectSlotState[slot] == MINIGAME_SLOT_STATE_CPU) {
                break;
            }
            slot++;
        }
        pick = RandomInt_Sim(minigameChallengeOpponentPools[MINIGAME_CHALLENGE_POOL_ROW * MINIGAME_OPPONENT_POOL_STRIDE] - i);
        for (k = 0; k < MINIGAME_OPPONENT_POOL_SIZE; k++) {
            if (pool[k] == (u8)CHAR_ID_NONE) {
                continue;
            }
            if (pick == 0) {
                g_Minigame.selectSlots[slot].charID = pool[k];
                g_Minigame.selectSlots[slot].confirmedInd = TRUE;
                slot++;
                pool[k] = (u8)CHAR_ID_NONE;
                break;
            }
            pick--;
        }
    }
}

static inline void minigameStadiumSetup(void) {
    g_Minigame.loadedStadiumID = -1;
    FrameCountOfEntireGame.loadingDone = FALSE;
    g_d_GameSettings.StadiumID = mapping_minigame_Stadium[g_Minigame.GameMode_MiniGame];
    g_d_GameSettings.miniGameStadiumIndicator = FALSE;
    if (g_d_GameSettings.StadiumID == STADIUM_ID_MARIO_STADIUM || g_d_GameSettings.StadiumID == STADIUM_ID_PEACH_GARDEN
        || g_d_GameSettings.StadiumID == STADIUM_ID_BOWSERS_CASTLE || g_d_GameSettings.StadiumID == STADIUM_ID_YOHSI_PARK) {
        g_d_GameSettings.miniGameStadiumIndicator = TRUE;
    }
    insertSceneTask(manageStadiumLoading, 0);
}

void minigames_startStadiumLoad(void) {
    if (g_Minigame.loadedStadiumID >= 0) {
        hugeAnimStruct.stadiumVisible = 0;
        cleanupStadium();
        freeStadiumFile();
    }
    minigameStadiumSetup();
}

BOOL minigames_isStadiumLoading(void) {
    if (g_Minigame.loadedStadiumID == -1) {
        if (FrameCountOfEntireGame.loadingDone != 0) {
            g_Minigame.loadedStadiumID = mapping_minigame_Stadium[g_Minigame.GameMode_MiniGame];
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

void minigameQueueHudEvent(u8 eventType, s16 delayFrames) {
    g_Minigame.hudEventType = eventType;
    g_Minigame.hudEventDelayFrames = delayFrames;
}

// g_GameLogic.gameStatusStep in toyFieldStadiumLoad
typedef enum _TOY_FIELD_LOAD_STEP {
    TOY_FIELD_LOAD_STEP_RESET = 0,
    TOY_FIELD_LOAD_STEP_SOUND_BANK = 1,
    TOY_FIELD_LOAD_STEP_UI = 2,
    TOY_FIELD_LOAD_STEP_MINIGAME_UI = 3, // only for minigames, not the toy field alone
} TOY_FIELD_LOAD_STEP;

void toyFieldStadiumLoad(void) {

    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_LOAD_STEP_RESET:
        setStadiumSoundReverb(-1);
        minigameCharSelectReset();
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        g_GameLogic.gameStatusStep++;
        // fallthrough
    case TOY_FIELD_LOAD_STEP_SOUND_BANK:
        if (soundBank_loadCharacterSelectGroupStep()) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case TOY_FIELD_LOAD_STEP_UI:
        if (loadUIContainer(CommonUIFiles_minigame[29], 9)) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case TOY_FIELD_LOAD_STEP_MINIGAME_UI:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            if (loadUIContainer(CommonUIFiles_minigame[13], 0x11)) {
                g_GameLogic.gameStatusStep++;
            }
        } else {
            g_GameLogic.gameStatusStep++;
        }
        break;
    default:
        allocToyFieldAnimBanks();
        insertSceneTask(startMenuMusic, 1);
        g_Minigame.menuMusicStartedInd = 1;
        SetGameStatus(g_Minigame.nextGameStatus);
        break;
    }
}

void minigameSelectSwitcher(void) {
    u8 mode;

    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_SELECT_STEP_FADE_IN_START:
        changeScene(SCENE_TRANSITION_RANDOM_IN, 6);
        g_GameLogic.gameStatusStep++;
        g_GameLogic.framesInGameStatus_copy = 0;
        hugeAnimStruct.stadiumVisible = 0;
        g_Minigame.selectedDifficulty = 0;
        break;
    case MINIGAME_SELECT_STEP_WAIT_FADE_IN:
        if (g_GameLogic.framesInGameStatus_copy > 20) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_SELECT_STEP_MENU:
        minigameSelectMenuUpdate();
        g_GameLogic.framesInGameStatus_copy = 0;
        break;
    case MINIGAME_SELECT_STEP_WAIT_CONFIRM:
        if (g_MatchHudState[MATCH_HUD_BYTE(0xBB)] == 0) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_SELECT_STEP_CONFIRM:
        mode = g_Minigame.GameMode_MiniGame;
        if (mode >= MINI_GAME_ID_BOBOMB_DERBY && mode <= MINI_GAME_ID_STAR_DASH) {
            if (g_Minigame.challengeModeInd != 0) {
                g_Minigame.selectedDifficulty = 0;
            } else {
                g_Minigame.selectedDifficulty = g_d_GameSettings.minigameUnlockedDifficulty[mode - MINI_GAME_ID_BOBOMB_DERBY];
            }
        }
        SetGameStatus(GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT);
        break;
    case MINIGAME_SELECT_STEP_EXIT_PROMPT:
        switch (exitMenu_main(g_Controls[g_System.titlePort].newButtonInput)) {
        case EXIT_MENU_RESULT_QUIT:
#if VERSION < VERSION_JP // the demos also note that the game goes back to the menus
            setReturnToMenuAfterMatch(1);
#endif
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep++;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            g_GameLogic.gameStatusStep = MINIGAME_SELECT_STEP_MENU;
            break;
        }
        break;
    case MINIGAME_SELECT_STEP_FADE_OUT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            stopMenuMusic();
            g_Minigame.menuMusicStartedInd = FALSE;
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_SELECT_STEP_LEAVE:
        messageBox_forceClosed();
        g_GameLogic.framesOfExitingToMenu = 1;
        break;
    }
}

void minigameSelectMenuUpdate(void) {
    InputStruct* input = &g_Controls[g_System.titlePort];

    if (g_MatchHudState[MATCH_HUD_BYTE(0xBB)] == 0) {
        if (input->newButtonInput & INPUT_BUTTON_A) {
            u8 id = minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor];

            if (id == MINI_GAME_ID_STAR_DASH && g_d_GameSettings.minigameUnlockLevel < 1) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (id == MINI_GAME_ID_MARIO_GRAND_PRIX && g_d_GameSettings.minigameUnlockLevel < 2) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else {
                g_GameLogic.gameStatusStep = MINIGAME_SELECT_STEP_WAIT_CONFIRM;
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        } else if (input->newButtonInput & INPUT_BUTTON_B) {
            exitMenu_resetFrame();
            g_GameLogic.gameStatusStep = MINIGAME_SELECT_STEP_EXIT_PROMPT;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
#if VERSION >= VERSION_JP // the cursor can't be moved in the demos
        } else if (input->repeatButtonInput & INPUT_BUTTON_LEFT) {
            if ((s8)g_Minigame.selectMenuCursor != 0) {
                g_Minigame.selectMenuCursor--;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        } else if (input->repeatButtonInput & INPUT_BUTTON_RIGHT) {
            if ((s8)g_Minigame.selectMenuCursor < 6) {
                g_Minigame.selectMenuCursor++;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
#endif
        }
    }
    g_Minigame.GameMode_MiniGame = minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor];
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_MARIO_GRAND_PRIX) {
        g_Minigame.grandPrixInd = TRUE;
    } else {
        g_Minigame.grandPrixInd = FALSE;
    }
    g_MatchHudState[MATCH_HUD_BYTE(0xB9)] = g_Minigame.selectMenuCursor;
}

void toyFieldCharSelectSwitcher(void) {
    int i;
    int j;

    if (g_GameLogic.gameStatusStep <= TOY_FIELD_CHAR_SELECT_STEP_PICK) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.selectSlots[i].charReadyPrevInd = g_Minigame.selectSlots[i].charReadyInd;
            g_Minigame.selectSlots[i].charReadyInd = TRUE;
        }
    }
    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_CHAR_SELECT_STEP_SETUP:
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.selectSlotState[i] == MINIGAME_SLOT_STATE_CPU) {
                g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_EMPTY;
            }
            g_Minigame.playerSlots.aiStrength[i] = 0;
            g_Minigame.charLoadPending[i] = TRUE;
        }
        if (g_Minigame.challengeModeInd != 0) {
            charGrid_initValues(1, 1, 1, 1, 1, 0);
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                if ((s8)g_Challenge.characters[i].recruitmentStatus != CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                    markCharacterUnavailable(i);
                }
            }
            g_Minigame.selectSlots[scoutState.humanTeam].charID = g_d_GameSettings.humanMinigameCharID;
        } else {
            charGrid_initValues(1, 1, 1, 1, 1, 1);
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.selectSlotState[i] < MINIGAME_SLOT_STATE_HUMAN) {
                    g_Minigame.selectSlots[i].charID = CHAR_ID_NONE;
                }
            }
        }
        for (i = 0; i < MINIGAME_PLAYER_COUNT - 1; i++) {
            if (g_Minigame.selectSlots[i].charID >= 0) {
                for (j = i + 1; j < MINIGAME_PLAYER_COUNT; j++) {
                    if (g_Minigame.selectSlots[i].charID == g_Minigame.selectSlots[j].charID) {
                        g_Minigame.selectSlots[j].charID = MINIGAME_CHAR_TAKEN;
                    }
                }
            }
        }
        charGrid_setCursors(1, g_Minigame.selectSlots[0].charID, g_Minigame.selectSlots[1].charID,
                            g_Minigame.selectSlots[2].charID, g_Minigame.selectSlots[3].charID, 1);
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.selectSlots[i].confirmedInd = FALSE;
            g_Minigame.charChangeFrames[i] = FRAMES(20);
        }
        hugeAnimStruct.stadiumVisible = 0;
        hugeAnimStruct.loadState = 0;
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF_CENTER;
        g_Minigame.charSelectOpponentSlot = -1;

        g_GameLogic.framesInGameStatus_copy = 0;
        g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
        g_Minigame._19E2 = 0;
        g_Minigame.extraOpponentCursor = 0;
        if (g_Minigame.menuMusicStartedInd == 0) {
            insertSceneTask(startMenuMusic, 1);
        }
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.gameStatusStep++;
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_FADE_IN:
        if (g_GameLogic.framesInGameStatus_copy == 1) {
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.selectSlotState[i] == MINIGAME_SLOT_STATE_HUMAN) {
                    g_Minigame.selectSlots[i].charID = charGrid_moveCursor(i, 0, 0, 0, 0);
                    g_Minigame.selectSlots[i].onBottomControlInd = 0;
                    g_Minigame.battingHandedness[i] = CHARACTER_HANDEDNESS(g_Minigame.selectSlots[i].charID);
                    g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                }
            }
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
        }
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(30)) {
            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
            if (g_Minigame.charReselectInd != 0) {
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DIFFICULTY;
                g_Minigame.charReselectInd = 0;
                g_Minigame.selectSlots[g_System.titlePort].confirmedInd = TRUE;
                charGrid_setSlotTeam(g_System.titlePort, g_Minigame.selectSlots[g_System.titlePort].charID, TRUE);
            }
            g_GameLogic.gameStatusStep++;
            g_GameLogic.framesInGameStatus_copy = 0;
        }
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_PICK:
        minigameCharSelectUpdate();
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_EXIT_PROMPT:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            if (g_GameLogic.framesInGameStatus_copy > 20) {
                switch (exitMenu_main(g_Controls[g_System.titlePort].newButtonInput)) {
                case EXIT_MENU_RESULT_QUIT:
                    g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_BACK_FADE_OUT;
                    g_GameLogic.framesInGameStatus_copy = 0;
                    break;
                case EXIT_MENU_RESULT_CANCEL:
                    g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_PICK;
                    break;
                }
            }
            return;
        }
        g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_BACK_FADE_OUT;
        g_GameLogic.framesInGameStatus_copy = 0;
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_BACK_FADE_OUT:
        if (g_Minigame.charLoadSlot == -1) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
                    changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
                }
                if (sceneTransition.covered != 0) {
                    g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_EXIT_TO_MENU;
                }
            } else if (g_GameLogic.framesInGameStatus_copy >= 15) {
                SetGameStatus(GAME_STATUS_MINIGAME_SELECT);
            }
        }
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_EXIT_TO_MENU:
        unregisterMatchHudObjects();
        messageBox_forceClosed();
        g_GameLogic.framesOfExitingToMenu = 1;
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_START_FADE_OUT:
        if (g_Minigame.charLoadQueue[0] < 0) {
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.selectSlots[i].charReadyInd == 0 && g_Minigame.selectSlots[i].confirmedInd != 0) {
                    break;
                }
            }
            if (i >= MINIGAME_PLAYER_COUNT) {
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
                if (g_Minigame.grandPrixInd == 0) {
                    menuMusic.fade = 6;
                    g_Minigame.menuMusicStartedInd = FALSE;
                }
            }
        }
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_START;
        }
        break;
    case TOY_FIELD_CHAR_SELECT_STEP_START:
        resetAnimTracks();
        minigames_fillRoster();
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        g_Minigame.helpMenuResult = MINIGAME_HELP_RESULT_NONE;
        if (g_Minigame.grandPrixInd != 0) {
            minigameStartGrandPrix();
        } else {
            SetGameStatus(GAME_STATUS_MINIGAME_READY);
        }
        break;
    }
    if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_EXIT_PROMPT || g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_BACK_FADE_OUT) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.selectSlots[i].charReadyInd = FALSE;
        }
    }
    if (g_GameLogic.gameStatusStep >= TOY_FIELD_CHAR_SELECT_STEP_PICK) {
        minigameCharLoadQueueUpdate();
    }
}

void minigameCharSelectUpdate(void) {
    s8 sel[MINIGAME_PLAYER_COUNT];
    u8 used[NUM_CAPTAINS];
    int port;
    int maxLevel;
    InputStruct* pad;
    int ready;
    s32 i;
    s32 j;
    s32 k;
    BOOL changed;
    int remaining;
    int pick;
    int cursor;
    s16 prevChar;

    port = g_System.titlePort;
    pad = &g_Controls[port];
    maxLevel = g_d_GameSettings.minigameUnlockedDifficulty[g_Minigame.GameMode_MiniGame - 1];
    if (g_Minigame.challengeModeInd != 0) {
        maxLevel = MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD;
    }
    if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS) {
        changed = FALSE;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            CHAR_SELECT_BYTE(0x74 + i) = 0;
            sel[i] = -1;
            if (g_Minigame.selectSlotState[i] == MINIGAME_SLOT_STATE_HUMAN) {
                if (i != port && g_Minigame.selectSlots[i].confirmedInd == 0 && (g_Controls[i].newButtonInput & INPUT_BUTTON_B) &&
                    CHAR_SELECT_UBYTE(0x92) != 0) {
                    g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_EMPTY;
                    g_Minigame.joinedPlayerCount--;
                    sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            } else if (i == port) {
                g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_HUMAN;
                changed = TRUE;
                sel[i] = -3;
            } else if (g_Minigame.challengeModeInd == 0 && (g_Controls[i].newButtonInput & INPUT_BUTTON_A)) {
                g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_HUMAN;
                sel[i] = -3;
                changed = TRUE;
                g_Minigame.joinedPlayerCount++;
            }
        }
        if (changed) {
            charGrid_setCursors(0, sel[0], sel[1], sel[2], sel[3], 0);
        }
        for (i = 0, ready = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.selectSlotState[i] == MINIGAME_SLOT_STATE_HUMAN) {
                SATURATING_INCREMENT_U16(g_Minigame.charChangeFrames[i]);
                if (sel[i] == MINIGAME_CHAR_TAKEN) {
                    g_Minigame.selectSlots[i].charID = charGrid_moveCursor(i, 0, 0, 0, 0);
                    g_Minigame.selectSlots[i].charReadyInd = FALSE;
                    g_Minigame.battingHandedness[i] = CHARACTER_HANDEDNESS(g_Minigame.selectSlots[i].charID);
                    g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                    if (g_d_GameSettings.exhibitionMatchInd == FALSE && g_Challenge.charIsSuperstar[g_Minigame.selectSlots[i].charID] != 0) {
                        g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                    }
                    if (i != port) {
                        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                    }
                } else if (g_Minigame.selectSlots[i].confirmedInd != 0) {
                    if (g_Controls[i].newButtonInput & INPUT_BUTTON_B) {
                        if (CHAR_SELECT_UBYTE(0x92) == 0) {
                            continue;
                        }
                        g_Minigame.selectSlots[i].confirmedInd = FALSE;
                        charGrid_setSlotTeam(i, g_Minigame.selectSlots[i].charID, FALSE);
                        charGrid_moveCursor(i, 0, 0, 0, 0);
                        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                        for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
                            if (i != j && g_Minigame.selectSlotState[j] == MINIGAME_SLOT_STATE_HUMAN) {
                                pick = charGrid_separateCursors(i, j);
                                if (pick >= -1) {
                                    g_Minigame.selectSlots[j].charID = pick;
                                }
                            }
                        }
                    } else {
                        ready++;
                    }
                } else {
                    if ((g_Controls[i].newButtonInput & INPUT_BUTTON_A) && g_Minigame.selectSlots[i].charID >= 0 &&
                        g_GameLogic.framesInGameStatus_copy > MINIGAME_INPUT_DELAY_FRAMES) {
                        if (g_Minigame.selectSlots[i].onBottomControlInd != 0) {
                            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                            goto moveCursor0; // needed to match
                        }
                        if (CHAR_SELECT_BYTE(0x7F + i) < 0 &&
                            g_Minigame.selectSlots[i].charID == g_Minigame.selectSlots[i].loadedCharID &&
                            g_Minigame.selectSlots[i].loadedHandedness == g_Minigame.selectSlots[i].wantedHandedness && g_Minigame.selectSlots[i].charReadyInd != 0 &&
                            g_Minigame.selectSlots[i].charReadyPrevInd != 0) {
                            g_Minigame.selectSlots[i].confirmedInd = TRUE;
                            charGrid_setSlotTeam(i, g_Minigame.selectSlots[i].charID, TRUE);
                            playPlayerSelectedSound(g_Minigame.selectSlots[i].charID);
                        }
                        goto afterMove0;
                    } else if ((g_Controls[i].newButtonInput & INPUT_BUTTON_B) && g_d_GameSettings.exhibitionMatchInd != FALSE) {
                        if (CHAR_SELECT_UBYTE(0x92) == 0) {
                            continue;
                        }
                        if (CHAR_SELECT_BYTE(0x7F + i) >= 0) {
                            goto afterMove0;
                        }
                        g_GameLogic.framesInGameStatus_copy = 0;
                        g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_EXIT_PROMPT;
                        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                        return;
                    }
                moveCursor0: // A on a bottom control also moves the cursor; copying the block changes the code
                    prevChar = g_Minigame.selectSlots[i].charID;
                    cursor = charGrid_moveCursor(i, g_Controls[i].buttonInput, g_Controls[i].newButtonInput, g_Controls[i].repeatButtonInput, 0);
                    if (cursor >= 0) {
                        g_Minigame.selectSlots[i].charID = cursor;
                        if (prevChar != g_Minigame.selectSlots[i].charID) {
                            g_Minigame.charChangeFrames[i] = 0;
                            g_Minigame.battingHandedness[i] = CHARACTER_HANDEDNESS(g_Minigame.selectSlots[i].charID);
                            g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                            if (g_d_GameSettings.exhibitionMatchInd == FALSE &&
                                g_Challenge.charIsSuperstar[g_Minigame.selectSlots[i].charID] != 0) {
                                g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                            }
                        }
                        g_Minigame.selectSlots[i].onBottomControlInd = 0;
                    } else {
                        g_Minigame.selectSlots[i].charID = getCursorCharacter(i);
                        g_Minigame.selectSlots[i].onBottomControlInd = 1;
                        g_Minigame.selectSlots[i].charReadyInd = FALSE;
                    }
                afterMove0:;
                }
                if (g_Minigame.selectSlots[i].onBottomControlInd == 0 && g_Minigame.selectSlots[i].confirmedInd == 0 && (g_Controls[i].newButtonInput & INPUT_BUTTON_X)) {
                    g_Minigame.charChangeFrames[i] = 0;
                    g_Minigame.battingHandedness[i]++;
                    if (g_Minigame.battingHandedness[i] > 3) {
                        g_Minigame.battingHandedness[i] = 0;
                    }
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
#if VERSION >= VERSION_JP // the demos don't set the boost here in Challenge mode
                if (g_Minigame.challengeModeInd != 0) {
                    if (g_Challenge.charIsSuperstar[g_Minigame.selectSlots[i].charID] != 0) {
                        g_Minigame.playerSlots.superstarBoostInd[i] = 1;
                    } else {
                        g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                    }
                } else if (superstarUnlocked[g_Minigame.selectSlots[i].charID] != 0 && (g_Controls[i].newButtonInput & INPUT_BUTTON_Y)) {
#else
                if (g_d_GameSettings.exhibitionMatchInd != FALSE && superstarUnlocked[g_Minigame.selectSlots[i].charID] != 0 && (g_Controls[i].newButtonInput & INPUT_BUTTON_Y)) {
#endif
                    g_Minigame.playerSlots.superstarBoostInd[i] ^= 1;
                    if (g_Minigame.playerSlots.superstarBoostInd[i] != 0) {
                        sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                    } else {
                        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                    }
                }
            }
        }
        if ((u8)ready >= g_Minigame.joinedPlayerCount) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS;
            g_Minigame.targetParticipantCount = g_Minigame.joinedPlayerCount;
            if (g_Minigame.grandPrixInd != 0) {
                if (g_Minigame.joinedPlayerCount == MINIGAME_PLAYER_COUNT) {
                    g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DONE;
                } else {
                    g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS_RANDOM;
                }
                g_Minigame.targetParticipantCount = MINIGAME_PLAYER_COUNT;
            } else if (g_Minigame.joinedPlayerCount == 1 && g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
                // the demos leave the difficulty menu out
                g_Minigame.charSelectState = DEMO_VALUE(MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS_RANDOM, MINIGAME_CHAR_SELECT_STATE_DIFFICULTY);
            } else if (g_Minigame.joinedPlayerCount == MINIGAME_PLAYER_COUNT) {
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DONE;
            } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_d_GameSettings.exhibitionMatchInd != FALSE) {
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS;
                g_Minigame.targetParticipantCount = minigameParticipantCounts[g_Minigame.GameMode_MiniGame * MINIGAME_PARTICIPANT_ROWS + MINIGAME_TABLE_ROW_MULTIPLAYER];
            } else if (g_Minigame.joinedPlayerCount >= minigameParticipantCounts[g_Minigame.GameMode_MiniGame * MINIGAME_PARTICIPANT_ROWS + MINIGAME_TABLE_ROW_MULTIPLAYER]) {
                u8 joined;
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_OPPONENT_COUNT;
                joined = g_Minigame.joinedPlayerCount;
                if (joined >= minigameParticipantCounts[g_Minigame.GameMode_MiniGame * MINIGAME_PARTICIPANT_ROWS + MINIGAME_TABLE_ROW_MULTIPLAYER]) {
                    g_Minigame.minExtraOpponents = 0;
                } else {
                    g_Minigame.minExtraOpponents = minigameParticipantCounts[g_Minigame.GameMode_MiniGame * MINIGAME_PARTICIPANT_ROWS + MINIGAME_TABLE_ROW_MULTIPLAYER] - joined;
                }
                g_Minigame.maxExtraOpponents = MINIGAME_PLAYER_COUNT - g_Minigame.joinedPlayerCount;
                g_Minigame.extraOpponentCursor = g_Minigame.minExtraOpponents;
            } else {
                g_Minigame.targetParticipantCount = minigameParticipantCounts[g_Minigame.GameMode_MiniGame * MINIGAME_PARTICIPANT_ROWS + MINIGAME_TABLE_ROW_MULTIPLAYER];
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS;
            }
        }
    } else if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_COUNT) {
        if (pad->newButtonInput & INPUT_BUTTON_A) {
            if ((s8)g_Minigame.extraOpponentCursor != 0) {
                g_Minigame.targetParticipantCount = g_Minigame.extraOpponentCursor + g_Minigame.joinedPlayerCount;
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS;
            } else {
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DONE;
            }
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else if (pad->newButtonInput & INPUT_BUTTON_B) {
            g_Minigame.selectSlots[port].confirmedInd = FALSE;
            charGrid_setSlotTeam(port, g_Minigame.selectSlots[port].charID, FALSE);
            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else if (pad->repeatButtonInput & INPUT_BUTTON_UP) {
            if ((s8)g_Minigame.extraOpponentCursor > g_Minigame.minExtraOpponents) {
                g_Minigame.extraOpponentCursor--;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        } else if (pad->repeatButtonInput & INPUT_BUTTON_DOWN) {
            if ((s8)g_Minigame.extraOpponentCursor < g_Minigame.maxExtraOpponents) {
                g_Minigame.extraOpponentCursor++;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS || g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS_RANDOM) {
        remaining = g_Minigame.targetParticipantCount - g_Minigame.joinedPlayerCount;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (remaining == 0) {
                break;
            }
            if (g_Minigame.selectSlotState[i] == MINIGAME_SLOT_STATE_EMPTY) {
                g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_CPU;
                remaining--;
                g_Minigame.selectSlots[i].charID = CHAR_ID_NONE;
                g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
                CHAR_SELECT_BYTE(0x74 + i) = 1;
            }
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_d_GameSettings.exhibitionMatchInd == FALSE) {
            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM;
        } else if (g_Minigame.joinedPlayerCount == 1 && g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM;
        } else {
            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_OPPONENTS;
        }
        g_GameLogic.framesInGameStatus_copy = 0;
    } else if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_PICK_OPPONENTS) {
        if (g_GameLogic.framesInGameStatus_copy == 1) {
            if (g_Minigame.charSelectOpponentSlot >= 0) {
                g_Minigame.charSelectOpponentSlot = -1;
            } else {
                for (j = 0; j < NUM_CAPTAINS; j++) {
                    used[j] = 0;
                }
                remaining = NUM_CAPTAINS;
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    sel[i] = -1;
                    if (g_Minigame.selectSlots[i].confirmedInd != 0) {
                        for (k = 0; k < NUM_CAPTAINS; k++) {
                            if (g_Minigame.selectSlots[i].charID == captainCharIDs[k]) {
                                used[k] = 1;
                                remaining--;
                            }
                        }
                    }
                }
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (g_Minigame.selectSlotState[i] == MINIGAME_SLOT_STATE_CPU && g_Minigame.selectSlots[i].confirmedInd == 0) {
                        pick = RandomInt_Sim(remaining);
                        for (k = 0; k < NUM_CAPTAINS; k++) {
                            if (used[k] == 0) {
                                if (pick == 0) {
                                    sel[i] = captainCharIDs[k];
                                    charGrid_setCursors(1, sel[0], sel[1], sel[2], sel[3], 0);
                                    g_Minigame.selectSlots[i].charID = sel[i];
                                    g_Minigame.battingHandedness[i] = CHARACTER_HANDEDNESS(sel[i]);
                                    g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                                    break;
                                }
                                pick--;
                            }
                        }
                        break;
                    }
                }
            }
        } else if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.selectSlotState[i] != MINIGAME_SLOT_STATE_CPU || g_Minigame.selectSlots[i].confirmedInd == 1) {
                    ready = g_Minigame.selectSlots[i].confirmedInd == 1 ? TRUE : FALSE;
                    continue;
                }
                SATURATING_INCREMENT_U16(g_Minigame.charChangeFrames[i]);
                if ((pad->newButtonInput & INPUT_BUTTON_A) && g_Minigame.selectSlots[i].charID >= 0 &&
                    g_Minigame.selectSlots[i].onBottomControlInd == 0) {
                    if (CHAR_SELECT_BYTE(0x7F + i) < 0) {
                        if (g_Minigame.selectSlots[i].charID == g_Minigame.selectSlots[i].loadedCharID &&
                            g_Minigame.selectSlots[i].loadedHandedness == g_Minigame.selectSlots[i].wantedHandedness && g_Minigame.selectSlots[i].charReadyInd != 0 &&
                            g_Minigame.selectSlots[i].charReadyPrevInd != 0) {
                            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_OPPONENT_STRENGTH;
                            g_Minigame.charSelectOpponentSlot = i;
                            g_Minigame.selectSlots[i].confirmedInd = TRUE;
                            g_GameLogic.framesInGameStatus_copy = 0;
                            charGrid_setSlotTeam(i, g_Minigame.selectSlots[i].charID, TRUE);
                            playPlayerSelectedSound(g_Minigame.selectSlots[i].charID);
                        }
                    }
                } else {
                    prevChar = g_Minigame.selectSlots[i].charID;
                    cursor = charGrid_moveCursor(i, pad->buttonInput, pad->newButtonInput, pad->repeatButtonInput, 0);
                    if (cursor >= 0) {
                        g_Minigame.selectSlots[i].charID = cursor;
                        if (prevChar != g_Minigame.selectSlots[i].charID) {
                            g_Minigame.charChangeFrames[i] = 0;
                            g_Minigame.battingHandedness[i] = CHARACTER_HANDEDNESS(g_Minigame.selectSlots[i].charID);
                            g_Minigame.playerSlots.superstarBoostInd[i] = 0;
                        }
                        g_Minigame.selectSlots[i].onBottomControlInd = 0;
                    } else {
                        g_Minigame.selectSlots[i].onBottomControlInd = 1;
#if VERSION >= VERSION_US
                        g_Minigame.selectSlots[i].charReadyInd = FALSE;
#endif
                    }
                }
                if ((pad->newButtonInput & INPUT_BUTTON_X) && g_Minigame.selectSlots[i].onBottomControlInd == 0) {
                    g_Minigame.charChangeFrames[i] = 0;
                    g_Minigame.battingHandedness[i]++;
                    if (g_Minigame.battingHandedness[i] > 3) {
                        g_Minigame.battingHandedness[i] = 0;
                    }
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
                if (superstarUnlocked[g_Minigame.selectSlots[i].charID] != 0 && (pad->newButtonInput & INPUT_BUTTON_Y)) {
                    g_Minigame.playerSlots.superstarBoostInd[i] ^= 1;
                    if (g_Minigame.playerSlots.superstarBoostInd[i] != 0) {
                        sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                    } else {
                        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                    }
                }
                break;
            }
            if (i >= MINIGAME_PLAYER_COUNT) {
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_DONE;
                g_GameLogic.framesInGameStatus_copy = 0;
            } else {
                for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
                    if (g_Minigame.selectSlotState[j] == MINIGAME_SLOT_STATE_HUMAN && (g_Controls[j].newButtonInput & INPUT_BUTTON_B)) {
#if VERSION >= VERSION_JP // the demos leave this byte alone
                        CHAR_SELECT_BYTE(0x7F + i) = -1;
#endif
                        if (j == port) {
                            for (k = MINIGAME_PLAYER_COUNT - 1; k >= 0; k--) {
                                if (g_Minigame.selectSlotState[k] == MINIGAME_SLOT_STATE_CPU) {
                                    if (g_Minigame.selectSlots[k].confirmedInd == 0) {
#if VERSION >= VERSION_JP // the demos don't look at a character that is still loading
                                        if (g_Minigame.selectSlots[k].loadedCharID != CHAR_ID_NONE || g_Minigame.selectSlots[k].pendingCharID != CHAR_ID_NONE) {
#else
                                        if (g_Minigame.selectSlots[k].loadedCharID != CHAR_ID_NONE) {
#endif
                                            g_Minigame.selectSlots[k].charID = CHAR_ID_NONE;
                                            g_Minigame.selectSlots[k].loadedCharID = CHAR_ID_NONE;
#if VERSION >= VERSION_JP // the demos don't clear this
                                            g_Minigame.selectSlots[k].charReadyInd = FALSE;
#endif
                                            g_Minigame.charLoadPending[k] = 1;
                                        }
                                    } else {
                                        charGrid_setSlotTeam(k, g_Minigame.selectSlots[k].charID, FALSE);
                                        g_Minigame.selectSlots[k].confirmedInd = FALSE;
                                        break;
                                    }
                                }
                            }
                            if (k < 0) {
                                for (k = MINIGAME_PLAYER_COUNT - 1; k >= 0; k--) {
                                    if (g_Minigame.selectSlotState[k] == MINIGAME_SLOT_STATE_CPU) {
                                        if (g_Minigame.selectSlots[k].charID >= 0) {
                                            if (g_Minigame.selectSlots[k].loadedCharID == CHAR_ID_NONE) {
                                                g_Minigame.selectSlots[k].loadedHandedness = 1;
#if VERSION <= VERSION_JP
                                                break;
#endif
                                            } else {
                                                g_Minigame.selectSlots[k].charID = CHAR_ID_NONE;
                                                g_Minigame.selectSlots[k].loadedCharID = CHAR_ID_NONE;
                                                g_Minigame.charLoadPending[k] = 1;
                                                g_Minigame.selectSlots[k].confirmedInd = FALSE;
#if VERSION <= VERSION_JP
                                                break;
#endif
                                            }
                                        }
                                        g_Minigame.selectSlotState[k] = MINIGAME_SLOT_STATE_EMPTY;
                                    }
                                }
                                charGrid_setSlotTeam(j, g_Minigame.selectSlots[j].charID, FALSE);
                                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
                                g_Minigame.selectSlots[j].confirmedInd = FALSE;
                            }
                        } else {
                            charGrid_setSlotTeam(j, g_Minigame.selectSlots[j].charID, FALSE);
                            g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
                            g_Minigame.selectSlots[j].confirmedInd = FALSE;
                            for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
                                if (g_Minigame.selectSlotState[k] == MINIGAME_SLOT_STATE_CPU) {
                                    if (g_Minigame.selectSlots[k].charID >= 0) {
                                        if (g_Minigame.selectSlots[k].confirmedInd == 1) {
                                            charGrid_setSlotTeam(k, g_Minigame.selectSlots[k].charID, FALSE);
                                        }
                                        if (g_Minigame.selectSlots[k].loadedCharID != CHAR_ID_NONE) {
                                            g_Minigame.selectSlots[k].charID = CHAR_ID_NONE;
                                            g_Minigame.selectSlots[k].loadedCharID = CHAR_ID_NONE;
                                            g_Minigame.charLoadPending[k] = 1;
                                            g_Minigame.selectSlots[k].confirmedInd = FALSE;
                                        }
                                    }
                                    g_Minigame.selectSlotState[k] = MINIGAME_SLOT_STATE_EMPTY;
                                }
                            }
                        }
                        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                        return;
                    }
                }
            }
        }
    } else if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_STRENGTH) {
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(20) + 20) {
            if (pad->newButtonInput & INPUT_BUTTON_A) {
                g_Minigame.charSelectOpponentSlot = -1;
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_OPPONENTS;
                g_GameLogic.framesInGameStatus_copy = 0;
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (pad->newButtonInput & INPUT_BUTTON_B) {
                charGrid_setSlotTeam(g_Minigame.charSelectOpponentSlot,
                                           g_Minigame.selectSlots[g_Minigame.charSelectOpponentSlot].charID, FALSE);
                g_GameLogic.framesInGameStatus_copy = 0;
                g_Minigame.selectSlots[g_Minigame.charSelectOpponentSlot].confirmedInd = FALSE;
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_OPPONENTS;
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (pad->repeatButtonInput & INPUT_BUTTON_UP) {
                if (g_Minigame.playerSlots.aiStrength[g_Minigame.charSelectOpponentSlot] != 0) {
                    g_Minigame.playerSlots.aiStrength[g_Minigame.charSelectOpponentSlot]--;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            } else if (pad->repeatButtonInput & INPUT_BUTTON_DOWN) {
                if (g_Minigame.playerSlots.aiStrength[g_Minigame.charSelectOpponentSlot] < 3) {
                    g_Minigame.playerSlots.aiStrength[g_Minigame.charSelectOpponentSlot]++;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            }
        }
    } else if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_DIFFICULTY) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN && g_Minigame.selectSlots[i].confirmedInd != 0) {
                SATURATING_INCREMENT_U16(g_Minigame.charChangeFrames[i]);
            }
        }
        if (g_GameLogic.framesInGameStatus_copy > MINIGAME_INPUT_DELAY_FRAMES) {
            if (pad->newButtonInput & INPUT_BUTTON_A) {
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS_RANDOM;
                g_Minigame.soloMinigameDifficulty = g_Minigame.selectedDifficulty;
                g_GameLogic.framesInGameStatus_copy = 0;
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (pad->newButtonInput & INPUT_BUTTON_B) {
                g_Minigame.selectSlots[port].confirmedInd = FALSE;
                charGrid_setSlotTeam(port, g_Minigame.selectSlots[port].charID, FALSE);
                g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
                g_GameLogic.framesInGameStatus_copy = 0;
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (pad->repeatButtonInput & INPUT_BUTTON_LEFT) {
                if ((s8)g_Minigame.selectedDifficulty > 0) {
                    g_Minigame.selectedDifficulty--;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            } else if (pad->repeatButtonInput & INPUT_BUTTON_RIGHT) {
                if ((s8)g_Minigame.selectedDifficulty < maxLevel) {
                    g_Minigame.selectedDifficulty++;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            }
            g_Minigame.targetParticipantCount = (minigameParticipantCounts + g_Minigame.GameMode_MiniGame * 5)[(s8)g_Minigame.selectedDifficulty];
        }
    } else if (g_GameLogic.framesInGameStatus_copy > FRAMES(90)) {
        g_GameLogic.gameStatusStep = TOY_FIELD_CHAR_SELECT_STEP_START_FADE_OUT;
        g_GameLogic.framesInGameStatus_copy = 0;
    }
    if (g_d_GameSettings.exhibitionMatchInd != FALSE) {
        if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_COUNT || (u8)(g_Minigame.charSelectState - MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS) <= MINIGAME_CHAR_SELECT_STATE_OPPONENT_STRENGTH - MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS || g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_DIFFICULTY) {
            if (g_GameLogic.framesInGameStatus_copy >= MINIGAME_INPUT_DELAY_FRAMES) {
#if VERSION >= VERSION_US
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    sel[i] = -1;
                }
#endif
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    sel[i] = -1;
                    if (g_Minigame.selectSlotState[i] != MINIGAME_SLOT_STATE_HUMAN && (g_Controls[i].newButtonInput & INPUT_BUTTON_A)) {
                        if (g_Minigame.selectSlots[i].charID >= 0) {
                            if (g_Minigame.selectSlots[i].confirmedInd == 1) {
                                charGrid_setSlotTeam(i, g_Minigame.selectSlots[i].charID, FALSE);
                            }
                            if (g_Minigame.selectSlots[i].loadedCharID != CHAR_ID_NONE) {
                                g_Minigame.selectSlots[i].charID = CHAR_ID_NONE;
                                g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
                                g_Minigame.charLoadPending[i] = 1;
                                g_Minigame.selectSlots[i].confirmedInd = FALSE;
                            }
                        }
                        g_Minigame.selectSlotState[i] = MINIGAME_SLOT_STATE_HUMAN;
                        g_Minigame.selectSlots[i].charID = CHAR_ID_NONE;
                        g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
                        sel[i] = -3;
                        break;
                    }
                }
                if (i < MINIGAME_PLAYER_COUNT) {
                    for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
                        if (g_Minigame.selectSlotState[k] == MINIGAME_SLOT_STATE_CPU) {
                            if (g_Minigame.selectSlots[k].charID >= 0) {
                                if (g_Minigame.selectSlots[k].confirmedInd == 1) {
                                    charGrid_setSlotTeam(k, g_Minigame.selectSlots[k].charID, FALSE);
                                }
                                if (g_Minigame.selectSlots[k].loadedCharID != CHAR_ID_NONE) {
                                    g_Minigame.selectSlots[k].charID = CHAR_ID_NONE;
                                    g_Minigame.selectSlots[k].loadedCharID = CHAR_ID_NONE;
                                    g_Minigame.charLoadPending[k] = 1;
                                    g_Minigame.selectSlots[k].confirmedInd = FALSE;
                                }
                            }
                            g_Minigame.selectSlotState[k] = MINIGAME_SLOT_STATE_EMPTY;
                        }
                    }
                    charGrid_setCursors(0, sel[0], sel[1], sel[2], sel[3], 0);
                    g_Minigame.joinedPlayerCount++;
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                    g_Minigame.charSelectState = MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS;
                }
            }
        }
    }
}

void minigameCharLoadQueueUpdate(void) {
    struct {
        int idx;
        int val;
    } order[MINIGAME_PLAYER_COUNT];
    int slot;
    int sel;
    int j;
    int fontCharID;
    int k;
    int i;
    int n;
    int count;
    int offset;

    n = MINIGAME_PLAYER_COUNT;
    for (;;) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            n = 1;
        }
        for (i = 0, count = 0; i < n; i++) {
            order[i].idx = -1;
            if (g_Minigame.charLoadSlot != i && g_Minigame.selectSlots[i].charID != CHAR_ID_NONE) {
                if (g_Minigame.selectSlots[i].charID == g_Minigame.selectSlots[i].loadedCharID && g_Minigame.selectSlots[i].loadedHandedness == g_Minigame.battingHandedness[i]) {
                    continue;
                }
                g_Minigame.selectSlots[i].charReadyInd = FALSE;
                if (g_Minigame.charChangeFrames[i] >= FRAMES(20) || g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_STRENGTH) {
                    order[count].idx = i;
                    order[count].val = g_Minigame.charChangeFrames[i];
                    count++;
                    g_Minigame.selectSlots[i].wantedHandedness = g_Minigame.battingHandedness[i];
                }
            }
        }
        for (i = 0; i < count - 1; i++) {
            for (j = i + 1; j < count; j++) {
                if (order[i].val < order[j].val) {
                    int tmpIdx = order[i].idx;
                    int tmpVal = order[i].val;

                    order[i].idx = order[j].idx;
                    order[i].val = order[j].val;
                    order[j].idx = tmpIdx;
                    order[j].val = tmpVal;
                }
            }
        }
        g_Minigame.charLoadQueue[0] = -1;
        g_Minigame.charLoadQueue[1] = -1;
        g_Minigame.charLoadQueue[2] = -1;
        g_Minigame.charLoadQueue[3] = -1;
        offset = k = 0;
        if (g_Minigame.charLoadSlot >= 0) {
            g_Minigame.charLoadQueue[0] = g_Minigame.charLoadSlot;
            offset = 1;
        }
        for (; k < count; k++) {
            g_Minigame.charLoadQueue[offset + k] = order[k].idx;
        }
        if (g_Minigame.charLoadQueue[0] >= 0) {
            slot = g_Minigame.charLoadQueue[0];
            sel = slot;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
                sel = 9;
            }
            if (g_Minigame.charLoadStartedInd == FALSE) {
                g_Minigame.charLoadStartedInd = TRUE;
                releaseObjectParts(sel);
            }
            if (g_Minigame.selectSlots[slot].pendingCharID >= 0) {
                fontCharID = loadPoolCharacter(g_Minigame.selectSlots[slot].pendingCharID, sel);
            } else {
                fontCharID = loadPoolCharacter(g_Minigame.selectSlots[slot].charID, sel);
            }
            if (fontCharID != 0) {
                g_Minigame.selectSlots[slot].loadedCharID = g_Minigame.selectSlots[slot].pendingCharID;
                g_Minigame.selectSlots[slot].pendingCharID = CHAR_ID_NONE;
                g_Minigame.selectSlots[slot].loadedHandedness = g_Minigame.selectSlots[slot].wantedHandedness;
                hugeAnimStruct.loadState = 0;
                g_Minigame.charLoadSlot = -1;
                g_Minigame.charLoadQueue[0] = -1;
                g_Minigame.charLoadPending[slot] = FALSE;
                g_Minigame.charLoadStartedInd = FALSE;
                minigame_applySelectedHandedness(MINIGAME_APPLY_HANDEDNESS_MODE);
                continue;
            }
            if (g_Minigame.selectSlots[slot].pendingCharID < 0) {
                g_Minigame.selectSlots[slot].pendingCharID = g_Minigame.selectSlots[slot].charID;
            }
            g_Minigame.selectSlots[slot].loadedCharID = CHAR_ID_NONE;
            g_Minigame.charLoadSlot = slot;
        }
        break;
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.charLoadPending[i] != 0 && g_Minigame.selectSlots[i].charID == g_Minigame.selectSlots[i].loadedCharID) {
            g_Minigame.charLoadPending[i] = FALSE;
        }
    }
}

void minigameCharSelectReset(void) {
    int i;

    setLightsForStadium(0);
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        releaseAnimObject(i);
        g_Minigame.selectSlots[i].confirmedInd = FALSE;
        g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
    }
}

void minigames_fillRoster(void) {
    int i;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.playerSlots.characterIndex[i] = -1;
        g_Minigame.playerSlots.aiControlledInd[i] = FALSE;
        g_Minigame.playerSlots.charID[i] = CHAR_ID_NONE;
    }
    g_Minigame.miniGameNumberOfParticipants = 0;
    g_Minigame.humanPlayerCount = 0;
    minigames_pickOpponentsAndLoadStats();
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN) {
            g_Minigame.playerSlots.characterIndex[g_Minigame.miniGameNumberOfParticipants] = i;
            g_Minigame.playerSlots.aiControlledInd[g_Minigame.miniGameNumberOfParticipants] = g_Minigame.selectSlotState[i];
            if (g_Minigame.playerSlots.aiControlledInd[g_Minigame.miniGameNumberOfParticipants] == FALSE) {
                g_Minigame.humanPlayerCount++;
            }
            minigames_loadCharStats(i, g_Minigame.selectSlots[i].charID);
            g_Minigame.playerSlots.charID[g_Minigame.miniGameNumberOfParticipants] = inMemRoster[0][i].stats.CharID;
            g_Minigame.miniGameNumberOfParticipants++;
        }
    }
}

void minigames_loadCharStats(int slot, int charID) {
    CharacterStats* roster = &inMemRoster[0][slot];

    memcpy(roster, &((CharacterStats*)&Static_Stats_Tables)[charID], sizeof(CharacterStats));
    if (g_Minigame.playerSlots.superstarBoostInd[slot] != 0) {
#if VERSION >= VERSION_JP // the demos add a fifth to most ratings instead
        roster->stats.SlapContactSize += superstarStatBonus.SlapContactSize;
        roster->stats.ChargeContactSize += superstarStatBonus.ChargeContactSize;
        roster->stats.SlapHitPower += superstarStatBonus.SlapHitPower;
        roster->stats.ChargeHitPower += superstarStatBonus.ChargeHitPower;
        roster->stats.BuntingContactSize += superstarStatBonus.BuntingContactSize;
        roster->stats.Speed += superstarStatBonus.Speed;
        roster->stats.ThrowingArm += superstarStatBonus.ThrowingArm;
        roster->stats.CurveBallSpeed += superstarStatBonus.CurveBallSpeed;
        roster->stats.FastBallSpeed += superstarStatBonus.FastBallSpeed;
        roster->stats.cursedBall += superstarStatBonus.cursedBall;
        roster->stats.Curve += superstarStatBonus.Curve;
        roster->stats.curveControl += superstarStatBonus.curveControl;
#else
        roster->stats.SlapContactSize = roster->stats.SlapContactSize * 120 / 100;
        roster->stats.ChargeContactSize = roster->stats.ChargeContactSize * 120 / 100;
        roster->stats.SlapHitPower = roster->stats.SlapHitPower * 120 / 100;
        roster->stats.ChargeHitPower = roster->stats.ChargeHitPower * 120 / 100;
        roster->stats.BuntingContactSize = roster->stats.BuntingContactSize * 120 / 100;
        roster->stats.Speed = roster->stats.Speed * 120 / 100;
        roster->stats.ThrowingArm = roster->stats.ThrowingArm * 120 / 100;
        roster->stats.CurveBallSpeed += 10;
        roster->stats.FastBallSpeed += 10;
        roster->stats.cursedBall = roster->stats.cursedBall * 120 / 100;
        roster->stats.Curve = roster->stats.Curve * 120 / 100;
        roster->stats.curveControl = roster->stats.curveControl * 120 / 100;
#endif
    }
}

// Returned by minigameFindDuplicate when no used[] entry matches.
#define MINIGAME_DUPLICATE_NONE MINIGAME_PLAYER_COUNT

static inline int minigameFindDuplicate(int* entry, int* used) {
    int k;
    int candidate;

    for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
        candidate = *entry;
        if (candidate == used[k] && candidate >= 0) {
            break;
        }
    }
    return k;
}

static inline int minigameNextOpponent(int* pool, int* cursor, int* used) {
    int j;
    int k;
    int* cur;

    j = *cursor;
    cur = pool + j;
    while (j < MINIGAME_OPPONENT_POOL_SIZE) {
        k = minigameFindDuplicate(cur, used);
        if (k >= MINIGAME_DUPLICATE_NONE) {
            break;
        }
        (*cursor)++;
        cur++;
        j++;
    }
    return j;
}

void minigames_pickOpponentsAndLoadStats(void) {
    int pool[NUM_CAPTAINS];
    int used[MINIGAME_PLAYER_COUNT];
    s32 i;
    int count;
    int idx;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.aiControlledInd[i] == 0 && g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN) {
            used[i] = g_Minigame.selectSlots[i].charID;
        } else {
            used[i] = -1;
        }
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_d_GameSettings.exhibitionMatchInd == FALSE) {
#if VERSION >= VERSION_EU
        int row = 0;

        if (g_Challenge.captain == CHALLENGE_CAPTAIN_BOWSER) {
            row = MINIGAME_BOWSER_OPPONENT_POOL;
        }
#endif
        for (i = 0; i < (minigameChallengeOpponentPools + EU_VALUE(row, 0) * MINIGAME_OPPONENT_POOL_STRIDE)[0]; i++) {
            pool[i] = (minigameChallengeOpponentPools + EU_VALUE(row, 0) * MINIGAME_OPPONENT_POOL_STRIDE)[i + 1];
        }
    } else if (g_Minigame.grandPrixInd != 0) {
        for (i = 0; i < NUM_CAPTAINS; i++) {
            pool[i] = captainCharIDs[i];
        }
        shuffleIntArray(pool, NUM_CAPTAINS, FALSE);
    } else {
        u8 mode = g_Minigame.GameMode_MiniGame;

        if ((mode == MINI_GAME_ID_BOBOMB_DERBY || mode == MINI_GAME_ID_BARREL_BATTER) && g_Minigame.soloPlayerSlot >= 0) {
            return;
        }
        count = MINIGAME_OPPONENT_POOL_SIZE;
        if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
            if (mode == MINI_GAME_ID_WALLBALL) {
                idx = g_Minigame.soloMinigameDifficulty;
            } else if (mode == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
                idx = g_Minigame.soloMinigameDifficulty + 3;
            } else if (mode == MINI_GAME_ID_PIRANHA_PANIC) {
                idx = g_Minigame.soloMinigameDifficulty + 6;
            } else if (mode == MINI_GAME_ID_STAR_DASH) {
                idx = g_Minigame.soloMinigameDifficulty + 9;
            } else {
                idx = 0;
            }
            count = 0;
            for (i = 0; i < MINIGAME_OPPONENT_POOL_SIZE; i++) {
                pool[i] = challenge_minigames_opponentCharIDs[idx * MINIGAME_OPPONENT_POOL_SIZE + i];
                if (pool[i] != 0xFF) {
                    count++;
                }
            }
        } else {
            if (mode == MINI_GAME_ID_WALLBALL) {
                if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                    idx = -1;
                } else {
                    idx = g_Minigame.soloMinigameDifficulty + 1;
                }
            } else if (mode == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
                idx = g_Minigame.soloMinigameDifficulty + 5;
            } else if (mode == MINI_GAME_ID_PIRANHA_PANIC) {
                idx = g_Minigame.soloMinigameDifficulty + 9;
            } else if (mode == MINI_GAME_ID_STAR_DASH) {
                idx = g_Minigame.soloMinigameDifficulty + 13;
            } else {
                idx = 0;
            }
            if (idx < 0) {
                for (i = 0; i < MINIGAME_OPPONENT_POOL_SIZE; i++) {
                    pool[i] = -1;
                }
            } else {
                u8* row = minigame_exhibitionOpponentCharIDs + idx * MINIGAME_OPPONENT_POOL_SIZE;

                for (i = 0; i < MINIGAME_OPPONENT_POOL_SIZE; i++) {
                    pool[i] = row[i];
                }
            }
        }
        shuffleIntArray(pool, count, FALSE);
    }

    {
        int j;

        i = 0;
        idx = 0;
        for (; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.selectSlotState[i] != MINIGAME_SLOT_STATE_HUMAN && g_Minigame.selectSlots[i].confirmedInd == 0) {
                j = minigameNextOpponent(pool, &idx, used);
                g_Minigame.selectSlots[i].charID = pool[j];
                g_Minigame.charChangeFrames[i] = FRAMES(20);
                g_Minigame.battingHandedness[i] = CHARACTER_HANDEDNESS(pool[j]);
                idx++;
            }
        }
    }
}

void minigameReadySwitcher(void) {
    int i;

    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_READY_STEP_SETUP:
        hugeAnimStruct.stadiumVisible = 0;
        if ((g_Minigame.grandPrixInd == 0 || g_Minigame.grandPrixRound <= 1) && g_Minigame.retryInd == 0) {
            stopMenuMusic();
            freeAnimBankMemory();
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
                freeUIContainer(0x11);
            }
            freeUIContainer(9);
            soundBank_unloadCharacterSelectGroup();
        }
        g_Minigame.menuMusicStartedInd = FALSE;
        g_Minigame.hudEventType = MINIGAME_HUD_EVENT_NONE;
        g_Minigame.multiPlayerInd = FALSE;
        g_Minigame.newRecordInd = FALSE;
        g_Minigame.soloPlayerSlot = -1;
        g_Minigame.helpMenuResult = MINIGAME_HELP_RESULT_NONE;
        g_Minigame.toyField_settingsRow = 0;
        g_Minigame.toyField_inningOptions[0] = 2;
        g_Minigame.grandPrixNewBestInd[0] = FALSE;
        if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
            g_Minigame.toyField_inningOptions[0] = 0;
        }
        g_d_GameSettings.minigameDifficulty = g_Minigame.soloMinigameDifficulty;
        sceneTransition._15 = 0;
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        if (g_Minigame.humanPlayerCount != 1 || g_Minigame.grandPrixInd != 0) {
            g_Minigame.multiPlayerInd = TRUE;
            g_Minigame.soloMinigameDifficulty = MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_EASY;
#if VERSION < VERSION_JP // the demos always play the solo game for points
        } else {
            g_Minigame.soloMinigameDifficulty = MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE;
#endif
        }
        if (g_Minigame.humanPlayerCount == 1) {
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.playerSlots.aiControlledInd[i] == 0) {
                    g_Minigame.soloPlayerSlot = i;
                    break;
                }
            }
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            g_d_GameSettings.minigameID = MINI_GAME_ID_NONE;
        } else {
            g_d_GameSettings.minigameID = g_Minigame.GameMode_MiniGame;
        }
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep++;
        if (g_Minigame.retryInd != 0 && g_Minigame.grandPrixInd == 0) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            g_GameLogic.gameStatusStep = MINIGAME_READY_STEP_LOAD_SOUND;
        }
        break;
    case MINIGAME_READY_STEP_LOAD_UI:
        if (loadUIContainer(CommonUIFiles_minigame[g_Minigame.GameMode_MiniGame + 6], 0x11)) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_READY_STEP_LOAD_SOUND:
        if (g_Minigame.retryInd != 0 && g_Minigame.grandPrixInd == 0) {
            g_GameLogic.gameStatusStep = MINIGAME_READY_STEP_HELP_RESULT;
        } else if (soundBank_loadMatchGroupsStep()) {
            sound_crowd_EffectsStruct.characterBankLoadStep = 0;
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_READY_STEP_LOAD_STADIUM_SOUND:
        g_d_GameSettings.StadiumID = mapping_minigame_Stadium[g_Minigame.GameMode_MiniGame];
        if (soundBank_loadStadiumStep()) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_READY_STEP_ALLOC_ANIM_BANKS:
        allocMinigameAnimBanks();
        g_GameLogic.gameStatusStep++;
        // fallthrough
    case MINIGAME_READY_STEP_STADIUM_SETUP:
        minigameStadiumSetup();
        g_GameLogic.gameStatusStep++;
        break;
    case MINIGAME_READY_STEP_WAIT_STADIUM:
        if (!minigames_isStadiumLoading()) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_READY_STEP_LOAD_STADIUM_UI:
        if (loadStadiumUIFile()) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_READY_STEP_HELP_RESULT:
        if (g_Minigame.helpMenuResult != MINIGAME_HELP_RESULT_NONE) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            if (g_Minigame.helpMenuResult == MINIGAME_HELP_RESULT_BACK) {
                g_GameLogic.gameStatusStep = MINIGAME_READY_STEP_BACK_FADE_OUT;
            } else {
                g_GameLogic.gameStatusStep = MINIGAME_READY_STEP_START_GAME;
            }
        }
        break;
    case MINIGAME_READY_STEP_START_GAME:
        if (sceneTransition.covered != 0) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                g_Scores.inningLimit = g_Minigame.toyField_inningOptions[0] * 2 + 1;
                g_Scores.maxNumberOfExtraInnings = g_Minigame.toyField_inningOptions[0] * 2 + 1;
                SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
            } else {
                SetGameStatus(GAME_STATUS_LOAD_GAME);
            }
            footprints_init();
        }
        break;
    case MINIGAME_READY_STEP_BACK_FADE_OUT:
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = MINIGAME_READY_STEP_BACK_TO_CHAR_SELECT;
        }
        break;
    case MINIGAME_READY_STEP_BACK_TO_CHAR_SELECT:
        g_Minigame.retryInd = FALSE;
        minigameBackToCharSelect();
        break;
    }
    if (g_GameLogic.gameStatusStep >= MINIGAME_READY_STEP_LOAD_SOUND && g_Minigame.helpMenuResult == MINIGAME_HELP_RESULT_NONE) {
        minigameHelpMenuUpdate();
    }
}

static inline void minigameOptionSetup(u8 selected) {
    int mode;
    int k;

    g_Minigame.helpPage = selected;
    g_Minigame.helpPageDelay = 0;
    g_Minigame.helpPageMode = MINIGAME_HELP_MODE_CHALLENGE;
    g_Minigame.helpPageDirLeft = FALSE;
    if (g_Minigame.multiPlayerInd != 0) {
        g_Minigame.helpPageMode = MINIGAME_HELP_MODE_MULTIPLAYER;
    } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        g_Minigame.helpPageMode = MINIGAME_HELP_MODE_SOLO;
    }
    mode = g_Minigame.GameMode_MiniGame;
    if (g_GameLogic.gameStatus == GAME_STATUS_0x28) {
        mode = MINI_GAME_ID_MARIO_GRAND_PRIX;
    }
    g_Minigame.helpPageCount = 0;
    for (k = 0; k < 5; k++) {
        if (minigameHelpPageIDs[mode][g_Minigame.helpPageMode][k] >= 0) {
            g_Minigame.helpPageCount++;
        }
    }
}

void minigameHelpMenuUpdate(void) {
    if (g_GameLogic.framesInGameStatus_copy == 1) {
        minigameOptionSetup(0);
    }
    if (sceneTransition.done == 0) {
        return;
    }
    if (g_Minigame.helpPageDelay != 0) {
        g_Minigame.helpPageDelay--;
        return;
    }
    if (g_Minigame.helpPage == 0) {
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_B)) {
            if (g_Minigame.grandPrixInd == 0 || g_GameLogic.gameStatus == GAME_STATUS_0x28) {
                g_Minigame.helpMenuResult = MINIGAME_HELP_RESULT_BACK;
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
            return;
        }
        if (g_GameLogic.gameStatusStep >= MINIGAME_READY_STEP_HELP_RESULT || g_GameLogic.gameStatus == GAME_STATUS_0x28) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A)) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    if (g_Minigame.toyField_settingsRow != 0) {
                        return;
                    }
                    g_Minigame.helpMenuResult = MINIGAME_HELP_RESULT_START;
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                } else {
                    g_Minigame.helpMenuResult = MINIGAME_HELP_RESULT_START;
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
                return;
            }
        }
        if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_TRIGGER_R)) {
            g_Minigame.helpPage = 1;
            g_Minigame.helpPageDirLeft = FALSE;
            g_Minigame.helpPageDelay = 30;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_d_GameSettings.exhibitionMatchInd != FALSE) {
            if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_UP) && g_Minigame.toyField_settingsRow == 1) {
                g_Minigame.toyField_settingsRow = 0;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_DOWN) && g_Minigame.toyField_settingsRow == 0) {
                g_Minigame.toyField_settingsRow = 1;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (g_Minigame.toyField_settingsRow == 1) {
                if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_LEFT)) {
                    if (g_Minigame.toyField_inningOptions[0] == 0) {
                        g_Minigame.toyField_inningOptions[0] = 4;
                    } else {
                        g_Minigame.toyField_inningOptions[0]--;
                    }
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                } else if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_RIGHT)) {
                    if (g_Minigame.toyField_inningOptions[0] == 4) {
                        g_Minigame.toyField_inningOptions[0] = 0;
                    } else {
                        g_Minigame.toyField_inningOptions[0]++;
                    }
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            }
        }
    } else {
        if (g_GameLogic.gameStatusStep >= MINIGAME_READY_STEP_HELP_RESULT || g_GameLogic.gameStatus == GAME_STATUS_0x28) {
            if (checkForButtonPressToSkip(SKIP_INPUT_HELD, INPUT_BUTTON_A)) {
                g_Minigame.helpMenuResult = MINIGAME_HELP_RESULT_START;
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                return;
            }
        }
        if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_B | INPUT_TRIGGER_R)) {
            g_Minigame.helpPage = 0;
            g_Minigame.helpPageDirLeft = FALSE;
            g_Minigame.helpPageDelay = 30;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            return;
        }
        if (g_Minigame.helpPageCount > 1) {
            if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_RIGHT)) {
                if (g_Minigame.helpPage == g_Minigame.helpPageCount) {
                    g_Minigame.helpPage = 1;
                } else {
                    g_Minigame.helpPage++;
                }
                g_Minigame.helpPageDirLeft = FALSE;
                g_Minigame.helpPageDelay = 20;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            } else if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_LEFT)) {
                if (g_Minigame.helpPage == 1) {
                    g_Minigame.helpPage = g_Minigame.helpPageCount;
                } else {
                    g_Minigame.helpPage--;
                }
                g_Minigame.helpPageDirLeft = TRUE;
                g_Minigame.helpPageDelay = 20;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    }
}

void minigameBackToCharSelect(void) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        hugeAnimStruct.actorCount = 0;
    }
    freeUIContainer(0xD);
    cleanupStadium();
    freeStadiumFile();
    freeMinigameAnimBanks();
    soundBank_unloadStadium();
    soundBank_unloadMatchGroups();
    freeUIContainer(0x11);
    g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
    SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
}

void minigameStartSwitcher(void) {
    int i;

    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_START_STEP_SCENE_START:
        changeSceneWithPortrait(SCENE_TRANSITION_OVERLAY_PLAY, 0);
        g_Minigame.minigameInactiveInd = 0;
        g_Minigame._19A7 = lbl_3_data_21270[g_Minigame.GameMode_MiniGame];
        g_Minigame.grandPrixFinalInd = FALSE;
        hugeAnimStruct.stadiumVisible = 1;
        hugeAnimStruct.bankLoopStep = 0;
        g_GameLogic.gameStatusStep = MINIGAME_START_STEP_WAIT_CHAR_LOAD;
        if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
            g_d_GameSettings.humanMinigameCharID = g_Minigame.playerSlots.charID[g_Minigame.soloPlayerSlot];
        }
        break;
    case MINIGAME_START_STEP_WAIT_CHAR_LOAD:
        minigameCharLoadQueueUpdate();
        if (g_Minigame.charLoadQueue[0] < 0) {
            minigame_applySelectedHandedness(minigameHandednessModes[g_Minigame.GameMode_MiniGame]);
            g_GameLogic.gameStatusStep = MINIGAME_START_STEP_WAIT_ANIM_BANKS;
        }
        break;
    case MINIGAME_START_STEP_WAIT_ANIM_BANKS:
        if (loadAllMinigameAnimBanks()) {
            g_GameLogic.gameStatusStep = MINIGAME_START_STEP_WAIT_PLAYER_SOUND;
            sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        }
        break;
    case MINIGAME_START_STEP_WAIT_PLAYER_SOUND:
        if (soundBank_loadMinigamePlayersStep()) {
            g_GameLogic.gameStatusStep = MINIGAME_START_STEP_INTRO_BEGIN;
        }
        break;
    case MINIGAME_START_STEP_INTRO_BEGIN:
        g_GameLogic.gameStatusStep = MINIGAME_START_STEP_INTRO_WAIT;
        break;
    case MINIGAME_START_STEP_INTRO_WAIT:
        if (sceneTransition.done == 0) {
            return;
        }
        if (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][2] ||
            (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][1] && checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_A | INPUT_BUTTON_START))) {

            g_GameLogic.gameStatusStep = MINIGAME_START_STEP_INTRO_FADE_OUT;
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            setShadowMapSuppressed(0);
        }
        break;
    case MINIGAME_START_STEP_INTRO_FADE_OUT:
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = MINIGAME_START_STEP_GAME_START;
        }
        break;
    case MINIGAME_START_STEP_GAME_START:
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_SCENE;
        g_Minigame.retryInd = FALSE;
        g_Minigame.nextDifficultyInd = 0;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                g_Minigame.playerSlots.playOrder[i] = i;
            }
        }
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_BOBOMB_DERBY) {
            resetParticleSystem();
            updateAndDrawParticles();
            g_Minigame.bOD_fireworksTimer = 0;
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
            SetGameStatus(GAME_STATUS_0x23);
        } else if (g_Minigame.miniGameNumberOfParticipants >= 2) {
            if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_STAR_DASH) {
                SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING);
            } else {
                SetGameStatus(GAME_STATUS_0x23);
            }
        } else {
            SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING);
        }
        break;
    }
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_BOBOMB_DERBY && g_GameLogic.gameStatusStep >= MINIGAME_START_STEP_WAIT_PLAYER_SOUND) {
        bOD_AmbientFireworks();
    }
}

void minigames_0x23(void) {
    minigames_shufflePlayOrder();
    SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING);
}

void minigames_shufflePlayOrder(void) {
    int order[MINIGAME_PLAYER_COUNT];
    int i;

    order[0] = -1;
    order[1] = -1;
    order[2] = -1;
    order[3] = -1;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
            order[i] = i;
        }
    }
    shuffleIntArray(order, g_Minigame.miniGameNumberOfParticipants, FALSE);
    g_Minigame.playerSlots.playOrder[0] = order[0];
    g_Minigame.playerSlots.playOrder[1] = order[1];
    g_Minigame.playerSlots.playOrder[2] = order[2];
    g_Minigame.playerSlots.playOrder[3] = order[3];
}

#if VERSION >= VERSION_JP // the same function in the demos, without the helper
static inline void awardMinigameCoins(void);
#endif

void minigameEndSwitcher(void) {
    MinigameResultEntry entry;
    BOOL eligible;
    int rank;
    u8* count;
    int i;

    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_END_STEP_START:
        g_MatchHudState[MATCH_HUD_BYTE(0xB8)] = 0;
        g_Minigame.endSequencePhase = END_SEQUENCE_PHASE_SWITCHER_START;
        g_Minigame.newRecordInd = FALSE;
        g_Minigame.difficultyUnlockedInd = 0;
        g_Minigame.grandPrixUnlockedInd = 0;
        g_Minigame.newRecordRank = 0;
#if VERSION >= VERSION_US
        g_Minigame.grandPrixFinalHumanCount = 0;
#endif
        if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
#if VERSION >= VERSION_JP // the same function in the demos, without the helper
            awardMinigameCoins();
#else
            minigameAwardCoins();
#endif
        } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE ||
                   g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            eligible = TRUE;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                if (g_Minigame.soloPlayerSlot < 0) {
                    eligible = FALSE;
                }
            } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT ||
                       g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
                if (g_Minigame.playerSlots.rank[g_Minigame.soloPlayerSlot] > 1) {
                    eligible = FALSE;
                }
            }
            if (eligible) {
                minigameBuildResultEntry(&entry);
                rank = minigameGetScoreRank(&entry);
                if (rank >= MINIGAME_SCORE_ROW_COUNT) {
                    g_Minigame.newRecordRank = 0;
                } else {
                    g_Minigame.newRecordRank = rank + 1;
                    g_Minigame.newRecordInd = 1;
                }
            }
        } else if (g_Minigame.winLossResult == MINIGAME_RESULT_WIN && g_d_GameSettings.exhibitionMatchInd != FALSE &&
                   g_Minigame.GameMode_MiniGame >= MINI_GAME_ID_BOBOMB_DERBY && g_Minigame.GameMode_MiniGame <= MINI_GAME_ID_STAR_DASH) {
            count = &((u8*)&g_d_GameSettings)[g_Minigame.GameMode_MiniGame + 0x13];
            if (*count == g_Minigame.soloMinigameDifficulty) {
                (*count)++;
                g_Minigame.difficultyUnlockedInd = 1;
                for (i = 0; i < 6; i++) {
                    if (g_d_GameSettings.minigameUnlockedDifficulty[i] < 3) {
                        break;
                    }
                }
                if (i >= 6) {
                    g_Minigame.grandPrixUnlockedInd = 2;
                    g_d_GameSettings.minigameUnlockLevel = 2;
                }
            }
        }
#if VERSION >= VERSION_JP // the demos let the music play on
        stopStreamedMusic();
#endif
        endGame_resetSaveStage();
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = MINIGAME_END_STEP_SHOW_RESULTS_START;
        break;
    case MINIGAME_END_STEP_SHOW_RESULTS_START:
        g_Minigame.endSequencePhase = END_SEQUENCE_PHASE_RESULTS_START;
        g_GameLogic.framesInGameStatus_copy = 0;
        if (g_Minigame.winLossResult == MINIGAME_RESULT_NONE) {
            stopCrowdReactionSounds();
        }
        g_GameLogic.gameStatusStep = MINIGAME_END_STEP_RESULTS_WAIT;
        break;
    case MINIGAME_END_STEP_RESULTS_WAIT:
        if (g_GameLogic.framesInGameStatus_copy == minigameResultsFrames[VIDEO_RATE][1]) {
            g_MatchHudState[MATCH_HUD_BYTE(0xB8)] = 1;
        }
        if (g_Minigame.difficultyUnlockedInd == 1) {
            if (g_GameLogic.framesInGameStatus > MINIGAME_RESULTS_WAIT_FRAMES) {
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_DIFFICULTY_UNLOCKED;
                g_GameLogic.framesInGameStatus_copy = 0;
            }
        } else if (g_Minigame.grandPrixUnlockedInd != 0) {
            if (g_GameLogic.framesInGameStatus > MINIGAME_RESULTS_WAIT_FRAMES) {
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_GRAND_PRIX_UNLOCKED;
                g_GameLogic.framesInGameStatus_copy = 0;
            }
        } else if (g_GameLogic.framesInGameStatus > MINIGAME_RESULTS_WAIT_FRAMES) {
#if VERSION >= VERSION_JP // the demos wait for a button in Challenge mode too, and can't open the hidden screen here
            if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
                if (g_GameLogic.framesInGameStatus > 420) {
                    g_GameLogic.gameStatusStep = MINIGAME_END_STEP_SAVE;
                }
            } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY &&
                       g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE &&
                       checkForButtonPressToSkip(SKIP_INPUT_HELD, INPUT_TRIGGER_Z) && checkForButtonPressToSkip(SKIP_INPUT_HELD, INPUT_BUTTON_Y) &&
                       checkForButtonPressToSkip(SKIP_INPUT_HELD, INPUT_BUTTON_B)) {
                sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                g_GameLogic.framesInGameStatus_copy = 0;
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_HIDDEN_SCREEN;
            } else if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_SAVE;
            }
#else
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_SAVE;
            }
#endif
        }
        break;
    case MINIGAME_END_STEP_HIDDEN_SCREEN:
        if (g_GameLogic.framesInGameStatus_copy > MINIGAME_INPUT_DELAY_FRAMES) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, DEMO_VALUE(INPUT_BUTTON_B | INPUT_TRIGGER_Z, INPUT_BUTTON_B))) {
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                g_GameLogic.framesInGameStatus = FRAMES(300) - FRAMES(30);
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_RESULTS_WAIT;
            }
        }
        break;
    case MINIGAME_END_STEP_DIFFICULTY_UNLOCKED:
        if (g_GameLogic.framesInGameStatus_copy == 1) {
            int slot = g_Minigame.GameMode_MiniGame - MINI_GAME_ID_BOBOMB_DERBY;
            u8 level = g_d_GameSettings.minigameUnlockedDifficulty[slot];

            messageBox_open(US_JP(9, 8), 0, level - 1, TEXT_BANK_MENUS, level + TEXT_MENUS_MINIGAME_LEVEL_UNLOCKED_BASE);
            insertSceneTask(messageBox_init, 2);
            g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 0;
            callSfx(SFX_MINI_DIFFICULTY_UNLOCKED);
        } else if (g_GameLogic.framesInGameStatus_copy > 150) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                messageBox_close();
                g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 1;
            } else if (g_GameLogic.scoreBook_logoFadeDirectionLeft_Right != 0 && messageBox.state == 4) {
                if (g_Minigame.grandPrixUnlockedInd != 0) {
                    g_GameLogic.framesInGameStatus_copy = 0;
                    g_GameLogic.gameStatusStep = MINIGAME_END_STEP_GRAND_PRIX_UNLOCKED;
                } else {
                    g_GameLogic.gameStatusStep = MINIGAME_END_STEP_SAVE;
                }
            }
        }
        break;
    case MINIGAME_END_STEP_GRAND_PRIX_UNLOCKED:
        if (g_GameLogic.framesInGameStatus_copy == 1) {
            messageBox_open(US_JP(9, 8), 0, 4, TEXT_BANK_MENUS, TEXT_MENUS_GRAND_PRIX_UNLOCKED);
            insertSceneTask(messageBox_init, 2);
            g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 0;
        } else if (g_GameLogic.framesInGameStatus_copy > 150) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                messageBox_close();
                g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 1;
            } else if (g_GameLogic.scoreBook_logoFadeDirectionLeft_Right != 0 && messageBox.state == 4) {
                g_GameLogic.framesInGameStatus_copy = 0;
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_SAVE;
            }
        }
        break;
    case MINIGAME_END_STEP_SAVE:
        if (g_Minigame.difficultyUnlockedInd != 0 || g_Minigame.grandPrixUnlockedInd != 0) {
            if (endGame_memoryCardSaveStep(1)) {
                g_GameLogic.gameStatusStep = MINIGAME_END_STEP_AFTER_SAVE;
            }
        } else {
            g_GameLogic.gameStatusStep = MINIGAME_END_STEP_AFTER_SAVE;
        }
        break;
    case MINIGAME_END_STEP_AFTER_SAVE:
        if (g_Minigame.challengeModeInd != 0) {
            g_GameLogic.gameStatusStep = MINIGAME_END_STEP_CHALLENGE_PORTRAIT;
        } else {
            g_GameLogic.gameStatusStep = MINIGAME_END_STEP_NEXT_SCREEN;
        }
        stopCrowdReactionSounds();
        break;
    case MINIGAME_END_STEP_NEXT_SCREEN:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            pauseControl.state = MINIGAME_PAUSE_STATE_INIT;
            if (g_Minigame.soloPlayerSlot >= 0) {
                SetGameStatus(GAME_STATUS_0x24);
            } else {
                SetGameStatus(GAME_STATUS_MINIGAME_POST_MENU);
            }
        } else if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0 &&
                   g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            SetGameStatus(GAME_STATUS_0x24);
        } else {
            pauseControl.screen = 0;
            pauseControl.state = MINIGAME_PAUSE_STATE_INIT;
            if (g_Minigame.grandPrixInd != 0) {
                SetGameStatus(GAME_STATUS_0x26);
            } else {
                SetGameStatus(GAME_STATUS_MINIGAME_POST_MENU);
            }
        }
        break;
    case MINIGAME_END_STEP_CHALLENGE_PORTRAIT:
        changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, (s8)challengeTransitionPortraitIDs[g_Challenge.captain]);
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = MINIGAME_END_STEP_CHALLENGE_EXIT;
        }
        break;
    case MINIGAME_END_STEP_CHALLENGE_EXIT:
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            if (g_Minigame.winLossResult != MINIGAME_RESULT_NONE) {
                g_d_GameSettings.minigameResultRank = 1;
            } else {
                g_d_GameSettings.minigameResultRank = 0;
            }
        } else if (g_Minigame.challenge_minigame_haven_tWonYetIndicator != 0) {
            g_d_GameSettings.minigameResultRank = 0;
        } else {
            g_d_GameSettings.minigameResultRank = g_Minigame.playerSlots.rank[g_d_GameSettings.humanMinigameSlot];
        }
        minigameWinnerSpotlight_stop();
        minigameWinnerStars_stop();
        mm_UnloadModels();
        g_GameLogic.framesOfExitingToMenu = 1;
        break;
    }
    minigameEndHook();
}

void minigameEndHook(void) {
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        bOD_UpdateFieldObjects();
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
        wallBallEmptyHook();
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        bB_dropFallingBarrels();
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
        ccs_EmptyHook();
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
        pP_EmptyHook();
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        sD_EmptyHook();
    }
}

void minigameBuildResultEntry(MinigameResultEntry* out) {
    memset(out, 0, sizeof(MinigameResultEntry));
    if (g_Minigame.humanPlayerCount == 1) {
        out->charID = inMemRoster[0][g_Minigame.playerSlots.characterIndex[g_Minigame.soloPlayerSlot]].stats.CharID;
        if (g_Minigame.grandPrixInd != 0) {
            MiniGrandPrixScoreInput input;

            minigameFillGrandPrixScoreInput(&input);
            out->score = (s16)calcGrandPrixTotal(&input);
            out->count = 0;
        } else {
            out->score = g_Minigame.miniGameCurrentPoints[g_Minigame.soloPlayerSlot];
            if (out->score > minigameScoreCaps[g_Minigame.GameMode_MiniGame]) {
                out->score = minigameScoreCaps[g_Minigame.GameMode_MiniGame];
            }
            switch (g_Minigame.GameMode_MiniGame) {
            case MINI_GAME_ID_BOBOMB_DERBY:
                out->count = g_Minigame.bOD_HitPowerOfEachChar[g_Minigame.soloPlayerSlot];
                if (out->count > BOD_RECORD_HIT_POWER_CAP) {
                    out->count = BOD_RECORD_HIT_POWER_CAP;
                }
                break;
            default:
                out->count = 0;
                break;
            }
        }
    }
}

MinigameResultEntry* minigameGetScoreTable(void) {
    if (g_Minigame.grandPrixInd != 0) {
        return &g_MinigameRecords.scores[7][0];
    }
    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
        return &g_MinigameRecords.scores[g_Minigame.GameMode_MiniGame - 1][5];
    }
    return &g_MinigameRecords.scores[0][0];
}

int minigameGetScoreRank(MinigameResultEntry* entry) {
    MinigameResultEntry* table;
    u32 i;

    if (g_Minigame.humanPlayerCount != 1) {
#ifdef __MWERKS__
        return; // BUG: returns no value
#else
        return MINIGAME_SCORE_ROW_COUNT; // not in the table
#endif
    }
    table = minigameGetScoreTable();
    i = 0;
    do {
        if (entry->score > table[i].score) {
            break;
        }
        if (entry->score == table[i].score && entry->count > table[i].count) {
            break;
        }
        i++;
    } while (i < MINIGAME_SCORE_ROW_COUNT);
    return i;
}

void minigameUpdateHighScores(void) {
    MinigameResultEntry entry;
    MiniGrandPrixScoreInput input;
    MiniGrandPrixScoreInput* best;
    MinigameResultEntry* table;
    u32 rank;
    u32 i;
    int category;

    g_Minigame.newRecordRow = MINIGAME_SCORE_ROW_COUNT;
    if (g_Minigame.humanPlayerCount != 1) {
        return;
    }
    if (g_Minigame.grandPrixInd == 0 &&
        (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC ||
         g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) &&
        g_Minigame.playerSlots.rank[g_Minigame.soloPlayerSlot] != 1) {
        return;
    }
    minigameBuildResultEntry(&entry);
    rank = minigameGetScoreRank(&entry);
    g_Minigame.newRecordRow = rank;
    if (rank < MINIGAME_SCORE_ROW_COUNT) {
        table = minigameGetScoreTable();
        for (i = MINIGAME_SCORE_ROW_COUNT - 1; i > rank; i--) {
            memcpy(&table[i], &table[i - 1], sizeof(MinigameResultEntry));
        }
        memcpy(&table[rank], &entry, sizeof(MinigameResultEntry));
        g_Minigame.newRecordRank = rank + 1;
    }
    if (g_Minigame.grandPrixInd != 0) {
        minigameFillGrandPrixScoreInput(&input);
        category = characterStaticIndexes[input.charID].requirementRow;
        best = &g_MinigameRecords.grandPrixBest[category];
        if ((s16)calcGrandPrixTotal(&input) > (s16)calcGrandPrixTotal(best)) {
            minigameFillGrandPrixScoreInput(best);
            g_Minigame.grandPrixNewBestInd[0] = TRUE;
        } else if ((s16)calcGrandPrixTotal(&input) == (s16)calcGrandPrixTotal(best) && input.placeRank < best->placeRank) {
            minigameFillGrandPrixScoreInput(best);
            g_Minigame.grandPrixNewBestInd[0] = TRUE;
        }
        if (3 - g_MinigameRecords.grandPrixBestPlace[category] > input.placeRank) {
            g_MinigameRecords.grandPrixBestPlace[category] = 3 - input.placeRank;
            g_Minigame.grandPrixNewBestInd[0] = TRUE;
        }
    }
}

void minigameResultsSwitcher(void) {
    InputStruct* input = &g_Controls[g_System.titlePort];

    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_RESULTS_STEP_START:
        endGame_resetSaveStage();
        g_GameLogic.framesInGameStatus_copy = 0;
        if (g_Minigame.humanPlayerCount == 1) {
            minigameUpdateHighScores();
            if (g_Minigame.grandPrixInd != 0) {
                g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_WAIT_SCENE;
            } else {
                g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_WAIT_BEFORE_PROMPT;
            }
        } else {
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_WAIT_BEFORE_PROMPT;
        }
        break;
    case MINIGAME_RESULTS_STEP_WAIT_SCENE:
        if (g_Minigame.resultsScene->holdReached != 0) {
            g_GameLogic.framesInGameStatus_copy = FRAMES(30);
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_SHOW;
        }
        break;
    case MINIGAME_RESULTS_STEP_SHOW:
        if (g_GameLogic.framesInGameStatus_copy >= MINIGAME_INPUT_DELAY_FRAMES) {
#if VERSION >= VERSION_JP // Z alone opens it in the demos
            if ((input->buttonInput & INPUT_TRIGGER_Z) && (input->buttonInput & INPUT_BUTTON_Y) &&
                (input->buttonInput & INPUT_BUTTON_B)) {
#else
            if (input->newButtonInput & INPUT_TRIGGER_Z) {
#endif
                sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                g_GameLogic.framesInGameStatus_copy = 0;
                g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_HIDDEN_SCREEN;
            } else if (input->newButtonInput & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                g_Minigame.resultsScene->closeRequested = 1;
                g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_CLOSE_SCENE;
            }
        }
        break;
    case MINIGAME_RESULTS_STEP_HIDDEN_SCREEN:
        if (g_GameLogic.framesInGameStatus_copy > MINIGAME_INPUT_DELAY_FRAMES) {
#if VERSION >= VERSION_JP // Z closes it too in the demos
            if (input->newButtonInput & INPUT_BUTTON_B) {
#else
            if ((input->newButtonInput & INPUT_BUTTON_B) || (input->newButtonInput & INPUT_TRIGGER_Z)) {
#endif
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                g_GameLogic.framesInGameStatus_copy = 0;
                g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_SHOW;
            }
        }
        break;
    case MINIGAME_RESULTS_STEP_CLOSE_SCENE:
        if (g_Minigame.resultsScene == NULL) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_WAIT_BEFORE_PROMPT;
        }
        break;
    case MINIGAME_RESULTS_STEP_WAIT_BEFORE_PROMPT:
        if (g_GameLogic.framesInGameStatus_copy > 20) {
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_PRESS_TO_CONTINUE;
        }
        break;
    case MINIGAME_RESULTS_STEP_PRESS_TO_CONTINUE:
        if (input->newButtonInput & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_SAVE;
        }
        break;
    case MINIGAME_RESULTS_STEP_SAVE:
        if (g_Minigame.difficultyUnlockedInd != 0 || g_Minigame.grandPrixUnlockedInd != 0 || g_Minigame.newRecordRank != 0 || g_Minigame.grandPrixNewBestInd[0] != 0) {
            if (endGame_memoryCardSaveStep(1)) {
                g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_PREPARE_POST_MENU;
                g_Minigame.grandPrixNewBestInd[0] = FALSE;
            }
        } else {
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_PREPARE_POST_MENU;
        }
        break;
    case MINIGAME_RESULTS_STEP_PREPARE_POST_MENU:
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_WAIT_BEFORE_POST_MENU;
        break;
    case MINIGAME_RESULTS_STEP_WAIT_BEFORE_POST_MENU:
        if (g_GameLogic.framesInGameStatus_copy > 20) {
            g_GameLogic.gameStatusStep = MINIGAME_RESULTS_STEP_POST_MENU;
        }
        break;
    case MINIGAME_RESULTS_STEP_POST_MENU:
        pauseControl.screen = 0;
        pauseControl.state = MINIGAME_PAUSE_STATE_INIT;
        SetGameStatus(GAME_STATUS_MINIGAME_POST_MENU);
        break;
    }
}

void postMinigame(void) {
    int i;
    CharacterStats* stats;

    SATURATING_INCREMENT(pauseControl.menuFrames);
    SATURATING_INCREMENT(pauseControl.counter);
    SATURATING_INCREMENT(pauseControl.stateFrames);
    switch (pauseControl.state) {
    case MINIGAME_PAUSE_STATE_INIT:
#if VERSION >= VERSION_JP // the demos have one set of options
        if (g_Minigame.multiPlayerInd != 0 || g_d_GameSettings.minigameUnlockedDifficulty[g_Minigame.GameMode_MiniGame - 1] == 0) {
            pauseControl.optionSet = MINIGAME_MENU_POST_NO_DIFFICULTY;
        } else if (g_Minigame.difficultyUnlockedInd != 0) {
            pauseControl.optionSet = MINIGAME_MENU_POST_SOLO_UNLOCKED;
        } else {
            pauseControl.optionSet = MINIGAME_MENU_POST_SOLO;
        }
        if (g_Minigame.grandPrixInd != 0) {
            if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
                pauseControl.optionSet = MINIGAME_MENU_POST_GRAND_PRIX_LAST;
            } else {
                pauseControl.optionSet = MINIGAME_MENU_POST_GRAND_PRIX;
            }
        }
#else
        pauseControl.optionSet = MINIGAME_MENU_POST_NO_DIFFICULTY;
#endif
        pauseControl.menuFrames = 0;
        pauseControl.counter = 0;
        pauseControl.cursor = 0;
        pauseControl.state = MINIGAME_PAUSE_STATE_OPENING;
        break;
    case MINIGAME_PAUSE_STATE_OPENING:
        pauseControl.counter = 0;
        pauseControl.state = MINIGAME_PAUSE_STATE_OPEN_WAIT;
        break;
    case MINIGAME_PAUSE_STATE_OPEN_WAIT:
        if (pauseControl.counter >= 20) {
            pauseControl.state = MINIGAME_PAUSE_STATE_MENU;
        }
        break;
    case MINIGAME_PAUSE_STATE_MENU:
        postMinigameMenuUpdate();
        pauseControl.counter = 0;
        pauseControl.stateFrames = 0;
        break;
    case MINIGAME_PAUSE_STATE_EXIT_FADE:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            pauseControl.state = MINIGAME_PAUSE_STATE_EXIT;
        }
        break;
    case MINIGAME_PAUSE_STATE_EXIT:
        if (g_Minigame.grandPrixInd != 0) {
            if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
                if (pauseControl.cursor == 0) {
                    g_Minigame.retryInd = TRUE;
                    minigameStartGrandPrix();
                    SetGameStatus(GAME_STATUS_0x29);
                } else if (pauseControl.cursor == 1) {
                    g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
                    SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
                } else {
                    g_Minigame.nextGameStatus = GAME_STATUS_MINIGAME_SELECT;
                    SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
                }
                camScript_stop();
                camScript_releaseFov();
            } else if (pauseControl.cursor == 0) {
                SetGameStatus(GAME_STATUS_0x29);
            } else {
                SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
            }
        } else {
            switch ((postMinigameMenuActions + pauseControl.optionSet * 5)[pauseControl.cursor - 0x32]) {
            case POST_MINIGAME_ACTION_RETRY:
                g_Minigame.retryInd = TRUE;
                SetGameStatus(GAME_STATUS_LOAD_GAME);
                break;
            case POST_MINIGAME_ACTION_CHARACTER_SELECT:
                g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
                SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
                break;
            case POST_MINIGAME_ACTION_DIFFICULTY_SELECT:
                g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
                g_Minigame.charReselectInd = TRUE;
                SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
                break;
            case POST_MINIGAME_ACTION_MINIGAME_SELECT:
                g_Minigame.nextGameStatus = GAME_STATUS_MINIGAME_SELECT;
                SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
                break;
            case POST_MINIGAME_ACTION_NEXT_DIFFICULTY:
                g_Minigame.retryInd = TRUE;
                g_Minigame.soloMinigameDifficulty++;
                g_Minigame.nextDifficultyInd = TRUE;
                SetGameStatus(GAME_STATUS_MINIGAME_READY);
                break;
            }
        }
        mm_UnloadModels();
        if (g_Minigame.nextDifficultyInd != 0) {
            minigames_pickOpponentsAndLoadStats();
            g_Minigame.miniGameNumberOfParticipants = (minigameParticipantCounts + g_Minigame.GameMode_MiniGame * 5)[g_Minigame.soloMinigameDifficulty];
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.playerSlots.aiControlledInd[i] != 0) {
                    if (g_Minigame.miniGameNumberOfParticipants == 1) {
                        g_Minigame.playerSlots.characterIndex[i] = -1;
                    } else {
                        stats = &((CharacterStats*)&Static_Stats_Tables)[g_Minigame.selectSlots[g_Minigame.playerSlots.characterIndex[i]].charID];
                        memcpy(&inMemRoster[0][g_Minigame.playerSlots.characterIndex[i]], stats, sizeof(CharacterStats));
                        g_Minigame.battingHandedness[i] = stats->stats.FieldingArm * 2 + stats->stats.BattingStance;
                        g_Minigame.playerSlots.charID[i] = inMemRoster[0][g_Minigame.playerSlots.characterIndex[i]].stats.CharID;
                    }
                }
            }
        }
        g_Minigame.minigameInactiveInd = TRUE;
        g_Minigame.endSequencePhase = END_SEQUENCE_PHASE_IDLE;
        minigameWinnerSpotlight_stop();
        minigameWinnerStars_stop();
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
        break;
    case MINIGAME_PAUSE_STATE_QUIT_PROMPT:
#if VERSION >= VERSION_JP // the demos quit without asking
        switch (exitMenu_main(g_Controls[pauseControl.port].newButtonInput)) {
        case EXIT_MENU_RESULT_QUIT:
            g_GameLogic.framesInGameStatus_copy = 0;
            pauseControl.state = MINIGAME_PAUSE_STATE_QUIT;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            pauseControl.state = MINIGAME_PAUSE_STATE_MENU;
            break;
        }
#else
        pauseControl.state = MINIGAME_PAUSE_STATE_QUIT;
#endif
        break;
    case MINIGAME_PAUSE_STATE_QUIT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            g_Minigame.minigameInactiveInd = TRUE;
            pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
            minigameWinnerSpotlight_stop();
            minigameWinnerStars_stop();
            mm_UnloadModels();
            messageBox_forceClosed();
            g_GameLogic.framesOfExitingToMenu = 1;
        }
        break;
    }
}

void postMinigameMenuUpdate(void) {
#if VERSION >= VERSION_JP // the demos have the same two options in every mode
    int count;
    int menu;
    int pressed;
    u8 type;

    count = 5;
    type = pauseControl.optionSet;
    menu = type - MINIGAME_MENU_POST_SOLO;
    if (g_Minigame.grandPrixInd != 0) {
        if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
            count = 4;
        } else {
            count = 3;
        }
    } else if (type == MINIGAME_MENU_POST_NO_DIFFICULTY) {
        count = 4;
    }
#else
    MiniGameStruct* minigame = &g_Minigame;
    int count = 2;
    int menu = 0;
    int pressed;

#endif
    pressed = checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A);
    if (pressed != 0) {
#if VERSION >= VERSION_JP // the same test in both
        if (g_Minigame.grandPrixInd != 0) {
#else
        if (minigame->grandPrixInd != 0) {
#endif
            if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
                s8 cursor = pauseControl.cursor;

                if (cursor == 3) {
                    pauseControl.state = MINIGAME_PAUSE_STATE_QUIT_PROMPT;
                } else if (cursor == 1) {
                    pauseControl.state = MINIGAME_PAUSE_STATE_EXIT_FADE;
                } else {
                    pauseControl.state = MINIGAME_PAUSE_STATE_EXIT_FADE;
                }
            } else if (pauseControl.cursor == 2) {
                pauseControl.state = MINIGAME_PAUSE_STATE_QUIT_PROMPT;
            } else {
                pauseControl.state = MINIGAME_PAUSE_STATE_EXIT_FADE;
            }
        } else {
            switch ((postMinigameMenuActions + menu * 5)[pauseControl.cursor]) {
            case POST_MINIGAME_ACTION_QUIT:
                pauseControl.state = MINIGAME_PAUSE_STATE_QUIT_PROMPT;
                break;
            default:
                pauseControl.state = MINIGAME_PAUSE_STATE_EXIT_FADE;
                break;
            }
        }
        pauseControl.port = pressed - 1;
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        if (pauseControl.state == MINIGAME_PAUSE_STATE_QUIT_PROMPT) {
            exitMenu_resetFrame();
        }
    } else if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_UP)) {
        if (pauseControl.cursor == 0) {
            pauseControl.cursor = count - 1;
        } else {
            pauseControl.cursor--;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (checkForButtonPressToSkip(SKIP_INPUT_REPEAT, INPUT_BUTTON_DOWN)) {
        if (pauseControl.cursor < count - 1) {
            pauseControl.cursor++;
        } else {
            pauseControl.cursor = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }
}

BOOL checkForPauses(void) {
    int i;

    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        return FALSE;
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.characterIndex[i] >= 0 && g_Minigame.playerSlots.aiControlledInd[i] == FALSE &&
            (g_Controls[g_Minigame.playerSlots.characterIndex[i]].newButtonInput & INPUT_BUTTON_START)) {
            goto found; // the pause setup inside the loop changes the code
        }
    }
    return FALSE;
found:
    g_Minigame.pauseInd = TRUE;
    pauseControl.port = g_Minigame.playerSlots.characterIndex[i];
    pauseControl.menuFrames = 0;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        pauseControl.optionSet = MINIGAME_MENU_PAUSE_CHALLENGE;
    } else if (g_Minigame.grandPrixInd != 0) {
        pauseControl.optionSet = MINIGAME_MENU_PAUSE_GRAND_PRIX;
    } else {
        pauseControl.optionSet = MINIGAME_MENU_PAUSE;
    }
    pauseControl.state = MINIGAME_PAUSE_STATE_INIT;
    pauseControl.cursor = 0;
    return TRUE;
}

void minigamePause(void) {
    g_System.animationsFrozen = 1;
    SATURATING_INCREMENT(pauseControl.menuFrames);
    SATURATING_INCREMENT(pauseControl.counter);
    SATURATING_INCREMENT(pauseControl.stateFrames);
    switch (pauseControl.state) {
    case MINIGAME_PAUSE_STATE_INIT:
        pauseControl.counter = 0;
        pauseControl.state = MINIGAME_PAUSE_STATE_OPENING;
        break;
    case MINIGAME_PAUSE_STATE_OPENING:
        pauseControl.state = MINIGAME_PAUSE_STATE_MENU;
        break;
    case MINIGAME_PAUSE_STATE_OPEN_WAIT:
        if (pauseControl.counter > 20) {
            pauseControl.state = MINIGAME_PAUSE_STATE_MENU;
        }
        break;
    case MINIGAME_PAUSE_STATE_MENU:
        minigamePauseMenuUpdate();
        pauseControl.counter = 0;
        pauseControl.stateFrames = 0;
        pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_INIT;
        break;
    case MINIGAME_PAUSE_STATE_RESUME:
        pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
        pauseControl.state = MINIGAME_PAUSE_STATE_RESUME_WAIT;
        break;
    case MINIGAME_PAUSE_STATE_RESUME_WAIT:
        if (pauseControl.optionListExit == OPTION_LIST_EXIT_DONE) {
            g_Minigame.pauseInd = FALSE;
        }
        break;
    case MINIGAME_PAUSE_STATE_EXIT_FADE:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            pauseControl.state = MINIGAME_PAUSE_STATE_EXIT;
        }
        break;
    case MINIGAME_PAUSE_STATE_EXIT:
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        g_Minigame.minigameInactiveInd = TRUE;
        pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
        g_Minigame.pauseInd = FALSE;
        stopAllEffects();
        mm_UnloadModels();
        g_Minigame.nextGameStatus = GAME_STATUS_MINIGAME_SELECT;
        SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
        break;
    case MINIGAME_PAUSE_STATE_QUIT_PROMPT:
        switch (exitMenu_main(g_Controls[pauseControl.port].newButtonInput)) {
        case EXIT_MENU_RESULT_QUIT:
            g_GameLogic.framesInGameStatus_copy = 0;
            pauseControl.state = MINIGAME_PAUSE_STATE_QUIT;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            pauseControl.state = MINIGAME_PAUSE_STATE_MENU;
            break;
        }
        break;
    case MINIGAME_PAUSE_STATE_QUIT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
                changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, (s8)challengeTransitionPortraitIDs[g_Challenge.captain]);
            } else {
                changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
            }
        }
        if (sceneTransition.covered != 0) {
            g_Minigame.minigameInactiveInd = TRUE;
            pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
            g_Minigame.pauseInd = FALSE;
            g_d_GameSettings.quitFromPause = 1;
#if VERSION < VERSION_JP // the demos also note that the game goes back to the menus
            setReturnToMenuAfterMatch(1);
#endif
            mm_UnloadModels();
            messageBox_forceClosed();
            g_GameLogic.framesOfExitingToMenu = 1;
        }
        break;
    case MINIGAME_PAUSE_STATE_HELP_BANNER:
        minigamePauseHelpUpdate();
        break;
    case MINIGAME_PAUSE_STATE_HELP_PAGES:
        minigamePauseHelpUpdate();
        break;
    case MINIGAME_PAUSE_STATE_RETRY_FADE:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            pauseControl.state = MINIGAME_PAUSE_STATE_RETRY;
        }
        break;
    case MINIGAME_PAUSE_STATE_RETRY:
        g_Minigame.retryInd = TRUE;
        mm_UnloadModels();
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        stopAllEffects();
        g_Minigame.minigameInactiveInd = TRUE;
        pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
        g_Minigame.pauseInd = FALSE;
        SetGameStatus(GAME_STATUS_LOAD_GAME);
        break;
    }
}

// Which pause menu layout minigamePauseMenuUpdate uses, from the match type
typedef enum _MINIGAME_PAUSE_MENU_LAYOUT {
    MINIGAME_PAUSE_MENU_LAYOUT_EXHIBITION = 0, // 6 entries
    MINIGAME_PAUSE_MENU_LAYOUT_GRAND_PRIX = 1, // 5 entries
    MINIGAME_PAUSE_MENU_LAYOUT_CHALLENGE = 2, // 4 entries
} MINIGAME_PAUSE_MENU_LAYOUT;

void minigamePauseMenuUpdate(void) {
#if VERSION >= VERSION_JP // the demos have the same four options in every mode
    int type;
    int count;
    InputStruct* input;

    type = MINIGAME_PAUSE_MENU_LAYOUT_EXHIBITION;
    input = &g_Controls[pauseControl.port];
    count = 6;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        type = MINIGAME_PAUSE_MENU_LAYOUT_CHALLENGE;
        count = 4;
    } else if (g_Minigame.grandPrixInd != 0) {
        type = MINIGAME_PAUSE_MENU_LAYOUT_GRAND_PRIX;
        count = 5;
    }
#else
    int type = MINIGAME_PAUSE_MENU_LAYOUT_EXHIBITION;
    int count = 4;
    InputStruct* input = &g_Controls[pauseControl.port];

#endif
    if (input->newButtonInput & INPUT_BUTTON_START) {
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        pauseControl.state = MINIGAME_PAUSE_STATE_RESUME;
    } else if (input->newButtonInput & INPUT_BUTTON_A) {
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        switch ((minigamePauseMenuActions + type * 6)[pauseControl.cursor]) {
        case MINIGAME_PAUSE_ACTION_RESUME:
            pauseControl.state = MINIGAME_PAUSE_STATE_RESUME;
            break;
        case MINIGAME_PAUSE_ACTION_RETRY:
            pauseControl.state = MINIGAME_PAUSE_STATE_RETRY_FADE;
            break;
        case MINIGAME_PAUSE_ACTION_HELP_BANNER:
            pauseControl.state = MINIGAME_PAUSE_STATE_HELP_BANNER;
            break;
        case MINIGAME_PAUSE_ACTION_HELP_PAGES:
            pauseControl.state = MINIGAME_PAUSE_STATE_HELP_PAGES;
            break;
        case MINIGAME_PAUSE_ACTION_MINIGAME_SELECT:
            pauseControl.state = MINIGAME_PAUSE_STATE_EXIT_FADE;
            break;
        case MINIGAME_PAUSE_ACTION_QUIT:
            exitMenu_resetFrame();
            pauseControl.state = MINIGAME_PAUSE_STATE_QUIT_PROMPT;
            break;
        }
    } else if (input->newButtonInput & INPUT_BUTTON_B) {
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        if (pauseControl.cursor != 0) {
            pauseControl.cursor = 0;
        } else {
            pauseControl.state = MINIGAME_PAUSE_STATE_RESUME;
        }
    } else if (input->repeatButtonInput & INPUT_BUTTON_UP) {
        if (pauseControl.cursor == 0) {
            pauseControl.cursor = count - 1;
        } else {
            pauseControl.cursor--;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (input->repeatButtonInput & INPUT_BUTTON_DOWN) {
        pauseControl.cursor++;
        if (pauseControl.cursor >= count) {
            pauseControl.cursor = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }
}

void minigamePauseHelpUpdate(void) {
    InputStruct* input = &g_Controls[pauseControl.port];

    switch (pauseControl.minigameHelpState) {
    case MINIGAME_PAUSE_HELP_STAGE_INIT:
        if (pauseControl.state == MINIGAME_PAUSE_STATE_HELP_PAGES || g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            minigameOptionSetup(1);
        }
        pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
        pauseControl.stateFrames = 0;
        pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_MENU_CLOSING;
        break;
    case MINIGAME_PAUSE_HELP_STAGE_MENU_CLOSING:
        if (pauseControl.optionListExit == OPTION_LIST_EXIT_DONE) {
            pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_SPAWN;
        }
        break;
    case MINIGAME_PAUSE_HELP_STAGE_SPAWN:
        pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_OPENING;
        break;
    case MINIGAME_PAUSE_HELP_STAGE_OPENING:
        if (pauseControl.stateFrames > 20) {
            pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_OPEN;
        }
        break;
    case MINIGAME_PAUSE_HELP_STAGE_OPEN:
        if (g_MatchHudState[MATCH_HUD_BYTE(0xC4)] == 0) {
            if (input->newButtonInput & INPUT_BUTTON_B) {
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                pauseControl.stateFrames = 0;
                pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_CLOSING;
            } else if (pauseControl.state == MINIGAME_PAUSE_STATE_HELP_PAGES ||
                       (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus == GAME_STATUS_PAUSED)) {
                if (input->repeatButtonInput & INPUT_BUTTON_RIGHT) {
                    if (g_Minigame.helpPage == g_Minigame.helpPageCount) {
                        g_Minigame.helpPage = 1;
                    } else {
                        g_Minigame.helpPage++;
                    }
                    g_Minigame.helpPageDirLeft = FALSE;
                    g_Minigame.helpPageDelay = 20;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                } else if (input->repeatButtonInput & INPUT_BUTTON_LEFT) {
                    if (g_Minigame.helpPage == 1) {
                        g_Minigame.helpPage = g_Minigame.helpPageCount;
                    } else {
                        g_Minigame.helpPage--;
                    }
                    g_Minigame.helpPageDirLeft = TRUE;
                    g_Minigame.helpPageDelay = 20;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            }
        }
        break;
    case MINIGAME_PAUSE_HELP_STAGE_CLOSING:
        if (pauseControl.stateFrames > 20) {
            pauseControl.counter = 0;
            pauseControl.state = MINIGAME_PAUSE_STATE_OPENING;
        }
        break;
    }
}

u32 minigame_checkIfAIInputIs_Algorithmic_Or_ControllerBased(s8 player) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && player >= 0 && player < MINIGAME_PLAYER_COUNT) {
        return g_Minigame.isAIControlled[player];
    }
    return 0;
}

u32 minigame_getCcsAIControlledInd(s8 player) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && player >= 0 && player < MINIGAME_PLAYER_COUNT) {
        return g_Minigame.ccs_aiControlledInd[player];
    }
    return 0;
}

u32 AI_getPort(s8 player) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && player >= 0 && player < MINIGAME_PLAYER_COUNT) {
        return g_Minigame.portOfAIBeingProcessed[player];
    }
    return 0;
}

u32 minigame_getAIDrivenInputInd(s8 player) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && player >= 0 && player < MINIGAME_PLAYER_COUNT) {
        return g_Minigame.aiDrivenInputInd[player];
    }
    return 0;
}

int minigame_compareDisplayedPoints(const void* a, const void* b) {
    u8 j = *(u8*)b;
    u8 i = *(u8*)a;

    if (g_Minigame.minigamePoints_current_Latest[j][0] != g_Minigame.minigamePoints_current_Latest[i][0]) {
        return g_Minigame.minigamePoints_current_Latest[j][0] - g_Minigame.minigamePoints_current_Latest[i][0];
    }
    return i - j;
}

int minigame_getLeadingPlayer(void) {
    u8 order[MINIGAME_PLAYER_COUNT];
    u32 i;

    i = 0;
    do {
        order[i] = i;
        i++;
    } while (i < g_Minigame.miniGameNumberOfParticipants);
    insertionSort(minigame_compareDisplayedPoints, order, order, 1, g_Minigame.miniGameNumberOfParticipants);
    return order[0];
}

BOOL minigame_displayedPointsAllTied(void) {
    u32 i;

    for (i = 1; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        if (g_Minigame.minigamePoints_current_Latest[i][0] != g_Minigame.minigamePoints_current_Latest[0][0]) {
            return FALSE;
        }
    }
    return TRUE;
}

u32 minigame_pointsAllTied(void) {
    u32 i;

    for (i = 1; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        if (g_Minigame.miniGameCurrentPoints[i] != g_Minigame.miniGameCurrentPoints[0]) {
            return FALSE;
        }
    }
    return TRUE;
}

int minigame_comparePoints(const void* a, const void* b) {
    u8 j = *(u8*)b;
    u8 i = *(u8*)a;

    if (g_Minigame.miniGameCurrentPoints[j] != g_Minigame.miniGameCurrentPoints[i]) {
        return g_Minigame.miniGameCurrentPoints[j] - g_Minigame.miniGameCurrentPoints[i];
    }
    return i - j;
}

int minigame_compareGrandPrixTotals(const void* a, const void* b) {
    u8 j = *(u8*)b;
    u8 i = *(u8*)a;

    if (g_Minigame.grandPrixTotals[j] != g_Minigame.grandPrixTotals[i]) {
        return g_Minigame.grandPrixTotals[j] - g_Minigame.grandPrixTotals[i];
    }
    return i - j;
}

int minigame_compareGrandPrixPrevTotals(const void* a, const void* b) {
    u8 j = *(u8*)b;
    u8 i = *(u8*)a;

    if (g_Minigame.grandPrixPrevTotals[j] != g_Minigame.grandPrixPrevTotals[i]) {
        return g_Minigame.grandPrixPrevTotals[j] - g_Minigame.grandPrixPrevTotals[i];
    }
    return i - j;
}

void minigame_rankPlayers(u8 (*order)[2], int mode) {
    u8 sorted[MINIGAME_PLAYER_COUNT];
    s16 points[MINIGAME_PLAYER_COUNT];
    u32 i;
    u32 j;

    i = 0;
    do {
        sorted[i] = i;
        i++;
    } while (i < g_Minigame.miniGameNumberOfParticipants);
    switch (mode) {
    case MINIGAME_RANK_BY_POINTS:
    default:
        insertionSort(minigame_comparePoints, sorted, sorted, 1, g_Minigame.miniGameNumberOfParticipants);
        i = 0;
        do {
            points[i] = g_Minigame.miniGameCurrentPoints[i];
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
        break;
    case MINIGAME_RANK_BY_GRAND_PRIX_TOTAL:
        insertionSort(minigame_compareGrandPrixTotals, sorted, sorted, 1, g_Minigame.miniGameNumberOfParticipants);
        i = 0;
        do {
            points[i] = g_Minigame.grandPrixTotals[i];
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
        break;
    case MINIGAME_RANK_BY_GRAND_PRIX_PREV_TOTAL:
        insertionSort(minigame_compareGrandPrixPrevTotals, sorted, sorted, 1, g_Minigame.miniGameNumberOfParticipants);
        i = 0;
        do {
            points[i] = g_Minigame.grandPrixPrevTotals[i];
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
        break;
    }
    order[0][0] = sorted[0];
    order[0][1] = 0;
    j = 1;
    while (j < g_Minigame.miniGameNumberOfParticipants) {
        order[j][0] = sorted[j];
        if (points[sorted[j]] == points[sorted[j - 1]]) {
            order[j][1] = order[j - 1][1];
        } else {
            order[j][1] = j;
        }
        j++;
    }
}

BOOL minigame_grandPrixHasPlayed(u32 mode) {
    u32 i;

    for (i = 0; i < g_Minigame.grandPrixRound - 1; i++) {
        if (g_Minigame.grandPrixOrder[i] == mode) {
            return TRUE;
        }
    }
    return FALSE;
}

void minigameStartGrandPrix(void) {
    u32 k;

    memset(&g_Minigame.resultsScene, 0, 0x28);
    g_Minigame.grandPrixFinalHumanCount = 0;
    g_Minigame.grandPrixWonInd = FALSE;
    hugeAnimStruct.stadiumVisible = 0;
    k = 0;
    do {
        g_Minigame.grandPrixOrder[k] = k + 1;
        k++;
    } while (k < GRAND_PRIX_ROUND_COUNT);
    shuffleU8Array(g_Minigame.grandPrixOrder, GRAND_PRIX_ROUND_COUNT, FALSE);
    SetGameStatus(GAME_STATUS_0x28);
}

// g_GameLogic.gameStatusStep in minigames_0x28 (the grand prix help screen before a round)
typedef enum _MINIGAME_GRAND_PRIX_INTRO_STEP {
    MINIGAME_GRAND_PRIX_INTRO_STEP_HELP_START = 0,
    MINIGAME_GRAND_PRIX_INTRO_STEP_FADE_IN = 1,
    MINIGAME_GRAND_PRIX_INTRO_STEP_HELP_MENU = 2,
    MINIGAME_GRAND_PRIX_INTRO_STEP_FADE_OUT = 3,
    MINIGAME_GRAND_PRIX_INTRO_STEP_START_ROUND = 4,
    MINIGAME_GRAND_PRIX_INTRO_STEP_BACK_FADE_OUT = 5,
    MINIGAME_GRAND_PRIX_INTRO_STEP_BACK_TO_CHAR_SELECT = 6,
} MINIGAME_GRAND_PRIX_INTRO_STEP;

void minigames_0x28(void) {
    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_GRAND_PRIX_INTRO_STEP_HELP_START:
        g_GameLogic.gameStatusStep++;
#if VERSION >= VERSION_JP // the demos open the help at the page it was left on
        g_Minigame.helpPage = 0;
#endif
        if (g_Minigame.menuMusicStartedInd == 0) {
            insertSceneTask(startMenuMusic, 1);
        }
        break;
    case MINIGAME_GRAND_PRIX_INTRO_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep++;
        break;
    case MINIGAME_GRAND_PRIX_INTRO_STEP_HELP_MENU:
        minigameHelpMenuUpdate();
        if (g_Minigame.helpMenuResult == MINIGAME_HELP_RESULT_BACK) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_INTRO_STEP_BACK_FADE_OUT;
        } else if (g_Minigame.helpMenuResult != MINIGAME_HELP_RESULT_NONE) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_GRAND_PRIX_INTRO_STEP_FADE_OUT:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep++;
        }
        break;
    case MINIGAME_GRAND_PRIX_INTRO_STEP_START_ROUND:
        stopMenuMusic();
        g_Minigame.menuMusicStartedInd = FALSE;
        SetGameStatus(GAME_STATUS_0x29);
        break;
    case MINIGAME_GRAND_PRIX_INTRO_STEP_BACK_FADE_OUT:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_INTRO_STEP_BACK_TO_CHAR_SELECT;
        }
        break;
    case MINIGAME_GRAND_PRIX_INTRO_STEP_BACK_TO_CHAR_SELECT:
        SetGameStatus(GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT);
        break;
    }
}

// g_GameLogic.gameStatusStep in minigameGrandPrixNextRound (between grand prix rounds)
typedef enum _MINIGAME_GRAND_PRIX_ROUND_STEP {
    MINIGAME_GRAND_PRIX_ROUND_STEP_PICK_GAME = 0, // takes the next game from grandPrixOrder
    MINIGAME_GRAND_PRIX_ROUND_STEP_WAIT_RESULTS = 1, // waits for the results scene to be dismissed
    MINIGAME_GRAND_PRIX_ROUND_STEP_WAIT_FADE_OUT = 2,
    MINIGAME_GRAND_PRIX_ROUND_STEP_AFTER_FADE = 3,
    MINIGAME_GRAND_PRIX_ROUND_STEP_READY = 4,
} MINIGAME_GRAND_PRIX_ROUND_STEP;

void minigameGrandPrixNextRound(void) {
    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_GRAND_PRIX_ROUND_STEP_PICK_GAME:
        g_Minigame.GameMode_MiniGame = g_Minigame.grandPrixOrder[g_Minigame.grandPrixRound++];
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_ROUND_STEP_WAIT_RESULTS;
        break;
    case MINIGAME_GRAND_PRIX_ROUND_STEP_WAIT_RESULTS:
        if (g_Minigame.resultsScene->rouletteDone != 0) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_ROUND_STEP_WAIT_FADE_OUT;
        }
        break;
    case MINIGAME_GRAND_PRIX_ROUND_STEP_WAIT_FADE_OUT:
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_ROUND_STEP_AFTER_FADE;
        }
        break;
    case MINIGAME_GRAND_PRIX_ROUND_STEP_AFTER_FADE:
        g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_ROUND_STEP_READY;
        break;
    case MINIGAME_GRAND_PRIX_ROUND_STEP_READY:
        SetGameStatus(GAME_STATUS_MINIGAME_READY);
        break;
    }
}

void minigameFillGrandPrixScoreInput(MiniGrandPrixScoreInput* input) {
    initGrandPrixScoreInput(input);
    if (g_Minigame.grandPrixInd != 0 && g_Minigame.soloPlayerSlot >= 0 && g_Minigame.soloPlayerSlot < MINIGAME_PLAYER_COUNT) {
        u32 i;
        u8 order[MINIGAME_PLAYER_COUNT][2];

        i = 0;
        do {
            input->vals[i] = g_Minigame.grandPrixPoints[i];
            i++;
        } while (i < GRAND_PRIX_ROUND_COUNT);
        i = 0;
        do {
            input->bytes[i] = g_Minigame.grandPrixOrder[i];
            i++;
        } while (i < GRAND_PRIX_ROUND_COUNT);
        minigame_rankPlayers(order, MINIGAME_RANK_BY_GRAND_PRIX_TOTAL);
        i = 0;
        do {
            if (g_Minigame.soloPlayerSlot == order[i][0]) {
                input->placeRank = order[i][1];
            }
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
        input->extra = g_Minigame.grandPrixTotals[g_Minigame.soloPlayerSlot];
        input->charID = inMemRoster[0][g_Minigame.playerSlots.characterIndex[g_Minigame.soloPlayerSlot]].stats.CharID;
    }
}

void minigames_0x26(void) {
    u8 order[MINIGAME_PLAYER_COUNT][2];
    u32 i;
    u32 j;
    u32 p;

    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_GRAND_PRIX_TALLY_STEP_ADD_POINTS:
        i = 0;
        do {
            g_Minigame.grandPrixPrevTotals[i] = g_Minigame.grandPrixTotals[i];
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
        minigame_rankPlayers(order, MINIGAME_RANK_BY_POINTS);
        i = 0;
        do {
            g_Minigame.grandPrixTotals[order[i][0]] += minigameGrandPrixRankPoints[order[i][1]] * (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT ? 2 : 1);
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
        minigame_rankPlayers(g_Minigame.grandPrixRanks, MINIGAME_RANK_BY_GRAND_PRIX_TOTAL);
        if (g_Minigame.humanPlayerCount == 1) {
            g_Minigame.grandPrixPoints[g_Minigame.GameMode_MiniGame - 1] = g_Minigame.miniGameCurrentPoints[g_Minigame.soloPlayerSlot];
        }
        for (p = 0; p < MINIGAME_PLAYER_COUNT; p++) {
            for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
                if (p == g_Minigame.grandPrixRanks[j][0]) {
                    g_Minigame.playerSlots.rank[p] = g_Minigame.grandPrixRanks[j][1] + 1;
                }
            }
        }
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_FIRST_PAGE;
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_FIRST_PAGE:
        if (g_GameLogic.framesInGameStatus_copy > 120) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_FIRST_PAGE;
        }
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_FIRST_PAGE:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(1800) || checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_SECOND_PAGE;
        }
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_SECOND_PAGE:
        if (g_GameLogic.framesInGameStatus_copy > 120) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_SECOND_PAGE;
        }
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_SECOND_PAGE:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(1800) || checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_FADE_OUT;
        }
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_FADE_OUT:
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_BEFORE_NEXT;
        if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_BEFORE_NEXT:
        if (g_GameLogic.framesInGameStatus_copy > 60) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_TALLY_STEP_NEXT_SCREEN;
        }
        break;
    case MINIGAME_GRAND_PRIX_TALLY_STEP_NEXT_SCREEN:
        if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
            minigameWinnerSpotlight_stop();
            minigameWinnerStars_stop();
            sound_crowd_EffectsStruct._31 = 0;
            SetGameStatus(GAME_STATUS_0x27);
        } else {
            pauseControl.screen = 0;
            pauseControl.state = MINIGAME_PAUSE_STATE_INIT;
            SetGameStatus(GAME_STATUS_MINIGAME_POST_MENU);
        }
        break;
    }
}

void minigames_0x27(void) {
    switch (g_GameLogic.gameStatusStep) {
    case MINIGAME_GRAND_PRIX_FINAL_STEP_SETUP:
        g_Minigame.grandPrixFinalHumanCount = g_Minigame.humanPlayerCount;
        g_Minigame.grandPrixFinalInd = TRUE;
        g_MatchHudState[MATCH_HUD_BYTE(0xB8)] = 0;
        if (g_Minigame.humanPlayerCount == 1) {
            minigameGrandPrixCheckWin();
        }
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_FINAL_STEP_FADE_IN;
        break;
    case MINIGAME_GRAND_PRIX_FINAL_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        if (g_GameLogic.framesInGameStatus_copy == minigameResultsFrames[VIDEO_RATE][1]) {
            g_MatchHudState[MATCH_HUD_BYTE(0xB8)] = 1;
        }
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(300)) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_FINAL_STEP_WAIT_PRESS;
        }
        break;
    case MINIGAME_GRAND_PRIX_FINAL_STEP_WAIT_PRESS:
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_FINAL_STEP_ADVANCE;
        }
        break;
    case MINIGAME_GRAND_PRIX_FINAL_STEP_ADVANCE:
        g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_FINAL_STEP_WAIT_BEFORE_END;
        break;
    case MINIGAME_GRAND_PRIX_FINAL_STEP_WAIT_BEFORE_END:
        if (g_GameLogic.framesInGameStatus_copy > 60) {
            g_GameLogic.gameStatusStep = MINIGAME_GRAND_PRIX_FINAL_STEP_END;
        }
        break;
    case MINIGAME_GRAND_PRIX_FINAL_STEP_END:
        pauseControl.screen = 0;
        pauseControl.state = MINIGAME_PAUSE_STATE_INIT;
        if (g_Minigame.joinedPlayerCount == 1) {
            SetGameStatus(GAME_STATUS_0x24);
        } else {
            SetGameStatus(GAME_STATUS_MINIGAME_POST_MENU);
        }
        break;
    }
}

void minigameGrandPrixCheckWin(void) {
    if (g_Minigame.playerSlots.rank[g_Minigame.soloPlayerSlot] == 1) {
        g_Minigame.grandPrixWonInd = TRUE;
    }
}

#if VERSION >= VERSION_JP // later versions also have a copy of this in minigameEndSwitcher
static inline void awardMinigameCoins(void) {
#else
void minigameAwardCoins(void) {
#endif
    int i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        if (g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
#if VERSION >= VERSION_JP // in the demos the coins are a percentage of the lead over the last player, or behind the winner
            if (g_Minigame.playerSlots.rank[g_d_GameSettings.humanMinigameSlot] == 1) {
                g_d_GameSettings.challengeMinigame_baseCoinsEarned += g_Minigame.miniGameCurrentPoints[g_d_GameSettings.humanMinigameSlot];
            } else {
                g_d_GameSettings.challengeMinigame_baseCoinsEarned += challenge_baseCoinsAwarded[15];
            }
#else
            int points;

            if (g_Minigame.playerSlots.rank[g_d_GameSettings.humanMinigameSlot] == 1) {
                points = 10000;
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (g_Minigame.miniGameCurrentPoints[i] < points) {
                        points = g_Minigame.miniGameCurrentPoints[i];
                    }
                }
                g_d_GameSettings.challengeMinigame_baseCoinsEarned +=
                    challenge_baseCoinsAwarded[15] * (g_Minigame.miniGameCurrentPoints[g_d_GameSettings.humanMinigameSlot] - points) / 100;
            } else {
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (g_Minigame.playerSlots.rank[i] == 1) {
                        points = g_Minigame.miniGameCurrentPoints[i];
                        break;
                    }
                }
                g_d_GameSettings.challengeMinigame_baseCoinsEarned +=
                    challenge_baseCoinsAwarded[16] * (points - g_Minigame.miniGameCurrentPoints[g_d_GameSettings.humanMinigameSlot]) / 100;
            }
#endif
        }
    } else if (g_Minigame.challenge_minigame_haven_tWonYetIndicator != 0) {
        g_d_GameSettings.challengeMinigame_baseCoinsEarned += challenge_baseCoinsAwarded[7];
    } else if (g_Minigame.playerSlots.rank[g_d_GameSettings.humanMinigameSlot] == 1) {
        // the result of this loop is not used
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.rank[i] > 1) {
                break;
            }
        }
        g_d_GameSettings.challengeMinigame_baseCoinsEarned += challenge_baseCoinsAwarded[6];
    } else if (g_d_GameSettings.challengeDifficulty != 0) {
        g_d_GameSettings.challengeMinigame_baseCoinsEarned += challenge_baseCoinsAwarded[8];
    }
    g_d_GameSettings.minigameResults[0][0] = g_Minigame.miniGameCurrentPoints[0];
    g_d_GameSettings.minigameResults[0][1] = g_Minigame.playerSlots.rank[0];
    g_d_GameSettings.minigameResults[1][0] = g_Minigame.miniGameCurrentPoints[1];
    g_d_GameSettings.minigameResults[1][1] = g_Minigame.playerSlots.rank[1];
    g_d_GameSettings.minigameResults[2][0] = g_Minigame.miniGameCurrentPoints[2];
    g_d_GameSettings.minigameResults[2][1] = g_Minigame.playerSlots.rank[2];
    g_d_GameSettings.minigameResults[3][0] = g_Minigame.miniGameCurrentPoints[3];
    g_d_GameSettings.minigameResults[3][1] = g_Minigame.playerSlots.rank[3];
    starMissionsMinigamesTotalPoints();
}

#if VERSION >= VERSION_JP // the demos have the whole function under this name
void minigameAwardCoins(void) {
    awardMinigameCoins();
}
#endif

void minigame_playItemSpawnSfx(void) {
    callSfx(SFX_MINI_ITEM_SPAWN);
}
