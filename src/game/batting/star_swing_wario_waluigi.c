#define REP_HEADER_DATA_FN getRepHeaderData_starSwingWarioWaluigi
#include "game/batting/star_swing_wario_waluigi.h"
#include "header_rep_data.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/system/scene_task_list.h"
#include "game/animation/scene_fx.h"
#include "main/effects/particle_effects.h"
#include "Dolphin/mtx.h"
#include "Dolphin/stl.h"
#include "main/system/system_state.h"

// Scratch of the scene task that runs garlicStarSwing_update.
typedef struct {
    u8 _00[0x14];
    u8 waluigiInd;
    E(u8, GARLIC_NODE_STAGE) stage;
    u8 delay;
    u8 framesLeft;
} GarlicStarSwingNode;


// Stages of one garlic trail. Each character has four, and Waluigi's trails follow Wario's.
typedef enum _GARLIC_TRAIL_STAGE {
    GARLIC_TRAIL_BEFORE_LIVE_BALL = 0,
    GARLIC_TRAIL_LIVE_BALL = 1,
    GARLIC_TRAIL_SPLIT = 2,
    GARLIC_TRAIL_AFTER_SPLIT = 3,
    GARLIC_TRAIL_STAGE_COUNT = 4,
} GARLIC_TRAIL_STAGE;

// GarlicStarSwingNode.stage: how far the garlic swing has got.
typedef enum _GARLIC_NODE_STAGE {
    GARLIC_NODE_STAGE_BEFORE_LIVE_BALL = 0, // the swing has started, the garlic ball is not yet in play
    GARLIC_NODE_STAGE_LIVE_BALL = 1,        // the garlic ball is in play
    GARLIC_NODE_STAGE_SPLIT = 2,            // the ball has split in two, and the decoy position is tracked
} GARLIC_NODE_STAGE;

// Wario's trail, then Waluigi's. Each has four stages: from the hit until the live-ball scene starts,
// from there until the ball splits in two, the burst as it splits, and after that.
BallTrailParams garlicStarSwingTrailParams[2 * GARLIC_TRAIL_STAGE_COUNT] = {
    { 0, 4, 3, 110000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xFFFF0000, { 0, 50000 }, 20000 },
    { 0, 4, 3, 110000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xFFFF0000, { 0, 50000 }, 20000 },
    { 0, 4, 12, 200000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xFFFF0000, { 0, 50000 }, 20000 },
    { 0, 4, 1, 90000, 111000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xFFFF0000, { 0, 50000 }, 20000 },
    { 0, 4, 3, 110000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xB559FF00, { 0, 50000 }, 20000 },
    { 0, 4, 3, 110000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xB559FF00, { 0, 50000 }, 20000 },
    { 0, 4, 12, 200000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xB559FF00, { 0, 50000 }, 20000 },
    { 0, 4, 1, 70000, 1000, 90000, 40, 1, 102000, 101000, 100, 10000000, 0xB559FF00, { 0, 50000 }, 20000 },
};

// Frames between puffs; each puff shortens the wait for the next by one frame. Only [0] is read.
u32 garlicStarSwingEmitDelays[2][4] = {
    { 10, 10, 10, 10 },
    { 10, 10, 10, 1 },
};

// The decoy ball bursts once more when it is this many frames from the ground.
u32 garlicStarSwingLandingBurstFrames[2] = { 40, 40 };

struct {
    GarlicStarSwingNode* node;
    u8 _04[0x24];
} garlicStarSwingState;

// .text:0x00160814 size:0xDC
void garlicStarSwing_start(int captain) {
    int waluigiInd;

    if (g_SceneEffects.starEffectFrames == 0) {
        garlicStarSwingState.node = (GarlicStarSwingNode*)insertSceneTask(garlicStarSwing_update, (u16)(currentDrawingItem->priority + 1));
        garlicStarSwingState.node->waluigiInd = captain == CAPTAIN_STAR_TYPE_WALUIGI;
        waluigiInd = garlicStarSwingState.node->waluigiInd;
        garlicStarSwingState.node->stage = GARLIC_NODE_STAGE_BEFORE_LIVE_BALL;
        garlicStarSwingState.node->delay = garlicStarSwingEmitDelays[waluigiInd][0];
        garlicStarSwingState.node->framesLeft = 0;
        g_SceneEffects.garlicLandingBurstFrames[garlicStarSwingState.node->waluigiInd != 0] =
            garlicStarSwingLandingBurstFrames[garlicStarSwingState.node->waluigiInd];
    }
}

// .text:0x00160578 size:0x29C
void garlicStarSwing_update(void) {
    GarlicStarSwingNode* node = (GarlicStarSwingNode*)currentDrawingItem;
    VecXYZ decoyPos;
    VecXYZ delta;
    int effectIndex;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
        return;
    }
    if (g_SceneEffects.starEffectActive == FALSE) {
        garlicStarSwingState.node = NULL;
        removeCurrentDrawingItem();
        return;
    }
    if (g_System.animationsFrozen != 0) {
        return;
    }
    if (node->stage == GARLIC_NODE_STAGE_BEFORE_LIVE_BALL && g_Ball.warioWaluGarlicIsActive != 0) {
        node->stage = GARLIC_NODE_STAGE_LIVE_BALL;
        node->framesLeft = 0;
    }
    if (node->framesLeft != 0) {
        node->framesLeft--;
        return;
    }
    if (node->stage == GARLIC_NODE_STAGE_BEFORE_LIVE_BALL) {
        // The trail here is picked from framesInLiveBallScene, not from the node stage. The node stages are a separate enum.
        effectIndex = g_GameLogic.framesInLiveBallScene >= 0;
    } else if (node->stage == GARLIC_NODE_STAGE_LIVE_BALL) {
        node->stage = GARLIC_NODE_STAGE_SPLIT;
        effectIndex = GARLIC_TRAIL_SPLIT;
    } else {
        effectIndex = GARLIC_TRAIL_AFTER_SPLIT;
    }
    if (node->waluigiInd != 0) {
        effectIndex += GARLIC_TRAIL_STAGE_COUNT;
    }
    PSVECSubtract((Vec*)&g_SceneEffects.starEffectPrevPos, (Vec*)&g_SceneEffects.starEffectPos, (Vec*)&delta);
    if (PSVECMag((Vec*)&delta)) {
        garlicStarSwingTrailParams[effectIndex].texture = g_SceneEffects.texture;
        spawnBallTrailParticles((Vec*)&g_SceneEffects.starEffectPos, (Vec*)&delta, (u8*)&garlicStarSwingTrailParams[effectIndex]);
    }
    decoyPos.x = g_Ball.warioStarHitCoords[2].x;
    decoyPos.y = -g_Ball.warioStarHitCoords[2].y;
    decoyPos.z = g_Ball.warioStarHitCoords[2].z;
    // GARLIC_TRAIL_AFTER_SPLIT - 1 is GARLIC_TRAIL_SPLIT, so a landing burst uses the split trail.
    if (effectIndex % GARLIC_TRAIL_STAGE_COUNT == GARLIC_TRAIL_AFTER_SPLIT) {
        PSVECSubtract((Vec*)&g_SceneEffects.garlicDecoyPrevPos, (Vec*)&decoyPos, (Vec*)&delta);
        if (PSVECMag((Vec*)&delta)) {
            if (g_Ball.framesUntilBallHitsGround == g_SceneEffects.garlicLandingBurstFrames[node->waluigiInd != 0]) {
                effectIndex--;
            }
            spawnBallTrailParticles((Vec*)&decoyPos, (Vec*)&delta, (u8*)&garlicStarSwingTrailParams[effectIndex]);
        }
    }
    if (node->stage == GARLIC_NODE_STAGE_SPLIT) {
        memcpy(&g_SceneEffects.garlicDecoyPrevPos, &decoyPos, sizeof(VecXYZ));
    }
    node->framesLeft = node->delay;
    if (node->delay != 0) {
        node->delay--;
    }
}
