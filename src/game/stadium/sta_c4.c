#define SQRT2_LINKAGE static
#include "game/stadium/sta_c4.h"
#include "game/stadium/stadium_hazards.h"
#define REP_HEADER_DATA_FN getRepHeaderData_sta_c4
#include "header_rep_data.h"
#include "game/stadium/stadium_framework.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "Dolphin/rand.h"
#include "C3/control.h"
#include "C3/actor.h"
#include "stl/math.h"
#include "game/stadium/stadium_star.h"
#include "game/stadium/sta_c0.h"
#include "game/sound/m_sound.h"
#include "musyx/musyx.h"
#include "main/text/text.h"
#include "main/system/sub.h"
#include "main/model/morph_tracks.h"
#include "main/effects/particle_effects.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/graphics/screen_capture.h"
#include "main/graphics/camera_projection.h"
#include "main/system/memory_stack.h"
#include "main/system/scene_task_list.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "main/model/actor_object.h"
#include "Dolphin/OS/OSCache.h"
#include "C3/actor.h"
#include "C3/anim.h"
#include "C3/skinning.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "HugeAnimStruct.h"
#include "game/stadium/sta_c2.h"
#include "main/graphics/graphic.h"
#include "main/system/main.h"

// The kinds of block the garden places; `variant` is the kind a block turns
// into when hit (a mystery block rolls one at load).
typedef enum _GARDEN_BLOCK_TYPE {
    GARDEN_BLOCK_BRICK = 0,
    GARDEN_BLOCK_USED = 1,
    GARDEN_BLOCK_NOTE = 2,
    GARDEN_BLOCK_MYSTERY = 3,
    GARDEN_BLOCK_SHADOW = 4,
    GARDEN_BLOCK_DEBRIS = 5,
    GARDEN_BLOCK_FOUNTAIN = 6,
    GARDEN_BLOCK_FOUNTAIN_FX = 7,
    GARDEN_BLOCK_RANDOM = 8,
} GARDEN_BLOCK_TYPE;

#define GARDEN_BLOCK_COUNT 52
#define GARDEN_DEBRIS_COUNT 9
#define GARDEN_HIT_FX_COUNT 6
#define GARDEN_CROWD_SEAT_COUNT 32
#define GARDEN_CROWD_ALT_SEAT_COUNT 16

// The pool rim: 20 points on the edge, then the centre, which is the last entry.
#define GARDEN_POOL_RIM_COUNT 21
#define GARDEN_POOL_CENTER 20
#define GARDEN_POOL_WEDGE_COUNT 20
// Points on each spoke from the pool centre to a rim point (the rim point is not one of them).
#define GARDEN_POOL_SPOKE_POINTS 20
// Spoke length in steps: point j sits j / GARDEN_POOL_SPOKE_STEPS of the way to the rim.
#define GARDEN_POOL_SPOKE_STEPS 22

// Crowd animation: frames in a loop and game ticks per frame, for the main and the alternate crowd.
#define GARDEN_CROWD_FRAMES_PER_LOOP 6
#define GARDEN_CROWD_TICKS_PER_FRAME 5
#define GARDEN_CROWD_ALT_FRAMES_PER_LOOP 2
#define GARDEN_CROWD_ALT_TICKS_PER_FRAME 8

// The actor table: one model per kind of block, then the debris and the fountain.
#define GARDEN_ACTOR_FIRST_DEBRIS 5
#define GARDEN_ACTOR_FOUNTAIN 14
#define GARDEN_ACTOR_FOUNTAIN_FX 15
#define GARDEN_ACTOR_COUNT 16

// The crowd data after the last saved object, see loadPeachGarden.
#define GARDEN_CROWD_SIZE                                                                      \
    (2 * sizeof(StadiumCrowdAnim) + GARDEN_CROWD_SEAT_COUNT * sizeof(StadiumCrowdSeat) +       \
     GARDEN_CROWD_ALT_SEAT_COUNT * sizeof(StadiumCrowdSeat) + sizeof(StadiumCrowdTextureSwap))

typedef enum _HIT_FX_STATE {
    HIT_FX_IDLE,
    HIT_FX_START,
    HIT_FX_PLAYING,
} HIT_FX_STATE;

typedef struct _GardenSprayParticle {
    /*0x00*/ struct _GardenSprayParticle* next;
    /*0x04*/ Vec pos;
    /*0x10*/ Vec vel;
    /*0x1C*/ u8 _1C[0x38 - 0x1C];
    /*0x38*/ f32 sizeA;
    /*0x3C*/ f32 sizeB;
    /*0x40*/ u8 color[3];
    /*0x43*/ u8 alpha;
    /*0x44*/ u8 _44[4];
    /*0x48*/ s16 age;
    /*0x4A*/ s16 lifetime;
    /*0x4C*/ u8 _4C;
    /*0x4D*/ u8 _4D;
    /*0x4E*/ u8 _4E;
    /*0x4F*/ u8 index;
} GardenSprayParticle; // size: 0x50

typedef struct _GardenSprayEmitter {
    /*0x00*/ u8 _00[0x0C];
    /*0x0C*/ GardenSprayParticle* particles;
    /*0x10*/ u32 texture;
} GardenSprayEmitter;

// One entry of the block placement table.
typedef struct _GardenBlockPlacement {
    /*0x00*/ f32 x;
    /*0x04*/ f32 y;
    /*0x08*/ f32 z;
    /*0x0C*/ f32 rotation;
    /*0x10*/ E(u8, GARDEN_BLOCK_TYPE) type;
    /*0x11*/ u8 shown;
    /*0x12*/ u8 group;
    /*0x13*/ E(u8, GARDEN_BLOCK_TYPE) variant;
} GardenBlockPlacement; // size: 0x14

// Block view of a stadiumObjectCollision.objects[] entry.
typedef struct _GardenBlockObj {
    /*0x00*/ u8 _00[0x74];
    /*0x74*/ ActorObjectEntry* actor;
    /*0x78*/ u8 _78[0x9C - 0x78];
    /*0x9C*/ f32 debrisFrame;
    /*0xA0*/ u8 index;
    /*0xA1*/ E(u8, GARDEN_BLOCK_TYPE) type;
    /*0xA2*/ E(u8, GARDEN_BLOCK_TYPE) variant;
    /*0xA3*/ u8 frame;
} GardenBlockObj;

// The fountain object reuses variant/frame as its water-texture scroll state.
#define fountainScroll variant

// Drawing-script node that pushes a hit block along the ball's path.
typedef struct _GardenKnockNode {
    /*0x00*/ u8 _00[0x10];
    /*0x10*/ s16 state;
    /*0x12*/ u16 priority;
    /*0x14*/ Vec normal;
    /*0x20*/ Vec displacement;
    /*0x2C*/ s32 objIndex;
    /*0x30*/ u8 phase;
} GardenKnockNode;

// Drawing-script node that re-enables a hit block's depth fade after a delay.
typedef struct _GardenTimerNode {
    /*0x00*/ u8 _00[0x10];
    /*0x10*/ s16 timer;
    /*0x12*/ u16 priority;
    /*0x14*/ StadiumObject* obj;
} GardenTimerNode;

typedef struct _GardenHitFxScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
} GardenHitFxScene;

typedef void (*GardenHitFn)(int idx, int collisionType, void* hit);


typedef struct _GardenCameraSlot {
    /*0x00*/ u32 _00;
    /*0x04*/ void (*draw)(void* view);
    /*0x08*/ u8 _08[0x30];
    /*0x38*/ Mtx mtx;
    /*0x68*/ u8 _68[4];
} GardenCameraSlot; // size: 0x6C

static GardenHitFn blockHitFuncs[4] = { peachGarden_onHitBrickBlock, peachGarden_onHitUsedBlock, peachGarden_onHitNoteBlock, peachGarden_onHitMysteryBlock };

// One entry per stadium object, indexed by object number. The loader builds
// 16 blocks, 9 debris pieces (from the first DEBRIS entry), then at the SHADOW
// entry one shadow object per block, placed from that block's entry, and
// plain objects after that, with the fountain first. The rest of the table
// is zero. Both the loader and the collision builder walk all
// GARDEN_BLOCK_COUNT objects, so their last two reads go past the end into
// gardenFileTypes and the first camera slot.
#ifdef __MWERKS__
static GardenBlockPlacement gardenBlockPlacements[50] = {
#else // those reads find type BRICK, not shown, in group 0: the same as two more zero entries
static GardenBlockPlacement gardenBlockPlacements[GARDEN_BLOCK_COUNT] = {
#endif
    { -12.0f, -12.0f, 55.0f, 350.0f, GARDEN_BLOCK_MYSTERY, 1, 1, GARDEN_BLOCK_RANDOM },
    { 12.0f, -12.0f, 55.0f, 10.0f, GARDEN_BLOCK_MYSTERY, 1, 1, GARDEN_BLOCK_RANDOM },
    { -20.0f, -9.0f, 73.0f, 350.0f, GARDEN_BLOCK_MYSTERY, 1, 1, GARDEN_BLOCK_RANDOM },
    { 20.0f, -9.0f, 73.0f, 10.0f, GARDEN_BLOCK_MYSTERY, 1, 1, GARDEN_BLOCK_RANDOM },
    { -25.0f, -9.0f, 45.0f, 320.0f, GARDEN_BLOCK_MYSTERY, 1, 2, GARDEN_BLOCK_RANDOM },
    { -51.0f, -9.0f, 65.0f, 315.0f, GARDEN_BLOCK_NOTE, 1, 2, GARDEN_BLOCK_RANDOM },
    { -39.0f, -10.0f, 52.0f, 315.0f, GARDEN_BLOCK_NOTE, 1, 3, GARDEN_BLOCK_RANDOM },
    { -30.0f, -12.0f, 62.0f, 325.0f, GARDEN_BLOCK_USED, 1, 3, GARDEN_BLOCK_RANDOM },
    { 25.0f, -9.0f, 45.0f, 40.0f, GARDEN_BLOCK_MYSTERY, 1, 4, GARDEN_BLOCK_RANDOM },
    { 51.0f, -9.0f, 65.0f, 45.0f, GARDEN_BLOCK_NOTE, 1, 4, GARDEN_BLOCK_RANDOM },
    { 39.0f, -10.0f, 52.0f, 45.0f, GARDEN_BLOCK_NOTE, 1, 5, GARDEN_BLOCK_RANDOM },
    { 30.0f, -12.0f, 62.0f, 35.0f, GARDEN_BLOCK_USED, 1, 5, GARDEN_BLOCK_RANDOM },
    { -29.0f, -9.0f, 26.0f, 265.0f, DEMO_VALUE(GARDEN_BLOCK_MYSTERY, GARDEN_BLOCK_USED), 1, 6, GARDEN_BLOCK_RANDOM },
    { -39.0f, -10.0f, 36.0f, 265.0f, GARDEN_BLOCK_BRICK, 1, 6, GARDEN_BLOCK_RANDOM },
    { 29.0f, -9.0f, 26.0f, 85.0f, DEMO_VALUE(GARDEN_BLOCK_MYSTERY, GARDEN_BLOCK_USED), 1, 7, GARDEN_BLOCK_RANDOM },
    { 39.0f, -10.0f, 36.0f, 85.0f, GARDEN_BLOCK_BRICK, 1, 7, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_DEBRIS, 1, 9, GARDEN_BLOCK_RANDOM },
    { 0.0f, 0.0f, 0.0f, 0.0f, GARDEN_BLOCK_SHADOW, 1, 9, GARDEN_BLOCK_RANDOM },
};

static u8 gardenFileTypes[] = {
    STADIUM_FILE_TEXTURES,
    STADIUM_FILE_MODEL,      // brick block
    STADIUM_FILE_MODEL_ANIM, // brick debris
    STADIUM_FILE_MODEL,      // used block
    STADIUM_FILE_MODEL,      // note block
    STADIUM_FILE_MODEL,      // mystery block
    STADIUM_FILE_MODEL,      // block shadow
    STADIUM_FILE_MODEL,      // fountain
    STADIUM_FILE_MODEL,      // fountain effect
    STADIUM_FILE_COLLISION,  // brick block
    STADIUM_FILE_COLLISION,  // used block
    STADIUM_FILE_COLLISION,  // note block
    STADIUM_FILE_COLLISION,  // mystery block
    STADIUM_FILE_MORPH,      // fountain effect
    STADIUM_FILE_MORPH_TRACKS,
    STADIUM_FILE_OTHER, // hit effect textures
    STADIUM_FILE_OTHER, // hit effect layout
};

static GardenCameraSlot poolDrawTasks[2] = {
    { 2, peachGarden_drawFountainPool },
    { 2, peachGarden_drawFountainPool },
};

static Vec poolRimPoints[GARDEN_POOL_RIM_COUNT] = {
    { 1.2209f, -0.1f, 67.7082f },
    { -1.2209f, -0.1f, 67.7082f },
    { -3.5431f, -0.1f, 66.9536f },
    { -5.5184f, -0.1f, 65.5184f },
    { -6.9536f, -0.1f, 63.5431f },
    { -7.7082f, -0.1f, 61.2209f },
    { -7.7082f, -0.1f, 58.7791f },
    { -6.9536f, -0.1f, 56.4569f },
    { -5.5184f, -0.1f, 54.4816f },
    { -3.5431f, -0.1f, 53.0464f },
    { -1.2209f, -0.1f, 52.2918f },
    { 1.2209f, -0.1f, 52.2918f },
    { 3.5431f, -0.1f, 53.0464f },
    { 5.5184f, -0.1f, 54.4816f },
    { 6.9536f, -0.1f, 56.4569f },
    { 7.7082f, -0.1f, 58.7791f },
    { 7.7082f, -0.1f, 61.2209f },
    { 6.9536f, -0.1f, 63.5431f },
    { 5.5184f, -0.1f, 65.5184f },
    { 3.5431f, -0.1f, 66.9536f },
    { 0.0f, -0.1f, 60.0f },
};

static u8 poolWedges[GARDEN_POOL_WEDGE_COUNT][3] = {
    { GARDEN_POOL_CENTER, 0x13, 0 },
    { GARDEN_POOL_CENTER, 1, 2 },
    { GARDEN_POOL_CENTER, 0x10, 0x11 },
    { GARDEN_POOL_CENTER, 0xC, 0xD },
    { GARDEN_POOL_CENTER, 5, 6 },
    { GARDEN_POOL_CENTER, 0x12, 0x13 },
    { GARDEN_POOL_CENTER, 3, 4 },
    { GARDEN_POOL_CENTER, 0xE, 0xF },
    { GARDEN_POOL_CENTER, 0xA, 0xB },
    { GARDEN_POOL_CENTER, 7, 8 },
    { GARDEN_POOL_CENTER, 0x11, 0x12 },
    { GARDEN_POOL_CENTER, 8, 9 },
    { GARDEN_POOL_CENTER, 2, 3 },
    { GARDEN_POOL_CENTER, 0xB, 0xC },
    { GARDEN_POOL_CENTER, 0, 1 },
    { GARDEN_POOL_CENTER, 9, 0xA },
    { GARDEN_POOL_CENTER, 0xF, 0x10 },
    { GARDEN_POOL_CENTER, 6, 7 },
    { GARDEN_POOL_CENTER, 4, 5 },
    { GARDEN_POOL_CENTER, 0xD, 0xE },
};

static const Vec sprayOrigin = {0.0f, 0.5f, 60.0f};

static s32 lbl_3_bss_B668[4];
static u8 emitterPaused;
static u32 sprayTexture;
static GXTexObj noiseTexObj;
static u8* noiseTex;
static u8 debrisSlots[GARDEN_DEBRIS_COUNT];
static u16 firstDebrisObj;
static GardenHitFxScene* hitFxScene;
static E(u8, HIT_FX_STATE) hitFxState[GARDEN_HIT_FX_COUNT];
static Vec hitFxPos[GARDEN_HIT_FX_COUNT];
static u8 hitFxStopRequested;
static MorphEffect fountainEffect;
static int fountainEmitterID;
static u8 lbl_3_bss_B570;

static inline void gardenActSetFrame(ActorObjectEntry* act, f32 frame) {
    act->frame = frame;
    act->framePending = 1;
}

static inline void gardenActSetSpeed(ActorObjectEntry* act, f32 speed) {
    act->speed = speed;
    act->speedPending = 1;
}

static inline BOOL gardenGfxFinished(UIRecord* obj) {
    return obj->animResult == UI_RECORD_ANIM_DONE ? TRUE : FALSE;
}

// .text:0x000FBCD0 size:0x88 mapped:0x8073AD64
void peachGarden_preUpdate(void) {
    updateGameStatusFlag();
    if (g_GameLogic.framesInLiveBallScene >= 0) {
        PSMTXCopy(getCameraByMode(0)->view, poolDrawTasks[drawBufferIndex].mtx);
        addDrawCallback(1, (void*)&poolDrawTasks[drawBufferIndex]);
    }
}

// .text:0x000FBBA0 size:0x130 mapped:0x8073AC34
void peachGarden_loadTexture(TextureBody* info) {
    GXTlutObj tlut;
    GXTexObj tex;

    if (info->tlut != NULL) {
        GXInitTexObjCI(&tex, info->pixels, info->width, info->height, info->gxFormat, info->wrapS, info->wrapT,
                       info->minLOD != info->maxLOD, 0);
        GXInitTlutObj(&tlut, info->tlut, info->tlutFormat, info->tlutEntries);
        GXLoadTlut(&tlut, 0);
    } else {
        GXInitTexObj(&tex, info->pixels, info->width, info->height, info->gxFormat, info->wrapS, info->wrapT,
                     info->minLOD != info->maxLOD);
    }
    GXInitTexObjLOD(&tex, info->minFilter, info->magFilter, info->minLOD, info->maxLOD, info->lodBias, GX_DISABLE,
                    GX_DISABLE, GX_ANISO_1);
    GXLoadTexObj(&tex, GX_TEXMAP0);
}

// .text:0x000FB3D8 size:0x7C8 mapped:0x8073A46C
void peachGarden_drawFountainPool(void* view) {
    f32 ringUV[GARDEN_POOL_RIM_COUNT * 2];
    Vec toRim;
    Vec step;
    TextureBody* texture;
    f32* pointUV;
    Vec* points;
    s32 count;
    MtxPtr mtx;
    camera_803c639c_s* camera;
    f32 minY;
    f32 minX;
    f32 maxY;
    f32 maxX;
    f32 y;
    f32 x;
    s32 edgeA;
    s32 i;
    s32 j;
    s32 edgeB;

    captureFullFrame();
    pointUV = _OSAllocFromHeap(4, 420 * (2 * sizeof(f32) + sizeof(Vec)));
    points = (Vec*)(pointUV + 420 * 2);
    count = 0;
    for (i = 0; i < GARDEN_POOL_RIM_COUNT; i++) {
        if (i == GARDEN_POOL_CENTER) {
            continue;
        }
        PSVECSubtract(&poolRimPoints[i], &poolRimPoints[GARDEN_POOL_CENTER], &toRim);
        for (j = 1; j <= GARDEN_POOL_SPOKE_POINTS; j++) {
            PSVECScale(&toRim, j / (f32)GARDEN_POOL_SPOKE_STEPS, &step);
            PSVECAdd(&poolRimPoints[GARDEN_POOL_CENTER], &step, &points[count]);
            count++;
        }
    }

    camera = getCameraByMode(0);
    mtx = ((GardenCameraSlot*)view)->mtx;
    projectPointsToScreen(camera, mtx, poolRimPoints, ringUV, GARDEN_POOL_RIM_COUNT, 1);
    projectPointsToScreen(getCameraByMode(0), mtx, points, pointUV, 400, 1);

    minY = minX = 16777215.0f;
    maxY = maxX = -minX;
    for (i = 0; i < 800; i += 2) {
        x = pointUV[i];
        if (minX > x) {
            minX = x;
        }
        if (maxX < x) {
            maxX = x;
        }
        y = pointUV[i + 1];
        if (minY > y) {
            minY = y;
        }
        if (maxY < y) {
            maxY = y;
        }
    }
    maxX -= minX;
    maxY -= minY;
    maxX = 0.005f * maxX;
    maxY = 0.005f * maxY;
    for (i = 0; i < 800; i += 2) {
        pointUV[i] += maxX * (rand() % 256) / 256.0f - 0.0025f;
        pointUV[i + 1] += maxY * (rand() % 256) / 256.0f - 0.0025f;
    }

    texture = getUITextureObj();
    peachGarden_loadTexture(texture);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetCullMode(GX_CULL_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    for (i = 0; i < GARDEN_POOL_WEDGE_COUNT; i++) {
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 43);
        GXPosition3f32(poolRimPoints[poolWedges[i][0]].x, 0.01f + poolRimPoints[poolWedges[i][0]].y,
                       poolRimPoints[poolWedges[i][0]].z);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2f32(ringUV[poolWedges[i][0] * 2], ringUV[poolWedges[i][0] * 2 + 1]);
        edgeA = poolWedges[i][1];
        edgeB = poolWedges[i][2];
        for (j = 0; j < 20; j++) {
            GXPosition3f32(points[edgeA * 20 + j].x, 0.01f + points[edgeA * 20 + j].y, points[edgeA * 20 + j].z);
            GXColor1u32(0xFFFFFFFF);
            GXTexCoord2f32(pointUV[(edgeA * 20 + j) * 2], pointUV[(edgeA * 20 + j) * 2 + 1]);
            GXPosition3f32(points[edgeB * 20 + j].x, 0.01f + points[edgeB * 20 + j].y, points[edgeB * 20 + j].z);
            GXColor1u32(0xFFFFFFFF);
            GXTexCoord2f32(pointUV[(edgeB * 20 + j) * 2], pointUV[(edgeB * 20 + j) * 2 + 1]);
        }
        GXPosition3f32(poolRimPoints[edgeA].x, 0.01f + poolRimPoints[edgeA].y, poolRimPoints[edgeA].z);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2f32(ringUV[edgeA * 2], ringUV[edgeA * 2 + 1]);
        GXPosition3f32(poolRimPoints[edgeB].x, 0.01f + poolRimPoints[edgeB].y, poolRimPoints[edgeB].z);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2f32(ringUV[edgeB * 2], ringUV[edgeB * 2 + 1]);
    }
    freeMemoryBlock(pointUV);
}

// .text:0x000FA58C size:0xE4C mapped:0x80739620
void loadPeachGarden(void** files) {
    StadiumCrowdTextureSwap* swap;
    GardenBlockPlacement* placement;
    s32 j;
    StadiumObject* obj;
    GardenBlockObj* block;
    StadiumObject* fountain;
    u32* ids;
    s32 size;
    s32 i;
    s32 blockIdx;
    s32 debrisCount;
    s32 fountainIdx;
    BOOL shadowsDone;

    fountainIdx = 0;
    stadiumObjectCollision.preUpdateFunc =
        g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES ? NULL : peachGarden_preUpdate;
    stadiumObjectCollision.updateFunc = peachGarden_updateFountainSound;
    emitterPaused = TRUE;
    ids = stadiumObjectCollision.fileEntryIndices = _OSAllocFromHeap(4, 17 * sizeof(u32));
    processStadiumFileObjects(gardenFileTypes, sizeof(gardenFileTypes), (u8*)files, ids);
    sprayTexture = (u32)files[0];
    registerUIContainer(files[ids[16]], files[ids[15]], 5);
    hitFxScene = (GardenHitFxScene*)insertSceneTask(peachGarden_updateHitFx, 2);
    addGraphicsElementToScene((DrawingSceneStruct*)hitFxScene, peachGardenRecords);

    hugeAnimStruct.actorTables[3] = ActorObjectInitTable(GARDEN_ACTOR_COUNT);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_BLOCK_BRICK, GARDEN_BLOCK_BRICK, files[ids[1]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_BLOCK_USED, GARDEN_BLOCK_USED, files[ids[3]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_BLOCK_NOTE, GARDEN_BLOCK_NOTE, files[ids[4]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_BLOCK_MYSTERY, GARDEN_BLOCK_MYSTERY, files[ids[5]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_BLOCK_SHADOW, GARDEN_BLOCK_SHADOW, files[ids[6]], 0, 0);
    for (i = 0; i < GARDEN_DEBRIS_COUNT; i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], i + GARDEN_ACTOR_FIRST_DEBRIS, i + GARDEN_ACTOR_FIRST_DEBRIS, files[ids[2]], (int)files[ids[2] + 2], 0);
        actorSetAnimBank(&hugeAnimStruct.actorTables[3]->entries[i + GARDEN_ACTOR_FIRST_DEBRIS], (u32)files[ids[2] + 2]);
        hugeAnimStruct.actorTables[3]->entries[i + GARDEN_ACTOR_FIRST_DEBRIS].animPending = FALSE;
    }
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_ACTOR_FOUNTAIN, GARDEN_ACTOR_FOUNTAIN, files[ids[7]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], GARDEN_ACTOR_FOUNTAIN_FX, GARDEN_ACTOR_FOUNTAIN_FX, files[ids[8]], 0, 0);
    stadiumObjectCollision.propCount = GARDEN_ACTOR_COUNT;
    for (i = 0; i < GARDEN_ACTOR_COUNT; i++) {
        storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }
    if (files[ids[13]] != NULL) {
        relocateMorphFile(files[ids[13]]);
        bindMorphTracksToActor(files[ids[13]], &hugeAnimStruct.actorTables[3]->entries[GARDEN_ACTOR_FOUNTAIN_FX]);
        fountainEffect.header = files[ids[14]];
        bindMorphFile(files[ids[13]], &fountainEffect);
        selectMorphTrack(&fountainEffect, 0, 0);
    }

    size = GARDEN_BLOCK_COUNT * sizeof(StadiumObject) + (g_d_GameSettings.miniGameStadiumIndicator == 0 ? GARDEN_CROWD_SIZE : 0);
    stadiumObjectCollision.objectCount = GARDEN_BLOCK_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(0x20, size);
    memset(stadiumObjectCollision.objects, 0, size);
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, size);
    memset(stadiumObjectCollision.savedObjects, 0, size);
    if (g_d_GameSettings.miniGameStadiumIndicator == 0) {
        stadiumObjectCollision.crowd = (StadiumCrowdAnim*)(stadiumObjectCollision.savedObjects + GARDEN_BLOCK_COUNT);
        stadiumObjectCollision.crowdAlt = stadiumObjectCollision.crowd + 1;
        stadiumObjectCollision.crowd->fans = (StadiumCrowdSeat*)(stadiumObjectCollision.crowdAlt + 1);
        stadiumObjectCollision.crowdAlt->fans = stadiumObjectCollision.crowd->fans + GARDEN_CROWD_SEAT_COUNT;
        stadiumObjectCollision.crowdTextureSwap = (StadiumCrowdTextureSwap*)(stadiumObjectCollision.crowdAlt->fans + GARDEN_CROWD_ALT_SEAT_COUNT);
    } else {
        stadiumObjectCollision.crowd = NULL;
        stadiumObjectCollision.crowdAlt = NULL;
        stadiumObjectCollision.crowdTextureSwap = NULL;
    }

    obj = stadiumObjectCollision.objects;
    block = (GardenBlockObj*)obj;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        debrisCount = 0;
        shadowsDone = FALSE;
        firstDebrisObj = 0xFFFF;
        for (j = 0; j < GARDEN_BLOCK_COUNT; j++) {
            block->index = j;
            placement = &gardenBlockPlacements[j];
            if (placement->type == GARDEN_BLOCK_DEBRIS) {
                block->type = placement->type;
                if (firstDebrisObj == 0xFFFF) {
                    firstDebrisObj = j;
                }
                debrisSlots[debrisCount] = 0xFF;
                debrisCount++;
                // BUG: j is the object number (16 to 24), so this points past the end of the actor table.
                // Harmless: peachGarden_onHitBrickBlock sets the model before the piece is shown.
                obj->model = &hugeAnimStruct.actorTables[3]->entries[j + GARDEN_ACTOR_FIRST_DEBRIS];
                obj->triangles = NULL;
                obj->update = NULL;
                obj->onHit = NULL;
                obj->isVisible = 0;
                obj->hasCollision = 0;
                obj->fadeByDepth = 0;
                ((Control*)obj)->type = 0;
            } else if (shadowsDone) {
                block->type = GARDEN_BLOCK_BRICK;
                block->variant = GARDEN_BLOCK_BRICK;
                obj->model = &hugeAnimStruct.actorTables[3]->entries[GARDEN_BLOCK_BRICK];
                obj->triangles = files[ids[9]];
                obj->update = NULL;
                obj->onHit = NULL;
                obj->isVisible = 0;
                obj->hasCollision = 0;
                obj->fadeByDepth = 1;
                ((Control*)obj)->type = 0;
                CTRLSetTranslation((Control*)obj, 0.0f, 0.0f, 0.0f);
                CTRLSetRotation((Control*)obj, 0.0f, 0.0f, 0.0f);
            } else if (shadowsDone = (placement->type == GARDEN_BLOCK_SHADOW)) {
                for (blockIdx = 0; blockIdx < firstDebrisObj; blockIdx++) {
                    block->type = GARDEN_BLOCK_BRICK;
                    block->variant = GARDEN_BLOCK_BRICK;
                    obj->model = &hugeAnimStruct.actorTables[3]->entries[GARDEN_BLOCK_SHADOW];
                    obj->triangles = NULL;
                    obj->update = NULL;
                    obj->onHit = NULL;
                    obj->isVisible = gardenBlockPlacements[blockIdx].shown;
                    obj->hasCollision = 0;
                    ((Control*)obj)->type = 0;
                    CTRLSetTranslation((Control*)obj, gardenBlockPlacements[blockIdx].x, -0.02f, gardenBlockPlacements[blockIdx].z);
                    CTRLSetRotation((Control*)obj, 0.0f, gardenBlockPlacements[blockIdx].rotation, 0.0f);
                    obj->alpha = 0xFF;
                    obj->fadeByDepth = 0;
                    obj->preDraw = NULL;
                    obj->effect = NULL;
                    obj->facesCamera = 0;
                    obj->cameraBone = -1;
                    obj->drawPass = 1;
                    j++;
                    block = (GardenBlockObj*)++obj;
                }
                fountainIdx = j;
                j--;
                obj--;
            } else {
                block->type = placement->type;
                block->variant = placement->variant;
                if (block->type == GARDEN_BLOCK_MYSTERY) {
                    if (block->variant == GARDEN_BLOCK_RANDOM) {
                        block->variant = rand() % 3;
                    }
                } else if (block->type == GARDEN_BLOCK_BRICK &&
                           block->variant == GARDEN_BLOCK_RANDOM) {
                    block->variant = rand() % 3;
                } else {
                    block->variant = block->type;
                }
                obj->model = &hugeAnimStruct.actorTables[3]->entries[block->type];
                obj->triangles = files[ids[block->variant + 9]];
                obj->update = NULL;
                obj->onHit = blockHitFuncs[block->type];
                obj->isVisible = placement->shown;
                obj->hasCollision = obj->isVisible && obj->triangles != NULL;
                ((Control*)obj)->type = 0;
                CTRLSetTranslation((Control*)obj, placement->x, placement->y, placement->z);
                CTRLSetRotation((Control*)obj, 0.0f, placement->rotation, 0.0f);
                obj->fadeByDepth = 1;
            }
            obj->alpha = 0xFF;
            obj->preDraw = NULL;
            obj->effect = NULL;
            obj->facesCamera = 0;
            obj->cameraBone = -1;
            obj->drawPass = 1;
            block = (GardenBlockObj*)++obj;
        }
    }

    fountain = &stadiumObjectCollision.objects[fountainIdx];
    ((GardenBlockObj*)fountain)->index = 0x33;
    ((GardenBlockObj*)fountain)->type = GARDEN_BLOCK_FOUNTAIN;
    ((GardenBlockObj*)fountain)->variant = 10;
    peachGarden_spawnFountainSpray();
    fountain->model = &hugeAnimStruct.actorTables[3]->entries[GARDEN_ACTOR_FOUNTAIN];
    fountain->triangles = NULL;
    fountain->update = (void (*)(StadiumObject*))peachGarden_updateFountain;
    fountain->onHit = NULL;
    fountain->isVisible = 1;
    fountain->hasCollision = fountain->isVisible && fountain->triangles != NULL;
    ((Control*)fountain)->type = 0;
    CTRLSetTranslation((Control*)fountain, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation((Control*)fountain, 0.0f, 0.0f, 0.0f);
    fountain->fadeByDepth = 1;
    fountain->alpha = 0xFF;
    fountain->preDraw = peachGarden_setupFountainWarp;
    fountain->effect = NULL;
    fountain->facesCamera = 0;
    fountain->cameraBone = -1;
    fountain->drawPass = 1;
    peachGarden_initNoiseTexture();

    fountain++;
    ((GardenBlockObj*)fountain)->index = 0x33;
    ((GardenBlockObj*)fountain)->type = GARDEN_BLOCK_FOUNTAIN_FX;
    fountain->model = &hugeAnimStruct.actorTables[3]->entries[GARDEN_ACTOR_FOUNTAIN_FX];
    fountain->triangles = NULL;
    fountain->update = NULL;
    fountain->onHit = NULL;
    fountain->isVisible = 1;
    fountain->hasCollision = fountain->isVisible && fountain->triangles != NULL;
    ((Control*)fountain)->type = 0;
    CTRLSetTranslation((Control*)fountain, 0.0f, -0.01f, 0.0f);
    CTRLSetRotation((Control*)fountain, 0.0f, 0.0f, 0.0f);
    fountain->fadeByDepth = 1;
    fountain->alpha = 0xFF;
    fountain->preDraw = NULL;
    fountain->effect = &fountainEffect;
    fountain->facesCamera = 0;
    fountain->cameraBone = -1;
    fountain->drawPass = 1;

    if (g_d_GameSettings.miniGameStadiumIndicator == 0) {
        stadiumObjectCollision.crowd->frameSequence = crowdFrameSequence;
        stadiumObjectCollision.crowd->frameTiles = crowdFrameTiles;
        stadiumObjectCollision.crowd->srcTexture = (TextureBody*)g_StadiumDetails.textures + 3;
        stadiumObjectCollision.crowd->dstTexture = (TextureBody*)g_StadiumDetails.textures + 2;
        stadiumObjectCollision.crowd->fanCount = GARDEN_CROWD_SEAT_COUNT;
        stadiumObjectCollision.crowd->framesPerLoop = GARDEN_CROWD_FRAMES_PER_LOOP;
        stadiumObjectCollision.crowd->ticksPerFrame = GARDEN_CROWD_TICKS_PER_FRAME;
        for (i = 0; i < GARDEN_CROWD_SEAT_COUNT; i++) {
            stadiumObjectCollision.crowd->fans[i].type = gardenCrowdSeats[i].type;
            if (gardenCrowdSeats[i].frame < GARDEN_CROWD_FRAMES_PER_LOOP) {
                stadiumObjectCollision.crowd->fans[i].frame = gardenCrowdSeats[i].frame;
            } else {
                stadiumObjectCollision.crowd->fans[i].frame = rand() % GARDEN_CROWD_FRAMES_PER_LOOP;
            }
            if (gardenCrowdSeats[i].phase < 5) {
                stadiumObjectCollision.crowd->fans[i].phase = gardenCrowdSeats[i].phase;
            } else {
                stadiumObjectCollision.crowd->fans[i].phase = rand() % stadiumObjectCollision.crowd->ticksPerFrame;
            }
        }
        stadiumObjectCollision.crowdAlt->frameSequence = crowdAltFrameSequence;
        stadiumObjectCollision.crowdAlt->frameTiles = crowdAltFrameTiles;
        stadiumObjectCollision.crowdAlt->srcTexture = (TextureBody*)g_StadiumDetails.textures + 5;
        stadiumObjectCollision.crowdAlt->dstTexture = (TextureBody*)g_StadiumDetails.textures + 4;
        stadiumObjectCollision.crowdAlt->fanCount = GARDEN_CROWD_ALT_SEAT_COUNT;
        stadiumObjectCollision.crowdAlt->framesPerLoop = GARDEN_CROWD_ALT_FRAMES_PER_LOOP;
        stadiumObjectCollision.crowdAlt->ticksPerFrame = GARDEN_CROWD_ALT_TICKS_PER_FRAME;
        for (i = 0; i < GARDEN_CROWD_ALT_SEAT_COUNT; i++) {
            stadiumObjectCollision.crowdAlt->fans[i].type = gardenCrowdAltSeats[i].type;
            // BUG: both checks are reversed (compare the main crowd above), so the table's values, which
            // are all in range, are replaced by random ones.
            if (gardenCrowdAltSeats[i].frame >= GARDEN_CROWD_ALT_FRAMES_PER_LOOP) {
                stadiumObjectCollision.crowdAlt->fans[i].frame = gardenCrowdAltSeats[i].frame;
            } else {
                // The original takes this random frame from the main crowd's count, not the alt count.
                stadiumObjectCollision.crowdAlt->fans[i].frame = rand() % GARDEN_CROWD_FRAMES_PER_LOOP;
            }
            if (gardenCrowdAltSeats[i].phase >= GARDEN_CROWD_ALT_TICKS_PER_FRAME) {
                stadiumObjectCollision.crowdAlt->fans[i].phase = gardenCrowdAltSeats[i].phase;
            } else {
                stadiumObjectCollision.crowdAlt->fans[i].phase = rand() % stadiumObjectCollision.crowdAlt->ticksPerFrame;
            }
        }
        setCrowdTextureSwapFunc((int)marioStadium_updateCrowdForCamera);
        swap = stadiumObjectCollision.crowdTextureSwap;
        swap->textureRecords = g_StadiumDetails.textures;
        swap->rowCount = 2;
        swap->cosAngle = cos(1.3962634801864624);
        swap->pattern[0] = 8;
        swap->pattern[1] = 2;
        swap->pattern[2] = 7;
        swap->pattern[3] = 4;
        swap->pattern[4] = 7;
        swap->pattern[5] = 4;
        swap->pattern[6] = 9;
        swap->pattern[7] = 2;
        swap->pattern[8] = 7;
        swap->pattern[9] = 10;
        swap->pattern[10] = 7;
        swap->pattern[11] = 4;
        swap->pattern[12] = 8;
        swap->pattern[13] = 2;
        swap->pattern[14] = 7;
        swap->pattern[15] = 4;
        swap->pattern[16] = 7;
        swap->pattern[17] = 4;
        swap->pattern[18] = 9;
        swap->pattern[19] = 2;
        swap->pattern[20] = 7;
        swap->pattern[21] = 10;
        swap->pattern[22] = 7;
        swap->pattern[23] = 4;
    }

    stadiumObjectCollision.hazardBoxes = NULL;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        peachGarden_buildBoundingBoxes();
    }
    setStadiumCleanupFunc(peachGarden_requestCleanup);
}

// .text:0x000FA3C0 size:0x1CC mapped:0x80739454
void peachGarden_buildBoundingBoxes(void) {
    Mtx m;
    GardenBlockPlacement* placements;
    StadiumObject* obj;
    s32 i;
    s32 j;
    s32 count;
    s32 slot;

    i = stadiumObjectCollision.objectCount * sizeof(u16) +
        stadiumObjectCollision.objectCount * sizeof(s32) +
        stadiumObjectCollision.objectCount * sizeof(f32) +
        stadiumObjectCollision.objectCount * sizeof(Vec) * 2;
    if (stadiumObjectCollision.hazardBoxes == NULL) {
        stadiumObjectCollision.hazardBoxes = (VecSrcDst*)_OSAllocFromHeap(4, i);
        stadiumObjectCollision.boxObjectCounts = (s32*)(stadiumObjectCollision.hazardBoxes + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectIndices = (s32*)(stadiumObjectCollision.boxObjectCounts + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectStarts = (u16*)(stadiumObjectCollision.boxObjectIndices + stadiumObjectCollision.objectCount);
    }
    memset(stadiumObjectCollision.hazardBoxes, 0, i);
    count = 0;
    for (i = 0; i < 10; i++) {
        // BUG: reads element -1 of both arrays for the first box. Harmless: those are the ends of
        // the zeroed boxObjectIndices and hazardBoxes.
        slot = stadiumObjectCollision.boxObjectStarts[count] =
            stadiumObjectCollision.boxObjectStarts[count - 1] + stadiumObjectCollision.boxObjectCounts[count - 1];
        initBoundingBoxLimits();
        placements = gardenBlockPlacements;
        for (j = 0; j < stadiumObjectCollision.objectCount; j++) {
            if (i == placements[j].group && stadiumObjectCollision.objects[j].hasCollision) {
                stadiumObjectCollision.boxObjectIndices[slot] = j;
                slot++;
                stadiumObjectCollision.boxObjectCounts[count]++;
                obj = &stadiumObjectCollision.objects[j];
                CTRLBuildMatrix((Control*)obj, m);
                transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
            }
        }
        if ((u32)stadiumObjectCollision.boxObjectCounts[count] != 0) {
            // The .src and .dst members give different code here.
            storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[count * 2],
                                        &((Vec*)stadiumObjectCollision.hazardBoxes)[count * 2 + 1]);
            count++;
        }
    }
    stadiumObjectCollision.boundingBoxCount = count;
}

// .text:0x000F9E78 size:0x548 mapped:0x80738F0C
void peachGarden_onHitBrickBlock(int idx, int collisionType, void* hit) {
    StadiumObject* obj = &stadiumObjectCollision.objects[idx];
    int i;
    StadiumObject* debris;
    ActorObjectEntry* act;
    GardenTimerNode* node;
    Vec pos;
    int collides;

    peachGarden_playBlockHitEffects((GardenBlockObj*)obj);
    if (((GardenBlockObj*)obj)->variant == GARDEN_BLOCK_BRICK) {
        for (i = 0; i < GARDEN_DEBRIS_COUNT; i++) {
            if (debrisSlots[i] == 0xFF) {
                debris = &stadiumObjectCollision.objects[firstDebrisObj + i];
                debris->model = &hugeAnimStruct.actorTables[3]->entries[i + GARDEN_ACTOR_FIRST_DEBRIS];
                debris->triangles = NULL;
                debris->update = (void (*)(StadiumObject*))peachGarden_updateDebris;
                debris->onHit = NULL;
                debris->hasCollision = 0;
                debris->isVisible = 1;
                debris->model->loopAnim = 2;
                gardenActSetFrame(debris->model, 0.0f);
                gardenActSetSpeed(debris->model, 1.0f);
                debris->model->mirrorBones = 0;
#if VERSION >= VERSION_JP // see peachGarden_updateDebris
                act = debris->model;
                ACTSetAnimation(act->actor, act->anim, NULL, act->seqNum, 0.0f, act->blendTime);
                setActorAnimFrame(act->actor, act->frame);
                ACTSetSpeed(act->actor, act->speed);
                ACTSetLoop(act->actor, act->loopAnim & 1);
#endif
                ((GardenBlockObj*)debris)->debrisFrame = 0.0f;
                ((Control*)debris)->type = 0;
                CTRLSetTranslation((Control*)debris, gardenBlockPlacements[idx].x, gardenBlockPlacements[idx].y, gardenBlockPlacements[idx].z);
                CTRLSetRotation((Control*)debris, 0.0f, gardenBlockPlacements[idx].rotation, 0.0f);
#if VERSION >= VERSION_JP // the demos store another number
                debrisSlots[i] = ((GardenBlockObj*)debris)->index;
#else // BUG: the demos store the block's index, so peachGarden_updateDebris doesn't find the slot to free it
                debrisSlots[i] = idx;
#endif
                break;
            }
        }
        obj = &stadiumObjectCollision.objects[idx];
        obj->model = NULL;
        obj->triangles = NULL;
        obj->update = NULL;
        obj->onHit = NULL;
        obj->isVisible = 0;
        obj->hasCollision = 0;
        if (inningSetting.starSkillsSetting) {
            CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
            stadiumStar_award(pos.x, pos.y, pos.z);
        }
        stadiumObjectCollision.objects[firstDebrisObj + GARDEN_DEBRIS_COUNT + idx].isVisible = 0;
    } else {
        if (((GardenBlockObj*)obj)->variant == GARDEN_BLOCK_NOTE) {
            peachGarden_startBlockKnock(idx, hit);
        }
        obj->model = &hugeAnimStruct.actorTables[3]->entries[((GardenBlockObj*)obj)->variant];
        obj->onHit = blockHitFuncs[((GardenBlockObj*)obj)->variant];
        collides = 0;
        if (obj->isVisible && obj->triangles != NULL) {
            collides = 1;
        }
        obj->hasCollision = collides;
        obj->fadeByDepth = 0;
        node = (GardenTimerNode*)insertSceneTask(peachGarden_restoreDepthFade, 0);
        node->timer = 90;
        node->obj = obj;
    }
}

// .text:0x000F9D94 size:0xE4 mapped:0x80738E28
void peachGarden_updateDebris(GardenBlockObj* debris) {
    StadiumObject* obj = (StadiumObject*)debris;
    ActorObjectEntry* act = debris->actor;
    int i;
#if VERSION < VERSION_JP // the demos copy the pending animation values here
    u8 loopAnim;
#endif

    if (debris->debrisFrame >= ((ANIMBank*)act->anim)->animSequences->trackArray[act->seqNum].animTime) {
        obj->isVisible = 0;
        obj->model = NULL;
        obj->triangles = NULL;
        obj->update = NULL;
        obj->onHit = NULL;
        obj->hasCollision = 0;
        for (i = 0; i < DEMO_VALUE(52, GARDEN_DEBRIS_COUNT); i++) { // BUG: the demos search past the end of the array
            if (debrisSlots[i] == debris->index) {
                debrisSlots[i] = 0xFF;
                return;
            }
        }
    } else {
#if VERSION >= VERSION_JP // the demos apply the actor's new frame, speed and loop here, not when the block breaks
        AnimateActorBones(act->actor);
#else
        if (act->framePending) {
            setActorAnimFrame(act->actor, act->frame);
        }
        if (act->speedPending) {
            ACTSetSpeed(act->actor, act->speed);
        }
        loopAnim = act->loopAnim;
        if (loopAnim & 2) {
            ACTSetLoop(act->actor, (u8)(loopAnim & 1));
        }
        AnimateActorBones(act->actor);
        act->animPending = FALSE;
        act->framePending = FALSE;
        act->speedPending = FALSE;
        act->loopAnim &= 1;
#endif
        debris->debrisFrame += 1.0f;
    }
}

// .text:0x000F9B9C size:0x1F8 mapped:0x80738C30
void peachGarden_onHitMysteryBlock(int idx, int collisionType, void* hit) {
    StadiumObject* obj = &stadiumObjectCollision.objects[idx];
    GardenTimerNode* node;
    int collides;

    ((GardenBlockObj*)obj)->type = ((GardenBlockObj*)obj)->variant;
    if (((GardenBlockObj*)obj)->type == GARDEN_BLOCK_BRICK) {
        peachGarden_onHitBrickBlock(idx, collisionType, hit);
    } else {
        if (((GardenBlockObj*)obj)->type == GARDEN_BLOCK_NOTE) {
            peachGarden_startBlockKnock(idx, hit);
        }
        obj->model = &hugeAnimStruct.actorTables[3]->entries[((GardenBlockObj*)obj)->variant];
        obj->onHit = blockHitFuncs[((GardenBlockObj*)obj)->variant];
        collides = 0;
        if (obj->isVisible && obj->triangles != NULL) {
            collides = 1;
        }
        obj->hasCollision = collides;
        obj->onHit(idx, collisionType, hit);
        obj->fadeByDepth = 0;
        node = (GardenTimerNode*)insertSceneTask(peachGarden_restoreDepthFade, 0);
        node->timer = 90;
        node->obj = obj;
    }
}

// .text:0x000F99F0 size:0x1AC mapped:0x80738A84
void peachGarden_onHitUsedBlock(int idx, int collisionType, void* hit) {
    peachGarden_playBlockHitEffects((GardenBlockObj*)&stadiumObjectCollision.objects[idx]);
}

// .text:0x000F976C size:0x284 mapped:0x80738800
void peachGarden_onHitNoteBlock(int idx, int collisionType, void* hit) {
    peachGarden_playBlockHitEffects((GardenBlockObj*)&stadiumObjectCollision.objects[idx]);
    peachGarden_startBlockKnock(idx, hit);
}

// .text:0x000F963C size:0x130 mapped:0x807386D0
void peachGarden_startBlockKnock(int idx, void* hit) {
    GardenKnockNode* node;

    stadiumObjectCollision.hazardHitActive = TRUE;
    node = (GardenKnockNode*)insertSceneTask(peachGarden_updateBlockKnock, (u16)(currentDrawingItem->priority + 1));
    memcpy(&stadiumObjectCollision.hitBallPos, &g_Ball, sizeof(Vec));
    memcpy(&stadiumObjectCollision.hitBallVel, &g_Ball.physicsSubstruct.velocity, sizeof(Vec));
    stadiumObjectCollision.hitBallPos.y = -stadiumObjectCollision.hitBallPos.y;
    stadiumObjectCollision.hitBallVel.y = -stadiumObjectCollision.hitBallVel.y;
    if (hit != NULL) {
        PSVECScale(&((CollisionStruct*)hit)->normal, -1.0f, &node->normal);
    }
    memset(&node->displacement, 0, sizeof(Vec));
    node->objIndex = idx;
    node->phase = 0;
    stadiumObjectCollision.objects[node->objIndex].hasCollision = 0;
}

// .text:0x000F934C size:0x2F0 mapped:0x807383E0
void peachGarden_updateBlockKnock(void) {
    GardenKnockNode* node = (GardenKnockNode*)currentDrawingItem;
    Vec* vel = &stadiumObjectCollision.hitBallVel;
    Vec* pos = &stadiumObjectCollision.hitBallPos;
    Vec tmp;
    Vec disp;
    f32 mag;
    f32 speed;
    s32 shadowIdx;

    memcpy(&tmp, vel, sizeof(Vec));
    PSVECScale(&node->normal, PSVECDotProduct(&node->normal, &tmp), &tmp);
    PSVECAdd(&node->displacement, &tmp, &disp);
    mag = PSVECMag(&disp);
    PSVECAdd(pos, vel, &tmp);
    if (node->phase != 0) {
        speed = PSVECMag(vel) + 0.1f * mag;
    } else {
        speed = PSVECMag(vel) - 0.1f * mag;
    }
    memcpy(&node->displacement, &disp, sizeof(Vec));
    memcpy(pos, &tmp, sizeof(Vec));
    if (node->phase != 0 &&
        (fabs(PSVECMag(&disp)) <= 1e-6f || !(node->normal.x * disp.x < 0.0f || node->normal.y * disp.y < 0.0f ||
                                             node->normal.z * disp.z < 0.0f))) {
        memset(&node->displacement, 0, sizeof(Vec));
        stadiumObjectCollision.hazardHitActive = FALSE;
        removeCurrentDrawingItem();
    } else if (speed <= 0.0f) {
        node->phase = 1;
        PSVECScale(&node->normal, -1.0f, &node->normal);
        PSVECScale(&node->normal, 0.1f * mag, vel);
    } else {
        PSVECNormalize(vel, &tmp);
        PSVECScale(&tmp, speed, vel);
    }
    CTRLSetTranslation((Control*)&stadiumObjectCollision.objects[node->objIndex],
                       node->displacement.x + gardenBlockPlacements[node->objIndex].x,
                       node->displacement.y + gardenBlockPlacements[node->objIndex].y,
                       node->displacement.z + gardenBlockPlacements[node->objIndex].z);
    shadowIdx = node->objIndex + firstDebrisObj + GARDEN_DEBRIS_COUNT;
    CTRLGetTranslation((Control*)&stadiumObjectCollision.objects[shadowIdx], &tmp.x, &tmp.y, &tmp.z);
    CTRLSetTranslation((Control*)&stadiumObjectCollision.objects[shadowIdx],
                       node->displacement.x + gardenBlockPlacements[node->objIndex].x, tmp.y,
                       node->displacement.z + gardenBlockPlacements[node->objIndex].z);
}

// .text:0x000F92FC size:0x50 mapped:0x80738390
void peachGarden_restoreDepthFade(void) {
    GardenTimerNode* node = (GardenTimerNode*)currentDrawingItem;

    if (node->timer-- == 0) {
        node->obj->fadeByDepth = 1;
        removeCurrentDrawingItem();
    }
}

// .text:0x000F9164 size:0x198 mapped:0x807381F8
void peachGarden_playBlockHitEffects(GardenBlockObj* obj) {
    u32 slot;
    int sfx;

    switch (obj->variant) {
    case GARDEN_BLOCK_BRICK:
        sfx = PEACH_SOUND_BRICK_BLOCK_HIT;
        slot = g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy;
        break;
    case GARDEN_BLOCK_USED:
        sfx = PEACH_SOUND_USED_BLOCK_HIT;
        slot = g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy + 2;
        break;
    case GARDEN_BLOCK_NOTE:
        sfx = PEACH_SOUND_NOTE_BLOCK_HIT;
        slot = g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy + 4;
        break;
    }
    playStadiumHazardSound(sfx);
    hitFxState[slot] = HIT_FX_START;
    hitFxPos[slot].x = g_Ball.ballPosition.x;
    hitFxPos[slot].y = -g_Ball.ballPosition.y;
    hitFxPos[slot].z = g_Ball.ballPosition.z;
}

// .text:0x000F9088 size:0xDC mapped:0x8073811C
void peachGarden_placeHitFx(Vec* pos, int idx) {
    s16 screenX;
    s16 screenY;

    worldToScreen(pos->x, pos->y, pos->z, &screenX, &screenY);
    UI_RECORD(hitFxScene, idx)->pos.x = screenX;
    UI_RECORD(hitFxScene, idx)->pos.y = screenY;
    UI_RECORD(hitFxScene, idx)->pos.z = 0.0f;
}

// .text:0x000F8E20 size:0x268 mapped:0x80737EB4
void peachGarden_updateHitFx(void) {
    E(u8, HIT_FX_STATE)* state = hitFxState;
    Vec* pos = hitFxPos;
    GardenHitFxScene* item = (GardenHitFxScene*)currentDrawingItem;
    int i;

    for (i = 0; i < GARDEN_HIT_FX_COUNT; i++, state++, pos++) {
        switch (*state) {
        case HIT_FX_START: {
            s16 screenY;
            s16 screenX;

            worldToScreen(pos->x, pos->y, pos->z, &screenX, &screenY);
            UI_RECORD(hitFxScene, i)->pos.x = screenX;
            UI_RECORD(hitFxScene, i)->pos.y = screenY;
            UI_RECORD(hitFxScene, i)->pos.z = 0.0f;
            UI_RECORD(item, i)->frame = 0;
            UI_RECORD(item, i)->flags |= UI_FLAG_VISIBLE;
            *state = HIT_FX_PLAYING;
            break;
        }
        case HIT_FX_PLAYING: {
            s16 screenY;
            s16 screenX;

            worldToScreen(pos->x, pos->y, pos->z, &screenX, &screenY);
            UI_RECORD(hitFxScene, i)->pos.x = screenX;
            UI_RECORD(hitFxScene, i)->pos.y = screenY;
            UI_RECORD(hitFxScene, i)->pos.z = 0.0f;
            if (gardenGfxFinished(UI_RECORD(item, i))) {
                UI_RECORD(item, i)->flags &= ~UI_FLAG_VISIBLE;
                *state = HIT_FX_IDLE;
            }
            break;
        }
        }
    }
    if (hitFxStopRequested) {
        removeCurrentDrawingItem();
        removeGraphicsElementFromScene((DrawingSceneStruct*)hitFxScene);
        hitFxStopRequested = FALSE;
    }
}

// .text:0x000F8D00 size:0x120 mapped:0x80737D94
void peachGarden_initNoiseTexture(void) {
    f32 m[2][3];
    u32 x;
    u32 y;
    int offset;

    m[0][0] = 0.5f;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = 0.5f;
    m[1][2] = 0.0f;
    GXSetIndTexMtx(GX_ITM_0, m, 2);
    noiseTex = acquireIndirectTexBuffer(128, 128, &noiseTexObj);
    if (noiseTex == NULL) {
        OSPanic("sta_c4.c", DEMO_VALUE(0x6BE, 0x6DF), "error\n");
    }
    for (y = 0; y < 128; y++) {
        for (x = 0; x < 128; x++) {
            offset = getTiledTexelOffset(x, y, 128, 2);
            noiseTex[offset] = (u8)(rand() % 4) + 0x7E;
        }
    }
}

// .text:0x000F8BA8 size:0x158 mapped:0x80737C3C
void peachGarden_updateFountain(GardenBlockObj* obj) {
    u8 frame = obj->frame;
    // The low 13 bits of the setting pick the pool texture.
    DisplayStateList* state =
        obj->actor->actor->boneArray[0]->dispObj->displayData->displayStateList;
    u32 x;
    u32 y;
    int offset;
    s8 prev;
    s8 cur;

    if (frame != 0 && frame % 3 == 0) {
        obj->fountainScroll++;
        if (obj->fountainScroll > 25) {
            obj->fountainScroll = 10;
            obj->frame = 0;
        }
        state->setting &= ~0x1FFF;
        state->setting |= obj->fountainScroll;
        for (x = 0; x < 128; x++) {
            for (y = 0; y < 128; y++) {
                if (y == 0) {
                    prev = noiseTex[getTiledTexelOffset(x, 127, 128, 2)];
                }
                offset = getTiledTexelOffset(x, y, 128, 2);
                cur = noiseTex[offset];
                noiseTex[offset] = prev;
                prev = cur;
            }
        }
        DCFlushRange(noiseTex, 128 * 128 * 2);
    }
    obj->frame++;
}

// .text:0x000F8B34 size:0x74 mapped:0x80737BC8
void peachGarden_setupFountainWarp(StadiumObject* obj) {
    markIndirectTevStage(0);
    GXLoadTexObj(&noiseTexObj, GX_TEXMAP7);
    GXSetIndTexOrder(GX_IND_TEX_STAGE_0, GX_TEXCOORD0, GX_TEXMAP7);
    GXSetNumIndStages(1);
    GXSetIndTexCoordScale(GX_IND_TEX_STAGE_0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE0, GX_IND_TEX_STAGE_0, GX_DISABLE, GX_DISABLE, GX_ITM_0);
}

// .text:0x000F8B30 size:0x4 mapped:0x80737BC4
void fn_3_F8B30(void) {
    return;
}

// .text:0x000F8B04 size:0x2C mapped:0x80737B98
void peachGarden_disableZWrite(void) {
    GXSetZMode(GX_ENABLE, GX_LEQUAL, GX_DISABLE);
}

// .text:0x000F8ABC size:0x48 mapped:0x80737B50
void peachGarden_spawnFountainSpray(void) {
    GardenSprayEmitter* emitter = allocParticleEffect((void*)peachGarden_updateFountainSpray, DEMO_VALUE(0xFF, 0xF0), 0xD, 0x2A, 1, 0x7F);

    if (emitter != NULL) {
        peachGarden_initFountainSpray(emitter);
    }
}

// .text:0x000F8878 size:0x244 mapped:0x8073790C
void peachGarden_initFountainSpray(GardenSprayEmitter* emitter) {
    s16 delay;
    GardenSprayParticle* p = emitter->particles;
    u32 i;
    f32 prevAngle;
    f32 angle;

    emitter->texture = sprayTexture;
    i = 0;
    delay = 0;
    for (; p != NULL; p = p->next) {
        p->vel.y = 0.123f;
        if ((i & 1) == 0) {
            angle = (i % 6) * 60;
            if (((i / 6) & 1) == 1) {
                angle += 30.0f;
            }
        } else {
            angle = 180.0f + prevAngle;
        }
        prevAngle = angle;
        p->vel.x = 0.05 * cosf_kludge(0.017453292f * angle);
        p->vel.z = 0.05 * sinf_kludge(0.017453292f * angle);
        p->age = delay;
        delay += 3;
        p->index = i;
        i++;
        p->pos.x = sprayOrigin.x;
        p->pos.y = sprayOrigin.y - 2.0;
        p->pos.z = sprayOrigin.z;
        p->sizeA = 0.75f;
        p->sizeB = 4.0f;
        p->color[2] = 0xFF;
        p->color[1] = 0xFF;
        p->color[0] = 0xFF;
        p->alpha = 0xFF;
        p->lifetime = 0x80;
        p->_4D = 0x1B;
        p->_4E = 0;
    }
}

// .text:0x000F85B0 size:0x2C8 mapped:0x80737644
BOOL peachGarden_updateFountainSpray(GardenSprayEmitter* emitter) {
    GardenSprayParticle* p = emitter->particles;

    if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B && g_GameLogic.gameStatus <= GAME_STATUS_MINIGAME_READY) {
        return FALSE;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)emitter);
    GXSetZMode(GX_ENABLE, GX_LEQUAL, GX_DISABLE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    do {
        if (p->age <= 0 && p->lifetime != 0) {
            setParticleQuadSize(p->sizeA, p->sizeB);
            drawParticleQuad(p, emitter->texture);
            if (-p->age < 64) {
                p->alpha += -2.390625;
                p->sizeA += 0.05078125;
            } else {
                p->sizeA += 0.046875;
                p->alpha += -1.59375f;
                if (p->alpha > 102.0) {
                    p->alpha = 0;
                }
            }
            p->pos.x += p->vel.x;
            p->pos.y -= p->vel.y;
            p->pos.z += p->vel.z;
            p->vel.y -= 0.003;
            p->lifetime--;
        }
        p->age--;
        if (p->lifetime == 0) {
            peachGarden_resetSprayParticle(p);
        }
        p = p->next;
    } while (p != NULL);
    return FALSE;
}

// .text:0x000F8524 size:0x8C mapped:0x807375B8
void peachGarden_resetSprayParticle(GardenSprayParticle* p) {
    if (p->index < 42) {
        p->vel.y = 0.123f;
        p->pos.x = sprayOrigin.x;
        p->pos.y = sprayOrigin.y - 2.0;
        p->pos.z = sprayOrigin.z;
        p->sizeA = 0.75f;
        p->sizeB = 4.0f;
    }
    p->color[2] = 0xFF;
    p->color[1] = 0xFF;
    p->color[0] = 0xFF;
    p->alpha = 0xFF;
    p->lifetime = 0x80;
    p->age = 0;
}

// .text:0x000F8454 size:0xD0 mapped:0x807374E8
void peachGarden_updateFountainSound(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        if (!emitterPaused) {
            updateAndRemoveStadiumEmitter(fountainEmitterID);
            emitterPaused = TRUE;
        }
    } else if (emitterPaused) {
        fountainEmitterID = initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PEACH_SOUND_FOUNTAIN_LOOP, NULL, NULL, 2);
        emitterPaused = FALSE;
    } else {
        updateOrRemoveEmitter(fountainEmitterID, NULL, NULL);
    }
}

// .text:0x000F8444 size:0x10 mapped:0x807374D8
void peachGarden_requestCleanup(void) {
    hitFxStopRequested = TRUE;
}
