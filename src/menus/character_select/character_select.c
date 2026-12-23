#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_menus_character_select
#include "menus/character_select/character_select.h"
#include "main/sound/sound_ids.h"
#include "game/match_setup/match_loading.h"
#include "main/sound/sound_setup.h"
#include "main/challenge/unlocks.h"
#include "game/challenge/star_mission_data.h"
#include "header_rep_data.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "Dolphin/pad.h"
#include "menus/system/yd_step.h"
#include "game/challenge/challenge_state.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "musyx/musyx.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "main/frontend/process_code_update.h"
#include "menus/character_select/css_work.h"
#include "menus/character_select/css_globals.h"
#include "menus/system/menu_work_buffer.h"
#include "main/frontend/game_set_up_step.h"
#include "main/team_management/roster_copy.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/character_select.h"
#include "main/team_management/orderchange.h"
#include "main/sound/menu_music.h"
#include "main/sound/menu_sound.h"
#include "main/system/memory_stack.h"
#include "menus/system/menu_screen.h"
#include "main/file/assets.h"
#include "menus/challenge/challenge_tables.h"
#include "main/file/character_files.h"
#include "main/frontend/process_code.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_management.h"
#include "menus/captain_select/captain_model_load.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/main_menu/main_menu.h"
#include "menus/character_select/team_select_ui.h"
#include "menus/system/menu_utils.h"
#include "menus/system/model_state_reset.h"
#include "static/menu_control.h"
#include "menus/character_select/menu_cursors.h"

const char positionLabelP[] = "P";
const char positionLabelC[] = "C";
const char positionLabel1B[] = "1B";
const char positionLabel2B[] = "2B";
const char positionLabel3B[] = "3B";
const char positionLabelSS[] = "SS";
const char positionLabelLF[] = "LF";
const char positionLabelCF[] = "CF";
const char positionLabelRF[] = "RF";
const char positionLabelUnknown[] = "  ?  ";

// Frames the screen waits after a team confirm, before the 1P CPU difficulty menu opens or the team leaves.
#define CSS_CONFIRM_WAIT_FRAMES 30
// Team 1's lineup indexes differ from team 0's by this much. Only css_getTeamLineupIndex, css_getLastLineupIndex
// and one cursor function (which subtracts it) use it.
#define CSS_TEAM1_INDEX_OFFSET 10
// Variant table: variantPairs[CSS_VARIANT_GROUPS][CSS_VARIANTS_PER_GROUP] (mb_subfunc.h). Entry 0 is the base character.

// menuControlVariables->currentState on the character select screen.
enum {
    CSS_STATE_INIT,
    CSS_STATE_RELOAD,                // css_reload: sets up the cursors and grid, then CONTROL
    CSS_STATE_CONTROL,               // players pick characters
    CSS_STATE_CPU_DIFFICULTY_WAIT,   // exit delay before the CPU difficulty menu
    CSS_STATE_CPU_DIFFICULTY,        // cssSelectCPUDifficulty
    CSS_STATE_LOAD,                  // css_loadScreen
    CSS_STATE_START_MATCH_CONFIRM,   // css_updateStartMatchConfirm
    CSS_STATE_LEAVE_WAIT,            // exit delay after both teams confirmed, then leave
    CSS_STATE_CHANGE_SCREENS,        // cssChangeScreens
};

// cssWork.cpuDifficultyStep
enum {
    CSS_CPU_DIFFICULTY_STEP_OPEN,
    CSS_CPU_DIFFICULTY_STEP_INPUT,
    CSS_CPU_DIFFICULTY_STEP_FINISH,
};

// mbSubfuncWork.randomFillMode: how cssRandomFillRoster fills the roster
enum {
    CSS_RANDOM_FILL_BY_CHEMISTRY,
    CSS_RANDOM_FILL_ANY,
    CSS_RANDOM_FILL_BY_CLASS,
};

// cssWork.challengeMusicStep in css_loadScreen
enum {
    CSS_CHALLENGE_MUSIC_STEP_LOAD,
    CSS_CHALLENGE_MUSIC_STEP_WAIT_LOAD,
};

// cssStartMatchConfirmStep[0]
enum {
    CSS_START_CONFIRM_OPEN,
    CSS_START_CONFIRM_INPUT,
};

/* A short variant row ends in CHAR_ID_NONE. Its flag is the byte before the grid. */
#define GRID_FLAG(id) (((u8 *)&Static_Stats_Tables)[OFFSET_OF(Static_MSSB_Data, charOnCharacterGridSelected) + (id)])


typedef struct {
    u8 _00[8];
    u8 _08[2];
    u8 characterPicked[2]; // per port: a character was just picked
    s8 pickedSlot[2];
    u8 choosingCpuTeam;    // 1P game: player 1 now fills the CPU team
    u8 _0F[2];
    u8 _11;
    E(s16, CHAR_ID) rosterCharID[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
} MenuMatchInfo;

static inline BOOL cssChallengeLocked(void) {
    BOOL locked = FALSE;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && cssWork.challengeRosterLocked != 0) {
        locked = TRUE;
    }
    return locked != FALSE;
}

static inline void cssSkipTakenIcons(s32 *cursor) {
    do {
        *cursor = *cursor + 1;
        if (*cursor == NUM_CHOOSABLE_CHARACTERS) {
            *cursor = 0;
        }
    } while (Static_Stats_Tables.charOnCharacterGridSelected[characterIconsOnCSS[*cursor]] != FALSE ||
             menuCursors.grid[0] == menuCursors.grid[1]);
}

static char debugBatOrder_characterSelect[2][0x20] = { "BAT FIRST", "BAT LAST" };
static char debugFlPc_characterSelect[2][0x20] = { "FL", "PC" };
static char debugHands_characterSelect[4][4] = { "RR", "RL", "LR", "LL" };
static char debugOffOn_characterSelect[2][0x20] = { "OFF", "ON" };
static char debugMenuItems_characterSelect[5][0x20] = {
    "SELECT DEBUG MENU", "HIDE CHARA SET", "STAR PLAYER SET", "KOOPA STA FLAG SET", "CHALLE LEVEL FREE SET",
};
static char debugPortLabels_characterSelect[8][0x20] = {
    "1P >", "COM1>", "2P >", "COM2>", "3P >", "COM3>", "4P >", "COM4>",
};
static u32 debugColors_characterSelect[8] = { 0xFF0F, 0x880F, 0x0FFF, 0x088F, 0xF0FF, 0x808F, 0xF00F, 0x800F };
static E(s16, CHAR_ID) captainCharIDs_characterSelect[] = {
    CHAR_ID_MARIO, CHAR_ID_PEACH, CHAR_ID_WARIO, CHAR_ID_YOSHI, CHAR_ID_DK, CHAR_ID_BOWSER,
    CHAR_ID_LUIGI, CHAR_ID_DAISY, CHAR_ID_WALUIGI, CHAR_ID_BIRDO, CHAR_ID_DIDDY, CHAR_ID_BOWSERJR,
};
CHECK_ROWS(captainCharIDs_characterSelect, NUM_CAPTAINS);
static u8 captainIconMaps_characterSelect[2][13] = {
    { 0, 2, 6, 8, 4, 10, 1, 3, 7, 5, 9, 11 },
    { 0, 6, 2, 8, 4, 10, 5, 11, 3, 9, 1, 7 },
};
static char debugPlayTypes_characterSelect[8][0x20] = {
    "BATTING", "DEFENCE", "RUN", "FALL", "BATTING_2", "DEFENCE_2", "RUN_2", "FALL_2",
};
static char debugInningCounts_characterSelect[5][0x20] = {
    "ONE   INNING", "THREE INNING", "FIVE  INNING", "SEVEN INNING", "NINE  INNING",
};
static char debugSettingOffOn_characterSelect[2][0x20] = { "OFF", "ON" };
static char debugManualAuto_characterSelect[2][0x20] = { "MANUAL", "AUTO" };
static char debugNoYes_characterSelect[2][0x20] = { "NO", "YES" };
static char debugNormalEasy_characterSelect[2][0x20] = { "NORMAL", "EASY" };
static char debugFirstLast_characterSelect[2][8] = { "FIRST", "LAST" };
static char debugDifficulties_characterSelect[4][0x20] = {
    "EASY      MODE", "NORMAL    MODE", "HARD      MODE", "VERY HARD MODE",
};
static MatchFileDescriptor MenuCommonTexFiles_text0323C[1] = {
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
};
static MatchFileDescriptor HelpAndOptionsTextFiles_characterSelect[2] = {
    { ASSET_TEX_HELP_TEXT_PAGES },
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
};
static MatchFileDescriptor TeamLogoFiles_characterSelect[13] = {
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
static MatchFileDescriptor TeamSetupBackgroundTexFiles_characterSelect[1] = {
    { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP },
};
#endif
static u8 lbl_2_data_E14[40] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6, 0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8, 7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};
static const char *fieldingPositionLabels[10] = {
    positionLabelP, positionLabelC, positionLabel1B, positionLabel2B, positionLabel3B,
    positionLabelSS, positionLabelLF, positionLabelCF, positionLabelRF, positionLabelUnknown,
};
E(s16, CHAR_ID) demoRostersWarioDK[TEAMS_PER_GAME][PLAYERS_PER_TEAM] = {
    {
        CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_WALUIGI, CHAR_ID_BOO, CHAR_ID_WARIO,
        CHAR_ID_BOWSER, CHAR_ID_BOWSERJR, CHAR_ID_KINGBOO, CHAR_ID_GOOMBA, CHAR_ID_SHYGUY_RED,
    },
    {
        CHAR_ID_DIDDY, CHAR_ID_YOSHI, CHAR_ID_PARATROOPA_RED, CHAR_ID_DK,
        CHAR_ID_TOAD_RED, CHAR_ID_KOOPA_GREEN, CHAR_ID_BABYMARIO, CHAR_ID_TOADSWORTH, CHAR_ID_PARAGOOMBA,
    },
};
E(s16, CHAR_ID) demoRostersMarioWario[TEAMS_PER_GAME * PLAYERS_PER_TEAM] = {
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_PEACH, CHAR_ID_DAISY,
    CHAR_ID_YOSHI, CHAR_ID_TOAD_RED, CHAR_ID_KOOPA_GREEN, CHAR_ID_PIANTA_BLUE, CHAR_ID_NOKI_BLUE,
    CHAR_ID_WARIO, CHAR_ID_WALUIGI, CHAR_ID_DK, CHAR_ID_DIDDY,
    CHAR_ID_BIRDO, CHAR_ID_GOOMBA, CHAR_ID_PARATROOPA_RED, CHAR_ID_SHYGUY_RED, CHAR_ID_BOO,
};

static u8 lbl_2_bss_408[0x350];
static E(s16, CHAR_ID) cssRosterCharIDs[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
static s8 cssPresetUsable[4];
#if VERSION >= VERSION_JP // the demos have no saved handedness
static u8 cssHandedness[0x38];
#endif
static u8 cssStartMatchConfirmStep[0x8];

// .text:0x000110B0 size:0x244 mapped:0x80650144
void teamSelectScreenMain(void) {
    switch (menuControlVariables->currentState) {
    case CSS_STATE_INIT:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE || menuControlVariables->previousScreen != MENU_SCREEN_CAPTAIN_SELECT) {
            menuControlVariables->currentState = CSS_STATE_LOAD;
        } else {
            g_TeamManagement.challengeLoadingNormalMatchInd = 0;
            menuControlVariables->currentState = CSS_STATE_RELOAD;
        }
        break;
    case CSS_STATE_RELOAD:
        css_reload();
        break;
    case CSS_STATE_CONTROL:
        if ((g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE ? sceneTransition.done : 1) != 0) {
            characterSelectScreenControlable();
        }
        break;
    case CSS_STATE_CPU_DIFFICULTY_WAIT:
        if (*(s8 *)&cssWork.exitDelayTimer < 0 && gameSetUpStep.currentCharacterSelectProcess[0] == 0 &&
            gameSetUpStep.currentCharacterSelectProcess[1] == 0) {
            css_startOverlayTask();
            cssWork.cpuDifficultyStep = CSS_CPU_DIFFICULTY_STEP_OPEN;
            menuControlVariables->currentState = CSS_STATE_CPU_DIFFICULTY;
        } else {
            cssWork.exitDelayTimer--;
        }
        break;
    case CSS_STATE_CPU_DIFFICULTY:
        cssSelectCPUDifficulty();
        break;
    case CSS_STATE_LOAD:
        css_loadScreen();
        break;
    case CSS_STATE_START_MATCH_CONFIRM:
        css_updateStartMatchConfirm();
        break;
    case CSS_STATE_LEAVE_WAIT:
        if (*(s8 *)&cssWork.exitDelayTimer < 0) {
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LEAVE);
            updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LEAVE);
            cssWork.bothTeamsConfirmed = 0;
            cssWork.returnToCaptainSelect = FALSE;
            captainLoadFlags.leaving = 1;
            menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
        } else {
            cssWork.exitDelayTimer--;
        }
        break;
    case CSS_STATE_CHANGE_SCREENS:
        cssChangeScreens();
        break;
    }
}

// .text:0x000104FC size:0xBB4 mapped:0x8064F590
void characterSelectControls(u16 port) {
    u16 input[3]; // held, pressed, repeated
    s8 filled = 0;
    s32 team = gameSetUpStep.portCaptainSlot[port];
    s8 slot;
    s32 i;
    s32 cursor;
    s32 group;
    s32 variant;
    E(s8, CHAR_ID) id;

#if VERSION < VERSION_JP // with two players the demos wait until the cursor may move
    if (gameSetUpStep.preventCursorMovement[team] != 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
        input[0] = input[1] = input[2] = 0;
    } else if (gameSetUpStep.currentCharacterSelectProcess[team] != 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
#else
    if (gameSetUpStep.currentCharacterSelectProcess[team] != 0) {
#endif
        input[0] = input[1] = input[2] = 0;
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME && capSelectState.teamConfirmed[team] != 0) {
        input[0] = Static_Stats_Tables.controllerInputs[port].currentHeldInput & PAD_BUTTON_B;
        input[1] = Static_Stats_Tables.controllerInputs[port].newInput & PAD_BUTTON_B;
        input[2] = Static_Stats_Tables.controllerInputs[port].processedInput & PAD_BUTTON_B;
    } else if (cssWork.rosterClearPending[team] != 0) {
        input[0] = input[1] = input[2] = 0;
    } else {
        input[0] = Static_Stats_Tables.controllerInputs[port].currentHeldInput;
        input[1] = Static_Stats_Tables.controllerInputs[port].newInput;
        input[2] = Static_Stats_Tables.controllerInputs[port].processedInput;
    }
    if (input[1] & PAD_BUTTON_START) {
        return;
    }
    if (input[1] & PAD_TRIGGER_L) {
        if (closeZMenu(team)) {
            return;
        }
        if (cssWork.onCharacterGrid[team] != 0) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                return;
            }
            if (Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[team]] != 0) {
                return;
            }
            menuCursors.grid[team] =
                charGrid_moveCursor(Static_Stats_Tables.portsActiveInMatch[Static_Stats_Tables.playerNumberByPort[team]] == 0 ? Static_Stats_Tables.playerNumberByPort[team]
                                                                                : Static_Stats_Tables.playerNumberByPort[0] == 0,
                            input[0], input[1], input[2], 0);
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            return;
        }
        cursor = cssWork.lineupCursor[team];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.signedPositionSwapMapping[team][i] == cursor) {
                slot = i;
                break;
            }
        }
        id = cursorPositions.roster.rosterCharID[team][slot];
        if (id == CHAR_ID_NONE || id == NUM_CHOOSABLE_CHARACTERS) {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
            return;
        }
        if (cssWork.lineupCursor[team] != CSS_LINEUP_CURSOR_DONE && cssWork.lineupCursor[team] != CSS_LINEUP_CURSOR_RANDOM) {
            cssWork.variantChanged[team] = FALSE;
            for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
                for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                    if (id == variantPairs[group][variant]) {
                        cssWork.variantChanged[team] = TRUE;
                        goto found;
                    }
                }
            }
        found: // goto: leaves both loops; a flag tested after each row does not match
#if VERSION >= VERSION_JP
            if (cssWork.variantChanged[team] == 0) {
                return;
            }
            css_cycleSlotVariant(group, variant, team, slot);
            css_takeSlotCharacter(slot, team);
#else // the demos play the sound for characters without variants too
            if (cssWork.variantChanged[team] != 0) {
                css_cycleSlotVariant(group, variant, team, slot);
                css_takeSlotCharacter(slot, team);
            }
#endif
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        }
    } else if (input[1] & PAD_BUTTON_Y) {
        if (closeZMenu(team)) {
            return;
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.rosterCharID[team][i] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[team][i] != NUM_CHOOSABLE_CHARACTERS) {
                filled++;
            }
        }
        if (filled == 1) {
            return;
        }
#if VERSION >= VERSION_JP
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            return;
        }
#else // the demos play the cancel sound, in Challenge mode too
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE)
#endif
        {
            for (i = 1; i < PLAYERS_PER_TEAM; i++) {
                if (cursorPositions.roster.rosterCharID[team][i] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[team][i] != NUM_CHOOSABLE_CHARACTERS) {
                    Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[team][i]] = FALSE;
                    charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[team], cursorPositions.roster.rosterCharID[team][i], FALSE);
                    setVariantsSelected(team, cursorPositions.roster.rosterCharID[team][i], FALSE);
                    cursorPositions.roster.rosterCharID[team][i] = CHAR_ID_NONE;
                    cursorPositions.roster.rosterSpotFilledInd[team][i] = FALSE;
                    cursorPositions.roster.chemWCaptain[team][i] = 0;
                }
            }
            cssWork.rosterComplete[team] = FALSE;
            cssWork.onCharacterGrid[team] = FALSE;
            cssWork.variantChanged[team] = FALSE;
            cssWork.lineupCursorPrev[team] = cssWork.lineupCursor[team];
            cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_RANDOM;
            cssWork._3D[team] = 0;
            cssWork.rosterClearPending[team] = TRUE;
        }
#if VERSION < VERSION_JP // the demos play the cancel sound
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
#endif
    } else if (input[1] & PAD_TRIGGER_Z) {
        if (closeZMenu(team)) {
            return;
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.signedPositionSwapMapping[team][i] == cssWork.lineupCursor[team]) {
                slot = i;
                break;
            }
        }
        if (cssWork.lineupCursor[team] != CSS_LINEUP_CURSOR_RANDOM && cssWork.lineupCursor[team] != CSS_LINEUP_CURSOR_DONE && cursorPositions.roster.rosterCharID[team][slot] != CHAR_ID_NONE &&
            cursorPositions.roster.rosterCharID[team][slot] != NUM_CHOOSABLE_CHARACTERS && cssWork.onCharacterGrid[team] == 0) {
            cssWork.zMenuOpen[team] = TRUE;
            cssWork.zMenuActive[team] = TRUE;
            cssWork.zMenuPage[team] = Z_MENU_PAGE_MAIN;
            sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
        } else if (cssWork.onCharacterGrid[team] != 0 && Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[team]] == 0 &&
                   menuCursors.grid[team] != -1) {
            cssWork.zMenuOpen[team] = TRUE;
            cssWork.zMenuActive[team] = TRUE;
            cssWork.zMenuPage[team] = Z_MENU_PAGE_MAIN;
            sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
        }
    } else if (input[1] & PAD_TRIGGER_R) {
        if (closeZMenu(team)) {
            return;
        }
        if (cssWork.lineupEditMode[team] != 0) {
            return;
        }
        cssWork.lineupEditMode[team] = TRUE;
        cssWork.swapSourceSlot[team] = FIELDING_POSITION_NONE;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        if (cssWork.onCharacterGrid[team] != 0) {
            cssWork.onCharacterGrid[team] = FALSE;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_TOGGLE_GRID);
        } else if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_RANDOM) {
            cssWork.enterLineupEditAfterMove[team] = TRUE;
            cssWork.lineupCursorPrev[team] = cssWork.lineupCursor[team];
            cssWork.lineupCursor[team] = FIELDING_POSITION_CATCHER;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
        } else {
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_ENTER);
        }
    } else {
        characterSelectABDirectionInputs(team, input[0], input[1], input[2]);
    }
}

// .text:0x000102C8 size:0x234 mapped:0x8064F35C
void cssRandomFillRoster(u8 port) {
    s32 i;
    s32 empty = 0;
    s32 team = port;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[team][i] == CHAR_ID_NONE || cursorPositions.roster.rosterCharID[team][i] == NUM_CHOOSABLE_CHARACTERS) {
            empty++;
        }
    }
    if (cssWork.onCharacterGrid[(u32)port ^ 1] != 0 && Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[(u32)port ^ 1]] == 0) {
        Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[(u32)port ^ 1]] = TRUE;
        cssWork.reservedOtherGridChar[team] = TRUE;
    }
    if (empty != 0) {
        do {
            mbSubfuncWork.randomFillMode = randRangeInclusive(0, 2);
        } while (mbSubfuncWork.prevRandomFillMode == mbSubfuncWork.randomFillMode);
        cssSortCaptainChemistryOrder(port);
        switch (mbSubfuncWork.randomFillMode) {
        case CSS_RANDOM_FILL_BY_CHEMISTRY:
            css_randomFillByChemistry(port);
            break;
        case CSS_RANDOM_FILL_ANY:
            css_randomFillAny(port);
            break;
        case CSS_RANDOM_FILL_BY_CLASS:
            css_randomFillByClass(port);
            break;
        }
        teamLogoDetermination(port);
        assignFieldingPositions(port);
        updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_RANDOM_FILL);
        cssWork.rosterComplete[team] = TRUE;
        mbSubfuncWork.prevRandomFillMode = mbSubfuncWork.randomFillMode;
    } else {
        cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
        updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_READY);
    }
    if (cssWork.reservedOtherGridChar[team] != 0) {
        cssWork.reservedOtherGridChar[team] = FALSE;
        Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[(u32)port ^ 1]] = FALSE;
    }
}

// .text:0x0000FCB4 size:0x614 mapped:0x8064ED48
void css_randomFillByChemistry(u8 port) {
    E(s8, CHAR_ID) pool[NUM_CHOOSABLE_CHARACTERS];
    s32 i;
    s32 j;
    s32 group;
    s32 poolSlot;
    s32 variant;
    s8 poolIndex;
    E(s8, CHAR_ID) id;
    s8 swapped;
    s8 range;
    s16 variantID;
    s32 empty = 0;
    s32 captain = Static_Stats_Tables.captainSelectedID[port];

    memset(pool, CHAR_ID_NONE, sizeof(pool));
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
            for (j = 1; j < CSS_VARIANTS_PER_GROUP; j++) {
                if (Static_Stats_Tables.captainChemistryOrder[port][i] == variantPairs[group][j]) {
                    Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainChemistryOrder[port][i]] = TRUE;
                }
            }
        }
        if (Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainChemistryOrder[port][i]] == 0) {
            pool[i] = Static_Stats_Tables.captainChemistryOrder[port][i];
        }
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        for (j = i; j < NUM_CHOOSABLE_CHARACTERS; j++) {
            if (pool[i] == CHAR_ID_NONE && pool[j] != CHAR_ID_NONE) {
                swapped = pool[i];
                pool[i] = pool[j];
                pool[j] = swapped;
            }
        }
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[port][i] == CHAR_ID_NONE || cursorPositions.roster.rosterCharID[port][i] == NUM_CHOOSABLE_CHARACTERS) {
            empty++;
        }
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[port][i] == CHAR_ID_NONE || cursorPositions.roster.rosterCharID[port][i] == NUM_CHOOSABLE_CHARACTERS) {
            range = 20 - (PLAYERS_PER_TEAM - empty);
            do {
                do {
                    poolIndex = randomRange(0, range);
                    id = pool[poolIndex];
                } while (id == CHAR_ID_NONE);
            } while (Static_Stats_Tables.charOnCharacterGridSelected[id] == 1);
            pool[poolIndex] = CHAR_ID_NONE;
            Static_Stats_Tables.charOnCharacterGridSelected[id] = TRUE;
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                // BUG: both branches pass player 1, whichever port player 1 uses.
                if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                    charGrid_setSlotTeam(1, id, TRUE);
                } else {
                    charGrid_setSlotTeam(1, id, TRUE);
                }
            } else {
                charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[port], id, TRUE);
            }
            setVariantsSelected(port, id, TRUE);
            for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
                for (j = 0; j < CSS_VARIANTS_PER_GROUP; j++) {
                    if (id == variantPairs[group][j]) {
                        id = variantPairs[group][0];
                        for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                            variantID = variantPairs[group][variant];
                            if (variantID != CHAR_ID_NONE) {
                                for (poolSlot = 0; poolSlot < NUM_CHOOSABLE_CHARACTERS; poolSlot++) {
                                    if (pool[poolSlot] == variantID) {
                                        pool[poolSlot] = CHAR_ID_NONE;
                                    }
                                }
                            }
                        }
                        goto found;
                    }
                }
            }
        found: // goto: leaves both loops; a flag tested after each row does not match
            cursorPositions.roster.rosterCharID[port][i] = id;
            empty--;
            cursorPositions.roster.chemWCaptain[port][i] =
                Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
        }
    }
    for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
        for (j = 0; j < CSS_VARIANTS_PER_GROUP; j++) {
            GRID_FLAG(variantPairs[group][j]) = FALSE;
        }
    }
#if VERSION >= VERSION_JP // the demos mark only the variants of this team, below
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        setVariantsSelected(port ^ 1, cursorPositions.roster.rosterCharID[port ^ 1][i], TRUE);
        setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][i], TRUE);
    }
#endif
    if (g_d_GameSettings.characterUnlocked[5] == 0) {
        Static_Stats_Tables.charOnCharacterGridSelected[CHAR_ID_BRO_BOOMERANG] = TRUE;
        Static_Stats_Tables.charOnCharacterGridSelected[CHAR_ID_BRO_FIRE] = TRUE;
        Static_Stats_Tables.charOnCharacterGridSelected[CHAR_ID_BRO_HAMMER] = TRUE;
    }
#if VERSION < VERSION_JP // the demos lock characters again and mark only this team's
    css_markLockedCharacters();
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
            if (cursorPositions.roster.rosterCharID[port][i] == variantPairs[group][0]) {
                for (j = 0; j < CSS_VARIANTS_PER_GROUP; j++) {
                    Static_Stats_Tables.charOnCharacterGridSelected[variantPairs[group][j]] = TRUE;
                }
            }
        }
    }
#endif
}

// .text:0x0000FAA0 size:0x214 mapped:0x8064EB34
void css_randomFillAny(u8 port) {
    s32 i;
    s32 group;
    s32 variant;
    E(s16, CHAR_ID) id;
    s32 captain = Static_Stats_Tables.captainSelectedID[port];

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[port][i] == CHAR_ID_NONE || cursorPositions.roster.rosterCharID[port][i] == NUM_CHOOSABLE_CHARACTERS) {
            do {
                id = randRangeInclusive(CHAR_ID_MIN, CHAR_ID_MAX);
            } while (Static_Stats_Tables.charOnCharacterGridSelected[id] != 0);
            setVariantsSelected(port, id, TRUE);
            for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
                for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                    if (id == variantPairs[group][variant]) {
                        GRID_FLAG(variantPairs[group][1]) = TRUE;
                        GRID_FLAG(variantPairs[group][2]) = TRUE;
                        GRID_FLAG(variantPairs[group][3]) = TRUE;
                        GRID_FLAG(variantPairs[group][4]) = TRUE;
                        id = variantPairs[group][0];
                        goto found;
                    }
                }
            }
        found: // goto: leaves both loops; an inline search does not match
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                // BUG: both branches pass player 1, whichever port player 1 uses.
                if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                    charGrid_setSlotTeam(1, id, TRUE);
                } else {
                    charGrid_setSlotTeam(1, id, TRUE);
                }
            } else {
                charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[port], id, TRUE);
            }
            cursorPositions.roster.rosterCharID[port][i] = id;
            Static_Stats_Tables.charOnCharacterGridSelected[id] = TRUE;
            cursorPositions.roster.chemWCaptain[port][i] =
                Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
        }
    }
}

// .text:0x0000F200 size:0x8A0 mapped:0x8064E294
void css_randomFillByClass(u8 port) {
    E(s8, CHAR_ID) pool[8];
    E(s8, CHARACTER_CLASS) classes[PLAYERS_PER_TEAM];
    s32 i;
    s32 gridIndex;
    s32 group;
    s32 j;
    E(s16, CHAR_ID) id;
    s32 charID;
    s8 poolLast;
    u8 powerCount = 0;
    u8 speedCount = 0;
    u8 techniqueCount = 0;
    u8 balancedCount = 0;
    E(u8, BOOL) powerFull = FALSE;
    E(u8, BOOL) speedFull = FALSE;
    E(u8, BOOL) techniqueFull = FALSE;
    E(u8, BOOL) balancedFull = FALSE;
    s32 captain = Static_Stats_Tables.captainSelectedID[port];

    memset(classes, -1, sizeof(classes));
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        charID = cursorPositions.roster.rosterCharID[port][i];
        if (charID != -1 && charID != NUM_CHOOSABLE_CHARACTERS) {
            classes[i] = Static_Stats_Tables.characterStats[charID / CHAR_STATS_PER_ROW][charID % CHAR_STATS_PER_ROW].stats.CharacterClass;
            switch (classes[i]) {
            case CHARACTER_CLASS_BALANCED:
                balancedCount++;
                if (balancedCount >= 2) {
                    balancedFull = TRUE;
                }
                break;
            case CHARACTER_CLASS_POWER:
                powerCount++;
                if (powerCount >= 2) {
                    powerFull = TRUE;
                }
                break;
            case CHARACTER_CLASS_SPEED:
                speedCount++;
                if (speedCount >= 2) {
                    speedFull = TRUE;
                }
                break;
            case CHARACTER_CLASS_TECHNIQUE:
                techniqueCount++;
                if (techniqueCount >= 2) {
                    techniqueFull = TRUE;
                }
                break;
            }
        }
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[port][i] == CHAR_ID_NONE || cursorPositions.roster.rosterCharID[port][i] == NUM_CHOOSABLE_CHARACTERS) {
            memset(pool, CHAR_ID_NONE, sizeof(pool));
            poolLast = -1;
            if (!balancedFull) {
                for (gridIndex = 0; gridIndex < NUM_BASE_CHARACTERS; gridIndex++) {
                    id = mainCharArray[gridIndex];
                    if (Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].stats.CharacterClass == CHARACTER_CLASS_BALANCED && Static_Stats_Tables.charOnCharacterGridSelected[id] == 0) {
                        poolLast++;
                        pool[poolLast] = id;
                    }
                }
                if (pool[0] == CHAR_ID_NONE) {
                    goto random;
                }
                id = pool[randRangeInclusive(0, poolLast)];
                balancedCount++;
                if (balancedCount >= 2) {
                    balancedFull = TRUE;
                }
                goto found;
            } else if (!powerFull) {
                for (j = 0; j < NUM_BASE_CHARACTERS; j++) {
                    id = mainCharArray[j];
                    if (Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].stats.CharacterClass == CHARACTER_CLASS_POWER && Static_Stats_Tables.charOnCharacterGridSelected[id] == 0) {
                        poolLast++;
                        pool[poolLast] = id;
                    }
                }
                if (pool[0] == CHAR_ID_NONE) {
                    goto random;
                }
                id = pool[randRangeInclusive(0, poolLast)];
                powerCount++;
                if (powerCount >= 2) {
                    powerFull = TRUE;
                }
                goto found;
            } else if (!speedFull) {
                for (j = 0; j < NUM_BASE_CHARACTERS; j++) {
                    id = mainCharArray[j];
                    if (Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].stats.CharacterClass == CHARACTER_CLASS_SPEED && Static_Stats_Tables.charOnCharacterGridSelected[id] == 0) {
                        poolLast++;
                        pool[poolLast] = id;
                    }
                }
                if (pool[0] == CHAR_ID_NONE) {
                    goto random;
                }
                id = pool[randRangeInclusive(0, poolLast)];
                speedCount++;
                if (speedCount >= 2) {
                    speedFull = TRUE;
                }
                goto found;
            } else if (!techniqueFull) {
                for (j = 0; j < NUM_BASE_CHARACTERS; j++) {
                    id = mainCharArray[j];
                    if (Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].stats.CharacterClass == CHARACTER_CLASS_TECHNIQUE && Static_Stats_Tables.charOnCharacterGridSelected[id] == 0) {
                        poolLast++;
                        pool[poolLast] = id;
                    }
                }
                if (pool[0] == CHAR_ID_NONE) {
                    goto random;
                }
                id = pool[randRangeInclusive(0, poolLast)];
                techniqueCount++;
                if (techniqueCount >= 2) {
                    techniqueFull = TRUE;
                }
                goto found;
            }
        random: // goto: marking "no candidate" in id does not match
            do {
                id = randRangeInclusive(CHAR_ID_MIN, CHAR_ID_MAX);
            } while (Static_Stats_Tables.charOnCharacterGridSelected[id] != 0);
        found: // goto: skips the random pick
            setVariantsSelected(port, id, TRUE);
            for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
                for (j = 0; j < CSS_VARIANTS_PER_GROUP; j++) {
                    if (id == variantPairs[group][j]) {
                        GRID_FLAG(variantPairs[group][1]) = TRUE;
                        GRID_FLAG(variantPairs[group][2]) = TRUE;
                        GRID_FLAG(variantPairs[group][3]) = TRUE;
                        GRID_FLAG(variantPairs[group][4]) = TRUE;
                        id = variantPairs[group][0];
                        goto done;
                    }
                }
            }
        done: // goto: leaves both loops; an inline search does not match
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                // BUG: both branches pass player 1, whichever port player 1 uses.
                if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                    charGrid_setSlotTeam(1, id, TRUE);
                } else {
                    charGrid_setSlotTeam(1, id, TRUE);
                }
            } else {
                charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[port], id, TRUE);
            }
            cursorPositions.roster.rosterCharID[port][i] = id;
            Static_Stats_Tables.charOnCharacterGridSelected[id] = TRUE;
            cursorPositions.roster.chemWCaptain[port][i] =
                Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
        }
    }
}

// .text:0x0000ED94 size:0x46C mapped:0x8064DE28
s32 characterSelectABDirectionInputs(u8 port, u16 held, u16 trg, u16 rep) {
    s8 player;
    int cursorTeam;

    if (cssWork.onCharacterGrid[port] == 0) {
        if ((held & PAD_BUTTON_UP) || (held & PAD_BUTTON_DOWN) || (held & PAD_BUTTON_LEFT) || (held & PAD_BUTTON_RIGHT)) {
            if (cssWork.zMenuOpen[port] != 0) {
                if (cssWork.zMenuPage[port] == Z_MENU_PAGE_MAIN && (held & PAD_BUTTON_RIGHT)) {
                    cssWork.zMenuPage[port] = Z_MENU_PAGE_STAR_MOVES;
                    cssWork.zMenuPageDrawn[port] = FALSE;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                } else if (cssWork.zMenuPage[port] == Z_MENU_PAGE_STAR_MOVES && (held & PAD_BUTTON_LEFT)) {
                    cssWork.zMenuPage[port] = Z_MENU_PAGE_MAIN;
                    cssWork.zMenuPageDrawn[port] = FALSE;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                }
                rep = 0;
                trg = 0;
                held = 0;
            }
            if (cssWork.lineupEditMode[port] != 0) {
                rep = 0;
                trg = 0;
                held = 0;
            }
            css_moveLineupCursor(port, held, trg, rep);
            return 1;
        }
    } else if (cssWork.lineupEditMode[port] != 0) {
        cssWork.onCharacterGrid[port] = FALSE;
        updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_TOGGLE_GRID);
        return 1;
    } else if (cssWork.lineupCursor[port] != CSS_LINEUP_CURSOR_DONE) {
        cursorTeam = port;
        cssWork.gridCursorPrev[port] = menuCursors.grid[cursorTeam];
        if (cssWork.zMenuOpen[port] != 0) {
            if (cssWork.zMenuPage[port] == Z_MENU_PAGE_MAIN && (held & PAD_BUTTON_RIGHT)) {
                cssWork.zMenuPage[port] = Z_MENU_PAGE_STAR_MOVES;
                cssWork.zMenuPageDrawn[port] = FALSE;
#if VERSION >= VERSION_JP // the demos play no sound here
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
#endif
            } else if (cssWork.zMenuPage[port] == Z_MENU_PAGE_STAR_MOVES && (held & PAD_BUTTON_LEFT)) {
                cssWork.zMenuPage[port] = Z_MENU_PAGE_MAIN;
                cssWork.zMenuPageDrawn[port] = FALSE;
#if VERSION >= VERSION_JP // the demos play no sound here
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
#endif
            }
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                player = Static_Stats_Tables.playerNumberByPort[0] == 0;
                charSelectStruct.markerVariant[player] = 1;
                menuCursors.grid[cursorTeam] = charGrid_moveCursor(player, 0, 0, 0, 0);
            } else {
                menuCursors.grid[cursorTeam] = charGrid_moveCursor(Static_Stats_Tables.portsActiveInMatch[Static_Stats_Tables.playerNumberByPort[port]] == 0 ? Static_Stats_Tables.playerNumberByPort[port] : Static_Stats_Tables.playerNumberByPort[0] == 0, 0, 0, 0, 0);
            }
        } else {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                player = Static_Stats_Tables.playerNumberByPort[0] == 0;
                charSelectStruct.markerVariant[player] = 1;
                menuCursors.grid[cursorTeam] = charGrid_moveCursor(player, held, trg, rep, 0);
            } else {
                menuCursors.grid[cursorTeam] = charGrid_moveCursor(Static_Stats_Tables.portsActiveInMatch[Static_Stats_Tables.playerNumberByPort[port]] == 0 ? Static_Stats_Tables.playerNumberByPort[port] : Static_Stats_Tables.playerNumberByPort[0] == 0, held, trg, rep, 0);
            }
        }
    }
    if (trg & PAD_BUTTON_A) {
        if (closeZMenu(port)) {
            return 1;
        }
        characterSelectAPress(port);
        return 1;
    }
    if (trg & PAD_BUTTON_B) {
        if (closeZMenu(port)) {
            return 1;
        }
        characterSelectBPress(port);
        return 1;
    }
    return 0;
}

// .text:0x0000EC54 size:0x140 mapped:0x8064DCE8
void css_returnToCaptainSelect(s32 port) {
    s32 team;
    s32 i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return;
    }
    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
        capSelectState.teamConfirmed[1] = FALSE;
        capSelectState.teamConfirmed[0] = FALSE;
    } else {
        capSelectState.teamConfirmed[port] = FALSE;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            cursorPositions.roster.chemWCaptain[team][i] = 0;
        }
        if (cssWork.zMenuOpen[team] != 0) {
            cssWork.zMenuOpen[team] = FALSE;
        }
    }
    css_setLeavingScreen();
    cssWork.returnToCaptainSelect = TRUE;
    captainLoadFlags.leaving = 1;
    menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
}

// .text:0x0000EC34 size:0x20 mapped:0x8064DCC8
void css_setLeavingScreen(void) {
    if (cssWork.leavingScreen == 0) {
        cssWork.leavingScreen = 1;
    }
}

// .text:0x0000EAE0 size:0x154 mapped:0x8064DB74
void css_moveGridCursorsOffTaken(void) {
    s32 i;
    s32 port;
    s32 count = (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) + 1;

    for (i = 0; i < count; i++) {
        if (((MenuMatchInfo *)&g_MatchInfo)->_08[i] == 0) {
            continue;
        }

        if (Static_Stats_Tables.charOnCharacterGridSelected[characterIconsOnCSS[menuCursors.grid[i]]] != FALSE) {
            cssSkipTakenIcons(&((s32 *)&menuCursors)[US_JP(8, 9) + i]); // grid[i]; the member form does not match
        }

        // BUG: the second test compares a cursor with itself, so this loop never exits.
        do {
            port = Static_Stats_Tables.portsActiveInMatch[Static_Stats_Tables.playerNumberByPort[i]] == 0 ?
                       Static_Stats_Tables.playerNumberByPort[i] : Static_Stats_Tables.playerNumberByPort[0] == 0;
            moveCursorVertical((int*)(&((s32 *)&menuCursors)[US_JP(8, 9) + i]), port, NUM_CHOOSABLE_CHARACTERS);
        } while (Static_Stats_Tables.charOnCharacterGridSelected[characterIconsOnCSS[menuCursors.grid[i]]] != FALSE ||
                 menuCursors.grid[0] == menuCursors.grid[0]);
    }
}

// .text:0x0000DFAC size:0xB34 mapped:0x8064D040
void characterSelectAPress(int port) {
    s32 captain;
    s32 i;
    s32 row;
    s32 variant;
    s32 charID;
    s32 id;
    s8 cursor;
    char slot = 0;
    s8 group = -1;
    s8 filled = 0;
    s8 freeCount = 0;
    BOOL locked;

    cursor = cssWork.lineupCursor[port];
    captain = css_getCaptainID(port);
    if (gameSetUpStep.currentCharacterSelectProcess[0] == CHAR_SELECT_PROCESS_CSS_EXIT) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursor == cursorPositions.roster.signedPositionSwapMapping[port][i]) {
            slot = i;
            break;
        }
    }
    if (cssWork.onCharacterGrid[port] == 0) {
        if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
            css_confirmTeam(port);
            cursorSndFx(0x100);
        } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
            locked = FALSE;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && cssWork.challengeRosterLocked != 0) {
                locked = TRUE;
            }
            if (locked) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                return;
            }
            css_randomFillOrClearRoster(port);
            cursorSndFx(0x100);
        } else if (cursorPositions.roster.rosterCharID[port][slot] == Static_Stats_Tables.captainSelectedID[port]) {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        } else {
            locked = FALSE;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && cssWork.challengeRosterLocked != 0) {
                locked = TRUE;
            }
            if (locked) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                return;
            }
            cssWork.onCharacterGrid[port] = TRUE;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_TOGGLE_GRID);
            cursorSndFx(0x100);
        }
        return;
    }
    if (Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[port]] != 0 || menuCursors.grid[port] == -1) {
        sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        return;
    }
    locked = FALSE;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && cssWork.challengeRosterLocked != 0) {
        locked = TRUE;
    }
    if (locked) {
        return;
    }
    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME && menuCursors.grid[port] != -1 &&
        menuCursors.grid[port] == menuCursors.grid[port ^ 1] && cssWork.onCharacterGrid[port ^ 1] != 0) {
        sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        return;
    }
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        if (cursorPositions.roster.rosterCharID[port][slot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[port][slot] != NUM_CHOOSABLE_CHARACTERS) {
            charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][slot]] = FALSE;
            setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
        }
    } else {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.rosterCharID[port][i] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[port][i] != NUM_CHOOSABLE_CHARACTERS && cursorPositions.roster.rosterCharID[port][i] != captain) {
                filled++;
            }
        }
        for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
            if (Static_Stats_Tables.charOnCharacterGridSelected[charID] == 0) {
                freeCount++;
            }
        }
        if (freeCount <= (PLAYERS_PER_TEAM - 1) - filled && cursorPositions.roster.rosterCharID[port][slot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[port][slot] != NUM_CHOOSABLE_CHARACTERS) {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
            return;
        }
        if (cursorPositions.roster.rosterCharID[port][slot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[port][slot] != NUM_CHOOSABLE_CHARACTERS) {
            if (setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], 2)) {
                for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
                    for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                        if (cursorPositions.roster.rosterCharID[port][slot] == variantPairs[row][variant]) {
                            group = row;
                            goto found;
                        }
                    }
                }
            found: // goto: leaves both loops; a flag or an inline search does not match
                if (group != -1) {
                    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                        for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                            if (cursorPositions.roster.rosterCharID[port][i] == variantPairs[group][variant] && i != slot && variantPairs[group][variant] != CHAR_ID_NONE) {
                                goto done; // the roster still has this character in another color
                            }
                        }
                    }
                    charGrid_setSlotTeam(port, getCharacterVariant(cursorPositions.roster.rosterCharID[port][slot], 0), FALSE);
                    Static_Stats_Tables.charOnCharacterGridSelected[getCharacterVariant(cursorPositions.roster.rosterCharID[port][slot], 0)] = FALSE;
                }
            } else {
                charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
                Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][slot]] = FALSE;
            }
        }
    }
done: // goto: leaves both loops; an inline search does not match
    id = menuCursors.grid[port];
    cursorPositions.roster.rosterCharID[port][slot] = id;
    cursorPositions.roster.rosterSpotFilledInd[port][slot] = TRUE;
    playPlayerSelectedSound(cursorPositions.roster.rosterCharID[port][slot]);
    teamLogoDetermination(port);
    css_takeSlotCharacter(slot, port);
    ((MenuMatchInfo *)&g_MatchInfo)->pickedSlot[port] = slot;
    ((MenuMatchInfo *)&g_MatchInfo)->characterPicked[port] = 1;
    cursorPositions.roster.chemWCaptain[port][slot] = Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_SELECT_CHARACTER);
    if (cssWork.rosterComplete[port] != 0) {
        cssWork.onCharacterGrid[port] = FALSE;
    }
}

// .text:0x0000CE44 size:0x1168 mapped:0x8064BED8
void characterSelectBPress(s32 port) {
    s32 filled = 0;
    s8 freeCount = 0;
    s32 captain;
    s32 i;
    s32 charID;
    s32 index; // roster slot in the first loop, team in the others; two variables do not match
    s32 previousPosition;
    s32 slot;
    E(s8, CHAR_ID) id;

    if ((u8)cssChallengeLocked() & 1) {
        sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        return;
    }
    if (cssWork.onCharacterGrid[port] != 0) {
        cssWork.onCharacterGrid[port] = FALSE;
        updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_TOGGLE_GRID);
    } else {
        captain = Static_Stats_Tables.captainSelectedID[port];
        for (index = 0; index < PLAYERS_PER_TEAM; index++) {
            if (cursorPositions.roster.rosterCharID[port][index] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[port][index] != NUM_CHOOSABLE_CHARACTERS && cursorPositions.roster.rosterCharID[port][index] != captain) {
                filled++;
            }
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
                if (Static_Stats_Tables.charOnCharacterGridSelected[charID] == 0) {
                    freeCount++;
                }
            }
            if (freeCount <= (PLAYERS_PER_TEAM - 1) - filled) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                return;
            }
        }
        cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
        if (filled == 0) {
            cssWork.rosterComplete[port] = FALSE;
            if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
                cssWork.lineupCursor[port] = FIELDING_POSITION_PITCHER;
                switch (port) {
                case 0:
                    if (cursorPositions.roster.rosterCharID[0][0] == Static_Stats_Tables.captainSelectedID[0]) {
                        cssWork.lineupCursor[0] = FIELDING_POSITION_CATCHER;
                    }
                    break;
                case 1:
                    if (cursorPositions.roster.rosterCharID[1][0] == Static_Stats_Tables.captainSelectedID[1]) {
                        cssWork.lineupCursor[1] = FIELDING_POSITION_CATCHER;
                    }
                    break;
                }
            }
        }
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            if (cssWork.lineupCursor[port] != CSS_LINEUP_CURSOR_DONE && cssWork.lineupCursor[port] != CSS_LINEUP_CURSOR_RANDOM && filled != 0) {
                css_removeCharacterAtCursor(port, captain);
            } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
                cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
                cssWork.lineupCursor[port]--;
                if (captain == cursorPositions.roster.rosterCharID[port][8]) {
                    cssWork.lineupCursor[port]--;
                }
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_BACK_FROM_DONE);
            } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
                if (filled == 0 && ((MenuMatchInfo *)&g_MatchInfo)->choosingCpuTeam != 0) {
                    capSelectState.teamConfirmed[1] = FALSE;
                    capSelectState.teamConfirmed[0] = FALSE;
                    ((MenuMatchInfo *)&g_MatchInfo)->choosingCpuTeam = 0;
                    gameSetUpStep.portCaptainSlot[1] = 0;
                    gameSetUpStep.portCaptainSlot[0] = 0;
                    cssWork.lineupCursor[1] = CSS_LINEUP_CURSOR_DONE;
                    cssWork.lineupCursor[0] = CSS_LINEUP_CURSOR_DONE;
                    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_UNREADY);
                } else if (filled == 0 && ((MenuMatchInfo *)&g_MatchInfo)->choosingCpuTeam == 0) {
                    for (index = 0; index < TEAMS_PER_GAME; index++) {
                        if (gameSetUpStep.preventCursorMovement[index] != 0) {
                            return;
                        }
                    }
                    for (index = 0; index < TEAMS_PER_GAME; index++) {
                        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                            cursorPositions.roster.chemWCaptain[index][i] = 0;
                        }
                    }
                    css_returnToCaptainSelect(port);
                } else {
                    cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
                    cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                    if (captain == cursorPositions.roster.rosterCharID[port][8]) {
                        cssWork.lineupCursor[port]--;
                    }
                    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_BACK_FROM_DONE);
                }
            } else if (cssWork.rosterComplete[0] != 0 && filled == 0) {
                capSelectState.teamConfirmed[1] = FALSE;
                capSelectState.teamConfirmed[0] = FALSE;
                ((MenuMatchInfo *)&g_MatchInfo)->choosingCpuTeam = 0;
                gameSetUpStep.portCaptainSlot[1] = 0;
                gameSetUpStep.portCaptainSlot[0] = 0;
                cssWork.lineupCursor[1] = CSS_LINEUP_CURSOR_DONE;
                cssWork.lineupCursor[0] = CSS_LINEUP_CURSOR_DONE;
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_UNREADY);
            } else if (filled == 0) {
                for (index = 0; index < TEAMS_PER_GAME; index++) {
                    if (gameSetUpStep.preventCursorMovement[index] != 0) {
                        return;
                    }
                }
                for (index = 0; index < TEAMS_PER_GAME; index++) {
                    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                        cursorPositions.roster.chemWCaptain[index][i] = 0;
                    }
                }
                css_returnToCaptainSelect(port);
            }
        } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
            if (cssWork.lineupCursor[port] != CSS_LINEUP_CURSOR_DONE && cssWork.lineupCursor[port] != CSS_LINEUP_CURSOR_RANDOM) {
                if (filled == 0) {
                    for (index = 0; index < TEAMS_PER_GAME; index++) {
                        if (gameSetUpStep.preventCursorMovement[index] != 0) {
                            return;
                        }
                    }
#if VERSION >= VERSION_JP // the demos leave these as they are
                    cssWork.zMenuOpen[1] = FALSE;
                    cssWork.zMenuOpen[0] = FALSE;
                    cssWork.lineupCursor[1] = FIELDING_POSITION_PITCHER;
                    cssWork.lineupCursor[0] = FIELDING_POSITION_PITCHER;
                    cssWork.swapSourceSelected[1] = FALSE;
                    cssWork.swapSourceSelected[0] = FALSE;
#endif
                    css_returnToCaptainSelect(port);
                    return;
                }
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    if (cursorPositions.roster.signedPositionSwapMapping[port][i] == cssWork.lineupCursor[port]) {
                        slot = i;
                    }
                }
                if (cursorPositions.roster.rosterCharID[port][slot] == captain) {
                    sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                    return;
                }
                cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
                cssWork.lineupCursor[port]--;
                if (cssWork.lineupCursor[port] < 0) {
                    cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                }
                if (cursorPositions.roster.rosterCharID[port][cssWork.lineupCursor[port]] == captain) {
                    cssWork.lineupCursor[port]--;
                    if (cssWork.lineupCursor[port] < 0) {
                        cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                    }
                }
                previousPosition = cssWork.lineupCursorPrev[port];
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    if (cursorPositions.roster.signedPositionSwapMapping[port][i] == previousPosition) {
                        slot = i;
                    }
                }
#if VERSION >= VERSION_JP // the demos don't check that the slot is filled
                if (cursorPositions.roster.rosterCharID[port][slot] != CHAR_ID_NONE)
#endif
                {
                    css_takeSlotCharacter(slot, port);
                    charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
                    setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
                    id = cursorPositions.roster.rosterCharID[port][slot];
                    Static_Stats_Tables.charOnCharacterGridSelected[id] = FALSE;
                    cursorPositions.roster.chemWCaptain[port][slot] = 0;
                    cursorPositions.roster.rosterCharID[port][slot] = CHAR_ID_NONE;
                    cssWork._3D[0] = 0;
                    cursorPositions.roster.rosterSpotFilledInd[port][slot] = FALSE;
                    cssWork.rosterComplete[port] = FALSE;
                }
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_REMOVE_CHARACTER);
            } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE || cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
                if (capSelectState.teamConfirmed[port] != 0) {
                    capSelectState.teamConfirmed[port] = FALSE;
                    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_UNREADY);
                    cursorSndFx(0x200);
                    return;
                } else if (filled != 0) {
                    cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
                    cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                    if (Static_Stats_Tables.captainSelectedID[port] == cursorPositions.roster.rosterCharID[port][8]) {
                        cssWork.lineupCursor[port]--;
                    }
                    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_BACK_FROM_DONE);
                    cursorSndFx(0x200);
                    return;
                } else {
                    for (index = 0; index < TEAMS_PER_GAME; index++) {
                        if (gameSetUpStep.preventCursorMovement[index] != 0) {
                            return;
                        }
                    }
                    for (index = 0; index < TEAMS_PER_GAME; index++) {
                        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                            cursorPositions.roster.chemWCaptain[index][i] = 0;
                        }
                    }
                    cssWork.zMenuOpen[1] = FALSE;
                    cssWork.zMenuOpen[0] = FALSE;
#if VERSION >= VERSION_JP // the demos leave these as they are
                    cssWork.lineupCursor[1] = FIELDING_POSITION_PITCHER;
                    cssWork.lineupCursor[0] = FIELDING_POSITION_PITCHER;
                    cssWork.swapSourceSelected[1] = FALSE;
                    cssWork.swapSourceSelected[0] = FALSE;
#endif
                    for (index = 0; index < TEAMS_PER_GAME; index++) {
                        for (i = 1; i < PLAYERS_PER_TEAM; i++) {
                            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[index][i]] = FALSE;
                            charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[index], cursorPositions.roster.rosterCharID[index][i], FALSE);
                            setVariantsSelected(index, cursorPositions.roster.rosterCharID[index][i], FALSE);
                            cursorPositions.roster.rosterCharID[index][i] = CHAR_ID_NONE;
                            cursorPositions.roster.rosterSpotFilledInd[index][i] = FALSE;
                            cursorPositions.roster.chemWCaptain[index][i] = 0;
                        }
                        cssWork.rosterComplete[index] = FALSE;
                        if (cssWork.lineupCursor[index] == CSS_LINEUP_CURSOR_DONE) {
                            cssWork.lineupCursor[index] = FIELDING_POSITION_PITCHER;
                            switch (index) {
                            case 0:
                                if (cursorPositions.roster.rosterCharID[0][0] == Static_Stats_Tables.captainSelectedID[0]) {
                                    cssWork.lineupCursor[0] = FIELDING_POSITION_CATCHER;
                                }
                                break;
                            case 1:
                                if (cursorPositions.roster.rosterCharID[1][0] == Static_Stats_Tables.captainSelectedID[1]) {
                                    // BUG: past the last value (CSS_LINEUP_CURSOR_RANDOM, 10); team 0 goes to 1.
                                    cssWork.lineupCursor[1] = 11;
                                }
                                break;
                            }
                        }
                        cssWork._3D[index] = 0;
                    }
                    css_returnToCaptainSelect(port);
                }
            }
        }
    }
    cursorSndFx(0x200);
}

// .text:0x0000CCE0 size:0x164 mapped:0x8064BD74
void css_moveToNextEmptySlot(u8 port) {
    s32 i;

    if (cssWork.rosterComplete[port] == 0) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.rosterCharID[port][i] == CHAR_ID_NONE || cursorPositions.roster.rosterCharID[port][i] == NUM_CHOOSABLE_CHARACTERS) {
                break;
            }
        }
        if (i == PLAYERS_PER_TEAM) {
            cssWork.rosterComplete[port] = TRUE;
            cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
            cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
            cssWork.onCharacterGrid[port] = FALSE;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_ROSTER_COMPLETE);
            charGrid_setCursors(1, -1, -1, -1, -1, 0);
        } else {
            cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
            cssWork.lineupCursor[port] = cursorPositions.roster.signedPositionSwapMapping[port][i];
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
        }
    }
}

// .text:0x0000CCBC size:0x24 mapped:0x8064BD50
void css_initScreen(void) {
    css_initCursorsAndGrid();
    cssResetRosterStruct();
}

// .text:0x0000CA60 size:0x25C mapped:0x8064BAF4
void css_applyRosterSlot(u8 slot, u8 team) {
    if (cursorPositions.roster.rosterCharID[team][slot] != CHAR_ID_NONE && cursorPositions.roster.rosterCharID[team][slot] != NUM_CHOOSABLE_CHARACTERS) {
        inMemRoster[team][slot].stats.CharID = cursorPositions.roster.rosterCharID[team][slot];
        lineUpInfoStruct[team][slot].rosterSlot = lineUpInfoStruct[team][slot].battingOrder = slot;
    } else {
        css_fillEmptySlotWithMario(slot, team);
    }

    css_takeSlotCharacter(slot, team);
}

// .text:0x0000C7DC size:0x284 mapped:0x8064B870
void css_fillSlotRandomly(u8 slot, u8 team) {
    s32 pick;
    s32 earlier;
    s32 otherTeam;

retry: // goto: a do loop around an inline search does not match
    if (slot == 0) {
        inMemRoster[team][slot].stats.CharID = Static_Stats_Tables.captainSelectedID[team];
        lbl_80353B98[team][slot].battingOrder = lineUpInfoStruct[team][slot].battingOrder = slot;
        lineUpInfoStruct[team][slot].fieldingPosition = lbl_80353B98[team][slot].rosterSlot = lineUpInfoStruct[team][slot].rosterSlot = slot;
        lbl_80353B98[team][slot].fieldingPosition = slot;
        return;
    }

    do {
        pick = randomRange(0, CHAR_ID_MAX);
    } while (Static_Stats_Tables.charOnCharacterGridSelected[characterIconsOnCSS[pick]] != FALSE);

    for (earlier = 0; earlier < slot; earlier++) {
        for (otherTeam = 0; otherTeam < TEAMS_PER_GAME; otherTeam++) {
            s16 id = inMemRoster[otherTeam][earlier].stats.CharID;
            if (id == pick) {
                goto retry;
            }
        }
    }

    inMemRoster[team][slot].stats.CharID = pick;
    lbl_80353B98[team][slot].battingOrder = lineUpInfoStruct[team][slot].battingOrder = slot;
    lineUpInfoStruct[team][slot].fieldingPosition = lbl_80353B98[team][slot].rosterSlot = lineUpInfoStruct[team][slot].rosterSlot = slot;
    lbl_80353B98[team][slot].fieldingPosition = slot;

    css_takeSlotCharacter(slot, team);
}

// .text:0x0000C698 size:0x144 mapped:0x8064B72C
void css_takeSlotCharacter(u8 slot, u8 team) {
    E(s32, CHAR_ID) charID;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        charID = cursorPositions.roster.rosterCharID[team][slot];
        Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && team != 0) {
            if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                charGrid_setSlotTeam(1, charID, TRUE);
            } else {
                charGrid_setSlotTeam(0, charID, TRUE);
            }
        } else {
            s8 player = Static_Stats_Tables.playerNumberByPort[team];
            charGrid_setSlotTeam(player, charID, TRUE);
        }
        setVariantsSelected(team, charID, TRUE);
    } else {
        charID = cursorPositions.roster.rosterCharID[0][slot];
        charGrid_setSlotTeam(0, charID, TRUE);
        Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
        setVariantsSelected(team, charID, TRUE);
    }
}

// .text:0x0000C484 size:0x214 mapped:0x8064B518
void css_releaseCharacter(u8 team, s16 charID) {
    s32 gridChar;

    for (gridChar = 0; gridChar < NUM_CHOOSABLE_CHARACTERS; gridChar++) {
        if (gridChar == charID) {
            Static_Stats_Tables.charOnCharacterGridSelected[gridChar] = FALSE;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                if (css_findVariantGroupOnRoster(gridChar) == CHAR_ID_NONE) {
                    charGrid_setSlotTeam(team, gridChar, FALSE);
                }
            } else {
                charGrid_setSlotTeam(team, gridChar, FALSE);
                setVariantsSelected(team, gridChar, FALSE);
            }
            return;
        }
    }
}

// .text:0x0000C324 size:0x160 mapped:0x8064B3B8
s8 css_findVariantGroupOnRoster(s32 id) {
    s32 found = -1;
    s32 i, variant;

    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
            if (id == variantPairs[i][variant]) {
                found = i;
                goto done;
            }
        }
    }

done: // goto: leaves both loops; an inline search does not match
    if (found == -1) {
        return (s8)found;
    }

    {
        u8 *entry = (u8 *)inMemRoster;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            s16 charID = *(s16 *)(entry + 0x24);
            for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                if (charID == variantPairs[found][variant] && charID != id) {
                    return found;
                }
            }
            entry += 0xA0;
        }
    }

    return -1;
}

// .text:0x0000BF90 size:0x394 mapped:0x8064B024
#if VERSION < VERSION_JP // the demos load a preset for both teams here, in every mode
void css_applyChallengeOpponentPreset(void) {
    s32 i;
    s32 team;
    s32 pick;
    s8 choice;
    s32 captainIndex[2];

    captainIndex[0] = captainIndex[1] = -1;
    memset(Static_Stats_Tables.charOnCharacterGridSelected, 0, sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        for (i = 0; i < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); i++) {
            if (captainIDOrderedOnCapSS[i] == Static_Stats_Tables.captainSelectedID[0]) {
                captainIndex[0] = Static_Stats_Tables.captainRosterIndex[0] = i;
            } else if (captainIDOrderedOnCapSS[i] == Static_Stats_Tables.captainSelectedID[1]) {
                captainIndex[1] = Static_Stats_Tables.captainRosterIndex[1] = i;
            }
        }
    } else {
        for (i = 0; i < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); i++) {
            if (captainIDOrderedOnCapSS[i] == g_Challenge.captainCharID) {
                captainIndex[0] = Static_Stats_Tables.captainRosterIndex[0] = i;
            } else if (captainIDOrderedOnCapSS[i] == g_Challenge.signedOpponentCaptainCharID) {
                captainIndex[1] = Static_Stats_Tables.captainRosterIndex[1] = i;
            }
        }
    }
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        css_checkPresetsAgainstTeams();
        if (cssPresetUsable[0] != -1) {
            do {
                pick = randomRange(1, 2);
            } while (cssPresetUsable[pick] == 0);
            choice = pick;
        } else {
            choice = -1;
        }
        if (choice != -1) {
            switch (choice) {
            case 0:
                cssWork.presetLineup[0] = 1;
                cssWork.presetLineup[1] = 1;
                break;
            case 1:
                cssWork.presetLineup[0] = 2;
                cssWork.presetLineup[1] = 1;
                break;
            case 2:
                cssWork.presetLineup[0] = 1;
                cssWork.presetLineup[1] = 2;
                break;
            case 3:
                cssWork.presetLineup[0] = 2;
                cssWork.presetLineup[1] = 2;
                break;
            }
        } else {
            cssWork.presetLineup[0] = cssWork.presetLineup[1] = 3;
        }
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                cursorPositions.roster.rosterCharID[team][i] = Static_Stats_Tables.challengeRosters[captainIndex[team]].presets[cssWork.presetLineup[team]].charID[i];
            }
        }
        css_sortBothChemistryOrders();
    } else {
        css_checkPresetsAgainstTeams();
        cssWork.presetLineup[0] = cssWork.presetLineup[1] = 0;
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                cursorPositions.roster.rosterCharID[team][i] = Static_Stats_Tables.challengeRosters[captainIndex[team]].presets[cssWork.presetLineup[team]].charID[i];
            }
        }
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            css_applyRosterSlot(i, team);
        }
    }
}
#else
void css_applyChallengeOpponentPreset(void) {
    s32 i;
    s32 captainIndex;
    s32 opponentIndex = -1;

    memset(Static_Stats_Tables.charOnCharacterGridSelected, 0, sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    for (captainIndex = 0; captainIndex < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); captainIndex++) {
        if (captainIDOrderedOnCapSS[captainIndex] == g_Challenge.signedOpponentCaptainCharID) {
            Static_Stats_Tables.captainRosterIndex[1] = captainIndex;
            opponentIndex = Static_Stats_Tables.captainRosterIndex[1];
        }
    }
    cssWork.presetLineup[1] = 0;
    cssWork.presetLineup[0] = 0;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        cursorPositions.roster.rosterCharID[1][i] = Static_Stats_Tables.challengeRosters[opponentIndex].presets[cssWork.presetLineup[1]].charID[i];
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        css_applyRosterSlot(i, 1);
    }
}
#endif

// .text:0x0000B920 size:0x670 mapped:0x8064A9B4
void css_loadPresetRosters(void) {
    s32 i;
    s32 pick;
    s32 team;
    s8 choice;
    s32 captainIndex[2];

    captainIndex[0] = captainIndex[1] = 0;
    memset(Static_Stats_Tables.charOnCharacterGridSelected, 0, sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        for (i = 0; i < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); i++) {
            if (captainIDOrderedOnCapSS[i] == Static_Stats_Tables.captainSelectedID[0]) {
                captainIndex[0] = Static_Stats_Tables.captainRosterIndex[0] = i;
            } else if (captainIDOrderedOnCapSS[i] == Static_Stats_Tables.captainSelectedID[1]) {
                captainIndex[1] = Static_Stats_Tables.captainRosterIndex[1] = i;
            }
        }
    } else {
        for (i = 0; i < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); i++) {
            if (captainIDOrderedOnCapSS[i] == g_Challenge.captainCharID) {
                Static_Stats_Tables.captainRosterIndex[0] = i;
            } else if (captainIDOrderedOnCapSS[i] == g_Challenge.signedOpponentCaptainCharID) {
                Static_Stats_Tables.captainRosterIndex[1] = i;
            }
        }
    }
    css_checkPresetsAgainstCaptain();
    if (cssPresetUsable[0] != -1) {
        do {
            pick = randomRange(1, 2); // BUG: the switch below handles 0 and 1, so 2 keeps the old preset
        } while (cssPresetUsable[pick] == 0);
        choice = pick;
    } else {
        choice = -1;
    }
    if (choice != -1) {
        switch (choice) {
        case 0:
            cssWork.presetLineup[0] = 1;
            break;
        case 1:
            cssWork.presetLineup[0] = 2;
            break;
        }
    } else {
        cssWork.presetLineup[0] = 3;
    }
    cssWork.presetLineup[1] = 3;
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            cursorPositions.roster.rosterCharID[team][i] = Static_Stats_Tables.challengeRosters[captainIndex[team]].presets[cssWork.presetLineup[team]].charID[i];
        }
    }
    cssSortCaptainChemistryOrder(0);
    Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[1]] = TRUE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        css_applyRosterSlot(i, 0);
    }
    lineUpInfoStruct[1][0].fieldingPosition = FIELDING_POSITION_PITCHER;
    lbl_80353B98[1][0].fieldingPosition = FIELDING_POSITION_PITCHER;
    cursorPositions.roster.rosterCharID[1][0] = Static_Stats_Tables.captainSelectedID[1];
    cursorPositions.roster.rosterSpotFilledInd[1][0] = TRUE;
    for (i = 1; i < PLAYERS_PER_TEAM; i++) {
        lineUpInfoStruct[1][i].fieldingPosition = i;
        lbl_80353B98[1][i].fieldingPosition = i;
        cursorPositions.roster.rosterCharID[1][i] = NUM_CHOOSABLE_CHARACTERS;
        cursorPositions.roster.rosterSpotFilledInd[1][i] = FALSE;
    }
}

// .text:0x0000B66C size:0x2B4 mapped:0x8064A700
void css_loadCpuPresetRoster(void) {
    s32 i;
    s8 choice;

    css_checkPresetsAgainstTeams();

    if ((s8)cssPresetUsable[0] != -1) {
        s32 pick;
        do {
            pick = randomRange(1, 2); // BUG: the switch below handles 0 and 1, so 2 keeps the old preset
        } while ((s8)cssPresetUsable[pick] == 0);
        choice = (s8)pick;
    } else {
        choice = -1;
    }

    if (choice != -1) {
        switch (choice) {
        case 0:
            cssWork.presetLineup[1] = 1;
            break;
        case 1:
            cssWork.presetLineup[1] = 2;
            break;
        }
    } else {
        cssWork.presetLineup[1] = 3;
    }

    cssSortCaptainChemistryOrder(1);

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        css_applyRosterSlot(i, 1);
    }
}

// .text:0x0000B508 size:0x164 mapped:0x8064A59C
void css_clearCpuRoster(void) {
    s32 i, j;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        for (j = 1; j < PLAYERS_PER_TEAM; j++) {
            E(s8, CHAR_ID) id = cursorPositions.roster.rosterCharID[1][j];
            if (id == i) {
                Static_Stats_Tables.charOnCharacterGridSelected[i] = FALSE;
                {
                    s8 player = Static_Stats_Tables.playerNumberByPort[1];
                    charGrid_setSlotTeam(player, i, FALSE);
                }
                setVariantsSelected(1, i, FALSE);
            }
        }
    }

    lineUpInfoStruct[1][1].fieldingPosition = FIELDING_POSITION_CATCHER;
    lbl_80353B98[1][1].fieldingPosition = FIELDING_POSITION_CATCHER;
    cursorPositions.roster.rosterCharID[1][1] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][1] = FALSE;

    lineUpInfoStruct[1][2].fieldingPosition = FIELDING_POSITION_FIRST_BASE;
    lbl_80353B98[1][2].fieldingPosition = FIELDING_POSITION_FIRST_BASE;
    cursorPositions.roster.rosterCharID[1][2] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][2] = FALSE;

    lineUpInfoStruct[1][3].fieldingPosition = FIELDING_POSITION_SECOND_BASE;
    lbl_80353B98[1][3].fieldingPosition = FIELDING_POSITION_SECOND_BASE;
    cursorPositions.roster.rosterCharID[1][3] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][3] = FALSE;

    lineUpInfoStruct[1][4].fieldingPosition = FIELDING_POSITION_THIRD_BASE;
    lbl_80353B98[1][4].fieldingPosition = FIELDING_POSITION_THIRD_BASE;
    cursorPositions.roster.rosterCharID[1][4] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][4] = FALSE;

    lineUpInfoStruct[1][5].fieldingPosition = FIELDING_POSITION_SHORTSTOP;
    lbl_80353B98[1][5].fieldingPosition = FIELDING_POSITION_SHORTSTOP;
    cursorPositions.roster.rosterCharID[1][5] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][5] = FALSE;

    lineUpInfoStruct[1][6].fieldingPosition = FIELDING_POSITION_LEFT_FIELD;
    lbl_80353B98[1][6].fieldingPosition = FIELDING_POSITION_LEFT_FIELD;
    cursorPositions.roster.rosterCharID[1][6] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][6] = FALSE;

    lineUpInfoStruct[1][7].fieldingPosition = FIELDING_POSITION_CENTER_FIELD;
    lbl_80353B98[1][7].fieldingPosition = FIELDING_POSITION_CENTER_FIELD;
    cursorPositions.roster.rosterCharID[1][7] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][7] = FALSE;

    lineUpInfoStruct[1][8].fieldingPosition = FIELDING_POSITION_RIGHT_FIELD;
    lbl_80353B98[1][8].fieldingPosition = FIELDING_POSITION_RIGHT_FIELD;
    cursorPositions.roster.rosterCharID[1][8] = NUM_CHOOSABLE_CHARACTERS;
    cursorPositions.roster.rosterSpotFilledInd[1][8] = FALSE;
}

// .text:0x0000B324 size:0x1E4 mapped:0x8064A3B8
void css_resetLineupOrder(void) {
    s32 i;
    int captain0 = Static_Stats_Tables.captainSelectedID[0];
    int captain1 = Static_Stats_Tables.captainSelectedID[1];

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        lineUpInfoStruct[1][i].rosterSlot = i;
        lineUpInfoStruct[0][i].rosterSlot = i;
        lbl_80353B98[1][i].rosterSlot = i;
        lbl_80353B98[0][i].rosterSlot = i;
        lineUpInfoStruct[1][i].battingOrder = i;
        lineUpInfoStruct[0][i].battingOrder = i;
        lbl_80353B98[1][i].battingOrder = i;
        lbl_80353B98[0][i].battingOrder = i;
        lineUpInfoStruct[1][i].fieldingPosition = i;
        lineUpInfoStruct[0][i].fieldingPosition = i;
        lbl_80353B98[1][i].fieldingPosition = i;
        lbl_80353B98[0][i].fieldingPosition = i;
        lineUpInfoStruct[1][i].inLineup = 1;
        lineUpInfoStruct[0][i].inLineup = 1;
        inMemRoster[0][i].stats.CharID = captain0 + i;
        inMemRoster[1][i].stats.CharID = captain1 + i;
    }
    for (; i < PLAYERS_PER_TEAM; i++) {
        lineUpInfoStruct[1][i].rosterSlot = i;
        lineUpInfoStruct[0][i].rosterSlot = i;
        lbl_80353B98[1][i].rosterSlot = i;
        lbl_80353B98[0][i].rosterSlot = i;
        lineUpInfoStruct[1][i].battingOrder = -1;
        lineUpInfoStruct[0][i].battingOrder = -1;
        lbl_80353B98[1][i].battingOrder = -1;
        lbl_80353B98[0][i].battingOrder = -1;
        lineUpInfoStruct[1][i].fieldingPosition = FIELDING_POSITION_NONE;
        lineUpInfoStruct[0][i].fieldingPosition = FIELDING_POSITION_NONE;
        lbl_80353B98[1][i].fieldingPosition = FIELDING_POSITION_NONE;
        lbl_80353B98[0][i].fieldingPosition = FIELDING_POSITION_NONE;
        lineUpInfoStruct[1][i].inLineup = -1;
        lineUpInfoStruct[0][i].inLineup = -1;
        inMemRoster[0][i].stats.CharID = 0;
        inMemRoster[1][i].stats.CharID = 0;
    }
}

// .text:0x0000AEE8 size:0x43C mapped:0x80649F7C
void css_sortBothChemistryOrders(void) {
    u8 order[2][NUM_CHOOSABLE_CHARACTERS];
    u8 value[NUM_CHOOSABLE_CHARACTERS];
    s32 team;
    s32 i;
    s32 j;
    int captain;
    int row;
    u8 best;
    u8 tmpOrder;
    u8 tmpValue;
    int col;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            order[team][i] = i;
        }
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        captain = Static_Stats_Tables.captainSelectedID[team];
        row = captain / CHAR_STATS_PER_ROW;
        col = captain % CHAR_STATS_PER_ROW;
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            value[i] = Static_Stats_Tables.characterStats[row][col].chemistryByCharacter[i];
        }
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            best = value[i];
            for (j = i + 1; j < NUM_CHOOSABLE_CHARACTERS; j++) {
                if (best < value[j]) {
                    tmpValue = value[i];
                    best = value[j];
                    tmpOrder = order[team][i];
                    value[i] = value[j];
                    order[team][i] = order[team][j];
                    value[j] = tmpValue;
                    order[team][j] = tmpOrder;
                }
            }
        }
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            Static_Stats_Tables.captainChemistryOrder[team][i] = order[team][i];
        }
    }
}

// .text:0x0000ABC0 size:0x328 mapped:0x80649C54
// Sorts every CHAR_ID by chemistry with the team's captain (highest first) into
// captainChemistryOrder[port]; 0x3B is the chemistry table inside CharacterStats.
void cssSortCaptainChemistryOrder(u8 port) {
    u8 order[NUM_CHOOSABLE_CHARACTERS];
    u8 value[NUM_CHOOSABLE_CHARACTERS];
    s32 i;
    s32 j;
    u8 best;
    u8 tmpOrder;
    u8 tmpValue;
    s32 captain;
    s32 row;
    s32 col;

    captain = Static_Stats_Tables.captainSelectedID[(u8)port];
    col = captain % CHAR_STATS_PER_ROW;
    row = captain / CHAR_STATS_PER_ROW;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        value[i] = Static_Stats_Tables.characterStats[row][col].chemistryByCharacter[i];
        order[i] = i;
    }

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        best = value[i];
        for (j = i + 1; j < NUM_CHOOSABLE_CHARACTERS; j++) {
            if (best < value[j]) {
                best = value[j];
                tmpValue = value[i];
                tmpOrder = order[i];
                value[i] = value[j];
                order[i] = order[j];
                value[j] = tmpValue;
                order[j] = tmpOrder;
            }
        }
    }

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        Static_Stats_Tables.captainChemistryOrder[(u8)port][i] = order[i];
    }
}

// .text:0x0000A6E0 size:0x4E0 mapped:0x80649774
void css_checkPresetsAgainstTeams(void) {
    s32 preset;
    u8 count = 0;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return;
    }
    if (capSelectState.teamConfirmed[0] != 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        cssPresetUsable[1] = css_teamsShareCharacter() == 0;
        cssPresetUsable[2] = css_teamsShareCharacter() == 0;
        if (cssPresetUsable[1] == 0 && cssPresetUsable[2] == 0) {
            cssPresetUsable[0] = -1;
        }
        return;
    }
    for (preset = 1; preset < 3; preset++) {
        if (css_teamsShareCharacterNotEmpty() == 0) {
            cssPresetUsable[preset - 1] = 1;
        } else {
            cssPresetUsable[preset - 1] = 0;
        }
        if (css_teamsShareCharacterNotEmpty() == 0) {
            cssPresetUsable[preset + 1] = 1;
        } else {
            cssPresetUsable[preset + 1] = 0;
        }
    }
    for (preset = 0; preset < 4; preset++) {
        if (cssPresetUsable[preset] == 0) {
            count++;
        }
    }
    if (count == 4) {
        cssPresetUsable[0] = -1;
    }
}

// .text:0x0000A62C size:0xB4 mapped:0x806496C0
s32 css_teamsShareCharacterNotEmpty(void) {
    s32 i;
    s32 j;
    s32 id;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        id = cursorPositions.roster.rosterCharID[0][i];
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            if (id == cursorPositions.roster.rosterCharID[1][j] && id != 0xFF) {
                return 1;
            }
        }
    }
    return 0;
}

// .text:0x0000A50C size:0x120 mapped:0x806495A0
s32 css_teamsShareCharacter(void) {
    s32 i;
    s32 j;
    int id;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        id = cursorPositions.roster.rosterCharID[0][i];
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            if (id == cursorPositions.roster.rosterCharID[1][j]) {
                return 1;
            }
        }
    }
    return 0;
}

// .text:0x0000A288 size:0x284 mapped:0x8064931C
// BUG: stores the result for preset m at [m - 1], but the count below and the
// callers read [m].
void css_checkPresetsAgainstCaptain(void) {
    s32 i;
    s32 preset;
    s32 captainIndex;
    u8 count = 0;
    s32 otherCaptain;

    for (i = 0; i < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); i++) {
        u8 captain = captainIDOrderedOnCapSS[i];
        if (captain == Static_Stats_Tables.captainSelectedID[0]) {
            Static_Stats_Tables.captainRosterIndex[0] = i;
            captainIndex = (u8)i;
        } else if (captain == Static_Stats_Tables.captainSelectedID[1]) {
            Static_Stats_Tables.captainRosterIndex[1] = i;
        }
    }

    otherCaptain = Static_Stats_Tables.captainSelectedID[1];
    for (preset = 1; preset < 3; preset++) {
        s32 j;

        for (j = 1; j < PLAYERS_PER_TEAM; j++) {
            s32 member = Static_Stats_Tables.challengeRosters[captainIndex].presets[preset].charID[j];
            if (member == otherCaptain && member != (u8)CHAR_ID_NONE) {
                cssPresetUsable[preset - 1] = -1;
            }
        }
        if ((s8)cssPresetUsable[preset - 1] != -1) {
            cssPresetUsable[preset - 1] = 1;
        } else {
            cssPresetUsable[preset - 1] = 0;
        }
    }

    for (preset = 1; preset < 3; preset++) {
        if ((s8)cssPresetUsable[preset] == 0) {
            count++;
        }
    }
    if (count == 2) {
        cssPresetUsable[0] = -1;
    }
}

// .text:0x0000A1A0 size:0xE8 mapped:0x80649234
// BUG: fills an empty roster slot, but the only candidate ever tried is CHAR_ID_MARIO,
// so if he is already taken, or already sits in an earlier slot of either
// roster, this never returns.
void css_fillEmptySlotWithMario(u8 slot, u8 team) {
    s32 earlier;
    s32 otherTeam;
    s32 id;

retry: // goto: an endless loop with breaks does not match
    while (Static_Stats_Tables.charOnCharacterGridSelected[CHAR_ID_MARIO] != FALSE) {
    }
    for (earlier = 0; earlier < slot; earlier++) {
        for (otherTeam = 0; otherTeam < TEAMS_PER_GAME; otherTeam++) {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && capSelectState.teamConfirmed[0] != 0) {
                id = cursorPositions.roster.rosterCharID[otherTeam][earlier];
            } else {
                id = cursorPositions.roster.rosterCharID[team][earlier];
            }
            if (id == CHAR_ID_MARIO) {
                goto retry;
            }
        }
    }
    cursorPositions.roster.rosterCharID[team][slot] = CHAR_ID_MARIO;
}

// .text:0x0000A040 size:0x160 mapped:0x806490D4
void css_cycleSlotVariant(s32 group, s32 variant, u8 team, u8 slot) {
    s32 rosterTeam;
    s32 j;

    if (variantPairs[group][variant] != CHAR_ID_NONE && variant < CSS_VARIANTS_PER_GROUP - 1) {
        variant++;
        if (variant == CSS_VARIANTS_PER_GROUP || variantPairs[group][variant] == CHAR_ID_NONE) {
            variant = 0;
        }
        for (rosterTeam = 0; rosterTeam < TEAMS_PER_GAME; rosterTeam++) {
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (cursorPositions.roster.rosterCharID[rosterTeam][j] == variantPairs[group][variant]) {
                    return;
                }
            }
        }
        cursorPositions.roster.rosterCharID[team][slot] = variantPairs[group][variant];
    } else {
        cursorPositions.roster.rosterCharID[team][slot] = variantPairs[group][0];
    }
}

// .text:0x00009F70 size:0xD0 mapped:0x80649004
s32 css_pickOtherPresetLineup(s8 port) {
    // BUG: not set for presets outside 1 to 3. Retail then returns whatever is in
    // the return register, which still holds the port.
    s32 lineup UNSET(port);
    s32 i;
    s32 j;
    u8 other = cssWork.portTeam[port ^ 1];
    s8 team = cssWork.portTeam[port];

    switch (cssWork.presetLineup[team]) {
    case 1:
        lineup = 2;
        break;
    case 2:
        lineup = 1;
        break;
    case 3:
        lineup = 1;
        break;
    }
retry: // goto: an endless loop with breaks does not match
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        u8 id = inMemRoster[(s8)other][i].stats.CharID;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            if (id == CHAR_ID_MARIO) {
                if (lineup == 1 || lineup == 2) {
                    return 3;
                }
                lineup = 2;
                goto retry;
            }
        }
    }
    return lineup;
}

// .text:0x00009ACC size:0x4A4 mapped:0x80648B60
void css_restoreRosterStats(u16 team) {
    s32 i;
    s32 slotTeam;
    CharacterStats *dst;
    CharacterStats *src;

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (capSelectState.fillRosterWithCaptain[team] != 0) {
                src = &savedInMemRoster[team][i];
                dst = &inMemRoster[team][i];
                copyCharacterStats(dst, src);
                inMemRoster[team][i].stats.CharID = Static_Stats_Tables.captainSelectedID[team];
                lineUpInfoStruct[team][i].rosterSlot = savedLineUpInfo[team][i].rosterSlot;
                lineUpInfoStruct[team][i].battingOrder = savedLineUpInfo[team][i].battingOrder;
                lineUpInfoStruct[team][i].fieldingPosition = savedLineUpInfo[team][i].fieldingPosition;
                lineUpInfoStruct[team][i].inLineup = savedLineUpInfo[team][i].inLineup;
            }
        }
    } else {
        for (slotTeam = 0; slotTeam < TEAMS_PER_GAME; slotTeam++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (capSelectState.fillRosterWithCaptain[slotTeam] != 0) {
                    src = &savedInMemRoster[slotTeam][i];
                    dst = &inMemRoster[slotTeam][i];
                    copyCharacterStats(dst, src);
                    inMemRoster[slotTeam][i].stats.CharID = Static_Stats_Tables.captainSelectedID[slotTeam];
                    lineUpInfoStruct[slotTeam][i].rosterSlot = savedLineUpInfo[slotTeam][i].rosterSlot;
                    lineUpInfoStruct[slotTeam][i].battingOrder = savedLineUpInfo[slotTeam][i].battingOrder;
                    lineUpInfoStruct[slotTeam][i].fieldingPosition = savedLineUpInfo[slotTeam][i].fieldingPosition;
                    lineUpInfoStruct[slotTeam][i].inLineup = savedLineUpInfo[slotTeam][i].inLineup;
                }
            }
        }
    }
}

// .text:0x000095D8 size:0x4F4 mapped:0x8064866C
void css_calcDebugRosterColors(void) {
    s32 slot;
    E(s32, CHAR_ID) captain;
    u32 color[TEAMS_PER_GAME];
    E(s8, CHAR_ID) taken[NUM_CHOOSABLE_CHARACTERS];
    s32 cursor;
    s32 team;
    E(s8, CHAR_ID) picks[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    s32 i;
    s32 row;
    s32 character;

    if (menuControlVariables->currentState < CSS_STATE_CPU_DIFFICULTY) {
        GameInitVariables *settings = &g_d_GameSettings;

        for (team = 0; team < TEAMS_PER_GAME; team++) {
            if (team == 0) {
                cursor = cssWork.lineupCursor[team];
            } else {
                cursor = cssWork.lineupCursor[team] - CSS_TEAM1_INDEX_OFFSET;
            }
            if (team == 0) {
                color[team] = 0xFF0F;
            } else {
                color[team] = 0xF00F;
            }

            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                    if (i == lineUpInfoStruct[team][slot].battingOrder) {
                        break;
                    }
                }

                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                    captain = Static_Stats_Tables.captainSelectedID[team];
                } else if (team == 0) {
                    captain = Static_Stats_Tables.captainSelectedID[team];
                } else {
                    captain = g_Challenge.signedOpponentCaptainCharID;
                }

                if (cursorPositions.roster.rosterCharID[team][i] == captain) {
                    color[team] = 0x88FF;
                } else if (i == cursor) {
                    color[team] = 0xFF0F;
                } else {
                    color[team] = 0xFFFF;
                }
            }
        }

        row = 5;

        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                picks[team][slot] = CHAR_ID_NONE;
            }
        }
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            taken[i] = CHAR_ID_NONE;
        }

        for (character = 0; character < NUM_CHOOSABLE_CHARACTERS; character++) {
            if (character == menuCursors.grid[0]) {
                color[0] = 0xFFF;
            } else if (character == menuCursors.grid[1]) {
                color[1] = 0xF0FF;
            } else {
                color[0] = 0xFFFF;
                color[1] = 0xFFFF;
            }

            for (team = 0; team < TEAMS_PER_GAME; team++) {
                for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                    if (character == cursorPositions.roster.rosterCharID[team][slot] && team == 0 && color[0] != 0xFFF) {
                        taken[character] = character;
                        color[0] = 0x88F;
                        picks[team][slot] = character;
                    } else if (character == cursorPositions.roster.rosterCharID[team][slot] && team != 0 && color[0] != 0xFFF) {
                        taken[character] = character;
                        color[0] = 0x808F;
                        picks[team][slot] = character;
                    }
                }
            }

            if (Static_Stats_Tables.charOnCharacterGridSelected[character] != FALSE && taken[character] == CHAR_ID_NONE) {
                color[0] = 0x888F;
            }

            if (settings->p2_CPU_match_code != P2_CPU_CODE_2_PLAYER_GAME || character != menuCursors.grid[1]) {
                row++;
            }
            if (row == 0x1a) {
                row = 6;
            }
        }
    }

    if ((menuControlVariables->currentState < CSS_STATE_CONTROL || menuControlVariables->currentState >= CSS_STATE_CPU_DIFFICULTY) &&
        menuControlVariables->currentState != 9 && menuControlVariables->currentState != 19) {
        if (menuControlVariables->currentState == CSS_STATE_CPU_DIFFICULTY) {
            return;
        }
    }
}

// .text:0x00008CF8 size:0x8E0 mapped:0x80647D8C
void css_backupRosterStats(u16 team) {
    CharacterStats *dst;
    CharacterStats *src;
    s32 slotTeam;
    s32 i;

    if (capSelectState.fillRosterWithCaptain[team] != 0) {
        if (g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_2_PLAYER_GAME) {
            for (slotTeam = 0; slotTeam < TEAMS_PER_GAME; slotTeam++) {
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    src = &inMemRoster[slotTeam][i];
                    dst = &savedInMemRoster[slotTeam][i];
                    copyCharacterStats(dst, src);
                    savedLineUpInfo[slotTeam][i].rosterSlot = lineUpInfoStruct[slotTeam][i].rosterSlot;
                    savedLineUpInfo[slotTeam][i].battingOrder = lineUpInfoStruct[slotTeam][i].battingOrder;
                    savedLineUpInfo[slotTeam][i].fieldingPosition = lineUpInfoStruct[slotTeam][i].fieldingPosition;
                    savedLineUpInfo[slotTeam][i].inLineup = lineUpInfoStruct[slotTeam][i].inLineup;
                    cssRosterCharIDs[slotTeam][i] = inMemRoster[slotTeam][i].stats.CharID;
                }
            }
        } else {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                src = &inMemRoster[team][i];
                dst = &savedInMemRoster[team][i];
                copyCharacterStats(dst, src);
                savedLineUpInfo[team][i].rosterSlot = lineUpInfoStruct[team][i].rosterSlot;
                savedLineUpInfo[team][i].battingOrder = lineUpInfoStruct[team][i].battingOrder;
                savedLineUpInfo[team][i].fieldingPosition = lineUpInfoStruct[team][i].fieldingPosition;
                savedLineUpInfo[team][i].inLineup = lineUpInfoStruct[team][i].inLineup;
                cssRosterCharIDs[team][i] = inMemRoster[team][i].stats.CharID;
            }
        }
        css_restoreRosterStats(team);
    } else if (g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_2_PLAYER_GAME) {
        for (slotTeam = 0; slotTeam < TEAMS_PER_GAME; slotTeam++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                src = &savedInMemRoster[slotTeam][i];
                dst = &inMemRoster[slotTeam][i];
                copyCharacterStats(dst, src);
                lineUpInfoStruct[slotTeam][i].rosterSlot = savedLineUpInfo[slotTeam][i].rosterSlot;
                lineUpInfoStruct[slotTeam][i].battingOrder = savedLineUpInfo[slotTeam][i].battingOrder;
                lineUpInfoStruct[slotTeam][i].fieldingPosition = savedLineUpInfo[slotTeam][i].fieldingPosition;
                lineUpInfoStruct[slotTeam][i].inLineup = savedLineUpInfo[slotTeam][i].inLineup;
                inMemRoster[slotTeam][i].stats.CharID = cssRosterCharIDs[slotTeam][i];
            }
        }
    } else {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            src = &savedInMemRoster[team][i];
            dst = &inMemRoster[team][i];
            copyCharacterStats(dst, src);
            lineUpInfoStruct[team][i].rosterSlot = savedLineUpInfo[team][i].rosterSlot;
            lineUpInfoStruct[team][i].battingOrder = savedLineUpInfo[team][i].battingOrder;
            lineUpInfoStruct[team][i].fieldingPosition = savedLineUpInfo[team][i].fieldingPosition;
            lineUpInfoStruct[team][i].inLineup = savedLineUpInfo[team][i].inLineup;
            inMemRoster[team][i].stats.CharID = cssRosterCharIDs[team][i];
        }
    }
}

// .text:0x00008940 size:0x3B8 mapped:0x806479D4
void copyInfoToInMemRoster(void) {
    CharacterStats *dst;
    CharacterStats *src;
    s32 team;
    s32 i;
    E(s8, CHAR_ID) id;
#if VERSION >= VERSION_JP // the demos do not save handedness
    u16 handedness;
#endif

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            id = cursorPositions.roster.rosterCharID[team][i];
            src = &Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW];
            dst = &inMemRoster[team][i];
            copyCharacterStats(dst, src);
            lineUpInfoStruct[team][i].fieldingPosition = cursorPositions.roster.positionSwapMapping[team][i];
#if VERSION >= VERSION_JP // the demos have no saved handedness
            if (team == 0 && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                handedness = cssHandedness[g_Challenge.savedLineup[i].charID];
                dst->stats.FieldingArm = handedness / 2;
                dst->stats.BattingStance = handedness % 2;
            }
#endif
        }
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            ((MenuMatchInfo *)&g_MatchInfo)->rosterCharID[team][i] = cursorPositions.roster.rosterCharID[team][i];
        }
    }
    buildHighChemTeammates(0);
    buildHighChemTeammates(1);
}

// .text:0x0000893C size:0x4 mapped:0x806479D0
void fn_2_893C(void) {
    return;
}

// .text:0x000087A8 size:0x194 mapped:0x8064783C
void css_moveDifficultyCursor(void) {
    s32 oldCursor = menuCursors.cpuDifficulty;
    s32 port;

    if (gameSetUpStep.preventCursorMovement[0] != 0 || gameSetUpStep.preventCursorMovement[1] != 0) {
        return;
    }

    port = (s8)Static_Stats_Tables.playerNumberByPort[0];
    if (g_PadInput[port].rep & PAD_BUTTON_UP) {
        menuCursors.cpuDifficulty = oldCursor - 1;
        if (menuCursors.cpuDifficulty < 0) {
            menuCursors.cpuDifficulty = CSS_CPU_DIFFICULTY_COUNT - 1;
        }
        if (oldCursor != menuCursors.cpuDifficulty) {
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CURSOR_MOVE);
        }
        cursorSndFx(PAD_BUTTON_UP);
    } else if (g_PadInput[port].rep & PAD_BUTTON_DOWN) {
        menuCursors.cpuDifficulty = oldCursor + 1;
        if (menuCursors.cpuDifficulty == CSS_CPU_DIFFICULTY_COUNT) {
            menuCursors.cpuDifficulty = 0;
        }
        if (oldCursor != menuCursors.cpuDifficulty) {
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CURSOR_MOVE);
        }
        cursorSndFx(PAD_BUTTON_DOWN);
    } else if (g_PadInput[port].trg & PAD_BUTTON_B) {
        cssWork.cpuDifficultyStep = CSS_CPU_DIFFICULTY_STEP_FINISH;
        cssWork.cpuDifficultyMenuOpened = 0;
        cssWork.cpuDifficultyCancelled = 1;
        ((MenuMatchInfo *)&g_MatchInfo)->choosingCpuTeam = 1;
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CANCEL);
        cursorSndFx(PAD_BUTTON_B);
    } else if (g_PadInput[port].trg & PAD_BUTTON_A) {
        inningSetting.aiDifficulty = aiDifficultyOptions[oldCursor];
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CPU_DIFFICULTY_CONFIRM);
        cssWork.cpuDifficultyStep = CSS_CPU_DIFFICULTY_STEP_FINISH;
        cssWork.cpuDifficultyMenuOpened = 0;
        cssWork.cpuDifficultyCancelled = 0;
        cursorSndFx(PAD_BUTTON_A);
    }
}

// .text:0x00008794 size:0x14 mapped:0x80647828
s32 css_getTeamLineupIndex(s32 team, s32 index) {
    if (team != 0) {
        index += CSS_TEAM1_INDEX_OFFSET;
    }
    return index;
}

// .text:0x00008780 size:0x14 mapped:0x80647814
s32 css_getLastLineupIndex(s32 team) {
    if (team != 0) {
        return CSS_LINEUP_CURSOR_DONE + CSS_TEAM1_INDEX_OFFSET;
    }
    return CSS_LINEUP_CURSOR_DONE;
}

// .text:0x000086EC size:0x94 mapped:0x80647780
void css_reload(void) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && sceneTransition.done == 0) {
        changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_IN, (s8)challengeCaptainPortraits[g_Challenge.opponentCaptain]);
    }
    css_initCursorsAndGrid();
    cssResetRosterStruct();
    cssWork.leavingScreen = 0;
    menuControlVariables->currentState = CSS_STATE_CONTROL;
}

// .text:0x00007DDC size:0x910 mapped:0x80646E70
void css_initCursorsAndGrid(void) {
    u8 ports[4];
    s32 k;
    s32 j;
    s32 g;
    s32 i;
    s32 charID;
    E(s16, CHAR_ID) id;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        memset(Static_Stats_Tables.charOnCharacterGridSelected, 0, sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    }
    Static_Stats_Tables._48AD = 0;
    gameSetUpStep.screen = SET_UP_SCREEN_CHARACTER_SELECT;
    memset(ports, 0xFF, sizeof(ports));
    if (menuControlVariables->previousScreen == MENU_SCREEN_CAPTAIN_SELECT) {
        gameSetUpStep.portCaptainSlot[0] = 0;
        gameSetUpStep.portCaptainSlot[1] = 1;
    } else {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            gameSetUpStep.portCaptainSlot[0] = 1;
        } else {
            gameSetUpStep.portCaptainSlot[0] = 0;
        }
        gameSetUpStep.portCaptainSlot[1] = 1;
    }
    memset(ports, 0, sizeof(ports));
    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        ports[Static_Stats_Tables.playerNumberByPort[0]] = 1;
        if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
            ports[1] = 2;
        } else {
            ports[0] = 2;
        }
    } else {
        ports[Static_Stats_Tables.playerNumberByPort[1]] = 1;
        ports[Static_Stats_Tables.playerNumberByPort[0]] = 1;
    }
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        charGrid_initValues(ports[0], ports[1], ports[2], ports[3], 0, 1);
    } else {
        charGrid_initValues(ports[0], ports[1], ports[2], ports[3], 0, 0);
    }
    css_startMenuHeader();
    Static_Stats_Tables.sceneAlive = 0xFF;
    if (menuControlVariables->previousScreen != MENU_SCREEN_TEAM_MANAGEMENT && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        cssWork.lineupCursor[0] = CSS_LINEUP_CURSOR_RANDOM;
        cssWork.lineupCursor[1] = CSS_LINEUP_CURSOR_RANDOM;
    } else {
        cssWork.lineupCursor[0] = CSS_LINEUP_CURSOR_DONE;
        cssWork.lineupCursor[1] = CSS_LINEUP_CURSOR_DONE;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
            if ((s8)g_Challenge.characters[charID].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                Static_Stats_Tables.charOnCharacterGridSelected[charID] = FALSE;
                charGrid_setSlotTeam(0, charID, FALSE);
            } else {
                Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
                id = getCharacterVariant(charID, 0);
                if (id != CHAR_ID_NONE && (s8)g_Challenge.characters[id].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                    charGrid_setSlotTeam(0, charID, FALSE);
                } else {
                    charGrid_setSlotTeam(0, charID, TRUE);
                }
            }
        }
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[0][k]] = TRUE;
            charGrid_setSlotTeam(0, cursorPositions.roster.rosterCharID[0][k], TRUE);
            if (setVariantsSelected(0, cursorPositions.roster.rosterCharID[0][k], 2)) {
                for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
                    for (g = 0; g < CSS_VARIANTS_PER_GROUP; g++) {
                        if (cursorPositions.roster.rosterCharID[0][k] == variantPairs[i][g]) {
                            for (charID = 0; charID < CSS_VARIANTS_PER_GROUP; charID++) {
                                if (variantPairs[i][charID] == CHAR_ID_NONE) {
                                    goto next;
                                }
                                Static_Stats_Tables.charOnCharacterGridSelected[variantPairs[i][charID]] = TRUE;
                            }
                        }
                    }
                }
            }
        next:; // goto: leaves all three loops; an inline that returns does not match
        }
        cssWork.rosterComplete[0] = TRUE;
    } else {
        css_markLockedCharacters();
        for (g = 0; g < TEAMS_PER_GAME; g++) {
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (cursorPositions.roster.rosterCharID[g][j] != CHAR_ID_NONE) {
                    Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[g][j]] = TRUE;
                    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g != 0) {
                        if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
                            charGrid_setSlotTeam(1, cursorPositions.roster.rosterCharID[g][j], TRUE);
                        } else {
                            charGrid_setSlotTeam(0, cursorPositions.roster.rosterCharID[g][j], TRUE);
                        }
                    } else {
                        charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[g], cursorPositions.roster.rosterCharID[g][j], TRUE);
                    }
                    setVariantsSelected(g, cursorPositions.roster.rosterCharID[g][j], TRUE);
                }
            }
        }
    }
    for (i = 0; i < 2; i++) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && i != 0) {
            charSelectStruct.markerVariant[Static_Stats_Tables.playerNumberByPort[i]] = 1;
        } else {
            charSelectStruct.markerVariant[Static_Stats_Tables.playerNumberByPort[i]] = 0;
        }
        if (i != 0) {
            menuCursors.grid[i] = 9;
        } else {
            menuCursors.grid[i] = 0;
        }
        if (Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[i]] != 0) {
            for (k = 0; k < 32; k++) {
                if (Static_Stats_Tables.charOnCharacterGridSelected[characterIconsOnCSS[k]] == 0 && characterIconsOnCSS[k] != 0xFF) {
                    menuCursors.grid[i] = characterIconsOnCSS[k];
                    break;
                }
            }
        }
        switch (Static_Stats_Tables.playerNumberByPort[i]) {
        case 0:
            charGrid_setCursors(1, menuCursors.grid[i], -1, -1, -1, 0);
            break;
        case 1:
            charGrid_setCursors(1, -1, menuCursors.grid[i], -1, -1, 0);
            break;
        case 2:
            charGrid_setCursors(1, -1, -1, menuCursors.grid[i], -1, 0);
            break;
        case 3:
            charGrid_setCursors(1, -1, -1, -1, menuCursors.grid[i], 0);
            break;
        }
    }
    if (menuControlVariables->previousScreen == MENU_SCREEN_CAPTAIN_SELECT) {
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LOAD_FROM_CAPTAIN_SELECT);
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LOAD_FROM_CAPTAIN_SELECT);
    } else if (menuControlVariables->previousScreen != MENU_SCREEN_TEAM_MANAGEMENT && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LOAD_FROM_CAPTAIN_SELECT);
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LOAD_FROM_CAPTAIN_SELECT);
    } else {
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LOAD);
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LOAD);
    }
    gameSetUpStep.screen = SET_UP_SCREEN_CHARACTER_SELECT;
}

// .text:0x00007D44 size:0x98 mapped:0x80646DD8
void css_hideCaptainModels(void) {
    if (menuControlVariables->previousScreen == MENU_SCREEN_CAPTAIN_SELECT) {
        memset(&capSelectState, 0, sizeof(capSelectState));
    }
    Static_Stats_Tables.captainModelSource = 1;
    capSelectState.modelSlotCount = 4;
    captainSelect_setModelVisible(0, 0);
    captainSelect_setModelVisible(1, 0);
    captainSelect_setModelVisible(2, 0);
    captainSelect_setModelVisible(3, 0);
}

// .text:0x00007504 size:0x840 mapped:0x80646598
void cssResetRosterStruct(void) {
    s32 freeCount = 0;
    s32 i;
    s32 id;
    s32 team;
    s32 j;
#if VERSION >= VERSION_JP // the demos do not check the saved positions
    u8 keep = 0;
    u8 positionsValid;
#endif
    s32 captain;

    mbSubfuncWork.randomFillMode = 0;
    mbSubfuncWork.prevRandomFillMode = 0xFF;
    cssWork.swapSourceSlot[1] = FIELDING_POSITION_NONE;
    cssWork.swapSourceSlot[0] = FIELDING_POSITION_NONE;
    cssWork.readyAfterLineupEdit[1] = FALSE;
    cssWork.readyAfterLineupEdit[0] = FALSE;
    if (menuControlVariables->previousScreen != MENU_SCREEN_CAPTAIN_SELECT) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            capSelectState.teamConfirmed[0] = TRUE;
            capSelectState.teamConfirmed[1] = TRUE;
        } else {
            capSelectState.teamConfirmed[1] = FALSE;
            capSelectState.teamConfirmed[0] = FALSE;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            for (team = 0; team < TEAMS_PER_GAME; team++) {
                if (team == 0) {
                    captain = g_Challenge.captainCharID;
#if VERSION >= VERSION_JP // the demos don't check that the saved positions differ
                    positionsValid = 1;
                    for (i = 1; i < PLAYERS_PER_TEAM; i++) {
                        if (g_Challenge.savedLineup[0].signedFieldingPosition == g_Challenge.savedLineup[i].signedFieldingPosition) {
                            positionsValid = 0;
                        }
                    }
                    keep = positionsValid;
#endif
                } else {
                    captain = g_Challenge.signedOpponentCaptainCharID;
                }
                for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                    id = cursorPositions.roster.rosterCharID[team][j];
                    if (team == 0 && g_TeamManagement.challengeLoadingNormalMatchInd == 0) {
                        cursorPositions.roster.signedPositionSwapMapping[team][j] = g_Challenge.savedLineup[j].signedFieldingPosition;
#if VERSION >= VERSION_JP // the demos do not check the saved positions
                    } else if (team == 0 && keep) {
                        cursorPositions.roster.signedPositionSwapMapping[team][j] = g_Challenge.savedLineup[j].signedFieldingPosition;
#endif
                    } else {
                        cursorPositions.roster.signedPositionSwapMapping[team][j] = j;
                    }
                    cursorPositions.roster.chemWCaptain[team][j] = Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
                }
            }
#if VERSION >= VERSION_JP // the demos have no saved handedness
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                cssHandedness[i] = Static_Stats_Tables.characterStats[i / CHAR_STATS_PER_ROW][i % CHAR_STATS_PER_ROW].stats.BattingStance + Static_Stats_Tables.characterStats[i / CHAR_STATS_PER_ROW][i % CHAR_STATS_PER_ROW].stats.FieldingArm * 2;
            }
            if (menuControlVariables->previousScreen != MENU_SCREEN_TEAM_MANAGEMENT && g_TeamManagement.challengeLoadingNormalMatchInd == 0) {
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    cssHandedness[g_Challenge.savedLineup[i].charID] = g_Challenge.savedLineup[i].handedness;
                }
            }
#endif
        }
    } else {
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                cursorPositions.roster.signedPositionSwapMapping[team][i] = i;
                cursorPositions.roster.rosterSpotFilledInd[team][i] = FALSE;
                cursorPositions.roster.chemWCaptain[team][i] = 0;
                if (i != 0) {
                    cursorPositions.roster.rosterCharID[team][i] = CHAR_ID_NONE;
                }
            }
        }
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            teamLogoDetermination(team);
        }
    }
    Static_Stats_Tables.screenVisited[2] = 1;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            if (Static_Stats_Tables.charOnCharacterGridSelected[i] == 0) {
                freeCount++;
            }
        }
        if (freeCount == 0) {
            cssWork.challengeRosterLocked = TRUE;
            cssWork.rosterComplete[0] = TRUE;
            cssWork.lineupCursor[0] = CSS_LINEUP_CURSOR_DONE;
        } else {
            cssWork.challengeRosterLocked = FALSE;
        }
    }
}

// .text:0x00006D3C size:0x7C8 mapped:0x80645DD0
void css_loadScreen(void) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_MatchInfo.challengeHeaderStarted == 0) {
        if (cssWork.challengeMusicRestarted == FALSE) {
            if (cssWork.challengeMusicStep == CSS_CHALLENGE_MUSIC_STEP_LOAD) {
                startAudioFileLoaderTask(0x25, pushCharacterSelectSoundGroup);
                cssWork.challengeMusicStep = CSS_CHALLENGE_MUSIC_STEP_WAIT_LOAD;
                return;
            }
            if (cssWork.challengeMusicStep == CSS_CHALLENGE_MUSIC_STEP_WAIT_LOAD) {
                if (currentDrawingItem->state == 0) {
                    return;
                }
                currentDrawingItem->state = 0;
                resetMenuMusic();
                insertSceneTask(startMenuMusic, 0x1000);
                cssWork.challengeMusicStep = CSS_CHALLENGE_MUSIC_STEP_LOAD;
            }
        }
        cssWork.challengeMusicRestarted = TRUE;
        if (cssWork.challengeFileLoadDone[0] == FALSE && loadTestTextFile() != 0) {
            return;
        }
        cssWork.challengeFileLoadDone[0] = TRUE;
        if (cssWork.challengeFileLoadDone[1] == FALSE && loadUIContainer(MenuCommonTexFiles_text0323C, MENU_UI_TAG_COMMON_TEXTURES) == 0) {
            return;
        }
        cssWork.challengeFileLoadDone[1] = TRUE;
        if (cssWork.challengeFileLoadDone[2] == FALSE && loadUIContainer(HelpAndOptionsTextFiles_characterSelect, MENU_UI_TAG_HELP_TEXT) == 0) {
            return;
        }
        cssWork.challengeFileLoadDone[2] = TRUE;
        if (cssWork.challengeFileLoadDone[3] == FALSE && loadUIContainer(TeamLogoFiles_characterSelect, MENU_UI_TAG_TEAM_LOGOS) == 0) {
            return;
        }
        cssWork.challengeFileLoadDone[3] = TRUE;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_Challenge.resumeSavedTeams != FALSE) {
        g_Challenge.resumeSavedTeams = FALSE;
        g_TeamManagement.challengeLoadingNormalMatchInd = TRUE;
        if (superstarUnlocked[UNLOCK_CHALLENGE_DIFFICULTY_CLEARED] != 0) {
            g_TeamManagement.scoutFlagHelpOpen = 0;
        } else {
            g_TeamManagement.scoutFlagHelpOpen = 1;
        }
        css_applyChallengeOpponentPreset();
#if VERSION < VERSION_JP // both teams come from presets in the demos
        assignFieldingPositions(0);
#endif
        assignFieldingPositions(1);
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_Challenge.resumeSavedTeams == FALSE) {
        if (g_Challenge.captainCharID == CHAR_ID_BOWSER && g_Challenge.finalBowserMatch != 0) {
            css_loadMarioOpponentRoster();
        } else {
            css_loadChallengeOpponentRoster();
        }
        css_loadChallengeSavedLineup();
        g_TeamManagement.challengeLoadingNormalMatchInd = FALSE;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        setPortOfEachPlayer();
    }
    startTeamPanelTasks();
    menuControlVariables->currentState = CSS_STATE_RELOAD;
}

// .text:0x00006AF4 size:0x248 mapped:0x80645B88
void css_loadChallengeOpponentRoster(void) {
    s32 i;
    u8 captainIndex;
    E(u8, CHAR_ID) id;

    for (i = 0; i < (s32)ARRAY_COUNT(Static_Stats_Tables.challengeRosters); i++) {
        if (g_Challenge.signedOpponentCaptainCharID == captainIDOrderedOnCapSS[i]) {
            captainIndex = i;
            break;
        }
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        id = Static_Stats_Tables.challengeRosters[captainIndex].presets[0].charID[i];
        cursorPositions.roster.rosterCharID[1][i] = Static_Stats_Tables.characterStats[(u8)(id / CHAR_STATS_PER_ROW)][(u8)(id % CHAR_STATS_PER_ROW)].stats.CharID;
        lineUpInfoStruct[1][i].rosterSlot = i;
        lineUpInfoStruct[1][i].fieldingPosition = i;
        lineUpInfoStruct[1][i].battingOrder = i;
        cursorPositions.roster.rosterSpotFilledInd[1][i] = TRUE;
    }
    Static_Stats_Tables.captainSelectedID[0] = g_Challenge.captainCharID;
    Static_Stats_Tables.captainSelectedID[1] = g_Challenge.signedOpponentCaptainCharID;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if ((s8)g_Challenge.characters[cursorPositions.roster.rosterCharID[1][i]].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
            cursorPositions.roster.rosterCharID[1][i] = DEMO_VALUE(CHAR_ID_NONE, NUM_CHOOSABLE_CHARACTERS);
        }
    }
}

// .text:0x00006884 size:0x270 mapped:0x80645918
void css_loadChallengeSavedLineup(void) {
    s32 i;
    s32 variant;
    s8 group;
    E(s16, CHAR_ID) id;
    E(u8, CHAR_ID) charID;

    for (i = 0; i < (s32)ARRAY_COUNT(g_Challenge.savedLineup); i++) {
        id = g_Challenge.savedLineup[i].charID;
        charID = id;

        cursorPositions.roster.rosterCharID[0][i] = id;
        lineUpInfoStruct[0][i].battingOrder = g_Challenge.savedLineup[i].battingOrder;
        lineUpInfoStruct[0][i].rosterSlot = i;
        cursorPositions.roster.rosterSpotFilledInd[0][i] = TRUE;
        lineUpInfoStruct[0][i].fieldingPosition = i;
        Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;

        group = css_findVariantGroupOnRoster(charID);
        if (group != -1) {
            for (variant = 0; variant < (s32)ARRAY_COUNT(variantPairs[0]); variant++) {
                if (variantPairs[group][variant] != CHAR_ID_NONE) {
                    Static_Stats_Tables.charOnCharacterGridSelected[variantPairs[group][variant]] = TRUE;
                }
            }
        }
    }
}

// .text:0x00006784 size:0x100 mapped:0x80645818
void css_loadMarioOpponentRoster(void) {
    s32 i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (i == 0) {
            Static_Stats_Tables.captainSelectedID[1] = CHAR_ID_MARIO;
            cursorPositions.roster.rosterCharID[1][0] = Static_Stats_Tables.captainSelectedID[1];
            cursorPositions.roster.rosterSpotFilledInd[1][0] = TRUE;
            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[1][0]] = TRUE;
        } else {
            E(u8, CHAR_ID) picked;
            E(u8, BOOL) found;

            do {
                s32 earlier;

                found = FALSE;
                picked = marioOpponentCharIDs[(s16)randRangeInclusive(0, ARRAY_COUNT(marioOpponentCharIDs) - 1)];
                for (earlier = 0; earlier < i; earlier++) {
                    if (cursorPositions.roster.rosterCharID[1][earlier] == picked) {
                        found = TRUE;
                    }
                }
            } while (found);

            cursorPositions.roster.rosterCharID[1][i] = picked;
            Static_Stats_Tables.charOnCharacterGridSelected[picked] = TRUE;
            cursorPositions.roster.rosterSpotFilledInd[1][i] = TRUE;
        }

        lineUpInfoStruct[1][i].rosterSlot = i;
        lineUpInfoStruct[1][i].fieldingPosition = i;
        lineUpInfoStruct[1][i].battingOrder = i;
    }
}

// .text:0x00006608 size:0x17C mapped:0x8064569C
void characterSelectScreenControlable(void) {
    s32 i;

    if (cssWork.lineupEditMode[0] != 0) {
        css_updateLineupEditor(0);
    } else if (cssWork.lineupEditMode[1] != 0 && capSelectState.teamConfirmed[0] != 0 &&
               g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        css_updateLineupEditor(0);
    } else {
        characterSelectControls(0);
    }

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
        if (cssWork.lineupEditMode[1] != 0) {
            css_updateLineupEditor(1);
        } else {
            characterSelectControls(1);
        }
    }

    if (cssWork.leavingScreen != 0) {
        ((MenuMatchInfo *)&g_MatchInfo)->_08[1] = 0;
        ((MenuMatchInfo *)&g_MatchInfo)->_08[0] = 0;
        capSelectState.fillRosterWithCaptain[1] = 0;
        capSelectState.fillRosterWithCaptain[0] = 0;

        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            *(u32 *)&cssWork = CSS_LINEUP_CURSOR_DONE;
            gameSetUpStep.portCaptainSlot[0] = 0;
        }

        for (i = 0; i < 2; i++) {
            if (cssWork.lineupEditMode[i] != 0) {
                updateCharacterSelectProcessCode(i, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_EXIT);
                cssWork.lineupEditMode[i] = FALSE;
            } else {
                updateCharacterSelectProcessCode(i, CHAR_SELECT_PROCESS_CSS_EXIT);
            }
        }
    }
}

// .text:0x00006484 size:0x184 mapped:0x80645518
void cssSelectCPUDifficulty(void) {
    switch (cssWork.cpuDifficultyStep) {
    case CSS_CPU_DIFFICULTY_STEP_OPEN:
        if (gameSetUpStep.currentCharacterSelectProcess[0] != 0 && gameSetUpStep.currentCharacterSelectProcess[1] != 0) {
            return;
        }
        if (cssWork.cpuDifficultyMenuOpened == 0) {
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CPU_DIFFICULTY_OPEN);
            cssWork.cpuDifficultyMenuOpened = 1;
        }
        cssWork.cpuDifficultyStep = CSS_CPU_DIFFICULTY_STEP_INPUT;
        break;
    case CSS_CPU_DIFFICULTY_STEP_INPUT:
        if (gameSetUpStep.currentCharacterSelectProcess[0] != 0 && gameSetUpStep.currentCharacterSelectProcess[1] != 0) {
            return;
        }
        css_moveDifficultyCursor();
        break;
    case CSS_CPU_DIFFICULTY_STEP_FINISH:
        if (gameSetUpStep.currentCharacterSelectProcess[0] != 0 && gameSetUpStep.currentCharacterSelectProcess[1] != 0) {
            return;
        }
        Static_Stats_Tables.sceneAlive = 1;
        if (cssWork.cpuDifficultyCancelled == 0) {
            cssWork.returnToCaptainSelect = FALSE;
            captainLoadFlags.leaving = 1;
            menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LEAVE);
            updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LEAVE);
        } else {
            updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_UNREADY);
            menuControlVariables->currentState = CSS_STATE_CONTROL;
        }
        cssWork.cpuDifficultyCancelled = 0;
        cssWork.cpuDifficultyStep = CSS_CPU_DIFFICULTY_STEP_OPEN;
        break;
    }
}

// .text:0x000061A0 size:0x2E4 mapped:0x80645234
void cssChangeScreens(void) {
    s32 i;
    s32 team;
    s32 j;

    if (noActiveProcessInd() == 0) {
        return;
    }
    if (cssWork.returnToCaptainSelect == 0) {
        if (charGrid_close(0) == 0) {
            gameSetUpStep.preventCursorMovement[1] = 1;
            gameSetUpStep.preventCursorMovement[0] = 1;
            return;
        }
    } else {
        if (charGrid_close(2) == 0) {
            gameSetUpStep.preventCursorMovement[1] = 1;
            gameSetUpStep.preventCursorMovement[0] = 1;
            return;
        }
    }
    if ((s8)cssWork.exitDelayTimer > 0) {
        cssWork.exitDelayTimer--;
        return;
    }
    gameSetUpStep.preventCursorMovement[1] = 0;
    gameSetUpStep.preventCursorMovement[0] = 0;
    if (cssWork.returnToCaptainSelect == 0) {
        if (g_TeamManagement.loadMatchRelInd != 0) {
            clearModelState();
            Static_Stats_Tables._48AD = 1;
            gameSetUpStep.screen = SET_UP_SCREEN_NONE;
            memset(gameSetUpStep.stepFlags[0], 0, sizeof(gameSetUpStep.stepFlags[0]));
            Static_Stats_Tables.captainModelSource = 3;
            stopMenuMusic();
            popAllButCommonSoundGroup();
            unregisterUIContainer(MENU_UI_TAG_TEAM_LOGOS);
            unregisterUIContainer(MENU_UI_TAG_OPTIONS_TEXT);
            unregisterUIContainer(MENU_UI_TAG_HELP_TEXT);
            unregisterUIContainer(MENU_UI_TAG_COMMON_TEXTURES);
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            menuNumber.removeNow = 1;
            g_TeamManagement.loadMatchRelInd = 0;
            changeScreenVariables(MENU_SCREEN_EXIT);
        } else {
            for (i = 0; i < ARRAY_COUNT(cssWork.challengeFileLoadDone); i++) {
                cssWork.challengeFileLoadDone[i] = 0;
            }
            cssWork.challengeMusicRestarted = 0;
            copyInfoToInMemRoster();
            css_sortBothChemistryOrders();
            gameSetUpStep.screen = SET_UP_SCREEN_NONE;
            memset(gameSetUpStep.stepFlags[0], 0, sizeof(gameSetUpStep.stepFlags[0]));
            Static_Stats_Tables.removeTeamPanels = 1;
            changeScreenVariables(MENU_SCREEN_TEAM_MANAGEMENT);
            for (i = 1; i < PLAYERS_PER_TEAM; i++) {
                fn_80021AC0(0, i);
                fn_80021AC0(1, i);
            }
        }
    } else {
        if (menuNumber.closing != 0) {
            return;
        }
        cssWork.onCharacterGrid[1] = FALSE;
        cssWork.onCharacterGrid[0] = FALSE;
        cssWork.rosterComplete[1] = FALSE;
        cssWork.rosterComplete[0] = FALSE;
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                cursorPositions.roster.rosterSpotFilledInd[team][j] = FALSE;
            }
        }
        changeScreenVariables(MENU_SCREEN_CAPTAIN_SELECT);
        menuControlVariables->previousState = 0;
    }
    setMemoryStackLo(Static_Stats_Tables.captainSelectStackLo);
    Static_Stats_Tables.captainModelSource = 3;
    Static_Stats_Tables.sceneAlive = 0;
    Static_Stats_Tables._48AD = 1;
}

// .text:0x00006138 size:0x68 mapped:0x806451CC
void css_leaveScreen(void) {
    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LEAVE);
    updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LEAVE);
    cssWork.bothTeamsConfirmed = 0;
    cssWork.returnToCaptainSelect = FALSE;
    captainLoadFlags.leaving = 1;
    menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
}

// .text:0x000060D4 size:0x64 mapped:0x80645168
s32 css_getCaptainID(u8 port) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        return Static_Stats_Tables.captainSelectedID[port];
    }
    if (port != 0) {
        return Static_Stats_Tables.captainSelectedID[port];
    }
    return Static_Stats_Tables.captainSelectedID[port];
}

// .text:0x00006098 size:0x3C mapped:0x8064512C
void css_setLineupCursorDone(u8 port) {
    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_TO_DONE);
}

// .text:0x00005F80 size:0x118 mapped:0x80645014
void css_rosterFromLineup(void) {
    s32 team;
    s32 player;
    s32 other;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            for (other = 0; other < PLAYERS_PER_TEAM; other++) {
                if (lineUpInfoStruct[team][player].fieldingPosition == lineUpInfoStruct[team][other].fieldingPosition) {
                    cursorPositions.roster.rosterCharID[team][player] = inMemRoster[team][other].stats.CharID;
                }
            }
            cursorPositions.roster.positionSwapMapping[team][player] = player;
        }
    }
}

// .text:0x000057F0 size:0x790 mapped:0x80644884
void css_moveLineupCursor(u8 port, u16 held, u16 trg, u16 rep) {
    cssWork.lineupCursorPrev[port] = cssWork.lineupCursor[port];
    if ((rep & PAD_BUTTON_UP) || (trg & PAD_BUTTON_UP)) {
        if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
            if (cssWork.rosterComplete[port] != 0) {
                cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH);
            } else {
                cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
            switch (cssWork.lineupCursor[port]) {
            case FIELDING_POSITION_PITCHER:
                cssWork.lineupCursor[port] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_CATCHER:
                cssWork.lineupCursor[port] = FIELDING_POSITION_PITCHER;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_RANDOM;
                } else if (cssWork.rosterComplete[port] != 0) {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                } else {
                    cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
                }
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CATCHER;
                break;
            }
            if (cssWork.lineupCursorPrev[port] != cssWork.lineupCursor[port]) {
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if ((rep & PAD_BUTTON_DOWN) || (trg & PAD_BUTTON_DOWN)) {
        if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_RANDOM;
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH);
            } else {
                cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
            cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
            switch (cssWork.lineupCursor[port]) {
            case FIELDING_POSITION_PITCHER:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CATCHER;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                    if (cssWork.rosterComplete[port] != 0) {
                        cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                    } else {
                        cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_RANDOM;
                    }
                } else if (cssWork.rosterComplete[port] != 0) {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                } else {
                    cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                }
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_PITCHER;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[port] = FIELDING_POSITION_PITCHER;
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
                break;
            case FIELDING_POSITION_CATCHER:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CENTER_FIELD;
                break;
            }
            if (cssWork.lineupCursorPrev[port] != cssWork.lineupCursor[port]) {
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if ((rep & PAD_BUTTON_LEFT) || (trg & PAD_BUTTON_LEFT)) {
        if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[port] = FIELDING_POSITION_PITCHER;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
            cssWork.lineupCursor[port] = FIELDING_POSITION_CATCHER;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
            switch (cssWork.lineupCursor[port]) {
            case FIELDING_POSITION_PITCHER:
                cssWork.lineupCursor[port] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_CATCHER:
                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_RANDOM;
                } else if (cssWork.rosterComplete[port] == 0) {
                    return;
                } else {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                }
                break;
            case FIELDING_POSITION_FIRST_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_SECOND_BASE;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
                break;
            case CSS_LINEUP_CURSOR_RANDOM:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CATCHER;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[port] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                break;
            }
            if (cssWork.lineupCursorPrev[port] != cssWork.lineupCursor[port]) {
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if ((rep & PAD_BUTTON_RIGHT) || (trg & PAD_BUTTON_RIGHT)) {
        if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[port] = FIELDING_POSITION_PITCHER;
            updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (cssWork.lineupCursor[port] == CSS_LINEUP_CURSOR_RANDOM) {
            if (cssWork.rosterComplete[port] != 0) {
                cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH);
            } else {
                cssWork.lineupCursor[port] = FIELDING_POSITION_CATCHER;
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
            switch (cssWork.lineupCursor[port]) {
            case FIELDING_POSITION_PITCHER:
                if (cssWork.rosterComplete[port] != 0) {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH);
                } else {
                    cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
                    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
                }
                break;
            case FIELDING_POSITION_CATCHER:
                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_RANDOM;
                } else if (cssWork.rosterComplete[port] == 0) {
                    return;
                } else {
                    cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
                }
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[port] = FIELDING_POSITION_SECOND_BASE;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                cssWork.lineupCursor[port] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[port] = FIELDING_POSITION_FIRST_BASE;
                break;
            }
            if (cssWork.lineupCursorPrev[port] != cssWork.lineupCursor[port]) {
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    }
}

// .text:0x000057E8 size:0x8 mapped:0x8064487C
s32 fn_2_57E8(s32 unused, s32 value) {
    return (s8)value;
}

// .text:0x00005444 size:0x3A4 mapped:0x806444D8
void css_confirmTeam(u8 port) {
    s32 i;

    cssWork._3D[port] = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            g_Challenge.savedLineup[i].charID = inMemRoster[0][i].stats.CharID = cursorPositions.roster.rosterCharID[0][i];
            g_Challenge.savedLineup[i].battingOrder = i;
            g_Challenge.savedLineup[i].signedFieldingPosition = lineUpInfoStruct[0][i].fieldingPosition = cursorPositions.roster.signedPositionSwapMapping[0][i];
        }
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LEAVE);
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LEAVE);
        cssWork.returnToCaptainSelect = FALSE;
        captainLoadFlags.leaving = 1;
        menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && capSelectState.teamConfirmed[0] != 0) {
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_READY);
        Static_Stats_Tables.sceneAlive = 0xFF;
#if VERSION >= VERSION_JP
        cssWork.exitDelayTimer = CSS_CONFIRM_WAIT_FRAMES;
        menuControlVariables->currentState = CSS_STATE_CPU_DIFFICULTY_WAIT;
#else // the demos don't ask for the CPU's difficulty
        cssWork.bothTeamsConfirmed = 1;
        cssWork.exitDelayTimer = CSS_CONFIRM_WAIT_FRAMES;
        menuControlVariables->currentState = CSS_STATE_LEAVE_WAIT;
#endif
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        css_startCpuTeamSelect();
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_READY);
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
        capSelectState.teamConfirmed[port] = TRUE;
        updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_READY);
        if (capSelectState.teamConfirmed[0] != 0 && capSelectState.teamConfirmed[1] != 0) {
            cssWork.bothTeamsConfirmed = 1;
            cssWork.exitDelayTimer = CSS_CONFIRM_WAIT_FRAMES;
            menuControlVariables->currentState = CSS_STATE_LEAVE_WAIT;
        }
    }
}

// .text:0x000052CC size:0x178 mapped:0x80644360
void css_startCpuTeamSelect(void) {
    s32 i;

    capSelectState.teamConfirmed[0] = TRUE;
    gameSetUpStep.portCaptainSlot[0] = 1;
    cssWork.lineupCursor[gameSetUpStep.portCaptainSlot[0]] = CSS_LINEUP_CURSOR_RANDOM;
    ((MenuMatchInfo *)&g_MatchInfo)->choosingCpuTeam = 1;
    if (Static_Stats_Tables.charOnCharacterGridSelected[menuCursors.grid[1]] != 0) {
        for (i = 0; i < 32; i++) {
            if (Static_Stats_Tables.charOnCharacterGridSelected[characterIconsOnCSS[i]] == 0) {
                menuCursors.grid[1] = characterIconsOnCSS[i];
                break;
            }
        }
    }
    switch (Static_Stats_Tables.playerNumberByPort[1]) {
    case 0:
        charGrid_setCursors(1, menuCursors.grid[1], -1, -1, -1, 0);
        break;
    case 1:
        charGrid_setCursors(1, -1, menuCursors.grid[1], -1, -1, 0);
        break;
    case 2:
        charGrid_setCursors(1, -1, -1, menuCursors.grid[1], -1, 0);
        break;
    case 3:
        charGrid_setCursors(1, -1, -1, -1, menuCursors.grid[1], 0);
        break;
    }
}

// .text:0x00005184 size:0x148 mapped:0x80644218
void css_randomFillOrClearRoster(u8 port) {
    s32 i;

    cssWork._3D[port] = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return;
    }
    if (cssWork.rosterComplete[port] == 0) {
        cssRandomFillRoster(port);
        cssWork.lineupCursor[port] = CSS_LINEUP_CURSOR_DONE;
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (Static_Stats_Tables.captainSelectedID[port] != cursorPositions.roster.rosterCharID[port][i]) {
            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][i]] = FALSE;
            charGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[port], cursorPositions.roster.rosterCharID[port][i], FALSE);
            setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][i], FALSE);
            cursorPositions.roster.rosterCharID[port][i] = CHAR_ID_NONE;
            cursorPositions.roster.rosterSpotFilledInd[port][i] = FALSE;
            cursorPositions.roster.chemWCaptain[port][i] = 0;
        }
    }
    cssWork.rosterComplete[port] = FALSE;
    cssWork.randomFillAfterClear[port] = TRUE;
    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_CLEAR_ROSTER);
}

// .text:0x00004970 size:0x814 mapped:0x80643A04
void css_removeCharacterAtCursor(u8 port, s32 captain) {
    s32 i;
    s32 row;
    s32 variant;
    s32 k;
    s32 slot;
    s32 cursor;
    s8 charID;
    E(u8, BOOL) inUse = FALSE;
    s8 group = 0;

    cursor = cssWork.lineupCursor[port];
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.signedPositionSwapMapping[port][i] == cursor) {
            slot = i;
        }
    }
    charID = cursorPositions.roster.rosterCharID[port][slot];
    if (charID == captain) {
        cssWork.lineupCursor[port]--;
        if (cssWork.lineupCursor[port] < 0) {
            cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
        }
    } else {
        if (cssWork.rosterComplete[port] == 0 && cssWork._3D[port] == 0) {
            cssWork.lineupCursorPrev[port] = cursor;
            cssWork.lineupCursor[port]--;
            if (cssWork.lineupCursor[port] < 0) {
                cssWork.lineupCursor[port] = FIELDING_POSITION_RIGHT_FIELD;
            }
            if (charID != -1 && charID != NUM_CHOOSABLE_CHARACTERS) {
            css_takeSlotCharacter(slot, port);
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
                setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
                Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][slot]] = FALSE;
            } else if (setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], 2)) {
                for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
                    for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                        if (cursorPositions.roster.rosterCharID[port][slot] == variantPairs[row][variant]) {
                            group = row;
                            goto found;
                        }
                    }
                }
            found: // goto: leaves both loops; an inline search does not match
                for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                    for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                        if (cursorPositions.roster.rosterCharID[port][k] == variantPairs[group][variant] && variantPairs[group][variant] != CHAR_ID_NONE &&
                            cursorPositions.roster.rosterCharID[port][k] != cursorPositions.roster.rosterCharID[port][slot]) {
                            inUse = TRUE;
                        }
                    }
                }
                if (!inUse) {
                    charGrid_setSlotTeam(port, getCharacterVariant(cursorPositions.roster.rosterCharID[port][slot], 0), FALSE);
                    Static_Stats_Tables.charOnCharacterGridSelected[getCharacterVariant(cursorPositions.roster.rosterCharID[port][slot], 0)] = FALSE;
                }
            } else {
                charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
                Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][slot]] = FALSE;
            }
                cursorPositions.roster.chemWCaptain[port][slot] = 0;
                cursorPositions.roster.rosterCharID[port][slot] = CHAR_ID_NONE;
                cursorPositions.roster.rosterSpotFilledInd[port][slot] = FALSE;
            }
        } else {
        css_takeSlotCharacter(slot, port);
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
            setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][slot]] = FALSE;
        } else if (setVariantsSelected(port, cursorPositions.roster.rosterCharID[port][slot], 2)) {
            for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
                for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                    if (cursorPositions.roster.rosterCharID[port][slot] == variantPairs[row][variant]) {
                        group = row;
                        goto found2;
                    }
                }
            }
        found2: // goto: as above
            for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                for (variant = 0; variant < CSS_VARIANTS_PER_GROUP; variant++) {
                    if (cursorPositions.roster.rosterCharID[port][k] == variantPairs[group][variant] && variantPairs[group][variant] != CHAR_ID_NONE &&
                        cursorPositions.roster.rosterCharID[port][k] != cursorPositions.roster.rosterCharID[port][slot]) {
                        inUse = TRUE;
                    }
                }
            }
            if (!inUse) {
                charGrid_setSlotTeam(port, getCharacterVariant(cursorPositions.roster.rosterCharID[port][slot], 0), FALSE);
                Static_Stats_Tables.charOnCharacterGridSelected[getCharacterVariant(cursorPositions.roster.rosterCharID[port][slot], 0)] = FALSE;
            }
        } else {
            charGrid_setSlotTeam(port, cursorPositions.roster.rosterCharID[port][slot], FALSE);
            Static_Stats_Tables.charOnCharacterGridSelected[cursorPositions.roster.rosterCharID[port][slot]] = FALSE;
        }
            cursorPositions.roster.chemWCaptain[port][slot] = 0;
            cssWork._3D[port] = 0;
            cursorPositions.roster.rosterCharID[port][slot] = CHAR_ID_NONE;
            cursorPositions.roster.rosterSpotFilledInd[port][slot] = FALSE;
        }
        cssWork.rosterComplete[port] = FALSE;
    }
    updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CSS_REMOVE_CHARACTER);
}

// .text:0x00003624 size:0x134C mapped:0x806426B8
void css_updateLineupEditor(u8 port) {
    u16 input[3]; // held, pressed, repeated
    s32 team = gameSetUpStep.portCaptainSlot[port];
    s32 currentSlot;
    s32 currentPosition;
    s32 sourceSlot;
    s32 sourcePosition;
    E(s8, CHAR_ID) id;
    s32 i;
    s32 j;
    s8 slot;
    s8 cursor;

    memset(input, 0, sizeof(input));
    if (gameSetUpStep.currentCharacterSelectProcess[team] != 0) {
        return;
    }
    input[0] = Static_Stats_Tables.controllerInputs[port].currentHeldInput;
    input[1] = Static_Stats_Tables.controllerInputs[port].newInput;
    input[2] = Static_Stats_Tables.controllerInputs[port].processedInput;
    if (input[2] & PAD_BUTTON_UP) {
        if (cssWork.zMenuOpen[team] != 0) {
            return;
        }
        if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_RANDOM) {
            if (cssWork.rosterComplete[team] != 0) {
                cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH);
            } else {
                cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
#if VERSION >= VERSION_JP // the demos don't keep the last position
            cssWork.lineupCursorPrev[team] = cssWork.lineupCursor[team];
#endif
            switch (cssWork.lineupCursor[team]) {
            case FIELDING_POSITION_PITCHER:
                cssWork.lineupCursor[team] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_CATCHER:
                cssWork.lineupCursor[team] = FIELDING_POSITION_PITCHER;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_RIGHT_FIELD;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                if (cssWork.rosterComplete[team] != 0 && cssWork.swapSourceSelected[team] == 0) {
                    cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
                } else {
                    cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
                }
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CATCHER;
                break;
            }
            if (cssWork.lineupCursorPrev[team] != cssWork.lineupCursor[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input[2] & PAD_BUTTON_DOWN) {
        if (cssWork.zMenuOpen[team] != 0) {
            return;
        }
        if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[team] = FIELDING_POSITION_RIGHT_FIELD;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
#if VERSION >= VERSION_JP // the demos don't keep the last position
            cssWork.lineupCursorPrev[team] = cssWork.lineupCursor[team];
#endif
            switch (cssWork.lineupCursor[team]) {
            case FIELDING_POSITION_PITCHER:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CATCHER;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                if (cssWork.rosterComplete[team] != 0 && cssWork.swapSourceSelected[team] == 0) {
                    cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
                } else {
                    cssWork.lineupCursor[team] = FIELDING_POSITION_RIGHT_FIELD;
                }
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_PITCHER;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[team] = FIELDING_POSITION_PITCHER;
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
                break;
            case FIELDING_POSITION_CATCHER:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CENTER_FIELD;
                break;
            }
            if (cssWork.lineupCursorPrev[team] != cssWork.lineupCursor[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input[2] & PAD_BUTTON_LEFT) {
        if (cssWork.zMenuOpen[team] != 0) {
            if (cssWork.zMenuPage[team] == Z_MENU_PAGE_STAR_MOVES) {
                cssWork.zMenuPage[team] = Z_MENU_PAGE_MAIN;
                cssWork.zMenuPageDrawn[team] = FALSE;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[team] = FIELDING_POSITION_PITCHER;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
#if VERSION >= VERSION_JP // the demos don't keep the last position
            cssWork.lineupCursorPrev[team] = cssWork.lineupCursor[team];
#endif
            switch (cssWork.lineupCursor[team]) {
            case FIELDING_POSITION_PITCHER:
                cssWork.lineupCursor[team] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_CATCHER:
                if (cssWork.rosterComplete[team] == 0) {
                    return;
                } else if (cssWork.swapSourceSelected[team] != 0) {
                    return;
                } else {
                    cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
                }
                break;
            case FIELDING_POSITION_FIRST_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_SECOND_BASE;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
                break;
            case CSS_LINEUP_CURSOR_RANDOM:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CATCHER;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[team] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_RIGHT_FIELD;
                break;
            }
            if (cssWork.lineupCursorPrev[team] != cssWork.lineupCursor[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input[2] & PAD_BUTTON_RIGHT) {
        if (cssWork.zMenuOpen[team] != 0) {
            if (cssWork.zMenuPage[team] == Z_MENU_PAGE_MAIN) {
                cssWork.zMenuPage[team] = Z_MENU_PAGE_STAR_MOVES;
                cssWork.zMenuPageDrawn[team] = FALSE;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupCursor[team] = FIELDING_POSITION_PITCHER;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else {
#if VERSION >= VERSION_JP // the demos don't keep the last position
            cssWork.lineupCursorPrev[team] = cssWork.lineupCursor[team];
#endif
            switch (cssWork.lineupCursor[team]) {
            case FIELDING_POSITION_PITCHER:
                if (cssWork.rosterComplete[team] != 0 && cssWork.swapSourceSelected[team] == 0) {
                    cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_DONE_RANDOM_SWITCH);
                } else {
                    cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
                }
                break;
            case FIELDING_POSITION_CATCHER:
                if (cssWork.rosterComplete[team] == 0) {
                    return;
                } else if (cssWork.swapSourceSelected[team] != 0) {
                    return;
                } else {
                    cssWork.lineupCursor[team] = CSS_LINEUP_CURSOR_DONE;
                }
                break;
            case FIELDING_POSITION_THIRD_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_SHORTSTOP;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                cssWork.lineupCursor[team] = FIELDING_POSITION_SECOND_BASE;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_CENTER_FIELD;
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_RIGHT_FIELD;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_THIRD_BASE;
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                cssWork.lineupCursor[team] = FIELDING_POSITION_LEFT_FIELD;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                cssWork.lineupCursor[team] = FIELDING_POSITION_FIRST_BASE;
                break;
            }
            if (cssWork.lineupCursorPrev[team] != cssWork.lineupCursor[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_CURSOR_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input[1] & PAD_BUTTON_A) {
        if (closeZMenu(team)) {
            return;
        }
        if (cssWork.lineupCursor[team] == CSS_LINEUP_CURSOR_DONE) {
            cssWork.lineupEditMode[team] = FALSE;
            cssWork.swapSourceSlot[team] = FIELDING_POSITION_NONE;
            cssWork.readyAfterLineupEdit[team] = TRUE;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    g_Challenge.savedLineup[i].charID = inMemRoster[0][i].stats.CharID = cursorPositions.roster.rosterCharID[0][i];
                    g_Challenge.savedLineup[i].battingOrder = i;
                    g_Challenge.savedLineup[i].signedFieldingPosition = lineUpInfoStruct[0][i].fieldingPosition = cursorPositions.roster.signedPositionSwapMapping[0][i];
                }
                cssWork.returnToCaptainSelect = FALSE;
                captainLoadFlags.leaving = 1;
                menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                if (team != 0) {
#if VERSION >= VERSION_JP
                    cssWork.exitDelayTimer = CSS_CONFIRM_WAIT_FRAMES;
                    menuControlVariables->currentState = CSS_STATE_CPU_DIFFICULTY_WAIT;
#else // the demos don't ask for the CPU's difficulty
                    cssWork.bothTeamsConfirmed = 1;
                    cssWork.exitDelayTimer = CSS_CONFIRM_WAIT_FRAMES;
                    menuControlVariables->currentState = CSS_STATE_LEAVE_WAIT;
#endif
                } else {
                    css_startCpuTeamSelect();
                }
            } else {
                capSelectState.teamConfirmed[team] = TRUE;
                if (capSelectState.teamConfirmed[0] != 0 && capSelectState.teamConfirmed[1] != 0) {
                    cssWork.bothTeamsConfirmed = 1;
                    cssWork.exitDelayTimer = CSS_CONFIRM_WAIT_FRAMES;
                    menuControlVariables->currentState = CSS_STATE_LEAVE_WAIT;
                }
            }
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_EXIT);
        } else if (cssWork.swapSourceSelected[team] == 0) {
            cssWork.swapSourceSlot[team] = cssWork.lineupCursor[team];
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_PICK);
        } else {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (cursorPositions.roster.signedPositionSwapMapping[team][i] == cssWork.swapSourceSlot[team]) {
                    sourceSlot = i;
                    sourcePosition = cssWork.swapSourceSlot[team];
                }
                if ((char)cursorPositions.roster.signedPositionSwapMapping[team][i] == cssWork.lineupCursor[team]) {
                    currentSlot = i;
                    currentPosition = cssWork.lineupCursor[team];
                }
            }
            cursorPositions.roster.signedPositionSwapMapping[team][sourceSlot] = currentPosition;
            cursorPositions.roster.signedPositionSwapMapping[team][currentSlot] = sourcePosition;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_PICK);
        }
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
    } else if (input[1] & PAD_BUTTON_B) {
        if (closeZMenu(team)) {
            return;
        }
        if (cssWork.swapSourceSelected[team] != 0) {
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_CANCEL);
        }
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
    } else if (input[1] & PAD_TRIGGER_R) {
        if (closeZMenu(team)) {
            return;
        }
        if (cssWork.swapSourceSelected[team] != 0) {
            cssWork.swapSourceSelected[team] = FALSE;
        }
#if VERSION < VERSION_JP // the demos forget the character picked for a swap
        cssWork.swapSourceSlot[team] = FIELDING_POSITION_NONE;
#endif
        updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CSS_LINEUP_EDIT_EXIT);
#if VERSION >= VERSION_JP // the demos play no sound here
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
#endif
        cssWork.lineupEditMode[team] = FALSE;
    } else if (input[1] & PAD_TRIGGER_L) {
        if (closeZMenu(team)) {
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            return;
        }
        cursor = cssWork.lineupCursor[team];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.signedPositionSwapMapping[team][i] == cursor) {
                slot = i;
                break;
            }
        }
        id = cursorPositions.roster.rosterCharID[team][slot];
        if (id == CHAR_ID_NONE || id == NUM_CHOOSABLE_CHARACTERS) {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
            return;
        }
        if (cssWork.lineupCursor[team] != CSS_LINEUP_CURSOR_DONE) {
            cssWork.variantChanged[team] = FALSE;
            for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
                for (j = 0; j < CSS_VARIANTS_PER_GROUP; j++) {
                    if (id == variantPairs[i][j]) {
                        cssWork.variantChanged[team] = TRUE;
                        goto found;
                    }
                }
            }
        found: // goto: leaves both loops; a flag tested after each row does not match
            if (cssWork.variantChanged[team] == 0) {
                return;
            }
            css_cycleSlotVariant(i, j, team, slot);
            css_takeSlotCharacter(slot, team);
#if VERSION >= VERSION_JP // the demos play no sound here
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
#endif
        } else {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        }
    } else if (input[1] & PAD_TRIGGER_Z) {
        if (closeZMenu(team)) {
            return;
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (cursorPositions.roster.signedPositionSwapMapping[team][i] == cssWork.lineupCursor[team]) {
                slot = i;
                break;
            }
        }
        if (cssWork.lineupCursor[team] != CSS_LINEUP_CURSOR_DONE && cursorPositions.roster.rosterCharID[team][slot] != CHAR_ID_NONE &&
            cursorPositions.roster.rosterCharID[team][slot] != NUM_CHOOSABLE_CHARACTERS && cssWork.onCharacterGrid[team] == 0) {
            cssWork.zMenuOpen[team] = TRUE;
            cssWork.zMenuActive[team] = TRUE;
            cssWork.zMenuPage[team] = Z_MENU_PAGE_MAIN;
            sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
        }
    }
}

// .text:0x000035D0 size:0x54 mapped:0x80642664
E(u8, BOOL) closeZMenu(u8 port) {
    if (cssWork.zMenuOpen[port] != 0) {
        cssWork.zMenuOpen[port] = FALSE;
#if VERSION >= VERSION_JP // the demos play no sound here
        playMenuInputSound(0x200);
#endif
        return TRUE;
    }
    return FALSE;
}

// .text:0x0000348C size:0x144 mapped:0x80642520
void css_markLockedCharacters(void) {
    s32 i;
    s32 j;
    BOOL locked;

    for (i = 0; i < 6; i++) {
        locked = g_d_GameSettings.characterUnlocked[i] == 0;
        for (j = 0; j < NUM_CHOOSABLE_CHARACTERS; j++) {
            if (unlockableCharacter_noDupeNoGapCharID[i] == characterStaticIndexes[j].requirementRow) {
                Static_Stats_Tables.charOnCharacterGridSelected[j] = locked;
            }
        }
    }
}

#if VERSION >= VERSION_JP // not in the demos
// .text:0x000033BC size:0xD0 mapped:0x80642450
s32 css_challengeLineupPositionsValid(void) {
    s32 valid = TRUE;
    s32 i;

    for (i = 1; i < PLAYERS_PER_TEAM; i++) {
        if (*(s8 *)&g_Challenge.savedLineup[0].fieldingPosition == *(s8 *)&g_Challenge.savedLineup[i].fieldingPosition) {
            valid = FALSE;
        }
    }
    return valid;
}
#endif

// .text:0x0000323C size:0x180 mapped:0x806422D0
/* Kept out of line: its caller would otherwise inline it. */
#pragma dont_inline on
void css_updateStartMatchConfirm(void) {
    switch (cssStartMatchConfirmStep[0]) {
    case CSS_START_CONFIRM_OPEN:
        insertSceneTask(messageBox_init, 0x3000);
        cssStartMatchConfirmStep[0]++;
        break;
    case CSS_START_CONFIRM_INPUT:
        switch (messageBox_handleInput(Static_Stats_Tables.controllerInputs[mbSubfuncWork.startMatchConfirmPort].newInput)) {
        case MESSAGE_BOX_NO_INPUT:
            break;
        case MESSAGE_BOX_CONFIRMED:
            messageBox_close();
            break;
        case MESSAGE_BOX_CLOSED_YES:
            randomizeMatchSetup(0xA, 1, 1);
            mbSubfuncWork.startMatchConfirmPort = 0;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CSS_LEAVE);
            updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CSS_LEAVE);
            changeScene(SCENE_TRANSITION_TO_MATCH, MENU_SCENE_DURATION);
            cssStartMatchConfirmStep[0] = 0;
            cssWork.returnToCaptainSelect = FALSE;
            captainLoadFlags.leaving = 1;
            menuControlVariables->currentState = CSS_STATE_CHANGE_SCREENS;
            break;
        case MESSAGE_BOX_DECLINED:
            messageBox_close();
            break;
        case MESSAGE_BOX_CLOSED_NO:
            cssStartMatchConfirmStep[0] = 0;
            mbSubfuncWork.startMatchConfirmPort = 0;
            g_TeamManagement.loadMatchRelInd = 0;
            menuControlVariables->currentState = CSS_STATE_CONTROL;
            break;
        }
        break;
    }
}
#pragma dont_inline reset
