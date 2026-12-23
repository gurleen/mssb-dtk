#define SQRT2_LINKAGE static
#include "game/animation/actor_transform.h"
#define REP_HEADER_DATA_FN getRepHeaderData_actorTransform
#include "header_rep_data.h"
#include "game/math/vectors.h"
#include "main/model/model.h"
#include "main/team_management/character_tables.h"
#include "game/stadium/stadium_framework.h"
#include "C3/actor.h"
#include "Dolphin/mtx.h"
#include "stl/mem.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/camera_projection.h"
#include "C3/actor/actorAnim.h"
#include "main/model/actor_object.h"
#include "HugeAnimStruct.h"
#include "game/animation/scene_fx.h"
#include "game/animation/anim_object.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "main/graphics/graphic.h"
#include "main/system/main.h"

// A drawing entry of the sActorFxCharHeightOffsets table, 0x20 bytes.
typedef struct _ActorTransformEntry {
    /*0x00*/ u32 _00;
    /*0x04*/ void (*draw)(struct _ActorTransformEntry* entry);
    /*0x08*/ VecXYZ pos;
    /*0x14*/ f32 scale;
    /*0x18*/ u32 frame;
    /*0x1C*/ u8 modelIndex;
    /*0x1D*/ u8 offsetIndex;
    /*0x1E*/ u8 slotA;
    /*0x1F*/ u8 slotB;
} ActorTransformEntry;

// DrawingSceneStruct view: +0x14.. is scratch owned by the transform draw functions.
typedef struct _ActorTransformNode {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ VecXYZ pos;
    /*0x20*/ f32 scale;
    /*0x24*/ u16 frame;
    /*0x26*/ s16 arg;
    /*0x28*/ u8 modelIndex;
    /*0x29*/ u8 slot;
    /*0x2A*/ u8 offsetIndex;
    /*0x2B*/ u8 slotA;
    /*0x2C*/ u8 slotB;
} ActorTransformNode;

// The actor's child list; each child carries a world matrix at +0xEC.
typedef struct _ActorTransformChild {
    /*0x00*/ u8 _00[0xEC];
    /*0xEC*/ MtxPtr worldMtx;
} ActorTransformChild;

typedef struct _ActorTransformActorList {
    /*0x00*/ u8 _00[6];
    /*0x06*/ u16 count;
    /*0x08*/ u8 _08[0x10];
    /*0x18*/ ActorTransformChild** children;
    /*0x1C*/ u8 _1C[0x98 - 0x1C];
    /*0x98*/ u8 drawFlags;
    /*0x99*/ u8 blendScale;
} ActorTransformActorList;

typedef struct _ActorTransformModel {
    /*0x00*/ ActorTransformActorList* root;
    /*0x04*/ void* animBank;
    /*0x08*/ u8 _08[0xE - 0x8];
    /*0x0E*/ u16 sequenceNum;
    /*0x10*/ u8 _10[0x60 - 0x10];
    /*0x60*/ f32 animTime;
} ActorTransformModel;

// Per-character vertical offset of the effect, in 1/100000 units.
static s32 sActorFxCharHeightOffsets[] = {
    -250000, -250000, -250000, -200000, -200000, -200000,
    -250000, -240000, -240000, -250000, -200000, -150000,
    -200000, -200000, -250000, -350000, -200000, -250000,
    -200000, -200000, -250000, -200000, -200000, -200000,
    -180000, -180000, -180000, -250000, -200000, -200000,
    -200000, -200000, -200000, -250000, -250000, -250000,
    -250000, -180000, -280000, -200000, -200000, -200000,
    -250000, -250000, -200000, -200000, -200000, -200000,
    -250000, -250000, -250000, -250000, -250000, -250000,
};
CHECK_ROWS(sActorFxCharHeightOffsets, NUM_CHOOSABLE_CHARACTERS);

// Indexes into actorFxParams that the anim event hooks read. Each value is in 1/100000 units.
typedef enum _ACTOR_FX_PARAM {
    ACTOR_FX_PARAM_ONE_SHOT_EVENT = 14, // the anim event value that starts a one-shot effect
    ACTOR_FX_PARAM_ONE_SHOT_SCALE = 15,
    ACTOR_FX_PARAM_LOOP_EVENT = 16,     // the anim event value that starts a looping effect
    ACTOR_FX_PARAM_LOOP_SCALE = 17,
} ACTOR_FX_PARAM;

static s32 actorFxParams[18] = {
    0, 50000, 0,
    0, 50000, 0,
    0, 50000, 0,
    0, 0, 0,
    0, 300000, 100000, 300000, 100000, 300000,
};

#define E_ { 0, actorFx_drawOneShot }
static ActorTransformEntry sActorFxDrawEntries[9][2] = {
    { E_, E_ }, { E_, E_ }, { E_, E_ }, { E_, E_ }, { E_, E_ },
    { E_, E_ }, { E_, E_ }, { E_, E_ }, { E_, E_ },
};
#undef E_

// Per-slot "already queued this frame" flags, cleared once per frame by actorFx_resetFrameFlags.
static E(u8, BOOL) sActorFxDrawnThisFrame[9] = { FALSE };
// Bits in sActorFxLoopFlags, one byte per actor slot.
typedef enum _ACTOR_FX_LOOP_FLAG {
    ACTOR_FX_LOOP_QUEUED = 0x01,          // a looping effect is queued or drawing for this slot
    ACTOR_FX_LOOP_EVENT_THIS_FRAME = 0x02, // the loop anim event fired this frame; actorFx_resetFrameFlags clears it
} ACTOR_FX_LOOP_FLAG;
static u8 sActorFxLoopFlags[10] = { 0 };
static u16 chemistryFxBodyPart = 9;
static u16 actorFxOneShotBodyPart = 9;
static u16 actorFxLoopBodyPart = 9;

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])


// .text:0x00169150 size:0x2C
void actorFx_queueFrameReset(void) {
    insertSceneTask(actorFx_resetFrameFlags, 0);
}

// .text:0x001690C0 size:0x90
void actorFx_resetFrameFlags(void) {
    int i;

    memset(sActorFxDrawnThisFrame, 0, sizeof(sActorFxDrawnThisFrame));
    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else {
        u8* flags = &sActorFxLoopFlags[8];
        i = 8;
        do {
            *flags &= 0xFD; // clears ACTOR_FX_LOOP_EVENT_THIS_FRAME
            flags--;
        } while (i-- != 0);
        removeCurrentDrawingItem();
    }
}

// .text:0x00168FA0 size:0x120 mapped:0x807A8034
void displayChem_antiChemGraphics(int fielder, BOOL anti) {
    ActorTransformNode* node;

    if (ANIM_OBJ(fielder) != NULL) {
        node = (ActorTransformNode*)insertSceneTask(actorFx_updateOneShot, (u16)(currentDrawingItem->priority + 1));
        node->slot = fielder;
        node->frame = 0;
        node->scale = actorFxParams[13] / 100000.0f;
        getCharacterPartPosition(fielder, chemistryFxBodyPart, &node->pos);
        if (anti) {
            node->offsetIndex = 1;
            node->modelIndex = 3;
            node->slotA = 6;
        } else {
            node->offsetIndex = 0;
            node->modelIndex = 2;
            node->slotA = 5;
        }
    }
}

// .text:0x00168DFC size:0x1A4 mapped:0x807A7E90
void actorFx_updateOneShot(void) {
    ActorTransformNode* node = (ActorTransformNode*)currentDrawingItem;
    ActorTransformEntry* entry;
    AnimObject* actor;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (sActorFxDrawnThisFrame[node->slot] != 0) {
        removeCurrentDrawingItem();
    } else {
        sActorFxDrawnThisFrame[node->slot] = TRUE;
        actor = ANIM_OBJ(node->slot);
        entry = &sActorFxDrawEntries[node->slot][drawBufferIndex];
        entry->draw = actorFx_drawOneShot;
        entry->frame = node->frame;
        entry->pos.x = node->pos.x;
        entry->pos.y = node->pos.y + sActorFxCharHeightOffsets[actor->charId] / 100000.0f;
        entry->pos.z = node->pos.z;
        entry->scale = node->scale;
        entry->modelIndex = node->modelIndex;
        entry->slotA = node->slotA;
        entry->offsetIndex = node->offsetIndex;
        if (g_System.animationsFrozen == 0) {
            node->frame++;
        }
        addDrawCallback(0, (void*)entry);
        if (node->frame >= g_SceneEffects.effects[node->slotA].ctl.track.duration) {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x00168CD8 size:0x124 mapped:0x807A7D6C
void actorFx_onAnimEventOneShot(AnimObject* actor, s32 anim, s32 surface, f32 value) {
    ActorTransformNode* node;
    int objIndex = actor->objIndex;

    if (IS_ANIMATION_FRAME(value, actorFxParams[ACTOR_FX_PARAM_ONE_SHOT_EVENT] / 100000.0f) && actor != NULL) {
        node = (ActorTransformNode*)insertSceneTask(actorFx_updateOneShot, (u16)(currentDrawingItem->priority + 1));
        node->slot = objIndex;
        node->frame = 0;
        node->scale = actorFxParams[ACTOR_FX_PARAM_ONE_SHOT_SCALE] / 100000.0f;
        getCharacterPartPosition(objIndex, actorFxOneShotBodyPart, &node->pos);
        node->offsetIndex = 2;
        node->modelIndex = 4;
        node->slotA = 7;
    }
}

// .text:0x00168A6C size:0x26C mapped:0x807A7B00
void actorFx_drawOneShot(ActorTransformEntry* entry) {
    void* handle;
    MorphTrackState* slot;
    ActorTransformModel* model;
    MtxPtr view;
    Mtx mtx;
    Mtx rot;

    model = (ActorTransformModel*)&g_SceneEffects.actorList->entries[entry->modelIndex];
    slot = &g_SceneEffects.effects[entry->slotA].ctl;
    handle = g_SceneEffects.effects[entry->slotA].file;
    view = getDrawCamera(getCurrentDrawView())->view;
    PSMTXTrans(mtx,
               actorFxParams[entry->offsetIndex * 3 + 1] / 100000.0f,
               actorFxParams[entry->offsetIndex * 3 + 2] / 100000.0f,
               actorFxParams[entry->offsetIndex * 3 + 3] / 100000.0f);
    PSMTXInverse(view, rot);
    rot[2][3] = 0.0f;
    rot[1][3] = 0.0f;
    rot[0][3] = 0.0f;
    PSMTXConcat(rot, mtx, mtx);
    PSMTXScaleApply(mtx, mtx, entry->scale, entry->scale, entry->scale);
    PSMTXRotRad(rot, 'Y', 3.1415927f);
    PSMTXConcat(rot, mtx, mtx);
    PSMTXTransApply(mtx, mtx, entry->pos.x, entry->pos.y, entry->pos.z);
    PSMTXConcat(view, mtx, mtx);
    slot->time = 0.0f;
    slot->keyIndex = 0;
    slot->speed = entry->frame;
    advanceMorphTrack(slot);
    applyMorphTrack(model, handle, slot, -1);
    model->root->blendScale = 1;
    ACTSetAnimation((Actor*)model->root, model->animBank, NULL, model->sequenceNum, 0.0f, model->animTime);
    setActorAnimFrame(model->root, entry->frame);
    ACTSetSpeed((Actor*)model->root, 1.0f);
    applyActorControl((ActorObjectEntry*)model);
    model->root->drawFlags = 0xFF;
    drawActorObjectEntry(model, mtx);
}

// .text:0x0016892C size:0x140 mapped:0x807A79C0
void actorFx_onAnimEventLoop(AnimObject* actor, s32 arg, s32 surface, f32 value) {
    ActorTransformNode* node;
    int objIndex = actor->objIndex;

    if (IS_ANIMATION_FRAME(value, actorFxParams[ACTOR_FX_PARAM_LOOP_EVENT] / 100000.0f)) {
        if ((sActorFxLoopFlags[objIndex] & ACTOR_FX_LOOP_QUEUED) == 0) {
            sActorFxLoopFlags[objIndex] |= ACTOR_FX_LOOP_QUEUED;
            if (actor != NULL) {
                node = (ActorTransformNode*)insertSceneTask(actorFx_updateLoop, (u16)(currentDrawingItem->priority + 1));
                node->slot = objIndex;
                node->frame = 0;
                node->scale = actorFxParams[ACTOR_FX_PARAM_LOOP_SCALE] / 100000.0f;
                node->arg = arg;
                node->offsetIndex = 3;
                node->modelIndex = 5;
                node->slotA = 8;
                node->slotB = 9;
            }
        }
    }
    sActorFxLoopFlags[objIndex] |= ACTOR_FX_LOOP_EVENT_THIS_FRAME;
}

// .text:0x00168704 size:0x228 mapped:0x807A7798
void actorFx_updateLoop(void) {
    ActorTransformNode* node = (ActorTransformNode*)currentDrawingItem;
    ActorTransformEntry* entry;
    AnimObject* actor;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (sActorFxDrawnThisFrame[node->slot] != 0) {
        if (g_System.animationsFrozen != 0) {
            sActorFxLoopFlags[node->slot] &= ~ACTOR_FX_LOOP_QUEUED;
        }
        removeCurrentDrawingItem();
    } else if ((sActorFxLoopFlags[node->slot] & ACTOR_FX_LOOP_EVENT_THIS_FRAME) == 0) {
        sActorFxLoopFlags[node->slot] &= ~ACTOR_FX_LOOP_QUEUED;
        removeCurrentDrawingItem();
    } else {
        sActorFxDrawnThisFrame[node->slot] = TRUE;
        actor = ANIM_OBJ(node->slot);
        entry = &sActorFxDrawEntries[node->slot][drawBufferIndex];
        entry->draw = actorFx_drawLoop;
        entry->frame = node->frame;
        getCharacterPartPosition(node->slot, actorFxLoopBodyPart, &entry->pos);
        entry->pos.y += sActorFxCharHeightOffsets[actor->charId] / 100000.0f;
        entry->scale = actorFxParams[13] / 100000.0f;
        entry->modelIndex = node->modelIndex;
        entry->slotA = node->slotA;
        entry->slotB = node->slotB;
        entry->offsetIndex = node->offsetIndex;
        if (g_System.animationsFrozen == 0) {
            node->frame++;
        }
        addDrawCallback(0, (void*)entry);
        node->frame = node->frame % 60;
    }
}

// .text:0x00168414 size:0x2F0 mapped:0x807A74A8
void actorFx_drawLoop(ActorTransformEntry* entry) {
    ActorTransformChild* child;
    void* handles[2];
    MorphTrackState* slots[2];
    Mtx mtx;
    Mtx inv;
    ActorTransformModel* model;
    MtxPtr view;
    int i;

    model = (ActorTransformModel*)&g_SceneEffects.actorList->entries[entry->modelIndex];
    slots[0] = &g_SceneEffects.effects[entry->slotA].ctl;
    slots[1] = &g_SceneEffects.effects[entry->slotB].ctl;
    handles[0] = g_SceneEffects.effects[entry->slotA].file;
    handles[1] = g_SceneEffects.effects[entry->slotB].file;

    view = getDrawCamera(getCurrentDrawView())->view;
    PSMTXTrans(mtx,
               actorFxParams[entry->offsetIndex * 3 + 1] / 100000.0f,
               actorFxParams[entry->offsetIndex * 3 + 2] / 100000.0f,
               actorFxParams[entry->offsetIndex * 3 + 3] / 100000.0f);
    PSMTXScaleApply(mtx, mtx, entry->scale, entry->scale, entry->scale);
    PSMTXTransApply(mtx, mtx, entry->pos.x, entry->pos.y, entry->pos.z);
    PSMTXConcat(view, mtx, mtx);

    for (i = 0; i < 2; i++) {
        slots[i]->time = 0.0f;
        slots[i]->keyIndex = 0;
        slots[i]->speed = entry->frame;
        advanceMorphTrack(slots[i]);
        applyMorphTrack(model, handles[i], slots[i], -1);
    }

    model->root->blendScale = 1;
    ACTSetAnimation((Actor*)model->root, model->animBank, NULL, model->sequenceNum, 0.0f, model->animTime);
    setActorAnimFrame(model->root, entry->frame + 15);
    ACTSetSpeed((Actor*)model->root, 1.0f);
    applyActorControl((ActorObjectEntry*)model);

    for (i = 0; i < model->root->count; i++) {
        switch (i) {
        case 1:
        case 2:
        case 3:
        case 4:
            child = model->root->children[i];
            PSMTXConcat(view, child->worldMtx, inv);
            PSMTXInverse(inv, inv);
            inv[2][3] = 0.0f;
            inv[1][3] = 0.0f;
            inv[0][3] = 0.0f;
            PSMTXConcat(child->worldMtx, inv, child->worldMtx);
            break;
        }
    }

    model->root->drawFlags = 0xFF;
    drawActorObjectEntry(model, mtx);
}
