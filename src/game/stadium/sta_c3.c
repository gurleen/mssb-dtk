#define SQRT2_LINKAGE static
#include "game/stadium/sta_c3.h"
#define REP_HEADER_DATA_FN getRepHeaderData_staC3
#include "header_rep_data.h"
#include "game/stadium/stadium_framework.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "main/graphics/shadow_map.h"
#include "main/graphics/shadow_blob.h"

#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "C3/control.h"
#include "stl/math.h"
#include "Dolphin/rand.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "game/math/game_math.h"
#include "game/ball/ball_physics.h"
#include "game/fielding/fielder.h"
#include "game/sound/m_sound.h"
#include "game/stadium/stadium_star.h"
#include "musyx/musyx.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "main/model/actor_object.h"
#include "main/system/memory_stack.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "HugeAnimStruct.h"
#include "game/stadium/stadium_hazards.h"

typedef enum _PARK_OBJ_TYPE {
    PARK_OBJ_PLANT = 0,
    PARK_OBJ_PROP = 1, // the moving scenery model
    PARK_OBJ_END = 2,  // ends the placement table
} PARK_OBJ_TYPE;

typedef enum _PLANT_TYPE {
    PLANT_TYPE_BITER = 0, // red: catches the ball and spits it out
    PLANT_TYPE_STAR = 1,  // yellow: gives a star when the ball hits it
} PLANT_TYPE;

// Index into plantAnimBanks.
typedef enum _PLANT_ANIM {
    PLANT_ANIM_IDLE = 0,
    PLANT_ANIM_POP_UP = 1,
    PLANT_ANIM_SWAY_BITER = 2,
    PLANT_ANIM_SWAY_STAR = 3,
    PLANT_ANIM_SNAP_LOW = 4,   // at a ball below 5 units
    PLANT_ANIM_SNAP_HIGH = 5,
    PLANT_ANIM_SNAP_STILL = 6, // at a ball that is not moving
    PLANT_ANIM_HOLD = 7,       // turns to the direction it will spit in
    PLANT_ANIM_SPIT = 8,
    PLANT_ANIM_SHRINK = 9,
    PLANT_ANIM_COUNT = 10,
} PLANT_ANIM;

// One entry per piranha-plant slot (11 slots, 10 usable).
typedef struct _YoshiPlantPlacement {
    /*0x00*/ Vec pos;
    /*0x0C*/ f32 rotation;
    /*0x10*/ E(u8, PARK_OBJ_TYPE) type;
    /*0x11*/ u8 _11;
    /*0x12*/ u8 group;
    /*0x13*/ u8 _13;
    /*0x14*/ f32 spitAngleBase;
    /*0x18*/ f32 spitAngleRange;
} YoshiPlantPlacement; // size 0x1C

// Names from the annotated Ghidra project, except PLANT_POP_UP: parkPlant_checkForBall sets it
// together with the pop-up animation and parkPlant_updatePopUp moves it on to TRACKING.
typedef enum _PLANT_STATE {
    PLANT_IDLE = 0,
    PLANT_POP_UP = 1,
    PLANT_TRACKING = 2,
    PLANT_SPIT = 3,
    PLANT_STAR = 4,
    PLANT_SHRINK = 5,
} PLANT_STATE;

// Plant view of a stadiumObjectCollision.objects[] entry (the region past 0x98
// is laid out per hazard kind, as in sta_c1.c).
typedef struct _YoshiPlantObj {
    /*0x00*/ Control control;
    /*0x44*/ u8 _44[0x74 - 0x44];
    /*0x74*/ ActorObjectEntry* actor;
    /*0x78*/ u8 _78[0x9C - 0x78];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, PARK_OBJ_TYPE) type;
    /*0x9E*/ u8 plantID;
    /*0x9F*/ u8 _9F;
    /*0xA0*/ Vec pos;
    /*0xAC*/ u32 animBank;
    /*0xB0*/ f32 rotation;
    /*0xB4*/ f32 scale;
    /*0xB8*/ f32 animFrame;
    /*0xBC*/ f32 spitAngle;
    /*0xC0*/ f32 rotationSpeed;
    /*0xC4*/ E(u8, PLANT_STATE) state;
    /*0xC5*/ u8 stateFrame;
    /*0xC6*/ u8 stateDuration;
    /*0xC7*/ E(u8, BOOL) hasPoppedUp; // during this play
    /*0xC8*/ E(u8, PLANT_TYPE) plantType;
    /*0xC9*/ E(u8, BOOL) starGiven; // it is always a biter from then on
    /*0xCA*/ E(u8, BOOL) holdingBall;
    /*0xCB*/ E(s8, PLANT_ANIM) curAnim;
    /*0xCC*/ u8 _CC[0xE8 - 0xCC];
} YoshiPlantObj; // size 0xE8

// The bones of the plant model that the code reads matrices from.
#define PLANT_BONE_HEAD 16 // carries the collision mesh and the mouth
#define PLANT_BONE_HELD_BALL 17
#define PLANT_BONE_MTX(actor, bone) ((actor)->boneArray[bone]->forwardMtx)

#define PARK_PLANT_SLOTS 10
// StadiumObject slots the park allocates.
#define YOSHI_PARK_OBJECT_COUNT 20
// Entries in the file list processed by the park's file loader.
#define YOSHI_PARK_FILE_ENTRY_COUNT 14

// What each file of the stadium's archive holds. The European release puts the table first in .data.
#define YOSHI_PARK_FILE_TYPES \
    {                                                                                                       \
        STADIUM_FILE_TEXTURES, STADIUM_FILE_MODEL_SKIN, STADIUM_FILE_MODEL_ANIM, STADIUM_FILE_COLLISION,    \
        STADIUM_FILE_ANIM, STADIUM_FILE_ANIM, STADIUM_FILE_ANIM, STADIUM_FILE_ANIM, STADIUM_FILE_ANIM,      \
        STADIUM_FILE_ANIM, STADIUM_FILE_ANIM, STADIUM_FILE_ANIM, STADIUM_FILE_ANIM, STADIUM_FILE_ANIM,      \
    }
#if VERSION >= VERSION_EU
static u8 yoshiParkFileTypes[YOSHI_PARK_FILE_ENTRY_COUNT] = YOSHI_PARK_FILE_TYPES;
#endif
// One slot more than the placements it holds; the clearing loops write the end marker to unused rows.
static YoshiPlantPlacement plantPlacements[PARK_PLANT_SLOTS + 1] = {
    { { -18.0f, 0.0f, 52.0f }, 0.0f, PARK_OBJ_PLANT, 1, 1, 0, 0.0f, 360.0f },
    { { -35.0f, 0.0f, 35.0f }, 0.0f, PARK_OBJ_PLANT, 1, 2, 0, 315.0f, 180.0f },
    { { 35.0f, 0.0f, 35.0f }, 0.0f, PARK_OBJ_PLANT, 1, 3, 0, 225.0f, 180.0f },
    { { 18.0f, 0.0f, 52.0f }, 0.0f, PARK_OBJ_PLANT, 1, 4, 0, 0.0f, 360.0f },
    { { 34.0f, 0.0f, 78.0f }, 0.0f, PARK_OBJ_PLANT, 1, 5, 0, 0.0f, 360.0f },
    { { -34.0f, 0.0f, 78.0f }, 0.0f, PARK_OBJ_PLANT, 1, 6, 0, 0.0f, 360.0f },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, PARK_OBJ_END, 0, 0xFF, 0, 0.0f, 0.0f },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f },
};
#if VERSION < VERSION_EU
static u8 yoshiParkFileTypes[YOSHI_PARK_FILE_ENTRY_COUNT] = YOSHI_PARK_FILE_TYPES;
#endif

// MWCC lays these out in reverse declaration order, so they are declared from the
// highest address (plantAnimBanks, 0xAE18) down to lbl_3_bss_AE00.
static u32 lbl_3_bss_AE40[4];
#if VERSION < VERSION_EU
static u32 plantAnimBanks[10];
#endif
static u8 parkPlantCount;
static u8 firstParkPlant;
static u8 yoshiParkPropCount;
static u8 firstYoshiParkProp;
#if VERSION >= VERSION_EU
static u32 plantAnimBanks[10];
#endif
static u8 ambientActive;
static s32 ambientTimerA;
static s32 ambientTimerB;
static s32 ambientEmitter;
static u8 meshBoundsInLocalSpace;
static u8 lbl_3_bss_AE00;

static inline void setPlantPlacement(StadiumObject* obj, int i, const YoshiPlantPlacement* cur) {
    YoshiPlantObj* plant = (YoshiPlantObj*)obj;

    plant->index = i;
    plant->type = PARK_OBJ_PLANT;
    plant->plantID = cur->group;
}

// .text:0x000E4FC4 size:0x8B8 mapped:0x80724058
void loadYoshiPark(void** files) {
    Vec offset = { 0.0f, 3.6f, -2.0f };
    GameInitVariables* settings;
    StadiumObject* o;
    StadiumObject* entry;
    ActorObjectEntry* act;
    u32* ids;
    s32 count;
    s32 i;
    u8 done;
    u8 propActorIndex;
    u8 plantCount;
    u8 idx;
    u8 actorCount;

    count = 0;
    done = FALSE;
    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    stadiumObjectCollision.updateFunc = yoshiPark_updateAmbientSounds;
    ambientActive = FALSE;
    ids = stadiumObjectCollision.fileEntryIndices = _OSAllocFromHeap(4, YOSHI_PARK_FILE_ENTRY_COUNT * sizeof(u32));
    processStadiumFileObjects(yoshiParkFileTypes, YOSHI_PARK_FILE_ENTRY_COUNT, (u8*)files, ids);

    plantCount = 0;
    for (i = 0; i < PARK_PLANT_SLOTS; i++) {
        if (plantPlacements[i].type == PARK_OBJ_END) {
            break;
        }
        plantCount++;
    }
    actorCount = plantCount;
    actorCount++;
    hugeAnimStruct.actorTables[3] = ActorObjectInitTable(actorCount);
    stadiumObjectCollision.propCount = actorCount;
    idx = 0;
    for (i = 0; i < plantCount; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[1]], 0, (int)files[ids[1] + 2]);
        allocStadiumBoneAnimPipes(&hugeAnimStruct.actorTables[3]->entries[i]);
    }
    propActorIndex = idx;
    for (i = 0; i < 1; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[2]], 0, 0);
        actorSetAnimBank(&hugeAnimStruct.actorTables[3]->entries[idx], (u32)files[ids[2] + 2]);
        act = &hugeAnimStruct.actorTables[3]->entries[idx];
        act->frame = 180.0f;
        act->framePending = TRUE;
        setActorAnimFrame(hugeAnimStruct.actorTables[3]->entries[idx].actor,
                          hugeAnimStruct.actorTables[3]->entries[idx].frame);
    }
    for (i = 0; i < PLANT_ANIM_COUNT; i++) {
        plantAnimBanks[i] = (u32)files[ids[i + 4]];
    }
    for (i = 0; i < actorCount; i++) {
        storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }

    stadiumObjectCollision.objectCount = YOSHI_PARK_OBJECT_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(0x20, YOSHI_PARK_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.objects, 0, YOSHI_PARK_OBJECT_COUNT * sizeof(StadiumObject));
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, YOSHI_PARK_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.savedObjects, 0, YOSHI_PARK_OBJECT_COUNT * sizeof(StadiumObject));
    settings = &g_d_GameSettings;
    o = stadiumObjectCollision.objects;
    entry = o;

    if (settings->GameModeSelected == GAME_TYPE_MINIGAMES) {
        stadiumObjectCollision.preUpdateFunc = NULL;
    } else {
        firstParkPlant = 0;
        for (i = 0; i < PARK_PLANT_SLOTS; i++, count++) {
            const YoshiPlantPlacement* cur = &plantPlacements[i];
            int actorIndex = i;
            YoshiPlantObj* plant = (YoshiPlantObj*)entry;

            if (cur->type == PARK_OBJ_END) {
                done = TRUE;
            }
            if (done) {
                for (; i < PARK_PLANT_SLOTS + 1; i++) {
                    plantPlacements[i].type = PARK_OBJ_END;
                }
                break;
            }
            setPlantPlacement(entry, i, cur);
            o->model = &hugeAnimStruct.actorTables[3]->entries[actorIndex];
            o->triangles = files[ids[3]];
            o->update = (StadiumObjectCallback)parkPlant_update;
            o->onHit = parkPlant_ballHit;
            o->isVisible = TRUE;
            o->hasCollision = o->isVisible && o->triangles != NULL;
            o->shadowEnabled = TRUE;
            parkPlant_resetTransform(plant);
            parkPlant_setIdleAnim(plant);
            o->fadeByDepth = FALSE;
            o->alpha = 0xFF;
            o->preDraw = (StadiumObjectCallback)parkPlant_setTexture;
            o->effect = NULL;
            o->facesCamera = FALSE;
            o->cameraBone = -1;
            o->drawPass = 1;
            entry = ++o;
            parkPlantCount++;
        }
    }

    firstYoshiParkProp = count;
    ((YoshiPlantObj*)entry)->index = 0;
    ((YoshiPlantObj*)entry)->type = PARK_OBJ_PROP;
    ((YoshiPlantObj*)entry)->plantID = 0;
    o->model = &hugeAnimStruct.actorTables[3]->entries[propActorIndex];
    o->triangles = NULL;
    o->update = (StadiumObjectCallback)yoshiPark_updatePropAnim;
    o->onHit = NULL;
    o->isVisible = TRUE;
    o->hasCollision = 0;
    o->shadowEnabled = FALSE;
    ((Control*)o)->type = 0;
    o->fadeByDepth = FALSE;
    o->alpha = 0xFF;
    o->preDraw = NULL;
    o->effect = NULL;
    o->facesCamera = FALSE;
    o->cameraBone = -1;
    o->drawPass = 1;
    entry = ++o;
    yoshiParkPropCount++;
    count++;
    stadiumObjectCollision.objectCount = count;
    // Never true, as objectCount was just set to count.
    if (stadiumObjectCollision.objectCount > count) {
        for (i = count; i < stadiumObjectCollision.objectCount; i++) {
            ((YoshiPlantObj*)entry)->type = PARK_OBJ_PLANT;
            o->model = NULL;
            o->triangles = NULL;
            o->update = NULL;
            o->onHit = NULL;
            o->isVisible = FALSE;
            o->hasCollision = 0;
            o->fadeByDepth = FALSE;
            ((Control*)o)->type = 0;
            CTRLSetTranslation((Control*)o, 0.0f, 0.0f, 0.0f);
            CTRLSetRotation((Control*)o, 0.0f, 0.0f, 0.0f);
            o->alpha = 0;
            o->effect = NULL;
            o->facesCamera = FALSE;
            o->cameraBone = -1;
            entry = ++o;
        }
    }

    stadiumObjectCollision.hazardBoxes = NULL;
    if (settings->GameModeSelected != GAME_TYPE_MINIGAMES) {
        yoshiPark_buildBoundingBoxes();
    }
}

// .text:0x000E4EF4 size:0xD0 mapped:0x80723F88
void yoshiPark_buildBoundingBoxes(void) {
    StadiumObjectCollision* common = &stadiumObjectCollision;
    s32 idx;
    s32 count;
    u32 size = common->objectCount * (s32)sizeof(u16) + common->objectCount * (s32)sizeof(s32) +
               common->objectCount * (s32)sizeof(f32) + common->objectCount * 2 * (s32)sizeof(Vec);

    if (common->hazardBoxes == NULL) {
        common->hazardBoxes = (VecSrcDst*)_OSAllocFromHeap(4, size);
        stadiumObjectCollision.boxObjectCounts =
            (s32*)((Vec*)common->hazardBoxes + stadiumObjectCollision.objectCount * 2);
        stadiumObjectCollision.boxObjectIndices =
            (s32*)(stadiumObjectCollision.boxObjectCounts + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectStarts =
            (u16*)(stadiumObjectCollision.boxObjectIndices + stadiumObjectCollision.objectCount);
    }
    memset(common->hazardBoxes, 0, size);
    idx = 0;
    count = 0;
    yoshiPark_buildPlantBoundingBoxes(&idx, &count);
    stadiumObjectCollision.boundingBoxCount = idx;
}

// .text:0x000E4CB0 size:0x244 mapped:0x80723D44
void yoshiPark_buildPlantBoundingBoxes(s32* idx, s32* count) {
    Control ctrl;
    Mtx m;
    Vec pos;
    StadiumObject* obj;
    s32 off;
    s32 i;
    s32 j;

    for (i = 0; i < PARK_PLANT_SLOTS; i++) {
        off = stadiumObjectCollision.boxObjectStarts[*idx] =
            stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1];
        initBoundingBoxLimits();
        for (j = 0; j < PARK_PLANT_SLOTS; j++) {
            if (i != plantPlacements[j].group || plantPlacements[j].type == PARK_OBJ_END) {
                continue;
            }
            if (stadiumObjectCollision.objects[*count].hasCollision) {
                stadiumObjectCollision.boxObjectIndices[off] = *count;
                off++;
                stadiumObjectCollision.boxObjectCounts[*idx]++;
                obj = &stadiumObjectCollision.objects[*count];
                ctrl = *(Control*)obj;
                CTRLGetTranslation(&ctrl, &pos.x, &pos.y, &pos.z);
                CTRLSetTranslation(&ctrl, pos.x - 4.0, pos.y, pos.z - 4.0);
                CTRLBuildMatrix(&ctrl, m);
                transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                CTRLSetTranslation(&ctrl, 4.0 + pos.x, pos.y - 10.0, 4.0 + pos.z);
                CTRLBuildMatrix(&ctrl, m);
                transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                (*count)++;
            }
        }
        if ((u32)stadiumObjectCollision.boxObjectCounts[*idx] != 0) {
            storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2],
                                        &((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2 + 1]);
            (*idx)++;
        }
    }
}

// .text:0x000E4BE8 size:0xC8 mapped:0x80723C7C
// The collision mesh of an object and its matrix. NULL when the ball passes through it.
TriangleGroup* yoshiPark_getHazardTriangles(int offset, Mtx m) {
    YoshiPlantObj* plant = (YoshiPlantObj*)&stadiumObjectCollision.objects[offset];
    Mtx joint;

    CTRLBuildMatrix((Control*)&stadiumObjectCollision.objects[offset], m);
    if (plant->type == PARK_OBJ_PLANT) {
        if (plant->plantType == PLANT_TYPE_BITER || plant->state == PLANT_IDLE || plant->state == PLANT_SHRINK || plant->state == PLANT_STAR) {
            return NULL;
        }
        PSMTXCopy(PLANT_BONE_MTX(plant->actor->actor, PLANT_BONE_HEAD), joint);
        PSMTXConcat(m, joint, m);
    }
    return stadiumObjectCollision.objects[offset].triangles;
}

// .text:0x000E4A38 size:0x1B0 mapped:0x80723ACC
// Not called, and drops what it computes. Probably left over from debugging the plant collision.
void yoshiPark_calcMeshBounds(Mtx m, StadiumMeshData* mesh) {
    int count;
    StadiumVertexGroup* p = mesh->groups;
    Vec out;
    Vec ball;
    f32 minX = 10000.0f;
    f32 minY = minX;
    f32 minZ = minX;
    f32 maxX = -10000.0f;
    f32 maxY = maxX;
    f32 maxZ = maxX;
    u32 n;

    while (TRUE) {
        n = p->vertexCount;
        if (n == 0) {
            break;
        }
        if (p->isTriangleStrip != 0) {
            count = n + 2;
        } else {
            count = n * 3;
        }
        p = (StadiumVertexGroup*)p->vertices;
        do {
            if (meshBoundsInLocalSpace == 0) {
                PSMTXMultVec(m, (Vec*)p, &out);
            } else {
                PSVECScale((Vec*)p, 1.0f, &out);
            }
            p = (StadiumVertexGroup*)((StadiumVertex*)p + 1);
            if (minX > out.x) {
                minX = out.x;
            }
            if (minY > out.y) {
                minY = out.y;
            }
            if (minZ > out.z) {
                minZ = out.z;
            }
            if (maxX < out.x) {
                maxX = out.x;
            }
            if (maxY < out.y) {
                maxY = out.y;
            }
            if (maxZ < out.z) {
                maxZ = out.z;
            }
        } while (--count != 0);
    }
    PSVECScale((Vec*)&g_Ball.ballPosition, 1.0f, &ball);
}

// .text:0x000E48D0 size:0x168 mapped:0x80723964
void parkPlant_reset(YoshiPlantObj* plant) {
    parkPlant_resetTransform(plant);
    parkPlant_setIdleAnim(plant);
    plant->stateFrame = 0;
    plant->state = PLANT_IDLE;
    plant->hasPoppedUp = FALSE;
    plant->plantType = PLANT_TYPE_BITER;
    if (plant->holdingBall) {
        setBallInactiveVariables();
        plant->holdingBall = FALSE;
        plant->rotationSpeed = 0.0f;
    }
}

// .text:0x000E4760 size:0x170 mapped:0x807237F4
// Not called. Also lets the plant give a star again.
void parkPlant_resetWithStar(YoshiPlantObj* plant) {
    parkPlant_reset(plant);
    plant->starGiven = FALSE;
}

// .text:0x000E4658 size:0x108 mapped:0x807236EC
void parkPlant_resetTransform(YoshiPlantObj* plant) {
    plant->control.type = 0;
    CTRLSetTranslation(&plant->control, plantPlacements[plant->index].pos.x, 0.24f + plantPlacements[plant->index].pos.y,
                       plantPlacements[plant->index].pos.z);
    PSVECScale(&plantPlacements[plant->index].pos, 1.0f, &plant->pos);
    plant->pos.y -= 0.24f;
    parkPlant_resetRotation(plant);
    parkPlant_resetScale(plant);
}

// .text:0x000E45F0 size:0x68 mapped:0x80723684
void parkPlant_resetRotation(YoshiPlantObj* plant) {
    CTRLSetRotation(&plant->control, 0.0f, plantPlacements[plant->index].rotation, 0.0f);
    plant->rotation = plantPlacements[plant->index].rotation;
}

// .text:0x000E45A8 size:0x48 mapped:0x8072363C
void parkPlant_resetScale(YoshiPlantObj* plant) {
    CTRLSetScale(&plant->control, 0.2f, 0.2f, 0.2f);
    plant->scale = 0.2f;
}

// .text:0x000E4554 size:0x54 mapped:0x807235E8
void parkPlant_setIdleAnim(YoshiPlantObj* plant) {
    parkPlant_setAnim(plant, PLANT_ANIM_IDLE);
}

static const u8 popUpDurations[3] = { 20, 20, 20 };
static const f32 animSpeeds[3] = { 0.8f, 1.0f, 1.2f };

// .text:0x000E3B88 size:0x9CC mapped:0x80722C1C
void parkPlant_update(YoshiPlantObj* plant) {
    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        if (plant->state != PLANT_IDLE) {
            parkPlant_reset(plant);
        } else if (plant->hasPoppedUp) {
            parkPlant_resetRotation(plant);
            parkPlant_setIdleAnim(plant);
            if (plant->holdingBall) {
                setBallInactiveVariables();
                plant->holdingBall = FALSE;
                plant->rotationSpeed = 0.0f;
            }
            plant->hasPoppedUp = FALSE;
        }
    } else {
        if (plant->holdingBall) {
            Mtx joint;
            Mtx m;
            Vec held = { 0.0f, 0.0f, 0.0f };

            PSMTXCopy(PLANT_BONE_MTX(plant->actor->actor, PLANT_BONE_HELD_BALL), joint);
            CTRLBuildMatrix(&plant->control, m);
            PSMTXConcat(m, joint, m);
            PSMTXMultVec(m, &held, &held);
            held.y *= -1.0f;
            g_Ball.ballPosition.x = held.x;
            g_Ball.ballPosition.y = held.y;
            g_Ball.ballPosition.z = held.z;
        }
        if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED && plant->state != PLANT_IDLE &&
            plant->state != PLANT_SHRINK) {
            plant->state = PLANT_SHRINK;
            if (plant->curAnim != PLANT_ANIM_POP_UP) {
                parkPlant_setAnim(plant, PLANT_ANIM_SHRINK);
            } else {
                ACTSetPlayForward(plant->actor->actor, FALSE);
            }
        }
        switch (plant->state) {
        case PLANT_IDLE:
            parkPlant_checkForBall(plant);
            break;
        case PLANT_POP_UP:
            parkPlant_updatePopUp(plant);
            break;
        case PLANT_TRACKING:
            parkPlant_updateTracking(plant);
            break;
        case PLANT_SPIT:
            parkPlant_updateSpit(plant);
            break;
        case PLANT_STAR:
            parkPlant_updateStarSpit(plant);
            break;
        case PLANT_SHRINK:
            parkPlant_updateShrink(plant);
            break;
        }
    }
    parkPlant_updateAnim(plant);
    if (plant->state != PLANT_IDLE && plant->state < PLANT_SHRINK && plant->plantType == PLANT_TYPE_BITER) {
        parkPlant_knockOutFielders(plant);
    }
}

// .text:0x000E3914 size:0x274 mapped:0x807229A8
// Pops the plant up when the ball comes near, with 3 in 10 odds of a star plant until it has given its star.
void parkPlant_checkForBall(YoshiPlantObj* plant) {
    Vec head;
    Vec delta;
    u8 swing;

    if (plant->hasPoppedUp) {
        return;
    }
    if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
        return;
    }
    if (g_Ball.ballPosition.y > 11.0) {
        return;
    }
    head = plant->pos;
    head.y += 1.4000000000000001;
    PSVECSubtract((Vec*)&g_Ball.ballPosition, &head, &delta);
    delta.y = 0.0f;
    if (PSVECMag(&delta) <= 12.5) {
        swing = g_Ball.currentStarSwing2;
        if (!((swing == CAPTAIN_STAR_TYPE_WARIO) | (swing == CAPTAIN_STAR_TYPE_WALUIGI) | (swing == CAPTAIN_STAR_TYPE_PEACH) |
              (swing == CAPTAIN_STAR_TYPE_DAISY))) {
            plant->state = PLANT_POP_UP;
            parkPlant_setAnim(plant, PLANT_ANIM_POP_UP);
            if (plant->starGiven == FALSE) {
                plant->plantType = rng(100) / 70;
            } else {
                plant->plantType = PLANT_TYPE_BITER;
            }
            plant->stateFrame = 0;
            plant->stateDuration = popUpDurations[rng(3)];
            plant->hasPoppedUp = TRUE;
            playStadiumHazardSound(YOSHI_SOUND_PLANT_POP_UP);
        }
    }
}

// .text:0x000E3764 size:0x1B0 mapped:0x807227F8
void parkPlant_updatePopUp(YoshiPlantObj* plant) {
    plant->stateFrame++;
    plant->scale += 1.0857142857142859 / plant->stateDuration;
    CTRLSetScale(&plant->control, plant->scale, plant->scale, plant->scale);
    plant->pos.y = -(1.2 * plant->scale);
    CTRLSetTranslation(&plant->control, plant->pos.x, -plant->pos.y, plant->pos.z);
    if (parkPlant_updateSnap(plant)) {
        if (parkPlant_tryCatchBall(plant)) {
            return;
        }
    } else {
        parkPlant_faceBall(plant);
    }
    if (plant->stateFrame >= plant->stateDuration) {
        plant->state = PLANT_TRACKING;
    }
}

// .text:0x000E3668 size:0xFC mapped:0x807226FC
void parkPlant_updateTracking(YoshiPlantObj* plant) {
    if (parkPlant_updateSnap(plant)) {
        parkPlant_tryCatchBall(plant);
    } else {
        parkPlant_faceBall(plant);
    }
}

// .text:0x000E3284 size:0x3E4 mapped:0x80722318
E(u8, BOOL) parkPlant_tryCatchBall(YoshiPlantObj* plant) {
    Mtx m;
    Mtx joint;
    Vec mouth = { 0.0f, 0.0f, 0.0f };
    Vec down = { 0.0f, -1.0f, 0.0f };
    Vec cross;
    Vec facing;
    Vec aimDir;
    f32 reach;
    f32 rad;
    f32 ang;

    PSMTXCopy(PLANT_BONE_MTX(plant->actor->actor, PLANT_BONE_HEAD), joint);
    CTRLBuildMatrix(&plant->control, m);
    PSMTXConcat(m, joint, m);
    PSMTXMultVec(m, &mouth, &mouth);
    mouth.y *= -1.0f;
    reach = 2.2f * plant->scale;
    if ((f32)fabs(calculateBallInterceptDistance(&g_Ball.pastCoordinates[0], &g_Ball.ballPosition,
                                                 (VecXYZ*)&mouth, NULL)) <= reach) {
        plant->state = PLANT_SPIT;
        parkPlant_setAnim(plant, PLANT_ANIM_HOLD);
        plant->holdingBall = TRUE;
        setValsForPlantCatches();
        ang = plantPlacements[plant->index].spitAngleBase;
        plant->spitAngle = ang + (s16)rng((s16)(u32)(10.0f * plantPlacements[plant->index].spitAngleRange)) / 10.0;
        g_Ball.physicsSubstruct.velocity.z = 0.0f;
        g_Ball.physicsSubstruct.velocity.y = 0.0f;
        g_Ball.physicsSubstruct.velocity.x = 0.0f;
        facing.x = sinf_kludge(-(0.017453292f * plant->rotation));
        facing.y = 0.0f;
        facing.z = -cosf_kludge(-(0.017453292f * plant->rotation));
        aimDir.x = sinf_kludge(0.017453292f * plant->spitAngle);
        aimDir.y = 0.0f;
        aimDir.z = -cosf_kludge(0.017453292f * plant->spitAngle);
#if VERSION >= VERSION_US
        PSVECNormalize(&facing, &facing);
        PSVECNormalize(&aimDir, &aimDir);
#endif
        rad = acos(PSVECDotProduct(&facing, &aimDir));
        ang = rad;
        if (ang) {
            PSVECCrossProduct(&facing, &aimDir, &cross);
            if (!(PSVECDotProduct(&cross, &down) > 0.0f)) {
                ang *= -1.0f;
            }
        }
        plant->rotationSpeed = -(57.29578f * (ang / 60.0f));
        playStadiumHazardSound(YOSHI_SOUND_PLANT_CATCH);
        return TRUE;
    }
    return FALSE;
}

// .text:0x000E3044 size:0x240 mapped:0x807220D8
void parkPlant_updateSpit(YoshiPlantObj* plant) {
    f32 speed = plant->actor->speed;
    f32 ang;
    f32 x;
    f32 z;

    if (plant->curAnim == PLANT_ANIM_HOLD) {
        plant->rotation += plant->rotationSpeed;
        CTRLSetRotation(&plant->control, 0.0f, plant->rotation, 0.0f);
    } else if (plant->animFrame >= 20.0 && plant->animFrame - speed < 20.0) {
        ang = plant->spitAngle;
        ang = 0.017453292f * ang;
        x = plant->scale * (5.0 * sinf_kludge(ang)) + plant->pos.x;
        z = plant->scale * (-5.0 * cosf_kludge(ang)) + plant->pos.z;
        g_Ball.ballPosition.x = x;
        g_Ball.ballPosition.y = 2.0 * plant->scale;
        g_Ball.ballPosition.z = z;
        g_Ball.physicsSubstruct.velocity.x = 0.1 * sinf_kludge(ang);
        g_Ball.physicsSubstruct.velocity.y = 0.0f;
        g_Ball.physicsSubstruct.velocity.z = 0.1 * -cosf_kludge(ang);
        setBallInactiveVariables();
        plant->holdingBall = FALSE;
        playStadiumHazardSound(YOSHI_SOUND_PLANT_SPIT);
    }
}

// .text:0x000E2F4C size:0xF8 mapped:0x80721FE0
void parkPlant_updateStarSpit(YoshiPlantObj* plant) {
    f32 speed = plant->actor->speed;
    f32 ang;
    f32 x;

    if (plant->animFrame >= 20.0 && plant->animFrame - speed < 20.0 && inningSetting.starSkillsSetting) {
        ang = -plant->rotation;
        ang = 0.017453292f * ang;
        x = plant->scale * (5.0 * sinf_kludge(ang)) + plant->pos.x;
        stadiumStar_award(x, -2.0 * plant->scale, plant->scale * (-5.0 * cosf_kludge(ang)) + plant->pos.z);
    }
}

// .text:0x000E2E78 size:0xD4 mapped:0x80721F0C
void parkPlant_updateShrink(YoshiPlantObj* plant) {
    if (plant->stateFrame == 0) {
        plant->plantType = PLANT_TYPE_BITER;
        plant->state = PLANT_IDLE;
    } else {
        plant->scale -= 1.0857142857142859 / plant->stateDuration;
        plant->pos.y = -(1.2 * plant->scale);
        CTRLSetTranslation(&plant->control, plant->pos.x, -plant->pos.y, plant->pos.z);
        CTRLSetScale(&plant->control, plant->scale, plant->scale, plant->scale);
        plant->stateFrame--;
    }
}

// .text:0x000E2B70 size:0x308 mapped:0x80721C04
E(u8, BOOL) parkPlant_updateSnap(YoshiPlantObj* plant) {
    Vec delta;

    if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
        return FALSE;
    }
    if (plant->plantType != PLANT_TYPE_BITER) {
        return FALSE;
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN || g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
        return FALSE;
    }
    if (plant->curAnim >= PLANT_ANIM_SNAP_LOW && plant->curAnim <= PLANT_ANIM_SNAP_STILL) {
        return TRUE;
    }
    PSVECSubtract((Vec*)&g_Ball.ballPosition, (Vec*)&g_Ball.pastCoordinates[0], &delta);
    if (0.0f != PSVECMag(&delta)) {
        return parkPlant_snapAtMovingBall(plant);
    }
    return parkPlant_snapAtStillBall(plant);
}

// .text:0x000E29B4 size:0x1BC mapped:0x80721A48
E(u8, BOOL) parkPlant_snapAtMovingBall(YoshiPlantObj* plant) {
    Vec pos = plant->pos;
    Vec diff;
    ActorObjectEntry* actor;
    f32 speed;
    f32 dist;

    PSVECSubtract((Vec*)&g_Ball.ballPosition, &pos, &diff);
    diff.y = 0.0f;
    dist = PSVECMag(&diff);
    if (5.5 * plant->scale > dist && g_Ball.ballPosition.y >= 1.5 * plant->scale &&
        g_Ball.ballPosition.y <= 8.5 * plant->scale) {
        if (g_Ball.ballPosition.y < 5.0 * plant->scale) {
            parkPlant_setAnim(plant, PLANT_ANIM_SNAP_LOW);
        } else {
            parkPlant_setAnim(plant, PLANT_ANIM_SNAP_HIGH);
        }
        speed = animSpeeds[rng(3)];
        actor = plant->actor;
        actor->speed = speed;
        actor->speedPending = 1;
        ACTSetSpeed(plant->actor->actor, plant->actor->speed);
        return TRUE;
    }
    return FALSE;
}

// .text:0x000E28DC size:0xD8 mapped:0x80721970
E(u8, BOOL) parkPlant_snapAtStillBall(YoshiPlantObj* plant) {
    Vec pos = plant->pos;
    Vec diff;

    PSVECSubtract((Vec*)&g_Ball.ballPosition, &pos, &diff);
    diff.y = 0.0f;
    if (2.5 >= PSVECMag(&diff)) {
        parkPlant_setAnim(plant, PLANT_ANIM_SNAP_STILL);
        return TRUE;
    }
    return FALSE;
}

// .text:0x000E266C size:0x270 mapped:0x80721700
void parkPlant_updateAnim(YoshiPlantObj* plant) {
    ActorObjectEntry* act = plant->actor;

    if (plant->animBank == 0) {
        return;
    }
    if (!(act->loopAnim & 1) && !ACTGetAnimTimeLeft(act->actor)) {
        switch (plant->curAnim) {
        case PLANT_ANIM_POP_UP:
            if (plant->state == PLANT_SHRINK || plant->state == PLANT_IDLE) {
                parkPlant_setAnim(plant, PLANT_ANIM_IDLE);
                break;
            }
            // fallthrough
        case PLANT_ANIM_SNAP_LOW:
        case PLANT_ANIM_SNAP_HIGH:
            if (plant->plantType == PLANT_TYPE_BITER) {
                parkPlant_setAnim(plant, PLANT_ANIM_SWAY_BITER);
            } else {
                parkPlant_setAnim(plant, PLANT_ANIM_SWAY_STAR);
            }
            break;
        case PLANT_ANIM_HOLD:
            plant->rotation = -plant->spitAngle;
            parkPlant_setAnim(plant, PLANT_ANIM_SPIT);
            CTRLSetRotation(&plant->control, 0.0f, plant->rotation, 0.0f);
            break;
        case PLANT_ANIM_SPIT:
            parkPlant_setAnim(plant, PLANT_ANIM_SHRINK);
            plant->state = PLANT_SHRINK;
            break;
        default:
            parkPlant_setAnim(plant, PLANT_ANIM_IDLE);
            break;
        }
    }
    AnimateActorBones(act->actor);
    plant->animFrame = ACTGetAnimTime(act->actor);
}

// .text:0x000E25D0 size:0x9C mapped:0x80721664
void parkPlant_setAnim(YoshiPlantObj* plant, u32 anim) {
    plant->animBank = plantAnimBanks[anim];
    actorSetAnimBank(plant->actor, plant->animBank);
    if (anim != PLANT_ANIM_IDLE && anim != PLANT_ANIM_SWAY_BITER && anim != PLANT_ANIM_SWAY_STAR) {
        plant->actor->loopAnim = 2;
        ACTSetLoop(plant->actor->actor, (u8)(plant->actor->loopAnim & 1));
    }
    plant->animFrame = plant->actor->frame;
    plant->curAnim = anim;
}

// .text:0x000E2324 size:0x2AC mapped:0x807213B8
// Knocks out fielders that come within reach of a biting plant.
void parkPlant_knockOutFielders(YoshiPlantObj* plant) {
    Mtx joint;
    Mtx m;
    Vec fielderPos;
    Vec delta;
    Vec dir;
    u8 fielders[7] = {
        FIELDING_POSITION_FIRST_BASE, FIELDING_POSITION_SECOND_BASE, FIELDING_POSITION_THIRD_BASE,
        FIELDING_POSITION_SHORTSTOP, FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_CENTER_FIELD,
        FIELDING_POSITION_RIGHT_FIELD
    };
    Vec mouth = { 0.0f, 0.0f, 0.0f };
    Vec down = { 0.0f, -1.0f, 0.0f };
    f32 reach;
    u32 i;

    if (plant->holdingBall) {
        return;
    }
    PSMTXCopy(PLANT_BONE_MTX(plant->actor->actor, PLANT_BONE_HEAD), joint);
    CTRLBuildMatrix(&plant->control, m);
    PSMTXConcat(m, joint, m);
    PSMTXMultVec(m, &mouth, &mouth);
    mouth.y *= -1.0f;
    reach = 2.2f * plant->scale;
    for (i = 0; i < 7; i++) {
        InMemFielder* fielder = &g_Fielders[fielders[i]];

        if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            continue;
        }
        fielderPos.x = fielder->pos.x;
        fielderPos.y = 1.5f;
        fielderPos.z = fielder->pos.z;
        PSVECSubtract(&mouth, &fielderPos, &delta);
        dir.x = delta.x;
        dir.y = 0.0f;
        dir.z = delta.z;
        PSVECNormalize(&dir, &dir);
        if (PSVECMag(&delta) <= reach) {
            int angle = calculateAngleFromCoordinates(dir.x, dir.z);

            processFielderKnockout(fielders[i], angle);
            if (plant->curAnim != PLANT_ANIM_SPIT && !plant->holdingBall) {
                parkPlant_setAnim(plant, PLANT_ANIM_SHRINK);
                plant->state = PLANT_SHRINK;
            }
            playStadiumHazardSound(YOSHI_SOUND_PLANT_KNOCKOUT);
        }
    }
}

// .text:0x000E22A4 size:0x80 mapped:0x80721338
void parkPlant_setTexture(YoshiPlantObj* plant) {
    DisplayStateList* texture =
        plant->actor->actor->pal->descriptorArray[0].layout->displayData->displayStateList;
    u8 index;

    texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
    if (plant->state == PLANT_IDLE) {
        return;
    }
    index = plant->plantType + 1; // 0 is the green plant, then one per PLANT_TYPE
    if (plant->state == PLANT_POP_UP || plant->state == PLANT_SHRINK) {
        if (plant->stateFrame % 2 == 0) {
            index = 0;
        }
    }
    texture->setting |= index;
}

// .text:0x000E2118 size:0x18C mapped:0x807211AC
void parkPlant_ballHit(int idx, int collisionType, void* hit) {
    YoshiPlantObj* plant = (YoshiPlantObj*)&stadiumObjectCollision.objects[idx];

    if (plant->state == PLANT_IDLE || plant->state == PLANT_SHRINK) {
        return;
    }
    if (plant->plantType != PLANT_TYPE_BITER && plant->state != PLANT_STAR) {
        if (g_Ball.AtBat_ContactResult > BALL_RESULT_TYPE_LANDED) {
            return;
        }
        plant->starGiven = TRUE;
        plant->state = PLANT_STAR;
        parkPlant_setAnim(plant, PLANT_ANIM_SPIT);
        playStadiumHazardSound(YOSHI_SOUND_PLANT_STAR_HIT);
    }
    ballState_thrown_to_holding();
    processFielderAutoCatch();
    g_FieldingLogic.knockoutFinished = TRUE;
}

// .text:0x000E2034 size:0xE4 mapped:0x807210C8
void parkPlant_faceBall(YoshiPlantObj* plant) {
    Vec toBall;
    Vec fwd = { 0.0f, 0.0f, -1.0f };
    f32 ang;

    PSVECSubtract((Vec*)&g_Ball.ballPosition, &plant->pos, &toBall);
    toBall.y = 0.0f;
    PSVECNormalize(&toBall, &toBall);
    PSVECNormalize(&fwd, &fwd);
    ang = 57.29578f * (f32)acos(PSVECDotProduct(&toBall, &fwd));
    if (toBall.x < 0.0f) {
        ang = 360.0f - ang;
    }
    plant->rotation = -ang;
    CTRLSetRotation(&plant->control, 0.0f, plant->rotation, 0.0f);
}

// .text:0x000E1FA8 size:0x8C mapped:0x8072103C
void yoshiPark_updatePropAnim(StadiumObject* obj) {
    ActorObjectEntry* act = ((YoshiPlantObj*)obj)->actor;
    void* actor = act->actor;

    if (act->frame + act->speed > 900.0f) {
        act->frame = 180.0f;
        act->framePending = 1;
        setActorAnimFrame(actor, act->frame);
    }
    AnimateActorBones(actor);
    act->frame += act->speed;
}

// .text:0x000E1DB8 size:0x1F0 mapped:0x80720E4C
void yoshiPark_updateAmbientSounds(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_READY) {
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        if (ambientActive) {
            updateAndRemoveStadiumEmitter(ambientEmitter);
            ambientActive = FALSE;
        }
        return;
    }
    if (!ambientActive) {
        ambientEmitter =
            initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + YOSHI_SOUND_AMBIENT_LOOP, NULL, NULL, 6);
        ambientActive = TRUE;
        ambientTimerA = rand() % 900 + 100;
        ambientTimerB = rand() % 900 + 100;
    }
    if (ambientTimerA <= 0) {
        playStadiumSoundAtRandomAngle(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + YOSHI_SOUND_AMBIENT_A, 7);
        ambientTimerA = rand() % 900 + 100;
    } else {
        ambientTimerA--;
    }
    if (ambientTimerB <= 0) {
        playStadiumSoundAtRandomAngle(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + YOSHI_SOUND_AMBIENT_B, 7);
        ambientTimerB = rand() % 900 + 100;
    } else {
        ambientTimerB--;
    }
}

// .text:0x000E1D00 size:0xB8
// Not called.
void parkPlant_drawShadows(void) {
    StadiumObject *obj;
    int i;

    setShadowModelCallback(drawShadowedObjectModel);
    setFlatDrawStateCallback(parkPlant_setupShadowTev);
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        if (plantPlacements[i].type == PARK_OBJ_END) {
            break;
        }
        obj = &stadiumObjectCollision.objects[i];
        setShadowedObject((s32)obj);
        if (obj->model != NULL) {
            obj->model->actor->drawFlags = obj->nodeDrawFlags | STADIUM_DRAW_SHADOW_VISIBLE | STADIUM_DRAW_CASTS_SHADOW;
            drawModelShadow((StadiumModel*)obj->model);
        }
    }
    setFlatDrawStateCallback(NULL);
}

// .text:0x000E1C60 size:0xA0
void parkPlant_setupShadowTev(void) {
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_A2, GX_CC_RASC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}
