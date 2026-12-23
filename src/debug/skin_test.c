#define REP_HEADER_DATA_FN getRepHeaderData_rep74A0
#include "debug/skin_test.h"
#define SQRT2_LINKAGE static
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "C3/geoPalette/DisplayObject.h"
#include "main/model/actor_object.h"
#include "game/stadium/stadium_framework.h"
#include "main/file/dvd_cancel.h"
#include "main/effects/particle_effects.h"
#include "main/system/memory_stack.h"
#include "main/graphics/look_at.h"
#include "main/file/dvdsys.h"
#include "main/system/sub.h"
#include "C3/control.h"
#include "C3/anim.h"
#include "C3/skinning.h"
#include "main/graphics/texture_header.h"
#include "C3/actor/actorAnim.h"
#include "C3/actor/act.h"
#include "C3/geoPalette/geoPalette.h"
#include "main/model/actor_draw_table.h"
#include "Dolphin/gx.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/rand.h"
#include "stl/math.h"
#include "stl/mem.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/graphics/graphic.h"
#include "main/graphics/screen_size.h"
#include "main/system/video_rate.h"
#include "C3/control/frustum.h"
#include "game/stadium/stadium_hazards.h"
#include "C3/light/light.h"
#include "main/system/main.h"
#include "main/graphics/camera_projection.h"

/* MSL declares fabs as an inline function; stl/math.h maps it straight onto the
 * __fabs intrinsic, which allocates registers differently. */
#ifdef __MWERKS__
#undef fabs
static inline f64 fabs(f64 x) {
    return __fabs(x);
}
#endif


#define DBG_SCENE() ((SkinTestScene *)currentDrawingItem)

#define PARTICLE_SLOT_COUNT 24


static char gSkinTestModeNames[7][0x20] = {"CAMERA", "MODEL", "OFF", "ON", "MIX", "BONE_ONLY", "MODEL_ONLY"};

#if VERSION >= VERSION_JP
static u32 SkinTestModelFiles[24][4] = {
    {ASSET_PROP_SKIN_TEST_MARIO00},
    {ASSET_PROP_SKIN_TEST_BOWSER_T00},
    {ASSET_PROP_SKIN_TEST_PEACH_TEST00},
    {ASSET_PROP_SKIN_TEST_STA},
    {ASSET_PROP_SKIN_TEST_BABY_MARIO},
    {ASSET_PROP_SKIN_TEST_DAISY_T00},
    {ASSET_PROP_SKIN_TEST_DIDDY_T00},
    {ASSET_PROP_SKIN_TEST_BOWSER_T00_COPY},
    {ASSET_PROP_SKIN_TEST_WARIO},
    {ASSET_PROP_SKIN_TEST_HEIHACHI},
    {ASSET_PROP_SKIN_TEST_YOSHI00},
    {ASSET_PROP_SKIN_TEST_BOWSER_SKINTEST00},
    {ASSET_PROP_SKIN_TEST_BABY_MARIO00},
    {ASSET_PROP_SKIN_TEST_BABY_LUIGI00},
    {ASSET_PROP_SKIN_TEST_LUIGI00},
    {ASSET_PROP_SKIN_TEST_DIDDY_SKIN_T00},
    {ASSET_PROP_SKIN_TEST_YAKYUKUN00},
    {ASSET_PROP_SKIN_TEST_TEST01},
    {ASSET_PROP_SKIN_TEST_TEST02},
    {ASSET_PROP_SKIN_TEST_TEST03},
    {ASSET_PROP_SKIN_TEST_TEST04},
    {ASSET_PROP_SKIN_TEST_TEST05},
    {ASSET_PROP_SKIN_TEST_TEST06},
    {ASSET_PROP_SKIN_TEST_TEST07},
};
#else // the demos have no models for this test
static u32 SkinTestModelFiles[1][4] = {{0}};
#endif

static DrawCallbackNode gSkinTestGridDraw[2] = {{0, skinTest_drawFloorGrid}, {0, NULL}};
static DrawCallbackNode gSkinTestBoneDraw[2] = {{0, skinTest_drawBones}, {0, NULL}};
static GXColor gSkinTestFogColor = {0xFF, 0xFF, 0xFF, 0xFF};
static Vec gSkinTestCamUp = {0.0f, 1.0f, 0.0f};
static Vec gSkinTestModelRotation = {0.0f, 0.0f, 0.0f};
static SkinTestParticleParams gSkinTestParticleParams = {50, 2000, 1200000, 100000, 100000, 60};

static u8 lbl_1_bss_6BD4[4]; // unread
static DbgCamera gSkinTestCamera;
static TextureHeader *gSkinTestTextures[52];
static E(u8, BOOL) gSkinTestIsModel[PARTICLE_SLOT_COUNT];
static DbgView gSkinTestView;
static u8 gSkinTestRed;
static u8 gSkinTestGreen;
static u8 gSkinTestBlue;
static u8 gSkinTestAlpha;
static u8 gSkinTestOwnDraw;
static u8 gSkinTestShowFog;
static u8 gSkinTestShowParticles;
static u8 gSkinTestSlot;
static u16 gSkinTestBone;

// .text:0x0001D514 size:0x7C
void skinTest_init(void) {
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    currentDrawingItem->state = 0;
    currentDrawingItem->func = skinTest_initSlots;
    gSkinTestAlpha = 0xFF;
    gSkinTestBlue = 0xFF;
    gSkinTestGreen = 0xFF;
    gSkinTestRed = 0xFF;
    gSkinTestOwnDraw = 0;
    gSkinTestShowParticles = 0;
}

// .text:0x0001D470 size:0xA4
void skinTest_initSlots(void) {
    SkinTestScene *scene = DBG_SCENE();
    s32 i;

    for (i = 0; i < PARTICLE_SLOT_COUNT; i++) {
        gSkinTestView.visible[i] = 0;
    }
    scene->cursor = 0;
    currentDrawingItem->func = skinTest_loadModelsTask;
}

// .text:0x0001D450 size:0x20
void skinTest_loadModelsTask(void) {
    skinTest_loadModels();
}

// .text:0x0001D110 size:0x340
void skinTest_drawModels(void) {
    SkinTestScene *scene = DBG_SCENE();
    ActorObjectEntry *entry;
    CharacterModel *slot;
    int i;
    f32 radToDeg;

    skinTest_updateLights();
    radToDeg = 57.295776f;
    for (i = 0; i < PARTICLE_SLOT_COUNT; i++) {
        slot = &hugeAnimStruct.poolObjects[i];
        entry = &hugeAnimStruct.actorTables[0]->entries[i];
        entry->applyControl = (scene->boneMode != SKIN_BONES_BONE_ONLY) & (i == scene->slot);
        CTRLSetTranslation(&entry->control, slot->pos.x, slot->pos.y, slot->pos.z);
        CTRLSetRotation(&entry->control, radToDeg * slot->rotation.x, radToDeg * slot->rotation.y, radToDeg * slot->rotation.z);
        entry->speed = slot->speed;
        entry->speedPending = TRUE;
    }
    if (gSkinTestOwnDraw == 0) {
        drawActorObjectTable(hugeAnimStruct.actorTables[0], gSkinTestView.mtx);
    } else {
        skinTest_drawActorTable(hugeAnimStruct.actorTables[0], gSkinTestView.mtx);
    }
    for (i = 0; i < (s32)PARTICLE_SLOT_COUNT; i++) { // long bound: the guard tests i itself (cmpwi r5)
        entry = &hugeAnimStruct.actorTables[0]->entries[i];
        entry->applyControl = TRUE;
    }
    updateActorObjectTable(hugeAnimStruct.actorTables[0], gSkinTestView.mtx);
}

// .text:0x0001D10C size:0x4
void fn_1_1D10C(void) {
}

// .text:0x0001D0E8 size:0x24
void skinTest_setActorLights(ActorObjectEntry *entry) {
    setLITLightPtr((void *)entry->drawArgs[0]);
}

/* Steps of the task that loads the models. */
enum SKIN_LOAD {
    SKIN_LOAD_INIT,
    SKIN_LOAD_NEXT, // next slot
    SKIN_LOAD_REQUEST,
    SKIN_LOAD_READ,
    SKIN_LOAD_DONE = 8,
};

// .text:0x0001CBE4 size:0x504
void skinTest_loadModels(void) {
    SkinTestScene *scene = DBG_SCENE();
    int i;
    u32 *file;

    switch (currentDrawingItem->state) {
    case SKIN_LOAD_INIT:
        for (i = 0; i < PARTICLE_SLOT_COUNT; i++) {
            gSkinTestIsModel[i] = FALSE;
        }
        scene->slot = 0;
        scene->boneMode = SKIN_BONES_MIX;
        scene->moveModel = SKIN_CONTROL_CAMERA;
        scene->showTextures = 1;
        skinTest_resetCamera();
        skinTest_initLights();
        currentDrawingItem->state = SKIN_LOAD_REQUEST;
        break;
    case SKIN_LOAD_NEXT:
        scene->slot++;
        if (scene->slot == PARTICLE_SLOT_COUNT) {
            currentDrawingItem->state = SKIN_LOAD_DONE;
        } else {
            currentDrawingItem->state = SKIN_LOAD_REQUEST;
        }
        break;
    case SKIN_LOAD_REQUEST:
        file = SkinTestModelFiles[scene->slot];
        if ((char *)file[0] == "test/obj/skin/mario/model11.dat" || (char *)file[0] == "test/obj/skin/test01/model11.dat"
            || (char *)file[0] == "test/obj/skin/test02/model11.dat" || (char *)file[0] == "test/obj/skin/test03/model11.dat"
            || (char *)file[0] == "test/obj/skin/test04/model11.dat" || (char *)file[0] == "test/obj/skin/test05/model11.dat"
            || (char *)file[0] == "test/obj/skin/test06/model11.dat" || (char *)file[0] == "test/obj/skin/test07/model11.dat") {
            gSkinTestIsModel[scene->slot] = TRUE;
        }
        hugeAnimStruct.poolObjects[scene->slot].modelData = ARAMTransfer(SkinTestModelFiles[scene->slot], 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->state++;
        break;
    case SKIN_LOAD_READ:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            scene->state = SKIN_LOAD_NEXT;
        }
        break;
    case SKIN_LOAD_DONE:
        scene->slot = 0;
        currentDrawingItem->state = 0;
        currentDrawingItem->func = skinTest_setupModels;
        break;
    }
}

// .text:0x0001C8C0 size:0x324
void skinTest_setupModels(void) {
    u32 *file;
    void *geo;
    void *tex;
    void *layout;
    void *skn;
    u32 i;
    u32 k;
    int anim;
    CharacterModel *slot;
    ActorObjectEntry *entry;

    hugeAnimStruct.actorTables[0] = ActorObjectInitTable(PARTICLE_SLOT_COUNT);
    for (i = 0; i < PARTICLE_SLOT_COUNT; i++) {
        if (i < PARTICLE_SLOT_COUNT) {
            file = hugeAnimStruct.poolObjects[i].modelData;
            if (gSkinTestIsModel[i]) {
                for (k = 0; k < 5; k++) {
                    if (k == 4) {
                        hugeAnimStruct.poolObjects[i].banks[0] = (ANIMBank *)((u8 *)file + file[k]);
                        ANIMGet(hugeAnimStruct.poolObjects[i].banks[0]);
                    } else {
                        ((u32 *)hugeAnimStruct.poolObjects[i].modelData)[k] = (u32)file + file[k];
                    }
                }
            } else {
                file[0] = (u32)file + file[0];
                ((u32 *)hugeAnimStruct.poolObjects[i].modelData)[1] = (u32)file + file[1];
                ((u32 *)hugeAnimStruct.poolObjects[i].modelData)[2] = (u32)file + file[2];
            }
            tex = (void *)((u32 *)hugeAnimStruct.poolObjects[i].modelData)[0];
            geo = (void *)((u32 *)hugeAnimStruct.poolObjects[i].modelData)[1];
            layout = (void *)((u32 *)hugeAnimStruct.poolObjects[i].modelData)[2];
            if (gSkinTestIsModel[i]) {
                skn = (void *)((u32 *)hugeAnimStruct.poolObjects[i].modelData)[3];
            } else {
                skn = NULL;
            }
            convertTextureHeader(tex);
            LoadActorLayout(layout);
            if (gSkinTestIsModel[i]) {
                convertGeometryAndSknHeader(geo, skn);
            } else {
                AdjustGEOPalettePointers(geo);
            }
            gSkinTestTextures[i] = tex;
            haveActLayoutPointToGeoHeader(layout, geo);
            UpdateTexturePalettePointers(geo, tex);
        }
        if (gSkinTestIsModel[i]) {
            anim = (int)hugeAnimStruct.poolObjects[i].banks[0];
        } else {
            anim = 0;
        }
        slot = &hugeAnimStruct.poolObjects[i];
        initActorObjectEntry(hugeAnimStruct.actorTables[0], (u16)i, (u16)i, layout, anim, (int)skn);
        storeActorDrawArgs(&hugeAnimStruct.actorTables[0]->entries[i], 3, hugeAnimStruct.lights[0], hugeAnimStruct.lights[1], hugeAnimStruct.lights[2],
                    hugeAnimStruct.lights[3]);
        CTRLSetTranslation(&hugeAnimStruct.actorTables[0]->entries[i].control, 0.0f, 0.0f, 0.0f);
        CTRLSetRotation(&hugeAnimStruct.actorTables[0]->entries[i].control, 0.0f, 0.0f, 0.0f);
        entry = &hugeAnimStruct.actorTables[0]->entries[i];
        entry->speed = ANIMATION_STEP;
        entry->speedPending = TRUE;
        hugeAnimStruct.actorTables[0]->entries[i].actor->drawFlags |= ACT_DRAW_CASTS_SHADOW;
        if (i == 1) {
            ACTSetBoundsBone(hugeAnimStruct.actorTables[0]->entries[i].actor, 0);
        } else {
            ACTSetBoundsBone(hugeAnimStruct.actorTables[0]->entries[i].actor, 1);
        }
        DEBUG_MODEL_ACTOR(slot) = hugeAnimStruct.actorTables[0]->entries[i].actor;
        slot->pos.x = 0.0f;
        slot->pos.y = 0.0f;
        slot->pos.z = 10.0f;
        slot->speed = ANIMATION_STEP;
        slot->drawMode = (i == 0);
        hugeAnimStruct.actorTables[0]->entries[i].callback = skinTest_setActorLights;
    }
    currentDrawingItem->func = skinTest_update;
}

// .text:0x0001C3CC size:0x4F4
void skinTest_update(void) {
    SkinTestScene *scene = DBG_SCENE();
    Mtx44 proj;

    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    skinTest_handleInput();
    if (scene->moveModel != SKIN_CONTROL_CAMERA) {
        skinTest_moveModel();
    } else {
        skinTest_updateCamera();
    }
    PSMTXCopy(gSkinTestCamera.view, gSkinTestView.mtx);
    gSkinTestSlot = scene->slot;
    addDrawCallback(0, &gSkinTestGridDraw[drawBufferIndex]);
    if (scene->boneMode != SKIN_BONES_MODEL_ONLY) {
        addDrawCallback(0, &gSkinTestBoneDraw[drawBufferIndex]);
    }
    skinTest_drawModels();
    if (scene->showTextures != 0) {
        skinTest_drawTextures();
    }
}

// .text:0x0001B7DC size:0xBF0
void skinTest_handleInput(void) {
    SkinTestScene *scene = DBG_SCENE();
    GXColor fogOff = {0, 0, 0, 0};
    u16 proc;

    if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        SetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fogOff);
        DBG_SCENE()->parent->state = SCENE_STATE_DONE;
        resetParticleSystem();
        return;
    }
    proc = g_PadInput[0].rep;
    if (proc & INPUT_BUTTON_UP) {
        if (scene->cursor != 0) {
            scene->cursor--;
        } else if (gSkinTestOwnDraw != 0) {
            scene->cursor = SKIN_ROW_ALPHA;
        } else {
            scene->cursor = SKIN_ROW_OWN_DRAW;
        }
    } else if (proc & INPUT_BUTTON_DOWN) {
        scene->cursor++;
        if (scene->cursor > SKIN_ROW_OWN_DRAW && scene->cursor < SKIN_ROW_COUNT && gSkinTestOwnDraw == 0) {
            scene->cursor = 0;
        }
        if (scene->cursor == SKIN_ROW_COUNT) {
            scene->cursor = 0;
        }
    } else if (proc & INPUT_BUTTON_LEFT) {
        switch (scene->cursor) {
        case SKIN_ROW_MODEL:
            if (scene->slot != 0) {
                scene->slot--;
            } else {
                scene->slot = PARTICLE_SLOT_COUNT - 1;
            }
            break;
        case SKIN_ROW_BONE_MODE:
            if (scene->boneMode != SKIN_BONES_MIX) {
                scene->boneMode--;
            } else {
                scene->boneMode = SKIN_BONES_MODEL_ONLY;
            }
            break;
        case SKIN_ROW_CONTROL:
            if (scene->moveModel != SKIN_CONTROL_CAMERA) {
                scene->moveModel--;
            } else {
                scene->moveModel = SKIN_CONTROL_MODEL;
            }
            break;
        case SKIN_ROW_TEXTURES:
            if (scene->showTextures != 0) {
                scene->showTextures--;
            } else {
                scene->showTextures = 1;
            }
            break;
        case SKIN_ROW_FOG:
            gSkinTestShowFog = !gSkinTestShowFog;
            if (gSkinTestShowFog) {
                SetFog(GX_FOG_EXPONENT, 0.0f, 500.0f, 1.0f, 512.0f, gSkinTestFogColor);
            } else {
                SetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fogOff);
            }
            break;
        case SKIN_ROW_OWN_DRAW:
            gSkinTestOwnDraw = !gSkinTestOwnDraw;
            break;
        case SKIN_ROW_RED:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestRed--;
            }
            break;
        case SKIN_ROW_GREEN:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestGreen--;
            }
            break;
        case SKIN_ROW_BLUE:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestBlue--;
            }
            break;
        case SKIN_ROW_ALPHA:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestAlpha--;
            }
            break;
        case SKIN_ROW_PARTICLES:
            gSkinTestShowParticles = !gSkinTestShowParticles;
            if (gSkinTestShowParticles) {
                skinTest_spawnParticles();
            } else {
                resetParticleSystem();
            }
            break;
        }
    } else if (proc & INPUT_BUTTON_RIGHT) {
        switch (scene->cursor) {
        case SKIN_ROW_MODEL:
            scene->slot++;
            if (scene->slot == PARTICLE_SLOT_COUNT) {
                scene->slot = 0;
            }
            break;
        case SKIN_ROW_BONE_MODE:
            scene->boneMode++;
            if (scene->boneMode == SKIN_BONES_COUNT) {
                scene->boneMode = SKIN_BONES_MIX;
            }
            break;
        case SKIN_ROW_CONTROL:
            scene->moveModel++;
            if (scene->moveModel == SKIN_CONTROL_COUNT) {
                scene->moveModel = SKIN_CONTROL_CAMERA;
            }
            break;
        case SKIN_ROW_TEXTURES:
            scene->showTextures++;
            if (scene->showTextures == 2) {
                scene->showTextures = 0;
            }
            break;
        case SKIN_ROW_FOG:
            gSkinTestShowFog = !gSkinTestShowFog;
            if (gSkinTestShowFog) {
                SetFog(GX_FOG_EXPONENT, 0.0f, 500.0f, 1.0f, 512.0f, gSkinTestFogColor);
            } else {
                SetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fogOff);
            }
            break;
        case SKIN_ROW_OWN_DRAW:
            gSkinTestOwnDraw = !gSkinTestOwnDraw;
            break;
        case SKIN_ROW_RED:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestRed++;
            }
            break;
        case SKIN_ROW_GREEN:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestGreen++;
            }
            break;
        case SKIN_ROW_BLUE:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestBlue++;
            }
            break;
        case SKIN_ROW_ALPHA:
            if (gSkinTestOwnDraw != 0) {
                gSkinTestAlpha++;
            }
            break;
        case SKIN_ROW_PARTICLES:
            gSkinTestShowParticles = !gSkinTestShowParticles;
            if (gSkinTestShowParticles) {
                fn_1_1994C();
            } else {
                resetParticleSystem();
            }
            break;
        }
    }
}

// .text:0x0001B6BC size:0x120
void skinTest_resetCamera(void) {
    Mtx44 proj;

    gSkinTestCamera.eye.x = 0.0f;
    gSkinTestCamera.eye.y = -0.8f;
    gSkinTestCamera.eye.z = 0.0f;
    gSkinTestCamera.target.x = 0.0f;
    gSkinTestCamera.target.y = 0.0f;
    gSkinTestCamera.target.z = 10.0f;
    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    setCullFrustum(0, UI_VIEW_BOTTOM, UI_VIEW_TOP, -320.0f, 320.0f, -512.0f, -1.0f, 1280.0f);
}

// .text:0x0001B424 size:0x298
void skinTest_updateCamera(void) {
    Vec scaled;
    Vec dir = {0.0f, 0.0f, 100.0f};
    Mtx rotX;
    Mtx rotY;
    Mtx rot;
    f32 c;
    f32 s;

    if (!(g_PadInput[0].hold & INPUT_TRIGGER_Z)) {
        gSkinTestCamera.pitch -= g_PadInput[0].substickY;
        gSkinTestCamera.yaw += g_PadInput[0].substickX;
        gSkinTestCamera.strafe = (f32)g_PadInput[0].stickX / -256.0f;
        gSkinTestCamera.forward = (f32)g_PadInput[0].stickY / 256.0f;
        gSkinTestCamera.eye.y += (f32)g_PadInput[0].triggerR / 1024.0f;
        gSkinTestCamera.eye.y -= (f32)g_PadInput[0].triggerL / 1024.0f;
    }
    scaled.x = gSkinTestCamera.pitch;
    scaled.y = gSkinTestCamera.yaw;
    scaled.z = 0.0f;
    PSVECScale(&scaled, 0.0000958738f, &scaled);
    PSMTXRotRad(rotX, 'X', scaled.x);
    PSMTXRotRad(rotY, 'Y', scaled.y);
    s = rotY[0][2];
    c = rotY[0][0];
    PSMTXConcat(rotY, rotX, rot);
    PSMTXMultVec(rot, &dir, &gSkinTestCamera.target);
    gSkinTestCamera.eye.x += gSkinTestCamera.forward * s - gSkinTestCamera.strafe * c;
    gSkinTestCamera.eye.z += gSkinTestCamera.forward * c + gSkinTestCamera.strafe * s;
    gSkinTestCamera.target.x += gSkinTestCamera.eye.x;
    gSkinTestCamera.target.y += gSkinTestCamera.eye.y;
    gSkinTestCamera.target.z += gSkinTestCamera.eye.z;
    makeLookAtMatrix(gSkinTestCamera.view, &gSkinTestCamera.eye, &gSkinTestCamUp, &gSkinTestCamera.target);
}

// .text:0x0001B2C8 size:0x15C
void skinTest_moveModel(void) {
    CharacterModel *slot = &hugeAnimStruct.poolObjects[DBG_SCENE()->slot];
    Vec pos;

    pos.x = slot->pos.x;
    pos.y = slot->pos.y;
    pos.z = slot->pos.z;
    pos.x += (f32)g_PadInput[0].stickX / 768.0f;
    pos.z += (f32)g_PadInput[0].stickY / 768.0f;
    pos.y += (f32)g_PadInput[0].triggerR / 768.0f;
    pos.y -= (f32)g_PadInput[0].triggerL / 768.0f;
    gSkinTestModelRotation.y -= (f32)g_PadInput[0].substickX / 512.0f;
    gSkinTestModelRotation.x -= (f32)g_PadInput[0].substickY / 512.0f;
    slot->pos.x = pos.x;
    slot->pos.y = pos.y;
    slot->pos.z = pos.z;
    slot->rotation.x = gSkinTestModelRotation.x;
    slot->rotation.y = gSkinTestModelRotation.y;
    slot->rotation.z = gSkinTestModelRotation.z;
}

// .text:0x0001B0FC size:0x1CC
void skinTest_initLights(void) {
    GXColor color0 = {0xFF, 0xFF, 0xFF, 0xFF};
    GXColor color1 = {0x00, 0x00, 0xFF, 0xFF};

    LITAlloc(&hugeAnimStruct.lights[0]);
    LITAlloc(&hugeAnimStruct.lights[1]);
    LITAlloc(&hugeAnimStruct.lights[2]);
    LITInitAttn(hugeAnimStruct.lights[0], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[0], -100.0f, -100.0f, 100.0f);
    LITInitColor(hugeAnimStruct.lights[0], color0);
    LITInitAttn(hugeAnimStruct.lights[1], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[1], 500.0f, -500.0f, 250.0f);
    LITInitColor(hugeAnimStruct.lights[1], color1);
    LITInitAttn(hugeAnimStruct.lights[2], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[2], 0.0f, -500.0f, 250.0f);
    LITInitColor(hugeAnimStruct.lights[2], color1);
    LITInitDir(hugeAnimStruct.lights[0], 100.0f, 100.0f, -100.0f);
}

// .text:0x0001B038 size:0xC4
void skinTest_updateLights(void) {
    GXColor color = {0xFF, 0xFF, 0xFF, 0xFF};
    StadiumLightInput *light = sceneLights;
    int i;

    for (i = 0; i < 3; i++) {
        LITInitAttn(hugeAnimStruct.lights[i], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
        LITInitPos(hugeAnimStruct.lights[i], light[i].pos.x, light[i].pos.y, light[i].pos.z);
        LITInitColor(hugeAnimStruct.lights[i], color);
        LITXForm(hugeAnimStruct.lights[i], gSkinTestView.mtx);
    }
}

// .text:0x0001ADA4 size:0x294
void skinTest_drawFloorGrid(DrawCallbackNode* node) {
    Mtx44 proj;
    int i;
    f32 f;

    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    GXLoadPosMtxImm(gSkinTestCamera.view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetColorUpdate(GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    for (i = -24; i < 25; i++) {
        f = i;
        GXBegin(GX_LINES, GX_VTXFMT0, 4);
        GXPosition3f32(-24.0f, 0.0f, f);
        GXColor4u8(0, 255, 0, 200);
        GXPosition3f32(24.0f, 0.0f, f);
        GXColor4u8(0, 255, 0, 200);
        GXPosition3f32(f, 0.0f, -24.0f);
        GXColor4u8(0, 255, 0, 200);
        GXPosition3f32(f, 0.0f, 24.0f);
        GXColor4u8(0, 255, 0, 200);
    }
}

// .text:0x0001A850 size:0x554
void skinTest_drawBoneMarker(Mtx obj, Mtx cam, u8 r, u8 g, u8 b, u8 a) {
    GXCullMode cull;
    Mtx m;

    GXGetCullMode(&cull);
    PSMTXConcat(cam, obj, m);
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetLineWidth(7, GX_TO_ZERO);
    GXBegin(GX_LINES, GX_VTXFMT0, 22);
    GXPosition3f32(-0.01f, 0.0f, 0.0f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.2f, 0.0f, 0.0f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.0f, 0.0f, 0.01f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.2f, 0.0f, 0.0f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.0f, 0.0f, -0.01f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.2f, 0.0f, 0.0f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(-0.01f, 0.0f, 0.0f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.0f, 0.0f, 0.01f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(-0.01f, 0.0f, 0.0f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.0f, 0.0f, -0.01f);
    GXColor4u8(r, g, b, a);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor4u8(0, 255, 0, a);
    GXPosition3f32(0.0f, 0.05f, 0.0f);
    GXColor4u8(0, 255, 0, a);
    GXPosition3f32(-0.005f, 0.0f, 0.0f);
    GXColor4u8(0, 255, 0, a);
    GXPosition3f32(0.0f, 0.05f, 0.0f);
    GXColor4u8(0, 255, 0, a);
    GXPosition3f32(0.005f, 0.0f, 0.0f);
    GXColor4u8(0, 255, 0, a);
    GXPosition3f32(0.0f, 0.05f, 0.0f);
    GXColor4u8(0, 255, 0, a);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor4u8(255, 0, 255, a);
    GXPosition3f32(0.0f, 0.0f, 0.05f);
    GXColor4u8(255, 0, 255, a);
    GXPosition3f32(-0.005f, 0.0f, 0.0f);
    GXColor4u8(255, 0, 255, a);
    GXPosition3f32(0.0f, 0.0f, 0.05f);
    GXColor4u8(255, 0, 255, a);
    GXPosition3f32(0.005f, 0.0f, 0.0f);
    GXColor4u8(255, 0, 255, a);
    GXPosition3f32(0.0f, 0.0f, 0.05f);
    GXColor4u8(255, 0, 255, a);
    GXSetLineWidth(6, GX_TO_ZERO);
    GXSetCullMode(cull);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}

// .text:0x0001A774 size:0xDC
void skinTest_drawBones(DrawCallbackNode* node) {
    int i;
    Mtx m;
    u8 r;
    u8 g;
    u8 b;
    u8 a;

    if (gSkinTestBone < hugeAnimStruct.actorTables[0]->entries[gSkinTestSlot].actor->totalBones) {
        for (i = 0; i < hugeAnimStruct.actorTables[0]->entries[gSkinTestSlot].actor->totalBones; i++) {
            if (i == gSkinTestBone) {
                r = 0;
                g = 255;
                b = 255;
                a = 255;
            } else {
                r = 0;
                g = 128;
                b = 128;
                a = 64;
            }
            ACTGetBoneMtx(hugeAnimStruct.actorTables[0]->entries[gSkinTestSlot].actor, i, m);
            skinTest_drawBoneMarker(m, gSkinTestCamera.view, r, g, b, a);
        }
    }
}

// .text:0x0001A3B4 size:0x3C0
void skinTest_drawTextures(void) {
    GXColor color = {0xFF, 0xFF, 0xFF, 0xFF};
    TextureHeader *header = gSkinTestTextures[DBG_SCENE()->slot];
    TextureBody *entries = (TextureBody *)&header->records[((TextureBody *)header->records)->redirectIndex];
    TextureBody *entry = entries;
    u32 count = header->count;
    GXTlutObj tlut;
    GXTexObj texObj;
    u32 i;

    if (entries->tlut != NULL) {
        for (i = 0; i < count; i++) {
            GXInitTlutObj(&tlut, entry->tlut, entry->tlutFormat, entry->tlutEntries);
            GXLoadTlut(&tlut, 0);
            GXInitTexObjCI(&texObj, entry->pixels, entry->width, entry->height, entry->gxFormat, GX_CLAMP, GX_CLAMP, GX_FALSE, 0);
            GXInitTexObjLOD(&texObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
            GXLoadTexObj(&texObj, GX_TEXMAP0);
            entry++;
        }
    } else {
        for (i = 0; i < count; i++) {
            GXInitTexObj(&texObj, entry->pixels, entry->width, entry->height, entry->gxFormat, GX_CLAMP, GX_CLAMP, GX_FALSE);
            GXInitTexObjLOD(&texObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
            GXLoadTexObj(&texObj, GX_TEXMAP0);
            entry++;
        }
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevColor(GX_TEVREG0, color);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXSetCullMode(GX_CULL_NONE);
    GXLoadPosMtxImm(gSkinTestCamera.view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(-3.0f, 0.0f, 20.0f);
    GXTexCoord2f32(0.0f, 1.0f);
    GXPosition3f32(-3.0f, -3.0f, 20.0f);
    GXTexCoord2f32(0.0f, 0.0f);
    GXPosition3f32(0.0f, -3.0f, 20.0f);
    GXTexCoord2f32(1.0f, 0.0f);
    GXPosition3f32(0.0f, 0.0f, 20.0f);
    GXTexCoord2f32(1.0f, 1.0f);
}

// .text:0x0001A290 size:0x124
void skinTest_drawActorTable(ActorObjectTable *table, Mtx cam) {
    u16 i;
    ActorObjectEntry *entry;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    for (i = 0; i < table->count; i++) {
        entry = &table->entries[i];
        if (entry->actor != NULL && table->entries[i].applyControl != 0) {
            skinTest_drawActor(entry, cam);
        }
    }
}

// .text:0x0001A1EC size:0xA4
void skinTest_drawActor(ActorObjectEntry *entry, Mtx cam) {
    Actor *actor = entry->actor;
    sBone *bone;

    if (entry->callback != NULL) {
        entry->callback(entry);
    }
    if (actor->skinObject != NULL) {
        ACTApplySkinning(actor);
        GXInvalidateVtxCache();
        skinTest_drawDisplayObject(actor->skinObject, cam);
    } else {
        for (bone = (sBone *)actor->drawPriorityList.Head; bone != NULL; bone = (sBone *)bone->drawPriorityLink.Next) {
            if (bone->dispObj != NULL) {
                DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            }
            skinTest_drawDisplayObject(bone->dispObj, cam);
        }
    }
}

// .text:0x00019D60 size:0x48C
void skinTest_drawDisplayObject(struct DODisplayObj *obj, Mtx cam) {
    GXAttr texAttr;
    GXColor color;
    Mtx m;
    GXVtxDescList desc[GX_VA_MAX_ATTR + 1];
    DisplayStateList *entry;
    int i;
    int j;
    int n;

    color.r = gSkinTestRed;
    color.g = gSkinTestGreen;
    color.b = gSkinTestBlue;
    color.a = gSkinTestAlpha;
    GXSetChanMatColor(GX_COLOR0A0, color);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    PSMTXConcat(cam, obj->worldMatrix, m);
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetArray(GX_VA_POS, obj->positionData->positionArray, obj->positionData->compCount * getGXCompTypeSize(obj->positionData->quantizeInfo));
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, obj->positionData->quantizeInfo >> 4, obj->positionData->quantizeInfo & 0xF);
    if (obj->textureData != NULL) {
        for (i = 0; i < obj->numTextureChannels; i++) {
            u8 size = obj->textureData[i].compCount * getGXCompTypeSize(obj->textureData[i].quantizeInfo);

            texAttr = GX_VA_TEX0 + i;
            GXSetArray(texAttr, obj->textureData[i].textureCoordArray, size);
            GXSetVtxAttrFmt(GX_VTXFMT0, texAttr, GX_TEX_ST, obj->textureData[i].quantizeInfo >> 4, obj->textureData[i].quantizeInfo & 0xF);
            GXSetTexCoordGen2(i, GX_TG_MTX2X4, GX_TG_TEX0 + i, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        }
    }
    entry = obj->displayData->displayStateList;
    for (j = 0; j < obj->displayData->numStateEntries; entry++, j++) {
        switch (entry->id) {
        case 1:
        case 3:
            break;
        case 2:
            GXClearVtxDesc();
            n = 0;
            if ((entry->setting & 3) != 0) {
                desc[n].mAttr = GX_VA_PNMTXIDX;
                desc[n].mType = entry->setting & 3;
                n = 1;
            }
            {
                GXAttr attr;
                u32 shift;
                for (attr = GX_VA_POS, shift = 2; attr <= GX_VA_TEX7; attr++, shift += 2) {
                    u32 type = (entry->setting >> shift) & 3;
                    if (type != 0) {
                        desc[n].mAttr = attr;
                        desc[n].mType = type;
                        n++;
                    }
                }
                {
                    u32 type = (entry->setting >> 26) & 3;
                    if (type != 0) {
                        desc[n].mAttr = attr;
                        desc[n].mType = type;
                        n++;
                    }
                }
            }
            desc[n].mAttr = GX_VA_NULL;
            GXSetVtxDescv(desc);
            break;
        }
        if (entry->primitiveList != NULL) {
            GXCallDisplayList(entry->primitiveList, entry->listSize);
        }
    }
}

// .text:0x00019D1C size:0x44
int getGXCompTypeSize(u8 fmt) {
    switch ((u8)(fmt >> 4)) {
    case GX_U8:
    case GX_S8:
        return 1;
    case GX_U16:
    case GX_S16:
        return 2;
    case GX_F32:
        return 4;
    default:
        return 0;
    }
}

// .text:0x0001994C size:0x3D0
void fn_1_1994C(void) {
    ParticleEffect *effect = allocParticleEffect(skinTest_updateParticles, 0, 0, gSkinTestParticleParams.count, 1, 0x80);

    if (effect != NULL) {
        skinTest_initParticles(effect);
    }
}

// .text:0x0001957C size:0x3D0
void skinTest_spawnParticles(void) {
    ParticleEffect *effect = allocParticleEffect(skinTest_updateParticles, 0, 0, gSkinTestParticleParams.count, 1, 0x80);

    if (effect != NULL) {
        skinTest_initParticles(effect);
    }
}

// .text:0x000191DC size:0x3A0
void skinTest_initParticles(ParticleEffect *effect) {
    Particle *p = effect->head;
    u32 i = 0;
    s32 lifeSpan;

    do {
        p->index = i;
        p->sizeX = (f32)gSkinTestParticleParams.width / 100000.0f;
        p->sizeY = (f32)gSkinTestParticleParams.height / 100000.0f;
        skinTest_respawnParticle(p);
        lifeSpan = gSkinTestParticleParams.count / 5;
        p->life = ((i % 5) * lifeSpan + rand() % lifeSpan) * 2;
        p = p->next;
        i++;
    } while (p != NULL);
}

// .text:0x00018EE4 size:0x2F8
void skinTest_respawnParticle(Particle *p) {
    u8 base = gSkinTestParticleParams.minColor;
    u8 range = 0xFF - gSkinTestParticleParams.minColor;
    f32 spin;

    p->pos.x = (f32)(p->index * 2) / (f32)gSkinTestParticleParams.count - 1.0f;
    p->pos.y = -1.0f;
    p->pos.z = 50.0f * ((f32)rand() / 32767.0f) + 50.0f;
    skinTest_setParticleVelocity(p, 0.0f);
    p->rot.x = p->rot.y = p->rot.z = 0.0f;
    spin = (f32)gSkinTestParticleParams.spin / 100000.0f;
    p->rotVel.x = spin * ((f32)rand() / 32767.0f);
    p->rotVel.y = spin * ((f32)rand() / 32767.0f);
    p->rotVel.z = spin * ((f32)rand() / 32767.0f);
    p->col1.b[3] = 0xFF;
    p->col0.b[3] = 0xFF;
    p->col0.b[1] = base + rand() % range;
    p->col0.b[2] = base + rand() % range;
    p->col1.b[0] = base + rand() % range;
    p->col1.b[1] = base + rand() % range;
    p->col1.b[2] = base + rand() % range;
}

// .text:0x00018E04 size:0xE0
void skinTest_setParticleVelocity(Particle *p, f32 angle) {
    f32 s;
    f32 c;
    f32 rad;

    rad = 0.017453292f * angle;
    s = sinf_kludge(rad);
    c = cosf_kludge(rad);
    p->vel.x = s * (f32)gSkinTestParticleParams.speed / 100000.0f;
    p->vel.y = c * (f32)gSkinTestParticleParams.speed / 100000.0f;
    p->vel.z = 0.0f;
}

// .text:0x0001857C size:0x888
int skinTest_updateParticles(ParticleEffect *effect) {
    Vec up = {0.0f, 1.0f, 0.0f};
    Vec dir;
    Particle *p;
    f32 angle;
    f32 delta;

    skinTest_setupParticleDraw();
    p = sortParticlesByDepth(effect->head, effect->flags & 0xFFF);
    effect->head = p;
    do {
        if (p->life <= 0) {
            skinTest_drawParticle(p);
            PSVECAdd(&p->vel, &p->pos, &p->pos);
            PSVECAdd(&p->rotVel, &p->rot, &p->rot);
            if (fabs(p->pos.x) > 1.0) {
                p->pos.x = fabs(p->pos.x) / p->pos.x;
                p->vel.x *= -1.0f;
            } else if (rand() % 5 == 0) {
                memcpy(&dir, &p->vel, sizeof(Vec));
                PSVECNormalize(&dir, &dir);
                angle = 57.29578f * (f32)acos(PSVECDotProduct(&up, &dir));
                if (dir.x < 0.0f) {
                    angle *= -1.0f;
                }
                delta = 20.0 * (2.0 * ((f32)rand() / 32767.0f - 0.5));
                if (fabs(angle + delta) > 20.0) {
                    angle = 20.0 * (fabs(angle) / angle);
                } else {
                    angle = angle + delta;
                }
                skinTest_setParticleVelocity(p, angle);
            }
            if (p->pos.y > 1.0f) {
                skinTest_respawnParticle(p);
            }
        } else {
            p->life--;
        }
        p = p->next;
    } while (p != NULL);
    skinTest_restoreDrawState();
    return 0;
}

// .text:0x000182C0 size:0x2BC
void skinTest_drawParticle(Particle *p) {
    Control ctrl;
    Vec quad[4];
    Mtx mtx;
    Mtx44 proj;
    int i;
    f32 hx = p->sizeX / 2.0f;
    f32 hy = p->sizeY / 2.0f;

    ctrl.type = 0;
    quad[1].x = hx;
    quad[2].x = hx;
    quad[0].x = -hx;
    quad[0].y = -hy;
    quad[1].y = -hy;
    quad[2].y = hy;
    quad[3].x = -hx;
    quad[3].y = hy;
    quad[3].z = 0.0f;
    quad[2].z = 0.0f;
    quad[1].z = 0.0f;
    quad[0].z = 0.0f;
    CTRLSetRotation(&ctrl, p->rot.x, p->rot.y, p->rot.z);
    CTRLSetTranslation(&ctrl, 0.5f * p->pos.x / 2.0f * p->pos.z, (2.0f * FRUSTUM_HALF_HEIGHT) * p->pos.y / 2.0f * p->pos.z, -1.5f);
    CTRLBuildMatrix(&ctrl, mtx);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    C_MTXOrtho(proj, -FRUSTUM_HALF_HEIGHT * p->pos.z, FRUSTUM_HALF_HEIGHT * p->pos.z, 0.25f * p->pos.z, -0.25f * p->pos.z, 1.0f, 512.0f);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    GXSetCullMode(GX_CULL_BACK);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(quad[i].x, quad[i].y, quad[i].z);
        GXColor1u32(p->col0.word);
    }
    GXSetCullMode(GX_CULL_FRONT);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(quad[i].x, quad[i].y, quad[i].z);
        GXColor1u32(p->col1.word);
    }
}

// .text:0x00018174 size:0x14C
void skinTest_setupParticleDraw(void) {
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
}

// .text:0x00017FF0 size:0x184
void skinTest_restoreDrawState(void) {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXLoadPosMtxImm(getCameraByMode(0)->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(getCameraByMode(0)->proj, GX_PERSPECTIVE);
}

// .text:0x00017F28 size:0xC8
Particle *sortParticlesByDepth(Particle *head, u32 count) {
    ParticleSortEntry *arr;
    ParticleSortEntry *entry;
    Particle *p;

    arr = _OSAllocFromHeap(0x20, count * sizeof(ParticleSortEntry));
    entry = arr;
    p = head;
    while (p != NULL) {
        entry->particle = p;
        entry->depth = p->pos.z;
        entry++;
        p = p->next;
    }
    insertionSort(compareParticleDepth, arr, arr, sizeof(ParticleSortEntry), count);
    head = arr[0].particle;
    entry = arr;
    while (--count) {
        entry->particle->next = (entry + 1)->particle;
        entry++;
    }
    entry->particle->next = NULL;
    freeMemoryBlock(arr);
    return head;
}

// .text:0x00017EFC size:0x2C
int compareParticleDepth(const void *a, const void *b) {
    const ParticleSortEntry *ea = a;
    const ParticleSortEntry *eb = b;

    if (ea->depth < eb->depth) {
        return 1;
    }
    if (ea->depth > eb->depth) {
        return -1;
    }
    return 0;
}
