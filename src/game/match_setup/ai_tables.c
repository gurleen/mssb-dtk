// AI probability tables and constants (.data 0x1880-0x1D28): pitcher AI first
// (invertAILevels .. pitcherAIPitchStartFrames), then batter AI, aiDashProbabilities
// (ai_defaults), fielder AI, runner and batter-steal tables. Every user
// (batter_ai, pitcher_ai, fielder, fielder_ai, runner, ai_defaults) reaches
// these by symbol, with no pooled base, and the pitcher tables precede the
// batter tables although batter_ai links first, so this is a standalone
// data-only TU rather than any code unit's own .data.
// game/batting/batter_ai.h says what the batter tables are indexed by.
#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "game/math/vec_math.h"
#include "game/baserunning/runner_tables.h"
#include "main/system/video_rate.h"

u8 invertAILevels[8] = {3, 2, 1, 0, 0, 0, 0, 0};

// [runners on base or not][character class][difficulty]
u8 chargePitchProb[DEMO_VALUE(1, 2)][4][4] = {
    {
        {10, 35, 50, 60},
        {15, 40, 60, 70},
        {10, 30, 45, 55},
        {5, 20, 40, 50},
    },
#if VERSION >= VERSION_JP // the demos have one set, for both cases
    {
        {10, 35, 50, 60},
        {15, 40, 60, 70},
        {10, 30, 45, 55},
        {5, 20, 40, 50},
    },
#endif
};

u8 perfectPitchProb[3][4] = {
    {5, 10, 15, 30},
    {10, 15, 20, 50},
    {15, 20, 40, 60},
};

u8 changeUpProb[4][4] = {
    {0, 5, 10, 15},
    {0, 5, 5, 15},
    {0, 5, 10, 10},
    {0, 10, 20, 40},
};

u8 pitcherAIStarPitchProb[5][4] = {
    {0, 15, 20, 25},
    {0, 15, 25, 25},
    {0, 20, 30, 35},
    {0, 25, 35, 40},
    {0, 35, 40, 45},
};

u8 pitcherAIStarPitchProbAdjust[4] = {236, 10, 0, 0};

u8 aiPitchWeakCurveProbabilities[4] = {36, 25, 10, 5};

u8 pitchAIDelayPitchStartProbabilities[4][4] = {
    {50, 60, 70, 70},
    {30, 30, 35, 40},
    {50, 50, 55, 60},
    {60, 70, 80, 90},
};

f32 aIPitchCurveEndingXConstants[7] = {-0.65f, -0.5f, -0.25f, 0.0f, 0.25f, 0.5f, 0.65f};

u8 aIMoundLocationProbabilities[4][6] = {
    {15, 20, 30, 20, 15, 10},
    {30, 0, 40, 0, 30, 20},
    {20, 20, 20, 20, 20, 2},
    {25, 20, 10, 20, 25, 8},
};

u8 pickOffProb[4][4] = {
    {0, 3, 5, 4},
    {0, 3, 3, 3},
    {0, 3, 4, 6},
    {0, 3, 8, 10},
};

s16 pitcherAIPitchStartFrames[3][VIDEO_RATES] = {
    { BOTH_RATES(60, 50) },
    { BOTH_RATES(75, 63) },
    { BOTH_RATES(90, 75) },
};

u8 batterAIInvertLevels[8] = {3, 2, 1, 0, 0, 0, 0, 0};

u8 batterAIStarStratProb[3][4][6] = {
    {
        {0, 0, 0, 0, 0, 0},
        {0, 70, 85, 75, 65, 75},
        {0, 70, 85, 75, 65, 75},
        {0, 70, 85, 75, 65, 75},
    },
    {
        {0, 0, 0, 0, 0, 0},
        {0, 50, 60, 65, 75, 75},
        {0, 50, 60, 65, 75, 70},
        {0, 40, 50, 55, 75, 75},
    },
    {
        {0, 0, 0, 0, 0, 0},
        {0, 10, 20, 20, 10, 10},
        {0, 15, 25, 25, 15, 15},
        {0, 10, 20, 20, 10, 20},
    },
};

u8 batterAIStarStratSwingProb[4][5][2] = {
    {
        {0, 0},
        {0, 0},
        {0, 0},
        {0, 0},
        {0, 0},
    },
    {
        {10, 20},
        {20, 30},
        {50, 10},
        {80, 20},
        {50, 50},
    },
    {
        {20, 20},
        {30, 20},
        {60, 20},
        {90, 10},
        {50, 50},
    },
    {
        {20, 10},
        {20, 10},
        {50, 20},
        {90, 10},
        {50, 50},
    },
};

u8 batterAIChargeSwingProb[4][4] = {
    {50, 50, 50, 50},
    {80, 80, 80, 80},
    {30, 30, 30, 30},
    {10, 10, 10, 10},
};

u8 batterAIChargeTimingConsts[8] = {DEMO_VALUE(80, 90), DEMO_VALUE(60, 70), DEMO_VALUE(40, 50), DEMO_VALUE(50, 30), 10, 0, 0, 0};

f32 batterAIPitchXZoneBounds[4] = {-0.55f, -0.15f, 0.15f, 0.55f};

f32 batterAIBoxXRangeByZone[5][2] = {
    {-0.45f, -0.4f},
    {-0.25f, -0.2f},
    {-0.05f, 0.05f},
    {0.2f, 0.25f},
    {0.4f, 0.45f},
};

f32 batterAIBoxFidgetConsts[2] = {0.4f, 0.15f};

f32 batterAIBoxMoveConsts[2] = {0.03f, 0.02f};

u8 batterAIStartingBoxSpotWeights[4][3] = {
    {0, 100, 0},
    {80, 20, 0},
    {33, 33, 33},
    {33, 34, 33},
};

u8 batterAIStayInPlaceProb[4] = {80, 50, 30, 10};

u8 batterAIGuessLastPitchZoneProb[4] = {80, 50, 60, 70};

u8 batterAIGuessPitchZoneWeights[4][5] = {
    {0, 30, 40, 30, 0},
    {0, 60, 30, 10, 0},
    {0, 25, 50, 25, 0},
    {0, 33, 34, 33, 0},
};

u8 batterAIStartTrackingWindupFrames[VIDEO_RATES][4] = {
    {30, 18, 9, 6},
#if VERSION >= VERSION_EU // 50 Hz
    {24, 15, 8, 5},
#endif
};

u8 batterAIReadPitchProb[6][4] = {
    {60, 70, 75, 80},
    {55, 65, 70, 75},
    {50, 60, 65, 70},
    {70, 80, 85, 90},
    {85, 90, 95, 99},
    {55, 65, 75, 80},
};

u8 batterAIMisreadPitchProb[3][4][4] = {
    {
        {75, 55, 45, 30},
        {95, 75, 45, 40},
        {80, 60, 40, 35},
        {70, 55, 35, 20},
    },
    {
        {55, 40, 25, 15},
        {60, 45, 30, 20},
        {60, 45, 30, 20},
        {50, 35, 20, 10},
    },
    {
        {25, 20, 15, 10},
        {30, 25, 20, 15},
        {35, 30, 25, 20},
        {20, 15, 10, 5},
    },
};

f32 batterAIMisreadOffsetRange[4][2] = {
    {DEMO_VALUE(0.32f, 0.33f), DEMO_VALUE(0.4f, 0.41f)},
    {DEMO_VALUE(0.22f, 0.23f), DEMO_VALUE(0.27f, 0.28f)},
    {DEMO_VALUE(0.14f, 0.16f), DEMO_VALUE(0.19f, 0.21f)},
    {DEMO_VALUE(0.1f, 0.11f), DEMO_VALUE(0.14f, 0.15f)},
};

f32 batterAIPrincessPitchMaxOffset = 0.3f;

u8 batterAIGuessLastPitchTypeProb[4] = {40, 30, 20, 5};

u8 batterAIGuessPitchTypeWeights[4][3] = {
    {40, 40, 20},
    {30, 50, 20},
    {50, 30, 20},
    {50, 30, 20},
};

u8 batterAIWrongGuessRecoverProb[2][4][4] = {
    {
        {25, 40, 65, 70},
        {15, 35, 55, 60},
        {15, 40, 55, 60},
        {55, 50, 75, 80},
    },
    {
        {25, 40, 65, 70},
        {15, 35, 55, 60},
        {15, 40, 55, 60},
        {55, 50, 75, 80},
    },
};

u8 batterAIConsiderSwingProb[4][4] = {
    {80, 75, 70, 70},
    {80, 85, 90, 95},
    {80, 60, 40, 30},
    {75, 80, 85, 90},
};

u8 batterAISwingProbByZone[6][4][4] = {
    {
        {65, 70, 75, 80},
        {75, 80, 85, 90},
        {90, 90, 90, 90},
        {70, 75, 80, 85},
    },
    {
        {80, 90, 90, 90},
        {70, 70, 70, 70},
        {70, 70, 70, 70},
        {80, 90, 90, 90},
    },
    {
        {12, 10, 8, 4},
        {20, 18, 15, 10},
        {18, 15, 12, 8},
        {10, 8, 5, 2},
    },
    {
        {100, 100, 100, 100},
        {100, 100, 100, 100},
        {100, 100, 100, 100},
        {100, 100, 100, 100},
    },
    {
        {80, 85, 80, 85},
        {80, 85, 80, 85},
        {80, 85, 80, 85},
        {80, 85, 80, 85},
    },
    {
        {5, 3, 1, 0},
        {5, 3, 1, 0},
        {5, 3, 1, 0},
        {5, 3, 1, 0},
    },
};

u8 batterAISwingProbBonus[4] = {10, 10, 0, 0};

u8 batterAISwingTimingWeights[4][2][9] = {
    {
        {
            0, 0, 25, 25, 10, 10, 10, 20,
            0,
        },
        {
            0, 0, 30, 23, 5, 22, 20, 0,
            0,
        },
    },
    {
        {
            0, 0, 20, 25, 15, 10, 10, 20,
            0,
        },
        {
            0, 0, 25, 23, 10, 22, 20, 0,
            0,
        },
    },
    {
        {
            0, 0, 15, 25, 20, 15, 10, 15,
            0,
        },
        {
            0, 0, 20, 26, 10, 24, 20, 0,
            0,
        },
    },
    {
        {
            0, 0, 15, 25, 20, 15, 10, 15,
            0,
        },
        {
            0, 0, 15, 26, 15, 24, 20, 0,
            0,
        },
    },
};

u8 batterAITimingSlipProb[4][4] = {
    {DEMO_VALUE(60, 70), DEMO_VALUE(35, 55), DEMO_VALUE(20, 40), DEMO_VALUE(15, 20)},
    {DEMO_VALUE(60, 70), DEMO_VALUE(40, 60), DEMO_VALUE(25, 40), DEMO_VALUE(20, 25)},
    {DEMO_VALUE(60, 70), DEMO_VALUE(40, 60), DEMO_VALUE(25, 40), DEMO_VALUE(20, 25)},
    {DEMO_VALUE(50, 60), DEMO_VALUE(30, 50), DEMO_VALUE(15, 30), DEMO_VALUE(10, 20)},
};

u8 batterAITimingSlipFrames[VIDEO_RATES][4] = {
    {253, 254, 1, 1},
#if VERSION >= VERSION_EU // 50 Hz
    {253, 254, 1, 1},
#endif
};

s8 batterAIFooledTimingRange[VIDEO_RATES][2][4][2] = {
    {
        {
            {DEMO_VALUE(-7, -9), DEMO_VALUE(-5, -7)},
            {DEMO_VALUE(-6, -8), DEMO_VALUE(-4, -6)},
            {DEMO_VALUE(-5, -7), DEMO_VALUE(-3, -5)},
            {DEMO_VALUE(-4, -6), DEMO_VALUE(-2, -4)},
        },
        {
            {DEMO_VALUE(5, 7), DEMO_VALUE(7, 9)},
            {DEMO_VALUE(4, 6), DEMO_VALUE(6, 8)},
            {DEMO_VALUE(3, 5), DEMO_VALUE(5, 7)},
            {DEMO_VALUE(2, 4), DEMO_VALUE(4, 6)},
        },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        {
            {-8, -6},
            {-7, -5},
            {-6, -4},
            {-5, -3},
        },
        {
            {6, 8},
            {5, 7},
            {4, 6},
            {3, 5},
        },
    },
#endif
};

s8 batterAIPrincessPitchTimingRange[VIDEO_RATES][4][2] = {
    {
        {-15, 10},
        {-13, 9},
        {-10, 8},
        {-8, 7},
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        {-13, 8},
        {-11, 7},
        {-8, 6},
        {-7, 5},
    },
#endif
};

s8 batterAIFireballPitchTimingRange[VIDEO_RATES][4][2] = {
    {
        {-1, 15},
        {0, 12},
        {1, 9},
        {3, 6},
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        {-1, 13},
        {0, 10},
        {1, 8},
        {3, 7},
    },
#endif
};

s8 batterAIEggPitchTimingRange[VIDEO_RATES][4][2] = {
    {
        {-15, 10},
        {-13, 9},
        {-10, 8},
        {-5, 5},
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        {-13, 8},
        {-11, 8},
        {-8, 7},
        {-4, 4},
    },
#endif
};

u8 batterAIIgnoreBulletLoopProb[4] = {75, 60, 40, 30};

u8 batterAILeftRightWeights[4][3] = {
    {25, 50, 25},
    {70, 25, 5},
    {33, 34, 33},
    {10, 20, 70},
};

u8 batterAIUpDownWeights[4][3] = {
    {25, 50, 25},
    {60, 20, 20},
    {30, 40, 30},
    {15, 15, 70},
};

u8 batterAIUpDownWeightsRunnerOnThird[2][4][3] = {
    {
        {0, 0, 0},
        {70, 10, 20},
        {60, 10, 30},
        {45, 10, 45},
    },
    {
        {0, 0, 0},
        {10, 30, 60},
        {10, 20, 70},
        {0, 20, 80},
    },
};

u8 batterAIDecisionFrameRange[VIDEO_RATES][2][2] = {
    {
        {8, 17},
        {8, 13},
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        {7, 14},
        {7, 11},
    },
#endif
};

u8 batterAIPitchReadFrameRange[VIDEO_RATES][2] = {
    {10, 16},
#if VERSION >= VERSION_EU // 50 Hz
    {8, 13},
#endif
};

u8 batterAIBuntProb[8][4] = {
    {0, 10, 15, 20},
    {0, 0, 0, 0},
    {10, 20, 20, 25},
    {5, 10, 20, 25},
    {5, 3, 1, 0},
    {0, 40, 25, 15},
    {0, 0, 30, 20},
    {10, 0, 0, 0},
};

u8 aiDashProbabilities[8] = {90, 60, 20, 0, 0, 0, 0, 0};

u8 fielderAINormalThrowProb[4] = {90, 20, 0, 0};

s16 fielderReactionFrameOffsets[2] = {-3, EU_VALUE(-3, 0)};

s16 fielderAIThrowFramesMargin[VIDEO_RATES] = {
    3,
#if VERSION >= VERSION_EU // 50 Hz
    3,
#endif
};

f32 toyFieldCpuWanderPushDist[4] = {1e+01f, 2e+01f, 3.0f, 5.0f};

s16 toyFieldCpuWanderDurationRange[VIDEO_RATES][2] = {
    {30, 45},
#if VERSION >= VERSION_EU // 50 Hz
    {25, 38},
#endif
};

AiMashConsts aiMashConsts[VIDEO_RATES][5] = {
    {
        { 30, 60, 4, 90 },
        { 45, 40, 5, 80 },
        { 60, 30, 6, 60 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
    },
#if VERSION >= VERSION_EU // 50 Hz
    {
        { 25, 60, 3, 90 },
        { 38, 40, 4, 80 },
        { 50, 30, 5, 60 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
    },
#endif
};

s16 runnerAIDropGradeAdjust[4] = {-15, 0, 15, 0};

s16 runnerAIThrowFramesAdjust[4] = {-20, 0, 20, 0};

u8 batterAIPerfectStealProb[8] = {50, 40, 20, 0, 0, 0, 0, 0};

u8 batterAIStealProb[2][5][3][4] = {
    {
        {
            {10, 0, 20, 10},
            {10, 0, 20, 10},
            {10, 0, 20, 10},
        },
        {
            {10, 0, 20, 10},
            {10, 0, 20, 10},
            {10, 0, 20, 10},
        },
        {
            {5, 0, 10, 5},
            {5, 0, 10, 5},
            {5, 0, 10, 5},
        },
        {
            {0, 0, 0, 0},
            {0, 0, 0, 0},
            {0, 0, 0, 0},
        },
        {
            {0, 0, 0, 0},
            {0, 0, 0, 0},
            {0, 0, 0, 0},
        },
    },
    {
        {
            {DEMO_VALUE(3, 1), 0, DEMO_VALUE(10, 2), DEMO_VALUE(5, 1)},
            {DEMO_VALUE(3, 1), 0, DEMO_VALUE(10, 2), DEMO_VALUE(5, 1)},
            {DEMO_VALUE(3, 1), 0, DEMO_VALUE(10, 2), DEMO_VALUE(5, 1)},
        },
        {
            {DEMO_VALUE(2, 1), 0, DEMO_VALUE(10, 2), DEMO_VALUE(4, 1)},
            {DEMO_VALUE(2, 1), 0, DEMO_VALUE(10, 2), DEMO_VALUE(4, 1)},
            {DEMO_VALUE(2, 1), 0, DEMO_VALUE(10, 2), DEMO_VALUE(4, 1)},
        },
        {
            {DEMO_VALUE(1, 0), 0, DEMO_VALUE(5, 1), DEMO_VALUE(3, 0)},
            {DEMO_VALUE(1, 0), 0, DEMO_VALUE(5, 1), DEMO_VALUE(3, 0)},
            {DEMO_VALUE(1, 0), 0, DEMO_VALUE(5, 1), DEMO_VALUE(3, 0)},
        },
        {
            {0, 0, 0, 0},
            {0, 0, 0, 0},
            {0, 0, 0, 0},
        },
        {
            {0, 0, 0, 0},
            {0, 0, 0, 0},
            {0, 0, 0, 0},
        },
    },
};

f32 batterAIBatterClassMultOnStealing[6] = {0.8f, 0.5f, 1.2f, 1.2f, 0.0f, 0.1f};
