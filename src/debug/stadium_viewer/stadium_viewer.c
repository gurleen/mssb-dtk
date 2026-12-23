#define REP_HEADER_DATA_FN getRepHeaderData_rep0138
#include "debug/stadium_viewer/stadium_viewer.h"
#define SQRT2_LINKAGE static
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "Dolphin/gx.h"
#include "main/system/scene_task_list.h"
#include "main/system/memory_stack.h"
#include "Dolphin/stl.h"
#include "C3/control.h"
#include "C3/actor/act.h"
#include "C3/geoPalette/DisplayObject.h"
#include "stl/math.h"
#include "Dolphin/OS/OSCache.h"
#include "main/file/assets.h"
#include "main/file/dvd_cancel.h"
#include "main/system/system_state.h"
#include "main/graphics/graphic.h"
#include "main/graphics/texture_header.h"
#include "C3/control/frustum.h"
#include "main/graphics/look_at.h"
#include "main/graphics/camera_projection.h"
#include "debug/stadium_viewer/collision_draw.h"
#include "main/file/dvdsys.h"
#include "main/graphics/screen_size.h"
#include "main/graphics/gx_perf_overlay.h"
#include "main/system/main.h"
#include "C3/light/light.h"

/* The three colour lights of the viewer. */
#define VIEWER_LIGHT_COUNT 3

typedef struct StadiumFog {
    /*0x0*/ GXColor color; // a holds the GXFogType
    /*0x4*/ f32 nearZ;
    /*0x8*/ f32 farZ;
} StadiumFog; // size 0xC

/* One stadium. Only fog is read here. */
typedef struct StadiumViewParams {
    /*0x00*/ StadiumFog fog[3]; // by StadiumView.variant
    /*0x24*/ struct {
        f32 _0;
        f32 _4;
        f32 _8;
        u16 _C;
        u16 _E;
    } _24[3];
    /*0x54*/ u32 _54[3];
} StadiumViewParams; // size 0x60

typedef struct StadiumViewScene {
    /*0x00*/ void (*func)(void);
    /*0x04*/ u8 pad04[8];
    /*0x0C*/ DrawingSceneStruct *parent;
    /*0x10*/ s16 state;
    /*0x12*/ u8 pad12[2];
    /*0x14*/ struct StadiumFile *file;
    /*0x18*/ s16 index;
} StadiumViewScene;


/* Rows of the fog tool. */
enum {
    FOG_ROW_TYPE,
    FOG_ROW_RED,
    FOG_ROW_GREEN,
    FOG_ROW_BLUE,
    FOG_ROW_NEAR,
    FOG_ROW_FAR,
    FOG_ROW_COUNT,
};

/* gHiddenActorsReset: what stadiumView_drawActors does with gHiddenActors before it draws. */
enum HIDDEN_ACTORS_RESET {
    HIDDEN_ACTORS_RESET_NONE,
    HIDDEN_ACTORS_RESET_SHOW_ALL,
    HIDDEN_ACTORS_RESET_HIDE_ALL,
};

/* StadiumViewScene.state: the stadium browser and its load. */
enum STADIUM_SELECT_STATE {
    STADIUM_SELECT_INIT,
    STADIUM_SELECT_BROWSE,
    STADIUM_SELECT_START_LOAD,
    STADIUM_SELECT_WAIT_LOAD,
};

// Common .bss owned by this TU (0x472B4-0x47674); the main reader.
StadiumView gStadiumView;

static u8 gEnvMapTexture[0x2A88] ATTRIBUTE_ALIGN(32);
static GXTexObj gEnvMapTexObj;
static StadiumFog *gStadiumFog;
static u8 gHiddenActors[0x200];
static u8 lbl_1_bss_E0[0x200];
static u8 gEnvMapShowTexture;
static u32 gEnvMapIndScaleS;
static u32 gEnvMapIndScaleT;
static u8 gEnvMapIndReplace;
static u8 lbl_1_bss_D0;
static u32 lbl_1_bss_C8[2];
static s32 gStadiumCullNone;
static u8 gPerfCounterSel;
static u8 gShowStadiumNormals;
static u8 gEnvMapEnabled;

static StadiumViewParams gStadiumFogParams[15] = {
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x70, 0x10A},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08800000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{42.0f, 1.5f, 1.5f, 0xFA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF50, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08400000},
    },
    {
        {{{0xFF, 0xDC, 0x96, 0}, 0.0f, 512.0f},
         {{0xFF, 0xDC, 0x96, 0}, 0.0f, 512.0f},
         {{0xFF, 0xDC, 0x96, 0}, 0.0f, 512.0f}},
        {{42.0f, 1.5f, 1.5f, 0xFA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF50, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08750000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0xB70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08600000},
    },
    {
        {{{0x96, 0xAA, 0xDC, 2}, 80.0f, 300.0f},
         {{0x96, 0xAA, 0xDC, 2}, 80.0f, 300.0f},
         {{0x96, 0xAA, 0xDC, 2}, 80.0f, 300.0f}},
        {{40.0f, 1.0f, 1.0f, 0xB70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT}},
        {0x00000000, 0x00FFFF00, 0x08600000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 7}, 0.0f, 380.0f},
         {{0xAA, 0xBE, 0xD2, 7}, 0.0f, 380.0f},
         {{0xAA, 0xBE, 0xD2, 7}, 0.0f, 380.0f}},
        {{50.0f, 1.0f, 1.0f, 0xB80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0x80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0xB80, GAME_SCREEN_HEIGHT}},
        {0x392B92A6, 0x00000000, 0x08480000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x70, 0x10A},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08800000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x70, 0x10A},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08800000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{42.0f, 1.5f, 1.5f, 0xFA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF50, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08400000},
    },
    {
        {{{0xFF, 0xDC, 0x96, 0}, 0.0f, 512.0f},
         {{0xFF, 0xDC, 0x96, 0}, 0.0f, 512.0f},
         {{0xFF, 0xDC, 0x96, 0}, 0.0f, 512.0f}},
        {{42.0f, 1.5f, 1.5f, 0xFA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xF50, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08750000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0xB70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08600000},
    },
    {
        {{{0x96, 0xAA, 0xDC, 2}, 80.0f, 300.0f},
         {{0x96, 0xAA, 0xDC, 2}, 80.0f, 300.0f},
         {{0x96, 0xAA, 0xDC, 2}, 80.0f, 300.0f}},
        {{40.0f, 1.0f, 1.0f, 0xB70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0xB40, GAME_SCREEN_HEIGHT}},
        {0x00000000, 0x00FFFF00, 0x08600000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 7}, 0.0f, 380.0f},
         {{0xAA, 0xBE, 0xD2, 7}, 0.0f, 380.0f},
         {{0xAA, 0xBE, 0xD2, 7}, 0.0f, 380.0f}},
        {{50.0f, 1.0f, 1.0f, 0xB80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0x80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0xB80, GAME_SCREEN_HEIGHT}},
        {0x392B92A6, 0x00000000, 0x08480000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x70, 0x10A},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08800000},
    },
    {
        {{{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f},
         {{0xAA, 0xBE, 0xD2, 0}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x70, 0x10A},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x40, GAME_SCREEN_HEIGHT}},
        {0x37F403C5, 0x00000000, 0x08800000},
    },
};
static void *gStadiumViewLights[VIEWER_LIGHT_COUNT] = {NULL, NULL, NULL};
static s32 gEnvMapSize = 0x40;
static GXColor gStadiumViewClearColor = {0xFF, 0x80, 0x80, 0x00};
static u8 gPerfOverlayEnabled = 1;
static void (*gStadiumViewTools[7])(void) = {stadiumView_selectActor, stadiumView_editCollisionRay, stadiumView_editFog, stadiumView_selectActor, NULL, stadiumView_editPerfCounters, NULL};
static f32 gStadiumCamUp[4] = {0.0f, 1.0f, 0.0f, 0.0f};
// Cast: the third entry is a raw address, not a function.
static DrawCallbackNode gStadiumFogResetDraw[3] = {{0, stadiumView_resetFog}, {0, stadiumView_resetFog}, {0, (void (*)(DrawCallbackNode*))0xFFFFFF0A}};
static DrawCallbackNode gStadiumFogDraw[2] = {{0, stadiumView_applyFog}, {0, stadiumView_applyFog}};
static DrawCallbackNode gPerfMetricsDraw[2] = {{0, stadiumView_readPerfMetrics}, {0, stadiumView_readPerfMetrics}};
static GXCullMode gStadiumCullMode = GX_CULL_BACK;
static u8 gHiddenActorsReset = HIDDEN_ACTORS_RESET_SHOW_ALL;
static s32 gStadiumCount = NUM_STADIUMS;
static u32 StadiumFiles_stadiumViewer[] = {
    ASSET_STADIUM_MARIO_STADIUM,
    ASSET_STADIUM_MARIO_STADIUM_MINIGAME,
    ASSET_STADIUM_MARIO_STADIUM_PRACTICE,
    ASSET_STADIUM_BOWSERS_CASTLE,
    ASSET_STADIUM_BOWSERS_CASTLE_MINIGAME,
    ASSET_STADIUM_BOWSERS_CASTLE_PRACTICE,
    ASSET_STADIUM_WARIO_PALACE,
    ASSET_STADIUM_WARIO_PALACE,
    ASSET_STADIUM_WARIO_PALACE,
    ASSET_STADIUM_YOSHI_PARK,
    ASSET_STADIUM_YOSHI_PARK_MINIGAME,
    ASSET_STADIUM_YOSHI_PARK,
    ASSET_STADIUM_PEACH_GARDEN,
    ASSET_STADIUM_PEACH_GARDEN_MINIGAME,
#if VERSION >= VERSION_JP
    ASSET_STADIUM_PEACH_GARDEN,
#else // practice in the demos has the minigames' file
    ASSET_STADIUM_PEACH_GARDEN_MINIGAME,
#endif
    ASSET_STADIUM_DK_JUNGLE,
    ASSET_STADIUM_DK_JUNGLE,
    ASSET_STADIUM_DK_JUNGLE,
    ASSET_STADIUM_TOY_FIELD,
    ASSET_STADIUM_TOY_FIELD,
    ASSET_STADIUM_TOY_FIELD,
};
CHECK_ROWS(StadiumFiles_stadiumViewer, NUM_STADIUMS * STADIUM_VARIANT_COUNT * 4);
static u8 gEnvMapMaxLevel = 3;
static f32 gEnvMapLevelScale[4] = {0.0625f, 0.25f, 0.5f, 1.0f};
static f32 gEnvMapLodBias = 2.0f;
static s32 gEnvMapMinFilter = GX_LIN_MIP_LIN;
static Vec gEnvMapViewDir = {0.0f, 0.0f, -1.0f};
static Vec gEnvMapWindowViewDir = {0.0f, 0.0f, -1.0f};
static f32 lbl_1_data_A54[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
static u8 lbl_1_data_A6C = 1;
static u8 gEnvMapIndSigned = 1;
static f32 gEnvMapIndMtxScale = 1.0f;
static f32 gEnvMapIndMtx[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};


// .text:0x000085A8 size:0x7C
void stadiumView_selectActor(void) {
    u16 buttons = g_PadInput[0].rep;

    if (buttons & INPUT_BUTTON_LEFT) {
        gStadiumView.selected--;
        if (gStadiumView.selected < -1) {
            gStadiumView.selected = gStadiumView.actorCount - 1;
        }
    } else if (buttons & INPUT_BUTTON_RIGHT) {
        gStadiumView.selected++;
        if (gStadiumView.selected >= gStadiumView.actorCount) {
            gStadiumView.selected = -1;
        }
    }
}

// .text:0x00008368 size:0x240
void stadiumView_editCollisionRay(void) {
    u16 buttons = g_PadInput[0].rep;
    u16 pressed;

    if (buttons & INPUT_BUTTON_LEFT) {
        gStadiumView.selected--;
        if (gStadiumView.selected < -1) {
            gStadiumView.selected = gStadiumView.boxCount - 1;
        }
    } else if (buttons & INPUT_BUTTON_RIGHT) {
        gStadiumView.selected++;
        if (gStadiumView.selected >= gStadiumView.boxCount) {
            gStadiumView.selected = -1;
        }
    } else {
        pressed = g_PadInput[0].trg;
        if (pressed & INPUT_BUTTON_X) {
            gStadiumView.showBoxes ^= 1;
        } else if (pressed & INPUT_BUTTON_A) {
            gStadiumView.showCollision ^= 1;
        }
    }

    gCollisionRay[0].x += (f32)g_PadInput[0].stickX / 128.0f;
    gCollisionRay[0].z += (f32)g_PadInput[0].stickY / 128.0f;
    gCollisionRay[1].x += (f32)g_PadInput[0].substickX / 128.0f;
    gCollisionRay[1].z += (f32)g_PadInput[0].substickY / 128.0f;

    if (!(g_PadInput[0].hold & INPUT_BUTTON_A)) {
        gCollisionRay[0].y -= (f32)g_PadInput[0].triggerR / 1024.0f;
        gCollisionRay[0].y += (f32)g_PadInput[0].triggerL / 1024.0f;
    } else {
        gCollisionRay[1].y -= (f32)g_PadInput[0].triggerR / 1024.0f;
        gCollisionRay[1].y += (f32)g_PadInput[0].triggerL / 1024.0f;
    }
}

// .text:0x00007FF8 size:0x370
void stadiumView_editFog(void) {
    switch (g_PadInput[0].rep) {
        case INPUT_BUTTON_UP:
            if (--gStadiumView.fogCursor < 0) {
                gStadiumView.fogCursor = FOG_ROW_COUNT - 1;
            }
            break;
        case INPUT_BUTTON_DOWN:
            if (++gStadiumView.fogCursor >= FOG_ROW_COUNT) {
                gStadiumView.fogCursor = 0;
            }
            break;
        case INPUT_BUTTON_LEFT:
            switch (gStadiumView.fogCursor) {
                case FOG_ROW_TYPE: {
                    u8 v = --gStadiumFog->color.a;
                    switch (v) {
                        case 0xff:
                            gStadiumFog->color.a = GX_FOG_REVERSEXP2;
                            break;
                        case 3:
                            gStadiumFog->color.a = GX_FOG_LINEAR;
                            break;
                        case 1:
                            gStadiumFog->color.a = GX_FOG_NONE;
                            break;
                    }
                    break;
                }
                case FOG_ROW_RED:
                    gStadiumFog->color.r--;
                    break;
                case FOG_ROW_GREEN:
                    gStadiumFog->color.g--;
                    break;
                case FOG_ROW_BLUE:
                    gStadiumFog->color.b--;
                    break;
                case FOG_ROW_NEAR:
                    if (--gStadiumFog->nearZ < 0.0f) {
                        gStadiumFog->nearZ = 0.0f;
                    }
                    break;
                case FOG_ROW_FAR:
                    if (--gStadiumFog->farZ < 0.0f) {
                        gStadiumFog->farZ = 0.0f;
                    }
                    break;
            }
            break;
        case INPUT_BUTTON_RIGHT:
            switch (gStadiumView.fogCursor) {
                case FOG_ROW_TYPE: {
                    u8 v = ++gStadiumFog->color.a;
                    switch (v) {
                        case 1:
                            gStadiumFog->color.a = GX_FOG_LINEAR;
                            break;
                        case 3:
                            gStadiumFog->color.a = GX_FOG_EXPONENT;
                            break;
                        case 8:
                            gStadiumFog->color.a = GX_FOG_NONE;
                            break;
                    }
                    break;
                }
                case FOG_ROW_RED:
                    gStadiumFog->color.r++;
                    break;
                case FOG_ROW_GREEN:
                    gStadiumFog->color.g++;
                    break;
                case FOG_ROW_BLUE:
                    gStadiumFog->color.b++;
                    break;
                case FOG_ROW_NEAR:
                    if (++gStadiumFog->nearZ > 512.0f) {
                        gStadiumFog->nearZ = 512.0f;
                    }
                    break;
                case FOG_ROW_FAR:
                    if (++gStadiumFog->farZ > 512.0f) {
                        gStadiumFog->farZ = 512.0f;
                    }
                    break;
            }
            break;
    }
}

// .text:0x00007EF8 size:0x100
void stadiumView_editPerfCounters(void) {
    u16 rep = g_PadInput[0].rep;

    switch (rep) {
        case INPUT_BUTTON_DOWN:
        case INPUT_BUTTON_UP:
            gPerfCounterSel = !gPerfCounterSel;
            break;
        case INPUT_BUTTON_LEFT:
            setGXPerfCounter(gPerfCounterSel, getGXPerfCounter(gPerfCounterSel) - 1);
            break;
        case INPUT_BUTTON_RIGHT:
            setGXPerfCounter(gPerfCounterSel, getGXPerfCounter(gPerfCounterSel) + 1);
            break;
        case INPUT_BUTTON_A:
            gPerfOverlayEnabled = !gPerfOverlayEnabled;
            if (gPerfOverlayEnabled) {
                setGXPerfOverlayEnabled(0x3f);
            } else {
                setGXPerfOverlayEnabled(0);
            }
            break;
    }
}

// .text:0x00007E04 size:0xF4
void stadiumView_setProjection(f32 zoom) {
    Mtx44 frustum;
    f32 inv = 1.0f / zoom;

    C_MTXFrustum(frustum, -0.175f * inv, 0.175f * inv, 0.25f * inv, -0.25f * inv, 1.0f, 512.0f);
    GXSetProjection(frustum, GX_PERSPECTIVE);
    setCullFrustum(0, UI_VIEW_BOTTOM * inv, UI_VIEW_TOP * inv, -320.0f * inv, 320.0f * inv, -512.0f, -1.0f, 1280.0f);
}

// .text:0x00007960 size:0x4A4
void stadiumView_updateCamera(void) {
    Mtx rotX;
    Mtx rotY;
    Mtx combined;
    Mtx44 frustum;
    Vec vec;
    Vec templatePt = {0.0f, 0.0f, 100.0f};
    f32 cosY;
    f32 inv;
    f32 sinY;

    gStadiumView.pitch -= g_PadInput[0].substickY * 2;
    gStadiumView.yaw += g_PadInput[0].substickX * 2;
    gStadiumView.strafe = (f32)g_PadInput[0].stickX / -128.0f;
    gStadiumView.forward = (f32)g_PadInput[0].stickY / 128.0f;

    if (g_PadInput[0].hold & INPUT_TRIGGER_Z) {
        gStadiumView.zoom -= (f32)g_PadInput[0].triggerL / 4096.0f;
        gStadiumView.zoom += (f32)g_PadInput[0].triggerR / 4096.0f;
    } else {
        gStadiumView.eye.y -= (f32)g_PadInput[0].triggerR / 1024.0f;
        gStadiumView.eye.y += (f32)g_PadInput[0].triggerL / 1024.0f;
    }

    vec.x = (f32)gStadiumView.pitch;
    vec.y = (f32)gStadiumView.yaw;
    vec.z = 0.0f;
    PSVECScale(&vec, 0.0000958738f, &vec);
    PSMTXRotRad(rotX, 'X', vec.x);
    PSMTXRotRad(rotY, 'Y', vec.y);
    sinY = rotY[0][2];
    cosY = rotY[0][0];
    PSMTXConcat(rotY, rotX, combined);
    PSMTXMultVec(combined, &templatePt, &gStadiumView.target);

    gStadiumView.eye.x += gStadiumView.forward * sinY - gStadiumView.strafe * cosY;
    gStadiumView.eye.z += gStadiumView.forward * cosY + gStadiumView.strafe * sinY;
    gStadiumView.target.x += gStadiumView.eye.x;
    gStadiumView.target.y += gStadiumView.eye.y;
    gStadiumView.target.z += gStadiumView.eye.z;
    makeLookAtMatrix(gStadiumView.view, &gStadiumView.eye, (Vec *)gStadiumCamUp,
                     &gStadiumView.target);

    inv = gStadiumView.zoom;
    inv = 1.0f / inv;
    C_MTXFrustum(frustum, -0.175f * inv, 0.175f * inv, 0.25f * inv, -0.25f * inv, 1.0f, 512.0f);
    GXSetProjection(frustum, GX_PERSPECTIVE);
    setCullFrustum(0, UI_VIEW_BOTTOM * inv, UI_VIEW_TOP * inv, -320.0f * inv, 320.0f * inv, -512.0f, -1.0f, 1280.0f);

    stadiumView_transformLights(gStadiumView.view);
    applyYScale14Over15(gStadiumView.view, gStadiumView.view);

    if (gEnvMapEnabled) {
        DOSetEnvMapOffset(3, (f32)(0xFFFF - gStadiumView.yaw) / 32768.0f,
                          (f32)(s16)gStadiumView.pitch / 32768.0f);
    } else {
        DOSetEnvMapOffset(3, 0.0f, 0.0f);
                          }
}

// .text:0x000078E4 size:0x7C
void stadiumView_resetFog(DrawCallbackNode* node) {
    GXSetCopyClear(gStadiumViewClearColor, 0xffffff);
    if (gStadiumCullNone) {
        GXSetCullMode(GX_CULL_NONE);
    } else {
        GXSetCullMode(GX_CULL_BACK);
    }
    SetFogNoneAgain();
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
}

// .text:0x0000786C size:0x78
void stadiumView_applyFog(DrawCallbackNode* node) {
    selectGXPerfCounters();
    GXSetCopyClear(gStadiumViewClearColor, 0xffffff);
    SetFog(gStadiumFog->color.a, gStadiumFog->nearZ, gStadiumFog->farZ, 1.0f, 512.0f, gStadiumFog->color);
}

// .text:0x00007848 size:0x24
void stadiumView_readPerfMetrics(DrawCallbackNode* node) {
    readGXPerfMetrics();
    drawGXPerfOverlay();
}

// .text:0x000077EC size:0x5C
void stadiumView_drawStadium(StadiumDrawNode *node) {
    GXSetCullMode(gStadiumCullMode);
    stadiumView_drawActors(node, VIEWER_LIGHT_COUNT, gStadiumViewLights[0], gStadiumViewLights[1], gStadiumViewLights[2]);
}

// The corners of the object's box.
static inline void getBoxCorners(struct DODisplayObj *obj, Vec *box) {
    box[0].x = obj->maxX;
    box[0].y = obj->maxY;
    box[0].z = obj->minZ;
    box[1].x = obj->minX;
    box[1].y = obj->maxY;
    box[1].z = obj->minZ;
    box[2].x = obj->minX;
    box[2].y = obj->maxY;
    box[2].z = obj->maxZ;
    box[3].x = obj->maxX;
    box[3].y = obj->maxY;
    box[3].z = obj->maxZ;
    box[4].x = obj->maxX;
    box[4].y = obj->minY;
    box[4].z = obj->minZ;
    box[5].x = obj->minX;
    box[5].y = obj->minY;
    box[5].z = obj->minZ;
    box[6].x = obj->minX;
    box[6].y = obj->minY;
    box[6].z = obj->maxZ;
    box[7].x = obj->maxX;
    box[7].y = obj->minY;
    box[7].z = obj->maxZ;
}

// .text:0x000073B8 size:0x434
// node keeps its void * and the casts: a typed parameter changes the register allocation.
void stadiumView_drawActors(void *node, u8 lightCount, ...) {
    Mtx concat;
    Vec box[8];
    s32 i;
    s32 end;
    s16 sel;
    struct DODisplayObj *geo;
    u16 key;
    ActorLayoutFile *set;
    DODisplayDataPtr palette;

    set = ((StadiumDrawNode *)node)->model;
    palette = (DODisplayDataPtr)set->header.geoPaletteName; // a pointer after haveActLayoutPointToGeoHeader
    if (gHiddenActorsReset == HIDDEN_ACTORS_RESET_SHOW_ALL) {
        memset(gHiddenActors, 0, sizeof(gHiddenActors));
        gHiddenActorsReset = HIDDEN_ACTORS_RESET_NONE;
    } else if (gHiddenActorsReset == HIDDEN_ACTORS_RESET_HIDE_ALL) {
        memset(gHiddenActors, 1, sizeof(gHiddenActors));
        gHiddenActorsReset = HIDDEN_ACTORS_RESET_NONE;
    }

    end = set->header.totalBones;
    sel = gStadiumView.selected;
    gStadiumView.visibleCount = 0;
    if (sel < 0) {
        i = 0;
    } else {
        i = sel;
        end = sel + 1;
    }

    for (; i < end; i++) {
        if (gHiddenActors[i] != 0) {
            continue;
        }
        key = set->bones[i].geoFileID;
        if (key == 0xFFFF) {
            continue;
        }

        if (set->bones[i].drawFlags & ACT_BONE_Z_ALWAYS) {
            GXSetZMode(GX_FALSE, GX_ALWAYS, GX_TRUE);
        } else {
            GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
        }
        switch (set->bones[i].drawFlags & ACT_BONE_BLEND_MASK) {
            case ACT_BONE_BLEND_ADD:
                GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
                break;
            case ACT_BONE_BLEND_MULTIPLY:
                GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCOL, GX_BL_ZERO, GX_LO_CLEAR);
                break;
            default:
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
                break;
        }

        geo = (struct DODisplayObj *)palette->descriptorArray[key].layout;
        CTRLBuildMatrix(set->bones[i].orientationCtrl, geo->worldMatrix);
        PSMTXConcat(((StadiumDrawNode *)node)->worldMtx, geo->worldMatrix, geo->worldMatrix);
        PSMTXConcat(((StadiumDrawNode *)node)->view, geo->worldMatrix, concat);

        getBoxCorners(geo, box);

        if (checkObjectVisibility(0, box, concat)) {
            va_list args;
            gStadiumView.visibleCount++;
            va_start(args, lightCount);
            DOVARender(geo, ((StadiumDrawNode *)node)->view, lightCount, &args);
        }
    }

    if (gShowStadiumNormals != 0) {
        sel = gStadiumView.selected;
        end = set->header.totalBones;
        if (sel < 0) {
            i = 0;
        } else {
            i = sel;
            end = sel + 1;
        }

        for (; i < end; i++) {
            if (gHiddenActors[i] != 0) {
                continue;
            }
            key = set->bones[i].geoFileID;
            if (key == 0xFFFF) {
                continue;
            }

            geo = (struct DODisplayObj *)palette->descriptorArray[key].layout;
            CTRLBuildMatrix(set->bones[i].orientationCtrl, geo->worldMatrix);
            PSMTXConcat(((StadiumDrawNode *)node)->worldMtx, geo->worldMatrix, geo->worldMatrix);
            PSMTXConcat(((StadiumDrawNode *)node)->view, geo->worldMatrix, concat);

            getBoxCorners(geo, box);

            if (checkObjectVisibility(0, box, concat)) {
                stadiumView_drawNormals(geo, ((StadiumDrawNode *)node)->view);
            }
        }
    }
}

// .text:0x00007280 size:0x138
void stadiumView_queueDraw(void) {
    StadiumDrawNode *node = &gStadiumView.nodes[drawBufferIndex];
    StadiumDrawNode *node2;

    PSMTXCopy(gStadiumView.view, node->view);
    addDrawCallback(0, &gPerfMetricsDraw[drawBufferIndex]);
    addDrawCallback(0, (DrawCallbackNode *)node);
    addDrawCallback(0, &gStadiumFogDraw[drawBufferIndex]);

    node2 = &gStadiumView.backdropNodes[drawBufferIndex];
    PSMTXRotRad(node2->worldMtx, 'Y', 0.0000958738f * (f32)gStadiumView.angle);
    PSMTXCopy(gStadiumView.view, node2->view);
    addDrawCallback(0, (DrawCallbackNode *)node2);
    addDrawCallback(0, &gStadiumFogResetDraw[drawBufferIndex]);
}

// .text:0x0000717C size:0x104
void stadiumView_relocateStadium(StadiumFile *file) {
    void *geo;
    u8 *tex;
    ActorLayoutFile *set;

    set = (ActorLayoutFile *)((u8 *)file + file->layout);
    geo = (u8 *)file + file->geometry;
    tex = (u8 *)file + file->textures;

    stadiumView_relocateCollision((DbgOffsetTable *)((u8 *)file + file->collision));
    AdjustActorPointers(set);
    AdjustGEOPalettePointers(geo);
    convertTextureHeader(tex);
    gStadiumView.texHeader = tex + 4;
    UpdateTexturePalettePointers(geo, tex);
    haveActLayoutPointToGeoHeader(set, geo);
    gStadiumView.actorCount = set->header.totalBones;
    gStadiumView.nodes[1].model = set;
    gStadiumView.nodes[0].model = set;

    set = (ActorLayoutFile *)((u8 *)file + file->backdropLayout);
    geo = (u8 *)file + file->backdropGeometry;
    AdjustActorPointers(set);
    AdjustGEOPalettePointers(geo);
    UpdateTexturePalettePointers(geo, tex);
    haveActLayoutPointToGeoHeader(set, geo);
    gStadiumView.backdropNodes[1].model = set;
    gStadiumView.backdropNodes[0].model = set;
}

// .text:0x00006E14 size:0x368
void stadiumView_update(void) {
    u16 buttons;

    stadiumView_updateCamera();

    if (gStadiumView.showCollision == 0) {
        stadiumView_queueDraw();
    } else {
        collisionView_queueDraw();
    }

    buttons = g_PadInput[0].trg;
    if (buttons & INPUT_BUTTON_MENU) {
        SetFogNoneAgain();
        currentDrawingItem->func = stadiumView_init;
    } else if (buttons & INPUT_BUTTON_B) {
        gStadiumView.toolRunning = 0;
        gStadiumView.showCollision = 0;
        gStadiumView.menuOpen ^= 1;
        gStadiumView.selected = -1;
    }

    if (gStadiumView.menuOpen != 0) {
        switch (g_PadInput[0].rep) {
            case INPUT_BUTTON_UP:
                if (--gStadiumView.tool < 0) {
                    gStadiumView.tool = STADIUM_TOOL_COUNT - 1;
                }
                break;
            case INPUT_BUTTON_DOWN:
                if (++gStadiumView.tool >= STADIUM_TOOL_COUNT) {
                    gStadiumView.tool = 0;
                }
                break;
            case INPUT_BUTTON_A:
                switch (gStadiumView.tool) {
                    case STADIUM_TOOL_SELECT_ACTOR:
                        gStadiumView.toolRunning = 1;
                        gStadiumView.menuOpen = 0;
                        break;
                    case STADIUM_TOOL_COLLISION:
                        gStadiumView.selected = -1;
                        gStadiumView.toolRunning = 1;
                        gStadiumView.menuOpen = 0;
                        break;
                    case STADIUM_TOOL_FOG:
                        gStadiumView.toolRunning = 1;
                        gStadiumView.menuOpen = 0;
                        break;
                    case STADIUM_TOOL_SELECT_ACTOR_2:
                        gStadiumView.toolRunning = 1;
                        gStadiumView.menuOpen = 0;
                        break;
                    case STADIUM_TOOL_UNUSED_TOGGLE:
                        gStadiumView._234 ^= 1;
                        break;
                    case STADIUM_TOOL_PERF_COUNTERS:
                        gStadiumView.toolRunning = 1;
                        gStadiumView.menuOpen = 0;
                        break;
                    case STADIUM_TOOL_ENV_MAP:
                        gEnvMapEnabled ^= 1;
                        break;
                    case STADIUM_TOOL_NORMALS:
                        gShowStadiumNormals ^= 1;
                        break;
                }
                break;
        }
    }

    if (gStadiumView.toolRunning != 0) {
        gStadiumViewTools[gStadiumView.tool]();
    }

    if (gEnvMapEnabled) {
        DOSetTevStageCallback(stadiumView_setupEnvMapTev);
    } else {
        DOSetTevStageCallback(NULL);
    }
}

// desc is a file descriptor of ARAMTransfer.
static inline u32 getFileSize(u32 *desc) {
    return desc[1] & 0x0FFFFFFF;
}

// .text:0x00006848 size:0x5CC
void stadiumView_selectStadium(void) {
    StadiumViewScene *item = (StadiumViewScene *)currentDrawingItem;

    switch (item->state) {
        case STADIUM_SELECT_INIT:
            setLITLightPtr(NULL);
            stadiumView_initEnvMapTexture(&gEnvMapTexObj, gEnvMapTexture, gEnvMapSize, gEnvMapSize);
            DOSetTevStageCallback(stadiumView_setupEnvMapTev);

            LITAlloc(&gStadiumViewLights[0]);
            LITAlloc(&gStadiumViewLights[1]);
            LITAlloc(&gStadiumViewLights[2]);

            {
                GXColor colors[3] = {{0xFF, 0x00, 0x00, 0xFF}, {0x00, 0x00, 0xFF, 0xFF}, {0x00, 0xFF, 0x00, 0xFF}};

                LITInitAttn(gStadiumViewLights[0], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
                LITInitPos(gStadiumViewLights[0], 10000.0f, -200.0f, 0.0f);
                LITInitDir(gStadiumViewLights[0], 0.0f, 0.0f, 0.0f);
                LITInitColor(gStadiumViewLights[0], colors[0]);

                LITInitAttn(gStadiumViewLights[1], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
                LITInitPos(gStadiumViewLights[1], 0.0f, -200.0f, 10000.0f);
                LITInitDir(gStadiumViewLights[1], 0.0f, 0.0f, 0.0f);
                LITInitColor(gStadiumViewLights[1], colors[1]);

                LITInitAttn(gStadiumViewLights[2], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
                LITInitPos(gStadiumViewLights[2], 10000.0f, -200.0f, 10000.0f);
                LITInitDir(gStadiumViewLights[2], 0.0f, 0.0f, 0.0f);
                LITInitColor(gStadiumViewLights[2], colors[2]);
            }

            item->state = STADIUM_SELECT_BROWSE;
        /* fallthrough */
        case STADIUM_SELECT_BROWSE:
            switch (g_PadInput[0].rep) {
                case INPUT_BUTTON_UP:
                    if (--gStadiumView.stadium < 0) {
                        gStadiumView.stadium = gStadiumCount - 1;
                    }
                    break;
                case INPUT_BUTTON_DOWN:
                    if (++gStadiumView.stadium >= gStadiumCount) {
                        gStadiumView.stadium = 0;
                    }
                    break;
                case INPUT_BUTTON_B:
                    if (++gStadiumView.variant > STADIUM_VARIANT_COUNT - 1) {
                        gStadiumView.variant = 0;
                    }
                    break;
                case INPUT_BUTTON_A:
                    item->state = STADIUM_SELECT_START_LOAD;
                    break;
                case INPUT_BUTTON_START:
                    DOSetTevStageCallback(NULL);
                    item->parent->state = SCENE_STATE_DONE;
                    break;
            }
            break;

        case STADIUM_SELECT_START_LOAD:
            item->index = gStadiumView.stadium * STADIUM_VARIANT_COUNT + gStadiumView.variant;
            item->file = ARAMTransfer(&StadiumFiles_stadiumViewer[item->index * 4], 0, DISK_LOAD_DECOMPRESS, 0);
            item->state = STADIUM_SELECT_WAIT_LOAD;
            gStadiumFog = &gStadiumFogParams[gStadiumView.stadium].fog[gStadiumView.variant];
            break;

        case STADIUM_SELECT_WAIT_LOAD:
            if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
                break;
            }
            stadiumView_relocateStadium(item->file);
            DCFlushRangeNoSync(item->file, getFileSize(&StadiumFiles_stadiumViewer[item->index * 4]));
            currentDrawingItem->func = stadiumView_update;
            break;
    }
}

// .text:0x000066C4 size:0x184
void stadiumView_init(void) {
    DrawingSceneStruct *item = currentDrawingItem;
    StadiumView *state;
    s32 stadium;
    s32 variant;

    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    item->state = 0;

    state = &gStadiumView;
    stadium = state->stadium;
    variant = state->variant;
    memset(state, 0, 0x240);
    state->stadium = stadium;
    state->variant = variant;

    gStadiumView.dlBuf = _OSAllocFromHeap(0x20, 0x80000);
    gStadiumView.eye.y = -6.0f;
    gStadiumView.eye.z = -10.666667f;
    gStadiumView.pitch = -0xc94;
    gStadiumView.zoom = 0.63f;
    gStadiumView.selected = -1;
    gStadiumView._234 = 0;
    PSMTXIdentity(gStadiumView.nodes[0].worldMtx);

    gStadiumView.nodes[0].draw = stadiumView_drawStadium;
    gStadiumView.nodes[1] = gStadiumView.nodes[0];
    // Cast: ACTDrawLayout takes its own view of StadiumDrawNode.
    gStadiumView.backdropNodes[0].draw = (void (*)(StadiumDrawNode *))ACTDrawLayout;
    gStadiumView.backdropNodes[1] = gStadiumView.backdropNodes[0];

    currentDrawingItem->func = stadiumView_selectStadium;
}

// .text:0x00006578 size:0x14C
void stadiumView_initEnvMapTexture(GXTexObj *texObj, void *texels, s32 w, s32 h) {
    s32 minFilter;
    s32 levelW = w;
    s32 levelH = h;
    s32 offset = 0;
    s32 i;

    if (gEnvMapMaxLevel == 0) {
        w /= 4;
        h /= 4;
        stadiumView_fillEnvMap(texels, w, h, 1.0f);
        minFilter = GX_LINEAR;
    } else {
        for (i = 0; i <= gEnvMapMaxLevel; i++) {
            stadiumView_fillEnvMap((u8 *)texels + offset * 2, levelW, levelH, gEnvMapLevelScale[i]);
            offset += levelW * levelH;
            levelW /= 2;
            levelH /= 2;
        }
        minFilter = gEnvMapMinFilter;
    }

    GXInitTexObj(texObj, texels, (u16)w, (u16)h, GX_TF_IA8, GX_REPEAT, GX_REPEAT, gEnvMapMaxLevel);
    GXInitTexObjLOD(texObj, minFilter, GX_LINEAR, 0.0f, (f32)gEnvMapMaxLevel, gEnvMapLodBias, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

// .text:0x00006050 size:0x528
void stadiumView_fillEnvMap(void *texels, s32 width, s32 height, f32 angleScale) {
    u16 *buf = (u16 *)texels;
    s32 w = width;
    s32 h = height;
    s32 y;
    s32 x;
    f32 ny2;
    f32 uAngle;
    f32 nx;
    f32 ny;
    f32 nxUv;
    f32 nyUv;
    f32 vAngle;
    f32 d;

    memset(texels, 0, w * 2 * h);

    for (y = 0; y < h; y++) {
        ny = 2.0f * ((f32)y / (f32)h - 0.5f);
        nyUv = ny / 2 + 0.5f;
        ny2 = ny * ny;

        for (x = 0; x < w; x++) {
            Vec vec;
            Vec xz;
            Vec cross;

            nx = 2.0f * ((f32)x / (f32)w - 0.5f);
            nxUv = nx / 2 + 0.5f;

            if (y == h / 2) {
                d = 1.0f - nx * nx;
            } else {
                d = (1.0f - nx * nx) - ny2;
            }

            if (d < 0.0f) {
                vec.x = nx;
                vec.y = ny;
                vec.z = 0.0f;
                PSVECNormalize(&vec, &vec);
            } else {
                vec.z = -sqrt(d);
                vec.x = nx;
                vec.y = ny;
            }

            if (angleScale != 1.0f) {
                PSVECCrossProduct(&gEnvMapViewDir, &vec, &cross);
                if (PSVECMag(&cross)) {
                    f32 half;
                    f32 s;
                    f32 c;
                    Quaternion quat;
                    Mtx mtx;

                    PSVECNormalize(&cross, &cross);
                    half = (f32)acos(PSVECDotProduct(&gEnvMapViewDir, &vec));
                    half = half * angleScale / 2;
                    s = sin(half);
                    c = cos(half);
                    quat.x = cross.x * s;
                    quat.y = cross.y * s;
                    quat.z = cross.z * s;
                    quat.w = c;
                    PSMTXQuat(mtx, &quat);
                    PSMTXMultVec(mtx, &gEnvMapViewDir, &vec);
                }
            }

            xz.x = vec.x;
            xz.y = 0.0f;
            xz.z = vec.z;

            if (!PSVECMag(&xz)) {
                vAngle = 0.0f;
                uAngle = vAngle;
            } else {
                PSVECNormalize(&xz, &xz);
                if (ny == 0.0f) {
                    uAngle = 0.5f;
                } else {
                    uAngle = acos(PSVECDotProduct(&xz, &vec));
                    PSVECCrossProduct(&xz, &vec, &cross);
                    if (!PSVECMag(&cross)) {
                        uAngle = 0.0f;
                    } else if (cross.x < 0.0f) {
                        uAngle = -uAngle;
                    }
                    uAngle /= 3.1415927f;
                    uAngle += 0.5f;
                }
                if (nx == 0.0f) {
                    vAngle = 0.5f;
                } else {
                    vAngle = acos(PSVECDotProduct(&gEnvMapViewDir, &xz));
                    PSVECCrossProduct(&gEnvMapViewDir, &xz, &cross);
                    if (!PSVECMag(&cross)) {
                        vAngle = 0.0f;
                    } else if (cross.y > 0.0f) {
                        vAngle = -vAngle;
                    }
                    vAngle /= 3.1415927f;
                    vAngle += 0.5f;
                }
                vAngle -= nxUv;
                uAngle -= nyUv;
            }

            buf[((x / 4) << 4) + (y / 4) * w * 4 + (y % 4) * 4 + x % 4] =
                ((u8)(s32)(128.0f * vAngle + 128.0f) << 8) | (u8)(s32)(128.0f * uAngle + 128.0f);
        }
    }

    DCFlushRange(texels, w * 2 * h);
}

// .text:0x00005AC0 size:0x590
void stadiumView_fillEnvMapWindow(void *texels, s32 width, s32 height, f32 angleScale) {
    u16 *buf = (u16 *)texels;
    s32 w = width;
    s32 h = height;
    s32 yBand;
    s32 halfH;
    u8 band;
    s32 y;
    s32 x;
    f32 uAngle;
    f32 vAngle;
    f32 nx;
    f32 ny;
    f32 nxUv;
    f32 nyUv;
    f32 d;

    memset(texels, 0, w * 2 * h);
    halfH = h / 2;

    for (y = 0; y < h; y++) {
        x = 0;
        ny = 2.0f * ((f32)y / (f32)h - 0.5f);
        nyUv = ny / 2 + 0.5f;
        yBand = (ny > 0.2f) & (ny < 0.8f);

        for (; x < w; x++) {
            Vec vec;
            Vec xz;
            Vec cross;

            nx = 2.0f * ((f32)x / (f32)w - 0.5f);
            nxUv = nx / 2 + 0.5f;
            band = (nx < 0.8f) & ((nx > 0.2f) & yBand);

            if (y == halfH) {
                d = 1.0f - nx * nx;
            } else {
                d = (1.0f - nx * nx) - ny * ny;
            }

            if (d < 0.0f) {
                vec.x = nx;
                vec.y = ny;
                vec.z = 0.0f;
                PSVECNormalize(&vec, &vec);
            } else {
                vec.z = -sqrt(d);
                vec.x = nx;
                vec.y = ny;
            }

            if (band && angleScale != 1.0f) {
                PSVECCrossProduct(&gEnvMapWindowViewDir, &vec, &cross);
                if (PSVECMag(&cross)) {
                    f32 c;
                    Quaternion quat;
                    Mtx mtx;

                    PSVECNormalize(&cross, &cross);
                    uAngle = (f32)acos(PSVECDotProduct(&gEnvMapWindowViewDir, &vec));
                    uAngle = uAngle * angleScale / 2;
                    vAngle = sin(uAngle);
                    c = cos(uAngle);
                    quat.x = cross.x * vAngle;
                    quat.y = cross.y * vAngle;
                    quat.z = cross.z * vAngle;
                    quat.w = c;
                    PSMTXQuat(mtx, &quat);
                    PSMTXMultVec(mtx, &gEnvMapWindowViewDir, &vec);
                }
            }

            xz.x = vec.x;
            xz.y = 0.0f;
            xz.z = vec.z;

            if (!PSVECMag(&xz)) {
                vAngle = 0.0f;
                uAngle = vAngle;
            } else {
                PSVECNormalize(&xz, &xz);
                if (ny == 0.0f) {
                    uAngle = 0.5f;
                } else {
                    uAngle = acos(PSVECDotProduct(&xz, &vec));
                    PSVECCrossProduct(&xz, &vec, &cross);
                    if (!PSVECMag(&cross)) {
                        uAngle = 0.0f;
                    } else if (cross.x < 0.0f) {
                        uAngle = -uAngle;
                    }
                    uAngle /= 3.1415927f;
                    uAngle += 0.5f;
                }
                if (nx == 0.0f) {
                    vAngle = 0.5f;
                } else {
                    vAngle = acos(PSVECDotProduct(&gEnvMapWindowViewDir, &xz));
                    PSVECCrossProduct(&gEnvMapWindowViewDir, &xz, &cross);
                    if (!PSVECMag(&cross)) {
                        vAngle = 0.0f;
                    } else if (cross.y > 0.0f) {
                        vAngle = -vAngle;
                    }
                    vAngle /= 3.1415927f;
                    vAngle += 0.5f;
                }
                vAngle -= nxUv;
                uAngle -= nyUv;
            }

            buf[((x / 4) << 4) + (y / 4) * w * 4 + (y % 4) * 4 + x % 4] =
                ((u8)(s32)(128.0f * vAngle + 128.0f) << 8) | (u8)(s32)(128.0f * uAngle + 128.0f);
        }
    }

    DCFlushRange(texels, w * 2 * h);
}

// .text:0x00005924 size:0x19C
// Live-range splitting off: each case's reassigned w must stay in w's own register.
#pragma push
#pragma opt_lifetimes off
s32 debugGetTiledTexelOffset(s32 w, s32 x, s32 y, s32 bpp, s32 flag) {
    switch (bpp) {
        case 4: {
            s32 row;
            s32 col;

            w = (y / 8) * w;
            row = y % 8;
            col = x / 8;
            x %= 8;
            w = (col << 5) + w * 8 + row * 8 + x;
            break;
        }
        case 8: {
            s32 row;
            s32 col;

            w = (y / 4) * w;
            row = y % 4;
            col = x / 8;
            x %= 8;
            w = (col << 5) + w * 4 + row * 8 + x;
            break;
        }
        case 0x10: {
            s32 row;
            s32 col;

            w = (y / 4) * w;
            row = y % 4;
            col = x / 4;
            x %= 4;
            w = (col << 4) + w * 4 + row * 4 + x;
            break;
        }
        case 0x20: {
            s32 row;
            s32 col;

            w = (y / 4) * w;
            row = y % 4;
            col = x / 8;
            x %= 4;
            w = (col << 4) + w * 4 + row * 8 + x;
            if (flag != 0) {
                w += 0x10;
            }
            break;
        }
    }
    return w;
}
#pragma pop

// .text:0x00005698 size:0x28C
void stadiumView_drawEnvMapPreview(void) {
    Mtx44 ortho;
    Mtx posMtx;

    C_MTXOrtho(ortho, 0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, -0.0f, -0.5f);
    GXSetProjection(ortho, GX_ORTHOGRAPHIC);
    PSMTXIdentity(posMtx);
    GXLoadPosMtxImm(posMtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 2);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXLoadTexObj(&gEnvMapTexObj, GX_TEXMAP0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(0.0f, 100.0f, 0.0f);
    GXTexCoord2u16(0, 0);
    GXPosition3f32(0.0f, 356.0f, 0.0f);
    GXTexCoord2u16(0, 4);
    GXPosition3f32(256.0f, 356.0f, 0.0f);
    GXTexCoord2u16(4, 4);
    GXPosition3f32(256.0f, 100.0f, 0.0f);
    GXTexCoord2u16(4, 0);
    GXSetNumIndStages(0);
    GXSetTevDirect(GX_TEVSTAGE0);
}

// .text:0x00005544 size:0x154
void stadiumView_setupEnvMapTev(GXTevStageID stage, int indStage, int indMtx, GXTexCoordID coord, GXTexMapID map) {
    u8 mode;

    GXLoadTexObj(&gEnvMapTexObj, map);
    mode = gEnvMapShowTexture;
    if (mode != 0) {
        if (mode & 2) {
            map--;
        }
        if (mode & 4) {
            coord--;
        }
        GXSetTevOrder(stage, coord, map, GX_COLOR_NULL);
        GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
        GXSetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    } else {
        GXSetNumIndStages(1);
        GXSetIndTexMtx(indMtx, gEnvMapIndMtx, (s8)gEnvMapIndMtxScale);
        GXSetIndTexOrder(indStage, coord, map);
        GXSetIndTexCoordScale(indStage, gEnvMapIndScaleS, gEnvMapIndScaleT);
        GXSetTevIndWarp(stage, indStage, gEnvMapIndSigned, gEnvMapIndReplace, indMtx);
    }
}

// .text:0x00005540 size:0x4
void fn_1_5540(void) {
    return;
}

// .text:0x000054E0 size:0x60
void stadiumView_transformLights(MtxPtr view) {
    s32 i;
    for (i = 0; i < VIEWER_LIGHT_COUNT; i++) {
        LITXForm(gStadiumViewLights[i], view);
    }
}

// .text:0x00004E98 size:0x648
void stadiumView_drawNormals(void *dispObj, MtxPtr view) {
    struct DODisplayObj *geo = dispObj;
    Mtx concat;
    s32 attrType[21];
    f32 vx, vy, vz;
    s32 nrmIdx;
    s32 posIdx;
    s32 vcount;
    s32 i;
    u32 consumed;
    u8 *stream;

    if (geo->lightingData == NULL || geo->positionData == NULL || geo->displayData == NULL) {
        return;
    }

    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    GXSetNumTexGens(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    PSMTXConcat(view, geo->worldMatrix, concat);
    GXLoadPosMtxImm(concat, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    for (i = 0; i < geo->displayData->numStateEntries; i++) {
        switch (geo->displayData->displayStateList[i].id) {
            case 0:
            case 1:
                break;
            case 2: {
                u32 flags;
                s32 j;
                s32 shift;

                memset(attrType, 0, sizeof(attrType));
                flags = geo->displayData->displayStateList[i].setting;
                for (j = GX_VA_POS, shift = 2; j < 21; j++, shift += 2) {
                    s32 v = (flags >> shift) & 3;
                    if (v != 0) {
                        attrType[j] = v;
                    }
                }
                break;
            }
            case 3:
                break;
        }

        stream = (u8 *)geo->displayData->displayStateList[i].primitiveList;
        if (stream != NULL) {

            consumed = 0;
            while (consumed < geo->displayData->displayStateList[i].listSize) {
                s32 handled = 0;

                switch (*stream) {
                    case GX_CMD_NOP:
                        handled = 1;
                        stream += 1;
                        consumed += 1;
                        break;
                    case GX_CMD_LOAD_BP_REG:
                        handled = 1;
                        stream += 5;
                        consumed += 5;
                        break;
                    case GX_CMD_LOAD_CP_REG:
                        handled = 1;
                        stream += 6;
                        consumed += 6;
                        break;
                    case GX_CMD_LOAD_XF_REG: {
                        // BUG: the count is at stream + 1; this reads the command byte too.
                        s32 adv = *(u16 *)stream * 4 + 5;
                        handled = 1;
                        stream += adv;
                        consumed += adv;
                        break;
                    }
                    case GX_CMD_LOAD_INDX_A:
                    case GX_CMD_LOAD_INDX_B:
                    case GX_CMD_LOAD_INDX_C:
                    case GX_CMD_LOAD_INDX_D:
                        // BUG: consumed is not advanced.
                        handled = 1;
                        stream += 5;
                        break;
                    case GX_CMD_CALL_DL:
                    case GX_CMD_INVL_VC:
                        handled = 1;
                        stream += 1;
                        consumed += 1;
                        break;
                    case GX_CMD_DRAW_QUADS:
                    case GX_CMD_DRAW_TRIANGLES:
                    case GX_CMD_DRAW_TRIANGLE_STRIP:
                    case GX_CMD_DRAW_TRIANGLE_FAN:
                    case GX_CMD_DRAW_LINES:
                    case GX_CMD_DRAW_LINE_STRIP:
                    case GX_CMD_DRAW_POINTS:
                        break;
                }

                if (handled == 0) {
                    vcount = *(u16 *)(stream + 1);

                    stream += 3;
                    consumed += 3;
                    GXBegin(GX_LINES, GX_VTXFMT0, vcount * 2);

                    while (vcount-- != 0) {
                        s32 k;
                        s32 attr;

                        for (k = 0, attr = GX_VA_POS; k < 12; k++, attr++) {
                            s32 t = attrType[attr];
                            if (t != 0) {
                                switch (attr) {
                                    case GX_VA_POS:
                                        switch (t) {
                                            case GX_DIRECT:
                                                break;
                                            case GX_INDEX8:
                                                posIdx = stream[0];
                                                break;
                                            case GX_INDEX16:
                                                posIdx = *(u16 *)stream;
                                                break;
                                        }
                                        break;
                                    case GX_VA_NRM:
                                        switch (t) {
                                            case GX_DIRECT:
                                                break;
                                            case GX_INDEX8:
                                                nrmIdx = stream[0];
                                                break;
                                            case GX_INDEX16:
                                                nrmIdx = *(u16 *)stream;
                                                break;
                                        }
                                        break;
                                }
                                switch (t) {
                                    case GX_INDEX8:
                                        stream += 1;
                                        consumed += 1;
                                        break;
                                    case GX_INDEX16:
                                        stream += 2;
                                        consumed += 2;
                                        break;
                                }
                            }
                        }

                        {
                            PositionData *positions = geo->positionData;
                            u8 format = positions->quantizeInfo;
                            u8 stride = positions->compCount;
                            f32 scale = 1 << (format & 0xf);

                            switch ((format >> 4) & 0xf) {
                                case GX_S16: {
                                    s16 *p = (s16 *)positions->positionArray;
                                    p += stride * posIdx;
                                    vx = p[0] / scale;
                                    vy = p[1] / scale;
                                    vz = p[2] / scale;
                                    break;
                                }
                            }
                        }
                        GXWGFifo.f32 = vx;
                        GXWGFifo.f32 = vy;
                        GXWGFifo.f32 = vz;
                        GXWGFifo.u32 = 0xff0000ff;

                        {
                            LightingData *normals = geo->lightingData;
                            u8 format = normals->quantizeInfo;
                            u8 stride = normals->compCount;
                            f32 scale = 1 << (format & 0xf);

                            switch ((format >> 4) & 0xf) {
                                case GX_S16: {
                                    s16 *p = (s16 *)normals->normalArray;
                                    p += stride * nrmIdx;
                                    vx += p[0] / scale;
                                    vy += p[1] / scale;
                                    vz += p[2] / scale;
                                    break;
                                }
                            }
                        }
                        GXWGFifo.f32 = vx;
                        GXWGFifo.f32 = vy;
                        GXWGFifo.f32 = vz;
                        GXWGFifo.u32 = 0xffff;
                    }
                }
            }
        }
    }
}
