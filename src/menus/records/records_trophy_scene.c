#define SQRT2_LINKAGE static
#include "menus/records/records_trophy_scene.h"
#include "menus/challenge/challenge_common.h"
#include "main/graphics/graphic.h"
#include "game/match_setup/match_loading.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_rep_0DE0
#include "header_rep_data.h"
#include "C3/light/light.h"
#include "C3/control.h"
#include "Dolphin/OS/OSCache.h"
#include "C3/charPipeline.h"
#include "C3/control/frustum.h"
#include "Dolphin/GX/GXTransform.h"
#include "main/system/memory_stack.h"
#include "main/model/actor_draw_table.h"
#include "main/model/actor_object.h"
#include "main/graphics/look_at.h"
#include "main/graphics/camera_projection.h"
#include "game/math/vec_math.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/file/assets.h"
#include "main/graphics/screen_size.h"
#include "menus/system/menu_camera.h"
#include "menus/captain_select/captain_model_load.h"
#include "main/graphics/graphic_state.h"
#include "menus/challenge/challenge_map_models.h"
#include "main/system/main.h"

#define TROPHY_CAMERA (*(TrophyCamera*)&menuCamera)

typedef struct {
    s16 frame;
    u8 _pad02[0x20 - 2];
} TrophyTextureFrame;

typedef struct {
    s16 file;
    s16 row;
    E(s16, BOOL) animated;
} TrophyModelCell;

u8 lbl_2_bss_B2A8[0x10];
u8 trophyCameraMode;
u8 lbl_2_bss_B2A4;
f32 lastTrophyModelHeading;
f32 trophyFirstModelHeading;
u8 lbl_2_bss_B298[4];

static TrophyModelCell trophyModelCells[RECORDS_TROPHY_COUNT][30] = {
    {
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
    },
    {
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
    },
    {
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
        { 0, 0, FALSE },
    },
    {
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 0, 0, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 1, 1, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 2, 2, TRUE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 3, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
        { 4, 0, FALSE },
    },
};
static s16 trophyFileBoneCounts[5] = { 1, 1, 1, 10, 11 };
static s16 trophyFileTextureCounts[5] = { 8, 8, 8, 4, 7 };
static s16 trophyTextureFrames[5][8] = {
    { 8, 9, 10, 11, 4, 12, 6, 7 },
    { 0, 1, 2, 3, 4, 5, 6, 7 },
    { 13, 14, 15, 16, 4, 17, 6, 7 },
};
static s8 trophyModelCounts[RECORDS_TROPHY_COUNT] = { 20, 24, 25, 30 };

TrophyCameraPose trophyCameraPoses[RECORDS_TROPHY_COUNT] = {
    { { 1.1f, -10.47f, -0.56f }, { 1.1f, -9.47f, -0.52f } },
    { { 1.34f, -11.88f, -0.65f }, { 1.34f, -10.88f, -0.61f } },
    { { 1.25f, -11.83f, -0.7f }, { 1.25f, -10.83f, -0.66f } },
    { { 1.32f, -11.88f, -0.69f }, { 1.32f, -10.88f, -0.65f } },
};

MatchFileDescriptor mushroomCupFileDescriptor = { ASSET_PROP_MUSHROOM_CUP };

DrawCallbackNode trophyDrawCallbacks[2] = {
    { 2, recordsTrophy_drawModels },
    { 2, recordsTrophy_drawModels },
};

f32 trophyFirstModelRotation[3] = { 0.0f, 0.0f, 0.0f };
Vec trophyFirstModelPrevPos = { 0.0f, 0.0f, 0.0f };
f32 trophyModelRotation[3] = { -1.5707964f, 0.0f, 0.0f };
Vec lastTrophyModelPos = { 0.0f, 0.0f, 0.0f };

#define TROPHY_ENTRIES ((MenuActorEntry *)hugeAnimStructPtr->actorEntries)

// The camera angles are fractions of a turn: 0x10000 is 360 degrees.
#define ANGLE16_TO_RAD 9.58738e-5f
#define TROPHY_CAMERA_PITCH 0xC19F

// .text:0x00087654 size:0x1D8 mapped:0x806C66E8
void recordsTrophy_createModels(void *unused, s32 start, s32 count, int animation, int skin) {
    s32 i;
    s32 bone;
    s32 frame;
    s32 file;
    s32 row;
    BOOL animated;
    s16 *frames;
    TextureData *tex;

    for (i = start; i < start + count; i++) {
        file = trophyModelCells[trophyModelLayout][i].file;
        row = trophyModelCells[trophyModelLayout][i].row;
        animated = trophyModelCells[trophyModelLayout][i].animated;
        initActorObjectEntry(hugeAnimStructPtr->actorTables[2], i, i, hugeAnimStructPtr->sources[file].layout, animation, skin);
        storeActorDrawArgs(&hugeAnimStructPtr->actorTables[2]->entries[i], 4, hugeAnimStructPtr->lights[0], hugeAnimStructPtr->lights[1],
                    hugeAnimStructPtr->lights[2], hugeAnimStructPtr->lights[3]);
        CTRLSetTranslation(&hugeAnimStructPtr->actorTables[2]->entries[i].control, 0.0f, 0.0f, 0.0f);
        CTRLSetRotation(&hugeAnimStructPtr->actorTables[2]->entries[i].control, -90.0f, 0.0f, 0.0f);
        if (animated) {
            for (bone = 0; bone < trophyFileBoneCounts[file]; bone++) {
                frames = trophyTextureFrames[row];
                tex = hugeAnimStructPtr->actorTables[2]->entries[i].actor->boneArray[bone]->dispObj->textureData;
                for (frame = 0; frame < trophyFileTextureCounts[file]; frame++) {
                    ((TrophyTextureFrame *)tex->texturePalette)[frame + 1].frame = bone + frames[frame];
                }
            }
        }
    }
}

// .text:0x00087350 size:0x304 mapped:0x806C63E4
void recordsTrophy_initScene(void) {
    s32 i;

    recordsTrophy_allocModels();
    for (i = 0; i < hugeAnimStructPtr->actorCount; i++) {
        TROPHY_ENTRIES[i].pos.x = 0.0f;
        TROPHY_ENTRIES[i].pos.y = 0.0f;
        TROPHY_ENTRIES[i].pos.z = 0.0f;
        TROPHY_ENTRIES[i].rotation.x = 0.0f;
        TROPHY_ENTRIES[i].rotation.y = 0.0f;
        TROPHY_ENTRIES[i].rotation.z = 0.0f;
        TROPHY_ENTRIES[i].unk26 = 0;
        TROPHY_ENTRIES[i].beforeDraw = NULL;
        hugeAnimStructPtr->actorTables[2]->entries[i].applyControl = 0;
    }
}

// .text:0x00087118 size:0x238 mapped:0x806C61AC
void recordsTrophy_allocModels(void) {
    hugeAnimStructPtr->actorCount = trophyModelCounts[trophyModelLayout];
    hugeAnimStructPtr->actorEntries = _OSAllocFromHeap(0x20, hugeAnimStructPtr->actorCount * sizeof(MenuActorEntry));
    hugeAnimStructPtr->actorTables[2] = ActorObjectInitTable(hugeAnimStructPtr->actorCount);
    recordsTrophy_createModels(NULL, 0, hugeAnimStructPtr->actorCount, 0, 0);
}

// .text:0x00087114 size:0x4 mapped:0x806C61A8
void fn_2_87114(void) {
    return;
}

// .text:0x000870D4 size:0x40 mapped:0x806C6168
void recordsTrophy_setSceneActive(f32 active) {
    if (active) {
        hugeAnimStructPtr->drawMode = HUGE_ANIM_DRAW_OBJECTS;
    } else {
        hugeAnimStructPtr->drawMode = HUGE_ANIM_DRAW_OFF;
    }
}

// .text:0x00086FEC size:0xE8 mapped:0x806C6080
void recordsTrophy_drawScene(void) {
    Mtx44 proj;
    camera_803c639c_s *cam;

    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    transformMenuModelLights();
    recordsTrophy_updateModels();
    recordsTrophy_updateCamera(&TROPHY_CAMERA);
    cam = getCameraByMode(0);
    PSMTXCopy(TROPHY_CAMERA.view, cam->view);
    addDrawCallback(0, &trophyDrawCallbacks[drawBufferIndex]);
    cam = getCameraByMode(0);
    captainSelectLoad_applyActorAnims(hugeAnimStructPtr->actorTables[2], cam->view);
}

// .text:0x00086F40 size:0xAC mapped:0x806C5FD4
void recordsTrophy_drawModels(DrawCallbackNode* node) {
    ActorObjectEntry *entry;
    ActorObjectTable *table;
    s32 i;

    for (i = 0; i < hugeAnimStruct.actorTables[2]->count; i++) {
        table = hugeAnimStruct.actorTables[2];
        entry = &table->entries[i];
        if (entry->actor != NULL && table->entries[i].applyControl != FALSE) {
            if (((MenuActorEntry *)hugeAnimStruct.actorEntries)[i].beforeDraw != NULL) {
                ((MenuActorEntry *)hugeAnimStruct.actorEntries)[i].beforeDraw(i);
            }
            drawActorObjectEntry(entry, getCameraByMode(0)->view);
        }
    }
}

// .text:0x00086DCC size:0x174 mapped:0x806C5E60
void recordsTrophy_resetCamera(void) {
    Mtx44 proj;

    trophyCameraMode = TROPHY_CAMERA_FIXED;
    lbl_2_bss_B2A4 = 0;
    TROPHY_CAMERA.eye.x = trophyCameraPoses[trophyModelLayout].eye.x;
    TROPHY_CAMERA.eye.y = trophyCameraPoses[trophyModelLayout].eye.y;
    TROPHY_CAMERA.eye.z = trophyCameraPoses[trophyModelLayout].eye.z;
    TROPHY_CAMERA.target.x = trophyCameraPoses[trophyModelLayout].target.x;
    TROPHY_CAMERA.target.y = trophyCameraPoses[trophyModelLayout].target.y;
    TROPHY_CAMERA.target.z = trophyCameraPoses[trophyModelLayout].target.z;
    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    setCullFrustum(0, UI_VIEW_BOTTOM, UI_VIEW_TOP, -320.0f, 320.0f, -512.0f, -1.0f, 1280.0f);
    TROPHY_CAMERA._54 = 0;
    TROPHY_CAMERA.distance = 0.0f;
    TROPHY_CAMERA.pitch = TROPHY_CAMERA_PITCH;
    TROPHY_CAMERA.yaw = 0;
}

// .text:0x00086A80 size:0x34C mapped:0x806C5B14
void recordsTrophy_initLights(void) {
    GXColor white = { 0xFF, 0xFF, 0xFF, 0xFF };
    GXColor blue = { 0x00, 0x00, 0xFF, 0xFF };
    GXColor red = { 0xFF, 0x00, 0x00, 0xFF };
    GXColor white2 = { 0xFF, 0xFF, 0xFF, 0xFF };

    LITAlloc(&hugeAnimStructPtr->lights[0]);
    LITAlloc(&hugeAnimStructPtr->lights[1]);
    LITAlloc(&hugeAnimStructPtr->lights[2]);
    LITAlloc(&hugeAnimStructPtr->lights[3]);

    LITInitAttn(hugeAnimStructPtr->lights[0], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStructPtr->lights[0], 5.0f, 0.0f, 5.0f);
    LITInitDir(hugeAnimStructPtr->lights[0], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStructPtr->lights[0], red);
    LITInitDir(hugeAnimStructPtr->lights[0], -5.0f, 0.0f, -5.0f);

    LITInitAttn(hugeAnimStructPtr->lights[1], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStructPtr->lights[1], -5.0f, 5.0f, 0.0f);
    LITInitDir(hugeAnimStructPtr->lights[1], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStructPtr->lights[1], blue);

    LITInitAttn(hugeAnimStructPtr->lights[2], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStructPtr->lights[2], 0.0f, 0.0f, 5.0f);
    LITInitDir(hugeAnimStructPtr->lights[2], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStructPtr->lights[2], white);

    LITInitAttn(hugeAnimStructPtr->lights[3], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStructPtr->lights[3], 0.0f, 0.0f, -5.0f);
    LITInitDir(hugeAnimStructPtr->lights[3], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStructPtr->lights[3], white);
}

// .text:0x00086A0C size:0x74 mapped:0x806C5AA0
void recordsTrophy_transformLights(void) {
    s32 i;

    for (i = 0; i < 3; i++) {
        camera_803c639c_s *cam = getCameraByMode(0);
        LITXForm(hugeAnimStructPtr->lights[i], cam->view);
    }
}

// .text:0x000869B4 size:0x58 mapped:0x806C5A48
void recordsTrophy_resetPositions(void) {
    s32 i;

    for (i = 0; i < hugeAnimStructPtr->actorCount; i++) {
        MenuActorEntry *entry = &TROPHY_ENTRIES[i];
        entry->pos.x = 0.0f;
        entry->pos.y = 0.0f;
        entry->pos.z = 0.0f;
        entry->rotation.x = 0.0f;
        entry->rotation.y = 0.0f;
        entry->rotation.z = 0.0f;
    }
}


// .text:0x000868C8 size:0xEC mapped:0x806C595C
void recordsTrophy_updateFirstModelHeading(void) {
    Vec prev;
    Vec delta;
    MenuActorEntry *entry = TROPHY_ENTRIES;

    memcpy(&prev, &entry->pos, sizeof(Vec));
    PSVECSubtract(&prev, &trophyFirstModelPrevPos, &delta);
    delta.x *= -1.0f;
    delta.z *= -1.0f;
    if (delta.x != 0.0f || delta.z != 0.0f) {
        trophyFirstModelHeading = atan2Safe(delta.z, delta.x);
    }
    memcpy(&trophyFirstModelPrevPos, &entry->pos, sizeof(Vec));
    entry->pos.x = prev.x;
    entry->pos.y = prev.y;
    entry->pos.z = prev.z;
    entry->rotation.x = trophyFirstModelRotation[0];
    entry->rotation.y = trophyFirstModelHeading;
    entry->rotation.z = trophyFirstModelRotation[2];
}

static inline void placeInGrid(s32 i, Vec *pos, s32 columns, f32 dx, f32 dz) {
    f32 x = i % columns;
    f32 z = i / columns;

    CTRLSetTranslation(&hugeAnimStructPtr->actorTables[2]->entries[i].control, pos->x + x * dx, pos->y, pos->z - z * dz);
}

// .text:0x00086470 size:0x458 mapped:0x806C5504
void recordsTrophy_updateModels(void) {
    s32 i;

    for (i = 0; i < hugeAnimStructPtr->actorCount; i++) {
        MenuActorEntry *entry = &TROPHY_ENTRIES[i];
        Vec pos;
        Vec delta;

        memcpy(&pos, &entry->pos, sizeof(Vec));
        PSVECSubtract(&pos, &lastTrophyModelPos, &delta);
        delta.x *= -1.0f;
        delta.z *= -1.0f;
        if (delta.x != 0.0f || delta.z != 0.0f) {
            lastTrophyModelHeading = atan2Safe(delta.z, delta.x);
        }
        memcpy(&lastTrophyModelPos, &entry->pos, sizeof(Vec));
        entry->pos.x = pos.x;
        entry->pos.y = pos.y;
        entry->pos.z = pos.z;
        entry->rotation.x = trophyModelRotation[0];
        entry->rotation.y = trophyModelRotation[1];
        entry->rotation.z = trophyModelRotation[2];

        if (trophyModelLayout == 0) {
            placeInGrid(i, &pos, 5, 0.79f, 0.614f);
        } else if (trophyModelLayout == 1) {
            placeInGrid(i, &pos, 6, 0.75f, 0.69f);
        } else if (trophyModelLayout == 2) {
            placeInGrid(i, &pos, 5, 0.89f, 0.544f);
        } else {
            placeInGrid(i, &pos, 6, 0.742f, 0.542f);
        }

        CTRLSetRotation(&hugeAnimStructPtr->actorTables[2]->entries[i].control, RAD2DEG * trophyModelRotation[0],
                        RAD2DEG * trophyModelRotation[1], RAD2DEG * trophyModelRotation[2]);
        // BUG: recordsTrophyWon has four entries, one per cup, but there are 20 to 30 models. The
        // models past the fourth read whatever follows it. Nothing calls this file's scene.
        hugeAnimStructPtr->actorTables[2]->entries[i].applyControl = recordsTrophyWon[i];
    }
}

// .text:0x00085D6C size:0x704 mapped:0x806C4E00
void recordsTrophy_updateCamera(TrophyCamera *camera) {
    switch (trophyCameraMode) {
    case TROPHY_CAMERA_FIXED:
        recordsTrophy_updateFixedCamera(camera);
        break;
    case TROPHY_CAMERA_DEBUG_FREE_LOOK:
        recordsTrophy_updateDebugFreeLook(camera);
        break;
    case TROPHY_CAMERA_DEBUG_ORBIT:
        recordsTrophy_updateDebugOrbit(camera);
        break;
    }
    applyYScale14Over15(camera, camera);
}

// Moves the eye by the camera's speeds along its heading, and the target, a direction until then,
// in front of it.
static inline void moveCamera(TrophyCamera *camera, f32 sinY, f32 cosY) {
    camera->eye.x += camera->distance * sinY - camera->strafeSpeed * cosY;
    camera->eye.z += camera->distance * cosY + camera->strafeSpeed * sinY;
    camera->target.x += camera->eye.x;
    camera->target.y += camera->eye.y;
    camera->target.z += camera->eye.z;
}

// .text:0x00085AC0 size:0x2AC mapped:0x806C4B54
void recordsTrophy_updateDebugFreeLook(TrophyCamera *camera) {
    Mtx rotX;
    Mtx rotY;
    Mtx rot;
    Vec up = { 0.0f, 1.0f, 0.0f };
    Vec ang;
    Vec fwd = { 0.0f, 0.0f, 1.0f };
    f32 cosY;
    f32 sinY;

    if ((g_PadInput[0].hold & INPUT_TRIGGER_Z) == 0) {
        camera->pitch -= g_PadInput[0].substickY;
        camera->yaw += g_PadInput[0].substickX;
        camera->strafeSpeed = g_PadInput[0].stickX / -256.0f;
        camera->distance = g_PadInput[0].stickY / 256.0f;
        camera->eye.y += g_PadInput[0].triggerR / 1024.0f;
        camera->eye.y -= g_PadInput[0].triggerL / 1024.0f;
    }

    ang.x = camera->pitch;
    ang.y = camera->yaw;
    ang.z = 0.0f;
    PSVECScale(&ang, ANGLE16_TO_RAD, &ang);
    PSMTXRotRad(rotX, 'X', ang.x);
    PSMTXRotRad(rotY, 'Y', ang.y);
    sinY = rotY[0][2];
    cosY = rotY[0][0];
    PSMTXConcat(rotY, rotX, rot);

    PSMTXMultVec(rot, &fwd, &camera->target);

    moveCamera(camera, sinY, cosY);

    makeLookAtMatrix(camera->view, &camera->eye, &up, &camera->target);
}

// .text:0x000858A4 size:0x21C mapped:0x806C4938
void recordsTrophy_updateDebugOrbit(TrophyCamera *camera) {
    Mtx rotX;
    Mtx rotY;
    Mtx rot;
    Vec up = { 0.0f, 1.0f, 0.0f };
    Vec ang;
    Vec pos = { 0.0f, 0.0f, 1.0f };

    if ((g_PadInput[0].hold & INPUT_TRIGGER_Z) == 0) {
        camera->pitch -= g_PadInput[0].substickY;
        camera->yaw += g_PadInput[0].substickX;
        camera->distance += g_PadInput[0].stickY / 256.0f;
        camera->target.y += g_PadInput[0].triggerR / 1024.0f;
        camera->target.y -= g_PadInput[0].triggerL / 1024.0f;
    }

    ang.x = camera->pitch;
    ang.y = camera->yaw;
    ang.z = 0.0f;
    PSVECScale(&ang, ANGLE16_TO_RAD, &ang);
    PSMTXRotRad(rotX, 'X', ang.x);
    PSMTXRotRad(rotY, 'Y', ang.y);
    PSMTXConcat(rotX, rotY, rot);

    pos.z = -camera->distance;
    PSMTXMultVec(rot, &pos, &pos);
    PSVECAdd(&pos, &camera->target, &camera->eye);

    PSMTXMultVec(rot, &up, &pos);
    makeLookAtMatrix(camera->view, &camera->eye, &pos, &camera->target);
}

// .text:0x0008563C size:0x268 mapped:0x806C46D0
void recordsTrophy_updateFixedCamera(TrophyCamera *camera) {
    Mtx rotX;
    Mtx rotY;
    Mtx rot;
    Vec up = { 0.0f, 1.0f, 0.0f };
    Vec ang;
    Vec fwd = { 0.0f, 0.0f, 1.0f };
    f32 cosY;
    f32 sinY;

    camera->pitch = TROPHY_CAMERA_PITCH;
    camera->yaw = 0;
    camera->strafeSpeed = 0.0f;
    camera->distance = 0.0f;

    ang.x = camera->pitch;
    ang.y = camera->yaw;
    ang.z = 0.0f;
    PSVECScale(&ang, ANGLE16_TO_RAD, &ang);
    PSMTXRotRad(rotX, 'X', ang.x);
    PSMTXRotRad(rotY, 'Y', ang.y);
    sinY = rotY[0][2];
    cosY = rotY[0][0];
    PSMTXConcat(rotY, rotX, rot);

    PSMTXMultVec(rot, &fwd, &camera->target);

    moveCamera(camera, sinY, cosY);

    camera->eye.x = trophyCameraPoses[trophyModelLayout].eye.x;
    camera->eye.y = trophyCameraPoses[trophyModelLayout].eye.y;
    camera->eye.z = trophyCameraPoses[trophyModelLayout].eye.z;
    camera->target.x = trophyCameraPoses[trophyModelLayout].target.x;
    camera->target.y = trophyCameraPoses[trophyModelLayout].target.y;
    camera->target.z = trophyCameraPoses[trophyModelLayout].target.z;

    makeLookAtMatrix(camera->view, &camera->eye, &up, &camera->target);
}
