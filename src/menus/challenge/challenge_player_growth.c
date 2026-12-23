#include "menus/challenge/challenge_player_growth.h"
#include "main/sound/sound_ids.h"
#include "main/system/scene_task_list.h"
#include "menus/system/menu_work_buffer.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "game/challenge/star_mission_data.h"
#include "main/ui/scene_transition.h"
#include "main/challenge/challenge_progress.h"
#include "menus/challenge/challenge_common.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/challenge/challenge_work.h"
#include "main/frontend/menu_header.h"
#include "menus/challenge/challenge_tables.h"
#include "main/sound/menu_sound.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/character_tables.h"
#include "menus/challenge/challenge_map_object_states.h"
#include "menus/records/records_screen.h"
#include "musyx/musyx.h"

typedef enum ChallengeGrowthPhase {
    GROWTH_PHASE_START = 0,
    GROWTH_PHASE_WAIT_COVERED = 1,
    GROWTH_PHASE_OPEN_MENU = 2,
    GROWTH_PHASE_WAIT_FADE_IN = 3,
    GROWTH_PHASE_SHOW_PANEL = 4,
    GROWTH_PHASE_WAIT_PANEL = 5,
    GROWTH_PHASE_BROWSE = 6,
    GROWTH_PHASE_PAGE_TURN_WAIT = 7,
    GROWTH_PHASE_OPEN_STAR_LIST = 8,
    GROWTH_PHASE_WAIT_STAR_LIST = 9,
    GROWTH_PHASE_OPEN_ITEM_HISTORY = 10,
    GROWTH_PHASE_WAIT_ITEM_HISTORY = 11,
    GROWTH_PHASE_ITEM_HISTORY = 12,
    GROWTH_PHASE_WAIT_PAGE_BACK = 13,
    GROWTH_PHASE_CLOSE_TIMER = 14,
    GROWTH_PHASE_WAIT_FADE_OUT = 15,
    GROWTH_PHASE_CLOSE_MENU = 16,
    GROWTH_PHASE_WAIT_FADE_IN_DONE = 17,
    GROWTH_PHASE_FINISH = 18,
} ChallengeGrowthPhase;

typedef enum ChallengePostGamePhase {
    POST_GAME_PHASE_START = 0,
    POST_GAME_PHASE_WAIT_COVERED = 1,
    POST_GAME_PHASE_OPEN_SCREEN = 2,
    POST_GAME_PHASE_WAIT_FADE_IN = 3,
    POST_GAME_PHASE_SHOW_HEADER = 4,
    POST_GAME_PHASE_HEADER_WAIT = 5,
    POST_GAME_PHASE_WAIT_PRESS = 6,
    POST_GAME_PHASE_HEADER_AFTER_PRESS = 7,
    POST_GAME_PHASE_BROWSE = 8,
    POST_GAME_PHASE_CURSOR_MOVED = 9,
    POST_GAME_PHASE_OPEN_STAR_LIST = 10,
    POST_GAME_PHASE_WAIT_STAR_LIST = 11,
    POST_GAME_PHASE_EXIT_GRID = 12,
    POST_GAME_PHASE_EXIT_TIMER = 13,
    POST_GAME_PHASE_WAIT_FADE_OUT = 14,
    POST_GAME_PHASE_CLOSE_MENU = 15,
    POST_GAME_PHASE_WAIT_FADE_IN_DONE = 16,
    POST_GAME_PHASE_FINISH = 17,
    POST_GAME_PHASE_ENDING_TIMER = 18,
} ChallengePostGamePhase;

typedef enum ChallengeStarListPhase {
    STAR_LIST_PHASE_SHOW = 0,
    STAR_LIST_PHASE_WAIT = 1,
    STAR_LIST_PHASE_BROWSE = 2,
    STAR_LIST_PHASE_RELOAD = 3,
    STAR_LIST_PHASE_HIDE_TIMER = 4,
    STAR_LIST_PHASE_FINISH = 5,
} ChallengeStarListPhase;

typedef enum SecretMapPhase {
    SECRET_MAP_PHASE_START = 0,
    SECRET_MAP_PHASE_WAIT_APPEAR = 1,
    SECRET_MAP_PHASE_WAIT_SHOWN = 2,
    SECRET_MAP_PHASE_FINISH = 3,
} SecretMapPhase;

s16 starMenuLastCells[][2] = { { 3, 0 }, { 2, 1 }, { 3, 1 }, { 4, 1 } };


static inline void setStarListFlag(s32 row) {
    if (challengeState->isEndingScene == 0) largeMenuTable->flags[row][MAP_GROUP_STAR_LIST] = TRUE;
    else largeMenuTable->flags[row][ENDING_GROUP_STAR_LIST] = TRUE;
}

static inline void finishCancelledItem(ChallengeTask *item) {
    if (menuWork->skipEvent == TRUE) {
        currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        item->phase = 0;
    }
}

static inline u16 pressedButtons(void) {
    return g_PadInput[menuWork->activePort].trg;
}

static inline u16 repeatButtons(void) {
    return g_PadInput[menuWork->activePort].rep;
}

static inline void setMenu(s32 menu) {
    menuNumber.screen = menu;
    menuNumber.prevLabel = menuNumber.label;
    menuNumber.label = menuHeaderScreens[menu].label;
}

static inline void updateRecordGridCursor(void) {
    u16 pad = repeatButtons();

    if (pad & INPUT_BUTTON_LEFT) {
        menuWork->gridColumn--;
        if (menuWork->gridColumn == 0 && (menuWork->gridRow == 0 || menuWork->gridRow == 5)) {
            menuWork->gridColumn = 4;
        } else if (menuWork->gridColumn < 0) {
            menuWork->gridColumn = 5;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (pad & INPUT_BUTTON_RIGHT) {
        menuWork->gridColumn++;
        if (menuWork->gridColumn == 5 && (menuWork->gridRow == 0 || menuWork->gridRow == 5)) {
            menuWork->gridColumn = 1;
        } else if (menuWork->gridColumn > 5) {
            menuWork->gridColumn = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    }
    pad = repeatButtons();
    if (pad & INPUT_BUTTON_UP) {
        menuWork->gridRow--;
        if (menuWork->gridRow == 0 && (menuWork->gridColumn == 0 || menuWork->gridColumn == 5)) {
            menuWork->gridRow = 4;
        } else if (menuWork->gridRow < 0) {
            menuWork->gridRow = 5;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (pad & INPUT_BUTTON_DOWN) {
        menuWork->gridRow++;
        if (menuWork->gridRow == 5 && (menuWork->gridColumn == 0 || menuWork->gridColumn == 5)) {
            menuWork->gridRow = 1;
        } else if (menuWork->gridRow > 5) {
            menuWork->gridRow = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    }
    menuWork->gridCharacter = recordsGridToRecordsCharacter[menuWork->gridColumn + menuWork->gridRow * 6];
}

// .text:0x0003BC24 size:0x164 mapped:0x8067ACB8
void challenge_openSecretMapTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    switch (item->phase) {
    case SECRET_MAP_PHASE_START:
        challengeState->secretMapUsed = TRUE;
        item->timer = 60;
        item->phase = SECRET_MAP_PHASE_WAIT_APPEAR;
        break;
    case SECRET_MAP_PHASE_WAIT_APPEAR:
        if (item->timer-- == 0) {
            mapObject_placeOnMap(MAP_OBJECT_WARP_A);
            mapObject_setState(MAP_OBJECT_WARP_A, MAP_OBJECT_STATE_WARP_APPEAR);
            mapObject_placeOnMap(MAP_OBJECT_WARP_B);
            mapObject_setState(MAP_OBJECT_WARP_B, MAP_OBJECT_STATE_SHOW);
            mapObject_placeOnMap(MAP_OBJECT_27);
            mapObject_setState(MAP_OBJECT_27, MAP_OBJECT_STATE_LOOP_ANIM);
            playChallengeSound(CHALLENGE_SOUND_SECRET_MAP);
            item->timer = 180;
            item->phase = SECRET_MAP_PHASE_WAIT_SHOWN;
        }
        break;
    case SECRET_MAP_PHASE_WAIT_SHOWN:
        if (item->timer-- == 0) item->phase = SECRET_MAP_PHASE_FINISH;
        break;
    case SECRET_MAP_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = SECRET_MAP_PHASE_START;
        break;
    }
    finishCancelledItem(item);
}

// .text:0x0003BA40 size:0x1E4 mapped:0x8067AAD4
void challenge_showCoinResultsTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s32 i;
    switch (item->phase) {
    case DIALOG_PHASE_SETUP:
        item->timer = 60;
        challenge_setCoinResultLines();
        for (i = 0; i < 5; i++) SHOW_GROUP(31 + i) = TRUE;
        item->phase = DIALOG_PHASE_OPEN_WAIT;
        break;
    case DIALOG_PHASE_OPEN_WAIT:
        if (item->timer-- == 0) item->phase = DIALOG_PHASE_INPUT;
        break;
    case DIALOG_PHASE_INPUT:
        if (pressedButtons() &
            (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            item->timer = 50;
            for (i = 0; i < 5; i++) HIDE_GROUP(31 + i) = TRUE;
            item->phase = DIALOG_PHASE_CLOSE;
        }
        break;
    case DIALOG_PHASE_CLOSE:
        if (item->timer-- == 0) item->phase = DIALOG_PHASE_FINISH;
        break;
    case DIALOG_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = DIALOG_PHASE_SETUP;
        break;
    }
    finishCancelledItem(item);
}

// .text:0x0003AF08 size:0xB38 mapped:0x80679F9C
void challenge_playerGrowthTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s32 i, count;
    u16 buttons;
    switch (item->phase) {
    case GROWTH_PHASE_START:
        for (i = 0; i < CHALLENGE_SHOP_ITEM_COUNT; i++) {
        }
        count = 0;
        for (i = 0; i < CHALLENGE_SHOP_ITEM_COUNT; i++) {
            if (challengeState->itemOwned[i] == TRUE && challengeShopItemIsEquippable[i] == 0)
                menuWork->itemList[count++] = TRUE;
        }
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        item->phase = GROWTH_PHASE_WAIT_COVERED;
        break;
    case GROWTH_PHASE_WAIT_COVERED:
        if (sceneTransition.covered) item->phase = GROWTH_PHASE_OPEN_MENU;
        break;
    case GROWTH_PHASE_OPEN_MENU:
        menuWork->page = 6;
        challengeState->screenMode = CHALLENGE_SCREEN_MODE_GROWTH_MENU;
        menuWork->gridCharacter = 0;
        menuWork->gridColumn = 1;
        menuWork->gridRow = 0;
        SHOW_GROUP(US_JP(49, 48)) = TRUE;
        SHOW_GROUP(MAP_GROUP_GROWTH_PAGE_ARROWS) = TRUE;
        menuNumber.challengeDifficulty = challengeState->difficulty;
        insertSceneTask(initMenuHeaderScene, 0);
        menuNumber.screen = MENU_HEADER_CHALLENGE_PLAYER_GROWTH;
#if VERSION >= VERSION_JP // the demos leave the header's label as it is
        setMenu(MENU_HEADER_CHALLENGE_PLAYER_GROWTH);
#endif
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        item->phase = GROWTH_PHASE_WAIT_FADE_IN;
        break;
    case GROWTH_PHASE_WAIT_FADE_IN:
        item->timer--;
        if (sceneTransition.done) item->phase = GROWTH_PHASE_SHOW_PANEL;
        break;
    case GROWTH_PHASE_SHOW_PANEL:
        item->timer = 40;
        SHOW_GROUP(MAP_GROUP_PLAYER_GROWTH) = TRUE;
        item->phase = GROWTH_PHASE_WAIT_PANEL;
        break;
    case GROWTH_PHASE_WAIT_PANEL:
        if (item->timer-- <= 0) item->phase = GROWTH_PHASE_BROWSE;
        break;
    case GROWTH_PHASE_BROWSE:
        updateRecordGridCursor();
        buttons = pressedButtons();
        if (buttons & INPUT_TRIGGER_L) {
            menuWork->page = 1;
            largeMenuTable->flags[MENU_REQUEST_PAGE_LEFT][MAP_GROUP_GROWTH_PAGE_ARROWS] = TRUE;
            HIDE_GROUP(MAP_GROUP_PLAYER_GROWTH) = TRUE;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->timer = 50;
            item->phase = GROWTH_PHASE_PAGE_TURN_WAIT;
        } else if (buttons & INPUT_TRIGGER_R) {
            menuWork->page = 1;
            largeMenuTable->flags[MENU_REQUEST_PAGE_RIGHT][MAP_GROUP_GROWTH_PAGE_ARROWS] = TRUE;
            HIDE_GROUP(MAP_GROUP_PLAYER_GROWTH) = TRUE;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->timer = 50;
            item->phase = GROWTH_PHASE_PAGE_TURN_WAIT;
        } else if (buttons & INPUT_BUTTON_A) {
            if (challenge_isCharRecruited(recordsCharacterToCharID[menuWork->gridCharacter]) == TRUE) {
                menuWork->previousStarIndex = 0;
                menuWork->starIndex = 0;
                menuWork->starColumn = 0;
                menuWork->starRow = 0;
                menuWork->starMenuSize = starRecordMenuSizes[challenge_getVariantClass(recordsCharacterToCharID[menuWork->gridCharacter])];
                sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
                item->phase = GROWTH_PHASE_OPEN_STAR_LIST;
            } else {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
            }
        } else if (buttons & INPUT_BUTTON_B) {
            HIDE_GROUP(MAP_GROUP_PLAYER_GROWTH) = TRUE;
            item->timer = 40;
            item->phase = GROWTH_PHASE_CLOSE_TIMER;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        }
        break;
    case GROWTH_PHASE_PAGE_TURN_WAIT:
        if (item->timer-- == 0) item->phase = GROWTH_PHASE_OPEN_ITEM_HISTORY;
        break;
    case GROWTH_PHASE_OPEN_STAR_LIST: {
        ChallengeTask *child = (ChallengeTask *)insertSceneTask(challenge_starMissionListTask, 2);
        child->phase = STAR_LIST_PHASE_SHOW;
        item->childResult = 0;
        item->phase = GROWTH_PHASE_WAIT_STAR_LIST;
        break;
    }
    case GROWTH_PHASE_WAIT_STAR_LIST:
        if (item->childResult == 1) item->phase = GROWTH_PHASE_BROWSE;
        break;
    case GROWTH_PHASE_OPEN_ITEM_HISTORY:
        item->timer = 30;
        setMenu(MENU_HEADER_CHALLENGE_ITEM_HISTORY);
        SHOW_GROUP(MAP_GROUP_ITEM_HISTORY) = TRUE;
        item->phase = GROWTH_PHASE_WAIT_ITEM_HISTORY;
        break;
    case GROWTH_PHASE_WAIT_ITEM_HISTORY:
        if (item->timer-- <= 0) item->phase = GROWTH_PHASE_ITEM_HISTORY;
        break;
    case GROWTH_PHASE_ITEM_HISTORY:
        buttons = pressedButtons();
        if (buttons & INPUT_TRIGGER_L) {
            menuWork->page = 6;
            largeMenuTable->flags[MENU_REQUEST_PAGE_LEFT][MAP_GROUP_GROWTH_PAGE_ARROWS] = TRUE;
            HIDE_GROUP(MAP_GROUP_ITEM_HISTORY) = TRUE;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->timer = 30;
            setMenu(MENU_HEADER_CHALLENGE_PLAYER_GROWTH);
            item->phase = GROWTH_PHASE_WAIT_PAGE_BACK;
        } else if (buttons & INPUT_TRIGGER_R) {
            menuWork->page = 6;
            largeMenuTable->flags[MENU_REQUEST_PAGE_RIGHT][MAP_GROUP_GROWTH_PAGE_ARROWS] = TRUE;
            HIDE_GROUP(MAP_GROUP_ITEM_HISTORY) = TRUE;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->timer = 30;
            setMenu(MENU_HEADER_CHALLENGE_PLAYER_GROWTH);
            item->phase = GROWTH_PHASE_WAIT_PAGE_BACK;
#if VERSION < VERSION_JP // in the demos, A closes the item history too
        } else if (buttons & INPUT_BUTTON_A) {
            HIDE_GROUP(MAP_GROUP_ITEM_HISTORY) = TRUE;
            item->timer = 30;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->phase = GROWTH_PHASE_CLOSE_TIMER;
#endif
        } else if (buttons & INPUT_BUTTON_B) {
            HIDE_GROUP(MAP_GROUP_ITEM_HISTORY) = TRUE;
            item->timer = 30;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
            item->phase = GROWTH_PHASE_CLOSE_TIMER;
        }
        break;
    case GROWTH_PHASE_WAIT_PAGE_BACK:
        if (item->timer-- == 0) item->phase = GROWTH_PHASE_SHOW_PANEL;
        break;
    case GROWTH_PHASE_CLOSE_TIMER:
        if (item->timer-- == 0) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            item->phase = GROWTH_PHASE_WAIT_FADE_OUT;
        }
        break;
    case GROWTH_PHASE_WAIT_FADE_OUT:
        if (sceneTransition.covered) item->phase = GROWTH_PHASE_CLOSE_MENU;
        break;
    case GROWTH_PHASE_CLOSE_MENU:
        challengeState->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
        menuNumber.removeNow = TRUE;
        HIDE_GROUP(US_JP(49, 48)) = TRUE;
        HIDE_GROUP(MAP_GROUP_GROWTH_PAGE_ARROWS) = TRUE;
        item->timer = 50;
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        item->phase = GROWTH_PHASE_WAIT_FADE_IN_DONE;
        break;
    case GROWTH_PHASE_WAIT_FADE_IN_DONE:
        item->timer--;
        if (sceneTransition.done) item->phase = GROWTH_PHASE_FINISH;
        break;
    case GROWTH_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = GROWTH_PHASE_START;
        break;
    }
    finishCancelledItem(item);
}

// .text:0x0003A8FC size:0x60C mapped:0x80679990
void challenge_starMissionListTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    u16 buttons;
    switch (item->phase) {
    case STAR_LIST_PHASE_SHOW:
        setStarListFlag(MENU_REQUEST_SHOW);
        item->timer = 12;
        item->phase = STAR_LIST_PHASE_WAIT;
        break;
    case STAR_LIST_PHASE_WAIT:
        if (item->timer-- == 0) item->phase = STAR_LIST_PHASE_BROWSE;
        break;
    case STAR_LIST_PHASE_BROWSE:
        buttons = repeatButtons();
        if (buttons & INPUT_BUTTON_LEFT) {
            menuWork->previousStarIndex = menuWork->starIndex;
            menuWork->starColumn--;
            if (menuWork->starColumn < 0)
                menuWork->starColumn = starMenuLastCells[menuWork->starMenuSize][0];
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (buttons & INPUT_BUTTON_RIGHT) {
            menuWork->previousStarIndex = menuWork->starIndex;
            menuWork->starColumn++;
            if (menuWork->starColumn > starMenuLastCells[menuWork->starMenuSize][0])
                menuWork->starColumn = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
        buttons = repeatButtons();
        if (buttons & INPUT_BUTTON_UP) {
            if (starMenuLastCells[menuWork->starMenuSize][1] != 0) {
                menuWork->previousStarIndex = menuWork->starIndex;
                menuWork->starRow--;
                if (menuWork->starRow < 0)
                    menuWork->starRow = starMenuLastCells[menuWork->starMenuSize][1];
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (buttons & INPUT_BUTTON_DOWN) {
            if (starMenuLastCells[menuWork->starMenuSize][1] != 0) {
                menuWork->previousStarIndex = menuWork->starIndex;
                menuWork->starRow++;
                if (menuWork->starRow > starMenuLastCells[menuWork->starMenuSize][1])
                    menuWork->starRow = 0;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        }
        menuWork->starIndex = menuWork->starColumn + menuWork->starRow *
            (starMenuLastCells[menuWork->starMenuSize][0] + 1);
        buttons = repeatButtons();
        if ((buttons & INPUT_BUTTON_UP) || (buttons & INPUT_BUTTON_DOWN)) {
            if (starMenuLastCells[menuWork->starMenuSize][1] != 0) {
                setStarListFlag(MENU_REQUEST_RELOAD);
                item->phase = STAR_LIST_PHASE_RELOAD;
                break;
            }
        } else if ((buttons & INPUT_BUTTON_LEFT) || (buttons & INPUT_BUTTON_RIGHT)) {
            setStarListFlag(MENU_REQUEST_RELOAD);
            item->phase = STAR_LIST_PHASE_RELOAD;
            break;
        }
        buttons = pressedButtons();
        if (buttons & INPUT_BUTTON_A) {
            setStarListFlag(MENU_REQUEST_HIDE);
            item->timer = 12;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->phase = STAR_LIST_PHASE_HIDE_TIMER;
        } else if (buttons & INPUT_BUTTON_B) {
            setStarListFlag(MENU_REQUEST_HIDE);
            item->timer = 12;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
            item->phase = STAR_LIST_PHASE_HIDE_TIMER;
        }
        break;
    case STAR_LIST_PHASE_RELOAD:
        item->phase = STAR_LIST_PHASE_BROWSE;
        break;
    case STAR_LIST_PHASE_HIDE_TIMER:
        if (item->timer-- == 0) item->phase = STAR_LIST_PHASE_FINISH;
        break;
    case STAR_LIST_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = STAR_LIST_PHASE_SHOW;
        break;
    }
    finishCancelledItem(item);
}

// .text:0x000399C0 size:0xF3C mapped:0x80678A54
void challenge_showPostGameGrowthTask(void) {
    ChallengeTask *cur = (ChallengeTask *)currentDrawingItem;
    GameInitVariables *settings = &g_d_GameSettings;
    ChallengeTask *child;
    s32 i;

    switch (cur->phase) {
    case POST_GAME_PHASE_START:
        challenge_findNewSuperstars();
        challenge_findNewlyEarnedStars();
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            if ((s8)challengeState->recruitedChar[i] == TRUE) {
                menuWork->someoneJoined = TRUE;
            }
            if (challengeState->starEarned[i] == TRUE) {
                menuWork->someoneEarnedStar = TRUE;
            }
        }
        if (menuWork->growthKind == CHALLENGE_GROWTH_NONE) {
            cur->phase = POST_GAME_PHASE_FINISH;
        } else {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            cur->phase = POST_GAME_PHASE_WAIT_COVERED;
        }
        break;
    case POST_GAME_PHASE_WAIT_COVERED:
        if (sceneTransition.covered) {
            cur->phase = POST_GAME_PHASE_OPEN_SCREEN;
        }
        break;
    case POST_GAME_PHASE_OPEN_SCREEN:
        challengeState->screenMode = CHALLENGE_SCREEN_MODE_GROWTH_MENU;
        menuWork->growthPage = FALSE;
        menuWork->gridCharacter = 0;
        menuWork->gridColumn = 1;
        menuWork->gridRow = 0;
        if (challengeState->isEndingScene == 0) {
            SHOW_GROUP(US_JP(55, 54)) = TRUE;
            SHOW_GROUP(US_JP(56, 55)) = TRUE;
        } else {
            SHOW_GROUP(8) = TRUE;
            SHOW_GROUP(9) = TRUE;
        }
#if VERSION >= VERSION_JP // the demos always start on the first page
        if (menuWork->growthKind == CHALLENGE_GROWTH_JOINED_AND_STARS) {
            menuWork->growthPage = FALSE;
        } else {
            menuWork->growthPage = TRUE;
        }
#endif
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        cur->phase = POST_GAME_PHASE_WAIT_FADE_IN;
        break;
    case POST_GAME_PHASE_WAIT_FADE_IN:
        cur->timer--;
        if (sceneTransition.done) {
            cur->phase = POST_GAME_PHASE_SHOW_HEADER;
        }
        break;
    case POST_GAME_PHASE_SHOW_HEADER:
        cur->timer = 40;
        if (menuWork->growthKind == CHALLENGE_GROWTH_JOINED_AND_STARS) {
            menuNumber.challengeDifficulty = challengeState->difficulty;
            insertSceneTask(initMenuHeaderScene, 0);
            if (menuWork->someoneJoined == TRUE) {
                if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
                    if (settings->someChallengeModeFlag == TRUE) {
                        setMenu(MENU_HEADER_CHALLENGE_ALL_JOINED_MERCY);
                    } else {
                        setMenu(MENU_HEADER_CHALLENGE_PLAYERS_JOINED);
                    }
                }
                playChallengeSound(CHALLENGE_SOUND_PLAYERS_JOINED);
            } else if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
                setMenu(MENU_HEADER_CHALLENGE_NONE_JOINED);
#if VERSION >= VERSION_JP
            } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
                setMenu(MENU_HEADER_CHALLENGE_GAME_LOST);
            } else {
#else // the demos leave the header as it is after a loss
            } else if (menuWork->eventResult != CHALLENGE_RESULT_LOSS) {
#endif
                setMenu(MENU_HEADER_CHALLENGE_GAME_LOST);
            }
            menuWork->growthPage = FALSE;
        } else {
            menuNumber.challengeDifficulty = challengeState->difficulty;
            insertSceneTask(initMenuHeaderScene, 0);
            if (menuWork->someoneEarnedStar == TRUE) {
                setMenu(MENU_HEADER_CHALLENGE_STARS_EARNED);
                playChallengeSound(CHALLENGE_SOUND_STARS_EARNED);
            } else {
                setMenu(MENU_HEADER_CHALLENGE_NO_STARS_EARNED);
            }
            if (challengeState->isEndingScene == 0) {
                SHOW_GROUP(US_JP(59, 58)) = TRUE;
                largeMenuTable->flags[MENU_REQUEST_RELOAD][US_JP(56, 55)] = TRUE;
            } else {
                SHOW_GROUP(12) = TRUE;
                largeMenuTable->flags[MENU_REQUEST_RELOAD][9] = TRUE;
            }
            menuWork->growthPage = TRUE;
        }
        if (challengeState->isEndingScene == 0) {
            SHOW_GROUP(US_JP(58, 57)) = TRUE;
        } else {
            SHOW_GROUP(11) = TRUE;
        }
        cur->phase = POST_GAME_PHASE_HEADER_WAIT;
        break;
    case POST_GAME_PHASE_HEADER_WAIT:
        if (cur->timer-- <= 0) {
            if (menuWork->growthKind == CHALLENGE_GROWTH_JOINED_AND_STARS) {
                cur->phase = POST_GAME_PHASE_WAIT_PRESS;
            } else {
                cur->phase = POST_GAME_PHASE_BROWSE;
            }
        }
        break;
    case POST_GAME_PHASE_WAIT_PRESS:
        if (pressedButtons() & INPUT_BUTTON_A) {
            cur->timer = 10;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            cur->phase = POST_GAME_PHASE_HEADER_AFTER_PRESS;
        }
        break;
    case POST_GAME_PHASE_HEADER_AFTER_PRESS:
        if (cur->timer-- == 0) {
            menuWork->growthPage = TRUE;
            if (menuWork->someoneEarnedStar == TRUE) {
                setMenu(MENU_HEADER_CHALLENGE_STARS_EARNED);
                playChallengeSound(CHALLENGE_SOUND_STARS_EARNED);
            } else {
                setMenu(MENU_HEADER_CHALLENGE_NO_STARS_EARNED);
            }
            if (challengeState->isEndingScene == 0) {
                SHOW_GROUP(US_JP(59, 58)) = TRUE;
                largeMenuTable->flags[MENU_REQUEST_RELOAD][US_JP(56, 55)] = TRUE;
                largeMenuTable->flags[MENU_REQUEST_RELOAD][US_JP(58, 57)] = TRUE;
            } else {
                SHOW_GROUP(12) = TRUE;
                largeMenuTable->flags[MENU_REQUEST_RELOAD][9] = TRUE;
                largeMenuTable->flags[MENU_REQUEST_RELOAD][11] = TRUE;
            }
            cur->phase = POST_GAME_PHASE_BROWSE;
        }
        break;
    case POST_GAME_PHASE_BROWSE:
        if (repeatButtons() & INPUT_BUTTON_LEFT) {
            menuWork->gridColumn--;
            if (menuWork->gridColumn == 0 && menuWork->gridRow == 0) {
                menuWork->gridColumn = 5;
            } else if (menuWork->gridColumn == 0 && menuWork->gridRow == 5) {
                menuWork->gridColumn = 4;
            } else if (menuWork->gridColumn < 0) {
                menuWork->gridColumn = 5;
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (repeatButtons() & INPUT_BUTTON_RIGHT) {
            menuWork->gridColumn++;
            if (menuWork->gridColumn == 6 && menuWork->gridRow == 0) {
                menuWork->gridColumn = 1;
            } else if (menuWork->gridColumn == 5 && menuWork->gridRow == 5) {
                menuWork->gridColumn = 1;
            } else if (menuWork->gridColumn > 5) {
                menuWork->gridColumn = 0;
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
        if (repeatButtons() & INPUT_BUTTON_UP) {
            menuWork->gridRow--;
            if (menuWork->gridRow == 0 && menuWork->gridColumn == 0) {
                menuWork->gridRow = 4;
            } else if (menuWork->gridRow < 0 && menuWork->gridColumn == 5) {
                menuWork->gridRow = 4;
            } else if (menuWork->gridRow < 0) {
                menuWork->gridRow = 5;
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (repeatButtons() & INPUT_BUTTON_DOWN) {
            menuWork->gridRow++;
            if (menuWork->gridRow == 5 && menuWork->gridColumn == 0) {
                menuWork->gridRow = 1;
            } else if (menuWork->gridRow == 5 && menuWork->gridColumn == 5) {
                menuWork->gridRow = 0;
            } else if (menuWork->gridRow > 5) {
                menuWork->gridRow = 0;
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
        menuWork->gridCharacter = growthGridToRecordsCharacter[menuWork->gridColumn + menuWork->gridRow * 6];
        if ((repeatButtons() & INPUT_BUTTON_UP) || (repeatButtons() & INPUT_BUTTON_DOWN) ||
            (repeatButtons() & INPUT_BUTTON_LEFT) || (repeatButtons() & INPUT_BUTTON_RIGHT)) {
            if (challengeState->isEndingScene == 0) {
                largeMenuTable->flags[MENU_REQUEST_REFRESH][US_JP(59, 58)] = TRUE;
            } else {
                largeMenuTable->flags[MENU_REQUEST_REFRESH][12] = TRUE;
            }
            cur->phase = POST_GAME_PHASE_CURSOR_MOVED;
        } else if (pressedButtons() & INPUT_BUTTON_A) {
            if (menuWork->gridRow == 0 && menuWork->gridColumn == 5) {
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                cur->phase = POST_GAME_PHASE_EXIT_GRID;
            } else if (challenge_isCharRecruited(recordsCharacterToCharID[menuWork->gridCharacter]) == TRUE) {
                menuWork->previousStarIndex = 0;
                menuWork->starIndex = 0;
                menuWork->starColumn = 0;
                menuWork->starRow = 0;
                menuWork->starMenuSize = starRecordMenuSizes[challenge_getVariantClass(recordsCharacterToCharID[menuWork->gridCharacter])];
                sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
                cur->phase = POST_GAME_PHASE_OPEN_STAR_LIST;
            } else {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
            }
        } else if ((pressedButtons() & INPUT_BUTTON_B) && (menuWork->gridRow != 0 || menuWork->gridColumn != 5)) {
            menuWork->gridRow = 0;
            menuWork->gridColumn = 5;
            menuWork->gridCharacter = growthGridToRecordsCharacter[menuWork->gridColumn + menuWork->gridRow * 6];
            if (challengeState->isEndingScene == 0) {
                largeMenuTable->flags[MENU_REQUEST_REFRESH][US_JP(59, 58)] = TRUE;
            } else {
                largeMenuTable->flags[MENU_REQUEST_REFRESH][12] = TRUE;
            }
            cur->phase = POST_GAME_PHASE_CURSOR_MOVED;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        }
        break;
    case POST_GAME_PHASE_CURSOR_MOVED:
        cur->phase = POST_GAME_PHASE_BROWSE;
        break;
    case POST_GAME_PHASE_OPEN_STAR_LIST:
        child = (ChallengeTask *)insertSceneTask(challenge_starMissionListTask, 2);
        child->phase = STAR_LIST_PHASE_SHOW;
        cur->childResult = 0;
        cur->phase = POST_GAME_PHASE_WAIT_STAR_LIST;
        break;
    case POST_GAME_PHASE_WAIT_STAR_LIST:
        if (cur->childResult == 1) {
            cur->phase = POST_GAME_PHASE_BROWSE;
        }
        break;
    case POST_GAME_PHASE_EXIT_GRID:
        if (challengeState->isEndingScene == 0) {
            HIDE_GROUP(US_JP(59, 58)) = TRUE;
            HIDE_GROUP(US_JP(58, 57)) = TRUE;
            cur->timer = 40;
            cur->phase = POST_GAME_PHASE_EXIT_TIMER;
        } else {
            cur->timer = 10;
            cur->phase = POST_GAME_PHASE_ENDING_TIMER;
        }
        break;
    case POST_GAME_PHASE_EXIT_TIMER:
        if (cur->timer-- == 0) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            cur->phase = POST_GAME_PHASE_WAIT_FADE_OUT;
        }
        break;
    case POST_GAME_PHASE_WAIT_FADE_OUT:
        if (sceneTransition.covered) {
            cur->phase = POST_GAME_PHASE_CLOSE_MENU;
        }
        break;
    case POST_GAME_PHASE_CLOSE_MENU:
        menuNumber.removeNow = TRUE;
        challengeState->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
        if (challengeState->isEndingScene == 0) {
            HIDE_GROUP(US_JP(55, 54)) = TRUE;
            HIDE_GROUP(US_JP(56, 55)) = TRUE;
            cur->timer = 50;
        } else {
            cur->timer = 1;
        }
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
#if VERSION >= VERSION_JP // the demos don't make the player stand still on the map here
        mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
#endif
        cur->phase = POST_GAME_PHASE_WAIT_FADE_IN_DONE;
        break;
    case POST_GAME_PHASE_WAIT_FADE_IN_DONE:
        cur->timer--;
        if (sceneTransition.done) {
            cur->phase = POST_GAME_PHASE_FINISH;
        }
        break;
    case POST_GAME_PHASE_FINISH:
        cur->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = POST_GAME_PHASE_START;
        break;
    case POST_GAME_PHASE_ENDING_TIMER:
        if (cur->timer-- == 0) {
            cur->phase = POST_GAME_PHASE_FINISH;
        }
        break;
    }
    finishCancelledItem(cur);
}
