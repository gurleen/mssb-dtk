#define REP_HEADER_DATA_FN getRepHeaderData_menus_team_select_ui
#include "menus/character_select/team_select_ui.h"
#include "main/challenge/unlocks.h"
#include "main/frontend/character_select.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/team_management/team_state.h"
#include "game/challenge/challenge_state.h"
#include "main/text/text.h"
#include "main/frontend/cursor_lock.h"
#include "main/ui/spani_default.h"
#include "main/team_management/orderchange.h"
#include "menus/character_select/css_work.h"
#include "menus/character_select/menu_cursors.h"
#include "main/ui/ui_records.h"
#include "menus/captain_select/captain_model_load.h"
#include "menus/system/menu_screen.h"
#include "main/frontend/mb_subfunc.h"
#include "static/menu_control.h"
#include "menus/character_select/character_select.h"
#include "main/frontend/process_code_update.h"
#include "main/sound/sound_ids.h"
#include "musyx/musyx.h"
#include "menus/character_select/scene_anim.h"
#include "main/frontend/game_set_up_step.h"
#include "main/sound/sound_setup.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "game/match_setup/match_loading.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/file/assets.h"
#include "header_rep_data.h"

/* The Japanese release has the dictionary on the main menu, as option 5. */
#define MAIN_MENU_OPTIONS US_JP(7, 8)
/* gameSetUpStep.stepFlags row of the main menu cursor animations. */
#define MAIN_MENU_STEP_ROW 1

// Rows of menuBackgroundLayout.
enum {
    REC_MENU_BG_IN = 0,           // the new background; plays forward
    REC_MENU_BG_OUT = 1,          // the old background; plays back
    REC_MENU_BG_CURRENT = 2,      // element: the new background
    REC_MENU_BG_PREVIOUS = 3,     // element: the old background
};

// The rows of cssTeamPanelLayout. CHANNEL_RECORD runs take one row per team.
// ROSTER_RECORD runs take nine rows per team, one per lineup position.
enum {
    REC_TEAM_PORT = 0x7A,             // the port number on the team's panel
    REC_TEAM_CONTROLLER_ICON = 0x18,  // the controller icon; a CPU team adds 4
    REC_LINEUP_CURSOR = 0x22,         // the cursor on each lineup slot
    REC_ROSTER_SLOT = 0x34,           // the animation of each roster slot
};

s32 mainMenuHeldCursor[0x37C / sizeof(s32)];
#if VERSION <= VERSION_JP
s32 lbl_2_bss_A844_GYQJ01;
#endif
s32 mainMenuCursorShown;

static char debugBatOrder_teamSelectUi[2][0x20] = { "BAT FIRST", "BAT LAST" };
static char debugFlPc_teamSelectUi[2][0x20] = { "FL", "PC" };
static char debugHands_teamSelectUi[4][4] = { "RR", "RL", "LR", "LL" };
static char debugOffOn_teamSelectUi[2][0x20] = { "OFF", "ON" };
static char debugMenuItems_teamSelectUi[5][0x20] = {
    "SELECT DEBUG MENU", "HIDE CHARA SET", "STAR PLAYER SET", "KOOPA STA FLAG SET", "CHALLE LEVEL FREE SET",
};
static char debugPortLabels_teamSelectUi[8][0x20] = {
    "1P >", "COM1>", "2P >", "COM2>", "3P >", "COM3>", "4P >", "COM4>",
};
static u32 debugColors_teamSelectUi[8] = { 0xFF0F, 0x880F, 0x0FFF, 0x088F, 0xF0FF, 0x808F, 0xF00F, 0x800F };
static s16 captainCharIDs_teamSelectUi[] = { 0, 4, 10, 6, 2, 9, 1, 5, 11, 17, 3, 19 };
CHECK_ROWS(captainCharIDs_teamSelectUi, NUM_CAPTAINS);
static u8 captainIconIndexes_teamSelectUi[] = { 0, 2, 6, 8, 4, 10, 1, 3, 7, 5, 9, 11 };
CHECK_ROWS(captainIconIndexes_teamSelectUi, NUM_CAPTAINS);
static u8 captainStarIconFrames[16] = { 0, 0, 6, 2, 8, 4, 10, 5, 11, 3, 9, 1, 7, 0, 0, 0 };
static u8 lbl_2_data_2B3B4[40] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6, 0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8, 7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

static MatchFileDescriptor MenuCommonTexFiles_teamSelectUi[16] = {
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

UIRecordDescriptor menuBackgroundLayout[6] = {
    UI_DESC(EU_VALUE(302, US_JP_DEMO(301, 297, 296)), UI_DESC_PLAYING, 22, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(302, US_JP_DEMO(301, 297, 296)), UI_DESC_PLAYING, 22, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(292, US_JP_DEMO(291, 287, 286)), UI_DESC_PLAYING, 22, 0, 1, 0),
    UI_DESC(EU_VALUE(292, US_JP_DEMO(291, 287, 286)), UI_DESC_STOPPED, 22, 1, 1, 0),
    UI_DESC(EU_VALUE(303, US_JP_DEMO(302, 298, 297)), UI_DESC_PLAYING, 21, UI_NO_PARENT, 1, 0),
    { UI_DESC_END },
};

UIRecordDescriptor cssTeamPanelLayout[DEMO_VALUE(241, 237)] = {
    UI_DESC(DEMO_VALUE(70, 71), UI_DESC_STOPPED, 20, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(70, 71), UI_DESC_STOPPED, 20, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(70, 71), UI_DESC_STOPPED, 7, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(70, 71), UI_DESC_STOPPED, 7, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(79, 80), UI_DESC_STOPPED, 19, 0, 1, 1),
    UI_DESC(DEMO_VALUE(79, 80), UI_DESC_STOPPED, 19, 1, 1, 0),
    UI_DESC(DEMO_VALUE(73, 74), UI_DESC_STOPPED, 19, 0, 1, 1),
    UI_DESC(DEMO_VALUE(73, 74), UI_DESC_STOPPED, 19, 1, 1, 0),
    UI_DESC(DEMO_VALUE(74, 75), UI_DESC_STOPPED, 19, 0, 1, 1),
    UI_DESC(DEMO_VALUE(74, 75), UI_DESC_STOPPED, 19, 1, 1, 0),
    UI_DESC(DEMO_VALUE(75, 76), UI_DESC_HIDDEN, 19, 0, 1, 1),
    UI_DESC(DEMO_VALUE(75, 76), UI_DESC_HIDDEN, 19, 1, 1, 0),
    UI_DESC(EU_VALUE(307, US_JP_DEMO(306, 302, 301)), UI_DESC_STOPPED, 19, 0, 1, 1),
    UI_DESC(EU_VALUE(307, US_JP_DEMO(306, 302, 301)), UI_DESC_STOPPED, 19, 1, 1, 0),
    UI_DESC(EU_VALUE(308, US_JP_DEMO(307, 303, 302)), UI_DESC_STOPPED, 7, 12, 1, 0),
    UI_DESC(EU_VALUE(308, US_JP_DEMO(307, 303, 302)), UI_DESC_STOPPED, 7, 13, 1, 0),
    UI_DESC(2, UI_DESC_STOPPED, 7, 14, 15, 0),
    UI_DESC(2, UI_DESC_STOPPED, 7, 15, 15, 0),
    UI_DESC(EU_VALUE(310, US_JP_DEMO(309, 305, 304)), UI_DESC_STOPPED, 6, 0, 1, 1),
    UI_DESC(EU_VALUE(310, US_JP_DEMO(309, 305, 304)), UI_DESC_STOPPED, 6, 1, 1, 0),
    UI_DESC(0, UI_DESC_STOPPED, 6, 18, 15, 0),
    UI_DESC(0, UI_DESC_STOPPED, 6, 19, 15, 0),
    UI_DESC(DEMO_VALUE(68, 69), UI_DESC_STOPPED, 18, DEMO_VALUE(0, 2), 1, 1),
    UI_DESC(DEMO_VALUE(68, 69), UI_DESC_STOPPED, 18, DEMO_VALUE(1, 3), 1, 0),
    UI_DESC(DEMO_VALUE(69, 70), UI_DESC_STOPPED, 6, 22, 1, 0),
    UI_DESC(DEMO_VALUE(69, 70), UI_DESC_STOPPED, 6, 23, 1, 0),
    UI_DESC(1, UI_DESC_STOPPED, 17, 0, 6, 1),
    UI_DESC(1, UI_DESC_STOPPED, 17, 1, 6, 0),
    UI_DESC(22, UI_DESC_STOPPED, 19, 0, 6, 1),
    UI_DESC(22, UI_DESC_STOPPED, 19, 1, 6, 0),
    UI_DESC(21, UI_DESC_STOPPED, 19, 28, 6, 0),
    UI_DESC(21, UI_DESC_STOPPED, 19, 29, 6, 0),
    UI_DESC(14, UI_DESC_STOPPED, 8, 28, 6, 0),
    UI_DESC(14, UI_DESC_STOPPED, 8, 29, 6, 0),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 0),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 8),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 7),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 6),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 5),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 4),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 3),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 2),
    UI_DESC(16, UI_DESC_STOPPED, 8, 30, 6, 1),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 0),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 8),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 7),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 6),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 5),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 4),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 3),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 2),
    UI_DESC(16, UI_DESC_STOPPED, 8, 31, 6, 1),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 0),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 8),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 7),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 6),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 5),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 4),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 3),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 2),
    UI_DESC(15, UI_DESC_STOPPED, 19, 30, 6, 1),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 0),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 8),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 7),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 6),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 5),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 4),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 3),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 2),
    UI_DESC(15, UI_DESC_STOPPED, 19, 31, 6, 1),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 0),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 8),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 7),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 6),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 5),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 4),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 3),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 2),
    UI_DESC(17, UI_DESC_STOPPED, 8, 30, 6, 1),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 0),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 8),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 7),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 6),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 5),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 4),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 3),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 2),
    UI_DESC(17, UI_DESC_STOPPED, 8, 31, 6, 1),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 52, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 53, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 54, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 55, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 56, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 57, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 58, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 59, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 60, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 61, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 62, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 63, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 64, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 65, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 66, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 67, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 68, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 8, 69, 1, 0),
    UI_DESC(13, UI_DESC_STOPPED, 8, 0, 6, 1),
    UI_DESC(13, UI_DESC_STOPPED, 8, 1, 6, 0),
    UI_DESC(11, UI_DESC_STOPPED, 7, 106, 6, 0),
    UI_DESC(11, UI_DESC_STOPPED, 7, 107, 6, 0),
    UI_DESC(12, UI_DESC_STOPPED, 7, 106, 6, 5),
    UI_DESC(12, UI_DESC_STOPPED, 7, 106, 6, 4),
    UI_DESC(12, UI_DESC_STOPPED, 7, 106, 6, 3),
    UI_DESC(12, UI_DESC_STOPPED, 7, 106, 6, 2),
    UI_DESC(12, UI_DESC_STOPPED, 7, 106, 6, 1),
    UI_DESC(12, UI_DESC_STOPPED, 7, 107, 6, 5),
    UI_DESC(12, UI_DESC_STOPPED, 7, 107, 6, 4),
    UI_DESC(12, UI_DESC_STOPPED, 7, 107, 6, 3),
    UI_DESC(12, UI_DESC_STOPPED, 7, 107, 6, 2),
    UI_DESC(12, UI_DESC_STOPPED, 7, 107, 6, 1),
    UI_DESC(6, UI_DESC_STOPPED, 18, 0, 6, 1),
    UI_DESC(6, UI_DESC_STOPPED, 18, 1, 6, 0),
    UI_DESC(5, UI_DESC_STOPPED, 18, 120, 6, 0),
    UI_DESC(5, UI_DESC_STOPPED, 18, 121, 6, 0),
    UI_DESC(7, UI_DESC_STOPPED, 18, 0, 6, 1),
    UI_DESC(7, UI_DESC_STOPPED, 18, 1, 6, 0),
    UI_DESC(8, UI_DESC_STOPPED, 18, 124, 6, 0),
    UI_DESC(8, UI_DESC_STOPPED, 18, 125, 6, 0),
    UI_DESC(9, UI_DESC_STOPPED, 18, 0, 6, 1),
    UI_DESC(9, UI_DESC_STOPPED, 18, 1, 6, 0),
    UI_DESC(10, UI_DESC_STOPPED, 17, 128, 6, 0),
    UI_DESC(10, UI_DESC_STOPPED, 17, 129, 6, 0),
    UI_DESC(4, UI_DESC_STOPPED, 18, UI_NO_PARENT, 6, 0),
    UI_DESC(2, UI_DESC_STOPPED, 19, 0, 6, 1),
    UI_DESC(2, UI_DESC_STOPPED, 19, 1, 6, 0),
    UI_DESC(2, UI_DESC_STOPPED, 19, 0, 6, 1),
    UI_DESC(2, UI_DESC_STOPPED, 19, 1, 6, 0),
    UI_DESC(0, UI_DESC_STOPPED, 18, 133, 6, 0),
    UI_DESC(0, UI_DESC_STOPPED, 18, 134, 6, 0),
    UI_DESC(0, UI_DESC_STOPPED, 18, 135, 6, 0),
    UI_DESC(0, UI_DESC_STOPPED, 18, 136, 6, 0),
    UI_DESC(DEMO_VALUE(76, 77), UI_DESC_STOPPED, 7, 0, 1, 1),
    UI_DESC(DEMO_VALUE(76, 77), UI_DESC_STOPPED, 7, 1, 1, 0),
    UI_DESC(7, UI_DESC_STOPPED, 19, UI_NO_PARENT, 1, 0),
    UI_DESC(7, UI_DESC_STOPPED, 19, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(18, 19), UI_DESC_STOPPED, 8, 143, 1, 1),
    UI_DESC(DEMO_VALUE(18, 19), UI_DESC_STOPPED, 8, 144, 1, 0),
    UI_DESC(9, UI_DESC_STOPPED, 19, UI_NO_PARENT, 1, 0),
    UI_DESC(9, UI_DESC_STOPPED, 19, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(17, 18), UI_DESC_STOPPED, 8, 147, 1, 1),
    UI_DESC(DEMO_VALUE(17, 18), UI_DESC_STOPPED, 8, 148, 1, 0),
    UI_DESC(DEMO_VALUE(119, 120), UI_DESC_PLAYING, 8, 0, 1, 1),
    UI_DESC(DEMO_VALUE(119, 120), UI_DESC_PLAYING, 8, 1, 1, 0),
    UI_DESC(DEMO_VALUE(117, 118), UI_DESC_PLAYING, 8, 151, 1, 0),
    UI_DESC(DEMO_VALUE(117, 118), UI_DESC_PLAYING, 8, 152, 1, 0),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 151, 1, 4),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 151, 1, 3),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 151, 1, 2),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 151, 1, 1),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 152, 1, 4),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 152, 1, 3),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 152, 1, 2),
    UI_DESC(DEMO_VALUE(115, 116), UI_DESC_STOPPED, 8, 152, 1, 1),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 151, 1, 4),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 151, 1, 3),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 151, 1, 2),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 151, 1, 1),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 152, 1, 4),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 152, 1, 3),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 152, 1, 2),
    UI_DESC(DEMO_VALUE(114, 115), UI_DESC_STOPPED, 8, 152, 1, 1),
    { 0, DEMO_VALUE(116, 117), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 9, UI_NO_PARENT, 1, 0.0f, FALSE, 1, 0 },
    UI_DESC(DEMO_VALUE(123, 124), UI_DESC_PLAYING, 8, 0, 1, 1),
    UI_DESC(DEMO_VALUE(123, 124), UI_DESC_PLAYING, 8, 1, 1, 0),
    UI_DESC(DEMO_VALUE(122, 123), UI_DESC_STOPPED, 8, 151, 1, 0),
    UI_DESC(DEMO_VALUE(122, 123), UI_DESC_STOPPED, 8, 152, 1, 0),
    UI_DESC(DEMO_VALUE(129, 130), UI_DESC_STOPPED, 8, 172, 1, 1),
    UI_DESC(DEMO_VALUE(129, 130), UI_DESC_STOPPED, 8, 173, 1, 1),
    UI_DESC(DEMO_VALUE(121, 122), UI_DESC_STOPPED, 8, 151, 1, 0),
    UI_DESC(DEMO_VALUE(121, 122), UI_DESC_STOPPED, 8, 152, 1, 0),
    UI_DESC(172, UI_DESC_STOPPED, 5, 2, 1, 1),
    UI_DESC(172, UI_DESC_STOPPED, 5, 3, 1, 0),
    UI_DESC(165, UI_DESC_STOPPED, 5, 2, 1, 1),
    UI_DESC(165, UI_DESC_STOPPED, 5, 3, 1, 0),
    UI_DESC(170, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(170, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(167, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(169, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(169, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(166, UI_DESC_PLAYING, 5, 182, 1, 0),
    UI_DESC(166, UI_DESC_PLAYING, 5, 183, 1, 0),
    UI_DESC(DEMO_VALUE(129, 130), UI_DESC_STOPPED, 5, 184, 1, 3),
    UI_DESC(DEMO_VALUE(129, 130), UI_DESC_STOPPED, 5, 185, 1, 3),
    UI_DESC(175, UI_DESC_STOPPED, 5, 184, 1, 2),
    UI_DESC(175, UI_DESC_STOPPED, 5, 185, 1, 2),
    UI_DESC(176, UI_DESC_STOPPED, 5, 184, 1, 1),
    UI_DESC(176, UI_DESC_STOPPED, 5, 185, 1, 1),
    UI_DESC(176, UI_DESC_STOPPED, 5, 184, 1, 0),
    UI_DESC(176, UI_DESC_STOPPED, 5, 185, 1, 0),
    UI_DESC(168, UI_DESC_STOPPED, 5, 186, 1, 5),
    UI_DESC(168, UI_DESC_STOPPED, 5, 187, 1, 5),
    UI_DESC(168, UI_DESC_STOPPED, 5, 188, 1, 4),
    UI_DESC(168, UI_DESC_STOPPED, 5, 189, 1, 4),
    UI_DESC(168, UI_DESC_STOPPED, 5, 190, 1, 3),
    UI_DESC(168, UI_DESC_STOPPED, 5, 191, 1, 3),
    UI_DESC(168, UI_DESC_STOPPED, 5, 192, 1, 2),
    UI_DESC(168, UI_DESC_STOPPED, 5, 193, 1, 2),
    UI_DESC(168, UI_DESC_STOPPED, 5, 194, 1, 1),
    UI_DESC(168, UI_DESC_STOPPED, 5, 195, 1, 1),
    UI_DESC(168, UI_DESC_STOPPED, 5, 196, 1, 0),
    UI_DESC(168, UI_DESC_STOPPED, 5, 197, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 5, 198, 1, 0),
    UI_DESC(DEMO_VALUE(130, 131), UI_DESC_STOPPED, 5, 199, 1, 0),
    UI_DESC(174, UI_DESC_HIDDEN, 5, 182, 1, 0),
    UI_DESC(174, UI_DESC_HIDDEN, 5, 183, 1, 0),
    UI_DESC(165, UI_DESC_STOPPED, 5, 2, 1, 1),
    UI_DESC(165, UI_DESC_STOPPED, 5, 3, 1, 0),
#if VERSION < VERSION_JP // only the demos have these; their use is unknown
    UI_DESC(169, UI_DESC_PLAYING, 5, 2, 1, 1),
    UI_DESC(169, UI_DESC_PLAYING, 5, 3, 1, 0),
#endif
    UI_DESC(DEMO_VALUE(155, 156), UI_DESC_STOPPED, 5, 226, 1, 0),
    UI_DESC(DEMO_VALUE(155, 156), UI_DESC_STOPPED, 5, 227, 1, 0),
    UI_DESC(DEMO_VALUE(132, 133), UI_DESC_STOPPED, 5, 226, 1, 0),
    UI_DESC(DEMO_VALUE(132, 133), UI_DESC_STOPPED, 5, 227, 1, 0),
    UI_DESC(DEMO_VALUE(131, 132), UI_DESC_STOPPED, 5, 226, 1, 0),
    UI_DESC(DEMO_VALUE(131, 132), UI_DESC_STOPPED, 5, 227, 1, 0),
#if VERSION < VERSION_JP // only the demos have these; their use is unknown
    UI_DESC(130, UI_DESC_STOPPED, 5, 236, 1, 0),
    UI_DESC(130, UI_DESC_STOPPED, 5, 237, 1, 0),
#endif
    UI_DESC(173, UI_DESC_PLAYING, 5, 226, 1, 0),
    UI_DESC(173, UI_DESC_PLAYING, 5, 227, 1, 0),
    { UI_DESC_END },
};

UIRecordDescriptor mainMenuButtonLayout[US_JP(35, 39)] = {
    UI_DESC(52, UI_DESC_PLAYING, 20, UI_NO_PARENT, 6, 0),
    UI_DESC(58, UI_DESC_PLAYING, 8, UI_NO_PARENT, 6, 0),
    UI_DESC(56, UI_DESC_PLAYING, 8, UI_NO_PARENT, 6, 0),
#if VERSION <= VERSION_JP
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 7),
#endif
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 6),
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 5),
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 4),
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 3),
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 2),
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 1),
    UI_DESC(57, UI_DESC_STOPPED, 8, 2, 6, 0),
#if VERSION <= VERSION_JP
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 7),
#endif
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 6),
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 5),
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 4),
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 3),
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 2),
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 1),
    UI_DESC(59, UI_DESC_PLAYING, 8, 2, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 3, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 4, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 5, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 6, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 7, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 8, 6, 0),
    UI_DESC(55, UI_DESC_STOPPED, 7, 9, 6, 0),
#if VERSION <= VERSION_JP
    UI_DESC(55, UI_DESC_STOPPED, 7, 10, 6, 0),
#endif
#if VERSION <= VERSION_JP
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 7),
#endif
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 6),
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 5),
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 4),
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 3),
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 2),
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 1),
    UI_DESC(53, UI_DESC_STOPPED, 7, 2, 6, 0),
    UI_DESC(49, UI_DESC_PLAYING, 8, UI_NO_PARENT, 6, 0),
    UI_DESC(48, UI_DESC_PLAYING, 7, US_JP(31, 35), 6, 0),
    UI_DESC(48, UI_DESC_STOPPED, 7, US_JP(31, 35), 6, 0),
    { UI_DESC_END },
};

#define STAT_RECORD(scene, base, position, channel) \
    ((UIRecord *)graphicsRelatedArray[(base) + (scene)->firstHandle + (position) + (channel) * 4].object)

#define STAR_RECORD(scene, base, position, channel) \
    ((UIRecord *)graphicsRelatedArray[(base) + (scene)->firstHandle + (position) + (channel) * MAX_TEAM_STARS].object)

static inline u16 firstHandle(MenuScene *scene) {
    return scene->firstHandle;
}

static inline void animateChallengeCaptainStars(MenuScene *scene, E(u8, CAPTAIN_STAR_TYPE) currentStar,
                                                E(u8, CAPTAIN_STAR_TYPE) previousStar) {
    UI_RECORD(scene, 0x82)->frame = UI_FRAME(captainStarIconFrames[currentStar]);
    overrideUIPartTexture(scene, 0x89, 1, 3, captainStarIconFrames[currentStar]);
    overrideUIPartTexture(scene, 0x8B, 1, 3, captainStarIconFrames[previousStar]);
    UI_RECORD(scene, 0x7E)->frame = UI_FRAME(captainStarIconFrames[currentStar]);
    UI_RECORD(scene, 0x80)->frame = 0;
    UI_RECORD(scene, 0x89)->frame = 0;
    UI_RECORD(scene, 0x8B)->frame = UI_FRAME(10);
    UI_RECORD(scene, 0x78)->frame = 0;
    UI_RECORD(scene, 0x7C)->frame = 0;
    UI_RECORD(scene, 0x80)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, 0x89)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, 0x8B)->playMode = UI_PLAY_BACKWARD;
    UI_RECORD(scene, 0x78)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, 0x7C)->playMode = UI_PLAY_FORWARD;
}

/* The roster slot of the player at a fielding position. */
static inline s32 getRosterSlot(s32 channel, s32 position) {
    s32 i;
    s32 slot;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == position) {
            slot = i;
            break;
        }
    }
    return slot;
}

static inline BOOL cursorLockStateIs(u8 state) {
    return (gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] == state) ? TRUE : FALSE;
}

// .text:0x00082E58 size:0x68 mapped:0x806C1EEC
void startTeamPanelTasks(void) {
    if (menuControlVariables->previousScreen != MENU_SCREEN_TEAM_MANAGEMENT &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE
#if VERSION < VERSION_JP // the demos start the background only on the main menu
        && menuControlVariables->currentScreen == MENU_SCREEN_MAIN_MENU
#endif
    ) {
        insertSceneTask(menuBackground_initTask, 0x3000);
    }
    insertSceneTask(css_initTeamPanelsTask, 0x3000);
}

// .text:0x00082DE8 size:0x70 mapped:0x806C1E7C
void menuBackground_initTask(void) {
    Static_Stats_Tables.menuBackgroundScene = currentDrawingItem;
    Static_Stats_Tables.removeMenuBackground = 0;
#if VERSION >= VERSION_JP // the demos only reset the current picture
    g_MatchInfo.prevMenuBackground = 0;
#endif
    g_MatchInfo.menuBackground = 0;
    addGraphicsElementToScene(currentDrawingItem, menuBackgroundLayout);
    currentDrawingItem->func = menuBackground_updateTask;
}

// .text:0x00082CF0 size:0xF8 mapped:0x806C1D84
void menuBackground_updateTask(void) {
    DrawingSceneStruct *node = Static_Stats_Tables.menuBackgroundScene;
    MenuScene *scene = (MenuScene *)node;

    if (g_MatchInfo.menuBackgroundChangeRequested != 0) {
        UI_RECORD(scene, REC_MENU_BG_IN)->frame = 0;
        UI_RECORD(scene, REC_MENU_BG_OUT)->frame = UI_FRAME(40);
        UI_RECORD(scene, REC_MENU_BG_CURRENT)->elementIndex = g_MatchInfo.menuBackground + EU_VALUE(0x124, US_JP_DEMO(0x123, 0x11F, 0x11E));
        UI_RECORD(scene, REC_MENU_BG_PREVIOUS)->elementIndex = g_MatchInfo.prevMenuBackground + EU_VALUE(0x124, US_JP_DEMO(0x123, 0x11F, 0x11E));
        UI_RECORD(scene, REC_MENU_BG_IN)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, REC_MENU_BG_OUT)->playMode = UI_PLAY_BACKWARD;
        g_MatchInfo.menuBackgroundChangeRequested = 0;
    }
    if (Static_Stats_Tables.removeMenuBackground != 0) {
        Static_Stats_Tables.removeMenuBackground = 0;
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

void css_initTeamPanelsTask(void) {
    MenuScene *scene = (MenuScene *)currentDrawingItem;
    s8 cpuPort;
    s32 controllerIcon;
    E(s32, CHAR_ID) captain;
    E(s16, CHAR_ID) homeCaptain;
    u8 star;
    s32 i;
    int j;

    Static_Stats_Tables.teamPanelsScene = scene;
    addGraphicsElementToScene((DrawingSceneStruct *)scene, cssTeamPanelLayout);
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && i != 0) {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                    cpuPort = 1;
                } else {
                    cpuPort = 0;
                }
            }
            CHANNEL_RECORD(scene, i, REC_TEAM_PORT)->frame = UI_FRAME(cpuPort);
            CHANNEL_RECORD(scene, i, REC_TEAM_CONTROLLER_ICON)->frame = UI_FRAME(cpuPort + 4);
        } else {
            BOOL isCpu;

            CHANNEL_RECORD(scene, i, REC_TEAM_PORT)->frame = UI_FRAME(Static_Stats_Tables.playerNumberByPort[i]);
            isCpu = g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && i != 0;
            if (isCpu) {
                if (Static_Stats_Tables.playerNumberByPort[i] == -1) {
                    controllerIcon = (i != 0) + 4;
                } else {
                    controllerIcon = Static_Stats_Tables.playerNumberByPort[i] + 4;
                }
            } else {
                controllerIcon = Static_Stats_Tables.playerNumberByPort[i];
            }
            CHANNEL_RECORD(scene, i, REC_TEAM_CONTROLLER_ICON)->frame = UI_FRAME(controllerIcon);
        }
        CHANNEL_RECORD(scene, i, 0x1A)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, i, 0xB2)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        UI_RECORD(scene, 0x98)->flags &= ~UI_FLAG_VISIBLE;
        captain = homeCaptain = g_Challenge.captainCharID;
        star = Static_Stats_Tables.characterStats[captain / CHAR_STATS_PER_ROW][captain % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
        overrideUIPartTexture(scene, 0x89, 1, 3, captainStarIconFrames[star]);
        overrideUIPartTexture(scene, 0x8B, 1, 3, captainStarIconFrames[star]);
        captain = (s8)g_Challenge.opponentCaptainCharID;
        star = Static_Stats_Tables.characterStats[captain / CHAR_STATS_PER_ROW][captain % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
        overrideUIPartTexture(scene, 0x8A, 1, 3, captainStarIconFrames[star]);
        overrideUIPartTexture(scene, 0x8C, 1, 3, captainStarIconFrames[star]);
    }
    for (j = 0; j < 10; j++) {
        ((UIRecord *)graphicsRelatedArray[0x6E + firstHandle(scene) + j].object)->frame = 0;
        ((UIRecord *)graphicsRelatedArray[0x6E + firstHandle(scene) + j].object)->playMode = UI_PLAY_STOP;
    }
    UI_RECORD(scene, 0x1C)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 0x1D)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 0x1E)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 0x1F)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 0x84)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 0xAE)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 0xAF)->flags &= ~UI_FLAG_VISIBLE;
    Static_Stats_Tables.removeTeamPanelsAtOnce = 0;
    Static_Stats_Tables.removeTeamPanels = 0;
    *(s16 *)&Static_Stats_Tables.charOnCharacterGridSelected[CHAR_ID_BOWSER] /* and CHAR_ID_WARIO */ = 0;
    currentDrawingItem->func = css_updateTeamPanels;
}

/* The compiler decides from its size and from the sizes of the functions it calls which of them to inline here. A change
 * to any of them, even one that gives the same code, can change what is inlined. */
void css_updateTeamPanels(void) {
    MenuScene *scene = Static_Stats_Tables.teamPanelsScene;
    s32 channel;

    if (Static_Stats_Tables.removeTeamPanelsAtOnce) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)scene);
        removeCurrentDrawingItem();
    }
    if (gameSetUpStep.screen == SET_UP_SCREEN_CAPTAIN_SELECT) {
        for (channel = 0; channel < TEAMS_PER_GAME; channel++) {
            switch (gameSetUpStep.currentCharacterSelectProcess[channel]) {
            case CHAR_SELECT_PROCESS_CAP_LOAD:
                captainSelect_startLoadAnim(scene, channel);
                captainSelect_endLoadAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CAP_EXIT:
                captainSelect_startExitAnim(scene, channel);
                captainSelect_endExitAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CAP_CURSOR_MOVE:
                captainSelect_startCursorMoveAnim(scene, channel);
                captainSelect_endCursorMoveAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CAP_CANCEL:
                captainSelect_updateCancelAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CAP_CANCEL_P1_LOCKED:
                captainSelect_updateCancelP1LockedAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CAP_1P_CHOOSE_CPU:
                captainSelect_updateChooseCpuAnim(scene);
                break;
            case CHAR_SELECT_PROCESS_CAP_DONE:
                captainSelect_updateLeaveAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CAP_RETURN:
                captainSelect_updateReturnAnim(scene, channel);
                break;
            }
            css_updateRosterClearAndZMenu(scene, channel);
            if (channel != 0 && UI_FRAME_NUMBER(UI_RECORD(scene, 6)->frame) == 60) {
                UI_RECORD(scene, 7)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 9)->playMode = UI_PLAY_FORWARD;
            }
        }
    } else if (gameSetUpStep.screen == SET_UP_SCREEN_CHARACTER_SELECT) {
        for (channel = 0; channel < TEAMS_PER_GAME; channel++) {
            switch (gameSetUpStep.currentCharacterSelectProcess[channel]) {
            case CHAR_SELECT_PROCESS_CSS_LOAD:
                css_updateLoadAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_LOAD_FROM_CAPTAIN_SELECT:
                css_startLoadFromCaptainSelectAnim(scene, channel);
                css_endLoadFromCaptainSelectAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_EXIT:
                css_startExitAnim(scene, channel);
                css_endExitAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE:
                css_startCursorMoveAnim(scene, channel);
                css_endCursorMoveAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_SELECT_CHARACTER:
                css_startSelectCharacterAnim(scene, channel);
                css_endSelectCharacterAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_REMOVE_CHARACTER:
                css_startRemoveCharacterAnim(scene, channel);
                css_endRemoveCharacterAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_SHOW_LINEUP_CURSOR:
                css_showLineupCursor(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_TOGGLE_GRID:
                css_toggleGridCursor(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_READY:
                css_startReadyAnim(scene, channel);
                css_endReadyAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_UNREADY:
                css_startUnreadyAnim(scene, channel);
                css_endUnreadyAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_LEAVE:
                css_startLeaveAnim(scene, channel);
                css_endLeaveAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_ROSTER_COMPLETE:
                css_startRosterCompleteAnim(scene, channel);
                css_endRosterCompleteAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_CURSOR_BACK_FROM_DONE:
                css_startCursorBackFromDoneAnim(scene, channel);
                css_endCursorBackFromDoneAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_RANDOM_FILL:
                css_startRandomFillAnim(scene, channel);
                css_endRandomFillAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_CURSOR_TO_DONE:
                css_startCursorToDoneAnim(scene, channel);
                css_endCursorToDoneAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH:
                css_updateDoneRandomSwitchAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_CLEAR_ROSTER:
                css_updateClearRosterAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_ENTER:
                css_updateLineupEditEnterAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_EXIT:
                css_updateLineupEditExitAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_PICK:
                css_updateLineupEditPickAnim(scene, channel);
                break;
            case CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_CANCEL:
                css_updateLineupEditCancelAnim(scene, channel);
                break;
            }
            css_updateRosterClearAndZMenu(scene, channel);
        }
        if (channel != 0 && UI_FRAME_NUMBER(UI_RECORD(scene, 6)->frame) == 60) {
            UI_RECORD(scene, 7)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 9)->playMode = UI_PLAY_FORWARD;
        }
    }
    if (Static_Stats_Tables.removeTeamPanels) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)scene);
        removeCurrentDrawingItem();
    }
}

void captainSelect_startLoadAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        UI_RECORD(scene, channel)->elementIndex = DEMO_VALUE(70, 71);
        CHANNEL_RECORD(scene, channel, 2)->elementIndex = DEMO_VALUE(70, 71);
        CHANNEL_RECORD(scene, channel, 4)->elementIndex = DEMO_VALUE(79, 80);
        UI_RECORD(scene, channel)->frame = 0;
        CHANNEL_RECORD(scene, channel, 2)->frame = 0;
        UI_RECORD(scene, channel)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 4)->frame = 0;
        CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 6)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 8)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x12)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xC)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x99)->elementIndex = DEMO_VALUE(120, 121);
        if (channel != 0 && capSelectState.captainLocked[0] == 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            CHANNEL_RECORD(scene, channel, 0x80)->flags &= ~UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x84)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x84)->playMode = UI_PLAY_FORWARD;
        } else {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                UI_RECORD(scene, 0x84)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD(scene, 0x98)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD(scene, 0xAD)->flags &= ~UI_FLAG_VISIBLE;
            } else if (channel != 0 && g_MatchInfo.player2Ind2 != 0) {
                UI_RECORD(scene, channel)->elementIndex = DEMO_VALUE(70, 71);
                CHANNEL_RECORD(scene, channel, 2)->elementIndex = DEMO_VALUE(70, 71);
                CHANNEL_RECORD(scene, channel, 4)->elementIndex = DEMO_VALUE(79, 80);
                UI_RECORD(scene, channel)->frame = UI_FRAME(20);
                CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(20);
                UI_RECORD(scene, channel)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 0x84)->flags &= ~UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, channel, 0x97)->flags |= UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, channel, 0x97)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x97)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->frame = UI_FRAME(Static_Stats_Tables.playerNumberByPort[1]);
                UI_RECORD(scene, 0x19)->frame = UI_FRAME(Static_Stats_Tables.playerNumberByPort[1]);
                CHANNEL_RECORD(scene, channel, 0x1A)->flags |= UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, channel, 0x1A)->playMode = UI_PLAY_FORWARD;
                if (gameSetUpStep.currentCharacterSelectProcess[0] == CHAR_SELECT_PROCESS_CAP_CANCEL && gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
                    makeCursorMovable(0);
                    gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][0] = SET_UP_STEP_DONE;
                }
            }
            captainSelect_animateCaptainIcons(scene, channel);
            CHANNEL_RECORD(scene, channel, 0x80)->flags |= UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, 0x80)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x80)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x85)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x87)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x85)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x87)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x8B)->frame = UI_FRAME(5);
            CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x8B)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x78)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x78)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x7C)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x7C)->playMode = UI_PLAY_FORWARD;
            css_showCharacterStats(scene, channel);
        }
        CHANNEL_RECORD(scene, channel, 0xAC)->flags &= ~UI_FLAG_VISIBLE;
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

void captainSelect_endLoadAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready;
        s32 expected = 0;

        ready = isAnimationDone(scene, (int)channel, 20);
        expected += 2;
        ready += isAnimationDone(scene, channel + 2, 20);
        if (channel == 0 || capSelectState.captainLocked[0] != 0 || g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_1_PLAYER_GAME) {
            ready += isAnimationDone(scene, channel + 0x85, 10);
            ready += isAnimationDone(scene, channel + 0x87, 10);
            ready += isAnimationDone(scene, channel + 0x89, 5);
            expected += 4;
            ready += isAnimationDone(scene, channel + 0x8B, 10);
        }
        if (ready == expected) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

void captainSelect_startExitAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        if (gameSetUpStep.preventCursorMovement[channel] != 0) {
            makeCursorMovable(channel);
            gameSetUpStep.currentCharacterSelectProcess[channel] = CHAR_SELECT_PROCESS_CAP_EXIT;
        }
        UI_RECORD(scene, channel)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(20);
        UI_RECORD(scene, channel)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 4)->frame = UI_FRAME(30);
        CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x80)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x78)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x7C)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x97)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0xAC)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 0x84)->flags &= ~UI_FLAG_VISIBLE;
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

void captainSelect_endExitAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = isAnimationDone(scene, (int)channel, 0);

        ready += isAnimationDone(scene, channel + 2, 0);
        ready += isAnimationDone(scene, channel + 0x89, 10);
        if (ready == 3) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

static inline void updateChallengeCaptainIcons(MenuScene *scene, const int *cursors) {
    E(s32, CHAR_ID) current = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][cursors[US_JP(4, 5)]];
    E(s32, CHAR_ID) previous = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][cursorPositions.cursor[0]];
    E(u8, CAPTAIN_STAR_TYPE) currentStar = Static_Stats_Tables.characterStats[current / CHAR_STATS_PER_ROW][current % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
    E(u8, CAPTAIN_STAR_TYPE) previousStar = Static_Stats_Tables.characterStats[previous / CHAR_STATS_PER_ROW][previous % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;

    animateChallengeCaptainStars(scene, currentStar, previousStar);
}

void captainSelect_startCursorMoveAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        int *cursors = (int *)&menuCursors;

        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            captainSelect_animateCaptainIcons(scene, (u8)channel);
        } else {
            updateChallengeCaptainIcons(scene, cursors);
        }
        css_showCharacterStats(scene, channel);
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

void captainSelect_endCursorMoveAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = isAnimationDone(scene, channel + 0x89, 5);

        ready += isAnimationDone(scene, channel + 0x8B, 10);
        if (ready == 2) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x000805DC size:0x250 mapped:0x806BF670
void captainSelect_updateCancelAnim(MenuScene *scene, s32 channel) {
    s32 ready;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        u8 cpuPort;

        UI_RECORD(scene, 0x81)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x84)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x84)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0x98)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x86)->frame = UI_FRAME(10);
        UI_RECORD(scene, 0x86)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 0x8A)->frame = UI_FRAME(5);
        UI_RECORD(scene, 0x8A)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 0x79)->frame = UI_FRAME(20);
        UI_RECORD(scene, 0x79)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 0x7D)->frame = UI_FRAME(20);
        UI_RECORD(scene, 0x7D)->playMode = UI_PLAY_BACKWARD;
        cpuPort = Static_Stats_Tables.playerNumberByPort[0] == 0;
        UI_RECORD(scene, 0x7B)->frame = UI_FRAME(cpuPort);
        UI_RECORD(scene, 0x19)->frame = UI_FRAME(cpuPort + 4);
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        ready = 0;
        ready += isAnimationDone(scene, 0x86, 0);
        ready += isAnimationDone(scene, 0x8A, 0);
        if (ready == 2) {
#if VERSION >= VERSION_JP // captainSelect_BPress hides the model in the demos
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME && capSelectState.captainLocked[0] == 0) {
                captainSelect_setModelVisible(1, 0);
            }
#endif
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_1_PLAYER_GAME;
        }
    }
}

// .text:0x00080500 size:0xDC mapped:0x806BF594
void captainSelect_updateCancelP1LockedAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        u8 cpuPort = Static_Stats_Tables.playerNumberByPort[0] == 0;

        UI_RECORD(scene, 0x7B)->frame = UI_FRAME(cpuPort);
        UI_RECORD(scene, 0x19)->frame = UI_FRAME((cpuPort + 4));
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        makeCursorMovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_1_PLAYER_GAME;
    }
}

// .text:0x000802EC size:0x214 mapped:0x806BF380
void captainSelect_updateChooseCpuAnim(MenuScene *scene) {
    s32 ready;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][1])) {
        UI_RECORD(scene, 0x81)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x81)->frame = 0;
        UI_RECORD(scene, 0x81)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0x84)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x84)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 0x7D)->frame = 0;
        UI_RECORD(scene, 0x7D)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0x98)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x86)->frame = 0;
        UI_RECORD(scene, 0x86)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0x8A)->frame = 0;
        UI_RECORD(scene, 0x8A)->playMode = UI_PLAY_FORWARD;
        captainSelect_animateCaptainIcons(scene, 1);
        css_showCharacterStats(scene, 1);
        makeCursorUnmovable(1);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][1] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][1] == SET_UP_STEP_PLAYING) {
        ready = isAnimationDone(scene, 0x81, 20);
        ready += isAnimationDone(scene, 0x7D, 20);
        ready += isAnimationDone(scene, 0x86, 10);
        ready += isAnimationDone(scene, 0x8A, 5);
        if (ready == 4) {
            makeCursorMovable(1);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][1] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x000800B0 size:0x23C mapped:0x806BF144
void captainSelect_updateLeaveAnim(MenuScene *scene, s32 channel) {
    s32 ready;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        UI_RECORD(scene, channel)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(20);
        UI_RECORD(scene, channel)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x80)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x80)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x78)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x78)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x7C)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x7C)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x97)->elementIndex = DEMO_VALUE(0x76, 0x77);
        CHANNEL_RECORD(scene, channel, 0x97)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xB0)->flags &= ~UI_FLAG_VISIBLE;
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        ready = isAnimationDone(scene, (int)channel, 30);
        if (ready + isAnimationDone(scene, channel + 2, 30) == 2) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007FAFC size:0x5B4 mapped:0x806BEB90
void captainSelect_updateReturnAnim(MenuScene *scene, s32 channel) {
    s32 ready;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        UI_RECORD(scene, channel)->frame = UI_FRAME(30);
        CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(30);
        UI_RECORD(scene, channel)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 4)->elementIndex = DEMO_VALUE(0x4F, 0x50);
        CHANNEL_RECORD(scene, channel, 4)->frame = 0;
        CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x85)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x85)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x82)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->flags |= UI_FLAG_VISIBLE;
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel != 0) {
            if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->frame = UI_FRAME(1);
            } else {
                CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->frame = 0;
            }
        } else {
            CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->frame = UI_FRAME(Static_Stats_Tables.playerNumberByPort[channel]);
        }
        captainSelect_setCaptainIcons(scene, channel);
        CHANNEL_RECORD(scene, channel, 0x80)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x80)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x78)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x78)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x7C)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x7C)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x97)->elementIndex = DEMO_VALUE(0x77, 0x78);
        CHANNEL_RECORD(scene, channel, 0x97)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x97)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x99)->elementIndex = DEMO_VALUE(0x78, 0x79);
        css_showCharacterStats(scene, channel);
        CHANNEL_RECORD(scene, channel, 0xAC)->playMode = UI_PLAY_BACKWARD;
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        ready = isAnimationDone(scene, (int)channel, 20);
        ready += isAnimationDone(scene, channel + 2, 20);
        ready += isAnimationDone(scene, channel + 0x85, 10);
        ready += isAnimationDone(scene, channel + 0x89, 5);
        if (ready == 4) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007F8BC size:0x240 mapped:0x806BE950
void css_startSelectCharacterAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s8 current = cssWork.lineupCursor[channel];
        s8 slot;
        E(s32, CHAR_ID) character;

        slot = getRosterSlot(channel, current);
        character = cursorPositions.roster.rosterCharID[channel][slot];
        ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->flags |= UI_FLAG_VISIBLE;
        ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->frame = 0;
        ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->playMode = UI_PLAY_FORWARD;
        ROSTER_RECORD(scene, 0x58, current, channel)->frame = UI_FRAME(character);
        teamSelectionSetChemStars(scene, channel);
        css_showCharacterStats(scene, channel);
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007F714 size:0x1A8 mapped:0x806BE7A8
void css_endSelectCharacterAnim(MenuScene *scene, s32 channel) {
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        s8 current = cssWork.lineupCursor[channel];
        s8 slot;
        BOOL done;

        slot = getRosterSlot(channel, current);
        done = isAnimationDone(scene, REC_ROSTER_SLOT + current + channel * PLAYERS_PER_TEAM, 10);
        if (css_chemistryStarsDone(scene, channel) && done == TRUE) {
            makeCursorMovable(channel);
            css_moveToNextEmptySlot(channel);
        }
    }
}

// .text:0x0007F2BC size:0x458 mapped:0x806BE350
void css_startRemoveCharacterAnim(MenuScene *scene, s32 channel) {
    s32 previousSlot;
    s32 current;
    s32 previous;
    s32 i;
    s32 currentSlot;
    E(s8, CHAR_ID) character;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        current = cssWork.lineupCursor[channel];
        previous = cssWork.lineupCursorPrev[channel];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == current) currentSlot = i;
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == previous) previousSlot = i;
        }
        if (current != CSS_LINEUP_CURSOR_DONE && current != CSS_LINEUP_CURSOR_RANDOM) {
            character = cursorPositions.roster.rosterCharID[channel][currentSlot];
            if (character != CHAR_ID_NONE && character != NUM_CHOOSABLE_CHARACTERS) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->frame = 0;
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->playMode = UI_PLAY_FORWARD;
            }
            ROSTER_RECORD(scene, 0x46, current, channel)->frame = 0;
            ROSTER_RECORD(scene, 0x46, current, channel)->playMode = UI_PLAY_FORWARD;
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, current, channel)->flags |= UI_FLAG_VISIBLE;
        }
        if (previous != CSS_LINEUP_CURSOR_DONE && previous != CSS_LINEUP_CURSOR_RANDOM) {
            if (cssWork.lineupCursorPrev[channel] != cssWork.lineupCursor[channel]) {
                ROSTER_RECORD(scene, 0x46, previous, channel)->frame = UI_FRAME(15);
                ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
                if (Static_Stats_Tables.captainSelectedID[channel] == cursorPositions.roster.rosterCharID[channel][previousSlot]) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_FORWARD;
                } else {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_BACKWARD;
                }
            }
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, previous, channel)->flags &= ~UI_FLAG_VISIBLE;
        }
        teamSelectionSetChemStars(scene, channel);
        css_showCharacterStats(scene, channel);
        if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x93)->frame) == 10 &&
            Static_Stats_Tables.captainSelectedID[channel] != cursorPositions.roster.rosterCharID[channel][previousSlot]) {
            CHANNEL_RECORD(scene, channel, 0x93)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_BACKWARD;
            CHANNEL_RECORD(scene, channel, 0x95)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_BACKWARD;
        } else if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x8F)->frame) == 10 && current
            == CSS_LINEUP_CURSOR_RANDOM) {
            CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_BACKWARD;
        }
        if (current == previous) {
            ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->playMode = UI_PLAY_BACKWARD;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007F030 size:0x28C mapped:0x806BE0C4
void css_endRemoveCharacterAnim(MenuScene *scene, s32 channel) {
    s32 ready;
    s32 expected;
    s32 i;
    s32 current;
    s32 previous;
    s32 previousSlot;
    s32 currentSlot;
    E(s8, CHAR_ID) character;

    current = cssWork.lineupCursor[channel];
    previous = cssWork.lineupCursorPrev[channel];

    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        ready = 0;
        expected = 0;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == current) currentSlot = i;
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == previous) previousSlot = i;
        }
        if (current == previous) {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + current + channel * PLAYERS_PER_TEAM, 0);
        } else {
            character = cursorPositions.roster.rosterCharID[channel][currentSlot];
            if (character != CHAR_ID_NONE && character != NUM_CHOOSABLE_CHARACTERS) {
                expected++;
                ready += isAnimationDone(scene, REC_ROSTER_SLOT + current + channel * PLAYERS_PER_TEAM, 10);
            }
        }
        if (Static_Stats_Tables.captainSelectedID[channel] == cursorPositions.roster.rosterCharID[channel][previousSlot]) {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 20);
        }
        if (css_chemistryStarsDone(scene, channel) && ready == expected) {
            if (current == previous) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->flags &= ~UI_FLAG_VISIBLE;
            }
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007EF68 size:0xC8 mapped:0x806BDFFC
void css_showLineupCursor(MenuScene *scene, s32 channel) {
    s32 i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (i == cssWork.lineupCursor[channel]) {
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, i, channel)->flags |= UI_FLAG_VISIBLE;
        }
    }
}

// .text:0x0007EE7C size:0xEC mapped:0x806BDF10
void css_toggleGridCursor(MenuScene *scene, s32 channel) {
    s32 current = cssWork.lineupCursor[channel];

    if (cssWork.onCharacterGrid[channel]) {
        ROSTER_RECORD(scene, REC_LINEUP_CURSOR, current, channel)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        ROSTER_RECORD(scene, REC_LINEUP_CURSOR, current, channel)->flags |= UI_FLAG_VISIBLE;
    }
    css_showCharacterStats(scene, channel);
    gameSetUpStep.currentCharacterSelectProcess[channel] = 0;
    if (cssWork.lineupEditMode[channel]) {
        updateCharacterSelectProcessCode(channel, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_ENTER);
    }
}

// .text:0x0007E974 size:0x508 mapped:0x806BDA08
void css_startReadyAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s8 cpuPort;
        int i;

        CHANNEL_RECORD(scene, channel, 0xC)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x12)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xC)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xC)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0xE)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xE)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x10)->frame = UI_FRAME(Static_Stats_Tables.teamName[channel]);
        CHANNEL_RECORD(scene, channel, 0x12)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x12)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x14)->frame = UI_FRAME(Static_Stats_Tables.teamName[channel]);
        CHANNEL_RECORD(scene, channel, 0xB6)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x1C)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x6A)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x93)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x8F)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = UI_FRAME(5);
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x97)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0xAC)->playMode = UI_PLAY_BACKWARD;
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                cpuPort = 1;
            } else {
                cpuPort = 0;
            }
            if (cssWork.rosterComplete[1] != 0) {
                UI_RECORD(scene, 0x98)->playMode = UI_PLAY_BACKWARD;
            }
        }
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && cssWork.rosterComplete[0] != 0 && channel == 0) {
            for (i = 0; i < (s32)PLAYERS_PER_TEAM; i++) {
                CHANNEL_RECORD(scene, i, 0x4F)->flags |= UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, i, 0x4F)->elementIndex = cpuPort + 0x11;
                CHANNEL_RECORD(scene, i, 0x4F)->frame = 0;
                CHANNEL_RECORD(scene, i, 0x4F)->playMode = UI_PLAY_STOP;
            }
            CHANNEL_RECORD(scene, cpuPort, 0x8F)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, cpuPort, 0x91)->frame = 0;
            CHANNEL_RECORD(scene, cpuPort, 0x91)->playMode = UI_PLAY_FORWARD;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007E860 size:0x114 mapped:0x806BD8F4
void css_endReadyAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = isAnimationDone(scene, channel + 0xC, 10);

        ready += isAnimationDone(scene, channel + 0xE, 14);
        ready += isAnimationDone(scene, channel + 0x12, 10);
        ready += isAnimationDone(scene, channel + 0x1C, 20);
        ready += isAnimationDone(scene, channel + 0x6A, 30);
        if (ready == 5) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007E380 size:0x4E0 mapped:0x806BD414
void css_startUnreadyAnim(MenuScene *scene, s32 channel) {
    s32 captainPosition;
    s32 i;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        CHANNEL_RECORD(scene, channel, 0xC)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x12)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xC)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0xE)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x12)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x12)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0xB6)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x1C)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x6A)->frame = UI_FRAME(30);
        CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x8F)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x97)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0xAC)->playMode = UI_PLAY_FORWARD;
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel == 0) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (cursorPositions.roster.rosterCharID[1][i] == Static_Stats_Tables.captainSelectedID[1]) {
                    captainPosition = cursorPositions.roster.positionSwapMapping[1][i];
                }
            }
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (channel == 0) {
                    if (i != (s8)captainPosition) {
                        CHANNEL_RECORD(scene, i, 0x4F)->flags &= ~UI_FLAG_VISIBLE;
                    } else {
                        CHANNEL_RECORD(scene, (s8)captainPosition, 0x3D)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_US
                        CHANNEL_RECORD(scene, (s8)captainPosition, 0x4F)->playMode = UI_PLAY_BACKWARD;
#endif
                        CHANNEL_RECORD(scene, (s8)captainPosition, 0x4F)->flags |= UI_FLAG_VISIBLE;
                    }
                }
                ROSTER_RECORD(scene, REC_LINEUP_CURSOR, i, 1)->flags &= ~UI_FLAG_VISIBLE;
            }
            UI_RECORD(scene, 0x94)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 0x96)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 0x90)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 0x92)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 0x98)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0xAD)->flags &= ~UI_FLAG_VISIBLE;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007E194 size:0x1EC mapped:0x806BD228
void css_endUnreadyAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready;
        s32 expected = 2;
        E(s8, FIELDING_POSITION) captainPosition;
        s32 i;

        ready = isAnimationDone(scene, channel + 0x1C, 10);
        ready += isAnimationDone(scene, channel + 0x6A, 10);
        expected++;
        ready += isAnimationDone(scene, channel + 0x89, 5);
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel == 0) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (cursorPositions.roster.rosterCharID[1][i] == Static_Stats_Tables.captainSelectedID[1]) {
                    captainPosition = *(s8 *)&cursorPositions.roster.positionSwapMapping[1][i];
                }
            }
            expected++;
            ready += isAnimationDone(scene, captainPosition + 0x3D, 20);
        }
        if (ready == expected) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007DAB8 size:0x6DC mapped:0x806BCB4C
void css_startCursorMoveAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 current;
        s32 i;
        s32 currentSlot;
        s32 previousSlot;
        s32 previous;

        previous = cssWork.lineupCursorPrev[channel];
        current = cssWork.lineupCursor[channel];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == current) {
                currentSlot = i;
            }
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                previousSlot = i;
            }
        }
        if (previous != CSS_LINEUP_CURSOR_DONE && previous != CSS_LINEUP_CURSOR_RANDOM && previous < PLAYERS_PER_TEAM) {
            if (previous != cssWork.swapSourceSlot[channel]) {
                ROSTER_RECORD(scene, 0x46, previous, channel)->frame = UI_FRAME(15);
                ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
                if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->frame = UI_FRAME(10);
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_FORWARD;
                }
            }
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, previous, channel)->flags &= ~UI_FLAG_VISIBLE;
        }
        if (current != CSS_LINEUP_CURSOR_DONE && current != CSS_LINEUP_CURSOR_RANDOM && current < PLAYERS_PER_TEAM && current != cssWork.swapSourceSlot[channel]) {
            ROSTER_RECORD(scene, 0x46, current, channel)->frame = 0;
            ROSTER_RECORD(scene, 0x46, current, channel)->playMode = UI_PLAY_FORWARD;
            if (cursorPositions.roster.rosterCharID[channel][currentSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][currentSlot] != NUM_CHOOSABLE_CHARACTERS) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->frame = UI_FRAME(20);
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->playMode = UI_PLAY_BACKWARD;
            }
            if (cssWork.onCharacterGrid[channel] == 0) {
                ROSTER_RECORD(scene, REC_LINEUP_CURSOR, current, channel)->flags |= UI_FLAG_VISIBLE;
                ROSTER_RECORD(scene, REC_LINEUP_CURSOR, current, channel)->playMode = UI_PLAY_FORWARD;
            }
        }
        css_showCharacterStats(scene, channel);
        if (current == CSS_LINEUP_CURSOR_DONE) {
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
        } else if (current == CSS_LINEUP_CURSOR_RANDOM) {
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_FORWARD;
        } else {
            if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x95)->frame) > 10) {
                CHANNEL_RECORD(scene, channel, 0x95)->frame = UI_FRAME(10);
                CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_BACKWARD;
            }
#if VERSION < VERSION_JP // the demos don't restart the button's animation when the cursor leaves it early
            if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x91)->frame) > 10) {
#else
            if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x91)->frame) > 10 || previous == CSS_LINEUP_CURSOR_RANDOM) {
#endif
                CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(10);
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_BACKWARD;
            }
        }
        if (cssWork.swapSourceSelected[channel]) {
            if (previous == cssWork.swapSourceSlot[channel] || current == cssWork.swapSourceSlot[channel]) {
#if VERSION < VERSION_JP // the demos use the field position as the roster slot
                if (cursorPositions.roster.rosterCharID[channel][cssWork.swapSourceSlot[channel]] != CHAR_ID_NONE &&
                    cursorPositions.roster.rosterCharID[channel][cssWork.swapSourceSlot[channel]] != NUM_CHOOSABLE_CHARACTERS) {
#else
                s32 sourceSlot;

                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == cssWork.swapSourceSlot[channel]) {
                        sourceSlot = i;
                    }
                }
                if (cursorPositions.roster.rosterCharID[channel][sourceSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][sourceSlot] != NUM_CHOOSABLE_CHARACTERS) {
#endif
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, cssWork.swapSourceSlot[channel], channel)->frame = UI_FRAME(10);
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, cssWork.swapSourceSlot[channel], channel)->playMode = UI_PLAY_STOP;
                }
                ROSTER_RECORD(scene, 0x46, cssWork.swapSourceSlot[channel], channel)->frame = UI_FRAME(15);
                ROSTER_RECORD(scene, 0x46, cssWork.swapSourceSlot[channel], channel)->playMode = UI_PLAY_STOP;
                if (current == cssWork.swapSourceSlot[channel]) {
                    ROSTER_RECORD(scene, REC_LINEUP_CURSOR, cssWork.swapSourceSlot[channel], channel)->flags |= UI_FLAG_VISIBLE;
                }
            } else {
                ROSTER_RECORD(scene, REC_LINEUP_CURSOR, cssWork.swapSourceSlot[channel], channel)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007D85C size:0x25C mapped:0x806BC8F0
void css_endCursorMoveAnim(MenuScene *scene, s32 channel) {
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        s32 ready;
        s32 expected;
        s32 i;
        s32 currentSlot;
        s32 previous;
        s32 current;
        s32 previousSlot;

        ready = 0;
        expected = 0;
        current = cssWork.lineupCursor[channel];
        previous = cssWork.lineupCursorPrev[channel];

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == current) {
                currentSlot = i;
            }
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                previousSlot = i;
            }
        }
        if (previous != CSS_LINEUP_CURSOR_DONE && previous != CSS_LINEUP_CURSOR_RANDOM && previous < PLAYERS_PER_TEAM && cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE &&
            cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS && previous != cssWork.swapSourceSlot[channel] && previous != current)
        {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 20);
        }
        if (current != CSS_LINEUP_CURSOR_DONE && current != CSS_LINEUP_CURSOR_RANDOM && current < PLAYERS_PER_TEAM && cursorPositions.roster.rosterCharID[channel][currentSlot] != CHAR_ID_NONE &&
            cursorPositions.roster.rosterCharID[channel][currentSlot] != NUM_CHOOSABLE_CHARACTERS && current != cssWork.swapSourceSlot[channel])
        {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + current + channel * PLAYERS_PER_TEAM, 10);
        }
        if (ready == expected) {
            cssWork.lineupCursorPrev[channel] = cssWork.lineupCursor[channel];
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            if (cssWork.enterLineupEditAfterMove[channel]) {
                cssWork.enterLineupEditAfterMove[channel] = 0;
                updateCharacterSelectProcessCode(channel, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_ENTER);
            }
        }
    }
}

// .text:0x0007BFF8 size:0x1864 mapped:0x806BB08C
void css_updateLoadAnim(MenuScene *scene, s32 channel) {
    s32 i;
    s32 cpuPort;
    E(u8, FIELDING_POSITION) captainPosition;
    E(u8, FIELDING_POSITION) position;
    s32 doneFrame;
    s32 doneCursorFrame;
    s32 doneCursorPlay;
    s32 randomFrame;
    s32 randomPlay;
    s32 randomCursorFrame;
    s32 donePlay;
    s32 randomCursorPlay;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        captainSelect_setCaptainIcons(scene, channel);
        UI_RECORD(scene, 6)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 8)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x1A)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x1A)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x85)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x85)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x82)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x82)->frame =
#ifdef __MWERKS__
            UI_FRAME(captainIDMappings[Static_Stats_Tables.captainSelectedID[1]]);
#else // BUG: indexed by character. Birdo and Bowser Jr. are past the end, where variantPairs has -1
            UI_FRAME(Static_Stats_Tables.captainSelectedID[1] < NUM_CAPTAINS ? captainIDMappings[Static_Stats_Tables.captainSelectedID[1]] : 0xFF);
#endif
        CHANNEL_RECORD(scene, channel, 0x7E)->frame = UI_FRAME(menuCursors.captain[channel]);
        CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->frame = UI_FRAME(Static_Stats_Tables.playerNumberByPort[1]);
        UI_RECORD(scene, 0x84)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x97)->elementIndex = DEMO_VALUE(0x76, 0x77);
        CHANNEL_RECORD(scene, channel, 0x97)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xB0)->flags &= ~UI_FLAG_VISIBLE;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, i, channel)->flags &= ~UI_FLAG_VISIBLE;
        }
        UI_RECORD(scene, channel)->elementIndex = DEMO_VALUE(0x47, 0x48);
        CHANNEL_RECORD(scene, channel, 2)->elementIndex = DEMO_VALUE(0x47, 0x48);
        CHANNEL_RECORD(scene, channel, 4)->elementIndex = DEMO_VALUE(0x50, 0x51);
        UI_RECORD(scene, channel)->frame = UI_FRAME(40);
        CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(40);
        CHANNEL_RECORD(scene, channel, 4)->frame = 0;
        UI_RECORD(scene, channel)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x10)->frame = UI_FRAME(Static_Stats_Tables.teamName[channel]);
        CHANNEL_RECORD(scene, channel, 0x14)->frame = UI_FRAME(Static_Stats_Tables.teamName[channel]);
        UI_RECORD(scene, 0x1C)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1D)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1E)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1F)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x78)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x79)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x7C)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x7D)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x80)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x81)->flags &= ~UI_FLAG_VISIBLE;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            CHANNEL_RECORD(scene, channel, 4)->frame = 0;
            CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_FORWARD;
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel == 0) {
                CHANNEL_RECORD(scene, channel, 0x1C)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xC)->frame = UI_FRAME(20);
                CHANNEL_RECORD(scene, channel, 0xC)->playMode = UI_PLAY_BACKWARD;
                CHANNEL_RECORD(scene, channel, 0xE)->frame = UI_FRAME(24);
                CHANNEL_RECORD(scene, channel, 0xE)->playMode = UI_PLAY_BACKWARD;
                CHANNEL_RECORD(scene, channel, 0x12)->frame = UI_FRAME(20);
                CHANNEL_RECORD(scene, channel, 0x12)->playMode = UI_PLAY_BACKWARD;
            } else {
                CHANNEL_RECORD(scene, channel, 0x1C)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, channel, 0xC)->flags |= UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, channel, 0x12)->flags |= UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, channel, 0xC)->frame = UI_FRAME(20);
                CHANNEL_RECORD(scene, channel, 0xC)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0xE)->frame = UI_FRAME(24);
                CHANNEL_RECORD(scene, channel, 0xE)->playMode = UI_PLAY_BACKWARD;
                CHANNEL_RECORD(scene, channel, 0x12)->frame = UI_FRAME(20);
                CHANNEL_RECORD(scene, channel, 0x12)->playMode = UI_PLAY_FORWARD;
            }
            CHANNEL_RECORD(scene, channel, 0x6A)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (cursorPositions.roster.rosterCharID[channel][i] == Static_Stats_Tables.captainSelectedID[channel]) {
                    captainPosition = (s8)cursorPositions.roster.positionSwapMapping[channel][i];
                }
            }
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && cssWork.rosterComplete[channel] == 0 && channel == 1) {
                    if (i == captainPosition) {
                        cpuPort = Static_Stats_Tables.playerNumberByPort[0] == 0;
                        ROSTER_RECORD(scene, 0x46, i, channel)->elementIndex = cpuPort + 17;
                        ROSTER_RECORD(scene, 0x46, i, channel)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        ROSTER_RECORD(scene, 0x46, i, channel)->flags &= ~UI_FLAG_VISIBLE;
                    }
                } else {
                    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                        if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                            cpuPort = 1;
                        } else {
                            cpuPort = 0;
                        }
                    }
                    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel != 0) {
                        ROSTER_RECORD(scene, 0x46, i, channel)->elementIndex = cpuPort + 17;
                    } else {
                        ROSTER_RECORD(scene, 0x46, i, channel)->elementIndex = Static_Stats_Tables.playerNumberByPort[channel] + 17;
                    }
                    ROSTER_RECORD(scene, 0x46, i, channel)->frame = 0;
                    ROSTER_RECORD(scene, 0x46, i, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, 0x46, i, channel)->playMode = UI_PLAY_STOP;
                }
                if (cursorPositions.roster.rosterCharID[channel][i] != CHAR_ID_NONE) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->flags |= UI_FLAG_VISIBLE;
                    if (i == cssWork.lineupCursor[channel]) {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->frame = UI_FRAME(10);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->playMode = UI_PLAY_STOP;
                    } else {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->frame = UI_FRAME(20);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->playMode = UI_PLAY_STOP;
                    }
                    position = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                    ROSTER_RECORD(scene, 0x58, position, channel)->frame =
                        UI_FRAME(cursorPositions.roster.rosterCharID[channel][i]);
                    ROSTER_RECORD(scene, 0x58, position, channel)->playMode = UI_PLAY_STOP;
                } else {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->flags &= ~UI_FLAG_VISIBLE;
                }
            }
            teamSelectionSetChemStars(scene, channel);
            if (g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_1_PLAYER_GAME || channel == 0) {
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x91)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_STOP;
            }
            UI_RECORD(scene, 0xAE)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0xAF)->flags |= UI_FLAG_VISIBLE;
        } else {
            CHANNEL_RECORD(scene, channel, 0x1C)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                    cpuPort = 1;
                } else {
                    cpuPort = 0;
                }
            }
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (channel != 0) {
                    ROSTER_RECORD(scene, 0x46, i, channel)->elementIndex = cpuPort + 17;
                } else {
                    ROSTER_RECORD(scene, 0x46, i, channel)->elementIndex = Static_Stats_Tables.playerNumberByPort[channel] + 17;
                }
                ROSTER_RECORD(scene, 0x46, i, channel)->frame = 0;
                if (i == cssWork.lineupCursor[channel]) {
                    ROSTER_RECORD(scene, 0x46, i, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, 0x46, i, channel)->playMode = UI_PLAY_FORWARD;
                } else {
                    ROSTER_RECORD(scene, 0x46, i, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, 0x46, i, channel)->playMode = UI_PLAY_STOP;
                }
                if (cursorPositions.roster.rosterCharID[channel][i] != CHAR_ID_NONE) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->flags |= UI_FLAG_VISIBLE;
                    if (i == cssWork.lineupCursor[channel]) {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->frame = UI_FRAME(10);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->playMode = UI_PLAY_STOP;
                    } else {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->frame = UI_FRAME(20);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->playMode = UI_PLAY_STOP;
                    }
                    position = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                    ROSTER_RECORD(scene, 0x58, position, channel)->frame =
                        UI_FRAME(cursorPositions.roster.rosterCharID[channel][i]);
                    ROSTER_RECORD(scene, 0x58, position, channel)->playMode = UI_PLAY_STOP;
                } else {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->flags &= ~UI_FLAG_VISIBLE;
                }
            }
            teamSelectionSetChemStars(scene, channel);
            CHANNEL_RECORD(scene, channel, 0x6A)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
        }
        if (menuControlVariables->previousScreen == MENU_SCREEN_TEAM_MANAGEMENT) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                if (channel == 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                    doneFrame = 0;
                    doneCursorFrame = 0;
                    donePlay = UI_PLAY_STOP;
                    doneCursorPlay = UI_PLAY_STOP;
                    randomFrame = 0;
                    randomCursorFrame = 0;
                    randomPlay = UI_PLAY_STOP;
                    randomCursorPlay = UI_PLAY_STOP;
                } else {
                    doneFrame = 0;
                    doneCursorFrame = 0;
                    donePlay = UI_PLAY_FORWARD;
                    doneCursorPlay = UI_PLAY_FORWARD;
                    randomFrame = 0;
                    randomCursorFrame = 0;
                    randomPlay = UI_PLAY_FORWARD;
                    randomCursorPlay = UI_PLAY_STOP;
                }
                CHANNEL_RECORD(scene, channel, 0x93)->frame = UI_FRAME(doneFrame);
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = donePlay;
                CHANNEL_RECORD(scene, channel, 0x95)->frame = UI_FRAME(doneCursorFrame);
                CHANNEL_RECORD(scene, channel, 0x95)->playMode = doneCursorPlay;
                CHANNEL_RECORD(scene, channel, 0x8F)->frame = UI_FRAME(randomFrame);
                CHANNEL_RECORD(scene, channel, 0x8F)->playMode = randomPlay;
                CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(randomCursorFrame);
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = randomCursorPlay;
            } else {
                if (channel == 1) {
                    CHANNEL_RECORD(scene, channel, 0x93)->flags &= ~UI_FLAG_VISIBLE;
                } else {
                    CHANNEL_RECORD(scene, channel, 0x93)->flags |= UI_FLAG_VISIBLE;
                    CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
                    CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
                    CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
                    CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
                }
                CHANNEL_RECORD(scene, channel, 0x8F)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
        if (cssWork.challengeRosterLocked && cssWork.rosterComplete[0] && channel == 0 && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE || channel == 0) {
                CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x91)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_STOP;
            }
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        s32 ready;
        s32 expected = 0;

        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            ready = isAnimationDone(scene, (int)channel, 20);
            expected += 2;
            ready += isAnimationDone(scene, channel + 2, 20);
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel == 0) {
                ready += isAnimationDone(scene, channel + 0x6A, 30);
                ready += isAnimationDone(scene, channel + 0xC, 10);
                ready += isAnimationDone(scene, channel + 0xE, 14);
                expected += 4;
                ready += isAnimationDone(scene, channel + 0x12, 10);
            } else {
                ready += isAnimationDone(scene, channel + 0x1C, 10);
                ready += isAnimationDone(scene, channel + 0x6A, 10);
                ready += isAnimationDone(scene, channel + 0xC, 30);
                ready += isAnimationDone(scene, channel + 0xE, 14);
                ready += isAnimationDone(scene, channel + 0x12, 30);
                expected += 6;
                ready += isAnimationDone(scene, channel + 0x89, 5);
            }
        } else {
            ready = isAnimationDone(scene, (int)channel, 20);
            expected += 2;
            ready += isAnimationDone(scene, channel + 2, 20);
            ready += isAnimationDone(scene, channel + 0x1C, 10);
            ready += isAnimationDone(scene, channel + 0x6A, 10);
            expected += 3;
            ready += isAnimationDone(scene, channel + 0x89, 5);
        }
        expected++;
        ready += isAnimationDone(scene, channel + 0x85, 10);
        if (css_chemistryStarsDone(scene, channel) && ready == expected) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007AE3C size:0x11BC mapped:0x806B9ED0
void css_startLoadFromCaptainSelectAnim(MenuScene *scene, s32 channel) {
    s32 i;
    E(s8, FIELDING_POSITION) captainPosition;
    E(s8, FIELDING_POSITION) position;
    s32 cpuPort;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        UI_RECORD(scene, 6)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 8)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0x1C)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1D)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1E)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1F)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x78)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x79)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x7C)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x7D)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x80)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x81)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x97)->elementIndex = DEMO_VALUE(0x76, 0x77);
        CHANNEL_RECORD(scene, channel, 0x99)->elementIndex = DEMO_VALUE(0x75, 0x76);
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, i, channel)->flags &= ~UI_FLAG_VISIBLE;
        }
        UI_RECORD(scene, channel)->elementIndex = DEMO_VALUE(0x47, 0x48);
        CHANNEL_RECORD(scene, channel, 2)->elementIndex = DEMO_VALUE(0x47, 0x48);
        CHANNEL_RECORD(scene, channel, 4)->elementIndex = DEMO_VALUE(0x50, 0x51);
        UI_RECORD(scene, channel)->frame = 0;
        CHANNEL_RECORD(scene, channel, 2)->frame = 0;
        CHANNEL_RECORD(scene, channel, 4)->frame = 0;
        UI_RECORD(scene, channel)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x12)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x12)->playMode = UI_PLAY_BACKWARD;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            CHANNEL_RECORD(scene, channel, 0x1C)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_FORWARD;
            {
                E(s32, CHAR_ID) captain = Static_Stats_Tables.captainSelectedID[channel];

                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    if (cursorPositions.roster.rosterCharID[channel][i] == captain) {
                        captainPosition = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                    }
                }
                Static_Stats_Tables.captainSelectedID[channel] = captain;
            }
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                position = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && cssWork.rosterComplete[channel] == 0 && channel == 1) {
                    if (i == captainPosition) {
                        cpuPort = Static_Stats_Tables.playerNumberByPort[0] == 0;
                        ROSTER_RECORD(scene, 0x46, i, channel)->elementIndex = (s8)cpuPort + 17;
                        ROSTER_RECORD(scene, 0x46, i, channel)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        ROSTER_RECORD(scene, 0x46, i, channel)->flags &= ~UI_FLAG_VISIBLE;
                    }
                } else {
                    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                        if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                            cpuPort = 1;
                        } else {
                            cpuPort = 0;
                        }
                    }
                    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel != 0) {
                        ROSTER_RECORD(scene, 0x46, position, channel)->elementIndex = (s8)cpuPort + 17;
                    } else {
                        ROSTER_RECORD(scene, 0x46, position, channel)->elementIndex = Static_Stats_Tables.playerNumberByPort[channel] + 17;
                    }
                    ROSTER_RECORD(scene, 0x46, position, channel)->frame = 0;
                    ROSTER_RECORD(scene, 0x46, position, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, 0x46, position, channel)->playMode = UI_PLAY_STOP;
                }
                if (cursorPositions.roster.rosterCharID[channel][i] != CHAR_ID_NONE) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->flags |= UI_FLAG_VISIBLE;
                    if (i == cssWork.lineupCursor[channel]) {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->frame = UI_FRAME(10);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->playMode = UI_PLAY_STOP;
                        ROSTER_RECORD(scene, REC_LINEUP_CURSOR, position, channel)->flags |= UI_FLAG_VISIBLE;
                        ROSTER_RECORD(scene, REC_LINEUP_CURSOR, position, channel)->playMode = UI_PLAY_FORWARD;
                    } else {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->frame = UI_FRAME(20);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->playMode = UI_PLAY_STOP;
                        ROSTER_RECORD(scene, REC_LINEUP_CURSOR, position, channel)->flags &= ~UI_FLAG_VISIBLE;
                    }
                    ROSTER_RECORD(scene, 0x58, position, channel)->frame =
                        UI_FRAME(cursorPositions.roster.rosterCharID[channel][i]);
                    ROSTER_RECORD(scene, 0x58, position, channel)->playMode = UI_PLAY_STOP;
                } else {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->flags &= ~UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, REC_LINEUP_CURSOR, position, channel)->flags &= ~UI_FLAG_VISIBLE;
                }
            }
            CHANNEL_RECORD(scene, channel, 0x6A)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel * 5, 0x6E)->frame = 0;
            CHANNEL_RECORD(scene, channel * 5, 0x6E)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel * 5, 0x6F)->frame = 0;
            CHANNEL_RECORD(scene, channel * 5, 0x6F)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel * 5, 0x70)->frame = 0;
            CHANNEL_RECORD(scene, channel * 5, 0x70)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel * 5, 0x71)->frame = 0;
            CHANNEL_RECORD(scene, channel * 5, 0x71)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel * 5, 0x72)->frame = 0;
            CHANNEL_RECORD(scene, channel * 5, 0x72)->playMode = UI_PLAY_STOP;
            if (g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_1_PLAYER_GAME || channel == 0) {
                CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x91)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_FORWARD;
            }
        } else {
            CHANNEL_RECORD(scene, channel, 0x80)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x80)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0x82)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x82)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0x78)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x78)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->frame = 0;
            CHANNEL_RECORD(scene, channel, REC_TEAM_PORT)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0x97)->elementIndex = DEMO_VALUE(0x76, 0x77);
            UI_RECORD(scene, 0x98)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x97)->frame = 0;
            UI_RECORD(scene, 0x97)->flags &= ~UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, 0xB0)->flags &= ~UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x85)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x85)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x1C)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_FORWARD;
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                    cpuPort = 1;
                } else {
                    cpuPort = 0;
                }
            }
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                position = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                if (channel != 0) {
                    ROSTER_RECORD(scene, 0x46, position, channel)->elementIndex = (s8)cpuPort + 17;
                } else {
                    ROSTER_RECORD(scene, 0x46, position, channel)->elementIndex = Static_Stats_Tables.playerNumberByPort[channel] + 17;
                }
                if (i == cssWork.lineupCursor[channel]) {
                    ROSTER_RECORD(scene, 0x46, position, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, 0x46, position, channel)->playMode = UI_PLAY_FORWARD;
                } else {
                    ROSTER_RECORD(scene, 0x46, position, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, 0x46, position, channel)->playMode = UI_PLAY_STOP;
                }
                if (cursorPositions.roster.rosterCharID[channel][i] != CHAR_ID_NONE) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->flags |= UI_FLAG_VISIBLE;
                    if (i == cssWork.lineupCursor[channel]) {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->frame = UI_FRAME(10);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->playMode = UI_PLAY_STOP;
                    } else {
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->frame = UI_FRAME(20);
                        ROSTER_RECORD(scene, REC_ROSTER_SLOT, position, channel)->playMode = UI_PLAY_STOP;
                    }
                    position = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                    ROSTER_RECORD(scene, 0x58, position, channel)->frame =
                        UI_FRAME(cursorPositions.roster.rosterCharID[channel][i]);
                    ROSTER_RECORD(scene, 0x58, position, channel)->playMode = UI_PLAY_STOP;
                } else {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->flags &= ~UI_FLAG_VISIBLE;
                }
            }
            if (menuControlVariables->previousScreen == MENU_SCREEN_TEAM_MANAGEMENT && channel == 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                CHANNEL_RECORD(scene, channel, 0x6A)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_STOP;
            } else {
                CHANNEL_RECORD(scene, channel, 0x6A)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
            }
            teamSelectionSetChemStars(scene, channel);
        }
        if (menuControlVariables->previousScreen == MENU_SCREEN_TEAM_MANAGEMENT || g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE || channel == 0) {
                CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
            }
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                CHANNEL_RECORD(scene, channel, 0x8F)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x91)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_STOP;
            }
        }
        if (cssWork.challengeRosterLocked && cssWork.rosterComplete[0] && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            if (channel == 0) {
                CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
                CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
            } else {
                CHANNEL_RECORD(scene, channel, 0x93)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007AC64 size:0x1D8 mapped:0x806B9CF8
void css_endLoadFromCaptainSelectAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready;
        s32 expected = 2;

        ready = isAnimationDone(scene, (int)channel, 20);
        ready += isAnimationDone(scene, channel + 2, 20);
        ready += isAnimationDone(scene, channel + 0x1C, 10);
        expected += 2;
        ready += isAnimationDone(scene, channel + 0x6A, 10);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            ready += isAnimationDone(scene, channel + 0x89, 5);
            expected += 2;
            ready += isAnimationDone(scene, channel + 0x85, 10);
        }
        if (css_chemistryStarsDone(scene, channel) && ready == expected) {
            makeCursorMovable(channel);
            if (menuControlVariables->previousScreen == MENU_SCREEN_TEAM_MANAGEMENT && channel == 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_READY);
            } else {
                gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            }
        }
    }
}

// .text:0x0007A9D8 size:0x28C mapped:0x806B9A6C
void css_startExitAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
#if VERSION <= VERSION_JP
        UI_RECORD(scene, 0x1C)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1D)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1E)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x1F)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x78)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x79)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x7C)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x7D)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x80)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x81)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0xF)->playMode = UI_PLAY_STOP;
#endif
        UI_RECORD(scene, channel)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(20);
        UI_RECORD(scene, channel)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 4)->frame = UI_FRAME(30);
        CHANNEL_RECORD(scene, channel, 4)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x85)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x85)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = UI_FRAME(5);
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x6A)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x34)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0xB2)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xAE)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xAC)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xC)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0x12)->flags &= ~UI_FLAG_VISIBLE;
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007A748 size:0x290 mapped:0x806B97DC
void css_endExitAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = isAnimationDone(scene, (int)channel, 0);

        ready += isAnimationDone(scene, channel + 2, 0);
        ready += isAnimationDone(scene, channel + 0x85, 0);
        ready += isAnimationDone(scene, channel + 0x6A, 0);
        if (ready == 4) {
            UI_RECORD(scene, channel)->elementIndex = DEMO_VALUE(0x46, 0x47);
            CHANNEL_RECORD(scene, channel, 2)->elementIndex = DEMO_VALUE(0x46, 0x47);
            CHANNEL_RECORD(scene, channel, 0x97)->elementIndex = DEMO_VALUE(0x77, 0x78);
            CHANNEL_RECORD(scene, channel, 0x99)->elementIndex = DEMO_VALUE(0x78, 0x79);
#if VERSION >= VERSION_US
            UI_RECORD(scene, 0x1C)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x1D)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x1E)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x1F)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x78)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x79)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x7C)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x7D)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x80)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0x81)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0xF)->playMode = UI_PLAY_STOP;
#endif
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007A5B8 size:0x190 mapped:0x806B964C
void css_startLeaveAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        UI_RECORD(scene, channel)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 2)->frame = UI_FRAME(20);
        UI_RECORD(scene, channel)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 2)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x85)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x85)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x1C)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x1C)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x6A)->frame = UI_FRAME(30);
        CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE || channel == 0) {
            CHANNEL_RECORD(scene, channel, 0x93)->flags &= ~UI_FLAG_VISIBLE;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x0007A460 size:0x158 mapped:0x806B94F4
void css_endLeaveAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = isAnimationDone(scene, (int)channel, 40);

        ready += isAnimationDone(scene, channel + 2, 40);
        ready += isAnimationDone(scene, channel + 0x85, 30);
        ready += isAnimationDone(scene, channel + 0x1C, 30);
        ready += isAnimationDone(scene, channel + 0x6A, 50);
        if (ready == 5) {
            CHANNEL_RECORD(scene, channel, 0xC)->flags &= ~UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, 0x12)->flags &= ~UI_FLAG_VISIBLE;
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007A194 size:0x2CC mapped:0x806B9228
void css_startRosterCompleteAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 previous = cssWork.lineupCursorPrev[channel];
        s8 rosterSlot;
        s32 i;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                rosterSlot = i;
                break;
            }
        }
        CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
        if (previous == CSS_LINEUP_CURSOR_RANDOM) {
            CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_BACKWARD;
        } else if (previous != CSS_LINEUP_CURSOR_DONE) {
            ROSTER_RECORD(scene, 0x46, previous, channel)->frame = UI_FRAME(15);
            ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
            if (cursorPositions.roster.rosterCharID[channel][rosterSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][rosterSlot] != NUM_CHOOSABLE_CHARACTERS) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->frame = UI_FRAME(10);
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_FORWARD;
            }
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x00079FAC size:0x1E8 mapped:0x806B9040
void css_endRosterCompleteAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = 0;
        s32 expected = 0;
        s32 previous = cssWork.lineupCursorPrev[channel];
        s8 rosterSlot;
        s32 i;
        E(s8, CHAR_ID) character;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                rosterSlot = i;
                break;
            }
        }
        character = cursorPositions.roster.rosterCharID[channel][rosterSlot];
        if (character != CHAR_ID_NONE && character != NUM_CHOOSABLE_CHARACTERS && previous < PLAYERS_PER_TEAM) {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 20);
        }
        if (ready == expected) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x00079CF8 size:0x2B4 mapped:0x806B8D8C
void css_startCursorBackFromDoneAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s8 current = cssWork.lineupCursor[channel];
        s8 previous = cssWork.lineupCursorPrev[channel];
        s8 rosterSlot;
        s32 i;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (current == *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i]) {
                rosterSlot = i;
                break;
            }
        }
        if (previous == CSS_LINEUP_CURSOR_DONE) {
            CHANNEL_RECORD(scene, channel, 0x95)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_BACKWARD;
        } else if (previous == CSS_LINEUP_CURSOR_RANDOM) {
            CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_BACKWARD;
        }
        ROSTER_RECORD(scene, 0x46, current, channel)->frame = 0;
        ROSTER_RECORD(scene, 0x46, current, channel)->playMode = UI_PLAY_FORWARD;
        if (cursorPositions.roster.rosterCharID[channel][rosterSlot] != CHAR_ID_NONE) {
            ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->frame = UI_FRAME(20);
            ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->playMode = UI_PLAY_BACKWARD;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x00079B24 size:0x1D4 mapped:0x806B8BB8
void css_endCursorBackFromDoneAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = 0;
        s32 expected = 0;
        s8 current = cssWork.lineupCursor[channel];
        s32 rosterSlot;
        s32 i;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (current == *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i]) {
                rosterSlot = i;
                break;
            }
        }
        if (cursorPositions.roster.rosterCharID[channel][rosterSlot] != CHAR_ID_NONE) {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + current + channel * PLAYERS_PER_TEAM, 10);
        }
        if (ready == expected) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x00079930 size:0x1F4 mapped:0x806B89C4
void css_startRandomFillAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 i;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            E(s32, FIELDING_POSITION) slot = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
            E(s32, CHAR_ID) character = cursorPositions.roster.rosterCharID[channel][i];

            ROSTER_RECORD(scene, REC_ROSTER_SLOT, slot, channel)->flags |= UI_FLAG_VISIBLE;
            ROSTER_RECORD(scene, REC_ROSTER_SLOT, slot, channel)->frame = 0;
            ROSTER_RECORD(scene, REC_ROSTER_SLOT, slot, channel)->playMode = UI_PLAY_FORWARD;
            ROSTER_RECORD(scene, 0x58, slot, channel)->frame = UI_FRAME(character);
        }
        teamSelectionSetChemStars(scene, channel);
        if (cssWork.lineupCursor[channel] == CSS_LINEUP_CURSOR_DONE) {
            CHANNEL_RECORD(scene, channel, 0x93)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_BACKWARD;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x00079764 size:0x1CC mapped:0x806B87F8
void css_endRandomFillAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        s32 ready = 0;
        s32 expected = 0;
        s32 i;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + i + channel * PLAYERS_PER_TEAM, 20);
        }
        if (css_chemistryStarsDone(scene, channel) && ready == expected) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (*(s8 *)&cursorPositions.roster.rosterSpotFilledInd[channel][i] == 0) {
                    cursorPositions.roster.rosterSpotFilledInd[channel][i] = 1;
                }
            }
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x00079688 size:0xDC mapped:0x806B871C
void css_startCursorToDoneAnim(MenuScene *scene, s32 channel) {
    s32 i;

    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_START) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            ROSTER_RECORD(scene, 0x46, i, channel)->playMode = UI_PLAY_BACKWARD;
        }
        CHANNEL_RECORD(scene, channel, 0x95)->frame = UI_FRAME(10);
        CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
    }
}

// .text:0x00079634 size:0x54 mapped:0x806B86C8
void css_endCursorToDoneAnim(MenuScene *scene, s32 channel) {
    if (isStepActive(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        makeCursorMovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
    }
}

// .text:0x00079394 size:0x2A0 mapped:0x806B8428
void css_updateDoneRandomSwitchAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        if (cssWork.lineupCursor[channel] == CSS_LINEUP_CURSOR_DONE) {
            CHANNEL_RECORD(scene, channel, 0x95)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0x91)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_BACKWARD;
        } else if (cssWork.lineupCursor[channel] == CSS_LINEUP_CURSOR_RANDOM) {
            CHANNEL_RECORD(scene, channel, 0x95)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_BACKWARD;
            CHANNEL_RECORD(scene, channel, 0x91)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_FORWARD;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        s32 ready = 0;
        s32 expected = 0;

        if (cssWork.lineupCursor[channel] == CSS_LINEUP_CURSOR_DONE) {
            expected = 2;
            ready = (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x95)->frame) >= 10) +
                (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x91)->frame) == 0);
        } else if (cssWork.lineupCursor[channel] == CSS_LINEUP_CURSOR_RANDOM) {
            expected = 2;
            ready = (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x95)->frame) == 0) +
                (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0x91)->frame) >= 10);
        }
        if (ready == expected) {
            cssWork.lineupCursorPrev[channel] = cssWork.lineupCursor[channel];
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x0007912C size:0x268 mapped:0x806B81C0
void css_updateClearRosterAnim(MenuScene *scene, s32 channel) {
    s32 i;

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        if (gameSetUpStep.screen == SET_UP_SCREEN_CHARACTER_SELECT) {
            for (i = 1; i < PLAYERS_PER_TEAM; i++) {
                E(s8, FIELDING_POSITION) slot = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
                E(s8, CHAR_ID) character = cursorPositions.roster.rosterCharID[channel][slot];

                if (character != CHAR_ID_NONE && character != NUM_CHOOSABLE_CHARACTERS) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->playMode = UI_PLAY_BACKWARD;
                }
            }
            teamSelectionSetChemStars(scene, channel);
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        s32 ready = 0;
        s32 expected = 0;

        for (i = 1; i < PLAYERS_PER_TEAM; i++) {
            E(s8, FIELDING_POSITION) slot = *(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i];
            E(s8, CHAR_ID) character = cursorPositions.roster.rosterCharID[channel][slot];

            if (character != CHAR_ID_NONE && character != NUM_CHOOSABLE_CHARACTERS) {
                expected++;
                ready += isAnimationDone(scene, REC_ROSTER_SLOT + i + channel * PLAYERS_PER_TEAM, 0);
            }
        }
        if ((gameSetUpStep.screen != SET_UP_SCREEN_CHARACTER_SELECT || css_chemistryStarsDone(scene, channel)) && ready == expected) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            if (cssWork.randomFillAfterClear[channel]) {
                cssRandomFillRoster((u8)channel);
                cssWork.randomFillAfterClear[channel] = 0;
            }
        }
    }
}

// .text:0x00078F78 size:0x1B4 mapped:0x806B800C
void css_updateLineupEditEnterAnim(MenuScene *scene, s32 channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        CHANNEL_RECORD(scene, channel, 0xA)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xA)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x1E)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x8D)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x8D)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_BACKWARD;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            CHANNEL_RECORD(scene, channel, 0x8F)->elementIndex = 8;
            CHANNEL_RECORD(scene, channel, 0x8F)->frame = 0;
            CHANNEL_RECORD(scene, channel, 0x8F)->playMode = UI_PLAY_FORWARD;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        makeCursorMovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
    }
}

// .text:0x00078AC0 size:0x4B8 mapped:0x806B7B54
void css_updateLineupEditExitAnim(MenuScene *scene, s32 channel) {
#if VERSION >= VERSION_JP // the demos leave a character that was picked for a swap as it is
    E(s8, FIELDING_POSITION) previous;
    s8 previousSlot;
    E(s8, FIELDING_POSITION) current;
    s32 i;

    current = cssWork.lineupCursor[channel];
    previous = cssWork.swapSourceSlot[channel];
    if (previous != FIELDING_POSITION_NONE) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                previousSlot = i;
            }
        }
    }
#endif

    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        CHANNEL_RECORD(scene, channel, 0xA)->frame = UI_FRAME(15);
        CHANNEL_RECORD(scene, channel, 0xA)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x1E)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x93)->elementIndex = 9;
        CHANNEL_RECORD(scene, channel, 0x89)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0x89)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0x8D)->frame = UI_FRAME(20);
        CHANNEL_RECORD(scene, channel, 0x8D)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0x6A)->playMode = UI_PLAY_FORWARD;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            CHANNEL_RECORD(scene, channel, 0x8F)->elementIndex = 7;
        }
#if VERSION >= VERSION_JP // the demos do not turn the last row back
        if (previous != FIELDING_POSITION_NONE && previous != current) {
            ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
            if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->frame = UI_FRAME(10);
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_FORWARD;
            }
        }
#endif
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        s32 ready;
        s32 expected = 1;

        ready = isAnimationDone(scene, channel + 0x89, 5);
        expected++;
        ready += isAnimationDone(scene, channel + 0x6A, 10);
#if VERSION >= VERSION_JP // the demos do not turn the last row back
        if (previous != FIELDING_POSITION_NONE && cssWork.leavingScreen == 0 && previous != current && cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE &&
            cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS)
        {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 20);
        }
#endif
        if (ready == expected) {
#if VERSION >= VERSION_JP // the demos do not reset it here
            cssWork.swapSourceSlot[channel] = FIELDING_POSITION_NONE;
#endif
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            if (cssWork.readyAfterLineupEdit[channel]) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LEAVE);
                    updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LEAVE);
                } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                    updateCharacterSelectProcessCode(channel, CHAR_SELECT_PROCESS_CSS_READY);
                } else {
                    updateCharacterSelectProcessCode(channel, CHAR_SELECT_PROCESS_CSS_READY);
                }
                cssWork.readyAfterLineupEdit[channel] = 0;
            } else if (cssWork.leavingScreen) {
                updateCharacterSelectProcessCode(channel, CHAR_SELECT_PROCESS_CSS_EXIT);
            }
        }
    }
}

// .text:0x0007836C size:0x754 mapped:0x806B7400
void css_updateLineupEditPickAnim(MenuScene *scene, s32 channel) {
    s32 ready;
    s32 expected;
    E(s8, FIELDING_POSITION) previous;
    s8 previousSlot;
    E(s8, FIELDING_POSITION) current;
    s8 currentSlot;
    s32 i;

    if (cssWork.swapSourceSelected[channel] == 0) {
        previous = cssWork.swapSourceSlot[channel];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                previousSlot = i;
            }
        }
        if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
#if VERSION >= VERSION_JP // the demos don't check that a character was picked
            if (previous != FIELDING_POSITION_NONE)
#endif
            {
                ROSTER_RECORD(scene, 0x46, previous, channel)->frame = 0;
                ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_FORWARD;
                if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS) {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->frame = UI_FRAME(20);
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_BACKWARD;
                }
            }
            if (cssWork.rosterComplete[channel]) {
                CHANNEL_RECORD(scene, channel, 0x93)->elementIndex = 10;
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_FORWARD;
            }
            makeCursorUnmovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
            ready = 0;
            expected = 0;
            if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS
#if VERSION >= VERSION_JP // the demos do not check for a last row
                && previous != FIELDING_POSITION_NONE
#endif
            )
            {
                expected++;
                ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 10);
            }
            if (ready == expected) {
                cssWork.swapSourceSelected[channel] = 1;
                makeCursorMovable(channel);
                gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            }
        }
    } else {
        current = cssWork.lineupCursor[channel];
        previous = cssWork.swapSourceSlot[channel];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
                previousSlot = i;
            }
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == current) {
                currentSlot = i;
            }
        }
        if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
#if VERSION >= VERSION_JP // the demos do not check for a last row
            if (previous != FIELDING_POSITION_NONE)
#endif
            {
                if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS) {
                    ROSTER_RECORD(scene, 0x58, previous, channel)->frame =
                        UI_FRAME(cursorPositions.roster.rosterCharID[channel][previousSlot]
                                                                                );
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->flags |= UI_FLAG_VISIBLE;
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->frame = UI_FRAME(10);
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_FORWARD;
                } else {
                    ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->flags &= ~UI_FLAG_VISIBLE;
                }
            }
            if (cursorPositions.roster.rosterCharID[channel][currentSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][currentSlot] != NUM_CHOOSABLE_CHARACTERS) {
                ROSTER_RECORD(scene, 0x58, current, channel)->frame =
                    UI_FRAME(cursorPositions.roster.rosterCharID[channel][currentSlot]);
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->frame = UI_FRAME(10);
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->playMode = UI_PLAY_STOP;
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->flags |= UI_FLAG_VISIBLE;
            } else {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, current, channel)->flags &= ~UI_FLAG_VISIBLE;
            }
            if (previous != current
#if VERSION >= VERSION_JP // the demos do not check for a last row
                && previous != FIELDING_POSITION_NONE
#endif
            ) {
                ROSTER_RECORD(scene, 0x46, previous, channel)->frame = UI_FRAME(15);
                ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
            }
            if (cssWork.rosterComplete[channel]) {
                CHANNEL_RECORD(scene, channel, 0x93)->elementIndex = 9;
                CHANNEL_RECORD(scene, channel, 0x93)->frame = UI_FRAME(10);
                CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_STOP;
            }
            css_showCharacterStats(scene, channel);
            makeCursorUnmovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
            ready = 0;
            expected = 0;
            if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS
#if VERSION >= VERSION_JP // the demos do not check for a last row
                && previous != FIELDING_POSITION_NONE
#endif
                && previous != current)
            {
                expected++;
                ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 20);
            }
            if (ready == expected) {
                cssWork.swapSourceSelected[channel] = 0;
                cssWork.swapSourceSlot[channel] = FIELDING_POSITION_NONE;
                makeCursorMovable(channel);
                gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
            }
        }
    }
}

static inline E(s8, FIELDING_POSITION) getSwapSourcePosition(s32 channel) {
    return cssWork.swapSourceSlot[channel];
}

// .text:0x0007805C size:0x310 mapped:0x806B70F0
void css_updateLineupEditCancelAnim(MenuScene *scene, s32 channel) {
    s32 ready;
    E(s8, FIELDING_POSITION) previous;
    s32 expected;
    s8 previousSlot;
    s32 i;

    previous = getSwapSourcePosition(channel);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == previous) {
            previousSlot = i;
        }
    }
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        if (previous != cssWork.lineupCursor[channel]) {
            ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
            if (cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, previous, channel)->playMode = UI_PLAY_FORWARD;
            }
        }
        if (cssWork.rosterComplete[channel]) {
            CHANNEL_RECORD(scene, channel, 0x93)->elementIndex = 9;
            CHANNEL_RECORD(scene, channel, 0x93)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_STOP;
        }
        makeCursorUnmovable(channel);
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] == SET_UP_STEP_PLAYING) {
        ready = 0;
        expected = 0;
        if (cssWork.swapSourceSlot[channel] != cssWork.lineupCursor[channel] && cursorPositions.roster.rosterCharID[channel][previousSlot] != CHAR_ID_NONE &&
            cursorPositions.roster.rosterCharID[channel][previousSlot] != NUM_CHOOSABLE_CHARACTERS)
        {
            expected++;
            ready += isAnimationDone(scene, REC_ROSTER_SLOT + previous + channel * PLAYERS_PER_TEAM, 20);
        }
        if (ready == expected) {
            cssWork.swapSourceSelected[channel] = 0;
            cssWork.swapSourceSlot[channel] = FIELDING_POSITION_NONE;
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        }
    }
}

// .text:0x00078034 size:0x28 mapped:0x806B70C8
void css_startStepWithoutAnim(int unused, int channel) {
    if (isStepClear(gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel])) {
        gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x000776A0 size:0x994 mapped:0x806B6734
void css_updateRosterClearAndZMenu(MenuScene *scene, s32 port) {
    s32 channel = gameSetUpStep.portCaptainSlot[port];
    u16 buttons = Static_Stats_Tables.controllerInputs[port].newInput;
    E(u8, FIELDING_POSITION) captainPosition;
    s32 ready;
    s32 i;

    if (gameSetUpStep.screen == SET_UP_SCREEN_CHARACTER_SELECT && cssWork.zMenuOpen[channel] == 0) {
        if (cssWork.onCharacterGrid[channel] == 0) {
            if (cssWork.lineupCursorPrev[channel] != cssWork.lineupCursor[channel]) {
                css_showCharacterStats(scene, channel);
            }
        } else if (cssWork.gridCursorPrev[channel] != menuCursors.grid[channel]) {
            css_showCharacterStats(scene, channel);
        }
    }
    if ((buttons & INPUT_BUTTON_Y) && menuControlVariables->currentScreen == MENU_SCREEN_CHARACTER_SELECT && cssWork.rosterClearPending[channel] != 0 &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE && cssWork.rosterClearAnimating[channel] == 0)
    {
        if (gameSetUpStep.preventCursorMovement[channel]) {
            makeCursorMovable(channel);
            gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][channel] = SET_UP_STEP_DONE;
        } else {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && channel != 0) {
                gameSetUpStep.currentCharacterSelectProcess[channel] = 0;
            }
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (Static_Stats_Tables.captainSelectedID[channel] == cursorPositions.roster.rosterCharID[channel][i]) {
                captainPosition = cursorPositions.roster.positionSwapMapping[channel][i];
                break;
            }
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (i != (s8)captainPosition) {
                ROSTER_RECORD(scene, REC_ROSTER_SLOT, i, channel)->playMode = UI_PLAY_BACKWARD;
            }
        }
        ROSTER_RECORD(scene, REC_ROSTER_SLOT, (s8)captainPosition, channel)->playMode = UI_PLAY_FORWARD;
        teamSelectionSetChemStars(scene, channel);
        CHANNEL_RECORD(scene, channel, 0x91)->playMode = UI_PLAY_FORWARD;
        if (cssWork.lineupCursorPrev[channel] == CSS_LINEUP_CURSOR_DONE) {
            CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_BACKWARD;
            // BUG: indexed by the port. Player 1 picks the CPU team on channel 1 from port 0.
            CHANNEL_RECORD(scene, port, 0x95)->frame = UI_FRAME(10);
            CHANNEL_RECORD(scene, channel, 0x95)->playMode = UI_PLAY_BACKWARD;
        } else if (cssWork.lineupCursorPrev[channel] == CSS_LINEUP_CURSOR_RANDOM) {
            CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_BACKWARD;
        } else {
            s32 previous = cssWork.lineupCursorPrev[channel];

            ROSTER_RECORD(scene, 0x46, previous, channel)->frame = UI_FRAME(15);
            ROSTER_RECORD(scene, 0x46, previous, channel)->playMode = UI_PLAY_BACKWARD;
            CHANNEL_RECORD(scene, channel, 0x93)->playMode = UI_PLAY_BACKWARD;
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, 0xAC)->flags &= ~UI_FLAG_VISIBLE;
            ROSTER_RECORD(scene, REC_LINEUP_CURSOR, i, channel)->flags &= ~UI_FLAG_VISIBLE;
        }
        cssWork.rosterClearAnimating[channel] = 1;
    }
    if (gameSetUpStep.screen == SET_UP_SCREEN_CHARACTER_SELECT && cssWork.zMenuOpen[channel] == 0 && cssWork.variantChanged[channel] != 0) {
        s32 position = cssWork.lineupCursor[channel];

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == position) {
                break;
            }
        }
        ROSTER_RECORD(scene, 0x58, position, channel)->frame =
            UI_FRAME(cursorPositions.roster.rosterCharID[channel][i]);
        css_showCharacterStats(scene, channel);
        cssWork.variantChanged[channel] = 0;
    }
    if (cssWork.rosterClearAnimating[channel]) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (Static_Stats_Tables.captainSelectedID[channel] == cursorPositions.roster.rosterCharID[channel][i]) {
                captainPosition = cursorPositions.roster.positionSwapMapping[channel][i];
                break;
            }
        }
        if (isAnimationDone(scene, REC_ROSTER_SLOT + (s8)captainPosition + channel * PLAYERS_PER_TEAM, 20) == TRUE) {
            cssWork.rosterClearAnimating[channel] = 0;
            cssWork.rosterClearPending[channel] = 0;
        }
    }
    if (cssWork.zMenuActive[channel]) {
        if (cssWork.zMenuOpen[channel]) {
            switch (cssWork.zMenuPage[channel]) {
            case Z_MENU_PAGE_MAIN:
                css_updateZMenuMainPage(scene, channel);
                break;
            case Z_MENU_PAGE_STAR_MOVES:
                css_updateZMenuStarMovesPage(scene, channel);
                break;
            }
        } else {
            if (cssWork.zMenuPage[channel] == Z_MENU_PAGE_MAIN) {
                if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0xB4)->frame) > 5) {
                    CHANNEL_RECORD(scene, channel, 0xB4)->frame = UI_FRAME(5);
                }
                CHANNEL_RECORD(scene, channel, 0xB4)->playMode = UI_PLAY_BACKWARD;
                CHANNEL_RECORD(scene, channel, 0xB6)->playMode = UI_PLAY_BACKWARD;
                CHANNEL_RECORD(scene, channel, 0xC6)->playMode = UI_PLAY_BACKWARD;
                ready = isAnimationDone(scene, channel + 0xB4, 0);
                ready += isAnimationDone(scene, channel + 0xB6, 0);
                ready += isAnimationDone(scene, channel + 0xC6, 0);
                if (ready == 3) {
                    cssWork.zMenuActive[channel] = 0;
                }
            } else {
                if (UI_FRAME_NUMBER(CHANNEL_RECORD(scene, channel, 0xB4)->frame) > 5) {
                    CHANNEL_RECORD(scene, channel, 0xB4)->frame = UI_FRAME(5);
                }
                CHANNEL_RECORD(scene, channel, 0xB4)->playMode = UI_PLAY_BACKWARD;
                CHANNEL_RECORD(scene, channel, 0xE2)->playMode = UI_PLAY_BACKWARD;
#if VERSION < VERSION_JP // the demos also close the page's character panel
                CHANNEL_RECORD(scene, channel, 0xE4)->playMode = UI_PLAY_BACKWARD;
                ready = isAnimationDone(scene, channel + 0xE2, 0);
                ready += isAnimationDone(scene, channel + 0xE4, 0);
                if (ready == 2) {
#else
                if (isAnimationDone(scene, channel + 0xE2, 0) == TRUE) {
#endif
                    cssWork.zMenuActive[channel] = 0;
                }
            }
            cssWork.zMenuPageDrawn[channel] = 0;
        }
    }
}

// .text:0x00076DF0 size:0x8B0 mapped:0x806B5E84
void css_updateZMenuMainPage(MenuScene *scene, u8 channel) {
    E(s32, CHAR_ID) character;
    s32 i;
    u32 characterFrame;
    u8 pushPull;
    u8 highLow;
    u32 abilities;
    u8 stance;

    if (cssWork.zMenuPageDrawn[channel] == 0) {
        if (menuControlVariables->currentScreen == MENU_SCREEN_CAPTAIN_SELECT) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                character = mapCaptainCursorPositionToCharID[menuCursors.captain[(s32)channel]];
            } else {
                character = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[(s32)channel]];
            }
        } else {
            if (cssWork.onCharacterGrid[channel] == 0) {
                s32 current = cssWork.lineupCursor[channel];

                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == current) {
                        break;
                    }
                }
                character = cursorPositions.roster.rosterCharID[channel][i];
            } else {
                character = menuCursors.grid[(s32)channel];
                if (character == CHAR_ID_NONE) {
                    cssWork.zMenuPageDrawn[channel] = 0;
                    return;
                }
            }
            cssWork.zMenuCharID[channel] = character;
        }
        characterFrame = character << 16;
        abilities = Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.FieldingStats;
        pushPull = Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.HitTrajectoryPushPull;
        highLow = Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.HitTrajectoryHighLow;
        stance = Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.BattingStance;
#if VERSION < VERSION_JP // the demos restart the opening animation on every redraw
        CHANNEL_RECORD(scene, channel, 0xB4)->frame = 0;
#endif
        CHANNEL_RECORD(scene, channel, 0xB4)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0xCA)->frame = characterFrame;
        CHANNEL_RECORD(scene, channel, 0xCC)->frame = UI_FRAME(zMenu_getIconFrame(character));
        CHANNEL_RECORD(scene, channel, 0xC6)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xDE)->frame = characterFrame;
        css_setFieldingAbilityIcons(scene, channel, abilities);
        CHANNEL_RECORD(scene, channel, 0xD2)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xD4)->frame = UI_FRAME(1);
        CHANNEL_RECORD(scene, channel, 0xD6)->frame = UI_FRAME(2);
        CHANNEL_RECORD(scene, channel, 0xD8)->frame = UI_FRAME(3);
        CHANNEL_RECORD(scene, channel, 0xDA)->frame = UI_FRAME(4);
        CHANNEL_RECORD(scene, channel, 0xDC)->frame = UI_FRAME(5);
        CHANNEL_RECORD(scene, channel, 0xBA)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xBC)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xBE)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xC0)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xC2)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xC4)->frame = 0;
        switch (pushPull) {
        case 0:
            CHANNEL_RECORD(scene, channel, 0xBA)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0xBC)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0xBE)->playMode = UI_PLAY_STOP;
            break;
        case 1:
            if (stance == 0) {
                CHANNEL_RECORD(scene, channel, 0xBA)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xBC)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0xBE)->playMode = UI_PLAY_STOP;
            } else {
                CHANNEL_RECORD(scene, channel, 0xBA)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xBC)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xBE)->playMode = UI_PLAY_FORWARD;
            }
            break;
        case 2:
            if (stance == 0) {
                CHANNEL_RECORD(scene, channel, 0xBA)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xBC)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xBE)->playMode = UI_PLAY_FORWARD;
            } else {
                CHANNEL_RECORD(scene, channel, 0xBA)->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, channel, 0xBC)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, channel, 0xBE)->playMode = UI_PLAY_STOP;
            }
            break;
        }
        switch (highLow) {
        case 0:
            CHANNEL_RECORD(scene, channel, 0xC0)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0xC2)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0xC4)->playMode = UI_PLAY_STOP;
            break;
        case 1:
            CHANNEL_RECORD(scene, channel, 0xC0)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0xC2)->playMode = UI_PLAY_FORWARD;
            CHANNEL_RECORD(scene, channel, 0xC4)->playMode = UI_PLAY_STOP;
            break;
        case 2:
            CHANNEL_RECORD(scene, channel, 0xC0)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0xC2)->playMode = UI_PLAY_STOP;
            CHANNEL_RECORD(scene, channel, 0xC4)->playMode = UI_PLAY_FORWARD;
            break;
        }
        CHANNEL_RECORD(scene, channel, 0xE0)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xE0)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0xB6)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos go on from the current frame
        CHANNEL_RECORD(scene, channel, 0xC6)->frame = 0;
#endif
        CHANNEL_RECORD(scene, channel, 0xC6)->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEE, 0xEA))->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEE, 0xEA))->playMode = UI_PLAY_STOP;
        CHANNEL_RECORD(scene, channel, 0xE2)->playMode = UI_PLAY_BACKWARD;
#if VERSION < VERSION_JP // the demos' star moves page has its own character panel (0xE4)
        CHANNEL_RECORD(scene, channel, 0xE4)->playMode = UI_PLAY_BACKWARD;
#endif
        cssWork.zMenuPageDrawn[channel] = 1;
    }
    if (menuControlVariables->currentScreen == MENU_SCREEN_CHARACTER_SELECT && cssWork.onCharacterGrid[channel] != 0 &&
        cssWork.zMenuCharID[channel] != menuCursors.grid[(s32)channel])
    {
        css_showCharacterStats(scene, channel);
        cssWork.zMenuPageDrawn[channel] = 0;
    }
}

// .text:0x00076874 size:0x57C mapped:0x806B5908
void css_updateZMenuStarMovesPage(MenuScene *scene, u8 channel) {
    E(s32, CHAR_ID) character;
    s32 i;
    s32 star;
    int swing;
    int pitch;
    E(u32, CAPTAIN_STAR_TYPE) starType;
    s32 starIndex;
    s32 swingId;
    s32 pitchId;

    if (cssWork.zMenuPageDrawn[channel] == 0) {
        CHANNEL_RECORD(scene, channel, 0xE0)->flags &= ~UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xE0)->playMode = UI_PLAY_STOP;
        CHANNEL_RECORD(scene, channel, 0xB6)->playMode = UI_PLAY_BACKWARD;
        CHANNEL_RECORD(scene, channel, 0xC6)->playMode = UI_PLAY_BACKWARD;
        if (menuControlVariables->currentScreen == MENU_SCREEN_CAPTAIN_SELECT) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                character = mapCaptainCursorPositionToCharID[menuCursors.captain[channel]];
            } else {
                character = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[channel]];
            }
        } else if (cssWork.onCharacterGrid[channel] == 0) {
            s32 current = cssWork.lineupCursor[channel];

            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (*(s8 *)&cursorPositions.roster.positionSwapMapping[channel][i] == current) {
                    break;
                }
            }
            character = cursorPositions.roster.rosterCharID[channel][i];
        } else {
            character = menuCursors.grid[channel];
            if (character == CHAR_ID_NONE) {
                cssWork.zMenuPageDrawn[channel] = 0;
                return;
            }
        }
        cssWork.zMenuCharID[channel] = character;
        starType = Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.CaptainStarHitPitch;
#if VERSION < VERSION_JP // the demos' star moves page has its own character panel (0xE4) with the character's picture (0xEC)
        CHANNEL_RECORD(scene, channel, 0xE4)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xEC)->frame = UI_FRAME(character);
#endif
        if (starType == CAPTAIN_STAR_TYPE_NONE) {
            swing = regularStarIconIndex(Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.NonCaptainStarSwing);
            pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.NonCaptainStarPitch);
        } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            swing = (starType - 1) & 0xFF;
            pitch = swing;
        } else {
            star = starType - 1;
            starIndex = translateStarPitchHitIndex(star);
#if VERSION >= VERSION_US
            if ((s8)starIndex != -1 && ((s8 *)&g_Challenge)[0x15F1 + (s8)starIndex] == 0 && menuControlVariables->currentScreen == MENU_SCREEN_CAPTAIN_SELECT) {
                swing = regularStarIconIndex(Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.NonCaptainStarSwing);
                pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.NonCaptainStarPitch);
            } else if ((s8)starIndex != -1 && g_Challenge.itemOwned[(s8)starIndex] == 0 && menuControlVariables->currentScreen == MENU_SCREEN_CHARACTER_SELECT) {
#else
            if ((s8)starIndex != -1 && g_Challenge.itemOwned[(s8)starIndex] == 0) {
#endif
                swing = regularStarIconIndex(Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.NonCaptainStarSwing);
                pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[(s8)(character / CHAR_STATS_PER_ROW)][(s8)(character % CHAR_STATS_PER_ROW)].stats.NonCaptainStarPitch);
            } else {
                swing = star & 0xFF;
                pitch = (starType - 1) & 0xFF;
            }
        }
        swingId = translateStarSwing(swing);
        pitchId = translateStarPitch(pitch);
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xE8, 0xE6))->elementIndex = swingId;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xE8, 0xE6))->frame = 0;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xE8, 0xE6))->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEA, 0xE8))->elementIndex = pitchId;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEA, 0xE8))->frame = 0;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEA, 0xE8))->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEE, 0xEA))->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, DEMO_VALUE(0xEE, 0xEA))->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, channel, 0xE2)->playMode = UI_PLAY_FORWARD;
#if VERSION < VERSION_JP // the star moves page's own character panel
        CHANNEL_RECORD(scene, channel, 0xE4)->playMode = UI_PLAY_FORWARD;
#endif
        cssWork.zMenuPageDrawn[channel] = 1;
    }
    if (menuControlVariables->currentScreen == MENU_SCREEN_CHARACTER_SELECT && cssWork.onCharacterGrid[channel] != 0 &&
        cssWork.zMenuCharID[channel] != menuCursors.grid[(s32)channel])
    {
        css_showCharacterStats(scene, channel);
        cssWork.zMenuPageDrawn[channel] = 0;
    }
}
// .text:0x00076650 size:0x224 mapped:0x806B56E4
void css_setFieldingAbilityIcons(MenuScene *scene, u8 channel, u32 abilities) {
    s32 icons[2];
    s32 iconCount;
    s32 i;

    // BUG: fills two bytes of the pair of s32 icon indices, so the second is
    // stack garbage when the character has only one ability.
#ifdef __MWERKS__
    memset(icons, -1, 2);
#else
    memset(icons, -1, sizeof(icons));
#endif
    for (i = 0, iconCount = 0; i < 14; i++) {
        if (abilities & (1 << i)) {
            switch (i) {
            case 0:
                i++;
                break;
            case 1:
                icons[iconCount++] = 1;
                break;
            case 2:
                icons[iconCount++] = 2;
                break;
            case 3:
                icons[iconCount++] = 3;
                break;
            case 4:
                icons[iconCount++] = 4;
                break;
            case 5:
                icons[iconCount++] = 5;
                break;
            case 6:
                icons[iconCount++] = 6;
                break;
            case 7:
                icons[iconCount++] = 7;
                break;
            case 8:
                icons[iconCount++] = 8;
                break;
            case 9:
                icons[iconCount++] = 9;
                break;
            case 10:
                icons[iconCount++] = 10;
                break;
            case 11:
                icons[iconCount++] = 11;
                break;
            case 12:
                icons[iconCount++] = 12;
                break;
            default:
                icons[iconCount++] = 13;
                break;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        icons[i]--;
    }
    for (i = 0; i < 2; i++) {
        if (icons[i] < 0) {
            icons[i] = 12;
        }
    }
    CHANNEL_RECORD(scene, channel, 0xCE)->frame = UI_FRAME(icons[0]);
    CHANNEL_RECORD(scene, channel, 0xD0)->frame = UI_FRAME(icons[1]);
}

// .text:0x0007664C size:0x4 mapped:0x806B56E0
void fn_2_7664C(void) {
    return;
}

// .text:0x0007630C size:0x340 mapped:0x806B53A0
void captainSelect_animateCaptainIcons(MenuScene *scene, u8 channel) {
    u8 slot;
    E(s32, CHAR_ID) current;
    E(s32, CHAR_ID) previous;
    u8 currentStar;
    u8 previousStar;

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        slot = gameSetUpStep.portCaptainSlot[0];
    } else {
        slot = gameSetUpStep.portCaptainSlot[channel];
    }
    current = mapCaptainCursorPositionToCharID[menuCursors.captain[slot]];
    previous = mapCaptainCursorPositionToCharID[cursorPositions.cursor[slot]];
    currentStar = Static_Stats_Tables.characterStats[current / CHAR_STATS_PER_ROW][current % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
    previousStar = Static_Stats_Tables.characterStats[previous / CHAR_STATS_PER_ROW][previous % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
    CHANNEL_RECORD(scene, slot, 0x82)->frame = UI_FRAME(captainStarIconFrames[currentStar]);
    CHANNEL_RECORD(scene, slot, 0x85)->frame = UI_FRAME(10);
    CHANNEL_RECORD(scene, slot, 0x87)->frame = UI_FRAME(10);
    CHANNEL_RECORD(scene, slot, 0x85)->playMode = UI_PLAY_STOP;
    CHANNEL_RECORD(scene, slot, 0x87)->playMode = UI_PLAY_STOP;
    overrideUIPartTexture(scene, slot + 0x89, 1, 3, captainStarIconFrames[currentStar]);
    overrideUIPartTexture(scene, slot + 0x8B, 1, 3, captainStarIconFrames[previousStar]);
    CHANNEL_RECORD(scene, slot, 0x7E)->frame = UI_FRAME(captainStarIconFrames[currentStar]);
    CHANNEL_RECORD(scene, slot, 0x1A)->flags |= UI_FLAG_VISIBLE;
    CHANNEL_RECORD(scene, slot, 0x1A)->playMode = UI_PLAY_FORWARD;
    CHANNEL_RECORD(scene, slot, 0x80)->frame = 0;
    CHANNEL_RECORD(scene, slot, 0x89)->frame = 0;
    CHANNEL_RECORD(scene, slot, 0x8B)->frame = UI_FRAME(10);
    CHANNEL_RECORD(scene, slot, 0x78)->frame = 0;
    CHANNEL_RECORD(scene, slot, 0x7C)->frame = 0;
    CHANNEL_RECORD(scene, slot, 0x80)->playMode = UI_PLAY_FORWARD;
    CHANNEL_RECORD(scene, slot, 0x89)->playMode = UI_PLAY_FORWARD;
    CHANNEL_RECORD(scene, slot, 0x8B)->playMode = UI_PLAY_BACKWARD;
    CHANNEL_RECORD(scene, slot, 0x78)->playMode = UI_PLAY_FORWARD;
    CHANNEL_RECORD(scene, slot, 0x7C)->playMode = UI_PLAY_FORWARD;
}

// .text:0x000760CC size:0x240 mapped:0x806B5160
void captainSelect_animateChallengeCaptainIcons(MenuScene *scene) {
    E(s32, CHAR_ID) current = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[0]];
    E(s32, CHAR_ID) previous = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][cursorPositions.cursor[0]];
    E(u8, CAPTAIN_STAR_TYPE) currentStar = Static_Stats_Tables.characterStats[current / CHAR_STATS_PER_ROW][current % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
    E(u8, CAPTAIN_STAR_TYPE) previousStar = Static_Stats_Tables.characterStats[previous / CHAR_STATS_PER_ROW][previous % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;

    animateChallengeCaptainStars(scene, currentStar, previousStar);
}

// .text:0x0007609C size:0x30 mapped:0x806B5130
void fn_2_7609C(s32 unused, u8 team, u8 state) {
    if (state == 0) {
        css_getTeamLineupIndex(team, 0);
    }
}

// .text:0x00076098 size:0x4 mapped:0x806B512C
void fn_2_76098(void) {
    return;
}

// .text:0x00075BE4 size:0x4B4 mapped:0x806B4C78
void teamSelectionSetChemStars(MenuScene *scene, s32 channel) {
    s32 level;
    s32 i;
    s32 sum = 0;
    s32 average = 0;
    s32 count = 0;

    level = 0;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.chemWCaptain[channel][i] != 0 && cursorPositions.roster.rosterCharID[channel][i] != Static_Stats_Tables.captainSelectedID[channel]) {
            sum += cursorPositions.roster.chemWCaptain[channel][i];
            count++;
        }
    }
    if (count != 0) {
        average = sum / count;
    }
    if (average >= 70) {
        level = 5;
    } else if (average <= 69 && average >= 55) {
        level = 4;
    } else if (average <= 54 && average >= 35) {
        level = 3;
    } else if (average <= 34 && average >= 15) {
        level = 2;
    } else if (average <= 14 && average > 0) {
        level = 1;
    }
    Static_Stats_Tables.startingChemStars[channel] = level;
    for (i = 0; i < MAX_TEAM_STARS; i++) {
        if (UI_FRAME_NUMBER(STAR_RECORD(scene, 0x6E, i, channel)->frame) == 30) {
            STAR_RECORD(scene, 0x6E, i, channel)->playMode = UI_PLAY_FORWARD;
        }
    }
    for (i = 0; i < level; i++) {
        STAR_RECORD(scene, 0x6E, i, channel)->frame = 0;
        STAR_RECORD(scene, 0x6E, i, channel)->playMode = UI_PLAY_FORWARD;
    }
}

// .text:0x00075B58 size:0x8C mapped:0x806B4BEC
E(u8, BOOL) css_chemistryStarsDone(MenuScene *scene, s32 channel) {
    s32 i;
    u8 count = Static_Stats_Tables.startingChemStars[channel];
    s32 ready = 0;
    s32 expected = 0;

    for (i = 0; i < count; i++) {
        expected++;
        ready += stopUIRecordAtFrame(scene, 0x6E + i + channel * MAX_TEAM_STARS, 30) != 0;
    }
    return ready == expected;
}

// .text:0x00074F40 size:0xC18 mapped:0x806B3FD4
void css_showCharacterStats(MenuScene *scene, s32 channel) {
    E(s32, CHAR_ID) character;
    s32 pitching;
    s32 batting;
    s32 running;
    s32 fielding;
    s8 variant;
    s32 i;

    if (menuControlVariables->currentScreen == MENU_SCREEN_CAPTAIN_SELECT || gameSetUpStep.currentCharacterSelectProcess[channel] == CHAR_SELECT_PROCESS_CSS_EXIT) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            character = mapCaptainCursorPositionToCharID[menuCursors.captain[channel]];
        } else {
            character = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[0]];
        }
        pitching = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.PitchingStatBar;
        batting = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.BattingStatBar;
        running = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.RunningStatBar;
        fielding = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.FieldingStatBar;
        css_setStatBar(scene, channel, pitching, 1);
        css_setStatBar(scene, channel, running, 3);
        css_setStatBar(scene, channel, batting, 0);
        css_setStatBar(scene, channel, fielding, 2);
        CHANNEL_RECORD(scene, channel, 0xAE)->flags &= ~UI_FLAG_VISIBLE;
        return;
    }
    if (cssWork.onCharacterGrid[channel]) {
        character = menuCursors.grid[channel];
        CHANNEL_RECORD(scene, channel, 0xB2)->flags &= ~UI_FLAG_VISIBLE;
    } else if (cssWork.lineupCursor[channel] != CSS_LINEUP_CURSOR_DONE && cssWork.lineupCursor[channel] != CSS_LINEUP_CURSOR_RANDOM) {
        s8 position = cssWork.lineupCursor[channel];

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if ((s8)cursorPositions.roster.positionSwapMapping[channel][i] == position) {
                character = cursorPositions.roster.rosterCharID[channel][i];
            }
        }
    } else {
        character = CHAR_ID_NONE;
    }
    if (character != CHAR_ID_NONE && setVariantsSelected(0, character, 2) && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        CHANNEL_RECORD(scene, channel, 0xB2)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xB2)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xB2)->playMode = UI_PLAY_FORWARD;
        variant = css_getVariantColor(character);
        CHANNEL_RECORD(scene, channel, 0xAE)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xAE)->frame = UI_FRAME(variant);
    } else {
        CHANNEL_RECORD(scene, channel, 0xB2)->flags &= ~UI_FLAG_VISIBLE;
#if VERSION >= VERSION_US
        if (cssWork.lineupCursor[channel] != CSS_LINEUP_CURSOR_DONE && cssWork.lineupCursor[channel] != CSS_LINEUP_CURSOR_RANDOM)
#endif
        {
            CHANNEL_RECORD(scene, channel, 0xAE)->flags |= UI_FLAG_VISIBLE;
            CHANNEL_RECORD(scene, channel, 0xAE)->frame = 0;
        }
    }
    CHANNEL_RECORD(scene, channel, 0xAC)->flags |= UI_FLAG_VISIBLE;
    if (character >= 0 && character < NUM_CHOOSABLE_CHARACTERS) {
        batting = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.BattingStatBar;
        running = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.RunningStatBar;
        pitching = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.PitchingStatBar;
        fielding = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats.FieldingStatBar;
        CHANNEL_RECORD(scene, channel, 0xB0)->flags |= UI_FLAG_VISIBLE;
        CHANNEL_RECORD(scene, channel, 0xB0)->frame = UI_FRAME(character);
        CHANNEL_RECORD(scene, channel, 0xAC)->frame = 0;
        CHANNEL_RECORD(scene, channel, 0xAC)->playMode = UI_PLAY_FORWARD;
    } else {
        batting = running = pitching = fielding = 0;
        CHANNEL_RECORD(scene, channel, 0xB0)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (character >= 0 && character < NUM_CHOOSABLE_CHARACTERS) {
        css_setStatBar(scene, channel, pitching, 1);
        css_setStatBar(scene, channel, running, 3);
        css_setStatBar(scene, channel, batting, 0);
        css_setStatBar(scene, channel, fielding, 2);
    } else {
        CHANNEL_RECORD(scene, channel, 0x97)->flags &= ~UI_FLAG_VISIBLE;
    }
}

// .text:0x00074E14 size:0x12C mapped:0x806B3EA8
void css_setStatBar(MenuScene *scene, s32 channel, s32 rating, u8 bar) {
    s32 rgba;

    CHANNEL_RECORD(scene, channel, 0x97)->flags |= UI_FLAG_VISIBLE;
    CHANNEL_RECORD(scene, channel, 0x97)->frame = 0;
    CHANNEL_RECORD(scene, channel, 0x97)->playMode = UI_PLAY_FORWARD;
    STAT_RECORD(scene, 0x9B, bar, channel)->frame = UI_FRAME(rating - 1);
    rgba = getUIPartColor(scene, 0xAB, 0, (rating + 1) / 2 - 1);
    STAT_RECORD(scene, 0xA3, bar, channel)->frame = UI_FRAME(rating - 1);
    STAT_RECORD(scene, 0xA3, bar, channel)->rgba = rgba;
}

// Variant colour index that css_getVariantColor returns (0 is the base colour). The palette
// frame of the variant record is this number.
typedef enum _CSS_VARIANT_COLOR {
    CSS_VARIANT_COLOR_RED = 1,
    CSS_VARIANT_COLOR_BLUE = 2,
    CSS_VARIANT_COLOR_YELLOW = 3,
    CSS_VARIANT_COLOR_GREEN = 4,
    CSS_VARIANT_COLOR_PURPLE = 5,
} CSS_VARIANT_COLOR;

// .text:0x00074DB8 size:0x5C mapped:0x806B3E4C
s32 css_getVariantColor(E(s32, CHAR_ID) character) {
    switch (character) {
    case CHAR_ID_TOAD_RED:
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_PARATROOPA_RED:
    case CHAR_ID_PIANTA_RED:
    case CHAR_ID_NOKI_RED:
    case CHAR_ID_MAGIKOOPA_RED:
    case CHAR_ID_KOOPA_RED:
    case CHAR_ID_DRYBONES_RED:
    case CHAR_ID_BRO_FIRE:
        return CSS_VARIANT_COLOR_RED;
    case CHAR_ID_PIANTA_BLUE:
    case CHAR_ID_NOKI_BLUE:
    case CHAR_ID_TOAD_BLUE:
    case CHAR_ID_MAGIKOOPA_BLUE:
    case CHAR_ID_SHYGUY_BLUE:
#if VERSION >= VERSION_US
    case CHAR_ID_DRYBONES_BLUE:
#endif
    case CHAR_ID_BRO_BOOMERANG:
        return CSS_VARIANT_COLOR_BLUE;
    case CHAR_ID_PIANTA_YELLOW:
    case CHAR_ID_TOAD_YELLOW:
    case CHAR_ID_MAGIKOOPA_YELLOW:
    case CHAR_ID_SHYGUY_YELLOW:
        return CSS_VARIANT_COLOR_YELLOW;
    case CHAR_ID_KOOPA_GREEN:
    case CHAR_ID_NOKI_GREEN:
    case CHAR_ID_BRO_HAMMER:
    case CHAR_ID_TOAD_GREEN:
    case CHAR_ID_MAGIKOOPA_GREEN:
    case CHAR_ID_PARATROOPA_GREEN:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_DRYBONES_GREEN:
        return CSS_VARIANT_COLOR_GREEN;
    case CHAR_ID_TOAD_PURPLE:
        return CSS_VARIANT_COLOR_PURPLE;
    case CHAR_ID_SHYGUY_BLACK:
#if VERSION <= VERSION_JP
    case CHAR_ID_DRYBONES_BLUE:
#endif
        return 6;
    default:
        return 0;
    }
}

// .text:0x00074D8C size:0x2C mapped:0x806B3E20
void mainMenu_startButtonScene(void) {
    insertSceneTask(mainMenu_initButtonScene, 0x1000);
}

// .text:0x00074CD8 size:0xB4 mapped:0x806B3D6C
void mainMenu_initButtonScene(void) {
    DrawingSceneStruct *node;
    int i;

    addGraphicsElementToScene(node = currentDrawingItem, mainMenuButtonLayout);
    for (i = 0; i < MAIN_MENU_OPTIONS; i++) {
        overrideUIPartTexture(node, i + US_JP(0x18, 0x1B), 1, 0x36, i);
    }
    overrideUIPartTexture(node, US_JP(0x20, 0x24), 1, 0x32, 0);
    mainMenuCursorShown = menuCursors.mainMenu;
#if VERSION <= VERSION_JP
    lbl_2_bss_A844_GYQJ01 = menuCursors.promptTimer;
#endif
    currentDrawingItem->func = mainMenu_updateButtonScene;
}

// .text:0x000747FC size:0x4DC mapped:0x806B3890
void mainMenu_updateButtonScene(void) {
    MenuScene *scene = (MenuScene *)currentDrawingItem;
    s32 cursor = menuCursors.mainMenu;
    s32 handle;

    if (Static_Stats_Tables.sceneAlive == 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)scene);
        removeCurrentDrawingItem();
        Static_Stats_Tables.sceneAlive = 0xFF;
        return;
    }
    switch (gameSetUpStep.currentCharacterSelectProcess[0]) {
    case CHAR_SELECT_PROCESS_MAIN_MENU_OPEN:
        mainMenu_startOpenAnim(scene);
        mainMenu_endOpenAnim(scene);
        break;
    case CHAR_SELECT_PROCESS_MAIN_MENU_NO_ANIM:
        if (cursorLockStateIs(SET_UP_STEP_START)) {
            makeCursorUnmovable(0);
            gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            makeCursorMovable(0);
            gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_DONE;
        }
        break;
    case CHAR_SELECT_PROCESS_MAIN_MENU_CURSOR_MOVE:
        mainMenu_startCursorMoveAnim(scene);
        mainMenu_endCursorMoveAnim(scene);
        break;
    case CHAR_SELECT_PROCESS_MAIN_MENU_IDLE:
        if (cursorLockStateIs(SET_UP_STEP_START)) {
            handle = cursor + US_JP(0x11, 0x13);
            UI_RECORD(scene, handle)->frame = UI_FRAME(14);
            UI_RECORD(scene, handle)->playMode = UI_PLAY_FORWARD;
            gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            if (Static_Stats_Tables.controllerInputs[0].currentHeldInput == 0 && Static_Stats_Tables.mainMenuMoveHeld != 0) {
                Static_Stats_Tables.mainMenuHoldEnded = 1;
                if (menuCursors.mainMenu != menuCursors.mainMenuPrev) {
                    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_MAIN_MENU_CURSOR_MOVE);
                }
                mainMenuCursorShown = mainMenuHeldCursor[0];
                Static_Stats_Tables.mainMenuMoveHeld = 0;
            } else {
                handle = cursor + US_JP(0x11, 0x13);
                if (isAnimationDone(scene, handle, 55) == TRUE) {
                    UI_RECORD(scene, handle)->frame = UI_FRAME(14);
                    UI_RECORD(scene, handle)->playMode = UI_PLAY_FORWARD;
                }
            }
        }
        break;
    case CHAR_SELECT_PROCESS_MAIN_MENU_CONFIRM:
        if (cursorLockStateIs(SET_UP_STEP_START)) {
            CHANNEL_RECORD(scene, cursor, US_JP(0x11, 0x13))->frame = UI_FRAME(55);
            CHANNEL_RECORD(scene, cursor, US_JP(0x11, 0x13))->playMode = UI_PLAY_FORWARD;
            makeCursorUnmovable(0);
            gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_PLAYING;
        }
        if (gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] == SET_UP_STEP_PLAYING) {
            if (isAnimationDone(scene, cursor + US_JP(0x11, 0x13), 65) == TRUE) {
                makeCursorMovable(0);
                gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_DONE;
            }
        }
        break;
    }
}

// .text:0x0007463C size:0x1C0 mapped:0x806B36D0
void mainMenu_startOpenAnim(MenuScene *scene) {
    s32 i;
    s32 current;

    current = menuCursors.mainMenu;
    if (cursorLockStateIs(SET_UP_STEP_START)) {
        for (i = 0; i < MAIN_MENU_OPTIONS; i++) {
            if (current == i) {
                CHANNEL_RECORD(scene, i, 3)->flags |= UI_FLAG_VISIBLE;
                CHANNEL_RECORD(scene, i, 3)->frame = 0;
                CHANNEL_RECORD(scene, i, 3)->playMode = UI_PLAY_FORWARD;
                CHANNEL_RECORD(scene, i, US_JP(0x18, 0x1B))->frame = 0;
                CHANNEL_RECORD(scene, i, US_JP(0x18, 0x1B))->playMode = UI_PLAY_FORWARD;
            } else {
                CHANNEL_RECORD(scene, i, US_JP(0x18, 0x1B))->frame = 0;
                CHANNEL_RECORD(scene, i, US_JP(0x18, 0x1B))->playMode = UI_PLAY_STOP;
                CHANNEL_RECORD(scene, i, 3)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
#if VERSION >= VERSION_JP // the demos fade in elsewhere
        if (sceneTransition.state != SCENE_TRANSITION_NONE) {
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        }
#endif
        UI_RECORD(scene, US_JP(0x20, 0x24))->frame = 0;
        UI_RECORD(scene, US_JP(0x20, 0x24))->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(0);
        gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x00074564 size:0xD8 mapped:0x806B35F8
void mainMenu_endOpenAnim(MenuScene *scene) {
    s32 i;
    s32 ready;
    s32 expected;
    s32 current;

    current = menuCursors.mainMenu;
    if (cursorLockStateIs(SET_UP_STEP_PLAYING)) {
        ready = 0;
        expected = 0;
        for (i = 0; i < MAIN_MENU_OPTIONS; i++) {
            if (current == i) {
                expected++;
                ready += isAnimationDone(scene, i + 3, 14);
            }
        }
        ready += isAnimationDone(scene, US_JP(0x20, 0x24), 10);
        if (ready == expected + 1) {
            makeCursorMovable(0);
            gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_DONE;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_MAIN_MENU_IDLE);
        }
    }
}

// .text:0x00074518 size:0x4C mapped:0x806B35AC
void mainMenu_startStepWithoutAnim(void) {
    if (cursorLockStateIs(SET_UP_STEP_START)) {
        makeCursorUnmovable(0);
        gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x000744C8 size:0x50 mapped:0x806B355C
void mainMenu_endStepWithoutAnim(void) {
    if (cursorLockStateIs(SET_UP_STEP_PLAYING)) {
        makeCursorMovable(0);
        gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_DONE;
    }
}

// .text:0x00073EFC size:0x5CC
void mainMenu_startCursorMoveAnim(MenuScene *scene) {
    s32 i;
    int current;
    int previous;

    current = menuCursors.mainMenu;
    previous = menuCursors.mainMenuPrev;
    if (cursorLockStateIs(SET_UP_STEP_START)) {
        for (i = 0; i < MAIN_MENU_OPTIONS; i++) {
            if (Static_Stats_Tables.controllerInputs[0].newInput == 0 && Static_Stats_Tables.controllerInputs[0].processedInput != 0) {
                Static_Stats_Tables.mainMenuMoveHeld = 1;
                if (current == i) {
                    CHANNEL_RECORD(scene, i, 3)->flags |= UI_FLAG_VISIBLE;
                    CHANNEL_RECORD(scene, i, 3)->frame = UI_FRAME(14);
                    CHANNEL_RECORD(scene, i, 3)->playMode = UI_PLAY_STOP;
                } else {
                    CHANNEL_RECORD(scene, i, 3)->flags &= ~UI_FLAG_VISIBLE;
                }
                UI_RECORD(scene, US_JP(0x20, 0x24))->frame = UI_FRAME(10);
                UI_RECORD(scene, US_JP(0x21, 0x25))->frame = 0;
                overrideUIPartTexture(scene, US_JP(0x20, 0x24), 1, 0x32, current);
                overrideUIPartTexture(scene, US_JP(0x21, 0x25), 1, 0x32, previous);
                UI_RECORD(scene, US_JP(0x20, 0x24))->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, US_JP(0x21, 0x25))->playMode = UI_PLAY_STOP;
            } else {
                s32 frame;
                s32 mode;

                Static_Stats_Tables.mainMenuMoveHeld = 0;
                frame = mainMenu_getCursorStartFrame(current);
                mode = mainMenu_getCursorPlayMode(current);
                if (current == i) {
                    CHANNEL_RECORD(scene, i, 3)->flags |= UI_FLAG_VISIBLE;
                    CHANNEL_RECORD(scene, i, 3)->frame = UI_FRAME(frame);
                    CHANNEL_RECORD(scene, i, 3)->playMode = mode;
                } else {
                    CHANNEL_RECORD(scene, i, 3)->flags &= ~UI_FLAG_VISIBLE;
                }
                if (mainMenuCursorShown == 0 && current == MAIN_MENU_OPTIONS - 1 && i == mainMenuCursorShown) {
                    CHANNEL_RECORD(scene, i, 3)->flags |= UI_FLAG_VISIBLE;
                    CHANNEL_RECORD(scene, i, 3)->frame = UI_FRAME(8);
                    CHANNEL_RECORD(scene, i, 3)->playMode = UI_PLAY_BACKWARD;
                } else if (mainMenuCursorShown == MAIN_MENU_OPTIONS - 1 && current == 0 && i == mainMenuCursorShown) {
                    CHANNEL_RECORD(scene, i, 3)->flags |= UI_FLAG_VISIBLE;
                    CHANNEL_RECORD(scene, i, 3)->frame = UI_FRAME(45);
                    CHANNEL_RECORD(scene, i, 3)->playMode = UI_PLAY_FORWARD;
                }
                UI_RECORD(scene, US_JP(0x20, 0x24))->frame = 0;
                UI_RECORD(scene, US_JP(0x21, 0x25))->frame = UI_FRAME(10);
                overrideUIPartTexture(scene, US_JP(0x20, 0x24), 1, 0x32, current);
                overrideUIPartTexture(scene, US_JP(0x21, 0x25), 1, 0x32, previous);
                UI_RECORD(scene, US_JP(0x20, 0x24))->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, US_JP(0x21, 0x25))->playMode = UI_PLAY_FORWARD;
            }
        }
        CHANNEL_RECORD(scene, current, US_JP(0x18, 0x1B))->frame = 0;
        CHANNEL_RECORD(scene, current, US_JP(0x18, 0x1B))->playMode = UI_PLAY_FORWARD;
        CHANNEL_RECORD(scene, previous, US_JP(0x18, 0x1B))->frame = 0;
        CHANNEL_RECORD(scene, previous, US_JP(0x18, 0x1B))->playMode = UI_PLAY_STOP;
        if (Static_Stats_Tables.mainMenuMoveHeld == 0) {
            CHANNEL_RECORD(scene, current, US_JP(0x11, 0x13))->frame = 0;
            CHANNEL_RECORD(scene, current, US_JP(0x11, 0x13))->playMode = UI_PLAY_FORWARD;
        } else {
            CHANNEL_RECORD(scene, current, US_JP(0x11, 0x13))->frame = 0;
            CHANNEL_RECORD(scene, current, US_JP(0x11, 0x13))->playMode = UI_PLAY_STOP;
        }
        if (Static_Stats_Tables.mainMenuMoveHeld == 0) {
            makeCursorUnmovable(0);
        }
        gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_PLAYING;
    }
}

// .text:0x00073CBC size:0x240
void mainMenu_endCursorMoveAnim(MenuScene *scene) {
    s32 i;
    s32 ready;
    s32 expected;
    s32 current;
#if VERSION <= VERSION_JP
    s32 other;
#endif

    current = menuCursors.mainMenu;
#if VERSION <= VERSION_JP
    other = menuCursors.promptTimer;
#endif
    if (cursorLockStateIs(SET_UP_STEP_PLAYING)) {
        ready = 0;
        expected = 0;
        if (Static_Stats_Tables.mainMenuMoveHeld == 0) {
            for (i = 0; i < MAIN_MENU_OPTIONS; i++) {
                s32 endFrame = mainMenu_getCursorEndFrame(current);

                if (menuCursors.mainMenu == i) {
                    expected++;
                    ready += isAnimationDone(scene, i + 3, endFrame);
                }
                if (mainMenuCursorShown == 0 && current == MAIN_MENU_OPTIONS - 1 && i == mainMenuCursorShown) {
                    expected++;
                    ready += isAnimationDone(scene, i + 3, 0);
                } else if (mainMenuCursorShown == MAIN_MENU_OPTIONS - 1 && current == 0 && i == mainMenuCursorShown) {
                    expected++;
                    ready += isAnimationDone(scene, i + 3, 54);
                }
            }
            ready += isAnimationDone(scene, current + US_JP(0x11, 0x13), 14);
            expected += 2;
            ready += isAnimationDone(scene, US_JP(0x20, 0x24), 10);
        }
        if (ready == expected) {
            if (Static_Stats_Tables.mainMenuMoveHeld) {
                mainMenuHeldCursor[0] = mainMenuCursorShown;
            }
            mainMenuCursorShown = current;
#if VERSION <= VERSION_JP
            lbl_2_bss_A844_GYQJ01 = other;
#endif
            Static_Stats_Tables.mainMenuHoldEnded = 0;
            if (Static_Stats_Tables.mainMenuMoveHeld == 0) {
                makeCursorMovable(0);
            }
            gameSetUpStep.stepFlags[MAIN_MENU_STEP_ROW][0] = SET_UP_STEP_DONE;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_MAIN_MENU_IDLE);
        }
    }
}

// .text:0x00073BF0 size:0xCC
s32 mainMenu_getCursorStartFrame(s32 cursor) {
    s32 frame;

    if (mainMenuCursorShown == 0 && cursor == US_JP(6, 7)) {
        if (Static_Stats_Tables.mainMenuHoldEnded) {
            frame = DEMO_VALUE(8, 54);
        } else {
            frame = 54;
        }
    } else if (mainMenuCursorShown == US_JP(6, 7) && cursor == 0) {
        if (Static_Stats_Tables.mainMenuHoldEnded) {
            frame = 8;
        } else {
            frame = 0;
        }
    } else if (mainMenuCursorShown <= cursor) {
        if (Static_Stats_Tables.mainMenuHoldEnded) {
            frame = 23;
        } else {
            frame = 15;
        }
    } else if (mainMenuCursorShown > cursor) {
        if (Static_Stats_Tables.mainMenuHoldEnded) {
            frame = 38;
        } else {
            frame = 30;
        }
    }
    return frame;
}

// .text:0x00073B94 size:0x5C
s32 mainMenu_getCursorEndFrame(s32 cursor) {
    if (mainMenuCursorShown == 0 && cursor == US_JP(6, 7)) {
        return 45;
    }
    if (mainMenuCursorShown == US_JP(6, 7) && cursor == 0) {
        return 14;
    }
    if (mainMenuCursorShown <= cursor) {
        return 29;
    }
    if (mainMenuCursorShown > cursor) {
        return 44;
    }
    MISSING_RETURN(44);
}

// .text:0x00073B54 size:0x40
s32 mainMenu_getCursorPlayMode(s32 cursor) {
    if (mainMenuCursorShown == 0 && cursor == US_JP(6, 7)) {
        return UI_PLAY_BACKWARD;
    }
    if (mainMenuCursorShown == US_JP(6, 7) && cursor == 0) {
        return UI_PLAY_FORWARD;
    }
    return UI_PLAY_FORWARD;
}

// .text:0x00073994 size:0x1C0
void captainSelect_setCaptainIcons(MenuScene *scene, s32 channel) {
    E(s32, CHAR_ID) current;
    E(s32, CHAR_ID) previous;
    u8 currentStar;
    u8 previousStar;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        current = mapCaptainCursorPositionToCharID[menuCursors.captain[channel]];
        previous = mapCaptainCursorPositionToCharID[cursorPositions.cursor[channel]];
    } else if (channel != 0) {
        current = previous = *(s8 *)&g_Challenge.opponentCaptainCharID;
    } else {
        current = previous = g_Challenge.captainCharID;
    }
    currentStar = Static_Stats_Tables.characterStats[current / CHAR_STATS_PER_ROW][current % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
    previousStar = Static_Stats_Tables.characterStats[previous / CHAR_STATS_PER_ROW][previous % CHAR_STATS_PER_ROW].stats.CaptainStarHitPitch;
    CHANNEL_RECORD(scene, channel, 0x82)->frame = UI_FRAME(captainStarIconFrames[currentStar]);
    CHANNEL_RECORD(scene, channel, 0x7E)->frame = UI_FRAME(captainStarIconFrames[currentStar]);
    overrideUIPartTexture(scene, channel + 0x89, 1, 3, captainStarIconFrames[currentStar]);
    overrideUIPartTexture(scene, channel + 0x8B, 1, 3, captainStarIconFrames[previousStar]);
}
