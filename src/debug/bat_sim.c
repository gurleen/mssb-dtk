#define REP_HEADER_DATA_FN getRepHeaderData_rep7BF0
#include "debug/bat_sim.h"
#include "main/graphics/screen_size.h"
#define SQRT2_LINKAGE static
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "main/system/memory_stack.h"
#include "main/system/sub.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXPixel.h"
#include "Dolphin/GX/GXTev.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/mtx.h"
#include "stl/math.h"
#include "main/system/system_state.h"
#include "C3/control/frustum.h"
#include "main/system/controller_init.h"


/* In 1/100000ths, except simNum. The labels of gBatSimItems give the names. */
typedef struct BatSimParams {
    /* 0x00 */ s32 length;
    /* 0x04 */ s32 center;
    /* 0x08 */ s32 radius;
    /* 0x0C */ s32 mass;
    /* 0x10 */ s32 airDrag;
    /* 0x14 */ s32 firstPos; // start height
    /* 0x18 */ s32 firstRot; // degrees
    /* 0x1C */ s32 velX;
    /* 0x20 */ s32 velY;
    /* 0x24 */ s32 velZ;
    /* 0x28 */ s32 spinX;
    /* 0x2C */ s32 spinY;
    /* 0x30 */ s32 spinZ;
    /* 0x34 */ s32 simNum; // steps per frame
    /* 0x38 */ s8 mode; // BAT_SIM_*
    /* 0x39 */ s8 stepOnce;
} BatSimParams;

enum {
    BAT_SIM_RESET = 0,
    BAT_SIM_STEP = 1,
    BAT_SIM_RUN = 2
};

typedef struct BatSimScene {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ DrawingSceneStruct *prev;
    /* 0x08 */ DrawingSceneStruct *next;
    /* 0x0C */ DrawingSceneStruct *parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
    /* 0x14 */ u8 menuOpen;
    /* 0x15 */ s8 menuLevel; // index of gBatSimMenuLevels, -1 = leave
} BatSimScene;

static DbgCam gBatSimCamera;
static DebugMenu gBatSimMenu;
static RigidBody gBatSim;

static BatSimParams gBatSimParams = {
    150000, 50000, 6250, 12500, 5000, 500000, 2000000, 0, 0, 0, 0, 0, 0, 19,
    BAT_SIM_RESET, 0,
};

static RigidBodyTuning gBatSimEnvParams = {
    100000000, 100, 100, 980665, 100, 100, 1000, 314000, 0,
};

static f32 gBatCubePositions[24] = { -0.5f, -0.5f, -0.5f, 0.5f, -0.5f, -0.5f, 0.5f, 0.5f, -0.5f, -0.5f, 0.5f, -0.5f, -0.5f, -0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f };

static u32 gBatCubeColors[8] = { 0xFF0000FF, 0x00FF00FF, 0x0000FFFF, 0xFFFF00FF, 0xFF00FFFF, 0x00FFFFFF, 0, 0 };

static u8 gBatCubeDisplayList[0x40] __attribute__((aligned(32))) = { 0x80, 0x00, 0x18, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x01, 0x07, 0x01, 0x06, 0x01, 0x05, 0x01, 0x00, 0x02, 0x04, 0x02, 0x05, 0x02, 0x01, 0x02, 0x01, 0x03, 0x05, 0x03, 0x06, 0x03, 0x02, 0x03, 0x02, 0x04, 0x06, 0x04, 0x07, 0x04, 0x03, 0x04, 0x03, 0x05, 0x07, 0x05, 0x04, 0x05, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

static const char *gBatSimRootTitle = "MAIN MENU";

static const char *gBatSimModeLabels[3] = { "A:Sim Start X:Sim Step", "A:Sim Start X:SimStep B:Reset", "A:Sim Stop  B:Reset" };

static DebugMenuItem gBatSimRootItems[3] = {
        { 8, "BACK TO PREV MENU", 0, 0, { 0, 0, 0 }, NULL, INPUT_BUTTON_A, -1, batSim_menuSelect },
        { 8, "BAT MENU", 0, 0, { 0, 0, 0 }, NULL, INPUT_BUTTON_A, 1, batSim_menuSelect },
        { 0 },
};

static DebugMenuItem gBatSimItems[26] = {
        { 8, "MAIN MENU", 0, 0, { 0, 0, 0 }, NULL, INPUT_BUTTON_A, 0, batSim_menuSelect },
        { 8, NULL, 0, 0, { 0, 0, 0 }, NULL, INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_X, 0, batSim_toggleSimMode },
        { 0, "SIM NUM  ", 1, 100, { 1, 10, 20 }, &gBatSimParams.simNum },
        { 1, "LENGTH   ", 0, 1000000, { 1000, 100, 10000 }, &gBatSimParams.length },
        { 1, "CENTER   ", 0, 1000000, { 1000, 100, 10000 }, &gBatSimParams.center },
        { 1, "RADIUS   ", 0, 1000000, { 1000, 100, 10000 }, &gBatSimParams.radius },
        { 1, "MASS     ", 0, 1000000, { 1000, 100, 10000 }, &gBatSimParams.mass },
        { 1, "FIRST POS", -10000000, 10000000, { 1000, 100, 10000 }, &gBatSimParams.firstPos },
        { 1, "FIRST ROT", -18000000, 18000000, { 100000, 10000, 1000000 }, &gBatSimParams.firstRot },
        { 1, "VEL   X  ", -10000000, 10000000, { 100, 1000, 10000 }, &gBatSimParams.velX },
        { 1, "VEL   Y  ", -10000000, 10000000, { 100, 1000, 10000 }, &gBatSimParams.velY },
        { 1, "VEL   Z  ", -10000000, 10000000, { 100, 1000, 10000 }, &gBatSimParams.velZ },
        { 1, "OMEGA X  ", -10000000, 10000000, { 100, 1000, 10000 }, &gBatSimParams.spinX },
        { 1, "OMEGA Y  ", -10000000, 10000000, { 100, 1000, 10000 }, &gBatSimParams.spinY },
        { 1, "OMEGA Z  ", -10000000, 10000000, { 100, 1000, 10000 }, &gBatSimParams.spinZ },
        { 1, "AIR REG  ", -10000000, 10000000, { 10, 100, 1000 }, &gBatSimParams.airDrag },
        { 1, "ENV K    ", -100000000, 100000000, { 10000, 100000, 1000000 }, &gBatSimEnvParams.groundSpring },
        { 1, "ENV D    ", -100000000, 100000000, { 100, 1000, 10000 }, &gBatSimEnvParams.groundDamping },
        { 1, "ENV E    ", -100000000, 100000000, { 10, 100, 1000 }, &gBatSimEnvParams._08 },
        { 1, "ENV MK   ", 0, 100000000, { 1000, 10000, 100000 }, &gBatSimEnvParams.groundFriction },
        { 1, "ENV R CAP", 0, 100000000, { 1000, 10000, 100000 }, &gBatSimEnvParams.maxGroundForce },
        { 1, "ENV R CUT", 0, 100000000, { 10, 100, 1000 }, &gBatSimEnvParams.minGroundForce },
        { 1, "ENV M CUT", 0, 100000000, { 1000, 10000, 100000 }, &gBatSimEnvParams.minTorque },
        { 1, "ENV S CAP", 0, 100000000, { 100, 1000, 10000 }, &gBatSimEnvParams.maxDepth },
        { 1, "ENV O CAP", 0, 100000000, { 1000, 10000, 100000 }, &gBatSimEnvParams.maxSpin },
        { 0 },
};

static DebugMenuItem *gBatSimMenuLevels[2] = { &gBatSimRootItems[0], &gBatSimItems[0] };

static const Vec sZeroVec = { 0.0f, 0.0f, 0.0f };

// .text:0x00029A9C size:0x1C0
void batSim_init(void) {
    batSim_initBat(&gBatSim);
    dbgCam_init(&gBatSimCamera);

    gBatSimParams.mode = BAT_SIM_RESET;
    batSim_openMenu(&gBatSimMenu, 0, NULL);

    setCullFrustum(0, UI_VIEW_BOTTOM, UI_VIEW_TOP, -320.0f, 320.0f, -512.0f, -1.0f, 1280.0f);

    currentDrawingItem->func = batSim_update;
}

// .text:0x00029A48 size:0x54
void batSim_exit(void) {
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    setStickDeadZone(0x10, 0x1e);
    currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
    removeCurrentDrawingItem();
}

// .text:0x000295E8 size:0x460
void batSim_update(void) {
    BatSimScene *scene = (BatSimScene *)currentDrawingItem;

    batSim_handleInput(scene);
    batSim_step();
    batSim_draw(scene);
}

static inline void menuInput(DebugMenu *menu, u16 hold, u16 trg, u16 rep) {
    s32 mask;

    if (hold & INPUT_BUTTON_Y) {
        mask = 0x91;
    } else {
        mask = (hold & INPUT_BUTTON_X) ? 0x50 : 0;
    }
    debugMenuHandleInput(menu, hold, trg, rep, mask);
}

// .text:0x0002948C size:0x15C
void batSim_handleInput(BatSimScene *scene) {
    u16 hold;
    u16 trg;
    u16 rep;

    hold = g_PadInput[0].hold;
    trg = g_PadInput[0].trg;
    rep = g_PadInput[0].rep;

    if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        u8 flag = scene->menuOpen ^ 1;
        scene->menuOpen = flag;
        if (scene->menuOpen != 0) {
            setStickDeadZone(0x20, 0);
        } else {
            setStickDeadZone(0x10, 0x1e);
        }
    } else if (scene->menuOpen != 0) {
        menuInput(&gBatSimMenu, g_PadInput[0].hold, g_PadInput[0].trg, rep);
        hold &= ~(INPUT_BUTTON_X | INPUT_BUTTON_Y);
        trg &= ~(INPUT_BUTTON_X | INPUT_BUTTON_Y);
        rep &= ~(INPUT_BUTTON_X | INPUT_BUTTON_Y);
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        batSim_exit();
    }

    dbgCam_control(&gBatSimCamera, hold, trg, rep, (DbgCamInput *)&g_PadInput[0].stickX);
    dbgCam_updateMatrices(&gBatSimCamera);
}

// .text:0x00029414 size:0x78
void batSim_draw(BatSimScene *scene) {
    if (scene->menuOpen != 0) {
        debugMenuDraw(&gBatSimMenu, 0, 0);
    }
    dbgCam_load(&gBatSimCamera, 0);
    debugDrawGrid(10, 10, 1.0f);
    batSim_drawBat(scene);
}

// .text:0x0002935C size:0xB8
void batSim_initBat(RigidBody *bat) {
    rodInit(bat, 2, (f32)gBatSimParams.length / 100000.0f, (f32)gBatSimParams.center / 100000.0f,
                (f32)gBatSimParams.radius / 100000.0f, (f32)gBatSimParams.mass / 100000.0f, gBatSimParams.simNum);
}

// .text:0x0002905C size:0x300
void batSim_step(void) {
    switch (gBatSimParams.mode) {
    case BAT_SIM_RESET: {
        f32 length = (f32)gBatSimParams.length / 100000.0f;
        f32 center = (f32)gBatSimParams.center / 100000.0f;
        f32 radius = (f32)gBatSimParams.radius / 100000.0f;
        f32 mass = (f32)gBatSimParams.mass / 100000.0f;

        rodInit(&gBatSim, 2, length, center, radius, mass, gBatSimParams.simNum);

        gBatSim.pos.x = 0.0f;
        gBatSim.pos.y = (f32)gBatSimParams.firstPos / 100000.0f;
        gBatSim.pos.z = 0.0f;
        gBatSim.vel.x = (f32)gBatSimParams.velX / 100000.0f;
        gBatSim.vel.y = (f32)gBatSimParams.velY / 100000.0f;
        gBatSim.vel.z = (f32)gBatSimParams.velZ / 100000.0f;
        PSMTXMultVec(gBatSim.invRot, &gBatSim.vel, &gBatSim.localVel);

        {
            Mtx m;

            gBatSim.localSpin.x = (f32)gBatSimParams.spinX / 100000.0f;
            gBatSim.localSpin.y = (f32)gBatSimParams.spinY / 100000.0f;
            gBatSim.localSpin.z = (f32)gBatSimParams.spinZ / 100000.0f;
            PSMTXRotRad(m, 'X', ((f32)gBatSimParams.firstRot / 100000.0f) * 0.017453292f);
            C_QUATMtx(&gBatSim.quat, m);
            rodUpdateMatrices(&gBatSim);
        }
        break;
    }
    case BAT_SIM_STEP:
        if (gBatSimParams.stepOnce == FALSE) {
            break;
        }
        gBatSimParams.stepOnce = FALSE;
        // fallthrough
    case BAT_SIM_RUN:
        gBatSim.drag = (f32)gBatSimParams.airDrag / 100000.0f;
        rodStepGroundSpring(&gBatSim, &gBatSimEnvParams);
        break;
    }
}

// .text:0x00028CE8 size:0x374
void batSim_drawBat(BatSimScene *unused) {
    Mtx m;
    f32 scaleXY = (f32)gBatSimParams.radius / 100000.0f;
    f32 scaleZ = (f32)gBatSimParams.length / 100000.0f;

    PSMTXScale(m, scaleXY, scaleXY, scaleZ);
    PSMTXConcat(gBatSim.mtx, m, m);
    PSMTXConcat(gBatSimCamera.view, m, m);
    GXLoadPosMtxImm(m, 0);
    GXSetCurrentMtx(0);

    gOz_GXSetTexture(GX_PASSCLR, 0, FALSE);

    GXBegin(GX_LINES, GX_VTXFMT0, 6);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor1u32(0xFF0000FF);
    GXPosition3f32(1.0f, 0.0f, 0.0f);
    GXColor1u32(0xFF0000FF);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor1u32(0x00FF00FF);
    GXPosition3f32(0.0f, 1.0f, 0.0f);
    GXColor1u32(0x00FF00FF);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor1u32(0x0000FFFF);
    GXPosition3f32(0.0f, 0.0f, 1.0f);
    GXColor1u32(0x0000FFFF);
    GXEnd();

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX8);
    GXSetVtxDesc(GX_VA_CLR0, GX_INDEX8);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetArray(GX_VA_POS, gBatCubePositions, 0xC);
    GXSetArray(GX_VA_CLR0, gBatCubeColors, 0x4);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, 0x3C, GX_FALSE, 0x7D);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCullMode(GX_CULL_BACK);
    GXCallDisplayList(gBatCubeDisplayList, 0x40);

    {
        Vec v;

        PSMTXMultVec(gBatSim.mtx, &gBatSim.endA, &v);
        PSMTXMultVec(gBatSim.mtx, &gBatSim.endB, &v);
        PSVECCrossProduct(&gBatSim.endA, &gBatSim.localSpin, &v);
        PSMTXMultVec(gBatSim.rot, &v, &v);
        PSVECCrossProduct(&gBatSim.endB, &gBatSim.localSpin, &v);
        PSMTXMultVec(gBatSim.rot, &v, &v);
        PSVECScale(&gBatSim.force, gBatSim.invMass, &v);
    }
}

// .text:0x00028C34 size:0xB4
void batSim_openMenu(DebugMenu *menu, s32 level, const char *title) {
    menu->title = title ? title : gBatSimRootTitle;
    menu->visibleRows = 0x10;
    menu->top = 0;
    menu->index = 0;
    menu->wrap = TRUE;
    menu->items = gBatSimMenuLevels[level];
    if (level == 1) {
        if (gBatSimItems[1].name == NULL) {
            gBatSimItems[1].name = gBatSimModeLabels[gBatSimParams.mode];
        }
    }
    menu->count = 0;
    while (menu->items[menu->count].name != NULL) {
        menu->count++;
    }
}

// .text:0x00028AE0 size:0x154
s32 batSim_menuSelect(DebugMenu *menu, u16 buttons) {
    BatSimScene *scene = (BatSimScene *)currentDrawingItem;

    scene->menuLevel = menu->items[menu->index].leafFlag;
    if (scene->menuLevel < 0) {
        batSim_exit();
    } else {
        batSim_openMenu(menu, scene->menuLevel, menu->items[menu->index].name);
    }
    return 0;
}

// .text:0x000289E0 size:0x100
s32 batSim_toggleSimMode(DebugMenu *menu, u16 buttons) {
    switch (gBatSimParams.mode) {
    case BAT_SIM_RESET:
        if (buttons & INPUT_BUTTON_A) {
            gBatSimParams.mode = BAT_SIM_RUN;
        } else if (buttons & INPUT_BUTTON_X) {
            gBatSimParams.stepOnce = TRUE;
            gBatSimParams.mode = BAT_SIM_STEP;
        }
        break;
    case BAT_SIM_STEP:
        if (buttons & INPUT_BUTTON_A) {
            gBatSimParams.mode = BAT_SIM_RUN;
        } else if (buttons & INPUT_BUTTON_B) {
            gBatSimParams.mode = BAT_SIM_RESET;
        } else if (buttons & INPUT_BUTTON_X) {
            gBatSimParams.stepOnce = TRUE;
        }
        break;
    case BAT_SIM_RUN:
        if (buttons & INPUT_BUTTON_A) {
            gBatSimParams.mode = BAT_SIM_STEP;
        } else if (buttons & INPUT_BUTTON_B) {
            gBatSimParams.mode = BAT_SIM_RESET;
        }
        break;
    }

    menu->items[menu->index].name = gBatSimModeLabels[gBatSimParams.mode];
    return 0;
}

// .text:0x000289C0 size:0x20
void batSim_resetCamera(DbgCam *cam) {
    dbgCam_init(cam);
}

// .text:0x0002858C size:0x434
void batSim_controlCamera(DbgCam *cam, u32 hold, u32 trg, s32 unused, DbgCamInput *input) {
    Quaternion q;
    Vec tmp;
    Mtx m;
    f32 v0, v1;

    if (trg & INPUT_TRIGGER_Z) {
        dbgCam_init(cam);
        return;
    }

    cam->yaw -= ((PI * cam->turnSpeed / 180.0f) * (f32)input->turnX) / 128.0f / 60.0f;
    cam->pitch += ((PI * cam->turnSpeed / 180.0f) * (f32)input->turnY) / 128.0f / 60.0f;

    while (cam->yaw < -PI) {
        cam->yaw += 2.0f * PI;
    }
    while (cam->yaw >= PI) {
        cam->yaw -= 2.0f * PI;
    }

    if (cam->pitch < -3.1385247707366943f) {
        cam->pitch = -3.1385247707366943f;
    } else if (cam->pitch > 3.1385247707366943f) {
        cam->pitch = 3.1385247707366943f;
    }

    tmp.x = 0.0f;
    tmp.y = 0.0f;
    tmp.z = 1.0f;

    PSVECCrossProduct(&tmp, &cam->up, &cam->dir);
    PSVECNormalize(&cam->dir, &cam->dir);
    C_QUATRotAxisRad(&q, &cam->dir, cam->pitch);
    PSMTXQuat(m, &q);
    PSMTXMultVec(m, &tmp, &cam->dir);

    C_QUATRotAxisRad(&q, &cam->up, cam->yaw);
    PSMTXQuat(m, &q);
    PSMTXMultVec(m, &cam->dir, &cam->dir);

    tmp.x = (cam->moveSpeed * (f32)-input->lookX) / 128.0f / 60.0f;
    tmp.z = (cam->moveSpeed * (f32)input->lookY) / 128.0f / 60.0f;
    tmp.y = tmp.y - (cam->moveSpeed * (f32)input->moveFwd) / 150.0f / 60.0f;
    tmp.y = tmp.y + (cam->moveSpeed * (f32)input->moveBack) / 150.0f / 60.0f;

    PSMTXMultVec(m, &tmp, &tmp);
    PSVECAdd(&cam->pos, &tmp, &cam->pos);

    v0 = (f32)((hold & INPUT_BUTTON_X) != 0);
    cam->zoom += (cam->zoomRate * v0) / 60.0f;
    v1 = (f32)((hold & INPUT_BUTTON_Y) != 0);
    cam->zoom -= (cam->zoomRate * v1) / 60.0f;

    v0 = (f32)(cam->zoom == 0.0f);
    v1 = (f32)(cam->zoom != 0.0f);
    cam->zoom = (cam->zoom * v1) + (0.1f * v0);
    cam->invZoom = 1.0f / cam->zoom;
}
