#include "menus/challenge/challenge_save_select_ui.h"
#include "main/challenge/unlocks.h"
#include "menus/system/debug_menu_text.h"
#include "game/match_setup/match_loading.h"
#include "menus/records/records_trophy_scene.h"
#include "main/system/scene_task_list.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/team_management/roster_data.h"
#include "game/challenge/challenge_state.h"
#include "C3/geoPalette/geoPalette.h"
#include "C3/actor/act.h"
#include "main/graphics/texture_header.h"
#include "main/text/text.h"
#include "main/team_management/orderchange.h"
#include "main/ui/scene_transition.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/file/assets.h"
#include "menus/challenge/challenge_save_select.h"
#include "menus/challenge/challenge_tables.h"
#include "menus/character_select/css_work.h"
#include "main/mcard/save.h"
#include "main/team_management/team_state.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/challenge/challenge_map_models.h"
#include "menus/character_select/menu_cursors.h"

#define REP_HEADER_DATA_FN getRepHeaderData_menus_challenge_map_hud
#include "header_rep_data.h"

// The rows of saveSelectFileRecords. Most names are one row per slot, 0 to 2, or a run of rows per slot.
enum {
    REC_SAVE_FILE_ROOT = 0,                // the scene's root; the close animation runs on it
    REC_SAVE_FILE_SLOT = 4,                // the slot panel: its difficulty, and its state (used or empty)
    REC_SAVE_FILE_BORDER = 7,              // the slot's frame: cursor, copy source or plain
    REC_SAVE_FILE_CAPTAIN = 11,            // the captain portrait
    REC_SAVE_FILE_COIN_DIGITS = 14,        // three digits per slot, of the coin count
    REC_SAVE_FILE_PLAYER = 26,             // eight rows per slot, one per player in the saved lineup
    REC_SAVE_FILE_SHOP_ITEM = 50,          // the shop item
    REC_SAVE_FILE_NUMBER = 56,             // the slot's number
    REC_SAVE_FILE_CLEARED_DIFFICULTY = 59, // the difficulty the file was cleared on
    REC_SAVE_FILE_CURSOR = 63,             // the cursor over the slot
    REC_SAVE_FILE_COPY_MARK = 66,          // the mark on the slot being copied
};

// The rows of the file menus (saveSelectMenuRecords2, 4 and 5). All three use the same rows.
enum {
    REC_SAVE_MENU_PANEL = 1,               // the menu's panel, which opens and closes
    REC_SAVE_MENU_OPTION = 3,              // one row per option, in the order saveSelect_getOptionRow gives
};

u8 lbl_2_bss_34009C[0xA4];
// Nothing in the shipped game reads this 0x400-byte buffer. It is this unit's
// first common (emitted last-defined first), so mwld gives it a 0x4A4 slot:
// 0x400 plus lbl_2_bss_34009C's 0xA4, which lands right after it.
u8 lbl_2_bss_33FBF8[0x400];

DebugMenuText debugMenuText_saveSelectUI = {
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

u8 lbl_2_data_2ECBC[0x28] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6,
    0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8,
    7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

static UIRecordDescriptor saveSelectFileRecords[VERSION < VERSION_JP ? 73 : 70] = {
    UI_DESC(14, UI_DESC_PLAYING, 20, UI_NO_PARENT, 8, 0), // REC_SAVE_FILE_ROOT
    UI_DESC(15, UI_DESC_PLAYING, 19, 0, 8, 2),
    UI_DESC(15, UI_DESC_PLAYING, 19, 0, 8, 1),
    UI_DESC(15, UI_DESC_PLAYING, 19, 0, 8, 0),
    UI_DESC(17, UI_DESC_PLAYING, 7, 0, 8, 2), // REC_SAVE_FILE_SLOT
    UI_DESC(17, UI_DESC_PLAYING, 7, 0, 8, 1),
    UI_DESC(17, UI_DESC_PLAYING, 7, 0, 8, 0),
    UI_DESC(18, UI_DESC_PLAYING, 8, 0, 8, 2), // REC_SAVE_FILE_BORDER
    UI_DESC(18, UI_DESC_PLAYING, 8, 0, 8, 1),
    UI_DESC(18, UI_DESC_PLAYING, 8, 0, 8, 0),
    UI_DESC(11, UI_DESC_PLAYING, 20, UI_NO_PARENT, 8, 0),
    UI_DESC(12, UI_DESC_PLAYING, 8, 10, 8, 5), // REC_SAVE_FILE_CAPTAIN
    UI_DESC(12, UI_DESC_PLAYING, 8, 10, 8, 4),
    UI_DESC(12, UI_DESC_PLAYING, 8, 10, 8, 3),
    UI_DESC(10, UI_DESC_PLAYING, 7, 1, 8, 2), // REC_SAVE_FILE_COIN_DIGITS
    UI_DESC(10, UI_DESC_PLAYING, 7, 1, 8, 3),
    UI_DESC(10, UI_DESC_PLAYING, 7, 1, 8, 4),
    UI_DESC(10, UI_DESC_PLAYING, 7, 2, 8, 2),
    UI_DESC(10, UI_DESC_PLAYING, 7, 2, 8, 3),
    UI_DESC(10, UI_DESC_PLAYING, 7, 2, 8, 4),
    UI_DESC(10, UI_DESC_PLAYING, 7, 3, 8, 2),
    UI_DESC(10, UI_DESC_PLAYING, 7, 3, 8, 3),
    UI_DESC(10, UI_DESC_PLAYING, 7, 3, 8, 4),
    UI_DESC(22, UI_DESC_PLAYING, 7, 1, 8, 1),
    UI_DESC(22, UI_DESC_PLAYING, 7, 2, 8, 1),
    UI_DESC(22, UI_DESC_PLAYING, 7, 3, 8, 1),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 0), // REC_SAVE_FILE_PLAYER
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 1),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 2),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 3),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 4),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 5),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 6),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 23, 1, 7),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 0),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 1),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 2),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 3),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 4),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 5),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 6),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 24, 1, 7),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 0),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 1),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 2),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 3),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 4),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 5),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 6),
    UI_DESC(US_JP_DEMO(131, 131, 130), UI_DESC_STOPPED, 7, 25, 1, 7),
    UI_DESC(23, UI_DESC_PLAYING, 7, 1, 8, 5), // REC_SAVE_FILE_SHOP_ITEM
    UI_DESC(23, UI_DESC_PLAYING, 7, 2, 8, 5),
    UI_DESC(23, UI_DESC_PLAYING, 7, 3, 8, 5),
    UI_DESC(25, UI_DESC_STOPPED, 7, 1, 8, 6),
    UI_DESC(25, UI_DESC_STOPPED, 7, 2, 8, 6),
    UI_DESC(25, UI_DESC_STOPPED, 7, 3, 8, 6),
    UI_DESC(8, UI_DESC_PLAYING, 7, 1, 8, 7), // REC_SAVE_FILE_NUMBER
    UI_DESC(8, UI_DESC_PLAYING, 7, 2, 8, 7),
    UI_DESC(8, UI_DESC_PLAYING, 7, 3, 8, 7),
    UI_DESC(7, UI_DESC_HIDDEN, 7, 1, 8, 8), // REC_SAVE_FILE_CLEARED_DIFFICULTY
    UI_DESC(7, UI_DESC_HIDDEN, 7, 2, 8, 8),
    UI_DESC(7, UI_DESC_HIDDEN, 7, 3, 8, 8),
    UI_DESC(2, UI_DESC_PLAYING, 20, UI_NO_PARENT, 8, 0),
    UI_DESC(3, UI_DESC_PLAYING, 7, 62, 8, 2), // REC_SAVE_FILE_CURSOR
    UI_DESC(3, UI_DESC_PLAYING, 7, 62, 8, 1),
    UI_DESC(3, UI_DESC_PLAYING, 7, 62, 8, 0),
    UI_DESC(0, UI_DESC_HIDDEN, 7, 1, 8, 0), // REC_SAVE_FILE_COPY_MARK
    UI_DESC(0, UI_DESC_HIDDEN, 7, 2, 8, 0),
    UI_DESC(0, UI_DESC_HIDDEN, 7, 3, 8, 0),
#if VERSION < VERSION_JP // the demos have three more rows, one per slot
    UI_DESC(21, UI_DESC_STOPPED, 7, 1, 8, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 2, 8, 0),
    UI_DESC(21, UI_DESC_STOPPED, 7, 3, 8, 0),
#endif
    { UI_DESC_END },
};

static UIRecordDescriptor saveSelectMenuRecords5[9] = {
    UI_DESC(US_JP_DEMO(209, 207, 206), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0),
    UI_DESC(US_JP_DEMO(216, 214, 213), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0), // REC_SAVE_MENU_PANEL
    UI_DESC(US_JP_DEMO(192, 192, 191), UI_DESC_PLAYING, 2, 1, 1, 0),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 5), // REC_SAVE_MENU_OPTION
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 4),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 3),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 2),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 1),
    { UI_DESC_END },
};

static UIRecordDescriptor saveSelectMenuRecords4[8] = {
    UI_DESC(US_JP_DEMO(209, 207, 206), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0),
    UI_DESC(US_JP_DEMO(215, 213, 212), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0), // REC_SAVE_MENU_PANEL
    UI_DESC(US_JP_DEMO(192, 192, 191), UI_DESC_PLAYING, 2, 1, 1, 0),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 4), // REC_SAVE_MENU_OPTION
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 3),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 2),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 1),
    { UI_DESC_END },
};

static UIRecordDescriptor saveSelectMenuRecords2[6] = {
    UI_DESC(US_JP_DEMO(209, 207, 206), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0),
    UI_DESC(US_JP_DEMO(214, 212, 211), UI_DESC_PLAYING, 2, UI_NO_PARENT, 1, 0), // REC_SAVE_MENU_PANEL
    UI_DESC(US_JP_DEMO(191, 191, 190), UI_DESC_PLAYING, 2, 1, 1, 0),
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 2), // REC_SAVE_MENU_OPTION
    UI_DESC(US_JP_DEMO(206, 205, 204), UI_DESC_PLAYING, 2, 1, 1, 1),
    { UI_DESC_END },
};

char fileOptionNames_saveSelectUI[NUM_FILE_OPTIONS][0x20] = {
    "FIRST", "CONTINUE", "STRONG FIRST", "COPY", "DELETE", "CANCEL"
};

MatchFileDescriptor ChallengeMapSceneFiles[2] = {
    { ASSET_TEX_CHALLENGE_MODE_MAP_AND_SPEECH_BUBBLES },
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
};

E(u8, CHAR_ID) saveSelectCaptainCharIDs[CHALLENGE_CAPTAIN_COUNT] = {
    CHAR_ID_MARIO, CHAR_ID_PEACH, CHAR_ID_WARIO, CHAR_ID_DK, CHAR_ID_YOSHI, CHAR_ID_BOWSER
};

typedef struct ModelSlot {
    /* 0x0 */ void *layout;
    /* 0x4 */ void *geo;
    /* 0x8 */ void *tex;
} ModelSlot;

static inline BOOL isEqual(s32 a, s32 b) {
    return a == b ? TRUE : FALSE;
}

#define digitRecord(node, slot, digit) \
    ((UIRecord *)graphicsRelatedArray[((MenuScene *)(node))->firstHandle + REC_SAVE_FILE_COIN_DIGITS + (slot) * 3 + (digit)].object)
#define playerRecord(node, slot, player) \
    ((UIRecord *)graphicsRelatedArray[((MenuScene *)(node))->firstHandle + REC_SAVE_FILE_PLAYER + (slot) * 8 + (player)].object)

static inline BOOL isAnimDone(DrawingSceneStruct *node, s32 index, s32 value) {
    return stopUIRecordAtFrame((MenuScene *)node, index, value) ? TRUE : FALSE;
}

void fn_2_8ACDC(void) {
    return;
}

void fn_2_8ACB0(s32 slot, s32 flag) {
    MenuActorEntry *rec;

    // BUG: the test is inverted. It returns when the table exists and indexes from NULL when not.
    if ((*(MenuActorEntry**)&hugeAnimStructPtr->actorEntries) != NULL) {
        return;
    }
#ifdef __MWERKS__ // the write goes to low memory, which only the console allows
    rec = &(*(MenuActorEntry**)&hugeAnimStructPtr->actorEntries)[slot];
    if (rec == NULL) {
        return;
    }
    rec->unk26 = flag;
#endif
}

void mapObject_setVisible(s32 slot, s32 flag) {
    if ((*(MenuActorEntry**)&hugeAnimStructPtr->actorEntries) == NULL) {
        return;
    }
    mapObjectAnimsPtr->visible[slot] = flag;
}

static inline void setupScene(DrawingSceneStruct *node) {
    addGraphicsElementToScene(node, saveSelectFileRecords);
    saveSelect_setFileRecords(node);
}

void saveSelect_initFileScene(void) {
    setupScene(currentDrawingItem);
    if (Static_Stats_Tables.saveSelectMode == SAVE_SELECT_MODE_SAVE) {
        menuCursors.challengeSaveFile = superstarUnlocked[UNLOCK_CHALLENGE_FILE];
    }
    currentDrawingItem->func = saveSelect_updateFileScene;
}

void saveSelect_updateFileScene(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    s32 done;
    s32 total;
    s32 i;

    switch (saveSelectWork.anim) {
    case SAVE_SELECT_ANIM_OPEN:
        saveSelect_animateOpen(node);
        break;
    case SAVE_SELECT_ANIM_CLOSE:
        saveSelect_animateClose(node);
        break;
    case SAVE_SELECT_ANIM_SAVED:
        saveSelect_animateSaved(node);
        break;
    case SAVE_SELECT_ANIM_CURSOR:
        saveSelect_animateCursor(node);
        break;
    case SAVE_SELECT_ANIM_COPY_START:
        saveSelect_animateCopyStart(node);
        break;
    case SAVE_SELECT_ANIM_COPY_CANCEL:
        saveSelect_animateCopyCancel(node);
        break;
    case SAVE_SELECT_ANIM_COPIED:
        saveSelect_animateCopied(node);
        break;
    case SAVE_SELECT_ANIM_DELETED:
        if (isEqual(saveSelectWork.animStarted, 0)) {
            saveSelect_setFileRecords(node);
#if VERSION < VERSION_JP // the demos hide a deleted file's cleared difficulty here
            if (saveSelectWork.selectedOption == FILE_OPTION_DELETE) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, menuCursors.challengeSaveFile)->flags &= ~UI_FLAG_VISIBLE;
            }
#endif
            saveSelectWork.animStarted = TRUE;
            saveSelectWork.animRunning = TRUE;
        }
        if (isEqual(saveSelectWork.animRunning, 1)) {
            done = 0;
            total = 0;
            for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
                if (SAVE_SELECT_SLOT_USED[i] != 0) {
                    if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                        total++;
                        done += isAnimDone(node, i + REC_SAVE_FILE_SHOP_ITEM, DEMO_VALUE(21, 10));
                    } else if (SAVE_SELECT_SLOTS[i].fileCleared == 0) {
                        total++;
                        done += isAnimDone(node, i + 53, 14);
                    }
                }
            }
            if (done == total) {
                saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
                saveSelectWork.animStarted = FALSE;
                saveSelectWork.animRunning = FALSE;
            }
        }
        break;
    }
    for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
        if (menuCursors.challengeSaveFile == i) {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CURSOR, i)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CURSOR, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    }
    if (saveSelectWork.closeScene != 0) {
        saveSelectWork.closeScene = FALSE;
        saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
        saveSelectWork.animStarted = FALSE;
        saveSelectWork.animRunning = FALSE;
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
        menuNumber.challengeDifficulty = 0;
    }
}

void saveSelect_setFileRecords(DrawingSceneStruct *node) {
    s32 unused[3];
    s32 i;
    s32 k;
    s32 n;
    s32 captainPortrait;

    memset(unused, 0, 3);
    for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
        if (SAVE_SELECT_SLOT_USED[i] != 0) {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->elementIndex = 17;
            overrideUIPartTexture(node, i + REC_SAVE_FILE_NUMBER, 1, 5, i);
            if (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress == 0) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, i)->flags |= UI_FLAG_VISIBLE;
#if VERSION >= VERSION_JP // the demos keep no copy of the cleared difficulty
                overrideUIPartTexture(node, i + REC_SAVE_FILE_CLEARED_DIFFICULTY, 1, 4, SAVE_SELECT_SLOTS[i].clearedDifficulty);
#else
                overrideUIPartTexture(node, i + REC_SAVE_FILE_CLEARED_DIFFICULTY, 1, 4, SAVE_SELECT_SLOTS[i].difficulty - 1);
#endif
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, i)->frame = 0;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, i)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos keep no copy of the cleared difficulty
                overrideUIPartTexture(node, i + REC_SAVE_FILE_SLOT, 1, 6, SAVE_SELECT_SLOTS[i].clearedDifficulty);
#else
                overrideUIPartTexture(node, i + REC_SAVE_FILE_SLOT, 1, 6, SAVE_SELECT_SLOTS[i].difficulty - 1);
#endif
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, 23, i)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, 53, i)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, i)->flags &= ~UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, 23, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_NUMBER, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, 53, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS, i * 3)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS + 1, i * 3)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS + 2, i * 3)->flags |= UI_FLAG_VISIBLE;
                for (k = 0; k < CHALLENGE_CAPTAIN_COUNT; k++) {
                    if (SAVE_SELECT_SLOTS[i].captainCharID == saveSelectCaptainCharIDs[k]) {
                        captainPortrait = k;
                    }
                }
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = 0;
                overrideUIPartTexture(node, i + REC_SAVE_FILE_CAPTAIN, 1, 84, captainPortrait);
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->rgba =
                    (UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->rgba & ~0xFF) | 0xFF;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_FORWARD;
                if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->frame = 0;
                    overrideUIPartTexture(node, i + REC_SAVE_FILE_SHOP_ITEM, DEMO_VALUE(1, 4), 100, SAVE_SELECT_SLOTS[i].currentShopItem);
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->flags &= ~UI_FLAG_VISIBLE;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_STOP;
                } else {
                    UI_RECORD_AT((MenuScene*)node, 53, i)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags &= ~UI_FLAG_VISIBLE;
                }
                overrideUIPartTexture(node, i + REC_SAVE_FILE_SLOT, 1, 6, SAVE_SELECT_SLOTS[i].difficulty);
                for (k = 0, n = 0; k < PLAYERS_PER_TEAM; k++) {
                    if (SAVE_SELECT_SLOTS[i].savedLineup[k].charID != SAVE_SELECT_SLOTS[i].captainCharID) {
                        playerRecord(node, i, n)->frame = UI_FRAME(SAVE_SELECT_SLOTS[i].savedLineup[k].charID);
                        n++;
                    }
                }
            }
        } else {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->elementIndex = 1;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->frame = 0;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
            overrideUIPartTexture(node, i + REC_SAVE_FILE_SLOT, 1, 6, 4);
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, 23, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_NUMBER, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, 53, i)->flags &= ~UI_FLAG_VISIBLE;
#if VERSION >= VERSION_JP // the demos leave the cleared difficulty as it is
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, i)->flags &= ~UI_FLAG_VISIBLE;
#endif
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS, i * 3)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS + 1, i * 3)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS + 2, i * 3)->flags &= ~UI_FLAG_VISIBLE;
        }
        if (menuCursors.challengeSaveFile == i) {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CURSOR, i)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CURSOR, i)->flags &= ~UI_FLAG_VISIBLE;
        }
    }
}

void saveSelect_initFileMenuScene(void) {
    DrawingSceneStruct *cur = currentDrawingItem;
    UIRecordDescriptor *desc;

    switch (saveSelectWork.menuKind) {
    case FILE_MENU_EMPTY_FILE:
        desc = saveSelectMenuRecords2;
        break;
    case FILE_MENU_IN_PROGRESS:
    case FILE_MENU_CLEARED:
        desc = saveSelectMenuRecords4;
        break;
    case FILE_MENU_CLEARED_IN_PROGRESS:
        desc = saveSelectMenuRecords5;
        break;
    }
    addGraphicsElementToScene(cur, desc);
    saveSelectWork.closeFileMenu = FALSE;
    currentDrawingItem->func = saveSelect_updateFileMenuScene;
}

void saveSelect_updateFileMenuScene(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    s32 n;
    s32 i;
    s32 k;
    s32 count = 0;
    s32 total = 0;
    s32 ret1;
    s32 ret2;

    switch (saveSelectWork.menuKind) {
    case FILE_MENU_EMPTY_FILE:
        n = 2;
        break;
    case FILE_MENU_IN_PROGRESS:
    case FILE_MENU_CLEARED:
        n = 4;
        break;
    case FILE_MENU_CLEARED_IN_PROGRESS:
        n = 5;
        break;
    }

    switch (saveSelectWork.menuAnim) {
    case FILE_MENU_ANIM_OPEN:

        if (saveSelectWork.menuAnimStarted == 0) {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_PANEL, 0)->playMode = UI_PLAY_FORWARD;
            switch (saveSelectWork.menuKind) {
            case FILE_MENU_EMPTY_FILE:
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x13);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 1, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x18);
                break;
            case FILE_MENU_IN_PROGRESS:
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x14);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 1, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x16);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 2, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x17);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 3, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x18);
                break;
            case FILE_MENU_CLEARED:
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x15);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 1, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x16);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 2, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x17);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 3, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x18);
                break;
            case FILE_MENU_CLEARED_IN_PROGRESS:
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x14);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 1, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x15);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 2, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x16);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 3, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x17);
                overrideUIPartTexture(node, REC_SAVE_MENU_OPTION + 4, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), 0x18);
                break;
            }
            for (k = 0; k < n; k++) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, k)->playMode = UI_PLAY_FORWARD;
            }
            saveSelectWork.menuAnimStarted = TRUE;
            saveSelectWork.menuAnimRunning = TRUE;
        }
        if (saveSelectWork.menuAnimRunning != 0) {
            count = 0;
            total = 0;
            for (k = 0; k < n; k++) {
                if (k == 0) {
                    total++;
                    count += (stopUIRecordAtFrame((MenuScene *)node, k + REC_SAVE_MENU_OPTION, 8) != 0);
                } else {
                    total++;
                    count += (stopUIRecordAtFrame((MenuScene *)node, k + REC_SAVE_MENU_OPTION, 3) != 0);
                }
            }
            if (count == total) {
                saveSelectWork.menuAnimStarted = FALSE;
                saveSelectWork.menuAnimRunning = FALSE;
                saveSelectWork.menuAnim = FILE_MENU_ANIM_NONE;
            }
        }
        break;
    case FILE_MENU_ANIM_CLOSE:

        if (saveSelectWork.menuAnimStarted == 0) {
            UI_RECORD_AT((MenuScene*)node, 0, 0)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_PANEL, 0)->playMode = UI_PLAY_BACKWARD;
            for (k = 0; k < n; k++) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, k)->frame = UI_FRAME(3);
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, k)->playMode = UI_PLAY_BACKWARD;
            }
            saveSelectWork.menuAnimStarted = TRUE;
            saveSelectWork.menuAnimRunning = TRUE;
        }
        if (saveSelectWork.menuAnimRunning != 0) {
            if (isEqual(stopUIRecordAtFrame((MenuScene *)node, REC_SAVE_MENU_PANEL, 0) != 0, TRUE)) {
                saveSelectWork.menuAnimStarted = FALSE;
                saveSelectWork.menuAnimRunning = FALSE;
                saveSelectWork.menuAnim = FILE_MENU_ANIM_NONE;
            }
        }
        break;
    case FILE_MENU_ANIM_CURSOR:

        if (saveSelectWork.menuAnimStarted == 0) {
            ret1 = saveSelect_getOptionRow(FALSE);
            ret2 = saveSelect_getOptionRow(TRUE);
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, ret1)->frame = UI_FRAME(8);
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, ret1)->playMode = UI_PLAY_STOP;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, ret2)->frame = UI_FRAME(3);
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_MENU_OPTION, ret2)->playMode = UI_PLAY_STOP;
            saveSelectWork.menuAnimStarted = TRUE;
            saveSelectWork.menuAnimRunning = TRUE;
        }
        if (saveSelectWork.menuAnimRunning != 0) {
            saveSelect_getOptionRow(FALSE);
            saveSelect_getOptionRow(TRUE);
            saveSelectWork.menuAnimStarted = FALSE;
            saveSelectWork.menuAnimRunning = FALSE;
            saveSelectWork.menuAnim = FILE_MENU_ANIM_NONE;
        }
        break;
    }

    if (saveSelectWork.closeFileMenu != 0 && saveSelectWork.menuAnimRunning == 0) {
        saveSelectWork.closeFileMenu = FALSE;
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    }
}

s32 saveSelect_getOptionRow(u8 useSaved) {
    s32 result;
    s32 v = menuCursors.challengeFileAction;
    s32 saved = saveSelectWork.previousOption;

    result = 0;
    v = useSaved ? saved : v;
    switch (saveSelectWork.menuKind) {
    case FILE_MENU_EMPTY_FILE:
        switch (v) {
        case FILE_OPTION_FIRST:
            result = 0;
            break;
        case FILE_OPTION_CANCEL:
            result = 1;
            break;
        }
        break;
    case FILE_MENU_IN_PROGRESS:
        switch (v) {
        case FILE_OPTION_CONTINUE:
            result = 0;
            break;
        case FILE_OPTION_COPY:
            result = 1;
            break;
        case FILE_OPTION_DELETE:
            result = 2;
            break;
        case FILE_OPTION_CANCEL:
            result = 3;
            break;
        }
        break;
    case FILE_MENU_CLEARED:
        switch (v) {
        case FILE_OPTION_STRONG_FIRST:
            result = 0;
            break;
        case FILE_OPTION_COPY:
            result = 1;
            break;
        case FILE_OPTION_DELETE:
            result = 2;
            break;
        case FILE_OPTION_CANCEL:
            result = 3;
            break;
        }
        break;
    case FILE_MENU_CLEARED_IN_PROGRESS:
        switch (v) {
        case FILE_OPTION_CONTINUE:
            result = 0;
            break;
        case FILE_OPTION_STRONG_FIRST:
            result = 1;
            break;
        case FILE_OPTION_COPY:
            result = 2;
            break;
        case FILE_OPTION_DELETE:
            result = 3;
            break;
        case FILE_OPTION_CANCEL:
            result = 4;
            break;
        }
        break;
    }
    return result;
}

void saveSelect_animateOpen(DrawingSceneStruct *node) {
    s8 digits[3];
    s32 i;
    s32 j;
    s32 done;
    s32 total;
    s32 value;

    if (isEqual(saveSelectWork.animStarted, 0)) {
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                value = SAVE_SELECT_SLOTS[i].coins;
                digits[0] = value / 100;
                digits[1] = (value - digits[0] * 100) / 10;
                digits[2] = value - (u8)digits[0] * 100 - (u8)digits[1] * 10;
                for (j = 0; j < 3; j++) {
                    digitRecord(node, i, j)->flags |= UI_FLAG_VISIBLE;
                    digitRecord(node, i, j)->frame = 0;
                    overrideUIPartTexture(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 1, 13, digits[j]);
                    digitRecord(node, i, j)->playMode = UI_PLAY_FORWARD;
                }
                if (menuCursors.challengeSaveFile == i) {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 19;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 18;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                    if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                        (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = UI_FRAME(26);
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_STOP;
#if VERSION >= VERSION_JP // the demos leave the item alone
                        if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags |= UI_FLAG_VISIBLE;
                            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->frame = 0;
                            overrideUIPartTexture(node, i + REC_SAVE_FILE_SHOP_ITEM, 4, 100, SAVE_SELECT_SLOTS[i].currentShopItem);
                            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->playMode = UI_PLAY_FORWARD;
                        } else {
                            UI_RECORD_AT((MenuScene*)node, 53, i)->flags &= ~UI_FLAG_VISIBLE;
                            UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_STOP;
                            UI_RECORD_AT((MenuScene*)node, 53, i)->flags |= UI_FLAG_VISIBLE;
                            UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_FORWARD;
                            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags &= ~UI_FLAG_VISIBLE;
                        }
#endif
                    }
                }
#if VERSION >= VERSION_JP // the demos don't mark an empty file under the cursor
            } else if (menuCursors.challengeSaveFile == i) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 19;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
#endif
            }
        }
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }
    if (isEqual(saveSelectWork.animRunning, 1)) {
        done = 0;
        total = 0;
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                for (j = 0; j < 3; j++) {
                    total++;
                    done += isAnimDone(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 21);
                }
                if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                    (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                    if (menuCursors.challengeSaveFile == i) {
                        total++;
                        done += isAnimDone(node, i + REC_SAVE_FILE_CAPTAIN, 21);
                    }
                    if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                        total++;
                        done += isAnimDone(node, i + REC_SAVE_FILE_SHOP_ITEM, DEMO_VALUE(21, 10));
                    } else {
                        total++;
                        done += isAnimDone(node, i + 53, 14);
                    }
                }
            }
        }
        if (done == total) {
            saveSelectWork.animStarted = FALSE;
            saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
            saveSelectWork.animRunning = FALSE;
        }
    }
}

#if VERSION < VERSION_JP // the demos close at once, after setting every used file's records again
void saveSelect_animateClose(DrawingSceneStruct *node) {
    s32 digits[3];
    s32 i;
    s32 j;
    u8 captainPortrait;

    if (isEqual(saveSelectWork.animStarted, 0)) {
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->elementIndex = 17;
                overrideUIPartTexture(node, i + REC_SAVE_FILE_NUMBER, 1, 5, i);
                for (j = 0; j < CHALLENGE_CAPTAIN_COUNT; j++) {
                    if (SAVE_SELECT_SLOTS[i].captainCharID == saveSelectCaptainCharIDs[j]) {
                        captainPortrait = j;
                    }
                }
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = 0;
                overrideUIPartTexture(node, i + REC_SAVE_FILE_CAPTAIN, 1, 84, captainPortrait);
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->rgba =
                    (UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->rgba & ~0xFF) | 0xFF;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_FORWARD;
                digits[0] = SAVE_SELECT_SLOTS[i].coins / 100;
                digits[1] = (SAVE_SELECT_SLOTS[i].coins - digits[0] * 100) / 10;
                digits[2] = (SAVE_SELECT_SLOTS[i].coins - digits[0] * 100) - digits[1] * 10;
                for (j = 0; j < 3; j++) {
                    digitRecord(node, i, j)->frame = 0;
                    overrideUIPartTexture(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 1, 13, digits[j]);
                    digitRecord(node, i, j)->rgba = (digitRecord(node, i, j)->rgba & ~0xFF) | 0xFF;
                    digitRecord(node, i, j)->playMode = UI_PLAY_FORWARD;
                }
            }
        }
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }

    if (isEqual(saveSelectWork.animRunning, 1)) {
        Static_Stats_Tables.removeMenuBackground = 1;
        saveSelectWork.closeScene = TRUE;
        saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
        saveSelectWork.animStarted = FALSE;
        saveSelectWork.animRunning = FALSE;
    }
}
#else
void saveSelect_animateClose(DrawingSceneStruct *node) {
    s32 i;
    BOOL done;

    if (isEqual(saveSelectWork.animStarted, 0)) {
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_ROOT, 0)->frame = UI_FRAME(25);
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_ROOT, 0)->playMode = UI_PLAY_BACKWARD;
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_BACKWARD;
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS, 3 * i)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS + 1, 3 * i)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COIN_DIGITS + 2, 3 * i)->playMode = UI_PLAY_BACKWARD;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_NUMBER, i)->playMode = UI_PLAY_BACKWARD;
                if (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress == 0) {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CLEARED_DIFFICULTY, i)->playMode = UI_PLAY_BACKWARD;
                } else {
                    UI_RECORD_AT((MenuScene*)node, 0x17, i)->playMode = UI_PLAY_BACKWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = UI_FRAME(22);
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_BACKWARD;
                    if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->playMode = UI_PLAY_BACKWARD;
                    }
                }
            }
        }
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }

    if (isEqual(saveSelectWork.animRunning, 1)) {
        done = stopUIRecordAtFrame((MenuScene *)node, REC_SAVE_FILE_ROOT, 0) != 0;
        if (UI_FRAME_NUMBER(UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_ROOT, 0)->frame) == 3) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        if (done == TRUE) {
            Static_Stats_Tables.removeMenuBackground = 1;
            saveSelectWork.closeScene = TRUE;
            saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
            saveSelectWork.animStarted = FALSE;
            saveSelectWork.animRunning = FALSE;
        }
    }
}
#endif

void saveSelect_animateSaved(DrawingSceneStruct *node) {
    s32 digits[3];
    s32 i;
    s32 j;
    s32 done;
    s32 total;
    s32 value;

    if (isEqual(saveSelectWork.animStarted, 0)) {
        saveSelect_setFileRecords(node);
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (menuCursors.challengeSaveFile == i) {
                    value = SAVE_SELECT_SLOTS[i].coins;
                    digits[0] = value / 100;
                    digits[1] = (value - digits[0] * 100) / 10;
                    digits[2] = (value - digits[0] * 100) - digits[1] * 10;
                    for (j = 0; j < 3; j++) {
                        digitRecord(node, i, j)->flags |= UI_FLAG_VISIBLE;
                        digitRecord(node, i, j)->frame = 0;
                        overrideUIPartTexture(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 1, 13, digits[j]);
                        digitRecord(node, i, j)->playMode = UI_PLAY_FORWARD;
                    }
#if VERSION < VERSION_JP // the demos also show the captain again
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_FORWARD;
#endif
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 19;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 18;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = UI_FRAME(26);
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_STOP;
                }
#if VERSION >= VERSION_JP // the demos leave the item alone
                if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->frame = 0;
                    overrideUIPartTexture(node, i + REC_SAVE_FILE_SHOP_ITEM, 4, 100, SAVE_SELECT_SLOTS[i].currentShopItem);
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD_AT((MenuScene*)node, 53, i)->flags &= ~UI_FLAG_VISIBLE;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_STOP;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SHOP_ITEM, i)->flags &= ~UI_FLAG_VISIBLE;
                }
#endif
            }
        }
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->frame = 0;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->playMode = UI_PLAY_FORWARD;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, menuCursors.challengeSaveFile)->flags |= UI_FLAG_VISIBLE;
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }
    if (isEqual(saveSelectWork.animRunning, 1)) {
        done = 0;
        total = 0;
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (menuCursors.challengeSaveFile == i) {
#if VERSION < VERSION_JP // the demos also wait for the captain
                    total++;
                    done += isAnimDone(node, i + REC_SAVE_FILE_CAPTAIN, 21);
#endif
                    for (j = 0; j < 3; j++) {
                        total++;
                        done += isAnimDone(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 21);
                    }
                }
                if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                    total++;
                    done += isAnimDone(node, i + REC_SAVE_FILE_SHOP_ITEM, DEMO_VALUE(21, 10));
                } else {
                    total++;
                    done += isAnimDone(node, i + 53, 14);
                }
            }
        }
        if (done == total) {
            saveSelectWork.animStarted = FALSE;
            saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
            saveSelectWork.animRunning = FALSE;
        }
    }
}

void saveSelect_animateCursor(DrawingSceneStruct *node) {
    s32 i;
    s32 count;
    s32 total;

    if (isEqual(saveSelectWork.animStarted, 0) && saveSelectWork.shownFile != menuCursors.challengeSaveFile) {
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (menuCursors.challengeSaveFile == i) {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 0x13;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                    if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                        (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = UI_FRAME(26);
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_BACKWARD;
                    }
                } else if (saveSelectWork.shownFile == i && i != saveSelectWork.copySource) {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 0x12;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                    if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                        (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = UI_FRAME(22);
                        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_FORWARD;
                    }
                }
            } else if (menuCursors.challengeSaveFile == i) {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 0x13;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
            } else {
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 0x12;
                UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
            }
        }
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }

    if (isEqual(saveSelectWork.animRunning, 1) && saveSelectWork.shownFile != menuCursors.challengeSaveFile) {
        count = 0;
        total = 0;
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (menuCursors.challengeSaveFile == i) {
                    if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                        (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                        total++;
                        count += stopUIRecordAtFrame((MenuScene *)node, i + REC_SAVE_FILE_CAPTAIN, 0x16) != 0;
                    }
                } else if (saveSelectWork.shownFile == i && i != saveSelectWork.copySource) {
                    if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                        (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                        total++;
                        count += stopUIRecordAtFrame((MenuScene *)node, i + REC_SAVE_FILE_CAPTAIN, 0x1A) != 0;
                    }
                }
            }
        }
        if (count == total) {
            saveSelectWork.shownFile = menuCursors.challengeSaveFile;
            saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
            saveSelectWork.animStarted = FALSE;
            saveSelectWork.animRunning = FALSE;
        }
    }
}

void saveSelect_animateCopyStart(DrawingSceneStruct *node) {
    if (isEqual(saveSelectWork.animStarted, 0)) {
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.copySource)->elementIndex = 0x14;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.copySource)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.copySource)->frame = 0;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.copySource)->playMode = UI_PLAY_FORWARD;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->elementIndex = 0x13;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->playMode = UI_PLAY_FORWARD;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COPY_MARK, saveSelectWork.copySource)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COPY_MARK, saveSelectWork.copySource)->playMode = UI_PLAY_FORWARD;
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }
    if (isEqual(saveSelectWork.animRunning, 1)) {
        saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
        saveSelectWork.animStarted = FALSE;
        saveSelectWork.animRunning = FALSE;
    }
}

void saveSelect_animateCopyCancel(DrawingSceneStruct *node) {
    s32 i;
    s32 count;
    s32 total;

    if (isEqual(saveSelectWork.animStarted, 0)) {
        saveSelect_setFileRecords(node);
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.endedCopySource)->elementIndex = 0x12;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.endedCopySource)->frame = 0;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.endedCopySource)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos leave the cursor on the other file
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->elementIndex = 0x12;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->playMode = UI_PLAY_FORWARD;
#endif
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, saveSelectWork.endedCopySource)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COPY_MARK, saveSelectWork.endedCopySource)->flags &= ~UI_FLAG_VISIBLE;
#if VERSION >= VERSION_JP // the demos leave the cursor on the other file
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.shownFile = saveSelectWork.endedCopySource;
        menuCursors.challengeSaveFile = saveSelectWork.endedCopySource;
        saveSelectWork.endedCopySource = -1;
#else
        saveSelectWork.endedCopySource = -1;
        saveSelectWork.animStarted = TRUE;
#endif
        saveSelectWork.animRunning = TRUE;
    }

    if (isEqual(saveSelectWork.animRunning, 1)) {
        count = 0;
        total = 0;
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                    total++;
                    count += stopUIRecordAtFrame((MenuScene *)node, i + REC_SAVE_FILE_SHOP_ITEM, DEMO_VALUE(21, 10)) != 0;
                } else if (SAVE_SELECT_SLOTS[i].fileCleared == 0) {
                    total++;
                    count += stopUIRecordAtFrame((MenuScene *)node, i + 0x35, 0xE) != 0;
                }
            }
        }
        if (count == total) {
#if VERSION >= VERSION_JP // the demos leave the frame as it is
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->elementIndex = 0x13;
            UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, menuCursors.challengeSaveFile)->playMode = UI_PLAY_FORWARD;
#endif
            saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
            saveSelectWork.animStarted = FALSE;
            saveSelectWork.animRunning = FALSE;
        }
    }
}

void saveSelect_animateCopied(DrawingSceneStruct *node) {
    u8 digits[3];
    s32 done;
    s32 total;
    s32 i;
    s32 j;
    s32 value;

    if (isEqual(saveSelectWork.animStarted, 0)) {
        saveSelect_setFileRecords(node);
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (menuCursors.challengeSaveFile == i) {
#if VERSION >= VERSION_JP // the demos do not show the number again
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_NUMBER, i)->flags |= UI_FLAG_VISIBLE;
#endif
                    overrideUIPartTexture(node, i + REC_SAVE_FILE_NUMBER, 1, 5, i);
                    value = SAVE_SELECT_SLOTS[i].coins;
                    digits[0] = value / 100;
                    digits[1] = (value - digits[0] * 100) / 10;
                    digits[2] = (value - digits[0] * 100) - digits[1] * 10;
                    for (j = 0; j < 3; j++) {
                        digitRecord(node, i, j)->flags |= UI_FLAG_VISIBLE;
                        digitRecord(node, i, j)->frame = 0;
                        overrideUIPartTexture(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 1, 13, digits[j]);
                        digitRecord(node, i, j)->playMode = UI_PLAY_FORWARD;
                    }
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 19;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->elementIndex = 18;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, i)->playMode = UI_PLAY_FORWARD;
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->frame = UI_FRAME(26);
                    UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_CAPTAIN, i)->playMode = UI_PLAY_STOP;
                }
#if VERSION >= VERSION_JP // the demos show no mark for a file without an item
                if ((SAVE_SELECT_SLOTS[i].currentShopItem == CHALLENGE_SHOP_ITEM_NONE && SAVE_SELECT_SLOTS[i].fileCleared == 0) ||
                    (SAVE_SELECT_SLOTS[i].currentShopItem == CHALLENGE_SHOP_ITEM_NONE && SAVE_SELECT_SLOTS[i].fileCleared != 0 &&
                     SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                    UI_RECORD_AT((MenuScene*)node, 53, i)->frame = 0;
                    UI_RECORD_AT((MenuScene*)node, 53, i)->playMode = UI_PLAY_FORWARD;
                }
#endif
            }
        }
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.endedCopySource)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.endedCopySource)->frame = 0;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_BORDER, saveSelectWork.endedCopySource)->playMode = UI_PLAY_FORWARD;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_SLOT, saveSelectWork.endedCopySource)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT((MenuScene*)node, REC_SAVE_FILE_COPY_MARK, saveSelectWork.endedCopySource)->flags &= ~UI_FLAG_VISIBLE;
        saveSelectWork.endedCopySource = -1;
        saveSelectWork.animStarted = TRUE;
        saveSelectWork.animRunning = TRUE;
    }
    if (isEqual(saveSelectWork.animRunning, 1)) {
        done = 0;
        total = 0;
        for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
            if (SAVE_SELECT_SLOT_USED[i] != 0) {
                if (menuCursors.challengeSaveFile == i) {
                    if (SAVE_SELECT_SLOTS[i].fileCleared == 0 ||
                        (SAVE_SELECT_SLOTS[i].fileCleared != 0 && SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                        total++;
                        done += isAnimDone(node, i + REC_SAVE_FILE_CAPTAIN, 21);
                    }
                    for (j = 0; j < 3; j++) {
                        total++;
                        done += isAnimDone(node, REC_SAVE_FILE_COIN_DIGITS + i * 3 + j, 21);
                    }
                }
                if (SAVE_SELECT_SLOTS[i].currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
                    total++;
                    done += isAnimDone(node, i + REC_SAVE_FILE_SHOP_ITEM, DEMO_VALUE(21, 10));
                }
                if ((SAVE_SELECT_SLOTS[i].currentShopItem == CHALLENGE_SHOP_ITEM_NONE && SAVE_SELECT_SLOTS[i].fileCleared == 0) ||
                    (SAVE_SELECT_SLOTS[i].currentShopItem == CHALLENGE_SHOP_ITEM_NONE && SAVE_SELECT_SLOTS[i].fileCleared != 0 &&
                     SAVE_SELECT_SLOTS[i].inProgress != 0)) {
                    total++;
                    done += isAnimDone(node, i + 53, 14);
                }
            }
        }
        if (done == total) {
            saveSelectWork.animStarted = FALSE;
            saveSelectWork.anim = SAVE_SELECT_ANIM_NONE;
            saveSelectWork.animRunning = FALSE;
        }
    }
}

void convertMenuModelArchive(void) {
    u32 *tbl;
    int i;
    void *layout;
    void *geo;
    void *tex;

    hugeAnimStructPtr->actorCount = 0;
    tbl = hugeAnimStructPtr->archive;
    for (i = 0; i < 15; i++) {
        hugeAnimStructPtr->sourceWords[i] = (u32)tbl + tbl[i];
    }
    i++;
    *(u32 *)(lbl_2_bss_34009C + 0x64) = (u32)tbl + tbl[i];
    i++;
    *(u32 *)(lbl_2_bss_34009C + 0x68) = (u32)tbl + tbl[i];

    for (i = 0; i < 5; i++) {
        layout = ((ModelSlot *)hugeAnimStructPtr->sources)[i].layout;
        geo = ((ModelSlot *)hugeAnimStructPtr->sources)[i].geo;
        tex = ((ModelSlot *)hugeAnimStructPtr->sources)[i].tex;
        LoadActorLayout(layout);
        convertGeometryAndSknHeader(geo, NULL);
        haveActLayoutPointToGeoHeader(layout, geo);
        convertTextureHeader(tex);
        UpdateTexturePalettePointers(geo, tex);
    }
    convertTextureHeader(*(void **)(lbl_2_bss_34009C + 0x64));
    convertTextureHeader(*(void **)(lbl_2_bss_34009C + 0x68));
}
