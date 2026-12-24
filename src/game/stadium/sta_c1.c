#include "game/stadium/sta_c1.h"
#define REP_HEADER_DATA_FN getRepHeaderData_staC1
#include "header_rep_data.h"
#include "game/stadium/stadium_framework.h"
#include "game/ball/ball_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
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
#include "main/graphics/shadow_map.h"
#include "main/model/model.h"
#include "game/stadium/stadium_star.h"
#include "musyx/musyx.h"
#include "game/ball/ball_physics.h"
#include "game/sound/m_sound.h"
#include "main/system/memory_stack.h"
#include "main/model/actor_object.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/model/character_lighting.h"
#include "game/stadium/sta_c2.h"
#include "main/system/sub.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "HugeAnimStruct.h"
#include "main/graphics/graphic.h"
#include "game/stadium/stadium_hazards.h"
#include "main/model/stadium_lights.h"
#include "main/system/main.h"
#include "main/graphics/shadow_blob.h"

typedef enum _CASTLE_OBJ_TYPE {
    CASTLE_OBJ_LAVA = 0, // also the type of unused objects
    CASTLE_OBJ_MORPHING_LAVA = 1,
    CASTLE_OBJ_THWOMP = 2,
    CASTLE_OBJ_FIREBALL = 3,
    CASTLE_OBJ_WALL_STAR_PAD = 4,
    CASTLE_OBJ_GROUND_STAR_PAD = 5,
    CASTLE_OBJ_USED_STAR_PAD = 6, // the pad has given its star
    CASTLE_OBJ_END = 7,           // ends a placement table
} CASTLE_OBJ_TYPE;

typedef enum _THWOMP_STATE {
    THWOMP_PERCHED,
    THWOMP_WINDUP,
    THWOMP_FALLING,
    THWOMP_GROUNDED,
    THWOMP_RETURNING,
} THWOMP_STATE;

typedef enum _FLAME_STATE {
    FLAME_IDLE,
    FLAME_FLYING,
    FLAME_EXPLODING,
    FLAME_ENDED,
} FLAME_STATE;

// Bowser's Castle view of a stadiumObjectCollision.objects[] entry. The region past 0xAC is laid
// out per hazard kind.
typedef struct _CastleObj {
    /*0x00*/ u8 _00[0x90];
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b1 : 7;
    /*0x91*/ u8 _91[0x99 - 0x91];
    /*0x99*/ E(u8, BOOL) isReset; // put back in its starting place since the last live ball
    /*0x9A*/ u8 _9A[0x9C - 0x9A];
    /*0x9C*/ Vec pos;
    /*0xA8*/ u8 index; // in its placement table
    /*0xA9*/ E(u8, CASTLE_OBJ_TYPE) type;
    /*0xAA*/ u8 _AA[0xAC - 0xAA];
    /*0xAC*/ union {
        struct {
            /*0xAC*/ f32 fallSpeed;
            /*0xB0*/ E(u8, THWOMP_STATE) state;
            /*0xB1*/ u8 framesOnGround;
            /*0xB2*/ E(u8, BOOL) checkForSlam;
        } thwomp;
        struct {
            /*0xAC*/ Vec vel;
            /*0xB8*/ u16 launchAngleBase;
            /*0xBA*/ u16 launchAngleSpread;
            /*0xBC*/ u8 launchTimer;
            /*0xBD*/ E(u8, FLAME_STATE) state;
        } fire;
    };
} CastleObj;

// One entry of the draw callback list per frame buffer (index by drawBufferIndex).
typedef struct _CastleLightningDraw {
    /*0x00*/ u32 _00;
    /*0x04*/ void (*draw)(struct _CastleLightningDraw* slot);
    /*0x08*/ Mtx mtx;
    /*0x38*/ DrawingSceneStruct* item;
} CastleLightningDraw; // size 0x3C

#define CASTLE_FLAME_COUNT 6

// The scene task that keeps the flames burning (castleFlame_keepSpawned).
typedef struct _CastleFlameScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ HazardParticleGroup* flames[CASTLE_FLAME_COUNT];
} CastleFlameScene;

// The stadium model file that hugeAnimStruct.stadiumFileHeader points at.
typedef struct _StadiumModelFile {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u32 texturesOffset; // from the start of the file
} StadiumModelFile;

// Texture `index` of the file. Its redirectIndex is the texture that models asking for `index` are drawn with.
#define STADIUM_TEXTURE(file, index) (&((TextureBody*)((u8*)(file) + (file)->texturesOffset + 4))[index])

typedef struct _CastlePlacement {
    /*0x00*/ Vec pos;
    /*0x0C*/ f32 rotation;
    /*0x10*/ E(u8, CASTLE_OBJ_TYPE) type;
    /*0x11*/ u8 visible;
    /*0x12*/ u8 group; // objects with the same group share a bounding box
    /*0x13*/ u8 _13;
} CastlePlacement; // size: 0x14


typedef struct _CastleFireSpawner {
    /*0x00*/ Vec pos;
    /*0x0C*/ f32 rotation;
    /*0x10*/ E(u8, CASTLE_OBJ_TYPE) type;
    /*0x11*/ u8 visible;
    /*0x12*/ u8 group;
    /*0x13*/ u8 _13;
    /*0x14*/ u16 launchAngleBase; // degrees
    /*0x16*/ u16 launchAngleSpread;
} CastleFireSpawner; // size: 0x18

typedef struct _CastleLightningPos {
    /*0x00*/ s16 x;
    /*0x02*/ s16 y;
    /*0x04*/ s16 z;
} CastleLightningPos;

#define CASTLE_PLACEMENT_COUNT 10
// One slot more than the placements it holds; the clearing loops write the end marker to unused rows.
#define CASTLE_PLACEMENT_SLOTS (CASTLE_PLACEMENT_COUNT + 1)
#define CASTLE_HIT_MARKER_COUNT 8
#define CASTLE_FILE_ENTRY_COUNT 16
#define CASTLE_OBJECT_COUNT 32
#define CASTLE_BOX_GROUP_COUNT 5
#define CASTLE_LIGHTNING_BOLT_COUNT 2
// The hit markers of the thwomp and star pad hits: each hit uses this slot, or the one after it.
#define CASTLE_HIT_MARKER_THWOMP 2
#define CASTLE_HIT_MARKER_STAR_PAD 6
// Frames of the random wait before a fireball launches.
#define CASTLE_FIREBALL_MAX_DELAY 240
// Frames into the 30 second lightning cycle (LIGHTNING_PERIOD) when a strike starts.
#define LIGHTNING_STRIKE_FRAME_1 300
#define LIGHTNING_STRIKE_FRAME_2 310
#define LIGHTNING_STRIKE_FRAME_3 1200
// redirectIndex of the stadium texture 2 while the lightning flash is off and on.
#define CASTLE_FLASH_TEXTURE_NORMAL 2
#define CASTLE_FLASH_TEXTURE_LIT 3

// Particle group types; the object's index is added.
#define PARTICLES_FIREBALL_TRAIL 0x2A
#define PARTICLES_FIREBALL_EXPLOSION 0x34
#define PARTICLES_THWOMP_SMOKE 0x3E

// Textures of the stadium's props.
#define CASTLE_TEX_THWOMP_ANGRY 0
#define CASTLE_TEX_THWOMP_IDLE 2
#define CASTLE_TEX_LAVA_FIRST 4
#define CASTLE_TEX_LAVA_LAST 0x13
#define CASTLE_TEX_FIREBALL_TRAIL 0x15
#define CASTLE_TEX_STAR_PAD_LIT 0x19
#define CASTLE_TEX_STAR_PAD_USED 0x1A
#define CASTLE_TEX_EXPLOSION 0x1B
#define CASTLE_TEX_SMOKE 0x1C
#define CASTLE_TEX_FLAME 0x1D
#define CASTLE_TEX_LIGHTNING_GLOW 0x1E // followed by two bolts

#define CASTLE_LAVA_FRAME_TIME 4
#define LIGHTNING_FLASH_FRAMES 16
#define LIGHTNING_FADE_FRAMES 12
#define LIGHTNING_PERIOD 1800

// The ball or a fielder this close sets a fireball off.
#define CASTLE_FIREBALL_HIT_RADIUS 2.6f

// What each file of the stadium's archive holds. The European release puts the table first in .data.
#define CASTLE_FILE_TYPES \
    {                                                                                                          \
        STADIUM_FILE_TEXTURES, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, \
        STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_COLLISION, STADIUM_FILE_COLLISION,                \
        STADIUM_FILE_COLLISION, STADIUM_FILE_MORPH, STADIUM_FILE_MORPH_TRACKS, STADIUM_FILE_MORPH,             \
        STADIUM_FILE_MORPH_TRACKS, STADIUM_FILE_OTHER, STADIUM_FILE_OTHER,                                     \
    }
#if VERSION >= VERSION_EU
static u8 bowserCastleFileTypes[CASTLE_FILE_ENTRY_COUNT] = CASTLE_FILE_TYPES;
#endif
static f32 thwompFallSpeeds[3] = { 1.0f, 3.0f, 5.0f };

static CastlePlacement thwompPlacements[CASTLE_PLACEMENT_SLOTS] = {
    { { -51.592f, -18.0f, 68.051f }, 306.0f, CASTLE_OBJ_THWOMP, 1, 1, 2 },
    { { -43.569f, -18.0f, 76.869f }, 314.0f, CASTLE_OBJ_THWOMP, 1, 1, 2 },
    { { -33.845f, -18.0f, 84.008f }, 330.0f, CASTLE_OBJ_THWOMP, 1, 1, 2 },
    { { 51.592f, -18.0f, 68.051f }, 52.0f, CASTLE_OBJ_THWOMP, 1, 2, 2 },
    { { 43.569f, -18.0f, 76.869f }, 44.0f, CASTLE_OBJ_THWOMP, 1, 2, 2 },
    { { 33.845f, -18.0f, 84.008f }, 28.0f, CASTLE_OBJ_THWOMP, 1, 2, 2 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, CASTLE_OBJ_END, 0, 0xFF, 7 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0 },
};

static f32 castleFireballSpeeds[3] = { 0.06f, 0.07f, 0.08f };

static CastleFireSpawner castleFireballSpawners[CASTLE_PLACEMENT_SLOTS] = {
    { { -48.0f, 5.5f, 25.0f }, 0.0f, CASTLE_OBJ_FIREBALL, 1, 1, 3, 295, 1 },
    { { -43.0f, 5.5f, 56.0f }, 0.0f, CASTLE_OBJ_FIREBALL, 1, 1, 3, 315, 90 },
    { { -10.0f, 5.5f, 77.0f }, 0.0f, CASTLE_OBJ_FIREBALL, 1, 2, 3, 180, 90 },
    { { 10.0f, 5.5f, 77.0f }, 0.0f, CASTLE_OBJ_FIREBALL, 1, 2, 3, 270, 90 },
    { { 45.0f, 5.5f, 23.0f }, 0.0f, CASTLE_OBJ_FIREBALL, 1, 3, 3, 245, 1 },
    { { 43.0f, 5.5f, 56.0f }, 0.0f, CASTLE_OBJ_FIREBALL, 1, 3, 3, 135, 90 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, CASTLE_OBJ_END, 0, 0xFF, 7, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0, 0, 0 },
};

static CastlePlacement castleStarPadPlacements[CASTLE_PLACEMENT_SLOTS] = {
    { { -12.891f, -5.93f, 87.961f }, 348.0f, CASTLE_OBJ_WALL_STAR_PAD, 1, 1, 6 },
    { { 12.891f, -5.93f, 87.961f }, 12.0f, CASTLE_OBJ_WALL_STAR_PAD, 1, 1, 6 },
    { { -23.0f, -0.02f, 72.0f }, 0.0f, CASTLE_OBJ_GROUND_STAR_PAD, 1, 2, 6 },
    { { -22.0f, -0.02f, 45.0f }, 0.0f, CASTLE_OBJ_GROUND_STAR_PAD, 1, 2, 6 },
    { { -50.0f, -0.02f, 38.0f }, 0.0f, CASTLE_OBJ_GROUND_STAR_PAD, 1, 2, 6 },
    { { 23.0f, -0.02f, 72.0f }, 0.0f, CASTLE_OBJ_GROUND_STAR_PAD, 1, 3, 6 },
    { { 22.0f, -0.02f, 45.0f }, 0.0f, CASTLE_OBJ_GROUND_STAR_PAD, 1, 3, 6 },
    { { 50.0f, -0.02f, 38.0f }, 0.0f, CASTLE_OBJ_GROUND_STAR_PAD, 1, 3, 6 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, CASTLE_OBJ_END, 0, 0xFF, 7 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0, 0, 0, 0 },
};
#if VERSION < VERSION_EU
static u8 bowserCastleFileTypes[CASTLE_FILE_ENTRY_COUNT] = CASTLE_FILE_TYPES;
#endif

static u16 castleMorphingLavaTexIndex = 4;
static u32 castleLightningBlurRepeat = 2;
#ifndef LITTLE_ENDIAN_CPU
static u8 castleLightningLight[0xC] = { 0, 0xC8, 5, 0x92, 8, 0x68, 0xFF, 0xFF, 0xFF, 0, 0, 0 };
#else // a LightParams: three shorts and a colour
static u8 castleLightningLight[0xC] = { 0xC8, 0, 0x92, 5, 0x68, 8, 0xFF, 0xFF, 0xFF, 0, 0, 0 };
#endif

static CastleLightningDraw castleLightningDraws[2] = {
    { 0, castleLightning_draw },
    { 0, castleLightning_draw },
};

static f32 castleLightningGlowAlpha = 0.7f;
static CastleLightningPos castleLightningPositions[4] = {
    { 106, -98, 220 },
    { 94, -87, 230 },
    { 120, -80, 212 },
    { 0, 0, 0 },
};

// The scene task that draws a lightning strike: a glow with a chain of bolts starting at its base.
typedef struct _CastleLightning {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ Vec pos;
    /*0x20*/ s16 boltAngle[CASTLE_LIGHTNING_BOLT_COUNT];
    /*0x24*/ s8 glowScale; // percent added to the normal size
    /*0x25*/ s8 boltScale[CASTLE_LIGHTNING_BOLT_COUNT];
    /*0x27*/ u8 boltTexture[CASTLE_LIGHTNING_BOLT_COUNT];
    /*0x29*/ u8 firstBolt; // bolts before this one are not drawn yet
    /*0x2A*/ u8 alpha;
} CastleLightning;

static u32 castleTextures[5];
static MorphEffect castleFireballMorph;
static MorphEffect castleLavaMorph;
static MenuScene* castleHitMarkerScene;
static u8 castleHitMarkerStates[CASTLE_HIT_MARKER_COUNT];
static Vec castleHitMarkerPositions[CASTLE_HIT_MARKER_COUNT];
static u8 castleHitMarkersStopRequested;
static u8 lbl_3_bss_9DE6;
static u8 castleThwompCount;
static u8 castleFirstThwomp;
static u8 castleFireballCount;
static u8 castleFirstFireball;
static u8 castleStarPadCount;
static u8 castleFirstStarPad;
#if VERSION < VERSION_EU
static u8 lbl_3_bss_9DA0[0x40];
#endif
static s32 castleLightningStopped;
static TextureBody* castleLightningTextures;
static s32 castleShadowObject;
static CastleLightning* castleLightning;
static u32 thwompScreenShakeTimeRemaining;
static u32 castleMorphingLavaTimer;
static u32 castleLavaTimer;
static u8 lbl_3_bss_9D83;
static u8 castleFireballHitsStopRequested;
static u8 startScreenShake;
static u8 lbl_3_bss_9D80;

static const u8 castleFlameColor[3] = { 0xA0, 0x46, 0x00 };
static const f32 const_pi_or_180 = 0.017453292f;
static const f32 thwompSmokeGrowFrames = 12.0f;
static const Vec castleFlamePositions[CASTLE_FLAME_COUNT] = {
    { -19.3f, -14.5f, 86.0f },
    { 19.3f, -14.5f, 86.0f },
    { -15.92f, -18.8f, 112.16f },
    { 15.92f, -18.8f, 112.16f },
    { -36.5f, -17.9f, -22.8f },
    { 36.5f, -17.9f, -22.8f },
};

// Queues the hit marker in `slot` at the ball's contact position.
static inline void castleHitMarker_queue(int slot) {
    castleHitMarkerStates[slot] = HIT_MARKER_QUEUED;
    castleHitMarkerPositions[slot].x = g_Ball.ballPosition.x;
    castleHitMarkerPositions[slot].y = -g_Ball.ballPosition.y;
    castleHitMarkerPositions[slot].z = g_Ball.ballPosition.z;
}

static inline BOOL castleHitMarker_isFinished(MenuScene* scene, s32 i) {
    return UI_RECORD(scene, i)->animResult == UI_RECORD_ANIM_DONE ? TRUE : FALSE;
}

// .text:0x000C8650 size:0xD2C mapped:0x807076E4
void loadBowserCastle(void** files) {
    StadiumObject* o;
    CastleObj* entry;
    u32* ids;
    HazardParticleGroup* emitter;
    s32 objCount;
    s32 k;
    s32 j;
    u32 groundPadActor;
    u32 i;
    u32 actorIndex;
    u32 fireCount;
    u32 actorCount;
    u8 done;

    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    ids = stadiumObjectCollision.fileEntryIndices = _OSAllocFromHeap(4, CASTLE_FILE_ENTRY_COUNT * sizeof(u32));
    processStadiumFileObjects(bowserCastleFileTypes, CASTLE_FILE_ENTRY_COUNT, (u8*)files, ids);
    castleTextures[0] = (u32)files[0];

    for (fireCount = 0; fireCount < CASTLE_PLACEMENT_COUNT; fireCount++) {
        if (castleFireballSpawners[fireCount].type == CASTLE_OBJ_END) {
            break;
        }
    }
    actorCount = fireCount + 5;
    stadiumObjectCollision.propCount = actorCount;
    hugeAnimStruct.actorTables[3] = ActorObjectInitTable(actorCount);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], 0, 0, files[ids[1]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], 1, 1, files[ids[2]], 0, 0);
    initActorObjectEntry(hugeAnimStruct.actorTables[3], 2, 2, files[ids[3]], 0, 0);
    for (actorIndex = 3, i = 0; i < fireCount; actorIndex++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], actorIndex, actorIndex, files[ids[4]], 0, 0);
    }
    initActorObjectEntry(hugeAnimStruct.actorTables[3], actorIndex, actorIndex, files[ids[5]], 0, 0);
    groundPadActor = actorIndex + 1;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], groundPadActor, groundPadActor, files[ids[6]], 0, 0);
    for (i = 0; i < actorCount; i++) {
        storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }

    relocateMorphFile(files[ids[10]]);
    for (j = 0; j < fireCount; j++) {
        bindMorphTracksToActor(files[ids[10]], &hugeAnimStruct.actorTables[3]->entries[j + 3]);
    }
    castleFireballMorph.header = files[ids[11]];
    bindMorphFile(files[ids[10]], &castleFireballMorph);
    selectMorphTrack(&castleFireballMorph, 0, 0);
    relocateMorphFile(files[ids[12]]);
    bindMorphTracksToActor(files[ids[12]], &hugeAnimStruct.actorTables[3]->entries[1]);
    castleLavaMorph.header = files[ids[13]];
    bindMorphFile(files[ids[12]], &castleLavaMorph);
    selectMorphTrack(&castleLavaMorph, 0, 0);
    registerUIContainer(files[ids[15]], files[ids[14]], 5);
    castleHitMarkerScene = (MenuScene*)insertSceneTask(castleHitMarker_update, 2);
    addGraphicsElementToScene((DrawingSceneStruct*)castleHitMarkerScene, bowserCastleRecords);

    objCount = 0;
    stadiumObjectCollision.objectCount = CASTLE_OBJECT_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(0x20, CASTLE_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.objects, 0, CASTLE_OBJECT_COUNT * sizeof(StadiumObject));
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, CASTLE_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.savedObjects, 0, CASTLE_OBJECT_COUNT * sizeof(StadiumObject));
    o = stadiumObjectCollision.objects;

    ((CastleObj*)o)->type = CASTLE_OBJ_LAVA;
    o->model = &hugeAnimStruct.actorTables[3]->entries[0];
    o->triangles = NULL;
    o->update = (StadiumObjectCallback)bowserCastle_animateLava;
    o->onHit = NULL;
    o->isVisible = 1;
    o->hasCollision = o->isVisible && o->triangles != NULL;
    ((Control*)o)->type = 0;
    CTRLSetTranslation((Control*)o, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation((Control*)o, 0.0f, 0.0f, 0.0f);
    o->fadeByDepth = 0;
    o->alpha = 0xFF;
    o->effect = NULL;
    o->preDraw = NULL;
    o->facesCamera = 0;
    o->cameraBone = -1;
    o->drawPass = 0;
    o++;
    objCount++;

    done = FALSE;
    ((CastleObj*)o)->type = CASTLE_OBJ_MORPHING_LAVA;
    o->model = &hugeAnimStruct.actorTables[3]->entries[1];
    o->triangles = NULL;
    o->update = (StadiumObjectCallback)bowserCastle_animateMorphingLava;
    o->onHit = NULL;
    o->isVisible = 1;
    o->hasCollision = o->isVisible && o->triangles != NULL;
    ((Control*)o)->type = 0;
    CTRLSetTranslation((Control*)o, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation((Control*)o, 0.0f, 0.0f, 0.0f);
    o->fadeByDepth = 0;
    o->alpha = 0xFF;
    o->effect = (MorphEffect*)&castleLavaMorph;
    o->preDraw = NULL;
    o->facesCamera = 0;
    o->cameraBone = -1;
    o->drawPass = 1;
    o++;
    objCount++;

    entry = (CastleObj*)o;
#if VERSION >= VERSION_JP // the demos have the Thwomps and the star pads in the minigames too
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES)
#endif
    {
        castleThwompCount = 0;
        castleFirstThwomp = objCount;
        for (j = 0; j < CASTLE_PLACEMENT_COUNT; j++) {
            if (thwompPlacements[j].type == CASTLE_OBJ_END) {
                done = TRUE;
            }
            if (done) {
                for (k = j; k < CASTLE_PLACEMENT_SLOTS; k++) {
                    thwompPlacements[k].type = CASTLE_OBJ_END;
                }
                break;
            }
            ((CastleObj*)o)->index = j;
            ((CastleObj*)o)->type = thwompPlacements[j].type;
            o->model = &hugeAnimStruct.actorTables[3]->entries[2];
            o->triangles = files[ids[7]];
            o->update = (StadiumObjectCallback)thwomp_slamControl;
            o->onHit = thwomp_ballHit;
            o->isVisible = thwompPlacements[j].visible;
            o->hasCollision = o->isVisible && o->triangles != NULL;
            ((Control*)o)->type = 0;
            CTRLSetTranslation((Control*)o, thwompPlacements[j].pos.x, thwompPlacements[j].pos.y, thwompPlacements[j].pos.z);
            CTRLSetRotation((Control*)o, 0.0f, thwompPlacements[j].rotation, 0.0f);
            ((CastleObj*)o)->pos.x = thwompPlacements[j].pos.x;
            objCount++;
            ((CastleObj*)o)->pos.y = thwompPlacements[j].pos.y;
            ((CastleObj*)o)->pos.z = thwompPlacements[j].pos.z;
            ((CastleObj*)o)->thwomp.fallSpeed = 0.0f;
            ((CastleObj*)o)->thwomp.state = THWOMP_PERCHED;
            ((CastleObj*)o)->thwomp.framesOnGround = 0;
            ((CastleObj*)o)->thwomp.checkForSlam = TRUE;
            o->fadeByDepth = 0;
            o->alpha = 0xFF;
            o->preDraw = thwomp_setFaceTexture;
            o->effect = NULL;
            o->facesCamera = 0;
            o->cameraBone = -1;
            o->drawPass = 1;
            o->shadowEnabled = 1;
            entry = (CastleObj*)++o;
            castleThwompCount++;
        }

        done = FALSE;
#if VERSION < VERSION_JP // the demos leave only the fireballs out of the minigames
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES)
#endif
        {
            castleFireballCount = 0;
            castleFirstFireball = objCount;
            for (j = 0; j < CASTLE_PLACEMENT_COUNT; j++) {
                if (castleFireballSpawners[j].type == CASTLE_OBJ_END) {
                    done = TRUE;
                }
                if (done) {
                    for (k = j; k < CASTLE_PLACEMENT_SLOTS; k++) {
                        castleFireballSpawners[k].type = CASTLE_OBJ_END;
                    }
                    break;
                }
                ((CastleObj*)o)->index = j;
                ((CastleObj*)o)->type = castleFireballSpawners[j].type;
                o->model = &hugeAnimStruct.actorTables[3]->entries[j + 3];
                o->triangles = NULL;
                o->update = (StadiumObjectCallback)castleFireball_update;
                o->onHit = NULL;
                o->isVisible = castleFireballSpawners[j].visible;
                o->hasCollision = o->isVisible && o->triangles != NULL;
                ((CastleObj*)o)->fire.launchTimer = rng(CASTLE_FIREBALL_MAX_DELAY) + 1;
                ((CastleObj*)o)->fire.state = FLAME_IDLE;
                ((CastleObj*)o)->fire.vel.z = 0.0f;
                ((CastleObj*)o)->fire.vel.y = 0.0f;
                ((CastleObj*)o)->fire.vel.x = 0.0f;
                ((CastleObj*)o)->fire.launchAngleBase = castleFireballSpawners[j].launchAngleBase;
                ((CastleObj*)o)->fire.launchAngleSpread = castleFireballSpawners[j].launchAngleSpread;
                ((Control*)o)->type = 0;
                CTRLSetTranslation((Control*)o, castleFireballSpawners[j].pos.x, castleFireballSpawners[j].pos.y, castleFireballSpawners[j].pos.z);
                CTRLSetRotation((Control*)o, 0.0f, castleFireballSpawners[j].rotation, 0.0f);
                ((CastleObj*)o)->pos.x = castleFireballSpawners[j].pos.x;
                objCount++;
                ((CastleObj*)o)->pos.y = castleFireballSpawners[j].pos.y;
                ((CastleObj*)o)->pos.z = castleFireballSpawners[j].pos.z;
                o->fadeByDepth = 1;
                o->alpha = 0xFF;
                o->effect = (MorphEffect*)&castleFireballMorph;
                o->preDraw = castleFireball_preDraw;
                o->postDraw = castleFireball_postDraw;
                o->facesCamera = 1;
                o->cameraBone = 4;
                o->drawPass = 1;
                o->shadowEnabled = 1;
                entry = (CastleObj*)++o;
                castleFireballCount++;
            }
        }

#if VERSION >= VERSION_JP // the demos test for a fielder in castleFireball_update instead
        castleFireballHitsStopRequested = 0;
        insertSceneTask(castleFireball_updateFielderHits, 0x6001);
#endif

        done = FALSE;
        castleStarPadCount = 0;
        castleFirstStarPad = objCount;
        for (j = 0; j < CASTLE_PLACEMENT_COUNT; j++) {
            if (castleStarPadPlacements[j].type == CASTLE_OBJ_END) {
                done = TRUE;
            }
            if (done) {
                for (k = j; k < CASTLE_PLACEMENT_SLOTS; k++) {
                    castleStarPadPlacements[k].type = CASTLE_OBJ_END;
                }
                break;
            }
            entry->index = j;
            entry->type = castleStarPadPlacements[j].type;
            if (entry->type == CASTLE_OBJ_WALL_STAR_PAD) {
                o->model = &hugeAnimStruct.actorTables[3]->entries[actorIndex]; // the wall pad
                o->triangles = files[ids[8]];
            } else {
                o->model = &hugeAnimStruct.actorTables[3]->entries[groundPadActor];
                o->triangles = files[ids[9]];
            }
            o->update = NULL;
            o->onHit = castleStarPad_ballHit;
            o->isVisible = castleStarPadPlacements[j].visible;
            o->hasCollision = o->isVisible && o->triangles != NULL;
            ((Control*)o)->type = 0;
            CTRLSetTranslation((Control*)o, castleStarPadPlacements[j].pos.x, castleStarPadPlacements[j].pos.y, castleStarPadPlacements[j].pos.z);
            CTRLSetRotation((Control*)o, 0.0f, castleStarPadPlacements[j].rotation, 0.0f);
            o->fadeByDepth = 1;
            o->alpha = 0xFF;
            objCount++;
            o->effect = NULL;
            o->preDraw = castleStarPad_setTexture;
            o->facesCamera = 0;
            o->cameraBone = -1;
            o->drawPass = 1;
            entry = (CastleObj*)++o;
            castleStarPadCount++;
        }
    }

    if (stadiumObjectCollision.objectCount > objCount) {
        for (k = objCount; k < stadiumObjectCollision.objectCount; k++) {
            entry->type = CASTLE_OBJ_LAVA;
            o->model = NULL;
            o->triangles = NULL;
            o->update = NULL;
            o->onHit = NULL;
            o->isVisible = 0;
            o->hasCollision = 0;
            o->fadeByDepth = 0;
            ((Control*)o)->type = 0;
            CTRLSetTranslation((Control*)o, 0.0f, 0.0f, 0.0f);
            CTRLSetRotation((Control*)o, 0.0f, 0.0f, 0.0f);
            o->alpha = 0;
            o->effect = NULL;
            o->facesCamera = 0;
            o->cameraBone = -1;
            entry = (CastleObj*)++o;
        }
    }

    stadiumObjectCollision.hazardBoxes = NULL;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        bowserCastle_buildBoundingBoxes();
    }
    setCameraShakeCallback(thwomp_screenShake);
    for (i = 0; i < CASTLE_FLAME_COUNT; i++) {
        emitter = allocParticleEffect(castleFlame_update, PARTICLE_PRIORITY_DEFAULT, 0, 0x15, TRUE, 0);
        if (emitter != NULL) {
            castleFlame_init(emitter, i);
        }
    }
    castleLightning_start((int)files[ids[0]]);
    setStadiumCleanupFunc(bowserCastle_requestCleanup);
}

// .text:0x000C82B4 size:0x39C mapped:0x80707348
void bowserCastle_buildBoundingBoxes(void) {
    s32 idx;
    s32 count;
    s32 size;

    size = stadiumObjectCollision.objectCount * sizeof(u16) + stadiumObjectCollision.objectCount * sizeof(s32) +
           stadiumObjectCollision.objectCount * sizeof(f32) + stadiumObjectCollision.objectCount * sizeof(Vec) * 2;
    if (stadiumObjectCollision.hazardBoxes == NULL) {
        stadiumObjectCollision.hazardBoxes = (VecSrcDst*)_OSAllocFromHeap(4, size);
        stadiumObjectCollision.boxObjectCounts = (s32*)(stadiumObjectCollision.hazardBoxes + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectIndices = (s32*)(stadiumObjectCollision.boxObjectCounts + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectStarts = (u16*)(stadiumObjectCollision.boxObjectIndices + stadiumObjectCollision.objectCount);
    }
    memset(stadiumObjectCollision.hazardBoxes, 0, size);

    idx = 0;
    count = 0;
    bowserCastle_buildThwompBoundingBoxes(&idx, &count);
    bowserCastle_buildStarPadBoundingBoxes(&idx, &count);
    stadiumObjectCollision.boundingBoxCount = idx;
}

// .text:0x000C823C size:0x78 mapped:0x807072D0
TriangleGroup* bowserCastle_getHazardTriangles(int offset, Mtx m) {
    StadiumObject* obj = &stadiumObjectCollision.objects[offset];

    CTRLBuildMatrix((Control*)obj, m);
    if (((CastleObj*)obj)->type == CASTLE_OBJ_GROUND_STAR_PAD) {
        m[1][3] = -0.002f;
    }
    return stadiumObjectCollision.objects[offset].triangles;
}

// .text:0x000C805C size:0x1E0 mapped:0x807070F0
void bowserCastle_buildThwompBoundingBoxes(s32* idx, s32* count) {
    Mtx m;
    Control ctrl;
    StadiumObject* obj;
    s32 off;
    s32 i;
    s32 j;

    for (i = 0; i < CASTLE_BOX_GROUP_COUNT; i++) {
        off = stadiumObjectCollision.boxObjectStarts[*idx] =
            stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1];
        initBoundingBoxLimits();
        for (j = 0; j < CASTLE_PLACEMENT_COUNT; j++) {
            if (i == thwompPlacements[j].group && thwompPlacements[j].type != CASTLE_OBJ_END) {
                if (stadiumObjectCollision.objects[j + castleFirstThwomp].hasCollision) {
                    stadiumObjectCollision.boxObjectIndices[off] = j + castleFirstThwomp;
                    off++;
                    stadiumObjectCollision.boxObjectCounts[*idx]++;
                    obj = &stadiumObjectCollision.objects[j + castleFirstThwomp];
                    ctrl = *(Control*)obj;
                    CTRLBuildMatrix((Control*)obj, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    CTRLSetTranslation(&ctrl, thwompPlacements[j].pos.x, -5.0f, thwompPlacements[j].pos.z);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    (*count)++;
                }
            }
        }
        if ((u32)stadiumObjectCollision.boxObjectCounts[*idx] != 0) {
            storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2],
                                        &((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2 + 1]);
            (*idx)++;
        }
    }
}

// .text:0x000C7A0C size:0x650 mapped:0x80706AA0
// A perched thwomp slams down when a hit ball is heading for it and gets close enough.
void thwomp_slamControl(CastleObj* thwomp) {
    Vec soundPos;
    HazardParticleGroup* handle;
    f32 frameScale = FRAME_SCALE;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        if (!thwomp->isReset) {
            thwomp->pos.y = thwompPlacements[thwomp->index].pos.y;
            thwomp->thwomp.state = THWOMP_PERCHED;
            thwomp->thwomp.checkForSlam = TRUE;
            CTRLSetTranslation((Control*)thwomp, thwomp->pos.x, thwomp->pos.y, thwomp->pos.z);
            freeParticleGroupsOfType(thwomp->index + PARTICLES_THWOMP_SMOKE);
            thwomp->isReset = TRUE;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
            thwomp->thwomp.fallSpeed = SCALE_TO_FRAME(thwompFallSpeeds[rng(3)], frameScale);
        }
        return;
    }

    thwomp->isReset = FALSE;
    switch (thwomp->thwomp.state) {
    case THWOMP_PERCHED:
        if (!thwomp->thwomp.checkForSlam) {
            break;
        }
        if (g_Ball.ballState != BALL_STATE_HIT) {
            thwomp->thwomp.checkForSlam = FALSE;
        } else if (g_Ball.physicsSubstruct.velocity.z < 0.0f) {
            thwomp->thwomp.checkForSlam = FALSE;
        } else if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            thwomp->thwomp.checkForSlam = FALSE;
        } else {
            f32 crossX = g_Ball.physicsSubstruct.velocity.x / g_Ball.physicsSubstruct.velocity.z *
                             (thwomp->pos.z - g_Ball.ballPosition.z) +
                         g_Ball.ballPosition.x;

            if (crossX < thwomp->pos.x - 25.0f || crossX > 25.0f + thwomp->pos.x) {
                thwomp->thwomp.checkForSlam = FALSE;
            } else if ((f32)sqrt(pow(thwomp->pos.z - g_Ball.ballPosition.z, 2.0) +
                                 (pow(thwomp->pos.x - g_Ball.ballPosition.x, 2.0) +
                                  pow(thwomp->pos.y + g_Ball.ballPosition.y, 2.0))) < 23.0f &&
                       g_Ball.ballPosition.y < 3.0f - thwomp->pos.y) {
                thwomp->thwomp.state = THWOMP_WINDUP;
            }
        }
        break;
    case THWOMP_WINDUP:
        if (thwomp->pos.y <= thwompPlacements[thwomp->index].pos.y - 2.5) {
            thwomp->pos.y = thwompPlacements[thwomp->index].pos.y - 2.5;
            thwomp->thwomp.state = THWOMP_FALLING;
        } else {
            thwomp->pos.y = thwomp->pos.y - SCALE_TO_FRAME(0.25, frameScale);
        }
        break;
    case THWOMP_FALLING:
        thwomp->pos.y += thwomp->thwomp.fallSpeed;
        if (thwomp->pos.y >= -5.0) {
            thwomp->pos.y = -5.0f;
            memcpy(&soundPos, &thwomp->pos, sizeof(Vec));
            thwomp->thwomp.state = THWOMP_GROUNDED;
            thwomp->thwomp.framesOnGround = 0;
            startScreenShake = TRUE;
            setCameraShakeCallback(thwomp_screenShake);
            initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + CASTLE_SOUND_THWOMP_SLAM, &soundPos,
                                           NULL, 9);
        }
        if (4.0f * thwomp->thwomp.fallSpeed + thwomp->pos.y >= -5.0) {
            handle = allocParticleEffect(thwomp_updateSmoke, PARTICLE_PRIORITY_DEFAULT, 0, 0xC, TRUE, thwomp->index + PARTICLES_THWOMP_SMOKE);
            if (handle != NULL) {
                thwomp_initSmoke(handle, (StadiumObject*)thwomp);
            }
        }
        break;
    case THWOMP_GROUNDED:
        if (thwomp->thwomp.framesOnGround++ > 40) {
            thwomp->thwomp.state = THWOMP_RETURNING;
            thwomp->thwomp.framesOnGround = 0;
        }
        break;
    case THWOMP_RETURNING:
        if (thwomp->pos.y <= thwompPlacements[thwomp->index].pos.y) {
            thwomp->pos.y = thwompPlacements[thwomp->index].pos.y;
            thwomp->thwomp.state = THWOMP_PERCHED;
        } else {
            thwomp->pos.y = thwomp->pos.y - SCALE_TO_FRAME(0.2, frameScale);
        }
        break;
    }
    CTRLSetTranslation((Control*)thwomp, thwomp->pos.x, thwomp->pos.y, thwomp->pos.z);
}

// .text:0x000C77AC size:0x260 mapped:0x80706840
void thwomp_initSmoke(HazardParticleGroup* handle, StadiumObject* obj) {
    HazardParticle* p = handle->particles;
    u32 i;
    f32 ang;
    f32 degrees;

    handle->targetPos = &((CastleObj*)obj)->pos;
    handle->target = obj;
    handle->texture = castleTextures[0];
    handle->framesLeft = 30;

    for (i = 0; p != NULL; i++, p = p->next) {
        p->sizeX = p->sizeY = 0.0f;
        p->size = 8.0f - (rand() % 3);
        degrees = i * 30;
        ang = degrees + thwompPlacements[((CastleObj*)obj)->index].rotation;
        ang = 3.1415927f * ang / 180.0f;
        p->vel.x = 0.35f * cos(ang);
        p->vel.y = -(rand() % 3);
        p->vel.z = 0.35f * sin(ang);
        p->pos.x = handle->targetPos->x;
        p->pos.z = handle->targetPos->z;
        p->delay = i / 4;
        p->texIndex = CASTLE_TEX_SMOKE;
        p->_4E = 0;
        p->colorR = p->colorG = p->colorB = 0x7F;
        p->alpha = 0x99;
        p->life = 1;
    }
}

// .text:0x000C75B8 size:0x1F4 mapped:0x8070664C
BOOL thwomp_updateSmoke(HazardParticleGroup* smoke) {
    HazardParticle* p;
    s32 fallCounter;

    fallCounter = -smoke->framesLeft;
    sortParticleGroupByDepth((struct ParticleGroup*)smoke);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    p = smoke->particles;
    do {
        if (p->delay != 0) {
            p->delay -= HAZARDS_ANIMATE;
        } else if (p->life != 0) {
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, smoke->texture);
            if (HAZARDS_ANIMATE) {
                if (p->sizeX < p->size) {
                    p->sizeX += p->size / thwompSmokeGrowFrames;
                    p->sizeY += p->size / thwompSmokeGrowFrames;
                }
                p->pos.x += p->vel.x;
                p->pos.z += p->vel.z;
                p->pos.y = p->vel.y + smoke->targetPos->y - 5.0 * pow(2.0, (f64)fallCounter);
                if (30 - smoke->framesLeft >= 16) {
                    p->alpha = (u8)((f32)p->alpha - 10.928571701049805f);
                }
            }
        }
        p = p->next;
    } while (p != NULL);

    smoke->framesLeft -= HAZARDS_ANIMATE;
    if (smoke->framesLeft == 0) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000C749C size:0x11C mapped:0x80706530
void thwomp_ballHit(int idx, int collisionType, void* hit) {
    castleHitMarker_queue((g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0) + CASTLE_HIT_MARKER_THWOMP);
    playStadiumHazardSound(CASTLE_SOUND_THWOMP_HIT);
}

// .text:0x000C7444 size:0x58 mapped:0x807064D8
void thwomp_setFaceTexture(StadiumObject* obj) {
    DisplayStateList* texture = MODEL_DISPLAY_STATE(obj->model, 13, 0);
    int state = ((CastleObj*)obj)->thwomp.state;

    switch (state) {
    case THWOMP_PERCHED:
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= CASTLE_TEX_THWOMP_IDLE;
        break;
    default:
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX; // CASTLE_TEX_THWOMP_ANGRY
        break;
    }
}

// .text:0x000C71CC size:0x278 mapped:0x80706260
void bowserCastle_buildFireballBoundingBoxes(s32* idx, s32* count) {
    Mtx m;
    Control ctrl;
    StadiumObject* obj;
    s32 off;
    s32 i;
    s32 j;
    f32 y;
    f32 jitter;
    f32 scale = 84.09091f;
    f32 base = 15.556819f;

    for (i = 0; i < CASTLE_BOX_GROUP_COUNT; i++) {
        off = stadiumObjectCollision.boxObjectStarts[*idx] =
            stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1];
        initBoundingBoxLimits();
        for (j = 0; j < CASTLE_PLACEMENT_COUNT; j++) {
            if (i == castleFireballSpawners[j].group && castleFireballSpawners[j].type != CASTLE_OBJ_END) {
                if (stadiumObjectCollision.objects[*count].hasCollision) {
                    stadiumObjectCollision.boxObjectIndices[off] = *count;
                    off++;
                    stadiumObjectCollision.boxObjectCounts[*idx]++;
                    obj = &stadiumObjectCollision.objects[*count];
                    ctrl = *(Control*)obj;
                    CTRLBuildMatrix((Control*)obj, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    y = -0.3 * scale + base;
                    jitter = castleFireballSpeeds[2] * (2.0f * scale);
                    CTRLSetTranslation(&ctrl, jitter + castleFireballSpawners[j].pos.x, y + castleFireballSpawners[j].pos.y,
                                       jitter + castleFireballSpawners[j].pos.z);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    CTRLSetTranslation(&ctrl, castleFireballSpawners[j].pos.x - jitter, y + castleFireballSpawners[j].pos.y,
                                       castleFireballSpawners[j].pos.z - jitter);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    (*count)++;
                }
            }
        }
        if ((u32)stadiumObjectCollision.boxObjectCounts[*idx] != 0) {
            storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2],
                                        &((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2 + 1]);
            (*idx)++;
        }
    }
}

// What castleFireball_update found to end a flight.
typedef enum _FIREBALL_HIT {
    FIREBALL_HIT_NONE = 0,
    FIREBALL_HIT_GROUND = 1, // the fireball touched the stadium, and bursts upward
    FIREBALL_HIT_BALL = 2,   // the ball or a fielder hit it, and it sparks out
} FIREBALL_HIT;

// .text:0x000C63D0 size:0xDFC mapped:0x80705464
void castleFireball_update(CastleObj* fire) {
    Vec up = { 0.0f, 1.0f, 0.0f };
    VecSrcDst seg;
    CollisionStruct hitInfo;
    Vec axis;
    Vec dir;
    Quaternion q;
    HazardParticleGroup* handle;
    f32 ang;
    f32 speed;
    u32 i;
    u32 type;
    u8 hit = 0;
    f32 frameScale = FRAME_SCALE;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        if (!fire->isReset) {
            fire->pos.x = castleFireballSpawners[fire->index].pos.x;
            fire->pos.y = castleFireballSpawners[fire->index].pos.y;
            fire->pos.z = castleFireballSpawners[fire->index].pos.z;
            fire->fire.state = FLAME_IDLE;
            CTRLSetTranslation((Control*)fire, fire->pos.x, fire->pos.y, fire->pos.z);
            fire->isVisible = FALSE;
            freeParticleGroupsOfType(fire->index + PARTICLES_FIREBALL_TRAIL);
            freeParticleGroupsOfType(fire->index + PARTICLES_FIREBALL_EXPLOSION);
            fire->isReset = TRUE;
        }
        return;
    }

    fire->isReset = FALSE;
    switch (fire->fire.state) {
    case FLAME_IDLE:
        if (fire->fire.launchTimer == 0) {
            for (i = 6; i < 9; i++) {
                if ((f32)sqrt(pow(((StadiumCharacter*)hugeAnimStruct.objects[i])->pos.x - fire->pos.x, 2.0) +
                              pow(((StadiumCharacter*)hugeAnimStruct.objects[i])->pos.z - fire->pos.z, 2.0)) < 5.0) {
                    fire->pos.x = castleFireballSpawners[fire->index].pos.x;
                    fire->pos.y = castleFireballSpawners[fire->index].pos.y;
                    fire->pos.z = castleFireballSpawners[fire->index].pos.z;
                    CTRLSetTranslation((Control*)fire, fire->pos.x, fire->pos.y, fire->pos.z);
                    return;
                }
            }
            fire->fire.state = FLAME_FLYING;
            fire->isVisible = TRUE;
            ang = 3.1415927f * (f32)(fire->fire.launchAngleBase + rng((s16)fire->fire.launchAngleSpread)) / 180.0f;
            speed = castleFireballSpeeds[rng(3)];
            fire->fire.vel.x = SCALE_TO_FRAME(speed * cos(ang), frameScale);
            fire->fire.vel.y = SCALE_TO_FRAME(0.37f, frameScale);
            fire->fire.vel.z = SCALE_TO_FRAME(speed * sin(ang), frameScale);
            handle = allocParticleEffect(castleFireball_updateTrail, PARTICLE_PRIORITY_DEFAULT, 0, 7, TRUE, fire->index + PARTICLES_FIREBALL_TRAIL);
            if (handle != NULL) {
                castleFireball_initTrail(handle, (StadiumObject*)fire);
                handle->texture = castleTextures[0];
            }
            fire->fire.launchTimer = rng(CASTLE_FIREBALL_MAX_DELAY) + 1;
            playStadiumHazardSound(CASTLE_SOUND_FIREBALL_LAUNCH);
        } else {
            fire->fire.launchTimer--;
        }
        break;
    case FLAME_FLYING:
        seg.src = fire->pos;
        fire->pos.x += fire->fire.vel.x;
        fire->pos.y -= fire->fire.vel.y;
        fire->pos.z += fire->fire.vel.z;
        seg.dst = fire->pos;
        fire->fire.vel.y -= SCALE_TO_FRAME(0.0044f, frameScale);
        PSVECNormalize(&fire->fire.vel, &dir);
        PSVECCrossProduct(&dir, &up, &axis);
        C_QUATRotAxisRad(&q, &axis, acos(PSVECDotProduct(&dir, &up)));
        CTRLSetQuat((Control*)fire, q.x, q.y, q.z, q.w);
        if (fire->fire.vel.y < 0.0f) {
            type = checkCollision(&seg, &hitInfo, 0, FALSE);
            if (type != 0) {
                hit = FIREBALL_HIT_GROUND;
            }
        }
#if VERSION < VERSION_JP // see castleFireball_updateFielderHits
        if (castleFireball_checkFielderHit(fire)) {
            hit = FIREBALL_HIT_GROUND;
        }
#endif
        if (castleFireball_checkBallHit((StadiumObject*)fire)) {
            hit = FIREBALL_HIT_BALL;
        }
        if (hit) {
            freeParticleGroupsOfType(fire->index + PARTICLES_FIREBALL_TRAIL);
            if (hit == FIREBALL_HIT_GROUND) {
                handle = allocParticleEffect(castleFireball_updateExplosion, PARTICLE_PRIORITY_DEFAULT, 0, 0x18, TRUE, fire->index + PARTICLES_FIREBALL_EXPLOSION);
                if (handle != NULL) {
                    castleFireball_initUpwardExplosion(handle, fire->pos);
                    handle->texture = castleTextures[0];
                    handle->framesLeft = 30;
                }
            } else if (hit == FIREBALL_HIT_BALL) {
                handle = allocParticleEffect(castleFireball_updateExplosion, PARTICLE_PRIORITY_DEFAULT, 0, 0x18, TRUE, fire->index + PARTICLES_FIREBALL_EXPLOSION);
                if (handle != NULL) {
                    castleFireball_initExplosion(handle, (StadiumObject*)fire);
                    handle->texture = castleTextures[0];
                    handle->framesLeft = 30;
                }
            }
            fire->fire.state = FLAME_ENDED;
            fire->isVisible = FALSE;
            fire->pos.y = 10.0f;
        }
        break;
    case FLAME_EXPLODING:
        if (!particleGroupTypeExists(fire->index + PARTICLES_FIREBALL_EXPLOSION)) {
            fire->fire.state = FLAME_ENDED;
        }
        break;
    case FLAME_ENDED:
        fire->fire.state = FLAME_IDLE;
        fire->pos.x = castleFireballSpawners[fire->index].pos.x;
        fire->pos.y = castleFireballSpawners[fire->index].pos.y;
        fire->pos.z = castleFireballSpawners[fire->index].pos.z;
        fire->fire.vel.y = 0.37f;
        fire->isVisible = FALSE;
        fire->fire.launchTimer = rng(CASTLE_FIREBALL_MAX_DELAY) + 1;
        CTRLSetRotation((Control*)fire, 0.0f, castleFireballSpawners[fire->index].rotation, 0.0f);
        break;
    }
    CTRLSetTranslation((Control*)fire, fire->pos.x, fire->pos.y, fire->pos.z);
}

// .text:0x000C625C size:0x174 mapped:0x807052F0
E(u8, BOOL) castleFireball_checkBallHit(StadiumObject* obj) {
    Vec target = ((CastleObj*)obj)->pos;
    Vec diff;

    if (g_Ball.ballState == BALL_STATE_HELD) {
        return FALSE;
    }
    if ((g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_PEACH) | (g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_DAISY)) {
        return FALSE;
    }
    target.y *= -1.0f;
    PSVECSubtract((Vec*)&g_Ball.ballPosition, &target, &diff);
    if (PSVECMag(&diff) <= CASTLE_FIREBALL_HIT_RADIUS) {
        playStadiumHazardSound(CASTLE_SOUND_FIREBALL_BALL_HIT);
        return TRUE;
    }
    return FALSE;
}

// .text:0x000C5DDC size:0x480 mapped:0x80704E70
// Scene task: blows up every flying fireball that touches a fielder.
#if VERSION >= VERSION_JP // the demos test the fielders in castleFireball_update
void castleFireball_updateFielderHits(void) {
    CastleObj* fire;
    HazardParticleGroup* handle;
    u32 i;

    if (castleFireballHitsStopRequested != 0) {
        castleFireballHitsStopRequested = 0;
        removeCurrentDrawingItem();
        return;
    }
    for (i = 0; i < castleFireballCount; i++) {
        fire = (CastleObj*)&stadiumObjectCollision.objects[castleFirstFireball + i];
        if (fire->fire.state == FLAME_FLYING && castleFireball_checkFielderHit(fire)) {
            handle = allocParticleEffect(castleFireball_updateExplosion, PARTICLE_PRIORITY_DEFAULT, 0, 0x18, TRUE, fire->index + PARTICLES_FIREBALL_EXPLOSION);
            if (handle != NULL) {
                castleFireball_initUpwardExplosion(handle, fire->pos);
                handle->texture = castleTextures[0];
                handle->framesLeft = 30;
            }
            fire->fire.state = FLAME_EXPLODING;
            fire->isVisible = FALSE;
            fire->pos.y = 10.0f;
        }
    }
}
#endif

static const Vec initialFireballOffset = { 0.0f, 0.0f, 0.0f };

// .text:0x000C5CE0 size:0xFC mapped:0x80704D74
E(u8, BOOL) castleFireball_checkFielderHit(CastleObj* fire) {
    Vec off = initialFireballOffset;
    Vec diff;
    u32 i;

#if VERSION >= VERSION_JP // in the demos a fireball can still burn a fielder after the play is over
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_GameLogic.playOver) {
        return FALSE;
    }
#endif
    for (i = 0; i < 9; i++) {
        memset(&off, 0, sizeof(Vec));
        getAnimationCollisionOffset(i, 4, &off);
        PSVECSubtract(&off, &fire->pos, &diff);
        if (PSVECMag(&diff) <= CASTLE_FIREBALL_HIT_RADIUS) {
            fielder_setOnFire(i, 1);
            return TRUE;
        }
    }
    return FALSE;
}

// .text:0x000C597C size:0x364 mapped:0x80704A10
// Not called.
void castleFireball_explode(s32 objIndex) {
    CastleObj* fire = (CastleObj*)&stadiumObjectCollision.objects[objIndex];
    HazardParticleGroup* handle;

    freeParticleGroupsOfType(fire->index + PARTICLES_FIREBALL_TRAIL);
    handle = allocParticleEffect(castleFireball_updateExplosion, PARTICLE_PRIORITY_DEFAULT, 0, 0x18, TRUE,
                                 fire->index + PARTICLES_FIREBALL_EXPLOSION);
    if (handle != NULL) {
        castleFireball_initExplosion(handle, (StadiumObject*)fire);
        handle->texture = castleTextures[0];
        handle->framesLeft = 30;
    }
    fire->fire.state = FLAME_EXPLODING;
    fire->isVisible = FALSE;
    fire->pos.y = 10.0f;
}

// .text:0x000C56E8 size:0x294 mapped:0x8070477C
// Draws the trail particles that are behind the fireball. The ones in front are drawn after its model.
void castleFireball_preDraw(StadiumObject* obj) {
    camera_803c639c_s* cam;
    Vec anchorView;
    HazardParticleGroup* handle;
    HazardParticle* p;

    cam = getDrawCamera(getCurrentDrawView());
    PSMTXMultVec(cam->view, &((CastleObj*)obj)->pos, &anchorView);
    handle = findParticleGroup(0, ((CastleObj*)obj)->index + PARTICLES_FIREBALL_TRAIL);
    if (handle == NULL) {
        return;
    }
    for (p = handle->particles; p != NULL; p = p->next) {
        Vec pView;

        cam = getDrawCamera(getCurrentDrawView());
        PSMTXMultVec(cam->view, &p->pos, &pView);
        if (anchorView.z >= pView.z) {
            p->drawAfterModel = 0;
        } else {
            p->drawAfterModel = 1;
        }
    }

    castleFireball_drawTrailLayer((HazardParticleGroup*)handle, 0);
}

// .text:0x000C54D0 size:0x218 mapped:0x80704564
void castleFireball_postDraw(StadiumObject* obj) {
    HazardParticleGroup* handle =
        (HazardParticleGroup*)findParticleGroup(0, ((CastleObj*)obj)->index + PARTICLES_FIREBALL_TRAIL);
    HazardParticle* p;
    camera_803c639c_s* cam;

    if (handle == NULL) {
        return;
    }
    p = handle->particles;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    cam = getDrawCamera(getCurrentDrawView());
    GXSetProjection(cam->proj, GX_PERSPECTIVE);
    cam = getDrawCamera(getCurrentDrawView());
    GXLoadPosMtxImm(cam->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    while (p != NULL) {
        if (p->delay <= 0 && p->life > 0 && p->drawAfterModel == 1) {
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, handle->texture);
        }
        p = p->next;
    }
}

// .text:0x000C5304 size:0x1CC mapped:0x80704398
void castleFireball_initTrail(HazardParticleGroup* handle, StadiumObject* obj) {
    HazardParticle* p = handle->particles;
    s16 i = 0;

    handle->targetPos = &((CastleObj*)obj)->pos;
    handle->target = obj;

    for (; p != NULL; p = p->next) {
        p->sizeY = 0.0f;
        p->sizeX = 0.0f;
        p->delay = i;
        i += 4;
        p->texIndex = CASTLE_TEX_FIREBALL_TRAIL;
        p->_4E = 0;
        p->colorB = 0xFF;
        p->colorG = 0xFF;
        p->colorR = 0xFF;
        p->alpha = 0;
        p->life = 1;
        p->isShrinking = FALSE;
        if (p->delay == 0) {
            p->pos.x = handle->targetPos->x + (f32)(15 - rand() % 31) / 10.0f;
            p->pos.y = 2.5f + handle->targetPos->y;
            p->pos.z = handle->targetPos->z + (f32)(15 - rand() % 31) / 10.0f;
        } else {
            p->pos.z = 0.0f;
            p->pos.y = 0.0f;
            p->pos.x = 0.0f;
        }
    }
}

// .text:0x000C4F00 size:0x404 mapped:0x80703F94
BOOL castleFireball_updateTrail(HazardParticleGroup* handle) {
    HazardParticle* p;
    Vec off;
    Mtx m;
    f32 ang;
    f32 mag;

    sortParticleGroupByDepth((struct ParticleGroup*)handle);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);

    p = handle->particles;
    do {
        if (p->delay != 0) {
            p->delay -= HAZARDS_ANIMATE;
            if (p->delay == 0) {
                mag = (f32)(15 - rand() % 31) / 10.0f;
                ang = 3.1415927f * (f32)(rand() % 361) / 180.0f;
                off.x = mag * cos(ang);
                off.z = mag * sin(ang);
                off.y = 2.5f;
                CTRLBuildMatrix((Control*)handle->target, m);
                PSMTXMultVec(m, &off, &p->pos);
            }
        } else if (p->life != 0 && HAZARDS_ANIMATE) {
            if (!p->isShrinking) {
                p->alpha += 0xF;
                p->sizeX += 0.125f;
                p->sizeY += 0.125f;
                if (p->sizeX >= 2.0f || p->sizeY >= 2.0f) {
                    p->isShrinking = TRUE;
                }
            } else {
                p->alpha -= 0xF;
                p->sizeX -= 0.125f;
                p->sizeY -= 0.125f;
                if (p->sizeX <= 0.0f || p->sizeY <= 0.0f) {
                    p->life = 0;
                }
            }
        }

        if (p->life == 0) {
            p->sizeY = 0.0f;
            p->sizeX = 0.0f;
            p->life = 1;
            p->isShrinking = FALSE;
            p->delay = 0;
            mag = (f32)(15 - rand() % 31) / 10.0f;
            ang = 3.1415927f * (f32)(rand() % 361) / 180.0f;
            off.x = mag * cos(ang);
            off.z = mag * sin(ang);
            off.y = 2.5f;
            CTRLBuildMatrix((Control*)handle->target, m);
            PSMTXMultVec(m, &off, &p->pos);
            p->alpha = 0;
        }
        p = p->next;
    } while (p != NULL);
    return FALSE;
}

// .text:0x000C4CF4 size:0x20C mapped:0x80703D88
void castleFireball_drawTrailLayer(HazardParticleGroup* emitter, u8 group) {
    HazardParticle* p = emitter->particles;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    castleFireball_setupTrailGX();
    while (p != NULL) {
        if (p->delay <= 0 && p->life > 0 && group == p->drawAfterModel) {
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, emitter->texture);
        }
        p = p->next;
    }
}

// .text:0x000C4B80 size:0x174 mapped:0x80703C14
void castleFireball_setupTrailGX(void) {
    camera_803c639c_s* cam;

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    cam = getDrawCamera(getCurrentDrawView());
    GXSetProjection(cam->proj, GX_PERSPECTIVE);
    cam = getDrawCamera(getCurrentDrawView());
    GXLoadPosMtxImm(cam->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}

// .text:0x000C48D0 size:0x2B0 mapped:0x80703964
// The explosion of a fireball that hit the ground or a fielder.
void castleFireball_initUpwardExplosion(HazardParticleGroup* handle, Vec pos) {
    HazardParticle* p;
    u32 i;
    f32 ang1;
    f32 ang2;
    f32 mag;

    for (i = 0, p = handle->particles; p != NULL; p = p->next) {
        p->pos.x = pos.x;
        p->pos.y = pos.y;
        p->pos.z = pos.z;
        ang1 = rand() % 181;
        ang1 = 3.1415927f * ang1 / 180.0f;
        ang2 = rand() % 360;
        ang2 = 3.1415927f * ang2 / 180.0f;
        mag = 0.5f - (rand() % 3) / 10.0f;
        p->vel.x = mag * cos(ang1) * cos(ang2);
        p->vel.y = -mag * sin(ang1);
        p->vel.z = mag * sin(ang1) * cos(ang2);
        p->sizeX = p->sizeY = 4.4f;
        p->delay = i / 6;
        p->texIndex = CASTLE_TEX_EXPLOSION;
        p->_4E = 0;
        p->colorR = p->colorG = p->colorB = p->alpha = 0xFF;
        p->life = 1;
        i++;
    }
}

// .text:0x000C4724 size:0x1AC mapped:0x807037B8
BOOL castleFireball_updateExplosion(HazardParticleGroup* emitter) {
    HazardParticle* p = emitter->particles;
    u32 i = 0;

    sortParticleGroupByDepth((struct ParticleGroup*)emitter);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    do {
        if (p->delay != 0) {
            p->delay -= HAZARDS_ANIMATE;
        } else {
            if (p->life == 0) {
                continue;
            }
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, emitter->texture);
            if (HAZARDS_ANIMATE) {
                p->pos.x += p->vel.x;
                p->pos.y += p->vel.y;
                p->pos.z += p->vel.z;
                p->sizeX -= 0.275f;
                p->sizeY -= 0.275f;
                p->alpha -= 0xF;
                if (p->sizeX <= 0.0f || p->sizeY <= 0.0f) {
                    p->life = 0;
                }
            }
        }
        i++;
    } while ((p = p->next) != NULL && i < emitter->count);

    emitter->framesLeft -= HAZARDS_ANIMATE;
    if (emitter->framesLeft == 0) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000C444C size:0x2D8 mapped:0x807034E0
// The explosion of a fireball that the ball hit: sparks fly in every direction.
void castleFireball_initExplosion(HazardParticleGroup* handle, StadiumObject* obj) {
    HazardParticle* p = handle->particles;
    u32 i;
    Vec pos;
    f32 ang1;
    f32 ang2;
    f32 mag;

    pos.x = ((CastleObj*)obj)->pos.x;
    pos.y = ((CastleObj*)obj)->pos.y;
    pos.z = ((CastleObj*)obj)->pos.z;
    for (i = 0; p != NULL; p = p->next) {
        p->pos.x = pos.x;
        p->pos.y = pos.y;
        p->pos.z = pos.z;
        ang1 = rand() % 360;
        ang1 = 3.1415927f * ang1 / 180.0f;
        ang2 = rand() % 360;
        ang2 = 3.1415927f * ang2 / 180.0f;
        mag = 0.5f - (rand() % 3) / 10.0f;
        p->vel.x = mag * cos(ang1) * cos(ang2);
        p->vel.y = -mag * sin(ang1);
        p->vel.z = mag * sin(ang1) * cos(ang2);
        p->sizeX = p->sizeY = 4.4f;
        p->delay = i / 6;
        p->texIndex = CASTLE_TEX_EXPLOSION;
        p->_4E = 0;
        p->colorR = p->colorG = p->colorB = p->alpha = 0xFF;
        p->life = 1;
        i++;
    }
}

// .text:0x000C42A4 size:0x1A8 mapped:0x80703338
void bowserCastle_buildStarPadBoundingBoxes(s32* idx, s32* count) {
    Mtx m;
    StadiumObject* obj;
    s32 off;
    s32 i;
    s32 j;

    for (i = 0; i < CASTLE_BOX_GROUP_COUNT; i++) {
        off = stadiumObjectCollision.boxObjectStarts[*idx] =
            stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1];
        initBoundingBoxLimits();
        for (j = 0; j < CASTLE_PLACEMENT_COUNT; j++) {
            if (i == castleStarPadPlacements[j].group && castleStarPadPlacements[j].type != CASTLE_OBJ_END) {
                if (stadiumObjectCollision.objects[j + castleFirstStarPad].hasCollision) {
                    stadiumObjectCollision.boxObjectIndices[off] = j + castleFirstStarPad;
                    off++;
                    stadiumObjectCollision.boxObjectCounts[*idx]++;
                    obj = &stadiumObjectCollision.objects[j + castleFirstStarPad];
                    CTRLBuildMatrix((Control*)obj, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    m[1][3] *= -100.0f;
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    (*count)++;
                }
            }
        }
        if ((u32)stadiumObjectCollision.boxObjectCounts[*idx] != 0) {
            storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2],
                                        &((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2 + 1]);
            (*idx)++;
        }
    }
}

// .text:0x000C414C size:0x158 mapped:0x807031E0
// Gives the batting team a star the first time the ball hits the pad.
void castleStarPad_ballHit(int offset, int collisionType, void* hit) {
    StadiumObject* obj = &stadiumObjectCollision.objects[offset];
    Vec trans;
    u8 awarded = FALSE;

    CTRLGetTranslation((Control*)obj, &trans.x, &trans.y, &trans.z);
    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FIELDED) {
        if (((CastleObj*)obj)->type == CASTLE_OBJ_GROUND_STAR_PAD && inningSetting.starSkillsSetting != 0) {
            stadiumStar_award(trans.x, trans.y - 5.0f, trans.z);
            ((CastleObj*)obj)->type = CASTLE_OBJ_USED_STAR_PAD;
            awarded = TRUE;
        } else if (((CastleObj*)obj)->type == CASTLE_OBJ_WALL_STAR_PAD && inningSetting.starSkillsSetting != 0) {
            stadiumStar_award(trans.x, trans.y, trans.z - 5.0f);
            ((CastleObj*)obj)->type = CASTLE_OBJ_USED_STAR_PAD;
            awarded = TRUE;
        }
    }
    if (awarded) {
        castleHitMarker_queue((g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0) + CASTLE_HIT_MARKER_STAR_PAD);
    }
}

// .text:0x000C40EC size:0x60 mapped:0x80703180
void castleStarPad_setTexture(StadiumObject* obj) {
    DisplayStateList* texture = MODEL_DISPLAY_STATE(obj->model, 1, 0);

    if (((CastleObj*)obj)->type != CASTLE_OBJ_USED_STAR_PAD) {
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= CASTLE_TEX_STAR_PAD_LIT;
    } else {
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= CASTLE_TEX_STAR_PAD_USED;
    }
}

// .text:0x000C4068 size:0x84 mapped:0x807030FC
void bowserCastle_animateLava(StadiumObject* obj) {
    DisplayStateList* texture = MODEL_DISPLAY_STATE(obj->model, 1, 0);
    u16 index = texture->setting & DISPLAY_STATE_TEXTURE_INDEX;

    if (castleLavaTimer++ > CASTLE_LAVA_FRAME_TIME) {
        index++;
        if (index > CASTLE_TEX_LAVA_LAST) {
            index = CASTLE_TEX_LAVA_FIRST;
        }
        castleLavaTimer = 0;
    }
    texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
    texture->setting |= index;
}

// .text:0x000C3F70 size:0xF8 mapped:0x80703004
void bowserCastle_animateMorphingLava(StadiumObject* obj) {
    Actor* actor = obj->model->actor;
    struct DODisplayObj* dispObj;
    u32 i;
    u32 j;
    DisplayStateList* state;

    if (castleMorphingLavaTimer++ > CASTLE_LAVA_FRAME_TIME) {
        castleMorphingLavaTexIndex++;
        if (castleMorphingLavaTexIndex > CASTLE_TEX_LAVA_LAST) {
            castleMorphingLavaTexIndex = CASTLE_TEX_LAVA_FIRST;
        }
        castleMorphingLavaTimer = 0;
    }
    if (castleMorphingLavaTimer == 0) {
        for (i = 0; i < actor->totalBones; i++) {
            dispObj = actor->boneArray[i]->dispObj;
            if (dispObj != NULL) {
                state = dispObj->displayData->displayStateList;
                for (j = 0; j < dispObj->displayData->numStateEntries; j++) {
                    if (state->id == DISPLAY_STATE_TEXTURE) {
                        state->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
                        state->setting |= castleMorphingLavaTexIndex;
                    }
                    state++;
                }
            }
        }
    }
}

// .text:0x000C3E94 size:0xDC mapped:0x80702F28
void castleHitMarker_setScreenPos(Vec* p, int idx) {
    s16 sx;
    s16 sy;

    worldToScreen(p->x, p->y, p->z, &sx, &sy);
    UI_RECORD(castleHitMarkerScene, idx)->pos.x = sx;
    UI_RECORD(castleHitMarkerScene, idx)->pos.y = sy;
    UI_RECORD(castleHitMarkerScene, idx)->pos.z = 0.0f;
}

// .text:0x000C3C2C size:0x268 mapped:0x80702CC0
void castleHitMarker_update(void) {
    MenuScene* item = (MenuScene*)currentDrawingItem;
    int i;

    for (i = 0; i < CASTLE_HIT_MARKER_COUNT; i++) {
        switch (castleHitMarkerStates[i]) {
        case HIT_MARKER_QUEUED:
            castleHitMarker_setScreenPos(&castleHitMarkerPositions[i], i);
            UI_RECORD(item, i)->frame = 0;
            UI_RECORD(item, i)->flags |= UI_FLAG_VISIBLE;
            castleHitMarkerStates[i] = HIT_MARKER_PLAYING;
            break;
        case HIT_MARKER_PLAYING:
            castleHitMarker_setScreenPos(&castleHitMarkerPositions[i], i);
            if (castleHitMarker_isFinished(item, i)) {
                UI_RECORD(item, i)->flags &= ~UI_FLAG_VISIBLE;
                castleHitMarkerStates[i] = HIT_MARKER_OFF;
            }
            break;
        }
    }
    if (castleHitMarkersStopRequested != 0) {
        removeCurrentDrawingItem();
        removeGraphicsElementFromScene((DrawingSceneStruct*)castleHitMarkerScene);
        castleHitMarkersStopRequested = 0;
    }
}

// .text:0x000C3A38 size:0x1F4 mapped:0x80702ACC
void thwomp_screenShake(camera_803c639c_s* cam) {
    Vec offset;
    Mtx invView;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL || cam == NULL) {
        thwompScreenShakeTimeRemaining = 0;
        startScreenShake = FALSE;
        clearCameraShakeCallback();
        return;
    }
    if (startScreenShake) {
        thwompScreenShakeTimeRemaining = 60;
        startScreenShake = FALSE;
    }
    if (thwompScreenShakeTimeRemaining == 0) {
        return;
    }
    offset.x = (f32)(rand() % 20 - 10) / 17.0f;
    offset.y = (f32)(rand() % 20 - 10) / 17.0f;
    offset.z = 0.0f;
    PSMTXInverse(getCameraByMode(0)->view, invView);
    PSMTXMultVecSR(invView, &offset, &offset);
    cam->eye.x += offset.x;
    cam->eye.y += offset.y;
    cam->eye.z += offset.z;
    cam->target.x += offset.x;
    cam->target.y += offset.y;
    cam->target.z += offset.z;
    thwompScreenShakeTimeRemaining--;
}

// .text:0x000C39C8 size:0x70 mapped:0x80702A5C
void castleFlame_spawnAll(void) {
    u32 i;

    for (i = 0; i < CASTLE_FLAME_COUNT; i++) {
        HazardParticleGroup* handle = allocParticleEffect(castleFlame_update, PARTICLE_PRIORITY_DEFAULT, 0, 0x15, TRUE, 0);
        if (handle != NULL) {
            castleFlame_init(handle, i);
        }
    }
}

// .text:0x000C366C size:0x35C mapped:0x80702700
void castleFlame_init(HazardParticleGroup* handle, u8 idx) {
    s16 i = 0;
    HazardParticle* p = handle->particles;
    f32 ang;
    f32 alpha;

    handle->texture = castleTextures[0];
    handle->origin = castleFlamePositions[idx];
    handle->flameIndex = idx;
    alpha = 255.0f;

    for (; p != NULL; p = p->next) {
        ang = const_pi_or_180 * (f32)(rand() % 360);
        p->vel.x = 0.01 * cosf_kludge(ang);
        p->vel.z = 0.01 * sinf_kludge(ang);
        p->vel.y = 0.08f;
        p->delay = i;
        p->size = 0.5f;
        p->size = p->size + (f64)((u32)rand() % 2500) / 1000.0;
        p->sizeX = p->size;
        p->sizeY = 2.0 * p->size;
        p->growthRate = (f64)(rand() % 101) / 100.0;
        p->pos.x = handle->origin.x;
        p->pos.y = handle->origin.y;
        p->pos.z = handle->origin.z;
        p->colorR = castleFlameColor[0];
        p->colorG = castleFlameColor[1];
        p->colorB = castleFlameColor[2];
        p->alphaLevel = alpha;
        p->alpha = alpha;
        p->lifeSpan = p->life = rand() % 24 + 72;
        p->texIndex = CASTLE_TEX_FLAME;
        p->_4E = 0;
        i += 4;
    }
}

// .text:0x000C30F0 size:0x57C mapped:0x80702184
BOOL castleFlame_update(HazardParticleGroup* emitter) {
    HazardParticle* p = emitter->particles;

    if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B && g_GameLogic.gameStatus <= GAME_STATUS_MINIGAME_READY) {
        return FALSE;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
// Tests a width by height rectangle around pos against the view.
        if (!castleFlame_isOnScreen(emitter->origin, 4.0f, 4.0f)) {
            return FALSE;
        }
    }
    sortParticleGroupByDepth((struct ParticleGroup*)emitter);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);

    do {
        if (p->delay <= 0 && p->life != 0) {
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, emitter->texture);
            if (getCurrentDrawView() == 0) {
                castleFlame_updateParticle(p);
            }
        }
        p->delay -= (getCurrentDrawView() == 0);
        if (p->life == 0) {
            f32 ang = const_pi_or_180 * (f32)(rand() % 360);
            f32 alpha = 255.0f;

            p->vel.x = 0.01 * cosf_kludge(ang);
            p->vel.z = 0.01 * sinf_kludge(ang);
            p->vel.y = 0.08f;
            p->size = 0.5f;
            p->size = p->size + (f64)((u32)rand() % 2500) / 1000.0;
            p->sizeX = p->size;
            p->sizeY = 2.0 * p->size;
            p->growthRate = (f64)(rand() % 101) / 100.0;
            p->lifeSpan = p->life = rand() % 24 + 72;
            p->pos.x = emitter->origin.x;
            p->pos.y = emitter->origin.y;
            p->pos.z = emitter->origin.z;
            p->colorR = castleFlameColor[0];
            p->colorG = castleFlameColor[1];
            p->colorB = castleFlameColor[2];
            p->alphaLevel = alpha;
            p->alpha = alpha;
            p->life = p->lifeSpan;
            p->delay = 0;
        }
        p = p->next;
    } while (p != NULL);
    return FALSE;
}

// .text:0x000C2EDC size:0x214 mapped:0x80701F70
void castleFlame_updateParticle(HazardParticle* p) {
    p->sizeX += p->growthRate * (3.0 * p->size / p->lifeSpan);
    p->sizeY += p->growthRate * (2.0 * p->size / p->lifeSpan);
    p->alphaLevel += -255.0f / p->lifeSpan;
    if (p->alphaLevel < 0.0f) {
        p->alphaLevel = 0.0f;
    }
    p->alpha = (u8)p->alphaLevel;
    p->colorR = (u8)(castleFlameColor[0] * (p->alpha / 255.0));
    p->colorG = (u8)(castleFlameColor[1] * (p->alpha / 255.0));
    p->colorB = (u8)(castleFlameColor[2] * (p->alpha / 255.0));
    p->pos.x += p->vel.x;
    p->pos.y -= p->vel.y;
    p->pos.z += p->vel.z;
    p->life--;
}

// .text:0x000C2C80 size:0x25C mapped:0x80701D14
void castleFlame_respawnParticle(HazardParticle* p, HazardParticleGroup* flame) {
    f32 ang;
    f32 alpha;

    ang = const_pi_or_180 * (f32)(rand() % 360);
    p->vel.x = 0.01 * cosf_kludge(ang);
    p->vel.z = 0.01 * sinf_kludge(ang);
    p->vel.y = 0.08f;
    p->size = 0.5f;
    p->size = p->size + (f64)((u32)rand() % 2500) / 1000.0;
    p->sizeX = p->size;
    p->sizeY = 2.0 * p->size;
    p->growthRate = (f64)(rand() % 101) / 100.0;
    p->lifeSpan = p->life = rand() % 24 + 72;
    p->pos.x = flame->origin.x;
    p->pos.y = flame->origin.y;
    p->pos.z = flame->origin.z;
    p->colorR = castleFlameColor[0];
    p->colorG = castleFlameColor[1];
    p->colorB = castleFlameColor[2];
    alpha = 255.0f;
    p->alphaLevel = alpha;
    p->alpha = alpha;
    p->life = p->lifeSpan;
    p->delay = 0;
}

// .text:0x000C2AA0 size:0x1E0 mapped:0x80701B34
E(u8, BOOL) castleFlame_isOnScreen(Vec pos, f32 width, f32 height) {
    Vec out;
    Vec corners[4];
    camera_803c639c_s* camera;
    u32 i;
    u8 code;
    u8 combined = 0; // BUG: should start with every bit set. As it is, the off-screen tests below never pass.
    f32 left;
    f32 right;
    f32 bottom;
    f32 top;

    camera = getDrawCamera(getCurrentDrawView());
    PSMTXMultVec(camera->view, &pos, &pos);
    if (pos.z > -1.0f || pos.z < -512.0f) {
        return FALSE;
    }
    corners[0].z = corners[1].z = corners[2].z = corners[3].z = pos.z;
    left = pos.x - width / 2.0f;
    corners[0].x = corners[3].x = left;
    right = pos.x + width / 2.0f;
    corners[1].x = corners[2].x = right;
    bottom = pos.y - height / 2.0f;
    corners[0].y = corners[1].y = bottom;
    top = pos.y + height / 2.0f;
    corners[3].y = corners[2].y = top;
    for (i = 0; i < 4; i++) {
        PSMTX44MultVec(camera->proj, &corners[i], &out);
        code = out.x < -1.0f;
        code |= (out.x > 1.0f) << 1;
        code |= (out.y < -1.0f) << 2;
        code |= (out.y > 1.0f) << 3;
        if (code == 0) {
            return TRUE;
        }
        combined &= code;
    }
    if ((combined & 3U) == 1 || (combined & 3U) == 2) {
        return FALSE;
    }
    if ((combined & 0xCU) == 4 || (combined & 0xCU) == 8) {
        return FALSE;
    }
    return TRUE;
}

// .text:0x000C298C size:0x114 mapped:0x80701A20
// Scene task, never started: respawns the flames that were freed.
void castleFlame_keepSpawned(void) {
    CastleFlameScene* scene = (CastleFlameScene*)currentDrawingItem;
    u32 i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED || g_GameLogic.gameStatus >= GAME_STATUS_MINIGAME_POST_MENU) {
            if (g_Minigame.minigameInactiveInd != 0 && g_Minigame.retryInd == 0) {
                removeCurrentDrawingItem();
            }
        }
    } else {
        if (g_GameLogic.exitingToMenu != 0 || g_d_GameSettings.quitFromPause != 0) {
            removeCurrentDrawingItem();
        }
    }
    for (i = 0; i < CASTLE_FLAME_COUNT; i++) {
        HazardParticleGroup* handle = scene->flames[i];

        if (handle == NULL || handle->update == NULL) {
            scene->flames[i] = allocParticleEffect(castleFlame_update, PARTICLE_PRIORITY_DEFAULT, 0, 0x15, TRUE, 0);
            if (scene->flames[i] != NULL) {
                castleFlame_init(scene->flames[i], i);
            }
        }
    }
}

// .text:0x000C2974 size:0x18 mapped:0x80701A08
void bowserCastle_requestCleanup(void) {
    castleHitMarkersStopRequested = 1;
#if VERSION >= VERSION_JP // the demos have no task to stop
    castleFireballHitsStopRequested = 1;
#endif
}

// .text:0x000C2644 size:0x330 mapped:0x807016D8
// Strikes three times in every 30 seconds.
void castleLightning_updateTimer(void) {
    DrawingSceneStruct* item;

    if (g_d_GameSettings.minigamesEnabled && g_GameLogic.gameStatus >= GAME_STATUS_0x1B &&
        g_GameLogic.gameStatus <= GAME_STATUS_0x29) {
        return;
    }
#if VERSION >= VERSION_JP // in the demos the lightning goes on during the championship scene
    if (g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP) {
        castleLightningStopped = 1;
    }
#endif
    if (castleLightningStopped != 0) {
        removeCurrentDrawingItem();
        return;
    }
    item = currentDrawingItem;
    switch (item->state = (item->state + 1) % LIGHTNING_PERIOD) {
    case LIGHTNING_STRIKE_FRAME_1:
    case LIGHTNING_STRIKE_FRAME_2:
    case LIGHTNING_STRIKE_FRAME_3:
        item = insertSceneTask(castleLightning_updateFlash, 5);
        item->state = LIGHTNING_FLASH_FRAMES;
        castleLightning_strike();
        break;
    }
}

// .text:0x000C24A0 size:0x1A4 mapped:0x80701534
// Lights the characters and swaps the stadium's texture 2 for texture 3 while the flash fades.
void castleLightning_updateFlash(void) {
    StadiumModelFile* file;
    u8 brightness;
    Vec dir;

    currentDrawingItem->state--;
    if (currentDrawingItem->state == 0) {
        removeCurrentDrawingItem();
        unpackLightParams(inputParams[g_d_GameSettings.stadiumLightsRow].lights, sceneLights);
        file = (StadiumModelFile*)hugeAnimStruct.stadiumFileHeader;
        if (file != NULL) {
            STADIUM_TEXTURE(file, 2)->redirectIndex = CASTLE_FLASH_TEXTURE_NORMAL;
        }
    } else {
        if (currentDrawingItem->state < LIGHTNING_FADE_FRAMES) {
            brightness = currentDrawingItem->state * 0x80 / LIGHTNING_FADE_FRAMES;
        } else {
            brightness = 0x80;
        }
        unpackLightParams(castleLightningLight, sceneLights);
        file = (StadiumModelFile*)hugeAnimStruct.stadiumFileHeader;
        if (file != NULL) {
            STADIUM_TEXTURE(file, 2)->redirectIndex = CASTLE_FLASH_TEXTURE_LIT;
        }
        screenBlurState.flags = UI_BLUR_CAPTURE_ONCE | UI_BLUR_HALF_RES | UI_BLUR_TINT;
        screenBlurState.scale = 1.0f;
        screenBlurState.textureHeight = GAME_SCREEN_HEIGHT;
        screenBlurState.alpha = brightness;
        screenBlurState.repeat = (u8)castleLightningBlurRepeat;
        screenBlurState.textMode = 1;
    }
    dir.x = -sceneLights[0].pos.x;
    dir.y = -sceneLights[0].pos.y;
    dir.z = -sceneLights[0].pos.z;
    PSVECNormalize(&dir, &dir);
    setShadowLightDir(0, dir);
}

// .text:0x000C23E0 size:0xC0 mapped:0x80701474
// Not called.
void bowserCastle_drawShadows(void) {
    StadiumObject* obj;
    s32 i;

    setShadowModelCallback(drawShadowedObjectModel);
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        obj = &stadiumObjectCollision.objects[i];

        setShadowedObject((s32)obj);
        if (i >= 1 && i < 11) {
            if (obj->isVisible && obj->model != NULL) {
                obj->model->actor->drawFlags = obj->nodeDrawFlags | STADIUM_DRAW_SHADOW_VISIBLE | STADIUM_DRAW_CASTS_SHADOW;
                drawModelShadow((StadiumModel*)obj->model);
            }
        }
    }
}

// .text:0x000C2310 size:0xD0 mapped:0x807013A4
// Not used. Draws model with castleShadowObject's matrix, which nothing sets (compare drawShadowedObjectModel).
void bowserCastle_drawModelShadow(StadiumModel* model, Mtx m) {
    Mtx world;
    Mtx local;
    Actor* actor;
    sBone* bone;

    CTRLBuildMatrix((Control*)castleShadowObject, local);
    PSMTXConcat(m, local, world);
    actor = ((ActorObjectEntry*)model)->actor;
    bone = (sBone*)actor->drawPriorityList.Head;
    if (actor->skinObject != NULL) {
        if (actor->skHeader != NULL) {
            drawDisplayObjectFlat(actor->skinObject, world, 1);
        } else {
            DOVARenderSkin(actor->skinObject, world, actor->skinMtxArray, actor->skinInvTransposeMtxArray, 0,
                           NULL);
        }
    }
    for (; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
        if (bone->dispObj != NULL) {
            DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            drawDisplayObjectFlat(bone->dispObj, world, 0);
        }
    }
}

// .text:0x000C2244 size:0xCC mapped:0x807012D8
void castleLightning_queueDraw(void) {
    DrawingSceneStruct* item = currentDrawingItem;

    if (castleLightningStopped != 0) {
#if VERSION >= VERSION_JP // the demos leave the pointer to the removed item
        castleLightning = NULL;
#endif
        removeCurrentDrawingItem();
        return;
    }
    if (((CastleLightning*)item)->alpha != 0) {
        addDrawCallback(1, (DrawCallbackNode*)&castleLightningDraws[drawBufferIndex]);
        PSMTXCopy(getCameraByMode(0)->view, castleLightningDraws[drawBufferIndex].mtx);
        castleLightningDraws[drawBufferIndex].item = item;
    }
}

// .text:0x000C1C18 size:0x62C mapped:0x80700CAC
void castleLightning_draw(CastleLightningDraw* slot) {
    Vec pos;
    Mtx m = {
        { 1.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f },
    };
    CastleLightning* scene = (CastleLightning*)slot->item;
    s32 i;
    s32 alpha;
    s32 color;
    f32 dx;
    f32 dy;
    f32 halfWidth;
    f32 height;
    f32 size;

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    for (i = 0; i <= 2; i++) {
        SetDisplayStateTexture(&castleLightningTextures[i], i, i);
    }
    color = (s32)(scene->alpha * castleLightningGlowAlpha) | 0xFFFFFF00;
    PSMTXMultVec(slot->mtx, &scene->pos, &pos);
    halfWidth = 512.0f * ((100.0f + scene->glowScale) / 100.0f) * -pos.z / 1280.0f / 2.0f;
    height = 256.0f * ((100.0f + scene->glowScale) / 100.0f) * -pos.z / 1280.0f;
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(pos.x - halfWidth, pos.y - 0.25f * height, pos.z);
    GXColor1u32(color);
    GXTexCoord2u16(0, 0);
    GXPosition3f32(pos.x - halfWidth, pos.y + 0.75f * height, pos.z);
    GXColor1u32(color);
    GXTexCoord2u16(0, 1);
    GXPosition3f32(pos.x + halfWidth, pos.y + 0.75f * height, pos.z);
    GXColor1u32(color);
    GXTexCoord2u16(1, 1);
    GXPosition3f32(pos.x + halfWidth, pos.y - 0.25f * height, pos.z);
    GXColor1u32(color);
    GXTexCoord2u16(1, 0);
    GXEnd();
    size = 256.0f * -pos.z / 1280.0f;
    color = scene->alpha | 0xFFFFFF00;
    for (i = scene->firstBolt; i < CASTLE_LIGHTNING_BOLT_COUNT; i++) {
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, scene->boltTexture[i], GX_COLOR0A0);
        SetDisplayStateTexture(&castleLightningTextures[scene->boltTexture[i]], 0, 0);
        dx = (100.0f + scene->boltScale[i]) / 100.0f * size * cos(0.0000958738f * scene->boltAngle[i]);
        dy = (100.0f + scene->boltScale[i]) / 100.0f * size * sin(0.0000958738f * scene->boltAngle[i]);
        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        GXPosition3f32(pos.x, pos.y, pos.z);
        GXColor1u32(color);
        GXTexCoord2u16(0, 0);
        GXPosition3f32(pos.x - dy, pos.y + dx, pos.z);
        GXColor1u32(color);
        GXTexCoord2u16(0, 1);
        GXPosition3f32(pos.x + dx - dy, pos.y + dx + dy, pos.z);
        GXColor1u32(color);
        GXTexCoord2u16(1, 1);
        GXPosition3f32(pos.x + dx, pos.y + dy, pos.z);
        GXColor1u32(color);
        GXTexCoord2u16(1, 0);
        GXEnd();
        pos.x += (dx - dy) / 2.0f;
        pos.y += (dx + dy) / 2.0f;
    }
    scene->firstBolt -= scene->firstBolt != 0;
    alpha = scene->alpha - (scene->firstBolt == 0) * 42;
    alpha *= alpha > 0;
    scene->alpha = alpha;
}

// .text:0x000C19C8 size:0x250 mapped:0x80700A5C
// Starts the glow and two bolts at one of three places behind the castle.
void castleLightning_strike(void) {
    int i;

    if (castleLightning == NULL) {
        castleLightning = (CastleLightning*)insertSceneTask(castleLightning_queueDraw, 5);
    }
    if (currentDrawingItem->state != LIGHTNING_STRIKE_FRAME_2) {
        playStadiumSoundAtRandomAngle(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + CASTLE_SOUND_LIGHTNING_STRIKE, 8);
    }
    castleLightning->alpha = 0xFF;
    castleLightning->firstBolt = CASTLE_LIGHTNING_BOLT_COUNT;

    i = rand() % 3;
    castleLightning->pos.x = (f32)castleLightningPositions[i].x;
    castleLightning->pos.y = (f32)castleLightningPositions[i].y;
    castleLightning->pos.z = (f32)castleLightningPositions[i].z;

    castleLightning->glowScale = 10 - (rand() % 20);

    i = CASTLE_LIGHTNING_BOLT_COUNT;
    while (i-- != 0) {
#ifdef __MWERKS__ // calls the rand() on the right first
        castleLightning->boltAngle[i] =
            rand() * (((0x1FFF - rand() * 0x3FFF / 0x7FFF) >> (1 - i)) + 0x1FFF) / 0x7FFF;
#else
        s32 range = ((0x1FFF - rand() * 0x3FFF / 0x7FFF) >> (1 - i)) + 0x1FFF;
        castleLightning->boltAngle[i] = rand() * range / 0x7FFF;
#endif
        castleLightning->boltScale[i] =
            castleLightning->glowScale + 2 - (rand() % 2);
        castleLightning->boltTexture[i] = (rand() % 2) + 1;
    }
}

// .text:0x000C1974 size:0x54 mapped:0x80700A08
void castleLightning_start(int textures) {
    DrawingSceneStruct* item = insertSceneTask(castleLightning_updateTimer, 4);
    item->state = 0;
    castleLightningTextures = (TextureBody*)(textures + 4) + CASTLE_TEX_LIGHTNING_GLOW;
    castleLightningStopped = 0;
}

// .text:0x000C1964 size:0x10 mapped:0x807009F8
void castleLightning_stop(void) {
    castleLightningStopped = 1;
}
