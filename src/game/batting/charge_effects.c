#include "game/batting/charge_effects.h"
#include "main/system/system_state.h"
#include "main/model/actor_object.h"

/* charge_effects.c never calls dolsqrtf2(), so keep it internal. With the
 * header's default `extern` linkage MWCC materialises the unused out-of-line
 * copy's _half/_three local statics in this TU's .rodata, pushing every
 * constant-pool entry past the offsets the linked module actually has. */
#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_chargeEffects
#include "header_rep_data.h"
#include "game/math/vectors.h"
#include "game/animation/scene_fx.h"
#include "game/stadium/stadium_framework.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "stl/math.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/camera_projection.h"
#include "C3/actor/actorAnim.h"
#include "HugeAnimStruct.h"
#include "game/animation/anim_object.h"
#include "main/effects/particle_effects.h"
#include "main/graphics/graphic.h"
#include "main/model/model.h"
#include "main/system/main.h"

typedef void (*ChargeTevCallback)(void* model, GXTevStageID* stage, GXTexCoordID* coord, GXTexMapID* map, s8* nStages, s8* nCoords);

typedef struct _ChargeSlot {
    /*0x00*/ s16 actorIndex; // -1 = free
    /*0x02*/ s16 burstTimer;
    /*0x04*/ VecXYZ pos;
    /*0x10*/ VecXYZ origin;
    /*0x1C*/ f32 phase;
} ChargeSlot;

// Particles that are drawn in towards the character while the charge builds. Pairs are {min, max};
// sizes and pulls are multiplied by 100000.
typedef struct _ChargeBurstParams {
    /*0x00*/ u32 texture;
    /*0x04*/ s32 texIndex;
    /*0x08*/ s32 count;
    /*0x0C*/ s32 size;
    /*0x10*/ s32 life[2];
    /*0x18*/ s32 startDelay[2];
    /*0x20*/ s32 pull[2];     // distance left after one frame, as a fraction
    /*0x28*/ s32 pullStep[2]; // added to pull every frame
    /*0x30*/ s32 alpha;
    /*0x34*/ s32 fadeInFrames;
    /*0x38*/ s32 fadeOutFrames;
    /*0x3C*/ s32 color;
} ChargeBurstParams;

typedef struct _ChargeGlowEntry {
    /*0x00*/ u32 _00;
    /*0x04*/ void (*draw)(struct _ChargeGlowEntry* entry);
    /*0x08*/ VecXYZ pos;
    /*0x14*/ u32 frame;
} ChargeGlowEntry;

// DrawingSceneStruct views: +0x14.. is scratch owned by the node's func.
typedef struct _ChargeGlowNode {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u32 frame;
    /*0x18*/ int slot;
    /*0x1C*/ int actorIndex;
    /*0x20*/ E(u8, BOOL) stop;
} ChargeGlowNode;

typedef struct _ChargeFadeNode {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u8 actorIndex;
    /*0x15*/ u8 alpha;
    /*0x16*/ u8 timer;
} ChargeFadeNode;

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

// Two charge slots, one for the batter and one for the pitcher. Each slot's data starts one stride
// after the other in the glow texture. A slot writes bytes 0-15 and 0x20-0x2F from its start.
#define CHARGE_SLOT_COUNT 2
#define CHARGE_TEX_SLOT_STRIDE 16
// Burst and pull values are fixed point, scaled by 100000.
#define CHARGE_FIXED_POINT_SCALE 100000.0f
// Frames the glow takes to fade out after the batter lets go.
#define CHARGE_FADE_FRAMES 10


void chargeTex_addTevStage(void* model, GXTevStageID* stage, GXTexCoordID* coord, GXTexMapID* map, s8* nStages, s8* nCoords, Mtx camera);

static u8 chargeAlpha[CHARGE_SLOT_COUNT] = {0x50, 0x50};
static f32 chargeWaveFreq[3] = {18.849556f, 18.849556f, 37.699112f};
static u8 chargeColor[CHARGE_SLOT_COUNT][3] = {{0xFF, 0xF7, 0x88}, {0xFF, 0xF7, 0x88}};
static ChargeSlot chargeSlots[CHARGE_SLOT_COUNT] = {{-1}, {-1}};
static s32 chargeBurstSettings[3] = {250000, 150000, 4};
static ChargeBurstParams chargeBurstParams = {
    0, 3, 30, 8000, {10, 20}, {1, 15}, {99000, 99800}, {-500, -899}, 255, 20, 10, -1
};
// Indexed by character id.
static s32 chargeCharacterParams[][2] = {
    {129999, 250000}, {129999, 250000}, {150000, 270000}, {80000, 250000},
    {150000, 250000}, {150000, 250000}, {129999, 250000}, {60000, 250000},
    {60000, 250000}, {150000, 280000}, {150000, 259999}, {150000, 259999},
    {100000, 250000}, {50000, 250000}, {150000, 250000}, {60000, 250000},
    {60000, 250000}, {120000, 250000}, {70000, 250000}, {100000, 250000},
    {129999, 250000}, {150000, 259999}, {150000, 259999}, {150000, 259999},
    {100000, 250000}, {100000, 250000}, {100000, 250000}, {150000, 250000},
    {60000, 250000}, {60000, 250000}, {60000, 250000}, {60000, 250000},
    {60000, 250000}, {100000, 250000}, {100000, 250000}, {100000, 250000},
    {100000, 250000}, {150000, 250000}, {129999, 290000}, {80000, 250000},
    {60000, 250000}, {60000, 250000}, {100000, 250000}, {129999, 250000},
    {60000, 250000}, {60000, 250000}, {60000, 250000}, {60000, 250000},
    {100000, 250000}, {100000, 250000}, {100000, 250000}, {100000, 250000},
    {150000, 250000}, {150000, 250000},
};
CHECK_ROWS(chargeCharacterParams, NUM_CHOOSABLE_CHARACTERS);
static f32 chargeThreshold = 95.0f;
static ChargeGlowNode* chargeDrawItems[CHARGE_SLOT_COUNT] = {NULL, NULL};
static ChargeGlowEntry chargeGlowEntries[2][2] = {
    {{0, chargeGlow_drawCallback}, {0, chargeGlow_drawCallback}},
    {{0, chargeGlow_drawCallback}, {0, chargeGlow_drawCallback}},
};

static u8 chargeTexData[0x40] ATTRIBUTE_ALIGN(32);
static GXTexObj chargeTexObj;

#if VERSION >= VERSION_JP
static inline int findChargeSlot(int actorIndex) {
    int i = 1;
    do {
        if (actorIndex == chargeSlots[i].actorIndex) {
            break;
        }
    } while (i-- != 0);
    return i;
}
#else // the demos take the second slot whenever the first isn't the actor's
#define findChargeSlot(actorIndex_) (chargeSlots[0].actorIndex != (actorIndex_))
#endif

static inline void chargeTex_writeRow(u8* tex, int row, u8 r, u8 g, u8 b, u8 a) {
    tex[row] = a;
    tex[row + 1] = r;
    *(u16*)&tex[row + 2] = *(u16*)&tex[row];
    *(u32*)&tex[row + 4] = *(u32*)&tex[row];
    memcpy(&tex[row + 8], &tex[row], 8);
    {
        int j = row + 0x20;
        tex[j] = g;
        tex[j + 1] = b;
        *(u16*)&tex[row + 0x22] = *(u16*)&tex[j];
        *(u32*)&tex[row + 0x24] = *(u32*)&tex[j];
        memcpy(&tex[row + 0x28], &tex[j], 8);
    }
    DCStoreRange(tex, sizeof(chargeTexData));
}

enum {
    CHARGE_EFFECT_SLOT_0 = 0x18,
    CHARGE_EFFECT_SLOT_1 = 0x17
};

static inline int getChargeEffectId(int slot) {
    return slot != 0 ? CHARGE_EFFECT_SLOT_1 : CHARGE_EFFECT_SLOT_0;
}

#if VERSION >= VERSION_JP
// .text:0x000C1930 size:0x34
int chargeEffect_getSlot(int actorIndex) {
    return findChargeSlot(actorIndex);
}
#endif

// .text:0x000C1770 size:0x1C0 mapped:0x80700804
void chargeEffect_start(int actorIndex) {
    AnimObject* actor = ANIM_OBJ(actorIndex);
    int slot;

    if (actor == NULL) {
        return;
    }
#if VERSION >= VERSION_JP // the demos take the second slot if the first is in use, even if both are
    slot = findChargeSlot(-1);
    if (slot < 0) {
        return;
    }
#else
    slot = chargeSlots[0].actorIndex >= 0;
#endif

    chargeSlots[slot].actorIndex = actorIndex;
    chargeBurstParams.texture = g_SceneEffects.texture;
    chargeSlots[slot].origin.x = actor->pos.x;
    chargeSlots[slot].origin.z = actor->pos.z;
    chargeSlots[slot].origin.y = -(chargeCharacterParams[actor->charId][0] / CHARGE_FIXED_POINT_SCALE);
    memcpy(&chargeSlots[slot].pos, &chargeSlots[slot].origin, sizeof(VecXYZ));
    chargeSlots[slot].burstTimer = 0;
    setParticleGroupAlpha(getChargeEffectId(slot), 0.0f);
    chargeTex_init();
    g_SceneEffects.chargeGlowActive[slot] = FALSE;
}

// .text:0x000C1344 size:0x42C mapped:0x807003D8
void applyChargeAnimationEffect(int actorIndex, f32 charge, f32 release, BOOL fullyCharged) {
    AnimObject* actor;
    int slot;
    int row;
    u8 alpha;

    if (g_System.animationsFrozen != 0) {
        return;
    }
    actor = ANIM_OBJ(actorIndex);
    if (actor == NULL) {
        return;
    }
    slot = findChargeSlot(actorIndex);
#if VERSION >= VERSION_JP // the demos always get a slot, and check if it is in use
    if (slot < 0) {
        return;
    }
#else
    if (chargeSlots[slot].actorIndex < 0) {
        return;
    }
#endif

    getCharacterPartPosition(actorIndex, 4, &chargeSlots[slot].pos);
    if (charge > 0.0f && charge < chargeThreshold) {
        if (chargeSlots[slot].burstTimer-- == 0) {
            chargeSlots[slot].burstTimer = chargeBurstParams.startDelay[1];
            spawnChargeParticles(chargeBurstSettings[0] / CHARGE_FIXED_POINT_SCALE, (Vec*)&chargeSlots[slot].origin,
                                 (Vec*)&chargeSlots[slot].pos, (ChargeParticleParams*)&chargeBurstParams, getChargeEffectId(slot));
            actor->tevCallback = (void*)chargeTex_addTevStage;
        }
    }
    sin(charge * chargeWaveFreq[slot] / 100.0f);
    if (charge < 100.0f) {
        alpha = chargeAlpha[slot] * (0.5 * sin(charge * chargeWaveFreq[slot] / 100.0f) + 0.5);
        row = slot * CHARGE_TEX_SLOT_STRIDE;
        chargeTex_writeRow(chargeTexData, row, chargeColor[slot][0], chargeColor[slot][1], chargeColor[slot][2], alpha);
        chargeSlots[slot].phase = charge;
    } else {
        alpha = chargeAlpha[slot] * (0.5 * sin(release * chargeWaveFreq[slot] / 100.0f) + 0.5);
        row = slot * CHARGE_TEX_SLOT_STRIDE;
        chargeTex_writeRow(chargeTexData, row, chargeColor[slot][0], chargeColor[slot][1], chargeColor[slot][2], alpha);
        chargeSlots[slot].phase = release;
    }
    if (fullyCharged && g_SceneEffects.chargeGlowActive[slot] == FALSE) {
        g_SceneEffects.chargeGlowActive[slot] = TRUE;
        chargeGlow_start(slot);
    }
}

// .text:0x000C11CC size:0x178 mapped:0x80700260
void chargeEffect_end(int actorIndex, BOOL immediate) {
    int slot = findChargeSlot(actorIndex);
    AnimObject* actor;
    ChargeFadeNode* node;

#if VERSION >= VERSION_JP // in the demos the search always gives a slot
    if (slot < 0) {
        return;
    }
#endif
    if (immediate) {
        actor = ANIM_OBJ(actorIndex);
        if (actor != NULL) {
            actor->tevCallback = NULL;
        }
        chargeSlots[slot].actorIndex = -1;
        setParticleGroupAlpha(getChargeEffectId(slot), 0.0f);
    } else {
        node = (ChargeFadeNode*)insertSceneTask(chargeEffect_updateFade, currentDrawingItem->priority);
        node->actorIndex = actorIndex;
        node->alpha = chargeAlpha[slot] * (0.5 * sin(chargeWaveFreq[slot] * chargeSlots[slot].phase / 100.0f) + 0.5);
        node->timer = CHARGE_FADE_FRAMES;
    }
}

// .text:0x000C1004 size:0x1C8 mapped:0x80700098
void chargeEffect_updateFade(void) {
    int row;
    ChargeFadeNode* node = (ChargeFadeNode*)currentDrawingItem;
    AnimObject* actor = ANIM_OBJ(node->actorIndex);
    int slot = findChargeSlot(node->actorIndex);

#if VERSION >= VERSION_JP // in the demos the search always gives a slot
    if (slot < 0) {
        return;
    }
#endif
    if (--node->timer == 0) {
        if (actor != NULL) {
            actor->tevCallback = NULL;
        }
        chargeSlots[slot].actorIndex = -1;
        removeCurrentDrawingItem();
    }
    row = slot * CHARGE_TEX_SLOT_STRIDE;
    chargeTex_writeRow(chargeTexData, row, chargeColor[slot][0], chargeColor[slot][1], chargeColor[slot][2],
                       node->alpha * node->timer / CHARGE_FADE_FRAMES);
    setParticleGroupAlpha(getChargeEffectId(slot), node->timer / (f32)CHARGE_FADE_FRAMES);
}

// .text:0x000C0F8C size:0x78 mapped:0x80700020
void chargeTex_init(void) {
    GXInitTexObj(&chargeTexObj, chargeTexData, 4, 4, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&chargeTexObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

// .text:0x000C0DD8 size:0x1B4 mapped:0x806FFE6C
void chargeTex_addTevStage(void* model, GXTevStageID* stage, GXTexCoordID* coord, GXTexMapID* map, s8* nStages, s8* nCoords, Mtx camera) {
    Mtx texMtx;
    int slot = findChargeSlot(((CharacterModel*)getDrawingActorObject(model))->objIndex);

#if VERSION >= VERSION_JP // in the demos the search always gives a slot
    if (slot >= 0)
#endif
    {
        GXLoadTexObj(&chargeTexObj, *map);
        memset(texMtx, 0, sizeof(Mtx));
        texMtx[0][3] = 0.0f;
        texMtx[1][3] = slot;
        GXLoadTexMtxImm(texMtx, GX_TEXMTX0 + *map * 3, GX_MTX2x4);
        GXSetTexCoordGen2(*coord, GX_TG_MTX2X4, GX_TG_TEX0, GX_TEXMTX0 + *map * 3, GX_FALSE, GX_PTIDENTITY);
        GXSetTevOrder(*stage, *coord, *map, GX_COLOR0A0);
        GXSetTevColorIn(*stage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_TEXA, GX_CC_CPREV);
        GXSetTevColorOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(*stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        (*stage)++;
        (*map)++;
        (*nCoords)++;
        (*nStages)++;
    }
}

// Writes one colour into the 4x4 RGBA8 glow texture: the AR half lives at
// +0x00 and the GB half at +0x20 of the tile.
// .text:0x000C0D10 size:0xC8 mapped:0x806FFDA4
void chargeTex_setRowColor(int row, u8 r, u8 g, u8 b, u8 a) {
    row *= CHARGE_TEX_SLOT_STRIDE;
    chargeTex_writeRow(chargeTexData, row, r, g, b, a);
}

// .text:0x000C0CE8 size:0x28 mapped:0x806FFD7C
void queueStarHitEffect(int captain, f32 x, f32 y, f32 z) {
    g_SceneEffects.starSwingEffectPos.x = x;
    g_SceneEffects.starSwingEffectPos.y = y;
    g_SceneEffects.starSwingEffectPos.z = z;
    g_SceneEffects.starEffectCaptain = captain;
    g_SceneEffects.flags |= 0x100;
}

// .text:0x000C0C4C size:0x9C mapped:0x806FFCE0
void chargeGlow_start(int slot) {
    ChargeGlowNode* node = (ChargeGlowNode*)insertSceneTask(chargeGlow_update, 1);

    node->frame = 0;
    node->actorIndex = chargeSlots[slot].actorIndex;
    node->stop = FALSE;
    for (slot = 0; slot < CHARGE_SLOT_COUNT; slot++) {
        if (chargeDrawItems[slot] == NULL) {
            chargeDrawItems[slot] = node;
            node->slot = slot;
            return;
        }
    }
}

// .text:0x000C0AD8 size:0x174 mapped:0x806FFB6C
void chargeGlow_update(void) {
    ChargeGlowNode* node = (ChargeGlowNode*)currentDrawingItem;
    AnimObject* actor = ANIM_OBJ(node->actorIndex);

    if (node->stop == FALSE && actor != NULL) {
        addDrawCallback(0, (void*)&chargeGlowEntries[node->slot][drawBufferIndex]);
        chargeGlowEntries[node->slot][drawBufferIndex].frame = node->frame;
        chargeGlowEntries[node->slot][drawBufferIndex].pos.x = actor->pos.x;
        chargeGlowEntries[node->slot][drawBufferIndex].pos.y = actor->pos.y;
        chargeGlowEntries[node->slot][drawBufferIndex].pos.z = actor->pos.z;
        if (g_System.animationsFrozen == 0) {
            node->frame++;
        }
    } else {
        chargeDrawItems[node->slot] = NULL;
        removeCurrentDrawingItem();
    }
    if (node->frame >= g_SceneEffects.effects[0].ctl.track.duration) {
        chargeDrawItems[node->slot] = NULL;
        removeCurrentDrawingItem();
    }
}

// .text:0x000C095C size:0x17C mapped:0x806FF9F0
void chargeGlow_drawCallback(ChargeGlowEntry* entry) {
    Mtx mtx;
    void* handles[2];
    MorphTrackState* states[2];
    ActorObjectEntry* model = &g_SceneEffects.actorList->entries[0];
    s32 i;

    handles[0] = g_SceneEffects.effects[0].file;
    states[0] = &g_SceneEffects.effects[0].ctl;
    handles[1] = g_SceneEffects.effects[1].file;
    states[1] = &g_SceneEffects.effects[1].ctl;

    PSMTXTrans(mtx, entry->pos.x, entry->pos.y, entry->pos.z);
    PSMTXConcat(getDrawCamera(getCurrentDrawView())->view, mtx, mtx);
    i = 1;
    do {
        states[i]->time = 0.0f;
        states[i]->keyIndex = 0;
        states[i]->speed = entry->frame;
        advanceMorphTrack(states[i]);
        applyMorphTrack(model, handles[i], states[i], -1);
    } while (i-- != 0);
    model->actor->blendScale = 1;
    setActorAnimFrame(model->actor, entry->frame);
    ACTSetSpeed(model->actor, 1.0f);
    applyActorControl(model);
    model->actor->drawFlags = 0xFF;
    drawActorObjectEntry(model, mtx);
}

// .text:0x000C0854 size:0x108 mapped:0x806FF8E8
void chargeEffect_stopAll(void) {
#if VERSION >= VERSION_JP
    int i;
    for (i = 0; i < CHARGE_SLOT_COUNT; i++) {
        if (chargeDrawItems[i] != NULL) {
            chargeDrawItems[i]->stop = TRUE;
        }
        if (chargeSlots[i].actorIndex >= 0) {
            chargeEffect_end(chargeSlots[i].actorIndex, TRUE);
        }
    }
#else // the demos stop the glows but leave the slots in use
    if (chargeDrawItems[0] != NULL) {
        chargeDrawItems[0]->stop = TRUE;
    }
    if (chargeDrawItems[1] != NULL) {
        chargeDrawItems[1]->stop = TRUE;
    }
#endif
}
