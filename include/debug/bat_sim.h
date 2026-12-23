#ifndef __DEBUG_BAT_SIM_H_
#define __DEBUG_BAT_SIM_H_

#include "mssbTypes.h"
#include "main/model/body_physics.h"
#include "debug/debug_camera.h"
#include "debug/debug_menu.h"

struct BatSimScene;

void batSim_controlCamera(DbgCam *cam, u32 hold, u32 trg, s32 unused, DbgCamInput *input);
void batSim_resetCamera(DbgCam *cam);
s32 batSim_toggleSimMode(DebugMenu *menu, u16 buttons);
s32 batSim_menuSelect(DebugMenu *menu, u16 buttons);
void batSim_openMenu(DebugMenu *menu, s32 level, const char *title);
void batSim_drawBat(struct BatSimScene *unused);
void batSim_step(void);
void batSim_initBat(RigidBody *bat);
void batSim_draw(struct BatSimScene *scene);
void batSim_handleInput(struct BatSimScene *scene);
void batSim_update(void);
void batSim_exit(void);
void batSim_init(void);

#endif // !__DEBUG_BAT_SIM_H_
