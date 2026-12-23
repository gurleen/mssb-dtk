
#include "game/batting/batter_ai.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/at_bat_results.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/ai_types.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/match_setup/inning_phase.h"
#include "game/math/game_math.h"
#define REP_HEADER_DATA_FN getRepHeaderData_batter_ai
#include "header_rep_data.h"
#include "game/frame_counts.h"
#include "main/system/video_rate.h"
#include "game/stadium/sta_c6.h"
#include "game/practice/fielding_practice.h"

// Row of batterAIReadPitchProb for a garlic star pitch, and for a pitch down the middle.
#define READ_PITCH_ROW_GARLIC 5
#define READ_PITCH_ROW_DOWN_MIDDLE 4
// Row of batterAIMisreadPitchProb: a new mound spot, the same mound spot, or down the middle.
#define MISREAD_ROW_NEW_SPOT 0
#define MISREAD_ROW_SAME_SPOT 1
#define MISREAD_ROW_DOWN_MIDDLE 2
// batterAIBoxMoveConsts is {top speed, acceleration}.
#define BOX_MOVE_TOP_SPEED 0
#define BOX_MOVE_ACCEL 1
// Entries of batterAIBatterClassMultOnStealing after the four class entries.
#define BATTER_STEAL_MULT_THREE_BALLS 4
#define BATTER_STEAL_MULT_PER_SPEED 5


// Bunt with a runner on first, and maybe second, in a close game with fewer than two outs.
static inline void rollBuntIntent(void) {
    g_AiLogic.batterAIBuntRollPending = FALSE;
    g_AiLogic.batterAIBuntInd = FALSE;
    if (g_Scores.scoreDifference <= 2 && g_Scores.inningPhase >= INNING_PHASE_MIDDLE && g_BallsStrikesOuts.outs <= 1 &&
        (g_RunningLogic.runnersAtStartOfPlayMask == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST) ||
         g_RunningLogic.runnersAtStartOfPlayMask == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND))) {
        if (RandomInt_Game(100) < batterAIBuntProb[g_Batter.characterClass][g_AiLogic.aIBatterDifficulty]) {
            g_AiLogic.batterAIBuntInd = TRUE;
        }
    }
}

static inline int getPitchZone(void) {
    int zone;

    for (zone = 0; zone < PITCH_ZONE_COUNT - 1; zone++) {
        if (g_Pitcher.pitchXAtBatterNoCurve < batterAIPitchXZoneBounds[zone]) {
            break;
        }
    }
    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        zone = PITCH_ZONE_COUNT - 1 - zone; // count from the batter's side
    }
    return zone;
}

// .text:0x00020AE0 size:0x50 mapped:0x8065FB74
void resetBatterAIBoxPosition(void) {
    int i;

    for (i = 0; i < 2; i++) {
        g_AiLogic._10[i][0] = FRAMES(30);
        g_AiLogic._10[i][1] = FRAMES(40);
        g_AiLogic.batterAIDesiredXPosInBox = 0.0f;
        g_AiLogic.batterAIDesiredZPosInBox = initialBoxPosition.z;
    }
}

// .text:0x00020AB0 size:0x30 mapped:0x8065FB44
void resetLastPitchData(void) {
    g_AiLogic.lastPitchFramesUntilPitchGetsToBatter = 0;
    g_AiLogic.lastPitchType = PITCH_TYPE_NONE;
    g_AiLogic.aiUsedStarSwingInd[0] = 0;
    g_AiLogic.aiUsedStarSwingInd[1] = 0;
    g_AiLogic.lastPitchBallLocZone = PITCH_ZONE_NONE;
    g_AiLogic.lastPitchMoundZone = PITCH_ZONE_NONE;
    g_AiLogic.batterAIStealIndicator = FALSE;
}

// .text:0x00020A60 size:0x50 mapped:0x8065FAF4
void resetBatterPreAB(void) {
    g_AiLogic.boxHorizontalPoint = g_Batter.boxPosition.x;
    g_AiLogic.boxVerticalPoint = g_Batter.boxPosition.z;
    g_AiLogic.batterAIDesiredZPosInBox = initialBoxPosition.z;
    g_AiLogic.batterAIABStrat = -1;
    g_AiLogic.nStarSwingsThisAB = 0;
    g_AiLogic.batterAIBuntRollPending = TRUE;
    g_AiLogic.batterAIBuntInd = FALSE;
}

// .text:0x00020224 size:0x83C mapped:0x8065F2B8
// Makes the CPU batter's random choices for the next pitch: swing type, bunt, steal, where to stand
// and which pitch to expect.
void batterAIPlanNextPitch(void) {
    int situation;
    int roll;
    int pitchCount;
    int bunting;
    int frameSpan;
    u32 difficulty;
    int runner;
    f32 chance;
    if (g_Batter.aiControlledInd != 0) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.selectedPracticeType != PRACTICE_TYPE_FREEPLAY) {
            g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch = BATTER_AI_SWING_SLAP;
            g_AiLogic.batterAIStartingBoxSpot = 1;
            g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_STAY;
        } else {
            g_AiLogic.aIBatterDifficulty = batterAIInvertLevels[g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome]];
            g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch = BATTER_AI_SWING_SLAP;
            if (!g_d_GameSettings.minigamesEnabled && g_GameLogic.freeFieldingPracticeInd == 0) {
                if (g_AiLogic.batterAIABStrat < 0) {
                    g_AiLogic.batterAIABStrat = 0;
                    if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] != 0) {
                        situation = -1;
                        // inningPhase grows from 1 to 5 as the game goes on.
                        if (g_Scores.Inning >= g_Scores.inningLimit && g_BallsStrikesOuts.outs == 2 && g_Scores.scoreDifference != 0) {
                            situation = 0;
                        } else if ((g_RunningLogic.runnersOnFieldMask & RUNNER_BIT_ON_THIRD) || g_RunningLogic.nOffensivePlayersOnField >= 3) {
                            situation = 1;
                        } else if (g_Scores.inningPhase >= INNING_PHASE_MIDDLE && g_Scores.scoreDifference <= 1 &&
                                   g_AiLogic.aiUsedStarSwingInd[g_GameLogic.battingTeamIsHome] == 0) {
                            situation = 2;
                        }
                        if (situation >= 0 &&
                            RandomInt_Game(100) < batterAIStarStratProb[situation][g_AiLogic.aIBatterDifficulty][g_GameLogic.TeamStars[g_GameLogic.teamBatting]]) {
                            g_AiLogic.batterAIABStrat = 1;
                        }
                    }
                }
                if (g_AiLogic.batterAIABStrat != 0) {
                    roll = RandomInt_Game(100);
                    if (g_Pitcher.nPitchesThisAB == 0) {
                        pitchCount = 0;
                    } else if (g_Pitcher.nPitchesThisAB >= 6) {
                        pitchCount = 4;
                    } else if (g_BallsStrikesOuts.strikes == 0) {
                        pitchCount = 1;
                    } else if (g_BallsStrikesOuts.strikes == 1) {
                        pitchCount = 2;
                    } else {
                        pitchCount = 3;
                    }
                    if (roll < batterAIStarStratSwingProb[g_AiLogic.aIBatterDifficulty][pitchCount][0]) {
                        g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch = BATTER_AI_SWING_STAR;
                    } else if (roll - batterAIStarStratSwingProb[g_AiLogic.aIBatterDifficulty][pitchCount][0] < batterAIStarStratSwingProb[g_AiLogic.aIBatterDifficulty][pitchCount][1]) {
                        g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch = BATTER_AI_SWING_SLAP;
                    } else {
                        g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch = BATTER_AI_SWING_TAKE;
                    }
                }
            }
            if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_STAR) {
                g_Batter.isStarSwing = TRUE;
            } else {
                g_Batter.isStarSwing = FALSE;
            }
            if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_SLAP) {
                g_AiLogic.batterAIUseLastPitchTimingInd = FALSE;
                if (RandomInt_Game(100) < batterAIChargeSwingProb[g_Batter.characterClass][g_AiLogic.aIBatterDifficulty]) {
                    g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch = BATTER_AI_SWING_CHARGE;
                    if (g_AiLogic.lastPitchFramesUntilPitchGetsToBatter != 0 &&
                        RandomInt_Game(100) < batterAIChargeTimingConsts[g_AiLogic.aIBatterDifficulty]) {
                        g_AiLogic.batterAIUseLastPitchTimingInd = TRUE;
                    }
                }
            }
            if (g_AiLogic.batterAIBuntRollPending != FALSE) {
                rollBuntIntent();
            }
            g_AiLogic.batterAIStealIndicator = FALSE;
            roll = RandomInt_Game(100);
            difficulty = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome];
            if (roll < batterAIPerfectStealProb[difficulty]) {
                g_AiLogic.batterAIStealingStartFrame = perfectStealWindowFrames[VIDEO_RATE][2] - 1;
            } else {
                g_AiLogic.batterAIStealingStartFrame = perfectStealWindowFrames[VIDEO_RATE][3] - 1;
            }
            pitchCount = g_Pitcher.nPitchesThisAB;
            if (pitchCount > 2) {
                pitchCount = 2;
            }
            // The same steps as batterAIRollSteal
            do {
                if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_SECOND) {
                    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) {
                        break;
                    }
                    chance = batterAIStealProb[1][difficulty][pitchCount][g_Runners[2].characterClass];
                    runner = 2;
                } else if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_FIRST) {
                    chance = batterAIStealProb[1][difficulty][pitchCount][g_Runners[1].characterClass];
                    runner = 1;
                } else {
                    break;
                }
                chance *= batterAIBatterClassMultOnStealing[g_Batter.characterClass];
                if (g_BallsStrikesOuts.balls == 3) {
                    chance *= batterAIBatterClassMultOnStealing[BATTER_STEAL_MULT_THREE_BALLS];
                }
                if (g_Runners[runner].speed >= 50) {
                    chance *= batterAIBatterClassMultOnStealing[BATTER_STEAL_MULT_PER_SPEED] * (f32)((g_Runners[runner].speed - 50) / 10) + 1.0f;
                }
                if (RandomInt_Game(100) < (int)chance) {
                    g_AiLogic.batterAIStealIndicator = TRUE;
                }
            } while (0);
            bunting = 0;
            if (g_AiLogic.batterAIBuntInd == TRUE) {
                bunting = 1;
            }
            frameSpan = batterAIDecisionFrameRange[VIDEO_RATE][bunting][1] - batterAIDecisionFrameRange[VIDEO_RATE][bunting][0];
            g_AiLogic.batterAIDecisionFrame = (int)((f32)frameSpan * g_AiLogic.aIDifficultyMultiplierArray[g_GameLogic.battingTeamIsHome]) + batterAIDecisionFrameRange[VIDEO_RATE][bunting][0];
            chance = batterAIPitchReadFrameRange[VIDEO_RATE][1] - batterAIPitchReadFrameRange[VIDEO_RATE][0];
            g_AiLogic.batterAIPitchReadFrame = (int)(chance * g_AiLogic.aIDifficultyMultiplierArray[g_GameLogic.battingTeamIsHome]) + batterAIPitchReadFrameRange[VIDEO_RATE][0];
            g_AiLogic.batterAIStartingBoxSpot = RandomIndexFromWeights(batterAIStartingBoxSpotWeights[g_Batter.characterClass], 3);
            g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_PICK_SPOT;
            if (RandomInt_Game(100) < batterAIStayInPlaceProb[g_AiLogic.aIBatterDifficulty]) {
                g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_STAY;
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_STAY;
            }
            batterAIGuessPitchType();
        }
    }
    g_AiLogic.batterAIBoxPosXVelo = 0.0f;
    g_AiLogic.batterAIBoxPosZVelo = 0.0f;
    g_AiLogic.batterAISwingInd = FALSE;
    g_AiLogic.batterAITakePitchInd = FALSE;
    g_AiLogic.batterAIPulledBackBuntInd = FALSE;
    g_AiLogic.aIBatterTrackingCode = BATTER_AI_TRACKING_NONE;
    g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_OK;
}

// .text:0x00020188 size:0x9C mapped:0x8065F21C
void batterAIGuessPitchType(void) {
    if (g_AiLogic.lastPitchType != PITCH_TYPE_NONE && RandomInt_Game(100) < batterAIGuessLastPitchTypeProb[g_AiLogic.aIBatterDifficulty]) {
        g_AiLogic.batterAIPitchGuessed = g_AiLogic.lastPitchType;
    } else {
        g_AiLogic.batterAIPitchGuessed = RandomIndexFromWeights(batterAIGuessPitchTypeWeights[g_Pitcher.charClass], 3);
    }
}

// .text:0x00020064 size:0x124 mapped:0x8065F0F8
// Called at the release: a batter who guessed the wrong pitch type may be fooled into mistiming it.
void batterAISwingEarlyOrLate(void) {
    g_AiLogic.batterAITrackBallPoorlyOffset = 0.0f;
    if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
        return;
    }
    if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CURVE) {
        g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_OK;
    } else if (g_AiLogic.batterAIPitchGuessed != g_Pitcher.TypeOfPitch) {
        if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CHARGE) {
            if (RandomInt_Game(100) < batterAIWrongGuessRecoverProb[0][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty]) {
                g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_OK;
            } else {
                g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_EARLY;
            }
        } else {
            if (RandomInt_Game(100) < batterAIWrongGuessRecoverProb[1][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty]) {
                g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_OK;
            } else {
                g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_LATE;
            }
        }
    } else {
        g_AiLogic.batterAISwingEarly1OrLate2 = BATTER_AI_TIMING_OK;
    }
}

// .text:0x0001FF48 size:0x11C mapped:0x8065EFDC
void batterAITrackLastPitch(void) {
    int zone;
    f32 step;
    f32 edge;
    if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
        return;
    }
    g_AiLogic.lastPitchFramesUntilPitchGetsToBatter = g_Pitcher.framesUntilPitchGetsToBatter;
    g_AiLogic.lastPitchType = g_Pitcher.TypeOfPitch;
    zone = getPitchZone();
    g_AiLogic.lastPitchBallLocZone = zone;
    step = (pitcherMoundMoveLimitsAndSteps[1] - pitcherMoundMoveLimitsAndSteps[0]) / (f32)PITCH_ZONE_COUNT;
    edge = pitcherMoundMoveLimitsAndSteps[0];
    for (zone = 0; zone < PITCH_ZONE_COUNT - 1; zone++) {
        edge += step;
        if (g_Pitcher.pitcher.x < edge) {
            break;
        }
    }
    g_AiLogic.lastPitchMoundZone = zone;
}

// .text:0x0001FD8C size:0x1BC mapped:0x8065EE20
void batterAIControlled(void) {
    BOOL bunt;
    if (g_Batter.swingInd == FALSE && g_Batter.buntStatus == BUNT_STATUS_NONE) {
        if (batterAISwingInd() != 0) {
            g_Batter.swingInd = TRUE;
            g_Batter.framesSinceStartOfSwing = 0;
        }
    }
    if (g_Batter.swingInd == FALSE && g_Batter.buntStatus != BUNT_STATUS_STRIKE) {
        batterAIMoveBatter();
    }
    if (g_Batter.swingInd == FALSE && g_Batter.buntStatus != BUNT_STATUS_STRIKE && g_Batter.buntStatus != BUNT_STATUS_UNUSED_6) {
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING) {
            if (batterAI_buntForPractice() != 0) {
                bunt = TRUE;
            } else {
                bunt = FALSE;
            }
        } else if (g_AiLogic.batterAIBuntInd != TRUE) {
            bunt = FALSE;
        } else if (g_AiLogic.batterAIPulledBackBuntInd != FALSE) {
            bunt = FALSE;
        } else if (g_Ball.pitchHangtimeCounter <= 0) {
            bunt = TRUE;
        } else if (g_Pitcher.framesUntilBallReachesBatterZ == g_AiLogic.batterAIDecisionFrame && batterAIRollSwingAtPitch() == 0) {
            g_AiLogic.batterAIPulledBackBuntInd = TRUE;
            bunt = FALSE;
        } else {
            bunt = TRUE;
        }
        if (bunt) {
            g_Batter.isBunting = TRUE;
            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_BUNT;
            if (g_Batter.buntStatus == BUNT_STATUS_NONE) {
                g_Batter.buntStatus = BUNT_STATUS_STARTING;
                g_Batter.framesBuntHeld = 0;
            }
        } else {
            g_Batter.isBunting = FALSE;
        }
    }
}

// .text:0x0001F998 size:0x3F4 mapped:0x8065EA2C
void batterAIMoveBatter(void) {
    BatterReachStruct* hitbox = &BatterHitbox[g_Batter.charID];
    f32* moveConsts = batterAIBoxMoveConsts;
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING) {
        return;
    }
    if (g_Pitcher.windupCountdownUntilBallReleased <= batterAIStartTrackingWindupFrames[VIDEO_RATE][g_AiLogic.aIBatterDifficulty]) {
        batterTrackBallInBox();
    } else {
        batterAIChooseBoxPosition();
    }
    if (g_AiLogic.batterAIDesiredXPosInBox < g_AiLogic.boxHorizontalPoint) {
        g_AiLogic.batterAIBoxPosXVelo -= moveConsts[BOX_MOVE_ACCEL];
        if (g_AiLogic.batterAIBoxPosXVelo < -moveConsts[BOX_MOVE_TOP_SPEED]) {
            g_AiLogic.batterAIBoxPosXVelo = -moveConsts[BOX_MOVE_TOP_SPEED];
        }
        g_AiLogic.boxHorizontalPoint += g_AiLogic.batterAIBoxPosXVelo;
        if (g_AiLogic.batterAIDesiredXPosInBox > g_AiLogic.boxHorizontalPoint) {
            g_AiLogic.boxHorizontalPoint = g_AiLogic.batterAIDesiredXPosInBox;
        }
    } else if (g_AiLogic.batterAIDesiredXPosInBox > g_AiLogic.boxHorizontalPoint) {
        g_AiLogic.batterAIBoxPosXVelo += moveConsts[BOX_MOVE_ACCEL];
        if (g_AiLogic.batterAIBoxPosXVelo > moveConsts[BOX_MOVE_TOP_SPEED]) {
            g_AiLogic.batterAIBoxPosXVelo = moveConsts[BOX_MOVE_TOP_SPEED];
        }
        g_AiLogic.boxHorizontalPoint += g_AiLogic.batterAIBoxPosXVelo;
        if (g_AiLogic.batterAIDesiredXPosInBox < g_AiLogic.boxHorizontalPoint) {
            g_AiLogic.boxHorizontalPoint = g_AiLogic.batterAIDesiredXPosInBox;
        }
    } else {
        g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_ARRIVED;
        g_AiLogic.batterAIBoxPosXVelo = 0.0f;
    }
    if (g_AiLogic.boxHorizontalPoint < hitbox->HorizontalRangeNear) {
        g_AiLogic.boxHorizontalPoint = hitbox->HorizontalRangeNear;
    }
    if (g_AiLogic.boxHorizontalPoint > hitbox->HorizontalRangeFar) {
        g_AiLogic.boxHorizontalPoint = hitbox->HorizontalRangeFar;
    }
    if (g_AiLogic.batterAIDesiredZPosInBox < g_AiLogic.boxVerticalPoint) {
        g_AiLogic.batterAIBoxPosZVelo -= moveConsts[BOX_MOVE_ACCEL];
        if (g_AiLogic.batterAIBoxPosZVelo < -moveConsts[BOX_MOVE_TOP_SPEED]) {
            g_AiLogic.batterAIBoxPosZVelo = -moveConsts[BOX_MOVE_TOP_SPEED];
        }
        g_AiLogic.boxVerticalPoint += g_AiLogic.batterAIBoxPosZVelo;
        if (g_AiLogic.batterAIDesiredZPosInBox > g_AiLogic.boxVerticalPoint) {
            g_AiLogic.boxVerticalPoint = g_AiLogic.batterAIDesiredZPosInBox;
        }
    } else if (g_AiLogic.batterAIDesiredZPosInBox > g_AiLogic.boxVerticalPoint) {
        g_AiLogic.batterAIBoxPosZVelo += moveConsts[BOX_MOVE_ACCEL];
        if (g_AiLogic.batterAIBoxPosZVelo > moveConsts[BOX_MOVE_TOP_SPEED]) {
            g_AiLogic.batterAIBoxPosZVelo = moveConsts[BOX_MOVE_TOP_SPEED];
        }
        g_AiLogic.boxVerticalPoint += g_AiLogic.batterAIBoxPosZVelo;
        if (g_AiLogic.batterAIDesiredZPosInBox < g_AiLogic.boxVerticalPoint) {
            g_AiLogic.boxVerticalPoint = g_AiLogic.batterAIDesiredZPosInBox;
        }
    } else {
        g_AiLogic.batterAIBoxPosZVelo = 0.0f;
    }
    if (g_AiLogic.boxVerticalPoint < hitbox->VerticalRangeFront) {
        g_AiLogic.boxVerticalPoint = hitbox->VerticalRangeFront;
    }
    if (g_AiLogic.boxVerticalPoint > hitbox->VerticalRangeBack) {
        g_AiLogic.boxVerticalPoint = hitbox->VerticalRangeBack;
    }
    g_Batter.boxPosition.x = g_AiLogic.boxHorizontalPoint;
    g_Batter.boxPosition.z = g_AiLogic.boxVerticalPoint;
    g_Batter.batterPos.x = g_Batter.boxPosition.x + hitbox->batOffsetFromBatterX;
    g_Batter.batterPos.z = g_Batter.boxPosition.z + hitbox->batOffsetFromBatterZ;
    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        g_Batter.batterPos.x = -g_Batter.batterPos.x;
    }
}

// .text:0x0001F478 size:0x520 mapped:0x8065E50C
// Once the pitch is on its way: try to read it on batterAIPitchReadFrame, then follow it.
void batterTrackBallInBox(void) {
    int downMiddle = 0;
    int prob;
    int zone;
    f32 pitchX;
    f32 step;
    f32 edge;
    if (g_Ball.pitchHangtimeCounter < g_AiLogic.batterAIPitchReadFrame) {
        batterAIGuessPitchLocation();
    } else if (g_Ball.pitchHangtimeCounter == g_AiLogic.batterAIPitchReadFrame) {
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
            g_AiLogic.batterAIGarlicPitchGuess = RandomInt_Game(2);
            prob = batterAIReadPitchProb[READ_PITCH_ROW_GARLIC][g_AiLogic.aIBatterDifficulty];
        } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_PEACH || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DAISY) {
            g_AiLogic.batterAITrackBallPoorlyOffset = RandomF32_Game_Range(-batterAIPrincessPitchMaxOffset, batterAIPrincessPitchMaxOffset);
            g_AiLogic.aIBatterTrackingCode = BATTER_AI_TRACKING_READ;
            return;
        } else if (g_Pitcher.pitchXAtBatterWithCurve >= batterAIPitchXZoneBounds[1] && g_Pitcher.pitchXAtBatterWithCurve < batterAIPitchXZoneBounds[2]) {
            downMiddle = 1;
            prob = batterAIReadPitchProb[READ_PITCH_ROW_DOWN_MIDDLE][g_AiLogic.aIBatterDifficulty];
        } else {
            prob = batterAIReadPitchProb[g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
        }
        if (RandomInt_Game(100) >= prob) {
            return;
        }
        step = (pitcherMoundMoveLimitsAndSteps[1] - pitcherMoundMoveLimitsAndSteps[0]) / (f32)PITCH_ZONE_COUNT;
        edge = pitcherMoundMoveLimitsAndSteps[0];
        for (zone = 0; zone < PITCH_ZONE_COUNT - 1; zone++) {
            edge += step;
            if (g_Pitcher.pitcher.x < edge) {
                break;
            }
        }
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
            prob = batterAIMisreadPitchProb[MISREAD_ROW_NEW_SPOT][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
        } else if (downMiddle != 0) {
            prob = batterAIMisreadPitchProb[MISREAD_ROW_DOWN_MIDDLE][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
        } else if (g_AiLogic.lastPitchMoundZone == zone) {
            prob = batterAIMisreadPitchProb[MISREAD_ROW_SAME_SPOT][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
        } else {
            prob = batterAIMisreadPitchProb[MISREAD_ROW_NEW_SPOT][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
        }
        if (RandomInt_Game(100) < prob) {
            g_AiLogic.batterAITrackBallPoorlyOffset = RandomF32_Game_Range(batterAIMisreadOffsetRange[g_AiLogic.aIBatterDifficulty][0], batterAIMisreadOffsetRange[g_AiLogic.aIBatterDifficulty][1]);
            if (RandomInt_Game(2) != 0) {
                g_AiLogic.batterAITrackBallPoorlyOffset = -g_AiLogic.batterAITrackBallPoorlyOffset;
            }
            g_AiLogic.aIBatterTrackingCode = BATTER_AI_TRACKING_MISREAD;
        } else {
            g_AiLogic.aIBatterTrackingCode = BATTER_AI_TRACKING_READ;
            g_AiLogic.batterAITrackBallPoorlyOffset = 0.0f;
        }
    } else if (g_AiLogic.aIBatterTrackingCode != BATTER_AI_TRACKING_NONE) {
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_PEACH || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DAISY) {
            g_AiLogic.batterAIDesiredXPosInBox = g_AiLogic.batterAITrackBallPoorlyOffset;
        } else {
            pitchX = g_Pitcher.pitchXAtBatterNoCurve;
            if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
                if (g_Pitcher.warioWaluStarPitchRightLeft == 0) {
                    pitchX += warioStarPitchOffsetAndDistances[0];
                } else {
                    pitchX -= warioStarPitchOffsetAndDistances[0];
                }
                if (g_AiLogic.batterAIGarlicPitchGuess == 0) {
                    pitchX = -pitchX;
                }
            }
            if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                g_AiLogic.batterAIDesiredXPosInBox = -pitchX - g_AiLogic.batterAITrackBallPoorlyOffset;
            } else {
                g_AiLogic.batterAIDesiredXPosInBox = pitchX + g_AiLogic.batterAITrackBallPoorlyOffset;
            }
        }
    }
}

// .text:0x0001F350 size:0x128 mapped:0x8065E3E4
// Late in the windup: stand where the pitch is expected to go.
void batterAIGuessPitchLocation(void) {
    if (g_Pitcher.windupCountdownUntilBallReleased == batterAIStartTrackingWindupFrames[VIDEO_RATE][g_AiLogic.aIBatterDifficulty]) {
        if (g_AiLogic.lastPitchBallLocZone != PITCH_ZONE_NONE && RandomInt_Game(100) < batterAIGuessLastPitchZoneProb[g_Batter.characterClass]) {
            g_AiLogic.batterAI_GuessedPitchLocZone = g_AiLogic.lastPitchBallLocZone;
            if (g_AiLogic.batterAI_GuessedPitchLocZone == 0) {
                g_AiLogic.batterAI_GuessedPitchLocZone = 1;
            } else if (g_AiLogic.batterAI_GuessedPitchLocZone == 4) {
                g_AiLogic.batterAI_GuessedPitchLocZone = 3;
            }
        } else {
            g_AiLogic.batterAI_GuessedPitchLocZone = RandomIndexFromWeights(batterAIGuessPitchZoneWeights[g_Batter.characterClass], 5);
        }
        g_AiLogic.batterAIDesiredXPosInBox = RandomF32_Game_Range(batterAIBoxXRangeByZone[g_AiLogic.batterAI_GuessedPitchLocZone][0], batterAIBoxXRangeByZone[g_AiLogic.batterAI_GuessedPitchLocZone][1]);
        g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_MOVING;
    }
}

// .text:0x0001F1CC size:0x184 mapped:0x8065E260
// Before the pitch: Speed batters keep shifting around the box, the others walk to one spot.
void batterAIChooseBoxPosition(void) {
    f32 shift;
    if (g_AiLogic.batterAIBoxMoveState == BATTER_AI_BOX_MOVE_STAY) {
        g_AiLogic.batterAIDesiredXPosInBox = g_AiLogic.boxHorizontalPoint;
    } else if (g_Batter.characterClass == CHARACTER_CLASS_SPEED) {
        if (g_AiLogic.batterAIBoxMoveState != BATTER_AI_BOX_MOVE_MOVING) {
            if (g_AiLogic.batterAIBoxMoveState == BATTER_AI_BOX_MOVE_ARRIVED && g_AiLogic.batterAIBoxWaitFrames != 0) {
                g_AiLogic.batterAIBoxWaitFrames--;
            } else {
                g_AiLogic.batterAIDesiredXPosInBox = RandomF32_Game_Range(batterAIBoxXRangeByZone[0][0], batterAIBoxXRangeByZone[4][1]);
                shift = RandomF32_Game_Range(batterAIBoxFidgetConsts[1], batterAIBoxFidgetConsts[0] + batterAIBoxFidgetConsts[0]);
                if (RandomInt_Game(2) != 0) {
                    g_AiLogic.batterAIDesiredXPosInBox += shift;
                } else {
                    g_AiLogic.batterAIDesiredXPosInBox -= shift;
                }
                if (g_AiLogic.batterAIDesiredXPosInBox < -batterAIBoxFidgetConsts[0]) {
                    g_AiLogic.batterAIDesiredXPosInBox = -batterAIBoxFidgetConsts[0];
                } else if (g_AiLogic.batterAIDesiredXPosInBox > batterAIBoxFidgetConsts[0]) {
                    g_AiLogic.batterAIDesiredXPosInBox = batterAIBoxFidgetConsts[0];
                }
                g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_MOVING;
                g_AiLogic.batterAIBoxWaitFrames = RandomInt_Game(0x2d) + 0xf;
            }
        }
    } else if (g_AiLogic.batterAIBoxMoveState == BATTER_AI_BOX_MOVE_PICK_SPOT) {
        g_AiLogic.batterAIDesiredXPosInBox = RandomF32_Game_Range(batterAIBoxXRangeByZone[g_AiLogic.batterAIStartingBoxSpot + 1][0], batterAIBoxXRangeByZone[g_AiLogic.batterAIStartingBoxSpot + 1][1]);
        g_AiLogic.batterAIBoxMoveState = BATTER_AI_BOX_MOVE_MOVING;
    }
}

// .text:0x0001EFE4 size:0x1E8 mapped:0x8065E078
BOOL batterAISwingInd(void) {
    int contactFrame;
    int framesLeft;
    if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_TAKE) {
        return 0;
    }
    if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_CHARGE) {
        if (g_AiLogic.batterAIUseLastPitchTimingInd != FALSE && g_AiLogic.lastPitchType != PITCH_TYPE_NONE) {
            // Windup length plus time in the air, both as for the last pitch. The three counters in a row are
            // the live countdown, the charge pitch windup and the curve windup.
            // BUG: after a change-up this adds what is left of the countdown instead of a windup length.
            contactFrame = (&g_Pitcher.windupCountdownUntilBallReleased)[2 - g_AiLogic.lastPitchType] + g_AiLogic.lastPitchFramesUntilPitchGetsToBatter;
            contactFrame -= batterAIChargeTimingConsts[4];
        } else {
            contactFrame = g_Pitcher.curvePitchWindupFrames + 20;
        }
        framesLeft = contactFrame - g_Pitcher.pitchTotalTimeCounter;
        framesLeft -= g_Batter.frameFullyCharged;
        if (framesLeft <= 0 ||
            g_Pitcher.windupCountdownUntilBallReleased < LAST_CHARGE_START_FRAMES) {
            g_Batter.chargeStatus = CHARGE_SWING_STAGE_CHARGEUP;
            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_CHARGE;
        }
    }
    if (g_Ball.pitchHangtimeCounter <= 0) {
        return 0;
    }
    if (g_AiLogic.batterAISwingInd != FALSE) {
        return 0;
    }
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING) {
        fieldingPracticeAISwingDecision();
    } else {
        if (g_AiLogic.batterAIPulledBackBuntInd != FALSE) {
            return 0;
        }
        if (g_Ball.pitchHangtimeCounter == 1) {
            batterAIFrameToSwingAndStickInput();
        }
        if (g_Pitcher.framesUntilBallReachesBatterZ == g_AiLogic.batterAIDecisionFrame && batterAIRollSwingAtPitch() == 0) {
            g_AiLogic.batterAITakePitchInd = TRUE;
        }
        if (g_Ball.pitchHangtimeCounter == g_AiLogic.frameToStartSwing + 1 && g_AiLogic.frameToStartSwing != 0 &&
            g_AiLogic.batterAITakePitchInd == FALSE) {
            g_AiLogic.batterAISwingInd = TRUE;
        }
    }
    return g_AiLogic.batterAISwingInd != FALSE;
}

// .text:0x0001EAA8 size:0x53C mapped:0x8065DB3C
// On the first frame of the pitch: picks the frame to swing on and the stick direction for the hit.
void batterAIFrameToSwingAndStickInput(void) {
    int timing;
    int isCharged;
    int framesOff;
    if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_TAKE) {
        return;
    }
    if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_SLAP) {
        timing = RandomIndexFromWeights(batterAISwingTimingWeights[g_AiLogic.aIBatterDifficulty][0], 9);
        isCharged = FALSE;
    } else {
        timing = RandomIndexFromWeights(batterAISwingTimingWeights[g_AiLogic.aIBatterDifficulty][1], 9);
        isCharged = TRUE;
    }
    g_AiLogic.aIDesiredFrameToSwing = g_AiLogic.frameToStartSwing = g_Pitcher.framesUntilBallReachesBatterZ + g_Ball.pitchHangtimeCounter - swingTimingFrames[VIDEO_RATE][isCharged][1];
    g_AiLogic.frameToStartSwing = timing - 4 + g_AiLogic.aIDesiredFrameToSwing;
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSER || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSERJR) {
        if (RandomInt_Game(100) >= batterAIIgnoreBulletLoopProb[g_AiLogic.aIBatterDifficulty]) {
            g_AiLogic.frameToStartSwing += g_Pitcher.bulletPitchLoopFrames;
        }
    }
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_MARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_LUIGI) {
        framesOff = RandomInt_Game_Range(batterAIFireballPitchTimingRange[VIDEO_RATE][g_AiLogic.aIBatterDifficulty][0], batterAIFireballPitchTimingRange[VIDEO_RATE][g_AiLogic.aIBatterDifficulty][1]);
        if (framesOff > 5) {
            framesOff = 5;
        }
        g_AiLogic.frameToStartSwing += framesOff;
    } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_PEACH ||
               g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DAISY) {
        g_AiLogic.frameToStartSwing += RandomInt_Game_Range(batterAIPrincessPitchTimingRange[VIDEO_RATE][g_AiLogic.aIBatterDifficulty][0], batterAIPrincessPitchTimingRange[VIDEO_RATE][g_AiLogic.aIBatterDifficulty][1]);
    } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI ||
               g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
        g_AiLogic.frameToStartSwing += RandomInt_Game_Range(batterAIEggPitchTimingRange[VIDEO_RATE][g_AiLogic.aIBatterDifficulty][0], batterAIEggPitchTimingRange[VIDEO_RATE][g_AiLogic.aIBatterDifficulty][1]);
    } else if (g_AiLogic.batterAISwingEarly1OrLate2 == BATTER_AI_TIMING_OK) {
        if (RandomInt_Game(100) < batterAITimingSlipProb[g_Batter.characterClass][g_AiLogic.aIBatterDifficulty]) {
            g_AiLogic.frameToStartSwing += batterAITimingSlipFrames[VIDEO_RATE][g_AiLogic.aIBatterDifficulty];
        }
    } else {
        framesOff = g_AiLogic.batterAISwingEarly1OrLate2 != BATTER_AI_TIMING_EARLY;
        framesOff = RandomInt_Game_Range(batterAIFooledTimingRange[VIDEO_RATE][framesOff][g_AiLogic.aIBatterDifficulty][0], batterAIFooledTimingRange[VIDEO_RATE][framesOff][g_AiLogic.aIBatterDifficulty][1]);
        g_AiLogic.frameToStartSwing += framesOff;
    }
    g_AiLogic.batterAILeftRightInput = RandomIndexFromWeights(batterAILeftRightWeights[g_Batter.characterClass], 3);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        int fielder1 = g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[1]];
        int fielder2 = g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[2]];
        if (g_Fielders[fielder1].pos.x < 0.0f && g_Fielders[fielder2].pos.x < 0.0f) {
            if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_TOWARDS;
            } else {
                g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_AWAY;
            }
        } else if (g_Fielders[fielder1].pos.x > 0.0f && g_Fielders[fielder2].pos.x > 0.0f) {
            if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_AWAY;
            } else {
                g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_TOWARDS;
            }
        } else {
            // With exactly one panel hit so far, hit to its side again: 0-2 are in left field, 4-6 in right.
            int hitPanel = toyField_getOnlyHitPanel();
            if (hitPanel >= 4) {
                if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                    g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_TOWARDS;
                } else {
                    g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_AWAY;
                }
            } else if (hitPanel != 3 && hitPanel >= 0) {
                if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                    g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_AWAY;
                } else {
                    g_AiLogic.batterAILeftRightInput = AI_SIDEWAYS_INPUT_TOWARDS;
                }
            }
        }
    } else if (g_BallsStrikesOuts.outs <= 1 && (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) && g_AiLogic.aIBatterDifficulty >= 1) {
        if (g_Batter.characterClass == CHARACTER_CLASS_POWER) {
            g_AiLogic.batterAIUpDownInput = RandomIndexFromWeights(batterAIUpDownWeightsRunnerOnThird[0][g_AiLogic.aIBatterDifficulty], 3);
        } else {
            g_AiLogic.batterAIUpDownInput = RandomIndexFromWeights(batterAIUpDownWeightsRunnerOnThird[1][g_AiLogic.aIBatterDifficulty], 3);
        }
    } else {
        g_AiLogic.batterAIUpDownInput = RandomIndexFromWeights(batterAIUpDownWeights[g_Batter.characterClass], 3);
    }
}

// Where a pitch is headed, for the swing chance: the middle, the edges, or outside the plate.
typedef enum _SWING_ZONE_KIND {
    SWING_ZONE_KIND_MIDDLE,
    SWING_ZONE_KIND_EDGE,
    SWING_ZONE_KIND_OUTSIDE,
} SWING_ZONE_KIND;
// Rows of batterAISwingProbByZone for the Toy Field are this many rows after the normal ones.
#define SWING_PROB_TOY_FIELD_ROW_OFFSET 3

// .text:0x0001E7F4 size:0x2B4 mapped:0x8065D888
// Rolls whether to offer at the pitch, from where it is headed. FALSE means take it.
BOOL batterAIRollSwingAtPitch(void) {
    int zone;
    int zoneKind; // 0 middle, 1 edges, 2 outside; then the chance to swing
    int prob;
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
        zoneKind = SWING_ZONE_KIND_MIDDLE;
    } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_PEACH || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DAISY) {
        zoneKind = SWING_ZONE_KIND_MIDDLE;
    } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_MARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_LUIGI) {
        zoneKind = SWING_ZONE_KIND_MIDDLE;
    } else {
        zone = getPitchZone();
        if (zone == 1 || zone == 3) {
            zoneKind = SWING_ZONE_KIND_EDGE;
        } else if (zone == 2) {
            zoneKind = SWING_ZONE_KIND_MIDDLE;
        } else {
            zoneKind = SWING_ZONE_KIND_OUTSIDE;
        }
        // batterAIConsiderSwingProb row is fooled * 2 + read the pitch: read and not fooled is row 1.
        if (g_AiLogic.batterAIBuntInd != TRUE) {
            if (g_AiLogic.aIBatterTrackingCode != BATTER_AI_TRACKING_NONE || zoneKind == SWING_ZONE_KIND_MIDDLE || g_AiLogic.lastPitchBallLocZone == zone) {
                if (g_AiLogic.batterAISwingEarly1OrLate2 == BATTER_AI_TIMING_OK) {
                    prob = batterAIConsiderSwingProb[1][g_AiLogic.aIBatterDifficulty];
                } else {
                    prob = batterAIConsiderSwingProb[3][g_AiLogic.aIBatterDifficulty];
                }
            } else if (g_AiLogic.batterAISwingEarly1OrLate2 == BATTER_AI_TIMING_OK) {
                prob = batterAIConsiderSwingProb[0][g_AiLogic.aIBatterDifficulty];
            } else {
                prob = batterAIConsiderSwingProb[2][g_AiLogic.aIBatterDifficulty];
            }
            if (RandomInt_Game(100) >= prob) {
                return 0;
            }
        }
    }
    // zoneKind holds the zone kind up to here. From here it holds the swing chance.
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        zoneKind = batterAISwingProbByZone[zoneKind + SWING_PROB_TOY_FIELD_ROW_OFFSET][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
    } else {
        zoneKind = batterAISwingProbByZone[zoneKind][g_Batter.characterClass][g_AiLogic.aIBatterDifficulty];
    }
    if (g_AiLogic.batterAIBuntInd == TRUE) {
        zoneKind += batterAISwingProbBonus[0];
    } else if (g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch == BATTER_AI_SWING_STAR) {
        zoneKind += batterAISwingProbBonus[1];
    }
    return RandomInt_Game(100) < zoneKind;
}

// .text:0x0001E724 size:0xD0 mapped:0x8065D7B8
// Never called; batterAIControlled has the same steps written out.
BOOL batterAIBuntDecision(void) {
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING) {
        return batterAI_buntForPractice() != 0;
    }
    if (g_AiLogic.batterAIBuntInd != TRUE) {
        return FALSE;
    }
    if (g_AiLogic.batterAIPulledBackBuntInd != FALSE) {
        return FALSE;
    }
    if (g_Ball.pitchHangtimeCounter <= 0) {
        return TRUE;
    }
    if (g_Pitcher.framesUntilBallReachesBatterZ == g_AiLogic.batterAIDecisionFrame && batterAIRollSwingAtPitch() == 0) {
        g_AiLogic.batterAIPulledBackBuntInd = TRUE;
        return FALSE;
    }
    return TRUE;
}

// .text:0x0001E4B8 size:0x26C mapped:0x8065D54C
// Never called; batterAIPlanNextPitch has the same steps written out.
void batterAIRollSteal(void) {
    int roll;
    u32 difficulty;
    int pitches;
    int runner;
    f32 chance;
    g_AiLogic.batterAIStealIndicator = FALSE;
    roll = RandomInt_Game(100);
    difficulty = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome];
    if (roll < batterAIPerfectStealProb[difficulty]) {
        g_AiLogic.batterAIStealingStartFrame = perfectStealWindowFrames[VIDEO_RATE][2] - 1;
    } else {
        g_AiLogic.batterAIStealingStartFrame = perfectStealWindowFrames[VIDEO_RATE][3] - 1;
    }
    pitches = g_Pitcher.nPitchesThisAB;
    if (pitches > 2) {
        pitches = 2;
    }
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_SECOND) {
        if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) {
            return;
        }
        chance = batterAIStealProb[1][difficulty][pitches][g_Runners[2].characterClass];
        runner = 2;
    } else if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_FIRST) {
        chance = batterAIStealProb[1][difficulty][pitches][g_Runners[1].characterClass];
        runner = 1;
    } else {
        return;
    }
    chance *= batterAIBatterClassMultOnStealing[g_Batter.characterClass];
    if (g_BallsStrikesOuts.balls == 3) {
        chance *= batterAIBatterClassMultOnStealing[BATTER_STEAL_MULT_THREE_BALLS];
    }
    if (g_Runners[runner].speed >= 50) {
        chance *= batterAIBatterClassMultOnStealing[BATTER_STEAL_MULT_PER_SPEED] * (f32)((g_Runners[runner].speed - 50) / 10) + 1.0f;
    }
    if (RandomInt_Game(100) < (int)chance) {
        g_AiLogic.batterAIStealIndicator = TRUE;
    }
}

// .text:0x0001E3EC size:0xCC mapped:0x8065D480
// Never called; batterAIPlanNextPitch uses the inline copy.
void batterAIRollBuntIntent(void) {
    rollBuntIntent();
}
