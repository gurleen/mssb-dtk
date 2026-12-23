#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_menus_dictionary
#include "menus/dictionary/dictionary.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/system/debug_menu_text.h"
#include "menus/challenge/challenge_map_models.h"
#include "main/file/dvdsys.h"
#include "main/ui/spani_default.h"
#include "main/challenge/unlocks.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/text/text.h"
#include "menus/system/yd_step.h"
#include "menus/challenge/challenge_map_actors.h"
#include "menus/options/options_ui.h"
#include "game/challenge/challenge_state.h"
#include "Dolphin/vec.h"
#include "Dolphin/mtx.h"
#include "musyx/musyx.h"
#include "Dolphin/gx.h"
#include <string.h>
#include "HugeAnimStruct.h"
#include "menus/challenge/challenge_window_ui.h"
#include "main/ui/ui_records.h"
#include "main/sound/sound_setup.h"
#include "main/system/memory_stack.h"
#include "main/model/model.h"
#include "menus/system/menu_screen.h"
#include "main/ui/scene_transition.h"
#include "main/file/assets.h"
#include "main/frontend/menu_header.h"
#include "main/file/dvd_cancel.h"
#include "menus/challenge/challenge_work.h"
#include "menus/system/menu_utils.h"
#include "main/sound/menu_music.h"
#include "main/sound/menu_sound.h"
#include "menus/challenge/challenge_board.h"
#include "menus/challenge/challenge_message.h"
#include "menus/challenge/challenge_common.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/system/menu_camera.h"
#include "static/menu_control.h"

// Frames the largeMenuTable timer waits for a show or hide to finish.
#define DICTIONARY_WAIT_FRAMES 0x10
// String indexes in TEXT_BANK_RECORDS (not bank ids) for the intro title and the intro text, each + entry row.
#define DICTIONARY_TEXT_INTRO_TITLE_BASE 0x213
#define DICTIONARY_TEXT_INTRO_BASE 0x215

// Groups of dictionaryRowLayout, as largeMenuTable->flags indexes them. Group 1 has no entries here.
enum {
    DICTIONARY_GROUP_FRAME = 0,           // the window, the bottom panel and the category tabs
    DICTIONARY_GROUP_INTRO = 2,           // the book, and the intro text and title of the category page
    DICTIONARY_GROUP_LIST = 3,            // the entry list: its rows, title, buttons and description
    DICTIONARY_GROUP_CATEGORY_CURSOR = 4, // the cursor on the category page
    DICTIONARY_GROUP_LIST_CURSOR = 5,     // the cursor on the entry list
    DICTIONARY_GROUP_PAGE_COUNTER = 6,    // the page counter of an entry
};

// menu_camera.c gives it a Mtx parameter, which no caller passes.
void menuCamera_snapToPreset(void);

static u8 dictionaryDebugDrawEnabled[0x358];

DebugMenuText debugMenuText_dictionary = {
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

// First string for each entry.
s16 dictionaryEntryFirstTextIDs[232] = {
    232, 234, 235, 236, 237, 239, 240, 241, 242, 243, 244, 245,
    248, 249, 255, 257, 259, 260, 261, 262, 263, 265, 266, 267,
    268, 269, 270, 273, 274, 275, 277, 278, 279, 281, 282, 283,
    284, 285, 286, 287, 288, 289, 290, 291, 292, 293, 294, 296,
    297, 298, 299, 300, 301, 302, 303, 304, 305, 307, 308, 309,
    310, 311, 312, 313, 315, 316, 317, 318, 319, 320, 322, 323,
    324, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 336,
    345, 346, 348, 349, 350, 351, 352, 353, 354, 355, 356, 357,
    358, 359, 360, 361, 362, 363, 365, 366, 367, 368, 369, 370,
    371, 372, 373, 374, 376, 377, 379, 380, 381, 382, 383, 384,
    387, 389, 391, 392, 393, 394, 395, 396, 397, 399, 400, 401,
    402, 404, 405, 406, 407, 408, 409, 410, 411, 412, 413, 414,
    417, 420, 422, 423, 424, 425, 426, 428, 429, 430, 431, 432,
    433, 434, 435, 436, 437, 438, 440, 441, 442, 444, 446, 447,
    448, 450, 451, 452, 453, 455, 457, 461, 462, 463, 464, 466,
    467, 468, 469, 471, 474, 475, 476, 477, 478, 479, 480, 481,
    483, 485, 486, 488, 489, 490, 491, 493, 495, 496, 498, 503,
    504, 505, 506, 507, 508, 509, 510, 511, 512, 513, 514, 515,
    516, 517, 518, 519, 520, 521, 522, 523, 524, 525, 526, 527,
    528, 529, 530, 0,
};

// Number of pages per entry.
s16 dictionaryEntryPageCounts[232] = {
    2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 5, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 9, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1,
    2, 2, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2,
    2, 2, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 2, 2, 1, 1,
    2, 1, 1, 1, 2, 2, 1, 1, 1, 1, 2, 1, 1, 1, 2, 3, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 2, 1, 1, 1, 2, 1, 1, 2, 5, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
};

// First entry in each category.
s16 dictionaryCategoryFirstEntries[12] = {
    0, 26, 52, 106, 140, 145, 193, 195, 196, 210, 213, 0,
};

char dictionaryCategoryLetters[12][2] = {
    "A", "K", "S", "T", "N", "H", "M", "Y", "R", "W", "D", "",
};

u32 recordsBookTexturesFileDescriptor[4] = {
    ASSET_TEX_RECORDS_BOOK,
};

u32 RecordsBookFiles[2][4] = {
    { ASSET_TEXT_RECORDS },
    { ASSET_PROP_CHALLENGE_MAP_TOADSWORTH },
};

UIRecordDescriptor dictionaryUIRecords[49] = {
    { 0, 19, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    UI_DESC(EU_VALUE(292, US_JP_DEMO(291, 287, 286)), UI_DESC_STOPPED, 20, UI_NO_PARENT, 1, 0),
    UI_DESC(24, UI_DESC_STOPPED, 17, UI_NO_PARENT, 10, 0),
    UI_DESC(13, UI_DESC_STOPPED, 19, UI_NO_PARENT, 10, 0),
    UI_DESC(17, UI_DESC_STOPPED, 8, UI_NO_PARENT, 10, 0),
    UI_DESC(26, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0),
    UI_DESC(26, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0),
    UI_DESC(26, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0),
    UI_DESC(26, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0),
    UI_DESC(26, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0),
    UI_DESC(18, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0),
    UI_DESC(16, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0),
    UI_DESC(27, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0),
    UI_DESC(27, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0),
    { 0, 29, { 100.0f, 50.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(20, UI_DESC_STOPPED, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(23, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0),
    { 0, 19, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { 0, 22, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { 0, 28, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 6, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { 0, 25, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { 0, 21, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 15, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 15, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 15, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, 14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0.0f, FALSE, 1, 0 },
    UI_DESC(7, UI_DESC_STOPPED, 7, UI_NO_PARENT, 10, 0),
    UI_DESC(6, UI_DESC_STOPPED, 7, 43, 10, 0),
    UI_DESC(8, UI_DESC_STOPPED, 7, 43, 10, 0),
    UI_DESC(9, UI_DESC_STOPPED, 7, 45, 10, 0),
    UI_DESC(9, UI_DESC_STOPPED, 7, 45, 10, 1),
    { UI_DESC_END },
};

MenuEntryDef dictionaryRowLayout[43] = {
    { dictionary_hideLayoutRecord, 0, 0, 0, 27, 0, 0 },
    { dictionary_updateStaticRecord, 1, 0, 0, 1, 0, 0 },
    { dictionary_updateWindow, 2, 0, 0, 2, 0, 0 },
    { dictionary_updateBottomPanel, 3, 0, 0, 3, 0, 0 },
    { dictionary_updateTitleBar, 4, 0, 3, 4, 0, 0 },
    { dictionary_updateListRowPanel, 5, 0, 3, 5, 0, 0 },
    { dictionary_updateListRowPanel, 6, 1, 3, 6, 0, 0 },
    { dictionary_updateListRowPanel, 7, 2, 3, 7, 0, 0 },
    { dictionary_updateListRowPanel, 8, 3, 3, 8, 0, 0 },
    { dictionary_updateListRowPanel, 9, 4, 3, 9, 0, 0 },
    { dictionary_updateBook, 10, 0, 2, 10, 0, 0 },
    { dictionary_updateNextPageButton, 11, 0, 3, 11, 0, 0 },
    { dictionary_updateScrollArrows, 12, 0, 3, 12, 0, 0 },
    { dictionary_updateScrollArrows2, 13, 1, 3, 13, 0, 0 },
    { dictionary_updateListCursor, 14, 0, 5, 14, 0, 0 },
    { dictionary_updateCategoryTab, 15, 0, 0, 15, 0, 0 },
    { dictionary_updateCategoryTab, 16, 1, 0, 16, 0, 0 },
    { dictionary_updateCategoryTab, 17, 2, 0, 17, 0, 0 },
    { dictionary_updateCategoryTab, 18, 3, 0, 18, 0, 0 },
    { dictionary_updateCategoryTab, 19, 4, 0, 19, 0, 0 },
    { dictionary_updateCategoryTab, 20, 5, 0, 20, 0, 0 },
    { dictionary_updateCategoryTab, 21, 6, 0, 21, 0, 0 },
    { dictionary_updateCategoryTab, 22, 7, 0, 22, 0, 0 },
    { dictionary_updateCategoryTab, 23, 8, 0, 23, 0, 0 },
    { dictionary_updateCategoryTab, 24, 9, 0, 24, 0, 0 },
    { dictionary_updateCategoryTab, 25, 10, 0, 25, 0, 0 },
    { dictionary_updateCategoryCursor, 26, 0, 4, 26, 0, 0 },
    { dictionary_updateIntroText, 27, 0, 2, 32, 6, 0 },
    { dictionary_updateIntroText, 28, 1, 2, 33, 7, 0 },
    { dictionary_updateIntroTitle, 29, 0, 2, 34, 0, 0 },
    { dictionary_updateIntroTitle, 30, 1, 2, 35, 1, 0 },
    { dictionary_updateEntryTitle, 31, 0, 3, 36, 2, 0 },
    { dictionary_updateListRow, 32, 0, 3, 37, 0, 0 },
    { dictionary_updateListRow, 33, 1, 3, 38, 1, 0 },
    { dictionary_updateListRow, 34, 2, 3, 39, 2, 0 },
    { dictionary_updateListRow, 35, 3, 3, 40, 3, 0 },
    { dictionary_updateListRow, 36, 4, 3, 41, 4, 0 },
    { dictionary_updateDescription, 37, 0, 3, 42, 8, 0 },
    { dictionary_updatePageCounterRoot, 38, 0, 6, 43, 0, 0 },
    { dictionary_updatePageCounterWindow, 39, 0, 6, 44, 0, 0 },
    { dictionary_updatePageDigitsRoot, 40, 0, 6, 45, 0, 0 },
    { dictionary_updatePageTotal, 41, 0, 6, 46, 0, 0 },
    { dictionary_updatePageNumber, 42, 0, 6, 47, 0, 0 },
};

enum {
    DICTIONARY_ENTRY_COUNT = ARRAY_COUNT(dictionaryEntryPageCounts) - 1,
    DICTIONARY_CATEGORY_COUNT = ARRAY_COUNT(dictionaryCategoryFirstEntries) - 1,
};

// menuControlVariables->currentState of dictionaryScreen. Step 11 is unused, and nothing sets
// OPEN_DEBUG_MENU.
enum {
    DICTIONARY_STEP_LOAD = 0,
    DICTIONARY_STEP_WAIT_LOAD = 1,
    DICTIONARY_STEP_START = 2,
    DICTIONARY_STEP_WAIT_FADE_IN = 3,
    DICTIONARY_STEP_WAIT_CATEGORIES = 4,
    DICTIONARY_STEP_SELECT_CATEGORY = 5,
    DICTIONARY_STEP_CONFIRM_CATEGORY = 6,
    DICTIONARY_STEP_WAIT_CATEGORIES_HIDDEN = 7,
    DICTIONARY_STEP_CANCEL = 8,
    DICTIONARY_STEP_OPEN_LIST = 9,
    DICTIONARY_STEP_WAIT_LIST = 10,
    DICTIONARY_STEP_SELECT_ENTRY = 12,
    DICTIONARY_STEP_CLOSE_LIST = 13,
    DICTIONARY_STEP_WAIT_LIST_HIDDEN = 14,
    DICTIONARY_STEP_ENTRY_CHANGED = 15,
    DICTIONARY_STEP_WAIT_HIDDEN = 16,
    DICTIONARY_STEP_WAIT_FADE_OUT = 17,
    DICTIONARY_STEP_EXIT = 18,
    DICTIONARY_STEP_OPEN_DEBUG_MENU = 19,
    DICTIONARY_STEP_WAIT_DEBUG_MENU = 20,
};

static inline s16 dictionaryPageCount(void) {
    return dictionaryEntryPageCounts[menuWork->listCursorRow + menuWork->listFirstEntry];
}

// .text:0x00058510 size:0x2C mapped:0x806975A4
void dictionary_hideLayoutRecord(TextScene *scene, MenuEntry *entry) {
    ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
}

// .text:0x00058470 size:0xA0 mapped:0x80697504
void dictionary_updateStaticRecord(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_INIT_UNUSED:
    case ENTRY_STATE_HIDE:
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    case ENTRY_STATE_SHOW:
        entry->state = ENTRY_STATE_SHOWN;
        break;
    }
}

// .text:0x00058328 size:0x148 mapped:0x806973BC
void dictionary_updateWindow(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x000581E0 size:0x148 mapped:0x80697274
void dictionary_updateBottomPanel(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x00058098 size:0x148 mapped:0x8069712C
void dictionary_updateTitleBar(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x00057F50 size:0x148 mapped:0x80696FE4
void dictionary_updateBook(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x00057BF8 size:0x358 mapped:0x80696C8C
void dictionary_updateListRowPanel(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->frame = 0;
        moveUIRecordToPart(scene, 0x1E, entry->row, entry->row + 5);
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWING;
        break;
    case ENTRY_STATE_SHOWING: {
        s32 selected = menuWork->listCursorRow;
        if (selected == entry->row) {
            if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) >= 20) {
                ENTRY_RECORD(scene, entry)->frame = UI_FRAME(20);
                ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_STOP;
                entry->state = ENTRY_STATE_SHOWN;
            }
        } else {
            if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) >= 10) {
                ENTRY_RECORD(scene, entry)->frame = UI_FRAME(10);
                ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_STOP;
                entry->state = ENTRY_STATE_SHOWN;
            }
        }
        break;
    }
    case ENTRY_STATE_SHOWN: {
        s32 selected = menuWork->listCursorRow;
        if (selected == entry->row) {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
            if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) >= 20) {
                ENTRY_RECORD(scene, entry)->frame = UI_FRAME(20);
            }
        } else {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
            if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) <= 10) {
                ENTRY_RECORD(scene, entry)->frame = UI_FRAME(10);
            }
        }
        break;
    }
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) == 0) {
            ENTRY_RECORD(scene, entry)->frame = 0;
        }
        break;
    }
}

// .text:0x000579B4 size:0x244 mapped:0x80696A48
void dictionary_updateNextPageButton(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        if (dictionaryPageCount() >= 2) {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        } else {
            ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        }
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_SHOWN:
        if (dictionaryPageCount() >= 2) {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        } else {
            ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        }
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x0005786C size:0x148 mapped:0x80696900
void dictionary_updateScrollArrows(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x00057724 size:0x148 mapped:0x806967B8
void dictionary_updateScrollArrows2(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_RELOAD:
    case 0x24:
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x0005754C size:0x1D8 mapped:0x806965E0
void dictionary_updateListCursor(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        moveUIRecordToPart(scene, 0x1D, menuWork->listCursorRow, 0x0E);
        ENTRY_RECORD(scene, entry)->frame = 0;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_SHOWN:
        moveUIRecordToPart(scene, 0x1D, menuWork->listCursorRow, 0x0E);
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOWING_END:
        break;
    }
}

// .text:0x00057294 size:0x2B8 mapped:0x80696328
void dictionary_updateCategoryTab(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        moveUIRecordToPart(scene, 0x1B, entry->row, entry->row + 0xF);
        ENTRY_RECORD(scene, entry)->frame = 0;
        overrideUIPartTexture(scene, entry->handle, 1, 0x15, entry->row);
        entry->timer = entry->row;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        if (entry->timer-- <= 0) {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
            entry->state = ENTRY_STATE_SHOWING;
        }
        break;
    case ENTRY_STATE_SHOWING:
        if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) >= 5) {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_STOP;
            entry->state = ENTRY_STATE_SHOWN;
        }
        break;
    case ENTRY_STATE_SHOWN: {
        s32 selected = menuWork->dictionaryCategory;
        if (selected == entry->row) {
            if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) >= 0xF) {
                ENTRY_RECORD(scene, entry)->frame = UI_FRAME(0xF);
            } else {
                ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
            }
        } else {
            if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) <= 5) {
                ENTRY_RECORD(scene, entry)->frame = UI_FRAME(5);
            } else {
                ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
            }
        }
        break;
    }
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->frame = 0;
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x000570E4 size:0x1B0 mapped:0x80696178
void dictionary_updateCategoryCursor(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        ENTRY_RECORD(scene, entry)->frame = 0;
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        moveUIRecordToPart(scene, 0x1C, menuWork->dictionaryCategory, 0x1A);
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_SHOWN:
        moveUIRecordToPart(scene, 0x1C, menuWork->dictionaryCategory, 0x1A);
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    }
}

// .text:0x00056E8C size:0x258 mapped:0x80695F20
void dictionary_updateIntroText(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->alpha = 0;
        entry->textChannel = text_initializeNewChannel((UnkText988Arg *)scene, entry->handle, (u16)entry->index, TEXT_BANK_RECORDS,
                                                       DICTIONARY_TEXT_INTRO_BASE, 0);
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, entry->row + DICTIONARY_TEXT_INTRO_BASE);
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_SHOWING;
        break;
    case ENTRY_STATE_SHOWING:
        entry->alpha = entry->alpha + (0xFF - entry->alpha) / 4;
        entry->alpha = entry->alpha + 1;
        if (entry->alpha > 0xFF) {
            entry->alpha = 0xFF;
        }
        if (entry->alpha >= 0xFF) {
            entry->state = ENTRY_STATE_SHOWN;
        }
        break;
    case ENTRY_STATE_SHOWN:
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        entry->alpha = entry->alpha + (-entry->alpha) / 4;
        entry->alpha = entry->alpha - 1;
        if (entry->alpha < 0) {
            entry->alpha = 0;
        }
        break;
    }

    screenTextArray.blocks[entry->textChannel].justify = TEXT_JUSTIFY_CENTER;
    ENTRY_RECORD(scene, entry)->rgba = (ENTRY_RECORD(scene, entry)->rgba & ~0xFF) | entry->alpha;
}

// .text:0x00056C34 size:0x258 mapped:0x80695CC8
void dictionary_updateIntroTitle(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->alpha = 0;
        entry->textChannel = text_initializeNewChannel((UnkText988Arg *)scene, entry->handle, (u16)entry->index, TEXT_BANK_RECORDS,
                                                       DICTIONARY_TEXT_INTRO_TITLE_BASE, 0);
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, entry->row + DICTIONARY_TEXT_INTRO_TITLE_BASE);
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_SHOWING;
        break;
    case ENTRY_STATE_SHOWING:
        entry->alpha = entry->alpha + (0xFF - entry->alpha) / 4;
        entry->alpha = entry->alpha + 1;
        if (entry->alpha > 0xFF) {
            entry->alpha = 0xFF;
        }
        if (entry->alpha >= 0xFF) {
            entry->state = ENTRY_STATE_SHOWN;
        }
        break;
    case ENTRY_STATE_SHOWN:
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        entry->alpha = entry->alpha + (-entry->alpha) / 4;
        entry->alpha = entry->alpha - 1;
        if (entry->alpha < 0) {
            entry->alpha = 0;
        }
        break;
    }

    screenTextArray.blocks[entry->textChannel].justify = TEXT_JUSTIFY_CENTER;
    ENTRY_RECORD(scene, entry)->rgba = (ENTRY_RECORD(scene, entry)->rgba & ~0xFF) | entry->alpha;
}

// .text:0x0005699C size:0x298 mapped:0x80695A30
void dictionary_updateEntryTitle(TextScene *scene, MenuEntry *entry) {
    s16 stringIndex;

    takeRequestedState(entry);
    stringIndex = (s16)(menuWork->listFirstEntry + menuWork->listCursorRow);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->alpha = 0;
        entry->textChannel = text_initializeNewChannel((UnkText988Arg *)scene, entry->handle, (u16)entry->index, TEXT_BANK_RECORDS,
                                                       0, 0);
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        entry->state = ENTRY_STATE_SHOWING;
        break;
    case ENTRY_STATE_SHOWING:
        entry->alpha = entry->alpha + (0xFF - entry->alpha) / 4;
        entry->alpha = entry->alpha + 1;
        if (entry->alpha > 0xFF) {
            entry->alpha = 0xFF;
        }
        if (entry->alpha >= 0xFF) {
            entry->state = ENTRY_STATE_SHOWN;
        }
        break;
    case ENTRY_STATE_SHOWN:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        entry->alpha = entry->alpha + (-entry->alpha) / 4;
        entry->alpha = entry->alpha - 1;
        if (entry->alpha < 0) {
            entry->alpha = 0;
        }
        break;
    }

    screenTextArray.blocks[entry->textChannel].justify = TEXT_JUSTIFY_CENTER;
    ENTRY_RECORD(scene, entry)->rgba = (ENTRY_RECORD(scene, entry)->rgba & ~0xFF) | entry->alpha;
}

// .text:0x00056688 size:0x314 mapped:0x8069571C
void dictionary_updateListRow(TextScene *scene, MenuEntry *entry) {
    s16 stringIndex;
    s32 ret;

    takeRequestedState(entry);
    stringIndex = (s16)((menuWork->listFirstEntry + entry->row) % menuWork->listEntryCount);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->alpha = 0;
        entry->textChannel = text_initializeNewChannel((UnkText988Arg *)scene, entry->handle, (u16)entry->index, TEXT_BANK_RECORDS,
                                                       0, 1);
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        entry->state = ENTRY_STATE_SHOWING;
        break;
    case ENTRY_STATE_SHOWING:
        entry->alpha = entry->alpha + (0xFF - entry->alpha) / 4;
        entry->alpha = entry->alpha + 1;
        if (entry->alpha > 0xFF) {
            entry->alpha = 0xFF;
        }
        if (entry->alpha >= 0xFF) {
            entry->state = ENTRY_STATE_SHOWN;
        }
        break;
    case ENTRY_STATE_SHOWN:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        entry->alpha = entry->alpha + (-entry->alpha) / 4;
        entry->alpha = entry->alpha - 1;
        if (entry->alpha < 0) {
            entry->alpha = 0;
        }
        break;
    }

    if (entry->row == menuWork->listCursorRow) {
        ret = getUIPartColor(scene, 0x25, 0, 1);
    } else {
        ret = getUIPartColor(scene, 0x26, 0, 0);
    }
    ENTRY_RECORD(scene, entry)->rgba = (ret & ~0xFF) | (ENTRY_RECORD(scene, entry)->rgba & 0xFF);
    screenTextArray.blocks[entry->textChannel].justify = TEXT_JUSTIFY_LEFT;
    ENTRY_RECORD(scene, entry)->rgba = (ENTRY_RECORD(scene, entry)->rgba & ~0xFF) | entry->alpha;
}

// .text:0x000563C0 size:0x2C8 mapped:0x80695454
void dictionary_updateDescription(TextScene *scene, MenuEntry *entry) {
    s16 stringIndex;

    takeRequestedState(entry);
    stringIndex = (s16)(menuWork->dictionaryPage + dictionaryEntryFirstTextIDs[menuWork->listFirstEntry + menuWork->listCursorRow]);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->alpha = 0;
        entry->textChannel = text_initializeNewChannel((UnkText988Arg *)scene, entry->handle, (u16)entry->index, TEXT_BANK_RECORDS,
                                               dictionaryEntryFirstTextIDs[0], 0);
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        entry->state = ENTRY_STATE_SHOWING;
        break;
    case ENTRY_STATE_SHOWING:
        entry->alpha = entry->alpha + (0xFF - entry->alpha) / 4;
        entry->alpha = entry->alpha + 1;
        if (entry->alpha > 0xFF) {
            entry->alpha = 0xFF;
        }
        if (entry->alpha >= 0xFF) {
            entry->state = ENTRY_STATE_SHOWN;
        }
        break;
    case ENTRY_STATE_SHOWN:
        text_setPtrToWhereCharsAreStored(entry->textChannel, TEXT_BANK_RECORDS, stringIndex);
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        entry->alpha = entry->alpha + (-entry->alpha) / 4;
        entry->alpha = entry->alpha - 1;
        if (entry->alpha < 0) {
            entry->alpha = 0;
        }
        break;

    }

    screenTextArray.blocks[entry->textChannel].justify = TEXT_JUSTIFY_LEFT;
    screenTextArray.blocks[entry->textChannel].verticalAlign = TEXT_ALIGN_MIDDLE;
    ENTRY_RECORD(scene, entry)->rgba = (ENTRY_RECORD(scene, entry)->rgba & ~0xFF) | entry->alpha;
}

// .text:0x00056160 size:0x260 mapped:0x806951F4
void dictionary_updatePageCounterRoot(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
    case ENTRY_STATE_RELOAD:
        if (dictionaryPageCount() > 1) {
            ENTRY_RECORD(scene, entry)->frame = 0;
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        } else {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        }
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        if (dictionaryPageCount() > 1) {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
            entry->state = ENTRY_STATE_HIDING;
        } else {
            ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        }
        break;
    case ENTRY_STATE_HIDING:
        if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) == 0) {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_STOP;
            entry->state = ENTRY_STATE_HIDDEN;
        }
        break;
    case ENTRY_STATE_HIDDEN:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        break;
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x00055FD8 size:0x188 mapped:0x8069506C
void dictionary_updatePageCounterWindow(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
    case ENTRY_STATE_RELOAD:
        if (dictionaryPageCount() > 1) {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        } else {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
        }
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        entry->timer = 10;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING: {
        s16 timer = entry->timer;

        entry->timer = timer - 1;
        if (timer <= 0) {
            ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        }
        break;
    }
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x00055DD8 size:0x200 mapped:0x80694E6C
void dictionary_updatePageDigitsRoot(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
    case ENTRY_STATE_RELOAD:
    case ENTRY_STATE_REFRESH:
        if (dictionaryPageCount() > 1) {
            ENTRY_RECORD(scene, entry)->frame = 0;
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        } else {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_FORWARD;
        }
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_BACKWARD;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING:
        if (UI_FRAME_NUMBER(ENTRY_RECORD(scene, entry)->frame) == 0) {
            ENTRY_RECORD(scene, entry)->playMode = UI_PLAY_STOP;
            entry->state = ENTRY_STATE_HIDDEN;
        }
        break;
    case ENTRY_STATE_HIDDEN:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        break;
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x00055C5C size:0x17C mapped:0x80694CF0
void dictionary_updatePageTotal(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
    case ENTRY_STATE_RELOAD:
    case ENTRY_STATE_REFRESH: {
        s16 value = dictionaryPageCount();

        if (value > 1) {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
            ENTRY_RECORD(scene, entry)->frame = (u32)((s32)(value - 1) << 16);
        }
        entry->state = ENTRY_STATE_SHOWN;
        break;
    }
    case ENTRY_STATE_HIDE:
        entry->timer = 10;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING: {
        s16 timer = entry->timer;

        entry->timer = timer - 1;
        if (timer <= 0) {
            ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        }
        break;
    }
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x00055AD4 size:0x188 mapped:0x80694B68
void dictionary_updatePageNumber(TextScene *scene, MenuEntry *entry) {
    takeRequestedState(entry);
    switch (entry->state) {
    case ENTRY_STATE_INIT:
        ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        entry->state = ENTRY_STATE_IDLE;
        break;
    case ENTRY_STATE_SHOW:
    case ENTRY_STATE_RELOAD:
    case ENTRY_STATE_REFRESH:
        if (dictionaryPageCount() > 1) {
            ENTRY_RECORD(scene, entry)->flags |= UI_FLAG_VISIBLE;
            ENTRY_RECORD(scene, entry)->frame = (u32)((s32)menuWork->dictionaryPage << 16);
        }
        entry->state = ENTRY_STATE_SHOWN;
        break;
    case ENTRY_STATE_HIDE:
        entry->timer = 10;
        entry->state = ENTRY_STATE_HIDING;
        break;
    case ENTRY_STATE_HIDING: {
        s16 timer = entry->timer;

        entry->timer = timer - 1;
        if (timer <= 0) {
            ENTRY_RECORD(scene, entry)->flags &= ~UI_FLAG_VISIBLE;
        }
        break;
    }
    case ENTRY_STATE_SHOWN:
        break;
    }
}

// .text:0x00055A40 size:0x94 mapped:0x80694AD4
void dictionary_close(void) {
    menuWork->slotTaskExit = TRUE;
    restoreMenuHeapMarks();
    resetGameStadiumStateOnExit();
    popAllButCommonSoundGroup();
    freeMemoryBlock(audioFileDescriptors.files[4]);
    freeUIContainer(10);
    if (screenTextArray.textBanks[TEXT_BANK_RECORDS] != NULL) {
        freeMemoryBlock(screenTextArray.textBanks[TEXT_BANK_RECORDS]);
        screenTextArray.textBanks[TEXT_BANK_RECORDS] = NULL;
    }
    menuControlPtr->_34 = 0;
}

// .text:0x0005597C size:0xC4 mapped:0x80694A10
s32 dictionary_getSelectedCategory(void) {
    s32 category;
    s32 entry = menuWork->listFirstEntry + menuWork->listCursorRow;

    if (entry < 26) {
        category = 0;
    } else if (entry < 52) {
        category = 1;
    } else if (entry < 106) {
        category = 2;
    } else if (entry < 140) {
        category = 3;
    } else if (entry < 145) {
        category = 4;
    } else if (entry < 193) {
        category = 5;
    } else if (entry < 195) {
        category = 6;
    } else if (entry < 196) {
        category = 7;
    } else if (entry < 210) {
        category = 8;
    } else if (entry < 213) {
        category = 9;
    } else {
        category = 10;
    }
    return category;
}

static inline void finishDictionaryFrame(void) {
    if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_CHARACTERS) {
        if (challengeState->screenMode != CHALLENGE_SCREEN_MODE_NO_ACTORS) {
            mapActors_updateModels();
        }
        updateMenuSceneCamera();
        if (challengeState->screenMode != CHALLENGE_SCREEN_MODE_NO_ACTORS) {
            updateMenuSceneActors();
        }
    }
#if VERSION >= VERSION_JP // the demos don't set this after drawing the models
    GXSetZCompLoc(FALSE);
#endif
}

void dictionaryScreen(void) {
    DrawingSceneStruct *item = currentDrawingItem;
    Static_MSSB_Data *stats = &Static_Stats_Tables;
    MenuTableTask *task;
    MenuEntry *entry;
    int i;
    s16 pageCount;
    E(u16, INPUT_BUTTON) buttons;
    Vec origin;

    menuWork = &menuWorkBuffer;
    challengeState = &g_Challenge;
    superstarFlagsPtr = (UnlockFlags *)superstarUnlocked;
    menuControlPtr = &g_MenuControl;
    largeMenuTable = &menuWorkBuffer.large;
    smallMenuTable = &menuWorkBuffer.small;

    if ((s32)g_PadInput[menuWork->activePort].repeatDelay == 0xC) {
        g_PadInput[menuWork->activePort].rep |= g_PadInput[menuWork->activePort].hold;
    }

    switch (menuControlVariables->currentState) {
    case DICTIONARY_STEP_LOAD:
        memset(&menuWorkBuffer, 0, sizeof(menuWorkBuffer));
        menuTables_reset();
        menuWork->cameraUnbounded = 1;
        menuCamera_setPreset(0);
        menuCamera_setFollowSlot(MENU_CAM_FOLLOW_NONE);
        menuCamera_setEyeFollowsSlot(FALSE);
        menuCamera_snapToPreset();
        g_d_GameSettings.StadiumID = STADIUM_ID_MARIO_STADIUM;
        menuWork->activePort = stats->playerNumberByPort[0];
        task = (MenuTableTask *)insertSceneTask(dictionary_loadTask, 2);
        task->phase = 0;
        item->state = 0;
        setTextSkipPorts(0, -1, -1, -1);
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_LOAD;
        break;

    case DICTIONARY_STEP_WAIT_LOAD:
        if (item->state == 1) {
            menuControlVariables->currentState = DICTIONARY_STEP_START;
        }
        break;

    case DICTIONARY_STEP_START:
        insertSceneTask(dictionaryMusicTask, 2);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        mapActors_reset();
        insertSceneTask(mapActors_updateTask, 2);
        origin.x = origin.y = origin.z = 0.0f;
        mapActor_placeFacingCenter(0, &origin, 0.0f);
        mapActor_setState(0, 0);
        largeMenuTable->closeRequested = FALSE;
        menuNumber.screen = MENU_HEADER_DICTIONARY;
        menuNumber.prevLabel = menuNumber.label;
        menuNumber.label = menuHeaderScreens[MENU_HEADER_DICTIONARY].label;
        insertSceneTask(initMenuHeaderScene, 0);
        task = (MenuTableTask *)insertSceneTask(dictionary_updateUITask, 0);
        task->state = 0;
        task->_1E = 0;
        // largeMenuTable_addEntries, written out: this copy has to index the layout directly.
        for (i = 0; i < ARRAY_COUNT(dictionaryRowLayout); i++) {
            entry = &largeMenuTable->entries[dictionaryRowLayout[i].group][dictionaryRowLayout[i].slot];
            entry->update = dictionaryRowLayout[i].update;
            entry->slot = dictionaryRowLayout[i].slot;
            entry->row = dictionaryRowLayout[i].row;
            entry->group = dictionaryRowLayout[i].group;
            entry->handle = dictionaryRowLayout[i].handle;
            entry->index = dictionaryRowLayout[i].index;
        }
        largeMenuTable->flags[MENU_REQUEST_INIT][DICTIONARY_GROUP_FRAME] = 1;
        largeMenuTable->flags[MENU_REQUEST_INIT][1] = 1;
        largeMenuTable->flags[MENU_REQUEST_INIT][DICTIONARY_GROUP_INTRO] = 1;
        largeMenuTable->flags[MENU_REQUEST_INIT][DICTIONARY_GROUP_LIST] = 1;
        largeMenuTable->flags[MENU_REQUEST_INIT][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
        menuWork->prevDictionaryCategory = 0;
        menuWork->dictionaryCategory = 0;
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_FADE_IN;
        break;

    case DICTIONARY_STEP_WAIT_FADE_IN:
        if (sceneTransition.done != 0) {
            largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_FRAME] = 1;
            largeMenuTable->flags[MENU_REQUEST_SHOW][1] = 1;
            largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_INTRO] = 1;
            largeMenuTable->timer = DICTIONARY_WAIT_FRAMES;
            menuControlVariables->currentState = DICTIONARY_STEP_WAIT_CATEGORIES;
        }
        break;

    case DICTIONARY_STEP_WAIT_CATEGORIES:
        if (largeMenuTable->timer-- == 0) {
            largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_CATEGORY_CURSOR] = 1;
            menuControlVariables->currentState = DICTIONARY_STEP_SELECT_CATEGORY;
        }
        break;

    case DICTIONARY_STEP_SELECT_CATEGORY:
        if (g_PadInput[menuWork->activePort].rep == PAD_BUTTON_LEFT) {
            menuWork->prevDictionaryCategory = menuWork->dictionaryCategory;
            menuWork->dictionaryCategory = (menuWork->dictionaryCategory + DICTIONARY_CATEGORY_COUNT - 1) % DICTIONARY_CATEGORY_COUNT;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (g_PadInput[menuWork->activePort].rep == PAD_BUTTON_RIGHT) {
            menuWork->prevDictionaryCategory = menuWork->dictionaryCategory;
            menuWork->dictionaryCategory = (menuWork->dictionaryCategory + 1) % DICTIONARY_CATEGORY_COUNT;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
        buttons = g_PadInput[menuWork->activePort].trg;
        if (buttons & PAD_BUTTON_A) {
            menuControlVariables->currentState = DICTIONARY_STEP_CONFIRM_CATEGORY;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        } else if (buttons & PAD_BUTTON_B) {
            menuControlVariables->currentState = DICTIONARY_STEP_CANCEL;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        }
        break;

    case DICTIONARY_STEP_CONFIRM_CATEGORY:
        largeMenuTable->flags[MENU_REQUEST_HIDE][1] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_INTRO] = 1;
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_CATEGORIES_HIDDEN;
        largeMenuTable->timer = DICTIONARY_WAIT_FRAMES;
        break;

    case DICTIONARY_STEP_WAIT_CATEGORIES_HIDDEN:
        if (largeMenuTable->timer-- == 0) {
            menuControlVariables->currentState = DICTIONARY_STEP_OPEN_LIST;
        }
        break;

    case DICTIONARY_STEP_CANCEL:
        largeMenuTable->timer = 0x14;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_FRAME] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][1] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_INTRO] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_CATEGORY_CURSOR] = 1;
        menuNumber.closeRequest = 1;
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_HIDDEN;
        break;

    case DICTIONARY_STEP_OPEN_LIST:
        mapActor_setState(0, 0x11);
        menuWork->listEntryCount = DICTIONARY_ENTRY_COUNT;
        menuWork->listFirstEntry = menuWork->prevListFirstEntry = dictionaryCategoryFirstEntries[menuWork->dictionaryCategory];
        menuWork->prevListCursorRow = 0;
        menuWork->listCursorRow = 0;
        menuWork->dictionaryPage = 0;
        largeMenuTable->flags[MENU_REQUEST_SHOW][1] = 1;
        largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_LIST] = 1;
        largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
        largeMenuTable->timer = DICTIONARY_WAIT_FRAMES;
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_LIST;
        break;

    case DICTIONARY_STEP_WAIT_LIST:
        if (largeMenuTable->timer-- == 0) {
            largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_LIST_CURSOR] = 1;
            menuControlVariables->currentState = DICTIONARY_STEP_SELECT_ENTRY;
        }
        break;

    case DICTIONARY_STEP_SELECT_ENTRY:
        if (g_PadInput[menuWork->activePort].rep == PAD_BUTTON_LEFT) {
            menuWork->prevDictionaryCategory = menuWork->dictionaryCategory;
            menuWork->dictionaryCategory = (menuWork->dictionaryCategory + DICTIONARY_CATEGORY_COUNT - 1) % DICTIONARY_CATEGORY_COUNT;
            menuWork->prevListFirstEntry = menuWork->listFirstEntry;
            menuWork->prevListCursorRow = menuWork->listCursorRow;
            menuWork->listFirstEntry = dictionaryCategoryFirstEntries[menuWork->dictionaryCategory];
            menuWork->listCursorRow = 0;
            menuWork->dictionaryPage = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            largeMenuTable->flags[MENU_REQUEST_RELOAD][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
            menuControlVariables->currentState = DICTIONARY_STEP_ENTRY_CHANGED;
        } else if (g_PadInput[menuWork->activePort].rep == PAD_BUTTON_RIGHT) {
            menuWork->prevDictionaryCategory = menuWork->dictionaryCategory;
            menuWork->dictionaryCategory = (menuWork->dictionaryCategory + 1) % DICTIONARY_CATEGORY_COUNT;
            menuWork->prevListFirstEntry = menuWork->listFirstEntry;
            menuWork->prevListCursorRow = menuWork->listCursorRow;
            menuWork->listFirstEntry = dictionaryCategoryFirstEntries[menuWork->dictionaryCategory];
            menuWork->listCursorRow = 0;
            menuWork->dictionaryPage = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            largeMenuTable->flags[MENU_REQUEST_RELOAD][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
            menuControlVariables->currentState = DICTIONARY_STEP_ENTRY_CHANGED;
        } else if (g_PadInput[menuWork->activePort].rep == PAD_BUTTON_UP || g_PadInput[menuWork->activePort].rep == PAD_BUTTON_DOWN) {
            menuWork->prevListFirstEntry = menuWork->listFirstEntry;
            menuWork->prevListCursorRow = menuWork->listCursorRow;
            menuList_moveCursor(&menuWork->listCursorRow, &menuWork->listFirstEntry, menuWork->listEntryCount, 5, 9);
            menuWork->dictionaryCategory = dictionary_getSelectedCategory();
            menuWork->dictionaryPage = 0;
            largeMenuTable->flags[MENU_REQUEST_RELOAD][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
            menuControlVariables->currentState = DICTIONARY_STEP_ENTRY_CHANGED;
        } else {
            buttons = g_PadInput[menuWork->activePort].trg;
            if ((buttons & PAD_BUTTON_A) && (pageCount = dictionaryEntryPageCounts[menuWork->listCursorRow + menuWork->listFirstEntry]) >= 2) {
                menuWork->dictionaryPage = ((s8)menuWork->dictionaryPage + 1) % pageCount;
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                largeMenuTable->flags[MENU_REQUEST_REFRESH][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
            } else if (buttons & PAD_BUTTON_B) {
                menuControlVariables->currentState = DICTIONARY_STEP_CLOSE_LIST;
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
            }
        }
        break;

    case DICTIONARY_STEP_CLOSE_LIST:
        largeMenuTable->flags[MENU_REQUEST_HIDE][1] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_LIST] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_LIST_CURSOR] = 1;
        largeMenuTable->flags[MENU_REQUEST_HIDE][DICTIONARY_GROUP_PAGE_COUNTER] = 1;
        mapActor_setState(0, 0x12);
        largeMenuTable->timer = DICTIONARY_WAIT_FRAMES;
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_LIST_HIDDEN;
        break;

    case DICTIONARY_STEP_WAIT_LIST_HIDDEN:
        if (largeMenuTable->timer-- == 0) {
            largeMenuTable->flags[MENU_REQUEST_SHOW][1] = 1;
            largeMenuTable->flags[MENU_REQUEST_SHOW][DICTIONARY_GROUP_INTRO] = 1;
            largeMenuTable->timer = DICTIONARY_WAIT_FRAMES;
            menuControlVariables->currentState = DICTIONARY_STEP_WAIT_CATEGORIES;
        }
        break;

    case DICTIONARY_STEP_ENTRY_CHANGED:
        menuControlVariables->currentState = DICTIONARY_STEP_SELECT_ENTRY;
        break;

    case DICTIONARY_STEP_WAIT_HIDDEN:
        if (largeMenuTable->timer-- == 0) {
            stopMenuVoice2();
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            menuControlVariables->currentState = DICTIONARY_STEP_WAIT_FADE_OUT;
        }
        break;

    case DICTIONARY_STEP_WAIT_FADE_OUT:
        if (sceneTransition.covered != 0) {
            hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
            largeMenuTable->closeRequested = TRUE;
            smallMenuTable->closeRequested = TRUE;
            menuControlVariables->currentState = DICTIONARY_STEP_EXIT;
        }
        break;

    case DICTIONARY_STEP_EXIT:
        menuWork->slotTaskExit = TRUE;
        restoreMenuHeapMarks();
        resetGameStadiumStateOnExit();
        popAllButCommonSoundGroup();
        freeMemoryBlock(audioFileDescriptors.files[4]);
        freeUIContainer(10);
        if (screenTextArray.textBanks[TEXT_BANK_RECORDS] != NULL) {
            freeMemoryBlock(screenTextArray.textBanks[TEXT_BANK_RECORDS]);
            screenTextArray.textBanks[TEXT_BANK_RECORDS] = NULL;
        }
        menuControlPtr->_34 = 0;
        changeScreenVariables(MENU_SCREEN_MAIN_MENU);
        break;

    case DICTIONARY_STEP_OPEN_DEBUG_MENU:
        task = (MenuTableTask *)insertSceneTask(dictionary_debugMenuTask, 2);
        task->phase = 0;
        item->state = 0;
        menuControlVariables->currentState = DICTIONARY_STEP_WAIT_DEBUG_MENU;
        break;

    case DICTIONARY_STEP_WAIT_DEBUG_MENU:
        if (item->state == 1) {
            menuControlVariables->currentState = DICTIONARY_STEP_SELECT_ENTRY;
        }
        break;
    }

    finishDictionaryFrame();
}

// .text:0x00054BAC size:0x4 mapped:0x80693C40
void fn_2_54BAC(void) {
    return;
}

// .text:0x00054B38 size:0x74 mapped:0x80693BCC
void dictionary_drawModels(void) {
    finishDictionaryFrame();
}

enum {
    DICTIONARY_LOAD_START = 0,
    DICTIONARY_LOAD_WAIT_TEXT = 1,
    DICTIONARY_LOAD_LOAD_TEXTURES = 2,
    DICTIONARY_LOAD_LOAD_VOICES = 3,
    DICTIONARY_LOAD_WAIT_VOICES = 4,
    DICTIONARY_LOAD_LOAD_ACTOR = 5,
    DICTIONARY_LOAD_WAIT_ACTOR = 6,
};

// .text:0x000549B4 size:0x184 mapped:0x80693A48
void dictionary_loadTask(void) {
    MenuTableTask *item = (MenuTableTask *)currentDrawingItem;

    switch (item->phase) {
    case DICTIONARY_LOAD_START:
        screenTextArray.textBanks[TEXT_BANK_RECORDS] = ARAMTransfer(RecordsBookFiles, 0, 1, 0);
        item->phase = DICTIONARY_LOAD_WAIT_TEXT;
        break;
    case DICTIONARY_LOAD_WAIT_TEXT:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            relocateTextBank(screenTextArray.textBanks[TEXT_BANK_RECORDS]);
            item->phase = DICTIONARY_LOAD_LOAD_TEXTURES;
        }
        break;
    case DICTIONARY_LOAD_LOAD_TEXTURES:
        if (loadUIContainer(recordsBookTexturesFileDescriptor, 0xA) != 0) {
            item->phase = DICTIONARY_LOAD_LOAD_VOICES;
        }
        break;
    case DICTIONARY_LOAD_LOAD_VOICES:
        item->childState = 0;
        startAudioFileLoaderTask(SOUND_FILE_DICTIONARY, pushDictionaryAudioGroup);
        item->phase = DICTIONARY_LOAD_WAIT_VOICES;
        break;
    case DICTIONARY_LOAD_WAIT_VOICES:
        if (item->childState != 0) {
            item->childState = 0;
            item->phase = DICTIONARY_LOAD_LOAD_ACTOR;
        }
        break;
    case DICTIONARY_LOAD_LOAD_ACTOR: {
        MenuTableTask *actorTask;

        menuWork->actorCount = 1;
        actorTask = (MenuTableTask *)insertSceneTask(mapModels_loadToadsworthTask, 2);
        actorTask->phase = DICTIONARY_LOAD_START;
        actorTask->_16 = 0xC;
        item->childState = 0;
        item->phase = DICTIONARY_LOAD_WAIT_ACTOR;
        break;
    }
    case DICTIONARY_LOAD_WAIT_ACTOR:
        if (item->childState == 1) {
            item->parent->state = 1;
            removeCurrentDrawingItem();
            item->phase = DICTIONARY_LOAD_START;
        }
        break;
    }
}

// .text:0x00054890 size:0x124 mapped:0x80693924
void dictionary_openUI(void) {
    MenuTableTask *item;

    menuNumber.screen = MENU_HEADER_DICTIONARY;
    menuNumber.prevLabel = menuNumber.label;
    menuNumber.label = menuHeaderScreens[MENU_HEADER_DICTIONARY].label;
    insertSceneTask(initMenuHeaderScene, 0);
    item = (MenuTableTask *)insertSceneTask(dictionary_updateUITask, 0);
    item->state = 0;
    item->_1E = 0;

    largeMenuTable_addEntries(dictionaryRowLayout, ARRAY_COUNT(dictionaryRowLayout));

    largeMenuTable->flags[MENU_REQUEST_INIT][0] = 1;
    largeMenuTable->flags[MENU_REQUEST_INIT][1] = 1;
    largeMenuTable->flags[MENU_REQUEST_INIT][2] = 1;
    largeMenuTable->flags[MENU_REQUEST_INIT][3] = 1;
    largeMenuTable->flags[MENU_REQUEST_INIT][6] = 1;
}

// .text:0x00054874 size:0x1C mapped:0x80693908
void fn_2_54874(void) {
    menuWork->_197754 = 0;
}

// .text:0x00054848 size:0x2C mapped:0x806938DC
void fn_2_54848(void) {
    menuWork->_197754 = 1;
    menuWork->_197752 = 10;
}

// .text:0x00054844 size:0x4 mapped:0x806938D8
void fn_2_54844(void) {
    return;
}

// .text:0x00054474 size:0x3D0 mapped:0x80693508
// Longer than the 30 statements the compiler allows in a function it inlines, so dictionaryScreen calls it.
void menuTables_reset(void) {
    MenuEntry *entry;
    s32 i;
    s32 j;

    for (i = 0; i < LARGE_MENU_GROUPS; i++) {
        for (j = 0; j < MENU_GROUP_CAPACITY; j++) {
            entry = &largeMenuTable->entries[i][j];
            entry->update = NULL;
            entry->state = 0;
            entry->timer = 0;
            entry->index = 0;
            entry->slot = 0;
            entry->row = 0;
            entry->group = 0;
            entry->handle = 0;
            entry->alpha = 0;
            entry->textChannel = 0;
        }
    }
    for (i = 0; i < SMALL_MENU_GROUPS; i++) {
        for (j = 0; j < MENU_GROUP_CAPACITY; j++) {
            entry = &smallMenuTable->entries[i][j];
            entry->update = NULL;
            entry->state = 0;
            entry->timer = 0;
            entry->index = 0;
            entry->slot = 0;
            entry->row = 0;
            entry->group = 0;
            entry->handle = 0;
            entry->alpha = 0;
            entry->textChannel = 0;
        }
    }
}

static inline void setTableEntry(MenuEntry *entry, MenuEntryDef *def) {
    entry->update = def->update;
    entry->slot = def->slot;
    entry->row = def->row;
    entry->group = def->group;
    entry->handle = def->handle;
    entry->index = def->index;
}

// .text:0x00054354 size:0x120 mapped:0x806933E8
void largeMenuTable_addEntries(void *src, s32 count) {
    MenuEntryDef *defs = src;
    s32 i;

    for (i = 0; i < count; i++) {
        MenuEntry *entry = &largeMenuTable->entries[defs[i].group][defs[i].slot];
        setTableEntry(entry, &defs[i]);
    }
}

// .text:0x00054234 size:0x120 mapped:0x806932C8
void smallMenuTable_addEntries(void *src, s32 count) {
    MenuEntryDef *defs = src;
    s32 i;

    for (i = 0; i < count; i++) {
        MenuEntry *entry = &smallMenuTable->entries[defs[i].group][defs[i].slot];
        setTableEntry(entry, &defs[i]);
    }
}

// .text:0x00054120 size:0x114 mapped:0x806931B4
void largeMenuTable_clearFlags(void) {
    s32 i;

    for (i = 0; i < LARGE_MENU_GROUPS; i++) {
        largeMenuTable->flags[MENU_REQUEST_INIT][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_SHOW][i] = 0;
        largeMenuTable->flags[2][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_RELOAD][i] = 0;
        largeMenuTable->flags[4][i] = 0;
        largeMenuTable->flags[5][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_REFRESH][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_DECREASE][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_HIDE][i] = 0;
        largeMenuTable->flags[9][i] = 0;
        largeMenuTable->flags[10][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_PAGE_LEFT][i] = 0;
        largeMenuTable->flags[MENU_REQUEST_PAGE_RIGHT][i] = 0;
    }
}

// .text:0x0005400C size:0x114 mapped:0x806930A0
void smallMenuTable_clearFlags(void) {
    s32 i;

    for (i = 0; i < SMALL_MENU_GROUPS; i++) {
        smallMenuTable->flags[MENU_REQUEST_INIT][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_SHOW][i] = 0;
        smallMenuTable->flags[2][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_RELOAD][i] = 0;
        smallMenuTable->flags[4][i] = 0;
        smallMenuTable->flags[5][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_REFRESH][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_DECREASE][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_HIDE][i] = 0;
        smallMenuTable->flags[9][i] = 0;
        smallMenuTable->flags[10][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_PAGE_LEFT][i] = 0;
        smallMenuTable->flags[MENU_REQUEST_PAGE_RIGHT][i] = 0;
    }
}

// .text:0x00053F88 size:0x84 mapped:0x8069301C
void largeMenuTable_updateEntries(void *arg) {
    s32 i;
    s32 j;

    for (i = 0; i < LARGE_MENU_GROUPS; i++) {
        for (j = 0; j < MENU_GROUP_CAPACITY; j++) {
            MenuEntry *entry = &largeMenuTable->entries[i][j];
            if (entry->update != NULL) {
                entry->update(arg, entry);
            }
        }
    }
}

// .text:0x00053F04 size:0x84 mapped:0x80692F98
void smallMenuTable_updateEntries(void *arg) {
    s32 i;
    s32 j;

    for (i = 0; i < SMALL_MENU_GROUPS; i++) {
        for (j = 0; j < MENU_GROUP_CAPACITY; j++) {
            MenuEntry *entry = &smallMenuTable->entries[i][j];
            if (entry->update != NULL) {
                entry->update(arg, entry);
            }
        }
    }
}

// .text:0x00053DF8 size:0x10C mapped:0x80692E8C
void largeMenuTable_hideEntries(void *arg) {
    MenuEntry *entry;
    s32 i;
    s32 j;

    for (i = 0; i < LARGE_MENU_GROUPS; i++) {
        for (j = 0; j < MENU_GROUP_CAPACITY; j++) {
            entry = &largeMenuTable->entries[i][j];
            if (entry->update != NULL) {
                ENTRY_RECORD((MenuTableTask *)arg, entry)->playMode = UI_PLAY_STOP;
                ENTRY_RECORD((MenuTableTask *)arg, entry)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
    }
}

// .text:0x00053CEC size:0x10C mapped:0x80692D80
void smallMenuTable_hideEntries(void *arg) {
    MenuEntry *entry;
    s32 i;
    s32 j;

    for (i = 0; i < SMALL_MENU_GROUPS; i++) {
        for (j = 0; j < MENU_GROUP_CAPACITY; j++) {
            entry = &smallMenuTable->entries[i][j];
            if (entry->update != NULL) {
                ENTRY_RECORD((MenuTableTask *)arg, entry)->playMode = UI_PLAY_STOP;
                ENTRY_RECORD((MenuTableTask *)arg, entry)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
    }
}

// .text:0x00053BC8 size:0x124 mapped:0x80692C5C
s16 largeMenuTable_getRequestedState(MenuEntry *entry) {
    s32 result = ENTRY_STATE_NONE;

    if (largeMenuTable->flags[MENU_REQUEST_INIT][entry->group] != 0) {
        result = ENTRY_STATE_INIT;
    } else if (largeMenuTable->flags[MENU_REQUEST_SHOW][entry->group] != 0) {
        result = ENTRY_STATE_SHOW;
    } else if (largeMenuTable->flags[MENU_REQUEST_HIDE][entry->group] != 0) {
        result = ENTRY_STATE_HIDE;
    } else if (largeMenuTable->flags[2][entry->group] != 0) {
        result = 0x17;
    } else if (largeMenuTable->flags[MENU_REQUEST_RELOAD][entry->group] != 0) {
        result = ENTRY_STATE_RELOAD;
    } else if (largeMenuTable->flags[4][entry->group] != 0) {
        result = 0xB;
    } else if (largeMenuTable->flags[5][entry->group] != 0) {
        result = 0xE;
    } else if (largeMenuTable->flags[MENU_REQUEST_REFRESH][entry->group] != 0) {
        result = ENTRY_STATE_REFRESH;
    } else if (largeMenuTable->flags[MENU_REQUEST_DECREASE][entry->group] != 0) {
        result = ENTRY_STATE_DECREASE;
    } else if (largeMenuTable->flags[9][entry->group] != 0) {
        result = 0x18;
    } else if (largeMenuTable->flags[10][entry->group] != 0) {
        result = 0x1B;
    } else if (largeMenuTable->flags[MENU_REQUEST_PAGE_LEFT][entry->group] != 0) {
        result = ENTRY_STATE_PAGE_LEFT;
    } else if (largeMenuTable->flags[MENU_REQUEST_PAGE_RIGHT][entry->group] != 0) {
        result = ENTRY_STATE_PAGE_RIGHT;
    }
    return result;
}

// .text:0x00053AA4 size:0x124 mapped:0x80692B38
s16 smallMenuTable_getRequestedState(MenuEntry *entry) {
    s32 result = ENTRY_STATE_NONE;

    if (smallMenuTable->flags[MENU_REQUEST_INIT][entry->group] != 0) {
        result = ENTRY_STATE_INIT;
    } else if (smallMenuTable->flags[MENU_REQUEST_SHOW][entry->group] != 0) {
        result = ENTRY_STATE_SHOW;
    } else if (smallMenuTable->flags[MENU_REQUEST_HIDE][entry->group] != 0) {
        result = ENTRY_STATE_HIDE;
    } else if (smallMenuTable->flags[2][entry->group] != 0) {
        result = 0x17;
    } else if (smallMenuTable->flags[MENU_REQUEST_RELOAD][entry->group] != 0) {
        result = ENTRY_STATE_RELOAD;
    } else if (smallMenuTable->flags[4][entry->group] != 0) {
        result = 0xB;
    } else if (smallMenuTable->flags[5][entry->group] != 0) {
        result = 0xE;
    } else if (smallMenuTable->flags[MENU_REQUEST_REFRESH][entry->group] != 0) {
        result = ENTRY_STATE_REFRESH;
    } else if (smallMenuTable->flags[MENU_REQUEST_DECREASE][entry->group] != 0) {
        result = ENTRY_STATE_DECREASE;
    } else if (smallMenuTable->flags[9][entry->group] != 0) {
        result = 0x18;
    } else if (smallMenuTable->flags[10][entry->group] != 0) {
        result = 0x1B;
    } else if (smallMenuTable->flags[MENU_REQUEST_PAGE_LEFT][entry->group] != 0) {
        result = ENTRY_STATE_PAGE_LEFT;
    } else if (smallMenuTable->flags[MENU_REQUEST_PAGE_RIGHT][entry->group] != 0) {
        result = ENTRY_STATE_PAGE_RIGHT;
    }
    return result;
}

// .text:0x0005389C size:0x208 mapped:0x80692930
void dictionary_updateUITask(void) {
    MenuTableTask *item = (MenuTableTask *)currentDrawingItem;

    switch (item->state) {
    case 0:
        addSceneElements(item, dictionaryUIRecords);
        item->state = 1;
        item->_18 = 0;
        break;
    case 1:
        break;
    }

    largeMenuTable_updateEntries(item);

    largeMenuTable_clearFlags();

    if (largeMenuTable->closeRequested != FALSE) {
        detachSceneText(item);
        text_freeAllBlocks();
        removeSceneElements(item);
        removeCurrentDrawingItem();
        item->state = 0;
        item->_1E = 0;
        largeMenuTable->closeRequested = FALSE;
    }
}

#define ACTIVE_BUTTONS (g_PadInput[menuWork->activePort].trg)

// MenuTableTask.phase of dictionary_debugMenuTask
enum {
    DICTIONARY_DEBUG_PHASE_START = 0,
    DICTIONARY_DEBUG_PHASE_MENU = 1,
    DICTIONARY_DEBUG_PHASE_CAMERA = 2,
    DICTIONARY_DEBUG_PHASE_END = 3,
};

// .text:0x000535B0 size:0x2EC mapped:0x80692644
void dictionary_debugMenuTask(void) {
    MenuTableTask *item = (MenuTableTask *)currentDrawingItem;
    s32 i;

    switch (item->phase) {
    case DICTIONARY_DEBUG_PHASE_START:
        menuWork->debugSubMenuCursor = 0;
        menuWork->debugMenuCursor = 0;
        item->phase = DICTIONARY_DEBUG_PHASE_MENU;
        break;
    case DICTIONARY_DEBUG_PHASE_MENU:
        debugMenu_moveCursor(2);
        for (i = 0; i < 2; i++) {
            fn_2_1FF10(i);
            switch (i) {
            case 0:
                if (menuWork->debugMenuCursor == i) {
                    if ((ACTIVE_BUTTONS & INPUT_BUTTON_A) || g_PadInput[0].substickY > 50) {
                        item->phase = DICTIONARY_DEBUG_PHASE_END;
                    }
                }
                break;
            case 1:
                if (menuWork->debugMenuCursor == i) {
                    if (ACTIVE_BUTTONS & (INPUT_BUTTON_A | INPUT_BUTTON_RIGHT)) {
                        menuWork->debugCameraActive = 1;
                        menuWork->debugCameraKind = DEBUG_CAMERA_KIND_CAMERA;
                        menuWork->cameraMode = MENU_CAM_MODE_DEBUG_FREE_LOOK;
                        dictionaryDebugDrawEnabled[0] = 1;
                        item->phase = DICTIONARY_DEBUG_PHASE_CAMERA;
                    }
                }
                break;
            }
        }
        if ((ACTIVE_BUTTONS & INPUT_BUTTON_B) || g_PadInput[0].substickY > 50) {
            item->phase = DICTIONARY_DEBUG_PHASE_END;
        }
        break;
    case DICTIONARY_DEBUG_PHASE_CAMERA:
        debugMenu_moveSubCursor(1);
        for (i = 0; i < 1; i++) {
            fn_2_1FF0C(i);
            switch (i) {
            case 0:
                if (menuWork->debugSubMenuCursor == i) {
                    E(u16, INPUT_BUTTON) buttons = ACTIVE_BUTTONS;

                    if (buttons & INPUT_BUTTON_B) {
                        menuWork->debugCameraActive = 0;
                        menuWork->debugCameraKind = DEBUG_CAMERA_KIND_CAMERA;
                        menuWork->debugSubMenuCursor = 0;
                        menuWork->cameraMode = MENU_CAM_MODE_PRESET;
                        item->phase = DICTIONARY_DEBUG_PHASE_MENU;
                    } else if (buttons & INPUT_BUTTON_A) {
                        dictionaryDebugDrawEnabled[0] ^= 1;
                    } else if (buttons & INPUT_BUTTON_START) {
                        menuCamera_snapToPreset();
                    }
                    if ((s8)dictionaryDebugDrawEnabled[0] != 0) {
                        addMenuDebugGridDrawCallback();
                    }
                }
                break;
            }
        }
        break;
    case DICTIONARY_DEBUG_PHASE_END:
        item->parent->state = 1;
        removeCurrentDrawingItem();
        item->phase = DICTIONARY_DEBUG_PHASE_START;
        break;
    }
}
