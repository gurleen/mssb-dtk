#include "main/team_management/create_team_management_pregame.h"
#include "main/team_management/team_management.h"
#include "main/system/scene_task_list.h"
#include "menus/system/yd_step.h"
#include "main/system/rel_loader.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_state.h"
#include "main/frontend/game_set_up_step.h"


static inline void createTeamManagementScreen(u32 priority, s8 team, u8 player) {
    insertSceneTask(updateTeamManagementProcess, priority);
    g_TeamManagement.teamManagementProcessID = 0;
    g_TeamManagement.teamThatPaused = team;
    g_TeamManagement.onMainPauseMenu = 0;
    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        g_TeamManagement.playerWhoPaused = 0;
    } else {
        g_TeamManagement.playerWhoPaused = player;
    }
}

// menuControlVariables->currentState in createTeamManagementScreen_preGame
enum {
    PREGAME_TM_STATE_CREATE_SCREEN = 0, // waits until neither port has cursor movement blocked, then builds the screen
    PREGAME_TM_STATE_DONE = 1,
};

void createTeamManagementScreen_preGame(void) {
    switch (menuControlVariables->currentState) {
    case PREGAME_TM_STATE_CREATE_SCREEN:
        if (gameSetUpStep.preventCursorMovement[0] == 0 && gameSetUpStep.preventCursorMovement[1] == 0) {
            createTeamManagementScreen(0x1000, -1, 0);
            menuControlVariables->currentState++;
        }
        break;
    case PREGAME_TM_STATE_DONE:
        break;
    }
}

/* What a debug-menu line's value points at, or for an action line (no value)
 * which button state runs its func. Any other kind is an s32. */
typedef enum _DEBUG_ITEM {
    DEBUG_ITEM_S8 = 2,
    DEBUG_ITEM_U8_A = 3, // the three u8 kinds step the same way
    DEBUG_ITEM_U8_B = 4,
    DEBUG_ITEM_U8_C = 5,
    DEBUG_ITEM_HELD = 6,
    DEBUG_ITEM_PRESSED = 7,
    DEBUG_ITEM_REPEAT = 8,
} DEBUG_ITEM;

struct DebugMenu;
typedef struct DebugMenuItem {
    /* 0x00 */ s32 kind; // DEBUG_ITEM
    /* 0x04 */ const char* name;
    /* 0x08 */ s32 minValue;
    /* 0x0C */ s32 maxValue;
    /* 0x10 */ s32 step[3]; // indexed by the step speed
    /* 0x1C */ void* value;
    /* 0x20 */ s32 buttons; // buttons that run func
    /* 0x24 */ s32 leafFlag;
    /* 0x28 */ s32 (*func)(struct DebugMenu* menu, u16 buttons);
} DebugMenuItem; // size 0x2C

typedef struct DebugMenu {
    /* 0x00 */ const char* title;
    /* 0x04 */ s32 count;
    /* 0x08 */ s32 visibleRows;
    /* 0x0C */ s32 top;
    /* 0x10 */ s32 index;
    /* 0x14 */ s32 wrap;
    /* 0x18 */ DebugMenuItem* items;
} DebugMenu;

static inline s32 menuRows(DebugMenu* menu) {
    return menu->count < menu->visibleRows ? menu->count : menu->visibleRows;
}

// Debug-menu input: the d-pad moves the cursor (up/down) or steps the selected
// value (left/right, faster as speedInput rises), then the selected line's
// func runs if its buttons are down. Returns func's result, else 0.
s32 debugMenuHandleInput(DebugMenu* menu, u16 hold, u16 trg, u16 rep, u8 speedInput) {
    s32 speed;
    s32 rows;
    DebugMenuItem* selected;

    if (speedInput >= 0x91) {
        speed = 2;
    } else if (speedInput >= 0x50) {
        speed = 1;
    } else {
        speed = 0;
    }
    rows = menuRows(menu);

    if (rep & PAD_BUTTON_UP) {
        menu->index--;
        if (menu->wrap) {
            if (menu->index < 0) {
                menu->index += menu->count;
                menu->top = menu->count - rows;
            }
            if (menu->index < menu->top) {
                menu->top = menu->index;
            }
        } else {
            if (menu->index < 0) {
                menu->index = 0;
            }
            if (menu->index < menu->top) {
                menu->top = menu->index;
            }
        }
    } else if (rep & PAD_BUTTON_DOWN) {
        menu->index++;
        if (menu->wrap) {
            if (menu->index >= menu->count) {
                menu->index -= menu->count;
                menu->top = 0;
            }
            while (menu->index - menu->top >= rows) {
                menu->top++;
            }
        } else {
            if (menu->index >= menu->count) {
                menu->index = menu->count - 1;
            }
            while (menu->index - menu->top >= rows) {
                menu->top++;
            }
        }
    } else if (rep & PAD_BUTTON_LEFT) {
        s32 value;
        DebugMenuItem* item = &menu->items[menu->index];

        value = -item->step[speed];
        if (item->value != NULL) {
            switch (item->kind) {
            case DEBUG_ITEM_S8:
                value += *(s8*)item->value;
                if (value < item->minValue) {
                    value = item->minValue;
                }
                *(s8*)item->value = value;
                break;
            case DEBUG_ITEM_U8_A:
            case DEBUG_ITEM_U8_B:
            case DEBUG_ITEM_U8_C:
                value += *(u8*)item->value;
                if (value < item->minValue) {
                    value = item->minValue;
                }
                *(u8*)item->value = value;
                break;
            case DEBUG_ITEM_HELD:
            case DEBUG_ITEM_PRESSED:
            case DEBUG_ITEM_REPEAT:
                break;
            default:
                value += *(s32*)item->value;
                if (value < item->minValue) {
                    value = item->minValue;
                }
                *(s32*)item->value = value;
                break;
            }
        }
    } else if (rep & PAD_BUTTON_RIGHT) {
        s32 value;
        DebugMenuItem* item = &menu->items[menu->index];

        value = item->step[speed];
        if (item->value != NULL) {
            switch (item->kind) {
            case DEBUG_ITEM_S8:
                value += *(s8*)item->value;
                if (value > item->maxValue) {
                    value = item->maxValue;
                }
                *(s8*)item->value = value;
                break;
            case DEBUG_ITEM_U8_A:
            case DEBUG_ITEM_U8_B:
            case DEBUG_ITEM_U8_C:
                value += *(u8*)item->value;
                if (value > item->maxValue) {
                    value = item->maxValue;
                }
                *(u8*)item->value = value;
                break;
            case DEBUG_ITEM_HELD:
            case DEBUG_ITEM_PRESSED:
            case DEBUG_ITEM_REPEAT:
                break;
            default:
                value += *(s32*)item->value;
                if (value > item->maxValue) {
                    value = item->maxValue;
                }
                *(s32*)item->value = value;
                break;
            }
        }
    }

    selected = &menu->items[menu->index];
    if (selected->func != NULL) {
        if (selected->value != NULL) {
            if (rep & selected->buttons) {
                return selected->func(menu, rep);
            }
        } else {
            switch (selected->kind) {
            case DEBUG_ITEM_HELD:
                if (hold & selected->buttons) {
                    return selected->func(menu, hold);
                }
                break;
            case DEBUG_ITEM_PRESSED:
                if (trg & selected->buttons) {
                    return selected->func(menu, trg);
                }
                break;
            case DEBUG_ITEM_REPEAT:
                if (rep & selected->buttons) {
                    return selected->func(menu, rep);
                }
                break;
            }
        }
    }
    return 0;
}

// Debug-menu draw pass; the per-row body is empty in this build.
void debugMenuDraw(DebugMenu* menu, s32 x, s32 y) {
    s32 rows = menuRows(menu);

    while (rows-- > 0) {
    }
}
