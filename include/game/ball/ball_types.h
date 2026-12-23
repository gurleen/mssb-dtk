#ifndef __GAME_BALL_BALL_TYPES_H_
#define __GAME_BALL_BALL_TYPES_H_

// Ball state: InMemBallType (g_Ball) and its enums.

#include "mssbTypes.h"
#include "game/math/vectors.h"
#include "game/ball/collision_primitives.h"

// g_Ball.ballStoppingCode1ReallySlow2Stopped: how slowly the ball is moving on the ground.
typedef enum _BALL_STOPPING_CODE {
    BALL_STOPPING_CODE_MOVING,      // 0: not slow enough to count as stopped
    BALL_STOPPING_CODE_REALLY_SLOW, // 1: on the ground and speed 0.1 or less
    BALL_STOPPING_CODE_STOPPED,     // 2: on the ground and speed under 0.005, velocity zeroed
} BALL_STOPPING_CODE;

typedef struct _CoordAndDist {
    VecXYZ pos;
    f32 dist;
} CoordAndDist;

typedef struct {
    /*0x000*/ VecXYZ _000[33];
    artificial_padding(0, 0x198, VecXYZ[33]);
    /*0x198*/ VecXYZ velocity;
    /*0x1A4*/ VecXYZ acceleration;
    /*0x1B0*/ f32 gravity; // 0.00275f
    /*0x1B4*/ f32 threeFrameLookback[2];
    /*0x1BC*/ f32 twoFrameLookback[2];
    /*0x1C4*/ f32 throwYAtSelectedFuturePoint;
    /*0x1C8*/ VecXZ ballLandingSpotOrHeldSpot;
    /*0x1D0*/ f32 hitLandingSpotDistFromHome;
    /*0x1D4*/ CoordAndDist futureCoordsAndDist[360];
} BallPathState;

typedef struct _matchShorts {
    /*0x00*/ s16 always0_pickupDelayFrames; // would keep fielders off a loose ball for its first 20 to 30 frames, but nothing starts it
    /*0x02*/ s16 ballAndFielderOnBaseFrames;
    /*0x04*/ s16 ballOverWallFrames;
    /*0x06*/ Orientationf ballSpinAngle;
    /*0x0C*/ s16 _0C;
    /*0x0E*/ s16 framesSinceFoulCalled;
    /*0x10*/ s16 unused_framesHeldBeforeThrow;
    /*0x12*/ s16 framesOnGround;
    /*0x14*/ s16 bananaHitStartFrame;
    /*0x16*/ s16 bananaHitEndFrame;
    /*0x18*/ s16 garlicHitFramesUntilHitGroundForSplit;
    /*0x1A*/ s16 garlicHitFramesSinceSplit;
    /*0x1C*/ s16 framesInsidePlant;
} matchShorts;

typedef enum{
    /* 0x0*/ BALL_STATE_HIT,
    /* 0x1*/ BALL_STATE_HELD,
    /* 0x2*/ BALL_STATE_THROWN,
    /* 0x3*/ BALL_STATE_LOOSE,
} BallStateE;

// g_Ball.looseThrowState
typedef enum _LOOSE_THROW_STATE {
    /* 0 */ LOOSE_THROW_STATE_NONE,
    /* 1 */ LOOSE_THROW_STATE_PASSED_TARGET,
    /* 2 */ LOOSE_THROW_STATE_SHORT_OF_TARGET,
} LOOSE_THROW_STATE;

// g_Ball.howFoulTheBallWillBe: how far the landing spot is past the nearer foul line.
typedef enum _HOW_FOUL_BALL {
    HOW_FOUL_BALL_NOT_FOUL,      // 0: inside the line, or a home run
    HOW_FOUL_BALL_SLIGHTLY,      // 1: foul by a little
    HOW_FOUL_BALL_CLEARLY,       // 2: foul by more
    HOW_FOUL_BALL_FAR,           // 3: foul by a lot; the infield fly rule is not checked
} HOW_FOUL_BALL;

// g_Ball.wallClearanceLevel: how far past the wall the hit would land.
typedef enum _WALL_CLEARANCE_LEVEL {
    WALL_CLEARANCE_NONE,         // 0: no wall in the way, or the ball lands short of it
    WALL_CLEARANCE_BARELY,       // 1: lands just past the wall
    WALL_CLEARANCE_CLEARS,       // 2: lands well past the wall
    WALL_CLEARANCE_FAR,          // 3: lands far past the wall, high, and on the centre side
} WALL_CLEARANCE_LEVEL;

// g_Ball.homeRunClassification: how deep the predicted landing spot is, set when the hit is in the home run direction.
typedef enum _HOME_RUN_CLASSIFICATION {
    HOME_RUN_CLASSIFICATION_NONE,       // 0: not a home run candidate
    HOME_RUN_CLASSIFICATION_LONG_HOME_RUN,       // 1: a long home run (replay reason; trajectory situations 1 to 4 in ball_trajectory.c)
    HOME_RUN_CLASSIFICATION_HOME_RUN,   // 2: a home run
    HOME_RUN_CLASSIFICATION_DEEP_FLY,   // 3: a deep fly ball, short of the home run distance
} HOME_RUN_CLASSIFICATION;

// g_Ball.bobbleLocation_1fair_2foul: where the ball was when the first fielder handled it.
typedef enum _BOBBLE_LOCATION {
    BOBBLE_LOCATION_NONE,        // 0: no fielder has handled the ball yet
    BOBBLE_LOCATION_FAIR,        // 1: the ball was on fair ground
    BOBBLE_LOCATION_FOUL,        // 2: the ball was on foul ground
} BOBBLE_LOCATION;

typedef struct _InMemBallType {
    /*0x0000*/ VecXYZ ballPosition;
    /*0x000C*/ VecXYZ offsetWhilePickedUpHistory[4];
    /*0x003C*/ VecXYZ pastCoordinates[27];
    /*0x0180*/ BallPathState physicsSubstruct;
    /*0x19D4*/ f32 maxYOfHit;
    /*0x19D8*/ VecXZ ballWillHitWallPos;
    /*0x19E0*/ f32 wallAndBallIntersectionDistFromHome;
    /*0x19E4*/ f32 hitWallNormalX;
    /*0x19E8*/ f32 hitWallNormalZ;
    /*0x19EC*/ VecXYZ throwDestination;
    /*0x19F8*/ VecXZ throwTarget;
    /*0x1A00*/ f32 ballDistanceFromHome;
    /*0x1A04*/ f32 ballDistanceFromBase[NUM_BASES];
    /*0x1A14*/ f32 ballVelocity;
    /*0x1A18*/ VecXZ ballVelocityPercent;
    /*0x1A20*/ f32 ballHitGrroundDistanceFromHome;
    /*0x1A24*/ f32 distLandingSpotToMound;
    /*0x1A28*/ f32 groundYForBounces;
    /*0x1A2C*/ VecXZ landingSpotLocation;
    /*0x1A34*/ VecXZ throwStartingLocation;
    /*0x1A3C*/ VecXYZ deadballLastLoc;
    /*0x1A48*/ f32 hitHeightAt33m; // height of the estimated path when it is first more than 33 m from home
    /*0x1A4C*/ f32 throwDistance;
    /*0x1A50*/ VecXZ ballPickedUpCaught;
    /*0x1A58*/ f32 ballEnergy;
    /*0x1A5C*/ f32 hittingAddedGravityFactor;
    /*0x1A60*/ VecXZ savedVelocity;
    /*0x1A68*/ VecXYZ warioStarHitCoords[15];
    /*0x1B1C*/ VecXZ peachDaisyStarHitFielderLoc;
    /*0x1B24*/ VecXZ unused_garlicHitRelated;
    /*0x1B2C*/ VecXYZ diveCatchLocationOffset;
    /*0x1B38*/ VecXYZ fielderActionCatchCoords;
    /*0x1B44*/ s32 collisionCode;
    /*0x1B48*/ E(s32, BALL_COLLISION_TYPE) prevCollisionCode;
    /*0x1B4C*/ s32 StaticRandomInt1;    // 0x80892684: match RNG state (ProjectRio-ASM's rollback test snapshots 0x20 bytes from here)
    /*0x1B50*/ s32 StaticRandomInt2;
    /*0x1B54*/ u32 StaticRandomInt1_prePitch;
    /*0x1B58*/ s16 airResistance; // 40
    /*0x1B5A*/ s16 _1B58;
    /*0x1B5C*/ s16 frameBallWillHitWall; // unused
    /*0x1B5E*/ s16 hangtimeOfHit;
    /*0x1B60*/ s16 framesUntilBallHitsGround;
    /*0x1B62*/ s16 framesUntilThrowReachesDest;
    /*0x1B64*/ s16 totalFramesAtPlay;
    /*0x1B66*/ s16 framesSinceHit; // +100 For Pickoff
    /*0x1B68*/ s16 pitchHangtimeCounter;
    /*0x1B6A*/ s16 postPitchResultCounter;
    /*0x1B6C*/ s16 framesSinceThrowStarted;
    /*0x1B6E*/ s16 timeSinceBallPickedUp;
    /*0x1B70*/ s16 framesSincePickOff;
    /*0x1B72*/ s16 framesSinceBallHitGroundOrWasCaught;
    /*0x1B74*/ s16 framesSinceLastBounce;
    /*0x1B76*/ s16 framesSinceBallHitWall;
    /*0x1B78*/ s16 fielderWBallIndex;
    /*0x1B7A*/ E(s16, BALL_RESULT_TYPE) AtBat_ContactResult;
    /*0x1B7C*/ E(s16, FIELDED_TERRITORY) fieldedTerritory;
    /*0x1B7E*/ s16 fielderAboutToGetBall_hasBall;
    /*0x1B80*/ sAng ballAngleFromHome;
    /*0x1B82*/ sAng ballTravelAngle;
    /*0x1B84*/ s16 landingSpotAngle;
    /*0x1B86*/ s16 baseBallAndFielderAreOn;
    /*0x1B88*/ s16 unused_always_neg1; // -1
    /*0x1B8A*/ s16 fielderBeingThrownTo;
    /*0x1B8C*/ s16 wallBounceFrames; // 3 when the ball bounces off a wall, then counts down
    /*0x1B8E*/ s16 fielderWithBallIndexStored;
    /*0x1B90*/ s16 fielderWithBallIndexStored2;
    /*0x1B92*/ s16 fielderWhoGotFirstOut; // of the play
    /*0x1B94*/ s16 throwingFielder;
    /*0x1B96*/ s16 wallHitCount; // times the ball hit a wall; 2 or more is a ground rule double
    /*0x1B98*/ s16 unused_frameHitGetsAboveY_1_3; // unused_frameHitGetsAboveY=1.3
    /*0x1B9A*/ s16 Hit_VerticalAngle;
    /*0x1B9C*/ sAng Hit_HorizontalAngle;
    /*0x1B9E*/ s16 Hit_HorizontalPower; // bODBasePoints
    /*0x1BA0*/ matchShorts matchFramesAndBallAngle;
    /*0x1BBE*/ E(u8, BALL_ZONE) ballZoneAwayFromHome;
    /*0x1BBF*/ E(u8, BALL_ZONE) landingSpotZoneAwayFromHome;
    /*0x1BC0*/ u8 always1_ballWillHitWallInd; // seeminglyAlways1_ballCollideWallRelated;
    /*0x1BC1*/ E(u8, WALL_CLEARANCE_LEVEL) wallClearanceLevel; // how far past the wall the hit would land: 0 short of it, 1, 2, 3 well over
    /*0x1BC2*/ u8 thrownBallHasHitGround;
    /*0x1BC3*/ E(u8, HIT_TRAJECTORY) hitTrajectory;
    /*0x1BC4*/ E(u8, HIT_PLAY_TYPE) hitPlayType;
    /*0x1BC5*/ E(u8, HIT_SPEED_CLASS) hitSpeedClass;
    /*0x1BC6*/ u8 ballInitialHitDoneInd;
    /*0x1BC7*/ E(u8, HOW_FOUL_BALL) howFoulTheBallWillBe;
    /*0x1BC8*/ u8 unused_fairFoulOverride; // would force the call: 1 foul, 2 fair
    /*0x1BC9*/ E(u8, BallStateE) ballState;
    /*0x1BCA*/ u8 ballIsLooseInd_unused;
    /*0x1BCB*/ u8 IsAntichemistryThrow;
    /*0x1BCC*/ u8 hitWallInd;
    /*0x1BCD*/ E(u8, HOME_RUN_CLASSIFICATION) homeRunClassification;
    /*0x1BCE*/ u8 lineDriveThroughPitcherInd;
    /*0x1BCF*/ u8 buntInd;
    /*0x1BD0*/ u8 groundRuleDoubleInd; // the ball has hit a wall twice or left the field; it stops moving
    /*0x1BD1*/ E(u8, DEAD_BALL_REASON) deadBallReason;
    /*0x1BD2*/ u8 deadBallRBIsAddedInd;
    /*0x1BD3*/ u8 foulBuntStrikeoutInd; // bunted foul for the third strike
    /*0x1BD4*/ u8 ballOnMoundInd;
    /*0x1BD5*/ u8 throwHasLastedEstimatedNOfFrames;
    /*0x1BD6*/ u8 framesOnGroundUntilPickedUp;
    /*0x1BD7*/ u8 numberOfThrowsDuringPlay;
    /*0x1BD8*/ u8 numFieldersWhoHandledBallDuringPlay;
    /*0x1BD9*/ u8 numThrowsDuringPlay;
    /*0x1BDA*/ E(u8, BOBBLE_LOCATION) bobbleLocation_1fair_2foul;
    /*0x1BDB*/ u8 _1BDB;
    /*0x1BDC*/ u8 homeRunInd;
    /*0x1BDD*/ s8 ballZoneWhenCaught;
    /*0x1BDE*/ E(u8, BALL_STOPPING_CODE) ballStoppingCode1ReallySlow2Stopped;
    /*0x1BDF*/ u8 unused_fieldersHoldStillCode; // 1-4 would keep every fielder still
    /*0x1BE0*/ u8 throwTimeEstimatesCompleteInd;
    /*0x1BE1*/ E(u8, LOOSE_THROW_STATE) looseThrowState;
    /*0x1BE2*/ u8 ballZoneFromHomeAtStartOfThrow;
    /*0x1BE3*/ u8 looseBall_5FrameCountdown;
    /*0x1BE4*/ u8 ballIsRollingIndicator;
    /*0x1BE5*/ u8 inAirOrBefore2ndBounceOrLowBallEnergy;
    /*0x1BE6*/ u8 hardHitIndicator;
    /*0x1BE7*/ u8 currentStarSwing;
    /*0x1BE8*/ u8 currentStarSwing2;
    /*0x1BE9*/ u8 directionOfBananaHit;
    /*0x1BEA*/ u8 knockoutProcessedFlag;
    /*0x1BEB*/ u8 warioWaluGarlicIsActive;
    /*0x1BEC*/ u8 warioWaluStarHitDirection;
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
    /*0x1BED*/ u8 autoFielderAvoidDropSpotForPeachesStarHit;
#endif
    /*0x1BEE*/ u8 bODQualifyingHitInd;
    /*0x1BEF*/ u8 fielderActionOccuring;
    /*0x1BF0*/ u8 catchAnimationTotalFrames;
    /*0x1BF1*/ u8 hitStadiumObjectInd; // the ball hit a stadium hazard this play
    /*0x1BF2*/ u8 hitNoteBlockInd;
    /*0x1BF3*/ u8 pauseBallMovementWhenInPlant;
    /*0x1BF4*/ u8 ballCughtByPlantInd;
#if VERSION >= VERSION_JP // the demos have no wait after a plant lets go of the ball
    /*0x1BF5*/ u8 frameCountdownAfterLeavingPlant;
#endif
} InMemBallType; // size: 0x1BF8

#endif // !__GAME_BALL_BALL_TYPES_H_
