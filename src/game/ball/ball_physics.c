/* The out-of-line dolsqrtf2 copy is not emitted in the original; its
 * _half/_three local statics would otherwise sit at the head of .rodata. */
#define SQRT2_LINKAGE static
#include "game/ball/ball_physics.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/challenge/star_mission_data.h"
#include "game/baserunning/runner.h"
#include "game/fielding/fielder.h"
#include "game/math/vec_math.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/model/model.h"
#include "main/team_management/character_tables.h"
#include "game/math/game_math.h"
#include "Dolphin/rand.h"
#include "game/stadium/sta_c6.h"
#define REP_HEADER_DATA_FN getRepHeaderData_ballPhysics
#include "header_rep_data.h"
#include "game/ball/foul_detection.h"
#include "game/sound/m_sound.h"
#include "game/stadium/stadium_framework.h"
#include "game/stadium/stadium_draw.h"
#include "game/ball/ball_fielder_collision.h"
#include "game/batting/star_swing_peach_daisy.h"
#include "game/math/saturating_increment.h"
#include "game/hud/match_hud_state.h"
#include "game/ball/ball_contact_burst.h"
#include "main/effects/ball_water.h"
#include "main/system/video_rate.h"
#include "game/data_only/gameplay_tables.h"
#include "game/match_setup/match_loading.h"
#include "game/minigame/minigame_tables.h"

// Slow roller: horizontal power below this (HIT_PLAY_TYPE_SLOW_ROLLER).
#define SLOW_ROLLER_MAX_HORIZONTAL_POWER 0x46
// Hang time in frames of a long hit (HIT_PLAY_TYPE_INFIELD_POPUP and DEEP_OUTFIELD).
#define LONG_HANG_TIME_FRAMES 0xB4

static const f32 zeroCoord = 0.0f;
static const f32 mediumHitMaxDistance = 10.0f;
static const f32 deadBallSpeedKept = 0.3f;
static const f32 foulBallStoppedSpeed = 0.05f;
static const f32 fairCallMaxBallHeight = 5.0f;
static const f32 foulLineOffsetBehindHome = -5.0f;
static const f32 rollingBallStoppedSpeed = 0.003f;
static const f32 verySlowHitMaxDistance = 3.5f;
static const f32 slowHitMaxDistance = 8.0f;
static const f32 reallyLargeConst = 100000000.0f;

// .text:0x0001014C size:0x17C
void ballPhysics(void) {
    if (g_Ball.matchFramesAndBallAngle.ballOverWallFrames != 0) {
        SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.ballOverWallFrames);
    }
    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
        SATURATING_INCREMENT(g_Ball.framesSincePickOff);
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
        SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.framesSinceFoulCalled);
    }
    if (g_Ball.framesSinceBallHitWall != 0) {
        SATURATING_INCREMENT(g_Ball.framesSinceBallHitWall);
    }
#if VERSION >= VERSION_JP // the demos have no wait after a plant lets go of the ball
    if (g_Ball.pauseBallMovementWhenInPlant == 0 && g_Ball.frameCountdownAfterLeavingPlant != 0) {
        g_Ball.frameCountdownAfterLeavingPlant--;
    }
#endif
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD || !g_Minigame.TF_ballDespawnedInd) {
        if (g_Ball.groundRuleDoubleInd == 0) {
            if (g_Ball.ballState == BALL_STATE_HELD) {
                updateFrameCountersAndBallPastCoordinatesWhenFielderHoldingBall();
            } else if (g_Ball.framesSinceHit >= 0) {
                liveBallHitPhysics(LIVE_BALL_PHYSICS_FRAME);
            }
        }
    }
    calculateImplicationsOfTheHitTrajectory();
}

// .text:0x00010030 size:0x11C
void updateBallStaticRandomInts(void) {
    s32 mixed;

    mixed = g_Ball.StaticRandomInt1 * rand() * (FrameCountOfEntireGame.frameCount % 10 + 1) + rand() * 16 +
            (FrameCountOfEntireGame.frameCount >> 1) + g_d_GameSettings.FrameCountWhileNotAtMainMenu;
    g_Ball.StaticRandomInt1 = mixed & 0x7FFF;
    mixed = (g_Ball.StaticRandomInt2 + 1) * rand() * (FrameCountOfEntireGame.frameCount % 10 + 1) + rand() * 8 +
            (FrameCountOfEntireGame.frameCount >> 1) + (g_d_GameSettings.FrameCountWhileNotAtMainMenu >> 1);
    g_Ball.StaticRandomInt2 = mixed & 0x7FFF;
}

// .text:0x0000FF98 size:0x98
void updateBallStaticRandomIntsPrePitch(void) {
    s32 mixed;

    mixed = g_Ball.StaticRandomInt2 * g_Ball.StaticRandomInt1 * (FrameCountOfEntireGame.frameCount % 10 + 1) +
            (g_Ball.StaticRandomInt2 << 4) + (FrameCountOfEntireGame.frameCount >> 1) +
            g_d_GameSettings.FrameCountWhileNotAtMainMenu;
    g_Ball.StaticRandomInt1 = mixed & 0x7FFF;
    g_Ball.StaticRandomInt1_prePitch = g_Ball.StaticRandomInt1;
    mixed = g_Ball.StaticRandomInt2 * (g_Ball.StaticRandomInt2 + 1) * (FrameCountOfEntireGame.frameCount % 10 + 1) +
            (g_Ball.StaticRandomInt1 << 3) + (FrameCountOfEntireGame.frameCount >> 1) +
            (g_d_GameSettings.FrameCountWhileNotAtMainMenu >> 1);
    g_Ball.StaticRandomInt2 = mixed & 0x7FFF;
}

// .text:0x0000FF4C size:0x4C
void UpdateRandomInts(void) {
    s32 seed1 = g_Ball.StaticRandomInt1;
    s32 seed2 = g_Ball.StaticRandomInt2;

    g_Ball.StaticRandomInt1 = ((seed1 << 3) + (seed1 >> 1) + (seed1 & 0x505)) & 0x7FFF;
    g_Ball.StaticRandomInt2 = ((seed2 << 3) + (seed2 >> 2) + (seed2 & 0x505)) & 0x7FFF;
}

// .text:0x0000FBA8 size:0x3A4 mapped:0x8064EC3C
void initBallAndGameStateOnLoad(void) {
    s32 i;

    g_Ball.ballPosition.x = fieldingStartingCoords_regular[0].x;
    g_Ball.ballPosition.y = 0.0f;
    g_Ball.ballPosition.z = fieldingStartingCoords_regular[0].z;
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        g_Ball.ballPosition.x = 0.0f;
        g_Ball.ballPosition.z = 0.0f;
        g_Ball.ballPosition.y = 1.0f;
    }
    for (i = 0; i < 60; i++) {
        g_Ball.pastCoordinates[i].x = g_Ball.ballPosition.x;
        g_Ball.pastCoordinates[i].y = g_Ball.ballPosition.y;
        g_Ball.pastCoordinates[i].z = g_Ball.ballPosition.z;
    }

    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].x = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].y = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].z = 0.0f;
    g_Ball.physicsSubstruct.gravity = defaultBallGravity[VIDEO_RATE];
    g_Ball.airResistance = defaultBallAirResistance[VIDEO_RATE];
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    g_Ball.ballState = BALL_STATE_HIT;
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_IN_AIR;
    g_Ball.ballInitialHitDoneInd = 0;
    g_Ball.fieldedTerritory = FIELDED_TERRITORY_UNSET;
    g_Ball.ballStoppingCode1ReallySlow2Stopped = BALL_STOPPING_CODE_MOVING;
    g_Ball.framesSinceHit = -1;
    g_Ball.timeSinceBallPickedUp = -1;
    g_Ball.matchFramesAndBallAngle.unused_framesHeldBeforeThrow = -1;
    g_Ball.framesSinceBallHitGroundOrWasCaught = -1;
    g_Ball.Hit_HorizontalPower = EU_VALUE(150, US_JP_DEMO(0x6E, 0x0F, 0xA0));
    g_Ball.Hit_VerticalAngle = EU_VALUE(320, US_JP_DEMO(0x18D, 0x0E7, 0x24E));
    g_Ball.Hit_HorizontalAngle = EU_VALUE(1024, US_JP_DEMO(0x272, 0x4E9, 0x400));
    g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_NONE;
    g_BallsStrikesOuts.outs = 0;
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        g_Ball.groundYForBounces = bounceGroundHeights[1];
    } else {
        g_Ball.groundYForBounces = bounceGroundHeights[0];
    }

    updateBallStaticRandomInts();
}

// .text:0x0000F9F8 size:0x1B0 mapped:0x8064EA8C
void resetBallToMound(void) {
    s32 i;

    g_Ball.ballPosition.x = fieldingStartingCoords_regular[0].x;
    g_Ball.ballPosition.y = 0.0f;
    g_Ball.ballPosition.z = fieldingStartingCoords_regular[0].z;
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        g_Ball.ballPosition.x = 0.0f;
        g_Ball.ballPosition.z = 0.0f;
        g_Ball.ballPosition.y = 1.0f;
    }
    for (i = 0; i < 60; i++) {
        g_Ball.pastCoordinates[i].x = g_Ball.ballPosition.x;
        g_Ball.pastCoordinates[i].y = g_Ball.ballPosition.y;
        g_Ball.pastCoordinates[i].z = g_Ball.ballPosition.z;
    }
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
}

// .text:0x0000F7B8 size:0x240 mapped:0x8064E84C
void resetInMemBall(void) {
    resetBallToMound();
    updateBallStaticRandomIntsPrePitch();
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
}

// .text:0x0000F578 size:0x240 mapped:0x8064E60C
void resetBallValuesBetweenBatters(void) {
    resetBallToMound();
    updateBallStaticRandomIntsPrePitch();
    g_Ball.deadBallReason = DEAD_BALL_REASON_NONE;
}

// .text:0x0000F1DC size:0x39C mapped:0x8064E270
void setDefaultInMemBall(void) {
    u32 mixed;
    u32 frames;

    resetBallToMound();
    frames = FrameCountOfEntireGame.frameCount;
    mixed = (g_Ball.StaticRandomInt2 << 4) + (frames % 10 + 1) * (g_Ball.StaticRandomInt2 * g_Ball.StaticRandomInt1)
            + (frames >> 1) + g_d_GameSettings.FrameCountWhileNotAtMainMenu;
    g_Ball.StaticRandomInt1 = mixed & 0x7FFF;
    g_Ball.StaticRandomInt2 = ((g_Ball.StaticRandomInt1 << 3)
                               + (frames % 10 + 1) * (g_Ball.StaticRandomInt2 * (g_Ball.StaticRandomInt2 + 1))
                               + (frames >> 1)
                               + (g_d_GameSettings.FrameCountWhileNotAtMainMenu >> 1))
                              & 0x7FFF;
    g_Ball.StaticRandomInt1_prePitch = g_Ball.StaticRandomInt1;
    g_Ball.framesSinceHit = -1;
    g_Ball.physicsSubstruct.gravity = defaultBallGravity[VIDEO_RATE];
    g_Ball.framesSinceThrowStarted = -1;
    g_Ball.pitchHangtimeCounter = -1;
    g_Ball.postPitchResultCounter = -1;
    g_Ball.framesSinceBallHitGroundOrWasCaught = -1;
    g_Ball.framesSinceLastBounce = -1;
    g_Ball.framesSincePickOff = -1;
    g_Ball.ballHitGrroundDistanceFromHome = 0.0f;
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_IN_AIR;
    g_Ball.ballInitialHitDoneInd = 0;
    g_Ball.fieldedTerritory = FIELDED_TERRITORY_UNSET;
    g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_NOT_FOUL;
    g_Ball.unused_fairFoulOverride = 0;
    g_Ball.ballState = BALL_STATE_HIT;
    g_Ball.fielderAboutToGetBall_hasBall = -1;
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    g_Ball.maxYOfHit = 0.0f;
    g_Ball.deadBallReason = DEAD_BALL_REASON_NONE;
    g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
    g_Ball.deadBallRBIsAddedInd = 0;
    g_Ball.baseBallAndFielderAreOn = -1;
    g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    g_Ball.ballIsLooseInd_unused = 0;
    g_Ball.homeRunClassification = HOME_RUN_CLASSIFICATION_NONE;
    g_Ball.lineDriveThroughPitcherInd = 0;
    g_Ball.hitWallInd = 0;
    g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_NONE;
    g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_NONE;
    g_Ball.fielderWhoGotFirstOut = FIELDING_POSITION_NONE;
    g_Ball.throwingFielder = FIELDING_POSITION_NONE;
    g_Ball.buntInd = 0;
    g_Ball.foulBuntStrikeoutInd = 0;
    g_Ball.timeSinceBallPickedUp = -1;
    g_Ball.matchFramesAndBallAngle.unused_framesHeldBeforeThrow = -1;
    g_Ball.groundRuleDoubleInd = 0;
    g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames = 0;
    g_Ball.numberOfThrowsDuringPlay = 0;
    g_Ball.framesOnGroundUntilPickedUp = 0;
    g_Ball.numFieldersWhoHandledBallDuringPlay = 0;
    g_Ball.numThrowsDuringPlay = 0;
    g_Ball.bobbleLocation_1fair_2foul = BOBBLE_LOCATION_NONE;
    g_Ball.matchFramesAndBallAngle.ballAndFielderOnBaseFrames = 0;
    g_Ball.homeRunInd = 0;
    g_Ball.matchFramesAndBallAngle.ballOverWallFrames = 0;
    g_Ball.ballZoneWhenCaught = -1;
    g_Ball.unused_fieldersHoldStillCode = 0;
    g_Ball.matchFramesAndBallAngle.framesSinceFoulCalled = 0;
    g_Ball.wallHitCount = 0;
    g_Ball.landingSpotZoneAwayFromHome = BALL_ZONE_IF_GRASS;
    g_Ball.ballZoneAwayFromHome = BALL_ZONE_IF_GRASS;
    g_Ball.looseThrowState = LOOSE_THROW_STATE_NONE;
    g_Ball.hitHeightAt33m = -1.0f;
    g_Ball.looseBall_5FrameCountdown = 0;
    g_Ball.ballIsRollingIndicator = 0;
    g_Ball.ballPickedUpCaught.x = 0.0f;
    g_Ball.ballPickedUpCaught.z = 0.0f;
    g_Ball.matchFramesAndBallAngle.framesOnGround = 0;
    g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
    g_Ball.hardHitIndicator = 0;
    g_Ball.ballEnergy = 0.0f;
    g_Ball.framesSinceBallHitWall = 0;
    g_Ball.hittingAddedGravityFactor = 0.0f;
    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
    g_Ball.currentStarSwing2 = CAPTAIN_STAR_TYPE_NONE;
    g_Ball.knockoutProcessedFlag = 0;
    g_Ball.bODQualifyingHitInd = 0;
    g_Ball.IsAntichemistryThrow = 0;
    g_Ball.warioWaluGarlicIsActive = 0;
    g_Ball.matchFramesAndBallAngle.garlicHitFramesSinceSplit = 0;
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
    g_Ball.autoFielderAvoidDropSpotForPeachesStarHit = 0;
#endif
    g_Ball.fielderActionOccuring = 0;
    g_Ball.catchAnimationTotalFrames = 0;
    g_Ball.always1_ballWillHitWallInd = 1;
    g_Ball.hitStadiumObjectInd = 0;
    g_Ball.hitNoteBlockInd = 0;
    g_Ball.pauseBallMovementWhenInPlant = 0;
    g_Ball.ballCughtByPlantInd = 0;
}

// Calls a foul: adds a strike, up to two, or strikes the batter out on a foul bunt.
static inline void recordFoulBall(void) {
#if VERSION >= VERSION_JP // the demos show the foul text even when a foul bunt is the third strike
    BOOL runnerWasOut;
#endif

    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_FOUL;
    g_Ball.ballInitialHitDoneInd = 1;
#if VERSION >= VERSION_JP // the demos don't look at the foul bunt strikeout
    runnerWasOut = FALSE;
#endif
    if (g_FieldingLogic.hasProcessedFoulBall != 1) {
        g_FieldingLogic.hasProcessedFoulBall = 1;
        g_BallsStrikesOuts.strikes++;
#if VERSION < VERSION_JP // the demos show the foul text before they look for a strikeout
        QueueTextToDisplay(HUD_BANNER_FOUL, 0);
#endif
        if (g_BallsStrikesOuts.strikes >= STRIKES_PER_OUT) {
            if (g_Ball.buntInd != 0) {
                g_Ball.foulBuntStrikeoutInd = 1;
                running_recordOut(0);
#if VERSION >= VERSION_JP // the demos don't look at the foul bunt strikeout
                runnerWasOut = TRUE;
#endif
            } else {
                g_BallsStrikesOuts.strikes = 2;
            }
        }
#if VERSION >= VERSION_JP // the demos have already shown the foul text
        if (runnerWasOut == 0) {
            QueueTextToDisplay(HUD_BANNER_FOUL, 0);
        }
#endif
    }
}

static inline void deadBallFoul(void) {
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        g_Ball.deadBallReason = DEAD_BALL_REASON_FOUL_BALL;
        g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
        g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
        g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
        recordFoulBall();
    }
}

static inline void deadBallHomeRun(void) {
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
        g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
        g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
        g_Ball.deadBallReason = DEAD_BALL_REASON_HOME_RUN;
        g_Ball.matchFramesAndBallAngle.ballOverWallFrames = 1;
        g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
        g_Ball.ballInitialHitDoneInd = 1;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            QueueTextToDisplay(HUD_BANNER_HOME_RUN, 0);
        }
    }
}

// .text:0x0000EE4C size:0x390 mapped:0x8064DEE0
void setLiveBallVariablesAfterContact(void) {
    f32 magnitude;
    f32 dirX;
    f32 dirZ;
    s32 i;

    g_Ball.offsetWhilePickedUpHistory[0].x = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].y = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].z = 0.0f;
    g_Ball.framesSinceHit = 0;
    g_Ball.framesSinceThrowStarted = -1;
    g_Ball.framesSinceBallHitGroundOrWasCaught = -1;
    g_Ball.framesSinceLastBounce = -1;
    g_Ball.ballHitGrroundDistanceFromHome = 0.0f;
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_IN_AIR;
    g_Ball.ballInitialHitDoneInd = 0;
    g_Ball.fieldedTerritory = FIELDED_TERRITORY_UNSET;
    g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_NOT_FOUL;
    g_Ball.ballState = BALL_STATE_HIT;
    g_Ball.fielderAboutToGetBall_hasBall = -1;
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    g_Ball.maxYOfHit = 0.0f;
    g_Ball.deadBallReason = DEAD_BALL_REASON_NONE;
    g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
    g_Ball.deadBallRBIsAddedInd = 0;
    g_Ball.baseBallAndFielderAreOn = -1;
    g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    g_Ball.ballIsLooseInd_unused = 0;
    g_Ball.homeRunClassification = HOME_RUN_CLASSIFICATION_NONE;
    g_Ball.lineDriveThroughPitcherInd = 0;
    g_Ball.hitWallInd = 0;
    g_Ball.wallHitCount = 0;
    g_Ball.timeSinceBallPickedUp = -1;
    g_Ball.matchFramesAndBallAngle.unused_framesHeldBeforeThrow = -1;
    g_Ball.groundRuleDoubleInd = 0;
    g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames = 0;
    g_Ball.numberOfThrowsDuringPlay = 0;
    g_Ball.ballZoneWhenCaught = -1;

    if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WARIO || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WALUIGI) {
        g_Ball.warioStarHitCoords[0].x = g_Ball.ballPosition.x;
        g_Ball.warioStarHitCoords[0].y = g_Ball.ballPosition.y;
        g_Ball.warioStarHitCoords[0].z = g_Ball.ballPosition.z;
        g_Ball.warioStarHitCoords[1].x = g_Ball.ballPosition.x;
        g_Ball.warioStarHitCoords[1].y = g_Ball.ballPosition.y;
        g_Ball.warioStarHitCoords[1].z = g_Ball.ballPosition.z;
        g_Ball.warioStarHitCoords[2].x = g_Ball.ballPosition.x;
        g_Ball.warioStarHitCoords[2].y = g_Ball.ballPosition.y;
        g_Ball.warioStarHitCoords[2].z = g_Ball.ballPosition.z;
        for (i = 0; i < 10; i++) {
            g_Ball.warioStarHitCoords[i + 3].x = g_Ball.ballPosition.x;
            g_Ball.warioStarHitCoords[i + 3].y = g_Ball.ballPosition.y;
            g_Ball.warioStarHitCoords[i + 3].z = g_Ball.ballPosition.z;
        }
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
        if (g_Batter.buntStatus != BUNT_STATUS_NONE) {
            g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL_BUNT;
        }
        if (g_Ball.bODQualifyingHitInd != 0) {
            for (i = 0; i < 360; i += 5) {
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].dist > 80.0f) {
                    s16 angle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x,
                                                              g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z);

                    if (angle > 0x240 && angle < 0x5C0) {
                        g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_HOME_RUN;
                    }
                    break;
                }
            }
        }
    } else {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
            if (g_Batter.buntStatus != BUNT_STATUS_NONE) {
                g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL_BUNT;
            }
        }
        estimateAndSetFutureCoords(FUTURE_COORDS_MODE_AT_CONTACT);
        classifyHit();
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
        if (g_Ball.autoFielderAvoidDropSpotForPeachesStarHit != 0) {
            if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_PEACH) {
                magnitude = RandomF32_Game_Range(fielderActionConstants[VIDEO_RATE][39], fielderActionConstants[VIDEO_RATE][40]);
            } else {
                magnitude = RandomF32_Game_Range(fielderActionConstants[VIDEO_RATE][41], fielderActionConstants[VIDEO_RATE][42]);
            }
            getComponentsFromSAng(RandomInt_Game(ANGLE4K(360)), &dirX, &dirZ);
            g_Ball.peachDaisyStarHitFielderLoc.x =
                dirX * magnitude + g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            g_Ball.peachDaisyStarHitFielderLoc.z =
                dirZ * magnitude + g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        }
#endif
    }
}

static inline int findClosestFutureFrame(f32 x, f32 z, int maxFrame, int step) {
    f32 bestSqDist = reallyLargeConst;
    int frame;
    int bestFrame;

    bestFrame = -1;
    frame = 0;
    while (frame < maxFrame) {
        f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - x;
        f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - z;
        f32 sqDist = dx * dx + dz * dz;
        if (sqDist < bestSqDist) {
            bestSqDist = sqDist;
            bestFrame = frame;
            frame += step;
        } else {
            break;
        }
    }
    if (bestFrame < 0) {
        return -1;
    }
    return bestFrame;
}

// offset: how far the ball lands inside the nearer foul line, negative in foul ground.
static inline void setHowFoulFromOffset(f32 offset) {
    if (offset < -20.0f) {
        g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_FAR;
    } else if (offset < -10.0f) {
        g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_CLEARLY;
    } else if (offset < -5.0f) {
        g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_SLIGHTLY;
    } else {
        g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_NOT_FOUL;
    }
}

// .text:0x0000E2D4 size:0xB78 mapped:0x8064D368
void calculateImplicationsOfTheHitTrajectory(void) {
    int i;

    g_Ball.ballAngleFromHome =
        calculateAngleFromCoordinates(g_Ball.ballPosition.x, g_Ball.ballPosition.z);

    updateBallGroundSpeedAndStopState();

    g_Ball.ballTravelAngle =
        calculateAngleFromCoordinates(g_Ball.physicsSubstruct.velocity.x, g_Ball.physicsSubstruct.velocity.z);
    g_Ball.ballZoneAwayFromHome = setZoneAwayFromHome(g_Ball.ballPosition.x, g_Ball.ballPosition.z);

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.framesSinceHit < 10) {
        g_Ball.landingSpotZoneAwayFromHome = setZoneAwayFromHome(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                                 g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
    }

    for (i = 1; i < 4; i++) {
        f32 dx = base_MoundCoordinates[i].x - g_Ball.ballPosition.x;
        f32 dz = base_MoundCoordinates[i].z - g_Ball.ballPosition.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;

        g_Ball.ballDistanceFromBase[i] = dolsqrtf2(sqx + sqz);
    }
    g_Ball.ballDistanceFromBase[0] = g_Ball.ballDistanceFromHome;
    {
        f32 dx = base_MoundCoordinates[COVER_LOCATION_MOUND].x - g_Ball.ballPosition.x;
        f32 dz = base_MoundCoordinates[COVER_LOCATION_MOUND].z - g_Ball.ballPosition.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;

        g_Ball.distLandingSpotToMound = dolsqrtf2(sqx + sqz);
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        f32 offset;
        f32 x;

        x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        if (x > 0.0f) {
            offset = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z - x;
        } else {
            offset = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z + x;
        }
        setHowFoulFromOffset(offset);

        if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 110.0f) {
            x = g_Ball.ballWillHitWallPos.x;
            if (x < 0.0f) {
                x = -x;
            }
            offset = g_Ball.ballWillHitWallPos.z - x;
            setHowFoulFromOffset(offset);
        }

        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_NOT_FOUL;
        }
    }

    if (g_Ball.ballState != BALL_STATE_HELD) {
        g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
        g_Ball.unused_always_neg1 = -1;
        g_Ball.baseBallAndFielderAreOn = -1;
    }

    if (g_Ball.fielderAboutToGetBall_hasBall >= 0) {
        g_Ball.ballIsLooseInd_unused = 0;
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_FieldingLogic.infieldFlyIndicator == 0 &&
        g_Ball.currentStarSwing2 == 0 && g_Ball.buntInd == 0 && g_Ball.hangtimeOfHit >= 0x78 &&
        g_Ball.maxYOfHit > 10.0f && g_BallsStrikesOuts.storedOuts < 2 && g_Ball.howFoulTheBallWillBe < HOW_FOUL_BALL_FAR &&
        g_Ball.framesSinceHit == 0x3C && g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
        f32 dx = base_MoundCoordinates[COVER_LOCATION_MOUND].x - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        f32 dz = base_MoundCoordinates[COVER_LOCATION_MOUND].z - g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;

        if (dolsqrtf2(sqx + sqz) < 30.0f &&
            ((!(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z <
                g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x - 5.0f) &&
              !(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z <
                -g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x - 5.0f)) ||
             (g_Ball.Hit_HorizontalAngle >= 0x220 && g_Ball.Hit_HorizontalAngle <= 0x5E0)) &&
            (g_RunningLogic.runnersOnFieldMask & 0x110) == 0x110) {
            g_FieldingLogic.infieldFlyIndicator = 1;
        }
    }

    if (g_FieldingLogic.infieldFlyIndicator != 0 && g_Ball.framesSinceHit == 0x3C) {
        QueueTextToDisplay(HUD_BANNER_INFIELD_FLY, 0);
    }

    estimateWhereBallWillHitWall(0);

    if (g_Ball.wallHitCount >= 2) {
        g_Ball.groundRuleDoubleInd = 1;
    }

    if (g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames != 0) {
        SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames);
        if (g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames >= 0x78 ||
            g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED ||
            g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
            g_Ball.matchFramesAndBallAngle.always0_pickupDelayFrames = 0;
        }
    }

    g_Ball.throwHasLastedEstimatedNOfFrames = 0;
    if (g_Ball.ballOnMoundInd != 0 && g_Ball.ballState == BALL_STATE_THROWN) {
        int frame;

        frame = findClosestFutureFrame(g_Ball.throwTarget.x, g_Ball.throwTarget.z, 300, 2);
        if (frame == -1) {
            g_Ball.throwHasLastedEstimatedNOfFrames = 1;
        } else {
            g_Ball.framesUntilThrowReachesDest = frame;
        }
    }

    if (g_Ball.baseBallAndFielderAreOn >= 0) {
        SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.ballAndFielderOnBaseFrames);
    } else {
        g_Ball.matchFramesAndBallAngle.ballAndFielderOnBaseFrames = 0;
    }

    fielding_setHeldBallOffset();

    if (g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0) {
        g_Ball.ballEnergy *= ballEnergyKnockbackBobbleFactors[VIDEO_RATE][1];
        if (g_Ball.framesSinceLastBounce == 1) {
            g_Ball.ballEnergy *= ballEnergyKnockbackBobbleFactors[VIDEO_RATE][2];
        }
        if (g_Ball.ballEnergy < ballEnergyKnockbackBobbleFactors[VIDEO_RATE][0]) {
            g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
            g_Ball.ballEnergy = 0.0f;
        }
    }
}

// .text:0x0000DC48 size:0x68C mapped:0x8064CCDC
void estimateWhereBallWillHitWall(BOOL useBallPitcherStart) {
    VecSrcDst ray;
    CollisionStruct hit;
    BALL_COLLISION_TYPE type;
    int i;
    int j;
    int k;

    if (useBallPitcherStart) {
        ray.src.x = g_Pitcher.hitEstimateStartPos.x;
        ray.src.y = -0.5f;
        ray.src.z = g_Pitcher.hitEstimateStartPos.z;
        if (0.0f == g_Ball.physicsSubstruct.futureCoordsAndDist[60].dist) {
            ray.dst.x = 200.0f * g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
            ray.dst.y = -0.5f;
            ray.dst.z = 200.0f * g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
        } else {
            ray.dst.x = 200.0f * (g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x
                                   / g_Ball.physicsSubstruct.futureCoordsAndDist[60].dist);
            ray.dst.y = -0.5f;
            ray.dst.z = 200.0f * (g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z
                                   / g_Ball.physicsSubstruct.futureCoordsAndDist[60].dist);
        }
    } else {
        ray.src.x = g_Ball.ballPosition.x;
        ray.src.y = -0.5f;
        ray.src.z = g_Ball.ballPosition.z;
        ray.dst.x = 200.0f * g_Ball.ballVelocityPercent.x + g_Ball.ballPosition.x;
        ray.dst.y = -0.5f;
        ray.dst.z = 200.0f * g_Ball.ballVelocityPercent.z + g_Ball.ballPosition.z;
    }

    if (ray.src.x == ray.dst.x && ray.src.z == ray.dst.z) {
        ray.dst.z = 10.0f + ray.src.z;
    }

    type = checkCollision(&ray, &hit, 0, 0) & BALL_COLLISION_KIND_MASK;
    g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;

    if (type == BALL_COLLISION_TYPE_WALL || type == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
        f32 len;

        g_Ball.ballWillHitWallPos.x = hit.position.x;
        g_Ball.ballWillHitWallPos.z = hit.position.z;
        g_Ball.wallAndBallIntersectionDistFromHome = VEC_LENGTH_XZ(&g_Ball.ballWillHitWallPos);

        len = (0.0f == VEC_LENGTH_XZ(&hit.normal)) ? 1.0f : VEC_LENGTH_XZ(&hit.normal);

        g_Ball.always1_ballWillHitWallInd = 1;
        g_Ball.hitWallNormalX = hit.normal.x / len;
        g_Ball.hitWallNormalZ = hit.normal.z / len;
        g_Ball.physicsSubstruct.throwYAtSelectedFuturePoint = 0.0f;
        g_Ball.frameBallWillHitWall = -1;

        for (i = 0; i < 360; i += 10) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].dist > g_Ball.wallAndBallIntersectionDistFromHome) {
                j = i - 9;
                for (k = 0; k < 10; k++, j++) {
                    if (g_Ball.physicsSubstruct.futureCoordsAndDist[j].dist
                        > g_Ball.wallAndBallIntersectionDistFromHome) {
                        g_Ball.physicsSubstruct.throwYAtSelectedFuturePoint =
                            g_Ball.physicsSubstruct.futureCoordsAndDist[j].pos.y;
                        g_Ball.frameBallWillHitWall = j;
                        i = 360;
                        break;
                    }
                }
            }
        }

        if (g_Ball.Hit_HorizontalAngle >= ANGLE4K(45) && g_Ball.Hit_HorizontalAngle <= ANGLE4K(135)
            && g_Ball.hitStadiumObjectInd == 0) {
            if (((20.0f + g_Ball.wallAndBallIntersectionDistFromHome
                      < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome
                  && g_Ball.Hit_VerticalAngle > 300)
                 || g_Ball.physicsSubstruct.hitLandingSpotDistFromHome >= 140.0f)
                && g_Ball.physicsSubstruct.throwYAtSelectedFuturePoint >= 8.0f
                && (g_Ball.ballWillHitWallPos.x < 0.0f ? -g_Ball.ballWillHitWallPos.x : g_Ball.ballWillHitWallPos.x)
                       < g_Ball.ballWillHitWallPos.z) {
                g_Ball.wallClearanceLevel = WALL_CLEARANCE_FAR;
            } else if (20.0f + g_Ball.wallAndBallIntersectionDistFromHome
                       < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome) {
                g_Ball.wallClearanceLevel = WALL_CLEARANCE_CLEARS;
            } else if (10.0f + g_Ball.wallAndBallIntersectionDistFromHome
                           < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome
                       && g_Ball.Hit_VerticalAngle > 300) {
                g_Ball.wallClearanceLevel = WALL_CLEARANCE_CLEARS;
            } else if (1.0f + g_Ball.wallAndBallIntersectionDistFromHome
                       < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome) {
                g_Ball.wallClearanceLevel = WALL_CLEARANCE_BARELY;
            }
        }
    } else {
        g_Ball.wallAndBallIntersectionDistFromHome = 999.9f;
        g_Ball.physicsSubstruct.throwYAtSelectedFuturePoint = 0.0f;
        g_Ball.frameBallWillHitWall = -1;
    }
}

// .text:0x0000DBD0 size:0x78 mapped:0x8064CC64
void adjustVeloByAirResistance(void) {
    f32 factor = 1.0f - (f32)g_Ball.airResistance / 10000.0f;
    g_Ball.physicsSubstruct.velocity.x *= factor;
    g_Ball.physicsSubstruct.velocity.y *= factor;
    g_Ball.physicsSubstruct.velocity.z *= factor;
}

// .text:0x0000D9EC size:0x1E4 mapped:0x8064CA80
void updateBallGroundSpeedAndStopState(void) {
    g_Ball.ballVelocity = VEC_LENGTH_XZ(&g_Ball.physicsSubstruct.velocity);
    g_Ball.ballStoppingCode1ReallySlow2Stopped = BALL_STOPPING_CODE_MOVING;
    if (g_Ball.ballVelocity != 0.0f) {
        g_Ball.ballVelocityPercent.x = g_Ball.physicsSubstruct.velocity.x / g_Ball.ballVelocity;
        g_Ball.ballVelocityPercent.z = g_Ball.physicsSubstruct.velocity.z / g_Ball.ballVelocity;
    }

    if (g_Ball.ballVelocity <= 0.1f && g_Ball.ballPosition.y <= 0.08f
        && g_Ball.physicsSubstruct.velocity.y < 0.01f && g_Ball.physicsSubstruct.velocity.y > -0.01f) {
        if (g_Ball.ballVelocity < 0.005f) {
            g_Ball.ballStoppingCode1ReallySlow2Stopped = BALL_STOPPING_CODE_STOPPED;
            g_Ball.physicsSubstruct.velocity.x = 0.0f;
            g_Ball.physicsSubstruct.velocity.z = 0.0f;
            g_Ball.ballVelocity = 0.0f;
        } else {
            g_Ball.ballStoppingCode1ReallySlow2Stopped = BALL_STOPPING_CODE_REALLY_SLOW;
        }
    }
}

// .text:0x0000CE28 size:0xBC4 mapped:0x8064BEBC
void estimateAndSetFutureCoords(int mode) {
    f32 x, y, z;
    f32 xVel, yVel, zVel;
    f32 xAccel, yAccel, zAccel;
    Vec previous;
    f32 airRes;
    f32 t;
    f32 remaining;
    s32 kind;
    E(u8, GAME_TYPE) gameMode;
    int counter = 1;
    int framesOnGround = 0;
    BOOL hitApex = FALSE;
    BOOL hitGround = FALSE;
    u8 notMoving = FALSE;
    u8 secondPass = FALSE;

    for (;;) {
        if (mode == FUTURE_COORDS_MODE_IN_FLIGHT) {
            framesOnGround = g_Ball.framesOnGroundUntilPickedUp;
        }
        if (mode == FUTURE_COORDS_MODE_PREDICTED_SWING) {
            x = g_Pitcher.hitEstimateStartPos.x;
            y = g_Pitcher.hitEstimateStartPos.y;
            z = g_Pitcher.hitEstimateStartPos.z;
        } else if (g_Ball.warioWaluGarlicIsActive) {
            if (secondPass) {
                x = g_Ball.warioStarHitCoords[2].x;
                y = g_Ball.warioStarHitCoords[2].y;
                z = g_Ball.warioStarHitCoords[2].z;
            } else {
                x = g_Ball.warioStarHitCoords[1].x;
                y = g_Ball.warioStarHitCoords[1].y;
                z = g_Ball.warioStarHitCoords[1].z;
            }
        } else {
            x = g_Ball.ballPosition.x;
            y = g_Ball.ballPosition.y;
            z = g_Ball.ballPosition.z;
        }

        if (g_Ball.warioWaluGarlicIsActive) {
            if (secondPass) {
                xVel = g_Ball.warioStarHitCoords[14].x;
                yVel = g_Ball.warioStarHitCoords[14].y;
                zVel = g_Ball.warioStarHitCoords[14].z;
            } else {
                xVel = g_Ball.warioStarHitCoords[13].x;
                yVel = g_Ball.warioStarHitCoords[13].y;
                zVel = g_Ball.warioStarHitCoords[13].z;
            }
        } else {
            xVel = g_Ball.physicsSubstruct.velocity.x;
            yVel = g_Ball.physicsSubstruct.velocity.y;
            zVel = g_Ball.physicsSubstruct.velocity.z;
        }
        xAccel = g_Ball.physicsSubstruct.acceleration.x;
        yAccel = g_Ball.physicsSubstruct.acceleration.y;
        zAccel = g_Ball.physicsSubstruct.acceleration.z;
        airRes = 1.0f - g_Ball.airResistance / 10000.0f;
        if (!secondPass) {
            g_Ball.physicsSubstruct.futureCoordsAndDist[0].pos.x = x;
            g_Ball.physicsSubstruct.futureCoordsAndDist[0].pos.y = y;
            g_Ball.physicsSubstruct.futureCoordsAndDist[0].pos.z = z;
            g_Ball.physicsSubstruct.futureCoordsAndDist[counter].dist =
                VEC_LENGTH_XZ(&g_Ball.physicsSubstruct.futureCoordsAndDist[0].pos);
            if (g_Ball.physicsSubstruct.velocity.x == 0.0f && g_Ball.physicsSubstruct.velocity.y == 0.0f &&
                g_Ball.physicsSubstruct.velocity.z == 0.0f) {
                notMoving = TRUE;
            }
            if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
                hitGround = TRUE;
            }
        }
        do {
            previous.x = x;
            previous.y = y;
            previous.z = z;
            yVel -= g_Ball.physicsSubstruct.gravity;
            if (!hitApex && !hitGround && yVel < 0.0f) {
                if (g_Ball.maxYOfHit < y) {
                    g_Ball.maxYOfHit = y;
                }
                hitApex = TRUE;
            }
            yVel *= airRes;
            xVel *= airRes;
            zVel *= airRes;
            yVel += yAccel;
            xVel += xAccel;
            zVel += zAccel;
            y += yVel;
            x += xVel;
            z += zVel;

            if (y < g_Ball.groundYForBounces) {
                t = previous.y - y;
                t = (previous.y - g_Ball.groundYForBounces) / t;
                x = t * (x - previous.x) + previous.x;
                z = t * (z - previous.z) + previous.z;
                remaining = 1.0f - t;
                yVel = -yVel;
                if (secondPass) {
                    g_Ball.peachDaisyStarHitFielderLoc.x = x;
                    g_Ball.peachDaisyStarHitFielderLoc.z = z;
                    return;
                }
                if (!hitGround) {
                    g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x = x;
                    g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z = z;
                    g_Ball.landingSpotAngle = calculateAngleFromCoordinates(x, z);
                    if (mode == FUTURE_COORDS_MODE_AT_CONTACT) {
                        g_Ball.landingSpotLocation.x = x;
                        g_Ball.landingSpotLocation.z = z;
                    } else if (mode == FUTURE_COORDS_MODE_IN_FLIGHT && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                        g_Ball.landingSpotLocation.x = x;
                        g_Ball.landingSpotLocation.z = z;
                    }
                    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                        g_Ball.hangtimeOfHit = counter + g_Ball.framesSinceHit;
                    }
                    hitGround = TRUE;
                    g_Ball.framesUntilBallHitsGround = counter;
                    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                        xVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].x1stBounceSpeedKept;
                        zVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].x1stBounceSpeedKept;
                        kind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
                        gameMode = g_d_GameSettings.GameModeSelected;
                        if (gameMode == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                            yVel *= toyFieldPadBounceConstants.y1stBounceSpeedKept;
                        } else {
                            yVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].y1stBounceSpeedKept;
                        }
                        if (!notMoving && yVel < rollStartMaxBounceVelocity[VIDEO_RATE] && 0 >= (int)rollStartMinBounceFrames) {
                            notMoving = TRUE;
                        }
                        if (notMoving) {
                            yVel = 0.0f;
                        }
                    } else {
                        kind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
                        gameMode = g_d_GameSettings.GameModeSelected;
                        if (gameMode == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                            if (framesOnGround == 0) {
                                yVel *= toyFieldPadBounceConstants.y1stBounceSpeedKept;
                            } else {
                                yVel *= toyFieldPadBounceConstants.yOtherBouncesSpeedKept;
                            }
                        } else if (framesOnGround == 0) {
                            yVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].y1stBounceSpeedKept;
                        } else {
                            yVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].yOtherBouncesSpeedKept;
                        }
                        if (!notMoving && yVel < rollStartMaxBounceVelocity[VIDEO_RATE] && framesOnGround >= rollStartMinBounceFrames) {
                            notMoving = TRUE;
                        }
                        if (notMoving) {
                            yVel = 0.0f;
                        }
                        if (gameMode == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                            if (notMoving) {
                                xVel *= toyFieldPadBounceConstants.rollingSpeedKept;
                                zVel *= toyFieldPadBounceConstants.rollingSpeedKept;
                            } else {
                                xVel *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                                zVel *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                            }
                        } else if (notMoving) {
                            xVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                            zVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                        } else {
                            xVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                            zVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                        }
                    }
                } else {
                    kind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
                    gameMode = g_d_GameSettings.GameModeSelected;
                    if (gameMode == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                        if (framesOnGround == 0) {
                            yVel *= toyFieldPadBounceConstants.y1stBounceSpeedKept;
                        } else {
                            yVel *= toyFieldPadBounceConstants.yOtherBouncesSpeedKept;
                        }
                    } else if (framesOnGround == 0) {
                        yVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].y1stBounceSpeedKept;
                    } else {
                        yVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].yOtherBouncesSpeedKept;
                    }
                    if (!notMoving && yVel < rollStartMaxBounceVelocity[VIDEO_RATE] && framesOnGround >= rollStartMinBounceFrames) {
                        notMoving = TRUE;
                    }
                    if (notMoving) {
                        yVel = 0.0f;
                    }
                    if (gameMode == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                        if (notMoving) {
                            xVel *= toyFieldPadBounceConstants.rollingSpeedKept;
                            zVel *= toyFieldPadBounceConstants.rollingSpeedKept;
                        } else {
                            xVel *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                            zVel *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                        }
                    } else if (notMoving) {
                        xVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                        zVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                    } else {
                        xVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                        zVel *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                    }
                }
                framesOnGround++;
                x = xVel * remaining + x;
                z = zVel * remaining + z;
                xAccel *= 0.5f;
                zAccel *= 0.5f;
                y = yVel * remaining + (0.005f + g_Ball.groundYForBounces);
            }
            if (counter < 360 && !secondPass) {
                g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.x = x;
                g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.y = y;
                g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.z = z;
                g_Ball.physicsSubstruct.futureCoordsAndDist[counter].dist =
                    SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.x) +
                    SQ(g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.z);
                if (mode == FUTURE_COORDS_MODE_AT_CONTACT && g_Ball.hitHeightAt33m < 0.0f &&
                    g_Ball.physicsSubstruct.futureCoordsAndDist[counter].dist > 1089.0f) {
                    g_Ball.hitHeightAt33m = g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.y;
                }
            }
            counter++;
        } while (!hitGround || counter < 360);
        for (counter = 0; counter < 360; counter++) {
            g_Ball.physicsSubstruct.futureCoordsAndDist[counter].dist =
                dolsqrtf2(g_Ball.physicsSubstruct.futureCoordsAndDist[counter].dist);
        }
        if (mode == FUTURE_COORDS_MODE_AT_CONTACT && g_Ball.hitHeightAt33m < 0.0f) {
            g_Ball.hitHeightAt33m = 0.0f;
        }
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            g_Ball.physicsSubstruct.hitLandingSpotDistFromHome =
                VEC_LENGTH_XZ(&g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot);
            if (mode == FUTURE_COORDS_MODE_PREDICTED_SWING) {
                estimateWhereBallWillHitWall(TRUE);
            }
            if (g_Ball.framesUntilBallHitsGround < 360) {
                for (counter = g_Ball.framesUntilBallHitsGround; counter > 0; counter--) {
                    if (g_Ball.physicsSubstruct.futureCoordsAndDist[counter].pos.y > 1.3f) {
                        g_Ball.unused_frameHitGetsAboveY_1_3 = counter;
                        break;
                    }
                }
                if (counter == 0) {
                    g_Ball.unused_frameHitGetsAboveY_1_3 = -1;
                }
            } else {
                g_Ball.unused_frameHitGetsAboveY_1_3 = 0;
            }
        }
        if (mode == FUTURE_COORDS_MODE_PREDICTED_SWING) {
            classifyHit();
        }

        if (g_Ball.warioWaluGarlicIsActive && g_Ball.matchFramesAndBallAngle.garlicHitFramesSinceSplit == 1) {
            hitApex = FALSE;
            hitGround = FALSE;
            notMoving = FALSE;
            secondPass = TRUE;
        } else {
            break;
        }
    }
}

// .text:0x0000C9F4 size:0x434 mapped:0x8064BA88
void updateFrameCountersAndBallPastCoordinatesWhenFielderHoldingBall(void) {
    s32 i;
    s16 fielderIdx;

    SATURATING_INCREMENT(g_Ball.framesSinceHit);
    SATURATING_INCREMENT(g_Ball.timeSinceBallPickedUp);
    if (g_Ball.framesSinceBallHitGroundOrWasCaught == -1) {
        g_Ball.framesSinceBallHitGroundOrWasCaught = 1;
    } else SATURATING_INCREMENT(g_Ball.framesSinceBallHitGroundOrWasCaught);

    for (i = 59; i > 0; i--) {
        g_Ball.pastCoordinates[i].x = g_Ball.pastCoordinates[i - 1].x;
        g_Ball.pastCoordinates[i].y = g_Ball.pastCoordinates[i - 1].y;
        g_Ball.pastCoordinates[i].z = g_Ball.pastCoordinates[i - 1].z;
    }

    if (g_Ball.catchAnimationTotalFrames != 0 || g_Ball.fielderActionOccuring != 0) {
        g_Ball.pastCoordinates[0].x = g_Ball.fielderActionCatchCoords.x;
        g_Ball.pastCoordinates[0].y = g_Ball.fielderActionCatchCoords.y;
        g_Ball.pastCoordinates[0].z = g_Ball.fielderActionCatchCoords.z;
    } else {
        g_Ball.pastCoordinates[0].x = g_Ball.ballPosition.x;
        g_Ball.pastCoordinates[0].y = g_Ball.ballPosition.y;
        g_Ball.pastCoordinates[0].z = g_Ball.ballPosition.z;
    }

    if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WARIO || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WALUIGI) {
        for (i = 9; i > 0; i--) {
            g_Ball.warioStarHitCoords[i + 3].x = g_Ball.warioStarHitCoords[i + 2].x;
            g_Ball.warioStarHitCoords[i + 3].y = g_Ball.warioStarHitCoords[i + 2].y;
            g_Ball.warioStarHitCoords[i + 3].z = g_Ball.warioStarHitCoords[i + 2].z;
        }
        g_Ball.warioStarHitCoords[3].x = g_Ball.warioStarHitCoords[0].x;
        g_Ball.warioStarHitCoords[3].y = g_Ball.warioStarHitCoords[0].y;
        g_Ball.warioStarHitCoords[3].z = g_Ball.warioStarHitCoords[0].z;
    }

    fielderIdx = g_Ball.fielderWBallIndex;
    if (fielderIdx >= 0) {
        g_Ball.ballPosition.x = g_Fielders[fielderIdx].pos.x;
        g_Ball.ballPosition.y = g_Fielders[fielderIdx].pos.y;
        g_Ball.ballPosition.z = g_Fielders[fielderIdx].pos.z;
        g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x = g_Ball.ballPosition.x;
        g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z = g_Ball.ballPosition.z;
    }

    g_Ball.ballDistanceFromHome = VEC_LENGTH_XZ(&g_Ball.ballPosition);

    for (i = 0; i < 360; i++) {
        g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.x = g_Ball.ballPosition.x;
        g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y = g_Ball.ballPosition.y;
        g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.z = g_Ball.ballPosition.z;
    }

    g_Ball.ballOnMoundInd = 0;
    g_Ball.framesSinceLastBounce = -1;
    if (g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_NONE) {
        g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
        g_Batter.invisibleBallForPeachStarHit = 0;
        g_Ball.warioWaluGarlicIsActive = 0;
    }
}

// .text:0x0000C034 size:0x9C0 mapped:0x8064B0C8
void classifyHit(void) {
    int zone;
    u8 landingSpotVeryFoulInd = 0;
    int landingAngle;
    int horizDelta;
    int angleDistance;
    g_RunningLogic_s* running;
    f32 angleOffset;
    int i;

    g_Ball.hitTrajectory = HIT_TRAJECTORY_LINE_DRIVE;
    if (g_Ball.Hit_HorizontalAngle < 0x1B0 || g_Ball.Hit_HorizontalAngle > 0x650 ||
        (g_Ball.Hit_VerticalAngle > ANGLE4K(90) && g_Ball.Hit_VerticalAngle < ANGLE4K(270))) {
        if (g_Ball.Hit_VerticalAngle > ANGLE4K(180) || g_Ball.Hit_VerticalAngle < 0) {
            g_Ball.hitTrajectory = HIT_TRAJECTORY_FOUL_GROUNDER;
        } else if (g_Ball.Hit_VerticalAngle > 0x154) {
            g_Ball.hitTrajectory = HIT_TRAJECTORY_FOUL_FLY;
        } else {
            g_Ball.hitTrajectory = HIT_TRAJECTORY_FOUL_LINE_DRIVE;
        }
    } else {
        if (g_Ball.Hit_VerticalAngle > ANGLE4K(180) || g_Ball.Hit_VerticalAngle < 0) {
            g_Ball.hitTrajectory = HIT_TRAJECTORY_GROUNDER;
        } else if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 18.0f && g_Ball.Hit_VerticalAngle < 0x64) {
            g_Ball.hitTrajectory = HIT_TRAJECTORY_GROUNDER;
        } else if (g_Ball.Hit_VerticalAngle > 0x154) {
            g_Ball.hitTrajectory = HIT_TRAJECTORY_FLY;
        }
    }

    zone = setZoneAwayFromHome(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                               g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
    landingAngle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                 g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);
    if (landingAngle < 0x1A0 || landingAngle > 0x660) {
        landingSpotVeryFoulInd = 1;
    }

    if ((g_Ball.Hit_HorizontalAngle < 0x1A0 || g_Ball.Hit_HorizontalAngle > 0x660) && landingSpotVeryFoulInd) {
        if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 60.0f) {
            g_Ball.hitPlayType = HIT_PLAY_TYPE_FOUL_DEEP;
        } else {
            g_Ball.hitPlayType = HIT_PLAY_TYPE_FOUL;
        }
    } else if (g_Ball.Hit_VerticalAngle > ANGLE4K(90) && g_Ball.Hit_VerticalAngle < ANGLE4K(270)) {
        g_Ball.hitPlayType = HIT_PLAY_TYPE_FOUL;
    } else if (g_Ball.hitTrajectory == HIT_TRAJECTORY_GROUNDER) {
        f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
        f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;
        f32 dist60 = dolsqrtf2(sqx + sqz);

        if (g_Ball.Hit_HorizontalPower < SLOW_ROLLER_MAX_HORIZONTAL_POWER && dist60 < 14.0f) {
            g_Ball.hitPlayType = HIT_PLAY_TYPE_SLOW_ROLLER;
        } else {
            g_Ball.hitPlayType = HIT_PLAY_TYPE_GROUNDER;
        }
    } else {
        do {
            // Zone 0 or 1 is the infield: grass or dirt.
            if ((u8)zone <= BALL_ZONE_IF_DIRT) {
                f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
                f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
                f32 sqx = dx * dx;
                f32 sqz = dz * dz;
                f32 dist60 = dolsqrtf2(sqx + sqz);

                if (g_Ball.Hit_HorizontalPower < SLOW_ROLLER_MAX_HORIZONTAL_POWER && dist60 < 10.0f &&
                    g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 18.0f) {
                    g_Ball.hitPlayType = HIT_PLAY_TYPE_SLOW_ROLLER;
                    break;
                }
            }

            if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 30.0f && g_Ball.maxYOfHit < 2.0f) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_GROUNDER;
            } else if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 20.0f && g_Ball.maxYOfHit < 4.0f) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_GROUNDER;
            } else if ((u8)zone <= BALL_ZONE_IF_DIRT && g_Ball.hangtimeOfHit > LONG_HANG_TIME_FRAMES) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_INFIELD_POPUP;
            } else if ((u8)zone <= BALL_ZONE_IF_DIRT) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_INFIELD_LINER;
            } else if ((u8)zone == BALL_ZONE_OF_SHALLOW && g_Ball.maxYOfHit < 4.5f) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_INFIELD_LINER;
            } else if ((u8)zone <= BALL_ZONE_OF_SHALLOW) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_OUTFIELD;
            } else if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 70.0f ||
                       (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome < 80.0f && g_Ball.hangtimeOfHit < LONG_HANG_TIME_FRAMES)) {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_OUTFIELD;
            } else {
                g_Ball.hitPlayType = HIT_PLAY_TYPE_DEEP_OUTFIELD;
            }
        } while (0);
    }

    setHitSpeedClass();

    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FAIR;
    if (g_Ball.buntInd != 0) {
        g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FAIR_BUNT;
    }

    running = &g_RunningLogic;
    horizDelta = ANGLE4K(90) - g_Ball.Hit_HorizontalAngle;
    angleDistance = __abs(horizDelta);
    running->predictedHomeRunInd = 0;
    angleOffset = 0.04f * (f32)angleDistance;

    if (g_Ball.Hit_HorizontalAngle >= 0x260 && g_Ball.Hit_HorizontalAngle < 0x5A0 &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        if (135.0f - angleOffset < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome) {
            if (g_Ball.Hit_VerticalAngle >= 0x118) {
                g_Ball.homeRunClassification = HOME_RUN_CLASSIFICATION_HOME_RUN;
                if (145.0f - angleOffset < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome) {
                    g_Ball.homeRunClassification = HOME_RUN_CLASSIFICATION_LONG_HOME_RUN;
                }
                g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_HOME_RUN;
                running->predictedHomeRunInd = 1;
                if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
                    if (g_Ball.Hit_HorizontalAngle < 0x480) {
                        g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_HOME_RUN;
                    }
                } else {
                    if (g_Ball.Hit_HorizontalAngle >= 0x380) {
                        g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_HOME_RUN;
                    }
                }
            }
        } else if (125.0f - angleOffset < g_Ball.physicsSubstruct.hitLandingSpotDistFromHome &&
                   g_Ball.Hit_VerticalAngle >= 0x154) {
            g_Ball.homeRunClassification = HOME_RUN_CLASSIFICATION_DEEP_FLY;
        }
    }

    landingAngle = calculateAngleFromCoordinates(g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x,
                                                 g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z);

    if (g_Ball.Hit_HorizontalAngle < 0x1E0 || g_Ball.Hit_HorizontalAngle >= 0x620 ||
        (landingAngle < 0x100 && g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 10.0f) ||
        (landingAngle > 0x700 && g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 10.0f)) {
        if (
#if VERSION >= VERSION_US
            !(g_d_GameSettings.StadiumID == STADIUM_ID_WARIO_PALACE && g_Ball.Hit_HorizontalAngle > 0x13C &&
              g_Ball.Hit_HorizontalAngle <= 0x6C4) &&
#endif
            g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_DK && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_DIDDY &&
            (u8)(g_Ball.currentStarSwing - CAPTAIN_STAR_TYPE_YOSHI) > 1 &&
            (g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x - 5.0f ||
             g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z < -g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x - 5.0f)) {
            if (g_Ball.buntInd != 0) {
                if (g_Ball.Hit_HorizontalAngle < 0x1A0 || g_Ball.Hit_HorizontalAngle >= 0x660) {
                    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL_BUNT;
                }
            } else if (landingAngle < 0x1A0 || landingAngle > 0xD80) {
                if (g_Ball.maxYOfHit > 15.0f && landingAngle > 0xD80 && landingAngle < 0xF80) {
                    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
                } else {
                    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
                }
            } else if (landingAngle > 0x660 && landingAngle < 0xA80) {
                if (g_Ball.maxYOfHit > 15.0f && landingAngle > 0x880) {
                    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
                } else {
                    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
                }
            } else if (landingAngle >= 0xA80 && landingAngle <= 0xD80) {
                g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_FOUL;
            }
        }
    }

    if (g_Ball.physicsSubstruct.futureCoordsAndDist[50].dist > 16.5f && g_Ball.Hit_HorizontalAngle <= 0x430 &&
        g_Ball.Hit_HorizontalAngle >= 0x3D0 && g_Ball.maxYOfHit < 10.0f) {
        for (i = 10; i < 100; i += 5) {
            if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].dist > 16.0f) {
                if (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y < 0.2f + g_Fielders[FIELDING_POSITION_PITCHER].hitbox[3]) {
                    g_Ball.lineDriveThroughPitcherInd = 1;
                }
                break;
            }
        }
    }
}

// .text:0x0000BD78 size:0x2BC mapped:0x8064AE0C
void setHitSpeedClass(void) {
    int foulSide = -1;

    if (g_Ball.Hit_HorizontalAngle > ANGLE4K(270)) {
        foulSide = 0;
    } else if (g_Ball.Hit_HorizontalAngle < ANGLE4K(90) && g_Ball.Hit_VerticalAngle > ANGLE4K(90) &&
               g_Ball.Hit_VerticalAngle < ANGLE4K(270)) {
        foulSide = 0;
    } else if (g_Ball.Hit_HorizontalAngle > ANGLE4K(180)) {
        foulSide = 1;
    } else if (g_Ball.Hit_VerticalAngle > ANGLE4K(90) && g_Ball.Hit_VerticalAngle < ANGLE4K(270)) {
        foulSide = 1;
    } else if (g_Ball.Hit_HorizontalAngle < 0x1B0) {
        foulSide = 2;
    } else if (g_Ball.Hit_HorizontalAngle > 0x650) {
        foulSide = 3;
    }

    if (foulSide == 0 || foulSide == 2) {
        g_Ball.hitSpeedClass = HIT_SPEED_CLASS_FOUL_1B_SIDE;
    } else if (foulSide == 1 || foulSide == 3) {
        g_Ball.hitSpeedClass = HIT_SPEED_CLASS_FOUL_3B_SIDE;
    } else {
        f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.x;
        f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos.z;
        f32 sqx = dx * dx;
        f32 sqz = dz * dz;
        f32 dist = dolsqrtf2(sqx + sqz);

        if (dist < verySlowHitMaxDistance) {
            g_Ball.hitSpeedClass = HIT_SPEED_CLASS_VERY_SLOW;
        } else if (dist < slowHitMaxDistance) {
            g_Ball.hitSpeedClass = HIT_SPEED_CLASS_SLOW;
        } else if (dist < mediumHitMaxDistance) {
            if (g_Ball.Hit_HorizontalAngle < 0x340) {
                g_Ball.hitSpeedClass = HIT_SPEED_CLASS_MEDIUM_1B_SIDE;
            } else if (g_Ball.Hit_HorizontalAngle >= 0x4C0) {
                g_Ball.hitSpeedClass = HIT_SPEED_CLASS_MEDIUM_3B_SIDE;
            } else {
                g_Ball.hitSpeedClass = HIT_SPEED_CLASS_MEDIUM_CENTER;
            }
        } else if (g_Ball.hitPlayType <= HIT_PLAY_TYPE_INFIELD_POPUP) {
            g_Ball.hitSpeedClass = HIT_SPEED_CLASS_FAST;
        } else {
            g_Ball.hitSpeedClass = HIT_SPEED_CLASS_FAST_OUTFIELD;
        }
    }
}

// .text:0x0000BC54 size:0x124 mapped:0x8064ACE8
void checkFoulBallNearHome(void) {
    if (foul_ifBallConsideredPastTheBases(g_Ball.ballPosition.x, g_Ball.ballPosition.z) == 0) {
        f32 offset;

        if (g_Ball.ballPosition.x > zeroCoord) {
            offset = g_Ball.ballPosition.z - g_Ball.ballPosition.x;
        } else {
            offset = g_Ball.ballPosition.z + g_Ball.ballPosition.x;
        }
        if (!(offset < foulLineOffsetBehindHome) && !(g_Ball.ballVelocity < foulBallStoppedSpeed)) {
            return;
        }
    }

    recordFoulBall();
}

// .text:0x0000BBBC size:0x98 mapped:0x8064AC50
int futureFrameForClosestBall(f32 playerX, f32 playerZ, f32* outPos, int maxFrame, int step) {
    f32 bestSqDist = reallyLargeConst;
    int frame;
    int bestFrame;

    bestFrame = -1;
    frame = 0;
    while (frame < maxFrame) {
        f32 dx = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x - playerX;
        f32 dz = g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z - playerZ;
        f32 sqDist = dx * dx + dz * dz;
        if (sqDist < bestSqDist) {
            bestSqDist = sqDist;
            bestFrame = frame;
            frame += step;
        } else {
            break;
        }
    }

    if (bestFrame < 0) {
        return -1;
    }
    outPos[0] = g_Ball.physicsSubstruct.futureCoordsAndDist[bestFrame].pos.x;
    outPos[1] = g_Ball.physicsSubstruct.futureCoordsAndDist[bestFrame].pos.y;
    outPos[2] = g_Ball.physicsSubstruct.futureCoordsAndDist[bestFrame].pos.z;
    return bestFrame;
}

// .text:0x0000B940 size:0x27C mapped:0x8064A9D4
void fielding_setHeldBallOffset(void) {
    InMemFielder* fielder;
    int character;
    VecXYZ throwReleaseOffset;
    int fielderIdx = g_Ball.fielderWBallIndex;
    BOOL isMagikoopa = FALSE;

    character = fielderIdx;
    if (fielderIdx >= 0) {
        fielder = &g_Fielders[fielderIdx];

        if (g_d_GameSettings.minigamesEnabled) {
            character = g_Minigame.playerSlots.characterIndex[g_Minigame.playerSlots.participantSlot[fielderIdx - FIELDING_POSITION_FIRST_BASE]];
        }

        if (fielder->CharID == CHAR_ID_BIRDO && g_FieldingLogic.birdoFarThrowInd_forAnimation != 0) {
            getCharacterPartPosition(character, 0x42, &throwReleaseOffset);
        } else if (fielder->CharID == CHAR_ID_PETEY) {
            getCharacterPartPosition(character, 9, &throwReleaseOffset);
        } else if (characterStaticIndexes[fielder->CharID].trackerIdx == CHAR_ID_MAGIKOOPA_BLUE) {
            if (fielder->throwingHandedness == 0) {
                getCharacterPartPosition(character, 0x4F, &throwReleaseOffset);
            } else {
                getCharacterPartPosition(character, 0x4E, &throwReleaseOffset);
            }
            isMagikoopa = TRUE;
        } else if (fielder->throwingHandedness == 0) {
            getCharacterPartPosition(character, 0x19, &throwReleaseOffset);
        } else {
            getCharacterPartPosition(character, 0x13, &throwReleaseOffset);
        }

        if (isMagikoopa) {
            if (g_Ball.timeSinceBallPickedUp <= 1) {
                f32 x = throwReleaseOffset.x - fielder->pos.x;
                f32 y = -throwReleaseOffset.y - fielder->pos.y;
                f32 z = throwReleaseOffset.z - fielder->pos.z;

                g_Ball.offsetWhilePickedUpHistory[0].x = x;
                g_Ball.offsetWhilePickedUpHistory[0].y = y;
                g_Ball.offsetWhilePickedUpHistory[0].z = z;
                g_Ball.offsetWhilePickedUpHistory[1].x = x;
                g_Ball.offsetWhilePickedUpHistory[1].y = y;
                g_Ball.offsetWhilePickedUpHistory[1].z = z;
                g_Ball.offsetWhilePickedUpHistory[2].x = x;
                g_Ball.offsetWhilePickedUpHistory[2].y = y;
                g_Ball.offsetWhilePickedUpHistory[2].z = z;
                g_Ball.offsetWhilePickedUpHistory[3].x = x;
                g_Ball.offsetWhilePickedUpHistory[3].y = y;
                g_Ball.offsetWhilePickedUpHistory[3].z = z;
            } else {
                int i;
                for (i = 3; i >= 2; i--) {
                    g_Ball.offsetWhilePickedUpHistory[i].x = g_Ball.offsetWhilePickedUpHistory[i - 1].x;
                    g_Ball.offsetWhilePickedUpHistory[i].y = g_Ball.offsetWhilePickedUpHistory[i - 1].y;
                    g_Ball.offsetWhilePickedUpHistory[i].z = g_Ball.offsetWhilePickedUpHistory[i - 1].z;
                }
                g_Ball.offsetWhilePickedUpHistory[1].x = g_Ball.offsetWhilePickedUpHistory[0].x;
                g_Ball.offsetWhilePickedUpHistory[1].y = g_Ball.offsetWhilePickedUpHistory[0].y;
                g_Ball.offsetWhilePickedUpHistory[1].z = g_Ball.offsetWhilePickedUpHistory[0].z;
                g_Ball.offsetWhilePickedUpHistory[0].x = throwReleaseOffset.x - fielder->pos.x;
                g_Ball.offsetWhilePickedUpHistory[0].y = -throwReleaseOffset.y - fielder->pos.y;
                g_Ball.offsetWhilePickedUpHistory[0].z = throwReleaseOffset.z - fielder->pos.z;
            }
        } else {
            g_Ball.offsetWhilePickedUpHistory[0].x = throwReleaseOffset.x - fielder->pos.x;
            g_Ball.offsetWhilePickedUpHistory[0].y = -throwReleaseOffset.y - fielder->pos.y;
            g_Ball.offsetWhilePickedUpHistory[0].z = throwReleaseOffset.z - fielder->pos.z;
        }
    }
}

// .text:0x0000B440 size:0x500 mapped:0x8064A4D4
void estimateTimeForThrowToReachTarget(void) {
    f32 dx;
    f32 dz;
    int frame;

    g_Ball.throwTimeEstimatesCompleteInd = 1;
    if (g_Ball.framesUntilThrowReachesDest < 15) {
        return;
    }

    dx = ABS(g_Ball.throwTarget.x - g_Ball.ballPosition.x);
    dz = ABS(g_Ball.throwTarget.z - g_Ball.ballPosition.z);

    if (dx > dz) {
        if (g_Ball.throwTarget.x < g_Ball.ballPosition.x) {
            for (frame = 10; frame < 360; frame += 10) {
                if (g_Ball.throwTarget.x >= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x) {
                    frame -= 10;
                    break;
                }
            }
            for (; frame < 360; frame++) {
                if (g_Ball.throwTarget.x >= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x) {
                    break;
                }
            }
        } else {
            for (frame = 10; frame < 360; frame += 10) {
                if (g_Ball.throwTarget.x <= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x) {
                    frame -= 10;
                    break;
                }
            }
            for (; frame < 360; frame++) {
                if (g_Ball.throwTarget.x <= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.x) {
                    break;
                }
            }
        }
    } else {
        if (g_Ball.throwTarget.z < g_Ball.ballPosition.z) {
            for (frame = 10; frame < 360; frame += 10) {
                if (g_Ball.throwTarget.z >= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) {
                    frame -= 10;
                    break;
                }
            }
            for (; frame < 360; frame++) {
                if (g_Ball.throwTarget.z >= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) {
                    break;
                }
            }
        } else {
            for (frame = 10; frame < 360; frame += 10) {
                if (g_Ball.throwTarget.z <= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) {
                    frame -= 10;
                    break;
                }
            }
            for (; frame < 360; frame++) {
                if (g_Ball.throwTarget.z <= g_Ball.physicsSubstruct.futureCoordsAndDist[frame].pos.z) {
                    break;
                }
            }
        }
    }

    g_Ball.framesUntilThrowReachesDest = frame;
}

// .text:0x0000A970 size:0xAD0 mapped:0x80649A04
void liveBallHitPhysics(int mode) {
    if (mode != LIVE_BALL_PHYSICS_NO_FRAME) {
        SATURATING_INCREMENT(g_Ball.framesSinceHit);

        if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
            if (g_Ball.framesSinceBallHitGroundOrWasCaught == -1) {
                g_Ball.framesSinceBallHitGroundOrWasCaught = 1;
            } else SATURATING_INCREMENT(g_Ball.framesSinceBallHitGroundOrWasCaught);
        }

        if (g_Ball.framesSinceLastBounce >= 0) {
            SATURATING_INCREMENT(g_Ball.framesSinceLastBounce);
        }

        if (g_Ball.wallBounceFrames != 0) {
            g_Ball.wallBounceFrames--;
        }

        if (g_Ball.ballState == BALL_STATE_THROWN) {
            SATURATING_INCREMENT(g_Ball.framesSinceThrowStarted);
            if (g_Ball.framesSinceThrowStarted == 2) {
                estimateTimeForThrowToReachTarget();
            } else {
                g_Ball.framesUntilThrowReachesDest--;
                if (g_Ball.framesUntilThrowReachesDest < -1) {
                    g_Ball.framesUntilThrowReachesDest = -1;
                }
            }
        }
    }

    updatePastHitBallCoords();

    if (g_Ball.pauseBallMovementWhenInPlant != 0) {
        SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.framesInsidePlant);
        return;
    }

    if (g_Ball.catchAnimationTotalFrames != 0) {
        return;
    }

    if (g_Ball.warioWaluGarlicIsActive != 0) {
        g_Ball.ballPosition.x = g_Ball.warioStarHitCoords[0].x;
        g_Ball.ballPosition.y = g_Ball.warioStarHitCoords[0].y;
        g_Ball.ballPosition.z = g_Ball.warioStarHitCoords[0].z;
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY && g_Ball.bODQualifyingHitInd != 0) {
        g_Ball.physicsSubstruct.velocity.y -= bOD_ballConsts._00;
    } else {
        g_Ball.physicsSubstruct.velocity.y -= g_Ball.physicsSubstruct.gravity;
        adjustVeloByAirResistance();
    }

    g_Ball.physicsSubstruct.velocity.x += g_Ball.physicsSubstruct.acceleration.x;
    g_Ball.physicsSubstruct.velocity.y += g_Ball.physicsSubstruct.acceleration.y;
    g_Ball.physicsSubstruct.velocity.z += g_Ball.physicsSubstruct.acceleration.z;

    if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DK || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DIDDY) {
        if (g_Ball.framesSinceHit > g_Ball.matchFramesAndBallAngle.bananaHitStartFrame &&
            g_Ball.framesSinceHit < g_Ball.matchFramesAndBallAngle.bananaHitEndFrame) {
            f32* velX = &g_Ball.physicsSubstruct.velocity.x;
            f32* velZ = &g_Ball.physicsSubstruct.velocity.z;
            f32 speed = dolsqrtf2(*velX * *velX + *velZ * *velZ);
            f32 angle = game_atan2(*velX, *velZ);

            if (g_Ball.directionOfBananaHit != 0) {
                angle = angle + g_hitFloats[VIDEO_RATE].DKStarAngleDelta;
            } else {
                angle = angle - g_hitFloats[VIDEO_RATE].DKStarAngleDelta;
            }
            getComponentsFromRad(angle, velX, velZ);
            *velX *= speed;
            *velZ *= speed;
        }
    }

    g_Ball.ballPosition.x += g_Ball.physicsSubstruct.velocity.x;
    g_Ball.ballPosition.y += g_Ball.physicsSubstruct.velocity.y;
    g_Ball.ballPosition.z += g_Ball.physicsSubstruct.velocity.z;

    if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WARIO || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WALUIGI) {
        warioWaluStarHit();
    }

    ballCollisionLogic();

    if (g_d_GameSettings.StadiumID == STADIUM_ID_MARIO_STADIUM ||
        (u8)(g_d_GameSettings.StadiumID - STADIUM_ID_WARIO_PALACE) <= STADIUM_ID_PEACH_GARDEN - STADIUM_ID_WARIO_PALACE ||
        g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE) {
        if (g_Ball.ballPosition.y < g_Ball.groundYForBounces) {
            g_Ball.ballPosition.y = g_Ball.groundYForBounces;
            if (g_Ball.physicsSubstruct.velocity.y < 0.0f) {
                g_Ball.physicsSubstruct.velocity.y *= -1.0f;
            }
        }
    }

    g_Ball.ballDistanceFromHome = VEC_LENGTH_XZ(&g_Ball.ballPosition);

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        return;
    }

    estimateAndSetFutureCoords(FUTURE_COORDS_MODE_IN_FLIGHT);

    if (g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_NONE) {
        BOOL ballHandled = FALSE;

        if (g_Ball.hitStadiumObjectInd != 0) {
            ballHandled = TRUE;
        } else if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0) {
            ballHandled = TRUE;
        }

        if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_PEACH || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DAISY) {
            if (ballHandled || g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
                g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
                g_Batter.invisibleBallForPeachStarHit = 0;
#if VERSION >= VERSION_JP // the demos let Daisy's effect run on when the ball is touched early
                if (daisyStarSwing_getReappearFrame() != 0) {
                    daisyStarSwing_end();
                }
#endif
            } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DAISY) {
                int appearFrame = daisyStarSwing_getReappearFrame();

                if (g_Ball.framesSinceHit >= appearFrame) {
                    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
                    g_Batter.invisibleBallForPeachStarHit = 0;
                } else if (g_Ball.framesSinceHit >=
                           (&g_hitShorts[VIDEO_RATE].framePeachHitDisappears)[g_Ball.currentStarSwing -
                                                                         CAPTAIN_STAR_TYPE_PEACH]) {
                    g_Batter.invisibleBallForPeachStarHit = 1;
                }
            } else {
                if (g_Ball.framesSinceHit >= (&g_hitShorts[VIDEO_RATE].framePeachHitReappears)[g_Ball.currentStarSwing - CAPTAIN_STAR_TYPE_PEACH]) {
                    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
                    g_Batter.invisibleBallForPeachStarHit = 0;
                } else if (g_Ball.framesSinceHit >=
                           (&g_hitShorts[VIDEO_RATE].framePeachHitDisappears)[g_Ball.currentStarSwing -
                                                                         CAPTAIN_STAR_TYPE_PEACH]) {
                    g_Batter.invisibleBallForPeachStarHit = 1;
                }
            }
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
            if (g_Batter.invisibleBallForPeachStarHit == 0) {
                g_Ball.autoFielderAvoidDropSpotForPeachesStarHit = 0;
            }
#endif
        } else if (ballHandled) {
            g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
        } else if (g_Ball.ballIsRollingIndicator != 0) {
            g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
        } else if (g_Ball.framesSinceLastBounce == 0) {
            if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DK || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DIDDY) {
                g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
            } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BOWSER ||
                       g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BOWSERJR) {
                g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
            } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_YOSHI ||
                       g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BIRDO) {
                if (g_Ball.framesOnGroundUntilPickedUp >= g_hitShorts[VIDEO_RATE].NEggBounces) {
                    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
                }
            } else if (g_Ball.framesOnGroundUntilPickedUp >= g_hitShorts[VIDEO_RATE].framesOnGroundBeforeCheckingMinStarVelo) {
                if (VEC_LENGTH_XZ(&g_Ball.physicsSubstruct.velocity) < g_hitFloats[VIDEO_RATE].minStarHitVelo) {
                    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
                }
            }
        }
    }
}

// .text:0x0000A83C size:0x134 mapped:0x806498D0
void updatePastHitBallCoords(void) {
    int i;

    for (i = 59; i > 0; i--) {
        g_Ball.pastCoordinates[i].x = g_Ball.pastCoordinates[i - 1].x;
        g_Ball.pastCoordinates[i].y = g_Ball.pastCoordinates[i - 1].y;
        g_Ball.pastCoordinates[i].z = g_Ball.pastCoordinates[i - 1].z;
    }

    if (g_Ball.catchAnimationTotalFrames != 0 || g_Ball.fielderActionOccuring != 0) {
        g_Ball.pastCoordinates[0].x = g_Ball.fielderActionCatchCoords.x;
        g_Ball.pastCoordinates[0].y = g_Ball.fielderActionCatchCoords.y;
        g_Ball.pastCoordinates[0].z = g_Ball.fielderActionCatchCoords.z;
    } else {
        g_Ball.pastCoordinates[0].x = g_Ball.ballPosition.x;
        g_Ball.pastCoordinates[0].y = g_Ball.ballPosition.y;
        g_Ball.pastCoordinates[0].z = g_Ball.ballPosition.z;
    }

    if (g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_WARIO && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_WALUIGI) {
        return;
    }

    for (i = 9; i >= 1; i--) {
        g_Ball.warioStarHitCoords[i + 3].x = g_Ball.warioStarHitCoords[i + 2].x;
        g_Ball.warioStarHitCoords[i + 3].y = g_Ball.warioStarHitCoords[i + 2].y;
        g_Ball.warioStarHitCoords[i + 3].z = g_Ball.warioStarHitCoords[i + 2].z;
    }

    g_Ball.warioStarHitCoords[3].x = g_Ball.warioStarHitCoords[0].x;
    g_Ball.warioStarHitCoords[3].y = g_Ball.warioStarHitCoords[0].y;
    g_Ball.warioStarHitCoords[3].z = g_Ball.warioStarHitCoords[0].z;
}

// .text:0x0000A198 size:0x6A4 mapped:0x8064922C
void warioWaluStarHit(void) {
    int i;

    if (g_Ball.framesUntilBallHitsGround <= g_Ball.matchFramesAndBallAngle.garlicHitFramesUntilHitGroundForSplit) {
        if (g_Ball.framesUntilBallHitsGround == g_Ball.matchFramesAndBallAngle.garlicHitFramesUntilHitGroundForSplit) {
            f32 speed;
            f32 angle;
            f32 leftVelX;
            f32 leftVelZ;
            f32 rightVelX;
            f32 rightVelZ;

            for (i = 9; i >= 0; i--) {
                g_Ball.warioStarHitCoords[i + 3].x = g_Ball.pastCoordinates[i].x;
                g_Ball.warioStarHitCoords[i + 3].y = g_Ball.pastCoordinates[i].y;
                g_Ball.warioStarHitCoords[i + 3].z = g_Ball.pastCoordinates[i].z;
            }

            g_Ball.physicsSubstruct.acceleration.x = 0.0f;
            g_Ball.physicsSubstruct.acceleration.y = 0.0f;
            g_Ball.physicsSubstruct.acceleration.z = 0.0f;
            g_Ball.warioStarHitCoords[0].x = g_Ball.ballPosition.x;
            g_Ball.warioStarHitCoords[0].y = g_Ball.ballPosition.y;
            g_Ball.warioStarHitCoords[0].z = g_Ball.ballPosition.z;
            g_Ball.warioStarHitCoords[1].x = g_Ball.ballPosition.x;
            g_Ball.warioStarHitCoords[1].y = g_Ball.ballPosition.y;
            g_Ball.warioStarHitCoords[1].z = g_Ball.ballPosition.z;
            g_Ball.warioStarHitCoords[2].x = g_Ball.ballPosition.x;
            g_Ball.warioStarHitCoords[2].y = g_Ball.ballPosition.y;
            g_Ball.warioStarHitCoords[2].z = g_Ball.ballPosition.z;

            angle = game_atan2(g_Ball.physicsSubstruct.velocity.x, g_Ball.physicsSubstruct.velocity.z);
            speed = VEC_LENGTH_XZ(&g_Ball.physicsSubstruct.velocity);

            getComponentsFromRad(angle + RandomF32_Game_Range(g_hitFloats[VIDEO_RATE].garlicSpreadLower, g_hitFloats[VIDEO_RATE].garlicSpreadUpper),
                                 &leftVelX, &leftVelZ);
            getComponentsFromRad(angle - RandomF32_Game_Range(g_hitFloats[VIDEO_RATE].garlicSpreadLower, g_hitFloats[VIDEO_RATE].garlicSpreadUpper),
                                 &rightVelX, &rightVelZ);
            leftVelX *= speed;
            leftVelZ *= speed;
            rightVelX *= speed;
            rightVelZ *= speed;

            if (g_Ball.warioWaluStarHitDirection != 0) {
                g_Ball.warioStarHitCoords[13].x = leftVelX;
                g_Ball.warioStarHitCoords[13].y = g_Ball.physicsSubstruct.velocity.y;
                g_Ball.warioStarHitCoords[13].z = leftVelZ;
                g_Ball.warioStarHitCoords[14].x = rightVelX;
                g_Ball.warioStarHitCoords[14].y = g_Ball.physicsSubstruct.velocity.y;
                g_Ball.warioStarHitCoords[14].z = rightVelZ;
            } else {
                g_Ball.warioStarHitCoords[13].x = rightVelX;
                g_Ball.warioStarHitCoords[13].y = g_Ball.physicsSubstruct.velocity.y;
                g_Ball.warioStarHitCoords[13].z = rightVelZ;
                g_Ball.warioStarHitCoords[14].x = leftVelX;
                g_Ball.warioStarHitCoords[14].y = g_Ball.physicsSubstruct.velocity.y;
                g_Ball.warioStarHitCoords[14].z = leftVelZ;
            }
            g_Ball.matchFramesAndBallAngle.garlicHitFramesSinceSplit = 0;
        } else {
            f32 drag;

            g_Ball.warioStarHitCoords[0].x = g_Ball.ballPosition.x;
            g_Ball.warioStarHitCoords[0].y = g_Ball.ballPosition.y;
            g_Ball.warioStarHitCoords[0].z = g_Ball.ballPosition.z;

            if (g_Ball.matchFramesAndBallAngle.garlicHitFramesSinceSplit == 3) {
                g_AiLogic.fielderAIGarlicHitGuess[0] = RandomInt_Game(2);
                g_FieldingLogic.knockoutFinished = 1;
            }

            drag = 1.0f - (f32)g_Ball.airResistance / 10000.0f;

            for (i = 0; i < 2; i++) {
                g_Ball.warioStarHitCoords[13 + i].y -= g_Ball.physicsSubstruct.gravity;
                g_Ball.warioStarHitCoords[13 + i].x *= drag;
                g_Ball.warioStarHitCoords[13 + i].y *= drag;
                g_Ball.warioStarHitCoords[13 + i].z *= drag;
                g_Ball.warioStarHitCoords[1 + i].x += g_Ball.warioStarHitCoords[13 + i].x;
                g_Ball.warioStarHitCoords[1 + i].y += g_Ball.warioStarHitCoords[13 + i].y;
                g_Ball.warioStarHitCoords[1 + i].z += g_Ball.warioStarHitCoords[13 + i].z;
            }

            g_Ball.ballPosition.x = g_Ball.warioStarHitCoords[1].x;
            g_Ball.ballPosition.y = g_Ball.warioStarHitCoords[1].y;
            g_Ball.ballPosition.z = g_Ball.warioStarHitCoords[1].z;

            if (g_Ball.warioStarHitCoords[1].y < 2.0f && g_Ball.framesUntilBallHitsGround < 30) {
                int nearest;
                f32 minDist = 999.9f;

                for (i = 0, nearest = -1; i < NUM_FIELDERS; i++) {
                    f32 dx = g_Ball.warioStarHitCoords[2].x - g_Fielders[i].pos.x;
                    f32 dz = g_Ball.warioStarHitCoords[2].z - g_Fielders[i].pos.z;
                    f32 sqx = dx * dx;
                    f32 sqz = dz * dz;
                    f32 dist = dolsqrtf2(sqx + sqz);

                    if (dist < minDist) {
                        nearest = i;
                        minDist = dist;
                    }
                }

                if (minDist < fielderHitRadius_ByWeight[g_Fielders[nearest].Weight]) {
                    int knockAngle = calculateAngleFromCoordinates(
                        g_Fielders[nearest].pos.x - g_Ball.warioStarHitCoords[2].x,
                        g_Fielders[nearest].pos.z - g_Ball.warioStarHitCoords[2].z);

                    processFielderKnockout(nearest, knockAngle);
                    g_Ball.currentStarSwing = 0;
                    g_Ball.warioWaluGarlicIsActive = 0;
                    return;
                }
            }
        }

        SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.garlicHitFramesSinceSplit);

        if (g_Ball.warioWaluGarlicIsActive == 0) {
            playSoundEffect(SFX_GARLIC_SPLIT);
        }
        g_Ball.warioWaluGarlicIsActive = 1;
    }
}

// .text:0x0000A0F0 size:0xA8 mapped:0x80649184
void foulBall(void) {
    recordFoulBall();
}

// .text:0x0000A020 size:0xD0 mapped:0x806490B4
void setDeadBall_foulBall(void) {
    deadBallFoul();
}

// .text:0x00009FA4 size:0x7C mapped:0x80649038
void setDeadBall_homeRun(void) {
    deadBallHomeRun();
}

// .text:0x00009E84 size:0x120 mapped:0x80648F18
void setDeadBall_groundRuleDoubleOrBallDead(void) {
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
            setDeadBall_ballDead();
        } else if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0 && g_Ball.numberOfThrowsDuringPlay != 0) {
            setDeadBall_ballDead();
        } else {
            g_Ball.deadBallReason = DEAD_BALL_REASON_GROUND_RULE_DOUBLE;
            g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
            g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
            g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
            QueueTextToDisplay(HUD_BANNER_GROUND_RULE_DOUBLE, 0);
        }
    }
}

// .text:0x00009E18 size:0x6C mapped:0x80648EAC
void setDeadBall_ballDead(void) {
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_BALL_DEAD) {
        g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
        g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
        g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
        g_Ball.deadBallReason = DEAD_BALL_REASON_BALL_DEAD;
        if (g_RunningLogic.runnersOnFieldMask != 0) {
            QueueTextToDisplay(HUD_BANNER_BALL_DEAD, 0);
        }
    }
}

// .text:0x00009CE0 size:0x138 mapped:0x80648D74
f32 ballDistCalculator(f32 x, f32 z) {
    f32 dx = x - g_Ball.ballPosition.x;
    f32 dz = z - g_Ball.ballPosition.z;
    f32 dot = g_Ball.ballVelocityPercent.x * dx + g_Ball.ballVelocityPercent.z * dz;
    f32 distSq = dx * dx + dz * dz - dot * dot;
    if (distSq < 0.0f) {
        return 0.0f;
    }
    return dolsqrtf2(distSq);
}

// .text:0x00009B74 size:0x16C mapped:0x80648C08
void calcHowFoulTheBallWillBe(void) {
    f32 offset;
    f32 x;

    x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
    if (x > 0.0f) {
        offset = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z - x;
    } else {
        offset = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z + x;
    }
    setHowFoulFromOffset(offset);

    if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 110.0f) {
        x = g_Ball.ballWillHitWallPos.x;
        if (x < 0.0f) {
            x = -x;
        }
        offset = g_Ball.ballWillHitWallPos.z - x;
        setHowFoulFromOffset(offset);
    }

    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        g_Ball.howFoulTheBallWillBe = HOW_FOUL_BALL_NOT_FOUL;
    }
}

// .text:0x00009808 size:0x36C mapped:0x8064889C
void processBallInAir_Landed(void) {
    s32 collisionKind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;

    if (g_Ball.knockoutProcessedFlag != 0) {
        g_Ball.physicsSubstruct.velocity.x = g_Ball.savedVelocity.x;
        g_Ball.physicsSubstruct.velocity.z = g_Ball.savedVelocity.z;
        g_Ball.knockoutProcessedFlag = 0;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && collisionKind >= TOY_FIELD_PAD_KIND_FIRST && collisionKind < TOY_FIELD_PAD_KIND_END) {
        g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.x1stBounceSpeedKept;
#if VERSION >= VERSION_US
        g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
#endif
        g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.x1stBounceSpeedKept;
    } else {
        g_Ball.physicsSubstruct.velocity.x *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].x1stBounceSpeedKept;
        g_Ball.physicsSubstruct.velocity.z *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].x1stBounceSpeedKept;
    }

    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
    g_Ball.ballHitGrroundDistanceFromHome = g_Ball.ballDistanceFromHome;

    if (g_Ball.unused_fairFoulOverride == 1 || g_Ball.bobbleLocation_1fair_2foul == BOBBLE_LOCATION_FOUL) {
        foulBall();
    } else if (g_Ball.unused_fairFoulOverride == 2 || g_Ball.bobbleLocation_1fair_2foul == BOBBLE_LOCATION_FAIR) {
        g_Ball.ballInitialHitDoneInd = 1;
        g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            QueueTextToDisplay(HUD_BANNER_FAIR, 1);
        }
    } else if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
        if (foul_ifBallConsideredPastTheBases(g_Ball.ballPosition.x, g_Ball.ballPosition.z) ||
            (g_Ball.ballPosition.x > 0.0f ? g_Ball.ballPosition.z - g_Ball.ballPosition.x
                                                    : g_Ball.ballPosition.z + g_Ball.ballPosition.x) <
                foulLineOffsetBehindHome ||
            g_Ball.ballVelocity < foulBallStoppedSpeed) {
            foulBall();
        }
    } else if (foul_ifBallConsideredPastTheBases(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
        g_Ball.ballInitialHitDoneInd = 1;
        if (foul_isBallWithin3mFair(g_Ball.ballPosition.x, g_Ball.ballPosition.z) &&
            g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            QueueTextToDisplay(HUD_BANNER_FAIR, 1);
        }
    }

    makeSoundOfBallBouncing();
}

// .text:0x00009508 size:0x300 mapped:0x8064859C
void processLandedBallBouncing(void) {
    s32 collisionKind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
    u8 isRolling = g_Ball.ballIsRollingIndicator;

    if (g_Ball.knockoutProcessedFlag != 0) {
        g_Ball.physicsSubstruct.velocity.x = g_Ball.savedVelocity.x;
        g_Ball.physicsSubstruct.velocity.z = g_Ball.savedVelocity.z;
        g_Ball.knockoutProcessedFlag = 0;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && collisionKind >= TOY_FIELD_PAD_KIND_FIRST && collisionKind < TOY_FIELD_PAD_KIND_END) {
        if (isRolling != 0) {
            g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.rollingSpeedKept;
            g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.rollingSpeedKept;
        } else {
            g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
            g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
        }
    } else {
        if (isRolling != 0) {
            g_Ball.physicsSubstruct.velocity.x *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
            g_Ball.physicsSubstruct.velocity.z *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
        } else {
            g_Ball.physicsSubstruct.velocity.x *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
            g_Ball.physicsSubstruct.velocity.z *= ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
        }
    }

    if (g_Ball.ballInitialHitDoneInd == 0) {
        if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
            if (foul_ifBallConsideredPastTheBases(g_Ball.ballPosition.x, g_Ball.ballPosition.z) ||
                (g_Ball.ballPosition.x > 0.0f
                     ? g_Ball.ballPosition.z - g_Ball.ballPosition.x
                     : g_Ball.ballPosition.z + g_Ball.ballPosition.x) <
                    foulLineOffsetBehindHome ||
                g_Ball.ballVelocity < foulBallStoppedSpeed) {
                foulBall();
            }
        } else if (g_Ball.ballVelocity < rollingBallStoppedSpeed) {
            g_Ball.ballInitialHitDoneInd = 1;
        }
    } else if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0 && g_Ball.framesOnGroundUntilPickedUp == 0 &&
               g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
        QueueTextToDisplay(HUD_BANNER_FAIR, 1);
    }

    if (g_Ball.framesOnGroundUntilPickedUp < 3) {
        makeSoundOfBallBouncing();
    }
}

// .text:0x00009260 size:0x2A8 mapped:0x806482F4
void fairOrFoulBall(BALL_COLLISION_TYPE collType) {
    s32 collKind = collType & BALL_COLLISION_KIND_MASK;

    g_Ball.physicsSubstruct.velocity.x *= stadiumWallHitSpeedKept[g_d_GameSettings.StadiumID];
    g_Ball.physicsSubstruct.velocity.y *= stadiumWallHitSpeedKept[g_d_GameSettings.StadiumID];
    g_Ball.physicsSubstruct.velocity.z *= stadiumWallHitSpeedKept[g_d_GameSettings.StadiumID];

    if (collKind != BALL_COLLISION_TYPE_CHOMP_HAZARD && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        if ((collType & BALL_COLLISION_TYPE_FOUL) != 0 && g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
            foulBall();
        } else {
            g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
            g_Ball.ballInitialHitDoneInd = 1;
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
                if (foul_isBallWithin3mFair(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
                    QueueTextToDisplay(HUD_BANNER_FAIR, 1);
                } else if (g_Ball.ballPosition.y < fairCallMaxBallHeight) {
                    int i;

                    for (i = 0; i < NUM_FIELDERS; i++) {
                        if (g_Fielders[i].distanceFromBall < 2.0f) {
                            QueueTextToDisplay(HUD_BANNER_FAIR, 1);
                            break;
                        }
                    }
                }
            }
        }
    }

    switch (g_d_GameSettings.StadiumID) {
        case STADIUM_ID_MARIO_STADIUM:
            playSoundEffectAtPosition(SFX_WALL_HIT, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
        case STADIUM_ID_BOWSERS_CASTLE:
            playSoundEffectAtPosition(SFX_BALL_HIT_STONE, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
        case STADIUM_ID_WARIO_PALACE:
            playSoundEffectAtPosition(SFX_BALL_HIT_STONE, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
        case STADIUM_ID_YOHSI_PARK:
            playSoundEffectAtPosition(SFX_WALL_HIT_YOSHI_PARK, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
        case STADIUM_ID_PEACH_GARDEN:
            playSoundEffectAtPosition(SFX_BALL_HIT_STONE, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
        case STADIUM_ID_DK_JUNGLE:
            playSoundEffectAtPosition(SFX_WALL_HIT, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
        case STADIUM_ID_TOY_FIELD:
            playSoundEffectAtPosition(SFX_WALL_HIT, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                              g_Ball.ballPosition.z);
            break;
    }
}

// .text:0x0000904C size:0x214 mapped:0x806480E0
void handleBallHitDeadBallOutcome(void) {
    g_Ball.physicsSubstruct.velocity.x = deadBallSpeedKept * g_Ball.physicsSubstruct.velocity.x;
    g_Ball.physicsSubstruct.velocity.y = deadBallSpeedKept * g_Ball.physicsSubstruct.velocity.y;
    g_Ball.physicsSubstruct.velocity.z = deadBallSpeedKept * g_Ball.physicsSubstruct.velocity.z;
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        g_Ball.homeRunInd = 1;
    } else if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR || g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN
            || (g_Ball.numberOfThrowsDuringPlay == 0 && g_Ball.numFieldersWhoHandledBallDuringPlay != 0
                && g_Ball.framesOnGroundUntilPickedUp == 0)) {
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
                g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
                g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
                g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
                g_Ball.deadBallReason = DEAD_BALL_REASON_HOME_RUN;
                g_Ball.matchFramesAndBallAngle.ballOverWallFrames = 1;
                g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
                g_Ball.ballInitialHitDoneInd = 1;
                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
                    QueueTextToDisplay(HUD_BANNER_HOME_RUN, 0);
                }
            }
            g_Ball.homeRunInd = 1;
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
            if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
                setDeadBall_ballDead();
            } else if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0 && g_Ball.numberOfThrowsDuringPlay != 0) {
                setDeadBall_ballDead();
            } else {
                g_Ball.deadBallReason = DEAD_BALL_REASON_GROUND_RULE_DOUBLE;
                g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
                g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
                g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
                QueueTextToDisplay(HUD_BANNER_GROUND_RULE_DOUBLE, 0);
            }
        }
    }
}

// .text:0x00008CF0 size:0x35C mapped:0x80647D84
void handleBallBounceAndRoll(f32* verticalVelocity, int bounceFrameCount, u8* ballIsRolling, BOOL skipStarBounce) {
    f32 speed;
    f32 cx, cy;
    f32 bounceVelocity;
    int angleOffset;
    s32 collisionKind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;

    if ((g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_YOSHI || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BIRDO) &&
        skipStarBounce == 0) {
        speed = VEC_DISTANCE(&g_Ball.pastCoordinates[1], &g_Ball.pastCoordinates[0]);

        bounceVelocity = speed * g_hitFloats[VIDEO_RATE].eggVeloMaintainedOnBounce;
        getComponentsFromSAng((s16)(RandomInt_Game(ANGLE4K(45)) + 0x80), &cx, &cy);
        *verticalVelocity = bounceVelocity * cy;
        bounceVelocity = bounceVelocity * cx;
        angleOffset = RandomInt_Game(ANGLE4K(180));
        getComponentsFromSAng((s16)(g_Ball.ballTravelAngle + angleOffset - ANGLE4K(90)), &cx, &cy);
        g_Ball.savedVelocity.x = bounceVelocity * cx;
        g_Ball.savedVelocity.z = bounceVelocity * cy;
        g_Ball.knockoutProcessedFlag = 1;
        g_FieldingLogic.knockoutFinished = 1;
        processFielderAutoCatch();
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && collisionKind >= TOY_FIELD_PAD_KIND_FIRST && collisionKind < TOY_FIELD_PAD_KIND_END) {
        if (bounceFrameCount == 0) {
            *verticalVelocity = *verticalVelocity * toyFieldPadBounceConstants.y1stBounceSpeedKept;
        } else {
            *verticalVelocity = *verticalVelocity * toyFieldPadBounceConstants.yOtherBouncesSpeedKept;
        }
    } else {
        if (bounceFrameCount == 0) {
            *verticalVelocity = *verticalVelocity * ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].y1stBounceSpeedKept;
        } else {
            *verticalVelocity = *verticalVelocity * ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].yOtherBouncesSpeedKept;
        }
    }

    if (*ballIsRolling == 0 && *verticalVelocity < rollStartMaxBounceVelocity[VIDEO_RATE] && bounceFrameCount >= rollStartMinBounceFrames) {
        *ballIsRolling = 1;
    }
    if (*ballIsRolling != 0) {
        *verticalVelocity = 0.0f;
    }
}

static inline void deadBallGroundRuleDouble(void) {
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
            setDeadBall_ballDead();
        } else if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0 && g_Ball.numberOfThrowsDuringPlay != 0) {
            setDeadBall_ballDead();
        } else {
            g_Ball.deadballLastLoc.x = g_Ball.ballPosition.x;
            g_Ball.deadballLastLoc.y = g_Ball.ballPosition.y;
            g_Ball.deadballLastLoc.z = g_Ball.ballPosition.z;
            g_Ball.deadBallReason = DEAD_BALL_REASON_GROUND_RULE_DOUBLE;
            QueueTextToDisplay(HUD_BANNER_GROUND_RULE_DOUBLE, 0);
        }
    }
}

// .text:0x00006C38 size:0x20B8 mapped:0x80645CCC
void ballCollisionLogic(void) {
    VecSrcDst probe;
    CollisionStruct hit;
    VecXYZ axis;
    VecXYZ perp1;
    VecXYZ perp2;
    VecXYZ velCopy;
    u32 collType;
    u32 collKind;
    f32 frac;
    f32 dotPerp1;
    f32 dotPerp2;
    f32 negDotNormal;
    f32 absNormalX;
    f32 scale;
    f32 speed;
    s16 contactResult;

    g_Ball.ballOnMoundInd = 0;
    probe.src.x = g_Ball.ballPosition.x;
    probe.src.y = -g_Ball.ballPosition.y;
    probe.src.z = g_Ball.ballPosition.z;
    probe.dst.x = g_Ball.ballPosition.x;
    probe.dst.y = 10.0f;
    probe.dst.z = g_Ball.ballPosition.z;
    if (probe.src.y >= -0.1f) {
        probe.src.y = -0.1f;
    }
#ifndef __MWERKS__
    hit.position.y = 0.0f; // read below even when nothing was hit; the original finds old stack data there
#endif
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        probe.src.y -= 1.0f;
        collType = checkCollision(&probe, &hit, 1, FALSE);
    } else {
        collType = checkCollision(&probe, &hit, 0, FALSE);
    }
    g_Ball.prevCollisionCode = g_Ball.collisionCode;
    g_Ball.physicsSubstruct.twoFrameLookback[1] = -hit.position.y;
    if (collType != BALL_COLLISION_TYPE_NONE) {
        g_Ball.collisionCode = collType;
    }
    if ((g_Ball.collisionCode & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_ROUGH_TERRAIN) {
        processBallFielderCollision(0);
    }

    if (g_Ball.ballState == BALL_STATE_THROWN && g_Ball.framesSinceThrowStarted < 20) {
        return;
    }

    if (g_Ball.hitNoteBlockInd != 0) {
        if (stadiumObjectCollision.hazardHitActive != 0) {
            return;
        }
        g_Ball.hitNoteBlockInd = 0;
        g_FieldingLogic.knockoutFinished = 1;
        if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamBatting) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_NOTE_BLOCK_HIT, g_Batter.rosterID);
        }
    }

    probe.src.x = g_Ball.pastCoordinates[0].x;
    probe.src.y = -(g_Ball.pastCoordinates[0].y - g_Ball.groundYForBounces);
    probe.src.z = g_Ball.pastCoordinates[0].z;
    probe.dst.x = g_Ball.ballPosition.x;
    probe.dst.y = -(g_Ball.ballPosition.y - g_Ball.groundYForBounces);
    probe.dst.z = g_Ball.ballPosition.z;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        collType = checkCollision(&probe, &hit, 2, TRUE);
    } else {
        collType = checkCollision(&probe, &hit, 1, TRUE);
    }
    if (collType == BALL_COLLISION_TYPE_NONE) {
        checkForBallDead();
        return;
    }

    collKind = collType & BALL_COLLISION_KIND_MASK;

    if (g_Ball.ballState == BALL_STATE_THROWN) {
        if ((u32)(collKind - 0x10) <= 5 || collKind == 0x21 || collKind == 0x30 || collKind == 0x40 ||
            collKind == 0x60 || collKind == 0x61) {
            return;
        }
    }
    if (g_Ball.hitStadiumObjectInd != 0) {
        if (collKind == 0x21 || collKind == 0x30 || collKind == 0x40 || collKind == 0x60 || collKind == 0x61) {
            return;
        }
    }
    if (g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_PEACH || g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_DAISY) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            if ((u32)(collKind - 0x10) <= 5 || collKind == 0x21 || collKind == 0x40) {
                return;
            }
        }
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY && g_Ball.bODQualifyingHitInd != 0) {
        return;
    }

    SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.framesOnGround);

    frac = probe.src.y - probe.dst.y;
    if (0.0f == frac) {
        frac = 1.0f;
    } else {
        frac = 1.0f - (probe.src.y - hit.position.y) / frac;
    }

    g_Ball.ballPosition.x = hit.normal.x * (0.005f + g_Ball.groundYForBounces) + hit.position.x;
    g_Ball.ballPosition.y = -(hit.normal.y * (0.005f + g_Ball.groundYForBounces) + hit.position.y);
    g_Ball.ballPosition.z = hit.normal.z * (0.005f + g_Ball.groundYForBounces) + hit.position.z;

    velCopy.x = g_Ball.physicsSubstruct.velocity.x;
    velCopy.y = -g_Ball.physicsSubstruct.velocity.y;
    velCopy.z = g_Ball.physicsSubstruct.velocity.z;

    absNormalX = hit.normal.x < 0.0f ? -hit.normal.x : hit.normal.x;
    if (absNormalX < 0.5f) {
        axis.x = 1.0f;
        axis.y = 0.0f;
        axis.z = 0.0f;
    } else {
        axis.x = 0.0f;
        axis.y = 1.0f;
        axis.z = 0.0f;
    }
    CrossProduct(&perp1, (VecXYZ*)&hit.normal, &axis);
    CrossProduct(&perp2, (VecXYZ*)&hit.normal, &perp1);
    dotPerp1 = vecDotProduct(&velCopy, &perp1);
    dotPerp2 = vecDotProduct(&velCopy, &perp2);
    negDotNormal = -vecDotProduct(&velCopy, (VecXYZ*)&hit.normal);

    g_Ball.physicsSubstruct.velocity.x = hit.normal.x * negDotNormal + (perp1.x * dotPerp1 + perp2.x * dotPerp2);
    g_Ball.physicsSubstruct.velocity.y = hit.normal.y * negDotNormal + (perp1.y * dotPerp1 + perp2.y * dotPerp2);
    g_Ball.physicsSubstruct.velocity.z = hit.normal.z * negDotNormal + (perp1.z * dotPerp1 + perp2.z * dotPerp2);
    g_Ball.physicsSubstruct.velocity.y *= -1.0f;

    if (collKind == BALL_COLLISION_TYPE_GRASS || collKind == BALL_COLLISION_TYPE_DIRT ||
        collKind == BALL_COLLISION_TYPE_ROUGH_TERRAIN || collKind == BALL_COLLISION_TYPE_WATER || collKind == BALL_COLLISION_TYPE_GRASS_LIKE_OBJECT ||
        collKind == 0x32) {
        if (g_Ball.ballIsRollingIndicator == 0) {
            ballCollisionBurst_spawn(collKind, g_MatchHudState[MATCH_HUD_BALL_BURST_STYLE], &g_Ball.ballPosition, &g_Ball.physicsSubstruct.velocity);
        } else if (collKind == BALL_COLLISION_TYPE_WATER) {
            handleBallRollInWater((Vec*)&g_Ball.ballPosition, (Vec*)&g_Ball.physicsSubstruct.velocity);
        }
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            handleBallBounceAndRoll(&g_Ball.physicsSubstruct.velocity.y, 0, &g_Ball.ballIsRollingIndicator, FALSE);
        } else {
            handleBallBounceAndRoll(&g_Ball.physicsSubstruct.velocity.y, g_Ball.framesOnGroundUntilPickedUp,
                                    &g_Ball.ballIsRollingIndicator, FALSE);
        }
        g_Ball.physicsSubstruct.acceleration.x *= 0.5f;
        g_Ball.physicsSubstruct.acceleration.z *= 0.5f;

        if (g_Ball.ballState == BALL_STATE_THROWN) {
            s32 kind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
            u8 isRolling = g_Ball.ballIsRollingIndicator;

            if (g_Ball.knockoutProcessedFlag != 0) {
                g_Ball.physicsSubstruct.velocity.x = g_Ball.savedVelocity.x;
                g_Ball.physicsSubstruct.velocity.z = g_Ball.savedVelocity.z;
                g_Ball.knockoutProcessedFlag = 0;
            } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                if (isRolling != 0) {
                    g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.rollingSpeedKept;
                    g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.rollingSpeedKept;
                } else {
                    g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                    g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                }
            } else {
                if (isRolling != 0) {
                    g_Ball.physicsSubstruct.velocity.x *=
                        ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                    g_Ball.physicsSubstruct.velocity.z *=
                        ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                } else {
                    g_Ball.physicsSubstruct.velocity.x *=
                        ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                    g_Ball.physicsSubstruct.velocity.z *=
                        ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                }
            }
            g_Ball.thrownBallHasHitGround = 1;
        } else {
            contactResult = g_Ball.AtBat_ContactResult;
            if (contactResult == BALL_RESULT_TYPE_IN_AIR) {
                processBallInAir_Landed();
            } else if (contactResult == BALL_RESULT_TYPE_LANDED) {
                processLandedBallBouncing();
            } else if (contactResult == BALL_RESULT_TYPE_FOUL) {
                s32 kind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
                u8 isRolling = g_Ball.ballIsRollingIndicator;

                if (g_Ball.knockoutProcessedFlag != 0) {
                    g_Ball.physicsSubstruct.velocity.x = g_Ball.savedVelocity.x;
                    g_Ball.physicsSubstruct.velocity.z = g_Ball.savedVelocity.z;
                    g_Ball.knockoutProcessedFlag = 0;
                } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                    if (isRolling != 0) {
                        g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.rollingSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.rollingSpeedKept;
                    } else {
                        g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                    }
                } else {
                    if (isRolling != 0) {
                        g_Ball.physicsSubstruct.velocity.x *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                    } else {
                        g_Ball.physicsSubstruct.velocity.x *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                    }
                }
            } else {
                s32 kind = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
                u8 isRolling = g_Ball.ballIsRollingIndicator;

                if (g_Ball.knockoutProcessedFlag != 0) {
                    g_Ball.physicsSubstruct.velocity.x = g_Ball.savedVelocity.x;
                    g_Ball.physicsSubstruct.velocity.z = g_Ball.savedVelocity.z;
                    g_Ball.knockoutProcessedFlag = 0;
                } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && kind >= TOY_FIELD_PAD_KIND_FIRST && kind < TOY_FIELD_PAD_KIND_END) {
                    if (isRolling != 0) {
                        g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.rollingSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.rollingSpeedKept;
                    } else {
                        g_Ball.physicsSubstruct.velocity.x *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *= toyFieldPadBounceConstants.xOtherBouncesSpeedKept;
                    }
                } else {
                    if (isRolling != 0) {
                        g_Ball.physicsSubstruct.velocity.x *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].rollingSpeedKept;
                    } else {
                        g_Ball.physicsSubstruct.velocity.x *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                        g_Ball.physicsSubstruct.velocity.z *=
                            ballBounceConstants[VIDEO_RATE][g_d_GameSettings.StadiumID].xOtherBouncesSpeedKept;
                    }
                }
            }
        }

        probe.src.x = g_Ball.ballPosition.x;
        probe.src.y = -(g_Ball.ballPosition.y - g_Ball.groundYForBounces);
        probe.src.z = g_Ball.ballPosition.z;
        probe.dst.x = g_Ball.physicsSubstruct.velocity.x * frac + g_Ball.ballPosition.x;
        probe.dst.y =
            -((g_Ball.physicsSubstruct.velocity.y * frac + g_Ball.ballPosition.y) - g_Ball.groundYForBounces);
        probe.dst.z = g_Ball.physicsSubstruct.velocity.z * frac + g_Ball.ballPosition.z;
        collType = checkCollision(&probe, &hit, 1, FALSE);
        if (collType == BALL_COLLISION_TYPE_NONE) {
            g_Ball.ballPosition.x = g_Ball.physicsSubstruct.velocity.x * frac + g_Ball.ballPosition.x;
            g_Ball.ballPosition.y = g_Ball.physicsSubstruct.velocity.y * frac + g_Ball.ballPosition.y;
            g_Ball.ballPosition.z = g_Ball.physicsSubstruct.velocity.z * frac + g_Ball.ballPosition.z;
        }
        if (g_Ball.distLandingSpotToMound <= 3.0f) {
            g_Ball.ballOnMoundInd = 1;
        }
        if (g_Ball.framesOnGroundUntilPickedUp < 0xFE) {
            g_Ball.framesOnGroundUntilPickedUp++;
        } else {
            g_Ball.framesOnGroundUntilPickedUp = 0xFF;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            toyField_confirmTouchedPanel();
        }
    } else {
        g_Ball.ballPosition.y = g_Ball.ballPosition.y + g_Ball.groundYForBounces;
        g_Ball.framesSinceBallHitWall = 1;
        g_Ball.physicsSubstruct.acceleration.x = 0.0f;
        g_Ball.physicsSubstruct.acceleration.y = 0.0f;
        g_Ball.physicsSubstruct.acceleration.z = 0.0f;

        if (collKind == BALL_COLLISION_TYPE_FOUL_LINE) {
            handleBallHitDeadBallOutcome();
            g_Ball.currentStarSwing = 0;
        } else if (collKind == BALL_COLLISION_TYPE_WALL || collKind == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL ||
                   collKind == BALL_COLLISION_TYPE_WALL_OBJECT) {
            fairOrFoulBall(collType);
            processFielderAutoCatch();
            g_Ball.currentStarSwing = 0;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                toyField_confirmTouchedPanel();
            }
        } else if (collKind == BALL_COLLISION_TYPE_CHOMP_HAZARD) {
            fairOrFoulBall(collType);
            processFielderAutoCatch();
            g_Ball.currentStarSwing = 0;
        } else if ((collKind == BALL_COLLISION_TYPE_STRUCTURE || collKind == BALL_COLLISION_TYPE_PIT_WALL ||
                    collKind == BALL_COLLISION_TYPE_PIT || collKind == BALL_COLLISION_TYPE_STRUCTURE_LIKE_OBJECT) &&
                   g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            if (g_Ball.bobbleLocation_1fair_2foul == BOBBLE_LOCATION_FAIR) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD &&
                    (collKind == BALL_COLLISION_TYPE_PIT_WALL || collKind == BALL_COLLISION_TYPE_PIT)) {
                    foulBall();
                } else if (g_Ball.numberOfThrowsDuringPlay == 0 && g_Ball.numFieldersWhoHandledBallDuringPlay != 0 &&
                           g_Ball.framesOnGroundUntilPickedUp == 0) {
                    if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z) != 0) {
                        deadBallGroundRuleDouble();
                    } else {
                        setDeadBall_homeRun();
                    }
                } else {
                    deadBallGroundRuleDouble();
                }
            } else if ((collType & BALL_COLLISION_TYPE_FOUL) == 0) {
                setDeadBall_homeRun();
            } else {
                foulBall();
            }
            g_Ball.physicsSubstruct.velocity.x = 0.3f * g_Ball.physicsSubstruct.velocity.x;
            g_Ball.physicsSubstruct.velocity.y = 0.3f * g_Ball.physicsSubstruct.velocity.y;
            g_Ball.currentStarSwing = 0;
            g_Ball.physicsSubstruct.velocity.z = 0.3f * g_Ball.physicsSubstruct.velocity.z;
        } else if ((u32)(collKind - 0x10) <= 4 || collKind == 0x15) {
            if (collKind == 0x12 || collKind == 0x15) {
                g_Ball.hitNoteBlockInd = 1;
            } else {
                g_FieldingLogic.knockoutFinished = 1;
            }
            scale = stadiumObjectHitSpeedKept[collKind - 0x10];
            g_Ball.physicsSubstruct.velocity.x = g_Ball.physicsSubstruct.velocity.x * scale;
            g_Ball.physicsSubstruct.velocity.y = g_Ball.physicsSubstruct.velocity.y * scale;
            g_Ball.physicsSubstruct.velocity.z = g_Ball.physicsSubstruct.velocity.z * scale;
            speed = dolsqrtf2(g_Ball.physicsSubstruct.velocity.x * g_Ball.physicsSubstruct.velocity.x +
                              g_Ball.physicsSubstruct.velocity.z * g_Ball.physicsSubstruct.velocity.z);
            if (speed < 0.03f) {
                if (0.0f == speed) {
                    g_Ball.physicsSubstruct.velocity.x =
                        0.03f * (g_Ball.ballPosition.x / g_Ball.ballDistanceFromHome);
                    g_Ball.physicsSubstruct.velocity.z =
                        0.03f * (g_Ball.ballPosition.z / g_Ball.ballDistanceFromHome);
                } else {
                    g_Ball.physicsSubstruct.velocity.x = 0.03f * (g_Ball.physicsSubstruct.velocity.x / speed);
                    g_Ball.physicsSubstruct.velocity.z = 0.03f * (g_Ball.physicsSubstruct.velocity.z / speed);
                }
            }
            ballState_thrown_to_holding();
            processFielderAutoCatch();
            g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
            g_Ball.hitStadiumObjectInd = 1;
        } else if (collKind == 0x20 || collKind == 0x21) {
            scale = lbl_3_data_6124[collKind - 0x20];
            g_Ball.physicsSubstruct.velocity.x = g_Ball.physicsSubstruct.velocity.x * scale;
            g_Ball.physicsSubstruct.velocity.y = g_Ball.physicsSubstruct.velocity.y * scale;
            g_Ball.physicsSubstruct.velocity.z = g_Ball.physicsSubstruct.velocity.z * scale;
            dolsqrtf2(g_Ball.physicsSubstruct.velocity.x * g_Ball.physicsSubstruct.velocity.x +
                      g_Ball.physicsSubstruct.velocity.z * g_Ball.physicsSubstruct.velocity.z);
            speed = dolsqrtf2(g_Ball.physicsSubstruct.velocity.x * g_Ball.physicsSubstruct.velocity.x +
                              g_Ball.physicsSubstruct.velocity.z * g_Ball.physicsSubstruct.velocity.z);
            if (speed < 0.03f) {
                if (0.0f == speed) {
                    g_Ball.physicsSubstruct.velocity.x =
                        0.03f * (g_Ball.ballPosition.x / g_Ball.ballDistanceFromHome);
                    g_Ball.physicsSubstruct.velocity.z =
                        0.03f * (g_Ball.ballPosition.z / g_Ball.ballDistanceFromHome);
                } else {
                    g_Ball.physicsSubstruct.velocity.x = 0.03f * (g_Ball.physicsSubstruct.velocity.x / speed);
                    g_Ball.physicsSubstruct.velocity.z = 0.03f * (g_Ball.physicsSubstruct.velocity.z / speed);
                }
            }
            g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
            ballState_thrown_to_holding();
            g_Ball.hitStadiumObjectInd = 1;
        } else if (collKind == 0x30 || collKind == 0x40 || collKind == 0x60 || collKind == 0x61) {
            g_Ball.physicsSubstruct.velocity.x = 0.5f * g_Ball.physicsSubstruct.velocity.x;
            g_Ball.physicsSubstruct.velocity.y = 0.5f * g_Ball.physicsSubstruct.velocity.y;
            g_Ball.physicsSubstruct.velocity.z = 0.5f * g_Ball.physicsSubstruct.velocity.z;
            speed = dolsqrtf2(g_Ball.physicsSubstruct.velocity.x * g_Ball.physicsSubstruct.velocity.x +
                              g_Ball.physicsSubstruct.velocity.z * g_Ball.physicsSubstruct.velocity.z);
            if (speed < 0.03f) {
                if (0.0f == speed) {
                    g_Ball.physicsSubstruct.velocity.x =
                        0.03f * (g_Ball.ballPosition.x / g_Ball.ballDistanceFromHome);
                    g_Ball.physicsSubstruct.velocity.z =
                        0.03f * (g_Ball.ballPosition.z / g_Ball.ballDistanceFromHome);
                } else {
                    g_Ball.physicsSubstruct.velocity.x = 0.03f * (g_Ball.physicsSubstruct.velocity.x / speed);
                    g_Ball.physicsSubstruct.velocity.z = 0.03f * (g_Ball.physicsSubstruct.velocity.z / speed);
                }
            }
            if (g_Ball.ballState == BALL_STATE_THROWN) {
                g_Ball.ballState = BALL_STATE_HELD;
            }
            processFielderAutoCatch();
            g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
            g_Ball.hitStadiumObjectInd = 1;
        } else if (collKind >= TOY_FIELD_PAD_KIND_FIRST && collKind < TOY_FIELD_PAD_KIND_END) {
            if (collKind == 0x70) {
                g_Ball.physicsSubstruct.velocity.x = 0.3f * g_Ball.physicsSubstruct.velocity.x;
                g_Ball.physicsSubstruct.velocity.y = 0.3f * g_Ball.physicsSubstruct.velocity.y;
                g_Ball.physicsSubstruct.velocity.z = 0.3f * g_Ball.physicsSubstruct.velocity.z;
            } else {
                if (g_Minigame.toyField_firstPanelHitCode == 0) {
                    g_Minigame.toyField_firstPanelHitCode = collKind;
                }
                g_Ball.physicsSubstruct.velocity.x = 0.3f * g_Ball.physicsSubstruct.velocity.x;
                g_Ball.physicsSubstruct.velocity.y = 0.3f * g_Ball.physicsSubstruct.velocity.y;
                g_Ball.physicsSubstruct.velocity.z = 0.3f * g_Ball.physicsSubstruct.velocity.z;
            }
        } else {
            if (g_Ball.ballState != BALL_STATE_HIT) {
                g_Ball.physicsSubstruct.velocity.x = 0.05f * g_Ball.physicsSubstruct.velocity.x;
                g_Ball.physicsSubstruct.velocity.y = 0.05f * g_Ball.physicsSubstruct.velocity.y;
                g_Ball.physicsSubstruct.velocity.z = 0.05f * g_Ball.physicsSubstruct.velocity.z;
            } else {
                g_Ball.physicsSubstruct.velocity.x = 0.3f * g_Ball.physicsSubstruct.velocity.x;
                g_Ball.physicsSubstruct.velocity.y = 0.3f * g_Ball.physicsSubstruct.velocity.y;
                g_Ball.physicsSubstruct.velocity.z = 0.3f * g_Ball.physicsSubstruct.velocity.z;
            }
            if (collKind == BALL_COLLISION_TYPE_PIT_WALL || collKind == BALL_COLLISION_TYPE_PIT) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    foulBall();
                } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
                    foulBall();
#if VERSION >= VERSION_JP // the demos can also call a foul after the ball has landed
                } else if (g_Ball.AtBat_ContactResult > BALL_RESULT_TYPE_IN_AIR) {
                    deadBallGroundRuleDouble();
#endif
                } else if (g_Ball.numberOfThrowsDuringPlay == 0) {
                    if (g_Ball.numFieldersWhoHandledBallDuringPlay != 0) {
                        if (g_Ball.bobbleLocation_1fair_2foul == BOBBLE_LOCATION_FOUL) {
                            foulBall();
                        } else {
                            deadBallGroundRuleDouble();
                        }
                    } else if ((collType & BALL_COLLISION_TYPE_FOUL) != 0) {
                        foulBall();
                    } else {
                        deadBallGroundRuleDouble();
                    }
                } else {
                    deadBallGroundRuleDouble();
                }
            }
            g_Ball.wallHitCount = g_Ball.wallHitCount + 1;
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
                g_Ball.wallHitCount = 2;
            }
            g_Ball.currentStarSwing = 0;
            processFielderAutoCatch();
        }

        if (g_d_GameSettings.StadiumID == STADIUM_ID_MARIO_STADIUM ||
            (u8)(g_d_GameSettings.StadiumID - STADIUM_ID_WARIO_PALACE) <= STADIUM_ID_PEACH_GARDEN - STADIUM_ID_WARIO_PALACE ||
            g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE) {
            if (g_Ball.ballPosition.y < 0.005f + g_Ball.groundYForBounces) {
                g_Ball.ballPosition.y = 0.005f + g_Ball.groundYForBounces;
                if (g_Ball.physicsSubstruct.velocity.y < 0.0f) {
                    g_Ball.physicsSubstruct.velocity.y *= -1.0f;
                }
            }
        }
        if (g_Ball.ballIsRollingIndicator != 0 && g_Ball.physicsSubstruct.velocity.y < 0.0f) {
            g_Ball.physicsSubstruct.velocity.y *= -1.0f;
        }
        g_Ball.wallBounceFrames = 3;
        g_Ball.hitWallInd = 1;
        if (g_Ball.framesOnGroundUntilPickedUp < 0xFE) {
            g_Ball.framesOnGroundUntilPickedUp++;
        } else {
            g_Ball.framesOnGroundUntilPickedUp = 0xFF;
        }
        if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0) {
            s32 i;

            for (i = 0; i < NUM_FIELDERS; i++) {
                g_Fielders[i]._01E1 = 0;
            }
        }
    }

    speed = dolsqrtf2(g_Ball.physicsSubstruct.velocity.x * g_Ball.physicsSubstruct.velocity.x +
                      g_Ball.physicsSubstruct.velocity.z * g_Ball.physicsSubstruct.velocity.z);
    if (speed < 0.0001f) {
        g_Ball.physicsSubstruct.velocity.x = 0.0f;
        g_Ball.physicsSubstruct.velocity.z = 0.0f;
    }
    g_Ball.framesSinceLastBounce = 0;
    if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WARIO || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WALUIGI) {
        g_Ball.currentStarSwing = 0;
    }
    g_Ball.warioWaluGarlicIsActive = 0;
}

// .text:0x00006694 size:0x5A4 mapped:0x80645728
void checkForBallDead(void) {
    int collType = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
    BOOL isFoul = g_Ball.collisionCode & BALL_COLLISION_TYPE_FOUL;

    if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z) != 0) {
        isFoul = TRUE;
    }

    if (collType == BALL_COLLISION_TYPE_STRUCTURE && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        switch (g_Ball.AtBat_ContactResult) {
            case BALL_RESULT_TYPE_FOUL:
                deadBallFoul();
                break;
            case BALL_RESULT_TYPE_IN_AIR:
                if (g_Ball.matchFramesAndBallAngle.ballOverWallFrames >= 5) {
                    if (isFoul != 0) {
                        deadBallFoul();
                    } else {
                        deadBallHomeRun();
                    }
                }
                break;
            case BALL_RESULT_TYPE_LANDED:
                if (g_Ball.ballInitialHitDoneInd == 0 && isFoul != 0) {
                    deadBallFoul();
                } else if ((g_Ball.prevCollisionCode & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_STRUCTURE) {
                    deadBallGroundRuleDouble();
                }
                break;
            default:
                setDeadBall_ballDead();
                break;
        }
        if (g_Ball.matchFramesAndBallAngle.ballOverWallFrames == 0) {
            g_Ball.matchFramesAndBallAngle.ballOverWallFrames = 1;
        }
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED && g_Ball.ballInitialHitDoneInd == 0 &&
               g_Ball.ballPosition.z > base_MoundCoordinates[1].z) {
        g_Ball.ballInitialHitDoneInd = 1;
        if (isFoul != 0) {
            recordFoulBall();
        } else {
            g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
                if (foul_isBallWithin3mFair(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
                    QueueTextToDisplay(HUD_BANNER_FAIR, 1);
                }
            }
        }
    }
}

// .text:0x00006620 size:0x74 mapped:0x806456B4
void setValsForPlantCatches(void) {
    if (g_Ball.pauseBallMovementWhenInPlant == 0) {
        g_Ball.pauseBallMovementWhenInPlant = 1;
        g_Ball.ballCughtByPlantInd = 1;
        g_Ball.matchFramesAndBallAngle.framesInsidePlant = 0;
        g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
        g_Ball.currentStarSwing = 0;
        g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
        g_Ball.hitStadiumObjectInd = 1;
#if VERSION >= VERSION_US
        g_Ball.warioWaluGarlicIsActive = 0;
        g_Ball.autoFielderAvoidDropSpotForPeachesStarHit = 0;
#endif
        g_Ball.physicsSubstruct.acceleration.x = zeroCoord;
        g_Ball.physicsSubstruct.acceleration.y = zeroCoord;
        g_Ball.physicsSubstruct.acceleration.z = zeroCoord;
        processFielderAutoCatch();
    }
}

// .text:0x000065F4 size:0x2C mapped:0x80645688
void setBallInactiveVariables(void) {
    g_Ball.pauseBallMovementWhenInPlant = 0;
    g_FieldingLogic.knockoutFinished = 1;
#if VERSION >= VERSION_JP // the demos have no wait after a plant lets go of the ball
    g_Ball.frameCountdownAfterLeavingPlant = 3;
#endif
}

// .text:0x000065C8 size:0x2C mapped:0x8064565C
void incrementBallFramesInsidePlant(void) {
    SATURATING_INCREMENT(g_Ball.matchFramesAndBallAngle.framesInsidePlant);
}

// .text:0x000065A8 size:0x20 mapped:0x8064563C
void ballState_thrown_to_holding(void) {
    if (g_Ball.ballState == BALL_STATE_THROWN) {
        g_Ball.ballState = BALL_STATE_HELD;
    }
}

// .text:0x00006530 size:0x78 mapped:0x806455C4
#if VERSION >= VERSION_US
void chompCollision_processStarHitVariables(void) {
    g_Ball.hitStadiumObjectInd = 1;
    ballState_thrown_to_holding();
    g_Ball.currentStarSwing = 0;
    g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = 0;
    g_Ball.hitStadiumObjectInd = 1;
    g_Ball.warioWaluGarlicIsActive = 0;
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
    g_Ball.autoFielderAvoidDropSpotForPeachesStarHit = 0;
#endif
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    processFielderAutoCatch();
}
#endif
