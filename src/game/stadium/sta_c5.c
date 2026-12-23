#include "game/stadium/sta_c5.h"
#include "main/graphics/shadow_blob.h"
#include "game/stadium/stadium_hazards.h"
#include "main/system/merge_sort.h"
#define REP_HEADER_DATA_FN getRepHeaderData_sta_c5
#include "header_rep_data.h"
#include "game/stadium/stadium_framework.h"
#include "game/ball/ball_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "Dolphin/gx.h"
#include "stl/math.h"
#include "Dolphin/rand.h"
#include "game/math/game_math.h"
#include "game/ball/collision_primitives.h"
#include "Dolphin/mtxext.h"
#include "main/graphics/camera_projection.h"
#include "Dolphin/stl.h"
#include "C3/control.h"
#include "Dolphin/os.h"
#include "game/fielding/fielder.h"
#include "C3/actor/actorAnim.h"
#include "main/text/text.h"
#include "main/model/morph_tracks.h"
#include "main/effects/particle_effects.h"
#include "main/effects/dust.h"
#include "main/ui/spani_default.h"
#include "game/stadium/stadium_star.h"
#include "musyx/musyx.h"
#include "game/ball/ball_physics.h"
#include "game/sound/m_sound.h"
#include "main/system/memory_stack.h"
#include "main/model/actor_object.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/system/sub.h"
#include "main/graphics/screen_capture.h"
#include "main/effects/ball_water.h"
#include "main/model/model.h"
#include "C3/actor/act.h"
#include "Dolphin/OS/OSCache.h"
#include "C3/actor.h"
#include "C3/skinning.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "HugeAnimStruct.h"
#include "main/system/main.h"

/* MSL declares fabs as an inline function. The macro in stl/math.h expands to the intrinsic. */
static inline f64 fabsInline(f64 x) {
    return __fabs(x);
}

static inline f32 acosInline(f32 x) {
    return acos(x);
}


// A placement table has DK_PLACEMENT_MAX entries, and one more slot for the DK_PLACEMENT_END after the last.
#define DK_PLACEMENT_MAX 5
// The barrel flight is a Bezier curve with 7 control points, so its degree is 6.
#define DK_BEZIER_POINTS 7
#define DK_BEZIER_DEGREE 6
// A klaptrap zone is a quad: four corners.
#define DK_ZONE_CORNERS 4
// The distortion texture is 16 by 16 texels.
#define DK_NOISE_SIZE 16
// Files in jungleFileTypes.
#define DK_FILE_COUNT 18

#if VERSION >= VERSION_EU
static u32 unusedJungleTextures[3];
#else
static u32 jungleTextures[4];
#endif
static ActorObjectEntry* distortionActor;
#if VERSION >= VERSION_EU
static u8 ambientSoundPaused;
static u32 klaptrapAnimBanks[2];
#else
static u8 lbl_3_bss_B2B4[0x2A8];
#endif
static f32 bezierControlPoints[DK_BEZIER_POINTS * 3];
static u32 bezierFactors[DK_BEZIER_POINTS];
static f32 bezierBasis[DK_BEZIER_POINTS];
static f32 barrelFrameRate;
static u8 cannonCount;
static u8 firstCannonObj;
static u8 barrelObjCount;
static u8 firstBarrelObj;
static u8 klaptrapCount;
static u8 firstKlaptrapObj;
static u8 lowerSurfaceObj;
static u8 firstBarrelActor;
static u8 brokenBarrelActor;
static MorphEffect lowerSurfaceEffect;
static MorphEffect upperSurfaceEffect;
#if VERSION >= VERSION_EU
static u8 lbl_3_bss_B2B4[0x2A8];
static u32 jungleTextures[1];
#else
static u8 ambientSoundPaused;
static u32 klaptrapAnimBanks[2];
#endif
static GXTexObj jungleIndTexObj;
static f32 jungleIndTexMtx[2][3];
static u8* jungleIndTexData;
static u8 noiseDirections[0x200];
static Vec swayTarget;
static f32 zoomTarget;
static f32 zoomOffset;
static f32 zoomVelocity;
static s32 ambientEmitterA;
static s32 ambientEmitterB;
#if VERSION <= VERSION_JP
static u8 lbl_3_bss_AEF8_GYQJ01;
#endif
static void* lbl_3_bss_AEF4;
static s32 lbl_3_bss_AEF0;
static f32 barrelLaunchX;
static u8 stopKlaptrapTask;
static u32 barrelFrame;
static E(u8, BOOL) barrelChanceRolled;
static E(u8, BOOL) barrelLaunchLocked;
static u8 lbl_3_bss_AEE0;

// What each file of the stadium's archive holds. The European release puts the table first in .data.
#define JUNGLE_FILE_TYPES \
    {                                                  \
        STADIUM_FILE_TEXTURES,                         \
        STADIUM_FILE_MODEL_ANIM, /* barrel */          \
        STADIUM_FILE_MODEL_ANIM, /* breaking barrel */ \
        STADIUM_FILE_MODEL, /* cannon */               \
        STADIUM_FILE_MODEL_SKIN, /* klaptrap */        \
        STADIUM_FILE_MODEL, /* upper surface */        \
        STADIUM_FILE_MODEL, /* lower surface */        \
        STADIUM_FILE_MODEL, /* distortion */           \
        STADIUM_FILE_MODEL, /* background */           \
        STADIUM_FILE_COLLISION, /* barrel */           \
        STADIUM_FILE_COLLISION, /* cannon */           \
        STADIUM_FILE_COLLISION, /* klaptrap */         \
        STADIUM_FILE_MORPH, /* upper surface */        \
        STADIUM_FILE_MORPH_TRACKS,                     \
        STADIUM_FILE_MORPH, /* lower surface */        \
        STADIUM_FILE_MORPH_TRACKS,                     \
        STADIUM_FILE_ANIM, /* klaptrap roaming */      \
        STADIUM_FILE_ANIM, /* klaptrap chasing */      \
    }
#if VERSION >= VERSION_EU
static u8 jungleFileTypes[DK_FILE_COUNT] = JUNGLE_FILE_TYPES;
#else
static int barrelRollSfxEmitterId = -1;
#endif

static DKJungleZoneCorner klaptrapZones[3][DK_ZONE_CORNERS] = {
    {{-33.215999603271484f, 75.68699645996094f},
     {-36.50299835205078f, 69.50599670410156f},
     {-12.026000022888184f, 64.41899871826172f},
     {-15.312000274658203f, 58.23899841308594f}},
    {{-9.670000076293945f, 63.58399963378906f},
     {-11.425000190734863f, 57.84700012207031f},
     {16.149999618530273f, 55.689998626708984f},
     {14.395999908447266f, 49.952999114990234f}},
    {{20.2549991607666f, 53.422000885009766f},
     {16.481000900268555f, 58.141998291015625f},
     {34.1879997253418f, 36.8390007019043f},
     {30.415000915527344f, 33.53799819946289f}},
};
#if VERSION >= VERSION_EU
static int barrelRollSfxEmitterId = -1;
#endif

static DKJungleBarrelLauncher barrelLauncherPlacements[DK_PLACEMENT_MAX + 1] = {
    {{32.5359992980957f, 4.0f, 100.625f}, -45.0f, 1, {1, 1, 0}},
    {{-32.5359992980957f, 4.0f, 100.625f}, 45.0f, 1, {1, 1, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 6, {0, 0xFF, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, {0, 0, 0}},
};

static DKJungleBarrelLauncher barrelPlacements[DK_PLACEMENT_MAX + 1] = {
    {{32.5359992980957f, 10.0f, 100.625f}, -45.0f, 0, {1, 1, 0}},
    {{-32.5359992980957f, 10.0f, 100.625f}, 45.0f, 0, {1, 1, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 6, {0, 0xFF, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, {0, 0, 0}},
};

static s32 klaptrapSplashInterval_Turning = 15;
static s32 klaptrapSplashInterval_Walking = 10;
static s32 klaptrapSplashInterval_Chasing = 2;
static f32 klaptrapSplashSize_Turning = 1.0f;
static f32 klaptrapSplashSize_Walking = 1.0f;
static f32 klaptrapSplashSize_Chasing = 1.0f;
static f32 lbl_3_data_1B98C = 0.7f;
static f32 lbl_3_data_1B990 = 0.7f;
static f32 klaptrapSplashHeight = 0.7f;
static s32 barrelSplashInterval = 2;
static f32 barrelSplashHeight = 3.0f;
static f32 lbl_3_data_1B9A0 = 3.0f;

static DKJungleKlaptrapData klaptrapPlacements[DK_PLACEMENT_MAX + 1] = {
    {{-22.621000289916992f, 0.0f, 66.96299743652344f}, 0.0f, 2, 1, 1, 0, 0, {0, 0, 0}},
    {{2.362499952316284f, 0.0f, 56.76850128173828f}, 0.0f, 2, 1, 1, 0, 1, {0, 0, 0}},
    {{25.33449935913086f, 0.0f, 45.84000015258789f}, 0.0f, 2, 1, 1, 0, 2, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 6, 0, 0xFF, 0, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0, 0, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0, 0, 0, {0, 0, 0}},
};

#if VERSION < VERSION_EU
static u8 jungleFileTypes[DK_FILE_COUNT] = JUNGLE_FILE_TYPES;
#endif

static f32 barrelLaunchZ = 48.0f;

static f32 barrelSplashSideOffsets[2][2] = {
    {3.0f, 0.0f},
    {-3.0f, 0.0f},
};

#if VERSION >= VERSION_JP // the demos draw it from the lower water surface, see dkJungle_distortionTask
static DKJungleDrawFuncTable distortionDrawTasks = {
    {
        {0, dkJungle_drawDistortion},
        {0, dkJungle_drawDistortion},
    },
};
#endif

static u8 lbl_3_data_1BA6C = 1;
static u8 pickSwayTarget = 1;
static u8 pickZoomTarget = 1;
static Vec swayOffset = {0.0f, 0.0f, 0.0f};
static Vec swayVelocity = {0.0f, 0.0f, 0.0f};


static inline ActorObjectEntry* getJungleActor(u8 idx) {
    return &hugeAnimStruct.actorTables[3]->entries[idx];
}

// onHit passes three arguments, which dkCannonOnHitByBall does not take.
#ifdef __MWERKS__
#define CANNON_ON_HIT ((void (*)(int, int, void*))dkCannonOnHitByBall)
#else
static void dkCannonOnHit(int idx, int collisionType, void* hit) {
    dkCannonOnHitByBall();
}
#define CANNON_ON_HIT dkCannonOnHit
#endif

// .text:0x000F6FDC size:0x1468 mapped:0x80736070
void loadDKJungle(void** files) {
    u8 barrelTotal;
    StadiumObject* obj;
    u32* ids;
    StadiumObject* entry;
    u8 breakingBarrelActor;
    s32 objIdx;
    u8 done;
    u8 firstActor;
    u8 firstKlaptrapActor;
    u8 actorIdx;
    s32 i;
    u8 propCount;
    u8 klaptrapTotal;
    DKJungleCannon* cannon;
    DKJungleBarrel* barrel;
    u8 cannonActor;
    u8 lowerSurfaceActor;
    ActorObjectEntry* breakingBarrel;
    DKJungleKlaptrap* klaptrap;

    objIdx = 0;
    done = FALSE;
    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    stadiumObjectCollision.updateFunc = dkJungle_updateAmbientSound;
    ambientSoundPaused = 1;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        setStadiumCleanupFunc(dkJungle_requestCleanup);
    }
    stopKlaptrapTask = 0;
    ids = stadiumObjectCollision.fileEntryIndices = _OSAllocFromHeap(4, DK_FILE_COUNT * sizeof(u32));
    processStadiumFileObjects(jungleFileTypes, sizeof(jungleFileTypes), (u8*)files, ids);
    jungleTextures[0] = (u32)files[0];

    klaptrapTotal = 0;
    barrelTotal = 0;
    for (i = 0; i < DK_PLACEMENT_MAX; i++) {
        if (barrelPlacements[i].type == DK_PLACEMENT_END) {
            break;
        }
        barrelTotal++;
    }
    propCount = barrelTotal;
    propCount += 2;
    for (i = 0; i < DK_PLACEMENT_MAX; i++) {
        if (klaptrapPlacements[i].type == DK_PLACEMENT_END) {
            break;
        }
        klaptrapTotal++;
    }
    propCount += klaptrapTotal;
    hugeAnimStruct.actorTables[3] = ActorObjectInitTable((u8)(propCount + 4));
    stadiumObjectCollision.propCount = propCount + 4;

    actorIdx = 0;
    firstBarrelActor = firstActor = actorIdx;
    for (i = 0; i < barrelTotal; actorIdx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], actorIdx, actorIdx, files[ids[1]], 0, 0);
        actorSetAnimBank(getJungleActor(actorIdx), (u32)files[ids[1] + 2]);
    }
    brokenBarrelActor = actorIdx;
    breakingBarrelActor = actorIdx;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], actorIdx, actorIdx, files[ids[2]], 0, 0);
    breakingBarrel = getJungleActor(actorIdx);
    actorSetAnimBank(breakingBarrel, (u32)files[ids[2] + 2]);
    getJungleActor(actorIdx)->loopAnim = 2;
    ACTSetLoop(getJungleActor(actorIdx)->actor, getJungleActor(actorIdx)->loopAnim & 1);
    cannonActor = actorIdx + 1;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], (u8)(actorIdx + 1), (u8)(actorIdx + 1), files[ids[3]], 0, 0);
    actorIdx += 2;
    firstKlaptrapActor = actorIdx;
    for (i = 0; i < klaptrapTotal; actorIdx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], actorIdx, actorIdx, files[ids[4]], 0, (int)files[ids[4] + 2]);
        allocStadiumBoneAnimPipes(getJungleActor(actorIdx));
    }
    initActorObjectEntry(hugeAnimStruct.actorTables[3], actorIdx, actorIdx, files[ids[5]], 0, 0);
    lowerSurfaceActor = actorIdx + 1;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], lowerSurfaceActor, lowerSurfaceActor, files[ids[6]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], (u8)(actorIdx + 2), (u8)(actorIdx + 2), files[ids[7]], 0, 0);
    distortionActor = getJungleActor(actorIdx + 2);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], (u8)(actorIdx + 3), (u8)(actorIdx + 3), files[ids[8]], 0, 0);
    klaptrapAnimBanks[0] = (u32)files[ids[16]];
    klaptrapAnimBanks[1] = (u32)files[ids[17]];
    for (i = 0; i < (u8)(propCount + 4); i++) {
        storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }
    relocateMorphFile(files[ids[14]]);
    bindMorphTracksToActor(files[ids[14]], getJungleActor(lowerSurfaceActor));
    lowerSurfaceEffect.header = files[ids[15]];
    bindMorphFile(files[ids[14]], &lowerSurfaceEffect);
    selectMorphTrack(&lowerSurfaceEffect, 0, 0);
    lowerSurfaceEffect.ctl.speed = 0.3f;
    relocateMorphFile(files[ids[12]]);
    bindMorphTracksToActor(files[ids[12]], getJungleActor(actorIdx));
    upperSurfaceEffect.header = files[ids[13]];
    bindMorphFile(files[ids[12]], &upperSurfaceEffect);
    selectMorphTrack(&upperSurfaceEffect, 0, 0);

    stadiumObjectCollision.objectCount = DK_OBJECT_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(0x20, DK_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.objects, 0, DK_OBJECT_COUNT * sizeof(StadiumObject));
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, DK_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.savedObjects, 0, DK_OBJECT_COUNT * sizeof(StadiumObject));
    obj = stadiumObjectCollision.objects;
    entry = obj;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        firstBarrelObj = 0;
        for (i = 0; i < DK_PLACEMENT_MAX; objIdx++, i++) {
            if (barrelLauncherPlacements[i].type == DK_PLACEMENT_END) {
                break;
            }
            if (barrelPlacements[i].type != 0) {
                break;
            }
            barrel = (DKJungleBarrel*)entry;
            barrel->type = DK_OBJ_BARREL;
            obj->model = &hugeAnimStruct.actorTables[3]->entries[firstActor + i];
            barrel->actorIndices[0] = firstActor + i;
            barrel->actorIndices[1] = breakingBarrelActor;
            obj->triangles = files[ids[9]];
            obj->update = NULL;
            obj->onHit = dkBarrelOnHitByBall;
            obj->hasCollision = obj->isVisible && obj->triangles != NULL;
            barrel->index = i;
            barrel->objectIndex = objIdx;
            dkBarrelReset(barrel);
            obj->fadeByDepth = 1;
            obj->alpha = 0xFF;
            obj->effect = NULL;
            obj->preDraw = NULL;
            obj->facesCamera = 0;
            obj->cameraBone = -1;
            obj->drawPass = 1;
            obj->shadowEnabled = 1;
            entry = ++obj;
            barrelObjCount++;
        }
        done = FALSE;
        initBinomialTable();
    }

    firstCannonObj = objIdx;
    for (i = 0; i < DK_PLACEMENT_MAX; objIdx++, i++) {
        if (barrelLauncherPlacements[i].type == DK_PLACEMENT_END) {
            done = TRUE;
        }
        if (done) {
            for (; i < DK_PLACEMENT_MAX; i++) {
                barrelLauncherPlacements[i].type = DK_PLACEMENT_END;
            }
            break;
        }
        cannon = (DKJungleCannon*)entry;
        cannon->type = DK_OBJ_CANNON;
        cannon->index = i;
        cannon->objectIndex = objIdx;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            cannon->barrel = NULL;
        } else {
            cannon->barrel = (DKJungleBarrel*)&stadiumObjectCollision.objects[firstBarrelObj + i];
            cannon->barrel->cannonYaw = &cannon->yaw;
        }
        cannon->mode = DK_CANNON_IDLE;
        obj->model = getJungleActor(cannonActor);
        obj->triangles = files[ids[10]];
        obj->update = dkJungleBarrelCannonUpdate;
        obj->onHit = CANNON_ON_HIT;
        obj->isVisible = 1;
        obj->hasCollision = obj->isVisible && obj->triangles != NULL;
        dkCannonReset(cannon);
        obj->fadeByDepth = 1;
        obj->alpha = 0xFF;
        obj->effect = NULL;
        obj->preDraw = dkCannonPreDraw;
        obj->facesCamera = 0;
        obj->cameraBone = -1;
        obj->drawPass = 1;
        entry = ++obj;
        cannonCount++;
    }

    done = FALSE;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        firstKlaptrapObj = objIdx;
        for (i = 0; i < DK_PLACEMENT_MAX; i++, objIdx++) {
            if (klaptrapPlacements[i].type == DK_PLACEMENT_END) {
                done = TRUE;
            }
            if (done) {
                for (; i < DK_PLACEMENT_MAX + 1; i++) {
                    klaptrapPlacements[i].type = DK_PLACEMENT_END;
                    klaptrapPlacements[i]._12 = 0xFF;
                }
                break;
            }
            klaptrap = (DKJungleKlaptrap*)entry;
            klaptrap->type = DK_OBJ_KLAPTRAP;
            obj->model = &hugeAnimStruct.actorTables[3]->entries[firstKlaptrapActor + i];
            obj->triangles = files[ids[11]];
            obj->update = dkKlaptrapUpdate;
            obj->onHit = dkKlaptrapOnHitByBall;
            obj->isVisible = 1;
            obj->hasCollision = obj->isVisible && obj->triangles != NULL;
            klaptrap->index = i;
            dkKlaptrapReset(klaptrap);
            obj->fadeByDepth = 1;
            obj->alpha = 0xFF;
            obj->effect = NULL;
            obj->preDraw = NULL;
            obj->facesCamera = 0;
            obj->cameraBone = -1;
            obj->drawPass = 1;
            entry = ++obj;
            klaptrapCount++;
        }
        insertSceneTask(dkKlaptrapAttachedTask, 0x6001);
    }

    entry->type = DK_OBJ_UPPER_SURFACE;
    obj->model = getJungleActor(actorIdx);
    obj->triangles = NULL;
    obj->update = NULL;
    obj->onHit = NULL;
    obj->isVisible = 1;
    obj->hasCollision = obj->isVisible && obj->triangles != NULL;
    ((Control*)obj)->type = 0;
    CTRLSetTranslation((Control*)obj, 0.0f, -0.15f, 0.0f);
    CTRLSetRotation((Control*)obj, 0.0f, 0.0f, 0.0f);
    obj->fadeByDepth = 1;
    obj->alpha = 0xFF;
    obj->effect = &upperSurfaceEffect;
    obj->preDraw = NULL;
    obj->facesCamera = 0;
    obj->cameraBone = -1;
    obj->drawPass = 1;
    lowerSurfaceObj = objIdx + 1;

    obj[1].type = DK_OBJ_LOWER_SURFACE;
    obj[1].model = getJungleActor(lowerSurfaceActor);
    obj[1].triangles = NULL;
    obj[1].update = NULL;
    obj[1].onHit = NULL;
    obj[1].isVisible = 1;
    obj[1].hasCollision = obj[1].isVisible && obj[1].triangles != NULL;
    ((Control*)&obj[1])->type = 0;
    CTRLSetTranslation((Control*)&obj[1], 0.0f, -0.1f, 0.0f);
    CTRLSetRotation((Control*)&obj[1], 0.0f, 0.0f, 0.0f);
    obj[1].fadeByDepth = 1;
    obj[1].alpha = 0xFF;
    obj[1].effect = &lowerSurfaceEffect;
    obj[1].preDraw = DEMO_VALUE(dkJungle_distortionTask, dkJungle_disableZWrite);
    obj[1].postDraw = NULL;
    obj[1].facesCamera = 0;
    obj[1].cameraBone = -1;
    obj[1].drawPass = 1;
#if VERSION >= VERSION_JP // the demos draw the distortion in preDraw
    insertSceneTask(dkJungle_distortionTask, 5);
#endif

    obj[2].type = DK_OBJ_BACKGROUND;
    obj[2].model = getJungleActor(actorIdx + 3);
    obj[2].triangles = NULL;
    obj[2].update = NULL;
    obj[2].onHit = NULL;
    obj[2].isVisible = 1;
    obj[2].hasCollision = obj[2].isVisible && obj[2].triangles != NULL;
    ((Control*)&obj[2])->type = 0;
    CTRLSetTranslation((Control*)&obj[2], 0.0f, -0.2f, 0.0f);
    CTRLSetRotation((Control*)&obj[2], 0.0f, 0.0f, 0.0f);
    obj[2].fadeByDepth = 1;
    obj[2].alpha = 0xFF;
    obj[2].effect = NULL;
    obj[2].preDraw = NULL;
    obj[2].facesCamera = 0;
    obj[2].cameraBone = -1;
    obj[2].drawPass = 1;
    obj[2].customZMode = 1;
    obj[2].zCompare = 1;
    obj[2].zAlways = 0;
    obj[2].zUpdate = 0;

    obj += 3;
    entry = obj;
    objIdx += 3;
    if (stadiumObjectCollision.objectCount > objIdx) {
        for (i = objIdx; i < stadiumObjectCollision.objectCount; i++) {
            entry->type = DK_OBJ_BARREL;
            obj->model = NULL;
            obj->triangles = NULL;
            obj->update = NULL;
            obj->onHit = NULL;
            obj->isVisible = 0;
            obj->hasCollision = 0;
            obj->fadeByDepth = 0;
            ((Control*)obj)->type = 0;
            CTRLSetTranslation((Control*)obj, 0.0f, 0.0f, 0.0f);
            CTRLSetRotation((Control*)obj, 0.0f, 0.0f, 0.0f);
            obj->alpha = 0;
            obj->effect = NULL;
            obj->facesCamera = 0;
            obj->cameraBone = -1;
            entry = ++obj;
        }
    }

    stadiumObjectCollision.hazardBoxes = NULL;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        dkJungle_buildBoundingBoxes();
    }
    dkJungle_initNoiseTexture();
}

// .text:0x000F6FCC size:0x10 mapped:0x80736060
void dkJungle_requestCleanup(void) {
    stopKlaptrapTask = 1;
}

// .text:0x000F6C60 size:0x36C mapped:0x80735CF4
void dkJungle_buildBoundingBoxes(void) {
    s32 box;
    u32 size;

    size = stadiumObjectCollision.objectCount * sizeof(u16) + stadiumObjectCollision.objectCount * sizeof(u32) +
           stadiumObjectCollision.objectCount * sizeof(s32) + stadiumObjectCollision.objectCount * sizeof(Vec) * 2;
    if (stadiumObjectCollision.hazardBoxes == NULL) {
        stadiumObjectCollision.hazardBoxes = _OSAllocFromHeap(4, size);
        stadiumObjectCollision.boxObjectCounts = (s32*)(stadiumObjectCollision.hazardBoxes + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectIndices = (s32*)(stadiumObjectCollision.boxObjectCounts + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectStarts =
            (u16*)(stadiumObjectCollision.boxObjectIndices + stadiumObjectCollision.objectCount);
    }
    memset(stadiumObjectCollision.hazardBoxes, 0, size);
    box = 0;
    if (barrelObjCount != 0) {
        dkJungle_buildBarrelBoundingBox(&box);
    }
    if (cannonCount != 0) {
        dkJungle_buildCannonBoundingBoxes(&box);
    }
    if (klaptrapCount != 0) {
        dkJungle_buildKlaptrapBoundingBoxes(&box);
    }
    stadiumObjectCollision.boundingBoxCount = box;
}

// The bounding box builders below reach a box's max corner through a flat Vec array: hazardBoxes[n].dst
// gives different code.

// .text:0x000F6A94 size:0x1CC mapped:0x80735B28
void dkJungle_buildBarrelBoundingBox(s32* box) {
    Control ctrl;
    Mtx m;
    u16 start;
    s32 slot;
    int i;
    StadiumMeshData* mesh;

    // BUG: reads element -1 of both arrays, as this is the first box. Harmless: those are the ends of the
    // zeroed boxObjectIndices and hazardBoxes.
    start = stadiumObjectCollision.boxObjectStarts[*box - 1] + stadiumObjectCollision.boxObjectCounts[*box - 1];
    stadiumObjectCollision.boxObjectStarts[*box] = start;
    slot = start;
    for (i = 0; i < barrelObjCount; i++) {
        stadiumObjectCollision.boxObjectIndices[slot] = firstBarrelObj + i;
        slot++;
        stadiumObjectCollision.boxObjectCounts[*box]++;
    }
    initBoundingBoxLimits();
    mesh = (StadiumMeshData*)stadiumObjectCollision.objects[firstBarrelObj].triangles;
    ctrl.type = 0;
    CTRLSetTranslation(&ctrl, -50.0f, 0.0f, 40.0f);
    CTRLBuildMatrix(&ctrl, m);
    transformVectorsUpdateBoundingBox(m, mesh);
    ctrl.type = 0;
    CTRLSetTranslation(&ctrl, 50.0f, -20.0f, 95.0f);
    CTRLBuildMatrix(&ctrl, m);
    transformVectorsUpdateBoundingBox(m, mesh);
    if ((u32)stadiumObjectCollision.boxObjectCounts[*box] != 0) {
        storeBoundingBoxCoordinates(&stadiumObjectCollision.hazardBoxes[*box].src,
                                    (Vec*)stadiumObjectCollision.hazardBoxes + (*box * 2 + 1));
        (*box)++;
    }
}

// .text:0x000F6938 size:0x15C mapped:0x807359CC
void dkJungle_buildCannonBoundingBoxes(s32* box) {
    Control ctrl;
    Mtx mtx;
    int i;

    for (i = 0; i < cannonCount; i++) {
        u16 slot;
        int objIdx;
        StadiumObject* obj;
        StadiumMeshData* mesh;
        DKJungleBarrelLauncher* launcher;
        int boxIdx = *box;

        slot = stadiumObjectCollision.boxObjectStarts[boxIdx - 1] + stadiumObjectCollision.boxObjectCounts[boxIdx - 1];
        stadiumObjectCollision.boxObjectStarts[boxIdx] = slot;
        objIdx = firstCannonObj + i;
        stadiumObjectCollision.boxObjectIndices[slot] = objIdx;
        stadiumObjectCollision.boxObjectCounts[*box]++;
        obj = stadiumObjectCollision.objects + objIdx;
        mesh = (StadiumMeshData*)obj->triangles;
        ctrl.type = 0;
        launcher = &barrelLauncherPlacements[obj->index];
        CTRLSetTranslation(&ctrl, launcher->pos.x, -launcher->pos.y, launcher->pos.z);
        CTRLSetScale(&ctrl, 1.5f, 1.5f, 1.5f);
        CTRLBuildMatrix(&ctrl, mtx);
        initBoundingBoxLimits();
        transformVectorsUpdateBoundingBox(mtx, mesh);
        storeBoundingBoxCoordinates(&stadiumObjectCollision.hazardBoxes[*box].src,
                                    (Vec*)stadiumObjectCollision.hazardBoxes + (*box * 2 + 1));
        (*box)++;
    }
}

// .text:0x000F66C8 size:0x270 mapped:0x8073575C
void dkJungle_buildKlaptrapBoundingBoxes(s32* box) {
    Control ctrl UNSET({ 0 }); // BUG: type is never cleared, so leftover stack data can add a rotation or scale.
    Mtx m;
    int i;

    initBoundingBoxLimits();
    for (i = 0; i < klaptrapCount; i++) {
        u16 slot;
        int objIdx;
        StadiumMeshData* mesh;
        int j;
        f32 minZ, maxZ, minX, maxX;
        StadiumObject* obj;

        slot = stadiumObjectCollision.boxObjectStarts[*box] =
            stadiumObjectCollision.boxObjectStarts[*box - 1] + stadiumObjectCollision.boxObjectCounts[*box - 1];
        objIdx = firstKlaptrapObj + i;
        stadiumObjectCollision.boxObjectIndices[slot] = objIdx;
        stadiumObjectCollision.boxObjectCounts[*box]++;
        obj = &stadiumObjectCollision.objects[objIdx];
        minX = maxX = klaptrapZones[obj->index][0].x;
        minZ = maxZ = klaptrapZones[obj->index][0].z;
        for (j = 1; j < DK_ZONE_CORNERS; j++) {
            DKJungleZoneCorner* corner = &klaptrapZones[obj->index][j];

            if (minX > corner->x) {
                minX = corner->x;
            } else if (maxX < corner->x) {
                maxX = corner->x;
            }
            if (minZ > corner->z) {
                minZ = corner->z;
            } else if (maxZ < corner->z) {
                maxZ = corner->z;
            }
        }
        mesh = (StadiumMeshData*)stadiumObjectCollision.objects[firstKlaptrapObj].triangles;
        CTRLSetTranslation(&ctrl, minX, 0.0f, maxZ);
        CTRLBuildMatrix(&ctrl, m);
        transformVectorsUpdateBoundingBox(m, mesh);
        CTRLSetTranslation(&ctrl, maxX, -5.0f, minZ);
        CTRLBuildMatrix(&ctrl, m);
        transformVectorsUpdateBoundingBox(m, mesh);
        storeBoundingBoxCoordinates(&stadiumObjectCollision.hazardBoxes[*box].src,
                                    (Vec*)stadiumObjectCollision.hazardBoxes + (*box * 2 + 1));
        (*box)++;
        initBoundingBoxLimits();
    }
}

// .text:0x000F65C8 size:0x100 mapped:0x8073565C
void dkJungle_buildSurfaceBoundingBox_unused(s32* box) {
    Control ctrl;
    Mtx m;
    u16 slot;
    StadiumObject* obj = &stadiumObjectCollision.objects[lowerSurfaceObj];
    StadiumMeshData* mesh;

    slot = stadiumObjectCollision.boxObjectStarts[*box - 1] + stadiumObjectCollision.boxObjectCounts[*box - 1];
    stadiumObjectCollision.boxObjectStarts[*box] = slot;
    stadiumObjectCollision.boxObjectIndices[slot] = lowerSurfaceObj;
    stadiumObjectCollision.boxObjectCounts[*box]++;
    mesh = (StadiumMeshData*)obj->triangles;
    ctrl.type = 0;
    CTRLBuildMatrix(&ctrl, m);
    transformVectorsUpdateBoundingBox(m, mesh);
    storeBoundingBoxCoordinates(&stadiumObjectCollision.hazardBoxes[*box].src,
                                (Vec*)stadiumObjectCollision.hazardBoxes + (*box * 2 + 1));
    (*box)++;
}

// .text:0x000F6504 size:0xC4 mapped:0x80735598
TriangleGroup* dkJungle_getHazardTriangles(int objIdx, Mtx mtx) {
    StadiumObject* obj = &stadiumObjectCollision.objects[objIdx];

    if (obj->type == DK_OBJ_KLAPTRAP) {
        if (((DKJungleKlaptrap*)obj)->state < DK_KLAPTRAP_ATTACHED && g_Ball.ballState != BALL_STATE_HELD) {
            CTRLBuildMatrix((Control*)obj, mtx);
        } else {
            return NULL;
        }
    } else if (obj->type == DK_OBJ_BARREL) {
        if (((DKJungleBarrel*)obj)->state == DK_BARREL_BREAKING) {
            return NULL;
        }
        if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
            return NULL;
        }
        CTRLBuildMatrix((Control*)obj, mtx);
    } else {
        CTRLBuildMatrix((Control*)obj, mtx);
    }
    return stadiumObjectCollision.objects[objIdx].triangles;
}

// .text:0x000F6084 size:0x480 mapped:0x80735118
void dkJungle_sortObjects(Mtx view, StadiumDrawOrder* entries) {
    Vec pos;
    StadiumDrawOrder swap;
    // BUG: the first test for the lower surface reads its kind from the view matrix instead of the last
    // object. The later ones use the current object.
    uptr shadowBase = (uptr)view;
    StadiumObject* obj;
    DKJungleCannon* cannon;
    void* scratch;
    s32 i;
    s32 count;
    s32 back;
    u32 cannonEntry;
    u32 barrelEntry;

    if (stadiumObjectCollision.gameStatusIsLiveBall != 0) {
        count = 0;
        obj = &stadiumObjectCollision.objects[stadiumObjectCollision.objectCount - 1];
        i = stadiumObjectCollision.objectCount - 1;
        do {
            if (!obj->isVisible) {
                entries[count].depth = -512.0f;
                entries[count].index = i;
                count++;
            }
            obj--;
        } while (i-- != 0);
        obj = &stadiumObjectCollision.objects[stadiumObjectCollision.objectCount - 1];
        i = stadiumObjectCollision.objectCount - 1;
        back = i;
        do {
            if (obj->isVisible) {
                if (*(const u8*)(shadowBase + 0x9D) == DK_OBJ_LOWER_SURFACE) {
                    entries[stadiumObjectCollision.objectCount - 1].depth = -1.0f;
                    entries[stadiumObjectCollision.objectCount - 1].index = i;
                } else if (obj->fadeByDepth) {
                    CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
                    PSMTXMultVec(view, &pos, &pos);
                    back--;
                    entries[back].depth = pos.z;
                    entries[back].index = i;
                } else {
                    entries[count].depth = -512.0f;
                    entries[count].index = i;
                    count++;
                }
            }
            obj--;
            shadowBase = (uptr)obj;
        } while (i-- != 0);
        scratch = allocateAlignedMemoryBlock(32, (stadiumObjectCollision.objectCount - back) * sizeof(StadiumDrawOrder));
        mergeSort(&entries[back], scratch, stadiumObjectCollision.objectCount - back, sizeof(StadiumDrawOrder),
                  (SortCompareFn)dkJungle_compareF32);
        freeAlignedMemoryBlock(scratch);
        for (i = 0; i < cannonCount; i++) {
            cannon = (DKJungleCannon*)&stadiumObjectCollision.objects[firstCannonObj + i];
            cannonEntry = dkJungle_findObjectIndexById(cannon->objectIndex);
            barrelEntry = dkJungle_findObjectIndexById(cannon->barrel->objectIndex);
            if (cannonEntry > barrelEntry) {
                swap = entries[cannonEntry];
                entries[cannonEntry] = entries[barrelEntry];
                entries[barrelEntry] = swap;
            }
        }
        dkJungle_fadeObjectsInFrontOfBall(view);
    } else {
        obj = stadiumObjectCollision.objects;
        for (i = 0; i < (s32)stadiumObjectCollision.objectCount; i++) {
            CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
            entries[i].depth = 1.0f;
            entries[i].index = i;
        }
    }
}

// .text:0x000F5F4C size:0x138 mapped:0x80734FE0
void dkJungle_fadeObjectsInFrontOfBall(Mtx view) {
    Vec ball;
    StadiumDrawOrder* entry;
    StadiumObject* obj;
    u32 i;

    memcpy(&ball, &g_Ball, sizeof(ball));
    PSMTXMultVec(view, &ball, &ball);
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        entry = &stadiumObjectCollision.drawOrder[i];
        obj = &stadiumObjectCollision.objects[entry->index];
        if (obj->isVisible) {
            if (obj->type == DK_OBJ_CANNON) {
                entry->depth = 1.0f;
            } else if (entry->depth < 2.0f + ball.z) {
                entry->depth = 1.0f;
            } else if (entry->depth > 10.0f + ball.z) {
                entry->depth = 0.25f;
            } else {
                entry->depth = 1.0 - 0.75f * ((entry->depth - (2.0f + ball.z)) / 8.0f);
            }
        }
    }
}

// .text:0x000F5F28 size:0x24 mapped:0x80734FBC
int dkJungle_compareF32(const f32* a, const f32* b) {
    f32 x = *a;
    f32 y = *b;
    if (x < y) {
        return -1;
    }
    return x > y;
}

// .text:0x000F5EFC size:0x2C mapped:0x80734F90
int dkJungle_compareU32(const u32* a, const u32* b) {
    if (*a < *b) {
        return -1;
    }
    return *a > *b;
}

// .text:0x000F5E78 size:0x84 mapped:0x80734F0C
int dkJungle_findObjectIndexById(u8 id) {
    u32 i;
    for (i = stadiumObjectCollision.objectCount; i != 0; i--) {
        if (stadiumObjectCollision.drawOrder[i - 1].index == id) {
            return i - 1;
        }
    }
    OSPanic("sta_c5.c", EU_VALUE(1609, DEMO_VALUE(1585, 1591)), "//OZ \x96\xDF\x82\xE8\x92\x6C\x82\xAA\x82\xA0\x82\xE8\x82\xDC\x82\xB9\x82\xF1\n");
    return 0;
}

// .text:0x000F5C30 size:0x248 mapped:0x80734CC4
void dkCannonReset(DKJungleCannon* cannon) {
    DKJungleCannonEmitter* emitter;

    cannon->pos.x = barrelLauncherPlacements[cannon->index].pos.x;
    cannon->pos.y = barrelLauncherPlacements[cannon->index].pos.y;
    cannon->pos.z = barrelLauncherPlacements[cannon->index].pos.z;
    cannon->yaw = -barrelLauncherPlacements[cannon->index].rotY;
    cannon->ctrlType = 0;
    CTRLSetTranslation((Control*)cannon, cannon->pos.x, -cannon->pos.y, cannon->pos.z);
    CTRLSetRotation((Control*)cannon, 0.0f, cannon->yaw, 0.0f);
    cannon->vel.x = cannon->vel.y = cannon->vel.z = 0.0f;

    emitter = cannon->emitter;
    if (emitter != NULL) {
        if (emitter->update != 0) {
            freeParticleEffect(emitter);
            cannon->emitter = NULL;
        } else {
            cannon->emitter = NULL;
        }
    }

    if (cannon->barrel != NULL) {
        dkBarrelReset(cannon->barrel);
    }

    cannon->isReset = 1;
    cannon->mode = DK_CANNON_IDLE;
    if (barrelRollSfxEmitterId != -1) {
        updateAndRemoveStadiumEmitter(barrelRollSfxEmitterId);
        barrelRollSfxEmitterId = -1;
    }
}

// .text:0x000F56CC size:0x564 mapped:0x80734760
void dkJungleBarrelCannonUpdate(StadiumObject* o) {
    DKJungleCannon* cannon = (DKJungleCannon*)o;
    u32 status;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        return;
    }
    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_INNING_TRANSITION) {
        dkCannonReset(cannon);
        cannon->update = dkJungleBarrelCannonCutsceneUpdate;
    } else if (status != GAME_STATUS_LIVE_BALL) {
        if (status == GAME_STATUS_DEFAULT) {
            dkCannonReset(cannon);
        }
        if (barrelLaunchLocked) {
            barrelLaunchLocked = FALSE;
        }
        if (barrelChanceRolled) {
            barrelChanceRolled = FALSE;
        }
    } else {
        if (cannon->isReset != 0) {
            cannon->isReset = 0;
        }
        if (cannon->barrel != NULL) {
            dkBarrelUpdate(cannon->barrel);
        }
        switch (cannon->mode) {
        case DK_CANNON_IDLE:
        case DK_CANNON_FIRE_ON_FALL:
        case DK_CANNON_FIRE_ON_PASS:
            dkCannonUpdateFiring(cannon);
            break;
        case DK_CANNON_RECOIL:
            dkCannonRecoilUpdate(cannon);
            break;
        }
    }
}

static inline void chooseBarrelLauncher(int* launchers);

// .text:0x000F4FBC size:0x710 mapped:0x80734050
void dkCannonUpdateFiring(DKJungleCannon* cannon) {
    Vec target;
    Vec targetDir;
    Vec forward = {0.0f, 0.0f, -1.0f};
    f32 dot;
    f32 angle;
    f32 dist;
    int launchers;

    if (!g_Ball.deadBallReason) {
        target.x = g_Ball.ballPosition.x - cannon->pos.x;
        target.y = 0.0f;
        target.z = g_Ball.ballPosition.z - cannon->pos.z;
        PSVECNormalize(&target, &target);
        dot = PSVECDotProduct(&target, &forward);
#if VERSION >= VERSION_JP // the demos don't clamp the cosine
        if (dot > 1.0f) {
            dot = 1.0f;
        } else if (dot < -1.0f) {
            dot = -1.0f;
        }
#endif
        angle = 57.29578f * (f32)acos(dot);
        if (angle > 90.0f) {
            angle = 90.0f;
        }
        if (target.x < 0.0f) {
            angle = 360.0f - angle;
        }
        cannon->yaw = -angle;
        CTRLSetRotation((Control*)cannon, 0.0f, cannon->yaw, 0.0f);
    }

    switch (cannon->mode) {
    case DK_CANNON_IDLE:
#if VERSION >= VERSION_JP // in the demos the cannon can still fire after the ball is fielded
        if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
            break;
        }
#endif
        if (!barrelChanceRolled) {
            barrelChanceRolled = TRUE;
            if (rng(100) + 1 > 63) {
                barrelLaunchLocked = TRUE;
            }
        }
        if (!barrelLaunchLocked) {
            chooseBarrelLauncher(&launchers);
            barrelLaunchLocked = TRUE;
        }
        break;
    case DK_CANNON_FIRE_ON_FALL:
        if (g_Ball.physicsSubstruct.velocity.y < 0.0f) {
            cannon->barrel->state = DK_BARREL_ROLLING;
            dkCannonStartRecoil(cannon);
            cannon->mode = DK_CANNON_RECOIL;
            target.x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
            target.y = 0.0f;
            target.z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
            dist = PSVECMag(&target);
            if (dist > 68.0f) {
                PSVECNormalize(&target, &targetDir);
                PSVECScale(&targetDir, 68.0f, &target);
            }
            if (dist < 52.0f) {
                PSVECNormalize(&target, &targetDir);
                PSVECScale(&targetDir, 52.0f, &target);
            }
            dkBarrelLaunch(cannon->barrel, target.x, target.z);
            playStadiumHazardSound(DK_SOUND_CANNON_FIRE);
        }
        break;
    case DK_CANNON_FIRE_ON_PASS:
        target.x = g_Ball.ballPosition.x;
        target.y = 0.0f;
        target.z = g_Ball.ballPosition.z;
        if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
            cannon->mode = DK_CANNON_IDLE;
            break;
        }
        if (PSVECMag(&target) > 52.0f) {
            if (target.z < 45.0f) {
                target.z = 45.0f;
            }
            dkBarrelLaunch(cannon->barrel, target.x, target.z);
            dkCannonStartRecoil(cannon);
            cannon->barrel->state = DK_BARREL_ROLLING;
            cannon->mode = DK_CANNON_RECOIL;
            playStadiumHazardSound(DK_SOUND_CANNON_FIRE);
        }
        break;
    }
}

static const Vec dkForward = {0.0f, 0.0f, 1.0f};

static inline void armCannonForLanding(int* launchers, Vec* dir, f32 angle, f32 dist, u8* i, u8* accum) {
    f32 t;
    u8 roll;
    DKJungleCannon* cannon;

    if (angle < 18.0f) {
        roll = rng(100);
        *launchers = cannonCount;
        while (roll / *accum != 0) {
            *accum += 100 / *launchers;
            (*i)++;
        }
        cannon = (DKJungleCannon*)&stadiumObjectCollision.objects[*i + firstCannonObj];
    } else if (dir->x < 0.0f) {
        cannon = (DKJungleCannon*)&stadiumObjectCollision.objects[firstCannonObj];
    } else {
        cannon = (DKJungleCannon*)&stadiumObjectCollision.objects[firstCannonObj + 1];
    }

    t = angle / 45.0f;
    if (!(dist > 90.0 * (1.0 - t) + 73.0f * t)) {
        if (dist > 52.0f) {
            cannon->mode = DK_CANNON_FIRE_ON_FALL;
        } else {
            cannon->mode = DK_CANNON_FIRE_ON_PASS;
        }
    }
}

static inline void getBallLandingDistAndAngle(Vec* landing, Vec* dir, Vec* forward, f32* dist, f32* angle) {
    landing->x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
    landing->y = 0.0f;
    landing->z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
    PSVECNormalize(landing, dir);
    *dist = PSVECMag(landing);
    *angle = 57.29578f * (f32)acos(PSVECDotProduct(dir, forward));
}

static inline void chooseBarrelLauncher(int* launchers) {
    Vec landing;
    Vec dir;
    Vec forward = dkForward;
    u8 accum = 100 / cannonCount;
    u8 i = 0;
    f32 dist;
    f32 angle;

    getBallLandingDistAndAngle(&landing, &dir, &forward, &dist, &angle);
    armCannonForLanding(launchers, &dir, angle, dist, &i, &accum);
}

// .text:0x000F4DAC size:0x210 mapped:0x80733E40
void chooseBarrelLauncher_unused(void) {
    int launchers;
    Vec landing;
    Vec dir;
    Vec forward = dkForward;
    u8 accum = 100 / cannonCount;
    u8 i = 0;
    f32 dist;
    f32 angle;

    getBallLandingDistAndAngle(&landing, &dir, &forward, &dist, &angle);
    armCannonForLanding(&launchers, &dir, angle, dist, &i, &accum);
}

// .text:0x000F4D00 size:0xAC mapped:0x80733D94
void dkCannonRecoilUpdate_unused(DKJungleCannon* cannon) {
    Vec toLauncher;
    Vec launcherPos;

    PSVECAdd(&cannon->pos, &cannon->vel, &cannon->pos);
    CTRLSetTranslation((Control*)cannon, cannon->pos.x, -cannon->pos.y, cannon->pos.z);
    launcherPos.x = barrelLauncherPlacements[cannon->index].pos.x;
    launcherPos.y = barrelLauncherPlacements[cannon->index].pos.y;
    launcherPos.z = barrelLauncherPlacements[cannon->index].pos.z;
    PSVECSubtract(&launcherPos, &cannon->pos, &toLauncher);
    cannon->vel.x = 0.2f * toLauncher.x;
    cannon->vel.z = 0.2f * toLauncher.z;
}

// .text:0x000F4C4C size:0xB4 mapped:0x80733CE0
void dkCannonStartRecoil(DKJungleCannon* cannon) {
    f32 rad = cannon->yaw;
    f32 angle;
    f32 c;

    rad = -rad;
    angle = 0.017453292f * rad;

    cannon->vel.x = 3.0f * (f32)sin(angle);
    cannon->vel.y = 0.0f;
    c = (f32)cos(angle);
    cannon->vel.z = -c * 3.0f;
    PSVECScale(&cannon->vel, -1.0f, &cannon->vel);
}

// .text:0x000F4BA0 size:0xAC mapped:0x80733C34
void dkCannonRecoilUpdate(DKJungleCannon* cannon) {
    Vec launcherPos;
    Vec toLauncher;

    PSVECAdd(&cannon->pos, &cannon->vel, &cannon->pos);
    CTRLSetTranslation((Control*)cannon, cannon->pos.x, -cannon->pos.y, cannon->pos.z);
    launcherPos.x = barrelLauncherPlacements[cannon->index].pos.x;
    launcherPos.y = barrelLauncherPlacements[cannon->index].pos.y;
    launcherPos.z = barrelLauncherPlacements[cannon->index].pos.z;
    PSVECSubtract(&launcherPos, &cannon->pos, &toLauncher);
    cannon->vel.x = 0.2f * toLauncher.x;
    cannon->vel.z = 0.2f * toLauncher.z;
}

// .text:0x000F46A0 size:0x500 mapped:0x80733734
void dkJungleBarrelCannonCutsceneUpdate(StadiumObject* o) {
    DKJungleCannon* cannon = (DKJungleCannon*)o;
    Vec toTarget;
    Vec forward = {0.0f, 0.0f, -1.0f};
    Vec up = {0.0f, 1.0f, 0.0f};
    f32 angle;

    toTarget.x = barrelLaunchX - cannon->pos.x;
    toTarget.y = 0.0f;
    toTarget.z = barrelLaunchZ - cannon->pos.z;
    PSVECNormalize(&toTarget, &toTarget);
    angle = 57.29578f * (f32)acos(PSVECDotProduct(&toTarget, &forward));
    if (toTarget.x < 0.0f) {
        angle = 360.0f - angle;
    }
    cannon->yaw = -angle;
    CTRLSetRotation((Control*)cannon, 0.0f, cannon->yaw, 0.0f);

    if (g_GameLogic.gameStatus != GAME_STATUS_INNING_TRANSITION) {
        dkCannonReset(cannon);
        cannon->update = dkJungleBarrelCannonUpdate;
    } else {
        dkBarrelUpdate(cannon->barrel);
        switch (cannon->mode) {
        case DK_CANNON_IDLE:
            if (!barrelLaunchLocked) {
                dkBarrelLaunch(cannon->barrel, barrelLaunchX, barrelLaunchZ);
                dkCannonStartRecoil(cannon);
                cannon->barrel->state = DK_BARREL_ROLLING;
                cannon->mode = DK_CANNON_RECOIL;
                barrelLaunchLocked = TRUE;
                playStadiumHazardSound(DK_SOUND_CANNON_FIRE);
            }
            break;
        case DK_CANNON_RECOIL:
            dkCannonRecoilUpdate(cannon);
            if (cannon->barrel->state == DK_BARREL_LOADED) {
                barrelLaunchLocked = FALSE;
            }
            break;
        }
    }
}

// .text:0x000F469C size:0x4 mapped:0x80733730
void dkCannonPreDraw(StadiumObject* obj) {
    return;
}

// .text:0x000F466C size:0x30 mapped:0x80733700
void dkCannonOnHitByBall(void) {
    processFielderAutoCatch();
    g_FieldingLogic.knockoutFinished = 1;
}

// .text:0x000F42A0 size:0x3CC mapped:0x80733334
void dkBarrelSpawnSmoke(void) {
    DKJungleSmokeEmitter* emitter = allocParticleEffect((void*)dkBarrelSmokeUpdate, PARTICLE_PRIORITY_DEFAULT, 0, 8, 1, 0);

    if (emitter != NULL) {
        dkBarrelSmokeInit(emitter);
    }
}

#define SMOKE_FRAMES 500
#define SMOKE_GROW_FRAMES 5

#if VERSION >= VERSION_EU
static inline void scaleParticleFrames(DKJungleSmokeParticle* p) {
    if (g_System.is50Hz) {
        p->startDelay *= 50.0f / 60.0f;
        p->index *= 50.0f / 60.0f;
        p->framesLeft *= 50.0f / 60.0f;
    }
}
#endif

// .text:0x000F3EFC size:0x3A4 mapped:0x80732F90
void dkBarrelSmokeInit(DKJungleSmokeEmitter* emitter) {
    DKJungleSmokeParticle* p = emitter->particles;
    u8 i = 0;

    emitter->texture = jungleTextures[0];
    for (; p != NULL; p = p->next) {
        p->width = p->height = 10.0f;
        p->vel.x = p->vel.z = 0.0f;
        p->vel.y = -0.05f;
        p->pos.x = bezierControlPoints[0] + (f64)(rand() % 600 - 300) / 100.0;
        p->pos.y = -16.5 + (f64)(rand() % 600 - 300) / 100.0;
        p->pos.z = bezierControlPoints[2] + (f64)(rand() % 600 - 300) / 100.0;
        p->burstSize = 25.0 + (f32)(rand() % 300 - 150) / 10.0f;
        p->finalSize = 40.0 + (f32)(rand() % 300 - 150) / 10.0f;
        p->index = i;
        p->startDelay = i;
        p->color[2] = 0xFF;
        p->color[1] = 0xFF;
        p->color[0] = 0xFF;
        p->alpha = 0;
        p->framesLeft = SMOKE_FRAMES - p->index;
#if VERSION >= VERSION_EU
        scaleParticleFrames(p);
#endif
        p->spinSpeed = 0.3 + (f32)(rand() % 50) / 100.0f;
        p->angle = 0.0f;
        p->spinDir = (f32)(1 - rand() % 2 * 2);
        i++;
        p->_4D = 0xF;
        p->_4E = 0;
    }
}

// .text:0x000F3CD0 size:0x22C mapped:0x80732D64
BOOL dkBarrelSmokeUpdate(DKJungleSmokeEmitter* emitter) {
    DKJungleSmokeParticle* p = emitter->particles;
    int alive = 0;
#if VERSION >= VERSION_EU
    s32 growFrames = SMOKE_GROW_FRAMES;
    s32 frames = SMOKE_FRAMES;

    if (g_System.is50Hz) {
        growFrames *= 50.0f / 60.0f;
        frames *= 50.0f / 60.0f;
    }
#else
#define growFrames SMOKE_GROW_FRAMES
#define frames SMOKE_FRAMES
#endif

    sortParticleGroupByDepth((struct ParticleGroup*)emitter);
    do {
        if (p->startDelay <= 0 && p->framesLeft != 0) {
            setParticleXform(p->width, p->height, p->angle);
            drawParticleQuad(p, emitter->texture);
            if (-p->startDelay < growFrames) {
                p->width += (p->burstSize - 10.0) / growFrames;
                p->height = p->width;
                p->alpha += 60.0 / growFrames;
            } else {
                p->width = p->width + (p->finalSize - p->burstSize) / (f32)(frames - growFrames);
                p->height = p->width;
                p->alpha = p->alpha + -60.0 / (frames - p->index - growFrames);
                if (p->alpha >= 0x3C) {
                    p->alpha = 0;
                }
            }
            p->pos.x += p->vel.x;
            p->pos.y += p->vel.y;
            p->pos.z += p->vel.z;
            p->angle = p->spinSpeed * p->spinDir + p->angle;
            p->framesLeft--;
        }
        p->startDelay--;
        if (p->framesLeft != 0) {
            alive++;
        }
        p = p->next;
    } while (p != NULL);
    return alive == 0;
}
#if VERSION < VERSION_EU
#undef growFrames
#undef frames
#endif

// .text:0x000F3BB0 size:0x120 mapped:0x80732C44
void dkBarrelReset(DKJungleBarrel* obj) {
    dkBarrelMoveToLauncher(obj);
    obj->state = DK_BARREL_LOADED;
    obj->isVisible = 1;
    obj->model = &hugeAnimStruct.actorTables[3]->entries[firstBarrelActor + obj->index];
    obj->splashTimer = 0;
    obj->isReset = 1;
}

// .text:0x000F3AE0 size:0xD0 mapped:0x80732B74
void dkBarrelMoveToLauncher(DKJungleBarrel* obj) {
    obj->launcherX = barrelLauncherPlacements[obj->index].pos.x;
    obj->launcherZ = barrelLauncherPlacements[obj->index].pos.z;
    dkBarrelSetTransform(obj, obj->launcherX, 10.0f, obj->launcherZ, -barrelLauncherPlacements[obj->index].rotY);
}

// .text:0x000F3A5C size:0x84 mapped:0x80732AF0
void dkBarrelSetTransform(DKJungleBarrel* obj, f32 x, f32 y, f32 z, f32 angle) {
    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
    obj->yaw = angle;
    obj->ctrlType = 0;
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, angle, 0.0f);
}

// .text:0x000F3A04 size:0x58 mapped:0x80732A98
void fn_3_F3A04(StadiumObject* obj) {
    Actor* actor = obj->model->actor;
    u32 i;
    for (i = 0; i < actor->totalBones; i++) {
    }
}

// .text:0x000F38D4 size:0x130 mapped:0x80732968
void initBinomialTable(void) {
    u32 i;

    for (i = 0; i < DK_BEZIER_POINTS; i++) {
        bezierFactors[i] = binomialCoefficient(DK_BEZIER_DEGREE, i);
    }
}

// .text:0x000F37BC size:0x118 mapped:0x80732850
u32 binomialCoefficient(u32 n, u32 k) {
    u32 result = 1;
    u32 i;

    for (i = 1; i <= k; i++) {
        result = result * (n - i + 1) / i;
    }
    return result;
}

// .text:0x000F31E0 size:0x5DC mapped:0x80732274
void dkBarrelLaunch(DKJungleBarrel* barrel, f32 x, f32 z) {
    f32 frameScale = FRAME_SCALE;

    barrelFrameRate = 0.01f;
    barrel->velY = SCALE_TO_FRAME(0.7f, frameScale);
    dkBarrelSetPath(barrel, x, z);
    dkBarrelSpawnSmoke();
    dkBarrelSetTransform(barrel, bezierControlPoints[0], 16.5f, bezierControlPoints[2], *barrel->cannonYaw);
    barrelFrame = 0;
}

// .text:0x000F2FFC size:0x1E4 mapped:0x80732090
void dkBarrelSetPath(DKJungleBarrel* barrel, f32 x, f32 z) {
    Vec dir;
    s8 sign;

    sign = (x - barrel->launcherX) / fabsInline(x - barrel->launcherX);
    if (sign == 0) {
        sign = -(barrel->launcherX / fabsInline(barrel->launcherX));
    }
    dir.x = x - barrel->launcherX;
    dir.y = 0.0f;
    dir.z = z - barrel->launcherZ;
    PSVECNormalize(&dir, &dir);
    bezierControlPoints[0] = 10.0f * dir.x + barrel->launcherX;
    bezierControlPoints[1] = 0.0f;
    bezierControlPoints[2] = 10.0f * dir.z + barrel->launcherZ;
    bezierControlPoints[3] = 0.33333334f * (x - barrel->launcherX) + barrel->launcherX;
    bezierControlPoints[4] = 0.0f;
    bezierControlPoints[5] = 0.33333334f * (z - barrel->launcherZ) + barrel->launcherZ;
    bezierControlPoints[6] = 0.6666667f * (x - barrel->launcherX) + barrel->launcherX;
    bezierControlPoints[7] = 0.0f;
    bezierControlPoints[8] = 0.6666667f * (z - barrel->launcherZ) + barrel->launcherZ;
    bezierControlPoints[9] = x;
    bezierControlPoints[10] = 0.0f;
    bezierControlPoints[11] = z;
    bezierControlPoints[12] = x + ((f32)(sign * 80) - x) / 3.0f;
    bezierControlPoints[13] = 0.0f;
    bezierControlPoints[14] = z;
    bezierControlPoints[15] = x + 2.0f * ((f32)(sign * 80) - x) / 3.0f;
    bezierControlPoints[16] = 0.0f;
    bezierControlPoints[17] = z;
    bezierControlPoints[18] = (f32)(sign * 80);
    bezierControlPoints[19] = 0.0f;
    bezierControlPoints[20] = z;
}

static inline void checkBarrelKlaptrapCollision(DKJungleBarrel* barrel, DKJungleKlaptrap* klaptrap) {
    f32 alongX;
    f32 sinB;
    Vec v;
    f32 alongZ;
    f32 sinA;
    f32 cosA;

    sin(-(0.017453292f * barrel->yaw));
    cos(-(0.017453292f * barrel->yaw));
    PSVECSubtract(&klaptrap->pos, &barrel->pos, &v);
    v.y = 0.0f;
    cosA = (f32)cos(-(0.017453292f * barrel->yaw));
    sinA = (f32)sin(-(0.017453292f * barrel->yaw));
    sinB = (f32)sin(-(0.017453292f * barrel->yaw));
    {
        f32 cosB = (f32)cos(-(0.017453292f * barrel->yaw));
        alongX = fabsInline(v.x * cosA + v.z * sinA);
        alongZ = v.x * -sinB + v.z * cosB;
        alongZ = fabsInline(alongZ);
    }
    if (alongX <= 3.0 && alongZ <= 1.75) {
        klaptrap->state = DK_KLAPTRAP_FLATTENED;
        playStadiumHazardSound(DK_SOUND_KLAPTRAP_FLATTEN);
    }
}

// .text:0x000F2938 size:0x6C4 mapped:0x807319CC
void dkBarrelAdvanceMotion(DKJungleBarrel* barrel) {
    Vec next;
    Vec vel;
    Vec heading = {0.0f, 0.0f, -1.0f};
    f32 t;
    f32 angle;
    u32 i;
    DKJungleKlaptrap* klaptrap;
    f32 frameScale = FRAME_SCALE;

    t = SCALE_TO_FRAME(0.42f * barrelFrameRate * (f32)barrelFrame, frameScale);
    for (i = 0; i < DK_BEZIER_POINTS; i++) {
        bezierBasis[i] = bezierFactors[i] * pow(t, i) * pow(1.0f - t, DK_BEZIER_DEGREE - i);
    }
    next = barrel->pos;
    next.z = 0.0f;
    next.x = 0.0f;
    for (i = 0; i < DK_BEZIER_POINTS; i++) {
        next.x += bezierBasis[i] * bezierControlPoints[i * 3];
        next.z += bezierBasis[i] * bezierControlPoints[i * 3 + 2];
    }
    next.y += barrel->velY;
    PSVECSubtract(&next, &barrel->pos, &vel);
    if (next.y < 0.0f) {
        next.y = 0.0f;
        barrel->velY = 0.5f * -barrel->velY;
        if (barrel->velY > 0.022f) {
            playStadiumHazardSound(DK_SOUND_BARREL_BOUNCE);
        } else if (barrelRollSfxEmitterId == -1) {
            barrelRollSfxEmitterId = initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + DK_SOUND_BARREL_ROLL_LOOP, &next, &vel, 3);
        } else {
            updateOrRemoveEmitter(barrelRollSfxEmitterId, &next, &vel);
        }
    }
    barrel->velY -= SCALE_TO_FRAME(0.044f, frameScale);
    vel.y = 0.0f;
    if (PSVECMag(&vel)) {
        PSVECNormalize(&vel, &vel);
        PSVECNormalize(&heading, &heading);
        angle = 57.29578f * (f32)acos(PSVECDotProduct(&vel, &heading));
        if (vel.x < 0.0f) {
            angle = 360.0f - angle;
        }
    } else {
        angle = -barrel->yaw;
    }
    dkBarrelSetTransform(barrel, next.x, next.y, next.z, -angle);
    if (barrel->pos.y < 0.5 && barrel->velY <= 0.0f) {
        for (i = 0; i < klaptrapCount; i++) {
            klaptrap = (DKJungleKlaptrap*)&stadiumObjectCollision.objects[firstKlaptrapObj + i];
            if (klaptrap->state < DK_KLAPTRAP_ATTACHED) {
                checkBarrelKlaptrapCollision(barrel, klaptrap);
            }
        }
    }
    dkBarrelSpawnSplashes(barrel);
    barrelFrame++;
}

// .text:0x000F2724 size:0x214 mapped:0x807317B8
void dkBarrelCheckKlaptrapHit_unused(DKJungleBarrel* barrel, DKJungleKlaptrap* klaptrap) {
    checkBarrelKlaptrapCollision(barrel, klaptrap);
}

// .text:0x000F2448 size:0x2DC mapped:0x807314DC
s32 dkBarrel_collisionWithFielder(DKJungleBarrel* barrel) {
    Vec dir;
    Vec offset;
    u8 fielderOrder[7] = {
        FIELDING_POSITION_FIRST_BASE, FIELDING_POSITION_SECOND_BASE, FIELDING_POSITION_THIRD_BASE,
        FIELDING_POSITION_SHORTSTOP, FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_CENTER_FIELD,
        FIELDING_POSITION_RIGHT_FIELD
    };
    f32 cosA;
    f32 sinA;
    f32 sinB;
    f32 cosB;
    f32 alongX;
    f32 alongZ;
    f32 range;
    u32 i;
    InMemFielder* fielder;

    sin(-(0.017453292f * barrel->yaw));
    cos(-(0.017453292f * barrel->yaw));
    for (i = 0; i < ARRAY_COUNT(fielderOrder); i++) {
        fielder = &g_Fielders[fielderOrder[i]];
        memset(&offset, 0, sizeof(Vec));
        getAnimationCollisionOffset(fielderOrder[i], 4, &offset);
        offset.y *= -1.0f;
        if (offset.y < barrel->pos.y) {
            range = fielder->height;
        } else {
            range = 4.6666665f;
        }
        if (range < fabsInline(offset.y - barrel->pos.y) || fielder == NULL || fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            continue;
        }
        PSVECSubtract((Vec*)&fielder->pos, &barrel->pos, &dir);
        cosA = (f32)cos(-(0.017453292f * barrel->yaw));
        sinA = (f32)sin(-(0.017453292f * barrel->yaw));
        sinB = (f32)sin(-(0.017453292f * barrel->yaw));
        cosB = (f32)cos(-(0.017453292f * barrel->yaw));
        alongX = dir.x * cosA + dir.z * sinA;
        alongZ = dir.x * -sinB + dir.z * cosB;
        alongX = fabsInline(alongX);
        alongZ = fabsInline(alongZ);
        if (alongX <= 3.0 && alongZ <= 1.75) {
            playStadiumHazardSound(DK_SOUND_BARREL_HIT_FIELDER);
            return (s8)fielderOrder[i];
        }
    }
    return FIELDING_POSITION_NONE;
}

// .text:0x000F22FC size:0x14C mapped:0x80731390
void dkBarrelKnockFielder(DKJungleBarrel* barrel, s8 fielderIdx) {
    Vec dir;
    int idx = fielderIdx;
    DKJungleKlaptrap* klaptrap;
    u32 i;
    int angle;

    PSVECSubtract((Vec*)&g_Fielders[idx].pos, &barrel->pos, &dir);
    dir.y = 0.0f;
    PSVECNormalize(&dir, &dir);
    angle = calculateAngleFromCoordinates(dir.x, dir.z);
    processFielderKnockout(fielderIdx, angle);
    isWorldPosOnScreen(&barrel->pos);
    for (i = 0; i < klaptrapCount; i++) {
        klaptrap = (DKJungleKlaptrap*)&stadiumObjectCollision.objects[firstKlaptrapObj + i];
        if (klaptrap->state == DK_KLAPTRAP_ATTACHED && klaptrap->targetFielder == fielderIdx) {
            klaptrap->hitAngle = 0.017453292f * (-klaptrap->yaw - 180.0f);
            klaptrap->state = DK_KLAPTRAP_LAUNCHED;
            klaptrap->velY = 0.5f;
            g_Fielders[idx].attachedKlaptrapCount--;
        }
    }
}

// .text:0x000F1E2C size:0x4D0 mapped:0x80730EC0
void dkBarrelSpawnSplashes(DKJungleBarrel* barrel) {
    VecSrcDst line;
    CollisionStruct hit;
    Vec mid0;
    Vec mid1;
    Vec front;
    Vec fwd = { 0.0f, 0.0f, -1.0f };
    f32 angle;
    u8 hitFront;
    u8 hitLeft;
    u8 hitRight;

    if (barrel->pos.y > 0.0f) {
        return;
    }
    angle = -(0.017453292f * barrel->yaw);
    front.x = 5.5 * (fwd.x * cosf_kludge(angle) + fwd.z * -sinf_kludge(angle));
    front.z = 5.5 * (fwd.x * sinf_kludge(angle) + fwd.z * cosf_kludge(angle));
    PSVECAdd(&front, &barrel->pos, &front);
    front.y = 0.0f;
    line.src.x = line.dst.x = front.x;
    line.src.z = line.dst.z = front.z;
    line.src.y = -1.0f;
    line.dst.y = 1.0f;
    hitFront = checkCollision(&line, &hit, 0, FALSE) & BALL_COLLISION_KIND_MASK;
    if (hitFront == BALL_COLLISION_TYPE_WATER) {
        if ((u8)barrel->splashTimer % barrelSplashInterval != 0) {
            barrel->splashTimer++;
            return;
        }
        spawnScaledWaterSplash(&line.src, 1, 0.0f, barrelSplashHeight);
    }
    line.src.x = barrelSplashSideOffsets[0][0] * cosf_kludge(angle) + barrelSplashSideOffsets[0][1] * -sinf_kludge(angle);
    line.src.z = barrelSplashSideOffsets[0][0] * sinf_kludge(angle) + barrelSplashSideOffsets[0][1] * cosf_kludge(angle);
    PSVECAdd(&front, &line.src, &line.src);
    line.dst.x = line.src.x;
    line.dst.z = line.src.z;
    line.src.y = -1.0f;
    line.dst.y = 1.0f;
    hitLeft = checkCollision(&line, &hit, 0, FALSE) & BALL_COLLISION_KIND_MASK;
    if (hitLeft == BALL_COLLISION_TYPE_WATER) {
        if ((u8)barrel->splashTimer % barrelSplashInterval != 0) {
            barrel->splashTimer++;
            return;
        }
        spawnScaledWaterSplash(&line.src, 1, 0.0f, barrelSplashHeight);
    }
    line.src.x = barrelSplashSideOffsets[1][0] * cosf_kludge(angle) + barrelSplashSideOffsets[1][1] * -sinf_kludge(angle);
    line.src.z = barrelSplashSideOffsets[1][0] * sinf_kludge(angle) + barrelSplashSideOffsets[1][1] * cosf_kludge(angle);
    PSVECAdd(&front, &line.src, &line.src);
    line.dst.x = line.src.x;
    line.dst.z = line.src.z;
    line.src.y = -1.0f;
    line.dst.y = 1.0f;
    hitRight = checkCollision(&line, &hit, 0, FALSE) & BALL_COLLISION_KIND_MASK;
    if (hitRight == BALL_COLLISION_TYPE_WATER) {
        if ((u8)barrel->splashTimer % barrelSplashInterval != 0) {
            barrel->splashTimer++;
            return;
        }
        spawnScaledWaterSplash(&line.src, 1, 0.0f, barrelSplashHeight);
    }
    if (hitFront == BALL_COLLISION_TYPE_WATER) {
        if (hitLeft == BALL_COLLISION_TYPE_WATER) {
            // BUG: line.src already holds the right probe, so this puff lands on the right too.
            PSVECSubtract(&line.src, &front, &mid0);
            mid0.x *= 0.5f;
            mid0.z *= 0.5f;
            PSVECAdd(&mid0, &front, &mid0);
            spawnScaledWaterSplash(&mid0, 1, 0.0f, barrelSplashHeight);
        }
        if (hitRight == BALL_COLLISION_TYPE_WATER) {
            PSVECSubtract(&line.src, &front, &mid1);
            mid1.x *= 0.5f;
            mid1.z *= 0.5f;
            PSVECAdd(&mid1, &front, &mid1);
            spawnScaledWaterSplash(&mid1, 1, 0.0f, barrelSplashHeight);
        }
    }
    barrel->splashTimer += ((hitFront | hitLeft | hitRight) & BALL_COLLISION_TYPE_WATER) != 0;
}

// .text:0x000F193C size:0x4F0 mapped:0x807309D0
void dkBarrelUpdate(DKJungleBarrel* barrel) {
    ActorObjectEntry* model = barrel->model;
    VecSrcDst probe;
    CollisionStruct hit;
    u8 type;
    s32 fielderIdx;
    f32 angle;

    switch (barrel->state) {
    case DK_BARREL_LOADED:
        angle = *barrel->cannonYaw;
        barrel->yaw = angle;
        barrel->ctrlType = 0;
        CTRLSetTranslation((Control*)barrel, barrel->pos.x, -barrel->pos.y, barrel->pos.z);
        CTRLSetRotation((Control*)barrel, 0.0f, angle, 0.0f);
        break;
    case DK_BARREL_ROLLING:
        if (barrel->isVisible == 0) {
            barrel->isVisible = 1;
        }
        memcpy(&probe.src, &barrel->pos, sizeof(Vec));
        probe.src.y *= -1.0f;
        dkBarrelAdvanceMotion(barrel);
        memcpy(&probe.dst, &barrel->pos, sizeof(Vec));
        probe.dst.y *= -1.0f;
        AnimateActorBones(model->actor);
        type = checkCollision(&probe, &hit, 0, FALSE) & 0xF;
        if (type == BALL_COLLISION_TYPE_WALL || type == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
            barrel->state = DK_BARREL_BREAKING;
            updateAndRemoveStadiumEmitter(barrelRollSfxEmitterId);
            barrelRollSfxEmitterId = -1;
            playStadiumHazardSound(DK_SOUND_BARREL_BREAK);
            fn_3_F3A04((StadiumObject*)barrel);
            dkBarrelStartBreak(barrel);
        } else if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            fielderIdx = dkBarrel_collisionWithFielder(barrel);
            if ((s8)fielderIdx > -1) {
                dkBarrelKnockFielder(barrel, fielderIdx);
            }
        }
        break;
    case DK_BARREL_BREAKING:
        dkBarrelBreakUpdate(barrel);
        break;
    }
}

// .text:0x000F18A4 size:0x98 mapped:0x80730938
void dkBarrelStartBreak(DKJungleBarrel* obj) {
    ActorObjectEntry* model;

    obj->model = model = &hugeAnimStruct.actorTables[3]->entries[brokenBarrelActor];
    model->frame = 0.0f;
    model->framePending = 1;
    setActorAnimFrame(model->actor, model->frame);
    obj->yaw += 180.0;
    AnimateActorBones(model->actor);
}

// .text:0x000F1750 size:0x154 mapped:0x807307E4
void dkBarrelBreakUpdate(DKJungleBarrel* obj) {
    ActorObjectEntry* model = obj->model;

    if (!ACTGetAnimTimeLeft(model->actor)) {
        dkBarrelReset(obj);
    } else {
        AnimateActorBones(model->actor);
    }
}

// .text:0x000F1674 size:0xDC mapped:0x80730708
void dkBarrelOnHitByBall(int idx, int collisionType, void* hit) {
    playStadiumHazardSound(DK_SOUND_BARREL_HIT_BY_BALL);
    ballState_thrown_to_holding();
    processFielderAutoCatch();
    g_FieldingLogic.knockoutFinished = 1;
}

// .text:0x000F1518 size:0x15C mapped:0x807305AC
void dkKlaptrapReset(DKJungleKlaptrap* obj) {
    obj->zone = klaptrapPlacements[obj->index].zone;
    obj->state = DK_KLAPTRAP_WALKING;
    obj->timer = 0;
    obj->targetFielder = -1;
    if (!obj->isVisible) {
        obj->isVisible = 1;
    }
    obj->isReset = 1;
    obj->pitch = 0.0f;
    obj->pos.x = klaptrapPlacements[obj->index].pos.x;
    obj->pos.y = klaptrapPlacements[obj->index].pos.y;
    obj->pos.z = klaptrapPlacements[obj->index].pos.z;
    obj->yaw = -klaptrapPlacements[obj->index].rotY;
    obj->ctrlType = 0;
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    CTRLSetScale((Control*)obj, 1.0f, 1.0f, 1.0f);
    actorSetAnimBank(obj->model, klaptrapAnimBanks[0]);
    obj->model->animPending = 1;
    obj->attachSlot = 0;
}

// .text:0x000F1448 size:0xD0 mapped:0x807304DC
void dkKlaptrapMoveHome(DKJungleKlaptrap* obj) {
    obj->pos.x = klaptrapPlacements[obj->index].pos.x;
    obj->pos.y = klaptrapPlacements[obj->index].pos.y;
    obj->pos.z = klaptrapPlacements[obj->index].pos.z;
    obj->yaw = -klaptrapPlacements[obj->index].rotY;
    obj->ctrlType = 0;
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    CTRLSetScale((Control*)obj, 1.0f, 1.0f, 1.0f);
}

// .text:0x000F13F8 size:0x50 mapped:0x8073048C
void dkKlaptrapStopAnimation(StadiumObject* obj) {
    Actor* actor = obj->model->actor;
    u32 i;
    for (i = 0; i < actor->totalBones; i++) {
        sBone* bone = actor->boneArray[i];
        bone->animationCtrl.type = 0;
        bone->blendFromCtrl.type = 0;
    }
    obj->model->animPending = 0;
}

// .text:0x000F0FA4 size:0x454 mapped:0x80730038
void dkKlaptrapUpdate(StadiumObject* o) {
    DKJungleKlaptrap* obj = (DKJungleKlaptrap*)o;
    ActorObjectEntry* model = obj->model;

    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
        if (obj->isReset == 0) {
            dkKlaptrapReset(obj);
        }
        return;
    }
    if (obj->isReset != 0) {
        obj->isReset = 0;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        if (obj->state >= DK_KLAPTRAP_LAUNCHED) {
            dkKlaptrapReset(obj);
        }
        return;
    }
    if (model->animPending != 0) {
        AnimateActorBones(model->actor);
    }
    switch (obj->state) {
    case DK_KLAPTRAP_TURNING:
    case DK_KLAPTRAP_WALKING:
        dkKlaptrapRoamUpdate(obj);
        break;
    case DK_KLAPTRAP_CHASING:
        dkKlaptrapChaseUpdate(obj);
        break;
    case DK_KLAPTRAP_LAUNCHED:
        dkKlaptrapLaunchedUpdate(obj);
        break;
    case DK_KLAPTRAP_FLATTENED:
        dkKlaptrapFlatten(obj);
        break;
    case DK_KLAPTRAP_BLINKING_OUT:
        dkKlaptrapBlinkOut(obj);
        break;
    }
}

static inline void klaptrapTurnTowardHome(DKJungleKlaptrap* obj) {
    Vec to;
    Vec fwd;
    Vec cross;
    f32 angle;
    f32 dot;

    to.x = klaptrapPlacements[obj->index].pos.x - obj->pos.x;
    to.y = 0.0f;
    to.z = klaptrapPlacements[obj->index].pos.z - obj->pos.z;
    PSVECNormalize(&to, &to);
    angle = -(0.017453292f * obj->yaw);
    fwd.x = cos(angle);
    fwd.y = 0.0f;
    fwd.z = sin(angle);
    PSVECNormalize(&fwd, &fwd);
    dot = PSVECDotProduct(&to, &fwd);
    if (dot < -1.0) {
        dot = -1.0f;
    }
    obj->turnAngle = 57.29578f * (f32)acos(dot);
    PSVECCrossProduct(&to, &fwd, &cross);
    if (cross.y < 0.0f) {
        obj->turnDir = 1;
    } else {
        obj->turnDir = -1;
    }
}

static inline void klaptrapOffsetPos(Vec* out, Vec* pos, f32 x, f32 y, f32 z) {
    out->x = pos->x + x;
    out->y = pos->y + y;
    out->z = pos->z + z;
}

// .text:0x000F082C size:0x778 mapped:0x8072F8C0
void dkKlaptrapRoamUpdate(DKJungleKlaptrap* obj) {
    Vec next;
#if VERSION >= VERSION_EU
    Vec step;
#endif
    InMemFielder* fielder;
    u32 i;
    f32 c;
    f32 s;
    f32 angle;
    f32 frameScale = FRAME_SCALE;

    for (i = 0; i < 9; i++) {
        fielder = &g_Fielders[i];
        if (fielder == NULL) {
            break;
        }
        if (!isPosOutsideKlaptrapZone(*(Vec*)&fielder->pos, obj->zone) && fielder->jumpY <= 0.0f) {
            obj->targetFielder = i;
            obj->state = DK_KLAPTRAP_CHASING;
            actorSetAnimBank(obj->model, klaptrapAnimBanks[1]);
            return;
        }
    }
    switch (obj->state) {
    case DK_KLAPTRAP_TURNING:
        dkKlaptrapSpawnSplash(obj);
        if (obj->turnAngle > 0.0f) {
            if (obj->turnAngle < SCALE_TO_FRAME(0.5, frameScale)) {
                obj->yaw += obj->turnDir * obj->turnAngle;
                obj->turnAngle = 0.0f;
            } else {
                obj->yaw += SCALE_TO_FRAME(0.5, frameScale) * obj->turnDir;
                obj->turnAngle -= SCALE_TO_FRAME(0.5, frameScale);
            }
            obj->timer++;
        } else {
            obj->timer = 0;
            obj->state = DK_KLAPTRAP_WALKING;
        }
        break;
    case DK_KLAPTRAP_WALKING:
        if (obj->timer < 20) {
            obj->timer++;
#if VERSION >= VERSION_EU
            angle = -obj->yaw;
            angle = 0.017453292f * angle;
            step.x = 0.08 * (f32)cos(angle);
            step.y = 0.0f;
            step.z = 0.08 * (f32)sin(angle);
            PSVECScale(&step, frameScale, &step);
            klaptrapOffsetPos(&next, &obj->pos, step.x, step.y, step.z);
#else
            c = -obj->yaw;
            angle = 0.017453292f * c;
            c = cos(angle);
            s = sin(angle);
            klaptrapOffsetPos(&next, &obj->pos, 0.08 * c, 0.0f, 0.08 * s);
#endif
            if (dkKlaptrapWouldLeaveZone(next, obj->zone) != FALSE) {
                klaptrapTurnTowardHome(obj);
                obj->state = DK_KLAPTRAP_TURNING;
            } else {
                obj->pos.x = next.x;
                obj->pos.y = next.y;
                obj->pos.z = next.z;
            }
        } else {
            if (rng(10) < 8) {
                obj->state = DK_KLAPTRAP_TURNING;
                obj->turnAngle = rng(60) + 1;
                obj->turnDir = rng(2) * -1 + 1;
            }
            obj->timer = 0;
        }
        dkKlaptrapSpawnSplash(obj);
        break;
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
}

// .text:0x000F0224 size:0x608 mapped:0x8072F2B8
void dkKlaptrapChaseUpdate(DKJungleKlaptrap* obj) {
    Vec next;
    Vec diff;
    Vec dir;
    Vec right = {1.0f, 0.0f, 0.0f};
    DKJungleCarrier* player;
    InMemFielder* fielder;
    DKJungleKlaptrap* other;
    f32 angle;
    u32 i;
    f32 frameScale = FRAME_SCALE;

    player = (DKJungleCarrier*)hugeAnimStruct.objects[obj->targetFielder];
    fielder = &g_Fielders[obj->targetFielder];
    if (isPosOutsideKlaptrapZone(*(Vec*)&fielder->pos, obj->zone)) {
        obj->state = DK_KLAPTRAP_WALKING;
        obj->targetFielder = -1;
        actorSetAnimBank(obj->model, klaptrapAnimBanks[0]);
        obj->timer = 0;
        return;
    }
    diff.x = fielder->pos.x - obj->pos.x;
    diff.y = 0.0f;
    diff.z = fielder->pos.z - obj->pos.z;
    PSVECNormalize(&diff, &dir);
    next.x = obj->pos.x + SCALE_TO_FRAME(0.12 * dir.x, frameScale);
    next.y = obj->pos.y;
    next.z = obj->pos.z + SCALE_TO_FRAME(0.12 * dir.z, frameScale);
    if (dkKlaptrapWouldLeaveZone(next, obj->zone) == FALSE) {
        obj->pos.x = next.x;
        obj->pos.y = next.y;
        obj->pos.z = next.z;
    }
    PSVECNormalize(&right, &right);
    angle = 57.29578f * (f32)acos(PSVECDotProduct(&dir, &right));
    if (diff.z < 0.0f) {
        angle = 360.0f - angle;
    }
    obj->yaw = -angle;
    memset(&diff, 0, sizeof(Vec));
    getAnimationCollisionOffset(obj->targetFielder, 0x23, &diff);
    diff.y *= -1.0f;
    if ((f32)sqrt(pow(fielder->pos.x - obj->pos.x, 2.0) + pow(fielder->pos.z - obj->pos.z, 2.0)) < 1.25f &&
        fabsInline(diff.y) <= 0.5) {
        dkKlaptrapStopAnimation((StadiumObject*)obj);
        for (i = 0; i < klaptrapCount; i++) {
            if (i != obj->index) {
                other = (DKJungleKlaptrap*)&stadiumObjectCollision.objects[i + firstKlaptrapObj];
                if (other->state == DK_KLAPTRAP_ATTACHED && other->targetFielder == obj->targetFielder) {
                    obj->attachSlot++;
                }
            }
        }
        obj->timer = 0;
        obj->state = DK_KLAPTRAP_ATTACHED;
        if ((u8)isWorldPosOnScreen((Vec*)&fielder->pos)) {
            playStadiumHazardSound(DK_SOUND_KLAPTRAP_ATTACH);
        }
        g_Fielders[obj->targetFielder].attachedKlaptrapCount++;
        obj->targetCharId = fielder->CharID;
        obj->targetOwnerId = player->ownerId;
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    dkKlaptrapSpawnSplash(obj);
    obj->timer++;
}

// .text:0x000F0184 size:0xA0 mapped:0x8072F218
void dkKlaptrapAttachedTask(void) {
    DKJungleKlaptrap* obj;
    u32 i;

    if (stopKlaptrapTask != 0) {
        removeCurrentDrawingItem();
        stopKlaptrapTask = 0;
    } else {
        for (i = 0; i < klaptrapCount; i++) {
            obj = (DKJungleKlaptrap*)&stadiumObjectCollision.objects[i + firstKlaptrapObj];
            if (obj != NULL && obj->state == DK_KLAPTRAP_ATTACHED) {
                dkKlaptrapFollowFielder(obj);
            }
        }
    }
}

// .text:0x000EFB54 size:0x630 mapped:0x8072EBE8
void dkKlaptrapFollowFielder(DKJungleKlaptrap* obj) {
    Vec pos = { 0.0f, 0.0f, 0.0f };
    Vec offset;
    Vec right = {1.0f, 0.0f, 0.0f};
    Vec horizontal;
    Vec vertical;
    Vec axis;
    Quaternion rotation;
    Quaternion yawQuat;
    Quaternion pitchQuat;
    DKJungleCarrier* carrier;
    s32 i;
    s8 side;
    f32 angle;
    f32 depth;
    f32 radius;
    f32 yaw;

    carrier = (DKJungleCarrier*)hugeAnimStruct.objects[obj->targetFielder];
    if (carrier == NULL) {
        return;
    }
    if (carrier->ownerId != obj->targetOwnerId) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            carrier = (DKJungleCarrier*)hugeAnimStruct.objects[i];
            if (carrier != NULL && obj->targetOwnerId == carrier->ownerId) {
                obj->targetFielder = carrier->animIdx;
                break;
            }
        }
    }
    if (carrier == NULL) {
        return;
    }
    memset(&pos, 0, sizeof(Vec));
    if (!carrier->fieldingArm) {
        getAnimationCollisionOffset(carrier->animIdx, 0x22, &pos);
        side = -1;
    } else {
        getAnimationCollisionOffset(carrier->animIdx, 0x1E, &pos);
        side = 1;
    }
    switch (obj->attachSlot) {
    case 0:
        angle = -carrier->rotY - 0.017453292f * (side * 30 + 90);
        break;
    case 1:
        angle = -carrier->rotY - 0.017453292f * (side * 30 + 60);
        break;
    case 2:
        angle = -carrier->rotY - 0.017453292f * (side * 30 + 120);
        break;
    }
    if (pos.y < 0.0f) {
        depth = pos.y;
        if (pos.y < -2.5f) {
            depth = -2.5f;
        }
        radius = sqrt(6.25f - depth * depth);
    } else {
        depth = 0.0f;
        radius = 2.5f;
    }
    offset.x = -radius * (f32)cos(angle);
    offset.y = -depth;
    offset.z = -radius * (f32)sin(angle);
    pos.x += offset.x / 2.0f;
    pos.y += offset.y / 2.0f;
    pos.z += offset.z / 2.0f;
    pos.y *= -1.0f;
    offset.x *= -1.0f;
    offset.y *= -1.0f;
    offset.z *= -1.0f;
    obj->pos = pos;
    horizontal = vertical = offset;
    vertical.z = 0.0f;
    horizontal.y = 0.0f;
    vertical.x = sqrt(pow(offset.x, 2.0) + pow(offset.z, 2.0));
    if (0.0f != radius) {
        PSVECNormalize(&horizontal, &horizontal);
    }
    PSVECNormalize(&vertical, &vertical);
    yaw = acos(PSVECDotProduct(&horizontal, &right));
    obj->yaw = 57.29578f * -yaw;
    if (horizontal.z < 0.0f) {
        obj->yaw = 360.0f - obj->yaw;
    }
    axis.x = axis.z = 0.0f;
    axis.y = 1.0f;
    C_QUATRotAxisRad(&yawQuat, &axis, 0.017453292f * obj->yaw);
    obj->pitch = 57.29578f * (f32)acos(PSVECDotProduct(&vertical, &right));
    if (vertical.y < 0.0f) {
        obj->pitch = 360.0f - obj->pitch;
    }
    axis.x = axis.y = 0.0f;
    axis.z = 1.0f;
    C_QUATRotAxisRad(&pitchQuat, &axis, 0.017453292f * obj->pitch);
    PSQUATMultiply(&yawQuat, &pitchQuat, &rotation);
    PSQUATNormalize(&rotation, &rotation);
    if (!PSQUATDotProduct(&rotation, &rotation)) {
        axis.x = axis.z = 0.0f;
        axis.y = 1.0f;
        C_QUATRotAxisRad(&rotation, &axis, 0.0f);
    }
    if (carrier->drawMode != 1) {
        obj->isVisible = FALSE;
    } else {
        obj->isVisible = TRUE;
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetQuat((Control*)obj, rotation.x, rotation.y, rotation.z, rotation.w);
}

// .text:0x000EF930 size:0x224 mapped:0x8072E9C4
void dkKlaptrapLaunchedUpdate(DKJungleKlaptrap* obj) {
    Quaternion tilt;
    Quaternion spin;
    Vec cross;
    Vec vel;
    Vec down;
    Vec axis = {0.0f, -1.0f, 0.0f};
    f32 angle;
    f32 frameScale = FRAME_SCALE;

    vel.x = SCALE_TO_FRAME(0.3 * (f32)cos(obj->hitAngle), frameScale);
    vel.y = SCALE_TO_FRAME(obj->velY, frameScale);
    vel.z = SCALE_TO_FRAME(0.3 * (f32)sin(obj->hitAngle), frameScale);
    PSVECAdd(&obj->pos, &vel, &obj->pos);
    if (obj->velY < 0.0f && obj->pos.y - 1.0f < 0.0f) {
        obj->pos.x -= vel.x;
        obj->pos.y = 1.0f;
        obj->pos.z -= vel.z;
        obj->state = DK_KLAPTRAP_BLINKING_OUT;
        obj->timer = 0x4B;
    } else {
        obj->velY -= SCALE_TO_FRAME(0.044, frameScale);
    }
    C_QUATRotAxisRad(&spin, &axis, -(0.017453292f * obj->yaw));
    vel.y = -vel.y;
    down.x = -vel.x;
    down.y = EU_VALUE(-(0.5 * frameScale), -0.5f);
    down.z = -vel.z;
    PSVECNormalize(&vel, &vel);
    PSVECNormalize(&down, &down);
    PSVECCrossProduct(&down, &vel, &cross);
    angle = acos(PSVECDotProduct(&vel, &down));
    if (1.0f != angle && -1.0f != angle) {
        C_QUATRotAxisRad(&tilt, &cross, angle);
        PSQUATMultiply(&tilt, &spin, &tilt);
        PSQUATNormalize(&tilt, &tilt);
        CTRLSetQuat((Control*)obj, tilt.x, tilt.y, tilt.z, tilt.w);
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
}

// .text:0x000EF890 size:0xA0 mapped:0x8072E924
void dkKlaptrapFlatten(DKJungleKlaptrap* obj) {
    dkKlaptrapStopAnimation((StadiumObject*)obj);
    CTRLSetScale((Control*)obj, 2.0f, 0.1f, 2.0f);
    obj->state = DK_KLAPTRAP_BLINKING_OUT;
    obj->timer = 0x4B;
}

// .text:0x000EF800 size:0x90 mapped:0x8072E894
void dkKlaptrapBlinkOut(DKJungleKlaptrap* obj) {
    if (obj->timer == 0) {
        CTRLSetTranslation((Control*)obj, obj->pos.x, 100.0f, obj->pos.z);
    } else {
        if (obj->timer % 6 == 0) {
            obj->isVisible = 0;
        } else {
            obj->isVisible = 1;
        }
        obj->timer--;
    }
}

// .text:0x000EF7B4 size:0x4C mapped:0x8072E848
BOOL dkKlaptrapWouldLeaveZone(Vec pos, u8 zone) {
    return isPosOutsideKlaptrapZone(pos, zone) != 0;
}

// .text:0x000EF55C size:0x258 mapped:0x8072E5F0
u8 isPosOutsideKlaptrapZone(Vec pos, u8 zone) {
    u8 orderAlt[2][2] = { { 1, 3 }, { 0, 2 } };
    u8 order[2][2] = { { 0, 1 }, { 2, 3 } };
    const DKJungleZoneCorner* corners;
    Vec toPos;
    Vec edge;
    Vec cross;
    u32 i;
    s32 sign;

    if (pos.y > 0.0f) {
        return TRUE;
    }
    corners = klaptrapZones[zone];
    for (i = 0; i < 2; i++) {
        sign = i * 2 - 1;
        toPos.x = pos.x - corners[orderAlt[i][0]].x;
        toPos.z = pos.z - corners[orderAlt[i][0]].z;
        edge.x = corners[orderAlt[i][1]].x - corners[orderAlt[i][0]].x;
        edge.z = corners[orderAlt[i][1]].z - corners[orderAlt[i][0]].z;
        edge.y = 0.0f;
        toPos.y = 0.0f;
        PSVECNormalize(&toPos, &toPos);
        PSVECNormalize(&edge, &edge);
        PSVECCrossProduct(&edge, &toPos, &cross);
        if (cross.y * (f32)(s8)sign < 0.0f) {
            return TRUE;
        }
    }
    for (i = 0; i < 2; i++) {
        sign = i * 2 - 1;
        toPos.x = pos.x - corners[order[i][0]].x;
        toPos.z = pos.z - corners[order[i][0]].z;
        edge.x = corners[order[i][1]].x - corners[order[i][0]].x;
        edge.z = corners[order[i][1]].z - corners[order[i][0]].z;
        edge.y = 0.0f;
        toPos.y = 0.0f;
        PSVECNormalize(&toPos, &toPos);
        PSVECNormalize(&edge, &edge);
        PSVECCrossProduct(&edge, &toPos, &cross);
        if (cross.y * (f32)(s8)sign < 0.0f) {
            return TRUE;
        }
    }
    return FALSE;
}

// .text:0x000EF408 size:0x154 mapped:0x8072E49C
void dkKlaptrapStartTurnHome(DKJungleKlaptrap* obj) {
    Vec toTarget;
    Vec heading;
    Vec cross;
    f32 rad;
    f32 dot;

    toTarget.x = klaptrapPlacements[obj->index].pos.x - obj->pos.x;
    toTarget.y = 0.0f;
    toTarget.z = klaptrapPlacements[obj->index].pos.z - obj->pos.z;
    PSVECNormalize(&toTarget, &toTarget);
    rad = -(0.017453292f * obj->yaw);
    heading.x = (f32)cos(rad);
    heading.y = 0.0f;
    heading.z = (f32)sin(rad);
    PSVECNormalize(&heading, &heading);
    dot = PSVECDotProduct(&toTarget, &heading);
    if (dot < -1.0) {
        dot = -1.0f;
    }
    obj->turnAngle = 57.29578f * (f32)acos(dot);
    PSVECCrossProduct(&toTarget, &heading, &cross);
    if (cross.y < 0.0f) {
        obj->turnDir = 1;
    } else {
        obj->turnDir = -1;
    }
    obj->state = DK_KLAPTRAP_TURNING;
}

// .text:0x000EF3D4 size:0x34 mapped:0x8072E468
void dkKlaptrapSetAnimBank(StadiumObject* obj, u8 idx) {
    actorSetAnimBank(obj->model, klaptrapAnimBanks[idx]);
}

// .text:0x000EF21C size:0x1B8 mapped:0x8072E2B0
void dkKlaptrapSpawnSplash(DKJungleKlaptrap* obj) {
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && (u8)isWorldPosOnScreen(&obj->pos)) {
        switch (obj->state) {
        case DK_KLAPTRAP_TURNING:
            if (obj->timer % klaptrapSplashInterval_Turning == 0) {
                spawnScaledWaterSplash(&obj->pos, 0, klaptrapSplashSize_Turning, 0.0f);
            }
            break;
        case DK_KLAPTRAP_WALKING:
            if (obj->timer % klaptrapSplashInterval_Walking == 0) {
                spawnScaledWaterSplash(&obj->pos, 0, klaptrapSplashSize_Walking, 0.0f);
            }
            break;
        case DK_KLAPTRAP_CHASING:
            if (obj->timer % klaptrapSplashInterval_Chasing == 0) {
                spawnScaledWaterSplash(&obj->pos, 1, klaptrapSplashSize_Chasing, klaptrapSplashHeight);
                playStadiumHazardSound(DK_SOUND_KLAPTRAP_CHASE_SPLASH);
            }
            break;
        }
    }
}

// .text:0x000EF218 size:0x4 mapped:0x8072E2AC
void fn_3_EF218(void) {
    return;
}

// .text:0x000EEFD4 size:0x244 mapped:0x8072E068
void dkKlaptrapOnHitByBall(int idx, int collisionType, void* hit) {
    DKJungleKlaptrap* obj = (DKJungleKlaptrap*)(stadiumObjectCollision.objects + idx);
    Vec dir;
    Vec fwd = {1.0f, 0.0f, 0.0f};
    Vec pos;
    f32 angle;

    if (obj->state < DK_KLAPTRAP_ATTACHED) {
        dir.x = g_Ball.physicsSubstruct.velocity.x;
        dir.y = 0.0f;
        dir.z = g_Ball.physicsSubstruct.velocity.z;
        PSVECNormalize(&dir, &dir);
        angle = acosInline(PSVECDotProduct(&fwd, &dir));
        if (dir.z < 0.0f) {
            angle = 360.0 * 0.017453292f - angle;
        }
        obj->hitAngle = angle;
        obj->velY = 0.5f;
        obj->state = DK_KLAPTRAP_LAUNCHED;
        dkKlaptrapStopAnimation((StadiumObject*)obj);
        if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FIELDED && inningSetting.starSkillsSetting != 0) {
            CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
            stadiumStar_award(pos.x, pos.y - 5.0f, pos.z);
            obj->awarded = TRUE;
        }
        playStadiumHazardSound(DK_SOUND_KLAPTRAP_HIT);
#if VERSION >= VERSION_JP // in the demos a Klaptrap hit doesn't change a catch that has started
        dkCannonOnHitByBall();
#endif
    }
}

// .text:0x000EEFD0 size:0x4 mapped:0x8072E064
void fn_3_EEFD0(void) {
    return;
}

// .text:0x000EEFA4 size:0x2C mapped:0x8072E038
#if VERSION >= VERSION_JP // the demos draw the distortion from the lower surface, not in its own pass
void dkJungle_disableZWrite(StadiumObject* obj) {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}
#endif

// .text:0x000EEF24 size:0x80 mapped:0x8072DFB8
#if VERSION < VERSION_JP // the demos do all of it just before they draw the lower water surface
void dkJungle_distortionTask(StadiumObject* obj) {
    screenBlurState.flags = UI_BLUR_CAPTURE_ONCE;
    captureFullFrame();
    dkJungle_drawDistortion();
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}
#else
void dkJungle_distortionTask(void) {
    if (hugeAnimStruct.stadiumLoaded == 0) {
        removeCurrentDrawingItem();
    } else if (hugeAnimStruct.stadiumVisible != 0) {
        applyActorControl(distortionActor);
        dkJungle_updateDistortionSway();
        dkJungle_updateNoiseTexture();
        addDrawCallback(1, &distortionDrawTasks.entries[drawBufferIndex]);
    }
}
#endif

// .text:0x000EEE3C size:0xE8 mapped:0x8072DED0
#if VERSION >= VERSION_JP
void dkJungle_drawDistortion(void* node) {
#else
void dkJungle_drawDistortion(void) {
#endif
    Actor* actor = distortionActor->actor;
    sBone* bone;
    Vec pos;
    MtxPtr m;

#if VERSION >= VERSION_JP // see dkJungle_distortionTask
    screenBlurState.flags = UI_BLUR_CAPTURE_ONCE;
    captureFullFrame();
#endif
    SetDisplayStateTexture(getUITextureObj(), 0, 0);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
#if VERSION >= VERSION_JP // the demos also move the distortion here
    bone = (sBone*)actor->drawPriorityList.Head;
#else
    applyActorControl(distortionActor);
    bone = (sBone*)actor->drawPriorityList.Head;
    dkJungle_updateDistortionSway();
    dkJungle_updateNoiseTexture();
#endif
    for (; bone != NULL;
         bone = (sBone*)bone->drawPriorityLink.Next, GXSetTevDirect(GX_TEVSTAGE0)) {
        m = bone->forwardMtx;
        pos.x = m[0][3];
        pos.y = m[1][3];
        pos.z = m[2][3];
        dkJungle_setupDistortionWarp(&pos);
        if (bone->dispObj != NULL) {
            DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            dkJungle_drawDistortionDispObj(bone->dispObj, getDrawCamera(getCurrentDrawView())->view);
        }
    }
}

// .text:0x000EECF4 size:0x148 mapped:0x8072DD88
void dkJungle_initNoiseTexture(void) {
    u32 x;
    u32 y;
    s32 offset;

    jungleIndTexMtx[0][0] = 0.01f;
    jungleIndTexMtx[0][1] = 0.0f;
    jungleIndTexMtx[0][2] = 0.0f;
    jungleIndTexMtx[1][0] = 0.0f;
    jungleIndTexMtx[1][1] = 0.01f;
    jungleIndTexMtx[1][2] = 0.0f;
    GXSetIndTexMtx(GX_ITM_0, jungleIndTexMtx, 2);
    jungleIndTexData = acquireIndirectTexBuffer(DK_NOISE_SIZE, DK_NOISE_SIZE, &jungleIndTexObj);
    if (jungleIndTexData == NULL) {
        OSPanic("sta_c5.c", EU_VALUE(4176, DEMO_VALUE(4028, 4136)), "error\n");
    }
    for (y = 0; y < DK_NOISE_SIZE; y++) {
        for (x = 0; x < DK_NOISE_SIZE; x++) {
            offset = getTiledTexelOffset(x, y, DK_NOISE_SIZE, 2);
            jungleIndTexData[offset] = (u8)(rand() % 200) + 27;
            jungleIndTexData[offset + 1] = (u8)(rand() % 200) + 27;
        }
    }
    memset(noiseDirections, 1, sizeof(noiseDirections));
}

// .text:0x000EEB94 size:0x160 mapped:0x8072DC28
void dkJungle_updateNoiseTexture(void) {
    u32 y;
    u32 x;
    int idx;
    int a;
    int b;
    s8* dir;

    for (y = 0; y < DK_NOISE_SIZE; y++) {
        for (x = 0; x < DK_NOISE_SIZE; x++) {
            idx = getTiledTexelOffset(x, y, DK_NOISE_SIZE, 2);
            dir = (s8*)noiseDirections;
            a = jungleIndTexData[idx];
            b = jungleIndTexData[idx + 1];
            a += dir[idx] * (rand() % 14 + 8);
            b += dir[idx + 1] * (rand() % 14 + 8);
            if (a >= 227) {
                a--;
                dir[idx] = -1;
            } else if (a <= 27) {
                a++;
                dir[idx] = 1;
            }
            if (b >= 227) {
                b--;
                dir[idx + 1] = -1;
            } else if (b <= 27) {
                b++;
                dir[idx + 1] = 1;
            }
            jungleIndTexData[idx] = a;
            jungleIndTexData[idx + 1] = b;
        }
    }
}

// .text:0x000EE96C size:0x228 mapped:0x8072DA00
void dkJungle_setupDistortionWarp(Vec* pos) {
    Mtx view;
    Vec dir;
    Vec down = { 0.0f, -1.0f, 0.0f };
    camera_803c639c_s* camera;
    f32 dist;
    f32 scale;
    f32 range;
    s32 scaleS;
    s32 scaleT;
    f32 tilt;

    camera = getCameraByMode(getCurrentDrawView());
    PSVECSubtract(&camera->eye, &camera->target, &dir);
    if (PSVECMag(&dir)) {
        PSVECNormalize(&dir, &dir);
    } else {
        dir.y = 0.0f;
        dir.x = 0.0f;
        dir.z = 1.0f;
    }
    acos(PSVECDotProduct(&dir, &down));
    PSVECSubtract(&camera->eye, pos, &dir);
    range = dist = PSVECMag(&dir);
    if (dist < 20.0f) {
        dist = 20.0f;
    }
    PSMTXCopy(camera->view, view);
    tilt = 1.0 - fabsInline(0.5f * (down.y * view[1][1]));
    scale = 0.19999999f / dist;
    jungleIndTexMtx[0][0] = scale;
    jungleIndTexMtx[1][1] = scale * tilt;
    if (range < 35.0f) {
        scaleS = GX_ITS_16;
        scaleT = GX_ITS_16;
    } else if (range < 55.0f) {
        scaleS = GX_ITS_8;
        scaleT = GX_ITS_8;
    } else {
        scaleS = GX_ITS_4;
        scaleT = GX_ITS_4;
    }
    lbl_3_bss_AEF4 = NULL;
    DCFlushRange(jungleIndTexData, 0x200);
    GXSetIndTexMtx(GX_ITM_0, jungleIndTexMtx, 2);
    GXLoadTexObj(&jungleIndTexObj, GX_TEXMAP7);
    GXSetIndTexOrder(GX_IND_TEX_STAGE_0, GX_TEXCOORD0, GX_TEXMAP7);
    GXSetNumIndStages(1);
    GXSetIndTexCoordScale(GX_IND_TEX_STAGE_0, scaleS, scaleT);
    GXSetTevIndWarp(GX_TEVSTAGE0, GX_IND_TEX_STAGE_0, GX_TRUE, GX_FALSE, GX_ITM_0);
}

// .text:0x000EE67C size:0x2F0 mapped:0x8072D710
void dkJungle_drawDistortionDispObj(struct DODisplayObj* dispObj, Mtx view) {
    Mtx modelView;
    GXVtxDescList desc[GX_VA_MAX_ATTR + 1];
    DisplayStateList* entry;
    s32 i;
    s32 descCount;
    s32 attr;
    s32 shift;
    u32 type;

    PSMTXConcat(view, dispObj->worldMatrix, modelView);
    GXLoadPosMtxImm(modelView, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetArray(GX_VA_POS, dispObj->positionData->positionArray, dispObj->positionData->compCount * dkJungle_getComponentSize(dispObj->positionData->quantizeInfo));
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, dispObj->positionData->quantizeInfo >> 4, dispObj->positionData->quantizeInfo & 0xF);
    GXSetNumTexGens(1);
    entry = dispObj->displayData->displayStateList;
    for (i = 0; i < dispObj->displayData->numStateEntries; entry++, i++) {
        switch (entry->id) {
        case 1:
            break;
        case DISPLAY_STATE_KIND_VTX_DESC:
            GXClearVtxDesc();
            descCount = 0;
            if (entry->setting & 3) {
                desc[0].mAttr = GX_VA_PNMTXIDX;
                desc[0].mType = entry->setting & 3;
                descCount = 1;
            }
            for (attr = GX_VA_POS, shift = 2; attr <= GX_VA_TEX7; attr++, shift += 2) {
                type = (entry->setting >> shift) & 3;
                if (type != 0) {
                    desc[descCount].mAttr = attr;
                    desc[descCount].mType = type;
                    descCount++;
                }
            }
            type = (entry->setting >> 26) & 3;
            if (type != 0) {
                desc[descCount].mAttr = attr;
                desc[descCount].mType = type;
                descCount++;
            }
            desc[descCount].mAttr = GX_VA_NULL;
            GXSetVtxDescv(desc);
            break;
        case DISPLAY_STATE_KIND_CALLBACK:

            GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
            dkJungle_setupScreenTexGen(dispObj, view);
            break;
        case DISPLAY_STATE_KIND_SKIN_MTX:
            break;
        }
        if (entry->primitiveList != NULL) {
            GXCallDisplayList(entry->primitiveList, entry->listSize);
        }
    }
}

// .text:0x000EE388 size:0x2F4 mapped:0x8072D41C
void dkJungle_updateDistortionSway(void) {
    f32 angle;
    f32 limit;

    if (pickSwayTarget) {
        rand();
        angle = 6.2831855f * (rand() / 32767.0f);
        swayTarget.x = 0.01f * (f32)cos(angle);
        swayTarget.y = 0.01f * (f32)sin(angle);
        swayTarget.z = 0.0f;
        PSVECSubtract(&swayTarget, &swayOffset, &swayVelocity);
        if (PSVECMag(&swayVelocity)) {
            PSVECNormalize(&swayVelocity, &swayVelocity);
        }
        PSVECScale(&swayVelocity, 0.0005f, &swayVelocity);
        pickSwayTarget = 0;
    }
    PSVECAdd(&swayOffset, &swayVelocity, &swayOffset);
    limit = PSVECMag(&swayTarget);
    if (PSVECMag(&swayOffset) > limit) {
        swayVelocity.x *= -1.0f;
        swayVelocity.y *= -1.0f;
        PSVECScale(&swayTarget, 2.0f, &swayTarget);
    } else if (PSVECDotProduct(&swayOffset, &swayTarget) <= 0.0f) {
        swayOffset.x = swayOffset.y = 0.0f;
        pickSwayTarget = 1;
    }
    if (pickZoomTarget) {
        zoomTarget = 0.0005f * (2.0 * (rand() / 32767.0f - 0.5));
        pickZoomTarget = 0;
        zoomVelocity = 0.000025f * (fabsInline(zoomTarget) / zoomTarget);
        zoomOffset = 0.0f;
    }
    zoomOffset += zoomVelocity;
    if (fabsInline(zoomOffset) >= fabsInline(zoomTarget)) {
        zoomVelocity *= -1.0f;
    } else if ((s32)(fabsInline(zoomOffset) / zoomOffset) != (s32)(fabsInline(zoomTarget) / zoomTarget)) {
        pickZoomTarget = 1;
    }
#if VERSION <= VERSION_JP
    if (lbl_3_bss_AEF8_GYQJ01) {
        memset(&swayOffset, 0, sizeof(swayOffset));
        pickSwayTarget = 1;
    }
#endif
}

// .text:0x000EE100 size:0x288 mapped:0x8072D194
void dkJungle_setupScreenTexGen(struct DODisplayObj* dispObj, Mtx view) {
    Mtx camMtx;
    Mtx model;
    Mtx tmp;
    Mtx44 proj;
    GXColor white;
    f32 scale;
    camera_803c639c_s* cam;

    white.r = 0xFF;
    white.g = 0xFF;
    white.b = 0xFF;
    white.a = 0xFF;
    GXSetChanMatColor(GX_COLOR0A0, white);
    GXSetNumChans(1);
    scale = zoomOffset;
    PSMTXCopy(dispObj->worldMatrix, model);
    PSMTXCopy(view, camMtx);
    camMtx[0][3] += swayOffset.x;
    camMtx[1][3] += swayOffset.y;
    scale = 1.0f + scale;
    camMtx[0][0] *= scale;
    camMtx[0][1] *= scale;
    camMtx[0][2] *= scale;
    camMtx[1][0] *= scale;
    camMtx[1][1] *= scale;
    camMtx[1][2] *= scale;
    PSMTXConcat(camMtx, model, model);
    PSMTXIdentity(tmp);
    cam = getDrawCamera(getCurrentDrawView());
    PSMTX44Copy(cam->proj, proj);
    tmp[0][0] = proj[0][0];
    tmp[0][2] = proj[0][2];
    tmp[1][1] = proj[1][1];
    tmp[1][2] = proj[1][2];
    tmp[2][2] = proj[3][2];
    PSMTXConcat(tmp, model, model);
    PSMTXIdentity(tmp);
    tmp[0][0] = 0.5f;
    tmp[0][2] = 0.5f;
    tmp[1][1] = -0.5f;
    tmp[1][2] = 0.5f;
    tmp[2][2] = 1.0f;
    tmp[2][3] = 0.0f;
    tmp[1][3] = 0.0f;
    tmp[0][3] = 0.0f;
    PSMTXConcat(tmp, model, model);
    GXLoadTexMtxImm(model, GX_TEXMTX0, GX_MTX3x4);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX3X4, GX_TG_POS, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

// .text:0x000EE0BC size:0x44 mapped:0x8072D150
int dkJungle_getComponentSize(u8 flags) {
    switch ((u8)(flags >> 4)) {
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

// .text:0x000EDFAC size:0x110 mapped:0x8072D040
void dkJungle_updateAmbientSound(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_READY) {
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        if (!ambientSoundPaused) {
            updateAndRemoveStadiumEmitter(ambientEmitterA);
            updateAndRemoveStadiumEmitter(ambientEmitterB);
            ambientSoundPaused = 1;
        }
        return;
    }
    if (ambientSoundPaused) {
        ambientEmitterA = initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + DK_SOUND_AMBIENT_A, NULL, NULL, 4);
        ambientEmitterB = initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + DK_SOUND_AMBIENT_B, NULL, NULL, 5);
        ambientSoundPaused = 0;
    } else {
        updateOrRemoveEmitter(ambientEmitterA, NULL, NULL);
        updateOrRemoveEmitter(ambientEmitterB, NULL, NULL);
    }
}

