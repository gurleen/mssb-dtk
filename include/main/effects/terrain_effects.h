#ifndef __MAIN_EFFECTS_TERRAIN_EFFECTS_H_
#define __MAIN_EFFECTS_TERRAIN_EFFECTS_H_

#include "mssbTypes.h"
#include "Dolphin/vec.h"
#include "main/model/character_model.h"
#include "C3/actor.h"
#include "main/effects/particle_effects.h"

extern RadialParticleParams flareBurstParams;
void spawnFlareBurstAtPos(Vec* pos);
void spawnFadingFlareAtPos(Vec* pos);
void flareBurstEffect(CharacterModel* obj, s32 a, s32 b, f32 frame);
void spawnActorFlareBurst(CharacterModel* obj);
void runCharacterAnimEffect(CharacterModel* obj, s32 a, s32 b, f32 frame);
int setShyGuyMirrorBones(void* obj, Actor** actor);
int setMagikoopaMirrorCallback(void* obj, Actor** actor);

#endif // !__MAIN_EFFECTS_TERRAIN_EFFECTS_H_
