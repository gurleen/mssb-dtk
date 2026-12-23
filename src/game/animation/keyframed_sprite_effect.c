#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_keyframedSpriteEffect
#include "game/animation/keyframed_sprite_effect.h"
#include "game/animation/scene_effects.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "header_rep_data.h"
#include "game/animation/scene_fx.h"
#include "main/effects/particle_effects.h"

// A 16-frame keyframed sprite effect drawn through scene_effects' sprite-
// animation player (spriteAnim_draw) with a custom node evaluator (scale X/Y,
// translate X, rotate Y/Z, alpha), using the shared effects texture container
// and an additive-style blend (SRCALPHA/DSTALPHA). Nothing in the REL calls
// keyframedSpriteEffect_draw or _stop, and nothing writes its state's index or
// origin, so it looks like leftover code. Its object table also claims 0x11/
// 0x12 nodes while only one node is defined. What it showed is unknown; the
// names are inferred.

typedef struct _HudKey SpriteFxKey;
typedef struct _HudNode {
    f32 x, y, w, h;
    u16 texture, subTexture;
    SpriteFxKey* ch[8];
    u8 count[8];
    u8 index[8];
} SpriteFxNode;

typedef struct SpriteFxObj {
    SpriteFxNode* nodes;
    void** textures;
    s32 count;
    u8 _0C[4];
    f32 frame;
    f32 time;
} SpriteFxObj;

typedef struct SpriteFxState {
    u8 index;
    u8 _01[3];
    Vec origin;
    f32 time;
} SpriteFxState;

// Animation keys for the node channels below (0xC bytes each).
static u32 spriteFxKeys[0x228 / 4] = {
    0x3F800000, 0x3F000000, 0x10000101,
    0x40000000, 0x00000000, 0x000E0000,
    0x3F800000, 0x3F800000, 0x10000101,
    0x40000000, 0x3FE66666, 0x10020001,
    0x3E4CCCCD, 0x00000000, 0x000E0000,
    0x3F800000, 0x3F000000, 0x10000101,
    0x40000000, 0x00000000, 0x00100000,
    0x3F800000, 0x3F800000, 0x10000101,
    0x40000000, 0x3FE66666, 0x10020001,
    0x3E4CCCCD, 0x00000000, 0x00100000,
    0x00000000, 0x40000000, 0x10000001,
    0xC0000000, 0x00000000, 0x000A0000,
    0x00000000, 0x40000000, 0x10000001,
    0xC0000000, 0x00000000, 0x000C0000,
    0x3EA0D97C, 0x00000000, 0x00000000,
    0x3FF1463B, 0x00000000, 0x00000000,
    0x405D2B0B, 0x00000000, 0x00000000,
    0x40A0D97C, 0x00000000, 0x00000000,
    0x3FA0D97C, 0x00000000, 0x00000000,
    0x4034F4AC, 0x00000000, 0x00000000,
    0x408CBE4C, 0x00000000, 0x00000000,
    0x40BF0243, 0x00000000, 0x00000000,
    0x3F71463B, 0x00000000, 0x00000000,
    0x4020D97C, 0x00000000, 0x00000000,
    0x4082B0B5, 0x00000000, 0x00000000,
    0x40B4F4AC, 0x00000000, 0x00000000,
    0x3FC90FDB, 0x00000000, 0x00000000,
    0x40490FDB, 0x00000000, 0x00000000,
    0x4096CBE4, 0x00000000, 0x00000000,
    0x40C90FDB, 0x00000000, 0x00000000,
    0x3F20D97C, 0x00000000, 0x00000000,
    0x3F10C3BD, 0x00000000, 0x00000000,
    0xBF10C3BD, 0x00000000, 0x00000000,
    0xBF20D97C, 0x00000000, 0x00000000,
    0x3F800000, 0x00000000, 0x00000000,
    0x3F800000, 0x3F800000, 0x100A0001,
    0x00000000, 0x00000000, 0x000E0000,
    0x3F800000, 0x00000000, 0x00000000,
    0x3F800000, 0x3F800000, 0x100C0001,
    0x00000000, 0x00000000, 0x00100000,
    0x3F800000, 0x3E4CCCCD, 0x10000001,
    0x3ECCCCCD, 0x00000000, 0x00100000,
    0x40400000, 0x40000000, 0x10000001,
    0x40A00000, 0x00000000, 0x00100000,
    0x3F800000, 0x3F800000, 0x10000001,
    0x00000000, 0x00000000, 0x00100000,
};
static SpriteFxNode spriteFxNode = {
    -1.0f, -0.5f, 1.0f, 1.0f,
    0, 0,
    {
        (SpriteFxKey*)&spriteFxKeys[0],
        (SpriteFxKey*)&spriteFxKeys[6],
        (SpriteFxKey*)&spriteFxKeys[30],
        NULL,
        NULL,
        (SpriteFxKey*)&spriteFxKeys[90],
        (SpriteFxKey*)&spriteFxKeys[42],
        (SpriteFxKey*)&spriteFxKeys[111],
    },
    { 2, 3, 2, 0, 0, 1, 1, 3 },
    { 0 },
};
static SpriteFxObj spriteFxObjects[5] = {
    { &spriteFxNode, NULL, 0x11, { 0, 0, 0, 1 }, 16.0f, 0.0f },
    { &spriteFxNode, NULL, 0x11, { 0, 0, 0, 1 }, 16.0f, 0.0f },
    { &spriteFxNode, NULL, 0x12, { 0, 0, 0, 1 }, 16.0f, 0.0f },
    { &spriteFxNode, NULL, 0x12, { 0, 0, 0, 1 }, 16.0f, 0.0f },
    { 0 },
};
static u32 lbl_3_data_17B7C = 0xFF;
static u8 spriteFxIgnoreDepth = 1;
static f32 spriteFxScales[5] = { 4.0f, 2.0f, 1.0f, 0.9f, 0.0f };


// Phase of the sprite effect. The draw function moves START to PLAYING, then PLAYING to DONE after 16 frames.
// keyframedSpriteEffect_stop sets DONE. The draw function returns TRUE when DONE.
typedef enum _SPRITE_FX_PHASE {
    SPRITE_FX_PHASE_START,   // the first draw sets the time to 0
    SPRITE_FX_PHASE_PLAYING, // the time counts up by 1 each draw
    SPRITE_FX_PHASE_DONE,
} SPRITE_FX_PHASE;

// MWCC lays .bss out in reverse declaration order, so the phase byte (0x9F34) is declared first.
static E(u8, SPRITE_FX_PHASE) spriteFxPhase;
static SpriteFxState spriteFxState;
#ifdef __MWERKS__
#define HUD_PHASE(state) (((u8*)(state))[0x14])
#else
#define HUD_PHASE(state) spriteFxPhase
#endif

void keyframedSpriteEffect_stop(void) {
    spriteFxPhase = SPRITE_FX_PHASE_DONE;
}

f32 keyframedSpriteEffect_evalNode(SpriteFxNode* node, int frame, Mtx out, f32 t) {
    Mtx tmp;
    f32 v;

    PSMTXIdentity(out);
    out[0][0] = spriteAnim_interpKeys((HudKey*)node->ch[0], node->count[0], frame, node->index[0], &node->index[0], t);
    out[1][1] = spriteAnim_interpKeys((HudKey*)node->ch[1], node->count[1], frame, node->index[1], &node->index[1], t);
    if (node->ch[2] != NULL) {
        v = spriteAnim_interpKeys((HudKey*)node->ch[2], node->count[2], frame, node->index[2], &node->index[2], t);
    } else {
        v = 0.0f;
    }
    out[0][3] = v;
    if (node->ch[5] != NULL) {
        v = spriteAnim_interpKeys((HudKey*)node->ch[5], node->count[5], frame, node->index[5], &node->index[5], t);
    } else {
        v = 0.0f;
    }
    if (v) {
        PSMTXRotRad(tmp, 'Y', v);
        PSMTXConcat(tmp, out, out);
    }
    if (node->ch[6] != NULL) {
        v = spriteAnim_interpKeys((HudKey*)node->ch[6], node->count[6], frame, node->index[6], &node->index[6], t);
    } else {
        v = 0.0f;
    }
    if (v) {
        PSMTXRotRad(tmp, 'Z', v);
        PSMTXConcat(tmp, out, out);
    }
    return spriteAnim_interpKeys((HudKey*)node->ch[7], node->count[7], frame, node->index[7], &node->index[7], t);
}

BOOL keyframedSpriteEffect_draw(void) {
    Mtx scale;
    SpriteFxState* state = &spriteFxState;
    Mtx local = {
        { 1.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f },
    };
    Mtx view;
    f32 s;
    u8 active;
    int idx;

    switch (HUD_PHASE(state)) {
    case SPRITE_FX_PHASE_START:
        HUD_PHASE(state) = SPRITE_FX_PHASE_PLAYING;
        state->time = 0.0f;
    case SPRITE_FX_PHASE_PLAYING:
        state->time += 1.0f;
        if (state->time >= 16.0f) {
            HUD_PHASE(state) = SPRITE_FX_PHASE_DONE;
        }
        break;
    }
    getParticleViewMtx(view);
    PSMTXConcat(view, local, view);
    s = spriteFxScales[state->index];
    PSMTXScale(scale, s, s, s);
    PSMTXConcat(view, scale, view);
    active = spriteFxIgnoreDepth;
    idx = state->index;
    spriteFxObjects[idx].time = state->time;
    spriteFxObjects[idx].textures = (void**)&g_SceneEffects.texture;
    if (active != 0) {
        GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    }
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    spriteAnim_draw((HudObj*)&spriteFxObjects[state->index], view, &state->origin, (HudEvalFn)keyframedSpriteEffect_evalNode);
    if (spriteFxIgnoreDepth != 0) {
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    }
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    return HUD_PHASE(state) == SPRITE_FX_PHASE_DONE;
}
