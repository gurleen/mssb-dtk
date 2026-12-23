#ifndef __DEBUG_TEST_SCENES_H_
#define __DEBUG_TEST_SCENES_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/GX/GXTexture.h"
#include "main/system/sub.h"
#include "main/model/actor_object.h"
#include "main/model/body_physics.h"
#include "debug/debug_camera.h"

struct RopeTestNode;
struct ChainTestScene;
struct TexTestScene;

void tileAnim_copyTiles(TextureBody *src, TextureBody *dst, u8 *map, s32 w, s32 h);
void tileAnim_draw(void *arg0);
void spriteView_init(void);
void tileAnim_update(void);
void tileAnim_setup(void);
void tileAnim_load(void);
f32 stepClampedValue(u16 hold, BOOL negative, f32 value, f32 fineStep, f32 step, f32 bigStep, f32 min, f32 max);
void bodySim_applyForce(void);
void bodySim_setForceZ(f32 arg0);
void bodySim_setForceY(f32 arg0);
void bodySim_setForceX(f32 arg0);
void bodySim_setForcePoint(f32 arg0);
f32 bodySim_getForceZ(void);
f32 bodySim_getForceY(void);
f32 bodySim_getForceX(void);
f32 bodySim_getForcePoint(void);
void bodySim_drawForceParams(s16 row);
s32 bodySim_editForce(s32 row, u16 hold, u32 trg, u16 rep);
void fn_1_1E28C(void);
s32 bodySim_editSpin(s32 row, u16 hold, u32 trg, u16 rep);
void bodySim_drawRod(RigidBody *rod);
void bodySim_drawModeParams(s32 arg0);
s16 bodySim_handleMenu(s16 row, u16 hold, u16 trg, u16 rep);
void bodySim_draw(void);
void testMenu_updateBodySim(void);
void bodySim_reset(RigidBody *rod);
void testMenu_initBodySim(void);
void texTest_editFullScreen(struct TexTestScene *item);
void texTest_drawFullScreen(struct TexTestScene *item);
void texTest_drawTiles(struct TexTestScene *item);
void texTest_editTiles(struct TexTestScene *item);
void texTest_load(void);
void texTest_update(void);
void texTest_init(void);
s32 texTest_initTexObj(TextureBody *tex, GXTexObj *texObj, GXTlutObj *tlutObj, u32 tlutName);
void texTest_setupTevStages(struct TexTestScene *scene, u32 *entries);
void texTest_setupVtxFormat(void);
void texTest_setupProjection(void);
void chainTest_drawLinks(RopeNode *nodes, s32 linkCount, Mtx view);
void chainTest_loadTask(void);
void chainTest_startLoad(void);
void chainTest_setupModel(struct ChainTestScene *scene);
void chainTest_loadModel(void);
void chainTest_drawGrid(void);
void chainTest_resetRope(struct ChainTestScene *scene);
void chainTest_drawLines(struct ChainTestScene *scene);
void chainTest_update(void);
void chainTest_editUpdate(void);
void chainTest_waitLoad(void);
void chainTest_init(void);
BOOL chainTest_editParams(struct ChainTestScene *scene);
void chainTest_setDefaults(struct ChainTestScene *scene);
void waveTest_stepHeights(s32 n, s32 m, f32 *dst, f32 *src, f32 *other);
s32 waveTest_buildVisibleGrid(Mtx44 proj, Mtx view, s32 cols, s32 rows, f32 nearZ, f32 farZ);
void waveTest_draw(f32 maxHeight, f32 minHeight, s32 arg0, s32 arg1, s32 cols, s32 rows);
void testScenes_initCamera(Mtx44 m, Vec *eye, Vec *target);
void waveTest_update(void);
void waveTest_init(void);
void testMenu_select(void);
void testMenu_init(void);
void ropeTest_step(void);
void ropeTest_draw(s32 count);
void ropeTest_applyParams(void);
void ropeTest_calcForces(struct RopeTestNode *nodes, s32 count, Vec *force, f32 stiffness, f32 damping, f32 restLength, f32 drag);
void ropeTest_update(void);
void ropeTest_init(void);
void spriteView_update(void);
void spriteView_spriteTask(void);
void spriteView_loadFile(void);
void spriteView_selectFile(void);
void ropeTest_setupDraw(void);

#endif // !__DEBUG_TEST_SCENES_H_
