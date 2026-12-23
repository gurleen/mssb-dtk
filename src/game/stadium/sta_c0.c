#define SQRT2_LINKAGE static
#include "game/stadium/sta_c0.h"
#define REP_HEADER_DATA_FN getRepHeaderData_sta_c0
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
#include "stl/math.h"
#include "game/sound/m_sound.h"
#include "main/system/sub.h"
#include "main/model/morph_tracks.h"
#include "main/graphics/camera_projection.h"
#include "C3/actor/actorAnim.h"
#include "main/model/actor_object.h"
#include "main/system/memory_stack.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "HugeAnimStruct.h"
#include "game/stadium/stadium_hazards.h"
#include "game/stadium/stadium_scoreboard_digits.h"

typedef enum _MARIO_OBJ_TYPE {
    MARIO_OBJ_NONE = 0, // the sea, and unused slots
    MARIO_OBJ_BOAT = 1,
    MARIO_OBJ_PALM_TREE = 2,
    MARIO_OBJ_LIGHT = 3,
    MARIO_OBJ_TREES_END = 4, // ends the tree table
} MARIO_OBJ_TYPE;

// One entry per outfield tree (10 slots; `type == MARIO_OBJ_TREES_END` ends the list).
typedef struct _MarioTreePlacement {
    /*0x00*/ Vec pos;
    /*0x0C*/ Vec scale;
    /*0x18*/ f32 rotation;
    /*0x1C*/ E(u8, MARIO_OBJ_TYPE) type;
    /*0x1D*/ u8 _1D[3];
} MarioTreePlacement; // size: 0x20

#define MARIO_TREE_COUNT 10
// StadiumObject slots the stadium allocates.
#define MARIO_OBJECT_COUNT 20
// Entries in the file list processed by loadMarioStadium (the table below has 16).
#define MARIO_FILE_ENTRY_COUNT 9
// The sea noise texture, in texels.
#define SEA_NOISE_WIDTH 128
#define SEA_NOISE_HEIGHT 64

// Mario Stadium view of a stadiumObjectCollision.objects[] entry.
typedef struct _MarioStadiumObj {
    /*0x00*/ u8 _00[0xA1];
    /*0xA1*/ E(u8, MARIO_OBJ_TYPE) type;
    /*0xA2*/ E(u8, MARIO_OBJ_TYPE) variant;
    /*0xA3*/ u8 _A3;
    /*0xA4*/ s32 animOffset;
} MarioStadiumObj;

#define MARIO_ACTORS (hugeAnimStruct.actorTables[3])

#define SCOREBOARD_DIGITS_TEXTURE 0xB
#define MARIO_CROWD_SIZE 32
#define MARIO_CROWD_ALT_SIZE 16
#define MARIO_CROWD_FRAMES_PER_LOOP 6
#define MARIO_CROWD_TICKS_PER_FRAME 5
#define MARIO_CROWD_ALT_FRAMES_PER_LOOP 2
#define MARIO_CROWD_ALT_TICKS_PER_FRAME 8
// The crowd data after the last object, see loadMarioStadium.
#define MARIO_CROWD_DATA_SIZE \
    (2 * sizeof(StadiumCrowdAnim) + (MARIO_CROWD_SIZE + MARIO_CROWD_ALT_SIZE) * sizeof(StadiumCrowdSeat) + sizeof(StadiumCrowdTextureSwap))

static MarioTreePlacement marioStadiumTrees[MARIO_TREE_COUNT + 1] = {
    { { 24.4f, 0.0f, 117.2f }, { 1.0f, 1.0f, 1.0f }, -16.0f, MARIO_OBJ_PALM_TREE, { 1, 0, 0 } },
    { { 5.549f, 0.0f, 111.0f }, { 1.0f, 1.0f, 1.0f }, 0.0f, MARIO_OBJ_PALM_TREE, { 1, 0, 0 } },
    { { -22.0f, 0.0f, 109.8f }, { 0.9f, 0.9f, 0.9f }, 32.0f, MARIO_OBJ_PALM_TREE, { 1, 0, 0 } },
    { { 98.0f, 0.0f, 73.0f }, { 1.0f, 1.0f, 1.0f }, 75.0f, MARIO_OBJ_PALM_TREE, { 1, 0, 0 } },
    { { -112.0f, 0.0f, 66.0f }, { 1.0f, 1.0f, 1.0f }, -25.0f, MARIO_OBJ_PALM_TREE, { 1, 0, 0 } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, MARIO_OBJ_TREES_END, { 0, 0, 0 } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, MARIO_OBJ_NONE, { 0, 0, 0 } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, MARIO_OBJ_NONE, { 0, 0, 0 } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, MARIO_OBJ_NONE, { 0, 0, 0 } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, MARIO_OBJ_NONE, { 0, 0, 0 } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, MARIO_OBJ_NONE, { 0, 0, 0 } },
};
static u8 marioStadiumFileTypes[16] = {
    STADIUM_FILE_TEXTURES, STADIUM_FILE_MODEL, STADIUM_FILE_MODEL_ANIM, STADIUM_FILE_MODEL_ANIM,
    STADIUM_FILE_MODEL_ANIM, STADIUM_FILE_MODEL_ANIM, STADIUM_FILE_MODEL, STADIUM_FILE_MORPH,
    STADIUM_FILE_MORPH_TRACKS, STADIUM_FILE_OTHER, STADIUM_FILE_OTHER, STADIUM_FILE_OTHER, STADIUM_FILE_OTHER,
    STADIUM_FILE_OTHER, STADIUM_FILE_OTHER, STADIUM_FILE_OTHER,
};

static const Vec crowdFacing = {0.0f, 0.0f, 1.0f};

static MorphEffect marioSeaMorph;
static u8 emitterPaused;
static GXTexObj noiseTexObj;
static u8* noiseTex;
static int seagullEmitterID;
static int ambientEmitterID;
static u32 seaScrollDelay;
static u32 lbl_3_bss_9F38;

// .text:0x000C9DB4 size:0xE00 mapped:0x80708E48
void loadMarioStadium(void** files) {
    StadiumObject* object;
    MarioStadiumObj* prop;
    StadiumCrowdTextureSwap* wave;
    StadiumCrowdAnim* crowd;
    MarioTreePlacement* tree;
    u32* ids;
    s32 size;
    s32 i;
    u32 treeCount;
    s32 count;
    u8 endOfTrees = FALSE;
    s32 slot;

    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    stadiumObjectCollision.updateFunc = marioStadium_updateSoundEmitters;
    emitterPaused = TRUE;
    ids = stadiumObjectCollision.fileEntryIndices = _OSAllocFromHeap(4, MARIO_FILE_ENTRY_COUNT * sizeof(*ids));
    processStadiumFileObjects(marioStadiumFileTypes, MARIO_FILE_ENTRY_COUNT, (u8*)files, ids);
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
#if VERSION >= VERSION_US
        scoreboardDigits_start(files[0], SCOREBOARD_DIGITS_TEXTURE);
#else
        scoreboardDigits_setTexture(files[0], SCOREBOARD_DIGITS_TEXTURE);
        scoreboardDigits_start();
#endif
    }

    tree = marioStadiumTrees;
    for (treeCount = 0; treeCount < MARIO_TREE_COUNT; treeCount++, tree++) {
        if (tree->type == MARIO_OBJ_TREES_END) {
            break;
        }
    }
    stadiumObjectCollision.propCount = treeCount + 3;
    MARIO_ACTORS = ActorObjectInitTable(treeCount + 3);
    slot = 0;
    initActorObjectEntry(MARIO_ACTORS, slot, slot, files[ids[1]], 0, 0);
    slot++;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        initActorObjectEntry(MARIO_ACTORS, slot, slot, files[ids[4]], (int)files[ids[4] + 2], 0);
        actorSetAnimBank(&MARIO_ACTORS->entries[slot], (u32)files[ids[4] + 2]);
    } else {
        initActorObjectEntry(MARIO_ACTORS, slot, slot, files[ids[2]], (int)files[ids[2] + 2], 0);
        actorSetAnimBank(&MARIO_ACTORS->entries[slot], (u32)files[ids[2] + 2]);
    }
    slot++;
    for (i = 0; i < treeCount; slot++, i++) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            initActorObjectEntry(MARIO_ACTORS, slot, slot, files[ids[5]], (int)files[ids[5] + 2], 0);
            actorSetAnimBank(&MARIO_ACTORS->entries[slot], (u32)files[ids[5] + 2]);
        } else {
            initActorObjectEntry(MARIO_ACTORS, slot, slot, files[ids[3]], (int)files[ids[3] + 2], 0);
            actorSetAnimBank(&MARIO_ACTORS->entries[slot], (u32)files[ids[3] + 2]);
        }
    }
    initActorObjectEntry(MARIO_ACTORS, slot, slot, files[ids[6]], 0, 0);
    for (i = 0; i < stadiumObjectCollision.propCount; i++) {
        storeActorDrawArgs(&MARIO_ACTORS->entries[i], 4, stadiumObjectCollision.lights[0],
                    stadiumObjectCollision.lights[1], stadiumObjectCollision.lights[2],
                    stadiumObjectCollision.lights[3]);
    }
    if (files[ids[7]] != NULL) {
        relocateMorphFile(files[ids[7]]);
        bindMorphTracksToActor(files[ids[7]], &MARIO_ACTORS->entries[0]);
        marioSeaMorph.header = files[ids[8]];
        bindMorphFile(files[ids[7]], &marioSeaMorph);
        selectMorphTrack(&marioSeaMorph, 0, 0);
    }

    size = MARIO_OBJECT_COUNT * sizeof(StadiumObject) + (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE ? MARIO_CROWD_DATA_SIZE : 0);
    stadiumObjectCollision.objectCount = MARIO_OBJECT_COUNT;
    stadiumObjectCollision.objects = _OSAllocFromHeap(0x20, size);
    memset(stadiumObjectCollision.objects, 0, size);
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, size);
    memset(stadiumObjectCollision.savedObjects, 0, size);
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        stadiumObjectCollision.crowd = (StadiumCrowdAnim*)(stadiumObjectCollision.savedObjects + MARIO_OBJECT_COUNT);
        stadiumObjectCollision.crowdAlt = stadiumObjectCollision.crowd + 1;
        stadiumObjectCollision.crowd->fans = (StadiumCrowdSeat*)(stadiumObjectCollision.crowdAlt + 1);
        stadiumObjectCollision.crowdAlt->fans = stadiumObjectCollision.crowd->fans + MARIO_CROWD_SIZE;
        stadiumObjectCollision.crowdTextureSwap = (StadiumCrowdTextureSwap*)(stadiumObjectCollision.crowdAlt->fans + MARIO_CROWD_ALT_SIZE);
    } else {
        stadiumObjectCollision.crowd = NULL;
        stadiumObjectCollision.crowdAlt = NULL;
        stadiumObjectCollision.crowdTextureSwap = NULL;
    }

    object = stadiumObjectCollision.objects;
    prop = (MarioStadiumObj*)object;
    prop->type = MARIO_OBJ_BOAT;
    prop->variant = MARIO_OBJ_BOAT;
    object->model = &MARIO_ACTORS->entries[1];
    object->triangles = NULL;
    object->update = (StadiumObjectCallback)marioStadium_updateBoat;
    object->onHit = NULL;
    object->isVisible = TRUE;
    object->hasCollision = object->isVisible && object->triangles != NULL;
    ((Control*)object)->type = 0;
    CTRLSetTranslation((Control*)object, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation((Control*)object, 0.0f, 0.0f, 0.0f);
    object->fadeByDepth = TRUE;
    object->alpha = 0xFF;
    object->effect = NULL;
    object->preDraw = NULL;
    object->facesCamera = FALSE;
    object->cameraBone = -1;
    object->drawPass = 1;

    object++;
    prop = (MarioStadiumObj*)object;
    prop->type = MARIO_OBJ_NONE;
    prop->variant = MARIO_OBJ_NONE;
    object->model = &MARIO_ACTORS->entries[0];
    object->triangles = NULL;
    object->update = (StadiumObjectCallback)marioStadium_updateSea;
    object->onHit = NULL;
    object->isVisible = TRUE;
    object->hasCollision = object->isVisible && object->triangles != NULL;
    ((Control*)object)->type = 0;
    CTRLSetTranslation((Control*)object, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation((Control*)object, 0.0f, 0.0f, 0.0f);
    object->fadeByDepth = TRUE;
    object->alpha = 0xFF;
    object->effect = &marioSeaMorph;
    object->preDraw = marioStadium_setupSeaTev;
    object->facesCamera = FALSE;
    object->cameraBone = -1;
    object->drawPass = 1;

    object++;
    prop = (MarioStadiumObj*)object;
    count = 2;
    for (i = 0; i < MARIO_TREE_COUNT; i++) {
        if (marioStadiumTrees[i].type == MARIO_OBJ_TREES_END) {
            endOfTrees = TRUE;
        }
        if (endOfTrees) {
            for (; i < MARIO_TREE_COUNT; i++) {
                marioStadiumTrees[i].type = MARIO_OBJ_TREES_END;
            }
            break;
        }
        prop->type = MARIO_OBJ_PALM_TREE;
        prop->variant = MARIO_OBJ_PALM_TREE;
        prop->animOffset = i * 100;
        object->model = &MARIO_ACTORS->entries[i + 2];
        object->triangles = NULL;
        object->update = (StadiumObjectCallback)marioStadium_updatePalmTree;
        object->onHit = NULL;
        object->isVisible = TRUE;
        object->hasCollision = object->isVisible && object->triangles != NULL;
        ((Control*)object)->type = 0;
        CTRLSetScale((Control*)object, marioStadiumTrees[i].scale.x, marioStadiumTrees[i].scale.y,
                     marioStadiumTrees[i].scale.z);
        CTRLSetTranslation((Control*)object, marioStadiumTrees[i].pos.x, marioStadiumTrees[i].pos.y, marioStadiumTrees[i].pos.z);
        CTRLSetRotation((Control*)object, 0.0f, marioStadiumTrees[i].rotation, 0.0f);
        object->fadeByDepth = FALSE;
        object->alpha = 0xFF;
        object->effect = NULL;
        object->preDraw = NULL;
        object->facesCamera = FALSE;
        object->cameraBone = -1;
        object->drawPass = 1;
        prop = (MarioStadiumObj*)++object;
        count++;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        prop->type = MARIO_OBJ_LIGHT;
        object->model = &MARIO_ACTORS->entries[slot];
        object->triangles = NULL;
        object->update = NULL;
        object->onHit = NULL;
        object->isVisible = TRUE;
        object->hasCollision = object->isVisible && object->triangles != NULL;
        ((Control*)object)->type = 0;
        CTRLSetTranslation((Control*)object, 0.0f, 0.0f, 0.0f);
        object->fadeByDepth = FALSE;
        object->alpha = 0xFF;
        object->effect = NULL;
        object->preDraw = NULL;
        object->facesCamera = FALSE;
        object->cameraBone = -1;
        object->drawPass = 1;
        prop = (MarioStadiumObj*)++object;
        count++;
    }

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        stadiumObjectCollision.crowd->frameSequence = crowdFrameSequence;
        stadiumObjectCollision.crowd->frameTiles = crowdFrameTiles;
        stadiumObjectCollision.crowd->srcTexture = (TextureBody*)g_StadiumDetails.textures + 3;
        stadiumObjectCollision.crowd->dstTexture = (TextureBody*)g_StadiumDetails.textures + 2;
        stadiumObjectCollision.crowd->fanCount = MARIO_CROWD_SIZE;
        stadiumObjectCollision.crowd->framesPerLoop = MARIO_CROWD_FRAMES_PER_LOOP;
        stadiumObjectCollision.crowd->ticksPerFrame = MARIO_CROWD_TICKS_PER_FRAME;
        for (i = 0; i < MARIO_CROWD_SIZE; i++) {
            stadiumObjectCollision.crowd->fans[i].type = marioCrowdSeats[i].type;
            if (marioCrowdSeats[i].frame < MARIO_CROWD_FRAMES_PER_LOOP) {
                stadiumObjectCollision.crowd->fans[i].frame = marioCrowdSeats[i].frame;
            } else {
                stadiumObjectCollision.crowd->fans[i].frame = rand() % MARIO_CROWD_FRAMES_PER_LOOP;
            }
            if (marioCrowdSeats[i].phase < MARIO_CROWD_TICKS_PER_FRAME) {
                stadiumObjectCollision.crowd->fans[i].phase = marioCrowdSeats[i].phase;
            } else {
                crowd = stadiumObjectCollision.crowd;
                crowd->fans[i].phase = rand() % crowd->ticksPerFrame;
            }
        }

        stadiumObjectCollision.crowdAlt->frameSequence = crowdAltFrameSequence;
        stadiumObjectCollision.crowdAlt->frameTiles = crowdAltFrameTiles;
        stadiumObjectCollision.crowdAlt->srcTexture = (TextureBody*)g_StadiumDetails.textures + 5;
        stadiumObjectCollision.crowdAlt->dstTexture = (TextureBody*)g_StadiumDetails.textures + 4;
        stadiumObjectCollision.crowdAlt->fanCount = MARIO_CROWD_ALT_SIZE;
        stadiumObjectCollision.crowdAlt->framesPerLoop = MARIO_CROWD_ALT_FRAMES_PER_LOOP;
        stadiumObjectCollision.crowdAlt->ticksPerFrame = MARIO_CROWD_ALT_TICKS_PER_FRAME;
        for (i = 0; i < MARIO_CROWD_ALT_SIZE; i++) {
            stadiumObjectCollision.crowdAlt->fans[i].type = marioCrowdAltSeats[i].type;
            if (marioCrowdAltSeats[i].frame < MARIO_CROWD_ALT_FRAMES_PER_LOOP) {
                stadiumObjectCollision.crowdAlt->fans[i].frame = marioCrowdAltSeats[i].frame;
            } else {
                // BUG: this group has 2 frames per loop, not 6.
                stadiumObjectCollision.crowdAlt->fans[i].frame = rand() % MARIO_CROWD_FRAMES_PER_LOOP;
            }
            if (marioCrowdAltSeats[i].phase < MARIO_CROWD_ALT_TICKS_PER_FRAME) {
                stadiumObjectCollision.crowdAlt->fans[i].phase = marioCrowdAltSeats[i].phase;
            } else {
                crowd = stadiumObjectCollision.crowdAlt;
                crowd->fans[i].phase = rand() % crowd->ticksPerFrame;
            }
        }

        setCrowdTextureSwapFunc((int)marioStadium_updateCrowdForCamera);
        wave = stadiumObjectCollision.crowdTextureSwap;
        wave->textureRecords = g_StadiumDetails.textures;
        wave->rowCount = 2;
        wave->cosAngle = cos(1.3962634801864624);
        object++;
        prop = (MarioStadiumObj*)object;
        wave->pattern[0] = 8;
        wave->pattern[1] = 2;
        wave->pattern[2] = 7;
        wave->pattern[3] = 4;
        wave->pattern[4] = 7;
        wave->pattern[5] = 4;
        wave->pattern[6] = 9;
        wave->pattern[7] = 2;
        wave->pattern[8] = 7;
        wave->pattern[9] = 10;
        wave->pattern[10] = 7;
        wave->pattern[11] = 4;
        wave->pattern[12] = 8;
        wave->pattern[13] = 2;
        wave->pattern[14] = 7;
        wave->pattern[15] = 4;
        wave->pattern[16] = 7;
        wave->pattern[17] = 4;
        wave->pattern[18] = 9;
        wave->pattern[19] = 2;
        wave->pattern[20] = 7;
        wave->pattern[21] = 10;
        wave->pattern[22] = 7;
        wave->pattern[23] = 4;
    }

    if (stadiumObjectCollision.objectCount > count) {
        for (i = count; i < stadiumObjectCollision.objectCount; i++) {
            prop->type = MARIO_OBJ_NONE;
            prop->variant = MARIO_OBJ_NONE;
            object->model = NULL;
            object->triangles = NULL;
            object->update = NULL;
            object->onHit = NULL;
            object->isVisible = FALSE;
            object->hasCollision = 0;
            object->fadeByDepth = FALSE;
            ((Control*)object)->type = 0;
            CTRLSetTranslation((Control*)object, 0.0f, 0.0f, 0.0f);
            CTRLSetRotation((Control*)object, 0.0f, 0.0f, 0.0f);
            object->alpha = 0;
            object->effect = NULL;
            object->facesCamera = FALSE;
            object->cameraBone = -1;
            object++;
            prop = (MarioStadiumObj*)object;
        }
    }
    stadiumObjectCollision.hazardBoxes = NULL;
    marioStadium_initSeaNoise();
}

// .text:0x000C9C94 size:0x120 mapped:0x80708D28
void marioStadium_initSeaNoise(void) {
    f32 m[2][3];
    u32 x;
    u32 y;
    int offset;

    m[0][0] = 0.5f;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = 0.0f;
    m[1][2] = 0.0f;
    GXSetIndTexMtx(GX_ITM_0, m, 2);
    noiseTex = acquireIndirectTexBuffer(SEA_NOISE_WIDTH, SEA_NOISE_HEIGHT, &noiseTexObj);
    if (noiseTex == NULL) {
        OSPanic("sta_c0.c", 0x29F, "error\n");
    }
    for (y = 0; y < SEA_NOISE_HEIGHT; y++) {
        for (x = 0; x < SEA_NOISE_WIDTH; x++) {
            offset = getTiledTexelOffset(x, y, SEA_NOISE_WIDTH, 2);
            noiseTex[offset] = (u8)(rand() % 4) + 0x7E;
        }
    }
}

// .text:0x000C9B5C size:0x138 mapped:0x80708BF0
void marioStadium_updateSea(StadiumObject* obj) {
    u32 x;
    u32 y;
    int offset;
    s8 prev;
    s8 cur;

    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        obj->isVisible = FALSE;
    } else {
        obj->isVisible = TRUE;
        if (seaScrollDelay < 3) {
            seaScrollDelay++;
        } else {
            for (x = 0; x < SEA_NOISE_WIDTH; x++) {
                for (y = 0; y < SEA_NOISE_HEIGHT; y++) {
                    if (y == 0) {
                        prev = noiseTex[getTiledTexelOffset(x, SEA_NOISE_HEIGHT - 1, SEA_NOISE_WIDTH, 2)];
                    }
                    offset = getTiledTexelOffset(x, y, SEA_NOISE_WIDTH, 2);
                    cur = noiseTex[offset];
                    noiseTex[offset] = prev;
                    prev = cur;
                }
            }
            seaScrollDelay = 0;
            DCFlushRange(noiseTex, SEA_NOISE_WIDTH * SEA_NOISE_HEIGHT * 2);
        }
    }
}

// .text:0x000C9AC8 size:0x94 mapped:0x80708B5C
void marioStadium_setupSeaTev(StadiumObject* obj) {
    markIndirectTevStage(0);
    markIndirectTevStage(1);
    GXLoadTexObj(&noiseTexObj, GX_TEXMAP7);
    GXSetIndTexOrder(GX_IND_TEX_STAGE_0, GX_TEXCOORD0, GX_TEXMAP7);
    GXSetNumIndStages(1);
    GXSetIndTexCoordScale(GX_IND_TEX_STAGE_0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE0, GX_IND_TEX_STAGE_0, GX_DISABLE, GX_DISABLE, GX_ITM_0);
    GXSetTevIndWarp(GX_TEVSTAGE1, GX_IND_TEX_STAGE_0, GX_DISABLE, GX_DISABLE, GX_ITM_0);
}

// .text:0x000C9A60 size:0x68 mapped:0x80708AF4
void marioStadium_updateBoat(StadiumObject* obj) {
    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        obj->isVisible = FALSE;
    } else {
        obj->isVisible = TRUE;
        AnimateActorBones(obj->model->actor);
    }
}

// .text:0x000C99F8 size:0x68 mapped:0x80708A8C
void marioStadium_updatePalmTree(StadiumObject* obj) {
    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        obj->isVisible = FALSE;
    } else {
        obj->isVisible = TRUE;
        AnimateActorBones(obj->model->actor);
    }
}

// .text:0x000C9878 size:0x180 mapped:0x8070890C
void marioStadium_updateCrowdForCamera(void) {
    StadiumCrowdTextureSwap* wave = stadiumObjectCollision.crowdTextureSwap;
    Vec view;
    Vec facing = crowdFacing;
    camera_803c639c_s* cam;
    u32 mode;
    f32 reach;
    u8* state;
    u8* row;
    u8 pose;
    int i;

    if (wave == NULL) {
        return;
    }
#if VERSION >= VERSION_JP // the demos leave the depth test before texturing
    GXSetZCompLoc(GX_DISABLE);
#endif
    mode = getCurrentDrawView();
    switch (g_GameLogic.gameStatus) {
    default:
        if (g_Stats.replayInd == 0) {
            cam = getDrawCamera(mode);
            PSVECSubtract(&cam->target, &cam->eye, &view);
            view.y = 0.0f;
            reach = wave->cosAngle * PSVECMag(&view);
            pose = PSVECDotProduct(&view, &facing) > reach;
            break;
        }
        // fallthrough
    case GAME_STATUS_PAUSED:
    case GAME_STATUS_INNING_TRANSITION:
    case GAME_STATUS_HOMERUN_END:
    case GAME_STATUS_HOMERUN_LAP:
    case GAME_STATUS_BATTER_CELEBRATION:
    case GAME_STATUS_STAR_CHANCE_VS:
    case GAME_STATUS_CHAMPIONSHIP:
        pose = 0;
        break;
    }
    row = &wave->pattern[mode * 12];
    state = row + pose;
    for (i = 0; i < wave->rowCount; i++) {
        ((TextureBody*)wave->textureRecords)[row[0]].redirectIndex = state[1];
        ((TextureBody*)wave->textureRecords)[row[3]].redirectIndex = state[4];
        row += 6;
        state += 6;
    }
}

// .text:0x000C9744 size:0x134 mapped:0x807087D8
void marioStadium_updateSoundEmitters(void) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE &&
        g_GameLogic.gameStatus != GAME_STATUS_MINIGAME_READY) {
        if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
            if (!emitterPaused) {
                updateAndRemoveStadiumEmitter(ambientEmitterID);
                if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
                    updateAndRemoveStadiumEmitter(seagullEmitterID);
                }
                emitterPaused = TRUE;
            }
        } else if (emitterPaused) {
            ambientEmitterID =
                initializeStadiumObjectEmitter(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + MARIO_SOUND_AMBIENT_LOOP, NULL, NULL, 1);
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
                seagullEmitterID = playStadiumSoundAtRandomAngle(stadiumHazardSoundIDBases[g_d_GameSettings.StadiumID] + MARIO_SOUND_SEAGULL, 0);
            }
            emitterPaused = FALSE;
        } else {
            updateOrRemoveEmitter(ambientEmitterID, NULL, NULL);
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
                updateOrRemoveEmitter(seagullEmitterID, NULL, NULL);
            }
        }
    }
}
