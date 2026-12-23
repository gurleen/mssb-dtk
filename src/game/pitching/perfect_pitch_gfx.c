#include "game/pitching/perfect_pitch_gfx.h"
#define REP_HEADER_DATA_FN getRepHeaderData_perfect_pitch_gfx
#include "header_rep_data.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/batting/charge_effects.h"
#include "game/batting/star_swing_peach_daisy.h"
#include "game/stadium/stadium_framework.h"
#include "C3/actor.h"
#include "Dolphin/mtx.h"
#include "Dolphin/stl.h"
#include "stl/math.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/camera_projection.h"
#include "C3/actor/actorAnim.h"
#include "main/model/actor_object.h"
#include "HugeAnimStruct.h"
#include "main/system/system_state.h"
#include "game/animation/scene_fx.h"
#include "main/model/character_model.h"
#include "main/graphics/graphic.h"
#include "main/system/main.h"

// Per-camera-slot drawing entry; _04 is the draw callback that receives the entry.
typedef struct _PerfectPitchEntry {
    /*0x00*/ u32 _00;
    /*0x04*/ void (*_04)(PerfectPitchTrail* trail);
    /*0x08*/ VecXYZ pos;
    /*0x14*/ Quaternion rot;
    /*0x24*/ u32 frame;
} PerfectPitchEntry;

// Two entries per camera slot, plus two trailing words.
typedef struct _PerfectPitchEntryTable {
    /*0x00*/ PerfectPitchEntry entries[2][2];
    /*0xA0*/ u32 _A0[2];
} PerfectPitchEntryTable;

// DrawingSceneStruct view: +0x14.. is scratch owned by perfectPitchTrail_update.
typedef struct _PerfectPitchNode {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ VecXYZ pos;
    /*0x20*/ Quaternion rot;
    /*0x30*/ u16 frame;
    /*0x32*/ u8 slot;
    /*0x33*/ u8 actorIndex;
    /*0x34*/ E(u8, BOOL) stop;
} PerfectPitchNode;


// Windup frames left when the star pitch effect starts, and when the charge glow starts.
#define STAR_PITCH_EFFECT_START_FRAME 0x23
#define PITCH_CHARGE_GLOW_START_FRAME 0x1E

static int perfectPitchTrailParams[2] = { 0x59D8, 8 };
static PerfectPitchNode* perfectPitchTrailNodes[2] = { NULL, NULL };
static PerfectPitchEntryTable perfectPitchTrailEntries = {
    {
        { { 0, perfectPitchTrail_draw, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, 0 },
          { 0, perfectPitchTrail_draw, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, 0 } },
        { { 0, perfectPitchTrail_draw, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, 0 },
          { 0, perfectPitchTrail_draw, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f }, 0 } },
    },
    { 3, 0 },
};


// .text:0x000CB344 size:0x68
void pitcherCharge_start(int actorIndex, int starType) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES
        || (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BOBOMB_DERBY
            && g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BARREL_BATTER)) {
        chargeEffect_start(actorIndex);
    }
    g_SceneEffects.starEffectCaptain = starType;
}

// .text:0x000CB284 size:0xC0 mapped:0x8070A318
void pitcherCharge_update(int actorIndex, int frame, f32 charge) {
    CharacterModel* actor;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES
        || (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BOBOMB_DERBY
            && g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BARREL_BATTER)) {
        if (g_SceneEffects.starEffectCaptain != CAPTAIN_STAR_TYPE_NONE && frame == STAR_PITCH_EFFECT_START_FRAME) {
            actor = hugeAnimStruct.objects[actorIndex];
            g_SceneEffects.starPitchEffectPos.x = actor->pos.x;
            g_SceneEffects.starPitchEffectPos.y = -actor->pos.y;
            g_SceneEffects.starPitchEffectPos.z = actor->pos.z;
            g_SceneEffects.flags |= SCENE_FX_STAR_PITCH_START;
        }
        applyChargeAnimationEffect(actorIndex, 100.0f * charge, 100.0f, frame == PITCH_CHARGE_GLOW_START_FRAME);
    }
}

// .text:0x000CB234 size:0x50 mapped:0x8070A2C8
void pitcherCharge_end(int actorIndex, BOOL immediate) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES
        || (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BOBOMB_DERBY
            && g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BARREL_BATTER)) {
        chargeEffect_end(actorIndex, immediate);
    }
}

// .text:0x000CB1B0 size:0x84 mapped:0x8070A244
void queueStarPitchEffect(int actorIndex, u8 pitch, int frame) {
    CharacterModel* actor;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES
        || (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BOBOMB_DERBY
            && g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BARREL_BATTER)) {
        if (frame == STAR_PITCH_EFFECT_START_FRAME) {
            g_SceneEffects.starEffectCaptain = pitch;
            actor = hugeAnimStruct.objects[actorIndex];
            g_SceneEffects.starPitchEffectPos.x = actor->pos.x;
            g_SceneEffects.starPitchEffectPos.y = -actor->pos.y;
            g_SceneEffects.starPitchEffectPos.z = actor->pos.z;
            g_SceneEffects.flags |= SCENE_FX_STAR_PITCH_START;
        }
    }
}

// .text:0x000CAF9C size:0x214 mapped:0x8070A030
void perfectPitchTrail_start(void) {
    VecXYZ pos;
    VecXYZ vel;
    VecXYZ accel;
    PerfectPitchNode* node;
    int count;
    int i;

    node = (PerfectPitchNode*)insertSceneTask(perfectPitchTrail_update, 1);
    node->frame = 0;
    node->actorIndex = g_Pitcher.rosterID;
    memcpy(&pos, &g_Pitcher.ballCurrentPosition, sizeof(VecXYZ));
    memcpy(&vel, &g_Pitcher.ballVelocity, sizeof(VecXYZ));
    memcpy(&accel, &g_Pitcher.pitchCurveAccelX, sizeof(VecXYZ));
    count = perfectPitchTrailParams[1];
    while (count-- != 0) {
        peachDaisyStarPitch_stepPhysics(&pos, &vel, &accel, FALSE);
    }
    node->pos.x = pos.x;
    node->pos.y = -pos.y;
    node->pos.z = pos.z;
    pos.x -= g_Pitcher.ballCurrentPosition.x;
    pos.y -= g_Pitcher.ballCurrentPosition.y;
    pos.z -= g_Pitcher.ballCurrentPosition.z;
    pos.y = -pos.y;
    PSVECNormalize((Vec*)&pos, (Vec*)&pos);
    vel.x = -1.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;
    PSVECCrossProduct((Vec*)&vel, (Vec*)&pos, (Vec*)&node->rot);
    node->rot.w = acos(PSVECDotProduct((Vec*)&vel, (Vec*)&pos)) / 2.0;
    if (PSVECMag((Vec*)&node->rot)) {
        PSVECNormalize((Vec*)&node->rot, (Vec*)&node->rot);
        PSVECScale((Vec*)&node->rot, sin(node->rot.w), (Vec*)&node->rot);
    }
    node->rot.w = cos(node->rot.w);
    node->stop = i = 0;
    for (; i < ARRAY_SIZE(perfectPitchTrailNodes); i++) {
        if (perfectPitchTrailNodes[i] == NULL) {
            perfectPitchTrailNodes[i] = node;
            node->slot = i;
            break;
        }
    }
}

// .text:0x000CAE00 size:0x19C mapped:0x80709E94
void perfectPitchTrail_update(void) {
    PerfectPitchNode* node = (PerfectPitchNode*)currentDrawingItem;
    CharacterModel* actor = hugeAnimStruct.objects[node->actorIndex];

    if (node->stop == FALSE && actor != NULL) {
        addDrawCallback(0, (void*)&perfectPitchTrailEntries.entries[node->slot][drawBufferIndex]);
        perfectPitchTrailEntries.entries[node->slot][drawBufferIndex].frame = node->frame;
        perfectPitchTrailEntries.entries[node->slot][drawBufferIndex].pos.x = node->pos.x;
        perfectPitchTrailEntries.entries[node->slot][drawBufferIndex].pos.y = node->pos.y;
        perfectPitchTrailEntries.entries[node->slot][drawBufferIndex].pos.z = node->pos.z;
        perfectPitchTrailEntries.entries[node->slot][drawBufferIndex].rot = node->rot;
        if (g_System.animationsFrozen == 0) {
            node->frame++;
        }
    } else {
        perfectPitchTrailNodes[node->slot] = NULL;
        removeCurrentDrawingItem();
    }
    if (node->frame >= g_SceneEffects.effects[2].ctl.track.duration) {
        perfectPitchTrailNodes[node->slot] = NULL;
        removeCurrentDrawingItem();
    }
}

// .text:0x000CABF0 size:0x210 mapped:0x80709C84
void perfectPitchTrail_draw(PerfectPitchTrail* trail) {
    Mtx mtx;
    void* handles[3];
    MorphTrackState* states[3];
    ActorObjectEntry* model;
    f32 scale;
    MorphTrackState** state;
    void** handle;
    s32 i;

    scale = perfectPitchTrailParams[0] / 100000.0f;
    model = &g_SceneEffects.actorList->entries[1];
    for (i = 0; i < 3; i++) {
        handles[i] = g_SceneEffects.effects[i + 2].file;
        states[i] = &g_SceneEffects.effects[i + 2].ctl;
    }

    PSMTXQuat(mtx, &trail->rot);
    PSMTXScaleApply(mtx, mtx, scale, scale, scale);
    PSMTXTransApply(mtx, mtx, trail->pos.x, trail->pos.y, trail->pos.z);
    PSMTXConcat(getDrawCamera(getCurrentDrawView())->view, mtx, mtx);

    state = &states[2];
    handle = &handles[2];
    i = 2;
    do {
        (*state)->time = 0.0f;
        (*state)->keyIndex = 0;
        (*state)->speed = trail->frame;
        advanceMorphTrack(*state);
        applyMorphTrack(model, *handle, *state, -1);
        state--;
        handle--;
    } while (i-- != 0);

    model->actor->blendScale = 1;
    ACTSetAnimation(model->actor, model->anim, NULL, model->seqNum, 0.0f, model->blendTime);
    setActorAnimFrame((u8*)model->actor, trail->frame);
    ACTSetSpeed(model->actor, 1.0f);
    applyActorControl(model);
    model->actor->drawFlags = 0xFF;
    drawActorObjectEntry(model, mtx);
}

// .text:0x000CABB4 size:0x3C
void perfectPitchTrail_stopAll(void) {
    if (perfectPitchTrailNodes[0] != NULL) {
        perfectPitchTrailNodes[0]->stop = TRUE;
    }
    if (perfectPitchTrailNodes[1] != NULL) {
        perfectPitchTrailNodes[1]->stop = TRUE;
    }
}
