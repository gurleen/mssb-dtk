#ifndef __MAIN_TEAM_MANAGEMENT_TEAM_STATE_H_
#define __MAIN_TEAM_MANAGEMENT_TEAM_STATE_H_

// State of the team-management screens: g_TeamManagement (team_state.c) and its enums.

#include "mssbTypes.h"
#include "Dolphin/pad.h"
#include "main/team_management/roster_data.h"
#include "game/challenge/challenge_state.h"

/* ---- g_TeamManagement (0x803297E0, 0x24C98 bytes) ---------------------------
 * State of the pre-game and pause-menu team-management screens (roster
 * order, fielding alignment, Z info window, star/scout-flag/check-stars
 * menus) plus a few neighbouring menu flags (captain-select random cursor,
 * loadMatchRelInd). playerInputs[] at 0 are the controller inputs those
 * screens read while paused. Formerly aiPosSwapInputs, after Ghidra's
 * 32-byte "aiPosSwapInputs?" at 0x803297E0; dtk sized the symbol over the
 * whole block, which still holds unlabelled bss (Ghidra has byte arrays at
 * +0x6820, +0xA820 and +0x10000 onward). */

/* g_TeamManagement.teamManagementProcessID (Ghidra: teamManagementMenuProcesses). */
typedef enum _TEAM_MANAGEMENT_PROCESS {
    TEAM_MANAGEMENT_PROCESS_INITIALIZE = 0,
    TEAM_MANAGEMENT_PROCESS_LOAD = 1,
    TEAM_MANAGEMENT_PROCESS_ON_SCREEN = 2,
    TEAM_MANAGEMENT_PROCESS_STAR_MENU_UNUSED = 3,
    TEAM_MANAGEMENT_PROCESS_SCOUT_FLAGS_MENU = 4,
    TEAM_MANAGEMENT_PROCESS_CHALLENGE_STARS_MENU = 5,
    TEAM_MANAGEMENT_PROCESS_CONFIRM_START_MATCH = 6, // the message box before a match starts; nothing found that sets it
    TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2 = 10,
    TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_1 = 12,
    TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_2 = 13,
    TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1 = 14,
} TEAM_MANAGEMENT_PROCESS;

/* g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber
 * (Ghidra: challengeCheckStarsLoadingScreenNum). */
typedef enum _CHECK_STARS_SCENE {
    CHECK_STARS_SCENE_NONE = 0,
    CHECK_STARS_SCENE_LOAD = 1,
    CHECK_STARS_SCENE_EXIT = 2,
    CHECK_STARS_SCENE_MOVE_IN_CHAR_LIST = 3,
    CHECK_STARS_SCENE_MOVE_IN_STAR_LIST = 4,
    CHECK_STARS_SCENE_LOAD_CHAR_VIEW = 5,
    CHECK_STARS_SCENE_EXIT_CHAR_VIEW = 6,
} CHECK_STARS_SCENE;

/* g_TeamManagement.teamMenuType[port] (Ghidra: enumSwapMenuType,
 * teamManagement_menuType): written by the pause menu's positionSwap from
 * the chosen option, read by pauseMenu_openTeamManagement (match_scene.c)
 * to pick the menu. */
typedef enum _TEAM_MENU_TYPE {
    /* 0 */ TEAM_MENU_TYPE_FIELDER_SWAP, // also the regular pre-game menu
    /* 1 */ TEAM_MENU_TYPE_BATTER_SWAP,  // R/L/X and in-game A on a player are refused
    /* 2 */ TEAM_MENU_TYPE_SCOUT_FLAGS,  // challenge scout flag menu
    /* 3 */ TEAM_MENU_TYPE_STAR_MISSIONS, // challenge star menu
} TEAM_MENU_TYPE;

/* g_TeamManagement.starMenuDrawStep: the request battingOrderProcessInputs
 * services, then clears. */
typedef enum _STAR_MENU_DRAW_STEP {
    /* 0 */ STAR_MENU_DRAW_STEP_NONE,
    /* 1 */ STAR_MENU_DRAW_STEP_OPEN,         // Y in challenge mode -> starMissionMenu_open
    /* 2 */ STAR_MENU_DRAW_STEP_CURSOR_MOVED, // starMenuCursor -> starMissionMenu_moveCursor
    /* 3 */ STAR_MENU_DRAW_STEP_CLOSE,        // A/B in starMenuCursor
} STAR_MENU_DRAW_STEP;

/* g_TeamManagement.zMenuPage[team], and the captain-select/character-select
 * Z menu page (cssWork.zMenuPage[team]): Z opens on page 0; left/right
 * switch. */
typedef enum _Z_MENU_PAGE {
    /* 0 */ Z_MENU_PAGE_MAIN,
    /* 1 */ Z_MENU_PAGE_STAR_MOVES, // star swing/pitch (zMenuLoadStarMovesPage, zMenuLoadStarMovesPageInGame)
} Z_MENU_PAGE;

/* g_TeamManagement.scoutFlagMenuState: scoutFlagMenu_update's state machine. */
typedef enum _SCOUT_FLAG_MENU_STATE {
    /* 0 */ SCOUT_FLAG_MENU_STATE_IDLE,
    /* 1 */ SCOUT_FLAG_MENU_STATE_OPEN,       // set on entry (initTeamManagementScreen)
    /* 2 */ SCOUT_FLAG_MENU_STATE_SHOW_FLAGS, // after the open animation: plays the flag animations
    /* 3 */ SCOUT_FLAG_MENU_STATE_CLOSE,      // B (updateTeamManagementProcess); then requests scene removal
} SCOUT_FLAG_MENU_STATE;

/* g_TeamManagement.rosterView (Ghidra: enum_rosterView). */
typedef enum _ROSTER_VIEW {
    ROSTER_VIEW_BATTING_ORDER = 0,
    ROSTER_VIEW_DEFENSIVE_ALIGNMENT = 1,
} ROSTER_VIEW;

typedef struct {
    /* 0x0000 */ controllerInputStruct playerInputs[PAD_MAX_CONTROLLERS]; // indexed by Static_Stats_Tables.playerNumberByPort
    /* 0x0018 */ u8 swapSlots[2][2];
    /* 0x001C */ ChallengeState saveSlots[3];     // a copy of g_SaveMirror's Challenge slots; only the demos are known to use it
    /* 0xCF34 */ u8 saveSlotUsed[3];              // the same for challengeSlotUsed
    /* 0xCF37 */ u8 _CF37;
    /* 0xCF38 */ E(u16, TEAM_MANAGEMENT_PROCESS) teamManagementProcessID; // 0x80336718
    /* 0xCF3A */ s8 teamThatPaused;                 // -1 before a team is chosen
    /* 0xCF3B */ u8 playerWhoPaused;
    /* 0xCF3C */ u8 charSelectedToBeSwapped[TEAMS_PER_GAME];
    /* 0xCF3E */ u8 charSelectedToBeSwappedSlot[TEAMS_PER_GAME];
    /* 0xCF40 */ u8 editingCpuTeam;                        // 1P game: set with onePlayerEditingTeam when P1 moves on to the CPU team
    /* 0xCF41 */ u8 unkCF41;                        // only ever cleared (initTeamManagementScreen)
    /* 0xCF42 */ u8 onMainPauseMenu;
    /* 0xCF43 */ u8 onePlayerEditingTeam;           // 1P game: team index player 1 is editing (0 = own, 1 = CPU)
    /* 0xCF44 */ u8 _CF44;
    /* 0xCF45 */ E(u8, BOOL) removeSceneRequested;  // set on exit; teamManagementGraphics_steadyState removes the scene
    /* 0xCF46 */ s8 teamManagement_cursorPos[TEAMS_PER_GAME];
    /* 0xCF48 */ s8 teamManagement_prevCursorPos[TEAMS_PER_GAME];
    /* 0xCF4A */ u8 onFieldingAlignmentScreen2[2];
    /* 0xCF4C */ u8 prevOnFieldingAlignmentScreen2[2];                     // copy of onFieldingAlignmentScreen2 before a left/right press
    /* 0xCF4E */ E(u8, BOOL) teamConfirmed[TEAMS_PER_GAME];      // A on "done"; input is then masked to B only
    /* 0xCF50 */ E(u8, BOOL) waitingForOtherTeam[TEAMS_PER_GAME]; // 2P game: confirmed while the other team was not
    /* 0xCF52 */ E(u8, ROSTER_VIEW) rosterView[TEAMS_PER_GAME];
    /* 0xCF54 */ E(u8, ROSTER_VIEW) prevRosterView[TEAMS_PER_GAME]; // rosterView before an L/R press
    /* 0xCF56 */ E(u8, BOOL) swapCompleted[TEAMS_PER_GAME];      // set when the second A completes a swap
    /* 0xCF58 */ E(u8, BOOL) stanceChangeRequested[2]; // X: battingOrderProcessInputs cycles the stance
    /* 0xCF5A */ u8 _CF5A;
    /* 0xCF5B */ E(u8, BOOL) entryAnimDone[2];      // 1P game: both must finish before the cursors unlock
    /* 0xCF5D */ E(u8, BOOL) capSS_isRandomizingCursor[2]; // per captain slot: R in captain select
    /* 0xCF5F */ u8 loadMatchRelInd;                 // non-zero: leaving returns to screen 4; main_menu passes it to randomizeMatchSetup
    /* 0xCF60 */ u8 _CF60;
    /* 0xCF61 */ E(u8, BOOL) zMenuOpen[TEAMS_PER_GAME];          // Z toggles the per-character info window
    /* 0xCF63 */ E(u8, BOOL) zMenuPageLoaded[2];
    /* 0xCF65 */ E(u8, BOOL) zMenuActive[TEAMS_PER_GAME];        // window open or still animating closed
    /* 0xCF67 */ E(u8, Z_MENU_PAGE) zMenuPage[TEAMS_PER_GAME];
    /* 0xCF69 */ u8 scoutFlagHelpInitialized;       // scoutFlagHelp_update sets this and unkCF6A once
    /* 0xCF6A */ u8 unkCF6A;
    /* 0xCF6B */ u8 scoutFlagHelpCloseRequested;                        // set when scoutFlagHelpOpen is dismissed with A/B; scoutFlagHelp_update then unloads its scene
    /* 0xCF6C */ u8 scoutFlagHelpTextBlocks[4];                     // scoutFlagHelp_open's text_initializeNewChannel handles
    /* 0xCF70 */ u8 scoutFlagHelpOpen;                        // challenge: set on resuming saved teams; blocks input until A/B
    /* 0xCF71 */ E(u8, BOOL) starMenuOpen;          // Y in challenge mode
    /* 0xCF72 */ E(u8, BOOL) starMenuActive;        // cleared once the close step finishes
    /* 0xCF73 */ E(u8, BOOL) starMenuStepStarted;   // the current starMenuDrawStep has done its setup
    /* 0xCF74 */ E(u8, STAR_MENU_DRAW_STEP) starMenuDrawStep;
    /* 0xCF75 */ s8 starMenuCursorPos;
    /* 0xCF76 */ s8 starMenuPrevCursorPos;
    /* 0xCF77 */ u8 _CF77;
    /* 0xCF78 */ E(s16, CHAR_ID) starMenuCharID;
    /* 0xCF7A */ u8 textBlocks[3];                  // text_initializeNewChannel handles, freed with text_freeBlock
    /* 0xCF7D */ E(u8, SCOUT_FLAG_MENU_STATE) scoutFlagMenuState;
    /* 0xCF7E */ E(u8, BOOL) scoutFlagMenuStepStarted; // scoutFlagMenu_update: current state has done its setup
    /* 0xCF7F */ E(u8, BOOL) scoutFlagMenuRemoveRequested; // set when the close animation ends
    /* 0xCF80 */ s8 scoutFlagsRequired[PLAYERS_PER_TEAM];          // per inMemRoster[1] player
    /* 0xCF89 */ s8 scoutFlagsAchieved[PLAYERS_PER_TEAM];
    /* 0xCF92 */ E(u8, CHECK_STARS_SCENE) challengeCheckStarsMenuSceneLoadingNumber;
    /* 0xCF93 */ u8 challengeCheckStarsMenuLoadingInd;
    /* 0xCF94 */ E(u8, BOOL) checkStarsMenuRemoveRequested; // set when the close animation ends
    /* 0xCF95 */ s8 checkStarsMenuPrevCharIndex;
    /* 0xCF96 */ s8 checkStarsMenuCharIndex;
    /* 0xCF97 */ s8 checkStarsMenuPrevStarIndex;
    /* 0xCF98 */ s8 checkStarsMenuStarIndex;
    /* 0xCF99 */ E(u8, BOOL) checkStarsMenuCharViewOpen;
    /* 0xCF9A */ u8 numberOfChallengeStarsForPlayer;
    /* 0xCF9B */ u8 _CF9B;
    /* 0xCF9C */ s16 playerIndexNoVariants;         // index into g_Challenge
    /* 0xCF9E */ E(u8, BOOL) inProgress_superStarAPlayer[2]; // 0x8033677E; Y on an unlocked superstar
    /* 0xCFA0 */ u8 _CFA0;
    /* 0xCFA1 */ E(u8, BOOL) challengeLoadingNormalMatchInd; // challenge: set on resuming saved teams, cleared once copied back
    /* 0xCFA2 */ E(u8, TEAM_MENU_TYPE) teamMenuType[PAD_MAX_CONTROLLERS];   // per port
} TeamManagementState_s; // size: 0xCFA8

// The object is 0x24C98 bytes and nothing is known to use the rest. The type
// stops here because MWCC 2.6 only keeps loads of other globals ordered after
// stores into an object whose declared size is below 0xFFFF bytes. A unit that
// defines TEAM_MANAGEMENT_LOCAL_VIEW declares the object itself.
#ifndef TEAM_MANAGEMENT_LOCAL_VIEW
extern TeamManagementState_s g_TeamManagement;
#endif

#endif // !__MAIN_TEAM_MANAGEMENT_TEAM_STATE_H_
