#include "main/effects/dust.h"
#include "main/model/character_model.h"
#include "Dolphin/stl.h"
#include "main/model/model.h"
#include "main/system/sub.h"
#include "main/system/video_rate.h"
#include "game/animation/character_anims.h"
#include "main/effects/foot_effect.h"
#include "main/effects/hand_foot_effects.h"
#include "main/effects/terrain_effects.h"

/* The fixed-point time tables below are in units of 1/100000 frame. */

// 0x8004C094-0x8004C5F8: one translation unit by its .sdata and literal pool
// (docs/splits.md, 2026-11-21).

void spawnDust(Vec* pos) {
    ParticleBurstParams params;
    ParticleBurstParams* p = &params;

    if (pos != NULL) {
        memcpy(p, defaultDustParams, sizeof(ParticleBurstParams));
        p->texture = effectTexture;
        p->scale = 120000;
        p->speed = 60000;
        spawnParticleRing(pos, p);
    }
}


/* The default burst, then the dust of Monty Mole digging: four timing tables (fixed point, 1/100000 frame) and
 * three burst records. Entries 0 and 1 are for his animations after a pitch (0x41 and 0x43), one for each of the two
 * times he digs; entry 2 is for taking the mound. */
ParticleBurstParams defaultDustParamsData = {
    NULL, 4, 20, 80000, 30000, 78000, 60, 10, 109000, 101000, 0, 40, 0xC35000, 0, 0, 0, 0xFFFFFF00, 0, 75000, 0,
};
s32 montyDustStart[3] = { 500000, 2050000, 200000 };   // phase
s32 montyDustEnd[3] = { 1100000, 2300000, 500000 };  // end
s32 montyDustPeriod[3] = { 450000, 400000, 400000 };    // period
s32 montyHiddenFrames[3] = { 1100000, 2400000, 600000 };  // not drawn: from [0] to [1], or before [2]
ParticleBurstParams montyDustParams[3] = {
    { NULL, 4, 20, 60000, 20000, 88000, 28, 4, 109000, 101000, 0, 128, 0x9A1D20, 0, 0, 0, 0xFFFFFF00, 0, 75000, 0 },
    { NULL, 4, 20, 60000, 20000, 88000, 28, 4, 109000, 101000, 0, 128, 0x9A1D20, 0, 0, 0, 0xFFFFFF00, 0, 75000, 0 },
    { NULL, 4, 20, 60000, 20000, 88000, 28, 4, 109000, 101000, 0, 128, 0x9A1D20, 0, 0, 0, 0xFFFFFF00, 0, 75000, 0 },
};

ParticleBurstParams* defaultDustParams = &defaultDustParamsData;
/* Dust colours (RGB) by colour index. */
DECL_SECT(".sdata") u8 dustColors[4][3] = { { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xB6, 0x64 } };


#define COLOR_FROM_TABLE(idx) \
    (((u8)surfaceDustColors[idx][0] << 24) | ((u8)surfaceDustColors[idx][1] << 16) | ((u8)surfaceDustColors[idx][2] << 8))

void spawnColoredDust(Vec* pos, u8 colorIndex) {
    ParticleBurstParams params;
    ParticleBurstParams* p = &params;

    if (pos != NULL) {
        memcpy(p, defaultDustParams, sizeof(ParticleBurstParams));
        p->texture = effectTexture;
        p->color = ((u8)dustColors[colorIndex][0] << 24) | ((u8)dustColors[colorIndex][1] << 16) | ((u8)dustColors[colorIndex][2] << 8);
#if VERSION >= VERSION_EU
        if (g_System.is50Hz) {
            p->life = 50.0f * p->life / 60.0f;
            p->fadeInFrames = 50.0f * p->fadeInFrames / 60.0f;
        }
#endif
        spawnParticleRing(pos, p);
    }
}

void spawnMontyMoleDust(CharacterModel* obj, int arg1, int arg2, f32 frame) {
    Vec v;
    f32 periodF;
    f32 f;
    f32 endF;
    f32 phaseF;
    s32 i;

    if (obj->charId == CHAR_ID_MONTY) {
        if (arg1 == CHARACTER_ANIM_PITCHER_TAKES_MOUND) {
            if (frame < (f32)montyHiddenFrames[2] / FIXED_POINT_SCALE) {
                obj->drawMode = DRAW_MODE_NOT_DRAWN;
            }
            endF = (f32)montyDustEnd[2] / FIXED_POINT_SCALE;
            phaseF = (f32)montyDustStart[2] / FIXED_POINT_SCALE;
            periodF = (f32)montyDustPeriod[2] / FIXED_POINT_SCALE;
            if (frame < endF) {
                f = frame - phaseF;
                if (f >= 0.0f) {
                    while (f >= periodF) {
                        f -= periodF;
                    }
                    if (IS_LOOP_START(f)) {
                        v.x = 0.0f;
                        v.y = 0.0f;
                        v.z = 0.0f;
                        getAnimationCollisionOffset(obj->objIndex, 4, &v);
                        v.y = 0.0f;
                        montyDustParams[2].texture = effectTexture;
                        montyDustParams[2].color = COLOR_FROM_TABLE(arg2);
                        spawnParticleRing(&v, &montyDustParams[2]);
                    }
                }
            }
        } else {
            if (frame >= (f32)montyHiddenFrames[0] / FIXED_POINT_SCALE && frame < (f32)montyHiddenFrames[1] / FIXED_POINT_SCALE) {
                obj->drawMode = DRAW_MODE_NOT_DRAWN;
            }
            for (i = 0; i < 2; i++) {
                phaseF = (f32)montyDustStart[i] / FIXED_POINT_SCALE;
                periodF = (f32)montyDustPeriod[i] / FIXED_POINT_SCALE;
                endF = (f32)montyDustEnd[i] / FIXED_POINT_SCALE;
                if (frame >= endF) {
                    continue;
                }
                f = frame - phaseF;
                if (f >= 0.0f) {
                    while (f >= periodF) {
                        f -= periodF;
                    }
                    if (IS_LOOP_START(f)) {
                        v.x = 0.0f;
                        v.y = 0.0f;
                        v.z = 0.0f;
                        getAnimationCollisionOffset(obj->objIndex, 4, &v);
                        v.y = 0.0f;
                        montyDustParams[i].texture = effectTexture;
                        montyDustParams[i].color = COLOR_FROM_TABLE(arg2);
                        spawnParticleRing(&v, &montyDustParams[i]);
                    }
                }
            }
        }
    }
}

void hitByPitchEffect(CharacterModel* obj, int arg1, int colorIndex, f32 frame) {
    Vec v;

    if (0.0f == frame) {
        spawnActorFlareBurst(obj);
    } else if (IS_ANIMATION_FRAME(frame, (f32)hitByPitchFallFrames[obj->charId])) {
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = 0.0f;
        getAnimationCollisionOffset(obj->objIndex, 4, &v);
        v.y = 0.0f;
        defaultDustParams->texture = effectTexture;
        defaultDustParams->color = COLOR_FROM_TABLE(colorIndex);
        spawnParticleRing(&v, defaultDustParams);
    }
}
