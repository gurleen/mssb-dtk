#ifndef __GAME_STADIUM_STA_C1_H_
#define __GAME_STADIUM_STA_C1_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "game/ball/collision_primitives.h"
#include "game/stadium/stadium_framework.h"
#include "main/graphics/camera_projection.h"

struct _CastleLightningDraw;
struct _CastleObj;
struct _HazardParticle;
struct _HazardParticleGroup;

void castleLightning_stop(void);
void castleLightning_start(int textures);
void castleLightning_strike(void);
void castleLightning_draw(struct _CastleLightningDraw* slot);
void castleLightning_queueDraw(void);
void bowserCastle_drawModelShadow(StadiumModel* model, Mtx m);
void bowserCastle_drawShadows(void);
void castleLightning_updateFlash(void);
void castleLightning_updateTimer(void);
void bowserCastle_requestCleanup(void);
void castleFlame_keepSpawned(void);
E(u8, BOOL) castleFlame_isOnScreen(Vec p, f32 w, f32 h);
void castleFlame_respawnParticle(struct _HazardParticle* p, struct _HazardParticleGroup* flame);
void castleFlame_updateParticle(struct _HazardParticle* p);
BOOL castleFlame_update(struct _HazardParticleGroup* emitter);
void castleFlame_init(struct _HazardParticleGroup* handle, u8 idx);
void castleFlame_spawnAll(void);
void thwomp_screenShake(camera_803c639c_s* cam);
void castleHitMarker_update(void);
void castleHitMarker_setScreenPos(Vec* p, int idx);
void bowserCastle_animateMorphingLava(StadiumObject* obj);
void bowserCastle_animateLava(StadiumObject* obj);
void castleStarPad_setTexture(StadiumObject* obj);
void castleStarPad_ballHit(int offset, int collisionType, void* hit);
void bowserCastle_buildStarPadBoundingBoxes(s32* idx, s32* count);
void castleFireball_initExplosion(struct _HazardParticleGroup* handle, StadiumObject* obj);
BOOL castleFireball_updateExplosion(struct _HazardParticleGroup* emitter);
void castleFireball_initUpwardExplosion(struct _HazardParticleGroup* handle, Vec pos);
void castleFireball_setupTrailGX(void);
void castleFireball_drawTrailLayer(struct _HazardParticleGroup* emitter, u8 group);
BOOL castleFireball_updateTrail(struct _HazardParticleGroup* handle);
void castleFireball_initTrail(struct _HazardParticleGroup* handle, StadiumObject* obj);
void castleFireball_postDraw(StadiumObject* obj);
void castleFireball_preDraw(StadiumObject* obj);
void castleFireball_explode(s32 objIndex);
E(u8, BOOL) castleFireball_checkFielderHit(struct _CastleObj* fire);
void castleFireball_updateFielderHits(void);
E(u8, BOOL) castleFireball_checkBallHit(StadiumObject* obj);
void castleFireball_update(struct _CastleObj* fire);
void bowserCastle_buildFireballBoundingBoxes(s32* idx, s32* count);
void thwomp_setFaceTexture(StadiumObject* obj);
void thwomp_ballHit(int idx, int collisionType, void* hit);
BOOL thwomp_updateSmoke(struct _HazardParticleGroup* smoke);
void thwomp_initSmoke(struct _HazardParticleGroup* handle, StadiumObject* obj);
void thwomp_slamControl(struct _CastleObj* thwomp);
void bowserCastle_buildThwompBoundingBoxes(s32* idx, s32* count);
TriangleGroup* bowserCastle_getHazardTriangles(int offset, Mtx m);
void bowserCastle_buildBoundingBoxes(void);
void loadBowserCastle(void** files);

#endif // !__GAME_STADIUM_STA_C1_H_
