#define REP_HEADER_DATA_FN getRepHeaderData_starEffectGlow
#include "game/batting/star_effect_glow.h"
#include "game/batting/star_effect_stage.h"
#include "header_rep_data.h"
#include "game/replay/replay_inputs.h"
#include "game/animation/scene_fx.h"
#include "main/graphics/camera_projection.h"
#include "main/system/sub.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "Dolphin/GX/GXFifo.h"
#include "main/ui/ui_records.h"
#include "main/effects/particle_effects.h"
#include "main/graphics/graphic.h"
#include "main/system/main.h"

// An additive-blended glow quad drawn at the captain star-effect position
// (g_SceneEffects.starEffectPos, which scene_effects' captainStarEffect_start and
// captainStarEffect_update set for both star swings and star pitches). It is smaller
// before contact and larger once the ball is hit or a live-ball scene runs.
// Nothing in the REL calls starEffectGlow_queue, so this looks like leftover
// code; which captain's effect it belonged to is not known (it links between
// star_swing_peach_daisy.c and stat_book.c). Names are inferred.

typedef struct StarGlowEntry StarGlowEntry;

struct StarGlowEntry {
    u32 _00;
    void (*draw)(StarGlowEntry* entry);
    Mtx transform;
    u8 projection[0x1C];
    Vec corners[4];
    u8* counter;
};

typedef struct {
    s32 size;
    u32 alpha;
} StarGlowSize;


void starEffectGlow_draw(StarGlowEntry* entry);


// This unit's .data (0x271A8-0x273DC, symbols lbl_3_data_271A8/273CC/273D4).
// MWCC pools file-static data and addresses each object as base+offset from a
// single register, which is what the code expects; extern declarations do not
// reproduce that, so these stay statics defined in this order.
static u8 sActiveCount[4] = {0};
static StarGlowEntry sEntries[2][2] = {
    {{0, starEffectGlow_draw}, {0, starEffectGlow_draw}},
    {{0, starEffectGlow_draw}, {0, starEffectGlow_draw}},
};
// Half-size of the quad (x 100000) and its alpha: before contact, then once hit.
static StarGlowSize sSizeBeforeHit = {100000, 0x80};
static StarGlowSize sSizeAfterHit = {190000, 0x80};

// .text:0x0015C3F8 size:0x1FC mapped:0x8079B48C
void starEffectGlow_queue(void) {
    Mtx matrix;
    StarGlowEntry* entry;
    f32 scale;
    int effectIndex;
    int i;
    u8 slot = drawBufferIndex;
    u8* activeCount = &sActiveCount[slot];
    u8 count = (*activeCount)++;

    entry = &sEntries[count][slot];
    entry->counter = activeCount;
    getProjectionVector(getDrawCamera(0)->proj, (f32*)entry->projection, GX_PERSPECTIVE);
    PSMTXTrans(entry->transform, g_SceneEffects.starEffectPos.x,
               g_SceneEffects.starEffectPos.y,
               g_SceneEffects.starEffectPos.z);
    PSMTXConcat(getDrawCamera(0)->view, entry->transform, entry->transform);

    if (g_GameLogic.framesInLiveBallScene >= 0) {
        effectIndex = STAR_EFFECT_STAGE_LIVE_BALL;
    } else {
        effectIndex = g_Ball.framesSinceHit > 0;
    }
    if (effectIndex == STAR_EFFECT_STAGE_LIVE_BALL) {
        scale = (f32)sSizeAfterHit.size / STAR_FIXED_POINT_SCALE / 2.0f;
    } else {
        scale = (f32)sSizeBeforeHit.size / STAR_FIXED_POINT_SCALE / 2.0f;
    }
    getParticleRotationMtx(matrix);
    entry->corners[3].x = -scale;
    entry->corners[1].y = -scale;
    entry->corners[0].y = -scale;
    entry->corners[0].x = -scale;
    entry->corners[1].x = scale;
    entry->corners[3].y = scale;
    entry->corners[2].y = scale;
    entry->corners[2].x = scale;
    entry->corners[3].z = 0.0f;
    entry->corners[2].z = 0.0f;
    entry->corners[1].z = 0.0f;
    entry->corners[0].z = 0.0f;
    for (i = 0; i < 4; i++) {
        PSMTXMultVec(matrix, &entry->corners[i], &entry->corners[i]);
    }
    addDrawCallback(11, (void*)entry);
}

// .text:0x0015C230 size:0x1C8 mapped:0x8079B304
void starEffectGlow_draw(StarGlowEntry* entry) {
    int effectIndex;
    u32 color;

    gOz_GXSetTexture(GX_MODULATE, 0, FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXSetZMode(TRUE, GX_LEQUAL, FALSE);
    SetDisplayStateTexture((TextureBody*)&((TextureHeader*)g_SceneEffects.texture)->records[23], 0, 0);
    GXSetProjectionv((f32*)entry->projection);
    GXLoadPosMtxImm(entry->transform, 0);
    GXSetCurrentMtx(0);
    GXSetCullMode(GX_CULL_NONE);

    if (g_GameLogic.framesInLiveBallScene >= 0) {
        effectIndex = STAR_EFFECT_STAGE_LIVE_BALL;
    } else {
        effectIndex = g_Ball.framesSinceHit > 0;
    }
    if (effectIndex == STAR_EFFECT_STAGE_LIVE_BALL) {
        color = sSizeAfterHit.alpha | 0xFFFFFF00;
    } else {
        color = sSizeBeforeHit.alpha | 0xFFFFFF00;
    }

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(entry->corners[0].x, entry->corners[0].y, entry->corners[0].z);
    GXColor1u32(color);
    GXTexCoord2s16(0, 0);
    GXPosition3f32(entry->corners[1].x, entry->corners[1].y, entry->corners[1].z);
    GXColor1u32(color);
    GXTexCoord2s16(1, 0);
    GXPosition3f32(entry->corners[2].x, entry->corners[2].y, entry->corners[2].z);
    GXColor1u32(color);
    GXTexCoord2s16(1, 1);
    GXPosition3f32(entry->corners[3].x, entry->corners[3].y, entry->corners[3].z);
    GXColor1u32(color);
    GXTexCoord2s16(0, 1);
    (*entry->counter)--;
}
