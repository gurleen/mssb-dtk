#include "game/ball/ball_trajectory.h"
#define REP_HEADER_DATA_FN getRepHeaderData_ballTrajectory
#include "header_rep_data.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "main/team_management/character_tables.h"

extern const f32 tagUpFromThirdMinBasesRan;

#define RUNNER_FROM_THIRD 3
// storedInningInfo.situation values set here. 14 is a fly ball with a runner on third that may tag up.
#define SITUATION_SAC_FLY 13
#define SITUATION_SAC_FLY_ATTEMPT 14

// .text:0x0009CAF0 size:0x2A0 mapped:0x806DBB84
void categorizeBallTrajectory(void) {
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        if (g_Ball.homeRunInd == TRUE) {
            if (g_Ball.homeRunClassification == HOME_RUN_CLASSIFICATION_LONG_HOME_RUN) {
                storedInningInfo.situation = 4;
                return;
            }
            if (g_Ball.Hit_VerticalAngle < 0x100) {
                storedInningInfo.situation = 8;
                return;
            }
            storedInningInfo.situation = 12;
            return;
        }

        if (g_Ball.ballAngleFromHome < ANGLE4K(90) - stadiumHitAngleCFOffsets[g_d_GameSettings.StadiumID]) {
            if (g_Ball.homeRunClassification == HOME_RUN_CLASSIFICATION_LONG_HOME_RUN) {
                storedInningInfo.situation = 3;
                return;
            }
            if (g_Ball.Hit_VerticalAngle < 0x100) {
                storedInningInfo.situation = 7;
                return;
            }
            storedInningInfo.situation = 11;
            return;
        }
        if (g_Ball.ballAngleFromHome > stadiumHitAngleCFOffsets[g_d_GameSettings.StadiumID] + ANGLE4K(90)) {
            if (g_Ball.homeRunClassification == HOME_RUN_CLASSIFICATION_LONG_HOME_RUN) {
                storedInningInfo.situation = 1;
                return;
            }
            if (g_Ball.Hit_VerticalAngle < 0x100) {
                storedInningInfo.situation = 5;
                return;
            }
            storedInningInfo.situation = 9;
            return;
        }
        if (g_Ball.homeRunClassification == HOME_RUN_CLASSIFICATION_LONG_HOME_RUN) {
            storedInningInfo.situation = 2;
            return;
        }
        if (g_Ball.Hit_VerticalAngle < 0x100) {
            storedInningInfo.situation = 6;
            return;
        }
        storedInningInfo.situation = 10;
        return;
    }

    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT) {
        return;
    }
    if (g_Runners[RUNNER_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD &&
        g_Ball.timeSinceBallPickedUp < 60 && g_Ball.framesSinceThrowStarted < 1 &&
        g_Runners[RUNNER_FROM_THIRD].tagUpStatus == TAG_UP_TYPE_NONE &&
        g_Runners[RUNNER_FROM_THIRD].fractionalBasesRan >= tagUpFromThirdMinBasesRan) {
        storedInningInfo.situation = SITUATION_SAC_FLY_ATTEMPT;
    }
    if (g_Runners[RUNNER_FROM_THIRD].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY &&
        storedInningInfo.situation == SITUATION_SAC_FLY_ATTEMPT && g_Ball.framesSinceBallHitGroundOrWasCaught <= 240 &&
        g_BallsStrikesOuts.storedOuts < 2) {
        storedInningInfo.situation = SITUATION_SAC_FLY;
        storedInningInfo.abResultFinal = DETAILED_RESULT_SAC_FLY;
    }
    if (storedInningInfo.situation == SITUATION_SAC_FLY_ATTEMPT &&
        (g_Runners[RUNNER_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_STOPPED ||
         g_Runners[RUNNER_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS)) {
        storedInningInfo.situation = 0;
    }
}

const f32 tagUpFromThirdMinBasesRan = 3.15f;
