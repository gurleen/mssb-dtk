#ifndef __GAME_STADIUM_STA_C4_H_
#define __GAME_STADIUM_STA_C4_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"

struct _GardenSprayParticle;
struct _GardenSprayEmitter;
struct _GardenBlockObj;
struct _StadiumObject;
struct TextureBody;

void peachGarden_requestCleanup(void);
void peachGarden_updateFountainSound(void);
void peachGarden_resetSprayParticle(struct _GardenSprayParticle* p);
BOOL peachGarden_updateFountainSpray(struct _GardenSprayEmitter* emitter);
void peachGarden_initFountainSpray(struct _GardenSprayEmitter* emitter);
void peachGarden_spawnFountainSpray(void);
void peachGarden_disableZWrite(void);
void fn_3_F8B30(void);
void peachGarden_setupFountainWarp(struct _StadiumObject* obj);
void peachGarden_updateFountain(struct _GardenBlockObj* obj);
void peachGarden_initNoiseTexture(void);
void peachGarden_updateHitFx(void);
void peachGarden_placeHitFx(Vec* pos, int idx);
void peachGarden_playBlockHitEffects(struct _GardenBlockObj* obj);
void peachGarden_restoreDepthFade(void);
void peachGarden_updateBlockKnock(void);
void peachGarden_startBlockKnock(int idx, void* hit);
void peachGarden_onHitNoteBlock(int idx, int collisionType, void* hit);
void peachGarden_onHitUsedBlock(int idx, int collisionType, void* hit);
void peachGarden_onHitMysteryBlock(int idx, int collisionType, void* hit);
void peachGarden_updateDebris(struct _GardenBlockObj* debris);
void peachGarden_onHitBrickBlock(int idx, int collisionType, void* hit);
void peachGarden_buildBoundingBoxes(void);
void loadPeachGarden(void** files);
void peachGarden_drawFountainPool(void* view);
void peachGarden_loadTexture(struct TextureBody* info);
void peachGarden_preUpdate(void);

#endif // !__GAME_STADIUM_STA_C4_H_
