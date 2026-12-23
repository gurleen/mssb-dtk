#ifndef __GAME_MINIGAME_MINIGAME_TABLES_H_
#define __GAME_MINIGAME_MINIGAME_TABLES_H_

#include "mssbTypes.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "main/system/video_rate.h"

#define WALL_BALL_WALL_COUNT 7 // g_Minigame.wallBallWalls and the wall model slots

typedef struct {
    f32 gravity; // for a qualifying hit
    f32 _04;
    f32 perfectHitPowerMult;
    f32 fireworkDistance; // home run distance from home plate at which the fireworks go off
} BODBallConsts;

typedef struct {
    VecXYZ points[7][4]; // per spawner: base, throw target, spit origin of a small and of a big plant
    f32 _150[2];
} PPSpawnerTable;

typedef struct {
    u8 count;
    u8 points;
} CCSGemType;

// Indexes of bOD_frameConsts
typedef enum _BOD_FRAMES {
    BOD_FRAMES_MISS_COUNTDOWN = 0,
    BOD_FRAMES_GROUND_BALL_COUNTDOWN = 1,
    BOD_FRAMES_DEAD_BALL_COUNTDOWN = 2,
    BOD_FRAMES_PITCH_WAIT = 3,
    BOD_FRAMES_WINDUP = 4,
    BOD_FRAMES_FIREWORK_YAW_SPREAD = 5, // an angle, not frames
    BOD_FRAMES_FIREWORK_PITCH_SPREAD = 6, // an angle, not frames
    BOD_FRAMES_MAX_FIREWORK_BURSTS = 7, // a count, not frames
    BOD_FRAMES_FIREWORK_RUMBLE_DELAY = 8,
    BOD_FRAMES_GOAL_BANNER_DELAY = 9
} BOD_FRAMES;

// Indexes of bOD_scoreConsts
typedef enum _BOD_SCORE {
    BOD_SCORE_KING_BOMB_BONUS = 7,
    BOD_SCORE_STREAK_BONUS = 8 // times the length of the streak
} BOD_SCORE;

// Indexes of bOD_bB_frameConsts
typedef enum _BB_FRAMES {
    BB_FRAMES_MISS_COUNTDOWN = 0,
    BB_FRAMES_HIT_COUNTDOWN = 1,
    BB_FRAMES_TURN_END_WAIT = 2,
    BB_FRAMES_WIN_WAIT = 3,
    BB_FRAMES_LIVE_BALL = 4,
    BB_FRAMES_POINTS_PER_BARREL = 5, // points, not frames
    BB_FRAMES_PITCH_WAIT = 6,
    BB_FRAMES_WINDUP = 7,
    BB_FRAMES_FIRST_PITCH_DELAY = 8,
    BB_FRAMES_PITCH_SPEED = 9, // a speed, not frames
    BB_FRAMES_GOAL_BANNER_DELAY = 10
} BB_FRAMES;

// Indexes of bB_turnConsts; 0 to 3 are the pitches per turn at each solo difficulty
typedef enum _BB_TURN_CONST {
    BB_TURN_CONST_MULTIPLAYER_PITCHES = 4,
    BB_TURN_CONST_MULTIPLAYER_ROUNDS = 5,
    BB_TURN_CONST_BOMB_BONUS_PITCHES = 6 // [6] solo, [7] multiplayer
} BB_TURN_CONST;

// Indexes of bB_barrelConsts
typedef enum _BB_BARREL_CONST {
    BB_BARREL_CONST_DROP_HEIGHT = 0,
    BB_BARREL_CONST_FALL_VELOCITY = 1,
    BB_BARREL_CONST_HALF_WIDTH = 2,
    BB_BARREL_CONST_HEIGHT = 3,
    BB_BARREL_CONST_BOUNCE_VELOCITY = 4,
    BB_BARREL_CONST_GRAVITY = 5
} BB_BARREL_CONST;

#define BB_BARREL_COUNT 15
#define BB_ROWS 3    // a barrel's index is column * BB_ROWS + row, with row 0 on the ground
#define BB_COLUMNS 5

// Tuning tables of all the minigames, defined in minigame_framework.c
extern E(u8, MINI_GAME_ID) minigameSelectMenuGameIDs[8];
extern u8 lbl_3_data_21270[8];
extern u8 minigameIntroFrames[VIDEO_RATES][2];
extern u8 minigameAIStrengthTable[8][5];
extern f32 resultsFielderMinigameOffsets[7][4];
extern s16 minigameResultsFrames[VIDEO_RATES][2];
extern VecXYZ bOD_bB_pitchBallPos;
extern u8 minigamePitchSpeeds_base[8];
extern u8 bOD_pitchSpeedWeights[48];
extern u8 soloBODPitchSelectionType[8];
extern u8 bOD_multiPitchSelectionTypes[4];
extern u8 bOD_fireworkTimerRanges[VIDEO_RATES][4];
extern u8 bOD_multiInningsAndPitches[8];
extern s16 bOD_scoreConsts[10];
extern s16 bOD_challenge_nPitches_Points[4][2];
extern BODBallConsts bOD_ballConsts;
extern s16 bOD_frameConsts[VIDEO_RATES][10];
extern u16 minigameHudBodHomeRunPointsDelays[VIDEO_RATES][2];
extern u8 bOD_bB_pitchRouletteTypes[8];
extern u8 bOD_bB_pitchRouletteWeights[24];
extern u8 bOD_bB_pitchRouletteWeightsDefault[8];
extern u8 bOD_aiBaseWeights[8][3];
extern s8 bOD_aiTimingOffsetRanges[VIDEO_RATES][4][6];
extern s8 bOD_aiChargeWeightsPerStreak[4][3];
extern s8 bOD_aiTimingWeightsPerStreak[4][3];
extern s8 bOD_aiChargeWeightsKingBomb[4][3];
extern s8 bOD_aiTimingWeightsKingBomb[4][3];
extern s8 bOD_aiChargeWeightsRandomPitch[4][3];
extern s8 bOD_aiTimingWeightsRandomPitch[4][3];
extern f32 wallBall_pitcherWaitingOffsets[8];
extern VecXYZ wallBall_wallPosTable[14];
extern f32 wallBall_wallStateOffsets[VIDEO_RATES][6];
extern VecXYZ wallBall_coinSpawnPositions[7];
extern f32 wallBall_coinPhysicsConsts[VIDEO_RATES][5];
extern u32 wallBall_nCoinsToGenerate[3];
extern s16 wallBall_pitchPowerAndCoinTable[12];
extern u8 wallBall_inningLimits[5];
extern u8 wallBall_inningLimitThreshold;
extern s16 wallBall_lastInningMultiplier;
extern f32 wallBall_wallBounceConsts[2];
extern s16 wallBall_frameConsts[VIDEO_RATES][5];
extern f32 wallBall_wallMotionConsts[VIDEO_RATES][3];
extern s8 wallBall_aiOffsetChance[4][7];
extern s8 wallBall_aiOffsetRange[4][2];
extern s8 wallBall_aiPerfectMissChance[4];
extern VecXYZ barrelBaseCoordinates[15];
extern f32 bB_barrelConsts[VIDEO_RATES][6];
extern s16 bB_dropConsts[VIDEO_RATES][3];
extern s16 bB_challengePointsRequired[4];
extern u8 bB_turnConsts[12];
extern s16 bOD_bB_frameConsts[VIDEO_RATES][11];
extern s8 bBAI_swingFrameOffsetByColumn[8];
extern u8 bBAI_canPreferFewestBarrels[4];
extern s8 bBAI_chanceToPreferFewestBarrels[4];
extern s8 bBAI_chanceToMissTimeSwing[4];
extern s8 bBAI_framesMistimedBy[VIDEO_RATES][4];
extern s8 bBAI_chanceToOverrideVertAngleToMiddleRow[4];
extern f32 ccs_resultsRunnerOffsets[4][2];
extern VecXYZ ccs_chompStartPos;
extern s16 ccs_chompJumpRollWeights[5][9];
extern u8 ccs_runnerStartBases[5][4];
extern u8 ccs_timeLimitSeconds[8];
extern u8 ccs_itemWeightsByPhase[4][2];
extern CCSGemType ccs_itemGemCounts[4];
extern f32 ccs_coinPhysicsConsts[VIDEO_RATES][7];
extern s16 ccs_coinLifetimeFrames;
extern u8 ccs_chompTargetThresholds[5][3];
extern s16 ccs_powerupTimers[VIDEO_RATES][3];
extern s8 ccsAI_bPressDelayRanges[VIDEO_RATES][4][2];
extern f32 ccsAI_targetDistThresholds[4];
extern s8 ccsAI_decisionDelayRanges[VIDEO_RATES][4][2];
extern s16 ccsAI_evadeLeadRanges[VIDEO_RATES][4][2];
extern s16 ccsAI_evadeLeadRangesBehind[VIDEO_RATES][4][2];
extern s8 ccsAI_dodgeDelayRanges[VIDEO_RATES][4][2];
extern s8 ccsAI_dodgeDelayRangesSpecial[VIDEO_RATES][4][2];
extern s8 ccsAI_stopChances[4];
extern s8 ccsAI_earliestStopCycles[4];
extern u8 sD_timeLimitSeconds[8];
extern VecXZ sD_fielderStartPositions[4];
extern VecXYZ sD_starSpawnPos;
extern f32 sD_coinPhysicsConsts[VIDEO_RATES][19];
typedef struct SDCoinConsts {
    /* 0x0 */ s16 minSpawnFrames;
    /* 0x2 */ s16 maxSpawnFrames;
    /* 0x4 */ s16 coinsPerSpawn;
    /* 0x6 */ s16 lifetimeFrames;
    /* 0x8 */ s16 angleSpread;
    /* 0xA */ s16 points;
    /* 0xC */ s16 spawnsPerBag; // every this many spawns, a bag of coins comes out
    /* 0xE */ s16 stolenPoints; // moved from a player to the one who hits them
} SDCoinConsts; // size: 0x10
extern SDCoinConsts sD_coinConsts[VIDEO_RATES];
extern f32 sD_starConsts[7];
extern s16 sD_starTimings[VIDEO_RATES][6];
extern s16 sD_fireBarWaveTimes[2][2];
extern s16 sD_fireBarAngleStep;
extern VecXYZ sD_fireBarCenter;
extern f32 sD_fireBarRadii[3];
extern s16 sD_fireBarGrowParams[2];
extern f32 sD_thwompConsts[VIDEO_RATES][9];
extern s16 sD_thwompSectorDivisors[4];
extern s16 sD_thwompTimingRanges[4][4][2];
extern s16 sD_thwompHoverSeconds[4][4];
extern s16 sD_cameraShakeDuration[VIDEO_RATES];
extern f32 sD_cameraShakeAmplitude;
typedef struct SDPowerupConsts {
    /* 0x00 */ f32 launchSpeedY;
    /* 0x04 */ f32 launchSpeed;
    /* 0x08 */ f32 gravity;
    /* 0x0C */ f32 radius;
    /* 0x10 */ f32 speedUpFactor;
    /* 0x14 */ f32 slowDownFactor;
} SDPowerupConsts; // size: 0x18
extern SDPowerupConsts sD_powerupConsts[VIDEO_RATES];
extern s16 sD_powerupTimers[VIDEO_RATES][3];
extern u8 sD_powerupRollThreshold;
extern f32 sD_stunPushFactors[VIDEO_RATES][2];
extern s16 sD_frameConsts[VIDEO_RATES][4];
extern f32 sD_aiSprintThresholds[4];
extern f32 sD_aiHolderChaseRadii[4];
extern f32 sD_aiThwompAvoidRadii[4];
extern f32 sD_aiPowerup2Radii[4];
extern f32 sD_aiPowerup1Radii[4];
extern f32 sD_aiCoinBagRadii[4];
extern s8 sD_aiFireBarWideAvoidChance[4];
extern s16 sD_aiTurnDivisors[VIDEO_RATES][4];
extern VecXYZ pP_fielderStartPositions[4];
extern PPSpawnerTable pP_spawnerPositions;
extern f32 pP_spawnerYRanges[4];
extern f32 pP_standYOffsets[2];
extern VecXYZ pP_goalBallPositions[4][3];
extern s16 pP_spawnDelayRange[VIDEO_RATES][2];
extern s16 pP_bigPiranhaTimes[5][6];
extern s16 lbl_3_data_21E04[VIDEO_RATES][2];
extern u8 pP_timeLimitSeconds[8];
extern u8 pP_hitsRequiredByKind[8];
extern u8 pP_piranhaPoints[4];
extern u8 pP_throwFramesRange[VIDEO_RATES][2];
extern s8 pP_opponentRankWeights[3];
extern f32 pP_ballPhysicsConsts[VIDEO_RATES][17];
extern s16 pP_frameConsts[VIDEO_RATES][25];
extern u8 pP_aiActionWeights[4][4];
extern s16 pP_aiActionDelayRanges[VIDEO_RATES][4][2];
extern s8 pP_aiAnyThrowChance[4];
extern s8 pP_aiBombPlayerChance[4];

#endif // !__GAME_MINIGAME_MINIGAME_TABLES_H_
