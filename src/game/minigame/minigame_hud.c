#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_minigameHud
#include "game/minigame/minigame_hud.h"
#include "game/minigame/minigame_framework.h"
#include "main/challenge/unlocks.h"
#include "game/challenge/star_mission_data.h"
#include "game/hud/match_hud_state.h"
#include "header_rep_data.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/barrel_batter.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/model/model.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/text/text.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/sound/sound_setup.h"
#include "game/camera/camera.h"
#include "musyx/musyx.h"
#include "game/sound/m_sound.h"
#include "game/math/game_math.h"
#include "Dolphin/stl.h"
#include "main/frontend/character_select.h"
#include "game/match_setup/match_scene.h"
#include "game/hud/hud_gauges.h"
#include "game/batting/at_bat_results.h"
#include "game/match_setup/pause_menu.h"
#include "main/frontend/menu_header.h"
#include "game/stadium/sta_c2.h"
#include "game/minigame/toy_field_hud.h"
#include "game/minigame/minigame_tables.h"
#include "game/minigame/chain_chomp_sprint.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "game/stadium/stadium_framework.h"
#include "game/hud/hud_scoreboard.h"
#include "game/match_setup/character_constants.h"
#include "main/frontend/menu_numbers.h"
#include "main/frontend/stat_rating.h"
#include "main/ui/scene_transition.h"

// The calls here take the int result as an s16.
#ifdef __MWERKS__
#define GRAND_PRIX_SUM ((s16 (*)(s16*))sumGrandPrixPoints)
#else
#define GRAND_PRIX_SUM(parts) ((s16)sumGrandPrixPoints(parts))
#endif


// Scene states for minigameHudResultsScene.
typedef enum _MINIGAME_RESULTS_STATE {
    MINIGAME_RESULTS_STATE_SETUP,
    MINIGAME_RESULTS_STATE_ROWS_WAIT,
    MINIGAME_RESULTS_STATE_TOTAL_WAIT,
    MINIGAME_RESULTS_STATE_RANK_WAIT,
    MINIGAME_RESULTS_STATE_HOLD,
    MINIGAME_RESULTS_STATE_CLOSE,
    MINIGAME_RESULTS_STATE_DONE,
} MINIGAME_RESULTS_STATE;

// Scene states for minigameHudHighScoreTable.
typedef enum _MINIGAME_HIGH_SCORE_STATE {
    MINIGAME_HIGH_SCORE_STATE_SETUP,
    MINIGAME_HIGH_SCORE_STATE_ROW_SOUNDS,
} MINIGAME_HIGH_SCORE_STATE;

// Pause help banner states (scene->state), minigameHudPauseHelpBannerUpdate.
typedef enum _MINIGAME_PAUSE_HELP_BANNER_STATE {
    MINIGAME_PAUSE_HELP_BANNER_STATE_OPENING = 1,
    MINIGAME_PAUSE_HELP_BANNER_STATE_WAIT_LEAVE = 2,
    MINIGAME_PAUSE_HELP_BANNER_STATE_CLOSE = 3,
} MINIGAME_PAUSE_HELP_BANNER_STATE;

// Help panel states (scene->panelState), minigameHudHelpUpdate and minigameHudHelpInit.
typedef enum _MINIGAME_HELP_PANEL_STATE {
    MINIGAME_HELP_PANEL_STATE_CLOSED,
    MINIGAME_HELP_PANEL_STATE_OPENING,
    MINIGAME_HELP_PANEL_STATE_OPEN,
    MINIGAME_HELP_PANEL_STATE_CLOSING,
} MINIGAME_HELP_PANEL_STATE;

// Popup states (scene->state) for the bonus and penalty popups: setup, wait, then shown.
typedef enum _MINIGAME_HUD_POPUP_STATE {
    MINIGAME_HUD_POPUP_STATE_SETUP,
    MINIGAME_HUD_POPUP_STATE_WAIT,
    MINIGAME_HUD_POPUP_STATE_SHOWN,
} MINIGAME_HUD_POPUP_STATE;

// Select box states (scene->state) for the difficulty, challenge difficulty and extra opponent panels.
typedef enum _MINIGAME_SELECT_BOX_STATE {
    MINIGAME_SELECT_BOX_STATE_START,
    MINIGAME_SELECT_BOX_STATE_INTRO,
    MINIGAME_SELECT_BOX_STATE_SELECT,
    MINIGAME_SELECT_BOX_STATE_CLOSE,
} MINIGAME_SELECT_BOX_STATE;

// Select info banner states (scene->state), minigameHudSelectInfoUpdate.
typedef enum _MINIGAME_SELECT_INFO_STATE {
    MINIGAME_SELECT_INFO_STATE_SETUP,
    MINIGAME_SELECT_INFO_STATE_SLIDE_IN,
    MINIGAME_SELECT_INFO_STATE_IDLE,
    MINIGAME_SELECT_INFO_STATE_SLIDE_OUT,
} MINIGAME_SELECT_INFO_STATE;

// Character select HUD states (scene->state), minigameHudCharSelectUpdate.
// SOLO_DONE and MULTI_DONE are set but not tested in this file.
// RESUME_WAIT is tested in minigameHudCharSelectUpdate, but nothing sets it.
typedef enum _MINIGAME_CHAR_SELECT_HUD_STATE {
    MINIGAME_CHAR_SELECT_HUD_STATE_SETUP,
    MINIGAME_CHAR_SELECT_HUD_STATE_INTRO,
    MINIGAME_CHAR_SELECT_HUD_STATE_SELECT,
    MINIGAME_CHAR_SELECT_HUD_STATE_SOLO_DONE = 3,
    MINIGAME_CHAR_SELECT_HUD_STATE_MULTI_DONE = 5,
    MINIGAME_CHAR_SELECT_HUD_STATE_CLOSE_WAIT = 6,
    MINIGAME_CHAR_SELECT_HUD_STATE_RESUME_WAIT = 7,
} MINIGAME_CHAR_SELECT_HUD_STATE;

// Select menu phases (scene->phase), minigameHudSelectMenuUpdate.
typedef enum _MINIGAME_SELECT_MENU_PHASE {
    MINIGAME_SELECT_MENU_PHASE_INTRO = 1,
    MINIGAME_SELECT_MENU_PHASE_ACTIVE = 2,
    MINIGAME_SELECT_MENU_PHASE_CLOSING = 3,
} MINIGAME_SELECT_MENU_PHASE;

// Start movie HUD states (scene->state), minigameHudStartMovie.
typedef enum _MINIGAME_START_MOVIE_STATE {
    MINIGAME_START_MOVIE_STATE_SETUP,
    MINIGAME_START_MOVIE_STATE_SHOWN,
} MINIGAME_START_MOVIE_STATE;

// Timer HUD states (scene->state), minigameHudTimer. State 4 is also in the
// chase case but nothing here sets it, so it stays a number.
typedef enum _MINIGAME_TIMER_STATE {
    MINIGAME_TIMER_STATE_SETUP,
    MINIGAME_TIMER_STATE_RUN,
    MINIGAME_TIMER_STATE_CHASE,
} MINIGAME_TIMER_STATE;

// Bob-omb derby home run points states (scene->state), minigameHudBodHomeRunPoints.
typedef enum _MINIGAME_BOD_HOME_RUN_STATE {
    MINIGAME_BOD_HOME_RUN_STATE_SETUP,
    MINIGAME_BOD_HOME_RUN_STATE_IDLE,
    MINIGAME_BOD_HOME_RUN_STATE_START,
    MINIGAME_BOD_HOME_RUN_STATE_TALLY,
    MINIGAME_BOD_HOME_RUN_STATE_ROWS_WAIT,
    MINIGAME_BOD_HOME_RUN_STATE_BANNER_WAIT,
} MINIGAME_BOD_HOME_RUN_STATE;

// Bob-omb derby pitch roulette states (scene->state), minigameHudBodPitchRoulette.
typedef enum _MINIGAME_BOD_PITCH_ROULETTE_STATE {
    MINIGAME_BOD_PITCH_ROULETTE_STATE_SETUP,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PRE_PITCH,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_CHOOSE,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_SPIN_START,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_SPIN,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_LANDED,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_APPLY,
    MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PITCH_END,
} MINIGAME_BOD_PITCH_ROULETTE_STATE;

// Wall ball turns remaining states (scene->state), minigameHudWallBallTurnsRemaining.
typedef enum _MINIGAME_WALL_BALL_TURNS_STATE {
    MINIGAME_WALL_BALL_TURNS_STATE_SETUP,
    MINIGAME_WALL_BALL_TURNS_STATE_IDLE,
    MINIGAME_WALL_BALL_TURNS_STATE_TURN_CHANGE,
} MINIGAME_WALL_BALL_TURNS_STATE;

// Wall ball points popup states (scene->state), minigameHudWallBallPointsPopup.
typedef enum _MINIGAME_WALL_BALL_POPUP_STATE {
    MINIGAME_WALL_BALL_POPUP_STATE_SETUP,
    MINIGAME_WALL_BALL_POPUP_STATE_SHOW,
    MINIGAME_WALL_BALL_POPUP_STATE_WAIT,
} MINIGAME_WALL_BALL_POPUP_STATE;

// Wall ball Bowser penalty states (scene->state), minigameHudWallBallBowserPenalty.
typedef enum _MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE {
    MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_SETUP,
    MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_ARM,
    MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_WAIT_NEXT_PLAY,
    MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_SHOWING,
} MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE;

// Grand prix roulette states (task->state and scene->state are the same field), minigameHudGrandPrixRoulette.
typedef enum _MINIGAME_GRAND_PRIX_ROULETTE_STATE {
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_SETUP,
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_WAIT_WINDUP,
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_SPIN_START,
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_SPIN,
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_LAND,
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_LAND_WAIT,
    MINIGAME_GRAND_PRIX_ROULETTE_STATE_DONE,
} MINIGAME_GRAND_PRIX_ROULETTE_STATE;

// Result code display states (scene->state), mm_DrawResultCode.
typedef enum _MINIGAME_RESULT_CODE_STATE {
    MINIGAME_RESULT_CODE_STATE_SETUP,
    MINIGAME_RESULT_CODE_STATE_SHOW_CODE,
    MINIGAME_RESULT_CODE_STATE_WAIT_REVEAL,
    MINIGAME_RESULT_CODE_STATE_REVEALED,
} MINIGAME_RESULT_CODE_STATE;

#define SET_MENU(id)                                              \
    menuNumber.screen = (id);                                         \
    menuNumber.prevLabel = menuNumber.label;                                \
    menuNumber.label = menuHeaderScreens[(id)].label


static inline void toyPlaySound(int sfx) {
    int stadiumID = g_d_GameSettings.StadiumID;
    SND_VOICEID voice = sndFXStartEx(stadiumHazardSoundIDBases[stadiumID] + sfx,
                                     g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                                         ? toyFieldHazardSoundMix[sfx * 2]
                                         : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + sfx * 2],
                                     SOUND_PAN_CENTER, 0);
    sndFXCtrl(voice, 0x5B,
              g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                  ? toyFieldHazardSoundMix[sfx * 2 + 1]
                  : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + sfx * 2 + 1]);
}


/* Record `k` past record `i` (same record as UI_RECORD_AT(scene, k, i), different address arithmetic). */

static s16 hudPlayerPositions[4][4] = {
    { 320, 0, 0, 0 },
    { 245, 395, 0, 0 },
    { 160, 320, 480, 0 },
    { 95, 245, 395, 545 },
};

// The rows of hudResultRecords. Rows 20 to 27 are the eight values, in the order of shownValues.
enum {
    REC_RESULT_CHARACTER = 2,  // the character's portrait
    REC_RESULT_VALUES = 20,    // eight rows of digits: shownValues[i] is at REC_RESULT_VALUES + i
    REC_RESULT_TOTAL = 29,     // the digits of the total
    REC_RESULT_RANK = 30,      // the rank, set from hudResultElements
};

static UIRecordDescriptor hudResultRecords[32] = {
    UI_DESC(0x6E, UI_DESC_PLAYING, 7, UI_NO_PARENT, 20, 0),
    UI_DESC(0x6D, UI_DESC_PLAYING, 7, UI_NO_PARENT, 20, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 1, 1, 0),
    UI_DESC(0x68, UI_DESC_PLAYING, 7, UI_NO_PARENT, 20, 0),
    UI_DESC(0x75, UI_DESC_PLAYING, 7, 3, 20, 15),
    UI_DESC(0x76, UI_DESC_PLAYING, 7, 3, 20, 14),
    UI_DESC(0x7A, UI_DESC_PLAYING, 7, 3, 20, 13),
    UI_DESC(0x7C, UI_DESC_PLAYING, 7, 3, 20, 12),
    UI_DESC(0x7B, UI_DESC_PLAYING, 7, 3, 20, 11),
    UI_DESC(0x7E, UI_DESC_PLAYING, 7, 3, 20, 10),
    UI_DESC(0x6F, UI_DESC_PLAYING, 7, 3, 20, 9),
    UI_DESC(0x70, UI_DESC_PLAYING, 7, 3, 20, 8),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 7),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 6),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 5),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 4),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 3),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 2),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 1),
    UI_DESC(0x88, UI_DESC_PLAYING, 7, 3, 20, 0),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 7),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 6),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 5),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 4),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 3),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 2),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 1),
    UI_DESC(0x89, UI_DESC_PLAYING, 7, 3, 20, 0),
    UI_DESC(0x73, UI_DESC_STOPPED, 7, UI_NO_PARENT, 20, 0),
    UI_DESC(0x72, UI_DESC_STOPPED, 7, UI_NO_PARENT, 20, 0),
    UI_DESC(0x81, UI_DESC_STOPPED, 7, UI_NO_PARENT, 20, 0),
    { UI_DESC_END },
};

static u8 hudResultAnchors[6] = { 0xF, 0xE, 0xD, 0xC, 0xB, 0xA };

static u16 hudResultElements[8] = { 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x0 };

static u16 hudResultThresholds[8] = { 0x14, 0x1E, 0x28, 0x32, 0x3C, 0x46, 0x50, 0x5A };

// The rows of hudHighScoreRecords. Entry i uses the i-th row of each run.
enum {
    REC_HIGH_SCORE_ICON = 1,        // the game's icon, or the grand prix one
    REC_HIGH_SCORE_TABLE = 4,       // the table; the entries are its children
    REC_HIGH_SCORE_ENTRY = 5,       // five rows, one per entry
    REC_HIGH_SCORE_CHARACTER = 20,  // five rows: the character's portrait
    REC_HIGH_SCORE_PLACE = 50,      // five rows: the place number
    REC_HIGH_SCORE_SCORE = 65,      // four digit rows per entry
    REC_HIGH_SCORE_COUNT = 85,      // five rows: the count digits
    REC_HIGH_SCORE_GP_RANK = 95,    // five rows: the grand prix rank
};

static UIRecordDescriptor hudHighScoreRecords[106] = {
    UI_DESC(LANG_US_JP(0xA9, 0xA7), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xB2, 0xB0), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xA8, 0xA6), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xA7, 0xA5), UI_DESC_PLAYING, 7, 2, 3, 0),
    UI_DESC(0x18, UI_DESC_PLAYING, 7, UI_NO_PARENT, 20, 0),
    UI_DESC(0x17, UI_DESC_STOPPED, 7, 4, 20, 4),
    UI_DESC(0x17, UI_DESC_STOPPED, 7, 4, 20, 3),
    UI_DESC(0x17, UI_DESC_STOPPED, 7, 4, 20, 2),
    UI_DESC(0x17, UI_DESC_STOPPED, 7, 4, 20, 1),
    UI_DESC(0x17, UI_DESC_STOPPED, 7, 4, 20, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 7, 5, 20, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 7, 6, 20, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 7, 7, 20, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 7, 8, 20, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 7, 9, 20, 0),
    UI_DESC(0xA, UI_DESC_PLAYING, 7, 5, 20, 1),
    UI_DESC(0xA, UI_DESC_PLAYING, 7, 6, 20, 1),
    UI_DESC(0xA, UI_DESC_PLAYING, 7, 7, 20, 1),
    UI_DESC(0xA, UI_DESC_PLAYING, 7, 8, 20, 1),
    UI_DESC(0xA, UI_DESC_PLAYING, 7, 9, 20, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 15, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 16, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 17, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 18, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 19, 1, 0),
    UI_DESC(0xD, UI_DESC_PLAYING, 7, 5, 20, 2),
    UI_DESC(0xD, UI_DESC_PLAYING, 7, 6, 20, 2),
    UI_DESC(0xD, UI_DESC_PLAYING, 7, 7, 20, 2),
    UI_DESC(0xD, UI_DESC_PLAYING, 7, 8, 20, 2),
    UI_DESC(0xD, UI_DESC_PLAYING, 7, 9, 20, 2),
    UI_DESC(0xC, UI_DESC_PLAYING, 7, 5, 20, 3),
    UI_DESC(0xC, UI_DESC_PLAYING, 7, 6, 20, 3),
    UI_DESC(0xC, UI_DESC_PLAYING, 7, 7, 20, 3),
    UI_DESC(0xC, UI_DESC_PLAYING, 7, 8, 20, 3),
    UI_DESC(0xC, UI_DESC_PLAYING, 7, 9, 20, 3),
    UI_DESC(0xB, UI_DESC_PLAYING, 7, 30, 20, 0),
    UI_DESC(0xB, UI_DESC_PLAYING, 7, 31, 20, 0),
    UI_DESC(0xB, UI_DESC_PLAYING, 7, 32, 20, 0),
    UI_DESC(0xB, UI_DESC_PLAYING, 7, 33, 20, 0),
    UI_DESC(0xB, UI_DESC_PLAYING, 7, 34, 20, 0),
    UI_DESC(0x14, UI_DESC_PLAYING, 7, 5, 20, 4),
    UI_DESC(0x14, UI_DESC_PLAYING, 7, 6, 20, 4),
    UI_DESC(0x14, UI_DESC_PLAYING, 7, 7, 20, 4),
    UI_DESC(0x14, UI_DESC_PLAYING, 7, 8, 20, 4),
    UI_DESC(0x14, UI_DESC_PLAYING, 7, 9, 20, 4),
    UI_DESC(0x13, UI_DESC_PLAYING, 7, 40, 20, 0),
    UI_DESC(0x13, UI_DESC_PLAYING, 7, 41, 20, 0),
    UI_DESC(0x13, UI_DESC_PLAYING, 7, 42, 20, 0),
    UI_DESC(0x13, UI_DESC_PLAYING, 7, 43, 20, 0),
    UI_DESC(0x13, UI_DESC_PLAYING, 7, 44, 20, 0),
    UI_DESC(0x11, UI_DESC_PLAYING, 7, 5, 20, 5),
    UI_DESC(0x11, UI_DESC_PLAYING, 7, 6, 20, 5),
    UI_DESC(0x11, UI_DESC_PLAYING, 7, 7, 20, 5),
    UI_DESC(0x11, UI_DESC_PLAYING, 7, 8, 20, 5),
    UI_DESC(0x11, UI_DESC_PLAYING, 7, 9, 20, 5),
    UI_DESC(0x9, UI_DESC_PLAYING, 7, 5, 20, 6),
    UI_DESC(0x9, UI_DESC_PLAYING, 7, 6, 20, 6),
    UI_DESC(0x9, UI_DESC_PLAYING, 7, 7, 20, 6),
    UI_DESC(0x9, UI_DESC_PLAYING, 7, 8, 20, 6),
    UI_DESC(0x9, UI_DESC_PLAYING, 7, 9, 20, 6),
    UI_DESC(0x8, UI_DESC_PLAYING, 7, 55, 20, 0),
    UI_DESC(0x8, UI_DESC_PLAYING, 7, 56, 20, 0),
    UI_DESC(0x8, UI_DESC_PLAYING, 7, 57, 20, 0),
    UI_DESC(0x8, UI_DESC_PLAYING, 7, 58, 20, 0),
    UI_DESC(0x8, UI_DESC_PLAYING, 7, 59, 20, 0),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 5, 20, 7),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 5, 20, 8),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 5, 20, 9),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 5, 20, 10),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 6, 20, 7),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 6, 20, 8),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 6, 20, 9),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 6, 20, 10),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 7, 20, 7),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 7, 20, 8),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 7, 20, 9),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 7, 20, 10),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 8, 20, 7),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 8, 20, 8),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 8, 20, 9),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 8, 20, 10),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 9, 20, 7),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 9, 20, 8),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 9, 20, 9),
    UI_DESC(0x15, UI_DESC_PLAYING, 7, 9, 20, 10),
    UI_DESC(0x5, UI_DESC_STOPPED, 7, 4, 20, 4),
    UI_DESC(0x5, UI_DESC_STOPPED, 7, 4, 20, 3),
    UI_DESC(0x5, UI_DESC_STOPPED, 7, 4, 20, 2),
    UI_DESC(0x5, UI_DESC_STOPPED, 7, 4, 20, 1),
    UI_DESC(0x5, UI_DESC_STOPPED, 7, 4, 20, 0),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 4, 20, 4),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 4, 20, 3),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 4, 20, 2),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 4, 20, 1),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 4, 20, 0),
    UI_DESC(0x4, UI_DESC_STOPPED, 7, 90, 20, 0),
    UI_DESC(0x4, UI_DESC_STOPPED, 7, 91, 20, 0),
    UI_DESC(0x4, UI_DESC_STOPPED, 7, 92, 20, 0),
    UI_DESC(0x4, UI_DESC_STOPPED, 7, 93, 20, 0),
    UI_DESC(0x4, UI_DESC_STOPPED, 7, 94, 20, 0),
    UI_DESC(0x3, UI_DESC_STOPPED, 7, 4, 20, 4),
    UI_DESC(0x3, UI_DESC_STOPPED, 7, 4, 20, 3),
    UI_DESC(0x3, UI_DESC_STOPPED, 7, 4, 20, 2),
    UI_DESC(0x3, UI_DESC_STOPPED, 7, 4, 20, 1),
    UI_DESC(0x3, UI_DESC_STOPPED, 7, 4, 20, 0),
    { UI_DESC_END },
};

static u16 hudHighScoreIcons[8] = { LANG_US_JP(0xB2, 0xB0), LANG_US_JP(0xAB, 0xA9), LANG_US_JP(0xAC, 0xAA), LANG_US_JP(0xAD, 0xAB), LANG_US_JP(0xAF, 0xAD), LANG_US_JP(0xAE, 0xAC), LANG_US_JP(0xB0, 0xAE), 0x0 };

static u16 hudHighScoreFrames[8] = { 0x6, 0x0, 0x1, 0x2, 0x4, 0x3, 0x5, 0x0 };

static u16 hudHighScoreDelays[5] = { 0x0, 0x4, 0x8, 0xC, 0x10 };

// The rows of minigameHudStartMovieRecords
enum {
    REC_START_MOVIE_TITLE,  // the game's name, from minigameHudStartMovieElements
};

UIRecordDescriptor minigameHudStartMovieRecords[3] = {
    UI_DESC(LANG_US_JP(0xA6, 0xA4), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xA5, 0xA3), UI_DESC_HIDDEN_PLAYING, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

u16 minigameHudStartMovieElements[8] = { LANG_US_JP(0xA6, 0xA4), LANG_US_JP(0x9F, 0x9D), LANG_US_JP(0xA0, 0x9E), LANG_US_JP(0xA1, 0x9F), LANG_US_JP(0xA3, 0xA1), LANG_US_JP(0xA2, 0xA0), LANG_US_JP(0xA4, 0xA2), 0x0 };

// The rows of minigameHudTargetPointsRecords
enum {
    REC_TARGET_DIGITS = 5,  // four digit rows, thousands first
};

UIRecordDescriptor minigameHudTargetPointsRecords[10] = {
    UI_DESC(LANG_US_JP(0x147, 0x149), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x148, 0x14A), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x146, 0x148), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x144, 0x146), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x142, 0x144), UI_DESC_PLAYING, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x143, 0x145), UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(LANG_US_JP(0x143, 0x145), UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(LANG_US_JP(0x143, 0x145), UI_DESC_STOPPED, 7, 2, 3, 4),
    UI_DESC(LANG_US_JP(0x143, 0x145), UI_DESC_STOPPED, 7, 2, 3, 5),
    { UI_DESC_END },
};

// The rows of minigameHudPitchesRemainingRecords
enum {
    REC_PITCHES_WARNING,  // plays when few pitches are left
    REC_PITCHES_COUNT,    // two digit rows
    REC_PITCHES_LAST,     // shown when one pitch or none is left
};

UIRecordDescriptor minigameHudPitchesRemainingRecords[5] = {
    UI_DESC(LANG_US_JP(0x14B, 0x14D), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x149, 0x14B), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x14C, 0x14E), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x14A, 0x14C), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudRoundCounterRecords
enum {
    REC_ROUND_BANNER,  // frame set per game
    REC_ROUND_INNING = 2,  // the inning and the limit, as digits
};

UIRecordDescriptor minigameHudRoundCounterRecords[4] = {
    UI_DESC(LANG_US_JP(0x13E, 0x140), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x13F, 0x141), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x13D, 0x13F), UI_DESC_STOPPED, 7, 1, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudCcsTimerRecords[3] = {
    UI_DESC(LANG_US_JP(0x137, 0x139), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x136, 0x138), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudPiranhaTimerRecords[3] = {
    UI_DESC(LANG_US_JP(0x133, 0x135), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x132, 0x134), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudStarTimerRecords[3] = {
    UI_DESC(LANG_US_JP(0x13A, 0x13C), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x139, 0x13B), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudPlayerMarkersRecords: one per player.
enum {
    REC_PLAYER_MARKER,
};

UIRecordDescriptor minigameHudPlayerMarkersRecords[5] = {
    UI_DESC(LANG_US_JP(0xB3, 0xB1), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xB3, 0xB1), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xB3, 0xB1), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xB3, 0xB1), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudBodStreakRecords. Row 1 shows a streak under 10, row 2 one of 10 or more.
enum {
    REC_BOD_STREAK_HAND,        // frame from the batter's hand
    REC_BOD_STREAK_ONE_DIGIT,
    REC_BOD_STREAK_TWO_DIGITS,
};

UIRecordDescriptor minigameHudBodStreakRecords[4] = {
    UI_DESC(LANG_US_JP(0x103, 0x102), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x101, 0x100), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x102, 0x101), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudBodKingBombBonusRecords
enum {
    REC_KING_BOMB_TITLE,
    REC_KING_BOMB_TOTAL,
};

UIRecordDescriptor minigameHudBodKingBombBonusRecords[3] = {
    UI_DESC(LANG_US_JP(0x164, 0x166), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x165, 0x167), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudBodStreakBonusRecords
enum {
    REC_STREAK_BONUS_TITLE,
    REC_STREAK_BONUS_NUMBERS,
};

UIRecordDescriptor minigameHudBodStreakBonusRecords[3] = {
    UI_DESC(LANG_US_JP(0x164, 0x166), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x162, 0x164), UI_DESC_STOPPED, 7, 0, 3, 1),
    { UI_DESC_END },
};

// The rows of minigameHudBodHomeRunPointsRecords. Rows 2 to 4 are the digits of the points, ones first.
enum {
    REC_HR_POINTS_TEXT,        // the text; its element depends on the number of digits
    REC_HR_POINTS_ONES = 2,
    REC_HR_POINTS_TENS,
    REC_HR_POINTS_HUNDREDS,
};

UIRecordDescriptor minigameHudBodHomeRunPointsRecords[6] = {
    UI_DESC(LANG_US_JP(0x107, 0x106), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x105, 0x104), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x106, 0x105), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x106, 0x105), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x106, 0x105), UI_DESC_STOPPED, 7, 0, 3, 3),
    { UI_DESC_END },
};

// The rows of minigameHudBodDistanceRecords
enum {
    REC_BOD_DISTANCE_DIGITS,  // three digit parts
};

UIRecordDescriptor minigameHudBodDistanceRecords[2] = {
    UI_DESC(LANG_US_JP(0x168, 0x16A), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudBodPitchRouletteRecords[10] = {
    UI_DESC(LANG_US_JP(0x156, 0x158), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x153, 0x155), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x158, 0x15A), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x150, 0x152), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x150, 0x152), UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x155, 0x157), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x151, 0x153), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x161, 0x163), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x160, 0x162), UI_DESC_PLAYING, 7, 7, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudWallBallScoreboardRecords. Each player has a run of rows at each of these.
enum {
    REC_WALL_BALL_CHARACTER = 0x11,  // one per player: the character's portrait
    REC_WALL_BALL_SCORE = 0x1D,      // four digit rows per player
};

UIRecordDescriptor minigameHudWallBallScoreboardRecords[50] = {
    UI_DESC(LANG_US_JP(0x4D, 0x4B), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x4E, 0x4C), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x4E, 0x4C), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x4E, 0x4C), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x4E, 0x4C), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x4C, 0x4A), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x4C, 0x4A), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x4C, 0x4A), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x4C, 0x4A), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 7, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 8, 3, 0),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 5, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 6, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 7, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 8, 3, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 13, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 14, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 15, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 16, 1, 0),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 5, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 6, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 7, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 8, 3, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 5, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 6, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 7, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 8, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 7),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 4, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudWallBallTurnsRemainingRecords
enum {
    REC_WALL_TURNS_ONES = 1,  // the turns left, as one digit
};

UIRecordDescriptor minigameHudWallBallTurnsRemainingRecords[5] = {
    UI_DESC(LANG_US_JP(0x118, 0x11A), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x117, 0x119), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x114, 0x116), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x115, 0x117), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudWallBallPointsPopupRecords[6] = {
    UI_DESC(LANG_US_JP(0x116, 0x118), UI_DESC_STOPPED, 9, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x112, 0x114), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x113, 0x115), UI_DESC_STOPPED, 9, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x119, 0x11B), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x11A, 0x11C), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudWallBallBowserPenaltyRecords. Each player has four digit rows, from thousands to ones.
enum {
    REC_BOWSER_PENALTY = 5,
};

UIRecordDescriptor minigameHudWallBallBowserPenaltyRecords[22] = {
    UI_DESC(LANG_US_JP(0x4D, 0x4B), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x57, 0x55), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x57, 0x55), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x57, 0x55), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x57, 0x55), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 1, 3, 1),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 1, 3, 2),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 1, 3, 3),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 3, 3, 1),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 3, 3, 2),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 3, 3, 3),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 4, 3, 1),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 4, 3, 2),
    UI_DESC(LANG_US_JP(0x56, 0x54), UI_DESC_STOPPED, 7, 4, 3, 3),
    { UI_DESC_END },
};

// The rows of minigameHudBarrelBatterChargeMeterRecords
enum {
    REC_CHARGE_METER_SEGMENT = 3,  // ten segments, lit one by one
    REC_CHARGE_METER_TEXT = 13,
};

UIRecordDescriptor minigameHudBarrelBatterChargeMeterRecords[15] = {
    UI_DESC(LANG_US_JP(0x120, 0x122), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x11E, 0x120), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x125, 0x127), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 1),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 2),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 3),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 4),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 5),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 6),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 7),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 8),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 9),
    UI_DESC(LANG_US_JP(0x122, 0x124), UI_DESC_PLAYING, 7, 1, 3, 10),
    UI_DESC(LANG_US_JP(0x126, 0x128), UI_DESC_PLAYING, 7, 1, 3, 11),
    { UI_DESC_END },
};

// The rows of minigameHudBarrelBatterPointsRecords
enum {
    REC_BARREL_POINTS_DIGITS = 1,  // four digit parts
};

UIRecordDescriptor minigameHudBarrelBatterPointsRecords[3] = {
    UI_DESC(LANG_US_JP(0x131, 0x133), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x130, 0x132), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudBarrelBatterBarrelsHitRecords
enum {
    REC_BARRELS_HIT_COUNT = 1,  // two digit parts
};

UIRecordDescriptor minigameHudBarrelBatterBarrelsHitRecords[3] = {
    UI_DESC(LANG_US_JP(0x12B, 0x12D), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x129, 0x12B), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudBarrelBatterBombBarrelRecords
enum {
    REC_BOMB_BARREL_DIGIT = 1,
};

UIRecordDescriptor minigameHudBarrelBatterBombBarrelRecords[3] = {
    UI_DESC(LANG_US_JP(0x12E, 0x130), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x12D, 0x12F), UI_DESC_STOPPED, 7, 0, 3, 0),
    { UI_DESC_END },
};

// The rows of minigameHudCcsScoreboardRecords. Each player has a run of rows at each of these.
enum {
    REC_CCS_CHARACTER = 0x11,  // one per player: the character's portrait
    REC_CCS_SCORE = 0x1D,      // two digit rows per player
};

UIRecordDescriptor minigameHudCcsScoreboardRecords[42] = {
    UI_DESC(LANG_US_JP(0x5E, 0x5C), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x51, 0x4F), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x51, 0x4F), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x52, 0x50), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x52, 0x50), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 7, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 8, 3, 0),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 5, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 6, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 7, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 8, 3, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 13, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 14, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 15, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 16, 1, 0),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 5, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 6, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 7, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 8, 3, 2),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 5, 3, 3),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 6, 3, 3),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 7, 3, 3),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 8, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 5),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 4, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudCcsTargetMarkersRecords[9] = {
    UI_DESC(LANG_US_JP(0x135, 0x137), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x135, 0x137), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x135, 0x137), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x135, 0x137), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x134, 0x136), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x134, 0x136), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x134, 0x136), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x134, 0x136), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

// The rows of starDashScoreboardRecords. Each player has a run of rows at each of these.
enum {
    REC_STAR_DASH_CHARACTER = 0x11,  // one per player: the character's portrait
    REC_STAR_DASH_SCORE = 0x1D,      // three digit rows per player
};

UIRecordDescriptor starDashScoreboardRecords[46] = {
    UI_DESC(LANG_US_JP(0x5E, 0x5C), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x54, 0x52), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x54, 0x52), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x55, 0x53), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x55, 0x53), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 7, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 8, 3, 0),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 5, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 6, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 7, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 8, 3, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 13, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 14, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 15, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 16, 1, 0),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 5, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 6, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 7, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 8, 3, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 5, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 6, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 7, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 8, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 6),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 4, 3, 0),
    { UI_DESC_END },
};

// The rows of piranhaPanicScoreboardRecords. Each player has a run of rows at each of these.
enum {
    REC_PIRANHA_CHARACTER = 0x11,  // one per player: the character's portrait
    REC_PIRANHA_SCORE = 0x15,      // three digit rows per player
};

UIRecordDescriptor piranhaPanicScoreboardRecords[38] = {
    UI_DESC(LANG_US_JP(0x50, 0x4E), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x4F, 0x4D), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x4F, 0x4D), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x4F, 0x4D), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x4F, 0x4D), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 7, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 8, 3, 0),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 5, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 6, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 7, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 8, 3, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 13, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 14, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 15, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 16, 1, 0),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 2),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 2),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 2),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 7, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 2),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 8, 3, 4),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 4, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor minigameHudGrandPrixRouletteRecords[DEMO_VALUE(24, 23)] = {
    UI_DESC(EU_VALUE(0x127, US_JP_DEMO(0x126, 0x122, 0x121)), UI_DESC_STOPPED, 22, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0x12F, US_JP_DEMO(0x12E, 0x12A, 0x129)), UI_DESC_STOPPED, 21, UI_NO_PARENT, 1, 0),
    UI_DESC(US_JP_DEMOS(0xC3, 0xC1, 0xC2, 0xC0), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xC5, 0xC3), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xCB, 0xC9), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0xCA, 0xC8), UI_DESC_STOPPED, 7, 3, 3, 1),
    UI_DESC(LANG_US_JP(0xC9, 0xC7), UI_DESC_STOPPED, 7, 3, 3, 2),
    UI_DESC(LANG_US_JP(0xC8, 0xC6), UI_DESC_STOPPED, 7, 3, 3, 3),
    UI_DESC(LANG_US_JP(0xC7, 0xC5), UI_DESC_STOPPED, 7, 3, 3, 4),
    UI_DESC(LANG_US_JP(0xC6, 0xC4), UI_DESC_STOPPED, 7, 3, 3, 5),
    UI_DESC(LANG_US_JP(0xC4, 0xC2), UI_DESC_STOPPED, 7, 9, 3, 0),
    UI_DESC(LANG_US_JP(0xC4, 0xC2), UI_DESC_STOPPED, 7, 8, 3, 0),
    UI_DESC(LANG_US_JP(0xC4, 0xC2), UI_DESC_STOPPED, 7, 7, 3, 0),
    UI_DESC(LANG_US_JP(0xC4, 0xC2), UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0xC4, 0xC2), UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(LANG_US_JP(0xC4, 0xC2), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_PLAYING, 7, 10, 3, 0),
    UI_DESC(LANG_US_JP(0x38, 0x36), UI_DESC_PLAYING, 7, 11, 3, 0),
    UI_DESC(LANG_US_JP(0x39, 0x37), UI_DESC_PLAYING, 7, 12, 3, 0),
    UI_DESC(LANG_US_JP(0x3B, 0x39), UI_DESC_PLAYING, 7, 13, 3, 0),
    UI_DESC(LANG_US_JP(0x3A, 0x38), UI_DESC_PLAYING, 7, 14, 3, 0),
    UI_DESC(LANG_US_JP(0x3C, 0x3A), UI_DESC_PLAYING, 7, 15, 3, 0),
#if VERSION < VERSION_JP // only the demos have this record, which plays while the wheel spins
    UI_DESC(LANG_US_JP(0xC3, 0xC1), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
#endif
    { UI_DESC_END },
};

u8 resultCodeEncodeTable[9][16] = {
    { 16, 23, 2, 15, 24, 6, 9, 20, 5, 13, 7, 22, 12, 18, 17, 0 },
    { 12, 1, 11, 2, 24, 10, 8, 6, 9, 19, 25, 21, 20, 5, 4, 14 },
    { 9, 6, 2, 20, 11, 24, 23, 10, 4, 17, 7, 15, 18, 1, 0, 5 },
    { 19, 6, 4, 9, 0, 8, 3, 7, 21, 24, 15, 17, 25, 12, 10, 22 },
    { 5, 22, 19, 13, 0, 10, 3, 24, 9, 4, 15, 18, 7, 1, 17, 20 },
    { 12, 15, 23, 7, 0, 5, 20, 2, 25, 19, 24, 17, 8, 14, 6, 10 },
    { 17, 18, 2, 13, 8, 25, 12, 15, 23, 3, 21, 5, 7, 6, 9, 24 },
    { 7, 17, 25, 16, 8, 4, 11, 21, 2, 0, 5, 13, 10, 20, 23, 12 },
    { 20, 1, 3, 17, 25, 23, 5, 22, 2, 16, 9, 8, 15, 19, 0, 11 },
};

// The rows of resultCodeRecords
enum {
    REC_RESULT_CODE_BANNER = 0,
    REC_RESULT_CODE_CHAR = 2,  // one row per character of the code
};

UIRecordDescriptor resultCodeRecords[19] = {
    UI_DESC(US_JP_DEMOS(0xBE, 0xBC, 0xBD, 0xBB), UI_DESC_STOPPED, 2, UI_NO_PARENT, 3, 0),
    UI_DESC(US_JP_DEMOS(0xC1, 0xBF, 0xC0, 0xBE), UI_DESC_STOPPED, 2, UI_NO_PARENT, 3, 0),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 15),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 14),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 13),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 12),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 11),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 10),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 9),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 8),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 7),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 6),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 5),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 4),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 3),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 2),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 1),
    UI_DESC(US_JP_DEMOS(0xC0, 0xBE, 0xBF, 0xBD), UI_DESC_PLAYING, 2, 1, 3, 0),
    { UI_DESC_END },
};

static inline u32 hudRecordFrame(MinigameResultsHudScene* scene, u32 i) {
    return UI_FRAME_NUMBER(UI_RECORD(scene, i)->frame);
}

// Pitch type 5 in bOD_bB_pitchRouletteTypes means one pitch type is picked at random (the roulette slot is 5, the sixth of seven).
#define BOD_ROULETTE_RANDOM_PITCH_TYPE 5
// The random pick is one of the five barrel batter pitch types (BARREL_BATTER_PITCH_NUM_*).
#define BOD_RANDOM_PITCH_TYPE_COUNT 5
// Number of slots on the pitch roulette. The slot index wraps after the last one.
#define BOD_ROULETTE_SLOT_COUNT 7

static inline u32 hudRecordFinished(UIRecord* rec) {
    return rec->animResult == 2;
}

// .text:0x0012D1F4 size:0x960
void minigameHudSpawnScenes(void) {
    u8 status = g_GameLogic.gameStatus;
    DrawingSceneStruct* node;

    if (status == GAME_STATUS_MINIGAME_SELECT || (u8)(status - GAME_STATUS_TOY_STADIUM_LOAD) <= 4
        || status == GAME_STATUS_0x28) {
        minigameHudMenuGraphics();
    } else if (status == GAME_STATUS_0x26) {
        if (g_GameLogic.gameStatusStep == MINIGAME_GRAND_PRIX_TALLY_STEP_WAIT_FIRST_PAGE && g_GameLogic.framesInGameStatus_copy == 0) {
            ((ToyFieldPointsTallyScene*)insertSceneTask(minigame_pointsTally, 2))->isGrandPrix = 1;
        }
    } else if (status == GAME_STATUS_0x29) {
        if (g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] == 0 && g_GameLogic.framesOfExitingToMenu == 0) {
            insertSceneTask(minigameHudBannerInit, 2);
        }
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_0) {
            node = insertSceneTask(minigameHudGrandPrixRoulette, 2);
            g_Minigame.resultsScene = (MinigameResultsScene*)node;
        }
    } else {
        if (status == GAME_STATUS_MINIGAME_POST_MENU) {
            if (pauseControl.state == MINIGAME_PAUSE_STATE_OPENING) {
                insertSceneTask(pauseOptionList_init, 2);
            }
        } else {
            g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] = 0;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME || g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
            minigameHudEndGameGraphics();
        } else if (g_GameLogic.gameStatus == GAME_STATUS_0x24) {
            if (g_GameLogic.gameStatusStep == MINIGAME_RESULTS_STEP_WAIT_SCENE && g_GameLogic.framesInGameStatus_copy == 0) {
                if (g_Minigame.humanPlayerCount == 1) {
                    insertSceneTask(mm_DrawResultCode, 2);
                }
                node = insertSceneTask(minigameHudResultsScene, 2);
                g_Minigame.resultsScene = (MinigameResultsScene*)node;
            }
            if (g_GameLogic.gameStatusStep == MINIGAME_RESULTS_STEP_WAIT_BEFORE_PROMPT && g_GameLogic.framesInGameStatus_copy == 0) {
                insertSceneTask(minigameHudHighScoreTable, 2);
            }
        } else if (g_GameLogic.gameStatus == GAME_STATUS_0x27) {
            minigameHudGraphics0x27();
        } else if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE) {
            if (sceneTransition.done != 0 && g_Minigame.startMovieHudInd == 0) {
                insertSceneTask(minigameHudStartMovie, 2);
            }
        }
        if (g_Minigame.pauseInd != 0) {
            if (pauseControl.menuFrames == 1 && g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] == 0) {
                insertSceneTask(pauseSubPanel_init, 2);
            }
            if (pauseControl.state == MINIGAME_PAUSE_STATE_HELP_BANNER) {
                if (pauseControl.minigameHelpState == MINIGAME_PAUSE_HELP_STAGE_SPAWN) {
                    insertSceneTask(minigameHudPauseHelpBannerInit, 2);
                }
            } else if (pauseControl.state == MINIGAME_PAUSE_STATE_HELP_PAGES) {
                if (pauseControl.minigameHelpState == MINIGAME_PAUSE_HELP_STAGE_SPAWN) {
                    insertSceneTask(minigameHudHelpInit, 2);
                }
            } else if (g_MatchHudState[MATCH_HUD_PAUSE_OPTIONS_OPEN] == 0) {
                insertSceneTask(pauseOptionList_init, 2);
            }
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            minigameHudSpawnBobombDerby();
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
            minigameHudSpawnWallBall();
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            minigameHudSpawnBarrelBatter();
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
            minigameHudSpawnChainChompSprint();
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
            minigameHudSpawnStarDash();
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
            minigameHudSpawnPiranhaPanic();
        }
    }
}

// .text:0x0012CA90 size:0x764
void minigameHudMenuGraphics(void) {
    if (g_GameLogic.gameStatus >= GAME_STATUS_MINIGAME_SELECT && g_GameLogic.gameStatus <= GAME_STATUS_0x20
        && g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] == 0 && g_GameLogic.framesOfExitingToMenu == 0) {
        insertSceneTask(minigameHudBannerInit, 2);
        insertSceneTask(initMenuHeaderScene, 2);
        if (g_Minigame.challengeModeInd != 0) {
            SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_CHARACTER_SELECT);
        } else {
            SET_MENU(MENU_HEADER_MINIGAME_SELECT);
        }
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_SELECT) {
        if (g_GameLogic.gameStatusStep == MINIGAME_SELECT_STEP_WAIT_FADE_IN && g_GameLogic.framesInGameStatus_copy == 0) {
            insertSceneTask(minigameHudSelectMenuInit, 2);
            if (g_MatchHudState[MATCH_HUD_MENU_INFO_SHOWN] == 0) {
                insertSceneTask(minigameHudSelectInfoInit, 2);
            }
        }
        if (g_GameLogic.gameStatusStep == MINIGAME_SELECT_STEP_EXIT_PROMPT && g_GameLogic.framesInGameStatus_copy == 1) {
            messageBox_open(0, 1, 1, TEXT_BANK_MENUS, TEXT_MENUS_QUIT_PROMPT);
            insertSceneTask(messageBox_init, 2);
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT) {
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_FADE_IN && g_GameLogic.framesInGameStatus_copy == 0) {
            if (g_MatchHudState[MATCH_HUD_BYTE(0xDC)] == 0 && g_Minigame.charReselectInd == 0) {
                insertSceneTask(charGrid_init, 2);
                g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 1;
            }
            if (g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] != 1) {
                insertSceneTask(minigameHudCharSelectInit, 2);
            }
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_PICK) {
            if (g_MatchHudState[MATCH_HUD_BYTE(0xDC)] == 0 && g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DIFFICULTY && g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM
                && g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_ADD_OPPONENTS_RANDOM) {
                insertSceneTask(charGrid_init, 2);
                g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 1;
            }
            if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_COUNT && g_GameLogic.framesInGameStatus_copy == 1) {
                insertSceneTask(minigameHudExtraOpponentInit, 2);
            }
            if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_DIFFICULTY || g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM) {
                if (g_GameLogic.framesInGameStatus_copy == 1 && g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_DIFFICULTY) {
                    charGrid_close(0);
                    g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 0;
                    if (g_Minigame.challengeModeInd != 0) {
                        insertSceneTask(minigameHudChallengeDifficultyInit, 2);
                    } else {
                        insertSceneTask(minigameHudDifficultyInit, 2);
                    }
                }
#if VERSION >= VERSION_JP // the demos keep the character select header while the difficulty is chosen
                if (g_Minigame.grandPrixInd == 0) {
                    if (g_Minigame.challengeModeInd != 0) {
                        SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_DIFFICULTY);
                    } else {
                        SET_MENU(MENU_HEADER_MINIGAME_DIFFICULTY);
                    }
                }
#endif
            } else if (g_Minigame.charSelectState < MINIGAME_CHAR_SELECT_STATE_OPPONENT_STRENGTH) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    if (g_Minigame.challengeModeInd != 0) {
                        SET_MENU(MENU_HEADER_CHALLENGE_TOY_FIELD_CHARACTER_SELECT);
                    } else if (isAnySuperstarAvailable()) {
                        SET_MENU(MENU_HEADER_TOY_FIELD_CHARACTER_SELECT_SUPERSTARS);
                    } else {
                        SET_MENU(MENU_HEADER_TOY_FIELD_CHARACTER_SELECT);
                    }
                } else {
                    if (g_Minigame.challengeModeInd != 0) {
                        SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_CHARACTER_SELECT);
                    } else if (isAnySuperstarAvailable()) {
                        SET_MENU(MENU_HEADER_MINIGAME_CHARACTER_SELECT_SUPERSTARS);
                    } else {
                        SET_MENU(MENU_HEADER_MINIGAME_CHARACTER_SELECT);
                    }
                }
            }
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_START) {
            charGrid_close(1);
            g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 0;
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_EXIT_PROMPT) {
            charGrid_close(0);
            g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 0;
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_READY) {
        if (g_GameLogic.gameStatusStep == MINIGAME_READY_STEP_LOAD_SOUND && g_GameLogic.framesInGameStatus_copy == 0) {
            insertSceneTask(minigameHudHelpInit, 2);
            if (g_Minigame.retryInd != 0 || g_Minigame.grandPrixInd != 0) {

                insertSceneTask(initMenuHeaderScene, 2);
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                if (g_Minigame.challengeModeInd != 0) {
                    SET_MENU(MENU_HEADER_CHALLENGE_TOY_FIELD_RULES);
                } else {
                    SET_MENU(MENU_HEADER_TOY_FIELD_RULES);
                }
            } else {
                if (g_Minigame.challengeModeInd != 0) {
                    SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_RULES);
                } else if (g_Minigame.grandPrixInd != 0) {
                    SET_MENU(MENU_HEADER_GRAND_PRIX_NEXT_GAME);
                } else {
                    SET_MENU(MENU_HEADER_MINIGAME_RULES);
                }
            }
            if (g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] == 0) {
                insertSceneTask(minigameHudBannerInit, 2);
            }
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_0x28) {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_1) {
            insertSceneTask(minigameHudHelpInit, 2);
            SET_MENU(MENU_HEADER_GRAND_PRIX_START);
        }
    }
}

// .text:0x0012C984 size:0x10C
void minigameHudSpawnBobombDerby(void) {
    if (g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] != 0) {
        memset(&g_Minigame.bOD_pitchTypeReadyInd, 0, 0xE);
        insertSceneTask(minigameHudBodPitchRoulette, 2);
        if (g_Minigame.multiPlayerInd != 0) {
            insertSceneTask(minigameHudRoundCounter, 2);
        }
        insertSceneTask(minigameHudPitchesRemaining, 2);
        insertSceneTask(minigameHudBodHomeRunPoints, 2);
        insertSceneTask(minigameHudBodDistance, 2);
        insertSceneTask(minigameHudBodStreak, 2);
        insertSceneTask(minigameHudTargetPoints, 2);
        insertSceneTask(minigameHud_atBatScores, 2);
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        insertSceneTask(minigameHudEventBannerInit, 2);
    }
    manageEventStates();
}

// .text:0x0012C868 size:0x11C
void minigameHudSpawnWallBall(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING) {
        memset(&g_Minigame.bOD_pitchTypeReadyInd, 0, 0xE);
        insertSceneTask(minigameHudWallBallBowserPenalty, 2);
        insertSceneTask(minigameHudWallBallPointsPopup, 2);
        if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0
            && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            insertSceneTask(minigameHudWallBallTurnsRemaining, 2);
        } else {
            insertSceneTask(minigameHudRoundCounter, 2);
            insertSceneTask(minigameHudPlayerMarkers, 2);
        }
        insertSceneTask(minigameHudTargetPoints, 2);
        insertSceneTask(minigameHudWallBallScoreboard, 2);
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        insertSceneTask(minigameHudEventBannerInit, 2);
        insertSceneTask(pitchChargeGaugeHud_init, 2);
    }
}

// .text:0x0012C74C size:0x11C
void minigameHudSpawnBarrelBatter(void) {
    if (g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] != 0) {
        memset(&g_Minigame.bOD_pitchTypeReadyInd, 0, 0xE);
        if (g_Minigame.multiPlayerInd == 0) {
            insertSceneTask(minigameHudBarrelBatterBombBarrel, 2);
        }
        insertSceneTask(minigameHudBarrelBatterBarrelsHit, 2);
        insertSceneTask(minigameHudBarrelBatterPoints, 2);
        insertSceneTask(minigameHudBarrelBatterChargeMeter, 2);
        if (g_Minigame.multiPlayerInd != 0) {
            insertSceneTask(minigameHudRoundCounter, 2);
        }
        insertSceneTask(minigameHudPitchesRemaining, 2);
        insertSceneTask(minigameHudTargetPoints, 2);
        insertSceneTask(minigameHud_atBatScores, 2);
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        insertSceneTask(minigameHudEventBannerInit, 2);
    }
}

// .text:0x0012C684 size:0xC8
void minigameHudSpawnChainChompSprint(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING
        && g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_0) {
        memset(&g_Minigame.bOD_pitchTypeReadyInd, 0, 0xE);
        insertSceneTask(minigameHudPlayerMarkers, 2);
        insertSceneTask(minigameHudTimer, 2);
        insertSceneTask(minigameHudCcsTargetMarkers, 2);
        insertSceneTask(minigameHudTargetPoints, 2);
        insertSceneTask(minigameHudCcsScoreboard, 2);
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        insertSceneTask(minigameHudEventBannerInit, 2);
    }
}

// .text:0x0012C5CC size:0xB8
void minigameHudSpawnStarDash(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING
        && g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_0) {
        memset(&g_Minigame.bOD_pitchTypeReadyInd, 0, 0xE);
        insertSceneTask(minigameHudPlayerMarkers, 2);
        insertSceneTask(minigameHudTimer, 2);
        insertSceneTask(minigameHudTargetPoints, 2);
        insertSceneTask(minigameHudStarDashScoreboard, 2);
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        insertSceneTask(minigameHudEventBannerInit, 2);
    }
}

// .text:0x0012C514 size:0xB8
void minigameHudSpawnPiranhaPanic(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING
        && g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_0) {
        memset(&g_Minigame.bOD_pitchTypeReadyInd, 0, 0xE);
        insertSceneTask(minigameHudPlayerMarkers, 2);
        insertSceneTask(minigameHudTimer, 2);
        insertSceneTask(minigameHudTargetPoints, 2);
        insertSceneTask(minigameHudPiranhaPanicScoreboard, 2);
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        insertSceneTask(minigameHudEventBannerInit, 2);
    }
}

// The scene of minigameHudBannerInit and minigameHudBannerUpdate.
typedef struct MinigameBannerScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 currentElement;  // the banner element to show
    /*0x1E*/ u16 swapping;        // 1 while the shown element animates out
} MinigameBannerScene;

// .text:0x0012C3F0 size:0x124
void minigameHudBannerInit(void) {
    MinigameBannerScene* scene = (MinigameBannerScene*)currentDrawingItem;
    u16 element;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBannerRecords);
    g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] = 1;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_SELECT || g_GameLogic.gameStatus == GAME_STATUS_0x1B
            || g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_LOAD) {
            element = minigameHudBannerElements[0];
        } else {
            element = minigameHudBannerElements[1];
        }
    } else if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
        element = minigameHudBannerElements[4];
    } else {
        element = minigameHudBannerElements[3];
    }
    UI_RECORD(scene, 1)->elementIndex = element;
    UI_RECORD(scene, 1)->frame = UI_FRAME(0x28);
    scene->currentElement = element;
    scene->swapping = 0;
    currentDrawingItem->func = minigameHudBannerUpdate;
}

// .text:0x0012C1AC size:0x244
void minigameHudBannerUpdate(void) {
    MinigameBannerScene* scene = (MinigameBannerScene*)currentDrawingItem;
    u16 element;
    u8 status;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES
        || g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        status = g_GameLogic.gameStatus;
        if (status == GAME_STATUS_GAME_START_MOVIE) {
            goto remove;
        }
        if (status == GAME_STATUS_0x28 || status == GAME_STATUS_MINIGAME_READY) {
            element = minigameHudBannerElements[2];
        } else if (status == GAME_STATUS_0x1B || status == GAME_STATUS_MINIGAME_SELECT
                   || status == GAME_STATUS_TOY_STADIUM_LOAD) {
            element = minigameHudBannerElements[0];
        } else {
            element = minigameHudBannerElements[1];
        }
    } else {
        if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_MENU) {
            goto remove;
        }
        if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
            element = minigameHudBannerElements[4];
        } else {
            element = minigameHudBannerElements[3];
        }
    }
    if (scene->currentElement != element) {
        scene->currentElement = element;
        scene->swapping = 1;
        UI_RECORD(scene, 2)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 2)->frame = 0;
        UI_RECORD(scene, 3)->elementIndex = element;
        UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
    } else if (scene->swapping != 0) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) == 0) {
            UI_RECORD(scene, 2)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 1)->elementIndex = scene->currentElement;
            UI_RECORD(scene, 0)->frame = UI_FRAME(0x28);
            UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
            scene->swapping = 0;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] = 0;
    menuNumber.removeNow = 1;
}

// The scene of minigameHudSelectInfoInit and minigameHudSelectInfoUpdate. The state is MINIGAME_SELECT_INFO_STATE.
typedef struct MinigameSelectInfoScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 _18;
    /*0x1A*/ u16 _1A;
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 textBlock;         // text block, freed when the banner is removed
    /*0x20*/ u16 shownSelection;    // the practice type, or the game ID, last drawn
    /*0x22*/ u16 selectionChanged;  // 1 once the cursor moves off shownSelection
} MinigameSelectInfoScene;

// .text:0x0012BFE8 size:0x1C4
void minigameHudSelectInfoInit(void) {
    MinigameSelectInfoScene* scene = (MinigameSelectInfoScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudSelectInfoRecords);
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            UI_RECORD(scene, 5)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 6)->flags &= ~UI_FLAG_VISIBLE;
        } else {
            UI_RECORD(scene, 5)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 6)->flags &= ~UI_FLAG_VISIBLE;
        }
    }
    g_MatchHudState[MATCH_HUD_MENU_INFO_SHOWN] = 1;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        scene->shownSelection = g_Practice.selectedPracticeType;
        UI_RECORD(scene, 3)->elementIndex = 0x5F;
        UI_RECORD(scene, 4)->elementIndex = 0x5C;
    } else {
        scene->shownSelection = DEMO_VALUE(g_Minigame.GameMode_MiniGame, minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor]);
        UI_RECORD(scene, 3)->elementIndex = 0x5E;
        UI_RECORD(scene, 4)->elementIndex = 0x5B;
    }
    scene->_1A = 0;
    scene->state = MINIGAME_SELECT_INFO_STATE_SETUP;
    scene->selectionChanged = 0;
    currentDrawingItem->func = minigameHudSelectInfoUpdate;
}

// .text:0x0012BB64 size:0x484
void minigameHudSelectInfoUpdate(void) {
    MinigameSelectInfoScene* scene = (MinigameSelectInfoScene*)currentDrawingItem;
    u32 mode;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    mode = g_d_GameSettings.GameModeSelected;
    if (mode == GAME_TYPE_PRACTICE) {
        if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
            goto remove;
        }
        if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_MENU) {
            goto remove;
        }
    } else if (g_GameLogic.gameStatus != GAME_STATUS_MINIGAME_SELECT) {
        goto remove;
    }
    if (mode == GAME_TYPE_PRACTICE) {
        UI_RECORD(scene, 3)->frame = UI_FRAME(minigameHudSelectInfoPracticeFrames[g_Practice.selectedPracticeType][0]);
        UI_RECORD(scene, 4)->frame = UI_FRAME(minigameHudSelectInfoPracticeFrames[g_Practice.selectedPracticeType][1]);
        if (scene->shownSelection != g_Practice.selectedPracticeType) {
            scene->selectionChanged = 1;
        }
    } else {
#if VERSION >= VERSION_JP // the demos read the chosen minigame instead of the cursor, and unlock the last two together
        if (g_d_GameSettings.minigameUnlockLevel < 1
            && (minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor] == MINI_GAME_ID_STAR_DASH
                || minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor] == MINI_GAME_ID_MARIO_GRAND_PRIX)) {
            UI_RECORD(scene, 3)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[0][0]);
            UI_RECORD(scene, 4)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[0][1]);
        } else if (g_d_GameSettings.minigameUnlockLevel < 2 && minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor] == MINI_GAME_ID_MARIO_GRAND_PRIX) {
            UI_RECORD(scene, 3)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[0][0]);
            UI_RECORD(scene, 4)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[0][1]);
        } else {
            UI_RECORD(scene, 3)->frame =
                UI_FRAME(minigameHudSelectInfoGameFrames[minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor]][0]);
            UI_RECORD(scene, 4)->frame =
                UI_FRAME(minigameHudSelectInfoGameFrames[minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor]][1]);
        }
        if (scene->shownSelection != minigameSelectMenuGameIDs[(s8)g_Minigame.selectMenuCursor]) {
            scene->selectionChanged = 1;
        }
#else
        if (g_d_GameSettings.minigameUnlockLevel == 0
            && (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_MARIO_GRAND_PRIX)) {
            UI_RECORD(scene, 3)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[0][0]);
            UI_RECORD(scene, 4)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[0][1]);
        } else {
            UI_RECORD(scene, 3)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[g_Minigame.GameMode_MiniGame][0]);
            UI_RECORD(scene, 4)->frame = UI_FRAME(minigameHudSelectInfoGameFrames[g_Minigame.GameMode_MiniGame][1]);
        }
        if (scene->shownSelection != g_Minigame.GameMode_MiniGame) {
            scene->selectionChanged = 1;
        }
#endif
    }
    if (scene->state == MINIGAME_SELECT_INFO_STATE_SETUP) {
        scene->state = MINIGAME_SELECT_INFO_STATE_SLIDE_IN;
    } else if (scene->state == MINIGAME_SELECT_INFO_STATE_SLIDE_IN) {
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 2)->frame) >= 0xE) {
            scene->state = MINIGAME_SELECT_INFO_STATE_IDLE;
        }
    } else if (scene->state == MINIGAME_SELECT_INFO_STATE_IDLE) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FREEPLAY && g_Practice.practiceState == PRACTICE_STATE_3) {
                scene->state = MINIGAME_SELECT_INFO_STATE_SLIDE_OUT;
            }
        } else if (g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT) {
            if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_6 && g_Minigame.charSelectOpponentSlot == 0x1F) { // never true: the slot is -1 to 3
                scene->state = MINIGAME_SELECT_INFO_STATE_SLIDE_OUT;
            }
        } else if (g_GameLogic.gameStatus == GAME_STATUS_0x20) {
            if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_5) {
                scene->state = MINIGAME_SELECT_INFO_STATE_SLIDE_OUT;
            }
        }
    } else if (scene->state == MINIGAME_SELECT_INFO_STATE_SLIDE_OUT) {
        UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 2)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 6)->frame) > 9) {
                UI_RECORD(scene, 6)->frame = UI_FRAME(9);
            }
            UI_RECORD(scene, 6)->playMode = UI_PLAY_BACKWARD;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    text_freeBlock(scene->textBlock);
    detachSceneText(scene);
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_MENU_INFO_SHOWN] = 0;
}

// The scene of minigameHudCharSelectInit and minigameHudCharSelectUpdate. The state is MINIGAME_CHAR_SELECT_HUD_STATE.
typedef struct MinigameCharSelectHudScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 framesOpen;   // counts up every frame from the spawn
    /*0x1A*/ u16 stateFrames;  // counts up every frame; set to 0 when the close or done step starts
    /*0x1C*/ u16 state;
} MinigameCharSelectHudScene;

// .text:0x0012B7A0 size:0x3C4
void minigameHudCharSelectInit(void) {
    MinigameCharSelectHudScene* scene = (MinigameCharSelectHudScene*)currentDrawingItem;
    int i;

    scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_SETUP;
    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudCharSelectRecords);
    i = 0;
    do {
        overrideUIPartTexture(scene, i + 0xD, 1, 0x1A, i);
        UI_RECORD_AT(scene, 0x32, i)->frame = UI_FRAME(i);
        UI_RECORD_AT(scene, 0x3E, i)->frame = UI_FRAME(0x36);
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
    i = 0;
    do {
        overrideUIPartTexture(scene, i + 0x44, 1, 0x3C, i);
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        if (g_Minigame.challengeModeInd != 0) {
            SET_MENU(MENU_HEADER_CHALLENGE_TOY_FIELD_CHARACTER_SELECT);
        } else if (isAnySuperstarAvailable()) {
            SET_MENU(MENU_HEADER_TOY_FIELD_CHARACTER_SELECT_SUPERSTARS);
        } else {
            SET_MENU(MENU_HEADER_TOY_FIELD_CHARACTER_SELECT);
        }
    } else {
        if (g_Minigame.challengeModeInd != 0) {
            SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_CHARACTER_SELECT);
        } else if (isAnySuperstarAvailable()) {
            SET_MENU(MENU_HEADER_MINIGAME_CHARACTER_SELECT_SUPERSTARS);
        } else {
            SET_MENU(MENU_HEADER_MINIGAME_CHARACTER_SELECT);
        }
    }
    if (g_Minigame.challengeModeInd != 0) {
        UI_RECORD(scene, 0x48)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0x48)->elementIndex = minigameHudCharSelectChallengeElements[g_d_GameSettings.minigameID];
        for (i = 2; i < 5; i++) {
            UI_RECORD(scene, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 4, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 12, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    }
    g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] = 1;
    scene->framesOpen = 0;
    scene->stateFrames = 0;
    currentDrawingItem->func = minigameHudCharSelectUpdate;
}

// .text:0x0012A910 size:0xE90
void minigameHudCharSelectUpdate(void) {
    MinigameCharSelectHudScene* scene = (MinigameCharSelectHudScene*)currentDrawingItem;
    UIRecord* rec;
    u32 status;
    int i;
    int j;
    int count;
    int last;
    int active;

    scene->framesOpen++;
    scene->stateFrames++;
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    status = g_GameLogic.gameStatus;
    if (status != GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT && status != GAME_STATUS_0x20
        && (status != GAME_STATUS_0x1F || g_GameLogic.gameStatusStep != TRANSITION_CALCULATION_TYPE_0)) {
        goto remove;
    }
    if (scene->state == MINIGAME_CHAR_SELECT_HUD_STATE_SETUP) {
        scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_INTRO;
    } else if (scene->state == MINIGAME_CHAR_SELECT_HUD_STATE_INTRO) {
        rec = UI_RECORD(scene, 0);
        if ((s32)UI_FRAME_NUMBER(rec->frame) >= minigameHudCharSelectFrame[0]) {
            rec->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 17)->playMode = UI_PLAY_STOP;
            scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_SELECT;
        }
    } else if (scene->state == MINIGAME_CHAR_SELECT_HUD_STATE_SELECT) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN) {
                if (g_Minigame.selectSlots[i].charID >= 0 && g_Minigame.selectSlots[i].charReadyInd != 0) {
                    UI_RECORD_AT(scene, 9, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    rec = UI_RECORD_AT(scene, 9, i);
                    if ((s32)UI_FRAME_NUMBER(rec->frame) < 10) {
                        rec->playMode = UI_PLAY_FORWARD;
                    } else if ((s32)UI_FRAME_NUMBER(rec->frame) > 10) {
                        rec->playMode = UI_PLAY_BACKWARD;
                    } else {
                        rec->playMode = UI_PLAY_STOP;
                    }
                }
                UI_RECORD_AT(scene, 13, i)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, 1, i)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD_AT(scene, 9, i)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD_AT(scene, 13, i)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD_AT(scene, 1, i)->playMode = UI_PLAY_BACKWARD;
            }
        }
        for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
            if (g_Minigame.selectSlotState[j] == MINIGAME_SLOT_STATE_HUMAN) {
                overrideUIPartTexture(scene, j + 0xD, 1, 0x1A, j);
            } else if (g_Minigame.selectSlotState[j] == MINIGAME_SLOT_STATE_CPU) {
                overrideUIPartTexture(scene, j + 0xD, 1, 0x1A, j + 4);
            }
        }
        if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_STRENGTH) {
            UI_RECORD(scene, 66)->anchorSub = 3 - g_Minigame.charSelectOpponentSlot;
            UI_RECORD(scene, 67)->anchorSub = 3 - g_Minigame.charSelectOpponentSlot;
            UI_RECORD(scene, 66)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 67)->playMode = UI_PLAY_FORWARD;
            for (i = 0; i < 4; i++) {
                if (g_Minigame.playerSlots.aiStrength[g_Minigame.charSelectOpponentSlot] == i) {
                    UI_RECORD_AT(scene, 68, i)->playMode = UI_PLAY_FORWARD;
                    if ((s32)UI_FRAME_NUMBER(UI_RECORD_AT(scene, 68, i)->frame) >= 50) {
                        UI_RECORD_AT(scene, 68, i)->frame = UI_FRAME(10);
                    }
                } else {
                    UI_RECORD_AT(scene, 68, i)->playMode = UI_PLAY_STOP;
                    UI_RECORD_AT(scene, 68, i)->frame = 0;
                }
            }
        } else {
            UI_RECORD(scene, 66)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 67)->playMode = UI_PLAY_BACKWARD;
        }
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_6) {
            count = 0;
            for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
                if (g_Minigame.selectSlotState[j] == MINIGAME_SLOT_STATE_HUMAN) {
                    last = j;
                    count++;
                }
            }
            if (count > 1 || g_Minigame.grandPrixInd != 0 || g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_MULTI_DONE;
                g_MatchHudState[MATCH_HUD_BYTE(0xDB)] = 4;
            } else {
                scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_SOLO_DONE;
                g_MatchHudState[MATCH_HUD_BYTE(0xDB)] = last;
            }
            scene->stateFrames = 0;
        } else if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_3) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
                scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_CLOSE_WAIT;
                scene->stateFrames = 0;
            }
        }
    } else if (scene->state == MINIGAME_CHAR_SELECT_HUD_STATE_CLOSE_WAIT) {
        if (scene->stateFrames == 1) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 17)->playMode = UI_PLAY_FORWARD;
        }
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 30) {
            goto remove;
        }
    } else if (scene->state == MINIGAME_CHAR_SELECT_HUD_STATE_RESUME_WAIT) {
        if (scene->stateFrames >= FRAMES(30)) {
            if (g_MatchHudState[MATCH_HUD_BYTE(0xDB)] != 4) {
                UI_RECORD(scene, 0)->elementIndex = minigameHudCharSelectElement[0];
                UI_RECORD(scene, 0)->frame = UI_FRAME(minigameHudCharSelectFrame[0]);
                UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, 17)->elementIndex = minigameHudCharSelectElement[0];
                UI_RECORD(scene, 17)->frame = UI_FRAME(minigameHudCharSelectFrame[0]);
                UI_RECORD(scene, 17)->playMode = UI_PLAY_STOP;
            }
            scene->state = MINIGAME_CHAR_SELECT_HUD_STATE_SELECT;
        }
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        active = FALSE;
        if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN) {
            if (g_Minigame.challengeModeInd == 0 || i == g_d_GameSettings.humanMinigameSlot) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    if (g_Minigame.selectSlots[i].charID >= 0) {
                        active = TRUE;
                    }
                } else if (g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM || (s8)g_Minigame.soloPlayerSlot == i) {
                    active = TRUE;
                }
            }
        }
        if (active) {
            UI_RECORD_AT(scene, 18, i)->playMode = UI_PLAY_FORWARD;
        } else {
            UI_RECORD_AT(scene, 18, i)->playMode = UI_PLAY_BACKWARD;
        }
#if VERSION >= VERSION_US
        if (g_Minigame.selectSlots[i].charID < 0 || g_Minigame.selectSlots[i].charReadyInd == 0) {
#else
        if (g_Minigame.selectSlots[i].charID < 0) {
#endif
            UI_RECORD_AT(scene, 18, i)->flags &= ~UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT(scene, 18, i)->flags |= UI_FLAG_VISIBLE;
        }
        UI_RECORD_AT(scene, 22, i)->frame = UI_FRAME(charSelect_handednessIconFrames[g_Minigame.battingHandedness[i]]);
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        active = FALSE;
        if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN) {
            if (g_Minigame.challengeModeInd == 0 || i == g_d_GameSettings.humanMinigameSlot) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    if (g_Minigame.selectSlots[i].charID >= 0 && g_Minigame.selectSlots[i].confirmedInd == 0) {
                        active = TRUE;
                    }
                } else if (g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM || (s8)g_Minigame.soloPlayerSlot == i) {
                    if (g_Minigame.selectSlots[i].charID >= 0 && g_Minigame.selectSlots[i].onBottomControlInd == 0 && g_Minigame.selectSlots[i].confirmedInd == 0) {
                        active = TRUE;
                    }
                }
            }
        }
#if VERSION >= VERSION_US
        if (active && characterStaticIndexes[g_Minigame.selectSlots[i].charID].variantGroup != 0 && g_Minigame.selectSlots[i].charReadyInd != 0) {
#else
        if (active && characterStaticIndexes[g_Minigame.selectSlots[i].charID].variantGroup != 0) {
#endif
            UI_RECORD_AT(scene, 30, i)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT(scene, 30, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        active = FALSE;
        if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN) {
            if (g_Minigame.challengeModeInd == 0 || i == g_d_GameSettings.humanMinigameSlot) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    if (g_Minigame.selectSlots[i].charID >= 0) {
                        active = TRUE;
                    }
                } else if (g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM || (s8)g_Minigame.soloPlayerSlot == i) {
#if VERSION >= VERSION_JP // the demos hide this icon once the character is confirmed
                    if (g_Minigame.selectSlots[i].charID >= 0 && g_Minigame.selectSlots[i].onBottomControlInd == 0) {
#else
                    if (g_Minigame.selectSlots[i].charID >= 0 && g_Minigame.selectSlots[i].onBottomControlInd == 0 && g_Minigame.selectSlots[i].confirmedInd == 0) {
#endif
                        active = TRUE;
                    }
                }
            }
        }
        if (active
            && ((g_d_GameSettings.exhibitionMatchInd != 0 && superstarUnlocked[g_Minigame.selectSlots[i].charID] != 0)
                || (g_d_GameSettings.exhibitionMatchInd == 0
                    && g_Challenge.charIsSuperstar[g_Minigame.selectSlots[i].charID] != 0))
#if VERSION >= VERSION_US
            && g_Minigame.selectSlots[i].charReadyInd != 0) {
#else
        ) {
#endif
            UI_RECORD_AT(scene, 34, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 34, i)->playMode = UI_PLAY_FORWARD;
            UI_RECORD_AT(scene, 38, i)->playMode = UI_PLAY_FORWARD;
            if (g_Minigame.playerSlots.superstarBoostInd[i] != 0) {
                if (UI_RECORD_AT(scene, 38, i)->elementIndex == 0x3E) {
                    UI_RECORD_AT(scene, 38, i)->elementIndex = 0x40;
                    UI_RECORD_AT(scene, 38, i)->frame = 0;
                }
            } else {
                if (UI_RECORD_AT(scene, 38, i)->elementIndex == 0x40) {
                    UI_RECORD_AT(scene, 38, i)->elementIndex = 0x3E;
                    UI_RECORD_AT(scene, 38, i)->frame = 0;
                }
            }
        } else {
            UI_RECORD_AT(scene, 34, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 34, i)->frame = 0;
            UI_RECORD_AT(scene, 34, i)->playMode = UI_PLAY_STOP;
            UI_RECORD_AT(scene, 38, i)->frame = 0;
            UI_RECORD_AT(scene, 38, i)->playMode = UI_PLAY_STOP;
        }
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
#if VERSION >= VERSION_US
        if (g_Minigame.selectSlotState[i] >= MINIGAME_SLOT_STATE_HUMAN && g_Minigame.selectSlots[i].charID >= 0 && g_Minigame.selectSlots[i].charReadyInd != 0) {
#else
        if (g_Minigame.selectSlotState[i] >= 0 && g_Minigame.selectSlots[i].charID >= 0) {
#endif
            if (g_Minigame.selectSlots[i].charID != UI_FRAME_NUMBER(UI_RECORD_AT(scene, 62, i)->frame)) {
                UI_RECORD_AT(scene, 42, i)->frame = 0;
                UI_RECORD_AT(scene, 46, i)->frame = 0;
            }
            UI_RECORD_AT(scene, 42, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 42, i)->playMode = UI_PLAY_FORWARD;
            UI_RECORD_AT(scene, 46, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 46, i)->playMode = UI_PLAY_FORWARD;
            UI_RECORD_AT(scene, 62, i)->frame = UI_FRAME(g_Minigame.selectSlots[i].charID);
            UI_RECORD_AT(scene, 54, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 54, i)->playMode = UI_PLAY_FORWARD;
            last = ((u8 (*)[5])characterVariantIconFrames)[characterStaticIndexes[g_Minigame.selectSlots[i].charID].variantGroup][characterStaticIndexes[g_Minigame.selectSlots[i].charID].variantIndex];
            UI_RECORD_AT(scene, 58, i)->frame = UI_FRAME(last);
        } else {
            UI_RECORD_AT(scene, 42, i)->frame = 0;
            UI_RECORD_AT(scene, 42, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 46, i)->frame = 0;
            UI_RECORD_AT(scene, 46, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, 62, i)->frame = UI_FRAME(0x36);
            UI_RECORD_AT(scene, 54, i)->frame = 0;
            UI_RECORD_AT(scene, 54, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] = 2;
}

// The scene of minigameHudExtraOpponentInit and minigameHudExtraOpponentUpdate. The state is MINIGAME_SELECT_BOX_STATE.
typedef struct MinigameExtraOpponentScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 framesOpen;  // counts up every frame from the spawn
    /*0x1A*/ u16 _1A;         // counts up every frame, never reset here
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 layoutIndex; // 1 in minigame mode, 0 otherwise; picks the anchor and frame tables
} MinigameExtraOpponentScene;

// .text:0x0012A6C4 size:0x24C
void minigameHudExtraOpponentInit(void) {
    MinigameExtraOpponentScene* scene = (MinigameExtraOpponentScene*)currentDrawingItem;
    int i;

    scene->layoutIndex = 0;
    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudExtraOpponentRecords);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        scene->layoutIndex = 1;
        UI_RECORD(scene, 1)->elementIndex = 0x30;
        UI_RECORD(scene, 7)->flags &= ~UI_FLAG_VISIBLE;
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        UI_RECORD_AT(scene, 4, i)->anchorSub = minigameHudExtraOpponentAnchors[scene->layoutIndex][i];
    }
    UI_RECORD(scene, 3)->anchorSub =
        minigameHudExtraOpponentAnchors[scene->layoutIndex][(s8)g_Minigame.extraOpponentCursor + 4];
    i = 0;
    do {
        overrideUIPartTexture(scene, i + 4, 1, 0x32, i + 4);
        if (i > g_Minigame.maxExtraOpponents || i < g_Minigame.minExtraOpponents) {
            UI_RECORD_AT(scene, 4, i)->frame = UI_FRAME(6);
        } else {
            UI_RECORD_AT(scene, 4, i)->frame = 0;
        }
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
    setUIPartTextureFromElement((DrawingSceneStruct*)scene, 2, 1, 0x35, 1);
    scene->framesOpen = 0;
    scene->_1A = 0;
    scene->state = MINIGAME_SELECT_BOX_STATE_START;
    currentDrawingItem->func = minigameHudExtraOpponentUpdate;
}

// .text:0x0012A3F0 size:0x2D4
void minigameHudExtraOpponentUpdate(void) {
    MinigameExtraOpponentScene* scene = (MinigameExtraOpponentScene*)currentDrawingItem;
    UIRecord* rec;
    int i;

    SATURATING_INCREMENT_U16(scene->framesOpen);
    SATURATING_INCREMENT_U16(scene->_1A);
    if (scene->state == MINIGAME_SELECT_BOX_STATE_START) {
        scene->state++;
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_INTRO) {
        rec = UI_RECORD(scene, 1);
        if ((s32)UI_FRAME_NUMBER(rec->frame) >= minigameHudExtraOpponentFrames[scene->layoutIndex][0]) {
            rec->playMode = UI_PLAY_STOP;
            scene->state = MINIGAME_SELECT_BOX_STATE_SELECT;
        }
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_SELECT) {
        UI_RECORD(scene, 3)->anchorSub =
            minigameHudExtraOpponentAnchors[scene->layoutIndex][(s8)g_Minigame.extraOpponentCursor + 4];
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (i > g_Minigame.maxExtraOpponents || i < g_Minigame.minExtraOpponents) {
                UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, 4, i)->frame = UI_FRAME(6);
            } else if (i == (s8)g_Minigame.extraOpponentCursor) {
                UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_FORWARD;
                if ((s32)UI_FRAME_NUMBER(UI_RECORD_AT(scene, 4, i)->frame) >= 5) {
                    UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_STOP;
                }
            } else {
                UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, 4, i)->frame = 0;
            }
        }
        if (g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_OPPONENT_COUNT) {
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            scene->state = MINIGAME_SELECT_BOX_STATE_CLOSE;
        }
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_CLOSE) {
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 1)->frame) >= minigameHudExtraOpponentFrames[scene->layoutIndex][1]) {
            goto remove;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// The scene of the difficulty and challenge difficulty panels. The state is MINIGAME_SELECT_BOX_STATE.
typedef struct MinigameSelectBoxScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 framesOpen;  // counts up every frame from the spawn
    /*0x1A*/ u16 _1A;         // counts up every frame, never reset here
    /*0x1C*/ u16 state;
} MinigameSelectBoxScene;

// .text:0x0012A2B8 size:0x138
void minigameHudDifficultyInit(void) {
    MinigameSelectBoxScene* scene = (MinigameSelectBoxScene*)currentDrawingItem;
    int n;
    int i;

    n = g_d_GameSettings.minigameUnlockedDifficulty[g_Minigame.GameMode_MiniGame - 1];
    if (g_Minigame.challengeModeInd != 0) {
        n = 2;
    }
    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudDifficultyRecords.records);
    for (i = 0; i < 4; i++) {
        if (n >= i) {
            overrideUIPartTexture(scene, i + 2, 1, 0x6B, i);
        } else {
            overrideUIPartTexture(scene, i + 2, 1, 0x6B, 4);
        }
    }
    scene->state = MINIGAME_SELECT_BOX_STATE_START;
    if (g_MatchHudState[MATCH_HUD_BYTE(0xBF)] != 0) {
        UI_RECORD(scene, 0)->frame = UI_FRAME(0x16);
        scene->state = MINIGAME_SELECT_BOX_STATE_SELECT;
    }
    scene->framesOpen = 0;
    scene->_1A = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xBE)] = 1;
    currentDrawingItem->func = minigameHudDifficultyUpdate;
}

// .text:0x00129FF8 size:0x2C0
// MINIGAME_DIFFICULTY has four values: three multiplayer challenge levels, then solo non-challenge.
#define MINIGAME_HUD_DIFFICULTY_COUNT 4
#define MINIGAME_HUD_CHALLENGE_LEVEL_COUNT 3

void minigameHudDifficultyUpdate(void) {
    MinigameSelectBoxScene* scene = (MinigameSelectBoxScene*)currentDrawingItem;
    int i;

    SATURATING_INCREMENT_U16(scene->framesOpen);
    SATURATING_INCREMENT_U16(scene->_1A);
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT) {
        goto remove;
    }
    if (scene->state == MINIGAME_SELECT_BOX_STATE_START) {
        scene->state++;
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_INTRO) {
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 0xF) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
            scene->state++;
        }
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_SELECT) {
        for (i = 0; i < MINIGAME_HUD_DIFFICULTY_COUNT; i++) {
            if (i == (s8)g_Minigame.selectedDifficulty) {
                if (g_Minigame.charSelectState >= MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM || g_GameLogic.gameStatusStep >= TRANSITION_CALCULATION_TYPE_6) {
                    if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 2, i)->frame) <= 0x37) {
                        UI_RECORD_AT(scene, 2, i)->frame = UI_FRAME(0x37);
                    }
                    UI_RECORD_AT(scene, 2, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 2, i)->frame) >= 0x37) {
                        UI_RECORD_AT(scene, 2, i)->frame = UI_FRAME(5);
                    }
                    UI_RECORD_AT(scene, 2, i)->playMode = UI_PLAY_FORWARD;
                }
            } else {
                UI_RECORD_AT(scene, 2, i)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, 2, i)->frame = 0;
            }
        }
        if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            scene->state = MINIGAME_SELECT_BOX_STATE_CLOSE;
        }
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_CLOSE) {
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) <= 0) {
            goto remove;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_BYTE(0xBE)] = 0;
}

// .text:0x00129F48 size:0xB0
void minigameHudChallengeDifficultyInit(void) {
    MinigameSelectBoxScene* scene = (MinigameSelectBoxScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudChallengeDifficultyRecords);
    scene->state = MINIGAME_SELECT_BOX_STATE_START;
    if (g_MatchHudState[MATCH_HUD_BYTE(0xBF)] != 0) {
        UI_RECORD(scene, 0)->frame = UI_FRAME(0x16);
        scene->state = MINIGAME_SELECT_BOX_STATE_SELECT;
    }
    scene->framesOpen = 0;
    scene->_1A = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xBE)] = 1;
    currentDrawingItem->func = minigameHudChallengeDifficultyUpdate;
}

// .text:0x00129C88 size:0x2C0
void minigameHudChallengeDifficultyUpdate(void) {
    MinigameSelectBoxScene* scene = (MinigameSelectBoxScene*)currentDrawingItem;
    int i;

    SATURATING_INCREMENT_U16(scene->framesOpen);
    SATURATING_INCREMENT_U16(scene->_1A);
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT) {
        goto remove;
    }
    if (scene->state == MINIGAME_SELECT_BOX_STATE_START) {
        scene->state++;
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_INTRO) {
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 0xF) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
            scene->state++;
        }
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_SELECT) {
        for (i = 0; i < MINIGAME_HUD_CHALLENGE_LEVEL_COUNT; i++) {
            if (i == (s8)g_Minigame.selectedDifficulty) {
                if (g_Minigame.charSelectState >= MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM || g_GameLogic.gameStatusStep >= TRANSITION_CALCULATION_TYPE_6) {
                    if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 2, i)->frame) <= 0x5A) {
                        UI_RECORD_AT(scene, 2, i)->frame = UI_FRAME(0x5A);
                    }
                    UI_RECORD_AT(scene, 2, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 2, i)->frame) >= 0x5A) {
                        UI_RECORD_AT(scene, 2, i)->frame = UI_FRAME(0xA);
                    }
                    UI_RECORD_AT(scene, 2, i)->playMode = UI_PLAY_FORWARD;
                }
            } else {
                UI_RECORD_AT(scene, 2, i)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, 2, i)->frame = 0;
            }
        }
        if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_PICK_CHARACTERS) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            scene->state = MINIGAME_SELECT_BOX_STATE_CLOSE;
        }
    } else if (scene->state == MINIGAME_SELECT_BOX_STATE_CLOSE) {
        if ((s32)UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) <= 0) {
            goto remove;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_BYTE(0xBE)] = 0;
}

// The scene of minigameHudSelectMenuInit and minigameHudSelectMenuUpdate. The phase is MINIGAME_SELECT_MENU_PHASE.
typedef struct MinigameSelectMenuScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 phase;
    /*0x1A*/ u16 _1A;
    /*0x1C*/ u16 scrollOffset;  // the first game row in view, 0 to 2
    /*0x1E*/ u16 _1E;           // set to 0 at spawn, never read here
} MinigameSelectMenuScene;

// .text:0x00129A18 size:0x270
void minigameHudSelectMenuInit(void) {
    MinigameSelectMenuScene* scene = (MinigameSelectMenuScene*)currentDrawingItem;
    int n;
    int i;
    int j;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudSelectMenuRecords);
    UI_RECORD(scene, 0)->frame = 0;
    scene->scrollOffset = 0;
    n = (s8)g_Minigame.selectMenuCursor;
    if (n >= 5) {
        scene->scrollOffset = n - 4;
    }
    for (i = 0, j = 0; i < 7; i++) {
        UI_RECORD_AT(scene, 0xE, i)->elementIndex = minigameHudSelectMenuGameElements[minigameSelectMenuGameIDs[i]];
#if VERSION >= VERSION_JP // the demos show every minigame but Bob-omb Derby as locked
        if (g_d_GameSettings.minigameUnlockLevel < 1 && minigameSelectMenuGameIDs[i] == MINI_GAME_ID_STAR_DASH) {
            UI_RECORD_AT(scene, 0xE, i)->elementIndex = minigameHudSelectMenuGameElements[0];
        } else if (g_d_GameSettings.minigameUnlockLevel < 2 && minigameSelectMenuGameIDs[i] == MINI_GAME_ID_MARIO_GRAND_PRIX) {
            UI_RECORD_AT(scene, 0xE, i)->elementIndex = minigameHudSelectMenuGameElements[0];
        }
#else
        if (minigameSelectMenuGameIDs[i] != MINI_GAME_ID_BOBOMB_DERBY) {
            UI_RECORD_AT(scene, 0xE, i)->elementIndex = minigameHudSelectMenuGameElements[0];
        }
#endif
        if (i < scene->scrollOffset) {
            UI_RECORD(scene, i)->frame = UI_FRAME(minigameHudSelectMenuFrames[0]);
        } else if (j >= 5) {
            UI_RECORD(scene, i)->frame = UI_FRAME(minigameHudSelectMenuFrames[6]);
        } else {
            j++;
            UI_RECORD(scene, i)->frame = UI_FRAME(minigameHudSelectMenuFrames[j]);
        }
    }
    g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xBB)] = 0;
    SET_MENU(MENU_HEADER_MINIGAME_SELECT);
    g_MatchHudState[MATCH_HUD_BYTE(0xBA)] = g_MatchHudState[MATCH_HUD_BYTE(0xB9)];
    g_MatchHudState[MATCH_HUD_BYTE(0xBD)] = 0;
    scene->phase = MINIGAME_SELECT_MENU_PHASE_INTRO;
    scene->_1E = 0;
    currentDrawingItem->func = minigameHudSelectMenuUpdate;
}

// .text:0x0012955C size:0x4BC
void minigameHudSelectMenuUpdate(void) {
    MinigameSelectMenuScene* scene;
    UIRecord* rec;
    int i;
    int idx;

    scene = (MinigameSelectMenuScene*)currentDrawingItem;
    g_MatchHudState[MATCH_HUD_BYTE(0xBB)] = 0;
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (scene->phase == MINIGAME_SELECT_MENU_PHASE_INTRO) {
        for (i = 7; i < 14; i++) {
            rec = UI_RECORD(scene, i);
            if (UI_FRAME_NUMBER(rec->frame) >= 8) {
                rec->playMode = UI_PLAY_STOP;
                scene->phase = MINIGAME_SELECT_MENU_PHASE_ACTIVE;
            }
        }
    } else if (scene->phase == MINIGAME_SELECT_MENU_PHASE_ACTIVE) {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_3) {
            scene->phase = MINIGAME_SELECT_MENU_PHASE_CLOSING;
            return;
        }
        for (i = 0; i < 7; i++) {
            if (i == (s8)g_Minigame.selectMenuCursor) {
                UI_RECORD_AT(scene, i, 7)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, i, 14)->playMode = UI_PLAY_FORWARD;
            } else {
                rec = UI_RECORD_AT(scene, i, 7);
                if (UI_FRAME_NUMBER(rec->frame) > 8) {
                    rec->playMode = UI_PLAY_BACKWARD;
                    g_MatchHudState[MATCH_HUD_BYTE(0xBB)] = 1;
                } else {
                    rec->playMode = UI_PLAY_STOP;
                }
                UI_RECORD_AT(scene, i, 14)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, i, 14)->frame = 0;
            }
        }
        if (*(s8*)&g_Minigame.selectMenuCursor < scene->scrollOffset) {
            for (i = 0; i < 7; i++) {
                idx = i - (s8)g_Minigame.selectMenuCursor + 1;
                if (idx >= 6) {
                    idx = 6;
                }
                if (UI_FRAME_NUMBER(UI_RECORD(scene, i)->frame) < minigameHudSelectMenuFrames[idx]) {
                    UI_RECORD(scene, i)->playMode = UI_PLAY_FORWARD;
                    g_MatchHudState[MATCH_HUD_BYTE(0xBB)] = 1;
                } else {
                    UI_RECORD(scene, i)->playMode = UI_PLAY_STOP;
                }
            }
            if (g_MatchHudState[MATCH_HUD_BYTE(0xBB)] == 0) {
                scene->scrollOffset = (s8)g_Minigame.selectMenuCursor;
            }
        } else if (*(s8*)&g_Minigame.selectMenuCursor > scene->scrollOffset + 4) {
            for (i = 0; i < 7; i++) {
                idx = 5 - (s8)g_Minigame.selectMenuCursor + i;
                if (idx < 0) {
                    idx = 0;
                }
                if (UI_FRAME_NUMBER(UI_RECORD(scene, i)->frame) > minigameHudSelectMenuFrames[idx]) {
                    UI_RECORD(scene, i)->playMode = UI_PLAY_BACKWARD;
                    g_MatchHudState[MATCH_HUD_BYTE(0xBB)] = 1;
                } else {
                    UI_RECORD(scene, i)->playMode = UI_PLAY_STOP;
                }
            }
            if (g_MatchHudState[MATCH_HUD_BYTE(0xBB)] == 0) {
                scene->scrollOffset = (s8)g_Minigame.selectMenuCursor - 4;
            }
        }
    } else {
        // BUG: an assignment where a comparison was meant, so it is always true
        if ((scene->phase = MINIGAME_SELECT_MENU_PHASE_CLOSING) != 0) {
            for (i = 7; i < 14; i++) {
                UI_RECORD(scene, i)->playMode = UI_PLAY_BACKWARD;
            }
            UI_RECORD(scene, 21)->playMode = UI_PLAY_BACKWARD;
            if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 7, (s8)g_Minigame.selectMenuCursor)->frame) == 0) {
                goto remove;
            }
        }
    }
#if VERSION >= VERSION_JP // the demos never show the two scroll arrows
    if (scene->scrollOffset == 0) {
        UI_RECORD(scene, 22)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        UI_RECORD(scene, 22)->flags |= UI_FLAG_VISIBLE;
    }
    if (scene->scrollOffset < 2) {
        UI_RECORD(scene, 23)->flags |= UI_FLAG_VISIBLE;
    } else {
        UI_RECORD(scene, 23)->flags &= ~UI_FLAG_VISIBLE;
    }
#else
    UI_RECORD(scene, 22)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 23)->flags &= ~UI_FLAG_VISIBLE;
#endif
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x00129458 size:0x104
void minigameHudEndGameGraphics(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.gameStatusStep == MINIGAME_END_STEP_SHOW_RESULTS_START) {
        g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY && g_Minigame.multiPlayerInd == 0
            && g_Minigame.grandPrixInd == 0 && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            insertSceneTask(mm_DrawResultCode, 2);
        }
        insertSceneTask(minigameHud_finalScores, 2);
        insertSceneTask(minigameHudResultBannerInit, 2);
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
        if (pauseControl.state == MINIGAME_PAUSE_STATE_EXIT || g_GameLogic.framesOfExitingToMenu != 0) {
            g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 1;
        }
    }
}

// .text:0x001293D0 size:0x88
void minigameHudGraphics0x27(void) {
    if (g_GameLogic.gameStatusStep == MINIGAME_GRAND_PRIX_FINAL_STEP_SETUP) {
        insertSceneTask(minigameHudResultBannerInit, 2);
    }
    if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_5 && g_GameLogic.framesInGameStatus_copy == 1) {
        insertSceneTask(messageBox_init, 2);
    }
    if (g_GameLogic.gameStatusStep == MINIGAME_GRAND_PRIX_FINAL_STEP_ADVANCE) {
        messageBox_close();
    }
}

// The scene of minigameHudResultBannerInit and minigameHudResultBannerUpdate. Both fields are cleared at spawn and not read here.
typedef struct MinigameResultBannerScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 _18;
    /*0x1A*/ u16 _1A;
} MinigameResultBannerScene;

// .text:0x00129370 size:0x60 mapped:0x80768404
void minigameHudResultBannerInit(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    addGraphicsElementToScene(node, minigameHudResultBannerRecords);
    ((MinigameResultBannerScene*)node)->_18 = 0;
    ((MinigameResultBannerScene*)node)->_1A = 0;
    currentDrawingItem->func = minigameHudResultBannerUpdate;
}

// .text:0x00128C18 size:0x758 mapped:0x80767CAC
void minigameHudResultBannerUpdate(void) {
    VecXYZ pos;
    int x;
    int y;
    s32 i;
    s32 count;
    MinigameResultBannerScene* scene = (MinigameResultBannerScene*)currentDrawingItem;
    u8 id;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        if (pauseControl.state == TOY_FIELD_PAUSE_STATE_POST_EXIT) {
            goto remove;
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
        if (pauseControl.state == MINIGAME_PAUSE_STATE_EXIT) {
            goto remove;
        }
        if (g_GameLogic.framesOfExitingToMenu != 0) {
            goto remove;
        }
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_0x26 || g_GameLogic.gameStatus == GAME_STATUS_0x24) {
        goto remove;
    }
    if (g_MatchHudState[MATCH_HUD_BYTE(0xB8)] == 2) {
        g_MatchHudState[MATCH_HUD_BYTE(0xB8)] = 0;
        UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
        return;
    }
    if (g_MatchHudState[MATCH_HUD_BYTE(0xB8)] == 0) {
        return;
    }
    g_MatchHudState[MATCH_HUD_BYTE(0xB8)] = 0;
    if (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_Minigame.grandPrixFinalHumanCount == 1) {
        i = FALSE;
        for (count = 0; count < MINIGAME_PLAYER_COUNT; count++) {
            if (g_Minigame.grandPrixRanks[count][0] == g_Minigame.soloPlayerSlot && g_Minigame.grandPrixRanks[count][1] == 0) {
                i = TRUE;
                break;
            }
        }
        if (g_Minigame.grandPrixRanks[0][1] == 0 && g_Minigame.grandPrixRanks[1][1] == 0 && g_Minigame.grandPrixRanks[2][1] == 0
            && g_Minigame.grandPrixRanks[3][1] == 0) {
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[2];
        } else if (i) {
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[8];
        } else {
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[10];
        }
        UI_RECORD(scene, 0)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0)->frame = 0;
        UI_RECORD(scene, 0)->pos.x = 0.0f;
        UI_RECORD(scene, 0)->pos.y = 0.0f;
        return;
    }
    if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE
        || (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_Minigame.soloPlayerSlot >= 0
            && g_Minigame.newRecordRank != 0)) {
        if (g_Minigame.newRecordRank == 1) {
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[7];
        } else if (g_Minigame.newRecordRank != 0) {
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[6];
        } else {
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[5];
        }
        UI_RECORD(scene, 0)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 0)->frame = 0;
        UI_RECORD(scene, 0)->pos.x = 0.0f;
        UI_RECORD(scene, 0)->pos.y = 0.0f;
        return;
    }
    if (g_Minigame.miniGameNumberOfParticipants > 1) {
        if (g_Minigame.challenge_minigame_haven_tWonYetIndicator != 0) {
            UI_RECORD(scene, 0)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 0)->elementIndex = minigameHudResultBannerElements[2];
            UI_RECORD(scene, 0)->pos.x = 0.0f;
            UI_RECORD(scene, 0)->pos.y = 0.0f;
        } else {
            for (i = 0, count = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.playerSlots.rank[i] == 1) {
                    getCharacterPartPosition(g_Minigame.playerSlots.characterIndex[i], 9, &pos);
                    id = g_Minigame.playerSlots.charID[i];
                    pos.y = (f32)((0.01f * -(f32)characterHeightsCm[id]) * charSizeMultipliers[id][0]) - 0.5f;
                    projectWorldToScreen(&x, &y, 0, pos.x, pos.y, pos.z);
                    x = hudPlayerPositions[g_Minigame.miniGameNumberOfParticipants - 1][i];
                    UI_RECORD(scene, count)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, count)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD(scene, count)->pos.x = x;
                    UI_RECORD(scene, count)->pos.y = y;
                    UI_RECORD(scene, count)->elementIndex = minigameHudResultBannerElements[1];
                    count++;
                }
            }
        }
        return;
    }
    if (g_Minigame.pointsReqToWin_challenge != 0) {
        count = 0;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                UI_RECORD(scene, count)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD(scene, count)->playMode = UI_PLAY_FORWARD;
                if (g_Minigame.winLossResult == MINIGAME_RESULT_WIN) {
                    UI_RECORD(scene, count)->elementIndex = minigameHudResultBannerElements[0];
                } else {
                    UI_RECORD(scene, count)->elementIndex = minigameHudResultBannerElements[4];
                }
                count++;
            }
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    if (g_Minigame.challengeModeInd != 0) {
        menuNumber.removeNow = 1;
    }
}

// The scene of minigameHudPauseHelpBannerInit and minigameHudPauseHelpBannerUpdate. The state is MINIGAME_PAUSE_HELP_BANNER_STATE.
typedef struct MinigamePauseHelpBannerScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigamePauseHelpBannerScene;

// .text:0x00128B90 size:0x88 mapped:0x80767C24
void minigameHudPauseHelpBannerInit(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    minigameHudPauseHelpBannerRecords[0].elementIndex = minigameHudPauseHelpBannerElements[g_Minigame.GameMode_MiniGame][0];
    minigameHudPauseHelpBannerRecords[1].elementIndex = minigameHudPauseHelpBannerElements[g_Minigame.GameMode_MiniGame][1];
    addGraphicsElementToScene(node, minigameHudPauseHelpBannerRecords);
    ((MinigamePauseHelpBannerScene*)node)->state = MINIGAME_PAUSE_HELP_BANNER_STATE_OPENING;
    currentDrawingItem->func = minigameHudPauseHelpBannerUpdate;
}

// .text:0x00128A38 size:0x158 mapped:0x80767ACC
void minigameHudPauseHelpBannerUpdate(void) {
    MinigamePauseHelpBannerScene* scene = (MinigamePauseHelpBannerScene*)currentDrawingItem;
    UIRecord* rec;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (scene->state == MINIGAME_PAUSE_HELP_BANNER_STATE_OPENING) {
        rec = UI_RECORD(scene, 0);
        if (UI_FRAME_NUMBER(rec->frame) >= 10) {
            rec->playMode = UI_PLAY_STOP;
            scene->state++;
        }
        return;
    }
    if (scene->state == MINIGAME_PAUSE_HELP_BANNER_STATE_WAIT_LEAVE) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            if (pauseControl.state == PAUSE_HELP_STATE_LEAVE) {
                UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
                scene->state++;
            }
        } else {
            if (pauseControl.minigameHelpState == MINIGAME_PAUSE_HELP_STAGE_CLOSING) {
                UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
                scene->state++;
            }
        }
        return;
    }
    if (scene->state == MINIGAME_PAUSE_HELP_BANNER_STATE_CLOSE) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 0x14) {
            goto remove;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}


// .text:0x00127B68 size:0xED0 mapped:0x80766BFC
void minigameHudResultsScene(void) {
    MinigameResultsHudScene* scene = (MinigameResultsHudScene*)currentDrawingItem;
    MinigameResultsHudScene* self = (MinigameResultsHudScene*)currentDrawingItem;
    s16 out[8];
    MiniGrandPrixScoreInput in;
    s16 diff;
    s16 step;
    u32 i;
    int slot;
    int character;
    s16 n;

    if (scene->state >= MINIGAME_RESULTS_STATE_DONE) {
        g_Minigame.resultsScene = NULL;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_GameLogic.gameStatus != GAME_STATUS_0x24) {
        g_Minigame.resultsScene = NULL;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    minigameFillGrandPrixScoreInput(&in);
    calcGrandPrixPoints(out, (MiniGrandPrixScoreInput*)&in);
    switch (scene->state) {
    case MINIGAME_RESULTS_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, hudResultRecords);
        slot = (s8)g_Minigame.soloPlayerSlot;
        character = g_Minigame.playerSlots.characterIndex[slot];
        UI_RECORD(scene, REC_RESULT_CHARACTER)->frame = UI_FRAME(inMemRoster[0][character].stats.CharID);
        i = 0;
        do {
            UI_RECORD(scene, in.bytes[i] + 3)->anchorSub = hudResultAnchors[i];
            i++;
        } while (i < GRAND_PRIX_ROUND_COUNT);
        n = in.vals[0];
        if (n > 9999) {
            n = 9999;
        }
        overrideUIPartTexture(scene, 4, 4, 6, n >= 1000 ? n % 10000 / 1000 : 10);
        overrideUIPartTexture(scene, 4, 3, 6, n >= 100 ? n % 1000 / 100 : 10);
        overrideUIPartTexture(scene, 4, 2, 6, n >= 10 ? n % 100 / 10 : 10);
        overrideUIPartTexture(scene, 4, 1, 6, n % 10);
        n = in.vals[1];
        if (n > 9999) {
            n = 9999;
        }
        if (n >= 1000) {
            UI_RECORD(scene, 5)->elementIndex = 0x76;
        } else if (n >= 100) {
            UI_RECORD(scene, 5)->elementIndex = 0x77;
        } else if (n >= 10) {
            UI_RECORD(scene, 5)->elementIndex = 0x78;
        } else {
            UI_RECORD(scene, 5)->elementIndex = 0x79;
        }
        overrideUIPartTexture(scene, 5, 4, 6, n % 10000 / 1000);
        overrideUIPartTexture(scene, 5, 3, 6, n % 1000 / 100);
        overrideUIPartTexture(scene, 5, 2, 6, n % 100 / 10);
        overrideUIPartTexture(scene, 5, 1, 6, n % 10);
        n = in.vals[2];
        if (n > 9999) {
            n = 9999;
        }
        overrideUIPartTexture(scene, 6, 4, 6, n >= 1000 ? n % 10000 / 1000 : 10);
        overrideUIPartTexture(scene, 6, 3, 6, n >= 100 ? n % 1000 / 100 : 10);
        overrideUIPartTexture(scene, 6, 2, 6, n >= 10 ? n % 100 / 10 : 10);
        overrideUIPartTexture(scene, 6, 1, 6, n % 10);
        n = in.vals[3];
        if (n > 99) {
            n = 99;
        }
        if (n >= 10) {
            UI_RECORD(scene, 7)->elementIndex = 0x7C;
        } else {
            UI_RECORD(scene, 7)->elementIndex = 0x7D;
        }
        overrideUIPartTexture(scene, 7, 2, 6, n % 100 / 10);
        overrideUIPartTexture(scene, 7, 1, 6, n % 10);
        n = in.vals[4];
        if (n > 999) {
            n = 999;
        }
        overrideUIPartTexture(scene, 8, 3, 6, n >= 100 ? n % 1000 / 100 : 10);
        overrideUIPartTexture(scene, 8, 2, 6, n >= 10 ? n % 100 / 10 : 10);
        overrideUIPartTexture(scene, 8, 1, 6, n % 10);
        n = in.vals[5];
        if (n > 999) {
            n = 999;
        }
        if (n >= 100) {
            UI_RECORD(scene, 9)->elementIndex = 0x7E;
        } else if (n >= 10) {
            UI_RECORD(scene, 9)->elementIndex = 0x7F;
        } else {
            UI_RECORD(scene, 9)->elementIndex = 0x80;
        }
        overrideUIPartTexture(scene, 9, 3, 6, n % 1000 / 100);
        overrideUIPartTexture(scene, 9, 2, 6, n % 100 / 10);
        overrideUIPartTexture(scene, 9, 1, 6, n % 10);
        overrideUIPartTexture(scene, 10, 1, 0x71, in.placeRank);
        n = in.extra;
        if (n > 99) {
            n = 99;
        }
        overrideUIPartTexture(scene, 11, 2, 6, n >= 10 ? n % 100 / 10 : 10);
        overrideUIPartTexture(scene, 11, 1, 6, n % 10);
        n = GRAND_PRIX_SUM(out);
        if (n > 9999) {
            n = 9999;
        }
        overrideUIPartTexture(scene, 0x1D, 4, 0x74, n % 10000 / 1000);
        overrideUIPartTexture(scene, 0x1D, 3, 0x74, n % 1000 / 100);
        overrideUIPartTexture(scene, 0x1D, 2, 0x74, n % 100 / 10);
        overrideUIPartTexture(scene, 0x1D, 1, 0x74, n % 10);
        n = GRAND_PRIX_SUM(out);
        if (n > 9999) {
            n = 9999;
        }
        UI_RECORD(scene, REC_RESULT_RANK)->elementIndex = hudResultElements[(u8)getGrandPrixRank(n)];
        scene->state = MINIGAME_RESULTS_STATE_ROWS_WAIT;
        break;
    case MINIGAME_RESULTS_STATE_ROWS_WAIT:
        if (hudRecordFinished(UI_RECORD(scene, 0)) != FALSE) {
            if (hudRecordFinished(UI_RECORD(scene, 1))) {
                if (hudRecordFinished(UI_RECORD(scene, 3))) {
                    UI_RECORD(scene, 28)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD(scene, REC_RESULT_TOTAL)->playMode = UI_PLAY_FORWARD;
                    callSfx(minigameSoundIDs[0x30]); // SFX_MINI_RESULTS_TOTAL
                    scene->state = MINIGAME_RESULTS_STATE_TOTAL_WAIT;
                }
            }
        }
        break;
    case MINIGAME_RESULTS_STATE_TOTAL_WAIT:
        if (hudRecordFinished(UI_RECORD(scene, REC_RESULT_TOTAL)) != FALSE) {
            UI_RECORD(scene, REC_RESULT_RANK)->playMode = UI_PLAY_FORWARD;
            callSfx(minigameSoundIDs[0x31]); // SFX_MINI_RESULTS_RANK
            scene->state = MINIGAME_RESULTS_STATE_RANK_WAIT;
        }
        break;
    case MINIGAME_RESULTS_STATE_RANK_WAIT:
        if (hudRecordFinished(UI_RECORD(scene, REC_RESULT_RANK))) {
            scene->state = MINIGAME_RESULTS_STATE_HOLD;
        }
        break;
    case MINIGAME_RESULTS_STATE_HOLD:
        scene->holdReached = 1;
        if (scene->closeRequested != 0) {
            scene->state = MINIGAME_RESULTS_STATE_CLOSE;
        }
        break;
    case MINIGAME_RESULTS_STATE_CLOSE:
        scene->state = MINIGAME_RESULTS_STATE_DONE;
        break;
    case MINIGAME_RESULTS_STATE_DONE:
        break;
    }
    i = 0;
    do {
        if (hudRecordFrame(scene, 3) >= hudResultThresholds[i]) {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, 3)->frame) == hudResultThresholds[i]) {
                callSfx(minigameSoundIDs[0x2F]); // SFX_MINI_RESULTS_TICK
            }
            if (i < GRAND_PRIX_ROUND_COUNT) {
                diff = out[in.bytes[i] - 1] - self->shownValues[i];
            } else if (i == 6) {
                diff = out[6] - self->shownValues[i];
            } else {
                diff = out[7] - self->shownValues[i];
            }
            if (diff != 0) {
                step = diff / 3;
                if (step != 0) {
                    self->shownValues[i] += step;
                } else {
                    self->shownValues[i] += 1;
                }
            }
            n = self->shownValues[i];
            if (n > 999) {
                n = 999;
            }
        } else {
            n = 0;
        }
        overrideUIPartTexture(scene, i + REC_RESULT_VALUES, 3, 0x74, n % 1000 / 100);
        overrideUIPartTexture(scene, i + REC_RESULT_VALUES, 2, 0x74, n % 100 / 10);
        overrideUIPartTexture(scene, i + REC_RESULT_VALUES, 1, 0x74, n % 10);
    } while (++i < 8);
}

// The scene of minigameHudHighScoreTable. The state is MINIGAME_HIGH_SCORE_STATE.
typedef struct MinigameHighScoreScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameHighScoreScene;

// .text:0x001274B4 size:0x6B4 mapped:0x80766548
void minigameHudHighScoreTable(void) {
    MinigameHighScoreScene* scene = (MinigameHighScoreScene*)currentDrawingItem;
    MinigameResultEntry* entry;
    s16 count;
    u32 i;
    s16 score;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HIGH_SCORE_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, hudHighScoreRecords);
        if (g_Minigame.grandPrixInd != 0) {
            UI_RECORD(scene, REC_HIGH_SCORE_ICON)->elementIndex = LANG_US_JP(0xB1, 0xAF);
        } else {
            UI_RECORD(scene, REC_HIGH_SCORE_ICON)->elementIndex = hudHighScoreIcons[g_Minigame.GameMode_MiniGame];
        }
        if (g_Minigame.grandPrixInd == FALSE && g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
            UI_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
        }
        entry = minigameGetScoreTable();
        for (i = 0; i < MINIGAME_SCORE_ROW_COUNT; i++) {
            if (g_Minigame.grandPrixInd != 0) {
                UI_RECORD_AT(scene, REC_HIGH_SCORE_ENTRY, i)->frame = UI_FRAME(7);
            } else {
                UI_RECORD_AT(scene, REC_HIGH_SCORE_ENTRY, i)->frame = UI_FRAME(hudHighScoreFrames[g_Minigame.GameMode_MiniGame]);
            }
            UI_RECORD_AT(scene, REC_HIGH_SCORE_CHARACTER, i)->frame = UI_FRAME((u32)entry[i].charID);
            overrideUIPartTexture(scene, i + REC_HIGH_SCORE_PLACE, 1, 0x12, i);
            score = entry[i].score;
            if (g_Minigame.grandPrixInd != 0) {
                if (score > 9999) {
                    score = 9999;
                }
            } else if (score > minigameScoreCaps[g_Minigame.GameMode_MiniGame]) {
                score = minigameScoreCaps[g_Minigame.GameMode_MiniGame];
            }
            overrideUIPartTexture(scene, REC_HIGH_SCORE_SCORE + i * 4, 1, 0x16, score % 10000 / 1000);
            overrideUIPartTexture(scene, REC_HIGH_SCORE_SCORE + 1 + i * 4, 1, 0x16, score % 1000 / 100);
            overrideUIPartTexture(scene, REC_HIGH_SCORE_SCORE + 2 + i * 4, 1, 0x16, score % 100 / 10);
            overrideUIPartTexture(scene, REC_HIGH_SCORE_SCORE + 3 + i * 4, 1, 0x16, score % 10);
            if (g_Minigame.grandPrixInd != 0) {
                UI_RECORD_AT(scene, REC_HIGH_SCORE_GP_RANK, i)->frame = UI_FRAME((u8)getGrandPrixRank(entry[i].score));
                UI_RECORD_AT(scene, 0x5A, i)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, 0x64, i)->playMode = UI_PLAY_FORWARD;
            } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                count = entry[i].count;
                if (count > 999) {
                    count = 999;
                }
                if (count >= 100) {
                    overrideUIPartTexture(scene, i + REC_HIGH_SCORE_COUNT, 5, 6, count % 1000 / 100);
                } else {
                    overrideUIPartTexture(scene, i + REC_HIGH_SCORE_COUNT, 5, 6, 10);
                }
                if (count >= 10) {
                    overrideUIPartTexture(scene, i + REC_HIGH_SCORE_COUNT, 4, 6, count % 100 / 10);
                } else {
                    overrideUIPartTexture(scene, i + REC_HIGH_SCORE_COUNT, 4, 6, 10);
                }
                overrideUIPartTexture(scene, i + REC_HIGH_SCORE_COUNT, 3, 6, count % 10);
                UI_RECORD_AT(scene, REC_HIGH_SCORE_COUNT, i)->playMode = UI_PLAY_FORWARD;
            }
        }
        scene->state = MINIGAME_HIGH_SCORE_STATE_ROW_SOUNDS;
        break;
    case MINIGAME_HIGH_SCORE_STATE_ROW_SOUNDS:
        for (i = 0; i < MINIGAME_SCORE_ROW_COUNT; i++) {
            if (i != g_Minigame.newRecordRow) {
                minigameHudSeekRecordFrame(scene, i + 10, 10);
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_HIGH_SCORE_TABLE)->frame) == hudHighScoreDelays[i]) {
                if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
                    callSfx(minigameSoundIDs[0x2F]); // SFX_MINI_RESULTS_TICK
                } else {
                    toyPlaySound(TOY_FIELD_SOUND_HIGH_SCORE_ROW);
                }
            }
        }
        break;
    }
}

// The scene of minigameHudHelpInit and minigameHudHelpUpdate. The panel state is MINIGAME_HELP_PANEL_STATE.
typedef struct MinigameHelpScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 helpPage;      // 0 for the start panel, else the page 1 to 3
    /*0x1E*/ u16 panelState;    // MINIGAME_HELP_PANEL_STATE
    /*0x20*/ u16 flipBackward;  // 1 when the page turns to the left, else 0
} MinigameHelpScene;

// .text:0x00126604 size:0xEB0 mapped:0x80765698
void minigameHudHelpInit(void) {
    int n;
    MinigameHelpScene* scene = (MinigameHelpScene*)currentDrawingItem;
    int i;
    int k;
    int slot;
    int mode;

    mode = g_Minigame.GameMode_MiniGame;
    if (g_GameLogic.gameStatus == GAME_STATUS_0x28) {
        mode = MINI_GAME_ID_MARIO_GRAND_PRIX;
    }
    addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudHelpRecords);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        for (i = 0; i < 6; i++) {
            UI_RECORD(scene, i)->layer = 2;
        }
    }
    UI_RECORD(scene, 9)->elementIndex = minigameHudHelpParticipantElements[g_Minigame.miniGameNumberOfParticipants - 1];
    UI_RECORD(scene, 8)->elementIndex = minigameHudHelpGameElements[mode][4];
    i = 0;
    for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
        if (g_Minigame.playerSlots.characterIndex[k] >= 0) {
            slot = g_Minigame.playerSlots.characterIndex[k];
            UI_RECORD_AT(scene, 0xE, i)->frame = UI_FRAME(slot);
            if (g_Minigame.playerSlots.aiControlledInd[k] != 0) {
                slot += 4;
            }
            UI_RECORD_AT(scene, 0x16, i)->frame = UI_FRAME(slot);
            UI_RECORD_AT(scene, 0x12, i)->frame = UI_FRAME(g_Minigame.playerSlots.charID[i]);
            i++;
            if (i >= g_Minigame.miniGameNumberOfParticipants) {
                break;
            }
        }
    }
    if (g_Minigame.grandPrixInd != 0 || g_Minigame.multiPlayerInd != 0
        || g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        for (i = 0x25; i < 0x2A; i++) {
            UI_RECORD(scene, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        UI_RECORD(scene, 0x29)->flags |= UI_FLAG_VISIBLE;
        n = g_MinigameRecords.scores[g_Minigame.GameMode_MiniGame][0].score;
        UI_RECORD(scene, 0x28)->frame = UI_FRAME(g_MinigameRecords.scores[g_Minigame.GameMode_MiniGame][0].charID);
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
            UI_RECORD(scene, 0x26)->elementIndex = 0xD;
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
                overrideUIPartTexture(scene, 0x26, 6, 0x12, g_Minigame.soloMinigameDifficulty + 4);
            } else {
                overrideUIPartTexture(scene, 0x26, 6, 0x12, g_Minigame.soloMinigameDifficulty);
            }
            if (n > 999) {
                n = 999;
            }
            if (n < 100) {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, n / 100 % 10);
            }
            if (n < 10) {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, n / 10 % 10);
            }
            overrideUIPartTexture(scene, 0x26, 3, 0x13, n % 10);
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
            UI_RECORD(scene, 0x26)->elementIndex = 0xC;
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
                overrideUIPartTexture(scene, 0x26, 5, 0x12, g_Minigame.soloMinigameDifficulty + 4);
            } else {
                overrideUIPartTexture(scene, 0x26, 5, 0x12, g_Minigame.soloMinigameDifficulty);
            }
            if (n > 99) {
                n = 99;
            }
            if (n < 10) {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, n / 10);
            }
            overrideUIPartTexture(scene, 0x26, 2, 0x13, n % 10);
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
            UI_RECORD(scene, 0x26)->elementIndex = 0xB;
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
                overrideUIPartTexture(scene, 0x26, 7, 0x12, g_Minigame.soloMinigameDifficulty + 4);
            } else {
                overrideUIPartTexture(scene, 0x26, 7, 0x12, g_Minigame.soloMinigameDifficulty);
            }
            overrideUIPartTexture(scene, 0x26, 1, 0x13, 10);
            if (n > 999) {
                n = 999;
            }
            if (n < 100) {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, n / 100 % 10);
            }
            if (n < 10) {
                overrideUIPartTexture(scene, 0x26, 3, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 3, 0x13, n / 10 % 10);
            }
            overrideUIPartTexture(scene, 0x26, 4, 0x13, n % 10);
        } else {
            UI_RECORD(scene, 0x26)->elementIndex = 0xB;
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
                overrideUIPartTexture(scene, 0x26, 7, 0x12, g_Minigame.soloMinigameDifficulty + 4);
            } else {
                overrideUIPartTexture(scene, 0x26, 7, 0x12, g_Minigame.soloMinigameDifficulty);
            }
            if (n > 9999) {
                n = 9999;
            }
            if (n < 1000) {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, n / 1000);
            }
            if (n < 100) {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, n / 100 % 10);
            }
            if (n < 10) {
                overrideUIPartTexture(scene, 0x26, 3, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 3, 0x13, n / 10 % 10);
            }
            overrideUIPartTexture(scene, 0x26, 4, 0x13, n % 10);
        }
    } else {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY
            || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            UI_RECORD(scene, 0x26)->elementIndex = 0x11;
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
                overrideUIPartTexture(scene, 0x26, 7, 0x12, g_Minigame.soloMinigameDifficulty + 4);
            } else {
                overrideUIPartTexture(scene, 0x26, 7, 0x12, g_Minigame.soloMinigameDifficulty);
            }
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                n = bOD_challenge_nPitches_Points[g_Minigame.soloMinigameDifficulty][1];
            } else {
                n = bB_challengePointsRequired[g_Minigame.soloMinigameDifficulty];
            }
            if (n < 1000) {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 1, 0x13, n / 1000);
            }
            if (n < 100) {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 2, 0x13, n / 100 % 10);
            }
            if (n < 10) {
                overrideUIPartTexture(scene, 0x26, 3, 0x13, 10);
            } else {
                overrideUIPartTexture(scene, 0x26, 3, 0x13, n / 10 % 10);
            }
            overrideUIPartTexture(scene, 0x26, 4, 0x13, n % 10);
        } else {
            UI_RECORD(scene, 0x26)->elementIndex = 0x10;
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
                overrideUIPartTexture(scene, 0x26, 3, 0x12, g_Minigame.soloMinigameDifficulty + 4);
            } else {
                overrideUIPartTexture(scene, 0x26, 3, 0x12, g_Minigame.soloMinigameDifficulty);
            }
        }
        UI_RECORD(scene, 0x27)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (g_Minigame.multiPlayerInd != 0 || g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
        || g_GameLogic.gameStatus == GAME_STATUS_0x28) {
        UI_RECORD(scene, 5)->flags &= ~UI_FLAG_VISIBLE;
    } else if (g_d_GameSettings.exhibitionMatchInd == 0) {
        overrideUIPartTexture(scene, 5, 1, minigameHudHelpGameElements[mode][3], g_Minigame.soloMinigameDifficulty + 4);
    } else {
        overrideUIPartTexture(scene, 5, 1, minigameHudHelpGameElements[mode][3], g_Minigame.soloMinigameDifficulty);
    }
    UI_RECORD(scene, 3)->elementIndex = minigameHudHelpGameElements[mode][0];
    UI_RECORD(scene, 4)->elementIndex = minigameHudHelpGameElements[mode][1];
    UI_RECORD(scene, 5)->elementIndex = minigameHudHelpGameElements[mode][2];
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus != GAME_STATUS_PAUSED) {
        overrideUIPartTexture(scene, 0x20, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), 0xF);
        overrideUIPartTexture(scene, 0x21, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), 0x10);
        overrideUIPartTexture(scene, 0x22, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), 0x11);
        overrideUIPartTexture(scene, 0x23, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), 0x12);
        overrideUIPartTexture(scene, 0x24, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), 0x13);
        UI_RECORD_AT(scene, 0x20, g_Minigame.toyField_inningOptions[0])->elementIndex = EU_VALUE(0xF3, US_JP_DEMO(0xF2, 0xEE, 0xED));
    } else {
        UI_RECORD(scene, 6)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (g_Minigame.pauseInd != 0) {
        for (i = 0; i < 6; i++) {
            UI_RECORD(scene, i)->layer = 2;
        }
    }
    scene->helpPage = g_Minigame.helpPage;
    scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSED;
    scene->flipBackward = 0;
    currentDrawingItem->func = minigameHudHelpUpdate;
}

// .text:0x001258C0 size:0xD44 mapped:0x80764954
void minigameHudHelpUpdate(void) {
    MinigameHelpScene* scene;
    int i;

    scene = (MinigameHelpScene*)currentDrawingItem;
    g_MatchHudState[MATCH_HUD_BYTE(0xC4)] = 0;
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_0x29) {
        goto remove;
    }
    if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_9) {
        goto remove;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_0x28) {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_6) {
            goto remove;
        }
    } else if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_11) {
        goto remove;
    }
    if (scene->panelState == MINIGAME_HELP_PANEL_STATE_CLOSED) {
        scene->helpPage = g_Minigame.helpPage;
        UI_RECORD(scene, 28)->flags &= ~UI_FLAG_VISIBLE;
        if (scene->helpPage == 0) {
            UI_RECORD(scene, 7)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 9)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 8)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 26)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 37)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 3)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 7)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 9)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 8)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 26)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 6)->flags |= UI_FLAG_VISIBLE;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                UI_RECORD(scene, 28)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD(scene, 28)->playMode = UI_PLAY_FORWARD;
            }
            if (g_Minigame.challengeModeInd != 0) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    SET_MENU(MENU_HEADER_CHALLENGE_TOY_FIELD_START);
                } else {
                    SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_START);
                }
            } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                SET_MENU(MENU_HEADER_TOY_FIELD_START);
            } else if (g_Minigame.grandPrixInd != 0) {
                if (g_GameLogic.gameStatus == GAME_STATUS_0x28) {
                    SET_MENU(MENU_HEADER_GRAND_PRIX_START);
                } else {
                    SET_MENU(MENU_HEADER_GRAND_PRIX_NEXT_GAME);
                }
            } else {
                SET_MENU(MENU_HEADER_MINIGAME_START);
            }
        } else {
            if (g_Minigame.multiPlayerInd != 0 || g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                || g_GameLogic.gameStatus == GAME_STATUS_0x28) {
                UI_RECORD(scene, 5)->flags &= ~UI_FLAG_VISIBLE;
            } else if (g_Minigame.helpPage == 2) {
                UI_RECORD(scene, 5)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                UI_RECORD(scene, 5)->flags |= UI_FLAG_VISIBLE;
            }
            UI_RECORD(scene, 4)->frame =
                UI_FRAME(minigameHelpPageIDs[g_Minigame.GameMode_MiniGame][g_Minigame.helpPageMode][g_Minigame.helpPage - 1]);
            if (scene->flipBackward == 0) {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 3)->frame = 0;
            } else {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD(scene, 3)->frame = UI_FRAME(0x14);
            }
            UI_RECORD(scene, 3)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 7)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 9)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 8)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 26)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 6)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            if (g_Minigame.challengeModeInd != 0) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    SET_MENU(MENU_HEADER_CHALLENGE_TOY_FIELD_RULES);
                } else {
                    SET_MENU(MENU_HEADER_CHALLENGE_MINIGAME_RULES);
                }
            } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                SET_MENU(MENU_HEADER_TOY_FIELD_RULES);
            } else if (g_GameLogic.gameStatus == GAME_STATUS_0x28) {
                SET_MENU(MENU_HEADER_GRAND_PRIX_RULES);
            } else {
                SET_MENU(MENU_HEADER_MINIGAME_RULES);
            }
        }
        g_MatchHudState[MATCH_HUD_BYTE(0xC4)] = 1;
        scene->panelState = MINIGAME_HELP_PANEL_STATE_OPENING;
    } else if (scene->panelState == MINIGAME_HELP_PANEL_STATE_OPENING) {
        if (scene->helpPage == 0) {
            if (hudRecordFinished(UI_RECORD(scene, 7))) {
                scene->panelState = MINIGAME_HELP_PANEL_STATE_OPEN;
            }
        } else if (scene->flipBackward == 0) {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, 3)->frame) >= 10) {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
                scene->panelState = MINIGAME_HELP_PANEL_STATE_OPEN;
            }
        } else {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, 3)->frame) <= 10) {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
                scene->panelState = MINIGAME_HELP_PANEL_STATE_OPEN;
            }
        }
        g_MatchHudState[MATCH_HUD_BYTE(0xC4)] = 1;
    } else if (scene->panelState == MINIGAME_HELP_PANEL_STATE_OPEN) {
        if (scene->helpPage == 0) {
            if (scene->helpPage != g_Minigame.helpPage) {
                UI_RECORD(scene, 7)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD(scene, 9)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD(scene, 8)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD(scene, 26)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD(scene, 37)->playMode = UI_PLAY_BACKWARD;
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    UI_RECORD(scene, 28)->playMode = UI_PLAY_BACKWARD;
                }
                scene->flipBackward = 0;
                scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSING;
            }
        } else if (scene->helpPage != g_Minigame.helpPage) {
            if (g_Minigame.helpPageDirLeft == 0) {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
                scene->flipBackward = 0;
            } else {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_BACKWARD;
                scene->flipBackward = 1;
            }
            scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSING;
        } else if (g_Minigame.pauseInd != 0
                   || (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus == GAME_STATUS_PAUSED)) {
            if (pauseControl.minigameHelpState == MINIGAME_PAUSE_HELP_STAGE_CLOSING) {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
                scene->flipBackward = 0;
                scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSING;
            }
        }
    } else if (scene->panelState == MINIGAME_HELP_PANEL_STATE_CLOSING) {
        if (scene->helpPage == 0) {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, 7)->frame) == 0) {
                UI_RECORD(scene, 7)->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, 9)->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, 8)->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, 26)->playMode = UI_PLAY_STOP;
                scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSED;
            }
        } else {
            if (scene->flipBackward == 0) {
                if (UI_FRAME_NUMBER(UI_RECORD(scene, 3)->frame) >= 0x14) {
                    UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
                    scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSED;
                }
            } else {
                if (UI_FRAME_NUMBER(UI_RECORD(scene, 3)->frame) == 0) {
                    UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
                    scene->panelState = MINIGAME_HELP_PANEL_STATE_CLOSED;
                }
            }
            UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
        }
        if (g_Minigame.pauseInd != 0
            || (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus == GAME_STATUS_PAUSED)) {
            if (pauseControl.minigameHelpState == MINIGAME_PAUSE_HELP_STAGE_CLOSING && scene->panelState == MINIGAME_HELP_PANEL_STATE_CLOSED) {
                goto remove;
            }
        }
        g_MatchHudState[MATCH_HUD_BYTE(0xC4)] = 1;
    }
    if (scene->helpPage == 0) {
        if (g_Minigame.toyField_settingsRow == 0) {
            UI_RECORD(scene, 27)->playMode = UI_PLAY_FORWARD;
            for (i = 0; i < 5; i++) {
                if (g_Minigame.toyField_inningOptions[0] != i) {
                    UI_RECORD_AT(scene, 0x20, i)->elementIndex = EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC));
                    UI_RECORD_AT(scene, 0x20, i)->frame = 0;
                    UI_RECORD_AT(scene, 0x20, i)->playMode = UI_PLAY_STOP;
                } else {
                    if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 0x20, i)->frame) > 10) {
                        UI_RECORD_AT(scene, 0x20, i)->frame = UI_FRAME(10);
                    }
                    UI_RECORD_AT(scene, 0x20, i)->elementIndex = EU_VALUE(0xF3, US_JP_DEMO(0xF2, 0xEE, 0xED));
                    UI_RECORD_AT(scene, 0x20, i)->playMode = UI_PLAY_BACKWARD;
                }
            }
            UI_RECORD(scene, 30)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 30)->frame = 0;
        } else {
            UI_RECORD(scene, 27)->frame = 0;
            UI_RECORD(scene, 27)->playMode = UI_PLAY_STOP;
            for (i = 0; i < 5; i++) {
                if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 0x20, i)->frame) >= 10) {
                    UI_RECORD_AT(scene, 0x20, i)->elementIndex = EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC));
                }
                if (g_Minigame.toyField_inningOptions[0] != i) {
                    UI_RECORD_AT(scene, 0x20, i)->frame = 0;
                    UI_RECORD_AT(scene, 0x20, i)->playMode = UI_PLAY_STOP;
                } else {
                    UI_RECORD_AT(scene, 0x20, i)->playMode = UI_PLAY_FORWARD;
                }
            }
            UI_RECORD(scene, 30)->playMode = UI_PLAY_FORWARD;
        }
    }
    return;
remove: // shared exit; writing it out at each goto changes the code
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    if (g_GameLogic.gameStatus == GAME_STATUS_0x29) {
        menuNumber.removeNow = 1;
    }
}

// The scene of minigameHudEventBannerInit and minigameHudEventBannerUpdate.
typedef struct MinigameEventBannerScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 eventFrames;  // counts up every frame the minigame is active; set to 0 when an event starts
    /*0x1A*/ u16 _1A;          // cleared at spawn, never read here
    /*0x1C*/ u16 shownEvent;   // the MINIGAME_HUD_EVENT being shown, or none
} MinigameEventBannerScene;

// .text:0x00125850 size:0x70 mapped:0x807648E4
void minigameHudEventBannerInit(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    addGraphicsElementToScene(node, minigameHudEventBannerRecords);
    g_Minigame.hudEventBannerActiveInd = 0;
    ((MinigameEventBannerScene*)node)->eventFrames = 0;
    ((MinigameEventBannerScene*)node)->_1A = 0;
    ((MinigameEventBannerScene*)node)->shownEvent = MINIGAME_HUD_EVENT_NONE;
    currentDrawingItem->func = minigameHudEventBannerUpdate;
}

// .text:0x00125604 size:0x24C mapped:0x80764698
void minigameHudEventBannerUpdate(void) {
    MinigameEventBannerScene* scene = (MinigameEventBannerScene*)currentDrawingItem;

    if (g_Minigame.minigameInactiveInd == 0) {
        SATURATING_INCREMENT_U16(scene->eventFrames);
        if (scene->shownEvent == MINIGAME_HUD_EVENT_NONE) {
            if (g_Minigame.hudEventType != MINIGAME_HUD_EVENT_NONE) {
                g_Minigame.hudEventDelayFrames--;
                if (g_Minigame.hudEventDelayFrames <= 0) {
                    UI_RECORD(scene, 0)->elementIndex = minigameHudEventBannerElements[g_Minigame.hudEventType];
                    UI_RECORD(scene, 0)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD(scene, 0)->frame = 0;
                    if (g_Minigame.hudEventType == MINIGAME_HUD_EVENT_NEW_ROUND) {
                        overrideUIPartTexture(scene, 0, 1, LANG_US_JP(0x13C, 0x13E), g_Scores.Inning - 1);
                        callSfx(SFX_MINI_NEW_ROUND);
                    }
                    scene->shownEvent = g_Minigame.hudEventType;
                    scene->eventFrames = 0;
                    g_Minigame.hudEventBannerActiveInd = 1;
                    g_Minigame.hudEventType = MINIGAME_HUD_EVENT_NONE;
                }
            }
        } else {
            if (hudRecordFinished(UI_RECORD(scene, 0))) {
                if (scene->shownEvent == MINIGAME_HUD_EVENT_NEW_ROUND) {
                    clearUITextureOverrides((DrawingSceneStruct*)scene, 0);
                }
                UI_RECORD(scene, 0)->flags &= ~UI_FLAG_VISIBLE;
                g_Minigame.hudEventBannerActiveInd = 0;
                g_Minigame.hudEventType = MINIGAME_HUD_EVENT_NONE;
                scene->shownEvent = MINIGAME_HUD_EVENT_NONE;
            }
            if (scene->shownEvent == MINIGAME_HUD_EVENT_START) {
                if (scene->eventFrames == 0x46) {
                    sndFXStartEx(MENU_SFX_MINIGAME_START, MENU_FX_VOLUME(6), SOUND_PAN_CENTER, 0);
                }
            } else if (scene->shownEvent == MINIGAME_HUD_EVENT_GOAL_REACHED) {
#if VERSION >= VERSION_JP // the demos play the sound with music off too
                if (scene->eventFrames == 1 && audioFileDescriptors.enableMusic == 1) {
#else
                if (scene->eventFrames == 1) {
#endif
                    callSfx(SFX_MINI_GOAL_REACHED);
                }
            }
        }
    } else {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// The scene of minigameHudStartMovie. The state is MINIGAME_START_MOVIE_STATE.
typedef struct MinigameStartMovieScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameStartMovieScene;

// .text:0x001254F8 size:0x10C mapped:0x8076458C
void minigameHudStartMovie(void) {
    MinigameStartMovieScene* scene = (MinigameStartMovieScene*)currentDrawingItem;

    if (g_GameLogic.gameStatus != GAME_STATUS_GAME_START_MOVIE) {
        g_Minigame.startMovieHudInd = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_START_MOVIE_STATE_SETUP:
        g_Minigame.startMovieHudInd = 1;
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudStartMovieRecords);
        UI_RECORD(scene, REC_START_MOVIE_TITLE)->elementIndex = minigameHudStartMovieElements[g_Minigame.GameMode_MiniGame];
        if (g_Minigame.grandPrixInd != 0 && g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
            UI_RECORD(scene, 1)->flags |= UI_FLAG_VISIBLE;
        }
        scene->state = MINIGAME_START_MOVIE_STATE_SHOWN;
        break;
    case MINIGAME_START_MOVIE_STATE_SHOWN:
        break;
    }
}

// .text:0x00125480 size:0x78 mapped:0x80764514
u32 minigameHudAnyRecordPlaying(void* scene) {
    UIRecord* rec;
    u32 i;

    for (i = 0; i < ((MinigameHudScene*)scene)->handleCount; i++) {
        rec = UI_RECORD((MinigameHudScene*)scene, i);

        if (rec->playMode == UI_PLAY_FORWARD) {
            if (!hudRecordFinished(rec)) {
                return 1;
            }
        } else if (rec->playMode == UI_PLAY_BACKWARD) {
            if (UI_FRAME_NUMBER(rec->frame) != 0) {
                return 1;
            }
        }
    }
    return 0;
}

// .text:0x00125424 size:0x5C mapped:0x807644B8
u32 minigameHudSeekRecordFrame(void* scene, int handle, u32 targetFrame) {
    UIRecord* rec = UI_RECORD((MinigameHudScene*)scene, handle);

    if (UI_FRAME_NUMBER(rec->frame) < targetFrame) {
        rec->playMode = UI_PLAY_FORWARD;
        return 0;
    }
    if (UI_FRAME_NUMBER(rec->frame) > targetFrame) {
        rec->playMode = UI_PLAY_BACKWARD;
        return 0;
    }
    rec->playMode = UI_PLAY_STOP;
    return 1;
}

// .text:0x0012536C size:0xB8 mapped:0x80764400
u32 minigameHudShouldRemove(void) {
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_MatchHudState[MATCH_HUD_BYTE(0xB7)] != 0) {
        return TRUE;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_POSTGAME) {
        return TRUE;
    }
    if (g_Minigame.pauseInd != 0) {
        if (pauseControl.state == MINIGAME_PAUSE_STATE_EXIT || pauseControl.state == MINIGAME_PAUSE_STATE_QUIT) {
            return TRUE;
        }
        if (pauseControl.state == MINIGAME_PAUSE_STATE_RETRY) {
            return TRUE;
        }
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.framesInGameStatus == 0) {
        return TRUE;
    }
    return FALSE;
}

// The scene of minigameHudTargetPoints. The state is MINIGAME_HUD_STATE.
typedef struct MinigameTargetPointsScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 targetIsRecord;  // 1 when the target is the solo record, 0 when it is the challenge points
} MinigameTargetPointsScene;

// .text:0x00124CE0 size:0x68C mapped:0x80763D74
void minigameHudTargetPoints(void) {
    MinigameTargetPointsScene* scene = (MinigameTargetPointsScene*)currentDrawingItem;
    u32 target;
    s16 maxTarget;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        if (g_Minigame.multiPlayerInd != 0) {
            removeCurrentDrawingItem();
            return;
        } else if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0
                   && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            scene->targetIsRecord = 1;
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY
                   || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            scene->targetIsRecord = 0;
        } else {
            removeCurrentDrawingItem();
            return;
        }
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudTargetPointsRecords);
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
            UI_RECORD(scene, 0)->frame = 0;
            UI_RECORD(scene, 2)->frame = 0;
            break;
        case MINI_GAME_ID_WALLBALL:
            UI_RECORD(scene, 0)->frame = UI_FRAME(1);
            UI_RECORD(scene, 2)->frame = UI_FRAME(1);
            break;
        case MINI_GAME_ID_BARREL_BATTER:
            UI_RECORD(scene, 0)->frame = UI_FRAME(2);
            UI_RECORD(scene, 2)->frame = UI_FRAME(2);
            break;
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
            UI_RECORD(scene, 0)->frame = UI_FRAME(4);
            UI_RECORD(scene, 2)->frame = UI_FRAME(4);
            break;
        case MINI_GAME_ID_PIRANHA_PANIC:
            UI_RECORD(scene, 0)->frame = UI_FRAME(3);
            UI_RECORD(scene, 2)->frame = UI_FRAME(3);
            break;
        case MINI_GAME_ID_STAR_DASH:
            UI_RECORD(scene, 0)->frame = UI_FRAME(5);
            UI_RECORD(scene, 2)->frame = UI_FRAME(5);
            break;
        }
        UI_RECORD(scene, 3)->frame = UI_FRAME(scene->targetIsRecord);
        UI_RECORD(scene, 4)->elementIndex = LANG_US_JP(0x142, 0x144) + (scene->targetIsRecord != 0 ? -1 : 0);
        UI_RECORD(scene, REC_TARGET_DIGITS)->frame = UI_FRAME(0x3D);
        UI_RECORD(scene, REC_TARGET_DIGITS + 1)->frame = UI_FRAME(0x3D);
        UI_RECORD(scene, REC_TARGET_DIGITS + 2)->frame = UI_FRAME(0x3D);
        UI_RECORD(scene, REC_TARGET_DIGITS + 3)->frame = UI_FRAME(0x3D);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        if (scene->targetIsRecord != 0) {
            target = g_MinigameRecords.scores[g_Minigame.GameMode_MiniGame][0].score;
        } else {
            target = g_Minigame.pointsReqToWin_challenge;
        }
        maxTarget = minigameScoreCaps[g_Minigame.GameMode_MiniGame];
        if (target > maxTarget) {
            target = maxTarget;
        }
        overrideUIPartTexture(scene, REC_TARGET_DIGITS, 1, LANG_US_JP(0x145, 0x147), target % 10000 / 1000);
        overrideUIPartTexture(scene, REC_TARGET_DIGITS + 1, 1, LANG_US_JP(0x145, 0x147), target % 1000 / 100);
        overrideUIPartTexture(scene, REC_TARGET_DIGITS + 2, 1, LANG_US_JP(0x145, 0x147), target % 100 / 10);
        overrideUIPartTexture(scene, REC_TARGET_DIGITS + 3, 1, LANG_US_JP(0x145, 0x147), target % 10);
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
            if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
                UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            }
            break;
        case MINI_GAME_ID_WALLBALL:
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            break;
        case MINI_GAME_ID_BARREL_BATTER:
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            break;
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
            if (g_Minigame.ccs.chompState != CCS_CHOMP_STATE_CHASE) {
                UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            }
            break;
        case MINI_GAME_ID_PIRANHA_PANIC:
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            break;
        case MINI_GAME_ID_STAR_DASH:
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            break;
        }
        break;
    }
}

// The scene of minigameHudPitchesRemaining. The state is MINIGAME_HUD_STATE.
typedef struct MinigamePitchesRemainingScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x24 - 0x1E];
    /*0x24*/ s8 pitchesLeft;  // pitches left in the turn
    /*0x25*/ u8 turnCount;    // Bob-omb derby: the turn number
    /*0x26*/ u8 _26[0x1C - 0x2];
} MinigamePitchesRemainingScene;

// .text:0x00124738 size:0x5A8 mapped:0x807637CC
void minigameHudPitchesRemaining(void) {
    MinigamePitchesRemainingScene* scene = (MinigamePitchesRemainingScene*)currentDrawingItem;
    int n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudPitchesRemainingRecords);
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            overrideUIPartTexture(scene, 1, 4, LANG_US_JP(0x14D, 0x14F), 1);
        }
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_GameLogic.framesInGameStatus == 0) {
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                scene->pitchesLeft = g_Minigame.bODRoundStartingNumPitches - g_Minigame.miniGameTurnCounter;
                scene->turnCount = g_Minigame.miniGameTurnCounter;
            } else {
                scene->pitchesLeft = g_Minigame.bB_pitchesRemainingInTurn;
            }
        }
        n = scene->pitchesLeft;
        if (n > 99) {
            n = 99;
        }
        if (n > 1) {
            UI_RECORD(scene, REC_PITCHES_COUNT)->frame = 0;
            if (n >= 10) {
                overrideUIPartTexture(scene, REC_PITCHES_COUNT, 1, LANG_US_JP(0x14E, 0x150), n % 100 / 10);
            } else {
                overrideUIPartTexture(scene, REC_PITCHES_COUNT, 1, LANG_US_JP(0x14E, 0x150), 10);
            }
            overrideUIPartTexture(scene, REC_PITCHES_COUNT, 2, LANG_US_JP(0x14E, 0x150), n % 10);
            UI_RECORD(scene, REC_PITCHES_LAST)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, REC_PITCHES_LAST)->frame = 0;
        } else {
            UI_RECORD(scene, REC_PITCHES_COUNT)->frame = UI_FRAME(1);
            UI_RECORD(scene, REC_PITCHES_LAST)->playMode = UI_PLAY_FORWARD;
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0
                && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                if (g_Minigame.bODRoundStartingNumPitches <= scene->turnCount && scene->turnCount < 0x13) {
                    UI_RECORD(scene, REC_PITCHES_COUNT)->frame = UI_FRAME(1);
                    UI_RECORD(scene, REC_PITCHES_LAST)->playMode = UI_PLAY_STOP;
                    UI_RECORD(scene, REC_PITCHES_LAST)->frame = 0;
                    UI_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
                    UI_RECORD(scene, 3)->frame = 0;
                }
            }
            if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
                if (scene->pitchesLeft <= 1 && g_Pitcher.pitcherActionState >= PITCHER_ACTION_STATE_NO_CONTACT) {
                    UI_RECORD(scene, REC_PITCHES_WARNING)->playMode = UI_PLAY_FORWARD;
                } else {
                    minigameHudSeekRecordFrame(scene, REC_PITCHES_WARNING, 14);
                }
            } else {
                if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_PITCHES_WARNING)->frame) != 0) {
                    UIRecord* rec = UI_RECORD(scene, REC_PITCHES_WARNING);
                    u32 reached;

                    if (UI_FRAME_NUMBER(rec->frame) < 0x18) {
                        rec->playMode = UI_PLAY_FORWARD;
                        reached = FALSE;
                    } else if (UI_FRAME_NUMBER(rec->frame) > 0x18) {
                        rec->playMode = UI_PLAY_BACKWARD;
                        reached = FALSE;
                    } else {
                        rec->playMode = UI_PLAY_STOP;
                        reached = TRUE;
                    }
                    if (reached) {
                        UI_RECORD(scene, REC_PITCHES_WARNING)->frame = 0;
                    }
                }
            }
        } else {
            if (g_Minigame.bB_pitchesRemainingInTurn == 0 && g_GameLogic.gameStatus != GAME_STATUS_DEFAULT
                && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT && g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
                UI_RECORD(scene, REC_PITCHES_WARNING)->playMode = UI_PLAY_FORWARD;
            } else {
                minigameHudSeekRecordFrame(scene, REC_PITCHES_WARNING, 14);
            }
        }
        break;
    }
}

// The scene of minigameHudRoundCounter. The state is MINIGAME_HUD_STATE.
typedef struct MinigameRoundCounterScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameRoundCounterScene;

// .text:0x001243A4 size:0x394 mapped:0x80763438
void minigameHudRoundCounter(void) {
    MinigameRoundCounterScene* scene = (MinigameRoundCounterScene*)currentDrawingItem;
    u32 inning;
    u32 limit;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudRoundCounterRecords);
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
            UI_RECORD(scene, REC_ROUND_BANNER)->frame = 0;
            break;
        case MINI_GAME_ID_WALLBALL:
            UI_RECORD(scene, REC_ROUND_BANNER)->frame = UI_FRAME(1);
            break;
        case MINI_GAME_ID_BARREL_BATTER:
            UI_RECORD(scene, REC_ROUND_BANNER)->frame = UI_FRAME(2);
            break;
        }
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
            inning = g_Scores.Inning;
            limit = g_Scores.inningLimit;
            break;
        case MINI_GAME_ID_WALLBALL:
            inning = g_Scores.Inning;
            limit = g_Scores.inningLimit;
            break;
        case MINI_GAME_ID_BARREL_BATTER:
            inning = g_Scores.Inning;
            limit = g_Scores.inningLimit;
            break;
        }
        if (limit > 9) {
            limit = 9;
        }
        if (inning > limit) {
            inning = limit;
        }
        overrideUIPartTexture(scene, REC_ROUND_INNING, 1, LANG_US_JP(0x140, 0x142), inning);
        overrideUIPartTexture(scene, REC_ROUND_INNING, 4, LANG_US_JP(0x140, 0x142), limit);
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
            if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
                UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            }
            break;
        case MINI_GAME_ID_WALLBALL:
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            break;
        case MINI_GAME_ID_BARREL_BATTER:
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            break;
        }
        if (g_System.animationsFrozen != 0) {
            UI_RECORD(scene, REC_ROUND_INNING)->playMode = UI_PLAY_STOP;
        } else {
            UI_RECORD(scene, REC_ROUND_INNING)->playMode = UI_PLAY_FORWARD;
        }
        break;
    }
}

// The scene of minigameHudTimer. The state is MINIGAME_TIMER_STATE.
typedef struct MinigameTimerScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameTimerScene;

// .text:0x00123EBC size:0x4E8 mapped:0x80762F50
void minigameHudTimer(void) {
    MinigameTimerScene* scene;
    u32 n;
    u32 j;

    scene = (MinigameTimerScene*)currentDrawingItem;
    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_TIMER_STATE_SETUP:
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudCcsTimerRecords);
            break;
        case MINI_GAME_ID_PIRANHA_PANIC:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudPiranhaTimerRecords);
            break;
        case MINI_GAME_ID_STAR_DASH:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudStarTimerRecords);
            break;
        }
        scene->state = MINIGAME_TIMER_STATE_RUN;
        break;
    case MINIGAME_TIMER_STATE_RUN:
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
            minigameHudSeekRecordFrame(scene, 0, 12);
            if (g_Minigame.ccs.chompState == CCS_CHOMP_STATE_CHASE) {
                scene->state = MINIGAME_TIMER_STATE_CHASE;
            }
            break;
        case MINI_GAME_ID_PIRANHA_PANIC:
            minigameHudSeekRecordFrame(scene, 0, 10);
            break;
        case MINI_GAME_ID_STAR_DASH:
            minigameHudSeekRecordFrame(scene, 0, 10);
            break;
        }
        break;
    case MINIGAME_TIMER_STATE_CHASE:
    case 4:
        UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
        if (g_Minigame.ccs.chompState != CCS_CHOMP_STATE_CHASE) {
            if (hudRecordFinished(UI_RECORD(scene, 0)) != FALSE) {
                UI_RECORD(scene, 0)->frame = 0;
                scene->state = MINIGAME_TIMER_STATE_RUN;
            }
        }
        break;
    }
    n = g_Minigame.minigameFramesRemaining * 100 / FRAMES_PER_SECOND;
    if (n > 9999) {
        n = 9999;
    }
    j = 0;
    do {
        overrideUIPartTexture(scene, 1, j * 4 + 1, LANG_US_JP(0x138, 0x13A), n % 10000 / 1000);
        overrideUIPartTexture(scene, 1, j * 4 + 2, LANG_US_JP(0x138, 0x13A), n % 1000 / 100);
        overrideUIPartTexture(scene, 1, j * 4 + 3, LANG_US_JP(0x138, 0x13A), n % 100 / 10);
        overrideUIPartTexture(scene, 1, j * 4 + 4, LANG_US_JP(0x138, 0x13A), n % 10);
        j++;
    } while (j < 2);
    if (n < 1000) {
        if (g_System.animationsFrozen != 0) {
            UI_RECORD(scene, 1)->playMode = UI_PLAY_STOP;
        } else {
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        }
    } else {
        UI_RECORD(scene, 1)->frame = 0;
        UI_RECORD(scene, 1)->playMode = UI_PLAY_STOP;
    }
}

// The scene of minigameHudPlayerMarkers. The state is MINIGAME_HUD_STATE.
typedef struct MinigamePlayerMarkersScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigamePlayerMarkersScene;

// .text:0x00123990 size:0x52C mapped:0x80762A24
void minigameHudPlayerMarkers(void) {
    MinigamePlayerMarkersScene* scene = (MinigamePlayerMarkersScene*)currentDrawingItem;
    u32 i;
    s16 x;
    s16 y;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudPlayerMarkersRecords);
        i = 0;
        do {
            switch (g_Minigame.GameMode_MiniGame) {
            case MINI_GAME_ID_WALLBALL:
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->elementIndex = LANG_US_JP(0xB3, 0xB1);
                break;
            case MINI_GAME_ID_CHAINCHOMP_SPRINT:
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->elementIndex = LANG_US_JP(0xB5, 0xB3);
                break;
            case MINI_GAME_ID_PIRANHA_PANIC:
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->elementIndex = LANG_US_JP(0xB4, 0xB2);
                break;
            case MINI_GAME_ID_STAR_DASH:
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->elementIndex = LANG_US_JP(0xB6, 0xB4);
                break;
            }
            i++;
        } while (i < MINIGAME_PLAYER_COUNT);
        i = 0;
        do {
            if (g_Minigame.playerSlots.characterIndex[i] < 0) {
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags &= ~UI_FLAG_VISIBLE;
            } else if (g_Minigame.playerSlots.aiControlledInd[i] != 0) {
                overrideUIPartTexture(scene, REC_PLAYER_MARKER + i, 1, 6, g_Minigame.playerSlots.characterIndex[i] + 4);
            } else {
                overrideUIPartTexture(scene, REC_PLAYER_MARKER + i, 1, 6, g_Minigame.playerSlots.characterIndex[i]);
            }
            i++;
        } while (i < MINIGAME_PLAYER_COUNT);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        i = 0;
        do {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                switch (g_Minigame.GameMode_MiniGame) {
                case MINI_GAME_ID_WALLBALL:
                    worldToScreen(g_Pitcher.pitcher.x, 0.0f, g_Pitcher.pitcher.z, &x, &y);
                    if (i == (s8)g_Minigame.minigamePlayerSelectedOrder && g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_PRE_PITCH) {
                        UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                    break;
                case MINI_GAME_ID_CHAINCHOMP_SPRINT:
                    worldToScreen(g_Runners[i].position.x, g_Runners[i].position.y, g_Runners[i].position.z, &x, &y);
                    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING) {
                        UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                    break;
                case MINI_GAME_ID_PIRANHA_PANIC:
                case MINI_GAME_ID_STAR_DASH:
                    worldToScreen(g_Fielders[(s8)g_Minigame.minigameFielderIndex[i]].pos.x,
                                g_Fielders[(s8)g_Minigame.minigameFielderIndex[i]].pos.y,
                                g_Fielders[(s8)g_Minigame.minigameFielderIndex[i]].pos.z, &x, &y);
                    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING) {
                        UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                    break;
                default:
                    x = 0x28A;
                    y = 0x1EA;
                    UI_RECORD(scene, REC_PLAYER_MARKER + i)->flags &= ~UI_FLAG_VISIBLE;
                    break;
                }
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->pos.x = x;
                UI_RECORD(scene, REC_PLAYER_MARKER + i)->pos.y = y;
            }
            i++;
        } while (i < MINIGAME_PLAYER_COUNT);
        break;
    }
}

// The scene of minigameHudBodStreak. The state is MINIGAME_HUD_STATE.
typedef struct MinigameBodStreakScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameBodStreakScene;

// .text:0x001235B8 size:0x3D8 mapped:0x8076264C
void minigameHudBodStreak(void) {
    MinigameBodStreakScene* scene = (MinigameBodStreakScene*)currentDrawingItem;
    u32 n;
    u32 digit;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBodStreakRecords);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT
            && g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] >= 2) {
            UI_RECORD(scene, REC_BOD_STREAK_HAND)->frame = UI_FRAME(g_Batter.batterHand != BATTING_HAND_RIGHT);
            n = g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0];
            if (n > 99) {
                n = 99;
            }
            if (n < 10) {
                UI_RECORD(scene, REC_BOD_STREAK_ONE_DIGIT)->playMode = UI_PLAY_FORWARD;
                digit = n % 10;
                overrideUIPartTexture(scene, REC_BOD_STREAK_ONE_DIGIT, 4, LANG_US_JP(0x104, 0x103), digit);
                overrideUIPartTexture(scene, REC_BOD_STREAK_ONE_DIGIT, 5, LANG_US_JP(0x104, 0x103), digit);
                overrideUIPartTexture(scene, REC_BOD_STREAK_ONE_DIGIT, 6, LANG_US_JP(0x104, 0x103), digit);
                UI_RECORD(scene, REC_BOD_STREAK_TWO_DIGITS)->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, REC_BOD_STREAK_TWO_DIGITS)->frame = 0;
            } else {
                UI_RECORD(scene, REC_BOD_STREAK_TWO_DIGITS)->playMode = UI_PLAY_FORWARD;
                digit = n % 10;
                overrideUIPartTexture(scene, REC_BOD_STREAK_TWO_DIGITS, 4, LANG_US_JP(0x104, 0x103), digit);
                overrideUIPartTexture(scene, REC_BOD_STREAK_TWO_DIGITS, 5, LANG_US_JP(0x104, 0x103), digit);
                overrideUIPartTexture(scene, REC_BOD_STREAK_TWO_DIGITS, 6, LANG_US_JP(0x104, 0x103), digit);
                digit = n % 100 / 10;
                overrideUIPartTexture(scene, REC_BOD_STREAK_TWO_DIGITS, 7, LANG_US_JP(0x104, 0x103), digit);
                overrideUIPartTexture(scene, REC_BOD_STREAK_TWO_DIGITS, 8, LANG_US_JP(0x104, 0x103), digit);
                overrideUIPartTexture(scene, REC_BOD_STREAK_TWO_DIGITS, 9, LANG_US_JP(0x104, 0x103), digit);
                UI_RECORD(scene, REC_BOD_STREAK_ONE_DIGIT)->playMode = UI_PLAY_STOP;
                UI_RECORD(scene, REC_BOD_STREAK_ONE_DIGIT)->frame = 0;
            }
        } else {
            UI_RECORD(scene, REC_BOD_STREAK_ONE_DIGIT)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, REC_BOD_STREAK_TWO_DIGITS)->playMode = UI_PLAY_BACKWARD;
        }
        break;
    }
}

// The scene of minigameHudBodHomeRunPoints. The state is MINIGAME_BOD_HOME_RUN_STATE. Its children read tallyStep.
typedef struct MinigameBodHomeRunPointsScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 tallyFrames;  // counts up between the tally steps
    /*0x1A*/ u16 tallyStep;    // 0 to 2; the children show their popups at 1; the points ease toward the target while it is not 0
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 shownPoints;  // the points on screen, easing toward the target
} MinigameBodHomeRunPointsScene;

// The scene of minigameHudBodKingBombBonus, a child of the home run points scene. The state is MINIGAME_HUD_POPUP_STATE.
typedef struct MinigameBodKingBombBonusScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameBodKingBombBonusScene;

// .text:0x001231D4 size:0x3E4 mapped:0x80762268
void minigameHudBodKingBombBonus(void) {
    DrawingSceneStruct* node = currentDrawingItem;
    MinigameBodHomeRunPointsScene* parent = (MinigameBodHomeRunPointsScene*)node->currentDrawingItem;
    MinigameBodKingBombBonusScene* scene = (MinigameBodKingBombBonusScene*)node;
    u32 total;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBodKingBombBonusRecords);
        scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        break;
    case MINIGAME_HUD_POPUP_STATE_WAIT:
        UI_RECORD(scene, REC_KING_BOMB_TITLE)->playMode = UI_PLAY_BACKWARD;
        if (parent->tallyStep == 1) {
            if (g_Minigame.bOD_KingBombInd != 0) {
                if (g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] >= 2) {
                    UI_RECORD(scene, REC_KING_BOMB_TITLE)->elementIndex = LANG_US_JP(0x164, 0x166);
                    UI_RECORD(scene, REC_KING_BOMB_TOTAL)->anchorSub = 0;
                } else {
                    UI_RECORD(scene, REC_KING_BOMB_TITLE)->elementIndex = LANG_US_JP(0x163, 0x165);
                    UI_RECORD(scene, REC_KING_BOMB_TOTAL)->anchorSub = 0;
                }
                total = bOD_scoreConsts[BOD_SCORE_KING_BOMB_BONUS];
                if (total > 9999) {
                    total = 9999;
                }
                if (total >= 1000) {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 4, LANG_US_JP(0x167, 0x169), total % 10000 / 1000);
                } else if (total >= 100) {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 4, LANG_US_JP(0x167, 0x169), 11);
                } else {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 4, LANG_US_JP(0x167, 0x169), 10);
                }
                if (total >= 100) {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 3, LANG_US_JP(0x167, 0x169), total % 1000 / 100);
                } else if (total >= 10) {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 3, LANG_US_JP(0x167, 0x169), 11);
                } else {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 3, LANG_US_JP(0x167, 0x169), 10);
                }
                if (total >= 10) {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 2, LANG_US_JP(0x167, 0x169), total % 100 / 10);
                } else {
                    overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 2, LANG_US_JP(0x167, 0x169), 11);
                }
                overrideUIPartTexture(scene, REC_KING_BOMB_TOTAL, 1, LANG_US_JP(0x167, 0x169), total % 10);
                scene->state = MINIGAME_HUD_POPUP_STATE_SHOWN;
            }
        }
        break;
    case MINIGAME_HUD_POPUP_STATE_SHOWN:
        UI_RECORD(scene, REC_KING_BOMB_TITLE)->playMode = UI_PLAY_FORWARD;
        if (parent->tallyStep != 1) {
            scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        }
        break;
    }
}

// The scene of minigameHudBodStreakBonus, a child of the home run points scene. The state is MINIGAME_HUD_POPUP_STATE.
typedef struct MinigameBodStreakBonusScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameBodStreakBonusScene;

// .text:0x00122D24 size:0x4B0 mapped:0x80761DB8
void minigameHudBodStreakBonus(void) {
    DrawingSceneStruct* node = currentDrawingItem;
    MinigameBodHomeRunPointsScene* parent = (MinigameBodHomeRunPointsScene*)node->currentDrawingItem;
    MinigameBodStreakBonusScene* scene = (MinigameBodStreakBonusScene*)node;
    u32 streak;
    u32 total;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBodStreakBonusRecords);
        scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        break;
    case MINIGAME_HUD_POPUP_STATE_WAIT:
        UI_RECORD(scene, REC_STREAK_BONUS_TITLE)->playMode = UI_PLAY_BACKWARD;
        if (parent->tallyStep == 1) {
            streak = g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0];
            if (streak < 2) {
                break;
            }
            if (g_Minigame.bOD_KingBombInd != 0) {
                UI_RECORD(scene, REC_STREAK_BONUS_TITLE)->elementIndex = LANG_US_JP(0x164, 0x166);
                UI_RECORD(scene, REC_STREAK_BONUS_NUMBERS)->anchorSub = 1;
            } else {
                UI_RECORD(scene, REC_STREAK_BONUS_TITLE)->elementIndex = LANG_US_JP(0x163, 0x165);
                UI_RECORD(scene, REC_STREAK_BONUS_NUMBERS)->anchorSub = 0;
            }
            streak = g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0];
            if (streak > 99) {
                streak = 99;
            }
            if (streak >= 10) {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 6, LANG_US_JP(0x166, 0x168), streak % 100 / 10);
            } else {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 6, LANG_US_JP(0x166, 0x168), 10);
            }
            overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 5, LANG_US_JP(0x166, 0x168), streak % 10);
            total = bOD_scoreConsts[BOD_SCORE_STREAK_BONUS] * g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0];
            if (total > 9999) {
                total = 9999;
            }
            if (total >= 1000) {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 4, LANG_US_JP(0x167, 0x169), total % 10000 / 1000);
            } else if (total >= 100) {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 4, LANG_US_JP(0x167, 0x169), 11);
            } else {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 4, LANG_US_JP(0x167, 0x169), 10);
            }
            if (total >= 100) {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 3, LANG_US_JP(0x167, 0x169), total % 1000 / 100);
            } else if (total >= 10) {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 3, LANG_US_JP(0x167, 0x169), 11);
            } else {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 3, LANG_US_JP(0x167, 0x169), 10);
            }
            if (total >= 10) {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 2, LANG_US_JP(0x167, 0x169), total % 100 / 10);
            } else {
                overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 2, LANG_US_JP(0x167, 0x169), 11);
            }
            overrideUIPartTexture(scene, REC_STREAK_BONUS_NUMBERS, 1, LANG_US_JP(0x167, 0x169), total % 10);
            scene->state = MINIGAME_HUD_POPUP_STATE_SHOWN;
        }
        break;
    case MINIGAME_HUD_POPUP_STATE_SHOWN:
        UI_RECORD(scene, REC_STREAK_BONUS_TITLE)->playMode = UI_PLAY_FORWARD;
        if (parent->tallyStep != 1) {
            scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        }
        break;
    }
}

// .text:0x001226D4 size:0x650 mapped:0x80761768
void minigameHudBodHomeRunPoints(void) {
    MinigameBodHomeRunPointsScene* scene = (MinigameBodHomeRunPointsScene*)currentDrawingItem;
    MiniGameStruct* mg = &g_Minigame;
    u32 n;
    u32 digit;
    u32 k;
    int diff;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_BOD_HOME_RUN_STATE_SETUP:
        insertSceneTask(minigameHudBodStreakBonus, ((DrawingSceneStruct*)scene)->priority);
        insertSceneTask(minigameHudBodKingBombBonus, ((DrawingSceneStruct*)scene)->priority);
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBodHomeRunPointsRecords);
        scene->state = MINIGAME_BOD_HOME_RUN_STATE_IDLE;
        break;
    case MINIGAME_BOD_HOME_RUN_STATE_IDLE:
        UI_RECORD(scene, REC_HR_POINTS_TEXT)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_HR_POINTS_TEXT)->frame = 0;
        UI_RECORD(scene, 1)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 1)->frame = 0;
        UI_RECORD(scene, REC_HR_POINTS_ONES)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_HR_POINTS_ONES)->frame = 0;
        UI_RECORD(scene, REC_HR_POINTS_TENS)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_HR_POINTS_TENS)->frame = 0;
        UI_RECORD(scene, REC_HR_POINTS_HUNDREDS)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_HR_POINTS_HUNDREDS)->frame = 0;
        if (mg->bOD_hrHudEvent != 0) {
            mg->bOD_hrHudEvent = 0;
            scene->tallyFrames = 0;
            scene->tallyStep = 0;
            scene->state = MINIGAME_BOD_HOME_RUN_STATE_START;
        }
        break;
    case MINIGAME_BOD_HOME_RUN_STATE_START:
        UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 1)->frame = 0;
        UI_RECORD(scene, REC_HR_POINTS_ONES)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, REC_HR_POINTS_ONES)->frame = 0;
        UI_RECORD(scene, REC_HR_POINTS_TENS)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, REC_HR_POINTS_TENS)->frame = 0;
        UI_RECORD(scene, REC_HR_POINTS_HUNDREDS)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, REC_HR_POINTS_HUNDREDS)->frame = 0;
        scene->state = MINIGAME_BOD_HOME_RUN_STATE_TALLY;
        break;
    case MINIGAME_BOD_HOME_RUN_STATE_TALLY:
        if (minigameHudSeekRecordFrame(scene, REC_HR_POINTS_TEXT, 0x10)) {
            SATURATING_INCREMENT_U16(scene->tallyFrames);
            if (scene->tallyFrames >= minigameHudBodHomeRunPointsDelays[VIDEO_RATE][scene->tallyStep]) {
                scene->tallyFrames = 0;
                scene->tallyStep++;
            }
            if (scene->tallyStep == 2) {
                scene->state = MINIGAME_BOD_HOME_RUN_STATE_ROWS_WAIT;
            }
        }
        break;
    case MINIGAME_BOD_HOME_RUN_STATE_ROWS_WAIT:
        if (hudRecordFinished(UI_RECORD(scene, REC_HR_POINTS_HUNDREDS)) != FALSE && hudRecordFinished(UI_RECORD(scene, REC_HR_POINTS_TENS))
            && hudRecordFinished(UI_RECORD(scene, REC_HR_POINTS_ONES)) && hudRecordFinished(UI_RECORD(scene, 1))) {
            UI_RECORD(scene, REC_HR_POINTS_TEXT)->playMode = UI_PLAY_FORWARD;
            scene->state = MINIGAME_BOD_HOME_RUN_STATE_BANNER_WAIT;
        }
        break;
    case MINIGAME_BOD_HOME_RUN_STATE_BANNER_WAIT:
        if (hudRecordFinished(UI_RECORD(scene, REC_HR_POINTS_TEXT))) {
            scene->state = MINIGAME_BOD_HOME_RUN_STATE_IDLE;
        }
        break;
    }
    if (scene->tallyStep != 0) {
        diff = g_Minigame.miniGameLatestPoints[g_Minigame.rosterID] - scene->shownPoints;
        if (diff != 0) {
            if (diff / 4 != 0) {
                scene->shownPoints += diff / 4;
            } else {
                scene->shownPoints += diff / __abs(diff);
            }
        }
    } else {
        scene->shownPoints = g_Ball.Hit_HorizontalPower;
    }
    n = scene->shownPoints;
    if (n > 999) {
        n = 999;
    }
    if (n >= 100) {
        UI_RECORD(scene, REC_HR_POINTS_TEXT)->elementIndex = LANG_US_JP(0x107, 0x106);
    } else if (n >= 10) {
        UI_RECORD(scene, REC_HR_POINTS_TEXT)->elementIndex = LANG_US_JP(0x109, 0x108);
    } else {
        UI_RECORD(scene, REC_HR_POINTS_TEXT)->elementIndex = LANG_US_JP(0x10A, 0x109);
    }
    digit = n % 1000 / 100;
    k = 1;
    do {
        overrideUIPartTexture(scene, REC_HR_POINTS_HUNDREDS, k, LANG_US_JP(0x11B, 0x11D), digit);
        k++;
    } while (k <= 3);
    digit = n % 100 / 10;
    k = 1;
    do {
        overrideUIPartTexture(scene, REC_HR_POINTS_TENS, k, LANG_US_JP(0x11B, 0x11D), digit);
        k++;
    } while (k <= 3);
    digit = n % 10;
    k = 1;
    do {
        overrideUIPartTexture(scene, REC_HR_POINTS_ONES, k, LANG_US_JP(0x11B, 0x11D), digit);
        k++;
    } while (k <= 3);
}

// The scene of minigameHudBodDistance. The state is MINIGAME_HUD_STATE.
typedef struct MinigameBodDistanceScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 digitsVisible;  // 1 once a home run event starts, 0 when the ball is not live
    /*0x20*/ u16 shownDistance;  // the distance on screen, easing toward the target
} MinigameBodDistanceScene;

// .text:0x00122334 size:0x3A0 mapped:0x807613C8
void minigameHudBodDistance(void) {
    MinigameBodDistanceScene* scene = (MinigameBodDistanceScene*)currentDrawingItem;
    MiniGameStruct* mg = &g_Minigame;
    int diff;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBodDistanceRecords);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        if (mg->bOD_hrHudEvent != 0) {
            scene->digitsVisible = 1;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            if (scene->digitsVisible != 0) {
                UI_RECORD(scene, REC_BOD_DISTANCE_DIGITS)->playMode = UI_PLAY_FORWARD;
            } else {
                minigameHudSeekRecordFrame(scene, REC_BOD_DISTANCE_DIGITS, 10);
            }
            if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE && g_Ball.bODQualifyingHitInd != 0) {
                diff = g_Ball.Hit_HorizontalPower - scene->shownDistance;
                if (diff != 0) {
                    if (diff / 4 != 0) {
                        scene->shownDistance += diff / 4;
                    } else {
                        scene->shownDistance += diff / __abs(diff);
                    }
                }
            } else if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_LANDED && g_Ball.hitWallInd == 0) {
                scene->shownDistance = g_Ball.ballDistanceFromHome;
            }
            n = scene->shownDistance;
            if (n > 999) {
                n = 999;
            }
            if (n >= 100) {
                overrideUIPartTexture(scene, REC_BOD_DISTANCE_DIGITS, 3, LANG_US_JP(0x169, 0x16B), n % 1000 / 100);
            } else {
                overrideUIPartTexture(scene, REC_BOD_DISTANCE_DIGITS, 3, LANG_US_JP(0x169, 0x16B), 10);
            }
            if (n >= 10) {
                overrideUIPartTexture(scene, REC_BOD_DISTANCE_DIGITS, 2, LANG_US_JP(0x169, 0x16B), n % 100 / 10);
            } else {
                overrideUIPartTexture(scene, REC_BOD_DISTANCE_DIGITS, 2, LANG_US_JP(0x169, 0x16B), 10);
            }
            overrideUIPartTexture(scene, REC_BOD_DISTANCE_DIGITS, 1, LANG_US_JP(0x169, 0x16B), n % 10);
        } else {
            UI_RECORD(scene, REC_BOD_DISTANCE_DIGITS)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, REC_BOD_DISTANCE_DIGITS)->frame = 0;
            scene->digitsVisible = 0;
            scene->shownDistance = 0;
        }
        break;
    }
}

// The scene of minigameHudBodPitchRoulette. The state is MINIGAME_BOD_PITCH_ROULETTE_STATE.
typedef struct MinigameBodPitchRouletteScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 spinFrames;         // counts up while the wheel spins
    /*0x1A*/ u16 stopRequested;      // 1 when the wheel should land
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 slotIndex;          // the wheel slot under the pointer, 0 to 6
    /*0x20*/ u16 targetPitch;        // the pitch the wheel should land on
    /*0x22*/ u16 avoidKingOnRandom;  // 1 after the choose step; a random pitch then skips the king pitch
    /*0x24*/ u32 sndHandle;          // the spin sound, or SND_ID_ERROR
} MinigameBodPitchRouletteScene;

// .text:0x00121908 size:0xA2C mapped:0x8076099C
void minigameHudBodPitchRoulette(void) {
    MinigameBodPitchRouletteScene* scene = (MinigameBodPitchRouletteScene*)currentDrawingItem;
    u16* timer = &((MinigameBodPitchRouletteScene*)currentDrawingItem)->spinFrames;
    MiniGameStruct* mg = &g_Minigame;
    u32 i;
    u32 n;
    u8 playMode;
    u32 tier;

    if (minigameHudShouldRemove()) {
        if (scene->state != MINIGAME_BOD_PITCH_ROULETTE_STATE_SETUP) {
            if (scene->sndHandle != SND_ID_ERROR) {
                sndFXKeyOff(scene->sndHandle);
                sndFXCtrl(scene->sndHandle, 7, 0);
                scene->sndHandle = SND_ID_ERROR;
            }
        }
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (scene->sndHandle != SND_ID_ERROR) {
        sndFXCtrl(scene->sndHandle, 7, g_Minigame.pauseInd != 0 ? 0 : minigameSoundVolumes[0x1C]);
    }
    switch (scene->state) {
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBodPitchRouletteRecords);
        UI_RECORD(scene, 8)->flags &= ~UI_FLAG_VISIBLE;
        scene->slotIndex = RandomInt_Sim(6);
        scene->sndHandle = SND_ID_ERROR;
        scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PRE_PITCH;
        // fallthrough
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PRE_PITCH:
        mg->bOD_pitchTypeReadyInd = 0;
        if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_PRE_PITCH) {
            scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_CHOOSE;
        }
        break;
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_CHOOSE:
        if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
            UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x156, 0x158);
            UI_RECORD(scene, 1)->elementIndex = LANG_US_JP(0x153, 0x155);
            UI_RECORD(scene, 6)->elementIndex = LANG_US_JP(0x151, 0x153);
            UI_RECORD(scene, 7)->frame = 0;
        } else {
            UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x157, 0x159);
            UI_RECORD(scene, 1)->elementIndex = LANG_US_JP(0x154, 0x156);
            UI_RECORD(scene, 6)->elementIndex = LANG_US_JP(0x152, 0x154);
            UI_RECORD(scene, 7)->frame = UI_FRAME(1);
        }
        if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0) {
            if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0
                && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                tier = g_Minigame.miniGameTurnCounter / 5;
                if (tier >= 4) {
                    tier = 3;
                }
            } else {
                tier = g_Minigame.soloMinigameDifficulty;
            }
            if (g_Minigame.miniGameTurnCounter % 10 == g_Minigame.bOD_kingBombTurn) {
                scene->targetPitch = BARREL_BATTER_PITCH_NUM_KING;
            } else {
                scene->targetPitch = RandomIndexFromWeights(&bOD_bB_pitchRouletteWeights[tier * 6], 6);
            }
            scene->avoidKingOnRandom = 1;
        } else if (g_Minigame.grandPrixInd != 0 && g_Minigame.humanPlayerCount == 1
                   && g_Minigame.playerSlots.aiControlledInd[g_Minigame.rosterID] == 0) {
            if (g_Minigame.miniGameTurnCounter % 10 == g_Minigame.bOD_kingBombTurn && g_Scores.Inning == g_Minigame.bOD_kingBombInning) {
                scene->targetPitch = BARREL_BATTER_PITCH_NUM_KING;
            } else {
                scene->targetPitch = RandomIndexFromWeights(bOD_bB_pitchRouletteWeightsDefault, 6);
            }
            scene->avoidKingOnRandom = 1;
        } else {
            scene->targetPitch = RandomInt_Sim(6);
            scene->avoidKingOnRandom = 1;
        }
        scene->spinFrames = 0;
        scene->stopRequested = 0;
        scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_SPIN_START;
        // fallthrough
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_SPIN_START:
        playMode = g_Minigame.pauseInd == 0;
        UI_RECORD(scene, 1)->playMode = playMode;
        UI_RECORD(scene, 6)->playMode = playMode;
        if (hudRecordFinished(UI_RECORD(scene, 6)) != FALSE) {
            if (hudRecordFinished(UI_RECORD(scene, 1))) {
                scene->sndHandle = callSfx(minigameSoundIDs[0x1C]); // SFX_MINI_BOBOMB_ROULETTE_SPIN
                scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_SPIN;
            }
        }
        break;
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_SPIN:
        SATURATING_INCREMENT_U16(*timer);
        if (g_Minigame.humanPlayerCount - (g_Minigame.playerSlots.aiControlledInd[g_Minigame.rosterID] == 0)) {
            if (*timer >= 0x6E) {
                if (bOD_bB_pitchRouletteTypes[(scene->slotIndex + 1U) % BOD_ROULETTE_SLOT_COUNT] == scene->targetPitch) {
                    scene->stopRequested = 1;
                }
            }
            i = 0;
            do {
                if (g_Minigame.playerSlots.characterIndex[i] >= 0 && g_Minigame.playerSlots.characterIndex[i] < 4
                    && i != g_Minigame.rosterID && g_Minigame.playerSlots.aiControlledInd[i] == 0
                    && g_Minigame.pauseInd == 0
                    && (g_Controls[g_Minigame.playerSlots.characterIndex[i]].newButtonInput & INPUT_BUTTON_A)) {
                    scene->stopRequested = 1;
                    break;
                }
                i++;
            } while (i < MINIGAME_PLAYER_COUNT);
            if (scene->stopRequested ? FALSE : TRUE) {
                UI_RECORD(scene, 8)->flags |= UI_FLAG_VISIBLE;
            } else {
                UI_RECORD(scene, 8)->flags &= ~UI_FLAG_VISIBLE;
            }
        } else {
            if (*timer >= 0x32) {
                if (bOD_bB_pitchRouletteTypes[(scene->slotIndex + 1U) % BOD_ROULETTE_SLOT_COUNT] == scene->targetPitch) {
                    scene->stopRequested = 1;
                }
            }
        }
        UI_RECORD(scene, 2)->playMode = g_Minigame.pauseInd == 0;
        if (hudRecordFinished(UI_RECORD(scene, 2)) != FALSE) {
            UI_RECORD(scene, 2)->frame = 0;
            scene->slotIndex = (scene->slotIndex + 1U) % BOD_ROULETTE_SLOT_COUNT;
            if (scene->stopRequested != 0) {
                UI_RECORD(scene, 2)->playMode = UI_PLAY_STOP;
                sndFXKeyOff(scene->sndHandle);
                sndFXCtrl(scene->sndHandle, 7, 0);
                scene->sndHandle = SND_ID_ERROR;
                callSfx(minigameSoundIDs[0x1D]); // SFX_MINI_BOBOMB_ROULETTE_STOP
                scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_LANDED;
            }
        }
        break;
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_LANDED:
        UI_RECORD(scene, 3)->playMode = g_Minigame.pauseInd == 0;
        if (hudRecordFinished(UI_RECORD(scene, 3)) != FALSE) {
            UI_RECORD(scene, 3)->frame = 0;
            UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
            scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_APPLY;
        }
        break;
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_APPLY:
        playMode = UI_PLAY_BACKWARD;
        if (g_Minigame.pauseInd != 0) {
            playMode = UI_PLAY_STOP;
        }
        UI_RECORD(scene, 1)->playMode = playMode;
        UI_RECORD(scene, 6)->playMode = playMode;
        if (UI_FRAME_NUMBER(UI_RECORD(scene, 6)->frame) == 0 && UI_FRAME_NUMBER(UI_RECORD(scene, 1)->frame) == 0) {
            mg->bOD_pitchTypeReadyInd = 1;
            mg->bODPitchType = bOD_bB_pitchRouletteTypes[scene->slotIndex];
            if (mg->bODPitchType == BOD_ROULETTE_RANDOM_PITCH_TYPE) {
                do {
                    mg->bODPitchType = RandomInt_Sim(BOD_RANDOM_PITCH_TYPE_COUNT);
                } while (scene->avoidKingOnRandom != 0 && mg->bODPitchType == BARREL_BATTER_PITCH_NUM_KING);
                mg->bOD_randomPitchInd = 1;
            } else {
                mg->bOD_randomPitchInd = 0;
            }
            scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PITCH_END;
        }
        break;
    case MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PITCH_END:
        if (g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_PRE_PITCH) {
            scene->state = MINIGAME_BOD_PITCH_ROULETTE_STATE_WAIT_PRE_PITCH;
        }
        break;
    }
    n = bOD_bB_pitchRouletteTypes[scene->slotIndex];
    overrideUIPartTexture(scene, 3, 1, LANG_US_JP(0x15B, 0x15D), n);
    overrideUIPartTexture(scene, 3, 2, LANG_US_JP(0x15C, 0x15E), n);
    n = bOD_bB_pitchRouletteTypes[(scene->slotIndex + 1U) % BOD_ROULETTE_SLOT_COUNT];
    overrideUIPartTexture(scene, 4, 1, LANG_US_JP(0x15B, 0x15D), n);
    overrideUIPartTexture(scene, 4, 2, LANG_US_JP(0x15C, 0x15E), n);
}

// The scene of minigameHudWallBallScoreboard. The state is MINIGAME_HUD_STATE.
typedef struct MinigameWallBallScoreboardScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x24 - 0x1E];
    /*0x24*/ u8 scoreRising[0x1C];  // by player slot: 1 while the score counts up
} MinigameWallBallScoreboardScene;

// .text:0x00121304 size:0x604 mapped:0x80760398
void minigameHudWallBallScoreboard(void) {
    MinigameWallBallScoreboardScene* scene = (MinigameWallBallScoreboardScene*)currentDrawingItem;
    MinigameWallBallScoreboardScene* scoreboard = (MinigameWallBallScoreboardScene*)currentDrawingItem;
    int leader;
    u32 flag;
    s8 slot;
    int character;
    int diff;
    u32 n;
    u32 i;
    u32 changed = 0;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else {
        switch (scene->state) {
        case MINIGAME_HUD_STATE_SETUP:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudWallBallScoreboardRecords);
            i = 0;
            do {
                slot = g_Minigame.playerSlots.playOrder[i];
                if (slot < 0) {
                    UI_RECORD_AT(scene, 1, i)->flags &= ~UI_FLAG_VISIBLE;
                } else {
                    character = g_Minigame.playerSlots.characterIndex[slot];
                    overrideUIPartTexture(scene, 9 + i, 1, LANG_US_JP(0x65, 0x63), character);
                    UI_RECORD_AT(scene, REC_WALL_BALL_CHARACTER, i)->frame = UI_FRAME(inMemRoster[0][character].stats.CharID);
                }
                i++;
            } while (i < MINIGAME_PLAYER_COUNT);
            i = 0;
            do {
                UI_RECORD_AT(scene, 0x2D, i)->flags &= ~UI_FLAG_VISIBLE;
                i++;
            } while (i < MINIGAME_PLAYER_COUNT);
            scene->state = MINIGAME_HUD_STATE_UPDATE;
            break;
        case MINIGAME_HUD_STATE_UPDATE:
            leader = minigame_getLeadingPlayer();
            flag = minigame_displayedPointsAllTied();
            i = 0;
            do {
                slot = g_Minigame.playerSlots.playOrder[i];
                if (slot >= 0) {
                    diff = g_Minigame.miniGameCurrentPoints[slot] - g_Minigame.minigamePoints_current_Latest[slot][0];
                    if (diff != 0) {
                        if (diff > 0) {
                            scoreboard->scoreRising[slot] = 1;
                        }
                        if (diff / 8 != 0) {
                            g_Minigame.minigamePoints_current_Latest[slot][0] += diff / 8;
                        } else {
                            g_Minigame.minigamePoints_current_Latest[slot][0] += diff / __abs(diff);
                        }
                        changed = 1;
                    } else {
                        g_Minigame.minigamePoints_current_Latest[slot][0] = g_Minigame.miniGameCurrentPoints[slot];
                        if (scoreboard->scoreRising[slot] != 0) {
                            scoreboard->scoreRising[slot] = 0;
                            UI_RECORD_AT(scene, 0x19, i)->frame = 0;
                            UI_RECORD_AT(scene, 0x19, i)->playMode = UI_PLAY_FORWARD;
                            UI_RECORD_AT(scene, REC_WALL_BALL_SCORE, i * 4)->frame = 0;
                            UI_RECORD_AT(scene, REC_WALL_BALL_SCORE + 1, i * 4)->frame = 0;
                            UI_RECORD_AT(scene, REC_WALL_BALL_SCORE + 2, i * 4)->frame = 0;
                            UI_RECORD_AT(scene, REC_WALL_BALL_SCORE + 3, i * 4)->frame = 0;
                        }
                    }
                    n = g_Minigame.minigamePoints_current_Latest[slot][0];
                    if (n > 9999) {
                        n = 9999;
                    }
                    overrideUIPartTexture(scene, i * 4 + REC_WALL_BALL_SCORE, 1, LANG_US_JP(0x66, 0x64), n % 10000 / 1000);
                    overrideUIPartTexture(scene, i * 4 + REC_WALL_BALL_SCORE + 1, 1, LANG_US_JP(0x66, 0x64), n % 1000 / 100);
                    overrideUIPartTexture(scene, i * 4 + REC_WALL_BALL_SCORE + 2, 1, LANG_US_JP(0x66, 0x64), n % 100 / 10);
                    overrideUIPartTexture(scene, i * 4 + REC_WALL_BALL_SCORE + 3, 1, LANG_US_JP(0x66, 0x64), n % 10);
                    if (i == g_Minigame.turnNumberWithinRound) {
                        minigameHudSeekRecordFrame(scene, i + 1, 10);
                    } else {
                        minigameHudSeekRecordFrame(scene, i + 1, 0);
                    }
                    if (flag == 0 && g_Minigame.minigamePoints_current_Latest[slot][0] == g_Minigame.minigamePoints_current_Latest[leader][0]) {
                        UI_RECORD_AT(scene, 0x2D, i)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        UI_RECORD_AT(scene, 0x2D, i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                }
                i++;
            } while (i < MINIGAME_PLAYER_COUNT);
            break;
        }
        if (changed != 0) {
            sndFXStartEx(MENU_SFX_SCORE_UPDATE, MENU_FX_VOLUME(9), SOUND_PAN_CENTER, 0);
        }
    }
}

// The scene of minigameHudWallBallTurnsRemaining. The state is MINIGAME_WALL_BALL_TURNS_STATE.
typedef struct MinigameWallBallTurnsRemainingScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 turnsLeft;   // innings left, counting the current one
    /*0x20*/ u16 shownTurns;  // the value last drawn
} MinigameWallBallTurnsRemainingScene;

// .text:0x00120FF8 size:0x30C mapped:0x8076008C
void minigameHudWallBallTurnsRemaining(void) {
    MinigameWallBallTurnsRemainingScene* scene = (MinigameWallBallTurnsRemainingScene*)currentDrawingItem;
    UIRecord* rec;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_WALL_BALL_TURNS_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudWallBallTurnsRemainingRecords);
        UI_RECORD(scene, 2)->frame = UI_FRAME(13);
        scene->turnsLeft = scene->shownTurns = g_Scores.inningLimit;
        scene->state = MINIGAME_WALL_BALL_TURNS_STATE_IDLE;
        break;
    case MINIGAME_WALL_BALL_TURNS_STATE_IDLE:
        if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
            scene->turnsLeft = g_Scores.inningLimit - (g_Scores.Inning - 1);
        }
        n = scene->turnsLeft;
        if (n > 9) {
            n = 9;
        }
        overrideUIPartTexture(scene, REC_WALL_TURNS_ONES, 1, LANG_US_JP(0x14E, 0x150), n % 10);
        rec = UI_RECORD(scene, 0);
        if (UI_FRAME_NUMBER(rec->frame) < 10) {
            rec->playMode = UI_PLAY_FORWARD;
        } else if (UI_FRAME_NUMBER(rec->frame) > 10) {
            rec->playMode = UI_PLAY_BACKWARD;
        } else {
            rec->playMode = UI_PLAY_STOP;
        }
        if (scene->shownTurns != scene->turnsLeft) {
            if (scene->shownTurns < scene->turnsLeft) {
                UI_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 2)->frame = 0;
            } else if (scene->shownTurns - scene->turnsLeft == 2) {
                UI_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 3)->frame = 0;
                UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
                scene->state = MINIGAME_WALL_BALL_TURNS_STATE_TURN_CHANGE;
            }
            scene->shownTurns = scene->turnsLeft;
        }
        break;
    case MINIGAME_WALL_BALL_TURNS_STATE_TURN_CHANGE:
        if (hudRecordFinished(UI_RECORD(scene, 0)) != FALSE) {
            UI_RECORD(scene, 0)->frame = UI_FRAME(10);
            scene->state = MINIGAME_WALL_BALL_TURNS_STATE_IDLE;
        }
        break;
    }
}

// .text:0x00120F5C size:0x9C mapped:0x8075FFF0
int minigameHudWallBallHitPoints(void) {
    s16 multiplier = 1;

    if (g_Minigame.multiPlayerInd != 0 || g_Minigame.grandPrixInd != 0
        || g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        if (g_Scores.Inning == g_Scores.inningLimit) {
            multiplier = wallBall_lastInningMultiplier;
        }
    }
    if (g_Minigame.wallBall_hitNoteBlock == 1) {
        return wallBall_pitchPowerAndCoinTable[10] * multiplier;
    }
    return g_Minigame.miniGameLatestPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] * multiplier;
}

// The scene of minigameHudWallBallPointsPopup. The state is MINIGAME_WALL_BALL_POPUP_STATE.
typedef struct MinigameWallBallPointsPopupScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 popupPending;  // 1 at the start of a play, 0 once the popup is set up
} MinigameWallBallPointsPopupScene;

// .text:0x0012089C size:0x6C0 mapped:0x8075F930
void minigameHudWallBallPointsPopup(void) {
    MinigameWallBallPointsPopupScene* scene = (MinigameWallBallPointsPopupScene*)currentDrawingItem;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        scene->popupPending = 1;
    }
    switch (scene->state) {
    case MINIGAME_WALL_BALL_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudWallBallPointsPopupRecords);
        scene->state = MINIGAME_WALL_BALL_POPUP_STATE_SHOW;
        break;
    case MINIGAME_WALL_BALL_POPUP_STATE_SHOW:
        UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 3)->frame = 0;
        UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 0)->frame = 0;
        UI_RECORD(scene, 1)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 1)->frame = 0;
        UI_RECORD(scene, 2)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 2)->frame = 0;
        UI_RECORD(scene, 4)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 4)->frame = 0;
        if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
            break;
        }
        if (g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT && g_Minigame.ballStoppedBreakingWallsInd == 0) {
            break;
        }
        if (g_Minigame.wallBall_hitBowserWall != 0) {
            callSfx(SFX_MINI_WALL_BALL_BOWSER_HIT);
            UI_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
            if (g_Minigame.multiPlayerInd != 0 || g_Minigame.grandPrixInd != 0
                || g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                n = g_Minigame.miniGameCurrentPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] / 2;
                if (n != 0) {
                    if (n > 999) {
                        n = 999;
                    }
                    if (n >= 100) {
                        overrideUIPartTexture(scene, 4, 4, LANG_US_JP(0x11C, 0x11E), 11);
                        overrideUIPartTexture(scene, 4, 3, LANG_US_JP(0x11C, 0x11E), n % 1000 / 100);
                    } else if (n >= 10) {
                        overrideUIPartTexture(scene, 4, 4, LANG_US_JP(0x11C, 0x11E), 10);
                        overrideUIPartTexture(scene, 4, 3, LANG_US_JP(0x11C, 0x11E), 11);
                    } else {
                        overrideUIPartTexture(scene, 4, 4, LANG_US_JP(0x11C, 0x11E), 10);
                        overrideUIPartTexture(scene, 4, 3, LANG_US_JP(0x11C, 0x11E), 10);
                    }
                    if (n >= 10) {
                        overrideUIPartTexture(scene, 4, 2, LANG_US_JP(0x11C, 0x11E), n % 100 / 10);
                    } else {
                        overrideUIPartTexture(scene, 4, 2, LANG_US_JP(0x11C, 0x11E), 11);
                    }
                    overrideUIPartTexture(scene, 4, 1, LANG_US_JP(0x11C, 0x11E), n % 10);
                    UI_RECORD(scene, 4)->playMode = UI_PLAY_FORWARD;
                }
            }
        } else {
            n = minigameHudWallBallHitPoints();
            if (n > 999) {
                n = 999;
            }
            if (n >= 100) {
                overrideUIPartTexture(scene, 3, 3, LANG_US_JP(0x11B, 0x11D), n % 1000 / 100);
            } else {
                overrideUIPartTexture(scene, 3, 3, LANG_US_JP(0x11B, 0x11D), 10);
            }
            if (n >= 10) {
                overrideUIPartTexture(scene, 3, 2, LANG_US_JP(0x11B, 0x11D), n % 100 / 10);
            } else {
                overrideUIPartTexture(scene, 3, 2, LANG_US_JP(0x11B, 0x11D), 10);
            }
            overrideUIPartTexture(scene, 3, 1, LANG_US_JP(0x11B, 0x11D), n % 10);
            UI_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
            if (g_Minigame.wallBall_hitNoteBlock == 1) {
                UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            }
        }
        scene->popupPending = 0;
        scene->state = MINIGAME_WALL_BALL_POPUP_STATE_WAIT;
        break;
    case MINIGAME_WALL_BALL_POPUP_STATE_WAIT:
        if (!minigameHudAnyRecordPlaying(scene)) {
            if (scene->popupPending != 0) {
                scene->state = MINIGAME_WALL_BALL_POPUP_STATE_SHOW;
            }
        }
        break;
    }
}

// The scene of minigameHudWallBallBowserPenalty. The state is MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE.
typedef struct MinigameWallBallBowserPenaltyScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 penaltyPending;  // 1 at the start of a play, 0 once the penalty values are set
    /*0x20*/ u8 _20[0x4];
    /*0x24*/ s16 popupPoints[4];  // the penalty for each player, negative when it is a loss
} MinigameWallBallBowserPenaltyScene;

// .text:0x0012026C size:0x630 mapped:0x8075F300
void minigameHudWallBallBowserPenalty(void) {
    MinigameWallBallBowserPenaltyScene* scene = (MinigameWallBallBowserPenaltyScene*)currentDrawingItem;
    s16* popup = (s16*)currentDrawingItem; // popup[0x12 + i] is popupPoints[i]; the field changes the code
    u32 i;
    u32 k;
    s16 half;
    s16 third;
    s16 points;
    u32 type;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
        scene->penaltyPending = 1;
    }
    switch (scene->state) {
    case MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudWallBallBowserPenaltyRecords);
        scene->state = MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_ARM;
        break;
    case MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_ARM:
        i = 0;
        do {
            for (k = 0; k < 4; k++) {
                UI_RECORD_AT(scene, REC_BOWSER_PENALTY + k, i * 4)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, REC_BOWSER_PENALTY + k, i * 4)->frame = 0;
            }
            i++;
        } while (i < MINIGAME_PLAYER_COUNT);
        if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
            break;
        }
        if (g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT && g_Minigame.ballStoppedBreakingWallsInd == 0) {
            break;
        }
        if (g_Minigame.wallBall_hitBowserWall == 0) {
            break;
        }
        if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0
            && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            break;
        }
        half = g_Minigame.miniGameCurrentPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] / 2;
        third = half / 3;
        i = 0;
        do {
            if (g_Minigame.playerSlots.playOrder[i] >= 0) {
                if (i == g_Minigame.turnNumberWithinRound) {
                    popup[0x12 + i] = -half;
                } else {
                    popup[0x12 + i] = third;
                }
            } else {
                popup[0x12 + i] = 0;
            }
            i++;
        } while (i < MINIGAME_PLAYER_COUNT);
        scene->penaltyPending = 0;
        scene->state = MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_WAIT_NEXT_PLAY;
        break;
    case MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_WAIT_NEXT_PLAY:
        if (scene->penaltyPending == 0) {
            break;
        }
        i = 0;
        do {
            points = popup[0x12 + i];
            if (points != 0) {
                if (points < 0) {
                    n = -points;
                    if (n > 999) {
                        n = 999;
                    }
                    type = LANG_US_JP(0x59, 0x57);
                } else {
                    n = points;
                    if (n > 999) {
                        n = 999;
                    }
                    type = LANG_US_JP(0x5A, 0x58);
                }
                if (n != 0) {
                    if (n >= 100) {
                        UI_RECORD_AT(scene, 1, i)->frame = UI_FRAME(2);
                    } else if (n >= 10) {
                        UI_RECORD_AT(scene, 1, i)->frame = UI_FRAME(1);
                    } else {
                        UI_RECORD_AT(scene, 1, i)->frame = 0;
                    }
                    overrideUIPartTexture(scene, i * 4 + REC_BOWSER_PENALTY, 1, type, 11);
                    overrideUIPartTexture(scene, i * 4 + REC_BOWSER_PENALTY + 1, 1, type, n % 1000 / 100);
                    overrideUIPartTexture(scene, i * 4 + REC_BOWSER_PENALTY + 2, 1, type, n % 100 / 10);
                    overrideUIPartTexture(scene, i * 4 + REC_BOWSER_PENALTY + 3, 1, type, n % 10);
                    UI_RECORD_AT(scene, REC_BOWSER_PENALTY, i * 4)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT(scene, REC_BOWSER_PENALTY + 1, i * 4)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT(scene, REC_BOWSER_PENALTY + 2, i * 4)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT(scene, REC_BOWSER_PENALTY + 3, i * 4)->playMode = UI_PLAY_FORWARD;
                }
            }
            i++;
        } while (i < MINIGAME_PLAYER_COUNT);
        scene->state = MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_SHOWING;
        break;
    case MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_SHOWING:
        if (!minigameHudAnyRecordPlaying(scene)) {
            scene->state = MINIGAME_WALL_BALL_BOWSER_PENALTY_STATE_ARM;
        }
        break;
    }
}

// .text:0x0011FDB0 size:0x4BC mapped:0x8075EE44
// Barrel charge meter: 10 segments, lit up to the charge level. The level tiers are 0 to 3 (low), 4 to 6 (mid) and 7 up (high).
#define BB_CHARGE_METER_SEGMENTS 10
#define BB_CHARGE_METER_TIER_LOW_MAX 3
#define BB_CHARGE_METER_TIER_MID_MAX 6

// The scene of minigameHudBarrelBatterChargeMeter. The state is MINIGAME_HUD_STATE.
typedef struct MinigameBarrelChargeMeterScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 litSegments;  // how many of the ten segments are lit, grows one per frame up to the limit
} MinigameBarrelChargeMeterScene;

void minigameHudBarrelBatterChargeMeter(void) {
    MinigameBarrelChargeMeterScene* scene = (MinigameBarrelChargeMeterScene*)currentDrawingItem;
    u32 i;
    u32 j;
    u32 limit;
    s16 hrPitch;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBarrelBatterChargeMeterRecords);
        i = 0;
        UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x120, 0x122) + (g_Batter.batterHand != BATTING_HAND_RIGHT ? -1 : 0);
        do {
            j = 1;
            do {
                overrideUIPartTexture(scene, i + REC_CHARGE_METER_SEGMENT, j, LANG_US_JP(0x121, 0x123), i);
                j++;
            } while (j <= 4);
            i++;
        } while (i < BB_CHARGE_METER_SEGMENTS);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        hrPitch = g_Minigame.bB_bombBarrelID_bOD_hrPitch;
        if (hrPitch >= 0 && hrPitch < 15) {
            limit = BB_CHARGE_METER_SEGMENTS;
        } else {
            limit = g_Minigame.barrelBatterChargeMeter;
            if (limit > BB_CHARGE_METER_SEGMENTS) {
                limit = BB_CHARGE_METER_SEGMENTS;
            }
        }
        if (scene->litSegments < limit) {
            scene->litSegments = scene->litSegments + 1;
        } else {
            scene->litSegments = limit;
        }
        if (scene->litSegments <= BB_CHARGE_METER_TIER_LOW_MAX) {
            i = 0;
            do {
                UI_RECORD_AT(scene, REC_CHARGE_METER_SEGMENT, i)->elementIndex = LANG_US_JP(0x122, 0x124);
                i++;
            } while (i < BB_CHARGE_METER_SEGMENTS);
            UI_RECORD(scene, REC_CHARGE_METER_TEXT)->elementIndex = LANG_US_JP(0x126, 0x128);
        } else if (scene->litSegments <= BB_CHARGE_METER_TIER_MID_MAX) {
            i = 0;
            do {
                UI_RECORD_AT(scene, REC_CHARGE_METER_SEGMENT, i)->elementIndex = LANG_US_JP(0x123, 0x125);
                i++;
            } while (i < BB_CHARGE_METER_SEGMENTS);
            UI_RECORD(scene, REC_CHARGE_METER_TEXT)->elementIndex = LANG_US_JP(0x127, 0x129);
        } else {
            i = 0;
            do {
                UI_RECORD_AT(scene, REC_CHARGE_METER_SEGMENT, i)->elementIndex = LANG_US_JP(0x124, 0x126);
                i++;
            } while (i < BB_CHARGE_METER_SEGMENTS);
            UI_RECORD(scene, REC_CHARGE_METER_TEXT)->elementIndex = LANG_US_JP(0x128, 0x12A);
        }
        for (i = 0; i < scene->litSegments; i++) {
            UI_RECORD_AT(scene, REC_CHARGE_METER_SEGMENT, i)->rgba = (UI_RECORD_AT(scene, REC_CHARGE_METER_SEGMENT, i)->rgba & 0xFFFFFF00) | 0xFF;
        }
        for (; i < BB_CHARGE_METER_SEGMENTS; i++) {
            UI_RECORD_AT(scene, REC_CHARGE_METER_SEGMENT, i)->rgba &= 0xFFFFFF00;
        }
        break;
    }
    if (scene->litSegments >= bB_dropConsts[VIDEO_RATE][2]) {
        if (g_Minigame.pauseInd == 0) {
            if (g_d_GameSettings.FrameCountWhileNotAtMainMenu % 45 == 0) {
                callSfx(SFX_MINI_CHARGE_METER_PULSE);
            }
        }
    }
}

// The scene of minigameHudBarrelBatterPoints. The state is MINIGAME_HUD_POPUP_STATE.
typedef struct MinigameBarrelBatterPointsScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameBarrelBatterPointsScene;

// .text:0x0011FA58 size:0x358 mapped:0x8075EAEC
void minigameHudBarrelBatterPoints(void) {
    MinigameBarrelBatterPointsScene* scene = (MinigameBarrelBatterPointsScene*)currentDrawingItem;
    s16 points;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBarrelBatterPointsRecords);
        scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        break;
    case MINIGAME_HUD_POPUP_STATE_WAIT:
        UI_RECORD(scene, 0)->frame = UI_FRAME(g_Batter.batterHand == BATTING_HAND_RIGHT);
        UI_RECORD(scene, REC_BARREL_POINTS_DIGITS)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_BARREL_POINTS_DIGITS)->frame = 0;
        if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            if (g_Minigame.barrelBatter_scoreCalculatedInd != 0) {
                points = g_Minigame.bB_totalPoints;
                if (points > 0) {
                    g_Minigame.bB_totalPoints = 0;
                    n = points;
                    if (n > 9999) {
                        n = 9999;
                    }
                    overrideUIPartTexture(scene, REC_BARREL_POINTS_DIGITS, 4, LANG_US_JP(0x11B, 0x11D), n >= 1000 ? n % 10000 / 1000 : 10);
                    overrideUIPartTexture(scene, REC_BARREL_POINTS_DIGITS, 3, LANG_US_JP(0x11B, 0x11D), n >= 100 ? n % 1000 / 100 : 10);
                    overrideUIPartTexture(scene, REC_BARREL_POINTS_DIGITS, 2, LANG_US_JP(0x11B, 0x11D), n >= 10 ? n % 100 / 10 : 10);
                    overrideUIPartTexture(scene, REC_BARREL_POINTS_DIGITS, 1, LANG_US_JP(0x11B, 0x11D), n % 10);
                    UI_RECORD(scene, REC_BARREL_POINTS_DIGITS)->playMode = UI_PLAY_FORWARD;
                    scene->state = MINIGAME_HUD_POPUP_STATE_SHOWN;
                }
            }
        }
        break;
    case MINIGAME_HUD_POPUP_STATE_SHOWN:
        if (hudRecordFinished(UI_RECORD(scene, REC_BARREL_POINTS_DIGITS))) {
            if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
                scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
            }
        }
        break;
    }
}

// The scene of minigameHudBarrelBatterBarrelsHit. The state is MINIGAME_HUD_POPUP_STATE.
typedef struct MinigameBarrelBarrelsHitScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameBarrelBarrelsHitScene;

// .text:0x0011F778 size:0x2E0 mapped:0x8075E80C
void minigameHudBarrelBatterBarrelsHit(void) {
    MinigameBarrelBarrelsHitScene* scene = (MinigameBarrelBarrelsHitScene*)currentDrawingItem;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBarrelBatterBarrelsHitRecords);
        scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        break;
    case MINIGAME_HUD_POPUP_STATE_WAIT:
        UI_RECORD(scene, 0)->frame = UI_FRAME(g_Batter.batterHand == BATTING_HAND_RIGHT);
        UI_RECORD(scene, REC_BARRELS_HIT_COUNT)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_BARRELS_HIT_COUNT)->frame = 0;
        if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            if (g_Minigame.barrelBatter_scoreCalculatedInd != 0 && g_Minigame.barrelBatter_barrelsHit >= 2) {
                n = g_Minigame.barrelBatter_barrelsHit;
                if (n > 99) {
                    n = 99;
                }
                if (n < 10) {
                    UI_RECORD(scene, REC_BARRELS_HIT_COUNT)->elementIndex = LANG_US_JP(0x12A, 0x12C);
                } else {
                    UI_RECORD(scene, REC_BARRELS_HIT_COUNT)->elementIndex = LANG_US_JP(0x129, 0x12B);
                }
                overrideUIPartTexture(scene, REC_BARRELS_HIT_COUNT, 5, LANG_US_JP(0x12C, 0x12E), n % 100 / 10);
                overrideUIPartTexture(scene, REC_BARRELS_HIT_COUNT, 4, LANG_US_JP(0x12C, 0x12E), n % 10);
                UI_RECORD(scene, REC_BARRELS_HIT_COUNT)->playMode = UI_PLAY_FORWARD;
                scene->state = MINIGAME_HUD_POPUP_STATE_SHOWN;
            }
        }
        break;
    case MINIGAME_HUD_POPUP_STATE_SHOWN:
        if (hudRecordFinished(UI_RECORD(scene, REC_BARRELS_HIT_COUNT))) {
            if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
                scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
            }
        }
        break;
    }
}

// The scene of minigameHudBarrelBatterBombBarrel. The state is MINIGAME_HUD_POPUP_STATE.
typedef struct MinigameBarrelBombBarrelScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameBarrelBombBarrelScene;

// .text:0x0011F508 size:0x270 mapped:0x8075E59C
void minigameHudBarrelBatterBombBarrel(void) {
    MinigameBarrelBombBarrelScene* scene = (MinigameBarrelBombBarrelScene*)currentDrawingItem;
    u32 n;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudBarrelBatterBombBarrelRecords);
        scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        break;
    case MINIGAME_HUD_POPUP_STATE_WAIT:
        UI_RECORD(scene, 0)->frame = UI_FRAME(g_Batter.batterHand == BATTING_HAND_RIGHT);
        UI_RECORD(scene, REC_BOMB_BARREL_DIGIT)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_BOMB_BARREL_DIGIT)->frame = 0;
        if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            if (g_Minigame.barrelBatter_scoreCalculatedInd != 0 && g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw != 0) {
                n = bB_turnConsts[BB_TURN_CONST_BOMB_BONUS_PITCHES];
                if (n > 9) {
                    n = 9;
                }
                overrideUIPartTexture(scene, REC_BOMB_BARREL_DIGIT, 2, LANG_US_JP(0x12F, 0x131), n % 10);
                UI_RECORD(scene, REC_BOMB_BARREL_DIGIT)->playMode = UI_PLAY_FORWARD;
                scene->state = MINIGAME_HUD_POPUP_STATE_SHOWN;
            }
        }
        break;
    case MINIGAME_HUD_POPUP_STATE_SHOWN:
        if (hudRecordFinished(UI_RECORD(scene, REC_BOMB_BARREL_DIGIT))) {
            if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
                scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
            }
        }
        break;
    }
}

// .text:0x0011F4B4 size:0x54 mapped:0x8075E548
void minigameHudCcsAddGemPoints(int player, int bonus) {
    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_CHAINCHOMP_SPRINT) {
        return;
    }
    g_Minigame.ccsDisplayedPoints[player] += ccs_itemGemCounts[bonus ? 2 : 0].points;
}

// .text:0x0011F480 size:0x34 mapped:0x8075E514
void minigameHudCcsSyncDisplayedPoints(void) {
    u32 i;

    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_CHAINCHOMP_SPRINT) {
        return;
    }
    i = 0;
    do {
        g_Minigame.ccsDisplayedPoints[i] = g_Minigame.miniGameCurrentPoints[i];
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
}

// The scene of minigameHudCcsScoreboard. The state is MINIGAME_HUD_STATE.
typedef struct MinigameCcsScoreboardScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x24 - 0x1E];
    /*0x24*/ u8 scoreRising[0x1C];  // by player slot: 1 while the score counts up
} MinigameCcsScoreboardScene;

// .text:0x0011F02C size:0x454 mapped:0x8075E0C0
void minigameHudCcsScoreboard(void) {
    MinigameCcsScoreboardScene* scene = (MinigameCcsScoreboardScene*)currentDrawingItem;
    MinigameCcsScoreboardScene* scoreboard = (MinigameCcsScoreboardScene*)currentDrawingItem;
    u32 i;
    int leader;
    u32 flag;
    u32 n;
    u32 changed = 0;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else {
        switch (scene->state) {
        case MINIGAME_HUD_STATE_SETUP:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudCcsScoreboardRecords);
            i = 0;
            do {
                overrideUIPartTexture(scene, 9 + i, 1, LANG_US_JP(0x65, 0x63), i);
                UI_RECORD_AT(scene, REC_CCS_CHARACTER, i)->frame = UI_FRAME(inMemRoster[0][i].stats.CharID);
            } while (++i < MINIGAME_PLAYER_COUNT);
            i = 0;
            do {
                UI_RECORD_AT(scene, 0x25, i)->flags &= ~UI_FLAG_VISIBLE;
            } while (++i < MINIGAME_PLAYER_COUNT);
            scene->state = MINIGAME_HUD_STATE_UPDATE;
            break;
        case MINIGAME_HUD_STATE_UPDATE:
            leader = minigame_getLeadingPlayer();
            flag = minigame_displayedPointsAllTied();
            i = 0;
            do {
                if (g_Minigame.ccs_biteHudPending[i] != 0) {
                    g_Minigame.ccs_biteHudPending[i] = 0;
                    UI_RECORD_AT(scene, 1, i)->frame = 0;
                    UI_RECORD_AT(scene, 1, i)->playMode = UI_PLAY_FORWARD;
                }
                if (g_Minigame.ccsDisplayedPoints[i] > g_Minigame.miniGameCurrentPoints[i]) {
                    g_Minigame.ccsDisplayedPoints[i] = g_Minigame.miniGameCurrentPoints[i];
                }
                if (g_Minigame.ccsDisplayedPoints[i] - g_Minigame.minigamePoints_current_Latest[i][0] > 0) {
                    g_Minigame.minigamePoints_current_Latest[i][0]++;
                    scoreboard->scoreRising[i] = 1;
                    changed = 1;
                } else if (g_Minigame.ccsDisplayedPoints[i] - g_Minigame.minigamePoints_current_Latest[i][0] < 0) {
                    g_Minigame.minigamePoints_current_Latest[i][0]--;
                    changed = 1;
                } else if (scoreboard->scoreRising[i] != 0) {
                    scoreboard->scoreRising[i] = 0;
                    UI_RECORD_AT(scene, 0x19, i)->frame = 0;
                    UI_RECORD_AT(scene, 0x19, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT(scene, REC_CCS_SCORE, i * 2)->frame = 0;
                    UI_RECORD_AT(scene, REC_CCS_SCORE + 1, i * 2)->frame = 0;
                }
                n = g_Minigame.minigamePoints_current_Latest[i][0];
                if (n > 99) {
                    n = 99;
                }
                overrideUIPartTexture(scene, i * 2 + REC_CCS_SCORE, 1, LANG_US_JP(0x66, 0x64), n % 100 / 10);
                overrideUIPartTexture(scene, i * 2 + REC_CCS_SCORE + 1, 1, LANG_US_JP(0x66, 0x64), n % 10);
                if (flag == 0 && g_Minigame.minigamePoints_current_Latest[i][0] == g_Minigame.minigamePoints_current_Latest[leader][0]) {
                    UI_RECORD_AT(scene, 0x25, i)->flags |= UI_FLAG_VISIBLE;
                } else {
                    UI_RECORD_AT(scene, 0x25, i)->flags &= ~UI_FLAG_VISIBLE;
                }
            } while (++i < MINIGAME_PLAYER_COUNT);
            break;
        }
        if (changed != 0) {
            sndFXStartEx(MENU_SFX_SCORE_UPDATE, MENU_FX_VOLUME(9), SOUND_PAN_CENTER, 0);
        }
    }
}

// The scene of minigameHudCcsTargetMarkers. The state is MINIGAME_HUD_POPUP_STATE.
typedef struct MinigameCcsTargetMarkersScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} MinigameCcsTargetMarkersScene;

// .text:0x0011EC28 size:0x404 mapped:0x8075DCBC
void minigameHudCcsTargetMarkers(void) {
    MinigameCcsTargetMarkersScene* scene = (MinigameCcsTargetMarkersScene*)currentDrawingItem;
    u32 i;
    u32 j;
    s16 x;
    s16 y;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_POPUP_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, minigameHudCcsTargetMarkersRecords);
        scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        break;
    case MINIGAME_HUD_POPUP_STATE_WAIT:
        i = 0;
        do {
            UI_RECORD(scene, i)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, i)->frame = 0;
            i++;
        } while (i < 8);
        if (g_Minigame.ccs_targetHudPending != 0) {
            g_Minigame.ccs_targetHudPending = 0;
            if (g_Minigame.ccs.targetCount != 0) {
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (g_Minigame.ccs.targetInd[i] == 1) {
                        UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_FORWARD;
                        worldToScreen(g_Runners[i].position.x, g_Runners[i].position.y, g_Runners[i].position.z, &x, &y);
                        if (x < 0x50) {
                            x = 0x50;
                        } else if (x > 0x230) {
                            x = 0x230;
                        }
                        UI_RECORD_AT(scene, 4, i)->pos.x = x;
                        UI_RECORD_AT(scene, 4, i)->pos.y = y;
                    }
                }
            } else {
                i = 0;
                do {
                    UI_RECORD(scene, i)->playMode = UI_PLAY_FORWARD;
                    worldToScreen(g_Runners[i].position.x, g_Runners[i].position.y, g_Runners[i].position.z, &x, &y);
                    if (x < 0x50) {
                        x = 0x50;
                    } else if (x > 0x230) {
                        x = 0x230;
                    }
                    UI_RECORD(scene, i)->pos.x = x;
                    UI_RECORD(scene, i)->pos.y = y;
                    i++;
                } while (i < MINIGAME_PLAYER_COUNT);
            }
            scene->state = MINIGAME_HUD_POPUP_STATE_SHOWN;
        }
        break;
    case MINIGAME_HUD_POPUP_STATE_SHOWN:
        j = 0;
        do {
            if (UI_RECORD(scene, j)->playMode != UI_PLAY_STOP && !hudRecordFinished(UI_RECORD(scene, j))) {
                break;
            }
            j++;
        } while (j < 8);
        if (j >= 8) {
            scene->state = MINIGAME_HUD_POPUP_STATE_WAIT;
        }
        break;
    }
}

// The scene of minigameHudStarDashScoreboard. The state is MINIGAME_HUD_STATE.
typedef struct MinigameStarDashScoreboardScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x24 - 0x1E];
    /*0x24*/ u8 scoreRising[0x1C];  // by player slot: 1 while the score counts up
} MinigameStarDashScoreboardScene;

void minigameHudStarDashScoreboard(void) {
    u32 tied;
    u32 i;
    s32 leader;
    MinigameStarDashScoreboardScene* scene = (MinigameStarDashScoreboardScene*)currentDrawingItem;
    s32 diff;
    u32 points;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, starDashScoreboardRecords);
        i = 0;
        do {
            overrideUIPartTexture(scene, 9 + i, 1, LANG_US_JP(0x65, 0x63), i);
            UI_RECORD_AT(scene, REC_STAR_DASH_CHARACTER, i)->frame = UI_FRAME(inMemRoster[0][i].stats.CharID);
        } while (++i < MINIGAME_PLAYER_COUNT);
        i = 0;
        do {
            UI_RECORD_AT(scene, 0x29, i)->flags &= ~UI_FLAG_VISIBLE;
        } while (++i < MINIGAME_PLAYER_COUNT);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        leader = minigame_getLeadingPlayer();
        tied = minigame_displayedPointsAllTied();
        i = 0;
        do {
            if (g_Minigame.hudPulseInd[i] != 0) {
                g_Minigame.hudPulseInd[i] = 0;
                UI_RECORD_AT(scene, 1, i)->frame = 0;
                UI_RECORD_AT(scene, 1, i)->playMode = UI_PLAY_FORWARD;
            }
            diff = g_Minigame.miniGameCurrentPoints[i] - g_Minigame.minigamePoints_current_Latest[i][0];
            if (diff > 0) {
                g_Minigame.minigamePoints_current_Latest[i][0]++;
                scene->scoreRising[i] = TRUE;
            } else if (diff < 0) {
                g_Minigame.minigamePoints_current_Latest[i][0]--;
            } else if (scene->scoreRising[i] != 0) {
                scene->scoreRising[i] = FALSE;
                UI_RECORD_AT(scene, 0x19, i)->frame = 0;
                UI_RECORD_AT(scene, 0x19, i)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, REC_STAR_DASH_SCORE, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_STAR_DASH_SCORE + 1, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_STAR_DASH_SCORE + 2, i * 3)->frame = 0;
            }
            points = g_Minigame.minigamePoints_current_Latest[i][0];
            if (points > 999) {
                points = 999;
            }
            overrideUIPartTexture(scene, REC_STAR_DASH_SCORE + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 1000 / 100);
            overrideUIPartTexture(scene, REC_STAR_DASH_SCORE + 1 + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 100 / 10);
            overrideUIPartTexture(scene, REC_STAR_DASH_SCORE + 2 + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 10);
            if (!tied && g_Minigame.minigamePoints_current_Latest[i][0] == g_Minigame.minigamePoints_current_Latest[leader][0]) {
                UI_RECORD_AT(scene, 0x29, i)->flags |= UI_FLAG_VISIBLE;
            } else {
                UI_RECORD_AT(scene, 0x29, i)->flags &= ~UI_FLAG_VISIBLE;
            }
        } while (++i < MINIGAME_PLAYER_COUNT);
        break;
    }
}

// The scene of minigameHudPiranhaPanicScoreboard. The state is MINIGAME_HUD_STATE.
typedef struct MinigamePiranhaPanicScoreboardScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x24 - 0x1E];
    /*0x24*/ u8 scoreRising[0x1C];  // by player slot: 1 while the score counts up
} MinigamePiranhaPanicScoreboardScene;

void minigameHudPiranhaPanicScoreboard(void) {
    u32 tied;
    u32 i;
    s32 leader;
    MinigamePiranhaPanicScoreboardScene* scene = (MinigamePiranhaPanicScoreboardScene*)currentDrawingItem;
    u32 moved = FALSE;
    s32 diff;
    u32 points;

    if (minigameHudShouldRemove()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_HUD_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, piranhaPanicScoreboardRecords);
        i = 0;
        do {
            overrideUIPartTexture(scene, 9 + i, 1, LANG_US_JP(0x65, 0x63), i);
            UI_RECORD_AT(scene, REC_PIRANHA_CHARACTER, i)->frame = UI_FRAME(inMemRoster[0][i].stats.CharID);
        } while (++i < MINIGAME_PLAYER_COUNT);
        i = 0;
        do {
            UI_RECORD_AT(scene, 0x21, i)->flags &= ~UI_FLAG_VISIBLE;
        } while (++i < MINIGAME_PLAYER_COUNT);
        scene->state = MINIGAME_HUD_STATE_UPDATE;
        break;
    case MINIGAME_HUD_STATE_UPDATE:
        leader = minigame_getLeadingPlayer();
        tied = minigame_displayedPointsAllTied();
        i = 0;
        do {
            if (g_Minigame.hudPulseInd[i] != 0) {
                g_Minigame.hudPulseInd[i] = 0;
                UI_RECORD_AT(scene, 1, i)->frame = 0;
                UI_RECORD_AT(scene, 1, i)->playMode = UI_PLAY_FORWARD;
            }
            diff = g_Minigame.miniGameCurrentPoints[i] - g_Minigame.minigamePoints_current_Latest[i][0];
            if (diff > 0) {
                g_Minigame.minigamePoints_current_Latest[i][0]++;
                moved = TRUE;
                scene->scoreRising[i] = TRUE;
            } else if (diff < 0) {
                moved = TRUE;
                g_Minigame.minigamePoints_current_Latest[i][0]--;
            } else if (scene->scoreRising[i] != 0) {
                scene->scoreRising[i] = FALSE;
                UI_RECORD_AT(scene, REC_PIRANHA_SCORE, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_PIRANHA_SCORE + 1, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_PIRANHA_SCORE + 2, i * 3)->frame = 0;
            }
            points = g_Minigame.minigamePoints_current_Latest[i][0];
            if (points > 999) {
                points = 999;
            }
            overrideUIPartTexture(scene, REC_PIRANHA_SCORE + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 1000 / 100);
            overrideUIPartTexture(scene, REC_PIRANHA_SCORE + 1 + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 100 / 10);
            overrideUIPartTexture(scene, REC_PIRANHA_SCORE + 2 + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 10);
            if (!tied && g_Minigame.minigamePoints_current_Latest[i][0] == g_Minigame.minigamePoints_current_Latest[leader][0]) {
                UI_RECORD_AT(scene, 0x21, i)->flags |= UI_FLAG_VISIBLE;
            } else {
                UI_RECORD_AT(scene, 0x21, i)->flags &= ~UI_FLAG_VISIBLE;
            }
        } while (++i < MINIGAME_PLAYER_COUNT);
        break;
    }
    if (moved) {
        sndFXStartEx(SOUND_ID(DEMO_VALUE(0x1C1, 0x1C0)), MENU_FX_VOLUME(DEMO_VALUE(10, 9)), SOUND_PAN_CENTER, 0);
    }
}

void minigameHud_startPointsTally(void) {
    if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_1 && g_GameLogic.framesInGameStatus_copy == 0) {
        ((ToyFieldPointsTallyScene*)insertSceneTask(minigame_pointsTally, 2))->isGrandPrix = 1;
    }
}

// The scene of minigameHudGrandPrixRoulette. task and scene are the same node. The state is MINIGAME_GRAND_PRIX_ROULETTE_STATE.
typedef struct MinigameGrandPrixRouletteScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 targetPasses;   // how many times the wheel has passed the winning round
    /*0x1A*/ u16 rouletteDone;   // 1 once the roulette has finished
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 wheelIndex;     // the round under the pointer, 0 to 5
    /*0x20*/ u8 _20[0x4];
    /*0x24*/ u32 sndHandle;      // the spin sound, or SND_ID_ERROR
} MinigameGrandPrixRouletteScene;

void minigameHudGrandPrixRoulette(void) {
    MinigameGrandPrixRouletteScene* task = (MinigameGrandPrixRouletteScene*)currentDrawingItem;
    MinigameGrandPrixRouletteScene* scene = (MinigameGrandPrixRouletteScene*)currentDrawingItem;
    u32 i;
    u32 next;

    if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_4) {
        if (task->state != MINIGAME_GRAND_PRIX_ROULETTE_STATE_SETUP) {
            if (task->sndHandle != SND_ID_ERROR) {
                sndFXKeyOff(task->sndHandle);
                sndFXCtrl(task->sndHandle, 7, 0);
                task->sndHandle = SND_ID_ERROR;
            }
        }
        g_Minigame.resultsScene = NULL;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (task->state) {
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)task, minigameHudGrandPrixRouletteRecords);
        if (g_Minigame.grandPrixRound >= 1) {
            scene->wheelIndex = g_Minigame.grandPrixOrder[g_Minigame.grandPrixRound - 1] - 1;
        }
        task->sndHandle = SND_ID_ERROR;
        scene->state = MINIGAME_GRAND_PRIX_ROULETTE_STATE_WAIT_WINDUP;
        break;
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_WAIT_WINDUP:
        if (UI_FRAME_NUMBER(UI_RECORD(task, 3)->frame) == 0x37) {
            UI_RECORD(task, 3)->playMode = UI_PLAY_STOP;
            task->state = MINIGAME_GRAND_PRIX_ROULETTE_STATE_SPIN_START;
        }
        break;
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_SPIN_START:
#if VERSION < VERSION_JP // only the demos have record 22
        UI_RECORD(task, 22)->playMode = UI_PLAY_FORWARD;
#endif
        UI_RECORD(task, 3)->playMode = UI_PLAY_FORWARD;
        i = 0;
        do {
            UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_FORWARD;
        } while (++i < GRAND_PRIX_ROUND_COUNT);
        task->sndHandle = callSfx(minigameSoundIDs[0x23]); // SFX_MINI_GRAND_PRIX_ROULETTE_SPIN
        scene->state = MINIGAME_GRAND_PRIX_ROULETTE_STATE_SPIN;
        break;
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_SPIN:
        if (hudRecordFinished(UI_RECORD(task, 3)) != FALSE) {
            UI_RECORD(task, 3)->frame = UI_FRAME(0x37);
            i = 0;
            do {
                UI_RECORD_AT(scene, 4, i)->frame = 0;
            } while (++i < GRAND_PRIX_ROUND_COUNT);
            scene->wheelIndex--;
            if ((s16)scene->wheelIndex < 0) {
                scene->wheelIndex = GRAND_PRIX_ROUND_COUNT - 1;
            }
            if (scene->wheelIndex == g_Minigame.grandPrixOrder[g_Minigame.grandPrixRound - 1] - 1) {
                scene->targetPasses++;
                if (scene->targetPasses >= 2) {
                    UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
                    i = 0;
                    do {
                        UI_RECORD_AT(scene, 4, i)->playMode = UI_PLAY_STOP;
                    } while (++i < GRAND_PRIX_ROUND_COUNT);
                    scene->state = MINIGAME_GRAND_PRIX_ROULETTE_STATE_LAND;
                }
            }
        }
        break;
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_LAND:
        sndFXKeyOff(task->sndHandle);
        sndFXCtrl(task->sndHandle, 7, 0);
        task->sndHandle = SND_ID_ERROR;
        callSfx(minigameSoundIDs[0x24]); // SFX_MINI_GRAND_PRIX_ROULETTE_STOP
#if VERSION < VERSION_JP // only the demos have record 22
        UI_RECORD(scene, 22)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 22)->frame = 0;
#endif
        UI_RECORD(scene, 10)->playMode = UI_PLAY_FORWARD;
        scene->state = MINIGAME_GRAND_PRIX_ROULETTE_STATE_LAND_WAIT;
        break;
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_LAND_WAIT:
        if (hudRecordFinished(UI_RECORD(task, 10))) {
            task->state = MINIGAME_GRAND_PRIX_ROULETTE_STATE_DONE;
        }
        break;
    case MINIGAME_GRAND_PRIX_ROULETTE_STATE_DONE:
        task->rouletteDone = 1;
        break;
    }
    i = 0;
    do {
        next = (scene->wheelIndex + i) % GRAND_PRIX_ROUND_COUNT + 1;

        UI_RECORD_AT(scene, 10, i)->firstChild = UI_RECORD(scene, next + 15);
        UI_RECORD(scene, next + 15)->parent = UI_RECORD_AT(scene, 10, i);
        if (UI_RECORD_AT(scene, 10, i)->playMode == UI_PLAY_STOP) {
            UI_RECORD_AT(scene, 10, i)->frame = UI_FRAME(minigame_grandPrixHasPlayed(next) == 0);
        }
    } while (++i < GRAND_PRIX_ROUND_COUNT);
}

void minigameHudStartGrandPrixRoulette(void) {
    if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_0) {
        g_Minigame.resultsScene = (MinigameResultsScene*)insertSceneTask(minigameHudGrandPrixRoulette, 2);
    }
}

u16 mm_Crc16(u8* data, u32 len) {
    u32 crc = 0;
    u32 byte;
    u32 i;
    s32 j;

    for (i = 0; i < len; i++) {
        byte = data[i];
        for (j = 0; j < 8; j++) {
            if ((crc ^ byte) & 1) {
                crc >>= 1;
                crc ^= 0x8408;
            } else {
                crc >>= 1;
            }
            byte >>= 1;
        }
    }
    return crc;
}

void mm_EncodeResultCode(u8* out, u8* raw, u8 seed, u8 key) {
    MinigameResultEntry rec;
    u32 count;
    BOOL grandPrix;
    u32 score;
    s16 charID;
    u32 bits;
    u32 reserved;
    u32 crc;
    u32 i;

    minigameBuildResultEntry(&rec);
    if (g_Minigame.grandPrixInd != 0) {
        score = rec.score;
        grandPrix = TRUE;
        count = RandomInt_Sim(1000);
    } else {
        score = rec.score;
        grandPrix = FALSE;
        count = rec.count;
    }
    if (score > 9999) {
        score = 9999;
    }
    if (count > 999) {
        count = 999;
    }
    charID = rec.charID;
    bits = seed;
    reserved = 0;
    raw[0] = grandPrix;
    raw[1] = score;
    raw[2] = score >> 8;
    raw[3] = count;
    raw[4] = count >> 8;
    raw[5] = charID;
    raw[6] = reserved;
    raw[7] = seed;
    crc = mm_Crc16(raw, 8);

    out[0] = key;
    out[1] = crc & 3;
    i = 2;
    do {
        out[i] = (crc >> i) & 1;
    } while (++i < 16);
    out[1] |= (bits & 1) << 2;
    i = 1;
    do {
        out[i * 2 + 1] |= ((bits >> i) & 1) << 1;
    } while (++i < 8);
    i = 0;
    do {
        out[i * 2 + 2] |= ((score >> (i * 2)) & 3) << 1;
    } while (++i < 7);
    out[1] |= grandPrix << 3;
    i = 0;
    do {
        out[i * 2 + 2] |= ((reserved >> i) & 1) << 3;
    } while (++i < 5);
    i = 0;
    do {
        out[i * 2 + 3] |= ((count >> (i * 2)) & 3) << 2;
    } while (++i < 5);
    out[12] |= (charID & 1) << 3;
    out[13] |= ((charID >> 1) & 3) << 2;
    out[14] |= ((charID >> 3) & 1) << 3;
    out[15] |= ((charID >> 4) & 3) << 2;
    i = 1;
    do {
        out[i] = resultCodeEncodeTable[out[0] % 9][out[i]];
    } while (++i < 16);
}

// The scene of mm_DrawResultCode. The state is MINIGAME_RESULT_CODE_STATE.
typedef struct MinigameResultCodeScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 revealStep;  // the game status step at which the code is revealed
    /*0x20*/ u16 codeSeed;
    /*0x22*/ u16 codeKey;
} MinigameResultCodeScene;

void mm_DrawResultCode(void) {
    MinigameResultCodeScene* scene = (MinigameResultCodeScene*)currentDrawingItem;
    u8 raw[8];
    u8 code[16];
    u32 i;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_Minigame.grandPrixInd != 0) {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_4) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
        if (g_GameLogic.gameStatus != GAME_STATUS_0x24) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
    } else {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_3) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
        if (g_GameLogic.gameStatus != GAME_STATUS_MVP_END_GAME) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
    }
    if (g_Minigame.humanPlayerCount != 1) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
    case MINIGAME_RESULT_CODE_STATE_SETUP:
        addGraphicsElementToScene((DrawingSceneStruct*)scene, resultCodeRecords);
        if (g_Minigame.grandPrixInd != 0) {
            UI_RECORD(scene, REC_RESULT_CODE_BANNER)->elementIndex = US_JP_DEMOS(0xBF, 0xBD, 0xBE, 0xBC);
            scene->revealStep = 3;
        } else {
            UI_RECORD(scene, REC_RESULT_CODE_BANNER)->elementIndex = US_JP_DEMOS(0xBE, 0xBC, 0xBD, 0xBB);
            scene->revealStep = 7;
        }
        scene->codeSeed = RandomInt_Sim(0x100);
        scene->codeKey = RandomInt_Sim(0x1A);
        scene->state = MINIGAME_RESULT_CODE_STATE_SHOW_CODE;
        // fallthrough
    case MINIGAME_RESULT_CODE_STATE_SHOW_CODE:
        mm_EncodeResultCode(code, raw, scene->codeSeed, scene->codeKey);
        for (i = 0; i < 16; i++) {
            overrideUIPartTexture(scene, REC_RESULT_CODE_CHAR + i, 1, US_JP_DEMOS(0xBD, 0xBB, 0xBC, 0xBA), code[i]);
            overrideUIPartTexture(scene, REC_RESULT_CODE_CHAR + i, 2, US_JP_DEMOS(0xBD, 0xBB, 0xBC, 0xBA), code[i]);
        }
        scene->state = MINIGAME_RESULT_CODE_STATE_WAIT_REVEAL;
        break;
    case MINIGAME_RESULT_CODE_STATE_WAIT_REVEAL:
        if (g_GameLogic.gameStatusStep == scene->revealStep) {
            UI_RECORD(scene, REC_RESULT_CODE_BANNER)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, REC_RESULT_CODE_BANNER)->frame = 0;
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 1)->frame = 0;
            i = 0;
            do {
                UI_RECORD_AT(scene, REC_RESULT_CODE_CHAR, i)->frame = 0;
                i++;
            } while (i < 16);
            scene->state = MINIGAME_RESULT_CODE_STATE_REVEALED;
        }
        break;
    case MINIGAME_RESULT_CODE_STATE_REVEALED:
        if (g_GameLogic.gameStatusStep != scene->revealStep) {
            UI_RECORD(scene, REC_RESULT_CODE_BANNER)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, REC_RESULT_CODE_BANNER)->frame = UI_FRAME(20);
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            scene->state = MINIGAME_RESULT_CODE_STATE_WAIT_REVEAL;
        }
        break;
    }
}
