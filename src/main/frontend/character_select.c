#include "main/frontend/character_select.h"
#include "main/sound/sound_ids.h"
#include "main/challenge/unlocks.h"
#include "musyx/musyx.h"
#include "game/math/vec_math.h"
#include "main/system/input_types.h"
#include "game/challenge/star_mission_data.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"
#include "main/system/sub.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "game/challenge/challenge_state.h"
#include "main/system/system_state.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/character_tables.h"

// The rows of charGridUIRecords. The grid has 36 slots, so these runs have one row per slot.
// The four ports have one row each.
enum {
    REC_CHAR_TRANSITION = 2,     // plays the grid's open and close
    REC_CHAR_SLOT_HIGHLIGHT = 3, // 36 rows: the highlight on each slot
    REC_CHAR_PORT_NUMBER = 43,   // 4 rows: the port's number, at its cursor
    REC_CHAR_ICON = 47,          // 36 rows: the character's icon on each slot
    REC_CHAR_SUPERSTAR = 83,     // 36 rows: shown on a superstar's slot
    REC_CHAR_TEAM_MARK = 119,    // 36 rows: the team's mark on each slot
    REC_CHAR_PORT_CURSOR = 155,  // 4 rows: the port's cursor, at its position in the grid
};

// 0x8004C9FC-0x80052188: the character-select (CSS) translation unit, one unit by
// its .data/.sdata order (docs/splits.md, 2026-11-21): the former
// File_0x8004ca6c ... File_0x80050fe8 sources in address order, plus unowned
// functions that have no C yet.

MessageBoxState messageBox;
CharSelectState charSelectStruct;

UIRecordDescriptor charGridUIRecords[160] = {
    UI_DESC(6, UI_DESC_HIDDEN, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(15, UI_DESC_STOPPED, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(19, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),  // REC_CHAR_TRANSITION
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 35),  // REC_CHAR_SLOT_HIGHLIGHT
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 32),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 29),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 26),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 23),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 20),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 17),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 14),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 11),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 8),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 5),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 2),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 34),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 31),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 28),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 25),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 22),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 19),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 16),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 13),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 10),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 7),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 4),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 1),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 33),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 30),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 27),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 24),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 21),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 18),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 15),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 12),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 9),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 6),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 3),
    UI_DESC(17, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(23, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(23, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(23, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(23, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(22, UI_DESC_STOPPED, 7, 2, 9, 0),  // REC_CHAR_PORT_NUMBER
    UI_DESC(22, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(22, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(22, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 35), // REC_CHAR_ICON
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 32),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 29),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 26),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 23),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 20),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 17),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 14),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 11),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 8),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 5),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 2),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 34),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 31),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 28),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 25),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 22),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 19),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 16),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 13),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 10),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 7),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 4),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 1),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 33),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 30),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 27),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 24),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 21),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 18),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 15),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 12),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 9),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 6),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 3),
    UI_DESC(18, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 35),  // REC_CHAR_SUPERSTAR
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 32),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 29),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 26),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 23),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 20),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 17),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 14),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 11),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 8),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 5),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 2),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 34),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 31),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 28),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 25),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 22),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 19),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 16),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 13),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 10),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 7),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 4),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 1),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 33),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 30),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 27),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 24),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 21),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 18),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 15),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 12),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 9),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 6),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 3),
    UI_DESC(24, UI_DESC_HIDDEN_PLAYING, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0), // REC_CHAR_TEAM_MARK
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_PLAYING, 7, 2, 9, 0), // REC_CHAR_PORT_CURSOR
    UI_DESC(21, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(21, UI_DESC_PLAYING, 7, 2, 9, 0),
    { UI_DESC_END },
};
u8 charGridAnchors[CHAR_SELECT_GRID_SLOTS] = {
    35, 32, 29, 26, 23, 20, 17, 14, 11, 8, 5, 2,
    34, 31, 28, 25, 22, 19, 16, 13, 10, 7, 4, 1,
    33, 30, 27, 24, 21, 18, 15, 12, 9, 6, 3, 0,
};
u8 characterIconsOnCSS[CHAR_SELECT_GRID_SLOTS] = {
    0x00, 0x01, 0xFF, 0x04, 0x0B, 0xFF, 0xFF, 0x06, 0x03, 0xFF, 0x02, 0x09,
    0x05, 0x11, 0x0D, 0x27, 0x0E, 0x1C, 0x07, 0x08, 0x0F, 0x25, 0x0A, 0x13,
    0x10, 0x28, 0x0C, 0x14, 0x21, 0x30, 0x12, 0x29, 0x18, 0x15, 0x26, 0x1B,
};
s16 lbl_800FDEA8[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
u8 charGridNearestColumns[CHAR_SELECT_GRID_COLUMNS][CHAR_SELECT_GRID_COLUMNS] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 1, 0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 2, 1, 3, 0, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 3, 2, 4, 1, 5, 0, 6, 7, 8, 9, 10, 11 },
    { 4, 3, 5, 2, 6, 1, 7, 0, 8, 9, 10, 11 },
    { 5, 4, 6, 3, 7, 2, 8, 1, 9, 0, 10, 11 },
    { 6, 5, 7, 4, 8, 3, 9, 2, 10, 1, 11, 0 },
    { 7, 6, 8, 5, 9, 4, 10, 3, 11, 2, 1, 0 },
    { 8, 7, 9, 6, 10, 5, 11, 4, 3, 2, 1, 0 },
    { 9, 8, 10, 7, 11, 6, 5, 4, 3, 2, 1, 0 },
    { 10, 9, 11, 8, 7, 6, 5, 4, 3, 2, 1, 0 },
    { 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0 },
};
// The rows of captainGridUIRecords. The grid has one row per captain, and the four ports have one row each.
enum {
    REC_CAPTAIN_TRANSITION = 2,      // plays the grid's open and close
    REC_CAPTAIN_SLOT_HIGHLIGHT = 3,  // 12 rows: the highlight on each captain's slot
    REC_CAPTAIN_PORT_NUMBER = 19,    // 4 rows: the port's number, at its cursor
    REC_CAPTAIN_ICON = 23,           // 12 rows: the captain's icon
    REC_CAPTAIN_TEAM_MARK = 35,      // 12 rows: the team's mark on each captain
    REC_CAPTAIN_PORT_CURSOR = 47,    // 4 rows: the port's cursor, at its position in the grid
};
UIRecordDescriptor captainGridUIRecords[52] = {
    UI_DESC(6, UI_DESC_HIDDEN, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(15, UI_DESC_STOPPED, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(9, UI_DESC_PLAYING, 6, UI_NO_PARENT, 9, 0),  // REC_CAPTAIN_TRANSITION
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),  // REC_CAPTAIN_SLOT_HIGHLIGHT
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(14, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(14, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(14, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(14, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(13, UI_DESC_STOPPED, 6, 2, 9, 0),  // REC_CAPTAIN_PORT_NUMBER
    UI_DESC(13, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(13, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(13, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),  // REC_CAPTAIN_ICON
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),  // REC_CAPTAIN_TEAM_MARK
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_PLAYING, 6, 2, 9, 0),  // REC_CAPTAIN_PORT_CURSOR
    UI_DESC(12, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_PLAYING, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_PLAYING, 6, 2, 9, 0),
    { UI_DESC_END },
};
u8 captainGridAnchors[] = {
    11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
};
CHECK_ROWS(captainGridAnchors, NUM_CAPTAINS);
u8 mapCaptainCursorPositionToCharID[] = {
    0x00, 0x01, 0x04, 0x06, 0x02, 0x09, 0x05, 0x11, 0x0B, 0x03, 0x0A, 0x13,
};
CHECK_ROWS(mapCaptainCursorPositionToCharID, NUM_CAPTAINS);
#if VERSION < VERSION_JP // the demos offer only Mario and Wario
/* The two entries of mapCaptainCursorPositionToCharID that the trial lets the players pick. */
#define TRIAL_SLOT_MARIO  0
#define TRIAL_SLOT_WARIO  10
#endif
// BUG: the loops over a row of captainGridNearestColumns run past its six columns into the next row. The first six
// already cover the whole grid row, so stopping there finds the same slot.
#ifdef __MWERKS__
#define NEAREST_COLUMN_TRIES 12
#else
#define NEAREST_COLUMN_TRIES CAPTAINS_PER_PAGE
#endif
u8 captainGridNearestColumns[CAPTAINS_PER_PAGE][CAPTAINS_PER_PAGE] = {
    { 0, 1, 2, 3, 4, 5 },
    { 1, 0, 2, 3, 4, 5 },
    { 2, 1, 3, 0, 4, 5 },
    { 3, 2, 4, 1, 5, 0 },
    { 4, 3, 5, 2, 1, 0 },
    { 5, 4, 3, 2, 1, 0 },
};
// The rows of challengeCaptainGridUIRecords.
enum {
    REC_CHALLENGE_CAPTAIN_TRANSITION = 2,      // plays the grid's open and close
    REC_CHALLENGE_CAPTAIN_SLOT_HIGHLIGHT = 3,  // 6 rows: the highlight on each captain's slot
    REC_CHALLENGE_CAPTAIN_PORT_NUMBER = 10,    // the port's number, at its cursor
    REC_CHALLENGE_CAPTAIN_ICON = 11,           // 6 rows: the captain's icon
    REC_CHALLENGE_CAPTAIN_TEAM_MARK = 17,      // 6 rows: the team's mark on each captain
    REC_CHALLENGE_CAPTAIN_PORT_CURSOR = 23,    // the port's cursor, at its position in the grid
};
UIRecordDescriptor challengeCaptainGridUIRecords[25] = {
    UI_DESC(6, UI_DESC_HIDDEN, 6, UI_NO_PARENT, 9, 0),
    UI_DESC(16, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),
    UI_DESC(9, UI_DESC_PLAYING, 7, UI_NO_PARENT, 9, 0),  // REC_CHALLENGE_CAPTAIN_TRANSITION
    UI_DESC(7, UI_DESC_STOPPED, 7, 2, 9, 0),  // REC_CHALLENGE_CAPTAIN_SLOT_HIGHLIGHT
    UI_DESC(7, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(7, UI_DESC_STOPPED, 7, 2, 9, 0),
    UI_DESC(14, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(13, UI_DESC_STOPPED, 7, 2, 9, 0),  // REC_CHALLENGE_CAPTAIN_PORT_NUMBER
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 9, 0),  // REC_CHALLENGE_CAPTAIN_ICON
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),  // REC_CHALLENGE_CAPTAIN_TEAM_MARK
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_STOPPED, 6, 2, 9, 0),
    UI_DESC(12, UI_DESC_PLAYING, 7, 2, 9, 0),  // REC_CHALLENGE_CAPTAIN_PORT_CURSOR
    { UI_DESC_END },
};
u8 challengeCaptainGridAnchors[] = {
    4, 3, 2, 1, 0, 0,
    5, 4, 3, 2, 1, 0,
};
CHECK_ROWS(challengeCaptainGridAnchors, NUM_CAPTAINS);
u8 challengeCaptainCharIDArray[] = {
    0x00, 0x04, 0x0A, 0x06, 0x02, 0x36,
    0x00, 0x04, 0x0A, 0x06, 0x02, 0x09,
};
CHECK_ROWS(challengeCaptainCharIDArray, NUM_CAPTAINS);
u8 variantCharIDs[CSS_VARIANT_GROUPS][CSS_VARIANTS_PER_GROUP] = {
    { CHAR_ID_KOOPA_GREEN, CHAR_ID_KOOPA_RED, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE },
    { CHAR_ID_SHYGUY_RED, CHAR_ID_SHYGUY_BLUE, CHAR_ID_SHYGUY_YELLOW, CHAR_ID_SHYGUY_GREEN, CHAR_ID_SHYGUY_BLACK },
    { CHAR_ID_PARATROOPA_RED, CHAR_ID_PARATROOPA_GREEN, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE },
    { CHAR_ID_TOAD_RED, CHAR_ID_TOAD_BLUE, CHAR_ID_TOAD_YELLOW, CHAR_ID_TOAD_GREEN, CHAR_ID_TOAD_PURPLE },
    { CHAR_ID_PIANTA_BLUE, CHAR_ID_PIANTA_RED, CHAR_ID_PIANTA_YELLOW, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE },
    { CHAR_ID_NOKI_BLUE, CHAR_ID_NOKI_RED, CHAR_ID_NOKI_GREEN, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE },
    { CHAR_ID_BRO_HAMMER, CHAR_ID_BRO_FIRE, CHAR_ID_BRO_BOOMERANG, (u8)CHAR_ID_NONE, (u8)CHAR_ID_NONE },
    { CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_MAGIKOOPA_RED, CHAR_ID_MAGIKOOPA_GREEN, CHAR_ID_MAGIKOOPA_YELLOW, (u8)CHAR_ID_NONE },
    { CHAR_ID_DRYBONES_GRAY, CHAR_ID_DRYBONES_GREEN, CHAR_ID_DRYBONES_RED, CHAR_ID_DRYBONES_BLUE, (u8)CHAR_ID_NONE },
};
// The rows of messageBoxUIRecords.
enum {
    REC_MSG_BOX_BACKGROUND = 0,
    REC_MSG_BOX_PANEL = 1,       // the box, drawn with the layout's first element
    REC_MSG_BOX_CURSOR = 3,      // the choice highlight
    REC_MSG_BOX_WAIT_PROMPT = 6, // shown while the box waits for input in the layouts that use it
    REC_MSG_BOX_TEXT = 8,        // the message text
};
UIRecordDescriptor messageBoxUIRecords[10] = {
    UI_DESC(US_JP_DEMO(209, 207, 206), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0),  // REC_MSG_BOX_BACKGROUND
    UI_DESC(US_JP_DEMO(223, 220, 219), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0),  // REC_MSG_BOX_PANEL
    UI_DESC(DEMO_VALUE(194, 195), UI_DESC_PLAYING, 2, 1, 1, 0),
    UI_DESC(US_JP_DEMO(226, 223, 222), UI_DESC_PLAYING, 2, 1, 1, 0),  // REC_MSG_BOX_CURSOR
    UI_DESC(US_JP_DEMO(202, 201, 200), UI_DESC_PLAYING, 2, 1, 1, 0),
    UI_DESC(US_JP_DEMO(204, 203, 202), UI_DESC_PLAYING, 2, 1, 1, 0),
    UI_DESC(US_JP_DEMO(211, 209, 208), UI_DESC_STOPPED, 2, UI_NO_PARENT, 1, 0),  // REC_MSG_BOX_WAIT_PROMPT
    UI_DESC(DEMO_VALUE(187, 188), UI_DESC_PLAYING, 2, 6, 1, 0),
    { UI_DESC_TEXT, US_JP_DEMO(212, 210, 209), { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_STOPPED, 2, 1, 1, 0.0f, FALSE, 1, 0 },  // REC_MSG_BOX_TEXT
    { UI_DESC_END },
};
#if VERSION >= VERSION_US
u16 messageBoxLayoutElements[11][3] = {
    { 0xDC, 0xC7, 0x0 },
    { 0xDC, 0xC7, 0x0 },
    { 0xDB, 0xC6, 0x1 },
    { 0xDB, 0xC6, 0x1 },
    { 0xE1, 0xC5, 0x2 },
    { 0xDF, 0xC3, 0x3 },
    { 0xDD, 0xC8, 0x4 },
    { 0xE0, 0xC4, 0x3 },
    { 0xDE, 0xC9, 0x6 },
    { 0xE0, 0xC4, 0x3 },
    { 0xE0, 0xC4, 0x3 },
};
u8 messageBoxLayoutAnchors[11 * 2] = {
    2, 3, 0, 1, 2, 3, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1,
};
#else
#define PANEL(element) ((element) - DEMO_VALUE(1, 0)) // the element numbers are one lower in the demos
u16 messageBoxLayoutElements[10][3] = {
    { PANEL(0xDA), PANEL(0xC7), 0x0 },
    { PANEL(0xDA), PANEL(0xC7), 0x0 },
    { PANEL(0xD9), PANEL(0xC6), 0x1 },
    { PANEL(0xD9), PANEL(0xC6), 0x1 },
    { PANEL(0xDE), PANEL(0xC5), 0x2 },
    { PANEL(0xDC), PANEL(0xC3), 0x3 },
    { PANEL(0xDB), PANEL(0xC8), 0x4 },
    { PANEL(0xDD), PANEL(0xC4), 0x3 },
    { PANEL(0xDD), PANEL(0xC4), 0x3 },
    { PANEL(0xDD), PANEL(0xC4), 0x3 },
};
#undef PANEL
u8 messageBoxLayoutAnchors[10 * 2] = {
    2, 3, 0, 1, 2, 3, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1,
};
#endif

u16 challengeCaptainGridElements[2] = { 0xB, 0xA };
#if VERSION >= VERSION_US
s32 messageBoxAutoConfirmTimer = -1;
s32 messageBoxAutoConfirmFrames = -1;

void messageBox_resetAutoConfirm(void) {
    messageBoxAutoConfirmTimer = messageBoxAutoConfirmFrames;
}

void messageBox_setAutoConfirm(s32 frames) {
    messageBoxAutoConfirmFrames = frames;
    messageBoxAutoConfirmTimer = frames;
}
#endif

void messageBox_setText(s32 bankIndex, s32 stringIndex) {
    text_setPtrToWhereCharsAreStored(messageBox.textChannel, bankIndex, stringIndex);
}

void messageBox_setSubstrings(s16 text0, s16 text1, s16 text2, s16 text3) {
    messageBox.hasSubstrings = 1;
    messageBox.substrings[0] = text0;
    messageBox.substrings[1] = text1;
    messageBox.substrings[2] = text2;
    messageBox.substrings[3] = text3;
}

int messageBox_handleInput(u16 input) {
    if (messageBox.state == MESSAGE_BOX_STATE_CLOSED) {
        if (messageBox.cursor == 0) {
            return MESSAGE_BOX_INPUT_CLOSED_FIRST;
        }
        return MESSAGE_BOX_INPUT_CLOSED_SECOND;
    }
    if (messageBox.state == MESSAGE_BOX_STATE_WAIT_INPUT) {
#if VERSION >= VERSION_US
        int quiet;

        if (input != 0) {
            messageBoxAutoConfirmTimer = messageBoxAutoConfirmFrames;
        }
        if (messageBoxAutoConfirmTimer > 0) {
            messageBoxAutoConfirmTimer--;
        }
        quiet = messageBoxAutoConfirmTimer == 0;
        if (quiet) {
            input |= INPUT_BUTTON_A;
        }
        if (input & INPUT_BUTTON_A) {
            if (!quiet) {
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
            if (messageBox.cursor == 0) {
                return MESSAGE_BOX_INPUT_PICK_FIRST;
            }
            return MESSAGE_BOX_INPUT_PICK_SECOND;
        }
#else
        if (input & INPUT_BUTTON_A) {
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            return messageBox.cursor == 0 ? 1 : 2;
        }
#endif
        if (input & INPUT_BUTTON_B) {
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            if (messageBox.cursor == 0) {
                messageBox.cursor = 1;
            } else {
                return MESSAGE_BOX_INPUT_PICK_SECOND;
            }
        } else if ((input & INPUT_BUTTON_LEFT) && messageBox.cursor == 1) {
            messageBox.cursor = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else if (input & INPUT_BUTTON_RIGHT) {
            if (messageBox.cursor == 0) {
                messageBox.cursor = 1;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    }
    return MESSAGE_BOX_INPUT_NONE;
}

void messageBox_forceClosed(void) {
    messageBox.state = MESSAGE_BOX_STATE_CLOSED;
}

void messageBox_close(void) {
    if (messageBox.state != MESSAGE_BOX_STATE_CLOSED) {
        messageBox.state = MESSAGE_BOX_STATE_CLOSING;
    }
}

void messageBox_open(int layout, int hasBackground, int cursor, int textBank, int textIndex) {
    int i;

    if (messageBox.isOpen != 0) {
        return;
    }
    messageBox.layout = layout;
    messageBox.cursor = cursor;
    messageBox.state = MESSAGE_BOX_STATE_SETUP;
    messageBox.hasBackground = hasBackground;
#if VERSION >= VERSION_US
    messageBox.altChoiceElement = 0;
#endif
    for (i = 0; i < 4; i++) {
        messageBox.values[i] = 0;
        messageBox.substrings[i] = -1;
    }
    messageBox.hasValues = 0;
    messageBox.hasSubstrings = 0;
    if (textBank >= 0) {
        messageBox.textBank = textBank;
        messageBox.textIndex = textIndex;
    } else {
        messageBox.textBank = -1;
    }
}

void messageBox_draw(void) {
    DrawingSceneStruct *item = currentDrawingItem;
    int flags;
    s32 frame;

    if (messageBox.state == MESSAGE_BOX_STATE_SETUP) {
        messageBox.state = MESSAGE_BOX_STATE_OPENING;
        if (messageBox.textBank >= 0) {
            u16 block;

            messageBox.textChannel = text_initializeNewChannel((UnkText988Arg *)item, 8, messageBoxLayoutElements[messageBox.layout][2],
                                                           messageBox.textBank, messageBox.textIndex, 0);
            block = messageBox.textChannel;
            screenTextArray.blocks[block].justify = 1;
            screenTextArray.blocks[block].verticalAlign = 1;
            if (messageBox.hasValues != 0) {
#ifdef __MWERKS__
                ((void (*)(s32, s16, s16, s16, s16))text_setInsertedValues)(
#else
                text_setInsertedValues(
#endif
                    block, messageBox.values[0], messageBox.values[1], messageBox.values[2], messageBox.values[3]);
            }
            if (messageBox.hasSubstrings != 0) {
                text_setSubstringIndices(messageBox.textChannel, messageBox.substrings[0], messageBox.substrings[1],
                                         messageBox.substrings[2], messageBox.substrings[3]);
            }
        }
    } else if (messageBox.state == MESSAGE_BOX_STATE_OPENING) {
        flags = 0;
        if (messageBox.layout == 7 || US_JP(messageBox.layout == 8, FALSE) || messageBox.layout == US_JP(10, 9)) {
            frame = UI_FRAME_NUMBER(UI_RECORD((MenuScene*)item, REC_MSG_BOX_PANEL)->frame);
            if (frame >= 3) {
                flags |= 1;
            }
        } else {
            frame = UI_FRAME_NUMBER(UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->frame);
            if (messageBox.cursor == 0) {
                if (frame >= 5) {
                    flags |= 1;
                    UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_STOP;
                }
            } else if (frame <= 10) {
                flags |= 1;
                UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_STOP;
            }
        }
        if (flags == 1) {
            messageBox.state = MESSAGE_BOX_STATE_WAIT_INPUT;
        }
    } else if (messageBox.state == MESSAGE_BOX_STATE_WAIT_INPUT) {
        if (messageBox.layout != 7 && US_JP(messageBox.layout != 8, TRUE) && messageBox.layout != US_JP(10, 9)) {
            frame = UI_FRAME_NUMBER(UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->frame);
            if (messageBox.cursor == 0) {
                if (frame <= 5) {
                    UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_STOP;
                } else {
                    UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_BACKWARD;
                }
            } else if (frame >= 10) {
                UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_STOP;
            } else {
                UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_FORWARD;
            }
        }
    } else if (messageBox.state == MESSAGE_BOX_STATE_CLOSING) {
        if (messageBox.hasBackground != 0) {
            UI_RECORD((MenuScene*)item, REC_MSG_BOX_BACKGROUND)->playMode = UI_PLAY_BACKWARD;
        }
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_PANEL)->playMode = UI_PLAY_BACKWARD;
        if (messageBox.layout == 7 || US_JP(messageBox.layout == 8, FALSE) || messageBox.layout == US_JP(10, 9) ||
            messageBox.layout == US_JP(9, 8)) {
            flags = 0;
            frame = UI_FRAME_NUMBER(UI_RECORD((MenuScene*)item, REC_MSG_BOX_PANEL)->frame);
            if (frame <= 0) {
                flags |= 1;
            }
        } else {
            flags = 0;
            frame = UI_FRAME_NUMBER(UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->frame);
            if (messageBox.cursor == 0) {
                UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_BACKWARD;
                if (frame <= 0) {
                    flags |= 1;
                }
            } else {
                UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = UI_PLAY_FORWARD;
                if (frame >= 15) {
                    flags |= 1;
                }
            }
        }
        if (flags == 1) {
            goto remove;
        }
    } else if (messageBox.state == MESSAGE_BOX_STATE_CLOSED) {
        goto remove;
    }

    if (messageBox.waitingStyle != 0) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_WAIT_PROMPT)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_WAIT_PROMPT)->playMode = UI_PLAY_FORWARD;
    } else {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_WAIT_PROMPT)->flags &= ~UI_FLAG_VISIBLE;
    }
    return;

remove:
    if (messageBox.textBank >= 0) {
        text_freeBlock(messageBox.textChannel);
        detachSceneText(item);
    }
    messageBox.state = MESSAGE_BOX_STATE_CLOSED;
    messageBox.isOpen = 0;
    removeGraphicsElementFromScene(item);
    removeCurrentDrawingItem();
#if VERSION >= VERSION_JP // in the demos a message box does not touch the reset lock
    g_System.resetAllowed = 1;
#endif
}

#define CSS_TEXT_LAYOUT_ELEMENTS messageBoxLayoutElements
#define CSS_TEXT_LAYOUT_ANCHORS  messageBoxLayoutAnchors

void messageBox_init(void) {
    DrawingSceneStruct *item = currentDrawingItem;

    if (messageBox.isOpen != 0) {
        removeCurrentDrawingItem();
        return;
    }

    messageBox.isOpen = 1;
    addGraphicsElementToScene(item, messageBoxUIRecords);
    if (messageBox.hasBackground == 0) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_BACKGROUND)->flags &= ~UI_FLAG_VISIBLE;
    }

    UI_RECORD((MenuScene*)item, REC_MSG_BOX_PANEL)->elementIndex = CSS_TEXT_LAYOUT_ELEMENTS[messageBox.layout][0];
    UI_RECORD((MenuScene*)item, 2)->elementIndex = CSS_TEXT_LAYOUT_ELEMENTS[messageBox.layout][1];
    UI_RECORD((MenuScene*)item, REC_MSG_BOX_TEXT)->frame = UI_FRAME(CSS_TEXT_LAYOUT_ELEMENTS[messageBox.layout][2]);
    UI_RECORD((MenuScene*)item, 2)->anchorSub = CSS_TEXT_LAYOUT_ANCHORS[messageBox.layout * 2];
    UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->anchorSub = CSS_TEXT_LAYOUT_ANCHORS[messageBox.layout * 2 + 1];
    UI_RECORD((MenuScene*)item, REC_MSG_BOX_TEXT)->anchorSub = CSS_TEXT_LAYOUT_ANCHORS[messageBox.layout * 2];

#if VERSION >= VERSION_US
    if (messageBox.altChoiceElement == 1) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->elementIndex = 0xE3;
    }
#endif
#if VERSION >= VERSION_EU
    if (messageBox.altChoiceElement == 2) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->elementIndex = 0xE4;
    }
#endif
    if (messageBox.cursor == 1) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->frame = UI_FRAME(15);
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->playMode = 4;
    }
    if (messageBox.layout == 7 || messageBox.layout == US_JP(10, 9)) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->flags &= ~UI_FLAG_VISIBLE;
    }

    if (messageBox.layout != US_JP(9, 8)) {
        UI_RECORD((MenuScene*)item, 4)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD((MenuScene*)item, 5)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        overrideUIPartTexture(item, 4, 1, US_JP_DEMO(0xCD, 0xCC, 0xCB), messageBox.cursor);
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_CURSOR)->flags &= ~UI_FLAG_VISIBLE;
    }

    if (messageBox.layout != US_JP(10, 9)) {
        UI_RECORD((MenuScene*)item, REC_MSG_BOX_WAIT_PROMPT)->flags &= ~UI_FLAG_VISIBLE;
        messageBox.waitingStyle = 0;
    } else {
        messageBox.waitingStyle = 1;
    }

    if (messageBox.waitingStyle != 0) {
        sndFXStartEx(MENU_SFX_MESSAGE_WAIT, MENU_FX_VOLUME(11), SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (messageBox.layout == 0 || (u8)(messageBox.layout - 1) <= 4 ||
               messageBox.layout == 6) {
        sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }

    ((u16 *)((u8 *)item + 0x18))[0] = 0;
    ((u16 *)((u8 *)item + 0x18))[1] = 0;
    currentDrawingItem->func = messageBox_draw;
}


void challengeCaptainGrid_setCursor(s32 isCharID, s32 value) {
    s32 values[4];
    s32 i;
    s32 charID;
    s32 slot;
    u8* ids;

    values[0] = value;
    for (i = 0; i < 1; i++) {
        if (charSelectStruct.cursorPos[i] >= 0 && values[i] >= 0) {
            if (!isCharID) {
                charSelectStruct.cursorPos[i] = values[i];
            } else {
                charID = characterStaticIndexes[values[i]].trackerIdx;
                ids = challengeCaptainCharIDArray + charSelectStruct.captainPage * CAPTAINS_PER_PAGE;
                for (slot = 0; slot < CHAR_SELECT_GRID_SLOTS; slot++) {
                    if (charID == *ids) {
                        charSelectStruct.cursorPos[i] = slot;
                        break;
                    }
                    ids++;
                }
            }
        }
    }
}

void challengeCaptainGrid_setSlotTeam(int team, int charID, BOOL add) {
    int i;
    u8* ids;
    int id = characterStaticIndexes[charID].trackerIdx;

    ids = challengeCaptainCharIDArray + charSelectStruct.captainPage * CAPTAINS_PER_PAGE;
    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; ids++, i++) {
        if (id == *ids) {
            if (add) {
                charSelectStruct.slotTeam[i] = team;
            } else {
                charSelectStruct.slotTeam[i] = -1;
            }
            return;
        }
    }
}

/* The same as cursorPos[0]; the cast stops the compiler from reusing the stored value, as in the original. */
#define CHALLENGE_CURSOR (*(s16 *)&charSelectStruct.cursorPos[0])

int challengeCaptainSelect_returnsCharID(u16 currentHeldInput, u16 newInput, u16 processedInput) {
    s32 slots[CHAR_SELECT_GRID_SLOTS];
    s32 n;
    s32 i;
    s32 rem;

    n = 5;
    if (charSelectStruct.captainPage != 0) {
        n = CAPTAINS_PER_PAGE;
    }

    charSelectStruct.cursorTimer[0] = 3;
    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        slots[i] = -1;
    }

    if (charSelectStruct.randomTimer[0] >= 0) {
        charSelectStruct.randomTimer[0]--;
        if (charSelectStruct.randomTimer[0] & 1) {
            rem = rand() % n;
            for (i = 0; i < NUM_CAPTAINS; i++) {
                if (slots[i] < 0) {
                    if (rem == 0) {
                        charSelectStruct.cursorPos[0] = i;
                        break;
                    }
                    rem--;
                }
            }
        }
    } else if ((newInput & INPUT_TRIGGER_R) && charSelectStruct.randomTimer[0] == -1) {
        charSelectStruct.randomTimer[0] = 0x1E;
    } else if (processedInput & INPUT_BUTTON_RIGHT) {
        do {
            if (CHALLENGE_CURSOR == n - 1) {
                CHALLENGE_CURSOR = 0;
            } else {
                CHALLENGE_CURSOR++;
            }
        } while (slots[CHALLENGE_CURSOR] >= 0);
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (processedInput & INPUT_BUTTON_LEFT) {
        do {
            if (CHALLENGE_CURSOR == 0) {
                CHALLENGE_CURSOR = n - 1;
            } else {
                CHALLENGE_CURSOR--;
            }
        } while (slots[CHALLENGE_CURSOR] >= 0);
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    }

    charSelectStruct.selectedCharID[0] = (challengeCaptainCharIDArray + charSelectStruct.captainPage * CAPTAINS_PER_PAGE)[charSelectStruct.cursorPos[0]];

    if (newInput & INPUT_TRIGGER_L) {
        for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
            if (charSelectStruct.selectedCharID[0] == variantCharIDs[i][0]) {
                charSelectStruct.variantIndex[i]++;
                if (charSelectStruct.variantIndex[i] >= CSS_VARIANTS_PER_GROUP) {
                    charSelectStruct.variantIndex[i] = 0;
                } else if (variantCharIDs[i][charSelectStruct.variantIndex[i]] == (u8)CHAR_ID_NONE) {
                    charSelectStruct.variantIndex[i] = 0;
                }
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        }
    }

    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        if (charSelectStruct.selectedCharID[0] == variantCharIDs[i][0]) {
            charSelectStruct.selectedCharID[0] = variantCharIDs[i][charSelectStruct.variantIndex[i]];
        }
    }

    return charSelectStruct.selectedCharID[0];
}


BOOL challengeCaptainGrid_close(BOOL immediately) {
    if (charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] == GRID_CLOSE_NONE) {
        if (immediately != 0) {
            charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] = GRID_CLOSE_NOW;
        } else {
            charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] = GRID_CLOSE_ANIMATE;
        }
    }

    if (charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] == GRID_CLOSE_DONE) {
        charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] = GRID_CLOSE_NONE;
        return TRUE;
    }
    return FALSE;
}

void challengeCaptainGrid_initValues(int port, BOOL allowRandom, int page) {
    s32 i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        charSelectStruct.cursorTimer[i] = 0;
        charSelectStruct.cursorPos[i] = -1;
        if (allowRandom != 0) {
            charSelectStruct.randomTimer[i] = -1;
        } else {
            charSelectStruct.randomTimer[i] = -2;
        }
    }

    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        charSelectStruct.variantIndex[i] = 0;
    }

    charSelectStruct.cursorPos[0] = 0;
    charSelectStruct.activePort = port;
    charSelectStruct.captainPage = page;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorPos[i] >= 0) {
            charSelectStruct.selectedCharID[i] =
                (challengeCaptainCharIDArray + charSelectStruct.captainPage * CAPTAINS_PER_PAGE)[charSelectStruct.cursorPos[i]];
        }
    }

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        charSelectStruct.slotTeam[i] = -1;
    }
}

typedef enum _CSS_GRID_PHASE {
    CSS_GRID_PHASE_OPENING,   // the open animation plays
    CSS_GRID_PHASE_OPEN,      // open, waiting for a close request
    CSS_GRID_PHASE_CLOSING,   // the close animation plays, then the scene is removed
    CSS_GRID_PHASE_CROSS_OUT, // closing while the other grid opens
} CSS_GRID_PHASE;

#define CSS_CAPTAIN_SCENE_PHASE (*(u16 *)((u8 *)item + 0x1C))
#define CSS_CAPTAIN_RECORD(n)   UI_RECORD((MenuScene*)item, n)

void challengeCaptainGrid_update(void) {
    DrawingSceneStruct *item;
    s32 i;
    s32 k;
    s32 frame;
    s32 loopCount;
    u8 *table;
    u32 color;

    item = currentDrawingItem;
    // The cast matters: without it the compiler moves this store.
    *(u8 *)&charSelectStruct.gridFlags[GRID_FLAG_READY] = 0;
    frame = UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_TRANSITION)->frame);

    if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPENING) {
        if (frame == 30) {
            CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_TRANSITION)->playMode = UI_PLAY_STOP;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_OPEN;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPEN) {
        charSelectStruct.gridFlags[GRID_FLAG_READY] = 1;
        if (charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] == GRID_CLOSE_NOW) {
            goto remove;
        }
        if (charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] == GRID_CLOSE_ANIMATE) {
            CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_TRANSITION)->playMode = UI_PLAY_BACKWARD;
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_BACKWARD;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_CLOSING;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_CLOSING) {
        if (frame <= 5) {
            goto remove;
        }
    }

    if (CSS_CAPTAIN_SCENE_PHASE != CSS_GRID_PHASE_CROSS_OUT) {
        for (i = 0; i < 6; i++) {
            s32 recIcon;
            s32 recHighlight;
            s32 recTeamMark;
            if (charSelectStruct.captainPage == 0 && i == CAPTAINS_PER_PAGE - 1) {
                break;
            }
            recIcon = i + REC_CHALLENGE_CAPTAIN_ICON;
            recHighlight = i + REC_CHALLENGE_CAPTAIN_SLOT_HIGHLIGHT;
            recTeamMark = i + REC_CHALLENGE_CAPTAIN_TEAM_MARK;
            if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPENING) {
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) >= 5) {
                    CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                }
            } else if (charSelectStruct.slotTeam[i] >= 0) {
                CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_FORWARD;
                color = getUIPartColor(item, 0, 0, charSelectStruct.activePort);
                UI_RECORD_AT((MenuScene*)item, 3, i)->rgba =
                    (color & 0xFFFFFF00) | (UI_RECORD_AT((MenuScene*)item, 3, i)->rgba & 0xFF);
                CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_FORWARD;
                CSS_CAPTAIN_RECORD(recTeamMark)->flags |= UI_FLAG_VISIBLE;
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recTeamMark)->frame) <= 12) {
                    CSS_CAPTAIN_RECORD(recTeamMark)->frame = UI_FRAME(12);
                    CSS_CAPTAIN_RECORD(recTeamMark)->playMode = UI_PLAY_FORWARD;
                    for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                        if (charSelectStruct.cursorTimer[charSelectStruct.activePort] != 0 && charSelectStruct.cursorPos[k] == i) {
                            UI_RECORD_AT((MenuScene*)item, k, REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->frame = 0;
                        }
                    }
                }
                overrideUIPartTexture(item, recTeamMark, 1, 0x1A, charSelectStruct.slotTeam[i]);
            } else {
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recTeamMark)->frame) > 12) {
                    CSS_CAPTAIN_RECORD(recTeamMark)->playMode = UI_PLAY_BACKWARD;
                } else {
                    CSS_CAPTAIN_RECORD(recTeamMark)->flags &= ~UI_FLAG_VISIBLE;
                }
                for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                    if (charSelectStruct.cursorTimer[charSelectStruct.activePort] != 0 &&
                        charSelectStruct.cursorPos[charSelectStruct.activePort] == i) {
                        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) < 15) {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_FORWARD;
                        } else if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) > 15) {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_BACKWARD;
                        } else {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                        }
                        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recHighlight)->frame) < 10) {
                            CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_FORWARD;
                        } else {
                            CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_STOP;
                        }
                        CSS_CAPTAIN_RECORD(recHighlight)->rgba = 0xFFFFFF00 | (CSS_CAPTAIN_RECORD(recHighlight)->rgba & 0xFF);
                        break;
                    }
                }
                if (k >= 4) {
                    if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) > 5) {
                        CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                    }
                    if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recHighlight)->frame) != 0) {
                        CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_STOP;
                    }
                }
            }
        }
    }

    if (charSelectStruct.cursorTimer[charSelectStruct.activePort] != 0 && CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPEN) {
        table = challengeCaptainGridAnchors;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_NUMBER)->flags |= UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(9)->flags |= UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->flags |= UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_NUMBER)->anchorSub = (table + charSelectStruct.captainPage * CAPTAINS_PER_PAGE)[charSelectStruct.cursorPos[charSelectStruct.activePort]];
        CSS_CAPTAIN_RECORD(9)->anchorSub = (table + charSelectStruct.captainPage * CAPTAINS_PER_PAGE)[charSelectStruct.cursorPos[charSelectStruct.activePort]];
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->anchorSub = (table + charSelectStruct.captainPage * CAPTAINS_PER_PAGE)[charSelectStruct.cursorPos[charSelectStruct.activePort]];
        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->frame) < 12) {
            CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->playMode = UI_PLAY_FORWARD;
        } else {
            CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->playMode = UI_PLAY_STOP;
            CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->frame = UI_FRAME(12);
        }
    } else {
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_NUMBER)->flags &= ~UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(9)->flags &= ~UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->flags &= ~UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_CURSOR)->frame = 0;
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorTimer[i] != 0) {
            charSelectStruct.cursorTimer[i]--;
        }
    }
    return;

remove:
    charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] = GRID_CLOSE_DONE;
    removeGraphicsElementFromScene(item);
    removeCurrentDrawingItem();
}

void challengeCaptainGrid_init(void) {
    DrawingSceneStruct *item;
    s32 mode = charSelectStruct.captainPage;
    s32 i;

    challengeCaptainGridUIRecords[REC_CHALLENGE_CAPTAIN_TRANSITION].elementIndex = challengeCaptainGridElements[mode];
    addGraphicsElementToScene(item = currentDrawingItem, challengeCaptainGridUIRecords);
    for (i = 0; i < 6; i++) {
        if (i == 5 && mode == 0) {
            continue;
        }
        overrideUIPartTexture(item, REC_CHALLENGE_CAPTAIN_ICON + i, 1, 0x19, (challengeCaptainCharIDArray + mode * CAPTAINS_PER_PAGE)[i]);
        UI_RECORD_AT((MenuScene*)item, REC_CHALLENGE_CAPTAIN_ICON, i)->anchorSub = (challengeCaptainGridAnchors + mode * CAPTAINS_PER_PAGE)[i];
        UI_RECORD_AT((MenuScene*)item, REC_CHALLENGE_CAPTAIN_TEAM_MARK, i)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)item, REC_CHALLENGE_CAPTAIN_TEAM_MARK, i)->anchorSub = (challengeCaptainGridAnchors + mode * CAPTAINS_PER_PAGE)[i];
        overrideUIPartTexture(item, REC_CHALLENGE_CAPTAIN_TEAM_MARK + i, 1, 0x1A, charSelectStruct.activePort);
        UI_RECORD_AT((MenuScene*)item, REC_CHALLENGE_CAPTAIN_SLOT_HIGHLIGHT, i)->anchorSub = (challengeCaptainGridAnchors + mode * CAPTAINS_PER_PAGE)[i];
    }
    CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_PORT_NUMBER)->frame = UI_FRAME(charSelectStruct.activePort);
    overrideUIPartTexture(item, REC_CHALLENGE_CAPTAIN_PORT_CURSOR, 1, 0x1A, charSelectStruct.activePort);
    if (mode == 0) {
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_SLOT_HIGHLIGHT + 5)->flags &= ~UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_ICON + 5)->flags &= ~UI_FLAG_VISIBLE;
        CSS_CAPTAIN_RECORD(REC_CHALLENGE_CAPTAIN_TEAM_MARK + 5)->flags &= ~UI_FLAG_VISIBLE;
    }
    charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] = GRID_CLOSE_NONE;
    charSelectStruct.gridFlags[GRID_FLAG_READY] = 0;
    CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_OPENING;
    currentDrawingItem->func = challengeCaptainGrid_update;
}

void captainGrid_setCursors(BOOL isCharID, int port0, int port1, int port2, int port3) {
    int values[4];
    int i;
    int charID;
    int slot;

    values[0] = port0;
    values[1] = port1;
    values[2] = port2;
    values[3] = port3;
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorPos[i] >= 0 && values[i] >= 0) {
            if (!isCharID) {
                charSelectStruct.cursorPos[i] = values[i];
            } else {
                charID = characterStaticIndexes[values[i]].trackerIdx;
                for (slot = 0; slot < CHAR_SELECT_GRID_SLOTS; slot++) {
                    if (charID == mapCaptainCursorPositionToCharID[slot]) {
                        charSelectStruct.cursorPos[i] = slot;
                        break;
                    }
                }
            }
        }
    }
}

void captainGrid_setSlotTeam(int team, int charID, BOOL add) {
    int i;
    int id = characterStaticIndexes[charID].trackerIdx;

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        if (mapCaptainCursorPositionToCharID[i] == id) {
            if (add) {
                charSelectStruct.slotTeam[i] = team;
            } else {
                charSelectStruct.slotTeam[i] = -1;
            }
            return;
        }
    }
}

int captainSelect_processCursorMovement_getCharID(int player, u16 held, u16 pressed, u16 repeat) {
    s32 taken[NUM_CAPTAINS];
    s32 i;
    s32 k;
#if VERSION >= VERSION_JP // the demos always go to the next free captain
    s32 count;
    s32 r;
    s32 row;
    s32 col;
#else
    s32 slot;
#endif

    charSelectStruct.cursorTimer[player] = 3;
#if VERSION >= VERSION_JP
    for (i = 0, count = NUM_CAPTAINS; i < NUM_CAPTAINS; i++) {
        taken[i] = -1;
        if (charSelectStruct.slotTeam[i] >= 0) {
            count--;
            taken[i] = 0;
        } else {
            for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                if (k != player && charSelectStruct.cursorPos[k] == i && charSelectStruct.cursorTimer[k] != 0) {
                    count--;
                    taken[i] = k + 1;
                    break;
                }
            }
        }
    }
    if (charSelectStruct.randomTimer[player] >= 0) {
        charSelectStruct.randomTimer[player]--;
        if (charSelectStruct.randomTimer[player] & 1) {
            r = rand() % count;
            for (i = 0; i < NUM_CAPTAINS; i++) {
                if (taken[i] < 0) {
                    if (r == 0) {
                        charSelectStruct.cursorPos[player] = i;
                        break;
                    }
                    r--;
                }
            }
        }
    } else if ((pressed & INPUT_TRIGGER_R) && charSelectStruct.randomTimer[player] == -1) {
        charSelectStruct.randomTimer[player] = 30;
    } else if (repeat & INPUT_BUTTON_RIGHT) {
        col = charSelectStruct.cursorPos[player] % CAPTAINS_PER_PAGE;
        row = charSelectStruct.cursorPos[player] / CAPTAINS_PER_PAGE * CAPTAINS_PER_PAGE;
        for (i = 0; i < CAPTAINS_PER_PAGE; i++) {
            col++;
            if (col >= CAPTAINS_PER_PAGE) {
                col = 0;
            }
            if (taken[col + row] < 0) {
                break;
            }
        }
        charSelectStruct.cursorPos[player] = col + row;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (repeat & INPUT_BUTTON_LEFT) {
        col = charSelectStruct.cursorPos[player] % CAPTAINS_PER_PAGE;
        row = charSelectStruct.cursorPos[player] / CAPTAINS_PER_PAGE * CAPTAINS_PER_PAGE;
        for (i = 0; i < CAPTAINS_PER_PAGE; i++) {
            col--;
            if (col < 0) {
                col = CAPTAINS_PER_PAGE - 1;
            }
            if (taken[col + row] < 0) {
                break;
            }
        }
        charSelectStruct.cursorPos[player] = col + row;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (repeat & INPUT_BUTTON_DOWN) {
        row = (charSelectStruct.cursorPos[player] / CAPTAINS_PER_PAGE + 1) % CAPTAIN_GRID_ROWS;
        col = charSelectStruct.cursorPos[player] % CAPTAINS_PER_PAGE;
        for (k = 0; k < NEAREST_COLUMN_TRIES; k++) {
            if (taken[row * CAPTAINS_PER_PAGE + captainGridNearestColumns[col][k]] < 0) {
                break;
            }
        }
        if (k < NEAREST_COLUMN_TRIES) {
            charSelectStruct.cursorPos[player] = row * CAPTAINS_PER_PAGE + captainGridNearestColumns[col][k];
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    } else if (repeat & INPUT_BUTTON_UP) {
        row = charSelectStruct.cursorPos[player] / CAPTAINS_PER_PAGE;
        col = charSelectStruct.cursorPos[player] % CAPTAINS_PER_PAGE;
        if (--row < 0) {
            row = CAPTAIN_GRID_ROWS - 1;
        }
        for (k = 0; k < NEAREST_COLUMN_TRIES; k++) {
            if (taken[row * CAPTAINS_PER_PAGE + captainGridNearestColumns[col][k]] < 0) {
                break;
            }
        }
        if (k < NEAREST_COLUMN_TRIES) {
            charSelectStruct.cursorPos[player] = row * CAPTAINS_PER_PAGE + captainGridNearestColumns[col][k];
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    }
#else // only Mario and Wario can be picked in the trial: no random pick, and every direction moves to the next free one
    for (i = 0; i < NUM_CAPTAINS; i++) {
        taken[i] = -1;
        if (charSelectStruct.slotTeam[i] >= 0) {
            taken[i] = 0;
        } else if (i != TRIAL_SLOT_MARIO && i != TRIAL_SLOT_WARIO) {
            taken[i] = 0;
        } else {
            for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                if (k != player && charSelectStruct.cursorPos[k] == i && charSelectStruct.cursorTimer[k] != 0) {
                    taken[i] = k + 1;
                    break;
                }
            }
        }
    }
    if ((repeat & INPUT_BUTTON_RIGHT) || (repeat & INPUT_BUTTON_LEFT) || (repeat & INPUT_BUTTON_UP) ||
        (repeat & INPUT_BUTTON_DOWN)) {
        slot = charSelectStruct.cursorPos[player];
        for (i = 0; i < NUM_CAPTAINS; i++) {
            slot++;
            if (slot >= NUM_CAPTAINS) {
                slot = 0;
            }
            if (taken[slot] < 0) {
                break;
            }
        }
        charSelectStruct.cursorPos[player] = slot;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }
#endif
    charSelectStruct.selectedCharID[player] = mapCaptainCursorPositionToCharID[charSelectStruct.cursorPos[player]];
    if (pressed & INPUT_TRIGGER_L) {
        for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
            if (charSelectStruct.selectedCharID[player] == variantCharIDs[i][0]) {
                charSelectStruct.variantIndex[i]++;
                if (charSelectStruct.variantIndex[i] >= CSS_VARIANTS_PER_GROUP) {
                    charSelectStruct.variantIndex[i] = 0;
                } else if (variantCharIDs[i][charSelectStruct.variantIndex[i]] == (u8)CHAR_ID_NONE) {
                    charSelectStruct.variantIndex[i] = 0;
                }
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    }
    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        if (charSelectStruct.selectedCharID[player] == variantCharIDs[i][0]) {
            charSelectStruct.selectedCharID[player] = variantCharIDs[i][charSelectStruct.variantIndex[i]];
        }
    }
    return charSelectStruct.selectedCharID[player];
}

BOOL captainGrid_close(s32 arg) {

    if (charSelectStruct.gridClose[GRID_CAPTAINS] == GRID_CLOSE_NONE) {
        if (arg == 2) {
            charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_CROSS;
            charSelectStruct.charGridFromCaptains = 1;
        } else if (arg != 0) {
            charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_NOW;
        } else {
            charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_ANIMATE;
        }
    }

    if (charSelectStruct.gridClose[GRID_CAPTAINS] == GRID_CLOSE_DONE) {
        charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_NONE;
        return TRUE;
    }
    return FALSE;
}

void captainGrid_initValues(s32 cursor0, s32 cursor1, s32 cursor2, s32 cursor3, s32 allowRandom) {
    s32 i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        charSelectStruct.cursorTimer[i] = 0;
        charSelectStruct.cursorPos[i] = -1;
        if (allowRandom) {
            charSelectStruct.randomTimer[i] = -1;
        } else {
            charSelectStruct.randomTimer[i] = -2;
        }
    }

    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        charSelectStruct.variantIndex[i] = 0;
    }

    if (cursor0) {
        charSelectStruct.cursorPos[0] = 0;
    }
    if (cursor1) {
        charSelectStruct.cursorPos[1] = 1;
    }
    if (cursor2) {
        charSelectStruct.cursorPos[2] = 1;
    }
    if (cursor3) {
        charSelectStruct.cursorPos[3] = 1;
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorPos[i] >= 0) {
            charSelectStruct.selectedCharID[i] = mapCaptainCursorPositionToCharID[charSelectStruct.cursorPos[i]];
        }
    }

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        charSelectStruct.slotTeam[i] = -1;
    }
}

void captainGrid_update(void) {
    DrawingSceneStruct *item;
    s32 i;
    s32 k;
    s32 frame;
    s32 done;

    item = currentDrawingItem;
    // The cast matters: without it the compiler moves this store.
    *(u8 *)&charSelectStruct.gridFlags[GRID_FLAG_READY] = 0;
    frame = UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->frame);

    if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPENING) {
        done = 0;
        if (frame == 15) {
            CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->playMode = UI_PLAY_STOP;
            done = 1;
        }
        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(1)->frame) == 15) {
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_STOP;
            done++;
        }
        if (done == 2) {
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_OPEN;
            charSelectStruct.captainGridFromCharacters = 0;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPEN) {
        charSelectStruct.gridFlags[GRID_FLAG_READY] = 1;
        if (charSelectStruct.gridClose[GRID_CAPTAINS] == GRID_CLOSE_NOW) {
            goto remove;
        }
        if (charSelectStruct.gridClose[GRID_CAPTAINS] == GRID_CLOSE_ANIMATE) {
            CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->playMode = UI_PLAY_BACKWARD;
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_BACKWARD;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_CLOSING;
        } else if (charSelectStruct.gridClose[GRID_CAPTAINS] == GRID_CLOSE_CROSS) {
            CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->playMode = UI_PLAY_FORWARD;
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_FORWARD;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_CROSS_OUT;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_CLOSING) {
        if (frame <= 5) {
            goto remove;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_CROSS_OUT) {
        charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_DONE;
        if (charSelectStruct.captainGridActive == 2) {
            goto remove;
        }
        done = 0;
        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->frame) >= 55) {
            CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->playMode = UI_PLAY_STOP;
            done = 1;
        }
        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(1)->frame) >= 50) {
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_STOP;
            done++;
        }
        if (done >= 2) {
            charSelectStruct.captainGridActive = 2;
        }
    }

    if (CSS_CAPTAIN_SCENE_PHASE != CSS_GRID_PHASE_CROSS_OUT) {
        for (i = 0; i < NUM_CAPTAINS; i++) {
            s32 recIcon = i + REC_CAPTAIN_ICON;
            s32 recHighlight = i + REC_CAPTAIN_SLOT_HIGHLIGHT;
            s32 recTeamMark = i + REC_CAPTAIN_TEAM_MARK;
            if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPENING) {
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) >= 5) {
                    CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                }
            } else if (charSelectStruct.slotTeam[i] >= 0) {
                CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_FORWARD;
                CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_FORWARD;
                CSS_CAPTAIN_RECORD(recTeamMark)->flags |= UI_FLAG_VISIBLE;
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recTeamMark)->frame) <= 12) {
                    CSS_CAPTAIN_RECORD(recTeamMark)->frame = UI_FRAME(12);
                    CSS_CAPTAIN_RECORD(recTeamMark)->playMode = UI_PLAY_FORWARD;
                    for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                        if (charSelectStruct.cursorTimer[k] != 0 && charSelectStruct.cursorPos[k] == i) {
                            UI_RECORD_AT((MenuScene*)item, k, REC_CAPTAIN_PORT_CURSOR)->frame = 0;
                        }
                    }
                }
                if (charSelectStruct.markerVariant[charSelectStruct.slotTeam[i]] != 0) {
                    overrideUIPartTexture(item, recTeamMark, 1, 0x1A, (s8)charSelectStruct.slotTeam[i] + 4);
                } else {
                    overrideUIPartTexture(item, recTeamMark, 1, 0x1A, charSelectStruct.slotTeam[i]);
                }
            } else {
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recTeamMark)->frame) > 12) {
                    CSS_CAPTAIN_RECORD(recTeamMark)->playMode = UI_PLAY_BACKWARD;
                } else {
                    CSS_CAPTAIN_RECORD(recTeamMark)->flags &= ~UI_FLAG_VISIBLE;
                }
                for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                    if (charSelectStruct.cursorTimer[k] != 0 && charSelectStruct.cursorPos[k] == i) {
                        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) < 15) {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_FORWARD;
                        } else if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) > 15) {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_BACKWARD;
                        } else {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                        }
                        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recHighlight)->frame) < 10) {
                            CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_FORWARD;
                        } else {
                            CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_STOP;
                        }
                        CSS_CAPTAIN_RECORD(recHighlight)->rgba = 0xFFFFFF00 | (CSS_CAPTAIN_RECORD(recHighlight)->rgba & 0xFF);
                        break;
                    }
                }
                if (k >= 4) {
                    if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) > 5) {
                        CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                    }
                    if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recHighlight)->frame) != 0) {
                        CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_STOP;
                    }
                }
            }
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorTimer[i] != 0 && CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPEN) {
            if (charSelectStruct.markerVariant[i] != 0) {
                overrideUIPartTexture(item, REC_CAPTAIN_PORT_CURSOR + i, 1, 0x1A, i + 4);
            } else {
                overrideUIPartTexture(item, REC_CAPTAIN_PORT_CURSOR + i, 1, 0x1A, i);
            }
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_NUMBER)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, 15)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_NUMBER)->anchorSub = captainGridAnchors[charSelectStruct.cursorPos[i]];
            UI_RECORD_AT((MenuScene*)item, i, 15)->anchorSub = captainGridAnchors[charSelectStruct.cursorPos[i]];
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->anchorSub = captainGridAnchors[charSelectStruct.cursorPos[i]];
            if (UI_FRAME_NUMBER(UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->frame) < 12) {
                UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->frame = UI_FRAME(12);
            }
        } else {
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_NUMBER)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, 15)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CAPTAIN_PORT_CURSOR)->frame = 0;
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorTimer[i] != 0) {
            charSelectStruct.cursorTimer[i]--;
        }
    }
    return;

remove:
    charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_DONE;
    charSelectStruct.captainGridActive = 0;
    removeGraphicsElementFromScene(item);
    removeCurrentDrawingItem();
}

void captainGrid_init(void) {
    DrawingSceneStruct *item;
    s32 i;
    s32 j;
    s8 team;

    addGraphicsElementToScene(item = currentDrawingItem, captainGridUIRecords);
    if (charSelectStruct.captainGridFromCharacters != 0) {
        CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->frame = UI_FRAME(55);
        CSS_CAPTAIN_RECORD(REC_CAPTAIN_TRANSITION)->playMode = UI_PLAY_BACKWARD;
    }
    if (charSelectStruct.captainGridFromCharacters != 0) {
        CSS_CAPTAIN_RECORD(1)->frame = UI_FRAME(50);
        CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_BACKWARD;
    } else {
        CSS_CAPTAIN_RECORD(1)->frame = 0;
        CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_FORWARD;
    }

    for (i = 0; i < NUM_CAPTAINS; i++) {
        overrideUIPartTexture(item, REC_CAPTAIN_ICON + i, 1, 0x19, mapCaptainCursorPositionToCharID[i]);
#if VERSION < VERSION_JP // the trial covers the captains that cannot be picked
        if (i != TRIAL_SLOT_MARIO && i != TRIAL_SLOT_WARIO) {
            overrideUIPartTexture(item, (u32)i + REC_CAPTAIN_ICON, 1, 0x19, 0x36);
        }
#endif
        UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_ICON, i)->anchorSub = captainGridAnchors[i];
        if (charSelectStruct.captainGridFromCharacters != 0) {
            for (j = 0; j < NUM_CAPTAINS; j++) {
                if (captainCharIDs[j] == mapCaptainCursorPositionToCharID[i]) {
                    UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_ICON, i)->frame = UI_FRAME(5);
                    UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_ICON, i)->playMode = UI_PLAY_STOP;
                    break;
                }
            }
        }
        UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_TEAM_MARK, i)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_TEAM_MARK, i)->anchorSub = captainGridAnchors[i];
        UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_SLOT_HIGHLIGHT, i)->anchorSub = captainGridAnchors[i];
        if (charSelectStruct.slotTeam[i] >= 0) {
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_ICON, i)->frame = UI_FRAME(25);
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_ICON, i)->playMode = UI_PLAY_STOP;
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_SLOT_HIGHLIGHT, i)->frame = UI_FRAME(25);
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_SLOT_HIGHLIGHT, i)->playMode = UI_PLAY_STOP;
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_TEAM_MARK, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_TEAM_MARK, i)->frame = UI_FRAME(25);
            UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_TEAM_MARK, i)->playMode = UI_PLAY_STOP;
            team = charSelectStruct.slotTeam[i];
            if (charSelectStruct.markerVariant[team] != 0) {
                overrideUIPartTexture(item, REC_CAPTAIN_TEAM_MARK + i, 1, 0x1A, team + 4);
            } else {
                overrideUIPartTexture(item, REC_CAPTAIN_TEAM_MARK + i, 1, 0x1A, team);
            }
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        UI_RECORD_AT((MenuScene*)item, REC_CAPTAIN_PORT_NUMBER, i)->frame = UI_FRAME(i);
        if (charSelectStruct.markerVariant[i] != 0) {
            overrideUIPartTexture(item, REC_CAPTAIN_PORT_CURSOR + i, 1, 0x1A, i + 4);
        } else {
            overrideUIPartTexture(item, REC_CAPTAIN_PORT_CURSOR + i, 1, 0x1A, i);
        }
    }

    charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_NONE;
    charSelectStruct.gridFlags[GRID_FLAG_READY] = 0;
    CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_OPENING;
    charSelectStruct.captainGridActive = 1;
    currentDrawingItem->func = captainGrid_update;
}

int getCursorCharacter(int team) {
    int slot = charSelectStruct.cursorPos[team];

    if (charSelectStruct.slotUnavailable[slot] != 0) {
        return -1;
    }
    return characterIconsOnCSS[slot];
}

void markCharacterUnavailable(int charID) {
    int i;

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        if (characterIconsOnCSS[i] == charID) {
            charSelectStruct.slotUnavailable[i] = 1;
            return;
        }
    }
}

int charGrid_separateCursors(int portA, int portB) {
    s32 candidates[8];
    s32 state[CHAR_SELECT_GRID_SLOTS];
    s32 count;
    s32 i;
    s32 p;
    s32 cur;

    if (charSelectStruct.cursorPos[portA] != charSelectStruct.cursorPos[portB]) {
        return -2;
    }

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        state[i] = -1;
        if (charSelectStruct.slotUnavailable[i] != 0) {
            state[i] = 0;
        } else if (charSelectStruct.slotTeam[i] >= 0) {
            state[i] = 0;
        } else if (characterIconsOnCSS[i] == 0xFF) {
            state[i] = 5;
        } else {
            for (p = 0; p < 4; p++) {
                if (charSelectStruct.cursorPos[p] == i && charSelectStruct.cursorTimer[p] != 0) {
                    state[i] = p + 1;
                    break;
                }
            }
        }
    }

    cur = charSelectStruct.cursorPos[portA];
    for (i = 0; i < 8; i++) {
        candidates[i] = -1;
    }
    count = 0;
    if (cur - 13 >= 0 && state[cur - 13] < 0) {
        candidates[0] = cur - 13;
        count = 1;
    }
    if (cur - 12 >= 0 && state[cur - 12] < 0) {
        candidates[count++] = cur - 12;
    }
    if (cur - 11 >= 0 && state[cur - 11] < 0) {
        candidates[count++] = cur - 11;
    }
    if (cur - 1 >= 0 && state[cur - 1] < 0) {
        candidates[count++] = cur - 1;
    }
    if (cur + 1 < CHAR_SELECT_GRID_SLOTS && state[cur + 1] < 0) {
        candidates[count++] = cur + 1;
    }
    if (cur + 11 < CHAR_SELECT_GRID_SLOTS && state[cur + 11] < 0) {
        candidates[count++] = cur + 11;
    }
    if (cur + 12 < CHAR_SELECT_GRID_SLOTS && state[cur + 12] < 0) {
        candidates[count++] = cur + 12;
    }
    if (cur + 13 < CHAR_SELECT_GRID_SLOTS && state[cur + 13] < 0) {
        candidates[count++] = cur + 13;
    }

    // BUG: count is 0 when every neighbor is taken, which divides by zero. The
    // checks above also let the cursor wrap to the next or previous row.
    cur = candidates[rand() % count];
    charSelectStruct.cursorPos[portB] = cur;
    return characterIconsOnCSS[cur];
}

void charGrid_setCursors(BOOL valuesAreCharIDs, int cursor0, int cursor1, int cursor2, int cursor3, BOOL excludeAllCursors) {
    int requests[4];
    int avail[CHAR_SELECT_GRID_SLOTS];
    int count;
    int i;
    int trackerIdx;
    int j;
    int p;
    int r;

    requests[0] = cursor0;
    requests[1] = cursor1;
    requests[2] = cursor2;
    requests[3] = cursor3;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorPos[i] >= 0 && requests[i] >= 0) {
            if (valuesAreCharIDs == FALSE) {
                charSelectStruct.cursorPos[i] = requests[i];
            } else {
                trackerIdx = characterStaticIndexes[requests[i]].trackerIdx;
                for (j = 0; j < CHAR_SELECT_GRID_SLOTS; j++) {
                    if (trackerIdx == characterIconsOnCSS[j]) {
                        charSelectStruct.cursorPos[i] = j;
                        break;
                    }
                }
            }
        }
    }

    if (cursor0 == -3 || cursor1 == -3 || cursor2 == -3 || cursor3 == -3) {
        for (j = 0, count = CHAR_SELECT_GRID_SLOTS; j < CHAR_SELECT_GRID_SLOTS; j++) {
            avail[j] = 1;
            if (charSelectStruct.slotTeam[j] >= 0) {
                avail[j] = 0;
                count--;
            } else if (characterIconsOnCSS[j] == 0xFF) {
                avail[j] = 0;
                count--;
            } else if (characterStaticIndexes[characterIconsOnCSS[j]].canBeRandomPicked == 0) {
                avail[j] = 0;
                count--;
            } else {
                for (p = 0; p < 4; p++) {
                    if (charSelectStruct.cursorPos[p] == j &&
                        (charSelectStruct.cursorTimer[p] != 0 || excludeAllCursors)) {
                        avail[j] = 0;
                        count--;
                        break;
                    }
                }
            }
        }

        for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
            if (requests[i] == -3) {
                r = rand() % count;
                for (j = 0; j < CHAR_SELECT_GRID_SLOTS; j++) {
                    if (avail[j] != 0) {
                        if (r == 0) {
                            charSelectStruct.cursorPos[i] = j;
#if VERSION >= VERSION_US
                            charSelectStruct.cursorTimer[i] = 3;
#endif
                            avail[j] = 0;
                            count--;
                            break;
                        }
                        r--;
                    }
                }
            }
        }
    }

    if (cursor0 <= -2 || cursor1 <= -2 || cursor2 <= -2 || cursor3 <= -2) {
        for (j = 0, count = CHAR_SELECT_GRID_SLOTS; j < CHAR_SELECT_GRID_SLOTS; j++) {
            avail[j] = -1;
            if (charSelectStruct.slotUnavailable[j] != 0) {
                avail[j] = 0;
                count--;
            } else if (charSelectStruct.slotTeam[j] >= 0) {
                avail[j] = 0;
                count--;
            } else if (characterIconsOnCSS[j] == 0xFF) {
                avail[j] = 5;
                count--;
            } else {
                for (p = 0; p < 4; p++) {
                    if (charSelectStruct.cursorPos[p] == j && charSelectStruct.cursorTimer[p] != 0) {
                        avail[j] = p + 1;
                        count--;
                        break;
                    }
                }
            }
        }

        for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
            if (requests[i] == -2) {
                r = rand() % count;
                for (j = 0; j < CHAR_SELECT_GRID_SLOTS; j++) {
                    if (avail[j] < 0) {
                        if (r == 0) {
                            charSelectStruct.cursorPos[i] = j;
                            count--;
                            break;
                        }
                        r--;
                    }
                }
            }
        }
    }
}

void charGrid_setSlotTeam(s32 team, s32 charID, BOOL add) {
    int i;
#ifdef __MWERKS__
    int id = characterStaticIndexes[charID].trackerIdx;
#else // for an empty roster slot this reads captainCharIDs[7], which comes before the table
    int id = charID == CHAR_ID_NONE ? captainCharIDs[7] : characterStaticIndexes[charID].trackerIdx;
#endif

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        if (characterIconsOnCSS[i] == id) {
            if (add) {
                charSelectStruct.slotTeam[i] = team;
            } else {
                charSelectStruct.slotTeam[i] = -1;
            }
            return;
        }
    }
}

s32 charGrid_moveCursor(s32 player, u16 held, u16 pressed, u16 repeat, s32 solo) {
    s32 taken[CHAR_SELECT_GRID_SLOTS];
    s32 count;
    s32 i;
    s32 j;
    s32 k;
    s32 r;
    s32 col;
    s16 slot;

    count = CHAR_SELECT_GRID_SLOTS;
    charSelectStruct.cursorTimer[player] = 3;
    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        taken[i] = -1;
        if (charSelectStruct.slotUnavailable[i] != 0 && charSelectStruct.randomTimer[player] >= 0) {
            count--;
            taken[i] = 0;
#if VERSION >= VERSION_JP // in the demos a random pick can stop on a character that a team already has
        } else if (charSelectStruct.slotTeam[i] >= 0 && charSelectStruct.randomTimer[player] >= 0) {
            count--;
            taken[i] = 0;
#endif
        } else if (characterIconsOnCSS[i] == (u8)CHAR_ID_NONE) {
            count--;
            taken[i] = 5;
        } else if (solo != 1) {
            for (j = 0; j < 4; j++) {
                if (j != player && charSelectStruct.cursorPos[j] == i && charSelectStruct.cursorTimer[j] != 0) {
                    count--;
                    taken[i] = j + 1;
                    break;
                }
            }
        }
    }
    if (charSelectStruct.randomTimer[player] >= 0) {
        charSelectStruct.randomTimer[player]--;
        if (charSelectStruct.randomTimer[player] & 1) {
            r = rand() % count;
            for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
                if (taken[i] < 0) {
                    if (r == 0) {
                        charSelectStruct.cursorPos[player] = i;
                        break;
                    }
                    r--;
                }
            }
        }
    } else if ((pressed & INPUT_TRIGGER_R) && charSelectStruct.randomTimer[player] == -1) {
        charSelectStruct.randomTimer[player] = 30;
    } else if (repeat & INPUT_BUTTON_RIGHT) {
        col = charSelectStruct.cursorPos[player] % CHAR_SELECT_GRID_COLUMNS;
        j = charSelectStruct.cursorPos[player] / CHAR_SELECT_GRID_COLUMNS * CHAR_SELECT_GRID_COLUMNS;
        for (i = 0; i < CHAR_SELECT_GRID_COLUMNS; i++) {
            col++;
            if (col >= CHAR_SELECT_GRID_COLUMNS) {
                col = 0;
            }
            if (taken[col + j] < 0) {
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                break;
            }
        }
        charSelectStruct.cursorPos[player] = col + j;
    } else if (repeat & INPUT_BUTTON_LEFT) {
        col = charSelectStruct.cursorPos[player] % CHAR_SELECT_GRID_COLUMNS;
        j = charSelectStruct.cursorPos[player] / CHAR_SELECT_GRID_COLUMNS * CHAR_SELECT_GRID_COLUMNS;
        for (i = 0; i < CHAR_SELECT_GRID_COLUMNS; i++) {
            col--;
            if (col < 0) {
                col = CHAR_SELECT_GRID_COLUMNS - 1;
            }
            if (taken[col + j] < 0) {
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                break;
            }
        }
        charSelectStruct.cursorPos[player] = col + j;
    } else if (repeat & INPUT_BUTTON_DOWN) {
        j = (charSelectStruct.cursorPos[player] / CHAR_SELECT_GRID_COLUMNS + 1) % CHAR_SELECT_GRID_ROWS;
        col = charSelectStruct.cursorPos[player] % CHAR_SELECT_GRID_COLUMNS;
        for (k = 0; k < CHAR_SELECT_GRID_COLUMNS; k++) {
            if (taken[j * CHAR_SELECT_GRID_COLUMNS + charGridNearestColumns[col][k]] < 0) {
                break;
            }
        }
        if (k < CHAR_SELECT_GRID_COLUMNS) {
            charSelectStruct.cursorPos[player] = j * CHAR_SELECT_GRID_COLUMNS + charGridNearestColumns[col][k];
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    } else if (repeat & INPUT_BUTTON_UP) {
        j = charSelectStruct.cursorPos[player] / CHAR_SELECT_GRID_COLUMNS;
        col = charSelectStruct.cursorPos[player] % CHAR_SELECT_GRID_COLUMNS;
        if (--j < 0) {
            j = CHAR_SELECT_GRID_ROWS - 1;
        }
        for (k = 0; k < CHAR_SELECT_GRID_COLUMNS; k++) {
            if (taken[j * CHAR_SELECT_GRID_COLUMNS + charGridNearestColumns[col][k]] < 0) {
                break;
            }
        }
        if (k < CHAR_SELECT_GRID_COLUMNS) {
            charSelectStruct.cursorPos[player] = j * CHAR_SELECT_GRID_COLUMNS + charGridNearestColumns[col][k];
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    }
    slot = charSelectStruct.cursorPos[player];
    if (charSelectStruct.slotTeam[slot] >= 0) {
        return CHAR_ID_NONE;
    }
    if (charSelectStruct.slotUnavailable[slot] != 0) {
        return CHAR_ID_NONE;
    }
    charSelectStruct.selectedCharID[player] = characterIconsOnCSS[slot];
    if (pressed & INPUT_TRIGGER_L) {
        for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
            if (charSelectStruct.selectedCharID[player] == variantCharIDs[i][0]) {
                charSelectStruct.variantIndex[i]++;
                if (charSelectStruct.variantIndex[i] >= CSS_VARIANTS_PER_GROUP) {
                    charSelectStruct.variantIndex[i] = 0;
                } else if (variantCharIDs[i][charSelectStruct.variantIndex[i]] == (u8)CHAR_ID_NONE) {
                    charSelectStruct.variantIndex[i] = 0;
                }
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    }
    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        if (charSelectStruct.selectedCharID[player] == variantCharIDs[i][0]) {
            charSelectStruct.selectedCharID[player] = variantCharIDs[i][charSelectStruct.variantIndex[i]];
        }
    }
    return charSelectStruct.selectedCharID[player];
}

s32 charGrid_close(s32 arg) {
    if (charSelectStruct.gridClose[GRID_CHARACTERS] == GRID_CLOSE_NONE) {
        if (arg == 2) {
            charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_CROSS;
            charSelectStruct.captainGridFromCharacters = 1;
        } else if (arg != 0) {
            charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_NOW;
        } else {
            charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_ANIMATE;
        }
    }

    if (charSelectStruct.gridClose[GRID_CHARACTERS] == GRID_CLOSE_DONE) {
        charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_NONE;
        return TRUE;
    }
    return FALSE;
}

/* cursor0-3: 0 no cursor, 1 a player's, 2 a computer player's. */
void charGrid_initValues(s32 cursor0, s32 cursor1, s32 cursor2, s32 cursor3, s32 allowRandom, s32 hideLocked) {
    s32 i;

    charSelectStruct.gridFlags[GRID_FLAG_HIDE_LOCKED] = hideLocked;

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        charSelectStruct.slotUnavailable[i] = 0;
    }

    if (hideLocked != 0) {
        for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
            if (characterIconsOnCSS[i] != 0xFF && !isCharacterUnlocked(characterIconsOnCSS[i])) {
                charSelectStruct.slotUnavailable[i] = 1;
            }
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        charSelectStruct.cursorTimer[i] = 0;
        charSelectStruct.cursorPos[i] = -1;
        charSelectStruct.markerVariant[i] = 0;
        if (allowRandom != 0) {
            charSelectStruct.randomTimer[i] = -1;
        } else {
            charSelectStruct.randomTimer[i] = -2;
        }
    }

    for (i = 0; i < CSS_VARIANT_GROUPS; i++) {
        charSelectStruct.variantIndex[i] = 0;
    }

    if (cursor0 != 0) {
        charSelectStruct.cursorPos[0] = 0;
        if (cursor0 == 2) {
            charSelectStruct.markerVariant[0] = 1;
        }
    }
    if (cursor1 != 0) {
        charSelectStruct.cursorPos[1] = 1;
        if (cursor1 == 2) {
            charSelectStruct.markerVariant[1] = 1;
        }
    }
    if (cursor2 != 0) {
        charSelectStruct.cursorPos[2] = 3;
        if (cursor2 == 2) {
            charSelectStruct.markerVariant[2] = 1;
        }
    }
    if (cursor3 != 0) {
        charSelectStruct.cursorPos[3] = 4;
        if (cursor3 == 2) {
            charSelectStruct.markerVariant[3] = 1;
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorPos[i] >= 0) {
            charSelectStruct.selectedCharID[i] = characterIconsOnCSS[charSelectStruct.cursorPos[i]];
        }
    }

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        charSelectStruct.slotTeam[i] = -1;
    }
}

void charGrid_update(void) {
    DrawingSceneStruct *item;
    s32 i;
    s32 k;
    s32 frame;

    item = currentDrawingItem;
    // The cast matters: without it the compiler moves this store.
    *(u8 *)&charSelectStruct.gridFlags[GRID_FLAG_READY] = 0;
    frame = UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->frame);

    if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPENING) {
        if (frame >= 20) {
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->playMode = UI_PLAY_STOP;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_OPEN;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPEN) {
        charSelectStruct.gridFlags[GRID_FLAG_READY] = 1;
        if (charSelectStruct.gridClose[GRID_CHARACTERS] == GRID_CLOSE_NOW) {
            goto remove;
        }
        if (charSelectStruct.gridClose[GRID_CHARACTERS] == GRID_CLOSE_ANIMATE) {
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->elementIndex = 0x13;
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->frame = UI_FRAME(20);
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->playMode = UI_PLAY_BACKWARD;
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_FORWARD;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_CLOSING;
        } else if (charSelectStruct.gridClose[GRID_CHARACTERS] == GRID_CLOSE_CROSS) {
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->elementIndex = 0x14;
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->frame = UI_FRAME(20);
            CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->playMode = UI_PLAY_BACKWARD;
            CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_CROSS_OUT;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_CLOSING) {
        if (frame <= 0) {
            goto remove;
        }
    } else if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_CROSS_OUT) {
        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(1)->frame) >= 50) {
            CSS_CAPTAIN_RECORD(1)->playMode = UI_PLAY_STOP;
        }
        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->frame) == 0) {
            charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_DONE;
        }
        if (charSelectStruct.captainGridActive != 0) {
            goto remove;
        }
    }

    if (CSS_CAPTAIN_SCENE_PHASE != CSS_GRID_PHASE_CROSS_OUT) {
        for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
            s32 recIcon = i + REC_CHAR_ICON;
            s32 recHighlight = i + REC_CHAR_SLOT_HIGHLIGHT;
            s32 recTeamMark = i + REC_CHAR_TEAM_MARK;
            if (characterIconsOnCSS[i] == 0xFF) {
                continue;
            }
            if (CSS_CAPTAIN_SCENE_PHASE == CSS_GRID_PHASE_OPENING) {
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) >= 5) {
                    CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                }
            } else if (charSelectStruct.slotTeam[i] >= 0) {
                CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_FORWARD;
                CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_FORWARD;
                CSS_CAPTAIN_RECORD(recTeamMark)->flags |= UI_FLAG_VISIBLE;
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recTeamMark)->frame) <= 12) {
                    CSS_CAPTAIN_RECORD(recTeamMark)->frame = UI_FRAME(12);
                    CSS_CAPTAIN_RECORD(recTeamMark)->playMode = UI_PLAY_FORWARD;
                    for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                        if (charSelectStruct.cursorTimer[k] != 0 && charSelectStruct.cursorPos[k] == i) {
                            UI_RECORD_AT((MenuScene*)item, k, REC_CHAR_PORT_CURSOR)->frame = 0;
                        }
                    }
                }
                if (charSelectStruct.markerVariant[charSelectStruct.slotTeam[i]] != 0) {
                    overrideUIPartTexture(item, recTeamMark, 1, 0x1A, (s8)charSelectStruct.slotTeam[i] + 4);
                } else {
                    overrideUIPartTexture(item, recTeamMark, 1, 0x1A, charSelectStruct.slotTeam[i]);
                }
            } else {
                if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recTeamMark)->frame) > 12) {
                    CSS_CAPTAIN_RECORD(recTeamMark)->playMode = UI_PLAY_BACKWARD;
                } else {
                    CSS_CAPTAIN_RECORD(recTeamMark)->flags &= ~UI_FLAG_VISIBLE;
                }
                for (k = 0; k < PAD_MAX_CONTROLLERS; k++) {
                    if (charSelectStruct.cursorTimer[k] != 0 && charSelectStruct.cursorPos[k] == i) {
                        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) < 15) {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_FORWARD;
                        } else if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) > 15) {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_BACKWARD;
                        } else {
                            CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                        }
                        if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recHighlight)->frame) < 10) {
                            CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_FORWARD;
                        } else {
                            CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_STOP;
                        }
                        CSS_CAPTAIN_RECORD(recHighlight)->rgba = 0xFFFFFF00 | (CSS_CAPTAIN_RECORD(recHighlight)->rgba & 0xFF);
                        break;
                    }
                }
                if (k >= PAD_MAX_CONTROLLERS) {
                    if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recIcon)->frame) > 5) {
                        CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        CSS_CAPTAIN_RECORD(recIcon)->playMode = UI_PLAY_STOP;
                    }
                    if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(recHighlight)->frame) != 0) {
                        CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        CSS_CAPTAIN_RECORD(recHighlight)->playMode = UI_PLAY_STOP;
                    }
                }
            }
        }
    } else {
        for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
            if (UI_FRAME_NUMBER(CSS_CAPTAIN_RECORD(i + REC_CHAR_ICON)->frame) <= 5) {
                CSS_CAPTAIN_RECORD(i + REC_CHAR_ICON)->playMode = UI_PLAY_STOP;
            }
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorTimer[i] != 0 && CSS_CAPTAIN_SCENE_PHASE <= CSS_GRID_PHASE_OPEN) {
            if (charSelectStruct.markerVariant[i] != 0) {
                overrideUIPartTexture(item, REC_CHAR_PORT_CURSOR + i, 1, 0x1A, i + 4);
            } else {
                overrideUIPartTexture(item, REC_CHAR_PORT_CURSOR + i, 1, 0x1A, i);
            }
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_NUMBER)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, 39)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_NUMBER)->anchorSub = charGridAnchors[charSelectStruct.cursorPos[i]];
            UI_RECORD_AT((MenuScene*)item, i, 39)->anchorSub = charGridAnchors[charSelectStruct.cursorPos[i]];
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->anchorSub = charGridAnchors[charSelectStruct.cursorPos[i]];
            if (UI_FRAME_NUMBER(UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->frame) < 12) {
                UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->playMode = UI_PLAY_STOP;
                UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->frame = UI_FRAME(12);
            }
        } else {
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_NUMBER)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, 39)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, i, REC_CHAR_PORT_CURSOR)->frame = 0;
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (charSelectStruct.cursorTimer[i] != 0) {
            charSelectStruct.cursorTimer[i]--;
        }
    }
    return;

remove:
    charSelectStruct.charGridFromCaptains = 0;
    charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_DONE;
    removeGraphicsElementFromScene(item);
    removeCurrentDrawingItem();
}

void charGrid_init(void) {
    DrawingSceneStruct *item = currentDrawingItem;
    s32 i;
    s32 j;
    s32 icon;
    s8 team;

    if (charSelectStruct.captainGridActive == 1) {
        return;
    }

    addGraphicsElementToScene(item, charGridUIRecords);
    if (charSelectStruct.charGridFromCaptains == 1) {
        CSS_CAPTAIN_RECORD(REC_CHAR_TRANSITION)->elementIndex = 0x14;
    }
    CSS_CAPTAIN_RECORD(1)->frame = UI_FRAME(50);

    for (i = 0; i < CHAR_SELECT_GRID_SLOTS; i++) {
        if (characterIconsOnCSS[i] == (u8)CHAR_ID_NONE) {
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_ICON, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_SLOT_HIGHLIGHT, i)->flags &= ~UI_FLAG_VISIBLE;
        } else {
            icon = characterIconsOnCSS[i];
            if (charSelectStruct.slotUnavailable[i] != 0) {
                icon = 0x36;
            }
            overrideUIPartTexture(item, REC_CHAR_ICON + i, 1, 0x19, icon);
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_ICON, i)->anchorSub = charGridAnchors[i];
            if (charSelectStruct.charGridFromCaptains == 1) {
                for (j = 0; j < NUM_CAPTAINS; j++) {
                    if (captainCharIDs[j] == icon) {
                        UI_RECORD_AT((MenuScene*)item, REC_CHAR_ICON, i)->frame = UI_FRAME(5);
                        UI_RECORD_AT((MenuScene*)item, REC_CHAR_ICON, i)->playMode = UI_PLAY_STOP;
                        break;
                    }
                }
            }
            if (icon < NUM_CHOOSABLE_CHARACTERS) {
                if (g_d_GameSettings.exhibitionMatchInd == 0) {
                    if (g_Challenge.charIsSuperstar[icon] != 0) {
                        UI_RECORD_AT((MenuScene*)item, REC_CHAR_SUPERSTAR, i)->flags |= UI_FLAG_VISIBLE;
                    }
                } else if (superstarUnlocked[icon] != 0) {
                    UI_RECORD_AT((MenuScene*)item, REC_CHAR_SUPERSTAR, i)->flags |= UI_FLAG_VISIBLE;
                }
            }
        }
        UI_RECORD_AT((MenuScene*)item, REC_CHAR_TEAM_MARK, i)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)item, REC_CHAR_TEAM_MARK, i)->anchorSub = charGridAnchors[i];
        if (charSelectStruct.slotTeam[i] >= 0) {
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_ICON, i)->frame = UI_FRAME(25);
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_ICON, i)->playMode = UI_PLAY_STOP;
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_SLOT_HIGHLIGHT, i)->frame = UI_FRAME(25);
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_SLOT_HIGHLIGHT, i)->playMode = UI_PLAY_STOP;
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_TEAM_MARK, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_TEAM_MARK, i)->frame = UI_FRAME(25);
            UI_RECORD_AT((MenuScene*)item, REC_CHAR_TEAM_MARK, i)->playMode = UI_PLAY_STOP;
            team = charSelectStruct.slotTeam[i];
            if (charSelectStruct.markerVariant[team] != 0) {
                overrideUIPartTexture(item, REC_CHAR_TEAM_MARK + i, 1, 0x1A, team + 4);
            } else {
                overrideUIPartTexture(item, REC_CHAR_TEAM_MARK + i, 1, 0x1A, team);
            }
        }
    }

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        UI_RECORD_AT((MenuScene*)item, REC_CHAR_PORT_NUMBER, i)->frame = UI_FRAME(i);
        if (charSelectStruct.markerVariant[i] != 0) {
            overrideUIPartTexture(item, REC_CHAR_PORT_CURSOR + i, 1, 0x1A, i + 4);
        } else {
            overrideUIPartTexture(item, REC_CHAR_PORT_CURSOR + i, 1, 0x1A, i);
        }
    }

    charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_NONE;
    charSelectStruct.gridFlags[GRID_FLAG_READY] = 0;
    CSS_CAPTAIN_SCENE_PHASE = CSS_GRID_PHASE_OPENING;
    currentDrawingItem->func = charGrid_update;
}

void resetCharGridTransitions(void) {
    charSelectStruct.captainGridActive = 0;
    charSelectStruct.charGridFromCaptains = 0;
    charSelectStruct.captainGridFromCharacters = 0;
    charSelectStruct.gridClose[GRID_CHARACTERS] = GRID_CLOSE_NONE;
    charSelectStruct.gridClose[GRID_CAPTAINS] = GRID_CLOSE_NONE;
    charSelectStruct.gridClose[GRID_CHALLENGE_CAPTAINS] = GRID_CLOSE_NONE;
}
