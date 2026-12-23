/* dolsqrtf2() is only ever inlined in this file. With the header's default
 * `extern` linkage MWCC also materialises its out-of-line copy's _half/_three
 * local statics at the head of this TU's .rodata, shifting every
 * constant-pool entry 16 bytes past the offsets the linked module has. */

#include "game/fielding/fielder_ai.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/fielding/fielder.h"
#include "game/ball/collision_primitives.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/fielding/fielder_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/stat_lookups.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/math/game_math.h"
#include "stl/math.h"
#define REP_HEADER_DATA_FN getRepHeaderData_fielderAi
#include "header_rep_data.h"
#include "game/sound/m_sound.h"
#include "main/system/sub.h"
#include "game/frame_counts.h"
#include "main/system/video_rate.h"
#include "HugeAnimStruct.h"
#include "game/animation/star_sparks.h"
#include "game/match_setup/roster_init.h"
#include "game/ball/ball_physics.h"
#include "game/baserunning/play_result_tracking.h"
#include "game/math/saturating_increment.h"
#include "game/match_setup/ai_tables.h"
#include "game/match_setup/character_constants.h"
#include "main/effects/hand_foot_effects.h"


// fielderDesperationLevel value when the runner is not a threat (not on the
// field, or on a base with no throw or force against it). Real levels are 0 to 8.
#define DESPERATION_LEVEL_NO_THREAT 9

// A throw strategy is a base (0 to 3) for a throw to that base. Adding this
// makes it a wait: the strategy is >= this, and fielderAI_runOrThrowToBase then
// sets locationThrownTo to COVER_LOCATION_NONE instead of throwing.
#define THROW_STRAT_WAIT_OFFSET 10

// One nibble per base in hexMovementsInEachBaseline1for2back4stop, for the
// runner who started the at-bat on that base (originalBaseOfRunnerInThisBaseline).
typedef enum _BASELINE_MOVEMENT {
    BASELINE_MOVEMENT_FORWARDS = 1,
    BASELINE_MOVEMENT_BACKWARDS = 2,
    BASELINE_MOVEMENT_STOPPED = 4,
} BASELINE_MOVEMENT;

static s32 fielderDesperationLevel[42];
static s32 framesRunnerIsOutOfReach[RUNNER_SLOT_COUNT];
static s32 runningStratToMakePlay[RUNNER_SLOT_COUNT];
static s32 throwStratToMakePlay[RUNNER_SLOT_COUNT];
// One nibble per base the runner has reached (int of fractionalBasesRan), laid
// out like RUNNER_BIT_*: 0x1 batter, 0x10 first, 0x100 second, 0x1000 third.
static s32 hexBaserunnerTracker;
static s32 numRunnersOnField;
static s32 urgencyLevel;
static s32 enoughTimeToGetLeadRunnerAt2B;
// Indexed by base. The value is the runner's slot, which is the base they
// started the at-bat on (RUNNER_SLOT_FROM_*), or -1 if no runner is there.
static s32 originalBaseOfRunnerInThisBaseline[NUM_BASES];
// One nibble per runner slot: RUNNER_BIT(slot), not per base.
static u32 runnersInStartingBaselineBits;
static u32 hexMovementsInEachBaseline1for2back4stop;
static u8 indBallNearBaselineWhereRunnerIs[RUNNER_SLOT_COUNT];
static s32 lbl_3_bss_17F8[1];

static inline f32 distanceXZ(f32 x1, f32 z1, f32 x2, f32 z2) {
    f32 dx = x1 - x2;
    f32 dz = z1 - z2;
    f32 sqx = dx * dx;
    f32 sqz = dz * dz;
    return dolsqrtf2(sqx + sqz);
}

static inline void setThrowStrategy(int runner, int throwStrat, int frames, int framesToBase) {
    throwStratToMakePlay[runner] = throwStrat;
    runningStratToMakePlay[runner] = -1;
    framesRunnerIsOutOfReach[runner] = frames - framesToBase;
}

static inline void setRunStrategy(int runner, int runStrat, int frames, int framesToBase) {
    runningStratToMakePlay[runner] = runStrat;
    throwStratToMakePlay[runner] = -1;
    framesRunnerIsOutOfReach[runner] = frames - framesToBase;
}

static inline int fielderChemistry(int a, int b) {
    return calculateChemistry(g_GameLogic.teamFielding, g_Fielders[a].CharID, g_Fielders[b].CharID);
}

// .text:0x000ABDD0 size:0xC28 mapped:0x806EAE64
void makeThrowVariables(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 targetX;
    f32 targetZ;
    f32 xDist;
    f32 zDist;
    f32 throwAngle;
    f32 throwSpeed;
    f32 armSpeed;
    int loc;
    int chem;
    int prob;
    int rng;
    int i;
    f32 groundSpeed;

    g_FieldingLogic.IsChemistryThrow = 0;
    g_Ball.IsAntichemistryThrow = 0;
    g_Ball.ballPosition.x = fielder->pos.x + g_Ball.offsetWhilePickedUpHistory[0].x;
    g_Ball.ballPosition.y = fielder->pos.y + g_Ball.offsetWhilePickedUpHistory[0].y;
    g_Ball.ballPosition.z = fielder->pos.z + g_Ball.offsetWhilePickedUpHistory[0].z;
    g_Ball.offsetWhilePickedUpHistory[0].x = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].y = 0.0f;
    g_Ball.offsetWhilePickedUpHistory[0].z = 0.0f;
    if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
        targetX = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].x;
        targetZ = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].z;
        g_Ball.fielderBeingThrownTo = g_FieldingLogic.fielderAssignedLocationIndex[g_FieldingLogic.locationThrownTo];
        chem = fielderChemistry(fielderIndex, g_Ball.fielderBeingThrownTo);
        if (chem >= chemThresholds[0] &&
            g_FieldingLogic.locationThrownTo == g_Fielders[g_Ball.fielderBeingThrownTo].baseCurrentlyOn) {
            g_FieldingLogic.IsChemistryThrow = 1;
        }
        if (chem < chemThresholds[1]) {
            prob = LERPToNewRange_Float(chem, 0, 100, badChemistryThrowProb[0], badChemistryThrowProb[1]);
            rng = RandomInt_Game(100);
            if (!ACTIVE_TUTORIAL() && rng < prob) {
                f32 sqx;
                f32 dist;
                int angle;
                int angleOffset;
                int turnLeftInd;
                int offsetAngle;

                xDist = targetX - g_Ball.ballPosition.x;
                zDist = targetZ - g_Ball.ballPosition.z;
                g_Ball.IsAntichemistryThrow = 1;
                sqx = xDist * xDist;
                dist = dolsqrtf2(sqx + zDist * zDist);
                angle = calculateAngleFromCoordinates(xDist, zDist);
                angleOffset = RandomInt_Game_Range(specialFielderActionConstants[VIDEO_RATE].antiChemistryThrowAngleMin, specialFielderActionConstants[VIDEO_RATE].antiChemistryThrowAngleMax);
                turnLeftInd = RandomInt_Game(2);
                offsetAngle = angle - angleOffset;
                if (turnLeftInd != 0) {
                    offsetAngle = angle + angleOffset;
                }
                getComponentsFromSAng(offsetAngle, &xDist, &zDist);
                xDist = xDist * dist;
                zDist = zDist * dist;
                targetX = g_Ball.ballPosition.x + xDist;
                targetZ = g_Ball.ballPosition.z + zDist;
            }
        }
    } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF &&
               g_FieldingLogic.cutoffFielderIndex >= 0 && g_FieldingLogic.cutoffFielderIndex != fielderIndex) {
        setCutoffThrowTargetLocation(&targetX, &targetZ);
    } else {
        fielderAIGetMoundThrowTarget(&targetX, &targetZ);
    }
    g_Ball.throwTarget.x = targetX;
    g_Ball.throwTarget.z = targetZ;
    armSpeed = (u8)getThrowSpeedBasedOnArmStrengthStat(fielder->throwingArm);
    if (g_FieldingLogic.longWindupBoostInd != 0) {
        if (g_FieldingLogic.throwWindUpFrameCounter > 0x3c) {
            g_FieldingLogic.throwSpeedType -= 2;
        } else if (g_FieldingLogic.throwWindUpFrameCounter > 0x28) {
            g_FieldingLogic.throwSpeedType -= 1;
        }
        g_FieldingLogic.longWindupBoostInd = 0;
    }
    if (g_FieldingLogic.IsChemistryThrow != 0) {
        if (g_FieldingLogic.throwSpeedType != THROW_SPEED_TYPE_BOOST_3 && g_FieldingLogic.throwSpeedType <= THROW_SPEED_TYPE_NORMAL) {
            g_FieldingLogic.throwSpeedType = g_FieldingLogic.throwSpeedType - 1;
            playSoundEffect(SFX_CHEMISTRY_LINK);
        } else {
            g_FieldingLogic.IsChemistryThrow = 2;
        }
        if (!g_d_GameSettings.exhibitionMatchInd && scoutState.humanTeam == g_GameLogic.teamFielding) {
            starMissionsQuantityBased(STAR_MISSION_EVENT_CHEMISTRY_THROW, fielder->rosterLocation);
        }
    }
    throwSpeed = armSpeed / 200.0f;
    loc = g_FieldingLogic.locationThrownTo;
    if (loc == COVER_LOCATION_CUTOFF || loc == COVER_LOCATION_MOUND_CUTOFF) {
        initializeThrowAngle_Speed_Length(0, &throwAngle, &throwSpeed);
    } else {
        initializeThrowAngle_Speed_Length(
            g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[loc]].numFramesToGetToAutoLocation, &throwAngle,
            &throwSpeed);
    }
    g_Ball.physicsSubstruct.velocity.y = throwSpeed * (f32)sin(throwAngle);
    groundSpeed = throwSpeed * (f32)cos(throwAngle);
    xDist = g_Ball.throwTarget.x - g_Ball.ballPosition.x;
    zDist = g_Ball.throwTarget.z - g_Ball.ballPosition.z;
    throwAngle = atan2(zDist, xDist);
    g_Ball.physicsSubstruct.velocity.x = groundSpeed * (f32)cos(throwAngle);
    g_Ball.physicsSubstruct.velocity.z = groundSpeed * (f32)sin(throwAngle);
    if (g_Ball.numThrowsDuringPlay < 0xfe) {
        g_Ball.numThrowsDuringPlay++;
    } else {
        g_Ball.numThrowsDuringPlay = 0xff;
    }
    g_Ball.framesSinceThrowStarted = 0;
    g_Ball.ballState = BALL_STATE_THROWN;
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    g_Ball.baseBallAndFielderAreOn = -1;
    g_Ball.ballIsLooseInd_unused = 0;
    g_Ball.fielderAboutToGetBall_hasBall = -1;
    g_Ball.thrownBallHasHitGround = 0;
    g_Ball.throwingFielder = fielderIndex;
    g_Ball.matchFramesAndBallAngle.unused_framesHeldBeforeThrow = g_Ball.timeSinceBallPickedUp;
    g_Ball.timeSinceBallPickedUp = -1;
    g_Ball.ballZoneFromHomeAtStartOfThrow = g_Ball.ballZoneAwayFromHome;
    g_Ball.throwStartingLocation.x = g_Ball.ballPosition.x;
    g_Ball.throwStartingLocation.z = g_Ball.ballPosition.z;
    g_Ball.ballIsRollingIndicator = 0;
    g_FieldingLogic.unused_always0 = 0;
    g_FieldingLogic.unused_targetBaseOutType = 0;
    fielder->currentVelocity = 0.0f;
    fielder->const_60 = 60;
    fielder->standingStillInd = 1;
    fielder->always0_notStandingStillInd = 0;
    g_Pitcher.pickOffLoc = PICKOFF_TARGET_NONE;
    g_FieldingLogic.locThrownTo2 = g_FieldingLogic.locationThrownTo;
    g_FieldingLogic.tagAnimationCountdown = 0;
    g_FieldingLogic.baseFielderIsOn = -1;
    g_FieldingLogic.targetBaseLockFrames = 0;
    g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_NONE;
    g_Ball.throwDistance = distanceXZ(g_Ball.throwTarget.x, g_Ball.throwTarget.z, g_Ball.ballPosition.x,
                                      g_Ball.ballPosition.z);
    if (g_FieldingLogic.cutoffFielderIndex == fielderIndex) {
        g_FieldingLogic.cutoffFielderIndex = FIELDING_POSITION_NONE;
    }
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            g_Runners[i].baseReachedAtTimeOfThrow = g_Runners[i].currentBase;
        } else {
            g_Runners[i].baseReachedAtTimeOfThrow = -1;
        }
    }
    liveBallHitPhysics(LIVE_BALL_PHYSICS_NO_FRAME);
    if (g_FieldingLogic.throwSpeedType <= THROW_SPEED_TYPE_BOOST_1 && g_FieldingLogic.smash0_normalThrow1 == 0) {
        playSoundEffectAtPosition(SFX_THROW_NORMAL, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                          g_Ball.ballPosition.z);
    } else {
        playSoundEffectAtPosition(SFX_THROW_FAST, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                          g_Ball.ballPosition.z);
    }
    checkForLateThrowError(fielderIndex);
    if (g_FieldingLogic.IsChemistryThrow != 0) {
        playCharacterSound(fielder->CharID, VOICE_HAPPY);
    } else if (g_Ball.IsAntichemistryThrow != 0) {
        playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
    } else {
        playCharacterSound(fielder->CharID, VOICE_RELEASE_FAST);
    }
}

// .text:0x000AB5B0 size:0x820 mapped:0x806EA644
void initializeThrowAngle_Speed_Length(int framesForFielderToGetToLoc, f32* throwAngle, f32* throwSpeed) {
    f32 speed;
    f32 pastReceiver;
    f32 reduceGravity;
    f32 airFactor;
    f32 destY;
    f32 receiverY;
    f32 targetDist;
    f32 angle;
    f32 angleDelta;
    f32 bestAngle;
    f32 lastAngle;
    f32 groundY;
    f32 groundSpeed;
    f32 ySpeed;
    f32 yPos;
    f32 actualDist;
    f32 dx;
    f32 dz;
    f32 gravity;
    int yType;
    int prevYType;
    int laserAbility;
    int loopCounter;
    int slowdowns;
    int frames;
    f32 sqx;
    f32 sqz;
    InMemFielder* receiver;

    speed = *throwSpeed;
    pastReceiver = -9999.9f;
    yType = 0;
    reduceGravity = 0.0f;
    airFactor = 1.0f - (f32)g_Ball.airResistance / 10000.0f;
    prevYType = 0;
    destY = 0.2f;
    g_FieldingLogic.lastThrowWasLaser = 0;
    laserAbility = checkFieldingStat(g_GameLogic.teamFielding, g_Fielders[g_Ball.fielderWBallIndex].rosterLocation,
                                     FIELDING_ABILITY_LASER);
    if (laserAbility != 0) {
        if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_HOME) {
            if (g_RunningLogic.runnersByCurrentBaseMask & RUNNER_BIT_ON_THIRD) {
                g_FieldingLogic.laserThrowInFlight = 1;
                g_FieldingLogic.lastThrowWasLaser = 1;
                playSoundEffect(SFX_FIELDING_ABILITY);
            }
        // Never true: this branch runs only when locationThrownTo is not HOME,
        // and the test below needs it to be HOME.
        } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_HOME && (g_RunningLogic.runnersByCurrentBaseMask & (RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD))) {
            g_FieldingLogic.laserThrowInFlight = 1;
            g_FieldingLogic.lastThrowWasLaser = 1;
            playSoundEffect(SFX_FIELDING_ABILITY);
        }
    }
    receiver = &g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[g_FieldingLogic.locationThrownTo]];
    receiverY = receiver->hitbox[3] - 0.2f;
    if (0.2f < 0.5f * receiverY) {
        destY = 0.5f * receiverY;
    }
    dx = g_Ball.throwTarget.x - g_Ball.ballPosition.x;
    dz = g_Ball.throwTarget.z - g_Ball.ballPosition.z;
    sqx = dx * dx;
    sqz = dz * dz;
    targetDist = dolsqrtf2(sqx + sqz);
    angle = 0.0f;
    bestAngle = angle;
    angleDelta = 0.025f;
    if (g_FieldingLogic.throwSpeedType <= THROW_SPEED_TYPE_SLOW_3) {
        if (g_FieldingLogic.smash0_normalThrow1 == 0) {
            if (g_FieldingLogic.throwSpeedType != THROW_SPEED_TYPE_BOOST_3) {
                g_FieldingLogic.throwSpeedType--;
            }
        } else if (g_FieldingLogic.smash0_normalThrow1 == 2 && g_FieldingLogic.throwSpeedType < THROW_SPEED_TYPE_SLOW_3) {
            g_FieldingLogic.throwSpeedType++;
        }
    }
    switch (g_FieldingLogic.throwSpeedType) {
    case THROW_SPEED_TYPE_BOOST_3:
        speed *= 1.3f;
        break;
    case THROW_SPEED_TYPE_BOOST_2:
        speed *= 1.2f;
        break;
    case THROW_SPEED_TYPE_BOOST_1:
        speed *= 1.1f;
        break;
    case THROW_SPEED_TYPE_SLOW_1:
        speed *= 0.9f;
        break;
    case THROW_SPEED_TYPE_SLOW_2:
        speed *= 0.8f;
        break;
    case THROW_SPEED_TYPE_SLOW_3:
        speed *= 0.7f;
        break;
    case THROW_SPEED_TYPE_FIXED_LOW:
        speed = 0.35f;
        if (targetDist < 10.0f) {
            speed = 0.3f;
        } else if (targetDist < 15.0f) {
            speed = 0.325f;
        }
        break;
    case THROW_SPEED_TYPE_LOB:
        speed = 0.25f;
        angle = 0.6f;
        bestAngle = angle;
        break;
    case THROW_SPEED_TYPE_FIXED_MID:
        speed = 0.55f;
        break;
    case THROW_SPEED_TYPE_NO_CHANGE:
        break;
    }
    if (g_FieldingLogic.smashThrowInd != 0) {
        reduceGravity = smashStealLaserThrowModifiers[0];
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL && g_Ball.fielderWBallIndex == FIELDING_POSITION_CATCHER &&
            g_Ball.framesSinceHit <= 130) {
            speed *= smashStealLaserThrowModifiers[1];
        }
    }
    if (g_FieldingLogic.laserThrowInFlight != 0) {
        speed *= smashStealLaserThrowModifiers[2];
    }
    loopCounter = 0;
    groundY = 0.0f;
    slowdowns = 0;
    do {
        groundSpeed = speed * (f32)cos(angle);
        ySpeed = speed * (f32)sin(angle);
        yPos = g_Ball.ballPosition.y;
        actualDist = 0.0f;
        gravity = g_Ball.physicsSubstruct.gravity;
        frames = 0;
        while (frames < 900) {
            frames++;
            groundSpeed *= airFactor;
            actualDist += groundSpeed;
            ySpeed -= gravity;
            ySpeed += reduceGravity;
            ySpeed *= airFactor;
            yPos += ySpeed;
            if (actualDist > targetDist) {
                if (yPos < destY) {
                    yType = 2;
                } else if (yPos < receiverY) {
                    yType = 3;
                } else {
                    yType = 4;
                }
                break;
            }
            if (yPos < groundY) {
                yType = 1;
                break;
            }
        }
        if (frames < framesForFielderToGetToLoc && slowdowns < 5 && yType != 1) {
            g_FieldingLogic.laserThrowInFlight = 0;
            slowdowns++;
            speed *= 0.9f;
            g_FieldingLogic.lastThrowWasLaser = 0;
            angle += angleDelta;
        } else {
            if (yType == 1) {
                if (prevYType >= 2) {
                    break;
                }
                if (actualDist - targetDist > pastReceiver) {
                    bestAngle = angle;
                    pastReceiver = actualDist - targetDist;
                    angle += angleDelta;
                } else {
                    angle = 0.5f * (bestAngle + angle);
                }
            } else if (yType == 2) {
                if (prevYType <= 1) {
                    bestAngle = angle;
                    angle += angleDelta;
                    angleDelta *= 0.95f;
                } else if (prevYType == 4) {
                    bestAngle = angle;
                    angle = 0.5f * (lastAngle + angle);
                    angleDelta *= 0.95f;
                } else {
                    if (!(yPos > pastReceiver)) {
                        break;
                    }
                    bestAngle = angle;
                    angle += angleDelta;
                }
                pastReceiver = yPos;
            } else if (yType == 3) {
                bestAngle = angle;
                break;
            } else if (yType == 4) {
                if (prevYType <= 2) {
                    bestAngle = angle;
                    if (loopCounter == 0) {
                        angle -= angleDelta;
                    } else {
                        angle = 0.5f * (lastAngle + angle);
                    }
                } else {
                    if (!(yPos < pastReceiver)) {
                        break;
                    }
                    bestAngle = angle;
                    angle -= angleDelta;
                    angleDelta *= 0.95f;
                }
                pastReceiver = yPos;
            }
            lastAngle = bestAngle;
            prevYType = yType;
        }
        loopCounter++;
    } while (loopCounter < 12);
    if (yType == 1) {
        actualDist = targetDist - actualDist;
        if (actualDist > 14.0f && actualDist < 20.0f && g_FieldingLogic.locationThrownTo == COVER_LOCATION_HOME &&
            g_Ball.ballAngleFromHome > 952 && g_Ball.ballAngleFromHome < 1096) {
            bestAngle += 0.015f;
        }
        frames = 600;
    }
    *throwAngle = bestAngle;
    *throwSpeed = speed;
    g_Ball.framesUntilThrowReachesDest = frames;
    g_Ball.throwTimeEstimatesCompleteInd = 0;
    if (g_FieldingLogic.laserThrowInFlight != 0) {
        starSparks_startForFieldingAbility(hugeAnimStruct.objects[g_Ball.fielderWBallIndex], FIELDING_ABILITY_LASER);
    }
}

// .text:0x000AB554 size:0x5C mapped:0x806EA5E8
void fn_3_AB554(void) {
    if (g_FieldingLogic._010d == 0) {
        return;
    }
    if (g_Ball.timeSinceBallPickedUp >= 0 && g_Ball.timeSinceBallPickedUp < FRAMES(40)) {
        if (g_FieldingLogic.locationThrownTo < 0) {
            return;
        }
        g_FieldingLogic._010c = 1;
        g_FieldingLogic._010d = 0;
        return;
    }
    g_FieldingLogic._010d = 0;
}

// .text:0x000AAFF0 size:0x564 mapped:0x806EA084
void setCutoffThrowTargetLocation(f32* targetX, f32* targetZ) {
    InMemFielder* cutoff;
    f32 len;
    f32 stepX;
    f32 stepZ;
    f32 jog;
    int frames;

    cutoff = &g_Fielders[g_FieldingLogic.cutoffFielderIndex];
    frames = estimatedThrowFramesFromBallHolder(cutoff->pos.x, cutoff->pos.z);
    if (cutoff->numFramesToGetToAutoLocation < frames - 5) {
        *targetX = cutoff->IntendedLocation.x;
        *targetZ = cutoff->IntendedLocation.z;
    } else {
        stepX = cutoff->IntendedLocation.x - cutoff->pos.x;
        stepZ = cutoff->IntendedLocation.z - cutoff->pos.z;
        len = dolsqrtf2(stepX * stepX + stepZ * stepZ) == 0.0f ? 1.0f : dolsqrtf2(stepX * stepX + stepZ * stepZ);
        if (len <= 0.1f) {
            len = 0.1f;
        }
        stepX = stepX / len;
        stepZ = stepZ / len;
        jog = 0.9f * cutoff->joggingSpeed;
        stepX *= jog;
        stepZ *= jog;
        *targetX = stepX * (frames - 10) + cutoff->pos.x;
        *targetZ = stepZ * (frames - 10) + cutoff->pos.z;
    }
    g_Ball.fielderBeingThrownTo = g_FieldingLogic.cutoffFielderIndex;
}

// .text:0x000AAC84 size:0x36C mapped:0x806E9D18
void fielderAIGetMoundThrowTarget(f32* outX, f32* outZ) {
    int receiverIdx = g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND];
    int frames;

    if (receiverIdx < 0) {
        *outX = base_MoundCoordinates[COVER_LOCATION_MOUND].x;
        *outZ = base_MoundCoordinates[COVER_LOCATION_MOUND].z;
        g_Ball.ballIsLooseInd_unused = 1;
        g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
        return;
    }
    frames = estimatedThrowFramesFromBallHolder(g_Fielders[receiverIdx].pos.x, g_Fielders[receiverIdx].pos.z);
    frames -= 10;
    if (g_Fielders[receiverIdx].numFramesToGetToAutoLocation < frames) {
        *outX = g_Fielders[receiverIdx].IntendedLocation.x;
        *outZ = g_Fielders[receiverIdx].IntendedLocation.z;
    } else {
        *outX = frames * g_Fielders[receiverIdx].velocityX + g_Fielders[receiverIdx].pos.x;
        *outZ = frames * g_Fielders[receiverIdx].velocityZ + g_Fielders[receiverIdx].pos.z;
    }
    g_Ball.fielderBeingThrownTo = receiverIdx;
}

// .text:0x000AABF8 size:0x8C mapped:0x806E9C8C
BOOL isPitcherCutoffPossible(void) {
    int fielderIdx = g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND];

    if (fielderIdx == -1) {
        return FALSE;
    }
    if (g_FieldingLogic.playerAtMoundCutoffLocation != 1) {
        return FALSE;
    }
    if (g_Fielders[fielderIdx].locationResponsibleForCovering != COVER_LOCATION_MOUND_CUTOFF) {
        return FALSE;
    }
    if (g_Fielders[g_Ball.fielderWBallIndex].distanceToMound < 10.0f) {
        return FALSE;
    }
    return TRUE;
}

// .text:0x000AAA3C size:0x1BC mapped:0x806E9AD0
void fielderAI_checkRundownToss(int fielderIdx) {
    InMemFielder* fielder = &g_Fielders[fielderIdx];

    if (g_FieldingLogic.ballHolderTargetBase_stored < 0 || g_FieldingLogic.locationThrownTo < 0 ||
        g_FieldingLogic.locationThrownTo > COVER_LOCATION_THIRD) {
        return;
    }
    if (fielder->distanceToBases[g_FieldingLogic.locationThrownTo] > 10.0f &&
        g_FieldingLogic.tagChaseFromBase < 0) {
        return;
    }
    if (g_FieldingLogic.locationThrownTo == g_FieldingLogic.ballHolderTargetBase_stored &&
        g_FieldingLogic.runnerChasingAfter_stored >= 0 && g_FieldingLogic.runnerChasingAfter_stored <= RUNNER_SLOT_COUNT - 1 &&
        (g_FieldingLogic.tagChaseFromBase ==
             g_Runners[g_FieldingLogic.runnerChasingAfter_stored].nextBase ||
         g_FieldingLogic.tagChaseFromBase ==
             g_Runners[g_FieldingLogic.runnerChasingAfter_stored].currentBase)) {
        g_FieldingLogic.setThrowSpeedTypeTo9Ind = 1;
    }
    if (g_FieldingLogic.ballHolderTargetBase_stored == BALL_HOLDER_TARGET_CHASE_RUNNER && g_FieldingLogic.runnerChasingAfter_stored >= 0 &&
        g_FieldingLogic.runnerChasingAfter_stored <= RUNNER_SLOT_COUNT - 1 &&
        g_Runners[g_FieldingLogic.runnerChasingAfter_stored].runnerStatus ==
            RUNNER_STATUS_ON_FIELD &&
        g_FieldingLogic.locationThrownTo ==
            g_Runners[g_FieldingLogic.runnerChasingAfter_stored].baseRunningTowards) {
        g_FieldingLogic.setThrowSpeedTypeTo9Ind = 1;
    }
    if (g_FieldingLogic.setThrowSpeedTypeTo9Ind != 0 && g_FieldingLogic.locationThrownTo >= 0 &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
        f32 dx = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].x - fielder->pos.x;
        f32 dz = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].z - fielder->pos.z;
        if (calculateDiffInAngles(game_atan2(dx, dz), fielder->desiredMovementDirection) > 0x40) {
            g_FieldingLogic.setThrowSpeedTypeTo9Ind = 0;
        }
    }
}

// .text:0x000A9D20 size:0xD1C mapped:0x806E8DB4
void autoMovement10_HasBall(int fielderIndex) {
    // Kept gotos: the buffered-throw check is shared by three cases that the original tests in this order.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    BOOL tagOutRelated = FALSE;
    int i;

    if (g_FieldingLogic.targetBaseLockFrames != 0) {
        g_FieldingLogic.targetBaseLockFrames--;
    }
    if (fielder->onFire != 0) {
        if (g_Ball.fielderWBallIndex == fielderIndex) {
            knockBallLoose(fielderIndex, 2);
            g_FieldingLogic.knockoutFinished = 1;
            g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
            return;
        }
        fielderOnFirePosAndVelo(fielderIndex);
        return;
    }
    if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
        knockOut_setPosAndVelo(fielderIndex);
        fielder->hitKnockbackCountdown = 0;
        return;
    }
    if (fielder->bodyCheckResult != BODY_CHECK_RESULT_NONE) {
        fielderBodyCheck_setStatus_Pos_Velo(fielderIndex);
    } else if (fielder->hitKnockbackCountdown != 0) {
        fielderKnockback(fielderIndex);
    } else if (fielder->stunFramesOnFireBall != 0) {
    } else if (fielder->isJump != 0) {
        jumpSetPosAndVelo(fielderIndex);
    } else {
        if (fielder->runningCatchCountDown != 0) {
            runningCatch_updatePositionAndVelocity(fielderIndex);
            goto humanInput;
        }
        if (fielder->catchAnimKind == CATCH_ANIM_KIND_DIVE && fielder->animatingActionInd != 0) {
            goto humanInput;
        }
        if (fielder->wallJumpStatus != WALL_JUMP_STATUS_NONE) {
            if (fielder->wallJumpStatus >= WALL_JUMP_STATUS_JUMPING_OFF) {
                walljump_calculateJumpedOffWallPositionAndVelocity(fielderIndex);
            }
        } else if (fielder->clamberStatus != CLAMBER_STATUS_NONE) {
            if (fielder->clamberStatus < CLAMBER_STATUS_JUMP_OFF_DELAYED) {
                fielder->clamberStatus = CLAMBER_STATUS_JUMP_OFF_DELAYED;
            }
            clamberJumpOffWall(fielderIndex);
        } else if (fielder->catchAnimLockInd != 0 &&
                   (g_FieldingLogic.quickThrowInd == 0 ||
                    (g_Ball.timeSinceBallPickedUp > 0 && g_Ball.timeSinceBallPickedUp < THROW_BUFFER_FRAMES))) {
        humanInput: // goto: copying this 3-line block or testing again changed the code
            checkForBufferedThrow();
            tagOutRelated = TRUE;
            g_FieldingLogic.bufferedThrowFrames = 0;
        } else {
            if (g_FieldingLogic.fielderTagType != FIELDER_TAG_NONE) {
                fielder_continueTag(fielderIndex);
                return;
            }
            if (fielder->fielderMadeThrow != 0) {
                SATURATING_INCREMENT(fielder->framesSinceThrowWasMade);
                if (fielder->framesSinceThrowWasMade < fielder->const_60) {
                    if (g_Ball.ballState == BALL_STATE_HELD) {
                        fielder->framesSinceThrowWasMade = fielder->const_60;
                    }
                    return;
                }
                if (fielder->coverRole == COVER_ROLE_BASE) {
                    s16* assigned = g_FieldingLogic.fielderAssignedLocationIndex;
                    s16 currentAssigned = assigned[fielder->locationResponsibleForCovering];

                    if (currentAssigned != fielderIndex && currentAssigned >= 0) {
                        ifCurrentFielderIsTakingOverBaseCovering(currentAssigned, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
                    }
                    ifCurrentFielderIsTakingOverBaseCovering(fielderIndex, AUTO_MOVEMENT_COVER_BASE);
                    assigned[fielder->locationResponsibleForCovering] = fielderIndex;
                } else {
                    ifCurrentFielderIsTakingOverBaseCovering(fielderIndex, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
                }
                fielder->framesSinceThrowWasMade = 0;
                fielder->fielderMadeThrow = 0;
                return;
            }
            fielderAITrackBaserunners();
            if (g_FieldingLogic.locationThrownTo < 0) {
                if (fielder->autoFielderInd != 0) {
                    fielderAIDecideWhatRunnerToTarget(fielderIndex);
                } else if (g_FieldingLogic.bodyCheckResult == BODY_CHECK_RESULT_NONE) {
                    fielderHasBall();
                    if (g_FieldingLogic.ballHolderTargetBase >= 0) {
                        fielderChasingAI(fielderIndex);
                    } else {
                        g_FieldingLogic.chaseTargetBase = -1;
                    }
                }
                {
                    f32 vx = fielder->velocityX;
                    f32 vz = fielder->velocityZ;
                    f32 sqx = vx * vx;
                    f32 sqz = vz * vz;

                    fielder->currentVelocity = dolsqrtf2(sqx + sqz);
                }
#if VERSION >= VERSION_JP // the demos don't check that this fielder still covers the base
                if (g_FieldingLogic.locationThrownTo == fielder->locationResponsibleForCovering &&
                    g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] ==
                        fielderIndex) {
#else
                if (g_FieldingLogic.locationThrownTo == fielder->locationResponsibleForCovering) {
#endif
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
                }
                if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
                    g_Ball.throwDestination.x = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].x;
                    fielder->throwTarget.x = g_Ball.throwDestination.x;
                    fielder->throwTarget.y = 0.0f;
                    g_Ball.throwDestination.y = 0.0f;
                    g_Ball.throwDestination.z = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].z;
                    fielder->throwTarget.z = g_Ball.throwDestination.z;
                } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
                    int cutoff = g_FieldingLogic.cutoffFielderIndex;

                    if (cutoff != fielderIndex) {
                        g_Ball.throwDestination.x = g_Fielders[cutoff].pos.x;
                        fielder->throwTarget.x = g_Ball.throwDestination.x;
                        fielder->throwTarget.y = 0.0f;
                        g_Ball.throwDestination.y = 0.0f;
                        g_Ball.throwDestination.z = g_Fielders[cutoff].pos.z;
                        fielder->throwTarget.z = g_Ball.throwDestination.z;
                    } else {
                        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
                    }
                } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_MOUND_CUTOFF) {
                    BOOL pitcherCutoffPossible;
                    s16 mound = g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND];

                    if (mound == -1) {
                        pitcherCutoffPossible = 0;
                    } else if (g_FieldingLogic.playerAtMoundCutoffLocation != 1) {
                        pitcherCutoffPossible = 0;
                    } else if (g_Fielders[mound].locationResponsibleForCovering != COVER_LOCATION_MOUND_CUTOFF) {
                        pitcherCutoffPossible = 0;
                    } else if (g_Fielders[g_Ball.fielderWBallIndex].distanceToMound < 10.0f) {
                        pitcherCutoffPossible = 0;
                    } else {
                        pitcherCutoffPossible = 1;
                    }
                    if (pitcherCutoffPossible) {
                        g_Ball.throwDestination.x = base_MoundCoordinates[COVER_LOCATION_MOUND].x;
                        fielder->throwTarget.x = g_Ball.throwDestination.x;
                        fielder->throwTarget.y = 0.0f;
                        g_Ball.throwDestination.y = 0.0f;
                        g_Ball.throwDestination.z = base_MoundCoordinates[COVER_LOCATION_MOUND].z;
                        fielder->throwTarget.z = g_Ball.throwDestination.z;
                    } else {
                        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
                    }
                }
                g_FieldingLogic.setThrowSpeedTypeTo9Ind = 0;
                fielderAI_checkRundownToss(fielderIndex);
                if (g_FieldingLogic.locationThrownTo >= 0) {
                    g_FieldingLogic.ballHolderTargetBase = -1;
                    fielderAIChooseThrowSpeed();
                    initialize_runnersBeingTargetedWhileBatterCanBeForcedOut();
                }
                setFielder215(fielderIndex);
            } else {
                if (fielder->throwWindUpFrames != 0) {
                    fielder->throwWindUpFrames--;
                    return;
                }
                {
                    f32 vx = fielder->velocityX;
                    f32 vz = fielder->velocityZ;
                    f32 sqx = vx * vx;
                    f32 sqz = vz * vz;

                    fielder->currentVelocity = dolsqrtf2(sqx + sqz);
                }
                if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
                    g_Ball.throwDestination.x = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].x;
                    fielder->throwTarget.x = g_Ball.throwDestination.x;
                    fielder->throwTarget.y = 0.0f;
                    g_Ball.throwDestination.y = 0.0f;
                    g_Ball.throwDestination.z = base_MoundCoordinates[g_FieldingLogic.locationThrownTo].z;
                    fielder->throwTarget.z = g_Ball.throwDestination.z;
                }
                g_FieldingLogic.throwWindUpFrameCounter++;
                if (g_FieldingLogic.throwWindupAnimationDoneInd == 0) {
                    return;
                }
                makeThrowVariables(fielderIndex);
                g_FieldingLogic.throwWindupAnimationDoneInd = 0;
                fielder->fielderMadeThrow = 1;
                fielder->framesSinceThrowWasMade = 0;
                g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
                g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_NONE;
            }
        }
        if (g_Ball.fielderWBallIndex == fielderIndex && g_FieldingLogic.locationThrownTo < 0 && !tagOutRelated) {
            fielder_tryStartTag(fielderIndex);
        }
    }
    setStandingOnBaseVariables(fielderIndex);
    g_Ball.baseBallAndFielderAreOn = -1;
    if (g_Ball.fielderWBallIndex >= 0 && fielder->baseCurrentlyOn >= 0) {
        g_Ball.baseBallAndFielderAreOn = fielder->baseCurrentlyOn;
        if (g_FieldingLogic.ballHolderTargetBase == fielder->baseCurrentlyOn) {
            g_FieldingLogic.ballHolderTargetBase = -1;
        }
    }
    if (fielder->fielderMadeThrow != 0) {
        SATURATING_INCREMENT(fielder->framesSinceThrowWasMade);
        if (fielder->framesSinceThrowWasMade < fielder->const_60) {
            if (g_Ball.ballState == BALL_STATE_HELD) {
                fielder->framesSinceThrowWasMade = fielder->const_60;
            }
        } else {
            ifCurrentFielderIsTakingOverBaseCovering(fielderIndex, AUTO_MOVEMENT_GO_TO_BALL_HUMAN);
            fielder->framesSinceThrowWasMade = 0;
            fielder->fielderMadeThrow = 0;
        }
    }
}

// .text:0x000A9C74 size:0xAC mapped:0x806E8D08
void setFielder215(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    BOOL quickThrow = checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_QUICK_THROW);

    if (fielder->outFieldZoneCode >= FIELDER_ZONE_MID_OUTFIELD) {
        fielder->throwWindUpFrames = throwWindUpFrames[VIDEO_RATE][quickThrow * 3 + 1];
    } else {
        fielder->throwWindUpFrames = throwWindUpFrames[VIDEO_RATE][quickThrow * 3];
    }
    if (quickThrow != 0 && g_FieldingLogic.locationThrownTo >= 0) {
        playSoundEffect(SFX_FIELDING_ABILITY);
    }
}

// .text:0x000A9984 size:0x2F0 mapped:0x806E8A18
void fielderKnockback(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecXYZ knock;
    f32 ratio;
    f32 vx;
    f32 vz;
    f32 sqz;

    if (fielder->timeSinceThrowWasCaught == 0) {
#if VERSION >= VERSION_JP // the demos start the knockback even if it would end on this frame
        if (fielder->hitKnockbackCountdown <= 1) {
            fielder->knockedBackByBallInd = 0;
            return;
        }
#endif
        knock.x = g_Ball.pastCoordinates[2].x - g_Ball.pastCoordinates[3].x;
        knock.y = g_Ball.pastCoordinates[2].y - g_Ball.pastCoordinates[3].y;
        knock.z = g_Ball.pastCoordinates[2].z - g_Ball.pastCoordinates[3].z;
        fielder->knockbackVelocityX = 0.7f * knock.x;
        fielder->knockbackVelocityZ = 0.7f * knock.z;
        fielder->knockedBackByBallInd = 1;
        if (g_d_GameSettings.minigamesEnabled) {
            startKnockbackDust(fielder->minigamePlayerSlot);
        } else {
            startKnockbackDust(fielderIndex);
        }
    } else {
        ratio = (f32)(fielder->hitKnockbackCountdown - 1) / (f32)fielder->hitKnockbackCountdown;
        fielder->knockbackVelocityX = fielder->knockbackVelocityX * ratio;
        fielder->knockbackVelocityZ = fielder->knockbackVelocityZ * ratio;
        if (fielder->hitKnockbackCountdown <= 1) {
            fielder->knockedBackByBallInd = 0;
        }
        if (fielder->timeSinceThrowWasCaught > 0) {
            if (g_d_GameSettings.minigamesEnabled) {
                updateKnockbackDust(fielder->minigamePlayerSlot);
            } else {
                updateKnockbackDust(fielderIndex);
            }
        }
    }
    fielder->velocityX = fielder->knockbackVelocityX;
    fielder->velocityZ = fielder->knockbackVelocityZ;
    vx = fielder->velocityX;
    vz = fielder->velocityZ;
    vx = vx * vx;
    sqz = vz * vz;
    fielder->currentVelocity = dolsqrtf2(vx + sqz);
    if (updateFielderPosition_checkFielderCollision(fielderIndex, &knock) != 0) {
        fielder->knockbackVelocityX = 0.0f;
        fielder->knockbackVelocityZ = 0.0f;
        fielder->velocityX = 0.0f;
        fielder->velocityZ = 0.0f;
        fielder->currentVelocity = 0.0f;
    } else {
        fielder->pos.x += fielder->velocityX;
        fielder->pos.z += fielder->velocityZ;
    }
}

// .text:0x000A96FC size:0x288 mapped:0x806E8790
void fielderBodyCheck_setStatus_Pos_Velo(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    InMemRunnerType* runner = &g_Runners[fielder->bodyCheckRunnerNumber];
    f32 compX;
    f32 compZ;

    if (fielder->bodyCheckStatus == BODY_CHECK_STATUS_NONE) {
        fielder->bodyCheckStatus = BODY_CHECK_STATUS_PENDING;
        g_FieldingLogic.bodyCheckStageCountdown = runner->actionFrames_countDown - 1;
    } else if (fielder->bodyCheckStatus == BODY_CHECK_STATUS_PENDING) {
        g_FieldingLogic.bodyCheckStageCountdown--;
        if (g_FieldingLogic.bodyCheckStageCountdown <= 0) {
            if (fielder->bodyCheckResult == BODY_CHECK_RESULT_FIELDER_WON) {
                fielder->bodyCheckStatus = BODY_CHECK_STATUS_FIELDER_WON;
                g_FieldingLogic.bodyCheckStageCountdown = bodyCheckStatus2Frames[VIDEO_RATE];
            } else {
                fielder->bodyCheckStatus = BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK;
                g_FieldingLogic.bodyCheckStageCountdown = FRAMES(bodyCheckAnimFrames[fielder->CharID][2]);
                fielder->knockOutVelo = bodyCheckKnockbackSpeedAndDecay[0];
                fielder->knockOutAngle = bodyCheckBallAngles[(s8)fielder->lastBaseTouched].knockOutAngle;
            }
        }
    } else {
        int release;

        g_FieldingLogic.bodyCheckStageCountdown--;
        release = FRAMES(bodyCheckAnimFrames[fielder->CharID][2]) -
                  FRAMES(bodyCheckAnimFrames[fielder->CharID][3]);
        if (release == g_FieldingLogic.bodyCheckStageCountdown && fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
            knockBallLoose(fielderIndex, 0);
            g_FieldingLogic.knockoutFinished = 1;
            g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
        }
        if (fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
            getComponentsFromSAng(fielder->knockOutAngle, &compX, &compZ);
            fielder->knockOutVelo = fielder->knockOutVelo * bodyCheckKnockbackSpeedAndDecay[1];
            fielder->velocityX = compX * fielder->knockOutVelo;
            fielder->velocityZ = compZ * fielder->knockOutVelo;
            fielder->currentVelocity = fielder->knockOutVelo;
            fielder->pos.x = fielder->pos.x + fielder->velocityX;
            fielder->pos.z = fielder->pos.z + fielder->velocityZ;
        }
        if (g_FieldingLogic.bodyCheckStageCountdown <= 0) {
            if (fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
                ifCurrentFielderIsTakingOverBaseCovering(fielderIndex, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
                g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = -1;
                g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = 0;
                fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
                fielder->coverRole = COVER_ROLE_NONE;
                if (g_Ball.fielderWBallIndex == FIELDING_POSITION_NONE) {
                    g_FieldingLogic.knockoutFinished = 1;
                }
            }
            fielder->bodyCheckStatus = BODY_CHECK_STATUS_NONE;
            fielder->bodyCheckResult = BODY_CHECK_RESULT_NONE;
        }
    }
}

// .text:0x000A9354 size:0x3A8 mapped:0x806E83E8
void knockBallLoose(int fielderIndex, int knockOutCause) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    VecSrcDst inVec;
    CollisionStruct outCollision;
    f32 dirX;
    f32 dirZ;
    int angle;
    u32 collisionType;
    f32 groundVelocity;

    if (g_Ball.fielderWBallIndex == fielderIndex) {
        g_Ball.ballPosition.x = fielder->pos.x + g_Ball.offsetWhilePickedUpHistory[0].x;
        g_Ball.ballPosition.y = fielder->pos.y + g_Ball.offsetWhilePickedUpHistory[0].y;
        g_Ball.ballPosition.z = fielder->pos.z + g_Ball.offsetWhilePickedUpHistory[0].z;
        inVec.src.x = g_Ball.ballPosition.x;
        inVec.src.y = -10.0f;
        inVec.src.z = g_Ball.ballPosition.z;
        inVec.dst.x = g_Ball.ballPosition.x;
        inVec.dst.y = 5.0f;
        inVec.dst.z = g_Ball.ballPosition.z;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            collisionType = checkCollision(&inVec, &outCollision, 2, FALSE);
        } else {
            collisionType = checkCollision(&inVec, &outCollision, 1, FALSE);
        }
        collisionType &= 0x7f;
        if (collisionType != BALL_COLLISION_TYPE_GRASS && collisionType != BALL_COLLISION_TYPE_DIRT &&
            collisionType - BALL_COLLISION_TYPE_ROUGH_TERRAIN > 1) {
            g_Ball.ballPosition.x = fielder->pos.x;
            g_Ball.ballPosition.y = fielder->pos.y;
            g_Ball.ballPosition.z = fielder->pos.z;
            g_Ball.ballPosition.y = g_Ball.offsetWhilePickedUpHistory[0].y;
        }
        if (g_Ball.ballPosition.y < 0.5f) {
            g_Ball.ballPosition.y = 0.5f;
        }
        if (knockOutCause == 0) {
            angle = RandomInt_Game_Range(bodyCheckBallAngles[fielder->bodyCheckBase].ballAngleLower,
                                         bodyCheckBallAngles[fielder->bodyCheckBase].ballAngleUpper);
        } else if (knockOutCause == 1) {
            angle = fielder->knockOutAngle;
        } else {
            angle = normalizeAngle(g_Ball.ballAngleFromHome + ANGLE4K(180));
        }
        getComponentsFromSAng(angle, &dirX, &dirZ);
        g_Ball.physicsSubstruct.velocity.y = 0.0001f * (f32)RandomInt_Game(300) + 0.02f;
        groundVelocity = 0.0001f * (f32)RandomInt_Game(200) + 0.05f;
        g_Ball.physicsSubstruct.velocity.x = dirX * groundVelocity;
        g_Ball.physicsSubstruct.velocity.z = dirZ * groundVelocity;
        g_Ball.framesSinceThrowStarted = 0;
        g_Ball.ballState = BALL_STATE_LOOSE;
        g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
        g_Ball.baseBallAndFielderAreOn = -1;
        g_Ball.ballIsLooseInd_unused = 0;
        g_Ball.fielderAboutToGetBall_hasBall = -1;
        g_Ball.thrownBallHasHitGround = 0;
        g_Ball.matchFramesAndBallAngle.unused_framesHeldBeforeThrow = g_Ball.timeSinceBallPickedUp;
        g_Ball.timeSinceBallPickedUp = -1;
        g_Ball.ballIsRollingIndicator = 0;
        g_Ball.groundRuleDoubleInd = 0;
        g_FieldingLogic.tagAnimationCountdown = 0;
        g_FieldingLogic.baseFielderIsOn = -1;
        g_FieldingLogic.targetBaseLockFrames = 0;
        {
            InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_BATTER];
            int i;
            for (i = 0; i < RUNNER_SLOT_COUNT; i++, runner++) {
                if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                        runner->baseReachedAtTimeOfThrow = runner->startingBase_baseAchieved;
                    } else {
                        runner->baseReachedAtTimeOfThrow = runner->currentBase;
                    }
                } else {
                    runner->baseReachedAtTimeOfThrow = -1;
                }
            }
        }
    }
}

// .text:0x000A89D4 size:0x980 mapped:0x806E7A68
void fielderAIChooseThrowSpeed(void) {
    InMemFielder* fielder;
    u32 zone;
    int contact;
    int i;
    f32 dist;
    f32 dx;
    f32 dz;
    f32 sqx;
    f32 sqz;
    f32 runnerDist;

    fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    dx = fielder->pos.x - g_Ball.throwDestination.x;
    dz = fielder->pos.z - g_Ball.throwDestination.z;
    g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_NORMAL;
    g_FieldingLogic.birdoFarThrowInd_forAnimation = 0;
    g_FieldingLogic.longWindupBoostInd = 0;
    g_FieldingLogic.throwWindUpFrameCounter = 0;
    sqx = dx * dx;
    sqz = dz * dz;
    dist = dolsqrtf2(sqx + sqz);
    if (g_FieldingLogic.setThrowSpeedTypeTo9Ind != 0) {
        g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_FIXED_MID;
        return;
    }
    if (g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus != RUNNER_STATUS_NONE && g_Runners[RUNNER_SLOT_FROM_FIRST].actionCode != RUNNER_ACTION_NONE &&
        g_Runners[RUNNER_SLOT_FROM_FIRST].fractionalBasesRan >= 1.8f && g_Runners[RUNNER_SLOT_FROM_FIRST].fractionalBasesRan <= 2.0f &&
        g_FieldingLogic.locationThrownTo == COVER_LOCATION_FIRST && g_Ball.baseBallAndFielderAreOn == BASE_SECOND) {
        g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_NO_CHANGE;
        return;
    }
    if (dist > 45.0f || (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && dist > 35.0f)) {
        g_FieldingLogic.birdoFarThrowInd_forAnimation = 1;
    }
    if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
        if (fielder->always0_ == 1 && g_Ball.timeSinceBallPickedUp < 0x2d) {
            dx = 2.0f * fielder->xMovementDir + fielder->pos.x - g_Ball.throwDestination.x;
            dz = 2.0f * fielder->zMovementDir + fielder->pos.z - g_Ball.throwDestination.z;
            sqx = dx * dx;
            sqz = dz * dz;
            runnerDist = dolsqrtf2(sqx + sqz);
            if (runnerDist < 7.0f) {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_LOB;
                return;
            }
        } else {
            if (dist < 6.0f) {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_LOB;
                return;
            }
            if (dist < 7.5f &&
                g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[g_FieldingLogic.locationThrownTo]]
                        .numFramesToGetToAutoLocation > 0x1e) {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_LOB;
                return;
            }
        }
    }
    zone = g_Ball.ballZoneAwayFromHome;
    if (zone <= BALL_ZONE_OF_SHALLOW) {
        for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE ||
                 g_Runners[i].tagUpStatus == TAG_UP_TYPE_MUST_RETURN || g_Runners[i].overrunBaseStage >= OVERRUN_STAGE_RETURN ||
                 (g_Runners[i].percentTowardsNextBase <= 0.15f && g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) ||
                 (g_Runners[i].percentTowardsNextBase >= 0.15f &&
                  g_Runners[i].percentTowardsNextBase <= 0.8f))) {
                break;
            }
        }
        if (i >= RUNNER_SLOT_COUNT) {
            if (dist < 15.0f) {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_FIXED_LOW;
            } else {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_2;
            }
            return;
        }
    }
    contact = g_Ball.AtBat_ContactResult;
    if (contact == BALL_RESULT_TYPE_FOUL) {
        if (dist > 30.0f) {
            g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_1;
        } else {
            g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_2;
        }
        return;
    }
    if (dist < 10.0f && g_FieldingLogic.throwSpeedType < THROW_SPEED_TYPE_SLOW_2) {
        g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_2;
        return;
    }
    if (zone >= BALL_ZONE_OF_MID) {
        if (contact != BALL_RESULT_TYPE_CAUGHT && g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[RUNNER_SLOT_BATTER].fractionalBasesRan < 1.0f && g_FieldingLogic.locationThrownTo == COVER_LOCATION_FIRST) {
            g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_NORMAL;
        }
        return;
    }
    setThrowSpeedType2(dist);
}

// .text:0x000A85C8 size:0x40C mapped:0x806E765C
void setThrowSpeedType2(f32 dist) {
    int i;
    int runnersOnField;
    int outBase;
    int outFrames;
    int diff;
    int frames;

    runnersOnField = 0;
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            runnersOnField++;
        }
    }
    if (runnerTagUpOrBatterTo1B(&outBase, &outFrames) == 0) {
        if (dist < 15.0f) {
            g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_FIXED_LOW;
        } else if (dist < 20.0f && g_FieldingLogic.throwSpeedType < THROW_SPEED_TYPE_SLOW_2) {
            g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_2;
        }
    } else {
        frames = estimatedThrowFramesFromBallHolder(g_Ball.throwDestination.x, g_Ball.throwDestination.z);
        diff = frames + 0x14 - outFrames;
        if ((g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING - 1 || runnersOnField == 1) && diff < -0x1e && g_Ball.numberOfThrowsDuringPlay <= 1) {
            g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_1;
            if (dist > 30.0f) {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_NORMAL;
            } else if (dist < 13.0f) {
                g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_SLOW_3;
            }
            g_FieldingLogic.longWindupBoostInd = 1;
        }
    }
}

// .text:0x000A8478 size:0x150 mapped:0x806E750C
// g_Runners is indexed by base here (throwLoc). That is right only while each
// runner's slot is the base they started on (see RUNNER_SLOT_FROM_* in runner_types.h).
BOOL runnerTagUpOrBatterTo1B(int* outBase, int* outFrames) {
    // Kept goto: returning from inside the test moves the block in the object.
    int throwLoc = g_FieldingLogic.locationThrownTo;
    int prevBase;

    if (throwLoc >= NUM_BASES || (s16)throwLoc < 0) {
        return FALSE;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT &&
        g_Runners[throwLoc].runnerStatus == RUNNER_STATUS_ON_FIELD &&
        g_Runners[throwLoc].tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
        *outBase = throwLoc;
    } else {
        if (throwLoc == BASE_HOME) {
            prevBase = BASE_THIRD;
        } else {
            prevBase = throwLoc - 1;
        }
        if (g_Runners[prevBase].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[prevBase].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            *outBase = prevBase;
            goto prevBaseFrames;
        }
        return FALSE;
    }
    {
        InMemRunnerType* runner = &g_Runners[throwLoc];

        if (runner->currentBase == throwLoc) {
            u8 dir = runner->runningDirectionCode;

            if (dir == RUNNER_MOVEMENT_BACKWARDS || dir == RUNNER_MOVEMENT_STOPPED) {
                *outFrames = runner->framesToPreviousBase;
            } else if ((dir == RUNNER_MOVEMENT_FORWARDS && runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) ||
                       (dir == RUNNER_MOVEMENT_BACKWARDS && runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS)) {
                *outFrames = runner->framesToPreviousBase + 20;
            } else {
                *outFrames = runner->framesToPreviousBase + 50;
            }
        } else {
            *outFrames = runner->framesToPreviousBase + runner->framesToPreviousBase + runner->framesToNextBase;
        }
        return TRUE;
    }
prevBaseFrames: // goto: an early return with a copied 2-line tail changed the code
    *outFrames = g_Runners[prevBase].framesToNextBase;
    return TRUE;
}

// .text:0x000A8338 size:0x140 mapped:0x806E73CC
void fielderChasingAI(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];

    if (g_FieldingLogic.ballHolderTargetBase >= BASE_HOME &&
        g_FieldingLogic.ballHolderTargetBase <= BASE_THIRD &&
        fielder->baseCurrentlyOn == g_FieldingLogic.ballHolderTargetBase) {
        g_FieldingLogic.ballHolderTargetBase = -1;
    } else {
        if (g_FieldingLogic.chaseTargetBase == -1) {
            if (g_FieldingLogic.runnerChasingAfter >= 0 &&
                g_Runners[g_FieldingLogic.runnerChasingAfter].runnerStatus != RUNNER_STATUS_ON_FIELD) {
                g_FieldingLogic.runnerChasingAfter = -1;
                g_FieldingLogic.ballHolderTargetBase = -1;
                return;
            }
            g_FieldingLogic.chaseTargetBase = g_FieldingLogic.ballHolderTargetBase;
            setRunnerChasingAfter(fielderIndex);
        }
        if (g_FieldingLogic.ballHolderTargetBase >= BASE_HOME &&
            g_FieldingLogic.ballHolderTargetBase <= BASE_THIRD) {
            if (g_FieldingLogic.runnerChasingAfter == -1) {
                setFielderAutoCoords(g_Ball.fielderWBallIndex,
                                     base_MoundCoordinates[g_FieldingLogic.ballHolderTargetBase].x,
                                     base_MoundCoordinates[g_FieldingLogic.ballHolderTargetBase].z);
            } else {
                setFielderAutoCoords(g_Ball.fielderWBallIndex, g_Runners[g_FieldingLogic.runnerChasingAfter].position.x,
                                     g_Runners[g_FieldingLogic.runnerChasingAfter].position.z);
            }
        }
        fielderAIChaseRunner();
    }
}

// .text:0x000A8074 size:0x2C4 mapped:0x806E7108
void setRunnerChasingAfter(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    s16 fromBase = g_FieldingLogic.tagChaseFromBase;
    int base = -1;
    int diff;
    s16 toBase;
    BOOL forwards = FALSE;
    int result = -1;
    int i;

    if (fromBase < 0) {
        g_FieldingLogic.runnerChasingAfter = -1;
        return;
    }
    toBase = g_FieldingLogic.ballHolderTargetBase;
    diff = toBase - fromBase;
    if (diff == 1 || diff == -3) {
        base = g_FieldingLogic.tagChaseFromBase;
    } else if (diff == -1 || diff == 3) {
        base = g_FieldingLogic.ballHolderTargetBase;
    }
    if (base >= 0) {
        if (toBase > fromBase || (toBase == BASE_HOME && fromBase == BASE_THIRD)) {
            forwards = TRUE;
        }
        if (forwards) {
            for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD && base == g_Runners[i].currentBase &&
                    g_Runners[i].baseStandingOn < 0 && fielder->distanceToBases[toBase] > g_Runners[i].distToNextBase) {
                    result = i;
                    break;
                }
            }
        } else {
            for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD && base == g_Runners[i].currentBase &&
                    g_Runners[i].baseStandingOn < 0 && fielder->distanceToBases[toBase] > g_Runners[i].distToCurrentBase) {
                    result = i;
                    break;
                }
            }
        }
    }
    g_FieldingLogic.runnerChasingAfter = result;
}

// .text:0x000A7EF8 size:0x17C mapped:0x806E6F8C
void fielderControl_classifyControlStickDirection(void) {
    InputStruct* input;
    u8 priorClassification;

    input = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    if (ACTIVE_TUTORIAL()) {
        input = &g_Practice.inputs[g_GameLogic.teamFielding];
    } else if (g_d_GameSettings.minigamesEnabled) {
        input = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot]];
    }
    priorClassification = g_FieldingLogic.stickAngleClassification;
    if (input->controlStickAngle >= ANGLE4K(315)) {
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_RIGHT;
    } else if (input->controlStickAngle >= ANGLE4K(225)) {
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_DOWN;
    } else if (input->controlStickAngle >= ANGLE4K(135)) {
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_LEFT;
    } else if (input->controlStickAngle >= ANGLE4K(45)) {
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_UP;
    } else if (input->controlStickAngle >= 0) {
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_RIGHT;
    } else {
        g_FieldingLogic.stickAngleClassification = STICK_DIRECTION_NONE;
    }
    if (g_FieldingLogic.stickAngleClassification == STICK_DIRECTION_NONE) {
        g_FieldingLogic.framesControlStickPointedInCertainQuadrant = 0;
        return;
    }
    if (g_FieldingLogic.stickAngleClassification == priorClassification) {
        if (g_FieldingLogic.framesControlStickPointedInCertainQuadrant < 0xfe) {
            g_FieldingLogic.framesControlStickPointedInCertainQuadrant++;
        } else {
            g_FieldingLogic.framesControlStickPointedInCertainQuadrant = 0xff;
        }
    } else {
        g_FieldingLogic.framesControlStickPointedInCertainQuadrant = 1;
    }
}

// .text:0x000A7C88 size:0x270 mapped:0x806E6D1C
void checkForBufferedThrow(void) {
    InputStruct* input = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        return;
    }
    if (g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] != 0) {
        return;
    }
    if (ACTIVE_TUTORIAL()) {
        input = &g_Practice.inputs[g_GameLogic.teamFielding];
    } else if (g_d_GameSettings.minigamesEnabled) {
        input = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot]];
    }
    if (!(input->buttonInput & INPUT_BUTTON_A)) {
        g_FieldingLogic.smashThrow_framesDirectionHeld = 0;
    }
    if (g_FieldingLogic.smashThrow_framesDirectionHeld != 0) {
        if (g_FieldingLogic.smashThrow_framesDirectionHeld < 0xfe) {
            g_FieldingLogic.smashThrow_framesDirectionHeld++;
        } else {
            g_FieldingLogic.smashThrow_framesDirectionHeld = 0xff;
        }
    }
    if (!(input->buttonInput & INPUT_BUTTON_A)) {
        return;
    }
    if (input->newButtonInput & INPUT_BUTTON_A) {
        if (input->buttonInput & INPUT_TRIGGER_L) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_CUTOFF;
        } else if (input->controlStickAngle >= ANGLE4K(315)) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_FIRST;
        } else if (input->controlStickAngle >= ANGLE4K(225)) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_HOME;
        } else if (input->controlStickAngle >= ANGLE4K(135)) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_THIRD;
        } else if (input->controlStickAngle >= ANGLE4K(45)) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_SECOND;
        } else if (input->controlStickAngle >= 0) {
            g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_FIRST;
        } else {
            g_FieldingLogic.smashThrow_framesDirectionHeld = 1;
        }
    } else if (g_FieldingLogic.smashThrow_framesDirectionHeld >= specialFielderActionConstants[VIDEO_RATE].smashThrowHoldFrames) {
        if (g_FieldingLogic.interceptThrowFielder >= 0) {
            return;
        }
        g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_HOLD_BALL;
    }
    g_FieldingLogic.bufferedThrowFrames = 0;
    if (g_FieldingLogic.humanSelectedPlaceToThrow == COVER_LOCATION_HOLD_BALL) {
        g_FieldingLogic.smash0_normalThrow1 = 1;
        return;
    }
    if (g_FieldingLogic.framesControlStickPointedInCertainQuadrant <= bufferedThrowSmashMaxFrames[VIDEO_RATE] && !g_d_GameSettings.minigamesEnabled) {
        g_FieldingLogic.smash0_normalThrow1 = 0;
        return;
    }
    g_FieldingLogic.smash0_normalThrow1 = 1;
}

// .text:0x000A76B4 size:0x5D4 mapped:0x806E6748
static inline void readBallHolderInput(int fielderIndex, InputStruct* controls) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        if (!(controls->buttonInput & INPUT_BUTTON_A)) {
            g_FieldingLogic.smashThrow_framesDirectionHeld = 0;
        }
        if (g_FieldingLogic.smashThrow_framesDirectionHeld != 0) {
            if (g_FieldingLogic.smashThrow_framesDirectionHeld < 0xfe) {
                g_FieldingLogic.smashThrow_framesDirectionHeld++;
            } else {
                g_FieldingLogic.smashThrow_framesDirectionHeld = 0xff;
            }
        }
        if ((controls->buttonInput & INPUT_BUTTON_A) &&
            g_FieldingLogic.smashThrow_framesDirectionHeld <= specialFielderActionConstants[VIDEO_RATE].smashThrowHoldFrames) {
            if (controls->newButtonInput & INPUT_BUTTON_A) {
                if (controls->buttonInput & INPUT_TRIGGER_L) {
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_CUTOFF;
                } else if (controls->controlStickAngle >= ANGLE4K(315) || (controls->buttonInput & INPUT_BUTTON_RIGHT)) {
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_FIRST;
                } else if (controls->controlStickAngle >= ANGLE4K(225) || (controls->buttonInput & INPUT_BUTTON_DOWN)) {
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_HOME;
                } else if (controls->controlStickAngle >= ANGLE4K(135) || (controls->buttonInput & INPUT_BUTTON_LEFT)) {
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_THIRD;
                } else if (controls->controlStickAngle >= ANGLE4K(45) || (controls->buttonInput & INPUT_BUTTON_UP)) {
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_SECOND;
                } else if (controls->controlStickAngle >= 0 || (controls->buttonInput & INPUT_BUTTON_RIGHT)) {
                    g_FieldingLogic.locationThrownTo = COVER_LOCATION_FIRST;
                } else {
                    g_FieldingLogic.smashThrow_framesDirectionHeld = 1;
                }
            } else if (g_FieldingLogic.smashThrow_framesDirectionHeld >= specialFielderActionConstants[VIDEO_RATE].smashThrowHoldFrames) {
                g_FieldingLogic.throwWaitingInd = 1;
            }
            if (g_FieldingLogic.throwWaitingInd != 0) {
                g_FieldingLogic.smash0_normalThrow1 = 1;
            } else if (g_FieldingLogic.framesControlStickPointedInCertainQuadrant <= bufferedThrowSmashMaxFrames[VIDEO_RATE] &&
                       !g_d_GameSettings.minigamesEnabled && g_FieldingLogic.locationThrownTo >= 0 &&
                       g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
                g_FieldingLogic.smash0_normalThrow1 = 0;
                g_FieldingLogic.smashThrowInd = 1;
            } else {
                g_FieldingLogic.smash0_normalThrow1 = 1;
            }
            return;
        }
    }
    if (g_FieldingLogic.always1_moveBallHolderWithStickInd == 0) {
        if (controls->newButtonInput & INPUT_BUTTON_B) {
            if (controls->controlStickAngle >= ANGLE4K(315) || (controls->buttonInput & INPUT_BUTTON_RIGHT)) {
                g_FieldingLogic.ballHolderTargetBase = BASE_FIRST;
            } else if (controls->controlStickAngle >= ANGLE4K(225) || (controls->buttonInput & INPUT_BUTTON_DOWN)) {
                g_FieldingLogic.ballHolderTargetBase = BASE_HOME;
            } else if (controls->controlStickAngle >= ANGLE4K(135) || (controls->buttonInput & INPUT_BUTTON_LEFT)) {
                g_FieldingLogic.ballHolderTargetBase = BASE_THIRD;
            } else if (controls->controlStickAngle >= ANGLE4K(45) || (controls->buttonInput & INPUT_BUTTON_UP)) {
                g_FieldingLogic.ballHolderTargetBase = BASE_SECOND;
            } else if (controls->controlStickAngle >= 0 || (controls->buttonInput & INPUT_BUTTON_RIGHT)) {
                g_FieldingLogic.ballHolderTargetBase = BASE_FIRST;
            }
        }
    } else {
        updateHumanFielderMovementAngle(fielderIndex);
        moveFielder_CheckForAndSetJump(fielderIndex);
    }
}

void fielderHasBall(void) {
    InputStruct* controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    int fielderIndex = g_Ball.fielderWBallIndex;
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    s16 tagPlay = g_FieldingLogic.ballHolderTargetBase;

    if (g_FieldingLogic.playOverInd != 0) {
        return;
    }
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        return;
    }
    if (g_FieldingLogic.always0_012b != 0) {
        return;
    }
    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        return;
    }
    g_FieldingLogic.smashThrowInd = 0;
    g_FieldingLogic.throwWaitingInd = 0;
    if (g_FieldingLogic.humanSelectedPlaceToThrow >= 0) {
        s16 placeToThrow = g_FieldingLogic.humanSelectedPlaceToThrow;

        g_FieldingLogic.locationThrownTo = placeToThrow;
        g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_NONE;
        g_FieldingLogic.bufferedThrowFrames = 0;
        if (placeToThrow == COVER_LOCATION_HOLD_BALL) {
            g_FieldingLogic.throwWaitingInd = 1;
        }
    } else {
        if (ACTIVE_TUTORIAL()) {
            controls = &g_Practice.inputs[g_GameLogic.teamFielding];
        } else if (g_d_GameSettings.minigamesEnabled) {
            fielderIndex = g_Minigame.minigameRelatedIndex;
            controls = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.activeFielderSlot]];
        }
        readBallHolderInput(fielderIndex, controls);
    }
    if (g_FieldingLogic.throwWaitingInd != 0) {
        g_FieldingLogic.ballHolderTargetBase = -1;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        fielderAIDecideWhatRunnerToTarget(fielderIndex);
    }
    if ((g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) ||
        g_FieldingLogic.locationThrownTo == COVER_LOCATION_MOUND_CUTOFF || g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
        g_FieldingLogic.smashThrow_framesDirectionHeld = 0;
    } else {
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    }
    if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD &&
        fielder->distanceToBases[g_FieldingLogic.locationThrownTo] <= 3.0f) {
        g_FieldingLogic.ballHolderTargetBase = g_FieldingLogic.locationThrownTo;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    }
    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF && g_FieldingLogic.cutoffFielderIndex < 0) {
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    }
    if (g_FieldingLogic.targetBaseLockFrames != 0 && g_FieldingLogic.ballHolderTargetBase >= 0) {
        g_FieldingLogic.ballHolderTargetBase = tagPlay;
    }
    if (tagPlay != g_FieldingLogic.ballHolderTargetBase &&
        g_FieldingLogic.ballHolderTargetBase >= 0) {
        g_FieldingLogic.chaseTargetBase = -1;
        g_FieldingLogic.runnerChasingAfter = -1;
        g_FieldingLogic.tagChaseFromBase = g_Ball.baseBallAndFielderAreOn;
        fielder->framesSinceStartedMoving = 0;
        g_FieldingLogic.targetBaseLockFrames = FRAMES(30);
    }
    if (g_FieldingLogic._010d != 0) {
        if (g_Ball.timeSinceBallPickedUp >= 0 && g_Ball.timeSinceBallPickedUp < FRAMES(40)) {
            if (g_FieldingLogic.locationThrownTo >= 0) {
                g_FieldingLogic._010c = 1;
                g_FieldingLogic._010d = 0;
            }
        } else {
            g_FieldingLogic._010d = 0;
        }
    }
}

// .text:0x000A7040 size:0x674 mapped:0x806E60D4
void fielder_tryStartTag(int fielderIndex) {
    // Kept gotos: as an inline that returns a BOOL this is too large for the compiler to inline.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    InMemRunnerType* runner;
    int base = -1;
    int i;
    int result;
    int okToTag;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 runDir;

    g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
    g_FieldingLogic.runnerBeingTargettedForOut = -1;
    if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING && g_Ball.ballState == BALL_STATE_HELD && g_Ball.fielderWBallIndex >= 0 &&
        g_FieldingLogic.tagAnimationCountdown == 0) {
        if (fielder->baseCurrentlyOn >= 0) {
            base = fielder->baseCurrentlyOn;
        }
        for (i = 0; i < NUM_BASES; i++) {
            if (fielder->distanceToBases[i] <= 0.8f) {
                base = i;
                break;
            }
        }
        if (base >= 0) {
            for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
                runner = &g_Runners[i];
                if ((g_Pitcher.strikeOutOrWalk != AT_BAT_END_WALK || runner->steal_forcedBaseToGoToOnWalk <= runner->currentBase) &&
                    runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    if (base == runner->baseStandingOn_Stored && runner->baseStandingOn < 0 &&
                        g_Ball.timeSinceBallPickedUp > TAG_DELAY_FRAMES && runner->position.x < 20.0f) {
                        g_FieldingLogic.fielderTagType = FIELDER_TAG_STANDING;
                        g_FieldingLogic.runnerBeingTargettedForOut = i;
                        g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_OUT;
                        g_FieldingLogic.framesRunnerIsOutBy = TAG_OUT_BY_FRAMES;
                        g_FieldingLogic.tagAnimationCountdown = TAG_ANIMATION_FRAMES;
                        g_FieldingLogic.tagOutFirstFrameInd = 1;
                        goto tagFound;
                    }
                    if (base == runner->baseRunningTowards) {
                        if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && runner->nextBase == base) {
                            break;
                        }
                        if (runner->forceOutType_unsed != 0) {
                            break;
                        }
                        if (runner->actionCode != RUNNER_ACTION_NONE) {
                            if (runner->actionFrames_countDown < BODY_CHECK_FRAMES) {
                                g_FieldingLogic.fielderTagType = FIELDER_TAG_BASE_ON_SLIDE;
                                g_FieldingLogic.runnerBeingTargettedForOut = i;
                                g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_OUT;
                                g_FieldingLogic.tagAnimationCountdown = TAG_ANIMATION_FRAMES;
                                g_FieldingLogic.baseFielderIsOn = base;
                                g_FieldingLogic.tagOutFirstFrameInd = 1;
                                if (g_FieldingLogic.runnerChasingAfter >= 0) {
                                    g_FieldingLogic.runnerChasingAfter = i;
                                }
                                goto tagFound;
                            }
                        } else {
                            if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN && runner->distanceFromBall < 1.8f &&
                                g_Ball.timeSinceBallPickedUp > TAG_DELAY_FRAMES) {
                                if (runner->baseStandingOn == base && i != runner->baseStandingOn) {
                                    g_FieldingLogic.fielderTagType = FIELDER_TAG_STANDING;
                                } else {
                                    g_FieldingLogic.fielderTagType = FIELDER_TAG_RUNNING;
                                }
                                g_FieldingLogic.runnerBeingTargettedForOut = i;
                                g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_OUT;
                                g_FieldingLogic.framesRunnerIsOutBy = TAG_OUT_BY_FRAMES;
                                g_FieldingLogic.tagAnimationCountdown = TAG_ANIMATION_FRAMES;
                                g_FieldingLogic.tagOutFirstFrameInd = 1;
                                goto tagFound;
                            }
                        }
                    }
                }
            }
        }
        if (g_Ball.timeSinceBallPickedUp > TAG_DELAY_FRAMES) {
            for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
                runner = &g_Runners[i];
                if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD &&
                    (fielder->locationResponsibleForCovering < 0 || runner->forceOutCd != FORCE_OUT_TYPE_FORCED_TO_ADVANCE ||
                     runner->nextBase != base)) {
                    runDir = game_atan2(runner->velocity.x, runner->velocity.z);
                    dx = fielder->pos.x - runner->position.x;
                    dz = fielder->pos.z - runner->position.z;
                    if (calculateDiffInAngles(game_atan2(dx, dz), runDir) < 0x100 && runner->baseStandingOn < 0) {
                        if (runner->baseStandingOn < 0 || runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                            f32 gap = runner->distanceFromBall;
                            f32 velocity = fielder->currentVelocity;
                            int frame;

                            // Project one frame. The acceleration clamp runs after the distance update.
                            for (frame = 0; frame < TAG_OUT_BY_FRAMES; frame++) {
                                gap -= velocity;
                                velocity += fielder->runningAccelerationFactor;
                                if (velocity > fielder->joggingSpeed) {
                                    velocity = fielder->joggingSpeed;
                                }
                            }
                            if (gap < 1.8f) {
                                g_FieldingLogic.fielderTagType = FIELDER_TAG_RUNNING;
                                g_FieldingLogic.runnerBeingTargettedForOut = i;
                                g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_OUT;
                                g_FieldingLogic.framesRunnerIsOutBy = TAG_OUT_BY_FRAMES;
                                g_FieldingLogic.tagAnimationCountdown = TAG_ANIMATION_FRAMES;
                                g_FieldingLogic.tagOutFirstFrameInd = 1;
                                if (g_FieldingLogic.runnerChasingAfter >= 0) {
                                    g_FieldingLogic.runnerChasingAfter = i;
                                }
                                goto tagFound;
                            }
                        }
                    } else {
                        dist = runner->distanceFromBall;
                        okToTag = 0;
                        if (dist < 5.0f) {
                            if (runner->baseStandingOn < 0) {
                                okToTag = 1;
                            } else {
                                if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && runner->distToCurrentBase > 2.5f) {
                                    okToTag = 1;
                                }
                                if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE &&
                                    runner->baseStandingOn == runner->startingBase_baseAchieved) {
                                    okToTag = 1;
                                }
                            }
                        }
                        if (okToTag) {
                            result = 0;
                            if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE &&
                                runner->baseStandingOn == runner->startingBase_baseAchieved && dist < 1.8f) {
                                result = 2;
                            } else {
                                if (g_FieldingLogic.ballHolderTargetBase < 0 ||
                                    g_FieldingLogic.ballHolderTargetBase > BASE_THIRD ||
                                    (!(fielder->distanceToBases[g_FieldingLogic.ballHolderTargetBase] < 1.5f) &&
                                     (!(fielder->distanceToBases[g_FieldingLogic.ballHolderTargetBase] < 5.0f) ||
                                      (runner->forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE &&
                                       runner->tagUpStatus != TAG_UP_TYPE_MUST_RETURN)))) {
                                    if (dist < 1.8f) {
                                        result = 1;
                                    }
                                }
                            }
                            if (result != 0) {
                                g_FieldingLogic.fielderTagType = FIELDER_TAG_RUNNING;
                                g_FieldingLogic.runnerBeingTargettedForOut = i;
                                g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_OUT;
                                g_FieldingLogic.framesRunnerIsOutBy = TAG_OUT_BY_FRAMES;
                                g_FieldingLogic.tagAnimationCountdown = TAG_ANIMATION_FRAMES;
                                g_FieldingLogic.tagOutFirstFrameInd = 1;
                                if (g_FieldingLogic.runnerChasingAfter >= 0) {
                                    g_FieldingLogic.runnerChasingAfter = i;
                                }
                                goto tagFound;
                            }
                        }
                    }
                }
            }
        }
        if (g_FieldingLogic.fielderTagType == FIELDER_TAG_RUNNING && 0.0f == fielder->currentVelocity) {
            g_FieldingLogic.fielderTagType = FIELDER_TAG_STANDING;
        }
    }
    return;
tagFound: // goto: five exits leave nested loops and share this tail
    if (g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].actionCode != RUNNER_ACTION_NONE) {
        if (g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            g_FieldingLogic.tagDirection.x =
                base_MoundCoordinates[g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].currentBase].x;
            g_FieldingLogic.tagDirection.y = 0.0f;
            g_FieldingLogic.tagDirection.z =
                base_MoundCoordinates[g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].currentBase].z;
        } else {
            g_FieldingLogic.tagDirection.x =
                base_MoundCoordinates[g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].nextBase].x;
            g_FieldingLogic.tagDirection.y = 0.0f;
            g_FieldingLogic.tagDirection.z =
                base_MoundCoordinates[g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].nextBase].z;
        }
    } else {
        g_FieldingLogic.tagDirection.x = g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].position.x;
        g_FieldingLogic.tagDirection.y = g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].position.y;
        g_FieldingLogic.tagDirection.z = g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].position.z;
    }
}

// .text:0x000A6E98 size:0x1A8 mapped:0x806E5F2C
void fielder_continueTag(int fielderIndex) {
    s8 baseOn;

    if (g_FieldingLogic.framesRunnerIsOutBy > 0) {
        g_FieldingLogic.framesRunnerIsOutBy--;
    }
    baseOn = g_FieldingLogic.baseFielderIsOn;
    if (baseOn >= 0) {
        g_Ball.baseBallAndFielderAreOn = baseOn;
        if (g_FieldingLogic.ballHolderTargetBase == baseOn) {
            g_FieldingLogic.ballHolderTargetBase = -1;
        }
    }
    if (g_FieldingLogic.framesRunnerIsOutBy <= 0) {
        g_FieldingLogic.tagResult_1out_2safe = TAG_RESULT_SAFE;
    }
    if (g_FieldingLogic.fielderTagType == FIELDER_TAG_RUNNING && g_FieldingLogic.tagResult_1out_2safe == TAG_RESULT_OUT) {
        setFielderAutoCoords(fielderIndex, g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].position.x,
                             g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].position.z);
        if (g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER) {
            g_FieldingLogic.runnerChasingAfter = g_FieldingLogic.runnerBeingTargettedForOut;
        }
        fielderAIChaseRunner();
    } else if (g_FieldingLogic.fielderTagType == FIELDER_TAG_BASE_ON_SLIDE) {
        if (g_FieldingLogic.runnerBeingTargettedForOut >= 0) {
            if (g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].runnerStatus ==
                RUNNER_STATUS_ON_FIELD) {
                if (g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].baseStandingOn >= 0) {
                    g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
                } else if (g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].actionCode == RUNNER_ACTION_NONE &&
                           (g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS ||
                            g_Runners[g_FieldingLogic.runnerBeingTargettedForOut].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS)) {
                    g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
                }
            } else {
                g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
            }
        } else {
            g_FieldingLogic.fielderTagType = FIELDER_TAG_NONE;
        }
        if (g_FieldingLogic.runnerChasingAfter >= 0) {
            g_FieldingLogic.runnerChasingAfter = -1;
            g_FieldingLogic.ballHolderTargetBase = -1;
        }
    }
}

// .text:0x000A6D48 size:0x150 mapped:0x806E5DDC
void fielderAITrackBaserunners(void) {
    InMemRunnerType* runner;
    int i;

    hexBaserunnerTracker = 0;
    for (i = 0; i < NUM_BASES; i++) {
        originalBaseOfRunnerInThisBaseline[i] = -1;
    }
    runner = &g_Runners[RUNNER_SLOT_COUNT - 1];
    for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
            hexBaserunnerTracker |= 1 << ((int)runner->fractionalBasesRan * 4);
            if (originalBaseOfRunnerInThisBaseline[runner->currentBase] < 0 ||
                g_Runners[originalBaseOfRunnerInThisBaseline[runner->currentBase]].baseStandingOn >= 0) {
                originalBaseOfRunnerInThisBaseline[runner->currentBase] = i;
            }
        }
        runner--;
    }
}

// .text:0x000A6ABC size:0x28C mapped:0x806E5B50
int estimatedThrowFramesFromBallHolder(f32 x, f32 z) {
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    f32 speed = fielder->modifiedThrowingArm / 200.0f;
    f32 dist = dolsqrtf2(SQ(x - fielder->pos.x) + SQ(z - fielder->pos.z));
    f32 divisor = speed == 0.0f ? 1.0f : speed;
    int frames;

    if (dist > 60.0f) {
        frames = 1.15f * dist / divisor;
    } else if (dist > 30.0f) {
        frames = dist / divisor;
    } else {
        frames = 0.8f * dist / divisor;
    }
    if (dist > 80.0f) {
        frames *= 1.3f;
        frames += 0x1e;
    } else if (dist > 70.0f) {
        frames *= 1.15f;
        frames += 0x1e;
    }
    return frames;
}

// .text:0x000A6810 size:0x2AC mapped:0x806E58A4
int estimatedThrowFramesBetweenTwoPoints(f32 ax, f32 az, f32 bx, f32 bz) {
    f32 sqz;
    f32 sqx;
    f32 speed;
    f32 dz;
    f32 dx;
    f32 dist;
    f32 divisor;
    int frames;

    speed = throwSpeedArray[VIDEO_RATE][10] / 400.0f;
    dx = bx - ax;
    dz = bz - az;
    sqx = dx * dx;
    sqz = dz * dz;
    dist = dolsqrtf2(sqx + sqz);
    if (0.0f == speed) {
        divisor = 1.0f;
    } else {
        divisor = speed;
    }
    frames = dist / divisor;
    if (dist > 80.0f) {
        frames *= 1.4f;
        frames += 0x1e;
    } else if (dist > 70.0f) {
        frames *= 1.3f;
        frames += 0x1e;
    } else if (dist > 60.0f) {
        frames *= 1.2f;
        frames += 0x1e;
    } else if (dist > 50.0f) {
        frames *= 1.1f;
    }
    return frames;
}

// .text:0x000A67E8 size:0x28 mapped:0x806E587C
// No caller in src/ or include/. Despite the name, this sets the running strategy
// to chase the runner (BALL_HOLDER_TARGET_CHASE_RUNNER) and clears the throw strategy.
void fielderAIClearPlayStrategy(int i) {
    runningStratToMakePlay[i] = BALL_HOLDER_TARGET_CHASE_RUNNER;
    throwStratToMakePlay[i] = -1;
}

// .text:0x000A63E4 size:0x404 mapped:0x806E5478
int howManyFramesTheRunnerIsOutOfReach(int runnerIndex, BOOL forwards, int* throwStrat, int* runStrat) {
    InMemRunnerType* runner = &g_Runners[runnerIndex];
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    int framesToBase;
    int totalFrames;
    f32 ballDist;
    f32 baseX;
    f32 baseZ;
    int frames;
    int base;
    int runFrames;
    int coveringFielder;

    if (!forwards) {
        framesToBase = runner->framesToPreviousBase;
        base = runner->currentBase;
    } else {
        framesToBase = runner->framesToNextBase;
        base = runner->nextBase;
    }
    baseX = base_MoundCoordinates[base].x;
    baseZ = base_MoundCoordinates[base].z;
    coveringFielder = g_FieldingLogic.fielderAssignedLocationIndex[base];
    frames = estimatedThrowFramesFromBallHolder(baseX, baseZ);
    ballDist = g_Ball.ballDistanceFromBase[base];
    totalFrames = fielder->throwWindupEstimate + frames;
    if (ballDist > 60.0f && ballDist < 70.0f && (base == BASE_HOME || base == BASE_THIRD)) {
        totalFrames -= 0x2d;
    }
    runFrames = fRunningTimeToDestination(g_Ball.fielderWBallIndex, baseX, baseZ);
    if (coveringFielder == g_Ball.fielderWBallIndex || coveringFielder == -1 || ballDist < 3.0f) {
        *throwStrat = -1;
        *runStrat = base;
        return runFrames - framesToBase;
    }
    if (runFrames < g_Fielders[coveringFielder].numFramesToGetToAutoLocation + 5) {
        *throwStrat = -1;
        *runStrat = base;
        return runFrames - framesToBase;
    }
    if (totalFrames < g_Fielders[coveringFielder].numFramesToGetToAutoLocation) {
        *throwStrat = base + THROW_STRAT_WAIT_OFFSET;
        *runStrat = -1;
        return g_Fielders[coveringFielder].numFramesToGetToAutoLocation - framesToBase;
    }
    *throwStrat = base;
    *runStrat = -1;
    return totalFrames - framesToBase;
}

// .text:0x000A5B4C size:0x898 mapped:0x806E4BE0
void fieldingAIThrowOrChase(int runnerIndex) {
    InMemRunnerType* runner = &g_Runners[runnerIndex];
    int baseCurr = runner->currentBase;
    int baseNext = runner->nextBase;
    int distFromBall;
    f32 runnerDistNext;
    f32 runnerDistCurr;
    f32 ballDistNext;
    f32 ballDistCurr;
    int closer;
    int throwStrat;
    int runStrat;
    int frames;

    ballDistNext = g_Ball.ballDistanceFromBase[baseNext];
    ballDistCurr = g_Ball.ballDistanceFromBase[baseCurr];
    closer = 0;
    runnerDistNext = runner->distToNextBase;
    runnerDistCurr = runner->distToCurrentBase;
    distFromBall = (int)runner->distanceFromBall;

    if (ballDistNext + ballDistCurr < 32.0f && runner->actionCode == RUNNER_ACTION_NONE) {
        indBallNearBaselineWhereRunnerIs[runnerIndex] = 1;
        if (ballDistNext < runnerDistNext) {
            closer = 1;
        } else if (ballDistCurr < runnerDistCurr) {
            closer = -1;
        }
        if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
            if (runner->movementRestrictions & RUNNER_RESTRICTION_NO_FORWARD) {
                runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                throwStratToMakePlay[runnerIndex] = -1;
                framesRunnerIsOutOfReach[runnerIndex] = 0;
            } else if (closer == 1) {
                if (g_Ball.baseBallAndFielderAreOn == baseNext &&
                    ((runnerDistNext < 7.0f && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                      runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_NONE) ||
                     runner->actionCode != RUNNER_ACTION_NONE)) {
                    framesRunnerIsOutOfReach[runnerIndex] = -50;
                    runningStratToMakePlay[runnerIndex] = baseNext;
                    throwStratToMakePlay[runnerIndex] = -1;
                } else {
                    runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                    throwStratToMakePlay[runnerIndex] = -1;
                    framesRunnerIsOutOfReach[runnerIndex] = -15;
                }
            } else {
                frames = howManyFramesTheRunnerIsOutOfReach(runnerIndex, TRUE, &throwStrat, &runStrat) - 10;
                if (g_Ball.numberOfThrowsDuringPlay <= 3 && g_FieldingLogic.ballHolderTargetBase == -1 &&
                    !(frames < -45)) {
                    framesRunnerIsOutOfReach[runnerIndex] = frames;
                    throwStratToMakePlay[runnerIndex] = throwStrat;
                    runningStratToMakePlay[runnerIndex] = runStrat;
                } else if (runner->percentTowardsNextBase > 0.6f || !(frames < -15)) {
                    framesRunnerIsOutOfReach[runnerIndex] = frames;
                    throwStratToMakePlay[runnerIndex] = throwStrat;
                    runningStratToMakePlay[runnerIndex] = runStrat;
                } else {
                    runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                    throwStratToMakePlay[runnerIndex] = -1;
                    framesRunnerIsOutOfReach[runnerIndex] = 0;
                }
            }
        } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
            if (runner->movementRestrictions & RUNNER_RESTRICTION_NO_BACKWARD) {
                runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                throwStratToMakePlay[runnerIndex] = -1;
                framesRunnerIsOutOfReach[runnerIndex] = 0;
            } else if (closer == -1) {
                if (g_Ball.baseBallAndFielderAreOn == baseCurr && runnerDistCurr < 7.0f &&
                    runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS && runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_NONE) {
                    framesRunnerIsOutOfReach[runnerIndex] = -50;
                    runningStratToMakePlay[runnerIndex] = baseCurr;
                    throwStratToMakePlay[runnerIndex] = -1;
                } else {
                    runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                    throwStratToMakePlay[runnerIndex] = -1;
                    framesRunnerIsOutOfReach[runnerIndex] = -15;
                }
            } else {
                frames = howManyFramesTheRunnerIsOutOfReach(runnerIndex, FALSE, &throwStrat, &runStrat) - 10;
                if (runner->percentTowardsNextBase < 0.2f || !(frames < -8)) {
                    framesRunnerIsOutOfReach[runnerIndex] = frames;
                    throwStratToMakePlay[runnerIndex] = throwStrat;
                    runningStratToMakePlay[runnerIndex] = runStrat;
                } else if (runner->percentTowardsNextBase < 0.3f && !(frames < -8) &&
                           (runner->nextDirectionBeingProcessed == RUNNER_MOVEMENT_NONE || runner->runningDirectionCode != RUNNER_MOVEMENT_STOPPED)) {
                    framesRunnerIsOutOfReach[runnerIndex] = frames;
                    throwStratToMakePlay[runnerIndex] = throwStrat;
                    runningStratToMakePlay[runnerIndex] = runStrat;
                } else {
                    runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                    throwStratToMakePlay[runnerIndex] = -1;
                    framesRunnerIsOutOfReach[runnerIndex] = 0;
                }
            }
        } else {
            runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
            throwStratToMakePlay[runnerIndex] = -1;
            framesRunnerIsOutOfReach[runnerIndex] = 0;
        }
    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
        if (runner->percentTowardsNextBase < 0.25f) {
            if (ballDistNext < 10.0f) {
                runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                throwStratToMakePlay[runnerIndex] = -1;
                framesRunnerIsOutOfReach[runnerIndex] = -15;
                return;
            }
            if (ballDistCurr < 10.0f) {
                if ((f32)distFromBall > 5.0f) {
                    frames = howManyFramesTheRunnerIsOutOfReach(runnerIndex, FALSE, &throwStrat, &runStrat);
                    framesRunnerIsOutOfReach[runnerIndex] = frames;
                    throwStratToMakePlay[runnerIndex] = throwStrat;
                    runningStratToMakePlay[runnerIndex] = runStrat;
                }
                return;
            }
        }
        frames = howManyFramesTheRunnerIsOutOfReach(runnerIndex, TRUE, &throwStrat, &runStrat);
        frames += fielderAIThrowFramesMargin[VIDEO_RATE];
        if (frames < -45) {
            if ((f32)distFromBall < 15.0f) {
                runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                throwStratToMakePlay[runnerIndex] = -1;
                framesRunnerIsOutOfReach[runnerIndex] = -15;
            } else if (ballDistNext > 10.0f) {
                framesRunnerIsOutOfReach[runnerIndex] = frames;
                throwStratToMakePlay[runnerIndex] = throwStrat;
                runningStratToMakePlay[runnerIndex] = runStrat;
            } else if (ballDistNext < runnerDistNext) {
                runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                throwStratToMakePlay[runnerIndex] = -1;
                framesRunnerIsOutOfReach[runnerIndex] = -30;
            } else {
                framesRunnerIsOutOfReach[runnerIndex] = frames;
                throwStratToMakePlay[runnerIndex] = throwStrat;
                runningStratToMakePlay[runnerIndex] = runStrat;
            }
        } else {
            framesRunnerIsOutOfReach[runnerIndex] = frames;
            throwStratToMakePlay[runnerIndex] = throwStrat;
            runningStratToMakePlay[runnerIndex] = runStrat;
        }
    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
        frames = howManyFramesTheRunnerIsOutOfReach(runnerIndex, FALSE, &throwStrat, &runStrat);
        frames += fielderAIThrowFramesMargin[VIDEO_RATE];
        if (frames < -30) {
            if (ballDistCurr > 10.0f) {
                framesRunnerIsOutOfReach[runnerIndex] = frames;
                throwStratToMakePlay[runnerIndex] = throwStrat;
                runningStratToMakePlay[runnerIndex] = runStrat;
            } else if (ballDistCurr < runnerDistCurr) {
                runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
                throwStratToMakePlay[runnerIndex] = -1;
                framesRunnerIsOutOfReach[runnerIndex] = -30;
            } else {
                framesRunnerIsOutOfReach[runnerIndex] = frames;
                throwStratToMakePlay[runnerIndex] = throwStrat;
                runningStratToMakePlay[runnerIndex] = runStrat;
            }
        } else if (runner->percentTowardsNextBase >= 0.45f) {
            framesRunnerIsOutOfReach[runnerIndex] = frames;
            throwStratToMakePlay[runnerIndex] = throwStrat;
            runningStratToMakePlay[runnerIndex] = runStrat;
        } else {
            framesRunnerIsOutOfReach[runnerIndex] = frames;
            throwStratToMakePlay[runnerIndex] = throwStrat;
            runningStratToMakePlay[runnerIndex] = runStrat;
        }
    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED && runner->baseStandingOn < 0) {
        if (ballDistNext < 10.0f) {
            runningStratToMakePlay[runnerIndex] = BALL_HOLDER_TARGET_CHASE_RUNNER;
            throwStratToMakePlay[runnerIndex] = -1;
            framesRunnerIsOutOfReach[runnerIndex] = -15;
        } else {
            frames = howManyFramesTheRunnerIsOutOfReach(runnerIndex, TRUE, &throwStrat, &runStrat);
            frames += fielderAIThrowFramesMargin[VIDEO_RATE];
            framesRunnerIsOutOfReach[runnerIndex] = frames;
            throwStratToMakePlay[runnerIndex] = throwStrat;
            runningStratToMakePlay[runnerIndex] = runStrat;
        }
    }
}

// .text:0x000A5704 size:0x448 mapped:0x806E4798
void runnerTimeToCoverBase(int runnerIndex) {
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    InMemRunnerType* runner = &g_Runners[runnerIndex];
    int base = runner->nextBase;
    s16 coveringFielder;
    int totalFrames;
    f32 ballDist;
    int runFrames;
    int framesToBase = runner->framesToNextBase;

    {
        f32 baseX = base_MoundCoordinates[base].x;
        f32 baseZ = base_MoundCoordinates[base].z;
        coveringFielder = g_FieldingLogic.fielderAssignedLocationIndex[base];
        totalFrames = fielder->throwWindupEstimate + estimatedThrowFramesFromBallHolder(baseX, baseZ);
        totalFrames += fielderAIThrowFramesMargin[VIDEO_RATE];
        ballDist = g_Ball.ballDistanceFromBase[base];
        runFrames = fRunningTimeToDestination(g_Ball.fielderWBallIndex, baseX, baseZ);
    }
    if (coveringFielder == g_Ball.fielderWBallIndex || coveringFielder == -1 || ballDist < 3.0f ||
        g_Fielders[coveringFielder].lockedOutInd != 0 ||
        (g_Fielders[coveringFielder].numFramesToGetToAutoLocation < 0 &&
         g_FieldingLogic.baseCoveredInd[base] == 0)) {
        setRunStrategy(runnerIndex, base, runFrames, framesToBase);
    } else if (runFrames < g_Fielders[coveringFielder].numFramesToGetToAutoLocation + 5) {
        setRunStrategy(runnerIndex, base, runFrames, framesToBase);
    } else if (totalFrames + 5 < g_Fielders[coveringFielder].numFramesToGetToAutoLocation) {
        setThrowStrategy(runnerIndex, base + THROW_STRAT_WAIT_OFFSET,
                         g_Fielders[coveringFielder].numFramesToGetToAutoLocation, framesToBase);
    } else {
        setThrowStrategy(runnerIndex, base, totalFrames, framesToBase);
    }
}

// .text:0x000A53DC size:0x328 mapped:0x806E4470
void fielderAI_planThrowHomeOnTagUp(int runnerIdx) {
    InMemFielder* fielder;
    InMemRunnerType* runner;
    int frames;
    int framesToBase;

    runner = &g_Runners[runnerIdx];
    fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    if (runnerIdx == RUNNER_SLOT_FROM_THIRD && runner->baseStandingOn == BASE_THIRD && g_RunningLogic.runnersOnFieldMask == RUNNER_BIT(RUNNER_SLOT_FROM_THIRD) &&
        g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_DEEP && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
        frames = estimatedThrowFramesFromBallHolder(base_MoundCoordinates[COVER_LOCATION_HOME].x,
                                                    base_MoundCoordinates[COVER_LOCATION_HOME].z);
        frames = fielder->throwWindupEstimate + frames;
        frames = frames + fielderAIThrowFramesMargin[VIDEO_RATE];
        framesToBase = runner->framesToNextBase;
        setThrowStrategy(runnerIdx, BASE_HOME, frames, framesToBase);
    }
}

// .text:0x000A4F50 size:0x48C mapped:0x806E3FE4
void throwTimeToBase(int baseCounter) {
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    InMemRunnerType* runner = &g_Runners[baseCounter];
    int base = runner->startingBase_baseAchieved;
    s16 coveringFielder;
    int totalFrames;
    f32 ballDist;
    int runFrames;
    int framesToBase;

    {
        f32 baseX = base_MoundCoordinates[base].x;
        f32 baseZ = base_MoundCoordinates[base].z;
        coveringFielder = g_FieldingLogic.fielderAssignedLocationIndex[base];
        totalFrames = fielder->throwWindupEstimate + estimatedThrowFramesFromBallHolder(baseX, baseZ) + 20;
        totalFrames += fielderAIThrowFramesMargin[VIDEO_RATE];
        ballDist = g_Ball.ballDistanceFromBase[base];
        runFrames = fRunningTimeToDestination(g_Ball.fielderWBallIndex, baseX, baseZ);
    }
    if (runner->currentBase == runner->startingBase_baseAchieved) {
        framesToBase = runner->framesToPreviousBase;
    } else {
        framesToBase = runner->framesToPreviousBase + 0xb4;
    }
    if (coveringFielder == g_Ball.fielderWBallIndex || coveringFielder == -1 || ballDist < 4.0f ||
        (g_Fielders[coveringFielder].numFramesToGetToAutoLocation < 0 &&
         g_FieldingLogic.baseCoveredInd[base] == 0) ||
        g_Ball.framesSinceHit < 0x46) {
        setRunStrategy(baseCounter, base, runFrames, framesToBase);
    } else if (runFrames < g_Fielders[coveringFielder].numFramesToGetToAutoLocation + 5) {
        setRunStrategy(baseCounter, base, runFrames, framesToBase);
    } else if (totalFrames < g_Fielders[coveringFielder].numFramesToGetToAutoLocation ||
               (g_Fielders[coveringFielder].numFramesToGetToAutoLocation < 0 &&
                g_Fielders[coveringFielder].lockoutDuration <= g_Ball.framesSinceHit)) {
        setThrowStrategy(baseCounter, base + THROW_STRAT_WAIT_OFFSET,
                         g_Fielders[coveringFielder].numFramesToGetToAutoLocation, framesToBase);
    } else {
        setThrowStrategy(baseCounter, base, totalFrames, framesToBase);
    }
}

// .text:0x000A4A10 size:0x540 mapped:0x806E3AA4
void fieldingAIPlayStrategy(void) {
    int i;
    s32* desperation;
    u8 steal;
    int frames;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        framesRunnerIsOutOfReach[i] = 0;
        runningStratToMakePlay[i] = -1;
        throwStratToMakePlay[i] = -1;
        indBallNearBaselineWhereRunnerIs[i] = 0;
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            if (g_Runners[i].tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                throwTimeToBase(i);
            } else if (g_Runners[i].baseStandingOn != -1 &&
                       g_Runners[i].forceOutCd <= FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
                fielderAI_planThrowHomeOnTagUp(i);
            } else if (g_Runners[i].overrunBaseStage == OVERRUN_STAGE_NONE) {
                if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                    runnerTimeToCoverBase(i);
                } else {
                    fieldingAIThrowOrChase(i);
                }
            }
        }
    }
    steal = g_FieldingLogic.liveBallReason;
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        fielderDesperationLevel[i] = DESPERATION_LEVEL_NO_THREAT;
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            (g_Runners[i].baseStandingOn == -1 || g_Runners[i].tagUpStatus == TAG_UP_TYPE_MUST_RETURN ||
             g_Runners[i].forceOutCd > FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE || throwStratToMakePlay[i] == 0)) {
            frames = framesRunnerIsOutOfReach[i];
            if (frames >= 0x5a) {
                fielderDesperationLevel[i] = 8;
            } else if (frames >= 0x1e) {
                fielderDesperationLevel[i] = 7;
            } else if (frames >= 0xf) {
                fielderDesperationLevel[i] = 6;
            } else if (frames >= 8) {
                fielderDesperationLevel[i] = 5;
            } else if (frames >= -8) {
                fielderDesperationLevel[i] = 4;
            } else if (frames >= -0xf) {
                fielderDesperationLevel[i] = 3;
            } else if (frames >= -0x1e) {
                fielderDesperationLevel[i] = 2;
            } else if (frames >= -0x2d) {
                fielderDesperationLevel[i] = 1;
            } else {
                fielderDesperationLevel[i] = 0;
            }
            if (steal == PICKOFF_STEAL_CODE_STEAL) {
                fielderDesperationLevel[i] = fielderDesperationLevel[i] - 2;
                if (fielderDesperationLevel[i] < 2) {
                    fielderDesperationLevel[i] = 0;
                } else {
                    fielderDesperationLevel[i] = fielderDesperationLevel[i] - 2;
                }
            }
        }
    }
}

// .text:0x000A46A0 size:0x370 mapped:0x806E3734
int fielderAIMakePlay(int targetRunner) {
    InMemRunnerType* runner = &g_Runners[targetRunner];
    int fielderWBall = g_Ball.fielderWBallIndex;
    int strat;
    InMemFielder* fielder = &g_Fielders[fielderWBall];
    int returnVar;

    if (targetRunner < 0) {
        g_FieldingLogic.ballHolderTargetBase = -1;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        return 0;
    }
    if (targetRunner == RUNNER_SLOT_BATTER && runner->currentBase == BASE_HOME && fielder->animatingActionInd == 0) {
        if (isBallAheadOfBatterOnFirstBaseLine()) {
            g_FieldingLogic.ballHolderTargetBase = BALL_HOLDER_TARGET_CHASE_RUNNER;
            g_FieldingLogic.runnerChasingAfter = targetRunner;
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
            setFielderAutoCoords(fielderWBall, runner->position.x, runner->position.z);
            return 1;
        }
    }
    strat = runningStratToMakePlay[targetRunner];
    if (strat >= 0) {
        if (fielder->animatingActionInd != 0) {
            g_FieldingLogic.ballHolderTargetBase = -1;
            g_FieldingLogic.runnerChasingAfter = -1;
            return 1;
        }
        if (g_FieldingLogic.ballHolderTargetBase != strat) {
            g_FieldingLogic.ballHolderTargetBase = strat;
            if ((s16)strat == BALL_HOLDER_TARGET_CHASE_RUNNER) {
#if VERSION >= VERSION_US
                if (g_FieldingLogic.throwWaitingInd != 0 &&
                    g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] == 0) {
                    g_FieldingLogic.ballHolderTargetBase = -1;
                } else
#endif
                {
                    g_FieldingLogic.runnerChasingAfter = targetRunner;
                }
            }
            if (g_FieldingLogic.ballHolderTargetBase != BALL_HOLDER_TARGET_CHASE_RUNNER) {
                setFielderAutoCoords(fielderWBall, base_MoundCoordinates[g_FieldingLogic.ballHolderTargetBase].x,
                                     base_MoundCoordinates[g_FieldingLogic.ballHolderTargetBase].z);
            }
        }
        if (g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER) {
            chaseRunnerWithBall(targetRunner);
        }
    } else {
        g_FieldingLogic.ballHolderTargetBase = -1;
        g_FieldingLogic.runnerChasingAfter = -1;
    }
    strat = throwStratToMakePlay[targetRunner];
    if (strat >= THROW_STRAT_WAIT_OFFSET) {
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        return 1;
    }
    g_FieldingLogic.locationThrownTo = strat;
    g_FieldingLogic.smash0_normalThrow1 = 1;
    if (fielderDesperationLevel[targetRunner] >= 4) {
        int lo = fielderAINormalThrowProb[0];
        int hi = fielderAINormalThrowProb[1];
        int threshold = lo + (int)((f32)(hi - lo) * g_AiLogic.aIDifficultyMultiplierArray[g_GameLogic.fieldingTeamIsHome]);
        int roll = RandomInt_Game(100);
        if (threshold < roll) {
            g_FieldingLogic.smash0_normalThrow1 = 0;
        }
    }
    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_NONE && g_FieldingLogic.ballHolderTargetBase == -1) {
        returnVar = 0;
    } else {
        returnVar = 1;
    }
    return returnVar;
}

// .text:0x000A41E8 size:0x4B8 mapped:0x806E327C
void fielderAI_runOrThrowToBase(int base) {
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];
    s16 assigned = g_FieldingLogic.fielderAssignedLocationIndex[base];
    int total;
    f32 ballDist;
    int timeToBase;

    // No caller passes COVER_LOCATION_MOUND_CUTOFF: the callers (fielderAI_* at
    // 3087-3114) pass BASE_*. The branch is kept as written.
    if (base == COVER_LOCATION_MOUND_CUTOFF) {
        if (isPitcherCutoffPossible()) {
            g_FieldingLogic.ballHolderTargetBase = -1;
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_MOUND_CUTOFF;
        } else if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && g_FieldingLogic.cutoffFielderIndex >= 0 &&
                   g_FieldingLogic.cutoffFielderIndex != g_Ball.fielderWBallIndex) {
            g_FieldingLogic.ballHolderTargetBase = -1;
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_CUTOFF;
        } else {
            g_FieldingLogic.ballHolderTargetBase = -1;
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        }
        return;
    }

    total = fielder->throwWindupEstimate +
            estimatedThrowFramesFromBallHolder(base_MoundCoordinates[base].x, base_MoundCoordinates[base].z);
    ballDist = g_Ball.ballDistanceFromBase[base];
    timeToBase = fRunningTimeToDestination(g_Ball.fielderWBallIndex, base_MoundCoordinates[base].x,
                                           base_MoundCoordinates[base].z);
    if (assigned == g_Ball.fielderWBallIndex || assigned == -1 || ballDist < 3.0f) {
        g_FieldingLogic.ballHolderTargetBase = base;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    } else if (timeToBase < g_Fielders[assigned].numFramesToGetToAutoLocation + 5) {
        g_FieldingLogic.ballHolderTargetBase = base;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    } else if (total < g_Fielders[assigned].numFramesToGetToAutoLocation) {
        g_FieldingLogic.ballHolderTargetBase = base;
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    } else {
        g_FieldingLogic.ballHolderTargetBase = -1;
        g_FieldingLogic.locationThrownTo = base;
    }
}

// .text:0x000A4158 size:0x90 mapped:0x806E31EC
void chaseRunnerWithBall(int runnerIndex) {
    InMemRunnerType* runner = &g_Runners[runnerIndex];

    if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
        setFielderAutoCoords(g_Ball.fielderWBallIndex, runner->position.x, runner->position.z);
    } else {
        f32 vx = runner->velocity.x * runner->distanceFromBall;
        f32 vz = runner->velocity.y * runner->distanceFromBall;
        setFielderAutoCoords(g_Ball.fielderWBallIndex, 2.0f * vx + runner->position.x,
                             2.0f * vz + runner->position.z);
    }
}

// .text:0x000A3CC0 size:0x498 mapped:0x806E2D54
void fielderAIChaseRunner(void) {
    s16 fielderIdx = g_Ball.fielderWBallIndex;
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    int i;
    int prev;

    if (fielder->coverRole == COVER_ROLE_BASE) {
        s16 loc = fielder->locationResponsibleForCovering;

        if (g_FieldingLogic.ballHolderTargetBase != loc) {
            fielder->locationResponsibleForCovering = COVER_LOCATION_NONE;
            g_FieldingLogic.fielderAssignedLocationIndex[loc] = -1;
            g_FieldingLogic.baseCoveredInd[loc] = 0;
            fielder->coverRole = COVER_ROLE_NONE;
        }
    }
    g_FieldingLogic.unused_targetBaseOutType = 0;
    if (g_FieldingLogic.ballHolderTargetBase >= BASE_HOME &&
        g_FieldingLogic.ballHolderTargetBase <= BASE_THIRD) {
        if (g_FieldingLogic.fielderAssignedLocationIndex[g_FieldingLogic.ballHolderTargetBase] != fielderIdx &&
            fielder->distanceToBases[g_FieldingLogic.ballHolderTargetBase] < 3.0f) {
            prev = g_FieldingLogic.fielderAssignedLocationIndex[g_FieldingLogic.ballHolderTargetBase];
            if (prev >= 0) {
                ifCurrentFielderIsTakingOverBaseCovering(prev, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
                g_Fielders[prev].locationResponsibleForCovering = COVER_LOCATION_NONE;
            }
            fielder->locationResponsibleForCovering = g_FieldingLogic.ballHolderTargetBase;
            fielder->coverRole = COVER_ROLE_BASE;
            g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = fielderIdx;
        }
        if (fielder->locationResponsibleForCovering >= 0) {
            if (fielder->distanceFromAutoLocation < thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight]) {
                g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = 1;
            } else {
                g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = 0;
            }
        }
        g_FieldingLogic.unused_targetBaseOutType = 1;
        for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
            InMemRunnerType* runner = &g_Runners[i];

            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD) {
                if (runner->forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && g_FieldingLogic.ballHolderTargetBase == runner->nextBase) {
                    g_FieldingLogic.unused_targetBaseOutType = 2;
                    break;
                }
                if (runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN && g_FieldingLogic.ballHolderTargetBase == i) {
                    g_FieldingLogic.unused_targetBaseOutType = 2;
                    break;
                }
            }
        }
    }
    if (g_FieldingLogic.ballHolderTargetBase == BALL_HOLDER_TARGET_CHASE_RUNNER) {
        s16 base;

        chaseRunnerWithBall(g_FieldingLogic.runnerChasingAfter);
        base = g_Runners[g_FieldingLogic.runnerChasingAfter].baseStandingOn;
        if (base >= 0) {
            if (fielder->distanceToBases[g_FieldingLogic.ballHolderTargetBase] < 3.0f) {
                prev = g_FieldingLogic.fielderAssignedLocationIndex[base];

                if (prev >= 0) {
                    ifCurrentFielderIsTakingOverBaseCovering(prev, AUTO_MOVEMENT_OFF_BASE_REASSIGN);
                    g_Fielders[prev].locationResponsibleForCovering = COVER_LOCATION_NONE;
                }
                fielder->locationResponsibleForCovering = base;
                fielder->coverRole = COVER_ROLE_BASE;
                g_FieldingLogic.fielderAssignedLocationIndex[fielder->locationResponsibleForCovering] = fielderIdx;
            }
            if (fielder->locationResponsibleForCovering >= 0) {
                if (fielder->distanceFromAutoLocation < thresholdToBeConsideredCoveringBase_ByWeight[fielder->Weight]) {
                    g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = 1;
                    g_FieldingLogic.ballHolderTargetBase = -1;
                } else {
                    g_FieldingLogic.baseCoveredInd[fielder->locationResponsibleForCovering] = 0;
                }
            }
            g_FieldingLogic.unused_targetBaseOutType = 1;
        }
    }
    if (fielder->currentVelocity > 0.01f) {
        fielder->numFramesToGetToAutoLocation = (s16)(fielder->distanceFromAutoLocation / fielder->currentVelocity);
    }
    setFielderVelocity(g_Ball.fielderWBallIndex);
}

// .text:0x000A3C00 size:0xC0 mapped:0x806E2C94
void fielderAIComputeBaselineMovements(void) {
    int i;

    hexMovementsInEachBaseline1for2back4stop = 0;
    for (i = 0; i < NUM_BASES; i++) {
        if (originalBaseOfRunnerInThisBaseline[i] >= 0) {
            InMemRunnerType* runner = &g_Runners[originalBaseOfRunnerInThisBaseline[i]];
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                hexMovementsInEachBaseline1for2back4stop |= BASELINE_MOVEMENT_FORWARDS << (i * 4);
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                hexMovementsInEachBaseline1for2back4stop |= BASELINE_MOVEMENT_BACKWARDS << (i * 4);
            } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
                hexMovementsInEachBaseline1for2back4stop |= BASELINE_MOVEMENT_STOPPED << (i * 4);
            }
        }
    }
}

// .text:0x000A3B30 size:0xD0 mapped:0x806E2BC4
void fielderAICalcUrgencyLevel(void) {
    int diff = g_Scores.scores[g_GameLogic.battingTeamIsHome].total -
               g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;

    urgencyLevel = 0;
    if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 && diff == 0) {
        urgencyLevel = 3;
        return;
    }
    if (g_Scores.Inning >= g_Scores.inningLimit - 1 && diff <= 1 && diff >= -1) {
        urgencyLevel = 2;
        return;
    }
    if (g_Scores.Inning >= g_Scores.inningLimit - 4 && diff <= 1 && diff >= -3) {
        urgencyLevel = 1;
    }
}

// .text:0x000A384C size:0x2E4 mapped:0x806E28E0
void fielderAICheckTimeForLeadRunnerAt2B(void) {
    InMemFielder* fielder;
    int frames;

    if ((hexBaserunnerTracker & (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST)) != 0 && fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 4) {
        fielder = &g_Fielders[g_Ball.fielderWBallIndex];
        frames = estimatedThrowFramesFromBallHolder(base_MoundCoordinates[COVER_LOCATION_SECOND].x,
                                                    base_MoundCoordinates[COVER_LOCATION_SECOND].z);
        if (frames + 0x32 < g_Runners[RUNNER_SLOT_BATTER].framesToNextBase) {
            enoughTimeToGetLeadRunnerAt2B = 1;
        }
    }
}

// .text:0x000A37BC size:0x90 mapped:0x806E2850
BOOL isBallNearOrBeyondSecondBase(void) {
    if (g_Ball.ballAngleFromHome < 0x398) {
        return 0;
    }
    if (g_Ball.ballDistanceFromBase[BASE_SECOND] < 5.0f) {
        return 1;
    }
    if (g_Ball.ballAngleFromHome < ANGLE4K(90)) {
        if (g_Ball.ballPosition.z + g_Ball.ballPosition.x > 40.0f) {
            return 1;
        }
    } else {
        if (g_Ball.ballPosition.z - g_Ball.ballPosition.x > 40.0f) {
            return 1;
        }
    }
    return 0;
}

// .text:0x000A3768 size:0x54 mapped:0x806E27FC
BOOL isBallOnLeftSideOfInfield(void) {
    if (g_Ball.ballAngleFromHome >= 0x380 && g_Ball.ballAngleFromHome < 0x640 && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT &&
        g_Ball.ballPosition.z > 35.0f + g_Ball.ballPosition.x) {
        return 1;
    }
    return 0;
}

// .text:0x000A372C size:0x3C mapped:0x806E27C0
BOOL isBallInsideInfieldDiamond(void) {
    if (g_Ball.ballPosition.z < 40.0f + g_Ball.ballPosition.x &&
        g_Ball.ballPosition.z < 40.0f - g_Ball.ballPosition.x) {
        return 1;
    }
    return 0;
}

// .text:0x000A36BC size:0x70 mapped:0x806E2750
BOOL isBallAheadOfBatterOnFirstBaseLine(void) {
    if (g_Ball.ballPosition.z < 15.0f && g_Ball.ballPosition.z > 8.0f &&
        g_Ball.ballPosition.z < 1.5f + g_Ball.ballPosition.x &&
        g_Ball.ballPosition.z > g_Ball.ballPosition.x - 1.5f &&
        g_Ball.ballPosition.x > g_Runners[RUNNER_SLOT_BATTER].position.x) {
        return 1;
    }
    return 0;
}

// .text:0x000A3374 size:0x348 mapped:0x806E2408
BOOL fielderAIOutfieldPlayAttemptInd(void) {
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];

    if ((hexBaserunnerTracker & RUNNER_BIT_ON_THIRD) != 0) {
        if ((hexBaserunnerTracker & 0xFFF) == 0 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT &&
            g_Ball.timeSinceBallPickedUp < 30) {
            f32 maxDist = 69.0f;

            maxDist += 0.35f * (f32)fielder->throwingArm;
            if (g_Ball.ballDistanceFromBase[BASE_HOME] >= 62.0f && g_Ball.ballDistanceFromBase[BASE_HOME] <= maxDist &&
                g_Runners[RUNNER_SLOT_FROM_THIRD].tagUpStatus == TAG_UP_TYPE_NONE) {
                if (g_Runners[RUNNER_SLOT_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
                    fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                    return TRUE;
                }
                return TRUE;
            }
        }
        if ((hexMovementsInEachBaseline1for2back4stop & 0x1000) != 0) {
            if (urgencyLevel == 3) {
                if (g_Ball.ballDistanceFromBase[BASE_HOME] < 75.0f &&
                    fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 7 &&
                    fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                    return TRUE;
                }
                return FALSE;
            } else if (urgencyLevel == 2) {
                if (g_Ball.ballDistanceFromBase[BASE_HOME] < 75.0f &&
                    fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 6 &&
                    fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                    return TRUE;
                }
                return FALSE;
            } else if (g_Ball.ballDistanceFromBase[BASE_HOME] < 68.0f) {
                if ((hexBaserunnerTracker & (RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND)) != 0) {
                    return FALSE;
                }
                if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 4 &&
                    fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                    return TRUE;
                }
            }
        }
    }
    if ((hexBaserunnerTracker & RUNNER_BIT_ON_SECOND) != 0 && g_Ball.ballDistanceFromBase[BASE_THIRD] < 65.0f &&
        (hexMovementsInEachBaseline1for2back4stop & 0x100) != 0) {
        if ((hexBaserunnerTracker & RUNNER_BIT_ON_FIRST) == 0) {
            if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 5 &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
                return TRUE;
            }
        } else if ((hexMovementsInEachBaseline1for2back4stop & 0x60) == 0 &&
                   fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 4 &&
                   fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
            return TRUE;
        }
    }
    if ((hexBaserunnerTracker & RUNNER_BIT_ON_FIRST) != 0 && g_Ball.ballDistanceFromBase[BASE_SECOND] < 50.0f &&
        (hexMovementsInEachBaseline1for2back4stop & 0x10) != 0 && (hexBaserunnerTracker & RUNNER_BIT_ON_THIRD) == 0 &&
        fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 5 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000A32B8 size:0xBC mapped:0x806E234C
BOOL fielderAITarget_urgency3(void) {
    if ((hexBaserunnerTracker & RUNNER_BIT_ON_THIRD) == 0) {
        return 0;
    }
    if ((runnersInStartingBaselineBits & RUNNER_BIT(RUNNER_SLOT_FROM_THIRD)) != 0 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
        return 1;
    }
    if ((hexMovementsInEachBaseline1for2back4stop & 0x1000) != 0 &&
        g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].percentTowardsNextBase >= 0.2f &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
        return 1;
    }
    return 0;
}

// .text:0x000A31E8 size:0xD0 mapped:0x806E227C
BOOL fielderAITarget_urgency2(void) {
    if ((hexBaserunnerTracker & RUNNER_BIT_ON_THIRD) == 0) {
        return 0;
    }
    if ((runnersInStartingBaselineBits & RUNNER_BIT(RUNNER_SLOT_FROM_THIRD)) != 0 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
        return 1;
    }
    if ((hexMovementsInEachBaseline1for2back4stop & 0x1000) != 0 &&
        g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].percentTowardsNextBase >= 0.2f &&
        fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 6 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
        return 1;
    }
    return 0;
}

// .text:0x000A2FD8 size:0x210 mapped:0x806E206C
BOOL fielderAITarget_basesLoaded(void) {
    if (isBallInsideInfieldDiamond()) {
        if (urgencyLevel >= 1) {
            if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 4 &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                return 1;
            }
        } else if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 3 &&
                   fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
    }
    if (urgencyLevel <= 1 && g_Ball.ballDistanceFromBase[BASE_THIRD] < 5.0f &&
        fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 2 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
        return 1;
    }
    if (g_Ball.ballDistanceFromBase[BASE_HOME] <= g_Ball.ballDistanceFromBase[BASE_SECOND]) {
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 4 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 4 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
            return 1;
        }
    } else {
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 4 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
            return 1;
        }
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 4 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
    }
    return 0;
}

// .text:0x000A2DDC size:0x1FC mapped:0x806E1E70
BOOL fielderAITarget_firstAndThird(void) {
    if (enoughTimeToGetLeadRunnerAt2B != 0 && fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
        return 1;
    }
    if (g_Ball.ballDistanceFromBase[BASE_HOME] <= g_Ball.ballDistanceFromBase[BASE_SECOND]) {
        if ((hexMovementsInEachBaseline1for2back4stop & 0x1000) != 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 3 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
        if ((hexMovementsInEachBaseline1for2back4stop & 0x6000) != 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 4) {
            if ((g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] < 0 ||
                 g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD]].distanceToBases[COVER_LOCATION_THIRD] > 4.0f) &&
                fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] == 3 &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
                return 1;
            }
            if (fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                return 1;
            }
        }
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 4 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
            return 1;
        }
    } else {
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 4 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
            return 1;
        }
        if ((hexMovementsInEachBaseline1for2back4stop & 0x1000) != 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 3 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
    }
    return 0;
}

// .text:0x000A2C9C size:0x140 mapped:0x806E1D30
BOOL fielderAITarget_runnerOnFirst(void) {
    if ((hexBaserunnerTracker & RUNNER_BIT_ON_SECOND) != 0 && g_Ball.ballDistanceFromBase[BASE_THIRD] < 5.0f &&
        fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 2 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
        return 1;
    }
    if (enoughTimeToGetLeadRunnerAt2B != 0 && fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
        return 1;
    }
    if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 4 && g_BallsStrikesOuts.outs == g_BallsStrikesOuts.storedOuts) {
        if (g_Ball.ballDistanceFromBase[BASE_FIRST] < 2.5f &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 2 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]) != 0) {
            return 1;
        }
        if (fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
            return 1;
        }
    }
    return 0;
}

// .text:0x000A2B6C size:0x130 mapped:0x806E1C00
BOOL fielderAITarget_runnerOnThird(void) {
    if (g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].percentTowardsNextBase >= 0.25f) {
        if (fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 3 &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
        if ((hexMovementsInEachBaseline1for2back4stop & 0x6000) != 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 4 &&
            g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD] >= 0 &&
            !(g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_THIRD]].distanceToBases[COVER_LOCATION_THIRD] > 4.0f) &&
            !(g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].percentTowardsNextBase < 0.5f &&
              indBallNearBaselineWhereRunnerIs[RUNNER_SLOT_FROM_THIRD] == 0) &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
            return 1;
        }
    }
    return 0;
}

// .text:0x000A295C size:0x210 mapped:0x806E19F0
BOOL fielderAITarget_runnerOnSecond(void) {
    InMemRunnerType* runner = &g_Runners[originalBaseOfRunnerInThisBaseline[BASE_SECOND]];
    f32 pct = runner->percentTowardsNextBase;
    BOOL inRange;

    if (pct > 0.2f && fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] < 3 &&
        g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && pct <= 0.25f &&
        !(pct >= 0.25f && runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) && (hexBaserunnerTracker & RUNNER_BIT_BATTER) != 0 &&
        g_Ball.ballAngleFromHome > 0x1C0 && g_Ball.ballAngleFromHome < 0x300 && pct <= 0.3f &&
        fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_HOME]] <= 3 &&
        fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]) != 0) {
        return 1;
    }
    inRange = isBallOnLeftSideOfInfield();
    if (inRange && fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 4 &&
        g_BallsStrikesOuts.outs == g_BallsStrikesOuts.storedOuts) {
        if (runner->percentTowardsNextBase > 0.2f &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
            return 1;
        }
        if ((hexMovementsInEachBaseline1for2back4stop & 0x10) != 0 &&
            runner->percentTowardsNextBase > 0.15f &&
            fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
            return 1;
        }
    }
    return 0;
}

// .text:0x000A25C4 size:0x398 mapped:0x806E1658
BOOL genericPlayOnRunnerOffBase(void) {
    int who;

    do {
        if (originalBaseOfRunnerInThisBaseline[BASE_THIRD] >= 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 5) {
            if ((g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].percentTowardsNextBase > 0.2f ||
                 (g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].baseStandingOn == -1 &&
                  g_Ball.baseBallAndFielderAreOn == BASE_THIRD)) &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                who = BASE_THIRD;
                break;
            }
            if ((hexMovementsInEachBaseline1for2back4stop & 0x1000) != 0 &&
                g_Runners[originalBaseOfRunnerInThisBaseline[BASE_THIRD]].percentTowardsNextBase > 0.15f &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) {
                who = BASE_THIRD;
                break;
            }
        }
        if (originalBaseOfRunnerInThisBaseline[BASE_SECOND] >= 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 5) {
            if ((g_Runners[originalBaseOfRunnerInThisBaseline[BASE_SECOND]].percentTowardsNextBase > 0.2f ||
                 (g_Runners[originalBaseOfRunnerInThisBaseline[BASE_SECOND]].baseStandingOn == -1 &&
                  g_Ball.baseBallAndFielderAreOn == BASE_SECOND)) &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
                who = BASE_SECOND;
                break;
            }
            if ((hexMovementsInEachBaseline1for2back4stop & 0x100) != 0 &&
                g_Runners[originalBaseOfRunnerInThisBaseline[BASE_SECOND]].percentTowardsNextBase >= 0.15f &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) {
                who = BASE_SECOND;
                break;
            }
        }
        if (originalBaseOfRunnerInThisBaseline[BASE_FIRST] >= 0 &&
            fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 5) {
            if ((g_Runners[originalBaseOfRunnerInThisBaseline[BASE_FIRST]].percentTowardsNextBase > 0.2f ||
                 (g_Runners[originalBaseOfRunnerInThisBaseline[BASE_FIRST]].baseStandingOn == -1 &&
                  g_Ball.baseBallAndFielderAreOn == BASE_FIRST)) &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
                who = BASE_FIRST;
                break;
            }
            if ((hexMovementsInEachBaseline1for2back4stop & 0x10) != 0 &&
                g_Runners[originalBaseOfRunnerInThisBaseline[BASE_FIRST]].percentTowardsNextBase > 0.15f &&
                fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
                who = BASE_FIRST;
                break;
            }
        }
        return 0;
    } while (0);
    if (g_Ball.ballDistanceFromBase[BASE_HOME] < 3.0f && g_FieldingLogic.locationThrownTo == COVER_LOCATION_SECOND &&
        originalBaseOfRunnerInThisBaseline[BASE_THIRD] >= 0 && who == BASE_FIRST) {
        if (g_Runners[originalBaseOfRunnerInThisBaseline[who]].fractionalBasesRan <= 1.2f) {
            BOOL cutoffReady;

            if (g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND] == -1) {
                cutoffReady = 0;
            } else if (g_FieldingLogic.playerAtMoundCutoffLocation != 1) {
                cutoffReady = 0;
            } else if (g_Fielders[g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_MOUND]].locationResponsibleForCovering != COVER_LOCATION_MOUND_CUTOFF) {
                cutoffReady = 0;
            } else if (g_Fielders[g_Ball.fielderWBallIndex].distanceToMound < 10.0f) {
                cutoffReady = 0;
            } else {
                cutoffReady = 1;
            }
            if (cutoffReady) {
                g_FieldingLogic.ballHolderTargetBase = -1;
                g_FieldingLogic.locationThrownTo = COVER_LOCATION_MOUND_CUTOFF;
            }
        }
    }
    return 1;
}

// .text:0x000A2404 size:0x1C0 mapped:0x806E1498
// g_Runners and fielderDesperationLevel are indexed by the base in order[]. That is
// right only while each runner's slot is the base they started on (RUNNER_SLOT_FROM_*).
BOOL throwOutRunnerTaggingUpInd(void) {
    int order[3];
    int* p;
    int i;
    int base;

    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT) {
        return 0;
    }
    if (numRunnersOnField == 0) {
        return 0;
    }
    if (g_Ball.ballDistanceFromBase[BASE_FIRST] < g_Ball.ballDistanceFromBase[BASE_THIRD]) {
        if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_FIRST]) {
            order[0] = 2;
            order[1] = 1;
            order[2] = 3;
        } else if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_THIRD]) {
            order[0] = 1;
            order[1] = 2;
            order[2] = 3;
        } else {
            order[0] = 1;
            order[1] = 3;
            order[2] = 2;
        }
    } else if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_THIRD]) {
        order[0] = 2;
        order[1] = 3;
        order[2] = 1;
    } else if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_FIRST]) {
        order[0] = 3;
        order[1] = 2;
        order[2] = 1;
    } else {
        order[0] = 3;
        order[1] = 1;
        order[2] = 2;
    }
    p = order;
    for (i = 0; i < 3; i++) {
        base = *p;
        if (g_Runners[base].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[base].tagUpStatus == TAG_UP_TYPE_MUST_RETURN && fielderDesperationLevel[base] <= 4 &&
            fielderAIMakePlay(base) != 0) {
            return 1;
        }
        p++;
    }
    return 0;
}

// .text:0x000A222C size:0x1D8 mapped:0x806E12C0
// g_Runners and fielderDesperationLevel are indexed by the base in order[]. That is
// right only while each runner's slot is the base they started on (RUNNER_SLOT_FROM_*).
BOOL canThrowOutRunnerWhoNeedsToTagUp(void) {
    int order[3];
    int* p;
    int i;
    int base;

    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT) {
        return 0;
    }
    if (numRunnersOnField == 0) {
        return 0;
    }
    if (g_Ball.ballDistanceFromBase[BASE_FIRST] < g_Ball.ballDistanceFromBase[BASE_THIRD]) {
        if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_FIRST]) {
            order[0] = 2;
            order[1] = 1;
            order[2] = 3;
        } else if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_THIRD]) {
            order[0] = 1;
            order[1] = 2;
            order[2] = 3;
        } else {
            order[0] = 1;
            order[1] = 3;
            order[2] = 2;
        }
    } else if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_THIRD]) {
        order[0] = 2;
        order[1] = 3;
        order[2] = 1;
    } else if (g_Ball.ballDistanceFromBase[BASE_SECOND] < g_Ball.ballDistanceFromBase[BASE_FIRST]) {
        order[0] = 3;
        order[1] = 2;
        order[2] = 1;
    } else {
        order[0] = 3;
        order[1] = 1;
        order[2] = 2;
    }
    p = order;
    for (i = 0; i < 3; i++) {
        base = *p;
        if (g_Runners[base].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[base].tagUpStatus == TAG_UP_TYPE_MUST_RETURN && fielderDesperationLevel[base] <= 4 &&
            g_Ball.ballDistanceFromBase[base] < 45.0f && fielderAIMakePlay(base) != 0) {
            return 1;
        }
        p++;
    }
    return 0;
}

// .text:0x000A2048 size:0x1E4 mapped:0x806E10DC
BOOL fielderAI_throwAheadOfRunners(void) {
    int i;
    int flags = 0;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            if (g_Runners[i].fractionalBasesRan < 1.7f) {
                flags |= 0x10;
            } else if (g_Runners[i].fractionalBasesRan < 2.2f) {
                flags |= 0x100;
            } else if (g_Runners[i].fractionalBasesRan <= 3.0f) {
                flags |= 0x1000;
            }
        }
    }
    if (g_Ball.ballAngleFromHome > 0x500) {
        if (flags & 0x1000) {
            fielderAI_runOrThrowToBase(BASE_THIRD);
            return 1;
        } else if (flags & 0x100) {
            fielderAI_runOrThrowToBase(BASE_THIRD);
            return 1;
        } else if (flags & 0x10) {
            fielderAI_runOrThrowToBase(BASE_SECOND);
            return 1;
        }
        return 0;
    }
    if (g_Ball.ballAngleFromHome > ANGLE4K(90)) {
        if (flags & 0x1000) {
            fielderAI_runOrThrowToBase(BASE_THIRD);
            return 1;
        } else if ((flags & 0x100) && !(flags & 0x1000)) {
            fielderAI_runOrThrowToBase(BASE_SECOND);
            return 1;
        }
        return 0;
    }
    if (flags & 0x1000) {
        if (!(flags & 0x10) || (flags & 0x100)) {
            fielderAI_runOrThrowToBase(BASE_HOME);
            return 1;
        }
    } else if (flags & 0x100) {
        fielderAI_runOrThrowToBase(BASE_THIRD);
        return 1;
    }
    return 0;
}

// .text:0x000A1F3C size:0x10C mapped:0x806E0FD0
BOOL fielderAI_playOnRunnerPastThird(void) {
    int base;
    int i;

    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID) {
        return 0;
    }
    base = originalBaseOfRunnerInThisBaseline[BASE_THIRD];
    if (base < 0 || base > RUNNER_SLOT_FROM_THIRD) {
        return 0;
    }
    if (fielderDesperationLevel[base] >= 7) {
        return 0;
    }
    if (g_Runners[base].tagUpStatus != TAG_UP_TYPE_NONE) {
        return 0;
    }
    if (base >= 1) {
        for (i = base - 1; i >= 0; i--) {
            f32 pct = g_Runners[i].percentTowardsNextBase;
            if (pct > 0.15f && pct < 0.85f) {
                return 0;
            }
        }
    }
    if (fielderAIMakePlay(base) != 0) {
        return 1;
    }
    return 0;
}

// .text:0x000A1DA0 size:0x19C mapped:0x806E0E34
BOOL fielderAI_throwHomeOnRunnerNearThird(void) {
    InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];

    if (fielder->distanceFromHomePlate > 80.0f - 0.1f * (100 - fielder->throwingArm)) {
        return 0;
    }
    if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD &&
        g_Runners[RUNNER_SLOT_FROM_THIRD].fractionalBasesRan < 3.15f &&
        (g_Runners[RUNNER_SLOT_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_STOPPED || g_Runners[RUNNER_SLOT_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS)) {
    } else if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD &&
               g_Runners[RUNNER_SLOT_FROM_SECOND].fractionalBasesRan > 2.85f &&
               g_Runners[RUNNER_SLOT_FROM_SECOND].fractionalBasesRan <= 3.15f && g_Runners[RUNNER_SLOT_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS &&
               g_Runners[RUNNER_SLOT_FROM_SECOND].tagUpStatus == TAG_UP_TYPE_NONE) {
    } else {
        return 0;
    }
    if (g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_ON_FIELD) {
        if (g_Runners[RUNNER_SLOT_FROM_FIRST].tagUpStatus != TAG_UP_TYPE_NONE) {
            if (g_Runners[RUNNER_SLOT_FROM_FIRST].fractionalBasesRan > 1.5f) {
                return 0;
            }
        } else if (g_Runners[RUNNER_SLOT_FROM_FIRST].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            if (g_Runners[RUNNER_SLOT_FROM_FIRST].fractionalBasesRan <= 0.7f) {
                return 0;
            }
        }
    }
    g_FieldingLogic.locationThrownTo = COVER_LOCATION_HOME;
    g_FieldingLogic.ballHolderTargetBase = -1;
    g_FieldingLogic.runnerChasingAfter = -1;
    return 1;
}

// .text:0x000A1D04 size:0x9C mapped:0x806E0D98
int fielderAIGetFocusRunner(void) {
    int prev;
    int i;
    f32 best = -10.0f;

    for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            f32 pos = g_Runners[i].fractionalBasesRan;
            f32 diff = pos - best;
            if (diff < 0.0f) {
                diff = -diff;
            }
            if (diff < 0.35f) {
                if (g_Runners[prev].baseStandingOn < 0) {
                    return prev;
                }
                return i;
            }
            best = pos;
            prev = i;
        }
    }
    return -1;
}

// .text:0x000A009C size:0x1C68 mapped:0x806DF130
void fielderAIDecideWhatRunnerToTarget(int fielderIndex) {
    // Kept goto: it leaves two nested loops, and a flag adds a test.
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    BOOL highSkillLowDesperation = FALSE;
    int focusRunner;
    int i;

    if (g_FieldingLogic.throwWaitingInd != 0) {
        if (g_RunningLogic.nOffensivePlayersOnField == 0) {
            if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
                g_FieldingLogic.locationThrownTo = COVER_LOCATION_CUTOFF;
            } else {
                return;
            }
        }
    } else {
        f32 rangeF = (f32)(fielderAIThrowDecisionFrames[VIDEO_RATE][1] - fielderAIThrowDecisionFrames[VIDEO_RATE][0]);
        int limit;

        rangeF *= g_AiLogic.aIDifficultyMultiplierArray[g_GameLogic.fieldingTeamIsHome];
        limit = fielderAIThrowDecisionFrames[VIDEO_RATE][0] + (int)rangeF;

        if (g_Ball.numberOfThrowsDuringPlay <= 1 && g_Ball.timeSinceBallPickedUp < limit &&
            g_Ball.numberOfThrowsDuringPlay <= 1 &&
            (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_STEAL || fielderIndex != FIELDING_POSITION_CATCHER || g_Ball.framesSinceHit >= 200)) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
            g_FieldingLogic.ballHolderTargetBase = -1;
            return;
        }
        if (g_FieldingLogic.bodyCheckResult != BODY_CHECK_RESULT_NONE) {
            return;
        }
        if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING || g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
            g_FieldingLogic.ballHolderTargetBase = -1;
            return;
        }
        if (g_RunningLogic.nOffensivePlayersOnField == 0 && g_Ball.timeSinceBallPickedUp < 60) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
            g_FieldingLogic.ballHolderTargetBase = -1;
            return;
        }
    }

    numRunnersOnField = 0;
    runnersInStartingBaselineBits = 0;
    enoughTimeToGetLeadRunnerAt2B = 0;
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
            runnersInStartingBaselineBits |= 1 << (i * 4);
        }
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            numRunnersOnField++;
        }
    }
    if (g_FieldingLogic._010d != 0) {
        fielder->throwWindupEstimate = LONG_THROW_WINDUP_FRAMES;
    }
    fielderAICalcUrgencyLevel();
    fieldingAIPlayStrategy();
    fielderAIComputeBaselineMovements();
    fielderAICheckTimeForLeadRunnerAt2B();
    focusRunner = fielderAIGetFocusRunner();

    if ((g_Ball.ballZoneAwayFromHome == BALL_ZONE_OF_DEEP || (g_Ball.ballZoneAwayFromHome == BALL_ZONE_OF_MID && fielderIndex >= FIELDING_POSITION_LEFT_FIELD)) &&
        g_FieldingLogic.cutoffFielderIndex >= 0 && g_FieldingLogic.cutoffFielderIndex != fielderIndex) {
        if (canThrowOutRunnerWhoNeedsToTagUp() == 0 && fielderAIOutfieldPlayAttemptInd() == 0) {
            if (!fielderAI_throwHomeOnRunnerNearThird()) {
                g_FieldingLogic.locationThrownTo = COVER_LOCATION_CUTOFF;
                g_FieldingLogic.ballHolderTargetBase = -1;
                g_FieldingLogic.runnerChasingAfter = -1;
            }
        }
    } else {
        do {
            if (g_BallsStrikesOuts.outs == OUTS_PER_HALF_INNING - 1) {
                if (g_Runners[RUNNER_SLOT_FROM_FIRST].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE && fielderDesperationLevel[1] <= 2) {
                    if (fielder->AILevel3Weak0Powerful <= 1 && fielderDesperationLevel[1] <= 0) {
                        highSkillLowDesperation = TRUE;
                    }
                    if (isBallNearOrBeyondSecondBase() && fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0) {
                        break;
                    }
                }
                if ((hexBaserunnerTracker & RUNNER_BIT_BATTER) != 0 && fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 6) {
                    if (fielderDesperationLevel[RUNNER_SLOT_BATTER] >= 4) {
                        int runnerIndex = 1;
                        InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_FIRST];
                        s32* base = &originalBaseOfRunnerInThisBaseline[BASE_FIRST];

                        do {
                            if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD &&
                                (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) &&
                                runnerIndex == runner->currentBase &&
                                fielder->distanceToBases[runner->nextBase] < 3.0f &&
                                fielderDesperationLevel[*base] <= 3 && runner->distanceFromBall < 5.0f &&
                                fielderAIMakePlay(*base) != 0) {
                                goto checkOverrideReasons;
                            }
                            runnerIndex++;
                            runner++;
                            base++;
                        } while (runnerIndex <= RUNNER_SLOT_COUNT - 1);
                    }
                    if (fielder->AILevel3Weak0Powerful <= 1 && fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 0) {
                        highSkillLowDesperation = TRUE;
                    }
                    fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]);
                    break;
                }
            }
            if (hexBaserunnerTracker == RUNNER_BIT_BATTER) {
                if (fielder->AILevel3Weak0Powerful <= 1 && fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 0) {
                    highSkillLowDesperation = TRUE;
                }
                if (fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 6 && fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]) != 0) {
                    break;
                }
            }
            if (urgencyLevel == 3 && fielderAITarget_urgency3()) {
                break;
            }
            if (urgencyLevel == 2 && fielderAITarget_urgency2()) {
                break;
            }
            if ((hexBaserunnerTracker == RUNNER_BIT_ON_THIRD && fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_THIRD]] <= 6 &&
                 fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_THIRD]) != 0) ||
                (hexBaserunnerTracker == RUNNER_BIT_ON_SECOND && fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_SECOND]] <= 6 &&
                 fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_SECOND]) != 0) ||
                (hexBaserunnerTracker == RUNNER_BIT_ON_FIRST && fielderDesperationLevel[originalBaseOfRunnerInThisBaseline[BASE_FIRST]] <= 5 &&
                 g_Runners[originalBaseOfRunnerInThisBaseline[BASE_FIRST]].overrunBaseStage == OVERRUN_STAGE_NONE &&
                 fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_FIRST]) != 0)) {
                break;
            }
            if (hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD) && fielderAITarget_basesLoaded()) {
                break;
            }
            if (hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_THIRD) && fielderAITarget_firstAndThird()) {
                break;
            }
            if ((hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND) || hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST)) && fielderAITarget_runnerOnFirst()) {
                break;
            }
            if ((hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_THIRD) || hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD)) && fielderAITarget_runnerOnThird()) {
                break;
            }
            if (hexBaserunnerTracker == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_SECOND) && fielderAITarget_runnerOnSecond()) {
                break;
            }
            if ((hexBaserunnerTracker & RUNNER_BIT_BATTER) != 0 && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
                if (g_Ball.ballZoneWhenCaught <= BALL_ZONE_IF_DIRT) {
                    if (fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 6 && fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]) != 0) {
                        break;
                    }
                } else if (fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 4 && fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]) != 0) {
                    break;
                }
            }
            if (throwOutRunnerTaggingUpInd() != 0 || genericPlayOnRunnerOffBase() != 0 ||
                ((hexBaserunnerTracker & RUNNER_BIT_BATTER) != 0 && fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 6 &&
                 fielderAIMakePlay(originalBaseOfRunnerInThisBaseline[BASE_HOME]) != 0)) {
                break;
            }
            if ((hexBaserunnerTracker & RUNNER_BIT_ON_THIRD) != 0 && fielderAI_playOnRunnerPastThird()) {
                break;
            }
            if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW && fielderAI_throwAheadOfRunners() != 0) {
                break;
            }
            if (focusRunner >= 0) {
                fielderAIMakePlay(focusRunner);
            } else {
                InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_THIRD];

                for (i = RUNNER_SLOT_COUNT - 1; i >= 0; i--, runner--) {
                    if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD && runner->baseStandingOn < 0 &&
                        runner->runningDirectionCode == RUNNER_MOVEMENT_STOPPED) {
                        fielderAIMakePlay(i);
                        break;
                    }
                }
            }
        } while (0);
    }
checkOverrideReasons: // goto: leaves two nested loops
    if (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD) {
        s16 covering = g_FieldingLogic.fielderAssignedLocationIndex[g_FieldingLogic.locationThrownTo];

        if (covering >= 0 && (g_Fielders[covering].onFire != 0 || g_Fielders[covering].knockoutStatus != KNOCKOUT_STATUS_NONE ||
                              g_Fielders[covering].bodyCheckResult != BODY_CHECK_RESULT_NONE)) {
            g_FieldingLogic.ballHolderTargetBase = g_FieldingLogic.locationThrownTo;
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        }
    }
    if (g_RunningLogic.nOffensivePlayersAtStartOfPlay > 1 && g_BallsStrikesOuts.storedOuts <= 1 &&
        (hexBaserunnerTracker & RUNNER_BIT_BATTER) != 0 && g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.ballZoneWhenCaught <= BALL_ZONE_IF_DIRT &&
        g_FieldingLogic.locationThrownTo == COVER_LOCATION_FIRST && fielderDesperationLevel[RUNNER_SLOT_BATTER] <= 2) {
        if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            (g_Runners[RUNNER_SLOT_FROM_SECOND].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || g_Runners[RUNNER_SLOT_FROM_SECOND].runningDirectionCode == RUNNER_MOVEMENT_STOPPED) &&
            g_Runners[RUNNER_SLOT_FROM_SECOND].fractionalBasesRan <= 2.25f && g_Runners[RUNNER_SLOT_FROM_SECOND].baseStandingOn < 0) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        }
        if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            (g_Runners[RUNNER_SLOT_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || g_Runners[RUNNER_SLOT_FROM_THIRD].runningDirectionCode == RUNNER_MOVEMENT_STOPPED) &&
            g_Runners[RUNNER_SLOT_FROM_THIRD].fractionalBasesRan <= 3.25f && g_Runners[RUNNER_SLOT_FROM_THIRD].baseStandingOn < 0) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        }
    }
    if (highSkillLowDesperation && g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME &&
        g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD &&
        fielder->always0_ == 1) {
        g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    }
    if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_CUTOFF) {
        if (g_FieldingLogic.cutoffFielderIndex < 0) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        } else if (g_FieldingLogic.cutoffFielderIndex == fielderIndex) {
            g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
        } else {
            if (5.0f + g_Fielders[g_FieldingLogic.cutoffFielderIndex].distanceToMound >
                fielder->distanceToMound) {
                g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
            }
            if (fielder->distanceFromEachFielder[g_FieldingLogic.cutoffFielderIndex] < 5.0f) {
                g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
            }
        }
    }
    if (fielder->animatingActionInd == 0) {
        if (g_FieldingLogic.ballHolderTargetBase >= 0) {
            if (g_Ball.numberOfThrowsDuringPlay == 1 && g_Ball.timeSinceBallPickedUp < 45 &&
                g_FieldingLogic.fielderActionBeingProcessed != FIELDER_ACTION_NONE) {
                g_FieldingLogic.ballHolderTargetBase = -1;
            } else {
                fielderAIChaseRunner();
            }
        }
    } else {
        g_FieldingLogic.ballHolderTargetBase = -1;
    }
    if (g_FieldingLogic._010d != 0) {
        if (g_Ball.timeSinceBallPickedUp >= 0 && g_Ball.timeSinceBallPickedUp < FRAMES(40)) {
            if (g_FieldingLogic.locationThrownTo >= 0) {
                g_FieldingLogic._010c = 1;
                g_FieldingLogic._010d = 0;
            }
        } else {
            g_FieldingLogic._010d = 0;
        }
    }
}

