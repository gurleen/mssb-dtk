#include "menus/system/menu_boot.h"
#include "static/menu_control.h"
#include "main/model/model.h"
#include "main/frontend/cursor_lock.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/graphic.h"
#include "menus/system/menu_screen.h"
#include "game/match_setup/game_rel_entry.h"


void _prolog(void);
void _epilog(void);
void menuRel_addDrawCallback(void);
void menuRel_setDrawZCompare(DrawCallbackNode* node);

const f32 lbl_2_rodata_0[] = {1.75f, 0.0f, 2.125f, 0.0f};

// Included here because the table follows the constant above in .rodata.
#define REP_HEADER_DATA_FN getRepHeaderData_menus_menu_rel
#include "header_rep_data.h"

struct {
    s32 requested[23];
    s32 allocated[23];
    u8 _padB8[8];
} menuRelUIPassSizes = {
    {0xA40, 0, 0, 0, 0x900, 0x5E60, 0x4DE0, 0x2700, 0, 0, 0, 0, 0, 0x400, 0x8C0, 0x20, 0x6A0},
};

DrawCallbackNode menuRelDrawCallback = {0, menuRel_setDrawZCompare};

// .text:0x00000088 size:0x88
void _prolog(void) {
    menuControlVariables = &g_MenuControl;
    g_MenuControl.currentScreen = MENU_SCREEN_NONE;
    addDrawCallback(0, &menuRelDrawCallback);
    insertSceneTask(menuRel_init, 0x8000);
    resetCursorFramesTillMovable();
    clearStadiumDrawHooks();
    rebalanceUIPassSizes(menuRelUIPassSizes.requested, menuRelUIPassSizes.allocated);
    setSpriteLayerSizes(menuRelUIPassSizes.allocated);
}

// .text:0x00000068 size:0x20
void _epilog(void) {
    resetGameStadiumStateOnExit();
}

// .text:0x0000003C size:0x2C
void menuRel_addDrawCallback(void) {
    addDrawCallback(0, &menuRelDrawCallback);
}

// .text:0x00000000 size:0x3C
void menuRel_setDrawZCompare(DrawCallbackNode* node) {
    GXSetZCompLoc(GX_FALSE);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
}
