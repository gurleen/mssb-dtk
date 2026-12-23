#define REP_HEADER_DATA_FN getRepHeaderData_toyFieldHud
#include "game/minigame/toy_field_hud.h"
#include "game/hud/match_hud_state.h"
#include "game/stadium/stadium_framework.h"
#include "header_rep_data.h"
#include "game/math/vec_math.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/model/model.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/camera/camera.h"
#include "game/minigame/minigame_hud.h"
#include "game/hud/hud_gauges.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/toyfield_score_update.h"
#include "game/match_setup/match_scene.h"
#include "game/sound/m_sound.h"
#include "musyx/musyx.h"
#include "main/text/text.h"
#include "main/sound/sound_setup.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/frontend/character_select.h"
#include "game/match_setup/pause_menu.h"
#include "main/ui/scene_transition.h"
#include "main/frontend/menu_header.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/toy_field.h"
#include "main/sound/sound_ids.h"
#include "main/frontend/menu_numbers.h"
#include "main/frontend/stat_rating.h"


// Scene states for toyFieldHud_coinsX2Update.
typedef enum _TOY_FIELD_COINS_X2_STATE {
    TOY_FIELD_COINS_X2_STATE_SETUP,
    TOY_FIELD_COINS_X2_STATE_PLAYING,
} TOY_FIELD_COINS_X2_STATE;

// Scene states for toyFieldHud_stealFromAll.
typedef enum _TOY_FIELD_STEAL_FROM_ALL_STATE {
    TOY_FIELD_STEAL_FROM_ALL_STATE_SETUP,
    TOY_FIELD_STEAL_FROM_ALL_STATE_PLAYER_ARROWS,
    TOY_FIELD_STEAL_FROM_ALL_STATE_VICTIM_WAIT,
    TOY_FIELD_STEAL_FROM_ALL_STATE_DONE,
} TOY_FIELD_STEAL_FROM_ALL_STATE;

// Scene states for toyFieldHud_swapPoints.
typedef enum _TOY_FIELD_SWAP_POINTS_STATE {
    TOY_FIELD_SWAP_POINTS_STATE_SETUP,
    TOY_FIELD_SWAP_POINTS_STATE_APPLY,
    TOY_FIELD_SWAP_POINTS_STATE_DONE,
} TOY_FIELD_SWAP_POINTS_STATE;

// Scene states for toyFieldHud_stealFromOne.
typedef enum _TOY_FIELD_STEAL_FROM_ONE_STATE {
    TOY_FIELD_STEAL_FROM_ONE_STATE_SETUP,
    TOY_FIELD_STEAL_FROM_ONE_STATE_PLAYING,
    TOY_FIELD_STEAL_FROM_ONE_STATE_DONE,
} TOY_FIELD_STEAL_FROM_ONE_STATE;

// Scene states for toyFieldHud_slotMachine. Nothing leaves OTHER_EVENT.
typedef enum _TOY_FIELD_SLOT_MACHINE_STATE {
    TOY_FIELD_SLOT_MACHINE_STATE_SETUP,
    TOY_FIELD_SLOT_MACHINE_STATE_SPIN_WAIT,
    TOY_FIELD_SLOT_MACHINE_STATE_REELS_SPIN,
    TOY_FIELD_SLOT_MACHINE_STATE_REELS_STOPPED,
    TOY_FIELD_SLOT_MACHINE_STATE_EVENT_WAIT,
    TOY_FIELD_SLOT_MACHINE_STATE_RETRACT,
    TOY_FIELD_SLOT_MACHINE_STATE_RETRACT_WAIT,
    TOY_FIELD_SLOT_MACHINE_STATE_FINISHED,
    TOY_FIELD_SLOT_MACHINE_STATE_OTHER_EVENT,
} TOY_FIELD_SLOT_MACHINE_STATE;

// Panel sub-states for minigameHud_atBatScores (panelState).
typedef enum _TOY_FIELD_AT_BAT_PANEL_STATE {
    TOY_FIELD_AT_BAT_PANEL_STATE_SEEK,
    TOY_FIELD_AT_BAT_PANEL_STATE_ADVANCE,
    TOY_FIELD_AT_BAT_PANEL_STATE_SETTLED,
} TOY_FIELD_AT_BAT_PANEL_STATE;

// Scene states for toyField_updateScoreHud and minigameHud_atBatScores (scene->state).
typedef enum _TOY_FIELD_SCORE_HUD_STATE {
    TOY_FIELD_SCORE_HUD_STATE_SETUP,
    TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN,
    TOY_FIELD_SCORE_HUD_STATE_COUNT_UP,
} TOY_FIELD_SCORE_HUD_STATE;

// Scene states for minigameHud_finalScores.
typedef enum _TOY_FIELD_FINAL_SCORES_STATE {
    TOY_FIELD_FINAL_SCORES_STATE_SETUP,
    TOY_FIELD_FINAL_SCORES_STATE_SHOWN,
} TOY_FIELD_FINAL_SCORES_STATE;

// Scene states for minigame_pointsTally. HIGHLIGHT_DONE is set when the player's own highlight has run;
// no case handles it, so the tally stays in that state.
typedef enum _TOY_FIELD_POINTS_TALLY_STATE {
    TOY_FIELD_POINTS_TALLY_STATE_SETUP = 0,
    TOY_FIELD_POINTS_TALLY_STATE_ROWS = 1,
    TOY_FIELD_POINTS_TALLY_STATE_WAIT = 2,
    TOY_FIELD_POINTS_TALLY_STATE_HIGHLIGHT = 3,
    TOY_FIELD_POINTS_TALLY_STATE_HIGHLIGHT_DONE = 4,
    TOY_FIELD_POINTS_TALLY_STATE_PENDING_WAIT = 5,
    TOY_FIELD_POINTS_TALLY_STATE_TALLY = 6,
    TOY_FIELD_POINTS_TALLY_STATE_PASS_DONE = 7,
} TOY_FIELD_POINTS_TALLY_STATE;

// Per-screen scene structs. Each one keeps the handles of MinigameHudScene and names its own state.

// The ball result banner, the turn counter and the all-panels bonus. They only use the handles.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
} ToyFieldBannerScene;

// toyFieldHud_coinsX2Init and toyFieldHud_coinsX2Update. state is TOY_FIELD_COINS_X2_STATE.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} ToyFieldCoinsX2Scene;

// toyFieldHud_runsScoredBannerInit and toyFieldHud_runsScoredBannerUpdate.
// framesShown counts up on every update.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 framesShown;
} ToyFieldRunsScoredScene;

// toyFieldHud_stealFromAll. state is TOY_FIELD_STEAL_FROM_ALL_STATE.
// arrowFrames counts frames while the player arrows run.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 arrowFrames;
} ToyFieldStealFromAllScene;

// toyFieldHud_swapPoints. state is TOY_FIELD_SWAP_POINTS_STATE.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} ToyFieldSwapPointsScene;

// toyFieldHud_stealFromOne. state is TOY_FIELD_STEAL_FROM_ONE_STATE.
// fromLeader is set by the slot machine: 1 for a steal from the leader, 0 for a steal from one player.
// soundFrame is the banner frame that plays the hazard sound; endFrame is the frame that ends the event.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 fromLeader;
    /*0x1A*/ u8 _1A[0x2];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 soundFrame;
    /*0x20*/ u16 endFrame;
} ToyFieldStealFromOneScene;

// toyFieldHud_slotMachine. state is TOY_FIELD_SLOT_MACHINE_STATE. sndHandle is the reel sound.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x6];
    /*0x24*/ u32 sndHandle;
} ToyFieldSlotMachineScene;

// minigameHud_atBatScores. state is TOY_FIELD_SCORE_HUD_STATE and panelState is
// TOY_FIELD_AT_BAT_PANEL_STATE. orderRotation is the turn number that offsets playOrder.
// countingUp has one flag per slot; it is read as bytes from the node at 0x24.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u16 orderRotation;
    /*0x20*/ u16 panelState;
    /*0x22*/ u8 _22[0x2];
    /*0x24*/ u8 countingUp[0x1C];
} ToyFieldAtBatScoresScene;

// toyField_updateScoreHud. state is TOY_FIELD_SCORE_HUD_STATE. playForward is set once HUD event 5
// fires; after that the panel plays forward instead of seeking to frame 10.
// countingUp has one flag per player while that player's score counts up.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
    /*0x1E*/ u8 _1E[0x4];
    /*0x22*/ u16 playForward;
    /*0x24*/ u8 countingUp[0x1C];
} ToyFieldScoreHudScene;

// toyFieldHud_pointsChange. fromPanelHit is 1 for points from a panel hit, 0 for points at the
// start of an at-bat. state is MINIGAME_HUD_STATE.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 fromPanelHit;
    /*0x1A*/ u8 _1A[0x2];
    /*0x1C*/ u16 state;
} ToyFieldPointsChangeScene;

// minigameHud_finalScores. state is TOY_FIELD_FINAL_SCORES_STATE.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state;
} ToyFieldFinalScoresScene;

// toyFieldHud_offScreenCharactersInit and toyFieldHud_offScreenCharactersUpdate.
// _18 is cleared in Init and never read.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 _18;
} ToyFieldOffScreenScene;

#define SET_MENU(id)               \
    menuNumber.screen = (id);          \
    menuNumber.prevLabel = menuNumber.label; \
    menuNumber.label = menuHeaderScreens[(id)].label

// clang-format off
// The rows of stealFromAllRecords
enum {
    REC_STEAL_ALL_BANNER = 0,
    REC_STEAL_ALL_ARROW = 1,  // one per player other than the actor
};

static UIRecordDescriptor stealFromAllRecords[6] = {
    UI_DESC(0xA, UI_DESC_PLAYING, 9, UI_NO_PARENT, 14, 0),
    UI_DESC(0xB, UI_DESC_STOPPED, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0xC, UI_DESC_STOPPED, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0xD, UI_DESC_STOPPED, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0xE, UI_DESC_STOPPED, 7, UI_NO_PARENT, 14, 0),
    { UI_DESC_END },
};

// The rows of swapPointsRecords
enum {
    REC_SWAP_PLAYER = 2,  // four rows, one per player; the actor and the victim are shown
};

static UIRecordDescriptor swapPointsRecords[7] = {
    UI_DESC(0x1, UI_DESC_PLAYING, 9, UI_NO_PARENT, 14, 0),
    UI_DESC(LANG_US_JP(0x67, 0x65), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x2, UI_DESC_PLAYING, 7, 1, 14, 3),
    UI_DESC(0x2, UI_DESC_PLAYING, 7, 1, 14, 2),
    UI_DESC(0x2, UI_DESC_PLAYING, 7, 1, 14, 1),
    UI_DESC(0x2, UI_DESC_PLAYING, 7, 1, 14, 0),
    { UI_DESC_END },
};

// The rows of stealFromOneRecords
enum {
    REC_STEAL_ONE_BANNER = 0,
};

static UIRecordDescriptor stealFromOneRecords[3] = {
    UI_DESC(0x11, UI_DESC_PLAYING, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 7, 0, 14, 0),
    { UI_DESC_END },
};

static u16 stealFromOneElements[4] = { 0x11, 0x12, 0x13, 0x14 };

static u16 stealFromOneSoundFrames[4] = { 0x87, 0x87, 0x87, 0x87 };

static u16 stealFromOneEndFrames[4] = { 0xBE, 0xBE, 0xBE, 0xBE };

// The rows of slotMachineRecords
enum {
    REC_SLOT_REEL = 1,  // three rows, one per reel
};

static UIRecordDescriptor slotMachineRecords[16] = {
    UI_DESC(0x1B, UI_DESC_PLAYING, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0x1E, UI_DESC_STOPPED, 7, 0, 14, 2),
    UI_DESC(0x1E, UI_DESC_STOPPED, 7, 0, 14, 1),
    UI_DESC(0x1E, UI_DESC_STOPPED, 7, 0, 14, 0),
    UI_DESC(0x1C, UI_DESC_PLAYING, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0x1A, UI_DESC_STOPPED, 7, 1, 14, 0),
    UI_DESC(0x1A, UI_DESC_STOPPED, 7, 2, 14, 0),
    UI_DESC(0x1A, UI_DESC_STOPPED, 7, 3, 14, 0),
    UI_DESC(0x1A, UI_DESC_STOPPED, 7, 1, 14, 1),
    UI_DESC(0x1A, UI_DESC_STOPPED, 7, 2, 14, 1),
    UI_DESC(0x1A, UI_DESC_STOPPED, 7, 3, 14, 1),
    UI_DESC(0x1D, UI_DESC_PLAYING, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0x17, UI_DESC_PLAYING, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0x19, UI_DESC_STOPPED, 7, UI_NO_PARENT, 14, 0),
    UI_DESC(0x18, UI_DESC_STOPPED, 7, 13, 14, 0),
    { UI_DESC_END },
};

static u16 slotSymbolIcons[8] = { 0x0, 0x1, 0x2, 0x3, 0x4, 0x6, 0x7, 0x5 };

// The rows of atBatScoreRecords. Each player has a run of rows at each of these.
enum {
    REC_AT_BAT_CHARACTER = 0xD,  // one per player: the character's portrait
    REC_AT_BAT_SCORE = 0x19,     // four digit rows per player
};

static UIRecordDescriptor atBatScoreRecords[46] = {
    UI_DESC(LANG_US_JP(0x71, 0x6F), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x4B, 0x49), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x4B, 0x49), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x4B, 0x49), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x4B, 0x49), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 1, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 3, 3, 1),
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, 7, 4, 3, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 9, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 10, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 11, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 12, 1, 0),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 1, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 3, 3, 2),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 4, 3, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 1, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 3, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 4, 3, 3),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 1, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 1, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 1, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 1, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 2, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 2, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 2, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 2, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 7),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 7, 0, 3, 0),
    { UI_DESC_END },
};

static u16 atBatScorePanelElements[8] = { LANG_US_JP(0x6C, 0x6A), LANG_US_JP(0x6B, 0x69), LANG_US_JP(0x6E, 0x6C), LANG_US_JP(0x6D, 0x6B), LANG_US_JP(0x70, 0x6E), LANG_US_JP(0x6F, 0x6D), LANG_US_JP(0x72, 0x70), LANG_US_JP(0x71, 0x6F) };

// The rows of toyFieldScoreHudRecords. Each player has a run of rows at each of these.
enum {
    REC_TOY_SCORE_CHARACTER = 0x11,  // one per player: the character's portrait
    REC_TOY_SCORE = 0x1D,            // three digit rows per player
};

static UIRecordDescriptor toyFieldScoreHudRecords[46] = {
    UI_DESC(LANG_US_JP(0x67, 0x65), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 3),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 2),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x63, 0x61), UI_DESC_STOPPED, 7, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x55, 0x53), UI_DESC_STOPPED, 7, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x55, 0x53), UI_DESC_STOPPED, 7, 2, 3, 0),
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

static u16 scorePanelElements[4] = { LANG_US_JP(0x67, 0x65), LANG_US_JP(0x68, 0x66), LANG_US_JP(0x69, 0x67), LANG_US_JP(0x6A, 0x68) };

// The rows of pointsChangeRecords
enum {
    REC_POINTS_CHANGE_BANNER = 0,
    REC_POINTS_CHANGE_PLAYER = 1,  // four rows, one per player
    REC_POINTS_CHANGE_DIGITS = 5,  // four digit rows per player
};

static UIRecordDescriptor pointsChangeRecords[22] = {
    UI_DESC(LANG_US_JP(0x67, 0x65), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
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

// The rows of finalScoreRecords. Each player has a run of rows at each of these.
enum {
    REC_FINAL_SCORE_PANEL = 3,       // one per player: the panel's frame
    REC_FINAL_SCORE_CHARACTER = 7,   // one per player: the character's portrait
    REC_FINAL_SCORE_RANK = 0x13,     // one per player: the rank
    REC_FINAL_SCORE = 0x1B,          // four digit rows per player
};

static UIRecordDescriptor finalScoreRecords[44] = {
    UI_DESC(0x21, UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x25, UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x2A, UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x29, UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(0x29, UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(0x29, UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(0x29, UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 3, 3, 1),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 4, 3, 1),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 5, 3, 1),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 6, 3, 1),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 3, 3, 2),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 4, 3, 2),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 5, 3, 2),
    UI_DESC(LANG_US_JP(0x53, 0x51), UI_DESC_STOPPED, 7, 6, 3, 2),
    UI_DESC(LANG_US_JP(0x17E, 0x180), UI_DESC_PLAYING, 7, 3, 3, 3),
    UI_DESC(LANG_US_JP(0x17F, 0x181), UI_DESC_PLAYING, 7, 4, 3, 3),
    UI_DESC(LANG_US_JP(0x180, 0x182), UI_DESC_PLAYING, 7, 5, 3, 3),
    UI_DESC(LANG_US_JP(0x181, 0x183), UI_DESC_PLAYING, 7, 6, 3, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 3, 3, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 4, 3, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 5, 3, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, 7, 6, 3, 4),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 3, 3, 8),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 4, 3, 8),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 5, 3, 8),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_PLAYING, 7, 6, 3, 8),
    { UI_DESC_END },
};

static u16 minigameNameElements[8] = { 0x21, 0x1B, 0x1C, 0x1D, 0x1F, 0x1E, 0x20, 0x0 };

static u16 difficultyElements[4] = { 0x25, 0x26, 0x27, 0x28 };

static u16 challengeDifficultyElements[4] = { 0x22, 0x23, 0x24, 0x0 };

static u16 participantCountElements[4] = { 0x2A, 0x2B, 0x2C, 0x2D };

static u16 finalScorePanelFrames[4] = { 0x6, 0x0, 0x1, 0x2 };

static u16 lbl_3_data_1AFA0[4] = { 0x4, 0x3, 0x5, 0x0 };

static u16 rankElements[4] = { LANG_US_JP(0x17E, 0x180), LANG_US_JP(0x17F, 0x181), LANG_US_JP(0x180, 0x182), LANG_US_JP(0x181, 0x183) };

// The rows of pointsTallyRecords. Each player has a run of rows at each of these.
enum {
    REC_TALLY_CHARACTER = 0xF,  // two rows per player: the character's portrait
    REC_TALLY_RANK_TEXT = 0x17, // one per player: the rank's text
    REC_TALLY_RANK = 0x1C,      // one per player: the rank's icon
    REC_TALLY_SCORE = 0x24,     // three digit rows per player
    REC_TALLY_COUNT = 0x3C,     // three digit rows per player
};

static UIRecordDescriptor pointsTallyRecords[65] = {
    UI_DESC(LANG_US_JP(0x16F, 0x171), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x16E, 0x170), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x183, 0x185), UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x182, 0x184), UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(LANG_US_JP(0x182, 0x184), UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(LANG_US_JP(0x182, 0x184), UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x182, 0x184), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x17C, 0x17E), UI_DESC_STOPPED, 7, 3, 3, 0),
    UI_DESC(LANG_US_JP(0x17C, 0x17E), UI_DESC_STOPPED, 7, 4, 3, 0),
    UI_DESC(LANG_US_JP(0x17C, 0x17E), UI_DESC_STOPPED, 7, 5, 3, 0),
    UI_DESC(LANG_US_JP(0x17C, 0x17E), UI_DESC_STOPPED, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x17D, 0x17F), UI_DESC_PLAYING, 7, 3, 3, 1),
    UI_DESC(LANG_US_JP(0x17D, 0x17F), UI_DESC_PLAYING, 7, 4, 3, 1),
    UI_DESC(LANG_US_JP(0x17D, 0x17F), UI_DESC_PLAYING, 7, 5, 3, 1),
    UI_DESC(LANG_US_JP(0x17D, 0x17F), UI_DESC_PLAYING, 7, 6, 3, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 11, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 11, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 12, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 12, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 13, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 13, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 14, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 14, 1, 1),
    UI_DESC(LANG_US_JP(0x177, 0x179), UI_DESC_PLAYING, 7, 3, 3, 2),
    UI_DESC(LANG_US_JP(0x178, 0x17A), UI_DESC_PLAYING, 7, 4, 3, 2),
    UI_DESC(LANG_US_JP(0x179, 0x17B), UI_DESC_PLAYING, 7, 5, 3, 2),
    UI_DESC(LANG_US_JP(0x175, 0x177), UI_DESC_PLAYING, 7, 6, 3, 2),
    UI_DESC(LANG_US_JP(0x176, 0x178), UI_DESC_PLAYING, 7, 3, 3, 3),
    UI_DESC(LANG_US_JP(0x17E, 0x180), UI_DESC_PLAYING, 7, 3, 3, 4),
    UI_DESC(LANG_US_JP(0x17F, 0x181), UI_DESC_PLAYING, 7, 4, 3, 4),
    UI_DESC(LANG_US_JP(0x180, 0x182), UI_DESC_PLAYING, 7, 5, 3, 4),
    UI_DESC(LANG_US_JP(0x181, 0x183), UI_DESC_PLAYING, 7, 6, 3, 4),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 3, 3, 5),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 4, 3, 5),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 5, 3, 5),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, 7, 6, 3, 5),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 3, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 3, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 3, 3, 8),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 4, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 4, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 4, 3, 8),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 5, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 5, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 5, 3, 8),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 6, 3, 6),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 6, 3, 7),
    UI_DESC(LANG_US_JP(0x64, 0x62), UI_DESC_STOPPED, 7, 6, 3, 8),
    UI_DESC(LANG_US_JP(0x17A, 0x17C), UI_DESC_PLAYING, 7, 3, 3, 9),
    UI_DESC(LANG_US_JP(0x17A, 0x17C), UI_DESC_PLAYING, 7, 4, 3, 9),
    UI_DESC(LANG_US_JP(0x17A, 0x17C), UI_DESC_PLAYING, 7, 5, 3, 9),
    UI_DESC(LANG_US_JP(0x17A, 0x17C), UI_DESC_PLAYING, 7, 6, 3, 9),
    UI_DESC(LANG_US_JP(0x17B, 0x17D), UI_DESC_PLAYING, 7, 3, 3, 10),
    UI_DESC(LANG_US_JP(0x17B, 0x17D), UI_DESC_PLAYING, 7, 4, 3, 10),
    UI_DESC(LANG_US_JP(0x17B, 0x17D), UI_DESC_PLAYING, 7, 5, 3, 10),
    UI_DESC(LANG_US_JP(0x17B, 0x17D), UI_DESC_PLAYING, 7, 6, 3, 10),
    UI_DESC(LANG_US_JP(0x172, 0x174), UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(LANG_US_JP(0x172, 0x174), UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(LANG_US_JP(0x172, 0x174), UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x172, 0x174), UI_DESC_STOPPED, 7, 2, 3, 0),
    UI_DESC(LANG_US_JP(0x173, 0x175), UI_DESC_STOPPED, 7, 2, 3, 3),
    UI_DESC(LANG_US_JP(0x173, 0x175), UI_DESC_STOPPED, 7, 2, 3, 2),
    UI_DESC(LANG_US_JP(0x173, 0x175), UI_DESC_STOPPED, 7, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x173, 0x175), UI_DESC_STOPPED, 7, 2, 3, 0),
    { UI_DESC_END },
};

static u16 pointsTallyRankElements[4] = { LANG_US_JP(0x177, 0x179), LANG_US_JP(0x178, 0x17A), LANG_US_JP(0x179, 0x17B), LANG_US_JP(0x175, 0x177) };
// clang-format on

static inline BOOL toyFieldRecordDone(UIRecord* rec) {
    return rec->animResult == 2 ? TRUE : FALSE;
}

static inline SND_VOICEID toyFieldPlayHazardSound(int idOffset, int fxOffset) {
    int stadium = g_d_GameSettings.StadiumID;
    SND_VOICEID voice = sndFXStartEx(stadiumHazardSoundIDBases[stadium] + idOffset,
                                     g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                                         ? toyFieldHazardSoundMix[fxOffset]
                                         : stadiumHazardSoundMix[stadium * HAZARD_SOUND_MIX_PER_STADIUM + fxOffset],
                                     SOUND_PAN_CENTER, 0);
    sndFXCtrl(voice, 0x5B,
              g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                  ? toyFieldHazardSoundMix[fxOffset + 1]
                  : stadiumHazardSoundMix[stadium * HAZARD_SOUND_MIX_PER_STADIUM + fxOffset + 1]);
    return voice;
}

// .text:0x000EDD10 size:0x29C
void toyfield_drawHud(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_SELECT ||
        (u8)(g_GameLogic.gameStatus - GAME_STATUS_TOY_STADIUM_LOAD) <= 3 ||
        g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_READY) {
        toyFieldHud_updateMenus();
        return;
    }
    g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] = 0;
    manageEventStates();
    toyfield_hud_turns_diamondMap();
    toyField_hud_scores_BallsStrikesOuts();
    hud_ScoreUpdate_ToyFieldOffScreenPlayers();
    if (g_Minigame.framesSincePanelHit == 1) {
        insertSceneTask(toyFieldHud_ballResultBannerInit, 2);
    }
    if (g_Minigame.panelHitInd != 0 && g_MatchHudState[MATCH_HUD_TOY_FIELD_SCORE_SHOWN] == 0 && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
        ((ToyFieldPointsChangeScene*)insertSceneTask(toyFieldHud_pointsChange, 2))->fromPanelHit = 1;
        insertSceneTask(toyField_updateScoreHud, 2);
    }
    if (g_Minigame.toyField_allPanelsBonusState != 0 && g_Minigame.toyField_allPanelsBonusFrames == 1) {
        insertSceneTask(toyFieldHud_allPanelsBonusInit, 2);
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME ||
        g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
        minigameHudEndGameGraphics();
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE) {
        if (g_Minigame.startMovieHudInd == 0) {
            insertSceneTask(minigameHudStartMovie, 2);
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
        if (pauseControl.state == TOY_FIELD_PAUSE_STATE_OPENING) {
            insertSceneTask(pauseOptionList_init, 2);
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_0 && g_GameLogic.framesInGameStatus_copy == 0) {
            ((ToyFieldPointsTallyScene*)insertSceneTask(minigame_pointsTally, 2))->isGrandPrix = 0;
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_0x24) {
        if (g_GameLogic.gameStatusStep == TRANSITION_CALCULATION_TYPE_5 && g_GameLogic.framesInGameStatus_copy == 0) {
            insertSceneTask(minigameHudHighScoreTable, 2);
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_END_OF_GAME) {
    } else if (g_GameLogic.gameStatus == GAME_STATUS_HOW_TO_PLAY_SCREEN) {
        if (pauseControl.state == PAUSE_HELP_STATE_START_APPEAR) {
            insertSceneTask(minigameHudPauseHelpBannerInit, 2);
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        if (pauseControl.state == TOY_FIELD_PAUSE_STATE_HELP_PAGES && pauseControl.minigameHelpState == MINIGAME_PAUSE_HELP_STAGE_SPAWN) {
            insertSceneTask(minigameHudHelpInit, 2);
        }
    }
}

// .text:0x000EDA3C size:0x2D4
void toyFieldHud_updateMenus(void) {
    if (g_GameLogic.gameStatus >= GAME_STATUS_MINIGAME_SELECT && g_GameLogic.gameStatus <= GAME_STATUS_0x20 &&
        g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] == 0 && g_GameLogic.framesOfExitingToMenu == 0) {
        insertSceneTask(minigameHudBannerInit, 2);
        insertSceneTask(initMenuHeaderScene, 2);
        SET_MENU(MENU_HEADER_TOY_FIELD_CHARACTER_SELECT);
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT) {
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_FADE_IN && g_GameLogic.framesInGameStatus_copy == 0) {
            if (g_MatchHudState[MATCH_HUD_BYTE(0xDC)] == 0) {
                insertSceneTask(charGrid_init, 2);
                g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 1;
            }
            if (g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] != 1) {
                insertSceneTask(minigameHudCharSelectInit, 2);
            }
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_PICK) {
            if (g_MatchHudState[MATCH_HUD_BYTE(0xDC)] == 0 && g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DIFFICULTY && g_Minigame.charSelectState != MINIGAME_CHAR_SELECT_STATE_DONE_RANDOM) {
                insertSceneTask(charGrid_init, 2);
                g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 1;
            }
            if (g_Minigame.charSelectState == MINIGAME_CHAR_SELECT_STATE_OPPONENT_COUNT && g_GameLogic.framesInGameStatus_copy == 1) {
                insertSceneTask(minigameHudExtraOpponentInit, 2);
            }
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_START) {
            charGrid_close(1);
            g_MatchHudState[MATCH_HUD_BYTE(0xDC)] = 0;
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_EXIT_PROMPT && g_GameLogic.framesInGameStatus_copy == 1) {
            messageBox_open(0, 1, 1, TEXT_BANK_MENUS, TEXT_MENUS_QUIT_PROMPT);
            insertSceneTask(messageBox_init, 2);
        }
        if (g_GameLogic.gameStatusStep == TOY_FIELD_CHAR_SELECT_STEP_EXIT_TO_MENU) {
            charGrid_close(1);
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_READY) {
        if (g_GameLogic.gameStatusStep == MINIGAME_READY_STEP_LOAD_SOUND && g_GameLogic.framesInGameStatus_copy == 1) {
            insertSceneTask(minigameHudHelpInit, 2);

            SET_MENU(MENU_HEADER_TOY_FIELD_RULES);
            if (g_d_GameSettings.exhibitionMatchInd == 0 && g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] == 0) {
                insertSceneTask(minigameHudBannerInit, 2);
            }
        }
    }
}

// .text:0x000ED818 size:0x224
void toyField_hud_scores_BallsStrikesOuts(void) {
    if (g_GameLogic.hudElementLoadingInd != 0 && g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] == 0) {
        g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 1;
        g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] = 0;
        g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0xFF;
        insertSceneTask(init_BallStrikeOutHud, 2);
        ((ToyFieldPointsChangeScene*)insertSceneTask(toyFieldHud_pointsChange, 2))->fromPanelHit = 0;
        insertSceneTask(minigameHud_atBatScores, 2);
    }
    if (g_Ball.totalFramesAtPlay == 0xF && g_Minigame.toyfield_waitFor_CoinsX2_AnimationToEnd == 0 &&
        g_Minigame.toyField_pointMultiplier > 1 && g_Pitcher.nPitchesThisAB == 0) {
        insertSceneTask(toyFieldHud_coinsX2Init, 2);
    }
    if (g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] != 0 && g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] < 0xFF) {
        if (g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] < 0xF0) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] += 0x10;
        } else {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] = 0xFF;
        }
    }
    if (g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] != 0 && g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] < 0xFF) {
        if (g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] <= 0x10) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
            g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
        } else {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] -= 0x10;
        }
    } else if (g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] != 0) {
        if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
            g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
        } else if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT && g_GameLogic.gameStatus != GAME_STATUS_DEFAULT &&
                   g_GameLogic.gameStatus != GAME_STATUS_PAUSED &&
                   g_GameLogic.gameStatus != GAME_STATUS_HOW_TO_PLAY_SCREEN) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0xF0;
        }
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED && pauseControl.state == TOY_FIELD_PAUSE_STATE_OPENING) {
        insertSceneTask(pauseOptionList_init, 2);
        if (g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] == 0) {
            insertSceneTask(pauseSubPanel_init, 2);
        }
    }
}

// .text:0x000ED784 size:0x94
void toyFieldHud_ballResultBannerInit(void) {
    DrawingSceneStruct* scene = currentDrawingItem;
    int element;

    if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_SLOT_MACHINE) {
        scene->func = toyFieldHud_slotMachine;
    } else {
        element = toyFieldBallResultBannerElements[g_Minigame.toyField_turnResult];
        if (element < 0) {
            removeCurrentDrawingItem();
        } else {
            toyFieldBallResultBannerRecords[0].elementIndex = element;
            addGraphicsElementToScene(scene, toyFieldBallResultBannerRecords);
            currentDrawingItem->func = toyFieldHud_ballResultBannerUpdate;
        }
    }
}

// .text:0x000ED6E0 size:0xA4
void toyFieldHud_ballResultBannerUpdate(void) {
    ToyFieldBannerScene* scene = (ToyFieldBannerScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || UI_RECORD(scene, 0)->animResult == 2 ||
        g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
        if (g_Minigame.toyField_runsScored != 0) {
            insertSceneTask(toyFieldHud_runsScoredBannerInit, 2);
        }
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x000ED574 size:0x16C
void toyFieldHud_turnCounterInit(void) {
    ToyFieldBannerScene* scene = (ToyFieldBannerScene*)currentDrawingItem;
    int turn;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, toyFieldMiniMapRecords);
    overrideUIPartTexture(scene, 1, 6, LANG_US_JP(0x4A, 0x48), g_Minigame.toyField_selectedTurns % 10);
    overrideUIPartTexture(scene, 1, 5, LANG_US_JP(0x4A, 0x48), g_Minigame.toyField_selectedTurns / 10);
    turn = g_Minigame.toyField_turnNumber;
    if (turn > g_Minigame.toyField_selectedTurns) {
        turn = g_Minigame.toyField_selectedTurns;
    }
    overrideUIPartTexture(scene, 1, 2, LANG_US_JP(0x4A, 0x48), turn % 10);
    if (turn >= 10) {
        overrideUIPartTexture(scene, 1, 1, LANG_US_JP(0x4A, 0x48), turn / 10);
    } else {
        overrideUIPartTexture(scene, 1, 1, LANG_US_JP(0x4A, 0x48), 10);
    }
    currentDrawingItem->func = toyFieldHud_turnCounterUpdate;
}

// .text:0x000ED4FC size:0x78
void toyFieldHud_turnCounterUpdate(void) {
    DrawingSceneStruct* scene = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.hudHiddenBetweenPlays != 0 ||
        g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION || g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME ||
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
        removeGraphicsElementFromScene(scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x000ED490 size:0x6C
void toyFieldHud_coinsX2Init(void) {
    ToyFieldCoinsX2Scene* scene = (ToyFieldCoinsX2Scene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, toyFieldCoinsX2Records);
    g_Minigame.toyfield_waitFor_CoinsX2_AnimationToEnd = 1;
    scene->state = TOY_FIELD_COINS_X2_STATE_SETUP;
    currentDrawingItem->func = toyFieldHud_coinsX2Update;
}

// .text:0x000ED2F4 size:0x19C
void toyFieldHud_coinsX2Update(void) {
    ToyFieldCoinsX2Scene* scene = (ToyFieldCoinsX2Scene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0) {
        if (g_HudEventQueue.currentEvent == HUD_BANNER_NONE) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            if (scene->state == TOY_FIELD_COINS_X2_STATE_SETUP) {
#if VERSION >= VERSION_JP // the demos play the sound with music off too
                if (audioFileDescriptors.enableMusic == TRUE)
#endif
                {
                    toyFieldPlayHazardSound(TOY_FIELD_SOUND_COINS_X2, TOY_FIELD_SOUND_COINS_X2 * 2);
                }
                scene->state = TOY_FIELD_COINS_X2_STATE_PLAYING;
            }
        } else {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
        }
        if (UI_RECORD(scene, 0)->animResult != 2) {
            return;
        }
    }
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_Minigame.toyfield_waitFor_CoinsX2_AnimationToEnd = 0;
}

// .text:0x000ED2A8 size:0x4C
void toyFieldHud_allPanelsBonusInit(void) {
    addGraphicsElementToScene(currentDrawingItem, toyFieldTurnEndBannerRecords);
    currentDrawingItem->func = toyFieldHud_allPanelsBonusUpdate;
}

// .text:0x000ED244 size:0x64
void toyFieldHud_allPanelsBonusUpdate(void) {
    ToyFieldBannerScene* scene = (ToyFieldBannerScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || UI_RECORD(scene, 0)->animResult == 2) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x000ED0F4 size:0x150
void toyFieldHud_runsScoredBannerInit(void) {
    ToyFieldRunsScoredScene* scene = (ToyFieldRunsScoredScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, toyFieldRunsScoredBannerRecords);
    UI_RECORD(scene, 1)->elementIndex = toyFieldRunsScoredBannerElements[g_Minigame.toyField_runsScored - 1];
    toyFieldPlayHazardSound(TOY_FIELD_SOUND_RUNS_SCORED, TOY_FIELD_SOUND_RUNS_SCORED * 2);
    scene->framesShown = 0;
    g_Minigame.toyField_runsAwardState = TOY_FIELD_RUNS_AWARD_START;
    currentDrawingItem->func = toyFieldHud_runsScoredBannerUpdate;
}

// .text:0x000ED058 size:0x9C
void toyFieldHud_runsScoredBannerUpdate(void) {
    ToyFieldRunsScoredScene* scene = (ToyFieldRunsScoredScene*)currentDrawingItem;

    scene->framesShown++;
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 ||
        (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) ||
        UI_RECORD(scene, 0)->animResult == 2) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        g_Minigame.toyField_runsAwardState = TOY_FIELD_RUNS_AWARD_BANNER_DONE;
    }
}

// .text:0x000ECD48 size:0x310
void toyFieldHud_stealFromAll(void) {
    ToyFieldStealFromAllScene* scene = (ToyFieldStealFromAllScene*)currentDrawingItem;
    u8* flags = g_Minigame.hudPulseInd;
    u32 i;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else {
        switch (scene->state) {
            case TOY_FIELD_STEAL_FROM_ALL_STATE_SETUP:
                addGraphicsElementToScene((DrawingSceneStruct*)scene, stealFromAllRecords);
                toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_ALL_START, TOY_FIELD_SOUND_STEAL_ALL_START * 2);
                scene->state = TOY_FIELD_STEAL_FROM_ALL_STATE_PLAYER_ARROWS;
                scene->arrowFrames = 0;
                break;
            case TOY_FIELD_STEAL_FROM_ALL_STATE_PLAYER_ARROWS:
                if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_STEAL_ALL_BANNER)->frame) == 0xA0) {
                    i = 0;
                    do {
                        UI_RECORD_AT(scene, REC_STEAL_ALL_ARROW, (s8)g_Minigame.toyField_eventPlayers[i + 1])->playMode = UI_PLAY_FORWARD;
                        i++;
                    } while (i < g_Minigame.miniGameNumberOfParticipants - 1);
                    scene->state = TOY_FIELD_STEAL_FROM_ALL_STATE_VICTIM_WAIT;
                }
                scene->arrowFrames++;
                if (scene->arrowFrames == 0x3C) {
                    toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_ALL_ARROWS, TOY_FIELD_SOUND_STEAL_ALL_ARROWS * 2);
                }
                break;
            case TOY_FIELD_STEAL_FROM_ALL_STATE_VICTIM_WAIT:
                if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, REC_STEAL_ALL_ARROW, (s8)g_Minigame.toyField_eventVictim)->frame) >= 6) {
                    i = 0;
                    do {
                        flags[(s8)g_Minigame.toyField_eventPlayers[i + 1]] = 2;
                        i++;
                    } while (i < g_Minigame.miniGameNumberOfParticipants - 1);
                    g_Minigame.toyField_slotStage = TOY_FIELD_SLOT_APPLY_EVENT;
                    scene->state = TOY_FIELD_STEAL_FROM_ALL_STATE_DONE;
                }
                break;
            case TOY_FIELD_STEAL_FROM_ALL_STATE_DONE:
                break;
        }
    }
}

// .text:0x000ECBB0 size:0x198
void toyFieldHud_swapPoints(void) {
    ToyFieldSwapPointsScene* scene = (ToyFieldSwapPointsScene*)currentDrawingItem;
    u8* flags = g_Minigame.hudPulseInd;
    u32 i;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else {
        switch (scene->state) {
            case TOY_FIELD_SWAP_POINTS_STATE_SETUP:
                addGraphicsElementToScene((DrawingSceneStruct*)scene, swapPointsRecords);
                UI_RECORD(scene, 1)->frame = UI_FRAME(10);
                i = 0;
                do {
                    UI_RECORD_AT(scene, REC_SWAP_PLAYER, i)->flags &= ~UI_FLAG_VISIBLE;
                    i++;
                } while (i < MINIGAME_PLAYER_COUNT);
                UI_RECORD_AT(scene, REC_SWAP_PLAYER, g_Minigame.toyField_eventActor)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, REC_SWAP_PLAYER, g_Minigame.toyField_eventVictim)->flags |= UI_FLAG_VISIBLE;
                flags[g_Minigame.toyField_eventActor] = 1;
                flags[g_Minigame.toyField_eventVictim] = 1;
                scene->state = TOY_FIELD_SWAP_POINTS_STATE_APPLY;
                break;
            case TOY_FIELD_SWAP_POINTS_STATE_APPLY:
                g_Minigame.toyField_slotStage = TOY_FIELD_SLOT_APPLY_EVENT;
                scene->state = TOY_FIELD_SWAP_POINTS_STATE_DONE;
                break;
            case TOY_FIELD_SWAP_POINTS_STATE_DONE:
                break;
        }
    }
}

// .text:0x000EC804 size:0x3AC
void toyFieldHud_stealFromOne(void) {
    ToyFieldStealFromOneScene* scene = (ToyFieldStealFromOneScene*)currentDrawingItem;
    u8* flags = g_Minigame.hudPulseInd;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else {
        switch (scene->state) {
            case TOY_FIELD_STEAL_FROM_ONE_STATE_SETUP:
                addGraphicsElementToScene((DrawingSceneStruct*)scene, stealFromOneRecords);
                UI_RECORD(scene, REC_STEAL_ONE_BANNER)->elementIndex = stealFromOneElements[(s8)g_Minigame.toyField_eventVictim];
                UI_RECORD(scene, 1)->elementIndex = (scene->fromLeader != 0) + 0xF;
                scene->soundFrame = stealFromOneSoundFrames[(s8)g_Minigame.toyField_eventVictim];
                scene->endFrame = stealFromOneEndFrames[(s8)g_Minigame.toyField_eventVictim];
                toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_ONE_START, TOY_FIELD_SOUND_STEAL_ONE_START * 2);
                scene->state = TOY_FIELD_STEAL_FROM_ONE_STATE_PLAYING;
                break;
            case TOY_FIELD_STEAL_FROM_ONE_STATE_PLAYING:
                if (scene->soundFrame == UI_FRAME_NUMBER(UI_RECORD(scene, REC_STEAL_ONE_BANNER)->frame)) {
                    if (scene->fromLeader != 0) {
                        toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_LEADER_HIT, TOY_FIELD_SOUND_STEAL_LEADER_HIT * 2);
                    } else {
                        toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_ONE_HIT, TOY_FIELD_SOUND_STEAL_ONE_HIT * 2);
                    }
                }
                if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_STEAL_ONE_BANNER)->frame) >= scene->endFrame) {
                    flags[(s8)g_Minigame.toyField_eventVictim] = 2;
                    g_Minigame.toyField_slotStage = TOY_FIELD_SLOT_APPLY_EVENT;
                    scene->state = TOY_FIELD_STEAL_FROM_ONE_STATE_DONE;
                }
                break;
            case TOY_FIELD_STEAL_FROM_ONE_STATE_DONE:
                break;
        }
    }
}

// .text:0x000EC014 size:0x7F0
void toyFieldHud_slotMachine(void) {
    ToyFieldSlotMachineScene* scene = (ToyFieldSlotMachineScene*)currentDrawingItem;
    u32* sound = &((ToyFieldSlotMachineScene*)currentDrawingItem)->sndHandle;
    u32 i;
    u32 count;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus == GAME_STATUS_TRANSITION || scene->state == TOY_FIELD_SLOT_MACHINE_STATE_FINISHED) {
        if (scene->state != TOY_FIELD_SLOT_MACHINE_STATE_SETUP && *sound != SND_ID_ERROR) {
            sndFXKeyOff(*sound);
            sndFXCtrl(*sound, 7, 0);
            *sound = SND_ID_ERROR;
        }
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_Minigame.toyField_allPanelsBonusState != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
        case TOY_FIELD_SLOT_MACHINE_STATE_SETUP:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, slotMachineRecords);
            i = 0;
            do {
                g_Minigame.toyField_reelHudStage[i] = TOY_FIELD_REEL_HUD_STAGE_SPINNING;
                i++;
            } while (i < 3);
            *sound = SND_ID_ERROR;
            scene->state = TOY_FIELD_SLOT_MACHINE_STATE_SPIN_WAIT;
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_SPIN_WAIT:
            if (toyFieldRecordDone(UI_RECORD(scene, 0)) && UI_RECORD(scene, 12)->animResult == 2) {
                i = 0;
                do {
                    UI_RECORD_AT(scene, REC_SLOT_REEL, i)->playMode = UI_PLAY_FORWARD;
                    i++;
                } while (i < 3);
                UI_RECORD(scene, 13)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, 14)->playMode = UI_PLAY_FORWARD;
                *sound = toyFieldPlayHazardSound(TOY_FIELD_SOUND_SLOT_REELS_SPIN, TOY_FIELD_SOUND_SLOT_REELS_SPIN * 2);
                scene->state = TOY_FIELD_SLOT_MACHINE_STATE_REELS_SPIN;
            }
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_REELS_SPIN:
            i = 0;
            do {
                if (toyFieldRecordDone(UI_RECORD_AT(scene, REC_SLOT_REEL, i))) {
                    UI_RECORD_AT(scene, REC_SLOT_REEL, i)->frame = 0;
                    g_Minigame.toyField_reelPos[i]++;
                    if (g_Minigame.toyField_reelPos[i] >= TOY_FIELD_REEL_SYMBOL_COUNT) {
                        g_Minigame.toyField_reelPos[i] = 0;
                    }
                    switch (g_Minigame.toyField_reelHudStage[i]) {
                        case TOY_FIELD_REEL_HUD_STAGE_SPINNING:
                            if (g_Minigame.toyField_reelState[i] >= TOY_FIELD_REEL_SLOWING) {
                                UI_RECORD_AT(scene, REC_SLOT_REEL, i)->elementIndex = 0x1F;
                                g_Minigame.toyField_reelHudStage[i] = TOY_FIELD_REEL_HUD_STAGE_SLOWING;
                            }
                            break;
                        case TOY_FIELD_REEL_HUD_STAGE_SLOWING:
                            if (g_Minigame.toyField_reelState[i] >= TOY_FIELD_REEL_STOPPING &&
                                g_Minigame.toyField_reelTarget[i] == toyField_reelSymbols[i][(g_Minigame.toyField_reelPos[i] + 1) % TOY_FIELD_REEL_SYMBOL_COUNT]) {
                                UI_RECORD_AT(scene, REC_SLOT_REEL, i)->elementIndex = 0x20;
                                g_Minigame.toyField_reelHudStage[i] = TOY_FIELD_REEL_HUD_STAGE_STOPPING;
                            }
                            break;
                        case TOY_FIELD_REEL_HUD_STAGE_STOPPING:
                            if (g_Minigame.toyField_reelTarget[i] == toyField_reelSymbols[i][g_Minigame.toyField_reelPos[i]]) {
                                UI_RECORD_AT(scene, REC_SLOT_REEL, i)->playMode = UI_PLAY_STOP;
                                g_Minigame.toyField_reelState[i] = TOY_FIELD_REEL_STOPPED;
                                toyFieldPlayHazardSound(TOY_FIELD_SOUND_SLOT_REEL_STOP, TOY_FIELD_SOUND_SLOT_REEL_STOP * 2);
                                if (i == 2) {
                                    sndFXKeyOff(*sound);
                                    sndFXCtrl(*sound, 7, 0);
                                    *sound = SND_ID_ERROR;
                                }
                                g_Minigame.toyField_reelHudStage[i] = TOY_FIELD_REEL_HUD_STAGE_STOPPED;
                            }
                            break;
                        case TOY_FIELD_REEL_HUD_STAGE_STOPPED:
                            break;
                    }
                }
                i++;
            } while (i < 3);
            count = 0;
            i = 0;
            do {
                if (g_Minigame.toyField_reelHudStage[i] == TOY_FIELD_REEL_HUD_STAGE_STOPPED) {
                    count++;
                }
                i++;
            } while (i < 3);
            if (count >= 3) {
                scene->state = TOY_FIELD_SLOT_MACHINE_STATE_REELS_STOPPED;
            }
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_REELS_STOPPED:
            i = 0;
            do {
                UI_RECORD_AT(scene, 5, i)->playMode = UI_PLAY_FORWARD;
                i++;
            } while (i < 3);
            switch (g_Minigame.toyField_slotEvent) {
                case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ALL:
                case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ONE:
                case TOY_FIELD_SLOT_EVENT_STEAL_FROM_LEADER:
                case TOY_FIELD_SLOT_EVENT_SWAP_POINTS:
                    g_Minigame.toyField_slotStage = 1;
                    scene->state = TOY_FIELD_SLOT_MACHINE_STATE_EVENT_WAIT;
                    break;
                case TOY_FIELD_SLOT_EVENT_1:
                case TOY_FIELD_SLOT_EVENT_BASES_LOADED:
                case TOY_FIELD_SLOT_EVENT_ALL_HITS:
                case TOY_FIELD_SLOT_EVENT_LOSE_POINTS:
                case TOY_FIELD_SLOT_EVENT_OUT:
                    g_Minigame.toyField_slotStage = TOY_FIELD_SLOT_APPLY_EVENT;
                    scene->state = TOY_FIELD_SLOT_MACHINE_STATE_OTHER_EVENT;
                    break;
            }
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_EVENT_WAIT:
            if (UI_RECORD(scene, 5)->animResult == 2) {
                scene->state = TOY_FIELD_SLOT_MACHINE_STATE_RETRACT;
            }
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_RETRACT:
            UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 12)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 13)->playMode = UI_PLAY_BACKWARD;
            scene->state = TOY_FIELD_SLOT_MACHINE_STATE_RETRACT_WAIT;
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_RETRACT_WAIT:
            if (UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) == 0 && UI_FRAME_NUMBER(UI_RECORD(scene, 12)->frame) == 0 &&
                UI_FRAME_NUMBER(UI_RECORD(scene, 13)->frame) == 0) {
                switch (g_Minigame.toyField_slotEvent) {
                    case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ALL:
                        insertSceneTask(toyFieldHud_stealFromAll, 2);
                        break;
                    case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ONE:
                        ((ToyFieldStealFromOneScene*)insertSceneTask(toyFieldHud_stealFromOne, 2))->fromLeader = 0;
                        break;
                    case TOY_FIELD_SLOT_EVENT_STEAL_FROM_LEADER:
                        ((ToyFieldStealFromOneScene*)insertSceneTask(toyFieldHud_stealFromOne, 2))->fromLeader = 1;
                        break;
                    case TOY_FIELD_SLOT_EVENT_SWAP_POINTS:
                        insertSceneTask(toyFieldHud_swapPoints, 2);
                        break;
                }
                scene->state = TOY_FIELD_SLOT_MACHINE_STATE_FINISHED;
            }
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_FINISHED:
            break;
        case TOY_FIELD_SLOT_MACHINE_STATE_OTHER_EVENT:
            break;
    }
    i = 0;
    do {
        int frame = toyField_reelSymbols[i][g_Minigame.toyField_reelPos[i]];

        overrideUIPartTexture(scene, 5 + i, 1, 0x21, slotSymbolIcons[frame]);
        overrideUIPartTexture(scene, 5 + i, 2, 0x22, slotSymbolIcons[frame]);
        frame = toyField_reelSymbols[i][(g_Minigame.toyField_reelPos[i] + 1) % TOY_FIELD_REEL_SYMBOL_COUNT];
        overrideUIPartTexture(scene, 8 + i, 1, 0x21, slotSymbolIcons[frame]);
        overrideUIPartTexture(scene, 8 + i, 2, 0x22, slotSymbolIcons[frame]);
        i++;
    } while (i < 3);
}

// .text:0x000EBFD4 size:0x40
u32 minigameHud_shouldHideAtBatScores(void) {
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL ||
        g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000EB6E0 size:0x8F4
void minigameHud_atBatScores(void) {
    DrawingSceneStruct* node = currentDrawingItem;
    ToyFieldAtBatScoresScene* scene = (ToyFieldAtBatScoresScene*)node;
    u32 changed = FALSE;
    u32 i;
    int leader;
    u32 tied;

    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
        if (minigameHudShouldRemove()) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
    } else if (minigameHud_shouldHideAtBatScores()) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
        case TOY_FIELD_SCORE_HUD_STATE_SETUP:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, atBatScoreRecords);
            if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
                i = 0;
                do {
                    UI_RECORD_AT(scene, 1, i)->frame = 0;
                    i++;
                } while (i < MINIGAME_PLAYER_COUNT);
            } else {
                i = 0;
                do {
                    UI_RECORD_AT(scene, 1, i)->frame = UI_FRAME(1);
                    i++;
                } while (i < MINIGAME_PLAYER_COUNT);
            }
            i = 0;
            do {
                UI_RECORD_AT(scene, 0x29, i)->flags &= ~UI_FLAG_VISIBLE;
                i++;
            } while (i < MINIGAME_PLAYER_COUNT);
            scene->orderRotation = g_Minigame.turnNumberWithinRound;
            UI_RECORD(scene, 0)->elementIndex =
                atBatScorePanelElements[g_Batter.batterHand + (g_Minigame.miniGameNumberOfParticipants - 1) * 2];
            scene->panelState = TOY_FIELD_AT_BAT_PANEL_STATE_SEEK;
            if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE &&
                (g_Scores.Inning != 1 || g_Minigame.turnNumberWithinRound != 0)) {
                scene->orderRotation--;
                UI_RECORD(scene, 0)->frame = UI_FRAME(10);
                scene->panelState = TOY_FIELD_AT_BAT_PANEL_STATE_ADVANCE;
            }
            scene->state = TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN;
            break;
        case TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN:
            g_Minigame.toyField_pointsCountingInd = 0;
            i = 0;
            do {
                int slot = g_Minigame.playerSlots.playOrder[(scene->orderRotation + i) % g_Minigame.miniGameNumberOfParticipants];
                int diff = g_Minigame.miniGameCurrentPoints[slot] - g_Minigame.minigamePoints_current_Latest[slot][0];
                if (diff < 0) {
                    int step;
                    g_Minigame.toyField_pointsCountingInd = 1;
                    step = diff / 8;
                    if (step != 0) {
                        g_Minigame.minigamePoints_current_Latest[slot][0] += step;
                    } else {
                        g_Minigame.minigamePoints_current_Latest[slot][0] += diff / ABS(diff);
                    }
                    changed = TRUE;
                }
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            if (g_Minigame.toyField_pointsCountingInd == 0) {
                i = 0;
                do {
                    if (g_Minigame.miniGameCurrentPoints[i] != g_Minigame.minigamePoints_current_Latest[i][0]) {
                        g_Minigame.toyField_pointsCountingInd = 1;
                        scene->state = TOY_FIELD_SCORE_HUD_STATE_COUNT_UP;
                    }
                    i++;
                } while (i < g_Minigame.miniGameNumberOfParticipants);
            }
            break;
        case TOY_FIELD_SCORE_HUD_STATE_COUNT_UP:
            g_Minigame.toyField_pointsCountingInd = 0;
            i = 0;
            do {
                int slot = g_Minigame.playerSlots.playOrder[(scene->orderRotation + i) % g_Minigame.miniGameNumberOfParticipants];
                int diff = g_Minigame.miniGameCurrentPoints[slot] - g_Minigame.minigamePoints_current_Latest[slot][0];
                if (diff > 0) {
                    int step;
                    g_Minigame.toyField_pointsCountingInd = 1;
                    ((u8*)node)[0x24 + slot] = 1;
                    step = diff / 8;
                    if (step != 0) {
                        g_Minigame.minigamePoints_current_Latest[slot][0] += step;
                    } else {
                        g_Minigame.minigamePoints_current_Latest[slot][0] += diff / ABS(diff);
                    }
                    changed = TRUE;
                } else if (diff == 0) {
                    g_Minigame.minigamePoints_current_Latest[slot][0] = g_Minigame.miniGameCurrentPoints[slot];
                    if (((u8*)node)[0x24 + slot] != 0) {
                        ((u8*)node)[0x24 + slot] = 0;
                        UI_RECORD_AT(scene, 0x15, i)->frame = 0;
                        UI_RECORD_AT(scene, 0x15, i)->playMode = UI_PLAY_FORWARD;
                        UI_RECORD_AT(scene, REC_AT_BAT_SCORE, i * 4)->frame = 0;
                        UI_RECORD_AT(scene, REC_AT_BAT_SCORE + 1, i * 4)->frame = 0;
                        UI_RECORD_AT(scene, REC_AT_BAT_SCORE + 2, i * 4)->frame = 0;
                        UI_RECORD_AT(scene, REC_AT_BAT_SCORE + 3, i * 4)->frame = 0;
                    }
                }
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            if (g_Minigame.toyField_pointsCountingInd == 0) {
                i = 0;
                do {
                    if (g_Minigame.miniGameCurrentPoints[i] != g_Minigame.minigamePoints_current_Latest[i][0]) {
                        g_Minigame.toyField_pointsCountingInd = 1;
                    }
                    i++;
                } while (i < g_Minigame.miniGameNumberOfParticipants);
                scene->state = TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN;
            }
            break;
    }
    switch (scene->panelState) {
        case TOY_FIELD_AT_BAT_PANEL_STATE_SEEK:
            if (minigameHudSeekRecordFrame(scene, 0, 10)) {
                scene->panelState = TOY_FIELD_AT_BAT_PANEL_STATE_SETTLED;
            }
            break;
        case TOY_FIELD_AT_BAT_PANEL_STATE_ADVANCE:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
                if (toyFieldRecordDone(UI_RECORD(scene, 0))) {
                    UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
                    UI_RECORD(scene, 0)->frame = UI_FRAME(10);
                    scene->orderRotation++;
                    scene->panelState = TOY_FIELD_AT_BAT_PANEL_STATE_SETTLED;
                }
            }
            break;
        case TOY_FIELD_AT_BAT_PANEL_STATE_SETTLED:
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
                    minigameHudSeekRecordFrame(scene, 0, 10);
                } else {
                    minigameHudSeekRecordFrame(scene, 0, 0);
                }
            }
            break;
    }
    leader = minigame_getLeadingPlayer();
    tied = minigame_displayedPointsAllTied();
    i = 0;
    do {
        int slot =
            g_Minigame.playerSlots.playOrder[(scene->orderRotation + i) % g_Minigame.miniGameNumberOfParticipants];
        int character = g_Minigame.playerSlots.characterIndex[slot];
        u32 points;

        overrideUIPartTexture(scene, 5 + i, 1, LANG_US_JP(0x65, 0x63), character);
        UI_RECORD_AT(scene, REC_AT_BAT_CHARACTER, i)->frame = UI_FRAME(inMemRoster[0][character].stats.CharID);
        points = g_Minigame.minigamePoints_current_Latest[slot][0];
        if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, 1, i)->frame) == 0) {
            if (points > 9999) {
                points = 9999;
            }
        } else if (points > 999) {
            points = 999;
        }
        overrideUIPartTexture(scene, REC_AT_BAT_SCORE + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 10000 / 1000);
        overrideUIPartTexture(scene, REC_AT_BAT_SCORE + 1 + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 1000 / 100);
        overrideUIPartTexture(scene, REC_AT_BAT_SCORE + 2 + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 100 / 10);
        overrideUIPartTexture(scene, REC_AT_BAT_SCORE + 3 + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 10);
        if (tied == 0 && g_Minigame.minigamePoints_current_Latest[slot][0] ==
                             g_Minigame.minigamePoints_current_Latest[leader][0]) {
            UI_RECORD_AT(scene, 0x29, i)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT(scene, 0x29, i)->flags &= ~UI_FLAG_VISIBLE;
        }
        i++;
    } while (i < g_Minigame.miniGameNumberOfParticipants);
    if (changed && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_NONE) {
        sndFXStartEx(MENU_SFX_SCORE_UPDATE, MENU_FX_VOLUME(9), SOUND_PAN_CENTER, 0);
    }
}

// .text:0x000EB684 size:0x5C
u32 toyFieldHud_shouldHideScore(void) {
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_MatchHudState[MATCH_HUD_BYTE(0xB7)] != 0) {
        return TRUE;
    }
    if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT && g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL &&
        g_GameLogic.gameStatus != GAME_STATUS_PAUSED) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000EAEF4 size:0x790
void toyField_updateScoreHud(void) {
    ToyFieldScoreHudScene* scene = (ToyFieldScoreHudScene*)currentDrawingItem;
    u32 changed = FALSE;
    ToyFieldScoreHudScene* node = (ToyFieldScoreHudScene*)currentDrawingItem;
    u8* flags = g_Minigame.hudPulseInd;
    s32 leader;
    u32 tied;
    u32 points;
    s32 diff;
    s32 step;
    s32 character;
    u32 i;

    if (toyFieldHud_shouldHideScore()) {
        g_MatchHudState[MATCH_HUD_TOY_FIELD_SCORE_SHOWN] = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
        case TOY_FIELD_SCORE_HUD_STATE_SETUP:
            i = 0;
            do {
                flags[i] = 0;
            } while (++i < MINIGAME_PLAYER_COUNT);
            g_MatchHudState[MATCH_HUD_TOY_FIELD_SCORE_SHOWN] = 1;
            g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 0;
            addGraphicsElementToScene((DrawingSceneStruct*)scene, toyFieldScoreHudRecords);
            i = 0;
            do {
                character = g_Minigame.playerSlots.characterIndex[i];

                overrideUIPartTexture(scene, 9 + i, 1, LANG_US_JP(0x65, 0x63), character);
                UI_RECORD_AT(scene, REC_TOY_SCORE_CHARACTER, i)->frame = UI_FRAME(inMemRoster[0][character].stats.CharID);
            } while (++i < g_Minigame.miniGameNumberOfParticipants);
            i = 0;
            do {
                UI_RECORD_AT(scene, 0x29, i)->flags &= ~UI_FLAG_VISIBLE;
            } while (++i < MINIGAME_PLAYER_COUNT);
            scene->state = TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN;
            break;
        case TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN:
            g_Minigame.toyField_pointsCountingInd = 0;
            i = 0;
            do {
                diff = g_Minigame.miniGameCurrentPoints[i] - g_Minigame.minigamePoints_current_Latest[i][0];
                if (diff < 0) {
                    g_Minigame.toyField_pointsCountingInd = 1;
                    if (UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 10) {
                        step = diff / 8;
                        if (step != 0) {
                            g_Minigame.minigamePoints_current_Latest[i][0] += step;
                        } else {
                            g_Minigame.minigamePoints_current_Latest[i][0] += diff / __abs(diff);
                        }
                    }
                    changed = TRUE;
                }
            } while (++i < g_Minigame.miniGameNumberOfParticipants);
            if (g_Minigame.toyField_pointsCountingInd == 0) {
                i = 0;
                do {
                    if (g_Minigame.miniGameCurrentPoints[i] != g_Minigame.minigamePoints_current_Latest[i][0]) {
                        g_Minigame.toyField_pointsCountingInd = 1;
                        scene->state = TOY_FIELD_SCORE_HUD_STATE_COUNT_UP;
                    }
                } while (++i < g_Minigame.miniGameNumberOfParticipants);
            }
            break;
        case TOY_FIELD_SCORE_HUD_STATE_COUNT_UP:
            g_Minigame.toyField_pointsCountingInd = 0;
            i = 0;
            do {
                diff = g_Minigame.miniGameCurrentPoints[i] - g_Minigame.minigamePoints_current_Latest[i][0];
                if (diff > 0) {
                    g_Minigame.toyField_pointsCountingInd = 1;
                    node->countingUp[i] = 1;
                    if (UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 10) {
                        step = diff / 8;
                        if (step != 0) {
                            g_Minigame.minigamePoints_current_Latest[i][0] += step;
                        } else {
                            g_Minigame.minigamePoints_current_Latest[i][0] += diff / __abs(diff);
                        }
                    }
                    changed = TRUE;
                } else if (diff == 0 && node->countingUp[i] != 0) {
                    node->countingUp[i] = 0;
                    UI_RECORD_AT(scene, 0x19, i)->frame = 0;
                    UI_RECORD_AT(scene, 0x19, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT(scene, REC_TOY_SCORE, i * 3)->frame = 0;
                    UI_RECORD_AT(scene, REC_TOY_SCORE + 1, i * 3)->frame = 0;
                    UI_RECORD_AT(scene, REC_TOY_SCORE + 2, i * 3)->frame = 0;
                }
            } while (++i < g_Minigame.miniGameNumberOfParticipants);
            if (g_Minigame.toyField_pointsCountingInd == 0) {
                i = 0;
                do {
                    if (g_Minigame.miniGameCurrentPoints[i] != g_Minigame.minigamePoints_current_Latest[i][0]) {
                        g_Minigame.toyField_pointsCountingInd = 1;
                    }
                } while (++i < g_Minigame.miniGameNumberOfParticipants);
                scene->state = TOY_FIELD_SCORE_HUD_STATE_COUNT_DOWN;
            }
            break;
    }
    if (g_HudEventQueue.currentEvent == HUD_BANNER_SIDE_OVER) {
        scene->playForward = 1;
    }
    UI_RECORD(scene, 0)->elementIndex = scorePanelElements[(s8)g_Minigame.toyField_turnPlayer];
    if (scene->playForward != 0) {
        UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
    } else {
        minigameHudSeekRecordFrame(scene, 0, 10);
    }
    leader = minigame_getLeadingPlayer();
    tied = minigame_displayedPointsAllTied();
    i = 0;
    do {
        points = g_Minigame.minigamePoints_current_Latest[i][0];

        if (points > 999) {
            points = 999;
        }
        overrideUIPartTexture(scene, REC_TOY_SCORE + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 1000 / 100);
        overrideUIPartTexture(scene, REC_TOY_SCORE + 1 + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 100 / 10);
        overrideUIPartTexture(scene, REC_TOY_SCORE + 2 + i * 3, 1, LANG_US_JP(0x66, 0x64), points % 10);
        if (tied == 0 &&
            g_Minigame.minigamePoints_current_Latest[i][0] == g_Minigame.minigamePoints_current_Latest[leader][0]) {
            UI_RECORD_AT(scene, 0x29, i)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT(scene, 0x29, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    } while (++i < g_Minigame.miniGameNumberOfParticipants);
    i = 0;
    do {
        if (flags[i] != 0) {
            switch (flags[i]) {
                case 1:
                    UI_RECORD_AT(scene, 0xD, i)->elementIndex = LANG_US_JP(0x60, 0x5E);
                    break;
                case 2:
                    UI_RECORD_AT(scene, 0xD, i)->elementIndex = LANG_US_JP(0x61, 0x5F);
                    break;
            }
            UI_RECORD_AT(scene, 0xD, i)->frame = 0;
            UI_RECORD_AT(scene, 0xD, i)->playMode = UI_PLAY_FORWARD;
            flags[i] = 0;
        }
    } while (++i < g_Minigame.miniGameNumberOfParticipants);
    if (changed && g_Minigame.toyField_coinsRemaining == 0) {
        sndFXStartEx(MENU_SFX_SCORE_UPDATE, MENU_FX_VOLUME(9), SOUND_PAN_CENTER, 0);
    }
}

// .text:0x000EA8FC size:0x5F8
void toyFieldHud_pointsChange(void) {
    ToyFieldPointsChangeScene* scene = (ToyFieldPointsChangeScene*)currentDrawingItem;
    int slot;
    int points;
    int icon;
    u32 i;

    if (scene->fromPanelHit != 0) {
        if (toyFieldHud_shouldHideScore()) {
            g_MatchHudState[MATCH_HUD_TOY_FIELD_SCORE_SHOWN] = 0;
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
    } else if (minigameHud_shouldHideAtBatScores()) {
        g_MatchHudState[MATCH_HUD_TOY_FIELD_SCORE_SHOWN] = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
        case MINIGAME_HUD_STATE_SETUP:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, pointsChangeRecords);
            if (scene->fromPanelHit != 0) {
                UI_RECORD(scene, REC_POINTS_CHANGE_BANNER)->frame = UI_FRAME(10);
            } else {
                UI_RECORD(scene, REC_POINTS_CHANGE_BANNER)->elementIndex =
                    atBatScorePanelElements[g_Batter.batterHand + (g_Minigame.miniGameNumberOfParticipants - 1) * 2];
                UI_RECORD(scene, REC_POINTS_CHANGE_BANNER)->frame = UI_FRAME(10);
                UI_RECORD(scene, REC_POINTS_CHANGE_PLAYER)->elementIndex = LANG_US_JP(0x58, 0x56);
                UI_RECORD(scene, REC_POINTS_CHANGE_PLAYER + 1)->elementIndex = LANG_US_JP(0x58, 0x56);
                UI_RECORD(scene, REC_POINTS_CHANGE_PLAYER + 2)->elementIndex = LANG_US_JP(0x58, 0x56);
                UI_RECORD(scene, REC_POINTS_CHANGE_PLAYER + 3)->elementIndex = LANG_US_JP(0x58, 0x56);
            }
            scene->state = MINIGAME_HUD_STATE_UPDATE;
            break;
        case MINIGAME_HUD_STATE_UPDATE:
            i = 0;
            do {
                if (scene->fromPanelHit != 0) {
                    slot = i;
                } else {
                    slot = g_Minigame.playerSlots
                               .playOrder[(g_Minigame.turnNumberWithinRound + i) % g_Minigame.miniGameNumberOfParticipants];
                }
                points = g_Minigame.minigamePoints_current_Latest[slot][1];
                if (points != 0) {
                    if (points < 0) {
                        points *= -1;
                        icon = LANG_US_JP(0x59, 0x57);
                    } else {
                        icon = LANG_US_JP(0x5A, 0x58);
                    }
                    if (points > 999) {
                        points = 999;
                    }
                    if (scene->fromPanelHit != 0) {
                        if (points >= 100) {
                            UI_RECORD_AT(scene, REC_POINTS_CHANGE_PLAYER, i)->frame = UI_FRAME(2);
                        } else if (points >= 10) {
                            UI_RECORD_AT(scene, REC_POINTS_CHANGE_PLAYER, i)->frame = UI_FRAME(1);
                        } else {
                            UI_RECORD_AT(scene, REC_POINTS_CHANGE_PLAYER, i)->frame = 0;
                        }
                    } else if (points >= 100) {
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_PLAYER, i)->frame =
                            UI_FRAME((g_Batter.batterHand != BATTING_HAND_RIGHT ? 0 : 3) + 2);
                    } else if (points >= 10) {
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_PLAYER, i)->frame =
                            UI_FRAME((g_Batter.batterHand != BATTING_HAND_RIGHT ? 0 : 3) + 1);
                    } else {
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_PLAYER, i)->frame = UI_FRAME(g_Batter.batterHand != BATTING_HAND_RIGHT ? 0 : 3);
                    }
                    overrideUIPartTexture(scene, REC_POINTS_CHANGE_DIGITS + i * 4, 1, icon, 0xB);
                    overrideUIPartTexture(scene, REC_POINTS_CHANGE_DIGITS + 1 + i * 4, 1, icon, points % 1000 / 100);
                    overrideUIPartTexture(scene, REC_POINTS_CHANGE_DIGITS + 2 + i * 4, 1, icon, points % 100 / 10);
                    overrideUIPartTexture(scene, REC_POINTS_CHANGE_DIGITS + 3 + i * 4, 1, icon, points % 10);
                    if (g_Minigame.toyField_pointsCountingInd != 0) {
                        minigameHudSeekRecordFrame(scene, 5 + i * 4, 8);
                        minigameHudSeekRecordFrame(scene, 6 + i * 4, 8);
                        minigameHudSeekRecordFrame(scene, 7 + i * 4, 8);
                        minigameHudSeekRecordFrame(scene, 8 + i * 4, 8);
                    } else {
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_DIGITS, i * 4)->playMode = UI_PLAY_FORWARD;
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_DIGITS + 1, i * 4)->playMode = UI_PLAY_FORWARD;
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_DIGITS + 2, i * 4)->playMode = UI_PLAY_FORWARD;
                        UI_RECORD_AT(scene, REC_POINTS_CHANGE_DIGITS + 3, i * 4)->playMode = UI_PLAY_FORWARD;
                    }
                }
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            break;
    }
}

// .text:0x000EA454 size:0x4A8
void minigameHud_finalScores(void) {
    ToyFieldFinalScoresScene* scene = (ToyFieldFinalScoresScene*)currentDrawingItem;
    u8 order[4][2];
    u32 i;
    u32 j;
    s16 points;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && pauseControl.state == TOY_FIELD_PAUSE_STATE_POST_EXIT) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU &&
               (pauseControl.state == MINIGAME_PAUSE_STATE_EXIT || g_GameLogic.framesOfExitingToMenu != 0)) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_0x26) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_0x24) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    } else {
        switch (scene->state) {
            case TOY_FIELD_FINAL_SCORES_STATE_SETUP:
                addGraphicsElementToScene((DrawingSceneStruct*)scene, finalScoreRecords);
                UI_RECORD(scene, 0)->elementIndex = minigameNameElements[g_Minigame.GameMode_MiniGame];
                if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE && g_Minigame.multiPlayerInd == 0 &&
                    g_Minigame.grandPrixInd == 0) {
                    if (g_Minigame.challengeModeInd != 0) {
                        UI_RECORD(scene, 1)->elementIndex =
                            challengeDifficultyElements[g_Minigame.soloMinigameDifficulty];
                    } else {
                        UI_RECORD(scene, 1)->elementIndex = difficultyElements[g_Minigame.soloMinigameDifficulty];
                    }
                } else {
                    UI_RECORD(scene, 1)->elementIndex = LANG_US_JP(0x175, 0x177);
                }
                minigame_rankPlayers(order, MINIGAME_RANK_BY_POINTS);
                UI_RECORD(scene, 2)->elementIndex =
                    participantCountElements[g_Minigame.miniGameNumberOfParticipants - 1];
                i = 0;
                do {
                    s32 character = g_Minigame.playerSlots.characterIndex[i];

                    UI_RECORD_AT(scene, REC_FINAL_SCORE_PANEL, i)->frame = UI_FRAME(finalScorePanelFrames[g_Minigame.GameMode_MiniGame]);
                    UI_RECORD_AT(scene, REC_FINAL_SCORE_CHARACTER, i)->frame = UI_FRAME(character);
                    if (minigame_pointsAllTied()) {
                        UI_RECORD_AT(scene, REC_FINAL_SCORE_RANK, i)->elementIndex = LANG_US_JP(0x175, 0x177);
                    } else {
                        j = 0;
                        do {
                            if (i == order[j][0]) {
                                UI_RECORD_AT(scene, REC_FINAL_SCORE_RANK, i)->elementIndex = rankElements[order[j][1]];
                                break;
                            }
                        } while (++j < g_Minigame.miniGameNumberOfParticipants);
                    }
                    points = g_Minigame.miniGameCurrentPoints[i];
                    if (points > minigameScoreCaps[g_Minigame.GameMode_MiniGame]) {
                        points = minigameScoreCaps[g_Minigame.GameMode_MiniGame];
                    }
                    overrideUIPartTexture(scene, REC_FINAL_SCORE + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 10000 / 1000);
                    overrideUIPartTexture(scene, REC_FINAL_SCORE + 1 + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 1000 / 100);
                    overrideUIPartTexture(scene, REC_FINAL_SCORE + 2 + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 100 / 10);
                    overrideUIPartTexture(scene, REC_FINAL_SCORE + 3 + i * 4, 1, LANG_US_JP(0x66, 0x64), points % 10);
                } while (++i < g_Minigame.miniGameNumberOfParticipants);
                scene->state = TOY_FIELD_FINAL_SCORES_STATE_SHOWN;
                break;
            case TOY_FIELD_FINAL_SCORES_STATE_SHOWN:
                break;
        }
    }
}

// .text:0x000EA340 size:0x114
void toyFieldHud_offScreenCharactersInit(void) {
    ToyFieldOffScreenScene* scene = (ToyFieldOffScreenScene*)currentDrawingItem;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, toyFieldOffScreenCharacterRecords);
    for (i = 0; i < 3; i++) {
        s8 slot = g_Minigame.playerSlots.participantSlot[i];

        if (slot >= 0) {
            int frame = g_Minigame.playerSlots.characterIndex[slot] << 16;

            UI_RECORD_AT(scene, 3, i)->frame = frame;
            UI_RECORD_AT(scene, 6, i)->frame = frame;
            UI_RECORD_AT(scene, 9, i)->frame =
                UI_FRAME(inMemRoster[0][g_Minigame.playerSlots.participantSlot[i]].stats.CharID);
        }
    }
    scene->_18 = 0;
    currentDrawingItem->func = toyFieldHud_offScreenCharactersUpdate;
}

// .text:0x000E9D30 size:0x610 mapped:0x80728DC4
void toyFieldHud_offScreenCharactersUpdate(void) {
    ToyFieldOffScreenScene* scene = (ToyFieldOffScreenScene*)currentDrawingItem;
    VecXYZ pos;
    int sx;
    int sy;
    int px;
    int py;
    int alphaX;
    int alphaY;
    int i;
    int dir;
    int k;
    int dx;
    int dz;
    s8 slot;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Minigame.toyField_allPanelsBonusState == 0 &&
        g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        s16* bounds = offScreenCharacterBounds;

        for (i = 0; i < 3; i++) {
            slot = g_Minigame.playerSlots.participantSlot[i];
            if (slot < 0) {
                continue;
            }
            dir = -1;
            alphaX = 0xFF;
            alphaY = 0xFF;
            getCharacterPartPosition(g_Minigame.playerSlots.characterIndex[slot], 4, &pos);
            if (!projectWorldToScreen(&sx, &sy, FALSE, pos.x, pos.y, pos.z)) {
                for (k = 0; k < 3; k++) {
                    dx = g_pCamera->target.x - pos.x;
                    dz = g_pCamera->target.z - pos.z;
                    dx *= 0.2f;
                    dz *= 0.2f;
                    pos.x += dx;
                    pos.z += dz;
                    if (projectWorldToScreen(&sx, &sy, FALSE, pos.x, pos.y, pos.z)) {
                        break;
                    }
                }
            }

            if (sx <= (px = bounds[1])) {
                dir = 2;
                if (sx > offScreenCharacterBounds[0]) {
                    alphaX = 255.0f * (1.0f - (f32)(sx - offScreenCharacterBounds[0]) / (f32)(px - offScreenCharacterBounds[0]));
                }
            } else if (sx >= (px = bounds[3])) {
                dir = 5;
                if (sx < bounds[2]) {
                    alphaX = 255.0f * (1.0f - (f32)(sx - bounds[2]) / (f32)(px - bounds[2]));
                }
            } else {
                px = sx;
            }
            if (alphaX > 0xFF) {
                alphaX = 0xFF;
            }

            if (sy <= (py = bounds[5])) {
                dir += 1;
                if (sy > bounds[4]) {
                    alphaY = 255.0f * (1.0f - (f32)(sy - bounds[4]) / (f32)(py - bounds[4]));
                }
            } else if (sy >= (py = bounds[7])) {
                dir += 2;
                if (sy < bounds[6]) {
                    alphaY = 255.0f * (1.0f - (f32)(sy - bounds[6]) / (f32)(py - bounds[6]));
                }
            } else {
                py = sy;
            }
            if (alphaY > 0xFF) {
                alphaY = 0xFF;
            }

            if (dir < 0 || alphaX <= 0 || alphaY <= 0) {
                UI_RECORD(scene, i)->flags &= ~UI_FLAG_VISIBLE;
                continue;
            }
            UI_RECORD(scene, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, i)->pos.x = px;
            UI_RECORD(scene, i)->pos.y = py;
            if (dir == 2 || dir == 5) {
                UI_RECORD(scene, i)->rgba = alphaX | (UI_RECORD(scene, i)->rgba & ~0xFF);
            } else if (dir >= 2) {
                if (alphaX > alphaY) {
                    UI_RECORD(scene, i)->rgba = alphaX | (UI_RECORD(scene, i)->rgba & ~0xFF);
                } else {
                    UI_RECORD(scene, i)->rgba = alphaY | (UI_RECORD(scene, i)->rgba & ~0xFF);
                }
            } else {
                UI_RECORD(scene, i)->rgba = alphaY | (UI_RECORD(scene, i)->rgba & ~0xFF);
            }
            UI_RECORD(scene, i)->frame = UI_FRAME(offScreenArrowFrames[dir]);
        }
    } else {
        g_MatchHudState[MATCH_HUD_LIVE_BALL_SHOWN] = 0;
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
    }
}

typedef struct {
    /* 0x00 */ u8 _00[0x24];
    /* 0x24 */ u16 shown[4];
    /* 0x2C */ u16 pending[4];
    /* 0x34 */ u8 highlight;
    /* 0x35 */ u8 highlightTicks;
} MinigamePointsTally;

// .text:0x000E911C size:0xC14
void minigame_pointsTally(void) {
    ToyFieldPointsTallyScene* scene = (ToyFieldPointsTallyScene*)currentDrawingItem;
    MinigamePointsTally* tally = (MinigamePointsTally*)currentDrawingItem;
    u32 tick = FALSE;
    u8 order[4][2];
    u32 player;
    u32 count;
    s32 slot;
    u32 i;

    if (scene->isGrandPrix != 0) {
        if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_0x26) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
            removeCurrentDrawingItem();
            return;
        }
    } else if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_INNING_TRANSITION) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    switch (scene->state) {
        case TOY_FIELD_POINTS_TALLY_STATE_SETUP:
            addGraphicsElementToScene((DrawingSceneStruct*)scene, pointsTallyRecords);
            if (scene->isGrandPrix != 0) {
                if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
                    UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x170, 0x172);
                    callSfx(minigameSoundIDs[0x36]); // SFX_MINI_GRAND_PRIX_TALLY_FINAL
                } else {
                    UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x16F, 0x171);
                    callSfx(minigameSoundIDs[0x25]); // SFX_MINI_GRAND_PRIX_TALLY
                }
            } else {
                if (g_Minigame.toyField_turnNumber == 0) {
                    UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x171, 0x173);
                } else {
                    UI_RECORD(scene, 0)->elementIndex = LANG_US_JP(0x16F, 0x171);
                }
                toyFieldPlayHazardSound(TOY_FIELD_SOUND_TALLY, TOY_FIELD_SOUND_TALLY * 2);
            }
            if (scene->isGrandPrix != 0) {
                scene->tallyPhase = 0;
            } else {
                scene->tallyPhase = 2;
            }
            i = 0;
            do {
                UI_RECORD_AT(scene, 0x38, i)->flags &= ~UI_FLAG_VISIBLE;
                i++;
            } while (i < MINIGAME_PLAYER_COUNT);
            if (scene->tallyPhase == 2 && g_Minigame.toyField_turnNumber == 0) {
                UI_RECORD(scene, 0x1B)->flags &= ~UI_FLAG_VISIBLE;
                i = 0;
                do {
                    UI_RECORD_AT(scene, REC_TALLY_RANK, i)->flags &= ~UI_FLAG_VISIBLE;
                    i++;
                } while (i < MINIGAME_PLAYER_COUNT);
            }
            scene->state = TOY_FIELD_POINTS_TALLY_STATE_ROWS;
            break;
        case TOY_FIELD_POINTS_TALLY_STATE_ROWS:
            if (scene->isGrandPrix != 0) {
                if (scene->totalsApplied != 0) {
                    minigame_rankPlayers(order, MINIGAME_RANK_BY_GRAND_PRIX_TOTAL);
                } else {
                    minigame_rankPlayers(order, MINIGAME_RANK_BY_GRAND_PRIX_PREV_TOTAL);
                }
            } else {
                minigame_rankPlayers(order, MINIGAME_RANK_BY_POINTS);
            }
            if (scene->isGrandPrix == 0 && g_Minigame.toyField_turnNumber == 0) {
                UI_RECORD(scene, 2)->elementIndex = LANG_US_JP(0x183, 0x185);
            } else {
                UI_RECORD(scene, 2)->elementIndex = LANG_US_JP(0x184, 0x186);
            }
            UI_RECORD(scene, 2)->frame = 0;
            UI_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
            i = 0;
            do {
                player = order[i][0];
                slot = g_Minigame.playerSlots.characterIndex[player];

                UI_RECORD_AT(scene, 3, i)->frame = UI_FRAME(scene->tallyPhase);
                UI_RECORD_AT(scene, 7, i)->frame = UI_FRAME(slot);
                UI_RECORD_AT(scene, REC_TALLY_CHARACTER, i * 2)->frame = UI_FRAME(inMemRoster[0][slot].stats.CharID);
                UI_RECORD_AT(scene, REC_TALLY_CHARACTER + 1, i * 2)->frame = UI_FRAME(inMemRoster[0][slot].stats.CharID);
                UI_RECORD_AT(scene, REC_TALLY_RANK_TEXT, i)->elementIndex = pointsTallyRankElements[order[i][1]];
                UI_RECORD_AT(scene, REC_TALLY_RANK, i)->elementIndex = rankElements[order[i][1]];
                if (scene->isGrandPrix != 0) {
                    if (scene->totalsApplied != 0) {
                        tally->shown[i] = g_Minigame.grandPrixTotals[player];
                    } else {
                        tally->shown[i] = g_Minigame.grandPrixPrevTotals[player];
                    }
                } else {
                    tally->shown[i] = g_Minigame.miniGameCurrentPoints[player];
                }
                UI_RECORD_AT(scene, REC_TALLY_SCORE, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_TALLY_SCORE + 1, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_TALLY_SCORE + 2, i * 3)->frame = 0;
                UI_RECORD_AT(scene, REC_TALLY_SCORE, i * 3)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, REC_TALLY_SCORE + 1, i * 3)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, REC_TALLY_SCORE + 2, i * 3)->playMode = UI_PLAY_FORWARD;
                if (scene->isGrandPrix != 0 && scene->totalsApplied == 0) {
                    tally->pending[i] = g_Minigame.grandPrixTotals[player] - g_Minigame.grandPrixPrevTotals[player];
                    count = tally->pending[i];
                    if (count > 99) {
                        count = 99;
                    }
                    if (count >= 10) {
                        overrideUIPartTexture(scene, REC_TALLY_COUNT + i, 1, LANG_US_JP(0x174, 0x176), 0xB);
                    } else {
                        overrideUIPartTexture(scene, REC_TALLY_COUNT + i, 1, LANG_US_JP(0x174, 0x176), 0xA);
                    }
                    if (count >= 10) {
                        overrideUIPartTexture(scene, REC_TALLY_COUNT + i, 2, LANG_US_JP(0x174, 0x176), (count % 100) / 10);
                    } else {
                        overrideUIPartTexture(scene, REC_TALLY_COUNT + i, 2, LANG_US_JP(0x174, 0x176), 0xB);
                    }
                    overrideUIPartTexture(scene, REC_TALLY_COUNT + i, 3, LANG_US_JP(0x174, 0x176), count % 10);
                }
                UI_RECORD_AT(scene, REC_TALLY_COUNT, i)->frame = 0;
                UI_RECORD_AT(scene, REC_TALLY_COUNT, i)->playMode = UI_PLAY_STOP;
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            scene->state = TOY_FIELD_POINTS_TALLY_STATE_WAIT;
        case TOY_FIELD_POINTS_TALLY_STATE_WAIT:
            switch (scene->tallyPhase) {
                case 0:
                case 1:
                    if (scene->totalsApplied != 0) {
                        if (g_GameLogic.gameStatusStep >= TRANSITION_CALCULATION_TYPE_5) {
                            scene->state = TOY_FIELD_POINTS_TALLY_STATE_PASS_DONE;
                        }
                    } else if (UI_RECORD(scene, 2)->animResult == 2) {
                        scene->state = TOY_FIELD_POINTS_TALLY_STATE_PENDING_WAIT;
                    }
                    break;
                case 2:
                    if (g_Minigame.toyField_turnNumber == 0) {
                        if (UI_RECORD(scene, 2)->animResult == 2) {
                            scene->stepFrames = 0;
                            scene->state = TOY_FIELD_POINTS_TALLY_STATE_HIGHLIGHT;
                        }
                    }
                    break;
            }
            break;
        case TOY_FIELD_POINTS_TALLY_STATE_HIGHLIGHT:
            scene->stepFrames++;
            if (scene->stepFrames >= 4) {
                scene->stepFrames = 0;
                tally->highlight++;
                if (tally->highlight >= 4) {
                    tally->highlight = 0;
                }
                i = 0;
                do {
                    if (i == tally->highlight) {
                        UI_RECORD_AT(scene, 0x38, i)->flags |= UI_FLAG_VISIBLE;
                    } else {
                        UI_RECORD_AT(scene, 0x38, i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                    i++;
                } while (i < MINIGAME_PLAYER_COUNT);
                if (tally->highlight == g_Minigame.rosterID) {
                    tally->highlightTicks++;
                    if (tally->highlightTicks >= 5) {
                        UI_RECORD_AT(scene, 0x38, g_Minigame.rosterID)->playMode = UI_PLAY_FORWARD;
                        scene->state = TOY_FIELD_POINTS_TALLY_STATE_HIGHLIGHT_DONE;
                    }
                }
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
            break;
        case TOY_FIELD_POINTS_TALLY_STATE_PENDING_WAIT:
            i = 0;
            do {
                if (tally->pending[i] != 0) {
                    UIRecord* rec = UI_RECORD_AT(scene, REC_TALLY_COUNT, i);

                    if (UI_FRAME_NUMBER(rec->frame) >= 9) {
                        rec->playMode = UI_PLAY_STOP;
                        scene->stepFrames = 0;
                        scene->state = TOY_FIELD_POINTS_TALLY_STATE_TALLY;
                    } else {
                        rec->playMode = UI_PLAY_FORWARD;
                    }
                }
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            break;
        case TOY_FIELD_POINTS_TALLY_STATE_TALLY:
            scene->stepFrames++;
            if (scene->stepFrames >= 4) {
                i = 0;
                do {
                    if (tally->pending[i] != 0) {
                        tally->shown[i]++;
                        tick = TRUE;
                        tally->pending[i]--;
                    }
                    i++;
                } while (i < g_Minigame.miniGameNumberOfParticipants);
                scene->stepFrames = 0;
            }
            i = 0;
            do {
                if (tally->pending[i] != 0) {
                    break;
                }
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            if (i >= g_Minigame.miniGameNumberOfParticipants) {
                if (g_GameLogic.gameStatusStep >= TRANSITION_CALCULATION_TYPE_3) {
                    scene->state = TOY_FIELD_POINTS_TALLY_STATE_PASS_DONE;
                }
            }
            break;
        case TOY_FIELD_POINTS_TALLY_STATE_PASS_DONE:
            if (minigameHudSeekRecordFrame(scene, 2, 0)) {
                switch (scene->tallyPhase) {
                    case 0:
                        if (scene->totalsApplied == 0) {
                            if (g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) {
                                scene->tallyPhase = 1;
                            }
                            scene->totalsApplied = 1;
                            scene->state = TOY_FIELD_POINTS_TALLY_STATE_ROWS;
                        }
                        break;
                    case 1:
                    case 2:
                        break;
                }
            }
            break;
    }
    if (scene->state >= TOY_FIELD_POINTS_TALLY_STATE_ROWS) {
        i = 0;
        do {
            count = tally->shown[i];
            if (scene->isGrandPrix != 0) {
                if (count > 99) {
                    count = 99;
                }
            } else if (count > 999) {
                count = 999;
            }
            overrideUIPartTexture(scene, REC_TALLY_SCORE + i * 3, 1, LANG_US_JP(0x66, 0x64), (count % 1000) / 100);
            overrideUIPartTexture(scene, REC_TALLY_SCORE + 1 + i * 3, 1, LANG_US_JP(0x66, 0x64), (count % 100) / 10);
            overrideUIPartTexture(scene, REC_TALLY_SCORE + 2 + i * 3, 1, LANG_US_JP(0x66, 0x64), count % 10);
            i++;
        } while (i < g_Minigame.miniGameNumberOfParticipants);
    }
    if (tick != FALSE) {
        sndFXStartEx(MENU_SFX_TALLY_TICK, MENU_FX_VOLUME(0xA), SOUND_PAN_CENTER, 0);
    }
}
