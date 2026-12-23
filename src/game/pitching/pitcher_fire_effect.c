#include "game/pitching/pitcher_fire_effect.h"
#include "game/batting/star_effect_stage.h"
#define REP_HEADER_DATA_FN getRepHeaderData_pitcher_fire_effect
#include "header_rep_data.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "main/model/model.h"
#include "Dolphin/mtx.h"
#include "HugeAnimStruct.h"
#include "main/graphics/texture_header.h"
#include "main/system/system_state.h"
#include "game/animation/scene_fx.h"
#include "main/model/character_model.h"
#include "game/animation/animation_dispatch.h"
#include "main/effects/particle_effects.h"

// One 0x50-byte particle emitter slot.
typedef struct _FireEmitterSlot {
    /*0x00*/ u32 texture;
    /*0x04*/ s32 effectId;
    /*0x08*/ u32 _08[(0x50 - 0x8) / 4];
} FireEmitterSlot;

typedef struct _FireEmitterHeader {
    /*0x00*/ u32 texture;
    /*0x04*/ u32 _04[(0x44 - 0x4) / 4];
} FireEmitterHeader;

// The 0x58-byte emitter config passed to spawnRotatingParticles; the first word is its texture.
typedef struct _FireEmitterConfig {
    /*0x00*/ u32 texture;
    /*0x04*/ u8 _04[0x58 - 0x4];
} FireEmitterConfig;


// The fourth set of slots is for the pitcher's hand on fire.
#define PITCHER_HAND_FIRE_SET 3

// Four sets of three emitter slots.
static FireEmitterSlot fireEmitterSlots[4][3] = {
    {
        {
            0x0, 0x15,
            {
                0x5, 0x445C0, 0x0, 0x0, 0x4, 0x2,
                0x1D4C0, 0x15F90, 0x0, 0x80, 0xF4240, 0xF4240,
                0xFFF85EE0, 0x7A120, 0xFFFFFF00, 0x0, 0xFFFF92A0, 0x1,
            },
        },
        {
            0x0, 0x7,
            {
                0xA, 0x130B0, 0xEA60, 0xC350, 0xC, 0x6,
                0x1A9C8, 0x18A88, 0x0, 0x28, 0x44AA20, 0x90F560,
                0xFFF0BDC0, 0x44AA20, 0xFFFFFF00, 0x0, 0x0, 0x0,
            },
        },
        {
            0x0, 0x4,
            {
                0x3, 0x15F90, 0x186A0, 0x2710, 0x14, 0xA,
                0x19258, 0x19E0F, 0x0, 0x3C, 0x989680, 0x112A880,
                0xF4240, 0xFFF0BDC0, 0x3C3C3C00, 0x0, 0x0, 0x0,
            },
        },
    },
    {
        {
            0x0, 0x15,
            {
                0x5, 0x445C0, 0x0, 0x0, 0x4, 0x2,
                0x1D4C0, 0x15F90, 0x0, 0x80, 0x7A120, 0xF4240,
                0xFFF85EE0, 0x7A120, 0xFFFFFF00, 0x0, 0xFFFF92A0, 0x1,
            },
        },
        {
            0x0, 0x7,
            {
                0xA, 0x130B0, 0xEA60, 0xC350, 0xC, 0x6,
                0x1A9C8, 0x18A88, 0x0, 0x28, 0x44AA20, 0x90F560,
                0xFFF0BDC0, 0x44AA20, 0xFFFFFF00, 0x0, 0x0, 0x0,
            },
        },
        {
            0x0, 0x4,
            {
                0x3, 0x15F90, 0x186A0, 0x2710, 0x14, 0xA,
                0x19258, 0x19E0F, 0x0, 0x3C, 0x989680, 0x112A880,
                0xF4240, 0xFFF0BDC0, 0x3C3C3C00, 0x0, 0x0, 0x0,
            },
        },
    },
    {
        {
            0x0, 0x15,
            {
                0x5, 0x55730, 0x0, 0x0, 0x4, 0x2,
                0x1D4C0, 0x15F90, 0x0, 0x3C, 0x7A120, 0xF4240,
                0xFFF85EE0, 0x7A120, 0xFFFFFF00, 0x0, 0xFFFF3CB0, 0x1,
            },
        },
        {
            0x0, 0x7,
            {
                0xA, 0x11170, 0x13880, 0xC350, 0x14, 0xA,
                0x1A9C8, 0x1ADB0, 0x0, 0x28, 0x44AA20, 0x895440,
                0xFFBB55E0, 0x44AA20, 0xFFFFFF00, 0x0, 0x0, 0x0,
            },
        },
        {
            0x0, 0x4,
            {
                0x5, 0x15F90, 0x186A0, 0x2710, 0x14, 0xA,
                0x19258, 0x19E0F, 0x0, 0x3C, 0x989680, 0x112A880,
                0x44AA20, 0xFFBB55E0, 0x3C3C3C00, 0x0, 0x0, 0x0,
            },
        },
    },
    {
        {
            0x0, 0x15,
            {
                0x3, 0x222E0, 0x0, 0x0, 0x10, 0x2,
                0x1D4C0, 0x15F90, 0x0, 0x80, 0xF4240, 0xF4240,
                0xFFF85EE0, 0x7A120, 0xFFFFFF00, 0x0, 0xFFFF92A0, 0x1,
            },
        },
        {
            0x0, 0x7,
            {
                0xA, 0x9858, 0x7530, 0xC350, 0xC, 0x6,
                0x1A9C8, 0x18A88, 0x0, 0x28, 0x44AA20, 0x90F560,
                0xFFF0BDC0, 0x44AA20, 0xFFFFFF00, 0x0, 0x0, 0x0,
            },
        },
        {
            0x0, 0x4,
            {
                0x3, 0xAFC8, 0xC350, 0x2710, 0x14, 0xA,
                0x19258, 0x19E0F, 0x0, 0x3C, 0x989680, 0x112A880,
                0xF4240, 0xFFF0BDC0, 0x3C3C3C00, 0x0, 0x0, 0x0,
            },
        },
    },
};
// One emitter header per slot set; passed to spawnFireball.
static FireEmitterHeader fireEmitterHeaders[3] = {
    {
        0x0,
        {
            0x14, 0x8, 0x7, 0x3D090, 0xC350, 0x86470,
            0x0, 0x0, 0xC, 0xD, 0xE, 0xF,
            0x10, 0x11, 0x12, 0x13,
        },
    },
    {
        0x0,
        {
            0x14, 0x8, 0x7, 0x3D090, 0xC350, 0x86470,
            0x0, 0x0, 0xC, 0xD, 0xE, 0xF,
            0x10, 0x11, 0x12, 0x13,
        },
    },
    {
        0x0,
        {
            0x14, 0x8, 0x7, 0x493E0, 0x186A0, 0x86470,
            0x0, 0x0, 0xC, 0xD, 0xE, 0xF,
            0x10, 0x11, 0x12, 0x13,
        },
    },
};
// Hand tracking vectors.
static Vec handFireDirection = { 0.0f, 0.0f, 1.0f };
static Vec handFireOffset = { 0.0f, 0.0f, -0.2f };
static u32 lbl_3_data_18264[1] = { 0 };
static FireEmitterConfig fireBurstEmitterConfig = {
    0x0,
    {
        0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x64,
        0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x3C,
        0x00, 0x00, 0x46, 0x50, 0x00, 0x00, 0x4E, 0x20,
        0xFF, 0xE1, 0x7B, 0x80, 0x00, 0x1E, 0x84, 0x80,
        0x00, 0x01, 0x38, 0x80, 0x00, 0x01, 0x86, 0xA0,
        0x00, 0x00, 0x00, 0xC8, 0xFF, 0xFF, 0xFF, 0xFF,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
    },
};
static u32 lbl_3_bss_9FDC[DEMO_VALUE(0xC, 0xF)];
static u32 lbl_3_bss_9FD0[DEMO_VALUE(2, 3)]; // nothing reads it


// .text:0x000CB6EC size:0x4C
void fireEffect_spawnBurst(f32 x, f32 y, f32 z) {
    Vec pos;

    pos.x = x;
    pos.y = y;
    pos.z = z;
    fireBurstEmitterConfig.texture = g_SceneEffects.texture;
    spawnRotatingParticles(&pos, 0, (RotatingParticleParams*)&fireBurstEmitterConfig);
}

// .text:0x000CB6B4 size:0x38
void fireEffect_initTexture(void* arg) {
    u32 texture;

    *(u32*)arg += (u32)arg;
    texture = *(u32*)arg;
    lbl_3_bss_9FDC[0] = texture;
    convertTextureHeader((void*)texture);
}

// .text:0x000CB538 size:0x17C mapped:0x8070A5CC
void fireStarSwing_spawnTrail(int mode) {
    Vec dir;
    Vec back;
    s32 state;
    s32 i;

    if (g_GameLogic.framesInLiveBallScene >= 0) {
        state = STAR_EFFECT_STAGE_LIVE_BALL;
    } else {
        state = g_Ball.framesSinceHit > 0 ? STAR_EFFECT_STAGE_AFTER_HIT : STAR_EFFECT_STAGE_BEFORE_HIT;
    }
    PSVECSubtract((Vec*)&g_SceneEffects.starEffectPrevPos, (Vec*)&g_SceneEffects.starEffectPos, &dir);
    if (PSVECMag(&dir)) {
        fireEmitterSlots[state][0].texture = fireEmitterSlots[state][1].texture = fireEmitterSlots[state][2].texture =
            fireEmitterHeaders[state].texture = g_SceneEffects.texture;
        if (mode == 2) {
            fireEmitterSlots[state][0].effectId = 0x1B;
            fireEmitterSlots[state][1].effectId = 0x1C;
        } else {
            fireEmitterSlots[state][0].effectId = 0x15;
            fireEmitterSlots[state][1].effectId = 7;
        }
        spawnFireball((Vec*)&g_SceneEffects.starEffectPos, &dir, &fireEmitterHeaders[state]);
        if (g_System.animationsFrozen == 0) {
            for (i = 1; i < 3; i++) {
                spawnParticleBurst((Vec*)&g_SceneEffects.starEffectPos, &dir, &fireEmitterSlots[state][i], 5);
            }
            PSVECNormalize(&dir, &dir);
            PSVECSubtract((Vec*)&g_SceneEffects.starEffectPos, (Vec*)&g_SceneEffects.starEffectPrevPos, &back);
            spawnAlignedParticleBurst((Vec*)&g_SceneEffects.starEffectPos, &dir, &back, (ParticleBurstParams*)&fireEmitterSlots[state][0], 5);
        }
    }
}

// .text:0x000CB3AC size:0x18C mapped:0x8070A440
void animatePitchersHandOnFire(void) {
    Vec pos;
    CharacterModel* actor = hugeAnimStruct.objects[0];
    s32 i;
    u16 anim;

    if (PSVECMag(&handFireDirection) && actor != NULL) {
        fireEmitterSlots[PITCHER_HAND_FIRE_SET][0].texture = fireEmitterSlots[PITCHER_HAND_FIRE_SET][1].texture = fireEmitterSlots[PITCHER_HAND_FIRE_SET][2].texture =
            g_SceneEffects.texture;
        fireEmitterSlots[PITCHER_HAND_FIRE_SET][0].effectId = 0x15;
        fireEmitterSlots[PITCHER_HAND_FIRE_SET][1].effectId = 7;
        anim = 0x1A;
        if (actor->fieldingArm) {
            i = 0;
            do {
                if (mirroredBodyPartPairs[i * 2] == 0x1A) {
                    anim = mirroredBodyPartPairs[i * 2 + 1];
                    break;
                }
                if (mirroredBodyPartPairs[i * 2 + 1] == 0x1A) {
                    anim = mirroredBodyPartPairs[i * 2];
                    break;
                }
            } while (mirroredBodyPartPairs[++i * 2] != 0xFFFF);
        }
        getCharacterPartPosition(0, anim, (VecXYZ*)&pos);
        PSVECAdd(&pos, &handFireOffset, &pos);
        if (g_System.animationsFrozen == 0) {
            spawnParticleBurst(&pos, &handFireDirection, &fireEmitterSlots[PITCHER_HAND_FIRE_SET][1], 5);
            spawnParticleBurst(&pos, &handFireDirection, &fireEmitterSlots[PITCHER_HAND_FIRE_SET][2], 5);
            spawnAlignedParticleBurst(&pos, &handFireDirection, &handFireDirection, (ParticleBurstParams*)&fireEmitterSlots[PITCHER_HAND_FIRE_SET][0], 5);
        }
    }
}
