#include "menus/main_menu/main_menu.h"
#include "main/frontend/game_set_up_step.h"
#include "main/challenge/unlocks.h"
#include "menus/system/debug_menu_text.h"
#include "game/match_setup/match_loading.h"
#include "game/challenge/star_mission_data.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "main/system/scene_task_list.h"
#include "main/sound/sound_setup.h"
#include "main/sound/menu_music.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/character_select/css_work.h"
#include "menus/system/menu_utils.h"
#include "main/file/character_files.h"
#include "main/file/hand_item_queue.h"
#include "main/mcard/mcard_scene.h"
#include "main/sound/menu_sound.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_management.h"
#include "menus/captain_select/teamselect.h"
#include "menus/character_select/character_select.h"
#include "menus/character_select/team_select_ui.h"
#include "menus/system/model_state_reset.h"
#include "static/menu_control.h"
#include "menus/character_select/menu_cursors.h"

#include "musyx/musyx.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "main/frontend/process_code_update.h"
#include "main/frontend/mb_subfunc.h"
#include "main/system/memory_stack.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/mcard/mcard_message_box.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_main_menu
#include "header_rep_data.h"

// mainMenuStep[0]: loads what the menus need, then stays at RUN.
enum {
    MAIN_MENU_STEP_INIT,
    MAIN_MENU_STEP_START_FILE_QUEUE,
    MAIN_MENU_STEP_WAIT_FILE_QUEUE,
    MAIN_MENU_STEP_SAVE_MEMORY_MARKS,
    MAIN_MENU_STEP_LOAD_TEXT,
    MAIN_MENU_STEP_LOAD_BACKGROUND,
    MAIN_MENU_STEP_LOAD_HELP_TEXT,
    MAIN_MENU_STEP_LOAD_OPTIONS_TEXT,
    MAIN_MENU_STEP_LOAD_TEAM_LOGOS,
    MAIN_MENU_STEP_CHECK_CARD,
    MAIN_MENU_STEP_WAIT_CARD,
    MAIN_MENU_STEP_START_MUSIC,
    MAIN_MENU_STEP_RUN,
};

// menuControlVariables->currentState while mainMenuStep[0] is RUN. Nothing sets
// BACK_TO_TITLE_UNUSED, and only GYQJ01 sets OPEN_DICTIONARY.
enum {
    MAIN_MENU_RESET = 0,
    MAIN_MENU_START = 1,
    MAIN_MENU_INPUT = 2,
    MAIN_MENU_CHANGE_SCREEN = 3,
    MAIN_MENU_LEAVE_FOR_GAME = 4,
    MAIN_MENU_OPTION_SELECTED = 5,
#if VERSION < VERSION_JP // the demos still handle a choice between a new game and a saved one, which nothing starts
    MAIN_MENU_NEW_OR_CONTINUE_UNUSED,
#endif
    MAIN_MENU_BACK_TO_TITLE,
    MAIN_MENU_BACK_TO_TITLE_UNUSED,
    MAIN_MENU_OPEN_OPTIONS,
    MAIN_MENU_OPEN_DICTIONARY,
    MAIN_MENU_OPEN_RECORDS,
};

// The process codes the main menu gives updateCharacterSelectProcessCode.
enum {
    MAIN_MENU_PROCESS_OPEN = 0x54,
    MAIN_MENU_PROCESS_MOVE = 0x56,
    MAIN_MENU_PROCESS_CONFIRM = 0x58,
};

// The rows of the main menu, in menuCursors.mainMenu.
enum {
    MAIN_MENU_OPTION_EXHIBITION,
    MAIN_MENU_OPTION_CHALLENGE,
    MAIN_MENU_OPTION_TOY_FIELD,
    MAIN_MENU_OPTION_MINIGAMES,
    MAIN_MENU_OPTION_PRACTICE,
#if VERSION <= VERSION_JP
    MAIN_MENU_OPTION_DICTIONARY,
#endif
    MAIN_MENU_OPTION_RECORDS,
    MAIN_MENU_OPTION_OPTIONS,
    MAIN_MENU_OPTION_COUNT
};


static u8 mainMenuStep[0x380];
u8 lbl_2_bss_D988[0x360]; // common, unreferenced


DebugMenuText debugMenuText_mainMenu = {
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

MatchFileDescriptor MenuCommonTexFiles_mainMenu[1] = {
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
};
static MatchFileDescriptor helpTextFileDescriptorMainMenu[1] = {
    { ASSET_TEX_HELP_TEXT_PAGES },
};
static MatchFileDescriptor optionsTextFileDescriptorMainMenu[1] = {
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
};
static MatchFileDescriptor TeamLogoFiles_mainMenu[13] = {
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


#if VERSION >= VERSION_US
char mainMenuModeNames[7][0x20] = {
    "EXHIBITION", "CHALLENGE", "TOY FIELD", "MINI GAME", "TRAINING", "RECORD", "GAME OPTION",
};
#else
u32 lbl_2_data_544_GYQJ01[1] = { 0 };
char mainMenuModeNames[8][0x20] = {
    "EXHIBITION", "CHALLENGE", "TOY FIELD", "MINI GAME", "TRAINING", "BASEBALL DICTIONARY", "RECORD", "GAME OPTION",
};
char newGameContinueLabels[2][0x20] = { "NEW_GAME", "CONTINUE" };
static MatchFileDescriptor lbl_2_data_688[1] = {
    { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP },
};
#endif

// .text:0x00003204 size:0x38 mapped:0x80642298
void randomizeRestOfMatchSetup(void) {
    randomizeMatchSetup(g_TeamManagement.loadMatchRelInd, TRUE, TRUE);
}

static inline void markLockedCharactersTaken(void) {
    s32 i;
    s32 j;
    s32 locked;

    for (i = 0; i < 6; i++) {
        locked = !g_d_GameSettings.characterUnlocked[i];
        for (j = 0; j < NUM_CHOOSABLE_CHARACTERS; j++) {
            if (unlockableCharacter_noDupeNoGapCharID[i] == characterStaticIndexes[j].requirementRow) {
                Static_Stats_Tables.charOnCharacterGridSelected[j] = locked;
            }
        }
    }
}

// .text:0x00002FC0 size:0x244 mapped:0x80642054
// Fills in the teams and stadium at random, from the given MENU_SCREEN on.
void randomizeMatchSetup(u8 screen, BOOL finish, BOOL rebuild) {
    int team;
    u8 *taken;

    switch (screen) {
    case MENU_SCREEN_CAPTAIN_SELECT:
        pickRandomDemoCaptains();
        if (!rebuild) {
            break;
        }
        /* fallthrough */
    case MENU_SCREEN_CHARACTER_SELECT:
        taken = Static_Stats_Tables.charOnCharacterGridSelected;
        memset(taken, 0, sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            E(int, CHAR_ID) captain = Static_Stats_Tables.captainSelectedID[team];
            taken[captain] = TRUE;
        }
        markLockedCharactersTaken();

#if VERSION < VERSION_JP // the demos always use the two fixed teams
        setDemoRosterFromCaptain();
        fn_2_1DC4(); // empty; that the demos call it here is a guess
#else
        draftRandomDemoTeam(0);
        draftRandomDemoTeam(1);
#endif
        copyInfoToInMemRoster();
        teamLogoDetermination(0);
        teamLogoDetermination(1);
        assignFieldingPositions(0);
        assignFieldingPositions(1);
        assignBattingOrder(0);
        assignBattingOrder(1);
        setCaptainLocInRoster();

        if (!rebuild) {
            break;
        }
        /* fallthrough */
    case MENU_SCREEN_STADIUM_SELECT:
        selectRandomStadium();
        if (finish) {
            setDemoMatchSettings();
        }
        break;
    case MENU_SCREEN_TEAM_MANAGEMENT:
    default:
        break;
    }
}

// .text:0x00002D1C size:0x2A4 mapped:0x80641DB0
void setDemoRosterWarioVsDK(void) {
    s32 team;
    s32 slot;

    Static_Stats_Tables.captainSelectedID[0] = CHAR_ID_WARIO;
    Static_Stats_Tables.captainSelectedID[1] = CHAR_ID_DK;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
            cursorPositions.roster.rosterCharID[team][slot] = demoRostersWarioDK[team][slot];
            cursorPositions.roster.chemWCaptain[team][slot] =
                Static_Stats_Tables.characterStats[demoRostersWarioDK[team][slot] / CHAR_STATS_PER_ROW][demoRostersWarioDK[team][slot] % CHAR_STATS_PER_ROW]
                    .chemistryByCharacter[Static_Stats_Tables.captainSelectedID[team]];
        }
    }

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
            lineUpInfoStruct[team][slot].fieldingPosition = slot;
            lineUpInfoStruct[team][slot].battingOrder = slot;
            lineUpInfoStruct[team][slot].rosterSlot = slot;
        }
    }
}

// .text:0x00002BB8 size:0x164 mapped:0x80641C4C
void setDemoRosterFromCaptain(void) {
    // chemistryByCharacter[] compiles differently here, so chemistry is indexed as bytes.
    int team;
    int slot;
    E(s16, CHAR_ID) id;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
            if (Static_Stats_Tables.captainSelectedID[team] == CHAR_ID_MARIO) {
                id = demoRostersMarioWario[slot];
                cursorPositions.roster.rosterCharID[team][slot] = id;
                cursorPositions.roster.chemWCaptain[team][slot] =
                    ((u8 *)&Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistry)
                        [Static_Stats_Tables.captainSelectedID[team]];
            } else {
                id = demoRostersMarioWario[slot + PLAYERS_PER_TEAM];
                cursorPositions.roster.rosterCharID[team][slot] = id;
                cursorPositions.roster.chemWCaptain[team][slot] =
                    ((u8 *)&Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistry)
                        [Static_Stats_Tables.captainSelectedID[team]];
            }

            lineUpInfoStruct[team][slot].rosterSlot = lineUpInfoStruct[team][slot].battingOrder =
                lineUpInfoStruct[team][slot].fieldingPosition = slot;
        }

        calcStartingChemStars(team);
    }
}

// .text:0x000027E0 size:0x3D8 mapped:0x80641874
void mainMenuScreen(void) {
    u16 state;
    s16 cardResult;

    state = mainMenuStep[0];

    switch (state) {
    case MAIN_MENU_STEP_INIT:
        clearModelState();

        switch (menuControlVariables->previousScreen) {
        case MENU_SCREEN_RECORDS:
            mainMenuStep[0] = MAIN_MENU_STEP_SAVE_MEMORY_MARKS;
            return;
        case MENU_SCREEN_OPTIONS:
        case MENU_SCREEN_CAPTAIN_SELECT:
        case MENU_SCREEN_STADIUM_SELECT:
            mainMenuStep[0] = MAIN_MENU_STEP_RUN;
            return;
        case MENU_SCREEN_CHALLENGE_SAVE_SELECT:
            if (Static_Stats_Tables.saveSelectMode == 0) {
                mainMenuStep[0] = MAIN_MENU_STEP_RUN;
                return;
            }
            break;
        }

        resetMenuMusic();
        mainMenu_resetSceneFlags();
        Static_Stats_Tables.screenVisited[0] = 0;
        Static_Stats_Tables.screenVisited[1] = 0;
        Static_Stats_Tables.screenVisited[2] = 0;
        Static_Stats_Tables.screenVisited[3] = 0;
        Static_Stats_Tables.gameSettingsInitialized = 0;
        Static_Stats_Tables._4705[0] = 0;
        Static_Stats_Tables._4705[1] = 0;
        Static_Stats_Tables._4705[2] = 0;
        Static_Stats_Tables.screenVisited[0] = 1;

        if (menuControlVariables->previousScreen != MENU_SCREEN_TITLE) {
            requestMenuSoundGroupLoad(currentDrawingItem);
        }

        mainMenuStep[0]++;
        break;

    case MAIN_MENU_STEP_START_FILE_QUEUE:
        mainMenuStep[0] = state + 1;
        /* fallthrough */
    case MAIN_MENU_STEP_WAIT_FILE_QUEUE:
        if (updateFileLoadQueue() != 0) {
            mainMenuStep[0]++;
        }
        break;

    case MAIN_MENU_STEP_SAVE_MEMORY_MARKS:
        saveMenuMemoryStackRange();
        mainMenuStep[0]++;
        break;

    case MAIN_MENU_STEP_LOAD_TEXT:
        if (loadTestTextFile() == 0) {
            mainMenuStep[0]++;
        }
        break;

    case MAIN_MENU_STEP_LOAD_BACKGROUND:
        if (loadUIContainer(MenuCommonTexFiles_mainMenu, MENU_UI_TAG_COMMON_TEXTURES) != 0) {
            mainMenuStep[0]++;
        }
        break;

    case MAIN_MENU_STEP_LOAD_HELP_TEXT:
        if (loadUIContainer(helpTextFileDescriptorMainMenu, MENU_UI_TAG_HELP_TEXT) != 0) {
            mainMenuStep[0]++;
        }
        break;

    case MAIN_MENU_STEP_LOAD_OPTIONS_TEXT:
        if (loadUIContainer(optionsTextFileDescriptorMainMenu, MENU_UI_TAG_OPTIONS_TEXT) != 0) {
            mainMenuStep[0]++;
        }
        break;

    case MAIN_MENU_STEP_LOAD_TEAM_LOGOS:
        if (loadUIContainer(TeamLogoFiles_mainMenu, MENU_UI_TAG_TEAM_LOGOS) != 0) {
            if (menuControlVariables->previousScreen == MENU_SCREEN_TITLE) {
                mainMenuStep[0] = MAIN_MENU_STEP_START_MUSIC;
            } else {
                mainMenuStep[0]++;
            }
        }
        break;

    case MAIN_MENU_STEP_CHECK_CARD:
        if (Static_Stats_Tables._48B4[0] != 0) {
            if (startupCardCheckDone == 0) {
                startMemoryCardCheck();
            }
            mainMenuStep[0]++;
        } else {
            mainMenuStep[0] = MAIN_MENU_STEP_START_MUSIC;
        }
        break;

    case MAIN_MENU_STEP_WAIT_CARD:
        if (startupCardCheckDone == 0) {
            cardResult = currentDrawingItem->state;
            if (cardResult == 1 || cardResult == 0xB) {
                startupCardCheckDone = 1;
#if VERSION < VERSION_JP // the demos also open Bowser's Castle
                superstarUnlocked[UNLOCK_BOWSERS_CASTLE] = 1;
#endif
                superstarUnlocked[0xDE] = 1;
                superstarUnlocked[0xDF] = 1;
                superstarUnlocked[0xE0] = 1;
                superstarUnlocked[0xE1] = 1;
                superstarUnlocked[0xE2] = 1;
                superstarUnlocked[0xE3] = 1;
                mainMenuStep[0]++;
            }
        } else {
            mainMenuStep[0] = state + 1;
        }
        break;

    case MAIN_MENU_STEP_START_MUSIC:
        if (menuControlVariables->previousScreen != MENU_SCREEN_OPTIONS && menuMusic.playing == 0) {
            insertSceneTask(startMenuMusic, 0x1000);
        }
#if VERSION <= VERSION_JP
        menuCursors.mainMenu = 0;
        menuCursors.mainMenuPrev = 0;
#endif
        menuControlVariables->currentState = MAIN_MENU_RESET;
        mainMenuStep[0]++;
        break;

    case MAIN_MENU_STEP_RUN:
        mainMenu_update();
        break;
    }
}

// miniGameStadiumIndicator value for the practice stadium variant (0 game, 1 minigame, 2 practice: stadium_viewer.h).
#define STADIUM_VARIANT_PRACTICE 2
#define playMenuSfx(id) sndFXStartEx(id, menuFxVolumes[(id) - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0)

#if VERSION >= VERSION_US
static inline void selectMode(void) {
    switch (menuCursors.mainMenu) {
    case MAIN_MENU_OPTION_EXHIBITION:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_EXHIBITION;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_EXHIBITION_GAME;
        break;
    case MAIN_MENU_OPTION_CHALLENGE:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_CHALLENGE;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_CHALLENGE;
        break;
    case MAIN_MENU_OPTION_MINIGAMES:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_MINIGAMES;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_MINIGAMES;
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
        break;
    case MAIN_MENU_OPTION_TOY_FIELD:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_TOY_FIELD;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_TOY_FIELD;
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
        break;
    case MAIN_MENU_OPTION_PRACTICE:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_PRACTICE;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_PRACTICE;
        g_d_GameSettings.StadiumID = STADIUM_ID_MARIO_STADIUM;
        g_d_GameSettings.miniGameStadiumIndicator = STADIUM_VARIANT_PRACTICE;
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
        break;
    case MAIN_MENU_OPTION_OPTIONS:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_OPTIONS;
        break;
    case MAIN_MENU_OPTION_RECORDS:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_RECORDS;
        break;
    }

    menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
    updateCharacterSelectProcessCode(0, MAIN_MENU_PROCESS_CONFIRM);
}
#else
void mainMenu_selectMode(void);
#define selectMode mainMenu_selectMode
#endif

// The A, B and up/down presses of player 1 on the mode list.
static inline void handleInput(void) {
    controllerInputStruct input;

    memset(&input, 0, sizeof(input));
    input.currentHeldInput = Static_Stats_Tables.controllerInputs[0].currentHeldInput;
    input.newInput = Static_Stats_Tables.controllerInputs[0].newInput;
    input.processedInput = Static_Stats_Tables.controllerInputs[0].processedInput;

    if (gameSetUpStep.preventCursorMovement[0] != 0) {
        return;
    }

    if (input.newInput & INPUT_BUTTON_A) {
        selectMode();
        g_System.titlePort = 0;
        playMenuSfx(MENU_SFX_CONFIRM);
        return;
    }

    if (input.newInput & INPUT_BUTTON_B) {
        g_System.bootEntry = BOOT_ENTRY_TITLE;
        Static_Stats_Tables.sceneAlive = 0;
        menuControlVariables->currentState = MAIN_MENU_BACK_TO_TITLE;
        playMenuSfx(MENU_SFX_CANCEL);
        return;
    }

    if ((input.processedInput & INPUT_BUTTON_UP) || (input.processedInput & INPUT_BUTTON_DOWN)) {
        menuCursors.mainMenuPrev = menuCursors.mainMenu;

        if (Static_Stats_Tables.controllerInputs[0].processedInput & INPUT_BUTTON_UP) {
            if (--menuCursors.mainMenu < 0) {
                menuCursors.mainMenu = MAIN_MENU_OPTION_COUNT - 1;
            }
        } else if (Static_Stats_Tables.controllerInputs[0].processedInput & INPUT_BUTTON_DOWN) {
            if (++menuCursors.mainMenu == MAIN_MENU_OPTION_COUNT) {
                menuCursors.mainMenu = 0;
            }
        }

#if VERSION < VERSION_JP // the demos skip every row except Exhibition and Mini Games
        do {
            if (Static_Stats_Tables.controllerInputs[0].processedInput & INPUT_BUTTON_UP) {
                if (--menuCursors.mainMenu < 0) {
                    menuCursors.mainMenu = MAIN_MENU_OPTION_COUNT - 1;
                }
            } else if (Static_Stats_Tables.controllerInputs[0].processedInput & INPUT_BUTTON_DOWN) {
                if (++menuCursors.mainMenu == MAIN_MENU_OPTION_COUNT) {
                    menuCursors.mainMenu = 0;
                }
            }
        } while (menuCursors.mainMenu != MAIN_MENU_OPTION_EXHIBITION && menuCursors.mainMenu != MAIN_MENU_OPTION_MINIGAMES);
#endif

        updateCharacterSelectProcessCode(0, MAIN_MENU_PROCESS_MOVE);
        playMenuSfx(MENU_SFX_CURSOR);
    }
}

// Frees what the main menu loaded.
static inline void unloadMainMenuFiles(void) {
    freeUIContainer(MENU_UI_TAG_TEAM_LOGOS);
    freeUIContainer(MENU_UI_TAG_OPTIONS_TEXT);
    freeUIContainer(MENU_UI_TAG_HELP_TEXT);
    freeUIContainer(MENU_UI_TAG_COMMON_TEXTURES);
    setMemoryStackRange((int)Static_Stats_Tables.menuStackLo, (int)Static_Stats_Tables.menuStackHi);
}

static inline void clearGameSetupState(void) {
    memset(&gameSetUpStep.stepFlags[0][0], 0, 0x54);
    gameSetUpStep.preventCursorMovement[1] = 0;
    gameSetUpStep.preventCursorMovement[0] = 0;
    memset(&g_MatchInfo, 0, 0x3A);
    memset(Static_Stats_Tables.charIsStarred, 0, sizeof(Static_Stats_Tables.charIsStarred));
    memset(&menuNumber, 0, sizeof(menuNumber));
#if VERSION < VERSION_JP // the demos never use a memory card
    cardCheck.cardDeclined = TRUE;
#endif
}

// .text:0x00001F30 size:0x8B0 mapped:0x80640FC4
void mainMenu_update(void) {
    switch (menuControlVariables->currentState) {
    case MAIN_MENU_RESET:
#if VERSION < VERSION_JP // the demos fade the menu in here
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
#endif
        if (menuControlVariables->previousScreen < MENU_SCREEN_MAIN_MENU) {
            assignPlayerPorts();
        }

        clearGameSetupState();
#if VERSION >= VERSION_US
        memset(&Static_Stats_Tables.savedMainMenuCursor, 0, 2);
        menuCursors.mainMenu = Static_Stats_Tables.savedMainMenuCursor;
        menuCursors.mainMenuPrev = Static_Stats_Tables.savedMainMenuPrevCursor;
#else
        menuCursors.mainMenu = 0;
        menuCursors.mainMenuPrev = 0;
#endif
        g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_1_PLAYER_GAME;
        gameSetUpStep.screen = SET_UP_SCREEN_NONE;
        memset(&gameSetUpStep.stepFlags[0][0], 0, 6);
        Static_Stats_Tables.sceneAlive = 0xFF;
        mainMenu_startButtonScene();
        updateCharacterSelectProcessCode(0, MAIN_MENU_PROCESS_OPEN);
        menuControlVariables->currentState++;
        break;

    case MAIN_MENU_START:
        menuControlVariables->currentState++;
        break;

    case MAIN_MENU_INPUT:
        handleInput();
        break;

    case MAIN_MENU_OPTION_SELECTED:
        if (gameSetUpStep.preventCursorMovement[0] != 0) {
            break;
        }
#if VERSION >= VERSION_US
        Static_Stats_Tables.savedMainMenuCursor = menuCursors.mainMenu;
        Static_Stats_Tables.savedMainMenuPrevCursor = menuCursors.mainMenuPrev;

        switch (Static_Stats_Tables.mainMenuOptionSelectedIndex) {
        case MAIN_MENU_OPTION_EXHIBITION:
            fn_80021AC8();
            startTeamPanelTasks();
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
            break;
        case MAIN_MENU_OPTION_TOY_FIELD:
        case MAIN_MENU_OPTION_MINIGAMES:
        case MAIN_MENU_OPTION_PRACTICE:
            menuControlVariables->currentState = MAIN_MENU_LEAVE_FOR_GAME;
            break;
        case MAIN_MENU_OPTION_OPTIONS:
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_OPEN_OPTIONS;
            break;
        case MAIN_MENU_OPTION_RECORDS:
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_OPEN_RECORDS;
            break;
        case MAIN_MENU_OPTION_CHALLENGE:
            Static_Stats_Tables.saveSelectMode = 0;
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
            break;
        }

        Static_Stats_Tables.sceneAlive = 0;
#else
        switch (Static_Stats_Tables.mainMenuOptionSelectedIndex) {
        case MAIN_MENU_OPTION_EXHIBITION:
            Static_Stats_Tables.sceneAlive = 0;
            fn_80021AC8();
            startTeamPanelTasks();
#if VERSION >= VERSION_JP // the demos don't fade out to captain select
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
#endif
            menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
            break;
        case MAIN_MENU_OPTION_TOY_FIELD:
            Static_Stats_Tables.sceneAlive = 0;
#if VERSION < VERSION_JP // the demos fade out here instead of in mainMenu_selectMode
            changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
#endif
            menuControlVariables->currentState = MAIN_MENU_LEAVE_FOR_GAME;
            break;
        case MAIN_MENU_OPTION_MINIGAMES:
            Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_MINIGAMES;
            Static_Stats_Tables.sceneAlive = 0;
#if VERSION < VERSION_JP // the demos fade here, not when the row is chosen
            changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
#endif
            menuControlVariables->currentState = MAIN_MENU_LEAVE_FOR_GAME;
            break;
        case MAIN_MENU_OPTION_PRACTICE:
            Static_Stats_Tables.sceneAlive = 0;
#if VERSION < VERSION_JP // the demos fade here, not when the row is chosen
            changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
#endif
            menuControlVariables->currentState = MAIN_MENU_LEAVE_FOR_GAME;
            break;
        case MAIN_MENU_OPTION_OPTIONS:
            Static_Stats_Tables.sceneAlive = 0;
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
#if VERSION >= VERSION_JP // the demos don't fade out to the options
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
#endif
            menuControlVariables->currentState = MAIN_MENU_OPEN_OPTIONS;
            break;
        case MAIN_MENU_OPTION_DICTIONARY:
            Static_Stats_Tables.sceneAlive = 0;
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_OPEN_DICTIONARY;
            break;
        case MAIN_MENU_OPTION_RECORDS:
            Static_Stats_Tables.sceneAlive = 0;
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_OPEN_RECORDS;
            break;
        case MAIN_MENU_OPTION_CHALLENGE:
            Static_Stats_Tables.sceneAlive = 0;
            Static_Stats_Tables.saveSelectMode = 0;
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
            break;
        }
#endif
        break;

#if VERSION < VERSION_JP // a step the demos never reach
    case MAIN_MENU_NEW_OR_CONTINUE_UNUSED:
        switch (Static_Stats_Tables.mainMenuOptionSelectedIndex) {
        case 0:
            Static_Stats_Tables.saveSelectMode = 0;
            Static_Stats_Tables.sceneAlive = 0;
            startTeamPanelTasks();
            menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
            break;
        case 1:
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            Static_Stats_Tables.sceneAlive = 0;
            Static_Stats_Tables.saveSelectMode = 1;
            menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
            break;
        }
        break;
#endif

    case MAIN_MENU_BACK_TO_TITLE:
        Static_Stats_Tables._48B4[0] = 0;
        startupCardCheckDone = 0;
        stopMenuMusic();
        unloadMainMenuFiles();
        changeScreenVariables(MENU_SCREEN_TITLE);
        mainMenuStep[0] = MAIN_MENU_STEP_INIT;
        break;

    case MAIN_MENU_BACK_TO_TITLE_UNUSED:
        Static_Stats_Tables.sceneAlive = 0;
        changeScreenVariables(MENU_SCREEN_TITLE);
        Static_Stats_Tables._48B4[0] = 0;
        startupCardCheckDone = 0;
        break;

    case MAIN_MENU_CHANGE_SCREEN:
        Static_Stats_Tables.mode = g_d_GameSettings.GameModeSelected;
        Static_Stats_Tables.player2Ind = g_d_GameSettings.p2_CPU_match_code;
        g_d_GameSettings.exhibitionMatchInd = TRUE;

        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME) {
            changeScreenVariables(MENU_SCREEN_CAPTAIN_SELECT);
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            if (cardCheck.cardDeclined != 0) {
                g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_1_PLAYER_GAME;
                changeScreenVariables(MENU_SCREEN_STADIUM_SELECT);
            } else {
                changeScreenVariables(MENU_SCREEN_CHALLENGE_SAVE_SELECT);
            }
        } else {
            stopMenuMusic();
            unloadMainMenuFiles();
            popAllButCommonSoundGroup();
            freeMemoryBlock(audioFileDescriptors.files[0x25]);
            changeScreenVariables(MENU_SCREEN_EXIT);
        }

        mainMenuStep[0] = MAIN_MENU_STEP_INIT;
        break;

    case MAIN_MENU_LEAVE_FOR_GAME:
        Static_Stats_Tables.removeMenuBackground = 1;
        Static_Stats_Tables.removeTeamPanels = 1;
        menuControlVariables->currentState = MAIN_MENU_CHANGE_SCREEN;
        break;

    case MAIN_MENU_OPEN_OPTIONS:
        changeScreenVariables(MENU_SCREEN_OPTIONS);
        mainMenuStep[0] = MAIN_MENU_STEP_INIT;
        break;

    case MAIN_MENU_OPEN_DICTIONARY:
        stopMenuMusic();
        unloadMainMenuFiles();
        popAllButCommonSoundGroup();
        freeMemoryBlock(audioFileDescriptors.files[0x25]);
        changeScreenVariables(MENU_SCREEN_DICTIONARY);
        mainMenuStep[0] = MAIN_MENU_STEP_INIT;
        break;

    case MAIN_MENU_OPEN_RECORDS:
        unloadMainMenuFiles();
        changeScreenVariables(MENU_SCREEN_RECORDS);
        mainMenuStep[0] = MAIN_MENU_STEP_INIT;
        break;
    }
}

// .text:0x00001DC8 size:0x168 mapped:0x80640E5C
#if VERSION >= VERSION_US
void mainMenu_selectMode(void) {
    selectMode();
}
#else
void mainMenu_selectMode(void) {
    switch (menuCursors.mainMenu) {
    case MAIN_MENU_OPTION_EXHIBITION:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_EXHIBITION;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_EXHIBITION_GAME;
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_CHALLENGE:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_CHALLENGE;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_CHALLENGE;
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_MINIGAMES:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_MINIGAMES;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_MINIGAMES;
#if VERSION >= VERSION_JP // the demos start the fade in mainMenu_update
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
#endif
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_TOY_FIELD:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_TOY_FIELD;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_TOY_FIELD;
#if VERSION >= VERSION_JP // the demos fade in mainMenu_update
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
#endif
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_PRACTICE:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_PRACTICE;
        g_d_GameSettings.GameModeSelected = GAME_TYPE_PRACTICE;
        g_d_GameSettings.StadiumID = STADIUM_ID_MARIO_STADIUM;
        g_d_GameSettings.miniGameStadiumIndicator = STADIUM_VARIANT_PRACTICE;
#if VERSION >= VERSION_JP // the demos fade in mainMenu_update
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
#endif
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_OPTIONS:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_OPTIONS;
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_DICTIONARY:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_DICTIONARY;
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    case MAIN_MENU_OPTION_RECORDS:
        Static_Stats_Tables.mainMenuOptionSelectedIndex = MAIN_MENU_OPTION_RECORDS;
        menuControlVariables->currentState = MAIN_MENU_OPTION_SELECTED;
        break;
    }

    updateCharacterSelectProcessCode(0, MAIN_MENU_PROCESS_CONFIRM);
}
#endif

// .text:0x00001DC4 size:0x4 mapped:0x80640E58
void fn_2_1DC4(void) {
    return;
}

// .text:0x00001D54 size:0x70 mapped:0x80640DE8
void moveCursorVertical(int *cursor, u8 port, int count) {
    u16 input = Static_Stats_Tables.controllerInputs[port].processedInput;

    if (input & INPUT_BUTTON_UP) {
        *cursor = *cursor - 1;
        if (*cursor < 0) {
            *cursor = count - 1;
        }
    } else if (input & INPUT_BUTTON_DOWN) {
        *cursor = *cursor + 1;
        if (*cursor == count) {
            *cursor = 0;
        }
    }
}

// .text:0x00001D28 size:0x2C mapped:0x80640DBC
void mainMenu_resetSceneFlags(void) {
    Static_Stats_Tables.sceneAlive = 0xFF;
    Static_Stats_Tables.saveSelectMode = 0;
    Static_Stats_Tables.selectedChallengeFile = 0;
    Static_Stats_Tables.captainModelSource = 3;
    Static_Stats_Tables.menuMusicStopRequested = 0;
}

// .text:0x00001C34 size:0xF4 mapped:0x80640CC8
void cursorSndFx(u16 button) {
    switch (button) {
    case INPUT_BUTTON_A:
        playMenuSfx(MENU_SFX_CONFIRM);
        break;
    case INPUT_BUTTON_B:
        playMenuSfx(MENU_SFX_CANCEL);
        break;
    case INPUT_BUTTON_LEFT:
    case INPUT_BUTTON_RIGHT:
    case INPUT_BUTTON_DOWN:
    case INPUT_BUTTON_UP:
        playMenuSfx(MENU_SFX_CURSOR);
        break;
    case INPUT_TRIGGER_R:
    case INPUT_TRIGGER_L:
        break;
    case INPUT_BUTTON_X:
    case INPUT_BUTTON_Y:
        break;
    }
}

// .text:0x00001BAC size:0x88 mapped:0x80640C40
void resetGameSetupState(void) {
    clearGameSetupState();
}

// .text:0x00001A88 size:0x124 mapped:0x80640B1C
void assignPlayerPorts(void) {
    int port;
    int count;

    Static_Stats_Tables.playerNumberByPort[0] = 0;
    count = 1;

    for (port = 1; port < PAD_MAX_CONTROLLERS; port++) {
        if (g_PadInput[port].err != -1) {
            Static_Stats_Tables.playerNumberByPort[count++] = port;
        }
    }

    while (count < PAD_MAX_CONTROLLERS) {
        Static_Stats_Tables.playerNumberByPort[count++] = -1;
    }
}

// .text:0x00001800 size:0x288 mapped:0x80640894
void mainMenu_handleInputCopy(void) {
    handleInput();
}

// .text:0x00001578 size:0x288 mapped:0x8064060C
void mainMenu_handleInput(void) {
    handleInput();
}
