#ifndef __MENUS_SYSTEM_YD_STEP_H_
#define __MENUS_SYSTEM_YD_STEP_H_

#include "mssbTypes.h"
#include "main/system/scene_task_list.h"
#include "static/menu_control.h"

typedef MenuControl menuControlStruct;

int pushMenuSongsSoundGroup(u8* step);
void endStepWithState(s16 state);
void endStep(void);
void emptyStep(void);
void changeScreenVariables(u16 screen);

/* stadium-select cursor -> STADIUM_ID (menus .data 0x130C) */
void currentScreenFunctionChooser(void);
void removedStep(void);

#endif // !__MENUS_SYSTEM_YD_STEP_H_
