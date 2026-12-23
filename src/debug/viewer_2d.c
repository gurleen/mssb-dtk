#define REP_HEADER_DATA_FN getRepHeaderData_rep0250
#include "debug/viewer_2d.h"
#include "debug/viewer_state.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "main/ui/ui_draw.h"
#include "main/system/scene_task_list.h"
#include "main/system/memory_stack.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/text/text.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/model/model.h"

/* currentDrawingItem->state in viewer2D_texViewer */
enum TEX_VIEWER_STATE {
    TEX_VIEWER_INIT,
    TEX_VIEWER_LOAD,
    TEX_VIEWER_RUN,
};

/* gTexturePage, index of gViewer2DMenuText and DebugTexFiles */
enum TEXTURE_PAGE {
    TEXTURE_PAGE_FIRST, // has its own functions, viewer2D_*Page0
    TEXTURE_PAGE_10 = 10, // viewer2D_*Page10; the pages in between show one record
    TEXTURE_PAGE_GAME_TD, // shows nothing
    TEXTURE_PAGE_COUNT,
};

/* Viewer2DScene.cursor on the texture viewer. The ROW_SCALE row changes lbl_1_data_B80, which nothing reads. */
enum TEX_VIEWER_ROW {
    TEX_VIEWER_ROW_PAGE,
    TEX_VIEWER_ROW_SCALE,
    TEX_VIEWER_ROW_COUNT,
};

/* gMode, changed with A */
enum PAGE_MODE {
    PAGE_MODE_FIXED,
    PAGE_MODE_COUNTDOWN, // on page 10: step through its parts
    PAGE_MODE_ANIM,
    PAGE_MODE_COUNT,
};

/* gPhase */
enum PAGE_PHASE {
    PAGE_PHASE_WAIT, // a frame for the old page to remove itself
    PAGE_PHASE_START,
    PAGE_PHASE_RUN,
};

/* Viewer2DState.menuCursor */
enum VIEWER_2D_MENU {
    VIEWER_2D_MENU_TEXTURES,
    VIEWER_2D_MENU_MOVIES,
    VIEWER_2D_MENU_COUNT,
};

/* Viewer2DState.screen. Setup only moves on to the menu, which then runs. */
enum VIEWER_2D_SCREEN {
    VIEWER_2D_SCREEN_SETUP,
    VIEWER_2D_SCREEN_MENU,
};

/* Viewer2DState.phase on the movie viewer. */
enum MOVIE_VIEWER_PHASE {
    MOVIE_VIEWER_LOAD,
    MOVIE_VIEWER_RUN,
};

#define MOVIE_PAGE_COUNT 3

typedef struct Viewer2DScene {
    /*0x00*/ void (*func)(void);
    /*0x04*/ u8 pad04[0x08];
    /*0x0C*/ DrawingSceneStruct *parent;
    /*0x10*/ s16 state;
    /*0x12*/ u8 pad12[2];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 timer;
    /*0x1A*/ u8 cursor;
} Viewer2DScene;


typedef struct Viewer2DState {
    /*0x00*/ s32 screen;
    /*0x04*/ s32 menuCursor;
    /*0x08*/ s32 pageCursor;
    /*0x0C*/ u8 phase;
    /*0x0D*/ u8 pageDirty;
    /*0x0E*/ u8 pageShown;
    /*0x0F*/ u8 page;
    /*0x10*/ u8 prevPage;
    /*0x11*/ u8 pad11[0x13];
} Viewer2DState;

// Common .bss owned by this TU (0x47674-0x47698); the only reader.
Viewer2DState gViewer2D;

UIRecordDescriptor lbl_1_data_AB0[1] = {
    {UI_DESC_END},
};

/* The two entries of the menu, then the pages of the movie viewer. */
char gViewer2DLabels[VIEWER_2D_MENU_COUNT + MOVIE_PAGE_COUNT][0x20] = {
    " 2D   VIEWER",
    "MOVIE VIEWER",
    "TEST MOVIE 0",
    "TEST MOVIE 1",
    "TEST MOVIE 2",
};

u32 skyPanoramaFileDescriptorDebug[4] = {ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS};

u32 lbl_1_data_B80 = 0x10000;
/* The countdown starts here and restarts here when it runs out. */
#define COUNTDOWN_START 3000
s32 gCountdownValue = COUNTDOWN_START;

UIRecordDescriptor gTexturePageDesc[2] = {
    UI_DESC(0, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    {UI_DESC_END},
};

UIRecordDescriptor gCountdownDesc[5] = {
    UI_DESC(0, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    UI_DESC(0, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    UI_DESC(0, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    UI_DESC(2, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    {UI_DESC_END},
};

UIRecordDescriptor gPage0AnimDesc[3] = {
    UI_DESC(5, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    UI_DESC(4, UI_DESC_PLAYING, 5, UI_NO_PARENT, 0, 0),
    {UI_DESC_END},
};

UIRecordDescriptor gPage10Desc[3] = {
    UI_DESC(8, UI_DESC_PLAYING, 5, UI_NO_PARENT, 10, 0),
    UI_DESC(9, UI_DESC_PLAYING, 5, UI_NO_PARENT, 10, 0),
    {UI_DESC_END},
};
char gViewer2DMenuText[TEXTURE_PAGE_COUNT][0x20] = {
    "TEX_TEST1", "TEX_TEST2", "TEX_TEST3", "TEX_TEST4", "TEX_TEST5", "TEX_TEST6",
    "TEX_TEST7", "TEX_TEST8", "TEX_TEST9", "TEX_TEST10", "TEX_TEST11", "GAME_TD",
};
u8 gViewer2DTextBank[0x64] = {
    0x00, 0x03, 0x0D, 0x0E, 0x00, 0x00, 0x00, 0x10,
    0x00, 0x00, 0x00, 0x2E, 0x00, 0x00, 0x00, 0x4C,
    0x83, 0xA4, 0x89, 0x46, 0x40, 0x02, 0x83, 0x26,
    0x85, 0x98, 0x40, 0x02, 0x00, 0x7C, 0x00, 0x4D,
    0x00, 0x8A, 0x00, 0x3E, 0x00, 0x90, 0x40, 0x02,
    0x82, 0x59, 0x8C, 0xC5, 0x40, 0x00, 0x00, 0x27,
    0x00, 0x36, 0x00, 0x24, 0x00, 0x27, 0x00, 0x24,
    0x00, 0x36, 0x00, 0x27, 0x00, 0x36, 0x00, 0x24,
    0x00, 0x29, 0x00, 0x24, 0x00, 0x27, 0x00, 0x36,
    0x00, 0x29, 0x40, 0x00, 0x00, 0x2A, 0x00, 0x27,
    0x00, 0x36, 0x00, 0x2A, 0x00, 0x29, 0x00, 0x36,
    0x00, 0x2B, 0x00, 0x29, 0x00, 0x36, 0x00, 0x36,
    0x00, 0x2B, 0x40, 0x00,
};
u32 DebugTexFiles[44] = {
    ASSET_TEX_DEBUG_MENU_GRAPHICS_1,
    ASSET_TEX_DEBUG_MENU_GRAPHICS_2,
    ASSET_TEX_DEBUG_MENU_GRAPHICS_3,
    ASSET_TEX_DEBUG_HUD_DISTANCE_SIGN_STATS,
    ASSET_TEX_DEBUG_MENU_ICONS_1,
    ASSET_TEX_DEBUG_MENU_ICONS_2,
    ASSET_TEX_DEBUG_MENU_ICONS_3,
    ASSET_TEX_DEBUG_MENU_ICONS_4,
    ASSET_TEX_DEBUG_DIGIT,
    ASSET_TEX_DEBUG_CAMP_ICON,
    ASSET_TEX_DEBUG_MENU_ICONS_5,
};
E(u8, BOOL) lbl_1_data_FBC = TRUE;
u16 gPage0TextureIndex = 3;

static u16 lbl_1_bss_2FD6;
static u16 lbl_1_bss_2FD4;
static u16 lbl_1_bss_2FD2;
static u8 lbl_1_bss_2FD1;
static u8 gPhase;
static DrawingSceneStruct *gPageScene;
static void *gTextBank;
static s32 gLoadIndex;
static u16 lbl_1_bss_2FC2;
static u16 gPage0PosIndex;
static u16 lbl_1_bss_2FBE;
static u16 lbl_1_bss_2FBC;
static u16 lbl_1_bss_2FBA;
static u8 gShownTexturePage;
static u8 lbl_1_bss_2FB8;
static u16 lbl_1_bss_2FB6;
static u16 lbl_1_bss_2FB4;
static u16 lbl_1_bss_2FB2;
static u8 lbl_1_bss_2FB1;
static u8 lbl_1_bss_2FB0;
static u8 gMode;
static E(u8, BOOL) gPage10Restarted;
static u16 gPage10Part;
static u8 lbl_1_bss_2FAB;
static s8 gTexturePage;
static u8 lbl_1_bss_2FA9;
static u8 lbl_1_bss_2FA8;

static inline void drawThreeDigits(s32 value) {
    UI_RECORD((MenuScene*)gPageScene, 0)->frame = UI_FRAME(8);
    setUIPartTexture(gCountdownDesc[0].tag, 0, value / 1000 + 10, 4);
    value %= 1000;
    UI_RECORD((MenuScene*)gPageScene, 1)->frame = UI_FRAME(12);
    setUIPartTexture(gCountdownDesc[0].tag, 1, value / 100 + 10, 5);
    value %= 100;
    UI_RECORD((MenuScene*)gPageScene, 2)->frame = UI_FRAME(16);
    setUIPartTexture(gCountdownDesc[0].tag, 2, value / 10 + 10, 6);
}

/* Clears buf[n] down to buf[1]; buf[0] is left untouched. */
static inline void clearBytes(u8 *buf, s32 n) {
    do {
        buf[n] = 0;
    } while (--n);
}

// .text:0x00009AB0 size:0x3F0
void viewer2D_texViewer(void) {
    s32 value;
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;

    switch (currentDrawingItem->state) {
    case TEX_VIEWER_INIT:
        relocateTextBank((TextBank*)gViewer2DTextBank);
        gTextBank = gViewer2DTextBank + 4;
        lbl_1_common_bss_47698.fields.unk0 = 0;
        clearBytes(lbl_1_common_bss_47698.fields.unk2, sizeof(lbl_1_common_bss_47698.fields.unk2));
        lbl_1_common_bss_47698.fields.unkC = 0;
        item->cursor = 0;
        gLoadIndex = 0;
        gTexturePage = TEXTURE_PAGE_FIRST;
        gMode = PAGE_MODE_FIXED;
        lbl_1_bss_2FB1 = 1;
        gPhase = PAGE_PHASE_WAIT;
        currentDrawingItem->state = TEX_VIEWER_LOAD;
        break;
    case TEX_VIEWER_LOAD:
        {
            s32 idx = gLoadIndex;
            // BUG: DebugTexFiles has 11 entries, so index 11 is past the end.
            if (idx > TEXTURE_PAGE_GAME_TD) {
                item->state = TEX_VIEWER_RUN;
            } else if (loadUIContainer(&DebugTexFiles[idx * 4], idx & 0xFF)) {
                gLoadIndex++;
            }
        }
        break;
    case TEX_VIEWER_RUN:
        viewer2D_texViewerControls();
        switch (gTexturePage) {
        case TEXTURE_PAGE_FIRST:
            if (gPhase == PAGE_PHASE_WAIT) {
                gPhase = PAGE_PHASE_START;
            } else {
                if (gMode == PAGE_MODE_COUNTDOWN) {
                    if (--gCountdownValue < 0) {
                        gCountdownValue = COUNTDOWN_START;
                    }
                    value = gCountdownValue;
                    if (value % 10 == 0) {
                        viewer2D_redrawCountdown(value);
                    }
                }
                gPhase = PAGE_PHASE_RUN;
            }
            break;
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
            if (gPhase == PAGE_PHASE_WAIT) {
                gPhase = PAGE_PHASE_START;
            } else {
                if (gPhase == PAGE_PHASE_START) {
                    viewer2D_startTexturePage();
                }
                gPhase = PAGE_PHASE_RUN;
            }
            break;
        case TEXTURE_PAGE_GAME_TD:
            if (gPhase == PAGE_PHASE_WAIT) {
                gPhase = PAGE_PHASE_START;
            } else {
                gPhase = PAGE_PHASE_RUN;
            }
            break;
        case TEXTURE_PAGE_10:
            if (gPhase == PAGE_PHASE_WAIT) {
                gPhase = PAGE_PHASE_START;
            } else {
                if (gPhase == PAGE_PHASE_START) {
                    if (gMode == PAGE_MODE_COUNTDOWN || gMode == PAGE_MODE_COUNT) {
                        viewer2D_startPage10();
                    } else {
                        viewer2D_startPage10();
                    }
                }
                gPhase = PAGE_PHASE_RUN;
            }
            break;
        }
        break;
    }
}

// .text:0x000097E4 size:0x2CC
void viewer2D_texViewerControls(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;

    switch (g_PadInput[0].rep) {
    case INPUT_BUTTON_A:
        lbl_1_bss_2FB0 = 0;
        lbl_1_bss_2FB1 = 0;
        gPhase = PAGE_PHASE_WAIT;
        gMode++;
        if (gMode == PAGE_MODE_COUNT) {
            gMode = PAGE_MODE_FIXED;
        }
        if (gTexturePage != TEXTURE_PAGE_GAME_TD) {
            removeGraphicsElementFromScene(gPageScene);
        }
        gPage10Restarted = FALSE;
        break;
    case INPUT_BUTTON_B:
        removeGraphicsElementFromScene(gPageScene);
        unregisterTransientUIContainers();
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        item->parent->state = SCENE_STATE_DONE;
        break;
    case INPUT_BUTTON_Y:
        lbl_1_data_FBC = TRUE;
        break;
    case INPUT_BUTTON_X:
        lbl_1_data_FBC = FALSE;
        break;
    case INPUT_TRIGGER_R:
        lbl_1_data_B80 = 0;
        break;
    case INPUT_BUTTON_START:
        lbl_1_data_B80 = 0x10000;
        break;
    case INPUT_BUTTON_UP:
        if (item->cursor != 0) {
            item->cursor--;
        } else {
            item->cursor = TEX_VIEWER_ROW_COUNT - 1;
        }
        break;
    case INPUT_BUTTON_DOWN:
        item->cursor++;
        if (item->cursor == TEX_VIEWER_ROW_COUNT) {
            item->cursor = 0;
        }
        break;
    case INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT:
    case INPUT_TRIGGER_Z:
    case INPUT_TRIGGER_L:
        break;
    case INPUT_BUTTON_LEFT:
        switch (item->cursor) {
        case TEX_VIEWER_ROW_PAGE:
            lbl_1_bss_2FB8 = 0;
            gTexturePage++;
            if (gTexturePage >= TEXTURE_PAGE_COUNT) {
                gTexturePage = TEXTURE_PAGE_FIRST;
            }
            break;
        case TEX_VIEWER_ROW_SCALE:
            lbl_1_data_B80 += 1000;
            if (lbl_1_data_B80 > 0x70000) {
                lbl_1_data_B80 = 0x70000;
            }
            break;
        }
        gPhase = PAGE_PHASE_WAIT;
        break;
    case INPUT_BUTTON_RIGHT:
        switch (item->cursor) {
        case TEX_VIEWER_ROW_PAGE:
            lbl_1_bss_2FB8 = 0;
            gTexturePage--;
            if (gTexturePage < 0) {
                gTexturePage = TEXTURE_PAGE_COUNT - 1;
            }
            break;
        case TEX_VIEWER_ROW_SCALE:
            lbl_1_data_B80 -= 1000;
            if (lbl_1_data_B80 >= (u32)-1000) {
                lbl_1_data_B80 = 0;
            }
            break;
        }
        gPhase = PAGE_PHASE_WAIT;
        break;
    }
}

// .text:0x000097B8 size:0x2C
void viewer2D_startTexturePage(void) {
    insertSceneTask(viewer2D_initTexturePage, 2);
}

// .text:0x0000973C size:0x7C
void viewer2D_initTexturePage(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct *)item, gTexturePageDesc);
    UI_RECORD((MenuScene*)item, 0)->textureSlot = gTexturePage;
    item->timer = 0;
    currentDrawingItem->func = viewer2D_updateTexturePage;
}

// .text:0x000096D4 size:0x68
void viewer2D_updateTexturePage(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;
    u16 buttons;

    item->timer++;
    buttons = g_PadInput[0].trg;
    if ((buttons & INPUT_BUTTON_LEFT) || (buttons & INPUT_BUTTON_RIGHT)) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)item);
        removeCurrentDrawingItem();
    }
    gShownTexturePage = gTexturePage;
}

// .text:0x000096D0 size:0x4
void fn_1_96D0(void) {
    return;
}

// .text:0x000096A4 size:0x2C
void viewer2D_startPage0(void) {
    insertSceneTask(viewer2D_initPage0, 2);
}

// .text:0x00009380 size:0x324
void viewer2D_initPage0(void) {
    u8 tag = gCountdownDesc[0].tag;
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;
    LayoutFrameInfo *pos;
    u16 count;
    s32 value;

    gPageScene = (DrawingSceneStruct *)item;
    if (gMode == PAGE_MODE_FIXED) {
        addGraphicsElementToScene((DrawingSceneStruct *)item, gCountdownDesc);
        count = getUIElementFrameTexture(tag, 1, 4);
        setUIPartTexture(tag, 0, count, 2);
        setUIPartTexture(tag, 1, 0x11, 3);
    } else if (gMode == PAGE_MODE_COUNTDOWN) {
        addGraphicsElementToScene((DrawingSceneStruct *)item, gCountdownDesc);
        value = gCountdownValue;
        UI_RECORD((MenuScene*)gPageScene, 0)->frame = UI_FRAME(8);
        setUIPartTexture(tag, 0, value / 1000 + 10, 4);
        value %= 1000;
        UI_RECORD((MenuScene*)gPageScene, 1)->frame = UI_FRAME(12);
        setUIPartTexture(tag, 1, value / 100 + 10, 5);
        value %= 100;
        UI_RECORD((MenuScene*)gPageScene, 2)->frame = UI_FRAME(16);
        setUIPartTexture(tag, 2, value / 10 + 10, 6);
    } else {
        addGraphicsElementToScene((DrawingSceneStruct *)item, gPage0AnimDesc);
        pos = getUIPartFrame(gPage0AnimDesc[0].tag, 1, gPage0PosIndex, -1);
        UI_RECORD((MenuScene*)item, 0)->pos.x = pos->x / 2;
        UI_RECORD((MenuScene*)item, 0)->pos.y = pos->y / 2;
        clearUIRecordFlags(1);
        setUIPartTexture(gPage0AnimDesc[0].tag, 0, gPage0TextureIndex, 1);
        gPage0PosIndex++;
        if (gPage0PosIndex > 7) {
            gPage0PosIndex = 0;
        }
        gPage0TextureIndex++;
        if (gPage0TextureIndex > 9) {
            gPage0TextureIndex = 0;
        }
    }
    item->timer = 0;
    currentDrawingItem->func = viewer2D_updatePage0;
}

// .text:0x00009290 size:0xF0
void viewer2D_updatePage0(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;

    item->timer++;
    if (gMode == PAGE_MODE_FIXED) {
        clampUIRecordFrame(3, 0);
        clampUIRecordFrame(7, 1);
        clearUIRecordFlags(2);
    } else if (gMode == PAGE_MODE_COUNTDOWN) {
        clampUIRecordFrame(0xB, 0);
        clampUIRecordFrame(0xF, 1);
        clampUIRecordFrame(0x13, 2);
    } else {
        clearUIRecordFlags(2);
        clearUIRecordFlags(3);
    }
    if (gShownTexturePage != gTexturePage) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)item);
        removeCurrentDrawingItem();
    }
    if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        removeCurrentDrawingItem();
    }
}

// .text:0x000090E4 size:0x1AC
void viewer2D_redrawCountdown(s32 value) {
    removeGraphicsElementFromScene(gPageScene);
    addGraphicsElementToScene(gPageScene, gCountdownDesc);
    drawThreeDigits(value);
}

// .text:0x000090B8 size:0x2C
void viewer2D_startPage10(void) {
    insertSceneTask(viewer2D_initPage10, 2);
}

// .text:0x00008F34 size:0x184
void viewer2D_initPage10(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;

    if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        removeGraphicsElementFromScene(gPageScene);
        removeCurrentDrawingItem();
        return;
    }
    gPageScene = (DrawingSceneStruct *)item;
    addGraphicsElementToScene((DrawingSceneStruct *)item, gPage10Desc);
    if (gMode == PAGE_MODE_COUNTDOWN || gMode == PAGE_MODE_COUNT) {
        LayoutFrameInfo *pos = getUIPartFrame(gPage10Desc[0].tag, 1, gPage10Part, gPage10Part + 2);

        UI_RECORD((MenuScene*)item, 0)->pos.x = pos->x;
        UI_RECORD((MenuScene*)item, 0)->pos.y = pos->y;
        clearUIRecordFlags(1);
        gPage10Part++;
        if (gPage10Part > 3) {
            gPage10Part = 0;
        }
    } else {
        UI_RECORD((MenuScene*)item, 0)->elementIndex = 7;
        clearUIRecordFlags(1);
        clearUIRecordFlags(2);
        clearUIRecordFlags(3);
    }
    currentDrawingItem->func = viewer2D_updatePage10;
}

// .text:0x00008DBC size:0x178
void viewer2D_updatePage10(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;
    u16 buttons;

    item->timer++;
    if (gMode == PAGE_MODE_COUNTDOWN || gMode == PAGE_MODE_COUNT) {
        if (menuGraphicsStructures[0].animResult == UI_ANIM_RESTARTED) {
            if (gPage10Restarted == FALSE) {
                removeCurrentDrawingItem();
                gPage10Restarted = TRUE;
                return;
            }
            viewer2D_advancePage10Part();
        }
        clearUIRecordFlags(2);
        clearUIRecordFlags(3);
    }
    buttons = g_PadInput[0].trg;
    if ((buttons & INPUT_BUTTON_LEFT) || (buttons & INPUT_BUTTON_RIGHT)) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)item);
        removeCurrentDrawingItem();
    }
}

// .text:0x00008CD4 size:0xE8
void viewer2D_advancePage10Part(void) {
    LayoutFrameInfo *pos = getUIPartFrame(gPage10Desc[0].tag, 1, gPage10Part, gPage10Part + 2);

    UI_RECORD((MenuScene*)gPageScene, 0)->pos.x = pos->x;
    UI_RECORD((MenuScene*)gPageScene, 0)->pos.y = pos->y;
    clearUIRecordFlags(1);
    gPage10Part++;
    if (gPage10Part > 3) {
        gPage10Part = 0;
    }
}

// .text:0x00008C9C size:0x38
void viewer2D_clearTextBuffer(void) {
    lbl_1_common_bss_47698.fields.unk0 = 0;
    clearBytes(lbl_1_common_bss_47698.fields.unk2, sizeof(lbl_1_common_bss_47698.fields.unk2));
    lbl_1_common_bss_47698.fields.unkC = 0;
}

// .text:0x00008B90 size:0x10C
void viewer2D_menu(void) {
    Viewer2DScene *item;
    u16 buttons;

    switch (gViewer2D.screen) {
    case VIEWER_2D_SCREEN_SETUP:
        gViewer2D.screen++;
        break;
    case VIEWER_2D_SCREEN_MENU:
        item = (Viewer2DScene *)currentDrawingItem;
        buttons = g_PadInput[0].trg;
        if (buttons & INPUT_BUTTON_UP) {
            if (--gViewer2D.menuCursor < 0) {
                gViewer2D.menuCursor = VIEWER_2D_MENU_COUNT - 1;
            }
        } else if (buttons & INPUT_BUTTON_DOWN) {
            if (++gViewer2D.menuCursor == VIEWER_2D_MENU_COUNT) {
                gViewer2D.menuCursor = 0;
            }
        } else if (buttons & INPUT_BUTTON_A) {
            if (gViewer2D.menuCursor == VIEWER_2D_MENU_TEXTURES) {
                item->func = viewer2D_texViewer;
            } else {
                item->func = viewer2D_movieViewer;
            }
        } else if (buttons & INPUT_BUTTON_B) {
            gViewer2D.screen = VIEWER_2D_SCREEN_SETUP;
            unregisterUIContainer(6);
            item->parent->state = SCENE_STATE_DONE;
        }
        break;
    }
}

// .text:0x00008B8C size:0x4
void fn_1_8B8C(void) {
    return;
}

// .text:0x00008A90 size:0xFC
void viewer2D_menuControls(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;
    u16 buttons = g_PadInput[0].trg;

    if (buttons & INPUT_BUTTON_UP) {
        if (--gViewer2D.menuCursor < 0) {
            gViewer2D.menuCursor = VIEWER_2D_MENU_COUNT - 1;
        }
    } else if (buttons & INPUT_BUTTON_DOWN) {
        if (++gViewer2D.menuCursor == VIEWER_2D_MENU_COUNT) {
            gViewer2D.menuCursor = 0;
        }
    } else if (buttons & INPUT_BUTTON_A) {
        if (gViewer2D.menuCursor == VIEWER_2D_MENU_TEXTURES) {
            item->func = viewer2D_texViewer;
        } else {
            item->func = viewer2D_movieViewer;
        }
    } else if (buttons & INPUT_BUTTON_B) {
        gViewer2D.screen = VIEWER_2D_SCREEN_SETUP;
        unregisterUIContainer(6);
        item->parent->state = SCENE_STATE_DONE;
    }
}

// .text:0x000088D0 size:0x1C0
void viewer2D_movieViewer(void) {
    u16 buttons;

    switch (gViewer2D.phase) {
    case MOVIE_VIEWER_LOAD:
        if (loadUIContainer(skyPanoramaFileDescriptorDebug, 6)) {
            gViewer2D.pageDirty = 0;
            gViewer2D.prevPage = MOVIE_PAGE_COUNT;
            gViewer2D.phase++;
        }
        break;
    case MOVIE_VIEWER_RUN:
        buttons = g_PadInput[0].trg;
        if (buttons & INPUT_BUTTON_UP) {
            if (--gViewer2D.pageCursor < 0) {
                gViewer2D.pageCursor = MOVIE_PAGE_COUNT - 1;
            }
        } else if (buttons & INPUT_BUTTON_DOWN) {
            if (++gViewer2D.pageCursor == MOVIE_PAGE_COUNT) {
                gViewer2D.pageCursor = 0;
            }
        } else if (buttons & INPUT_BUTTON_A) {
            if (gViewer2D.pageShown == 0) {
                gViewer2D.pageDirty = 1;
                gViewer2D.pageShown = 1;
            } else {
                gViewer2D.pageDirty = 2;
            }
            viewer2D_selectMovie();
        } else if (buttons & INPUT_BUTTON_B) {
            gViewer2D.phase = MOVIE_VIEWER_LOAD;
            currentDrawingItem->func = viewer2D_menu;
        }
        break;
    }
}

// .text:0x000088CC size:0x4
void fn_1_88CC(void) {
    return;
}

// .text:0x00008770 size:0x15C
void viewer2D_movieViewerControls(void) {
    u16 buttons = g_PadInput[0].trg;

    if (buttons & INPUT_BUTTON_UP) {
        if (--gViewer2D.pageCursor < 0) {
            gViewer2D.pageCursor = MOVIE_PAGE_COUNT - 1;
        }
    } else if (buttons & INPUT_BUTTON_DOWN) {
        if (++gViewer2D.pageCursor == MOVIE_PAGE_COUNT) {
            gViewer2D.pageCursor = 0;
        }
    } else if (buttons & INPUT_BUTTON_A) {
        if (gViewer2D.pageShown == 0) {
            gViewer2D.pageDirty = 1;
            gViewer2D.pageShown = 1;
        } else {
            gViewer2D.pageDirty = 2;
        }
        viewer2D_selectMovie();
    } else if (buttons & INPUT_BUTTON_B) {
        gViewer2D.phase = MOVIE_VIEWER_LOAD;
        currentDrawingItem->func = viewer2D_menu;
    }
}

// .text:0x000086E4 size:0x8C
void viewer2D_selectMovie(void) {
    if (gViewer2D.pageDirty == 0) {
        return;
    }
    switch (gViewer2D.pageCursor) {
    case 0:
        if (gViewer2D.page == gViewer2D.prevPage) {
            return;
        }
        gViewer2D.prevPage = gViewer2D.page;
        gViewer2D.page = 0;
        break;
    case 1:
        gViewer2D.prevPage = gViewer2D.page;
        gViewer2D.page = 1;
        break;
    case 2:
        gViewer2D.prevPage = gViewer2D.page;
        gViewer2D.page = 2;
        break;
    }
    gViewer2D.pageDirty = 0;
}

// .text:0x000086BC size:0x28
void viewer2D_initMovie0(void) {
    ((Viewer2DScene *)currentDrawingItem)->timer = 0;
    currentDrawingItem->func = viewer2D_updateMovie0;
}

// .text:0x00008624 size:0x98
void viewer2D_updateMovie0(void) {
    Viewer2DScene *item = (Viewer2DScene *)currentDrawingItem;

    if (g_PadInput[0].trg & INPUT_BUTTON_A) {
        UI_RECORD((MenuScene*)item, 0)->frame = 0;
        item->timer = 0;
    }
    if (gViewer2D.page != 0 || gViewer2D.phase == MOVIE_VIEWER_LOAD) {
        removeGraphicsElementFromScene((DrawingSceneStruct *)item);
        removeCurrentDrawingItem();
    }
    item->timer++;
}
