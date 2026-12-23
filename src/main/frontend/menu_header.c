#include "main/system/scene_task_list.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "main/frontend/menu_header.h"
#include "main/frontend/menu_numbers.h"

// 0x800531D0-0x800542C4: menuHeader_updateTicker, menuHeader_update and initMenuHeaderScene, with the
// .data table that only initMenuHeaderScene reads (docs/splits.md, round 4).
// initMenuHeaderScene builds the menu header scene (title banner, screen icon and a
// ticker of up to ten text strings); menuHeader_update is its per-frame task and
// menuHeader_updateTicker steps the ticker.

#define TICKER_SLOT_FREE 0xFF

#define DEMO_EXTRA_RECORD (VERSION < VERSION_JP) // the demos have one more record before the ticker's

// Record handles in menuHeaderUIRecords.
// Rows of menuHeaderUIRecords.
enum {
    REC_HEADER_ANIM = 0,        // plays back to hide the header and forward to show it
    REC_LABEL_IN = 1,           // plays forward when the screen changes; parent of REC_LABEL
    REC_LABEL_OUT = 2,          // plays back when the screen changes; parent of REC_PREV_LABEL
    REC_SCREEN_ICON = 3,        // frame: the screen category; hidden with the header
    REC_TITLE_PLATE = 4,        // the title plate; frame: titlePlateFrame of the screen
    REC_TITLE = 5,              // the title; its texture comes from element 0xEF
    REC_LABEL = 7,              // frame: the current label
    REC_PREV_LABEL = 8,         // frame: the previous label
#if VERSION < VERSION_JP // the demos take the title's colour from a record
    REC_TITLE_COLOR = 9,        // invisible: its frames hold the title's colours
#endif
    REC_TICKER_FRAME = 9 + DEMO_EXTRA_RECORD,       // the ticker window, hidden when the screen has no strings
    REC_TICKER_SCROLL = 10 + DEMO_EXTRA_RECORD,     // 10 + i scrolls ticker string i
    REC_TICKER_OPEN = 21 + DEMO_EXTRA_RECORD,       // the ticker's open animation; parent of string 0's text
    REC_TICKER_TEXT = 22 + DEMO_EXTRA_RECORD,       // 22 + i is the text record of ticker string i
};
// Record 5 (layout element 0xF0) is the title: a texture, which overrideUIPartTexture takes from
// frame titleFrame of element 0xEF. The ticker strings are the only font text here.


UIRecordDescriptor menuHeaderUIRecords[DEMO_VALUE(35, 34)] = {
    UI_DESC(EU_VALUE(0xED, US_JP_DEMO(0xEC, 0xE8, 0xE7)), UI_DESC_PLAYING, 4, UI_NO_PARENT, 1, 0),  // REC_HEADER_ANIM
    UI_DESC(DEMO_VALUE(0xB7, 0xB8), UI_DESC_PLAYING, 4, UI_NO_PARENT, 1, 0),  // REC_LABEL_IN
    UI_DESC(DEMO_VALUE(0xB7, 0xB8), UI_DESC_PLAYING, 4, UI_NO_PARENT, 1, 0),  // REC_LABEL_OUT
    UI_DESC(EU_VALUE(0xE9, US_JP_DEMO(0xE8, 0xE4, 0xE3)), UI_DESC_STOPPED, 4, 0, 1, 0),  // REC_SCREEN_ICON
    UI_DESC(EU_VALUE(0xEE, US_JP_DEMO(0xED, 0xE9, 0xE8)), UI_DESC_STOPPED, 4, 0, 1, 1),  // REC_TITLE_PLATE
    UI_DESC(EU_VALUE(0xF1, US_JP_DEMO(0xF0, 0xEC, 0xEB)), DEMO_VALUE(UI_DESC_PLAYING, UI_DESC_STOPPED), 4, 0, 1, 2),  // REC_TITLE
    UI_DESC(EU_VALUE(0xEF, US_JP_DEMO(0xEE, 0xEA, 0xE9)), UI_DESC_STOPPED, 4, 0, 1, 3),
    UI_DESC(DEMO_VALUE(0xB6, 0xB7), UI_DESC_STOPPED, 4, 1, 1, 0),  // REC_LABEL
    UI_DESC(DEMO_VALUE(0xB6, 0xB7), UI_DESC_STOPPED, 4, 2, 1, 0),  // REC_PREV_LABEL
#if VERSION < VERSION_JP // the demos have one more record here, invisible: the title takes its colour
    { 0, 0xEB, { 0.0f, 0.0f }, 0xFFFFFF00, UI_DESC_STOPPED, 9, UI_NO_PARENT, 1, 0.0f, FALSE, 1, 0 },
#endif
    UI_DESC(EU_VALUE(0xEB, US_JP_DEMO(0xEA, 0xE6, 0xE5)), UI_DESC_PLAYING, 4, UI_NO_PARENT, 1, 0),  // REC_TICKER_FRAME
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),  // REC_TICKER_SCROLL
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE6, US_JP_DEMO(0xE5, 0xE1, 0xE0)), UI_DESC_STOPPED, 3, UI_NO_PARENT, 1, 0),
    UI_DESC(EU_VALUE(0xE7, US_JP_DEMO(0xE6, 0xE2, 0xE1)), UI_DESC_STOPPED, 3, REC_TICKER_SCROLL, 1, 0),  // REC_TICKER_OPEN
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_OPEN, 1, 0.0f, FALSE, 1, 0 },  // REC_TICKER_TEXT
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 1, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 2, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 3, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 4, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 5, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 6, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 7, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 8, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 9, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_TEXT, EU_VALUE(0xE5, US_JP_DEMO(0xE4, 0xE0, 0xDF)), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 3, REC_TICKER_SCROLL + 10, 1, 0.0f, FALSE, 1, 0 },
    { UI_DESC_END },
};

#if VERSION >= VERSION_JP // the demos have their own table, below
MenuScreenInfo menuHeaderScreens[] = {
    { 0, 0, 0, 0, 2, US_JP(241, 231), US_JP(245, 236), 1 },
    { 0, 1, 0, 0, 3, US_JP(245, 236), US_JP(252, 242), 1 },
    { 0, 1, 0, 0, 3, US_JP(437, 423), US_JP(446, 431), 1 },
    { 0, 4, 0, 0, 2, US_JP(420, 406), US_JP(426, 412), 1 },
    { 0, 4, 0, 0, 5, US_JP(252, 242), US_JP(258, 248), 1 },
    { 0, 2, 0, 0, 2, US_JP(258, 248), US_JP(261, 251), 1 },
    { 0, 20, 0, 0, 2, US_JP(261, 251), US_JP(270, 260), 1 },
    { 0, 36, 0, 0, 1, US_JP(270, 260), US_JP(278, 267), 1 },
    { 0, 32, 0, 0, 2, US_JP(285, 273), US_JP(288, 276), 1 },
    { 0, 36, 0, 0, 0, US_JP(278, 267), US_JP(285, 273), 1 },
    { 0, 8, 0, 0, 2, US_JP(401, 387), US_JP(404, 390), 1 },
    { 1, 33, 1, 1, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 1, 7, 1, 1, 2, US_JP(335, 323), US_JP(336, 324), 0 },
    { 1, 0, 1, 1, 2, US_JP(336, 324), US_JP(339, 327), 1 },
    { 1, 34, 1, 1, 2, US_JP(339, 327), US_JP(340, 328), 0 },
    { 1, 34, 1, 1, 1, US_JP(340, 328), US_JP(341, 329), 0 },
    { 1, 33, 1, 1, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 1, 35, 1, 1, 2, US_JP(372, 358), US_JP(373, 359), 1 },
    { 1, 34, 1, 1, 2, US_JP(373, 359), US_JP(374, 360), 1 },
    { 1, 1, 1, 1, 4, US_JP(341, 329), US_JP(345, 333), 1 },
    { 1, 20, 1, 1, 2, US_JP(351, 339), US_JP(354, 342), 1 },
    { 1, 36, 1, 1, 1, US_JP(354, 342), US_JP(362, 349), 1 },
    { 1, 4, 1, 1, 2, US_JP(345, 333), US_JP(351, 339), 1 },
    { 1, 5, 1, 1, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 1, 8, 1, 1, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 1, 9, 1, 1, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 1, 28, 1, 1, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 1, 36, 1, 1, 0, US_JP(362, 349), US_JP(369, 355), 1 },
    { 1, 32, 1, 1, 2, US_JP(369, 355), US_JP(372, 358), 1 },
    { 1, 8, 1, 1, 2, US_JP(404, 390), US_JP(408, 394), 1 },
    { 1, 19, 1, 1, 1, US_JP(418, 404), US_JP(419, 405), 0 },
    { 1, 28, 1, 1, 2, US_JP(419, 405), US_JP(420, 406), 0 },
    { 1, 11, 1, 1, 0, US_JP(374, 360), US_JP(378, 364), 1 },
    { 1, 18, 1, 1, 2, US_JP(378, 364), US_JP(382, 368), 1 },
    { 1, 31, 1, 1, 2, US_JP(382, 368), US_JP(385, 371), 1 },
    { 1, 11, 1, 1, 0, US_JP(385, 371), US_JP(389, 375), 1 },
    { 1, 7, 1, 1, 2, US_JP(436, 422), US_JP(437, 423), 0 },
    { 1, 18, 1, 1, 2, US_JP(389, 375), US_JP(392, 378), 1 },
    { 1, 31, 1, 1, 2, US_JP(392, 378), US_JP(395, 381), 1 },
    { 1, 35, 1, 1, 0, US_JP(395, 381), US_JP(396, 382), 0 },
    { 1, 35, 1, 1, 0, US_JP(396, 382), US_JP(397, 383), 0 },
    { 1, 35, 1, 1, 0, US_JP(397, 383), US_JP(398, 384), 0 },
    { 1, 35, 1, 1, 0, US_JP(398, 384), US_JP(399, 385), 0 },
    { 1, 34, 1, 1, 0, US_JP(399, 385), US_JP(400, 386), 0 },
    { 1, 34, 1, 1, 0, US_JP(400, 386), US_JP(401, 387), 0 },
    { 1, 35, 1, 1, 0, US_JP(408, 394), US_JP(409, 395), 0 },
    { 2, 11, 2, 2, 2, US_JP(426, 412), US_JP(431, 417), 1 },
    { 2, 11, 2, 2, 2, US_JP(288, 276), US_JP(293, 281), 1 },
    { 2, 18, 2, 2, 2, US_JP(322, 310), US_JP(326, 314), 1 },
    { 2, 5, 2, 2, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 2, 31, 2, 2, 2, US_JP(326, 314), US_JP(329, 317), 1 },
    { 3, 12, 3, 3, 2, US_JP(301, 289), US_JP(302, 290), 0 },
    { 3, 11, 3, 3, 2, US_JP(431, 417), US_JP(436, 422), 1 },
    { 3, 11, 3, 3, 2, US_JP(302, 290), US_JP(307, 295), 1 },
    { 3, 7, 3, 3, 2, US_JP(436, 422), US_JP(446, 431), 0 },
    { 3, 18, 3, 3, 2, US_JP(329, 317), US_JP(332, 320), 1 },
    { 3, 31, 3, 3, 2, US_JP(332, 320), US_JP(335, 323), 1 },
    { 3, 18, 3, 3, 2, US_JP(409, 395), US_JP(412, 398), 1 },
    { 3, 31, 3, 3, 2, US_JP(412, 398), US_JP(415, 401), 1 },
    { 3, 18, 3, 3, 0, US_JP(415, 401), US_JP(418, 404), 1 },
    { 4, 13, 4, 4, 2, US_JP(307, 295), US_JP(308, 296), 0 },
    { 4, 14, 4, 4, 2, US_JP(308, 296), US_JP(309, 297), 0 },
    { 4, 11, 4, 4, 2, US_JP(309, 297), US_JP(313, 301), 1 },
    { 4, 22, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, US_JP(65535, 255), 0 },
    { 5, 6, 5, 5, 2, US_JP(313, 301), US_JP(314, 302), 0 },
    { 5, 29, 5, 5, 2, US_JP(314, 302), US_JP(315, 303), 0 },
    { 5, 15, 5, 5, US_JP(1, 2), US_JP(316, 304), US_JP(317, 305), 0 },
    { 5, 15, 5, 5, US_JP(1, 2), US_JP(317, 305), US_JP(318, 306), 0 },
    { 5, 16, 5, 5, US_JP(1, 2), US_JP(318, 306), US_JP(319, 307), 0 },
    { 5, 17, 5, 5, US_JP(1, 2), US_JP(320, 308), US_JP(321, 309), 0 },
    { 5, 17, 5, 5, US_JP(1, 2), US_JP(319, 307), US_JP(320, 308), 0 },
    { 5, 29, 5, 5, 2, US_JP(317, 305), US_JP(318, 306), 0 },
    { 7, 3, 7, 7, 2, US_JP(321, 309), US_JP(322, 310), 0 },
    { 6, 21, 6, 6, 2, NO_TICKER, US_JP(65535, 255), 0 },
};
#else // the demos have no entries 0x02 and 0x24, three more at the end, and other string numbers
MenuScreenInfo menuHeaderScreens[] = {
    { 0, 0, 0, 0, 2, 223, 226, 1 },
    { 0, 1, 0, 0, 3, 226, 232, 1 },
    { 0, 4, 0, 0, 2, LANG_US_JP(400, 396), LANG_US_JP(403, 402), 1 },
    { 0, 4, 0, 0, 2, 232, 238, 1 },
    { 0, 2, 0, 0, 2, 238, 241, 0 },
    { 0, 20, 0, 0, 2, 241, 250, 1 },
    { 0, 36, 0, 0, 1, 250, 257, 1 },
    { 0, 32, 0, 0, 2, 263, 266, 1 },
    { 0, 36, 0, 0, 0, 257, 263, 1 },
    { 0, 8, 0, 0, 2, 377, 380, 1 },
    { 1, 33, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 1, 7, 1, 1, 2, 313, 314, 0 },
    { 1, 0, 1, 1, 2, 314, 317, 1 },
    { 1, 34, 1, 1, 2, 317, 318, 0 },
    { 1, 34, 1, 1, 2, 318, 319, 0 },
    { 1, 33, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 1, 35, 1, 1, 2, 348, 349, 1 },
    { 1, 34, 1, 1, 2, 349, 350, 1 },
    { 1, 1, 1, 1, 2, 319, 323, 1 },
    { 1, 20, 1, 1, 2, 329, 332, 1 },
    { 1, 36, 1, 1, 1, 332, 339, 1 },
    { 1, 4, 1, 1, 2, 323, 329, 1 },
    { 1, 5, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 1, 8, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 1, 9, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 8, 28, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 1, 3, 1, 1, 2, 339, 345, 1 },
    { 1, 3, 1, 1, 2, 345, 348, 1 },
    { 1, 8, 1, 1, 2, 380, 384, 1 },
    { 1, 19, 1, 1, 1, LANG_US_JP(396, 394), LANG_US_JP(397, 395), 0 },
    { 1, 28, 1, 1, 2, LANG_US_JP(397, 395), LANG_US_JP(400, 396), 0 },
    { 1, 11, 1, 1, 2, 350, 354, 1 },
    { 1, 18, 1, 1, 2, 354, 358, 1 },
    { 1, 31, 1, 1, 2, 358, 361, 1 },
    { 1, 11, 1, 1, 2, 361, 365, 1 },
    { 1, 18, 1, 1, 2, 365, 368, 1 },
    { 1, 31, 1, 1, 2, 368, 371, 1 },
    { 1, 35, 1, 1, 0, 371, 372, 0 },
    { 1, 35, 1, 1, 0, 372, 373, 0 },
    { 1, 35, 1, 1, 0, 373, 374, 0 },
    { 1, 35, 1, 1, 0, 374, 375, 0 },
    { 1, 35, 1, 1, 0, 375, 376, 0 },
    { 1, 35, 1, 1, 0, 376, 377, 0 },
    { 1, 35, 1, 1, 0, 384, LANG_US_JP(387, 385), 0 },
    { 2, 11, 2, 2, 2, LANG_US_JP(403, 402), LANG_US_JP(408, 407), 1 },
    { 2, 11, 2, 2, 2, 266, 271, 1 },
    { 2, 18, 2, 2, 2, 300, 304, 1 },
    { 2, 5, 2, 2, 2, NO_TICKER, NO_TICKER, 0 },
    { 2, 31, 2, 2, 2, 304, 307, 1 },
    { 3, 12, 3, 3, 2, 279, 280, 0 },
    { 3, 11, 3, 3, 2, LANG_US_JP(408, 407), LANG_US_JP(413, 412), 1 },
    { 3, 11, 3, 3, 2, 280, 285, 1 },
    { 3, 7, 3, 3, 2, LANG_US_JP(413, 412), LANG_US_JP(419, 413), 0 },
    { 3, 18, 3, 3, 2, 307, 310, 1 },
    { 3, 31, 3, 3, 2, 310, 313, 1 },
    { 3, 18, 3, 3, 2, LANG_US_JP(387, 385), LANG_US_JP(390, 388), 1 },
    { 3, 31, 3, 3, 2, LANG_US_JP(390, 388), LANG_US_JP(393, 391), 1 },
    { 3, 18, 3, 3, 0, LANG_US_JP(393, 391), LANG_US_JP(396, 394), 1 },
    { 4, 13, 4, 4, 2, 285, 286, 0 },
    { 4, 14, 4, 4, 2, 286, 287, 0 },
    { 4, 11, 4, 4, 2, 287, 291, 1 },
    { 4, 22, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 24, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 25, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 22, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 4, 23, 4, 4, 2, NO_TICKER, NO_TICKER, 0 },
    { 5, 6, 5, 5, 2, 291, 292, 0 },
    { 5, 29, 5, 5, 2, 292, 293, 0 },
    { 5, 15, 5, 5, 2, 294, 295, 0 },
    { 5, 15, 5, 5, 2, 295, 296, 0 },
    { 5, 16, 5, 5, 2, 296, 297, 0 },
    { 5, 17, 5, 5, 2, 298, 299, 0 },
    { 5, 17, 5, 5, 2, 297, 298, 0 },
    { 5, 29, 5, 5, 2, 295, 296, 0 },
    { 7, 3, 7, 7, 2, 299, 300, 0 },
    { 6, 21, 6, 6, 2, NO_TICKER, NO_TICKER, 0 },
    { 0, 27, 0, 0, 2, NO_TICKER, NO_TICKER, 0 },
    { 1, 27, 1, 1, 2, NO_TICKER, NO_TICKER, 0 },
    { 13, 30, 7, 0, 2, NO_TICKER, NO_TICKER, 0 },
};
#endif

void menuHeader_updateTicker(DrawingSceneStruct *node) {
    s32 i;
    s32 width;

    if (menuHeaderScreens[menuNumber.screen].firstString != NO_TICKER) {
        if (menuNumber.tickerState == TICKER_STATE_OPENING) {
            for (i = 0; i < menuNumber.tickerCount; i++) {
                UI_RECORD_AT((MenuScene*)node, REC_TICKER_TEXT, i)->flags |= UI_FLAG_VISIBLE;
            }
            UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)->flags |= UI_FLAG_VISIBLE;
            if (UI_FRAME_NUMBER(UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)->frame) == 15) {
                if (menuNumber.tickerOpening == 0) {
                    width = calculateTextBlockWidth(menuNumber.textBlocks[0]);
                    for (i = 0; i < TICKER_MAX; i++) {
                        menuNumber.tickerSlots[i] = TICKER_SLOT_FREE;
                    }
                    menuNumber.tickerCurrent = 0;
                    UI_RECORD((MenuScene*)node, REC_TICKER_SCROLL)->frame = UI_FRAME(width);
                    UI_RECORD((MenuScene*)node, REC_TICKER_SCROLL)->playMode = UI_PLAY_STOP;
                    UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->frame = 0;
                    UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->flags |= UI_FLAG_VISIBLE;
                    if (menuHeaderScreens[menuNumber.screen].tickerOpens != 0) {
                        UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->playMode = UI_PLAY_FORWARD;
                        menuNumber.tickerOpening = 1;
                    } else {
                        UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->playMode = UI_PLAY_STOP;
                    }
                }
                if (UI_FRAME_NUMBER(UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->frame) > 15 &&
                    menuNumber.tickerOpening != 0) {
                    menuNumber.tickerState = TICKER_STATE_WAITING;
                    menuNumber.tickerOpening = 0;
                }
            }
        } else if (menuNumber.tickerState == TICKER_STATE_WAITING) {
            if (UI_FRAME_NUMBER(UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->frame) == 0x73) {
                menuNumber.tickerState = TICKER_STATE_SCROLLING;
                UI_RECORD((MenuScene*)node, REC_TICKER_SCROLL)->playMode = UI_PLAY_FORWARD;
            }
        } else if (menuNumber.tickerState == TICKER_STATE_SCROLLING) {
            calculateTextBlockWidth(menuNumber.textBlocks[menuNumber.tickerCurrent]);
            width = calculateTextBlockWidth(menuNumber.textBlocks[menuNumber.tickerCurrent]);
            if (UI_FRAME_NUMBER(UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerCurrent)->frame)
                > width) {
                menuNumber.tickerSlots[menuNumber.tickerCurrent] = menuNumber.tickerCurrent;
                if (++menuNumber.tickerCurrent == menuNumber.tickerCount) {
                    menuNumber.tickerCurrent = 0;
                }
                UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerCurrent)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerCurrent)->frame = 0;
                UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerCurrent)->playMode = UI_PLAY_FORWARD;
            }
            for (i = 0; i < TICKER_MAX; i++) {
                if (menuNumber.tickerSlots[i] != TICKER_SLOT_FREE &&
                    UI_FRAME_NUMBER(UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerSlots[i])->frame) == 0x500) {
                    UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerSlots[i])->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerSlots[i])->playMode =
                        UI_PLAY_STOP;
                    UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, menuNumber.tickerSlots[i])->flags &= ~UI_FLAG_VISIBLE;
                }
            }
        }
    } else if (menuNumber.tickerState != 0) {
        for (i = 0; i < TICKER_MAX; i++) {
            UI_RECORD_AT((MenuScene*)node, REC_TICKER_TEXT, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->frame = 0;
            UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->playMode = UI_PLAY_STOP;
        }
        UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->frame = 0;
        UI_RECORD((MenuScene*)node, REC_TICKER_OPEN)->playMode = UI_PLAY_STOP;
        menuNumber.tickerState = TICKER_STATE_OPENING;
    }
}

// Stops a forward-playing record once it reaches `frame`.
static inline u8 stopAtFrame(UIRecord *rec, s32 frame) {
    if ((s32)UI_FRAME_NUMBER(rec->frame) >= frame) {
        rec->playMode = UI_PLAY_STOP;
        return TRUE;
    }
    return FALSE;
}

// Stops a backward-playing record once it is back at frame 0.
static inline u8 stopAtStart(UIRecord *rec) {
    if ((s32)UI_FRAME_NUMBER(rec->frame) <= 0) {
        rec->playMode = UI_PLAY_STOP;
        return TRUE;
    }
    return FALSE;
}

static inline BOOL flagSet(u8 flag) {
    return flag != 0 ? TRUE : FALSE;
}

void menuHeader_update(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    s32 i;
    s32 done;

    if (flagSet(menuNumber.removeNow)) {
        menuNumber.removeNow = 0;
    } else {
        switch (menuNumber.headerAnimState) {
        case MENU_HEADER_ANIM_IDLE:
            if (menuNumber.openAnimRestarted == 0) {
                menuNumber.openAnimRestarted = 1;
                UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)->frame = 0;
            }
            if (menuNumber.closeRequest != 0) {
                UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)->playMode = UI_PLAY_FORWARD;
                UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)->playMode = UI_PLAY_BACKWARD;
                menuNumber.closeRequest = 0;
                menuNumber.closing = 1;
            }
            if (menuNumber.closing == 0) {
                if ((s32)UI_FRAME_NUMBER(UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)->frame) >= 20) {
                    UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)->playMode = UI_PLAY_STOP;
                }
            } else if (menuNumber.closing != 0) {
                done = 0;
                done += stopAtFrame(UI_RECORD((MenuScene*)node, REC_HEADER_ANIM), 40) != FALSE;
                done += stopAtStart(UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)) != FALSE;
                if (done == 2) {
                    menuNumber.closing = 0;
                    menuNumber.openAnimRestarted = 0;
                    menuNumber.closed = 1;
                }
            }
            if (menuNumber.prevScreen != menuNumber.screen || menuNumber.prevChallengeDifficulty != menuNumber.challengeDifficulty) {
                UI_RECORD((MenuScene*)node, 6)->frame =
                    UI_FRAME(menuNumber.challengeDifficulty + menuHeaderScreens[menuNumber.screen].category);
                overrideUIPartTexture(node, REC_TITLE, 1, EU_VALUE(0xF0, US_JP_DEMO(0xEF, 0xEB, 0xEA)), menuHeaderScreens[menuNumber.screen].titleFrame);
#if VERSION >= VERSION_JP
                UI_RECORD((MenuScene*)node, REC_TITLE)->frame = UI_FRAME(menuHeaderScreens[menuNumber.screen].unk6);
#else // the demos play the title's animation again, and set record 6 twice
                UI_RECORD((MenuScene*)node, REC_TITLE)->playMode = UI_PLAY_FORWARD;
                UI_RECORD((MenuScene*)node, 6)->frame = UI_FRAME(menuHeaderScreens[menuNumber.screen].unk6);
#endif
                UI_RECORD((MenuScene*)node, 6)->frame = UI_FRAME(menuHeaderScreens[menuNumber.screen].titlePlateFrame);
                UI_RECORD((MenuScene*)node, REC_LABEL_IN)->frame = 0;
                UI_RECORD((MenuScene*)node, REC_LABEL_OUT)->frame = UI_FRAME(10);
                UI_RECORD((MenuScene*)node, REC_LABEL_IN)->playMode = UI_PLAY_FORWARD;
                UI_RECORD((MenuScene*)node, REC_LABEL_OUT)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD((MenuScene*)node, REC_LABEL)->frame = UI_FRAME(menuNumber.label);
                if (menuNumber.isFirstLabel != 0) {
                    UI_RECORD((MenuScene*)node, REC_PREV_LABEL)->frame = UI_FRAME(menuNumber.label);
                    menuNumber.isFirstLabel = 0;
                } else {
                    UI_RECORD((MenuScene*)node, REC_PREV_LABEL)->frame = UI_FRAME(menuNumber.prevLabel);
                }
                menuNumber.tickerCount = menuHeaderScreens[menuNumber.screen].endString - menuHeaderScreens[menuNumber.screen].firstString;
#if VERSION >= VERSION_JP // the demos keep the ticker window of a screen without strings, and don't check the text blocks
                if (menuNumber.tickerCount == 0) {
                    UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)->flags &= ~UI_FLAG_VISIBLE;
                }
#endif
                for (i = 0; i < TICKER_MAX; i++) {
                    if (i < menuNumber.tickerCount) {
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_TEXT, i)->flags |= UI_FLAG_VISIBLE;
#if VERSION >= VERSION_JP // the demos expect every ticker text to exist
                        if (menuNumber.textBlocks[i] != -1) {
#endif
                            text_setPtrToWhereCharsAreStored(menuNumber.textBlocks[i], TEXT_BANK_MENUS, i + menuHeaderScreens[menuNumber.screen].firstString);
#if VERSION >= VERSION_JP // the demos expect every ticker text to exist
                        } else {
                            menuNumber.textBlocks[i] = text_initializeNewChannel((UnkText988Arg *)node, REC_TICKER_TEXT + i, 0, TEXT_BANK_MENUS, i + menuHeaderScreens[menuNumber.screen].firstString, 0);
                        }
#endif
                    } else {
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_TEXT, i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                    if (i == 0) {
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->flags |= UI_FLAG_VISIBLE;
                    }
                    UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->playMode = UI_PLAY_STOP;
                    if (i != 0) {
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->frame = 0;
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_SCROLL, i)->flags &= ~UI_FLAG_VISIBLE;
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_TEXT, i)->frame = 0;
                        UI_RECORD_AT((MenuScene*)node, REC_TICKER_TEXT, i)->flags &= ~UI_FLAG_VISIBLE;
                    }
                }
                menuNumber.tickerState = TICKER_STATE_OPENING;
                menuNumber.tickerOpening = 0;
            }
            menuHeader_updateTicker(node);
            break;
        case MENU_HEADER_ANIM_HIDE:
            if (menuNumber.headerAnimRunning == 0) {
                UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD((MenuScene*)node, REC_SCREEN_ICON)->flags &= ~UI_FLAG_VISIBLE;
                menuNumber.headerAnimRunning = 1;
            } else {
                done = 0;
                done += stopAtStart(UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)) != FALSE;
                if (done == 1) {
                    menuNumber.headerAnimRunning = 0;
                    menuNumber.headerAnimState = MENU_HEADER_ANIM_IDLE;
                }
            }
            break;
        case MENU_HEADER_ANIM_SHOW:
            if (menuNumber.headerAnimRunning == 0) {
                UI_RECORD((MenuScene*)node, REC_HEADER_ANIM)->playMode = UI_PLAY_FORWARD;
                UI_RECORD((MenuScene*)node, REC_SCREEN_ICON)->flags |= UI_FLAG_VISIBLE;
                menuNumber.headerAnimRunning = 1;
            } else {
                done = 0;
                done += stopAtFrame(UI_RECORD((MenuScene*)node, REC_HEADER_ANIM), 20) != FALSE;
                if (done == 1) {
                    menuNumber.headerAnimRunning = 0;
                    menuNumber.headerAnimState = MENU_HEADER_ANIM_IDLE;
                }
            }
            break;
        }
        menuNumber.prevScreen = menuNumber.screen;
        menuNumber.prevChallengeDifficulty = menuNumber.challengeDifficulty;
        if (menuNumber.closed == 0) {
            return;
        }
    }
#if VERSION >= VERSION_US
    menuNumber.prevScreen = 0;
    menuNumber.screen = 0;
    menuNumber.tickerState = TICKER_STATE_OPENING;
    menuNumber.unk21 = 0;
    menuNumber.unk22 = 0;
    menuNumber.challengeDifficulty = 0;
#else
    menuNumber.challengeDifficulty = 0;
    menuNumber.unk22 = 0;
    menuNumber.unk21 = 0;
    menuNumber.tickerState = TICKER_STATE_OPENING;
#endif
    for (i = 0; i < TICKER_MAX; i++) {
        text_freeBlock(menuNumber.textBlocks[i]);
    }
    detachSceneText(node);
    removeGraphicsElementFromScene(node);
    removeCurrentDrawingItem();
}

static inline void clearTextBlocks(void) {
    s32 j;

    for (j = 0; j < TICKER_MAX; j++) {
        menuNumber.textBlocks[j] = -1;
    }
}

void initMenuHeaderScene(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    s32 i;

    menuNumber.closed = 0;
    menuNumber.closing = 0;
    menuNumber.closeRequest = 0;
    menuNumber.openAnimRestarted = 0;
    clearTextBlocks();
    addGraphicsElementToScene(node, menuHeaderUIRecords);
    UI_RECORD((MenuScene*)node, 6)->frame = UI_FRAME(menuNumber.challengeDifficulty + menuHeaderScreens[menuNumber.screen].category);
#if VERSION >= VERSION_JP // the demos don't pick a title frame
    UI_RECORD((MenuScene*)node, REC_TITLE)->frame = UI_FRAME(menuHeaderScreens[menuNumber.screen].unk6);
#endif
    overrideUIPartTexture(node, REC_TITLE, 1, EU_VALUE(0xF0, US_JP_DEMO(0xEF, 0xEB, 0xEA)), menuHeaderScreens[menuNumber.screen].titleFrame);
#if VERSION < VERSION_JP // the demos colour the title by the screen's category
    UI_RECORD((MenuScene*)node, REC_TITLE)->rgba = getUIPartColor(node, REC_TITLE_COLOR, 0, menuHeaderScreens[menuNumber.screen].unk6);
#endif
    UI_RECORD((MenuScene*)node, REC_TITLE_PLATE)->frame = UI_FRAME(menuHeaderScreens[menuNumber.screen].titlePlateFrame);
    UI_RECORD((MenuScene*)node, REC_SCREEN_ICON)->frame = UI_FRAME(menuHeaderScreens[menuNumber.screen].unk6);
    menuNumber.isFirstLabel = 1;
    UI_RECORD((MenuScene*)node, REC_LABEL)->frame = UI_FRAME(menuNumber.label);
    UI_RECORD((MenuScene*)node, REC_PREV_LABEL)->frame = UI_FRAME(menuNumber.prevLabel);
    if (menuHeaderScreens[menuNumber.screen].firstString != NO_TICKER) {
        menuNumber.tickerCount = menuHeaderScreens[menuNumber.screen].endString - menuHeaderScreens[menuNumber.screen].firstString;
        for (i = 0; i < TICKER_MAX; i++) {
            if (i < menuNumber.tickerCount) {
                menuNumber.textBlocks[i] = text_initializeNewChannel((UnkText988Arg *)node, REC_TICKER_TEXT + i, 0, TEXT_BANK_MENUS, i + menuHeaderScreens[menuNumber.screen].firstString, 0);
            } else {
                menuNumber.textBlocks[i] = text_initializeNewChannel((UnkText988Arg *)node, REC_TICKER_TEXT + i, 0, TEXT_BANK_MENUS, menuHeaderScreens[menuNumber.screen].firstString, 0);
            }
        }
    } else {
        UI_RECORD((MenuScene*)node, REC_TICKER_FRAME)->flags &= ~UI_FLAG_VISIBLE;
    }
    menuNumber.removeNow = 0;
    currentDrawingItem->func = menuHeader_update;
}
