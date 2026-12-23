#include "menus/system/after_match.h"
#include "menus/system/menu_screen.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_challenge_file_select
#include "header_rep_data.h"
#include "menus/system/debug_menu_text.h"
#include "menus/system/menu_work_buffer.h"
#include "static/menu_control.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/challenge/challenge_state.h"
#include "musyx/musyx.h"
#include "Dolphin/gx.h"
#include "main/ui/scene_transition.h"
#include "main/system/scene_task_list.h"
#include "main/file/assets.h"
#include "menus/challenge/challenge_work.h"
#include "menus/challenge/challenge_common.h"
#include "menus/system/model_state_reset.h"
#include "menus/system/yd_step.h"

// The scene task of afterMatch_drawTask.
typedef struct {
    /* 0x00 */ u8 _pad00[0xC];
    /* 0x0C */ DrawingSceneStruct *scene;
    /* 0x10 */ u8 _pad10[0x14 - 0x10];
    /* 0x14 */ s16 timer; // only the demos' fn_2_1A608 uses it
    /* 0x16 */ u8 _pad16[0x28 - 0x16];
    /* 0x28 */ s8 step;
} AfterMatchTask;

enum {
    AFTER_MATCH_STEP_RESET = 0,
    AFTER_MATCH_STEP_FADE_IN = 1,
    AFTER_MATCH_STEP_UNUSED = 2,
    AFTER_MATCH_STEP_DONE = 4,
};

enum {
    DRAW_STEP_START = 0,
    DRAW_STEP_WAIT_SCENE = 1,
    DRAW_STEP_WAIT_A = 2,
    DRAW_STEP_WAIT_EXIT = 3,
    DRAW_STEP_FINISH = 4,
};

static int afterMatchStep;


DebugMenuText debugMenuText_afterMatch = {
    { "BAT FIRST", "BAT LAST" },
    "FL",
    "PC",
    { "RR", "RL", "LR", "LL" },
    { "OFF", "ON" },
    { "SELECT DEBUG MENU", "HIDE CHARA SET", "STAR PLAYER SET", "KOOPA STA FLAG SET", "CHALLE LEVEL FREE SET" },
    { "1P >", "COM1>", "2P >", "COM2>", "3P >", "COM3>", "4P >", "COM4>" },
    { 0x0000FF0F, 0x0000880F, 0x00000FFF, 0x0000088F, 0x0000F0FF, 0x0000808F, 0x0000F00F, 0x0000800F },
    { 0, 4, 10, 6, 2, 9, 1, 5, 11, 17, 3, 19 },
    { 0, 2, 6, 8, 4, 10, 1, 3, 7, 5, 9, 11 },
    { 0, 0, 6, 2, 8, 4, 10, 5, 11, 3, 9, 1, 7, 0, 0, 0 },
};

GXColor afterMatchClearColor = { 0, 0, 0, 0 };
#if VERSION <= VERSION_JP
/* Nothing reads these two file records. */
u32 lbl_2_data_2E78[8] = { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP, ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS };
#endif

// .text:0x0001A420 size:0xA8 mapped:0x806594B4
BOOL challenge_applyResultAndCheckCleared(void) {
    BOOL cleared = FALSE;

    if (menuControlPtr->sceneMode == CHALLENGE_SCENE_MATCH) { // a match, not a minigame or toy field
        challenge_applyCaptainMatchResult();
        if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
            if (challengeState->captain == CHALLENGE_CAPTAIN_BOWSER) {
                if (challenge_isBowserCampaignComplete() != 0) {
                    cleared = TRUE;
                }
            } else if (challengeState->captainsBeatenBits & 0x20) {
                cleared = TRUE;
            }
        }
    }
    return (u8)(cleared != 0);
}

#if VERSION < VERSION_JP // only the demos have this task: it waits ten seconds and ends. Nothing starts it
void fn_2_1A608(void) {
    AfterMatchTask *task = (AfterMatchTask *)currentDrawingItem;
    s32 i;

    switch (task->step) {
    case 0:
        task->step = 1;
        task->timer = 600;
        break;
    case 1:
        if (task->timer-- == 0) {
            task->step = 2;
        }
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        }
        break;
    case 2:
        removeCurrentDrawingItem();
        task->step = 0;
        break;
    }
}
#endif

// .text:0x0001A2AC size:0x174 mapped:0x80659340
void afterMatch_drawTask(void) {
    AfterMatchTask *task = (AfterMatchTask *)currentDrawingItem;

    switch (task->step) {
    case DRAW_STEP_START:
        menuWork->aPressed = FALSE;
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        task->step = DRAW_STEP_WAIT_SCENE;
        break;
    case DRAW_STEP_WAIT_SCENE:
        if (sceneTransition.done != 0) {
            task->step = DRAW_STEP_WAIT_A;
        }
        break;
    case DRAW_STEP_WAIT_A:
        if (g_PadInput[menuWork->activePort].trg & INPUT_BUTTON_A) {
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            task->step = DRAW_STEP_WAIT_EXIT;
        }
        break;
    case DRAW_STEP_WAIT_EXIT:
        if (sceneTransition.covered != 0) {
            task->step = DRAW_STEP_FINISH;
        }
        break;
    case DRAW_STEP_FINISH:
        task->scene->state = 1;
        removeCurrentDrawingItem();
        task->step = DRAW_STEP_START;
        break;
    }
    if (menuWork->skipEvent == 1) {
        currentDrawingItem->currentDrawingItem->state = 1;
        removeCurrentDrawingItem();
        task->step = DRAW_STEP_START;
    }
}

// .text:0x0001A1B4 size:0xF8 mapped:0x80659248
void afterMatchScreen(void) {
    DrawingSceneStruct *item = currentDrawingItem;

    switch (afterMatchStep) {
    case AFTER_MATCH_STEP_RESET:
        clearModelState();
        item->state = 0;
        GXSetCopyClear(afterMatchClearColor, 0xFFFFFF);
        afterMatchStep = AFTER_MATCH_STEP_FADE_IN;
        break;
    case AFTER_MATCH_STEP_FADE_IN:
        sndVolume(0x7F, 0xA, 0xFF);
        afterMatchStep = AFTER_MATCH_STEP_DONE;
        break;
    case AFTER_MATCH_STEP_UNUSED: // nothing sets it
        afterMatchStep = AFTER_MATCH_STEP_DONE;
        break;
    case AFTER_MATCH_STEP_DONE:
        changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            changeScreenVariables(MENU_SCREEN_MAIN_MENU);
        } else {
            changeScreenVariables(MENU_SCREEN_CHALLENGE);
        }
        break;
    }
}
