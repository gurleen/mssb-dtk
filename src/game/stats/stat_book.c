#define SQRT2_LINKAGE static
#include "game/stats/stat_book.h"
#include "game/match_setup/match_end.h"
#include "game/match_setup/match_loading.h"
#include "game/stats/result_stats.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/text/text.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/system/video_rate.h"
#define REP_HEADER_DATA_FN getRepHeaderData_statBook
#include "header_rep_data.h"
#include "game/match_setup/pause_menu.h"
#include "game/math/saturating_increment.h"
#include "game/hud/match_hud_state.h"
#include "game/hud/hud_scoreboard.h"
#include "main/frontend/character_select.h"
#include "main/team_management/team_management.h"


// Number formats for drawBookNumbers (its `type` argument)
typedef enum _STAT_BOOK_NUMBER_FORMAT {
    STAT_BOOK_FORMAT_TWO_DIGIT = 2,      // whole number capped at 99 (only the type == 2 check; no caller passes it)
    STAT_BOOK_FORMAT_INTEGER = 3,        // whole number, capped at 999 (the default for most counts)
    STAT_BOOK_FORMAT_BLANK_SHORT = 0x15, // value is not used: the callers pass 0 for an empty row
    STAT_BOOK_FORMAT_BLANK_LONG = 0x16,  // value is not used: the callers pass 0 for an empty row
    STAT_BOOK_FORMAT_AVERAGE = 10,       // value is the batting average times 1000, drawn as .xxx
    STAT_BOOK_FORMAT_ERA = 11,           // value is the ERA times 100, capped at 9999
    STAT_BOOK_FORMAT_INNINGS = 12,       // value is outs: whole innings and thirds. Nothing in the game passes it
} STAT_BOOK_NUMBER_FORMAT;

#define STAT_BOOK_VISIBLE_ROWS 5 // batting order slots shown at once; scrollIndex moves the window

// scene->state in statBook_update (the stat book only; the MVP scoreboard uses the field as a frame counter)
typedef enum _STAT_BOOK_STATE {
    STAT_BOOK_STATE_START = 0,           // runs once, then moves to OPENING
    STAT_BOOK_STATE_OPENING = 1,         // sprites settle, after 30 frames moves to IDLE
    STAT_BOOK_STATE_IDLE = 2,            // page is up: waits for a team, page, or scroll change, or a close
    STAT_BOOK_STATE_LOGO_FADE_OUT = 3,   // team change: logo fades out
    STAT_BOOK_STATE_LOGO_FADE_IN = 4,    // team change: new team's logo and stats, then fades in
    STAT_BOOK_STATE_STATS_FADE_OUT = 5,  // batting/pitching change: columns fade out
    STAT_BOOK_STATE_STATS_FADE_IN = 6,   // batting/pitching change: new columns fade in
    STAT_BOOK_STATE_SCROLL_OUT = 7,      // scroll: rows fade out
    STAT_BOOK_STATE_SCROLL_IN = 8,       // scroll: rows fade in with the new lineup slots
    STAT_BOOK_STATE_CLOSING = 9,         // rows and columns close, then the scene is removed
} STAT_BOOK_STATE;

// Layout elements of the result and MVP graphics, in the container of the match's text. statBook's own are below.
enum {
    GAME_END_ELEMENT = LANG_US_JP(0xBE, 0xB8),
    MVP_ELEMENT_BANNER = LANG_US_JP(0xBF, 0xB9),
    MVP_ELEMENT_BANNER_TIE = LANG_US_JP(0xC0, 0xBA),
    MVP_ELEMENT_RESULT = LANG_US_JP(0xCB, 0xC5),
    MVP_ELEMENT_RESULT_TIE = LANG_US_JP(0xCC, 0xC6),
    MVP_ELEMENT_RESULT_LOST = LANG_US_JP(0xCD, 0xC7),
    MVP_ELEMENT_BACKDROP = LANG_US_JP(0xCF, 0xC9),
    MVP_ELEMENT_BACKDROP_TIE = LANG_US_JP(0xD0, 0xCA),
    MVP_ELEMENT_BACKDROP_LOST = LANG_US_JP(0xD1, 0xCB),
    MVP_ELEMENT_BANNER_LOST = LANG_US_JP(0xD3, 0xCD)
};

// The rows of mvpScoreboardRecords
enum {
    MVP_SCOREBOARD_MENU,
    MVP_SCOREBOARD_OPTION_0, // highlighted while pauseControl.cursor is 0
    MVP_SCOREBOARD_OPTION_1,
    MVP_SCOREBOARD_RESULT,   // both of these depend on the kind of MVP
    MVP_SCOREBOARD_BACKDROP,
    MVP_SCOREBOARD_RECORD_COUNT
};

UIRecordDescriptor gameEndSceneRecords[2] = {
    UI_DESC(GAME_END_ELEMENT, UI_DESC_STOPPED, 8, UI_NO_PARENT, MATCH_UI_TAG_TEXT, 0),
    {UI_DESC_END}
};

UIRecordDescriptor mvpScoreboardRecords[MVP_SCOREBOARD_RECORD_COUNT + 1] = {
    UI_DESC(0, UI_DESC_PLAYING, 7, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(0xF, UI_DESC_STOPPED, 7, MVP_SCOREBOARD_MENU, UI_TAG_GLYPH_SHEETS, 1),
    UI_DESC(0xD, UI_DESC_STOPPED, 7, MVP_SCOREBOARD_MENU, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(MVP_ELEMENT_RESULT, UI_DESC_PLAYING, 7, UI_NO_PARENT, MATCH_UI_TAG_TEXT, 0),
    UI_DESC(MVP_ELEMENT_BACKDROP, UI_DESC_PLAYING, 6, UI_NO_PARENT, MATCH_UI_TAG_TEXT, 0),
    {UI_DESC_END}
};

#define STAT_BOOK_STATS 6                             // columns of numbers
#define STAT_BOOK_TOTAL_ROW STAT_BOOK_VISIBLE_ROWS    // the team's total, under the players
#define STAT_BOOK_COLUMN_SIZE (STAT_BOOK_VISIBLE_ROWS + 1)

// The rows of statBookRecords. A column of numbers holds a batting stat on one page and a pitching stat on the other.
enum {
    STAT_BOOK_PAGE,
    STAT_BOOK_UNKNOWN_1, // on the page; the code never uses it
    STAT_BOOK_PLAYERS,   // STAT_BOOK_VISIBLE_ROWS portraits
    STAT_BOOK_NUMBERS = STAT_BOOK_PLAYERS + STAT_BOOK_VISIBLE_ROWS,     // STAT_BOOK_STATS columns:
    STAT_BOOK_HITS = STAT_BOOK_NUMBERS,                                 // or big plays
    STAT_BOOK_RBI = STAT_BOOK_HITS + STAT_BOOK_COLUMN_SIZE,             // or hits allowed
    STAT_BOOK_HOME_RUNS = STAT_BOOK_RBI + STAT_BOOK_COLUMN_SIZE,        // or strikeouts
    STAT_BOOK_STEALS = STAT_BOOK_HOME_RUNS + STAT_BOOK_COLUMN_SIZE,     // or runs allowed
    STAT_BOOK_STAR_HITS = STAT_BOOK_STEALS + STAT_BOOK_COLUMN_SIZE,     // or star pitches
    STAT_BOOK_AVERAGE = STAT_BOOK_STAR_HITS + STAT_BOOK_COLUMN_SIZE,    // or ERA
    STAT_BOOK_COLUMN_ICONS = STAT_BOOK_AVERAGE + STAT_BOOK_COLUMN_SIZE, // STAT_BOOK_STATS of them
    STAT_BOOK_BATTING_TAB = STAT_BOOK_COLUMN_ICONS + STAT_BOOK_STATS,
    STAT_BOOK_PITCHING_TAB,
    STAT_BOOK_UNKNOWN_51,    // closes with the team logo
    STAT_BOOK_SCROLL_ARROWS, // loops other frames at the top and bottom of the lineup
    STAT_BOOK_UNKNOWN_53,    // loops other frames on the batting and the pitching page
    STAT_BOOK_TEAM_LOGO,     // slides when the team changes, with these two on it
    STAT_BOOK_LOGO_TEAM_0,
    STAT_BOOK_LOGO_TEAM_1,
    STAT_BOOK_PLAYER_PORT,   // the team's controller port, or the CPU's
    STAT_BOOK_RECORD_COUNT
};

// Layout elements of the stat book. The number ones have each digit twice, in two sets of parts.
enum {
    STAT_BOOK_ELEMENT_PLAYER_PORT = 2,
    STAT_BOOK_ELEMENT_PORT_TEXTURES = 3,
    STAT_BOOK_ELEMENT_BATTING_TAB = 4,
    STAT_BOOK_ELEMENT_PITCHING_TAB = 5,
    STAT_BOOK_ELEMENT_TEAM_LOGO = 6,
    STAT_BOOK_ELEMENT_PAGE = 0xA,
    STAT_BOOK_ELEMENT_PLAYER = 0xC,
    STAT_BOOK_ELEMENT_PLAYER_TEXTURES = 0xD, // a frame for each character
    STAT_BOOK_ELEMENT_COLUMN_ICON = 0xE,
    STAT_BOOK_ELEMENT_COLUMN_ICON_TEXTURES = 0xF, // frames: statBookColumnIconFrames
    STAT_BOOK_ELEMENT_ONE_DIGIT = 0x10,
    STAT_BOOK_ELEMENT_THIRDS = 0x11,           // innings: only the thirds
    STAT_BOOK_ELEMENT_ONE_DIGIT_THIRDS = 0x12,
    STAT_BOOK_ELEMENT_TWO_DIGITS = 0x13,
    STAT_BOOK_ELEMENT_TWO_DIGITS_THIRDS = 0x14,
    STAT_BOOK_ELEMENT_THREE_DIGITS = 0x15,
    STAT_BOOK_ELEMENT_ERA = 0x16,              // x.xx
    STAT_BOOK_ELEMENT_ERA_TWO_DIGITS = 0x17,   // xx.xx
    STAT_BOOK_ELEMENT_AVERAGE_PERFECT = 0x18,  // 1.000
    STAT_BOOK_ELEMENT_AVERAGE = 0x19,          // .xxx
    STAT_BOOK_ELEMENT_DIGIT_TEXTURES = 0x1A,   // frames: 0-9, then STAT_BOOK_DIGIT_*
    STAT_BOOK_ELEMENT_SCROLL_ARROWS = 0x1B
};

#define STAT_BOOK_DIGIT_THIRDS 0xB // plus the number of thirds
#define STAT_BOOK_DIGIT_BLANK 0xE

// A part of the page, placed at one of the page's anchors
#define PAGE_PART(element, anchor) \
    UI_DESC(element, UI_DESC_PLAYING, 6, STAT_BOOK_PAGE, MATCH_UI_TAG_STAT_BOOK, anchor)
// drawBookNumbers picks the element that fits the number
#define NUMBER(anchor) PAGE_PART(STAT_BOOK_ELEMENT_AVERAGE_PERFECT, anchor)
#define NUMBER_COLUMN(anchor) \
    NUMBER(anchor), NUMBER((anchor) - 1), NUMBER((anchor) - 2), NUMBER((anchor) - 3), NUMBER((anchor) - 4), NUMBER((anchor) - 5)

UIRecordDescriptor statBookRecords[STAT_BOOK_RECORD_COUNT + 1] = {
    UI_DESC(STAT_BOOK_ELEMENT_PAGE, UI_DESC_PLAYING, 7, UI_NO_PARENT, MATCH_UI_TAG_STAT_BOOK, 0),
    UI_DESC(0xB, UI_DESC_PLAYING, 7, STAT_BOOK_PAGE, MATCH_UI_TAG_STAT_BOOK, 0), // STAT_BOOK_UNKNOWN_1

    // STAT_BOOK_PLAYERS
    PAGE_PART(STAT_BOOK_ELEMENT_PLAYER, 49),
    PAGE_PART(STAT_BOOK_ELEMENT_PLAYER, 48),
    PAGE_PART(STAT_BOOK_ELEMENT_PLAYER, 47),
    PAGE_PART(STAT_BOOK_ELEMENT_PLAYER, 46),
    PAGE_PART(STAT_BOOK_ELEMENT_PLAYER, 45),

    NUMBER_COLUMN(36), // STAT_BOOK_HITS
    NUMBER_COLUMN(30), // STAT_BOOK_RBI
    NUMBER_COLUMN(24), // STAT_BOOK_HOME_RUNS
    NUMBER_COLUMN(18), // STAT_BOOK_STEALS
    NUMBER_COLUMN(12), // STAT_BOOK_STAR_HITS
    NUMBER_COLUMN(6),  // STAT_BOOK_AVERAGE

    // STAT_BOOK_COLUMN_ICONS
    PAGE_PART(STAT_BOOK_ELEMENT_COLUMN_ICON, 42),
    PAGE_PART(STAT_BOOK_ELEMENT_COLUMN_ICON, 41),
    PAGE_PART(STAT_BOOK_ELEMENT_COLUMN_ICON, 40),
    PAGE_PART(STAT_BOOK_ELEMENT_COLUMN_ICON, 39),
    PAGE_PART(STAT_BOOK_ELEMENT_COLUMN_ICON, 38),
    PAGE_PART(STAT_BOOK_ELEMENT_COLUMN_ICON, 37),

    PAGE_PART(STAT_BOOK_ELEMENT_BATTING_TAB, 44),
    PAGE_PART(STAT_BOOK_ELEMENT_PITCHING_TAB, 43),

    UI_DESC(1, UI_DESC_PLAYING, 6, UI_NO_PARENT, MATCH_UI_TAG_STAT_BOOK, 0), // STAT_BOOK_UNKNOWN_51
    UI_DESC(STAT_BOOK_ELEMENT_SCROLL_ARROWS, UI_DESC_PLAYING, 6, UI_NO_PARENT, MATCH_UI_TAG_STAT_BOOK, 0),
    UI_DESC(7, UI_DESC_PLAYING, 6, UI_NO_PARENT, MATCH_UI_TAG_STAT_BOOK, 0), // STAT_BOOK_UNKNOWN_53
    UI_DESC(STAT_BOOK_ELEMENT_TEAM_LOGO, UI_DESC_PLAYING, 6, UI_NO_PARENT, MATCH_UI_TAG_STAT_BOOK, 0),
    UI_DESC(0, UI_DESC_STOPPED, 6, STAT_BOOK_TEAM_LOGO, MATCH_UI_TAG_LOGO_TEAM_0, 0), // element: teamLogoElements
    UI_DESC(0, UI_DESC_STOPPED, 6, STAT_BOOK_TEAM_LOGO, MATCH_UI_TAG_LOGO_TEAM_1, 0),
    UI_DESC(STAT_BOOK_ELEMENT_PLAYER_PORT, UI_DESC_PLAYING, 6, UI_NO_PARENT, MATCH_UI_TAG_STAT_BOOK, 0),
    {UI_DESC_END}
};

u8 statBookColumnIconFrames[2][STAT_BOOK_STATS] = {
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x05},
    {0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B},
};

u8 statBookRowCloseFrames[8] = {0x05, 0x07, 0x09, 0x0B, 0x0D, 0x0F, 0x00, 0x00};

struct {
    UIRecordDescriptor rec[2];
    u32 tail;
} mvpBannerRecords = {
    {
        UI_DESC(MVP_ELEMENT_BANNER, UI_DESC_PLAYING, 8, UI_NO_PARENT, MATCH_UI_TAG_TEXT, 0),
        {UI_DESC_END}
    },
    0,
};


// .text:0x0015F410 size:0x164 mapped:0x8079E4A4
void animateMVP_GameEnd(void) {
    if (g_GameLogic.gameStatusStep >= MVP_END_GAME_STEP_START) {
        if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_START) {
            g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] = g_Scores.Inning;
            g_MatchHudState[MATCH_HUD_SCOREBOARD_HALF_INNING] = g_Scores.halfInning;
            insertSceneTask(gameEndScene_init, 2);
        }
        if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_MVP_BANNER && g_GameLogic.framesInGameStatus_copy == 1) {
            insertSceneTask(mvpBanner_init, 2);
        }
        if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_SCOREBOARD) {
            if (g_GameLogic.framesInGameStatus_copy == 1) {
                if (pauseControl.side == 0 && g_GameLogic.endGameScreenShown != 0) {
                    insertSceneTask(manageScoreboardGraphic, 2);
                    insertSceneTask(mvpScoreboard_init, 2);
                    g_GameLogic.endGameScreenShown = 0;
                } else if (g_GameLogic.endGameScreenShown != 1) {
                    insertSceneTask(statBook_init, 2);
                    g_GameLogic.endGameScreenShown = 1;
                }
            }
        } else if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_MESSAGE_BOX) {
            if (g_GameLogic.framesInGameStatus_copy == 1) {
                insertSceneTask(messageBox_init, 2);
            }
        }
    }
}

// .text:0x0015F3C4 size:0x4C mapped:0x8079E458
void gameEndScene_init(void) {
    addGraphicsElementToScene(currentDrawingItem, gameEndSceneRecords);
    currentDrawingItem->func = gameEndScene_update;
}

// .text:0x0015F380 size:0x44 mapped:0x8079E414
void gameEndScene_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_DONE) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

// .text:0x0015F220 size:0x160 mapped:0x8079E2B4
void mvpScoreboard_init(void) {
    StatBookScene* scene = (StatBookScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, mvpScoreboardRecords);
#if VERSION >= VERSION_JP // the demos show the same options in Challenge mode
    if (g_d_GameSettings.exhibitionMatchInd == 0) {
        UI_RECORD(scene, MVP_SCOREBOARD_OPTION_0)->elementIndex = 0xE;
    }
#endif
    if (StatsScreenScores.mvpKind == MVP_KIND_TIE) {
        UI_RECORD(scene, MVP_SCOREBOARD_RESULT)->elementIndex = MVP_ELEMENT_RESULT_TIE;
        UI_RECORD(scene, MVP_SCOREBOARD_BACKDROP)->elementIndex = MVP_ELEMENT_BACKDROP_TIE;
    } else if (StatsScreenScores.mvpKind == MVP_KIND_LOST) {
        UI_RECORD(scene, MVP_SCOREBOARD_RESULT)->elementIndex = MVP_ELEMENT_RESULT_LOST;
        UI_RECORD(scene, MVP_SCOREBOARD_BACKDROP)->elementIndex = MVP_ELEMENT_BACKDROP_LOST;
    }
#if VERSION >= VERSION_JP // the demos show the same options in Challenge mode
    if (g_d_GameSettings.exhibitionMatchInd == 0 && g_GameLogic.playOverFadeOutStarted >= 0) {
        UI_RECORD(scene, MVP_SCOREBOARD_OPTION_0)->elementIndex = 0x10;
    }
#endif
    scene->state = 0;
    currentDrawingItem->func = mvpScoreboard_update;
}

// .text:0x0015F088 size:0x198 mapped:0x8079E11C
void mvpScoreboard_update(void) {
    // Kept gotos: a return at each place copies the removal calls.
    StatBookScene* scene = (StatBookScene*)currentDrawingItem;

    if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_DONE) {
        goto remove;
    }
    if (pauseControl.cursor == 0) {
        UI_RECORD(scene, MVP_SCOREBOARD_OPTION_0)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, MVP_SCOREBOARD_OPTION_1)->playMode = UI_PLAY_BACKWARD;
        if (UI_FRAME_NUMBER(UI_RECORD(scene, MVP_SCOREBOARD_OPTION_1)->frame) > 10) {
            UI_RECORD(scene, MVP_SCOREBOARD_OPTION_1)->frame = UI_FRAME(10);
        }
    } else {
        UI_RECORD(scene, MVP_SCOREBOARD_OPTION_0)->playMode = UI_PLAY_BACKWARD;
        if (UI_FRAME_NUMBER(UI_RECORD(scene, MVP_SCOREBOARD_OPTION_0)->frame) > 10) {
            UI_RECORD(scene, MVP_SCOREBOARD_OPTION_0)->frame = UI_FRAME(10);
        }
        UI_RECORD(scene, MVP_SCOREBOARD_OPTION_1)->playMode = UI_PLAY_FORWARD;
    }
    if (g_MatchHudState[MATCH_HUD_SCOREBOARD_CLOSE] != 0) {
        UI_RECORD(scene, MVP_SCOREBOARD_MENU)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, MVP_SCOREBOARD_RESULT)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, MVP_SCOREBOARD_BACKDROP)->flags &= ~UI_FLAG_VISIBLE;
        scene->state++;
        if (scene->state >= FRAMES(45)) {
            goto remove;
        }
    }
    return;
remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x0015EE2C size:0x25C mapped:0x8079DEC0
void statBook_init(void) {
    StatBookScene* scene = (StatBookScene*)currentDrawingItem;
    int team;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, statBookRecords);
    UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_0)->elementIndex = teamLogoElements[g_GameLogic.logo[0].captain][0];
    UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_1)->elementIndex = teamLogoElements[g_GameLogic.logo[1].captain][0];
    UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_0)->frame = UI_FRAME(g_GameLogic.logo[0].variationID);
    UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_1)->frame = UI_FRAME(g_GameLogic.logo[1].variationID);
    if (g_GameLogic.scoreBook_teamDisplayed == 0) {
        UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_1)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_0)->flags &= ~UI_FLAG_VISIBLE;
    }
    team = g_GameLogic.homeTeamInd ^ g_GameLogic.scoreBook_teamDisplayed;
    if (g_GameLogic.teamIsCPU[team] != 0) {
        overrideUIPartTexture(scene, STAT_BOOK_PLAYER_PORT, 1, STAT_BOOK_ELEMENT_PORT_TEXTURES,
                              g_GameLogic.teamPort[team] + 4);
    } else {
        overrideUIPartTexture(scene, STAT_BOOK_PLAYER_PORT, 1, STAT_BOOK_ELEMENT_PORT_TEXTURES,
                              g_GameLogic.teamPort[team]);
    }
    for (i = 0; i < STAT_BOOK_STATS; i++) {
        overrideUIPartTexture(scene, STAT_BOOK_COLUMN_ICONS + i, 1, STAT_BOOK_ELEMENT_COLUMN_ICON_TEXTURES,
                              statBookColumnIconFrames[g_GameLogic.scoreBook_batter_pitcherStatsDisplayed][i]);
    }
    if (g_GameLogic.scoreBook_batter_pitcherStatsDisplayed == 0) {
        UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(5);
    } else {
        UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(0x33);
    }
    g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 0;
    scene->timer = 0;
    scene->state = STAT_BOOK_STATE_START;
    scene->teamDisplayed = g_GameLogic.scoreBook_teamDisplayed;
    scene->statsDisplayed = g_GameLogic.scoreBook_batter_pitcherStatsDisplayed;
    scene->scrollIndex = g_GameLogic.scoreBook_scrollIndex;
    compileStatsForBook(scene);
    currentDrawingItem->func = statBook_update;
}

// .text:0x0015DB44 size:0x12E8 mapped:0x8079CBD8
void statBook_update(void) {
    // Kept gotos: a return at each place copies the removal calls.
    StatBookScene* scene = (StatBookScene*)currentDrawingItem;
    s32 i;
    BOOL transitionDone;
    int j;
    UIRecord* sprite;

    SATURATING_INCREMENT_U16(scene->timer);
    transitionDone = FALSE;
    g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 0;
    if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_DONE) {
        goto remove;
    }

    if (scene->state == STAT_BOOK_STATE_START) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        scene->state++;
    } else if (scene->state == STAT_BOOK_STATE_OPENING) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        if (scene->statsDisplayed == 0) {
            sprite = UI_RECORD(scene, STAT_BOOK_BATTING_TAB);
            if (UI_FRAME_NUMBER(sprite->frame) >= 10) {
                sprite->playMode = UI_PLAY_STOP;
            }
            sprite = UI_RECORD(scene, STAT_BOOK_PITCHING_TAB);
            if (UI_FRAME_NUMBER(sprite->frame) >= 5) {
                sprite->playMode = UI_PLAY_STOP;
            }
        } else {
            sprite = UI_RECORD(scene, STAT_BOOK_BATTING_TAB);
            if (UI_FRAME_NUMBER(sprite->frame) >= 5) {
                sprite->playMode = UI_PLAY_STOP;
            }
            sprite = UI_RECORD(scene, STAT_BOOK_PITCHING_TAB);
            if (UI_FRAME_NUMBER(sprite->frame) >= 10) {
                sprite->playMode = UI_PLAY_STOP;
            }
        }
        sprite = UI_RECORD(scene, STAT_BOOK_TEAM_LOGO);
        if (UI_FRAME_NUMBER(sprite->frame) >= 10) {
            sprite->playMode = UI_PLAY_STOP;
        }
        if (scene->timer >= 30) {
            UI_RECORD(scene, STAT_BOOK_PAGE)->playMode = UI_PLAY_STOP;
            scene->state++;
        }
    } else if (scene->state == STAT_BOOK_STATE_IDLE) {
        if (scene->scrollIndex != g_GameLogic.scoreBook_scrollIndex) {
            g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
            scene->timer = 0;
            scene->state = STAT_BOOK_STATE_SCROLL_OUT;
        } else if (scene->teamDisplayed != g_GameLogic.scoreBook_teamDisplayed) {
            g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
            scene->timer = 0;
            scene->state = STAT_BOOK_STATE_LOGO_FADE_OUT;
        } else if (scene->statsDisplayed != g_GameLogic.scoreBook_batter_pitcherStatsDisplayed) {
            g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
            scene->timer = 0;
            scene->state = STAT_BOOK_STATE_STATS_FADE_OUT;
        } else if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_STAT_BOOK_CLOSE) {
            g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
            scene->timer = 0;
            scene->state = STAT_BOOK_STATE_CLOSING;
        }
    } else if (scene->state == STAT_BOOK_STATE_LOGO_FADE_OUT) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        transitionDone = FALSE;
        if (g_GameLogic.scoreBook_logoFadeDirectionLeft_Right == 0) {
            if (scene->timer == 1) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame = UI_FRAME(0x15);
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_FORWARD;
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame) >= 0x1F) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_STOP;
                transitionDone = TRUE;
            }
        } else {
            if (scene->timer == 1) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame = UI_FRAME(10);
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_FORWARD;
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame) >= 0x14) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_STOP;
                transitionDone = TRUE;
            }
        }
        for (i = STAT_BOOK_PLAYERS; i <= STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW; i++) {
            UI_RECORD(scene, i)->playMode = UI_PLAY_BACKWARD;
        }
        if (transitionDone) {
            scene->state = STAT_BOOK_STATE_LOGO_FADE_IN;
            scene->timer = 0;
        }
    } else if (scene->state == STAT_BOOK_STATE_LOGO_FADE_IN) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        if (scene->timer == 1) {
            int team;

            scene->teamDisplayed = g_GameLogic.scoreBook_teamDisplayed;
            if (scene->teamDisplayed == 0) {
                UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_0)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_1)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_0)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD(scene, STAT_BOOK_LOGO_TEAM_1)->flags |= UI_FLAG_VISIBLE;
            }
            team = g_GameLogic.homeTeamInd ^ scene->teamDisplayed;
            if (g_GameLogic.teamIsCPU[team] != 0) {
                overrideUIPartTexture(scene, STAT_BOOK_PLAYER_PORT, 1, STAT_BOOK_ELEMENT_PORT_TEXTURES,
                                      g_GameLogic.teamPort[team] + 4);
            } else {
                overrideUIPartTexture(scene, STAT_BOOK_PLAYER_PORT, 1, STAT_BOOK_ELEMENT_PORT_TEXTURES,
                                      g_GameLogic.teamPort[team]);
            }
            compileStatsForBook(scene);
        }
        if (g_GameLogic.scoreBook_logoFadeDirectionLeft_Right == 1) {
            if (scene->timer == 1) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame = UI_FRAME(0x1F);
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_BACKWARD;
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame) <= 0x15) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame = UI_FRAME(10);
                transitionDone = TRUE;
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_STOP;
            }
        } else {
            if (scene->timer == 1) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame = UI_FRAME(0x14);
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_BACKWARD;
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame) <= 10) {
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->frame = UI_FRAME(10);
                transitionDone = TRUE;
                UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_STOP;
            }
        }
        for (i = STAT_BOOK_PLAYERS; i <= STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW; i++) {
            UI_RECORD(scene, i)->playMode = UI_PLAY_FORWARD;
        }
        if (transitionDone) {
            scene->state = STAT_BOOK_STATE_IDLE;
            scene->timer = 0;
        }
    } else if (scene->state == STAT_BOOK_STATE_STATS_FADE_OUT) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        if (scene->timer == 1) {
            for (i = STAT_BOOK_NUMBERS; i <= STAT_BOOK_BATTING_TAB - 1; i++) {
                UI_RECORD(scene, i)->playMode = UI_PLAY_BACKWARD;
            }
        }
        if (scene->statsDisplayed == 0) {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->frame) <= 5) {
                UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->playMode = UI_PLAY_STOP;
            } else {
                UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->playMode = UI_PLAY_BACKWARD;
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->frame) >= 10) {
                UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->playMode = UI_PLAY_STOP;
            } else {
                UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->playMode = UI_PLAY_FORWARD;
            }
        } else {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->frame) <= 5) {
                UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->playMode = UI_PLAY_STOP;
            } else {
                UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->playMode = UI_PLAY_BACKWARD;
            }
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->frame) >= 10) {
                UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->playMode = UI_PLAY_STOP;
            } else {
                UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->playMode = UI_PLAY_FORWARD;
            }
        }
        if (scene->timer >= 8) {
            scene->state = STAT_BOOK_STATE_STATS_FADE_IN;
            scene->timer = 0;
        }
    } else if (scene->state == STAT_BOOK_STATE_STATS_FADE_IN) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        if (scene->timer == 1) {
            scene->statsDisplayed = g_GameLogic.scoreBook_batter_pitcherStatsDisplayed;
            for (i = STAT_BOOK_NUMBERS; i <= STAT_BOOK_BATTING_TAB - 1; i++) {
                UI_RECORD(scene, i)->playMode = UI_PLAY_FORWARD;
            }
            for (i = 0; i < STAT_BOOK_STATS; i++) {
                overrideUIPartTexture(scene, STAT_BOOK_COLUMN_ICONS + i, 1, STAT_BOOK_ELEMENT_COLUMN_ICON_TEXTURES,
                                      statBookColumnIconFrames[scene->statsDisplayed][i]);
            }
            if (scene->statsDisplayed == 0) {
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(5);
            } else {
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(0x33);
            }
            compileStatsForBook(scene);
        }
        if (scene->timer >= 8) {
            scene->state = STAT_BOOK_STATE_IDLE;
            scene->timer = 0;
        }
    } else if (scene->state == STAT_BOOK_STATE_SCROLL_OUT) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        if (scene->timer == 1) {
            for (i = STAT_BOOK_PLAYERS; i <= STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW; i++) {
                if (i != STAT_BOOK_HITS + STAT_BOOK_TOTAL_ROW && i != STAT_BOOK_RBI + STAT_BOOK_TOTAL_ROW &&
                    i != STAT_BOOK_HOME_RUNS + STAT_BOOK_TOTAL_ROW && i != STAT_BOOK_STEALS + STAT_BOOK_TOTAL_ROW &&
                    i != STAT_BOOK_STAR_HITS + STAT_BOOK_TOTAL_ROW && i != STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW) {
                    UI_RECORD(scene, i)->playMode = UI_PLAY_BACKWARD;
                }
            }
        }
        if (scene->timer >= 8) {
            scene->state = STAT_BOOK_STATE_SCROLL_IN;
            scene->timer = 0;
        }
    } else if (scene->state == STAT_BOOK_STATE_SCROLL_IN) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        if (scene->timer == 1) {
            scene->scrollIndex = g_GameLogic.scoreBook_scrollIndex;
            for (i = STAT_BOOK_PLAYERS; i <= STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW; i++) {
                UI_RECORD(scene, i)->playMode = UI_PLAY_FORWARD;
            }
            compileStatsForBook(scene);
        }
        if (scene->timer >= 8) {
            scene->state = STAT_BOOK_STATE_IDLE;
            scene->timer = 0;
        }
    } else {
        int frame;

        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 1;
        UI_RECORD(scene, STAT_BOOK_PAGE)->playMode = UI_PLAY_BACKWARD;
        frame = UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_PAGE)->frame);
        if (frame == 10) {
            UI_RECORD(scene, STAT_BOOK_TEAM_LOGO)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, STAT_BOOK_UNKNOWN_51)->playMode = UI_PLAY_BACKWARD;
            if (scene->statsDisplayed == 0) {
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(5);
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->playMode = UI_PLAY_BACKWARD;
            } else {
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(0x33);
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->playMode = UI_PLAY_FORWARD;
            }
        }
        if (frame <= statBookRowCloseFrames[0] + 5) {
            if (scene->statsDisplayed == 0) {
                UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->playMode = UI_PLAY_BACKWARD;
            } else {
                UI_RECORD(scene, STAT_BOOK_BATTING_TAB)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD(scene, STAT_BOOK_PITCHING_TAB)->playMode = UI_PLAY_FORWARD;
            }
        }
        for (i = 0; i < STAT_BOOK_VISIBLE_ROWS; i++) {
            if (frame <= statBookRowCloseFrames[i] + 5) {
                UI_RECORD(scene, STAT_BOOK_PLAYERS + i)->playMode = UI_PLAY_BACKWARD;
            }
        }
        for (i = 0; i < STAT_BOOK_STATS; i++) {
            if (frame <= statBookRowCloseFrames[i] + 5) {
                UI_RECORD_AT(scene, STAT_BOOK_COLUMN_ICONS, i)->playMode = UI_PLAY_BACKWARD;
            }
        }
        for (i = 0; i < STAT_BOOK_STATS; i++) {
            if (frame <= statBookRowCloseFrames[i] + 5) {
                for (j = 0; j < STAT_BOOK_COLUMN_SIZE; j++) {
                    UI_RECORD_AT(scene, STAT_BOOK_NUMBERS + j, i * STAT_BOOK_COLUMN_SIZE)->playMode = UI_PLAY_BACKWARD;
                }
            }
        }
        if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_PAGE)->frame) == 0) {
            goto remove;
        }
    }

    if (scene->state >= STAT_BOOK_STATE_IDLE) {
        if (scene->statsDisplayed == 0) {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame) >= 0x2D) {
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(5);
            }
        } else {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame) >= 0x5D) {
                UI_RECORD(scene, STAT_BOOK_UNKNOWN_53)->frame = UI_FRAME(0x33);
            }
        }
    }
    if (scene->scrollIndex == 0) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame) >= 0x12E ||
            UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame) < 0xCA) {
            UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame = UI_FRAME(0xCA);
        }
    } else if (scene->scrollIndex == 4) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame) >= 0xC9 ||
            UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame) < 0x65) {
            UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame = UI_FRAME(0x65);
        }
    } else {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame) >= 0x64) {
            UI_RECORD(scene, STAT_BOOK_SCROLL_ARROWS)->frame = 0;
        }
    }
    return;
remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// .text:0x0015D1D8 size:0x96C mapped:0x8079C26C
void compileStatsForBook(StatBookScene* scene) {
    s32 order[STAT_BOOK_VISIBLE_ROWS];
    s32 i;
    s32 j;
    s32 sum;
    s32 denominator;
    s32 avg;
    StatisticsBatter* batter;
    StatisticsPitcher* pitcher;
    s32 team;

    team = scene->teamDisplayed ^ g_GameLogic.homeTeamInd;
    for (i = 0; i < STAT_BOOK_VISIBLE_ROWS; i++) {
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            if (i + scene->scrollIndex == (s8)lineUpInfoStruct[team][j].battingOrder) {
                order[i] = j;
                overrideUIPartTexture(scene, STAT_BOOK_PLAYERS + i, 1, STAT_BOOK_ELEMENT_PLAYER_TEXTURES,
                                      inMemRoster[team][j].stats.CharID);
                break;
            }
        }
    }

    if (scene->statsDisplayed == 0) {
        for (i = 0; i < STAT_BOOK_VISIBLE_ROWS; i++) {
            batter = &BatterStats_P1_P2[team][order[i]];

            drawBookNumbers(scene, STAT_BOOK_HITS + i, batter->Hits, STAT_BOOK_FORMAT_INTEGER);
            drawBookNumbers(scene, STAT_BOOK_RBI + i, batter->RBI, STAT_BOOK_FORMAT_INTEGER);
            drawBookNumbers(scene, STAT_BOOK_HOME_RUNS + i, batter->HomeRuns, STAT_BOOK_FORMAT_INTEGER);
            drawBookNumbers(scene, STAT_BOOK_STEALS + i, batter->BasesStolen, STAT_BOOK_FORMAT_INTEGER);
            drawBookNumbers(scene, STAT_BOOK_STAR_HITS + i, batter->StarHitsActivated, STAT_BOOK_FORMAT_INTEGER);
            if (batter->AtBats == 0) {
                drawBookNumbers(scene, STAT_BOOK_AVERAGE + i, 0, STAT_BOOK_FORMAT_BLANK_LONG);
            } else {
                sum = batter->Hits * 10000 / batter->AtBats;
                if (sum % 10 >= 5) {
                    sum += 10;
                }
                drawBookNumbers(scene, STAT_BOOK_AVERAGE + i, sum / 10, STAT_BOOK_FORMAT_AVERAGE);
            }
        }
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].Hits;
        }
        drawBookNumbers(scene, STAT_BOOK_HITS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].RBI;
        }
        drawBookNumbers(scene, STAT_BOOK_RBI + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].HomeRuns;
        }
        drawBookNumbers(scene, STAT_BOOK_HOME_RUNS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].BasesStolen;
        }
        drawBookNumbers(scene, STAT_BOOK_STEALS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].StarHitsActivated;
        }
        drawBookNumbers(scene, STAT_BOOK_STAR_HITS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        denominator = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].Hits;
            denominator += BatterStats_P1_P2[team][j].AtBats;
        }
        avg = sum * 10000 / denominator;
        if (avg % 10 >= 5) {
            avg += 10;
        }
        drawBookNumbers(scene, STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW, avg / 10, STAT_BOOK_FORMAT_AVERAGE);
    } else {
        for (i = 0; i < STAT_BOOK_VISIBLE_ROWS; i++) {
            batter = &BatterStats_P1_P2[team][order[i]];
            pitcher = &PitcherStats_P1_P2[team][order[i]];

            drawBookNumbers(scene, STAT_BOOK_HITS + i, batter->BigPlays, STAT_BOOK_FORMAT_INTEGER);
            if (pitcher->battersFaced == 0) {
                drawBookNumbers(scene, STAT_BOOK_RBI + i, 0, STAT_BOOK_FORMAT_BLANK_SHORT);
                drawBookNumbers(scene, STAT_BOOK_HOME_RUNS + i, 0, STAT_BOOK_FORMAT_BLANK_SHORT);
                drawBookNumbers(scene, STAT_BOOK_STEALS + i, 0, STAT_BOOK_FORMAT_BLANK_SHORT);
                drawBookNumbers(scene, STAT_BOOK_STAR_HITS + i, 0, STAT_BOOK_FORMAT_BLANK_SHORT);
            } else {
                drawBookNumbers(scene, STAT_BOOK_RBI + i, pitcher->hitsAllowed, STAT_BOOK_FORMAT_INTEGER);
                drawBookNumbers(scene, STAT_BOOK_HOME_RUNS + i, pitcher->strikeouts, STAT_BOOK_FORMAT_INTEGER);
                drawBookNumbers(scene, STAT_BOOK_STEALS + i, pitcher->runsAllowed, STAT_BOOK_FORMAT_INTEGER);
                drawBookNumbers(scene, STAT_BOOK_STAR_HITS + i, pitcher->starPitchesThrown, STAT_BOOK_FORMAT_INTEGER);
            }
            if (pitcher->outsAsPitcher != 0) {
                avg = pitcher->earnedRunsAllowed * 27000 / pitcher->outsAsPitcher;
                if (avg % 10 >= 5) {
                    avg += 10;
                }
                avg = avg / 10;
            } else if (pitcher->battersFaced != 0) {
                avg = 9999;
            } else {
                avg = 0;
            }
            if (pitcher->battersFaced == 0) {
                drawBookNumbers(scene, STAT_BOOK_AVERAGE + i, 0, STAT_BOOK_FORMAT_BLANK_LONG);
            } else {
                drawBookNumbers(scene, STAT_BOOK_AVERAGE + i, avg, STAT_BOOK_FORMAT_ERA);
            }
        }
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += BatterStats_P1_P2[team][j].BigPlays;
        }
        drawBookNumbers(scene, STAT_BOOK_HITS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += PitcherStats_P1_P2[team][j].hitsAllowed;
        }
        drawBookNumbers(scene, STAT_BOOK_RBI + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += PitcherStats_P1_P2[team][j].strikeouts;
        }
        drawBookNumbers(scene, STAT_BOOK_HOME_RUNS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += PitcherStats_P1_P2[team][j].runsAllowed;
        }
        drawBookNumbers(scene, STAT_BOOK_STEALS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += PitcherStats_P1_P2[team][j].starPitchesThrown;
        }
        drawBookNumbers(scene, STAT_BOOK_STAR_HITS + STAT_BOOK_TOTAL_ROW, sum, STAT_BOOK_FORMAT_INTEGER);
        sum = 0;
        denominator = 0;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            sum += PitcherStats_P1_P2[team][j].earnedRunsAllowed;
            denominator += PitcherStats_P1_P2[team][j].outsAsPitcher;
        }
        if (denominator == 0) {
            avg = 9999;
        } else {
            avg = sum * 27000 / denominator;
            if (avg % 10 >= 5) {
                avg += 10;
            }
            avg = avg / 10;
        }
        drawBookNumbers(scene, STAT_BOOK_AVERAGE + STAT_BOOK_TOTAL_ROW, avg, STAT_BOOK_FORMAT_ERA);
    }
}

// .text:0x0015C6E4 size:0xAF4 mapped:0x8079B778
void drawBookNumbers(StatBookScene* scene, int handle, int value, int type) {
#ifdef __MWERKS__
    ((void (*)(void*))clearUITextureOverrides)(scene); // the call leaves out the handle, which is still in its register
#else
    clearUITextureOverrides(scene, handle);
#endif
    if (type == STAT_BOOK_FORMAT_BLANK_SHORT) {
        UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_ONE_DIGIT;
        overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
        overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
    } else if (type == STAT_BOOK_FORMAT_BLANK_LONG) {
        UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_THREE_DIGITS;
        overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
        overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
        overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
        overrideUIPartTexture(scene, handle, 6, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
        overrideUIPartTexture(scene, handle, 5, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
        overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_BLANK);
    } else if (type == STAT_BOOK_FORMAT_AVERAGE) {
        if (value >= 1000) {
            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_AVERAGE_PERFECT;
            overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 1);
            overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 0);
            overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 0);
            overrideUIPartTexture(scene, handle, 5, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 0);
            overrideUIPartTexture(scene, handle, 6, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 1);
            overrideUIPartTexture(scene, handle, 8, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 0);
            overrideUIPartTexture(scene, handle, 9, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 0);
            overrideUIPartTexture(scene, handle, 10, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, 0);
        } else {
            int hundreds;
            int tens;

            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_AVERAGE;
            hundreds = value / 100;
            overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            tens = value / 10 % 10;
            overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            value = value % 10;
            overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
            overrideUIPartTexture(scene, handle, 6, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            overrideUIPartTexture(scene, handle, 7, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            overrideUIPartTexture(scene, handle, 8, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
        }
    } else if (type == STAT_BOOK_FORMAT_ERA) {
        if (value >= 1000) {
            int thousands;
            int hundreds;
            int tens;

            if (value >= 10000) {
                value = 9999;
            }
            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_ERA_TWO_DIGITS;
            thousands = value / 1000;
            overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, thousands);
            hundreds = value / 100 % 10;
            overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            tens = value / 10 % 10;
            overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            value = value % 10;
            overrideUIPartTexture(scene, handle, 5, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
            overrideUIPartTexture(scene, handle, 6, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, thousands);
            overrideUIPartTexture(scene, handle, 7, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            overrideUIPartTexture(scene, handle, 9, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            overrideUIPartTexture(scene, handle, 10, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
        } else {
            int hundreds;
            int tens;

            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_ERA;
            hundreds = value / 100 % 10;
            overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            tens = value / 10 % 10;
            overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            value = value % 10;
            overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
            overrideUIPartTexture(scene, handle, 5, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            overrideUIPartTexture(scene, handle, 7, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            overrideUIPartTexture(scene, handle, 8, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
        }
    } else {
        if (type == STAT_BOOK_FORMAT_INNINGS) {
            int rem = value % 3;
            int whole = value / 3;

            if (value == 0) {
                UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_THIRDS;
                overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_THIRDS);
                overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, STAT_BOOK_DIGIT_THIRDS);
                return;
            }
            if (rem != 0) {
                if (whole >= 10) {
                    int tens;
                    int ones;

                    UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_TWO_DIGITS_THIRDS;
                    tens = whole / 10;
                    overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
                    ones = whole % 10;
                    overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, ones);
                    overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES,
                                          STAT_BOOK_DIGIT_THIRDS + rem);
                    overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
                    overrideUIPartTexture(scene, handle, 5, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, ones);
                    overrideUIPartTexture(scene, handle, 6, STAT_BOOK_ELEMENT_DIGIT_TEXTURES,
                                          STAT_BOOK_DIGIT_THIRDS + rem);
                } else if (whole != 0) {
                    UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_ONE_DIGIT_THIRDS;
                    overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, whole);
                    overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES,
                                          STAT_BOOK_DIGIT_THIRDS + rem);
                    overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, whole);
                    overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES,
                                          STAT_BOOK_DIGIT_THIRDS + rem);
                } else {
                    UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_THIRDS;
                    overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES,
                                          STAT_BOOK_DIGIT_THIRDS + rem);
                    overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES,
                                          STAT_BOOK_DIGIT_THIRDS + rem);
                }
                return;
            }
            value = whole;
        }
        if (value < 10) {
            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_ONE_DIGIT;
            overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
            overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, value);
        } else if (type == STAT_BOOK_FORMAT_TWO_DIGIT || value < 100) {
            int ones;
            int tens;

            if (value >= 100) {
                value = 99;
            }
            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_TWO_DIGITS;
            ones = value % 10;
            overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, ones);
            tens = value / 10;
            overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, ones);
            overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
        } else {
            int ones;
            int tens;
            int hundreds;

            if (value >= 1000) {
                value = 999;
            }
            UI_RECORD(scene, handle)->elementIndex = STAT_BOOK_ELEMENT_THREE_DIGITS;
            ones = value % 10;
            overrideUIPartTexture(scene, handle, 3, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, ones);
            tens = value / 10 % 10;
            overrideUIPartTexture(scene, handle, 2, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            hundreds = value / 100;
            overrideUIPartTexture(scene, handle, 1, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
            overrideUIPartTexture(scene, handle, 6, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, ones);
            overrideUIPartTexture(scene, handle, 5, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, tens);
            overrideUIPartTexture(scene, handle, 4, STAT_BOOK_ELEMENT_DIGIT_TEXTURES, hundreds);
        }
    }
}

// .text:0x0015C638 size:0xAC mapped:0x8079B6CC
void mvpBanner_init(void) {
    StatBookScene* scene = (StatBookScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, mvpBannerRecords.rec);
    if (StatsScreenScores.mvpKind == MVP_KIND_LOST) {
        UI_RECORD(scene, 0)->elementIndex = MVP_ELEMENT_BANNER_LOST;
    } else if (StatsScreenScores.mvpKind == MVP_KIND_TIE) {
        UI_RECORD(scene, 0)->elementIndex = MVP_ELEMENT_BANNER_TIE;
    }
    currentDrawingItem->func = mvpBanner_update;
}

// .text:0x0015C5F4 size:0x44 mapped:0x8079B688
void mvpBanner_update(void) {
    DrawingSceneStruct* node = currentDrawingItem;

    if (g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_SCOREBOARD) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}
