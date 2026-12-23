#ifndef __GAME_STADIUM_STA_C3_H_
#define __GAME_STADIUM_STA_C3_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "game/ball/collision_primitives.h"
#include "game/stadium/stadium_framework.h"

struct _YoshiPlantObj;

void yoshiPark_updateAmbientSounds(void);
void yoshiPark_updatePropAnim(StadiumObject* obj);
void parkPlant_faceBall(struct _YoshiPlantObj* plant);
void parkPlant_ballHit(int idx, int collisionType, void* hit);
void parkPlant_setTexture(struct _YoshiPlantObj* plant);
void parkPlant_knockOutFielders(struct _YoshiPlantObj* plant);
void parkPlant_setAnim(struct _YoshiPlantObj* plant, u32 anim);
void parkPlant_updateAnim(struct _YoshiPlantObj* plant);
E(u8, BOOL) parkPlant_snapAtStillBall(struct _YoshiPlantObj* plant);
E(u8, BOOL) parkPlant_snapAtMovingBall(struct _YoshiPlantObj* plant);
E(u8, BOOL) parkPlant_updateSnap(struct _YoshiPlantObj* plant);
void parkPlant_updateShrink(struct _YoshiPlantObj* plant);
void parkPlant_updateStarSpit(struct _YoshiPlantObj* plant);
void parkPlant_updateSpit(struct _YoshiPlantObj* plant);
E(u8, BOOL) parkPlant_tryCatchBall(struct _YoshiPlantObj* plant);
void parkPlant_updateTracking(struct _YoshiPlantObj* plant);
void parkPlant_updatePopUp(struct _YoshiPlantObj* plant);
void parkPlant_checkForBall(struct _YoshiPlantObj* plant);
void parkPlant_update(struct _YoshiPlantObj* plant);
void parkPlant_setIdleAnim(struct _YoshiPlantObj* plant);
void parkPlant_resetScale(struct _YoshiPlantObj* plant);
void parkPlant_resetRotation(struct _YoshiPlantObj* plant);
void parkPlant_resetTransform(struct _YoshiPlantObj* plant);
void parkPlant_resetWithStar(struct _YoshiPlantObj* plant);
void parkPlant_reset(struct _YoshiPlantObj* plant);
void yoshiPark_calcMeshBounds(Mtx m, StadiumMeshData* mesh);
TriangleGroup* yoshiPark_getHazardTriangles(int offset, Mtx m);
void yoshiPark_buildPlantBoundingBoxes(s32* idx, s32* count);
void yoshiPark_buildBoundingBoxes(void);
void loadYoshiPark(void** files);
void parkPlant_setupShadowTev(void);
void parkPlant_drawShadows(void);

#endif // !__GAME_STADIUM_STA_C3_H_
