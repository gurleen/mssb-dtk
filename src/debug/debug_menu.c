#define REP_HEADER_DATA_FN getRepHeaderData_rep0010
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/file/character_files.h"
#include "main/system/main.h"
/* Weak local static placed ahead of the header table so the unit's first .rodata object stays a
 * weak symbol (see header_rep_data.h). */
inline const f32 *getRepLeadData_rep0010(void) {
    static const f32 repLeadData[] = {1.75f, 0.0f, 2.125f, 0.0f};
    return repLeadData;
}

#include "header_rep_data.h"
#include "main/system/memory_stack.h"
#include "main/system/scene_task_list.h"
#include "main/system/sub.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXFrameBuffer.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXPixel.h"
#include "Dolphin/GX/GXTev.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/mtx.h"
#include "C3/anim.h"
#include "main/file/dvd_cancel.h"
#include "main/sound/jukebox.h"
#include "main/file/dvdsys.h"
#include "main/model/morph_tracks.h"
#include "C3/actor/actorAnim.h"
#include "C3/actor/act.h"
#include "C3/geoPalette/geoPalette.h"
#include "C3/skinning.h"
#include "main/graphics/texture_header.h"
#include "main/ui/ui_records.h"
#include "game/match_setup/match_loading.h"
#include "debug/debug_menu.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/graphics/graphic.h"
#include "debug/stadium_viewer/stadium_viewer.h"
#include "debug/viewer_2d.h"
#include "debug/character_viewer.h"
#include "debug/particle_editor.h"
#include "debug/test_scenes.h"
#include "debug/sound_test.h"
#include "debug/movie_player.h"
#include "debug/bat_sim.h"
#include "debug/skin_test.h"
#include "main/graphics/screen_size.h"

typedef struct TextureQuadDraw {
    /* 0x00 */ u32 tag;
    /* 0x04 */ void (*func)(struct TextureQuadDraw *);
    /* 0x08 */ TextureHeader *header;
    /* 0x0C */ u32 texIndex;
    /* 0x10 */ u32 mode;
    /* 0x14 */ GXColor color;
} TextureQuadDraw;

typedef struct DebugMenuScene {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ struct DrawingSceneStruct *prev;
    /* 0x08 */ struct DrawingSceneStruct *next;
    /* 0x0C */ struct DrawingSceneStruct *parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
    /* 0x14 */ u16 _14; // only cleared
    /* 0x16 */ s16 selection;
} DebugMenuScene;

typedef struct TextureQuadScene {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ struct DrawingSceneStruct *prev;
    /* 0x08 */ struct DrawingSceneStruct *next;
    /* 0x0C */ struct DrawingSceneStruct *parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
    /* 0x14 */ u32 *file;
    /* 0x18 */ union {
        u8 index; // entry of CharacterFiles, in debugMenu_preloadCharacterFiles
        u8 *tex;
    } u;
} TextureQuadScene;

typedef struct PackedModelFile {
    union {
        u32 ptrs[5];
        struct {
            /* 0x00 */ u32 tex;
            /* 0x04 */ u32 layout;
            /* 0x08 */ u32 geo;
            /* 0x0C */ u32 skn;
            /* 0x10 */ u32 extra;
        };
    };
} PackedModelFile;

/* DebugMenuScene.selection */
enum DEBUG_MENU_ITEM {
    DEBUG_MENU_STADIUM_VIEWER,
    DEBUG_MENU_2D_VIEWER,
    DEBUG_MENU_CHARACTER_VIEWER,
    DEBUG_MENU_PARTICLE_EDITOR,
    DEBUG_MENU_SKIN_TEST,
    DEBUG_MENU_SPRITE_VIEWER,
    DEBUG_MENU_SOUND_TEST,
    DEBUG_MENU_TEST_SCENES,
    DEBUG_MENU_MOVIE_PLAYER,
    DEBUG_MENU_BAT_SIM,
    DEBUG_MENU_COUNT,
};

/* gTextureQuadMode */
enum TEXTURE_QUAD_MODE {
    TEXTURE_QUAD_COLOR, // the colour alone
    TEXTURE_QUAD_ALPHA, // the colour with the texture's alpha
    TEXTURE_QUAD_MODULATE, // texture times colour
};

/* States of debugMenu_preloadCharacterFiles */
enum PRELOAD_STATE {
    PRELOAD_START,
    PRELOAD_WAIT_START,
    PRELOAD_WAIT_BUTTON, // A starts reading the files one after another
    PRELOAD_READ, // B ends it
    PRELOAD_WAIT_END,
    PRELOAD_CLOSE,
    PRELOAD_DONE,
};


MatchFileDescriptor StadiumPropFiles_debug[] = {
    {ASSET_STADIUM_PROPS_MARIO_STADIUM},
    {ASSET_STADIUM_PROPS_BOWSERS_CASTLE},
    {ASSET_STADIUM_PROPS_WARIO_PALACE},
    {ASSET_STADIUM_PROPS_YOSHI_PARK},
    {ASSET_STADIUM_PROPS_PEACH_GARDEN},
    {ASSET_STADIUM_PROPS_DK_JUNGLE},
    {ASSET_STADIUM_PROPS_TOY_FIELD},
};
CHECK_ROWS(StadiumPropFiles_debug, NUM_STADIUMS);

static TextureQuadDraw gTextureQuadDraw[2] = {
    {0, debugDrawTextureQuad, NULL, 0, 0, {0}},
    {0, debugDrawTextureQuad, NULL, 0, 0, {0}},
};
static u32 gTextureQuadMode = TEXTURE_QUAD_MODULATE;
static GXColor gTextureQuadColor = {0xFF, 0xFF, 0xFF, 0xFF};

GXColor gDebugMenuClearColor = {0x11, 0x77, 0x55, 0x00};

#if VERSION >= VERSION_US
MatchFileDescriptor CharacterPreloadFiles_debug[15] = {
    {0x00000000, 0x01070000, 0x00000000, 0x01070000},
    {0x00000000, 0x01040000, 0x01070000, 0x01040000},
    {0x00000000, 0x01020000, 0x020B0000, 0x01020000},
    {0x00000000, 0x01070000, 0x030D0000, 0x01070000},
    {0x00000000, 0x01088000, 0x04140000, 0x01088000},
    {0x00000000, 0x01040000, 0x051C8000, 0x01040000},
    {0x00000000, 0x00A18000, 0x06208000, 0x00A18000},
    {0x00000000, 0x00A18000, 0x06C20000, 0x00A18000},
    {0x00000000, 0x00AC0000, 0x07638000, 0x00AC0000},
    {0x00000000, 0x01010000, 0x080F8000, 0x01010000},
    {0x00000000, 0x009A8000, 0x09108000, 0x009A8000},
    {0x00000000, 0x00198000, 0x09AB0000, 0x00198000},
    {0x00000000, 0x00038000, 0x09C48000, 0x00038000},
    {0x00000000, 0x00C40000, 0x09C80000, 0x00C40000},
    {0x00000000, 0x00040000, 0x0A8C0000, 0x00040000},
};
#endif

/* MWCC lays .bss out in reverse declaration order: gTextureQuadIndex must be declared last. */
#if VERSION >= VERSION_US
static u8 gCharacterPreloadNode[0x5C];
#endif
static u32 gTextureQuadIndex;

#if VERSION >= VERSION_US
static inline void loadPackedFile(PackedModelFile *file) {
    s32 i;

    for (i = 0; i < 5; i++) {
        if (file->ptrs[i] != 0) {
            file->ptrs[i] += (u32)file;
        }
    }
    convertTextureHeader((void *)file->tex);
    LoadActorLayout((void *)file->layout);
    convertGeometryAndSknHeader((void *)file->geo, (void *)file->skn);
    haveActLayoutPointToGeoHeader((void *)file->layout, (void *)file->geo);
    if (file->extra != 0) {
        relocateMorphFile((void *)file->extra);
    }
}
#endif

// .text:0x00001948 size:0x24
void debugMenu_waitForTool(void) {
    if (currentDrawingItem->state != 0) {
        currentDrawingItem->func = debugMenu_reinit;
    }
}

// .text:0x000016A0 size:0x2A8
void debugMenu_update(void) {
    DebugMenuScene *scene = (DebugMenuScene *)currentDrawingItem;
    u16 input = g_PadInput[0].rep;

    if (input == INPUT_BUTTON_UP) {
        if (--scene->selection < 0) {
            scene->selection = DEBUG_MENU_COUNT - 1;
        }
    } else if (input == INPUT_BUTTON_DOWN) {
        if (++scene->selection >= DEBUG_MENU_COUNT) {
            scene->selection = 0;
        }
    } else if (g_PadInput[0].trg == INPUT_BUTTON_A) {
        switch ((u8)scene->selection) {
        case DEBUG_MENU_STADIUM_VIEWER:
            insertSceneTask(stadiumView_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_2D_VIEWER:
            insertSceneTask(viewer2D_menu, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_CHARACTER_VIEWER:
            insertSceneTask(charView_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_PARTICLE_EDITOR:
            insertSceneTask(particleEdit_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_SKIN_TEST:
            insertSceneTask(skinTest_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_SPRITE_VIEWER:
            insertSceneTask(spriteView_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_SOUND_TEST:
            insertSceneTask(sndTestStart, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_TEST_SCENES:
            insertSceneTask(testMenu_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_MOVIE_PLAYER:
            insertSceneTask(moviePlayer_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_BAT_SIM:
            insertSceneTask(batSim_init, 10);
            currentDrawingItem->func = debugMenu_waitForTool;
            break;
        case DEBUG_MENU_COUNT:
        case DEBUG_MENU_COUNT + 1:
        case DEBUG_MENU_COUNT + 2:
        case DEBUG_MENU_COUNT + 3:
            break;
        }
    } else if (g_PadInput[0].trg == INPUT_BUTTON_START) {
        scene->parent->state = SCENE_STATE_DONE;
#if VERSION >= VERSION_US
    } else if ((g_PadInput[0].hold & (INPUT_BUTTON_B | INPUT_BUTTON_Y)) == (INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
        scene->func = debugMenu_startCharacterPreload;
#endif
    }
}

// .text:0x00001634 size:0x6C
void debugLoadPropTexture(void) {
    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        ((TextureQuadScene *)currentDrawingItem)->file = ARAMTransfer(&StadiumPropFiles_debug[STADIUM_ID_YOHSI_PARK], 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->func = debugWaitPropTexture;
    }
}

// .text:0x000015CC size:0x68
void debugWaitPropTexture(void) {
    TextureQuadScene *scene = (TextureQuadScene *)currentDrawingItem;

    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        scene->u.tex = (u8 *)scene->file + *scene->file;
        convertTextureHeader(scene->u.tex);
        currentDrawingItem->func = debugQueueTextureQuad;
    }
}

// .text:0x00001538 size:0x94
void debugQueueTextureQuad(void) {
    TextureQuadScene *scene = (TextureQuadScene *)currentDrawingItem;

    addDrawCallback(0, (DrawCallbackNode *)&gTextureQuadDraw[drawBufferIndex]);
    gTextureQuadDraw[drawBufferIndex].header = (TextureHeader *)scene->u.tex;
    gTextureQuadDraw[drawBufferIndex].texIndex = gTextureQuadIndex;
    gTextureQuadDraw[drawBufferIndex].mode = gTextureQuadMode;
    gTextureQuadDraw[drawBufferIndex].color = gTextureQuadColor;
}

// .text:0x00001240 size:0x2F8
void debugDrawTextureQuad(TextureQuadDraw *quad) {
    Mtx44 proj;
    Mtx mtx;
    GXColor color;

    SetDisplayStateTexture((TextureBody *)&quad->header->records[quad->texIndex], 0, 0);
    PSMTXIdentity(mtx);
    C_MTXOrtho(proj, 0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, 0.0f, 1.0f);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    gOz_GXSetTexture(GX_MODULATE, 0, FALSE);
    color.r = quad->color.r;
    color.g = quad->color.g;
    color.b = quad->color.b;
    color.a = quad->color.a;
    GXSetChanMatColor(GX_COLOR0A0, color);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    if (quad->mode == TEXTURE_QUAD_ALPHA) {
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    } else if (quad->mode == TEXTURE_QUAD_MODULATE) {
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    }
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor1u32(-1);
    GXTexCoord2s16(0, 0);
    GXPosition3f32(256.0f, 0.0f, 0.0f);
    GXColor1u32(-1);
    GXTexCoord2s16(1, 0);
    GXPosition3f32(256.0f, 256.0f, 0.0f);
    GXColor1u32(-1);
    GXTexCoord2s16(1, 1);
    GXPosition3f32(0.0f, 256.0f, 0.0f);
    GXColor1u32(-1);
    GXTexCoord2s16(0, 1);
}

// .text:0x000011D0 size:0x70
void debugMenu_reinit(void) {
    resetAllDrawingStructs();
    registerBaseSceneTasks();
    setMemoryStackRange(g_System.heapLoAfterRel, g_System.heapHi);
    GXSetCopyClear(gDebugMenuClearColor, 0xFFFFFF);
    currentDrawingItem->func = debugMenu_update;
}

// .text:0x00001148 size:0x88
void debugMenu_init(void) {
    DebugMenuScene *scene = (DebugMenuScene *)currentDrawingItem;

    scene->selection = 0;
    scene->_14 = 0;
    resetAllDrawingStructs();
    registerBaseSceneTasks();
    setMemoryStackRange(g_System.heapLoAfterRel, g_System.heapHi);
    GXSetCopyClear(gDebugMenuClearColor, 0xFFFFFF);
    currentDrawingItem->func = debugMenu_update;
}

// .text:0x0000110C size:0x3C
void _prolog(void) {
    setDrawingListHeadFunctions(debugMenu_init);
    setMemoryStackRange(g_System.heapLoAfterRel, g_System.heapHi);
}

// .text:0x00001108 size:0x4
void _unresolved(void) {
    return;
}

// .text:0x00001104 size:0x4
void _epilog(void) {
    return;
}

// .text:0x00000F2C size:0x1D8
void debugSetupVtxFormat(GXTevMode mode, s32 texFrac, BOOL hasNormals) {
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    if (hasNormals) {
        GXSetVtxDesc(GX_VA_NRM, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_POS_XYZ, GX_F32, 0);
    }
    switch (mode) {
    case GX_MODULATE:
    case GX_PASSCLR:
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        if (mode == GX_PASSCLR) {
            break;
        }
    case GX_REPLACE:
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        if (texFrac == -1) {
            GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_POS_XYZ, GX_F32, 0);
        } else {
            GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_POS_XYZ, GX_U16, (u8)texFrac);
        }
        break;
    }
    GXSetTevOrder(GX_TEVSTAGE0, (mode == GX_PASSCLR) ? GX_TEXCOORD_NULL : GX_TEXCOORD0,
                  (mode == GX_PASSCLR) ? GX_TEXMAP_NULL : GX_TEXMAP0, (mode == GX_REPLACE) ? GX_COLOR_NULL : GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumChans(mode != GX_REPLACE);
    GXSetNumTexGens(mode != GX_PASSCLR);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, mode);
}

// .text:0x00000AF4 size:0x438
void debugDrawGrid(s32 zCells, s32 xCells, f32 scale) {
    f32 x;
    f32 z0;
    f32 z1;
    f32 zLen;
    f32 x0;
    f32 x1;
    f32 xLen;
    s32 i;

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    xLen = (f32)xCells * scale;
    x0 = -scale * (f32)xCells / 2.0f;
    z0 = -scale * (f32)zCells / 2.0f;
    x = x0;
    GXBegin(GX_LINES, GX_VTXFMT0, (xCells + 1) * 2);
    zLen = (f32)zCells * scale;
    z1 = z0 + zLen;
    for (i = xCells; i >= 0; i--) {
        GXPosition3f32(x, 0.0f, z0);
        GXColor1u32(-1);
        GXPosition3f32(x, 0.0f, z1);
        x += scale;
        GXColor1u32(-1);
    }
    GXBegin(GX_LINES, GX_VTXFMT0, (zCells + 1) * 2);
    x1 = x0 + xLen;
    for (i = zCells; i >= 0; i--) {
        GXPosition3f32(x0, 0.0f, z0);
        GXColor1u32(-1);
        GXPosition3f32(x1, 0.0f, z0);
        z0 += scale;
        GXColor1u32(-1);
    }
}

// .text:0x000005EC size:0x508
void debugDrawTestQuads(void) {
    Mtx44 proj;
    Mtx mtx;

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    C_MTXOrtho(proj, 0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, 0.0f, 1.0f);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    PSMTXIdentity(mtx);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(0.0f, 0.0f, -0.5f);
    GXColor1u32(0x808080FF);
    GXPosition3f32(0.0f, (f32)GAME_SCREEN_HEIGHT, -0.5f);
    GXColor1u32(0x808080FF);
    GXPosition3f32(640.0f, (f32)GAME_SCREEN_HEIGHT, -0.5f);
    GXColor1u32(0x808080FF);
    GXPosition3f32(640.0f, 0.0f, -0.5f);
    GXColor1u32(0x808080FF);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(100.0f, 100.0f, -0.5f);
    GXColor1u32(0x00FF0080);
    GXPosition3f32(50.0f, 150.0f, -0.5f);
    GXColor1u32(0x00FF0080);
    GXPosition3f32(100.0f, 200.0f, -0.5f);
    GXColor1u32(0x00FF0080);
    GXPosition3f32(150.0f, 150.0f, -0.5f);
    GXColor1u32(0x00FF0080);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(120.0f, 100.0f, -0.5f);
    GXColor1u32(0xFF000080);
    GXPosition3f32(70.0f, 150.0f, -0.5f);
    GXColor1u32(0xFF000080);
    GXPosition3f32(120.0f, 200.0f, -0.5f);
    GXColor1u32(0xFF000080);
    GXPosition3f32(170.0f, 150.0f, -0.5f);
    GXColor1u32(0xFF000080);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(120.0f, 220.0f, -0.5f);
    GXColor1u32(0xFF000080);
    GXPosition3f32(70.0f, 270.0f, -0.5f);
    GXColor1u32(0xFF000080);
    GXPosition3f32(120.0f, 320.0f, -0.5f);
    GXColor1u32(0xFF000080);
    GXPosition3f32(170.0f, 270.0f, -0.5f);
    GXColor1u32(0xFF000080);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(100.0f, 220.0f, -0.5f);
    GXColor1u32(0x00FF0080);
    GXPosition3f32(50.0f, 270.0f, -0.5f);
    GXColor1u32(0x00FF0080);
    GXPosition3f32(100.0f, 320.0f, -0.5f);
    GXColor1u32(0x00FF0080);
    GXPosition3f32(150.0f, 270.0f, -0.5f);
    GXColor1u32(0x00FF0080);
}

// .text:0x000005E8 size:0x4
void fn_1_5E8(void) {
}

#if VERSION >= VERSION_US
// .text:0x0000058C size:0x5C
void debugMenu_startCharacterPreload(void) {
    insertSceneTask(debugMenu_preloadCharacterFiles, 0)->state = PRELOAD_START;
    currentDrawingItem->func = debugMenu_waitCharacterPreload;
    currentDrawingItem->state = 0;
}

// .text:0x00000568 size:0x24
void debugMenu_waitCharacterPreload(void) {
    if (currentDrawingItem->state == SCENE_STATE_DONE) {
        currentDrawingItem->func = debugMenu_update;
    }
}

// .text:0x000001E0 size:0x388
void debugMenu_preloadCharacterFiles(void) {
    TextureQuadScene *scene = (TextureQuadScene *)currentDrawingItem;

    switch (scene->state) {
    case PRELOAD_START:
        jukeboxQueueTrack((char **)CharacterPreloadFiles_debug, (JukeboxTrack *)gCharacterPreloadNode, 0, NULL, TRUE);
        currentDrawingItem->state++;
    case PRELOAD_WAIT_START:
        if (jukeboxTryCmd(JUKEBOX_CMD_PLAY)) {
            currentDrawingItem->state++;
        }
        break;
    case PRELOAD_WAIT_BUTTON:
        if (g_PadInput[0].rep & INPUT_BUTTON_A) {
            scene->file = ARAMTransfer(&CharacterFiles[scene->u.index], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        }
        break;
    case PRELOAD_READ:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            switch (scene->u.index % CHARACTER_FILE_COUNT) {
            case 0:
                loadPackedFile((PackedModelFile *)scene->file);
                break;
            case 1:
                loadPackedFile((PackedModelFile *)scene->file);
                break;
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
            case 13:
            case 14:
            case 15:
            case 16:
            case 17:
            case 18:
                ANIMGet((ANIMBank *)scene->file);
                break;
            }
            freeMemoryBlock(scene->file);
            if (g_PadInput[0].hold & INPUT_BUTTON_B) {
                currentDrawingItem->state++;
            } else {
                scene->file = ARAMTransfer(&CharacterFiles[++scene->u.index], 0, DISK_LOAD_DECOMPRESS, 0);
            }
        }
        break;
    case PRELOAD_WAIT_END:
        if (jukeboxTryCmd(JUKEBOX_CMD_STOP)) {
            currentDrawingItem->state++;
        }
        break;
    case PRELOAD_CLOSE:
        if (jukeboxGetState() == 0) {
            jukeboxRemoveTrack((JukeboxTrack *)gCharacterPreloadNode);
            currentDrawingItem->state++;
        }
        break;
    case PRELOAD_DONE:
        scene->prev->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        break;
    }
}

// .text:0x000001B0 size:0x30
void relocatePointerTable(u32 *table, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (table[i] != 0) {
            table[i] += (u32)table;
        }
    }
}

// .text:0x000000E8 size:0xC8
void fn_1_E8(PackedModelFile *file) {
    loadPackedFile(file);
}

// .text:0x00000020 size:0xC8
void relocatePackedModel(PackedModelFile *file) {
    loadPackedFile(file);
}

// .text:0x00000000 size:0x20
void debugLoadAnimBank(ANIMBank *bank) {
    ANIMGet(bank);
}
#endif
