#include "menus/stadium_select/stadium_select.h"
#include "main/frontend/game_set_up_step.h"
#include "main/challenge/unlocks.h"
#include "menus/system/menu_screen.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/character_select/menu_cursors.h"
#define SQRT2_LINKAGE static
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_stadium_select
#include "header_rep_data.h"
#include "menus/system/debug_menu_text.h"
#include "game/match_setup/match_loading.h"
#include "musyx/musyx.h"
#include "menus/captain_select/captain_select.h"
#include "menus/system/menu_utils.h"
#include "menus/main_menu/main_menu.h"
#include "menus/system/yd_step.h"
#include "game/challenge/challenge_state.h"
#include "main/ui/scene_transition.h"
#include "main/ui/ui_records.h"
#include "main/frontend/process_code_update.h"
#include "menus/character_select/css_work.h"
#include "menus/character_select/css_globals.h"
#include "main/file/assets.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/menu_header.h"
#include "main/mcard/mcard_message_box.h"
#include "main/frontend/character_select.h"
#include "main/sound/menu_music.h"
#include "main/sound/sound_setup.h"
#include "main/system/main.h"
#include "main/team_management/team_management.h"
#include "main/ui/spani_default.h"
#include "menus/stadium_select/stadium_select_ui.h"
#include "menus/system/menu_boot.h"
#include "static/menu_control.h"
#include <string.h>


COMMON CssWork cssWork;
static u8 stadiumSelectLoadingMatch[0x388];

// menuControlVariables->currentState on the stadium select screen.
enum {
    STADIUM_SELECT_STATE_ENTER,
    STADIUM_SELECT_STATE_WAIT_SETUP,       // waits until the cursor can move
    STADIUM_SELECT_STATE_INPUT,
    STADIUM_SELECT_STATE_WAIT_BACK,        // after B: waits for the exit animation, then changes screen
    STADIUM_SELECT_STATE_WAIT_CONFIRM,     // after a stadium is chosen: waits, then leaves
    STADIUM_SELECT_STATE_CHALLENGE_ENTER,  // the Challenge difficulty screen opens
    STADIUM_SELECT_STATE_CHALLENGE_INPUT,
    STADIUM_SELECT_STATE_CHALLENGE_CHOSEN, // a difficulty was chosen: waits for its overlay to close
#if VERSION >= VERSION_JP // in the demos B on the difficulty screen changes screen at once
    STADIUM_SELECT_STATE_CHALLENGE_BACK,   // B on the difficulty screen: waits for its overlay to close
#endif
    STADIUM_SELECT_STATE_MESSAGE_OPEN,
    STADIUM_SELECT_STATE_MESSAGE,
    STADIUM_SELECT_STATE_CHANGE_SCREEN,
    STADIUM_SELECT_STATE_LEAVE,            // leaves for the screen that comes next
};


DebugMenuText debugMenuText_stadiumSelect = {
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

/* Unreferenced; the same 0x28 bytes follow the debug table in teamselect.c. */
u8 lbl_2_data_12C4[0x28] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6, 0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8, 7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

/* Unreferenced. */
u8 lbl_2_data_12EC[0x20] = { 0, 3 };

/* Stadium-select cursor slot -> STADIUM_ID. */
u8 cursorToStadIDMapping[STADIUM_SELECT_CURSOR_COUNT] = { 0, 4, 2, 3, 5, 1 };

/* Unreferenced copy of the 16 common menu texture files (MenuCommonTexFiles_* in docs/file_descriptor_tables.md). */
MatchFileDescriptor MenuCommonTexFiles_stadiumSelect[16] = {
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

/* Unreferenced debug names of the six stadiums and six other scenes. */
char debugStadiumNames_stadiumSelect[12][0x20] = {
    "MARIO   STA", "KOOPA   STA", "WARIO   STA", "YOSHI   STA", "PEACH   STA", "DONKEY  STA",
    "YAKYUBAN", "KINOKO", "FLOWER", "STAR  ", "SPECIAL", "MIRACLE",
};

// .text:0x00011698 size:0x810 mapped:0x8065072C
void selectStadiumScreen(void) {
    s8 bestCleared;
    int i;
    u32 difficulty;
    s32* cursor;
    u8* stadiumFlags;
    u8* overlayFlags;

    bestCleared = -1;

    switch (menuControlVariables->currentState) {
    case STADIUM_SELECT_STATE_ENTER:
        if (menuControlVariables->previousScreen == MENU_SCREEN_GAME_SETTINGS) {
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_RETURN);
            menuControlVariables->currentState = STADIUM_SELECT_STATE_WAIT_SETUP;
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            stadiumSelect_startUiTasks();
            cssWork.challengeMaxDifficulty = 0;

            for (i = 0; i < CHALLENGE_DIFFICULTY_COUNT; i++) {
                if (superstarUnlocked[UNLOCK_CHALLENGE_DIFFICULTY_CLEARED + i] != 0 && bestCleared < i) {
                    bestCleared = i;
                }
            }

            if (bestCleared != -1) {
                cssWork.challengeMaxDifficulty = bestCleared + 1;
                if (cssWork.challengeMaxDifficulty > CHALLENGE_DIFFICULTY_COUNT - 1) {
                    cssWork.challengeMaxDifficulty = CHALLENGE_DIFFICULTY_COUNT - 1;
                }
            }
            menuControlVariables->currentState = STADIUM_SELECT_STATE_CHALLENGE_ENTER;
        } else {
            stadiumSelect_startScene();

            if (gameSetUpStep.preventCursorMovement[0] == 0 && gameSetUpStep.preventCursorMovement[1] == 0) {
                menuNumber.screen = MENU_HEADER_STADIUM_SELECT;
                menuNumber.prevLabel = menuNumber.label;
                menuNumber.label = menuHeaderScreens[MENU_HEADER_STADIUM_SELECT].label;
                g_MatchInfo.menuBackgroundChangeRequested = 1;
                g_MatchInfo.prevMenuBackground = g_MatchInfo.menuBackground;
                g_MatchInfo.menuBackground = 2;
                gameSetUpStep.screen = SET_UP_SCREEN_STADIUM_SELECT;

                if (Static_Stats_Tables.screenVisited[3] == 0) {
                    menuCursors.stadium = 0;
                    menuCursors.stadium = 0;
                }

                Static_Stats_Tables.screenVisited[3] = 1;
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_ENTER);
                menuControlVariables->currentState = STADIUM_SELECT_STATE_WAIT_SETUP;
            }
        }
        break;

    case STADIUM_SELECT_STATE_WAIT_SETUP:
        if (gameSetUpStep.preventCursorMovement[0] == 0 && gameSetUpStep.preventCursorMovement[1] == 0) {
            menuControlVariables->currentState = STADIUM_SELECT_STATE_INPUT;
        }
        break;

    case STADIUM_SELECT_STATE_INPUT:
        for (i = 0; i < TEAMS_PER_GAME; i++) {
            stadiumSelectControls(i);
        }
        break;

    case STADIUM_SELECT_STATE_WAIT_BACK:
#if VERSION >= VERSION_US
        stadiumFlags = stadiumSelectFlags;
        if (stadiumFlags[STADIUM_SELECT_REMOVE_SCENE] == 0 && gameSetUpStep.currentCharacterSelectProcess[0] == 0)
#else
        if (gameSetUpStep.currentCharacterSelectProcess[0] == 0)
#endif
        {
            gameSetUpStep.screen = SET_UP_SCREEN_STADIUM_SELECT_BACK;
            menuControlVariables->currentState = STADIUM_SELECT_STATE_CHANGE_SCREEN;
        }
        break;

    case STADIUM_SELECT_STATE_WAIT_CONFIRM:
        if (gameSetUpStep.currentCharacterSelectProcess[0] == 0) {
#if VERSION < VERSION_JP // the demos start the match right away, without the game settings screen
            changeScene(SCENE_TRANSITION_TO_MATCH, MENU_SCENE_DURATION);
#endif
            captainLoadFlags.leaving = 1;
            menuControlVariables->currentState = STADIUM_SELECT_STATE_LEAVE;
        }
        break;

    case STADIUM_SELECT_STATE_CHALLENGE_ENTER:
        if (gameSetUpStep.preventCursorMovement[0] == 0) {
            overlayFlags = challengeSelectState;
            overlayFlags[CHALLENGE_SELECT_STATE_INDEX] = 0;
            overlayFlags[CHALLENGE_SELECT_ANIM_STARTED] = 0;
            overlayFlags[CHALLENGE_SELECT_ANIM_PLAYING] = 0;
            overlayFlags[CHALLENGE_SELECT_REMOVE] = 0;
            menuCursors.stadium = 0;
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            g_MatchInfo.menuBackgroundChangeRequested = 1;
            g_MatchInfo.prevMenuBackground = g_MatchInfo.menuBackground;
            g_MatchInfo.menuBackground = 4;
            overlayFlags[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_DIFFICULTY_ENTER;
            overlayFlags[CHALLENGE_SELECT_REMOVED] = 0;
            menuControlVariables->currentState = STADIUM_SELECT_STATE_CHALLENGE_INPUT;
        }
        break;

    case STADIUM_SELECT_STATE_CHALLENGE_INPUT:
        if (gameSetUpStep.preventCursorMovement[0] == 0) {
            overlayFlags = challengeSelectState;
            cursor = &menuCursors.stadium;
            overlayFlags[CHALLENGE_SELECT_PREV_CURSOR] = *cursor;
            stepCursorLeftRight(cursor, 0, cssWork.challengeMaxDifficulty);
            Static_Stats_Tables.challengeDifficulty = *cursor;

            if (overlayFlags[CHALLENGE_SELECT_PREV_CURSOR] != Static_Stats_Tables.challengeDifficulty) {
                challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_DIFFICULTY_CURSOR_MOVE;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }

            if (Static_Stats_Tables.controllerInputs[0].newInput & INPUT_BUTTON_A) {
                if (*cursor < 6) {
                    difficulty = Static_Stats_Tables.challengeDifficulty;

                    if (superstarUnlocked[UNLOCK_CHALLENGE_DIFFICULTY_CLEARED - 1 + difficulty] == 0 && difficulty != 0) {
                        sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[MENU_SFX_DENIED - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
                    } else {
                        challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_DIFFICULTY_CLOSE;
                        Static_Stats_Tables.sceneAlive = 1;
                        cursorSndFx(INPUT_BUTTON_A);
                        menuControlVariables->currentState = STADIUM_SELECT_STATE_CHALLENGE_CHOSEN;
                    }
                }
            } else if (Static_Stats_Tables.controllerInputs[0].newInput & INPUT_BUTTON_B) {
                cursorSndFx(INPUT_BUTTON_B);
#if VERSION >= VERSION_JP
                challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_DIFFICULTY_CLOSE;
                Static_Stats_Tables.sceneAlive = 1;
                menuControlVariables->currentState = STADIUM_SELECT_STATE_CHALLENGE_BACK;
#else // the demos remove the difficulty screen without its closing animation
                Static_Stats_Tables.sceneAlive = 1;
                challengeSelectState[CHALLENGE_SELECT_REMOVE] = 1;
                menuControlVariables->currentState = STADIUM_SELECT_STATE_CHANGE_SCREEN;
#endif
            }
        }
        break;

    case STADIUM_SELECT_STATE_CHALLENGE_CHOSEN:
        overlayFlags = challengeSelectState;
        if (overlayFlags[CHALLENGE_SELECT_REMOVED] != 0) {
            overlayFlags[CHALLENGE_SELECT_REMOVED] = 0;
            captainLoadFlags.leaving = 1;
            menuControlVariables->currentState = STADIUM_SELECT_STATE_LEAVE;
        }
        break;

#if VERSION >= VERSION_JP // the demos leave at once
    case STADIUM_SELECT_STATE_CHALLENGE_BACK:
        overlayFlags = challengeSelectState;
        if (overlayFlags[CHALLENGE_SELECT_REMOVED] != 0) {
            menuControlVariables->currentState = STADIUM_SELECT_STATE_CHANGE_SCREEN;
        }
        break;
#endif

    case STADIUM_SELECT_STATE_MESSAGE_OPEN:
        insertSceneTask(messageBox_init, 0x3000);
        menuControlVariables->currentState = STADIUM_SELECT_STATE_MESSAGE;
        break;

    case STADIUM_SELECT_STATE_MESSAGE:
        switch (messageBox_handleInput(Static_Stats_Tables.controllerInputs[0].newInput)) {
        case MESSAGE_BOX_NO_INPUT:
            break;

        case MESSAGE_BOX_CONFIRMED:
            messageBox_close();
            break;

        case MESSAGE_BOX_CLOSED_YES:
            randomizeMatchSetup(MENU_SCREEN_STADIUM_SELECT, 1, 1);
            stadiumFlags = stadiumSelectFlags;
            stadiumFlags[STADIUM_SELECT_REMOVE_SCENE] = 1;
            unregisterUIContainer(MENU_UI_TAG_TEAM_LOGOS);
            unregisterUIContainer(MENU_UI_TAG_OPTIONS_TEXT);
            unregisterUIContainer(MENU_UI_TAG_HELP_TEXT);
            unregisterUIContainer(MENU_UI_TAG_COMMON_TEXTURES);
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            menuNumber.removeNow = 1;
            changeScene(SCENE_TRANSITION_TO_MATCH, MENU_SCENE_DURATION);
            menuControlVariables->currentState = STADIUM_SELECT_STATE_LEAVE;
            stadiumSelectLoadingMatch[0] = 1;
            break;

        case MESSAGE_BOX_DECLINED:
            messageBox_close();
            break;

        case MESSAGE_BOX_CLOSED_NO:
            g_TeamManagement.loadMatchRelInd = 0;
            menuControlVariables->currentState = STADIUM_SELECT_STATE_INPUT;
            break;
        }
        break;

    case STADIUM_SELECT_STATE_CHANGE_SCREEN:
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
#if VERSION >= VERSION_US
            stadiumFlags = stadiumSelectFlags;

            if (stadiumFlags[STADIUM_SELECT_REMOVE_SCENE] != 0) {
                break;
            }
            if (gameSetUpStep.currentCharacterSelectProcess[0] != 0) {
                break;
            }
#else
            if (gameSetUpStep.preventCursorMovement[0] != 0) {
                break;
            }
            if (gameSetUpStep.preventCursorMovement[1] != 0) {
                break;
            }
#if VERSION == VERSION_JP // Japan gets the flags here
            stadiumFlags = stadiumSelectFlags;
#endif
#endif
#if VERSION >= VERSION_JP
            stadiumFlags[STADIUM_SELECT_ROULETTE_MOVES] = 0;
            stadiumFlags[STADIUM_SELECT_ROULETTE] = 0;
            changeScreenVariables(MENU_SCREEN_TEAM_MANAGEMENT);
#else // the demos go back to the captains, with only the two captains taken
            memset(Static_Stats_Tables.charOnCharacterGridSelected, 0,
                   sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
            Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[0]] = 1;
            Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[1]] = 1;
            changeScreenVariables(MENU_SCREEN_CAPTAIN_SELECT);
#endif
        } else {
            overlayFlags = challengeSelectState;
            overlayFlags[CHALLENGE_SELECT_REMOVE] = 1;

            if (cardCheck.cardDeclined == 0) {
                changeScreenVariables(MENU_SCREEN_CHALLENGE_SAVE_SELECT);
            } else {
                menuNumber.removeNow = 1;
#if VERSION < VERSION_JP // the demos fade here
                changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
#endif
                Static_Stats_Tables.removeMenuBackground = 1;
                changeScreenVariables(MENU_SCREEN_MAIN_MENU);
            }
        }
        menuControlVariables->previousState = 0;
        break;

    case STADIUM_SELECT_STATE_LEAVE:
        if (stadiumSelectLoadingMatch[0] != 0) {
            if (menuNumber.closing == 0) {
                stopMenuMusic();
                stadiumSelectLoadingMatch[0] = 0;
                changeScene(SCENE_TRANSITION_TO_MATCH, MENU_SCENE_DURATION);
                changeScreenVariables(MENU_SCREEN_EXIT);
            }
        } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            stadiumFlags = stadiumSelectFlags;
            stadiumFlags[STADIUM_SELECT_REMOVE_SCENE] = 0;
#if VERSION >= VERSION_JP
            cssWork.stadiumChosen = FALSE;
            changeScreenVariables(MENU_SCREEN_GAME_SETTINGS);
#else // the demos start the match with the settings of the attract-mode match
            setDemoMatchSettings();
            stadiumFlags[STADIUM_SELECT_REMOVE_SCENE] = 1;
            unregisterUIContainer(MENU_UI_TAG_TEAM_LOGOS);
            unregisterUIContainer(MENU_UI_TAG_OPTIONS_TEXT);
            unregisterUIContainer(MENU_UI_TAG_HELP_TEXT);
            unregisterUIContainer(MENU_UI_TAG_COMMON_TEXTURES);
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            menuNumber.removeNow = 1;
            changeScreenVariables(MENU_SCREEN_EXIT);
#endif
        } else {
            overlayFlags = challengeSelectState;

            if (overlayFlags[CHALLENGE_SELECT_ANIM_PLAYING] != 1) {
                overlayFlags[CHALLENGE_SELECT_REMOVE] = 1;
                changeScreenVariables(MENU_SCREEN_CAPTAIN_SELECT);
            }
        }
        break;
    }
}

// .text:0x00011340 size:0x358 mapped:0x806503D4
void stadiumSelectControls(u8 port) {
    int current;
    s32 next;
    u8 mode;
    u8 isPlaying;
    u16 input[3];
    s32 *cursor;
    int roll;
    int i;
    u8 rerolling;

    isPlaying = FALSE;

    if ((rerolling = stadiumSelectFlags[STADIUM_SELECT_ROULETTE]) != 0) {
        current = menuCursors.stadium;

        do {
            if (superstarUnlocked[UNLOCK_BOWSERS_CASTLE] != 0) {
                roll = randomRange(0, STADIUM_SELECT_CURSOR_COUNT - 1); // any cursor, Bowser's Castle included
            } else {
                roll = randomRange(0, STADIUM_SELECT_CURSOR_COUNT - 2); // Bowser's Castle is locked: it is the last cursor
            }
        } while (current == roll);

        menuCursors.stadium = roll;
        stadiumSelectFlags[STADIUM_SELECT_ROULETTE_MOVES] = stadiumSelectFlags[STADIUM_SELECT_ROULETTE_MOVES] - 1;
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_CURSOR_MOVE);
#if VERSION < VERSION_JP // the demos end the roulette here
        if ((s8)stadiumSelectFlags[STADIUM_SELECT_ROULETTE_MOVES] < 0) {
            stadiumSelectFlags[STADIUM_SELECT_ROULETTE_MOVES] = 0;
            stadiumSelectFlags[STADIUM_SELECT_ROULETTE] = 0;
        }
#endif
        return;
    }

    if (gameSetUpStep.preventCursorMovement[0] != 0) {
        return;
    }

    if ((mode = g_d_GameSettings.GameModeSelected) != GAME_TYPE_CHALLENGE) {
        for (i = 0; i < ARRAY_COUNT(g_d_GameSettings.PlayerPorts); i++) {
            if (g_d_GameSettings.PlayerPorts[i] == Static_Stats_Tables.playerNumberByPort[port]) {
                isPlaying = TRUE;
            }
        }

        if (!isPlaying) {
            return;
        }
    } else if (port != 0) {
        return;
    }

    for (i = 0; i < ARRAY_COUNT(input); i++) {
        input[i] = 0;
    }
    input[0] = Static_Stats_Tables.controllerInputs[port].currentHeldInput;
    input[1] = Static_Stats_Tables.controllerInputs[port].newInput;
    input[2] = Static_Stats_Tables.controllerInputs[port].processedInput;

    if (input[2] & INPUT_BUTTON_LEFT) {
#if VERSION >= VERSION_US
        if (gameSetUpStep.currentCharacterSelectProcess[0] != CHAR_SELECT_PROCESS_STADIUM_EXIT)
#endif
        {
            next = menuCursors.stadium;
#if VERSION >= VERSION_JP
            next--;
            if (next < 0) {
                next = STADIUM_SELECT_CURSOR_COUNT - 1;
            }
#else // the demos only let the cursor stop on Mario Stadium and Peach Garden
            do {
                next--;
                if (next < 0) {
                    next = STADIUM_SELECT_CURSOR_COUNT - 2;
                }
            } while (cursorToStadIDMapping[next] != STADIUM_ID_MARIO_STADIUM &&
                     cursorToStadIDMapping[next] != STADIUM_ID_PEACH_GARDEN);
#endif
            menuCursors.stadium = next;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_CURSOR_MOVE);
            cursorSndFx(INPUT_BUTTON_LEFT);
        }
    } else if (input[2] & INPUT_BUTTON_RIGHT) {
#if VERSION >= VERSION_US
        if (gameSetUpStep.currentCharacterSelectProcess[0] != CHAR_SELECT_PROCESS_STADIUM_EXIT)
#endif
        {
            next = menuCursors.stadium;
#if VERSION >= VERSION_JP // in the demos the cursor stops on two stadiums only
            next++;
            if (next == STADIUM_SELECT_CURSOR_COUNT) {
                next = 0;
            }
#else
            do {
                next++;
                if (next > STADIUM_SELECT_CURSOR_COUNT - 1) {
                    next = 0;
                }
            } while (cursorToStadIDMapping[next] != STADIUM_ID_MARIO_STADIUM &&
                     cursorToStadIDMapping[next] != STADIUM_ID_PEACH_GARDEN);
#endif
            menuCursors.stadium = next;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_CURSOR_MOVE);
            cursorSndFx(INPUT_BUTTON_RIGHT);
        }
    } else if (input[1] & INPUT_TRIGGER_R) {
#if VERSION >= VERSION_JP // R does nothing in the demos
        if (mode != GAME_TYPE_CHALLENGE) {
            stadiumSelectFlags[STADIUM_SELECT_ROULETTE] = 1;
            stadiumSelectFlags[STADIUM_SELECT_ROULETTE_MOVES] = STADIUM_ROULETTE_CURSOR_MOVES;
        }
#endif
    } else if (input[1] & INPUT_BUTTON_A) {
        cursor = &menuCursors.stadium;
        if (*cursor < STADIUM_SELECT_CURSOR_COUNT) {
            if (superstarUnlocked[UNLOCK_BOWSERS_CASTLE] == 0 &&
                cursorToStadIDMapping[*cursor] == STADIUM_ID_BOWSERS_CASTLE) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[MENU_SFX_DENIED - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
#if VERSION >= VERSION_JP // the demos do not wait for the last step
            } else if (gameSetUpStep.currentCharacterSelectProcess[0] == 0) {
                g_d_GameSettings.StadiumID = cursorToStadIDMapping[menuCursors.stadium];
                cssWork.stadiumChosen = TRUE;
                stadiumLoadQueue_pushLoad();
#else
            } else {
                g_d_GameSettings.StadiumID = cursorToStadIDMapping[menuCursors.stadium];
                cssWork.stadiumChosen = TRUE;
#endif
                cursorSndFx(INPUT_BUTTON_A);
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_CONFIRM);
                menuControlVariables->currentState = STADIUM_SELECT_STATE_WAIT_CONFIRM;
            }
        }
    } else if (input[1] & INPUT_BUTTON_B) {
#if VERSION >= VERSION_JP // the demos don't wait for the last step to finish
        if (rerolling == 0 && gameSetUpStep.currentCharacterSelectProcess[0] == 0)
#endif
        {
            stadiumLoadQueue_pushUnload();
            cursorSndFx(INPUT_BUTTON_B);
            menuControlVariables->previousScreen = MENU_SCREEN_STADIUM_SELECT;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_STADIUM_EXIT);
            menuControlVariables->currentState = STADIUM_SELECT_STATE_WAIT_BACK;
        }
    }
}

// .text:0x000112F4 size:0x4C mapped:0x80650388
s32 setElementIndexOnLastFrame(UnkText988Arg* arg0, s32 indexOffset, s32 arg2, u16* arg3, u16 arg4) {
    TextGraphicsObject* obj = graphicsRelatedArray[arg0->firstHandle + indexOffset].object;

    if ((s32)(obj->frame >> 16) == arg3[arg2 + 1] - 1) {
        obj->elementIndex = arg4;
        return TRUE;
    }
    return FALSE;
}
