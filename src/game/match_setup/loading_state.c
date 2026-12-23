#include "game/match_setup/loading_state.h"
#include "main/file/hand_item_queue.h"
#define REP_HEADER_DATA_FN getRepHeaderData_loadingState
#include "header_rep_data.h"
#include "Dolphin/os.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/system/scene_task_list.h"
#include "main/model/model.h"
#include "game/stadium/stadium_draw.h"
#include "game/match_setup/match_loading.h"
#include "game/minigame/minigame_framework.h"
#include "game/camera/camera_script.h"
#include "game/stadium/stadium_framework.h"
#include "main/team_management/character_tables.h"
#include "HugeAnimStruct.h"
#include "game/animation/scene_fx.h"
#include "main/file/character_files.h"
#include "game/animation/scene_effects.h"


// Steps for manageLoadingState (node->state). Step 6 calls fn_3_BD7D8 and is left as a number.
typedef enum _STADIUM_LOAD_STATE {
    STADIUM_LOAD_STATE_READ_FILE = 0,
    STADIUM_LOAD_STATE_WAIT_FOR_FILE = 1,
    STADIUM_LOAD_STATE_LOAD_OBJECTS = 2,
    STADIUM_LOAD_STATE_WAIT_FOR_OBJECTS = 3,
    STADIUM_LOAD_STATE_REQUEST_SCENE_EFFECTS = 4,
    STADIUM_LOAD_STATE_WAIT_FOR_SCENE_EFFECTS = 5,
    STADIUM_LOAD_STATE_LOAD_CAMERA_MOTION = 7,
    STADIUM_LOAD_STATE_ALLOC_CAMERA_MOTION = 8,
    STADIUM_LOAD_STATE_DONE = 9, // the default case removes the task
} STADIUM_LOAD_STATE;

// Steps for manageStadiumLoading (node->state). Its step 4 is the finish, reached after the objects load or when they fail.
typedef enum _STADIUM_TASK_STATE {
    STADIUM_TASK_STATE_READ_FILE = 0,
    STADIUM_TASK_STATE_WAIT_FOR_FILE = 1,
    STADIUM_TASK_STATE_LOAD_OBJECTS = 2,
    STADIUM_TASK_STATE_WAIT_FOR_OBJECTS = 3,
    STADIUM_TASK_STATE_FINISH = 4, // the default case removes the task
} STADIUM_TASK_STATE;

void manageLoadingState(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    switch (node->state) {
    case STADIUM_LOAD_STATE_READ_FILE: {
        void* file;
        if (g_FileLoader.spare != NULL) {
            if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
                break;
            }
            file = ARAMTransfer(
                &StadiumFiles[g_d_GameSettings.StadiumID * STADIUM_VARIANT_COUNT + g_d_GameSettings.miniGameStadiumIndicator],
                0, 3, (s32)g_FileLoader.spare);
            *(void**)&node->unk_14 = file;
            hugeAnimStruct.stadiumFileHeader = file;
            OSReport("Sta %d-%d aram:%x -> mem:%x\n", g_d_GameSettings.StadiumID,
                     g_d_GameSettings.miniGameStadiumIndicator, g_FileLoader.spare, *(void**)&node->unk_14);
        } else {
            file = ARAMTransfer(
                &StadiumFiles[g_d_GameSettings.StadiumID * STADIUM_VARIANT_COUNT + g_d_GameSettings.miniGameStadiumIndicator],
                0, 0, 0);
            *(void**)&node->unk_14 = file;
            hugeAnimStruct.stadiumFileHeader = file;
        }
        node->state = STADIUM_LOAD_STATE_WAIT_FOR_FILE;
        break;
    }
    case STADIUM_LOAD_STATE_WAIT_FOR_FILE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            initStadiumFile(*(void**)&node->unk_14);
            node->state = STADIUM_LOAD_STATE_LOAD_OBJECTS;
            cancelStadiumFileLoad();
        }
        break;
    case STADIUM_LOAD_STATE_LOAD_OBJECTS:
        switch (loadStadiumObjects(g_d_GameSettings.StadiumID)) {
        case 1:
            node->state = STADIUM_LOAD_STATE_WAIT_FOR_OBJECTS;
            break;
        case -1:
            node->state = STADIUM_LOAD_STATE_REQUEST_SCENE_EFFECTS;
            break;
        }
        break;
    case STADIUM_LOAD_STATE_WAIT_FOR_OBJECTS:
        if (stadiumObjectCollision.objectsLoading == 0) {
            node->state = STADIUM_LOAD_STATE_REQUEST_SCENE_EFFECTS;
        }
        break;
    case STADIUM_LOAD_STATE_REQUEST_SCENE_EFFECTS:
        if (sceneFx_requestEffectFile()) {
            node->state = STADIUM_LOAD_STATE_WAIT_FOR_SCENE_EFFECTS;
        }
        break;
    case STADIUM_LOAD_STATE_WAIT_FOR_SCENE_EFFECTS:
        if (g_SceneEffects.hudLoaded == 0) {
            node->state = 6;
        }
        break;
    case 6:
        fn_3_BD7D8();
        node->state = STADIUM_LOAD_STATE_LOAD_CAMERA_MOTION;
        break;
    case STADIUM_LOAD_STATE_LOAD_CAMERA_MOTION:
        if (camScript_loadMotionFile()) {
            node->state = STADIUM_LOAD_STATE_ALLOC_CAMERA_MOTION;
        }
        break;
    case STADIUM_LOAD_STATE_ALLOC_CAMERA_MOTION:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            camScript_allocMotionBuffers();
            node->state = STADIUM_LOAD_STATE_DONE;
        }
        break;
    default:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        FrameCountOfEntireGame.loadingDone = TRUE;
        removeCurrentDrawingItem();
        break;
    }
}

void manageStadiumLoading(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    switch (node->state) {
    case STADIUM_TASK_STATE_READ_FILE:
        initStadiumLighting();
        hugeAnimStruct.stadiumFileHeader = ARAMTransfer(
            &StadiumFiles[g_d_GameSettings.StadiumID * STADIUM_VARIANT_COUNT + g_d_GameSettings.miniGameStadiumIndicator],
            0, 0, 0);
        node->state++;
        break;
    case STADIUM_TASK_STATE_WAIT_FOR_FILE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            initStadiumFile(hugeAnimStruct.stadiumFileHeader);
            node->state++;
        }
        break;
    case STADIUM_TASK_STATE_LOAD_OBJECTS:
        switch (loadStadiumObjects(g_d_GameSettings.StadiumID)) {
        case 1:
            node->state = STADIUM_TASK_STATE_WAIT_FOR_OBJECTS;
            break;
        case -1:
            node->state = STADIUM_TASK_STATE_FINISH;
            break;
        }
        break;
    case STADIUM_TASK_STATE_WAIT_FOR_OBJECTS:

        if (stadiumObjectCollision.objectsLoading == 0) {
            node->state++;
        }
        break;
    default:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        FrameCountOfEntireGame.loadingDone = TRUE;
        removeCurrentDrawingItem();
        break;
    }
}
