#include "menus/system/menu_boot.h"

#include "Dolphin/pad.h"
#include "main/system/controller.h"
#include "main/team_management/roster_data.h"
#include "main/file/dvdsys.h"
#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "menus/system/yd_step.h"
#include "main/system/scene_task_list.h"
#include "main/frontend/game_set_up_step.h"
#include "menus/system/menu_screen.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/file/character_files.h"
#include "main/mcard/save.h"
#include "main/sound/sound_setup.h"
#include "main/system/controller_init.h"
#include "main/team_management/character_tables.h"
#include "static/menu_control.h"
#include "Dolphin/OS/OSUtil.h"
#include "musyx/musyx.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_menu_boot
#include "header_rep_data.h"

/* Commons. The tick is the object's first common, so mwld gives it the size of
 * both (4 + 0x1188) and puts the unreferenced block after that. */
u8 lbl_2_bss_C7D0[0x1188];
u32 menuRelBootStartTick;
static u8 lbl_2_bss_8[0x10];
static DrawingSceneStruct *stadiumLoadQueue;
static u8 lbl_2_bss_0[4];


AssetLoadInstructions rosterFileDescriptorMenus = { ASSET_DATA_CHARACTER_STATS_AND_LINEUPS };

// The step of menuRel_bootStep, in its task's own scratch space.
#define BOOT_STEP(node) (*(u16 *)&(node)->unk_14)

enum {
    BOOT_STEP_LOAD_SOUNDS = 0,
    BOOT_STEP_WAIT_SOUNDS = 1,
    BOOT_STEP_LOAD_ROSTERS = 2,
    BOOT_STEP_WAIT_ROSTERS = 3,
};

#define CURSOR_WRAP(x) ((x) % STADIUM_REQUEST_COUNT)

// .text:0x00000A14 size:0x5C mapped:0x8063FAA8
void menuRel_startInputTasks(void) {
    insertSceneTask(menuInput_latchTriggers, 0x1000);
    insertSceneTask(menuInput_clearLatchedTriggers, 0xF000);
    menuControlVariables->currentState = 0;
    menuControlVariables->currentScreen = MENU_SCREEN_NONE;
}

// .text:0x00000978 size:0x9C mapped:0x8063FA0C
void menuRel_startScreenDispatch(void) {
    u8 screen = g_System.menuEntry;

    insertSceneTask(currentScreenFunctionChooser, 0x2000);
    switch (screen) {
    case MENU_ENTRY_PROGRESSIVE_SCAN:
        changeScreenVariables(MENU_SCREEN_PROGRESSIVE_SCAN);
        break;
    case MENU_ENTRY_AFTER_MATCH:
        changeScreenVariables(MENU_SCREEN_AFTER_MATCH);
        break;
    case MENU_ENTRY_UNUSED_2:
        break;
    case MENU_ENTRY_AFTER_DEMO:
        changeScreenVariables(MENU_SCREEN_TITLE);
        break;
    case MENU_ENTRY_UNUSED_8:
        break;
    case MENU_ENTRY_BOOT:
        changeScreenVariables(MENU_SCREEN_TITLE);
        break;
    default:
        break;
    }
    g_System.menuEntry = MENU_ENTRY_AFTER_MATCH;
}

// .text:0x00000940 size:0x38 mapped:0x8063F9D4
void menuRel_waitForExit(void) {
    if (menuControlVariables->rel == MENU_REL_STEP_EXIT) {
        removeCurrentDrawingItem();
    }
}

// .text:0x00000794 size:0x1AC mapped:0x8063F828
void menuRel_mainStep(void) {
    DrawingSceneStruct *node = currentDrawingItem;

    switch (menuControlVariables->rel) {
    case MENU_REL_STEP_INIT:
        node->state = 0;
        menuRel_startInputTasks();
        insertSceneTask(menuRel_waitForExit, 0x100);
        menuControlVariables->rel++;
        break;
    case MENU_REL_STEP_STARTED:
        menuControlVariables->rel = MENU_REL_STEP_START_SCREENS;
        break;
    case MENU_REL_STEP_START_SCREENS:
        menuRel_startScreenDispatch();
        menuControlVariables->rel = MENU_REL_STEP_RUNNING;
        /* fall through */
    case MENU_REL_STEP_RUNNING:
        if (node->state == 0) {
            break;
        }
        menuControlVariables->rel = MENU_REL_STEP_EXIT;
        /* fall through */
    case MENU_REL_STEP_EXIT:
        node->currentDrawingItem->state = node->state;
        removeCurrentDrawingItem();
        break;
    default:
        break;
    }
}

// .text:0x00000708 size:0x8C mapped:0x8063F79C
void menuRel_init(void) {
    DrawingSceneStruct *node = currentDrawingItem;

    menuRandomSeed += OSGetTick();
    calcSaveFileSize();
    setStickDeadZone(0x10, 0x1E);
    menuControlVariables->rel = MENU_REL_STEP_INIT;
    BOOT_STEP(node) = BOOT_STEP_LOAD_SOUNDS;
    insertSceneTask(menuInput_updatePortInputs, 0x1000);
    currentDrawingItem->func = menuRel_bootStep;
}

#define PAD_OF_PLAYER(i) g_PadInput[Static_Stats_Tables.playerNumberByPort[i]]

// .text:0x00000664 size:0xA4 mapped:0x8063F6F8
void menuInput_updatePortInputs(void) {
    s32 i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (gameSetUpStep.preventCursorMovement[i] == 1 || Static_Stats_Tables.playerNumberByPort[i] == -1) {
            Static_Stats_Tables.controllerInputs[i].currentHeldInput = 0;
            Static_Stats_Tables.controllerInputs[i].newInput = 0;
            Static_Stats_Tables.controllerInputs[i].processedInput = 0;
        } else {
            Static_Stats_Tables.controllerInputs[i].currentHeldInput = PAD_OF_PLAYER(i).hold;
            Static_Stats_Tables.controllerInputs[i].newInput = PAD_OF_PLAYER(i).trg;
            Static_Stats_Tables.controllerInputs[i].processedInput = PAD_OF_PLAYER(i).rep;
        }
    }
}

// .text:0x00000554 size:0x110 mapped:0x8063F5E8
void menuRel_bootStep(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    u16 step = BOOT_STEP(node);

    switch (step) {
    case BOOT_STEP_LOAD_SOUNDS:
        menuRelBootStartTick = OSGetTick();
        startAudioFileLoaderTask(2, pushMenuSongsSoundGroup);
        BOOT_STEP(node) = BOOT_STEP_WAIT_SOUNDS;
        /* fall through */
    case BOOT_STEP_WAIT_SOUNDS:
        if (currentDrawingItem->state != 0) {
            sndVolume(0x7F, 0xA, 0xFF);
            BOOT_STEP(node) = BOOT_STEP_LOAD_ROSTERS;
        } else {
            break;
        }
        /* fall through */
    case BOOT_STEP_LOAD_ROSTERS:
        ARAMTransfer(&rosterFileDescriptorMenus, (s32)&Static_Stats_Tables, 1, 0);
        BOOT_STEP(node) = BOOT_STEP_WAIT_ROSTERS;
        break;
    case BOOT_STEP_WAIT_ROSTERS:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            node->func = menuRel_mainStep;
            stadiumLoadQueue = insertSceneTask(stadiumLoadQueue_update, 0x8000);
        }
        break;
    default:
        break;
    }
}

// .text:0x00000510 size:0x44 mapped:0x8063F5A4
u8 stadiumLoadQueue_pop(StadiumLoadQueueTask *queue) {
    u8 next;

    if (queue->readIndex == queue->writeIndex) {
        return 0;
    }
    next = CURSOR_WRAP(queue->readIndex + 1);
    queue->readIndex = next;
    return queue->requests[queue->readIndex];
}

// .text:0x000004C4 size:0x4C mapped:0x8063F558
s32 stadiumLoadQueue_push(StadiumLoadQueueTask *queue, u8 request) {
    u8 next = CURSOR_WRAP(queue->writeIndex + 1);

    if (next == queue->readIndex) {
        return 0;
    }
    queue->writeIndex = next;
    queue->requests[queue->writeIndex] = request;
    return 1;
}

// .text:0x00000374 size:0x150 mapped:0x8063F408
void stadiumLoadQueue_update(void) {
    StadiumLoadQueueTask *queue = (StadiumLoadQueueTask *)currentDrawingItem;
    u8 next;

    switch (queue->current) {
    case STADIUM_REQUEST_NONE:
        queue->current = stadiumLoadQueue_pop(queue);
        break;
    case STADIUM_REQUEST_LOAD:
        if (loadStadiumFileAsync(g_d_GameSettings.StadiumID, g_d_GameSettings.miniGameStadiumIndicator) == 0) {
            break;
        }
        next = stadiumLoadQueue_pop(queue);
        queue->current = next;
        if (next != STADIUM_REQUEST_UNLOAD) {
            break;
        }
        /* fall through */
    case STADIUM_REQUEST_UNLOAD:
        cancelStadiumFileLoad();
        queue->current = stadiumLoadQueue_pop(queue);
        break;
    default:
        break;
    }
}

// .text:0x00000328 size:0x4C mapped:0x8063F3BC
void stadiumLoadQueue_pushLoad(void) {
    stadiumLoadQueue_push((StadiumLoadQueueTask *)stadiumLoadQueue, STADIUM_REQUEST_LOAD);
}

// .text:0x000002DC size:0x4C mapped:0x8063F370
void stadiumLoadQueue_pushUnload(void) {
    stadiumLoadQueue_push((StadiumLoadQueueTask *)stadiumLoadQueue, STADIUM_REQUEST_UNLOAD);
}

// .text:0x000002D8 size:0x4 mapped:0x8063F36C
void fn_2_2D8(void) {
}

// .text:0x000001A8 size:0x130 mapped:0x8063F23C
s32 menuInput_getDirection(u8 port, u8 mode, u16 mask) {
    u16 value = 0;
    s32 result = MENU_DIRECTION_NONE;

    switch (mode) {
    case MENU_INPUT_HOLD:
        value = g_PadInput[port].hold;
        break;
    case MENU_INPUT_LATCHED:
        value = menuControlVariables->latchedTriggers[port];
        break;
    case MENU_INPUT_REPEAT:
        value = g_PadInput[port].rep;
        break;
    }
    value &= mask;
    if (mode == MENU_INPUT_LATCHED) {
        menuControlVariables->latchedPortsRead |= (1 << port);
    }
    if (value & PAD_BUTTON_A) {
        result = MENU_DIRECTION_A;
    } else if (value & PAD_BUTTON_B) {
        result = MENU_DIRECTION_B;
    } else if (value & PAD_BUTTON_UP) {
        result = MENU_DIRECTION_UP;
    } else if (value & PAD_BUTTON_DOWN) {
        result = MENU_DIRECTION_DOWN;
    } else if (value & PAD_BUTTON_LEFT) {
        result = MENU_DIRECTION_LEFT;
    } else if (value & PAD_BUTTON_RIGHT) {
        result = MENU_DIRECTION_RIGHT;
    } else if (value & PAD_TRIGGER_L) {
        result = MENU_DIRECTION_L;
    } else if (value & PAD_TRIGGER_R) {
        result = MENU_DIRECTION_R;
    }
    return result;
}

// .text:0x00000160 size:0x48 mapped:0x8063F1F4
void menuInput_latchTriggers(void) {
    MenuControl *control = menuControlVariables;

    control->latchedTriggers[0] |= g_PadInput[0].trg;
    menuControlVariables->latchedTriggers[1] |= g_PadInput[1].trg;
    menuControlVariables->latchedPortsRead = 0;
}

// .text:0x00000110 size:0x50 mapped:0x8063F1A4
void menuInput_clearLatchedTriggers(void) {
    u8 i;

    for (i = 0; i < 2; i++) {
        if (menuControlVariables->latchedPortsRead & (1 << i)) {
            menuControlVariables->latchedTriggers[i] = 0;
        }
    }
}
