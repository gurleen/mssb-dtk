#include "game/fielding/fielder.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/challenge/star_mission_data.h"
#include "game/math/vec_math.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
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
#include "game/stats/stat_lookups.h"
#include "main/model/model.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/animation/star_sparks.h"
#include "game/math/game_math.h"
#include "game/ball/collision_primitives.h"
#include "stl/math.h"
#include "stl/stdlib.h"
#include "stl/string.h"
#define REP_HEADER_DATA_FN getRepHeaderData_fielder
#include "header_rep_data.h"
#include "musyx/musyx.h"
#include "game/ball/foul_detection.h"
#include "game/sound/m_sound.h"
#include "game/match_setup/pause_menu.h"
#include "HugeAnimStruct.h"
#include "game/ball/ball_physics.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/star_dash.h"
#include "game/match_setup/roster_init.h"
#include "game/fielding/fielder_ai.h"
#include "game/math/saturating_increment.h"
#include "game/ball/ball_fielder_collision.h"
#include "game/frame_counts.h"
#include "main/effects/ball_water.h"
#include "game/match_setup/ai_tables.h"
#include "game/minigame/minigame_tables.h"
#include "game/stadium/stadium_framework.h"
#include "game/hud/match_hud_state.h"
#include "main/model/character_model.h"
#include "main/system/video_rate.h"
#include "game/animation/character_anims.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/match_loading.h"
#include "game/minigame/toy_field.h"

static inline int minigameFielderAnimationIndex(int fielderIndex) {
    if (fielderIndex == FIELDING_POSITION_PITCHER) {
        return g_Minigame.playerSlots.characterIndex[(s8)g_Minigame.minigamePlayerSelectedOrder];
    }
    return g_Minigame.playerSlots.participantSlot[fielderIndex - FIELDING_POSITION_FIRST_BASE];
}

static inline CoordAndDist* getBallFuturePath(void) {
    return g_Ball.physicsSubstruct.futureCoordsAndDist;
}

static inline void setFielderAutoMovement(int fielderIndex, int autoMovementIndex) {
    InMemFielder* f = &g_Fielders[fielderIndex];
    f->autoMovementFunctionIndex = autoMovementIndex;
    if (autoMovementFunctions[autoMovementIndex].code >= 0) {
        g_FieldingLogic.fielderAutoMovementCode[fielderIndex] = autoMovementFunctions[autoMovementIndex].code;
    }
    f->writeOnly_stopReason = 0;
    f->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    f->unknown_writeOnly_always0 = 0;
    f->timeSinceThrowWasCaught = 0;
    f->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
}

static inline void setFielderAutoMovementIfValid(int fielderIndex, int autoMovementIndex) {
    InMemFielder* f = &g_Fielders[fielderIndex];
    if (fielderIndex != FIELDING_POSITION_NONE) {
        f->autoMovementFunctionIndex = autoMovementIndex;
        if (autoMovementFunctions[autoMovementIndex].code >= 0) {
            g_FieldingLogic.fielderAutoMovementCode[fielderIndex] = autoMovementFunctions[autoMovementIndex].code;
        }
        f->writeOnly_stopReason = 0;
        f->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        f->unknown_writeOnly_always0 = 0;
        f->timeSinceThrowWasCaught = 0;
        f->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
    }
}

static inline void assignFielderToCoverLocation(int fielderIndex, s32 location) {
    InMemFielder* f = &g_Fielders[fielderIndex];
    f->locationResponsibleForCovering = location;
    f->coverRole = COVER_ROLE_BASE;
    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[location] = fielderIndex;
    if (g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] == fielderIndex) {
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = -1;
        g_FieldingLogic.playerAtMoundCutoffLocation = 0;
    }
}

#define SET_INITIAL_FIELDER_MOVEMENTS_GENERAL_CASE_WITH_SECONDARY()                                                                   \
    do {                                                                                                                              \
        InMemFielder* f;                                                                                                              \
        int index;                                                                                                                    \
                                                                                                                                      \
        setInitialFielderMovements_generalCase(1);                                                                                    \
        chooseSecondaryFielderFromClosestOutfielder();                                                                                \
                                                                                                                                      \
        index = g_FieldingLogic.secondaryFielder;                                                                                     \
        f = &g_Fielders[index];                                                                                                       \
        if (index != -1) {                                                                                                            \
            f->autoMovementFunctionIndex = AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER;                                                   \
            if (autoMovementFunctions[AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER].code >= 0) {                                           \
                g_FieldingLogic.fielderAutoMovementCode[index] = autoMovementFunctions[AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER].code; \
            }                                                                                                                         \
            f->writeOnly_stopReason = 0;                                                                                                 \
            f->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;                                                                                         \
            f->unknown_writeOnly_always0 = 0;                                                                                         \
            f->timeSinceThrowWasCaught = 0;                                                                                           \
            f->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;                                                                                          \
        }                                                                                                                             \
                                                                                                                                      \
        setInitialFielderMovements_CoverBases();                                                                                      \
        setInitialFielderMovements_cutoffs();                                                                                         \
        setInitialFielderMovements_restOfFielders();                                                                                  \
    } while (0)

static inline void fielderTrackingBall_applyIntendedLocation(InMemFielder* fielder, f32 targetX, f32 targetZ,
                                                               BOOL resetMovementState) {
    f32 dx;
    f32 dz;

    fielder->IntendedLocation.x = targetX;
    fielder->IntendedLocation.z = targetZ;

    dx = targetX - fielder->pos.x;
    dz = targetZ - fielder->pos.z;

    if (dx == 0.0f && dz == 0.0f) {
        fielder->currentVelocity = 0.0f;
        fielder->distanceFromAutoLocation = 0.0f;
    } else {
        fielder->desiredMovementDirection2 = ATAN2F(dz, dx);
        fielder->distanceFromAutoLocation = dolsqrtf2(dx * dx + dz * dz);
    }

    fielder->goingToAutoLocationInd = 1;
    if (resetMovementState) {
        fielder->ballTrackingTarget = BALL_TRACKING_TARGET_LANDING_SPOT;
    }
}

static s16 fielderControlStick_continuousAngleHistory[72];
static s16 currentStickDirection;

static s16 characterStickAngleHistory[4][20];
static s32 lbl_3_bss_C8;

AutoMovementFunction autoMovementFunctions[AUTO_MOVEMENT_COUNT] = {
    { FIELDER_MOVEMENT_CODE_NONE, autoMovement0_stayStill_exceptForSpecialActions },
    { FIELDER_MOVEMENT_CODE_COVER_BASE, autoMovement1_coverBase },
    { FIELDER_MOVEMENT_CODE_KEEP, autoMovement2_18_goTowardsBall_phase2 },
    { FIELDER_MOVEMENT_CODE_GO_TO_BALL, autoMovement3_goTowardsHitBall_AITeam },
    { FIELDER_MOVEMENT_CODE_GO_TO_BALL, autoMovement4_AI_goTowardsHitBall },
    { FIELDER_MOVEMENT_CODE_KEEP, autoMovement5 },
    { FIELDER_MOVEMENT_CODE_KEEP, autoMovement6_outfielderNoCatch_Phase2 },
    { FIELDER_MOVEMENT_CODE_OUTFIELDER_NO_CATCH, autoMovement7_8_outfiederNoCatch_Phase1 },
    { FIELDER_MOVEMENT_CODE_OUTFIELDER_NO_CATCH_PRESET_1, autoMovement7_8_outfiederNoCatch_Phase1 },
    { FIELDER_MOVEMENT_CODE_NONE, autoMovement9_OffBase_coverHome },
    { FIELDER_MOVEMENT_CODE_HAS_BALL, autoMovement10_HasBall },
    { FIELDER_MOVEMENT_CODE_CUTOFF, autoMovement11_cutoff_setInitialLocation },
    { FIELDER_MOVEMENT_CODE_STOPPED, autoMovement12_stopBetweenInstructions },
    { FIELDER_MOVEMENT_CODE_BACK_UP, autoMovement13_GoTowardsBallAsBackUp },
    { FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT, autoMovement14_infieldSupport },
    { FIELDER_MOVEMENT_CODE_SELECTED, autoMovement15_selectedFielderOnLooseBall },
    { FIELDER_MOVEMENT_CODE_TRACK_BALL, autoMovement16_trackFoulBall },
    { FIELDER_MOVEMENT_CODE_RUN_OFF_FIELD, autoMovement17_runningOffField },
    { FIELDER_MOVEMENT_CODE_GO_TO_BALL, autoMovement2_18_goTowardsBall_phase2 },
    { FIELDER_MOVEMENT_CODE_STILL_ON_FOUL, autoMovement19_standStillOnFoul },
    { FIELDER_MOVEMENT_CODE_WAIT_UNTIL_READY, autoMovement20_waitUntilReady },
    { FIELDER_MOVEMENT_CODE_SELECTED, autoMovement21_23_humanControlInitialSelectedFielders },
    { FIELDER_MOVEMENT_CODE_SELECTED, autoMovement21_23_humanControlInitialSelectedFielders },
    { FIELDER_MOVEMENT_CODE_SELECTED, autoMovement21_23_humanControlInitialSelectedFielders },
    { FIELDER_MOVEMENT_CODE_BACK_UP, autoMovement24_goTowardsHitBall_humanTeam },
    { FIELDER_MOVEMENT_CODE_INTERCEPT_THROW, autoMovement25_readyToInterceptThrownBall },
    { FIELDER_MOVEMENT_CODE_GO_TO_BALL, autoMovement26_minigameWaitForHit },
    { FIELDER_MOVEMENT_CODE_KEEP, autoMovement27_minigameChaseBall },
    { FIELDER_MOVEMENT_CODE_KEEP, autoMovement28_moveToIntendedLocation },
};


// int delayFrames here, u16 in camera.h: the calls do not match with the narrower type.
extern void camera_zoomInDuringFielderAction_slide_clamber_wallJump(u8 action, int delayFrames, f32 x, f32 y, f32 z);


/* fielder.c is one translation unit. Its functions are in reverse address order (the game
 * REL is built with -inline deferred, which emits them reversed), so the sections below run
 * from the highest .text address to the lowest and must not be reordered.
 *
 * Kept gotos have a line on what the plain form changes in the object. */

/* ============================================================================
 * Main entry and setup
 * fielderMainFunction, starting positions, per-match and per-inning initialisation of g_Fielders.
 * ============================================================================ */

// .text:0x000598D0 size:0x48
void fielderMainFunction(void) {
    fielderResetAndStoreValuesEachFrame();
    if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome]) {
        liveBallFielderControlAITeam();
    } else {
        liveBallFielderControlHumanTeam();
    }
}

// .text:0x0005985C size:0x74
void ifCurrentFielderIsTakingOverBaseCovering(s32 fielderIndex, s32 autoMovementIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielderIndex == FIELDING_POSITION_NONE) {
        return;
    }
    fielder->autoMovementFunctionIndex = autoMovementIndex;
    if (autoMovementFunctions[autoMovementIndex].code >= 0) {
        g_FieldingLogic.fielderAutoMovementCode[fielderIndex] = autoMovementFunctions[autoMovementIndex].code;
    }
    fielder->writeOnly_stopReason = 0;
    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    fielder->unknown_writeOnly_always0 = 0;
    fielder->timeSinceThrowWasCaught = 0;
    fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
    if (autoMovementIndex != AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN) {
        return;
    }
    g_FieldingLogic.fielderSentAfterHitBall = fielderIndex;
}

// .text:0x000596F8 size:0x164 mapped:0x8069878C
void initFielders(void) {
    s32 i;
    int team;
    int position;
    u8 aiIndex;
    f32 extraFrames;
    s32 value;
    InMemFielder* fielder;

    g_GameLogic.rosterLoc_skippingCap = 0;
    team = g_GameLogic.fieldingTeamIsHome;

    for (i = 0; i < 10; i++) {
        position = g_GameLogic.battingOrderAndPositionMapping[team][i][1];
        if (position <= FIELDING_POSITION_RIGHT_FIELD) {
            setFielderValues(g_GameLogic.battingOrderAndPositionMapping[team][i][0], position);
        }
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        fielder->lockoutDuration = fielderLockout[VIDEO_RATE][aiIndex = g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome]][i];
        if (aiIndex != 0) {
            extraFrames = aiLockoutExtraFramesRange[VIDEO_RATE][1] - aiLockoutExtraFramesRange[VIDEO_RATE][0];
            extraFrames *= g_AiLogic.aIDifficultyMultiplierArray[g_GameLogic.battingTeamIsHome];
            value = aiLockoutExtraFramesRange[VIDEO_RATE][0] + (s32)extraFrames;
            if (i <= FIELDING_POSITION_CATCHER) {
                fielder->lockoutDuration += value / 2;
            } else {
                fielder->lockoutDuration += value;
            }
        }
    }
}

// .text:0x000595C4 size:0x134 mapped:0x80698658

#if VERSION >= VERSION_EU
// FIELDER_ACCEL_FRAMES, through a flat table.
#define ACCEL_FRAMES ((s16*)fielderFrameCounts)[VIDEO_RATE + 10 * VIDEO_RATES]
#else
#define ACCEL_FRAMES FIELDER_ACCEL_FRAMES
#endif

void initializeFielderConstants(void) {
    int i;
    InMemFielder* fielder;
    FielderDash* dash;
    s16 accelFrames;

    setDefaultInMemFielder();
    accelFrames = ACCEL_FRAMES;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_FieldingLogic.fielderAutoMovementCode[i] = FIELDER_MOVEMENT_CODE_NONE;
        fielder = &g_Fielders[i];

        fielder->movementSpeedFactor = 100;
        fielder->joggingSpeed = 0.0003f * (f32)fielder->movementSpeedFactor + 0.1f;
        fielder->modifiedThrowingArm = 0x78;
        fielder->lockoutDuration = 0xa;
        fielder->maxAccLength_ConstF = accelFrames;
        fielder->runningAccelerationFactor = fielder->joggingSpeed / (f32)fielder->maxAccLength_ConstF;
        fielder->autoMovementFunctionIndex = AUTO_MOVEMENT_STAY_STILL;
        fielder->goingToAutoLocationInd = 0;
        fielder->unused_initSomeDugoutBehaviour = 0;
        fielder->standingStillInd = FALSE;
        fielder->_0219 = 1;
        fielder->rosterLocation = -1;
    }

#if VERSION >= VERSION_EU
    ACCEL_FRAMES = accelFrames;
#endif
    g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
    dash = g_FieldingLogic.fielderDashByPort;
    dash->sprintSpeedMultiplier = 1.0f;
    dash->sprintSpeedMultiplier = 1.0f;
    dash->sprintSpeedMultiplier = 1.0f;
    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.tertiaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.selectedFielder_stored = -1;
    g_FieldingLogic.secondaryFielderStored = -1;
    g_FieldingLogic.tertiaryFielderStored = -1;
    g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    g_FieldingLogic.always1_moveBallHolderWithStickInd = 1;
    g_FieldingLogic.always0_0137 = 0;
    g_FieldingLogic.dashPtr = g_FieldingLogic.fielderDashByPort;
    g_FieldingLogic.jumpDiveStruct = g_FieldingLogic.specialActionChecks;
    dash->sprintSpeedMultiplier = 1.0f;
}

// .text:0x00059338 size:0x28C mapped:0x806983CC
void resetInMemFielders(void) {
    int position;
    s32 i;
    InMemFielder* fielder;

    for (i = 1; i <= 9; i++) {
        position = g_GameLogic
                       .battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][1];
        if (position >= 0x14) {
            g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][1] =
                position - 0x14;
        } else if (position >= 0xa) {
            g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][1] =
                position - 0xa;
        }
    }

    initFielders();

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        fielder->unused_initSomeDugoutBehaviour = 0;
        fielder->standingStillInd = FALSE;
        fielder->atDugoutAtEndOfInning = 0;
        fielder->attachedKlaptrapCount = 0;
    }
}

// .text:0x000591AC size:0x18C mapped:0x80698240
void pPRelated(void) {
    int i;
    InMemFielder* fielder;
    f32 outX;
    f32 outZ;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];

        if (g_GameLogic.playersResetPending != 0) {
            fielding_setStartingCoordinates(i, &outX, &outZ);
            fielder->pos.x = outX;
            fielder->pos.z = outZ;
        }

        fielder->IntendedLocation.x = 0.0f;
        fielder->IntendedLocation.y = 0.0f;
        fielder->IntendedLocation.z = 0.0f;
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
        fielder->posXLastFrame = fielder->pos.x;
        fielder->posZLastFrame = fielder->pos.z;
        fielder->currentVelocity = 0.0f;
        fielder->goingToAutoLocationInd = 0;
        fielder->baseCurrentlyOn = -1;
        fielder->onFire = 0;
        outX = -fielder->pos.x;
        outZ = -fielder->pos.z;
        fielder->desiredMovementDirection = ATAN2F(outZ, outX);
    }

    if (g_GameLogic.playersResetPending != 0) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            fielder = &g_Fielders[i];
            fielding_setStartingCoordinates(i, &fielder->pos.x, &fielder->pos.z);
            fielder->pos.y = 0.0f;
        }
    }

    if (g_Runners[1].runnerStatus == RUNNER_STATUS_ON_FIELD) {
        g_Fielders[FIELDING_POSITION_FIRST_BASE].locationResponsibleForCovering = COVER_LOCATION_FIRST;
        g_Fielders[FIELDING_POSITION_FIRST_BASE].coverRole = COVER_ROLE_BASE;
        g_Fielders[FIELDING_POSITION_FIRST_BASE].baseCurrentlyOn = BASE_FIRST;
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = FIELDING_POSITION_FIRST_BASE;
        g_FieldingLogic.baseCoveredInd[COVER_LOCATION_FIRST] = 1;
    }
}

// .text:0x00058F58 size:0x254 mapped:0x80697FEC
void fielding_setStartingCoordinates(int fielderIndex, f32* outX, f32* outZ) {
    int useBunt = 0;
    int holdRunnersSlot;

    if (g_Pitcher.pitchTotalTimeCounter <= 0) {
        holdRunnersSlot = 1;
    } else {
        holdRunnersSlot = 2;
    }

    if (fielderIndex <= FIELDING_POSITION_CATCHER) {
        *outX = fieldingStartingCoords_regular[fielderIndex].x;
        *outZ = fieldingStartingCoords_regular[fielderIndex].z;
        return;
    }

    if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
        int holdIndex;
        int rowOffset;
        int colOffset;
        VecXZ* coord;

        if (g_Runners[1].runnerStatus != RUNNER_STATUS_NONE &&
            g_Runners[1].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE &&
            g_Ball.pitchHangtimeCounter > 0 &&
            g_Pitcher.framesUntilUnhittable < FRAMES(15)) {
            u8 batterHand = g_Batter.batterHand;
            if (batterHand == BATTING_HAND_RIGHT && fielderIndex == FIELDING_POSITION_SECOND_BASE) {
                *outX = base_MoundCoordinates[COVER_LOCATION_SECOND].x;
                *outZ = base_MoundCoordinates[COVER_LOCATION_SECOND].z;
                return;
            }
            if (batterHand != BATTING_HAND_RIGHT && fielderIndex == FIELDING_POSITION_SHORTSTOP) {
                *outX = base_MoundCoordinates[COVER_LOCATION_SECOND].x;
                *outZ = base_MoundCoordinates[COVER_LOCATION_SECOND].z;
                return;
            }
        }

        holdIndex = 0;

        if (g_Pitcher.pitchTotalTimeCounter > 30) {
            if (fielderIndex == FIELDING_POSITION_FIRST_BASE || fielderIndex == FIELDING_POSITION_THIRD_BASE) {
                if (g_Batter.buntStatus >= BUNT_STATUS_STARTING && g_Batter.buntStatus <= BUNT_STATUS_STRIKE) {
                    useBunt = 1;
                }
            }
        }

        if ((fielderIndex == FIELDING_POSITION_FIRST_BASE && g_Runners[1].runnerStatus == RUNNER_STATUS_ON_FIELD) ||
            (fielderIndex == FIELDING_POSITION_THIRD_BASE && g_Runners[3].runnerStatus == RUNNER_STATUS_ON_FIELD)) {
            holdIndex = holdRunnersSlot;
        }

        if (g_Runners[2].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            if (fielderIndex == FIELDING_POSITION_SECOND_BASE) {
                if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
                    g_FieldingLogic.whosHoldingOnRunnerAt2nd = 0;
                    holdIndex = holdRunnersSlot;
                }
            }
            if (fielderIndex == FIELDING_POSITION_SHORTSTOP) {
                if (g_Batter.batterHand == BATTING_HAND_LEFT) {
                    g_FieldingLogic.whosHoldingOnRunnerAt2nd = 1;
                    holdIndex = holdRunnersSlot;
                }
            }
        }

        if (useBunt) {
            *outX = fielderStartingCoords_bunt[fielderIndex - FIELDING_POSITION_FIRST_BASE].x;
            *outZ = fielderStartingCoords_bunt[fielderIndex - FIELDING_POSITION_FIRST_BASE].z;
            return;
        }

        rowOffset = fielderIndex * sizeof(fielderStartingCoords_holdRunners[0]);
        colOffset = holdIndex * sizeof(VecXZ);
        coord = (VecXZ*)((uptr)fielderStartingCoords_holdRunners + rowOffset -
                         2 * sizeof(fielderStartingCoords_holdRunners[0]) + colOffset);
        *outX = coord->x;
        *outZ = coord->z;
        return;
    }

    *outX = fielderStartingCoords_outfield[fielderIndex - FIELDING_POSITION_LEFT_FIELD].x;
    *outZ = fielderStartingCoords_outfield[fielderIndex - FIELDING_POSITION_LEFT_FIELD].z;
}

// .text:0x00058E50 size:0x108 mapped:0x80697EE4
void initializeMiniGameCharacters(void) {
    int i;
    s8 charId;
    int idx;
    InMemFielder* fielder;

    g_GameLogic.rosterLoc_skippingCap = 0;
    if (g_d_GameSettings.minigamesEnabled) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            charId = g_Minigame.playerSlots.participantSlot[i];
            if (charId < 0) {
                continue;
            }
            idx = (charId == (s8)g_Minigame.minigamePlayerSelectedOrder) ? 0 : (i + 2);
            setFielderValues(charId, idx);
            fielder = &g_Fielders[idx];
            if (idx == 0) {
                fielder->lockoutDuration = fielderLockout[VIDEO_RATE][g_Minigame.playerSlots.aiControlledInd[i]][0];
            } else {
                fielder->lockoutDuration = fielderLockout[VIDEO_RATE][g_Minigame.playerSlots.aiControlledInd[i]][7];
            }
        }
    }
}

// .text:0x00058870 size:0x5E0 mapped:0x80697904
void setDefaultInMemFielder(void) {
    s32 i;
    InMemFielder* fielder;

    if (!g_d_GameSettings.minigamesEnabled) {
        pPRelated();
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];

        g_FieldingLogic.fielderAutoMovementCode[i] = FIELDER_MOVEMENT_CODE_NONE;
        fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
        fielder->coverRole = COVER_ROLE_NONE;
        fielder->pitcherHeadingToCover1stOr3rd = 0;
        fielder->autoMovementFunctionIndex = AUTO_MOVEMENT_STAY_STILL;
        fielder->catchStrategy = CATCH_STRATEGY_NONE;
        fielder->numFramesToGetToAutoLocation = -1;
        fielder->presetLocationCategory = -1;
        fielder->writeOnly_stopReason = 0;
        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        fielder->throwWindupEstimate = THROW_WINDUP_FRAMES;
        fielder->framesSinceThrowWasMade = 0;
        fielder->fielderMadeThrow = FALSE;
        fielder->_0198 = 0;
        fielder->always0_ = 0;
        fielder->nonCatchFlyBallStratInd = 0;
        fielder->ballTrackingTarget = BALL_TRACKING_TARGET_LANDING_SPOT;
        fielder->fielderReadiness = 0;
        fielder->unused_alwaysSetTo0 = 0;
        fielder->playerNeedsToMoveToCatchThrowInd = FALSE;
        fielder->catchAnimLockInd = 0;
        fielder->animatingActionInd = FALSE;
        fielder->hitKnockbackCountdown = 0;
        fielder->stunFramesOnFireBall = 0;
        fielder->_01E1 = 0;
        fielder->standingStillInd = TRUE;
        fielder->always0_notStandingStillInd = 0;
        fielder->currentVelocity = 0.0f;
        fielder->unused = 0.0f;
        fielder->framesSinceStartedMoving = 0;
        fielder->unused_noRunnersToFaceInd = 0;
        fielder->always0_blocksForceOut = 0;
        fielder->runningVsLookingAngleCode = RUNNING_VS_LOOKING_FORWARD;
        fielder->_01F4 = 0;
        fielder->baseCurrentlyOn = -1;
        fielder->lastBaseTouched = -1;
        fielder->throwAnimState = THROW_ANIM_STATE_NONE;
        fielder->atDugoutAtEndOfInning = FALSE;
        fielder->unused_thrownCatchLockoutFrames = 0;
        fielder->wallActionFacingAngleInd = TRUE;
        fielder->knockedBackByBallInd = 0;
        fielder->fielderIsInitialOutfielderSelectedInd = FALSE;
        fielder->cutoffWaitingToInterceptThrownBall = 0;
        fielder->isJump = FALSE;
        fielder->clamberStatus = CLAMBER_STATUS_NONE;
        fielder->wallSplatStatus = WALL_SPLAT_STATUS_NONE;
        fielder->wallActionCurrentHeight = 0.0f;
        fielder->minigameChaseTarget = MINIGAME_CHASE_TARGET_NONE;
        fielder->_0209 = 0;
        fielder->unused_keepVelocityFrames = 0;
        fielder->_020B = 0;
        fielder->_020B_stored = 0;
        fielder->framesSinceWallReboundChosen = 0;
        fielder->onFire = FALSE;
        fielder->tagAnimPlayingInd = 0;
        fielder->anim0FPlayingInd = 0;
        fielder->throwWindUpFrames = 0;
        fielder->needToMoveToCatchThrownBall = 0;
        fielder->knockoutStatus = KNOCKOUT_STATUS_NONE;
        fielder->bodyCheckResult = BODY_CHECK_RESULT_NONE;
        fielder->bodyCheckStatus = BODY_CHECK_STATUS_NONE;
        fielder->always0 = 0;
        fielder->catchAnimation = CATCH_ANIMATION_NONE;
        fielder->autoCatch0_noCatchAnimationOnly1 = 0;
        fielder->closingInOnCatchingFlyBall = FALSE;
        fielder->bobble = 0;
        fielder->action = FIELDER_ACTION_NONE;
        fielder->catchAnimKind = CATCH_ANIM_KIND_NONE;
        fielder->wallJumpFramesTillTopOfWallContact = 0;
        fielder->wallJumpStatus = WALL_JUMP_STATUS_NONE;
        fielder->wallActionCountDown = 0;
        fielder->runningCatchCountDown = 0;
        fielder->_0263 = 0;
        fielder->runningCatchInd = FALSE;
        fielder->suctionCatchInd = FALSE;
        fielder->catchAnimation = CATCH_ANIMATION_NONE;
        fielder->AI_Ind = FALSE;
        fielder->autoFielderInd = FALSE;

        if (!g_d_GameSettings.minigamesEnabled) {
            setStandingOnBaseVariables(i);

            if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
                fielder->AI_Ind = TRUE;
            }
            if (g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] != 0) {
                fielder->autoFielderInd = TRUE;
            }
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        if (*(s8*)&g_Minigame.minigamePlayerSelectedOrder >= 0) {
            if (g_Minigame.playerSlots.aiControlledInd[*(s8*)&g_Minigame.minigamePlayerSelectedOrder]) {
                g_Fielders[FIELDING_POSITION_PITCHER].AI_Ind = TRUE;
                g_Fielders[FIELDING_POSITION_PITCHER].autoFielderInd = TRUE;
            }
        } else if (g_Minigame.playerSlots.participantSlot[0] >= 0 &&
                   g_Minigame.playerSlots.aiControlledInd[g_Minigame.playerSlots.participantSlot[0]]) {
            g_Fielders[FIELDING_POSITION_FIRST_BASE].AI_Ind = TRUE;
            g_Fielders[FIELDING_POSITION_FIRST_BASE].autoFielderInd = TRUE;
        }

        for (i = 1; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.participantSlot[i] >= 0 &&
                g_Minigame.playerSlots.aiControlledInd[g_Minigame.playerSlots.participantSlot[i]]) {
                g_Fielders[i + 2].AI_Ind = TRUE;
                g_Fielders[i + 2].autoFielderInd = TRUE;
            }
        }
    }

    {
        for (i = 0; i < NUM_BASES; i++) {
            g_FieldingLogic.fielderAssignedLocationIndex[i] = FIELDING_POSITION_NONE;
            g_FieldingLogic.baseCoveredInd[i] = FALSE;
        }
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = FIELDING_POSITION_NONE;
        g_FieldingLogic.playerAtMoundCutoffLocation = FALSE;
        g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
        g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
        g_FieldingLogic.tertiaryFielder = FIELDING_POSITION_NONE;
        g_FieldingLogic.fielderSentAfterHitBall = FIELDING_POSITION_NONE;
        g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
        g_FieldingLogic.interceptThrowFielder = FIELDING_POSITION_NONE;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_NONE;
        g_FieldingLogic.locThrownTo2 = COVER_LOCATION_NONE;
        g_FieldingLogic.ballHolderTargetBase = -1;
        g_FieldingLogic.fielderSelectionChangeCooldown = 0;
        g_FieldingLogic.runnerChasingAfter = -1;
        g_FieldingLogic.tagChaseFromBase = -1;
        g_FieldingLogic.chaseTargetBase = -1;
        g_FieldingLogic.runnerBeingTargettedForOut = -1;
        g_FieldingLogic.lastThrowingFielder = FIELDING_POSITION_NONE;
        g_FieldingLogic.framesRunnerIsOutBy = 0;
        g_FieldingLogic.throwWindupFrames = 0;
        g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators = 0;
        g_FieldingLogic.liveBallReason = PICKOFF_STEAL_CODE_NONE;
        g_FieldingLogic.infieldFlyIndicator = FALSE;
        g_FieldingLogic.throwWindupAnimationDoneInd = FALSE;
        g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
        g_FieldingLogic._010d = 0;
        g_FieldingLogic.processErrorCode = 0;
        g_FieldingLogic.fielderActionBeingProcessed = FIELDER_ACTION_NONE;
        g_FieldingLogic.bodyCheckResult = BODY_CHECK_RESULT_NONE;
        g_FieldingLogic.pitcher_inPitchingState = TRUE;
        g_FieldingLogic.catcherNotFocusedOnRunnerScoring = TRUE;
        g_FieldingLogic.unused_always0 = 0;
        g_FieldingLogic.always0_holdPositionInd = 0;
        g_FieldingLogic.quickThrowInd = FALSE;
        g_FieldingLogic._0120 = 0;
        g_FieldingLogic.fielderActionBeingProcessed_prev = -1;
        // fielder_ai.c fielderAIChooseThrowSpeed sets THROW_SPEED_TYPE_NORMAL before makeThrowVariables reads it.
        g_FieldingLogic.throwSpeedType = 0;
        g_FieldingLogic.unused_targetBaseOutType = 0;
        g_FieldingLogic.const_neg1 = -1;
        g_FieldingLogic._0122 = 0;
        g_FieldingLogic.tagAnimationCountdown = 0;
        g_FieldingLogic.baseFielderIsOn = -1;
        g_FieldingLogic.runnerTargetedOnThrowDuringSteal = -1;
        g_FieldingLogic.pickoffTargetStatus = 0;
        g_FieldingLogic.targetBaseLockFrames = 0;
        g_FieldingLogic.always0_012b = 0;
        g_FieldingLogic.ballWontBeControlledByFielderAnytimeSoonInd = 0;
        g_FieldingLogic.smash0_normalThrow1 = 1;
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_NONE;
        g_FieldingLogic.framesControlStickPointedInCertainQuadrant = 0;
        g_FieldingLogic.errorTypeCd = FIELDING_ERROR_TYPE_NONE;
        g_FieldingLogic._0131 = 0;
        g_FieldingLogic.rundownRunner = -1;
        g_FieldingLogic.bigPlayPotential = 0;
        g_FieldingLogic.tagOutFirstFrameInd = 0;
        g_FieldingLogic._0138 = 0;
        g_FieldingLogic.secondaryFielderActiveInd = FALSE;
        g_FieldingLogic.infielderSelectedOnPopFlyInd = FALSE;
        g_FieldingLogic.knockoutFinished = FALSE;
        g_FieldingLogic.bodyCheckResultThisPlay = BODY_CHECK_RESULT_NONE;
        g_FieldingLogic.bodyCheckStageCountdown = 0;
        g_FieldingLogic.throwWaitingInd = FALSE;
        g_FieldingLogic.IsChemistryThrow = FALSE;
        g_FieldingLogic.laserThrowInFlight = FALSE;
        g_FieldingLogic._0142 = 0;
        g_FieldingLogic.lastThrowWasLaser = FALSE;
        g_FieldingLogic.unused_always0_ = 0;
        g_FieldingLogic.bigPlayFielderIndex = FIELDING_POSITION_NONE;
        g_FieldingLogic.smashThrow_framesDirectionHeld = 0;
#if VERSION >= VERSION_JP // the demos have no wait between cutoff changes
        g_FieldingLogic.FrameCycleCounter_20 = 0;
#endif
#if VERSION >= VERSION_JP // the demos have no wait before a new cutoff
        g_FieldingLogic.cutoffReassignCooldown = 0;
#endif

        for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
            g_FieldingLogic.fielderDashByPort[i].framesSinceLastDashInput = -1;
            g_FieldingLogic.fielderDashByPort[i].sprintLengthInFrames = -1;
            g_FieldingLogic.fielderDashByPort[i].chargeLevel = 0;
            g_FieldingLogic.fielderDashByPort[i].sprintLengthInFramesStored = 0;
            g_FieldingLogic.fielderDashByPort[i].dashingFielderIndex = FIELDING_POSITION_NONE;
            g_FieldingLogic.fielderDashByPort[i].sprintingState = DASH_STATE_NONE;
        }

        g_FieldingLogic.dashPtr = g_FieldingLogic.fielderDashByPort;
        g_FieldingLogic.jumpDiveStruct = g_FieldingLogic.specialActionChecks;
        g_AiLogic.AIControlFlag = FALSE;
    }
    for (i = 0; i < 20; i++) {
        fielderControlStick_continuousAngleHistory[i] = -1;
    }

    currentStickDirection = -1;

    if (!g_d_GameSettings.minigamesEnabled) {
        int team = g_GameLogic.fieldingTeamIsHome;

        if (g_GameLogic.battingOrderAndPositionMapping[team][0][0] >= PLAYERS_PER_TEAM) {
            if (g_GameLogic.battingOrderAndPositionMapping[team][0][1] >= 0x14) {
                g_GameLogic.battingOrderAndPositionMapping[team][0][1] -= 0x14;
            } else if (g_GameLogic.battingOrderAndPositionMapping[team][0][1] >= 0xa) {
                g_GameLogic.battingOrderAndPositionMapping[team][0][1] -= 0xa;
            }
        }

#if VERSION >= VERSION_JP // the demos never clear this flag
        g_Pitcher.unused_pitcherIsFielder = FALSE;
#endif
    }
}

/* ============================================================================
 * Per-frame update and live-ball control
 * The per-frame driver: frame reset, AI/human live-ball control, movement and the shared end-of-
 * frame step.
 * ============================================================================ */

// .text:0x00058688 size:0x1E8 mapped:0x8069771C
void fielderResetAndStoreValuesEachFrame(void) {
    s32 i;

    g_FieldingLogic.ballHolderTargetBase_stored = g_FieldingLogic.ballHolderTargetBase;
    g_FieldingLogic.runnerChasingAfter_stored = g_FieldingLogic.runnerChasingAfter;
    if (g_Ball.looseBall_5FrameCountdown != 0) {
        g_Ball.looseBall_5FrameCountdown--;
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_Fielders[i].wallActionFacingAngleInd = 0;
#if VERSION >= VERSION_US
        g_Fielders[i].closingInOnCatchingFlyBall_stored = g_Fielders[i].closingInOnCatchingFlyBall;
#endif
        g_Fielders[i].closingInOnCatchingFlyBall = 0;
        g_Fielders[i]._020B_stored = g_Fielders[i]._020B;
        g_Fielders[i]._020B = 0;
        g_Fielders[i].needToMoveToCatchThrownBall = 0;
        g_Fielders[i]._0263 = 0;
    }

    if (g_Ball.framesSinceHit == 1 ||
        (g_Ball.framesSinceHit == 0x65 && g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE)) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            g_Fielders[i].storedPosX = g_Fielders[i].pos.x;
            g_Fielders[i].storedPosZ = g_Fielders[i].pos.z;
        }
    }

    for (i = 0; i < (int)ARRAY_COUNT(g_FieldingLogic.specialActionChecks); i++) {
        g_FieldingLogic.specialActionChecks[i].aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
    }
    g_FieldingLogic.fielderAtLandingSpotInd = 0;
    g_Ball.fielderActionOccuring = 0;
#if VERSION >= VERSION_JP // the demos have no wait between cutoff changes
    g_Pitcher.unused_pitcherIsFielder = 0;
    if (g_FieldingLogic.FrameCycleCounter_20 != 0) {
        g_FieldingLogic.FrameCycleCounter_20--;
    }
#endif
}

// .text:0x000583B8 size:0x2D0 mapped:0x8069744C
void liveBallFielderControlAITeam(void) {
    int i;

    for (i = 19; i >= 1; i--) {
        fielderControlStick_continuousAngleHistory[i] = -1;
    }
    fielderControlStick_continuousAngleHistory[0] = -1;
    currentStickDirection = -1;
    g_FieldingLogic.fielderInputs = 0;
    g_FieldingLogic.fielderInputsLatestFrame = 0;
    g_FieldingLogic.fielderInputsRepeat = 0;

    if (g_Ball.framesSinceHit <= 0) {
        return;
    }

    if (g_Ball.framesSinceHit == 1) {
        aITeamFieldingFirstFrameAfterHit();
    } else {
        if (g_FieldingLogic.knockoutFinished) {
            fielding_reassignAfterKnockout();
            g_FieldingLogic.knockoutFinished = 0;
        }
        aITeamFielding_SelectCharWithHand();
        liveBallUpdateFieldingValues();
    }

    fielding_updateAllFieldersPostMovement();
}

#ifndef __MWERKS__
// In Toy Field a CPU fielder runs to a place that the game never sets. On the console it is what the last calls left on the stack:
// addresses, which are almost 0 as floats, or the z of the CPU fielder before it, if the collision check of that one ran in this frame.
static f32 minigameLeftoverZ;
#endif

// .text:0x00057BB4 size:0x804 mapped:0x80696C48
void updateFielderMovementAndPosition(void) {
    int fielderIndex;
    InMemFielder* fielder;
    f32 dist;
    f32 x;
    f32 z;

    fielderIndex = g_FieldingLogic.selectedFielder;
    if (g_d_GameSettings.minigamesEnabled) {
        fielderIndex = g_Minigame.minigameRelatedIndex;
    }

    if (fielderIndex < 0) {
        return;
    }

    fielder = &g_Fielders[fielderIndex];

    if (g_Ball.framesSinceHit < fielder->lockoutDuration) {
        return;
    }

    updateOutfielderPositionBasedOnBallState();

    if (g_Ball.pauseBallMovementWhenInPlant) {
        x = g_Ball.ballPosition.x - fielder->pos.x;
        z = g_Ball.ballPosition.z - fielder->pos.z;
        dist = dolsqrtf2(x * x + z * z);

        if (dist < fielderActionConstants[VIDEO_RATE][37]) {
            setFielderAutoCoords(fielderIndex, fielder->pos.x, fielder->pos.z);
        } else {
            x = (x / dist) * (fielderActionConstants[VIDEO_RATE][36] - 1.0f) + fielder->pos.x;
            z = (z / dist) * (fielderActionConstants[VIDEO_RATE][36] - 1.0f) + fielder->pos.z;
            setFielderAutoCoords(fielderIndex, x, z);
        }

        fielder->ballTrackingTargetX = fielder->IntendedLocation.x;
        fielder->ballTrackingTargetZ = fielder->IntendedLocation.z;
    } else if (fielder->framesSinceWallReboundChosen != 0) {
#ifndef __MWERKS__
        // BUG: in a minigame the function does not set them, see minigameLeftoverZ.
        x = 0.0f;
        z = minigameLeftoverZ;
#endif
        fielderMovement_updateWallBounceApproach(fielderIndex, &x, &z, 1);
        setFielderAutoCoords(fielderIndex, x, z);
        fielder->ballTrackingTargetX = fielder->IntendedLocation.x;
        fielder->ballTrackingTargetZ = fielder->IntendedLocation.z;
    }

    x = fielder->ballTrackingTargetX - fielder->pos.x;
    z = fielder->ballTrackingTargetZ - fielder->pos.z;
    dist = dolsqrtf2(x * x + z * z);

    if (!(dist < 0.5f)) {
        if (fielder->unused_keepVelocityFrames == 0) {
            f32 threshold = (f32)specialFielderActionConstants[VIDEO_RATE].autoDashDistanceJogFrames * fielder->joggingSpeed;
            if (threshold < dist) {
                g_FieldingLogic.fielderInputs |= INPUT_BUTTON_B;
            }
        }

        fielderControlStick_continuousAngleHistory[0] = calculateAngleFromCoordinates(x, z);
    }

    currentStickDirection = fielderControlStick_continuousAngleHistory[0];
}

// .text:0x00057A14 size:0x1A0 mapped:0x80696AA8
void aITeamFielding_SelectCharWithHand(void) {
    f32 dist;
    f32 minDist;
    f32 secondMinDist;
    int bestFielder;
    int secondFielder;
    u8 movementFunction;
    int i;

    if (g_Ball.fielderWBallIndex >= 0) {
        g_FieldingLogic.selectedFielder = g_Ball.fielderWBallIndex;
        return;
    }

    if (g_Ball.ballState == BALL_STATE_THROWN) {
        g_FieldingLogic.selectedFielder = g_Ball.fielderBeingThrownTo;
        return;
    }

    minDist = secondMinDist = 999.9f;
    bestFielder = secondFielder = FIELDING_POSITION_NONE;

    for (i = 1; i < PLAYERS_PER_TEAM; i++) {
        movementFunction = g_Fielders[i].autoMovementFunctionIndex;
        if (movementFunction == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI || movementFunction == AUTO_MOVEMENT_GO_TO_HIT_BALL) {
            dist = g_Fielders[i].groundDistanceFromBall;
            if (dist < secondMinDist) {
                if (dist < minDist) {
                    secondMinDist = minDist;
                    secondFielder = bestFielder;
                    minDist = dist;
                    bestFielder = i;
                } else {
                    secondMinDist = dist;
                    secondFielder = i;
                }
            }
        }
    }

    if (bestFielder >= 0) {
        g_FieldingLogic.selectedFielder = bestFielder;
    } else if (g_Fielders[FIELDING_POSITION_PITCHER].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI ||
               g_Fielders[FIELDING_POSITION_PITCHER].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_HIT_BALL ||
               g_Fielders[FIELDING_POSITION_PITCHER].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_HIT_BALL_PITCHER) {
        g_FieldingLogic.selectedFielder = FIELDING_POSITION_PITCHER;
    }

    if (secondFielder >= 0) {
        g_FieldingLogic.secondaryFielder = secondFielder;
    }

    if (g_FieldingLogic.selectedFielder >= 0) {
        processFielderJumpAI(g_FieldingLogic.selectedFielder);
    }
}

// .text:0x000576B4 size:0x360 mapped:0x80696748
void processFielderJumpAI(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 reach;
    f32 threshold;
    int i;

    if (g_FieldingLogic.jumpDiveStruct->aiFieldingDashIndicator == 0) {
        return;
    }
    if (g_Ball.ballState != BALL_STATE_HIT) {
        return;
    }
    if (g_Ball.framesSinceHit < fielder->lockoutDuration + 3) {
        return;
    }

    g_FieldingLogic.jumpDiveStruct->aiOutfieldFielderAction = 0;

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.maxYOfHit > 5.0f) {
        if (g_Ball.framesUntilBallHitsGround >= slidingCatchFrames[VIDEO_RATE][0]) {
            return;
        }
        if (g_Ball.framesUntilBallHitsGround <= 20) {
            return;
        }

        reach = fielder->currentVelocity * (f32)(g_Ball.framesUntilBallHitsGround - 1);
        if (reach - 1.0f > fielder->distanceFromLandingSpot) {
            return;
        }

#if VERSION >= VERSION_JP // the CPU dives in the demos even if the fielder gets there in time
        if (fielder->framesRemainingToGetToLandingSpot > 0 &&
            fielder->distanceFromAutoLocation < 1.0f) {
            if (g_Ball.physicsSubstruct
                    .futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot]
                    .pos.y <= fielder->hitbox[3]) {
                return;
            }
        }
#endif

        if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
            g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
        } else {
            g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
            g_FieldingLogic.jumpDiveStruct->aiOutfieldFielderAction = 1;
        }
        return;
    }

    if (fielderIndex < FIELDING_POSITION_FIRST_BASE) {
        return;
    }
    if (fielderIndex > FIELDING_POSITION_SHORTSTOP) {
        return;
    }

    if (fielder->groundDistanceFromBall < fielder->hitbox[0]) {
        threshold = fielder->distanceFromHomePlate - 1.0f;
        if (g_Ball.ballDistanceFromHome > threshold) {
            return;
        }

        for (i = 6; i <= 30; i += 2) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].dist > threshold) {
                break;
            }
        }
        if (i > 30) {
            return;
        }

        if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y > fielder->hitbox[3]) {
            g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
            if (fielder->isJump == 0) {
                tryStartFielderJump(fielderIndex);
            }
        }
    } else {
        g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
    }
}

// .text:0x00057488 size:0x22C mapped:0x8069651C
void updateOutfielderPositionBasedOnBallState(void) {
    int fielderIndex = g_FieldingLogic.selectedFielder;
    int idx = g_FieldingLogic.selectedFielder;
    InMemFielder* fielder;
    f32 dist;

    if (g_d_GameSettings.minigamesEnabled) {
        idx = g_Minigame.minigameRelatedIndex;
    }

    fielder = &g_Fielders[idx];

    if (!(g_AiLogic.AIControlFlag != 0 || g_Ball.ballState == BALL_STATE_LOOSE ||
        (g_Ball.ballState == BALL_STATE_HIT &&
         (g_Ball.hitWallInd != 0 || g_Ball.ballStoppingCode1ReallySlow2Stopped != BALL_STOPPING_CODE_MOVING ||
          ((fielderIndex >= FIELDING_POSITION_LEFT_FIELD || g_d_GameSettings.minigamesEnabled) &&
           (dist = dolsqrtf2(SQ(fielder->ballTrackingTargetX) + SQ(fielder->ballTrackingTargetZ))) > 10.0f &&
           g_Ball.ballDistanceFromHome > dist))))) {
        if (fielder->ballTrackingTargetX > 1000.0f) {
            setIntendedLocToInterceptBall(g_FieldingLogic.selectedFielder);
            fielder->ballTrackingTargetX = fielder->IntendedLocation.x;
            fielder->ballTrackingTargetZ = fielder->IntendedLocation.z;
        }
        return;
    }

    g_AiLogic.AIControlFlag = 1;
    fielder->ballTrackingTargetX = g_Ball.physicsSubstruct.futureCoordsAndDist[15].pos.x;
    fielder->ballTrackingTargetZ = g_Ball.physicsSubstruct.futureCoordsAndDist[15].pos.z;
}

// .text:0x00057144 size:0x344 mapped:0x806961D8
void liveBallUpdateFieldingValues(void) {
    int i;

    if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0 &&
        g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames == 20) {
        fielderAI_sendClosestToBall(1);
    }

    if (g_FieldingLogic.letFoulBallDropIfWinningRunOn3rdInd != 0 &&
        g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        g_FieldingLogic.letFoulBallDropIfWinningRunOn3rdInd = 0;
    }

    if (g_FieldingLogic.tagAnimationCountdown != 0) {
        g_FieldingLogic.tagAnimationCountdown--;
    }

    updateSprintPointers();

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        updateFielder_SpecificValuesEachFrame(i);
        autoMovementFunctions[g_Fielders[i].autoMovementFunctionIndex].fn(i);
        fielderUpdateChasingRunnerValues(i);
    }

    if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
        aISetFielderWithBallIndex();
    } else {
        humanSetFielderWithBallIndex();
    }

    if (g_Ball.framesSinceHit > 5) {
        fielding_assignCutoffFielder();
        fielding_reassignBaseCoverage();
        updateFielderValuesSubFunction3_empty();
    }

    fielder_endOfInning_deadball_updateCounters();
}

/* Sets inBasePath to the base path (1-4, home to first through third to home)
 * the fielder is standing on, or 0. updateFielderInBasePath() is a standalone
 * copy of the same logic. */
static inline void setInBasePathFromPosition(InMemFielder* fielder) {
    f32 lo;
    f32 hi;

    fielder->inBasePath = BASE_PATH_NONE;

    if (fielder->pos.z > 45.0f) {
        return;
    }
    if (fielder->pos.z < -5.0f) {
        return;
    }

    if (fielder->pos.x > 25.0f) {
        return;
    }
    if (fielder->pos.x < -25.0f) {
        return;
    }

    if (fielder->pos.z > base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
        lo = base_MoundCoordinates[COVER_LOCATION_SECOND].z - 2.0f;
        hi = 4.0f + base_MoundCoordinates[COVER_LOCATION_SECOND].z;

        if (fielder->pos.x > 0.0f) {
            if (fielder->pos.z > -fielder->pos.x + lo && fielder->pos.z < -fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_FIRST_TO_SECOND;
            }
        } else {
            if (fielder->pos.z > fielder->pos.x + lo && fielder->pos.z < fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_SECOND_TO_THIRD;
            }
        }
    } else {
        lo = base_MoundCoordinates[COVER_LOCATION_HOME].z - 4.0f;
        hi = 2.0f + base_MoundCoordinates[COVER_LOCATION_HOME].z;

        if (fielder->pos.x > 0.0f) {
            if (fielder->pos.z > fielder->pos.x + lo && fielder->pos.z < fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_HOME_TO_FIRST;
            }
        } else {
            if (fielder->pos.z > -fielder->pos.x + lo && fielder->pos.z < -fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_THIRD_TO_HOME;
            }
        }
    }
}

static inline int getOutfieldZoneCode(f32 x, f32 z) {
    f32 dist;

    if (40.0f + (x - z) > 0.0f && 40.0f + (-x - z) > 0.0f) {
        return FIELDER_ZONE_INFIELD_DIAMOND;
    }

    dist = dolsqrtf2(x * x + z * z);
    if (dist < 38.8f) {
        return FIELDER_ZONE_INFIELD_EDGE;
    }

    dist = dolsqrtf2(x * x + (z - 18.4f) * (z - 18.4f));
    if (dist < 28.0f) {
        return FIELDER_ZONE_INFIELD_EDGE;
    } else if (dist < 37.0f) {
        return FIELDER_ZONE_SHALLOW_OUTFIELD;
    } else if (dist < 43.0f) {
        return FIELDER_ZONE_MID_OUTFIELD;
    }
    return FIELDER_ZONE_DEEP_OUTFIELD;
}

// .text:0x00055EEC size:0x1258 mapped:0x80694F80
void updateFielder_SpecificValuesEachFrame(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int i;
    f32 dx, dz;
    f32 sqx, sqz;

    fielder->lastFrameVelocityUpToBase = fielder->currentVelocity;
    fielder->velocityXPrev = fielder->velocityX;
    fielder->velocityZPrev = fielder->velocityZ;
    fielder->unused_movedThisFrame = 0;
    fielder->posXLastFrame = fielder->pos.x;
    fielder->posZLastFrame = fielder->pos.z;

    fielder->baseOnLastFrame = fielder->baseCurrentlyOn;
    if (fielder->baseCurrentlyOn >= 0) {
        fielder->lastBaseTouched = fielder->baseCurrentlyOn;
    }

    g_FieldingLogic.tagOutFirstFrameInd = 0;
    if (!(g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && g_Minigame.wallBallRotatePitchersInd == 1)) {
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
    }

    SATURATING_INCREMENT(fielder->timeSinceThrowWasCaught);

    if (fielder->unused_thrownCatchLockoutFrames != 0) {
        fielder->unused_thrownCatchLockoutFrames--;
    }
    if (fielder->hitKnockbackCountdown != 0) {
        fielder->hitKnockbackCountdown--;
    }
    if (fielder->stunFramesOnFireBall != 0) {
        fielder->stunFramesOnFireBall--;
    }
    if (fielder->catchAnimation == CATCH_ANIMATION_NONE && fielder->runningCatchCountDown != 0) {
        fielder->runningCatchCountDown--;
    }
    if (fielder->unused_keepVelocityFrames != 0) {
        fielder->unused_keepVelocityFrames--;
    }
    if (fielder->framesSinceWallReboundChosen != 0) {
        SATURATING_INCREMENT(fielder->framesSinceWallReboundChosen);
    }

    if (fielderIndex == FIELDING_POSITION_PITCHER) {
        if (fielder->knockedBackByBallInd != 0) {
            g_FieldingLogic.pitcher_inPitchingState = 0;
        }

        if ((g_Ball.framesSinceHit == fielder->lockoutDuration && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) ||
            (fielder->stanceCode >= 5 && fielder->stanceCode <= 9 && g_Ball.framesSinceHit <= 1 &&
             g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) ||
            (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE && g_Ball.framesSinceHit <= 101)) {
            if (!(g_Ball.lineDriveThroughPitcherInd != 0 && g_Ball.framesSinceHit < fielder->lockoutDuration) &&
                g_FieldingLogic.pitcher_inPitchingState != 0) {
                fielder->pos.x = g_Pitcher.pitcherCoord.x;
                fielder->pos.z = g_Pitcher.pitcherCoord.z;
                g_FieldingLogic.pitcher_inPitchingState = 0;
#if VERSION >= VERSION_JP // the demos never set or clear this flag
                g_Pitcher.unused_pitcherIsFielder = 1;
#endif
            }
        }
    }

    if (fielderIndex == FIELDING_POSITION_CATCHER) {
        if (!g_d_GameSettings.minigamesEnabled && g_FieldingLogic.catcherNotFocusedOnRunnerScoring != 0) {
            int framesSinceHit = g_Ball.framesSinceHit;

            if ((framesSinceHit > g_Fielders[FIELDING_POSITION_CATCHER].lockoutDuration || g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_3) &&
                (framesSinceHit > CATCHER_WAIT_FRAMES + 100 || g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_3)) {
                if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
                    framesSinceHit -= 100;
                }

                if (framesSinceHit < CATCHER_HOME_PLATE_FRAMES) {
                    if (g_Runners[3].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                        g_Runners[3].fractionalBasesRan >= 3.3f) {
                        g_FieldingLogic.catcherNotFocusedOnRunnerScoring = 0;
                    } else if (g_Fielders[FIELDING_POSITION_CATCHER].autoMovementFunctionIndex != AUTO_MOVEMENT_COVER_BASE) {
                        g_FieldingLogic.catcherNotFocusedOnRunnerScoring = 0;
                    }

                    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_HOME) {
                        g_FieldingLogic.catcherNotFocusedOnRunnerScoring = 0;
                    }
                } else {
                    g_FieldingLogic.catcherNotFocusedOnRunnerScoring = 0;
                }
            }
        }
    }

    dx = fielder->pos.x;
    dz = fielder->pos.z;
    sqx = dx * dx;
    sqz = dz * dz;
    fielder->distanceFromHomePlate = dolsqrtf2(sqx + sqz);
    fielder->distanceToBases[COVER_LOCATION_HOME] = fielder->distanceFromHomePlate;

    for (i = 1; i <= COVER_LOCATION_THIRD; i++) {
        dx = base_MoundCoordinates[i].x - fielder->pos.x;
        dz = base_MoundCoordinates[i].z - fielder->pos.z;
        sqx = dx * dx;
        sqz = dz * dz;
        fielder->distanceToBases[i] = dolsqrtf2(sqx + sqz);
    }

    dx = base_MoundCoordinates[COVER_LOCATION_MOUND].x - fielder->pos.x;
    dz = base_MoundCoordinates[COVER_LOCATION_MOUND].z - fielder->pos.z;
    sqx = dx * dx;
    sqz = dz * dz;
    fielder->distanceToMound = dolsqrtf2(sqx + sqz);

    fielder->outFieldZoneCode = getOutfieldZoneCode(fielder->pos.x, fielder->pos.z);

    fielder->distanceFromBallLastFrame = fielder->distanceFromBall;
    dx = g_Ball.ballPosition.x - fielder->pos.x;
    dz = g_Ball.ballPosition.z - fielder->pos.z;
    sqx = dx * dx;
    sqz = dz * dz;
    fielder->distanceFromBall = dolsqrtf2(sqx + sqz);

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        dx = g_Ball.landingSpotLocation.x - fielder->pos.x;
        dz = g_Ball.landingSpotLocation.z - fielder->pos.z;
        sqx = dx * dx;
        sqz = dz * dz;
        fielder->distanceFromLandingSpot = dolsqrtf2(sqx + sqz);
    }

    fielder->playerAngleFromHome = calculateAngleFromCoordinates(fielder->pos.x, fielder->pos.z);
    fielder->angleFromHomeRadians = game_atan2(fielder->pos.x, fielder->pos.z);

    fielder->distanceFromEachFielder[fielderIndex] = 0.0f;
    for (i = fielderIndex + 1; i < PLAYERS_PER_TEAM; i++) {
        dx = g_Fielders[i].pos.x - fielder->pos.x;
        dz = g_Fielders[i].pos.z - fielder->pos.z;
        sqx = dx * dx;
        sqz = dz * dz;
        fielder->distanceFromEachFielder[i] = dolsqrtf2(sqx + sqz);
        g_Fielders[i].distanceFromEachFielder[fielderIndex] = fielder->distanceFromEachFielder[i];
    }

    fielder->desiredMovementDirectionFPrev5 = fielder->desiredMovementDirectionFPrev4;
    fielder->desiredMovementDirectionFPrev4 = fielder->desiredMovementDirectionFPrev3;
    fielder->desiredMovementDirectionFPrev3 = fielder->desiredMovementDirectionFPrev2;
    fielder->desiredMovementDirectionFPrev2 = fielder->desiredMovementDirectionFPrev1;
    fielder->desiredMovementDirectionFPrev1 = fielder->desiredMovementDirection2;

    if (!g_d_GameSettings.minigamesEnabled) {
        if (g_Ball.fielderWBallIndex == fielderIndex) {
            handleBodyCheck2(fielderIndex);
        }

        setInBasePathFromPosition(fielder);
    }

    if (fielder->catchAnimation != CATCH_ANIMATION_NONE) {
        catchAnimationProgression(fielderIndex);
    } else {
        checkForCatchBallAction(fielderIndex);
    }

    dx = fielder->IntendedLocation.x - fielder->pos.x;
    dz = fielder->IntendedLocation.z - fielder->pos.z;
    sqx = dx * dx;
    sqz = dz * dz;
    fielder->distanceFromAutoLocation = dolsqrtf2(sqx + sqz);

    if (g_Ball.framesSinceHit < fielder->lockoutDuration || fielder->animatingActionInd != 0) {
        fielder->lockedOutInd = 1;
    } else {
        fielder->lockedOutInd = 0;
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && fielder->AI_Ind != 0) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL_ON_FOUL);
    }

    if (g_Ball.framesSinceHit > 60 && g_Ball.lineDriveThroughPitcherInd != 0) {
        g_Ball.lineDriveThroughPitcherInd = 2;
    }

    fielder->stanceCode = 1;

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        fielder->stanceCode = STANCE_CODE_INNING_OVER;
    } else if (g_RunningLogic.nOffensivePlayersOnField == 0 || g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        fielder->stanceCode = 0;
    } else if (g_Ball.fielderWBallIndex == fielderIndex) {
        fielder->stanceCode = STANCE_CODE_HOLDING_BALL;
    } else if (g_FieldingLogic.fielderAutoMovementCode[fielderIndex] == FIELDER_MOVEMENT_CODE_GO_TO_BALL ||
               g_FieldingLogic.fielderAutoMovementCode[fielderIndex] == FIELDER_MOVEMENT_CODE_SELECTED) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            fielder->stanceCode = STANCE_CODE_READY;
        } else if (g_Ball.ballVelocity > 0.3f) {
            fielder->stanceCode = STANCE_CODE_READY;
        }
    } else if (g_Ball.ballState == BALL_STATE_HELD || g_Ball.ballState == BALL_STATE_THROWN) {
        if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
            if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
                fielder->stanceCode = 0;
            } else if (fielder->locationResponsibleForCovering < 0) {
                fielder->stanceCode = 0;
            }
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY ||
               g_GameLogic.gameStatus == GAME_STATUS_DEFAULT ||
               (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.framesSinceHit < 60)) {
        fielder->stanceCode = STANCE_CODE_READY;
    }
}

// .text:0x00055CC4 size:0x228 mapped:0x80694D58
void fielderUpdateChasingRunnerValues(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->unknown_Unused == 2 && g_Ball.fielderWBallIndex != fielderIndex) {
        fielder->unknown_Unused = 0;
    }

    if (fielder->currentVelocity <= 0.0f) {
        fielder->runningAngle = -1;
        fielder->framesSinceStartedMoving = 0;
    } else {
        fielder->runningAngle = radToShortAngle(fielder->desiredMovementDirection2);
        SATURATING_INCREMENT(fielder->framesSinceStartedMoving);
    }

    if (g_FieldingLogic.runnerChasingAfter >= 0 && fielder->autoFielderInd == 0 &&
        g_Runners[g_FieldingLogic.runnerChasingAfter].runnerStatus != RUNNER_STATUS_ON_FIELD) {
        g_FieldingLogic.runnerChasingAfter = -1;
    }

    if (g_Ball.ballState == BALL_STATE_HELD || g_Ball.ballState == BALL_STATE_THROWN) {
        if (g_FieldingLogic.tagChaseFromBase >= 0 &&
            g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER) {
            s16 runnerChasingAfter = g_FieldingLogic.runnerChasingAfter;

            if (runnerChasingAfter >= 0) {
                f32 percentTowardsNextBase = g_Runners[runnerChasingAfter].percentTowardsNextBase;

                if (percentTowardsNextBase >= 0.3f && percentTowardsNextBase <= 0.65f) {
                    g_FieldingLogic.rundownRunner = runnerChasingAfter;
                }
            }
        }

        {
            s16 rundownRunner = g_FieldingLogic.rundownRunner;

            if (rundownRunner >= 0) {
                if (g_Runners[rundownRunner].runnerStatus != RUNNER_STATUS_ON_FIELD ||
                    g_Runners[rundownRunner].baseStandingOn >= 0) {
                    g_FieldingLogic.rundownRunner = -1;
                } else {
                    u8 currentBase = g_Runners[rundownRunner].currentBase;
                    u8 nextBase = g_Runners[rundownRunner].nextBase;
                    s16 locationThrownTo = g_FieldingLogic.locationThrownTo;

                    if (locationThrownTo != COVER_LOCATION_NONE && locationThrownTo != currentBase && locationThrownTo != nextBase) {
                        g_FieldingLogic.rundownRunner = -1;
                    }

                    if (g_FieldingLogic.ballHolderTargetBase != -1 &&
                        g_FieldingLogic.ballHolderTargetBase != BALL_HOLDER_TARGET_CHASE_RUNNER &&
                        g_FieldingLogic.ballHolderTargetBase != currentBase &&
                        g_FieldingLogic.ballHolderTargetBase != nextBase) {
                        g_FieldingLogic.rundownRunner = -1;
                    }
                }
            }
        }
    }
}

// .text:0x00055918 size:0x3AC mapped:0x806949AC
void fielder_endOfInning_deadball_updateCounters(void) {
    int i;
    s32 j;

    if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
        fielderAI_ensureSomeoneChasesBall();
    }

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING && g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (g_Fielders[i].autoMovementFunctionIndex == AUTO_MOVEMENT_RUN_OFF_FIELD) {
                continue;
            }
            if (g_Ball.fielderWBallIndex == i && g_FieldingLogic.bodyCheckResult != BODY_CHECK_RESULT_NONE) {
                continue;
            }
            if (g_Fielders[i].knockedBackByBallInd != 0) {
                continue;
            }

            setFielderAutoMovementIfValid(i, AUTO_MOVEMENT_RUN_OFF_FIELD);
        }
    }

    if (g_Ball.unused_fieldersHoldStillCode >= 1 && g_Ball.unused_fieldersHoldStillCode <= 4) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            setFielderAutoMovementIfValid(i, AUTO_MOVEMENT_STAY_STILL);
        }
    } else if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (!(g_Ball.unused_fieldersHoldStillCode >= 1 && g_Ball.unused_fieldersHoldStillCode <= 4) &&
                g_Fielders[i].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_HUMAN && g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
                continue;
            }
            if (g_Fielders[i].autoMovementFunctionIndex == AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS) {
                continue;
            }
            if (g_Fielders[i].catchAnimation != CATCH_ANIMATION_NONE) {
                continue;
            }

            setFielderAutoMovementIfValid(i, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        }
    }

    if (g_FieldingLogic.humanSelectedPlaceToThrow >= 0) {
        SATURATING_INCREMENT(g_FieldingLogic.bufferedThrowFrames);
        if (g_FieldingLogic.bufferedThrowFrames > 30) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_NONE;
            g_FieldingLogic.bufferedThrowFrames = 0;
        }
    }

    if (g_FieldingLogic.locationThrownTo >= 0) {
        if (g_Ball.ballState == BALL_STATE_THROWN) {
            g_FieldingLogic.throwWindupFrames = 0;
        } else SATURATING_INCREMENT(g_FieldingLogic.throwWindupFrames);
    } else {
        g_FieldingLogic.throwWindupFrames = 0;
    }

    if (g_FieldingLogic.always0_012b != 0) {
        if (g_Ball.fielderWBallIndex < 0) {
            g_FieldingLogic.always0_012b = 0;
        } else if (g_Fielders[g_Ball.fielderWBallIndex].baseCurrentlyOn >= 0) {
            g_FieldingLogic.always0_012b = 0;
        } else {
            g_FieldingLogic.always0_012b--;
        }
    }

    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        g_Fielders[j].throwWindupEstimate = THROW_WINDUP_FRAMES;
    }
}

// .text:0x00055710 size:0x208 mapped:0x806947A4
void handleBodyCheck2(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    InMemRunnerType* runner;
    int base = fielder->baseCurrentlyOn;
    int i;

    if (g_FieldingLogic.bodyCheckResult != BODY_CHECK_RESULT_NONE) {
        int runnerIndex = g_FieldingLogic.index_runnerAttemptingBodycheck;

        if (g_Runners[runnerIndex].baseStandingOn >= 0 ||
            g_Runners[runnerIndex].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            g_FieldingLogic.bodyCheckResult = BODY_CHECK_RESULT_NONE;
            g_FieldingLogic.framesRunnerIsOutBy = 0;
        }
        return;
    }

    if (g_FieldingLogic.baseFielderIsOn >= 0) {
        base = g_FieldingLogic.baseFielderIsOn;
    }
    if (base < 0) {
        return;
    }

    for (i = 3; i >= 0; i--) {
        runner = &g_Runners[i];

        if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD) {
            continue;
        }
        // Skips a runner under any force (FORCE_OUT_TYPE_FORCED_TO_ADVANCE or FORCE_OUT_TYPE_OUT_ON_FORCE).
        if (runner->forceOutCd > FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
            continue;
        }
        if (runner->baseRunningTowards != base) {

            continue;
        }
        if (runner->tagUpStatus != TAG_UP_TYPE_NONE) {
            continue;
        }
        if (runner->baseStandingOn >= 0) {
            continue;
        }
        if (runner->actionCode == RUNNER_ACTION_NONE) {
            continue;
        }

        if (runner->actionCode == RUNNER_ACTION_BODY_CHECK_WON) {
            fielder->bodyCheckResult = BODY_CHECK_RESULT_RUNNER_WON;
            g_FieldingLogic.bodyCheckResult = BODY_CHECK_RESULT_RUNNER_WON;
            g_FieldingLogic.framesRunnerIsOutBy = BODY_CHECK_FRAMES;
            g_FieldingLogic.fielderTagType = FIELDER_TAG_BODY_CHECK_WON;
            fielder->bodyCheckStatus = BODY_CHECK_STATUS_NONE;
            g_FieldingLogic.bodyCheckResultThisPlay = BODY_CHECK_RESULT_RUNNER_WON;
            fielder->bodyCheckRunnerNumber = i;

            // BUG: the demos rumble the batting team's controller
            if (!g_GameLogic.teamIsCPU[DEMO_VALUE(g_GameLogic.teamBatting, g_GameLogic.teamFielding)]) {
                rumblePlayer(DEMO_VALUE(g_GameLogic.teamBatting, g_GameLogic.teamFielding), 2);
            }
        } else if (runner->actionCode == RUNNER_ACTION_BODY_CHECK_FAILED) {
            fielder->bodyCheckResult = BODY_CHECK_RESULT_FIELDER_WON;
            fielder->bodyCheckStatus = BODY_CHECK_STATUS_NONE;
            g_FieldingLogic.bodyCheckResult = BODY_CHECK_RESULT_FIELDER_WON;
            g_FieldingLogic.framesRunnerIsOutBy = runner->actionFrames_countDown;
            g_FieldingLogic.fielderTagType = FIELDER_TAG_BODY_CHECK_FAILED;
            g_FieldingLogic.bodyCheckResultThisPlay = BODY_CHECK_RESULT_FIELDER_WON;
            fielder->bodyCheckRunnerNumber = i;
        } else {
            if (runner->actionFrames_countDown < BODY_CHECK_FRAMES) {
                g_FieldingLogic.bodyCheckResult = BODY_CHECK_RESULT_RUNNER_WON;
                g_FieldingLogic.framesRunnerIsOutBy = BODY_CHECK_FRAMES;
            } else {
                g_FieldingLogic.bodyCheckResult = BODY_CHECK_RESULT_FIELDER_WON;
                g_FieldingLogic.framesRunnerIsOutBy = runner->actionFrames_countDown;
            }
        }

        g_FieldingLogic.index_runnerAttemptingBodycheck = i;
        return;
    }
}

// .text:0x000555AC size:0x164 mapped:0x80694640
void updateFielderInBasePath(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 lo;
    f32 hi;

    fielder->inBasePath = BASE_PATH_NONE;

    if (fielder->pos.z > 45.0f) {
        return;
    }
    if (fielder->pos.z < -5.0f) {
        return;
    }

    if (fielder->pos.x > 25.0f) {
        return;
    }
    if (fielder->pos.x < -25.0f) {
        return;
    }

    if (fielder->pos.z > base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
        lo = base_MoundCoordinates[COVER_LOCATION_SECOND].z - 2.0f;
        hi = 4.0f + base_MoundCoordinates[COVER_LOCATION_SECOND].z;

        if (fielder->pos.x > 0.0f) {
            if (fielder->pos.z > -fielder->pos.x + lo && fielder->pos.z < -fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_FIRST_TO_SECOND;
            }
        } else {
            if (fielder->pos.z > fielder->pos.x + lo && fielder->pos.z < fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_SECOND_TO_THIRD;
            }
        }
    } else {
        lo = base_MoundCoordinates[COVER_LOCATION_HOME].z - 4.0f;
        hi = 2.0f + base_MoundCoordinates[COVER_LOCATION_HOME].z;

        if (fielder->pos.x > 0.0f) {
            if (fielder->pos.z > fielder->pos.x + lo && fielder->pos.z < fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_HOME_TO_FIRST;
            }
        } else {
            if (fielder->pos.z > -fielder->pos.x + lo && fielder->pos.z < -fielder->pos.x + hi) {
                fielder->inBasePath = BASE_PATH_THIRD_TO_HOME;
            }
        }
    }
}

// .text:0x00055370 size:0x23C mapped:0x80694404
void fielding_updateAllFieldersPostMovement(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_d_GameSettings.minigamesEnabled && g_Minigame.minigameRelatedIndex != i) {
            continue;
        }

        updateFielderDirectionFacing(i);
        g_Fielders[i].groundDistanceFromBall = ballDistCalculator(g_Fielders[i].pos.x, g_Fielders[i].pos.z);

        if (0.0f == g_Fielders[i].currentVelocity) {
            g_Fielders[i].xMovementDir = 0.0f;
            g_Fielders[i].zMovementDir = 0.0f;
        } else {
            g_Fielders[i].xMovementDir = g_Fielders[i].velocityX / g_Fielders[i].currentVelocity;
            g_Fielders[i].zMovementDir = g_Fielders[i].velocityZ / g_Fielders[i].currentVelocity;
        }

        g_Fielders[i].unused_alwaysSetTo0 = 0;
        g_Fielders[i].attachedKlaptrapCount = 0;
    }

    fielding_handleCollisionsAndSpecialActions();

    if (g_d_GameSettings.minigamesEnabled) {
        minigame_handleFielderCollisions();
    } else if (g_Ball.fielderWBallIndex >= 0) {
        i = g_Ball.fielderWBallIndex;
        g_Ball.ballPosition.x = g_Fielders[i].pos.x;
        g_Ball.ballPosition.y = g_Fielders[i].pos.y;
        g_Ball.ballPosition.z = g_Fielders[i].pos.z;
        g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x = g_Ball.ballPosition.x;
        g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z = g_Ball.ballPosition.z;
        g_Ball.ballDistanceFromHome = VEC_LENGTH_XZ(&g_Ball.ballPosition);
    }
}

/* ============================================================================
 * Facing, collisions, base standing and velocity
 * Facing direction, fielder collisions and special actions, standing-on-base state, velocity,
 * sprinting, dive distances.
 * ============================================================================ */

// .text:0x00054B58 size:0x818 mapped:0x80693BEC
void updateFielderDirectionFacing(int fielderIndex) {
    // Kept goto: testing throwAnimState once more in place of the jump adds a compare.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;

    if (g_Ball.framesSinceHit < fielder->lockoutDuration) {
        if (fielderIndex != g_Ball.fielderWBallIndex) {
            if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_PIRANHA_PANIC &&
                g_Minigame.GameMode_MiniGame != MINI_GAME_ID_STAR_DASH) {
                return;
            }
        }
    }

    if (fielder->standingStillInd == 2 || fielder->standingStillInd == 3 ||
        fielder->standingStillInd == 4 || fielder->standingStillInd == 7 ||
        fielder->standingStillInd == 8) {
        return;
    }

    if (fielder->anim0FPlayingInd != 0) {
        return;
    }

    if (fielder->tagAnimPlayingInd != 0 && fielder->throwAnimState == THROW_ANIM_STATE_NONE) {
        if (fielder->bodyCheckResult != BODY_CHECK_RESULT_NONE) {
            int prevBase = (fielder->bodyCheckBase + 3) & 3;

            dx = base_MoundCoordinates[prevBase].x - base_MoundCoordinates[fielder->bodyCheckBase].x;
            dz = base_MoundCoordinates[prevBase].z - base_MoundCoordinates[fielder->bodyCheckBase].z;

            fielder->desiredMovementDirection = ATAN2F(dz, dx);
            return;
        } else {
            s16 runnerIdx = g_FieldingLogic.runnerBeingTargettedForOut;

            if (runnerIdx < 0) {
                return;
            }
            if (fielder->framesInTagAnim > 1) {
                return;
            }

            {
                InMemRunnerType* runner = &g_Runners[runnerIdx];
                fielder->desiredMovementDirection =
                    ATAN2F(runner->position.z - fielder->pos.z, runner->position.x - fielder->pos.x);
            }
            return;
        }
    }

    {
        f32 angleTowardBall = ATAN2F(g_Ball.ballPosition.z - fielder->pos.z,
                                      g_Ball.ballPosition.x - fielder->pos.x);
        f32 angleTowardHome;
        f32 angle2;

        if (g_Ball.warioWaluGarlicIsActive != 0) {
            dz = g_Ball.warioStarHitCoords[2].z - fielder->pos.z;
            dx = g_Ball.warioStarHitCoords[2].x - fielder->pos.x;
            if (dolsqrtf2(dx * dx + dz * dz) < fielder->distanceFromLandingSpot) {
                angleTowardBall = ATAN2F(dz, dx);
            }
        }

        angleTowardHome = ATAN2F(base_MoundCoordinates[COVER_LOCATION_MOUND].z - fielder->pos.z,
                                  base_MoundCoordinates[COVER_LOCATION_MOUND].x - fielder->pos.x);

        if (fielder->currentVelocity >= 0.01f) {
            if (fielder->velocityX == 0.0f && fielder->velocityZ == 0.0f) {
                angle2 = fielder->desiredMovementDirection;
            } else {
                angle2 = ATAN2F(fielder->velocityZ, fielder->velocityX);
            }
        } else {
            angle2 = fielder->desiredMovementDirection;
        }

        if (fielder->atDugoutAtEndOfInning != 0) {
            if (fielder->rosterLocation == g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding]) {
                fielder->desiredMovementDirection = angleTowardHome;
            } else {
                f32 x = dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome].x;
                f32 z = dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome].z;

                fielder->desiredMovementDirection = ATAN2F(z - fielder->pos.z, x - fielder->pos.x);
            }
            return;
        }

        if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            fielder->desiredMovementDirection = shortAngleToRad_Capped((s16)(fielder->knockOutAngle + ANGLE4K(180)));
            return;
        }

        if (fielder->catchAnimation == CATCH_ANIMATION_DIVE || fielder->catchAnimKind == CATCH_ANIM_KIND_DIVE) {
            fielder->desiredMovementDirection = fielder->actionDirectionRadians;
            return;
        }

        if (fielder->catchAnimation == CATCH_ANIMATION_WALL_JUMP && fielder->wallJumpFramesTillTopOfWallContact != 0) {
            fielder->desiredMovementDirection = fielder->actionDirectionRadians;
            return;
        }

        if (fielder->wallJumpStatus != WALL_JUMP_STATUS_NONE) {
            fielder->desiredMovementDirection = fielder->wallActionFacingAngle;
            fielder->wallActionFacingAngleInd = TRUE;
            return;
        }

        if (fielder->clamberStatus == CLAMBER_STATUS_CLIMBING || fielder->clamberStatus == CLAMBER_STATUS_LET_GO || fielder->clamberStatus == CLAMBER_STATUS_LET_GO_FALLING) {
            fielder->desiredMovementDirection = ATAN2F(fielder->velocityZ, fielder->velocityX);
            fielder->wallActionFacingAngleInd = TRUE;
            return;
        }

        if (fielder->clamberStatus == CLAMBER_STATUS_ON_WALL || fielder->clamberStatus == CLAMBER_STATUS_JUMP_OFF_DELAYED || fielder->clamberStatus == CLAMBER_STATUS_JUMP_OFF_FALLING) {
            fielder->desiredMovementDirection = radianAngleReduction(
                atan2(-fielder->wallActionFacingAngle, -fielder->actionDirectionRadians) + 3.1415927410125732);
            fielder->wallActionFacingAngleInd = TRUE;
            return;
        }

        if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE) {
            f32 angle = ATAN2F(-fielder->wallActionFacingAngle, -fielder->actionDirectionRadians);

            fielder->desiredMovementDirection = radianAngleReduction(angle);
            fielder->wallActionFacingAngleInd = TRUE;
            return;
        }

        if (fielder->isJump != 0) {
            fielder->desiredMovementDirection = angle2;
            fielder->wallActionFacingAngleInd = TRUE;
            return;
        }

        if (fielder->animatingActionInd != 0) {
            if (fielder->throwAnimState == THROW_ANIM_STATE_NONE) {
                if (fielder->catchFastBattedBallInd == TRUE) {
                    fielder->desiredMovementDirection = ATAN2F(-fielder->zDistToCatch, -fielder->xDistToCatch);
                    fielder->wallActionFacingAngleInd = TRUE;
                    return;
                }
#if VERSION >= VERSION_JP // the demos also turn a fielder who is knocked back
                if (fielder->hitKnockbackCountdown == 0)
#endif
                {
                    fielder->desiredMovementDirection = angle2;
                }
                return;
            }
        } else {
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
                s8 slot = g_Minigame.playerSlots.participantSlot[fielderIndex - FIELDING_POSITION_FIRST_BASE];

                if (g_Minigame.pP_swingFrames[slot] >= 0) {
                    fielder->desiredMovementDirection = ATAN2F(fielder->throwTarget.z - fielder->pos.z,
                                                                 fielder->throwTarget.x - fielder->pos.x);
                    fielder->unused_noRunnersToFaceInd = 0;
                    return;
                }
            }
            if (fielder->throwAnimState == THROW_ANIM_STATE_NONE) {
                goto cascade;
            }
        }

        if (g_Ball.ballState == BALL_STATE_HELD) {
            if (fielder->throwAnimState == THROW_ANIM_STATE_WILD_THROW) {
                fielder->desiredMovementDirection = ATAN2F(fielder->throwTarget.z - fielder->pos.z,
                                                             fielder->throwTarget.x - fielder->pos.x);
            } else if (g_Pitcher.pickOffLoc < BASE_FIRST || g_Pitcher.pickOffLoc > BASE_THIRD) {
                fielder->desiredMovementDirection = ATAN2F(fielder->throwTarget.z - fielder->pos.z,
                                                             fielder->throwTarget.x - fielder->pos.x);
            }
        }
        fielder->unused_noRunnersToFaceInd = 0;
        return;

cascade:
        if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING && fielder->currentVelocity &&
            g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
            f32 x = dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome].x;
            f32 z = dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome].z;

            fielder->desiredMovementDirection = ATAN2F(z - fielder->pos.z, x - fielder->pos.x);
            return;
        }

        if (fielder->closingInOnCatchingFlyBall == TRUE) {
            fielder->desiredMovementDirection = angleTowardBall;
            return;
        }

        if (fielder->framesSinceStartedMoving != 0 &&
            (fielder->currentVelocity >= 0.01f || fielder->framesSinceStartedMoving >= 3)) {
            fielder->desiredMovementDirection = angle2;
            return;
        }

        if (g_Ball.fielderWBallIndex == fielderIndex) {
            if (fielder->outFieldZoneCode >= FIELDER_ZONE_SHALLOW_OUTFIELD) {
                fielder->desiredMovementDirection = angleTowardHome;
            } else {
                faceBallHolderTowardRunners(fielderIndex);
            }
            return;
        }

        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC ||
            g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
            fielder->desiredMovementDirection = angleTowardHome;
            return;
        }

        if (g_Ball.ballState == BALL_STATE_HELD || g_Ball.ballState == BALL_STATE_THROWN) {
            if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
                fielder->desiredMovementDirection = angleTowardHome;
            } else {
                fielder->desiredMovementDirection = angleTowardBall;
            }
            return;
        }

        fielder->desiredMovementDirection = angleTowardBall;
    }
}

// .text:0x00054900 size:0x258 mapped:0x80693994
void faceBallHolderTowardRunners(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int runnerMask = g_RunningLogic.runnersByCurrentBaseMask;
    f32 targetX;
    f32 targetZ;

    if (fielder->baseCurrentlyOn >= 0) {
        targetX = base_MoundCoordinates[COVER_LOCATION_MOUND].x;
        targetZ = base_MoundCoordinates[COVER_LOCATION_MOUND].z;
    } else {
        if (g_RunningLogic.nOffensivePlayersOnField == 0) {
            fielder->desiredMovementDirectionStored = fielder->desiredMovementDirection;
            fielder->unused_noRunnersToFaceInd = 1;
            return;
        }

        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
            runnerMask &= 0xFFF0;
        }

        switch (runnerMask) {
        case RUNNER_BIT_BATTER:
            targetX = base_MoundCoordinates[COVER_LOCATION_FIRST].x;
            targetZ = base_MoundCoordinates[COVER_LOCATION_FIRST].z;
            break;
        case RUNNER_BIT_ON_FIRST:
            targetX = 0.7f * base_MoundCoordinates[COVER_LOCATION_SECOND].x + 0.3f * base_MoundCoordinates[COVER_LOCATION_FIRST].x;
            targetZ = 0.7f * base_MoundCoordinates[COVER_LOCATION_SECOND].z + 0.3f * base_MoundCoordinates[COVER_LOCATION_FIRST].z;
            break;
        case RUNNER_BIT_ON_SECOND:
            targetX = 0.7f * base_MoundCoordinates[COVER_LOCATION_THIRD].x + 0.3f * base_MoundCoordinates[COVER_LOCATION_SECOND].x;
            targetZ = 0.7f * base_MoundCoordinates[COVER_LOCATION_THIRD].z + 0.3f * base_MoundCoordinates[COVER_LOCATION_SECOND].z;
            break;
        case (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST):
            targetX = 0.5f * (base_MoundCoordinates[COVER_LOCATION_FIRST].x + base_MoundCoordinates[COVER_LOCATION_SECOND].x);
            targetZ = 0.5f * (base_MoundCoordinates[COVER_LOCATION_FIRST].z + base_MoundCoordinates[COVER_LOCATION_SECOND].z);
            break;
        case (RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND):
            targetX = 0.5f * (base_MoundCoordinates[COVER_LOCATION_SECOND].x + base_MoundCoordinates[COVER_LOCATION_THIRD].x);
            targetZ = 0.5f * (base_MoundCoordinates[COVER_LOCATION_SECOND].z + base_MoundCoordinates[COVER_LOCATION_THIRD].z);
            break;
        case (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND):
            targetX = 0.3f * base_MoundCoordinates[COVER_LOCATION_THIRD].x + 0.7f * base_MoundCoordinates[COVER_LOCATION_SECOND].x;
            targetZ = 0.3f * base_MoundCoordinates[COVER_LOCATION_THIRD].z + 0.7f * base_MoundCoordinates[COVER_LOCATION_SECOND].z;
            break;
        case (RUNNER_BIT_BATTER | RUNNER_BIT_ON_SECOND):
            targetX = base_MoundCoordinates[COVER_LOCATION_MOUND].x;
            targetZ = base_MoundCoordinates[COVER_LOCATION_MOUND].z;
            break;
        default:
            targetX = base_MoundCoordinates[COVER_LOCATION_HOME].x;
            targetZ = base_MoundCoordinates[COVER_LOCATION_HOME].z;
            break;
        }
    }

    fielder->desiredMovementDirection = ATAN2F(targetZ - fielder->pos.z, targetX - fielder->pos.x);
}

// .text:0x000544B8 size:0x448 mapped:0x8069354C
void fielding_handleCollisionsAndSpecialActions(void) {
    u8 volume, reverb;
    InMemFielder* fielder;
    VecSrcDst inVec;
    CollisionStruct collision;
    u32 collisionType;
    Vec currentPos, prevPos;
    SND_VOICEID voiceID;
    int i;


    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        if (g_d_GameSettings.minigamesEnabled && g_Minigame.minigameRelatedIndex != i) {
            continue;
        }

        if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) &&
            fielder->distanceToMound > 6.5f && g_Ball.totalFramesAtPlay > 1 &&
            g_Ball.totalFramesAtPlay < 0x7fff && (i % 3) != (g_Ball.totalFramesAtPlay % 3)) {
            fielder->actionYOffset = fielder->storedPosY;
            collisionType = fielder->terrainUnderfoot;
#ifndef __MWERKS__
            minigameLeftoverZ = 0.0f;
#endif
        } else {
            inVec.src.x = fielder->pos.x;
            inVec.src.y = -1.0f;
            inVec.src.z = fielder->pos.z;
            inVec.dst.x = fielder->pos.x;
            inVec.dst.y = 1.0f;
            inVec.dst.z = fielder->pos.z;
#ifndef __MWERKS__
            minigameLeftoverZ = fielder->pos.z;
#endif

            collisionType = checkCollision(&inVec, &collision, 0, 0);
            if (collisionType == BALL_COLLISION_TYPE_NONE) {
                fielder->actionYOffset = 0.0f;
            } else {
                fielder->actionYOffset = -collision.position.y;
            }

            if ((collisionType & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_WATER) {
                currentPos.x = fielder->pos.x;
                currentPos.y = fielder->actionYOffset;
                currentPos.z = fielder->pos.z;
                prevPos.x = fielder->posXLastFrame;
                prevPos.y = fielder->actionYOffset;
                prevPos.z = fielder->posZLastFrame;

                if (updateFielderSplash((s8)i, &currentPos, &prevPos) >= 2) {
                    if (g_d_GameSettings.StadiumID == STADIUM_ID_PEACH_GARDEN) {
                        volume = (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD)
                                  ? toyFieldHazardSoundMix[0xe]
                                  : stadiumHazardSoundMix[0x86];
                        voiceID = sndFXStartEx(stadiumHazardSoundIDBases[STADIUM_ID_PEACH_GARDEN] + PEACH_SOUND_FIELDER_SPLASH, volume, SOUND_PAN_CENTER, 0);
                        reverb = (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD)
                                  ? toyFieldHazardSoundMix[0xf]
                                  : stadiumHazardSoundMix[0x87];
                        sndFXCtrl(voiceID, SND_MIDICTRL_REVERB, reverb);
                    } else if (g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE) {
                        volume = (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD)
                                  ? toyFieldHazardSoundMix[0x18]
                                  : stadiumHazardSoundMix[0xae];
                        voiceID = sndFXStartEx(stadiumHazardSoundIDBases[STADIUM_ID_DK_JUNGLE] + DK_SOUND_FIELDER_SPLASH, volume, SOUND_PAN_CENTER, 0);
                        reverb = (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD)
                                  ? toyFieldHazardSoundMix[0x19]
                                  : stadiumHazardSoundMix[0xaf];
                        sndFXCtrl(voiceID, SND_MIDICTRL_REVERB, reverb);
                    }
                }
            } else {
                resetFielderSplashState((s8)i);
            }

            if ((collisionType & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_ROUGH_TERRAIN) {
                processBallFielderCollision((u8)(i + 1));
            }

            fielder->storedPosY = fielder->actionYOffset;
        }

        if (fielder->isJump) {
            fielder->actionYOffset = fielder->actionYOffset + fielder->jumpY;
        }
        if (fielder->clamberStatus) {
            fielder->actionYOffset = fielder->wallActionCurrentHeight;
        }
        if (fielder->wallSplatStatus) {
            fielder->actionYOffset = fielder->wallActionCurrentHeight;
        }

        if (fielder->catchAnimation == CATCH_ANIMATION_WALL_JUMP) {
            fielder->actionYOffset = fielder->wallActionCurrentHeight;
            if (fielder->wallJumpFramesTillTopOfWallContact) {
                fielder->wallJumpStatus = WALL_JUMP_STATUS_CLIMBING;
            } else {
                fielder->wallJumpStatus = WALL_JUMP_STATUS_AT_WALL_TOP;
            }
        } else if (fielder->wallJumpStatus != WALL_JUMP_STATUS_NONE) {
            if (fielder->wallJumpStatus == WALL_JUMP_STATUS_AT_WALL_TOP) {
                f32 velocity;
                f32 height;

                fielder->wallJumpStatus = WALL_JUMP_STATUS_JUMPING_OFF;
                fielder->wallActionHeightAdjustment = 0.0f;
                fielder->wallActionFrameCounter = 0;

                velocity = 0.5f * fielder->jumpVelocity.y;
                height = fielder->wallActionCurrentHeight;
                do {
                    fielder->wallActionFrameCounter++;
                    velocity -= fielderActionConstants[VIDEO_RATE][11];
                    height += velocity;
                } while (!(height < 0.0f));

                getComponentsFromSAng(fielder->playerAngleFromHome, &fielder->wallActionVelo.x,
                                      &fielder->wallActionVelo.z);
                fielder->wallActionVelo.x *= -fielderActionConstants[VIDEO_RATE][13];
                fielder->wallActionVelo.z *= -fielderActionConstants[VIDEO_RATE][13];
            } else if (fielder->wallJumpStatus == WALL_JUMP_STATUS_JUMPING_OFF) {
                fielder->wallActionFrameCounter--;
                fielder->wallActionHeightAdjustment -= fielderActionConstants[VIDEO_RATE][11];
                fielder->wallActionCurrentHeight += fielder->wallActionHeightAdjustment;
                if (fielder->wallActionCurrentHeight < 0.0f) {
                    fielder->wallActionCurrentHeight = 0.0f;
                    fielder->wallJumpStatus = WALL_JUMP_STATUS_LANDED;
                    fielder->wallActionCountDown = specialFielderActionConstants[VIDEO_RATE].wallJumpLandCountdown;
                }
            }
            fielder->actionYOffset = fielder->wallActionCurrentHeight;
        }

        fielder->terrainUnderfoot = collisionType;
    }
}

// .text:0x00053F48 size:0x570 mapped:0x80692FDC
void minigame_handleFielderCollisions(void) {
    int i;
    int j;
    InMemFielder* outer;
    InMemFielder* inner;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 dxSq;
    f32 dzSq;
    f32 sumRadius;
    f32 frac;
    f32 cx;
    f32 cz;
    f32 nx;
    f32 nz;
    int outerIdx;
    int innerIdx;
    int currentTeam;
#if VERSION >= VERSION_JP // the demos don't check for walls after pushing the fielders apart
    int collided;
    VecXYZ scratch;
#endif
#if VERSION == VERSION_JP
    f32 outerX;
    f32 outerZ;
    f32 innerX;
    f32 innerZ;
#endif

    for (i = 0; i < PLAYERS_PER_TEAM - 1; i++) {
        outer = &g_Fielders[i];
        if (outer->rosterLocation < 0) {
            continue;
        }

        for (j = i + 1; j < PLAYERS_PER_TEAM; j++) {
            inner = &g_Fielders[j];
            if (inner->rosterLocation < 0) {
                continue;
            }

            dx = inner->pos.x - outer->pos.x;
            dz = inner->pos.z - outer->pos.z;
            dxSq = dx * dx;
            dzSq = dz * dz;
            dist = dolsqrtf2(dxSq + dzSq);

#if VERSION == VERSION_JP
            outerX = outer->pos.x;
            outerZ = outer->pos.z;
            innerX = inner->pos.x;
            innerZ = inner->pos.z;
#endif
            sumRadius = fielderCollisionRadius_ByWeight[outer->Weight] + fielderCollisionRadius_ByWeight[inner->Weight];
            if (!(dist < sumRadius)) {
                continue;
            }
            frac = fielderCollisionRadius_ByWeight[outer->Weight] / sumRadius;

            cx = outer->pos.x + frac * (inner->pos.x - outer->pos.x);
            cz = outer->pos.z + frac * (inner->pos.z - outer->pos.z);
            nx = cx - outer->pos.x;
            nz = cz - outer->pos.z;
            dist = dolsqrtf2(nx * nx + nz * nz);
#if VERSION >= VERSION_US
            if (!(dist > 0.0f)) {
                continue;
            }
#endif
            nx /= dist;
            nz /= dist;

            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
                outerIdx = g_Minigame.playerSlots.participantSlot[i - FIELDING_POSITION_FIRST_BASE];
                innerIdx = g_Minigame.playerSlots.participantSlot[j - FIELDING_POSITION_FIRST_BASE];
                if (g_Minigame.starDashStunType[outerIdx] != 0) {
                    continue;
                }
                if (g_Minigame.starDashStunType[innerIdx] != 0) {
                    continue;
                }
                currentTeam = (s8)g_Minigame.starDashStarHolder;
                if (outerIdx == currentTeam) {
                    g_Minigame.starDashStunType[innerIdx] = 1;
                    g_Minigame.starDashCollisionPushDelta[innerIdx].x = inner->pos.x - outer->pos.x;
                    g_Minigame.starDashCollisionPushDelta[innerIdx].z = inner->pos.z - outer->pos.z;
                    minigame_transferPoints(outerIdx, innerIdx);
                    continue;
                }
                if (innerIdx == currentTeam) {
                    g_Minigame.starDashStunType[outerIdx] = 1;
                    g_Minigame.starDashCollisionPushDelta[outerIdx].x = outer->pos.x - inner->pos.x;
                    g_Minigame.starDashCollisionPushDelta[outerIdx].z = outer->pos.z - inner->pos.z;
                    minigame_transferPoints(innerIdx, outerIdx);
                    continue;
                }
            }

            if (outer->currentVelocity <= 0.0f) {
                inner->pos.x = outer->pos.x + nx * (fielderCollisionRadius_ByWeight[outer->Weight] +
                                                    fielderCollisionRadius_ByWeight[inner->Weight]);
                inner->pos.z = outer->pos.z + nz * (fielderCollisionRadius_ByWeight[outer->Weight] +
                                                    fielderCollisionRadius_ByWeight[inner->Weight]);
            } else if (inner->currentVelocity <= 0.0f) {
                outer->pos.x = inner->pos.x - nx * (fielderCollisionRadius_ByWeight[outer->Weight] +
                                                    fielderCollisionRadius_ByWeight[inner->Weight]);
                outer->pos.z = inner->pos.z - nz * (fielderCollisionRadius_ByWeight[outer->Weight] +
                                                    fielderCollisionRadius_ByWeight[inner->Weight]);
            } else {
                outer->pos.x = cx - nx * fielderCollisionRadius_ByWeight[outer->Weight];
                outer->pos.z = cz - nz * fielderCollisionRadius_ByWeight[outer->Weight];
                inner->pos.x = cx + nx * fielderCollisionRadius_ByWeight[inner->Weight];
                inner->pos.z = cz + nz * fielderCollisionRadius_ByWeight[inner->Weight];
            }

#if VERSION >= VERSION_JP // the demos don't check for walls after pushing the fielders apart
            collided = updateFielderPosition_checkFielderCollision(i, &scratch);
            if (collided != 0) {
                outer->pos.x = US_JP(outer->posXLastFrame, outerX);
                outer->pos.z = US_JP(outer->posZLastFrame, outerZ);
            }
            collided = updateFielderPosition_checkFielderCollision(j, &scratch);
            if (collided != 0) {
                inner->pos.x = US_JP(inner->posXLastFrame, innerX);
                inner->pos.z = US_JP(inner->posZLastFrame, innerZ);
            }
#endif
        }
    }
}

// .text:0x00053EE8 size:0x60 mapped:0x80692F7C
void fielder_standStillOnFoulBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielderIndex == FIELDING_POSITION_NONE) {
        return;
    }

    fielder->autoMovementFunctionIndex = AUTO_MOVEMENT_STAY_STILL_ON_FOUL;
    if (autoMovementFunctions[AUTO_MOVEMENT_STAY_STILL_ON_FOUL].code >= 0) {
        g_FieldingLogic.fielderAutoMovementCode[fielderIndex] = autoMovementFunctions[AUTO_MOVEMENT_STAY_STILL_ON_FOUL].code;
    }
    fielder->writeOnly_stopReason = 0;
    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    fielder->unknown_writeOnly_always0 = 0;
    fielder->timeSinceThrowWasCaught = 0;
    fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
}

// .text:0x0005372C size:0x7BC mapped:0x806927C0
static inline void releaseCoverAssignment(int fielderIndex);

void setStandingOnBaseVariables(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dist;
    f32 threshold;

    if (fielder->locationResponsibleForCovering >= 0 && fielder->locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
        f32 dx = base_MoundCoordinates[fielder->locationResponsibleForCovering].x - fielder->pos.x;
        f32 dz = base_MoundCoordinates[fielder->locationResponsibleForCovering].z - fielder->pos.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;
        dist = dolsqrtf2(sqx + sqz);

        threshold = thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight];
        if (threshold > dist) {
            g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = TRUE;
            fielder->baseCurrentlyOn = fielder->locationResponsibleForCovering;
            if (fielderIndex == FIELDING_POSITION_PITCHER && fielder->pitcherHeadingToCover1stOr3rd == 1) {
                fielder->pitcherHeadingToCover1stOr3rd = 0;
            }
        }

#if VERSION >= VERSION_JP // in the demos the fielder with the ball keeps a base that someone else covers
        if (g_Ball.fielderWBallIndex == fielderIndex) {
            if (g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] != fielderIndex &&
                g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] >= 0 &&
                g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] != FALSE) {
                releaseCoverAssignment(fielderIndex);
            }
        }
#endif
    } else {
        if (g_Ball.fielderWBallIndex == fielderIndex) {
            s32 i;
            for (i = 0; i < NUM_BASES; i++) {
                f32 dx = base_MoundCoordinates[i].x - fielder->pos.x;
                f32 dz = base_MoundCoordinates[i].z - fielder->pos.z;
                f32 sqx = dx * dx;
                f32 sqz = dz * dz;
                dist = dolsqrtf2(sqx + sqz);

                threshold = thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight];
                if (!(threshold > dist)) {
                    continue;
                }

                releaseCoverAssignment(g_FieldingLogic.fielderAssignedLocationIndex[i]);

                fielder->locationResponsibleForCovering = i;
                g_FieldingLogic.fielderAssignedLocationIndex[i] = fielderIndex;
                fielder->coverRole = COVER_ROLE_BASE;
                g_FieldingLogic.baseCoveredInd[i] = TRUE;
                break;
            }
        }
    }

    if (fielder->baseCurrentlyOn >= 0) {
        f32 dx = base_MoundCoordinates[fielder->baseCurrentlyOn].x - fielder->pos.x;
        f32 dz = base_MoundCoordinates[fielder->baseCurrentlyOn].z - fielder->pos.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;
        dist = dolsqrtf2(sqx + sqz);

        if (g_Ball.fielderWBallIndex == fielderIndex) {
            threshold = thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight] + 0.4f;
            if (threshold < dist) {
                fielder->baseCurrentlyOn = -1;
            }
        } else {
            threshold = thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight] + 0.8f;
            if (threshold < dist) {
                fielder->baseCurrentlyOn = -1;
            }
        }
    }

    if (fielder->isJump) {
        fielder->baseCurrentlyOn = -1;
    }

    if (fielder->baseCurrentlyOn < 0) {
        int base;
        for (base = 0; base < NUM_BASES; base++) {
            if (g_FieldingLogic.fielderAssignedLocationIndex[base] == fielderIndex) {
                g_FieldingLogic.baseCoveredInd[base] = FALSE;
                break;
            }
        }
    }
}

// .text:0x00053130 size:0x5FC mapped:0x806921C4
int updateFielderPositionAndVelocityForSpecialActions(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    s8 idx;
    CharacterModel* animPtr = hugeAnimStruct.objects[9];

    if (g_d_GameSettings.minigamesEnabled) {
        idx = (s8)g_Minigame.playerSlots.participantSlot[fielderIndex - FIELDING_POSITION_FIRST_BASE];
        animPtr = hugeAnimStruct.objects[idx];
    }

    if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS && animPtr != NULL) {
        s16 animId = animPtr->animId;
        if (animId >= CHARACTER_ANIM_CATCH_CENTRE_HIGH && animId <= CHARACTER_ANIM_CATCH_BOBBLED) {
            return FIELDER_SPECIAL_MOVE_HELD;
        }
    }

    if (fielder->onFire) {
        fielderOnFirePosAndVelo(fielderIndex);
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (fielder->knockoutStatus) {
        knockOut_setPosAndVelo(fielderIndex);
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (fielder->bodyCheckResult) {
        fielderBodyCheck_setStatus_Pos_Velo(fielderIndex);
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (fielder->catchAnimation == CATCH_ANIMATION_NONE && fielder->autoCatch0_noCatchAnimationOnly1 != 0) {
        if (fielder->catchAnimKind == CATCH_ANIM_KIND_DIVE && fielder->animatingActionInd != 0) {
            return FIELDER_SPECIAL_MOVE_HELD;
        }
        fielder->autoCatch0_noCatchAnimationOnly1 = 0;
    } else if (fielder->catchAnimKind == CATCH_ANIM_KIND_DIVE && fielder->animatingActionInd != 0) {
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (fielder->catchAnimation == CATCH_ANIMATION_NONE && fielder->runningCatchCountDown != 0) {
        int collided;
        VecXYZ scratch;

        fielder->fielderVelocityDuringAction.x *= 0.95f;
        fielder->fielderVelocityDuringAction.z *= 0.95f;
        fielder->velocityX = fielder->fielderVelocityDuringAction.x;
        fielder->velocityZ = fielder->fielderVelocityDuringAction.z;

        fielder->currentVelocity = dolsqrtf2(fielder->velocityX * fielder->velocityX + fielder->velocityZ * fielder->velocityZ);

        collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
        if (collided) {
            fielder->pos.x = fielder->posXLastFrame;
            fielder->pos.z = fielder->posZLastFrame;
            fielder->currentVelocity = 0.0f;
            fielder->velocityX = 0.0f;
            fielder->velocityZ = 0.0f;
        } else {
            fielder->pos.x += fielder->velocityX;
            fielder->pos.z += fielder->velocityZ;
        }

        fielder->IntendedLocation.x = fielder->pos.x;
        fielder->IntendedLocation.z = fielder->pos.z;
        fielder->unused_movedThisFrame = 1;
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (g_Ball.unused_fieldersHoldStillCode) {
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (fielder->wallJumpStatus >= WALL_JUMP_STATUS_JUMPING_OFF) {
        if (fielder->wallJumpStatus == WALL_JUMP_STATUS_JUMPING_OFF) {
            fielder->wallActionVelo.x *= fielderActionConstants[VIDEO_RATE][14];
            fielder->wallActionVelo.z *= fielderActionConstants[VIDEO_RATE][14];
            fielder->pos.x += fielder->wallActionVelo.x;
            fielder->pos.z += fielder->wallActionVelo.z;
            fielder->IntendedLocation.x = fielder->pos.x;
            fielder->IntendedLocation.z = fielder->pos.z;
            fielder->unused_movedThisFrame = 1;
        } else if (fielder->wallJumpStatus == WALL_JUMP_STATUS_LANDED) {
            fielder->currentVelocity = 0.0f;
            fielder->wallActionCountDown--;
            if (fielder->wallActionCountDown == 0) {
                fielder->wallJumpStatus = WALL_JUMP_STATUS_NONE;
            }
        }
        return FIELDER_SPECIAL_MOVE_ACTION;
    }

    if (fielder->clamberStatus != CLAMBER_STATUS_NONE) {
        clamber_setPosAndVelo(fielderIndex);
        return FIELDER_SPECIAL_MOVE_ACTION;
    }

    if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE) {
        wallSplat_setPosAndVelo(fielderIndex);
        return FIELDER_SPECIAL_MOVE_ACTION;
    }

    if (fielder->isJump != 0) {
        jumpSetPosAndVelo(fielderIndex);
        return FIELDER_SPECIAL_MOVE_ACTION;
    }

    if (fielder->hitKnockbackCountdown != 0) {
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (fielder->stunFramesOnFireBall != 0) {
        return FIELDER_SPECIAL_MOVE_HELD;
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
        if (g_Minigame.pP_hitState[idx] != 0) {
            return FIELDER_SPECIAL_MOVE_HELD;
        }
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        u8 stunType = g_Minigame.starDashStunType[idx];
        if (stunType == 1 || stunType == 2) {
            return FIELDER_SPECIAL_MOVE_HELD;
        }
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        return FIELDER_SPECIAL_MOVE_NONE;
    }

    return fielder->lockoutDuration > g_Ball.framesSinceHit;
}

// .text:0x000530EC size:0x44 mapped:0x80692180
void stopFielderAtCurrentPosition(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    g_Fielders[fielderIndex].IntendedLocation.x = fielder->pos.x;
    g_Fielders[fielderIndex].IntendedLocation.y = fielder->pos.y;
    g_Fielders[fielderIndex].IntendedLocation.z = fielder->pos.z;
    g_Fielders[fielderIndex].velocityX = 0.0f;
    g_Fielders[fielderIndex].velocityZ = 0.0f;
    g_Fielders[fielderIndex].currentVelocity = 0.0f;
    g_Fielders[fielderIndex].distanceFromAutoLocation = 0.0f;
}

// .text:0x00052F4C size:0x1A0 mapped:0x80691FE0
void setFielderAutoCoords(int fielderIndex, f32 x, f32 z) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;

    fielder->IntendedLocation.x = x;
    fielder->IntendedLocation.z = z;

    dx = x - fielder->pos.x;
    dz = z - fielder->pos.z;

    if (0.0f == dx && 0.0f == dz) {
        fielder->currentVelocity = 0.0f;
        fielder->distanceFromAutoLocation = 0.0f;
    } else {
        fielder->desiredMovementDirection2 = ATAN2F(dz, dx);
        fielder->distanceFromAutoLocation = dolsqrtf2(dx * dx + dz * dz);
    }

    fielder->goingToAutoLocationInd = 1;
}

// .text:0x000526DC size:0x870 mapped:0x80691770
void setFielderVelocity(int fielderIndex) {
    // Kept gotos: merging the two early cases into one if/else chain tests minigamesEnabled twice.
    InMemFielder* fielder;
    VecXYZ scratch;
    int collided;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 sqx, sqz;

    fielder = &g_Fielders[fielderIndex];

    if (fielder->animatingActionInd) {
        fielder->standingStillInd = TRUE;
        return;
    }

    if (fielder->tagAnimPlayingInd) {
        fielder->standingStillInd = TRUE;
        return;
    }

    if (fielder->catchAnimation) {
        fielderMovement_VelocityDuringCatchAnimations(fielderIndex);
        fielder->movingFramesCounter = 0;
        return;
    }

    if (fielder->distanceFromAutoLocation > 0.0f) {
        {
            int desiredAngle = radToShortAngle(fielder->desiredMovementDirection2);
            int prevDesiredAngle = radToShortAngle(fielder->desiredMovementDirectionFPrev1);
            getDifferenceInAngle(desiredAngle, prevDesiredAngle);
        }

        if (!(g_d_GameSettings.minigamesEnabled && fielder->AI_Ind)) {
            if (fielder->AI_Ind != 0 &&
                (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI ||
                 fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_AI) &&
                (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_INTERCEPT || fielder->ballTrackingTarget == BALL_TRACKING_TARGET_BALL_POS)) {
                fielder->standingStillInd = FALSE;
                goto switchSection;
            }

            if (fielderIndex == g_Ball.fielderWBallIndex && g_FieldingLogic.runnerChasingAfter >= 0 &&
                (g_FieldingLogic.fielderTagType == FIELDER_TAG_RUNNING || g_FieldingLogic.fielderTagType == FIELDER_TAG_UNUSED_3 ||
                 g_FieldingLogic.fielderTagType == FIELDER_TAG_UNUSED_4) &&
                g_FieldingLogic.tagResult_1out_2safe == TAG_RESULT_OUT) {
                fielder->standingStillInd = FALSE;

                dx = g_Runners[g_FieldingLogic.runnerChasingAfter].position.x - fielder->pos.x;
                dz = g_Runners[g_FieldingLogic.runnerChasingAfter].position.z - fielder->pos.z;
                dist = dolsqrtf2(dx * dx + dz * dz);

                dist -= 1.2f;
                if (g_FieldingLogic.fielderTagType == FIELDER_TAG_UNUSED_4) {
                    dist *= 0.5f;
                    if (g_FieldingLogic.framesRunnerIsOutBy > 0) {
                        dist /= (f32)g_FieldingLogic.framesRunnerIsOutBy;
                    }
                    fielder->currentVelocity = dist;
                } else {
                    if (dist < 0.0f) {
                        dist = 0.0f;
                    }
                    if (g_FieldingLogic.framesRunnerIsOutBy > 0) {
                        fielder->currentVelocity = dist / (f32)g_FieldingLogic.framesRunnerIsOutBy;
                    } else {
                        fielder->currentVelocity = dist;
                    }
                }
                goto afterSwitch;
            }
        }

        if (g_FieldingLogic.fielderAutoMovementCode[fielderIndex] == FIELDER_MOVEMENT_CODE_TRACK_BALL &&
            fielder->fielderVeloAdjustmentCode >= FIELDER_VELO_ADJUST_DECEL_1 && fielder->fielderVeloAdjustmentCode <= FIELDER_VELO_ADJUST_STOP) {
            if (fielder->currentVelocity < 0.01f) {
                fielder->standingStillInd = FALSE;
                fielder->always0_notStandingStillInd = FALSE;
                fielder->movingFramesCounter = 0;
            } else {
                if (fielder->movingFramesCounter > FIELDER_STOP_FRAMES + 15) {
                    fielder->movingFramesCounter = FIELDER_STOP_FRAMES + 15;
                }
                if (fielder->movingFramesCounter != 0) {
                    fielder->movingFramesCounter--;
                }
            }
        } else {
            fielder->standingStillInd = FALSE;
            fielder->always0_notStandingStillInd = FALSE;
            SATURATING_INCREMENT(fielder->movingFramesCounter);
        }
    } else {
        fielder->standingStillInd = TRUE;
        if (fielder->movingFramesCounter > FIELDER_STOP_FRAMES + 15) {
            fielder->movingFramesCounter = FIELDER_STOP_FRAMES + 15;
        }
        if (fielder->movingFramesCounter != 0) {
            fielder->movingFramesCounter--;
        }
    }

switchSection:
    {
        switch (fielder->fielderVeloAdjustmentCode) {
        case FIELDER_VELO_ADJUST_JOG:
            setFielderJogVelocity(fielderIndex);
            break;
        case FIELDER_VELO_ADJUST_DECEL_1:
        case FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_1:
            fielder->currentVelocity -= 0.0005f;
            break;
        case FIELDER_VELO_ADJUST_DECEL_2:
        case FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_2:
            fielder->currentVelocity -= 0.001f;
            break;
        case FIELDER_VELO_ADJUST_DECEL_3:
        case FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_3:
            fielder->currentVelocity -= 0.002f;
            break;
        case FIELDER_VELO_ADJUST_DECEL_4:
        case FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4:
            fielder->currentVelocity -= 0.003f;
            break;
        case FIELDER_VELO_ADJUST_STOP:
            fielder->currentVelocity = 0.0f;
            break;
        case 10:
            fielder->currentVelocity = 0.07f;
            break;
        case FIELDER_VELO_ADJUST_SUPPORT:
            fielder->currentVelocity = 0.1f;
            break;
        case 12:
            fielder->currentVelocity = 0.03f;
            break;
        case FIELDER_VELO_ADJUST_RUN_OFF_FIELD:
            fielder->currentVelocity = 0.25f;
            break;
        }
    }

afterSwitch:
    if (fielder->fielderVeloAdjustmentCode < FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_1 && fielder->fielderVeloAdjustmentCode >= FIELDER_VELO_ADJUST_DECEL_1) {
        if (fielder->currentVelocity < 0.03f) {
            fielder->currentVelocity = 0.03f;
        }
    }
    if (fielder->currentVelocity <= 0.0f) {
        fielder->currentVelocity = 0.0f;
    }
    fielder->distanceFromAutoLocation -= fielder->currentVelocity;

    dx = fielder->pos.x - fielder->IntendedLocation.x;
    dz = fielder->pos.z - fielder->IntendedLocation.z;
    sqx = dx * dx;
    sqz = dz * dz;
    dist = dolsqrtf2(sqx + sqz);

    if (dist < fielder->currentVelocity) {
        fielder->distanceFromAutoLocation = -1.0f;
    }

    if (!(fielder->currentVelocity <= 0.0f)) {
        if (fielder->distanceFromAutoLocation < 0.0f) {
            fielder->distanceFromAutoLocation = 0.0f;

            fielder->velocityX = fielder->IntendedLocation.x - fielder->pos.x;
            fielder->velocityZ = fielder->IntendedLocation.z - fielder->pos.z;

            collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
            if (collided == 0) {
                if (fielder->fielderVeloAdjustmentCode >= FIELDER_VELO_ADJUST_DECEL_1 && fielder->fielderVeloAdjustmentCode <= FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4) {
                    fielder->IntendedLocation.x = fielder->pos.x;
                    fielder->IntendedLocation.z = fielder->pos.z;
                } else {
                    fielder->pos.x = fielder->IntendedLocation.x;
                    fielder->pos.z = fielder->IntendedLocation.z;
                }
            }

            stopFielderAtCurrentPosition(fielderIndex);
        } else {
            fielder->velocityX = fielder->currentVelocity * (f32)cos(fielder->desiredMovementDirection2);
            fielder->velocityZ = fielder->currentVelocity * (f32)sin(fielder->desiredMovementDirection2);

            collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
            if (collided != 0) {
                stopFielderAtCurrentPosition(fielderIndex);
            } else {
                fielder->pos.x += fielder->velocityX;
                fielder->pos.z += fielder->velocityZ;
                fielder->desiredMovementDirection2 =
                    atan2(fielder->IntendedLocation.z - fielder->pos.z, fielder->IntendedLocation.x - fielder->pos.x);
            }
        }
    }

    if (fielder->currentVelocity == 0.0f && !fielder->always0_notStandingStillInd) {
        fielder->standingStillInd = TRUE;
    }
    fielder->unused_movedThisFrame = TRUE;
}

static inline f32 fielderDistSqToPoint(InMemFielder* fielder, f32 x, f32 z) {
    f32 dx;
    f32 dz;
    f32 dxSq;
    f32 dzSq;
    dx = x - fielder->pos.x;
    dz = z - fielder->pos.z;
    dxSq = dx * dx;
    dzSq = dz * dz;

    return dxSq + dzSq;
}

#ifdef __MWERKS__
#define TRAVEL_FRAMES(value) (int)(value)
#else // The future of the ball can be NaN, which PowerPC converts to the smallest integer.
#define TRAVEL_FRAMES(value) ((value) != (value) ? (int)0x80000000 : (int)(value))
#endif

#define ESTIMATE_FIELDER_TRAVEL(fielder, targetX, targetZ, frames)                        \
    do {                                                                                  \
        f32 dist;                                                                         \
        u32 halfAcc;                                                                      \
        f32 speed;                                                                        \
        if ((targetX) == (fielder)->pos.x && (targetZ) == (fielder)->pos.z) {             \
            (frames) = 1;                                                                 \
        } else {                                                                          \
            dist = dolsqrtf2(fielderDistSqToPoint(fielder, (targetX), (targetZ)));        \
            halfAcc = (u32)(fielder)->maxAccLength_ConstF >> 1;                           \
            if (0.0f == (fielder)->joggingSpeed) {                                        \
                speed = 1.0f;                                                             \
            } else {                                                                      \
                speed = (fielder)->joggingSpeed;                                          \
            }                                                                             \
            (frames) = (int)halfAcc + TRAVEL_FRAMES(dist / speed);                        \
        }                                                                                 \
    } while (0)

static inline int fielderTravelFrames(InMemFielder* fielder, f32 x, f32 z) {
    int frames;

    ESTIMATE_FIELDER_TRAVEL(fielder, x, z, frames);
    return frames;
}

// .text:0x00052560 size:0x17C mapped:0x806915F4
int fRunningTimeToDestination(int fielderIndex, f32 x, f32 z) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int frames;

    ESTIMATE_FIELDER_TRAVEL(fielder, x, z, frames);
    return frames;
}

#undef ESTIMATE_FIELDER_TRAVEL
#undef TRAVEL_FRAMES

// .text:0x000522E0 size:0x280 mapped:0x80691374
void calculateMinDiveDistAndEndingCoords(int fielderIndex, int numFrames, f32 dirX, f32 dirZ,
                                          f32* outX, f32* outZ, f32* outDist) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 totalDist = 0.0f;
    f32 speed = fielder->currentVelocity;
    f32 dirLength;
    f32 normDirX;
    f32 normDirZ;
    s16 diveAngle;
    s16 angleDiff;
    int i;

    if (dirX == 0.0f && dirZ == 0.0f) {
        *outX = fielder->pos.x;
        *outZ = fielder->pos.z;
        *outDist = totalDist;
        return;
    }

    dirLength = dolsqrtf2(dirX * dirX + dirZ * dirZ);

    normDirX = dirX / dirLength;
    normDirZ = dirZ / dirLength;

    diveAngle = calculateAngleFromCoordinates(normDirX, normDirZ);

    if (!(fielder->currentVelocity < 0.05f)) {
        if (fielder->runningAngle >= 0) {
            angleDiff = getDifferenceInAngle(diveAngle, fielder->runningAngle);
            if (angleDiff > 0x2A8) {
                speed = 0.0f;
            }
        }
    }

    for (i = 0; i <= fielder->maxAccLength_ConstF; i++) {
        speed += fielder->runningAccelerationFactor;
        if (speed > fielder->joggingSpeed) {
            totalDist += fielder->joggingSpeed;
            break;
        }
        totalDist += speed;
    }

    numFrames -= i + 1;
    totalDist += fielder->joggingSpeed * (f32)numFrames;

    *outDist = totalDist;
    *outX = fielder->pos.x + normDirX * totalDist;
    *outZ = fielder->pos.z + normDirZ * totalDist;
}

// .text:0x00052084 size:0x25C mapped:0x80691118
f32 fielderPathDistanceToPoint(int fielderIndex, f32 x, f32 z) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;
    f32 dot;
    f32 perpDistSq;

    if (fielder->currentVelocity < 0.01f) {
        f32 sqx;
        f32 sqz;
        x = fielder->pos.x - x;
        z = fielder->pos.z - z;
        sqx = x * x;
        sqz = z * z;
        return dolsqrtf2(sqx + sqz);
    }

    dx = x - fielder->pos.x;
    dz = z - fielder->pos.z;
    dot = fielder->xMovementDir * dx + fielder->zMovementDir * dz;
    perpDistSq = (dx * dx + dz * dz) - dot * dot;

    if (perpDistSq < 0.0f) {
        return 0.0f;
    }
    return dolsqrtf2(perpDistSq);
}

// .text:0x00051DF0 size:0x294 mapped:0x80690E84
int setZoneAwayFromHome(f32 x, f32 z) {
    f32 distFromHome;
    f32 dist;

    if (40.0f + (x - z) > 0.0f &&
        40.0f + (-x - z) > 0.0f) {
        return BALL_ZONE_IF_GRASS;
    }

    distFromHome = dolsqrtf2(SQ(z) + SQ(x));
    if (distFromHome < 38.8f) {
        return BALL_ZONE_IF_DIRT;
    }

    dist = dolsqrtf2(SQ(z - 18.4f) + SQ(x));
    if (dist < 28.0f) {
        return BALL_ZONE_IF_DIRT;
    }
    if (dist < 37.0f) {
        return BALL_ZONE_OF_SHALLOW;
    }
    if (dist < 43.0f) {
        return BALL_ZONE_OF_MID;
    }
    return BALL_ZONE_OF_DEEP;
}

// .text:0x00051798 size:0x658 mapped:0x8069082C
int updateFielderPosition_checkFielderCollision(int fielderIndex, VecXYZ* out) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecSrcDst inVec;
    CollisionStruct collision;
    u32 type;
    f32 magnitude;
    f32 weightedNormalX;
    f32 weightedNormalZ;
    f32 dirX;
    f32 dirZ;
    f32 unitNormalX;
    f32 unitNormalZ;
    f32 angle1;
    f32 angle2;
    f32 diff;
    f32 cosDiff;
    f32 pushRadius;
    f32 collisionDist;
    f32 baseZ;
    f32 baseX;
    f32 offsetX;
    f32 offsetZ;

    if (fielder->currentVelocity == 0.0f) {
        return FIELDER_COLLISION_NONE;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
        u32 ret = adjustPlayerPosOutsideFoulLine(fielderIndex, out);
        if (ret != 0) {
            return ret;
        }
    }

    if (!g_d_GameSettings.minigamesEnabled && fielder->distanceToBases[COVER_LOCATION_HOME] < 70.0f &&
        foul_checkIfFoul(fielder->pos.x, fielder->pos.z) == 0) {
        return FIELDER_COLLISION_NONE;
    }

    if (fielder->movedByAnimInd != 0) {
        return FIELDER_COLLISION_NONE;
    }

    if (foul_checkIfFoul(fielder->pos.x, fielder->pos.z) != 0 ||
#if VERSION >= VERSION_JP // the demos don't look for walls in Toy Field
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH ||
        g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
#else
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
#endif
        inVec.dst.x = fielder->pos.x + fielder->velocityX;
        inVec.src.x = inVec.dst.x;
        inVec.dst.z = fielder->pos.z + fielder->velocityZ;
        inVec.src.z = inVec.dst.z;
        inVec.src.y = -5.0f;
        inVec.dst.y = 10.0f;
        type = checkCollision(&inVec, &collision, 0, 0);
        type &= BALL_COLLISION_KIND_MASK;
        if (type == BALL_COLLISION_TYPE_WALL || type == BALL_COLLISION_TYPE_STRUCTURE ||
#if VERSION >= VERSION_JP // the demos leave out walls that can't be climbed
            type == BALL_COLLISION_TYPE_PIT_WALL || type == BALL_COLLISION_TYPE_PIT ||
            type == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
#else
            type == BALL_COLLISION_TYPE_PIT_WALL || type == BALL_COLLISION_TYPE_PIT) {
#endif
            return FIELDER_COLLISION_BLOCKED;
        }

        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH && (u8)sD_IsBlockedByThwomp(fielderIndex)) {
            memcpy(out, fielder, sizeof(VecXYZ));
            return DEMO_VALUE(FIELDER_COLLISION_PUSHED, FIELDER_COLLISION_BLOCKED);
        }
    }

    dirX = fielder->velocityX / fielder->currentVelocity;
    dirZ = fielder->velocityZ / fielder->currentVelocity;
    inVec.src.x = fielder->pos.x;
    inVec.src.y = -0.5f;
    inVec.src.z = fielder->pos.z;
    inVec.dst.x = fielder->pos.x + dirX;
    inVec.dst.y = -0.5f;
    inVec.dst.z = fielder->pos.z + dirZ;
    type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
    if (type != BALL_COLLISION_TYPE_WALL && type != BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
        return FIELDER_COLLISION_NONE;
    }

    magnitude = dolsqrtf2(SQ(collision.normal.x) + SQ(collision.normal.z));
    unitNormalX = collision.normal.x / magnitude;
    unitNormalZ = collision.normal.z / magnitude;
    weightedNormalX = unitNormalX * fielderCollisionRadius_ByWeight[fielder->Weight];
    weightedNormalZ = unitNormalZ * fielderCollisionRadius_ByWeight[fielder->Weight];
    angle1 = game_atan2(-weightedNormalX, -weightedNormalZ);
    angle2 = game_atan2(dirX, dirZ);
    diff = radianAngleReduction(angle1 - angle2);
    cosDiff = (f32)cos(diff);
    pushRadius = fielderCollisionRadius_ByWeight[fielder->Weight] / cosDiff;
    if (fielder->catchAnimKind == CATCH_ANIM_KIND_DIVE) {
        pushRadius = (f32)characterHeightsCm[fielder->CharID];
    }

    collisionDist = dolsqrtf2(SQ(fielder->pos.x - collision.position.x) + SQ(fielder->pos.z - collision.position.z));
    if (collisionDist < pushRadius) {
        baseX = fielder->pos.x + fielder->velocityX;
        baseZ = fielder->pos.z + fielder->velocityZ;
        offsetX = 3.0f * unitNormalX;
        offsetZ = 3.0f * unitNormalZ;
        inVec.dst.x = baseX;
        inVec.dst.z = baseZ;
        inVec.src.x = baseX + offsetX;
        inVec.src.z = baseZ + offsetZ;
        inVec.dst.x -= offsetX;
        inVec.dst.z -= offsetZ;
        type = checkCollision(&inVec, &collision, 1, 0);
        if (type != BALL_COLLISION_TYPE_NONE) {
            out->x = weightedNormalX * fielderCollisionRadius_ByWeight[fielder->Weight] + collision.position.x;
            out->z = weightedNormalZ * fielderCollisionRadius_ByWeight[fielder->Weight] + collision.position.z;
            return FIELDER_COLLISION_PUSHED;
        }

        return FIELDER_COLLISION_BLOCKED;
    }

    return FIELDER_COLLISION_NONE;
}

// .text:0x0005164C size:0x14C mapped:0x806906E0
int adjustPlayerPosOutsideFoulLine(int fielderIndex, VecXYZ* out) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 x = fielder->pos.x + fielder->velocityX;
    f32 z = fielder->pos.z + fielder->velocityZ;
    f32 moundZ;
    f32 negX;
    f32 d;
    f32 half;
    int result = 0;

    if (x > 0.0f) {
        if (x > z) {
            half = 0.5f * (x - z);
            x = z + half;
            z = x;
            result = FIELDER_COLLISION_PUSHED;
        }
    } else {
        d = -x;
        if (d > z) {
            half = 0.5f * (d - z);
            z += half;
            x = -z;
            result = FIELDER_COLLISION_PUSHED;
        }
    }

    moundZ = base_MoundCoordinates[COVER_LOCATION_SECOND].z;
    d = z - moundZ;
    if (!(d > x)) {
        negX = -x;
        if (!(d > negX)) {
            if (x > 0.0f) {
                d = moundZ - z;
                half = 0.5f * (x - d);
                x = d + half;
                z = -x + moundZ;
                result = FIELDER_COLLISION_PUSHED;
            } else {
                d = moundZ - z;
                half = 0.5f * (negX - d);
                x = -d - half;
                z = x + moundZ;
                result = FIELDER_COLLISION_PUSHED;
            }
        }
    }

    if (z <= base_MoundCoordinates[COVER_LOCATION_SECOND].x) {
        return FIELDER_COLLISION_BLOCKED;
    }

    out->x = x;
    out->z = z;
    return result;
}

// .text:0x00051220 size:0x42C mapped:0x806902B4
void updateSprintPointers(void) {
    InMemFielder* fielder;

    if (g_FieldingLogic.dashPtr->sprintingState != DASH_STATE_NONE) {
        SATURATING_INCREMENT(g_FieldingLogic.dashPtr->framesSinceLastDashInput);

        SATURATING_INCREMENT(g_FieldingLogic.dashPtr->sprintLengthInFrames);

        g_FieldingLogic.dashPtr->sprintLengthInFramesStored++;

        if (g_FieldingLogic.dashPtr->sprintingState == DASH_STATE_SLOWDOWN_STILL || g_FieldingLogic.dashPtr->sprintingState == DASH_STATE_SLOWDOWN_MOVING) {
            g_FieldingLogic.dashPtr->postSprintSlowdownTimer--;

            if (g_FieldingLogic.dashPtr->postSprintSlowdownTimer == 0) {
                g_FieldingLogic.dashPtr->sprintingState = DASH_STATE_NONE;
                g_FieldingLogic.dashPtr->framesSinceLastDashInput = -1;
                g_FieldingLogic.dashPtr->sprintLengthInFrames = -1;
                g_FieldingLogic.dashPtr->dashingFielderIndex = -1;
                g_FieldingLogic.dashPtr->sprintSpeedMultiplier = 1.0f;
            } else {
                g_FieldingLogic.dashPtr->sprintSpeedMultiplier =
                    (g_FieldingLogic.dashPtr->sprintSpeedMultiplier - 1.0f) *
                    (1.0f - 1.0f / (f32) g_FieldingLogic.dashPtr->postSprintSlowdownTimer);
                g_FieldingLogic.dashPtr->sprintSpeedMultiplier += 1.0f;
            }

            return;
        }

        if (g_FieldingLogic.dashPtr->framesSinceLastDashInput == 1) {
            g_FieldingLogic.dashPtr->numberOfDashInputs++;
            g_FieldingLogic.dashPtr->chargeLevel += sprintChargeAndTimers[VIDEO_RATE][0];

            if (g_FieldingLogic.dashPtr->chargeLevel >= sprintChargeAndTimers[VIDEO_RATE][1]) {
                g_FieldingLogic.dashPtr->chargeLevel = sprintChargeAndTimers[VIDEO_RATE][1];
                g_FieldingLogic.dashPtr->sprintingState = DASH_STATE_SPRINTING;

                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE ||
                    g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING ||
                    g_Practice.practiceLevel == FIELDING_PRACTICE_LEVEL_SPRINT) {
                    g_Practice.fieldingSprintMaxed = TRUE;
                }
            }
        } else if (g_FieldingLogic.dashPtr->framesSinceLastDashInput >= sprintChargeAndTimers[VIDEO_RATE][2]) {
            fielder = &g_Fielders[g_FieldingLogic.dashPtr->dashingFielderIndex];

            if (fielder->movementAngle == -1) {
                g_FieldingLogic.dashPtr->sprintingState = DASH_STATE_SLOWDOWN_STILL;
                g_FieldingLogic.dashPtr->postSprintSlowdownTimer = sprintChargeAndTimers[VIDEO_RATE][4];
                g_FieldingLogic.dashPtr->dirX = fielder->xMovementDir;
                g_FieldingLogic.dashPtr->dirZ = fielder->zMovementDir;
            } else {
                g_FieldingLogic.dashPtr->sprintingState = DASH_STATE_SLOWDOWN_MOVING;
                g_FieldingLogic.dashPtr->postSprintSlowdownTimer = sprintChargeAndTimers[VIDEO_RATE][5];
            }

            return;
        }

        {
            f32 ratio = (f32) g_FieldingLogic.dashPtr->chargeLevel / (f32) sprintChargeAndTimers[VIDEO_RATE][1];
            g_FieldingLogic.dashPtr->sprintSpeedMultiplier = ratio * sprintMaxSpeedBonus + 1.0f;
        }

        return;
    }

    if (g_FieldingLogic.dashPtr->framesSinceLastDashInput < 0) {
        return;
    }

    if (g_FieldingLogic.dashPtr->sprintLengthInFrames < 0) {
        g_FieldingLogic.dashPtr->sprintLengthInFrames = 0;
        g_FieldingLogic.dashPtr->chargeLevel = 0;
        g_FieldingLogic.dashPtr->dashingFielderIndex = -1;
        g_FieldingLogic.dashPtr->numberOfDashInputs = 0;
    }

    SATURATING_INCREMENT(g_FieldingLogic.dashPtr->framesSinceLastDashInput);

    SATURATING_INCREMENT(g_FieldingLogic.dashPtr->sprintLengthInFrames);

    if (g_FieldingLogic.dashPtr->framesSinceLastDashInput >= sprintChargeAndTimers[VIDEO_RATE][2]) {
        g_FieldingLogic.dashPtr->framesSinceLastDashInput = -1;
        g_FieldingLogic.dashPtr->sprintLengthInFrames = -1;
        g_FieldingLogic.dashPtr->dashingFielderIndex = -1;
    } else {
        if (g_FieldingLogic.dashPtr->framesSinceLastDashInput == 1) {
            g_FieldingLogic.dashPtr->numberOfDashInputs++;
        }

        if (g_FieldingLogic.dashPtr->numberOfDashInputs < sprintChargeAndTimers[VIDEO_RATE][3]) {
            return;
        }

        if (g_d_GameSettings.minigamesEnabled) {
            g_FieldingLogic.dashPtr->dashingFielderIndex = g_Minigame.minigameRelatedIndex;
        } else {
            g_FieldingLogic.dashPtr->dashingFielderIndex = g_FieldingLogic.selectedFielder;
        }

        g_FieldingLogic.dashPtr->sprintLengthInFramesStored = 0;
        g_FieldingLogic.dashPtr->sprintingState = DASH_STATE_CHARGING;
        g_FieldingLogic.dashPtr->sprintSpeedMultiplier = 1.0f;
        g_FieldingLogic.dashPtr->framesSinceLastDashInput = -1;
        g_FieldingLogic.dashPtr->chargeLevel = sprintChargeAndTimers[VIDEO_RATE][0];
    }
}

/* ============================================================================
 * Catch strategy and drop-spot timing
 * Where and when a fielder can reach the ball: wall bounces, frames to the drop spot, catcher
 * strategy.
 * ============================================================================ */

// .text:0x00050DD8 size:0x448 mapped:0x8068FE6C
int fielderMovement_updateWallBounceApproach(int fielderIndex, f32* outX, f32* outZ, int flag) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;
    f32 sqx;
    f32 sqz;
    f32 dist;
    f32 tempX;
    f32 tempZ;

    if (g_d_GameSettings.minigamesEnabled) {
        return 0;
    }

    if ((u32)fielderIndex <= FIELDING_POSITION_FIRST_BASE || fielderIndex == FIELDING_POSITION_THIRD_BASE) {
        return 0;
    }

#if VERSION >= VERSION_US
    if (g_Ball.hitStadiumObjectInd) {
        fielder->framesSinceWallReboundChosen = 0;
        return 0;
    }

#endif
    if (flag == 0) {
        fielder->xPos5mAwayFromBallsCollisionSpotOnWall = *outX;
        fielder->zPos5mAwayFromBallsCollisionSpotOnWall = *outZ;

        dx = fielder->pos.x - fielder->xPos5mAwayFromBallsCollisionSpotOnWall;
        dz = fielder->pos.z - fielder->zPos5mAwayFromBallsCollisionSpotOnWall;
        sqx = dx * dx;
        sqz = dz * dz;
        dist = dolsqrtf2(sqx + sqz);

        if (dist < fielderActionConstants[VIDEO_RATE][31]) {
            return 0;
        }

        if (fielderMovement_findWallBounceInterceptSpot(fielderIndex, &tempX, &tempZ)) {
            *outX = tempX;
            *outZ = tempZ;
        }

        fielder->framesSinceWallReboundChosen = 1;
        fielder->wallReboundBlendFrames = 30;
    } else if (!fielder->wallReboundApproachStarted) {
        if (fielder->framesSinceWallReboundChosen > wallBounceAIConsts_ByAILevel[VIDEO_RATE][2][fielder->AILevel3Weak0Powerful]) {
            fielder->wallReboundApproachStarted = 1;
        } else {
            dx = fielder->ballTrackingTargetX - fielder->pos.x;
            dz = fielder->ballTrackingTargetZ - fielder->pos.z;
            sqx = dx * dx;
            sqz = dz * dz;
            dist = dolsqrtf2(sqx + sqz);

            if (dist < fielderActionConstants[VIDEO_RATE][32]) {
                fielder->wallReboundApproachStarted = 1;
            }
        }

        *outX = fielder->ballTrackingTargetX;
        *outZ = fielder->ballTrackingTargetZ;
    } else {
        tempX = fielder->xPos5mAwayFromBallsCollisionSpotOnWall - fielder->ballTrackingTargetX;
        tempZ = fielder->zPos5mAwayFromBallsCollisionSpotOnWall - fielder->ballTrackingTargetZ;
        fielder->wallReboundBlendFrames--;

        if (fielder->wallReboundBlendFrames <= 0) {
            *outX = fielder->xPos5mAwayFromBallsCollisionSpotOnWall;
            *outZ = fielder->zPos5mAwayFromBallsCollisionSpotOnWall;
            fielder->framesSinceWallReboundChosen = 0;
        } else {
            f32 t = 1.0f / (f32)fielder->wallReboundBlendFrames;
            tempX *= t;
            tempZ *= t;
            *outX = fielder->ballTrackingTargetX + tempX;
            *outZ = fielder->ballTrackingTargetZ + tempZ;
        }
    }

    return 1;
}

// .text:0x00050C20 size:0x1B8 mapped:0x8068FCB4
void fielderMovement_adjustPlaceToStandForBallBouncingOffWall(int fielderIndex, f32* outX, f32* outZ) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int angle;
    f32 xOverD;
    f32 zOverD;

    angle = calculateAngleFromCoordinates(fielder->xPos5mAwayFromBallsCollisionSpotOnWall - fielder->pos.x,
                                          fielder->zPos5mAwayFromBallsCollisionSpotOnWall - fielder->pos.z);

    if (fielderIndex == FIELDING_POSITION_CENTER_FIELD) {
        if (angle > ANGLE4K(45) && angle < ANGLE4K(135)) {
            *outX = fielder->pos.x;
            *outZ = fielder->zPos5mAwayFromBallsCollisionSpotOnWall;
        } else {
            *outX = fielder->xPos5mAwayFromBallsCollisionSpotOnWall;
            *outZ = fielder->pos.z;
        }
        fielder->framesSinceWallReboundChosen = wallReboundStartFrames_ByAILevel[fielder->AILevel3Weak0Powerful][VIDEO_RATE];
    } else if (fielderIndex == FIELDING_POSITION_RIGHT_FIELD) {
        if (angle > 0x100 && angle < ANGLE4K(135)) {
            xOverD = fielder->pos.x / fielder->distanceFromHomePlate;
            zOverD = fielder->pos.z / fielder->distanceFromHomePlate;
            *outX = xOverD * (10.0f + fielder->distanceFromHomePlate);
            *outZ = zOverD * (10.0f + fielder->distanceFromHomePlate);
        } else {
            *outX = fielder->xPos5mAwayFromBallsCollisionSpotOnWall;
            *outZ = fielder->pos.z;
        }
        fielder->framesSinceWallReboundChosen = wallReboundStartFrames_ByAILevel[fielder->AILevel3Weak0Powerful][VIDEO_RATE];
    } else {
        if (angle > ANGLE4K(45) && angle < 0x700) {
            xOverD = fielder->pos.x / fielder->distanceFromHomePlate;
            zOverD = fielder->pos.z / fielder->distanceFromHomePlate;
            *outX = xOverD * (10.0f + fielder->distanceFromHomePlate);
            *outZ = zOverD * (10.0f + fielder->distanceFromHomePlate);
        } else {
            *outX = fielder->xPos5mAwayFromBallsCollisionSpotOnWall;
            *outZ = fielder->pos.z;
        }
        fielder->framesSinceWallReboundChosen = wallReboundStartFrames_ByAILevel[fielder->AILevel3Weak0Powerful][VIDEO_RATE];
    }
}

// .text:0x00050898 size:0x388 mapped:0x8068F92C
int fielderMovement_findWallBounceInterceptSpot(int fielderIndex, f32* outX, f32* outZ) {
    // Kept goto: adding the toy-field test to the center-field condition compares the mode twice.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int frame;
    int angle;
    int i;

    frame = (fielder->framesToGetToBallLandingSpot - g_Ball.framesSinceHit) + 1;
    angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                          g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);

    if (getDifferenceInAngle(angle, fielder->playerAngleFromHome) < specialFielderActionConstants[VIDEO_RATE].wallBounceMinAngleDiff) {
        return 0;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        goto scanFutureCoords;
    }

    if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
        if ((fielderIndex == FIELDING_POSITION_SECOND_BASE && angle > fielder->playerAngleFromHome) ||
            (fielderIndex == FIELDING_POSITION_SHORTSTOP && angle < fielder->playerAngleFromHome)) {
            *outX = fielder->xPos5mAwayFromBallsCollisionSpotOnWall;
            *outZ = fielder->pos.z;
            return 1;
        }

        i = frame + wallBounceAIConsts_ByAILevel[VIDEO_RATE][0][fielder->AILevel3Weak0Powerful];
        *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x;
        *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z;
    } else if (fielderIndex == FIELDING_POSITION_CENTER_FIELD) {
    scanFutureCoords:
        for (i = 60; i < 240; i += 5) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z > fielder->pos.z) {
                break;
            }
        }

        if (i >= 240) {
            return 0;
        }

        *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x;
        *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z;
    } else if ((fielderIndex == FIELDING_POSITION_LEFT_FIELD && fielder->playerAngleFromHome > angle) ||
        (fielderIndex == FIELDING_POSITION_RIGHT_FIELD && fielder->playerAngleFromHome < angle)) {
        for (i = 60; i < 240; i += 5) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].dist > fielder->distanceFromHomePlate) {
                break;
            }
        }

        if (i >= 240) {
            return 0;
        }

        *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x;
        *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z;
    } else {
        i = frame + wallBounceAIConsts_ByAILevel[VIDEO_RATE][1][fielder->AILevel3Weak0Powerful];
        *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x;
        *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z;
    }
    return 1;
}

// .text:0x0004FB34 size:0xD64 mapped:0x8068EBC8
void setFielderCatchStrategy_calcFramesToGetToDropSpot(int fielderIndex) {
#ifndef __MWERKS__
    static int leftoverFramesNeeded;
    union {
        f32 value;
        u32 bits;
    } x;
#endif
    int lastFramesNeeded = 9999;
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int startFrame;
    int framesNeeded;
    int offset;
    int remaining;
    int bestOffset;
    int frame;
    int bestFrame = 0;
    BOOL found = FALSE;
    BOOL closeEnough = FALSE;
    int resultCode = CATCH_STRATEGY_NONE;
    int step = 5;
    f32 bestHeight = 99.0f;
    f32 threshold = 4.5f;
    int delayFrames;

    if (g_d_GameSettings.minigamesEnabled) {
        step = 3;
        delayFrames = fielderReactionFrameOffsets[VIDEO_RATE];
    } else {
        if (fielder->AILevel3Weak0Powerful == 0) {
            step = 2;
        }
        if (fielder->AILevel3Weak0Powerful == 1) {
            step = 3;
        }
        if (fielder->AILevel3Weak0Powerful == 3) {
            step = (g_Ball.StaticRandomInt1 % 3) + 6;
        }
        if (fielder->AILevel3Weak0Powerful == 4) {
            step = (g_Ball.StaticRandomInt1 % 4) + 8;
        }

        delayFrames = fielderReactionFrameOffsets[VIDEO_RATE];

        if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
            threshold = fielder->hitbox[3] - 0.1f;
        }
    }

#ifndef __MWERKS__
    // BUG: when the ball stays too high to catch for the whole search, framesNeeded has no value below. On the
    // console it is the low half of the double that the caller gave atan2 for this fielder, his x. If x is 0
    // there was no such call, and it is the value of the fielder before him.
    x.value = fielder->pos.x;
    framesNeeded = x.value != 0.0f ? (int)(x.bits << 29) : leftoverFramesNeeded;
#endif

    startFrame = fielder->lockoutDuration - g_Ball.framesSinceHit;
    if (startFrame < 1) {
        startFrame = 1;
    }

    for (frame = startFrame; frame < 360;) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > threshold) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 20.0f) {
                frame += 10;
            } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 10.0f) {
                frame += 6;
            } else {
                frame += 3;
            }
            continue;
        }

        framesNeeded = startFrame + fRunningTimeToDestination(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);

        if (framesNeeded < frame - delayFrames) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < fielder->hitbox[3]) {
                resultCode = CATCH_STRATEGY_IN_REACH;
                break;
            }

            if (found && bestHeight < g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y) {
                frame = bestFrame;
                resultCode = CATCH_STRATEGY_ABOVE_REACH;
                break;
            }
            bestHeight = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y;
            bestFrame = frame;
            found = TRUE;
        } else {
            if (framesNeeded < frame + 30) {
                if (fielderIndex >= FIELDING_POSITION_FIRST_BASE && fielderIndex <= FIELDING_POSITION_SHORTSTOP &&
                    g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist > 5.0f + fielder->distanceFromHomePlate) {
                    if (framesNeeded < frame + 10) {
                        closeEnough = TRUE;
                    }
                } else {
                    closeEnough = TRUE;
                }
            }

            if (found) {
                frame = bestFrame;
                resultCode = CATCH_STRATEGY_ABOVE_REACH;
                break;
            }
        }

        if (framesNeeded > lastFramesNeeded && !found) {
            if (fielder->AILevel3Weak0Powerful <= 1 &&
                fielderIndex >= FIELDING_POSITION_LEFT_FIELD && lastFramesNeeded + 15 > frame) {
                remaining = lastFramesNeeded - frame;
                bestOffset = 0;

                for (offset = 5; offset < 75; offset += 5) {
                    framesNeeded = startFrame +
                                   fRunningTimeToDestination(
                                       fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame + offset].pos.x,
                                       g_Ball.physicsSubstruct.futureCoordsAndDist[frame + offset].pos.z);
                    if (framesNeeded < frame + offset) {
                        bestOffset = offset;
                        break;
                    }
                }

                bestOffset += 10;

                for (offset = 5; offset < 30; offset += 5) {
                    framesNeeded = startFrame +
                                   fRunningTimeToDestination(
                                       fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame + offset].pos.x,
                                       g_Ball.physicsSubstruct.futureCoordsAndDist[frame + offset].pos.z);
                    if (remaining <= framesNeeded - (frame + offset)) {
                        break;
                    }
                    bestOffset = offset;
                    remaining = framesNeeded - (frame + offset);
                }

                frame += bestOffset;
            }
            resultCode = CATCH_STRATEGY_AFTER_LANDING;
            break;
        }

        lastFramesNeeded = framesNeeded;
        frame += step;
    }

    if (frame >= 360) {
        frame = 359;
    }

    fielder->framesToGetToBallLandingSpot = frame;

    if (resultCode == CATCH_STRATEGY_ABOVE_REACH && g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < 2.0f) {
        resultCode = CATCH_STRATEGY_IN_REACH;
    }

    if (resultCode == CATCH_STRATEGY_AFTER_LANDING && !closeEnough) {
        resultCode = CATCH_STRATEGY_TOO_FAR;
    }

    fielder->catchStrategy = resultCode;
    fielder->cantCatchFlyBallInd = FALSE;
    if (resultCode != CATCH_STRATEGY_IN_REACH && resultCode != CATCH_STRATEGY_ABOVE_REACH) {
        fielder->cantCatchFlyBallInd = TRUE;
    }

    {
        f32 ddx = g_Ball.landingSpotLocation.x - g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
        f32 ddz = g_Ball.landingSpotLocation.z - g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        f32 ddxSq = ddx * ddx;
        f32 ddzSq = ddz * ddz;
        f32 landingDist = dolsqrtf2(ddxSq + ddzSq);

        if (landingDist < 4.0f && resultCode == CATCH_STRATEGY_IN_REACH) {
            fielder->nonCatchFlyBallStratInd = FALSE;
        } else if (landingDist < 5.0f && resultCode == CATCH_STRATEGY_IN_REACH && fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
            fielder->nonCatchFlyBallStratInd = FALSE;
        } else {
            fielder->nonCatchFlyBallStratInd = TRUE;
        }
    }

    if (fielderIndex <= FIELDING_POSITION_SHORTSTOP && (fielder->catchStrategy == CATCH_STRATEGY_IN_REACH || fielder->catchStrategy == CATCH_STRATEGY_ABOVE_REACH)) {
        int zone = (u8)setZoneAwayFromHome(g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                      g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);

        if (fielder->catchStrategy == CATCH_STRATEGY_ABOVE_REACH) {
            if (zone >= BALL_ZONE_OF_SHALLOW) {
                fielder->catchStrategy = CATCH_STRATEGY_TOO_FAR;
            }
        } else if (zone >= BALL_ZONE_OF_DEEP) {
            fielder->catchStrategy = CATCH_STRATEGY_TOO_FAR;
        }
    }

    if (g_Ball.howFoulTheBallWillBe != HOW_FOUL_BALL_NOT_FOUL && g_Ball.maxYOfHit >= 15.0f &&
        fielder->nonCatchFlyBallStratInd) {
        fielder->framesToGetToBallLandingSpot = g_Ball.framesUntilBallHitsGround - 3;
        fielder->catchStrategy = CATCH_STRATEGY_AFTER_LANDING;
        fielder->cantCatchFlyBallInd = TRUE;
        fielder->nonCatchFlyBallStratInd = FALSE;
    }

    if (!g_d_GameSettings.minigamesEnabled) {
        if (!fielder->nonCatchFlyBallStratInd) {
            if (framesNeeded + 15 < fielder->framesToGetToBallLandingSpot) {
                g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators |= (1 << fielderIndex);
            }
        } else if (fielderIndex <= FIELDING_POSITION_SHORTSTOP && resultCode == CATCH_STRATEGY_IN_REACH) {
            int landingFrame = fielder->framesToGetToBallLandingSpot;
            int angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.futureCoordsAndDist[landingFrame].pos.x,
                                                      g_Ball.physicsSubstruct.futureCoordsAndDist[landingFrame].pos.z);

            if (getDifferenceInAngle(angle, fielder->playerAngleFromHome) < 0x80) {
                int catchFrame = fielder->framesToGetToBallLandingSpot;
                f32 lx = g_Ball.physicsSubstruct.futureCoordsAndDist[catchFrame].pos.x;
                f32 lz = g_Ball.physicsSubstruct.futureCoordsAndDist[catchFrame].pos.z;
                int arrival = 20 + fielder->framesToGetToBallLandingSpot +
                              estimatedThrowFramesBetweenTwoPoints(lx, lz, base_MoundCoordinates[COVER_LOCATION_FIRST].x,
                                                                   base_MoundCoordinates[COVER_LOCATION_FIRST].z);

                if (g_RunningLogic.batterFramesToFirst - 20 > arrival) {
                    g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators |= (1 << fielderIndex);
                }
            }
        }
    }
#ifndef __MWERKS__
    leftoverFramesNeeded = framesNeeded;
#endif
}

// .text:0x0004F504 size:0x630 mapped:0x8068E598
void setCatcherCatchStrategy_distToLandingSpot(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32* y;
    f32* z;
    f32* x;
    int frame;
    int startFrame;
    int framesNeeded;
    int lastFramesNeeded = 9999;
    int bestFrame = 0;
    BOOL found = FALSE;
    f32 bestHeight = 99.0f;
    BOOL closeEnough = FALSE;
    int resultCode = CATCH_STRATEGY_NONE;

    startFrame = fielder->lockoutDuration - g_Ball.framesSinceHit;
    if (startFrame < 1) {
        startFrame = 1;
    }

    for (frame = startFrame; frame < 360;) {
        y = &g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y;
        if (*y > 4.5f) {
            frame += 3;
            continue;
        }

        x = &g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
        z = &g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        framesNeeded = startFrame + fRunningTimeToDestination(fielderIndex, *x, *z) - 5;

        if (framesNeeded < frame) {
            if (*y < 2.0f) {
                resultCode = CATCH_STRATEGY_IN_REACH;
                break;
            }

            if (found && bestHeight < *y) {
                frame = bestFrame;
                resultCode = CATCH_STRATEGY_ABOVE_REACH;
                break;
            } else {
                bestHeight = *y;
                bestFrame = frame;
                found = TRUE;
            }
        } else {
            if (framesNeeded < frame + 30) {
                closeEnough = TRUE;
            }

            if (found) {
                frame = bestFrame;
                resultCode = CATCH_STRATEGY_ABOVE_REACH;
                break;
            }
        }

        if (framesNeeded > lastFramesNeeded && !found && dolsqrtf2(*x * *x + *z * *z) > 10.0f) {
            resultCode = CATCH_STRATEGY_AFTER_LANDING;
            break;
        }

        lastFramesNeeded = framesNeeded;
        frame++;
    }

    if (frame >= 360) {
        frame = 359;
    }

    fielder->framesToGetToBallLandingSpot = frame;

    if (resultCode == CATCH_STRATEGY_ABOVE_REACH) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < 2.0f) {
            resultCode = CATCH_STRATEGY_IN_REACH;
        }
    }

    if (resultCode == CATCH_STRATEGY_AFTER_LANDING && !closeEnough) {
        resultCode = CATCH_STRATEGY_TOO_FAR;
    }

    fielder->catchStrategy = resultCode;
    fielder->cantCatchFlyBallInd = FALSE;
    if (resultCode != CATCH_STRATEGY_IN_REACH && resultCode != CATCH_STRATEGY_ABOVE_REACH) {
        fielder->cantCatchFlyBallInd = TRUE;
    }

    {
        f32 ddx = g_Ball.landingSpotLocation.x - g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
        f32 ddz = g_Ball.landingSpotLocation.z - g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        f32 ddxSq = ddx * ddx;
        f32 ddzSq = ddz * ddz;
        f32 landingDist = dolsqrtf2(ddxSq + ddzSq);

        if (landingDist < 3.0f && resultCode == CATCH_STRATEGY_IN_REACH) {
            fielder->nonCatchFlyBallStratInd = FALSE;
        } else {
            fielder->nonCatchFlyBallStratInd = TRUE;
        }
    }

    if (!fielder->nonCatchFlyBallStratInd) {
        if (framesNeeded + 30 < fielder->framesToGetToBallLandingSpot) {
            g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators |= (1 << fielderIndex);
        }
    } else if (resultCode == CATCH_STRATEGY_IN_REACH) {
        int landingFrame = fielder->framesToGetToBallLandingSpot;
        f32 lx = g_Ball.physicsSubstruct.futureCoordsAndDist[landingFrame].pos.x;
        f32 lz = g_Ball.physicsSubstruct.futureCoordsAndDist[landingFrame].pos.z;

        if (g_RunningLogic.batterFramesToFirst + 30 >
            fielder->framesToGetToBallLandingSpot + 60 +
                estimatedThrowFramesBetweenTwoPoints(lx, lz, base_MoundCoordinates[COVER_LOCATION_FIRST].x,
                                                     base_MoundCoordinates[COVER_LOCATION_FIRST].z)) {
            g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators |= (1 << fielderIndex);
        }
    }
}

/* ============================================================================
 * Ball holder, loose balls and bobbles
 * Who has / is about to get the ball (AI side), loose-ball assignment and bobble direction.
 * ============================================================================ */

// .text:0x0004EFC8 size:0x53C mapped:0x8068E05C
void calcKnockoutCatchStrategy(s32 fielderIndex, BOOL flag) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int frame;
    int startFrame;
    int framesNeeded;
    int bestFrame = 0;
    BOOL found = FALSE;
    BOOL closeEnough = FALSE;
    int resultCode = CATCH_STRATEGY_NONE;
    f32 bestHeight = 99.0f;

    startFrame = fielder->lockoutDuration - g_Ball.framesSinceHit;
    if (startFrame < 1) {
        startFrame = 1;
    }

    for (frame = startFrame; frame < 360;) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 4.5f) {
            frame += 3;
            continue;
        }

        framesNeeded = startFrame +
                       fielderTravelFrames(fielder, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                           g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) -
                       5;

        if (framesNeeded < frame) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < 2.0f) {
                resultCode = CATCH_STRATEGY_IN_REACH;
                break;
            }

            if (found && bestHeight < g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y) {
                frame = bestFrame;
                resultCode = CATCH_STRATEGY_ABOVE_REACH;
                break;
            } else {
                bestHeight = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y;
                bestFrame = frame;
                found = TRUE;
            }
        } else {
            if (framesNeeded < frame + 30) {
                closeEnough = TRUE;
            }

            if (found) {
                if (flag == 0) {
                    resultCode = CATCH_STRATEGY_ABOVE_REACH;
                    frame = g_Ball.framesUntilBallHitsGround;
                    break;
                }
                frame = bestFrame;
                resultCode = CATCH_STRATEGY_ABOVE_REACH;
                break;
            }
        }

        frame++;
    }

    if (frame >= 360) {
        frame = 359;
    }

    fielder->framesToGetToBallLandingSpot = frame + g_Ball.framesSinceHit;

    if (resultCode == CATCH_STRATEGY_ABOVE_REACH) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < 2.0f) {
            resultCode = CATCH_STRATEGY_IN_REACH;
        }
    }

    if (resultCode == CATCH_STRATEGY_AFTER_LANDING && !closeEnough) {
        resultCode = CATCH_STRATEGY_TOO_FAR;
    }

    fielder->catchStrategy = resultCode;
    fielder->cantCatchFlyBallInd = FALSE;
    if (resultCode != CATCH_STRATEGY_IN_REACH && resultCode != CATCH_STRATEGY_ABOVE_REACH) {
        fielder->cantCatchFlyBallInd = TRUE;
    }

    {
        f32 lx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
        f32 lz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        f32 ddx = g_Ball.landingSpotLocation.x - lx;
        f32 ddz = g_Ball.landingSpotLocation.z - lz;
        f32 ddxSq = ddx * ddx;
        f32 ddzSq = ddz * ddz;
        f32 landingDist = dolsqrtf2(ddxSq + ddzSq);

        if (landingDist < 3.0f && resultCode == CATCH_STRATEGY_IN_REACH) {
            fielder->nonCatchFlyBallStratInd = FALSE;
        } else {
            fielder->nonCatchFlyBallStratInd = TRUE;
        }
    }

    if (!fielder->nonCatchFlyBallStratInd) {
        if (framesNeeded + 30 < fielder->framesToGetToBallLandingSpot) {
            g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators |= (1 << fielderIndex);
        }
    } else if (resultCode == CATCH_STRATEGY_IN_REACH) {
        int landingFrame = fielder->framesToGetToBallLandingSpot;
        f32 lx = g_Ball.physicsSubstruct.futureCoordsAndDist[landingFrame].pos.x;
        f32 lz = g_Ball.physicsSubstruct.futureCoordsAndDist[landingFrame].pos.z;
        int arrival = fielder->framesToGetToBallLandingSpot + 60 +
                      estimatedThrowFramesBetweenTwoPoints(lx, lz, base_MoundCoordinates[COVER_LOCATION_FIRST].x,
                                                          base_MoundCoordinates[COVER_LOCATION_FIRST].z);

        if (g_RunningLogic.batterFramesToFirst + 30 > arrival) {
            g_FieldingLogic.fieldersWhoCanCatchBall_bitIndicators |= (1 << fielderIndex);
        }
    }
}

static inline BOOL anyBallChaserUnsettled(void) {
    int i;
    BOOL problemFound = FALSE;
    InMemFielder* fielder;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
            fielder = &g_Fielders[i];
            if (fielder->catchStrategy == CATCH_STRATEGY_NONE) {
                problemFound = TRUE;
                break;
            }
            if (fielder->nonCatchFlyBallStratInd == 0) {
                problemFound = TRUE;
                break;
            }
            if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_LANDING_SPOT || fielder->ballTrackingTarget == BALL_TRACKING_TARGET_WALL_HIT_SPOT) {
                problemFound = TRUE;
                break;
            }
        }
    }
    return problemFound;
}

// .text:0x0004EBC4 size:0x404 mapped:0x8068DC58
void aISetFielderWithBallIndex(void) {
    s16 frames;
    int lastFrames;
    int bestFielderIndex = -1;
    s16 bestScore = 9999;
    s16 secondScore = 9999;
    BOOL skipOutfielders = FALSE;
    InMemFielder* fielder;
    s16 numFramesToGetToAutoLocation;
    u8 catchStrategy;
    int i;

    if (g_FieldingLogic.locationThrownTo >= 0) {
        g_Ball.fielderAboutToGetBall_hasBall = -1;
        return;
    }

    if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        return;
    }

    frames = g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames;
    if (frames > 0 && frames < 25) {
        return;
    }

    lastFrames = -1;
    if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.maxYOfHit <= 3.0f) {
        skipOutfielders = TRUE;
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_FieldingLogic.fielderAutoMovementCode[i] != FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
            continue;
        }

        fielder = &g_Fielders[i];
        numFramesToGetToAutoLocation = fielder->numFramesToGetToAutoLocation;
        if (numFramesToGetToAutoLocation == -1 && g_Ball.fielderAboutToGetBall_hasBall == i) {
            g_Ball.fielderAboutToGetBall_hasBall = -1;
            continue;
        }

        catchStrategy = fielder->catchStrategy;
        if (catchStrategy == CATCH_STRATEGY_IN_REACH && i <= FIELDING_POSITION_SHORTSTOP) {
            if (fielder->distanceFromLandingSpot > 5.0f) {
                skipOutfielders = TRUE;
                continue;
            }
        }

        if (i >= FIELDING_POSITION_LEFT_FIELD) {
            if (skipOutfielders) {
                break;
            }
        }

        lastFrames = numFramesToGetToAutoLocation;
        if (numFramesToGetToAutoLocation < 0) {
            continue;
        }

        if (fielder->fielderReadiness != 0) {
            lastFrames = numFramesToGetToAutoLocation + 60;
        } else if (fielder->animatingActionInd != 0) {
            lastFrames = numFramesToGetToAutoLocation + 60;
        }

        if (i == FIELDING_POSITION_PITCHER && catchStrategy == CATCH_STRATEGY_IN_REACH) {
            if (fielder->distanceFromLandingSpot > fielder->distanceFromHomePlate) {
                lastFrames += 30;
            }
        }

        if (lastFrames < bestScore) {
            bestFielderIndex = i;
            bestScore = (s16)lastFrames;
        } else if (lastFrames < secondScore) {
            secondScore = (s16)lastFrames;
        }
    }

    if (bestFielderIndex >= 0) {
        if (g_Fielders[bestFielderIndex].catchStrategy == CATCH_STRATEGY_IN_REACH && bestScore < 60) {
            if (bestScore + 60 < secondScore) {
                g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
            }

            if (bestScore < 30) {
                g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
            }

            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                if (g_Fielders[bestFielderIndex].nonCatchFlyBallStratInd == 0) {
                    g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
                } else if (lastFrames == bestFielderIndex) {
                    g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
                }
            } else {
                g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
            }
        }

        if (g_Fielders[bestFielderIndex].ballTrackingTarget == BALL_TRACKING_TARGET_INTERCEPT) {
            if (bestScore < 60) {
                g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
            }
        }

        if (g_Fielders[bestFielderIndex].ballTrackingTarget == BALL_TRACKING_TARGET_WALL_REBOUND && bestScore < 30) {
            if (!anyBallChaserUnsettled()) {
                g_Ball.fielderAboutToGetBall_hasBall = bestFielderIndex;
            }
        }
    }

    if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        g_Ball.ballIsLooseInd_unused = 0;
        g_Ball.looseThrowState = LOOSE_THROW_STATE_NONE;
        g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    }
}

// .text:0x0004E638 size:0x58C mapped:0x8068D6CC
void checkForAndHandleLooseBalls(void) {
    InMemFielder* fielder;
    s16 fielderIndex;
    f32 dist;
    f32 throwDist;
    f32 distBallToThrowStart;
    int angleA;
    int angleB;
    int angleDiff;

    fielderIndex = g_Ball.fielderBeingThrownTo;
    fielder = &g_Fielders[fielderIndex];
    if (fielderIndex < 0) {
        return;
    }

    dist = dolsqrtf2(SQ(g_Ball.throwStartingLocation.x - g_Ball.ballPosition.x) +
                        SQ(g_Ball.throwStartingLocation.z - g_Ball.ballPosition.z));

    if (!((g_Ball.framesSinceThrowStarted > 5 && fielder->distanceFromBall > fielder->distanceFromBallLastFrame) ||
          (g_Ball.framesUntilThrowReachesDest < 1 && fielder->distanceFromBall > 3.0f) ||
          (g_Ball.ballVelocity < 0.18f && g_Ball.fielderWBallIndex < 0 &&
           g_Ball.framesSinceThrowStarted > 60) ||
          (dist > 2.0f + g_Ball.throwDistance))) {
        if (g_Ball.throwHasLastedEstimatedNOfFrames == 0) {
            return;
        }
    }

    if (!(fielder->distanceFromBall > fielder->hitbox[0])) {
        return;
    }
    if (fielder->catchAnimation != CATCH_ANIMATION_NONE && fielder->catchAnimationFramesCountDown > 0) {
        return;
    }

    throwDist = dolsqrtf2(SQ(g_Ball.throwTarget.x - g_Ball.throwStartingLocation.x) +
                             SQ(g_Ball.throwTarget.z - g_Ball.throwStartingLocation.z));
    distBallToThrowStart = dolsqrtf2(SQ(g_Ball.throwStartingLocation.x - g_Ball.ballPosition.x) +
                                        SQ(g_Ball.throwStartingLocation.z - g_Ball.ballPosition.z));

    angleA = calculateAngleFromCoordinates(g_Ball.throwTarget.x - g_Ball.throwStartingLocation.x,
                                            g_Ball.throwTarget.z - g_Ball.throwStartingLocation.z);
    angleB = calculateAngleFromCoordinates(g_Ball.ballPosition.x - g_Ball.throwStartingLocation.x,
                                            g_Ball.ballPosition.z - g_Ball.throwStartingLocation.z);
    angleDiff = getDifferenceInAngle(angleA, angleB);

    if (g_Ball.framesSinceThrowStarted > 5 &&
        (3.0f + throwDist < distBallToThrowStart ||
         (throwDist < distBallToThrowStart && angleDiff < 0x20))) {
        g_Ball.looseThrowState = LOOSE_THROW_STATE_PASSED_TARGET;
        if (g_GameLogic.walkOffWinInd == 0) {
            g_FieldingLogic.canEndPlayOnLooseBallInd = 1;
        }
    } else {
        g_Ball.looseThrowState = LOOSE_THROW_STATE_SHORT_OF_TARGET;
        g_FieldingLogic.ballWontBeControlledByFielderAnytimeSoonInd = 1;
    }

    g_Ball.ballIsLooseInd_unused = 1;
    g_Ball.ballState = BALL_STATE_LOOSE;
    findClosestFieldersToLooseBallAndAssignToGoGetIt();
    g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    g_Ball.looseBall_5FrameCountdown = 5;
}

static inline void releaseCoverAssignment(int fielderIndex);

// .text:0x0004E1BC size:0x47C mapped:0x8068D250
void findClosestFieldersToLooseBallAndAssignToGoGetIt(void) {
    int j;
    InMemFielder* fielder;
    int i;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 dxSq;
    f32 dzSq;
    f32 secondDist = 9999.9f;
    f32 bestDist = secondDist;
    int closestFielders[2];
    s16 covering;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];

        dx = fielder->pos.x - g_Ball.physicsSubstruct.futureCoordsAndDist[120].pos.x;
        dz = fielder->pos.z - g_Ball.physicsSubstruct.futureCoordsAndDist[120].pos.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        dist = dolsqrtf2(dxSq + dzSq);

        if (dist < bestDist) {
            secondDist = bestDist;
            closestFielders[1] = closestFielders[0];
            bestDist = dist;
            closestFielders[0] = i;
        } else if (dist < secondDist) {
            secondDist = dist;
            closestFielders[1] = i;
        }
    }

    for (j = 0; j < 2; j++) {
        fielder = &g_Fielders[closestFielders[j]];
        setIntendedLocToInterceptBall(closestFielders[j]);

        if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
            setFielderAutoMovementIfValid(closestFielders[j], AUTO_MOVEMENT_GO_TO_BALL_AI);
        } else if (j == 0) {
            setFielderAutoMovementIfValid(closestFielders[j], AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
            g_FieldingLogic.selectedFielder = closestFielders[j];
        } else {
            setFielderAutoMovementIfValid(closestFielders[j], AUTO_MOVEMENT_TRACK_BALL);
        }

        covering = fielder->locationResponsibleForCovering;
        if (covering >= 0 && covering <= COVER_LOCATION_MOUND_CUTOFF) {
            releaseCoverAssignment(closestFielders[j]);
        }

        covering = fielder->locationResponsibleForCovering;
        if (covering >= COVER_LOCATION_PRESET_POSITION && covering <= COVER_LOCATION_CLEAR_BASEPATH) {
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
            fielder->coverRole = COVER_ROLE_NONE;
        }
    }
}

// .text:0x0004DC14 size:0x5A8 mapped:0x8068CCA8
void bobbleDirection(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int bestChemIdx = FIELDING_POSITION_NONE;
    int assistMode = 0;
    int horizAngle;
    int j;
    int elevationAngle;
    int baseAngle;
    int lowVelocityInd;
    int modeFlag;
    f32 ballVelocity;
    f32 velocityScale;
    VecXYZ velocity;
    f32 elevX; /* also holds the closest chemistry partner's distance */

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        elevX = chemistryMultipliers.chemBobbleMults[0];
        if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID) {
            elevX = chemistryMultipliers.chemBobbleMults[1];
        }

        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            int chem;

            if (j == fielderIndex) {
                continue;
            }

            chem = calculateChemistry(g_GameLogic.teamFielding, fielder->CharID, g_Fielders[j].CharID);
            if (chem < chemThresholds[2]) {
                continue;
            }
            if (fielder->distanceFromEachFielder[j] < elevX && fielder->distanceFromEachFielder[j] < 999.9f) {
                bestChemIdx = j;
                elevX = fielder->distanceFromEachFielder[j];
            }
        }

        if (bestChemIdx >= 0) {
            assistMode = (fielder->action != FIELDER_ACTION_NONE) ? 2 : 1;
            playSoundEffect(SFX_CHEMISTRY_LINK);
        }
    }

    ballVelocity = g_Ball.ballVelocity;
    lowVelocityInd = FALSE;
    modeFlag = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        modeFlag = 1;
    }
    if (ballVelocity < bobbleSlowBallMaxVelocity) {
        lowVelocityInd = TRUE;
    }
    if (ballVelocity > 0.5f) {
        ballVelocity = 0.5f;
    }

    if (g_Ball.hardHitIndicator != 0) {
        velocityScale = ballVelocity * ballEnergyKnockbackBobbleFactors[VIDEO_RATE][8 + assistMode];
    } else {
        velocityScale = ballVelocity * ballEnergyKnockbackBobbleFactors[VIDEO_RATE][5 + assistMode];
    }

    baseAngle = normalizeAngleSigned(g_Ball.ballTravelAngle + ANGLE4K(180));

    if (assistMode != 0) {
        f32 dx = g_Fielders[bestChemIdx].pos.x - fielder->pos.x;
        f32 dz = g_Fielders[bestChemIdx].pos.z - fielder->pos.z;
        int angleToPartner = calculateAngleFromCoordinates(dx, dz);

        horizAngle = angleToPartner + RandomInt_Game(0x200);
        horizAngle -= 0x100;

        if (assistMode == 1) {
            elevationAngle = RandomInt_Game(0x100) + 0x100;
        } else {
            elevationAngle = RandomInt_Game(0x100) + ANGLE4K(45);
        }
    } else {
        int randOffset;

        if (fielder->catchCentreRightLeftOfBody == 0) {
            elevationAngle = RandomInt_Game_Range(bobbleAngleRanges[modeFlag][0], bobbleAngleRanges[modeFlag][1]);
            randOffset = RandomInt_Game_Range(bobbleAngleRanges[modeFlag][2], bobbleAngleRanges[modeFlag][3]);
            horizAngle = normalizeAngleSigned(randOffset + baseAngle);
        } else if (!lowVelocityInd) {
            elevationAngle = RandomInt_Game_Range(bobbleAngleRanges[modeFlag][4], bobbleAngleRanges[modeFlag][5]);
            randOffset = RandomInt_Game_Range(bobbleAngleRanges[modeFlag][6], bobbleAngleRanges[modeFlag][7]);
            if (fielder->catchCentreRightLeftOfBody == 1) {
                randOffset = -randOffset;
            }
            horizAngle = normalizeAngleSigned(randOffset + baseAngle);
        } else {
            elevationAngle = RandomInt_Game_Range(bobbleAngleRanges[modeFlag][8], bobbleAngleRanges[modeFlag][9]);
            randOffset = RandomInt_Game_Range(bobbleAngleRanges[modeFlag][10], bobbleAngleRanges[modeFlag][11]);
            if (fielder->catchCentreRightLeftOfBody == 1) {
                randOffset = -randOffset;
            }
            horizAngle = normalizeAngleSigned(randOffset + baseAngle);
        }
    }

    getComponentsFromSAng(elevationAngle, &elevX, &velocity.y);
    velocity.y *= velocityScale;
    getComponentsFromSAng(horizAngle, &velocity.x, &velocity.z);

    elevX *= ballVelocity;
    velocity.x *= elevX;
    velocity.z *= elevX;

    g_Ball.physicsSubstruct.velocity.x = velocity.x;
    g_Ball.physicsSubstruct.velocity.y = velocity.y;
    g_Ball.physicsSubstruct.velocity.z = velocity.z;
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;

    if (fielder->bobble == BOBBLE_STAR_SWING) {
        fielder_setOnFire(fielderIndex, 0);
    } else {
        fielder->hitKnockbackCountdown = (int)(g_Ball.ballEnergy * ballEnergyKnockbackBobbleFactors[VIDEO_RATE][4]);
    }

    fielder->catchAnimation = CATCH_ANIMATION_NONE;
    fielder->closingInOnCatchingFlyBall = FALSE;
    g_FieldingLogic.knockoutFinished = TRUE;
    g_Ball.ballState = BALL_STATE_LOOSE;
    g_Ball.fielderAboutToGetBall_hasBall = FIELDING_POSITION_NONE;
    g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
    g_Ball.warioWaluGarlicIsActive = 0;
    g_Ball.ballIsRollingIndicator = 0;

    if (g_Ball.numFieldersWhoHandledBallDuringPlay < 0xfe) {
        g_Ball.numFieldersWhoHandledBallDuringPlay++;
    } else {
        g_Ball.numFieldersWhoHandledBallDuringPlay = 0xff;
    }

    if (g_Ball.fielderWithBallIndexStored < 0) {
        g_Ball.fielderWithBallIndexStored = fielderIndex;
    }

    if (g_Ball.numFieldersWhoHandledBallDuringPlay == 1) {
        if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
            g_Ball.bobbleLocation_1fair_2foul = BOBBLE_LOCATION_FOUL;
            if (g_Ball.ballInitialHitDoneInd == 0 && g_Ball.framesOnGroundUntilPickedUp != 0) {
                foulBall();
            }
        } else {
            g_Ball.bobbleLocation_1fair_2foul = BOBBLE_LOCATION_FAIR;
            if (g_Ball.ballInitialHitDoneInd == 0) {
                g_Ball.ballInitialHitDoneInd = 1;
            }
        }
    }

    if (assistMode != 0) {
        playCharacterSound(fielder->CharID, VOICE_HAPPY);
    } else if (fielder->bobble != BOBBLE_STAR_SWING) {
        playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
    }

    playSoundEffect(SFX_BOBBLE);
    g_Ball.currentStarSwing = 0;
}

// .text:0x0004DB84 size:0x90 mapped:0x8068CC18
int isFielderAheadOfBallPath(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dot;

    if (g_Ball.ballVelocityPercent.x == 0.0f &&
        g_Ball.ballVelocityPercent.z == 0.0f) {
        return 0;
    }

    dot = -(g_Ball.ballVelocityPercent.x * g_Ball.ballPosition.x)
        - (g_Ball.ballVelocityPercent.z * g_Ball.ballPosition.z)
        + (g_Ball.ballVelocityPercent.x * fielder->pos.x
        + g_Ball.ballVelocityPercent.z * fielder->pos.z);

    if (dot > 0.0f) {
        return 1;
    }
    return 0;
}

/* ============================================================================
 * Auto-movement: covering bases and outfield backup
 * autoMovement1 (cover base), base-covering setup, outfield no-catch phases, backups and
 * secondary outfielders.
 * ============================================================================ */

// .text:0x0004D20C size:0x978 mapped:0x8068C2A0
void autoMovement1_coverBase(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_Ball.homeRunClassification != HOME_RUN_CLASSIFICATION_NONE && fielderIndex <= FIELDING_POSITION_CATCHER) {
        return;
    }

    if (g_Ball.framesSinceHit < FRAMES(15)) {
        return;
    }

    if (fielderIndex == FIELDING_POSITION_CATCHER) {
        if (g_FieldingLogic.catcherNotFocusedOnRunnerScoring != 0) {
            return;
        }
    }

    {
        int lockout = fielder->lockoutDuration;

        if ((g_Ball.framesSinceHit < lockout - 15 && fielderIndex != FIELDING_POSITION_PITCHER) ||
            (g_Ball.framesSinceHit < lockout && fielderIndex == FIELDING_POSITION_PITCHER)) {
            return;
        }
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    if (g_FieldingLogic.locationThrownTo == fielder->locationResponsibleForCovering) {
        checkForBufferedThrow();
    }

    if (fielder->coverRole == COVER_ROLE_BASE) {
        if (fielder->needToMoveToCatchThrownBall != 0) {
            f32 diffX = fielder->IntendedLocation.x - fielder->pos.x;
            f32 diffZ = fielder->IntendedLocation.z - fielder->pos.z;
            f32 dist = dolsqrtf2(diffX * diffX + diffZ * diffZ);
            f32 step;

            if (dist < fielder->joggingSpeed) {
                step = dist;
            } else {
                step = fielder->joggingSpeed;
            }

            fielder->velocityX = diffX * step;
            fielder->velocityZ = diffZ * step;
            fielder->currentVelocity = step;
            fielder->pos.x += fielder->velocityX;
            fielder->pos.z += fielder->velocityZ;
            fielder->distanceFromAutoLocation = dist - step;
        } else if (fielder->catchAnimation != CATCH_ANIMATION_NONE) {
            fielderMovement_VelocityDuringCatchAnimations(fielderIndex);
            fielder->movingFramesCounter = 0;
        } else if (g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] == FALSE) {
            if (fielder->pitcherHeadingToCover1stOr3rd == TRUE) {
                setPitcherCoverBaseLocation();
            } else {
                setFielderAutoCoords(fielderIndex, base_MoundCoordinates[fielder->locationResponsibleForCovering].x,
                                     base_MoundCoordinates[fielder->locationResponsibleForCovering].z);
            }

            setFielderVelocity(fielderIndex);
        } else if (g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] == TRUE) {
            s16 loc = fielder->locationResponsibleForCovering;

            if (fielder->distanceToBases[loc] >
                thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight]) {
                f32 diffX = base_MoundCoordinates[loc].x - fielder->pos.x;
                f32 diffZ = base_MoundCoordinates[loc].z - fielder->pos.z;

                fielder->IntendedLocation.x = base_MoundCoordinates[loc].x;
                fielder->IntendedLocation.z = base_MoundCoordinates[fielder->locationResponsibleForCovering].z;

                fielder->velocityX = (0.03f * diffX) / fielder->distanceToBases[fielder->locationResponsibleForCovering];
                fielder->velocityZ = (0.03f * diffZ) / fielder->distanceToBases[fielder->locationResponsibleForCovering];
                fielder->currentVelocity = 0.03f;
                fielder->distanceFromAutoLocation = fielder->distanceToBases[fielder->locationResponsibleForCovering];

                fielder->pos.x += fielder->velocityX;
                fielder->pos.z += fielder->velocityZ;
            } else {
                f32 diffX = base_MoundCoordinates[loc].x - fielder->pos.x;
                f32 diffZ = base_MoundCoordinates[loc].z - fielder->pos.z;
                f32 dist = dolsqrtf2(diffX * diffX + diffZ * diffZ);

                if (dist < 0.1f) {
                    fielder->pos.x = base_MoundCoordinates[fielder->locationResponsibleForCovering].x;
                    fielder->pos.z = base_MoundCoordinates[fielder->locationResponsibleForCovering].z;
                    stopFielderAtCurrentPosition(fielderIndex);
                } else {
                    fielder->velocityX = diffX / 5.0f;
                    fielder->velocityZ = diffZ / 5.0f;
                    fielder->pos.x += fielder->velocityX;
                    fielder->pos.z += fielder->velocityZ;
                }
            }

            fielder->velocityX = 0.0f;
            fielder->velocityZ = 0.0f;
            fielder->currentVelocity = 0.0f;
        }
    }

    if (fielder->coverRole == COVER_ROLE_BASE) {
        if (fielder->currentVelocity != 0.0f) {
            fielder->numFramesToGetToAutoLocation =
                fielder->distanceFromAutoLocation / fielder->joggingSpeed;
        }
    }

    setStandingOnBaseVariables(fielderIndex);

    if (g_Ball.fielderBeingThrownTo == fielderIndex) {
        checkForAndHandleLooseBalls();
    }
}

// .text:0x0004CFB0 size:0x25C mapped:0x8068C044
void setPitcherCoverBaseLocation(void) {
    InMemFielder* fielder = &g_Fielders[FIELDING_POSITION_PITCHER];
    s16 covering = fielder->locationResponsibleForCovering;
    f32 targetX;
    f32 targetZ;

    if (covering == COVER_LOCATION_FIRST) {
        f32 dist = base_MoundCoordinates[COVER_LOCATION_FIRST].x - fielder->pos.x;
        if (dist > 15.0f) {
            dist = 15.0f;
        }
        dist = dist / 3.0f;
        targetX = base_MoundCoordinates[COVER_LOCATION_FIRST].x;
        targetZ = base_MoundCoordinates[COVER_LOCATION_FIRST].z - dist;
    } else if (covering == COVER_LOCATION_THIRD) {
        f32 dist = fielder->pos.x - base_MoundCoordinates[COVER_LOCATION_THIRD].x;
        if (dist > 15.0f) {
            dist = 15.0f;
        }
        dist = dist / 3.0f;
        targetX = base_MoundCoordinates[COVER_LOCATION_THIRD].x;
        targetZ = base_MoundCoordinates[COVER_LOCATION_THIRD].z - dist;
    } else {
        targetX = base_MoundCoordinates[covering].x;
        targetZ = base_MoundCoordinates[covering].z;
    }

    setFielderAutoCoords(0, targetX, targetZ);
}

// .text:0x0004C9C8 size:0x5E8 mapped:0x8068BA5C
void setInitialFielderMovements_CoverBases(void) {
    int i;

    if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_CATCHER] == FIELDER_MOVEMENT_CODE_NONE) {
        g_Fielders[FIELDING_POSITION_CATCHER].locationResponsibleForCovering = COVER_LOCATION_HOME;
        setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_HOME] = FIELDING_POSITION_CATCHER;
    } else if (g_Ball.hitPlayType == HIT_PLAY_TYPE_FOUL) {
        g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering = COVER_LOCATION_HOME;
        setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_HOME] = FIELDING_POSITION_PITCHER;
#if VERSION < VERSION_JP // in the demos the catcher keeps home when he goes for the ball
    } else {
        g_Fielders[FIELDING_POSITION_CATCHER].locationResponsibleForCovering = COVER_LOCATION_HOME;
#endif
    }

    if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_FIRST_BASE] == FIELDER_MOVEMENT_CODE_NONE) {
        g_Fielders[FIELDING_POSITION_FIRST_BASE].locationResponsibleForCovering = COVER_LOCATION_FIRST;
        setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = FIELDING_POSITION_FIRST_BASE;
    } else {
        f32 futureZ = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Fielders[FIELDING_POSITION_FIRST_BASE].framesToGetToBallLandingSpot].pos.z;
        if (futureZ < base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
            g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_FIRST;
            setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = FIELDING_POSITION_SECOND_BASE;
        } else {
            g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering = COVER_LOCATION_FIRST;
            setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = FIELDING_POSITION_PITCHER;
            g_Fielders[FIELDING_POSITION_PITCHER].pitcherHeadingToCover1stOr3rd = TRUE;
        }
    }

    if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_THIRD_BASE] == FIELDER_MOVEMENT_CODE_NONE) {
        g_Fielders[FIELDING_POSITION_THIRD_BASE].locationResponsibleForCovering = COVER_LOCATION_THIRD;
        setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] = FIELDING_POSITION_THIRD_BASE;
    } else {
        f32 futureZ = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Fielders[FIELDING_POSITION_THIRD_BASE].framesToGetToBallLandingSpot].pos.z;
        if (futureZ < base_MoundCoordinates[COVER_LOCATION_THIRD].z) {
            g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_THIRD;
            setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] = FIELDING_POSITION_SHORTSTOP;
        } else {
            g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering = COVER_LOCATION_THIRD;
            setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] = FIELDING_POSITION_PITCHER;
            g_Fielders[FIELDING_POSITION_PITCHER].pitcherHeadingToCover1stOr3rd = TRUE;
        }
    }

    if (g_Ball.Hit_HorizontalAngle < ANGLE4K(90) || g_Ball.hitSpeedClass == HIT_SPEED_CLASS_FOUL_1B_SIDE) {
        if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SHORTSTOP] == FIELDER_MOVEMENT_CODE_NONE) {
            g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_SECOND;
            setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SHORTSTOP;
        } else if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SECOND_BASE] == FIELDER_MOVEMENT_CODE_NONE) {
            g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_SECOND;
            setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SECOND_BASE;
        } else {
            g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_SECOND;
            g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_SECOND;
        }
    } else {
        if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SECOND_BASE] == FIELDER_MOVEMENT_CODE_NONE) {
            g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_SECOND;
            setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SECOND_BASE;
        } else if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SHORTSTOP] == FIELDER_MOVEMENT_CODE_NONE) {
            g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_SECOND;
            setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_COVER_BASE);
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SHORTSTOP;
        } else {
            g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_SECOND;
            g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_SECOND;
        }
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].locationResponsibleForCovering >= 0 && g_Fielders[i].locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
            g_Fielders[i].coverRole = COVER_ROLE_BASE;
        }
    }
}

static inline s32 closestCoverCandidate(const s32 slots[3], const f32 dist[3]) {
    if (dist[0] < dist[1]) {
        if (dist[0] < dist[2]) {
            return slots[0];
        }
        return slots[2];
    }
    if (dist[1] < dist[2]) {
        return slots[1];
    }
    return slots[2];
}

static inline void initCoverCandidates(s32 slots[3], f32 dist[3]) {
    slots[0] = slots[1] = slots[2] = -1;
    dist[1] = dist[2] = 999.9f;
}

// .text:0x0004BA0C size:0xFBC mapped:0x8068AAA0
void fielding_reassignBaseCoverage(void) {
    // Kept goto: a return here swaps the two branches.
    s32 problemOutfieldBase = -1;
    InMemFielder* fielder;
    int openBase;
    f32 dist[3];
    s32 slots[3];
    int movementCode;
    int i;

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        return;
    }
    if (g_RunningLogic.nOffensivePlayersOnField == 0) {
        return;
    }

    for (openBase = 0; openBase < NUM_BASES; openBase++) {
        if (g_FieldingLogic.fielderAssignedLocationIndex[openBase] == -1) {
            break;
        }
    }

    if (g_Fielders[FIELDING_POSITION_PITCHER].pitcherHeadingToCover1stOr3rd == 1 &&
        g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering != COVER_LOCATION_FIRST &&
        g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering != COVER_LOCATION_THIRD) {
        g_Fielders[FIELDING_POSITION_PITCHER].pitcherHeadingToCover1stOr3rd = 0;
    }

    for (i = 0; i < NUM_BASES; i++) {
        if (g_FieldingLogic.baseCoveredInd[i] == 0) {
            if (g_FieldingLogic.fielderAssignedLocationIndex[i] >= 0) {
                movementCode = g_FieldingLogic.fielderAutoMovementCode[g_FieldingLogic.fielderAssignedLocationIndex[i]];
                if (movementCode == FIELDER_MOVEMENT_CODE_HAS_BALL) {
                    if (i == g_FieldingLogic.ballHolderTargetBase) {
                        if (!(g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[i]].distanceToBases[g_FieldingLogic.ballHolderTargetBase] < 3.0f)) {
                            releaseCoverAssignment_outOfLine(g_FieldingLogic.fielderAssignedLocationIndex[i]);
                        }
                    } else if (g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[i]].distanceToBases[i] > 2.5f) {
                        releaseCoverAssignment_outOfLine(g_FieldingLogic.fielderAssignedLocationIndex[i]);
                    }
                } else if (movementCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || movementCode == FIELDER_MOVEMENT_CODE_SELECTED || movementCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
                    if (g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[i]].distanceToBases[i] > 2.0f) {
                        releaseCoverAssignment_outOfLine(g_FieldingLogic.fielderAssignedLocationIndex[i]);
                    }
                }
                if (movementCode == FIELDER_MOVEMENT_CODE_COVER_BASE) {
                    if (g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[i]].distanceToBases[i] > 25.0f &&
                        problemOutfieldBase == -1) {
                        problemOutfieldBase = i;
                    }
                }
            }
        }
    }

    initCoverCandidates(slots, dist);
    for (i = 0; i < FIELDING_POSITION_LEFT_FIELD; i++) {
        if (g_Fielders[i].animatingActionInd == 0) {
            if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_NONE || g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_STOPPED ||
                g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT ||
                (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT &&
                 g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] == i)) {
                if (slots[0] == -1) {
                    slots[0] = i;
                } else if (slots[1] == -1) {
                    slots[1] = i;
                } else {
                    slots[2] = i;
                }
            }
        }
    }

    if (openBase < NUM_BASES) {
        s16 ballFielder = g_Ball.fielderWBallIndex;
        s32 winner;

        if (ballFielder >= 0) {
            fielder = &g_Fielders[ballFielder];
            if (fielder->distanceToBases[openBase] <=
                thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight]) {
                fielder->locationResponsibleForCovering = openBase;
                g_FieldingLogic.fielderAssignedLocationIndex[openBase] = ballFielder;
                fielder->coverRole = COVER_ROLE_BASE;
                g_FieldingLogic.baseCoveredInd[openBase] = TRUE;
                return;
            }
        }

        if (slots[0] == -1) {
            return;
        }

        dist[0] = dolsqrtf2(SQ(g_Fielders[slots[0]].pos.x - base_MoundCoordinates[openBase].x) +
                            SQ(g_Fielders[slots[0]].pos.z - base_MoundCoordinates[openBase].z));
        if (slots[1] >= 0) {
            dist[1] = dolsqrtf2(SQ(g_Fielders[slots[1]].pos.x - base_MoundCoordinates[openBase].x) +
                                SQ(g_Fielders[slots[1]].pos.z - base_MoundCoordinates[openBase].z));
        }
        if (slots[2] >= 0) {
            dist[2] = dolsqrtf2(SQ(g_Fielders[slots[2]].pos.x - base_MoundCoordinates[openBase].x) +
                                SQ(g_Fielders[slots[2]].pos.z - base_MoundCoordinates[openBase].z));
        }

        winner = slots[2];
        if (dist[0] < dist[1]) {
            if (dist[0] < dist[2]) {
                winner = slots[0];
            } else {
                winner = slots[2];
            }
        } else if (dist[1] < dist[2]) {
            winner = slots[1];
        }

        assignFielderToCoverLocation(winner, openBase);
        return;
    }

    if (problemOutfieldBase >= 0) {
        int newFielder = -1;

        for (i = 0; i < FIELDING_POSITION_LEFT_FIELD; i++) {
            u8 movementCode = g_FieldingLogic.fielderAutoMovementCode[i];
            if (movementCode == FIELDER_MOVEMENT_CODE_NONE || movementCode == FIELDER_MOVEMENT_CODE_STOPPED || movementCode == FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT) {
                if (g_Fielders[i].distanceToBases[problemOutfieldBase] < 20.0f) {
                    if (newFielder == -1) {
                        newFielder = i;
                    } else if (g_Fielders[i].distanceToBases[problemOutfieldBase] + 3.0f <
                               g_Fielders[newFielder].distanceToBases[problemOutfieldBase]) {
                        newFielder = i;
                    }
                }
            }
        }

        if (newFielder < 0) {
            return;
        }

        setFielderAutoMovementIfValid(g_FieldingLogic.fielderAssignedLocationIndex[problemOutfieldBase],
                                      AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);

        g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[problemOutfieldBase]].writeOnly_stopReason = 3;
        releaseCoverAssignment_outOfLine(g_FieldingLogic.fielderAssignedLocationIndex[problemOutfieldBase]);

        assignFielderToCoverLocation(newFielder, problemOutfieldBase);
        return;
    }

    {
        s32 winner;

        if (g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] != -1 &&
            g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND]].locationResponsibleForCovering == COVER_LOCATION_MOUND_CUTOFF) {
            return;
        }

        dist[1] = dist[2] = 999.9f;
        if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
            return;
        }

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_HAS_BALL) {
                if (g_Fielders[i].distanceToMound < 8.0f) {
                    goto end;
                }
                break;
            }
        }

        if (slots[0] < 0) {
            return;
        }

        dist[0] = g_Fielders[slots[0]].distanceToMound;
        if (slots[1] >= 0) {
            dist[1] = g_Fielders[slots[1]].distanceToMound;
        }
        if (slots[2] >= 0) {
            // The mound test uses the second fielder's distance again for the third candidate.
            dist[2] = g_Fielders[slots[1]].distanceToMound;
        }

        winner = closestCoverCandidate(slots, dist);

        g_Fielders[winner].locationResponsibleForCovering = COVER_LOCATION_MOUND_CUTOFF;
        g_Fielders[winner].coverRole = COVER_ROLE_SUPPORT;
        setFielderAutoMovementIfValid(winner, AUTO_MOVEMENT_INFIELD_SUPPORT);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = winner;
    }
end:;
}

// .text:0x0004B8D0 size:0x13C mapped:0x8068A964
void releaseCoverAssignment_outOfLine(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->locationResponsibleForCovering < 0) {
        return;
    }

    if (fielder->locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
        if (g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] == fielderIndex) {
            g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = -1;
            g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = FALSE;
        }

        fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
        fielder->coverRole = COVER_ROLE_NONE;

        if (fielder->autoMovementFunctionIndex != AUTO_MOVEMENT_COVER_BASE) {
            return;
        }
        if (fielderIndex == FIELDING_POSITION_NONE) {
            return;
        }

        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
    } else if (fielder->locationResponsibleForCovering == COVER_LOCATION_MOUND_CUTOFF) {
        fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = -1;
        fielder->coverRole = COVER_ROLE_NONE;
        g_FieldingLogic.playerAtMoundCutoffLocation = 0;

        if (fielder->autoMovementFunctionIndex != AUTO_MOVEMENT_INFIELD_SUPPORT) {
            return;
        }
        if (fielderIndex == FIELDING_POSITION_NONE) {
            return;
        }

        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
    }
}

// .text:0x0004B514 size:0x3BC mapped:0x8068A5A8
void autoMovement7_8_outfiederNoCatch_Phase1(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 offsetX = 0.0f;
    f32 targetX;
    f32 targetZ;

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) == 0) {
        if (fielder->presetLocationToStandAt >= 2) {
            setFielderAutoCoords(fielderIndex, presetFielderLocations[fielder->presetLocationToStandAt].x,
                                 presetFielderLocations[fielder->presetLocationToStandAt].z);
        } else {
            if (fielderIndex == FIELDING_POSITION_LEFT_FIELD) {
                offsetX = 10.0f;
            }
            if (fielderIndex == FIELDING_POSITION_RIGHT_FIELD) {
                offsetX = -10.0f;
            }

            targetX = fielder->pos.x + offsetX;
            targetZ = fielder->pos.z - 20.0f;

            setFielderAutoCoords(fielderIndex, targetX, targetZ);
        }

        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_OUTFIELDER_NO_CATCH_PHASE2);
    }
}

// .text:0x0004B128 size:0x3EC mapped:0x8068A1BC
void autoMovement6_outfielderNoCatch_Phase2(int fielderIndex) {
    InMemFielder* fielder;
    int throwAngle;
    int targetAngle;
    f32 outX;
    f32 outZ;
    f32 moundX;
    f32 moundZ;
    f32 targetX;
    f32 targetZ;

    switch (updateFielderPositionAndVelocityForSpecialActions(fielderIndex)) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_FIRST && g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD &&
            g_FieldingLogic.throwWindUpFrameCounter == 1 &&
            (g_FieldingLogic.locationThrownTo == COVER_LOCATION_SECOND || fielderIndex != FIELDING_POSITION_CENTER_FIELD)) {
            throwAngle = calculateAngleFromCoordinates(g_Ball.throwDestination.x - g_Ball.ballPosition.x,
                                                   g_Ball.throwDestination.z - g_Ball.ballPosition.z);
            getComponentsFromSAng(throwAngle, &outX, &outZ);

            moundX = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].x;
            moundZ = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].z;
            targetX = moundX + 20.0f * outX;
            targetZ = moundZ + 20.0f * outZ;

            targetAngle = calculateAngleFromCoordinates(targetX, targetZ);

            if (targetAngle <= ANGLE4K(180) &&
                ((targetAngle < 0x300 && fielderIndex == FIELDING_POSITION_RIGHT_FIELD) ||
                 (targetAngle > 0x500 && fielderIndex == FIELDING_POSITION_LEFT_FIELD) ||
                 (targetAngle < ANGLE4K(90) && (fielderIndex == FIELDING_POSITION_CENTER_FIELD || fielderIndex == FIELDING_POSITION_RIGHT_FIELD)) ||
                 (targetAngle >= ANGLE4K(90) && (fielderIndex == FIELDING_POSITION_CENTER_FIELD || fielderIndex == FIELDING_POSITION_LEFT_FIELD)))) {

                if (targetZ < base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
                    targetX = (targetX < 0.0f) ? -35.0f : 35.0f;
                    targetZ = 30.0f;
                }

                fielder = &g_Fielders[fielderIndex];
                setFielderAutoCoords(fielderIndex, targetX, targetZ);
            }
        }

        setFielderVelocity(fielderIndex);

        fielder = &g_Fielders[fielderIndex];
        if (fielder->distanceFromAutoLocation < 5.0f) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        } else if (g_Ball.numberOfThrowsDuringPlay >= 2) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        }
        break;
    }
}

// .text:0x0004A9AC size:0x77C mapped:0x80689A40
void autoMovement13_GoTowardsBallAsBackUp(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int otherFielderIndex;
    int result;
    int i;
    f32 outX;
    f32 outZ;
    f32 dx;
    f32 dz;

    otherFielderIndex = g_Ball.fielderAboutToGetBall_hasBall;
    result = updateFielderPositionAndVelocityForSpecialActions(fielderIndex);

    switch (result) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (fielder->AI_Ind == 0) {
            setIntendedLocationAheadOfBallPath(fielderIndex, &outX, &outZ);
        } else if (otherFielderIndex == -1) {
            outX = fielder->pos.x;
            outZ = fielder->pos.z;
        } else if (fielder->distanceFromBall < 5.0f) {
            outX = fielder->pos.x;
            outZ = fielder->pos.z;
        } else if (g_Ball.ballState == BALL_STATE_LOOSE) {
            outX = g_Ball.ballPosition.x + 10.0f * g_Ball.ballVelocityPercent.x;
            outZ = g_Ball.ballPosition.z + 10.0f * g_Ball.ballVelocityPercent.z;
        } else if (0.0f == fielder->currentVelocity &&
                   fielder->distanceFromEachFielder[otherFielderIndex] < 15.0f) {
            outX = fielder->pos.x;
            outZ = fielder->pos.z;
        } else {
            outX = g_Fielders[otherFielderIndex].IntendedLocation.x + 10.0f * g_Ball.ballVelocityPercent.x;
            outZ = g_Fielders[otherFielderIndex].IntendedLocation.z + 10.0f * g_Ball.ballVelocityPercent.z;
        }

        setFielderAutoCoords(fielderIndex, outX, outZ);

        if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
            int wallProximity;

            if (otherFielderIndex >= FIELDING_POSITION_LEFT_FIELD && fielder->distanceFromAutoLocation < 20.0f) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_1;
            }

            if (fielder->distanceFromAutoLocation < 15.0f) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_3;
            } else if (fielder->distanceFromAutoLocation < 20.0f) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_2;
            }

            wallProximity = outfieldWallProximityZone(fielder->distanceFromHomePlate, fielder->playerAngleFromHome);
            if (wallProximity == 2) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
            }
            if (wallProximity == 1) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_1;
            }
        } else {
            if (otherFielderIndex <= FIELDING_POSITION_SHORTSTOP && fielder->distanceFromAutoLocation < 10.0f) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_3;
            }
        }

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (i != fielderIndex && fielder->distanceFromEachFielder[i] < 3.0f) {
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_STOP;
                break;
            }
        }

        setFielderVelocity(fielderIndex);
        break;
    }

    if (g_Ball.ballState != BALL_STATE_HIT && g_Ball.ballState != BALL_STATE_LOOSE) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);

        if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
            fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_3;
        } else {
            fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_2;
        }
    }

    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        if (fielder->distanceFromEachFielder[otherFielderIndex] > 5.0f + fielder->distanceFromBall) {
            f32 dist;
            f32 dxSq;
            f32 dzSq;

            dx = g_Ball.physicsSubstruct.futureCoordsAndDist[5].pos.x - fielder->pos.x;
            dz = g_Ball.physicsSubstruct.futureCoordsAndDist[5].pos.z - fielder->pos.z;
            dxSq = dx * dx;
            dzSq = dz * dz;
            dist = dolsqrtf2(dxSq + dzSq);

            if (dist < fielder->distanceFromBall && fielder->AI_Ind != 0) {
                setIntendedLocToInterceptBall(fielderIndex);
                setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_AI);
                g_Ball.fielderAboutToGetBall_hasBall = -1;
            }
        }
    }
}

// .text:0x0004A408 size:0x5A4 mapped:0x8068949C
void setIntendedLocationAheadOfBallPath(int fielderIndex, f32* outX, f32* outZ) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    CoordAndDist* future;
    int index;

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        int frame = g_Ball.framesUntilBallHitsGround + 30;

        if (fRunningTimeToDestination(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                      g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) <
            g_Ball.framesUntilBallHitsGround + 30) {
            *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
            *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        } else {
            *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilBallHitsGround + 60].pos.x;
            *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilBallHitsGround + 60].pos.z;
        }
        return;
    }

    {
        f32 dist = ballDistCalculator(fielder->pos.x, fielder->pos.z);

        if (dist < 1.0f) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            fielder->writeOnly_stopReason = 3;
            return;
        }

        if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
            f32 vx = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
            f32 vz = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
            f32 vxSq = vx * vx;
            f32 vzSq = vz * vz;
            f32 mag = dolsqrtf2(vxSq + vzSq);
            f32 remaining = 60.0f - mag;

            if (remaining > 0.0f) {
                f32 dxVel = g_Ball.ballVelocityPercent.x * remaining;
                f32 dzVel = g_Ball.ballVelocityPercent.z * remaining;
                *outX = dxVel + g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
                *outZ = dzVel + g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
                return;
            }
        }

        future = &g_Ball.physicsSubstruct.futureCoordsAndDist[30];
        index = fRunningTimeToDestination(fielderIndex, future->pos.x, future->pos.z);

        if (index < 30) {
            *outX = future->pos.x;
            *outZ = future->pos.z;
        } else {
            *outX = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
            *outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
        }
    }
}

// .text:0x0004A124 size:0x2E4 mapped:0x806891B8
void setInitialFielderMovements_restOfFielders(void) {
    u8 hitClass = g_Ball.hitSpeedClass;
    u8 autoCode;
    sAng angle;
    int i;

    if (hitClass == HIT_SPEED_CLASS_FAST) {
        autoCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_FIRST_BASE];
        if (autoCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || autoCode == FIELDER_MOVEMENT_CODE_SELECTED || autoCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 7);
            assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
            return;
        }

        autoCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_THIRD_BASE];
        if (autoCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || autoCode == FIELDER_MOVEMENT_CODE_SELECTED || autoCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 4);
            return;
        }

        assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_GO_TO_BALL);
        angle = g_Ball.Hit_HorizontalAngle;
        if (angle < ANGLE4K(90)) {
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 7);
            return;
        }

        assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_GO_TO_BALL);
        assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 4);
        return;
    } else if (hitClass == HIT_SPEED_CLASS_FAST_OUTFIELD) {
        assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_GO_TO_BALL);
        angle = g_Ball.Hit_HorizontalAngle;
        if (angle >= 0x3e0 && angle < 0x420) {
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            return;
        }

        if (angle < ANGLE4K(90)) {
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 7);
            return;
        }

        assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_GO_TO_BALL);
        assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 6);
        return;
    } else if (hitClass == HIT_SPEED_CLASS_FOUL_1B_SIDE) {
        autoCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_CATCHER];
        if (autoCode != FIELDER_MOVEMENT_CODE_GO_TO_BALL && autoCode != FIELDER_MOVEMENT_CODE_SELECTED && autoCode != FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
            assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
            return;
        }

        assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
        assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
        assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
        return;
    } else if (hitClass == HIT_SPEED_CLASS_FOUL_3B_SIDE) {
        autoCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_CATCHER];
        if (autoCode != FIELDER_MOVEMENT_CODE_GO_TO_BALL && autoCode != FIELDER_MOVEMENT_CODE_SELECTED && autoCode != FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_GO_TO_BALL);
            assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
            assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
            return;
        }

        assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
        assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
        assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
        return;
    }

    assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
    assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
    assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 4);
    for (i = 2; i < 6; i++) {
        assignFielderToPresetLocation(i, 0);
    }
}

// .text:0x00049F40 size:0x1E4 mapped:0x80688FD4
void assignFielderToPresetLocation(int fielderIndex, int presetLocation) {
    InMemFielder* fielder;

    if (g_FieldingLogic.fielderAutoMovementCode[fielderIndex] != FIELDER_MOVEMENT_CODE_NONE) {
        return;
    }

    fielder = &g_Fielders[fielderIndex];
    fielder->presetLocationToStandAt = presetLocation;

    if (presetLocation == PRESET_LOCATION_GO_TO_BALL) {
        if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else if (fielderIndex != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN);
            g_FieldingLogic.fielderSentAfterHitBall = fielderIndex;
        }
        return;
    }

    if (presetLocation == PRESET_LOCATION_OUTFIELD_NO_CATCH_1) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_OUTFIELDER_NO_CATCH_PHASE1_PRESET_1);
        return;
    }

    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_OUTFIELDER_NO_CATCH_PHASE1);

    if (presetLocation == 2 || presetLocation == 4) {
        g_Fielders[fielderIndex].presetLocationCategory = 1;
    }
    if (presetLocation == 3 || presetLocation == 5) {
        g_Fielders[fielderIndex].presetLocationCategory = 3;
    }
    if (presetLocation == 6 || presetLocation == 7) {
        g_Fielders[fielderIndex].presetLocationCategory = 2;
    }
}

// .text:0x00049F3C size:0x4 mapped:0x80688FD0
#pragma dont_inline on // the compiler would drop the calls to this empty function
void updateFielderValuesSubFunction3_empty(void) {
    return;
}
#pragma dont_inline reset

// .text:0x00049EA8 size:0x94 mapped:0x80688F3C
void sendFielderToPresetPosition(int fielderIndex) {
    InMemFielder* fielder;

    if (g_FieldingLogic.fielderAutoMovementCode[fielderIndex] == FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT) {
        return;
    }

    g_Fielders[fielderIndex].locationResponsibleForCovering = COVER_LOCATION_PRESET_POSITION;
    if (fielderIndex != FIELDING_POSITION_NONE) {
        fielder = &g_Fielders[fielderIndex];
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_INFIELD_SUPPORT);
    }
    g_Fielders[fielderIndex].fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    g_Fielders[fielderIndex].presetLocationCategory = -1;
}

// .text:0x00049C18 size:0x290 mapped:0x80688CAC
void autoMovement24_goTowardsHitBall_humanTeam(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int result;
    VecXYZ dropSpot;
    f32 x;
    f32 z;

    result = updateFielderPositionAndVelocityForSpecialActions(fielderIndex);
    switch (result) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_NOT_STARTED) {
            setSecondaryFielderToBe12mFromDropSpotToSupport(fielderIndex, &dropSpot);
            z = dropSpot.z;
            x = dropSpot.x;

            setFielderAutoCoords(fielderIndex, x, z);
            fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_TRACKING;
        }

        if (fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_TRACKING) {
            setFielderVelocity(fielderIndex);
            secondaryOutfielderWhenToStopMoving(fielderIndex);
        }
        break;
    }

    if (g_Ball.ballState != BALL_STATE_HIT && g_Ball.ballState != BALL_STATE_LOOSE) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);

        if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
            fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_3;
        } else {
            fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_2;
        }
    }
}

// .text:0x000499C4 size:0x254 mapped:0x80688A58
void setSecondaryFielderToBe12mFromDropSpotToSupport(int fielderIndex, VecXYZ* out) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int secondaryFielder = g_FieldingLogic.selectedFielder;
    InMemFielder* secondary;
    int diff;
    int targetFrame;
    int frame;
    f32 threshold;
    f32 dist;
    f32 x, z;
    f32 scale;

    out->y = 0.0f;

    if (g_FieldingLogic.secondaryFielder >= 0) {
        secondaryFielder = g_FieldingLogic.secondaryFielder;
    }

    targetFrame = 0;
    secondary = &g_Fielders[secondaryFielder];
    diff = secondary->framesToGetToBallLandingSpot - g_Ball.framesSinceHit;
    if (diff > 0) {
        threshold = g_Ball.physicsSubstruct.futureCoordsAndDist[diff].dist + fielderActionConstants[VIDEO_RATE][0];
        for (frame = diff + 1; frame < 360; frame += 3) {
            if (threshold < g_Ball.physicsSubstruct.futureCoordsAndDist[diff].dist) {
                break;
            }
        }
        if (frame < 360) {
            targetFrame = frame;
        }
    }

    if (targetFrame == 0) {
        diff = fielder->framesToGetToBallLandingSpot - g_Ball.framesSinceHit;
        if (diff <= 0) {
            frame = 90;
        } else if (diff >= 360) {
            frame = 359;
        } else {
            frame = diff;
        }

        dist = dolsqrtf2(SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x) +
                         SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z));

        x = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x / dist;
        z = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z / dist;
        scale = dist + fielderActionConstants[VIDEO_RATE][0];
        out->x = x * scale;
        out->z = z * scale;
    } else {
        out->x = g_Ball.physicsSubstruct.futureCoordsAndDist[targetFrame].pos.x;
        out->z = g_Ball.physicsSubstruct.futureCoordsAndDist[targetFrame].pos.z;
    }
}

// .text:0x000494F4 size:0x4D0 mapped:0x80688588
void secondaryOutfielderWhenToStopMoving(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;
    f32 dist;
    f32 normX;
    f32 normZ;
    f32 intendedX;
    f32 intendedZ;

    do {
        if (g_Ball.pauseBallMovementWhenInPlant) {
            dx = g_Ball.ballPosition.x - fielder->pos.x;
            dz = g_Ball.ballPosition.z - fielder->pos.z;
            dist = dolsqrtf2(dx * dx + dz * dz);

            if (dist < fielderActionConstants[VIDEO_RATE][37]) {
                break;
            }

            normX = dx / dist;
            normZ = dz / dist;
            intendedX = fielder->pos.x + (fielderActionConstants[VIDEO_RATE][36] - 1.0f) * normX;
            intendedZ = fielder->pos.z + (fielderActionConstants[VIDEO_RATE][36] - 1.0f) * normZ;
            setFielderAutoCoords(fielderIndex, intendedX, intendedZ);
        }

        if (g_Ball.hitWallInd) {
            if (fielder->distanceFromBall < fielderActionConstants[VIDEO_RATE][1]) {
                break;
            }
        } else {
            f32 dxSq;
            f32 dzSq;

            dx = g_Ball.ballPosition.x - g_Ball.ballWillHitWallPos.x;
            dz = g_Ball.ballPosition.z - g_Ball.ballWillHitWallPos.z;
            dxSq = dx * dx;
            dzSq = dz * dz;
            dist = dolsqrtf2(dxSq + dzSq);

            if (dist < fielderActionConstants[VIDEO_RATE][2] && fielder->groundDistanceFromBall < fielderActionConstants[VIDEO_RATE][3]) {
                break;
            }
        }

        if (g_Ball.hitTrajectory == HIT_TRAJECTORY_FLY && fielder->groundDistanceFromBall < fielderActionConstants[VIDEO_RATE][3]) {
            break;
        }

        return;
    } while (0);

    stopFielderAtCurrentPosition(fielderIndex);
}

/* ============================================================================
 * Auto-movement: cutoffs and relays
 * Cutoff placement and timing, and fielders lining up to intercept a thrown ball.
 * ============================================================================ */

// .text:0x00048A54 size:0xAA0 mapped:0x80687AE8
void autoMovement11_cutoff_setInitialLocation(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 x;
    f32 z;

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }
    if (fielder->catchAnimation != CATCH_ANIMATION_NONE) {
        return;
    }

    fielder->baseCuttoffIsTargeting = getCutoffTargetBase();

    if (g_FieldingLogic.cutoffFielderIndex < 0) {
        if (setCutoffLocationToStandAt(fielderIndex, &x, &z) == FALSE) {
            return;
        }

        setFielderAutoCoords(fielderIndex, x, z);
        g_FieldingLogic.cutoffFielderIndex = fielderIndex;
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_CUTOFF_ADJUST);

        autoMovement5(fielderIndex);

        if (g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] != fielderIndex &&
            fielder->locationResponsibleForCovering < 0) {
            return;
        }

        releaseCoverAssignment(fielderIndex);
    } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        g_Fielders[fielderIndex].writeOnly_stopReason = 4;
    } else {
        f32 dx;
        f32 dz;
        f32 dxSq;
        f32 dzSq;
        f32 candidateDist;
        s16 oldCutoffIdx;

        if (setCutoffLocationToStandAt(fielderIndex, &x, &z) == FALSE) {
            return;
        }

        dx = x - fielder->pos.x;
        dz = z - fielder->pos.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        candidateDist = dolsqrtf2(dxSq + dzSq);
        oldCutoffIdx = g_FieldingLogic.cutoffFielderIndex;

        if (candidateDist < g_Fielders[oldCutoffIdx].distanceFromAutoLocation) {
            if (g_Ball.fielderWBallIndex != oldCutoffIdx) {
                setFielderAutoMovementIfValid(oldCutoffIdx, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                g_Fielders[g_FieldingLogic.cutoffFielderIndex].writeOnly_stopReason = 4;
            }

            g_Fielders[g_FieldingLogic.cutoffFielderIndex].locationResponsibleForCovering = COVER_LOCATION_NONE;
            g_Fielders[g_FieldingLogic.cutoffFielderIndex].coverRole = COVER_ROLE_NONE;

            setFielderAutoCoords(fielderIndex, x, z);
            g_FieldingLogic.cutoffFielderIndex = fielderIndex;
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_CUTOFF_ADJUST);

            autoMovement5(fielderIndex);

            if (g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] != fielderIndex &&
                fielder->locationResponsibleForCovering < 0) {
                return;
            }

            releaseCoverAssignment(fielderIndex);
        } else {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            g_Fielders[fielderIndex].writeOnly_stopReason = 4;
        }
    }
}

// .text:0x00048480 size:0x5D4 mapped:0x80687514
void autoMovement5(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int result;
    int targetBase;
    f32 z;
    f32 x;

    result = updateFielderPositionAndVelocityForSpecialActions(fielderIndex);
    switch (result) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
            checkIfCutoffIsntAtThrowDestination(fielderIndex);
            checkForBufferedThrow();
        } else if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
            targetBase = getCutoffTargetBase();

            if (targetBase != -1) {
                fielder->baseCuttoffIsTargeting = targetBase;
                if (setCutoffLocationToStandAt(fielderIndex, &x, &z) != 0) {
                    setFielderAutoCoords(fielderIndex, x, z);
                }
            }
            setFielderVelocity(fielderIndex);
        }

        if (0.0f != fielder->currentVelocity) {
            fielder->numFramesToGetToAutoLocation =
                fielder->distanceFromAutoLocation / fielder->currentVelocity;
        }
        break;
    }

    if (g_Ball.ballState != BALL_STATE_HIT && g_FieldingLogic.locationThrownTo != COVER_LOCATION_CUTOFF &&
        g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
        fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
        fielder->coverRole = COVER_ROLE_NONE;
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    } else if (g_Ball.ballState == BALL_STATE_HELD &&
               g_Fielders[g_Ball.fielderWBallIndex].distanceToBases[fielder->baseCuttoffIsTargeting] <
                   DEMO_VALUE(20.0f, 15.0f) &&
               g_FieldingLogic.locationThrownTo != COVER_LOCATION_CUTOFF) {
        demoteCutoffToInfieldSupport(fielderIndex);
#if VERSION >= VERSION_JP // the demos have no wait before a new cutoff
        g_FieldingLogic.cutoffReassignCooldown = 90;
#endif
    } else if (g_Ball.ballState == BALL_STATE_THROWN && g_FieldingLogic.locationThrownTo != COVER_LOCATION_CUTOFF) {
        demoteCutoffToInfieldSupport(fielderIndex);
    }

    if (g_Ball.fielderBeingThrownTo == fielderIndex) {
        checkForAndHandleLooseBalls();
    }
}

// .text:0x000483CC size:0xB4 mapped:0x80687460
void demoteCutoffToInfieldSupport(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    fielder->locationResponsibleForCovering = setFielderLocToBeNearBase(fielderIndex);
    fielder->coverRole = COVER_ROLE_SUPPORT;

    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_INFIELD_SUPPORT);

    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
}

// .text:0x000480B8 size:0x314 mapped:0x8068714C
void retargetCutoffLocation(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int baseToTarget = getCutoffTargetBase();

    if (baseToTarget != -1) {
        f32 x;
        f32 z;

        fielder->baseCuttoffIsTargeting = baseToTarget;
        if (setCutoffLocationToStandAt(fielderIndex, &x, &z)) {
            setFielderAutoCoords(fielderIndex, x, z);
        }
    }
}

// .text:0x00047778 size:0x940 mapped:0x8068680C
void setInitialFielderMovements_cutoffs(void) {
    u8 secondBaseCode;
    u8 shortstopCode;

    if (!(g_Ball.hitPlayType == HIT_PLAY_TYPE_OUTFIELD || g_Ball.hitPlayType == HIT_PLAY_TYPE_DEEP_OUTFIELD || g_Ball.hitPlayType == HIT_PLAY_TYPE_FOUL_DEEP)) {
        return;
    }

    secondBaseCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SECOND_BASE];
    if (secondBaseCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || secondBaseCode == FIELDER_MOVEMENT_CODE_SELECTED || secondBaseCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
        if (g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering != COVER_LOCATION_NONE) {
            g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
            g_Fielders[FIELDING_POSITION_SECOND_BASE].coverRole = COVER_ROLE_SUPPORT;
        } else {
            g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
            g_Fielders[FIELDING_POSITION_SHORTSTOP].coverRole = COVER_ROLE_SUPPORT;
            if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SHORTSTOP] == FIELDER_MOVEMENT_CODE_NONE) {
                setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_CUTOFF);
            }
        }
    } else {
        shortstopCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SHORTSTOP];
        if (shortstopCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || shortstopCode == FIELDER_MOVEMENT_CODE_SELECTED || shortstopCode == FIELDER_MOVEMENT_CODE_TRACK_BALL) {
            if (g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering != COVER_LOCATION_NONE) {
                g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
                g_Fielders[FIELDING_POSITION_SHORTSTOP].coverRole = COVER_ROLE_SUPPORT;
            } else {
                g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
                g_Fielders[FIELDING_POSITION_SECOND_BASE].coverRole = COVER_ROLE_SUPPORT;
                if (secondBaseCode == FIELDER_MOVEMENT_CODE_NONE) {
                    setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_CUTOFF);
                }
            }
        } else if (g_Ball.Hit_HorizontalAngle < ANGLE4K(90)) {
            u8 firstBaseCode;
            if (g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering == COVER_LOCATION_FIRST &&
                ((firstBaseCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_FIRST_BASE]) == FIELDER_MOVEMENT_CODE_GO_TO_BALL ||
                 firstBaseCode == FIELDER_MOVEMENT_CODE_SELECTED || firstBaseCode == FIELDER_MOVEMENT_CODE_TRACK_BALL)) {
                g_Fielders[FIELDING_POSITION_FIRST_BASE].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
                g_Fielders[FIELDING_POSITION_FIRST_BASE].coverRole = COVER_ROLE_SUPPORT;
            } else {
                g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
                g_Fielders[FIELDING_POSITION_SECOND_BASE].coverRole = COVER_ROLE_SUPPORT;
                if (secondBaseCode == FIELDER_MOVEMENT_CODE_NONE) {
                    setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_CUTOFF);
                }
            }
        } else {
            u8 thirdBaseCode;
            if (g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering == COVER_LOCATION_THIRD &&
                ((thirdBaseCode = g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_THIRD_BASE]) == FIELDER_MOVEMENT_CODE_GO_TO_BALL ||
                 thirdBaseCode == FIELDER_MOVEMENT_CODE_SELECTED || thirdBaseCode == FIELDER_MOVEMENT_CODE_TRACK_BALL)) {
                g_Fielders[FIELDING_POSITION_THIRD_BASE].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
                g_Fielders[FIELDING_POSITION_THIRD_BASE].coverRole = COVER_ROLE_SUPPORT;
            } else {
                g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_CUTOFF;
                g_Fielders[FIELDING_POSITION_SHORTSTOP].coverRole = COVER_ROLE_SUPPORT;
                if (shortstopCode == FIELDER_MOVEMENT_CODE_NONE) {
                    setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_CUTOFF);
                }
            }
        }
    }

    if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_PITCHER] == FIELDER_MOVEMENT_CODE_NONE) {
        InMemFielder* fielder = &g_Fielders[FIELDING_POSITION_PITCHER];
        sAng angle = g_Ball.Hit_HorizontalAngle;

        fielder->locationResponsibleForCovering = COVER_LOCATION_PITCHER_BACKUP;

        if (angle < 0x320) {
            fielderTrackingBall_applyIntendedLocation(fielder, 6.0f, 16.0f, FALSE);
        } else if (angle < ANGLE4K(90)) {
            fielderTrackingBall_applyIntendedLocation(fielder, 3.0f, 21.0f, FALSE);
        } else if (angle < 0x4e0) {
            fielderTrackingBall_applyIntendedLocation(fielder, -3.0f, 21.0f, FALSE);
        } else {
            fielderTrackingBall_applyIntendedLocation(fielder, -6.0f, 16.0f, FALSE);
        }

        setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_INFIELD_SUPPORT);
    }
}

// .text:0x00047628 size:0x150 mapped:0x806866BC
int getCutoffTargetBase(void) {
    int i;
    InMemRunnerType* runner = &g_Runners[3];

    for (i = 3; i >= 0; runner--, i--) {
        if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD) {
            continue;
        }
        if (runner->fractionalBasesRan >= 3.7f &&
            runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
            runner->tagUpStatus != TAG_UP_TYPE_MUST_RETURN) {
            continue;
        }
        {
            InMemRunnerType* r = &g_Runners[i];
            f32 fractionalBasesRan = r->fractionalBasesRan;

            if (fractionalBasesRan >= 3.0f) {
                return BASE_HOME;
            }
            if (r->tagUpStatus == TAG_UP_TYPE_MUST_RETURN && r->percentTowardsNextBase >= 0.7f) {
                return r->startingBase_baseAchieved;
            }
            if (fractionalBasesRan >= 2.0f) {
                if (fractionalBasesRan >= 2.7f) {
                    if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                        return BASE_HOME;
                    }
                }
                return BASE_THIRD;
            } else {
                if (fractionalBasesRan >= 1.7f) {
                    if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                        return BASE_THIRD;
                    }
                }
                return BASE_SECOND;
            }
        }
    }
    return 4;
}

/* The same computation as estimateBallSpotForCutoff_outOfLine. The original inlines this copy into
 * setCutoffLocationToStandAt but keeps estimateBallSpotForCutoff_outOfLine as a separate function. */
static inline void estimateBallSpotForCutoff(f32* outX, f32* outZ) {
    InMemFielder* fielder = &g_Fielders[g_FieldingLogic.selectedFielder];
    f32 dx, dz;
    f32 magnitude;
    f32 sqx, sqz;

#ifndef __MWERKS__
    if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_NONE) { // BUG: -1 reads the runners, which come before g_Fielders on the console
        fielder = (InMemFielder*)((u8*)g_Runners + sizeof(g_Runners) - sizeof(InMemFielder));
    }
#endif

    if (g_Ball.fielderWBallIndex >= 0) {
        *outX = g_Ball.ballPosition.x;
        *outZ = g_Ball.ballPosition.z;
    } else if (g_Ball.ballState == BALL_STATE_THROWN) {
        *outX = g_Ball.throwStartingLocation.x;
        *outZ = g_Ball.deadballLastLoc.x;
    } else if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        *outX = g_Fielders[g_Ball.fielderAboutToGetBall_hasBall].pos.x;
        *outZ = g_Fielders[g_Ball.fielderAboutToGetBall_hasBall].pos.z;
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        *outX = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        *outZ = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
    } else {
        dx = g_Ball.ballPosition.x - fielder->pos.x;
        dz = g_Ball.ballPosition.z - fielder->pos.z;
        sqx = dx * dx;
        sqz = dz * dz;
        magnitude = dolsqrtf2(sqx + sqz);

        if (0.0f == magnitude) {
            *outX = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            *outZ = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        } else if (g_Ball.ballVelocity <= 0.01f) {
            *outX = g_Ball.ballPosition.x;
            *outZ = g_Ball.ballPosition.z;
        } else {
            f32 t = magnitude / g_Ball.ballVelocity;
            *outX = g_Ball.physicsSubstruct.velocity.x * t + g_Ball.ballPosition.x;
            *outZ = g_Ball.physicsSubstruct.velocity.z * t + g_Ball.ballPosition.z;
        }
    }
}

// .text:0x00046E08 size:0x820 mapped:0x80685E9C
int setCutoffLocationToStandAt(int fielderIndex, f32* outX, f32* outZ) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    BOOL found = FALSE;
    f32 x;
    f32 z;
    f32 dist;
    s16 idx;
    f32 baseX;
    f32 baseZ;
    int i;

    if (fielder->AI_Ind != 0) {
        if (!estimateBallSpotForCutoffAI(&x, &z)) {
            return FALSE;
        }
    } else {
        estimateBallSpotForCutoff(&x, &z);
    }

    idx = fielder->baseCuttoffIsTargeting;
    baseX = base_MoundCoordinates[idx].x;
    baseZ = base_MoundCoordinates[idx].z;

    switch (idx) {
    case COVER_LOCATION_HOME: {
        f32 mag;

        *outX = 4.0f * (x / 9.0f);
        *outZ = 4.0f * (z / 9.0f);

        mag = dolsqrtf2((*outX) * (*outX) + (*outZ) * (*outZ));
        if (mag > 58.0f) {
            f32 ratio = mag / 58.0f;
            if (ratio > 1.0f) {
                *outX /= ratio;
                *outZ /= ratio;
            }
        }
        break;
    }
    case COVER_LOCATION_FIRST:
        *outX = baseX + (x - baseX) / 2.0f;
        *outZ = baseZ + (z - baseZ) / 2.0f;
        break;
    case COVER_LOCATION_SECOND:
        *outX = baseX + (x - baseX) / 4.0f;
        *outZ = baseZ + (z - baseZ) / 4.0f;
        break;
    case COVER_LOCATION_THIRD:
        if (fielder->playerAngleFromHome < 0x480) {
            *outX = baseX + (x - baseX) / 2.0f;
            *outZ = baseZ + (z - baseZ) / 2.0f;
        } else {
            *outX = baseX + (x - baseX) / 3.0f;
            *outZ = baseZ + (z - baseZ) / 3.0f;
        }
        break;
    case COVER_LOCATION_MOUND:
        *outX = baseX + (x - baseX) / 2.5f;
        *outZ = baseZ + (z - baseZ) / 2.5f;
        break;
    default:
        break;
    }

    for (i = 1; i < NUM_BASES; i++) {
        if (*outZ > base_MoundCoordinates[i].z - 5.0f && *outZ < base_MoundCoordinates[i].z + 5.0f &&
            *outX > base_MoundCoordinates[i].x - 5.0f && *outX < base_MoundCoordinates[i].x + 5.0f) {
            found = TRUE;
        }
    }

    if (found) {
        switch (fielder->baseCuttoffIsTargeting) {
        case BASE_HOME:
            *outX = x / 1.5f;
            *outZ = z / 1.5f;
            break;
        case BASE_FIRST:
            *outX = baseX + (x - baseX) / 1.7f;
            *outZ = baseZ + (z - baseZ) / 1.7f;
            break;
        case BASE_SECOND:
            *outX = baseX + (x - baseX) / 3.5f;
            *outZ = baseZ + (z - baseZ) / 3.5f;
            break;
        case BASE_THIRD:
            *outX = baseX + (x - baseX) / 1.7f;
            *outZ = baseZ + (z - baseZ) / 1.7f;
            break;
        case 4:
            *outX = baseX + (x - baseX) / 2.0f;
            *outZ = baseZ + (z - baseZ) / 2.0f;
            break;
        default:
            break;
        }
        return TRUE;
    } else {
        f32 deltaX = *outX - fielder->IntendedLocation.x;
        f32 deltaZ = *outZ - fielder->IntendedLocation.z;
        f32 sqX = deltaX * deltaX;
        f32 sqZ = deltaZ * deltaZ;

        dist = dolsqrtf2(sqX + sqZ);
        if (dist < 5.0f) {
            *outX = fielder->IntendedLocation.x;
            *outZ = fielder->IntendedLocation.z;
        }
        return TRUE;
    }
}

// .text:0x00046ABC size:0x34C mapped:0x80685B50
void checkIfCutoffIsntAtThrowDestination(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 t;
    f32 predX;
    f32 predZ;

    if (g_Ball.framesSinceThrowStarted == 5 && g_Ball.ballVelocity != 0.0f) {
        t = fielder->distanceFromBall / g_Ball.ballVelocity;
        predX = g_Ball.physicsSubstruct.velocity.x * t + g_Ball.ballPosition.x;
        predZ = g_Ball.physicsSubstruct.velocity.z * t + g_Ball.ballPosition.z;

        if (dolsqrtf2((fielder->pos.x - predX) * (fielder->pos.x - predX) +
                        (fielder->pos.z - predZ) * (fielder->pos.z - predZ)) > fielder->hitbox[0]) {
            fielder->playerNeedsToMoveToCatchThrowInd = 1;
            setFielderAutoCoords(fielderIndex, predX, predZ);
        }
    }

    setFielderVelocity(fielderIndex);

    if (fielder->playerNeedsToMoveToCatchThrowInd != 0) {
        if (fielder->currentVelocity == 0.0f) {
            fielder->playerNeedsToMoveToCatchThrowInd = 0;
        }
    }

    if (g_Ball.fielderBeingThrownTo == fielderIndex) {
        checkForAndHandleLooseBalls();
    }
}

// .text:0x000468DC size:0x1E0 mapped:0x80685970
s32 estimateBallSpotForCutoffAI(f32* outX, f32* outZ) {
    if (g_Ball.fielderWBallIndex >= 0) {
        *outX = g_Ball.ballPosition.x;
        *outZ = g_Ball.ballPosition.z;
    } else if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        *outX = g_Fielders[g_Ball.fielderAboutToGetBall_hasBall].IntendedLocation.x;
        *outZ = g_Fielders[g_Ball.fielderAboutToGetBall_hasBall].IntendedLocation.z;
    } else if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_CENTER_FIELD] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
        if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_RIGHT_FIELD] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
            if (g_Fielders[FIELDING_POSITION_CENTER_FIELD].numFramesToGetToAutoLocation == -1 || g_Fielders[FIELDING_POSITION_RIGHT_FIELD].numFramesToGetToAutoLocation == -1) return 0;
            if (g_Fielders[FIELDING_POSITION_CENTER_FIELD].numFramesToGetToAutoLocation < g_Fielders[FIELDING_POSITION_RIGHT_FIELD].numFramesToGetToAutoLocation) {
                *outX = g_Fielders[FIELDING_POSITION_CENTER_FIELD].IntendedLocation.x;
                *outZ = g_Fielders[FIELDING_POSITION_CENTER_FIELD].IntendedLocation.z;
            } else {
                *outX = g_Fielders[FIELDING_POSITION_RIGHT_FIELD].IntendedLocation.x;
                *outZ = g_Fielders[FIELDING_POSITION_RIGHT_FIELD].IntendedLocation.z;
            }
        } else if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_LEFT_FIELD] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
            if (g_Fielders[FIELDING_POSITION_CENTER_FIELD].numFramesToGetToAutoLocation == -1 || g_Fielders[FIELDING_POSITION_LEFT_FIELD].numFramesToGetToAutoLocation == -1) return 0;
            if (g_Fielders[FIELDING_POSITION_CENTER_FIELD].numFramesToGetToAutoLocation < g_Fielders[FIELDING_POSITION_LEFT_FIELD].numFramesToGetToAutoLocation) {
                *outX = g_Fielders[FIELDING_POSITION_CENTER_FIELD].IntendedLocation.x;
                *outZ = g_Fielders[FIELDING_POSITION_CENTER_FIELD].IntendedLocation.z;
            } else {
                *outX = g_Fielders[FIELDING_POSITION_LEFT_FIELD].IntendedLocation.x;
                *outZ = g_Fielders[FIELDING_POSITION_LEFT_FIELD].IntendedLocation.z;
            }
        } else {
            if (g_Fielders[FIELDING_POSITION_CENTER_FIELD].numFramesToGetToAutoLocation == -1) return 0;
            *outX = g_Fielders[FIELDING_POSITION_CENTER_FIELD].IntendedLocation.x;
            *outZ = g_Fielders[FIELDING_POSITION_CENTER_FIELD].IntendedLocation.z;
        }
    } else if (g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_RIGHT_FIELD] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
        if (g_Fielders[FIELDING_POSITION_RIGHT_FIELD].numFramesToGetToAutoLocation == -1) return 0;
        *outX = g_Fielders[FIELDING_POSITION_RIGHT_FIELD].IntendedLocation.x;
        *outZ = g_Fielders[FIELDING_POSITION_RIGHT_FIELD].IntendedLocation.z;
    } else {
        if (g_Fielders[FIELDING_POSITION_LEFT_FIELD].numFramesToGetToAutoLocation == -1) return 0;
        *outX = g_Fielders[FIELDING_POSITION_LEFT_FIELD].IntendedLocation.x;
        *outZ = g_Fielders[FIELDING_POSITION_LEFT_FIELD].IntendedLocation.z;
    }
    return 1;
}

// .text:0x00046688 size:0x254 mapped:0x8068571C
s32 estimateBallSpotForCutoff_outOfLine(f32* outX, f32* outZ) {
    InMemFielder* fielder = &g_Fielders[g_FieldingLogic.selectedFielder];
    f32 dx, dz;
    f32 magnitude;
    f32 sqx, sqz;

#ifndef __MWERKS__
    if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_NONE) { // BUG: -1 reads the runners, which come before g_Fielders on the console
        fielder = (InMemFielder*)((u8*)g_Runners + sizeof(g_Runners) - sizeof(InMemFielder));
    }
#endif

    if (g_Ball.fielderWBallIndex >= 0) {
        *outX = g_Ball.ballPosition.x;
        *outZ = g_Ball.ballPosition.z;
    } else if (g_Ball.ballState == BALL_STATE_THROWN) {
        *outX = g_Ball.throwStartingLocation.x;
        *outZ = g_Ball.deadballLastLoc.x;
    } else if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        *outX = g_Fielders[g_Ball.fielderAboutToGetBall_hasBall].pos.x;
        *outZ = g_Fielders[g_Ball.fielderAboutToGetBall_hasBall].pos.z;
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        *outX = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        *outZ = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
    } else {
        dx = g_Ball.ballPosition.x - fielder->pos.x;
        dz = g_Ball.ballPosition.z - fielder->pos.z;
        sqx = dx * dx;
        sqz = dz * dz;
        magnitude = dolsqrtf2(sqx + sqz);

        if (0.0f == magnitude) {
            *outX = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            *outZ = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        } else if (g_Ball.ballVelocity <= 0.01f) {
            *outX = g_Ball.ballPosition.x;
            *outZ = g_Ball.ballPosition.z;
        } else {
            f32 t = magnitude / g_Ball.ballVelocity;
            *outX = g_Ball.physicsSubstruct.velocity.x * t + g_Ball.ballPosition.x;
            *outZ = g_Ball.physicsSubstruct.velocity.z * t + g_Ball.ballPosition.z;
        }
    }

    return 1;
}

// .text:0x00045E98 size:0x7F0 mapped:0x80684F2C
void fielding_assignCutoffFielder(void) {
    s16 cutoffFielderIndex;
    BOOL needsCutoff;
    int pos;
    int count;
    int candidates[3];
    int bestCandidate;
    f32 bestDist;
    int j;

    needsCutoff = FALSE;
#if VERSION >= VERSION_JP // the demos have no wait before a new cutoff
    if (g_FieldingLogic.cutoffReassignCooldown != 0) {
        g_FieldingLogic.cutoffReassignCooldown--;
    }
#endif

    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
        return;
    }

    if (g_Ball.fielderWBallIndex == g_FieldingLogic.cutoffFielderIndex) {
        g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    }

    cutoffFielderIndex = g_FieldingLogic.cutoffFielderIndex;
    if (cutoffFielderIndex == FIELDING_POSITION_NONE) {
        if (g_FieldingLogic.locationThrownTo >= 0) {
            return;
        }

        for (pos = FIELDING_POSITION_PITCHER; pos < FIELDING_POSITION_LEFT_FIELD; pos++) {
            if (g_Fielders[pos].locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
                if (!(g_Fielders[pos].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI ||
                      (u8)(g_Fielders[pos].autoMovementFunctionIndex - AUTO_MOVEMENT_GO_TO_BALL_HUMAN) <= 1 ||
#if VERSION >= VERSION_JP // in the demos a cutoff man who stands still keeps the job
                      (u8)(g_Fielders[pos].autoMovementFunctionIndex - AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER) <= 2 || g_Fielders[pos].autoMovementFunctionIndex == AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS ||
                      g_Fielders[pos].autoMovementFunctionIndex == AUTO_MOVEMENT_STAY_STILL)) {
#else
                      (u8)(g_Fielders[pos].autoMovementFunctionIndex - AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER) <= 1 ||
                      g_Fielders[pos].autoMovementFunctionIndex == AUTO_MOVEMENT_INITIAL_TERTIARY_FIELDER)) {
#endif
                    return;
                }
                g_Fielders[pos].locationResponsibleForCovering = COVER_LOCATION_NONE;
            }
        }

        if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID) {
            needsCutoff = TRUE;
        } else {
            if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
                return;
            }
            if (g_Ball.fielderWBallIndex >= 0) {
                return;
            }
            if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
                needsCutoff = TRUE;
            }

            for (pos = FIELDING_POSITION_PITCHER; pos < FIELDING_POSITION_LEFT_FIELD; pos++) {
                if (g_FieldingLogic.fielderAutoMovementCode[pos] == FIELDER_MOVEMENT_CODE_GO_TO_BALL || g_FieldingLogic.fielderAutoMovementCode[pos] == FIELDER_MOVEMENT_CODE_SELECTED) {
                    break;
                }
            }
            if (pos == FIELDING_POSITION_LEFT_FIELD) {
                for (pos = FIELDING_POSITION_LEFT_FIELD; pos <= FIELDING_POSITION_RIGHT_FIELD; pos++) {
                    if (g_FieldingLogic.fielderAutoMovementCode[pos] == FIELDER_MOVEMENT_CODE_GO_TO_BALL || g_FieldingLogic.fielderAutoMovementCode[pos] == FIELDER_MOVEMENT_CODE_SELECTED) {
                        break;
                    }
                }
                if (pos <= FIELDING_POSITION_RIGHT_FIELD) {
                    needsCutoff = TRUE;
                }
            }
        }

        if (needsCutoff == FALSE) {
            return;
        }
#if VERSION >= VERSION_JP // the demos have no wait before a new cutoff
        if (g_FieldingLogic.cutoffReassignCooldown != 0) {
            return;
        }
#endif

        count = 0;
        candidates[2] = FIELDING_POSITION_NONE;
        candidates[1] = FIELDING_POSITION_NONE;
        candidates[0] = FIELDING_POSITION_NONE;
        bestDist = 0.0f;
        for (pos = FIELDING_POSITION_FIRST_BASE; pos < FIELDING_POSITION_LEFT_FIELD; pos++) {
            u8 movementCode = g_FieldingLogic.fielderAutoMovementCode[pos];
            if ((movementCode == FIELDER_MOVEMENT_CODE_NONE || movementCode == FIELDER_MOVEMENT_CODE_STOPPED || movementCode == FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT) && g_Fielders[pos].animatingActionInd == 0) {
                candidates[count] = pos;
                count++;
            }
            if (count == 3) {
                break;
            }
        }
        if (count <= 0) {
            return;
        }

        {
            f32 projX = 40.0f * g_Ball.ballPosition.x / g_Ball.ballDistanceFromHome;
            f32 projZ = 40.0f * g_Ball.ballPosition.z / g_Ball.ballDistanceFromHome;

            bestCandidate = candidates[0];
            for (j = 0; j < 3; j++) {
                int cand = candidates[j];
                f32 dx, dz, sqx, sqz, dist;

                if (cand < 0) {
                    continue;
                }
                dx = g_Fielders[cand].pos.x - projX;
                dz = g_Fielders[cand].pos.z - projZ;
                sqx = dx * dx;
                sqz = dz * dz;
                dist = dolsqrtf2(sqx + sqz);
                if (j == 0) {
                    bestDist = dist;
                } else if (dist < bestDist) {
                    bestDist = dist;
                    bestCandidate = candidates[j];
                }
            }
        }

        setFielderAutoMovementIfValid(bestCandidate, AUTO_MOVEMENT_CUTOFF);
#if VERSION >= VERSION_JP // the demos have no wait between cutoff changes

        g_FieldingLogic.FrameCycleCounter_20 = specialFielderActionConstants[VIDEO_RATE].cutoffFrameCycleReset;
#endif
    } else {
        InMemFielder* cutoff;
        f32 targetX;
        f32 targetZ;

#if VERSION >= VERSION_JP // the demos have no wait between cutoff changes
        if (g_FieldingLogic.FrameCycleCounter_20 != 0) {
            return;
        }
#endif

        cutoff = &g_Fielders[cutoffFielderIndex];
        targetX = cutoff->IntendedLocation.x;
        targetZ = cutoff->IntendedLocation.z;
        for (pos = FIELDING_POSITION_FIRST_BASE; pos < FIELDING_POSITION_LEFT_FIELD; pos++) {
            u8 movementCode;
            InMemFielder* cand;
            f32 dx, dz, sqx, sqz, dist;

            if (cutoffFielderIndex == pos) {
                continue;
            }
            movementCode = g_FieldingLogic.fielderAutoMovementCode[pos];
            if (movementCode != FIELDER_MOVEMENT_CODE_NONE && movementCode != FIELDER_MOVEMENT_CODE_STOPPED && movementCode != FIELDER_MOVEMENT_CODE_INFIELD_SUPPORT) {
                continue;
            }
            cand = &g_Fielders[pos];
            if (cand->animatingActionInd != 0) {
                continue;
            }
            dx = targetX - cand->pos.x;
            dz = targetZ - cand->pos.z;
            sqx = dx * dx;
            sqz = dz * dz;
            dist = dolsqrtf2(sqx + sqz);
            if (dist < g_Fielders[g_FieldingLogic.cutoffFielderIndex].distanceFromAutoLocation) {
                setFielderAutoMovementIfValid(pos, AUTO_MOVEMENT_CUTOFF);
#if VERSION >= VERSION_JP // the demos have no wait between cutoff changes
                g_FieldingLogic.FrameCycleCounter_20 = specialFielderActionConstants[VIDEO_RATE].cutoffFrameCycleReset;
#endif
                return;
            }
        }
    }
}

// .text:0x00045B88 size:0x310 mapped:0x80684C1C
void autoMovement25_readyToInterceptThrownBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int result;

    g_FieldingLogic.throwInterceptionTriggered = FALSE;

    if (fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_NOT_STARTED) {
        fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_TRACKING;
        fielder->cutoffWaitingToInterceptThrownBall = TRUE;
        g_FieldingLogic.selectedFielder = fielderIndex;
        setFielderAutoCoordsOnThrowLine(fielderIndex);
    }

    result = updateFielderPositionAndVelocityForSpecialActions(fielderIndex);
    switch (result) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (fielder->cutoffWaitingToInterceptThrownBall != 0) {
            setFielderVelocity(fielderIndex);
            if (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_A) {
                g_FieldingLogic.throwInterceptionTriggered = TRUE;
            }
        }
        break;
    }

    if (g_Ball.ballState != BALL_STATE_THROWN) {
        g_FieldingLogic.interceptThrowFielder = FIELDING_POSITION_NONE;
        fielder->cutoffWaitingToInterceptThrownBall = FALSE;
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
    }
}

// .text:0x0004597C size:0x20C mapped:0x80684A10
void setFielderAutoCoordsOnThrowLine(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXZ out;
    VecXZ throwLine[2];
    VecXZ perpendicularLine[2];
    f32 throwDz;
    f32 throwDx;
    f32 negThrowDz;
    f32 x;
    f32 z;

    throwLine[0].x = g_Ball.ballPosition.x;
    throwLine[0].z = g_Ball.ballPosition.z;
    throwLine[1].x = g_Ball.throwTarget.x;
    throwLine[1].z = g_Ball.throwTarget.z;
    throwDz = throwLine[1].z - throwLine[0].z;
    throwDx = throwLine[1].x - throwLine[0].x;

    perpendicularLine[0].x = fielder->pos.x;
    perpendicularLine[0].z = fielder->pos.z;
    negThrowDz = -throwDz;
    perpendicularLine[1].x = fielder->pos.x + negThrowDz;
    perpendicularLine[1].z = fielder->pos.z + throwDx;

    calculateLineIntersection(&out, throwLine, perpendicularLine);

    x = out.x;
    z = out.z;
    setFielderAutoCoords(fielderIndex, x, z);
}

/* ============================================================================
 * Auto-movement: going after the hit ball
 * Going towards the hit ball and the fielderTrackingBall state machine.
 * ============================================================================ */

// .text:0x00045860 size:0x11C mapped:0x806848F4
void autoMovement3_goTowardsHitBall_AITeam(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_Ball.framesSinceHit < fielder->lockoutDuration) {
        return;
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    fielderTrackingBall_initialVariableSetting(fielderIndex);
    autoMovement2_18_goTowardsBall_phase2(fielderIndex);

    if (fielder->AI_Ind != 0) {
        if (fielderIndex != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI);
        }
    } else if (fielderIndex != FIELDING_POSITION_NONE) {
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_TRACK_BALL);
    }
}

// .text:0x000455B4 size:0x2AC mapped:0x80684648
void autoMovement4_AI_goTowardsHitBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dist;

    if (g_Ball.framesSinceHit < fielder->lockoutDuration) {
        return;
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    fielderTrackingBall_initialVariableSetting(fielderIndex);

    dist = dolsqrtf2(fielder->IntendedLocation.x * fielder->IntendedLocation.x +
                        fielder->IntendedLocation.z * fielder->IntendedLocation.z);
    if (dist > 20.0f) {
        g_Fielders[FIELDING_POSITION_PITCHER].IntendedLocation.x = g_Fielders[FIELDING_POSITION_PITCHER].pos.x;
        g_Fielders[FIELDING_POSITION_PITCHER].IntendedLocation.y = g_Fielders[FIELDING_POSITION_PITCHER].pos.y;
        g_Fielders[FIELDING_POSITION_PITCHER].IntendedLocation.z = g_Fielders[FIELDING_POSITION_PITCHER].pos.z;
        g_Fielders[FIELDING_POSITION_PITCHER].velocityX = 0.0f;
        g_Fielders[FIELDING_POSITION_PITCHER].velocityZ = 0.0f;
        g_Fielders[FIELDING_POSITION_PITCHER].currentVelocity = 0.0f;
        g_Fielders[FIELDING_POSITION_PITCHER].distanceFromAutoLocation = 0.0f;
        if (fielderIndex != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
        }
        return;
    }

    autoMovement2_18_goTowardsBall_phase2(fielderIndex);

    if (fielder->AI_Ind != 0) {
        if (fielderIndex != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI);
        }
    } else if (fielderIndex != FIELDING_POSITION_NONE) {
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_TRACK_BALL);
    }
}

// .text:0x00045394 size:0x220 mapped:0x80684428
void autoMovement2_18_goTowardsBall_phase2(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int result;

    if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_3 && g_Ball.framesSinceHit < CATCHER_WAIT_FRAMES + 100 &&
        fielderIndex == FIELDING_POSITION_CATCHER) {
        return;
    }

    if (g_Ball.framesSinceHit <= 0) {
        return;
    }

    if (fielder->fielderMadeThrow) {
        SATURATING_INCREMENT(fielder->framesSinceThrowWasMade);

        if (fielder->framesSinceThrowWasMade < fielder->const_60) {
            if (g_Ball.ballState == BALL_STATE_HELD) {
                fielder->framesSinceThrowWasMade = fielder->const_60;
            }
            return;
        }

        fielder->framesSinceThrowWasMade = 0;
        fielder->fielderMadeThrow = 0;
    }

    result = updateFielderPositionAndVelocityForSpecialActions(fielderIndex);
    switch (result) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (fielder->animatingActionInd == 0) {
            fielderTrackingBall_updateVariables(fielderIndex);
        }

        if (!g_d_GameSettings.minigamesEnabled) {
            decideWhenToLeaveFunction2_16_18(fielderIndex);
        }

        if (g_d_GameSettings.minigamesEnabled) {
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
                return;
            }
            if (fielderIndex != FIELDING_POSITION_NONE) {
                setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
            return;
        }
        break;
    }

    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        if (fielderIndex != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        }
        return;
    }
    setStandingOnBaseVariables(fielderIndex);
}

// .text:0x000447C4 size:0xBD0 mapped:0x80683858
void fielderTrackingBall_initialVariableSetting(int fielderIndex) {
    // Kept gotos: as an inline with returns this is too large for the compiler to inline.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int framesToWait;
    f32 targetX;
    f32 targetZ;
    f32 dist;
    f32 outX;
    f32 outZ;
    BOOL useLateGameOverride = FALSE;

    framesToWait = fielder->framesToGetToBallLandingSpot - g_Ball.framesSinceHit + 1;
    if (framesToWait < 0) {
        framesToWait *= -1;
    }
    if (framesToWait >= 360) {
        framesToWait = 359;
    }

    targetX = g_Ball.physicsSubstruct.futureCoordsAndDist[framesToWait].pos.x;
    targetZ = g_Ball.physicsSubstruct.futureCoordsAndDist[framesToWait].pos.z;

    if (g_Ball.warioWaluGarlicIsActive) {
        if (g_AiLogic.fielderAIGarlicHitGuess[0]) {
            targetX = g_Ball.peachDaisyStarHitFielderLoc.x;
            targetZ = g_Ball.peachDaisyStarHitFielderLoc.z;
        } else {
            targetX = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            targetZ = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        }
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
    } else if (g_Ball.autoFielderAvoidDropSpotForPeachesStarHit) {
        targetX = g_Ball.peachDaisyStarHitFielderLoc.x;
        targetZ = g_Ball.peachDaisyStarHitFielderLoc.z;
#endif
    }

    if (g_d_GameSettings.minigamesEnabled && fielderIndex >= FIELDING_POSITION_FIRST_BASE) {
        useLateGameOverride = TRUE;
    }

    if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD || useLateGameOverride) {
        dist = dolsqrtf2(targetX * targetX + targetZ * targetZ);

        if (g_Ball.always1_ballWillHitWallInd != 0 && g_Ball.hitStadiumObjectInd == 0) {
            f32 distBallWillHit = dolsqrtf2(g_Ball.ballWillHitWallPos.x * g_Ball.ballWillHitWallPos.x +
                                               g_Ball.ballWillHitWallPos.z * g_Ball.ballWillHitWallPos.z);

            if (g_Ball.wallClearanceLevel >= WALL_CLEARANCE_CLEARS) {
                f32 distFromWallSpot;
                outX = fielder->pos.x - g_Ball.ballWillHitWallPos.x;
                outZ = fielder->pos.z - g_Ball.ballWillHitWallPos.z;
                distFromWallSpot = dolsqrtf2(outX * outX + outZ * outZ);
                outX = outX * (5.0f / distFromWallSpot) + g_Ball.ballWillHitWallPos.x;
                outZ = outZ * (5.0f / distFromWallSpot) + g_Ball.ballWillHitWallPos.z;
                fielder->xPos5mAwayFromBallsCollisionSpotOnWall = outX;
                fielder->zPos5mAwayFromBallsCollisionSpotOnWall = outZ;
                fielderMovement_adjustPlaceToStandForBallBouncingOffWall(fielderIndex, &outX, &outZ);
                fielder->ballTrackingTarget = BALL_TRACKING_TARGET_WALL_REBOUND;
                goto tail;
            }

            if (dist > distBallWillHit) {
                if (fielder->catchStrategy != CATCH_STRATEGY_IN_REACH || (fielder->AI_Ind != 0 && fielder->AILevel3Weak0Powerful >= 3)) {
                    outX = 5.0f * g_Ball.hitWallNormalX + g_Ball.ballWillHitWallPos.x;
                    outZ = 5.0f * g_Ball.hitWallNormalZ + g_Ball.ballWillHitWallPos.z;
                    fielder->xPos5mAwayFromBallsCollisionSpotOnWall = outX;
                    fielder->zPos5mAwayFromBallsCollisionSpotOnWall = outZ;
                    fielderMovement_adjustPlaceToStandForBallBouncingOffWall(fielderIndex, &outX, &outZ);
                    fielder->ballTrackingTarget = BALL_TRACKING_TARGET_WALL_REBOUND;
                } else {
                    outX = g_Ball.ballWillHitWallPos.x;
                    outZ = g_Ball.ballWillHitWallPos.z;
                    fielder->xPos5mAwayFromBallsCollisionSpotOnWall = outX;
                    fielder->zPos5mAwayFromBallsCollisionSpotOnWall = outZ;
                    fielderMovement_adjustPlaceToStandForBallBouncingOffWall(fielderIndex, &outX, &outZ);
                    fielder->ballTrackingTarget = BALL_TRACKING_TARGET_WALL_HIT_SPOT;
                }
                setFielderAutoCoords(fielderIndex, outX, outZ);
                goto tail;
            }
        }

        if (fielder->catchStrategy == CATCH_STRATEGY_AFTER_LANDING || fielder->catchStrategy == CATCH_STRATEGY_TOO_FAR) {
            int wallProximity = outfieldWallProximityZone(dist, g_Ball.ballAngleFromHome);
            if (wallProximity != 0) {
                outX = 5.0f * g_Ball.hitWallNormalX + g_Ball.ballWillHitWallPos.x;
                outZ = 5.0f * g_Ball.hitWallNormalZ + g_Ball.ballWillHitWallPos.z;
                fielder->xPos5mAwayFromBallsCollisionSpotOnWall = outX;
                fielder->zPos5mAwayFromBallsCollisionSpotOnWall = outZ;
                fielderMovement_adjustPlaceToStandForBallBouncingOffWall(fielderIndex, &outX, &outZ);
                fielder->ballTrackingTarget = BALL_TRACKING_TARGET_WALL_REBOUND;
            } else {
                outX = g_Ball.physicsSubstruct.futureCoordsAndDist[framesToWait + 30].pos.x;
                outZ = g_Ball.physicsSubstruct.futureCoordsAndDist[framesToWait + 30].pos.z;
                fielder->xPos5mAwayFromBallsCollisionSpotOnWall = outX;
                fielder->zPos5mAwayFromBallsCollisionSpotOnWall = outZ;
                fielderMovement_adjustPlaceToStandForBallBouncingOffWall(fielderIndex, &outX, &outZ);
                fielder->ballTrackingTarget = BALL_TRACKING_TARGET_ROLL_CHECK_INTERCEPT;
            }
            setFielderAutoCoords(fielderIndex, outX, outZ);
            goto tail;
        }
    }

    {
        f32 distAlt = dolsqrtf2(targetX * targetX + targetZ * targetZ);
        if (distAlt <= 0.1f) {
            outX = targetX;
            outZ = targetZ;
        } else {
            outX = targetX + 0.5f * (targetX / distAlt);
            outZ = targetZ + 0.5f * (targetZ / distAlt);
        }
    }

    if (!g_Ball.warioWaluGarlicIsActive &&
#if VERSION >= VERSION_JP // the demos make no exception for egg swings
        g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_YOSHI && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_BIRDO &&
#endif
        g_Ball.hitStadiumObjectInd == 0 && g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
        fielderMovement_updateWallBounceApproach(fielderIndex, &outX, &outZ, 0);
    }

    setFielderAutoCoords(fielderIndex, outX, outZ);
    fielder->ballTrackingTarget = BALL_TRACKING_TARGET_LANDING_SPOT;

tail:
    fielder->ballTrackingTargetX = fielder->IntendedLocation.x;
    fielder->ballTrackingTargetZ = fielder->IntendedLocation.z;
    setFielderVelocity(fielderIndex);
    fielder->framesRemainingToGetToLandingSpot = framesToWait;
}

// .text:0x000433E0 size:0x13E4 mapped:0x80682474
void fielderTrackingBall_updateVariables(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 x;
    f32 z;

    if (g_Ball.wallBounceFrames == 3) {
        setIntendedLocToInterceptBall(fielderIndex);
    }

    if (g_Ball.ballVelocity < 0.05f && g_Ball.ballState != BALL_STATE_HIT &&
               g_Ball.ballState != BALL_STATE_HELD) {
        if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
            fielder->ballTrackingTarget = BALL_TRACKING_TARGET_BALL_POS;
        }
    } else if (g_Ball.ballVelocity < 0.1f && g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID &&
               g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_LANDED &&
               g_Ball.AtBat_ContactResult <= BALL_RESULT_TYPE_CAUGHT && fielder->ballTrackingTarget != BALL_TRACKING_TARGET_INTERCEPT &&
               fielder->ballTrackingTarget != BALL_TRACKING_TARGET_BALL_POS) {
        setIntendedLocToInterceptBall(fielderIndex);
    } else if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_3 && g_Ball.framesSinceHit <= 180 &&
               fielderIndex == FIELDING_POSITION_CATCHER && fielder->ballTrackingTarget != BALL_TRACKING_TARGET_INTERCEPT) {
        setIntendedLocToInterceptBall(fielderIndex);
    }

    if (g_Ball.pauseBallMovementWhenInPlant) {
        f32 dist;

        x = g_Ball.ballPosition.x - fielder->pos.x;
        z = g_Ball.ballPosition.z - fielder->pos.z;
        dist = dolsqrtf2(x * x + z * z);

        if (dist < fielderActionConstants[VIDEO_RATE][36]) {
            setFielderAutoCoords(fielderIndex, fielder->pos.x, fielder->pos.z);
        } else {
            x = (x / dist) * (fielderActionConstants[VIDEO_RATE][36] - 1.0f) + fielder->pos.x;
            z = (z / dist) * (fielderActionConstants[VIDEO_RATE][36] - 1.0f) + fielder->pos.z;
            setFielderAutoCoords(fielderIndex, x, z);
        }
    } else if (g_FieldingLogic.letFoulBallDropIfWinningRunOn3rdInd) {
        if (fielder->framesRemainingToGetToLandingSpot > 1) {
            f32 dist = dolsqrtf2(g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x *
                                       g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x +
                                   g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z *
                                       g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z);
            x = g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x +
                0.5f * (g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x / dist);
            z = g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z +
                0.5f * (g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z / dist);
            if (x < 0.0f) {
                x += 10.0f;
            } else {
                x -= 10.0f;
            }
            z += 8.0f;

            setFielderAutoCoords(fielderIndex, x, z);
        }
    } else if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_LANDING_SPOT) {
        if (fielder->framesRemainingToGetToLandingSpot > 1) {
            if (fielder->framesSinceWallReboundChosen != 0) {
                fielderMovement_updateWallBounceApproach(fielderIndex, &x, &z, 1);
                fielder->ballTrackingTargetX = x;
                fielder->ballTrackingTargetZ = z;
            } else {
                f32 dist = dolsqrtf2(g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x *
                                           g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x +
                                       g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z *
                                           g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z);
                x = g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x +
                    0.5f * (g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x / dist);
                z = g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z +
                    0.5f * (g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z / dist);

                if (g_Ball.warioWaluGarlicIsActive) {
                    if (g_AiLogic.fielderAIGarlicHitGuess[0]) {
                        x = g_Ball.peachDaisyStarHitFielderLoc.x;
                        z = g_Ball.peachDaisyStarHitFielderLoc.z;
                    } else {
                        x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
                        z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
                    }
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
                } else if (g_Ball.autoFielderAvoidDropSpotForPeachesStarHit) {
                    x = g_Ball.peachDaisyStarHitFielderLoc.x;
                    z = g_Ball.peachDaisyStarHitFielderLoc.z;
#endif
                }
            }

            setFielderAutoCoords(fielderIndex, x, z);
        } else {
            fielder->ballTrackingTarget = BALL_TRACKING_TARGET_BALL_POS;
        }

        if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD && g_Ball.ballState == BALL_STATE_HIT && fielder->framesRemainingToGetToLandingSpot < -5) {
            setIntendedLocToInterceptBall(fielderIndex);
        }
    } else if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_WALL_HIT_SPOT) {
        fielder->xPos5mAwayFromBallsCollisionSpotOnWall = g_Ball.ballWillHitWallPos.x;
        fielder->zPos5mAwayFromBallsCollisionSpotOnWall = g_Ball.ballWillHitWallPos.z;

        if (fielder->framesSinceWallReboundChosen != 0) {
            fielderMovement_updateWallBounceApproach(fielderIndex, &x, &z, 1);
            setFielderAutoCoords(fielderIndex, x, z);
            fielder->ballTrackingTargetX = x;
            fielder->ballTrackingTargetZ = z;
        } else {
            setFielderAutoCoords(fielderIndex, fielder->xPos5mAwayFromBallsCollisionSpotOnWall,
                                 fielder->zPos5mAwayFromBallsCollisionSpotOnWall);
        }
    } else if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_WALL_REBOUND) {
        updateFielderPosition(fielderIndex);
    } else if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_ROLL_CHECK_INTERCEPT) {
        fielderTrackingBall_checkSwitchToIntercept(fielderIndex);
    } else if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_INTERCEPT) {
        fielderTrackingBall_goToFutureBallPos(fielderIndex);
    } else if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_BALL_POS) {
        fielderTrackingBall_goToContactBallPos(fielderIndex);
    }

    fielder->framesRemainingToGetToLandingSpot -= 1;
    setFielderVelocity(fielderIndex);

    if (fielder->currentVelocity != 0.0f) {
        fielder->numFramesToGetToAutoLocation = (s16)(fielder->distanceFromAutoLocation / fielder->currentVelocity);
    }

    if (fielder->ballTrackingTarget == BALL_TRACKING_TARGET_WALL_HIT_SPOT || fielder->ballTrackingTarget == BALL_TRACKING_TARGET_WALL_REBOUND || fielder->ballTrackingTarget == BALL_TRACKING_TARGET_ROLL_CHECK_INTERCEPT) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            int runningFrames;

            runningFrames = fRunningTimeToDestination(fielderIndex, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                               g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);

            if (g_Ball.framesUntilBallHitsGround > runningFrames) {
                fielder->ballTrackingTarget = BALL_TRACKING_TARGET_LANDING_SPOT;
                fielder->framesRemainingToGetToLandingSpot = g_Ball.framesUntilBallHitsGround - 2;
            }
        }
    }
}

// .text:0x00043038 size:0x3A8 mapped:0x806820CC
void setIntendedLocToInterceptBall(int fielderIndex) {
    // Kept goto: a break needs a second test of frame after the loop, and that test changed the code.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int frame;
    int total = 0;

    fielder->ballTrackingTarget = BALL_TRACKING_TARGET_INTERCEPT;

    frame = 5;
    while (frame <= 120) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 2.5f) {
            frame += 1;
            continue;
        }

        total = fRunningTimeToDestination(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                               g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);
        if (total < frame) {
            fielder->framesRemainingToGetToLandingSpot = frame;
            goto found;
        }

        frame += 5;
    }
    fielder->framesRemainingToGetToLandingSpot = 120;
found: // goto: see the note at the top of this function

    setFielderAutoCoords(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x,
                         g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z);

    if (fielder->framesRemainingToGetToLandingSpot >= 120) {
        fielder->numFramesToGetToAutoLocation = 120;
    } else {
        fielder->numFramesToGetToAutoLocation = total;
    }
}

// .text:0x00042CDC size:0x35C mapped:0x80681D70
void updateFielderPosition(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 outX;
    f32 outZ;
    f32 x5m;
    f32 z5m;

    fielder->xPos5mAwayFromBallsCollisionSpotOnWall = 5.0f * g_Ball.hitWallNormalX + g_Ball.ballWillHitWallPos.x;
    fielder->zPos5mAwayFromBallsCollisionSpotOnWall = 5.0f * g_Ball.hitWallNormalZ + g_Ball.ballWillHitWallPos.z;

    if (fielder->framesSinceWallReboundChosen != 0) {
        fielderMovement_updateWallBounceApproach(fielderIndex, &outX, &outZ, 1);
        setFielderAutoCoords(fielderIndex, outX, outZ);
        fielder->ballTrackingTargetX = outX;
        fielder->ballTrackingTargetZ = outZ;
    } else {
        z5m = fielder->zPos5mAwayFromBallsCollisionSpotOnWall;
        x5m = fielder->xPos5mAwayFromBallsCollisionSpotOnWall;

        setFielderAutoCoords(fielderIndex, x5m, z5m);
    }
}

// .text:0x00042BD0 size:0x10C mapped:0x80681C64
void fielderTrackingBall_checkSwitchToIntercept(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int other;

    if (fielderIndex < FIELDING_POSITION_LEFT_FIELD) {
        return;
    }
    if (g_Ball.ballState != BALL_STATE_HIT) {
        return;
    }

    if (fielder->distanceFromHomePlate < g_Ball.ballDistanceFromHome) {
        setIntendedLocToInterceptBall(fielderIndex);
        return;
    }

    for (other = FIELDING_POSITION_LEFT_FIELD; other < PLAYERS_PER_TEAM; other++) {
        if (other != fielderIndex) {
            if (g_Fielders[other].ballTrackingTarget == BALL_TRACKING_TARGET_ROLL_CHECK_INTERCEPT && g_Fielders[other].numFramesToGetToAutoLocation <= fielder->numFramesToGetToAutoLocation &&
                g_Fielders[other].numFramesToGetToAutoLocation < 90) {
                setIntendedLocToInterceptBall(fielderIndex);
                return;
            }
        }
    }
}

// .text:0x00042A00 size:0x1D0 mapped:0x80681A94
void fielderTrackingBall_goToFutureBallPos(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    setFielderAutoCoords(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.x,
                         g_Ball.physicsSubstruct.futureCoordsAndDist[fielder->framesRemainingToGetToLandingSpot].pos.z);

    if (fielder->framesRemainingToGetToLandingSpot <= 1) {
        fielder->ballTrackingTarget = BALL_TRACKING_TARGET_BALL_POS;
    }
}

// .text:0x00042850 size:0x1B0 mapped:0x806818E4
void fielderTrackingBall_goToContactBallPos(int fielderIndex) {
    setFielderAutoCoords(fielderIndex, g_Ball.ballPosition.x, g_Ball.ballPosition.z);
}

// .text:0x0004207C size:0x7D4 mapped:0x80681110
void decideWhenToLeaveFunction2_16_18(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    InMemFielder* other;
    int i;
    int otherFielderIndex;

    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        if (fielderIndex == FIELDING_POSITION_NONE) {
            return;
        }
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        return;
    }

    if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
        if (g_Ball.ballState == BALL_STATE_LOOSE) {
            if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_OF_SHALLOW) {
                return;
            }
            if (fielderIndex == FIELDING_POSITION_NONE) {
                return;
            }
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_CUTOFF);
            return;
        }

        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
            if (1.0f + fielder->distanceFromHomePlate < g_Ball.ballDistanceFromHome) {
                if (fielderIndex == FIELDING_POSITION_PITCHER) {
                    if (fielderIndex == FIELDING_POSITION_NONE) {
                        return;
                    }
                    setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
                    return;
                } else if (fielderIndex != FIELDING_POSITION_CATCHER) {
                    if (g_Ball.ballZoneAwayFromHome > BALL_ZONE_IF_DIRT) {
                        if (fielderIndex == FIELDING_POSITION_NONE) {
                            return;
                        }
                        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_CUTOFF);
                        return;
                    }

                    if (fielderIndex != FIELDING_POSITION_NONE) {
                        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                    }
                    fielder->writeOnly_stopReason = 4;
                    return;
                }
            }
        }

        if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 40.0f &&
            fielder->distanceFromAutoLocation < 10.0f && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            for (i = FIELDING_POSITION_LEFT_FIELD; i < PLAYERS_PER_TEAM; i++) {
                other = &g_Fielders[i];
                if (other->nonCatchFlyBallStratInd == 0 && other->numFramesToGetToAutoLocation > 0 &&
                    fielder->numFramesToGetToAutoLocation > other->numFramesToGetToAutoLocation - 20) {
                    if (fielder->coverRole == COVER_ROLE_BASE) {
                        if (fielderIndex != FIELDING_POSITION_NONE) {
                            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
                        }
                        g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = fielderIndex;
                        return;
                    } else if (fielder->locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
                        if (fielderIndex == FIELDING_POSITION_NONE) {
                            return;
                        }
                        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_CUTOFF);
                        return;
                    } else {
                        if (fielderIndex != FIELDING_POSITION_NONE) {
                            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                        }
                        fielder->writeOnly_stopReason = 4;
                        return;
                    }
                }
            }
        }

        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            for (i = 0; i < 6; i++) {
                if (i == FIELDING_POSITION_CATCHER) {
                    continue;
                }
                if (10.0f + fielder->distanceFromHomePlate < g_Ball.ballDistanceFromHome) {
                    if (fielder->coverRole == COVER_ROLE_BASE) {
                        if (fielderIndex != FIELDING_POSITION_NONE) {
                            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
                        }
                        g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = fielderIndex;
                        return;
                    } else if (fielder->locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
                        if (fielderIndex == FIELDING_POSITION_NONE) {
                            return;
                        }
                        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_CUTOFF);
                        return;
                    } else {
                        if (fielderIndex != FIELDING_POSITION_NONE) {
                            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                        }
                        fielder->writeOnly_stopReason = 4;
                        return;
                    }
                }
            }
        }
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (i != fielderIndex && g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_GO_TO_BALL &&
            fielder->distanceFromEachFielder[i] < 3.0f) {
            if (fielder->numFramesToGetToAutoLocation < g_Fielders[i].numFramesToGetToAutoLocation) {
                g_Fielders[i].fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_STOP;
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
            } else {
                g_Fielders[i].fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_STOP;
            }
        }
    }

    otherFielderIndex = g_Ball.fielderAboutToGetBall_hasBall;
    if (otherFielderIndex == FIELDING_POSITION_NONE) {
        return;
    }
    if (fielderIndex == otherFielderIndex) {
        return;
    }

    if (fielder->coverRole == COVER_ROLE_BASE) {
        if (fielderIndex != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
        }
        g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = fielderIndex;
        return;
    } else if (fielder->locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
        if (fielderIndex == FIELDING_POSITION_NONE) {
            return;
        }
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_CUTOFF);
        return;
    }

    if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD || fielder->distanceFromHomePlate > g_Fielders[otherFielderIndex].distanceFromHomePlate) {
        if (fielder->AI_Ind != 0) {
            if (fielderIndex == FIELDING_POSITION_NONE) {
                return;
            }
            setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_BACK_UP_BALL);
            return;
        }

        if (fielderIndex == FIELDING_POSITION_NONE) {
            return;
        }
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_TRACK_BALL);
        return;
    }

    if (fielderIndex == FIELDING_POSITION_NONE) {
        return;
    }
    setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
}

/* ============================================================================
 * AI fielding assignments and knockouts
 * AI-team assignments on the first frame after the hit, and knockout handling for fly balls and
 * grounders.
 * ============================================================================ */

// .text:0x00041D78 size:0x304 mapped:0x80680E0C
void fielderAI_ensureSomeoneChasesBall(void) {
    int i;
    BOOL found = FALSE;
    u8 movementCode;
    f32 dx;
    f32 dz;
    f32 dxSq;
    f32 dzSq;
    f32 dist;

    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
        return;
    }
    if (g_Ball.ballState == BALL_STATE_HELD) {
        return;
    }
    if (g_FieldingLogic.bodyCheckResultThisPlay != BODY_CHECK_RESULT_NONE) {
        return;
    }

    if (g_Ball.ballState == BALL_STATE_THROWN) {
        if (g_Ball.framesUntilThrowReachesDest > 0 && g_Ball.fielderBeingThrownTo >= 0) {
            return;
        }

        dx = g_Ball.throwStartingLocation.x - g_Ball.ballPosition.x;
        dz = g_Ball.throwStartingLocation.z - g_Ball.ballPosition.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        dist = dolsqrtf2(dxSq + dzSq);

        if (!(dist > 5.0f + g_Ball.throwDistance)) {
            return;
        }
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        movementCode = g_FieldingLogic.fielderAutoMovementCode[i];
        if (movementCode == FIELDER_MOVEMENT_CODE_GO_TO_BALL || movementCode == FIELDER_MOVEMENT_CODE_HAS_BALL) {
            found = TRUE;
            break;
        }
    }

    if (!found) {
        fielderAI_sendClosestToBall(0);
        return;
    }

    found = FALSE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI ||
            (u8)(g_Fielders[i].autoMovementFunctionIndex - AUTO_MOVEMENT_GO_TO_HIT_BALL) <= 1 || g_Fielders[i].autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_AI) {
            found = TRUE;
            break;
        }
    }

    if (!found) {
        fielderAI_sendClosestToBall(0);
    }
}

#ifndef __MWERKS__
// BUG: setStandingOnBaseVariables releases fielder -1 when nobody is assigned to the base. On the console that is in g_Runners[3], which comes
// before g_Fielders: the location is the upper half of distToNextBase, 0 if that is 0, and the role is the last byte of mashVeloAdjustment.
static void releaseCoverAssignmentOfNobody(void) {
    InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_COUNT - 1];
    union {
        f32 value;
        u32 bits;
    } distance, role;
    s16 loc;

    distance.value = runner->distToNextBase;
    loc = distance.bits >> 16;
    if (loc >= 0 && loc <= COVER_LOCATION_THIRD) {
        if (g_FieldingLogic.fielderAssignedLocationIndex[loc] == FIELDING_POSITION_NONE) {
            g_FieldingLogic.baseCoveredInd[loc] = FALSE;
        }
        distance.bits |= 0xFFFF0000;
        runner->distToNextBase = distance.value;
        role.value = runner->mashVeloAdjustment;
        role.bits &= ~0xFF;
        runner->mashVeloAdjustment = role.value;
    }
}
#endif

static inline void releaseCoverAssignment(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    s16 loc = fielder->locationResponsibleForCovering;

#ifndef __MWERKS__
    if (fielderIndex == FIELDING_POSITION_NONE) {
        releaseCoverAssignmentOfNobody();
        return;
    }
#endif

    if (loc >= 0) {
        if (loc <= COVER_LOCATION_THIRD) {
            if (g_FieldingLogic.fielderAssignedLocationIndex[loc] == fielderIndex) {
                g_FieldingLogic.fielderAssignedLocationIndex[loc] = FIELDING_POSITION_NONE;
                g_FieldingLogic.baseCoveredInd[loc] = FALSE;
            }
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
            fielder->coverRole = COVER_ROLE_NONE;

            if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_COVER_BASE && fielderIndex != FIELDING_POSITION_NONE) {
                setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
        } else if (loc == COVER_LOCATION_MOUND_CUTOFF) {
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = FIELDING_POSITION_NONE;
            fielder->coverRole = COVER_ROLE_NONE;
            g_FieldingLogic.playerAtMoundCutoffLocation = FALSE;

            if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_INFIELD_SUPPORT && fielderIndex != FIELDING_POSITION_NONE) {
                setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
        }
    }
}

// .text:0x0004197C size:0x3FC mapped:0x80680A10
void fielderAI_sendClosestToBall(int mode) {
    InMemFielder* fielder;
    int i;
    f32 bestDist = 999.9f;
    f32 dist;
    int bestFielder; /* never initialised in the original */

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];

        dist = dolsqrtf2(fielderDistSqToPoint(fielder, g_Ball.physicsSubstruct.futureCoordsAndDist[90].pos.x,
                                              g_Ball.physicsSubstruct.futureCoordsAndDist[90].pos.z));

        if (mode == 1 && fielder->fielderReadiness != 0 && fielder->always0_ != 1 &&
            fielder->always0_ != 2 && dist < 3.0f) {
            setFielderAutoMovementIfValid(i, AUTO_MOVEMENT_GO_TO_BALL_AI);
            setIntendedLocToInterceptBall(i);
            return;
        }

        if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_BACK_UP) {
            dist -= 3.0f;
        }

        if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
            if (bestDist > dist - 5.0f) {
                bestDist = dist;
                bestFielder = i;
            }
        } else {
            if (bestDist > dist) {
                bestFielder = i;
                bestDist = dist;
            }
        }
    }

    if (g_Fielders[bestFielder].locationResponsibleForCovering != COVER_LOCATION_HOME) {
        releaseCoverAssignment(bestFielder);
    }

    setFielderAutoMovementIfValid(bestFielder, AUTO_MOVEMENT_GO_TO_BALL_AI);
    setIntendedLocToInterceptBall(bestFielder);
}

// .text:0x000417D4 size:0x1A8 mapped:0x80680868
void stopUnderBallAboveReach(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;
    f32 dxSq;
    f32 dzSq;
    f32 dist;

    dx = g_Ball.physicsSubstruct.futureCoordsAndDist[10].pos.x - fielder->pos.x;
    dz = g_Ball.physicsSubstruct.futureCoordsAndDist[10].pos.z - fielder->pos.z;
    dxSq = dx * dx;
    dzSq = dz * dz;
    dist = dolsqrtf2(dxSq + dzSq);

    if (dist < 0.7f && fielder->catchStrategy == CATCH_STRATEGY_ABOVE_REACH
        && g_Ball.physicsSubstruct.futureCoordsAndDist[10].pos.y > fielder->hitbox[3]) {
        fielder->_0198 = 0;
        g_Fielders[fielderIndex].IntendedLocation.x = fielder->pos.x;
        g_Fielders[fielderIndex].IntendedLocation.y = fielder->pos.y;
        g_Fielders[fielderIndex].IntendedLocation.z = fielder->pos.z;
        g_Fielders[fielderIndex].velocityX = 0.0f;
        g_Fielders[fielderIndex].velocityZ = 0.0f;
        g_Fielders[fielderIndex].currentVelocity = 0.0f;
        g_Fielders[fielderIndex].distanceFromAutoLocation = 0.0f;
    }
}

// .text:0x000411AC size:0x628 mapped:0x80680240
void aITeamFieldingFirstFrameAfterHit(void) {
    int shiftAmt;
    int i;
    s64 catchStrategyMask;
    int angle;
    f32 dx;
    f32 dz;
    f32 dxSq;
    f32 dzSq;

    g_FieldingLogic.letFoulBallDropIfWinningRunOn3rdInd = 0;
    catchStrategyMask = 0;
    if (g_Scores.inningLimit <= g_Scores.Inning && g_Scores.halfInning != 0 &&
        g_Scores.scores[0].total == g_Scores.scores[1].total &&
        g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0 && g_BallsStrikesOuts.storedOuts <= 1 &&
        (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT(RUNNER_SLOT_FROM_THIRD)) != 0 &&
        foul_checkIfFoul(g_Ball.landingSpotLocation.x, g_Ball.landingSpotLocation.z) &&
        !foul_isBallWithin3mFair(g_Ball.landingSpotLocation.x, g_Ball.landingSpotLocation.z) &&
        g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 60.0f) {
        g_FieldingLogic.letFoulBallDropIfWinningRunOn3rdInd = 1;
    }

    for (i = 0, shiftAmt = 0; i < PLAYERS_PER_TEAM; i++, shiftAmt += 3) {
        if (i == FIELDING_POSITION_CATCHER) {
            g_Fielders[i].angleOfFieldersStartingPosition = SANG_ANG_90;
        } else if (g_Fielders[i].pos.x == 0.0f) {
            g_Fielders[i].angleOfFieldersStartingPosition = SANG_ANG_90;
        } else {
            angle = (int)(2048.0f * ATAN2F(g_Fielders[i].pos.z, g_Fielders[i].pos.x) / 3.1415927f);
            if (angle < 0) {
                angle += SANG_ANG_180;
            }
            g_Fielders[i].angleOfFieldersStartingPosition = angle;
        }

        g_Fielders[i].distanceFromHomePlate =
            dolsqrtf2(SQ(g_Fielders[i].pos.x) + SQ(g_Fielders[i].pos.z));

        dx = g_Ball.landingSpotLocation.x - g_Fielders[i].pos.x;
        dz = g_Ball.landingSpotLocation.z - g_Fielders[i].pos.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        g_Fielders[i].distanceFromLandingSpot = dolsqrtf2(dxSq + dzSq);

        if (i == FIELDING_POSITION_CATCHER) {
            setCatcherCatchStrategy_distToLandingSpot(FIELDING_POSITION_CATCHER);
        } else {
            setFielderCatchStrategy_calcFramesToGetToDropSpot(i);
        }

        if (g_Fielders[i].catchStrategy == CATCH_STRATEGY_IN_REACH) {
            catchStrategyMask |= (s64)(4 << shiftAmt);
        } else if (g_Fielders[i].catchStrategy == CATCH_STRATEGY_ABOVE_REACH) {
            catchStrategyMask |= (s64)(2 << shiftAmt);
        } else if (g_Fielders[i].catchStrategy == CATCH_STRATEGY_AFTER_LANDING) {
            catchStrategyMask |= (s64)(1 << shiftAmt);
        }
    }

    if (g_Ball.lineDriveThroughPitcherInd) {
        aITeam_selectInitialFielders_linedriveThroughPitcher();
    } else if (g_Ball.hitSpeedClass == HIT_SPEED_CLASS_FOUL_1B_SIDE || g_Ball.hitSpeedClass == HIT_SPEED_CLASS_FOUL_3B_SIDE) {
        aITeam_selectInitialFielders_foulBall();
    } else if ((catchStrategyMask & 0x3FFFF) == 0) {
        if (g_Ball.maxYOfHit < 4.0f) {
            aITeam_selectInitialFielders_byLandingSpot();
        } else {
            aITeam_selectInitialFielders_outfield();
        }
    } else if ((catchStrategyMask & 0x2DB6D) != 0) {
        aITeam_selectInitialFielders_byLandingSpot();
    } else if ((catchStrategyMask & 0x12480) != 0) {
        aITeam_selectInitialFielders_infielderThenOutfield();
    } else if ((catchStrategyMask & 0x2) != 0) {
        aITeam_selectInitialFielders_byLandingSpot();
    }
}

// .text:0x00040D88 size:0x424 mapped:0x8067FE1C
void aITeam_selectInitialFielders_outfield(void) {
    if (!g_Fielders[FIELDING_POSITION_RIGHT_FIELD].nonCatchFlyBallStratInd && !g_Fielders[FIELDING_POSITION_LEFT_FIELD].nonCatchFlyBallStratInd) {
        InMemFielder *f;

        f = &g_Fielders[FIELDING_POSITION_LEFT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_RIGHT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else if (!g_Fielders[FIELDING_POSITION_RIGHT_FIELD].nonCatchFlyBallStratInd) {
        InMemFielder *f;

        f = &g_Fielders[FIELDING_POSITION_RIGHT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else if (!g_Fielders[FIELDING_POSITION_LEFT_FIELD].nonCatchFlyBallStratInd) {
        InMemFielder *f;

        f = &g_Fielders[FIELDING_POSITION_LEFT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else if (!g_Fielders[FIELDING_POSITION_CENTER_FIELD].nonCatchFlyBallStratInd) {
        InMemFielder *f;

        f = &g_Fielders[FIELDING_POSITION_LEFT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_RIGHT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else if (g_Fielders[FIELDING_POSITION_CENTER_FIELD].angleOfFieldersStartingPosition > g_Ball.Hit_HorizontalAngle) {
        InMemFielder *f;

        f = &g_Fielders[FIELDING_POSITION_RIGHT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else {
        InMemFielder *f;

        f = &g_Fielders[FIELDING_POSITION_LEFT_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    }

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    aITeam_sendCornerOutfieldersToPresets();
}

// .text:0x00040D54 size:0x34 mapped:0x8067FDE8
void aITeam_sendCornerOutfieldersToPresets(void) {
    assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 7);
    assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 6);
}

// .text:0x00040C04 size:0x150 mapped:0x8067FC98
void aITeam_selectInitialFielders_infielderThenOutfield(void) {
    InMemFielder* f = &g_Fielders[FIELDING_POSITION_FIRST_BASE];
    int i;

    for (i = 2; i < 6; f++, i++) {
        if (f->catchStrategy == CATCH_STRATEGY_ABOVE_REACH) {
            InMemFielder* f2 = &g_Fielders[i];
            if (i != -1) {
                f2->autoMovementFunctionIndex = AUTO_MOVEMENT_GO_TO_HIT_BALL;
                if (autoMovementFunctions[AUTO_MOVEMENT_GO_TO_HIT_BALL].code >= 0) {
                    g_FieldingLogic.fielderAutoMovementCode[i] = autoMovementFunctions[AUTO_MOVEMENT_GO_TO_HIT_BALL].code;
                }
                f2->writeOnly_stopReason = 0;
                f2->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
                f2->unknown_writeOnly_always0 = 0;
                f2->timeSinceThrowWasCaught = 0;
                f2->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
            }
            break;
        }
    }

    if (i == 2) {
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    }

    if (i == 4) {
        InMemFielder* f5 = &g_Fielders[FIELDING_POSITION_SHORTSTOP];
        f5->autoMovementFunctionIndex = AUTO_MOVEMENT_GO_TO_HIT_BALL;
        if (autoMovementFunctions[AUTO_MOVEMENT_GO_TO_HIT_BALL].code >= 0) {
            g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SHORTSTOP] = autoMovementFunctions[AUTO_MOVEMENT_GO_TO_HIT_BALL].code;
        }
        f5->writeOnly_stopReason = 0;
        f5->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        f5->unknown_writeOnly_always0 = 0;
        f5->timeSinceThrowWasCaught = 0;
        f5->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
    }

    aITeam_selectInitialFielders_outfield();
}

static inline f32 distanceToBallLandingSpot(s32 fielderIndex) {
    f32 dx = g_Fielders[fielderIndex].pos.x - g_Ball.landingSpotLocation.x;
    f32 dz = g_Fielders[fielderIndex].pos.z - g_Ball.landingSpotLocation.z;
    f32 sqx = dx * dx;
    f32 sqz = dz * dz;
    return dolsqrtf2(sqx + sqz);
}

// .text:0x000402A8 size:0x95C mapped:0x8067F33C
void aITeam_selectInitialFielders_byLandingSpot(void) {
    int mask;
    int i;
    int angle;
    f32 dist;

    mask = 0;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].nonCatchFlyBallStratInd == 0) {
            mask |= 1 << (i * 3);
        }
    }

    if (((mask & 0x9249) != 0 && g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.maxYOfHit >= 8.0f) ||
        ((g_Fielders[FIELDING_POSITION_PITCHER].nonCatchFlyBallStratInd == 0 || g_Fielders[FIELDING_POSITION_CATCHER].nonCatchFlyBallStratInd == 0) &&
         g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 16.0f)) {
        angle = (s16)calculateAngleFromCoordinates(g_Ball.landingSpotLocation.x, g_Ball.landingSpotLocation.z);

        if (g_Fielders[FIELDING_POSITION_CATCHER].nonCatchFlyBallStratInd == 0 &&
            (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 7.0f ||
             (angle > ANGLE4K(225) && angle < ANGLE4K(315)))) {
            setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else {
            dist = g_Ball.physicsSubstruct.hitLandingSpotDistFromHome;

            if ((dist < 22.0f && angle > 0x300 && angle < 0x500) ||
                (dist < 24.0f && angle > 0x300 && angle < 0x500 && (mask & 1) != 0) ||
                (dist < 15.5f && angle > ANGLE4K(45) && angle < ANGLE4K(135))) {
                setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else if (angle < 0x2c0) {
                setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else if (angle < SANG_ANG_90) {
                setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else if (angle < 0x540) {
                setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else if (angle < SANG_ANG_180) {
                setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else {
                goto sendOutfielders;
            }
        }
    } else {
    sendOutfielders: // goto: a landing angle of 180 degrees or more has no infielder to send
        if ((mask & 0x1240000) != 0) {
            angle = (s16)calculateAngleFromCoordinates(g_Ball.landingSpotLocation.x, g_Ball.landingSpotLocation.z);

            if (g_Ball.Hit_HorizontalAngle < 0x3c0) {
                setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else if (g_Ball.Hit_HorizontalAngle > 0x440) {
                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            } else {
                f32 secondBaseDist;
                f32 shortstopDist;

                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);

                secondBaseDist = distanceToBallLandingSpot(FIELDING_POSITION_SECOND_BASE);
                shortstopDist = distanceToBallLandingSpot(FIELDING_POSITION_SHORTSTOP);

                if (g_Ball.landingSpotZoneAwayFromHome < BALL_ZONE_OF_MID || !(g_Ball.maxYOfHit >= 8.0f)) {
                    if (secondBaseDist < shortstopDist) {
                        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                    } else {
                        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                    }
                }
            }
        } else {
            selectInfieldersForFlyBallByAngle(mask & 0x9249);
        }
    }

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    setInitialFielderMovements_restOfFielders();
}

static inline void sendAngularlyCloserFielder(int angle, int fielderIndex, int otherIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    InMemFielder* other = &g_Fielders[otherIndex];
    int dist = __abs(angle - fielder->angleOfFieldersStartingPosition);
    int otherDist = __abs(angle - other->angleOfFieldersStartingPosition);

    if (dist < otherDist) {
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else {
        setFielderAutoMovement(otherIndex, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    }
}

// .text:0x0003FCF0 size:0x5B8 mapped:0x8067ED84
void selectInfieldersForFlyBallByAngle(BOOL useComputedAngle) {
    s16 firstAngle, secondAngle, thirdAngle, shortAngle;
    int angle;

    angle = g_Ball.Hit_HorizontalAngle;
    if (useComputedAngle) {
        /* The original passes the landing distance where the landing z belongs. */
        angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                              g_Ball.physicsSubstruct.hitLandingSpotDistFromHome);
    }

    firstAngle = g_Fielders[FIELDING_POSITION_FIRST_BASE].angleOfFieldersStartingPosition;
    secondAngle = g_Fielders[FIELDING_POSITION_SECOND_BASE].angleOfFieldersStartingPosition;
    thirdAngle = g_Fielders[FIELDING_POSITION_THIRD_BASE].angleOfFieldersStartingPosition;
    shortAngle = g_Fielders[FIELDING_POSITION_SHORTSTOP].angleOfFieldersStartingPosition;

    if (g_Fielders[FIELDING_POSITION_PITCHER].cantCatchFlyBallInd == 0 &&
        g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 25.0f && g_Ball.maxYOfHit < 8.0f) {
        selectFieldersForShallowPopUp();
        return;
    }

    if (angle < firstAngle + (secondAngle - firstAngle) / 5) {
        setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        return;
    }

    if (angle < (firstAngle + secondAngle) / 2) {
        setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        return;
    }

    if (angle < secondAngle + (shortAngle - secondAngle) / 3) {
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        if (angle > g_Fielders[FIELDING_POSITION_PITCHER].angleOfFieldersStartingPosition - 0x40) {
            setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL_PITCHER);
        }
        return;
    }

    if (angle < secondAngle + 2 * ((shortAngle - secondAngle) / 3)) {
        setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL_PITCHER);
        sendAngularlyCloserFielder(angle, FIELDING_POSITION_SECOND_BASE, FIELDING_POSITION_SHORTSTOP);
        return;
    }

    if (angle < shortAngle + (thirdAngle - shortAngle) / 3) {
        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);

        if (angle < g_Fielders[FIELDING_POSITION_PITCHER].angleOfFieldersStartingPosition + 0x40) {
            setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL_PITCHER);
        }
        return;
    }

    if (angle < shortAngle + 2 * ((thirdAngle - shortAngle) / 3)) {
        setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        return;
    }

    setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
}

// .text:0x0003F760 size:0x590 mapped:0x8067E7F4
void selectFieldersForShallowPopUp(void) {
    setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);

    if (g_Fielders[FIELDING_POSITION_CATCHER].cantCatchFlyBallInd == 0) {
        if (g_Runners[3].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[3].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
            g_Runners[3].fractionalBasesRan >= 3.25f &&
            g_Fielders[FIELDING_POSITION_CATCHER].framesToGetToBallLandingSpot > 0) {
            CoordAndDist* future = &g_Ball.physicsSubstruct.futureCoordsAndDist[g_Fielders[FIELDING_POSITION_CATCHER].framesToGetToBallLandingSpot];
            f32 dist = dolsqrtf2(future->pos.x * future->pos.x + future->pos.z * future->pos.z);

            if (dist < 5.0f) {
                setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            }
        } else {
            setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        }
    }

    if (g_Ball.Hit_HorizontalAngle < ANGLE4K(90)) {
        if (g_Fielders[FIELDING_POSITION_FIRST_BASE].cantCatchFlyBallInd == 0) {
            int secondTime = g_Fielders[FIELDING_POSITION_SECOND_BASE].framesToGetToBallLandingSpot;
            int firstTime = g_Fielders[FIELDING_POSITION_FIRST_BASE].framesToGetToBallLandingSpot;

            if (secondTime - 15 < firstTime) {
                if (g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - secondTime < 120) {
                    setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                }
            } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[firstTime].pos.z < base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
                if (g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - firstTime < 80) {
                    setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                }
            } else {
                if (g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - secondTime < 120) {
                    setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                }
            }
        } else {
            if (g_Fielders[FIELDING_POSITION_SECOND_BASE].cantCatchFlyBallInd == 0 &&
                g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - g_Fielders[FIELDING_POSITION_SECOND_BASE].framesToGetToBallLandingSpot < 120) {
                setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            }
        }
    } else {
        if (g_Fielders[FIELDING_POSITION_THIRD_BASE].cantCatchFlyBallInd == 0) {
            int shortstopTime = g_Fielders[FIELDING_POSITION_SHORTSTOP].framesToGetToBallLandingSpot;
            s16 thirdTime = g_Fielders[FIELDING_POSITION_THIRD_BASE].framesToGetToBallLandingSpot;

            if (shortstopTime - 15 < thirdTime) {
                s32 arrivalGap = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - shortstopTime;

                if (arrivalGap < 120) {
                    setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                }
            } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[thirdTime].pos.z < base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
                if (!(g_Runners[2].runnerStatus == RUNNER_STATUS_ON_FIELD && thirdTime > 0)) {
                    if (g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - thirdTime < 80) {
                        setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                    }
                }
            } else {
                s32 arrivalGap = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - shortstopTime;

                if (arrivalGap < 120) {
                    setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
                }
            }
        } else if (g_Fielders[FIELDING_POSITION_SHORTSTOP].cantCatchFlyBallInd == 0) {
            s32 arrivalGap = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot -
                             g_Fielders[FIELDING_POSITION_SHORTSTOP].framesToGetToBallLandingSpot;

            if (arrivalGap < 120) {
                setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
            }
        }
    }
}

// .text:0x0003F24C size:0x514 mapped:0x8067E2E0
void aITeam_selectInitialFielders_foulBall(void) {
    s16 vAngle = g_Ball.Hit_VerticalAngle;
    sAng angle = g_Ball.Hit_HorizontalAngle;
    InMemFielder *f;

    if (vAngle >= ANGLE4K(90) && vAngle <= ANGLE4K(270)) {
        angle += ANGLE4K(180);
        if (angle > ANGLE4K(360)) {
            angle -= ANGLE4K(360);
        }
    }

    if (angle > ANGLE4K(225) && angle < ANGLE4K(315)) {
        f = &g_Fielders[FIELDING_POSITION_CATCHER];
        setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else if (angle >= ANGLE4K(315) || angle < ANGLE4K(45)) {
        if (vAngle > ANGLE4K(180)) {
            f = &g_Fielders[FIELDING_POSITION_FIRST_BASE];
            setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 10.0f) {
            f = &g_Fielders[FIELDING_POSITION_CATCHER];
            setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);

            f = &g_Fielders[FIELDING_POSITION_FIRST_BASE];
            setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 20.0f) {
            f = &g_Fielders[FIELDING_POSITION_FIRST_BASE];
            setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);

            f = &g_Fielders[FIELDING_POSITION_SECOND_BASE];
            setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else {
            f = &g_Fielders[FIELDING_POSITION_SECOND_BASE];
            setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);

            f = &g_Fielders[FIELDING_POSITION_RIGHT_FIELD];
            setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        }
    } else {
        if (vAngle > ANGLE4K(180)) {
            f = &g_Fielders[FIELDING_POSITION_THIRD_BASE];
            setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 10.0f) {
            f = &g_Fielders[FIELDING_POSITION_CATCHER];
            setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_HIT_BALL);

            f = &g_Fielders[FIELDING_POSITION_THIRD_BASE];
            setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 20.0f) {
            f = &g_Fielders[FIELDING_POSITION_THIRD_BASE];
            setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);

            f = &g_Fielders[FIELDING_POSITION_SHORTSTOP];
            setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        } else {
            f = &g_Fielders[FIELDING_POSITION_SHORTSTOP];
            setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);

            f = &g_Fielders[FIELDING_POSITION_LEFT_FIELD];
            setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL);
        }
    }

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    setInitialFielderMovements_restOfFielders();
}

// .text:0x0003F124 size:0x128 mapped:0x8067E1B8
void aITeam_selectInitialFielders_linedriveThroughPitcher(void) {
    int avg;

    setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_WAIT_UNTIL_READY);

    avg = (g_Fielders[FIELDING_POSITION_SECOND_BASE].angleOfFieldersStartingPosition + g_Fielders[FIELDING_POSITION_SHORTSTOP].angleOfFieldersStartingPosition) / 2;
    if (avg > g_Ball.Hit_HorizontalAngle) {
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    } else {
        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    }

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    setInitialFielderMovements_restOfFielders();
}

// .text:0x0003F034 size:0xF0 mapped:0x8067E0C8
void fielding_reassignAfterKnockout(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_FieldingLogic.fielderAutoMovementCode[i] = FIELDER_MOVEMENT_CODE_NONE;
        setFielderAutoMovementIfValid(i, AUTO_MOVEMENT_STAY_STILL);
    }

    for (i = 0; i < NUM_BASES; i++) {
        g_FieldingLogic.fielderAssignedLocationIndex[i] = FIELDING_POSITION_NONE;
        g_FieldingLogic.baseCoveredInd[i] = FALSE;
    }
    g_FieldingLogic.fielderSentAfterHitBall = FIELDING_POSITION_NONE;
    g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    g_FieldingLogic.interceptThrowFielder = FIELDING_POSITION_NONE;

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.hangtimeOfHit > 45) {
        fielding_reassignAfterKnockout_flyBall();
    } else {
        fielding_reassignAfterKnockout_grounder();
    }
}

static inline void reassignClosestInfieldersToCoverBases(void);

// .text:0x0003EB6C size:0x4C8 mapped:0x8067DC00
void fielding_reassignAfterKnockout_flyBall(void) {
    InMemFielder* fielder;
    s32 i;
    s32 best; /* never initialised in the original; in practice some fielder always scores under 9999 */
    s32 bestPriority = 9999;
    s32 frames;
    s32 priority;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        frames = fielderTravelFrames(fielder, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                      g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
        priority = frames;
        if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI) {
            priority = frames - 15;
        }
        if (fielder->locationResponsibleForCovering >= COVER_LOCATION_HOME &&
            fielder->locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
            priority += 30;
        }
        if (g_Ball.hitStadiumObjectInd == 0 &&
            5.0f + fielder->distanceFromHomePlate < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome) {
            priority += 30;
        }
        if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && i <= FIELDING_POSITION_SHORTSTOP) {
            priority += 15;
        }

        if (priority < bestPriority) {
            best = i;
            bestPriority = priority;
        }
    }

    ifCurrentFielderIsTakingOverBaseCovering(best, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    calcKnockoutCatchStrategy(best, FALSE);
    g_Fielders[best].ballTrackingTarget = BALL_TRACKING_TARGET_LANDING_SPOT;

    reassignClosestInfieldersToCoverBases();
    g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
}

// .text:0x0003E690 size:0x4DC mapped:0x8067D724
void fielding_reassignAfterKnockout_grounder(void) {
    InMemFielder* fielder;
    s32 i;
    s32 best; /* never initialised in the original; in practice some fielder always scores under 9999 */
    s32 bestPriority = 9999;
    s32 frames;
    s32 priority;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        frames = fielderTravelFrames(fielder, g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x,
                                      g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z);
        priority = frames;
        if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_GO_TO_BALL_PHASE2_AI) {
            priority = frames - 15;
        }
        if (fielder->locationResponsibleForCovering >= COVER_LOCATION_HOME &&
            fielder->locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
            priority += 30;
        }
        if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            priority += fielder->knockOutCountDown;
        } else if (fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
            priority += 90;
        }
        if (fielder->onFire != 0) {
            priority += fielder->onFireCountdown;
        }
        if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && i <= FIELDING_POSITION_SHORTSTOP) {
            priority += 30;
        }

        if (priority < bestPriority) {
            best = i;
            bestPriority = priority;
        }
    }

    ifCurrentFielderIsTakingOverBaseCovering(best, AUTO_MOVEMENT_GO_TO_HIT_BALL);
    calcKnockoutCatchStrategy(best, FALSE);
    g_Fielders[best].ballTrackingTarget = BALL_TRACKING_TARGET_INTERCEPT;

    reassignClosestInfieldersToCoverBases();
    g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
}

/* Same body as assignClosestInfieldersToCoverBases below, which the knockout handlers inline.
 * MWCC will not auto-inline the out-of-line function itself, so the callers use this copy. */
static inline void reassignClosestInfieldersToCoverBases(void) {
    s32 baseIndex;
    s32 i;
    s32 best UNSET(0); /* never initialised: the original reads garbage when no infielder is free */
    f32 minDist;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_Fielders[i].locationResponsibleForCovering = COVER_LOCATION_NONE;
        g_Fielders[i].coverRole = COVER_ROLE_NONE;
    }
    for (baseIndex = 0; baseIndex < NUM_BASES; baseIndex++) {
        g_FieldingLogic.fielderAssignedLocationIndex[baseIndex] = FIELDING_POSITION_NONE;
        g_FieldingLogic.baseCoveredInd[baseIndex] = FALSE;
    }
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = FIELDING_POSITION_NONE;
    g_FieldingLogic.playerAtMoundCutoffLocation = FALSE;

    for (baseIndex = 0; baseIndex < NUM_BASES; baseIndex++) {
        minDist = 9999.9f;

        for (i = 0; i < FIELDING_POSITION_LEFT_FIELD; i++) {
            if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_NONE &&
                g_Fielders[i].distanceToBases[baseIndex] < minDist) {
                minDist = g_Fielders[i].distanceToBases[baseIndex];
                best = i;
            }
        }

        g_Fielders[best].locationResponsibleForCovering = baseIndex;
        g_Fielders[best].coverRole = COVER_ROLE_BASE;
        ifCurrentFielderIsTakingOverBaseCovering(best, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[baseIndex] = best;
    }
}

// .text:0x0003E468 size:0x228 mapped:0x8067D4FC
void assignClosestInfieldersToCoverBases(void) {
    s32 i;
    int baseIndex;
    /* Not reset for each base: with no infielder free, the last base's fielder is used again.
     * It is never initialised for the first base. */
    int best UNSET(0);

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_Fielders[i].locationResponsibleForCovering = COVER_LOCATION_NONE;
        g_Fielders[i].coverRole = COVER_ROLE_NONE;
    }
    for (baseIndex = 0; baseIndex < NUM_BASES; baseIndex++) {
        g_FieldingLogic.fielderAssignedLocationIndex[baseIndex] = FIELDING_POSITION_NONE;
        g_FieldingLogic.baseCoveredInd[baseIndex] = FALSE;
    }
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = FIELDING_POSITION_NONE;
    g_FieldingLogic.playerAtMoundCutoffLocation = FALSE;

    for (baseIndex = 0; baseIndex < NUM_BASES; baseIndex++) {
        int candidate;
        f32 minDist = 9999.9f;

        for (candidate = 0; candidate < FIELDING_POSITION_LEFT_FIELD; candidate++) {
            if (g_FieldingLogic.fielderAutoMovementCode[candidate] == FIELDER_MOVEMENT_CODE_NONE) {
                if (g_Fielders[candidate].distanceToBases[baseIndex] < minDist) {
                    minDist = g_Fielders[candidate].distanceToBases[baseIndex];
                    best = candidate;
                }
            }
        }

        g_Fielders[best].locationResponsibleForCovering = baseIndex;
        g_Fielders[best].coverRole = COVER_ROLE_BASE;
        if (best != FIELDING_POSITION_NONE) {
            setFielderAutoMovement(best, AUTO_MOVEMENT_COVER_BASE);
        }
        g_FieldingLogic.fielderAssignedLocationIndex[baseIndex] = best;
    }
}

/* ============================================================================
 * Auto-movement: pitcher, infield support and running off the field
 * Pitcher line-drive movement, infield support, covering home, running off the field, foul-ball
 * and stay-still movements.
 * ============================================================================ */

// .text:0x0003E34C size:0x11C mapped:0x8067D3E0
void autoMovement20_waitUntilReady(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->fielderReadiness >= 1) {
        if (fielder->AI_Ind != 0) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_AI);
            return;
        }

        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);
        return;
    }

    if (g_FieldingLogic.always0_holdPositionInd == 0) {
        return;
    }
    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);
}

// .text:0x0003DB78 size:0x7D4 mapped:0x8067CC0C
void autoMovement14_infieldSupport(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    s16 location;

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    if (g_Ball.homeRunClassification != HOME_RUN_CLASSIFICATION_NONE) {
        if (fielderIndex <= FIELDING_POSITION_CATCHER) {
            return;
        }
    }

    location = fielder->locationResponsibleForCovering;

    if (location == COVER_LOCATION_MOUND_CUTOFF) {
        if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_MOUND_CUTOFF) {
            checkIfPlayerNeedsToMoveToCatchBall(fielderIndex);
            checkForBufferedThrow();
            if (g_Ball.fielderBeingThrownTo == fielderIndex) {
                checkForAndHandleLooseBalls();
            }
            return;
        } else {
            f32 offsetX;
            f32 offsetZ;

            offsetX = offsetZ = 2.0f;
            if (fielder->pos.x < 0.0f) {
                offsetX = -2.0f;
            }
            if (fielder->pos.z < base_MoundCoordinates[COVER_LOCATION_MOUND].z) {
                offsetZ = -2.0f;
            }

            if (g_FieldingLogic.playerAtMoundCutoffLocation != 0 &&
                fielder->currentVelocity <= 0.03f) {
                stopFielderAtCurrentPosition(fielderIndex);
                return;
            }

            setFielderAutoCoords(fielderIndex, base_MoundCoordinates[COVER_LOCATION_MOUND].x + offsetX, base_MoundCoordinates[COVER_LOCATION_MOUND].z + offsetZ);
            setFielderVelocity(fielderIndex);

            if (fielder->distanceFromAutoLocation < 3.0f) {
                g_FieldingLogic.playerAtMoundCutoffLocation = TRUE;
                fielder->distanceFromAutoLocation = 0.0f;
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
            } else {
                g_FieldingLogic.playerAtMoundCutoffLocation = FALSE;
                fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_SUPPORT;
            }
            return;
        }
    } else if (location == COVER_LOCATION_PRESET_POSITION) {
        f32 targetX = presetFielderLocations[fielderIndex + 2].x;
        f32 targetZ = presetFielderLocations[fielderIndex + 2].z;

        setFielderAutoCoords(fielderIndex, targetX, targetZ);
        setFielderVelocity(fielderIndex);
        if (fielder->distanceFromAutoLocation == 0.0f) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);
        }
        return;
    } else if (location >= COVER_LOCATION_NEAR_HOME_1B_SIDE && location <= COVER_LOCATION_NEAR_THIRD) {
        f32 targetX = extendedLocationCoordinates[location - COVER_LOCATION_NEAR_HOME_1B_SIDE].x;
        f32 targetZ = extendedLocationCoordinates[location - COVER_LOCATION_NEAR_HOME_1B_SIDE].z;

        setFielderAutoCoords(fielderIndex, targetX, targetZ);
        setFielderVelocity(fielderIndex);
        if (fielder->distanceFromAutoLocation == 0.0f) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);
        }
        return;
    } else if (location == COVER_LOCATION_CLEAR_BASEPATH) {
        if (fielder->inBasePath == BASE_PATH_NONE) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
        } else {
            setFielderVelocity(fielderIndex);
        }
        return;
    } else if (location == COVER_LOCATION_PITCHER_BACKUP) {
        setFielderVelocity(fielderIndex);
        if (fielder->distanceFromAutoLocation == 0.0f) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);
        }
    }
}

// .text:0x0003D7D4 size:0x3A4 mapped:0x8067C868
int setFielderLocToBeNearBase(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int result;
    int i;

    if (fielder->pos.x > 0.0f) {
        if (fielder->distanceToBases[COVER_LOCATION_SECOND] > fielder->distanceToBases[COVER_LOCATION_FIRST]) {
            result = COVER_LOCATION_NEAR_FIRST;
        } else {
            result = COVER_LOCATION_NEAR_SECOND_1B_SIDE;
        }
    } else {
        if (fielder->distanceToBases[COVER_LOCATION_SECOND] > fielder->distanceToBases[COVER_LOCATION_THIRD]) {
            result = COVER_LOCATION_NEAR_THIRD;
        } else {
            result = COVER_LOCATION_NEAR_SECOND_3B_SIDE;
        }
    }

    if (result == COVER_LOCATION_NEAR_FIRST) {
        for (i = 0; i < 6; i++) {
            if (i != fielderIndex && g_Fielders[i].locationResponsibleForCovering == COVER_LOCATION_NEAR_FIRST) {
                result = COVER_LOCATION_NEAR_SECOND_1B_SIDE;
            }
        }
    } else if (result == COVER_LOCATION_NEAR_SECOND_1B_SIDE) {
        for (i = 0; i < 6; i++) {
            if (i != fielderIndex && g_Fielders[i].locationResponsibleForCovering == COVER_LOCATION_NEAR_FIRST) {
                result = COVER_LOCATION_NEAR_SECOND_3B_SIDE;
            }
        }
    } else if (result == COVER_LOCATION_NEAR_SECOND_3B_SIDE) {
        for (i = 0; i < 6; i++) {
            if (i != fielderIndex && g_Fielders[i].locationResponsibleForCovering == COVER_LOCATION_NEAR_FIRST) {
                result = COVER_LOCATION_NEAR_SECOND_1B_SIDE;
            }
        }
    } else if (result == COVER_LOCATION_NEAR_THIRD) {
        for (i = 0; i < 6; i++) {
            if (i != fielderIndex && g_Fielders[i].locationResponsibleForCovering == COVER_LOCATION_NEAR_FIRST) {
                result = COVER_LOCATION_NEAR_SECOND_3B_SIDE;
            }
        }
    }

    return result;
}

// .text:0x0003D6AC size:0x128 mapped:0x8067C740
// Outfielders in the corners keep their spot when the ball was hit to their side.
static inline void reassignUnlessBallHitToOwnCorner(int fielderIndex) {
    if (g_Ball.ballState == BALL_STATE_HIT) {
        if (fielderIndex == FIELDING_POSITION_LEFT_FIELD) {
            if (g_Ball.ballAngleFromHome < ANGLE4K(90) || g_Ball.ballAngleFromHome >= ANGLE4K(270)) {
                return;
            }
        } else if (fielderIndex == FIELDING_POSITION_RIGHT_FIELD) {
            if (g_Ball.ballAngleFromHome >= ANGLE4K(90) && g_Ball.ballAngleFromHome < ANGLE4K(270)) {
                return;
            }
        }
    }

    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
}

void autoMovement12_stopBetweenInstructions(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) == 0 && fielder->catchAnimLockInd == 0) {
        fielder->currentVelocity = 0.0f;
        fielder->standingStillInd = TRUE;
        fielder->writeOnly_stopReason = 0;
        fielder->IntendedLocation.x = fielder->pos.x;
        fielder->IntendedLocation.z = fielder->pos.z;

        reassignUnlessBallHitToOwnCorner(fielderIndex);
        fielder->unused_movedThisFrame = 1;
    }
}

// .text:0x0003D304 size:0x3A8 mapped:0x8067C398
void autoMovement17_runningOffField(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 x;
    f32 z;
    f32 outX;
    f32 outZ;

    if (fielder->onFire != 0) {
#if VERSION < VERSION_JP // the demos also knock the ball loose from a fielder on fire
        knockBallLoose(fielderIndex, 2);
        g_FieldingLogic.knockoutFinished = 1;
#endif
        g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
        return;
    }

    if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
        knockOut_setPosAndVelo(fielderIndex);
        fielder->hitKnockbackCountdown = 0;
        return;
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    if (fielder->bodyCheckResult != BODY_CHECK_RESULT_NONE) {
        fielderBodyCheck_setStatus_Pos_Velo(fielderIndex);
        return;
    }

    if (fielder->hitKnockbackCountdown != 0) {
        fielderKnockback(fielderIndex);
        return;
    }

    if (fielder->stunFramesOnFireBall != 0) {
        return;
    }

    if (fielder->isJump != 0) {
        jumpSetPosAndVelo(fielderIndex);
        return;
    }

    if (g_Ball.fielderWBallIndex == fielderIndex && fielder->catchAnimLockInd == 0) {
        g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    }

    x = dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome].x;
    z = dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome].z;

    if (fielder->rosterLocation != g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding]) {
        rotate2DByAngle(dugoutExitFormationAngles[g_d_GameSettings.StadiumID][g_GameLogic.teamFielding],
                                                 dugoutExitFormationOffsets[fielderIndex].x,
                                                 dugoutExitFormationOffsets[fielderIndex].z, &outX, &outZ);
        x += outX;
        z += outZ;
    }

    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_RUN_OFF_FIELD;
    setFielderAutoCoords(fielderIndex, x, z);
    setFielderVelocity(fielderIndex);

    if (fielder->distanceFromAutoLocation <= 0.5f) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STAY_STILL);

        fielder->atDugoutAtEndOfInning = TRUE;
    }

    if (fielderIndex == g_Ball.fielderWBallIndex) {
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    }
}

static inline BOOL sendOutfielderAfterHitBallIfFree(int fielderIndex);

// .text:0x0003CCB0 size:0x654 mapped:0x8067BD44
void autoMovement9_OffBase_coverHome(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int i;

    if (fielder->catchAnimLockInd != 0) {
        return;
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        return;
    }

    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_MOUND_CUTOFF && fielder->locationResponsibleForCovering == COVER_LOCATION_MOUND_CUTOFF) {
        checkIfPlayerNeedsToMoveToCatchBall(fielderIndex);
        return;
    }

    if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
        if (runOffBaseOverride(fielderIndex) != 0) {
            return;
        }

        if (setFielderToCoverBaseIfNear(fielderIndex) != 0) {
            return;
        }
    }

    for (i = 0; i < NUM_BASES; i++) {
        if (fielderIndex == g_FieldingLogic.fielderAssignedLocationIndex[i]) {
            fielder->locationResponsibleForCovering = i;
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
            return;
        }
    }

    if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
        if (sendOutfielderAfterHitBallIfFree(fielderIndex)) {
            return;
        }

        if (fielder->locationResponsibleForCovering != COVER_LOCATION_PRESET_POSITION) {
            sendFielderToPresetPosition(fielderIndex);
            return;
        }
    } else {
        if (fielder->distanceFromHomePlate > 45.0f) {
            fielder->locationResponsibleForCovering = setFielderLocToBeNearBase(fielderIndex);
            fielder->coverRole = COVER_ROLE_SUPPORT;
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_INFIELD_SUPPORT);
            fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_SUPPORT;
            return;
        }
    }

    if (fielder->inBasePath != BASE_PATH_NONE) {
        setFielderToClearBasepath(fielderIndex);
    } else {
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
        fielder->currentVelocity = 0.0f;
    }
}

/* An outfielder with nobody chasing the ball goes after it (auto movement 24) when the ball is a
 * fly ball to its side of the outfield, or a grounder for which it is the stored secondary fielder.
 * trySendOutfielderAfterHitBall() is the out-of-line copy. */
static inline BOOL sendOutfielderAfterHitBallIfFree(int fielderIndex) {
    // Kept goto: a return here duplicates the exit in the callers.
    InMemFielder* fielder;

    if (g_Ball.AtBat_ContactResult > BALL_RESULT_TYPE_LANDED) {
        return FALSE;
    }
    if (g_Ball.hitWallInd != 0) {
        return FALSE;
    }
    if (g_FieldingLogic.fielderSentAfterHitBall >= 0) {
        return FALSE;
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        if (g_Ball.landingSpotZoneAwayFromHome < BALL_ZONE_IF_DIRT || fielderIndex < FIELDING_POSITION_LEFT_FIELD) {
            goto fail;
        }
        if (g_Ball.landingSpotAngle < 0x380 && fielderIndex == FIELDING_POSITION_LEFT_FIELD) {
            return FALSE;
        }
        if (g_Ball.landingSpotAngle > 0x480 && fielderIndex == FIELDING_POSITION_RIGHT_FIELD) {
            return FALSE;
        }
    } else if (fielderIndex < FIELDING_POSITION_LEFT_FIELD || fielderIndex != g_FieldingLogic.secondaryFielderStored) {
    fail:
        return FALSE;
    }

    fielder = &g_Fielders[fielderIndex];
    if (fielderIndex != FIELDING_POSITION_NONE) {
        fielder->autoMovementFunctionIndex = AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN;
        if (autoMovementFunctions[AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN].code >= 0) {
            g_FieldingLogic.fielderAutoMovementCode[fielderIndex] = autoMovementFunctions[AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN].code;
        }
        g_FieldingLogic.fielderSentAfterHitBall = fielderIndex;
        fielder->writeOnly_stopReason = 0;
        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        fielder->unknown_writeOnly_always0 = 0;
        fielder->timeSinceThrowWasCaught = 0;
        fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
    }
    g_FieldingLogic.fielderSentAfterHitBall = fielderIndex;
    return TRUE;
}

// .text:0x0003CB8C size:0x124 mapped:0x8067BC20
BOOL trySendOutfielderAfterHitBall(int fielderIndex) {
    return sendOutfielderAfterHitBallIfFree(fielderIndex);
}

// .text:0x0003C594 size:0x5F8 mapped:0x8067B628
int runOffBaseOverride(int fielderIndex) {
    // Kept gotos: the takeover code sits after the last return, so the loop has to jump to it.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int i;
    int assignedIdx;

    for (i = 0; i < NUM_BASES; i++) {
        if (g_FieldingLogic.baseCoveredInd[i] != 0) {
            continue;
        }

        assignedIdx = g_FieldingLogic.fielderAssignedLocationIndex[i];
        if (g_Ball.fielderWBallIndex == assignedIdx) {
            continue;
        }

        if (fielder->distanceToBases[i] < 1.0f) {
            goto found_loopBreak;
        }

#ifndef __MWERKS__
        // BUG: -1 reads the runners, which come before g_Fielders on the console: two small numbers as a float, which is close to 0 or no number.
        if (assignedIdx == FIELDING_POSITION_NONE) {
            continue;
        }
#endif
        if (!(fielder->distanceToBases[i] < g_Fielders[assignedIdx].distanceToBases[i] - 2.0f)) {
            continue;
        }

        if (fielderIndex != FIELDING_POSITION_PITCHER || !(g_Ball.ballDistanceFromHome < 18.0f) || !(g_Ball.ballVelocity < 0.15f)) {
            goto found_loopBreak;
        }

        if (i == COVER_LOCATION_FIRST && g_Ball.ballAngleFromHome > ANGLE4K(45) && g_Ball.ballAngleFromHome < ANGLE4K(90)) {
            if (fielder->distanceToBases[i] < g_Fielders[assignedIdx].distanceToBases[i] - 5.0f) {
                goto found_loopBreak;
            }
        } else if (i == COVER_LOCATION_THIRD && g_Ball.ballAngleFromHome > ANGLE4K(90) && g_Ball.ballAngleFromHome < ANGLE4K(135)) {
            if (fielder->distanceToBases[i] < g_Fielders[assignedIdx].distanceToBases[i] - 5.0f) {
                goto found_loopBreak;
            }
        } else {
            goto found_loopBreak;
        }
    }

    if (g_FieldingLogic.playerAtMoundCutoffLocation == FALSE) {
        assignedIdx = g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND];
        if (assignedIdx != FIELDING_POSITION_NONE &&
            (fielder->distanceToMound < 5.0f ||
             fielder->distanceToMound + 3.0f <
                 g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND]].distanceToMound)) {
            goto found_moundCutoff;
        }
    }
    return 0;

found_loopBreak:
    if (g_Ball.fielderBeingThrownTo == assignedIdx) {
        g_Ball.fielderBeingThrownTo = fielderIndex;
    }
    if (assignedIdx >= 0) {
        releaseCoverAssignment(assignedIdx);
        setFielderAutoMovementIfValid(assignedIdx, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        g_Fielders[assignedIdx].writeOnly_stopReason = 3;
    }
    fielder->locationResponsibleForCovering = i;
    fielder->coverRole = COVER_ROLE_BASE;
    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[i] = fielderIndex;
    return 1;

found_moundCutoff:
    if (assignedIdx >= 0 && g_Ball.fielderWBallIndex != assignedIdx) {
        releaseCoverAssignment(assignedIdx);
        setFielderAutoMovementIfValid(assignedIdx, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        g_Fielders[assignedIdx].writeOnly_stopReason = 4;
    }
    fielder->locationResponsibleForCovering = COVER_LOCATION_MOUND_CUTOFF;
    fielder->coverRole = COVER_ROLE_SUPPORT;
    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_INFIELD_SUPPORT);
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = fielderIndex;
    return 1;
}

// .text:0x0003C484 size:0x110 mapped:0x8067B518
int setFielderToCoverBaseIfNear(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->distanceToBases[COVER_LOCATION_HOME] < 5.0f) {
        fielder->locationResponsibleForCovering = COVER_LOCATION_NEAR_HOME_3B_SIDE;
    } else if (fielder->distanceToBases[COVER_LOCATION_FIRST] < 5.0f) {
        fielder->locationResponsibleForCovering = setFielderLocToBeNearBase(fielderIndex);
    } else if (fielder->distanceToBases[COVER_LOCATION_SECOND] < 5.0f) {
        fielder->locationResponsibleForCovering = setFielderLocToBeNearBase(fielderIndex);
    } else if (fielder->distanceToBases[COVER_LOCATION_THIRD] < 5.0f) {
        fielder->locationResponsibleForCovering = setFielderLocToBeNearBase(fielderIndex);
    } else {
        return 0;
    }

    fielder->coverRole = COVER_ROLE_SUPPORT;

    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_INFIELD_SUPPORT);

    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_SUPPORT;
    return 1;
}

// .text:0x0003C270 size:0x214 mapped:0x8067B304
int setFielderToClearBasepath(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    fielder->locationResponsibleForCovering = COVER_LOCATION_CLEAR_BASEPATH;
    fielder->coverRole = COVER_ROLE_SUPPORT;

    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_INFIELD_SUPPORT);

    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_SUPPORT;

    setFielderAutoCoords(fielderIndex, base_MoundCoordinates[COVER_LOCATION_MOUND].x, base_MoundCoordinates[COVER_LOCATION_MOUND].z);

    return 1;
}

// .text:0x0003C220 size:0x50 mapped:0x8067B2B4
void autoMovement0_stayStill_exceptForSpecialActions(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) == 0) {
        fielder->currentVelocity = 0.0f;
        fielder->distanceFromAutoLocation = 0.0f;
    }
}

// .text:0x0003C1A8 size:0x78 mapped:0x8067B23C
void autoMovement19_standStillOnFoul(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->catchAnimLockInd == 0) {
        if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) == 0) {
            fielder->currentVelocity = 0.0f;
            fielder->standingStillInd = TRUE;
            fielder->writeOnly_stopReason = 0;
            fielder->IntendedLocation.x = fielder->pos.x;
            fielder->IntendedLocation.z = fielder->pos.z;
        }
    }
}

// .text:0x0003BE50 size:0x358 mapped:0x8067AEE4
void checkIfPlayerNeedsToMoveToCatchBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 t;
    f32 predX;
    f32 predZ;

    if (fielder->catchAnimLockInd != 0) {
        return;
    }

    if (g_Ball.framesSinceThrowStarted == 5 && g_Ball.ballVelocity != 0.0f) {
        t = fielder->distanceFromBall / g_Ball.ballVelocity;
        predX = g_Ball.physicsSubstruct.velocity.x * t + g_Ball.ballPosition.x;
        predZ = g_Ball.physicsSubstruct.velocity.z * t + g_Ball.ballPosition.z;

        if (dolsqrtf2((fielder->pos.x - predX) * (fielder->pos.x - predX) +
                        (fielder->pos.z - predZ) * (fielder->pos.z - predZ)) > fielder->hitbox[0]) {
            fielder->playerNeedsToMoveToCatchThrowInd = 1;
            setFielderAutoCoords(fielderIndex, predX, predZ);
        }
    }

    setFielderVelocity(fielderIndex);

    if (fielder->playerNeedsToMoveToCatchThrowInd != 0) {
        if (fielder->currentVelocity == 0.0f) {
            fielder->playerNeedsToMoveToCatchThrowInd = 0;
        }
    }

    if (g_Ball.fielderBeingThrownTo == fielderIndex) {
        checkForAndHandleLooseBalls();
    }
}

/* ============================================================================
 * Human-team control
 * Live-ball control for the human team: the selected fielder, loose balls, initial selections,
 * jumps.
 * ============================================================================ */

// .text:0x0003B9E4 size:0x46C mapped:0x8067AA78
void liveBallFielderControlHumanTeam(void) {
    s32 i;
    InMemFielder* fielder;
    InputStruct* control;
    s16 stickAngle;

    control = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    g_FieldingLogic.selectedFielder_stored = g_FieldingLogic.selectedFielder;

    for (i = 19; i >= 1; i--) {
        fielderControlStick_continuousAngleHistory[i] = fielderControlStick_continuousAngleHistory[i - 1];
    }

    fielderControl_classifyControlStickDirection();

    if (ACTIVE_TUTORIAL()) {
        control = &g_Practice.inputs[g_GameLogic.teamFielding];
    }

    stickAngle = control->controlStickAngle;
    fielderControlStick_continuousAngleHistory[0] = stickAngle;

    if (stickAngle == -1) {
        for (i = 1; i < 20; i++) {
            fielderControlStick_continuousAngleHistory[i] = -1;
        }
    }

    if (fielderControlStick_continuousAngleHistory[1] >= 0 && fielderControlStick_continuousAngleHistory[2] >= 0) {
        currentStickDirection = fielderControlStick_continuousAngleHistory[0];
    } else {
        currentStickDirection = -1;
    }

    g_FieldingLogic.fielderInputs = control->buttonInput;
    g_FieldingLogic.fielderInputsLatestFrame = control->newButtonInput;
    g_FieldingLogic.fielderInputsRepeat = control->repeatButtonInput;

    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_PIRANHA_PANIC &&
        (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_A)) {
        g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
        g_FieldingLogic.jumpDiveStruct->stickAngleWhenPressingA = fielderControlStick_continuousAngleHistory[0];
    }

    if (g_Ball.framesSinceHit <= 0) {
        return;
    }

    if (g_Ball.framesSinceHit == 1) {
        humanTeamFieldingFirstFrameAfterHit();
    } else {
        if (g_Ball.framesSinceHit > 3) {
            updateFielderSelection();
        }
        liveBallUpdateFieldingValues();
    }

    fielding_updateAllFieldersPostMovement();

    if (g_Ball.ballState == BALL_STATE_HELD) {
        g_FieldingLogic.selectedFielder = g_Ball.fielderWBallIndex;
        g_FieldingLogic.secondaryFielderActiveInd = 0;
    } else if (g_Ball.ballState == BALL_STATE_THROWN) {
        if (g_FieldingLogic.interceptThrowFielder < 0) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
        }
    }
}

// .text:0x0003B99C size:0x48 mapped:0x8067AA30
void recordFielderAPress(void) {
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
        return;
    }
    if ((g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_A) == 0) {
        return;
    }

    g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
    g_FieldingLogic.jumpDiveStruct->stickAngleWhenPressingA = fielderControlStick_continuousAngleHistory[0];
}

// .text:0x0003B764 size:0x238 mapped:0x8067A7F8
void humanSetFielderWithBallIndex(void) {
    InMemFielder* fielder = &g_Fielders[g_FieldingLogic.selectedFielder];
    f32 dx;
    f32 dz;
    f32 sqx;
    f32 sqz;
    f32 dist;

    if (g_FieldingLogic.locationThrownTo >= 0) {
        g_Ball.fielderAboutToGetBall_hasBall = -1;
        return;
    }

    if (g_FieldingLogic.selectedFielder < 0) {
        return;
    }

    if (g_Ball.looseBall_5FrameCountdown != 0) {
        return;
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        if (fielder->distanceFromLandingSpot < 5.0f) {
            g_Ball.fielderAboutToGetBall_hasBall = g_FieldingLogic.selectedFielder;
        } else {
            g_Ball.fielderAboutToGetBall_hasBall = -1;
        }
    } else {
        dx = fielder->pos.x - g_Ball.physicsSubstruct.futureCoordsAndDist[1].pos.x;
        dz = fielder->pos.z - g_Ball.physicsSubstruct.futureCoordsAndDist[1].pos.z;
        sqx = dx * dx;
        sqz = dz * dz;
        dist = dolsqrtf2(sqx + sqz);

        if (dist <= fielder->distanceFromBall) {
            f32 result = ballDistCalculator(fielder->pos.x, fielder->pos.z);
            if (result < fielder->hitbox[0]) {
                g_Ball.fielderAboutToGetBall_hasBall = g_FieldingLogic.selectedFielder;
            } else {
                g_Ball.fielderAboutToGetBall_hasBall = -1;
            }
        }
    }

    if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        g_Ball.ballIsLooseInd_unused = 0;
        g_Ball.looseThrowState = LOOSE_THROW_STATE_NONE;
        g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    }
}

// .text:0x0003B370 size:0x3F4 mapped:0x8067A404
void autoMovement15_selectedFielderOnLooseBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int result;
    s16 loc;

    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_PIRANHA_PANIC &&
        g_Minigame.GameMode_MiniGame != MINI_GAME_ID_STAR_DASH &&
        g_Ball.framesSinceHit <= 0) {
        return;
    }

    result = updateFielderPositionAndVelocityForSpecialActions(fielderIndex);
    switch (result) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        updateHumanFielderMovementAngle(fielderIndex);
        moveFielder_CheckForAndSetJump(fielderIndex);
        break;
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC ||
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        return;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        return;
    }

    if (g_Ball.ballState != BALL_STATE_HIT && g_Ball.ballState != BALL_STATE_LOOSE) {
        if (fielder->locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_CUTOFF);
        } else {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        }

        if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
            fielder->writeOnly_stopReason = 3;
        } else {
            fielder->writeOnly_stopReason = 2;
        }

        g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
    }

    loc = fielder->locationResponsibleForCovering;

    if (loc < 0) {
        return;
    }
    if (loc > COVER_LOCATION_THIRD) {
        return;
    }

    if (!(fielder->distanceToBases[loc] > 3.0f)) {
        return;
    }

    if (loc >= 0) {
        if (loc <= COVER_LOCATION_THIRD) {
            if (g_FieldingLogic.fielderAssignedLocationIndex[loc] == fielderIndex) {
                g_FieldingLogic.fielderAssignedLocationIndex[loc] = -1;
                g_FieldingLogic.baseCoveredInd[loc] = 0;
            }
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
            fielder->coverRole = COVER_ROLE_NONE;
            if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_COVER_BASE && fielderIndex != FIELDING_POSITION_NONE) {
                setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
        } else if (loc == COVER_LOCATION_MOUND_CUTOFF) {
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = -1;
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
            fielder->coverRole = COVER_ROLE_NONE;
            g_FieldingLogic.playerAtMoundCutoffLocation = 0;
            if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_INFIELD_SUPPORT && fielderIndex != FIELDING_POSITION_NONE) {
                setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
        }
    }
}

// .text:0x0003AE34 size:0x53C mapped:0x80679EC8
void autoMovement21_23_humanControlInitialSelectedFielders(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int angle;
    s16 loc;
    int selectedFielder;

    if (g_Ball.framesSinceHit <= 0) {
        return;
    }

    if (fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_NOT_STARTED) {
        fielder->fielderIsInitialOutfielderSelectedInd = FALSE;
        if (g_FieldingLogic.selectedFielder_stored == fielderIndex && fielderIndex >= FIELDING_POSITION_LEFT_FIELD &&
            fielderIndex <= FIELDING_POSITION_RIGHT_FIELD) {
            fielder->fielderIsInitialOutfielderSelectedInd = TRUE;
        }
        fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_TRACKING;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BATTING) {
        return;
    }

    switch (updateFielderPositionAndVelocityForSpecialActions(fielderIndex)) {
    case FIELDER_SPECIAL_MOVE_HELD:
        return;
    case FIELDER_SPECIAL_MOVE_ACTION:
        break;
    default:
        if (fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_TRACKING) {
            if (g_Ball.framesSinceHit == fielder->lockoutDuration) {
                fielderTrackingBall_initialVariableSetting(fielderIndex);
            }
            if (fielder->catchAnimation != CATCH_ANIMATION_NONE) {
                fielderMovement_VelocityDuringCatchAnimations(fielderIndex);
                fielder->movingFramesCounter = 0;
                fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_FINISHED;
            } else {
                fielderTrackingBall_updateVariables(fielderIndex);
            }
            updateFielderMovementIfNoBall(fielderIndex);
        } else {
            if (fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_FINISHED) {
                g_FieldingLogic.secondaryFielderActiveInd = 0;
            }

            angle = fielderControlStick_continuousAngleHistory[0];
            if (g_FieldingLogic.playOverInd != 0) {
                angle = -1;
            }
            fielder->movementAngle = angle;

#if VERSION >= VERSION_US
            if (g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] == 0 &&
                angle >= 0 && fielder->framesSinceStartedMoving > 10) {
                g_FieldingLogic.ballHolderTargetBase = -1;
            }
#endif

            if (angle >= 0) {
                FielderDash* dash = g_FieldingLogic.dashPtr;
                if (dash->sprintingState != DASH_STATE_SLOWDOWN_MOVING && dash->sprintingState != DASH_STATE_SLOWDOWN_STILL) {
                    if (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_B) {
                        dash->framesSinceLastDashInput = 0;
                    }
                    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0 &&
                        g_Practice.practice_fielding_enableSprinting != 0) {
                        g_FieldingLogic.dashPtr->framesSinceLastDashInput = 0;
                    }
                }
            }

            moveFielder_CheckForAndSetJump(fielderIndex);
        }
        break;
    }

    if (g_Ball.ballState != BALL_STATE_HIT && g_Ball.ballState != BALL_STATE_LOOSE) {
        if (fielder->locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_CUTOFF);
        } else {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
        }

        if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
            fielder->writeOnly_stopReason = 3;
        } else {
            fielder->writeOnly_stopReason = 2;
        }

        g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
    }

    loc = fielder->locationResponsibleForCovering;
    if (loc >= 0 && loc <= COVER_LOCATION_THIRD && fielder->distanceToBases[loc] > 3.0f) {
        releaseCoverAssignment(fielderIndex);
    }

    selectedFielder = g_FieldingLogic.selectedFielder;
    if (selectedFielder != fielderIndex) {
        InMemFielder* selFielder = &g_Fielders[selectedFielder];
#ifndef __MWERKS__
        if (selectedFielder == FIELDING_POSITION_NONE) { // BUG: -1 reads the runners, which come before g_Fielders on the console
            selFielder = (InMemFielder*)((u8*)g_Runners + sizeof(g_Runners) - sizeof(InMemFielder));
        }
#endif

        if (g_Ball.framesSinceHit >= fielderSelectionConsts[VIDEO_RATE][0] && g_FieldingLogic.secondaryFielderActiveInd == 0 &&
            ((selFielder->closingInOnCatchingFlyBall == 1 &&
              fielder->distanceFromEachFielder[selectedFielder] < 15.0f) ||
             (selFielder->catchAnimation != CATCH_ANIMATION_NONE && selFielder->autoCatch0_noCatchAnimationOnly1 == 0))) {
            stopFielderAtCurrentPosition(fielderIndex);
        }
    }
}

// .text:0x0003ACC0 size:0x174 mapped:0x80679D54
void updateFielderMovementIfNoBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    do {
        if (g_Ball.fielderWithBallIndexStored >= 0) {
            break;
        }
        if (fielderIndex != g_FieldingLogic.selectedFielder) {
            return;
        }
        if (g_FieldingLogic.secondaryFielderActiveInd != 0) {
            return;
        }
        if (g_Ball.framesSinceHit < fielderSelectionConsts[VIDEO_RATE][0]) {
            return;
        }
        if (g_Ball.framesSinceHit >= fielderSelectionConsts[VIDEO_RATE][1]) {
            break;
        }
        if (fielderControlStick_continuousAngleHistory[0] >= 0 && (g_FieldingLogic.fielderInputs & INPUT_BUTTON_B)) {
            break;
        }
        if (ACTIVE_TUTORIAL() && g_Practice.practice_fielding_enableSprinting != 0) {
            break;
        }
        if (fielder->fielderIsInitialOutfielderSelectedInd != 0 && fielderIndex >= FIELDING_POSITION_LEFT_FIELD &&
            fielderIndex <= FIELDING_POSITION_RIGHT_FIELD && g_Ball.ballZoneAwayFromHome == BALL_ZONE_IF_GRASS) {
            return;
        }
        if (currentStickDirection < 0) {
            return;
        }
        if (fielder->runningAngle < 0) {
            if (g_Ball.framesSinceHit > fielder->lockoutDuration + 3) {
                break;
            }
        } else {
            if (getDifferenceInAngle(currentStickDirection, fielder->runningAngle) < fielderSelectionConsts[VIDEO_RATE][2]) {
                break;
            }
        }
        return;
    } while (0);
    fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_FINISHED;
    fielder->fielderIsInitialOutfielderSelectedInd = 0;
}

// .text:0x0003ABF0 size:0xD0 mapped:0x80679C84
void stopFielderIfSelectedFielderCatching(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int selectedFielder = g_FieldingLogic.selectedFielder;
    InMemFielder* selected = &g_Fielders[selectedFielder];

    if (g_Ball.framesSinceHit < fielderSelectionConsts[VIDEO_RATE][0]) {
        return;
    }

    if (g_FieldingLogic.secondaryFielderActiveInd != 0) {
        return;
    }

    if (!(selected->closingInOnCatchingFlyBall == 1 &&
          fielder->distanceFromEachFielder[selectedFielder] < 15.0f)) {
        if (selected->catchAnimation == CATCH_ANIMATION_NONE ||
            selected->autoCatch0_noCatchAnimationOnly1 != 0) {
            return;
        }
    }

    g_Fielders[fielderIndex].IntendedLocation.x = fielder->pos.x;
    g_Fielders[fielderIndex].IntendedLocation.y = fielder->pos.y;
    g_Fielders[fielderIndex].IntendedLocation.z = fielder->pos.z;
    g_Fielders[fielderIndex].velocityX = 0.0f;
    g_Fielders[fielderIndex].velocityZ = 0.0f;
    g_Fielders[fielderIndex].currentVelocity = 0.0f;
    g_Fielders[fielderIndex].distanceFromAutoLocation = 0.0f;
}

// .text:0x0003AAF8 size:0xF8 mapped:0x80679B8C
void updateHumanFielderMovementAngle(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int angle = fielderControlStick_continuousAngleHistory[0];
    FielderDash* dash;

    if (g_FieldingLogic.playOverInd != 0) {
        angle = -1;
    }
    fielder->movementAngle = angle;

#if VERSION >= VERSION_US
    if (g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] == 0) {
        if (angle >= 0) {
            if (fielder->framesSinceStartedMoving > 10) {
                g_FieldingLogic.ballHolderTargetBase = -1;
            }
        }
    }

#endif
    if (angle < 0) {
        return;
    }

    dash = g_FieldingLogic.dashPtr;
    if (dash->sprintingState == DASH_STATE_SLOWDOWN_MOVING) {
        return;
    }
    if (dash->sprintingState == DASH_STATE_SLOWDOWN_STILL) {
        return;
    }

    if (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_B) {
        dash->framesSinceLastDashInput = 0;
    }

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        return;
    }

    if (g_Practice.instructionNumber < 0) {
        return;
    }

    if (g_Practice.practice_fielding_enableSprinting == 0) {
        return;
    }

    g_FieldingLogic.dashPtr->framesSinceLastDashInput = 0;
}

// .text:0x0003A584 size:0x574 mapped:0x80679618
void moveFielder_CheckForAndSetJump(int fielderIndex) {
    // Kept gotos: as an inline with returns this is too large for the compiler to inline.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int minigameIdx;
    int collided;
    VecXYZ scratch;
    BOOL performedJump;
#if VERSION >= VERSION_JP // in the demos a fielder who runs into something keeps the dash
    BOOL needDashReset;
#endif
    f32 velo;
    int movementAngle;

#if VERSION >= VERSION_JP // in the demos a fielder who runs into something keeps the dash
    needDashReset = FALSE;
#endif

    minigameIdx = fielderIndex;
    if (g_d_GameSettings.minigamesEnabled) {
        minigameIdx = minigameFielderAnimationIndex(fielderIndex);
    }

    if (fielder->catchAnimation != CATCH_ANIMATION_NONE) {
        fielderMovement_VelocityDuringCatchAnimations(fielderIndex);
        fielder->movingFramesCounter = 0;
    } else {
        movementAngle = fielder->movementAngle;

        performedJump = tryStartFielderJump(fielderIndex);

        if (!performedJump) {
            if (g_FieldingLogic.dashPtr->sprintingState == DASH_STATE_SLOWDOWN_STILL &&
                g_FieldingLogic.dashPtr->dashingFielderIndex == fielderIndex) {
                fielder->currentVelocity = g_FieldingLogic.dashPtr->sprintSpeedMultiplier * fielder->joggingSpeed;
                fielder->velocityX = g_FieldingLogic.dashPtr->dirX * fielder->currentVelocity;
                fielder->velocityZ = g_FieldingLogic.dashPtr->dirZ * fielder->currentVelocity;
            } else {
                if (movementAngle < 0) {
                    if (g_FieldingLogic.dashPtr->dashingFielderIndex == fielderIndex) {
                        fielder->currentVelocity =
                            g_FieldingLogic.dashPtr->sprintSpeedMultiplier * fielder->joggingSpeed;
                        SATURATING_INCREMENT(fielder->movingFramesCounter);
                    } else {
                        if (fielder->unused_keepVelocityFrames != 0) {
                            fielder->currentVelocity = fielder->lastFrameVelocityUpToBase;
                        } else {
                            fielder->currentVelocity = 0.0f;
                        }

                        if (!(fielder->currentVelocity > 0.0f)) {
                            fielder->standingStillInd = TRUE;
                            goto end;
                        }
                    }
                } else {
                    SATURATING_INCREMENT(fielder->movingFramesCounter);

                    if (g_Ball.fielderWBallIndex == fielderIndex &&
                        fielder->movingFramesCounter <=
                            specialFielderActionConstants[VIDEO_RATE].ballHolderMoveDelayFrames) {
                        fielder->currentVelocity = 0.0f;
                        fielder->standingStillInd = TRUE;
                    } else {
                        fielder->desiredMovementDirection2 = shortAngleToRad_Capped(movementAngle);

                        if (fielder->standingStillInd == 4 || fielder->standingStillInd == TRUE) {
                            fielder->desiredMovementDirectionFPrev1 = fielder->desiredMovementDirection2;
                            fielder->desiredMovementDirectionFPrev2 = fielder->desiredMovementDirection2;
                            fielder->desiredMovementDirectionFPrev3 = fielder->desiredMovementDirection2;
                            fielder->desiredMovementDirectionFPrev4 = fielder->desiredMovementDirection2;
                            fielder->desiredMovementDirectionFPrev5 = fielder->desiredMovementDirection2;
                        }

                        setFielderJogVelocity(fielderIndex);
                        fielder->standingStillInd = FALSE;
                        fielder->always0_notStandingStillInd = 0;
                    }

                    if (!(fielder->currentVelocity > 0.0f)) {
                        goto end;
                    }
                }

                velo = fielder->currentVelocity;
                if (g_Ball.fielderWBallIndex == fielderIndex) {
                    if (checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation,
                                           FIELDING_ABILITY_BALL_DASH)) {
                        velo = velo * ballDashSpeedMultiplier;
#if VERSION >= VERSION_JP // the demos have no Ball Dash flag
                        ((CharacterModel*)hugeAnimStruct.objects[minigameIdx])->ballDashing = 1;
#endif
                        if (fielder->framesSinceStartedMoving == 1) {
                            starSparks_startForFieldingAbility(hugeAnimStruct.objects[minigameIdx], FIELDING_ABILITY_BALL_DASH);
                        }
                    }
                }

                fielder->velocityX = velo * (f32)cos(fielder->desiredMovementDirection2);
                fielder->velocityZ = velo * (f32)sin(fielder->desiredMovementDirection2);
            }

            collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
            if (collided == 1) {
#if VERSION >= VERSION_JP // in the demos a fielder who runs into something keeps the dash
                needDashReset = TRUE;
#endif
                fielder->currentVelocity = 0.0f;
#if VERSION >= VERSION_JP // in the demos only the fielder's speed becomes 0 here, not the movement of this frame
                fielder->velocityX = 0.0f;
                fielder->velocityZ = 0.0f;
#endif
            } else if (collided == 2) {
                if (scratch.x > 55.0f || scratch.x < -55.0f) {
                    fielder->currentVelocity = 0.0f;
                } else {
#if VERSION >= VERSION_JP // in the demos only the position changes here, not the movement of this frame
                    fielder->velocityX = 0.0f;
                    fielder->velocityZ = 0.0f;
#endif
                    fielder->pos.x = scratch.x;
                    fielder->pos.z = scratch.z;
                }
#if VERSION >= VERSION_JP // in the demos a fielder who runs into something keeps the dash
                needDashReset = TRUE;
#endif
            } else {
                fielder->pos.x += fielder->velocityX;
                fielder->pos.z += fielder->velocityZ;
            }

#if VERSION >= VERSION_JP // in the demos a fielder who runs into something keeps the dash
            if (needDashReset) {
                g_FieldingLogic.dashPtr->sprintLengthInFrames = 0;
                g_FieldingLogic.dashPtr->chargeLevel = 0;
                g_FieldingLogic.dashPtr->dashingFielderIndex = -1;
                g_FieldingLogic.dashPtr->numberOfDashInputs = 0;
            }
#endif
        }
    }

end:
    fielder->IntendedLocation.x = fielder->pos.x;
    fielder->IntendedLocation.z = fielder->pos.z;
    fielder->unused_movedThisFrame = 1;
}

// .text:0x0003A234 size:0x350 mapped:0x806792C8
void setFielderJogVelocity(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 speed = fielder->joggingSpeed;
    int idx = fielderIndex;
    int i;

    if (g_d_GameSettings.minigamesEnabled) {
        idx = minigameFielderAnimationIndex(fielderIndex);
    }

    if (fielder->framesSinceStartedMoving == 0) {
        int desiredAngle2 = radToShortAngle(fielder->desiredMovementDirection2);
        int desiredAngle = radToShortAngle(fielder->desiredMovementDirection);
        int ang = normalizeAngle(desiredAngle2 - desiredAngle);

        if (ang < ANGLE4K(45)) {
            fielder->runningVsLookingAngleCode = RUNNING_VS_LOOKING_FORWARD;
        } else if (ang < ANGLE4K(135)) {
            fielder->runningVsLookingAngleCode = 3;
        } else if (ang < ANGLE4K(225)) {
            fielder->runningVsLookingAngleCode = RUNNING_VS_LOOKING_BACKWARD;
        } else if (ang < ANGLE4K(315)) {
            fielder->runningVsLookingAngleCode = 2;
        } else {
            fielder->runningVsLookingAngleCode = RUNNING_VS_LOOKING_FORWARD;
        }

        if (fielder->standingStillInd != TRUE) {
            if (fielder->runningVsLookingAngleCode == RUNNING_VS_LOOKING_BACKWARD) {
                fielder->runningVsLookingAngleCode = RUNNING_VS_LOOKING_NOT_FROM_STILL_BACKWARD;
            } else {
                fielder->runningVsLookingAngleCode = RUNNING_VS_LOOKING_NOT_FROM_STILL;
            }
        }
    }

    if (fielder->runningVsLookingAngleCode == RUNNING_VS_LOOKING_NOT_FROM_STILL || fielder->runningVsLookingAngleCode == RUNNING_VS_LOOKING_NOT_FROM_STILL_BACKWARD) {
        fielder->currentVelocity =
            0.5f * fielder->runningAccelerationFactor + fielder->currentVelocity;
    } else {
        fielder->currentVelocity = fielder->currentVelocity + fielder->runningAccelerationFactor;
    }

    for (i = 0; i < fielder->attachedKlaptrapCount; i++) {
        speed = speed * klaptrapSpeedMultiplier;
    }

    if (fielder->currentVelocity > speed) {
        fielder->currentVelocity = speed;
    }

    if (g_FieldingLogic.dashPtr->dashingFielderIndex == fielderIndex) {
        fielder->currentVelocity = g_FieldingLogic.dashPtr->sprintSpeedMultiplier * speed;
    }

    if (g_Ball.fielderWBallIndex == fielderIndex) {
        if (checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation,
                              FIELDING_ABILITY_BALL_DASH)) {
            fielder->currentVelocity = fielder->currentVelocity * ballDashSpeedMultiplier;
#if VERSION >= VERSION_JP // the demos have no Ball Dash flag
            ((CharacterModel*)hugeAnimStruct.objects[idx])->ballDashing = 1;
#endif
            if (fielder->framesSinceStartedMoving == 1) {
                starSparks_startForFieldingAbility(hugeAnimStruct.objects[idx], FIELDING_ABILITY_BALL_DASH);
            }
        }
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        if ((s8)g_Minigame.starDashStarHolder == fielder->minigamePlayerSlot) {
            fielder->currentVelocity = fielder->currentVelocity * sD_starConsts[6];
        }
        if ((s8)g_Minigame.playerIDWithPowerup[0] == fielder->minigamePlayerSlot) {
            fielder->currentVelocity =
                fielder->currentVelocity * *g_Minigame.sD_powerupSpeedFactor;
        }
    }
}

// .text:0x0003A1FC size:0x38 mapped:0x80679290
void fielder_resetVelocity(int fielderIndex) {
    if (g_Fielders[fielderIndex].unused_keepVelocityFrames != 0) {
        g_Fielders[fielderIndex].currentVelocity = g_Fielders[fielderIndex].lastFrameVelocityUpToBase;
    } else {
        g_Fielders[fielderIndex].currentVelocity = 0.0f;
    }
}

/* ============================================================================
 * Fielder selection
 * Which fielder the human controls: in-air and landed-ball selection and the closest/optimal
 * fielder choosers.
 * ============================================================================ */

// .text:0x00039EB0 size:0x34C mapped:0x80678F44
void updateFielderSelection(void) {
    s16 selectedFielder;
    BOOL stillCountingDown = TRUE;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BATTING) {
        return;
    }

    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        return;
    }
    if (g_Ball.ballState == BALL_STATE_HELD) {
        return;
    }

#if VERSION >= VERSION_JP // the demos have no delay before the first selection
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.maxYOfHit > 7.0f) {
        if (g_Ball.framesSinceHit < specialFielderActionConstants[VIDEO_RATE].inAirSelectionDelayFrames) {
            return;
        }
    } else {
        if (g_Ball.framesSinceHit < specialFielderActionConstants[VIDEO_RATE].selectionDelayFrames) {
            return;
        }
    }
#endif

    if (g_Ball.ballState == BALL_STATE_THROWN) {
        if (g_Ball.framesUntilThrowReachesDest > 0 && g_Ball.fielderBeingThrownTo >= 0) {
            if (g_Ball.framesSinceThrowStarted == 2 && g_FieldingLogic.locationThrownTo != COVER_LOCATION_CUTOFF) {
                setPlayerWhoCanInterceptThrow();
            }
            return;
        }
    }

    g_FieldingLogic.fielderSelectionChangeCooldown--;
    if (g_FieldingLogic.fielderSelectionChangeCooldown > 0) {
        stillCountingDown = FALSE;
    } else {
        g_FieldingLogic.fielderSelectionChangeCooldown = 0;
    }

    if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] == 0) {
        if (g_FieldingLogic.fielderInputs & INPUT_TRIGGER_L) {
            return;
        }
    }

    selectedFielder = g_FieldingLogic.selectedFielder;

    if (selectedFielder >= 0 && g_Fielders[selectedFielder].clamberStatus != CLAMBER_STATUS_NONE) {
        return;
    }

    if (!stillCountingDown) {
        return;
    }
    if (g_FieldingLogic.always0_0137 != 0) {
        return;
    }
    if (g_Ball.catchAnimationTotalFrames != 0) {
        return;
    }

    {
        BOOL forceReselect = FALSE;

        if (selectedFielder < 0 && g_Ball.ballState == BALL_STATE_LOOSE) {
            forceReselect = TRUE;
        }

        if (g_FieldingLogic.knockoutFinished != 0 || forceReselect) {
            resetFielderSelection();

            if (g_FieldingLogic.selectedFielder >= 0) {
                g_FieldingLogic.knockoutFinished = 0;
            }
            return;
        }
    }

    if (g_FieldingLogic.tertiaryFielder >= 0) {
        fielderSelect_tertiaryFielderExists_determine2FieldersToKeep();
        return;
    }

    if (g_FieldingLogic.infielderSelectedOnPopFlyInd != 0) {
        if (selectedFielder == FIELDING_POSITION_SECOND_BASE || selectedFielder == FIELDING_POSITION_SHORTSTOP) {
            HandleMiddleInfieldSelection();
            return;
        }
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        updateInAirFielderSelection();
    } else {
        updateBallLandedFielderSelection();
    }
}

// .text:0x00039DC4 size:0xEC mapped:0x80678E58
void resetFielderSelection(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_FieldingLogic.fielderAutoMovementCode[i] = FIELDER_MOVEMENT_CODE_NONE;
        setFielderAutoMovementIfValid(i, AUTO_MOVEMENT_STAY_STILL);
        g_Fielders[i].ballTrackingTargetX = 10000.0f;
        g_Fielders[i].ballTrackingTargetZ = 0.0f;
    }

    g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.tertiaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    g_FieldingLogic.secondaryFielderActiveInd = 0;
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_HOME] = -1;
    g_FieldingLogic.baseCoveredInd[COVER_LOCATION_HOME] = 0;
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = -1;
    g_FieldingLogic.baseCoveredInd[COVER_LOCATION_FIRST] = 0;
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = -1;
    g_FieldingLogic.baseCoveredInd[COVER_LOCATION_SECOND] = 0;
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] = -1;
    g_FieldingLogic.baseCoveredInd[COVER_LOCATION_THIRD] = 0;

    selectClosestFielderBasedOnFutureCoord(0x78);
}

// .text:0x00039858 size:0x56C mapped:0x806788EC
void updateInAirFielderSelection(void) {
    s16 selectedFielderInit = g_FieldingLogic.selectedFielder;
    s16 secondaryFielderInit = g_FieldingLogic.secondaryFielder;
    InMemFielder* fielder = &g_Fielders[selectedFielderInit];
    int newFielder;

    if (secondaryFielderInit < 0) {
        if (g_FieldingLogic.secondaryFielderActiveInd == 0 && g_FieldingLogic.fielderSelectionChangeCooldown == 0) {
            selectAssignClosestFielder2();
        }
        return;
    }

    if (selectedFielderInit <= FIELDING_POSITION_SHORTSTOP && secondaryFielderInit >= FIELDING_POSITION_LEFT_FIELD) {
        if (g_Ball.hitTrajectory == HIT_TRAJECTORY_FLY || g_Ball.hitTrajectory == HIT_TRAJECTORY_FOUL_FLY) {
            if (g_FieldingLogic.secondaryFielder !=
                selectBestFielder(g_FieldingLogic.selectedFielder, g_FieldingLogic.secondaryFielder, 0,
                                  g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                  g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z)) {
                return;
            }
        } else if (!(3.0f + fielder->distanceFromHomePlate < g_Ball.ballDistanceFromHome)) {
            return;
        }
    } else {
        if (g_FieldingLogic.secondaryFielderActiveInd == 0) {
            return;
        }
        if (g_Ball.framesSinceHit < fielderSelectionConsts[VIDEO_RATE][3]) {
            return;
        }

        if (fielderControlStick_continuousAngleHistory[0] < 0 || (g_FieldingLogic.fielderInputs & INPUT_BUTTON_B) == 0) {
            f32 x;

            if (g_Ball.ballDistanceFromHome < (f32)fielderSelectionConsts[VIDEO_RATE][5]) {
                return;
            }
            x = g_Ball.physicsSubstruct.hitLandingSpotDistFromHome - (f32)fielderSelectionConsts[VIDEO_RATE][7];
            if (x > (f32)fielderSelectionConsts[VIDEO_RATE][6]) {
                x = (f32)fielderSelectionConsts[VIDEO_RATE][6];
            }
            if (g_Ball.ballDistanceFromHome < x) {
                return;
            }
        }

        if (g_Fielders[selectedFielderInit].distanceFromLandingSpot < selectionKeepFielderLandingSpotDist) {
            newFielder = selectedFielderInit;
        } else if (g_Fielders[secondaryFielderInit].distanceFromLandingSpot < selectionKeepFielderLandingSpotDist) {
            newFielder = secondaryFielderInit;
        } else {
            if (g_Ball.framesSinceHit < fielderSelectionConsts[VIDEO_RATE][4]) {
                int hist = fielderControlStick_continuousAngleHistory[0];
                if (hist > 0) {
                    int i;

                    for (i = 1; i < fielderSelectionConsts[VIDEO_RATE][8]; i++) {
                        s16 olderAngle = fielderControlStick_continuousAngleHistory[i];
                        if (olderAngle <= 0) {
                            break;
                        }
                        if (getDifferenceInAngle(hist, olderAngle) > ANGLE4K(45)) {
                            break;
                        }
                    }
                    if (i < fielderSelectionConsts[VIDEO_RATE][8]) {
                        return;
                    }
                } else {
                    return;
                }
            }
            newFielder = SelectBetterFielder(
                g_FieldingLogic.selectedFielder, g_FieldingLogic.secondaryFielder, 0,
                0.5f * (g_Fielders[g_FieldingLogic.selectedFielder].IntendedLocation.x +
                        g_Fielders[g_FieldingLogic.secondaryFielder].IntendedLocation.x),
                0.5f * (g_Fielders[g_FieldingLogic.selectedFielder].IntendedLocation.z +
                        g_Fielders[g_FieldingLogic.secondaryFielder].IntendedLocation.z));
        }

        if (newFielder < 0) {
            return;
        }

        if (newFielder == g_FieldingLogic.secondaryFielder) {
            if (g_FieldingLogic.fielderSentAfterHitBall < 0) {
                ifCurrentFielderIsTakingOverBaseCovering(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN);
            } else {
                setFielderAutoMovementIfValid(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
            setFielderAutoMovementIfValid(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);
            g_FieldingLogic.selectedFielder = g_FieldingLogic.secondaryFielder;
        } else {
            if (g_FieldingLogic.fielderSentAfterHitBall < 0) {
                ifCurrentFielderIsTakingOverBaseCovering(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN);
            } else {
                setFielderAutoMovementIfValid(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            }
            setFielderAutoMovementIfValid(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);
        }

        g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
        g_FieldingLogic.secondaryFielderActiveInd = FALSE;
        return;
    }

    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(g_FieldingLogic.secondaryFielder, TRUE);
    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
}

// .text:0x000393B0 size:0x4A8 mapped:0x80678444
void updateBallLandedFielderSelection(void) {
    InMemFielder* fielder = &g_Fielders[g_FieldingLogic.selectedFielder];
    int frame;
    int winner;

#ifndef __MWERKS__
    if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_NONE) { // BUG: -1 reads the runners, which come before g_Fielders on the console
        fielder = (InMemFielder*)((u8*)g_Runners + sizeof(g_Runners) - sizeof(InMemFielder));
    }
#endif

    if (g_Ball.framesSinceHit < 60) {
        if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_SECOND_BASE) {
            InMemFielder* other = &g_Fielders[FIELDING_POSITION_FIRST_BASE];

            for (frame = 2; frame < 30; frame += 2) {
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist > other->distanceFromHomePlate) {
                    break;
                }
            }

            if (frame < 30 && g_Ball.ballAngleFromHome > other->playerAngleFromHome &&
                g_Ball.ballAngleFromHome < fielder->playerAngleFromHome &&
                other->distanceFromHomePlate > 1.0f + g_Ball.ballDistanceFromHome) {
                winner = selectBestFielder(FIELDING_POSITION_FIRST_BASE, FIELDING_POSITION_SECOND_BASE, 0, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                            g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);
                if (winner == FIELDING_POSITION_FIRST_BASE) {
                    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(FIELDING_POSITION_FIRST_BASE, FALSE);
                    return;
                }
            }
        } else if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_SHORTSTOP) {
            InMemFielder* other = &g_Fielders[FIELDING_POSITION_THIRD_BASE];

            for (frame = 2; frame < 30; frame += 2) {
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist > other->distanceFromHomePlate) {
                    break;
                }
            }

            if (frame < 30 && g_Ball.ballAngleFromHome < other->playerAngleFromHome &&
                g_Ball.ballAngleFromHome > fielder->playerAngleFromHome &&
                other->distanceFromHomePlate > 1.0f + g_Ball.ballDistanceFromHome) {
                winner = selectBestFielder(FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_SHORTSTOP, 0, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                            g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);
                if (winner == FIELDING_POSITION_THIRD_BASE) {
                    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(FIELDING_POSITION_THIRD_BASE, FALSE);
                    return;
                }
            }
        }
    }

    if (g_FieldingLogic.secondaryFielder >= 0) {
        f32 x;
        f32 z;

        if (g_FieldingLogic.selectedFielder > FIELDING_POSITION_SHORTSTOP) {
            return;
        }
        if (g_FieldingLogic.secondaryFielder < FIELDING_POSITION_LEFT_FIELD) {
            return;
        }

        x = g_Ball.physicsSubstruct.futureCoordsAndDist[30].pos.x;
        z = g_Ball.physicsSubstruct.futureCoordsAndDist[30].pos.z;

        winner = FIELDING_POSITION_NONE;
        if (g_Ball.ballVelocity < 0.2f || g_Ball.ballState == BALL_STATE_LOOSE) {
            if (g_Ball.ballVelocity < 0.1f && g_Ball.ballState == BALL_STATE_HIT &&
                g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && fielder->distanceFromHomePlate > g_Ball.ballDistanceFromHome &&
                fielder->groundDistanceFromBall < 5.0f) {
                setFielderAutoMovementIfValid(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
            }
            winner = selectBestFielder(g_FieldingLogic.selectedFielder, g_FieldingLogic.secondaryFielder, 0, x, z);
        } else {
            if (3.0f + fielder->distanceFromHomePlate < g_Ball.ballDistanceFromHome) {
                winner = selectBestFielder(g_FieldingLogic.selectedFielder, g_FieldingLogic.secondaryFielder, 0, x, z);
            }
        }

        if (g_FieldingLogic.secondaryFielder != winner) {
            return;
        }
    } else {
        if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_LANDED && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL && g_Ball.ballState != BALL_STATE_LOOSE) {
            return;
        }
        if (!(g_Ball.ballVelocity < DEMO_VALUE(0.2f, 0.25f))) {
            return;
        }
        if (!(g_Fielders[g_FieldingLogic.selectedFielder].distanceFromBall > 8.0f)) {
            return;
        }
        selectClosestFielderBasedOnFutureCoord(30);
        return;
    }

    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(g_FieldingLogic.secondaryFielder, TRUE);
    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
}

// .text:0x00038FF8 size:0x3B8 mapped:0x8067808C
void fielderSelect_tertiaryFielderExists_determine2FieldersToKeep(void) {
    // Kept gotos: both outcomes are shared by several tests, and copying them adds code.
    InMemFielder* fielder = &g_Fielders[g_FieldingLogic.selectedFielder];
    f32 threshold = fielder->distanceFromHomePlate;
    int frame;
    int winner;

    for (frame = 1; frame < 61; frame += 3) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist > threshold) {
            break;
        }
    }

    if (g_FieldingLogic.selectedFielder != FIELDING_POSITION_CATCHER) {
        if (frame <= 1) {
            goto noTertiary;
        }

        if (fielder->groundDistanceFromBall < 2.5f) {
            if (currentStickDirection >= 0) {
                int angle = calculateAngleFromCoordinates(g_Ball.ballPosition.x - fielder->pos.x,
                                                           g_Ball.ballPosition.z - fielder->pos.z);
                if (getDifferenceInAngle(currentStickDirection, angle) < 0x100) {
                    goto pickPrimary;
                }
            }

            if (g_FieldingLogic.selectedFielder >= FIELDING_POSITION_FIRST_BASE &&
                g_FieldingLogic.selectedFielder <= FIELDING_POSITION_SHORTSTOP) {
                if (g_Ball.hitPlayType == HIT_PLAY_TYPE_GROUNDER || g_Ball.hitPlayType == HIT_PLAY_TYPE_INFIELD_LINER) {
                    goto pickPrimary;
                }
            }
        }
    }

    if (g_Fielders[g_FieldingLogic.selectedFielder].nonCatchFlyBallStratInd == 0 ||
        g_Fielders[g_FieldingLogic.secondaryFielder].nonCatchFlyBallStratInd == 0) {
        winner = selectBestFielder(g_FieldingLogic.selectedFielder, g_FieldingLogic.secondaryFielder, 3,
                                    g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                    g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
    } else {
        winner = selectBestFielder(g_FieldingLogic.selectedFielder, g_FieldingLogic.secondaryFielder, 3,
                                    g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                    g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);
    }

    if (winner >= 0) {
        if (winner == g_FieldingLogic.secondaryFielder) {
            goto noTertiary;
        }
        if (winner == g_FieldingLogic.selectedFielder) {
            goto pickPrimary;
        }
    }

    if (g_Ball.framesSinceHit > 90) {
        if (g_Ball.framesSinceBallHitGroundOrWasCaught >= 0) {
            goto pickPrimary;
        }
        if (g_Fielders[g_FieldingLogic.selectedFielder].distanceFromLandingSpot <=
            g_Fielders[g_FieldingLogic.secondaryFielder].distanceFromLandingSpot) {
            goto pickPrimary;
        }
        goto noTertiary;
    } else {
        return;
    }

pickPrimary:
    g_FieldingLogic.secondaryFielderActiveInd = FALSE;
    if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_PITCHER) {
        return;
    }
    goto tailShift;

noTertiary:
    if (g_FieldingLogic.infielderSelectedOnPopFlyInd &&
        (g_FieldingLogic.secondaryFielder == FIELDING_POSITION_SECOND_BASE ||
         g_FieldingLogic.secondaryFielder == FIELDING_POSITION_SHORTSTOP)) {
        HandleMiddleInfieldSelection();
        if (g_FieldingLogic.infielderSelectedOnPopFlyInd) {
            if (g_Ball.ballDistanceFromHome - 3.0f > g_Fielders[g_FieldingLogic.selectedFielder].distanceFromHomePlate) {
                setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(g_FieldingLogic.secondaryFielder, TRUE);
            } else {
                return;
            }
        }
    } else {
        setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(g_FieldingLogic.secondaryFielder, TRUE);
    }

tailShift:
    g_FieldingLogic.secondaryFielder = g_FieldingLogic.tertiaryFielder;
    g_FieldingLogic.tertiaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.secondaryFielderActiveInd = FALSE;
}

// .text:0x00038D10 size:0x2E8 mapped:0x80677DA4
void HandleMiddleInfieldSelection(void) {
    int newFielder;

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR &&
        (g_FieldingLogic.selectedFielder == FIELDING_POSITION_SECOND_BASE ||
         g_FieldingLogic.selectedFielder == FIELDING_POSITION_SHORTSTOP) &&
        g_Fielders[g_FieldingLogic.selectedFielder].distanceFromLandingSpot <
            g_Fielders[g_FieldingLogic.selectedFielder].hitbox[0]) {
        newFielder = g_FieldingLogic.selectedFielder;
    } else {
        f32 x;
        f32 z;

        if ((g_Fielders[FIELDING_POSITION_SECOND_BASE].nonCatchFlyBallStratInd == 0 ||
             g_Fielders[FIELDING_POSITION_SHORTSTOP].nonCatchFlyBallStratInd == 0) &&
            g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        } else {
            f32 threshold = 0.5f * (g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate +
                                    g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate);
            int frame;

            for (frame = 1; frame < 121; frame += 3) {
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist > threshold) {
                    break;
                }
            }

            x = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
            z = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        }

        newFielder = SelectBetterFielder(FIELDING_POSITION_SECOND_BASE, FIELDING_POSITION_SHORTSTOP, 1, x, z);

        if (newFielder < 0) {
            if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW && currentStickDirection > ANGLE4K(225) &&
                currentStickDirection < ANGLE4K(315)) {
                g_FieldingLogic.infielderSelectedOnPopFlyInd = FALSE;
            }
            return;
        }
    }

    if (newFielder == FIELDING_POSITION_SECOND_BASE) {
        setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(FIELDING_POSITION_SECOND_BASE, TRUE);
        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
    } else {
        setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(FIELDING_POSITION_SHORTSTOP, TRUE);
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
    }

    g_FieldingLogic.infielderSelectedOnPopFlyInd = FALSE;
}

// .text:0x00038790 size:0x580 mapped:0x80677824
void setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(int newFielder, int useHumanControlMovement) {
    InMemFielder* fielder = &g_Fielders[newFielder];
    int priorSelectedFielder = g_FieldingLogic.selectedFielder;
    s16 loc;
    s16 hist;

    if (newFielder < 0) {
        return;
    }
    if (newFielder == priorSelectedFielder) {
        return;
    }

    if (g_Ball.ballState == BALL_STATE_HIT &&
        g_Ball.ballAngleFromHome >= 0x3d8 && g_Ball.ballAngleFromHome < 0x428) {
        if (priorSelectedFielder == FIELDING_POSITION_SECOND_BASE && newFielder == FIELDING_POSITION_SHORTSTOP &&
            fielder->locationResponsibleForCovering == COVER_LOCATION_SECOND &&
            fielder->distanceFromEachFielder[FIELDING_POSITION_SECOND_BASE] < 8.0f) {
            return;
        }
        if (priorSelectedFielder == FIELDING_POSITION_SHORTSTOP && newFielder == FIELDING_POSITION_SECOND_BASE &&
            fielder->locationResponsibleForCovering == COVER_LOCATION_SECOND &&
            fielder->distanceFromEachFielder[FIELDING_POSITION_SHORTSTOP] < 8.0f) {
            return;
        }
    }

    if (g_Ball.ballState == BALL_STATE_HIT &&
        g_Ball.hitPlayType <= HIT_PLAY_TYPE_DEEP_OUTFIELD && newFielder == FIELDING_POSITION_CATCHER) {
        hist = fielderControlStick_continuousAngleHistory[0];
        if (hist >= ANGLE4K(180) || hist == 0) {
            return;
        }
    }

    g_FieldingLogic.selectedFielder = newFielder;

    if (useHumanControlMovement == FALSE) {
        setFielderAutoMovementIfValid(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
    } else {
        setFielderAutoMovementIfValid(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);
    }

    loc = fielder->locationResponsibleForCovering;
    if (loc >= 0 && loc <= COVER_LOCATION_MOUND_CUTOFF) {
        if (fielder->locationResponsibleForCovering >= 0) {
            if (fielder->locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
                if (g_FieldingLogic.fielderAssignedLocationIndex[loc] == newFielder) {
                    g_FieldingLogic.fielderAssignedLocationIndex[loc] = FIELDING_POSITION_NONE;
                    g_FieldingLogic.baseCoveredInd[loc] = FALSE;
                }
                fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
                fielder->coverRole = COVER_ROLE_NONE;
                if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_COVER_BASE) {
                    setFielderAutoMovementIfValid(newFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                }
            } else if (loc == COVER_LOCATION_MOUND_CUTOFF) {
                fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
                fielder->coverRole = COVER_ROLE_NONE;
                g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = FIELDING_POSITION_NONE;
                g_FieldingLogic.playerAtMoundCutoffLocation = 0;
                if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_INFIELD_SUPPORT) {
                    setFielderAutoMovementIfValid(newFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                }
            }
        }
    }

    if (g_FieldingLogic.selectedFielder == g_FieldingLogic.cutoffFielderIndex) {
        g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    }

    if (priorSelectedFielder >= 0) {
        if (priorSelectedFielder >= FIELDING_POSITION_LEFT_FIELD) {
            setFielderAutoMovementIfValid(priorSelectedFielder, AUTO_MOVEMENT_TRACK_BALL);
        } else if (g_Ball.ballState == BALL_STATE_HIT) {
            if (g_Fielders[priorSelectedFielder].distanceFromHomePlate > 3.0f + fielder->distanceFromHomePlate) {
                setFielderAutoMovementIfValid(priorSelectedFielder, AUTO_MOVEMENT_TRACK_BALL);
            } else if (g_Fielders[priorSelectedFielder].locationResponsibleForCovering == COVER_LOCATION_CUTOFF) {
                setFielderAutoMovementIfValid(priorSelectedFielder, AUTO_MOVEMENT_CUTOFF);
            } else {
                setFielderAutoMovementIfValid(priorSelectedFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
                g_Fielders[priorSelectedFielder].writeOnly_stopReason = 4;
            }
        } else {
            setFielderAutoMovementIfValid(priorSelectedFielder, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
            g_Fielders[priorSelectedFielder].writeOnly_stopReason = 4;
        }
    }

    if (g_Ball.framesSinceHit < 30) {
        g_FieldingLogic.fielderSelectionChangeCooldown = FRAMES(20);
    } else {
        g_FieldingLogic.fielderSelectionChangeCooldown = FRAMES(45);
    }
}

// .text:0x00038304 size:0x48C mapped:0x80677398
void selectAssignClosestFielder2(void) {
    s16 fielderIndex;
    f32 rankDist[3];
    f32 landingDist;
    BOOL isFarPlay;
    int newFielder;

    if ((fielderIndex = g_FieldingLogic.selectedFielder) >= 0 &&
        g_Fielders[fielderIndex].distanceFromLandingSpot < 5.0f) {
        return;
    }

    landingDist = g_Ball.physicsSubstruct.hitLandingSpotDistFromHome;
    isFarPlay = FALSE;

    if (landingDist > 50.0f) {
        if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD) {
            isFarPlay = TRUE;
        } else if (g_Ball.ballDistanceFromHome - 5.0f > g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate &&
                   g_Ball.ballDistanceFromHome - 5.0f > g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate &&
                   g_Ball.ballDistanceFromHome - 5.0f > g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate &&
                   g_Ball.ballDistanceFromHome - 5.0f > g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate) {
            isFarPlay = TRUE;
        }
    }

    if (landingDist > 68.0f || isFarPlay) {
        int closestOutfielder, secondOutfielder;
        f32 distA = g_Fielders[FIELDING_POSITION_LEFT_FIELD].distanceFromLandingSpot;
        f32 distB = g_Fielders[FIELDING_POSITION_RIGHT_FIELD].distanceFromLandingSpot;

        if (distA < distB) {
            f32 distC = g_Fielders[FIELDING_POSITION_CENTER_FIELD].distanceFromLandingSpot;
            if (distA < distC) {
                closestOutfielder = FIELDING_POSITION_LEFT_FIELD;
                secondOutfielder = FIELDING_POSITION_CENTER_FIELD;
            } else {
                closestOutfielder = FIELDING_POSITION_CENTER_FIELD;
                secondOutfielder = FIELDING_POSITION_LEFT_FIELD;
            }
        } else {
            f32 distC = g_Fielders[FIELDING_POSITION_CENTER_FIELD].distanceFromLandingSpot;
            if (distB < distC) {
                closestOutfielder = FIELDING_POSITION_RIGHT_FIELD;
                secondOutfielder = FIELDING_POSITION_CENTER_FIELD;
            } else {
                closestOutfielder = FIELDING_POSITION_CENTER_FIELD;
                secondOutfielder = FIELDING_POSITION_RIGHT_FIELD;
            }
        }

        if (g_Fielders[closestOutfielder].distanceFromLandingSpot + 20.0f < g_Fielders[secondOutfielder].distanceFromLandingSpot) {
            newFielder = closestOutfielder;
        } else {
            newFielder = selectBestFielder(closestOutfielder, secondOutfielder, 0, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                            g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
        }
    } else {
        InMemFielder* f;
        int i;
        int rankIndex[3];

        rankDist[0] = rankDist[1] = rankDist[2] = 999.9f;
        rankIndex[0] = rankIndex[1] = rankIndex[2] = FIELDING_POSITION_NONE;

        for (f = &g_Fielders[FIELDING_POSITION_PITCHER], i = 0; i < PLAYERS_PER_TEAM; f++, i++) {
            f32 dist = f->distanceFromLandingSpot;
            if (rankDist[0] > dist) {
                rankDist[2] = rankDist[1];
                rankIndex[2] = rankIndex[1];
                rankDist[1] = rankDist[0];
                rankIndex[1] = rankIndex[0];
                rankDist[0] = dist;
                rankIndex[0] = i;
            } else if (rankDist[1] > dist) {
                rankDist[2] = rankDist[1];
                rankIndex[2] = rankIndex[1];
                rankDist[1] = dist;
                rankIndex[1] = i;
            } else if (rankDist[2] > dist) {
                rankDist[2] = dist;
                rankIndex[2] = i;
            }
        }

        if (landingDist > 40.0f) {
            if (rankDist[0] <= 8.0f && rankIndex[0] == fielderIndex) {
                newFielder = rankIndex[0];
            } else if (rankDist[1] - rankDist[0] > 20.0f) {
                newFielder = rankIndex[0];
            } else if (rankDist[2] - rankDist[1] > 20.0f) {
                newFielder = selectBestFielder(rankIndex[0], rankIndex[1], 0, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
            } else {
                newFielder = selectBestOfThreeFielders(rankIndex[0], rankIndex[1], rankIndex[2], g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                        g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
            }
        } else {
            newFielder = selectBestOfThreeFielders(rankIndex[0], rankIndex[1], rankIndex[2], g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                    g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
        }
    }

    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(newFielder, 0);
}

// .text:0x00038234 size:0xD0 mapped:0x806772C8
void selectFielderByHitType(void) {
    u8 hitPlayType = g_Ball.hitPlayType;

    if (hitPlayType <= HIT_PLAY_TYPE_INFIELD_POPUP || hitPlayType == HIT_PLAY_TYPE_FOUL) {
        SelectOptimalFielder();
        return;
    }

    if (g_Ball.maxYOfHit > 7.0f) {
        selectAssignClosestFielder2();
        return;
    }

    if (g_Ball.maxYOfHit < 4.0f) {
        SelectOptimalFielder();
        return;
    }

    if (g_Ball.hitHeightAt33m > 5.0f) {
        selectAssignClosestFielder2();
        return;
    }

    if (g_Ball.ballDistanceFromHome < 60.0f) {
        s16 angle = fielderControlStick_continuousAngleHistory[0];
        if (angle >= 0x900 && angle < 0xf00) {
            selectAssignClosestFielder2();
            return;
        }
        SelectOptimalFielder();
        return;
    }

    selectAssignClosestFielder2();
}

// .text:0x00038000 size:0x234 mapped:0x80677094
void SelectOptimalFielder(void) {
    sAng ballAngle = g_Ball.ballAngleFromHome;
    int futureFrame = 30;
    int candidateFielder = 0;
    f32 velocityThreshold = 5.0f;
    f32 velocityOverThreshold;
    f32 maxDist;
    int newFielder;

    if (ballAngle >= ANGLE4K(180)) {
        newFielder = FIELDING_POSITION_CATCHER;
    } else {
        if (ballAngle < 0x300 &&
            (ballAngle < g_Fielders[FIELDING_POSITION_FIRST_BASE].playerAngleFromHome ||
             getDifferenceInAngle(ballAngle, g_Fielders[FIELDING_POSITION_SECOND_BASE].playerAngleFromHome) >= 0x100)) {
            maxDist = g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate;
            candidateFielder = FIELDING_POSITION_RIGHT_FIELD;
        } else if (ballAngle > 0x500 &&
                   (ballAngle >= g_Fielders[FIELDING_POSITION_THIRD_BASE].playerAngleFromHome ||
                    getDifferenceInAngle(ballAngle, g_Fielders[FIELDING_POSITION_SHORTSTOP].playerAngleFromHome) >= 0x100)) {
            maxDist = g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate;
            candidateFielder = FIELDING_POSITION_LEFT_FIELD;
        } else if (ballAngle < g_Fielders[FIELDING_POSITION_SECOND_BASE].playerAngleFromHome) {
            if (g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate >=
                g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate) {
                maxDist = g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate;
            } else {
                maxDist = g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate;
            }
        } else if (ballAngle >= g_Fielders[FIELDING_POSITION_SHORTSTOP].playerAngleFromHome) {
            if (g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate >=
                g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate) {
                maxDist = g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate;
            } else {
                maxDist = g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate;
            }
        } else {
            if (g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate >=
                g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate) {
                maxDist = g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate;
            } else {
                maxDist = g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate;
            }
        }

        if (g_Ball.ballVelocity > 0.3f) {
            velocityOverThreshold = g_Ball.ballVelocity - 0.3f;
            velocityThreshold -= 10.0f * velocityOverThreshold;
            futureFrame += (int)(100.0f * velocityOverThreshold);
        }

        if (maxDist + velocityThreshold > g_Ball.ballDistanceFromHome) {
            newFielder = selectInfielderFromStickDirection();
        } else {
            f32 x = g_Ball.physicsSubstruct.futureCoordsAndDist[futureFrame].pos.x;
            f32 z = g_Ball.physicsSubstruct.futureCoordsAndDist[futureFrame].pos.z;
            newFielder = SelectClosestFielder2(x, z);
            if (candidateFielder == FIELDING_POSITION_RIGHT_FIELD && newFielder == FIELDING_POSITION_SECOND_BASE) {
                newFielder = FIELDING_POSITION_RIGHT_FIELD;
            }
            if (candidateFielder == FIELDING_POSITION_LEFT_FIELD && newFielder == FIELDING_POSITION_SHORTSTOP) {
                newFielder = FIELDING_POSITION_LEFT_FIELD;
            }
        }
    }

    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(newFielder, FALSE);
}

// .text:0x000378B4 size:0x74C mapped:0x80676948
int selectInfielderFromStickDirection(void) {
    int result = FIELDING_POSITION_NONE;
    int stickAngle = fielderControlStick_continuousAngleHistory[0];
    s32 ballAngle = g_Ball.ballAngleFromHome;
    s32 angleDiff = ANGLE4K(180);

    if (fielderControlStick_continuousAngleHistory[0] >= 0 && fielderControlStick_continuousAngleHistory[3] >= 0) {
        angleDiff =
            __abs(fielderControlStick_continuousAngleHistory[0] - fielderControlStick_continuousAngleHistory[3]);
        if (angleDiff > ANGLE4K(180)) {
            angleDiff = 0x1000 - angleDiff;
        }
    }

    do {
        if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_PITCHER) {
            s16 pitcherAngle = g_Fielders[FIELDING_POSITION_PITCHER].playerAngleFromHome;
            if (ballAngle >= pitcherAngle - 0x40 && ballAngle < pitcherAngle + 0x40) {
                if (g_Ball.ballDistanceFromHome - g_Fielders[FIELDING_POSITION_PITCHER].distanceFromHomePlate < 3.0f) {
                    result = FIELDING_POSITION_PITCHER;
                    break;
                }
            }
            if (ballAngle < pitcherAngle) {
                if (stickAngle >= 0xf00 || (stickAngle >= 0 && stickAngle < 0x300)) {
                    result = FIELDING_POSITION_PITCHER;
                    break;
                }
                if (stickAngle >= 0xb00 && stickAngle < 0xf00) {
                    if (g_Ball.ballDistanceFromHome - g_Fielders[FIELDING_POSITION_PITCHER].distanceFromHomePlate < 3.0f) {
                        result = FIELDING_POSITION_PITCHER;
                        break;
                    }
                }
            } else {
                if (stickAngle >= 0x500 && stickAngle < 0x900) {
                    result = FIELDING_POSITION_PITCHER;
                    break;
                }
                if (stickAngle >= 0x900 && stickAngle < 0xd00) {
                    if (g_Ball.ballDistanceFromHome - g_Fielders[FIELDING_POSITION_PITCHER].distanceFromHomePlate < 3.0f) {
                        result = FIELDING_POSITION_PITCHER;
                        break;
                    }
                }
            }
        }

        if (__abs(g_Fielders[FIELDING_POSITION_FIRST_BASE].playerAngleFromHome -
                  g_Fielders[FIELDING_POSITION_SECOND_BASE].playerAngleFromHome) < 0x40) {
            int sel = g_FieldingLogic.selectedFielder;
            if (!((sel == FIELDING_POSITION_FIRST_BASE || sel == FIELDING_POSITION_SECOND_BASE) && angleDiff < ANGLE4K(90))) {
                int mid = (g_Fielders[FIELDING_POSITION_FIRST_BASE].playerAngleFromHome +
                           g_Fielders[FIELDING_POSITION_SECOND_BASE].playerAngleFromHome) /
                          2;
                if (ballAngle >= mid - 0x100 && ballAngle < mid + 0x100) {
                    if (g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate <
                        g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate) {
                        if (g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate > g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_FIRST_BASE;
                            break;
                        }
                        if (3.0f + g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate >
                            g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_SECOND_BASE;
                            break;
                        }
                    } else {
                        if (g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate > g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_FIRST_BASE;
                            break;
                        }
                        if (3.0f + g_Fielders[FIELDING_POSITION_FIRST_BASE].distanceFromHomePlate >
                            g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_SECOND_BASE;
                            break;
                        }
                    }
                }
            }
        }

        if (__abs(g_Fielders[FIELDING_POSITION_THIRD_BASE].playerAngleFromHome -
                  g_Fielders[FIELDING_POSITION_SHORTSTOP].playerAngleFromHome) < 0x40) {
            int sel = g_FieldingLogic.selectedFielder;
            if (!((sel == FIELDING_POSITION_THIRD_BASE || sel == FIELDING_POSITION_SHORTSTOP) && angleDiff < ANGLE4K(90))) {
                int mid = (g_Fielders[FIELDING_POSITION_THIRD_BASE].playerAngleFromHome +
                           g_Fielders[FIELDING_POSITION_SHORTSTOP].playerAngleFromHome) /
                          2;
                if (ballAngle >= mid - 0x100 && ballAngle < mid + 0x100) {
                    if (g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate <=
                        g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate) {
                        if (g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate > g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_THIRD_BASE;
                            break;
                        }
                        if (3.0f + g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate >
                            g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_SHORTSTOP;
                            break;
                        }
                    } else {
                        if (g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate > g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_SHORTSTOP;
                            break;
                        }
                        if (3.0f + g_Fielders[FIELDING_POSITION_THIRD_BASE].distanceFromHomePlate >
                            g_Ball.ballDistanceFromHome) {
                            result = FIELDING_POSITION_THIRD_BASE;
                            break;
                        }
                    }
                }
            }
        }

        if (ballAngle < g_Fielders[FIELDING_POSITION_FIRST_BASE].playerAngleFromHome + 0x40) {
            if (!(g_FieldingLogic.selectedFielder == FIELDING_POSITION_SECOND_BASE && angleDiff < ANGLE4K(90))) {
                result = FIELDING_POSITION_FIRST_BASE;
            }
        } else if (ballAngle >= g_Fielders[FIELDING_POSITION_THIRD_BASE].playerAngleFromHome - 0x40 && ballAngle < ANGLE4K(180)) {
            if (!(g_FieldingLogic.selectedFielder == FIELDING_POSITION_SHORTSTOP && angleDiff < ANGLE4K(90))) {
                result = FIELDING_POSITION_THIRD_BASE;
            }
        } else {
            int sel = g_FieldingLogic.selectedFielder;
            s32 secondMargin = 0;
            s16 secondBasemanAngle;

            if (sel == FIELDING_POSITION_SECOND_BASE) {
                secondMargin = 0x20;
            }
            secondBasemanAngle = g_Fielders[FIELDING_POSITION_SECOND_BASE].playerAngleFromHome;
            if (ballAngle >= secondBasemanAngle - (secondMargin + 0x40) && ballAngle < secondBasemanAngle + (secondMargin + 0x40)) {
                if (sel == FIELDING_POSITION_FIRST_BASE) {
                    if (stickAngle >= 0x500 && stickAngle < 0x900) {
                        result = FIELDING_POSITION_FIRST_BASE;
                    } else {
                        result = FIELDING_POSITION_SECOND_BASE;
                    }
                } else if (!(sel == FIELDING_POSITION_SHORTSTOP &&
                             g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering == COVER_LOCATION_SECOND &&
                             angleDiff < ANGLE4K(90)) &&
                           !(sel == FIELDING_POSITION_SHORTSTOP &&
                             g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering == COVER_LOCATION_SECOND &&
                             5.0f + g_Fielders[FIELDING_POSITION_SECOND_BASE].distanceFromHomePlate < g_Ball.ballDistanceFromHome)) {
                    result = FIELDING_POSITION_SECOND_BASE;
                }
            } else {
                s32 shortstopMargin = 0;
                s16 shortstopAngle;

                if (sel == FIELDING_POSITION_FIRST_BASE) {
                    shortstopMargin = 0x20;
                }
                shortstopAngle = g_Fielders[FIELDING_POSITION_SHORTSTOP].playerAngleFromHome;
                if (ballAngle >= shortstopAngle - (shortstopMargin + 0x40) && ballAngle < shortstopAngle + (shortstopMargin + 0x40)) {
                    if (sel == FIELDING_POSITION_THIRD_BASE) {
                        if ((stickAngle >= 0 && stickAngle < 0x300) || stickAngle >= 0xf00) {
                            result = FIELDING_POSITION_THIRD_BASE;
                        } else {
                            result = FIELDING_POSITION_SHORTSTOP;
                        }
                    } else if (!(sel == FIELDING_POSITION_SECOND_BASE &&
                                 g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering == COVER_LOCATION_SECOND &&
                                 angleDiff < ANGLE4K(90)) &&
                               !(sel == FIELDING_POSITION_SECOND_BASE &&
                                 g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering == COVER_LOCATION_SECOND &&
                                 5.0f + g_Fielders[FIELDING_POSITION_SHORTSTOP].distanceFromHomePlate < g_Ball.ballDistanceFromHome)) {
                        result = FIELDING_POSITION_SHORTSTOP;
                    }
                } else if (ballAngle >= g_Fielders[FIELDING_POSITION_FIRST_BASE].playerAngleFromHome && ballAngle < secondBasemanAngle) {
                    if (stickAngle >= 0x300 && stickAngle < 0x700) {
                        result = FIELDING_POSITION_FIRST_BASE;
                    } else if (stickAngle >= 0x700 && stickAngle < 0x900) {
                        if (5.0f + g_Fielders[FIELDING_POSITION_FIRST_BASE].pos.z > g_Ball.ballPosition.z) {
                            result = FIELDING_POSITION_FIRST_BASE;
                        }
                    } else if (stickAngle >= 0xd00 || (stickAngle >= 0 && stickAngle < 0x300)) {
                        result = FIELDING_POSITION_SECOND_BASE;
                    }
                } else if (ballAngle >= shortstopAngle && ballAngle < g_Fielders[FIELDING_POSITION_THIRD_BASE].playerAngleFromHome) {
                    if (stickAngle >= 0x100 && stickAngle < 0x500) {
                        result = FIELDING_POSITION_THIRD_BASE;
                    } else if (stickAngle >= 0xf00 || (stickAngle >= 0 && stickAngle < 0x100)) {
                        if (5.0f + g_Fielders[FIELDING_POSITION_THIRD_BASE].pos.z > g_Ball.ballPosition.z) {
                            result = FIELDING_POSITION_THIRD_BASE;
                        }
                    } else if (stickAngle >= 0x500 && stickAngle < 0xb00) {
                        result = FIELDING_POSITION_SHORTSTOP;
                    }
                } else if (ballAngle >= secondBasemanAngle && ballAngle < shortstopAngle) {
                    if (g_Ball.ballDistanceFromHome < 5.0f + g_Fielders[FIELDING_POSITION_PITCHER].distanceFromHomePlate) {
                        s16 pitcherAngle = g_Fielders[FIELDING_POSITION_PITCHER].playerAngleFromHome;
                        if (ballAngle < pitcherAngle) {
                            if (stickAngle > 0xd00 || (stickAngle >= 0 && stickAngle < 0x100)) {
                                result = FIELDING_POSITION_PITCHER;
                                break;
                            }
                        } else if (stickAngle >= 0x700 && stickAngle < 0xb00) {
                            result = FIELDING_POSITION_PITCHER;
                            break;
                        }
                    }
                    if (stickAngle >= 0x500 && stickAngle < 0xb00) {
                        result = FIELDING_POSITION_SECOND_BASE;
                    } else if (stickAngle > 0xd00 || (stickAngle >= 0 && stickAngle < 0x300)) {
                        result = FIELDING_POSITION_SHORTSTOP;
                    }
                }
            }
        }
    } while (0);

    return result;
}

// .text:0x00037610 size:0x2A4 mapped:0x806766A4
void selectClosestFielderBasedOnFutureCoord(int frame) {
    InMemFielder* f;
    int i;
    f32 dist;
    f32 bestDist = 1000.0f;
    int bestIndex = FIELDING_POSITION_NONE;
    int newFielder;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f = &g_Fielders[i];
        dist = f->distanceFromBall;

        if (dist < 5.0f && f->onFire == 0 && dist < bestDist) {
            if (f->knockoutStatus != KNOCKOUT_STATUS_NONE) {
                f32 knockOutTimeDiff = (f32)f->knockOutCountDown;
                f32 adjustedDist = 0.05f * knockOutTimeDiff + dist;
                if (adjustedDist > bestDist) {
                    continue;
                }
            }
            bestDist = dist;
            bestIndex = i;
        }
    }

    if (bestIndex >= 0 && !(g_Fielders[bestIndex].distanceFromBall < 5.0f)) {
        f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - g_Fielders[bestIndex].pos.x;
        f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - g_Fielders[bestIndex].pos.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;
        if (dolsqrtf2(sqx + sqz) > 5.0f) {
            bestIndex = FIELDING_POSITION_NONE;
        }
    }

    if (bestIndex >= 0 && bestIndex != g_FieldingLogic.selectedFielder) {
        s16 selectedFielder = g_FieldingLogic.selectedFielder;
        if (selectedFielder >= 0) {
            InMemFielder* selFielder = &g_Fielders[selectedFielder];
            if (selFielder->distanceFromBall < 8.0f && selFielder->onFire == 0) {
                bestIndex = FIELDING_POSITION_NONE;
            }
        }
    }

    if (bestIndex >= 0) {
        newFielder = bestIndex;
    } else {
        f32 x = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
        f32 z = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
        newFielder = SelectClosestFielder2(x, z);
    }

    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(newFielder, FALSE);
}

// .text:0x00037588 size:0x88 mapped:0x8067661C
void unused_selectFielderByBallSpeed(void) {
    s16 contactResult;

    if (g_Ball.ballVelocity > 0.17f) {
        int newFielder = selectInfielderFromStickDirection();
        setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(newFielder, 0);
        return;
    }

    contactResult = g_Ball.AtBat_ContactResult;
    if (contactResult == 0 && g_Ball.hitTrajectory != HIT_TRAJECTORY_GROUNDER) {
        selectClosestFielderBasedOnFutureCoord(g_Ball.framesUntilBallHitsGround);
        return;
    }

    if (contactResult == 0) {
        selectClosestFielderBasedOnFutureCoord(30);
        return;
    }
    selectClosestFielderBasedOnFutureCoord(30);
}

// .text:0x0003740C size:0x17C mapped:0x806764A0
void selectOutfielderOnceBallPassesInfield(void) {
    f32 maxDist;
    sAng ballAngle;
    int minDiff;
    int diff;
    int newFielder;
    InMemFielder *f;
    int i;

    maxDist = 0.0f;
    minDiff = 0x1000;
    newFielder = FIELDING_POSITION_NONE;

    if (g_Ball.ballState != BALL_STATE_HIT) {
        return;
    }
    if (g_FieldingLogic.selectedFielder > FIELDING_POSITION_SHORTSTOP) {
        return;
    }

    f = &g_Fielders[FIELDING_POSITION_PITCHER];
    for (i = 0; i < FIELDING_POSITION_LEFT_FIELD; i++, f++) {
        if (f->distanceFromHomePlate > maxDist) {
            maxDist = f->distanceFromHomePlate;
        }
    }

    if (!(5.0f + maxDist < g_Ball.ballDistanceFromHome)) {
        return;
    }

    ballAngle = g_Ball.ballAngleFromHome;

    f = &g_Fielders[FIELDING_POSITION_LEFT_FIELD];
    for (i = FIELDING_POSITION_LEFT_FIELD; i < PLAYERS_PER_TEAM; i++, f++) {
        diff = __abs(ballAngle - f->playerAngleFromHome);
        if (minDiff > diff) {
            minDiff = diff;
            newFielder = i;
        }
    }

    g_Ball.ballAngleFromHome = ballAngle;

    if (i < 0) {
        return;
    }
    setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(newFielder, FALSE);
}

// .text:0x00037114 size:0x2F8 mapped:0x806761A8
int SelectBetterFielder(int fielderIndexA, int fielderIndexB, int stickZonesOnlyInd, f32 x, f32 z) {
    // Kept gotos: a return in place of compareAngles copies the final comparison.
    InMemFielder* fielderA = &g_Fielders[fielderIndexA];
    InMemFielder* fielderB = &g_Fielders[fielderIndexB];
    int stickDir = currentStickDirection;
    int angleA;
    int angleB;
    int diffA;
    int diffB;
    f32 dx;
    f32 dz;
    f32 dist;

    if (stickDir < 0) {
        return -1;
    }

    dx = x - fielderA->pos.x;
    dz = z - fielderA->pos.z;
    dist = dolsqrtf2(dx * dx + dz * dz);
    angleA = calculateAngleFromCoordinates(dx, dz);

    dx = x - fielderB->pos.x;
    dz = z - fielderB->pos.z;
    dist = dolsqrtf2(dx * dx + dz * dz);
    angleB = calculateAngleFromCoordinates(dx, dz);

    if (stickZonesOnlyInd != 0) {
        if (stickDir >= 0x580 && stickDir < 0xa80) {
            if (angleA >= 0x580 && angleA < 0xa80 && angleB >= 0x580 && angleB < 0xa80) {
                goto compareAngles;
            }
            if (angleA >= 0x580 && angleA < 0xa80) {
                return fielderIndexA;
            }
            if (angleB >= 0x580 && angleB < 0xa80) {
                return fielderIndexB;
            }
        } else if (stickDir <= 0x280 && stickDir >= 0xd80) {
            if ((angleA < 0x280 || angleA >= 0xd80) && (angleB < 0x280 || angleB >= 0xd80)) {
                goto compareAngles;
            }
            if (angleA < 0x280 || angleA >= 0xd80) {
                return fielderIndexA;
            }
            if (angleB < 0x280 || angleB >= 0xd80) {
                return fielderIndexB;
            }
        }
    } else {
        if (stickDir >= ANGLE4K(90) && stickDir < ANGLE4K(270)) {
            if (!(angleA >= ANGLE4K(90) && angleA < ANGLE4K(270) &&
                  angleB >= ANGLE4K(90) && angleB < ANGLE4K(270))) {
                if (angleA >= ANGLE4K(90) && angleA < ANGLE4K(270)) {
                    return fielderIndexA;
                }
                if (angleB >= ANGLE4K(90) && angleB < ANGLE4K(270)) {
                    return fielderIndexB;
                }
            }
        } else {
            if (!((angleA < ANGLE4K(90) || angleA >= ANGLE4K(270)) &&
                  (angleB < ANGLE4K(90) || angleB >= ANGLE4K(270)))) {
                if (angleA < ANGLE4K(90) || angleA >= ANGLE4K(270)) {
                    return fielderIndexA;
                }
                if (angleB < ANGLE4K(90) || angleB >= ANGLE4K(270)) {
                    return fielderIndexB;
                }
            }
        }
    }

    if (stickZonesOnlyInd != 0) {
        return -1;
    }

    diffA = getDifferenceInAngle(currentStickDirection, angleA);
    diffB = getDifferenceInAngle(currentStickDirection, angleB);

    if (__abs(diffA - diffB) > 0x100) {
        if (diffA > ANGLE4K(90)) {
            if (diffB > ANGLE4K(90)) {
                return -1;
            }
            return fielderIndexB;
        } else if (diffB > ANGLE4K(90)) {
            if (diffA > ANGLE4K(90)) {
                return -1;
            }
            return fielderIndexA;
        }
    }

compareAngles: // goto: see the note at the top of this function
    return angleA < angleB ? fielderIndexA : fielderIndexB;
}

#ifdef __MWERKS__
#define SELECTABLE_FIELDER(index) g_Fielders[index]
#else
// BUG: without a selected or second fielder, -1 reads the runners, which come before g_Fielders on the console.
#define SELECTABLE_FIELDER(index) \
    (*((index) < 0 ? (InMemFielder*)((u8*)g_Runners + sizeof(g_Runners) - sizeof(InMemFielder)) : &g_Fielders[index]))
#endif

// mode: 0 can return -1 when neither fielder is clearly better; 0 and 1 favour the selected fielder;
// 3 compares stick direction only.
// .text:0x00036678 size:0xA9C mapped:0x8067570C
int selectBestFielder(int fielderIndexA, int fielderIndexB, int mode, f32 x, f32 z) {
    // Kept goto: it leaves two nested blocks, and a flag adds a test.
    s16 angleA;
    s16 angleB;
    s16 angleDiff;
    f32 dx;
    f32 dz;
    f32 distA;
    f32 distB;
    f32 distDiff;
    s16 stickDiffA;
    s16 stickDiffB;

    if (currentStickDirection < 0) {
        return FIELDING_POSITION_NONE;
    }

    angleA = radToShortAngle(atan2(z - SELECTABLE_FIELDER(fielderIndexA).pos.z, x - SELECTABLE_FIELDER(fielderIndexA).pos.x));

    angleB = radToShortAngle(atan2(z - SELECTABLE_FIELDER(fielderIndexB).pos.z, x - SELECTABLE_FIELDER(fielderIndexB).pos.x));

    angleDiff = getDifferenceInAngle(angleA, angleB);

    dx = SELECTABLE_FIELDER(fielderIndexA).pos.x - x;
    dz = SELECTABLE_FIELDER(fielderIndexA).pos.z - z;
    {
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;
        distA = dolsqrtf2(sqx + sqz);
    }

    distB = dolsqrtf2((SELECTABLE_FIELDER(fielderIndexB).pos.x - x) * (SELECTABLE_FIELDER(fielderIndexB).pos.x - x) +
                        (SELECTABLE_FIELDER(fielderIndexB).pos.z - z) * (SELECTABLE_FIELDER(fielderIndexB).pos.z - z));

    if (angleDiff <= 0x100) {
        return (distA < distB) ? fielderIndexA : fielderIndexB;
    }

    if (mode < 2) {
        if (g_FieldingLogic.selectedFielder == fielderIndexA) {
            distA -= 3.0f;
            if (distA < 0.0f) {
                distA = 0.0f;
            }
        } else if (g_FieldingLogic.selectedFielder == fielderIndexB) {
            distB -= 3.0f;
            if (distB < 0.0f) {
                distB = 0.0f;
            }
        }

        if (fielderControlStick_continuousAngleHistory[3] >= 0) {
            int stickHistDiff = __abs(fielderControlStick_continuousAngleHistory[0] -
                                      fielderControlStick_continuousAngleHistory[3]);
            if (stickHistDiff > ANGLE4K(180)) {
                stickHistDiff = 0x1000 - stickHistDiff;
            }

            if (stickHistDiff <= ANGLE4K(90)) {
                int biasedIdx = FIELDING_POSITION_NONE;

                if (fielderIndexA == g_FieldingLogic.selectedFielder) {
                    biasedIdx = fielderIndexA;
                }
                if (fielderIndexB == g_FieldingLogic.selectedFielder) {
                    biasedIdx = fielderIndexB;
                }

                if (biasedIdx >= 0) {
                    f32 distIdx;
                    f32 distLastFrame;

                    dx = g_Fielders[biasedIdx].pos.x - x;
                    dz = g_Fielders[biasedIdx].pos.z - z;
                    {
                        f32 sqx = dx * dx;
                        f32 sqz = dz * dz;
                        distIdx = dolsqrtf2(sqx + sqz);
                    }

                    dx = g_Fielders[biasedIdx].posXLastFrame - x;
                    dz = g_Fielders[biasedIdx].posZLastFrame - z;
                    {
                        f32 sqx = dx * dx;
                        f32 sqz = dz * dz;
                        distLastFrame = dolsqrtf2(sqx + sqz);
                    }

                    if (distIdx > distLastFrame) {
                        goto skipBiasAdjustment;
                    }
                }

                {
                    f32 bias = 7.0f;
                    f32 distHome = dolsqrtf2(x * x + z * z);
                    f32 threshold;

                    if (distHome < 30.0f) {
                        bias = 4.0f;
                    } else if (distHome < 38.0f) {
                        bias = 5.0f;
                    } else if (distHome < 46.0f) {
                        bias = 6.0f;
                    }

                    threshold = 8.0f;
                    if (distHome < 38.0f) {
                        threshold = 4.0f;
                    } else if (distHome < 46.0f) {
                        threshold = 4.0f + 0.2f * (distHome - 30.0f);
                    }

                    if (fielderIndexA == g_FieldingLogic.selectedFielder) {
                        if (distA > threshold) {
                            distA -= bias;
                        } else {
                            distA = 0.0f;
                        }
                    }
                    if (fielderIndexB == g_FieldingLogic.selectedFielder) {
                        if (distA > threshold) {
                            distB = distA - bias;
                        }
#if VERSION < VERSION_JP // only the demos treat fielder B like fielder A when A is near the ball
                        else {
                            distB = 0.0f;
                        }
#endif
                    }
                }
            skipBiasAdjustment:;
            }
        }
    }

    if (distB < distA) {
        f32 tempDist;
        int temp;
        tempDist = distA;
        distA = distB;
        distB = tempDist;
        temp = fielderIndexA;
        fielderIndexA = fielderIndexB;
        fielderIndexB = temp;
        temp = angleA;
        angleA = angleB;
        angleB = temp;
    }

    if (mode < 3) {
        if (distA < 2.0f) {
            return fielderIndexA;
        }

        distDiff = distB - distA;
        if (distDiff > 15.0f) {
            if (distDiff > 20.0f && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED &&
                fielderIndexA >= FIELDING_POSITION_LEFT_FIELD) {
                return fielderIndexA;
            }
            if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
                if (fielderIndexA == FIELDING_POSITION_CATCHER && distDiff > 20.0f) {
                    return fielderIndexA;
                }
            } else {
                return fielderIndexA;
            }
        }

        if (distDiff > 10.0f && distA < 7.0f) {
            return fielderIndexA;
        }

        if (distA < 5.0f && distB < 5.0f && angleDiff <= ANGLE4K(90)) {
            if (mode == 0) {
                return FIELDING_POSITION_NONE;
            }
            return fielderIndexA;
        }

        if (angleDiff <= ANGLE4K(45) && distDiff > 5.0f && distA < 15.0f) {
            return fielderIndexA;
        }
    }

    stickDiffA = __abs(currentStickDirection - angleA);
    stickDiffB = __abs(currentStickDirection - angleB);
    if (stickDiffA > ANGLE4K(180)) {
        stickDiffA = 0x1000 - stickDiffA;
    }
    if (stickDiffB > ANGLE4K(180)) {
        stickDiffB = 0x1000 - stickDiffB;
    }

    {
        if (__abs(stickDiffA - stickDiffB) <= 0x100) {
            return fielderIndexA;
        }
    }

    if (stickDiffA > ANGLE4K(90)) {
        if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED &&
            fielderIndexB == FIELDING_POSITION_CATCHER) {
            if (stickDiffB <= ANGLE4K(45)) {
                return fielderIndexB;
            }
        } else if (stickDiffB <= ANGLE4K(90)) {
            return fielderIndexB;
        }
        if (mode == 0) {
            return FIELDING_POSITION_NONE;
        }
    }

    if (stickDiffB > ANGLE4K(90)) {
        if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED &&
            fielderIndexB == FIELDING_POSITION_CATCHER) {
            if (stickDiffA <= ANGLE4K(45)) {
                return fielderIndexA;
            }
        } else {
            return fielderIndexA;
        }
    }

    if (stickDiffA > stickDiffB) {
        return fielderIndexB;
    }
    return fielderIndexA;
}

// .text:0x000365D0 size:0xA8 mapped:0x80675664
int selectBestOfThreeFielders(int fielderIndexA, int fielderIndexB, int fielderIndexC, f32 x, f32 z) {
    int result = selectBestFielder(fielderIndexB, fielderIndexC, 1, x, z);

    if (result == -1) {
        return fielderIndexA;
    }

    return (g_FieldingLogic.selectedFielder < 0) ? selectBestFielder(fielderIndexA, result, 1, x, z)
                                                 : selectBestFielder(fielderIndexA, result, 0, x, z);
}

// .text:0x000361D8 size:0x3F8 mapped:0x8067526C
int SelectClosestFielder2(f32 x, f32 z) {
    int rankIndex[4];
    int rankAngle[4];
    f32 rankDist[4];
    int i;

    rankDist[3] = 999.9f;
    rankDist[2] = rankDist[3];
    rankDist[1] = rankDist[3];
    rankDist[0] = rankDist[3];
    rankIndex[0] = rankIndex[1] = rankIndex[2] = rankIndex[3] = 0;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 dx = g_Fielders[i].pos.x - x;
        f32 dz = g_Fielders[i].pos.z - z;
        f32 dist = dolsqrtf2(dx * dx + dz * dz);
        int angle = calculateAngleFromCoordinates(dx, dz);

        if (rankDist[0] > dist) {
            rankDist[2] = rankDist[1];
            rankIndex[2] = rankIndex[1];
            rankAngle[2] = rankAngle[1];
            rankDist[1] = rankDist[0];
            rankIndex[1] = rankIndex[0];
            rankAngle[1] = rankAngle[0];
            rankDist[0] = dist;
            rankIndex[0] = i;
            rankAngle[0] = angle;
        } else if (rankDist[1] > dist) {
            rankDist[2] = rankDist[1];
            rankIndex[2] = rankIndex[1];
            rankAngle[2] = rankAngle[1];
            rankDist[1] = dist;
            rankIndex[1] = i;
            rankAngle[1] = angle;
        } else if (rankDist[2] > dist) {
            rankDist[3] = rankDist[2];
            rankIndex[3] = rankIndex[2];
            rankAngle[3] = rankAngle[2];
            rankDist[2] = dist;
            rankIndex[2] = i;
            rankAngle[2] = angle;
        } else if (rankDist[3] > dist) {
            rankDist[3] = dist;
            rankIndex[3] = i;
            rankAngle[3] = angle;
        }
    }

    if (rankDist[3] - 15.0f < rankDist[2]) {
        if (getDifferenceInAngle(rankAngle[1], rankAngle[2]) < 0x180) {
            if (getDifferenceInAngle(rankAngle[0], rankAngle[3]) > ANGLE4K(45) &&
                getDifferenceInAngle(rankAngle[1], rankAngle[3]) > ANGLE4K(45)) {
                rankIndex[2] = rankIndex[3];
            }
        } else if (getDifferenceInAngle(rankAngle[0], rankAngle[2]) < 0x180) {
            if (getDifferenceInAngle(rankAngle[0], rankAngle[3]) > ANGLE4K(45) &&
                getDifferenceInAngle(rankAngle[1], rankAngle[3]) > ANGLE4K(45)) {
                rankIndex[2] = rankIndex[3];
            }
        } else {
            if (getDifferenceInAngle(rankAngle[0], rankAngle[1]) < 0x180 &&
                getDifferenceInAngle(rankAngle[0], rankAngle[3]) > ANGLE4K(45) &&
                getDifferenceInAngle(rankAngle[2], rankAngle[3]) > ANGLE4K(45)) {
                rankIndex[1] = rankIndex[2];
                rankIndex[2] = rankIndex[3];
            }
        }
    }

    return selectBestOfThreeFielders(rankIndex[0], rankIndex[1], rankIndex[2], x, z);
}

// .text:0x00035E1C size:0x3BC mapped:0x80674EB0
void setPlayerWhoCanInterceptThrow(void) {
    int throwZone = 0;
    int candidate[2];
    int i;
    f32 dx;
    f32 dz;
    f32 sqx;
    f32 sqz;
    f32 dist;

    candidate[0] = FIELDING_POSITION_NONE;
    candidate[1] = FIELDING_POSITION_NONE;

    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && g_FieldingLogic.locationThrownTo == COVER_LOCATION_HOME) {
        throwZone = 1;
    } else if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
        throwZone = 2;
    }

    for (i = 0; i < FIELDING_POSITION_LEFT_FIELD; i++) {
        if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_COVER_BASE) {
            continue;
        }
        if (i == g_Ball.throwingFielder) {
            continue;
        }
        if (candidate[0] == FIELDING_POSITION_NONE) {
            candidate[0] = i;
        } else {
            candidate[1] = i;
            break;
        }
    }

    if (throwZone != 0 && candidate[0] >= 0 && candidate[1] >= 0) {
        if (!(g_Fielders[candidate[0]].distanceToMound < g_Fielders[candidate[1]].distanceToMound)) {
            candidate[0] = candidate[1];
        }
    } else {
        dx = g_Ball.throwTarget.x - g_Ball.ballPosition.x;
        dz = g_Ball.throwTarget.z - g_Ball.ballPosition.z;
        sqx = dx * dx;
        sqz = dz * dz;
        dist = dolsqrtf2(sqx + sqz);

        for (i = 0; i < 2; i++) {
            if (dist < g_Fielders[candidate[i]].distanceFromBall) {
                candidate[i] = FIELDING_POSITION_NONE;
            }
        }
        if (candidate[0] < 0) {
            candidate[0] = candidate[1];
            candidate[1] = FIELDING_POSITION_NONE;
        }
        if (candidate[0] < 0) {
            return;
        }
        if (candidate[1] >= 0 && g_Fielders[candidate[0]].groundDistanceFromBall > g_Fielders[candidate[1]].groundDistanceFromBall) {
            candidate[0] = candidate[1];
        }
    }

    if (candidate[0] < 0) {
        return;
    }

    if (throwZone == 2) {
        if (g_Fielders[candidate[0]].groundDistanceFromBall > 2.0f) {
            return;
        }
    } else if (throwZone == 0) {
        if (g_Fielders[candidate[0]].groundDistanceFromBall > 4.0f) {
            return;
        }
    }

    setFielderAutoMovementIfValid(candidate[0], AUTO_MOVEMENT_READY_TO_INTERCEPT_THROW);
    g_FieldingLogic.interceptThrowFielder = candidate[0];
}

/* ============================================================================
 * First frame after the hit and initial movements
 * Foul-ball tracking, human-team first frame after the hit, and the setInitialFielderMovements_*
 * family.
 * ============================================================================ */

// .text:0x00035D28 size:0xF4 mapped:0x80674DBC
void autoMovement16_trackFoulBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_Ball.framesSinceHit <= 0) {
        return;
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        return;
    }

    decideHowToTrackFoulBall(fielderIndex);
    decideWhenToLeaveFunction2_16_18(fielderIndex);

    if (!(g_Ball.ballState == BALL_STATE_HIT || g_Ball.ballState == BALL_STATE_LOOSE)) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);

        if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
            fielder->writeOnly_stopReason = 3;
        } else {
            fielder->writeOnly_stopReason = 2;
        }
    }
}

// .text:0x00034A40 size:0x12E8 mapped:0x80673AD4
void decideHowToTrackFoulBall(int fielderIndex) {
    // Kept goto: sharing the last else through one condition tests fielderAboutToGetBall_hasBall twice.
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_Ball.fielderWBallIndex >= 0 && g_Ball.fielderWBallIndex != fielderIndex) {
        if (fielder->currentVelocity == 0.0f) {
            fielder->distanceFromAutoLocation = 0.0f;
            fielder->IntendedLocation.x = fielder->pos.x;
            fielder->IntendedLocation.y = fielder->pos.y;
            fielder->IntendedLocation.z = fielder->pos.z;
            fielder->velocityX = 0.0f;
            fielder->velocityZ = 0.0f;
        }
    } else {
        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        fielder->_01EB = 0;
        fielder->unknown_writeOnly_always0 = 0;

        if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.hitTrajectory == HIT_TRAJECTORY_FLY) {
                f32 dx = g_Ball.ballWillHitWallPos.x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
                f32 dz = g_Ball.ballWillHitWallPos.z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
                f32 sqx = dx * dx;
                f32 sqz = dz * dz;
                f32 dist = dolsqrtf2(sqx + sqz);

                if (g_Ball.ballVelocity > 0.0f || dist > 20.0f) {
                    if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 3.0f) {
                        if (fielder->distanceFromHomePlate < 15.0f) {
                            setFielderAutoCoords(fielderIndex, fielder->pos.x, fielder->pos.z);
                        } else {
                            f32 targetX = 15.0f * (fielder->pos.x / fielder->distanceFromHomePlate);
                            f32 targetZ = 15.0f * (fielder->pos.z / fielder->distanceFromHomePlate);
                            setFielderAutoCoords(fielderIndex, targetX, targetZ);
                        }
                    } else {
                        f32 d = g_Ball.physicsSubstruct.hitLandingSpotDistFromHome;
                        f32 targetX = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x +
                                      15.0f * (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x / d);
                        f32 targetZ = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z +
                                      15.0f * (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z / d);
                        setFielderAutoCoords(fielderIndex, targetX, targetZ);
                    }
                } else {
                    setFielderAutoCoords(fielderIndex, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                         g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
                }

                if (fielder->distanceFromAutoLocation < 10.0f) {
                    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
                }
            } else {
                goto trackBallFromContact;
            }
        } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            int n = fRunningTimeToDestination(fielderIndex, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                   g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);

            if (g_Ball.framesUntilBallHitsGround - n > 10) {
                setFielderAutoCoords(fielderIndex, g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                     g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
            } else {
                int frame;
                int i;
                for (i = 10; i <= 60; i += 10) {
                    if (i == 60) {
                        setFielderAutoCoords(
                            fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilBallHitsGround + i].pos.x,
                            g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilBallHitsGround + i].pos.z);
                        break;
                    } else {
                        frame = g_Ball.framesUntilBallHitsGround + i;

                        if (frame - fRunningTimeToDestination(fielderIndex,
                                                                   g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                                                   g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) >
                            5) {
                            setFielderAutoCoords(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                                 g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);
                            break;
                        }
                    }
                }
            }

            if (fielderIndex <= FIELDING_POSITION_SHORTSTOP) {
                if (fielder->distanceFromLandingSpot < 10.0f) {
                    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
                }
            } else {
                if (g_FieldingLogic.selectedFielder <= FIELDING_POSITION_SHORTSTOP &&
                    g_Ball.ballDistanceFromHome < g_Fielders[g_FieldingLogic.selectedFielder].distanceFromHomePlate) {
                    if (fielder->distanceFromLandingSpot < 5.0f) {
                        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
                    }
                } else if (fielder->distanceFromLandingSpot < 10.0f) {
                    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
                }
            }
        } else {
        trackBallFromContact:
            {
                f32 groundDist = fielder->groundDistanceFromBall;
                f32 targetX;
                f32 targetZ;
                f32 factor = 1.0f + (((groundDist - 15.0f) / 100.0f) + (g_Ball.ballVelocity - 0.6f));

                targetX = factor * (fielder->distanceFromBall * g_Ball.ballVelocityPercent.x) + g_Ball.ballPosition.x;
                targetZ = factor * (fielder->distanceFromBall * g_Ball.ballVelocityPercent.z) + g_Ball.ballPosition.z;

                if (fielderIndex >= FIELDING_POSITION_LEFT_FIELD && fielder->distanceFromHomePlate < 50.0f) {
                    targetX = fielder->pos.x;
                    targetZ = fielder->pos.z;
                }

                setFielderAutoCoords(fielderIndex, targetX, targetZ);

                if (fielder->distanceFromBall < 20.0f && groundDist < 5.0f) {
                    if (fielderControlStick_continuousAngleHistory[0] >= 0) {
                        f32 angle = ATAN2F(g_Ball.ballPosition.z - fielder->pos.z,
                                            g_Ball.ballPosition.x - fielder->pos.x);
                        int diff = fielderControlStick_continuousAngleHistory[0] - radToShortAngle(angle);
                        diff = __abs(diff);
                        if (diff > 0x80) {
                            fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
                        }
                    } else {
                        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4;
                    }
                }
            }
        }
    }

    if (fielder->currentVelocity < 0.01f && fielder->fielderVeloAdjustmentCode == FIELDER_VELO_ADJUST_DECEL_NO_FLOOR_4) {
        fielder->distanceFromAutoLocation = 0.0f;
        fielder->currentVelocity = 0.0f;
        fielder->IntendedLocation.x = fielder->pos.x;
        fielder->IntendedLocation.z = fielder->pos.z;
        fielder->framesSinceStartedMoving = 0;
        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    }

    setFielderVelocity(fielderIndex);

    if (fielder->currentVelocity != 0.0f) {
        fielder->numFramesToGetToAutoLocation = (s16)(fielder->distanceFromAutoLocation / fielder->currentVelocity);
    }
}

// .text:0x00034450 size:0x5F0 mapped:0x806734E4
void humanTeamFieldingFirstFrameAfterHit(void) {
    int shiftAmt;
    int i;
    s64 catchStrategyMask;
    int angle;
    f32 dx;
    f32 dz;
    f32 dxSq;
    f32 dzSq;

    catchStrategyMask = 0;
    for (i = 0, shiftAmt = 0; i < PLAYERS_PER_TEAM; i++, shiftAmt += 3) {
        if (i == FIELDING_POSITION_CATCHER) {
            g_Fielders[i].angleOfFieldersStartingPosition = SANG_ANG_90;
        } else if (g_Fielders[i].pos.x == 0.0f) {
            g_Fielders[i].angleOfFieldersStartingPosition = SANG_ANG_90;
        } else {
            angle = (int)(2048.0f * ATAN2F(g_Fielders[i].pos.z, g_Fielders[i].pos.x) / 3.1415927f);
            if (angle < 0) {
                angle += SANG_ANG_180;
            }
            g_Fielders[i].angleOfFieldersStartingPosition = angle;
        }

        g_Fielders[i].distanceFromHomePlate =
            dolsqrtf2(SQ(g_Fielders[i].pos.x) + SQ(g_Fielders[i].pos.z));

        dx = g_Ball.landingSpotLocation.x - g_Fielders[i].pos.x;
        dz = g_Ball.landingSpotLocation.z - g_Fielders[i].pos.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        g_Fielders[i].distanceFromLandingSpot = dolsqrtf2(dxSq + dzSq);

        if (i == FIELDING_POSITION_CATCHER) {
            setCatcherCatchStrategy_distToLandingSpot(FIELDING_POSITION_CATCHER);
        } else {
            setFielderCatchStrategy_calcFramesToGetToDropSpot(i);
        }

        if (g_Fielders[i].catchStrategy == CATCH_STRATEGY_IN_REACH) {
            catchStrategyMask |= (s64)(4 << shiftAmt);
        } else if (g_Fielders[i].catchStrategy == CATCH_STRATEGY_ABOVE_REACH) {
            catchStrategyMask |= (s64)(2 << shiftAmt);
        } else if (g_Fielders[i].catchStrategy == CATCH_STRATEGY_AFTER_LANDING) {
            catchStrategyMask |= (s64)(1 << shiftAmt);
        }
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BATTING) {
        setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);
        return;
    }

    if (g_Ball.lineDriveThroughPitcherInd) {
        selectInitialFielders_linedriveThroughPitcher();
    } else if (g_Ball.hitSpeedClass == HIT_SPEED_CLASS_FOUL_1B_SIDE || g_Ball.hitSpeedClass == HIT_SPEED_CLASS_FOUL_3B_SIDE) {
        setInitialFielderMovements_foulBall();
    } else if ((catchStrategyMask & 0x3FFFF) == 0 ||
               (g_Ball.landingSpotZoneAwayFromHome == BALL_ZONE_OF_DEEP && g_Ball.maxYOfHit > 8.0f)) {
        if (g_Ball.maxYOfHit < 5.0f) {
            SET_INITIAL_FIELDER_MOVEMENTS_GENERAL_CASE_WITH_SECONDARY();
        } else {
            setInitialFielderMovements_DeepFly();
        }
    } else if ((catchStrategyMask & 0x2DB6D) != 0) {
        setInitialFielderMovements_generalCase(0);
    } else if ((catchStrategyMask & 0x12480) != 0) {
        SET_INITIAL_FIELDER_MOVEMENTS_GENERAL_CASE_WITH_SECONDARY();
    } else if ((catchStrategyMask & 0x2) != 0) {
        setInitialFielderMovements_generalCase(0);
    }

    g_FieldingLogic.secondaryFielderStored = g_FieldingLogic.secondaryFielder;
    g_FieldingLogic.tertiaryFielderStored = g_FieldingLogic.tertiaryFielder;
}

// .text:0x000341E8 size:0x268 mapped:0x8067327C
void setInitialFielderMovements_DeepFly(void) {
    int primaryFielder, secondaryFielder;
    int selected;
    InMemFielder* fielder;

    determinePrimaryAndSecondaryOutFielders(&primaryFielder, &secondaryFielder);

    g_FieldingLogic.selectedFielder = primaryFielder;
    g_FieldingLogic.secondaryFielder = secondaryFielder;

    // Same as setFielderAutoMovementIfValid(selected, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER). Calling the helper for both fielders makes
    // this function small enough that -inline deferred folds it into humanTeamFieldingFirstFrameAfterHit,
    // which keeps it as a real call.
    selected = g_FieldingLogic.selectedFielder;
    fielder = &g_Fielders[selected];
    if (selected != FIELDING_POSITION_NONE) {
        fielder->autoMovementFunctionIndex = AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER;
        if (autoMovementFunctions[AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER].code >= 0) {
            g_FieldingLogic.fielderAutoMovementCode[selected] = autoMovementFunctions[AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER].code;
        }
        fielder->writeOnly_stopReason = 0;
        fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        fielder->unknown_writeOnly_always0 = 0;
        fielder->timeSinceThrowWasCaught = 0;
        fielder->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
    }

    setFielderAutoMovementIfValid(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);

    if (g_FieldingLogic.secondaryFielder >= 0) {
        g_FieldingLogic.secondaryFielderActiveInd = TRUE;
    } else {
        int angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                   g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
        if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_CENTER_FIELD) {
            if (angle < ANGLE4K(90)) {
                setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN);
                g_FieldingLogic.fielderSentAfterHitBall = FIELDING_POSITION_RIGHT_FIELD;
            } else {
                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN);
                g_FieldingLogic.fielderSentAfterHitBall = FIELDING_POSITION_LEFT_FIELD;
            }
        } else {
            setFielderAutoMovement(FIELDING_POSITION_CENTER_FIELD, AUTO_MOVEMENT_GO_TO_HIT_BALL_HUMAN);
            g_FieldingLogic.fielderSentAfterHitBall = FIELDING_POSITION_CENTER_FIELD;
        }
    }

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    setDeepFlyCornerOutfielderPresets();
}

// .text:0x00033DD0 size:0x418 mapped:0x80672E64
void determinePrimaryAndSecondaryOutFielders(int *primaryFielder, int *secondaryFielder) {
    InMemFielder* center = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
    int otherFielder = FIELDING_POSITION_LEFT_FIELD;
    int angle;
    InMemFielder* other;
    int centerStrategy;
    int otherStrategy;
    BOOL similarDistance;
    f32 diff;
    int otherAngleDiff;
    int centerAngleDiff;

    *secondaryFielder = FIELDING_POSITION_NONE;

    angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                          g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);

    if (angle > g_Fielders[FIELDING_POSITION_LEFT_FIELD].angleOfFieldersStartingPosition) {
        *primaryFielder = FIELDING_POSITION_LEFT_FIELD;
        return;
    }
    if (angle < g_Fielders[FIELDING_POSITION_RIGHT_FIELD].angleOfFieldersStartingPosition) {
        *primaryFielder = FIELDING_POSITION_RIGHT_FIELD;
        return;
    }
    if (angle < g_Fielders[FIELDING_POSITION_CENTER_FIELD].angleOfFieldersStartingPosition) {
        otherFielder = FIELDING_POSITION_RIGHT_FIELD;
    }

    other = &g_Fielders[otherFielder];

    // 10 is the start value: no catch strategy was mapped (CATCH_STRATEGY_TOO_FAR is not mapped here).
    // 0 means the fly ball flag (nonCatchFlyBallStratInd) is off.
    otherStrategy = 10;
    centerStrategy = 10;
    if (!center->nonCatchFlyBallStratInd) {
        centerStrategy = 0;
    } else if (center->catchStrategy == CATCH_STRATEGY_IN_REACH) {
        centerStrategy = CATCH_STRATEGY_IN_REACH;
    } else if (center->catchStrategy == CATCH_STRATEGY_ABOVE_REACH) {
        centerStrategy = CATCH_STRATEGY_ABOVE_REACH;
    } else if (center->catchStrategy == CATCH_STRATEGY_AFTER_LANDING) {
        centerStrategy = CATCH_STRATEGY_AFTER_LANDING;
    }

    if (!other->nonCatchFlyBallStratInd) {
        otherStrategy = 0;
    } else if (other->catchStrategy == CATCH_STRATEGY_IN_REACH) {
        otherStrategy = CATCH_STRATEGY_IN_REACH;
    } else if (other->catchStrategy == CATCH_STRATEGY_ABOVE_REACH) {
        otherStrategy = CATCH_STRATEGY_ABOVE_REACH;
    } else if (other->catchStrategy == CATCH_STRATEGY_AFTER_LANDING) {
        otherStrategy = CATCH_STRATEGY_AFTER_LANDING;
    }

    similarDistance = FALSE;
    if (g_Ball.wallAndBallIntersectionDistFromHome > 40.0f) {
        diff = center->distanceFromLandingSpot - other->distanceFromLandingSpot;
        if (diff < 0.0f) {
            diff = -diff;
        }
        if (diff < 10.0f) {
            similarDistance = TRUE;
        }
    }

    if ((centerStrategy == otherStrategy && centerStrategy < 10) || similarDistance) {
        if (centerStrategy == 0) {
            if (center->distanceFromLandingSpot <= other->distanceFromLandingSpot) {
                *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
                if (other->distanceFromLandingSpot - center->distanceFromLandingSpot < 10.0f) {
                    *secondaryFielder = otherFielder;
                }
            } else {
                *primaryFielder = otherFielder;
                if (center->distanceFromLandingSpot - other->distanceFromLandingSpot < 10.0f) {
                    *secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
                }
            }
            return;
        } else if (centerStrategy == CATCH_STRATEGY_IN_REACH) {
            if (center->framesToGetToBallLandingSpot <= other->framesToGetToBallLandingSpot) {
                *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
                if (other->framesToGetToBallLandingSpot - center->framesToGetToBallLandingSpot < 45) {
                    *secondaryFielder = otherFielder;
                }
            } else {
                *primaryFielder = otherFielder;
                if (center->framesToGetToBallLandingSpot - other->framesToGetToBallLandingSpot < 45) {
                    *secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
                }
            }
            return;
        }
    } else if (centerStrategy < otherStrategy) {
        if (centerStrategy == 0) {
            *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
            if (otherStrategy == CATCH_STRATEGY_IN_REACH &&
                other->framesToGetToBallLandingSpot - center->framesToGetToBallLandingSpot < 30) {
                *secondaryFielder = otherFielder;
            }
            return;
        } else if (centerStrategy == CATCH_STRATEGY_IN_REACH) {
            *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
            return;
        } else if (otherStrategy == 10) {
            *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
            return;
        }
    } else if (otherStrategy < centerStrategy) {
        if (otherStrategy == 0) {
            *primaryFielder = otherFielder;
            if (centerStrategy == CATCH_STRATEGY_IN_REACH &&
                center->framesToGetToBallLandingSpot - other->framesToGetToBallLandingSpot < 30) {
                *secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
            }
            return;
        } else if (otherStrategy == CATCH_STRATEGY_IN_REACH) {
            *primaryFielder = otherFielder;
            return;
        } else if (centerStrategy == 10) {
            *primaryFielder = otherFielder;
            return;
        }
    }

    if (g_Ball.landingSpotZoneAwayFromHome >= BALL_ZONE_OF_MID) {
        diff = center->distanceFromLandingSpot - other->distanceFromLandingSpot;
        if (diff < 0.0f) {
            *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
            if (diff > -10.0f) {
                *secondaryFielder = otherFielder;
            }
        } else {
            *primaryFielder = otherFielder;
            if (diff < 10.0f) {
                *secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
            }
        }
        return;
    }

    centerAngleDiff = __abs(angle - center->angleOfFieldersStartingPosition);
    otherAngleDiff = __abs(angle - other->angleOfFieldersStartingPosition);
    if (centerAngleDiff < otherAngleDiff + 0x40) {
        *primaryFielder = FIELDING_POSITION_CENTER_FIELD;
        *secondaryFielder = otherFielder;
    } else {
        *primaryFielder = otherFielder;
        *secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
    }
}

// .text:0x00033D9C size:0x34 mapped:0x80672E30
void setDeepFlyCornerOutfielderPresets(void) {
    assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 7);
    assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 6);
}

// .text:0x000334EC size:0x8B0 mapped:0x80672580
void setInitialFielderMovements_generalCase(int noSecondaryFielderLogic) {
    if (g_Ball.hitPlayType == HIT_PLAY_TYPE_SLOW_ROLLER) {
        determineSelectedfielderOnIFHit_Dribbler();
    } else if (g_Ball.maxYOfHit >= 5.0f && noSecondaryFielderLogic == 0) {
        int i;
        int bestIdx;
        f32 dx, dz;
        f32 sqx, sqz;
        f32 bestDist;

        dx = g_Fielders[FIELDING_POSITION_PITCHER].pos.x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        dz = g_Fielders[FIELDING_POSITION_PITCHER].pos.z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        sqx = dx * dx;
        sqz = dz * dz;
        bestDist = dolsqrtf2(sqx + sqz);
        bestDist += 3.0f;
        bestIdx = FIELDING_POSITION_PITCHER;

        for (i = FIELDING_POSITION_CATCHER; i < FIELDING_POSITION_LEFT_FIELD; i++) {
            f32 dist;

            dx = g_Fielders[i].pos.x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            dz = g_Fielders[i].pos.z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
            sqx = dx * dx;
            sqz = dz * dz;
            dist = dolsqrtf2(sqx + sqz);
            if (i == FIELDING_POSITION_SECOND_BASE || i == FIELDING_POSITION_SHORTSTOP) {
                dist -= 3.0f;
            }
            if (dist < bestDist) {
                bestDist = dist;
                bestIdx = i;
            }
        }

        g_FieldingLogic.selectedFielder = bestIdx;
        setFielderAutoMovementIfValid(bestIdx, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);

        if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_SECOND_BASE ||
            g_FieldingLogic.selectedFielder == FIELDING_POSITION_SHORTSTOP) {
            if (g_Ball.landingSpotAngle >= 0x3b8 && g_Ball.landingSpotAngle <= 0x448) {
                if (g_FieldingLogic.selectedFielder == FIELDING_POSITION_SECOND_BASE) {
                    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SHORTSTOP;
                } else {
                    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SECOND_BASE;
                }
                g_FieldingLogic.infielderSelectedOnPopFlyInd = 1;
            }
        }
    } else {
        int spread;
        sAng angle;
        sAng angleA, angleB;
        int angleGap;

        spread = 0x8c - g_Ball.Hit_HorizontalPower;
        if (spread < 0) {
            spread = 0;
        }
        if (spread > 0x40) {
            spread = 0x40;
        }

        angle = g_Ball.Hit_HorizontalAngle;

        if (angle >= 0x3a8 - spread && angle < spread + 0x458 && noSecondaryFielderLogic == 0) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_PITCHER;

            angleA = g_Fielders[FIELDING_POSITION_SECOND_BASE].angleOfFieldersStartingPosition;
            angleB = g_Fielders[FIELDING_POSITION_SHORTSTOP].angleOfFieldersStartingPosition;
            angleGap = angleB - angleA;
            if (angle < angleA + angleGap / 2) {
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SECOND_BASE;
            } else {
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SHORTSTOP;
            }

            if (g_Ball.landingSpotAngle >= 0x3b8 && g_Ball.landingSpotAngle <= 0x448) {
                g_FieldingLogic.infielderSelectedOnPopFlyInd = 1;
                if (g_FieldingLogic.secondaryFielder == FIELDING_POSITION_SECOND_BASE) {
                    setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);
                } else {
                    setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);
                }
            }
        } else {
            angleA = g_Fielders[FIELDING_POSITION_FIRST_BASE].angleOfFieldersStartingPosition;
            angleB = g_Fielders[FIELDING_POSITION_SECOND_BASE].angleOfFieldersStartingPosition;

            if (angle < angleA + (angleB - angleA) / 7) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_FIRST_BASE;
            } else if (angle < angleA + (angleB - angleA) * 2 / 5) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_FIRST_BASE;
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SECOND_BASE;
                setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);
            } else {
                angleA = g_Fielders[FIELDING_POSITION_SHORTSTOP].angleOfFieldersStartingPosition;
                if (angle < angleB + (angleA - angleB) / 2) {
                    g_FieldingLogic.selectedFielder = FIELDING_POSITION_SECOND_BASE;
                } else {
                    angleB = g_Fielders[FIELDING_POSITION_THIRD_BASE].angleOfFieldersStartingPosition;
                    angleGap = angleB - angleA;
                    if (angle < angleA + angleGap * 3 / 5) {
                        g_FieldingLogic.selectedFielder = FIELDING_POSITION_SHORTSTOP;
                    } else if (angle < angleB - angleGap / 5) {
                        g_FieldingLogic.selectedFielder = FIELDING_POSITION_THIRD_BASE;
                        g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SHORTSTOP;
                        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);
                    } else {
                        g_FieldingLogic.selectedFielder = FIELDING_POSITION_THIRD_BASE;
                    }
                }
            }
        }
    }

    setFielderAutoMovementIfValid(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);

    if (noSecondaryFielderLogic == 0) {
        s16 oldSecondary = g_FieldingLogic.secondaryFielder;

        if (oldSecondary < 0) {
            chooseSecondaryFielderFromClosestOutfielder();
            setFielderAutoMovementIfValid(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);
        } else {
            chooseSecondaryFielderFromClosestOutfielder();
            g_FieldingLogic.tertiaryFielder = g_FieldingLogic.secondaryFielder;
            g_FieldingLogic.secondaryFielder = oldSecondary;

            setFielderAutoMovementIfValid(g_FieldingLogic.secondaryFielder, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);

            setFielderAutoMovementIfValid(g_FieldingLogic.tertiaryFielder, AUTO_MOVEMENT_INITIAL_TERTIARY_FIELDER);

            g_FieldingLogic.secondaryFielderActiveInd = 1;
        }

        setInitialFielderMovements_CoverBases();
        setInitialFielderMovements_cutoffs();
        setInitialFielderMovements_restOfFielders();
    }
}

// .text:0x00033458 size:0x94 mapped:0x806724EC
void setInitialFielderMovements_generalCaseWithSecondary(void) {
    SET_INITIAL_FIELDER_MOVEMENTS_GENERAL_CASE_WITH_SECONDARY();
}

// .text:0x00033088 size:0x3D0 mapped:0x8067211C
void chooseSecondaryFielderFromClosestOutfielder(void) {
    InMemFielder* center = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
    int angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                              g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
    int side = FIELDING_POSITION_LEFT_FIELD;
    InMemFielder* other;
    f32 distCenter;
    f32 distSide;

    if (angle < g_Fielders[FIELDING_POSITION_CENTER_FIELD].angleOfFieldersStartingPosition) {
        side = FIELDING_POSITION_RIGHT_FIELD;
    }
    other = &g_Fielders[side];

    if (center->catchStrategy == CATCH_STRATEGY_IN_REACH && other->catchStrategy == CATCH_STRATEGY_IN_REACH) {
        if (center->nonCatchFlyBallStratInd == 0 && other->nonCatchFlyBallStratInd == 0 &&
            center->framesToGetToBallLandingSpot == other->framesToGetToBallLandingSpot) {
            distCenter = dolsqrtf2(
                SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[center->framesToGetToBallLandingSpot].pos.x - center->pos.x) +
                SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[center->framesToGetToBallLandingSpot].pos.z - center->pos.z));
            distSide = dolsqrtf2(
                SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[other->framesToGetToBallLandingSpot].pos.x - other->pos.x) +
                SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[other->framesToGetToBallLandingSpot].pos.z - other->pos.z));
            if (distCenter < distSide) {
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
            } else {
                g_FieldingLogic.secondaryFielder = side;
            }
        } else if (center->framesToGetToBallLandingSpot <= other->framesToGetToBallLandingSpot) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
        } else {
            g_FieldingLogic.secondaryFielder = side;
        }
    } else if (center->catchStrategy == CATCH_STRATEGY_IN_REACH) {
        g_FieldingLogic.secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
    } else if (other->catchStrategy == CATCH_STRATEGY_IN_REACH) {
        g_FieldingLogic.secondaryFielder = side;
    } else {
        int centerGap = __abs(angle - center->angleOfFieldersStartingPosition);
        int sideGap = __abs(angle - other->angleOfFieldersStartingPosition) + 0x60;

        if (centerGap < sideGap) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_CENTER_FIELD;
        } else {
            g_FieldingLogic.secondaryFielder = side;
        }
    }
}

// .text:0x000329A4 size:0x6E4 mapped:0x80671A38
void setInitialFielderMovements_foulBall(void) {
    s16 vAngle = g_Ball.Hit_VerticalAngle;
    sAng angle = g_Ball.Hit_HorizontalAngle;

    do {
        if (vAngle >= ANGLE4K(90) && vAngle <= ANGLE4K(270)) {
            angle += ANGLE4K(180);
            if (angle > ANGLE4K(360)) {
                angle -= ANGLE4K(360);
            }
        }

        if (angle >= ANGLE4K(315)) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
            setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_TRACK_BALL);
            break;
        }

        if (angle >= ANGLE4K(225)) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
            break;
        }

        if (angle >= ANGLE4K(180)) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
            setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_TRACK_BALL);
            break;
        }

        if (angle >= ANGLE4K(90)) {
            if (vAngle < 0x40) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_THIRD_BASE;
                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
                break;
            }

            if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 10.0f) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
                setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_TRACK_BALL);
                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
                break;
            }

            if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 20.0f) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_THIRD_BASE;
                setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_TRACK_BALL);
                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
                break;
            }

            if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 40.0f) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_SHORTSTOP;
                setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_TRACK_BALL);
                setFielderAutoMovement(FIELDING_POSITION_LEFT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
                break;
            }

            g_FieldingLogic.selectedFielder = FIELDING_POSITION_LEFT_FIELD;
            setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_TRACK_BALL);
            break;
        }

        if (vAngle < 0x40) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_FIRST_BASE;
            setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
            break;
        }

        if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 10.0f) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
            setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_TRACK_BALL);
            setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
            break;
        }

        if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 20.0f) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_FIRST_BASE;
            setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_TRACK_BALL);
            setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
            break;
        }

        if (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < 40.0f) {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_SECOND_BASE;
            setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_TRACK_BALL);
            setFielderAutoMovement(FIELDING_POSITION_RIGHT_FIELD, AUTO_MOVEMENT_TRACK_BALL);
            // BUG: no break here, unlike the third base side, so the right fielder replaces the second baseman.
        }

        g_FieldingLogic.selectedFielder = FIELDING_POSITION_RIGHT_FIELD;
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_TRACK_BALL);
    } while (0);

    setFielderAutoMovementIfValid(g_FieldingLogic.selectedFielder, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    setInitialFielderMovements_restOfFielders();
}

// .text:0x00032810 size:0x194 mapped:0x806718A4
void selectInitialFielders_linedriveThroughPitcher(void) {
    setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);

    g_FieldingLogic.selectedFielder = FIELDING_POSITION_PITCHER;
    if (g_Ball.Hit_HorizontalAngle < ANGLE4K(90)) {
        g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SECOND_BASE;
    } else {
        g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SHORTSTOP;
    }

    setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);

    {
        InMemFielder *f = &g_Fielders[FIELDING_POSITION_SHORTSTOP];
        f->autoMovementFunctionIndex = AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER;
        if (autoMovementFunctions[AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER].code >= 0) {
            g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_SHORTSTOP] = autoMovementFunctions[AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER].code;
        }
        f->writeOnly_stopReason = 0;
        f->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        f->unknown_writeOnly_always0 = 0;
        f->timeSinceThrowWasCaught = 0;
        f->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
    }

    g_FieldingLogic.infielderSelectedOnPopFlyInd = 1;
    {
        InMemFielder *f = &g_Fielders[FIELDING_POSITION_CENTER_FIELD];
        f->autoMovementFunctionIndex = AUTO_MOVEMENT_INITIAL_TERTIARY_FIELDER;
        if (autoMovementFunctions[AUTO_MOVEMENT_INITIAL_TERTIARY_FIELDER].code >= 0) {
            g_FieldingLogic.fielderAutoMovementCode[FIELDING_POSITION_CENTER_FIELD] = autoMovementFunctions[AUTO_MOVEMENT_INITIAL_TERTIARY_FIELDER].code;
        }
        f->writeOnly_stopReason = 0;
        f->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
        f->unknown_writeOnly_always0 = 0;
        f->timeSinceThrowWasCaught = 0;
        f->fielderTrackingBallState = FIELDER_TRACKING_BALL_NOT_STARTED;
        g_FieldingLogic.tertiaryFielder = FIELDING_POSITION_CENTER_FIELD;
        g_FieldingLogic.secondaryFielderActiveInd = 1;
    }

    setInitialFielderMovements_CoverBases();
    setInitialFielderMovements_cutoffs();
    setInitialFielderMovements_restOfFielders();
}

// .text:0x000327F4 size:0x1C mapped:0x80671888
BOOL isHitDribbler(void) {
    return g_Ball.hitPlayType == HIT_PLAY_TYPE_SLOW_ROLLER;
}

// .text:0x000323A4 size:0x450 mapped:0x80671438
// Backs up the pitcher with whichever right-side infielder can reach the dribbler soon enough.
static inline void selectRightSideSecondaryFielder(void) {
    int firstBasemanFrames = g_Fielders[FIELDING_POSITION_FIRST_BASE].framesToGetToBallLandingSpot;
    int secondBasemanFrames = g_Fielders[FIELDING_POSITION_SECOND_BASE].framesToGetToBallLandingSpot;
    int framesSlowerPitcher;

    if (secondBasemanFrames - 15 < firstBasemanFrames) {
        framesSlowerPitcher = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - secondBasemanFrames;
        if (framesSlowerPitcher < 120) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SECOND_BASE;
            return;
        }
    } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[firstBasemanFrames].pos.z < base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
        framesSlowerPitcher = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - firstBasemanFrames;
        if (framesSlowerPitcher < 80) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_FIRST_BASE;
            return;
        }
    } else {
        framesSlowerPitcher = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - secondBasemanFrames;
        if (framesSlowerPitcher < 120) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SECOND_BASE;
            return;
        }
    }

    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_FIRST_BASE;
}

// The same for the left side.
static inline void selectLeftSideSecondaryFielder(void) {
    s16 thirdBasemanFrames = g_Fielders[FIELDING_POSITION_THIRD_BASE].framesToGetToBallLandingSpot;
    int shortstopFrames = g_Fielders[FIELDING_POSITION_SHORTSTOP].framesToGetToBallLandingSpot;
    int framesSlowerPitcher;

    if (shortstopFrames - 15 < thirdBasemanFrames) {
        framesSlowerPitcher = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - shortstopFrames;
        if (framesSlowerPitcher < 120) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SHORTSTOP;
            return;
        }
    } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[thirdBasemanFrames].pos.z < base_MoundCoordinates[COVER_LOCATION_FIRST].z) {
        if (!(g_Runners[2].runnerStatus == RUNNER_STATUS_ON_FIELD && thirdBasemanFrames > 0)) {
            framesSlowerPitcher = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - thirdBasemanFrames;
            if (framesSlowerPitcher < 80) {
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_THIRD_BASE;
                return;
            }
        }
    } else {
        framesSlowerPitcher = g_Fielders[FIELDING_POSITION_PITCHER].framesToGetToBallLandingSpot - shortstopFrames;
        if (framesSlowerPitcher < 120) {
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_SHORTSTOP;
            return;
        }
    }

    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_THIRD_BASE;
}

void determineSelectedfielderOnIFHit_Dribbler(void) {
    InMemFielder* fielder;
    int index;

    if (g_Fielders[FIELDING_POSITION_CATCHER].cantCatchFlyBallInd == 0) {
        if (g_Runners[3].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[3].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
            g_Runners[3].fractionalBasesRan >= 3.25f &&
            g_Fielders[FIELDING_POSITION_CATCHER].framesToGetToBallLandingSpot > 0) {
            CoordAndDist* future = &g_Ball.physicsSubstruct.futureCoordsAndDist[g_Fielders[FIELDING_POSITION_CATCHER].framesToGetToBallLandingSpot];
            f32 dist = dolsqrtf2(future->pos.x * future->pos.x + future->pos.z * future->pos.z);

            if (dist < 5.0f) {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
                g_FieldingLogic.secondaryFielder = FIELDING_POSITION_PITCHER;
            } else {
                g_FieldingLogic.selectedFielder = FIELDING_POSITION_PITCHER;
            }
        } else {
            g_FieldingLogic.selectedFielder = FIELDING_POSITION_CATCHER;
            g_FieldingLogic.secondaryFielder = FIELDING_POSITION_PITCHER;
        }
    } else {
        g_FieldingLogic.selectedFielder = FIELDING_POSITION_PITCHER;
    }

    if (g_Ball.Hit_HorizontalAngle < ANGLE4K(90)) {
        selectRightSideSecondaryFielder();
    } else {
        selectLeftSideSecondaryFielder();
    }

    index = g_FieldingLogic.selectedFielder;
    fielder = &g_Fielders[index];
    setFielderAutoMovementIfValid(index, AUTO_MOVEMENT_INITIAL_SELECTED_FIELDER);

    index = g_FieldingLogic.secondaryFielder;
    if (g_FieldingLogic.secondaryFielder >= 0) {
        fielder = &g_Fielders[index];
        setFielderAutoMovementIfValid(index, AUTO_MOVEMENT_INITIAL_SECONDARY_FIELDER);
    }
}

/* ============================================================================
 * Steals, at-bat and pre-pitch positioning
 * Fielder reactions to steals, at-bat setup and the pre-pitch walk to the starting positions.
 * ============================================================================ */

// .text:0x00032090 size:0x314 mapped:0x80671124
void stealSetFielders(void) {
    InMemFielder* fielder;
    int i;
    int angle;
    u8 liveBallReason;
    BOOL quickThrow;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        if (i == FIELDING_POSITION_CATCHER) {
            fielder->angleOfFieldersStartingPosition = ANGLE4K(90);
        } else if (fielder->pos.x == 0.0f) {
            fielder->angleOfFieldersStartingPosition = ANGLE4K(90);
        } else {
            angle = (int)(2048.0f * ATAN2F(fielder->pos.z, fielder->pos.x) / 3.1415927f);
            if (angle < 0) {
                angle += ANGLE4K(180);
            }
            fielder->angleOfFieldersStartingPosition = angle;
        }
        fielder->distanceFromHomePlate = dolsqrtf2(fielder->pos.x * fielder->pos.x + fielder->pos.z * fielder->pos.z);
    }

    fielderActionsOnSteal();

    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    g_Ball.ballState = BALL_STATE_HELD;
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_FIELDED;
    g_Ball.fielderAboutToGetBall_hasBall = 0;
    g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    g_Ball.ballIsLooseInd_unused = 0;
    g_Ball.looseThrowState = LOOSE_THROW_STATE_NONE;

    liveBallReason = g_FieldingLogic.liveBallReason;
    if (liveBallReason == PICKOFF_STEAL_CODE_PICKOFF || liveBallReason == PICKOFF_STEAL_CODE_STEAL) {
        g_Ball.numberOfThrowsDuringPlay = 1;
    }

    if (g_Pitcher.pickOffLoc == PICKOFF_TARGET_STEAL) {
        g_Ball.ballPosition.x = g_Fielders[FIELDING_POSITION_CATCHER].pos.x;
        g_Ball.ballPosition.y = g_Fielders[FIELDING_POSITION_CATCHER].pos.y;
        g_Ball.ballPosition.z = g_Fielders[FIELDING_POSITION_CATCHER].pos.z;
        g_Ball.fielderWBallIndex = FIELDING_POSITION_CATCHER;
    } else {
        g_Ball.ballPosition.x = g_Fielders[FIELDING_POSITION_PITCHER].pos.x;
        g_Ball.ballPosition.y = g_Fielders[FIELDING_POSITION_PITCHER].pos.y;
        g_Ball.ballPosition.z = g_Fielders[FIELDING_POSITION_PITCHER].pos.z;
        g_Ball.fielderWBallIndex = FIELDING_POSITION_PITCHER;
        if (g_Pitcher.pickOffLoc >= COVER_LOCATION_FIRST && g_Pitcher.pickOffLoc <= COVER_LOCATION_THIRD) {
            g_FieldingLogic.locationThrownTo = g_Pitcher.pickOffLoc;
        }
        quickThrow = checkFieldingStat(g_GameLogic.teamFielding, g_Fielders[FIELDING_POSITION_PITCHER].rosterLocation,
                                       FIELDING_ABILITY_QUICK_THROW);
        g_Fielders[FIELDING_POSITION_PITCHER].throwWindUpFrames = throwWindUpFrames[VIDEO_RATE][quickThrow * 3 + 2];
    }
}

// .text:0x00031C50 size:0x440 mapped:0x80670CE4
void fielderActionsOnSteal(void) {
    int i;

    if (g_Pitcher.pickOffLoc == PICKOFF_TARGET_STEAL) {
        g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering = COVER_LOCATION_MOUND_CUTOFF;
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] = FIELDING_POSITION_PITCHER;
        setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_INFIELD_SUPPORT);

        g_Fielders[FIELDING_POSITION_CATCHER].locationResponsibleForCovering = COVER_LOCATION_HOME;
        setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_HAS_BALL);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_HOME] = FIELDING_POSITION_CATCHER;
    } else {
        setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_HAS_BALL);

        g_Fielders[FIELDING_POSITION_CATCHER].locationResponsibleForCovering = COVER_LOCATION_HOME;
        setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_HOME] = FIELDING_POSITION_CATCHER;
    }

    g_Fielders[FIELDING_POSITION_FIRST_BASE].locationResponsibleForCovering = COVER_LOCATION_FIRST;
    setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = FIELDING_POSITION_FIRST_BASE;

    g_Fielders[FIELDING_POSITION_THIRD_BASE].locationResponsibleForCovering = COVER_LOCATION_THIRD;
    setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] = FIELDING_POSITION_THIRD_BASE;

    if ((f32)__abs(g_Fielders[FIELDING_POSITION_SECOND_BASE].angleOfFieldersStartingPosition - ANGLE4K(90)) <
        (f32)__abs(g_Fielders[FIELDING_POSITION_SHORTSTOP].angleOfFieldersStartingPosition - ANGLE4K(90))) {
        g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_SECOND;
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SECOND_BASE;

        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_STAY_STILL);
    } else {
        g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_SECOND;
        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SHORTSTOP;

        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_STAY_STILL);
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].locationResponsibleForCovering >= 0 && g_Fielders[i].locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
            g_Fielders[i].coverRole = COVER_ROLE_BASE;
        }
    }

    assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 5);
    assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
    assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 4);
}

// .text:0x00031A3C size:0x214 mapped:0x80670AD0
void wildPitchSetFielders(void) {
    int i;
    InMemFielder* fielder;
    int angle;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        if (i == FIELDING_POSITION_CATCHER) {
            fielder->angleOfFieldersStartingPosition = ANGLE4K(90);
        } else if (fielder->pos.x == 0.0f) {
            fielder->angleOfFieldersStartingPosition = ANGLE4K(90);
        } else {
            angle = (int)(2048.0f * ATAN2F(fielder->pos.z, fielder->pos.x) / 3.1415927f);
            if (angle < 0) {
                angle += ANGLE4K(180);
            }
            fielder->angleOfFieldersStartingPosition = angle;
        }
        fielder->distanceFromHomePlate = dolsqrtf2(fielder->pos.x * fielder->pos.x + fielder->pos.z * fielder->pos.z);
    }

    fielderActionsOnWildPitch();

    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    g_Ball.ballState = BALL_STATE_LOOSE;
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_FIELDED;
    g_Ball.fielderAboutToGetBall_hasBall = FIELDING_POSITION_NONE;
    g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    g_Ball.ballIsLooseInd_unused = 0;
    g_Ball.looseThrowState = LOOSE_THROW_STATE_NONE;
}

// .text:0x00031678 size:0x3C4 mapped:0x8067070C
void fielderActionsOnWildPitch(void) {
    int i;

    g_Fielders[FIELDING_POSITION_PITCHER].locationResponsibleForCovering = COVER_LOCATION_HOME;
    setFielderAutoMovement(FIELDING_POSITION_PITCHER, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_HOME] = FIELDING_POSITION_PITCHER;

    if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
        setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_BALL_AI);
    } else {
        setFielderAutoMovement(FIELDING_POSITION_CATCHER, AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
    }

    g_Fielders[FIELDING_POSITION_FIRST_BASE].locationResponsibleForCovering = COVER_LOCATION_FIRST;
    setFielderAutoMovement(FIELDING_POSITION_FIRST_BASE, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST] = FIELDING_POSITION_FIRST_BASE;

    g_Fielders[FIELDING_POSITION_THIRD_BASE].locationResponsibleForCovering = COVER_LOCATION_THIRD;
    setFielderAutoMovement(FIELDING_POSITION_THIRD_BASE, AUTO_MOVEMENT_COVER_BASE);
    g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] = FIELDING_POSITION_THIRD_BASE;

    if ((f32)__abs(g_Fielders[FIELDING_POSITION_SECOND_BASE].angleOfFieldersStartingPosition - ANGLE4K(90)) <
        (f32)__abs(g_Fielders[FIELDING_POSITION_SHORTSTOP].angleOfFieldersStartingPosition - ANGLE4K(90))) {
        g_Fielders[FIELDING_POSITION_SECOND_BASE].locationResponsibleForCovering = COVER_LOCATION_SECOND;
        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SECOND_BASE;

        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_STAY_STILL);
    } else {
        g_Fielders[FIELDING_POSITION_SHORTSTOP].locationResponsibleForCovering = COVER_LOCATION_SECOND;
        setFielderAutoMovement(FIELDING_POSITION_SHORTSTOP, AUTO_MOVEMENT_COVER_BASE);
        g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_SECOND] = FIELDING_POSITION_SHORTSTOP;

        setFielderAutoMovement(FIELDING_POSITION_SECOND_BASE, AUTO_MOVEMENT_STAY_STILL);
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].locationResponsibleForCovering >= 0 && g_Fielders[i].locationResponsibleForCovering <= COVER_LOCATION_THIRD) {
            g_Fielders[i].coverRole = COVER_ROLE_BASE;
        }
    }

    assignFielderToPresetLocation(FIELDING_POSITION_LEFT_FIELD, 5);
    assignFielderToPresetLocation(FIELDING_POSITION_CENTER_FIELD, PRESET_LOCATION_OUTFIELD_NO_CATCH_1);
    assignFielderToPresetLocation(FIELDING_POSITION_RIGHT_FIELD, 4);
}

// .text:0x00031594 size:0xE4 mapped:0x80670628
void atBat_Fielders(void) {
    int i;
    InputStruct* control;

    control = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];

    for (i = 19; i >= 1; i--) {
        fielderControlStick_continuousAngleHistory[i] = fielderControlStick_continuousAngleHistory[i - 1];
    }

    if (ACTIVE_TUTORIAL()) {
        control = &g_Practice.inputs[g_GameLogic.teamFielding];
    }

    g_FieldingLogic.fielderInputs = control->buttonInput;
    g_FieldingLogic.fielderInputsLatestFrame = control->newButtonInput;
    g_FieldingLogic.fielderInputsRepeat = control->repeatButtonInput;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        updateFielder_SpecificValuesEachFrame(i);
    }

    fielding_prePitchAutomovement();
    fielding_updateFacingAndCollisions();
}

// .text:0x000313B0 size:0x1E4 mapped:0x80670444
void fielding_updateFacingAndCollisions(void) {
    InMemFielder* fielder;
    int i;
    u8 minigamesEnabled;
    int matchIdx;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        minigamesEnabled = g_d_GameSettings.minigamesEnabled;
        if (minigamesEnabled) {
            for (matchIdx = 0; matchIdx < MINIGAME_PLAYER_COUNT; matchIdx++) {
                if ((s8)g_Minigame.minigameFielderIndex[matchIdx] == i) {
                    break;
                }
            }
            if (matchIdx >= MINIGAME_PLAYER_COUNT) {
                continue;
            }
        }

        if (fielder->currentVelocity > 0.0f) {
#if VERSION >= VERSION_JP // the demos don't check the pause here
            if (pauseControl.isPaused == 0)
#endif
            {
                fielder->desiredMovementDirection = ATAN2F(fielder->velocityZ, fielder->velocityX);
            }
        } else if (g_Pitcher.pitchTotalTimeCounter <= 0 && g_Runners[1].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                   i == FIELDING_POSITION_FIRST_BASE && !minigamesEnabled) {
            fielder->desiredMovementDirection = -3.1415927f;
        } else {
            fielder->desiredMovementDirection = ATAN2F(-fielder->pos.z, -fielder->pos.x);
        }

        if (fielder->velocityX != 0.0f || fielder->velocityZ != 0.0f) {
            fielder->desiredMovementDirection2 = ATAN2F(fielder->velocityZ, fielder->velocityX);
            fielder->runningAngle = radToShortAngle(fielder->desiredMovementDirection2);
        } else {
            fielder->desiredMovementDirection2 = 0.0f;
            fielder->runningAngle = -1;
        }

        if (g_d_GameSettings.minigamesEnabled) {
            g_Minigame.minigameRelatedIndex = i;
            fielding_handleCollisionsAndSpecialActions();
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        minigame_handleFielderCollisions();
    } else {
        fielding_handleCollisionsAndSpecialActions();
    }
}

// .text:0x00030D74 size:0x63C mapped:0x8066FE08
void fielding_prePitchAutomovement(void) {
    int i;
    InMemFielder* fielder;

#if VERSION >= VERSION_US
    if (pauseControl.isPaused == 0)
#endif
    {
        setFieldersAutoCoordsToStartingPositions();

        for (i = 2; i < PLAYERS_PER_TEAM; i++) {
            int farFromLocation;

            fielder = &g_Fielders[i];
            farFromLocation = 0;
            if (fielder->distanceFromAutoLocation > 0.2f) {
                farFromLocation = 1;
            } else if (fielder->currentVelocity >= 0.1f &&
                       fielder->distanceFromAutoLocation > 0.05f) {
                farFromLocation = 1;
            }

            if (farFromLocation) {
                if (g_Pitcher.pitchTotalTimeCounter <= 0) {
                    fielder->currentVelocity = 0.1f;
                } else if (g_Batter.buntStatus >= BUNT_STATUS_STARTING && g_Batter.buntStatus <= BUNT_STATUS_STRIKE &&
                           (i == FIELDING_POSITION_FIRST_BASE || i == FIELDING_POSITION_THIRD_BASE)) {
                    fielder->currentVelocity += fielder->runningAccelerationFactor;
                    if (fielder->currentVelocity > fielder->joggingSpeed) {
                        fielder->currentVelocity = fielder->joggingSpeed;
                    }
                } else if (((i == FIELDING_POSITION_SECOND_BASE && g_Batter.batterHand == BATTING_HAND_RIGHT) ||
                            (i == FIELDING_POSITION_SHORTSTOP && g_Batter.batterHand != BATTING_HAND_RIGHT)) &&
                           g_Runners[1].runnerStatus != RUNNER_STATUS_NONE &&
                           g_Runners[1].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                    fielder->currentVelocity += fielder->runningAccelerationFactor;
                    if (fielder->currentVelocity > fielder->joggingSpeed) {
                        fielder->currentVelocity = fielder->joggingSpeed;
                    }
                } else if (FIELDER_SETTLE_FRAMES > g_Pitcher.pitchTotalTimeCounter) {
                    fielder->numFramesToGetToAutoLocation = FIELDER_SETTLE_FRAMES - g_Pitcher.pitchTotalTimeCounter;
                    fielder->currentVelocity =
                        fielder->distanceFromAutoLocation / fielder->numFramesToGetToAutoLocation;
                } else {
                    fielder->numFramesToGetToAutoLocation = 0;
                    fielder->currentVelocity = 0.0f;
                }

                fielder->distanceFromAutoLocation -= fielder->currentVelocity;

                if (fielder->currentVelocity <= 0.0f) {
                    fielder->currentVelocity = 0.0f;
                    fielder->numFramesToGetToAutoLocation = -1;
                } else if (fielder->distanceFromAutoLocation < 0.0f) {
                    fielder->velocityX = fielder->IntendedLocation.x - fielder->pos.x;
                    fielder->velocityZ = fielder->IntendedLocation.z - fielder->pos.z;
                    fielder->pos.x = fielder->IntendedLocation.x;
                    fielder->pos.z = fielder->IntendedLocation.z;
                    fielder->distanceFromAutoLocation = 0.0f;
                    fielder->numFramesToGetToAutoLocation = 0;
                } else {
                    fielder->velocityX = fielder->currentVelocity * COSF(fielder->desiredMovementDirection2);
                    fielder->velocityZ = fielder->currentVelocity * SINF(fielder->desiredMovementDirection2);
                    fielder->pos.x += fielder->velocityX;
                    fielder->pos.z += fielder->velocityZ;
                    fielder->numFramesToGetToAutoLocation =
                        (s16)(fielder->distanceFromAutoLocation / fielder->currentVelocity);
                }

                fielder->standingStillInd = FALSE;
            } else {
                fielder->velocityX = fielder->IntendedLocation.x - fielder->pos.x;
                fielder->velocityZ = fielder->IntendedLocation.z - fielder->pos.z;
                fielder->pos.x = fielder->IntendedLocation.x;
                fielder->pos.z = fielder->IntendedLocation.z;
                fielder->distanceFromAutoLocation = 0.0f;
                fielder->currentVelocity = 0.0f;
                fielder->standingStillInd = TRUE;
                fielder->numFramesToGetToAutoLocation = -1;
            }
        }

        g_Fielders[FIELDING_POSITION_PITCHER].pos.x = g_Pitcher.pitcher.x;
        g_Fielders[FIELDING_POSITION_PITCHER].pos.z = g_Pitcher.pitcher.z;
    }
}

// .text:0x00030A58 size:0x31C mapped:0x8066FAEC
void setFieldersAutoCoordsToStartingPositions(void) {
    int i;
    f32 outX;
    f32 outZ;
    f32 dx;
    f32 dz;
    f32 dxSq;
    f32 dzSq;
    InMemFielder* fielder;

    for (i = 2; i < PLAYERS_PER_TEAM; i++) {
        fielding_setStartingCoordinates(i, &outX, &outZ);

        fielder = &g_Fielders[i];
        dx = fielder->pos.x - outX;
        dz = fielder->pos.z - outZ;
        dxSq = dx * dx;
        dzSq = dz * dz;

        if (dolsqrtf2(dxSq + dzSq) < 0.1f) {
            outX = fielder->pos.x;
            outZ = fielder->pos.z;
        }

        setFielderAutoCoords_onlyFlagIfMoving(i, outX, outZ);
    }
}

// .text:0x000308B8 size:0x1A0 mapped:0x8066F94C
void setFielderAutoCoords_onlyFlagIfMoving(int fielderIndex, f32 x, f32 z) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;

    fielder->IntendedLocation.x = x;
    fielder->IntendedLocation.z = z;

    dx = x - fielder->pos.x;
    dz = z - fielder->pos.z;

    if (0.0f == dx && 0.0f == dz) {
        fielder->currentVelocity = 0.0f;
        fielder->distanceFromAutoLocation = 0.0f;
    } else {
        fielder->desiredMovementDirection2 = ATAN2F(dz, dx);
        fielder->distanceFromAutoLocation = dolsqrtf2(dx * dx + dz * dz);
        fielder->goingToAutoLocationInd = 1;
    }
}

// .text:0x0003061C size:0x29C mapped:0x8066F6B0
void moveFieldersFromDugoutToStartingPositions(void) {
    int i;
    f32 dx;
    f32 dz;
    f32 dist;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];

        if (fielder->unused_initSomeDugoutBehaviour == 0) {
            fielder->unused_initSomeDugoutBehaviour = 1;
            fielder->pos.x =
                dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome ^ 1].x;
            fielder->pos.y = 0.0f;
            fielder->pos.z =
                dugoutCoordinates[g_d_GameSettings.StadiumID][g_GameLogic.fieldingTeamIsHome ^ 1].z;
            fielder->IntendedLocation.x = fieldingStartingCoords_regular[i].x;
            fielder->IntendedLocation.z = fieldingStartingCoords_regular[i].z;
            fielder->dugoutExitDelayFrames = RandomInt_Game(30);
        }

        dx = fielder->IntendedLocation.x - fielder->pos.x;
        dz = fielder->IntendedLocation.z - fielder->pos.z;
        dist = dolsqrtf2(dx * dx + dz * dz);

        if (dist < 0.3f ||
            fielder->dugoutExitDelayFrames > g_GameLogic.framesInGameStatus) {
            fielder->velocityX = 0.0f;
            fielder->velocityZ = 0.0f;
            fielder->currentVelocity = 0.0f;
        } else {
            fielder->velocityX = 0.25f * (dx / dist) - 0.01f;
            fielder->pos.x += fielder->velocityX;
            fielder->velocityZ = 0.25f * (dz / dist) - 0.01f;
            fielder->pos.z += fielder->velocityZ;
            fielder->currentVelocity = 0.25f;
        }
    }

    fielding_updateFacingAndCollisions();
    g_FieldingLogic.catcherNotFocusedOnRunnerScoring = 0;
    g_Ball.framesSinceHit = 100;
}

/* ============================================================================
 * Wall jumps, clambers, wall splats and jumps
 * Position and velocity updates while jumping, wall jumping, clambering and wall splatting.
 * ============================================================================ */

// .text:0x00030564 size:0xB8 mapped:0x8066F5F8
int walljump_calculateJumpedOffWallPositionAndVelocity(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->wallJumpStatus == WALL_JUMP_STATUS_JUMPING_OFF) {
        fielder->wallActionVelo.x *= fielderActionConstants[VIDEO_RATE][14];
        fielder->wallActionVelo.z *= fielderActionConstants[VIDEO_RATE][14];
        fielder->pos.x += fielder->wallActionVelo.x;
        fielder->pos.z += fielder->wallActionVelo.z;
        fielder->IntendedLocation.x = fielder->pos.x;
        fielder->IntendedLocation.z = fielder->pos.z;
        fielder->unused_movedThisFrame = 1;
    } else if (fielder->wallJumpStatus == WALL_JUMP_STATUS_LANDED) {
        fielder->currentVelocity = 0.0f;
        fielder->wallActionCountDown -= 1;
        if (fielder->wallActionCountDown == 0) {
            fielder->wallJumpStatus = WALL_JUMP_STATUS_NONE;
        }
    }

    return 1;
}

// .text:0x00030214 size:0x350 mapped:0x8066F2A8
int clamberInitialization(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecSrcDst inVec;
    CollisionStruct collision;
    int type;
    f32 dx, dz;
    f32 dist;
    f32 magnitude;

    if ((0.0f == fielder->xMovementDir && 0.0f == fielder->zMovementDir) ||
        fielder->runningAngle < 0) {
        return 0;
    }

    inVec.dst.y = -0.5f;
    inVec.src.y = -0.5f;
    inVec.src.x = fielder->pos.x;
    inVec.src.z = fielder->pos.z;
    inVec.dst.x = fielder->xMovementDir * fielderActionConstants[VIDEO_RATE][15] + fielder->pos.x;
    inVec.dst.z = fielder->zMovementDir * fielderActionConstants[VIDEO_RATE][15] + fielder->pos.z;

    type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
    if (type != BALL_COLLISION_TYPE_WALL) {
        return 0;
    }

    fielder->clamberStatus = CLAMBER_STATUS_CLIMBING;

    dx = inVec.dst.x - fielder->pos.x;
    dz = inVec.dst.z - fielder->pos.z;
    dist = dolsqrtf2(dx * dx + dz * dz);

    fielder->specialActionCountdown = (int)(dist / fielderActionConstants[VIDEO_RATE][16]) + 1;
    fielder->wallActionLocationX = collision.normal.x * fielderActionConstants[VIDEO_RATE][27] + collision.position.x;
    fielder->wallactionLocationZ = collision.normal.z * fielderActionConstants[VIDEO_RATE][27] + collision.position.z;
    fielder->wallActionVelo.y = fielderActionConstants[VIDEO_RATE][17];
    fielder->wallActionCurrentHeight = 0.0f;

    magnitude = dolsqrtf2(SQ(collision.normal.x) + SQ(collision.normal.z));
    fielder->actionDirectionRadians = collision.normal.x / magnitude;
    fielder->wallActionFacingAngle = collision.normal.z / magnitude;
    fielder->currentVelocity = 0.0f;

    return 1;
}

// .text:0x000300B8 size:0x15C mapped:0x8066F14C
void clamber_setPosAndVelo(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    fielder->clamberMoveDirection = CLAMBER_MOVE_DIRECTION_NONE;

    if (fielder->clamberStatus == CLAMBER_STATUS_CLIMBING) {
        f32 dx = (fielder->wallActionLocationX - fielder->pos.x) / (f32)fielder->specialActionCountdown;
        f32 dz = (fielder->wallactionLocationZ - fielder->pos.z) / (f32)fielder->specialActionCountdown;

        fielder->pos.x += dx;
        fielder->pos.z += dz;
        fielder->wallActionVelo.y -= fielderActionConstants[VIDEO_RATE][18];
        fielder->wallActionCurrentHeight += fielder->wallActionVelo.y;
        if (fielder->wallActionCurrentHeight < 0.0f) {
            fielder->wallActionCurrentHeight = 0.0f;
        }
        fielder->specialActionCountdown--;
        if (fielder->specialActionCountdown <= 0) {
            fielder->clamberStatus = CLAMBER_STATUS_ON_WALL;
        }
    } else if (fielder->clamberStatus == CLAMBER_STATUS_ON_WALL) {
        setClamberPos(fielderIndex);
        fielder->specialActionCountdown = 0;
    } else if (fielder->clamberStatus >= CLAMBER_STATUS_LET_GO) {
        clamberJumpOffWall(fielderIndex);
        return;
    }

    fielder->velocityX = fielder->pos.x - fielder->posXLastFrame;
    fielder->velocityZ = fielder->pos.z - fielder->posZLastFrame;
}

// .text:0x0002FF2C size:0x18C mapped:0x8066EFC0
void clamberJumpOffWall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int countdown = fielder->specialActionCountdown;

    if (countdown < S16_MAX - 1) {
        fielder->specialActionCountdown = countdown + 1;
    } else {
        fielder->specialActionCountdown = S16_MAX;
    }

    if (fielder->clamberStatus == CLAMBER_STATUS_JUMP_OFF_DELAYED) {
        if (fielder->specialActionCountdown < specialFielderActionConstants[VIDEO_RATE].clamberJumpOffDelay) {
            return;
        }
    }

    if (fielder->clamberStatus == CLAMBER_STATUS_LET_GO || fielder->clamberStatus == CLAMBER_STATUS_JUMP_OFF_DELAYED) {
        if (fielder->clamberStatus == CLAMBER_STATUS_LET_GO) {
            fielder->wallActionVelo.x = fielder->actionDirectionRadians * fielderActionConstants[VIDEO_RATE][19];
            fielder->wallActionVelo.z = fielder->wallActionFacingAngle * fielderActionConstants[VIDEO_RATE][19];
            fielder->wallActionVelo.y = fielderActionConstants[VIDEO_RATE][21];
        } else {
            fielder->wallActionVelo.x = fielder->actionDirectionRadians * fielderActionConstants[VIDEO_RATE][20];
            fielder->wallActionVelo.z = fielder->wallActionFacingAngle * fielderActionConstants[VIDEO_RATE][20];
            fielder->wallActionVelo.y = fielderActionConstants[VIDEO_RATE][22];
        }
        fielder->clamberStatus++;
    } else {
        fielder->wallActionVelo.x = fielder->wallActionVelo.x * fielderActionConstants[VIDEO_RATE][23];
        fielder->wallActionVelo.z = fielder->wallActionVelo.z * fielderActionConstants[VIDEO_RATE][23];
        fielder->wallActionVelo.y = fielder->wallActionVelo.y + fielderActionConstants[VIDEO_RATE][24];
    }

    fielder->pos.x = fielder->pos.x + fielder->wallActionVelo.x;
    fielder->pos.z = fielder->pos.z + fielder->wallActionVelo.z;
    fielder->wallActionCurrentHeight = fielder->wallActionCurrentHeight + fielder->wallActionVelo.y;
    if (fielder->wallActionCurrentHeight <= 0.0f) {
        fielder->wallActionCurrentHeight = 0.0f;
        fielder->clamberStatus = CLAMBER_STATUS_NONE;
        fielder->wallActionFacingAngleInd = 1;
    }

    fielder->velocityX = fielder->pos.x - fielder->posXLastFrame;
    fielder->velocityZ = fielder->pos.z - fielder->posZLastFrame;
}

// .text:0x0002FB9C size:0x390 mapped:0x8066EC30
void setClamberPos(int fielderIndex) {
    // Kept gotos: up/down and left/right are separate steps, and using a zero direction adds tests.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecSrcDst inVec;
    CollisionStruct collision;
    f32 cosComponent;
    f32 sinComponent;
    f32 height;
    f32 angle;
    f32 magnitude;
    int type;
    int nextMoveDirection;
    int moveDirection;
    BOOL collided = FALSE;

    height = fielder->wallActionCurrentHeight;

    if (g_Ball.ballState == BALL_STATE_HELD || g_Ball.ballState == BALL_STATE_THROWN) {
        fielder->clamberStatus = CLAMBER_STATUS_LET_GO;
        return;
    }

    if (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_A) {
        fielder->clamberStatus = CLAMBER_STATUS_LET_GO;
        return;
    }

    if (g_FieldingLogic.fielderInputs & INPUT_BUTTON_UP) {
        moveDirection = CLAMBER_MOVE_DIRECTION_UP;
        height = height + fielderActionConstants[VIDEO_RATE][25];
    } else if (g_FieldingLogic.fielderInputs & INPUT_BUTTON_DOWN) {
        moveDirection = CLAMBER_MOVE_DIRECTION_DOWN;
        height = height - fielderActionConstants[VIDEO_RATE][25];
    } else {
        goto horizontal;
    }

    if (height <= 0.0f) {
        fielder->clamberStatus = CLAMBER_STATUS_LET_GO;
        return;
    }

    inVec.dst.y = -(height + fielder->hitbox[3]);
    inVec.src.y = -(height + fielder->hitbox[3]);
    inVec.src.x = 5.0f * fielder->actionDirectionRadians + fielder->pos.x;
    inVec.src.z = 5.0f * fielder->wallActionFacingAngle + fielder->pos.z;
    inVec.dst.x = fielder->pos.x - 5.0f * fielder->actionDirectionRadians;
    inVec.dst.z = fielder->pos.z - 5.0f * fielder->wallActionFacingAngle;

    type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
    if (type == BALL_COLLISION_TYPE_WALL) {
        fielder->wallActionCurrentHeight = height;
        collided = TRUE;
        fielder->clamberMoveDirection = moveDirection;
    } else {
        return;
    }

horizontal:
    if (g_FieldingLogic.fielderInputs & INPUT_BUTTON_RIGHT) {
        angle = fielder->angleFromHomeRadians - fielderActionConstants[VIDEO_RATE][26];
        nextMoveDirection = CLAMBER_MOVE_DIRECTION_RIGHT;
    } else if (g_FieldingLogic.fielderInputs & INPUT_BUTTON_LEFT) {
        angle = fielder->angleFromHomeRadians + fielderActionConstants[VIDEO_RATE][26];
        nextMoveDirection = CLAMBER_MOVE_DIRECTION_LEFT;
    } else {
        goto finish;
    }

    getComponentsFromRad(angle, &cosComponent, &sinComponent);

    {
        f32 farDist;
        f32 nearDist;

        nearDist = fielder->distanceFromHomePlate - 5.0f;
        farDist = 5.0f + fielder->distanceFromHomePlate;
        inVec.src.x = cosComponent * nearDist;
        inVec.src.z = sinComponent * nearDist;
        inVec.dst.x = cosComponent * farDist;
        inVec.dst.z = sinComponent * farDist;
    }
    inVec.dst.y = -(fielder->wallActionCurrentHeight + fielder->hitbox[4]);
    inVec.src.y = -(fielder->wallActionCurrentHeight + fielder->hitbox[4]);

    type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
    if (type == BALL_COLLISION_TYPE_WALL) {
        fielder->pos.x = collision.position.x;
        fielder->pos.z = collision.position.z;
        if (nextMoveDirection != CLAMBER_MOVE_DIRECTION_NONE) {
            fielder->clamberMoveDirection = nextMoveDirection;
        }
        collided = TRUE;
    } else {
        collided = FALSE;
    }

finish:
    if (collided) {
        magnitude = dolsqrtf2(SQ(collision.normal.x) + SQ(collision.normal.z));
        fielder->actionDirectionRadians = collision.normal.x / magnitude;
        fielder->wallActionFacingAngle = collision.normal.z / magnitude;
    }
}

// .text:0x0002F924 size:0x278 mapped:0x8066E9B8
void wallSplat_setPosAndVelo(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_HITTING_WALL) {
        f32 factor;
        f32 dx = fielder->wallActionLocationX - fielder->pos.x;
        f32 dz = fielder->wallactionLocationZ - fielder->pos.z;
        f32 dy = fielder->wallActionLocationY - fielder->wallActionCurrentHeight;

        if (fielder->wallSplatStageCountDown > 1) {
            factor = 1.0f / (f32)fielder->wallSplatStageCountDown;
        } else {
            factor = 1.0f;
        }

        dx *= factor;
        dz *= factor;
        dy *= factor;
        fielder->velocityX = dx;
        fielder->velocityZ = dz;
        fielder->pos.x += fielder->velocityX;
        fielder->pos.z += fielder->velocityZ;
        fielder->wallActionCurrentHeight += dy;

        fielder->wallSplatStageCountDown--;
        if (fielder->wallSplatStageCountDown == 0) {
            fielder->wallSplatStatus = WALL_SPLAT_STATUS_AT_WALL;
            fielder->wallSplatStageCountDown = specialFielderActionConstants[VIDEO_RATE].wallSplatStage2Frames;

#if VERSION >= VERSION_JP // the demos use the fielding team in minigames too
            if (g_d_GameSettings.minigamesEnabled) {
                if (g_Minigame.playerSlots.aiControlledInd[fielder->minigamePlayerSlot] == 0) {
                    rumblePlayer(g_Minigame.playerSlots.characterIndex[fielder->minigamePlayerSlot], 2);
                }
            } else
#endif
            {
                if (!g_GameLogic.teamIsCPU[g_GameLogic.teamFielding]) {
                    rumblePlayer(g_GameLogic.teamFielding, 2);
                }
            }
            playCharacterSound(fielder->CharID, VOICE_FIRE_BALL);
        }
    } else if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_AT_WALL) {
        fielder->wallSplatStageCountDown--;
        if (fielder->wallSplatStageCountDown == 0) {
            fielder->wallSplatStatus = WALL_SPLAT_STATUS_SLIDING_DOWN;
            fielder->wallSplatStageCountDown = specialFielderActionConstants[VIDEO_RATE].wallSplatStage3Frames;
        }
    } else if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_SLIDING_DOWN) {
        fielder->wallActionCurrentHeight -= fielder->wallActionCurrentHeight / (f32)fielder->wallSplatStageCountDown;

        fielder->wallSplatStageCountDown--;
        if (fielder->wallSplatStageCountDown == 0) {
            fielder->wallActionCurrentHeight = 0.0f;
            fielder->wallSplatStatus = WALL_SPLAT_STATUS_ON_GROUND;
            fielder->wallSplatStageCountDown = specialFielderActionConstants[VIDEO_RATE].wallSplatStage4Frames;
        }
    } else if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_ON_GROUND) {
        fielder->wallSplatStageCountDown--;
        if (fielder->wallSplatStageCountDown == 0) {
            fielder->wallSplatStatus = WALL_SPLAT_STATUS_NONE;
        }
    }
}

// .text:0x0002F7D4 size:0x150 mapped:0x8066E868
void startFielderJump(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int hasSuperJump = fielder->hasSuperJump;
    int idx = fielderIndex;
    int hangFrames;
    int framesToApex;
    f32 horizontalScale = 0.1f;

    fielder->isJump = 1;
    fielder->jumpY = 0.0f;

    if (g_d_GameSettings.minigamesEnabled) {
        idx = minigameFielderAnimationIndex(fielderIndex);
    }

    fielder->jumpVelocity.y = fielderJumpConsts[VIDEO_RATE][hasSuperJump][0];
    fielder->jumpVelocity.x = fielder->xMovementDir * horizontalScale * fielderJumpConsts[VIDEO_RATE][hasSuperJump][2];

    hangFrames = (int)fielderJumpConsts[VIDEO_RATE][hasSuperJump][3];

    fielder->jumpVelocity.z = fielder->zMovementDir * horizontalScale * fielderJumpConsts[VIDEO_RATE][hasSuperJump][2];

    framesToApex = (int)(fielder->jumpVelocity.y / fielderJumpConsts[VIDEO_RATE][hasSuperJump][1]);

    fielder->jumpApexFrame = framesToApex + 1;
    fielder->jumpCountDown = (framesToApex + 1) + (framesToApex + 1) + hangFrames;
    fielder->jumpCountUp = 0;

    if (hasSuperJump != 0) {
        starSparks_startForFieldingAbility(hugeAnimStruct.objects[idx], FIELDING_ABILITY_SUPER_JUMP);
    }
}

// .text:0x0002F574 size:0x260 mapped:0x8066E608
void jumpSetPosAndVelo(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXYZ scratch;
    int collided;
    int hasSuperJump = fielder->hasSuperJump;

    fielder->jumpCountUp++;

    fielder->jumpVelocity.y -= fielderJumpConsts[VIDEO_RATE][hasSuperJump][1];
    if (fielder->jumpCountDown >= fielder->jumpApexFrame && fielder->jumpVelocity.y < 0.0f) {
        fielder->jumpVelocity.y = 0.0f;
    }
    fielder->jumpY += fielder->jumpVelocity.y;
    fielder->jumpCountDown--;

    if (fielder->jumpVelocity.x != 0.0f || fielder->jumpVelocity.z != 0.0f) {
        fielder->velocityX = fielder->jumpVelocity.x;
        fielder->velocityZ = fielder->jumpVelocity.z;
        fielder->currentVelocity = dolsqrtf2(fielder->velocityX * fielder->velocityX + fielder->velocityZ * fielder->velocityZ);

        collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
        if (collided != 0) {
            fielder->jumpVelocity.x = 0.0f;
            fielder->jumpVelocity.z = 0.0f;
#if VERSION >= VERSION_JP // the demos only stop the jump
            fielder->velocityX = 0.0f;
            fielder->velocityZ = 0.0f;
            fielder->currentVelocity = 0.0f;
#endif
        } else {
            fielder->pos.x += fielder->velocityX;
            fielder->pos.z += fielder->velocityZ;
        }
    }

    fielder->IntendedLocation.x = fielder->pos.x;
    fielder->IntendedLocation.z = fielder->pos.z;
    fielder->unused_movedThisFrame = 1;

    if (fielder->jumpCountDown <= 0) {
        fielder->isJump = 0;
        fielder->jumpY = 0.0f;
        fielder->framesSinceStartedMoving = 0;
    }
}

/* ============================================================================
 * Minigames and Toy Field
 * Minigame dash fielding, Toy Field, and the minigame-specific auto-movements.
 * ============================================================================ */

// .text:0x0002F484 size:0xF0 mapped:0x8066E518
void miniGameDash(void) {
    int i;

    fielderResetAndStoreValuesEachFrame();
#ifndef __MWERKS__
    minigameLeftoverZ = 0.0f;
#endif

    for (i = 0; i < (int) ARRAY_COUNT(g_Minigame.minigameFielderIndex); i++) {
        if ((s8)g_Minigame.minigameFielderIndex[i] >= 0) {
            g_FieldingLogic.dashPtr = &g_FieldingLogic.fielderDashByPort[i];
            g_FieldingLogic.jumpDiveStruct = &g_FieldingLogic.specialActionChecks[i];

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_Minigame.toyField_framesSinceTurnEndText != 0 &&
                i == (s8) g_Minigame.toyField_turnPlayer) {
                if (minigameDashUpdateFieldingVals(i)) {
                    continue;
                }
            }

            if (g_Minigame.playerSlots.aiControlledInd[i] == 0) {
                minigameDashUpdateFieldingVariables(i);
#ifndef __MWERKS__
                minigameLeftoverZ = 0.0f; // the same calls are deeper in the stack here
#endif
            } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
                minigameDashUpdateFieldingVariables(i);
            } else {
                minigameCpuFielderUpdate(i);
            }
        }
    }
}

// .text:0x0002EEC4 size:0x5C0 mapped:0x8066DF58
void minigameDashUpdateFieldingVariables(int minigameFielderSlot) {
    // Kept goto: calling the update in both places copies it, because it is inlined.
    InMemFielder* fielder;
    InputStruct* control;
    s16* charHist;
    s16 stickAngle;
    int fielderIndex;
    s32 i;

    fielderIndex = g_Minigame.playerSlots.fielderIndex[minigameFielderSlot];
    fielder = &g_Fielders[fielderIndex];
    g_Minigame.activeFielderSlot = minigameFielderSlot;
    g_Minigame.minigameRelatedIndex = fielderIndex;

    control = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot]];

    if (minigame_getAIDrivenInputInd(g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot])) {
        control = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot]];
    }

    charHist = characterStickAngleHistory[g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot]];

    for (i = 19; i >= 1; i--) {
        fielderControlStick_continuousAngleHistory[i] = charHist[i - 1];
    }

    stickAngle = control->controlStickAngle;
    fielderControlStick_continuousAngleHistory[0] = stickAngle;

    if (stickAngle == -1) {
        for (i = 1; i < 20; i++) {
            fielderControlStick_continuousAngleHistory[i] = -1;
        }
    }

    if (fielderControlStick_continuousAngleHistory[1] >= 0 &&
        fielderControlStick_continuousAngleHistory[2] != 0) {
        currentStickDirection = fielderControlStick_continuousAngleHistory[0];
    } else {
        currentStickDirection = -1;
    }

    for (i = 0; i < 20; i++) {
        charHist[i] = fielderControlStick_continuousAngleHistory[i];
    }

    g_FieldingLogic.fielderInputs = control->buttonInput;
    g_FieldingLogic.fielderInputsLatestFrame = control->newButtonInput;
    g_FieldingLogic.fielderInputsRepeat = control->repeatButtonInput;

    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_PIRANHA_PANIC &&
        (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_A)) {
        g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_DIVE;
        g_FieldingLogic.jumpDiveStruct->stickAngleWhenPressingA = fielderControlStick_continuousAngleHistory[0];
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC ||
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_STAY_STILL || fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_OFF_BASE_REASSIGN) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
        }
    } else {
        if (g_Ball.framesSinceHit <= 0) {
            return;
        }

        if (g_Ball.framesSinceHit == 1) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
            goto updateEachFielder;
        }
    }

    updateSprintPointers();
    updateFielder_SpecificValuesEachFrame(fielderIndex);
    autoMovementFunctions[fielder->autoMovementFunctionIndex].fn(fielderIndex);
    fielderUpdateChasingRunnerValues(fielderIndex);

updateEachFielder:
    fielding_updateAllFieldersPostMovement();
}

// .text:0x0002EA88 size:0x43C mapped:0x8066DB1C
void minigameCpuFielderUpdate(int minigameFielderSlot) {
    // Kept goto: calling the update in both places copies it, because it is inlined.
    InMemFielder* fielder;
    int i;
    int fielderIndex;

    fielderIndex = g_Minigame.playerSlots.fielderIndex[minigameFielderSlot];
    fielder = &g_Fielders[fielderIndex];

    for (i = 19; i >= 1; i--) {
        fielderControlStick_continuousAngleHistory[i] = -1;
    }

    g_FieldingLogic.fielderInputs = 0;
    g_FieldingLogic.fielderInputsLatestFrame = 0;
    g_FieldingLogic.fielderInputsRepeat = 0;

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
        if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_STAY_STILL || fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_OFF_BASE_REASSIGN) {
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
        }
    } else {
        if (g_Ball.framesSinceHit <= 0) {
            return;
        }

        g_Minigame.minigameRelatedIndex = fielderIndex;
        g_Minigame.activeFielderSlot = minigameFielderSlot;

        if (g_Ball.framesSinceHit == 1) {
            setFielderCatchStrategy_calcFramesToGetToDropSpot(fielderIndex);
            fielderTrackingBall_initialVariableSetting(fielderIndex);
            setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_MINIGAME_WAIT_FOR_HIT);
            goto updateEachFielder;
        }
    }

    updateFielderMovementAndPosition();
    updateFielder_SpecificValuesEachFrame(fielderIndex);
    autoMovementFunctions[g_Fielders[fielderIndex].autoMovementFunctionIndex].fn(fielderIndex);
    fielderUpdateChasingRunnerValues(fielderIndex);

    if (g_Minigame.framesSincePanelHit != 0) {
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_MOVE_TO_INTENDED_LOCATION);
    }

updateEachFielder:
    fielding_updateAllFieldersPostMovement();
}

// .text:0x0002EA24 size:0x64 mapped:0x8066DAB8
void miniGameFielding(void) {
    int i;
    int fielderIndex;

    for (i = 0; i < (int) ARRAY_COUNT(g_Minigame.minigameFielderIndex); i++) {
        fielderIndex = g_Minigame.minigameFielderIndex[i];
        if ((s8) fielderIndex >= 0) {
            updateFielder_SpecificValuesEachFrame((s8) fielderIndex);
        }
    }

    minigameReadFielderInputs();
    fielding_updateFacingAndCollisions();
}

// .text:0x0002E87C size:0x1A8 mapped:0x8066D910
void toyField_placeFielders(void) {
    int i;
    InMemFielder* fielder;
    f32 outX;
    f32 outZ;
    u8 numParticipants;

    fielding_setStartingCoordinates(0, &outX, &outZ);

    g_Fielders[FIELDING_POSITION_PITCHER].pos.x = outX;
    g_Fielders[FIELDING_POSITION_PITCHER].pos.z = outZ;
    g_Fielders[FIELDING_POSITION_PITCHER].IntendedLocation.x = 0.0f;
    g_Fielders[FIELDING_POSITION_PITCHER].IntendedLocation.y = 0.0f;
    g_Fielders[FIELDING_POSITION_PITCHER].IntendedLocation.z = 0.0f;
    g_Fielders[FIELDING_POSITION_PITCHER].velocityX = 0.0f;
    g_Fielders[FIELDING_POSITION_PITCHER].velocityZ = 0.0f;
    g_Fielders[FIELDING_POSITION_PITCHER].xMovementDir = 0.0f;
    numParticipants = g_Minigame.miniGameNumberOfParticipants;

    // all four players
    if (numParticipants >= MINIGAME_PLAYER_COUNT) {
        g_Fielders[FIELDING_POSITION_SECOND_BASE].pos.x = toyFieldFielderStartCoords[1][0];
        g_Fielders[FIELDING_POSITION_SECOND_BASE].pos.z = toyFieldFielderStartCoords[1][1];
    } else if (numParticipants >= 3) {
        g_Fielders[FIELDING_POSITION_SECOND_BASE].pos.x = toyFieldFielderStartCoords[0][0];
        g_Fielders[FIELDING_POSITION_SECOND_BASE].pos.z = toyFieldFielderStartCoords[0][1];
    }

    if (numParticipants >= MINIGAME_PLAYER_COUNT) {
        g_Fielders[FIELDING_POSITION_THIRD_BASE].pos.x = toyFieldFielderStartCoords[2][0];
        g_Fielders[FIELDING_POSITION_THIRD_BASE].pos.z = toyFieldFielderStartCoords[2][1];
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        fielder->IntendedLocation.x = 0.0f;
        fielder->IntendedLocation.y = 0.0f;
        fielder->IntendedLocation.z = 0.0f;
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
        fielder->posXLastFrame = fielder->pos.x;
        fielder->posZLastFrame = fielder->pos.z;
        fielder->currentVelocity = 0.0f;
        fielder->goingToAutoLocationInd = 0;
        fielder->baseCurrentlyOn = -1;
        outX = -fielder->pos.x;
        outZ = -fielder->pos.z;
        fielder->desiredMovementDirection = ATAN2F(outZ, outX);
    }

    g_AiLogic.toyFieldCpuWanderMode[0] = 0;
    g_AiLogic.toyFieldCpuWanderPhase[0] = 0;
    g_AiLogic.toyFieldCpuWanderMode[1] = 0;
    g_AiLogic.toyFieldCpuWanderPhase[1] = 0;
    g_AiLogic.toyFieldCpuWanderMode[2] = 0;
    g_AiLogic.toyFieldCpuWanderPhase[2] = 0;
    g_AiLogic.toyFieldCpuWanderMode[3] = 0;
    g_AiLogic.toyFieldCpuWanderPhase[3] = 0;
}

// .text:0x0002E41C size:0x460 mapped:0x8066D4B0
void minigameReadFielderInputs(void) {
    int i;
    int fielderIdx;
    int slot;

    if (pauseControl.isPaused != 0) {
        return;
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
        if (g_Minigame.wallBallRotatePitchersInd != 0) {
            return;
        }
        fielderIdx = g_Minigame.playerSlots.fielderIndex[(s8) g_Minigame.minigamePlayerSelectedOrder];
        g_Fielders[fielderIdx].pos.x = g_Pitcher.pitcher.x;
        g_Fielders[fielderIdx].pos.z = g_Pitcher.pitcher.z;
        return;
    }

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        fielderIdx = g_Minigame.playerSlots.fielderIndex[i];

        if (fielderIdx > 0) {
            int characterIndex;
            s16* charHist;
            InputStruct* control;
            s16 stickAngle;
            s32 j;

            g_Minigame.minigameRelatedIndex = g_Minigame.minigameFielderIndex[i];
            g_Minigame.activeFielderSlot = i;

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD &&
                g_Minigame.playerSlots.aiControlledInd[i] != 0) {
                toyFieldCpuWanderInput();
            }

            characterIndex = g_Minigame.playerSlots.characterIndex[i];
            control = &g_Controls[characterIndex];
            charHist = characterStickAngleHistory[characterIndex];

            for (j = 19; j >= 1; j--) {
                fielderControlStick_continuousAngleHistory[j] = charHist[j - 1];
            }

            stickAngle = control->controlStickAngle;
            fielderControlStick_continuousAngleHistory[0] = stickAngle;

            if (stickAngle == -1) {
                for (j = 1; j < 20; j++) {
                    fielderControlStick_continuousAngleHistory[j] = -1;
                }
            }

            if (fielderControlStick_continuousAngleHistory[1] >= 0 &&
                fielderControlStick_continuousAngleHistory[2] != 0) {
                currentStickDirection = fielderControlStick_continuousAngleHistory[0];
            } else {
                currentStickDirection = -1;
            }

            for (j = 0; j < 20; j++) {
                charHist[j] = fielderControlStick_continuousAngleHistory[j];
            }

            g_FieldingLogic.fielderInputs = control->buttonInput;
            g_FieldingLogic.fielderInputsLatestFrame = control->newButtonInput;
            g_FieldingLogic.fielderInputsRepeat = control->repeatButtonInput;
            g_FieldingLogic.dashPtr = &g_FieldingLogic.fielderDashByPort[i];
            g_FieldingLogic.jumpDiveStruct = &g_FieldingLogic.specialActionChecks[i];
            g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;

            updateHumanFielderMovementAngle(g_Minigame.playerSlots.fielderIndex[i]);
            moveFielder_CheckForAndSetJump(g_Minigame.playerSlots.fielderIndex[i]);
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        slot = g_Minigame.minigamePlayerSelectedOrder;
        if ((s8) slot >= 0) {
            fielderIdx = g_Minigame.playerSlots.fielderIndex[(s8) slot];
            g_Fielders[fielderIdx].pos.x = g_Pitcher.pitcher.x;
            g_Fielders[fielderIdx].pos.z = g_Pitcher.pitcher.z;
        }
    } else {
        g_Fielders[FIELDING_POSITION_PITCHER].pos.x = g_Pitcher.pitcher.x;
        g_Fielders[FIELDING_POSITION_PITCHER].pos.z = g_Pitcher.pitcher.z;
    }
}

// .text:0x0002DDB4 size:0x668 mapped:0x8066CE48
void toyFieldCpuWanderInput(void) {
    VecXZ dir;
    f32 dist;
    s32 playerIndex = (u8)g_Minigame.activeFielderSlot;
    u8 fielderIndex = g_Minigame.minigameRelatedIndex;
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    InputStruct* control = &g_Controls[(u8)playerIndex];

    SATURATING_INCREMENT(g_AiLogic.toyFieldCpuWanderFrames[(u8)playerIndex]);

    if (g_AiLogic.toyFieldCpuWanderMode[playerIndex] == 0) {
        if (g_AiLogic.toyFieldCpuWanderPhase[playerIndex] == 0) {
            f32 pushDist;

            pushDist = toyFieldCpuWanderPushDist[g_Batter.characterClass];
            dist = dolsqrtf2(fielder->pos.x * fielder->pos.x + fielder->pos.z * fielder->pos.z);
            dir.x = fielder->pos.x / dist;
            dir.z = fielder->pos.z / dist;

            g_AiLogic.toyFieldCpuWanderTarget[playerIndex].x = dir.x * pushDist + fielder->pos.x;
            g_AiLogic.toyFieldCpuWanderTarget[playerIndex].z = dir.z * pushDist + fielder->pos.z;
            g_AiLogic.toyFieldCpuWanderFrames[(u8)playerIndex] = 0;
            g_AiLogic.toyFieldCpuWanderPhase[playerIndex] = 1;
        } else if (g_AiLogic.toyFieldCpuWanderPhase[playerIndex] == 2) {
            if (fielder->characterClass == CHARACTER_CLASS_SPEED ||
                fielder->characterClass == CHARACTER_CLASS_TECHNIQUE) {
                g_AiLogic.toyFieldCpuWanderMode[playerIndex] = 1;
                g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = fielder->playerAngleFromHome;
            } else {
                g_AiLogic.toyFieldCpuWanderMode[playerIndex] = 2;
            }
            g_AiLogic.toyFieldCpuWanderPhase[playerIndex] = 0;
        }
    } else if (g_AiLogic.toyFieldCpuWanderMode[playerIndex] == 1 && g_AiLogic.toyFieldCpuWanderPhase[playerIndex] == 0) {
        dir.x = fielder->pos.x * fielder->pos.x;
        dir.z = fielder->pos.z * fielder->pos.z;
        dist = dolsqrtf2(dir.x + dir.z);

        if (fielder->pos.x < -15.0f) {
            g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = fielder->playerAngleFromHome - ANGLE4K(135) + RandomInt_Game(ANGLE4K(90));
        } else if (fielder->pos.x > 15.0f) {
            g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = fielder->playerAngleFromHome + ANGLE4K(45) + RandomInt_Game(ANGLE4K(90));
        } else if (dist > 75.0f) {
            g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = RandomInt_Game(ANGLE4K(180)) + ANGLE4K(90) + fielder->playerAngleFromHome;
        } else if (dist < 50.0f) {
            g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = RandomInt_Game(ANGLE4K(180)) - ANGLE4K(90) + fielder->playerAngleFromHome;
        } else if (RandomInt_Game(2) != 0) {
            g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] += RandomInt_Game(ANGLE4K(90)) - ANGLE4K(45);
        } else {
            g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = RandomInt_Game(ANGLE4K(360));
        }

        g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex] = normalizeAngle(g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex]);
        g_AiLogic.toyFieldCpuWanderDuration[(u8)playerIndex] = RandomInt_Game_Range(toyFieldCpuWanderDurationRange[VIDEO_RATE][0], toyFieldCpuWanderDurationRange[VIDEO_RATE][1]);
        g_AiLogic.toyFieldCpuWanderFrames[(u8)playerIndex] = 0;
        g_AiLogic.toyFieldCpuWanderPhase[playerIndex] = 1;
    }

    if (g_AiLogic.toyFieldCpuWanderPhase[playerIndex] == 1) {
        if (g_AiLogic.toyFieldCpuWanderMode[playerIndex] == 1) {
            control->controlStickAngle = g_AiLogic.toyFieldCpuWanderAngle[(u8)playerIndex];
            if (g_AiLogic.toyFieldCpuWanderFrames[(u8)playerIndex] >= g_AiLogic.toyFieldCpuWanderDuration[(u8)playerIndex]) {
                g_AiLogic.toyFieldCpuWanderPhase[playerIndex] = 0;
            }
        } else {
            f32 diffZ = g_AiLogic.toyFieldCpuWanderTarget[playerIndex].z - fielder->pos.z;
            f32 diffX = g_AiLogic.toyFieldCpuWanderTarget[playerIndex].x - fielder->pos.x;
            f32 dist = dolsqrtf2(diffX * diffX + diffZ * diffZ);

            if (dist < 0.5f) {
                g_AiLogic.toyFieldCpuWanderPhase[playerIndex] = 2;
            } else {
                control->controlStickAngle = calculateAngleFromCoordinates(diffX, diffZ);
            }
        }
    }
}

// .text:0x0002DCF4 size:0xC0 mapped:0x8066CD88
void autoMovement26_minigameWaitForHit(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_Ball.framesSinceHit > 0 && g_Ball.framesSinceHit >= fielder->lockoutDuration &&
        updateFielderPositionAndVelocityForSpecialActions(fielderIndex) == 0) {
        fielderTrackingBall_initialVariableSetting(fielderIndex);
        setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_MINIGAME_CHASE_BALL);
    }
}

// .text:0x0002DAC4 size:0x230 mapped:0x8066CB58
void autoMovement27_minigameChaseBall(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->animatingActionInd == 0) {
        moveFielderTowardsIntendedLocation_initPhase(fielderIndex);
    }

    if (g_Minigame.framesSincePanelHit != 0 && fielderIndex != FIELDING_POSITION_NONE) {
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_MOVE_TO_INTENDED_LOCATION);
    }
}

// .text:0x0002D92C size:0x198 mapped:0x8066C9C0
void autoMovement28_moveToIntendedLocation(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->catchAnimLockInd == 0) {
        moveFielderTowardsIntendedLocation(fielderIndex);
    }
}

// .text:0x0002D768 size:0x1C4 mapped:0x8066C7FC
void moveFielderTowardsIntendedLocation_initPhase(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->minigameChaseTarget == MINIGAME_CHASE_TARGET_NONE) {
        if (fielder->nonCatchFlyBallStratInd == 0) {
            fielder->minigameChaseTarget = MINIGAME_CHASE_TARGET_LANDING_SPOT;
        } else {
            fielder->minigameChaseTarget = MINIGAME_CHASE_TARGET_BEST_FUTURE_FRAME;
        }
    }

    fielder->fielderVeloAdjustmentCode = FIELDER_VELO_ADJUST_JOG;
    moveFielderTowardsIntendedLocation(fielderIndex);
}

// .text:0x0002D47C size:0x2EC mapped:0x8066C510
void updateFielderPositionBasedOnBallState(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    BOOL useCurrentPos;
    int frame;
    int bestIdx;
    f32 best;
    f32 dx;
    f32 dz;
    f32 sqx;
    f32 sqz;
    f32 dist;
    int i;

    useCurrentPos = FALSE;
    if (g_Minigame.TF_ballDespawnedInd || g_Ball.fielderWBallIndex >= 0 || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        useCurrentPos = TRUE;
    }

    if (g_Minigame.toyField_coinsRemaining && useCurrentPos) {
        fielder->minigameChaseTarget = MINIGAME_CHASE_TARGET_COIN;
    } else {
        if (useCurrentPos) {
            fielder->IntendedLocation.x = fielder->pos.x;
            fielder->IntendedLocation.z = fielder->pos.z;
            return;
        }

        if (g_Ball.hitWallInd != 0) {
            fielder->minigameChaseTarget = MINIGAME_CHASE_TARGET_BALL;
        }
    }

    if (fielder->minigameChaseTarget == MINIGAME_CHASE_TARGET_LANDING_SPOT) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
            fielder->minigameChaseTarget = MINIGAME_CHASE_TARGET_BALL;
        } else {
            fielder->IntendedLocation.x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            fielder->IntendedLocation.z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        }
    }

    if (fielder->minigameChaseTarget == MINIGAME_CHASE_TARGET_BALL) {
        fielder->IntendedLocation.x = g_Ball.ballPosition.x;
        fielder->IntendedLocation.z = g_Ball.ballPosition.z;
    }

    if (fielder->minigameChaseTarget == MINIGAME_CHASE_TARGET_BEST_FUTURE_FRAME) {
        frame = determineBestFrameForFielder(fielderIndex);
        fielder->IntendedLocation.x = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
        fielder->IntendedLocation.z = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
    }

    if (fielder->minigameChaseTarget == MINIGAME_CHASE_TARGET_COIN) {
        bestIdx = -1;
        best = 999.9f;
        for (i = 0; i < (int) ARRAY_COUNT(g_Minigame.coinPos); i++) {
            if (g_Minigame.coinState[i]) {
                dx = fielder->pos.x - g_Minigame.coinPos[i].x;
                dz = fielder->pos.z - g_Minigame.coinPos[i].z;
                sqx = dx * dx;
                sqz = dz * dz;
                dist = dolsqrtf2(sqx + sqz);
                if (dist < best) {
                    bestIdx = i;
                    best = dist;
                }
            }
        }
        if (bestIdx >= 0) {
            fielder->IntendedLocation.x = g_Minigame.coinPos[bestIdx].x;
            fielder->IntendedLocation.z = g_Minigame.coinPos[bestIdx].z;
        }
    }
}

// .text:0x0002D308 size:0x174 mapped:0x8066C39C
void setFielderMovementAngleTowardsIntendedLocation(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 diffZ;
    f32 diffX;
    f32 dist;

    fielder->movementAngle = -1;

    diffZ = fielder->IntendedLocation.z - fielder->pos.z;
    diffX = fielder->IntendedLocation.x - fielder->pos.x;
    dist = dolsqrtf2(diffX * diffX + diffZ * diffZ);

    if (dist < 0.5f) {
        fielder->distanceFromAutoLocation = dist;
        fielder->_0209 = 0;
    } else {
        fielder->movementAngle = calculateAngleFromCoordinates(diffX, diffZ);
        fielder->_0209 = 0;
    }
}

// .text:0x0002D080 size:0x288 mapped:0x8066C114
int determineBestFrameForFielder(int fielderIndex) {
    int lastFramesNeeded = 9999;
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 bestHeight = 99.0f;
    int framesNeeded;
    int frame;
    int bestFrame = 0;
    BOOL found = FALSE;
    int reactionFrames = fielderReactionFrameOffsets[EU_VALUE(VIDEO_RATE, 1)];

    for (frame = 0; frame < 360; ) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 4.5f) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 20.0f) {
                frame += 10;
            } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > 10.0f) {
                frame += 5;
            } else {
                frame += 2;
            }
            continue;
        }

        framesNeeded = fRunningTimeToDestination(fielderIndex, g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                                 g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z);

        if (framesNeeded < frame - reactionFrames) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y < fielder->hitbox[3]) {
                break;
            }

            if (found && bestHeight < g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y) {
                frame = bestFrame;
                break;
            } else {
                bestHeight = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y;
                bestFrame = frame;
                found = TRUE;
            }
        } else if (found) {
            frame = bestFrame;
            break;
        }

        if (framesNeeded <= lastFramesNeeded || found) {
            lastFramesNeeded = framesNeeded;
            frame += 3;
        } else {
            break;
        }
    }

    if (frame >= 360) {
        frame = 359;
    }
    return frame;
}

// .text:0x0002CEF4 size:0x18C mapped:0x8066BF88
void moveFielderTowardsIntendedLocation(int fielderIndex) {
    updateFielderPositionBasedOnBallState(fielderIndex);
    setFielderMovementAngleTowardsIntendedLocation(fielderIndex);
    moveFielder_CheckForAndSetJump(fielderIndex);
}

// .text:0x0002CBE0 size:0x314 mapped:0x8066BC74
BOOL minigameDashUpdateFieldingVals(int minigameFielderSlot) {
    InMemFielder* fielder;
    int i;
    int fielderIndex;

    fielderIndex = g_Minigame.playerSlots.fielderIndex[minigameFielderSlot];
    fielder = &g_Fielders[fielderIndex];
    g_Minigame.activeFielderSlot = minigameFielderSlot;
    g_Minigame.minigameRelatedIndex = fielderIndex;

    updateFielder_SpecificValuesEachFrame(fielderIndex);

    if (g_Minigame.toyField_framesSinceTurnEndText == 1 && fielder->distanceFromHomePlate > 25.0f) {
        g_Minigame.toyField_turnPlayerRunsHomeInd = 1;
    }

    if (updateFielderPositionAndVelocityForSpecialActions(fielderIndex) != 0) {
        if (g_Minigame.toyField_turnPlayerRunsHomeInd == 0) {
            return 0;
        }
    } else {
        if (g_Minigame.toyField_turnPlayerRunsHomeInd == 0) {
            return 0;
        }

        fielder->movementAngle = normalizeAngle(fielder->playerAngleFromHome + ANGLE4K(180));
        fielder->desiredMovementDirection = shortAngleToRad_Capped(fielder->movementAngle);
        moveFielder_CheckForAndSetJump(fielderIndex);
    }

    fielderUpdateChasingRunnerValues(fielderIndex);

    fielding_updateAllFieldersPostMovement();

    return 1;
}

/* ============================================================================
 * Catching
 * Catch checks for fly balls, running catches, thrown balls and empty-base throws; wall actions
 * and dives.
 * ============================================================================ */

// .text:0x0002C698 size:0x548 mapped:0x8066B72C
void checkForCatchBallAction(int fielderIndex) {
    extern f32 knockbackFrameMultiplier[5];
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int idx = fielderIndex;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PIRANHA_PANIC ||
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_STAR_DASH) {
        return;
    }

    if (g_d_GameSettings.minigamesEnabled) {
        idx = minigameFielderAnimationIndex(fielderIndex);
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_Minigame.TF_ballDespawnedInd != 0) {
        return;
    }

    if (g_GameLogic.secondaryGameMode <= SECONDARY_GAME_MODE_TOY_FIELD ||
#if VERSION >= VERSION_JP // the demos make no check for fielding practice
        (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
         g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING) ||
#endif
        g_GameLogic.freeFieldingPracticeInd != 0) {
        if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
            return;
        }
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && fielderIndex >= FIELDING_POSITION_CATCHER) {
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING) {
            return;
        }
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING) {
            return;
        }
        if (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING || g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_PITCHING) {
            return;
        }
    }

    if (g_Ball.catchAnimationTotalFrames != 0) {
        return;
    }
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        return;
    }
    if (g_Ball.framesSinceHit < 0x14 && fielderIndex == FIELDING_POSITION_CATCHER) {
        return;
    }

    if (fielder->hitKnockbackCountdown != 0) {
        return;
    }
    if (fielder->stunFramesOnFireBall != 0) {
        return;
    }
    if (fielder->onFire != 0) {
        return;
    }
    if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE) {
        return;
    }
    if (fielderIndex == FIELDING_POSITION_PITCHER && fielder->lockoutDuration + 5 > g_Ball.framesSinceHit) {
        return;
    }

    if (g_Ball.groundRuleDoubleInd != 0) {
        return;
    }
    if (g_Ball.ballState == BALL_STATE_HELD) {
        return;
    }
    if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
        return;
    }

    {
        s16 framesAfterThrow = g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames;
        if (framesAfterThrow != 0 &&
            (framesAfterThrow < 30 || (fielder->fielderReadiness == 0 && framesAfterThrow < 20))) {
            return;
        }
    }

    if (fielder->animatingActionInd != 0) {
        return;
    }
    if (fielder->catchAnimKind != CATCH_ANIM_KIND_NONE) {
        return;
    }
    if (fielder->bodyCheckResult != BODY_CHECK_RESULT_NONE && fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
        return;
    }

    if (g_Ball.pauseBallMovementWhenInPlant != 0) {
        return;
    }
    if ((g_Ball.collisionCode & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_PIT_WALL ||
        (g_Ball.collisionCode & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_PIT) {
        return;
    }

    fielder->bobble = 0;
    if (g_Ball.ballState == BALL_STATE_THROWN) {
        if (catchThrownBallFun(fielderIndex) != 0) {
            return;
        }
        ballThrownToEmptyBaseCatchAttempt(fielderIndex);
        return;
    } else if (fielder->isJump) {
        attemptJumpingCatch(fielderIndex);
        return;
    } else if (fielder->clamberStatus != CLAMBER_STATUS_NONE) {
        clamberCheckCatch(fielderIndex);
        return;
    } else if (checkIfCatchOccurs(fielderIndex) || checkIfRunningCatchOccurs(fielderIndex)) {
        // fall through to shared post-catch handling below
    } else if (g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake != FIELDER_ACTION_NONE) {
        if (checkForAndSetFielderWallActionsOrDives(fielderIndex) != 0) {
            g_FieldingLogic.jumpDiveStruct->aiFieldingDashIndicator = 0;
        } else {
            return;
        }
    } else {
        evaluateFlyBallCatch(fielderIndex);
        return;
    }

    if (fielder->suctionCatchInd == 0 &&
        !checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_MAGICAL_CATCH)) {
        calculateBobble(fielderIndex);
    }

    if (fielder->bobble == 1) {
        if (fielder->action != FIELDER_ACTION_NONE) {
            fielder->hitKnockbackCountdown = 0;
        } else {
            fielder->hitKnockbackCountdown =
                (int)(g_Ball.ballEnergy * ballEnergyKnockbackBobbleFactors[VIDEO_RATE][3] * knockbackFrameMultiplier[fielder->Weight]);
            if (fielder->hitKnockbackCountdown < 3) {
                fielder->hitKnockbackCountdown = 3;
            }
#if VERSION >= VERSION_JP // in the demos the knockback starts during the catch animation
            fielder->hitKnockbackCountdown += fielder->catchAnimationFramesCountDown;
#endif
        }
    } else {
        fielder->hitKnockbackCountdown = 0;
    }

    if (fielder->bobble > 1) {
        return;
    }
    if (!checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_MAGICAL_CATCH)) {
        return;
    }
    starSparks_startForFieldingAbility(hugeAnimStruct.objects[idx], FIELDING_ABILITY_MAGICAL_CATCH);
    playSoundEffect(SFX_FIELDING_ABILITY);
}

// .text:0x0002C2F0 size:0x3A8 mapped:0x8066B384
void evaluateFlyBallCatch(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 catchHeightThreshold;
    int frame;
    int futureIndex;

    if (fielderIndex == g_FieldingLogic.dashPtr->dashingFielderIndex) {
        return;
    }

    if (g_Ball.warioWaluGarlicIsActive != 0) {
        return;
    }

    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        return;
    }

    catchHeightThreshold = 0.5f * fielder->hitbox[3];

    for (frame = 0; frame < 0x14; frame++) {
        futureIndex = g_Ball.framesUntilBallHitsGround - frame;
        if (catchHeightThreshold < g_Ball.physicsSubstruct.futureCoordsAndDist[futureIndex].pos.y) {
            frame--;
            break;
        }
    }

    if (frame < 0x14) {
        fielder->distToWhereFlyBallWillBeAtHalfFielderHeight =
            dolsqrtf2(SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[futureIndex].pos.x - fielder->pos.x) +
                      SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[futureIndex].pos.z - fielder->pos.z));

        if (fielder->distToWhereFlyBallWillBeAtHalfFielderHeight < 5.0f) {
            if (fielder->always0 == 0 && g_Ball.framesUntilBallHitsGround < 45) {
                if (g_Ball.framesUntilBallHitsGround > 30) {
#if VERSION >= VERSION_US
                    if (fielder->closingInOnCatchingFlyBall_stored != 0) {
                        if (fielder->distToWhereFlyBallWillBeAtHalfFielderHeight < 4.0f) {
                            fielder->closingInOnCatchingFlyBall = 1;
                        }
                    } else
#endif
                    if (fielder->distToWhereFlyBallWillBeAtHalfFielderHeight < 3.0f) {
                        fielder->closingInOnCatchingFlyBall = 1;
                    }
                }
            } else {
                fielder->closingInOnCatchingFlyBall = 1;
            }

            if (fielder->distToWhereFlyBallWillBeAtHalfFielderHeight < fielder->hitbox[0]) {
                g_FieldingLogic.fielderAtLandingSpotInd = 1;
            }
        }
    }
}

// .text:0x0002C238 size:0xB8 mapped:0x8066B2CC
void initCatchAnimationState(int fielderIndex, int catchAnimation, int framesCountDown, int autoCatchOnlyInd, int fastBattedBallInd) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    fielder->catchAnimationFramesCountDown = framesCountDown;
    fielder->catchAnimationFramesCountUp = 0;
    fielder->catchAnimation = catchAnimation;
    fielder->catchVerticalZone = 0;
    fielder->catchCentreRightLeftOfBody = 0;
    fielder->catchFastBattedBallInd = fastBattedBallInd;
    fielder->autoCatch0_noCatchAnimationOnly1 = autoCatchOnlyInd;
    fielder->action = FIELDER_ACTION_NONE;
    fielder->wallJumpFramesTillTopOfWallContact = 0;
    fielder->wallActionFrameCounter = 0;
    fielder->wallJumpStatus = WALL_JUMP_STATUS_NONE;
    fielder->wallActionCountDown = 0;
    fielder->caughtBallInAir = 0;
    fielder->runningCatchInd = 0;

    if (catchAnimation == CATCH_ANIMATION_RUNNING) {
        fielder->runningCatchInd = 1;
    }

    if (framesCountDown < g_Ball.framesUntilBallHitsGround) {
        fielder->caughtBallInAir = 1;
    }

    switch (catchAnimation) {
        case CATCH_ANIMATION_DIVE:
            fielder->action = FIELDER_ACTION_DIVE;
            break;
        case CATCH_ANIMATION_WALL_JUMP:
            fielder->action = FIELDER_ACTION_WALL_JUMP;
            break;
    }

    g_Ball.catchAnimationTotalFrames = 0;
}

typedef struct {
    VecXYZ start;
    VecXYZ lineEnd;
    VecXYZ point;
    VecXYZ closest;
} BallIntercept;

static inline f32 ballInterceptDistanceAtFrame(InMemFielder* fielder, int frame) {
    BallIntercept intercept;

    intercept.start.x = fielder->pos.x;
    intercept.start.y = fielder->pos.y;
    intercept.start.z = fielder->pos.z;
    intercept.lineEnd.x = 0.0f;
    intercept.lineEnd.y = 0.0f;
    intercept.lineEnd.z = 0.0f;
    intercept.point.x = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x;
    intercept.point.z = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z;
    intercept.point.y = 0.0f;
    return calculateBallInterceptDistance(&intercept.start, &intercept.lineEnd, &intercept.point, &intercept.closest);
}

// .text:0x0002BB04 size:0x734 mapped:0x8066AB98
int checkIfCatchOccurs(int fielderIndex) {
    // Kept gotos: a break needs a second test of i after each loop.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dirX = fielder->velocityXPrev;
    f32 dirZ = fielder->velocityZPrev;
    int canAttempt = 1;
    int isRunningApproach = 0;
    f32 speed = dolsqrtf2(dirX * dirX + dirZ * dirZ);
    int i;
    f32 interceptDist;
    f32 xDist, zDist;
    int angleDiff;

    if (speed) {
        dirX = 0.1f * (dirX / speed);
        dirZ = 0.1f * (dirZ / speed);
    }

    if (g_Ball.ballState == BALL_STATE_LOOSE || g_Ball.hitWallInd != 0 || fielderIndex == FIELDING_POSITION_CATCHER) {
        canAttempt = 0;
    }

    if (g_Ball.framesOnGroundUntilPickedUp != 0) {
        if (g_Ball.hitTrajectory == HIT_TRAJECTORY_FLY) {
            if (g_Ball.ballVelocity < 0.1f) {
                canAttempt = 0;
            }
        } else {
            if (g_Ball.ballVelocity < 0.05f) {
                canAttempt = 0;
            }
        }
    }

    if (canAttempt) {
        for (i = 1; i < specialFielderActionConstants[VIDEO_RATE].standardCatchSearchFrames; i++) {
            f32 dx, dz;
            f32 dist;

            if (!(g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y < fielder->hitbox[3])) {
                continue;
            }

            dx = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x - ((f32)i * dirX + fielder->pos.x);
            dz = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z - ((f32)i * dirZ + fielder->pos.z);
            dist = dolsqrtf2(dx * dx + dz * dz);

            if (!(dist < fielder->hitbox[0])) {
                continue;
            }

            {
                int travelAngle = normalizeAngle(g_Ball.ballTravelAngle + ANGLE4K(180));
                int coordAngle = calculateAngleFromCoordinates(dx, dz);
                angleDiff = angleDifferenceNormalized(travelAngle, coordAngle);
            }
            isRunningApproach = 1;
            if (angleDiff > ANGLE4K(90)) {
                continue;
            }
            if (angleDiff >= -ANGLE4K(90)) {
                goto found;
            }
        }
    } else {
        for (i = 1; i < specialFielderActionConstants[VIDEO_RATE].standardCatchSearchFrames; i++) {
            f32 dx, dz;
            f32 dist;

            if (!(g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y < fielder->hitbox[3])) {
                continue;
            }

            dx = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x - ((f32)i * dirX + fielder->pos.x);
            dz = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z - ((f32)i * dirZ + fielder->pos.z);
            dist = dolsqrtf2(dx * dx + dz * dz);

            if (dist < fielder->hitbox[1]) {
                goto found;
            }
        }
    }
    return 0;

found:

    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_STANDARD, i, FALSE, canAttempt);

    if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y < fielder->hitbox[5]) {
        fielder->catchVerticalZone = 0;
    } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y < fielder->hitbox[4]) {
        fielder->catchVerticalZone = 1;
    } else {
        fielder->catchVerticalZone = 2;
    }

    if (canAttempt && isRunningApproach) {
        interceptDist = ballInterceptDistanceAtFrame(fielder, i);

        if (interceptDist > fielder->hitbox[2]) {
            if (angleDiff > 0) {
                fielder->catchCentreRightLeftOfBody = 2;
            } else if (angleDiff <= 0) {
                fielder->catchCentreRightLeftOfBody = 1;
            }
        }
    }

    xDist = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x - g_Ball.ballPosition.x;
    zDist = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z - g_Ball.ballPosition.z;
    if (xDist == 0.0f && zDist == 0.0f) {
        fielder->xDistToCatch = g_Ball.ballPosition.x;
        fielder->zDistToCatch = g_Ball.ballPosition.z;
    } else {
        fielder->xDistToCatch = xDist;
        fielder->zDistToCatch = zDist;
    }

    return 1;
}

// .text:0x0002B694 size:0x470 mapped:0x8066A728
int checkIfRunningCatchOccurs(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 speed;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 overshootDistance;
    f32 ratio;
    int angleToBall;
    s16 angleDiff;
    int framesNeeded;
    int i;

    if (fielder->currentVelocity == 0.0f || fielder->runningAngle < 0) {
        return 0;
    }
    if (g_Ball.hitWallInd != 0) {
        return 0;
    }
    if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0) {
        return 0;
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
        if (getDifferenceInAngle(fielder->playerAngleFromHome, fielder->runningAngle) > 0x500) {
            return 0;
        }
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        if (getDifferenceInAngle(fielder->playerAngleFromHome, fielder->runningAngle) > 0x500 &&
            1.0f + fielder->distanceFromHomePlate < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome) {
            return 0;
        }
    }

    speed = fielder->joggingSpeed;
    if (fielderIndex == g_FieldingLogic.dashPtr->dashingFielderIndex) {
        speed *= g_FieldingLogic.dashPtr->sprintSpeedMultiplier;
    }

    for (i = specialFielderActionConstants[VIDEO_RATE].runningCatchMinFrame; i <= specialFielderActionConstants[VIDEO_RATE].runningCatchMaxFrame; i++) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y > fielder->hitbox[4]) {
            continue;
        }

        dx = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x - fielder->pos.x;
        dz = g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z - fielder->pos.z;

        angleToBall = calculateAngleFromCoordinates(dx, dz);
        angleDiff = getDifferenceInAngle(angleToBall, fielder->runningAngle);
        if (angleDiff > specialFielderActionConstants[VIDEO_RATE].runningCatchMaxAngleDiff) {
            continue;
        }

        dist = dolsqrtf2(dx * dx + dz * dz);

        overshootDistance = dist - runningCatch_CatchThrowDistances[fielder->Weight];
        framesNeeded = (int)(overshootDistance / (speed * fielderActionConstants[VIDEO_RATE][30]));

        if (framesNeeded + 1 > i) {
            continue;
        }
        if (overshootDistance < fielder->hitbox[0]) {
            continue;
        }
        if (isCoordinateUncatchableTerrain(
                g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x,
                g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z) != 0) {
            continue;
        }

        initCatchAnimationState(fielderIndex, CATCH_ANIMATION_RUNNING, i, FALSE, FALSE);

        ratio = overshootDistance / dist;
        fielder->actionStartingCoordinate.x = dx * ratio + fielder->pos.x;
        fielder->actionStartingCoordinate.z = dz * ratio + fielder->pos.z;
        setFielderActionAngleType(fielderIndex);

        return 1;
    }

    return 0;
}

// .text:0x0002B5C0 size:0xD4 mapped:0x8066A654
void setFielderActionAngleType(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int angleToBall;
    int angleToActionStart;
    s16 angleDiff;

    fielder->actionAngleType = ACTION_ANGLE_TYPE_AHEAD;

    angleToBall = calculateAngleFromCoordinates(
        g_Ball.ballPosition.x - fielder->pos.x,
        g_Ball.ballPosition.z - fielder->pos.z);
    angleToActionStart = calculateAngleFromCoordinates(
        fielder->actionStartingCoordinate.x - fielder->pos.x,
        fielder->actionStartingCoordinate.z - fielder->pos.z);
    angleDiff = angleDifferenceNormalized(angleToBall, angleToActionStart);

    if (angleDiff < -0x500 || angleDiff > 0x500) {
        fielder->actionAngleType = ACTION_ANGLE_TYPE_BACKWARD;
    } else if (angleDiff < -ANGLE4K(45)) {
        fielder->actionAngleType = ACTION_ANGLE_TYPE_SIDE_NEG;
    } else if (angleDiff > ANGLE4K(45)) {
        fielder->actionAngleType = ACTION_ANGLE_TYPE_SIDE_POS;
    }
}

// .text:0x0002AD68 size:0x858 mapped:0x80669DFC
int catchThrownBallFun(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 heightThreshold = 1.2f * fielder->hitbox[3];
    int framesUntilThrowReachesDest = g_Ball.framesUntilThrowReachesDest;
    int idx;
    int remaining;

    if (g_FieldingLogic.locationThrownTo < 0) {
        return 0;
    }
    if (g_Ball.framesSinceThrowStarted <= 3) {
        return 0;
    }
    if (fielder->unused_thrownCatchLockoutFrames != 0) {
        return 0;
    }
    if (fielder->catchAnimation == CATCH_ANIMATION_THROWN_BALL) {
        return 0;
    }

    if (g_FieldingLogic.fielderAutoMovementCode[fielderIndex] == FIELDER_MOVEMENT_CODE_INTERCEPT_THROW) {
        if (g_FieldingLogic.throwInterceptionTriggered == 0) {
            return 0;
        }
        if (fielder->distanceFromAutoLocation > fielder->hitbox[0]) {
            return 0;
        }

        for (idx = specialFielderActionConstants[VIDEO_RATE].thrownCatchSearchMinFrame; idx <= specialFielderActionConstants[VIDEO_RATE].thrownCatchSearchMaxFrame; idx++) {
            f32 dx, dz, dxSq, dzSq;

            if (g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.y > fielder->hitbox[3]) {
                continue;
            }
            dx = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.x - fielder->pos.x;
            dz = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.z - fielder->pos.z;
            dxSq = dx * dx;
            dzSq = dz * dz;
            if (dolsqrtf2(dxSq + dzSq) < fielder->hitbox[0]) {
                break;
            }
        }
        if (idx > specialFielderActionConstants[VIDEO_RATE].thrownCatchSearchMaxFrame) {
            return 0;
        }
    } else {
        if (fielderIndex != g_Ball.fielderBeingThrownTo) {
            return 0;
        }

        if (g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
            if (ballDistCalculator(base_MoundCoordinates[g_FieldingLogic.locationThrownTo].x,
                                   base_MoundCoordinates[g_FieldingLogic.locationThrownTo].z) < fielder->hitbox[0]) {
                idx = framesUntilThrowReachesDest - 1;
                if (idx <= 2) {
                    return 0;
                }
                if (idx > specialFielderActionConstants[VIDEO_RATE].thrownCatchMaxFrame) {
                    return 0;
                }
                if (fielder->baseCurrentlyOn != g_FieldingLogic.locationThrownTo &&
                    idx > specialFielderActionConstants[VIDEO_RATE].thrownCatchMaxFrameOffBase) {
                    return 0;
                }

                for (remaining = 10; remaining > 0; remaining--, idx--) {
                    f32 dx, dz, dxSq, dzSq;

                    if (g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.y > heightThreshold) {
                        idx++;
                        break;
                    }
                    dx = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.x - fielder->pos.x;
                    dz = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.z - fielder->pos.z;
                    dxSq = dx * dx;
                    dzSq = dz * dz;
                    if (dolsqrtf2(dxSq + dzSq) > runningCatch_CatchThrowDistances[fielder->Weight]) {
                        idx++;
                        break;
                    }
                }
            } else {
                if (g_Ball.framesSinceThrowStarted <= 20) {
                    return 0;
                }
                if (!checkCatchOrMoveToThrownBall(fielderIndex, framesUntilThrowReachesDest - 2)) {
                    goto noCatch;
                }
                return 1;
            }
        } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_MOUND_CUTOFF || g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
            for (idx = specialFielderActionConstants[VIDEO_RATE].thrownCatchSearchMinFrame; idx <= specialFielderActionConstants[VIDEO_RATE].thrownCatchSearchMaxFrame; idx++) {
                f32 dx, dz, dxSq, dzSq;

                if (g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.y > fielder->hitbox[3]) {
                    continue;
                }
                dx = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.x - fielder->pos.x;
                dz = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.z - fielder->pos.z;
                dxSq = dx * dx;
                dzSq = dz * dz;
                if (dolsqrtf2(dxSq + dzSq) < fielder->hitbox[0]) {
                    break;
                }
            }
            if (idx > specialFielderActionConstants[VIDEO_RATE].thrownCatchSearchMaxFrame) {
                return 0;
            }
        } else {
        noCatch: // goto: returning 0 up there turns "return 1" into a computed value
            return 0;
        }
    }

    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_THROWN_BALL, idx, FALSE, TRUE);

    if (g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.y < fielder->hitbox[5]) {
        fielder->catchVerticalZone = 0;
    } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.y < fielder->hitbox[4]) {
        fielder->catchVerticalZone = 1;
    } else {
        fielder->catchVerticalZone = 2;
    }

    {
        if (ballInterceptDistanceAtFrame(fielder, idx) > fielder->hitbox[2]) {
            f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.x - fielder->pos.x;
            f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.z - fielder->pos.z;
            int travelAngle = normalizeAngle(g_Ball.ballTravelAngle + ANGLE4K(180));
            int coordAngle = calculateAngleFromCoordinates(dx, dz);
            int angleDiff = angleDifferenceNormalized(travelAngle, coordAngle);

            if (angleDiff > 0) {
                fielder->catchCentreRightLeftOfBody = 2;
            } else if (angleDiff <= 0) {
                fielder->catchCentreRightLeftOfBody = 1;
            }
        }
    }

    fielder->xDistToCatch = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.x - g_Ball.ballPosition.x;
    fielder->zDistToCatch = g_Ball.physicsSubstruct.futureCoordsAndDist[idx].pos.z - g_Ball.ballPosition.z;

    return 1;
}

// .text:0x0002ACD8 size:0x90 mapped:0x80669D6C
int checkCatchOrMoveToThrownBall(int fielderIndex, int index) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (index < 1) {
        return 0;
    }

    if (checkIfCatchOccurs(fielderIndex) != 0) {
        return 1;
    }

    fielder->IntendedLocation.x = g_Ball.physicsSubstruct.futureCoordsAndDist[index].pos.x;
    fielder->IntendedLocation.z = g_Ball.physicsSubstruct.futureCoordsAndDist[index].pos.z;
    fielder->needToMoveToCatchThrownBall = 1;
    return 0;
}

// .text:0x0002A69C size:0x63C mapped:0x80669730
int ballThrownToEmptyBaseCatchAttempt(int fielderIndex) {

    InMemFielder* fielder = &g_Fielders[fielderIndex];
    s16 locationThrownTo = g_FieldingLogic.locationThrownTo;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 remainingDist;
    f32 travelDist;
    f32 velX, velZ;

    if (g_FieldingLogic.locationThrownTo < 0 || g_FieldingLogic.locationThrownTo > COVER_LOCATION_THIRD) {
        return 0;
    }

    if (fielderIndex != g_Ball.fielderBeingThrownTo) {
        return 0;
    }

    if (g_Ball.framesSinceThrowStarted <= 3) {
        return 0;
    }

    if (fielder->unused_thrownCatchLockoutFrames != 0) {
        return 0;
    }

    if (fielder->catchAnimation == CATCH_ANIMATION_THROWN_BALL) {
        return 0;
    }

    if (ballDistCalculator(base_MoundCoordinates[locationThrownTo].x, base_MoundCoordinates[locationThrownTo].z) <
        fielder->hitbox[0]) {
        if (fielder->baseCurrentlyOn == locationThrownTo) {
            return 0;
        }

        if (g_Ball.framesUntilThrowReachesDest > specialFielderActionConstants[VIDEO_RATE].emptyBaseCatchMaxFrames) {
            return 0;
        }

        if (g_Ball.framesUntilThrowReachesDest < specialFielderActionConstants[VIDEO_RATE].emptyBaseCatchMinFrames) {
            return 0;
        }

        remainingDist =
            fielder->distanceToBases[locationThrownTo] -
            modWeightBasedFactors[fielder->ModifiedWeightForMag].baseCoveringRangeModifier;
        travelDist = 1.2f * fielder->joggingSpeed * (f32)g_Ball.framesUntilThrowReachesDest;

        if (remainingDist - travelDist > 3.0f) {
            return 0;
        }

        if (remainingDist < travelDist) {
            initCatchAnimationState(fielderIndex, CATCH_ANIMATION_THROW_TO_EMPTY_BASE, g_Ball.framesUntilThrowReachesDest, FALSE, FALSE);
            fielder->actionEndingCoordinateX = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilThrowReachesDest].pos.x;
            fielder->diveEndingCoordinateY = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilThrowReachesDest].pos.y;
            fielder->actionEndingCoordinateZ = g_Ball.physicsSubstruct.futureCoordsAndDist[g_Ball.framesUntilThrowReachesDest].pos.z;

            dx = fielder->actionEndingCoordinateX - fielder->pos.x;
            dz = fielder->actionEndingCoordinateZ - fielder->pos.z;
            dist = dolsqrtf2(dx * dx + dz * dz);

            remainingDist = dist - modWeightBasedFactors[fielder->ModifiedWeightForMag].baseCoveringRangeModifier;

            if (remainingDist / (f32)g_Ball.framesUntilThrowReachesDest < 0.07f) {
                fielder->actionStartingCoordinate.x = fielder->actionEndingCoordinateX;
                fielder->actionStartingCoordinate.z = fielder->actionEndingCoordinateZ;
            } else {
                f32 ratio = remainingDist / dist;
                fielder->actionStartingCoordinate.x = fielder->pos.x + dx * ratio;
                fielder->actionStartingCoordinate.z = fielder->pos.z + dz * ratio;
            }
        } else {
            f32 jogZ;
            f32 jogX;

            initCatchAnimationState(fielderIndex, CATCH_ANIMATION_THROW_TO_EMPTY_BASE, g_Ball.framesUntilThrowReachesDest, TRUE, FALSE);

            dx = base_MoundCoordinates[locationThrownTo].x - fielder->pos.x;
            dz = base_MoundCoordinates[locationThrownTo].z - fielder->pos.z;
            dist = dolsqrtf2(dx * dx + dz * dz);

            velZ = fielder->joggingSpeed;
            jogX = velZ * (dx / dist);
            jogZ = velZ * (dz / dist);
            velX = 1.1f * jogX;
            velZ = 1.1f * jogZ;
            fielder->actionStartingCoordinate.x = velX * (f32)g_Ball.framesUntilThrowReachesDest + fielder->pos.x;
            fielder->actionStartingCoordinate.z = velZ * (f32)g_Ball.framesUntilThrowReachesDest + fielder->pos.z;
        }

        setFielderActionAngleType(fielderIndex);

        return 1;
    }
    return 0;
}

// .text:0x0002A288 size:0x414 mapped:0x8066931C
int checkForAndSetFielderWallActionsOrDives(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int idx = fielderIndex;

    if (g_d_GameSettings.minigamesEnabled) {
        idx = minigameFielderAnimationIndex(fielderIndex);
    } else if (fielderIndex != g_FieldingLogic.selectedFielder) {
        return 0;
    }

    if (fielder->AI_Ind != 0 && g_FieldingLogic.jumpDiveStruct->aiFieldingDashIndicator == 0) {
        return 0;
    }

#if VERSION >= VERSION_US
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
        return 0;
    }

#endif
    if (g_Ball.framesSinceHit >= fielder->lockoutDuration + 5) {
    if (fielder->AI_Ind == 0) {
        if (fielder->wallActionAbility == WALL_ACTION_ABILITY_JUMP) {
            if (wallJumpInitialization(fielderIndex) != 0) {
                g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
                starSparks_startForFieldingAbility(hugeAnimStruct.objects[idx], FIELDING_ABILITY_WALL_JUMP);
                return 1;
            }
        } else if (fielder->wallActionAbility == WALL_ACTION_ABILITY_SPLAT) {
            if (wallSplatInitialization(fielderIndex) != 0) {
                g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
                return 1;
            }
        } else if (fielder->wallActionAbility == WALL_ACTION_ABILITY_CLAMBER) {
            if (clamberInitialization(fielderIndex) != 0) {
                g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
                starSparks_startForFieldingAbility(hugeAnimStruct.objects[idx], FIELDING_ABILITY_WALL_CLAMBER);
                return 1;
            }
        }
    }

    if (divingCatch(fielderIndex) != 0) {
        g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
        return 1;
    }
    }
    return 0;
}

// .text:0x0002A164 size:0x124 mapped:0x806691F8
int attemptJumpingCatch(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->distanceFromBall > modWeightBasedFactors[fielder->ModifiedWeightForMag].maxCatchDistance) {
        return 0;
    }
    if (g_Ball.ballPosition.y < fielder->jumpY) {
        return 0;
    }
    if (g_Ball.ballPosition.y > fielder->jumpY + fielder->hitbox[3]) {
        return 0;
    }
    if (isCoordinateUncatchableTerrain(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
        return 0;
    }

    fielder->catchAnimationFramesCountDown = 1;
    fielder->catchAnimationFramesCountUp = 0;
    fielder->catchAnimation = CATCH_ANIMATION_JUMP;
    fielder->catchVerticalZone = 0;
    fielder->catchCentreRightLeftOfBody = 0;
    fielder->catchFastBattedBallInd = 0;
    fielder->autoCatch0_noCatchAnimationOnly1 = 0;
    fielder->action = FIELDER_ACTION_NONE;
    fielder->wallJumpFramesTillTopOfWallContact = 0;
    fielder->wallActionFrameCounter = 0;
    fielder->wallJumpStatus = WALL_JUMP_STATUS_NONE;
    fielder->wallActionCountDown = 0;
    fielder->caughtBallInAir = 0;
    fielder->runningCatchInd = 0;
    if (g_Ball.framesUntilBallHitsGround > 1) {
        fielder->caughtBallInAir = 1;
    }
    g_Ball.catchAnimationTotalFrames = 0;
    return 1;
}

// .text:0x00028CA8 size:0x14BC mapped:0x80667D3C
int divingCatch(int fielderIndex) {
    // Kept gotos: the four kinds of dive are shared by several searches, and the original lays them out after each other.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int diveFrame = -1;
    int animIndex = fielderIndex;
    int slidingCatchLevel;
    BOOL hasTongueCatch;
    BOOL hasSuction;
    BOOL hasMagicalCatch;
    int frame;
    int startFrame;
    int bestFrame;
    int k;
    f32 dx, dz, dist, magnitude, t;
    f32 catchDist;
    f32 outX, outZ, outDist;
    VecXYZ outPos;

    if (g_d_GameSettings.minigamesEnabled) {
        animIndex = minigameFielderAnimationIndex(fielderIndex);
    }

    slidingCatchLevel = checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_SLIDING_CATCH);
    hasTongueCatch = checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_TONGUE_CATCH);
    hasSuction = checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_SUCTION);

    if (g_Ball.maxYOfHit >= 5.0f && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        if (g_Ball.framesUntilBallHitsGround > slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 0]) {
            goto fail;
        }
        diveFrame = g_Ball.framesUntilBallHitsGround - 1;
        if (isCoordinateUncatchableTerrain(g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.x,
                                           g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.z) ||
            diveFrame < slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 1]) {
            goto fail;
        }

        dx = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x - fielder->pos.x;
        dz = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z - fielder->pos.z;
        dist = dolsqrtf2(dx * dx + dz * dz);
        calculateMinDiveDistAndEndingCoords(fielderIndex, diveFrame, dx, dz, &outX, &outZ, &outDist);
        if (fielderIndex == g_FieldingLogic.dashPtr->dashingFielderIndex) {
            outDist *= g_FieldingLogic.dashPtr->sprintSpeedMultiplier;
        }

        catchDist = outDist * slidingCatchMultipliers[VIDEO_RATE][slidingCatchLevel * 3 + 0] + fielder->hitbox[7];
        if (dist - outDist <= 0.0f) {
            if (diveFrame > specialFielderActionConstants[VIDEO_RATE].diveMaxFrame) {
                goto fail;
            }
            if (dist / diveFrame < 0.07f) {
                goto fail;
            }
            goto runningCatch;
        }
        if (dist < catchDist) {
            goto diveAtFrame;
        }
        if (!(dist < outDist + fielder->hitbox[7] + slidingCatchMultipliers[VIDEO_RATE][slidingCatchLevel * 3 + 1]) ||
            !(dist - outDist > 0.0f)) {
            goto fail;
        }
        if (g_Ball.ballPosition.y < 5.0f) {
            goto fail;
        }
        goto lungeDive;
    } else {
        if (getDifferenceInAngle(g_Ball.ballAngleFromHome, fielder->playerAngleFromHome) > 0x100 ||
            15.0f + fielder->distanceFromHomePlate < g_Ball.ballDistanceFromHome) {
            goto fail;
        }

        if (g_Ball.ballVelocity > 0.25f) {
            startFrame = futureFrameForClosestBall(fielder->pos.x, fielder->pos.z, &outPos.x,
                                                   slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 0] + 15, 2);
            if (startFrame < 0) {
                goto fail;
            }
            bestFrame = -1;
            if (startFrame < 3) {
                startFrame = 3;
            }

            for (k = 0, frame = startFrame; k < 30; k += 2, frame += 2) {
                if (frame > slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 0]) {
                    break;
                }
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > fielder->hitbox[8]) {
                    continue;
                }
                if (5.0f + fielder->distanceFromHomePlate < g_Ball.physicsSubstruct.futureCoordsAndDist[frame].dist &&
                    fielder->groundDistanceFromBall < 3.0f) {
                    break;
                }

                dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - fielder->pos.x;
                dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - fielder->pos.z;
                dist = dolsqrtf2(dx * dx + dz * dz);
                calculateMinDiveDistAndEndingCoords(fielderIndex, frame, dx, dz, &outX, &outZ, &outDist);
                if (fielderIndex == g_FieldingLogic.dashPtr->dashingFielderIndex) {
                    outDist *= g_FieldingLogic.dashPtr->sprintSpeedMultiplier;
                }

                catchDist = outDist * slidingCatchMultipliers[VIDEO_RATE][slidingCatchLevel * 3 + 0] + fielder->hitbox[7];
                if (dist - outDist <= 0.0f) {
                    diveFrame = frame;
                    goto searchBackward;
                }
                if (dist < catchDist) {
                    diveFrame = frame;
                    goto diveAtFrame;
                }
                if (dist < outDist + fielder->hitbox[7] + slidingCatchMultipliers[VIDEO_RATE][slidingCatchLevel * 3 + 1] &&
                    dist - outDist > 0.0f && bestFrame < 0) {
                    bestFrame = frame;
                }
            }

            if (bestFrame < 0) {
                goto fail;
            }
            diveFrame = bestFrame;
            goto lungeDive;
        } else {
            for (frame = slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 1]; frame < slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 0];
                 frame += 2) {
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > fielder->hitbox[3]) {
                    continue;
                }

                dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - fielder->pos.x;
                dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - fielder->pos.z;
                dist = dolsqrtf2(dx * dx + dz * dz);
                calculateMinDiveDistAndEndingCoords(fielderIndex, frame, dx, dz, &outX, &outZ, &outDist);
                if (fielderIndex == g_FieldingLogic.dashPtr->dashingFielderIndex) {
                    outDist *= g_FieldingLogic.dashPtr->sprintSpeedMultiplier;
                }

                catchDist = outDist * slidingCatchMultipliers[VIDEO_RATE][slidingCatchLevel * 3 + 0] + fielder->hitbox[7];
                if (dist - outDist <= 0.0f) {
                    diveFrame = frame;
                    goto searchBackward;
                }
                if (dist < catchDist) {
                    diveFrame = frame;
                    goto diveAtFrame;
                }
            }
            goto fail;
        }
    }

diveAtFrame:
    if (fielder->AI_Ind && g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].dist < fielder->distanceFromHomePlate) {
        return 0;
    }
    if (checkFielderCollision(fielder, &g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos)) {
        goto lungeDive;
    }
    if (hasSuction || checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_MAGICAL_CATCH)) {
        calculateBobble(fielderIndex);
        if (fielder->bobble == BOBBLE_AFTER_BOUNCE) {
            goto lungeDive;
        }
    } else if (isCoordinateUncatchableTerrain(g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.x,
                                              g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.z)) {
        goto lungeDive;
    }

    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_DIVE, diveFrame, FALSE, FALSE);
    fielder->actionEndingCoordinateX = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.x;
    fielder->diveEndingCoordinateY = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.y;
    fielder->actionEndingCoordinateZ = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.z;

    dx = fielder->actionEndingCoordinateX - fielder->pos.x;
    dz = fielder->actionEndingCoordinateZ - fielder->pos.z;
    magnitude = dolsqrtf2(dx * dx + dz * dz);
    outDist = magnitude - fielder->hitbox[7];
    t = outDist / magnitude;
    if (t <= 0.05f) {
        t = 0.05f;
    }
    fielder->actionStartingCoordinate.x = dx * t + fielder->pos.x;
    fielder->actionStartingCoordinate.z = dz * t + fielder->pos.z;
    fielder->actionDirectionRadians = game_atan2(dx, dz);

    if (slidingCatchLevel != 0) {
        starSparks_startForFieldingAbility(hugeAnimStruct.objects[animIndex], FIELDING_ABILITY_SLIDING_CATCH);
        playSoundEffect(SFX_FIELDING_ABILITY);
    } else if (hasTongueCatch) {
        starSparks_startForFieldingAbility(hugeAnimStruct.objects[animIndex], FIELDING_ABILITY_TONGUE_CATCH);
        playSoundEffect(SFX_FIELDING_ABILITY);
    } else if (hasSuction) {
        fielder->suctionCatchInd = 1;
        starSparks_startForFieldingAbility(hugeAnimStruct.objects[animIndex], 8);
        playSoundEffect(SFX_FIELDING_ABILITY);
    }

    hasMagicalCatch = FALSE;
    if (checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_MAGICAL_CATCH)) {
        hasMagicalCatch = TRUE;
        playSoundEffect(SFX_FIELDING_ABILITY);
    }

    if (diveFrame < g_Ball.framesUntilBallHitsGround && !g_Ball.framesOnGroundUntilPickedUp) {
        if (hasTongueCatch || hasSuction || hasMagicalCatch) {
            outPos.x = fielder->actionStartingCoordinate.x + fielder->actionEndingCoordinateX;
            outPos.y = fielder->actionStartingCoordinate.y + fielder->diveEndingCoordinateY;
            outPos.z = fielder->actionStartingCoordinate.z + fielder->actionEndingCoordinateZ;
            outPos.x = 0.5f * outPos.x;
            outPos.y = 0.5f * outPos.y;
            outPos.z = 0.5f * outPos.z;
            camera_zoomInDuringFielderAction_slide_clamber_wallJump(1, diveFrame - 25, outPos.x, outPos.y, outPos.z);
        } else {
            camera_zoomInDuringFielderAction_slide_clamber_wallJump(0, diveFrame - 25,
                                                                    fielder->actionEndingCoordinateX,
                                                                    fielder->diveEndingCoordinateY,
                                                                    fielder->actionEndingCoordinateZ);
        }
    }
    return 1;

fail:
    if (g_FieldingLogic.dashPtr->dashingFielderIndex != fielderIndex) {
        return 0;
    }

lungeDive:
    if (fielder->AI_Ind && g_FieldingLogic.jumpDiveStruct->aiOutfieldFielderAction != 0) {
        return 0;
    }

    if (diveFrame <= 0) {
        dx = fielder->xMovementDir;
        dz = fielder->zMovementDir;
        magnitude = dolsqrtf2(dx * dx + dz * dz);
        if (magnitude <= 0.0f) {
            return 0;
        }
        initCatchAnimationState(fielderIndex, CATCH_ANIMATION_DIVE, slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 2], TRUE, FALSE);
        diveFrame = slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 2];
    } else {
        if (diveFrame < slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 2]) {
            diveFrame = slidingCatchFrames[VIDEO_RATE][slidingCatchLevel * 3 + 2];
        }
        initCatchAnimationState(fielderIndex, CATCH_ANIMATION_DIVE, diveFrame, TRUE, FALSE);
        dx = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.x - fielder->pos.x;
        dz = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.z - fielder->pos.z;
        magnitude = dolsqrtf2(dx * dx + dz * dz);
    }

    dx = dx / magnitude;
    dz = dz / magnitude;
    calculateMinDiveDistAndEndingCoords(fielderIndex, diveFrame, dx, dz, &outX, &outZ, &outDist);
    fielder->actionStartingCoordinate.x = dx * outDist + fielder->pos.x;
    fielder->actionStartingCoordinate.z = dz * outDist + fielder->pos.z;
    fielder->actionDirectionRadians = game_atan2(dx, dz);
    if (hasSuction) {
        fielder->suctionCatchInd = 1;
    }
    return 1;

searchBackward:
    if (diveFrame > specialFielderActionConstants[VIDEO_RATE].diveMaxFrame) {
        return 0;
    }
    for (frame = diveFrame; frame > specialFielderActionConstants[VIDEO_RATE].diveMinFrame; frame -= 2) {
        if (isCoordinateUncatchableTerrain(g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x,
                                           g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z)) {
            continue;
        }
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.y > fielder->hitbox[3]) {
            continue;
        }

        dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - fielder->pos.x;
        dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - fielder->pos.z;
        dist = dolsqrtf2(dx * dx + dz * dz);
        calculateMinDiveDistAndEndingCoords(fielderIndex, frame, dx, dz, &outX, &outZ, &outDist);
        if (fielderIndex == g_FieldingLogic.dashPtr->dashingFielderIndex) {
            outDist *= g_FieldingLogic.dashPtr->sprintSpeedMultiplier;
        }

        if (dist / frame < 0.07f) {
            continue;
        }
        diveFrame = frame;
        goto runningCatch;
    }
    return 0;

runningCatch:
    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_RUNNING, diveFrame, FALSE, FALSE);
    fielder->actionEndingCoordinateX = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.x;
    fielder->diveEndingCoordinateY = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.y;
    fielder->actionEndingCoordinateZ = g_Ball.physicsSubstruct.futureCoordsAndDist[diveFrame].pos.z;

    dx = fielder->actionEndingCoordinateX - fielder->pos.x;
    dz = fielder->actionEndingCoordinateZ - fielder->pos.z;
    magnitude = dolsqrtf2(dx * dx + dz * dz);
    outDist = magnitude - modWeightBasedFactors[fielder->ModifiedWeightForMag].diveStartOffset;
    t = outDist / magnitude;
    fielder->actionStartingCoordinate.x = dx * t + fielder->pos.x;
    fielder->actionStartingCoordinate.z = dz * t + fielder->pos.z;
    setFielderActionAngleType(fielderIndex);
    return 1;
}

// .text:0x00028224 size:0xA84 mapped:0x806672B8
int wallJumpInitialization(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 hitboxZ = fielder->hitbox[3];
    VecSrcDst inVec;
    CollisionStruct collision;
    int type;
    f32 dx, dz;
    f32 dxSq, dzSq;
    f32 magnitude;
    f32 dist;
    f32 limit;
    f32 normOffX, normOffZ;
    int idx;
    int k;
    int frame;
    int found; // the angle to the landing spot, then an index into the path

    if ((0.0f == fielder->xMovementDir && 0.0f == fielder->zMovementDir) ||
        fielder->runningAngle < 0) {
        return 0;
    }

    limit = g_Ball.wallAndBallIntersectionDistFromHome - fielderActionConstants[VIDEO_RATE][10];
    idx = specialFielderActionConstants[VIDEO_RATE].wallJumpSearchMinFrame - 1;
    for (; idx < specialFielderActionConstants[VIDEO_RATE].wallJumpSearchMaxFrame; idx++) {
        if (getBallFuturePath()[idx].dist > limit) {
            break;
        }
    }

    if (idx < specialFielderActionConstants[VIDEO_RATE].wallJumpSearchMinFrame) {
        return 0;
    }

    if (getBallFuturePath()[idx].pos.y <
        fielderActionConstants[VIDEO_RATE][8] + hitboxZ) {
        return 0;
    }

    if (idx < specialFielderActionConstants[VIDEO_RATE].wallJumpSearchMaxFrame) {
        dx = getBallFuturePath()[idx].pos.x - fielder->pos.x;
        dz = getBallFuturePath()[idx].pos.z - fielder->pos.z;
        found = calculateAngleFromCoordinates(dx, dz);

        if (getDifferenceInAngle(found, fielder->runningAngle) <= 0x300) {
            fielder->wallActionLocationX = getBallFuturePath()[idx].pos.x;
            fielder->wallactionLocationZ = getBallFuturePath()[idx].pos.z;
            fielder->wallActionLocationY = fielderActionConstants[VIDEO_RATE][5];

            dx = fielder->pos.x - fielder->wallActionLocationX;
            dz = fielder->pos.z - fielder->wallactionLocationZ;
            dxSq = dx * dx;
            dzSq = dz * dz;
            magnitude = dolsqrtf2(dxSq + dzSq);

            if (!(magnitude > fielderActionConstants[VIDEO_RATE][4])) {
                inVec.dst.y = -fielderActionConstants[VIDEO_RATE][5];
                inVec.src.y = -fielderActionConstants[VIDEO_RATE][5];
                inVec.src.x = fielder->pos.x;
                inVec.src.z = fielder->pos.z;
                dx = fielder->wallActionLocationX - fielder->pos.x;
                dz = fielder->wallactionLocationZ - fielder->pos.z;
                magnitude = dolsqrtf2(dx * dx + dz * dz);
                dx = dx / magnitude;
                dz = dz / magnitude;
                inVec.dst.x = dx * fielderActionConstants[VIDEO_RATE][4] + fielder->pos.x;
                inVec.dst.z = dz * fielderActionConstants[VIDEO_RATE][4] + fielder->pos.z;

                type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
                if (type != BALL_COLLISION_TYPE_WALL) {
                    return 0;
                }

                found = idx;
                dist = getBallFuturePath()[idx].dist - fielderActionConstants[VIDEO_RATE][12];
                for (k = 0; k < 10; k++) {
                    if (dist < getBallFuturePath()[found].dist) {
                        break;
                    }
                    found--;
                }

                frame = found;
#if VERSION >= VERSION_EU
                limit = hitboxZ + fielderActionConstants[VIDEO_RATE][9];
#endif
                for (k = 0; k < 5; k++) {
                    if (frame < specialFielderActionConstants[VIDEO_RATE].wallJumpSearchMinFrame) {
                        break;
                    }
                    if (getBallFuturePath()[frame].pos.y > EU_VALUE(limit, hitboxZ + fielderActionConstants[VIDEO_RATE][9]) &&
                        k != 0) {
                        frame++;
                        break;
                    }
                    frame--;
                }

                fielder->catchAnimationFramesCountDown = frame;

                fielder->wallJumpApexX = getBallFuturePath()[frame].pos.x;
                fielder->wallJumpApexY = getBallFuturePath()[frame].pos.y - 2.0f;
                fielder->wallJumpApexZ = getBallFuturePath()[frame].pos.z;

                normOffX = getBallFuturePath()[frame].pos.x / getBallFuturePath()[frame].dist;
                normOffZ = getBallFuturePath()[frame].pos.z / getBallFuturePath()[frame].dist;
                fielder->wallJumpApexX = normOffX * fielderActionConstants[VIDEO_RATE][12] + fielder->wallJumpApexX;
                fielder->wallJumpApexZ = normOffZ * fielderActionConstants[VIDEO_RATE][12] + fielder->wallJumpApexZ;

                dx = fielder->wallActionLocationX - fielder->pos.x;
                dz = fielder->wallactionLocationZ - fielder->pos.z;
                fielder->actionDirectionRadians = game_atan2(dx, dz);
                fielder->wallActionFacingAngle = game_atan2(-fielder->wallActionLocationX, -fielder->wallactionLocationZ);
                fielder->wallActionCurrentHeight = 0.0f;

                if (getBallFuturePath()[frame].pos.y >
                    fielderActionConstants[VIDEO_RATE][9] + fielder->hitbox[3]) {
                    fielder->wallJumpApexY = fielderActionConstants[VIDEO_RATE][9];
                    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_WALL_JUMP, frame, TRUE, FALSE);
                } else {
                    fielder->wallJumpApexY = getBallFuturePath()[frame].pos.y - fielder->hitbox[3];
                    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_WALL_JUMP, frame, FALSE, FALSE);
                }
                fielder->wallJumpFramesTillTopOfWallContact = specialFielderActionConstants[VIDEO_RATE].wallJumpFramesToWallTop;

                camera_zoomInDuringFielderAction_slide_clamber_wallJump(
                    2, 0,
                    getBallFuturePath()[frame].pos.x,
                    getBallFuturePath()[frame].pos.y,
                    getBallFuturePath()[frame].pos.z);

                return 1;
            }
        }
    }

    inVec.dst.y = -fielderActionConstants[VIDEO_RATE][5];
    inVec.src.y = -fielderActionConstants[VIDEO_RATE][5];
    inVec.src.x = fielder->pos.x;
    inVec.src.z = fielder->pos.z;
    inVec.dst.x = fielder->xMovementDir * fielderActionConstants[VIDEO_RATE][4] + fielder->pos.x;
    inVec.dst.z = fielder->zMovementDir * fielderActionConstants[VIDEO_RATE][4] + fielder->pos.z;

    type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
    if (type != BALL_COLLISION_TYPE_WALL) {
        return 0;
    }

    fielder->wallActionLocationX = collision.position.x;
    fielder->wallactionLocationZ = collision.position.z;
    fielder->wallActionLocationY = fielderActionConstants[VIDEO_RATE][5];

    magnitude = dolsqrtf2(SQ(collision.normal.x) + SQ(collision.normal.z));
    normOffX = collision.normal.x / magnitude;
    normOffZ = collision.normal.z / magnitude;
    normOffX *= fielderActionConstants[VIDEO_RATE][6];
    normOffZ *= fielderActionConstants[VIDEO_RATE][6];
    fielder->wallJumpApexX = fielder->wallActionLocationX + normOffX;
    fielder->wallJumpApexY = fielder->wallActionLocationY + fielderActionConstants[VIDEO_RATE][8];
    fielder->wallJumpApexZ = fielder->wallactionLocationZ + normOffZ;

    dx = fielder->wallActionLocationX - fielder->pos.x;
    dz = fielder->wallactionLocationZ - fielder->pos.z;
    fielder->actionDirectionRadians = game_atan2(dx, dz);
    fielder->wallActionFacingAngle = game_atan2(normOffX, normOffZ);
    fielder->wallActionCurrentHeight = 0.0f;

    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_WALL_JUMP, idx, TRUE, FALSE);
    fielder->wallJumpFramesTillTopOfWallContact = specialFielderActionConstants[VIDEO_RATE].wallJumpFramesToWallTop;

    return 1;
}

// .text:0x00027FF4 size:0x230 mapped:0x80667088
int wallSplatInitialization(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecSrcDst inVec;
    CollisionStruct collision;
    int type;
    f32 magnitude;

    if ((0.0f == fielder->xMovementDir && 0.0f == fielder->zMovementDir) ||
        fielder->runningAngle < 0) {
        return 0;
    }

    inVec.dst.y = -fielderActionConstants[VIDEO_RATE][29];
    inVec.src.y = -fielderActionConstants[VIDEO_RATE][29];
    inVec.src.x = fielder->pos.x;
    inVec.src.z = fielder->pos.z;
    inVec.dst.x = fielder->xMovementDir * fielderActionConstants[VIDEO_RATE][28] + fielder->pos.x;
    inVec.dst.z = fielder->zMovementDir * fielderActionConstants[VIDEO_RATE][28] + fielder->pos.z;

    type = checkCollision(&inVec, &collision, 0, 0) & BALL_COLLISION_KIND_MASK;
    if (type != BALL_COLLISION_TYPE_WALL) {
        return 0;
    }

    fielder->wallSplatStatus = WALL_SPLAT_STATUS_HITTING_WALL;
    fielder->wallSplatStageCountDown = specialFielderActionConstants[VIDEO_RATE].wallSplatStage1Frames;
    fielder->wallActionLocationX = collision.position.x;
    fielder->wallActionLocationY = fielderActionConstants[VIDEO_RATE][29];
    fielder->wallactionLocationZ = collision.position.z;
    fielder->wallActionCurrentHeight = 0.0f;

    magnitude = dolsqrtf2(SQ(collision.normal.x) + SQ(collision.normal.z));
    fielder->actionDirectionRadians = collision.normal.x / magnitude;
    fielder->wallActionFacingAngle = collision.normal.z / magnitude;
    fielder->currentVelocity = 0.0f;

    return 1;
}

// .text:0x00027D68 size:0x28C mapped:0x80666DFC
int clamberCheckCatch(int fielderIndex) {
    // Kept goto: a break needs a second test of i after the loop.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx;
    f32 dz;
    f32 sqx;
    f32 sqz;
    f32 minY;
    f32 maxY;
    int i;

    minY = fielder->hitbox[5] + fielder->wallActionCurrentHeight;
    maxY = 1.0f + (fielder->hitbox[3] + fielder->wallActionCurrentHeight);

    for (i = 1; i < 11; i++) {
        if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].dist < fielder->distanceFromHomePlate &&
            g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y > minY &&
            g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y < maxY) {

            dx = fielder->pos.x - g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x;
            dz = fielder->pos.z - g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z;
            sqx = dx * dx;
            sqz = dz * dz;

            if (dolsqrtf2(sqx + sqz) < fielder->hitbox[0]) {
                goto found;
            }
        }
    }

    return 0;

found:
    if (g_Ball.physicsSubstruct.futureCoordsAndDist[i + 1].dist < fielder->distanceFromHomePlate) {
        i -= 2;
    } else if (g_Ball.physicsSubstruct.futureCoordsAndDist[i + 2].dist < fielder->distanceFromHomePlate) {
        i -= 1;
    }

    if (i < 0) {
        i = 0;
    }

    initCatchAnimationState(fielderIndex, CATCH_ANIMATION_CLAMBER, i, FALSE, FALSE);
    camera_zoomInDuringFielderAction_slide_clamber_wallJump(
        3, 0,
        g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x,
        g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y,
        g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z);

    return 1;
}

/* ============================================================================
 * Catch animations, bobbles and post-catch
 * Catch animation progression, auto-catch, post-catch variables, bobbles and catch-specific
 * movement.
 * ============================================================================ */

// .text:0x00027860 size:0x508 mapped:0x806668F4
void catchAnimationProgression(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 dx, dz;
    f32 dist;

    fielder->catchAnimationFramesCountDown--;
    fielder->catchAnimationFramesCountUp++;

    if (fielder->autoCatch0_noCatchAnimationOnly1) {
        if (fielder->catchAnimationFramesCountDown > 0) {
            return;
        }
        fielder->catchAnimation = CATCH_ANIMATION_NONE;
        return;
    }

    if (g_Ball.fielderWBallIndex >= 0) {
        finishFielderCatchAnimation(fielderIndex);
        return;
    }

    if (g_Ball.deadBallReason) {
        finishFielderCatchAnimation(fielderIndex);
        return;
    }

    if (fielder->catchAnimationFramesCountDown > 0) {
        f32 dxSq, dzSq;
        if (!fielder->caughtBallInAir) {
            return;
        }
        dx = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x - fielder->pos.x;
        dz = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z - fielder->pos.z;
        dxSq = dx * dx;
        dzSq = dz * dz;
        dist = dolsqrtf2(dxSq + dzSq);
        if (dist < 5.0f) {
            g_FieldingLogic.fielderAtLandingSpotInd = 1;
        }
        return;
    }

    g_FieldingLogic.dashPtr->sprintingState = DASH_STATE_NONE;
    g_FieldingLogic.dashPtr->dashingFielderIndex = -1;
    g_FieldingLogic.dashPtr->framesSinceLastDashInput = -1;
    g_FieldingLogic.dashPtr->sprintLengthInFrames = -1;

    if (g_Ball.currentStarSwing == 1 || g_Ball.currentStarSwing == 2) {
        fielder->bobble = BOBBLE_STAR_SWING;
        bobbleDirection(fielderIndex);
        return;
    }

    if (fielder->bobble == BOBBLE_AFTER_BOUNCE || fielder->bobble == BOBBLE_IN_AIR) {
        bobbleDirection(fielderIndex);
        if (g_d_GameSettings.minigamesEnabled) {
            if (g_Minigame.playerSlots.aiControlledInd[fielder->minigamePlayerSlot] == 0) {
                rumblePlayer(g_Minigame.playerSlots.characterIndex[fielder->minigamePlayerSlot], 0);
            }
        } else {
            if (g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] == 0) {
                rumblePlayer(g_GameLogic.teamFielding, 0);
            }
        }
        return;
    }

    updateVariablesPostCatch(fielderIndex);

    if (fielder->bobble == 0 || fielder->bobble == 1) {
        if (g_d_GameSettings.minigamesEnabled) {
            if (g_Minigame.playerSlots.aiControlledInd[fielder->minigamePlayerSlot] == 0) {
                rumblePlayer(g_Minigame.playerSlots.characterIndex[fielder->minigamePlayerSlot], 0);
            }
        } else {
            if (g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] == 0) {
                rumblePlayer(g_GameLogic.teamFielding, 0);
            }
        }
    }
}

// .text:0x00027764 size:0xFC mapped:0x806667F8
void finishFielderCatchAnimation(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

#if VERSION >= VERSION_US
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD && fielderIndex != g_FieldingLogic.selectedFielder &&
        fielderIndex != FIELDING_POSITION_NONE) {
#else
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD && fielderIndex != -1) {
#endif
        setFielderAutoMovement(fielderIndex, AUTO_MOVEMENT_STOP_BETWEEN_INSTRUCTIONS);
    }

    fielder->catchAnimation = CATCH_ANIMATION_NONE;
    fielder->currentVelocity = 0.0f;
    fielder->framesSinceThrowWasMade = 0;
    fielder->playerNeedsToMoveToCatchThrowInd = 0;
    fielder->fielderMadeThrow = 0;
    fielder->clamberStatus = CLAMBER_STATUS_NONE;
    fielder->wallJumpStatus = WALL_JUMP_STATUS_NONE;

    if (fielder->unknown_Unused != 0) {
        fielder->unknown_Unused = 2;
    }

    if (g_Ball.fielderWBallIndex < 0) {
        return;
    }
    if (g_Ball.catchAnimationTotalFrames == 0) {
        return;
    }

    g_Ball.catchAnimationTotalFrames = 0;
    g_Ball.ballPosition.x = g_Ball.fielderActionCatchCoords.x;
    g_Ball.ballPosition.y = g_Ball.fielderActionCatchCoords.y;
    g_Ball.ballPosition.z = g_Ball.fielderActionCatchCoords.z;
}

// .text:0x00027738 size:0x2C mapped:0x806667CC
void setFielderAutoCatch(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    fielder->autoCatch0_noCatchAnimationOnly1 = 1;
    g_Ball.catchAnimationTotalFrames = 0;
}

// .text:0x00027648 size:0xF0 mapped:0x806666DC
void processFielderAutoCatch(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].catchAnimation != CATCH_ANIMATION_NONE) {
            setFielderAutoCatch(i);
        }
    }
}

// .text:0x00026A74 size:0xBD4 mapped:0x80665B08
void updateVariablesPostCatch(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_Ball.ballState == BALL_STATE_HELD) {
        finishFielderCatchAnimation(fielderIndex);
        return;
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR ||
        (g_Ball.framesOnGroundUntilPickedUp == 0 &&
         g_Ball.numberOfThrowsDuringPlay == 0 &&
         g_Ball.numFieldersWhoHandledBallDuringPlay == 1)) {
        if (g_Ball.fieldedTerritory == FIELDED_TERRITORY_UNSET) {
            if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
                g_Ball.fieldedTerritory = FIELDED_TERRITORY_FOUL;
            } else {
                g_Ball.fieldedTerritory = FIELDED_TERRITORY_FAIR;
            }
        }
        g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_CAUGHT;
        if (g_FieldingLogic.infieldFlyIndicator != 0) {
            g_FieldingLogic.infieldFlyIndicator = 2;
        }
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
        if (g_Ball.ballInitialHitDoneInd == 0 &&
            foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
            foulBall();
        } else {
            g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_FIELDED;
            if (g_FieldingLogic.infieldFlyIndicator != 0) {
                g_FieldingLogic.infieldFlyIndicator = 2;
            }
        }

        if (g_Ball.fieldedTerritory == FIELDED_TERRITORY_UNSET) {
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
                g_Ball.fieldedTerritory = FIELDED_TERRITORY_FOUL;
            } else {
                g_Ball.fieldedTerritory = FIELDED_TERRITORY_FAIR;
            }
        }
        if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL &&
            g_FieldingLogic.infieldFlyIndicator == 0 &&
            g_Ball.hangtimeOfHit + 15 > g_Ball.framesSinceHit &&
            g_FieldingLogic.infieldFlyIndicator == 0 &&
            g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            QueueTextToDisplay(HUD_BANNER_FAIR, 0);
        }
    }

    if (fielder->catchAnimation == CATCH_ANIMATION_THROWN_BALL) {
        g_FieldingLogic.quickThrowInd = 1;
    } else {
        g_FieldingLogic.quickThrowInd = 0;
    }

    if (fielder->coverRole == COVER_ROLE_BASE) {
        setStandingOnBaseVariables(fielderIndex);
    {
        s16 locationIdx = fielder->locationResponsibleForCovering;
        if (g_FieldingLogic.fielderAssignedLocationIndex[locationIdx] == fielderIndex &&
            g_FieldingLogic.baseCoveredInd[locationIdx] == 1) {
            int i;
            g_Ball.baseBallAndFielderAreOn = locationIdx;
            for (i = 0; i < 4; i++) {
                InMemRunnerType* runner = &g_Runners[i];
                if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    if (fielder->locationResponsibleForCovering == runner->baseStandingOn &&
                        runner->timeStandingOnBase < 0x78) {
                        if (runner->tagUpStatus != TAG_UP_TYPE_MUST_RETURN ||
                            runner->startingBase_baseAchieved == runner->baseStandingOn) {
                            QueueTextToDisplay(HUD_BANNER_SAFE, 0);
                        }
                    }
                } else if (runner->runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                    if (fielder->locationResponsibleForCovering == COVER_LOCATION_HOME && runner->timeStandingOnBase < DEMO_VALUE(0x78, 0x3c)) {
                        QueueTextToDisplay(HUD_BANNER_SAFE, 0);
                    }
                }
            }
        }
    }
    }

    g_FieldingLogic.fielderActionBeingProcessed = fielder->action;
    if ((s8)g_FieldingLogic.fielderActionBeingProcessed_prev < 0) {
        g_FieldingLogic.fielderActionBeingProcessed_prev = fielder->action;
    }

    if (g_Ball.numberOfThrowsDuringPlay == 0) {
        int framesEstimate = fRunningTimeToDestination(fielderIndex, fielder->storedPosX, fielder->storedPosZ);

        if (g_Ball.framesSinceHit - framesEstimate < specialFielderActionConstants[VIDEO_RATE].bigPlayMaxSpareFrames) {
            g_FieldingLogic.bigPlayPotential = 1;
        }
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && g_Ball.numberOfThrowsDuringPlay == 0) {
    if (fielder->catchAnimation == CATCH_ANIMATION_WALL_JUMP || fielder->catchAnimation == CATCH_ANIMATION_CLAMBER) {
        g_FieldingLogic.bigPlayPotential = 2;
        g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_BIG_PLAY;
        g_FieldingLogic.bigPlayFielderIndex = fielderIndex;
        if (!g_d_GameSettings.exhibitionMatchInd &&
            scoutState.humanTeam == g_GameLogic.teamFielding &&
            g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_BIG_PLAY, fielder->rosterLocation);
        }
    } else if (fielder->isJump) {
        if (g_Ball.ballPosition.y > fielder->hitbox[3] + fielderActionConstants[VIDEO_RATE][38]) {
            g_FieldingLogic.bigPlayPotential = 2;
            g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_BIG_PLAY;
            g_FieldingLogic.bigPlayFielderIndex = fielderIndex;
            if (!g_d_GameSettings.exhibitionMatchInd &&
                scoutState.humanTeam == g_GameLogic.teamFielding &&
                g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                starMissionsQuantityBased(STAR_MISSION_EVENT_BIG_PLAY, fielder->rosterLocation);
            }
        }
    } else {
        if (g_FieldingLogic.bigPlayPotential == 1 && fielder->action != FIELDER_ACTION_NONE) {
            g_FieldingLogic.bigPlayPotential = 2;
            g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_BIG_PLAY;
            g_FieldingLogic.bigPlayFielderIndex = fielderIndex;
            if (!g_d_GameSettings.exhibitionMatchInd &&
                scoutState.humanTeam == g_GameLogic.teamFielding &&
                g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                starMissionsQuantityBased(STAR_MISSION_EVENT_BIG_PLAY, fielder->rosterLocation);
            }
        }
#if VERSION >= VERSION_JP // the demos do not count catches made with a dive
        if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding &&
            g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT && fielder->action == FIELDER_ACTION_DIVE) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_ACTION_CATCH, fielder->rosterLocation);
        }
#endif
    }
    }

    if (g_Ball.currentStarSwing == 1 || g_Ball.currentStarSwing == 2) {
        fielder->stunFramesOnFireBall = (&g_hitShorts[VIDEO_RATE].fireballStunFrames)[g_Batter.lightFireballStunID];
    }

#if VERSION >= VERSION_US
    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding &&
        g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) {
#else
    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
#endif
        if (g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_BALL_FIELDED, fielder->rosterLocation);
        }
        if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0 && g_Ball.numberOfThrowsDuringPlay == 0) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_HANDLED_BALL_NO_THROW, fielder->rosterLocation);
        }
#if VERSION < VERSION_JP // in the demos such a catch doesn't also count as a jump or clamber catch
        else
#endif
        if (fielder->catchAnimation == CATCH_ANIMATION_JUMP) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_CATCH_ANIM_6, fielder->rosterLocation);
        } else if (fielder->catchAnimation == CATCH_ANIMATION_CLAMBER) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_CATCH_ANIM_5, fielder->rosterLocation);
        }
    }

    setFielderAutoMovementIfValid(fielderIndex, AUTO_MOVEMENT_HAS_BALL);

    g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
    if (g_Ball.numberOfThrowsDuringPlay < 0xfe) {
        g_Ball.numberOfThrowsDuringPlay++;
    } else {
        g_Ball.numberOfThrowsDuringPlay = 0xff;
    }

    if (g_Ball.numFieldersWhoHandledBallDuringPlay < 0xfe) {
        g_Ball.numFieldersWhoHandledBallDuringPlay++;
    } else {
        g_Ball.numFieldersWhoHandledBallDuringPlay = 0xff;
    }

    {
        s8 oldBallZoneWhenCaught = g_Ball.ballZoneWhenCaught;

        g_Ball.ballPosition.x = fielder->pos.x;
        g_Ball.ballPosition.y = fielder->pos.y;
        g_Ball.ballPosition.z = fielder->pos.z;
        g_Ball.physicsSubstruct.velocity.x = 0.0f;
        g_Ball.physicsSubstruct.velocity.y = 0.0f;
        g_Ball.physicsSubstruct.velocity.z = 0.0f;
        g_Ball.physicsSubstruct.acceleration.x = 0.0f;
        g_Ball.physicsSubstruct.acceleration.y = 0.0f;
        g_Ball.physicsSubstruct.acceleration.z = 0.0f;
        g_Ball.ballState = BALL_STATE_HELD;
        g_Ball.fielderWBallIndex = fielderIndex;
        g_Ball.fielderAboutToGetBall_hasBall = fielderIndex;
        g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
        g_Ball.ballIsLooseInd_unused = 0;
        g_Ball.looseThrowState = LOOSE_THROW_STATE_NONE;
        g_Ball.timeSinceBallPickedUp = 0;
        g_Ball.looseBall_5FrameCountdown = 0;
        g_Ball.ballPickedUpCaught.x = fielder->pos.x;
        g_Ball.ballPickedUpCaught.z = fielder->pos.z;
        g_Ball.framesOnGroundUntilPickedUp = 0;
        g_Ball.ballInitialHitDoneInd = 1;
        g_Ball.warioWaluGarlicIsActive = 0;
        g_Ball.catchAnimationTotalFrames = 0;
        g_Ball.ballIsRollingIndicator = 0;
        if (oldBallZoneWhenCaught < 0) {
            g_Ball.ballZoneWhenCaught = g_Ball.ballZoneAwayFromHome;
        }
    }

    if (g_Ball.fielderWithBallIndexStored == FIELDING_POSITION_NONE) {
        g_Ball.fielderWithBallIndexStored = fielderIndex;
    }
    if (g_Ball.fielderWithBallIndexStored2 == FIELDING_POSITION_NONE) {
        g_Ball.fielderWithBallIndexStored2 = fielderIndex;
    }

    fielder->catchAnimation = CATCH_ANIMATION_NONE;
    fielder->currentVelocity = 0.0f;
    fielder->framesSinceThrowWasMade = 0;
    fielder->playerNeedsToMoveToCatchThrowInd = 0;
    fielder->fielderMadeThrow = 0;
    fielder->throwWindUpFrames = 0;
    fielder->suctionCatchInd = 0;
    if (fielder->unknown_Unused != 0) {
        fielder->unknown_Unused = 2;
    }

    g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    g_FieldingLogic.ballHolderTargetBase = -1;
    g_FieldingLogic.runnerChasingAfter = -1;
    g_FieldingLogic.tagChaseFromBase = g_Ball.baseBallAndFielderAreOn;
    g_FieldingLogic.chaseTargetBase = -1;
    g_FieldingLogic.selectedFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.secondaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.tertiaryFielder = FIELDING_POSITION_NONE;
    g_FieldingLogic.ballWontBeControlledByFielderAnytimeSoonInd = 0;
    g_FieldingLogic.laserThrowInFlight = 0;
    g_FieldingLogic._0142 = 0;
    g_FieldingLogic.birdoFarThrowInd_forAnimation = 0;
#if VERSION >= VERSION_JP // the demos don't show Peach's hidden ball again on a catch
    g_Batter.invisibleBallForPeachStarHit = 0;
#endif
#if VERSION >= VERSION_EU
    if (g_Minigame.toyField_framesSinceTurnEndText == 0)
#endif
    g_Minigame.toyField_turnPlayer = (s8)fielder->minigamePlayerSlot;
    if (g_FieldingLogic.unused_always0_ == 1) {
        g_FieldingLogic.unused_always0_ = 2;
    }

    if (g_Ball.currentStarSwing != 0) {
        g_Ball.currentStarSwing = 0;
    }

    if (characterStaticIndexes[fielder->CharID].requirementRow == 0x19) {
        starSparks_startMagikoopaBall();
    }

    playSoundEffectAtPosition(SFX_BALL_CAUGHT, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                       g_Ball.ballPosition.z);

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        int stadiumID = g_d_GameSettings.StadiumID;
        SND_VOICEID voiceID = sndFXStartEx(stadiumHazardSoundIDBases[stadiumID] + TOY_FIELD_SOUND_FIELDER_CATCH,
                                           g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                                               ? toyFieldHazardSoundMix[0x2c]
                                               : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + 0x2c],
                                           SOUND_PAN_CENTER, 0);
        sndFXCtrl(voiceID, SND_MIDICTRL_REVERB,
                  g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                      ? toyFieldHazardSoundMix[0x2d]
                      : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + 0x2d]);
    }
}

// .text:0x00026664 size:0x410 mapped:0x806656F8
void calculateBobble(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int idx;
    int modeFlag;
    int threshold;

    fielder->bobble = 0;

    idx = fielderIndex;
    if (g_d_GameSettings.minigamesEnabled) {
        idx = minigameFielderAnimationIndex(fielderIndex);
    }

    if (ACTIVE_TUTORIAL()) {
        return;
    }

    if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0 || g_Ball.hitWallInd != 0 ||
        g_Ball.framesOnGroundUntilPickedUp >= 5) {
        return;
    }

    if (checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation,
                           FIELDING_ABILITY_SUPER_CATCH)) {
        starSparks_startForFieldingAbility(hugeAnimStruct.objects[idx], FIELDING_ABILITY_SUPER_CATCH);
        playSoundEffect(SFX_FIELDING_ABILITY);
        return;
    }

    modeFlag = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        modeFlag = 1;
    }

    if (g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0) {
        if (fielder->action != FIELDER_ACTION_NONE) {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][5];
        } else if (fielder->runningCatchInd != 0) {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][4];
        } else if (fielder->catchCentreRightLeftOfBody == 0) {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][3];
        } else {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][4];
        }

        if (fielderIndex == FIELDING_POSITION_PITCHER) {
            threshold *= 2;
        }
        threshold *= 10;

        if (!g_d_GameSettings.exhibitionMatchInd &&
            g_d_GameSettings.humanTeamNumber == g_GameLogic.teamFielding &&
            ((s8)g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_LUCKY_GLOVE] != 0 || (s8)g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPERSTAR] != 0)) {
            threshold = (int)((f32)threshold * shopItemStatBoosts[6]);
        }

        if (RandomInt_Game(1000) < threshold) {
            fielder->bobble = BOBBLE_IN_AIR;
        } else {
            fielder->bobble = 1;
        }
    } else {
        if (fielder->action != FIELDER_ACTION_NONE) {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][2];
        } else if (fielder->runningCatchInd != 0) {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][1];
        } else if (fielder->catchCentreRightLeftOfBody == 0) {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][0];
        } else {
            threshold = bobbleChances_ByClass[modeFlag][fielder->characterClass][1];
        }

        threshold *= 10;

        if (!g_d_GameSettings.exhibitionMatchInd &&
            g_d_GameSettings.humanTeamNumber == g_GameLogic.teamFielding &&
            ((s8)g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_LUCKY_GLOVE] != 0 || (s8)g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPERSTAR] != 0)) {
            threshold = (int)((f32)threshold * shopItemStatBoosts[6]);
        }

        if (RandomInt_Game(1000) < threshold) {
            fielder->bobble = BOBBLE_AFTER_BOUNCE;
        } else {
            fielder->bobble = 0;
        }
    }

    g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
}

// .text:0x000261E8 size:0x47C mapped:0x8066527C
void fielderMovement_VelocityDuringCatchAnimations(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXYZ scratch;
    int collided;
    s16 catchCountDown = fielder->catchAnimationFramesCountDown;

    if (fielder->catchAnimation == CATCH_ANIMATION_WALL_JUMP) {
        if (fielder->wallJumpFramesTillTopOfWallContact != 0) {
            f32 divisor = (f32)fielder->wallJumpFramesTillTopOfWallContact;
            f32 dy;

            fielder->fielderVelocityDuringAction.x = (fielder->wallActionLocationX - fielder->pos.x) / divisor;
            fielder->fielderVelocityDuringAction.z = (fielder->wallactionLocationZ - fielder->pos.z) / divisor;
            dy = fielder->wallActionLocationY - fielder->wallActionCurrentHeight;
            dy /= divisor;
            fielder->wallActionCurrentHeight += dy;

            fielder->wallJumpFramesTillTopOfWallContact--;
            if (fielder->wallJumpFramesTillTopOfWallContact == 0) {
                playCharacterSound(fielder->CharID, VOICE_HAPPY);
            }
        } else {
            f32 divisor = (f32)catchCountDown;
            f32 vy;

            fielder->fielderVelocityDuringAction.x = (fielder->wallJumpApexX - fielder->pos.x) / divisor;
            fielder->fielderVelocityDuringAction.z = (fielder->wallJumpApexZ - fielder->pos.z) / divisor;
            vy = fielder->wallJumpApexY - fielder->wallActionCurrentHeight;
            vy /= divisor;
            fielder->jumpVelocity.y = vy;
            fielder->wallActionCurrentHeight += vy;
        }
    } else if (fielder->catchAnimationFramesCountUp <= 1) {
        fielder->fielderVelocityDuringAction.x = 0.0f;
        fielder->fielderVelocityDuringAction.y = 0.0f;
        fielder->fielderVelocityDuringAction.z = 0.0f;

        if (fielder->catchAnimation == CATCH_ANIMATION_DIVE || fielder->catchAnimation == CATCH_ANIMATION_RUNNING || fielder->catchAnimation == CATCH_ANIMATION_THROW_TO_EMPTY_BASE) {
            if (checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation,
                                   FIELDING_ABILITY_MAGICAL_CATCH) &&
                fielder->catchAnimation == CATCH_ANIMATION_DIVE && fielder->autoCatch0_noCatchAnimationOnly1 == 0) {
                fielder->fielderVelocityDuringAction.x = 0.0f;
                fielder->fielderVelocityDuringAction.z = 0.0f;
            } else {
                f32 framesLeft;

                scratch.x = fielder->actionStartingCoordinate.x - fielder->pos.x;
                scratch.z = fielder->actionStartingCoordinate.z - fielder->pos.z;
                framesLeft = (f32)fielder->catchAnimationFramesCountDown;
                fielder->fielderVelocityDuringAction.x = scratch.x / framesLeft;
                framesLeft = (f32)fielder->catchAnimationFramesCountDown;
                fielder->fielderVelocityDuringAction.z = scratch.z / framesLeft;

                if (fielder->catchAnimation == CATCH_ANIMATION_RUNNING || fielder->catchAnimation == CATCH_ANIMATION_THROW_TO_EMPTY_BASE) {
                    fielder->runningCatchCountDown = (u8)specialFielderActionConstants[VIDEO_RATE].runningCatchCountdown;
                }
            }
        }
    }

    if (checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation,
                           FIELDING_ABILITY_MAGICAL_CATCH) ||
        fielder->suctionCatchInd != 0) {
        if (fielder->autoCatch0_noCatchAnimationOnly1 == 0) {
            mag_BirdoSlidingCatchSetCoordinates(fielderIndex);
        }
    } else {
        fielder->pos.x += fielder->fielderVelocityDuringAction.x;
        fielder->pos.y += fielder->fielderVelocityDuringAction.y;
        fielder->pos.z += fielder->fielderVelocityDuringAction.z;
        fielder->velocityX = fielder->fielderVelocityDuringAction.x;
        fielder->velocityZ = fielder->fielderVelocityDuringAction.z;
        fielder->currentVelocity = dolsqrtf2(fielder->velocityX * fielder->velocityX +
                                                fielder->velocityZ * fielder->velocityZ);
    }

    collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
    if (collided == 1) {
        setFielderAutoCatch(fielderIndex);
    }
    if (collided != 0) {
        fielder->pos.x = fielder->posXLastFrame;
        fielder->pos.z = fielder->posZLastFrame;
        fielder->currentVelocity = 0.0f;
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
    }

    if (fielder->currentVelocity > 0.0f) {
        fielder->xMovementDir = fielder->velocityX / fielder->currentVelocity;
        fielder->zMovementDir = fielder->velocityZ / fielder->currentVelocity;
    } else {
        fielder->zMovementDir = 0.0f;
        fielder->xMovementDir = 0.0f;
    }
}

// .text:0x00025C40 size:0x5A8 mapped:0x80664CD4
void mag_BirdoSlidingCatchSetCoordinates(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    int idx;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 ratio;
    VecXYZ offset;
    VecXYZ coords;

    idx = fielderIndex;
    if (g_d_GameSettings.minigamesEnabled) {
        idx = minigameFielderAnimationIndex(fielderIndex);
    }

    if (g_Ball.catchAnimationTotalFrames == 0) {
        if (fielder->catchAnimation == CATCH_ANIMATION_DIVE) {
            if (fielder->catchAnimationFramesCountDown > specialFielderActionConstants[VIDEO_RATE].suctionCatchDiveStartFrames) {
                return;
            }

            dx = fielder->actionStartingCoordinate.x - fielder->pos.x;
            dz = fielder->actionStartingCoordinate.z - fielder->pos.z;
            dist = dolsqrtf2(dx * dx + dz * dz);
            ratio = (0.01f * (f32)FielderHitboxConsts[fielder->CharID].diveCatchDistance) / dist;
            offset.x = dx * ratio;
            offset.z = dz * ratio;
            g_Ball.diveCatchLocationOffset.x = fielder->pos.x + offset.x;
            g_Ball.diveCatchLocationOffset.z = fielder->pos.z + offset.z;
            g_Ball.diveCatchLocationOffset.y = 0.01f * (f32)FielderHitboxConsts[fielder->CharID].infieldDiveHeight;
        } else {
            if (fielder->catchAnimationFramesCountDown > specialFielderActionConstants[VIDEO_RATE].suctionCatchStartFrames) {
                return;
            }

            dx = fielder->actionStartingCoordinate.x - fielder->pos.x;
            dz = fielder->actionStartingCoordinate.z - fielder->pos.z;
            dist = dolsqrtf2(dx * dx + dz * dz);
            ratio = (0.01f * (f32)FielderHitboxConsts[fielder->CharID].airOrFastRadius) / dist;
            offset.x = dx * ratio;
            offset.z = dz * ratio;
            g_Ball.diveCatchLocationOffset.x = fielder->pos.x + offset.x;
            g_Ball.diveCatchLocationOffset.z = fielder->pos.z + offset.z;
            g_Ball.diveCatchLocationOffset.y = 0.01f * (f32)FielderHitboxConsts[fielder->CharID].centredCatchRadius;
        }

        g_Ball.fielderActionCatchCoords.x = g_Ball.ballPosition.x;
        g_Ball.fielderActionCatchCoords.y = g_Ball.ballPosition.y;
        g_Ball.fielderActionCatchCoords.z = g_Ball.ballPosition.z;
        g_Ball.catchAnimationTotalFrames = fielder->catchAnimationFramesCountDown;

        if (fielder->suctionCatchInd == 0 && fielder->catchAnimation == CATCH_ANIMATION_DIVE) {
            fielder->catchAnimationFramesCountDown = specialFielderActionConstants[VIDEO_RATE].suctionCatchDiveTotalFrames;
            g_Ball.catchAnimationTotalFrames = specialFielderActionConstants[VIDEO_RATE].suctionCatchDiveTotalFrames;
        }

#if VERSION >= VERSION_JP // the demos don't show Peach's hidden ball again on a catch
        g_Batter.invisibleBallForPeachStarHit = 0;
#endif
    } else {
        if (fielder->suctionCatchInd != 0) {
            getCharacterPartPosition(idx, 0x42, &coords);
            coords.y = -coords.y;
        } else if (fielder->catchAnimation == CATCH_ANIMATION_DIVE) {
            coords.x = g_Ball.diveCatchLocationOffset.x;
            coords.y = g_Ball.diveCatchLocationOffset.y;
            coords.z = g_Ball.diveCatchLocationOffset.z;
        } else if (fielder->throwingHandedness == 0) {
            getCharacterPartPosition(idx, 0x4f, &coords);
        } else {
            getCharacterPartPosition(idx, 0x4e, &coords);
        }

        ratio = (f32)fielder->catchAnimationFramesCountDown / (f32)g_Ball.catchAnimationTotalFrames;
        offset.x = g_Ball.ballPosition.x - coords.x;
        offset.y = g_Ball.ballPosition.y - coords.y;
        offset.z = g_Ball.ballPosition.z - coords.z;
        offset.x *= ratio;
        offset.y *= ratio;
        offset.z *= ratio;
        g_Ball.fielderActionCatchCoords.x = coords.x + offset.x;
        g_Ball.fielderActionCatchCoords.y = coords.y + offset.y;
        g_Ball.fielderActionCatchCoords.z = coords.z + offset.z;

        if (fielder->catchAnimationFramesCountDown == 1) {
            g_Ball.catchAnimationTotalFrames = 0;
        }

        g_Ball.fielderActionOccuring = 1;
    }
}

// .text:0x00025A68 size:0x1D8 mapped:0x80664AFC
void runningCatch_updatePositionAndVelocity(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXYZ scratch;
    int collided;

    fielder->fielderVelocityDuringAction.x *= 0.95f;
    fielder->fielderVelocityDuringAction.z *= 0.95f;
    fielder->velocityX = fielder->fielderVelocityDuringAction.x;
    fielder->velocityZ = fielder->fielderVelocityDuringAction.z;
    fielder->currentVelocity = dolsqrtf2(fielder->velocityX * fielder->velocityX +
                                            fielder->velocityZ * fielder->velocityZ);

    collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
    if (collided != 0) {
        fielder->pos.x = fielder->posXLastFrame;
        fielder->pos.z = fielder->posZLastFrame;
        fielder->currentVelocity = 0.0f;
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
    } else {
        fielder->pos.x += fielder->velocityX;
        fielder->pos.z += fielder->velocityZ;
    }

    fielder->IntendedLocation.x = fielder->pos.x;
    fielder->IntendedLocation.z = fielder->pos.z;
    fielder->unused_movedThisFrame = 1;
}

// .text:0x000258D8 size:0x190 mapped:0x8066496C
int tryStartFielderJump(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake == FIELDER_ACTION_NONE) {
        return 0;
    }
    if (fielder->catchAnimKind != CATCH_ANIM_KIND_NONE) {
        return 0;
    }

    startFielderJump(fielderIndex);

    g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
    return 1;
}

/* ============================================================================
 * Fire and knockouts
 * Bowser Castle fireball burns and fielder knockouts.
 * ============================================================================ */

// .text:0x00025844 size:0x94 mapped:0x806648D8
void fielder_setOnFire(int fielderIndex, int fireballType) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->onFire != 0) {
        return;
    }

    fielder->onFireFacingAngle = radToShortAngle(fielder->desiredMovementDirection);
    fielder->onFire = 1;
    fielder->onFireCountUp = 0;
    fielder->onFireCountdown = specialFielderActionConstants[VIDEO_RATE].fireballCountdownArray[fireballType];
    fielder->catchAnimation = CATCH_ANIMATION_NONE;
    fielder->isJump = 0;
    fielder->clamberStatus = CLAMBER_STATUS_NONE;
    fielder->wallSplatStatus = WALL_SPLAT_STATUS_NONE;
#if VERSION >= VERSION_JP // in the demos a knockback goes on after the fire
    fielder->hitKnockbackCountdown = 0;
#endif
}

// .text:0x00025648 size:0x1FC mapped:0x806646DC
void fielderOnFirePosAndVelo(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXYZ scratch;
    int collided;
    u8 idx;

    fielder->onFireCountdown--;
    if (fielder->onFireCountdown <= 0) {
        fielder->onFire = 0;
        fielder->currentVelocity = 0.0f;
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
        return;
    }

#if VERSION >= VERSION_JP // the demos never count this up
    fielder->onFireCountUp++;
#endif
    fielder->onFireFacingAngle = normalizeAngle(fielder->onFireFacingAngle + specialFielderActionConstants[VIDEO_RATE].onFireSpinPerFrame);

    fielder->currentVelocity = fielderActionConstants[VIDEO_RATE][33];
    getComponentsFromSAng(fielder->onFireFacingAngle, &fielder->xMovementDir, &fielder->zMovementDir);

    fielder->velocityX = fielder->xMovementDir * fielder->currentVelocity;
    fielder->velocityZ = fielder->zMovementDir * fielder->currentVelocity;

    collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
    if (collided != 0) {
        if (collided == 2 && !(scratch.x > 55.0f) && !(scratch.x < -55.0f)) {
            fielder->velocityX = scratch.x - fielder->pos.x;
            fielder->velocityZ = scratch.z - fielder->pos.z;
            fielder->pos.x = scratch.x;
            fielder->pos.z = scratch.z;
        } else {
            fielder->currentVelocity = 0.0f;
            fielder->velocityX = 0.0f;
            fielder->velocityZ = 0.0f;
        }
    } else {
        fielder->pos.x += fielder->velocityX;
        fielder->pos.z += fielder->velocityZ;
    }

    fielder->IntendedLocation.x = fielder->pos.x;
    fielder->IntendedLocation.z = fielder->pos.z;

    if (g_d_GameSettings.minigamesEnabled) {
        idx = fielder->minigamePlayerSlot;
        if (g_Minigame.playerSlots.aiControlledInd[idx] == 0) {
            rumblePlayer(g_Minigame.playerSlots.characterIndex[idx], 0);
        }
    } else {
        if (g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] == 0) {
            rumblePlayer(g_GameLogic.teamFielding, 0);
        }
    }
}

// .text:0x000253A4 size:0x2A4 mapped:0x80664438
int processFielderKnockout(int fielderIndex, sAng knockOutAngle) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE || fielder->clamberStatus != CLAMBER_STATUS_NONE || fielder->wallJumpStatus != WALL_JUMP_STATUS_NONE) {
        return 0;
    }

    fielder->knockOutAngle = knockOutAngle;
    fielder->knockoutStatus = KNOCKOUT_STATUS_SLIDING;
    fielder->knockOutCountUp = 0;
    fielder->knockOutCountDown = specialFielderActionConstants[VIDEO_RATE].knockOutStage1Frames;
    fielder->knockOutVelo = fielderActionConstants[VIDEO_RATE][34];

    if (fielder->catchAnimation == CATCH_ANIMATION_WALL_JUMP || fielder->catchAnimation == CATCH_ANIMATION_CLAMBER) {
        fielder->knockOutVelo = 0.0f;
    }

    if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE) {
        fielder->knockOutVelo = 0.0f;
    }

    if (g_d_GameSettings.minigamesEnabled) {
        if (g_Minigame.playerSlots.aiControlledInd[fielder->minigamePlayerSlot] == 0) {
            rumblePlayer(g_Minigame.playerSlots.characterIndex[fielder->minigamePlayerSlot], 2);
        }
    } else {
        if (!g_GameLogic.teamIsCPU[g_GameLogic.teamFielding]) {
            rumblePlayer(g_GameLogic.teamFielding, 2);
        }
    }

    playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);

    if (g_Ball.fielderWBallIndex == fielderIndex) {
        knockBallLoose(fielderIndex, 1);
        g_FieldingLogic.knockoutFinished = 1;
        g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
    }

    if (fielder->catchAnimation != CATCH_ANIMATION_NONE) {
        finishFielderCatchAnimation(fielderIndex);
    }

    fielder->runningCatchCountDown = 0;
    fielder->isJump = 0;
    fielder->onFire = 0;
    fielder->hitKnockbackCountdown = 0;
#if VERSION >= VERSION_JP // not in the demos
    g_Ball.catchAnimationTotalFrames = 0;
#endif

    return 1;
}

// .text:0x000251E4 size:0x1C0 mapped:0x80664278
void knockOut_setPosAndVelo(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXYZ scratch;
    int collided;

    SATURATING_INCREMENT(fielder->knockOutCountUp);

    fielder->knockOutCountDown--;

    if (fielder->knockoutStatus == KNOCKOUT_STATUS_SLIDING) {
        if (fielder->knockOutCountDown <= 0) {
            fielder->knockoutStatus = KNOCKOUT_STATUS_DOWN;
            fielder->knockOutCountUp = 0;
            fielder->knockOutCountDown = specialFielderActionConstants[VIDEO_RATE].knockOutStage2Frames;
            return;
        }

        fielder->knockOutVelo *= fielderActionConstants[VIDEO_RATE][35];
        fielder->currentVelocity = fielder->knockOutVelo;
        getComponentsFromSAng(fielder->knockOutAngle, &fielder->xMovementDir, &fielder->zMovementDir);

        fielder->velocityX = fielder->xMovementDir * fielder->currentVelocity;
        fielder->velocityZ = fielder->zMovementDir * fielder->currentVelocity;

        collided = updateFielderPosition_checkFielderCollision(fielderIndex, &scratch);
        if (collided != 0) {
            if (collided == 2 && !(scratch.x > 55.0f) && !(scratch.x < -55.0f)) {
                fielder->velocityX = scratch.x - fielder->pos.x;
                fielder->velocityZ = scratch.z - fielder->pos.z;
                fielder->pos.x = scratch.x;
                fielder->pos.z = scratch.z;
            } else {
                fielder->currentVelocity = 0.0f;
                fielder->velocityX = 0.0f;
                fielder->velocityZ = 0.0f;
            }
        } else {
            fielder->pos.x += fielder->velocityX;
            fielder->pos.z += fielder->velocityZ;
        }

        fielder->IntendedLocation.x = fielder->pos.x;
        fielder->IntendedLocation.z = fielder->pos.z;
    } else if (fielder->knockOutCountDown <= 0) {
        fielder->knockoutStatus = KNOCKOUT_STATUS_NONE;
    }
}

