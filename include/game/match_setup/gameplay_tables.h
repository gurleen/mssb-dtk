#ifndef __GAME_MATCH_SETUP_GAMEPLAY_TABLES_H_
#define __GAME_MATCH_SETUP_GAMEPLAY_TABLES_H_

#include "mssbTypes.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/math/vectors.h"
#include "game/match_setup/table_shapes.h"
#include "main/system/video_rate.h"
#include "game/match_setup/match_end.h"

// Tables defined in gameplay_tables.c. That file defines several of them as plain arrays, so it
// does not include this header.
typedef struct _HitPowerRange {
    /*0x0*/ s16 powerLower;
    /*0x2*/ s16 powerUpper;
    /*0x4*/ s16 addedGravity; // multiplied by 100000
} HitPowerRange;

typedef struct _ChemistryMults {
    /*0x00*/ f32 chemBobbleMults[2];
    /*0x08*/ f32 chemMult[3];        // slap contact size, by runners on base with good chemistry
    /*0x14*/ f32 chemBattingMult[3]; // charge hit power, the same way
} ChemistryMults;

// How much speed the ball keeps on the ground, per stadium.
typedef struct _BallBounceConstants {
    /*0x00*/ f32 y1stBounceSpeedKept;
    /*0x04*/ f32 yOtherBouncesSpeedKept;
    /*0x08*/ f32 x1stBounceSpeedKept;
    /*0x0C*/ f32 xOtherBouncesSpeedKept;
    /*0x10*/ f32 rollingSpeedKept;
} BallBounceConstants;

typedef struct _WeightFactors {
    /*0x00*/ f32 _00;
    /*0x04*/ f32 _04;
    /*0x08*/ f32 maxCatchDistance;
    /*0x0C*/ f32 baseCoveringRangeModifier;
    /*0x10*/ f32 diveStartOffset;
} WeightFactors;

typedef struct _BodyCheckBallAngles {
    /*0x0*/ s16 ballAngleLower;
    /*0x2*/ s16 ballAngleUpper;
    /*0x4*/ s16 knockOutAngle; // the way the fielder is thrown
} BodyCheckBallAngles;

extern ChemistryMults chemistryMultipliers;

// Batting. [class of contact] is a HIT_CONTACT_TYPE and [swing] a BAT_CONTACT_TYPE.
extern f32 batPositionOffsets[3];                  // [2]: how far the bat is from boxPosition.x; the others are never read
extern s16 swingRecoveryFrames[VIDEO_RATES][4];                 // {slap, charge} frames before the next swing, then the same for Barrel Batter
extern u8 ballContactArray[2][5][2][2][4];         // [trimmed bat][swing][easy batting][contact size 0 or 100]: bounds for contactTypeThresholds
extern f32 ContactPerfectThresholds[3][3];         // [swing]: {from, to} for a dead-centre hit
extern f32 cursedBallHitPowerMults[3][2];          // [0 perfect, 1 nice, 2 sour]: {pitcher's cursed ball 0, 100}
extern f32 hitPowerStatMultRange[2];               // hit power {0, 100}
extern f32 horizTrajPowerMultipliers[3][5];        // [trajectoryPushPull][opposite field to pull side]
extern HitPowerRange BallHitArray[2][5];           // [swing][contact]
extern HitPowerRange ToyFieldExitVelocityContactArray[4][5];
extern HitPowerRange BobOmbDerbyExitVelocityContactArray[2][5];
extern HitPowerRange BarrelBatterExitVelocityContactArray[2][5];
extern HitPowerRange CaptainStarSwingExitVelocityArray[][5]; // [CAPTAIN_STAR_TYPE - 1][contact]
extern HitPowerRange StarSwingExitVelocityArray[3][5];         // [REGULAR_STAR_SWING - 1][contact]
extern s16 BattingAngleRanges[VIDEO_RATES][3][2][FRAME_COUNT_HIT_WINDOW][2]; // [STICK_SIDEWAYS_INPUT][charge][swing frame]
extern s16 BarrelBatterBattingAngleRanges[VIDEO_RATES][3][2][FRAME_COUNT_HIT_WINDOW][2];
extern s16 ToyFieldBattingAngleRanges[VIDEO_RATES][3][2][FRAME_COUNT_HIT_WINDOW][2];
extern s16 buntHorizontalAngles0OnRight[5][2][2];  // [contact][contact size 0 or 100]
extern s16 buntVerticalAngles[5][2][2][2];         // [contact][contact size 0 or 100][random variant]

extern VecXYZ initialBoxPosition; // boxPosition at the start of every at-bat, before clamping
extern s16 hittableFrameInd[VIDEO_RATES][2][FRAME_COUNT_HIT_WINDOW];
extern BatNearFarReach batContactRange[2];
extern HitFloats g_hitFloats[VIDEO_RATES];
extern HitShorts g_hitShorts[VIDEO_RATES];
extern u8 buntPower[5][2];
extern VecXYZ s_ballCurveData[2];
extern u8 swingTimingFrames[VIDEO_RATES][2][4];                 // {slap, charge}: [1] is the contact frame, which also plays the swing sound
extern s16 CaptainStarSwingBattingVerticalAngleRanges[][5][2]; // [NUM_CAPTAINS]
extern s16 NonCaptainStarSwingBattingVerticalAngleRanges[3][5][2];
extern s16 HitVertTrajRanges[2][5][5][2];
extern s16 bB_launchAngles[2][3];
extern s16 hitTrajOverrideVertAngleRanges[2][2];
extern trajZones bODTrajProbabilities[5];
extern trajZones ToyFieldBattingVerticalAngleRangeProbabilities[3][2][2][5];
extern trajZones BattingVerticalAngleRangeProbabilities[3][2][2][5];
extern trajOptions_s hitTrajOptions[];
extern s16 toyFieldHitVertTraj[2][5][5][2];
extern s16 bODHitVertTraj[5][5][2];

// Ball. [stadium] is a STADIUM_ID.
extern BallBounceConstants ballBounceConstants[VIDEO_RATES][NUM_STADIUMS]; // [stadium]
extern BallBounceConstants toyFieldPadBounceConstants;
extern f32 stadiumWallHitSpeedKept[];             // [stadium]
extern f32 stadiumObjectHitSpeedKept[6];
extern f32 bounceGroundHeights[2];                 // [toy field]
extern f32 defaultBallGravity[VIDEO_RATES];
extern u8 defaultBallAirResistance[VIDEO_RATES];
extern f32 rollStartMaxBounceVelocity[VIDEO_RATES];
extern u8 rollStartMinBounceFrames;
extern u8 stadiumHitAngleCFOffsets[8];             // [stadium]
extern f32 fielderHitRadius_ByWeight[5];
extern f32 lbl_3_data_6124[3];

// Places on the field, in metres from home plate.
extern VecXZ base_MoundCoordinates[5];             // [COVER_LOCATION], home to third, then the mound
extern VecXZ extendedLocationCoordinates[6];
extern VecXZ presetFielderLocations[11];           // [presetLocationToStandAt]
extern VecXZ fielderStartingCoords_bunt[4];
extern VecXZ fielderStartingCoords_holdRunners[4][3];
extern VecXZ fielderStartingCoords_outfield[4];
extern VecXZ dugoutCoordinates[][2];               // [stadium][home team]
extern VecXZ fieldingStartingCoords_regular[NUM_FIELDERS];    // [fielder], pitcher first
extern VecXZ dugoutExitFormationOffsets[9];
extern f32 dugoutExitFormationAngles[][2];        // [stadium][home team]

// Fielding.
extern s16 chemThresholds[4];
extern f32 ballDashSpeedMultiplier;
extern f32 klaptrapSpeedMultiplier;
extern u8 fielderLockout[VIDEO_RATES][2][9];
extern u8 aiLockoutExtraFramesRange[VIDEO_RATES][2];
extern u8 fielderAIThrowDecisionFrames[VIDEO_RATES][2];
extern u8 bobbleChances_ByClass[2][4][6];          // [toy field][CHARACTER_CLASS][situation], percent
extern const ThrowSpeed throwSpeedArray[VIDEO_RATES][22];
extern const u8 throwWindUpFrames[VIDEO_RATES][6];
extern u8 bufferedThrowSmashMaxFrames[VIDEO_RATES];
extern f32 smashStealLaserThrowModifiers[3];
extern u8 badChemistryThrowProb[2];
extern f32 fielderCollisionRadius_ByWeight[];
extern f32 thresholdToBeConsideredCoveringBase_ByWeight[5];
extern WeightFactors modWeightBasedFactors[6];
extern f32 runningCatch_CatchThrowDistances[10];
extern f32 selectionKeepFielderLandingSpotDist;
extern s16 fielderSelectionConsts[VIDEO_RATES][9];
extern BodyCheckBallAngles bodyCheckBallAngles[4]; // [base]
extern f32 bodyCheckKnockbackSpeedAndDecay[2];
extern s16 bodyCheckStatus2Frames[VIDEO_RATES];
extern f32 fielderJumpConsts[VIDEO_RATES][2][4];                // [super jump]{y velocity, gravity, run speed kept, extra air frames}
extern s16 wallBounceAIConsts_ByAILevel[VIDEO_RATES][3][5];
extern const u8 wallReboundStartFrames_ByAILevel[5][VIDEO_RATES];
extern f32 bobbleSlowBallMaxVelocity;
extern s16 bobbleAngleRanges[2][12];
extern f32 slidingCatchMultipliers[VIDEO_RATES][6];
extern s16 slidingCatchFrames[VIDEO_RATES][6];                  // {last frame, first frame, lunge frames}, without and with the ability
extern f32 fielderActionConstants[VIDEO_RATES][DEMO_VALUE(39, 43)];
extern f32 ballEnergyKnockbackBobbleFactors[VIDEO_RATES][11];
extern f32 knockbackFrameMultiplier[5];
extern f32 sprintMaxSpeedBonus;
extern s16 sprintChargeAndTimers[VIDEO_RATES][6];
extern f32 shopItemStatBoosts[12];

// Baserunning.
extern VecXZ baseCoordsForRunning[];
extern VecXZ baseRoundingPathPoints[][13];
extern VecXZ overrun1BPathPoints[];
extern f32 roundingStrengthPerFrame;
extern f32 overrunBaseDistance;
extern f32 dugoutRunSpeed[VIDEO_RATES];
extern s16 dugoutRunFrames[VIDEO_RATES];
extern u8 bodyCheckProbabilities[][5];

// Pitching.
extern f32 pitcherMoundStartPos[2];
extern s16 chargePitchFrames[VIDEO_RATES][3];
extern s16 pitchReleaseFreezeFrames[VIDEO_RATES][2];
extern s16 pitchConstantsArray[VIDEO_RATES][19][7];
extern f32 curveControlFrames_CursedBallMult[VIDEO_RATES][2];
extern f32 strikeZone[6];
extern f32 pitchTargetXRange[2];
extern f32 pitchSpeedScaler[VIDEO_RATES][PITCH_SPEED_SCALER_COUNT];
extern f32 pitchTypeFactors[13];
extern s16 pitcherStaminaChangesAndPenalties[];
extern f32 pitchInDirtBounceFactors[3];
extern u8 pitchTypeByCaptainStarPitch[]; // [NUM_CAPTAINS]
extern u8 bulletBallConstants[VIDEO_RATES][10];
extern f32 eggConstants[8];
extern s16 yoshiBirdoStarPitchRanges[];
extern f32 waluigiStarPitchOffsetAndDistances[3];

extern s16 defaultPitcherStats[6];
extern f32 fielderJoggingSpeeds[VIDEO_RATES][2][22];
extern s16 challenge_baseCoinsAwarded[DEMO_VALUE(17, 16)];
extern E(u8, CHAR_ID) challenge_minigames_opponentCharIDs[0x48];
extern u8 rumbleFramesByStrength[VIDEO_RATES][10];
extern u8 starChanceProb[1];
extern u8 challengeTransitionPortraitIDs[8];
extern MatchEndFile CommonUIFiles_matchEnd[];

#endif // !__GAME_MATCH_SETUP_GAMEPLAY_TABLES_H_
