#ifndef __GAME_STADIUM_STA_C6_H_
#define __GAME_STADIUM_STA_C6_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "game/ball/collision_primitives.h"

int toyField_getOnlyHitPanel(void);
BOOL toyField_areAllPanelsHit(void);
struct _StadiumObject;
void toyField_loopAnim20To340(struct _StadiumObject* obj);
void toyField_loopAnim60To420(struct _StadiumObject* obj);
struct _ToyFieldObj;
void toyField_updatePanelMatrices(struct _ToyFieldObj* obj);
void toyField_blendPanelColor(struct _ToyFieldObj* obj, f32 t);
struct DODisplayObj;
int toyField_getColorSize(struct DODisplayObj* dispObj);
void toyField_unpackColor(u8* out, u8 formatBits, void* src);
void toyField_writePanelColors(struct _ToyFieldObj* obj);
void toyField_pickOtherColor(struct _ToyFieldObj* obj);
u8* toyField_pickRandomColor(void);
void toyField_resetPanelColor(struct _ToyFieldObj* obj);
void toyField_setPanelTevMode(struct _ToyFieldObj* obj);
void toyField_restoreBaseNodes(struct _StadiumObject* obj);
void toyField_hideEmptyBaseNodes(struct _StadiumObject* obj);
void toyField_restorePanelLightNodes(struct _StadiumObject* obj);
void toyField_hideUnhitPanelLightNodes(struct _StadiumObject* obj);
void toyField_resetHitPanels(void);
void toyField_drawPropOverlay(struct _StadiumObject* object);
void toyField_updateProp(struct _StadiumObject* obj);
void toyField_drawPanel_unused(struct _StadiumObject* object);
void toyField_drawPanel(struct _StadiumObject* object);
void toyField_confirmTouchedPanel(void);
void toyField_onPanelTouched(int idx, int collisionType, void* hit);
struct _StadiumDrawOrder;
void toyField_orderObjects(Mtx view, struct _StadiumDrawOrder* order);
void toyField_preUpdate(void);
TriangleGroup* toyField_getHazardTriangles(int objIdx, Mtx mtx);
void toyField_buildBoundingBoxes(void);
void toyField_setObjectCallbacks(struct _StadiumObject* obj);
E(u8, BOOL) toyField_placeObjects(void** files, u32* ids);
BOOL toyField_reloadLayout(void);
void loadToyField(void** files);

#endif // !__GAME_STADIUM_STA_C6_H_
