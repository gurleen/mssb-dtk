#define REP_HEADER_DATA_FN getRepHeaderData_starSwingBowser
#include "game/batting/star_swing_bowser.h"
#include "game/batting/star_effect_stage.h"
#include "header_rep_data.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "Dolphin/mtx.h"
#include "game/animation/scene_fx.h"
#include "main/effects/particle_effects.h"
#include "main/system/system_state.h"


static BallTrailParams bowserStarSwingTrailParams[3] = {
    {0, 4, 6, 110000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xFFFFFF00, {0, 50000}, 20000},
    {0, 4, 6, 110000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xFFFFFF00, {0, 50000}, 20000},
    {0, 4, 6, 150000, 1000, 90000, 40, 1, 102000, 101000, 100, 2000000, 0xFFFFFF00, {0, 50000}, 20000},
};

// .text:0x0015F574 size:0xD4 mapped:0x8079E608
void bowserStarSwing_spawnTrail(void) {
    VecXYZ delta;
    int effectIndex;

    if (g_GameLogic.framesInLiveBallScene >= 0) {
        effectIndex = STAR_EFFECT_STAGE_LIVE_BALL;
    } else {
        effectIndex = g_Ball.framesSinceHit > 0;
    }

    PSVECSubtract((Vec*)&g_SceneEffects.starEffectPrevPos, (Vec*)&g_SceneEffects.starEffectPos, (Vec*)&delta);
    if (PSVECMag((Vec*)&delta)) {
        bowserStarSwingTrailParams[effectIndex].texture = g_SceneEffects.texture;
        if (g_System.animationsFrozen == FALSE) {
            spawnBallTrailParticles((Vec*)&g_SceneEffects.starEffectPos, (Vec*)&delta, (u8*)&bowserStarSwingTrailParams[effectIndex]);
        }
    }
}
