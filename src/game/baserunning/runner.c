#include "game/baserunning/runner.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_runner
#include "header_rep_data.h"
#include "game/math/spline.h"
#include "game/fielding/fielder.h"
#include "game/math/game_math.h"
#include "game/ball/collision_primitives.h"
#include "game/camera/camera.h"
#include "game/math/vec_math.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner_tables.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/scene_skip.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/stat_lookups.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/sound/m_sound.h"
#include "game/stats/result_stats.h"
#include "game/match_setup/pause_menu.h"
#include "game/minigame/chain_chomp_sprint.h"
#include "HugeAnimStruct.h"
#include "game/animation/star_sparks.h"
#include "game/fielding/fielder_ai.h"
#include "game/batting/batter_ai.h"
#include "game/match_setup/roster_init.h"
#include "game/match_setup/match_flow.h"
#include "game/math/saturating_increment.h"
#include "game/match_setup/ai_tables.h"
#include "game/hud/match_hud_state.h"
#include "game/frame_counts.h"
#include "main/system/video_rate.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/match_loading.h"

// minigame_framework.c takes an s8, which would sign-extend the port here.
extern u32 minigame_getCcsAIControlledInd(int port);

// Common .bss owned by this TU (0x3223C-0x32B20). It is the only unit linked
// between replay_state.c and m_sound.c, and mwld inflates the first common to
// the group's 0x4DC. MWCC emits the commons in reverse definition order.
StoredInningInfo storedInningInfo;
PitchingInfo pitchingInfo_A_H[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
AbResultList abResultList;
InputStruct g_Controls[4];
u8 g_MatchHudState[MATCH_HUD_STATE_SIZE];
HudEventQueue g_HudEventQueue;
u8 g_CameraYawWhenUpdated[0xD4];


static inline f32 dugoutRunSpeedNow(void) {
    return dugoutRunSpeed[VIDEO_RATE];
}

static inline void runner_beginRunToDugout(InMemRunnerType* runner) {
    VecXZ dir;
    f32 dist;

    runner->nextBaseCoordinates.x =
        dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.battingTeamIsHome].x;
    runner->nextBaseCoordinates.z =
        dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.battingTeamIsHome].z;
    dir.x = runner->nextBaseCoordinates.x - runner->position.x;
    dir.z = runner->nextBaseCoordinates.z - runner->position.z;
    dist = dolsqrtf2(SQ(dir.x) + SQ(dir.z));
    runner->velocity.x = dir.x / dist * dugoutRunSpeedNow();
    runner->velocity.z = dir.z / dist * dugoutRunSpeedNow();
    runner->velocity.y = 0.0f;
    runner->runningToDugoutFrameCounter = 0;
    runner->framesToReachDugout = (int)(dist / dugoutRunSpeed[VIDEO_RATE]) + 1;
    runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_RUNNING;
}

static inline void runner_beginDugoutDrift(InMemRunnerType* runner) {
    VecXZ dir;
    f32 speed;

    runner->nextBaseCoordinates.x =
        dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.battingTeamIsHome].x;
    runner->nextBaseCoordinates.z =
        dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.battingTeamIsHome].z;
    dir.x = runner->nextBaseCoordinates.x - runner->position.x;
    dir.z = runner->nextBaseCoordinates.z - runner->position.z;
    // The drift stage measures the dugout distance but normalizes the current velocity.
    (void)dolsqrtf2(SQ(dir.x) + SQ(dir.z));

    speed = dolsqrtf2(SQ(runner->velocity.x) + SQ(runner->velocity.z));
    if (speed <= 0.0f) {
        runner->velocity.x = 1.0f;
        runner->velocity.z = -1.0f;
    } else {
        runner->velocity.x /= speed;
        runner->velocity.z /= speed;
    }
    runner->velocity.y = 0.0f;
    runner->velocity.x *= runner->maximumBaseVelocity;
    runner->velocity.z *= runner->maximumBaseVelocity;
    runner->runningToDugoutFrameCounter = 0;
    runner->framesToReachDugout = dugoutRunFrames[VIDEO_RATE];
}

static inline void runner_trackRunToDugout(InMemRunnerType* runner) {
    runner->runningToDugoutFrameCounter++;
    runner->framesToReachDugout--;
    runner->position.x += runner->velocity.x;
    runner->position.y += runner->velocity.y;
    runner->position.z += runner->velocity.z;
    if (runner->framesToReachDugout < 0) {
        runner->velocity.x = 0.0f;
        runner->velocity.y = 0.0f;
        runner->velocity.z = 0.0f;
        runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_ARRIVED;
    }
}

// .text:0x0008A958 size:0x73C mapped:0x806C99EC
void running_main(void) {
    InMemRunnerType* runner;
    int i;

    running_beginFrame();
    running_updateMovementRestrictions();
    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
        running_atBatSteals();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
        running_liveBall();
    }
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        runner = &g_Runners[i];
        if (runner->runnerStatus == RUNNER_STATUS_NONE) {
            continue;
        }
        running_updateRunner(i);
        {
            f32 dx = g_Ball.ballPosition.x - runner->position.x;
            f32 dz = g_Ball.ballPosition.z - runner->position.z;
            f32 sqx = dx * dx;
            f32 sqz = dz * dz;

            runner->distanceFromBall = dolsqrtf2(sqx + sqz);
        }
    }
    running_endFrame();
}


// .text:0x0008A7B4 size:0x1A4 mapped:0x806C9848
void running_atBatSteals(void) {
    if (g_GameLogic.autoRunningInd[g_GameLogic.battingTeamIsHome] != FALSE) {
        runnerAI_startSteals();
    } else {
        running_atBatSteals_humanInput();
    }
    running_atBatSteals_checkForPerfect();
}

// .text:0x0008A618 size:0x19C mapped:0x806C96AC
void running_liveBall(void) {
    if ((g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL || g_GameLogic.framesInGameStatus >= g_RunningLogic.liveBallInputDelayFrames ||
         g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING || g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) &&
        g_FieldingLogic.playOverInd == 0) {
        if (g_GameLogic.autoRunningInd[g_GameLogic.battingTeamIsHome] == FALSE) {
            running_liveBall_human();
        } else {
            running_liveBall_AI();
        }
        running_liveBall_clearStealing();
    }
}

// .text:0x0008A5A4 size:0x74 mapped:0x806C9638
void running_resetLeadoffDefaults(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];

        runner->rosterID = -1;
        runner->unused_const_10 = 10;
        runner->delayBeforeStartingToRun = BATTER_RUN_DELAY_FRAMES;
        runner->leadoffDistancePercent = 0.1f;
        runner->runnerTerrainUnderfoot = 0;
    }
}

// .text:0x0008A4E4 size:0xC0 mapped:0x806C9578
void running_resetRunnersAfterFoulBall(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];

        runner->position.x = baseCoordsForRunning[i].x;
        runner->position.z = baseCoordsForRunning[i].z;
        runner->velocity.x = 0.0f;
        runner->velocity.y = 0.0f;
        runner->velocity.z = 0.0f;
        runner->startingBase_baseAchieved = i;
        runner->currentBase = i;
        runner->nextBase = (i + 1) & (NUM_BASES - 1);
        runner->baseStandingOn = i;
        runner->baseRunningTowards = RUNNER_NOT_RUNNING_TOWARDS;
        runner->leadOffStatus = LEADOFF_STATUS_NONE;
    }
}

// .text:0x0008A4C8 size:0x1C mapped:0x806C955C
void running_setBatterRunnerToBatterPos(void) {
    g_Runners[RUNNER_SLOT_BATTER].position.x = g_Batter.batterPos.x;
    g_Runners[RUNNER_SLOT_BATTER].position.z = g_Batter.batterPos.z;
}

// .text:0x0008A350 size:0x178 mapped:0x806C93E4
void running_resetRunners(void) {
    int i;

    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE || g_d_GameSettings.bJMatchInd != TRUE ||
            g_Runners[i].rosterID < 0) {
            g_Runners[i].rosterID = -1;
            g_Runners[i].battingHand = BATTING_HAND_RIGHT;
            g_Runners[i].runnerDidntReachOnError = 0;
            g_Runners[i].pitcherWhoLetRunnerOnBase = -1;
        }
    }
    g_RunningLogic.runnersInScoringPosition = 0;
    running_resetRunnersAfterFoulBall();
}

// .text:0x0008A1D8 size:0x178 mapped:0x806C926C
void running_initRunner(void) {
    int i;

    running_resetRunnersAfterFoulBall();
    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_BATTING) {
        for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
            if (g_Runners[i].rosterID >= 0) {
                initializeInMemRunner(g_Runners[i].rosterID, i);
            } else {
                g_Runners[i].runnerStatus = RUNNER_STATUS_NONE;
            }
        }
    }
    initializeInMemRunner(g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome]
                                                                   [g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome]][0],
                          0);
}

// .text:0x000899BC size:0x81C mapped:0x806C8A50
void running_transferRunnerToNextIndex(void) {
    int order[4];
    int i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        g_Runners[RUNNER_SLOT_BATTER].runnerStatus = RUNNER_STATUS_NONE;
        g_Runners[RUNNER_SLOT_BATTER].rosterID = -1;
        g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus = RUNNER_STATUS_NONE;
        g_Runners[RUNNER_SLOT_FROM_FIRST].rosterID = -1;
        g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus = RUNNER_STATUS_NONE;
        g_Runners[RUNNER_SLOT_FROM_SECOND].rosterID = -1;
        g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus = RUNNER_STATUS_NONE;
        g_Runners[RUNNER_SLOT_FROM_THIRD].rosterID = -1;
    }
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        order[i] = -1;
        g_RunningLogic.runnerTransferIndex[i] = -1;
    }
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK && g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
        for (i = RUNNER_SLOT_COUNT - 1; i >= 1; i--) {
            InMemRunnerType* runner = &g_Runners[i];
            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD ||
                    runner->runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
                if (i == runner->currentBase && runner->forcedToAdvanceInd != FALSE) {
                    order[i + 1] = i;
                } else {
                    order[runner->currentBase] = i;
                }
            }
        }
        order[1] = 0;
        for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
            running_transferRunnerIdentity(order[i], i);
        }
    } else if (g_Ball.foulBuntStrikeoutInd != 0) {
        order[3] = 3;
        running_transferRunnerIdentity(3, 3);
        order[2] = 2;
        running_transferRunnerIdentity(2, 2);
        order[1] = 1;
        running_transferRunnerIdentity(1, 1);
    } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
        if (g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_NONE) {
            order[3] = 3;
            running_transferRunnerIdentity(3, 3);
            order[2] = 2;
            running_transferRunnerIdentity(2, 2);
        } else if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_NONE) {
            order[2] = 1;
            running_transferRunnerIdentity(1, 2);
            order[3] = 3;
            running_transferRunnerIdentity(3, 3);
        } else {
            order[3] = 2;
            running_transferRunnerIdentity(2, 3);
            order[2] = 1;
            running_transferRunnerIdentity(1, 2);
        }
        order[1] = 0;
        running_transferRunnerIdentity(0, 1);
    } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
        order[3] = 1;
        running_transferRunnerIdentity(1, 3);
        order[2] = 0;
        running_transferRunnerIdentity(0, 2);
        order[1] = -1;
        running_transferRunnerIdentity(-1, 1);
    } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_BALL_DEAD) {
        if (g_Runners[RUNNER_SLOT_FROM_FIRST].baseReachedAtTimeOfThrow >= 0 &&
                g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                g_Runners[RUNNER_SLOT_FROM_FIRST].baseReachedAtTimeOfThrow == BASE_FIRST) {
            order[3] = 1;
        }
        if (g_Runners[RUNNER_SLOT_BATTER].baseReachedAtTimeOfThrow >= 0 &&
                g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            int idx = g_Runners[RUNNER_SLOT_BATTER].baseReachedAtTimeOfThrow + 2;
            if (idx < 4) {
                if (order[3] >= 0 && idx == 3) {
                    idx--;
                }
                order[idx] = 0;
            }
        }
        for (i = RUNNER_SLOT_COUNT - 1; i >= 1; i--) {
            running_transferRunnerIdentity(order[i], i);
        }
    } else {
        for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
            InMemRunnerType* runner = &g_Runners[i];
            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD ||
                    runner->runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
                order[runner->currentBase] = i;
            }
        }
        for (i = RUNNER_SLOT_COUNT - 1; i >= 1; i--) {
            running_transferRunnerIdentity(order[i], i);
        }
    }
}

// .text:0x00089914 size:0xA8 mapped:0x806C89A8
void running_transferRunnerIdentity(int srcIdx, int dstIdx) {
    InMemRunnerType* src = &g_Runners[srcIdx];
    InMemRunnerType* dst = &g_Runners[dstIdx];

    if (srcIdx >= 0 && srcIdx <= 3) {
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING && srcIdx == 0) {
            dst->rosterID = g_Practice.rosterID;
        } else {
            dst->rosterID = src->rosterID;
            dst->battingHand = src->battingHand;
            dst->runnerDidntReachOnError = src->runnerDidntReachOnError;
            dst->pitcherWhoLetRunnerOnBase = src->pitcherWhoLetRunnerOnBase;
        }
        g_RunningLogic.runnerTransferIndex[srcIdx] = dstIdx;
    } else {
        dst->rosterID = -1;
        dst->runnerDidntReachOnError = 0;
        dst->pitcherWhoLetRunnerOnBase = -1;
    }
}

// .text:0x000898BC size:0x58 mapped:0x806C8950
void running_setRunnerRoster(int runnerIdx, int rosterIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    runner->rosterID = rosterIdx;
    runner->battingHand = inMemRoster[g_GameLogic.teamBatting][rosterIdx].stats.FieldingArm;
    if (runner->battingHand == 2) {
        runner->battingHand = BATTING_HAND_RIGHT;
    }
}

// .text:0x00089864 size:0x58 mapped:0x806C88F8
void running_advanceRunnerBases(int runnerIdx, int basesAdvanced) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    runner->currentBase += basesAdvanced;
    runner->nextBase = (runner->currentBase + 1) & 3;
    if (runner->currentBase >= BASE_HOME_SCORING) {
        runner->runnerStatus = RUNNER_STATUS_SCORED_DURING_PLAY;
        g_Scores.runsWaitingToBeAddedToScore++;
    }
}

// .text:0x0008913C size:0x728 mapped:0x806C81D0
void running_setDefaultRunners(void) {
    int i;

    g_RunningLogic.runnersAtStartOfPlayMask = 0;
    g_RunningLogic.runnersOnFieldMask = 0;
    g_RunningLogic.nOffensivePlayersOnField = 0;
    g_RunningLogic.liveBallInputDelayFrames = FRAMES(20);
    g_RunningLogic._1f = -1;
    g_Runners[RUNNER_SLOT_BATTER].position.x = g_Batter.batterPos.x;
    g_Runners[RUNNER_SLOT_BATTER].position.z = g_Batter.batterPos.z;
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        if (runner->rosterID >= 0) {
            runner->runnerStatus = RUNNER_STATUS_ON_FIELD;
            g_RunningLogic.runnersAtStartOfPlayMask |= RUNNER_BIT(i);
            g_RunningLogic.runnersOnFieldMask |= RUNNER_BIT(i);
            g_RunningLogic.nOffensivePlayersOnField++;
        } else {
            runner->runnerStatus = RUNNER_STATUS_NONE;
        }
        runner->baseStandingOn = -1;
        runner->currentBase = i;
        runner->nextBase = (i + 1) & 3;
        runner->tagUpStatus = TAG_UP_TYPE_NONE;
        runner->movementRestrictions = RUNNER_RESTRICTION_NONE;
        runner->unused_AIBaseHoldFlag = 0;
        runner->outType = OUT_TYPE_NONE;
        runner->forceOutCd = FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE;
        runner->countsTowardRBI = TRUE;
        runner->steal_forcedBaseToGoToOnWalk = STEAL_FORCED_BASE_NONE;
        runner->framesSinceStealStarted = 0;
        runner->batterStayInBattersBoxReason = BATTER_STAY_REASON_NONE;
        runner->baseOfFailedBodyCheck = -1;
        runner->timeStandingOnBase = 0;
        runner->framesSinceOut = 0;
        runner->baseNumberEarned_NotIncludingFieldersChoice = -1;
        runner->stealingStatus = STEALING_STATUS_NONE;
        runner->framesSinceStealInput = 0;
        runner->aiCommittedBase = -1;
        runner->unused_const_1 = 1;
        runner->stamina = runnerTimingConsts[VIDEO_RATE].maxStamina;
        runner->staminaMult = 1.0f;
        runner->accelerationStaminaEffect = 1.0f;
        runner->accelerationStaminaEffectWhileChangingDirection = 1.0f;
        if (i == 0) {
            runner->runningAngle = 3.1415927f;
        }
        if (i >= 1) {
            runner->runningAngle = baseFacingAngles[i].toNextBase;
        }
        runner->distanceFromBall = VEC_DISTANCE_XZ(&g_Ball.ballPosition, &runner->position);
        runner->groundVelocity[0] = 0.0f;
        runner->groundVelocity[1] = 0.0f;
        runner->groundVelocity[2] = 0.0f;
        runner->groundVelocity[3] = 0.0f;
        runner->acceleration = 0.0f;
        runner->percentRanPerFrame = 0.0f;
        runner->baseReachMargin_backwards = 0.03f;
        runner->baseReachMargin_forwards = 0.03f;
        runner->roundingStrengthPercent = 0.0f;
        runner->mashVeloAdjustment = 0.0f;
        runner->mashPercent = 0.0f;
        runner->actionFrames_countUp = 0;
        runner->actionFrames_countDown = 0;
        runner->unused_always0 = 0;
        runner->framesSinceLastDirectionChange = 0;
        runner->slideHomeFrames_CountDown = 0;
        runner->runningDirectionDesired = RUNNER_MOVEMENT_NONE;
        runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_NONE;
        runner->runningDirectionCode = RUNNER_MOVEMENT_NONE;
        runner->offsetFromNormalRunningPathInd = FALSE;
        runner->actionCode = RUNNER_ACTION_NONE;
        runner->actionStage = RUNNER_ACTION_STAGE_NONE;
        runner->forceOutType_unsed = 0;
        runner->baseRoundingState = BASE_ROUNDING_STATE_NONE;
        runner->overrun1BDoneChecking = 0;
        runner->overrun1BStage = OVERRUN_STAGE_NONE;
        runner->overrun1BInd = FALSE;
        runner->overrunBaseStage = OVERRUN_STAGE_NONE;
        runner->offsetPositionForRoundingInd = FALSE;
        runner->roundingInitiaializedInd = FALSE;
        runner->runningToDugoutInd = 0;
        runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_NONE;
        runner->turnaroundCode = TURNAROUND_CODE_NONE;
        runner->turningAroundInd = FALSE;
        runner->mashHoldFramesLeft = 0;
        runner->advanceTwoRunnersInSameBaselineTimer = 0;
        runner->advanceTwoRunnersInSameBaselineCount = 0;
        runner->scoredOnDeadBall = 0;
        if (runner->rosterID >= 0) {
            runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
        }
        runner->runnerDirectionCode_stored = runner->runningDirectionCode;
        if (runner->leadOffStatus == LEADOFF_STATUS_NONE) {
            if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING) {
                runner->leadOffStatus = LEADOFF_STATUS_NONE;
            } else {
                runner->leadOffStatus = LEADOFF_STATUS_LEADING_OFF;
            }
            runner->leadoffDurationFrames = 0;
            runner->leadOffTotalFrameCountDown = FRAMES(45);
            running_placeRunnerOnBase(i, i);
        }
    }
    g_AiLogic.aiMashPressesRemaining =
        aiMashConsts[VIDEO_RATE][g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome]].presses;
    g_AiLogic.aiMashCooldownFrames = 0;
    g_RunningLogic.nOffensivePlayersAtStartOfPlay = g_RunningLogic.nOffensivePlayersOnField;
    g_RunningLogic.runnersInScoringPosition = 0;
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) {
        g_RunningLogic.runnersInScoringPosition = 1;
    }
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_SECOND) {
        g_RunningLogic.runnersInScoringPosition++;
    }
    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_NONE) {
            g_Runners[i].forcedToAdvanceInd = FALSE;
        } else if (g_Runners[i - 1].forcedToAdvanceInd != FALSE) {
            g_Runners[i].forcedToAdvanceInd = TRUE;
        } else {
            g_Runners[i].forcedToAdvanceInd = FALSE;
        }
    }
    g_Runners[RUNNER_SLOT_BATTER].forcedToAdvanceInd = TRUE;
    g_Runners[RUNNER_SLOT_BATTER].unused_batterRunnerInd = 1;
    g_Runners[RUNNER_SLOT_BATTER].battingHand = g_Batter.batterHand;
    g_Runners[RUNNER_SLOT_BATTER].runnerDidntReachOnError = 1;
    g_Runners[RUNNER_SLOT_BATTER].pitcherWhoLetRunnerOnBase =
        g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
    g_Runners[RUNNER_SLOT_BATTER].batterStayInBattersBoxReason = BATTER_STAY_REASON_NOT_IN_PLAY;
    g_Runners[RUNNER_SLOT_BATTER].position.x = g_Batter.batterPos.x;
    g_Runners[RUNNER_SLOT_BATTER].position.y = 0.0f;
    g_Runners[RUNNER_SLOT_BATTER].position.z = g_Batter.batterPos.z;
    g_Runners[RUNNER_SLOT_BATTER].positionStored.x = g_Runners[RUNNER_SLOT_BATTER].position.x;
    g_Runners[RUNNER_SLOT_BATTER].positionStored.y = g_Runners[RUNNER_SLOT_BATTER].position.y;
    g_Runners[RUNNER_SLOT_BATTER].positionStored.z = g_Runners[RUNNER_SLOT_BATTER].position.z;
    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        g_Runners[i].positionStored.x = g_Runners[i].position.x;
        g_Runners[i].positionStored.y = g_Runners[i].position.y;
        g_Runners[i].positionStored.z = g_Runners[i].position.z;
    }
    if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
        g_RunningLogic.batterFramesToFirst = (int)(28.0f / g_Runners[RUNNER_SLOT_BATTER].maximumBaseVelocity) + 0x23;
    } else {
        g_RunningLogic.batterFramesToFirst = (int)(26.5f / g_Runners[RUNNER_SLOT_BATTER].maximumBaseVelocity) + 0x23;
    }
    g_RunningLogic.batterFramesToFirst += 0x14;
    g_Batter.runnersOnBase = 0;
    g_Batter.chemLinksOnBase = 0;
    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].rosterID >= 0 &&
            calculateChemistry(g_GameLogic.teamBatting, g_Batter.charID, g_Runners[i].charID) >= chemThresholds[3]) {
            g_Batter.chemLinksOnBase++;
            g_Batter.runnersOnBase |= 1 << (i - 1);
        }
    }
}

// .text:0x0008911C size:0x20 mapped:0x806C81B0
void running_cancelLeadoffs(void) {
    g_Runners[RUNNER_SLOT_BATTER].leadOffStatus = LEADOFF_STATUS_NONE;
    g_Runners[RUNNER_SLOT_FROM_FIRST].leadOffStatus = LEADOFF_STATUS_NONE;
    g_Runners[RUNNER_SLOT_FROM_SECOND].leadOffStatus = LEADOFF_STATUS_NONE;
    g_Runners[RUNNER_SLOT_FROM_THIRD].leadOffStatus = LEADOFF_STATUS_NONE;
}

// .text:0x00089028 size:0xF4 mapped:0x806C80BC
void running_initLiveBallWithoutContact(void) {
    InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_FIRST];
    int i;

    running_cancelLeadoffs();
    for (i = 1; i < RUNNER_SLOT_COUNT; i++, runner++) {
        runner->unused_batterRunnerInd = 0;
        runner->tagUpStatus = TAG_UP_TYPE_NONE;
        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
            runnerAI_setRunningDirection(i, RUNNER_DIRECTION_REQUEST_ADVANCE);
        }
    }
    if (g_BallsStrikesOuts.balls >= BALLS_PER_WALK) {
        g_Runners[RUNNER_SLOT_BATTER].runnerStatus = RUNNER_STATUS_WALK_WHILE_STEALING;
    } else if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_4) {
        g_Runners[RUNNER_SLOT_BATTER].runnerStatus = RUNNER_STATUS_ON_FIELD;
        runnerAI_setRunningDirection(0, RUNNER_DIRECTION_REQUEST_ADVANCE);
    } else {
        g_Runners[RUNNER_SLOT_BATTER].runnerStatus = RUNNER_STATUS_SCORED_DEAD_BALL;
    }
}

// .text:0x00088F98 size:0x90 mapped:0x806C802C
void running_initRunnersOnContact(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (i == RUNNER_SLOT_BATTER) {
            runnerAI_setRunningDirection(i, RUNNER_DIRECTION_REQUEST_ADVANCE);
        }
        if (i == RUNNER_SLOT_BATTER) {
            g_Runners[i].unused_batterRunnerInd = 1;
        } else {
            g_Runners[i].unused_batterRunnerInd = 0;
            if (g_BallsStrikesOuts.storedOuts < TAG_UP_OUTS_LIMIT) {
                g_Runners[i].tagUpStatus = TAG_UP_TYPE_PENDING;
            } else {
                g_Runners[i].tagUpStatus = TAG_UP_TYPE_NONE;
            }
        }
    }
}

// .text:0x00088D88 size:0x210 mapped:0x806C7E1C
void running_recordOut(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int i;

    if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING && !g_GameLogic.EventTriggers_EndOfGame &&
        runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
        if (g_GameLogic.freeFieldingPracticeInd == FALSE) {
            g_BallsStrikesOuts.outs++;
        } else if ((g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING && g_Practice.practiceLevel == FIELDING_PRACTICE_LEVEL_GET_OUT) ||
                   g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_FIELDING || g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BAT_AND_RUNNING) {
            g_BallsStrikesOuts.outs++;
        }

#if VERSION >= VERSION_JP // the demos have no banner for a bunt strikeout
        if (g_Ball.buntInd != FALSE && g_BallsStrikesOuts.strikes >= STRIKES_PER_OUT) {
            QueueTextToDisplay(HUD_BANNER_BUNT_STRIKEOUT, 0);
        } else
#endif
        if (runner->fractionalBasesRan >= 3.8f && g_Ball.baseBallAndFielderAreOn == 0) {
            QueueTextToDisplay(HUD_BANNER_OUT, 1);
        } else {
            QueueTextToDisplay(HUD_BANNER_OUT, 0);
        }

        for (i = 0; i < ARRAY_COUNT(g_BallsStrikesOuts.runnerIndexForEachOutThisPitch); i++) {
            if (g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[i] == -1) {
                g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[i] = runnerIdx;
                break;
            }
        }

        if (g_BallsStrikesOuts.outs == OUTS_PER_HALF_INNING) {
            if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                g_BallsStrikesOuts.forcedOutToEndInningInd = TRUE;
            } else {
                processScoreChanges(1);
            }
            endOfGameCheck(0);
            if (g_GameLogic.EventTriggers_EndOfGame != 0) {
                QueueTextToDisplay(HUD_BANNER_GAME_END, 0);
            } else {
                QueueTextToDisplay(HUD_BANNER_SIDE_OVER, 0);
            }
        }
        runner->runnerStatus = RUNNER_STATUS_OUT_DURING_PLAY;
    }
}

// .text:0x00088C24 size:0x164 mapped:0x806C7CB8
void running_endFrame(void) {
    running_updateBatterHoldAndVelocity();
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        ccs_updateRunnerAngles();
    } else {
        running_checkForOuts();
        running_updateForceStatus();
        running_updateCountsTowardRBI();
        running_updateRunnerAngles();
    }
    running_updateBasesEarned();
}

// .text:0x00088B18 size:0x10C mapped:0x806C7BAC
void running_updateForceStatus(void) {
    int i;
    int state = 0;

    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE && g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_4) {
        state = 1;
    }
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        if (runner->forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
            state = 2;
            continue;
        }
        runner->forceOutCd = FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE;
#if VERSION >= VERSION_JP // in the demos an infield fly still forces the runners
        if (g_Ball.AtBat_ContactResult < BALL_RESULT_TYPE_IN_AIR || g_FieldingLogic.infieldFlyIndicator != 0) {
#else
        if (g_Ball.AtBat_ContactResult < BALL_RESULT_TYPE_IN_AIR) {
#endif
            continue;
        } else if (state != 0) {
            if (runner->runnerStatus == RUNNER_STATUS_NONE) {
                state = 1;
            }
            if (state == 2 && runner->startingBase_baseAchieved == runner->currentBase) {
                runner->forceOutCd = -1;
            }
        } else if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
            if ((runner->baseStandingOn < 0 || runner->baseStandingOn != ((runner->startingBase_baseAchieved + 1) & 3)) &&
                runner->startingBase_baseAchieved == runner->currentBase) {
                runner->forceOutCd = FORCE_OUT_TYPE_FORCED_TO_ADVANCE;
            }
        } else {
            state = 1;
        }
    }
}

// .text:0x000889FC size:0x11C mapped:0x806C7A90
void running_updateCountsTowardRBI(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        s16 contactResult = g_Ball.AtBat_ContactResult;

        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            if ((contactResult == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.infieldFlyIndicator == 2) &&
                g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
                g_Runners[i].countsTowardRBI = FALSE;
            } else if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.ballState != BALL_STATE_HIT &&
                       (u16)contactResult > BALL_RESULT_TYPE_LANDED) {
                if (g_Runners[i].currentBase != BASE_HOME && g_Runners[i].currentBase < BASE_THIRD) {
                    g_Runners[i].countsTowardRBI = FALSE;
                }
            }
        }
    }
}

// .text:0x00088408 size:0x5F4 mapped:0x806C749C
void running_checkForOuts(void) {
    InMemRunnerType* runner;
    int i;

    if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
        s16 contact = g_Ball.AtBat_ContactResult;

        if (contact == BALL_RESULT_TYPE_LANDED || contact == BALL_RESULT_TYPE_FOUL || contact == BALL_RESULT_TYPE_FIELDED) {
            g_Runners[RUNNER_SLOT_BATTER].tagUpStatus = TAG_UP_TYPE_NONE;
            g_Runners[RUNNER_SLOT_FROM_FIRST].tagUpStatus = TAG_UP_TYPE_NONE;
            g_Runners[RUNNER_SLOT_FROM_SECOND].tagUpStatus = TAG_UP_TYPE_NONE;
            g_Runners[RUNNER_SLOT_FROM_THIRD].tagUpStatus = TAG_UP_TYPE_NONE;
        }
        if (contact != BALL_RESULT_TYPE_FOUL) {
            if (g_FieldingLogic.runnerBeingTargettedForOut >= 0 && g_FieldingLogic.runnerBeingTargettedForOut <= 3) {
                runner = &g_Runners[g_FieldingLogic.runnerBeingTargettedForOut];
            }

            if (contact == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.infieldFlyIndicator == 2) {
                running_recordOut(0);
                g_Runners[RUNNER_SLOT_BATTER].outType = OUT_TYPE_CAUGHT;
                if (g_Ball.fielderWhoGotFirstOut < 0) {
                    g_Ball.fielderWhoGotFirstOut = g_Ball.fielderWBallIndex;
                }
            }

            if (g_FieldingLogic.bodyCheckResult != BODY_CHECK_RESULT_NONE && g_FieldingLogic.fielderTagType == FIELDER_TAG_BASE_ON_SLIDE && runner->tagUpStatus != TAG_UP_TYPE_MUST_RETURN) {
                if (runner->baseOfFailedBodyCheck >= 0) {
                    s16 fielder;

                    running_recordOut(g_FieldingLogic.runnerBeingTargettedForOut);
                    runner->outType = OUT_TYPE_TAG;
                    g_FieldingLogic.runnerBeingTargettedForOut = -1;
                    g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
                    if (g_Ball.fielderWhoGotFirstOut < 0) {
                        fielder = g_Ball.fielderWithBallIndexStored2;
                        g_Ball.fielderWhoGotFirstOut = fielder;
                        if (fielder >= FIELDING_POSITION_LEFT_FIELD && runner->baseOfFailedBodyCheck == 0 && g_Ball.numberOfThrowsDuringPlay == 2 &&
                            g_Ball.timeSinceBallPickedUp < specialFielderActionConstants[VIDEO_RATE].bigPlayMaxHoldFrames) {
                            g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_BIG_PLAY;
                            g_FieldingLogic.bigPlayFielderIndex = fielder;
                            if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                                starMissionsQuantityBased(STAR_MISSION_EVENT_BIG_PLAY, g_Fielders[fielder].rosterLocation);
                            }
                        }
                    }
                    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                        if (g_Ball.throwingFielder >= 0 && g_FieldingLogic.lastThrowWasLaser != 0) {
                            starMissionsQuantityBased(STAR_MISSION_EVENT_LASER_THROW_OUT, g_Fielders[g_Ball.throwingFielder].rosterLocation);
                        }
                    }
                }
            } else if (g_FieldingLogic.fielderTagType >= FIELDER_TAG_RUNNING && g_FieldingLogic.fielderTagType <= FIELDER_TAG_STANDING &&
                       g_FieldingLogic.tagResult_1out_2safe == TAG_RESULT_SAFE) {
                if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                    running_recordOut(g_FieldingLogic.runnerBeingTargettedForOut);
                    runner->outType = OUT_TYPE_WHILE_TAGGING_UP;
                    g_FieldingLogic.runnerBeingTargettedForOut = -1;
                    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                        if (g_Ball.throwingFielder >= 0 && g_FieldingLogic.lastThrowWasLaser != 0) {
                            starMissionsQuantityBased(STAR_MISSION_EVENT_LASER_THROW_OUT, g_Fielders[g_Ball.throwingFielder].rosterLocation);
                        }
                    }
                } else if ((runner->baseStandingOn < 0 || runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) &&
                           (runner->actionStage == RUNNER_ACTION_STAGE_NONE || runner->actionFrames_countDown >= 15)) {
                    running_recordOut(g_FieldingLogic.runnerBeingTargettedForOut);
                    if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                        runner->forceOutCd = FORCE_OUT_TYPE_OUT_ON_FORCE;
                    }
                    runner->outType = OUT_TYPE_TAG;
                    g_FieldingLogic.runnerBeingTargettedForOut = -1;
                    if (g_Ball.fielderWhoGotFirstOut < 0) {
                        g_Ball.fielderWhoGotFirstOut = g_Ball.fielderWithBallIndexStored2;
                    }
                    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                        if (g_Ball.throwingFielder >= 0 && g_FieldingLogic.lastThrowWasLaser != 0) {
                            starMissionsQuantityBased(STAR_MISSION_EVENT_LASER_THROW_OUT, g_Fielders[g_Ball.throwingFielder].rosterLocation);
                        }
                    }
                }
                g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
                g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_NONE;
                g_FieldingLogic.ballHolderTargetBase = -1;
            }

            if (g_Ball.baseBallAndFielderAreOn >= 1 && g_Runners[g_Ball.baseBallAndFielderAreOn].tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                running_recordOut(g_Ball.baseBallAndFielderAreOn);
                g_Runners[g_Ball.baseBallAndFielderAreOn].outType = OUT_TYPE_WHILE_TAGGING_UP;
                if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                    if (g_Ball.throwingFielder >= 0 && g_FieldingLogic.lastThrowWasLaser != 0) {
                        starMissionsQuantityBased(STAR_MISSION_EVENT_LASER_THROW_OUT, g_Fielders[g_Ball.throwingFielder].rosterLocation);
                    }
                }
            }
        }
    }

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            SATURATING_INCREMENT(g_Runners[i].framesSinceOut);
        }
    }
}

#ifndef __MWERKS__
// BUG: without a fielder with the ball, the console reads in front of g_Fielders: the last byte of g_Runners[3].mashDecayPerFrame.
static u8 fielderWithBallBlocksForceOut(void) {
    union {
        f32 value;
        u32 bits;
    } decay;

    if (g_Ball.fielderWBallIndex >= 0) {
        return g_Fielders[g_Ball.fielderWBallIndex].always0_blocksForceOut;
    }
    decay.value = g_Runners[RUNNER_SLOT_COUNT - 1].mashDecayPerFrame;
    return decay.bits & 0xFF;
}
#endif

// .text:0x00088228 size:0x1E0 mapped:0x806C72BC
void running_beginFrame_checkForceOut(void) {
    if (g_Ball.baseBallAndFielderAreOn >= 0 && g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_IN_AIR &&
#if VERSION >= VERSION_JP // the demos also call force outs after a catch
        g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT &&
#endif
#ifdef __MWERKS__
        g_Fielders[g_Ball.fielderWBallIndex].always0_blocksForceOut == 0) {
#else
        fielderWithBallBlocksForceOut() == 0) {
#endif
        int index = (g_Ball.baseBallAndFielderAreOn + 3) & 3;

        if (g_Runners[index].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            running_recordOut(index);
            g_Runners[index].forceOutCd = FORCE_OUT_TYPE_OUT_ON_FORCE;
            g_Runners[index].outType = OUT_TYPE_FORCE;
            if (g_Ball.fielderWhoGotFirstOut < 0) {
                if (g_Ball.throwingFielder < 0) {
                    g_Ball.fielderWhoGotFirstOut = g_Ball.fielderWBallIndex;
                } else {
                    g_Ball.fielderWhoGotFirstOut = g_Ball.throwingFielder;
                    if (g_FieldingLogic.lastThrowWasLaser != 0 && !g_d_GameSettings.exhibitionMatchInd) {
                        if (scoutState.humanTeam == g_GameLogic.teamFielding) {
                            starMissionsQuantityBased(STAR_MISSION_EVENT_LASER_THROW_OUT, g_Fielders[g_Ball.throwingFielder].rosterLocation);
                        }
                    }
                    if ((s8)g_FieldingLogic.fielderActionBeingProcessed_prev > FIELDER_ACTION_NONE && g_FieldingLogic.bigPlayPotential != 0) {
                        g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_BIG_PLAY;
                        g_FieldingLogic.bigPlayFielderIndex = g_Ball.fielderWithBallIndexStored2;
                        if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                            starMissionsQuantityBased(STAR_MISSION_EVENT_BIG_PLAY, g_Fielders[g_Ball.fielderWithBallIndexStored2].rosterLocation);
                        }
                    }
                }
            }
        }
    }
}

// .text:0x00087E80 size:0x3A8 mapped:0x806C6F14
void running_updateRunnerAngles(void) {
    // Kept goto: the walking-angle code is shared by the normal game and Chain Chomp Sprint.
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        if (runner->runnerStatus != RUNNER_STATUS_NONE) {
            f32 angle = runner->runningAngle;
            f32 velocityAngle = atan2(-runner->velocity.x, -runner->velocity.y);

            if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                if (i == 0 && (runner->batterStayInBattersBoxReason == BATTER_STAY_REASON_NOT_IN_PLAY ||
                               (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT && g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_4))) {
                    angle = 3.1415927f;
                } else if (i == 0 && g_Batter.predictedHitOutcome != PREDICTED_HIT_OUTCOME_NONE &&
                           runner->batterStayInBattersBoxReason != BATTER_STAY_REASON_NONE) {
                    if (runner->groundVelocity[0] >= 0.01f) {
                        angle = velocityAngle;
                    } else {
                        angle = 3.1415927f;
                    }
                } else if (i == 0 &&
                           (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF ||
                            g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL) &&
                           g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
                    angle = 3.1415927f;
                } else if (runner->actionCode != RUNNER_ACTION_NONE) {
                    if (runner->actionStage == RUNNER_ACTION_STAGE_RECOVERING && runner->actionFrames_countDown <= 1) {
#ifdef __MWERKS__
                        angle = baseFacingAngles[runner->baseStandingOn].toNextBase;
#else
                        // Not on a base: the console reads in front of the table, overrunBaseStageFrames[2] and two bytes of padding.
                        angle = runner->baseStandingOn < 0 ? 0x1.2p-129f : baseFacingAngles[runner->baseStandingOn].toNextBase;
#endif
                    }
                } else if (runner->overrun1BStage >= OVERRUN_STAGE_SLOWDOWN) {
                    angle = atan2(-runner->velocity.x, -runner->velocity.z);
                } else if (runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE && runner->baseStandingOn >= 0) {
                    angle = atan2(-runner->velocity.x, -runner->velocity.z);
                } else if (runner->leadOffStatus == LEADOFF_STATUS_LEADING_OFF) {
                    angle = atan2(-runner->velocity.x, -runner->velocity.z);
                } else if (runner->runningToDugoutInd == 0) {
                    goto chainChompAngle; // needed to match
                } else if (runner->runningToDugoutInd == 2 && runner->slideHomeFrames_CountDown != 0) {
                    angle = runner->runningAngle;
                } else if (0.0f == runner->velocity.x) {
                    angle = runner->runningAngle;
                } else {
                    angle = atan2(-runner->velocity.x, -runner->velocity.z);
                }
            } else {
            chainChompAngle:
                if (runner->runningDirectionCode != RUNNER_MOVEMENT_NONE && runner->runningDirectionCode != RUNNER_MOVEMENT_STOPPED) {
                    if (runner->leadOffStatus == LEADOFF_STATUS_AT_FULL_LEAD) {
#ifdef __MWERKS__
                        angle = baseFacingAngles[runner->currentBase].toNextBase;
#else
                        // A runner who scored has base 4: the console reads behind the table, runnerSpeedCapMult.
                        angle = runner->currentBase == NUM_BASES ? runnerSpeedCapMult.normal : baseFacingAngles[runner->currentBase].toNextBase;
#endif
                    } else if (0.0f == runner->velocity.x && 0.0f == runner->velocity.z) {
                        angle = atan2(-runner->velocityStored.x, -runner->velocityStored.z);
                        if (runner->turningAroundInd == TRUE && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                            runner->acceleration > 0.0f) {
                            angle = radianAngleReduction(3.1415927f + angle);
                        }
                    } else {
                        angle = atan2(-runner->velocity.x, -runner->velocity.z);
                    }
                } else {
#ifdef __MWERKS__
                    angle = baseFacingAngles[runner->currentBase].toNextBase;
#else
                    // A runner who scored has base 4: the console reads behind the table, runnerSpeedCapMult.
                    angle = runner->currentBase == NUM_BASES ? runnerSpeedCapMult.normal : baseFacingAngles[runner->currentBase].toNextBase;
#endif
                }
            }
            runner->runningAngle = angle;
            if (g_Ball.ballZoneAwayFromHome != BALL_ZONE_IF_GRASS) {
                angle = atan2(-(g_Ball.ballPosition.x - runner->position.x),
                              -(g_Ball.ballPosition.z - runner->position.z));
            }
            runner->angleToBall = angle;
        }
    }
}

// .text:0x00087CC8 size:0x1B8 mapped:0x806C6D5C
void ccs_updateRunnerAngles(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        if (runner->runnerStatus != RUNNER_STATUS_NONE) {
            f32 angle = runner->runningAngle;
            f32 velocityAngle = atan2(-runner->velocity.x, -runner->velocity.y); // unused, left from running_updateRunnerAngles
            s8 player = g_Minigame.runnerPlayerIndexU8[i];

            if (g_Minigame.ccs.runnerChompHitState[player] == 1) {
                angle = radianAngleReduction(3.1415927410125732 + atan2(-runner->velocity.x, -runner->velocity.z));
            } else if (runner->runningDirectionCode != RUNNER_MOVEMENT_NONE && runner->runningDirectionCode != RUNNER_MOVEMENT_STOPPED) {
                if (0.0f == runner->velocity.x && 0.0f == runner->velocity.z) {
                    angle = atan2(-runner->velocityStored.x, -runner->velocityStored.z);
                    if (runner->turningAroundInd == TRUE && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                        runner->acceleration > 0.0f) {
                        angle = radianAngleReduction(3.1415927f + angle);
                    }
                } else {
                    angle = atan2(-runner->velocity.x, -runner->velocity.z);
                }
            } else if (0.0f == runner->percentTowardsNextBase) {
                angle = baseFacingAngles[runner->currentBase].idle;
            } else {
                angle = baseFacingAngles[runner->currentBase].toNextBase;
            }
            runner->runningAngle = angle;
            runner->angleToBall = angle;
        }
    }
}

// .text:0x00087AE8 size:0x1E0 mapped:0x806C6B7C
void running_updateBatterHoldAndVelocity(void) {
    InMemRunnerType* batter = &g_Runners[RUNNER_SLOT_BATTER];

    batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_NONE;
    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_NOT_IN_PLAY;
        } else if (g_Ball.framesSinceHit < 0) {
            batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_NOT_IN_PLAY;
        } else if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF || g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL ||
                   g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_3) {
            if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
                batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_NOT_IN_PLAY;
            }
        } else if (batter->outType == OUT_TYPE_NONE || batter->runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY) {
            if (g_Ball.framesSinceHit < batter->delayBeforeStartingToRun) {
                batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_WAIT_TO_RUN;
            } else if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_HOME_RUN && g_Ball.framesSinceHit < HOME_RUN_WATCH_FRAMES) {
                batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_WAIT_TO_RUN;
            } else if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FOUL || g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FOUL_BUNT) {
                batter->batterStayInBattersBoxReason = BATTER_STAY_REASON_FOUL;
            }
        }
    }
    g_Runners[RUNNER_SLOT_BATTER].velocity.x = g_Runners[RUNNER_SLOT_BATTER].position.x - g_Runners[RUNNER_SLOT_BATTER].positionStored.x;
    g_Runners[RUNNER_SLOT_BATTER].velocity.y = g_Runners[RUNNER_SLOT_BATTER].position.y - g_Runners[RUNNER_SLOT_BATTER].positionStored.y;
    g_Runners[RUNNER_SLOT_BATTER].velocity.z = g_Runners[RUNNER_SLOT_BATTER].position.z - g_Runners[RUNNER_SLOT_BATTER].positionStored.z;
    g_Runners[RUNNER_SLOT_FROM_FIRST].velocity.x = g_Runners[RUNNER_SLOT_FROM_FIRST].position.x - g_Runners[RUNNER_SLOT_FROM_FIRST].positionStored.x;
    g_Runners[RUNNER_SLOT_FROM_FIRST].velocity.y = g_Runners[RUNNER_SLOT_FROM_FIRST].position.y - g_Runners[RUNNER_SLOT_FROM_FIRST].positionStored.y;
    g_Runners[RUNNER_SLOT_FROM_FIRST].velocity.z = g_Runners[RUNNER_SLOT_FROM_FIRST].position.z - g_Runners[RUNNER_SLOT_FROM_FIRST].positionStored.z;
    g_Runners[RUNNER_SLOT_FROM_SECOND].velocity.x = g_Runners[RUNNER_SLOT_FROM_SECOND].position.x - g_Runners[RUNNER_SLOT_FROM_SECOND].positionStored.x;
    g_Runners[RUNNER_SLOT_FROM_SECOND].velocity.y = g_Runners[RUNNER_SLOT_FROM_SECOND].position.y - g_Runners[RUNNER_SLOT_FROM_SECOND].positionStored.y;
    g_Runners[RUNNER_SLOT_FROM_SECOND].velocity.z = g_Runners[RUNNER_SLOT_FROM_SECOND].position.z - g_Runners[RUNNER_SLOT_FROM_SECOND].positionStored.z;
    g_Runners[RUNNER_SLOT_FROM_THIRD].velocity.x = g_Runners[RUNNER_SLOT_FROM_THIRD].position.x - g_Runners[RUNNER_SLOT_FROM_THIRD].positionStored.x;
    g_Runners[RUNNER_SLOT_FROM_THIRD].velocity.y = g_Runners[RUNNER_SLOT_FROM_THIRD].position.y - g_Runners[RUNNER_SLOT_FROM_THIRD].positionStored.y;
    g_Runners[RUNNER_SLOT_FROM_THIRD].velocity.z = g_Runners[RUNNER_SLOT_FROM_THIRD].position.z - g_Runners[RUNNER_SLOT_FROM_THIRD].positionStored.z;
}

// .text:0x0008781C size:0x2CC mapped:0x806C68B0
void running_updateBasesEarned(void) {
    InMemRunnerType* runner;
    int i;

    g_RunningLogic.runnersOnFieldMask = 0;
    g_RunningLogic.runnersByCurrentBaseMask = 0;
    g_RunningLogic.nOffensivePlayersOnField = 0;
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        runner = &g_Runners[i];
        if (runner->percentTowardsNextBase > 0.2f) {
            runner->unused_AIBaseHoldFlag = 0;
        }
        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
            g_RunningLogic.runnersOnFieldMask |= RUNNER_BIT(i);
            g_RunningLogic.nOffensivePlayersOnField++;
            if (runner->currentBase <= BASE_THIRD) {
                g_RunningLogic.runnersByCurrentBaseMask |= RUNNER_BIT(runner->currentBase);
            }
        }
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
            runner->runnerStatus = RUNNER_STATUS_SCORED_DEAD_BALL;
        }
        if (runner->baseStandingOn >= 0) {
            SATURATING_INCREMENT(runner->timeStandingOnBase);
        } else {
            runner->timeStandingOnBase = 0;
        }
        runner->nextBase = (runner->currentBase + 1) & 3;
        if (runner->runnerStatus != RUNNER_STATUS_NONE) {
            VecSrcDst inVec;
            CollisionStruct outCollision;

            inVec.src.x = runner->position.x;
            inVec.src.y = -1.0f;
            inVec.src.z = runner->position.z;
            inVec.dst.x = runner->position.x;
            inVec.dst.y = 1.0f;
            inVec.dst.z = runner->position.z;
            runner->runnerTerrainUnderfoot = checkCollision(&inVec, &outCollision, 0, 0);
        }
    }
    if (g_Runners[RUNNER_SLOT_BATTER].baseNumberEarned_NotIncludingFieldersChoice == -1) {
        u8 ballState = g_Ball.ballState;
        u8 ballZone = g_Ball.ballZoneAwayFromHome;
        u32 caughtZone = (u8)g_Ball.ballZoneWhenCaught;
        u8 playOver = g_FieldingLogic.playOverInd;
        s16 base;
        int j;

        for (j = 0; j < 4; j++) {
            runner = &g_Runners[j];
            if ((ballState == BALL_STATE_HELD && ballZone <= 2) || caughtZone <= 1 || playOver != 0) {
                if (runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                    runner->baseNumberEarned_NotIncludingFieldersChoice = runner->currentBase;
                } else if (runner->runnerStatus != RUNNER_STATUS_NONE) {
                    base = runner->baseStandingOn;
                    if (base >= 0) {
                        runner->baseNumberEarned_NotIncludingFieldersChoice = base;
                    }
                }
            } else if (runner->runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                runner->baseNumberEarned_NotIncludingFieldersChoice = BASE_HOME;
            }
        }
    }
}

// .text:0x00087424 size:0x3F8 mapped:0x806C64B8
void running_beginFrame(void) {
    running_beginFrame_storeRunnerState();
    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT &&
        g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_BASERUNNING) {
        running_beginFrame_checkForceOut();
        running_updateStamina();
        running_beginFrame_updateTaggedStates();
    }
}

// .text:0x000872CC size:0x158 mapped:0x806C6360
void running_beginFrame_storeRunnerState(void) {
    int i;
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        if (runner->runnerStatus != RUNNER_STATUS_NONE) {
            runner->baseStandingOn_Stored = runner->baseStandingOn;
            runner->positionStored.x = runner->position.x;
            runner->positionStored.y = runner->position.y;
            runner->positionStored.z = runner->position.z;
            runner->velocityStored.x = runner->velocity.x;
            runner->velocityStored.y = runner->velocity.y;
            runner->velocityStored.z = runner->velocity.z;
            runner->fractionalBasesRan_stored = runner->fractionalBasesRan;
            runner->percentTowardsNextBase_stored = runner->percentTowardsNextBase;
            runner->runningDirectionDesired = RUNNER_MOVEMENT_NONE;
            runner->mashPressedThisFrame = FALSE;
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && g_BallsStrikesOuts.storedOuts < TAG_UP_OUTS_LIMIT &&
                runner->tagUpStatus == TAG_UP_TYPE_PENDING) {
                runner->tagUpStatus = TAG_UP_TYPE_MUST_RETURN;
                if (runner->baseStandingOn == runner->startingBase_baseAchieved) {
                    runner->tagUpStatus = TAG_UP_TYPE_NONE;
                }
            }
            if (runner->advanceTwoRunnersInSameBaselineTimer != 0) {
                runner->advanceTwoRunnersInSameBaselineTimer--;
                if (runner->advanceTwoRunnersInSameBaselineTimer == 0) {
                    runner->advanceTwoRunnersInSameBaselineCount = 0;
                }
            }
            if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                runner->leadOffStatus = LEADOFF_STATUS_NONE;
            }
        }
    }
    if (g_Ball.framesSinceHit != 1) {
        return;
    }
    if (g_Ball.maxYOfHit >= 5.0f) {
        if (g_Ball.landingSpotZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
            g_RunningLogic.liveBallInputDelayFrames = FRAMES(20) / 2;
        }
    }
}

// .text:0x000871BC size:0x110 mapped:0x806C6250
void running_updateStamina(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            int drain = 0;
            f32 ratio;

            if (g_Runners[i].groundVelocity[0] >= 0.1f) {
                drain = runnerTimingConsts[VIDEO_RATE].staminaDrainRunning;
            }
            if (g_Runners[i].turnaroundCode != TURNAROUND_CODE_NONE) {
                drain += runnerTimingConsts[VIDEO_RATE].staminaDrainTurnaround;
            }
            if (drain != 0) {
                g_Runners[i].stamina -= drain;
                if (g_Runners[i].stamina < 0) {
                    g_Runners[i].stamina = 0;
                }
            }
            ratio = 1.0f - (f32)g_Runners[i].stamina / (f32)runnerTimingConsts[VIDEO_RATE].maxStamina;
            g_Runners[i].staminaMult = 1.0f - runnerStaminaConsts.maxSpeedPenalty * ratio;
            g_Runners[i].accelerationStaminaEffect = 1.0f - runnerStaminaConsts.maxAccelPenalty * ratio;
            g_Runners[i].accelerationStaminaEffectWhileChangingDirection = 1.0f - runnerStaminaConsts.maxTurnAccelPenalty * ratio;
        }
    }
}

// .text:0x000870AC size:0x110 mapped:0x806C6140
void running_beginFrame_updateTaggedStates(void) {
    g_Runners[RUNNER_SLOT_BATTER].taggedState = RUNNER_TAGGED_NONE;
    g_Runners[RUNNER_SLOT_FROM_FIRST].taggedState = RUNNER_TAGGED_NONE;
    g_Runners[RUNNER_SLOT_FROM_SECOND].taggedState = RUNNER_TAGGED_NONE;
    g_Runners[RUNNER_SLOT_FROM_THIRD].taggedState = RUNNER_TAGGED_NONE;
    if (g_FieldingLogic.fielderTagType == FIELDER_TAG_RUNNING || g_FieldingLogic.fielderTagType == FIELDER_TAG_UNUSED_4) {
        s16 targetIdx = g_FieldingLogic.runnerBeingTargettedForOut;
        if (targetIdx >= 0) {
            InMemRunnerType* runner = &g_Runners[targetIdx];
            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                runner->taggedState = RUNNER_TAGGED_RUNNING;
            }
            if (g_FieldingLogic.framesRunnerIsOutBy < 5 && runner->actionCode != RUNNER_ACTION_NONE) {
                runner->taggedState = RUNNER_TAGGED_IN_ACTION;
#if VERSION < VERSION_JP // in the demos only a tag on a sliding runner counts for the star mission
                if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                    starMissionsQuantityBased(STAR_MISSION_EVENT_TAG, g_Fielders[g_Ball.fielderWBallIndex].rosterLocation);
                }
#endif
            }
#if VERSION >= VERSION_JP // the demos only count the tag on a runner in an action, above
            if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
                starMissionsQuantityBased(STAR_MISSION_EVENT_TAG, g_Fielders[g_Ball.fielderWBallIndex].rosterLocation);
            }
#endif
        }
    }
}

// .text:0x00086EF8 size:0x1B4 mapped:0x806C5F8C
void running_atBatSteals_checkForPerfect(void) {
    int i;

    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];

        if (runner->runnerStatus != RUNNER_STATUS_NONE && runner->stealingStatus != STEALING_STATUS_NONE) {
            if (runner->framesSinceStealInput < 254) {
                runner->framesSinceStealInput++;
            } else {
                runner->framesSinceStealInput = 255;
            }
            if (g_Pitcher.pitchTotalTimeCounter > 0 && runner->stealingStatus == STEALING_STATUS_REQUESTED) {
                if (g_Pitcher.pitchTotalTimeCounter == perfectStealWindowFrames[VIDEO_RATE][2]) {
                    int lo = *(s16*)&perfectStealWindowFrames[VIDEO_RATE][2];
                    int hi = perfectStealWindowFrames[VIDEO_RATE][2];

                    lo -= perfectStealWindowFrames[VIDEO_RATE][1];
                    hi -= perfectStealWindowFrames[VIDEO_RATE][0];
                    if (runner->framesSinceStealInput >= lo &&
                        runner->framesSinceStealInput <= hi) {
                        runner->stealingStatus = STEALING_STATUS_PERFECT_STEAL;
                        runner->leadOffStatus = LEADOFF_STATUS_NONE;
                        running_setDesiredDirection(i, RUNNER_MOVEMENT_FORWARDS);
                    }
                } else if (g_Pitcher.pitchTotalTimeCounter >= perfectStealWindowFrames[VIDEO_RATE][3]) {
                    runner->stealingStatus = STEALING_STATUS_NORMAL_STEAL;
                    runner->leadOffStatus = LEADOFF_STATUS_NONE;
                    running_setDesiredDirection(i, RUNNER_MOVEMENT_FORWARDS);
                }
            }
            // Once the runner starts their steal, set forced base on walk, then track steal frames.
            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && runner->steal_forcedBaseToGoToOnWalk == STEAL_FORCED_BASE_NONE) {
                    int k;
                    BOOL allBasesBeforeOccupied = TRUE;

                    for (k = 1; k < i; k++) {
                        if (g_Runners[k].runnerStatus == RUNNER_STATUS_NONE) {
                            allBasesBeforeOccupied = FALSE;
                        }
                    }
                    if (allBasesBeforeOccupied) {
                        runner->steal_forcedBaseToGoToOnWalk = i + 1;
                    } else {
                        runner->steal_forcedBaseToGoToOnWalk = STEAL_FORCED_BASE_UNFORCED;
                    }
                }
                if (runner->steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                    SATURATING_INCREMENT(runner->framesSinceStealStarted);
                }
            }
        }
    }
}

// .text:0x00086DFC size:0xFC mapped:0x806C5E90
void running_liveBall_clearStealing(void) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];

        if (runner->runnerStatus != RUNNER_STATUS_NONE) {
            // If a steal is pending when a pickoff is initiated, this begins the steal.
            if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF && runner->stealingStatus != STEALING_STATUS_NONE &&
                runner->rosterID >= 0) {
                runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
            }
            runner->stealingStatus = STEALING_STATUS_NONE;
        }
    }
}

// .text:0x0008679C size:0x660 mapped:0x806C5830
void running_updateMovementRestrictions(void) {
    int precedingRunnerNum = -1;
    f32 precedingFrac = -1.0f;
    int runnerNum;
    int i;
    InMemRunnerType* runner;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        g_Runners[i].movementRestrictions_stored = g_Runners[i].movementRestrictions;
        g_Runners[i].movementRestrictions = RUNNER_RESTRICTION_NONE;
    }

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        return;
    }

    for (runnerNum = RUNNER_SLOT_COUNT - 1; runnerNum >= 0; runnerNum--) {
        runner = &g_Runners[runnerNum];

        if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD) {
            continue;
        }
        if (runnerNum == 1 && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT &&
            g_FieldingLogic.infieldFlyIndicator == 0 && g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE &&
            runner->fractionalBasesRan <= 1.2f && g_Ball.framesSinceHit >= 1) {
            // Let the runner return if a fly ball will land near first within two seconds.
            if (!(g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.framesUntilBallHitsGround < 120 &&
                  VEC_DISTANCE_XZ(&base_MoundCoordinates[COVER_LOCATION_FIRST],
                                  &g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot) < 10.0f) &&
                g_Batter.predictedHitOutcome != PREDICTED_HIT_OUTCOME_FOUL &&
                g_Runners[RUNNER_SLOT_BATTER].runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY) {
                runner->movementRestrictions |= RUNNER_RESTRICTION_NO_BACKWARD;
                if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS &&
                    runner->tagUpStatus != TAG_UP_TYPE_NONE) {
                    runner->movementRestrictions |= RUNNER_RESTRICTION_RESUME_TAG_UP;
                }
            }
        } else if (runnerNum == RUNNER_SLOT_BATTER && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR &&
                   g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                   g_Runners[RUNNER_SLOT_FROM_FIRST].fractionalBasesRan < 2.0f && g_Runners[RUNNER_SLOT_FROM_FIRST].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
            // Prevent batter-runner from advancing to 2B if runner-1 is running backwards to 1B.
            runner->movementRestrictions |= RUNNER_RESTRICTION_NO_FORWARD;
        } else if (precedingFrac < 0.0f) {
            if (runner->fractionalBasesRan >= 3.75f &&
                g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_BASERUNNING && g_BallsStrikesOuts.storedOuts < TAG_UP_OUTS_LIMIT) {
                // Prevent furthest runner from crossing home if < 2 outs and a fly out is possible.
                if (runner->tagUpStatus != TAG_UP_TYPE_NONE) {
                    runner->movementRestrictions |= RUNNER_RESTRICTION_NO_CROSSING_PLATE;
                } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR ||
                           g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
                    runner->movementRestrictions |= RUNNER_RESTRICTION_NO_CROSSING_PLATE;
                }
            }
        } else {
            // Keep runners 0.3 bases apart. A runner who must tag up can resume when the gap opens.
            InMemRunnerType* preceding = &g_Runners[precedingRunnerNum];
            f32 gap = precedingFrac - runner->fractionalBasesRan;

            if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                gap -= 0.15f;
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
                gap -= 0.1f;
            }
#if VERSION >= VERSION_JP // the demos don't look at which way the runner ahead goes
            if (preceding->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                gap -= 0.05f;
            }
#endif
#if VERSION >= VERSION_JP // the demos add this also when the runner ahead stands on a base
            if (runner->currentBase != preceding->currentBase && preceding->baseStandingOn < 0) {
#else
            if (runner->currentBase != preceding->currentBase) {
#endif
                gap -= DEMO_VALUE(0.1f, 0.15f);
            }
            if (gap < 0.3f) {
                runner->movementRestrictions |= RUNNER_RESTRICTION_NO_FORWARD;
                g_Runners[precedingRunnerNum].movementRestrictions |= RUNNER_RESTRICTION_NO_BACKWARD;
                if (preceding->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS &&
                    preceding->tagUpStatus != TAG_UP_TYPE_NONE &&
                    (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR ||
                     g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT)) {
                    preceding->movementRestrictions |= RUNNER_RESTRICTION_RESUME_TAG_UP;
                }
                if (preceding->percentTowardsNextBase < 0.5f && preceding->baseStandingOn == -1 &&
                    runner->percentTowardsNextBase > 0.5f && runner->baseStandingOn == -1) {
                    if (preceding->distToCurrentBase <= runner->distToNextBase) {
                        if (preceding->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS &&
                            runner->baseStandingOn == -1) {
                            preceding->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_BACKWARD;
                        } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                                   preceding->baseStandingOn == -1) {
                            preceding->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_FORWARD;
                        } else if (runner->baseStandingOn == -1) {
                            preceding->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_BACKWARD;
                        } else if (preceding->baseStandingOn == -1) {
                            runner->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_FORWARD;
                        }
                    } else {
                        if (preceding->tagUpStatus != TAG_UP_TYPE_NONE && runner->baseStandingOn == -1) {
                            preceding->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_BACKWARD;
                        } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                                   preceding->baseStandingOn == -1) {
                            runner->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_FORWARD;
                        } else if (preceding->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS &&
                                   runner->baseStandingOn == -1) {
                            preceding->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_BACKWARD;
                        } else if (preceding->baseStandingOn == -1) {
                            runner->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_FORWARD;
                        } else if (runner->baseStandingOn == -1) {
                            preceding->movementRestrictions &= 0xFF & ~RUNNER_RESTRICTION_NO_BACKWARD;
                        }
                    }
                }
            }
        }
        precedingFrac = runner->fractionalBasesRan;
        precedingRunnerNum = runnerNum;
    }

    // Hold a third runner out of a baseline that already contains two runners.
    for (i = 0; i <= 1; i++) {
        int j;
        s16 nextBase;
        s16 count = 0;

        runner = &g_Runners[i];
        nextBase = runner->currentBase + 1;

        if (nextBase <= BASE_THIRD && !(runner->percentTowardsNextBase < 0.75f)) {
            for (j = i + 1; j < RUNNER_SLOT_COUNT; j++) {
                if (g_Runners[j].runnerStatus == RUNNER_STATUS_ON_FIELD && nextBase == g_Runners[j].currentBase) {
                    count++;
                }
            }
            if (count >= 2) {
                runner->movementRestrictions |= RUNNER_RESTRICTION_NO_FORWARD;
            }
        }
    }
}

// .text:0x00086118 size:0x684 mapped:0x806C51AC
int runnerAI_gradeHitDropChance(void) {
    int bestTime = 9999;
    int bestFrame = 0;
#if VERSION >= VERSION_JP // the demos don't look at the reach of the fielder who gets there first
    int bestFielder = -1;
#endif
    int frame;
    int i;
    int j;
    int diff;

    if (g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.maxYOfHit < 3.5f && g_Ball.framesSinceHit <= 45 &&
        g_Ball.Hit_HorizontalPower > 80) {
        for (i = 2; i < 6; i++) {
            if (g_Fielders[i].groundDistanceFromBall < 2.0f &&
                g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > g_Fielders[i].distanceFromHomePlate) {
                return 2;
            }
        }
        return 7;
    }

    if ((g_Ball.physicsSubstruct.velocity.y < 0.0f && g_Ball.ballPosition.y < 2.0f) ||
        g_Ball.maxYOfHit < 2.0f) {
        f32 dx = g_Ball.ballPosition.x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        f32 dz = g_Ball.ballPosition.z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        f32 sqx;
        f32 sqz;

        sqx = dx * dx;
        sqz = dz * dz;
        dolsqrtf2(sqx + sqz);
        frame = 1;
    } else {
        f32 dx;
        f32 dz;
        f32 sqx;
        f32 sqz;

        for (frame = g_Ball.framesUntilBallHitsGround; frame > 0; frame -= 5) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y >= 2.0f) {
                frame++;
                for (j = 0; j < 5; j++) {
                    if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < 2.0f) {
                        break;
                    }
                }
                break;
            }
        }
        if (frame < 1) {
            frame = 1;
        }
        dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        sqx = dx * dx;
        sqz = dz * dz;
        dolsqrtf2(sqx + sqz);
    }

    i = 1;
    if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 25.0f && g_Ball.hangtimeOfHit > 30 &&
        g_Ball.maxYOfHit > 3.0f) {
        i = 0;
    }
    if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 18.0f && g_Ball.hangtimeOfHit > 30 &&
        g_Ball.maxYOfHit > 4.0f) {
        i = 0;
    }

    if (g_Ball.maxYOfHit <= 3.0f) {
        int nearFielder = -1;

        for (; i < 6; i++) {
            u8 movementCode = g_FieldingLogic.fielderAutoMovementCode[i];

            if (movementCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || movementCode == FIELDER_MOVEMENT_CODE_SELECTED || movementCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
                if (g_Fielders[i].groundDistanceFromBall < 3.0f &&
                    g_Ball.physicsSubstruct.hitLandingSpotDistFromHome + 3.0f > g_Fielders[i].distanceFromHomePlate) {
#if VERSION >= VERSION_JP // the demos don't look at the fielder's reach
                    if (g_Fielders[i].groundDistanceFromBall < 1.5f * g_Fielders[i].hitbox[0]) {
                        return 1;
                    }
#endif
                    if (g_Fielders[i].distanceFromHomePlate >
                        1.5f * g_Fielders[i].groundDistanceFromBall + g_Ball.ballDistanceFromHome) {
                        return 1;
                    }
                }
                if (g_Fielders[i].groundDistanceFromBall < 5.0f &&
                    2.0f + g_Ball.ballDistanceFromHome < g_Fielders[i].distanceFromHomePlate &&
                    5.0f + g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > g_Fielders[i].distanceFromHomePlate) {
                    nearFielder = i;
                }
            }
        }
        if (nearFielder >= 0) {
            return 3;
        }
        return 5;
    }

    for (; i < PLAYERS_PER_TEAM; i++) {
        u8 movementCode = g_FieldingLogic.fielderAutoMovementCode[i];

        if (movementCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || movementCode == FIELDER_MOVEMENT_CODE_SELECTED || movementCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            if (g_Fielders[i].groundDistanceFromBall < 3.0f &&
                g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > g_Fielders[i].distanceFromHomePlate) {
                int time = fRunningTimeToDestination(i, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                                          g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) -
                           10;

                if (bestTime > time) {
                    bestTime = time;
                    bestFrame = frame;
                    if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist > 1.0f + g_Fielders[i].distanceFromHomePlate) {
                        bestTime = time + 15;
                    }
                }
#if VERSION >= VERSION_JP // the demos don't look at the reach of the fielder who gets there first
                bestFielder = i;
#endif
            } else {
                int landingTime = fRunningTimeToDestination(i, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                                 g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z) -
                                  10;
                int time = fRunningTimeToDestination(i, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                                          g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) -
                           10;

                if (landingTime < time) {
                    if (bestTime > landingTime) {
                        bestFrame = g_Ball.framesUntilBallHitsGround;
                        bestTime = landingTime + 3;
                    }
                } else if (bestTime > time) {
                    bestTime = time;
                    bestFrame = frame;
                }
            }
        }
    }

    diff = bestTime - bestFrame;
    if (g_GameLogic.autoRunningInd[g_GameLogic.battingTeamIsHome] != FALSE) {
        diff += runnerAIDropGradeAdjust[g_GameLogic.runnerAIInd[g_GameLogic.battingTeamIsHome]];
    }

    if (bestTime <= 0) {
        return 0;
    }
    if (g_Ball.wallClearanceLevel != WALL_CLEARANCE_NONE && diff < 5) {
        return 3;
    }
    if (diff < -60) {
        return 0;
    }
    if (diff < -30) {
        return 1;
    }
    if (diff < -5) {
        return 2;
    }
    if (diff < 8) {
        if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 40.0f) {
            if (diff <= 5) {
                return 3;
            }
        } else {
            return 3;
        }
    }
#if VERSION >= VERSION_JP // the demos don't look at how high the ball is
    if (bestFielder >= 0 && g_Ball.ballPosition.y < g_Fielders[bestFielder].hitbox[6]) {
        return 3;
    }
#endif
    if (diff < 20) {
        return 4;
    }
    if (diff < 40) {
        return 5;
    }
    return (diff < 90) ? 6 : 7;
}

// .text:0x0008604C size:0xCC mapped:0x806C50E0
int runnerAI_getFastestFielderToBall(int* outFielder) {
    int i;
    int best = 9999;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        u8 movementCode = g_FieldingLogic.fielderAutoMovementCode[i];

        if (movementCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || movementCode == FIELDER_MOVEMENT_CODE_SELECTED || movementCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            int frame = 1;
            int time;

            do {
                time = fRunningTimeToDestination(i, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                                      g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);
                if (time < frame + 15) {
                    break;
                }
                frame += 5;
            } while (frame < 120);

            if (frame >= 120) {
                if (best >= 120) {
                    best = 120;
                }
            } else if (best > time) {
                best = time;
                *outFielder = i;
            }
        }
    }
    return best;
}

// .text:0x00085EF4 size:0x158 mapped:0x806C4F88
void runnerAI_setRunningDirection(int runnerIdx, int actionCode) {
    s16 baseOn;
    u8 currentBase;
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD) {
        return;
    }
    if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN && actionCode != RUNNER_DIRECTION_REQUEST_BACK) {
        return;
    }
    if (runner->actionCode != RUNNER_ACTION_NONE && runner->actionStage != RUNNER_ACTION_STAGE_NONE) {
#if VERSION >= VERSION_JP // the demos leave the base as it was
        if (runner->actionInForwardDirectionInd == TRUE) {
            runner->baseRunningTowards = runner->nextBase;
        } else {
            runner->baseRunningTowards = runner->currentBase;
        }
#endif
        return;
    }
    if (actionCode == RUNNER_DIRECTION_REQUEST_ADVANCE) {
        runner->baseRunningTowards = runner->nextBase;
    }
    if (actionCode == RUNNER_DIRECTION_REQUEST_BACK) {
        currentBase = runner->currentBase;
        if (currentBase == BASE_HOME) {
            return;
        }
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && runner->baseStandingOn >= 0 && runner->tagUpStatus == TAG_UP_TYPE_NONE) {
            if (runner->baseRoundingState == BASE_ROUNDING_STATE_OVERRUN_1B) {
                return;
            }
            runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
            return;
        }
        baseOn = runner->baseStandingOn;
        if (baseOn >= 0) {
            if (baseOn == BASE_FIRST) {
                return;
            }
            if (runnerIdx == RUNNER_SLOT_BATTER) {
                return;
            }
            if (runner->tagUpStatus == TAG_UP_TYPE_NONE) {
                return;
            }
            runner->baseRunningTowards = (baseOn + NUM_BASES - 1) & (NUM_BASES - 1);
        } else {
            runner->baseRunningTowards = currentBase;
        }
    }
    if (actionCode == RUNNER_DIRECTION_REQUEST_STOP && runnerIdx == RUNNER_SLOT_BATTER && runner->currentBase == BASE_HOME) {
        return;
    }
    if (actionCode == RUNNER_DIRECTION_REQUEST_STOP) {
        runner->runningDirectionDesired = RUNNER_MOVEMENT_STOPPED;
        return;
    }
    if (actionCode == RUNNER_DIRECTION_REQUEST_ADVANCE) {
        runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
        return;
    }
    runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
}

// .text:0x00085CB0 size:0x244 mapped:0x806C4D44
void runnerAI_startSteals(void) {
    int i;

    if (g_Ball.pitchHangtimeCounter <= 30 && g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_WINDUP) {
        if (g_BallsStrikesOuts.outs == OUTS_PER_HALF_INNING - 1 && g_BallsStrikesOuts.GameControls_StrikeBallBitVector == 0x23) {
            for (i = 1; i <= RUNNER_SLOT_COUNT - 1; i++) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_NONE) {
                    return;
                }
                if (g_Pitcher.pitchTotalTimeCounter >= g_AiLogic.batterAIStealingStartFrame) {
                    runnerAI_requestRunningDirection(i, RUNNER_DIRECTION_REQUEST_ADVANCE);
                }
            }
        } else if (g_AiLogic.batterAIStealIndicator != 0) {
            for (i = 1; i <= 2; i++) {
                if (g_Pitcher.pitchTotalTimeCounter >= g_AiLogic.batterAIStealingStartFrame) {
                    if (g_Runners[i].stealingStatus == STEALING_STATUS_NONE) {
                        if (g_AiLogic.batterAIStealingStartFrame < perfectStealWindowFrames[VIDEO_RATE][2]) {
                            g_Runners[i].stealingStatus = STEALING_STATUS_PERFECT_STEAL;
                        } else {
                            g_Runners[i].stealingStatus = STEALING_STATUS_NORMAL_STEAL;
                        }
                        g_Runners[i].leadOffStatus = LEADOFF_STATUS_NONE;
                    }
                    runnerAI_requestRunningDirection(i, RUNNER_DIRECTION_REQUEST_ADVANCE);
                }
            }
        } else if (g_AiLogic._74 == 2 && g_Pitcher.pitchTotalTimeCounter >= g_AiLogic.batterAIStealingStartFrame) {
            runnerAI_requestRunningDirection(3, RUNNER_DIRECTION_REQUEST_ADVANCE);
        }
    }
}

// .text:0x00085C44 size:0x6C mapped:0x806C4CD8
void runnerAI_requestRunningDirection(int runnerIdx, long actionCode) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->baseRoundingState != BASE_ROUNDING_STATE_OVERRUN_1B || runner->overrun1BStage < OVERRUN_STAGE_SLOWDOWN || actionCode == RUNNER_DIRECTION_REQUEST_ADVANCE) {
        if (actionCode == RUNNER_DIRECTION_REQUEST_BACK && runner->startingBase_baseAchieved == runner->baseStandingOn) {
            actionCode = RUNNER_DIRECTION_REQUEST_STOP;
        }
        runnerAI_setRunningDirection(runnerIdx, actionCode);
    }
}

// .text:0x00085A70 size:0x1D4 mapped:0x806C4B04
int runnerAI_getRundownDirection(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int nextBase;
    int currentBase;
    int framesToNext;
    int framesToCurrent;
    u8 direction;
    int base;
    s16 target;
    s16 framesToNextBase;
    s16 framesToPreviousBase;
    int result;

    if (g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER && g_FieldingLogic.runnerChasingAfter != runnerIdx) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    if (runner->baseStandingOn >= 0) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }

    nextBase = runner->nextBase;
    currentBase = runner->currentBase;
    if (nextBase == g_FieldingLogic.tagChaseFromBase &&
        (g_FieldingLogic.ballHolderTargetBase == currentBase ||
         g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER)) {
        return RUNNER_DIRECTION_REQUEST_BACK;
    }
    if (currentBase == g_FieldingLogic.tagChaseFromBase &&
        (g_FieldingLogic.ballHolderTargetBase == nextBase ||
         g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER)) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }

    framesToNext = fRunningTimeToDestination(g_Ball.fielderWBallIndex, base_MoundCoordinates[nextBase].x,
                                                  base_MoundCoordinates[nextBase].z);
    framesToCurrent = fRunningTimeToDestination(g_Ball.fielderWBallIndex, base_MoundCoordinates[currentBase].x,
                                                     base_MoundCoordinates[currentBase].z);

    target = g_FieldingLogic.ballHolderTargetBase;
    framesToNextBase = runner->framesToNextBase;
    framesToPreviousBase = runner->framesToPreviousBase;
    if (target == BALL_HOLDER_TARGET_CHASE_RUNNER) {
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
            if (framesToNextBase < framesToNext) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
        result = RUNNER_DIRECTION_REQUEST_ADVANCE;
        if (framesToPreviousBase < framesToCurrent) {
            result = RUNNER_DIRECTION_REQUEST_BACK;
        }
        return result;
    }

    if (runner->distanceFromBall > 20.0f) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    direction = runner->runningDirectionCode;
    base = runner->currentBase;
    if (direction == RUNNER_MOVEMENT_FORWARDS || direction == RUNNER_MOVEMENT_STOPPED) {
        base = runner->nextBase;
    }
    if (base != target) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    if (direction == RUNNER_MOVEMENT_FORWARDS) {
        result = RUNNER_DIRECTION_REQUEST_BACK;
        if (framesToNextBase <= framesToNext) {
            result = RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        return result;
    }
    result = RUNNER_DIRECTION_REQUEST_ADVANCE;
    if (framesToPreviousBase <= framesToCurrent) {
        result = RUNNER_DIRECTION_REQUEST_BACK;
    }
    return result;
}

// .text:0x00085840 size:0x230 mapped:0x806C48D4
int runnerAI_checkRunnerAheadBlocking(int runnerIdx, int dropChanceGrade, int* decisions) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int nextBase = runner->nextBase;
    int i;

    if (nextBase == BASE_HOME) {
        return 0;
    }

    for (i = runnerIdx + 1; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* other = &g_Runners[i];

        if (other->runnerStatus != RUNNER_STATUS_ON_FIELD) {
            continue;
        }
        if (other->currentBase == runner->currentBase) {
            if (other->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE && other->overrunBaseStage == OVERRUN_STAGE_RETURN) {
                return 1;
            }
            if (other->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                return 1;
            }
            if (other->runningDirectionCode == RUNNER_MOVEMENT_STOPPED &&
                other->fractionalBasesRan - runner->fractionalBasesRan < 0.7f) {
                return 2;
            }
            if (g_Ball.ballState != BALL_STATE_HIT) {
                return 1;
            }
            if (runnerIdx == RUNNER_SLOT_BATTER && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR &&
                runner->fractionalBasesRan > 1.0f && dropChanceGrade <= 3 &&
                other->fractionalBasesRan < runner->fractionalBasesRan) {
                return 2;
            }
        }
        if (other->currentBase == runner->nextBase) {
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                if (g_Ball.hitPlayType <= HIT_PLAY_TYPE_INFIELD_POPUP && other->percentTowardsNextBase < 0.5f) {
                    if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && dropChanceGrade > 3) {
                        return 0;
                    }
                    if (other->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS ||
                        other->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
                        return 1;
                    }
                }
            } else if (other->percentTowardsNextBase < 0.5f && decisions[i] <= 0) {
                if (other->runningDirectionCode == RUNNER_MOVEMENT_STOPPED ||
                    other->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS ||
                    (other->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                     other->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS)) {
                    return 1;
                }
                if (other->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE && other->overrunBaseStage >= OVERRUN_STAGE_SLOWDOWN) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

// .text:0x00085744 size:0xFC mapped:0x806C47D8
void runnerAI_updateUnusedBaseHoldFlag(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->fractionalBasesRan > 0.2) {
        return;
    }
    if (runner->distanceFromBall < 20.0f && g_Ball.ballState == BALL_STATE_LOOSE) {
        runner->unused_AIBaseHoldFlag = 0;
    }

    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_MOUND_CUTOFF || g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF ||
        g_FieldingLogic.locationThrownTo == runner->currentBase) {
        if (runner->percentTowardsNextBase >= 0.125f && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
            g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_MID) {
            runner->unused_AIBaseHoldFlag = 0;
        }
    }

    if (runner->baseStandingOn < 0) {
        return;
    }
    if (runner->baseRoundingState != BASE_ROUNDING_STATE_ROUND_BASE) {
        return;
    }
    runner->unused_AIBaseHoldFlag = 1;
    if (0.0f == runner->groundVelocity[0]) {
        runner->unused_AIBaseHoldFlag = 0;
    }
}

// .text:0x00085074 size:0x6D0 mapped:0x806C4108
int runnerAI_flyBallDecision(int runnerIdx, int dropChanceGrade) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int nextBase = runner->nextBase;
    int currentBase = runner->currentBase;
    int frames;
    int result;

    if (g_Ball.pauseBallMovementWhenInPlant == 0 && g_Ball.hitTrajectory == HIT_TRAJECTORY_GROUNDER) {
        result = RUNNER_DIRECTION_REQUEST_BACK;
        if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            result = RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        return result;
    }

    if (g_BallsStrikesOuts.outs == OUTS_PER_HALF_INNING - 1) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }

    if (g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
        if (g_Ball.maxYOfHit >= 5.0f) {
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
        if (g_Ball.maxYOfHit < 2.0f && runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (dropChanceGrade <= 2) {
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
        if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        frames = g_Ball.framesUntilBallHitsGround +
                 estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                     g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z,
                                                     base_MoundCoordinates[nextBase].x,
                                                     base_MoundCoordinates[nextBase].z);
        return frames + 30 > runner->framesToNextBase ? RUNNER_DIRECTION_REQUEST_ADVANCE : RUNNER_DIRECTION_REQUEST_BACK;
    }

    if (dropChanceGrade >= 6) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if (dropChanceGrade >= 5 && g_Ball.wallClearanceLevel >= WALL_CLEARANCE_CLEARS && g_Ball.landingSpotZoneAwayFromHome < BALL_ZONE_OF_MID) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }

    if (runnerIdx == 3) {
        if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 63.0f) {
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
        if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 55.0f && dropChanceGrade <= 5) {
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
    }

    if (runnerIdx == 2 && dropChanceGrade <= 1) {
        f32 dx = base_MoundCoordinates[COVER_LOCATION_THIRD].x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        f32 dz = base_MoundCoordinates[COVER_LOCATION_THIRD].z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        f32 sqx;
        f32 sqz;
        f32 dist;

        sqx = dx * dx;
        sqz = dz * dz;
        dist = dolsqrtf2(sqx + sqz);
        if (dist > 70.0f && g_Ball.ballAngleFromHome < 0x48C) {
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
    }

    if (g_Ball.framesUntilBallHitsGround < 60 && runnerIdx != 0) {
        if (dropChanceGrade <= 2 || (dropChanceGrade == 3 && g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW)) {
            frames = estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                          g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z,
                                                          base_MoundCoordinates[currentBase].x,
                                                          base_MoundCoordinates[currentBase].z);
            frames = g_Ball.framesUntilBallHitsGround + frames;
            if (runner->framesToPreviousBase > frames) {
                return RUNNER_DIRECTION_REQUEST_BACK;
            }
        }
        if (dropChanceGrade >= 4) {
            if (runnerIdx == 3 && dropChanceGrade == 4 && g_Ball.landingSpotZoneAwayFromHome >= BALL_ZONE_OF_DEEP) {
                return RUNNER_DIRECTION_REQUEST_BACK;
            }
            if (dropChanceGrade >= 5) {
                if (runner->forceOutCd != FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
                    return RUNNER_DIRECTION_REQUEST_ADVANCE;
                }
                if (g_Ball.maxYOfHit < 2.5f && g_Ball.ballVelocity > 0.5f) {
                    if (g_Fielders[FIELDING_POSITION_SECOND_BASE].groundDistanceFromBall < g_Fielders[FIELDING_POSITION_SHORTSTOP].groundDistanceFromBall) {
                        if (g_Ball.ballDistanceFromHome - 2.0f > g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate &&
                            g_Fielders[FIELDING_POSITION_SECOND_BASE].groundDistanceFromBall > 3.0f) {
                            return RUNNER_DIRECTION_REQUEST_ADVANCE;
                        }
                        if (g_Fielders[FIELDING_POSITION_SECOND_BASE].groundDistanceFromBall > 4.0f &&
                            g_Ball.ballDistanceFromHome + g_Fielders[FIELDING_POSITION_SECOND_BASE].groundDistanceFromBall > g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate) {
                            return RUNNER_DIRECTION_REQUEST_ADVANCE;
                        }
                    } else {
                        if (g_Ball.ballDistanceFromHome - 2.0f > g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate) {
                            return RUNNER_DIRECTION_REQUEST_ADVANCE;
                        }
                        if (g_Fielders[FIELDING_POSITION_SHORTSTOP].groundDistanceFromBall > 4.0f &&
                            g_Ball.ballDistanceFromHome + g_Fielders[FIELDING_POSITION_SHORTSTOP].groundDistanceFromBall > g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate) {
                            return RUNNER_DIRECTION_REQUEST_ADVANCE;
                        }
                    }
                }
                frames = estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                              g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z,
                                                              base_MoundCoordinates[nextBase].x,
                                                              base_MoundCoordinates[nextBase].z);
                frames = g_Ball.framesUntilBallHitsGround + frames;
                if (frames + 30 > runner->framesToNextBase) {
                    return RUNNER_DIRECTION_REQUEST_ADVANCE;
                }
            }
        }
    }

    if (runnerIdx != RUNNER_SLOT_BATTER) {
        frames = estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                      g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z,
                                                      base_MoundCoordinates[currentBase].x, base_MoundCoordinates[currentBase].z);
        if (g_Ball.framesUntilBallHitsGround < 45) {
            result = runner->framesToPreviousBase + 30;
        } else {
            result = runner->framesToPreviousBase + 15;
        }
        if (result > frames) {
            return RUNNER_DIRECTION_REQUEST_STOP;
        }
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED && result + 5 > frames) {
            return RUNNER_DIRECTION_REQUEST_STOP;
        }
        if (0.8f + (f32)runner->startingBase_baseAchieved <= runner->fractionalBasesRan) {
            if (dropChanceGrade >= 5 && g_Ball.ballDistanceFromHome > 3.0f + g_Fielders[FIELDING_POSITION_LEFT_FIELD].distanceFromHomePlate &&
                g_Ball.ballDistanceFromHome > 3.0f + g_Fielders[FIELDING_POSITION_CENTER_FIELD].distanceFromHomePlate &&
                g_Ball.ballDistanceFromHome > 3.0f + g_Fielders[FIELDING_POSITION_RIGHT_FIELD].distanceFromHomePlate) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            return RUNNER_DIRECTION_REQUEST_STOP;
        }
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    } else {
        frames = estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                      g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z,
                                                      base_MoundCoordinates[nextBase].x, base_MoundCoordinates[nextBase].z);
        frames += g_Ball.framesUntilBallHitsGround + 30;
        {
            int toNext = runner->framesToNextBase;

            if (runner->overrun1BStage != OVERRUN_STAGE_NONE) {
                return RUNNER_DIRECTION_REQUEST_NONE;
            }
            result = RUNNER_DIRECTION_REQUEST_NONE;
            if (frames > toNext) {
                result = RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            return result;
        }
    }
}

// .text:0x00084AD0 size:0x5A4 mapped:0x806C3B64
int runnerAI_groundBallDecision(int runnerIdx, int fastestFielderFrames) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int frames;
    int bestFielder;
    f32 bestDist;
    int i;

    if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if (runnerIdx == 3 && g_RunningLogic.runnersAtStartOfPlayMask == (RUNNER_BIT_ON_THIRD | RUNNER_BIT_ON_FIRST | RUNNER_BIT_BATTER)) {
        runner->aiCommittedBase = BASE_HOME;
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if ((g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_3 || g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_4) &&
        runner->currentBase == runner->startingBase_baseAchieved) {
        runner->aiCommittedBase = runner->nextBase;
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }

    frames = estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.futureCoordsAndDist[fastestFielderFrames].pos.x,
                                                  g_Ball.physicsSubstruct.futureCoordsAndDist[fastestFielderFrames].pos.z,
                                                  base_MoundCoordinates[runner->nextBase].x,
                                                  base_MoundCoordinates[runner->nextBase].z);
    frames += fastestFielderFrames + 20;
    if ((int)g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome] >= 3) {
        frames -= 30;
    } else {
        frames += runnerAIThrowFramesAdjust[g_GameLogic.runnerAIInd[g_GameLogic.battingTeamIsHome]];
    }

    if (runnerIdx == 2 && g_Ball.framesSinceHit < 100 && g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_NONE) {
        if (g_Ball.Hit_HorizontalAngle > 0x2A8 && g_Ball.Hit_HorizontalAngle < 0x30C) {
            if (frames + 45 > runner->framesToNextBase) {
                runner->aiCommittedBase = BASE_THIRD;
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            if (g_Ball.framesSinceHit < 60 && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
                return RUNNER_DIRECTION_REQUEST_STOP;
            }
        }
        if (g_Ball.Hit_HorizontalAngle > 0x3A0 && g_Ball.Hit_HorizontalAngle < 0x460 && g_Ball.framesSinceHit < 60 && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
            return RUNNER_DIRECTION_REQUEST_STOP;
        }
        if (g_Ball.buntInd != FALSE && g_Ball.framesSinceHit < 60) {
            runner->aiCommittedBase = BASE_THIRD;
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
    }

    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID) {
        if (runner->fractionalBasesRan >= 3.25f && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            runner->aiCommittedBase = BASE_HOME;
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (runner->currentBase == runner->startingBase_baseAchieved && frames > runner->framesToNextBase - 30) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (frames > runner->framesToNextBase) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        return RUNNER_DIRECTION_REQUEST_NONE;
    }

    bestDist = 999.9f;
    bestFielder = -1;
    if (g_Ball.hitStadiumObjectInd != FALSE) {
        for (i = 2; i < 6; i++) {
            if (!(g_Ball.ballDistanceFromHome > 3.0f + g_Fielders[i].distanceFromHomePlate) &&
                g_Fielders[i].groundDistanceFromBall < bestDist) {
                bestDist = g_Fielders[i].groundDistanceFromBall;
                bestFielder = i;
            }
        }
        if (bestDist < 3.0f && g_Fielders[bestFielder].distanceFromHomePlate > g_Ball.ballDistanceFromHome &&
            (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED)) {
            f32 fielderX = g_Fielders[bestFielder].pos.x;
            int base = runner->currentBase;
            int throwFrames = estimatedThrowFramesBetweenTwoPoints(fielderX, fielderX, base_MoundCoordinates[base].x, base_MoundCoordinates[base].z);

            if (throwFrames < runner->framesToPreviousBase - 20) {
                return RUNNER_DIRECTION_REQUEST_BACK;
            }
        }
    }

    if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.ballVelocity > 0.5f && g_Ball.ballDistanceFromHome > 30.0f) {
        if (bestFielder >= 0) {
            if (g_Fielders[bestFielder].distanceFromHomePlate - g_Ball.ballDistanceFromHome < bestDist) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
        } else {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
    }

    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW || bestFielder == -1) {
        if (runner->fractionalBasesRan >= 3.325f && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            runner->aiCommittedBase = BASE_HOME;
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (runner->currentBase == runner->startingBase_baseAchieved && frames > runner->framesToNextBase - 30) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (g_Ball.hitStadiumObjectInd != FALSE) {
            if (frames > runner->framesToNextBase + 30) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            if (runner->percentTowardsNextBase > 0.5f) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
        if (g_Ball.ballState == BALL_STATE_LOOSE) {
            if (frames > runner->framesToNextBase + 20) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            if (runner->percentTowardsNextBase > 0.5f) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
    }
    return RUNNER_DIRECTION_REQUEST_STOP;
}

// .text:0x000846C8 size:0x408 mapped:0x806C375C
int runnerAI_ballHeldDecision(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int nextBase = runner->nextBase;
    int currBase = runner->currentBase;
    u8 direction;
    int result;
    int nextFrames;
    int prevFrames;
    int throwWindup;

    if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW && runner->baseStandingOn >= 0) {
        return RUNNER_DIRECTION_REQUEST_STOP;
    }
    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && runner->percentTowardsNextBase >= 3.2f && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
        runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE) {
        runner->aiCommittedBase = BASE_HOME;
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    direction = runner->runningDirectionCode;
    if (direction == RUNNER_MOVEMENT_FORWARDS && runner->percentTowardsNextBase > 0.8f && runner->baseStandingOn < 0) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    if (direction == RUNNER_MOVEMENT_BACKWARDS && runner->percentTowardsNextBase < 0.2f && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    if (g_FieldingLogic.fielderAssignedLocationIndex[nextBase] == g_Ball.fielderWBallIndex) {
        return RUNNER_DIRECTION_REQUEST_BACK;
    }
    if (g_FieldingLogic.fielderAssignedLocationIndex[currBase] == g_Ball.fielderWBallIndex) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if (g_FieldingLogic.ballHolderTargetBase != -1 && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW) {
        result = runnerAI_getRundownDirection(runnerIdx);
        if (result != RUNNER_DIRECTION_REQUEST_NONE) {
            return result;
        }
    }
    nextFrames = estimatedThrowFramesFromBallHolder(base_MoundCoordinates[nextBase].x, base_MoundCoordinates[nextBase].z);
    prevFrames = estimatedThrowFramesFromBallHolder(base_MoundCoordinates[currBase].x, base_MoundCoordinates[currBase].z);
    if ((int)g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome] >= 3) {
        nextFrames -= 30;
    } else {
        nextFrames += runnerAIThrowFramesAdjust[g_GameLogic.runnerAIInd[g_GameLogic.battingTeamIsHome]];
    }
    if (g_FieldingLogic.locationThrownTo >= 0) {
        throwWindup = 30 - g_FieldingLogic.throwWindupFrames;
        if (throwWindup > 0) {
            nextFrames += throwWindup;
            prevFrames += throwWindup;
        }
    } else {
        nextFrames += 30;
        prevFrames += 30;
    }
    if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && runner->percentTowardsNextBase > 0.5f) {
        nextFrames += 40;
        if (runner->currentBase == BASE_THIRD) {
            nextFrames += 20;
        }
    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
               (runner->baseRoundingState != BASE_ROUNDING_STATE_OVERRUN_1B || runner->overrunBaseStage != OVERRUN_STAGE_SLOWDOWN)) {
        if (runner->percentTowardsNextBase >= 0.15f) {
            nextFrames += 20;
        }
    }
    if (nextFrames > runner->framesToNextBase) {
        if (runnerIdx == 3 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT &&
            g_Ball.timeSinceBallPickedUp <= 1 && g_Ball.numberOfThrowsDuringPlay == 1) {
            runner->aiCommittedBase = BASE_HOME;
        }
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && runnerIdx >= 1 && runner->currentBase == runner->startingBase_baseAchieved &&
        g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT && nextFrames > runner->framesToNextBase - 20) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if (runner->currentBase == BASE_THIRD && g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT) {
        if (nextFrames > runner->framesToNextBase - 20) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (nextFrames > runner->framesToNextBase - 30 && g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING - 1) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
    }
    if (prevFrames > runner->framesToPreviousBase) {
        if (runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE && runner->overrunBaseStage == OVERRUN_STAGE_SLOWDOWN &&
            prevFrames - 20 > runner->framesToPreviousBase) {
            return RUNNER_DIRECTION_REQUEST_NONE;
        }
        return RUNNER_DIRECTION_REQUEST_BACK;
    }
    if (nextFrames - runner->framesToNextBase > prevFrames - runner->framesToPreviousBase) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    return RUNNER_DIRECTION_REQUEST_BACK;
}

// .text:0x000842E4 size:0x3E4 mapped:0x806C3378
int runnerAI_ballThrownDecision(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int threshold;
    int nextBase;
    int currBase;
    int throwFrames;
    int thrownTo;
    u8 direction;

    if (g_Ball.throwTimeEstimatesCompleteInd == FALSE) {
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    nextBase = runner->nextBase;
    currBase = runner->currentBase;
    throwFrames = g_Ball.framesUntilThrowReachesDest;
    if ((int)g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome] >= 3) {
        throwFrames -= 30;
    } else {
        throwFrames += runnerAIThrowFramesAdjust[g_GameLogic.runnerAIInd[g_GameLogic.battingTeamIsHome]];
    }
    direction = runner->runningDirectionCode;
    if (direction == RUNNER_MOVEMENT_FORWARDS && runner->percentTowardsNextBase > 0.8f) {
#if VERSION >= VERSION_US
        runner->baseRunningTowards = nextBase;
#endif
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    if (direction == RUNNER_MOVEMENT_BACKWARDS && runner->percentTowardsNextBase < 0.2f && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_MID) {
#if VERSION >= VERSION_US
        runner->baseRunningTowards = currBase;
#endif
        return RUNNER_DIRECTION_REQUEST_NONE;
    }
    thrownTo = g_FieldingLogic.locationThrownTo;
    if (runner->baseStandingOn == thrownTo) {
        return -(thrownTo == currBase);
    }
    if (direction == RUNNER_MOVEMENT_FORWARDS && thrownTo == US_JP(runner->nextBase, nextBase)) {
        if (runner->percentTowardsNextBase >= 0.4f) {
            throwFrames += 30;
            if (runner->currentBase == BASE_THIRD) {
                throwFrames += 20;
            }
        }
        if (runner->framesToNextBase < throwFrames) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (g_FieldingLogic.setThrowSpeedTypeTo9Ind != FALSE) {
            if (g_Ball.StaticRandomInt1 % ((int)g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.teamBatting] + 5) != 0) {
                return RUNNER_DIRECTION_REQUEST_ADVANCE;
            }
        }
        return RUNNER_DIRECTION_REQUEST_BACK;
    }
    if (direction == RUNNER_MOVEMENT_BACKWARDS && thrownTo == currBase) {
        if (runner->percentTowardsNextBase <= 0.4f) {
            throwFrames += 15;
        }
        if (runner->framesToPreviousBase < throwFrames) {
            return RUNNER_DIRECTION_REQUEST_BACK;
        }
        if (g_FieldingLogic.setThrowSpeedTypeTo9Ind != FALSE) {
            if (g_Ball.StaticRandomInt1 % ((int)g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.teamBatting] + 5) != 0) {
                return RUNNER_DIRECTION_REQUEST_BACK;
            }
        }
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    if (thrownTo == COVER_LOCATION_CUTOFF) {
        threshold = throwFrames + estimatedThrowFramesBetweenTwoPoints(
            g_Fielders[g_FieldingLogic.cutoffFielderIndex].IntendedLocation.x,
            g_Fielders[g_FieldingLogic.cutoffFielderIndex].IntendedLocation.z, base_MoundCoordinates[nextBase].x,
            base_MoundCoordinates[nextBase].z);
        threshold += 30;
        if (nextBase == BASE_HOME) {
            threshold += 15;
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING - 1) {
                threshold += 10;
            }
        }
        if (runner->percentTowardsNextBase >= 0.5f) {
            threshold += 15;
        } else if (runner->percentTowardsNextBase >= 0.15f) {
            threshold += 5;
        }
        if (runner->framesToNextBase < threshold) {
            if (runner->fractionalBasesRan >= 3.15f && g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID) {
                runner->aiCommittedBase = BASE_HOME;
            }
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
        if (runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE && runner->overrunBaseStage == OVERRUN_STAGE_SLOWDOWN) {
            threshold = 20 + throwFrames + estimatedThrowFramesBetweenTwoPoints(
                g_Fielders[g_FieldingLogic.cutoffFielderIndex].IntendedLocation.x,
                g_Fielders[g_FieldingLogic.cutoffFielderIndex].IntendedLocation.z, base_MoundCoordinates[currBase].x,
                base_MoundCoordinates[currBase].z);
            return RUNNER_DIRECTION_REQUEST_NONE + (runner->framesToPreviousBase > threshold);
        }
        return RUNNER_DIRECTION_REQUEST_BACK;
    }
    return RUNNER_DIRECTION_REQUEST_NONE;
}

// .text:0x000841C0 size:0x124 mapped:0x806C3254
int runnerAI_ballStoppedDecision(int runnerIdx, int fastestFielderFrames) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int frames;

    if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    frames = estimatedThrowFramesBetweenTwoPoints(g_Ball.physicsSubstruct.futureCoordsAndDist[fastestFielderFrames].pos.x,
                                                  g_Ball.physicsSubstruct.futureCoordsAndDist[fastestFielderFrames].pos.z,
                                                  base_MoundCoordinates[runner->nextBase].x,
                                                  base_MoundCoordinates[runner->nextBase].z);
    frames += fastestFielderFrames + 0x2D;
    if ((int)g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome] >= 3) {
        frames -= 0x1E;
    } else {
        frames += runnerAIThrowFramesAdjust[g_GameLogic.runnerAIInd[g_GameLogic.battingTeamIsHome]];
    }
    if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
        if (frames - 0x14 > runner->framesToNextBase) {
            return RUNNER_DIRECTION_REQUEST_ADVANCE;
        }
    } else if (frames > runner->framesToNextBase) {
        return RUNNER_DIRECTION_REQUEST_ADVANCE;
    }
    return RUNNER_DIRECTION_REQUEST_BACK;
}

// .text:0x00083714 size:0xAAC mapped:0x806C27A8
void running_liveBall_AI(void) {
    int j;
    int i;
    int fielder;
    int decisions[RUNNER_SLOT_COUNT];
    int dropChanceGrade = 3;
    s16 contact;
    int fastestFielderFrames = 0;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL &&
        g_GameLogic.framesInGameStatus < g_RunningLogic.liveBallInputDelayFrames) {
        return;
    }
    if (g_FieldingLogic.playOverInd != 0) {
        return;
    }

    if (g_Ball.framesSinceHit >= 0 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        dropChanceGrade = runnerAI_gradeHitDropChance();
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED || g_Ball.ballState == BALL_STATE_LOOSE) {
        fastestFielderFrames = runnerAI_getFastestFielderToBall(&fielder);
    }

    contact = g_Ball.AtBat_ContactResult;
    if (g_Ball.framesSinceHit < 0) {
        contact = -2;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR &&
        g_Ball.hitTrajectory == HIT_TRAJECTORY_GROUNDER) {
        contact = BALL_RESULT_TYPE_LANDED;
    }

    for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
        InMemRunnerType* runner = &g_Runners[i];

        decisions[i] = RUNNER_DIRECTION_REQUEST_NONE;
        if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD || runner->unused_const_1 == 0 || g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING ||
            g_FieldingLogic.playOverInd != 0) {
            continue;
        }
        if (i == 0 && g_Ball.framesSinceHit < runner->delayBeforeStartingToRun) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_STOP;
        } else if (i == 0 && g_Ball.framesSinceHit == runner->delayBeforeStartingToRun) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_ADVANCE;
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_ADVANCE;
        } else if (i == 0 && g_Ball.framesSinceHit == -1) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_STOP;
        } else if (i == 0 && runner->currentBase == BASE_HOME) {
            continue;
        } else if ((g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR ||
                    g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) &&
                   g_FieldingLogic.infieldFlyIndicator != 0) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_BACK;
        } else if (g_Ball.howFoulTheBallWillBe >= HOW_FOUL_BALL_CLEARLY &&
                   (g_Ball.numFieldersWhoHandledBallDuringPlay == 0 || g_Ball.bobbleLocation_1fair_2foul != BOBBLE_LOCATION_FAIR)) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_BACK;
        } else if (g_BallsStrikesOuts.storedOuts == OUTS_PER_HALF_INNING - 1 && g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE &&
                   runner->currentBase == runner->startingBase_baseAchieved) {
            decisions[i] = RUNNER_DIRECTION_REQUEST_ADVANCE;
        } else {
            BOOL sharesBase;
            int block;

            if (contact == BALL_RESULT_TYPE_CAUGHT) {
                if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                    decisions[i] = RUNNER_DIRECTION_REQUEST_BACK;
                    runner->unused_AIBaseHoldFlag = 0;
                    runner->aiCommittedBase = -1;
                    continue;
                }
                for (j = RUNNER_SLOT_COUNT - 1; j > i; j--) {
                    if (g_Runners[j].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                        g_Runners[j].tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                        decisions[i] = RUNNER_DIRECTION_REQUEST_BACK;
                        runner->aiCommittedBase = -1;
                    }
                }
            }
            if (contact == BALL_RESULT_TYPE_CAUGHT && runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                decisions[i] = RUNNER_DIRECTION_REQUEST_BACK;
                continue;
            }
            if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && contact >= BALL_RESULT_TYPE_LANDED &&
                contact <= BALL_RESULT_TYPE_FIELDED) {
                decisions[i] = RUNNER_DIRECTION_REQUEST_ADVANCE;
                continue;
            }
            if (runner->aiCommittedBase >= 0) {
                if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && runner->tagUpStatus != TAG_UP_TYPE_NONE) {
                    runner->aiCommittedBase = -1;
                } else if (runner->aiCommittedBase == runner->currentBase) {
                    runner->aiCommittedBase = -1;
                } else if (runner->actionCode != RUNNER_ACTION_NONE) {
                    runner->aiCommittedBase = -1;
                } else {
                    decisions[i] = RUNNER_DIRECTION_REQUEST_ADVANCE;
                    continue;
                }
            }
            sharesBase = FALSE;
            for (j = 0; j < i; j++) {
                if (g_Runners[j].runnerStatus == RUNNER_STATUS_ON_FIELD && runner->currentBase == g_Runners[j].currentBase &&
                    (j != 0 || (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR &&
                                g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT))) {
                    sharesBase = TRUE;
                    break;
                }
            }
            if (sharesBase) {
                decisions[i] = RUNNER_DIRECTION_REQUEST_ADVANCE;
                continue;
            }
            runnerAI_updateUnusedBaseHoldFlag(i);
            block = runnerAI_checkRunnerAheadBlocking(i, dropChanceGrade, decisions);
            if (block == 1) {
                if (g_Ball.framesSinceHit < 60 || g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                    decisions[i] = RUNNER_DIRECTION_REQUEST_STOP;
                } else {
                    decisions[i] = RUNNER_DIRECTION_REQUEST_BACK;
                }
            } else if (block == 2) {
                decisions[i] = RUNNER_DIRECTION_REQUEST_STOP;
            } else if (g_Ball.framesSinceHit != -1 && g_Ball.framesSinceHit >= 10) {
                if (contact == BALL_RESULT_TYPE_IN_AIR) {
                    if (g_Ball.pauseBallMovementWhenInPlant != 0) {
                        decisions[i] = runnerAI_flyBallDecision(i, 5);
                    } else if (g_Ball.maxYOfHit <= 1.2f) {
                        decisions[i] = runnerAI_groundBallDecision(i, fastestFielderFrames);
                    } else {
                        decisions[i] = runnerAI_flyBallDecision(i, dropChanceGrade);
                    }
                } else if (g_Ball.ballStoppingCode1ReallySlow2Stopped != BALL_STOPPING_CODE_MOVING &&
                           (g_Ball.ballState == BALL_STATE_LOOSE ||
                            (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED && g_Ball.framesSinceHit > 400))) {
                    decisions[i] = runnerAI_ballStoppedDecision(i, fastestFielderFrames);
                } else if (g_Ball.numberOfThrowsDuringPlay >= 1 && g_Ball.ballState == BALL_STATE_LOOSE &&
                           (g_Ball.ballVelocity < 0.1f || g_FieldingLogic.ballWontBeControlledByFielderAnytimeSoonInd != 0)) {
                    decisions[i] = runnerAI_ballStoppedDecision(i, fastestFielderFrames);
                } else if (contact == BALL_RESULT_TYPE_LANDED || g_Ball.ballState == BALL_STATE_LOOSE) {
                    decisions[i] = runnerAI_groundBallDecision(i, fastestFielderFrames);
                } else if (g_Ball.ballState == BALL_STATE_HELD) {
                    decisions[i] = runnerAI_ballHeldDecision(i);
                } else {
                    decisions[i] = runnerAI_ballThrownDecision(i);
                }
            }
        }
    }

    for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
        if (decisions[i] != RUNNER_DIRECTION_REQUEST_NONE) {
            runnerAI_requestRunningDirection(i, decisions[i]);
        }
    }
    if (g_GameLogic.autoRunningInd[g_GameLogic.battingTeamIsHome] != FALSE) {
        running_liveBall_AIMashInput();
    }
}

// .text:0x000835B0 size:0x164 mapped:0x806C2644
void running_liveBall_AIMashInput(void) {
    if (g_GameLogic.teamIsCPU[g_GameLogic.battingTeamIsHome] == FALSE) {
        InputStruct* input = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];
        if (input->newButtonInput & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_X | INPUT_BUTTON_Y)) {
            g_Runners[RUNNER_SLOT_BATTER].mashPressedThisFrame = TRUE;
            g_Runners[RUNNER_SLOT_FROM_FIRST].mashPressedThisFrame = TRUE;
            g_Runners[RUNNER_SLOT_FROM_SECOND].mashPressedThisFrame = TRUE;
            g_Runners[RUNNER_SLOT_FROM_THIRD].mashPressedThisFrame = TRUE;
        }
    } else if (g_AiLogic.aiMashPressesRemaining > 0) {
        u32 difficulty = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome];
        if (g_Ball.framesSinceHit >= aiMashConsts[VIDEO_RATE][difficulty].startFrame) {
            if (g_AiLogic.aiMashCooldownFrames != 0) {
                g_AiLogic.aiMashCooldownFrames--;
            } else {
                if (RandomInt_Game(100) < aiMashConsts[VIDEO_RATE][g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome]].chancePercent) {
                    g_Runners[RUNNER_SLOT_BATTER].mashPressedThisFrame = TRUE;
                    g_Runners[RUNNER_SLOT_FROM_FIRST].mashPressedThisFrame = TRUE;
                    g_Runners[RUNNER_SLOT_FROM_SECOND].mashPressedThisFrame = TRUE;
                    g_Runners[RUNNER_SLOT_FROM_THIRD].mashPressedThisFrame = TRUE;
                    g_AiLogic.aiMashPressesRemaining--;
                }
                g_AiLogic.aiMashCooldownFrames = aiMashConsts[VIDEO_RATE][g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome]].cooldownFrames;
            }
        }
    }
}

// .text:0x000833EC size:0x1C4 mapped:0x806C2480
void running_updateRunner(int runnerIdx) {
    running_updateDistAndFramesToClosestBases(runnerIdx);
    running_updateRunner_chooseDirection(runnerIdx);
    running_updateRunner_roundBaseOrDugout(runnerIdx);
    running_calcSpeedVariables(runnerIdx);
    running_updateBaseArrival(runnerIdx);
    running_updatePosition(runnerIdx);
    running_updateDistAndFramesToClosestBases(runnerIdx);
}

// .text:0x0008307C size:0x370 mapped:0x806C2110
void running_updateDistAndFramesToClosestBases(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if ((runner->runningToDugoutInd != 1 || runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_NONE) &&
        g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_POST_HIT) {
        int baseAchieved = (int)runner->fractionalBasesRan;
        int basesAchieved_1;
        int baseAhead;
        f32 distToPrev;
        f32 distToNext;
        f32 dx;
        f32 dz;
        f32 sqx;
        f32 sqz;

        runner->currentBaseCoordinates.y = 0.0f;
        runner->nextBaseCoordinates.y = 0.0f;
        basesAchieved_1 = baseAchieved + 1;
        baseAhead = basesAchieved_1 % NUM_BASES;
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
            runner->currentBaseCoordinates.x = baseCoordsForRunning[baseAchieved].x;
            runner->currentBaseCoordinates.z = baseCoordsForRunning[baseAchieved].z;
        } else if (basesAchieved_1 == 1) {
            runner->currentBaseCoordinates.x = g_Batter.batterPos.x;
            runner->currentBaseCoordinates.z = g_Batter.batterPos.z;
        } else {
            runner->currentBaseCoordinates.x = baseCoordsForRunning[baseAchieved].x;
            runner->currentBaseCoordinates.z = baseCoordsForRunning[baseAchieved].z;
        }
        runner->nextBaseCoordinates.x = baseCoordsForRunning[baseAhead].x;
        runner->nextBaseCoordinates.z = baseCoordsForRunning[baseAhead].z;
        dx = runner->currentBaseCoordinates.x - runner->position.x;
        dz = runner->currentBaseCoordinates.z - runner->position.z;
        sqx = dx * dx;
        sqz = dz * dz;
        distToPrev = dolsqrtf2(sqx + sqz);
        dx = runner->nextBaseCoordinates.x - runner->position.x;
        dz = runner->nextBaseCoordinates.z - runner->position.z;
        sqx = dx * dx;
        sqz = dz * dz;
        distToNext = dolsqrtf2(sqx + sqz);
        runner->calculatedLengthOfCurrentBaseline = distToPrev + distToNext;
        runner->fractionOfCalculatedBaselineRan = distToPrev / (distToPrev + distToNext);
        runner->distToCurrentBase = distToPrev;
        runner->distToNextBase = distToNext;
        runner->currentBase = baseAchieved;
        runner->nextBase = baseAhead;
        running_calcFramesToClosestBases(runnerIdx, &runner->framesToPreviousBase, &runner->framesToNextBase);
    }
}

// .text:0x00082F80 size:0xFC mapped:0x806C2014
void running_calcFramesToClosestBases(int runnerIdx, s16* framesToPreviousBase, s16* framesToNextBase) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int frames;
    f32 remaining;
    f32 velocity;

    frames = 0;
    remaining = runner->percentLeftToNextBaseReach;

    if (remaining > 0.0f) {
        if (runner->percentRanPerFrame < runner->velocityPercent_stamAdj) {
            velocity = runner->percentRanPerFrame;
            for (;;) {
                velocity += runner->accelerationPercent_stamAdj;
                frames++;
                if (velocity > runner->velocityPercent_stamAdj) {
                    remaining -= runner->velocityPercent_stamAdj;
                    break;
                }
                remaining -= velocity;
                if (remaining < 0.0f) {
                    break;
                }
            }
        }
        frames += (int)(remaining / runner->velocityPercent_stamAdj) + 1;
    }
    *framesToNextBase = frames;

    frames = 0;
    remaining = runner->percentPastCurrentBaseReach;
    if (remaining > 0.0f) {
        if (runner->percentRanPerFrame > -runner->velocityPercent_stamAdj) {
            velocity = runner->percentRanPerFrame;
            for (;;) {
                velocity -= runner->accelerationPercent_stamAdj;
                frames++;
                if (velocity < -runner->velocityPercent_stamAdj) {
                    remaining -= runner->velocityPercent_stamAdj;
                    break;
                }
                remaining -= velocity;
                if (remaining < 0.0f) {
                    break;
                }
            }
        }
        frames += (int)(remaining / runner->velocityPercent_stamAdj) + 1;
    }
    *framesToPreviousBase = frames;
}

// .text:0x00082670 size:0x910 mapped:0x806C1704
void running_calcSpeedVariables(int runnerIdx) {
    // Kept goto: a lead-off step skips the acceleration and the baseline update, which are separate blocks.
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int turnaroundCode = runner->turnaroundCode;

#if VERSION >= VERSION_JP // the demos don't check the pause here
    if (pauseControl.isPaused != FALSE) {
        return;
    }
#endif
    runner->groundVelocity[3] = runner->groundVelocity[2];
    runner->groundVelocity[2] = runner->groundVelocity[1];
    runner->groundVelocity[1] = runner->groundVelocity[0];
    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        if (runnerIdx == RUNNER_SLOT_BATTER && runner->delayBeforeStartingToRun > g_Ball.framesSinceHit) {
            return;
        }
        if (runner->batterStayInBattersBoxReason == BATTER_STAY_REASON_FOUL) {
            runner->acceleration = 0.0f;
            return;
        }
    }
    if (runner->actionCode != RUNNER_ACTION_NONE) {
        running_updateActionAndVelocity(runnerIdx);
    } else {
        f32 veloCap;
        int maxedOut;

        if (runner->overrun1BStage != OVERRUN_STAGE_NONE && running_overrun1BControl(runnerIdx) != 0) {
            return;
        }
        if (runner->overrunBaseStage != OVERRUN_STAGE_NONE && running_overrunBaseControl(runnerIdx) != 0) {
            return;
        }
        if (runner->leadOffStatus == LEADOFF_STATUS_LEADING_OFF) {
            running_updateLeadoff(runnerIdx);
            goto finish; // needed to match: a helper for the tail changes the lead-off path
        }
        if (runner->slideHomeFrames_CountDown != 0) {
            return;
        }
        if (runner->fractionalBasesRan >= 4.0f) {
            return;
        }
        runner->acceleration = 0.0f;
        runner->turnaroundCode = TURNAROUND_CODE_NONE;
        SATURATING_INCREMENT(runner->framesSinceLastDirectionChange);

        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                runner->acceleration =
                    runner->baseAccelerationWhileChangingDirection * runner->accelerationStaminaEffectWhileChangingDirection;
            } else {
                runner->acceleration = runner->baseAcceleration * runner->accelerationStaminaEffect;
            }
        } else if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) {
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                runner->acceleration =
                    -(runner->baseAccelerationWhileChangingDirection * runner->accelerationStaminaEffectWhileChangingDirection);
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                runner->acceleration =
                    runner->baseAccelerationWhileChangingDirection * runner->accelerationStaminaEffectWhileChangingDirection;
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
                runner->groundVelocity[0] = 0.0f;
            }
        } else if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                runner->acceleration =
                    -(runner->baseAccelerationWhileChangingDirection * runner->accelerationStaminaEffectWhileChangingDirection);
            } else {
                runner->acceleration = -(runner->baseAcceleration * runner->accelerationStaminaEffect);
            }
        } else {
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                runner->acceleration = runner->baseAcceleration * runner->accelerationStaminaEffect;
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                runner->acceleration = -(runner->baseAcceleration * runner->accelerationStaminaEffect);
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
                runner->groundVelocity[0] = 0.0f;
            }
        }

        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
            f32 boost = ccs_gameplayConsts[VIDEO_RATE].speedBoostPerPoint * (f32)g_Minigame.miniGameCurrentPoints[runner->miniGamePlayerNum] + 1.0f;
            if (boost > ccs_gameplayConsts[VIDEO_RATE].maxSpeedBoost) {
                boost = ccs_gameplayConsts[VIDEO_RATE].maxSpeedBoost;
            }
            if ((s8)g_Minigame.playerIDWithPowerup[0] == runnerIdx) {
                boost *= ccs_speedMults.powerupBoost;
            }
            veloCap = boost * (runner->maximumBaseVelocity * runner->staminaMult);
        } else if (runner->stealingStatus != STEALING_STATUS_NONE) {
            veloCap = runnerSpeedCapMult.stealing * (runner->maximumBaseVelocity * runner->staminaMult);
        } else {
            veloCap = runnerSpeedCapMult.normal * (runner->maximumBaseVelocity * runner->staminaMult);
        }

        runner->groundVelocity[0] = runner->groundVelocity[0] + runner->acceleration;
        maxedOut = 0;
        if (runner->groundVelocity[0] > veloCap) {
            runner->groundVelocity[0] = veloCap;
            maxedOut = 1;
        }
        if (runner->groundVelocity[0] < -veloCap) {
            runner->groundVelocity[0] = -veloCap;
            maxedOut = -1;
        }

        if (maxedOut != 0) {
            if (runner->mashPressedThisFrame != FALSE) {
                runner->mashHoldFramesLeft = runner->mashHoldFrames;
                runner->mashPercent += runner->percentAddedPerMash;
                if (runner->mashPercent > 1.0f) {
                    runner->mashPercent = 1.0f;
                }
            } else if (runner->mashHoldFramesLeft != 0) {
                runner->mashHoldFramesLeft--;
            } else {
                runner->mashPercent -= runner->mashDecayPerFrame;
                if (runner->mashPercent < 0.0f) {
                    runner->mashPercent = 0.0f;
                }
            }
            runner->mashVeloAdjustment = runner->mashPercent * runner->maxMashVeloAdjustment;
            if (maxedOut == 1 && runner->acceleration > 0.0f) {
                runner->groundVelocity[0] += runner->mashVeloAdjustment;
            } else if (runner->acceleration < 0.0f) {
                runner->groundVelocity[0] -= runner->mashVeloAdjustment;
            }
        } else {
            runner->mashPercent = 0.0f;
            runner->mashHoldFramesLeft = 0;
        }

        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
            if (runner->groundVelocity[0] >= 0.0f) {
                if (runner->runningDirectionCode != RUNNER_MOVEMENT_FORWARDS) {
                    runner->runnerDirectionCode_stored = runner->runningDirectionCode;
                }
                runner->runningDirectionCode = RUNNER_MOVEMENT_FORWARDS;
                runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_NONE;
                runner->framesSinceLastDirectionChange = 0;
                if (turnaroundCode == TURNAROUND_CODE_WAIT_TO_REVERSE || runner->groundVelocity[1] < 0.0f ||
                    runner->groundVelocity[2] < 0.0f || runner->groundVelocity[3] < 0.0f) {
                    runner->turningAroundInd = TRUE;
                    playSoundEffect(SFX_RUNNER_TURNAROUND);
                } else {
                    runner->turningAroundInd = FALSE;
                }
                runner->leadOffStatus = LEADOFF_STATUS_NONE;
            } else {
                runner->turnaroundCode = TURNAROUND_CODE_WAIT_TO_REVERSE;
            }
        } else if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) {
            u8 dir = runner->runningDirectionCode;
            if ((dir == RUNNER_MOVEMENT_FORWARDS && runner->groundVelocity[0] < 0.0f) ||
                (dir == RUNNER_MOVEMENT_BACKWARDS && runner->groundVelocity[0] > 0.0f) ||
                runner->groundVelocity[0] == 0.0f) {
                if (dir != RUNNER_MOVEMENT_STOPPED) {
                    runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
                    runner->framesSinceLastDirectionChange = 0;
                }
                runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_NONE;
                runner->groundVelocity[0] = 0.0f;
                runner->turningAroundInd = FALSE;
            } else {
                runner->turnaroundCode = TURNAROUND_CODE_WAIT_TO_STOP;
            }
        } else if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
            if (runner->groundVelocity[0] <= 0.0f) {
                if (runner->runningDirectionCode != RUNNER_MOVEMENT_BACKWARDS) {
                    runner->runnerDirectionCode_stored = runner->runningDirectionCode;
                }
                runner->runningDirectionCode = RUNNER_MOVEMENT_BACKWARDS;
                runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_NONE;
                runner->framesSinceLastDirectionChange = 0;
                if (turnaroundCode == TURNAROUND_CODE_WAIT_TO_REVERSE || runner->groundVelocity[1] > 0.0f ||
                    runner->groundVelocity[2] > 0.0f || runner->groundVelocity[3] > 0.0f) {
                    runner->turningAroundInd = TRUE;
                    playSoundEffect(SFX_RUNNER_TURNAROUND);
                } else {
                    runner->turningAroundInd = FALSE;
                }
            } else {
                runner->turnaroundCode = TURNAROUND_CODE_WAIT_TO_REVERSE;
            }
        }

        if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            runner->baseRunningTowards = runner->nextBase;
        } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
            if (runner->baseStandingOn >= 0 && runner->startingBase_baseAchieved == runner->baseStandingOn &&
                runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                runner->baseRunningTowards = (runner->currentBase + NUM_BASES - 1) & (NUM_BASES - 1);
            } else {
                runner->baseRunningTowards = runner->currentBase;
            }
        }

        {
            f32 inverseLength = 1.0f / runner->calculatedLengthOfCurrentBaseline;
            runner->percentRanPerFrame = runner->groundVelocity[0] * inverseLength;
            runner->velocityPercent_stamAdj = inverseLength * (runner->maximumBaseVelocity * runner->staminaMult);
            runner->accelerationPercent_stamAdj = inverseLength * (runner->baseAcceleration * runner->accelerationStaminaEffect);
        }
    }

    if (runner->percentRanPerFrame != 0.0f) {
        int scaled;
        f32 totalBases;
        f32 fraction;

        scaled = (int)(10000.0f * (runner->fractionalBasesRan + runner->percentRanPerFrame));
        fraction = (f32)scaled;
        totalBases = fraction / 10000.0f;
        fraction = (f32)(scaled % 10000);
        fraction /= 10000.0f;
        runner->fractionalBasesRan = totalBases;
        runner->percentTowardsNextBase = fraction;
    }
finish:
    runner->percentPastCurrentBaseReach = runner->percentTowardsNextBase - runner->baseReachMargin_backwards;
    runner->percentLeftToNextBaseReach =
        (1.0f - runner->percentTowardsNextBase) - runner->baseReachMargin_forwards;
    if (runner->overrun1BStage != OVERRUN_STAGE_NONE) {
        running_overrun1BControl(runnerIdx);
    }
}

// .text:0x000823B4 size:0x2BC mapped:0x806C1448
void running_updateActionAndVelocity(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    runner->actionFrames_countUp++;
    runner->actionFrames_countDown--;
    if (runner->actionStage == RUNNER_ACTION_STAGE_MOVING) {
        if (runner->actionInForwardDirectionInd != FALSE) {
            f32 excess = (1.0f - runner->baseReachMargin_forwards) - runner->percentTowardsNextBase;
            if (runner->actionFrames_countDown <= 0) {
                runner->percentRanPerFrame = 0.03f + excess;
            } else {
                runner->percentRanPerFrame = excess / (f32)(runner->actionFrames_countDown + 1);
            }
        } else {
            f32 dist = runner->percentTowardsNextBase - runner->baseReachMargin_backwards;
            if (runner->actionFrames_countDown <= 0) {
                runner->percentRanPerFrame = -dist - 0.03f;
            } else {
                runner->percentRanPerFrame = -dist / (f32)(runner->actionFrames_countDown + 1);
            }
        }
        if (runner->actionFrames_countDown <= 0) {
            runner->actionFrames_countUp = 0;
            runner->actionFrames_countDown = FRAMES(runnerCharConsts.byChar[runner->charID].slideRecoveryFrames);
            runner->actionStage = RUNNER_ACTION_STAGE_RECOVERING;
            runner->percentRanPerFrame = 0.0f;
            runner->fractionalBasesRan = (f32)runner->baseRunningTowards;
            runner->percentTowardsNextBase = 0.0f;
            if (runner->baseRunningTowards == BASE_HOME) {
                runner->fractionalBasesRan = 4.0f;
            }
            if (runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                runner->actionStage = RUNNER_ACTION_STAGE_OUT;
            }
        }
    } else if (runner->actionStage == RUNNER_ACTION_STAGE_RECOVERING) {
        runner->groundVelocity[0] = 0.0f;
        runner->percentRanPerFrame = 0.0f;
        if (runner->actionFrames_countDown <= 0) {
            runner->actionCode = RUNNER_ACTION_NONE;
            runner->actionStage = RUNNER_ACTION_STAGE_NONE;
            if (runner->baseStandingOn >= 0) {
                runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
                runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_STOPPED;
                runner->groundVelocity[0] = 0.0f;
                runner->percentRanPerFrame = 0.0f;
                runner->roundingStrengthPercent = 0.0f;
                running_placeRunnerOnBase(runnerIdx, runner->baseStandingOn);
                runner->framesSinceLastDirectionChange = 1;
            }
        }
    }
}

// .text:0x00081EAC size:0x508 mapped:0x806C0F40
int running_overrun1BControl(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->fractionalBasesRan < 1.0f) {
        return 0;
    }
    if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
        f32 dx;
        f32 dz;
        f32 dxSq;
        f32 dzSq;
        f32 distTo1B;
        f32 distTo2B;
        f32 proportion;

        runner->overrun1BStage = OVERRUN_STAGE_NONE;
        runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
        runner->overrun1BInd = TRUE;
        dx = baseCoordsForRunning[BASE_FIRST].x - runner->position.x;
        dz = baseCoordsForRunning[BASE_FIRST].z - runner->position.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        distTo1B = dolsqrtf2(dxSq + dzSq);
        dx = baseCoordsForRunning[BASE_SECOND].x - runner->position.x;
        dz = baseCoordsForRunning[BASE_SECOND].z - runner->position.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        distTo2B = dolsqrtf2(dxSq + dzSq);
        proportion = (f32)(int)(10000.0f * (distTo1B / (distTo1B + distTo2B))) / 10000.0f;
        runner->percentTowardsNextBase = proportion;
        runner->fractionalBasesRan = 1.0f + proportion;
        runner->fractionalBasesRan_stored = runner->fractionalBasesRan;
        runner->percentTowardsNextBase_stored = runner->percentTowardsNextBase;
        runner->groundVelocity[0] = 0.0f;
        runner->percentRanPerFrame = 0.0f;
        runner->percentPastCurrentBaseReach = runner->percentTowardsNextBase - runner->baseReachMargin_backwards;
        runner->percentLeftToNextBaseReach =
            (1.0f - runner->percentTowardsNextBase) - runner->baseReachMargin_forwards;
        return 1;
    }
    if (runner->overrun1BStage == OVERRUN_STAGE_PENDING) {
        runner->overrun1BStage = OVERRUN_STAGE_SLOWDOWN;
        runner->overrunBaseFrames_countUp = 0;
        runner->overrunBaseFrames_countDown = overrun1BStageFrames[VIDEO_RATE].slowdownFrames;
        runner->runningDirectionCode = RUNNER_MOVEMENT_OVERRUN_FIRST;
        runner->overrunStepPerFrame =
            1.0f /
            (f32)((runner->overrunBaseFrames_countDown + 1) * (runner->overrunBaseFrames_countDown / 2));
        runner->overrun1BPathProgress = 0.0f;
    }
    if (runner->overrun1BStage == OVERRUN_STAGE_SLOWDOWN) {
        runner->overrunBaseFrames_countUp++;
        runner->overrunBaseFrames_countDown--;
        if (runner->overrunBaseFrames_countDown == 0) {
            runner->overrun1BStage = OVERRUN_STAGE_RETURN;
            runner->overrunBaseFrames_countUp = 0;
            runner->overrunBaseFrames_countDown = overrun1BStageFrames[VIDEO_RATE].returnFrames;
        } else {
            runner->overrun1BPathProgress =
                runner->overrunStepPerFrame * (f32)runner->overrunBaseFrames_countDown +
                runner->overrun1BPathProgress;
        }
    }
    if (runner->overrun1BStage == OVERRUN_STAGE_RETURN) {
        runner->overrunBaseFrames_countUp++;
        runner->overrunBaseFrames_countDown--;
        if (runner->overrunBaseFrames_countDown == 0) {
            runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
            runner->overrun1BStage = OVERRUN_STAGE_NONE;
            running_placeRunnerOnBase(runnerIdx, BASE_FIRST);
            return 1;
        }
    }
    return 1;
}

// .text:0x00081BC8 size:0x2E4 mapped:0x806C0C5C
int running_overrunBaseControl(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    f32 slowdownStep;

    if (runner->runningDirectionDesired == RUNNER_MOVEMENT_FORWARDS) {
        runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_FORWARDS;
        runner->overrunBaseStage = OVERRUN_STAGE_NONE;
        return FALSE;
    }
    if (runner->overrunBaseStage == OVERRUN_STAGE_PENDING) {
        runner->overrunBaseStage = OVERRUN_STAGE_SLOWDOWN;
        runner->overrunBaseFrames_countUp = 0;
        runner->overrunBaseFrames_countDown = overrunBaseStageFrames[VIDEO_RATE].slowdownFrames;
        runner->runningDirectionCode = RUNNER_MOVEMENT_OVERRUN_BASE;
        slowdownStep = (runner->overrunBaseFrames_countDown + 1) * (runner->overrunBaseFrames_countDown / 2);
        slowdownStep = overrunBaseDistance / slowdownStep;
        runner->overrunStepPerFrame = slowdownStep;
    }
    if (runner->overrunBaseStage == OVERRUN_STAGE_SLOWDOWN) {
        runner->overrunBaseFrames_countUp++;
        runner->overrunBaseFrames_countDown--;
        if (runner->overrunBaseFrames_countDown < 0) {
            runner->overrunBaseStage = OVERRUN_STAGE_RETURN;
            runner->overrunBaseFrames_countUp = 0;
            runner->overrunBaseFrames_countDown = overrunBaseStageFrames[VIDEO_RATE].returnFrames;
            runner->overrunStepPerFrame =
                (runner->baseReachMargin_backwards - runner->percentTowardsNextBase) / (f32)runner->overrunBaseFrames_countDown;
        } else {
            runner->percentRanPerFrame =
                runner->overrunStepPerFrame * (f32)runner->overrunBaseFrames_countDown;
        }
    }
    if (runner->overrunBaseStage == OVERRUN_STAGE_RETURN) {
        runner->overrunBaseFrames_countUp++;
        runner->overrunBaseFrames_countDown--;
        if (runner->overrunBaseFrames_countDown < 0) {
            runner->overrunBaseStage = OVERRUN_STAGE_NONE;
            running_stopRunner(runnerIdx);
            running_placeRunnerOnBase(runnerIdx, runner->currentBase);
        } else {
            runner->percentRanPerFrame = runner->overrunStepPerFrame;
            runner->offsetFromNormalRunningPathInd = FALSE;
        }
    }
    runner->fractionalBasesRan += runner->percentRanPerFrame;
    runner->percentTowardsNextBase += runner->percentRanPerFrame;
    runner->percentPastCurrentBaseReach = runner->percentTowardsNextBase - runner->baseReachMargin_backwards;
    runner->percentLeftToNextBaseReach =
        (1.0f - runner->percentTowardsNextBase) - runner->baseReachMargin_forwards;
    return TRUE;
}

// .text:0x00081AEC size:0xDC mapped:0x806C0B80
void running_updateLeadoff(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    SATURATING_INCREMENT(runner->leadoffDurationFrames);

    if (runner->leadOffTotalFrameCountDown <= 0) {
        runner->leadOffStatus = LEADOFF_STATUS_AT_FULL_LEAD;
        runner->percentRanPerFrame = 0.0f;
    } else {
        f32 step = (runner->leadoffDistancePercent + runner->baseReachMargin_backwards) -
                   runner->percentTowardsNextBase;
        step /= (f32)runner->leadOffTotalFrameCountDown;

        runner->percentRanPerFrame = step;
        runner->percentTowardsNextBase += step;
        runner->fractionalBasesRan = (f32)runner->startingBase_baseAchieved + runner->percentTowardsNextBase;
        runner->leadOffTotalFrameCountDown--;
    }
}

// .text:0x00081AB8 size:0x34 mapped:0x806C0B4C
void running_stopRunner(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
    runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_STOPPED;
    runner->groundVelocity[0] = 0.0f;
    runner->percentRanPerFrame = 0.0f;
    runner->roundingStrengthPercent = 0.0f;
}

// .text:0x00081190 size:0x928 mapped:0x806C0224
void running_updateBaseArrival(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int newBase = -1;
    s16 baseOnStored = runner->baseStandingOn;
    BOOL wrapAllowed = FALSE;

    if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD ||
        runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY ||
        runner->runnerStatus == RUNNER_STATUS_SCORED_DEAD_BALL) {
        if (runner->groundVelocity[0] > 0.0f) {
            int fracBasesRun = (int)runner->fractionalBasesRan;

            if (fracBasesRun > (int)runner->fractionalBasesRan_stored) {
                if (runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE) {
                    runner->fractionalBasesRan = (f32)fracBasesRun;
                    runner->percentTowardsNextBase = 0.0f;
                    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                        if (runner->fractionalBasesRan >= 4.0f) {
                            runner->fractionalBasesRan -= 4.0f;
                        }
                    } else if (runner->runningDirectionDesired != RUNNER_MOVEMENT_FORWARDS) {
                        runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
                        runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_STOPPED;
                        runner->overrunBaseStage = OVERRUN_STAGE_PENDING;
                    }
                } else if (runner->baseRoundingState == BASE_ROUNDING_STATE_OVERRUN_1B) {
                    runner->fractionalBasesRan = (f32)fracBasesRun;
                    runner->percentTowardsNextBase = 0.0f;
                } else if (runner->actionCode != RUNNER_ACTION_NONE) {
                    runner->fractionalBasesRan = (f32)fracBasesRun;
                    runner->percentTowardsNextBase = 0.0f;
                    if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD) {
                        running_updateDistAndFramesToClosestBases(runnerIdx);
                    }
                } else {
                    newBase = fracBasesRun & 3;
                }
            }

        } else if (runner->groundVelocity[0] < 0.0f) {
            if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                wrapAllowed = TRUE;
            }

            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN &&
                runner->currentBase > runner->startingBase_baseAchieved) {
                wrapAllowed = TRUE;
            }
            if (wrapAllowed) {
                if (runner->fractionalBasesRan < 0.0f) {
                    runner->fractionalBasesRan += 4.0f;
                    runner->percentTowardsNextBase += 1.0f;
                }
            } else if (runner->percentTowardsNextBase <= runner->baseReachMargin_backwards) {
                if (runner->actionCode != RUNNER_ACTION_NONE) {
                    runner->fractionalBasesRan = (f32)(int)runner->fractionalBasesRan + runner->baseReachMargin_backwards;
                    runner->percentTowardsNextBase = runner->baseReachMargin_backwards;
                } else {
                    newBase = runner->currentBase;
                }
            }
        }

        if (newBase >= 0) {
            running_stopRunner(runnerIdx);
            running_placeRunnerOnBase(runnerIdx, newBase);
        }

#if VERSION >= VERSION_JP // the demos skip runners who score on a foul
        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD ||
            (runner->runnerStatus == RUNNER_STATUS_SCORED_DEAD_BALL &&
             g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL)) {
#else
        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
#endif
                runner->baseStandingOn = -1;
            if (runner->fractionalBasesRan > 0.5f ||
                g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                if (runner->fractionalBasesRan >= 4.0f) {
                    runner->baseStandingOn = BASE_HOME;
                } else if (runner->percentTowardsNextBase <= runner->baseReachMargin_backwards) {
                    runner->baseStandingOn = (int)runner->fractionalBasesRan;
                } else if (runner->percentTowardsNextBase >= 1.0f - runner->baseReachMargin_forwards) {
                    runner->baseStandingOn = ((int)runner->fractionalBasesRan + 1) & 3;
                }
            }
                if (runner->baseStandingOn >= 0) {
                if (runner->groundVelocity[0] == 0.0f && runner->percentTowardsNextBase > 0.5f) {
                    running_placeRunnerOnBase(runnerIdx, runner->baseStandingOn);
                }
                if (runner->baseStandingOn == g_Ball.baseBallAndFielderAreOn && baseOnStored == -1) {
                    g_FieldingLogic.baseFielderIsOn = -1;
                    if (g_FieldingLogic.bodyCheckResult == BODY_CHECK_RESULT_FIELDER_WON) {
                        if (g_Pitcher.strikeOutOrWalk != AT_BAT_END_WALK ||
                            (!(runner->steal_forcedBaseToGoToOnWalk > runner->currentBase) &&
                             (runner->forcedToAdvanceInd == FALSE || runner->currentBase != runner->startingBase_baseAchieved))) {
                            runner->baseOfFailedBodyCheck = runner->baseStandingOn;
                            runner->baseStandingOn = -1;
                            g_FieldingLogic.fielderTagType = FIELDER_TAG_BASE_ON_SLIDE;
                            g_FieldingLogic.runnerBeingTargettedForOut = runnerIdx;
                        }
                    } else if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING && (runner->tagUpStatus != TAG_UP_TYPE_MUST_RETURN ||
                                                      g_Ball.baseBallAndFielderAreOn == runner->startingBase_baseAchieved)) {
                        QueueTextToDisplay(HUD_BANNER_SAFE, 0);
                    }
                } else if (baseOnStored == -1 && g_Ball.framesSinceHit > 100 && g_Ball.fielderWBallIndex >= 0 &&
                           g_Ball.ballDistanceFromBase[runner->baseStandingOn] < 2.5f) {
                    if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                        QueueTextToDisplay(HUD_BANNER_SAFE, 0);
                    } else if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                        QueueTextToDisplay(HUD_BANNER_SAFE, 0);
                    } else if (runner->baseOfFailedBodyCheck < 0 && runner->taggedState != RUNNER_TAGGED_IN_ACTION &&
                               runner->runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY &&
                               (g_FieldingLogic.fielderTagType == FIELDER_TAG_RUNNING || g_FieldingLogic.fielderTagType == FIELDER_TAG_UNUSED_4)) {
                        QueueTextToDisplay(HUD_BANNER_SAFE, 0);
                    }
                }
                running_updateDistAndFramesToClosestBases(runnerIdx);
                if (runner->baseStandingOn == runner->startingBase_baseAchieved && runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                    runner->tagUpStatus = TAG_UP_TYPE_NONE;
                }
                if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                    if (runner->percentTowardsNextBase < 0.5f) {
                        runner->roundingInitiaializedInd = FALSE;
                        runner->offsetPositionForRoundingInd = FALSE;
                    }
                } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                    if (runner->percentTowardsNextBase > 0.5f) {
                        runner->roundingInitiaializedInd = FALSE;
                        runner->offsetPositionForRoundingInd = FALSE;
                    }
                } else {
                    runner->roundingInitiaializedInd = FALSE;
                    runner->offsetPositionForRoundingInd = FALSE;
                }
                runner->overrun1BInd = FALSE;
            }
            if (runner->baseStandingOn == BASE_HOME) {
                if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING && g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES &&
                    (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED ||
                     g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED ||
                     (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && runner->tagUpStatus == TAG_UP_TYPE_NONE) ||
                     (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_BallsStrikesOuts.storedOuts == OUTS_PER_HALF_INNING - 1) ||
                     g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING)) {
                    runner->runningDirectionCode = RUNNER_MOVEMENT_NONE;
                    runner->runnerStatus = RUNNER_STATUS_SCORED_DURING_PLAY;
                    if (g_GameLogic.EventTriggers_EndOfGame != 0) {
                        runner->runnerStatus = RUNNER_STATUS_SCORED_DEAD_BALL;
                    } else if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
                        runner->runnerStatus = RUNNER_STATUS_SCORED_DEAD_BALL;
                    } else {
                        g_Scores.runsWaitingToBeAddedToScore++;
                    }
                    if (runner->actionCode != RUNNER_ACTION_NONE) {
                        runner->runningToDugoutInd = 2;
                    } else {
                        runner->runningToDugoutInd = 3;
                    }
                    runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_NONE;
                }
                if (runner->actionCode != RUNNER_ACTION_NONE && runner->slideHomeFrames_CountDown == 0 &&
                    g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                    runner->slideHomeFrames_CountDown = runnerTimingConsts[VIDEO_RATE].slideHomeFrames;
                }
#if VERSION >= VERSION_JP // not in the demos
            } else if (runner->fractionalBasesRan >= 4.0f && g_GameLogic.EventTriggers_EndOfGame != 0 &&
                       runner->actionCode != RUNNER_ACTION_NONE) {
                runner->runningToDugoutInd = 2;
#endif
            }
        }
    }
}

// .text:0x000810C4 size:0xCC mapped:0x806C0158
void running_placeRunnerOnBase(int runnerIdx, int base) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int nextBase = (base + 1) & 3;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        runner->runningAngle = baseFacingAngles[base].idle;
        runner->percentTowardsNextBase = 0.0f;
    } else {
        runner->percentTowardsNextBase = runner->baseReachMargin_backwards;
    }
    runner->fractionalBasesRan = runner->percentTowardsNextBase + (f32)base;
    runner->baseStandingOn = base;
    runner->currentBaseCoordinates.x = baseCoordsForRunning[base].x;
    runner->currentBaseCoordinates.z = baseCoordsForRunning[base].z;
    runner->nextBaseCoordinates.x = baseCoordsForRunning[nextBase].x;
    runner->nextBaseCoordinates.z = baseCoordsForRunning[nextBase].z;
}

// .text:0x00080028 size:0x109C mapped:0x806BF0BC
void running_updatePosition(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    VecXYZ dest;
    f32 straightX;
    f32 straightZ;
    f32 straightY;
    union {
        VecXYZ xyz;
        VecXZ xz;
    } work;
    VecXYZ delta;
    VecXYZ current;
    f32 startRemaining;
    f32 remaining;
    f32 progress;

    do {
        if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
            if (g_Ball.framesSinceHit <= 0 && runnerIdx == RUNNER_SLOT_BATTER) {
                runner->position.x = g_Batter.batterPos.x;
                runner->position.y = 0.0f;
                runner->position.z = g_Batter.batterPos.z;
                runner->fractionalBasesRan = 0.0f;
                runner->percentTowardsNextBase = 0.0f;
                runner->fractionalBasesRan_stored = 0.0f;
                runner->percentTowardsNextBase_stored = 0.0f;
                runner->groundVelocity[0] = 0.0f;
                runner->runningDirectionCode = RUNNER_MOVEMENT_NONE;
                runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_NONE;
                break;
            }
            if (runner->overrun1BStage >= OVERRUN_STAGE_SLOWDOWN) {
                if (runner->overrun1BStage == OVERRUN_STAGE_SLOWDOWN) {
                    spline2D_evaluatePoints(runner->overrun1BPathProgress, &work.xz, overrun1BPathPoints, 3);
                    runner->position.x = work.xz.x;
                    runner->position.z = work.xz.z;
                } else if (runner->overrun1BStage == OVERRUN_STAGE_RETURN) {
                    running_lerpBetweenBases(&dest, BASE_FIRST, BASE_SECOND, runner->baseReachMargin_backwards);
                    delta.x = dest.x - runner->position.x;
                    delta.y = dest.y - runner->position.y;
                    delta.z = dest.z - runner->position.z;
                    work.xyz.x = delta.x / (f32)runner->overrunBaseFrames_countDown;
                    work.xyz.y = delta.y / (f32)runner->overrunBaseFrames_countDown;
                    work.xyz.z = delta.z / (f32)runner->overrunBaseFrames_countDown;
                    runner->position.x += work.xyz.x;
                    runner->position.y += work.xyz.y;
                    runner->position.z += work.xyz.z;
                }
                break;
            }
            if (runner->slideHomeFrames_CountDown != 0) {
                runner->slideHomeFrames_CountDown--;
                break;
            }
            if (runner->actionCode != RUNNER_ACTION_NONE && runner->actionStage == RUNNER_ACTION_STAGE_RECOVERING) {
                if (runner->timeStandingOnBase >= 6) {
                    if (runner->baseOfFailedBodyCheck >= 0) {
                        s8 base = runner->baseOfFailedBodyCheck;

                        running_lerpBetweenBases(&dest, base, (base + 1) & 3, runner->baseReachMargin_backwards);
                    } else {
                        int base = runner->baseStandingOn;

                        running_lerpBetweenBases(&dest, base, (base + 1) & 3, runner->baseReachMargin_backwards);
                    }
                    delta.x = dest.x - runner->position.x;
                    delta.y = dest.y - runner->position.y;
                    delta.z = dest.z - runner->position.z;
                    work.xyz.x = delta.x / (f32)runner->actionFrames_countDown;
                    work.xyz.y = delta.y / (f32)runner->actionFrames_countDown;
                    work.xyz.z = delta.z / (f32)runner->actionFrames_countDown;
                    runner->position.x += work.xyz.x;
                    runner->position.y += work.xyz.y;
                    runner->position.z += work.xyz.z;
                }
                break;
            }
            if (runner->runningToDugoutInd == 1) {
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_NONE) {
                    runner_beginRunToDugout(runner);
                }
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_RUNNING) {
                    runner_trackRunToDugout(runner);
                }
                break;
            }
            if (runner->runningToDugoutInd == 3) {
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_NONE) {
                    runner_beginDugoutDrift(runner);
                    runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_DRIFT;
                }
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_DRIFT) {
                    runner->framesToReachDugout--;
                    runner->position.x += runner->velocity.x;
                    runner->position.y += runner->velocity.y;
                    runner->position.z += runner->velocity.z;
                    if (runner->framesToReachDugout <= 0) {
                        runner_beginRunToDugout(runner);
                    }
                }
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_RUNNING) {
                    runner_trackRunToDugout(runner);
                }
                break;
            }
            if (runner->runningToDugoutInd != 0) {
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_NONE) {
                    runner_beginRunToDugout(runner);
                }
                if (runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_RUNNING) {
                    runner_trackRunToDugout(runner);
                }
                break;
            }
        }

        dest.x = runner->nextBaseCoordinates.x - runner->currentBaseCoordinates.x;
        dest.y = runner->nextBaseCoordinates.y - runner->currentBaseCoordinates.y;
        dest.z = runner->nextBaseCoordinates.z - runner->currentBaseCoordinates.z;
        current.x = runner->currentBaseCoordinates.x;
        current.y = runner->currentBaseCoordinates.y;
        current.z = runner->currentBaseCoordinates.z;
        dest.x *= runner->percentTowardsNextBase;
        dest.y *= runner->percentTowardsNextBase;
        dest.z *= runner->percentTowardsNextBase;
        straightX = current.x + dest.x;
        straightY = current.y + dest.y;
        straightZ = current.z + dest.z;

        running_basePathPosition(&work.xyz, runner->fractionalBasesRan, runner->percentTowardsNextBase);

        if (runner->overrun1BInd != FALSE && runner->fractionalBasesRan < 2.0f) {
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                startRemaining = 1.0f - runner->percentTowardsNextBase_stored;
                remaining = 1.0f - runner->percentTowardsNextBase;
                delta.x = runner->nextBaseCoordinates.x - runner->positionStored.x;
                delta.y = runner->nextBaseCoordinates.y - runner->positionStored.y;
                delta.z = runner->nextBaseCoordinates.z - runner->positionStored.z;
            } else {
                startRemaining = -runner->percentTowardsNextBase_stored;
                remaining = -runner->percentTowardsNextBase;
                delta.x = runner->currentBaseCoordinates.x - runner->positionStored.x;
                delta.y = runner->currentBaseCoordinates.y - runner->positionStored.y;
                delta.z = runner->currentBaseCoordinates.z - runner->positionStored.z;
            }
            if (0.0f == startRemaining) {
                work.xyz.x = straightX;
                work.xyz.y = straightY;
                work.xyz.z = straightZ;
            } else {
                progress = 1.0f - remaining / startRemaining;
                delta.x *= progress;
                delta.y *= progress;
                delta.z *= progress;
                work.xyz.x = runner->positionStored.x + delta.x;
                work.xyz.y = runner->positionStored.y + delta.y;
                work.xyz.z = runner->positionStored.z + delta.z;
            }
            runner->position.x = work.xyz.x;
            runner->position.y = work.xyz.y;
            runner->position.z = work.xyz.z;
        } else if (runner->offsetFromNormalRunningPathInd != FALSE && runner->roundingInitiaializedInd == FALSE) {
            if (runner->runningDirectionCode != RUNNER_MOVEMENT_STOPPED && runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_NONE && runner->turningAroundInd != TRUE) {
                runner->roundingStrengthPercent += roundingStrengthPerFrame;
            }
            if (runner->roundingStrengthPercent < 0.0f) {
                runner->roundingStrengthPercent = 0.0f;
            }
            if (runner->roundingStrengthPercent > 1.0f) {
                runner->roundingStrengthPercent = 1.0f;
            }
            delta.x = work.xyz.x - straightX;
            delta.y = work.xyz.y - straightY;
            delta.z = work.xyz.z - straightZ;
            delta.x *= runner->roundingStrengthPercent;
            delta.y *= runner->roundingStrengthPercent;
            delta.z *= runner->roundingStrengthPercent;
            runner->position.x = straightX + delta.x;
            runner->position.y = straightY + delta.y;
            runner->position.z = straightZ + delta.z;
            runner->offsetPositionForRoundingInd = TRUE;
            runner->unused_always0 = 0;
        } else {
            runner->roundingStrengthPercent = 0.0f;
            if (runner->offsetPositionForRoundingInd == FALSE) {
                runner->position.x = straightX;
                runner->position.y = straightY;
                runner->position.z = straightZ;
            } else {
                if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                    runner->roundingInitiaializedInd = TRUE;
                }
                if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                    startRemaining = 1.0f - runner->percentTowardsNextBase_stored;
                    remaining = 1.0f - runner->percentTowardsNextBase;
                    if (remaining > startRemaining) {
                        startRemaining += 1.0f;
                    }
                    delta.x = runner->nextBaseCoordinates.x - runner->positionStored.x;
                    delta.y = runner->nextBaseCoordinates.y - runner->positionStored.y;
                    delta.z = runner->nextBaseCoordinates.z - runner->positionStored.z;
                } else {
                    startRemaining = -runner->percentTowardsNextBase_stored;
                    remaining = -runner->percentTowardsNextBase;
                    delta.x = runner->currentBaseCoordinates.x - runner->positionStored.x;
                    delta.y = runner->currentBaseCoordinates.y - runner->positionStored.y;
                    delta.z = runner->currentBaseCoordinates.z - runner->positionStored.z;
                }
                if (0.0f == startRemaining) {
                    work.xyz.x = straightX;
                    work.xyz.y = straightY;
                    work.xyz.z = straightZ;
                } else {
                    progress = 1.0f - remaining / startRemaining;
                    delta.x *= progress;
                    delta.y *= progress;
                    delta.z *= progress;
                    work.xyz.x = runner->positionStored.x + delta.x;
                    work.xyz.y = runner->positionStored.y + delta.y;
                    work.xyz.z = runner->positionStored.z + delta.z;
                }
                runner->position.x = work.xyz.x;
                runner->position.y = work.xyz.y;
                runner->position.z = work.xyz.z;
            }
        }
    } while (0);
    runner->position.y = 0.0f;
}

// .text:0x0007FFD0 size:0x58 mapped:0x806BF064
void running_lerpBetweenBases(VecXYZ* out, int fromBase, int toBase, f32 t) {
    VecXZ delta;

    delta.x = baseCoordsForRunning[toBase].x - baseCoordsForRunning[fromBase].x;
    delta.z = baseCoordsForRunning[toBase].z - baseCoordsForRunning[fromBase].z;

    delta.x *= t;
    delta.z *= t;
    out->x = delta.x + baseCoordsForRunning[fromBase].x;
    out->z = delta.z + baseCoordsForRunning[fromBase].z;
    out->y = 0.0f;
}

// .text:0x0007FED4 size:0xFC mapped:0x806BEF68
void running_basePathPosition(VecXYZ* out, f32 basesRan, f32 percent) {
    VecXZ result;
    int start;
    int count;

    if (basesRan < 1.0f) {
        start = 0;
        count = 4;
    } else if (basesRan < 2.0f) {
        start = 3;
        count = 4;
    } else if (basesRan < 3.0f) {
        start = 6;
        count = 4;
    } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        start = 9;
        count = 4;
    } else {
        start = 9;
        count = 3;
    }

    spline2D_evaluatePoints(percent, &result,
                              &baseRoundingPathPoints[g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT][start],
                              count);
    out->x = result.x;
    out->z = result.z;
    out->y = 0.0f;
}

// .text:0x0007FEA8 size:0x2C mapped:0x806BEF3C
void running_setDesiredDirection(int runnerIdx, int direction) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->rosterID < 0) {
        return;
    }
    if (direction == RUNNER_MOVEMENT_NONE) {
        return;
    }
    runner->runningDirectionDesired = direction;
}

// .text:0x0007FD90 size:0x118 mapped:0x806BEE24
void running_updateRunner_chooseDirection(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int override;

    if ((runner->runningToDugoutInd == 0 || runner->runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_NONE) && runner->actionCode == RUNNER_ACTION_NONE) {
#if VERSION < VERSION_JP // during the cooldown the demos also hold back the game's own direction changes
        if (runner->framesSinceLastDirectionChange < runnerTimingConsts[VIDEO_RATE].directionChangeCooldown &&
            (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS)) {
            return;
        }
        {
#else
        if (runner->framesSinceLastDirectionChange >= runnerTimingConsts[VIDEO_RATE].directionChangeCooldown ||
            (runner->runningDirectionCode != RUNNER_MOVEMENT_FORWARDS && runner->runningDirectionCode != RUNNER_MOVEMENT_BACKWARDS)) {
#endif
            u8 desired = runner->runningDirectionDesired;

            if (desired != RUNNER_MOVEMENT_NONE) {
                if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                    if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                        runner->nextDirectionBeingProcessed = desired;
                    }
                } else {
                    if ((runnerIdx != RUNNER_SLOT_BATTER || runner->nextBase != BASE_FIRST) &&
                        runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                        runner->nextDirectionBeingProcessed = desired;
                    }
                    if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS && runner->tagUpStatus != TAG_UP_TYPE_3 &&
                        runner->baseStandingOn >= 0) {
                        runner->nextDirectionBeingProcessed = RUNNER_MOVEMENT_NONE;
                    }
                }
            }
        }
        override = running_getDirectionOverride(runnerIdx);
        if (override != RUNNER_MOVEMENT_NONE) {
            runner->nextDirectionBeingProcessed = override;
        }
    }
}

// .text:0x0007FA78 size:0x318 mapped:0x806BEB0C
int running_getDirectionOverride(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    s16 prevent;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
            return RUNNER_MOVEMENT_STOPPED;
        }
        if (g_Minigame.ccs.chompState == CCS_CHOMP_STATE_PICK_TARGETS || g_Minigame.ccs.chompState == CCS_CHOMP_STATE_CHASE) {
            return RUNNER_MOVEMENT_STOPPED;
        }
        return RUNNER_MOVEMENT_NONE;
    }
    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_BASERUNNING) {

        if (g_Ball.framesSinceHit <= 0) {
            return RUNNER_MOVEMENT_NONE;
        }
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF) {
            if (runnerIdx != RUNNER_SLOT_BATTER && runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED && runner->runningDirectionDesired == RUNNER_MOVEMENT_NONE &&
                g_Ball.framesSincePickOff == runnerTimingConsts[VIDEO_RATE].pickoffOverrideFrame) {
                return RUNNER_MOVEMENT_BACKWARDS;
            }
        } else if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL) {
            if (runnerIdx != RUNNER_SLOT_BATTER && runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED && runner->runningDirectionDesired == RUNNER_MOVEMENT_NONE &&
                g_Ball.framesSincePickOff == runnerTimingConsts[VIDEO_RATE].pickoffOverrideFrame) {
                return RUNNER_MOVEMENT_BACKWARDS;
            }
        }
        if (runnerIdx == RUNNER_SLOT_BATTER) {
            if (runner->fractionalBasesRan < 1.0f && runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE &&
                g_FieldingLogic.infieldFlyIndicator == 0 && g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) {
                return RUNNER_MOVEMENT_FORWARDS;
            }
        } else if (runner->leadOffStatus == LEADOFF_STATUS_LEADING_OFF) {
            return RUNNER_MOVEMENT_FORWARDS;
        }
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            return RUNNER_MOVEMENT_FORWARDS;
        }
        if (g_Ball.framesSinceHit == 5) {
            return RUNNER_MOVEMENT_FORWARDS;
        }
    }
    prevent = runner->movementRestrictions;
    if (prevent & RUNNER_RESTRICTION_NO_CROSSING_PLATE) {
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            return RUNNER_MOVEMENT_STOPPED;
        }
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS && runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
            return RUNNER_MOVEMENT_STOPPED;
        }
    } else if (prevent & RUNNER_RESTRICTION_NO_FORWARD) {
        if ((runner->baseRoundingState != BASE_ROUNDING_STATE_OVERRUN_1B || runner->overrun1BStage == OVERRUN_STAGE_NONE) && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            return RUNNER_MOVEMENT_STOPPED;
        }
#if VERSION >= VERSION_JP // the demos only hold back a runner who has stopped
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
#else
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS && runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
#endif
            return RUNNER_MOVEMENT_STOPPED;
        }
    } else if (prevent & RUNNER_RESTRICTION_NO_BACKWARD) {
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
            return RUNNER_MOVEMENT_STOPPED;
        }
#if VERSION >= VERSION_JP // the demos hold back only a runner who has stopped
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
#else
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS && runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
#endif
            return RUNNER_MOVEMENT_STOPPED;
        }
    } else if (runner->movementRestrictions_stored & RUNNER_RESTRICTION_NO_CROSSING_PLATE) {
        if ((prevent & RUNNER_RESTRICTION_NO_FORWARD) == 0 && g_Ball.framesSinceHit > 0 &&
            (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) &&
            runner->tagUpStatus == TAG_UP_TYPE_NONE) {
            return RUNNER_MOVEMENT_FORWARDS;
        }
    } else if (runner->movementRestrictions_stored & RUNNER_RESTRICTION_RESUME_TAG_UP) {
        if ((prevent & RUNNER_RESTRICTION_NO_BACKWARD) == 0 &&
            (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED)) {
            return RUNNER_MOVEMENT_BACKWARDS;
        }
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
        return RUNNER_MOVEMENT_BACKWARDS;
    }
    return RUNNER_MOVEMENT_NONE;
}

// .text:0x0007F9C4 size:0xB4 mapped:0x806BEA58
void running_updateRunner_roundBaseOrDugout(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->runningToDugoutInd != 0) {
        runner->baseRoundingState = BASE_ROUNDING_STATE_NONE;
        runner->actionCode = RUNNER_ACTION_NONE;
        return;
    }
    running_roundBaseDecision(runnerIdx);
    running_triggerSlideOrBodyCheck(runnerIdx);
    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        if (runnerIdx == RUNNER_SLOT_BATTER && runner->nextBase == BASE_FIRST) {
            running_overrun1BIndicator();
        } else if (runner->baseRoundingState == BASE_ROUNDING_STATE_OVERRUN_1B) {
            runner->baseRoundingState = BASE_ROUNDING_STATE_NONE;
        }
        running_sendOutRunnerToDugout(runnerIdx);
    }
}

static inline InMemFielder* getFielder(s32 fielderIndex) {
    return &g_Fielders[fielderIndex];
}

// .text:0x0007F494 size:0x530 mapped:0x806BE528
int running_triggerSlideOrBodyCheck(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int bodyCheckChance = 0;
    u8 direction;
    int framesToBase;
    f32 framesExact;
    int frameDiff;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        return 0;
    }
    if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD &&
        runner->runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY) {
        return 0;
    }
    if (runner->baseStandingOn >= 0) {
        return 0;
    }
    direction = runner->runningDirectionCode;
    if (!((direction == RUNNER_MOVEMENT_FORWARDS && runner->percentRanPerFrame > 0.0f) ||
          (direction == RUNNER_MOVEMENT_BACKWARDS && runner->percentRanPerFrame < 0.0f))) {
        return 0;
    }
    if (runner->actionCode != RUNNER_ACTION_NONE) {
        return 1;
    }
    if (runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE) {
        return 0;
    }
    if (runner->nextBase == BASE_FIRST) {
        return 0;
    }
    if (direction == RUNNER_MOVEMENT_BACKWARDS) {
        if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN && runner->currentBase != runner->startingBase_baseAchieved) {
            return 0;
        }
        if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
            return 0;
        }
    }
    if (direction == RUNNER_MOVEMENT_FORWARDS) {
        framesExact = runner->percentLeftToNextBaseReach / runner->percentRanPerFrame;
    } else {
        framesExact = runner->percentPastCurrentBaseReach / -runner->percentRanPerFrame;
    }
    framesToBase = (int)framesExact + 1;
    if (g_Ball.ballState == BALL_STATE_THROWN) {
        if (g_FieldingLogic.locationThrownTo == runner->baseRunningTowards) {
            frameDiff = g_Ball.framesUntilThrowReachesDest + BODY_CHECK_FRAMES - framesToBase;
            if (frameDiff >= runnerTimingConsts[VIDEO_RATE].bodyCheckWindowMin && frameDiff <= runnerTimingConsts[VIDEO_RATE].bodyCheckWindowMax) {
                bodyCheckChance = 1;
            }
        }
    } else if (g_Ball.ballState == BALL_STATE_HELD) {
        frameDiff = BODY_CHECK_FRAMES - g_Ball.timeSinceBallPickedUp - framesToBase;
        if (frameDiff >= runnerTimingConsts[VIDEO_RATE].bodyCheckWindowMin && frameDiff <= runnerTimingConsts[VIDEO_RATE].bodyCheckWindowMax) {
            bodyCheckChance = 1;
        }
    }
    if (framesToBase < FRAMES(runnerCharConsts.byChar[runner->charID].slideMinFrames) || framesToBase > FRAMES(runnerCharConsts.byChar[runner->charID].slideMaxFrames)) {
        return 0;
    }
    runner->actionCode = RUNNER_ACTION_SLIDE;
    runner->actionFrames_countUp = 0;
    runner->actionFrames_countDown = framesToBase;
    runner->actionStage = RUNNER_ACTION_STAGE_MOVING;
    if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
        runner->actionInForwardDirectionInd = TRUE;
        if (bodyCheckChance && runner->forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE &&
            runner->mashPercent >= runnerStaminaConsts.bodyCheckMinMash &&
            checkFieldingStat(g_GameLogic.teamBatting, runner->rosterID, FIELDING_ABILITY_BODY_CHECK) &&
            g_FieldingLogic.baseCoveredInd[runner->baseRunningTowards] != FALSE &&
            ((g_Ball.fielderWBallIndex >= 0 &&
#if VERSION >= VERSION_JP // in the demos any fielder with the ball counts
              g_Ball.fielderWBallIndex == g_FieldingLogic.fielderAssignedLocationIndex[runner->baseRunningTowards] &&
#endif
              g_Ball.timeSinceBallPickedUp <= 9) ||
             (g_FieldingLogic.locationThrownTo == runner->baseRunningTowards &&
              g_Ball.framesUntilThrowReachesDest < 15))) {
            int fielderIdx = g_FieldingLogic.fielderAssignedLocationIndex[runner->baseRunningTowards];
            u8 weight = runner->weight;
            u8 probability = bodyCheckProbabilities[weight][getFielder(fielderIdx)->Weight];

            g_Fielders[fielderIdx].bodyCheckResult = BODY_CHECK_RESULT_FIELDER_WON;
            g_Fielders[fielderIdx].bodyCheckBase = runner->baseRunningTowards;
            if (RandomInt_Game(100) < probability) {
                runner->actionCode = RUNNER_ACTION_BODY_CHECK_WON;
                if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamBatting) {
                    starMissionsQuantityBased(STAR_MISSION_EVENT_BODY_CHECK, runner->rosterID);
                }
            } else {
                runner->actionCode = RUNNER_ACTION_BODY_CHECK_FAILED;
                if (g_GameLogic.teamIsCPU[g_GameLogic.teamBatting] == FALSE) {
                    rumblePlayer(g_GameLogic.teamBatting, 2);
                }
            }
            starSparks_startForFieldingAbility(hugeAnimStruct.objects[runnerIdx + 9], FIELDING_ABILITY_BODY_CHECK);
            playCharacterSound(runner->charID, VOICE_DEAD_BALL);
            playSoundEffect(SFX_BODY_CHECK);
            camera_zoomInDuringFielderAction_slide_clamber_wallJump(4, 0, base_MoundCoordinates[runner->baseRunningTowards].x,
                                                                    0.0f,
                                                                    base_MoundCoordinates[runner->baseRunningTowards].z);
        }
    } else {
        runner->actionInForwardDirectionInd = FALSE;
    }
    if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && runner->baseRunningTowards != runner->startingBase_baseAchieved) {
        runner->forceOutType_unsed = 1;
    }
    if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN && runner->baseRunningTowards == runner->startingBase_baseAchieved) {
        runner->forceOutType_unsed = 2;
    }
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK &&
        (runner->steal_forcedBaseToGoToOnWalk > runner->currentBase ||
         (runner->forcedToAdvanceInd != FALSE && runner->currentBase == runner->startingBase_baseAchieved))) {
        runner->forceOutType_unsed = 3;
    }
    return 1;
}

// .text:0x0007F2D8 size:0x1BC mapped:0x806BE36C
BOOL running_overrun1BIndicator(void) {
    // Kept goto: setting the overrun fields where the test is moves the block in the object.
    InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_BATTER];

    if (runner->actionCode == RUNNER_ACTION_NONE && runner->overrun1BDoneChecking == 0) {
        if (runner->overrun1BStage != OVERRUN_STAGE_NONE) {
            return 1;
        }
        if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT) {
            if (runner->fractionalBasesRan < 0.5f ||
                (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && runner[1].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                 (runner[1].baseStandingOn == BASE_FIRST ||
                  (g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW && runner[1].fractionalBasesRan < 1.5f))) ||
                ((g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR || !(g_Ball.maxYOfHit > 15.0f)) &&
                 (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT ||
                  (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW && g_Ball.ballVelocity < 0.2f) ||
                  (g_Ball.fielderWBallIndex >= 0 && g_Ball.ballDistanceFromBase[BASE_FIRST] < 25.0f) ||
                  (g_Ball.fielderWBallIndex == FIELDING_POSITION_RIGHT_FIELD && runner->fractionalBasesRan <= 0.75f) ||
                  (g_FieldingLogic.locationThrownTo == COVER_LOCATION_FIRST && g_Ball.ballState == BALL_STATE_THROWN &&
                   runner->framesToNextBase + 30 > g_Ball.framesUntilThrowReachesDest)))) {
                goto isOverrun1st;
            }
            runner->overrun1BDoneChecking = 1;
        }
    }
    if (runner->baseRoundingState == BASE_ROUNDING_STATE_OVERRUN_1B) {
        runner->baseRoundingState = BASE_ROUNDING_STATE_NONE;
    }
    return 0;
isOverrun1st:
    runner->baseRoundingState = BASE_ROUNDING_STATE_OVERRUN_1B;
    if (runner->fractionalBasesRan > 0.8f) {
        runner->overrun1BStage = OVERRUN_STAGE_PENDING;
    }
    return 1;
}

// .text:0x0007ECFC size:0x5DC mapped:0x806BDD90
int running_roundBaseDecision(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    BOOL dontRound = 0;
    f32 effectiveDistance = 100.0f;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        runner->baseRoundingState = BASE_ROUNDING_STATE_ROUND_BASE;
        runner->offsetFromNormalRunningPathInd = TRUE;
        return 1;
    }

    if (runner->baseRoundingState == BASE_ROUNDING_STATE_ROUND_BASE) {
        runner->baseRoundingState = BASE_ROUNDING_STATE_NONE;
    }
    runner->offsetFromNormalRunningPathInd = FALSE;

    if (g_Ball.framesSinceHit <= 0 && g_Practice.selectedPracticeType != PRACTICE_TYPE_BASERUNNING) {
        return 0;
    }
    if (runner->actionCode != RUNNER_ACTION_NONE) {
        return 0;
    }
    if (runner->baseRoundingState == BASE_ROUNDING_STATE_OVERRUN_1B) {
        return 0;
    }

    if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
        dontRound = 1;
    } else {
        if (g_FieldingLogic.locationThrownTo >= 0) {
#ifdef __MWERKS__
            f32 dx = base_MoundCoordinates[runner->baseRunningTowards].x - g_Ball.throwTarget.x;
            f32 dz = base_MoundCoordinates[runner->baseRunningTowards].z - g_Ball.throwTarget.z;
#else
            // BUG: without a base ahead (0xFF), the console reads entry 255 of the table, which is in runnerVelocityLookup.
            BOOL noBase = runner->baseRunningTowards == RUNNER_NOT_RUNNING_TOWARDS;
            f32 dx = (noBase ? runnerVelocityLookup[0][20] : base_MoundCoordinates[runner->baseRunningTowards].x) - g_Ball.throwTarget.x;
            f32 dz = (noBase ? runnerVelocityLookup[0][21] : base_MoundCoordinates[runner->baseRunningTowards].z) - g_Ball.throwTarget.z;
#endif
            f32 sqx;
            f32 sqz;
            f32 distTargetToBase;
            f32 distContactToTarget;

            sqx = dx * dx;
            sqz = dz * dz;
            distTargetToBase = dolsqrtf2(sqx + sqz);

            dx = g_Ball.ballPosition.x - g_Ball.throwTarget.x;
            dz = g_Ball.ballPosition.z - g_Ball.throwTarget.z;
            sqx = dx * dx;
            sqz = dz * dz;
            distContactToTarget = dolsqrtf2(sqx + sqz);

            effectiveDistance = distTargetToBase + distContactToTarget;
        }

        if (runner->distanceFromBall < 15.0f) {
            dontRound = 1;
        } else if (effectiveDistance < 20.0f) {
            dontRound = 1;
        } else if (g_Pitcher.strikeOutOrWalk >= AT_BAT_END_WALK) {
            dontRound = 1;
        } else if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT &&
                   (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED || g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED) &&
                   runner->percentTowardsNextBase < 0.7f) {
            dontRound = 1;
        } else if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL) {
            dontRound = 1;
        }

        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            dontRound = 0;
        }

        if (dontRound && g_Ball.ballState == BALL_STATE_HIT && g_Ball.ballZoneAwayFromHome >= BALL_ZONE_IF_DIRT &&
            g_Ball.ballVelocity > 0.35f && runner->percentTowardsNextBase >= 0.65f &&
            runner->percentTowardsNextBase <= 0.8f &&
            g_Ball.ballDistanceFromHome > 2.0f + g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate &&
            g_Ball.ballDistanceFromHome > 2.0f + g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate) {
            if (g_Ball.ballDistanceFromHome > 2.0f + g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate &&
                g_Ball.ballDistanceFromHome > 2.0f + g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate) {
                dontRound = 0;
            } else if (g_Fielders[FIELDING_POSITION_SECOND_BASE].groundDistanceFromBall > g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate - g_Ball.ballDistanceFromHome &&
                       g_Fielders[FIELDING_POSITION_SHORTSTOP].groundDistanceFromBall > g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate - g_Ball.ballDistanceFromHome) {
                dontRound = 0;
            }
        }
    }

#ifdef __MWERKS__
    if (g_Ball.ballState == BALL_STATE_HELD && g_Ball.ballDistanceFromBase[runner->baseRunningTowards] < 25.0f &&
        runner->percentTowardsNextBase > 0.5f) {
#else
    // BUG: without a base ahead (0xFF), the console reads the hits of a team in g_Scores as a float, which is close to 0.
    if (g_Ball.ballState == BALL_STATE_HELD &&
        (runner->baseRunningTowards == RUNNER_NOT_RUNNING_TOWARDS || g_Ball.ballDistanceFromBase[runner->baseRunningTowards] < 25.0f) &&
        runner->percentTowardsNextBase > 0.5f) {
#endif
        dontRound = 1;
    }

    if ((runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) && 0.0f == runner->roundingStrengthPercent &&
        (runner->percentTowardsNextBase < 0.5f || runner->fractionalBasesRan >= 3.0f)) {
        dontRound = 1;
    }

    if (runner->overrunBaseStage != OVERRUN_STAGE_RETURN && dontRound) {
        runner->offsetFromNormalRunningPathInd = FALSE;
        return 0;
    }
    runner->baseRoundingState = BASE_ROUNDING_STATE_ROUND_BASE;
    runner->offsetFromNormalRunningPathInd = TRUE;
    if (runner->baseStandingOn >= 0) {
        runner->roundingStrengthPercent = 1.0f;
    }
    return 1;
}

// .text:0x0007EBD4 size:0x128 mapped:0x806BDC68
void running_sendOutRunnerToDugout(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
        return;
    }
    if (runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
        if (runner->runningToDugoutInd != 0) {
            return;
        }
        if (runner->actionCode != RUNNER_ACTION_NONE) {
            if (runner->actionStage == RUNNER_ACTION_STAGE_OUT) {
                runner->actionCode = RUNNER_ACTION_NONE;
                runner->actionStage = RUNNER_ACTION_STAGE_NONE;
            } else {
                return;
            }
        }
        if (runner->forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
            if (runner->overrun1BStage != OVERRUN_STAGE_NONE) {
                if (runner->overrun1BStage == OVERRUN_STAGE_RETURN) {
                    runner->baseRoundingState = BASE_ROUNDING_STATE_NONE;
                    runner->overrun1BStage = OVERRUN_STAGE_NONE;
                } else {
                    return;
                }
            } else if (!(runner->percentTowardsNextBase < 0.8f)) {
                if (runner->runningDirectionCode != RUNNER_MOVEMENT_STOPPED) {
                    return;
                }
            }
        }
        runner->runningToDugoutInd = 1;
        runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_NONE;
        runner->overrun1BStage = OVERRUN_STAGE_NONE;
    } else {
        if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
            return;
        }
        if (runner->actionCode != RUNNER_ACTION_NONE) {
            if (runner->actionStage == RUNNER_ACTION_STAGE_OUT) {
                runner->actionCode = RUNNER_ACTION_NONE;
                runner->actionStage = RUNNER_ACTION_STAGE_NONE;
            } else {
                return;
            }
        }
        runner->runningToDugoutInd = 1;
        runner->runningToDugoutStage = RUNNING_TO_DUGOUT_STAGE_NONE;
    }
}

// .text:0x0007EA68 size:0x16C mapped:0x806BDAFC
void running_atBatSteals_humanInput(void) {
    InputStruct* inputs = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];

    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_PRE_PITCH ||
        g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_WINDUP ||
        g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_IN_AIR) {
        if (ACTIVE_TUTORIAL()) {
            inputs = &g_Practice.inputs[g_GameLogic.teamBatting];
        }
        if (inputs->newButtonInput & INPUT_BUTTON_Y) {
            if (inputs->controlStickAngle < 0) {
                int i;
                for (i = 1; i <= RUNNER_SLOT_COUNT - 1; i++) {
                    if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE && g_Runners[i].stealingStatus == STEALING_STATUS_NONE) {
                        g_Runners[i].stealingStatus = STEALING_STATUS_REQUESTED;
                    }
                }
            } else {
                if (inputs->controlStickAngle >= 0x1C0 && inputs->controlStickAngle <= 0x640) {
                    g_Runners[RUNNER_SLOT_FROM_FIRST].stealingStatus = STEALING_STATUS_REQUESTED;
                }
                if (inputs->controlStickAngle >= 0x5C0 && inputs->controlStickAngle <= 0xA40) {
                    g_Runners[RUNNER_SLOT_FROM_SECOND].stealingStatus = STEALING_STATUS_REQUESTED;
                }
                if (inputs->controlStickAngle >= 0x9C0 && inputs->controlStickAngle <= 0xE40) {
                    g_Runners[RUNNER_SLOT_FROM_THIRD].stealingStatus = STEALING_STATUS_REQUESTED;
                }
            }
        }
    }
}

static inline void running_handleRetreatInput(InputStruct* inputs) {
    s32 extra; /* The retail retreat loop tests this count but never increments it. */
    int desiredBase;
    InMemRunnerType* runner;
    int i;

    desiredBase = -1;
    if (!(inputs->controlStickAngle >= ANGLE4K(225) && inputs->controlStickAngle < ANGLE4K(315))) {
        if (inputs->controlStickAngle >= ANGLE4K(135)) {
            desiredBase = BASE_THIRD;
        } else if (inputs->controlStickAngle >= ANGLE4K(45)) {
            desiredBase = BASE_SECOND;
        } else {
            desiredBase = BASE_FIRST;
        }
    }
    if (desiredBase < 0) {
        return;
    }
    i = 0;
    extra = 0;
    runner = g_Runners;
    for (; i < RUNNER_SLOT_COUNT; runner++, i++) {
        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD && runner->currentBase == desiredBase) {
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED ||
                    runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
                    if (g_Runners[i].rosterID >= 0) {
                        g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                    }
                    return;
                }
                if (!(inputs->newButtonInput & INPUT_BUTTON_X)) {
                    return;
                }
                if (g_Runners[i].rosterID >= 0) {
                    g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_STOPPED;
                }
                return;
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED ||
                    runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
                    if (g_Runners[i].rosterID >= 0) {
                        g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                    }
                    return;
                }
            } else if (inputs->newButtonInput & INPUT_BUTTON_X) {
                if (g_Runners[i].rosterID >= 0) {
                    g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                }
                return;
            }
            if (extra >= 2) {
                return;
            }
        }
    }
}

// .text:0x0007E2BC size:0x7AC mapped:0x806BD350
void running_liveBall_human(void) {
    InMemRunnerType* runner;
    InMemRunnerType* scan;
    int desiredBase;
    int scanIndex;
    BOOL stopInput;
    u16 input;
    InputStruct* inputs = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.guidedMessageActive != 0) {
        return;
    }
    if (ACTIVE_TUTORIAL()) {
        inputs = &g_Practice.inputs[g_GameLogic.teamBatting];
    }
    input = inputs->buttonInput;
    if (g_Ball.framesSinceHit < 30) {
        input = inputs->newButtonInput;
    }

    if (inputs->controlStickAngle < 0) {
        stopInput = FALSE;
        runner = g_Runners;
        scan = runner;
        for (scanIndex = 0; scanIndex < RUNNER_SLOT_COUNT; scan++, scanIndex++) {
            if (scan->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                if (scan->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                    if (scan->nextDirectionBeingProcessed != RUNNER_MOVEMENT_STOPPED && scan->nextDirectionBeingProcessed != RUNNER_MOVEMENT_FORWARDS &&
                        (inputs->newButtonInput & INPUT_BUTTON_Y)) {
                        stopInput = TRUE;
                        break;
                    }
                } else if (scan->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && scan->currentBase != BASE_HOME &&
                           scan->nextDirectionBeingProcessed != RUNNER_MOVEMENT_STOPPED && scan->nextDirectionBeingProcessed != RUNNER_MOVEMENT_BACKWARDS &&
                           (inputs->newButtonInput & INPUT_BUTTON_X)) {
                    stopInput = TRUE;
                    break;
                }
            }
        }
        if (stopInput) {
            for (scanIndex = 0; scanIndex < RUNNER_SLOT_COUNT; scanIndex++) {
                if (runner[scanIndex].runnerStatus == RUNNER_STATUS_ON_FIELD && runner[scanIndex].rosterID >= 0) {
                    runner[scanIndex].runningDirectionDesired = RUNNER_MOVEMENT_STOPPED;
                }
            }
        } else {
            for (scanIndex = 0; scanIndex < RUNNER_SLOT_COUNT; scanIndex++, runner++) {
                if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
                            if (input & INPUT_BUTTON_X) {
                                if (runner->rosterID >= 0) {
                                    runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                                }
                            } else if ((inputs->newButtonInput & INPUT_BUTTON_Y) && runner->rosterID >= 0) {
                                runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                            }
                        }
                    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
                            if (inputs->newButtonInput & INPUT_BUTTON_X) {
                                if (runner->rosterID >= 0) {
                                    runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                                }
                            } else if ((input & INPUT_BUTTON_Y) && runner->rosterID >= 0) {
                                runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                            }
                        }
                    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_OVERRUN_BASE && (input & INPUT_BUTTON_Y)) {
                        if (runner->rosterID >= 0) {
                            runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                        }
                    } else if (inputs->newButtonInput & INPUT_BUTTON_Y) {
                        if (runner->rosterID >= 0) {
                            runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                        }
                    } else if (inputs->newButtonInput & INPUT_BUTTON_X) {
                        if (runner->rosterID >= 0) {
                            runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                        }
                    }
                }
            }
        }
        if (inputs->newButtonInput & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_X | INPUT_BUTTON_Y)) {
            g_Runners[RUNNER_SLOT_BATTER].mashPressedThisFrame = TRUE;
            g_Runners[RUNNER_SLOT_FROM_FIRST].mashPressedThisFrame = TRUE;
            g_Runners[RUNNER_SLOT_FROM_SECOND].mashPressedThisFrame = TRUE;
            g_Runners[RUNNER_SLOT_FROM_THIRD].mashPressedThisFrame = TRUE;
        }
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
            return;
        }
        if (g_Practice.instructionNumber < 0) {
            return;
        }
        if (g_Practice.practice_runner_countInputForMashing == 0) {
            return;
        }
        g_Runners[RUNNER_SLOT_BATTER].mashPressedThisFrame = TRUE;
        g_Runners[RUNNER_SLOT_FROM_FIRST].mashPressedThisFrame = TRUE;
        g_Runners[RUNNER_SLOT_FROM_SECOND].mashPressedThisFrame = TRUE;
        g_Runners[RUNNER_SLOT_FROM_THIRD].mashPressedThisFrame = TRUE;
        return;
    }
    if (input & INPUT_BUTTON_Y) {
        int i;
        int numFound;

        desiredBase = -1;
        if (inputs->controlStickAngle >= ANGLE4K(225) && inputs->controlStickAngle < ANGLE4K(315)) {
            desiredBase = BASE_HOME;
        } else if (inputs->controlStickAngle >= ANGLE4K(135)) {
            desiredBase = BASE_THIRD;
        } else if (inputs->controlStickAngle >= ANGLE4K(45)) {
            desiredBase = BASE_SECOND;
        }
        if (desiredBase < 0) {
            return;
        }
        for (i = RUNNER_SLOT_COUNT - 1, numFound = 0; i >= 0; i--) {
            runner = &g_Runners[i];
            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD && runner->nextBase == desiredBase) {
                if (numFound) {
                    if ((s8)runner->advanceTwoRunnersInSameBaselineCount <= 0) {
                        runner->advanceTwoRunnersInSameBaselineCount = 1;
                    } else {
                        runner->advanceTwoRunnersInSameBaselineCount++;
                    }
                    runner->advanceTwoRunnersInSameBaselineTimer = runnerTimingConsts[VIDEO_RATE].sameBaselineAdvanceTimer;
                    if ((s8)runner->advanceTwoRunnersInSameBaselineCount <= runnerTimingConsts[VIDEO_RATE].sameBaselineAdvanceMaxCount) {
                        return;
                    }
                }
                if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                    if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
                        if (g_Runners[i].rosterID >= 0) {
                            g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                        }
                        return;
                    }
                    if (numFound) {
                        return;
                    }
                    numFound++;
                } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                    if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
                        if (g_Runners[i].rosterID >= 0) {
                            g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                        }
                        return;
                    }
                    if (!(inputs->newButtonInput & INPUT_BUTTON_Y)) {
                        return;
                    }
                    if (g_Runners[i].rosterID >= 0) {
                        g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_STOPPED;
                    }
                    return;
                } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_OVERRUN_BASE && (input & INPUT_BUTTON_Y)) {
                    if (g_Runners[i].rosterID >= 0) {
                        g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                    }
                    return;
                } else {
                    if (!(inputs->newButtonInput & INPUT_BUTTON_Y)) {
                        return;
                    }
                    if (g_Runners[i].rosterID >= 0) {
                        g_Runners[i].runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                    }
                    return;
                }
            }
        }
        return;
    }
    if (!(input & INPUT_BUTTON_X)) {
        return;
    }
    running_handleRetreatInput(inputs);
}

// .text:0x0007DD6C size:0x550 mapped:0x806BCE00
void ccs_running_main(void) {
    int i;

    running_beginFrame();
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        u8 stage;

        if (runner->runnerStatus == RUNNER_STATUS_NONE) {
            continue;
        }
        g_Minigame.runnerNum = i;
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_NONE) {
            runner->runningDirectionCode = RUNNER_MOVEMENT_STOPPED;
        }
        runner->turningAroundInd = FALSE;
        stage = g_Minigame.ccs.runnerChompHitState[g_Minigame.playerSlots.runnerPlayerIndex[i]];
        if (stage == 4) {
            continue;
        }
        if (stage == 1 || stage == 2) {
            ccs_runnerChompHit_updateKnockback(i);
        } else if (stage == 3) {
            ccs_runnerChompHit_recover(i);
        } else {
            ccs_humanDirectionInputIfLive(i);
            running_updateRunner(i);
        }
    }
    running_endFrame();
}

// .text:0x0007DD24 size:0x48 mapped:0x806BCDB8
void ccs_humanDirectionInputIfLive(int runnerIdx) {
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        ccs_humanDirectionInput(runnerIdx);
    }
}

// .text:0x0007DB30 size:0x1F4 mapped:0x806BCBC4
void ccs_humanDirectionInput(int runnerIdx) {
    InMemRunnerType* runner;
    InputStruct* inputs = &g_Controls[(s8)g_Minigame.runnerPlayerIndexU8[runnerIdx]];

    runner = &g_Runners[runnerIdx];
    if (minigame_getCcsAIControlledInd(g_Minigame.runnerPlayerIndexU8[runnerIdx])) {
        inputs = &g_Minigame.aiInputs[(s8)g_Minigame.runnerPlayerIndexU8[runnerIdx]];
    }

    if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
            if (inputs->newButtonInput & INPUT_BUTTON_X) {
                if (runner->rosterID >= 0) {
                    runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                }
            } else if (inputs->newButtonInput & INPUT_BUTTON_Y) {
                if (runner->rosterID >= 0) {
                    runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                }
            }
        } else if (inputs->newButtonInput & INPUT_BUTTON_Y) {
            if (runner->rosterID >= 0) {
                runner->runningDirectionDesired = RUNNER_MOVEMENT_STOPPED;
            }
        }
    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
        if (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED || runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
            if (inputs->newButtonInput & INPUT_BUTTON_X) {
                if (runner->rosterID >= 0) {
                    runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
                }
            } else if (inputs->newButtonInput & INPUT_BUTTON_Y) {
                if (runner->rosterID >= 0) {
                    runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
                }
            }
        } else if (inputs->newButtonInput & INPUT_BUTTON_X) {
            if (runner->rosterID >= 0) {
                runner->runningDirectionDesired = RUNNER_MOVEMENT_STOPPED;
            }
        }
    } else {
        if (inputs->buttonInput & INPUT_BUTTON_Y) {
            if (runner->rosterID >= 0) {
                runner->runningDirectionDesired = RUNNER_MOVEMENT_FORWARDS;
            }
        } else if (inputs->buttonInput & INPUT_BUTTON_X) {
            if (runner->rosterID >= 0) {
                runner->runningDirectionDesired = RUNNER_MOVEMENT_BACKWARDS;
            }
        }
    }

    if (inputs->newButtonInput & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_X | INPUT_BUTTON_Y)) {
        runner->mashPressedThisFrame = TRUE;
    }
}

// .text:0x0007D9DC size:0x154 mapped:0x806BCA70
void ccs_runnerChompHit_initKnockback(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    f32 magnitude = dolsqrtf2(g_Minigame.ccs.chompVelocity.x * g_Minigame.ccs.chompVelocity.x + g_Minigame.ccs.chompVelocity.z * g_Minigame.ccs.chompVelocity.z);

    runner->velocity.x = g_Minigame.ccs.chompVelocity.x / magnitude * ccs_gameplayConsts[VIDEO_RATE].knockbackSpeed;
    runner->velocity.z = g_Minigame.ccs.chompVelocity.z / magnitude * ccs_gameplayConsts[VIDEO_RATE].knockbackSpeed;
    runner->runningToDugoutFrameCounter = 0;
}

// .text:0x0007D920 size:0xBC mapped:0x806BC9B4
void ccs_runnerChompHit_updateKnockback(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (g_Minigame.ccs.runnerChompHitState[g_Minigame.playerSlots.runnerPlayerIndex[runnerIdx]] == 2) {
        if (g_Minigame.ccs.chompState == CCS_CHOMP_STATE_WAIT) {
            g_Minigame.ccs.runnerChompHitState[g_Minigame.playerSlots.runnerPlayerIndex[runnerIdx]] = 3;
            runner->runningToDugoutFrameCounter = 0;
        }
        return;
    }
    if (runner->runningToDugoutFrameCounter < ccs_timingConsts[VIDEO_RATE].knockbackFrames) {
        runner->position.x += runner->velocity.x;
        runner->position.z += runner->velocity.z;
    } else {
        g_Minigame.ccs.runnerChompHitState[g_Minigame.playerSlots.runnerPlayerIndex[runnerIdx]] = 2;
    }
    SATURATING_INCREMENT(runner->runningToDugoutFrameCounter);
}

// .text:0x0007D79C size:0x184 mapped:0x806BC830
void ccs_runnerChompHit_recover(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];

    if (runner->runningToDugoutFrameCounter <= 0) {
        running_basePathPosition(&runner->position, runner->fractionalBasesRan, runner->percentTowardsNextBase);
        runner->velocity.x = 0.0f;
        runner->velocity.z = 0.0f;
    }
    SATURATING_INCREMENT(runner->runningToDugoutFrameCounter);
    if (runner->runningToDugoutFrameCounter >= ccs_timingConsts[VIDEO_RATE].hitRecoverFrames) {
        g_Minigame.ccs.runnerChompHitState[g_Minigame.playerSlots.runnerPlayerIndex[runnerIdx]] = 0;
    }
}
