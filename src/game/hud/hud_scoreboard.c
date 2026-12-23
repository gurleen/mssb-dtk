#include "game/hud/hud_scoreboard.h"
#include "main/frontend/menu_header.h"
#include "game/challenge/scout_state.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_flow.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/sound/m_sound.h"
#include "main/text/text.h"
#include "musyx/musyx.h"
#include "game/camera/camera.h"
#include "game/hud/match_hud_state.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "game/minigame/toy_field_hud.h"
#include "game/stadium/stadium_framework.h"
#define REP_HEADER_DATA_FN getRepHeaderData_hudScoreboard
#include "header_rep_data.h"
#include "game/match_setup/pause_menu.h"
#include "main/frontend/menu_numbers.h"
#include "main/sound/sound_setup.h"


// The scene node's view of its record span in graphicsRelatedArray plus the
// small per-node state words the scoreboard functions keep at +0x18..+0x20.
typedef struct HudScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 frameCount;
    /*0x1A*/ union {
        u16 holdFrames; // frames the element has been held on screen
        u16 rowCount;   // scout mission progress: characters listed
    };
    /*0x1C*/ union {
        struct {
            u16 eventId; // row of hudEventTimings
            u16 phase;   // 0 playing in, 1 held, 2 playing out
        };
        u16 missionId;      // scout mission banner: the SCOUT_MISSION it was opened for
        u16 openReason;     // scout mission progress: 0 match, 1 star chance VS screen, 2 mission success
        u16 markerShown[3]; // ball landing marker: which of its three records are playing
    };
} HudScene;

// Why a scout mission progress panel is open, in HudScene.openReason.
typedef enum _SCOUT_PROGRESS_REASON {
    SCOUT_PROGRESS_REASON_MATCH,
    SCOUT_PROGRESS_REASON_STAR_CHANCE_VS,
    SCOUT_PROGRESS_REASON_MISSION_SUCCESS
} SCOUT_PROGRESS_REASON;

// The phase of an event banner, in HudScene.phase.
typedef enum _EVENT_BANNER_PHASE {
    EVENT_BANNER_PHASE_PLAYING_IN,
    EVENT_BANNER_PHASE_HOLD,
    EVENT_BANNER_PHASE_PLAYING_OUT
} EVENT_BANNER_PHASE;


// Largest score the HUD shows (two digits).
#define HUD_SCORE_MAX 99

// The rows of toyFieldBasesMiniMapRecords, indexed by base: 0 is home plate, 1 to 3 are the bases
enum {
    REC_TOY_MINIMAP_BASE = 1,  // four rows
};
UIRecordDescriptor toyFieldBasesMiniMapRecords[] = {
    UI_DESC(LANG_US_JP(0xA1, 0x9B), UI_DESC_PLAYING, 8, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xA4, 0x9E), UI_DESC_HIDDEN_PLAYING, 7, UI_NO_PARENT, 2, 0), // REC_TOY_MINIMAP_BASE
    UI_DESC(LANG_US_JP(0xA3, 0x9D), UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xA3, 0x9D), UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xA3, 0x9D), UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0),
    UI_DESC(0x8, UI_DESC_HIDDEN_PLAYING, 6, UI_NO_PARENT, 14, 0),
    { UI_DESC_END },
};

UIRecordDescriptor toyFieldBallResultBannerRecords[] = {
    UI_DESC(0x30, UI_DESC_PLAYING, 5, UI_NO_PARENT, 14, 0),
    { UI_DESC_END },
};

s16 toyFieldBallResultBannerElements[] = {
    -1, -1, -1, 50, 48, 49, -1, -1,
    -1, -1, -1, -1, -1, 0,
};

UIRecordDescriptor toyFieldMiniMapRecords[] = {
    UI_DESC(LANG_US_JP(0x49, 0x47), UI_DESC_PLAYING, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0x48, 0x46), UI_DESC_PLAYING, 7, 0, 3, 0),
    { UI_DESC_END },
};

UIRecordDescriptor toyFieldCoinsX2Records[] = {
    UI_DESC(0x7, UI_DESC_STOPPED, 7, UI_NO_PARENT, 14, 0),
    { UI_DESC_END },
};

UIRecordDescriptor toyFieldRunsScoredBannerRecords[] = {
    UI_DESC(0x27, UI_DESC_PLAYING, 5, UI_NO_PARENT, 14, 0),
    UI_DESC(0x23, UI_DESC_PLAYING, 5, 0, 14, 0),
    { UI_DESC_END },
};

u16 toyFieldRunsScoredBannerElements[] = {
    0x23, 0x24, 0x25, 0x26,
};

UIRecordDescriptor toyFieldTurnEndBannerRecords[] = {
    UI_DESC(0x3C, UI_DESC_PLAYING, 5, UI_NO_PARENT, 14, 0),
    { UI_DESC_END },
};

UIRecordDescriptor toyFieldOffScreenCharacterRecords[] = {
    { 0, LANG_US_JP(0x16B, 0x16D), { 100.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN, 8, UI_NO_PARENT, 3, 0.0f, FALSE, 1, 0 },
    { 0, LANG_US_JP(0x16B, 0x16D), { 200.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN, 8, UI_NO_PARENT, 3, 0.0f, FALSE, 1, 0 },
    { 0, LANG_US_JP(0x16B, 0x16D), { 300.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN, 8, UI_NO_PARENT, 3, 0.0f, FALSE, 1, 0 },
    UI_DESC(LANG_US_JP(0x16C, 0x16E), UI_DESC_STOPPED, 8, 0, 3, 1),
    UI_DESC(LANG_US_JP(0x16C, 0x16E), UI_DESC_STOPPED, 8, 1, 3, 1),
    UI_DESC(LANG_US_JP(0x16C, 0x16E), UI_DESC_STOPPED, 8, 2, 3, 1),
    UI_DESC(LANG_US_JP(0x16D, 0x16F), UI_DESC_STOPPED, 8, 0, 3, 0),
    UI_DESC(LANG_US_JP(0x16D, 0x16F), UI_DESC_STOPPED, 8, 1, 3, 0),
    UI_DESC(LANG_US_JP(0x16D, 0x16F), UI_DESC_STOPPED, 8, 2, 3, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 8, 0, 1, 2),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 8, 1, 1, 2),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 8, 2, 1, 2),
    { UI_DESC_END },
};

u16 offScreenArrowFrames[8] = {
    0x3, 0x2, 0x0, 0x4, 0x6, 0x1, 0x5, 0x7,
};

UIRecordDescriptor minigameHudEventBannerRecords[] = {
    UI_DESC(LANG_US_JP(0xFB, 0xFA), UI_DESC_HIDDEN, 4, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

u16 minigameHudEventBannerElements[] = {
    0x0, LANG_US_JP(0xFB, 0xFA), LANG_US_JP(0xFD, 0xFC), LANG_US_JP(0xFC, 0xFB), LANG_US_JP(0x13B, 0x13D), 0x0,
};

UIRecordDescriptor minigameHudBannerRecords[] = {
    UI_DESC(EU_VALUE(0x12E, US_JP_DEMO(0x12D, 0x129, 0x128)), UI_DESC_PLAYING, 22, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0x124, US_JP_DEMO(0x123, 0x11F, 0x11E)), UI_DESC_STOPPED, 22, 0, 1, 0),
    UI_DESC(EU_VALUE(0x12E, US_JP_DEMO(0x12D, 0x129, 0x128)), UI_DESC_HIDDEN, 22, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0x124, US_JP_DEMO(0x123, 0x11F, 0x11E)), UI_DESC_STOPPED, 22, 2, 1, 0),
    UI_DESC(EU_VALUE(0x12F, US_JP_DEMO(0x12E, 0x12A, 0x129)), UI_DESC_PLAYING, 21, UI_NO_PARENT, 1, 0),
    { UI_DESC_END },
};

u16 minigameHudBannerElements[] = {
    EU_VALUE(0x12A, US_JP_DEMO(0x129, 0x125, 0x124)), EU_VALUE(0x125, US_JP_DEMO(0x124, 0x120, 0x11F)), EU_VALUE(0x127, US_JP_DEMO(0x126, 0x122, 0x121)), EU_VALUE(0x12B, US_JP_DEMO(0x12A, 0x126, 0x125)), EU_VALUE(0x125, US_JP_DEMO(0x124, 0x120, 0x11F)), 0x0,
};

UIRecordDescriptor minigameHudSelectInfoRecords[] = {
    UI_DESC(0x63, UI_DESC_PLAYING, 8, UI_NO_PARENT, 9, 0),
    UI_DESC(0x62, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(0x61, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(0x5E, UI_DESC_STOPPED, 7, 2, 9, 1),
    UI_DESC(0x5B, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(0x2E, UI_DESC_PLAYING, 7, UI_NO_PARENT, 11, 0),
    UI_DESC(0x37, UI_DESC_PLAYING, 7, 5, 11, 0),
    { UI_DESC_END },
};

u16 minigameHudSelectInfoGameFrames[][2] = {
    {
        0x7, 0x7,
    },
    {
        0x0, 0x0,
    },
    {
        0x1, 0x1,
    },
    {
        0x2, 0x2,
    },
    {
        0x4, 0x4,
    },
    {
        0x3, 0x3,
    },
    {
        0x5, 0x5,
    },
    {
        0x6, 0x6,
    },
};

u16 minigameHudSelectInfoPracticeFrames[][2] = {
    {
        0x1, 0x1,
    },
    {
        0x2, 0x2,
    },
    {
        0x4, 0x4,
    },
    {
        0x3, 0x3,
    },
    {
        0x0, 0x0,
    },
};

UIRecordDescriptor minigameHudCharSelectRecords[] = {
    UI_DESC(0x46, UI_DESC_PLAYING, 19, UI_NO_PARENT, 9, 0),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 3),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 2),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 1),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 0),
    UI_DESC(0x42, UI_DESC_STOPPED, 19, 0, 9, 3),
    UI_DESC(0x42, UI_DESC_STOPPED, 19, 0, 9, 2),
    UI_DESC(0x42, UI_DESC_STOPPED, 19, 0, 9, 1),
    UI_DESC(0x42, UI_DESC_STOPPED, 19, 0, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 19, 5, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 19, 6, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 19, 7, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 19, 8, 9, 0),
    UI_DESC(0x47, UI_DESC_STOPPED, 19, 0, 9, 3),
    UI_DESC(0x47, UI_DESC_STOPPED, 19, 0, 9, 2),
    UI_DESC(0x47, UI_DESC_STOPPED, 19, 0, 9, 1),
    UI_DESC(0x47, UI_DESC_STOPPED, 19, 0, 9, 0),
    UI_DESC(0x46, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(0x48, UI_DESC_STOPPED, 7, 17, 9, 3),
    UI_DESC(0x48, UI_DESC_STOPPED, 7, 17, 9, 2),
    UI_DESC(0x48, UI_DESC_STOPPED, 7, 17, 9, 1),
    UI_DESC(0x48, UI_DESC_STOPPED, 7, 17, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 7, 18, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 7, 19, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 7, 20, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 7, 21, 9, 0),
    UI_DESC(0x44, UI_DESC_STOPPED, 7, 17, 9, 3),
    UI_DESC(0x44, UI_DESC_STOPPED, 7, 17, 9, 2),
    UI_DESC(0x44, UI_DESC_STOPPED, 7, 17, 9, 1),
    UI_DESC(0x44, UI_DESC_STOPPED, 7, 17, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 7, 26, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 7, 27, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 7, 28, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 7, 29, 9, 0),
    UI_DESC(0x3F, UI_DESC_STOPPED, 7, 17, 9, 3),
    UI_DESC(0x3F, UI_DESC_STOPPED, 7, 17, 9, 2),
    UI_DESC(0x3F, UI_DESC_STOPPED, 7, 17, 9, 1),
    UI_DESC(0x3F, UI_DESC_STOPPED, 7, 17, 9, 0),
    UI_DESC(0x3E, UI_DESC_PLAYING, 7, 34, 9, 0),
    UI_DESC(0x3E, UI_DESC_PLAYING, 7, 35, 9, 0),
    UI_DESC(0x3E, UI_DESC_PLAYING, 7, 36, 9, 0),
    UI_DESC(0x3E, UI_DESC_PLAYING, 7, 37, 9, 0),
    UI_DESC(0x50, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 3),
    UI_DESC(0x50, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 2),
    UI_DESC(0x50, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 1),
    UI_DESC(0x50, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 0),
    UI_DESC(0x53, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 3),
    UI_DESC(0x53, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 2),
    UI_DESC(0x53, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 1),
    UI_DESC(0x53, UI_DESC_HIDDEN_PLAYING, 7, 17, 9, 0),
    UI_DESC(0x4F, UI_DESC_STOPPED, 7, 42, 9, 0),
    UI_DESC(0x4F, UI_DESC_STOPPED, 7, 43, 9, 0),
    UI_DESC(0x4F, UI_DESC_STOPPED, 7, 44, 9, 0),
    UI_DESC(0x4F, UI_DESC_STOPPED, 7, 45, 9, 0),
    UI_DESC(0x52, UI_DESC_STOPPED, 7, 17, 9, 3),
    UI_DESC(0x52, UI_DESC_STOPPED, 7, 17, 9, 2),
    UI_DESC(0x52, UI_DESC_STOPPED, 7, 17, 9, 1),
    UI_DESC(0x52, UI_DESC_STOPPED, 7, 17, 9, 0),
    UI_DESC(0x51, UI_DESC_STOPPED, 7, 54, 9, 0),
    UI_DESC(0x51, UI_DESC_STOPPED, 7, 55, 9, 0),
    UI_DESC(0x51, UI_DESC_STOPPED, 7, 56, 9, 0),
    UI_DESC(0x51, UI_DESC_STOPPED, 7, 57, 9, 0),
    UI_DESC(DEMO_VALUE(0x81, 0x82), UI_DESC_STOPPED, 7, 46, 1, 0),
    UI_DESC(DEMO_VALUE(0x81, 0x82), UI_DESC_STOPPED, 7, 47, 1, 0),
    UI_DESC(DEMO_VALUE(0x81, 0x82), UI_DESC_STOPPED, 7, 48, 1, 0),
    UI_DESC(DEMO_VALUE(0x81, 0x82), UI_DESC_STOPPED, 7, 49, 1, 0),
    UI_DESC(0x39, UI_DESC_STOPPED, 7, 17, 9, 3),
    UI_DESC(0x3B, UI_DESC_STOPPED, 7, 17, 9, 3),
    UI_DESC(0x3A, UI_DESC_STOPPED, 7, 67, 9, 3),
    UI_DESC(0x3A, UI_DESC_STOPPED, 7, 67, 9, 2),
    UI_DESC(0x3A, UI_DESC_STOPPED, 7, 67, 9, 1),
    UI_DESC(0x3A, UI_DESC_STOPPED, 7, 67, 9, 0),
    UI_DESC(LANG_US_JP(0x41, 0x3F), UI_DESC_HIDDEN_PLAYING, 7, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

u16 minigameHudCharSelectElement[] = {
    0x46,
};

u16 minigameHudCharSelectFrame[] = {
    0xE,
};

u8 characterVariantIconFrames[] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x4, 0x1, 0x0,
    0x0, 0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x1,
    0x2, 0x3, 0x4, 0x6, 0x1, 0x4, 0x0, 0x0,
    0x0, 0x2, 0x1, 0x3, 0x0, 0x0, 0x2, 0x1,
    0x4, 0x0, 0x0, 0x4, 0x1, 0x2, 0x0, 0x0,
    0x2, 0x1, 0x4, 0x3, 0x0, 0x0, 0x4, 0x1,
    US_JP(0x2, 0x6), 0x0, 0x0, 0x0,
};

u16 minigameHudCharSelectChallengeElements[] = {
    LANG_US_JP(0x47, 0x45), LANG_US_JP(0x41, 0x3F), LANG_US_JP(0x42, 0x40), LANG_US_JP(0x43, 0x41), LANG_US_JP(0x45, 0x43), LANG_US_JP(0x44, 0x42), LANG_US_JP(0x46, 0x44), 0x0,
};

UIRecordDescriptor minigameHudExtraOpponentRecords[] = {
    UI_DESC(0x34, UI_DESC_PLAYING, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(0x33, UI_DESC_PLAYING, 6, 1, 9, 0),
    UI_DESC(0x31, UI_DESC_PLAYING, 6, 1, 9, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 6, 1, 9, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 6, 1, 9, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 6, 1, 9, 0),
    UI_DESC(0x2E, UI_DESC_STOPPED, 6, 1, 9, 0),
    { UI_DESC_END },
};

u16 minigameHudExtraOpponentFrames[][2] = {
    {
        0x16, 0x1C,
    },
    {
        0x16, 0x1C,
    },
};

u8 minigameHudExtraOpponentAnchors[][8] = {
    {
        0x8, 0x7, 0x6, 0x5, 0x4, 0x3, 0x2, 0x1,
    },
    {
        0x6, 0x5, 0x4, 0x0, 0x3, 0x2, 0x1, 0x0,
    },
};

MinigameDifficultyRecords minigameHudDifficultyRecords = {
    {
        { 0x0, 0x6C, { 0.0f, 0.0f }, 0xFFFFFFFF, 0x1, 0x6, UI_NO_PARENT, 0x9, 0.0f, 0, 1, 0 },
        { 0x0, 0x6A, { 0.0f, 0.0f }, 0xFFFFFFFF, 0x1, 0x6, UI_NO_PARENT, 0x9, 0.0f, 0, 1, 0 },
        { 0x0, 0x69, { 0.0f, 0.0f }, 0xFFFFFFFF, 0x0, 0x6, 1, 0x9, 0.0f, 0, 1, 3 },
        { 0x0, 0x69, { 0.0f, 0.0f }, 0xFFFFFFFF, 0x0, 0x6, 1, 0x9, 0.0f, 0, 1, 2 },
        { 0x0, 0x69, { 0.0f, 0.0f }, 0xFFFFFFFF, 0x0, 0x6, 1, 0x9, 0.0f, 0, 1, 1 },
        { 0x0, 0x69, { 0.0f, 0.0f }, 0xFFFFFFFF, 0x0, 0x6, 1, 0x9, 0.0f, 0, 1, 0 },
        { UI_DESC_END },
    },
    { 0x2, 0x1, 0x0, 0x0, 0x3, 0x2, 0x1, 0x0 },
};

UIRecordDescriptor minigameHudChallengeDifficultyRecords[] = {
    UI_DESC(0x6C, UI_DESC_PLAYING, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(0x68, UI_DESC_PLAYING, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(0x65, UI_DESC_STOPPED, 6, 1, 9, 2),
    UI_DESC(0x66, UI_DESC_STOPPED, 6, 1, 9, 1),
    UI_DESC(0x67, UI_DESC_STOPPED, 6, 1, 9, 0),
    { UI_DESC_END },
    UI_DESC(0x46, UI_DESC_STOPPED, 20, UI_NO_PARENT, 9, 0),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 3),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 2),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 1),
    UI_DESC(0x45, UI_DESC_STOPPED, 19, 0, 9, 0),
    UI_DESC(0x46, UI_DESC_STOPPED, 8, UI_NO_PARENT, 9, 0),
    UI_DESC(0x47, UI_DESC_HIDDEN, 6, 5, 9, 3),
    UI_DESC(0x47, UI_DESC_HIDDEN, 6, 5, 9, 2),
    UI_DESC(0x47, UI_DESC_HIDDEN, 6, 5, 9, 1),
    UI_DESC(0x47, UI_DESC_HIDDEN, 6, 5, 9, 0),
    UI_DESC(0x48, UI_DESC_STOPPED, 6, 5, 9, 3),
    UI_DESC(0x48, UI_DESC_STOPPED, 6, 5, 9, 2),
    UI_DESC(0x48, UI_DESC_STOPPED, 6, 5, 9, 1),
    UI_DESC(0x48, UI_DESC_STOPPED, 6, 5, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 6, 10, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 6, 11, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 6, 12, 9, 0),
    UI_DESC(0x49, UI_DESC_STOPPED, 6, 13, 9, 0),
    UI_DESC(0x44, UI_DESC_STOPPED, 6, 5, 9, 3),
    UI_DESC(0x44, UI_DESC_STOPPED, 6, 5, 9, 2),
    UI_DESC(0x44, UI_DESC_STOPPED, 6, 5, 9, 1),
    UI_DESC(0x44, UI_DESC_STOPPED, 6, 5, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 6, 18, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 6, 19, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 6, 20, 9, 0),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 6, 21, 9, 0),
    UI_DESC(0x42, UI_DESC_STOPPED, 6, 5, 9, 3),
    UI_DESC(0x42, UI_DESC_STOPPED, 6, 5, 9, 2),
    UI_DESC(0x42, UI_DESC_STOPPED, 6, 5, 9, 1),
    UI_DESC(0x42, UI_DESC_STOPPED, 6, 5, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 6, 26, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 6, 27, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 6, 28, 9, 0),
    UI_DESC(0x41, UI_DESC_STOPPED, 6, 29, 9, 0),
    UI_DESC(0x39, UI_DESC_STOPPED, 5, 5, 9, 3),
    UI_DESC(0x3B, UI_DESC_STOPPED, 5, 5, 9, 3),
    UI_DESC(0x3A, UI_DESC_STOPPED, 5, 35, 9, 3),
    UI_DESC(0x3A, UI_DESC_STOPPED, 5, 35, 9, 2),
    UI_DESC(0x3A, UI_DESC_STOPPED, 5, 35, 9, 1),
    UI_DESC(0x3A, UI_DESC_STOPPED, 5, 35, 9, 0),
    { UI_DESC_END },
};

u8 charSelect_handednessIconFrames[] = {
    0x0, 0x1, 0x2, 0x3,
};

UIRecordDescriptor minigameHudSelectMenuRecords[] = {
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x30, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 0, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 1, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 2, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 3, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 4, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 5, 3, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 7, 6, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 7, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 8, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 9, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 10, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 11, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 12, 3, 0),
    UI_DESC(LANG_US_JP(0x37, 0x35), UI_DESC_STOPPED, 7, 13, 3, 0),
    UI_DESC(EU_VALUE(0x139, US_JP_DEMO(0x138, 0x134, 0x133)), UI_DESC_PLAYING, 6, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0x138, US_JP_DEMO(0x137, 0x133, 0x132)), UI_DESC_PLAYING, 6, 21, 1, 0),
    UI_DESC(EU_VALUE(0x137, US_JP_DEMO(0x136, 0x132, 0x131)), UI_DESC_PLAYING, 6, 21, 1, 1),
    { UI_DESC_END },
};

u16 minigameHudSelectMenuFrames[] = {
    0x0, 0xA, 0x14, 0x1E, 0x28, 0x32, 0x3C, 0x0,
    0x0, LANG_US_JP(0x3F, 0x3D), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x8, 0xFF, 0x300, 0x0, 0x0, 0x0, 0x1, 0x0,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x7, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x3,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x7, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x4,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x7, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x5,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x6, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x6,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x7, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x2,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x7, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x1,
    0x0, LANG_US_JP(0x37, 0x35), 0x0, 0x0, 0x0, 0x0, 0xFFFF, 0xFFFF,
    0x7, 0x0, 0x300, 0x0, 0x0, 0x0, 0x1, 0x0,
    0x3, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
};

u16 minigameHudSelectMenuGameElements[] = {
    LANG_US_JP(0x3E, 0x3C), LANG_US_JP(0x37, 0x35), LANG_US_JP(0x38, 0x36), LANG_US_JP(0x39, 0x37), LANG_US_JP(0x3B, 0x39), LANG_US_JP(0x3A, 0x38), LANG_US_JP(0x3C, 0x3A), LANG_US_JP(0x3D, 0x3B),
};

UIRecordDescriptor minigameHudResultBannerRecords[] = {
    UI_DESC(LANG_US_JP(0xDF, 0xDD), UI_DESC_HIDDEN_PLAYING, 5, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xDF, 0xDD), UI_DESC_HIDDEN_PLAYING, 5, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xDF, 0xDD), UI_DESC_HIDDEN_PLAYING, 5, UI_NO_PARENT, 3, 0),
    UI_DESC(LANG_US_JP(0xDF, 0xDD), UI_DESC_HIDDEN_PLAYING, 5, UI_NO_PARENT, 3, 0),
    { UI_DESC_END },
};

u16 minigameHudResultBannerElements[] = {
    LANG_US_JP(0xDF, 0xDD), LANG_US_JP(0xE6, 0xE4), LANG_US_JP(0xE2, 0xE0), LANG_US_JP(0xE1, 0xDF), LANG_US_JP(0xE3, 0xE1), LANG_US_JP(0xE5, 0xE3), LANG_US_JP(0xE4, 0xE2), LANG_US_JP(0xE0, 0xDE),
    LANG_US_JP(0xFF, 0xFE), LANG_US_JP(0xFE, 0xFD), LANG_US_JP(0x100, 0x0FF), 0x0,
};

UIRecordDescriptor minigameHudHelpRecords[] = {
    UI_DESC(EU_VALUE(0x139, US_JP_DEMO(0x138, 0x134, 0x133)), UI_DESC_STOPPED, 6, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0x138, US_JP_DEMO(0x137, 0x133, 0x132)), UI_DESC_PLAYING, 6, 0, 1, 0),
    UI_DESC(EU_VALUE(0x137, US_JP_DEMO(0x136, 0x132, 0x131)), UI_DESC_PLAYING, 6, 0, 1, 1),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, UI_NO_PARENT, 17, 0),
    UI_DESC(0x7, UI_DESC_STOPPED, 7, 3, 17, 0),
    UI_DESC(0xA, UI_DESC_PLAYING, 6, 3, 17, 0),
    UI_DESC(DEMO_VALUE(0xB9, 0xBA), UI_DESC_PLAYING, 5, UI_NO_PARENT, 1, 0),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0xA, UI_DESC_STOPPED, 6, UI_NO_PARENT, 17, 0),
    UI_DESC(0x5, UI_DESC_STOPPED, 7, UI_NO_PARENT, 3, 0),
    UI_DESC(0x1, UI_DESC_STOPPED, 6, 9, 3, 3),
    UI_DESC(0x1, UI_DESC_STOPPED, 6, 9, 3, 2),
    UI_DESC(0x1, UI_DESC_STOPPED, 6, 9, 3, 1),
    UI_DESC(0x1, UI_DESC_STOPPED, 6, 9, 3, 0),
    UI_DESC(0x7, UI_DESC_STOPPED, 6, 10, 3, 0),
    UI_DESC(0x7, UI_DESC_STOPPED, 6, 11, 3, 0),
    UI_DESC(0x7, UI_DESC_STOPPED, 6, 12, 3, 0),
    UI_DESC(0x7, UI_DESC_STOPPED, 6, 13, 3, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 6, 10, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 6, 11, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 6, 12, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 6, 13, 1, 1),
    UI_DESC(0x6, UI_DESC_STOPPED, 6, 10, 3, 2),
    UI_DESC(0x6, UI_DESC_STOPPED, 6, 11, 3, 2),
    UI_DESC(0x6, UI_DESC_STOPPED, 6, 12, 3, 2),
    UI_DESC(0x6, UI_DESC_STOPPED, 6, 13, 3, 2),
    UI_DESC(0x3, UI_DESC_PLAYING, 6, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(0x14, 0x15), UI_DESC_STOPPED, 6, 26, 1, 0),
    UI_DESC(EU_VALUE(0xF6, US_JP_DEMO(0xF5, 0xF1, 0xF0)), UI_DESC_STOPPED, 6, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xF5, US_JP_DEMO(0xF4, 0xF0, 0xEF)), UI_DESC_STOPPED, 6, 28, 1, 0),
    UI_DESC(EU_VALUE(0xF7, US_JP_DEMO(0xF6, 0xF2, 0xF1)), UI_DESC_STOPPED, 6, 28, 1, 1),
    UI_DESC(EU_VALUE(0xF4, US_JP_DEMO(0xF3, 0xEF, 0xEE)), UI_DESC_STOPPED, 6, 28, 1, 1),
    UI_DESC(EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC)), UI_DESC_STOPPED, 6, 31, 1, 4),
    UI_DESC(EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC)), UI_DESC_STOPPED, 6, 31, 1, 3),
    UI_DESC(EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC)), UI_DESC_STOPPED, 6, 31, 1, 2),
    UI_DESC(EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC)), UI_DESC_STOPPED, 6, 31, 1, 1),
    UI_DESC(EU_VALUE(0xF2, US_JP_DEMO(0xF1, 0xED, 0xEC)), UI_DESC_STOPPED, 6, 31, 1, 0),
    UI_DESC(0xA, UI_DESC_STOPPED, 6, UI_NO_PARENT, 3, 0),
    UI_DESC(0xB, UI_DESC_STOPPED, 6, 37, 3, 0),
    UI_DESC(0xE, UI_DESC_STOPPED, 6, 37, 3, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 6, 39, 1, 0),
    UI_DESC(0xF, UI_DESC_HIDDEN_PLAYING, 6, 37, 3, 0),
    { UI_DESC_END },
};

u16 minigameHudHelpGameElements[8][5] = {
    {
        0x9, 0x8, 0x0, 0x0, 0xA,
    },
    {
        0x8, 0x7, 0xA, 0xB, 0x9,
    },
    {
        0x8, 0x7, 0xA, 0xB, 0x9,
    },
    {
        0x8, 0x7, 0xA, 0xB, 0x9,
    },
    {
        0x8, 0x7, 0xA, 0xB, 0x9,
    },
    {
        0x8, 0x7, 0xA, 0xB, 0x9,
    },
    {
        0x8, 0x7, 0xA, 0xB, 0x9,
    },
    {
        0x6, 0x5, 0x8, 0x9, 0x7,
    },
};

s8 minigameHelpPageIDs[8][3][5] = {
    {
        {
            0, 1, 2, -1, -1,
        },
        {
            0, 1, 2, -1, -1,
        },
        {
            0, 1, 2, -1, -1,
        },
    },
    {
        {
            0, 3, -1, -1, -1,
        },
        {
            1, 3, -1, -1, -1,
        },
        {
            2, 4, -1, -1, -1,
        },
    },
    {
        {
            0, 3, -1, -1, -1,
        },
        {
            1, 4, -1, -1, -1,
        },
        {
            2, 3, -1, -1, -1,
        },
    },
    {
        {
            0, 3, -1, -1, -1,
        },
        {
            1, 3, -1, -1, -1,
        },
        {
            2, 4, -1, -1, -1,
        },
    },
    {
        {
            0, 3, -1, -1, -1,
        },
        {
            1, 3, -1, -1, -1,
        },
        {
            2, 3, -1, -1, -1,
        },
    },
    {
        {
            0, 3, -1, -1, -1,
        },
        {
            1, 3, -1, -1, -1,
        },
        {
            2, 3, -1, -1, -1,
        },
    },
    {
        {
            0, 3, -1, -1, -1,
        },
        {
            1, 3, -1, -1, -1,
        },
        {
            2, 3, -1, -1, -1,
        },
    },
    {
        {
            0, 1, -1, -1, -1,
        },
        {
            0, 1, -1, -1, -1,
        },
        {
            0, 1, -1, -1, -1,
        },
    },
};

u16 minigameHudHelpParticipantElements[] = {
    0x2, 0x3, 0x4, 0x5,
};

UIRecordDescriptor minigameHudPauseHelpBannerRecords[] = {
    UI_DESC(0x1, UI_DESC_PLAYING, 2, UI_NO_PARENT, 17, 0),
    UI_DESC(0x0, UI_DESC_STOPPED, 2, 0, 17, 0),
    { UI_DESC_END },
};

u16 minigameHudPauseHelpBannerElements[][2] = {
    {
        0x1, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x0, EU_VALUE(0x124, US_JP_DEMO(0x123, 0x11F, 0x11E)),
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0xFFFF, 0xFFFF,
    },
    {
        0x16, 0xFF,
    },
    {
        0x100, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x0, EU_VALUE(0x12F, US_JP_DEMO(0x12E, 0x12A, 0x129)),
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0xFFFF, 0xFFFF,
    },
    {
        0x115, 0xFF,
    },
    {
        0x100, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x1, 0x0,
    },
    {
        0x3, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
    {
        0x0, 0x0,
    },
};

UIRecordDescriptor practiceMenu_typeIcons_uiRecords[] = {
    UI_DESC(0x3, UI_DESC_PLAYING, 8, UI_NO_PARENT, 11, 0),
    UI_DESC(0x1, UI_DESC_STOPPED, 7, 0, 11, 4),
    UI_DESC(0x1, UI_DESC_STOPPED, 7, 0, 11, 3),
    UI_DESC(0x1, UI_DESC_STOPPED, 7, 0, 11, 2),
    UI_DESC(0x1, UI_DESC_STOPPED, 7, 0, 11, 1),
    UI_DESC(0x1, UI_DESC_STOPPED, 7, 0, 11, 0),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, 1, 11, 0),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, 2, 11, 0),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, 3, 11, 0),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, 4, 11, 0),
    UI_DESC(0x8, UI_DESC_STOPPED, 7, 5, 11, 0),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 0, 11, 4),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 0, 11, 3),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 0, 11, 2),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 0, 11, 1),
    UI_DESC(0x2, UI_DESC_STOPPED, 7, 0, 11, 0),
    { UI_DESC_END },
};

u16 practiceMenu_typeIconFrames[] = {
    0x1, 0x2, 0x4, 0x3, 0x0, 0x0,
};

u16 practiceMenu_typeTitleElements[] = {
    0x3, 0x4, 0x5, 0x6, 0x7, 0x0,
};

UIRecordDescriptor practiceMenu_charSelect_uiRecords[] = {
    UI_DESC(0x46, UI_DESC_PLAYING, 19, UI_NO_PARENT, 9, 0),
    UI_DESC(0x45, UI_DESC_PLAYING, 19, 0, 9, 3),
    UI_DESC(0x46, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(0x47, UI_DESC_PLAYING, 6, 2, 9, 3),
    UI_DESC(0x48, UI_DESC_PLAYING, 6, 2, 9, 3),
    UI_DESC(0x49, UI_DESC_STOPPED, 6, 4, 9, 0),
    UI_DESC(0x44, UI_DESC_PLAYING, 6, 2, 9, 3),
    UI_DESC(0x43, UI_DESC_HIDDEN_PLAYING, 6, 6, 9, 0),
    UI_DESC(0x50, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 3),
    UI_DESC(0x53, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 3),
    UI_DESC(0x4F, UI_DESC_STOPPED, 7, 8, 9, 0),
    UI_DESC(0x52, UI_DESC_STOPPED, 7, 2, 9, 3),
    UI_DESC(0x51, UI_DESC_STOPPED, 7, 11, 9, 0),
    UI_DESC(DEMO_VALUE(0x81, 0x82), UI_DESC_STOPPED, 7, 9, 1, 0),
    { UI_DESC_END },
};

UIRecordDescriptor practiceMenu_subMenu_uiRecords[] = {
    UI_DESC(0x74, UI_DESC_PLAYING, 8, UI_NO_PARENT, 9, 0),
    UI_DESC(0x73, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(0x76, UI_DESC_STOPPED, 6, 1, 9, 11),
    UI_DESC(0x76, UI_DESC_STOPPED, 6, 1, 9, 10),
    UI_DESC(0x76, UI_DESC_STOPPED, 6, 1, 9, 9),
    UI_DESC(0x76, UI_DESC_STOPPED, 6, 1, 9, 8),
    UI_DESC(0x75, UI_DESC_STOPPED, 7, 1, 9, 3),
    UI_DESC(0x75, UI_DESC_STOPPED, 7, 1, 9, 2),
    UI_DESC(0x75, UI_DESC_STOPPED, 7, 1, 9, 1),
    UI_DESC(0x75, UI_DESC_STOPPED, 7, 1, 9, 0),
    UI_DESC(0x71, UI_DESC_STOPPED, 6, 1, 9, 7),
    UI_DESC(0x71, UI_DESC_STOPPED, 6, 1, 9, 6),
    UI_DESC(0x71, UI_DESC_STOPPED, 6, 1, 9, 5),
    UI_DESC(0x71, UI_DESC_STOPPED, 6, 1, 9, 4),
    { UI_DESC_TEXT, 0x72, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 9, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 0x72, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 9, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 0x72, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 9, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 0x72, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 9, 0.0f, FALSE, 1, 0 },
    { UI_DESC_END },
};

s16 practiceMenu_subMenuTextIds[][4] = {
    {
        7, 8, 9, 10,
    },
    {
        11, 12, 13, 14,
    },
    {
        15, 16, 17, 18,
    },
    {
        19, 20, 21, 22,
    },
    {
        25, 26, 23, 24,
    },
};

UIRecordDescriptor practiceInstruction_uiRecords[] = {
    UI_DESC(0x3E, UI_DESC_PLAYING, 6, UI_NO_PARENT, 11, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 6, 0, 11, 0),
    UI_DESC(0x36, UI_DESC_PLAYING, 6, 0, 11, 4),
    UI_DESC(0x23, UI_DESC_PLAYING, 6, 0, 11, 1),
    UI_DESC(0x33, UI_DESC_STOPPED, 6, 0, 11, 2),
    UI_DESC(0x3F, UI_DESC_STOPPED, 6, 0, 11, 3),
    UI_DESC(0x20, UI_DESC_STOPPED, 6, 5, 11, 0),
    UI_DESC(0x3C, UI_DESC_PLAYING, 6, 0, 11, 5),
    UI_DESC(0x25, UI_DESC_PLAYING, 6, UI_NO_PARENT, 11, 0),
    { UI_DESC_TEXT, 0x30, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 6, UI_NO_PARENT, 11, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 0x31, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 6, 0, 11, 0.0f, FALSE, 1, 2 },
    UI_DESC(0xC, UI_DESC_PLAYING, 6, UI_NO_PARENT, 11, 0),
    UI_DESC(0xB, UI_DESC_STOPPED, 6, 11, 11, 0),
    UI_DESC(0xD, UI_DESC_PLAYING, 6, 11, 11, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 6, 11, 11, 0),
    { UI_DESC_END },
};

u16 practiceInstruction_diagramElements[] = {
    0x0, 0x2A, 0x25, 0x27, 0x2B, 0x2D, 0x28, 0x26,
    0x29, 0x2C,
};

UIRecordDescriptor practiceGoalHud_uiRecords[] = {
    UI_DESC(0x3A, UI_DESC_PLAYING, 7, UI_NO_PARENT, 11, 0),
    UI_DESC(0x38, UI_DESC_PLAYING, 7, 0, 11, 4),
    UI_DESC(0x39, UI_DESC_PLAYING, 7, 0, 11, 3),
    UI_DESC(0x39, UI_DESC_PLAYING, 7, 0, 11, 2),
    UI_DESC(0x39, UI_DESC_PLAYING, 7, 0, 11, 1),
    UI_DESC(0x39, UI_DESC_PLAYING, 7, 0, 11, 0),
    UI_DESC(0x34, UI_DESC_PLAYING, 7, 2, 11, 0),
    UI_DESC(0x34, UI_DESC_PLAYING, 7, 3, 11, 0),
    UI_DESC(0x34, UI_DESC_PLAYING, 7, 4, 11, 0),
    UI_DESC(0x34, UI_DESC_PLAYING, 7, 5, 11, 0),
    UI_DESC(0x3F, UI_DESC_PLAYING, 7, 2, 11, 1),
    UI_DESC(0x3F, UI_DESC_PLAYING, 7, 3, 11, 1),
    UI_DESC(0x3F, UI_DESC_PLAYING, 7, 4, 11, 1),
    UI_DESC(0x3F, UI_DESC_PLAYING, 7, 5, 11, 1),
    UI_DESC(0x20, UI_DESC_STOPPED, 7, 10, 11, 0),
    UI_DESC(0x20, UI_DESC_STOPPED, 7, 11, 11, 0),
    UI_DESC(0x20, UI_DESC_STOPPED, 7, 12, 11, 0),
    UI_DESC(0x20, UI_DESC_STOPPED, 7, 13, 11, 0),
    UI_DESC(0x31, UI_DESC_PLAYING, 7, 2, 11, 0),
    UI_DESC(0x31, UI_DESC_PLAYING, 7, 3, 11, 0),
    UI_DESC(0x31, UI_DESC_PLAYING, 7, 4, 11, 0),
    UI_DESC(0x31, UI_DESC_PLAYING, 7, 5, 11, 0),
    { UI_DESC_END },
};

UIRecordDescriptor practiceCompleteBanner_uiRecords[] = {
    UI_DESC(0x35, UI_DESC_PLAYING, 5, UI_NO_PARENT, 11, 0),
    { UI_DESC_END },
};

UIRecordDescriptor practiceGuidedMessage_uiRecords[] = {
    UI_DESC(0x3E, UI_DESC_PLAYING, 4, UI_NO_PARENT, 11, 0),
    UI_DESC(0x2F, UI_DESC_PLAYING, 4, 0, 11, 0),
    UI_DESC(0x36, UI_DESC_PLAYING, 4, 0, 11, 4),
    UI_DESC(0x3C, UI_DESC_PLAYING, 4, 0, 11, 5),
    { UI_DESC_TEXT, 0x30, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, UI_NO_PARENT, 11, 0.0f, FALSE, 1, 0 },
    { UI_DESC_END },
};

HudEventTiming hudEventTimings[HUD_BANNER_COUNT] = {
    { -1, 0, 0, 0 },
    { LANG_US_JP(187, 181), 45, 10, -70 },
    { US_JP_DEMOS(223, 217, 222, 216), 11, 39, 0 },
    { LANG_US_JP(220, 214), LANG_US_JP(28, 18), 37, -70 },
    { LANG_US_JP(219, 213), 8, 47, -70 },
    { LANG_US_JP(186, 180), 0, 0, -40 },
    { US_JP_DEMOS(222, 216, 221, 215), 9, 46, 0 },
    { LANG_US_JP(218, 212), LANG_US_JP(70, 60), 55, 0 },
    { US_JP_DEMOS(252, 246, 250, 244), 12, 40, 0 },
    { US_JP_DEMOS(247, 241, 245, 239), 7, 48, 0 },
    { US_JP_DEMOS(249, 243, 247, 241), US_JP_DEMO(8, 7, 7), 48, 0 },
    { US_JP_DEMOS(248, 242, 246, 240), LANG_US_JP(31, 28), 27, 0 },
    { US_JP_DEMOS(251, 245, 249, 243), 0, 0, 0 },
    { US_JP_DEMOS(250, 244, 248, 242), 0, 0, 0 },
    { US_JP_DEMOS(254, 248, 252, 246), 0, 0, 0 },
    { LANG_US_JP(156, 150), 0, 0, 0 },
    { US_JP_DEMOS(253, 247, 251, 245), 12, 25, 0 },
    { US_JP_DEMOS(250, 244, 248, 242), 0, 0, 0 },
    { LANG_US_JP(187, 181), 45, 50, 0 },
    { -1, 0, 0, 0 },
    { LANG_US_JP(217, 211), LANG_US_JP(70, 60), 55, 0 },
    { 61, 71, 90, 0 },
#if VERSION >= VERSION_JP // the demos have no banner for a bunt strikeout
    { US_JP(221, 215), US_JP(22, 13), 30, 0 },
#endif
    { LANG_US_JP(216, 210), LANG_US_JP(33, 28), 32, 0 },
    { US_JP_DEMOS(224, 218, 223, 217), 39, 21, 0 },
};

u16 homeRunBannerElements[10] = {
    LANG_US_JP(156, 150), LANG_US_JP(114, 112), LANG_US_JP(115, 113), LANG_US_JP(124, 122), LANG_US_JP(151, 143), LANG_US_JP(153, 147), LANG_US_JP(129, 127), LANG_US_JP(131, 129), LANG_US_JP(152, 144), 0,
};

// The row of hudEventBannerRecords
enum {
    REC_EVENT_BANNER = 0,
};
UIRecordDescriptor hudEventBannerRecords[2] = {
    { 0, US_JP_DEMOS(0xFB, 0xF5, 0xF9, 0xF3), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 }, // REC_EVENT_BANNER
    { UI_DESC_END },
};

// The rows of ballLandingMarkerRecords. Each row is the marker for one kind of popup.
enum {
    REC_BALL_LANDING_PERFECT_PITCH = 0,
    REC_BALL_LANDING_HIT_CONTACT = 1,  // the element is set to 1 or 2 when the hit is shown
    REC_BALL_LANDING_BIG_PLAY = 2,
};
UIRecordDescriptor ballLandingMarkerRecords[] = {
    UI_DESC(0x3, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 2, 0), // REC_BALL_LANDING_PERFECT_PITCH
    UI_DESC(0x1, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 2, 0), // REC_BALL_LANDING_HIT_CONTACT
    UI_DESC(0x0, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 2, 0), // REC_BALL_LANDING_BIG_PLAY
    { UI_DESC_END },
};

// The rows of diamondMiniMapRecords. The runner markers, rows 1 to 4, are not named.
enum {
    REC_MINIMAP_RUNNER_PORTRAIT = 5,  // four rows: the portrait of each runner
    REC_MINIMAP_BASE = 9,             // three rows: the base markers, base 1 first
    REC_MINIMAP_STEAL = 12,           // the steal arrow; its element changes with the steal
    REC_MINIMAP_AUTO_RUN = 13,        // shown when the batting team runs automatically
};
UIRecordDescriptor diamondMiniMapRecords[] = {
    UI_DESC(LANG_US_JP(0xA1, 0x9B), UI_DESC_PLAYING, 8, UI_NO_PARENT, 2, 0),
    { 0, LANG_US_JP(0xA7, 0xA1), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 },
    { 0, LANG_US_JP(0xA7, 0xA1), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 },
    { 0, LANG_US_JP(0xA7, 0xA1), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 },
    { 0, LANG_US_JP(0xA7, 0xA1), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 },
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 1, 1, 0), // REC_MINIMAP_RUNNER_PORTRAIT
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 2, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 3, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 4, 1, 0),
    UI_DESC(LANG_US_JP(0xA3, 0x9D), UI_DESC_HIDDEN, 8, UI_NO_PARENT, 2, 0), // REC_MINIMAP_BASE
    UI_DESC(LANG_US_JP(0xA3, 0x9D), UI_DESC_HIDDEN, 8, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xA3, 0x9D), UI_DESC_HIDDEN, 8, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xA6, 0xA0), UI_DESC_HIDDEN_PLAYING, 6, UI_NO_PARENT, 2, 0), // REC_MINIMAP_STEAL
    UI_DESC(LANG_US_JP(0xA0, 0x9A), UI_DESC_HIDDEN_PLAYING, 6, UI_NO_PARENT, 2, 0), // REC_MINIMAP_AUTO_RUN
    { UI_DESC_END },
};

f32 diamondMiniMapTransform[] = {
    556.0f, 102.0f, 2.29999995f, 2.29999995f, 1.27101526e-37f, 1.60161778e-37f, 1.27100517e-37f, 9.36725424e-38f,
};

// The row of offscreenFielderIndicatorRecords
enum {
    REC_OFFSCREEN_FIELDER = 0,
};
UIRecordDescriptor offscreenFielderIndicatorRecords[] = {
    { 0, US_JP_DEMOS(0x10B, 0x105, 0x109, 0x103), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 9, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 }, // REC_OFFSCREEN_FIELDER
    { UI_DESC_END },
};

UIRecordDescriptor ballStrikeOutHudRecords[] = {
    UI_DESC(US_JP_DEMOS(0x105, 0x0FF, 0x103, 0x0FD), UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0),
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_STRIKE_1
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_STRIKE_2
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_BALL_1
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_BALL_2
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_BALL_3
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_OUT_1
    { 0, US_JP_DEMOS(0x106, 0x100, 0x104, 0x0FE), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_BSO_OUT_2
    { UI_DESC_END },
};

UIRecordDescriptor scoreInningHudRecords[] = {
    UI_DESC(US_JP_DEMOS(0x114, 0x10E, 0x112, 0x10C), UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0),
    UI_DESC(US_JP_DEMOS(0x118, 0x112, 0x116, 0x110), UI_DESC_PLAYING, 6, UI_NO_PARENT, 2, 0),
    UI_DESC(US_JP_DEMOS(0x11A, 0x114, 0x118, 0x112), UI_DESC_PLAYING, 6, UI_NO_PARENT, 2, 0),
    UI_DESC(US_JP_DEMOS(0x115, 0x10F, 0x113, 0x10D), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0), // REC_SCORE_INNING_SUFFIX
    { 0, US_JP_DEMOS(0x117, 0x111, 0x115, 0x10F), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 },
    { 0, 0x1, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 5, 4, 15, 0.0f, FALSE, 1, 1 }, // REC_SCORE_LOGO_TEAM_0
    { 0, 0x1, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 5, 4, 16, 0.0f, FALSE, 1, 0 }, // REC_SCORE_LOGO_TEAM_1
    { 0, US_JP_DEMOS(0x111, 0x10B, 0x10F, 0x109), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_INNING_ONE_DIGIT
    { 0, US_JP_DEMOS(0x111, 0x10B, 0x10F, 0x109), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_INNING_ONES
    { 0, US_JP_DEMOS(0x111, 0x10B, 0x10F, 0x109), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_INNING_TENS
    { 0, US_JP_DEMOS(0x113, 0x10D, 0x111, 0x10B), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_TEAM_0_ONE_DIGIT
    { 0, US_JP_DEMOS(0x113, 0x10D, 0x111, 0x10B), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_TEAM_0_ONES
    { 0, US_JP_DEMOS(0x113, 0x10D, 0x111, 0x10B), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_TEAM_0_TENS
    { 0, US_JP_DEMOS(0x113, 0x10D, 0x111, 0x10B), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_TEAM_1_ONE_DIGIT
    { 0, US_JP_DEMOS(0x113, 0x10D, 0x111, 0x10B), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_TEAM_1_ONES
    { 0, US_JP_DEMOS(0x113, 0x10D, 0x111, 0x10B), { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 1, 0 }, // REC_SCORE_TEAM_1_TENS
    { UI_DESC_END },
};

UIRecordDescriptor starGaugeHudRecords[2][51] = {
    {
        UI_DESC(0x2C, UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0),
        UI_DESC(0x1C, UI_DESC_PLAYING, 7, 0, 2, 0),
        UI_DESC(0x1A, UI_DESC_PLAYING, 7, 0, 2, 2),
        UI_DESC(0x21, UI_DESC_PLAYING, 7, 0, 2, 8), // REC_STAR_GAUGE_FIELDING_STAR_ICON
        UI_DESC(0x21, UI_DESC_PLAYING, 7, 0, 2, 9), // REC_STAR_GAUGE_BATTING_STAR_ICON
        UI_DESC(0x1E, UI_DESC_PLAYING, 7, 0, 2, 12),
        UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 5, 1, 0), // REC_STAR_GAUGE_NEXT_BATTER
        UI_DESC(0x1D, UI_DESC_PLAYING, 7, 0, 2, 15),
        UI_DESC(0x1D, UI_DESC_PLAYING, 7, 0, 2, 14),
        UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 7, 1, 0), // REC_STAR_GAUGE_FIELDING_PITCHER
        UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 8, 1, 0), // REC_STAR_GAUGE_BATTER
        UI_DESC(0x29, UI_DESC_PLAYING, 7, 0, 2, 19),
        UI_DESC(0x2B, UI_DESC_PLAYING, 7, 0, 2, 18),
        UI_DESC(0x23, UI_DESC_PLAYING, 7, 0, 2, 5), // REC_STAR_GAUGE_FIELDING_CLASS
        UI_DESC(0x23, UI_DESC_PLAYING, 7, 0, 2, 4), // REC_STAR_GAUGE_BATTING_CLASS
        UI_DESC(0x25, UI_DESC_STOPPED, 7, 0, 2, 23), // REC_STAR_GAUGE_FIELDING_PORT
        UI_DESC(0x25, UI_DESC_STOPPED, 7, 0, 2, 22), // REC_STAR_GAUGE_BATTING_PORT
        UI_DESC(0x10, UI_DESC_STOPPED, 7, UI_NO_PARENT, 2, 0), // REC_STAR_GAUGE_CHEM_LINKS
        UI_DESC(0x11, UI_DESC_PLAYING, 7, 17, 2, 4),
        UI_DESC(0x12, UI_DESC_PLAYING, 7, 17, 2, 5),
        UI_DESC(0x1F, UI_DESC_PLAYING, 7, 0, 2, 26),
        UI_DESC(0x24, UI_DESC_PLAYING, 7, 0, 2, 28), // REC_STAR_GAUGE_VS_MATCHUP
        UI_DESC(0x26, UI_DESC_PLAYING, 7, 0, 2, 30), // REC_STAR_GAUGE_STAR_CHANCE
        UI_DESC(LANG_US_JP(0x2E, 0x2D), UI_DESC_STOPPED, 7, UI_NO_PARENT, 2, 0),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 14),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 13),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 12),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 11),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 10),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 4),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 3),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 2),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 1),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 0),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 14), // REC_STAR_GAUGE_FIELDING_STARS
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 13),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 12),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 11),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 10),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 4), // REC_STAR_GAUGE_BATTING_STARS
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 3),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 2),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 1),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 0),
        UI_DESC(LANG_US_JP(0x2F, 0x2E), UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0), // REC_STAR_GAUGE_GAIN_BANNER
        UI_DESC(0x16, UI_DESC_STOPPED, 7, 44, 2, 0), // REC_STAR_GAUGE_GAIN_TEXT
        UI_DESC(LANG_US_JP(0x2F, 0x2E), UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0), // REC_STAR_GAUGE_LOSE_BANNER
        UI_DESC(0x16, UI_DESC_STOPPED, 7, 46, 2, 0), // REC_STAR_GAUGE_LOSE_TEXT
        UI_DESC(0x27, UI_DESC_HIDDEN_PLAYING, 7, 0, 2, 33), // REC_STAR_GAUGE_FIELDING_SUPERSTAR
        UI_DESC(0x27, UI_DESC_HIDDEN_PLAYING, 7, 0, 2, 32), // REC_STAR_GAUGE_BATTING_SUPERSTAR
        { UI_DESC_END },
    },
    {
        UI_DESC(0x2C, UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0),
        UI_DESC(0x1B, UI_DESC_PLAYING, 7, 0, 2, 1),
        UI_DESC(0x19, UI_DESC_PLAYING, 7, 0, 2, 3),
        UI_DESC(0x21, UI_DESC_PLAYING, 7, 0, 2, 10), // REC_STAR_GAUGE_FIELDING_STAR_ICON
        UI_DESC(0x21, UI_DESC_PLAYING, 7, 0, 2, 11), // REC_STAR_GAUGE_BATTING_STAR_ICON
        UI_DESC(0x1E, UI_DESC_PLAYING, 7, 0, 2, 13),
        UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 5, 1, 0), // REC_STAR_GAUGE_NEXT_BATTER
        UI_DESC(0x1D, UI_DESC_PLAYING, 7, 0, 2, 17),
        UI_DESC(0x1D, UI_DESC_PLAYING, 7, 0, 2, 16),
        UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 7, 1, 0), // REC_STAR_GAUGE_FIELDING_PITCHER
        UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 7, 8, 1, 0), // REC_STAR_GAUGE_BATTER
        UI_DESC(0x29, UI_DESC_PLAYING, 7, 0, 2, 21),
        UI_DESC(0x2B, UI_DESC_PLAYING, 7, 0, 2, 20),
        UI_DESC(0x23, UI_DESC_PLAYING, 7, 0, 2, 7), // REC_STAR_GAUGE_FIELDING_CLASS
        UI_DESC(0x23, UI_DESC_PLAYING, 7, 0, 2, 6), // REC_STAR_GAUGE_BATTING_CLASS
        UI_DESC(0x25, UI_DESC_STOPPED, 7, 0, 2, 25), // REC_STAR_GAUGE_FIELDING_PORT
        UI_DESC(0x25, UI_DESC_STOPPED, 7, 0, 2, 24), // REC_STAR_GAUGE_BATTING_PORT
        UI_DESC(0x10, UI_DESC_STOPPED, 7, UI_NO_PARENT, 2, 0), // REC_STAR_GAUGE_CHEM_LINKS
        UI_DESC(0x11, UI_DESC_PLAYING, 7, 17, 2, 6),
        UI_DESC(0x12, UI_DESC_PLAYING, 7, 17, 2, 7),
        UI_DESC(0x1F, UI_DESC_PLAYING, 7, 0, 2, 27),
        UI_DESC(0x24, UI_DESC_PLAYING, 7, 0, 2, 29), // REC_STAR_GAUGE_VS_MATCHUP
        UI_DESC(0x26, UI_DESC_PLAYING, 7, 0, 2, 31), // REC_STAR_GAUGE_STAR_CHANCE
        UI_DESC(LANG_US_JP(0x2E, 0x2D), UI_DESC_STOPPED, 7, UI_NO_PARENT, 2, 0),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 19),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 18),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 17),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 16),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 15),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 9),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 8),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 7),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 6),
        UI_DESC(0x17, UI_DESC_PLAYING, 7, 23, 2, 5),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 19), // REC_STAR_GAUGE_FIELDING_STARS
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 18),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 17),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 16),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 15),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 9), // REC_STAR_GAUGE_BATTING_STARS
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 8),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 7),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 6),
        UI_DESC(0x18, UI_DESC_STOPPED, 7, 23, 2, 5),
        UI_DESC(LANG_US_JP(0x2F, 0x2E), UI_DESC_STOPPED, 7, UI_NO_PARENT, 2, 0), // REC_STAR_GAUGE_GAIN_BANNER
        UI_DESC(0x16, UI_DESC_STOPPED, 7, 44, 2, 0), // REC_STAR_GAUGE_GAIN_TEXT
        UI_DESC(LANG_US_JP(0x2F, 0x2E), UI_DESC_HIDDEN, 7, UI_NO_PARENT, 2, 0), // REC_STAR_GAUGE_LOSE_BANNER
        UI_DESC(0x16, UI_DESC_STOPPED, 7, 46, 2, 0), // REC_STAR_GAUGE_LOSE_TEXT
        UI_DESC(0x27, UI_DESC_HIDDEN_PLAYING, 7, 0, 2, 35), // REC_STAR_GAUGE_FIELDING_SUPERSTAR
        UI_DESC(0x27, UI_DESC_HIDDEN_PLAYING, 7, 0, 2, 34), // REC_STAR_GAUGE_BATTING_SUPERSTAR
        { UI_DESC_END },
    },
};

u16 characterClassIconFrames[] = {
    0x0, 0x1, 0x2, 0x3,
};

u16 starGaugeIconFrames[] = {
    0xC, 0x0, 0x6, 0x2, 0x8, 0x4, 0xA, 0x5,
    0xB, 0x3, 0x9, 0x1, 0x7, 0x0,
};

u8 moonShotStarDrainFrames[] = {
    0x11, 0x15, 0x1B, 0x23, 0x2D, 0x0, 0x0, 0x0,
};

UIRecordDescriptor pitchChargeGaugeHudRecords[] = {
    UI_DESC(LANG_US_JP(0x4B, 0x4A), UI_DESC_STOPPED, 8, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x47, 0x46), UI_DESC_PLAYING, 8, 0, 2, 0),
    UI_DESC(LANG_US_JP(0x48, 0x47), UI_DESC_STOPPED, 8, 0, 2, 0), // REC_PITCH_CHARGE_PERFECT
    UI_DESC(LANG_US_JP(0x4A, 0x49), UI_DESC_STOPPED, 8, 0, 2, 0), // REC_PITCH_CHARGE_FILL
    UI_DESC(LANG_US_JP(0x4F, 0x4E), UI_DESC_PLAYING, 8, 0, 2, 0),
    UI_DESC(LANG_US_JP(0x46, 0x45), UI_DESC_PLAYING, 8, 0, 2, 0),
    UI_DESC(LANG_US_JP(0x4D, 0x4C), UI_DESC_STOPPED, 8, 0, 2, 0), // REC_PITCH_CHARGE_BURST
    UI_DESC(LANG_US_JP(0x4C, 0x4B), UI_DESC_PLAYING, 8, 6, 2, 0), // REC_PITCH_CHARGE_BURST_ANIM
    { UI_DESC_END },
};

UIRecordDescriptor chargeGaugeHudRecords[] = {
    UI_DESC(LANG_US_JP(0x4B, 0x4A), UI_DESC_STOPPED, 8, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x47, 0x46), UI_DESC_PLAYING, 8, 0, 2, 0),
    UI_DESC(LANG_US_JP(0x49, 0x48), UI_DESC_PLAYING, 8, 0, 2, 0), // REC_CHARGE_GAUGE_BAR
    UI_DESC(LANG_US_JP(0x4A, 0x49), UI_DESC_STOPPED, 8, 0, 2, 0), // REC_CHARGE_GAUGE_FILL
    UI_DESC(LANG_US_JP(0x4E, 0x4D), UI_DESC_PLAYING, 8, 0, 2, 0),
    UI_DESC(LANG_US_JP(0x46, 0x45), UI_DESC_PLAYING, 8, 0, 2, 0),
    UI_DESC(LANG_US_JP(0x4D, 0x4C), UI_DESC_STOPPED, 8, 0, 2, 0), // REC_CHARGE_GAUGE_BURST
    UI_DESC(LANG_US_JP(0x4C, 0x4B), UI_DESC_PLAYING, 8, 6, 2, 0), // REC_CHARGE_GAUGE_BURST_ANIM
    UI_DESC(LANG_US_JP(0x50, 0x4F), UI_DESC_PLAYING, 8, 0, 2, 0),
    { UI_DESC_END },
    UI_DESC(US_JP_DEMOS(0x108, 0x102, 0x106, 0x100), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    { UI_DESC_END },
};

UIRecordDescriptor onBaseChemLinksRecords[] = {
    UI_DESC(0x10, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0), // REC_CHEM_LINKS_GROUP
    UI_DESC(0x11, UI_DESC_PLAYING, 6, 0, 2, 0), // REC_CHEM_LINKS_THIRD_BASE
    UI_DESC(0x11, UI_DESC_PLAYING, 6, 0, 2, 1), // REC_CHEM_LINKS_SECOND_BASE
    UI_DESC(0x11, UI_DESC_PLAYING, 6, 0, 2, 2), // REC_CHEM_LINKS_FIRST_BASE
    UI_DESC(0x12, UI_DESC_PLAYING, 6, 0, 2, 3),
    { UI_DESC_END },
};

UIRecordDescriptor outsIndicatorRecords[] = {
    { 0, LANG_US_JP(0xD5, 0xCF), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 },
    { 0, LANG_US_JP(0xD4, 0xCE), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 },
    { 0, LANG_US_JP(0xD4, 0xCE), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 6, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 },
    { UI_DESC_END },
};

s16 offScreenCharacterBounds[8] = {
    0, 56, 640, 584, 16, 64, 432, 384,
};

UIRecordDescriptor pauseOptionListRecords[] = {
    UI_DESC(US_JP_DEMO(0xD1, 0xCF, 0xCE), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0),
    UI_DESC(US_JP_DEMO(0xDA, 0xD8, 0xD7), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0), // REC_PAUSE_OPTION_PANEL
    UI_DESC(DEMO_VALUE(0xBD, 0xBE), UI_DESC_STOPPED, 2, 1, 1, 0), // REC_PAUSE_OPTION_LABEL
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1), // REC_PAUSE_OPTION_ROWS
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1),
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1),
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1),
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1),
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1),
    UI_DESC(US_JP_DEMO(0xCE, 0xCD, 0xCC), UI_DESC_HIDDEN, 2, 1, 1, 1),
    { UI_DESC_END },
};

UIRecordDescriptor pauseSubPanelRecords[] = {
    UI_DESC(US_JP_DEMO(0xD1, 0xCF, 0xCE), UI_DESC_PLAYING, 8, UI_NO_PARENT, 1, 0), // REC_PAUSE_SUB_PANEL
    { UI_DESC_END },
};

PauseOptionLayout pauseOptionLayouts[] = {
    { US_JP_DEMO(0xD6, 0xD4, 0xD3), DEMO_VALUE(0xBE, 0xBF), 15, { 2, 1, 0, 0, 0, 0, 0 } },
    { US_JP_DEMO(0xD5, 0xD3, 0xD2), DEMO_VALUE(0xBD, 0xBE), 15, { 3, 2, 1, 0, 0, 0, 0 } },
    { US_JP_DEMO(0xD7, 0xD5, 0xD4), DEMO_VALUE(0xBF, 0xC0), 17, { 4, 3, 2, 1, 0, 0, 0 } },
    { US_JP_DEMO(0xD8, 0xD6, 0xD5), DEMO_VALUE(0xBF, 0xC0), 17, { 5, 4, 3, 2, 1, 0, 0 } },
    { US_JP_DEMO(0xD9, 0xD7, 0xD6), DEMO_VALUE(0xC0, 0xC1), 17, { 6, 5, 4, 3, 2, 1, 0 } },
    { US_JP_DEMO(0xDA, 0xD8, 0xD7), DEMO_VALUE(0xC1, 0xC2), 23, { 7, 6, 5, 4, 3, 2, 1 } },
};

PauseOptionSet pauseOptionSets[] = {
#if VERSION >= VERSION_JP // an exhibition match in the demos has three options
    { 5, 1, { 0, 4, 2, 5, 3, 0, 0 } },
    { 4, 1, { 0, 2, 5, 3, 0, 0, 0 } },
#else
    { 3, 1, { 0, 5, 3, 0, 0, 0, 0 } },
    { 3, 1, { 0, 5, 3, 0, 0, 0, 0 } },
#endif
    { 7, 1, { 0, 30, 29, 4, 2, 5, 3 } },
    { 6, 1, { 0, 30, 29, 2, 5, 3, 0 } },
    { 5, 0, { 11, 8, 14, 12, 3, 0, 0 } },
    { 4, 0, { 11, 8, 12, 3, 0, 0, 0 } },
    { 5, 0, { 11, 8, 15, 12, 3, 0, 0 } },
    { 4, 2, { 14, 6, 12, 3, 0, 0, 0 } },
    { 3, 2, { 6, 12, 3, 0, 0, 0, 0 } },
#if VERSION >= VERSION_JP // the demos have two options less here
    { 6, 0, { 0, 26, 7, 8, 9, 3, 0 } },
#else
    { 4, 0, { 0, 7, 8, 3, 0, 0, 0 } },
#endif
    { 5, 2, { 6, 13, 15, 9, 3, 0, 0 } },
    { 5, 2, { 27, 6, 15, 9, 3, 0, 0 } },
#if VERSION >= VERSION_JP // the demos have two options here, and only they use icon 28
    { 4, 2, { 6, 15, 9, 3, 0, 0, 0 } },
#else
    { 2, 2, { 6, 28, 0, 0, 0, 0, 0 } },
#endif
    { 5, 0, { 0, 7, 8, 17, 3, 0, 0 } },
    { 3, 2, { 16, 17, 3, 0, 0, 0, 0 } },
    { 4, 2, { 6, 15, 17, 3, 0, 0, 0 } },
    { 4, 0, { 0, 7, 8, 18, 0, 0, 0 } },
    { 4, 1, { 0, 7, 8, 3, 0, 0, 0 } },
    { 3, 2, { 6, 15, 3, 0, 0, 0, 0 } },
};

u8 pauseOptionExitFrames[][7] = {
    { 6, 10, 0, 0, 0, 0, 0 },
    { 6, 8, 10, 0, 0, 0, 0 },
    { 6, 8, 10, 12, 0, 0, 0 },
    { 6, 8, 10, 12, 14, 0, 0 },
    { 6, 8, 10, 12, 14, 17, 0 },
    { 6, 8, 10, 12, 14, 17, 23 },
};

UIRecordDescriptor pausePageIndicatorRecords[] = {
    UI_DESC(0xC, UI_DESC_STOPPED, 5, UI_NO_PARENT, 19, 0), // REC_PAUSE_PAGE_FADE
    UI_DESC(0xB, UI_DESC_STOPPED, 5, 0, 19, 0), // REC_PAUSE_PAGE_DOTS
    { UI_DESC_END },
};

u16 pausePageIndicatorFrames[][3] = {
    {
        0x1, 0x0, 0x2,
    },
    {
        0x3, 0x0, 0x4,
    },
};

UIRecordDescriptor pauseControlsMenuRecords[] = {
    UI_DESC(0x1, UI_DESC_PLAYING, 5, UI_NO_PARENT, 1, 0),
    UI_DESC(DEMO_VALUE(0x15, 0x16), UI_DESC_PLAYING, 5, 0, 1, 0),
    UI_DESC(EU_VALUE(0x11E, US_JP_DEMO(0x11D, 0x119, 0x118)), UI_DESC_PLAYING, 5, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0x115, US_JP_DEMO(0x114, 0x110, 0x10F)), UI_DESC_PLAYING, 5, 2, 1, 1),
    UI_DESC(EU_VALUE(0x11D, US_JP_DEMO(0x11C, 0x118, 0x117)), UI_DESC_STOPPED, 5, 2, 1, 1), // REC_PAUSE_CONTROLS_PORT_TEAM_0
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 3, 1, 3), // REC_PAUSE_CONTROLS_OPTION_TEAM_0
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 3, 1, 2),
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 3, 1, 1),
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 3, 1, 0),
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 3, 1, 3), // REC_PAUSE_CONTROLS_TOGGLE_TEAM_0
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 3, 1, 2),
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 3, 1, 1),
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 3, 1, 0),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 3, 1, 3),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 3, 1, 2),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 3, 1, 1),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 3, 1, 0),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 13, 1, 1),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 14, 1, 1),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 15, 1, 1),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 16, 1, 1),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 13, 1, 0),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 14, 1, 0),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 15, 1, 0),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 16, 1, 0),
    UI_DESC(EU_VALUE(0x113, US_JP_DEMO(0x112, 0x10E, 0x10D)), UI_DESC_PLAYING, 5, 2, 1, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 5, 25, 1, 0), // REC_PAUSE_CONTROLS_CAPTAIN_TEAM_0
    UI_DESC(EU_VALUE(0x115, US_JP_DEMO(0x114, 0x110, 0x10F)), UI_DESC_PLAYING, 5, 2, 1, 0),
    UI_DESC(EU_VALUE(0x11D, US_JP_DEMO(0x11C, 0x118, 0x117)), UI_DESC_STOPPED, 5, 2, 1, 0), // REC_PAUSE_CONTROLS_PORT_TEAM_1
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 27, 1, 3), // REC_PAUSE_CONTROLS_OPTION_TEAM_1
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 27, 1, 2),
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 27, 1, 1),
    UI_DESC(EU_VALUE(0x114, US_JP_DEMO(0x113, 0x10F, 0x10E)), UI_DESC_STOPPED, 5, 27, 1, 0),
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 27, 1, 3), // REC_PAUSE_CONTROLS_TOGGLE_TEAM_1
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 27, 1, 2),
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 27, 1, 1),
    UI_DESC(EU_VALUE(0x116, US_JP_DEMO(0x115, 0x111, 0x110)), UI_DESC_STOPPED, 5, 27, 1, 0),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 27, 1, 3),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 27, 1, 2),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 27, 1, 1),
    UI_DESC(EU_VALUE(0x11A, US_JP_DEMO(0x119, 0x115, 0x114)), UI_DESC_STOPPED, 5, 27, 1, 0),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 37, 1, 1),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 38, 1, 1),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 39, 1, 1),
    UI_DESC(EU_VALUE(0x118, US_JP_DEMO(0x117, 0x113, 0x112)), UI_DESC_PLAYING, 5, 40, 1, 1),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 37, 1, 0),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 38, 1, 0),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 39, 1, 0),
    UI_DESC(EU_VALUE(0x119, US_JP_DEMO(0x118, 0x114, 0x113)), UI_DESC_PLAYING, 5, 40, 1, 0),
    UI_DESC(EU_VALUE(0x113, US_JP_DEMO(0x112, 0x10E, 0x10D)), UI_DESC_PLAYING, 5, 2, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 5, 49, 1, 0), // REC_PAUSE_CONTROLS_CAPTAIN_TEAM_1
    { UI_DESC_END },
};

u16 controlOptionLabelFrames[8] = {
    0x1, 0x0, 0x1, 0xE, 0x1, 0xE, 0x3, 0x2,
};

// The row of starChanceHudRecords
enum {
    REC_STAR_CHANCE_BANNER = 0,
};
UIRecordDescriptor starChanceHudRecords[] = {
    UI_DESC(LANG_US_JP(0x35, 0x34), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0), // REC_STAR_CHANCE_BANNER
    { UI_DESC_END },
};

UIRecordDescriptor starChanceVsHudRecords[] = {
    UI_DESC(LANG_US_JP(0x9F, 0x99), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    { UI_DESC_END },
};

// The rows of scoutMissionIntroDescriptors. Rows 0, 1 and 3 are not named.
enum {
    REC_SCOUT_INTRO_MISSION_NAME = 2,  // the mission name, its frame from scoutMissionBannerFrames
};
// The rows of scoutMissionStartDescriptors. Rows 0 and 1 are not named.
enum {
    REC_SCOUT_START_MISSION_NAME = 2,  // the mission name, its frame from scoutMissionBannerFrames
};
// The rows of scoutMissionBannerDescriptors. Rows 0 and 1 are not named.
enum {
    REC_SCOUT_BANNER_MISSION_NAME = 2,  // the mission name, its frame from scoutMissionBannerFrames
};
// The row of scoutMissionCountdownDescriptors.
enum {
    REC_SCOUT_COUNTDOWN_MESSAGE = 0,  // the message; its element changes when the mission failed
};
UIRecordDescriptor scoutMissionIntroDescriptors[] = {
    UI_DESC(LANG_US_JP(0x5B, 0x59), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x5C, 0x5A), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x65, 0x63), UI_DESC_STOPPED, 4, 1, 2, 0), // REC_SCOUT_INTRO_MISSION_NAME
    UI_DESC(LANG_US_JP(0x65, 0x63), UI_DESC_STOPPED, 4, 1, 2, 1),
    { UI_DESC_END },
};

u16 scoutMissionBannerFrames[] = {
    0x0, 0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6,
    0x7, 0x8, 0x9, 0xA, 0xB, 0x0,
};

struct {
    UIRecordDescriptor records[2];
    u8 tail[28];
} scoutMissionCountdownDescriptors = {
    {
        { 0x0, LANG_US_JP(0x59, 0x57), { 0.0f, 0.0f }, 0xFFFFFFFF, 0x0, 0x4, UI_NO_PARENT, 0x2, 0.0f, 0, 1, 0 }, // REC_SCOUT_COUNTDOWN_MESSAGE
        { UI_DESC_END },
    },
    { 0x6, 0xFF, 0xFF, 0xFF, 0xFF, 0x1, 0x2, 0xFF, 0xFF, 0xFF, 0x5, 0x6, 0x7, 0xFF, 0xFF, 0x0, 0x1, 0x2, 0x3, 0xFF, 0x4, 0x5, 0x6, 0x7, 0x8, 0x0, 0x0, 0x0 },
};

UIRecordDescriptor scoutMissionStartDescriptors[] = {
    UI_DESC(LANG_US_JP(0x5D, 0x5B), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x5E, 0x5C), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x65, 0x63), UI_DESC_STOPPED, 4, 1, 2, 0), // REC_SCOUT_START_MISSION_NAME
    { UI_DESC_END },
};

UIRecordDescriptor scoutMissionBannerDescriptors[] = {
    UI_DESC(LANG_US_JP(0x66, 0x64), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x67, 0x65), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x65, 0x63), UI_DESC_STOPPED, 5, 1, 2, 0), // REC_SCOUT_BANNER_MISSION_NAME
    { UI_DESC_END },
};

// The rows of scoutMissionProgressDescriptors. Each player shown has a block of six rows: its portrait, then
// five slots, which are not named. Row 0 is not named either.
enum {
    REC_SCOUT_PROGRESS_PANEL = 1,       // frame: the number of players shown, less one
    REC_SCOUT_PROGRESS_ROW_0 = 2,       // one row for each player shown, the parent of its block
    REC_SCOUT_PROGRESS_ROW_1 = 3,
    REC_SCOUT_PROGRESS_ROW_2 = 4,
    REC_SCOUT_PROGRESS_ROW_3 = 5,
    REC_SCOUT_PROGRESS_PORTRAIT_0 = 6,  // the portrait of each player shown, its frame the tracker index
    REC_SCOUT_PROGRESS_PORTRAIT_1 = 12,
    REC_SCOUT_PROGRESS_PORTRAIT_2 = 18,
    REC_SCOUT_PROGRESS_PORTRAIT_3 = 24,
};
// The demos put this scene on another layer.
#define SCOUT_PROGRESS_LAYER DEMO_VALUE(4, 3)
UIRecordDescriptor scoutMissionProgressDescriptors[] = {
    UI_DESC(LANG_US_JP(0x60, 0x5E), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x62, 0x60), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, UI_NO_PARENT, 2, 0), // REC_SCOUT_PROGRESS_PANEL
    UI_DESC(LANG_US_JP(0x61, 0x5F), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 1, 2, 3), // REC_SCOUT_PROGRESS_ROW_0
    UI_DESC(LANG_US_JP(0x61, 0x5F), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 1, 2, 2), // REC_SCOUT_PROGRESS_ROW_1
    UI_DESC(LANG_US_JP(0x61, 0x5F), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 1, 2, 1), // REC_SCOUT_PROGRESS_ROW_2
    UI_DESC(LANG_US_JP(0x61, 0x5F), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 1, 2, 0), // REC_SCOUT_PROGRESS_ROW_3
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 2, 1, 0), // REC_SCOUT_PROGRESS_PORTRAIT_0
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 2, 2, 5),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 2, 2, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 2, 2, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 2, 2, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 2, 2, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 3, 1, 0), // REC_SCOUT_PROGRESS_PORTRAIT_1
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 3, 2, 5),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 3, 2, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 3, 2, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 3, 2, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 3, 2, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 4, 1, 0), // REC_SCOUT_PROGRESS_PORTRAIT_2
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 4, 2, 5),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 4, 2, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 4, 2, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 4, 2, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 4, 2, 1),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 5, 1, 0), // REC_SCOUT_PROGRESS_PORTRAIT_3
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 5, 2, 5),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 5, 2, 4),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 5, 2, 3),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 5, 2, 2),
    UI_DESC(LANG_US_JP(0x5F, 0x5D), UI_DESC_STOPPED, SCOUT_PROGRESS_LAYER, 5, 2, 1),
    { UI_DESC_END },
};

u8 scoutMissionProgressRowBases[] = {
    REC_SCOUT_PROGRESS_PORTRAIT_0, REC_SCOUT_PROGRESS_PORTRAIT_1, REC_SCOUT_PROGRESS_PORTRAIT_2, REC_SCOUT_PROGRESS_PORTRAIT_3,
};

// The rows of teamLogosHudRecords
enum {
    REC_TEAM_LOGOS_TEAM_0 = 3,  // the team logos, from g_GameLogic.logo
    REC_TEAM_LOGOS_TEAM_1 = 4,
};
UIRecordDescriptor teamLogosHudRecords[] = {
    UI_DESC(LANG_US_JP(0xB7, 0xB1), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xB3, 0xAD), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xB4, 0xAE), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(0x0, UI_DESC_STOPPED, 5, 1, 15, 0), // REC_TEAM_LOGOS_TEAM_0
    UI_DESC(0x0, UI_DESC_STOPPED, 5, 2, 16, 0), // REC_TEAM_LOGOS_TEAM_1
    UI_DESC(LANG_US_JP(0xB5, 0xAF), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xB6, 0xB0), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    { UI_DESC_END },
};

// The rows of endOfGameRecords
enum {
    REC_END_GAME_WINNER_TEXT = 1,           // the winner text; its element depends on the winner
    REC_END_GAME_WINNER_SUBTEXT = 2,        // the line under the winner text
    REC_END_GAME_LOGO_TEAM_0 = 3,           // three rows: the team logo
    REC_END_GAME_LOGO_TEAM_1 = 6,           // three rows: the team logo
    REC_END_GAME_TIE_SIGN = 9,              // the sign between the scores; the tie element when the totals are equal
    REC_END_GAME_SCORE_TEAM_0_TENS = 10,    // g_Scores.scores[0]: hidden under ten
    REC_END_GAME_SCORE_TEAM_0_ONES = 11,    // g_Scores.scores[0]: the digit, or the ones from ten on
    REC_END_GAME_SCORE_TEAM_1_TENS = 12,    // g_Scores.scores[1]: the digit, or the tens from ten on
    REC_END_GAME_SCORE_TEAM_1_ONES = 13,    // g_Scores.scores[1]: hidden under ten
};
UIRecordDescriptor endOfGameRecords[] = {
    UI_DESC(US_JP_DEMOS(0xE1, 0xDB, 0xE0, 0xDA), UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(US_JP_DEMOS(0xEC, 0xE6, 0xEA, 0xE4), UI_DESC_PLAYING, 5, 0, 2, 3), // REC_END_GAME_WINNER_TEXT
    UI_DESC(US_JP_DEMOS(0xED, 0xE7, 0xEB, 0xE5), UI_DESC_PLAYING, 5, 0, 2, 2), // REC_END_GAME_WINNER_SUBTEXT
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 1, 15, 0), // REC_END_GAME_LOGO_TEAM_0
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 1, 15, 1),
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 1, 15, 2),
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 2, 16, 0), // REC_END_GAME_LOGO_TEAM_1
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 2, 16, 1),
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 2, 16, 2),
    UI_DESC(US_JP_DEMOS(0xE5, 0xDF, 0xE3, 0xDD), UI_DESC_PLAYING, 5, 0, 2, 6), // REC_END_GAME_TIE_SIGN
    UI_DESC(US_JP_DEMOS(0xEB, 0xE5, 0xE9, 0xE3), UI_DESC_PLAYING, 5, 0, 2, 8), // REC_END_GAME_SCORE_TEAM_0_TENS
    UI_DESC(US_JP_DEMOS(0xEB, 0xE5, 0xE9, 0xE3), UI_DESC_PLAYING, 5, 0, 2, 7), // REC_END_GAME_SCORE_TEAM_0_ONES
    UI_DESC(US_JP_DEMOS(0xEB, 0xE5, 0xE9, 0xE3), UI_DESC_PLAYING, 5, 0, 2, 5), // REC_END_GAME_SCORE_TEAM_1_TENS
    UI_DESC(US_JP_DEMOS(0xEB, 0xE5, 0xE9, 0xE3), UI_DESC_PLAYING, 5, 0, 2, 4), // REC_END_GAME_SCORE_TEAM_1_ONES
    UI_DESC(US_JP_DEMOS(0xE7, 0xE1, 0xE5, 0xDF), UI_DESC_PLAYING, 5, 0, 2, 9),
    UI_DESC(LANG_US_JP(0xB9, 0xB3), UI_DESC_PLAYING, 5, 0, 2, 0),
    UI_DESC(LANG_US_JP(0xB9, 0xB3), UI_DESC_PLAYING, 5, 0, 2, 1),
#if VERSION >= VERSION_JP // the demos do not have this record
    UI_DESC(US_JP(0xE2, 0xDC), UI_DESC_PLAYING, 5, 0, 2, 10),
#endif
    { UI_DESC_END },
};

// The rows of rbiScoreUpdateRecords
enum {
    REC_RBI_LOGO_TEAM_0 = 2,           // the team logos, from g_GameLogic.logo
    REC_RBI_LOGO_TEAM_1 = 3,
    REC_RBI_TEAM_0_ONE_DIGIT = 4,      // g_Scores.scores[0] under ten
    REC_RBI_TEAM_0_TENS = 5,           // from ten on: the tens digit
    REC_RBI_TEAM_0_ONES = 6,           // from ten on: the ones digit
    REC_RBI_TEAM_1_ONE_DIGIT = 7,      // g_Scores.scores[1] under ten
    REC_RBI_TEAM_1_TENS = 8,           // from ten on: the tens digit
    REC_RBI_TEAM_1_ONES = 9,           // from ten on: the ones digit
};
UIRecordDescriptor rbiScoreUpdateRecords[] = {
    UI_DESC(US_JP_DEMOS(0xF5, 0xEF, 0xF3, 0xED), UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(US_JP_DEMOS(0xF3, 0xED, 0xF1, 0xEB), UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 1, 15, 1), // REC_RBI_LOGO_TEAM_0
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 1, 16, 0), // REC_RBI_LOGO_TEAM_1
    UI_DESC(US_JP_DEMOS(0xF4, 0xEE, 0xF2, 0xEC), UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0), // REC_RBI_TEAM_0_ONE_DIGIT
    UI_DESC(US_JP_DEMOS(0xF4, 0xEE, 0xF2, 0xEC), UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0), // REC_RBI_TEAM_0_TENS
    UI_DESC(US_JP_DEMOS(0xF4, 0xEE, 0xF2, 0xEC), UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0), // REC_RBI_TEAM_0_ONES
    UI_DESC(US_JP_DEMOS(0xF4, 0xEE, 0xF2, 0xEC), UI_DESC_STOPPED, 5, UI_NO_PARENT, 2, 0), // REC_RBI_TEAM_1_ONE_DIGIT
    UI_DESC(US_JP_DEMOS(0xF4, 0xEE, 0xF2, 0xEC), UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0), // REC_RBI_TEAM_1_TENS
    UI_DESC(US_JP_DEMOS(0xF4, 0xEE, 0xF2, 0xEC), UI_DESC_HIDDEN, 5, UI_NO_PARENT, 2, 0), // REC_RBI_TEAM_1_ONES
    { UI_DESC_END },
};

// The rows of homeRunScoreTickerRecords. Each team has a shown score and a target score, three digit rows each.
enum {
    REC_HR_TICKER_LOGO_TEAM_0 = 1,  // the team logos, from g_GameLogic.logo
    REC_HR_TICKER_LOGO_TEAM_1 = 2,
    REC_HR_TICKER_TARGET = 5,       // six rows: the target digits of team 0, then team 1
    REC_HR_TICKER_SHOWN = 11,       // six rows: the shown digits of team 0, then team 1
};
UIRecordDescriptor homeRunScoreTickerRecords[18] = {
    UI_DESC(0xE, UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 0, 15, 1), // REC_HR_TICKER_LOGO_TEAM_0
    UI_DESC(0x1, UI_DESC_STOPPED, 5, 0, 16, 0), // REC_HR_TICKER_LOGO_TEAM_1
    UI_DESC(0xD, UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(0xF, UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0),
    UI_DESC(0xC, UI_DESC_HIDDEN, 5, 4, 2, 5), // REC_HR_TICKER_TARGET
    UI_DESC(0xC, UI_DESC_HIDDEN, 5, 4, 2, 3),
    UI_DESC(0xC, UI_DESC_HIDDEN, 5, 4, 2, 4),
    UI_DESC(0xC, UI_DESC_HIDDEN, 5, 4, 2, 2),
    UI_DESC(0xC, UI_DESC_HIDDEN, 5, 4, 2, 1),
    UI_DESC(0xC, UI_DESC_HIDDEN, 5, 4, 2, 0),
    UI_DESC(0xC, UI_DESC_PLAYING, 5, 4, 2, 5), // REC_HR_TICKER_SHOWN
    UI_DESC(0xC, UI_DESC_PLAYING, 5, 4, 2, 3),
    UI_DESC(0xC, UI_DESC_PLAYING, 5, 4, 2, 4),
    UI_DESC(0xC, UI_DESC_PLAYING, 5, 4, 2, 2),
    UI_DESC(0xC, UI_DESC_PLAYING, 5, 4, 2, 1),
    UI_DESC(0xC, UI_DESC_PLAYING, 5, 4, 2, 0),
    { UI_DESC_END },
};

// The rows of scoreboardRecords. Each team has nine inning rows, then its runs and its hits.
enum {
    REC_SCOREBOARD_BOARD = 0,            // the board; its element depends on the number of innings
    REC_SCOREBOARD_LOGO_TEAM_0 = 4,      // the team logos, from g_GameLogic.logo
    REC_SCOREBOARD_LOGO_TEAM_1 = 5,
    REC_SCOREBOARD_TEAM_0_COLUMNS = 6,   // eleven rows for team 0: nine innings, then runs and hits
    REC_SCOREBOARD_TEAM_0_RUNS = 15,
    REC_SCOREBOARD_TEAM_0_HITS = 16,
    REC_SCOREBOARD_TEAM_1_COLUMNS = 17,  // eleven rows for team 1, as for team 0
    REC_SCOREBOARD_TEAM_1_RUNS = 26,
    REC_SCOREBOARD_TEAM_1_HITS = 27,
};
UIRecordDescriptor scoreboardRecords[29] = {
    UI_DESC(LANG_US_JP(0xC6, 0xC0), UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0), // REC_SCOREBOARD_BOARD
    UI_DESC(LANG_US_JP(0xC1, 0xBB), UI_DESC_PLAYING, 7, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0xD2, 0xCC), UI_DESC_PLAYING, 6, 1, 2, 15),
    UI_DESC(LANG_US_JP(0xD2, 0xCC), UI_DESC_PLAYING, 6, 1, 2, 14),
    UI_DESC(0x0, UI_DESC_STOPPED, 6, 2, 15, 0), // REC_SCOREBOARD_LOGO_TEAM_0
    UI_DESC(0x0, UI_DESC_STOPPED, 6, 3, 16, 0), // REC_SCOREBOARD_LOGO_TEAM_1
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 13), // REC_SCOREBOARD_TEAM_0_COLUMNS
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 12),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 11),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 10),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 9),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 8), // REC_SCOREBOARD_TEAM_0_RUNS
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 7), // REC_SCOREBOARD_TEAM_0_HITS
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 6), // REC_SCOREBOARD_TEAM_1_COLUMNS
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 5),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 4),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 3),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 2),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0),
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 1), // REC_SCOREBOARD_TEAM_1_RUNS
    UI_DESC(LANG_US_JP(0xC3, 0xBD), UI_DESC_HIDDEN_PLAYING, 6, 1, 2, 0), // REC_SCOREBOARD_TEAM_1_HITS
    { UI_DESC_END },
};

u16 scoreboardOneDigitElements[2] = {LANG_US_JP(0xC2, 0xBC), LANG_US_JP(0xC3, 0xBD)};

u8 scoreboardColumnCloseFrames[12] = {
    0x5, 0x7, 0xB, 0x9, 0xD, 0x11, 0xF, 0x13, 0x15, 0x17, 0x19, 0x0,
};

u8 wideScoreboardAnchorSubs[24] = {
    0x17, 0x15, 0x14, 0x13, 0x12, 0x11, 0x10, 0xF,
    0xE, 0xD, 0xC, 0xB, 0x16, 0xA, 0x9, 0x8,
    0x7, 0x6, 0x5, 0x4, 0x3, 0x2, 0x1, 0x0,
};

// The rows of upcomingBattersHudRecords. Rows 0, 2, 3 and 4 are not named.
enum {
    REC_UPCOMING_BATTERS_STADIUM = 1,   // the stadium picture, its frame from g_d_GameSettings.StadiumID
    REC_UPCOMING_BATTERS_PORTRAIT = 5,  // three rows: the portrait of each of the next three batters
};
UIRecordDescriptor upcomingBattersHudRecords[] = {
    UI_DESC(LANG_US_JP(0x3E, 0x3D), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(0xB, UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0), // REC_UPCOMING_BATTERS_STADIUM
    UI_DESC(LANG_US_JP(0x40, 0x3F), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x42, 0x41), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(LANG_US_JP(0x43, 0x42), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 4, 2, 1, 0), // REC_UPCOMING_BATTERS_PORTRAIT: three rows, 5 to 7
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 4, 3, 1, 0),
    UI_DESC(DEMO_VALUE(0x82, 0x83), UI_DESC_STOPPED, 4, 4, 1, 0),
    { UI_DESC_END },
};

u16 upcomingBattersStadiumElements[] = {
    LANG_US_JP(0x41, 0x40), LANG_US_JP(0x42, 0x41), LANG_US_JP(0x41, 0x40), LANG_US_JP(0x42, 0x41), LANG_US_JP(0x41, 0x40), LANG_US_JP(0x42, 0x41),
};

UIRecordDescriptor replayPendingHudRecords[] = {
    { 0, LANG_US_JP(0xB1, 0xAB), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 },
    { UI_DESC_END },
};

// The rows of replayHudRecords. Row 1 is not named.
enum {
    REC_REPLAY_BANNER = 0,  // the replay text; row 1 shows from frame 75 of this row
};
UIRecordDescriptor replayHudRecords[] = {
    { 0, LANG_US_JP(0xB0, 0xAA), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_PLAYING, 5, UI_NO_PARENT, 2, 0.0f, FALSE, 0, 0 }, // REC_REPLAY_BANNER
    UI_DESC(LANG_US_JP(0xB2, 0xAC), UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 2, 0),
    { UI_DESC_END },
};

// The row of championshipHudRecords
enum {
    REC_CHAMPIONSHIP_BANNER = 0,
};
UIRecordDescriptor championshipHudRecords[] = {
    UI_DESC(LANG_US_JP(0x6D, 0x6B), UI_DESC_PLAYING, 4, UI_NO_PARENT, 2, 0), // REC_CHAMPIONSHIP_BANNER
    { UI_DESC_END },
};

u8 teamLogoElements[][2] = {
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
    {
        0x0, 0x1,
    },
};


// The diamond minimap node: four per-base slots (base index + 10 * phase) on
// top of the usual frame counters.
typedef struct MiniMapScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 frameCount;
    /*0x1A*/ u16 phase;
    /*0x1C*/ u16 slots[4];
} MiniMapScene;

// The home-run score ticker node: the two team scores as currently drawn, and
// the two they are counting up to.
typedef struct HudDigitScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 frameCount;
    /*0x1A*/ u16 settled;
    /*0x1C*/ u16 counts[4]; // [0..1] shown, [2..3] target
} HudDigitScene;

#define SHOWN(scene, t) ((scene)->counts[(t)])
#define TARGET(scene, t) ((scene)->counts[2 + (t)])

#define REC_PREV(scene, i) ((UIRecord*)(&graphicsRelatedArray[(scene)->firstHandle + (i)])[-1].object)
#define REC_PREV_AT(scene, i, off) ((UIRecord*)(&graphicsRelatedArray[(scene)->firstHandle + (i) + (off)])[-1].object)

static inline BOOL hudRecordFinished(UIRecord* rec) {
    return rec->animResult == UI_ANIM_ENDED ? TRUE : FALSE;
}

// .text:0x00096CA4 size:0x4A0 mapped:0x806D5D38
void inGameEventBanner_init(void) {
    int stadiumID;
    HudScene* scene = (HudScene*)currentDrawingItem;
    int elementIndex;
    s16 ourScore;
    s16 theirScore;
    int nearLead;

    if (g_HudEventQueue.currentEvent == HUD_BANNER_GAME_END && g_MatchHudState[MATCH_HUD_SCORE_POPUP] != 0) {
        return;
    }
    scene->eventId = g_HudEventQueue.currentEvent;
    elementIndex = hudEventTimings[scene->eventId].elementIndex;
    if (g_d_GameSettings.minigamesEnabled == 0 && (elementIndex == LANG_US_JP(0xBB, 0xB5) || elementIndex == US_JP_DEMOS(0xFD, 0xF7, 0xFB, 0xF5))) {
        if (++g_MatchHudState[MATCH_HUD_OUT_BANNERS] == 2) {
            scene->eventId = HUD_BANNER_DOUBLE_PLAY;
        }
        if (g_MatchHudState[MATCH_HUD_OUT_BANNERS] == 3) {
            scene->eventId = HUD_BANNER_TRIPLE_PLAY;
        }
        elementIndex = hudEventTimings[scene->eventId].elementIndex;
    }
    switch (g_HudEventQueue.currentEvent) {
    case HUD_BANNER_OUT:
        playSoundEffect(SFX_HUD_OUT);
        break;
    case HUD_BANNER_SAFE:
        playSoundEffect(SFX_HUD_SAFE);
        break;
    case HUD_BANNER_SIDE_OVER:
        playSoundEffect(SFX_HUD_SIDE_OVER);
        break;
    case HUD_BANNER_STRIKE:
        playSoundEffect(SFX_HUD_STRIKE);
        break;
    case HUD_BANNER_BALL:
        playSoundEffect(SFX_HUD_BALL);
        break;
    case HUD_BANNER_WALK:
        playSoundEffect(SFX_HUD_WALK);
        break;
    case HUD_BANNER_HIT_BY_PITCH:
        playSoundEffect(SFX_HUD_HIT_BY_PITCH);
        break;
    case HUD_BANNER_GAME_START:
        playSoundEffect(SFX_HUD_GAME_START);
        break;
    case 18:
        playSoundEffect(SFX_HUD_OUT);
        break;
    case HUD_BANNER_PAUSED:
        playSoundEffect(SFX_HUD_PAUSED);
        break;
    case HUD_BANNER_GAME_END:
    case HUD_BANNER_MERCY_END:
        playSoundEffect(SFX_HUD_GAME_END);
        break;
    case HUD_BANNER_FOUL:
        playSoundEffect(SFX_HUD_FOUL);
        break;
    case HUD_BANNER_FAIR:
        playSoundEffect(SFX_HUD_FAIR);
        break;
    case HUD_BANNER_INFIELD_FLY:
        playSoundEffect(SFX_HUD_INFIELD_FLY);
        break;
    case HUD_BANNER_TOY_FIELD_NEXT_TURN:
#if VERSION >= VERSION_JP // the demos play the sound with music off too
        if (audioFileDescriptors.enableMusic == 1)
#endif
        {
            SND_VOICEID voice;

            stadiumID = g_d_GameSettings.StadiumID;
            voice = sndFXStartEx(stadiumHazardSoundIDBases[stadiumID] + TOY_FIELD_SOUND_NEXT_TURN,
                                 g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                                     ? toyFieldHazardSoundMix[0x32]
                                     : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + 0x32],
                                 SOUND_PAN_CENTER, 0);
            sndFXCtrl(voice, 0x5B,
                      g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                          ? toyFieldHazardSoundMix[0x33]
                          : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + 0x33]);
        }
        break;
    case HUD_BANNER_STRIKEOUT:
        playSoundEffect(SFX_HUD_STRIKE);
        break;
#if VERSION >= VERSION_JP // the demos have no banner for a bunt strikeout
    case HUD_BANNER_BUNT_STRIKEOUT:
        playSoundEffect(SFX_HUD_FOUL);
        break;
#endif
    }
    hudEventBannerRecords[0].elementIndex = elementIndex;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD && scene->eventId == HUD_BANNER_HOME_RUN) {
        nearLead = 0;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            hudEventBannerRecords[0].elementIndex =
                homeRunBannerElements[g_RunningLogic.nOffensivePlayersAtStartOfPlay - 1];
        } else {
            ourScore = g_Scores.battingTeamScoreAtStartOfPlay;
            theirScore = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
            if (ourScore < theirScore && ourScore + g_RunningLogic.nOffensivePlayersAtStartOfPlay > theirScore) {
                nearLead = 1;
            }
            if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 &&
                ourScore + g_RunningLogic.nOffensivePlayersAtStartOfPlay > theirScore) {
                if (nearLead) {
                    if (g_RunningLogic.nOffensivePlayersAtStartOfPlay == 4) {
                        hudEventBannerRecords[0].elementIndex = homeRunBannerElements[8];
                    } else {
                        hudEventBannerRecords[0].elementIndex = homeRunBannerElements[7];
                    }
                } else {
                    hudEventBannerRecords[0].elementIndex = homeRunBannerElements[6];
                }
            } else if (nearLead) {
                if (g_RunningLogic.nOffensivePlayersAtStartOfPlay == 4) {
                    hudEventBannerRecords[0].elementIndex = homeRunBannerElements[5];
                } else {
                    hudEventBannerRecords[0].elementIndex = homeRunBannerElements[4];
                }
            } else {
                hudEventBannerRecords[0].elementIndex =
                    homeRunBannerElements[g_RunningLogic.nOffensivePlayersAtStartOfPlay - 1];
            }
        }
    }
    if (scene->eventId == HUD_BANNER_TOY_FIELD_NEXT_TURN) {
        hudEventBannerRecords[0].tag = 0xE;
    } else {
        hudEventBannerRecords[0].tag = 2;
    }
    addGraphicsElementToScene((DrawingSceneStruct*)scene, hudEventBannerRecords);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        UI_RECORD(scene, REC_EVENT_BANNER)->pos.y = hudEventTimings[scene->eventId].yOffset;
    }
    scene->frameCount = 0;
    scene->holdFrames = 0;
    scene->phase = EVENT_BANNER_PHASE_PLAYING_IN;
    currentDrawingItem->func = inGameEventBanner_update;
}

// .text:0x0009698C size:0x318 mapped:0x806D5A20
void inGameEventBanner_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (scene->frameCount < 0xFFFE) {
        scene->frameCount++;
    } else {
        scene->frameCount = 0xFFFF;
    }
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_Stats.replayInd != 0) {
        goto remove;
    }
    if (scene->eventId == HUD_BANNER_HOME_RUN) {
        if (UI_RECORD(scene, REC_EVENT_BANNER)->animResult == UI_ANIM_ENDED) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                insertSceneTask(toyFieldHud_runsScoredBannerInit, 2);
            }
            goto remove;
        }
        if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT &&
            g_GameLogic.gameStatus != GAME_STATUS_DEFAULT && g_GameLogic.gameStatus != GAME_STATUS_HOMERUN_LAP) {
            goto remove;
        }
    } else if (scene->phase == EVENT_BANNER_PHASE_PLAYING_OUT) {
        if (UI_RECORD(scene, REC_EVENT_BANNER)->animResult == UI_ANIM_ENDED ||
            g_GameLogic.hudElementLoadingInd != 0) {
            goto remove;
        }
        if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT &&
            g_GameLogic.gameStatus != GAME_STATUS_DEFAULT) {
            goto remove;
        }
    } else if (scene->phase == EVENT_BANNER_PHASE_HOLD) {
        if (g_GameLogic.hudElementLoadingInd != 0 ||
            (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT &&
            g_GameLogic.gameStatus != GAME_STATUS_DEFAULT)) {
            goto remove;
        }
    }
    if (scene->phase == EVENT_BANNER_PHASE_PLAYING_IN) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_EVENT_BANNER)->frame) >= (u32)hudEventTimings[scene->eventId].frameThreshold) {
            scene->phase = EVENT_BANNER_PHASE_HOLD;
            UI_RECORD(scene, REC_EVENT_BANNER)->playMode = UI_PLAY_STOP;
        }
    } else if (scene->phase == EVENT_BANNER_PHASE_HOLD) {
        if (g_HudEventQueue.queue[0] != 0 || (g_d_GameSettings.exhibitionMatchInd == 0 && g_MatchHudState[MATCH_HUD_SCOUT_RESULT] != 0)) {
            UI_RECORD(scene, REC_EVENT_BANNER)->playMode = UI_PLAY_FORWARD;
            scene->phase = EVENT_BANNER_PHASE_PLAYING_OUT;
        } else {
            if (scene->holdFrames < 0xFFFE) {
                scene->holdFrames++;
            } else {
                scene->holdFrames = 0xFFFF;
            }
            if (scene->holdFrames >= hudEventTimings[scene->eventId].holdFrames) {
                UI_RECORD(scene, REC_EVENT_BANNER)->playMode = UI_PLAY_FORWARD;
                scene->phase = EVENT_BANNER_PHASE_PLAYING_OUT;
            }
        }
    }
#if VERSION >= VERSION_JP // the demos have no banner for a bunt strikeout
    if (scene->eventId == HUD_BANNER_STRIKEOUT || scene->eventId == HUD_BANNER_BUNT_STRIKEOUT) {
#else
    if (scene->eventId == HUD_BANNER_STRIKEOUT) {
#endif
        if (scene->frameCount == 0x23) {
            playSoundEffect(SFX_HUD_OUT);
        }
    }
    return;
// The exits above share this block. Moving the checks into an inline helper changes the code.
remove:
    g_HudEventQueue.currentEvent = HUD_BANNER_NONE;
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x00096914 size:0x78 mapped:0x806D59A8
void toyfield_hud_turns_diamondMap(void) {
    if (g_MatchHudState[MATCH_HUD_MINI_MAP_SHOWN] == 0 && g_GameLogic.hudElementLoadingInd != 0) {
        insertSceneTask(drawDiamondMiniMap_init, 2);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            insertSceneTask(toyFieldHud_turnCounterInit, 2);
        }
    }
}

// MiniMapScene.slots[] for the Toy Field diamond. A slot holds the base a runner is at (1 to 3, or
// BASE_HOME_SCORING). TOY_MINIMAP_SLOT_REACHED is added once that runner has reached its target base, so
// slot % TOY_MINIMAP_SLOT_REACHED gives the base again.
typedef enum _TOY_MINIMAP_SLOT {
    TOY_MINIMAP_SLOT_EMPTY = 9, // no runner was on this base at the start of the play
    TOY_MINIMAP_SLOT_REACHED = 10,
} TOY_MINIMAP_SLOT;

// .text:0x0009669C size:0x278 mapped:0x806D5730
void drawDiamondMiniMap_init(void) {
    MiniMapScene* scene = (MiniMapScene*)currentDrawingItem;
    int i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        addGraphicsElementToScene((DrawingSceneStruct*)scene, toyFieldBasesMiniMapRecords);
        for (i = 1; i < 4; i++) {
            if ((&g_Minigame.toyField_runnerOnHome)[i] != 0) {
                UI_RECORD_AT(scene, REC_TOY_MINIMAP_BASE, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, REC_TOY_MINIMAP_BASE, i)->playMode = UI_PLAY_STOP;
                scene->slots[i] = i;
            } else {
                scene->slots[i] = TOY_MINIMAP_SLOT_EMPTY;
            }
            UI_RECORD_AT(scene, REC_TOY_MINIMAP_BASE, i)->frame = UI_FRAME(i - 1);
        }
        if (g_Minigame.toyField_basesLoadedTurns != 0) {
            UI_RECORD(scene, 5)->flags |= UI_FLAG_VISIBLE;
        }
    } else {
        addGraphicsElementToScene((DrawingSceneStruct*)scene, diamondMiniMapRecords);
        for (i = 9; i < 12; i++) {
            UI_RECORD(scene, i)->frame = UI_FRAME(i - 9);
        }
        for (i = 0; i < 4; i++) {
            if (g_Runners[i].charID >= 0) {
                UI_RECORD_AT(scene, REC_MINIMAP_RUNNER_PORTRAIT, i)->frame = UI_FRAME(g_Runners[i].charID);
            }
        }
    }
    g_MatchHudState[MATCH_HUD_MINI_MAP_SHOWN] = 1;
    scene->frameCount = 0;
    scene->phase = 0;
    scene->slots[0] = 0;
    currentDrawingItem->func = drawDiamondMiniMap_ongoing;
}

// .text:0x000959BC size:0xCE0 mapped:0x806D4A50
static inline void setMiniMapAlpha(MiniMapScene* scene, int alpha) {
    s32 i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        for (i = 1; i < 6; i++) {
            UI_RECORD(scene, i)->rgba = (UI_RECORD(scene, i)->rgba & ~0xFF) | alpha;
        }
    } else {
        for (i = 1; i < 14; i++) {
            UI_RECORD(scene, i)->rgba = (UI_RECORD(scene, i)->rgba & ~0xFF) | alpha;
        }
    }
}

void drawDiamondMiniMap_ongoing(void) {
    MiniMapScene* scene = (MiniMapScene*)currentDrawingItem;
    int bit;
    int i;
    int j;
    int phase;
    int alpha;
    BOOL anyReady;

    if (scene->frameCount < 0xFFFE) {
        scene->frameCount++;
    } else {
        scene->frameCount = 0xFFFF;
    }
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.tutorialState == TUTORIAL_STATE_LOADING ||
            g_Practice.completionMenuActive != 0) {
            goto remove;
        }
    }
    if (scene->phase != 0) {
        if (scene->phase < 0xFFFE) {
            scene->phase++;
        } else {
            scene->phase = 0xFFFF;
        }
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        if (g_Minigame.framesSincePanelHit == 1) {
            anyReady = FALSE;
            for (i = 0; i < 4; i++) {
                if ((&g_Minigame.toyField_runnerBase0)[i] > i) {
                    anyReady = TRUE;
                }
            }
            if (anyReady) {
                scene->phase = 1;
            }
        }
        if (scene->phase != 0) {
            for (i = 0; i < 4; i++) {
                UI_RECORD_AT(scene, REC_TOY_MINIMAP_BASE, i)->flags &= ~UI_FLAG_VISIBLE;
            }
            phase = (scene->phase - 1) % 45;
            // In the records below, % NUM_BASES maps home plate (4) to 0, the first base record.
            if (phase == 0) {

                for (i = 0; i < 4; i++) {
                    int state = scene->slots[i] % TOY_MINIMAP_SLOT_REACHED;

                    if (state == BASE_HOME_SCORING) {
                        scene->slots[i] = TOY_MINIMAP_SLOT_REACHED + BASE_HOME_SCORING;
                    } else if (state < (&g_Minigame.toyField_runnerBase0)[i]) {
                        scene->slots[i]++;
                        UI_RECORD(scene, scene->slots[i] % TOY_MINIMAP_SLOT_REACHED % NUM_BASES
                            + 1)->flags |= UI_FLAG_VISIBLE;
                    } else if (state > 0 && state < BASE_HOME_SCORING && state == (&g_Minigame.toyField_runnerBase0)[i]) {
                        UI_RECORD(scene, state % NUM_BASES + 1)->flags |= UI_FLAG_VISIBLE;
                        if (scene->slots[i] < TOY_MINIMAP_SLOT_REACHED) {
                            scene->slots[i] += TOY_MINIMAP_SLOT_REACHED;
                        }
                    }
                }
            }
            for (i = 0; i < 4; i++) {
                u16 slot = scene->slots[i];
                bit = slot % TOY_MINIMAP_SLOT_REACHED % NUM_BASES + 1;


                if (slot <= (&g_Minigame.toyField_runnerBase0)[i]) {
                    if (bit == 1) {
                        UI_RECORD(scene, bit)->flags |= UI_FLAG_VISIBLE;
                    } else if (phase <= 15 || phase > 30) {
                        UI_RECORD(scene, bit)->flags |= UI_FLAG_VISIBLE;
                    }
                    g_Minigame._1925 |= 1 << (bit - 1);
                } else if (slot >= TOY_MINIMAP_SLOT_REACHED) {
                    g_Minigame._1925 |= 1 << (bit - 1);
                    UI_RECORD(scene, bit)->flags |= UI_FLAG_VISIBLE;
                }
            }
        }
    } else {
        for (i = 0; i < 3; i++) {
            UI_RECORD_AT(scene, REC_MINIMAP_BASE, i)->flags &= ~UI_FLAG_VISIBLE;
        }
        for (i = 0; i < 4; i++) {
            InMemRunnerType* runner = &g_Runners[i];
            int idx = i + 1;
            int base;

            if (!(runner->runnerStatus == RUNNER_STATUS_ON_FIELD && g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING)) {
                UI_RECORD(scene, idx)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                if (i == 0) {
                    int sinceHit = g_Ball.framesSinceHit;

                    if (sinceHit >= 1) {
                        if (runner->runnerStatus == RUNNER_STATUS_ON_FIELD ||
                            runner->runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
                            if (sinceHit < 16) {
                                UI_RECORD(scene, idx)->rgba = (UI_RECORD(scene, idx)->rgba & ~0xFF) | (sinceHit << 4);
                            } else {
                                UI_RECORD(scene, idx)->rgba = (UI_RECORD(scene, idx)->rgba & ~0xFF) | 0xFF;
                            }
                        }
                    } else {
                        UI_RECORD(scene, idx)->flags &= ~UI_FLAG_VISIBLE;
                        continue;
                    }
                } else {
                    UI_RECORD(scene, idx)->rgba = (UI_RECORD(scene, idx)->rgba & ~0xFF) | 0xFF;
                }
                UI_RECORD(scene, idx)->flags |= UI_FLAG_VISIBLE;
                {
                    f32 mapX = diamondMiniMapTransform[2] * runner->position.x;
                    f32 mapY = diamondMiniMapTransform[3] * -runner->position.z;

                    mapX += diamondMiniMapTransform[0];
                    mapY += diamondMiniMapTransform[1];
                    UI_RECORD(scene, idx)->pos.x = mapX;
                    UI_RECORD(scene, idx)->pos.y = mapY;
                }
                base = runner->currentBase;
                if (base >= BASE_FIRST && base <= BASE_THIRD) {
                    REC_PREV_AT(scene, 9, base)->flags |= UI_FLAG_VISIBLE;
                }
            }
        }
        UI_RECORD(scene, REC_MINIMAP_STEAL)->flags &= ~UI_FLAG_VISIBLE;
        if (g_GameLogic.sceneID == SCENE_ID_AT_BAT) {
            for (i = 1; i < 4; i++) {
                if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE && g_Runners[i].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                    UI_RECORD(scene, REC_MINIMAP_STEAL)->flags |= UI_FLAG_VISIBLE;
                    for (j = i; j < 4; j++) {
                        if (g_Runners[j].stealingStatus == STEALING_STATUS_PERFECT_STEAL) {
                            break;
                        }
                    }
                    if (j < 4) {
                        UI_RECORD(scene, REC_MINIMAP_STEAL)->elementIndex = LANG_US_JP(0xA2, 0x9C);
                    } else {
                        UI_RECORD(scene, REC_MINIMAP_STEAL)->elementIndex = LANG_US_JP(0xA6, 0xA0);
                    }
                    break;
                }
            }
        }
        UI_RECORD(scene, REC_MINIMAP_AUTO_RUN)->flags &= ~UI_FLAG_VISIBLE;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE &&
            g_GameLogic.teamIsCPU[g_GameLogic.teamBatting] == 0 &&
            g_GameLogic.autoRunningInd[g_GameLogic.battingTeamIsHome] != 0) {
            UI_RECORD(scene, REC_MINIMAP_AUTO_RUN)->flags |= UI_FLAG_VISIBLE;
        }
    }
    if (scene->frameCount <= 0x10) {
        alpha = scene->frameCount << 4;
        if (alpha > 0xFF) {
            alpha = 0xFF;
        }
        setMiniMapAlpha(scene, alpha);
    }
    if (pauseControl.isPaused != 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        alpha = 0xF0 - (pauseControl.counter << 4);
        if (alpha <= 0) {
            goto remove;
        }
        setMiniMapAlpha(scene, alpha);
    }
    if (g_GameLogic.hudHiddenBetweenPlays != 0 || g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION ||
        g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME || g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
        goto remove;
    }
    return;
// The exits above share this block. Moving the checks into an inline helper changes the code.
remove:
    g_MatchHudState[MATCH_HUD_MINI_MAP_SHOWN] = 0;
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x00095970 size:0x4C mapped:0x806D4A04
void offscreenFielderIndicator_init(void) {
    addGraphicsElementToScene(currentDrawingItem, offscreenFielderIndicatorRecords);
    currentDrawingItem->func = offscreenFielderIndicator_update;
}

// .text:0x00095620 size:0x350 mapped:0x806D46B4
void offscreenFielderIndicator_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    s16 selected;
    InMemFielder* fielder;
    int x;
    int y;
    f32 screenX;
    f32 screenY;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING ||
            g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING ||
            g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING ||
            g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_FIELDING) {
            if (g_Practice.frames_sincePracticeCompleted != 0) {
                UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
                return;
            }
        } else {
            UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
            return;
        }
    }
    if (g_Stats.replayInd != 0) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else if (g_GameLogic.sceneID == SCENE_ID_AT_BAT) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else if (g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] != 0) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else if (g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] != 0 &&
               g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] != 0) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else if (g_FieldingLogic.secondaryFielderActiveInd != 0) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else if ((selected = g_FieldingLogic.selectedFielder) < 0) {
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        fielder = &g_Fielders[selected];
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->flags |= UI_FLAG_VISIBLE;
        screenY = -2.0f - fielder->actionYOffset;
        projectWorldToScreen(&x, &y, FALSE, fielder->pos.x, screenY, fielder->pos.z);
        screenX = x;
        screenY = y;
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->pos.x = screenX;
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->pos.y = screenY;
        UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->rgba = (UI_RECORD(scene, REC_OFFSCREEN_FIELDER)->rgba & 0xFF) | 0xFFFFFF00;
    }
}

// .text:0x000955CC size:0x54 mapped:0x806D4660
void HUD_initStarChance(void) {
    addGraphicsElementToScene(currentDrawingItem, starChanceHudRecords);
    playSoundEffect(SFX_HUD_STAR_CHANCE);
    currentDrawingItem->func = HUD_ongoingStarChance;
}

// .text:0x00095568 size:0x64 mapped:0x806D45FC
void HUD_ongoingStarChance(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || UI_RECORD(scene, REC_STAR_CHANCE_BANNER)->animResult == UI_ANIM_ENDED) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x0009551C size:0x4C mapped:0x806D45B0
void starChanceVsHud_init(void) {
    addGraphicsElementToScene(currentDrawingItem, starChanceVsHudRecords);
    currentDrawingItem->func = starChanceVsHud_update;
}

// .text:0x000954C4 size:0x58 mapped:0x806D4558
void starChanceVsHud_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_STAR_CHANCE_VS) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

// .text:0x000953FC size:0xC8 mapped:0x806D4490
void scoutMissionIntro_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, scoutMissionIntroDescriptors);
    UI_RECORD(scene, REC_SCOUT_INTRO_MISSION_NAME)->frame = UI_FRAME(scoutMissionBannerFrames[scoutState.scoutMissionID]);
    UI_RECORD(scene, 3)->frame = UI_FRAME(scoutMissionBannerFrames[scoutState.scoutMissionID]);
    g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 0;
    g_MatchHudState[MATCH_HUD_SCOUT_MISSION] = 0;
    currentDrawingItem->func = scoutMissionIntro_update;
}

// .text:0x0009538C size:0x70 mapped:0x806D4420
void scoutMissionIntro_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_STAR_CHANCE_VS) {
        insertSceneTask(scoutMissionBanner_init, 2);
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

// .text:0x000952DC size:0xB0 mapped:0x806D4370
void scoutMissionCountdown_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

#if VERSION >= VERSION_JP // the demos do not check for a second countdown
    if (g_MatchHudState[MATCH_HUD_SCOUT_COUNTDOWN_SHOWN] != 0) {
        removeCurrentDrawingItem();
    } else {
#else
    {
#endif
        addGraphicsElementToScene((DrawingSceneStruct*)scene, scoutMissionCountdownDescriptors.records);
        if (scoutState.scoutResult == SCOUT_RESULT_FAILED) {
            UI_RECORD(scene, REC_SCOUT_COUNTDOWN_MESSAGE)->elementIndex = LANG_US_JP(0x5A, 0x58);
        }
#if VERSION >= VERSION_JP // the demos do not check for a second countdown
        g_MatchHudState[MATCH_HUD_SCOUT_COUNTDOWN_SHOWN] = 1;
#endif
        currentDrawingItem->func = scoutMissionCountdown_update;
    }
}

// .text:0x000951B4 size:0x128 mapped:0x806D4248
void scoutMissionCountdown_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        if (g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP) {
            UI_RECORD(scene, REC_SCOUT_COUNTDOWN_MESSAGE)->playMode = UI_PLAY_FORWARD;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP) {
            return;
        }
    } else {
        if (g_HudEventQueue.currentEvent == HUD_BANNER_NONE || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
            UI_RECORD(scene, REC_SCOUT_COUNTDOWN_MESSAGE)->playMode = UI_PLAY_FORWARD;
        }
        if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && scoutState.scoutCountdown != 0 &&
            (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL)) {
            return;
        }
    }
    g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 0;
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x00095124 size:0x90 mapped:0x806D41B8
void scoutMissionStart_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, scoutMissionStartDescriptors);
    UI_RECORD(scene, REC_SCOUT_START_MISSION_NAME)->frame = UI_FRAME(scoutMissionBannerFrames[scoutState.scoutMissionID]);
    currentDrawingItem->func = scoutMissionStart_update;
}

// .text:0x00095098 size:0x8C mapped:0x806D412C
void scoutMissionStart_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || UI_RECORD(scene, 0)->animResult == UI_ANIM_ENDED) {
        insertSceneTask(scoutMissionBanner_init, 2);
        g_MatchHudState[MATCH_HUD_SCOUT_MISSION] = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x00095000 size:0x98 mapped:0x806D4094
void scoutMissionBanner_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, scoutMissionBannerDescriptors);
    UI_RECORD(scene, REC_SCOUT_BANNER_MISSION_NAME)->frame = UI_FRAME(scoutMissionBannerFrames[scoutState.scoutMissionID]);
    scene->missionId = scoutState.scoutMissionID;
    currentDrawingItem->func = scoutMissionBanner_update;
}

// .text:0x00094E68 size:0x198 mapped:0x806D3EFC
void scoutMissionBanner_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (!(g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 ||
          (scene->missionId != scoutState.scoutMissionID && scoutState.scoutResult != SCOUT_RESULT_SUCCEEDED) ||
          g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION ||
          (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION && scoutState.scoutResult != SCOUT_RESULT_PENDING) ||
          (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT && scoutState.scoutResult == SCOUT_RESULT_SUCCEEDED))) {
        if (g_Stats.replayInd != 0) {
            UI_RECORD(scene, 0)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 1)->flags &= ~UI_FLAG_VISIBLE;
        } else if (g_GameLogic.gameStatus <= GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            UI_RECORD(scene, 0)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 1)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD(scene, 0)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 1)->flags &= ~UI_FLAG_VISIBLE;
        }
    } else {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x00094BC4 size:0x2A4 mapped:0x806D3C58
void scoutMissionProgress_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    int i;
    int k;
    int shown;
    int achieved;

    if (g_MatchHudState[MATCH_HUD_SCOUT_RESULT] != 0) {
        scene->openReason = SCOUT_PROGRESS_REASON_MISSION_SUCCESS;
    } else if (g_GameLogic.gameStatus == GAME_STATUS_STAR_CHANCE_VS) {
        scene->openReason = SCOUT_PROGRESS_REASON_STAR_CHANCE_VS;
    } else {
        scene->openReason = SCOUT_PROGRESS_REASON_MATCH;
    }
    addGraphicsElementToScene((DrawingSceneStruct*)scene, scoutMissionProgressDescriptors);
    for (i = 0, shown = 0; i < PLAYERS_PER_TEAM; i++) {
        if (scoutState.entries[i].active != 0) {
            int base = scoutMissionProgressRowBases[shown];

            UI_RECORD(scene, base)->frame = UI_FRAME(scoutState.entries[i].trackerIdx);
            for (k = 0; k < 5; k++) {
                int slot = base + k + 1;

                if (k >= scoutState.entries[i].max) {
                    UI_RECORD(scene, slot)->flags &= ~UI_FLAG_VISIBLE;
                } else {
                    UI_RECORD(scene, slot)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, slot)->playMode = UI_PLAY_STOP;
                    UI_RECORD(scene, slot)->frame = 0;
                    achieved = *(const s8*)&scoutState.entries[i].achieved;
                    if (k < achieved) {
                        UI_RECORD(scene, slot)->frame = UI_FRAME(LANG_US_JP(1, 60));
                    } else if (k < scoutState.entries[i].amount + achieved) {
                        if (scene->openReason == SCOUT_PROGRESS_REASON_MISSION_SUCCESS) {
                            UI_RECORD(scene, slot)->frame = UI_FRAME(40);
                        } else {
                            UI_RECORD(scene, slot)->frame = UI_FRAME(LANG_US_JP(60, 1));
                        }
                        UI_RECORD(scene, slot)->playMode = UI_PLAY_FORWARD;
                    }
                }
            }
            shown++;
        }
    }
    if (shown < 0) {
        removeCurrentDrawingItem();
    } else {
        UI_RECORD(scene, REC_SCOUT_PROGRESS_PANEL)->frame = UI_FRAME(shown - 1);
        scene->rowCount = shown;
        currentDrawingItem->func = scoutMissionProgress_update;
    }
}

// .text:0x0009497C size:0x248 mapped:0x806D3A10
void scoutMissionProgress_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    int i;
    int k;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0) {
        if (g_HudEventQueue.currentEvent == HUD_BANNER_NONE || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, REC_SCOUT_PROGRESS_ROW_0)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, REC_SCOUT_PROGRESS_ROW_1)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, REC_SCOUT_PROGRESS_ROW_2)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, REC_SCOUT_PROGRESS_ROW_3)->playMode = UI_PLAY_FORWARD;
        }
        if (scene->openReason == SCOUT_PROGRESS_REASON_MISSION_SUCCESS) {
            if (g_MatchHudState[MATCH_HUD_SCOUT_RESULT] == 0) {
                goto remove;
            }
        } else if (scene->openReason != SCOUT_PROGRESS_REASON_MATCH) {
            if (g_GameLogic.gameStatus != GAME_STATUS_STAR_CHANCE_VS) {
                goto remove;
            }
        } else if (g_MatchHudState[MATCH_HUD_SCOUT_MISSION] == 0) {
            goto remove;
        }
        if (scene->openReason != SCOUT_PROGRESS_REASON_MISSION_SUCCESS) {
            for (i = 0; i < scene->rowCount; i++) {
                for (k = 1; k <= 5; k++) {
                    if (UI_FRAME_NUMBER(graphicsRelatedArray[scoutMissionProgressRowBases[i] + k + scene->firstHandle].object->frame) > 40) {
                        graphicsRelatedArray[scoutMissionProgressRowBases[i] + k + scene->firstHandle].object->frame = UI_FRAME(LANG_US_JP(60, 1));
                    }
                }
            }
        }
        return;
    }
// The exits above share this block. Moving the checks into an inline helper changes the code.
remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x00094930 size:0x4C mapped:0x806D39C4
void championshipHud_init(void) {
    addGraphicsElementToScene(currentDrawingItem, championshipHudRecords);
    currentDrawingItem->func = championshipHud_update;
}

// .text:0x000948B8 size:0x78 mapped:0x806D394C
void championshipHud_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_CHAMPIONSHIP ||
        UI_RECORD(scene, REC_CHAMPIONSHIP_BANNER)->animResult == UI_ANIM_ENDED) {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

static inline int teamIconFrame(int team) {
    return g_GameLogic.teamPort[team] + g_GameLogic.teamIsCPU[team] * TEAM_PORT_ICON_CPU_FRAME_OFFSET;
}

// .text:0x00094760 size:0x158 mapped:0x806D37F4
void teamLogosHud_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, teamLogosHudRecords);
    UI_RECORD(scene, REC_TEAM_LOGOS_TEAM_0)->elementIndex = teamLogoElements[g_GameLogic.logo[0].captain][0];
    UI_RECORD(scene, REC_TEAM_LOGOS_TEAM_1)->elementIndex = teamLogoElements[g_GameLogic.logo[1].captain][0];
    UI_RECORD(scene, REC_TEAM_LOGOS_TEAM_0)->frame = UI_FRAME(g_GameLogic.logo[0].variationID);
    UI_RECORD(scene, REC_TEAM_LOGOS_TEAM_1)->frame = UI_FRAME(g_GameLogic.logo[1].variationID);
    overrideUIPartTexture(scene, 5, 1, 0x25, teamIconFrame(g_GameLogic.homeTeamInd));
    overrideUIPartTexture(scene, 6, 1, 0x25, teamIconFrame(g_GameLogic.homeTeamInd ^ 1));
    currentDrawingItem->func = teamLogosHud_update;
}

// .text:0x00094708 size:0x58 mapped:0x806D379C
void teamLogosHud_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatusStep > 9) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

// .text:0x00094194 size:0x574 mapped:0x806D3228
void endOfGameHud_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    int i;
    int score;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, endOfGameRecords);
    if (g_Scores.scores[0].total == g_Scores.scores[1].total) {
        UI_RECORD(scene, REC_END_GAME_TIE_SIGN)->elementIndex = US_JP_DEMOS(0xE6, 0xE0, 0xE4, 0xDE);
    }
#if VERSION >= VERSION_JP // the demos lack this record
    if (g_GameLogic.winType != WIN_TYPE_5 && g_GameLogic.winType != WIN_TYPE_6) {
        UI_RECORD(scene, 17)->flags &= ~UI_FLAG_VISIBLE;
    }
#endif
    for (i = 0; i < 3; i++) {
        UI_RECORD_AT(scene, REC_END_GAME_LOGO_TEAM_0, i)->elementIndex = teamLogoElements[g_GameLogic.logo[0].captain][1];
        UI_RECORD_AT(scene, REC_END_GAME_LOGO_TEAM_1, i)->elementIndex = teamLogoElements[g_GameLogic.logo[1].captain][1];
        UI_RECORD_AT(scene, REC_END_GAME_LOGO_TEAM_0, i)->frame = UI_FRAME(g_GameLogic.logo[0].variationID);
        UI_RECORD_AT(scene, REC_END_GAME_LOGO_TEAM_1, i)->frame = UI_FRAME(g_GameLogic.logo[1].variationID);
    }

    if (g_Scores.scores[0].total < 10) {
        UI_RECORD(scene, REC_END_GAME_SCORE_TEAM_0_TENS)->flags &= ~UI_FLAG_VISIBLE;
        overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_0_ONES, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), g_Scores.scores[0].total);
    } else {
        score = g_Scores.scores[0].total;
        if (score > HUD_SCORE_MAX) {
            score = HUD_SCORE_MAX;
        }
        overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_0_TENS, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score / 10);
        overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_0_ONES, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score % 10);
    }

    if (g_Scores.scores[1].total < 10) {
        if (g_GameLogic.winType == WIN_TYPE_3 || g_GameLogic.winType == WIN_TYPE_6) {
            overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_1_TENS, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), g_Scores.scores[1].total);
            overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_1_ONES, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), 10);
        } else {
            overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_1_TENS, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), g_Scores.scores[1].total);
            UI_RECORD(scene, REC_END_GAME_SCORE_TEAM_1_ONES)->flags &= ~UI_FLAG_VISIBLE;
        }
    } else {
        score = g_Scores.scores[1].total;
        if (score > HUD_SCORE_MAX) {
            score = HUD_SCORE_MAX;
        }
        overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_1_TENS, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score / 10);
        overrideUIPartTexture(scene, REC_END_GAME_SCORE_TEAM_1_ONES, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score % 10);
    }

    if (g_Scores.winnerCd == 0) {
        UI_RECORD(scene, REC_END_GAME_WINNER_TEXT)->elementIndex = US_JP_DEMOS(0xEC, 0xE6, 0xEA, 0xE4);
        UI_RECORD(scene, REC_END_GAME_WINNER_SUBTEXT)->elementIndex = US_JP_DEMOS(0xE9, 0xE3, 0xE7, 0xE1);
        UI_RECORD(scene, 15)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 4)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 5)->flags |= UI_FLAG_VISIBLE;
    } else if (g_Scores.winnerCd == 1) {
        UI_RECORD(scene, REC_END_GAME_WINNER_TEXT)->elementIndex = US_JP_DEMOS(0xE8, 0xE2, 0xE6, 0xE0);
        UI_RECORD(scene, REC_END_GAME_WINNER_SUBTEXT)->elementIndex = US_JP_DEMOS(0xED, 0xE7, 0xEB, 0xE5);
        UI_RECORD(scene, 16)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 7)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, 8)->flags |= UI_FLAG_VISIBLE;
    } else {
        for (i = REC_END_GAME_SCORE_TEAM_0_TENS; i < REC_END_GAME_SCORE_TEAM_1_ONES + 1; i++) {
            UI_RECORD(scene, i)->elementIndex = US_JP_DEMOS(0xEA, 0xE4, 0xE8, 0xE2);
        }
        UI_RECORD(scene, REC_END_GAME_WINNER_TEXT)->elementIndex = US_JP_DEMOS(0xE3, 0xDD, 0xE1, 0xDB);
        UI_RECORD(scene, REC_END_GAME_WINNER_SUBTEXT)->elementIndex = US_JP_DEMOS(0xE4, 0xDE, 0xE2, 0xDC);
        UI_RECORD(scene, 14)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 15)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, 16)->flags &= ~UI_FLAG_VISIBLE;
    }
    currentDrawingItem->func = endOfGameHud_update;
}

// .text:0x0009413C size:0x58 mapped:0x806D31D0
void endOfGameHud_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_END_OF_GAME) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

// .text:0x00093D5C size:0x3E0 mapped:0x806D2DF0
void graphics_ShowScoreUpdateOnRBI_initial(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, rbiScoreUpdateRecords);
    UI_RECORD(scene, REC_RBI_LOGO_TEAM_0)->elementIndex = teamLogoElements[g_GameLogic.logo[0].captain][1];
    UI_RECORD(scene, REC_RBI_LOGO_TEAM_1)->elementIndex = teamLogoElements[g_GameLogic.logo[1].captain][1];
    UI_RECORD(scene, REC_RBI_LOGO_TEAM_0)->frame = UI_FRAME(g_GameLogic.logo[0].variationID);
    UI_RECORD(scene, REC_RBI_LOGO_TEAM_1)->frame = UI_FRAME(g_GameLogic.logo[1].variationID);
    UI_RECORD(scene, REC_RBI_TEAM_0_ONE_DIGIT)->frame = UI_FRAME(0);
    UI_RECORD(scene, REC_RBI_TEAM_0_TENS)->frame = UI_FRAME(1);
    UI_RECORD(scene, REC_RBI_TEAM_0_ONES)->frame = UI_FRAME(2);
    UI_RECORD(scene, REC_RBI_TEAM_1_ONE_DIGIT)->frame = UI_FRAME(3);
    UI_RECORD(scene, REC_RBI_TEAM_1_TENS)->frame = UI_FRAME(4);
    UI_RECORD(scene, REC_RBI_TEAM_1_ONES)->frame = UI_FRAME(5);

    updateRBIScoreDigits(scene);
    g_MatchHudState[MATCH_HUD_SCORE_POPUP] = 1;
    scene->frameCount = 0;
    currentDrawingItem->func = graphics_ShowScoreUpdateOnRBI_ongoing;
}

// .text:0x00093960 size:0x3FC mapped:0x806D29F4
void graphics_ShowScoreUpdateOnRBI_ongoing(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_SCORE_POPUP] == 2) {
        g_MatchHudState[MATCH_HUD_SCORE_POPUP] = 1;
        scene->frameCount = 0;
    }
    if (scene->frameCount < 0xFFFE) {
        scene->frameCount++;
    } else {
        scene->frameCount = 0xFFFF;
    }
    if (!(g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION && g_GameLogic.gameStatusStep == 9) ||
        (g_GameLogic.gameStatus == GAME_STATUS_END_OF_GAME && g_GameLogic.gameStatusStep == 4) ||
        (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE && (g_GameLogic.gameStatusStep == 0xA || g_GameLogic.gameStatusStep == 0xB)) ||
        ((g_HudEventQueue.currentEvent == HUD_BANNER_GROUND_RULE_DOUBLE || g_HudEventQueue.currentEvent == HUD_BANNER_BALL_DEAD) && scene->frameCount > 30) ||
        g_GameLogic.gameStatus == GAME_STATUS_TRANSITION || g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_TO_MINIGAME_START ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && scene->frameCount > 90))) {
        updateRBIScoreDigits(scene);
    } else {
        g_MatchHudState[MATCH_HUD_SCORE_POPUP] = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// .text:0x00093688 size:0x2D8 mapped:0x806D271C
void updateRBIScoreDigits(HudScene* scene) {
    int score;

    if (g_Scores.scores[0].total >= 10) {
        score = g_Scores.scores[0].total;
        if (score >= HUD_SCORE_MAX) {
            score = HUD_SCORE_MAX;
        }
        UI_RECORD(scene, REC_RBI_TEAM_0_ONE_DIGIT)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_0_TENS)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_0_ONES)->flags |= UI_FLAG_VISIBLE;
        setUIPartTextureFromElement((DrawingSceneStruct*)scene, REC_RBI_TEAM_0_TENS, 2, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score / 10);
        setUIPartTextureFromElement((DrawingSceneStruct*)scene, REC_RBI_TEAM_0_ONES, 3, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score % 10);
    } else {
        UI_RECORD(scene, REC_RBI_TEAM_0_ONE_DIGIT)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_0_TENS)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_0_ONES)->flags &= ~UI_FLAG_VISIBLE;
        setUIPartTextureFromElement((DrawingSceneStruct*)scene, REC_RBI_TEAM_0_ONE_DIGIT, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), g_Scores.scores[0].total);
    }

    score = g_Scores.scores[1].total;
    if (score >= 10) {
        if (score >= HUD_SCORE_MAX) {
            score = HUD_SCORE_MAX;
        }
        UI_RECORD(scene, REC_RBI_TEAM_1_ONE_DIGIT)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_1_TENS)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_1_ONES)->flags |= UI_FLAG_VISIBLE;
        setUIPartTextureFromElement((DrawingSceneStruct*)scene, REC_RBI_TEAM_1_TENS, 5, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score / 10);
        setUIPartTextureFromElement((DrawingSceneStruct*)scene, REC_RBI_TEAM_1_ONES, 6, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), score % 10);
    } else {
        UI_RECORD(scene, REC_RBI_TEAM_1_ONE_DIGIT)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_1_TENS)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_RBI_TEAM_1_ONES)->flags &= ~UI_FLAG_VISIBLE;
        setUIPartTextureFromElement((DrawingSceneStruct*)scene, REC_RBI_TEAM_1_ONE_DIGIT, 4, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), g_Scores.scores[1].total);
    }
}

// .text:0x00093544 size:0x144 mapped:0x806D25D8
void homeRunScoreTicker_init(void) {
    HudDigitScene* scene = (HudDigitScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, homeRunScoreTickerRecords);
    UI_RECORD(scene, REC_HR_TICKER_LOGO_TEAM_0)->elementIndex = teamLogoElements[g_GameLogic.logo[0].captain][1];
    UI_RECORD(scene, REC_HR_TICKER_LOGO_TEAM_1)->elementIndex = teamLogoElements[g_GameLogic.logo[1].captain][1];
    UI_RECORD(scene, REC_HR_TICKER_LOGO_TEAM_0)->frame = UI_FRAME(g_GameLogic.logo[0].variationID);
    UI_RECORD(scene, REC_HR_TICKER_LOGO_TEAM_1)->frame = UI_FRAME(g_GameLogic.logo[1].variationID);
    if (g_GameLogic.battingTeamIsHome == 0) {
        SHOWN(scene, 0) = g_Scores.battingTeamScoreAtStartOfPlay;
        SHOWN(scene, 1) = g_Scores.scores[1].total;
    } else {
        SHOWN(scene, 0) = g_Scores.scores[0].total;
        SHOWN(scene, 1) = g_Scores.battingTeamScoreAtStartOfPlay;
    }
    TARGET(scene, 0) = SHOWN(scene, 0);
    TARGET(scene, 1) = SHOWN(scene, 1);
    scoreTicker_update(scene);
    scene->frameCount = 0;
    scene->settled = 0;
    currentDrawingItem->func = homeRunScoreTicker_update;
}

// .text:0x000933CC size:0x178 mapped:0x806D2460
void homeRunScoreTicker_update(void) {
    HudDigitScene* scene = (HudDigitScene*)currentDrawingItem;

    if (scene->frameCount < 0xFFFE) {
        scene->frameCount++;
    } else {
        scene->frameCount = 0xFFFF;
    }
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END) {
        scoreTicker_update(scene);
        if (scene->settled == 0 && UI_FRAME_NUMBER(UI_RECORD(scene, 0)->frame) >= 21) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 3)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 4)->playMode = UI_PLAY_STOP;
            scene->settled = 1;
        }
        if (scene->frameCount >= 30 && (scene->frameCount - 30) % 27 == 0) {
            int team = g_GameLogic.battingTeamIsHome;

            if (TARGET(scene, team) < g_Scores.scores[team].total) {
                TARGET(scene, team)++;
            }
        }
    } else {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
#if VERSION >= VERSION_JP // the demos do not record that the ticker is open
        g_MatchHudState[MATCH_HUD_HOME_RUN_TICKER_SHOWN] = 0;
#endif
    }
}

// .text:0x00092CD8 size:0x6F4 mapped:0x806D1D6C
void scoreTicker_update(HudDigitScene* scene) {
    UIRecord* sprite;
    int i;
    int t;
    int firstDigit;
    int secondDigit;
    int done;

    for (i = 0; i < 4; i++) {
        if (scene->counts[i] >= 100) {
            scene->counts[i] = 99;
        }
    }
    if (scene->settled == 0) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_HR_TICKER_SHOWN)->frame) >= 20 || UI_FRAME_NUMBER(UI_RECORD(scene, 12)->frame) >= 20) {
            for (i = 0; i < 6; i++) {
                UI_RECORD_AT(scene, REC_HR_TICKER_SHOWN, i)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT(scene, REC_HR_TICKER_SHOWN, i)->frame = UI_FRAME(20);
            }
        }
    }
    for (t = 0; t < 2; t++) {
        if (t == 0) {
            firstDigit = REC_HR_TICKER_SHOWN;
            secondDigit = REC_HR_TICKER_TARGET;
        } else {
            firstDigit = REC_HR_TICKER_SHOWN + 3;
            secondDigit = REC_HR_TICKER_TARGET + 3;
        }
        if (TARGET(scene, t) == SHOWN(scene, t)) {
            if (SHOWN(scene, t) < 10) {
                UI_RECORD_AT(scene, firstDigit, 1)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, firstDigit, 2)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD(scene, firstDigit)->flags |= UI_FLAG_VISIBLE;
                overrideUIPartTexture(scene, firstDigit, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), SHOWN(scene, t));
            } else {
                UI_RECORD(scene, firstDigit)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, firstDigit, 1)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, firstDigit, 2)->flags |= UI_FLAG_VISIBLE;
                overrideUIPartTexture(scene, firstDigit + 1, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), SHOWN(scene, t) / 10);
                overrideUIPartTexture(scene, firstDigit + 2, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), SHOWN(scene, t) % 10);
            }
            for (i = 0; i < 3; i++) {
                UI_RECORD_AT(scene, firstDigit, i)->frame = UI_FRAME(20);
                UI_RECORD_AT(scene, secondDigit, i)->frame = UI_FRAME(45);
                UI_RECORD_AT(scene, secondDigit, i)->flags &= ~UI_FLAG_VISIBLE;
            }
        } else {
            done = 0;
            if (SHOWN(scene, t) < 10) {
                UI_RECORD(scene, firstDigit)->playMode = UI_PLAY_FORWARD;
                sprite = UI_RECORD(scene, firstDigit);
                if ((int)UI_FRAME_NUMBER(sprite->frame) >= 45) {
                    done = 1;
                    sprite->playMode = UI_PLAY_STOP;
                }
            } else {
                UI_RECORD_AT(scene, firstDigit, 1)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, firstDigit, 2)->playMode = UI_PLAY_FORWARD;
                if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, firstDigit, 1)->frame) >= 45) {
                    done = 1;
                    UI_RECORD_AT(scene, firstDigit, 1)->playMode = UI_PLAY_STOP;
                    UI_RECORD_AT(scene, firstDigit, 2)->playMode = UI_PLAY_STOP;
                }
            }
            if (TARGET(scene, t) < 10) {
                UI_RECORD(scene, secondDigit)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD(scene, secondDigit)->playMode = UI_PLAY_FORWARD;
                overrideUIPartTexture(scene, secondDigit, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), TARGET(scene, t));
                if (UI_FRAME_NUMBER(UI_RECORD(scene, secondDigit)->frame) >= 70) {
                    UI_RECORD(scene, secondDigit)->playMode = UI_PLAY_STOP;
                    done++;
                }
            } else {
                UI_RECORD_AT(scene, secondDigit, 1)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, secondDigit, 2)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT(scene, secondDigit, 1)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, secondDigit, 2)->playMode = UI_PLAY_FORWARD;
                overrideUIPartTexture(scene, secondDigit + 1, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), TARGET(scene, t) / 10);
                overrideUIPartTexture(scene, secondDigit + 2, 1, US_JP_DEMOS(0xF6, 0xF0, 0xF4, 0xEE), TARGET(scene, t) % 10);
                if (UI_FRAME_NUMBER(UI_RECORD_AT(scene, secondDigit, 1)->frame) >= 70) {
                    done++;
                    UI_RECORD_AT(scene, secondDigit, 1)->playMode = UI_PLAY_STOP;
                    UI_RECORD_AT(scene, secondDigit, 2)->playMode = UI_PLAY_STOP;
                }
            }
            if (done >= 2) {
                SHOWN(scene, t) = TARGET(scene, t);
            }
        }
    }
}

// .text:0x00091FC4 size:0xD14 mapped:0x806D1058

#define SHOW_INNING_COLUMN(scene, col, inning, runs)                                                        \
    do {                                                                                                    \
        REC_PREV_AT((scene), REC_SCOREBOARD_TEAM_0_COLUMNS, (col))->flags |= UI_FLAG_VISIBLE;                                           \
        (runs) = g_Scores.scores[0].byInning[(inning) - 1];                                                 \
        if ((runs) >= HUD_SCORE_MAX) {                                                                      \
            (runs) = HUD_SCORE_MAX;                                                                         \
        }                                                                                                   \
        if ((runs) < 10) {                                                                                  \
            REC_PREV_AT((scene), REC_SCOREBOARD_TEAM_0_COLUMNS, (col))->elementIndex = scoreboardOneDigitElements[0];                   \
            overrideUIPartTexture((scene), (col) + 5, 1, LANG_US_JP(0xC4, 0xBE), (runs));                   \
        } else {                                                                                            \
            overrideUIPartTexture((scene), (col) + 5, 2, LANG_US_JP(0xC4, 0xBE), (runs) % 10);              \
            overrideUIPartTexture((scene), (col) + 5, 1, LANG_US_JP(0xC4, 0xBE), (runs) / 10);              \
        }                                                                                                   \
        if ((inning) < g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] || ((inning) == g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] && g_MatchHudState[MATCH_HUD_SCOREBOARD_HALF_INNING] != 0)) { \
            REC_PREV_AT((scene), REC_SCOREBOARD_TEAM_1_COLUMNS, (col))->flags |= UI_FLAG_VISIBLE;                                    \
            (runs) = g_Scores.scores[1].byInning[(inning) - 1];                                             \
            if ((runs) >= HUD_SCORE_MAX) {                                                                  \
                (runs) = HUD_SCORE_MAX;                                                                     \
            }                                                                                               \
            if ((runs) < 10) {                                                                              \
                if ((inning) >= g_Scores.Inning &&                                                          \
                    (g_GameLogic.winType == WIN_TYPE_3 || g_GameLogic.winType == WIN_TYPE_6)) {             \
                    overrideUIPartTexture((scene), (col) + 0x10, 2, LANG_US_JP(0xC4, 0xBE), 0xB);           \
                    overrideUIPartTexture((scene), (col) + 0x10, 1, LANG_US_JP(0xC4, 0xBE), (runs));        \
                } else {                                                                                    \
                    REC_PREV_AT((scene), REC_SCOREBOARD_TEAM_1_COLUMNS, (col))->elementIndex = scoreboardOneDigitElements[0];        \
                    overrideUIPartTexture((scene), (col) + 0x10, 1, LANG_US_JP(0xC4, 0xBE), (runs));        \
                }                                                                                           \
            } else {                                                                                        \
                overrideUIPartTexture((scene), (col) + 0x10, 2, LANG_US_JP(0xC4, 0xBE), (runs) % 10);       \
                overrideUIPartTexture((scene), (col) + 0x10, 1, LANG_US_JP(0xC4, 0xBE), (runs) / 10);       \
            }                                                                                               \
        } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {                                    \
            REC_PREV_AT((scene), REC_SCOREBOARD_TEAM_1_COLUMNS, (col))->flags |= UI_FLAG_VISIBLE;                                    \
            REC_PREV_AT((scene), REC_SCOREBOARD_TEAM_1_COLUMNS, (col))->elementIndex = scoreboardOneDigitElements[0];                \
            overrideUIPartTexture((scene), (col) + 0x10, 1, LANG_US_JP(0xC4, 0xBE), 10);                    \
        }                                                                                                   \
    } while (0)

void manageScoreboardGraphic(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    BOOL wideBoard = FALSE;
    s32 value;
    int col;
    int inning;
    int runs;

    if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] == 12) {
        scoreboardRecords[REC_SCOREBOARD_BOARD].elementIndex = LANG_US_JP(0xC9, 0xC3);
        wideBoard = TRUE;
        scoreboardRecords[1].elementIndex = LANG_US_JP(0xC1, 0xBB);
    } else if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] == 11) {
        scoreboardRecords[REC_SCOREBOARD_BOARD].elementIndex = LANG_US_JP(0xC8, 0xC2);
        wideBoard = TRUE;
        scoreboardRecords[1].elementIndex = LANG_US_JP(0xC1, 0xBB);
    } else if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] == 10) {
        scoreboardRecords[REC_SCOREBOARD_BOARD].elementIndex = LANG_US_JP(0xC7, 0xC1);
        wideBoard = TRUE;
        scoreboardRecords[1].elementIndex = LANG_US_JP(0xC1, 0xBB);
    } else if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] > 5 || g_Scores.inningLimit > 5) {
        scoreboardRecords[REC_SCOREBOARD_BOARD].elementIndex = LANG_US_JP(0xC6, 0xC0);
        wideBoard = TRUE;
        scoreboardRecords[1].elementIndex = LANG_US_JP(0xC1, 0xBB);
    } else {
        scoreboardRecords[REC_SCOREBOARD_BOARD].elementIndex = LANG_US_JP(0xCA, 0xC4);
        scoreboardRecords[1].elementIndex = LANG_US_JP(0xC5, 0xBF);
    }
    addGraphicsElementToScene((DrawingSceneStruct*)scene, scoreboardRecords);
    if (wideBoard) {
        UI_RECORD(scene, 2)->anchorSub = wideScoreboardAnchorSubs[0];
        UI_RECORD(scene, 3)->anchorSub = wideScoreboardAnchorSubs[12];
        for (value = 0; value < 11; value++) {
            UI_RECORD_AT(scene, REC_SCOREBOARD_TEAM_0_COLUMNS, value)->anchorSub = wideScoreboardAnchorSubs[value + 1];
            UI_RECORD_AT(scene, REC_SCOREBOARD_TEAM_1_COLUMNS, value)->anchorSub = wideScoreboardAnchorSubs[value + 13];
        }
    }
    UI_RECORD(scene, REC_SCOREBOARD_LOGO_TEAM_0)->elementIndex = teamLogoElements[g_GameLogic.logo[0].captain][0];
    UI_RECORD(scene, REC_SCOREBOARD_LOGO_TEAM_1)->elementIndex = teamLogoElements[g_GameLogic.logo[1].captain][0];
    UI_RECORD(scene, REC_SCOREBOARD_LOGO_TEAM_0)->frame = UI_FRAME(g_GameLogic.logo[0].variationID);
    UI_RECORD(scene, REC_SCOREBOARD_LOGO_TEAM_1)->frame = UI_FRAME(g_GameLogic.logo[1].variationID);
    if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] >= 1) {
        UI_RECORD(scene, REC_SCOREBOARD_TEAM_0_RUNS)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_SCOREBOARD_TEAM_0_HITS)->flags |= UI_FLAG_VISIBLE;
        value = g_Scores.scores[0].total;
        if (value >= HUD_SCORE_MAX) {
            value = HUD_SCORE_MAX;
        }
        if (value < 10) {
            UI_RECORD(scene, REC_SCOREBOARD_TEAM_0_RUNS)->elementIndex = scoreboardOneDigitElements[0];
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_0_RUNS, 1, LANG_US_JP(0xC4, 0xBE), value);
        } else {
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_0_RUNS, 2, LANG_US_JP(0xC4, 0xBE), value % 10);
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_0_RUNS, 1, LANG_US_JP(0xC4, 0xBE), value / 10);
        }
        value = g_Scores.hits[0].total;
        if (value >= HUD_SCORE_MAX) {
            value = HUD_SCORE_MAX;
        }
        if (value < 10) {
            UI_RECORD(scene, REC_SCOREBOARD_TEAM_0_HITS)->elementIndex = scoreboardOneDigitElements[0];
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_0_HITS, 1, LANG_US_JP(0xC4, 0xBE), value);
        } else {
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_0_HITS, 2, LANG_US_JP(0xC4, 0xBE), value % 10);
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_0_HITS, 1, LANG_US_JP(0xC4, 0xBE), value / 10);
        }
    }
    if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] >= 2 || g_MatchHudState[MATCH_HUD_SCOREBOARD_HALF_INNING] != 0) {
        UI_RECORD(scene, REC_SCOREBOARD_TEAM_1_RUNS)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(scene, REC_SCOREBOARD_TEAM_1_HITS)->flags |= UI_FLAG_VISIBLE;
        value = g_Scores.scores[1].total;
        if (value >= HUD_SCORE_MAX) {
            value = HUD_SCORE_MAX;
        }
        if (value < 10) {
            UI_RECORD(scene, REC_SCOREBOARD_TEAM_1_RUNS)->elementIndex = scoreboardOneDigitElements[0];
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_1_RUNS, 1, LANG_US_JP(0xC4, 0xBE), value);
        } else {
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_1_RUNS, 2, LANG_US_JP(0xC4, 0xBE), value % 10);
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_1_RUNS, 1, LANG_US_JP(0xC4, 0xBE), value / 10);
        }
        value = g_Scores.hits[1].total;
        if (value >= HUD_SCORE_MAX) {
            value = HUD_SCORE_MAX;
        }
        if (value < 10) {
            UI_RECORD(scene, REC_SCOREBOARD_TEAM_1_HITS)->elementIndex = scoreboardOneDigitElements[0];
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_1_HITS, 1, LANG_US_JP(0xC4, 0xBE), value);
        } else {
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_1_HITS, 2, LANG_US_JP(0xC4, 0xBE), value % 10);
            overrideUIPartTexture(scene, REC_SCOREBOARD_TEAM_1_HITS, 1, LANG_US_JP(0xC4, 0xBE), value / 10);
        }
    }
    if (g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] >= 10) {
        col = 1;
        value = 10;
        for (; col <= 9; col++, value++) {
            if (value <= g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING]) {
                inning = value;
            } else {
                if (value == g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] + 1) {
                    continue;
                }
                inning = col;
            }
            SHOW_INNING_COLUMN(scene, col, inning, runs);
        }
    } else {
        for (col = 1; col <= g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING]; col++) {
            SHOW_INNING_COLUMN(scene, col, col, runs);
        }
    }
    g_MatchHudState[MATCH_HUD_SCOREBOARD_REMOVE] = 0;
    g_MatchHudState[MATCH_HUD_SCOREBOARD_CLOSE] = 0;
    scene->holdFrames = 0;
    currentDrawingItem->func = scoreboardHud_update;
}

#undef SHOW_INNING_COLUMN

// .text:0x00091E4C size:0x178 mapped:0x806D0EE0
void scoreboardHud_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    int i;
    int frame;

    do {
        if (g_MatchHudState[MATCH_HUD_SCOREBOARD_REMOVE] != 0) {
            break;
        }
        if (g_MatchHudState[MATCH_HUD_SCOREBOARD_CLOSE] != 0) {
            UI_RECORD(scene, REC_SCOREBOARD_BOARD)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            frame = UI_FRAME_NUMBER(UI_RECORD(scene, 1)->frame);
            for (i = 0; i < 11; i++) {
                if (frame <= scoreboardColumnCloseFrames[i]) {
                    if (i == 0) {
                        UI_RECORD(scene, 2)->playMode = UI_PLAY_BACKWARD;
                        UI_RECORD(scene, 3)->playMode = UI_PLAY_BACKWARD;
                    }
                    UI_RECORD_AT(scene, REC_SCOREBOARD_TEAM_0_COLUMNS, i)->playMode = UI_PLAY_BACKWARD;
                    UI_RECORD_AT(scene, REC_SCOREBOARD_TEAM_1_COLUMNS, i)->playMode = UI_PLAY_BACKWARD;
                }
            }
            scene->holdFrames++;
            if (scene->holdFrames >= FRAMES(45)) {
                break;
            }
        }
        return;
    } while (0);
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
        menuNumber.removeNow = 1;
    }
}

// .text:0x00091D1C size:0x130 mapped:0x806D0DB0
void upcomingBattersHud_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, upcomingBattersHudRecords);
    UI_RECORD(scene, 3)->elementIndex = upcomingBattersStadiumElements[g_d_GameSettings.StadiumID];
    for (i = 0; i < 3; i++) {
        int slot = g_GameLogic.currentBatterPerTeam[g_GameLogic.fieldingTeamIsHome] + i;

        if (slot > PLAYERS_PER_TEAM) {
            slot -= PLAYERS_PER_TEAM;
        }
        UI_RECORD_AT(scene, REC_UPCOMING_BATTERS_PORTRAIT, i)->frame =
            inMemRoster[g_GameLogic.teamFielding]
                       [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][slot][0]]
                           .stats.CharID
            << 16;
    }
    overrideUIPartTexture(scene, REC_UPCOMING_BATTERS_STADIUM, 4, 7, g_d_GameSettings.StadiumID);
    currentDrawingItem->func = upcomingBattersHud_update;
}

// .text:0x00091CCC size:0x50 mapped:0x806D0D60
void upcomingBattersHud_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_MatchHudState[MATCH_HUD_SCOREBOARD_REMOVE] != 0) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

// .text:0x00091C70 size:0x5C mapped:0x806D0D04
void replayHud_init(void) {
    addGraphicsElementToScene(currentDrawingItem, replayHudRecords);
    g_MatchHudState[MATCH_HUD_REPLAY_SHOWN] = 1;
    currentDrawingItem->func = replayHud_update;
}

// .text:0x00091B9C size:0xD4 mapped:0x806D0C30
void replayHud_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_REPLAY_BANNER)->frame) >= 75) {
            UI_RECORD(scene, 1)->flags |= UI_FLAG_VISIBLE;
        }
        if ((g_Stats.replayInd != 0 || g_Stats.replayPending != REPLAY_PENDING_NONE) && g_GameLogic.gameStatus != GAME_STATUS_INNING_TRANSITION &&
            g_GameLogic.gameStatus != GAME_STATUS_PAUSED && g_GameLogic.gameStatus != GAME_STATUS_MVP_END_GAME) {
            return;
        }
    }
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_REPLAY_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] = 0;
}

// .text:0x00091B50 size:0x4C mapped:0x806D0BE4
void replayPendingHud_init(void) {
    addGraphicsElementToScene(currentDrawingItem, replayPendingHudRecords);
    currentDrawingItem->func = replayPendingHud_update;
}

// .text:0x00091AC8 size:0x88 mapped:0x806D0B5C
void replayPendingHud_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && g_Stats.replayInd == 0 &&
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT)) {
        return;
    }
    removeGraphicsElementFromScene(node);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_REPLAY_PENDING_SHOWN] = 0;
}

// .text:0x00091A60 size:0x68 mapped:0x806D0AF4
void ballLandingMarker_init(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, ballLandingMarkerRecords);
    scene->frameCount = 0;
    scene->markerShown[0] = 0;
    scene->markerShown[1] = 0;
    scene->markerShown[2] = 0;
    currentDrawingItem->func = ballLandingMarker_update;
}

// .text:0x00091520 size:0x540 mapped:0x806D05B4
void ballLandingMarker_update(void) {
    HudScene* scene = (HudScene*)currentDrawingItem;
    int x;
    int y;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0) {
        if (scene->frameCount < 0xFFFE) {
            scene->frameCount++;
        } else {
            scene->frameCount = 0xFFFF;
        }
        if (g_HudEventQueue.hudPopupCode != HUD_POPUP_CODE_NONE) {
            if (g_Stats.replayInd != 0) {
                g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_NONE;
                return;
            }
            if (g_GameLogic.framesOfExitingToMenu != 0) {
                g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_NONE;
                return;
            }
            projectWorldToScreen(&x, &y, FALSE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y,
                       g_Ball.ballPosition.z);
            switch (g_HudEventQueue.hudPopupCode) {
            case HUD_POPUP_CODE_PERFECT_PITCH:
                if (scene->markerShown[0] == 0) {
                    UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH)->frame = 0;
                    UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH)->pos.x = x;
                    UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH)->pos.y = y;
                    scene->markerShown[0] = 1;
                }
                break;
            case HUD_POPUP_CODE_HIT_CONTACT:
                if (scene->markerShown[1] == 0) {
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->frame = 0;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->elementIndex = 1;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->pos.x = x;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->pos.y = y;
                    scene->markerShown[1] = 1;
                }
                break;
            case HUD_POPUP_CODE_HIT_CONTACT_ALT:
                if (scene->markerShown[1] == 0) {
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->frame = 0;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->elementIndex = 2;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->pos.x = x;
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->pos.y = y;
                    scene->markerShown[1] = 1;
                }
                break;
            case HUD_POPUP_CODE_BIG_PLAY:
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_NONE;
                    return;
                }
                if (scene->markerShown[2] == 0) {
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->frame = 0;
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->playMode = UI_PLAY_STOP;
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->pos.x = 0.0f;
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->pos.y = 0.0f;
                    scene->markerShown[2] = 1;
                }
                break;
            }
            scene->frameCount = 0;
            g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_NONE;
        } else {
            if (scene->markerShown[0] != 0 && hudRecordFinished(UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH))) {
                UI_RECORD(scene, REC_BALL_LANDING_PERFECT_PITCH)->flags &= ~UI_FLAG_VISIBLE;
                scene->markerShown[0] = 0;
            }
            if (scene->markerShown[1] != 0) {
                if (hudRecordFinished(UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT))) {
                    UI_RECORD(scene, REC_BALL_LANDING_HIT_CONTACT)->flags &= ~UI_FLAG_VISIBLE;
                    scene->markerShown[1] = 0;
                }
            }
            if (scene->markerShown[2] != 0) {
                if (scene->frameCount == 30) {
                    playSoundEffect(SFX_BIG_PLAY_MARKER);
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->playMode = UI_PLAY_FORWARD;
                }
                if (hudRecordFinished(UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY))) {
                    UI_RECORD(scene, REC_BALL_LANDING_BIG_PLAY)->flags &= ~UI_FLAG_VISIBLE;
                    scene->markerShown[2] = 0;
                }
            }
        }
    } else {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}
