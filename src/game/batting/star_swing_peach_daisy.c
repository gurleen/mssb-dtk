#include "game/batting/star_swing_peach_daisy.h"
#include "game/batting/star_effect_stage.h"
#define REP_HEADER_DATA_FN getRepHeaderData_starSwingPeachDaisy
#include "header_rep_data.h"
#include "game/baserunning/runner.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "main/system/input_types.h"
#include "Dolphin/rand.h"
#include "game/animation/scene_fx.h"
#include "main/effects/particle_effects.h"
#include "main/system/video_rate.h"
#include "Dolphin/stl.h"
#include "game/match_setup/gameplay_tables.h"
#include "main/system/sub.h"


// Star pitch effect. Values are multiplied by 100000, and target[0] is the z the pitch is followed to.
static DriftParams starPitchTargets[2] = {
    // Peach
    {
        0, 22, 0x80, 0, {50000, 100000}, 10, 0x20, 0x20,
        {-3000000, 6000000}, {-4500000, 4500000}, 0x80, {-100000, 0}, {0, 0}
    },
    // Daisy
    {
        0, 40, 0x80, 0, {70000, 90000}, 10, 0x20, 0x20,
        {-3000000, 6000000}, {-4500000, 4500000}, 0x80, {-100000, 0}, {-4500000, 4500000}
    },
};

// Star swing effect. The effect ends at a point of the flight picked at random between target[0] and
// target[1], as a percentage of the time from the top of the arc to the landing.
static DriftParams starSwingTargets[2] = {
    // Peach
    {
        0, 22, 0x100, 0, {80000, 150000}, 50, 0x20, 0x20,
        {-6000000, 6000000}, {-4500000, 4500000}, 0x20, {6000000, 9000000}, {0, 0}
    },
    // Daisy
    {
        0, 40, 0x100, 0, {80000, 150000}, 50, 0x20, 0x20,
        {-6000000, 6000000}, {-4500000, 4500000}, 0x20, {6000000, 9000000}, {-4500000, 4500000}
    },
};

// Daisy's star swing effect ends where the ball comes down to this height (multiplied by 100000).
static int daisySwingTargetHeight = 200000;

static DaisyStarEffectParams daisySwingEffect = {
    0, 40, 0x100, 30, 10000, {90000, 100000}, {60000, 70000}, {30, 40}, {0x20, 0x20}, {80000, 150000}, {-6000000, 6000000}, {-4500000, 4500000}, {2000000, 3000000}, {-4500000, 4500000}, {400000, 800000}, {70000, 80000}, {-100000, -120000}, {25000, 50000}, {0, 25000}
};

static DaisyStarEffectParams daisyPitchEffect = {
    0, 40, 0x80, 30, 10000, {90000, 100000}, {80000, 90000}, {20, 30}, {0x80, 0x80}, {70000, 90000}, {-3000000, 6000000}, {-4500000, 4500000}, {1500000, 2000000}, {-4500000, 4500000}, {400000, 800000}, {70000, 80000}, {-100000, -120000}, {25000, 50000}, {0, 25000}
};

// .text:0x0015C024 size:0x20C mapped:0x8079B0B8
void peachDaisyStarPitch_stepPhysics(VecXYZ* pos, VecXYZ* vel, VecXYZ* accel, BOOL applySteer) {
    f32 steer = 0.0f;
    s16* pc = pitchConstantsArray[VIDEO_RATE][g_Pitcher.specialPitchTypeCode];

    if (pos->z <= g_Pitcher.pitchZ_whenAirResistanceStarts) {
        f32 z = vel->z - vel->z * g_Pitcher.airResistance_veloAdj;
        if (z < -0.05f) {
            vel->x -= vel->x * g_Pitcher.airResistance_veloAdj;
            vel->y -= vel->y * g_Pitcher.airResistance_veloAdj;
            vel->z = z;
        }
    }

    vel->x *= g_Pitcher.decelerationFactor;
    vel->y *= g_Pitcher.decelerationFactor;
    vel->z *= g_Pitcher.decelerationFactor;

    vel->x += accel->x;

    pos->x += vel->x;
    pos->y += vel->y;
    pos->z += vel->z;

    if (applySteer) {
        f32 amount = LinearInterpolateToNewRange((f32)g_Pitcher.calced_curve, 1.0f, 100.0f, pc[1], pc[2]);
        u16 held;
        amount = 0.00005f * amount;
        held = g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]].buttonInput;

        if (held & INPUT_BUTTON_LEFT) {
            steer = -1.0f;
        } else if (held & INPUT_BUTTON_RIGHT) {
            steer = 1.0f;
        }

        if (steer) {
            vel->x = amount * steer;
        }
    }
}

// .text:0x0015C014 size:0x10 mapped:0x8079B0A8
// The ball is hidden by the effect until this many frames after the hit.
int daisyStarSwing_getReappearFrame(void) {
    return daisySwingEffect.frames;
}

// .text:0x0015C000 size:0x14 mapped:0x8079B094
// The ball was touched or landed early.
#if VERSION >= VERSION_JP // not in the demos
void daisyStarSwing_end(void) {
    daisySwingEffect.frames = 2;
}
#endif

// .text:0x0015BAA0 size:0x560 mapped:0x8079AB34
void peachDaisyStarEffect_setup(BOOL isDaisy) {
    VecXYZ vA, vB, accel;
    int stage; // 0 before the hit (star pitch), 1 after the hit (star swing), 2 star swing once the live-ball scene has started
    int i;

    if (g_GameLogic.framesInLiveBallScene >= 0) {
        stage = STAR_EFFECT_STAGE_LIVE_BALL;
    } else {
        stage = g_Ball.framesSinceHit > 0 ? STAR_EFFECT_STAGE_AFTER_HIT : STAR_EFFECT_STAGE_BEFORE_HIT;
    }

    switch (stage) {
    case STAR_EFFECT_STAGE_BEFORE_HIT:
        if (g_SceneEffects.starEffectFrames != 0) {
            break;
        }

        {
            f32 endZ = (f32)starPitchTargets[isDaisy].target[0] / STAR_FIXED_POINT_SCALE;

            memcpy(&vA, &g_Pitcher.ballCurrentPosition, sizeof(VecXYZ));
            memcpy(&vB, &g_Pitcher.ballVelocity, sizeof(VecXYZ));
            memcpy(&accel, &g_Pitcher.pitchCurveAccelX, sizeof(VecXYZ));

            starPitchTargets[isDaisy].frameCount = 0;
            while (vA.z > endZ) {
                peachDaisyStarPitch_stepPhysics(&vA, &vB, &accel, FALSE);
                starPitchTargets[isDaisy].frameCount++;
            }

            vA.y = -vA.y;
            vB.x = g_Pitcher.ballCurrentPosition.x;
            vB.y = -g_Pitcher.ballCurrentPosition.y;
            vB.z = g_Pitcher.ballCurrentPosition.z;

            if (isDaisy) {
                daisyPitchEffect.texture = g_SceneEffects.texture;
                daisyPitchEffect.frames = starPitchTargets[isDaisy].frameCount;
                spawnDaisyStarEffect((Vec*)&vB, (Vec*)&vA, (DaisyStarParams*)&daisyPitchEffect);
            } else {
                starPitchTargets[isDaisy].texture = g_SceneEffects.texture;
                spawnPeachStarEffect((Vec*)&vB, (Vec*)&vA, &starPitchTargets[isDaisy]);
            }
        }
        break;

    case STAR_EFFECT_STAGE_AFTER_HIT:
    case STAR_EFFECT_STAGE_LIVE_BALL:
        if (isDaisy) {
            daisySwingEffect.texture = g_SceneEffects.texture;
            memcpy(&vA, &g_Ball.ballPosition, sizeof(VecXYZ));

            i = 0;
            while (g_Ball.physicsSubstruct.futureCoordsAndDist[i + 1].pos.y >=
                   g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y) {
                i++;
            }

            {
                f32 thresh = (f32)daisySwingTargetHeight / STAR_FIXED_POINT_SCALE;
                while (g_Ball.physicsSubstruct.futureCoordsAndDist[i + 1].pos.y >= thresh) {
                    i++;
                }
            }

            daisySwingEffect.frames = i;
            memcpy(&vB, &g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos, sizeof(VecXYZ));

            vA.y = -vA.y;
            vB.y = -vB.y;
            spawnDaisyStarEffect((Vec*)&vA, (Vec*)&vB, (DaisyStarParams*)&daisySwingEffect);
        } else {
            f32 lo, range;

            starSwingTargets[isDaisy].texture = g_SceneEffects.texture;
            lo = (f32)starSwingTargets[isDaisy].target[0] / STAR_FIXED_POINT_SCALE / 100.0f;
            range = (f32)starSwingTargets[isDaisy].target[1] / STAR_FIXED_POINT_SCALE / 100.0f - lo;

            i = 0;
            while (g_Ball.physicsSubstruct.futureCoordsAndDist[i].pos.y <
                   g_Ball.physicsSubstruct.futureCoordsAndDist[i + 1].pos.y) {
                i++;
            }

            lo += range * (f32)rand() / RAND_EBISAWA_MAX;
            starSwingTargets[isDaisy].frameCount = (int)(lo * (f32)(g_Ball.hangtimeOfHit - i) + (f32)i);

            memcpy(&vA, &g_Ball.ballPosition, sizeof(VecXYZ));
            memcpy(&vB, &g_Ball.physicsSubstruct.futureCoordsAndDist[starSwingTargets[isDaisy].frameCount].pos,
                   sizeof(VecXYZ));

            vA.y = -vA.y;
            vB.y = -vB.y;
            spawnPeachStarEffect((Vec*)&vA, (Vec*)&vB, &starSwingTargets[isDaisy]);
        }
        break;
    }
}

// .text:0x0015B79C size:0x304 mapped:0x8079A830
void peachDaisyStarPitch_updateEffectTarget(BOOL isDaisy) {
    VecXYZ pos, vel, accel;
    f32 endZ = (f32)starPitchTargets[isDaisy].target[0] / STAR_FIXED_POINT_SCALE;

    memcpy(&pos, &g_Pitcher.ballCurrentPosition, sizeof(VecXYZ));
    memcpy(&vel, &g_Pitcher.ballVelocity, sizeof(VecXYZ));
    memcpy(&accel, &g_Pitcher.pitchCurveAccelX, sizeof(VecXYZ));

    while (pos.z > endZ) {
        peachDaisyStarPitch_stepPhysics(&pos, &vel, &accel, TRUE);
    }

    pos.y = -pos.y;

    if (isDaisy) {
        setDaisyStarEffectTarget((Vec*)&pos);
    } else {
        setPeachStarEffectTarget((Vec*)&pos);
    }
}
