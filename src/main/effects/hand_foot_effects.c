#include "main/effects/hand_foot_effects.h"
#include "main/effects/dust.h"
#include "main/effects/particle_effects.h"
#include "game/ball/collision_primitives.h"
#include "Dolphin/mtx.h"
#include "main/model/character_model.h"
#define HUGE_ANIM_OBJECT_T CharacterModel
#include "HugeAnimStruct.h"
#include "main/model/model.h"
#include "game/math/vectors.h"
#include "main/team_management/character_tables.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "main/effects/dust_window_effect.h"
#include "main/effects/foot_effect.h"
#include "main/effects/frame_effect_hooks.h"
#include "main/effects/slide_effect.h"
#include "main/effects/terrain_effects.h"

// 0x8004ABD8-0x8004B284: one translation unit by its .sdata/.sbss/.sdata2/.data
// (docs/splits.md, 2026-11-21): the former effects/hand_foot_effects.c, File_0x8004ac00.c
// and File_0x8004ad54.c plus takeDryBonesHitByPitch ... resetEffectState.

/* Entry of animEffectTypes that plays nothing. */
#define ANIM_EFFECT_NONE 0xB

typedef void (*HandEffectFn)(CharacterModel* obj, s32 a, s32 b, f32 frame);

void batterHitByPitchEffect(CharacterModel* obj, int arg1, int arg2, f32 frame);

s16 baseSlideDustStartFrames[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0,
};
CHECK_ROWS(baseSlideDustStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 baseSlideDustEndFrames[] = {
    28, 20, 36, 27, 14, 24, 28, 24, 24, 29, 16, 19,
    29, 29, 25, 30, 26, 28, 29, 20, 30, 28, 28, 28,
    30, 30, 30, 20, 34, 29, 29, 29, 29, 30, 30, 30,
    30, 30, 20, 26, 30, 26, 29, 30, 26, 26, 26, 26,
    26, 26, 26, 26, 20, 20,
};
CHECK_ROWS(baseSlideDustEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 bodyCheckSlideDustStartFrames[] = {
    20, 20, 20, 25, 5, 6, 14, 14, 14, 21, 8, 14,
    20, 22, 99, 22, 22, 17, 13, 20, 16, 6, 6, 6,
    9, 9, 9, 4, 31, 22, 22, 22, 22, 14, 14, 14,
    14, 99, 8, 23, 20, 32, 20, 16, 22, 22, 22, 22,
    20, 20, 20, 20, 4, 4,
};
CHECK_ROWS(bodyCheckSlideDustStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 bodyCheckSlideDustEndFrames[] = {
    32, 32, 27, 30, 13, 13, 32, 19, 19, 35, 29, 20,
    40, 33, 99, 40, 39, 27, 28, 33, 23, 22, 22, 22,
    26, 26, 26, 20, 47, 33, 33, 33, 33, 25, 25, 25,
    25, 99, 14, 30, 35, 34, 40, 23, 39, 39, 39, 39,
    32, 32, 32, 32, 20, 20,
};
CHECK_ROWS(bodyCheckSlideDustEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 homeOrBackSlideDustStartFrames[] = {
    18, 12, 30, 20, 7, 7, 20, 3, 3, 21, 4, 12,
    21, 21, 10, 23, 20, 20, 18, 1, 21, 9, 9, 9,
    9, 9, 9, 5, 29, 21, 21, 21, 21, 21, 21, 21,
    21, 9, 8, 20, 24, 22, 21, 21, 20, 20, 20, 20,
    20, 20, 20, 20, 5, 5,
};
CHECK_ROWS(homeOrBackSlideDustStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 homeOrBackSlideDustEndFrames[] = {
    28, 20, 36, 27, 14, 24, 28, 24, 24, 29, 16, 19,
    29, 29, 25, 30, 26, 28, 29, 20, 30, 28, 28, 28,
    30, 30, 30, 20, 34, 29, 29, 29, 29, 30, 30, 30,
    30, 30, 20, 26, 30, 26, 29, 30, 26, 26, 26, 26,
    26, 26, 26, 26, 20, 20,
};
CHECK_ROWS(homeOrBackSlideDustEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 slidingCatchThrowDustStartFrames[] = {
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99,
};
CHECK_ROWS(slidingCatchThrowDustStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 slidingCatchThrowDustEndFrames[] = {
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99,
};
CHECK_ROWS(slidingCatchThrowDustEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 slidingCatchDustStartFrames[] = {
    10, 10, 14, 13, 13, 13, 99, 10, 10, 3, 10, 10,
    11, 9, 99, 9, 10, 10, 10, 10, 11, 10, 10, 10,
    10, 10, 10, 10, 9, 9, 9, 9, 9, 99, 99, 99,
    99, 99, 10, 10, 10, 99, 11, 11, 14, 14, 14, 14,
    10, 10, 10, 10, 10, 10,
};
CHECK_ROWS(slidingCatchDustStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 slidingCatchDustEndFrames[] = {
    30, 30, 28, 30, 30, 28, 25, 27, 27, 30, 28, 28,
    20, 25, 99, 25, 28, 23, 28, 28, 25, 30, 30, 30,
    30, 30, 30, 22, 25, 25, 25, 25, 25, 99, 99, 99,
    99, 99, 19, 29, 34, 99, 20, 25, 17, 17, 17, 17,
    30, 30, 30, 30, 22, 22,
};
CHECK_ROWS(slidingCatchDustEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 skidDustStartFrames[] = {
    12, 14, 8, 9, 9, 14, 12, 15, 15, 13, 12, 10,
    17, 99, 21, 22, 21, 14, 13, 13, 15, 9, 9, 9,
    9, 9, 9, 6, 27, 21, 21, 21, 21, 13, 13, 13,
    13, 7, 15, 9, 13, 15, 17, 15, 21, 21, 21, 21,
    12, 12, 12, 12, 6, 6,
};
CHECK_ROWS(skidDustStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 skidDustEndFrames[] = {
    15, 22, 13, 12, 13, 22, 15, 22, 22, 16, 19, 13,
    45, 99, 28, 22, 25, 27, 22, 21, 20, 10, 10, 10,
    14, 14, 14, 11, 30, 28, 28, 28, 28, 25, 25, 25,
    25, 11, 16, 13, 18, 18, 45, 20, 25, 25, 25, 25,
    15, 15, 15, 15, 11, 11,
};
CHECK_ROWS(skidDustEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 onFireStartFrames[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0,
};
CHECK_ROWS(onFireStartFrames, NUM_CHOOSABLE_CHARACTERS);

s16 onFireEndFrames[] = {
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99,
};
CHECK_ROWS(onFireEndFrames, NUM_CHOOSABLE_CHARACTERS);

s16 hitByPitchFallFrames[] = {
    22, 56, 99, 55, 28, 17, 50, 16, 29, 99, 35, 65,
    30, 41, 47, 19, 15, 35, 38, 16, 40, 12, 12, 12,
    13, 13, 13, 16, 18, 41, 41, 41, 41, 36, 36, 36,
    36, 46, 94, 20, 22, 52, 30, 40, 15, 15, 15, 15,
    6, 6, 6, 6, 16, 16,
};
CHECK_ROWS(hitByPitchFallFrames, NUM_CHOOSABLE_CHARACTERS);

u8 animEffectTypes[0x75] = {
    11, 11, 11, 11, 11, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    1, 11, 11, 11, 11, 11, 11, 11, 11, 11, 0, 0, 4, 11, 11, 11,
    11, 11, 3, 11, 4, 8, 11, 11, 5, 5, 5, 5, 5, 3, 3, 3,
    0, 11, 0, 0, 0, 11, 3, 3, 11, 11, 11, 3, 11, 11, 11, 11,
    11, 6, 11, 6, 11, 11, 7, 11, 10, 11, 11, 11, 11, 11, 11, 11,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 11, 9, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 11, 11, 11, 11,
};

HandEffectFn animEffectHandlers[11] = {
    (HandEffectFn)spawnSlideDust,
    (HandEffectFn)spawnOnFireEffect,
    (HandEffectFn)hitByPitchEffect,
    (HandEffectFn)spawnFootstepDust,
    (HandEffectFn)flareBurstEffect,
    (HandEffectFn)runCharacterAnimEffect,
    (HandEffectFn)spawnMontyMoleDust,
    (HandEffectFn)runAnimEventOneShotHook,
    (HandEffectFn)runAnimEventLoopHook,
    (HandEffectFn)batterHitByPitchEffect,
    (HandEffectFn)pitcherTakesMoundEffect,
};

SkidMarkParams skidMarkParams = {NULL, 5, 40000, 128, 64};

ParticleBurstParams knockbackDustParamsData = {
    NULL, 4, 2, 80000, 30000, 78000, 50, 5, 109000, 101000, 0, 40, 0xC35000, 0x7A1200, 0, 0, 0xFFFFFF00, 0, 75000, 0,
};

#if VERSION >= VERSION_JP // the demos have no switch for these effects
BOOL animEffectsEnabled = TRUE;
#endif
ParticleBurstParams* knockbackDustParams = &knockbackDustParamsData;
DECL_SECT(".sdata") s32 lbl_803CB850[] = {
    45,
    0,
#if VERSION >= VERSION_JP // the demos have no switch for these effects
    0,
#endif
    -1,
};

void* effectTexture;
s32 peteyHitByPitchPending;
s32 dryBonesHitByPitchPending;
BOOL setHandOnFireAsPitcher;
#if VERSION >= VERSION_JP // the demos keep no record of the frame the fire starts
s32 marioHandFireStarted;
#endif
s32 marioHandFireStartFrame;

#if VERSION >= VERSION_JP // the demos cannot switch these effects off
void setAnimEffectsEnabled(BOOL value) {
    animEffectsEnabled = value;
}

s32 getMarioHandFireStarted(void) {
    return marioHandFireStarted;
}
#endif

BOOL marioHandOnFire_endFireAnimation(BOOL clear) {
    BOOL wasOnFire = setHandOnFireAsPitcher;
    if (clear) {
        setHandOnFireAsPitcher = FALSE;
    }
    return wasOnFire;
}


void pitcherTakesMoundEffect(CharacterModel* obj, int arg1, int arg2, f32 frame) {
    if (g_System.animationsFrozen == 1) {
        return;
    }
    if (obj->charId == CHAR_ID_MARIO) {
        if (frame >= (f32)marioHandFireStartFrame && frame <= (f32)lbl_803CB850[0]) {
            setHandOnFireAsPitcher = TRUE;
#if VERSION >= VERSION_JP // the demos don't note the first frame
            if (IS_ANIMATION_FRAME(frame, 0.5)) {
                marioHandFireStarted = TRUE;
            } else {
                marioHandFireStarted = FALSE;
            }
#endif
        }
    } else if (obj->charId == CHAR_ID_MONTY) {
        spawnMontyMoleDust(obj, arg1, arg2, frame);
    }
}


s32 takeDryBonesHitByPitch(BOOL clear) {
    s32 old = dryBonesHitByPitchPending;

    if (clear) {
        dryBonesHitByPitchPending = 0;
    }
    return old;
}

s32 takePeteyHitByPitch(BOOL clear) {
    s32 old = peteyHitByPitchPending;

    if (clear) {
        peteyHitByPitchPending = 0;
    }
    return old;
}

void batterHitByPitchEffect(CharacterModel* obj, int arg1, int arg2, f32 frame) {
    s8 charId = obj->charId;

    switch (charId) {
    case CHAR_ID_DRYBONES_GRAY:
    case CHAR_ID_DRYBONES_GREEN:
    case CHAR_ID_DRYBONES_RED:
    case CHAR_ID_DRYBONES_BLUE:
        if (frame < ANIMATION_STEP) {
            dryBonesHitByPitchPending = 1;
        }
        break;
    }
    animEffectHandlers[2](obj, arg1, arg2, frame);
}

int getStadiumSurface(STADIUM_ID stadiumID, int collisionType) {
    int baseType = collisionType & 0x7F;
    int ret;

    switch (stadiumID) {
    case STADIUM_ID_MARIO_STADIUM:
        if (baseType == BALL_COLLISION_TYPE_GRASS) {
            ret = SURFACE_MARIO_GRASS;
        } else {
            ret = SURFACE_MARIO_GROUND;
        }
        break;
    case STADIUM_ID_BOWSERS_CASTLE:
        ret = SURFACE_CASTLE;
        break;
    case STADIUM_ID_WARIO_PALACE:
        if (baseType == BALL_COLLISION_TYPE_GRASS) {
            ret = SURFACE_WARIO_GRASS;
        } else {
            ret = SURFACE_WARIO_GROUND;
        }
        break;
    case STADIUM_ID_YOHSI_PARK:
        if (baseType == BALL_COLLISION_TYPE_GRASS) {
            ret = SURFACE_YOSHI_GRASS;
        } else {
            ret = SURFACE_YOSHI_GROUND;
        }
        break;
    case STADIUM_ID_PEACH_GARDEN:
        if (baseType == BALL_COLLISION_TYPE_WATER) {
            ret = SURFACE_PEACH_WATER;
        } else if (baseType == BALL_COLLISION_TYPE_GRASS) {
            ret = SURFACE_PEACH_GRASS;
        } else {
            ret = SURFACE_PEACH_GROUND;
        }
        break;
    case STADIUM_ID_DK_JUNGLE:
        if (baseType == BALL_COLLISION_TYPE_WATER) {
            ret = SURFACE_DK_WATER;
        } else {
            ret = SURFACE_DK_GROUND;
        }
        break;
    case STADIUM_ID_TOY_FIELD:
        ret = SURFACE_TOY_FIELD;
        break;
    default:
        ret = SURFACE_MARIO_GROUND;
        break;
    }
    return ret;
}

static inline void footEffect(s32 index) {
    CharacterModel* obj = hugeAnimStruct.objectPtrs[index];
    Vec v;
    Mtx rot;

    knockbackDustParamsData.color =
        ((u8)surfaceDustColors[getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType)][0] << 24) |
        ((u8)surfaceDustColors[getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType)][1] << 16) |
        ((u8)surfaceDustColors[getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType)][2] << 8);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 1.0f;
    PSMTXRotRad(rot, 'Y', obj->rotation.y);
    PSMTXMultVec(rot, &v, &v);
    spawnParticleBurst(&obj->pos, &v, knockbackDustParams, PARTICLE_GROUP_TYPE_BURST);
#if VERSION >= VERSION_JP // the demos do not check here whether the character has feet, or which foot is down
    if (obj->charId != CHAR_ID_BOO && obj->charId != CHAR_ID_KINGBOO) {
        if (obj->footFlags & 2) {
            getCharacterPartPosition(index, PART_LEFT_FOOT, (struct _VecXYZ*)&v);
            extendSkidMark(&v, index * 2);
        }
        if (obj->footFlags & 4) {
            getCharacterPartPosition(index, PART_RIGHT_FOOT, (struct _VecXYZ*)&v);
            extendSkidMark(&v, index * 2 + 1);
        }
    }
#else
    getCharacterPartPosition(index, PART_LEFT_FOOT, (struct _VecXYZ*)&v);
    extendSkidMark(&v, index * 2);
    getCharacterPartPosition(index, PART_RIGHT_FOOT, (struct _VecXYZ*)&v);
    extendSkidMark(&v, index * 2 + 1);
#endif
}

void updateKnockbackDust(s32 index) {
    CharacterModel* obj = hugeAnimStruct.objectPtrs[index];
    Vec v;
    Mtx rot;

    knockbackDustParamsData.color =
        ((u8)surfaceDustColors[getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType)][0] << 24) |
        ((u8)surfaceDustColors[getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType)][1] << 16) |
        ((u8)surfaceDustColors[getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType)][2] << 8);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 1.0f;
    PSMTXRotRad(rot, 'Y', obj->rotation.y);
    PSMTXMultVec(rot, &v, &v);
    spawnParticleBurst(&obj->pos, &v, knockbackDustParams, PARTICLE_GROUP_TYPE_BURST);
#if VERSION >= VERSION_JP // the same differences as in footEffect
    if (obj->charId == CHAR_ID_BOO || obj->charId == CHAR_ID_KINGBOO) {
        return;
    }
    if (obj->footFlags & 2) {
        getCharacterPartPosition(index, PART_LEFT_FOOT, (struct _VecXYZ*)&v);
        extendSkidMark(&v, index * 2);
    }
    if (obj->footFlags & 4) {
        getCharacterPartPosition(index, PART_RIGHT_FOOT, (struct _VecXYZ*)&v);
        extendSkidMark(&v, index * 2 + 1);
    }
#else
    getCharacterPartPosition(index, PART_LEFT_FOOT, (struct _VecXYZ*)&v);
    extendSkidMark(&v, index * 2);
    getCharacterPartPosition(index, PART_RIGHT_FOOT, (struct _VecXYZ*)&v);
    extendSkidMark(&v, index * 2 + 1);
#endif
}

void startKnockbackDust(s32 index) {
    CharacterModel* obj = hugeAnimStruct.objectPtrs[index];
    Vec v;

#if VERSION >= VERSION_JP // the demos set the textures only when an effect is made
    knockbackDustParams->texture = effectTexture;
    skidMarkParams.texture = effectTexture;
#endif
    if (obj->charId == CHAR_ID_BOO || obj->charId == CHAR_ID_KINGBOO) {
        return;
    }
#if VERSION < VERSION_JP // the demos set the textures only when an effect is made
    knockbackDustParams->texture = effectTexture;
    skidMarkParams.texture = effectTexture;
#endif
    footEffect(index);
#if VERSION >= VERSION_JP // the demos don't look at which foot is down
    if (obj->footFlags & 2) {
        getCharacterPartPosition(index, PART_LEFT_FOOT, (struct _VecXYZ*)&v);
        spawnSkidMark(&v, index * 2, &skidMarkParams);
    }
    if (obj->footFlags & 4) {
        getCharacterPartPosition(index, PART_RIGHT_FOOT, (struct _VecXYZ*)&v);
        spawnSkidMark(&v, index * 2 + 1, &skidMarkParams);
    }
#else
    getCharacterPartPosition(index, PART_LEFT_FOOT, (struct _VecXYZ*)&v);
    spawnSkidMark(&v, index * 2, &skidMarkParams);
    getCharacterPartPosition(index, PART_RIGHT_FOOT, (struct _VecXYZ*)&v);
    spawnSkidMark(&v, index * 2 + 1, &skidMarkParams);
#endif
}

void setEffectTexture(void* texture) {
    effectTexture = texture;
}

void runAnimEffectOfType(s32 type, CharacterModel* obj, s32 b, s32 c, f32 frame) {
    if (type != ANIM_EFFECT_NONE) {
        animEffectHandlers[type](obj, b, c, frame);
    }
}

void runAnimEffect(CharacterModel* obj, s32 index, s32 surface, f32 frame) {
    s32 type;

    if (
#if VERSION >= VERSION_JP // the demos have no switch for these effects
        animEffectsEnabled != 0 &&
#endif
        index >= 0 && index < (s32)ARRAY_COUNT(animEffectTypes)) {
        type = (s8)animEffectTypes[index];
        if (type != ANIM_EFFECT_NONE) {
            animEffectHandlers[type](obj, index, surface, frame);
        }
    }
}

void resetEffectState(void) {
    effectTexture = NULL;
    peteyHitByPitchPending = 0;
    dryBonesHitByPitchPending = 0;
}
