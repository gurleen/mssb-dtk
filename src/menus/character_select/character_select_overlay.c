#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/challenge/unlocks.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/character_select/css_work.h"
#include "menus/character_select/scene_anim.h"
#include "main/system/scene_task_list.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "game/challenge/challenge_state.h"
#include "main/frontend/game_set_up_step.h"
#include "main/team_management/orderchange.h"
#include "main/frontend/process_code_update.h"
#include "main/frontend/cursor_lock.h"
#include "menus/system/debug_menu_text.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/challenge/challenge_work.h"
#include "game/match_setup/match_loading.h"
#include "main/file/assets.h"
#include "main/frontend/menu_header.h"
#include "main/frontend/character_select.h"
#include "main/frontend/mb_subfunc.h"
#include "menus/challenge/challenge_map_actors.h"
#include "menus/character_select/team_select_ui.h"
#include "menus/character_select/menu_cursors.h"

// The cast through u8 * is needed for a match: plain challengeState gives other code.
#define CHALLENGE ((ChallengeState *)(u8 *)challengeState)
#define REP_HEADER_DATA_FN getRepHeaderData_menus_character_select_overlay
#include "header_rep_data.h"


DebugMenuText debugMenuText_characterSelectOverlay = {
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

char debugPlayTypes_characterSelectOverlay[8][0x20] = {
    "BATTING", "DEFENCE", "RUN", "FALL", "BATTING_2", "DEFENCE_2", "RUN_2", "FALL_2",
};

char debugInningCounts_characterSelectOverlay[5][0x20] = {
    "ONE   INNING", "THREE INNING", "FIVE  INNING", "SEVEN INNING", "NINE  INNING",
};

char debugSettingOffOn_characterSelectOverlay[2][0x20] = {
    "OFF", "ON",
};

char debugManualAuto_characterSelectOverlay[2][0x20] = {
    "MANUAL", "AUTO",
};

char debugNoYes_characterSelectOverlay[2][0x20] = {
    "NO", "YES",
};

char debugNormalEasy_characterSelectOverlay[2][0x20] = {
    "NORMAL", "EASY",
};

char debugFirstLast_characterSelectOverlay[2][0x8] = {
    "FIRST", "LAST",
};

char debugDifficulties_characterSelectOverlay[4][0x20] = {
    "EASY      MODE", "NORMAL    MODE", "HARD      MODE", "VERY HARD MODE",
};

/* Unreferenced; an identical copy is in teamselect.c. */
MatchFileDescriptor MenuCommonTexFiles_characterSelectOverlay[16] = {
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
    { ASSET_TEX_HELP_TEXT_PAGES },
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
    { ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS },
    { ASSET_TEX_TEAM_NAME_LOGOS_MARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_LUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_PEACH },
    { ASSET_TEX_TEAM_NAME_LOGOS_DAISY },
    { ASSET_TEX_TEAM_NAME_LOGOS_YOSHI },
    { ASSET_TEX_TEAM_NAME_LOGOS_BIRDO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR },
};
#if VERSION <= VERSION_JP
/* Unused. */
static MatchFileDescriptor lbl_2_data_2AA34_GYQJ01[1] = {
    { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP },
};
#endif

/* Unreferenced; an identical copy is in teamselect.c. */
u8 lbl_2_data_2AAB4[0x28] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6, 0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8, 7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

#define OVERLAY_RECORD(handle) ((handle) - (VERSION < VERSION_JP)) // the demos have no record 1

UIRecordDescriptor cssOverlayLayout[OVERLAY_RECORD(12)] = {
    UI_DESC(47, UI_DESC_STOPPED, 2, UI_NO_PARENT, 9, 0),
#if VERSION >= VERSION_JP // the demos do not have this record
    UI_DESC(52, UI_DESC_PLAYING, 5, UI_NO_PARENT, 9, 0),
#endif
    UI_DESC(51, UI_DESC_STOPPED, 2, 0, 9, 0),
    UI_DESC(49, UI_DESC_STOPPED, 2, 0, 9, 1),
    UI_DESC(49, UI_DESC_STOPPED, 2, 0, 9, 2),
    UI_DESC(49, UI_DESC_STOPPED, 2, 0, 9, 3),
    UI_DESC(49, UI_DESC_STOPPED, 2, 0, 9, 4),
    UI_DESC(46, UI_DESC_STOPPED, 2, 0, 9, 5),
    UI_DESC(46, UI_DESC_STOPPED, 2, 0, 9, 6),
    UI_DESC(46, UI_DESC_STOPPED, 2, 0, 9, 7),
    UI_DESC(46, UI_DESC_STOPPED, 2, 0, 9, 8),
    { UI_DESC_END },
};


// .text:0x0007265C size:0x1B8
void css_startMenuHeader(void) {
#if VERSION >= VERSION_JP // the demos do not look for unlocked superstars
    s32 mode;
    s32 i;
    s32 found = FALSE;
#endif

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_MatchInfo.challengeHeaderStarted == 0) {
        g_MatchInfo.challengeHeaderStarted = 1;
        insertSceneTask(initMenuHeaderScene, 0x3000);
        insertSceneTask(menuBackground_initTask, 0x3000);
    }
#if VERSION >= VERSION_JP
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (superstarUnlocked[i]) {
            found = TRUE;
            break;
        }
    }
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        if (found) {
            mode = MENU_HEADER_CHARACTER_SELECT_SUPERSTARS;
        } else {
            mode = MENU_HEADER_CHARACTER_SELECT;
        }
    } else {
        mode = MENU_HEADER_CHALLENGE_CHARACTER_SELECT;
    }
    menuNumber.screen = mode;
    menuNumber.prevLabel = menuNumber.label;
    menuNumber.label = menuHeaderScreens[mode].label;
#else // the demos have no header of their own for unlocked superstars
    menuNumber.screen = g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE ? MENU_HEADER_CHALLENGE_CHARACTER_SELECT
                                                                                : MENU_HEADER_CHARACTER_SELECT;
    menuNumber.prevLabel = menuNumber.label;
    menuNumber.label = menuHeaderScreens[g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE ? MENU_HEADER_CHALLENGE_CHARACTER_SELECT
                                                                                                 : MENU_HEADER_CHARACTER_SELECT].label;
#endif
    insertSceneTask(charGrid_init, 0x3000);
}

// .text:0x00072630 size:0x2C
void css_startOverlayTask(void) {
    insertSceneTask(css_initOverlay, 0x3000);
}

// .text:0x00072594 size:0x9C
void css_initOverlay(void) {
    MenuScene *scene = (MenuScene *)currentDrawingItem;
    s32 i;

    addGraphicsElementToScene((DrawingSceneStruct *)scene, cssOverlayLayout);
    for (i = 0; i < 4; i++) {
        overrideUIPartTexture(scene, i + OVERLAY_RECORD(7), 1, 0x32, 3 - i);
    }
    overrideUIPartTexture(scene, OVERLAY_RECORD(2), 1, 0x35, 0);
    currentDrawingItem->func = css_updateOverlay;
}

static inline BOOL difficultyStepIsClear(void) {
    return gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] == SET_UP_STEP_START ? TRUE : FALSE;
}

// .text:0x0007207C size:0x518
void css_updateOverlay(void) {
    MenuScene *scene = (MenuScene *)currentDrawingItem;
    s32 i;

    switch (gameSetUpStep.currentCharacterSelectProcess[0]) {
    case CHAR_SELECT_PROCESS_CPU_DIFFICULTY_OPEN:
        if (difficultyStepIsClear()) {
            UI_RECORD(scene, 0)->frame = 0;
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, OVERLAY_RECORD(2))->playMode = UI_PLAY_FORWARD;
            for (i = 0; i < CSS_CPU_DIFFICULTY_PART_COUNT; i++) {
                CHANNEL_RECORD(scene, i, OVERLAY_RECORD(3))->rgba &= ~0xFF;
            }
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(3))->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(3))->rgba = (CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(3))->rgba & ~0xFF) | 0xFF;
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(7))->frame = 0;
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(7))->playMode = UI_PLAY_FORWARD;
            makeCursorUnmovable(0);
            gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            s32 ready = isAnimationDone(scene, 0, 0x16);

            ready += isAnimationDone(scene, aiDifficultyOptions[menuCursors.cpuDifficulty] + OVERLAY_RECORD(7), 5);
            if (ready == 2) {
                gameSetUpStep.currentCharacterSelectProcess[1] = 0;
                makeCursorMovable(0);
                gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_DONE;
            }
        }
        break;
    case CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CANCEL:
        if (difficultyStepIsClear()) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            makeCursorUnmovable(0);
            gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            if (stopUIRecordAtFrame(scene, 0, 0x1C)) {
                makeCursorMovable(0);
                gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_DONE;
            }
        }
        break;
    case CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CURSOR_MOVE:
        if (difficultyStepIsClear()) {
            for (i = 0; i < CSS_CPU_DIFFICULTY_PART_COUNT; i++) {
                CHANNEL_RECORD(scene, i, OVERLAY_RECORD(3))->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, i, OVERLAY_RECORD(7))->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, i, OVERLAY_RECORD(3))->frame = 0;
                CHANNEL_RECORD(scene, i, OVERLAY_RECORD(7))->frame = 0;
                CHANNEL_RECORD(scene, i, OVERLAY_RECORD(3))->rgba &= ~0xFF;
            }
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(3))->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(3))->rgba = (CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(3))->rgba & ~0xFF) | 0xFF;
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(7))->frame = 0;
            CHANNEL_RECORD(scene, aiDifficultyOptions[menuCursors.cpuDifficulty], OVERLAY_RECORD(7))->playMode = UI_PLAY_FORWARD;
            makeCursorUnmovable(0);
            gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            if (stopUIRecordAtFrame(scene, aiDifficultyOptions[menuCursors.cpuDifficulty] + OVERLAY_RECORD(7), 5)) {
                makeCursorMovable(0);
                gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_DONE;
            }
        }
        break;
    case CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CONFIRM:
        if (difficultyStepIsClear()) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            makeCursorUnmovable(0);
            gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            makeCursorMovable(0);
            gameSetUpStep.stepFlags[CSS_CPU_DIFFICULTY_STEP_ROW][0] = SET_UP_STEP_DONE;
        }
        break;
    }
    if (Static_Stats_Tables.sceneAlive == 1) {
        Static_Stats_Tables.sceneAlive = 0xFF;
        removeGraphicsElementFromScene((DrawingSceneStruct *)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x00072054 size:0x28
void mapActor_setState(int index, u8 state) {
    MapActor *actor = &CHALLENGE->mapActors[index];

    actor->state = state;
    actor->step = 0;
}

// .text:0x00072038 size:0x1C
void fn_2_72038(int index, s16 value) {
    CHALLENGE->mapActors[index]._B4 = value;
}

// .text:0x00071F60 size:0xD8
void mapActors_updateTask(void) {
    s32 i;

    if (CHALLENGE->screenMode == CHALLENGE_SCREEN_MODE_FROZEN ||
        CHALLENGE->screenMode == CHALLENGE_SCREEN_MODE_GROWTH_MENU ||
        CHALLENGE->screenMode == CHALLENGE_SCREEN_MODE_MENU_OPEN) {
        return;
    }
    for (i = 0; i < 8; i++) {
        mapActor_update(&CHALLENGE->mapActors[i]);
    }
    if (menuWork->slotTaskExit != 0) {
        menuWork->slotTaskExit = 0;
        removeCurrentDrawingItem();
    }
}

// .text:0x00071F20 size:0x40
void mapActor_update(MapActor *actor) {
    actor->handler = mapActorStateFns[actor->state];
    actor->handler(actor);
}

// .text:0x00071EFC size:0x24
void mapActor_hide(MapActor *actor) {
    CHALLENGE->mapActors[actor->index].isVisible = 0;
}

// .text:0x00071EC4 size:0x38
void mapActor_walkSlow(MapActor *actor) {
    mapActorWalkSlowSteps[actor->step](actor);
}
