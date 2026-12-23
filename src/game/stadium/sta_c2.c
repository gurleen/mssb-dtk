#define SQRT2_LINKAGE static
#include "game/stadium/sta_c2.h"
#include "main/system/merge_sort.h"
#define REP_HEADER_DATA_FN getRepHeaderData_staC2
#include "header_rep_data.h"
#include "game/stadium/stadium_framework.h"
#include "game/ball/ball_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/minigame/chain_chomp_sprint.h"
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
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "HugeAnimStruct.h"
#include "game/stadium/stadium_hazards.h"


// The bone of the tornado model that carries its spin.
#define PALACE_NADO_SPIN_BONE(model) ((model)->actor->boneArray[3])

// Textures of the stadium's props.
#define PALACE_TEX_CHOMP_EYE_OPEN 2
#define PALACE_TEX_CHOMP_EYE_CLOSED 3
#define PALACE_TEX_SAND_PUFF 9
#define PALACE_TEX_FLAME 0x15

#define PALACE_FLAME_COUNT 4

// The most placements each table loads. Every table has one more slot, for the PALACE_OBJ_END that ends it.
#define PALACE_CHOMP_MAX 2
#define PALACE_TORNADO_MAX 5
#define PALACE_TREE_MAX 10
#define PALACE_SAND_STAR_MAX 10
#define PALACE_DUST_MAX 10
// Each chomp has three Zzz models.
#define PALACE_ZZZ_PER_CHOMP 3
// Links between the eight points of a chain.
#define PALACE_CHAIN_SEGMENTS 7
// Objects in one stadium.
#define PALACE_OBJECT_COUNT 67
// Bounding box groups.
#define PALACE_BOX_GROUP_COUNT 5
#define PALACE_NADO_BOX_GROUP_COUNT 3

#if VERSION >= VERSION_EU
static u32 unusedPalaceTextures[11];
#else
static u32 palaceTextures[12];
#endif
static StadiumLink chompChainLinksLeft[PALACE_CHAIN_SEGMENTS + 1];
static StadiumLink chompChainLinksRight[PALACE_CHAIN_SEGMENTS + 1];
static StadiumLink ccsChompChainLinks[4];
static ChainChompPhysicsParams chainChompPhysicsParams;
#if VERSION < VERSION_EU
static MenuScene* palaceHitMarkerScene;
static u8 palaceHitMarkerStates[12];
static Vec palaceHitMarkerPositions[10];
static u8 palaceHitMarkersStopRequested;
#endif
static MorphEffect chompMorphs[2];
static MorphEffect palaceDustMorphs[10];
static MorphEffect sandStarMorphs[10];
static f32 palaceNadoCarryAngle;
static u8 palaceChompCount;
static u8 palaceFirstChomp;
static u8 palaceNadoCount;
static u8 palaceFirstNado;
static u8 palaceNadoRingCount;
static u8 palaceFirstNadoRing;
static u8 palaceNadoSandCount;
static u8 palaceFirstNadoSand;
static u8 palaceUnusedHazardCount;
static u8 palaceFirstUnusedHazard;
static u8 palaceSandStarCount;
static u8 palaceFirstSandStar;
static u8 pad_A021;
static u8 palaceSingleBoxObject;
#if VERSION >= VERSION_EU
static MenuScene* palaceHitMarkerScene;
static u8 palaceHitMarkerStates[12];
static Vec palaceHitMarkerPositions[10];
static u8 palaceHitMarkersStopRequested;
static u32 palaceTextures[1];
#endif
static const u8* palaceFlameColor;
static u8 lbl_3_bss_A018;

typedef struct _PalaceSandStarPlacement {
    /*0x00*/ Vec pos;
    /*0x0C*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x0D*/ u8 _0D;
    /*0x0E*/ u8 group;
    /*0x0F*/ u8 _0F;
} PalaceSandStarPlacement;

typedef struct _PalaceUnusedHazardPlacement {
    /*0x00*/ Vec pos;
    /*0x0C*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x0D*/ u8 _0D;
    /*0x0E*/ u8 group;
    /*0x0F*/ u8 _0F;
    /*0x10*/ f32 _10[3];
} PalaceUnusedHazardPlacement; // size: 0x1C

typedef struct _PalaceTreePlacement {
    /*0x00*/ Vec pos;
    /*0x0C*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x0D*/ u8 _0D[3];
    /*0x10*/ Vec scale;
    /*0x1C*/ f32 rotY;
} PalaceTreePlacement; // size: 0x20

// What each file of the stadium's archive holds. The European release puts the table first in .data.
#define PALACE_FILE_TYPES \
    {                                                                                                              \
        STADIUM_FILE_TEXTURES, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL_ANIM,                    \
        STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL_ANIM,   \
        STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL, STADIUM_FILE_COLLISION,    \
        STADIUM_FILE_COLLISION, STADIUM_FILE_MORPH, STADIUM_FILE_MORPH, STADIUM_FILE_MORPH_TRACKS,                 \
        STADIUM_FILE_MORPH, STADIUM_FILE_MORPH_TRACKS, STADIUM_FILE_MORPH, STADIUM_FILE_MORPH, STADIUM_FILE_MORPH, \
        STADIUM_FILE_MORPH_TRACKS, STADIUM_FILE_OTHER, STADIUM_FILE_OTHER,                                         \
    }
#if VERSION >= VERSION_EU
static u8 palaceFileTypes[26] = PALACE_FILE_TYPES;
#endif
static SND_VOICEID tornadoVoice = -1;
static int activeStadiumEmitterID = -1;

static PalaceChompPlacement chompPlacementConfig[PALACE_CHOMP_MAX + 1] = {
    {{55.0f, 0.0f, 40.0f}, PALACE_OBJ_CHOMP, {1, 1, 0}, {0.0f, 180.0f, 0.0f}, {0.0f, 180.0f, 0.0f}, {160.0f, 120.0f}, 1, {0, 0, 0}},
    {{-55.0f, 0.0f, 40.0f}, PALACE_OBJ_CHOMP, {1, 2, 0}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {290.0f, 100.0f}, 0, {0, 0, 0}},
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_END, {0, 0, 0}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, 0, {0, 0, 0}},
};

static PalaceTornadoPlacement TornadoPlacementConfig[PALACE_TORNADO_MAX + 1] = {
    {{28.5f, 7.0f, 37.5f}, PALACE_OBJ_NADO, 1, 1, 0, 30.0f, {1.0f, 1.0f, 1.0f}, -60.0f, 45.0f, 60.0f, 10.0f, 4.0f},
    {{-28.5f, 7.0f, 37.5f}, PALACE_OBJ_NADO, 1, 3, 0, 330.0f, {1.0f, 1.0f, 1.0f}, -60.0f, -10.0f, 60.0f, -45.0f, 4.0f},
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_END, 0, 0, 0, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
};

PalaceUnusedHazardPlacement palaceUnusedHazardPlacements[11] = {
    {{0.0f, -5.0f, 40.0f}, PALACE_OBJ_UNUSED_HAZARD, 1, 1, 0, {10.0f, 0.0f, 360.0f}},
    {{20.0f, -5.0f, 40.0f}, PALACE_OBJ_UNUSED_HAZARD, 1, 2, 0, {10.0f, 0.0f, 360.0f}},
    {{-20.0f, -5.0f, 40.0f}, PALACE_OBJ_UNUSED_HAZARD, 1, 3, 0, {10.0f, 0.0f, 360.0f}},
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_END, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0, {0.0f, 0.0f, 0.0f}},
};

static PalaceTreePlacement palaceTreePlacements[PALACE_TREE_MAX + 1] = {
    {{37.400001525878906f, 0.0f, 8.0f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 1.0f, 1.0f}, -35.0f},
    {{22.5f, 0.0f, -7.300000190734863f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 1.0f, 1.0f}, -25.0f},
    {{-22.5f, 0.0f, -7.300000190734863f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 1.0f, 1.0f}, 20.0f},
    {{-37.400001525878906f, 0.0f, 8.0f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 1.0f, 1.0f}, 0.0f},
    {{-43.34000015258789f, -3.5999999046325684f, 87.7969970703125f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 0.8500000238418579f, 1.0f}, -25.0f},
    {{-32.05500030517578f, -3.5999999046325684f, 101.77100372314453f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 0.800000011920929f, 1.0f}, -15.0f},
    {{31.884000778198242f, -3.5999999046325684f, 101.24600219726562f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 0.800000011920929f, 1.0f}, 20.0f},
    {{43.625999450683594f, -3.5999999046325684f, 87.91500091552734f}, PALACE_OBJ_TREE, {1, 1, 0}, {1.0f, 0.8799999952316284f, 1.0f}, 25.0f},
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_END, {0, 0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f},
    {{0.0f, 0.0f, 0.0f}, 0, {0, 0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f},
    {{0.0f, 0.0f, 0.0f}, 0, {0, 0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f},
};

static PalaceSandStarPlacement sandStarPlacementConfig[PALACE_SAND_STAR_MAX + 1] = {
    {{0.0f, 0.15000000596046448f, 60.0f}, PALACE_OBJ_SAND_STAR, 1, 1, 0},
    {{20.0f, 0.15000000596046448f, 60.0f}, PALACE_OBJ_SAND_STAR, 1, 2, 0},
    {{-20.0f, 0.15000000596046448f, 60.0f}, PALACE_OBJ_SAND_STAR, 1, 3, 0},
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_END, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
};

static PalaceSandStarPlacement palaceDustPlacements[PALACE_DUST_MAX + 1] = {
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_DUST, 1, 1, 0},
    {{0.0f, 0.0f, 0.0f}, PALACE_OBJ_END, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
    {{0.0f, 0.0f, 0.0f}, 0, 0, 0, 0},
};

PalaceChompPlacement lbl_3_data_18890 = {
    {0.0f, 0.0f, 10.0f}, 0, {1, 1, 0}, {0.0f, -90.0f, 0.0f}, {30.0f, -120.0f, 0.0f}, {0.0f, 360.0f}, 0,
};

#if VERSION < VERSION_EU
static u8 palaceFileTypes[26] = PALACE_FILE_TYPES;
#endif

f32 chompChainLinkWeight = 0.1f;


typedef struct _PalaceTreeObj {
    /*0x00*/ u8 _00[0xA0];
    /*0xA0*/ s32 phase; // set but not used
} PalaceTreeObj;

typedef struct _PalaceUnusedHazardObj {
    /*0x00*/ u8 _00[0x78];
    /*0x78*/ TriangleGroup* triangles;
    /*0x7C*/ u8 _7C[0x9C - 0x7C];
    /*0x9C*/ u8 index;
    /*0x9D*/ u8 _9D[0xAC - 0x9D];
    /*0xAC*/ f32 radius;
} PalaceUnusedHazardObj;

#if VERSION < VERSION_EU // the European release has these after the chomps' positions
static const u8 palaceFlameGlowColor[4] = {0x80, 0x20, 0x00, 0x00};
static const u8 palaceFlameShadeColor[4] = {'F', 'F', 'F', 0};
static const Vec palaceFlamePositions[4] = {
    {-49.05f, -42.19f, 131.5f}, {49.05f, -42.19f, 131.5f}, {73.5f, -42.19f, 108.5f}, {-73.5f, -42.19f, 108.5f}};
#endif
static const Vec chompRightHomePos = {60.0f, 0.0f, 40.0f};
static const Vec chompLeftHomePos = {-60.0f, 0.0f, 40.0f};
static const Vec chompChainAttachOffset = {-4.5f, 0.0f, 0.0f};
#if VERSION >= VERSION_EU
static const u8 palaceFlameGlowColor[4] = {0x80, 0x20, 0x00, 0x00};
static const u8 palaceFlameShadeColor[4] = {'F', 'F', 'F', 0};
static const Vec palaceFlamePositions[4] = {
    {-49.05f, -42.19f, 131.5f}, {49.05f, -42.19f, 131.5f}, {73.5f, -42.19f, 108.5f}, {-73.5f, -42.19f, 108.5f}};
#endif
static const Vec palaceUnusedDirections[2] = {{1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};

void palaceNado_setPosition(PalaceNadoObj* obj, f32 x, f32 y, f32 z, f32 restYaw, f32 yaw);

// .text:0x000D67CC size:0x2244 mapped:0x80715860
void loadWarioPalace(void** files) {
    Mtx m;
    Vec v;
    StadiumObject* o;
    PalaceTornadoPlacement* tornadoCfg;
    PalaceChompPlacement* chompCfg;
    PalaceTreePlacement* treeCfg;
    PalaceSandStarPlacement* starCfg;
    PalaceSandStarPlacement* dustCfg;
    u32 j;
    StadiumLink* chain;
    MorphEffect* effect;
    u32* ids;
    u32 objCount;
    u32 idx;
    u32 chompCount;
    u32 tornadoCount;
    u32 treeCount;
    u32 starCount;
    u32 dustCount;
    u32 propCount;
    u32 zzzCount;
    u32 i;
    u32 k;
    u32 firstChompActor;
    u32 firstZzzActor;
    u32 linkActor;
    u32 firstNadoActor;
    u32 ringActor;
    u32 nadoSandActor;
    u32 firstTreeActor;
    u32 firstStarActor;
    u32 firstDustActor;
    StadiumObject* entry;
    StadiumObject* chompObj;
    PalaceChainLinkObj* chainLink;
    PalaceNadoObj* nado;
    PalaceChompObj* chomp;
    f32 rot;
    u8 done;

    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    done = FALSE;
    objCount = 0;
    ids = stadiumObjectCollision.fileEntryIndices = _OSAllocFromHeap(4, sizeof(palaceFileTypes) * sizeof(u32));
    processStadiumFileObjects(palaceFileTypes, sizeof(palaceFileTypes), (u8*)files, ids);
    palaceTextures[0] = (u32)files[0];
    tornadoVoice = -1;
    activeStadiumEmitterID = -1;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        ccs_loadPalaceObjects(files, ids);
        return;
    }

    starCount = 0;
    dustCount = 0;
    treeCount = 0;
    tornadoCount = 0;
    chompCount = 0;
    idx = 0;
    chompCfg = chompPlacementConfig;
    for (; chompCount < PALACE_CHOMP_MAX; chompCount++) {
        if (chompCfg[chompCount].type == PALACE_OBJ_END) {
            break;
        }
    }
    tornadoCfg = TornadoPlacementConfig;
    zzzCount = chompCount * PALACE_ZZZ_PER_CHOMP;
    propCount = chompCount + zzzCount;
    propCount += 1;
    for (; tornadoCount < PALACE_TORNADO_MAX; tornadoCount++) {
        if (tornadoCfg[tornadoCount].type == PALACE_OBJ_END) {
            break;
        }
    }
    propCount += tornadoCount;
    propCount += 3;
    treeCfg = palaceTreePlacements;
    for (; treeCount < PALACE_TREE_MAX; treeCount++) {
        if (treeCfg[treeCount].type == PALACE_OBJ_END) {
            break;
        }
    }
    propCount += treeCount;
    starCfg = sandStarPlacementConfig;
    for (; starCount < PALACE_SAND_STAR_MAX; starCount++) {
        if (starCfg[starCount].type == PALACE_OBJ_END) {
            break;
        }
    }
    propCount += starCount;
    dustCfg = palaceDustPlacements;
    for (; dustCount < PALACE_DUST_MAX; dustCount++) {
        if (dustCfg[dustCount].type == PALACE_OBJ_END) {
            break;
        }
    }
    propCount += dustCount;
    stadiumObjectCollision.propCount = propCount;
    hugeAnimStruct.actorTables[3] = ActorObjectInitTable(propCount);

    for (i = 0; i < chompCount; idx++, i++) {
        firstChompActor = 0;
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[i + 1]], 0, 0);
    }
    firstZzzActor = idx;
    for (j = 0; j < zzzCount; idx++, j++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[3]], 0, 0);
        actorSetAnimBank(&hugeAnimStruct.actorTables[3]->entries[idx], (u32)files[ids[3] + 2]);
    }
    linkActor = idx;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[4]], 0, 0);
    idx++;
    firstNadoActor = idx;
    for (i = 0; i < tornadoCount; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[5]], 0, 0);
    }
    ringActor = idx;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[6]], 0, 0);
    idx++;
    nadoSandActor = idx;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[7]], 0, 0);
    idx++;
    firstTreeActor = idx;
    for (i = 0; i < treeCount; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[8]], 0, 0);
        actorSetAnimBank(&hugeAnimStruct.actorTables[3]->entries[idx], (u32)files[ids[8] + 2]);
    }
    firstStarActor = idx;
    for (i = 0; i < starCount; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[i + 9]], 0, 0);
    }
    firstDustActor = idx;
    for (i = 0; i < dustCount; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[12]], 0, 0);
    }
    for (i = 0; i < propCount; i++) {
        storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }

    if (files[ids[15]] != NULL && files[ids[16]] != NULL && files[ids[17]] != NULL) {
        relocateMorphFile(files[ids[15]]);
        relocateMorphFile(files[ids[16]]);
        for (i = 0; i < chompCount; i++) {
            bindMorphTracksToActor(files[ids[i + 15]], &hugeAnimStruct.actorTables[3]->entries[firstChompActor + i]);
        }
        for (i = 0; i < chompCount; i++) {
            effect = &chompMorphs[i];
            if (i == 0) {
                effect->header = files[ids[17]];
                bindMorphFile(files[ids[15]], effect);
            } else {
                memcpy(effect, &chompMorphs[i - 1], sizeof(MorphEffect));
                effect->file = files[ids[i + 15]];
            }
            selectMorphTrack(effect, 0, 1);
        }
    }
    if (files[ids[18]] != NULL && files[ids[19]] != NULL) {
        relocateMorphFile(files[ids[18]]);
        for (i = 0; i < dustCount; i++) {
            bindMorphTracksToActor(files[ids[i + 18]], &hugeAnimStruct.actorTables[3]->entries[firstDustActor + i]);
        }
        for (i = 0; i < dustCount; i++) {
            effect = &palaceDustMorphs[i];
            if (i == 0) {
                effect->header = files[ids[19]];
                bindMorphFile(files[ids[18]], effect);
            } else {
                memcpy(effect, &palaceDustMorphs[i - 1], sizeof(MorphEffect));
                effect->file = files[ids[i + 18]];
            }
            selectMorphTrack(effect, 0, 0);
        }
    }
    if (files[ids[20]] != NULL && files[ids[21]] != NULL && files[ids[22]] != NULL && files[ids[23]] != NULL) {
        relocateMorphFile(files[ids[20]]);
        relocateMorphFile(files[ids[21]]);
        relocateMorphFile(files[ids[22]]);
        for (i = 0; i < starCount; i++) {
            bindMorphTracksToActor(files[ids[i + 20]], &hugeAnimStruct.actorTables[3]->entries[firstStarActor + i]);
        }
        for (i = 0; i < starCount; i++) {
            effect = &sandStarMorphs[i];
            if (i == 0) {
                effect->header = files[ids[23]];
                bindMorphFile(files[ids[20]], effect);
            } else {
                memcpy(effect, &sandStarMorphs[i - 1], sizeof(MorphEffect));
                effect->file = files[ids[i + 20]];
            }
            selectMorphTrack(effect, 0, 0);
        }
    }
    registerUIContainer(files[ids[25]], files[ids[24]], 5);
    palaceHitMarkerScene = (MenuScene*)insertSceneTask(palaceHitMarker_update, 2);
    addGraphicsElementToScene((DrawingSceneStruct*)palaceHitMarkerScene, warioPalaceRecords);
    chainChomp_initChains();

    stadiumObjectCollision.objectCount = PALACE_OBJECT_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(32, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.objects, 0, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(32, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
    memset(stadiumObjectCollision.savedObjects, 0, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
    o = stadiumObjectCollision.objects;
    entry = o;
    palaceFirstChomp = 0;
    idx = 0;
    for (i = 0; i < PALACE_CHOMP_MAX; chompCfg++, i++) {
        if (chompCfg->type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            for (k = i; k < PALACE_CHOMP_MAX; k++) {
                chompPlacementConfig[k].type = PALACE_OBJ_END;
            }
            break;
        }
        chomp = (PalaceChompObj*)entry;
        chomp->type = chompCfg->type;
        if (chompCfg->isRightSide == FALSE) {
            chomp->homePos = (Vec*)&chompLeftHomePos;
        } else {
            chomp->homePos = (Vec*)&chompRightHomePos;
        }
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstChompActor + i];
        o->triangles = files[ids[13]];
        o->update = chomp_update;
        o->onHit = chomp_ballHit;
        o->hasCollision = 1;
        o->fadeByDepth = TRUE;
        chomp->index = i;
        o->alpha = 0xFF;
        o->preDraw = (StadiumObjectCallback)chomp_setEyeTexture;
        o->effect = (MorphEffect*)&chompMorphs[i];
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        if (chompCfg->isRightSide == FALSE) {
            chomp->links = chompChainLinksLeft;
        } else {
            chomp->links = chompChainLinksRight;
        }
        chomp_resetForInning(chomp);
        entry = ++o;
        palaceChompCount++;
        objCount++;
        idx++;
    }

    done = FALSE;
    for (i = 0; i < PALACE_CHOMP_MAX * PALACE_ZZZ_PER_CHOMP; i++) {
        if (chompPlacementConfig[i / PALACE_ZZZ_PER_CHOMP].type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            break;
        }
        chompObj = &stadiumObjectCollision.objects[i / PALACE_ZZZ_PER_CHOMP];
        rot = -chompPlacementConfig[i / PALACE_ZZZ_PER_CHOMP].sleepRotation.y;
        entry->type = PALACE_OBJ_ZZZ;
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstZzzActor + i];
        o->triangles = NULL;
        o->update = (StadiumObjectCallback)chompZzz_update;
        o->onHit = NULL;
        o->isVisible = FALSE;
        o->hasCollision = 0;
        ((PalaceZzzObj*)entry)->speed = o->model->speed;
        o->fadeByDepth = FALSE;
        ((Control*)o)->type = 0;
        PSMTXRotRad(m, 'Y', 0.017453292f * rot);
        v.x = 4.5f;
        v.y = 9.0f;
        v.z = 0.0f;
        PSMTXMultVec(m, &v, &v);
        CTRLSetTranslation((Control*)o, v.x + chompPlacementConfig[i / PALACE_ZZZ_PER_CHOMP].position.x,
                           chompPlacementConfig[i / PALACE_ZZZ_PER_CHOMP].position.y - v.y, v.z + chompPlacementConfig[i / PALACE_ZZZ_PER_CHOMP].position.z);
        CTRLSetScale((Control*)o, 0.75f, 0.75f, 0.75f);
        o->alpha = 0xFF;
        o->preDraw = chompZzz_faceCamera;
        o->effect = NULL;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        ((PalaceZzzObj*)entry)->chompState = &((PalaceChompObj*)chompObj)->state;
        entry->index = i;
        ((PalaceZzzObj*)entry)->delay = i % PALACE_ZZZ_PER_CHOMP * 30;
        ((PalaceZzzObj*)entry)->_AD = 0;
        objCount++;
        idx++;
        entry = ++o;
    }

    for (i = 0; i < 2 * PALACE_CHAIN_SEGMENTS; i++) {
        chainLink = (PalaceChainLinkObj*)entry;
        chain = chompChainLinksRight;
        if (i / PALACE_CHAIN_SEGMENTS == 0) {
            chain = chompChainLinksLeft;
        }
        chainLink->from = &chain[i % PALACE_CHAIN_SEGMENTS];
        chainLink->to = &chain[i % PALACE_CHAIN_SEGMENTS + 1];
        chainLink->type = PALACE_OBJ_CHAIN_LINK;
        o->model = &hugeAnimStruct.actorTables[3]->entries[linkActor];
        if (linkActor != idx) {
            idx++;
        }
        o->triangles = NULL;
        o->update = (StadiumObjectCallback)chainChomp_updateLink;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = 0;
        o->fadeByDepth = TRUE;
        chainChomp_orientLink(chainLink);
        PSVECAdd(&chainLink->to->pos, &chainLink->from->pos, &chainLink->pos);
        PSVECScale(&chainLink->pos, 0.5f, &chainLink->pos);
        CTRLSetTranslation((Control*)o, chainLink->pos.x, -chainLink->pos.y, chainLink->pos.z);
        CTRLSetScale((Control*)o, 0.75f, 0.75f, 0.75f);
        o->alpha = 0xFF;
        o->preDraw = chainChomp_preDrawLink;
        o->effect = NULL;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        objCount++;
        entry = ++o;
        chainLink->index = i;
    }

    done = FALSE;
    palaceFirstNado = objCount;
    for (i = 0; i < PALACE_TORNADO_MAX; i++, tornadoCfg++) {
        if (tornadoCfg->type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            for (k = i; k < PALACE_TORNADO_MAX + 1; k++) {
                // BUG: means [k]. Harmless, as entry i is the end marker already.
                TornadoPlacementConfig[i].type = PALACE_OBJ_END;
            }
            break;
        }
        nado = (PalaceNadoObj*)entry;
        nado->type = tornadoCfg->type;
        nado->index = i;
        nado->objIndex = objCount;
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstNadoActor + i];
        o->triangles = NULL;
        o->update = palaceNado_update;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = o->isVisible && o->triangles != NULL;
        CTRLGetQuat(&PALACE_NADO_SPIN_BONE(nado->model)->orientationCtrl,
                    &nado->quat.x, &nado->quat.y, &nado->quat.z, &nado->quat.w);
        palaceNado_reset(nado);
        o->fadeByDepth = TRUE;
        o->alpha = 0xFF;
        o->effect = NULL;
        o->preDraw = palaceNado_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        o->shadowEnabled = 1;
        entry = ++o;
        objCount++;
        palaceNadoCount++;
    }

    palaceFirstNadoRing = objCount;
    for (i = 0; i < palaceNadoCount; i++) {
        entry->type = PALACE_OBJ_NADO_RING;
        entry->index = i;
        ((PalaceNadoRingObj*)entry)->nado = (PalaceNadoObj*)&stadiumObjectCollision.objects[palaceFirstNado + i];
        ((PalaceNadoRingObj*)entry)->objIndex = objCount;
        ((PalaceNadoRingObj*)entry)->radius = 1.0f;
        o->model = &hugeAnimStruct.actorTables[3]->entries[ringActor];
        o->triangles = NULL;
        o->update = palaceNadoRing_update;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = o->isVisible && o->triangles != NULL;
        ((Control*)o)->type = 0;
        CTRLSetTranslation((Control*)o, ((PalaceNadoRingObj*)entry)->nado->pos.x, 0.0f,
                           ((PalaceNadoRingObj*)entry)->nado->pos.z);
        ((PalaceNadoRingObj*)entry)->basePos = ((PalaceNadoRingObj*)entry)->nado->pos;
        ((PalaceNadoRingObj*)entry)->basePos.y = 0.0f;
        o->fadeByDepth = ((StadiumObject*)((PalaceNadoRingObj*)entry)->nado)->fadeByDepth;
        o->alpha = 0xFF;
        o->effect = NULL;
        o->preDraw = palaceNadoRing_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = ((StadiumObject*)((PalaceNadoRingObj*)entry)->nado)->drawPass;
        entry = ++o;
        palaceNadoRingCount++;
        objCount++;
    }

    palaceFirstNadoSand = objCount;
    for (i = 0; i < palaceNadoCount; i++) {
        entry->type = PALACE_OBJ_NADO_SAND;
        entry->index = i;
        ((PalaceNadoSandObj*)entry)->nado = (PalaceNadoObj*)&stadiumObjectCollision.objects[palaceFirstNado + i];
        ((PalaceNadoSandObj*)entry)->ring = (PalaceNadoRingObj*)&stadiumObjectCollision.objects[palaceFirstNadoRing + i];
        ((PalaceNadoSandObj*)entry)->objIndex = objCount;
        o->model = &hugeAnimStruct.actorTables[3]->entries[nadoSandActor];
        o->triangles = NULL;
        o->update = palaceNadoSand_update;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = 0;
        ((Control*)o)->type = 0;
        CTRLSetTranslation((Control*)o, ((PalaceNadoSandObj*)entry)->nado->pos.x, 0.0f,
                           ((PalaceNadoSandObj*)entry)->nado->pos.z);
        o->fadeByDepth = ((StadiumObject*)((PalaceNadoSandObj*)entry)->nado)->fadeByDepth;
        o->alpha = 0xFF;
        o->effect = NULL;
        o->preDraw = palaceNadoSand_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = ((StadiumObject*)((PalaceNadoSandObj*)entry)->nado)->fadeByDepth;
        entry = ++o;
        palaceNadoSandCount++;
        objCount++;
    }

    done = FALSE;
    for (i = 0; i < 10; treeCfg++, i++) {
        if (treeCfg->type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            for (k = i; k < PALACE_TREE_MAX + 1; k++) {
                palaceTreePlacements[k].type = PALACE_OBJ_END;
            }
            break;
        }
        entry->type = treeCfg->type;
        ((PalaceTreeObj*)entry)->phase = i * 30;
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstTreeActor + i];
        o->triangles = NULL;
        o->update = palaceTree_update;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = o->isVisible && o->triangles != NULL;
        ((Control*)o)->type = 0;
        CTRLSetScale((Control*)o, treeCfg->scale.x, treeCfg->scale.y, treeCfg->scale.z);
        CTRLSetTranslation((Control*)o, treeCfg->pos.x, treeCfg->pos.y, treeCfg->pos.z);
        CTRLSetRotation((Control*)o, 0.0f, -treeCfg->rotY, 0.0f);
        o->fadeByDepth = FALSE;
        o->alpha = 0xFF;
        o->effect = NULL;
        o->preDraw = palaceTree_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        entry = ++o;
        objCount++;
    }

    palaceFirstSandStar = objCount;
    done = FALSE;
    for (i = 0; i < PALACE_SAND_STAR_MAX; i++, starCfg++) {
        if (starCfg->type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            for (k = i; k < PALACE_SAND_STAR_MAX + 1; k++) {
                memset(&sandStarPlacementConfig[k], 0, sizeof(PalaceSandStarPlacement));
                sandStarPlacementConfig[k].type = PALACE_OBJ_END;
            }
            break;
        }
        entry->type = i + PALACE_OBJ_SAND_STAR;
        entry->index = i;
        ((PalaceStarObj*)entry)->awarded = FALSE;
        ((PalaceStarObj*)entry)->particles = NULL;
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstStarActor + i];
        o->triangles = files[ids[14]];
        o->update = (StadiumObjectCallback)palaceSandStar_update;
        o->onHit = palaceSandStar_ballHit;
        o->isVisible = TRUE;
        o->hasCollision = o->isVisible && o->triangles != NULL;
        ((Control*)o)->type = 0;
        CTRLSetTranslation((Control*)o, starCfg->pos.x, -starCfg->pos.y, starCfg->pos.z);
        o->fadeByDepth = TRUE;
        o->alpha = 0xFF;
        objCount++;
        o->effect = NULL;
        o->preDraw = palaceSandStar_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        entry = ++o;
        palaceSandStarCount++;
    }

    done = FALSE;
    for (i = 0; i < PALACE_DUST_MAX; i++, dustCfg++) {
        if (dustCfg->type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            for (k = i; k < PALACE_DUST_MAX + 1; k++) {
                // BUG: means palaceDustPlacements. Harmless, as both tables end where they should already.
                palaceTreePlacements[k].type = PALACE_OBJ_END;
            }
            break;
        }
        entry->type = dustCfg->type;
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstDustActor + i];
        o->triangles = NULL;
        o->update = palaceDust_update;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = o->isVisible && o->triangles != NULL;
        ((Control*)o)->type = 0;
        CTRLSetTranslation((Control*)o, dustCfg->pos.x, dustCfg->pos.y, dustCfg->pos.z);
        o->fadeByDepth = TRUE;
        o->alpha = 0xFF;
        objCount++;
        o->effect = (MorphEffect*)&palaceDustMorphs[i];
        o->preDraw = palaceDust_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        o->customZMode = 1;
        o->zCompare = 1;
        o->zAlways = 1;
        o->zUpdate = 0;
        entry = ++o;
    }

    stadiumObjectCollision.hazardBoxes = NULL;
    palace_buildBoundingBoxes();
    palaceFlame_spawnAll();
    setStadiumCleanupFunc(palaceHitMarker_stop);
}

// .text:0x000D6514 size:0x2B8 mapped:0x807155A8
void palace_buildBoundingBoxes(void) {
    s32 idx;
    int size;

    size = stadiumObjectCollision.objectCount * sizeof(u16) + stadiumObjectCollision.objectCount * sizeof(s32) +
           stadiumObjectCollision.objectCount * sizeof(f32) + stadiumObjectCollision.objectCount * sizeof(Vec) * 2;
    if (stadiumObjectCollision.hazardBoxes == NULL) {
        stadiumObjectCollision.hazardBoxes = _OSAllocFromHeap(4, size);
        stadiumObjectCollision.boxObjectCounts = (s32*)(stadiumObjectCollision.hazardBoxes + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectIndices = (s32*)(stadiumObjectCollision.boxObjectCounts + stadiumObjectCollision.objectCount);
        stadiumObjectCollision.boxObjectStarts =
            (u16*)(stadiumObjectCollision.boxObjectIndices + stadiumObjectCollision.objectCount);
    }
    memset(stadiumObjectCollision.hazardBoxes, 0, size);
    idx = 0;
    palace_buildChompBoundingBoxes(&idx);
    palace_buildSandStarBoundingBoxes(&idx);
    stadiumObjectCollision.boundingBoxCount = idx;
}

// .text:0x000D62F0 size:0x224 mapped:0x80715384
void palace_buildChompBoundingBoxes(s32* idx) {
    Control ctrl;
    Mtx m;
    int off;
    StadiumObject* obj;
    int i;
    int k;

    for (i = 0; i < palaceChompCount; i++) {
        off = (u16)(stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1]);
        stadiumObjectCollision.boxObjectStarts[*idx] = off;
        k = palaceFirstChomp + i;
        stadiumObjectCollision.boxObjectIndices[off] = k;
        stadiumObjectCollision.boxObjectCounts[*idx]++;
        obj = &stadiumObjectCollision.objects[k];
        ctrl = *(Control*)obj;
        CTRLBuildMatrix(&ctrl, m);
        transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
        CTRLSetTranslation(&ctrl, 14.250000447034836 + chompPlacementConfig[obj->index].position.x,
                           -(9.375f + chompPlacementConfig[obj->index].position.y),
                           14.250000447034836 + chompPlacementConfig[obj->index].position.z);
        CTRLBuildMatrix(&ctrl, m);
        transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
        CTRLSetTranslation(&ctrl, chompPlacementConfig[obj->index].position.x - 14.250000447034836,
                           -(9.375f + chompPlacementConfig[obj->index].position.y),
                           chompPlacementConfig[obj->index].position.z - 14.250000447034836);
        CTRLBuildMatrix(&ctrl, m);
        transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
        if ((u32)stadiumObjectCollision.boxObjectCounts[*idx] != 0) {
            storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2],
                                        &((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2 + 1]);
            (*idx)++;
        }
    }
}

// .text:0x000D60C0 size:0x230 mapped:0x80715154
// Not called.
void palace_buildNadoBoundingBoxes(s32* idx) {
    Control ctrl;
    Mtx m;
    int off;
    PalaceTornadoPlacement* cfg;
    StadiumObject* obj;
    int i;
    int j;
    int k;

    for (i = 0; i < PALACE_NADO_BOX_GROUP_COUNT; i++) {
        off = (u16)(stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1]);
        stadiumObjectCollision.boxObjectStarts[*idx] = off;
        initBoundingBoxLimits();
        for (j = 0; j < palaceNadoCount; j++) {
            cfg = &TornadoPlacementConfig[j];
            if (i == cfg->group && cfg->type != PALACE_OBJ_END) {
                if (stadiumObjectCollision.objects[j + palaceFirstNado].hasCollision) {
                    k = j + palaceFirstNado;
                    stadiumObjectCollision.boxObjectIndices[off] = k;
                    stadiumObjectCollision.boxObjectCounts[*idx]++;
                    obj = &stadiumObjectCollision.objects[k];
                    off++;
                    ctrl = *(Control*)obj;
                    CTRLSetTranslation(&ctrl, TornadoPlacementConfig[obj->index].restPos.x,
                                       -(TornadoPlacementConfig[obj->index].restPos.y - 0.5),
                                       TornadoPlacementConfig[obj->index].restPos.z);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    CTRLSetTranslation(&ctrl, TornadoPlacementConfig[obj->index].restPos.x,
                                       -(0.5 + TornadoPlacementConfig[obj->index].restPos.y),
                                       TornadoPlacementConfig[obj->index].restPos.z);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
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

// .text:0x000D5E80 size:0x240 mapped:0x80714F14
// Not called. The hazard it is for is gone apart from its placement table.
void palace_buildUnusedHazardBoundingBoxes(s32* idx) {
    Control ctrl;
    Mtx m;
    int off;
    PalaceUnusedHazardPlacement* cfg;
    PalaceUnusedHazardObj* obj;
    int i;
    int j;
    int k;
    f32 r;

    for (i = 0; i < PALACE_BOX_GROUP_COUNT; i++) {
        off = (u16)(stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1]);
        stadiumObjectCollision.boxObjectStarts[*idx] = off;
        initBoundingBoxLimits();
        for (j = 0; j < palaceUnusedHazardCount; j++) {
            cfg = &palaceUnusedHazardPlacements[j];
            if (i == cfg->group && cfg->type != PALACE_OBJ_END) {
                k = j + palaceFirstUnusedHazard;
                if (stadiumObjectCollision.objects[k].hasCollision) {
                    stadiumObjectCollision.boxObjectIndices[off] = k;
                    stadiumObjectCollision.boxObjectCounts[*idx]++;
                    obj = (PalaceUnusedHazardObj*)&stadiumObjectCollision.objects[k];
                    off++;
                    ctrl = *(Control*)obj;
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    r = obj->radius;
                    CTRLSetTranslation(&ctrl, r + palaceUnusedHazardPlacements[obj->index].pos.x, 0.0f,
                                       r + palaceUnusedHazardPlacements[obj->index].pos.z);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    r = obj->radius;
                    CTRLSetTranslation(&ctrl, palaceUnusedHazardPlacements[obj->index].pos.x - r, 0.0f,
                                       palaceUnusedHazardPlacements[obj->index].pos.z - r);
                    CTRLBuildMatrix(&ctrl, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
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

// .text:0x000D5C8C size:0x1F4 mapped:0x80714D20
void palace_buildSandStarBoundingBoxes(s32* idx) {
    Mtx m;
    Mtx scale;
    Control ctrl;
    int off;
    PalaceSandStarPlacement* cfg;
    StadiumObject* obj;
    int i;
    int j;
    int k;

    PSMTXIdentity(scale);
    PSMTXScale(scale, 2.0f, 2.0f, 2.0f);
    for (i = 0; i < PALACE_BOX_GROUP_COUNT; i++) {
        off = (u16)(stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1]);
        stadiumObjectCollision.boxObjectStarts[*idx] = off;
        initBoundingBoxLimits();
        for (j = 0; j < palaceSandStarCount; j++) {
            cfg = &sandStarPlacementConfig[j];
            if (i == cfg->group && cfg->type != PALACE_OBJ_END) {
                k = j + palaceFirstSandStar;
                if (stadiumObjectCollision.objects[k].hasCollision) {
                    stadiumObjectCollision.boxObjectIndices[off] = k;
                    stadiumObjectCollision.boxObjectCounts[*idx]++;
                    obj = &stadiumObjectCollision.objects[k];
                    off++;
                    ctrl = *(Control*)obj;
                    CTRLBuildMatrix(&ctrl, m);
                    PSMTXConcat(m, scale, m);
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
                    m[1][3] *= 100.0f;
                    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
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

// .text:0x000D5B6C size:0x120 mapped:0x80714C00
// Not called.
void palace_buildSingleBoundingBox(s32* idx) {
    Control ctrl;
    Mtx m;
    int off;
    StadiumObject* obj;

    off = (u16)(stadiumObjectCollision.boxObjectStarts[*idx - 1] + stadiumObjectCollision.boxObjectCounts[*idx - 1]);
    stadiumObjectCollision.boxObjectStarts[*idx] = off;
    stadiumObjectCollision.boxObjectIndices[off] = palaceSingleBoxObject;
    stadiumObjectCollision.boxObjectCounts[*idx]++;
    obj = &stadiumObjectCollision.objects[palaceSingleBoxObject];
    ctrl = *(Control*)obj;
    CTRLBuildMatrix(&ctrl, m);
    transformVectorsUpdateBoundingBox(m, (StadiumMeshData*)obj->triangles);
    storeBoundingBoxCoordinates(&((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2],
                                &((Vec*)stadiumObjectCollision.hazardBoxes)[*idx * 2 + 1]);
    (*idx)++;
}

// .text:0x000D55EC size:0x580 mapped:0x80714680
// Fills order from far to near, objects that are not drawn first. The three models of an active tornado
// are then put in the order sand, tornado, ring within the places they got.
void palace_sortObjectsByDepth(Mtx view, struct _StadiumDrawOrder* order) {
    s32 slots[3];
    Vec pos;
    StadiumDrawOrder sorted[3];
    PalaceNadoSandObj* sand;
    StadiumObject* obj;
    void* scratch;
    s32 count;
    s32 remaining;
    s32 i;

    if (stadiumObjectCollision.gameStatusIsLiveBall) {
        count = 0;
        obj = &stadiumObjectCollision.objects[stadiumObjectCollision.objectCount - 1];
        i = stadiumObjectCollision.objectCount - 1;
        do {
            if (!obj->isVisible) {
                order[count].depth = -512.0f;
                order[count].index = i;
                count++;
            }
            obj--;
        } while (i-- != 0);
        obj = &stadiumObjectCollision.objects[stadiumObjectCollision.objectCount - 1];
        i = stadiumObjectCollision.objectCount - 1;
        remaining = stadiumObjectCollision.objectCount;
        do {
            if (obj->isVisible) {
                if (obj->fadeByDepth) {
                    CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
                    PSMTXMultVec(view, &pos, &pos);
                    remaining--;
                    order[remaining].depth = pos.z;
                    order[remaining].index = i;
                } else {
                    order[count].depth = -512.0f;
                    order[count].index = i;
                    count++;
                }
            }
            obj--;
        } while (i-- != 0);
        scratch = allocateAlignedMemoryBlock(0x20, (stadiumObjectCollision.objectCount - remaining) * sizeof(StadiumDrawOrder));
        mergeSort(&order[remaining], scratch, stadiumObjectCollision.objectCount - remaining, sizeof(StadiumDrawOrder),
                    (SortCompareFn)palace_compareF32);
        freeAlignedMemoryBlock(scratch);
        scratch = allocateAlignedMemoryBlock(0x20, (stadiumObjectCollision.objectCount - remaining) * sizeof(StadiumDrawOrder));
        for (i = 0; i < palaceNadoSandCount; i++) {
            sand = (PalaceNadoSandObj*)&stadiumObjectCollision.objects[palaceFirstNadoSand + i];
            if (sand->nado->state != PALACE_NADO_IDLE) {
                slots[0] = palace_findObjectIndexById(sand->objIndex);
                slots[1] = palace_findObjectIndexById(sand->nado->objIndex);
                slots[2] = palace_findObjectIndexById(sand->ring->objIndex);
                sorted[0] = order[slots[0]];
                sorted[1] = order[slots[1]];
                sorted[2] = order[slots[2]];
                mergeSort(slots, scratch, 3, sizeof(s32), (SortCompareFn)palace_compareU32);
                order[slots[0]] = sorted[0];
                order[slots[1]] = sorted[1];
                order[slots[2]] = sorted[2];
            }
        }
        freeAlignedMemoryBlock(scratch);
        palace_fadeObjectsInFrontOfBall(view);
    } else {
        obj = stadiumObjectCollision.objects;
        for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
            // BUG: obj never advances. Harmless, as pos is not used.
            CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
            order[i].depth = 1.0f;
            order[i].index = i;
        }
    }
}

// .text:0x000D5494 size:0x158 mapped:0x80714528
// Turns each depth into an alpha: objects between the camera and the ball become see-through.
void palace_fadeObjectsInFrontOfBall(Mtx view) {
    Vec pos;
    StadiumObject* obj;
    StadiumDrawOrder* entry;
    u32 i;

    memcpy(&pos, &g_Ball, sizeof(Vec));
    PSMTXMultVec(view, &pos, &pos);
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        entry = &stadiumObjectCollision.drawOrder[i];
        obj = &stadiumObjectCollision.objects[entry->index];

        if (obj->isVisible) {
            u8 type = obj->type;

            if (type == PALACE_OBJ_CHOMP || type == PALACE_OBJ_NADO_RING || type == PALACE_OBJ_NADO_SAND ||
                (type > PALACE_OBJ_TREE && type < PALACE_OBJ_DUST)) {
                entry->depth = 1.0f;
            } else if (entry->depth < 2.0f + pos.z) {
                entry->depth = 1.0f;
            } else if (entry->depth > 10.0f + pos.z) {
                entry->depth = 0.25f;
            } else {
                entry->depth = 1.0 - 0.75f * ((entry->depth - (2.0f + pos.z)) / 8.0f);
            }
        }
    }
}

// .text:0x000D5470 size:0x24 mapped:0x80714504
int palace_compareF32(const f32* a, const f32* b) {
    f32 x = *a;
    f32 y = *b;

    if (x < y) {
        return -1;
    }
    return x > y;
}

// .text:0x000D5444 size:0x2C mapped:0x807144D8
int palace_compareU32(const u32* a, const u32* b) {
    u32 x = *a;
    u32 y = *b;

    if (x < y) {
        return -1;
    }
    return x > y;
}

// .text:0x000D53C0 size:0x84 mapped:0x80714454
// Position of object `id` in the draw order.
int palace_findObjectIndexById(u8 id) {
    u32 i;

    for (i = stadiumObjectCollision.objectCount; i != 0; i--) {
        if (id == stadiumObjectCollision.drawOrder[i - 1].index) {
            return i - 1;
        }
    }
    OSPanic("sta_c2.c", 0x863,
            "//OZ \x96\xDF\x82\xE8\x92\x6C\x82\xCC\x96\xB3\x82\xA2\x95\x94\x95\xAA\x82\xC9\x97\x88\x82\xDC\x82\xB5\x82\xBD\x81\x42\n");
    return 0;
}

// .text:0x000D511C size:0x2A4 mapped:0x807141B0
void chainChomp_initChains(void) {
    memset(&chainChompPhysicsParams, 0, sizeof(ChainChompPhysicsParams));
    chainChompPhysicsParams.restLength = 1.755f;
    chainChompPhysicsParams.restitution = 0.5f;
    chainChompPhysicsParams.stiffness = 300.0f;
    chainChompPhysicsParams.damping = 20.0f;
    chainChompPhysicsParams.groundFriction = 1.5f;
    chainChompPhysicsParams.dragCoefficient = 0.001f;
    chainChompPhysicsParams.stepsPerFrame = 8;
    chainChompPhysicsParams.timeStep = 1.0f / chainChompPhysicsParams.stepsPerFrame / 60.0f;
    chainChompPhysicsParams.timeStepSquared = chainChompPhysicsParams.timeStep * chainChompPhysicsParams.timeStep;
    chainChompPhysicsParams.halfInverseTimeStep = 1.0f / (2.0f * chainChompPhysicsParams.timeStep);
    chainChomp_initLinks(chompChainLinksLeft);
    chainChomp_initLinks(chompChainLinksRight);
}

// .text:0x000D501C size:0x100 mapped:0x807140B0
void chainChomp_initLinks(StadiumLink* links) {
    u32 i;

    if (links != NULL) {
        memset(links, 0, sizeof(StadiumLink));
        for (i = 0; i < PALACE_CHAIN_SEGMENTS + 1; i++) {
            if (i == PALACE_CHAIN_SEGMENTS) {
                links[i].weight = chompChainLinkWeight;
                links[i].radius = 0.504375f;
                links[i].pinned = TRUE;
            } else {
                if (i == 0) {
                    links[i].pinned = TRUE;
                }
                links[i].weight = chompChainLinkWeight;
                links[i].radius = 0.504375f;
            }
            links[i].mobility = 1.0f / links[i].weight;
            memset(&links[i].pos, 0, sizeof(Vec) * 2);
            memset(&links[i].vel, 0, sizeof(Vec));
            memset(&links[i].accel, 0, sizeof(Vec));
        }
    }
}

// .text:0x000D4E00 size:0x21C mapped:0x80713E94
void chomp_resetForInning(PalaceChompObj* obj) {
    obj->state = rand() % 10;
    if (obj->state < 3) {
        obj->state = PALACE_CHOMP_ASLEEP;
        selectMorphTrack(obj->effect, 0, 2);
    } else {
        obj->state = PALACE_CHOMP_AWAKE;
        selectMorphTrack(obj->effect, 0, 1);
    }
    obj->priorState = obj->state;
    obj->isVisible = TRUE;
    ((Control*)obj)->type = 0;
    CTRLSetScale((Control*)obj, 0.75f, 0.75f, 0.75f);
    if (obj->state == PALACE_CHOMP_ASLEEP) {
        CTRLSetRotation((Control*)obj, chompPlacementConfig[obj->index].sleepRotation.x,
                        -chompPlacementConfig[obj->index].sleepRotation.y,
                        chompPlacementConfig[obj->index].sleepRotation.z);
        obj->yaw = -chompPlacementConfig[obj->index].sleepRotation.y;
    } else {
        CTRLSetRotation((Control*)obj, chompPlacementConfig[obj->index].awakeRotation.x,
                        -chompPlacementConfig[obj->index].awakeRotation.y,
                        chompPlacementConfig[obj->index].awakeRotation.z);
        obj->yaw = -chompPlacementConfig[obj->index].awakeRotation.y;
    }
    CTRLSetTranslation((Control*)obj, chompPlacementConfig[obj->index].position.x,
                       chompPlacementConfig[obj->index].position.y, chompPlacementConfig[obj->index].position.z);
    obj->pos.x = chompPlacementConfig[obj->index].position.x;
    obj->pos.y = -chompPlacementConfig[obj->index].position.y;
    obj->pos.z = chompPlacementConfig[obj->index].position.z;
    chainChomp_layOutChain(obj);
    obj->flags = 0;
    obj->attacksRemaining = 1;
    if (activeStadiumEmitterID != -1) {
        updateAndRemoveStadiumEmitter(activeStadiumEmitterID);
        activeStadiumEmitterID = -1;
    }
    obj->resetThisInning = TRUE;
}

// .text:0x000D4CA4 size:0x15C mapped:0x80713D38
void chomp_resetPosition(PalaceChompObj* obj) {
    ((Control*)obj)->type = 0;
    CTRLSetScale((Control*)obj, 0.75f, 0.75f, 0.75f);
    if (obj->state == PALACE_CHOMP_ASLEEP) {
        CTRLSetRotation((Control*)obj, chompPlacementConfig[obj->index].sleepRotation.x,
                        -chompPlacementConfig[obj->index].sleepRotation.y,
                        chompPlacementConfig[obj->index].sleepRotation.z);
        obj->yaw = -chompPlacementConfig[obj->index].sleepRotation.y;
    } else {
        CTRLSetRotation((Control*)obj, chompPlacementConfig[obj->index].awakeRotation.x,
                        -chompPlacementConfig[obj->index].awakeRotation.y,
                        chompPlacementConfig[obj->index].awakeRotation.z);
        obj->yaw = -chompPlacementConfig[obj->index].awakeRotation.y;
    }
    CTRLSetTranslation((Control*)obj, chompPlacementConfig[obj->index].position.x,
                       chompPlacementConfig[obj->index].position.y, chompPlacementConfig[obj->index].position.z);
    obj->pos.x = chompPlacementConfig[obj->index].position.x;
    obj->pos.y = -chompPlacementConfig[obj->index].position.y;
    obj->pos.z = chompPlacementConfig[obj->index].position.z;
    chainChomp_layOutChain(obj);
}

// .text:0x000D4780 size:0x524 mapped:0x80713814
void chainChomp_layOutChain(PalaceChompObj* obj) {
    Control ctrl;
    Mtx m;
    Vec far;
    Vec near = chompChainAttachOffset;
    Vec diff;
    u32 i;
    f32 mag;

    memcpy(&near, &chompChainAttachOffset, sizeof(Vec));
    if (chompPlacementConfig[obj->index].isRightSide == FALSE) {
        memcpy(&far, &chompLeftHomePos, sizeof(Vec));
    } else {
        memcpy(&far, &chompRightHomePos, sizeof(Vec));
    }
    far.y = 0.5f;
    near.y = -0.5f;
    ctrl.type = 0;
    if (obj->state == PALACE_CHOMP_ASLEEP) {
        CTRLSetRotation(&ctrl, chompPlacementConfig[obj->index].sleepRotation.x,
                        -chompPlacementConfig[obj->index].sleepRotation.y,
                        chompPlacementConfig[obj->index].sleepRotation.z);
    } else {
        CTRLSetRotation(&ctrl, chompPlacementConfig[obj->index].awakeRotation.x,
                        -chompPlacementConfig[obj->index].awakeRotation.y,
                        chompPlacementConfig[obj->index].awakeRotation.z);
    }
    CTRLBuildMatrix(&ctrl, m);
    PSMTXMultVec(m, &near, &near);
    near.y *= -1.0f;
    near.x += obj->pos.x;
    near.y += obj->pos.y;
    near.z += obj->pos.z;
    PSVECSubtract(&near, &far, &diff);
    mag = PSVECMag(&diff);
    for (i = 0; i < PALACE_CHAIN_SEGMENTS + 1; i++) {
        obj->links[i].pos.x = (i / (f32)PALACE_CHAIN_SEGMENTS) * diff.x + far.x;
        obj->links[i].pos.y = (i / (f32)PALACE_CHAIN_SEGMENTS) * diff.y + far.y;
        obj->links[i].pos.z = (i / (f32)PALACE_CHAIN_SEGMENTS) * diff.z + far.z;
    }
    for (i = 0; i < PALACE_CHAIN_SEGMENTS + 1; i++) {
        obj->links[i].pos.y -= (7.125f - mag / 2) * sinf_kludge(3.1415927f * (i / (f32)PALACE_CHAIN_SEGMENTS));
        if (obj->links[i].pos.y < obj->links[i].radius) {
            obj->links[i].pos.y = obj->links[i].radius;
        }
    }
    for (i = 0; i < PALACE_CHAIN_SEGMENTS + 1; i++) {
        memcpy(&obj->links[i].prevPos, &obj->links[i].pos, sizeof(Vec));
        memset(&obj->links[i].vel, 0, sizeof(Vec));
        memset(&obj->links[i].accel, 0, sizeof(Vec));
    }
}

// .text:0x000D3F54 size:0x82C mapped:0x80712FE8
void chomp_update(StadiumObject* o) {
    PalaceChompObj* obj = (PalaceChompObj*)o;
    if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
        if (!obj->resetThisInning) {
            chomp_resetForInning(obj);
        }
    } else {
        if (obj->resetThisInning) {
            obj->resetThisInning = FALSE;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
            if (obj->state != PALACE_CHOMP_ASLEEP) {
                obj->state = PALACE_CHOMP_AWAKE;
                selectMorphTrack(obj->effect, 0, 1);
            }
            chomp_resetPosition(obj);
            obj->attacksRemaining = 1;
        } else {
            if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                obj->isVisible = 1;
            }
            switch (obj->state) {
            case PALACE_CHOMP_ASLEEP:
                chomp_updateAsleep(obj);
                break;
            case PALACE_CHOMP_AWAKE:
                chomp_updateAwake(obj);
                break;
            case PALACE_CHOMP_WAKING:
                chomp_updateWaking(obj);
                break;
            case PALACE_CHOMP_STALKING:
                chomp_updateStalking(obj);
                break;
            case PALACE_CHOMP_ATTACKING:
                chomp_updateAttacking(obj);
                break;
            case PALACE_CHOMP_HOPPING_HOME:
                chomp_updateHoppingHome(obj);
                break;
            }
        }
    }
}

// .text:0x000D3CDC size:0x278 mapped:0x80712D70
// Wakes with a chance of 4 in 10 when a fielder comes close, once per play.
void chomp_updateAsleep(PalaceChompObj* obj) {
    Vec d;
    u8 right[4] = {2, 3, 7, 8};
    u8 left[4] = {4, 5, 6, 7};
    u8* sel;
    u8* p;
    StadiumCharacter* a;
    u32 i;
    f32 frameScale = FRAME_SCALE;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        if (obj->flags & CHOMP_FLAG_WAKE_TRIED) {
            obj->flags &= (u8)~CHOMP_FLAG_WAKE_TRIED;
        }
    } else if ((obj->flags & CHOMP_FLAG_WAKE_TRIED) == 0) {
        if (obj->pos.x > 0.0f) {
            sel = right;
        } else {
            sel = left;
        }
        p = sel;
        for (i = 0; i < 4; i++) {
            a = (StadiumCharacter*)hugeAnimStruct.objects[p[i]];
            if (a != 0) {
                PSVECSubtract(&obj->pos, &a->pos, &d);
                if (PSVECMag(&d) <= 12.5f) {
                    obj->flags |= CHOMP_FLAG_WAKE_TRIED;
                    if (rng(10) < 4) {
                        obj->flags &= (u8)~CHOMP_FLAG_4;
                        obj->_CC = 5;
                        obj->priorState = obj->state;
                        obj->state = PALACE_CHOMP_WAKING;
                        obj->velo.y = SCALE_TO_FRAME(0.5f, frameScale);
                        selectMorphTrack(obj->effect, 0, 3);
                    }
                    break;
                }
            }
        }
    }
    chainChomp_updateChain(obj);
}

// .text:0x000D3880 size:0x45C mapped:0x80712914
void chomp_updateAwake(PalaceChompObj* obj) {
    Vec diff;
    Vec dir;
    Vec pos;
    Vec yawAxis = {1.0f, 0.0f, 0.0f};
    Vec facing;
    Vec sndPos;
    Vec sndVel;
    f32 ang;
    f32 dot;
    f32 mag;
    BOOL isZero;
    f32 frameScale = FRAME_SCALE;

    memcpy(&pos, &obj->pos, sizeof(Vec));
    pos.y += 4.5;
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && !(g_Ball.ballPosition.y > 10.0)) {
        PSVECSubtract((Vec*)&g_Ball.ballPosition, &pos, &diff);
        memcpy(&dir, &diff, sizeof(Vec));
        dir.y = 0.0f;
        isZero = !PSVECMag(&dir);
        if (isZero) {
            dir.x = 1.0f;
        }
        PSVECNormalize(&dir, &dir);
        memset(&facing, 0, sizeof(Vec));
        facing.x = cos(0.017453292f * -obj->yaw);
        facing.z = sin(0.017453292f * -obj->yaw);
        PSVECNormalize(&facing, &facing);
        dot = PSVECDotProduct(&dir, &facing);
        dot = acos(dot);
        if (57.29578f * dot <= 60.0f) {
            PSVECNormalize(&yawAxis, &yawAxis);
            dot = PSVECDotProduct(&dir, &yawAxis);
            if (dot > 1.0f) {
                dot = 1.0f;
            }
#if VERSION >= VERSION_US
            else if (dot < -1.0f) {
                dot = -1.0f;
            }
#endif
            dot = acos(dot);
            ang = 57.29578f * dot;
            if (dir.z < 0.0f) {
                ang *= -1.0f;
            }
            obj->yaw = -ang;
            mag = PSVECMag(&diff);
            if (mag <= 21.250000447034836 && obj->attacksRemaining > 0) {
                obj->targetYaw = ang;
                if (mag <= 12.5f || g_Ball.ballState == BALL_STATE_HELD) {
                    obj->state = PALACE_CHOMP_ATTACKING;
                    obj->velo.x = 0.26f * (f32)cos(0.017453292f * obj->targetYaw);
                    obj->velo.y = 0.3f;
                    obj->velo.z = 0.26f * (f32)sin(0.017453292f * obj->targetYaw);
                    SCALE_VEC_TO_FRAME(&obj->velo, frameScale);
                    obj->attacksRemaining--;
                } else {
                    obj->state = PALACE_CHOMP_STALKING;
                    obj->velo.y = SCALE_TO_FRAME(0.4f, frameScale);
                }
                selectMorphTrack(obj->effect, 0, 4);
                initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_TARGETED, &sndPos,
                                               &sndVel, 12);
            }
        }
    }
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    chainChomp_updateChain(obj);
}

// .text:0x000D36B0 size:0x1D0 mapped:0x80712744
void chomp_updateWaking(PalaceChompObj* obj) {
    f32 frameScale = FRAME_SCALE;

    obj->pos.y = obj->pos.y + obj->velo.y;
    obj->velo.y = obj->velo.y - SCALE_TO_FRAME(0.04f, frameScale);
    if (obj->pos.y < 0.0f) {
        obj->pos.y = 0.0f;
        if ((obj->flags & CHOMP_FLAG_4) == 0) {
            obj->priorState = obj->state;
            obj->state = PALACE_CHOMP_AWAKE;
            selectMorphTrack(obj->effect, 0, 1);
        }
        obj->flags &= (u8)~CHOMP_FLAG_4;
        spawnDust(&obj->pos);
    }
    chainChomp_updateChain(obj);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
}

// .text:0x000D30D0 size:0x5E0 mapped:0x80712164
void chomp_updateStalking(PalaceChompObj* obj) {
    Vec axisX = {1.0f, 0.0f, 0.0f};
    Vec ballFlat;
    Vec chompFlat;
    Vec d;
    Vec dir;
    Vec snd;
    f32 prevVy;
    f32 vy;
    s8 hit;
    f32 deg;
    f32 ang;
    f32 dot;
    f32 frameScale = FRAME_SCALE;

    prevVy = obj->velo.y;
    obj->pos.y = obj->pos.y + obj->velo.y;
    vy = obj->velo.y - SCALE_TO_FRAME(0.04f, frameScale);
    obj->velo.y = vy;
    vy = obj->velo.y;
    if (prevVy > 0.0f && vy <= 0.0f) {
        memcpy(&snd, &obj->pos, sizeof(Vec));
        snd.y *= -1.0f;
        initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_HOP_PEAK, &snd, 0, 11);
    }
    if (obj->pos.y < 0.0f) {
        obj->pos.y = 0.0f;
        obj->velo.y = SCALE_TO_FRAME(0.4f, frameScale);
        chompFlat.x = obj->pos.x;
        chompFlat.y = 0.0f;
        chompFlat.z = obj->pos.z;
        ballFlat.x = g_Ball.ballPosition.x;
        ballFlat.y = 0.0f;
        ballFlat.z = g_Ball.ballPosition.z;
        PSVECSubtract(&ballFlat, &chompFlat, &d);
#if VERSION >= VERSION_US
        if (!PSVECMag(&d)) {
            d.z = 0.0f;
            d.y = 0.0f;
            d.x = 1.0f;
        }
#endif
        PSVECNormalize(&d, &dir);
        dot = PSVECDotProduct(&axisX, &dir);
#if VERSION >= VERSION_US
        if (dot > 1.0f) {
            dot = 1.0f;
        } else if (dot < -1.0f) {
            dot = -1.0f;
        }
#endif
        dot = acos(dot);
        ang = dot;
        if (dir.z < 0.0f) {
            ang = 6.2831855f - ang;
        }
        deg = 57.29578f * ang;
        if ((PSVECMag(&d) <= 12.5f || g_Ball.ballState == BALL_STATE_HELD) && obj->attacksRemaining > 0 &&
            g_Ball.ballPosition.y <= 10.0) {
            obj->state = PALACE_CHOMP_ATTACKING;
            obj->targetYaw = deg;
            obj->velo.x = 0.26f * (f32)cos(0.017453292f * obj->targetYaw);
            obj->velo.y = 0.0f;
            obj->velo.z = 0.26f * (f32)sin(0.017453292f * obj->targetYaw);
            SCALE_VEC_TO_FRAME(&obj->velo, frameScale);
            obj->attacksRemaining--;
        } else if (PSVECMag(&d) > 21.250000447034836) {
            obj->state = PALACE_CHOMP_AWAKE;
            obj->velo.y = 0.0f;
            selectMorphTrack(obj->effect, 0, 1);
        }
        memcpy(&snd, &obj->pos, sizeof(Vec));
        snd.y *= -1.0f;
        initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_LANDING, &snd, 0, 10);
        obj->yaw = -deg;
        spawnDust(&obj->pos);
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    chainChomp_updateChain(obj);
    hit = chomp_findTargetFielder(obj);
    if (hit >= 0) {
        chomp_knockOutFielder(obj, hit);
    }
}

// .text:0x000D2A0C size:0x6C4 mapped:0x80711AA0
void chomp_updateAttacking(PalaceChompObj* obj) {
    Vec chompPos;
    Vec d;
    Vec knockDir;
    Vec dir;
    Vec axisX = {1.0f, 0.0f, 0.0f};
    Vec axisX2 = {1.0f, 0.0f, 0.0f};
    Vec snd;
    Vec snd2;
    f32 prevVy;
    f32 vy;
    s8 hit;
    f32 ang;
    f32 frameScale = FRAME_SCALE;

    prevVy = obj->velo.y;
    obj->pos.x += obj->velo.x;
    obj->pos.y += obj->velo.y;
    obj->pos.z += obj->velo.z;
    obj->velo.y -= SCALE_TO_FRAME(0.04f, frameScale);
    vy = obj->velo.y;
    if (prevVy > 0.0f && vy <= 0.0f) {
        memcpy(&snd, &obj->pos, sizeof(Vec));
        snd.y *= -1.0f;
        initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_HOP_PEAK, &snd, NULL, 11);
    }
    if (obj->pos.y < 0.0f) {
        obj->pos.y = 0.0f;
        obj->velo.y = SCALE_TO_FRAME(0.3f, frameScale);
        memcpy(&snd, &obj->pos, sizeof(Vec));
        snd.y *= -1.0f;
        initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_LANDING, &snd, NULL, 10);
        spawnDust(&obj->pos);
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    chainChomp_updateChain(obj);

    if (g_Ball.AtBat_ContactResult < BALL_RESULT_TYPE_FIELDED) {
        chompPos = obj->pos;
        chompPos.y += 4.5;
        PSVECSubtract((Vec*)&g_Ball.ballPosition, &chompPos, &d);
        if (g_Ball.ballPosition.y < chompPos.y) {
            d.y = 0.0f;
        }
        if (PSVECMag(&d) < 4.5) {
            PSVECNormalize(&d, &knockDir);
            g_Ball.ballPosition.x = 4.5 * knockDir.x + chompPos.x;
            g_Ball.ballPosition.z = 4.5 * knockDir.z + chompPos.z;
            g_Ball.physicsSubstruct.velocity.x = 0.3 * knockDir.x;
            g_Ball.physicsSubstruct.velocity.y = 0.3 * knockDir.y;
            g_Ball.physicsSubstruct.velocity.z = 0.3 * knockDir.z;
            obj->state = PALACE_CHOMP_HOPPING_HOME;
            memcpy(&snd2, &g_Ball, sizeof(Vec));
            snd2.y *= -1.0f;
            initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_BALL_HIT, &snd2, NULL, 13);
            processFielderAutoCatch();
            g_FieldingLogic.knockoutFinished = TRUE;
#if VERSION >= VERSION_US
            chompCollision_processStarHitVariables();
#endif
            palaceHitMarkerStates[1] = HIT_MARKER_QUEUED;
            palaceHitMarkerPositions[1].x = g_Ball.ballPosition.x;
            palaceHitMarkerPositions[1].y = -g_Ball.ballPosition.y;
            palaceHitMarkerPositions[1].z = g_Ball.ballPosition.z;
        }
    }
// Whether the chain has reached the length at which the chomp turns back.
    if (chomp_isChainStretched(obj)) {
        obj->state = PALACE_CHOMP_HOPPING_HOME;
    }
    hit = chomp_findTargetFielder(obj);
    if (hit >= 0) {
        chomp_knockOutFielder(obj, hit);
        obj->state = PALACE_CHOMP_HOPPING_HOME;
    }
    if (obj->state == PALACE_CHOMP_HOPPING_HOME) {
        PSVECNormalize(&obj->velo, &dir);
        dir.x *= -1.0f;
        dir.z *= -1.0f;
        obj->velo.x = 0.15 * dir.x;
        obj->velo.y = 0.2f;
        obj->velo.z = 0.15 * dir.z;
        SCALE_VEC_TO_FRAME(&obj->velo, frameScale);
        ang = -(57.29578f * (f32)acos(PSVECDotProduct(&axisX, &dir)));
        if (dir.z < 0.0f) {
            ang *= -1.0f;
        }
        obj->yaw = ang;
        selectMorphTrack(obj->effect, 0, 1);
    }
}

// .text:0x000D278C size:0x280 mapped:0x80711820
void chomp_updateHoppingHome(PalaceChompObj* obj) {
    Vec d;
    Vec snd;
    f32 frameScale = FRAME_SCALE;

    obj->pos.x = obj->pos.x + obj->velo.x;
    obj->pos.y = obj->pos.y + obj->velo.y;
    obj->pos.z = obj->pos.z + obj->velo.z;
    obj->velo.y = obj->velo.y - SCALE_TO_FRAME(0.04f, frameScale);
    if (obj->pos.y < 0.0f) {
        obj->pos.y = 0.0f;
        PSVECSubtract(obj->homePos, &obj->pos, &d);
        if (5.0f >= PSVECMag(&d)) {
            obj->state = PALACE_CHOMP_AWAKE;
            if (obj->homePos->x < 0.0f) {
                obj->yaw = 0.0f;
            } else {
                obj->yaw = 180.0f;
            }
        } else {
            obj->velo.y = EU_VALUE(0.2 * frameScale, 0.2f);
        }
        memcpy(&snd, &obj->pos, sizeof(Vec));
        snd.y *= -1.0f;
        initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_LANDING, &snd, 0, 10);
        spawnDust(&obj->pos);
    }
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    chainChomp_updateChain(obj);
}

// .text:0x000D2684 size:0x108 mapped:0x80711718
// Not called.
Vec* chomp_findActorInRange(PalaceChompObj* obj) {
    Vec d;
    u8 right[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    u8 left[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    u8* sel;
    u8* p;
    u32 i;
    StadiumCharacter* a;

    if (obj->pos.x > 0.0f) {
        sel = right;
    } else {
        sel = left;
    }
    p = sel;
    // BUG: only looks at the first 4 of the 9 entries.
    for (i = 0; i < 4; i++) {
        a = (StadiumCharacter*)hugeAnimStruct.objects[p[i]];
        if (a != 0) {
            PSVECSubtract(&obj->pos, &a->pos, &d);
            if (PSVECMag(&d) <= 12.5f) {
                return &a->pos;
            }
        }
    }
    return 0;
}

// .text:0x000D255C size:0x128 mapped:0x807115F0
s8 chomp_findTargetFielder(PalaceChompObj* obj) {
    Vec d;
    u8 right[9] = {
        FIELDING_POSITION_PITCHER, FIELDING_POSITION_CATCHER, FIELDING_POSITION_FIRST_BASE,
        FIELDING_POSITION_SECOND_BASE, FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_SHORTSTOP,
        FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_CENTER_FIELD, FIELDING_POSITION_RIGHT_FIELD
    };
    u8 left[9] = {
        FIELDING_POSITION_PITCHER, FIELDING_POSITION_CATCHER, FIELDING_POSITION_FIRST_BASE,
        FIELDING_POSITION_SECOND_BASE, FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_SHORTSTOP,
        FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_CENTER_FIELD, FIELDING_POSITION_RIGHT_FIELD
    };
    Vec axis = {1.0f, 0.0f, 0.0f};
    u32 i;
    u8* sel;
    InMemFielder* f;

    if (obj->pos.y > 3.0) {
        return FIELDING_POSITION_NONE;
    }
    if (obj->pos.x > 0.0f) {
        sel = right;
    } else {
        sel = left;
    }
    for (i = 0; i < 9; i++) {
        f = &g_Fielders[sel[i]];
        if (f != NULL && f->knockoutStatus == KNOCKOUT_STATUS_NONE) {
            PSVECSubtract(&obj->pos, (Vec*)&f->pos, &d);
            if (PSVECMag(&d) <= 4.5) {
                return sel[i];
            }
        }
    }
    return FIELDING_POSITION_NONE;
}

// .text:0x000D24E8 size:0x74 mapped:0x8071157C
void chomp_knockOutFielder(PalaceChompObj* obj, s8 fielderIdx) {
    Vec d;
    int idx = fielderIdx;
    int ang;

    PSVECSubtract((Vec*)&g_Fielders[idx].pos, &obj->pos, &d);
    d.y = 0.0f;
    PSVECNormalize(&d, &d);
    ang = calculateAngleFromCoordinates(d.x, d.z);
    processFielderKnockout(idx, ang);
}

// .text:0x000D249C size:0x4C mapped:0x80711530
BOOL chomp_isChainStretched(PalaceChompObj* obj) {
    Vec d;

    PSVECSubtract(&obj->links[PALACE_CHAIN_SEGMENTS].pos, &obj->links[0].pos, &d);
    return PSVECMag(&d) > 14.250000447034836;
}

// .text:0x000D233C size:0x160 mapped:0x807113D0
// Not called. Returns the ball while it is loose and in front of the chomp.
InMemBallType* chomp_getBallInSight(PalaceChompObj* obj) {
    Mtx m;
    Vec d;
    Vec rot;
    Vec base = {1.0f, 0.0f, 0.0f};
    Vec axis = {0.0f, 1.0f, 0.0f};
    Vec zero1 = {0.0f, 0.0f, 0.0f};
    Vec zero2 = {0.0f, 0.0f, 0.0f};
    Vec p;

    p = obj->pos;
    if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
        return 0;
    }
    p.y = 4.5f;
    PSVECSubtract((Vec*)&g_Ball, &p, &d);
    d.y = 0.0f;
    if (PSVECMag(&d) < 23.0f) {
        f32 a;
        PSVECNormalize(&d, &d);
        PSMTXRotAxisRad(m, &axis, 0.017453292f * obj->yaw);
        PSMTXMultVec(m, &base, &rot);
        a = acos(PSVECDotProduct(&d, &rot));
        if (57.29578f * a <= 60.0f) {
            return &g_Ball;
        }
    }
    return 0;
}

// .text:0x000D2220 size:0x11C mapped:0x807112B4
void chainChomp_updateChain(PalaceChompObj* obj) {
    StadiumLink* links = obj->links;
    Mtx m;
    Vec axis = {0.0f, 1.0f, 0.0f};
    Vec force = {0.0f, 0.0f, 0.0f};
    Vec v;

    PSMTXRotAxisRad(m, &axis, 0.017453292f * obj->yaw);
    PSMTXMultVec(m, &chompChainAttachOffset, &v);
    PSVECAdd(&v, &obj->pos, &v);
    v.y += 4.5;
    links[PALACE_CHAIN_SEGMENTS].pos = v;
    links[PALACE_CHAIN_SEGMENTS].prevPos = links[PALACE_CHAIN_SEGMENTS].pos;
    chainChomp_simulateAndCollide(&chainChompPhysicsParams, obj->links, PALACE_CHAIN_SEGMENTS + 1, &force, obj);
}

// .text:0x000D1F2C size:0x2F4 mapped:0x80710FC0
// Moves the chain with Verlet steps and pushes it out of the ground and the chomp.
void chainChomp_simulateAndCollide(ChainChompPhysicsParams* params, StadiumLink* links, int count, Vec* force,
                                   PalaceChompObj* owner) {
    Vec accelScaled;
    Vec scaledForce;
    Vec chompPos;
    Vec diff;
    Vec normal;
    Vec push;
    Vec tmp2;
    Vec tmp1;
    StadiumLink* link;
    int i;
    int iter;
    f32 mag;
    f32 stepSquared;
    f32 halfInverseStep;
    f32 pen;

    chompPos = owner->pos;
    chompPos.y += 4.5;
    PSVECScale(force, params->timeStep, &scaledForce);
    for (iter = 0; iter < params->stepsPerFrame; iter++) {
        chainChomp_solveSpringForces(params, links, count, &scaledForce);
        link = links;
        for (i = 0; i < count; link++, i++) {
            PSVECScale(&link->accel, link->mobility, &accelScaled);
            halfInverseStep = params->halfInverseTimeStep;
            stepSquared = params->timeStepSquared;
            PSVECScale(&link->pos, 2.0f, &tmp1);
            PSVECSubtract(&tmp1, &link->prevPos, &tmp1);
            PSVECScale(&accelScaled, stepSquared, &tmp2);
            PSVECAdd(&tmp1, &tmp2, &tmp1);
            PSVECSubtract(&tmp1, &link->prevPos, &link->vel);
            PSVECScale(&link->vel, halfInverseStep, &link->vel);
            memcpy(&link->prevPos, &link->pos, sizeof(Vec));
            memcpy(&link->pos, &tmp1, sizeof(Vec));
            if (link->pinned == 0) {
                pen = link->pos.y - link->radius;
                if (pen < 0.0f) {
                    link->pos.y = link->pos.y - pen * params->restitution;
                    pen = link->prevPos.y - link->radius;
                    link->prevPos.y = link->prevPos.y - pen * params->restitution;
                }
                PSVECSubtract(&link->pos, &chompPos, &diff);
                mag = PSVECMag(&diff);
                if (4.5 + link->radius > mag) {
                    PSVECNormalize(&diff, &normal);
                    PSVECScale(&normal, (f32)(4.5 + link->radius - mag), &push);
                    link->pos.x += push.x * params->restitution;
                    link->pos.y += push.y * params->restitution;
                    link->pos.z += push.z * params->restitution;
                    PSVECSubtract(&link->prevPos, &chompPos, &diff);
                    mag = PSVECMag(&diff);
                    PSVECNormalize(&diff, &normal);
                    PSVECScale(&normal, (f32)(4.5 + link->radius - mag), &push);
                    link->prevPos.x += push.x * params->restitution;
                    link->prevPos.y += push.y * params->restitution;
                    link->prevPos.z += push.z * params->restitution;
                }
            }
        }
    }
}

// .text:0x000D1B24 size:0x408 mapped:0x80710BB8
void chainChomp_solveSpringForces(ChainChompPhysicsParams* params, StadiumLink* links, int count, Vec* force) {
    Vec vel;
    Vec dir;
    Vec sum;
    StadiumLink* cursor;
    int i;
    int prev;
    f32 mag;
    f32 damp;
    f32 amount;
    f32 spring;
    f32 velMag;

    for (i = 0; i < count; i++) {
        cursor = &links[i];
        memset(&cursor->accel, 0, sizeof(Vec));
        if (cursor->pinned == 0 && i != count - 1) {
            cursor->accel.y = -9.80665f * cursor->weight;
        }
        if (i == count - 1) {
            PSVECAdd(&cursor->accel, force, &cursor->accel);
        }
    }

    i = count;
    while (--i != 0) {
        prev = i - 1;
        PSVECSubtract(&links[i].pos, &links[prev].pos, &dir);
        PSVECSubtract(&links[i].vel, &links[prev].vel, &vel);
        mag = PSVECMag(&dir);
        spring = params->stiffness * (mag - params->restLength);
        damp = params->damping * (PSVECDotProduct(&vel, &dir) / mag);
        amount = -(spring + damp);
        if (!PSVECMag(&dir)) {
            dir.x = dir.z = 0.0f;
            dir.y = -1.0f;
        }
        PSVECNormalize(&dir, &dir);
        PSVECScale(&dir, amount, &dir);
        if (links[i].pinned == 0) {
            PSVECAdd(&links[i].accel, &dir, &links[i].accel);
        }
        PSVECScale(&dir, -1.0f, &dir);
        if (links[prev].pinned == 0) {
            PSVECAdd(&links[prev].accel, &dir, &links[prev].accel);
        }
    }

    for (i = 0; i < count; i++) {
        cursor = &links[i];
        if (cursor->pinned != 0) {
            continue;
        }
        memcpy(&vel, &cursor->vel, sizeof(Vec));
        memcpy(&dir, &cursor->accel, sizeof(Vec));
        PSVECScale(&dir, cursor->mobility, &dir);
        PSVECScale(&dir, params->timeStep, &dir);
        PSVECAdd(&vel, &dir, &vel);
        memset(&sum, 0, sizeof(Vec));
        mag = PSVECMag(&vel);
        if (mag) {
            PSVECScale(&vel, -1.0f, &dir);
            PSVECNormalize(&dir, &dir);
            PSVECScale(&dir, params->dragCoefficient * (mag * mag), &dir);
            PSVECAdd(&sum, &dir, &sum);
        }
        if (cursor->pos.y <= cursor->radius && cursor->accel.y < 0.0f) {
            amount = cursor->accel.y * params->groundFriction;
            if (amount < 0.0f) {
                amount = -amount;
            }
            memcpy(&dir, &cursor->accel, sizeof(Vec));
            dir.y = 0.0f;
            mag = PSVECMag(&dir);
            vel.y = 0.0f;
            velMag = PSVECMag(&vel);
            if (velMag || mag > amount) {
                if (velMag) {
                    PSVECNormalize(&vel, &dir);
                } else {
                    PSVECNormalize(&dir, &dir);
                }
                PSVECScale(&dir, -amount, &dir);
                PSVECAdd(&sum, &dir, &sum);
            } else {
                PSVECScale(&cursor->accel, -1.0f, &dir);
                PSVECAdd(&sum, &dir, &sum);
            }
        }
        PSVECAdd(&cursor->accel, &sum, &cursor->accel);
    }
}

// .text:0x000D1AC4 size:0x60 mapped:0x80710B58
void chomp_setEyeTexture(PalaceChompObj* obj) {
    DisplayStateList* texture = MODEL_DISPLAY_STATE(obj->model, 0, 7);

    if (obj->state == PALACE_CHOMP_ASLEEP) {
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= PALACE_TEX_CHOMP_EYE_CLOSED;
    } else {
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= PALACE_TEX_CHOMP_EYE_OPEN;
    }
}

// .text:0x000D196C size:0x158 mapped:0x80710A00
void chomp_ballHit(int idx, int collisionType, void* hit) {
    PalaceChompObj* obj = (PalaceChompObj*)&stadiumObjectCollision.objects[idx];
    Vec v;
    int i;

    if (g_Ball.ballState != BALL_STATE_HELD) {
        if (obj->state == PALACE_CHOMP_ASLEEP) {
            obj->flags &= (u8)~CHOMP_FLAG_4;
            obj->_CC = 5;
            obj->priorState = obj->state;
            obj->state = PALACE_CHOMP_WAKING;
            obj->velo.y = 0.5f;
            selectMorphTrack(obj->effect, 0, 3);
        }
        memcpy(&v, &g_Ball, sizeof(Vec));
        v.y *= -1.0f;
        initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHOMP_BALL_HIT, &v, NULL, 0xD);
        i = g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0;
        palaceHitMarkerStates[i] = HIT_MARKER_QUEUED;
        palaceHitMarkerPositions[i].x = g_Ball.ballPosition.x;
        palaceHitMarkerPositions[i].y = -g_Ball.ballPosition.y;
        palaceHitMarkerPositions[i].z = g_Ball.ballPosition.z;
        ballState_thrown_to_holding();
        processFielderAutoCatch();
        g_FieldingLogic.knockoutFinished = 1;
    }
}

// .text:0x000D1848 size:0x124 mapped:0x807108DC
void chompZzz_update(PalaceZzzObj* obj) {
    ActorObjectEntry* actor = obj->model;

    if (*obj->chompState != PALACE_CHOMP_ASLEEP) {
        if (obj->isVisible) {
            obj->isVisible = 0;
            obj->delay = obj->index % PALACE_ZZZ_PER_CHOMP * 30;
            obj->frame = 0.0f;
            actor->frame = obj->frame;
            actor->framePending = TRUE;
            setActorAnimFrame(actor->actor, actor->frame);
        }
    } else if (obj->delay != 0) {
        if (obj->isVisible) {
            obj->isVisible = 0;
        }
        obj->delay--;
    } else {
        if (!obj->isVisible) {
            obj->isVisible = 1;
        }
        obj->frame += obj->speed;
        if (obj->frame > 100.0f) {
            obj->frame -= 100.0f;
            obj->delay = 90;
        }
        AnimateActorBones(actor->actor);
    }
}

// .text:0x000D173C size:0x10C mapped:0x807107D0
void chompZzz_faceCamera(StadiumObject* obj) {
    Mtx inv;
    Mtx rot;
    camera_803c639c_s* cam;
    u32 i;
    f32 ang = 3.1415927f;

    cam = getDrawCamera(getCurrentDrawView());
    PSMTXInverse(cam->view, inv);
    PSMTXIdentity(rot);
    rot[0][0] = cos(ang);
    rot[0][2] = -(f32)sin(ang);
    rot[2][0] = sin(ang);
    rot[2][2] = cos(ang);
    PSMTXConcat(inv, rot, inv);
    inv[2][3] = 0.0f;
    inv[1][3] = 0.0f;
    inv[0][3] = 0.0f;
    for (i = 0; i < obj->model->actor->totalBones; i++) {
        MtxPtr m = obj->model->actor->boneArray[i]->forwardMtx;

        PSMTXConcat(inv, m, m);
    }
}

// .text:0x000D141C size:0x320 mapped:0x807104B0
void chainChomp_orientLink(PalaceChainLinkObj* obj) {
    Vec dir;
    Vec f;
    Vec e;
    Quaternion q;
    Quaternion qX;
    Quaternion qY;
    Quaternion qZ;
    Vec axisX = {1.0f, 0.0f, 0.0f};
    Vec axisY = {0.0f, 1.0f, 0.0f};
    Vec axisZ = {0.0f, 0.0f, 1.0f};
    Vec axisW = {1.0f, 0.0f, 0.0f};
    f32 angX;
    f32 angY;
    f32 angZ;
    f32 mag;
    f32 a;

    angX = angY = angZ = 0.0f;
    PSVECSubtract(&obj->to->pos, &obj->from->pos, &dir);
    f = e = dir;
    e.x = sqrt(pow(e.x, 2.0) + pow(e.z, 2.0));
    e.z = 0.0f;
    f.y = 0.0f;
    PSVECNormalize(&dir, &dir);
    mag = PSVECMag(&f);
    if (mag) {
        PSVECNormalize(&f, &f);
        a = acos(PSVECDotProduct(&axisX, &f));
        angY = a;
        if (f.z > 0.0f) {
            angY *= -1.0f;
        }
    }
    mag = PSVECMag(&e);
    if (mag) {
        PSVECNormalize(&e, &e);
        a = acos(PSVECDotProduct(&axisX, &e));
        angZ = a;
        if (e.y > 0.0f) {
            angZ *= -1.0f;
        }
    }
    if (angX || angY || angZ) {
        C_QUATRotAxisRad(&qY, &axisY, angY);
        C_QUATRotAxisRad(&qZ, &axisZ, angZ);
        if (obj->index % 2 == 0) {
            angX = 1.5707964f;
        }
        C_QUATRotAxisRad(&qX, &axisX, angX);
        q = qY;
        PSQUATMultiply(&q, &qZ, &q);
        PSQUATMultiply(&q, &qX, &q);
        PSQUATNormalize(&q, &q);
        if (!PSQUATDotProduct(&q, &q)) {
            C_QUATRotAxisRad(&q, &axisX, 0.0f);
        }
        CTRLSetQuat((Control*)obj, q.x, q.y, q.z, q.w);
    }
}

// .text:0x000D1280 size:0x19C mapped:0x80710314
void chainChomp_updateLink(PalaceChainLinkObj* obj) {
    Vec mid;
    Vec delta;
    Vec snd;
    f32 dist;
    int count;

    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        ((Control*)obj)->type = 0;
    }
    chainChomp_orientLink(obj);
    PSVECAdd(&obj->to->pos, &obj->from->pos, &mid);
    PSVECScale(&mid, 0.5f, &mid);
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_GameLogic.framesInLiveBallScene >= 0) {
        PSVECSubtract(&mid, &obj->pos, &delta);
        dist = PSVECMag(&delta);
        count = obj->framesSinceSound + 1;
        if (count < 0x100) {
            obj->framesSinceSound = count;
        }
        if (dist >= 0.3f && obj->framesSinceSound > 10) {
            memcpy(&snd, &obj->pos, sizeof(Vec));
            snd.y *= -1.0f;
            initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + PALACE_SOUND_CHAIN_LINK_CLANK, &snd, NULL, 0xE);
            obj->framesSinceSound = 0;
        }
    }
    PSVECScale(&mid, 1.0f, &obj->pos);
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetScale((Control*)obj, 0.75f, 0.75f, 0.75f);
}

// .text:0x000D127C size:0x4 mapped:0x80710310
void chainChomp_preDrawLink(StadiumObject* obj) {
    return;
}

// .text:0x000D1110 size:0x16C mapped:0x807101A4
void palaceNado_reset(PalaceNadoObj* obj) {
    f32 restYaw = TornadoPlacementConfig[obj->index].restYaw;

    palaceNado_setPosition(obj, TornadoPlacementConfig[obj->index].restPos.x, TornadoPlacementConfig[obj->index].restPos.y,
               TornadoPlacementConfig[obj->index].restPos.z, restYaw, 0.0f);
    obj->restHeight = TornadoPlacementConfig[obj->index].restPos.y;
    obj->spinSpeed = 0.0f;
    obj->bobAngle = 0.0f;
    obj->state = PALACE_NADO_IDLE;
}

// .text:0x000D1004 size:0x10C mapped:0x80710098
void palaceNado_setPosition(PalaceNadoObj* obj, f32 x, f32 y, f32 z, f32 restYaw, f32 yaw) {
    sBone* spinBone = PALACE_NADO_SPIN_BONE(obj->model);
    Vec axis = {0.0f, 1.0f, 0.0f};
    Quaternion q;

    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
    obj->yaw = yaw;
    ((Control*)obj)->type = 0;
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, restYaw, 0.0f);
    C_QUATRotAxisRad(&q, &axis, 0.017453292f * obj->yaw);
    PSQUATMultiply(&q, &obj->quat, &q);
    PSQUATNormalize(&q, &q);
    CTRLSetQuat(&spinBone->orientationCtrl, q.x, q.y, q.z, q.w);
}

// .text:0x000D0918 size:0x6EC mapped:0x8070F9AC
void palaceNado_update(StadiumObject* o) {
    PalaceNadoObj* obj = (PalaceNadoObj*)o;
    sBone* spinBone = PALACE_NADO_SPIN_BONE(obj->model);
    Vec ball;
    Vec d;
    Vec axis = {0.0f, 1.0f, 0.0f};
    Vec axisY = {0.0f, 0.0f, 1.0f};
    Vec axisZ = {1.0f, 0.0f, 0.0f};
    Vec force = {0.0f, 0.0f, 0.0f};
    Vec force2 = {0.0f, 0.0f, 0.0f};
    Quaternion q;
    f32 mag;
    f32 frameScale = FRAME_SCALE;

    obj->bobAngle += SCALE_TO_FRAME(0.03, frameScale);
    if (obj->bobAngle >= 6.2831855f) {
        obj->bobAngle = 0.0f;
    }
    obj->pos.y = 0.5 * (f32)sin(obj->bobAngle) + obj->restHeight;
    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        if (obj->state != PALACE_NADO_IDLE) {
            if (obj->state == PALACE_NADO_CARRYING) {
                setBallInactiveVariables();
                stadiumObjectCollision.hazardHitActive = 0;
                palaceNadoCarryAngle = 0.0f;
                sndFXKeyOff(tornadoVoice);
                sndFXCtrl(tornadoVoice, 7, 0);
            }
            obj->state = PALACE_NADO_IDLE;
        }
        if (tornadoVoice != -1) {
            sndFXKeyOff(tornadoVoice);
            sndFXCtrl(tornadoVoice, 7, 0);
        }
    }
    switch (obj->state) {
    case PALACE_NADO_IDLE:
        ball.x = g_Ball.ballPosition.x;
        ball.y = g_Ball.ballPosition.y;
        ball.z = g_Ball.ballPosition.z;
        PSVECSubtract(&ball, &obj->pos, &d);
        d.y = 0.0f;
        if (!((g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_WARIO) | (g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_WALUIGI) | (g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_PEACH) |
              (g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_DAISY)) &&
            PSVECMag(&d) < 5.0f && ball.y > 5.5 && ball.y < 10.0f &&
            g_Ball.AtBat_ContactResult < BALL_RESULT_TYPE_FIELDED) {
            obj->state = PALACE_NADO_SPINNING;
            obj->spinDir = obj->spinDir = (rng(2) * -2) + 1;
            obj->spinSpeed = SCALE_TO_FRAME(TornadoPlacementConfig[obj->index].spinSpeed, frameScale);
        }
        break;
    case PALACE_NADO_SPINNING:
        obj->yaw += (f32)obj->spinDir * obj->spinSpeed;
        ball.x = g_Ball.ballPosition.x;
        ball.y = 0.0f;
        ball.z = g_Ball.ballPosition.z;
        PSVECSubtract(&ball, &obj->pos, &d);
        d.y = 0.0f;
        mag = PSVECMag(&d);
        if (mag < 5.0f) {
            PSVECNormalize(&d, &d);
            PSVECScale(&d, 5.0f, &d);
            g_Ball.ballPosition.x = obj->pos.x + d.x;
            g_Ball.ballPosition.z = obj->pos.z + d.z;
            obj->state = PALACE_NADO_CARRYING;
            setValsForPlantCatches();
            stadiumObjectCollision.hazardHitActive = 1;
            obj->releaseAngle = palaceNado_pickReleaseAngle(obj);
            if (obj->releaseAngle < 0.0f) {
                obj->releaseAngle = 360.0 + obj->releaseAngle;
            }
            tornadoVoice = playStadiumHazardSound(PALACE_SOUND_TORNADO_CARRY);
        } else {
            ball.x = g_Ball.pastCoordinates[0].x;
            ball.y = 0.0f;
            ball.z = g_Ball.pastCoordinates[0].z;
            PSVECSubtract(&ball, &obj->pos, &d);
            d.y = 0.0f;
            if (mag > PSVECMag(&d)) {
                obj->state = PALACE_NADO_SLOWING;
            }
        }
        break;
    case PALACE_NADO_CARRYING:
        obj->yaw += (f32)obj->spinDir * obj->spinSpeed;
        palaceNado_carryBall(obj);
        break;
    case PALACE_NADO_SLOWING:
        obj->spinSpeed -= SCALE_TO_FRAME(TornadoPlacementConfig[obj->index].spinSpeed / 150.0f, frameScale);
        obj->yaw += (f32)obj->spinDir * obj->spinSpeed;
        if (obj->spinSpeed <= 0.0f) {
            obj->state = PALACE_NADO_IDLE;
        }
        break;
    }
    C_QUATRotAxisRad(&q, &axis, 0.017453292f * obj->yaw);
    PSQUATMultiply(&obj->quat, &q, &q);
    PSQUATNormalize(&q, &q);
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetQuat(&spinBone->orientationCtrl, q.x, q.y, q.z, q.w);
}

// .text:0x000D0854 size:0xC4 mapped:0x8070F8E8
f32 palaceNado_pickReleaseAngle(PalaceNadoObj* obj) {
    f32 base;
    f32 span;

    if (obj->spinDir > 0) {
        base = TornadoPlacementConfig[obj->index].releaseBaseForward;
        span = TornadoPlacementConfig[obj->index].releaseSpanForward;
    } else {
        base = TornadoPlacementConfig[obj->index].releaseBaseBackward;
        span = TornadoPlacementConfig[obj->index].releaseSpanBackward;
    }
    return span * (rng(1000) / 1000.0) + base;
}

// .text:0x000D0534 size:0x320 mapped:0x8070F5C8
// Moves the ball around the tornado. After a full turn it lets go once the ball passes releaseAngle.
void palaceNado_carryBall(PalaceNadoObj* obj) {
    Mtx m;
    Vec ball;
    Vec d;
    Vec a;
    Vec b;
    Vec e;
    Vec c;
    f32 angle;
    f32 zSum;
    f32 xSum;

    palaceNadoCarryAngle += obj->spinSpeed;
    ball.x = g_Ball.ballPosition.x;
    ball.y = g_Ball.ballPosition.y;
    ball.z = g_Ball.ballPosition.z;
    PSVECSubtract(&ball, &obj->pos, &d);
    d.y = 0.0f;
    e = d;
    PSMTXRotRad(m, 'Y', 0.017453292f * ((f32)obj->spinDir * obj->spinSpeed));
    PSMTXMultVec(m, &d, &d);
    if (palaceNadoCarryAngle / 360.0f >= 1.0f) {
        b.y = 0.0f;
        a.y = 0.0f;
        if (obj->spinDir > 0) {
            a.x = e.z;
            a.z = -e.x;
        } else {
            a.x = -e.z;
            a.z = e.x;
        }
        if (obj->spinDir > 0) {
            b.x = d.z;
            b.z = -d.x;
        } else {
            b.x = -d.z;
            b.z = d.x;
        }
        PSVECNormalize(&a, &a);
        PSVECNormalize(&b, &b);
        angle = acos(PSVECDotProduct(&a, &b));
        c.x = sin(0.017453292f * obj->releaseAngle);
        c.y = 0.0f;
        c.z = cos(0.017453292f * obj->releaseAngle);
        if ((f32)acos(PSVECDotProduct(&a, &c)) <= angle) {
            f32 mag;

            PSVECSubtract(&d, &e, &d);
            mag = PSVECMag(&d);
            g_Ball.physicsSubstruct.velocity.x = c.x * mag;
            g_Ball.physicsSubstruct.velocity.y = 0.0f;
            g_Ball.physicsSubstruct.velocity.z = c.z * mag;
            obj->state = PALACE_NADO_SLOWING;
            setBallInactiveVariables();
            stadiumObjectCollision.hazardHitActive = 0;
            palaceNadoCarryAngle = 0.0f;
            sndFXKeyOff(tornadoVoice);
            sndFXCtrl(tornadoVoice, 7, 0);
            tornadoVoice = -1;
            return;
        }
    }
    zSum = d.z + obj->pos.z;
    xSum = d.x + obj->pos.x;
    g_Ball.ballPosition.y = ball.y;
    g_Ball.ballPosition.x = xSum;
    g_Ball.ballPosition.z = zSum;
}

// .text:0x000D052C size:0x8 mapped:0x8070F5C0
int fn_3_D052C(void) {
    return 0;
}

// .text:0x000D0528 size:0x4 mapped:0x8070F5BC
void palaceNado_preDraw(StadiumObject* obj) {
    return;
}

// .text:0x000D0490 size:0x98 mapped:0x8070F524
// Not called.
void palaceHitMarker_queueSlot2(void) {
    int idx = (g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0) + 2;

    palaceHitMarkerStates[idx] = HIT_MARKER_QUEUED;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.x =
        g_Ball.ballPosition.x;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.y =
        -g_Ball.ballPosition.y;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.z =
        g_Ball.ballPosition.z;
}

// .text:0x000D0284 size:0x20C mapped:0x8070F318
void palaceNadoRing_update(StadiumObject* o) {
    PalaceNadoRingObj* obj = (PalaceNadoRingObj*)o;
    u8 state = obj->nado->state;
    f32 ang;
    int a;

    if (state == PALACE_NADO_IDLE) {
        if (obj->isVisible) {
            obj->isVisible = 0;
        }
        if (obj->alpha != 0xFF) {
            obj->alpha = 0xFF;
        }
        if (1.0 != obj->radius) {
            obj->radius = 1.0f;
        }
    } else {
        if (!obj->isVisible) {
            obj->isVisible = 1;
        }
        CTRLSetRotation((Control*)obj, 0.0f, obj->nado->yaw, 0.0f);
        ang = 0.017453292f * (f32)(rand() % 360);
        obj->offsetX = obj->radius * (f32)cos(ang);
        obj->offsetZ = obj->radius * (f32)sin(ang);
        CTRLSetTranslation((Control*)obj, obj->basePos.x + obj->offsetX, 0.0f, obj->basePos.z + obj->offsetZ);
        if (state == PALACE_NADO_SLOWING) {
            a = obj->alpha;
            a -= 1.7f;
            if (a < 0) {
                a = 0;
            }
            obj->alpha = a;
            obj->radius -= 0.006666666666666667;
            if (obj->radius < 0.0f) {
                obj->radius = 0.0f;
            }
        }
    }
}

// .text:0x000D0280 size:0x4 mapped:0x8070F314
void palaceNadoRing_preDraw(StadiumObject* obj) {
    return;
}

// .text:0x000D00D0 size:0x1B0 mapped:0x8070F164
void palaceNadoSand_update(StadiumObject* o) {
    PalaceNadoSandObj* obj = (PalaceNadoSandObj*)o;
    Vec v;
    u8 state = obj->nado->state;
    Control* ctrl = (Control*)obj->ring;

    if (state == PALACE_NADO_IDLE) {
        if (obj->isVisible) {
            obj->isVisible = 0;
        }
        if (obj->alpha != 0xFF) {
            obj->alpha = 0xFF;
        }
        if (obj->particles != NULL) {
            freeParticleEffect(obj->particles);
            obj->particles = NULL;
        }
    } else {
        if (!obj->isVisible) {
            obj->isVisible = 1;
        }
        if (obj->particles == NULL) {
            obj->particles = allocParticleEffect(palaceNadoSand_updateParticles, PARTICLE_PRIORITY_DEFAULT, 0, 0x1E, 0, 1);
            if (obj->particles != NULL) {
                palaceNadoSand_initParticles(obj);
            }
        }
        CTRLSetRotation((Control*)obj, 0.0f, obj->nado->yaw, 0.0f);
        if (state == PALACE_NADO_SLOWING) {
            obj->alpha = (f32)obj->alpha - 1.7f;
            if ((f32)obj->alpha > 253.3f) {
                obj->alpha = 0;
            }
        }
    }
    CTRLGetTranslation(ctrl, &v.x, &v.y, &v.z);
    CTRLSetTranslation((Control*)obj, v.x, v.y, v.z);
}

// .text:0x000D00CC size:0x4 mapped:0x8070F160
void palaceNadoSand_preDraw(StadiumObject* obj) {
    return;
}

// .text:0x000CFD58 size:0x374 mapped:0x8070EDEC
void palaceNadoSand_initParticles(PalaceNadoSandObj* obj) {
    HazardParticleGroup* effect = obj->particles;
    HazardParticle* p = effect->particles;
    s32 i;
    f32 angle;
    s32 alpha;

    effect->owner = obj;
    effect->texture = palaceTextures[0];
    for (i = 0; p != NULL; i++, p = p->next) {
        angle = 360.0 * (i % 5) / 5.0;
        angle += -obj->nado->spinDir * (i / 5) * 10;
        angle = 0.017453292f * angle;
        p->startPos.x = p->pos.x = 6.0f * cosf_kludge(angle) + obj->nado->pos.x;
        p->startPos.y = p->pos.y = 0.0f;
        p->startPos.z = p->pos.z = 6.0f * sinf_kludge(angle) + obj->nado->pos.z;
        rand();
        p->vel.x = 0.0f;
        p->vel.y = 0.03f;
        p->vel.z = 0.0f;
        p->life = (i / 5 + 1) * 5;
        p->pos.x += p->vel.x * (30 - p->life);
        p->pos.y += p->vel.y * (30 - p->life);
        p->pos.z += p->vel.z * (30 - p->life);
        p->sizeX = p->sizeY = 3.0 + 3.0 * ((30 - p->life) / 30.0f);
        p->colorR = p->colorG = p->colorB = 255;
        alpha = 255.0f + -255.0f * ((30 - p->life) / 30.0f);
        if (alpha < 0) {
            alpha = 0;
        }
        p->alpha = alpha;
        p->delay = 0;
        p->texIndex = PALACE_TEX_SAND_PUFF;
        p->_4E = 0;
    }
}

// .text:0x000CFB44 size:0x214 mapped:0x8070EBD8
BOOL palaceNadoSand_updateParticles(HazardParticleGroup* effect) {
    HazardParticle* p = effect->particles;
    PalaceNadoSandObj* owner = (PalaceNadoSandObj*)effect->owner;

    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    do {
        if (p->delay <= 0 && p->life != 0) {
            int a;

            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, effect->texture);
            p->sizeX += 0.1;
            if (p->sizeX < 0.0f) {
                p->sizeX = 0.0f;
            }
            p->sizeY += 0.1;
            if (p->sizeY < 0.0f) {
                p->sizeY = 0.0f;
            }
            a = p->alpha;
            a -= 8;
            if (a < 0) {
                a = 0;
            }
            p->alpha = a;
            p->pos.x += p->vel.x;
            p->pos.y -= p->vel.y;
            p->pos.z += p->vel.z;
            p->life--;
        }
        p->delay--;
        if (p->life == 0) {
            palaceNadoSand_respawnParticle(p, effect);
        }
        p = p->next;
    } while (p != NULL);
    if (owner->nado->state == PALACE_NADO_IDLE) {
        owner->particles = NULL;
        return 1;
    }
    return 0;
}

// .text:0x000CFAB4 size:0x90 mapped:0x8070EB48
void palaceNadoSand_respawnParticle(HazardParticle* p, HazardParticleGroup* effect) {
    PalaceNadoRingObj* ring = ((PalaceNadoSandObj*)effect->owner)->ring;

    p->pos.x = p->startPos.x;
    p->pos.y = p->startPos.y;
    p->pos.z = p->startPos.z;
    p->sizeX = p->sizeY = 3.0 * ring->radius;
    p->colorR = p->colorG = p->colorB = 255;
    p->alpha = 255.0 * ring->radius;
    p->life = 30;
    p->delay = 0;
}

// .text:0x000CFA8C size:0x28 mapped:0x8070EB20
void palaceTree_update(StadiumObject* obj) {
    AnimateActorBones(obj->model->actor);
}

// .text:0x000CFA88 size:0x4 mapped:0x8070EB1C
void palaceTree_preDraw(StadiumObject* obj) {
    return;
}

// .text:0x000CF930 size:0x158 mapped:0x8070E9C4
void palaceSandStar_update(PalaceStarObj* obj) {
    MorphEffect* morph = obj->morph;
    u16 endFrame;
    f32 rate;
    f32 step;

    if (morph != NULL) {
        endFrame = morph->ctl.track.duration;
        rate = morph->ctl.speed;
        if (morph->ctl.time == (f32)endFrame) {
            CTRLSetTranslation((Control*)obj, sandStarPlacementConfig[obj->index].pos.x, 5.0f,
                               sandStarPlacementConfig[obj->index].pos.z);
            obj->morph = NULL;
            obj->isVisible = 0;
        }
        step = 255.0f / ((f32)endFrame / rate);
        if ((f32)obj->alpha <= step) {
            obj->alpha = 0;
        } else {
            obj->alpha -= step;
        }
    }
    if (obj->particles != NULL && obj->particles->update == NULL) {
        obj->particles = NULL;
    }
}

// .text:0x000CF92C size:0x4 mapped:0x8070E9C0
void palaceSandStar_preDraw(StadiumObject* obj) {
    return;
}

// .text:0x000CF72C size:0x200 mapped:0x8070E7C0
void palaceSandStar_ballHit(int idx, int collisionType, void* hit) {
    PalaceStarObj* obj = (PalaceStarObj*)(stadiumObjectCollision.objects + idx);
    Vec trans;
    Vec ballPos;
    Vec pos;

    if (g_Ball.AtBat_ContactResult < BALL_RESULT_TYPE_FIELDED && obj->awarded != 1) {
        if (inningSetting.starSkillsSetting != 0) {
            CTRLGetTranslation((Control*)obj, &trans.x, &trans.y, &trans.z);
            stadiumStar_award(trans.x, trans.y - 5.0f, trans.z);
            obj->awarded = TRUE;
        }
        if (obj->particles != NULL) {
            freeParticleEffect(obj->particles);
            obj->particles = NULL;
        }
        obj->particles = allocParticleEffect(palaceSandStar_updateBurst, PARTICLE_PRIORITY_DEFAULT, 0, 0x1E, 1, 0);
        if (obj->particles != NULL) {
            ballPos.x = g_Ball.ballPosition.x;
            ballPos.y = g_Ball.ballPosition.y;
            ballPos.z = g_Ball.ballPosition.z;
            pos = ballPos;
            palaceSandStar_initBurst(obj, pos);
        }
        obj->morph = &sandStarMorphs[obj->index];
        selectMorphTrack(obj->morph, 0, 0);
        obj->morph->ctl.loopsLeft = 1;
        obj->morph->cur = -1;
        playStadiumHazardSound(PALACE_SOUND_SAND_STAR_HIT);
    }
}

// .text:0x000CF278 size:0x4B4 mapped:0x8070E30C
void palaceSandStar_initBurst(PalaceStarObj* obj, Vec pos) {
    HazardParticleGroup* effect = obj->particles;
    HazardParticle* p = effect->particles;
    u32 j;
    u32 i;
    f32 angle;
    f32 c;

    effect->texture = palaceTextures[0];
    effect->burstFramesLeft = 100;
    effect->owner = obj;
    i = 0;
    j = 0;
    for (; p != NULL; i++, p = p->next) {
        if (i < 10) {
            p->sizeX = p->sizeY = 0.1f;
            angle = 0.017453292f * (rand() % 360);
            p->vel.x = 0.01 * cosf_kludge(angle);
            p->vel.z = 0.01 * sinf_kludge(angle);
            p->vel.y = -0.01f;
            p->pos.x = pos.x + (rand() % 200 - 100) / 100.0f;
            p->pos.y = -pos.y;
            p->pos.z = pos.z + (rand() % 200 - 100) / 100.0f;
            p->delay = 0;
            p->colorR = p->colorG = p->colorB = 255;
            p->alpha = 0;
            p->isRingPuff = FALSE;
            p->life = 30;
        } else {
            p->sizeX = p->sizeY = 0.1f;
            angle = 0.017453292f * (18.0f * j + rand() % 33 - 16.0f);
            p->vel.x = 0.02 * cosf_kludge(angle);
            p->vel.z = 0.02 * sinf_kludge(angle);
            p->vel.y = -0.01f;
            c = cosf_kludge(angle);
            c = 3.0 * c + (rand() % 100 - 50) / 100.0f;
            p->pos.x = c + sandStarPlacementConfig[obj->index].pos.x;
            p->pos.y = -sandStarPlacementConfig[obj->index].pos.y;
            c = sinf_kludge(angle);
            c = 3.0 * c + (rand() % 100 - 50) / 100.0f;
            p->pos.z = c + sandStarPlacementConfig[obj->index].pos.z;
            p->delay = 15;
            p->colorR = p->colorG = p->colorB = 255;
            p->alpha = 0;
            p->isRingPuff = TRUE;
            p->life = 45;
            j++;
        }
        p->texIndex = PALACE_TEX_SAND_PUFF;
        p->_4E = 0;
    }
}

// .text:0x000CEFA8 size:0x2D0 mapped:0x8070E03C
BOOL palaceSandStar_updateBurst(HazardParticleGroup* effect) {
    HazardParticle* p;

    p = effect->particles;
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
#if VERSION >= VERSION_EU
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
#endif
    do {
        if (p->delay <= 0 && p->life != 0) {
            if (!p->isRingPuff) {
                palaceSandStar_updateImpactPuff(p, effect->texture);
            } else {
                palaceSandStar_updateRingPuff(p, effect->texture);
            }
            p->life -= HAZARDS_ANIMATE;
        }
        p->delay -= HAZARDS_ANIMATE;
        p = p->next;
    } while (p != NULL);
    effect->burstFramesLeft -= HAZARDS_ANIMATE;
    return !effect->burstFramesLeft;
}

// .text:0x000CEE5C size:0x14C mapped:0x8070DEF0
void palaceSandStar_updateImpactPuff(HazardParticle* p, u32 arg) {
    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, arg);
    if (HAZARDS_ANIMATE) {
        if (-p->delay < 5) {
            p->sizeX += 0.38;
            p->sizeY += 0.38;
            p->alpha += 34.0;
        } else {
            p->alpha += -6.8;
        }
        p->pos.x = p->pos.x + p->vel.x;
        p->pos.y = p->pos.y + p->vel.y;
        p->pos.z = p->pos.z + p->vel.z;
    }
}

// .text:0x000CED40 size:0x11C mapped:0x8070DDD4
void palaceSandStar_updateRingPuff(HazardParticle* p, u32 arg) {
    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, arg);
    if (HAZARDS_ANIMATE) {
        if (-p->delay < 5) {
            p->sizeX += 0.38;
            p->sizeY += 0.38;
            p->alpha += 34.0;
        } else {
            p->alpha -= 4;
        }
        p->pos.x = p->pos.x + p->vel.x;
        p->pos.y = p->pos.y + p->vel.y;
        p->pos.z = p->pos.z + p->vel.z;
    }
}

// .text:0x000CED3C size:0x4 mapped:0x8070DDD0
void palaceDust_update(StadiumObject* obj) {
    return;
}

// .text:0x000CED38 size:0x4 mapped:0x8070DDCC
void palaceDust_preDraw(StadiumObject* obj) {
    return;
}

// .text:0x000CED34 size:0x4 mapped:0x8070DDC8
void fn_3_CED34(void) {
    return;
}

// .text:0x000CED30 size:0x4 mapped:0x8070DDC4
void fn_3_CED30(void) {
    return;
}

// .text:0x000CEC98 size:0x98 mapped:0x8070DD2C
// Not called.
void palaceHitMarker_queueSlot8(void) {
    int idx = (g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy != 0) + 8;

    palaceHitMarkerStates[idx] = HIT_MARKER_QUEUED;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.x =
        g_Ball.ballPosition.x;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.y =
        -g_Ball.ballPosition.y;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.z =
        g_Ball.ballPosition.z;
}

// .text:0x000CEBBC size:0xDC mapped:0x8070DC50
void palaceHitMarker_setScreenPos(Vec* p, int idx) {
    s16 sx;
    s16 sy;

    worldToScreen(p->x, p->y, p->z, &sx, &sy);
    UI_RECORD(palaceHitMarkerScene, idx)->pos.x = sx;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.y = sy;
    UI_RECORD(palaceHitMarkerScene, idx)->pos.z = 0.0f;
}

// .text:0x000CE954 size:0x268 mapped:0x8070D9E8
void palaceHitMarker_update(void) {
    u8* state = palaceHitMarkerStates;
    Vec* v = palaceHitMarkerPositions;
    MenuScene* item = (MenuScene*)currentDrawingItem;
    int i;

    for (i = 0; i < 10; i++, state++, v++) {
        switch (*state) {
        case HIT_MARKER_QUEUED: {
            s16 sy;
            s16 sx;
            worldToScreen(v->x, v->y, v->z, &sx, &sy);
            UI_RECORD(palaceHitMarkerScene, i)->pos.x = sx;
            UI_RECORD(palaceHitMarkerScene, i)->pos.y = sy;
            UI_RECORD(palaceHitMarkerScene, i)->pos.z = 0.0f;
            UI_RECORD(item, i)->frame = 0;
            UI_RECORD(item, i)->flags |= UI_FLAG_VISIBLE;
            *state = HIT_MARKER_PLAYING;
            break;
        }
        case HIT_MARKER_PLAYING: {
            s16 sy;
            s16 sx;
            worldToScreen(v->x, v->y, v->z, &sx, &sy);
            UI_RECORD(palaceHitMarkerScene, i)->pos.x = sx;
            UI_RECORD(palaceHitMarkerScene, i)->pos.y = sy;
            UI_RECORD(palaceHitMarkerScene, i)->pos.z = 0.0f;
            {
                int diff = UI_RECORD_ANIM_DONE - UI_RECORD(item, i)->animResult;
                BOOL isZero = diff ? 0 : 1;
                if (isZero) {
                    UI_RECORD(item, i)->flags &= ~UI_FLAG_VISIBLE;
                    *state = HIT_MARKER_OFF;
                }
            }
            break;
        }
        }
    }
    if (palaceHitMarkersStopRequested != 0) {
        removeCurrentDrawingItem();
        removeGraphicsElementFromScene((DrawingSceneStruct*)palaceHitMarkerScene);
        palaceHitMarkersStopRequested = 0;
    }
}

// .text:0x000CE8E4 size:0x70 mapped:0x8070D978
void palaceFlame_spawnAll(void) {
    HazardParticleGroup* emitter;
    u32 i;

    for (i = 0; i < PALACE_FLAME_COUNT; i++) {
        emitter = allocParticleEffect(palaceFlame_update, PARTICLE_PRIORITY_DEFAULT, 0, 0x15, 1, 0);
        if (emitter != NULL) {
            palaceFlame_init(emitter, i);
        }
    }
}

// .text:0x000CE56C size:0x378 mapped:0x8070D600
void palaceFlame_init(HazardParticleGroup* emitter, u8 flameIndex) {
    HazardParticle* p;
    int i;
    f32 ang;
    f32 alpha;

    p = emitter->particles;
    emitter->texture = palaceTextures[0];
    emitter->origin = palaceFlamePositions[flameIndex];
    emitter->flameIndex = flameIndex;
    emitter->_25 = 1;
    alpha = 255.0f;
    i = 0;
    for (; p != NULL; p = p->next) {
        ang = 0.017453292f * (f32)(rand() % 360);
        p->vel.x = 0.01 * cosf_kludge(ang);
        p->vel.z = 0.01 * sinf_kludge(ang);
        p->vel.y = 0.12f;
        p->delay = i * 4;
        p->size = 0.5f;
        p->size = p->size + (f64)((u32)rand() % 2500) / 1000.0;
        p->sizeX = 2.0 * p->size;
        p->sizeY = 6.0 * p->size;
        p->growthRate = (f64)(rand() % 101) / 100.0;
        p->pos.x = emitter->origin.x;
        p->pos.y = emitter->origin.y;
        p->pos.z = emitter->origin.z;
        p->alphaLevel = alpha;
        p->alpha = alpha;
        p->lifeSpan = p->life = rand() % 24 + 72;
        p->texIndex = PALACE_TEX_FLAME;
        p->_4E = 0;
        p->index = i;
        i++;
    }
}

// .text:0x000CDFA4 size:0x5C8 mapped:0x8070D038
BOOL palaceFlame_update(HazardParticleGroup* emitter) {
    HazardParticle* p;

    p = emitter->particles;
    if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B && g_GameLogic.gameStatus <= GAME_STATUS_MINIGAME_READY) {
        return 0;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
        if (palaceFlame_isOnScreen(emitter->origin, 6.0f, 4.0f) == 0) {
            return 0;
        }
    }
    sortParticleGroupByDepth((struct ParticleGroup*)emitter);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    do {
        if (p->delay <= 0 && p->life != 0) {
            if (p->index % 3 == 0) {
                GXSetBlendMode(GX_BM_SUBTRACT, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
                palaceFlameColor = palaceFlameShadeColor;
            } else {
                GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
                palaceFlameColor = palaceFlameGlowColor;
            }
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, emitter->texture);
            if ((u32)getCurrentDrawView() == 0) {
                palaceFlame_updateParticle(p);
            }
        }
        p->delay -= (getCurrentDrawView() == 0);
        if (p->life == 0) {
            palaceFlame_respawnParticle(p, emitter);
        }
        p = p->next;
    } while (p != NULL);
    emitter->_25 = 1;
    return 0;
}

// .text:0x000CDD90 size:0x214 mapped:0x8070CE24
void palaceFlame_updateParticle(HazardParticle* p) {
    p->sizeX = p->growthRate * (4.0 * p->size / p->lifeSpan) + p->sizeX;
    p->sizeY = p->growthRate * (-2.0 * p->size / p->lifeSpan) + p->sizeY;
    p->alphaLevel = p->alphaLevel + -255.0f / (f32)p->lifeSpan;
    if (p->alphaLevel < 0.0f) {
        p->alphaLevel = 0.0f;
    }
    p->alpha = p->alphaLevel;
    p->colorR = palaceFlameColor[0] * (p->alpha / 255.0);
    p->colorG = palaceFlameColor[1] * (p->alpha / 255.0);
    p->colorB = palaceFlameColor[2] * (p->alpha / 255.0);
    p->pos.x = p->pos.x + p->vel.x;
    p->pos.y = p->pos.y - p->vel.y;
    p->pos.z = p->pos.z + p->vel.z;
    p->life--;
}

// .text:0x000CDB48 size:0x248 mapped:0x8070CBDC
void palaceFlame_respawnParticle(HazardParticle* p, HazardParticleGroup* emitter) {
    f32 ang;
    f32 alpha;

    ang = 0.017453292f * (f32)(rand() % 360);
    p->vel.x = 0.01 * cosf_kludge(ang);
    p->vel.z = 0.01 * sinf_kludge(ang);
    p->vel.y = 0.12f;
    p->size = 0.5f;
    p->size = p->size + (f64)((u32)rand() % 2500) / 1000.0;
    p->sizeX = 2.0 * p->size;
    p->sizeY = 6.0 * p->size;
    p->growthRate = (f64)(rand() % 101) / 100.0;
    alpha = 255.0f;
    p->lifeSpan = p->life = rand() % 24 + 72;
    p->pos.x = emitter->origin.x;
    p->pos.y = emitter->origin.y;
    p->pos.z = emitter->origin.z;
    p->alphaLevel = alpha;
    p->alpha = alpha;
    p->life = p->lifeSpan;
    p->delay = 0;
}

// .text:0x000CD968 size:0x1E0 mapped:0x8070C9FC
E(u8, BOOL) palaceFlame_isOnScreen(Vec pos, f32 width, f32 height) {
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

// .text:0x000CD958 size:0x10 mapped:0x8070C9EC
void palaceHitMarker_stop(void) {
    palaceHitMarkersStopRequested = 1;
}

// .text:0x000CCC24 size:0xD34 mapped:0x8070BCB8
// Loads the objects for Chain Chomp Sprint, which plays in this stadium: one chomp and the trees.
void ccs_loadPalaceObjects(void** files, u32* ids) {
    StadiumObject* o;
    StadiumObject* entry;
    StadiumObject* obj;
    PalaceChompObj* chomp;
    u32 treeCount;
    u32 i;
    u32 idx;
    u32 propCount;
    StadiumObject* objects;
    u32 firstTreeActor;
    u32 count;
    u8 done = FALSE;
    u32 linkActor;
    u32 j;

    for (treeCount = 0; treeCount < PALACE_TREE_MAX; treeCount++) {
        if (palaceTreePlacements[treeCount].type == PALACE_OBJ_END) {
            break;
        }
    }
    propCount = treeCount + 5;
    stadiumObjectCollision.propCount = propCount;
    hugeAnimStruct.actorTables[3] = ActorObjectInitTable(propCount);

    idx = 0;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[1]], 0, 0);
    idx++;
    for (i = 0; i < PALACE_ZZZ_PER_CHOMP; i++, idx++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[3]], 0, 0);
        actorSetAnimBank(&hugeAnimStruct.actorTables[3]->entries[idx], (u32)files[ids[3] + 2]);
    }
    linkActor = idx;
    initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[4]], 0, 0);
    idx++;
    firstTreeActor = idx;
    for (i = 0; i < treeCount; idx++, i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[3], idx, idx, files[ids[8]], 0, 0);
        actorSetAnimBank(&hugeAnimStruct.actorTables[3]->entries[idx], (u32)files[ids[8] + 2]);
    }
    for (i = 0; i < propCount; i++) {
        storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }
    if (files[ids[15]] != NULL && files[ids[17]] != NULL) {
        relocateMorphFile(files[ids[15]]);
        bindMorphTracksToActor(files[ids[15]], &hugeAnimStruct.actorTables[3]->entries[0]);
        chompMorphs[0].header = files[ids[17]];
        bindMorphFile(files[ids[15]], &chompMorphs[0]);
        selectMorphTrack(&chompMorphs[0], 0, 1);
    }
    registerUIContainer(files[ids[25]], files[ids[24]], 5);
    palaceHitMarkerScene = (MenuScene*)insertSceneTask(palaceHitMarker_update, 2);
    addGraphicsElementToScene((DrawingSceneStruct*)palaceHitMarkerScene, warioPalaceRecords);
    chainChomp_initChains();

    stadiumObjectCollision.objectCount = PALACE_OBJECT_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(32, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(32, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
    // BUG: clears 0x28D4 of the 0x3CB8 bytes, so the last objects keep what was on the heap.
#ifdef __MWERKS__
    memset(obj = stadiumObjectCollision.objects, 0, 0x28D4);
#else
    memset(obj = stadiumObjectCollision.objects, 0, PALACE_OBJECT_COUNT * sizeof(StadiumObject));
#endif
    palaceFirstChomp = 0;
    ((PalaceChompObj*)obj)->links = ccsChompChainLinks;
    obj->model = &hugeAnimStruct.actorTables[3]->entries[0];
    obj->triangles = files[ids[13]];
    obj->update = (StadiumObjectCallback)ccsChompModel_update;
    obj->onHit = NULL;
    obj->hasCollision = 0;
    obj->fadeByDepth = TRUE;
    obj->index = 0;
    obj->alpha = 0xFF;
    obj->preDraw = (StadiumObjectCallback)ccsChompModel_setEyeTexture;
    obj->effect = (MorphEffect*)&chompMorphs[0];
    obj->facesCamera = 0;
    obj->cameraBone = -1;
    obj->drawPass = 1;
    chomp = (PalaceChompObj*)obj;
    ccsChompModel_reset(chomp);
    ((Control*)obj)->type = 0;
    chomp->state = 0xFF; // matches no chompState, so the first update sets the animation
    palaceChompCount++;

    o = obj + 1;
    entry = o;
    count = 1;
    for (i = 0; i < PALACE_ZZZ_PER_CHOMP; i++) {
        objects = stadiumObjectCollision.objects;
        entry->type = PALACE_OBJ_ZZZ;
        o->model = &hugeAnimStruct.actorTables[3]->entries[i + 1];
        o->triangles = NULL;
        o->update = (StadiumObjectCallback)chompZzz_update;
        o->onHit = NULL;
        o->isVisible = FALSE;
        o->hasCollision = 0;
        ((PalaceZzzObj*)entry)->speed = o->model->speed;
        o->fadeByDepth = FALSE;
        ((Control*)o)->type = 0;
        CTRLSetScale((Control*)o, 0.75f, 0.75f, 0.75f);
        o->alpha = 0xFF;
        o->preDraw = chompZzz_faceCamera;
        o->effect = NULL;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        ((PalaceZzzObj*)entry)->chompState = &((PalaceChompObj*)objects)->state;
        entry->index = i;
        ((PalaceZzzObj*)entry)->delay = i % PALACE_ZZZ_PER_CHOMP * 30;
        ((PalaceZzzObj*)entry)->_AD = 0;
        count++;
        entry = ++o;
    }

    for (i = 0; i < 3; i++) {
        ((PalaceChainLinkObj*)entry)->from = &ccsChompChainLinks[i];
        ((PalaceChainLinkObj*)entry)->to = &ccsChompChainLinks[i + 1];
        entry->type = PALACE_OBJ_CHAIN_LINK;
        o->model = &hugeAnimStruct.actorTables[3]->entries[linkActor];
        o->triangles = NULL;
        o->update = (StadiumObjectCallback)chainChomp_updateLink;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = 0;
        o->fadeByDepth = TRUE;
        ((Control*)o)->type = 0;
        memset(&((PalaceChainLinkObj*)o)->pos, 0, sizeof(Vec));
        o->alpha = 0xFF;
        o->preDraw = chainChomp_preDrawLink;
        o->effect = NULL;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        entry->index = i;
        entry = ++o;
        count++;
    }

    for (i = 0; i < PALACE_TREE_MAX; i++, o++, count++) {
        if (palaceTreePlacements[i].type == PALACE_OBJ_END) {
            done = TRUE;
        }
        if (done) {
            for (j = i; j < PALACE_TREE_MAX + 1; j++) {
                palaceTreePlacements[j].type = PALACE_OBJ_END;
            }
            break;
        }
        o->type = palaceTreePlacements[i].type;
        ((PalaceTreeObj*)o)->phase = i * 30;
        o->model = &hugeAnimStruct.actorTables[3]->entries[firstTreeActor + i];
        o->triangles = NULL;
        o->update = palaceTree_update;
        o->onHit = NULL;
        o->isVisible = TRUE;
        o->hasCollision = o->isVisible && o->triangles != NULL;
        ((Control*)o)->type = 0;
        CTRLSetScale((Control*)o, palaceTreePlacements[i].scale.x, palaceTreePlacements[i].scale.y, palaceTreePlacements[i].scale.z);
        CTRLSetTranslation((Control*)o, palaceTreePlacements[i].pos.x, palaceTreePlacements[i].pos.y, palaceTreePlacements[i].pos.z);
        CTRLSetRotation((Control*)o, 0.0f, -palaceTreePlacements[i].rotY, 0.0f);
        o->fadeByDepth = FALSE;
        o->alpha = 0xFF;
        o->effect = NULL;
        o->preDraw = palaceTree_preDraw;
        o->facesCamera = FALSE;
        o->cameraBone = -1;
        o->drawPass = 1;
        done = FALSE;
    }

    if (stadiumObjectCollision.objectCount > count) {
        for (i = count; i < stadiumObjectCollision.objectCount; i++, o++) {
            o->type = PALACE_OBJ_NONE;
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
        }
    }
    stadiumObjectCollision.hazardBoxes = NULL;
#if VERSION >= VERSION_JP // the demos don't stop the hit markers when the stadium is unloaded
    setStadiumCleanupFunc(palaceHitMarker_stop);
#endif
}

// .text:0x000CC81C size:0x408 mapped:0x8070B8B0
void ccs_resetPalaceObjects(void) {
    PalaceChompObj* obj;
    u32 i;

    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        obj = (PalaceChompObj*)&stadiumObjectCollision.objects[i];
        if (stadiumObjectCollision.objects[i].type == PALACE_OBJ_CHOMP) {
            ccsChompModel_reset(obj);
            break;
        }
    }
    ccsChompModel_resetZzz();
    palaceFlame_spawnAll();
}

// .text:0x000CC5C4 size:0x258 mapped:0x8070B658
void ccsChompModel_reset(PalaceChompObj* obj) {
    obj->state = g_Minigame.ccs.chompState;
    selectMorphTrack(obj->effect, 0, 2);
    obj->priorState = obj->state;
    obj->isVisible = TRUE;
    ((Control*)obj)->type = 0;
    CTRLSetScale((Control*)obj, 0.75f, 0.75f, 0.75f);
    obj->pos.x = g_Minigame.ccs.chompPos.x;
    obj->pos.y = g_Minigame.ccs.chompPos.y;
    obj->pos.z = g_Minigame.ccs.chompPos.z;
    // BUG: this is in radians, but yaw is in degrees. ccsChompModel_update converts it.
    obj->yaw = shortAngleToRad(g_Minigame.ccs.chompYaw);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    ccsChompModel_initChain();
    ccsChompModel_layOutChain(obj);
}

// .text:0x000CC438 size:0x18C mapped:0x8070B4CC
void ccsChompModel_initChain(void) {
    f32 t;

    chainChompPhysicsParams.restLength = 1.755f;
    chainChompPhysicsParams.restitution = 0.5f;
    chainChompPhysicsParams.stiffness = 300.0f;
    chainChompPhysicsParams.damping = 20.0f;
    chainChompPhysicsParams.groundFriction = 1.5f;
    chainChompPhysicsParams.dragCoefficient = 0.001f;
    chainChompPhysicsParams.stepsPerFrame = 8;
    t = 1.0f / chainChompPhysicsParams.stepsPerFrame;
    chainChompPhysicsParams.timeStep = t / 60.0f;
    chainChompPhysicsParams.timeStepSquared = chainChompPhysicsParams.timeStep * chainChompPhysicsParams.timeStep;
    chainChompPhysicsParams.halfInverseTimeStep = 1.0f / (2.0f * chainChompPhysicsParams.timeStep);
    ccsChompModel_initLinks(ccsChompChainLinks);
}

// .text:0x000CC354 size:0xE4 mapped:0x8070B3E8
void ccsChompModel_initLinks(StadiumLink* links) {
    StadiumLink* link;
    u32 i;

    if (links != NULL) {
        for (i = 0, link = links; i < 4; i++, link++) {
            if (i == 3) {
                link->weight = chompChainLinkWeight;
                link->radius = 0.504375f;
                link->pinned = 1;
            } else {
                link->weight = chompChainLinkWeight;
                link->radius = 0.504375f;
            }
            link->mobility = 1.0f / link->weight;
            memset(&link->pos, 0, 0x18);
            memset(&link->vel, 0, sizeof(Vec));
            memset(&link->accel, 0, sizeof(Vec));
        }
    }
}

// .text:0x000CC1D4 size:0x180 mapped:0x8070B268
void ccsChompModel_resetZzz(void) {
    Mtx m;
    Vec v;
    StadiumObject* obj;
    ActorObjectEntry* actor;
    u32 i;
    u32 first;
    f32 ang;

    // BUG: converts to radians twice, so the Zs hardly turn with the chomp.
    ang = shortAngleToRad(g_Minigame.ccs.chompYaw);
    PSMTXRotRad(m, 'Y', 0.017453292f * -ang);
    v.x = 4.5f;
    v.y = 9.0f;
    v.z = 0.0f;
    PSMTXMultVec(m, &v, &v);
    for (first = 0; first < stadiumObjectCollision.objectCount; first++) {
        if (stadiumObjectCollision.objects[first].type == PALACE_OBJ_ZZZ) {
            break;
        }
    }
    for (i = first; i < first + PALACE_ZZZ_PER_CHOMP; i++) {
        obj = &stadiumObjectCollision.objects[i];
        CTRLSetTranslation((Control*)obj, g_Minigame.ccs.chompPos.x + v.x, g_Minigame.ccs.chompPos.y - v.y, g_Minigame.ccs.chompPos.z + v.z);
        actor = obj->model;
        ((PalaceZzzObj*)obj)->delay = i % PALACE_ZZZ_PER_CHOMP * 30;
        ((PalaceZzzObj*)obj)->frame = 0.0f;
        actor->frame = ((PalaceZzzObj*)obj)->frame;
        actor->framePending = TRUE;
        setActorAnimFrame(actor->actor, actor->frame);
    }
}

// .text:0x000CBF80 size:0x254 mapped:0x8070B014
void ccsChompModel_layOutChain(PalaceChompObj* obj) {
    Vec v;
    Vec w;
    Mtx m;
    Control ctrl;
    u32 i;
    f32 t;
    f32 a;
    f32 dz;

    v = chompChainAttachOffset;
    v.y = -4.5f;
    ctrl.type = 0;
    CTRLSetRotation(&ctrl, 0.0f, obj->yaw, 0.0f);
    CTRLBuildMatrix(&ctrl, m);
    PSMTXMultVec(m, &v, &v);
    v.y *= -1.0f;
    v.x = v.x + obj->pos.x;
    v.y = v.y + obj->pos.y;
    v.z = v.z + obj->pos.z;
    w = v;
    for (i = 4; i != 0; i--) {
        obj->links[i - 1].pos.x = w.x;
        obj->links[i - 1].pos.y = w.y;
        w.y = w.y - 2.4f;
        obj->links[i - 1].pos.z = w.z;
        if ((f64)w.y - 0.15000000223517418 < 0.0) {
            t = (f32)(0.15000000223517418 - w.y) / 2.4f;
            a = acos(t);
            t = cos(a);
            dz = 2.4f * t;
            w.y = 0.15f;
            w.z = w.z + dz;
        }
    }
    for (i = 0; i < 4; i++) {
        obj->links[i].prevPos = obj->links[i].pos;
        memset(&obj->links[i].vel, 0, sizeof(Vec));
        memset(&obj->links[i].accel, 0, sizeof(Vec));
    }
}

// .text:0x000CBC18 size:0x368 mapped:0x8070ACAC
void ccsChompModel_update(PalaceChompObj* obj) {
    obj->pos.x = g_Minigame.ccs.chompPos.x;
    obj->pos.y = g_Minigame.ccs.chompPos.y;
    obj->pos.z = g_Minigame.ccs.chompPos.z;
    obj->yaw = -(57.29578f * shortAngleToRad(g_Minigame.ccs.chompYaw));
    CTRLSetTranslation((Control*)obj, obj->pos.x, -obj->pos.y, obj->pos.z);
    CTRLSetRotation((Control*)obj, 0.0f, obj->yaw, 0.0f);
    ccsChompModel_updateChain(obj);
    if (g_Minigame.ccs.chompState != obj->state) {
        obj->state = g_Minigame.ccs.chompState;
        ccsChompModel_setAnimForState(obj);
        ccsChompModel_layOutChain(obj);
    }
}

// .text:0x000CBAFC size:0x11C mapped:0x8070AB90
void ccsChompModel_updateChain(PalaceChompObj* obj) {
    StadiumLink* lastLink = &obj->links[3];
    Mtx m;
    Vec axis = {0.0f, 1.0f, 0.0f};
    Vec force = {0.0f, 0.0f, 0.0f};
    Vec v;

    PSMTXRotAxisRad(m, &axis, 0.017453292f * obj->yaw);
    PSMTXMultVec(m, &chompChainAttachOffset, &v);
    PSVECAdd(&v, &obj->pos, &v);
    v.y += 4.5;
    lastLink->pos = v;
    lastLink->prevPos = lastLink->pos;
    chainChomp_simulateAndCollide(&chainChompPhysicsParams, obj->links, 4, &force, obj);
}

// .text:0x000CBA9C size:0x60 mapped:0x8070AB30
void ccsChompModel_setEyeTexture(PalaceChompObj* obj) {
    DisplayStateList* texture = MODEL_DISPLAY_STATE(obj->model, 0, 7);

    if (obj->state == PALACE_CHOMP_ASLEEP) {
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= PALACE_TEX_CHOMP_EYE_CLOSED;
    } else {
        texture->setting &= ~DISPLAY_STATE_TEXTURE_INDEX;
        texture->setting |= PALACE_TEX_CHOMP_EYE_OPEN;
    }
}

// .text:0x000CB8A8 size:0x1F4 mapped:0x8070A93C
// Here state is a copy of g_Minigame.ccs.chompState, a CCS_CHOMP_STATE.
void ccsChompModel_setAnimForState(PalaceChompObj* obj) {
    switch (obj->state) {
    case CCS_CHOMP_STATE_WAIT:
        selectMorphTrack(obj->effect, 0, 2);
        ccsChompModel_resetZzz();
        break;
    case CCS_CHOMP_STATE_CHASE:
        selectMorphTrack(obj->effect, 0, 4);
        break;
    case CCS_CHOMP_STATE_JUMP:
        selectMorphTrack(obj->effect, 0, 3);
        break;
    case CCS_CHOMP_STATE_PICK_TARGETS:
    // CCS_CHOMP_STATE_RETURN takes the default track too.
    default:
        selectMorphTrack(obj->effect, 0, 1);
        break;
    }
}
