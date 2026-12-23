#include "mssbTypes.h"
#include "Dolphin/vec.h"
#include "main/effects/dust.h"
#include "main/effects/hand_foot_effects.h"
#include "main/model/character_model.h"
#include "main/effects/particle_effects.h"
#include "main/model/model.h"
#include "main/system/system_state.h"
#include "main/effects/foot_effect.h"
#include "main/system/main.h"

// 0x8004C5F8-0x8004C9FC: one translation unit by its literal pool and .data (docs/splits.md,
// 2026-11-21): the stadium-coloured footstep dust of one actor.

/* Dust for a walking step, a running step and a Ball Dash (a burst every update). */
ParticleBurstParams walkDustParams = { NULL, 4, 4, 40000, 10000, 10000, 60, 15, 110000, 102000, 0, 40, 12800000, 1000000, 0, 0, 0xFFFFFF00, 0, 75000, 0 };
ParticleBurstParams runDustParams = { NULL, 4, 7, 64999, 10000, 10000, 60, 15, 110000, 101000, 0, 40, 12800000, 3000000, 0, 0, 0xFFFFFF00, 0, 75000, 0 };
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
ParticleBurstParams ballDashDustParams = { NULL, 4, 3, 64999, 0, 10000, 30, 5, 129999, 104999, 0, 60, 12800000, 6000000, 0, 0, 0xFFFFFF00, 0, 75000, 0 };
#endif
/* Grass thrown up by a walking and a running step, on grass only. */
RotatingParticleParams walkGrassParams = { NULL, 29, 10, { 10, 12 }, { 15000, 20000 }, { -3000000, 3000000 }, { 35000, 40000 }, DEMO_VALUE(0, 500), 0xFFFFFFFF, 5, 10, 0, { 0, 3000000 }, { 0, 4500000 }, 1 };
RotatingParticleParams runGrassParams = { NULL, 29, 15, { 10, 20 }, { 20000, 21000 }, { -3000000, 3000000 }, { 40000, 45000 }, DEMO_VALUE(0, 500), 0xFFFFFFFF, 5, 10, 0, { 1000000, 3000000 }, { 1000000, 4500000 }, 1 };


#define SLIDE_COLOR(idx) \
    (((u8)surfaceDustColors[idx][0] << 24) | ((u8)surfaceDustColors[idx][1] << 16) | ((u8)surfaceDustColors[idx][2] << 8))

#define SLIDE_ANGLE(obj) ((s32)(0.5f + (1024.0f * (obj)->rotation.y) / 3.1415927f))

void spawnFootstepDust(CharacterModel* obj, int unused, u32 surface, f32 frame) {
    Vec dir;
    Vec pos;
    ParticleBurstParams* burst;
    RotatingParticleParams* grass;
    int isRunning;

    if (g_System.animationsFrozen == 1) {
        return;
    }

    dir.x = particleSin(SLIDE_ANGLE(obj));
    dir.z = particleCos(SLIDE_ANGLE(obj));
    dir.y = 0.0f;
    isRunning = obj->footFlags & 1;

    switch (surface) {
    case SURFACE_MARIO_GRASS:
    case SURFACE_PEACH_GRASS:
    case SURFACE_YOSHI_GRASS:
        if (isRunning) {
            grass = &runGrassParams;
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
            burst = obj->ballDashing != 0 ? &ballDashDustParams : &runDustParams;
#else
            burst = &runDustParams;
#endif
            burst->texture = effectTexture;
            burst->color = SLIDE_COLOR(surface);
        } else {
            grass = &walkGrassParams;
        }
        grass->texture = effectTexture;
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
        if (isRunning && obj->ballDashing != 0) {
            obj->ballDashing = 0;
            if (drawBufferIndex != 0) {
                getCharacterPartPosition(obj->objIndex, PART_LEFT_FOOT, (struct _VecXYZ*)&pos);
                pos.y = 0.0f;
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            } else {
                getCharacterPartPosition(obj->objIndex, PART_RIGHT_FOOT, (struct _VecXYZ*)&pos);
                pos.y = 0.0f;
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            }
        }
#endif
        if ((obj->footFlags & 0xA) == 2) {
            getCharacterPartPosition(obj->objIndex, PART_LEFT_FOOT, (struct _VecXYZ*)&pos);
            pos.y = 0.0f;
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
            if (isRunning && obj->ballDashing == 0) {
#else
            if (isRunning) {
#endif
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            }
            spawnRotatingParticles(&pos, &dir, grass);
        }
        if ((obj->footFlags & 0x14) == 4) {
            getCharacterPartPosition(obj->objIndex, PART_RIGHT_FOOT, (struct _VecXYZ*)&pos);
            pos.y = 0.0f;
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
            if (isRunning && obj->ballDashing == 0) {
#else
            if (isRunning) {
#endif
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            }
            spawnRotatingParticles(&pos, &dir, grass);
        }
        break;
    case SURFACE_PEACH_WATER:
    case SURFACE_DK_WATER:
        break;
    case SURFACE_MARIO_GROUND:
    case SURFACE_PEACH_GROUND:
    case SURFACE_CASTLE:
    case SURFACE_YOSHI_GROUND:
    case SURFACE_DK_GROUND:
    case SURFACE_WARIO_GROUND:
    case SURFACE_WARIO_GRASS:
    case SURFACE_TOY_FIELD:
        if (!isRunning) {
            burst = &walkDustParams;
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
        } else if (obj->ballDashing != 0) {
            burst = &ballDashDustParams;
#endif
        } else {
            burst = &runDustParams;
        }
        burst->texture = effectTexture;
        burst->color = SLIDE_COLOR(surface);
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
        if (isRunning && obj->ballDashing != 0) {
            obj->ballDashing = 0;
            if (drawBufferIndex != 0) {
                getCharacterPartPosition(obj->objIndex, PART_LEFT_FOOT, (struct _VecXYZ*)&pos);
                pos.y = 0.0f;
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            } else {
                getCharacterPartPosition(obj->objIndex, PART_RIGHT_FOOT, (struct _VecXYZ*)&pos);
                pos.y = 0.0f;
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            }
        } else {
#endif
            if ((obj->footFlags & 0xA) == 2) {
                getCharacterPartPosition(obj->objIndex, PART_LEFT_FOOT, (struct _VecXYZ*)&pos);
                pos.y = 0.0f;
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            }
            if ((obj->footFlags & 0x14) == 4) {
                getCharacterPartPosition(obj->objIndex, PART_RIGHT_FOOT, (struct _VecXYZ*)&pos);
                pos.y = 0.0f;
                spawnParticleBurst(&pos, &dir, burst, PARTICLE_GROUP_TYPE_BURST);
            }
#if VERSION >= VERSION_JP // the demos have no Ball Dash dust
        }
#endif
        break;
    }
}
