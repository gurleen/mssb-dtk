#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "C3/control.h"
#include "main/effects/dust.h"
#include "main/effects/particle_effects.h"
#include "main/model/character_model.h"
#include "main/model/model.h"
#include "main/system/system_state.h"
#include "main/effects/hand_foot_effects.h"

// 0x8004BEB0-0x8004C094: one translation unit by its literal pool and .data (docs/splits.md,
// 2026-11-21): the flames and smoke on a burning character, during a per-character
// range of animation frames.

/* Offsets are in units of 1/100000. */

typedef struct EffectOffset {
    s32 x;
    s32 y;
    s32 z;
} EffectOffset; // fixed point, divided by 100000


ParticleBurstParams onFireFireParams = {
    NULL, 7, 3, 100000, 30000, 10000, 12, 8, 110000, 50000, 0, 60, 4500000, 20000000, 0, 2000000, 0xFFFFFF00, 0, 75000, 0,
};
ParticleBurstParams onFireSubFireParams = {
    NULL, 7, 10, 18000, 20000, 60000, 12, 6, 109000, 101000, 0, 60, 4500000, 9400000, -1000000, 4500000, 0xFFFFFF00, 0, 75000, 0,
};
ParticleBurstParams onFireSmokeParams = {
    NULL, 4, 1, 60000, 10000, 50000, 30, 8, 104000, 105999, 0, 90, 12800000, 10000000, 1000000, 6000000, 0x3C3C3C00, 0, 75000, 0,
};
ParticleBurstParams* onFireParams[3] = { &onFireFireParams, &onFireSubFireParams, &onFireSmokeParams };

DECL_SECT(".data") struct {
    EffectOffset offset[NUM_CHOOSABLE_CHARACTERS];
    s32 _pad;
} onFireOffsets = { 0 };

void spawnOnFireEffect(CharacterModel* obj, s32 a, s32 b, f32 frame) {
    Control ctrl;
    Mtx m;
    Vec offset;
    Vec dir;
    s32 character;
    EffectOffset* entry;
    void* texture;

    if (g_System.animationsFrozen == 1) {
        return;
    }
    character = obj->charId;
    if (frame < (f32)onFireStartFrames[character] || frame > (f32)onFireEndFrames[character]) {
        return;
    }
    offset.x = (f32)onFireOffsets.offset[character].x / FIXED_POINT_SCALE;
    entry = &onFireOffsets.offset[obj->charId];
    offset.y = (f32)entry->y / FIXED_POINT_SCALE;
    offset.z = (f32)entry->z / FIXED_POINT_SCALE;
    getAnimationCollisionOffset(obj->objIndex, 4, &offset);
    ctrl.type = 0;
    CTRLSetRotation(&ctrl, obj->rotation.x, obj->rotation.y, obj->rotation.z);
    CTRLBuildMatrix(&ctrl, m);
    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = 1.0f;
    PSMTXMultVec(m, &dir, &dir);
    texture = effectTexture;
    onFireParams[2]->texture = texture;
    onFireParams[1]->texture = texture;
    onFireParams[0]->texture = texture;
    spawnParticleBurst(&offset, &dir, onFireParams[0], PARTICLE_GROUP_TYPE_BURST);
    spawnParticleBurst(&offset, &dir, onFireParams[1], PARTICLE_GROUP_TYPE_BURST);
    spawnParticleBurst(&offset, &dir, onFireParams[2], PARTICLE_GROUP_TYPE_BURST);
}
