#include "mssbTypes.h"
#include "Dolphin/vec.h"

#include "main/model/character_model.h"
#define HUGE_ANIM_OBJECT_T CharacterModel
#include "HugeAnimStruct.h"
#include "main/effects/dust.h"
#include "main/effects/particle_effects.h"
#include "C3/actor.h"
#include "C3/skinning.h"
#include "game/animation/character_anims.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "main/effects/frame_effect_hooks.h"
#include "main/effects/hand_foot_effects.h"
#include "C3/control.h"

// 0x80062BE4-0x80062F38: one translation unit by its .data run (docs/splits.md,
// 2026-11-21): small particle-effect front ends that skip when the stadium flag is set.
// 0x80062F38-0x80063028 joined by default rule (docs/splits.md, 2026-12-10): an actor
// bone callback and its installer, next to the bone-flip setup in setShyGuyMirrorBones.

RadialParticleParams flareBurstParams = {
    NULL, 24, 30, 25, 1,
    {8, 10}, {4000, 5000}, {10000, 12000},
    {30000, 40000}, {50000, 60000}, {100, 100}, {50000, 50000},
    0xFFFFFFFF,
};

// Bone ids to try for the burst position, in order of preference.
u16 flareBurstBones[8] = {7, 8, 4, 5, 6, NO_BONE};

s8 characterAnimEffectTypes[5][NUM_CHOOSABLE_CHARACTERS] = {
    {0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB},
    {0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB},
    {0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB},
    {0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB},
    {0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB,
     0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB},
};

void spawnFlareBurstAtPos(Vec* pos) {
    if (g_System.animationsFrozen != 1) {
        flareBurstParams.texture = effectTexture;
        spawnFlareBurst(pos, &flareBurstParams);
    }
}

void spawnFadingFlareAtPos(Vec* pos) {
    if (g_System.animationsFrozen != 1 && pos != NULL) {
        spawnFadingFlare(pos);
    }
}

static inline int boneSlot(CharacterModel* obj, int listIndex) {
    if (hugeAnimStruct.objectPtrs[obj->objIndex] != NULL) {
        return hugeAnimStruct.objectPtrs[obj->objIndex]->partBones[flareBurstBones[listIndex]];
    }
    return NO_BONE;
}

// Finds the first bone of flareBurstBones that the actor has; stops on the terminator if there is none.
static inline void findBurstBone(CharacterModel* obj, int* listIndex) {
    *listIndex = 0;
    while (flareBurstBones[*listIndex] != NO_BONE && boneSlot(obj, *listIndex) == NO_BONE) {
        (*listIndex)++;
    }
}

static inline void spawnBurstAtBone(CharacterModel* obj, int listIndex) {
    if (flareBurstBones[listIndex] != NO_BONE) {
        flareBurstParams.texture = effectTexture;
        spawnFlareBurstAtBone(flareBurstBones[listIndex], obj->objIndex, -1, &flareBurstParams);
    }
}

// Inline copy of spawnActorFlareBurst for flareBurstEffect.
static inline void spawnBoneBurst(CharacterModel* obj) {
    if (g_System.animationsFrozen != 1) {
        int listIndex;

        findBurstBone(obj, &listIndex);
        spawnBurstAtBone(obj, listIndex);
    }
}

void flareBurstEffect(CharacterModel* obj, s32 a, s32 b, f32 frame) {
    if (g_System.animationsFrozen != 1) {
        if (IS_ANIMATION_FRAME(frame, 0.5f)) {
            spawnBoneBurst(obj);
        }
        runAnimEventLoopHook((u8*)obj, a, b, frame);
    }
}

void spawnActorFlareBurst(CharacterModel* obj) {
    if (g_System.animationsFrozen != 1) {
        int listIndex;

        findBurstBone(obj, &listIndex);
        spawnBurstAtBone(obj, listIndex);
    }
}

void runCharacterAnimEffect(CharacterModel* obj, s32 a, s32 b, f32 frame) {
    s32 row = a - CHARACTER_ANIM_WALL_DROP;

    if (g_System.animationsFrozen != 1) {
        s8* base = characterAnimEffectTypes[row];

        runAnimEffectOfType(base[obj->charId], obj, a, b, frame);
    }
}

int setShyGuyMirrorBones(void* obj, Actor** actor) {
    sBone* bone;
    Actor* a = *actor;
    int i;

    for (i = 0; i < a->totalBones; i++) {
        bone = a->boneArray[i];

        switch (bone->boneID) {
        case 'A':
        case 'C':
        case 'E':
        case 'G':
        case 'I':
        case 'K':
            bone->mirrorTurnAxis = BONE_MIRROR_TURN_Y;
            break;
        }
    }
    return 0;
}

s32 magikoopaMirrorBoneCallback(sBone* bone, sBone* parentBone, MtxPtr local, f32 weight) {
    switch (bone->boneID) {
    case 'F':
        CTRLBlend(&parentBone->animationCtrl, &parentBone->blendFromCtrl, &parentBone->animationCtrl, weight);
        CTRLBuildMatrix_Flip(&parentBone->animationCtrl, local, 0);
        return TRUE;
#if VERSION >= VERSION_JP // the demos mirror only one of these bones
    case 'J':
        CTRLBlend(&parentBone->animationCtrl, &parentBone->blendFromCtrl, &parentBone->animationCtrl, weight);
        CTRLBuildMatrix_Flip(&parentBone->animationCtrl, local, 0);
        return TRUE;
    case 'L':
        CTRLBlend(&parentBone->animationCtrl, &parentBone->blendFromCtrl, &parentBone->animationCtrl, weight);
        CTRLBuildMatrix_Flip(&parentBone->animationCtrl, local, 0);
        return TRUE;
#endif
    }
    return FALSE;
}

int setMagikoopaMirrorCallback(void* obj, Actor** actor) {
    (*actor)->mirrorBoneCallback = magikoopaMirrorBoneCallback;
    return 0;
}
