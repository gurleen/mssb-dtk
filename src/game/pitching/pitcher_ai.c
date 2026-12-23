#include "game/pitching/pitcher_ai.h"
#include "game/challenge/scout_state.h"
#include "game/pitching/pitcher.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/at_bat_results.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/pitching/ai_pitch_type.h"
#include "game/math/game_math.h"
#include "game/batting/batter_ai.h"
#include "game/match_setup/ai_tables.h"
#include "header_rep_data.h"



// Runners on every base, with the batter.
#define RUNNER_MASK_BASES_LOADED 0x1111
// Masks of runners at the start of a play: the batter's bit, plus the runners who started on the bases named.
#define RUNNER_MASK_BATTER_SECOND (RUNNER_BIT_BATTER | RUNNER_BIT_ON_SECOND)
#define RUNNER_MASK_BATTER_SECOND_THIRD (RUNNER_BIT_BATTER | RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD)
#define RUNNER_MASK_BATTER_THIRD (RUNNER_BIT_BATTER | RUNNER_BIT_ON_THIRD)
#define RUNNER_MASK_BATTER_FIRST_SECOND (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND)
#define RUNNER_MASK_BATTER_FIRST_THIRD (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_THIRD)

// How the CPU curves the pitch: unset, straight, a random end point, or a chosen mound zone.
typedef enum _AI_CURVE_TYPE {
    AI_CURVE_UNSET = 0,
    AI_CURVE_STRAIGHT = 1,
    AI_CURVE_RANDOM_END = 2,
    AI_CURVE_TARGET_LOC = 3,
} AI_CURVE_TYPE;

// .text:0x000219A0 size:0x2C mapped:0x80660A34
void resetPitcherPreAB(void) {
    g_AiLogic.nStarPitchesThrownThisAB = 0;
    g_AiLogic.aIMoundLocationX = 0.0f;
    g_AiLogic.aIMoundLocationIndex = 2;
    g_AiLogic.always0_fixedPickoffChanceInd = 0;
}

// .text:0x00021768 size:0x238 mapped:0x806607FC
void pitcherAINewBatter(void) {
    int prob;

    g_AiLogic.pitcherAIPitchDownTheMiddleInd = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING) {
            g_AiLogic.pitcherAIPitchDownTheMiddleInd = 1;
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING) {
            g_AiLogic.pitcherAIPitchDownTheMiddleInd = 1;
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            g_AiLogic.pitcherAIPitchDownTheMiddleInd = 1;
        } else if (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING) {
            g_AiLogic.pitcherAIPitchDownTheMiddleInd = 1;
        }
    }
    if (g_AiLogic.pitcherAIPitchDownTheMiddleInd != 0) {
        g_AiLogic.aiPitchCurveEndingX = 0.0f;
    }
    g_AiLogic.aIDifficultyInverse0Weak = invertAILevels[g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome]];
    if (g_AiLogic.pitcherAIPitchDownTheMiddleInd != 0) {
        g_AiLogic.AIFrameToBeginPitch = pitcherAIPitchStartFrames[PITCHER_AI_START_FRAME_DOWN_THE_MIDDLE][VIDEO_RATE];
    } else {
        g_AiLogic.AIFrameToBeginPitch = RandomInt_Game_Range(pitcherAIPitchStartFrames[PITCHER_AI_START_FRAME_MIN][VIDEO_RATE], pitcherAIPitchStartFrames[PITCHER_AI_START_FRAME_MAX][VIDEO_RATE]);
    }
#if VERSION >= VERSION_JP // in the demos the first pitch of a scout mission doesn't wait longer
    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutMissionID != SCOUT_MISSION_NONE && g_Pitcher.nPitchesThisAB == 0) {
        g_AiLogic.AIFrameToBeginPitch = pitcherAIPitchStartFrames[PITCHER_AI_START_FRAME_MAX][VIDEO_RATE] + 60;
    }
#endif
    if (g_AiLogic.pitcherAIPitchDownTheMiddleInd == 0) {
        g_AiLogic.aIPitcherPickOffInd = 0;
        if (g_RunningLogic.runnersAtStartOfPlayMask != RUNNER_BIT_BATTER && g_RunningLogic.runnersAtStartOfPlayMask != RUNNER_MASK_BASES_LOADED) {
            if (g_AiLogic.always0_fixedPickoffChanceInd != 0) {
                prob = 5;
            } else {
                prob = pickOffProb[g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak];
            }
            if (RandomInt_Game(100) < prob) {
                g_AiLogic.aIPitcherPickOffInd = 1;
            }
        }
    }
    g_AiLogic.aiPitchCurveType = AI_CURVE_UNSET;
    g_AiLogic.aiPitchDirectionInput = 0;
    g_AiLogic.pitchAIDelayCurveStart = 0;
    g_AiLogic.aIPerfectCharge = 0;
}

// .text:0x000215AC size:0x1BC mapped:0x80660640
void pitcherAI_prePitchSetConstants(void) {
    if (g_Pitcher.currentStateFrameCounter == 1) {
        pitcherAISelectMoundLocation();
    }
    movePitcherOnMound();
    if (g_Pitcher.currentStateFrameCounter >= g_AiLogic.AIFrameToBeginPitch && g_Batter.beginningOfABAnimationOccuring == 0) {
        pitcherAISelectPitch();
        pitcherAISetCurve();
        pitcherAITransitionFromPrePitchToWindup(PITCHER_ACTION_STATE_WINDUP);
        g_Stats.snapshotState = 1;
    }
}

// .text:0x000212A0 size:0x30C mapped:0x80660334
void pitcherAISelectPitch(void) {
    int prob;
    BOOL starSituation;

    g_AiLogic.aIPitchType = AI_PITCH_TYPE_NONE;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        return;
    }
    if (g_d_GameSettings.minigamesEnabled == 0 && g_GameLogic.TeamStars[g_GameLogic.teamFielding] != 0) {
        starSituation = FALSE;
        /* Compares the addresses of the two ScoreStruct entries, not their totals. */
        if (g_Scores.Inning >= g_Scores.inningLimit &&
            &g_Scores.scores[g_GameLogic.fieldingTeamIsHome] > &g_Scores.scores[g_GameLogic.battingTeamIsHome] &&
            g_BallsStrikesOuts.outs >= 2) {
            starSituation = TRUE;
        } else if (g_Scores.Inning >= g_Scores.maxNumberOfExtraInnings && g_Scores.halfInning != 0 && g_BallsStrikesOuts.outs >= 2) {
            starSituation = TRUE;
        } else if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_SECOND || g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_SECOND_THIRD || g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BASES_LOADED) {
            starSituation = TRUE;
        }
        if (starSituation) {
            prob = pitcherAIStarPitchProb[g_GameLogic.TeamStars[g_GameLogic.teamFielding] - 1][g_AiLogic.aIDifficultyInverse0Weak];
            if (g_AiLogic.nStarPitchesThrownThisAB != 0) {
                prob += pitcherAIStarPitchProbAdjust[0];
            } else if (g_BallsStrikesOuts.strikes != 0) {
                prob += g_BallsStrikesOuts.strikes * pitcherAIStarPitchProbAdjust[1];
            }
            if (RandomInt_Game(100) < prob) {
                g_AiLogic.aIPitchType = AI_PITCH_TYPE_STAR;
                g_Pitcher.starPitchInd = 1;
                return;
            }
        }
    }
#if VERSION >= VERSION_JP // the demos have one row of odds, whether or not there are runners
    // runnersOnFieldMask has one bit per runner slot still on the field, not one per base.
    if (g_RunningLogic.runnersOnFieldMask == RUNNER_BIT_BATTER || g_RunningLogic.runnersOnFieldMask == 0x1101 || g_RunningLogic.runnersOnFieldMask == RUNNER_MASK_BASES_LOADED || g_RunningLogic.runnersOnFieldMask == 0x1001) {
        prob = chargePitchProb[0][g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak];
    } else {
        prob = chargePitchProb[1][g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak];
    }
#else
    prob = chargePitchProb[0][g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak];
#endif
    if (RandomInt_Game(100) < prob) {
        g_AiLogic.aIPitchType = AI_PITCH_TYPE_CHARGE;
        if (RandomInt_Game(100) < changeUpProb[g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak]) {
            g_AiLogic.aIPitchType = AI_PITCH_TYPE_CHANGE_UP;
            g_Pitcher.TypeOfPitch = PITCH_TYPE_CHANGE_UP;
        } else {
            prob = perfectPitchProb[g_BallsStrikesOuts.strikes][g_AiLogic.aIDifficultyInverse0Weak];
            if (RandomInt_Game(100) < prob) {
                g_AiLogic.aIPerfectCharge = 1;
            }
        }
    }
}

// .text:0x00020FB0 size:0x2F0 mapped:0x80660044
void pitcherAISetCurve(void) {
    int tries;
    int loc;
    int skip;
    int base;
    int prob;
    int i;

    if (g_AiLogic.aiPitchCurveType == AI_CURVE_UNSET) {
        g_AiLogic.aiPitchCurveType = AI_CURVE_TARGET_LOC;
        if (g_AiLogic.pitcherAIPitchDownTheMiddleInd != 0) {
            g_AiLogic.aiPitchCurveType = AI_CURVE_STRAIGHT;
        }
    }
    if (g_AiLogic.aiPitchCurveType == AI_CURVE_STRAIGHT) {
        g_AiLogic.aiPitchCurveEndingX = 0.0f;
    } else if (g_AiLogic.aiPitchCurveType == AI_CURVE_RANDOM_END) {
        // Nothing sets AI_CURVE_RANDOM_END, so this branch never runs.
        g_AiLogic.aiPitchCurveEndingX = 0.01f * RandomInt_Game_Range(-10, 10);
    } else if (g_AiLogic.aiPitchCurveType == AI_CURVE_TARGET_LOC) {
        tries = 0;
        if (RandomInt_Game(100) < aiPitchWeakCurveProbabilities[g_AiLogic.aIDifficultyInverse0Weak]) {
            for (;;) {
                loc = g_AiLogic.aIMoundLocationIndex + RandomInt_Game(3);
                if (g_AiLogic.aIPitchDesiredEndingLocIndex != loc || tries >= 2) {
                    break;
                }
                tries++;
            }
        } else {
            for (;;) {
                skip = RandomInt_Game(4);
                base = g_AiLogic.aIMoundLocationIndex;
                for (i = 0; i < ARRAY_COUNT(aIPitchCurveEndingXConstants); i++) {
                    if (i != base && i != base + 1 && i != base + 2) {
                        if (skip == 0) {
                            break;
                        }
                        skip--;
                    }
                }
                loc = i;
                if (g_AiLogic.aIPitchDesiredEndingLocIndex != loc || tries >= 2) {
                    break;
                }
                tries++;
            }
        }
        g_AiLogic.aIPitchDesiredEndingLocIndex = loc;
        g_AiLogic.aiPitchCurveEndingX = aIPitchCurveEndingXConstants[loc];
    }
    g_AiLogic.pitchAIDelayCurveStart = 0;
    prob = pitchAIDelayPitchStartProbabilities[g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak];
    if (prob < RandomInt_Game(100)) {
        g_AiLogic.pitchAIDelayCurveStart = 1;
    }
}

// .text:0x00020EEC size:0xC4 mapped:0x8065FF80
void pitcherAISelectMoundLocation(void) {
    int idx;
    f32 step;

    if (g_AiLogic.pitcherAIPitchDownTheMiddleInd != 0) {
        g_AiLogic.aIMoundLocationX = 0.0f;
        return;
    }
    idx = RandomIndexFromWeights(aIMoundLocationProbabilities[g_Pitcher.charClass], ARRAY_COUNT(aIMoundLocationProbabilities[0]));
    if (idx != 5) {
        g_AiLogic.aIMoundLocationIndex = idx;
        step = pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MAX_X] - pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MIN_X];
        step /= 5.0f;
        g_AiLogic.aIMoundLocationX = step * idx + pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MIN_X];
    }
}

// .text:0x00020E50 size:0x9C mapped:0x8065FEE4
void movePitcherOnMound(void) {
    f32 diff;

    if (g_Pitcher.currentStateFrameCounter < 30) {
        return;
    }
    if (g_AiLogic.aIMoundLocationX == g_Pitcher.pitcher.x) {
        return;
    }
    diff = g_AiLogic.aIMoundLocationX - g_Pitcher.pitcher.x;
    if (diff > 0.0f) {
        if (diff <= pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_STEP]) {
            g_Pitcher.pitcher.x = g_AiLogic.aIMoundLocationX;
        } else {
            g_Pitcher.pitcher.x += pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_STEP];
        }
    } else {
        if (diff >= -pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_STEP]) {
            g_Pitcher.pitcher.x = g_AiLogic.aIMoundLocationX;
        } else {
            g_Pitcher.pitcher.x -= pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_STEP];
        }
    }
}

// .text:0x00020CEC size:0x164 mapped:0x8065FD80
int aiPitchCurveDirection(f32 curve) {
    int frame;
    int remaining;
    f32 diff;
    f32 reach;

    frame = g_Ball.pitchHangtimeCounter;
    if (frame <= 1) {
        return 0;
    }
    if (0.0f == curve) {
        return 0;
    }
    diff = g_AiLogic.aiPitchCurveEndingX - g_Pitcher.pitchXAtBatterWithCurve;
    if (g_AiLogic.pitchAIDelayCurveStart != 0) {
        remaining = g_Pitcher.frameWhenUnhittable - frame;
        if (remaining <= 0) {
            return 0;
        }
        reach = curve * ((remaining / 2) * remaining);
        if (diff < 0.0f) {
            if (-diff < reach) {
                return 0;
            }
        } else if (diff < reach) {
            return 0;
        }
        g_AiLogic.pitchAIDelayCurveStart = 0;
    }
    if (diff > 0.03f) {
        if (g_AiLogic.aiPitchDirectionInput == -1) {
            return 0;
        }
        g_AiLogic.aiPitchDirectionInput = 1;
        return 1;
    } else if (diff < -0.03f) {
        if (g_AiLogic.aiPitchDirectionInput == 1) {
            return 0;
        }
        g_AiLogic.aiPitchDirectionInput = -1;
        return -1;
    }
    return 0;
}

// .text:0x00020C34 size:0xB8 mapped:0x8065FCC8
void pitcherAIDecidePickoff(void) {
    int prob;

    if (g_AiLogic.pitcherAIPitchDownTheMiddleInd == 0) {
        g_AiLogic.aIPitcherPickOffInd = FALSE;
        if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_BIT_BATTER || g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BASES_LOADED) {
            return;
        }
        if (g_AiLogic.always0_fixedPickoffChanceInd != 0) {
            prob = 5;
        } else {
            prob = pickOffProb[g_Pitcher.charClass][g_AiLogic.aIDifficultyInverse0Weak];
        }
        if (RandomInt_Game(100) < prob) {
            g_AiLogic.aIPitcherPickOffInd = TRUE;
        }
    }
}

// .text:0x00020B30 size:0x104 mapped:0x8065FBC4
int aIPickoff(void) {
    if (g_AiLogic.aIPitcherPickOffInd == 0) {
        return FALSE;
    }
    if (g_Pitcher.currentStateFrameCounter > g_AiLogic.AIFrameToBeginPitch - 10) {
        if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_FIRST_THIRD) {
            if (RandomInt_Game(3) == 0) {
                g_Pitcher.pickOffLoc = BASE_THIRD;
            } else {
                g_Pitcher.pickOffLoc = BASE_FIRST;
            }
        } else if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_SECOND_THIRD) {
            g_Pitcher.pickOffLoc = BASE_THIRD;
        } else if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_FIRST_SECOND) {
            g_Pitcher.pickOffLoc = BASE_SECOND;
        } else if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_THIRD) {
            g_Pitcher.pickOffLoc = BASE_THIRD;
        } else if (g_RunningLogic.runnersAtStartOfPlayMask == RUNNER_MASK_BATTER_SECOND) {
            g_Pitcher.pickOffLoc = BASE_SECOND;
        } else {
            g_Pitcher.pickOffLoc = BASE_FIRST;
        }
        return TRUE;
    }
    return FALSE;
}
