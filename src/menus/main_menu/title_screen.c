#include "menus/main_menu/title_screen.h"
#include "menus/main_menu/main_menu.h"
#include "menus/system/yd_step.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "main/frontend/game_settings_screen.h"
#include "Dolphin/os.h"
#include "menus/system/debug_menu_text.h"
#include "game/match_setup/match_loading.h"
#include "menus/system/menu_screen.h"
#include "main/ui/scene_transition.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mcard/mcard_scene.h"
#include "main/frontend/boot_scenes.h"
#include "main/frontend/game_settings_values.h"
#include "main/sound/menu_sound.h"
#include "main/sound/sound_setup.h"
#include "static/menu_control.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_title_screen
#include "header_rep_data.h"

enum {
    TITLE_STATE_LOAD = 0,
    TITLE_STATE_WAIT = 1,
    TITLE_STATE_CHECK_CARD = 2, // on to the main menu
    TITLE_STATE_START_DEMO = 3
};

// What the title scene reports.
enum {
    TITLE_RESULT_NONE = 0,
    TITLE_RESULT_START = 2,
    TITLE_RESULT_DEMO = 3
};

// TitleScreenWork.cardStep
enum {
    TITLE_CARD_START = 0,
    TITLE_CARD_WAIT = 1,
    TITLE_CARD_DONE = 2
};

typedef struct TitleScreenWork {
    /* 0x00 */ u8 _pad00[0x10];
    /* 0x10 */ u16 state;
    /* 0x12 */ u8 _pad12[6];
    /* 0x18 */ u16 cardStep;
    /* 0x1A */ u8 _pad1A[0xBA8 - 0x1A];
} TitleScreenWork; // size 0xBA8

typedef struct TitlePrompt {
    /* 0x00 */ u8 _pad00[0x3B];
    /* 0x3B */ u8 result;
} TitlePrompt;

TitleScreenWork titleScreenWork;
static u8 lbl_2_bss_B2C4[0x37C];
static TitlePrompt *titlePrompt;

DebugMenuText debugMenuText_titleScreen = {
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

static MatchFileDescriptor MenuCommonTexFiles_titleScreen[1] = {
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
};
static MatchFileDescriptor helpTextFileDescriptorTitleScreen[1] = {
    { ASSET_TEX_HELP_TEXT_PAGES },
};
static MatchFileDescriptor optionsTextFileDescriptorTitleScreen[1] = {
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
};
static MatchFileDescriptor TeamLogoFiles_titleScreen[13] = {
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

char titleScreenPracticeModeNames[8][0x20] = {
    "BATTING", "DEFENCE", "RUN", "FALL", "BATTING_2", "DEFENCE_2", "RUN_2", "FALL_2",
};

char titleScreenInningCountNames[5][0x20] = {
    "ONE   INNING", "THREE INNING", "FIVE  INNING", "SEVEN INNING", "NINE  INNING",
};

char titleScreenOnOffNames[2][0x20] = {
    "OFF", "ON",
};

char titleScreenManualAutoNames[2][0x20] = {
    "MANUAL", "AUTO",
};

char titleScreenNoYesNames[2][0x20] = {
    "NO", "YES",
};

char titleScreenNormalEasyNames[2][0x20] = {
    "NORMAL", "EASY",
};

char titleScreenFirstLastNames[2][0x8] = {
    "FIRST", "LAST",
};

char titleScreenDifficultyNames[4][0x20] = {
    "EASY      MODE", "NORMAL    MODE", "HARD      MODE", "VERY HARD MODE",
};

char titleScreenOptionNames[8][0x20] = {
    "MUSIC", "SOUND", "VIBRATION", "MONAURAL", "STEREO", "SURROUND", "ON", "OFF",
};


// .text:0x0008EEC8 size:0x22C mapped:0x806CDF5C
void titleScreen(void) {
    TitleScreenWork *work = &titleScreenWork;
    switch (work->state) {
    case TITLE_STATE_LOAD:
        if (menuControlVariables->previousScreen != MENU_SCREEN_MAIN_MENU) {
            requestMenuSoundGroupLoad(currentDrawingItem);
        }
        titlePrompt = (struct TitlePrompt*)startBootScenes();
        work->state = TITLE_STATE_WAIT;
        break;
    case TITLE_STATE_WAIT:
        switch (titlePrompt->result) {
        case TITLE_RESULT_NONE:
        case 1:
            break;
        case TITLE_RESULT_START:
            titlePrompt->result = TITLE_RESULT_NONE;
            work->state = TITLE_STATE_CHECK_CARD;
            break;
        case TITLE_RESULT_DEMO:
            titlePrompt->result = TITLE_RESULT_NONE;
            work->state = TITLE_STATE_START_DEMO;
            break;
        }
        break;
    case TITLE_STATE_CHECK_CARD:
        title_checkMemoryCard();
        break;
    case TITLE_STATE_START_DEMO:
        title_setupDemoMatch();
        changeScene(SCENE_TRANSITION_RANDOM_OUT, MENU_SCENE_DURATION);
        changeScreenVariables(MENU_SCREEN_EXIT);
        break;
    }
}
// .text:0x0008EDC4 size:0x104 mapped:0x806CDE58
void title_checkMemoryCard(void) {
    TitleScreenWork *work = &titleScreenWork;
    switch (work->cardStep) {
#if VERSION >= VERSION_JP // the demos don't check the memory card
    case TITLE_CARD_START:
        if (cardCheck.startupCheckDone == 0) {
            g_System.rumbleOn = TRUE;
            startMemoryCardCheck();
            work->cardStep++;
            break;
        }
        // Fall through.
    case TITLE_CARD_WAIT:
        if (cardCheck.startupCheckDone == 0) {
            s16 cardResult = currentDrawingItem->state;
            if (cardResult == MCARD_RESULT_OK || cardResult == MCARD_RESULT_DECLINED) {
                if (cardResult != MCARD_RESULT_OK) {
                    setSoundOutputMode((u8)OSGetSoundMode());
                }
                cardCheck.startupCheckDone = TRUE;
                work->cardStep++;
            }
            break;
        }
        // Fall through.
    case TITLE_CARD_DONE:
#else
    case TITLE_CARD_START:
#endif
        work->cardStep = TITLE_CARD_START;
        titleScreenWork.state = TITLE_STATE_LOAD;
        changeScreenVariables(MENU_SCREEN_MAIN_MENU);
        break;
    }
}

// .text:0x0008ED4C size:0x78 mapped:0x806CDDE0
void title_setupDemoMatch(void) {
    g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_CPU_VS_CPU;
    g_d_GameSettings.home_AwaySetting = 0;
    randomizeMatchSetup(MENU_SCREEN_CAPTAIN_SELECT, FALSE, TRUE);
    resetGameSettingsToDefaults();
    gameSettings.value[GAME_SETTING_INNINGS] = 0;
    resetGameSettingsToDefaults();
    inningSetting.inningCount = 3;
    g_d_GameSettings.GameModeSelected = GAME_TYPE_DEMO;
}
