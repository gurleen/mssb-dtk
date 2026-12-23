#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/challenge/unlocks.h"
#include "menus/captain_select/captain_select_overlay.h"
#include "main/system/scene_task_list.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "game/challenge/challenge_state.h"
#include "main/frontend/game_set_up_step.h"
#include "main/team_management/orderchange.h"
#include "main/frontend/process_code_update.h"
#include "main/frontend/cursor_lock.h"
#include "game/match_setup/match_loading.h"
#include "menus/system/menu_screen.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/character_select/css_work.h"
#include "menus/character_select/scene_anim.h"
#include "menus/system/yd_step.h"
#include "main/frontend/character_select.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/menu_header.h"
#include "main/system/main.h"
#include "main/team_management/team_management.h"
#include "static/menu_control.h"
#include "menus/character_select/menu_cursors.h"

#define REP_HEADER_DATA_FN getRepHeaderData_menus_captain_select_overlay
#include "header_rep_data.h"


/* This unit's copy of the debug-menu text and tables (the same values as
 * DebugMenuText in menus/debug_menu_text.h). Kept as separate arrays, as in
 * team_select_ui.c, because the code below indexes captainIconIndexes_captainSelectOverlay on its own. */
static char debugBatOrder_captainSelectOverlay[2][0x20] = { "BAT FIRST", "BAT LAST" };
static char debugFlPc_captainSelectOverlay[2][0x20] = { "FL", "PC" };
static char debugHands_captainSelectOverlay[4][4] = { "RR", "RL", "LR", "LL" };
static char debugOffOn_captainSelectOverlay[2][0x20] = { "OFF", "ON" };
static char debugMenuItems_captainSelectOverlay[5][0x20] = {
    "SELECT DEBUG MENU", "HIDE CHARA SET", "STAR PLAYER SET", "KOOPA STA FLAG SET", "CHALLE LEVEL FREE SET",
};
static char debugPortLabels_captainSelectOverlay[8][0x20] = {
    "1P >", "COM1>", "2P >", "COM2>", "3P >", "COM3>", "4P >", "COM4>",
};
static u32 debugColors_captainSelectOverlay[8] = { 0xFF0F, 0x880F, 0x0FFF, 0x088F, 0xF0FF, 0x808F, 0xF00F, 0x800F };
static s16 captainCharIDs_captainSelectOverlay[] = { 0, 4, 10, 6, 2, 9, 1, 5, 11, 17, 3, 19 };
CHECK_ROWS(captainCharIDs_captainSelectOverlay, NUM_CAPTAINS);
static u8 captainIconIndexes_captainSelectOverlay[] = { 0, 2, 6, 8, 4, 10, 1, 3, 7, 5, 9, 11 };
CHECK_ROWS(captainIconIndexes_captainSelectOverlay, NUM_CAPTAINS);
static u8 captainStarIconFrames_captainSelectOverlay[16] = { 0, 0, 6, 2, 8, 4, 10, 5, 11, 3, 9, 1, 7, 0, 0, 0 };
/* Unreferenced; an identical copy is in teamselect.c. */
static u8 lbl_2_data_2AF24[40] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6, 0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8, 7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

// Rows of captainSelectOverlayLayout.
enum {
    REC_CAPTAIN_OVERLAY_ANIM = 0, // plays forward to show the overlay and back to hide it
    REC_CAPTAIN_ICON = 2,         // frame: the captain icon
    REC_ROSTER_PLAYER = 4,        // 4 + i: the roster player in slot i + 1 (8 records)
};

UIRecordDescriptor captainSelectOverlayLayout[13] = {
    UI_DESC(44, UI_DESC_PLAYING, 20, UI_NO_PARENT, 9, 0),  // REC_CAPTAIN_OVERLAY_ANIM
    UI_DESC(43, UI_DESC_STOPPED, 8, 0, 9, 0),
    UI_DESC(0, UI_DESC_STOPPED, 6, 0, 15, 10),  // REC_CAPTAIN_ICON
    UI_DESC(1, UI_DESC_STOPPED, 6, 0, 15, 9),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 8),  // REC_ROSTER_PLAYER
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 7),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 6),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 5),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 4),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 3),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 2),
    UI_DESC(25, UI_DESC_STOPPED, 6, 0, 9, 1),
    { UI_DESC_END },
};


static inline BOOL selectionFlagIs(int index, u8 value) {
    return (challengeSelectState[index] == value) ? TRUE : FALSE;
}

// .text:0x000738C8 size:0xCC
void captainSelect_startScreenTasks(void) {
    if (menuControlVariables->previousScreen == MENU_SCREEN_MAIN_MENU) {
        insertSceneTask(initMenuHeaderScene, 0);
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        menuNumber.screen = MENU_HEADER_CHALLENGE_CAPTAIN_SELECT;
        menuNumber.prevLabel = menuNumber.label;
        menuNumber.label = menuHeaderScreens[MENU_HEADER_CHALLENGE_CAPTAIN_SELECT].label;
        insertSceneTask(challengeCaptainGrid_init, 0x3000);
    } else {
        menuNumber.screen = MENU_HEADER_CAPTAIN_SELECT;
        menuNumber.prevLabel = menuNumber.label;
        menuNumber.label = menuHeaderScreens[MENU_HEADER_CAPTAIN_SELECT].label;
        insertSceneTask(captainGrid_init, 0x3000);
    }
}

// .text:0x00073758 size:0x170
void captainSelect_initOverlay(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    MenuScene *scene = (MenuScene *)node;
    int i;

    addGraphicsElementToScene(node, captainSelectOverlayLayout);
    for (i = 0; i < PLAYERS_PER_TEAM - 1; i++) {
        UI_RECORD(scene, REC_ROSTER_PLAYER + i)->frame = UI_FRAME(cursorPositions.roster.rosterCharID[0][1 + i]);
    }
    stadiumSelectFlags[STADIUM_SELECT_REMOVE_CAPTAIN_OVERLAY] = 0;
    currentDrawingItem->func = captainSelect_updateOverlay;
}

// .text:0x0007308C size:0x6CC
void captainSelect_updateOverlay(void) {
    MenuScene *scene = (MenuScene *)currentDrawingItem;

    switch (challengeSelectState[CHALLENGE_SELECT_STATE_INDEX]) {
    case CHALLENGE_CAPTAIN_SHOW:
        captainSelect_startOverlayShowAnim(scene);
        captainSelect_endOverlayShowAnim(scene);
        break;
    case CHALLENGE_CAPTAIN_HIDE:
        captainSelect_startOverlayHideAnim(scene);
        captainSelect_endOverlayHideAnim(scene);
        break;
    case CHALLENGE_CAPTAIN_CHANGE:
        captainSelect_startOverlayCaptainChangeAnim(scene);
        captainSelect_endOverlayCaptainChangeAnim();
        break;
    case CHALLENGE_CAPTAIN_EXIT:
        captainSelect_startOverlayExitAnim(scene);
        captainSelect_endOverlayExitAnim(scene);
        break;
    }
    if (stadiumSelectFlags[STADIUM_SELECT_REMOVE_CAPTAIN_OVERLAY]) {
        stadiumSelectFlags[STADIUM_SELECT_REMOVE_CAPTAIN_OVERLAY] = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct *)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x0007302C size:0x60
s32 captainSelect_getChallengeCaptainIndex(void) {
    s32 i;

    for (i = 0; i < (superstarUnlocked[UNLOCK_CHALLENGE_BOWSER] ? 6 : 5); i++) {
        if (Static_Stats_Tables.captainSelectedID[0] == challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][i]) {
            return i;
        }
    }
    return i;
}

// .text:0x00073028 size:0x4
void fn_2_73028(void) {
}

// .text:0x00072E54 size:0x1D4
void captainSelect_startOverlayShowAnim(MenuScene *scene) {
    s32 found = -1;
    s32 i;

    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_STARTED, 0)) {
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->frame = 0;
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 1)->frame = 0;
        UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        for (i = 0; i < CHALLENGE_CAPTAIN_COUNT; i++) {
            if (captainIDOrderedOnCapSS[i] == challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[0]]) {
                found = i;
                break;
            }
        }
        UI_RECORD(scene, REC_CAPTAIN_ICON)->frame = captainIconIndexes_captainSelectOverlay[found] << 18;
        for (i = 0; i < CHALLENGE_CAPTAIN_COUNT; i++) {
            if (captainIDOrderedOnCapSS[i] == mapCaptainCursorPositionToCharID[menuCursors.captain[0]]) {
                break;
            }
        }
        challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 1;
        challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 1;
    }
}

// .text:0x00072DDC size:0x78
void captainSelect_endOverlayShowAnim(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_PLAYING, 1)) {
        if ((stopUIRecordAtFrame(scene, REC_CAPTAIN_OVERLAY_ANIM, 25) ? TRUE : FALSE) == TRUE) {
            challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 0;
            challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 0;
            challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = 0;
        }
    }
}

// .text:0x00072D60 size:0x7C
void captainSelect_startOverlayHideAnim(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_STARTED, 0)) {
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->frame = UI_FRAME(25);
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 1)->frame = UI_FRAME(25);
        UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
        challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 1;
        challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 1;
    }
}

// .text:0x00072CB4 size:0xAC
void captainSelect_endOverlayHideAnim(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_PLAYING, 1)) {
        s32 ready = isAnimationDone(scene, REC_CAPTAIN_OVERLAY_ANIM, 0);

        ready += isAnimationDone(scene, 1, 0);
        if (ready == 2) {
            challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 0;
            challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 0;
            challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = 0;
            challengeSelectState[CHALLENGE_SELECT_REMOVE] = 1;
        }
    }
}

// .text:0x00072A88 size:0x22C
void captainSelect_startOverlayCaptainChangeAnim(MenuScene *scene) {
    s32 found = -1;
    s32 i;

    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_STARTED, 0)) {
        for (i = 0; i < CHALLENGE_CAPTAIN_COUNT; i++) {
            if (captainIDOrderedOnCapSS[i] == challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[0]]) {
                found = i;
                break;
            }
        }
        UI_RECORD(scene, REC_CAPTAIN_ICON)->frame = captainIconIndexes_captainSelectOverlay[found] << 18;
        UI_RECORD(scene, 3)->frame = captainIconIndexes_captainSelectOverlay[found] << 18;
        for (i = 0; i < PLAYERS_PER_TEAM - 1; i++) {
            UI_RECORD(scene, REC_ROSTER_PLAYER + i)->frame = UI_FRAME(cursorPositions.roster.rosterCharID[0][1 + i]);
        }
        challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 1;
        challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 1;
    }
}

// .text:0x00072A58 size:0x30
void captainSelect_endOverlayCaptainChangeAnim(void) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_PLAYING, 1)) {
        challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 0;
        challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 0;
        challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = 0;
    }
}

// .text:0x000729E0 size:0x78
void fn_2_729E0(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_STARTED, 0)) {
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->frame = UI_FRAME(25);
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 1)->frame = UI_FRAME(25);
        UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 1;
        challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 1;
    }
}

// .text:0x0007293C size:0xA4
void fn_2_7293C(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_PLAYING, 1)) {
        s32 ready = isAnimationDone(scene, REC_CAPTAIN_OVERLAY_ANIM, 25);

        ready += isAnimationDone(scene, 1, 25);
        if (ready == 2) {
            challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 0;
            challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 0;
            challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = 0;
        }
    }
}

// .text:0x000728C0 size:0x7C
void captainSelect_startOverlayExitAnim(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_STARTED, 0)) {
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->frame = UI_FRAME(25);
        UI_RECORD(scene, REC_CAPTAIN_OVERLAY_ANIM)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 1)->frame = UI_FRAME(25);
        UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
        challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 1;
        challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 1;
    }
}

// .text:0x00072814 size:0xAC
void captainSelect_endOverlayExitAnim(MenuScene *scene) {
    if (selectionFlagIs(CHALLENGE_SELECT_ANIM_PLAYING, 1)) {
        s32 ready = isAnimationDone(scene, REC_CAPTAIN_OVERLAY_ANIM, 0);

        ready += isAnimationDone(scene, 1, 0);
        if (ready == 2) {
            challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] = 0;
            challengeSelectState[CHALLENGE_SELECT_ANIM_STARTED] = 0;
            challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = 0;
            challengeSelectState[CHALLENGE_SELECT_REMOVE] = 1;
        }
    }
}
