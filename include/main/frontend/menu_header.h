#ifndef __FRONTEND_MENU_HEADER_H_
#define __FRONTEND_MENU_HEADER_H_

#include "mssbTypes.h"

// The menu header (menu_header.c): the bar across the top of a menu screen, with a title
// plate, and the ticker of help strings that scrolls along the bottom. A screen picks its
// header by writing its MenuHeaderScreen to menuNumber.screen (byte 0) and that entry's
// label to menuNumber.label (byte 8); the header's per-frame task sees the change.
// docs/text.md ("Menu text") has the details.

// Indexes into menuHeaderScreens, the per-screen header table, named by the code that sets them.
// Ids no code in the decomp sets keep their number.
// The demos have no entries 0x02 and 0x24, so the ids after them are lower there.
#if VERSION >= VERSION_JP
#define HEADER_ID(id) (id)
#else
#define HEADER_ID(id) ((id) > 0x24 ? (id) - 2 : (id) - 1)
#endif
typedef enum MenuHeaderScreen {
    MENU_HEADER_CAPTAIN_SELECT = 0x00,
    MENU_HEADER_CHARACTER_SELECT = 0x01,
    MENU_HEADER_CHARACTER_SELECT_SUPERSTARS = 0x02, // set instead of 0x01 once a superstar is unlocked
    MENU_HEADER_BATTING_ORDER = HEADER_ID(0x03),
    MENU_HEADER_BATTING_ORDER_SUPERSTARS = HEADER_ID(0x04),    // set instead of 0x03 once a superstar is unlocked
    MENU_HEADER_STADIUM_SELECT = HEADER_ID(0x05),
    MENU_HEADER_GAME_SETTINGS = HEADER_ID(0x06),
    MENU_HEADER_CONTROL_SETTINGS = HEADER_ID(0x07),
    MENU_HEADER_FIELDER_SWAP = HEADER_ID(0x08),                // pause menu, TEAM_MENU_TYPE_FIELDER_SWAP
    MENU_HEADER_PAUSE_CONTROLS = HEADER_ID(0x09),              // pause menu controls page
    MENU_HEADER_BATTER_SWAP = HEADER_ID(0x0A),                 // pause menu, TEAM_MENU_TYPE_BATTER_SWAP
    MENU_HEADER_CHALLENGE_DIFFICULTY = HEADER_ID(0x0C),        // stadium_select_ui.c in Challenge mode
    MENU_HEADER_CHALLENGE_CAPTAIN_SELECT = HEADER_ID(0x0D),
    MENU_HEADER_CHALLENGE_PLAYER_GROWTH = HEADER_ID(0x0E),     // challenge_player_growth.c's record grid
    MENU_HEADER_CHALLENGE_ITEM_HISTORY = HEADER_ID(0x0F),      // challenge_player_growth.c's record grid
    MENU_HEADER_CHALLENGE_CHARACTER_SELECT = HEADER_ID(0x13),
    MENU_HEADER_CHALLENGE_GAME_SETTINGS = HEADER_ID(0x14),
    MENU_HEADER_CHALLENGE_CONTROL_SETTINGS = HEADER_ID(0x15),
    MENU_HEADER_CHALLENGE_BATTING_ORDER = HEADER_ID(0x16),
    MENU_HEADER_CHALLENGE_PAUSE_CONTROLS = HEADER_ID(0x1B),
    MENU_HEADER_CHALLENGE_FIELDER_SWAP = HEADER_ID(0x1C),
    MENU_HEADER_SCOUT_FLAGS = HEADER_ID(0x1E),                 // pause menu, TEAM_MENU_TYPE_SCOUT_FLAGS
    MENU_HEADER_STAR_MISSIONS = HEADER_ID(0x1F),               // pause menu, TEAM_MENU_TYPE_STAR_MISSIONS
    MENU_HEADER_CHALLENGE_TOY_FIELD_CHARACTER_SELECT = HEADER_ID(0x20),
    MENU_HEADER_CHALLENGE_TOY_FIELD_START = HEADER_ID(0x21),
    MENU_HEADER_CHALLENGE_TOY_FIELD_RULES = HEADER_ID(0x22),
    MENU_HEADER_CHALLENGE_MINIGAME_CHARACTER_SELECT = HEADER_ID(0x23), // also the Challenge minigame select
    MENU_HEADER_CHALLENGE_MINIGAME_DIFFICULTY = HEADER_ID(0x24),
    MENU_HEADER_CHALLENGE_MINIGAME_START = HEADER_ID(0x25),
    MENU_HEADER_CHALLENGE_MINIGAME_RULES = HEADER_ID(0x26),
    MENU_HEADER_CHALLENGE_PLAYERS_JOINED = HEADER_ID(0x27),    // challenge_player_growth.c, after a won game
    MENU_HEADER_CHALLENGE_ALL_JOINED_MERCY = HEADER_ID(0x28),  // as 0x27 with someChallengeModeFlag set
    MENU_HEADER_CHALLENGE_NONE_JOINED = HEADER_ID(0x29),
    MENU_HEADER_CHALLENGE_GAME_LOST = HEADER_ID(0x2A),
    MENU_HEADER_CHALLENGE_STARS_EARNED = HEADER_ID(0x2B),      // challenge_player_growth.c, star page: someone earned a star
    MENU_HEADER_CHALLENGE_NO_STARS_EARNED = HEADER_ID(0x2C),   // the same page when nobody did
    MENU_HEADER_TOY_FIELD_CHARACTER_SELECT = HEADER_ID(0x2E),
    MENU_HEADER_TOY_FIELD_CHARACTER_SELECT_SUPERSTARS = HEADER_ID(0x2F),
    MENU_HEADER_TOY_FIELD_START = HEADER_ID(0x30),
    MENU_HEADER_TOY_FIELD_RULES = HEADER_ID(0x32),
    MENU_HEADER_MINIGAME_SELECT = HEADER_ID(0x33),
    MENU_HEADER_MINIGAME_CHARACTER_SELECT = HEADER_ID(0x34),
    MENU_HEADER_MINIGAME_CHARACTER_SELECT_SUPERSTARS = HEADER_ID(0x35),
    MENU_HEADER_MINIGAME_DIFFICULTY = HEADER_ID(0x36),
    MENU_HEADER_MINIGAME_START = HEADER_ID(0x37),
    MENU_HEADER_MINIGAME_RULES = HEADER_ID(0x38),
    MENU_HEADER_GRAND_PRIX_START = HEADER_ID(0x39),            // GAME_STATUS_0x28
    MENU_HEADER_GRAND_PRIX_RULES = HEADER_ID(0x3A),            // GAME_STATUS_0x28
    MENU_HEADER_GRAND_PRIX_NEXT_GAME = HEADER_ID(0x3B),        // Grand Prix, other game statuses
    MENU_HEADER_PRACTICE_MENU = HEADER_ID(0x3C),
    MENU_HEADER_PRACTICE_SUB_MENU = HEADER_ID(0x3D),
    MENU_HEADER_PRACTICE_CHARACTER_SELECT = HEADER_ID(0x3E),
    MENU_HEADER_RECORDS = HEADER_ID(0x53),
    MENU_HEADER_OPTIONS = HEADER_ID(0x5B),
    MENU_HEADER_DICTIONARY = HEADER_ID(0x5C),
    MENU_HEADER_SCREEN_COUNT = DEMO_VALUE(0x5E, 0x5D)
} MenuHeaderScreen;

#define TICKER_MAX 10
#define NO_TICKER US_JP(0xFFFF, 0xFF)

// MenuNumber.headerAnimState: the header animation. Idle, then play record 0 back (hide) or forward (show). Nothing found sets HIDE or SHOW.
typedef enum _MENU_HEADER_ANIM {
    MENU_HEADER_ANIM_IDLE = 0,
    MENU_HEADER_ANIM_HIDE = 1,
    MENU_HEADER_ANIM_SHOW = 2,
} MENU_HEADER_ANIM;

// MenuNumber.tickerState: the ticker box opens, waits, then scrolls its strings.
typedef enum _TICKER_STATE {
    TICKER_STATE_OPENING = 0,
    TICKER_STATE_WAITING = 1,
    TICKER_STATE_SCROLLING = 2,
} TICKER_STATE;

// The menu header's state; byte 0 is the current menu screen.
typedef struct MenuNumber {
    /* 0x00 */ u8 screen;            // MenuHeaderScreen, index into menuHeaderScreens
    /* 0x01 */ u8 prevScreen;        // screen as of the header's last frame
    /* 0x02 */ u8 prevChallengeDifficulty; // challengeDifficulty as of the header's last frame
    /* 0x03 */ u8 challengeDifficulty;
    /* 0x04 */ u8 openAnimRestarted;       // set once record 0's open animation has been restarted
    /* 0x05 */ u8 closeRequest;      // set by other screens: play the header's close animation
    /* 0x06 */ E(u8, MENU_HEADER_ANIM) headerAnimState; // header animation: 0 idle, 1 and 2 play record 0 back/forward
    /* 0x07 */ E(u8, BOOL) headerAnimRunning; // set when the hide or show starts, cleared when it ends
    /* 0x08 */ u8 label;
    /* 0x09 */ u8 prevLabel;
    /* 0x0A */ s8 textBlocks[TICKER_MAX];    // ScreenText block per ticker string, -1 = none
    /* 0x14 */ u8 tickerCount;
    /* 0x15 */ u8 tickerCurrent;
    /* 0x16 */ u8 tickerSlots[TICKER_MAX];   // ticker strings still scrolling out, TICKER_SLOT_FREE = none
    /* 0x20 */ E(u8, TICKER_STATE) tickerState;       // 0 opening, 1 waiting, 2 scrolling
    /* 0x21 */ u8 unk21;
    /* 0x22 */ u8 unk22;
    /* 0x23 */ u8 tickerOpening;     // the ticker's open animation is playing
    /* 0x24 */ u8 closing;           // the close animation is playing
    /* 0x25 */ u8 closed;            // the close animation has finished: remove the header
    /* 0x26 */ u8 removeNow;         // set by other screens to remove the header at once
    /* 0x27 */ u8 isFirstLabel;       // set at creation: the first screen change shows label in both label records
} MenuNumber; // size 0x28

// One entry of menuHeaderScreens, indexed by MenuHeaderScreen.
typedef struct MenuScreenInfo {
    /* 0x0 */ u16 category;    // 0 exhibition, 1 Challenge, 2 Toy Field, 3 minigames, 4 practice, 5 Records, 6 dictionary, 7 options; added to menuNumber.unk3 for record 6's frame
    /* 0x2 */ u16 titleFrame;  // frame of layout element 0xEF whose texture the title record (5) shows
    /* 0x4 */ u16 titlePlateFrame; // record 4's frame (the title plate); equal to category in every entry
    /* 0x6 */ u16 unk6;        // record 3's and record 5's frame; equal to category in every entry
    /* 0x8 */ u16 label;       // copied to menuNumber.label: records 7 and 8's frame
    /* 0xA */ u16 firstString; // first ticker string in TEXT_BANK_MENUS, NO_TICKER = none
    /* 0xC */ u16 endString;   // one past the last ticker string
    /* 0xE */ u16 tickerOpens;     // nonzero: the ticker box plays its open animation
} MenuScreenInfo; // size 0x10
extern MenuScreenInfo menuHeaderScreens[MENU_HEADER_SCREEN_COUNT];
void initMenuHeaderScene(void);

#endif // !__FRONTEND_MENU_HEADER_H_
