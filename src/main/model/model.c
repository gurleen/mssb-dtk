#include "main/model/model.h"
#include "main/ui/ui_records.h"
#include "Dolphin/os.h"
#include "C3/actor/act.h"
#include "C3/geoPalette/geoPalette.h"
#include "main/file/character_files.h"
#include "main/model/morph_tracks.h"
#include "main/file/dvd_cancel.h"
#include "main/file/dvdsys.h"
#include "game/math/vec_math.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "main/system/rel_loader.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/system/memory_stack.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/shadow_map.h"
#include "main/graphics/shadow_blob.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/model/actor_object.h"
#include "C3/anim.h"
#include "C3/actor.h"
#include <stdarg.h>
#include "main/model/character_lighting.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "C3/actor/actorAnim.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "C3/control.h"
#include "C3/skinning.h"
#include "main/graphics/texture_header.h"
#include "game/minigame/minigame_models.h"
#include "game/match_setup/match_loading.h"
#include "main/model/hand_items.h"
#include "main/model/stadium_lights.h"
#include "main/graphics/camera_projection.h"
#include "main/text/text.h"
#include "main/graphics/graphic.h"
#include "main/effects/hand_foot_effects.h"
#include "main/effects/particle_effects.h"
#include "main/effects/terrain_effects.h"
#include "main/file/hand_item_queue.h"
#include "main/model/actor_fade.h"
#include "main/model/bone_callbacks.h"
#include "main/model/objinit.h"
#include "main/system/main.h"
#include "main/team_management/team_management.h"
#include "Dolphin/GX/GXFifo.h"
#include "game/stadium/stadium_framework.h"
#include "main/model/actor_array.h"

void drawActorEntryInView(ActorObjectEntry* entry, int group, MtxPtr camera);
BOOL requestCharacterModel(int team, int player, int mode, int objIndex, int variant, CHAR_ID charId);

typedef struct _StadiumLightInput {
    Vec pos;
    GXColor color;
} StadiumLightInput;

typedef struct StadiumLights {
    /* 0x00 */ StadiumLightInput lights[4];
    /* 0x40 */ u8 _40[4]; // no reader; StadiumLightParams has its ambient colour here
} StadiumLights; // size: 0x44

struct HandModelEntry;
struct HandPart;

// const in y_scale.c. Without it the copies below load in the original order.
extern Mtx yScale15Over14Mtx;
extern Mtx yScale14Over15Mtx;


#define HAND_POSE_COUNT 13
/* The hand pose file loaded for each object; objIndex is -1 for a free entry
 * and -2 for one that is not in use. The tail keeps the size of the original
 * section. */
static struct {
    HandPart entries[HAND_POSE_COUNT];
    u8 _514[0xC];
} handPoseBlocks;
#define handPoses handPoseBlocks.entries

/* .sbss is laid out in reverse declaration order. */
u8 highLevelSimulationFlag[4];
#if VERSION >= VERSION_EU
f32 animationFrameStep;
#endif
u8 handPoseGroupWanted[8];
void* handPoseMemory;
u8 firstHandPoseIndex;
s32 freeHandPoseBlock;
void* handItemMemory;
u8* handItemLoadOwner;
u8* handItemLoadBlock;
u32 drawingActorObject;
u8 loadModelHandSlot;
u8 loadModelStarted;
struct HandPart* loadModelBlock;
u8 handItemReadStarted;
u32 handItemSetTexPalette;
u8 handItemSetStep;
u32 handItemTexPalette;
u8 leftHandItemLoaded;
u8 rightHandItemLoaded;
u8 handItemLoadActive;
u8 handPoseReadStarted;
u8 handPoseSearchDone;
u8 handPoseLoadCount;
void (*afterShadowMapCallback)(void);
s32 characterLoadIndex;

#include "main/model/character_model.h"


typedef struct ModelLoadTask {
    /* 0x00 */ u8 _00[0x14];
    /* 0x14 */ u8 state;
    /* 0x15 */ u8 objIndex;
    /* 0x16 */ E(u8, CHAR_ID) charId;
    /* 0x17 */ u8 _17[2];
    /* 0x19 */ u8 team;
    /* 0x1A */ s8 player;
    /* 0x1B */ u8 mode;
    /* 0x1C */ u8 slot;
    /* 0x1D */ u8 variant;
    /* 0x1E */ u8 _1E[0x40 - 0x1E];
} ModelLoadTask;

#define HUGE_ANIM_RECORD_T HandItemSet
#define HUGE_ANIM_OBJECT_T CharacterModel
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "game/animation/character_anims.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "main/graphics/screen_size.h"
#undef HUGE_ANIM_OBJECT_T
#undef HUGE_ANIM_RECORD_T

BOOL loadRunnerAnimBank(int slot);


/* Commons. The linker counts all three in the first one's slot:
 * 0x44 + 0x204C + 0x3154 = 0x51E4. */
StadiumLights sceneLights;
u8 destAnimStructs[DEMO_VALUE(0x2018, 0x204C)]; // copy of hugeAnimStruct.pool
HugeAnimStruct hugeAnimStruct;

// The linker lays out a file's commons in first-use order. This unreferenced
// leaf uses the first two before any function uses hugeAnimStruct; mwld
// dead-strips it.
static void model_commonOrder(void) {
    sceneLights.lights[0].color.r = 0;
    destAnimStructs[0] = 0;
}


/* initMirrorBoneMap addresses its tables as offsets from the
 * start of this unit's .data, which begins at lbl_800EE800, so the objects ahead
 * of the swap tables are defined first, before any function's jump table. */

u8 lbl_800EE800[0x110] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

MatchFileDescriptor BallModelFiles[2] = {
    { ASSET_PROP_BALL },
    { ASSET_PROP_TOY_BALL },
};

MatchFileDescriptor MinigameCommonFiles[3] = {
    { ASSET_PROP_COIN },
    { ASSET_PROP_BALL_SHADOW },
    { ASSET_TEXT_MATCH },
};

static u16 mirrorBonePairs[][2] = {
    {0x16, 0x10}, {0x17, 0x11}, {0x18, 0x12}, {0x19, 0x13}, {0x1A, 0x14},
    {0x1B, 0x15}, {0x20, 0x1C}, {0x21, 0x1D}, {0x22, 0x1E}, {0x23, 0x1F},
    {0x26, 0x25}, {0x28, 0x27}, {0x3D, 0x3C}, {SHORT_TABLE_END, 0},
};

static u16 paragoombaMirrorPairs[][2] = {
    {0x2F, 0x34}, {0x30, 0x35}, {0x31, 0x36}, {0x32, 0x37}, {0x33, 0x38},
    {SHORT_TABLE_END, 0},
};

static u16 shyGuyMirrorPairs[][2] = {
    {0x41, 0x47}, {0x42, 0x48}, {0x43, 0x49}, {0x44, 0x4A}, {0x45, 0x4B},
    {0x46, 0x4C}, {SHORT_TABLE_END, 0},
};

u16 fullMirrorBoneMap[70] = {
    0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8, 0x9,
    0xE, 0xF, 0xD, 0xC, 0xB, 0xA, 0x16, 0x17, 0x18, 0x19,
    0x1A, 0x1B, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x20, 0x21,
    0x22, 0x23, 0x1C, 0x1D, 0x1E, 0x1F, 0x24, 0x26, 0x25, 0x28,
    0x27, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31,
    0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B,
    0x3D, 0x3C, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
};

u8 ballModelFileSets[0x54] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0,
    1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 0, 0,
};

s16 handItemFileBase[] = {
    0x0, 0x6, 0xC, 0x12, 0x18, 0x1E, 0x24, 0x2A, 0x30,
    0x36, 0x3C, 0x42, 0x48, 0x4E, 0x54, 0x5A, 0x60, 0x66,
    0x6C, 0x72, 0x78, 0x7E, 0x84, 0x8A, 0x90, 0x96, 0x9C,
    0xA2, 0xA8, 0xAE, 0xB4, 0xBA, 0xC0, 0xC6, 0xCC, 0xD2,
    0xD8, 0xDE, 0xE4, 0xEA, 0xF0, 0xF6, 0xFC, 0x102, 0x108,
    0x10E, 0x114, 0x11A, 0x120, 0x126, 0x12C, 0x132, 0x138, 0x13E,
};
CHECK_ROWS(handItemFileBase, NUM_CHOOSABLE_CHARACTERS);

s16 handPoseFileByCharacter[] = {
    0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8,
    0x9, 0xA, 0xB, 0xC, 0xD, -1, 0xE, -1, 0xF,
    0x10, 0x11, 0x12, 0x13, 0x13, 0x13, 0x14, 0x14, 0x14,
    0x15, 0x16, 0xD, 0xD, 0xD, 0xD, 0x17, 0x17, 0x17,
    0x17, -1, -1, 0x19, 0x1A, 0x1B, 0xC, 0x12, -1,
    -1, -1, -1, 0x1C, 0x1C, 0x1C, 0x1C, 0x15, 0x15,
};
CHECK_ROWS(handPoseFileByCharacter, NUM_CHOOSABLE_CHARACTERS);


void* characterFiles = CharacterFiles;
void* handPoseFiles = HandPoseEventSetFiles;

static u16 paratroopaMirrorPairs[][2] = {
    {0x4A, 0x4B}, {SHORT_TABLE_END, 0},
};

static u16 birdoMirrorPairs[][2] = {
    {0x2F, 0x34}, {SHORT_TABLE_END, 0},
};

void* characterHandFiles = CharacterHandFiles;
void (*stadiumDrawHooks[2])(Mtx view, int flag, u32 pass) = { NULL, NULL };
u8 handAttachBoneIDs[8] = { 0x13, 0x19, 0x14, 0x1A, 0x4A, 0x4B, 0x3C, 0x3D };
f32 shadowFadeHeight = 2.0f;
u8 toyFieldShadowAlpha = 0x20;
u8 toyFieldShadowGrey = 0xFF;
u8 handPoseRangePending = 1;
u8 handItemPartOrder[4] = { 0, 1, 2, 3 };

typedef u8 handItemPartOrder_view_800127f8[];
#define handItemPartOrder (*(handItemPartOrder_view_800127f8*)&handItemPartOrder)


/* The files each character has in characterFiles, CHARACTER_FILE_COUNT apart. */
enum {
    CHAR_FILE_MODEL = 0x0,
    CHAR_FILE_SECONDARY_MODEL = 0x1,
    CHAR_FILE_BATTING = 0x2,
    CHAR_FILE_RUNNING = 0x3,
    CHAR_FILE_FIELDING = 0x4,
    CHAR_FILE_PITCHING = 0x5,
    CHAR_FILE_CATCHER = 0x6,
    CHAR_FILE_MINIGAME_BATTING = 0x9,
    CHAR_FILE_PRACTICE_BATTING = 0xA,
    CHAR_FILE_PRACTICE_RUNNING = 0xB,
    CHAR_FILE_MINIGAME_RUNNING = 0xC,
    CHAR_FILE_MINIGAME_FIELDING = 0xD,
    CHAR_FILE_TOY_FIELD_RUNNING = 0xE,
    CHAR_FILE_TOY_FIELD_EVENT = 0xF,
    CHAR_FILE_EVENT = 0x10,
    CHAR_FILE_END_OF_GAME = 0x11,
    CHAR_FILE_MINIGAME_PITCHING = 0x12,
};
/* hugeAnimStruct.slotAnimBanks holds five banks per model slot, in this order. The values index that array
 * (SLOT_ANIM_BANK), not CharacterModel.banks, so the order differs from enum ANIM_BANK. */
#define SLOT_BANKS_PER_SLOT 5
enum {
    SLOT_BANK_FIELDING = 0,
    SLOT_BANK_RUNNING = 1,
    SLOT_BANK_PITCHING = 2,
    SLOT_BANK_BATTING = 3,
    SLOT_BANK_EVENT = 4,
};
#define SLOT_ANIM_BANK(slot, kind) (hugeAnimStruct.slotAnimBanks[(slot) * SLOT_BANKS_PER_SLOT + (kind)])
#define TOY_FIELD_PLAYER_COUNT MINIGAME_PLAYER_COUNT
#define STADIUM_POOL_COUNT 13
#define BALL_MODEL_COUNT 25
#define HA(off)       (((u8*)&hugeAnimStruct) + (off))
#define MODEL_RECORD_BASE 0xC04
/* animBanks[LINEUP_ANIM_BANK_FIRST + i] is the bank of the lineup fielder whose owner is BANK_CHAR_ID(i).
 * BANK_CHAR_ID runs past slotOwner on purpose. slotOwner has 13 entries (0x2D6A to 0x2D76), and BANK_CHAR_ID(i)
 * reads byte 0x2D7F + i.
 * The slot callers pass 9 and 12, which land on hugeAnimStruct.bankObject (0x2D88) and 0x2D8B (runnerCharId[2]). Kept as it is. */
#define LINEUP_ANIM_BANK_FIRST 5
#define BANK_CHAR_ID(i) (hugeAnimStruct.slotOwner[HUGE_ANIM_BANK_CHAR_INDEX + (i)])
/* hugeAnimStruct.loadSlots[i].state. Other files test it against 0 for a load in progress. */
enum LOAD_SLOT_STATE {
    LOAD_SLOT_IDLE,
    LOAD_SLOT_WAIT_FOR_DISK, // the transfer has not started; the disk is busy
    LOAD_SLOT_TRANSFERRING,  // the ARAM transfer is running
};
/* hugeAnimStruct.lineupLoadStep after the fielders. Values 0 to 8 are the object being loaded. */
enum LINEUP_STEP {
    LINEUP_STEP_FIELDERS_LOADED = 9,
    LINEUP_STEP_BANKS,
    LINEUP_STEP_HAND_POSES,
    LINEUP_STEP_HAND_ITEMS,
};
/* hugeAnimStruct.bankLoadStep in loadMinigameAnimBanks. Each load is followed by a wait. */
enum MINIGAME_BANK_STEP {
    MINIGAME_BANK_START,
    MINIGAME_BANK_FIELDER_LOAD,
    MINIGAME_BANK_FIELDER_WAIT,
    MINIGAME_BANK_RUNNER_LOAD,
    MINIGAME_BANK_RUNNER_WAIT,
    MINIGAME_BANK_PITCHING_LOAD,
    MINIGAME_BANK_PITCHING_WAIT, // goes to MINIGAME_BANK_EVENT_LOAD, so the batting bank is skipped
    MINIGAME_BANK_BATTING_LOAD,  // never entered: the batting bank is not loaded here
    MINIGAME_BANK_BATTING_WAIT,  // never entered, see MINIGAME_BANK_BATTING_LOAD
    MINIGAME_BANK_EVENT_LOAD,
    MINIGAME_BANK_EVENT_WAIT,
};
/* hugeAnimStruct.bankLoadStep in the single-bank loaders (loadRecordAnimBank, loadSlotAnimBank,
 * loadExtraSlotAnimBank, loadRunnerAnimBank). */
enum SINGLE_BANK_STEP {
    SINGLE_BANK_START,
    SINGLE_BANK_WAIT, // the ARAM transfer has started; wait for the disk
};
/* ModelLoadTask.state in stepCharacterModelLoad. */
enum MODEL_LOAD_STATE {
    MODEL_LOAD_START,
    MODEL_LOAD_WAIT_FOR_FILE,
};
/* CharacterModel.banks index. The ANIM_ID_* ranges below pick the bank for an animation id.
 * The order differs from SLOT_BANK_* (hugeAnimStruct.slotAnimBanks), which is a different array. */
enum ANIM_BANK {
    ANIM_BANK_BATTING,
    ANIM_BANK_RUNNER,
    ANIM_BANK_FIELDER,
    ANIM_BANK_PITCHING,
    ANIM_BANK_CATCHER,
    ANIM_BANK_EVENT,
};
/* First animation id of each bank. Ids below ANIM_ID_RUNNER_FIRST are fielder animations. */
#define ANIM_ID_RUNNER_FIRST 45
#define ANIM_ID_CATCHER_FIRST 61
#define ANIM_ID_PITCHING_FIRST 63
#define ANIM_ID_BATTING_FIRST 75
#define ANIM_ID_EVENT_FIRST 105
/* The ball model file: 24 models, then the balls' animation bank and the morph
 * files of the two props that change shape. */
#define BALL_MODEL_ARCHIVE_MODEL_COUNT 24
typedef struct BallModelArchive {
    /* 0x000 */ HugeAnimModelSource models[BALL_MODEL_ARCHIVE_MODEL_COUNT];
    /* 0x120 */ ANIMBank* animBank;
    /* 0x124 */ u8 _124[0x130 - 0x124];
    /* 0x130 */ struct {
        void* file;
        MorphFileHeader* header;
    } morphs[2];
} BallModelArchive; // size: 0x140

/* The morph state of the two animated entries of actorTables[1]. */
#define PROP_MORPH_OFFSET DEMO_VALUE(0x3068, 0x309C)
#define PROP_MORPH(i) ((MorphEffect*)HA(PROP_MORPH_OFFSET + (i) * sizeof(MorphEffect)))
/* The address of one member, for the places where &PROP_MORPH(i)->member does not match. */
#define PROP_MORPH_MEMBER(i, member) HA(PROP_MORPH_OFFSET + (i) * sizeof(MorphEffect) + (u32)&((MorphEffect*)0)->member)
#define PROP_EFFECTS ((PMEffect*)hugeAnimStruct.ballModels)
#define HA_U32(off) (*(u32*)HA(off))
/* Size of one of the files of character `i`. */
#define CHAR_FILE_SIZE(i, kind) (((MatchFileDescriptor*)characterFiles)[(i) * CHARACTER_FILE_COUNT + (kind)].flagsAndSize & 0x0FFFFFFF)
#define ROUND_UP_32(v) (((v) + 0x1F) & ~0x1F)
#define MODEL_ANIM_READY ((s8)g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING)
#define FILE_ENTRY_SIZE(files, kind) (*(u32*)((u8*)(files) + (kind) * 16 + 4) & 0x0FFFFFFF)
#define TRACK_MAX(maxVar, files, kind)      \
    do {                                    \
        u32 v_ = FILE_ENTRY_SIZE(files, kind); \
        if ((maxVar) < v_) {                \
            (maxVar) = v_;                  \
        }                                   \
    } while (0)
#define STADIUM_HOOK() (stadiumDrawHooks[drawBufferIndex == 0])
#define RUN_STADIUM_HOOK(mode, arg)                      \
    if (STADIUM_HOOK() != NULL) {                        \
        STADIUM_HOOK()(getDrawCamera(mode)->view, (arg), 1);     \
    }
#define RUN_AND_CLEAR_STADIUM_HOOK(mode)                 \
    if (STADIUM_HOOK() != NULL) {                        \
        STADIUM_HOOK()(getDrawCamera(mode)->view, 1, 1);         \
        STADIUM_HOOK() = NULL;                           \
    }
#define DRAW_OVERLAY_TABLE(overlay)                                                                        \
    do {                                                                                               \
        u16 k;                                                                                         \
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);                                                       \
        GXSetCullMode(GX_CULL_BACK);                                                                   \
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);                   \
        for (k = 0; k < hugeAnimStruct.actorTables[2]->count; k++) {                                   \
            overlay = &hugeAnimStruct.actorTables[2]->entries[k];                                      \
            if (overlay->actor != NULL && hugeAnimStruct.actorTables[2]->entries[k].applyControl != 0) { \
                PMEffect* effect = &((PMEffect*)hugeAnimStruct.actorEntries)[k];                       \
                if (effect->update != NULL) {                                                          \
                    effect->update(k);                                                                 \
                }                                                                                      \
                drawActorObjectEntry(overlay, getDrawCamera(0)->view);                                                   \
            }                                                                                          \
        }                                                                                              \
    } while (0)

#undef handItemPartOrder


static inline u8 loadHandPose(CharacterModel* obj, u8 typeId, u8 idxByte)
{
    s32 n = freeHandPoseBlock;
    s16 file;
    u8 ret;

    handPoses[n].effect.enabled = FALSE;
    file = handPoseFileByCharacter[typeId];
    if (file == -1 || ((void**)obj->modelData)[4] == NULL) {
        obj->handPose = NULL;
        ret = TRUE;
    } else {
        if (handPoseReadStarted == 0) {
            loadHandPoseEventSetFile(file, handPoses[n].loaded);
            handPoseReadStarted = 1;
        }
        if (MODEL_ANIM_READY) {
            HandPart* entry = &handPoses[n];

            entry->slot = typeId;
            entry->objIndex = idxByte;
            entry->effect.header = (MorphFileHeader*)entry->loaded;
            bindMorphFile(((void**)obj->modelData)[4], &entry->effect);
            obj->handPose = entry;
            handPoseReadStarted = 0;
            ret = TRUE;
        } else {
            ret = FALSE;
        }
    }
    return ret;
}
static inline u8 stepHandItemLoads(void)
{
    u8 ret;

    if ((u8)loadHandItems(hugeAnimStruct.objectPtrs[characterLoadIndex])) {
        characterLoadIndex = characterLoadIndex + 1;
    }
    if ((u32)characterLoadIndex == HUGE_ANIM_FIELDER_COUNT) {
        characterLoadIndex = 0;
        ret = TRUE;
    } else {
        ret = FALSE;
    }
    return ret;
}

/* A model loading task: the DrawingSceneStruct with its own state from 0x14 on. */
typedef struct ModelInitTask {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ DrawingSceneStruct *parent;
    /* 0x10 */ u8 _10[0x14 - 0x10];
    /* 0x14 */ u8 step;
    /* 0x15 */ u8 _15;
    /* 0x16 */ u8 _16;
    /* 0x17 */ u8 _17;
    /* 0x18 */ u8 _18;
} ModelInitTask;

static inline void enableStadiumShadows(void) {
    Vec dir;
    f32 len;
    s32 i;
    u32 base;

    dir.x = -sceneLights.lights[0].pos.x;
    dir.y = -sceneLights.lights[0].pos.y;
    dir.z = -sceneLights.lights[0].pos.z;
    len = dolsqrtf2((dir.x * dir.x) + (dir.y * dir.y) + (dir.z * dir.z));
    hugeAnimStruct.shadowMapOn = 1;
    dir.x /= len;
    dir.y /= len;
    dir.z /= len;
    setShadowMapSuppressed(0);
    hugeAnimStruct.shadowsOn = 1;
    DrawShadows(1);
    setShadowLightDir(0, dir);
    setShadowBeginCallback(shadowMapBeginCallback);
    setShadowModelCallback(drawActorShadow);
    base = (u32)((u32*)hugeAnimStruct.actLayout);
    for (i = 0; i < 80; i++) {
        ((u32*)hugeAnimStruct.actLayout)[i] = base + ((u32*)base)[i];
    }
}


static inline int getPartBone(CharacterModel* obj, int part) {
    if (obj != NULL) {
        return obj->partBones[part];
    }
    return NO_BONE;
}

/* Per-stadium light settings; the mini-game variants follow the six stadiums. */

static inline void setLightDirection(StadiumLightInput* light) {
    Vec dir;

    dir.x = light->pos.x;
    dir.y = light->pos.y;
    dir.z = light->pos.z;
    PSVECNormalize(&dir, &dir);
    setShadowLightDir(0, dir);
}
static inline void loadStadiumLights(u8 stadium) {
    int i;

    for (i = 0; i < HUGE_ANIM_LIGHT_COUNT; i++) {
        unpackLightParams(&inputParams[stadium].lights[i], &sceneLights.lights[i]);
    }
}

static inline void applyStadiumLightParams(void) {
    StadiumLightParams* params;
    s32 stadium;
    s32 i;
    Vec dir;

    hugeAnimStruct.stadiumLightsActive = 4;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        stadium = g_d_GameSettings.StadiumID + 7;
    } else {
        stadium = g_d_GameSettings.StadiumID;
    }
    params = &inputParams[(u8)stadium];
    g_d_GameSettings.stadiumLightsRow = stadium;

    for (i = 0; i < HUGE_ANIM_LIGHT_COUNT; i++) {
        unpackLightParams(&params->lights[i], &sceneLights.lights[i]);
    }

    dir.x = sceneLights.lights[0].pos.x;
    dir.y = sceneLights.lights[0].pos.y;
    dir.z = sceneLights.lights[0].pos.z;
    PSVECNormalize(&dir, &dir);
    setShadowLightDir(0, dir);
    LITClearAmbientOverride();

    if (inputParams[g_d_GameSettings.stadiumLightsRow].ambient.a != 0) {
        LITSetAmbientOverride(1, inputParams[g_d_GameSettings.stadiumLightsRow].ambient);
    }
}
static inline void initStadiumLights(StadiumLightInput* light) {
    s32 i;
    GXColor color;

    for (i = 0; i < HUGE_ANIM_LIGHT_COUNT; i++) {
        LITAlloc(&hugeAnimStruct.lights[i]);
        LITInitAttn(hugeAnimStruct.lights[i], 1.0f, 0.0f, 0.0f, 1.0f,
                    0.0f, 0.0f);
        LITInitPos(hugeAnimStruct.lights[i], light[i].pos.x, light[i].pos.y, light[i].pos.z);
        color = light[i].color;
        LITInitColor(hugeAnimStruct.lights[i], color);
    }
}
static inline void setupStadiumLighting(void) {
    StadiumLightInput* light = sceneLights.lights;
    s32 i;
    GXColor color;

    applyStadiumLightParams();
    for (i = 0; i < HUGE_ANIM_LIGHT_COUNT; i++) {
        LITAlloc(&hugeAnimStruct.lights[i]);
        LITInitAttn(hugeAnimStruct.lights[i], 1.0f, 0.0f, 0.0f, 1.0f,
                    0.0f, 0.0f);
        LITInitPos(hugeAnimStruct.lights[i], light[i].pos.x, light[i].pos.y, light[i].pos.z);
        color = light[i].color;
        LITInitColor(hugeAnimStruct.lights[i], color);
    }
}

typedef struct HandModelEntry {
    /* 0x00 */ u8 _00[0x34];
    /* 0x34 */ Actor* actor;
    /* 0x38 */ u8 _38[0x90 - 0x38];
} HandModelEntry;

static inline s32 getHandBone(s32 playerIdx, s32 slot) {
    CharacterModel* obj = ((CharacterModel*)hugeAnimStruct.objects[playerIdx]);
    if (obj != NULL) {
        return obj->partBones[handAttachBoneIDs[slot]];
    }
    return NO_BONE;
}
// Gives `bone` the display object of the last bone of `src` that has one.
static inline void copyLastDispObj(sBone* bone, Actor* src) {
    s32 n = src->totalBones;
    sBone** p = src->boneArray + n;

    do {
        sBone* b = *--p;
        n--;
        if (b->dispObj != NULL) {
            bone->dispObj = b->dispObj;
            return;
        }
    } while (n != 0);
}

static inline void linkHandAttachBone(s32 index, s32 which) {
    CharacterModel* obj;
    s16 handIndex;
    s32 boneCount;
    Actor* parts;
    sBone* node;
    uptr actorAddr;
    Actor* act;
    s32 bone;
    s32 actorIndex;
    sBone* candidate;

    obj = hugeAnimStruct.objectPtrs[index];
    if (obj != NULL) {
        bone = obj->partBones[handAttachBoneIDs[which]];
    } else {
        bone = NO_BONE;
    }
    if (bone != NO_BONE) {
        handIndex = handItemFileBase[obj->charId];
        actorAddr = (uptr)obj;
        actorIndex = 0;
        do {
            act = *(Actor**)actorAddr;
            if (handIndex >= 0 && obj->handItems != NULL) {
                node = act->boneArray[bone];
                parts = hugeAnimStruct.modelEntries[obj->handItems->blocks[which].slot].actor;
                if (parts != NULL) {
                    boneCount = parts->totalBones;
                    do {
                        candidate = parts->boneArray[boneCount - 1];
                        boneCount--;
                        if (candidate->dispObj != NULL) {
                            node->dispObj = candidate->dispObj;
                            break;
                        }
                    } while (boneCount != 0);
                }
                return;
            }
            actorAddr -= sizeof(Actor*);
        } while (actorIndex-- != 0);
    }
}


/* Small accessors over the animation/model state block, addressed by raw offset. */
static inline void clearObjectField5C(s8 index) {
    CharacterModel* obj;

    if (index < 0 || index >= HUGE_ANIM_OBJECT_COUNT) {
        return;
    }
    obj = hugeAnimStruct.objects[index];
    if (obj == NULL) {
        return;
    }
    obj->tevCallback = 0;
}
static inline s32 getOffsetBone(CharacterModel* obj, int part) {
    if (obj != NULL) {
        return obj->partBones[part];
    }
    return NO_BONE;
}

static inline Vec setActorBoneRange(u16 slot, u16 start, u16 end) {
    Vec offset;
    ActorObjectTable* table = hugeAnimStruct.actorTables[0];
    Actor* actor = table->entries[slot].actor;

    ACTGetBonePosition(actor, actor->rootMotionStartBone, &offset);
    table->entries[slot].rootMotionStartBone = start;
    table->entries[slot].rootMotionEndBone = end;
    return offset;
}

extern void characterModelLoadTask(void);
static inline void clearBankFlags(void) {
    s32 i;

    for (i = 0; i < HUGE_ANIM_FIELDER_COUNT; i++) {
        hugeAnimStruct.slotOwner[HUGE_ANIM_BANK_CHAR_INDEX + i] = -1;
    }
    hugeAnimStruct.runnerCharId[0] = -1;
    hugeAnimStruct.runnerCharId[1] = -1;
    hugeAnimStruct.runnerCharId[2] = -1;
    hugeAnimStruct.runnerCharId[3] = -1;
}
/* Largest (low 28 bits of the +4 word) of the file entries named by
 * handPoseFileByCharacter; negative ids are unused. */
static inline u32 maxListedFileSize(void) {
    s32 i;
    MatchFileDescriptor* files = handPoseFiles;
    s16* ids = handPoseFileByCharacter;
    u32 fileSize;
    u32 maxSize = 0;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; ids++, i++) {
        s32 id = *ids;
        if (id >= 0) {
            fileSize = files[id].flagsAndSize & 0x0FFFFFFF;
            if (maxSize < fileSize) {
                maxSize = fileSize;
            }
        }
    }
    return maxSize;
}
/* For the object in slot 0x2D88: starts the ARAM transfer of its record's
 * animation bank into the first free bank slot, then on later calls polls
 * for the transfer and returns TRUE once the bank is in place. */
static inline BOOL loadRecordAnimBank(void) {
    CharacterModel* obj = hugeAnimStruct.objects[(s8)hugeAnimStruct.bankObject];
    CharacterModel* rec = &hugeAnimStruct.poolObjects[obj->actorSlot];

    if (hugeAnimStruct.bankLoadStep == SINGLE_BANK_START) {
        s32 k;

        for (k = 0; k < HUGE_ANIM_FIELDER_COUNT; k++) {
            if (BANK_CHAR_ID(k) < 0) {
                break;
            }
        }
        BANK_CHAR_ID(k) = rec->charId;
        if (hugeAnimStruct.endOfGameLineup == 0) {
            rec->fielderBank = hugeAnimStruct.animBanks[k + LINEUP_ANIM_BANK_FIRST];
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_FIELDING], (s32)rec->fielderBank, 0, 0);
        } else {
            rec->eventBank = hugeAnimStruct.animBanks[k + LINEUP_ANIM_BANK_FIRST];
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_END_OF_GAME], (s32)rec->eventBank, 0, 0);
        }
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_WAIT;
    } else if (MODEL_ANIM_READY) {
        if (hugeAnimStruct.endOfGameLineup == 0) {
            ANIMGet(rec->fielderBank);
        } else {
            ANIMGet(rec->eventBank);
        }
        return TRUE;
    }
    return FALSE;
}
/* One 16-byte entry of the file table at characterHandFiles; the low 28 bits of
 * `size` are the file size. */
typedef struct FileTableEntry {
    u32 _00;
    u32 size;
    u32 _08;
    u32 _0C;
} FileTableEntry;
/* Largest of the six consecutive file entries starting at `idx`. */
static inline u32 maxFileSizeOfSix(u32 maxSize, s32 idx) {
    s32 k;

    for (k = 0; k < HAND_FILES_PER_CHARACTER; k++) {
        u32 v = ((FileTableEntry*)characterHandFiles)[idx + k].size & 0x0FFFFFFF;
        if (maxSize < v) {
            maxSize = v;
        }
    }
    return maxSize;
}
static inline int loadSlotAnimBank(int slot) {
    CharacterModel* rec = &hugeAnimStruct.poolObjects[slot];

    if (hugeAnimStruct.bankLoadStep == SINGLE_BANK_START) {
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_WAIT;
        BANK_CHAR_ID(slot) = rec->charId;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            rec->eventBank = hugeAnimStruct.animBanks[0];
            loadCharacterSelectAnimFile(rec->charId, rec->eventBank);
        } else if (slot >= ACTOR_SLOT_OFFENCE_FIRST) {
            rec->eventBank = hugeAnimStruct.animBanks[0];
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_EVENT], (s32)rec->eventBank, 0, 0);
        } else {
            rec->eventBank = (ANIMBank*)SLOT_ANIM_BANK(slot, SLOT_BANK_EVENT);
            loadCharacterSelectAnimFile(rec->charId, rec->eventBank);
        }
    } else if (MODEL_ANIM_READY) {
        ANIMGet(rec->eventBank);
        return 1;
    }
    return 0;
}
static inline int loadExtraSlotAnimBank(int slot) {
    CharacterModel* rec = &hugeAnimStruct.poolObjects[slot];

    if (hugeAnimStruct.bankLoadStep == SINGLE_BANK_START) {
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_WAIT;
        BANK_CHAR_ID(slot) = rec->charId;
        rec->eventBank = hugeAnimStruct.animBanks[4];
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_END_OF_GAME], (s32)rec->eventBank, 0, 0);
    } else if (MODEL_ANIM_READY) {
        ANIMGet(rec->eventBank);
        return 1;
    }
    return 0;
}
static inline s32 getAnimBone(CharacterModel* obj, int which) {
    if (obj != NULL) {
        return obj->partBones[which];
    }
    return NO_BONE;
}
static inline void swapMirrorPair(MirrorBoneOwner* owner, u16 first, u16 second) {
    u16 b;
    u16 a;

    a = owner->slot[first];
    b = owner->slot[second];
    if (a != SHORT_TABLE_END && b != SHORT_TABLE_END) {
        owner->order[a] = b;
        owner->order[b] = a;
    }
}
static inline void swapMirrorPairs(MirrorBoneOwner* owner, u16 (*pairs)[2]) {
    for (; (*pairs)[0] != SHORT_TABLE_END; pairs++) {
        swapMirrorPair(owner, (*pairs)[0], (*pairs)[1]);
    }
}
static inline void swapMirrorPairsNonEmpty(MirrorBoneOwner* owner, u16 (*pairs)[2]) {
    s32 i;
    u16(*p)[2];

    p = pairs;
    i = 0;
    do {
        swapMirrorPair(owner, (*p)[0], (*p)[1]);
        p++;
    } while (pairs[++i][0] != SHORT_TABLE_END);
}
static inline void copyBankDesc(HandPart* dst, HandPart* src) {
    dst->loaded = src->loaded;
    dst->slot = src->slot;
    dst->effect.header = src->effect.header;
    dst->effect.tracks = src->effect.tracks;
    dst->effect.categories = src->effect.categories;
    dst->effect.file = src->effect.file;
    dst->effect.cur = src->effect.cur;
    memcpy(&dst->effect.ctl, &src->effect.ctl, sizeof(dst->effect.ctl));
    memcpy(dst->effect.seqTables, src->effect.seqTables, sizeof(dst->effect.seqTables));
}

static inline void saveBankDesc(HandPart* bankCopy, HandPart* src) {
    copyBankDesc(&bankCopy[src->slot % 6], src);
}

static inline u8 finishHandItemLoad(u32 tex) {
    HandPart* block;
    s32 i;
    void* layout;
    void* geo;
    Actor** partSlot;
    u8 ret;

    if (g_FileLoader.loadPending == 0) {
        block = (HandPart*)handItemLoadBlock;
        handItemReadStarted = 0;
        for (i = 0; i < 4; i++) {
            if (block->loaded[i] != NULL) {
                block->loaded[i] = (void*)((u8*)block->loaded + (uptr)block->loaded[i]);
            }
        }
        partSlot = &hugeAnimStruct.modelEntries[block->slot].actor;
        layout = block->loaded[handItemPartOrder[0]];
        geo = block->loaded[handItemPartOrder[1]];
        LoadActorLayout(layout);
        convertGeometryAndSknHeader(geo, NULL);
        haveActLayoutPointToGeoHeader(layout, geo);
        UpdateTexturePalettePointers(geo, (void*)tex);
        initHandItemActorEntry((ActorObjectTable*)hugeAnimStruct.modelEntries, block->slot, block->slot, (ActorLayout*)layout);
        if (block->loaded[2] != NULL) {
            relocateMorphFile(block->loaded[handItemPartOrder[2]]);
            bindMorphTracksToActor(block->loaded[handItemPartOrder[2]], partSlot);
        }
        block->effect.header = block->loaded[handItemPartOrder[3]];
        bindMorphFile(block->loaded[handItemPartOrder[2]], &block->effect);
        handItemLoadBlock = NULL;
        ret = TRUE;
    } else {
        ret = FALSE;
    }
    return ret;
}

static inline u8 loadAlternatingHandItems(HandItemSet* owner) {
    u8 isFlagClear;
    s32 kind;
    HandPart* target;
    u32 tex;

    tex = handItemSetTexPalette;
    isFlagClear = (owner->fieldingArm == 0);
    if (handItemReadStarted == 0 && MODEL_ANIM_READY) {
        kind = 1 - isFlagClear;
        if (isFlagClear != owner->fieldingArm) {
            kind = 3 - isFlagClear;
        }
        if (isFlagClear != 0) {
            target = &owner->blocks[0];
        } else {
            target = &owner->blocks[1];
        }
        handItemLoadBlock = (u8*)target;
        handItemReadStarted = 1;
        loadCharacterHandItem(owner->charId, kind, ((HandPart*)handItemLoadBlock)->loaded);
    }
    return finishHandItemLoad(tex);
}

static inline u8 loadSecondHandItem(HandItemSet* owner, s32 itemKind) {
    HandPart* target;
    u32 tex;

    tex = handItemSetTexPalette;
    if (handItemReadStarted == 0 && MODEL_ANIM_READY) {
        target = &owner->blocks[1];
        handItemLoadBlock = (u8*)target;
        handItemReadStarted = 1;
        loadCharacterHandItem(owner->charId, itemKind, ((HandPart*)handItemLoadBlock)->loaded);
    }
    return finishHandItemLoad(tex);
}

static inline u8 loadFirstHandItem(HandItemSet* owner, s32 itemKind) {
    HandPart* target;
    u32 tex;

    tex = handItemSetTexPalette;
    if (handItemReadStarted == 0 && MODEL_ANIM_READY) {
        target = &owner->blocks[0];
        handItemLoadBlock = (u8*)target;
        handItemReadStarted = 1;
        loadCharacterHandItem(owner->charId, itemKind, target->loaded);
    }
    return finishHandItemLoad(tex);
}

extern void setCharacterLight(ActorObjectEntry* entry);
typedef struct MtxCopy {
    Mtx m;
} MtxCopy;
static inline void applyActorControls(ActorObjectTable* table) {
    ActorObjectEntry* entry;
    s32 i;
    CharacterModel* obj;

    for (i = 0; i < table->count; i++) {
        obj = hugeAnimStruct.objects[i];
        if (obj == NULL) {
            continue;
        }
        entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
        if (entry->actor == NULL) {
            continue;
        }
        if (entry->applyControl != 0) {
            ACTApplySkinning(entry->actor);
        }
    }
}

/* Forward declarations: functions are defined below in address order. */
f32 (*makeBillboardRotation(Mtx a, Mtx out))[4];
void setupCharacterModel(CharacterModel* obj, s32 slot, s32 objIndex, void (*callback)(ActorObjectEntry*));
void applyOrClearCharacterAnimation(s32 index, int anim, u8 loop, u8 keepRootMotion, s16 frame, u8 mirrored, s32 blendFrames);
void applyCharacterAnimation(s32 index, int anim, u8 loop, u8 keepRootMotion, s16 frame, u8 mirrored, s32 blendFrames);
void updateCharacterActors(ActorObjectTable* table);
void renderActorInView(Actor* actor, int group, MtxPtr camera, u8 numLights, ...);

/* Runs the entry's callback, then draws its actor with the stored light arguments.
 * drawActorShadow is defined before drawActorEntryInView but has this body inlined, so it lives here. */
static inline void drawActorEntry(ActorObjectEntry* entry, int group, MtxPtr camera) {
    Actor* actor = entry->actor;
    u32* args = entry->drawArgs;

    if (entry->callback != NULL) {
        entry->callback(entry);
    }
    switch (entry->drawArgCount) {
    case 0:
        renderActorInView(actor, group, camera, 0);
        break;
    case 1:
        renderActorInView(actor, group, camera, 1, args[0]);
        break;
    case 2:
        renderActorInView(actor, group, camera, 2, args[0], args[1]);
        break;
    case 3:
        renderActorInView(actor, group, camera, 3, args[0], args[1], args[2]);
        break;
    case 4:
        renderActorInView(actor, group, camera, 4, args[0], args[1], args[2], args[3]);
        break;
    case 5:
        renderActorInView(actor, group, camera, 5, args[0], args[1], args[2], args[3], args[4]);
        break;
    case 6:
        renderActorInView(actor, group, camera, 6, args[0], args[1], args[2], args[3], args[4], args[5]);
        break;
    case 7:
        renderActorInView(actor, group, camera, 7, args[0], args[1], args[2], args[3], args[4], args[5], args[6]);
        break;
    case 8:
        renderActorInView(actor, group, camera, 8, args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
        break;
    }
}

/* convertTextureHeader stores each index one record after its image header. */
typedef struct FontTextureFile {
    /* 0x00 */ u8 _00[sizeof(TextureRecord)];
    /* 0x20 */ TextureRecord entries[1];
} FontTextureFile;

static inline TextBank* fontTextureBank(FontTextureFile* file, int index) {
    return (TextBank*)((u8*)file + file->entries[index].index * sizeof(TextureRecord) + 4);
}

void initFontTextureBanks(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        screenTextArray.fontTextures[i] = screenTextArray.fontTextureFile + ((u32*)screenTextArray.fontTextureFile)[i];
    }
    for (i = 0; i < 4; i++) {
        convertTextureHeader(screenTextArray.fontTextures[i]);
        screenTextArray.textBanks[8 + i] = fontTextureBank((FontTextureFile*)screenTextArray.fontTextures[i], 0);
    }
    convertTextureHeader(screenTextArray.iconTextureFile);
    for (i = 0; i < 9; i++) {
        screenTextArray.textBanks[12 + i] = fontTextureBank((FontTextureFile*)screenTextArray.iconTextureFile, i);
    }
    screenTextArray.texCoordScaleX = 1;
    screenTextArray.texCoordScaleY = 1;
}

void resetScreenTextBlocks(void) {
    s32 i;

    for (i = 0; i < 30; i++) {
        screenTextArray.blocks[i].state = 0;
        screenTextArray.channels[i].graphics = NULL;
    }
    screenTextArray.skipFlags = 0;
}

void relocateTextBank(TextBank* bank) {
    s32 count = bank->count;
    u32* p = (u32*)bank->strings;

    do {
        *p += (u32)bank;
        p++;
    } while (--count != 0);
}

ActorObjectEntry* getAnimObjectActor(CharacterModel* obj) {
    return &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
}

CharacterModel* selectToyFieldActor(CharacterModel* obj, BOOL second) {
    CharacterModel* other;
    s32 idx;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        return obj;
    }
    idx = obj->actorSlot % TOY_FIELD_PLAYER_COUNT;
    hugeAnimStruct.poolObjects[idx + TOY_FIELD_PLAYER_COUNT].drawMode = DRAW_MODE_HIDDEN;
    hugeAnimStruct.poolObjects[idx].drawMode = DRAW_MODE_HIDDEN;
    other = hugeAnimStruct.objectPtrs[idx] = &hugeAnimStruct.poolObjects[idx + (second != 0) * TOY_FIELD_PLAYER_COUNT];
    if (other->actorSlot != obj->actorSlot) {
        applyOrClearCharacterAnimation(idx, obj->animId, obj->loop, obj->keepRootMotion, 0, obj->mirrored, obj->blendFrames);
        other->nextAnimId = obj->nextAnimId;
        other->nextStartFrame = obj->nextStartFrame;
        other->nextStart = obj->nextStart;
        other->nextLoop = obj->nextLoop;
        other->nextKeepRootMotion = obj->nextKeepRootMotion;
        other->nextMirrored = obj->nextMirrored;
        other->nextBlendFrames = obj->nextBlendFrames;
        other->nextIsBatOrPitch = obj->nextIsBatOrPitch;
        other->queuedAnimId = obj->queuedAnimId;
        other->queuedStartFrame = obj->queuedStartFrame;
        other->queuedLoop = obj->queuedLoop;
        other->queuedKeepRootMotion = obj->queuedKeepRootMotion;
        other->queuedMirrored = obj->queuedMirrored;
        other->queuedBlendFrames = obj->queuedBlendFrames;
        other->queuedIsBatOrPitch = obj->queuedIsBatOrPitch;
    }
    return other;
}

void attachPropToBone36(s32 index, int hand) {
    Actor* src;
    ActorObjectTable* ballTable;
    CharacterModel* obj;
    ActorObjectTable* table;
    ActorObjectEntry* entry;
    u16 bone;
    s32 i;

    if (index < 0 || index >= HUGE_ANIM_OBJECT_COUNT) {
        return;
    }
    if ((obj = hugeAnimStruct.objects[index]) == NULL || (table = hugeAnimStruct.actorTables[0]) == NULL ||
        (ballTable = hugeAnimStruct.actorTables[1]) == NULL) {
        return;
    }
    bone = obj->partBones[36];
    if (bone == NO_BONE) {
        return;
    }
    if (hand < 0 || hand >= 5) {
        hand = 4;
    }
    entry = &table->entries[obj->actorSlot];
    if (hand == 4) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        return;
    }
    src = ballTable->entries[21 + hand].actor;
    for (i = 0; i < src->totalBones; i++) {
        if (src->boneArray[i]->dispObj != NULL) {
            ACTShareBoneDisplayObject(entry->actor, bone, src, i);
            return;
        }
    }
}

void updateSpecialCharacterParts(void) {
    s32 i;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        CharacterModel* obj = hugeAnimStruct.objects[i];
        ActorObjectEntry* entry;

        if (obj == NULL) {
            continue;
        }
        entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
        switch (obj->charId) {
        case CHAR_ID_BOWSERJR:
            updateBowserJrHandParts(obj, entry);
            break;
        case CHAR_ID_GOOMBA:
        case CHAR_ID_PARAGOOMBA:
            updateGoombaBatAttach(obj);
            break;
        case CHAR_ID_PETEY:
#if VERSION >= VERSION_JP // the demos leave blendScale as fn_80017DBC set it
            entry->actor->blendScale = 1;
#endif
        case CHAR_ID_MONTY:
            updateSpecialBatAttach(obj, entry);
            break;
        case CHAR_ID_BOO:
        case CHAR_ID_KINGBOO:
            updateBooFade(obj, entry);
            break;
#if VERSION >= VERSION_JP // the demos set this once, when the character is loaded
        case CHAR_ID_YOSHI:
        case CHAR_ID_WARIO:
        case CHAR_ID_KOOPA_GREEN:
        case CHAR_ID_NOKI_BLUE:
        case CHAR_ID_NOKI_RED:
        case CHAR_ID_NOKI_GREEN:
        case CHAR_ID_KOOPA_RED:
            entry->actor->blendScale = 1;
            break;
        case CHAR_ID_PARATROOPA_RED:
        case CHAR_ID_PARATROOPA_GREEN:
            if (obj->animId == CHARACTER_ANIM_WINDUP) {
                entry->actor->blendScale = 0;
            } else {
                entry->actor->blendScale = 1;
            }
            break;
#endif
        }
    }
}

u32 getDrawingActorObject(void* unused) {
    return drawingActorObject;
}

void clearAllActorTevCallbacks(void) {
    s32 i;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        clearObjectField5C(i);
    }
}

void clearActorTevCallback(s8 index) {
    clearObjectField5C(index);
}

void setActorTevCallback(s8 index, u32 value) {
    CharacterModel* obj;

    if (index < 0 || index >= HUGE_ANIM_OBJECT_COUNT) {
        return;
    }
    obj = hugeAnimStruct.objects[index];
    if (obj == NULL) {
        return;
    }
    obj->tevCallback = value;
}

void applyYScale14Over15(void* a, void* b) {
    MtxCopy tmp = *(const MtxCopy*)yScale14Over15Mtx;

    PSMTXConcat(tmp.m, (f32(*)[4])a, (f32(*)[4])b);
}

void billboardModelBone(StadiumModel* a, Mtx m, u16 index) {
    Mtx local;
    MtxCopy tmp = *(const MtxCopy*)yScale15Over14Mtx;
    f32(*dst)[4];

    PSMTXConcat(tmp.m, m, local);
    local[0][3] = 0.0f;
    local[1][3] = 0.0f;
    local[2][3] = 0.0f;
    PSMTXInverse(local, local);
    dst = (*(Actor**)a)->boneArray[index]->forwardMtx;
    local[0][3] = dst[0][3];
    local[1][3] = dst[1][3];
    local[2][3] = dst[2][3];
    PSMTXCopy(local, dst);
}

void makeBillboardMtx(Mtx a, Mtx m, Mtx out) {
    Mtx local;
    MtxCopy tmp = *(const MtxCopy*)yScale15Over14Mtx;

    PSMTXConcat(tmp.m, m, local);
    local[0][3] = 0.0f;
    local[1][3] = 0.0f;
    local[2][3] = 0.0f;
    PSMTXInverse(local, local);
    local[0][3] = a[0][3];
    local[1][3] = a[1][3];
    local[2][3] = a[2][3];
    PSMTXCopy(local, out);
}

f32 (*makeBillboardRotation(Mtx a, Mtx out))[4] {
    MtxCopy tmp = *(const MtxCopy*)yScale15Over14Mtx;

    PSMTXConcat(tmp.m, a, out);
    out[2][3] = out[1][3] = out[0][3] = 0.0f;
    PSMTXInverse(out, out);
    return out;
}
void releaseFielderObjects(void) {
    HandPart* pose;
    HandItemSet* items;
    s32 idx;
    s32 i;

    for (idx = 0; idx < HUGE_ANIM_FIELDER_COUNT; idx++) {
        if (hugeAnimStruct.objectPtrs[idx] != NULL && hugeAnimStruct.objectPtrs[idx]->handPose != NULL &&
            hugeAnimStruct.objectPtrs[idx]->objIndex == idx) {
            pose = hugeAnimStruct.objectPtrs[idx]->handPose;
            pose->objIndex = -1;
            pose->effect.cur = -2;
            hugeAnimStruct.objectPtrs[idx]->handPose = NULL;
        }
        if (hugeAnimStruct.objectPtrs[idx] != NULL && hugeAnimStruct.objectPtrs[idx]->handItems != NULL &&
            hugeAnimStruct.objectPtrs[idx]->objIndex == idx) {
            items = hugeAnimStruct.objectPtrs[idx]->handItems;
            items->lastObjIndex = items->objIndex;
            items->objIndex = -1;
            items->blocks[0].effect.cur = -2;
            items->blocks[1].effect.cur = -2;
            hugeAnimStruct.objectPtrs[idx]->handItems = NULL;
        }
        hugeAnimStruct.objectPtrs[idx]->active = 0;
        hugeAnimStruct.objectPtrs[idx] = NULL;
        for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
            if (hugeAnimStruct.slotOwner[i] == idx) {
                hugeAnimStruct.slotOwner[i] = -1;
            }
        }
    }
}

void releaseRunnerObjects(void) {
    HandPart* effect;
    HandItemSet* owner;
    int i;
    int j;
    int idx;

    for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
        idx = i + ACTOR_SLOT_OFFENCE_FIRST;
        if (hugeAnimStruct.objectPtrs[idx] != NULL) {
            effect = hugeAnimStruct.objectPtrs[idx]->handPose;
            if (effect != NULL && hugeAnimStruct.objectPtrs[idx]->objIndex == idx) {
                effect->objIndex = -1;
                effect->effect.cur = -2;
                hugeAnimStruct.objectPtrs[idx]->handPose = NULL;
            }
        }
        if (hugeAnimStruct.objectPtrs[idx] != NULL) {
            owner = hugeAnimStruct.objectPtrs[idx]->handItems;
            if (owner != NULL && hugeAnimStruct.objectPtrs[idx]->objIndex == idx) {
                owner->lastObjIndex = owner->objIndex;
                owner->objIndex = -1;
                owner->blocks[0].effect.cur = -2;
                owner->blocks[1].effect.cur = -2;
                hugeAnimStruct.objectPtrs[idx]->handItems = NULL;
            }
        }
        if (hugeAnimStruct.objectPtrs[idx] != NULL) {
            hugeAnimStruct.objectPtrs[idx]->active = 0;
            hugeAnimStruct.objectPtrs[idx] = NULL;
        }
        for (j = 0; j < HUGE_ANIM_OBJECT_COUNT; j++) {
            if (hugeAnimStruct.slotOwner[j] == idx) {
                hugeAnimStruct.slotOwner[j] = -1;
            }
        }
    }
}

void releaseObjectParts(int index) {
    CharacterModel** slot = &((CharacterModel**)HA(OFFSET_OF(HugeAnimStruct, objects)))[index];
    HandPart* pose;
    HandItemSet* items;

    if (*slot == NULL) {
        return;
    }
    pose = (*slot)->handPose;
    if (pose != NULL) {
        pose->objIndex = -1;
        pose->effect.cur = -2;
        (*slot)->handPose = NULL;
    }
    items = (*slot)->handItems;
    if (items == NULL) {
        return;
    }
    items->lastObjIndex = items->objIndex;
    items->objIndex = -1;
    items->blocks[0].effect.cur = -2;
    items->blocks[1].effect.cur = -2;
    (*slot)->handItems = NULL;
}

void releaseAnimObject(int index) {
    CharacterModel** slot = &((CharacterModel**)HA(OFFSET_OF(HugeAnimStruct, objects)))[index];
    HandPart* pose;
    HandItemSet* items;
    s32 i;

    if (*slot != NULL) {
        pose = (*slot)->handPose;
        if (pose != NULL) {
            pose->objIndex = -1;
            pose->effect.cur = -2;
            (*slot)->handPose = NULL;
        }
        items = (*slot)->handItems;
        if (items != NULL) {
            items->lastObjIndex = items->objIndex;
            items->objIndex = -1;
            items->blocks[0].effect.cur = -2;
            items->blocks[1].effect.cur = -2;
            (*slot)->handItems = NULL;
        }
        (*slot)->active = 0;
    }
    *slot = NULL;
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        if (hugeAnimStruct.slotOwner[i] == index) {
            hugeAnimStruct.slotOwner[i] = -1;
        }
    }
}

BOOL selectHandItems(void* objPtr, s32 kind, s32 seq) {
    CharacterModel* obj = objPtr;
    HandPart bankCopy[6];
    u8 used[6] = {0, 0, 0, 0, 0, 0};
    int idx = obj->objIndex;
    s32 i;
    s32 first;
    s32 second;
    s32 spare;

    saveBankDesc(bankCopy, &hugeAnimStruct.recordObjects[idx * 3].blocks[0]);
    saveBankDesc(bankCopy, &hugeAnimStruct.recordObjects[idx * 3].blocks[1]);
    saveBankDesc(bankCopy, &hugeAnimStruct.recordObjects[idx * 3 + 1].blocks[0]);
    saveBankDesc(bankCopy, &hugeAnimStruct.recordObjects[idx * 3 + 1].blocks[1]);
    saveBankDesc(bankCopy, &hugeAnimStruct.recordObjects[idx * 3 + 2].blocks[0]);
    saveBankDesc(bankCopy, &hugeAnimStruct.recordObjects[idx * 3 + 2].blocks[1]);

    if ((u32)(kind - 2) > 2) {
        if (obj->battingStance != 0) {
            first = 2;
            second = 3;
        } else {
            first = 4;
            second = 5;
        }
    } else if (obj->fieldingArm != 0) {
        first = 4;
        second = 1;
    } else {
        first = 0;
        second = 3;
    }

    copyBankDesc(&obj->handItems->blocks[0], &bankCopy[first]);
    copyBankDesc(&obj->handItems->blocks[1], &bankCopy[second]);
    used[first] = 1;
    used[second] = 1;

    spare = 0;
    for (i = 0; i < 6; i++) {
        if (used[i] == 0) {
            switch (spare) {
            case 0:
                copyBankDesc(&hugeAnimStruct.recordObjects[idx * 3 + 1].blocks[0], &bankCopy[i]);
                break;
            case 1:
                copyBankDesc(&hugeAnimStruct.recordObjects[idx * 3 + 1].blocks[1], &bankCopy[i]);
                break;
            case 2:
                copyBankDesc(&hugeAnimStruct.recordObjects[idx * 3 + 2].blocks[0], &bankCopy[i]);
                break;
            case 3:
                copyBankDesc(&hugeAnimStruct.recordObjects[idx * 3 + 2].blocks[1], &bankCopy[i]);
                break;
            }
            spare++;
        }
    }

    linkHandAttachBone(obj->objIndex, 0);
    linkHandAttachBone(obj->objIndex, 1);

    selectMorphTrack(&obj->handItems->blocks[0].effect, kind, seq);
    selectMorphTrack(&obj->handItems->blocks[1].effect, kind, seq);
    return TRUE;
}

void setupHandItemModel(HandPart* block, void* texPalette, u8* partIndex) {
    void* layout;
    void* geo;
    u8* partSlot;

    partSlot = (u8*)hugeAnimStruct.modelEntries + block->slot * 0x90 + 0x34;
    layout = block->loaded[partIndex[0]];
    geo = block->loaded[partIndex[1]];

    LoadActorLayout(layout);
    convertGeometryAndSknHeader(geo, NULL);
    haveActLayoutPointToGeoHeader(layout, geo);
    UpdateTexturePalettePointers(geo, texPalette);
    initHandItemActorEntry((ActorObjectTable*)hugeAnimStruct.modelEntries, block->slot, block->slot, (ActorLayout*)layout);

    if (block->loaded[2] != NULL) {
        relocateMorphFile(block->loaded[partIndex[2]]);
        bindMorphTracksToActor(block->loaded[partIndex[2]], partSlot);
    }

    block->effect.header = block->loaded[partIndex[3]];
    bindMorphFile(block->loaded[partIndex[2]], &block->effect);
}

#define handItemPartOrder (*(handItemPartOrder_view_800127f8*)&handItemPartOrder)

static inline void linkHandItemNode(s32 playerIdx) {
    s32 count;
    CharacterModel* obj;
    s16 handIndex;
    uptr actorAddr;
    s32 slot;
    s32 i;
    s32 boneID;
    Actor* actor;
    sBone* bone;
    Actor* src;

    obj = hugeAnimStruct.objects[playerIdx];
    slot = loadModelHandSlot;
    boneID = obj != NULL ? obj->partBones[handAttachBoneIDs[slot]] : NO_BONE;
    if (boneID == NO_BONE) {
        return;
    }

    handIndex = handItemFileBase[obj->charId];
    actorAddr = (uptr)&obj->actor;
    i = 0;
    do {
        actor = *(Actor**)actorAddr;
        if (handIndex >= 0 && obj->handItems != NULL) {
            bone = actor->boneArray[boneID];
            if (slot & 1) {
                src = hugeAnimStruct.modelEntries[obj->handItems->blocks[1].slot].actor;
            } else {
                src = hugeAnimStruct.modelEntries[obj->handItems->blocks[0].slot].actor;
            }
            if (src == NULL) {
                return;
            }
            count = src->totalBones;
            do {
                sBone* candidate = src->boneArray[count - 1];

                count--;
                if (candidate->dispObj != NULL) {
                    bone->dispObj = candidate->dispObj;
                    return;
                }
            } while (count != 0);
            return;
        }
        actorAddr -= sizeof(Actor*);
    } while (i-- != 0);
}

/* Scale a colour channel by a fade factor. */
static u8 fadeColorChannel(f32 fade, u8 value) {
    return fade * (f32)value;
}

BOOL LoadModel(void* objPtr) {
    void* texPalette;
    CharacterModel* obj = objPtr;
    HandPart* block;
    void* partSlot;
    void* geo;
    void* layout;
    u8* partIndex;
    s32 i;

    if (obj == NULL) {
        OSPanic("model.c", EU_VALUE(0x22FD, DEMO_VALUE(0x2269, 0x22E6)), " Character Data None \n");
        return FALSE;
    }
    if (obj->handItems == NULL) {
        OSPanic("model.c", EU_VALUE(0x2301, DEMO_VALUE(0x226D, 0x22EA)), " Character Parts Data None \n");
        return FALSE;
    }

    if (loadModelStarted == 0 && MODEL_ANIM_READY) {
        HandItemSet* owner = obj->handItems;

        if (owner->fieldingArm != 0) {
            block = &owner->blocks[1];
            loadModelBlock = block;
            loadCharacterHandItem(obj->handItems->charId, 5, block->loaded);
            loadModelHandSlot = 1;
        } else {
            block = &owner->blocks[0];
            loadModelBlock = block;
            loadCharacterHandItem(obj->handItems->charId, 0, block->loaded);
            loadModelHandSlot = 0;
        }
        loadModelStarted = 1;
    }

    if (g_FileLoader.loadPending == 0) {
        block = loadModelBlock;
        texPalette = obj->handItems->texPalette;
        for (i = 0; i < 4; i++) {
            if (block->loaded[i] != NULL) {
                block->loaded[i] = (void*)((u8*)block->loaded + (uptr)block->loaded[i]);
            }
        }
        partSlot = &hugeAnimStruct.modelEntries[block->slot].actor;
        layout = block->loaded[handItemPartOrder[0]];
        geo = block->loaded[handItemPartOrder[1]];
        LoadActorLayout(layout);
        convertGeometryAndSknHeader(geo, NULL);
        haveActLayoutPointToGeoHeader(layout, geo);
        UpdateTexturePalettePointers(geo, texPalette);
        initHandItemActorEntry((ActorObjectTable*)hugeAnimStruct.modelEntries, block->slot, block->slot, (ActorLayout*)layout);
        if (block->loaded[2] != NULL) {
            partIndex = handItemPartOrder;
            relocateMorphFile(block->loaded[partIndex[2]]);
            bindMorphTracksToActor(block->loaded[partIndex[2]], partSlot);
        }
        block->effect.header = block->loaded[handItemPartOrder[3]];
        bindMorphFile(block->loaded[handItemPartOrder[2]], &block->effect);

        linkHandItemNode(obj->objIndex);

        loadModelStarted = 0;
        loadModelBlock = NULL;
        return TRUE;
    }
    return FALSE;
}

#undef handItemPartOrder

BOOL loadCharacterHandItemSets(void* objPtr) {
    CharacterModel* obj = objPtr;
    s32 charId = obj->charId;
    s32 slot = obj->objIndex;
    u8 phase = handItemSetStep;
    HandItemSet* owner;
    u32 tex;
    s32 groupIndex;

    if (phase < 3) {
        owner = &hugeAnimStruct.recordObjects[slot * 3];
    } else if (phase < 6) {
        owner = &hugeAnimStruct.recordObjects[slot * 3 + 1];
    } else if (phase < 9) {
        owner = &hugeAnimStruct.recordObjects[slot * 3 + 2];
    }

    switch (phase) {
    case 0:
    case 3:
    case 6:
        tex = (u32)*(void**)obj->modelData;
        owner->texPalette = (void*)tex;
        handItemSetTexPalette = tex;
        owner->charId = charId;
        if (handItemSetStep == 0) {
            owner->lastObjIndex = owner->objIndex;
            owner->objIndex = obj->objIndex;
        } else {
            owner->lastObjIndex = 9;
            owner->objIndex = 9;
        }
        owner->fieldingArm = obj->fieldingArm;
        owner->battingStance = obj->battingStance;
        owner->ready = 1;
        groupIndex = slot * 3;
        groupIndex = handItemSetStep / 3 + groupIndex;
        handItemSetStep++;
        owner->blocks[0].slot = groupIndex * 2;
        owner->blocks[1].slot = groupIndex * 2 + 1;
        break;
    case 1:
    case 2:
        if (loadAlternatingHandItems(owner)) {
            owner->fieldingArm = !owner->fieldingArm;
            handItemSetStep++;
        }
        break;
    case 4:
        if (loadSecondHandItem(owner, 1)) {
            handItemSetStep = 5;
        }
        break;
    case 5:
        if (loadFirstHandItem(owner, 0)) {
            handItemSetStep = 6;
        }
        break;
    case 7:
        if (loadSecondHandItem(owner, 5)) {
            handItemSetStep = 8;
        }
        break;
    case 8:
        if (loadFirstHandItem(owner, 4)) {
            obj->handItems = &hugeAnimStruct.recordObjects[slot * 3];
            handItemSetStep = 0;
            handItemSetTexPalette = 0;
            return TRUE;
        }
        break;
    default:
        break;
    }
    return FALSE;
}

static inline u8 loadLeftHandItem(s32 lowPart, u8 selSet) {
    s32 kind;
    u32 tex;
    u8 match;
    HandItemSet* sub;

    tex = handItemTexPalette;
    sub = (HandItemSet*)handItemLoadOwner;
    match = (u8)(lowPart == selSet);
    if (handItemReadStarted == 0 && MODEL_ANIM_READY) {
        if (lowPart && sub->fieldingArm != 1) {
            kind = 2;
        } else if ((int)match != 0) {
            kind = 4;
        } else {
            kind = 0;
        }
        handItemLoadBlock = (u8*)sub;
        handItemReadStarted = 1;
        loadCharacterHandItem(sub->charId, kind, sub->blocks[0].loaded);
    }
    return finishHandItemLoad(tex);
}

static inline u8 loadRightHandItem(s32 lowPart, u8 selSet) {
    s32 kind;
    u32 tex;
    u8 match;
    HandItemSet* sub;

    tex = handItemTexPalette;
    sub = (HandItemSet*)handItemLoadOwner;
    match = (u8)(lowPart == selSet);
    if (handItemReadStarted == 0 && MODEL_ANIM_READY) {
        if (lowPart && sub->fieldingArm != 0) {
            kind = 3;
        } else if ((int)match != 0) {
            kind = 5;
        } else {
            kind = 1;
        }
        handItemLoadBlock = (u8*)&sub->blocks[1];
        handItemReadStarted = 1;
        loadCharacterHandItem(sub->charId, kind, ((HandPart*)handItemLoadBlock)->loaded);
    }
    return finishHandItemLoad(tex);
}

BOOL loadHandItems(void* actorPtr) {
    CharacterModel* actor = actorPtr;
    s32 charSlot = actor->charId;
    s32 part = actor->objIndex;
    u8 selSet;
    s32 sel;
    HandItemSet* rec;
    u8 i;
    u8 k;
    void* palette;
    u8 ready;

    if (handItemLoadActive == 0) {
        handItemLoadActive = 1;
        palette = *(void**)actor->modelData;
        handItemTexPalette = (u32)palette;

        for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
            if (hugeAnimStruct.recordObjects[i].charId != charSlot) {
                continue;
            }
            if (hugeAnimStruct.recordObjects[i].fieldingArm != actor->fieldingArm) {
                continue;
            }
            if (hugeAnimStruct.recordObjects[i].battingStance != actor->battingStance) {
                continue;
            }
            if (hugeAnimStruct.recordObjects[i].objIndex != -1) {
                continue;
            }
            if (hugeAnimStruct.recordObjects[i].texPalette != (void*)handItemTexPalette) {
                continue;
            }
            if (!((actor->objIndex < HUGE_ANIM_FIELDER_COUNT && hugeAnimStruct.recordObjects[i].lastObjIndex < HUGE_ANIM_FIELDER_COUNT) ||
                  (actor->objIndex >= ACTOR_SLOT_OFFENCE_FIRST && hugeAnimStruct.recordObjects[i].lastObjIndex >= ACTOR_SLOT_OFFENCE_FIRST))) {
                continue;
            }
            hugeAnimStruct.recordObjects[i].objIndex = part;
            actor->handItems = &hugeAnimStruct.recordObjects[i];
            actor->handItems->ready = TRUE;
            linkHandAttachBone(actor->objIndex, 0);
            linkHandAttachBone(actor->objIndex, 1);
            leftHandItemLoaded = 0;
            rightHandItemLoaded = 0;
            handItemLoadActive = 0;
            handItemTexPalette = 0;
            return TRUE;
        }
        if (rightHandItemLoaded == 0 && leftHandItemLoaded == 0) {
            for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
                if (hugeAnimStruct.recordObjects[i].objIndex == actor->objIndex &&
                    hugeAnimStruct.recordObjects[i].objIndex < HUGE_ANIM_FIELDER_COUNT) {
                    hugeAnimStruct.recordObjects[i].objIndex = -1;
                    break;
                }
            }
            for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
                if (hugeAnimStruct.recordObjects[i].objIndex == -1) {
                    handItemLoadOwner = (u8*)&hugeAnimStruct.recordObjects[i];
                    *(u32*)(handItemLoadOwner + 0xC8) = (u32)palette; // ->texPalette does not match
                    hugeAnimStruct.recordObjects[i].charId = charSlot;
                    hugeAnimStruct.recordObjects[i].lastObjIndex = hugeAnimStruct.recordObjects[i].objIndex;
                    hugeAnimStruct.recordObjects[i].objIndex = part;
                    hugeAnimStruct.recordObjects[i].fieldingArm = actor->fieldingArm;
                    hugeAnimStruct.recordObjects[i].battingStance = actor->battingStance;
                    break;
                }
            }
#if VERSION >= VERSION_JP // the demos do not take over the set of a character that is gone
            if (i == HUGE_ANIM_OBJECT_COUNT) {
                for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
                    rec = &hugeAnimStruct.recordObjects[i];
                    handItemLoadOwner = (u8*)rec;
                    for (k = 0; k < HUGE_ANIM_OBJECT_COUNT; k++) {
                        if (hugeAnimStruct.objectPtrs[k] != NULL &&
                            ((HandItemSet*)handItemLoadOwner)->charId == hugeAnimStruct.objectPtrs[k]->charId) {
                            break;
                        }
                    }
                    if (k == HUGE_ANIM_OBJECT_COUNT) {
                        *(u32*)&((HandItemSet*)handItemLoadOwner)->texPalette = handItemTexPalette;
                        hugeAnimStruct.recordObjects[i].charId = charSlot;
                        hugeAnimStruct.recordObjects[i].lastObjIndex = hugeAnimStruct.recordObjects[i].objIndex;
                        hugeAnimStruct.recordObjects[i].objIndex = part;
                        hugeAnimStruct.recordObjects[i].fieldingArm = actor->fieldingArm;
                        hugeAnimStruct.recordObjects[i].battingStance = actor->battingStance;
                        break;
                    }
                }
            }
#endif
        }
        ((HandItemSet*)handItemLoadOwner)->blocks[1].effect.enabled = FALSE;
        ((HandItemSet*)handItemLoadOwner)->blocks[0].effect.enabled = FALSE;
    }

    if (handItemLoadActive != 0) {
        if (part < ACTOR_SLOT_BATTER) {
            sel = actor->fieldingArm;
        } else {
            sel = actor->battingStance;
        }
        selSet = sel != 0;

        for (;;) {
            if (rightHandItemLoaded == 0) {
                ready = loadRightHandItem(part < ACTOR_SLOT_BATTER, selSet);
                if (!ready) {
                    break;
                }
                rightHandItemLoaded = 1;
            } else {
                if (leftHandItemLoaded == 0) {
                    ready = loadLeftHandItem(part < ACTOR_SLOT_BATTER, selSet);
                    if (ready) {
                        leftHandItemLoaded = 1;
                    }
                }
                break;
            }
        }

        if (rightHandItemLoaded && leftHandItemLoaded) {
            actor->handItems = (HandItemSet*)handItemLoadOwner;
            linkHandAttachBone(actor->objIndex, 0);
            linkHandAttachBone(actor->objIndex, 1);
            actor->handItems->ready = TRUE;
            handItemLoadOwner = NULL;
            handItemLoadActive = 0;
            leftHandItemLoaded = 0;
            rightHandItemLoaded = 0;
            handItemTexPalette = 0;
            return TRUE;
        }
    }
    return FALSE;
}

void allocHandItemSets(s32 count) {
    s32 maxSize = 0;
    s32 size;
    s32 i;
    s32 group;
    s32 k;

    /* This path packs six files per enabled character in table order. */
    for (i = 0, group = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (handItemFileBase[i] >= 0) {
            for (k = 0; k < HAND_FILES_PER_CHARACTER; k++) {
                size = ((FileTableEntry*)characterHandFiles)[group * HAND_FILES_PER_CHARACTER + k].size & 0x0FFFFFFF;
                if (maxSize < size) {
                    maxSize = size;
                }
            }
            group++;
        }
    }
    maxSize = (maxSize + 31) & ~31;
    handItemMemory = _OSAllocFromHeap(32, count * (maxSize * 6));
    for (i = 0; i < count * 3; i++) {
        hugeAnimStruct.recordObjects[i].blocks[0].loaded = (void**)((u8*)handItemMemory + maxSize * (i * 2));
        hugeAnimStruct.recordObjects[i].blocks[1].loaded = (void**)((u8*)handItemMemory + maxSize * (i * 2 + 1));
    }
    for (i = 0; i < count * 3; i++) {
        hugeAnimStruct.recordObjects[i].objIndex = -1;
        hugeAnimStruct.recordObjects[i].lastObjIndex = -1;
        hugeAnimStruct.recordObjects[i].charId = CHAR_ID_NONE;
        hugeAnimStruct.recordObjects[i].battingStance = 0xFF;
        hugeAnimStruct.recordObjects[i].fieldingArm = 0xFF;
        hugeAnimStruct.recordObjects[i].texPalette = NULL;
        hugeAnimStruct.recordObjects[i].ready = 0;
        hugeAnimStruct.recordObjects[i].blocks[0].slot = i * 2;
        hugeAnimStruct.recordObjects[i].blocks[1].slot = i * 2 + 1;
    }
}

void allocMatchHandItems(BOOL allCharacters) {
    u32 size;
    s16 idx;
    u32 t;
    u32 maxSize = 0;
    s32 p;
    u32 i;

    if (!allCharacters) {
        for (t = 0; t < TEAMS_PER_GAME; t++) {
            for (p = 0; p < PLAYERS_PER_TEAM; p++) {
                idx = handItemFileBase[inMemRoster[t][p].stats.CharID];
                if (idx >= 0) {
                    maxSize = maxFileSizeOfSix(maxSize, idx);
                }
            }
        }
    } else {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            idx = handItemFileBase[i];
            if (idx >= 0) {
                maxSize = maxFileSizeOfSix(maxSize, idx);
            }
        }
    }
    size = (maxSize + 31) & ~31;
    handItemMemory = _OSAllocFromHeap(32, size * (HUGE_ANIM_OBJECT_COUNT * 2));
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        hugeAnimStruct.recordObjects[i].blocks[0].loaded = (void**)((u8*)handItemMemory + size * (i * 2));
        hugeAnimStruct.recordObjects[i].blocks[1].loaded = (void**)((u8*)handItemMemory + size * (i * 2 + 1));
    }
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        hugeAnimStruct.recordObjects[i].charId = CHAR_ID_NONE;
        hugeAnimStruct.recordObjects[i].lastObjIndex = -1;
        hugeAnimStruct.recordObjects[i].objIndex = -1;
        hugeAnimStruct.recordObjects[i].fieldingArm = 0xFF;
        hugeAnimStruct.recordObjects[i].battingStance = 0xFF;
        hugeAnimStruct.recordObjects[i].texPalette = NULL;
        hugeAnimStruct.recordObjects[i].ready = 0;
        hugeAnimStruct.recordObjects[i].blocks[0].slot = i * 2;
        hugeAnimStruct.recordObjects[i].blocks[1].slot = i * 2 + 1;
    }
}

void bindObjectHandPose(s32 index, void* file, void* data) {
    CharacterModel* obj;
    HandPart* effect;

    if (index < 0 || index >= HUGE_ANIM_OBJECT_COUNT || (obj = hugeAnimStruct.objectPtrs[index]) == NULL) {
        return;
    }
    effect = &handPoses[index];
    obj->handPose = effect;
    effect->slot = obj->charId;
    effect->objIndex = obj->objIndex;
    effect->effect.header = data;
    effect->effect.file = file;
    bindMorphFile(file, &effect->effect);
}

int loadLineupEndOfGameBanks(int team) {
    s32 i;
    s32 j;

    if (hugeAnimStruct.bankLoopStep == 0) {
        hugeAnimStruct.bankLoopStep = 1;
        *(s8*)&hugeAnimStruct.bankObject = -1;
        for (j = 0; j < HUGE_ANIM_FIELDER_COUNT; j++) {
            BANK_CHAR_ID(j) = -1;
        }
    }

    if (hugeAnimStruct.bankLoopStep == 1) {
        for (i = 0; i <= HUGE_ANIM_FIELDER_COUNT - 1; i++) {
            for (j = 0; j < HUGE_ANIM_FIELDER_COUNT; j++) {
                if (hugeAnimStruct.objectPtrs[i]->charId == BANK_CHAR_ID(j)) {
                    hugeAnimStruct.objectPtrs[i]->eventBank = hugeAnimStruct.animBanks[j + LINEUP_ANIM_BANK_FIRST];
                    break;
                }
            }
            if (j >= HUGE_ANIM_FIELDER_COUNT) {
                hugeAnimStruct.bankLoadStep = SINGLE_BANK_START;
                hugeAnimStruct.bankLoopStep = 2;
                hugeAnimStruct.bankObject = i;
                break;
            }
        }
        if (i > HUGE_ANIM_FIELDER_COUNT - 1) {
            return TRUE;
        }
    }

    if (hugeAnimStruct.bankLoopStep == 2) {
        if (loadRecordAnimBank()) {
            hugeAnimStruct.bankLoopStep = 1;
        }
    }
    return FALSE;
}

BOOL preloadBatterAnimBank(int index) {
    if (index < 0) {
        return TRUE;
    }
    if (hugeAnimStruct.loadSlots[1].index == index) {
        return TRUE;
    }
    if (hugeAnimStruct.loadSlots[1].state <= LOAD_SLOT_WAIT_FOR_DISK) {
        int file;

        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            file = index * CHARACTER_FILE_COUNT + CHAR_FILE_PRACTICE_BATTING;
        } else {
            file = index * CHARACTER_FILE_COUNT + CHAR_FILE_BATTING;
        }
        if (!MODEL_ANIM_READY) {
            hugeAnimStruct.loadSlots[1].state = LOAD_SLOT_WAIT_FOR_DISK;
            return FALSE;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[file], (s32)hugeAnimStruct.loadSlots[1].dest, 0, 0);
        hugeAnimStruct.loadSlots[1].state = LOAD_SLOT_TRANSFERRING;
    } else if (MODEL_ANIM_READY) {
        hugeAnimStruct.loadSlots[1].index = index;
        hugeAnimStruct.loadSlots[1].state = LOAD_SLOT_IDLE;
        return TRUE;
    }
    return FALSE;
}

BOOL preloadBatterModel(int index) {
    if (index < 0) {
        return TRUE;
    }
    if (hugeAnimStruct.loadSlots[2].state <= LOAD_SLOT_WAIT_FOR_DISK) {
        int file = index * CHARACTER_FILE_COUNT + CHAR_FILE_MODEL;

        if (!MODEL_ANIM_READY) {
            hugeAnimStruct.loadSlots[2].state = LOAD_SLOT_WAIT_FOR_DISK;
            return FALSE;
        }
        if (loadCharacterModelFile(index, hugeAnimStruct.loadSlots[2].dest) == NULL) {
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[file], (s32)hugeAnimStruct.loadSlots[2].dest, 0, 0);
        }
        hugeAnimStruct.loadSlots[2].state = LOAD_SLOT_TRANSFERRING;
    } else if (g_FileLoader.loadPending == 0 && MODEL_ANIM_READY) {
        hugeAnimStruct.loadSlots[2].index = index;
        hugeAnimStruct.loadSlots[2].state = LOAD_SLOT_IDLE;
        return TRUE;
    }
    return FALSE;
}

BOOL preloadBatterSecondaryModel(int index) {
    if (index < 0) {
        return TRUE;
    }
    if (hugeAnimStruct.loadSlots[0].state <= LOAD_SLOT_WAIT_FOR_DISK) {
        int file = index * CHARACTER_FILE_COUNT + CHAR_FILE_SECONDARY_MODEL;

        if (!MODEL_ANIM_READY) {
            hugeAnimStruct.loadSlots[0].state = LOAD_SLOT_WAIT_FOR_DISK;
            return FALSE;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[file], (s32)hugeAnimStruct.loadSlots[0].dest, 0, 0);
        hugeAnimStruct.loadSlots[0].state = LOAD_SLOT_TRANSFERRING;
    } else if (MODEL_ANIM_READY) {
        hugeAnimStruct.loadSlots[0].index = index;
        hugeAnimStruct.loadSlots[0].state = LOAD_SLOT_IDLE;
        return TRUE;
    }
    return FALSE;
}

static inline u8 findOrLoadHandPose(CharacterModel* obj, u8 typeId, u8 slot) {
    u8 found;
    int i;

    if (handPoseSearchDone == 0) {
        for (i = 0; handPoses[i].objIndex != -2; i++) {
            if (typeId == (s8)handPoses[i].slot && handPoses[i].objIndex == -1) {
                HandPart* entry = &handPoses[i];
                obj->handPose = entry;
                found = TRUE;
                entry->slot = typeId;
                entry->objIndex = slot;
                entry->effect.file = ((void**)obj->modelData)[4];
                return found;
            }
        }
        handPoseSearchDone = 1;
        for (i = 0; handPoses[i].objIndex != -2; i++) {
            if (handPoses[i].objIndex == -1) {
                break;
            }
        }
        freeHandPoseBlock = i;
    }
    if (loadHandPose(obj, typeId, slot)) {
        handPoseSearchDone = 0;
        found = TRUE;
    } else {
        found = FALSE;
    }
    return found;
}

int loadRunnerActor(int team, int idx, int slot) {
    s32 result;

    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_PENDING) {
        return 0;
    }
    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_READY) {
        hugeAnimStruct.objects[slot] = &hugeAnimStruct.poolObjects[hugeAnimStruct.currentSlot];
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_START;
        hugeAnimStruct.loadState = CHAR_LOAD_ANIM_BANK;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_ANIM_BANK) {
        if (loadRunnerAnimBank(hugeAnimStruct.currentSlot)) {
#if VERSION >= VERSION_JP // the demos do not check for a model that is loaded already
            if (hugeAnimStruct.modelAlreadyLoaded != 0 && hugeAnimStruct.objectPtrs[slot]->handPose != NULL) {
                if (hugeAnimStruct.objectPtrs[slot]->handItems == NULL) {
                    hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
                    return 0;
                }
                hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
                return 1;
            }
#endif
            if (handPoseGroupWanted[3] != 0) {
                hugeAnimStruct.loadState = CHAR_LOAD_HAND_POSE;
            } else if (handPoseGroupWanted[4] != 0 && slot == ACTOR_SLOT_BATTER) {
                hugeAnimStruct.loadState = CHAR_LOAD_HAND_POSE;
            } else {
                hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
            }
        } else {
            return 0;
        }
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_HAND_POSE) {
        if (findOrLoadHandPose((CharacterModel*)hugeAnimStruct.objects[slot],
                                     ((CharacterModel*)hugeAnimStruct.objects[slot])->charId, slot)) {
#if VERSION >= VERSION_JP // the demos do not check for a model that is loaded already
            if (hugeAnimStruct.modelAlreadyLoaded != 0 && hugeAnimStruct.objectPtrs[slot]->handItems != NULL) {
                hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
                return 1;
            }
#endif
            hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
        } else {
            return 0;
        }
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_HAND_ITEMS) {
        if ((u8)loadHandItems(hugeAnimStruct.objects[slot])) {
            hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
            return 1;
        }
        return 0;
    }

#if VERSION >= VERSION_JP // the demos do not check for a model that is loaded already
    if (slot == ACTOR_SLOT_BATTER) {
        hugeAnimStruct.modelAlreadyLoaded = requestCharacterModel(team, idx, 1, slot, 1, CHAR_ID_NONE);
    } else {
        hugeAnimStruct.modelAlreadyLoaded = requestCharacterModel(team, idx, 1, slot, 0, CHAR_ID_NONE);
    }
    result = hugeAnimStruct.modelAlreadyLoaded;
    if (hugeAnimStruct.modelAlreadyLoaded != 0) {
        if (slot == ACTOR_SLOT_BATTER) {
            hugeAnimStruct.loadState = CHAR_LOAD_MODEL_READY;
            return 0;
        }
        if (hugeAnimStruct.objectPtrs[slot]->handItems == NULL) {
            hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
            return 0;
        }
    }
    return result;
#else
    if (slot == ACTOR_SLOT_BATTER) {
        result = requestCharacterModel(team, idx, 1, slot, 1, CHAR_ID_NONE);
    } else {
        result = requestCharacterModel(team, idx, 1, slot, 0, CHAR_ID_NONE);
    }
    if (result != 0 && hugeAnimStruct.objectPtrs[slot]->handItems == NULL) {
        hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
        return 0;
    }
    return result;
#endif
}

int loadLineupFieldingBanks(int team) {
    s32 i;
    s32 j;

    if (hugeAnimStruct.bankLoopStep == 0) {
        s32 used[HUGE_ANIM_FIELDER_COUNT];

        hugeAnimStruct.bankLoopStep = 1;
        *(s8*)&hugeAnimStruct.bankObject = -1;
        for (j = 0; j < HUGE_ANIM_FIELDER_COUNT; j++) {
            used[j] = 0;
        }
        for (i = 0; i <= HUGE_ANIM_FIELDER_COUNT - 1; i++) {
            for (j = 0; j < HUGE_ANIM_FIELDER_COUNT; j++) {
                if (hugeAnimStruct.objectPtrs[i] != NULL && hugeAnimStruct.objectPtrs[i]->charId == BANK_CHAR_ID(j)) {
                    used[j] = 1;
                    break;
                }
            }
        }
        for (j = 0; j < HUGE_ANIM_FIELDER_COUNT; j++) {
            if (used[j] == 0) {
                BANK_CHAR_ID(j) = -1;
            }
        }
    }

    if (hugeAnimStruct.bankLoopStep == 1) {
        for (i = 0; i <= HUGE_ANIM_FIELDER_COUNT - 1; i++) {
            for (j = 0; j < HUGE_ANIM_FIELDER_COUNT; j++) {
                if (hugeAnimStruct.objectPtrs[i]->charId == BANK_CHAR_ID(j)) {
                    hugeAnimStruct.objectPtrs[i]->fielderBank = hugeAnimStruct.animBanks[j + LINEUP_ANIM_BANK_FIRST];
                    break;
                }
            }
            if (j >= HUGE_ANIM_FIELDER_COUNT) {
                hugeAnimStruct.bankLoadStep = SINGLE_BANK_START;
                hugeAnimStruct.bankLoopStep = 2;
                hugeAnimStruct.bankObject = i;
                break;
            }
        }
        if (i > HUGE_ANIM_FIELDER_COUNT - 1) {
            return TRUE;
        }
    }

    if (hugeAnimStruct.bankLoopStep == 2) {
        if (loadRecordAnimBank()) {
            hugeAnimStruct.bankLoopStep = 1;
        }
    }
    return FALSE;
}

static inline void selectHandPoseRange(void) {
    if (handPoseRangePending != 0) {
        u8 flag0 = handPoseGroupWanted[0];

        handPoseRangePending = 0;
        if (flag0 != 0) {
            firstHandPoseIndex = 0;
            handPoseLoadCount = HUGE_ANIM_FIELDER_COUNT;
        } else {
            if (handPoseGroupWanted[1] != 0) {
                u8 count = handPoseLoadCount;

                firstHandPoseIndex = 0;
                handPoseLoadCount = count + 1;
            }
            if (handPoseGroupWanted[2] != 0) {
                handPoseLoadCount = handPoseLoadCount + 1;
                if (handPoseGroupWanted[1] == 0) {
                    firstHandPoseIndex = 1;
                }
            }
        }
    }
}

static inline u8 stepHandPoseLoads(void) {
    u8 ret;

    if (handPoseLoadCount == 0) {
        ret = TRUE;
    } else {
        CharacterModel* obj = hugeAnimStruct.objectPtrs[characterLoadIndex + firstHandPoseIndex];

        if (findOrLoadHandPose(obj, hugeAnimStruct.objectPtrs[characterLoadIndex + firstHandPoseIndex]->charId,
                                     characterLoadIndex + firstHandPoseIndex)) {
            characterLoadIndex = characterLoadIndex + 1;
        }
        if ((u32)handPoseLoadCount == (u32)characterLoadIndex) {
            characterLoadIndex = 0;
            ret = TRUE;
        } else {
            ret = FALSE;
        }
    }
    return ret;
}

#define LOAD_HAND_STEPS() \
    do { \
        if (hugeAnimStruct.lineupLoadStep == LINEUP_STEP_HAND_POSES) { \
            selectHandPoseRange(); \
            if (!stepHandPoseLoads()) { \
                return FALSE; \
            } \
            hugeAnimStruct.lineupLoadStep = LINEUP_STEP_HAND_ITEMS; \
        } \
        if (hugeAnimStruct.lineupLoadStep == LINEUP_STEP_HAND_ITEMS) { \
            if (!stepHandItemLoads()) { \
                return FALSE; \
            } \
            return TRUE; \
        } \
    } while (0)

BOOL loadLineupCharacters(int team) {
    s32 i;
    int k;

    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_PENDING) {
        return FALSE;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_READY) {
        hugeAnimStruct.objectPtrs[hugeAnimStruct.lineupLoadStep] = &hugeAnimStruct.poolObjects[hugeAnimStruct.currentSlot];
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        hugeAnimStruct.lineupLoadStep++;
    }

    if (hugeAnimStruct.lineupLoadStep == LINEUP_STEP_FIELDERS_LOADED) {
        hugeAnimStruct.bankLoopStep = 0;
        hugeAnimStruct.lineupLoadStep = LINEUP_STEP_BANKS;
    }

    if (hugeAnimStruct.endOfGameLineup == 0) {
        if (hugeAnimStruct.lineupLoadStep == LINEUP_STEP_BANKS) {
            if (!loadLineupFieldingBanks(team)) {
                return FALSE;
            }
            hugeAnimStruct.lineupLoadStep = LINEUP_STEP_HAND_POSES;
        }
        LOAD_HAND_STEPS();
    } else {
        if (hugeAnimStruct.lineupLoadStep == LINEUP_STEP_BANKS) {
            if (!loadLineupEndOfGameBanks(team)) {
                return FALSE;
            }
            hugeAnimStruct.lineupLoadStep = LINEUP_STEP_HAND_POSES;
        }
        LOAD_HAND_STEPS();
    }

    for (i = 0; i < HUGE_ANIM_FIELDER_COUNT; i++) {
        if (hugeAnimStruct.objectPtrs[i] == NULL) {
            continue;
        }

        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            if (inMemRoster[team][lineUpInfoStruct[team][k].rosterSlot].stats.CharID == hugeAnimStruct.objectPtrs[i]->charId) {
                break;
            }
        }
        if (k < PLAYERS_PER_TEAM) {
            continue;
        }

        if (hugeAnimStruct.objectPtrs[i] != NULL) {
            HandPart* entry = hugeAnimStruct.objectPtrs[i]->handPose;
            HandItemSet* owner;

            if (entry != NULL) {
                entry->objIndex = -1;
                entry->effect.cur = -2;
                hugeAnimStruct.objectPtrs[i]->handPose = NULL;
            }
            owner = hugeAnimStruct.objectPtrs[i]->handItems;
            if (owner != NULL) {
                owner->lastObjIndex = owner->objIndex;
                owner->objIndex = -1;
                owner->blocks[0].effect.cur = -2;
                owner->blocks[1].effect.cur = -2;
                hugeAnimStruct.objectPtrs[i]->handItems = NULL;
            }
            hugeAnimStruct.objectPtrs[i]->active = 0;
        }
        hugeAnimStruct.objectPtrs[i] = NULL;
        {
            s32 j;

            for (j = 0; j < HUGE_ANIM_OBJECT_COUNT; j++) {
                if (hugeAnimStruct.slotOwner[j] == i) {
                    hugeAnimStruct.slotOwner[j] = -1;
                }
            }
        }
    }

    {
        u8 state = hugeAnimStruct.lineupLoadStep;
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            if ((s8)state == lineUpInfoStruct[team][k].fieldingPosition) {
                break;
            }
        }
        if (requestCharacterModel(team, k, 0, state, 0, CHAR_ID_NONE)) {
            hugeAnimStruct.loadState = CHAR_LOAD_MODEL_READY;
        }
    }

    return FALSE;
}

static inline u8 loadSlotEffect(s16 charId, int slot, int index) {
    s32 fileIndex = handPoseFileByCharacter[(u8)charId];

    if (fileIndex == -1 || ((void**)hugeAnimStruct.poolObjects[slot].modelData)[4] == NULL) {
        hugeAnimStruct.poolObjects[slot].handPose = NULL;
        return TRUE;
    }

    if (handPoseReadStarted == 0) {
        loadHandPoseEventSetFile(fileIndex, handPoses[index].loaded);
        handPoseReadStarted = 1;
    }
    if (MODEL_ANIM_READY) {
        HandPart* effect = &handPoses[index];

        effect->slot = charId;
        effect->objIndex = slot;
        effect->effect.header = (MorphFileHeader*)effect->loaded;
        bindMorphFile(((void**)hugeAnimStruct.poolObjects[slot].modelData)[4], &effect->effect);
        hugeAnimStruct.poolObjects[slot].handPose = &handPoses[index];
        handPoseReadStarted = 0;
        return TRUE;
    }
    return FALSE;
}

#if VERSION >= VERSION_JP
int loadSingleCharacter(int charId, int slot, int handedness, int lineupIndex) {
#else // the demos always use the lineup's first entry
int loadSingleCharacter(int charId, int slot, int handedness) {
    s32 objIndex;

#endif
    if (hugeAnimStruct.loadState == CHAR_LOAD_DONE) {
        return TRUE;
    }
    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_PENDING) {
        return FALSE;
    }
#if VERSION < VERSION_JP // the demos keep a copy of the slot, as loadPoolCharacter does
    objIndex = slot;
#endif
    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_READY) {
        hugeAnimStruct.objectPtrs[slot] = &hugeAnimStruct.poolObjects[slot];
        hugeAnimStruct.objectPtrs[slot]->fieldingArm = handedness;
        hugeAnimStruct.objectPtrs[slot]->battingStance = handedness;
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_START;
        hugeAnimStruct.loadState = CHAR_LOAD_ANIM_BANK;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_ANIM_BANK) {
#if VERSION >= VERSION_JP // in the demos the last object has the same bank as the others
        /* Slot 12 is the last object. It loads only its end-of-game bank (loadExtraSlotAnimBank). */
        if (slot == 12) {
            if (!loadExtraSlotAnimBank(slot)) {
                return FALSE;
            }
        } else {
            if (!loadSlotAnimBank(slot)) {
                return FALSE;
            }
        }
#else
        if (!loadSlotAnimBank(slot)) {
            return FALSE;
        }
#endif
        hugeAnimStruct.loadState = CHAR_LOAD_HAND_POSE;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_HAND_POSE) {
        if (!loadSlotEffect(charId, slot, 0)) {
            return FALSE;
        }
        hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_HAND_ITEMS) {
        if (!(u8)loadHandItems(hugeAnimStruct.pool[slot])) {
            return FALSE;
        }
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        return TRUE;
    }
#if VERSION >= VERSION_JP // the demos always use the lineup's first entry
    requestCharacterModel(0, lineupIndex, 1, slot, 1, charId);
#else
    requestCharacterModel(0, 0, 1, objIndex, 1, charId);
#endif
    return FALSE;
}

int loadPoolCharacter(int charId, int slot) {
    s32 objIndex;

    if (hugeAnimStruct.loadState == CHAR_LOAD_DONE) {
        return TRUE;
    }
    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_PENDING) {
        return FALSE;
    }
    objIndex = slot;
    if (hugeAnimStruct.loadState == CHAR_LOAD_MODEL_READY) {
        hugeAnimStruct.objectPtrs[slot] = &hugeAnimStruct.poolObjects[slot];
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_START;
        hugeAnimStruct.loadState = CHAR_LOAD_ANIM_BANK;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_ANIM_BANK) {
        if (!loadSlotAnimBank(slot)) {
            return FALSE;
        }
        hugeAnimStruct.loadState = CHAR_LOAD_HAND_POSE;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_HAND_POSE) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (!loadSlotEffect(charId, slot, 0)) {
                return FALSE;
            }
        } else {
            if (!loadSlotEffect(charId, slot, slot)) {
                return FALSE;
            }
        }
        hugeAnimStruct.loadState = CHAR_LOAD_HAND_ITEMS;
    }

    if (hugeAnimStruct.loadState == CHAR_LOAD_HAND_ITEMS) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (!(u8)loadHandItems(hugeAnimStruct.pool[slot])) {
                return FALSE;
            }
        } else {
            if (!(u8)loadCharacterHandItemSets(hugeAnimStruct.pool[slot])) {
                return FALSE;
            }
        }
        return TRUE;
    }
    requestCharacterModel(0, 0, 0, objIndex, 1, charId);
    return FALSE;
}

BOOL loadMinigameAnimBanks(void* record) {
    CharacterModel* rec = record;
    s32 fileIndex;

    if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_START) {
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_FIELDER_LOAD;
    }
    if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_FIELDER_LOAD) {
        rec->fielderBank = (ANIMBank*)SLOT_ANIM_BANK(rec->actorSlot, SLOT_BANK_FIELDING);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_MINIGAME_FIELDING;
        } else {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_FIELDING;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[fileIndex], (s32)rec->fielderBank, 0, 0);
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_FIELDER_WAIT;
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_FIELDER_WAIT) {
        if (MODEL_ANIM_READY) {
            ANIMGet(rec->fielderBank);
            hugeAnimStruct.bankLoadStep = MINIGAME_BANK_RUNNER_LOAD;
        }
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_RUNNER_LOAD) {
        rec->runnerBank = (ANIMBank*)SLOT_ANIM_BANK(rec->actorSlot, SLOT_BANK_RUNNING);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_PRACTICE_RUNNING;
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_TOY_FIELD_RUNNING;
        } else {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_MINIGAME_RUNNING;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[fileIndex], (s32)rec->runnerBank, 0, 0);
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_RUNNER_WAIT;
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_RUNNER_WAIT) {
        if (MODEL_ANIM_READY) {
            ANIMGet(rec->runnerBank);
            hugeAnimStruct.bankLoadStep = MINIGAME_BANK_PITCHING_LOAD;
        }
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_PITCHING_LOAD) {
        rec->pitchingBank = (ANIMBank*)SLOT_ANIM_BANK(rec->actorSlot, SLOT_BANK_PITCHING);
        if (g_d_GameSettings.minigamesEnabled != 0 || g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_MINIGAME_PITCHING;
        } else {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_PITCHING;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[fileIndex], (s32)rec->pitchingBank, 0, 0);
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_PITCHING_WAIT;
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_PITCHING_WAIT) {
        if (MODEL_ANIM_READY) {
            ANIMGet(rec->pitchingBank);
            rec->battingBank = (ANIMBank*)SLOT_ANIM_BANK(0, SLOT_BANK_BATTING);
            hugeAnimStruct.bankLoadStep = MINIGAME_BANK_EVENT_LOAD;
        }
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_BATTING_LOAD) {
        rec->battingBank = (ANIMBank*)SLOT_ANIM_BANK(rec->actorSlot, SLOT_BANK_BATTING);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_MINIGAME_BATTING;
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_PRACTICE_BATTING;
        } else {
            fileIndex = rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_BATTING;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[fileIndex], (s32)rec->battingBank, 0, 0);
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_BATTING_WAIT;
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_BATTING_WAIT) {
        if (MODEL_ANIM_READY) {
            ANIMGet(rec->battingBank);
            hugeAnimStruct.bankLoadStep = MINIGAME_BANK_EVENT_LOAD;
        }
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_EVENT_LOAD) {
        rec->eventBank = (ANIMBank*)SLOT_ANIM_BANK(rec->actorSlot, SLOT_BANK_EVENT);
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[rec->charId * CHARACTER_FILE_COUNT + CHAR_FILE_EVENT], (s32)rec->eventBank, 0, 0);
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_EVENT_WAIT;
    } else if (hugeAnimStruct.bankLoadStep == MINIGAME_BANK_EVENT_WAIT) {
        if (MODEL_ANIM_READY) {
            ANIMGet(rec->eventBank);
            hugeAnimStruct.bankLoadStep = MINIGAME_BANK_START;
            return TRUE;
        }
    }
    return FALSE;
}

BOOL loadAllMinigameAnimBanks(void) {
    if (hugeAnimStruct.bankLoopStep == 0) {
        hugeAnimStruct.bankLoopStep = 1;
        hugeAnimStruct.bankLoadStep = MINIGAME_BANK_START;
        hugeAnimStruct.bankObject = 0;
    }
    for (;;) {
        s8 cur = hugeAnimStruct.bankObject;

        if (!loadMinigameAnimBanks(&hugeAnimStruct.poolObjects[cur])) {
            break;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            CharacterModel* src = &hugeAnimStruct.poolObjects[(s8)hugeAnimStruct.bankObject];
            CharacterModel* dst = &hugeAnimStruct.poolObjects[(s8)hugeAnimStruct.bankObject + TOY_FIELD_PLAYER_COUNT];

            dst->battingBank = src->battingBank;
            dst->runnerBank = src->runnerBank;
            dst->fielderBank = src->fielderBank;
            dst->pitchingBank = src->pitchingBank;
            dst->catcherBank = src->catcherBank;
            dst->eventBank = src->eventBank;
            *(u32*)dst->_028 = *(u32*)src->_028;
        }
        hugeAnimStruct.bankObject++;
        if ((s8)hugeAnimStruct.bankObject >= MINIGAME_PLAYER_COUNT) {
            return TRUE;
        }
    }
    return FALSE;
}

BOOL requestCharacterModel(int team, int player, int mode, int objIndex, int variant, CHAR_ID charId) {
    ModelLoadTask* task;
    CharacterModel* obj;
    BOOL same;
    s32 slot;
    s32 j;

    if (charId >= 0) {
        task = (ModelLoadTask*)insertSceneTask(characterModelLoadTask, 0);
        slot = objIndex;
    } else {
        for (slot = 0; slot < HUGE_ANIM_OBJECT_COUNT; slot++) {
            same = FALSE;
            if (hugeAnimStruct.poolObjects[slot].charId == inMemRoster[team][player].stats.CharID &&
                hugeAnimStruct.poolObjects[slot].fieldingArm == inMemRoster[team][player].stats.FieldingArm &&
                hugeAnimStruct.poolObjects[slot].battingStance == inMemRoster[team][player].stats.BattingStance &&
                hugeAnimStruct.poolObjects[slot].player == (s8)player) {
                same = TRUE;
            }
            if (hugeAnimStruct.poolObjects[slot].team == team && same &&
                hugeAnimStruct.poolObjects[slot].mode == mode && hugeAnimStruct.poolObjects[slot].variant == variant) {
                hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
                hugeAnimStruct.slotOwner[slot] = objIndex;
                hugeAnimStruct.currentSlot = slot;
                obj = &hugeAnimStruct.poolObjects[slot];
                hugeAnimStruct.poolObjects[slot].objIndex = objIndex;
                for (j = 0; j < HUGE_ANIM_OBJECT_COUNT; j++) {
                    if (hugeAnimStruct.objects[j] == obj) {
                        hugeAnimStruct.objects[j] = NULL;
                        break;
                    }
                }
                hugeAnimStruct.objects[objIndex] = obj;
                return TRUE;
            }
        }
        task = (ModelLoadTask*)insertSceneTask(characterModelLoadTask, 0);
        if (objIndex >= ACTOR_SLOT_OFFENCE_FIRST) {
            for (slot = ACTOR_SLOT_OFFENCE_FIRST; slot < HUGE_ANIM_OBJECT_COUNT; slot++) {
                if (hugeAnimStruct.slotOwner[slot] < 0) {
                    break;
                }
            }
        } else {
            for (slot = 0; slot < HUGE_ANIM_OBJECT_COUNT; slot++) {
                if (hugeAnimStruct.slotOwner[slot] < 0) {
                    break;
                }
            }
        }
    }
    task->state = 0;
    task->slot = slot;
    task->team = team;
    task->player = player;
    task->mode = mode;
    task->objIndex = objIndex;
    task->variant = variant;
    if (charId < 0) {
        task->charId = inMemRoster[team][player].stats.CharID;
    } else {
        task->charId = charId;
    }
    hugeAnimStruct.slotOwner[slot] = objIndex;
    hugeAnimStruct.loadState = CHAR_LOAD_MODEL_PENDING;
    hugeAnimStruct.currentSlot = slot;
    return FALSE;
}

BOOL loadRunnerAnimBank(int slot) {
    CharacterModel* obj = &hugeAnimStruct.poolObjects[slot];
    BOOL used[HUGE_ANIM_RUNNER_COUNT];
    s32 fileIndex;
    CharacterModel* other;
    s32 j;
    s32 i;

    if (hugeAnimStruct.bankLoadStep == SINGLE_BANK_START) {
        for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
            used[i] = FALSE;
        }
        for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
            s32 index = i + ACTOR_SLOT_OFFENCE_FIRST;

            for (j = 0; j < HUGE_ANIM_RUNNER_COUNT; j++) {
                other = hugeAnimStruct.objectPtrs[index];
                if (other != NULL) {
                    if (obj->charId == hugeAnimStruct.runnerCharId[j]) {
                        obj->runnerBank = hugeAnimStruct.runnerBanks[j];
                        return TRUE;
                    }
                    if (other->charId == hugeAnimStruct.runnerCharId[j]) {
                        used[j] = TRUE;
                        break;
                    }
                }
            }
        }
        for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
            if (!used[i]) {
                hugeAnimStruct.runnerCharId[i] = CHAR_ID_NONE;
            }
        }
        for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
            if (hugeAnimStruct.runnerCharId[i] < 0) {
                break;
            }
        }
        hugeAnimStruct.runnerCharId[i] = obj->charId;
        obj->runnerBank = hugeAnimStruct.runnerBanks[i];
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            fileIndex = obj->charId * CHARACTER_FILE_COUNT + CHAR_FILE_PRACTICE_RUNNING;
        } else {
            fileIndex = obj->charId * CHARACTER_FILE_COUNT + CHAR_FILE_RUNNING;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[fileIndex], (s32)obj->runnerBank, 0, 0);
        hugeAnimStruct.bankLoadStep = SINGLE_BANK_WAIT;
    } else if (MODEL_ANIM_READY) {
        ANIMGet(obj->runnerBank);
        return TRUE;
    }
    return FALSE;
}

BOOL stepCharacterModelLoad(u8* state, s32 slot, E(u8, CHAR_ID) charId, u8 team, u8 player, u8 mode, u8 objIndex, u8 variant) {
    CharacterModel* obj = &hugeAnimStruct.poolObjects[slot];
    s32 fileIndex;
    CharacterStats* roster;

    switch (*state) {
    case MODEL_LOAD_START:
        if (MODEL_ANIM_READY) {
            obj->active = 1;
            obj->team = team;
            obj->player = player;
            obj->objIndex = objIndex;
            obj->charId = charId;
            obj->mode = mode;
            obj->variant = variant;
            fileIndex = obj->charId * CHARACTER_FILE_COUNT;
            roster = &inMemRoster[team][player];
            obj->fieldingArm = roster->stats.FieldingArm;
            obj->battingStance = roster->stats.BattingStance;
            obj->isBatter = (objIndex == ACTOR_SLOT_BATTER);
            if (variant == 0) {
                fileIndex++;
            }
            if (obj->isBatter && variant == 1 && hugeAnimStruct.loadSlots[2].index == charId) {
                memcpy(obj->modelData, hugeAnimStruct.loadSlots[2].dest, hugeAnimStruct.loadSlots[2].size);
#if VERSION >= VERSION_EU
                DCStoreRange(obj->modelData, hugeAnimStruct.loadSlots[2].size);
#endif
                goto finish;
            }
            if (objIndex >= ACTOR_SLOT_FIRST_RUNNER && objIndex <= ACTOR_SLOT_FIRST_RUNNER + 2 && variant == 0 && hugeAnimStruct.loadSlots[0].index == charId) {
                memcpy(obj->modelData, hugeAnimStruct.loadSlots[0].dest, hugeAnimStruct.loadSlots[0].size);
#if VERSION >= VERSION_EU
                DCStoreRange(obj->modelData, hugeAnimStruct.loadSlots[0].size);
#endif
                goto finish;
            }
            if (variant == 0 || loadCharacterModelFile(obj->charId, obj->modelData) == NULL) {
                ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[fileIndex], (s32)obj->modelData, 0, 0);
            }
            *state = MODEL_LOAD_WAIT_FOR_FILE;
        }
        break;
    case MODEL_LOAD_WAIT_FOR_FILE:
        if (g_FileLoader.loadPending == 0 && MODEL_ANIM_READY) {
        finish: // a second copy of the call, a break or a helper does not match
            setupCharacterModel(obj, obj->actorSlot, objIndex, setCharacterLight);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void characterModelLoadTask(void) {
    ModelLoadTask* task = (ModelLoadTask*)currentDrawingItem;

    if (stepCharacterModelLoad(&task->state, task->slot, task->charId, task->team, task->player,
                    task->mode, task->objIndex, task->variant)) {
        hugeAnimStruct.loadState = CHAR_LOAD_MODEL_READY;
        removeCurrentDrawingItem();
    }
}

void setupCharacterModel(CharacterModel* obj, s32 slot, s32 objIndex, void (*callback)(ActorObjectEntry*)) {
    ActorObjectEntry* entry = &hugeAnimStruct.actorTables[0]->entries[slot];
    u32* header = obj->modelData;
    ActorLayout* layout;
    u32 geo;
    u32 skn;
    u32 tex;
    void* anim;
    s8 actorSlot;
    u16 boneCount;
    s32 bone;
    u16 boneId;
    s32 i;

    for (i = 0; i < 5; i++) {
        if (((u32*)obj->modelData)[i] == 0) {
            break;
        }
        ((u32*)obj->modelData)[i] = (u32)header + header[i];
    }
    tex = ((u32*)obj->modelData)[0];
    convertTextureHeader((void*)tex);
    if (((u32*)obj->modelData)[1] != 0) {
        layout = (ActorLayout*)((u32*)obj->modelData)[1];
        geo = ((u32*)obj->modelData)[2];
        skn = ((u32*)obj->modelData)[3];
        LoadActorLayout(layout);
        convertGeometryAndSknHeader((void*)geo, (void*)skn);
        haveActLayoutPointToGeoHeader(layout, (void*)geo);
        UpdateTexturePalettePointers((void*)geo, (void*)tex);
    } else {
        return;
    }

    if (objIndex < HUGE_ANIM_FIELDER_COUNT) {
        anim = obj->fielderBank;
    } else {
        anim = obj->runnerBank;
    }
    actorSlot = obj->actorSlot;
    initCharacterActorEntry(entry, actorSlot, (u16)slot, layout, anim, skn);
    if (((u32*)obj->modelData)[4] != 0) {
        relocateMorphFile((void*)((u32*)obj->modelData)[4]);
        bindMorphTracksToActor((void*)((u32*)obj->modelData)[4], entry);
    }

    boneCount = entry->actor->totalBones;
    memset(obj->partBones, 0xFF, sizeof(obj->partBones));
    for (i = 0; i < boneCount; i++) {
        boneId = entry->actor->boneArray[i]->boneID;
        if (boneId != NO_BONE) {
            obj->partBones[boneId] = i;
        }
    }
    bone = obj->partBones[19];
    ACTAppendToDrawList(entry->actor, bone);
    bone = obj->partBones[25];
    ACTAppendToDrawList(entry->actor, bone);
    bone = obj->partBones[36];
    ACTAppendToDrawList(entry->actor, bone);
    obj->actor = entry->actor;
    bone = obj->partBones[3];
    if (bone != NO_BONE) {
        ACTSetBoneBlendFlags(obj->actor, bone, BONE_BLEND_LINEAR | BONE_BLEND_SNAP_X | BONE_BLEND_SNAP_Y);
    }
    storeActorDrawArgs(entry, 4, (u32)hugeAnimStruct.lights[0], (u32)hugeAnimStruct.lights[1], (u32)hugeAnimStruct.lights[2], (u32)hugeAnimStruct.lights[3]);
    CTRLSetTranslation(&entry->control, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation(&entry->control, 0.0f, 0.0f, 0.0f);
    entry->speed = ANIMATION_STEP;
    entry->speedPending = 1;
    bone = obj->partBones[3];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    bone = obj->partBones[2];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    bone = obj->partBones[1];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    bone = obj->partBones[36];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
    }
    bone = obj->partBones[46];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    ACTSetBoundsBone(entry->actor, obj->partBones[4]);
    initMirrorBoneMap((MirrorBoneOwner*)obj);
    entry->callback = callback;

    for (i = 0; i < 8; i++) {
        (&obj->prevAnimId)[i] = -1;
    }
    obj->drawMode = DRAW_MODE_HIDDEN;
    obj->nextStart = 0;
    obj->loop = 0;
    obj->nextLoop = 0;
    obj->queuedLoop = 0;
    obj->keepRootMotion = 0;
    obj->nextKeepRootMotion = 0;
    obj->queuedKeepRootMotion = 0;
    obj->mirrored = 0;
    obj->nextMirrored = 0;
    obj->queuedMirrored = 0;
    obj->rootMotionKept = 0;
    obj->blendFrames = 0;
    obj->nextBlendFrames = 0;
    obj->queuedBlendFrames = 0;
    obj->isBatOrPitch = 0;
    obj->nextIsBatOrPitch = 0;
    obj->queuedIsBatOrPitch = 0;
    obj->_270[0] = 0;
    obj->_270[1] = 0;
    obj->_270[2] = 0;
    obj->_273 = 0;
    obj->alpha = 0xFF;

    switch (obj->charId) {
    case CHAR_ID_DK:
        setDonkeyKongMirrorCallback(obj, (Actor**)entry);
        break;
    case CHAR_ID_MAGIKOOPA_BLUE:
    case CHAR_ID_MAGIKOOPA_RED:
    case CHAR_ID_MAGIKOOPA_GREEN:
    case CHAR_ID_MAGIKOOPA_YELLOW:
        setMagikoopaMirrorCallback(obj, (Actor**)entry);
        break;
    case CHAR_ID_BOWSERJR:
        hideBowserJrSpareHandPart(obj, entry);
        break;
    case CHAR_ID_KOOPA_GREEN:
    case CHAR_ID_PIANTA_BLUE:
    case CHAR_ID_PIANTA_RED:
    case CHAR_ID_PIANTA_YELLOW:
    case CHAR_ID_KOOPA_RED:
        entry->actor->blendScale = 1;
        break;
    case CHAR_ID_NOKI_BLUE:
    case CHAR_ID_NOKI_RED:
    case CHAR_ID_NOKI_GREEN:
        entry->actor->blendScale = 1;
        break;
    case CHAR_ID_PARATROOPA_RED:
    case CHAR_ID_PARATROOPA_GREEN:
        setParatroopaMirrorCallback(obj, (Actor**)entry);
        break;
    case CHAR_ID_PETEY:
        entry->actor->blendScale = 1;
        initSpecialHandBones(obj, entry);
        break;
    case CHAR_ID_PARAGOOMBA:
        setParagoombaMirrorCallback(obj, (Actor**)entry);
        /* fallthrough */
    case CHAR_ID_MONTY:
    case CHAR_ID_GOOMBA:
        initSpecialHandBones(obj, entry);
        break;
    case CHAR_ID_BOO:
    case CHAR_ID_KINGBOO:
        startActorFadeTask(obj, entry);
        break;
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_SHYGUY_BLACK:
        setShyGuyMirrorBones(obj, (Actor**)entry);
        break;
    }
}

void setupToyFieldSecondaryModel(CharacterModel* obj) {
    s32 slot = obj->actorSlot + 4;
    CharacterModel* p = &hugeAnimStruct.poolObjects[slot];

    p->charId = obj->charId;
    p->objIndex = obj->objIndex;
    p->actorSlot = slot;
    p->active = 1;
    p->drawMode = DRAW_MODE_HIDDEN;
    p->handItems = obj->handItems;
    p->fieldingArm = obj->fieldingArm;
    p->battingStance = obj->battingStance;
    p->modelData = obj->secondaryModelData;
    setupCharacterModel(p, slot, 0, setCharacterLight);
}

void fn_80017DBC(CharacterModel* obj, int slot) {
    ActorObjectEntry* entry = &hugeAnimStruct.actorTables[0]->entries[slot];
    s32 bone;

    bone = obj->partBones[19];
    ACTAppendToDrawList(entry->actor, bone);
    bone = obj->partBones[25];
    ACTAppendToDrawList(entry->actor, bone);
    bone = obj->partBones[36];
    ACTAppendToDrawList(entry->actor, bone);
    bone = obj->partBones[3];
    if (bone != NO_BONE) {
        ACTSetBoneBlendFlags(obj->actor, bone, BONE_BLEND_LINEAR | BONE_BLEND_SNAP_X | BONE_BLEND_SNAP_Y);
    }
    bone = obj->partBones[3];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    bone = obj->partBones[2];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    bone = obj->partBones[1];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    bone = obj->partBones[36];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
    }
    bone = obj->partBones[46];
    if (bone != NO_BONE) {
        ACTShareBoneDisplayObject(entry->actor, bone, NULL, 0);
        entry->actor->boneArray[(u16)bone]->holdTranslation = 1;
    }
    ACTSetBoundsBone(entry->actor, obj->partBones[4]);

    switch (obj->charId) {
    case CHAR_ID_DK:
        setDonkeyKongMirrorCallback(obj, (Actor**)entry);
        break;
    case CHAR_ID_MAGIKOOPA_BLUE:
    case CHAR_ID_MAGIKOOPA_RED:
    case CHAR_ID_MAGIKOOPA_GREEN:
    case CHAR_ID_MAGIKOOPA_YELLOW:
        setMagikoopaMirrorCallback(obj, (Actor**)entry);
        break;
    case CHAR_ID_BOWSERJR:
        hideBowserJrSpareHandPart(obj, entry);
        break;
#if VERSION < VERSION_JP // the release sets this every frame, in updateSpecialCharacterParts
    case CHAR_ID_KOOPA_GREEN:
    case CHAR_ID_KOOPA_RED:
    case CHAR_ID_PIANTA_BLUE:
    case CHAR_ID_PIANTA_RED:
    case CHAR_ID_PIANTA_YELLOW:
        entry->actor->blendScale = 1;
        break;
    case CHAR_ID_NOKI_BLUE:
    case CHAR_ID_NOKI_RED:
    case CHAR_ID_NOKI_GREEN:
        entry->actor->blendScale = 1;
        break;
#endif
    case CHAR_ID_PARATROOPA_RED:
    case CHAR_ID_PARATROOPA_GREEN:
        setParatroopaMirrorCallback(obj, (Actor**)entry);
        break;
    case CHAR_ID_PETEY:
        entry->actor->blendScale = 1;
        initSpecialHandBones(obj, entry);
        break;
    case CHAR_ID_PARAGOOMBA:
        setParagoombaMirrorCallback(obj, (Actor**)entry);
    case CHAR_ID_MONTY:
    case CHAR_ID_GOOMBA:
        initSpecialHandBones(obj, entry);
        break;
    case CHAR_ID_BOO:
    case CHAR_ID_KINGBOO:
        startActorFadeTask(obj, entry);
        break;
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_SHYGUY_BLACK:
        setShyGuyMirrorBones(obj, (Actor**)entry);
        break;
    }
}

void setupAnimationModelMemory(void) {
    u32 modelSize;
    u32 i;
    u32 j;
    u32 size;
    u32 secondarySize;
    u8* cursor;
    u32 entry;

    modelSize = 0;
    secondarySize = 0;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        entry = i * CHARACTER_FILE_COUNT;
        size = FILE_ENTRY_SIZE(characterFiles, entry);
        if (modelSize < size) {
            modelSize = size;
        }
        size = FILE_ENTRY_SIZE(characterFiles, entry + 1);
        if (secondarySize < size) {
            secondarySize = size;
        }
    }

    hugeAnimStruct._2D64 = modelSize = ROUND_UP_32(modelSize);
    secondarySize = ROUND_UP_32(secondarySize);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        hugeAnimStruct.modelData = _OSAllocFromHeap(0x20, (modelSize + secondarySize) * TOY_FIELD_PLAYER_COUNT);
    } else {
        hugeAnimStruct.modelData = _OSAllocFromHeap(0x20, modelSize * TOY_FIELD_PLAYER_COUNT);
    }

    cursor = hugeAnimStruct.modelData;
    for (j = 0; j < TOY_FIELD_PLAYER_COUNT; j++) {
        hugeAnimStruct.poolObjects[j].modelData = cursor;
        cursor += modelSize;
        hugeAnimStruct.poolObjects[j].handPose = NULL;
        hugeAnimStruct.poolObjects[j].handItems = NULL;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            hugeAnimStruct.poolObjects[j].secondaryModelData = cursor;
            cursor += secondarySize;
            hugeAnimStruct.poolObjects[j + TOY_FIELD_PLAYER_COUNT].handPose = NULL;
            hugeAnimStruct.poolObjects[j + TOY_FIELD_PLAYER_COUNT].handItems = NULL;
        }
    }
}

void allocMatchModelMemory(int mode) {
    u32 fixedBlockSize;
    u32 secondarySize;
    u32 size;
    u32 entry;
    u32 modelSize;
    s32 i;
    u8* cursor;
    int k;
    u32 blockSize;

    secondarySize = modelSize = 0;

    if (mode == MODEL_MEMORY_PRACTICE) {
        cursor = _OSAllocFromHeap(32, 0x13E80);
        hugeAnimStruct.modelData = cursor;
        hugeAnimStruct.poolObjects[0].modelData = cursor;
        for (i = 1; i < PLAYERS_PER_TEAM; i++) {
            hugeAnimStruct.poolObjects[i].modelData = _OSAllocFromHeap(32, 0x12C40);
        }

        for (k = 0; k < NUM_CHOOSABLE_CHARACTERS; k++) {
            size = FILE_ENTRY_SIZE(characterFiles, k * CHARACTER_FILE_COUNT);
            if (modelSize < size) {
                modelSize = size;
            }
        }
        modelSize = ROUND_UP_32(modelSize);
        fixedBlockSize = modelSize * HUGE_ANIM_RUNNER_COUNT + 0x13E80;
        cursor = _OSAllocFromHeap(32, fixedBlockSize);
        hugeAnimStruct._2D64 = fixedBlockSize;
        hugeAnimStruct.poolObjects[ACTOR_SLOT_BATTER].modelData = cursor;
        for (k = ACTOR_SLOT_FIRST_RUNNER; k < HUGE_ANIM_OBJECT_COUNT; k++) {
            cursor += modelSize;
            hugeAnimStruct.poolObjects[k].modelData = cursor;
        }
        cursor += modelSize;
        hugeAnimStruct.loadSlots[0].dest = cursor;
        hugeAnimStruct.loadSlots[0].size = 0x13E80;
        hugeAnimStruct.loadSlots[0].index = -1;
        hugeAnimStruct.loadSlots[0].state = LOAD_SLOT_IDLE;
    } else {
        if (mode == 0) {
            for (i = 0; i < TEAMS_PER_GAME; i++) {
                for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                    size = FILE_ENTRY_SIZE(characterFiles, inMemRoster[i][k].stats.CharID * CHARACTER_FILE_COUNT);
                    if (modelSize < size) {
                        modelSize = size;
                    }
                }
            }
            for (i = 0; i < TEAMS_PER_GAME; i++) {
                for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                    entry = inMemRoster[i][k].stats.CharID * CHARACTER_FILE_COUNT + CHAR_FILE_SECONDARY_MODEL;
                    size = FILE_ENTRY_SIZE(characterFiles, entry);
                    if (secondarySize < size) {
                        secondarySize = size;
                    }
                }
            }
        } else {
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                size = FILE_ENTRY_SIZE(characterFiles, i * CHARACTER_FILE_COUNT);
                if (modelSize < size) {
                    modelSize = size;
                }
            }
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                entry = i * CHARACTER_FILE_COUNT + CHAR_FILE_SECONDARY_MODEL;
                size = FILE_ENTRY_SIZE(characterFiles, entry);
                if (secondarySize < size) {
                    secondarySize = size;
                }
            }
        }
        modelSize = ROUND_UP_32(modelSize);
        secondarySize = ROUND_UP_32(secondarySize);
        blockSize = PLAYERS_PER_TEAM * secondarySize;
        blockSize += HUGE_ANIM_RUNNER_COUNT * modelSize;
        blockSize += modelSize;
        blockSize += secondarySize;
        cursor = _OSAllocFromHeap(32, blockSize);
        hugeAnimStruct.modelData = cursor;
        hugeAnimStruct._2D64 = blockSize;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            hugeAnimStruct.poolObjects[i].modelData = cursor;
            cursor += secondarySize;
        }
        for (k = PLAYERS_PER_TEAM; k < HUGE_ANIM_OBJECT_COUNT; k++) {
            hugeAnimStruct.poolObjects[k].modelData = cursor;
            cursor += modelSize;
        }
        hugeAnimStruct.loadSlots[2].dest = cursor;
        cursor += modelSize;
        hugeAnimStruct.loadSlots[2].size = modelSize;
        hugeAnimStruct.loadSlots[2].index = -1;
        hugeAnimStruct.loadSlots[2].state = LOAD_SLOT_IDLE;
        hugeAnimStruct.loadSlots[0].dest = cursor;
        hugeAnimStruct.loadSlots[0].size = secondarySize;
        hugeAnimStruct.loadSlots[0].index = -1;
        hugeAnimStruct.loadSlots[0].state = LOAD_SLOT_IDLE;
    }
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        hugeAnimStruct.poolObjects[i].handPose = NULL;
        hugeAnimStruct.poolObjects[i].handItems = NULL;
    }
}

/* ModelInitTask.step in loadBallModelsTask. */
enum BALL_MODEL_LOAD_STEP {
    BALL_MODEL_LOAD_START,  // starts the ARAM transfer of the ball model file
    BALL_MODEL_LOAD_WAIT,   // waits for the disk
    BALL_MODEL_LOAD_FINISH, // clears ballModelsLoading and removes the task
};

void loadBallModelsTask(void) {
    ModelInitTask* task = (ModelInitTask*)currentDrawingItem;

    switch (task->step) {
    case BALL_MODEL_LOAD_START:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            hugeAnimStruct.actLayout = ARAMTransfer(&BallModelFiles[1], 0, 0, 0);
        } else {
            hugeAnimStruct.actLayout = ARAMTransfer(BallModelFiles, 0, 0, 0);
        }
        task->step++;
        break;
    case BALL_MODEL_LOAD_WAIT:
        if (MODEL_ANIM_READY) {
            task->step++;
        }
        break;
    case BALL_MODEL_LOAD_FINISH:
        hugeAnimStruct.ballModelsLoading = 0;
        removeCurrentDrawingItem();
        break;
    }
}

#ifndef __MWERKS__
// BUG: when a minigame starts, the actors still play animations whose memory has been freed, and their length is read once more.
// The console finds the bytes of whatever file is there now. These find the same number in a little-endian build.
typedef struct ReplacedAnim {
    struct ANIMAnimTrack* track;
    f32 length; // before the memory was freed
    u32 bits;   // what was there when the minigame's animation banks were allocated, not swapped if it is another file's
    u8 replaced;
} ReplacedAnim;

static ReplacedAnim replacedAnims[HUGE_ANIM_OBJECT_COUNT]; // by actor slot

static void eachReplacedAnim(BOOL allocated) {
    s32 i;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        CharacterModel* obj = hugeAnimStruct.objects[i];
        u16 bone = obj != NULL ? hugeAnimStruct.objectPtrs[i]->partBones[4] : NO_BONE;
        Actor* actor = bone != NO_BONE ? hugeAnimStruct.actorTables[0]->entries[obj->actorSlot].actor : NULL;
        struct ANIMPipe* pipe = actor != NULL ? actor->boneArray[bone]->animPipe : NULL;

        if (pipe != NULL && pipe->currentTrack != NULL) {
            ReplacedAnim* anim = &replacedAnims[obj->actorSlot];

            if (allocated) {
                anim->bits = *(u32*)&pipe->currentTrack->animTime;
                anim->replaced = anim->track == pipe->currentTrack;
            } else {
                anim->track = pipe->currentTrack;
                anim->length = pipe->currentTrack->animTime;
                anim->replaced = FALSE;
            }
        }
    }
}

static f32 replacedAnimTimeLeft(ReplacedAnim* anim, struct ANIMPipe* pipe) {
    union {
        f32 value;
        u32 bits;
    } length;

    length.value = pipe->currentTrack->animTime;
#ifdef LITTLE_ENDIAN_CPU
    if (length.value != anim->length) {
        if (length.bits == anim->bits) {
            length.bits = BE32(length.bits);
        } else if (length.bits & 0xFFFF && length.bits >> 16) { // key data of the minigame's file, swapped as shorts (a time is a round number)
            length.bits = length.bits << 16 | length.bits >> 16;
        }
    }
#endif
    return length.value - pipe->time;
}
#endif

void freeAnimBankMemory(void) {
#ifndef __MWERKS__
    eachReplacedAnim(FALSE);
#endif
    freeMemoryBlock(hugeAnimStruct.animBank);
}

void allocToyFieldAnimBanks(void) {
    u32 maxSize = 0;
    u32 size;
    u8* base;
    s32 i;
    u32 cursor;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        u32 v = CHAR_FILE_SIZE(i, CHAR_FILE_TOY_FIELD_EVENT);

        if (maxSize < v) {
            maxSize = v;
        }
    }

    size = (maxSize + 0x1F) & ~0x1F;
    hugeAnimStruct._2C94[4] = size;
    base = _OSAllocFromHeap(0x20, size * 4);
    cursor = (u32)base + size;
    SLOT_ANIM_BANK(1, SLOT_BANK_EVENT) = cursor;
    cursor += size;
    SLOT_ANIM_BANK(2, SLOT_BANK_EVENT) = cursor;
    cursor += size;
    hugeAnimStruct.animBank = base;
    SLOT_ANIM_BANK(0, SLOT_BANK_EVENT) = (u32)base;
    hugeAnimStruct.poolObjects[0].eventBank = NULL;
    hugeAnimStruct.poolObjects[1].eventBank = NULL;
    hugeAnimStruct.poolObjects[2].eventBank = NULL;
    SLOT_ANIM_BANK(3, SLOT_BANK_EVENT) = cursor;
    hugeAnimStruct.poolObjects[3].eventBank = NULL;
}

void freeMinigameAnimBanks(void) {
#ifndef __MWERKS__
    eachReplacedAnim(FALSE);
#endif
    freeMemoryBlock(hugeAnimStruct.animBank);
    hugeAnimStruct._2D68 = -1;
}

void allocMinigameAnimBanks(void) {
    u8 mode = g_d_GameSettings.GameModeSelected;
    u32 maxA;
    u32 maxB;
    u32 maxC;
    u32 maxD;
    u32 maxE;
    s32 i;
    u32 v;
    u32 cursor;

    maxE = 0;
    maxB = 0;
    maxD = 0;
    maxC = 0;
    maxA = 0;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (mode == GAME_TYPE_MINIGAMES) {
            v = CHAR_FILE_SIZE(i, CHAR_FILE_MINIGAME_FIELDING);
            if (maxA < v) {
                maxA = v;
            }
        } else {
            v = CHAR_FILE_SIZE(i, CHAR_FILE_FIELDING);
            if (maxA < v) {
                maxA = v;
            }
        }
        if (mode == GAME_TYPE_TOY_FIELD) {
            v = CHAR_FILE_SIZE(i, CHAR_FILE_TOY_FIELD_RUNNING);
            if (maxB < v) {
                maxB = v;
            }
        } else {
            v = CHAR_FILE_SIZE(i, CHAR_FILE_MINIGAME_RUNNING);
            if (maxB < v) {
                maxB = v;
            }
        }
        v = CHAR_FILE_SIZE(i, CHAR_FILE_MINIGAME_PITCHING);
        if (maxC < v) {
            maxC = v;
        }
        if (mode == GAME_TYPE_MINIGAMES) {
            v = CHAR_FILE_SIZE(i, CHAR_FILE_MINIGAME_BATTING);
            if (maxD < v) {
                maxD = v;
            }
        } else {
            v = CHAR_FILE_SIZE(i, CHAR_FILE_BATTING);
            if (maxD < v) {
                maxD = v;
            }
        }
        v = CHAR_FILE_SIZE(i, CHAR_FILE_EVENT);
        if (maxE < v) {
            maxE = v;
        }
    }

    hugeAnimStruct._2C94[1] = maxA = ROUND_UP_32(maxA);
    hugeAnimStruct._2C94[0] = maxB = ROUND_UP_32(maxB);
    hugeAnimStruct._2C94[2] = maxC = ROUND_UP_32(maxC);
    hugeAnimStruct._2C90 = maxD = ROUND_UP_32(maxD);
    hugeAnimStruct._2C94[4] = maxE = ROUND_UP_32(maxE);
    hugeAnimStruct.animBankAllocSize = maxD + (maxA + maxB + maxC + maxE) * 4;
    hugeAnimStruct.animBank = _OSAllocFromHeap(0x20, hugeAnimStruct.animBankAllocSize);
    cursor = (u32)hugeAnimStruct.animBank;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        /* slotAnimBanks[i] and poolObjects[i], as offsets from the whole struct; indexing the members does not match. */
        u32* set = (u32*)HA(i * 0x14);
        u8* rec = HA(i * HUGE_ANIM_OBJECT_SIZE);

        set[(OFFSET_OF(HugeAnimStruct, slotAnimBanks) / 4) + 0] = cursor;
        cursor += maxA;
        set[(OFFSET_OF(HugeAnimStruct, slotAnimBanks) / 4) + 1] = cursor;
        cursor += maxB;
        set[(OFFSET_OF(HugeAnimStruct, slotAnimBanks) / 4) + 2] = cursor;
        cursor += maxC;
        if (i == 0) {
            set[(OFFSET_OF(HugeAnimStruct, slotAnimBanks) / 4) + 3] = cursor;
            cursor += maxD;
        } else {
            set[(OFFSET_OF(HugeAnimStruct, slotAnimBanks) / 4) + 3] = SLOT_ANIM_BANK(0, SLOT_BANK_BATTING);
        }
        set[(OFFSET_OF(HugeAnimStruct, slotAnimBanks) / 4) + 4] = cursor;
        cursor += maxE;
        *(u32*)(rec + MODEL_RECORD_BASE + 0x10) = 0;
        *(u32*)(rec + MODEL_RECORD_BASE + 0x1C) = 0;
        *(u32*)(rec + MODEL_RECORD_BASE + 0x20) = 0;
        *(u32*)(rec + MODEL_RECORD_BASE + 0x14) = 0;
        *(u32*)(rec + MODEL_RECORD_BASE + 0x18) = 0;
        *(u32*)(rec + MODEL_RECORD_BASE + 0x24) = 0;
    }
    hugeAnimStruct._2D68 = -1;
#ifndef __MWERKS__
    eachReplacedAnim(TRUE);
#endif
}

void allocMatchAnimBanks(int mode) {
    u32 bankSize = 0;
    u32 runnerSize = 0;
    u32 playerSize = 0;
    u32 bank14Size = 0;
    u32 bank15Size = 0;
    u32 specialSize = 0;
    u32 total;
    u8* files;
    u8* cursor;
    s32 i;
    int k;

    if (mode == MODEL_MEMORY_PRACTICE) {
        for (k = 0; k < NUM_CHOOSABLE_CHARACTERS; k++) {
            files = (u8*)characterFiles + k * CHARACTER_FILE_COUNT * 16;
            TRACK_MAX(bankSize, files, CHAR_FILE_PRACTICE_BATTING);
            TRACK_MAX(runnerSize, files, CHAR_FILE_PRACTICE_RUNNING);
            TRACK_MAX(bank14Size, files, CHAR_FILE_MINIGAME_PITCHING);
            TRACK_MAX(specialSize, files, CHAR_FILE_FIELDING);
        }
        for (i = 1; i < PLAYERS_PER_TEAM; i++) {
            files = (u8*)characterFiles + inMemRoster[0][i].stats.CharID * CHARACTER_FILE_COUNT * 16;
            TRACK_MAX(playerSize, files, CHAR_FILE_FIELDING);
            TRACK_MAX(bank15Size, files, CHAR_FILE_CATCHER);
        }
    } else if (mode == MODEL_MEMORY_MATCH) {
        for (k = 0; k < TEAMS_PER_GAME; k++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                files = (u8*)characterFiles + inMemRoster[k][i].stats.CharID * CHARACTER_FILE_COUNT * 16;
                TRACK_MAX(bankSize, files, CHAR_FILE_BATTING);
                TRACK_MAX(runnerSize, files, CHAR_FILE_RUNNING);
                TRACK_MAX(playerSize, files, CHAR_FILE_FIELDING);
                TRACK_MAX(bank14Size, files, CHAR_FILE_PITCHING);
                TRACK_MAX(bank15Size, files, CHAR_FILE_CATCHER);
            }
        }
    } else {
        for (k = 0; k < NUM_CHOOSABLE_CHARACTERS; k++) {
            files = (u8*)characterFiles + k * CHARACTER_FILE_COUNT * 16;
            TRACK_MAX(bankSize, files, CHAR_FILE_BATTING);
            TRACK_MAX(runnerSize, files, CHAR_FILE_RUNNING);
            TRACK_MAX(playerSize, files, CHAR_FILE_FIELDING);
            TRACK_MAX(bank14Size, files, CHAR_FILE_PITCHING);
            TRACK_MAX(bank15Size, files, CHAR_FILE_CATCHER);
        }
    }

    bankSize = ROUND_UP_32(bankSize);
    runnerSize = ROUND_UP_32(runnerSize);
    hugeAnimStruct._2C90 = bankSize;
    bank14Size = ROUND_UP_32(bank14Size);
    bank15Size = ROUND_UP_32(bank15Size);
    playerSize = ROUND_UP_32(playerSize);
    hugeAnimStruct._2C94[0] = runnerSize;
    hugeAnimStruct._2C94[2] = bank14Size;
    hugeAnimStruct._2C94[3] = bank15Size;
    specialSize = ROUND_UP_32(specialSize);
    hugeAnimStruct._2C94[1] = playerSize;
    if (mode == MODEL_MEMORY_PRACTICE) {
        total = bankSize + runnerSize * HUGE_ANIM_RUNNER_COUNT + playerSize * (PLAYERS_PER_TEAM - 1) +
                specialSize + bank14Size + bank15Size;
        total += bankSize;
        hugeAnimStruct.animBank = _OSAllocFromHeap(32, total);
    } else {
        total = bankSize + runnerSize * HUGE_ANIM_RUNNER_COUNT + playerSize * PLAYERS_PER_TEAM + bank14Size + bank15Size;
        total += bankSize;
        hugeAnimStruct.animBank = _OSAllocFromHeap(32, total);
    }
    hugeAnimStruct.animBankAllocSize = total;

    cursor = hugeAnimStruct.animBank;
    for (i = HUGE_ANIM_BANK_COUNT; i > HUGE_ANIM_BANK_COUNT - 1; i--) {
        hugeAnimStruct.animBanks[i - 1] = (ANIMBank*)cursor;
        cursor += bank15Size;
    }
    for (; i > HUGE_ANIM_BANK_COUNT - 2; i--) {
        hugeAnimStruct.animBanks[i - 1] = (ANIMBank*)cursor;
        cursor += bank14Size;
    }
    if (mode == MODEL_MEMORY_PRACTICE) {
        for (; i > 6; i--) {
            hugeAnimStruct.animBanks[i - 1] = (ANIMBank*)cursor;
            cursor += playerSize;
        }
        i--;
        hugeAnimStruct.animBanks[i] = (ANIMBank*)cursor;
        cursor += specialSize;
    } else {
        for (; i > 5; i--) {
            hugeAnimStruct.animBanks[i - 1] = (ANIMBank*)cursor;
            cursor += playerSize;
        }
    }
    for (; i > 1; i--) {
        hugeAnimStruct.animBanks[i - 1] = (ANIMBank*)cursor;
        cursor += runnerSize;
    }
    for (; i > 0; i--) {
        hugeAnimStruct.animBanks[i - 1] = (ANIMBank*)cursor;
        cursor += bankSize;
    }
    hugeAnimStruct.loadSlots[1].dest = cursor;
    hugeAnimStruct.loadSlots[1].size = bankSize;
    hugeAnimStruct.loadSlots[1].index = -1;
    hugeAnimStruct.loadSlots[1].state = LOAD_SLOT_IDLE;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        CharacterModel* rec = &hugeAnimStruct.poolObjects[i];

        rec->battingBank = NULL;
        rec->pitchingBank = NULL;
        rec->catcherBank = NULL;
        rec->runnerBank = NULL;
        rec->fielderBank = NULL;
        rec->eventBank = NULL;
    }
    hugeAnimStruct._2D68 = -1;
}

/* ModelInitTask.step in initMatchModelsTask. Any later step is the finish. */
enum MATCH_MODEL_INIT_STEP {
    MATCH_MODEL_INIT_START_BALLS, // inserts loadBallModelsTask and sets ballModelsLoading
    MATCH_MODEL_INIT_WAIT_BALLS,  // waits for ballModelsLoading to clear
    MATCH_MODEL_INIT_SETUP,       // shadows and ball models
};

void initMatchModelsTask(void) {
    ModelInitTask* task = (ModelInitTask*)currentDrawingItem;
    u8* itemState = &task->step;
    ModelInitTask* fresh;

    switch (*itemState) {
    case MATCH_MODEL_INIT_START_BALLS:
        fresh = (ModelInitTask*)insertSceneTask(loadBallModelsTask, 0);
        fresh->step = 0;
        fresh->_16 = 0;
        fresh->_17 = 0xFF;
        hugeAnimStruct.ballModelsLoading = 1;
        (*itemState)++;
        break;
    case MATCH_MODEL_INIT_WAIT_BALLS:
        if (hugeAnimStruct.ballModelsLoading == 0) {
            *itemState = *itemState + 1;
        }
        break;
    case MATCH_MODEL_INIT_SETUP:
        enableStadiumShadows();
        hugeAnimStruct.modelsReady = 0;
        hugeAnimStruct.pitchOnlyMode = 0;
        hugeAnimStruct.lineupLoadStopped = 0;
        initBallModels();
        (*itemState)++;
        break;
    default:
        resetAnimObjects();
        hugeAnimStruct.modelInitDone = 1;
        hugeAnimStruct.modelsReady = 1;
        removeCurrentDrawingItem();
        break;
    }
}

void startMatchModelInit(void) {
    StadiumLightInput* light = sceneLights.lights;
    DrawingSceneStruct* task;
    s32 i;

    task = insertSceneTask(initMatchModelsTask, 0);
    ((ModelInitTask*)task)->step = 0;
    task->currentDrawingItem->state = 0;

    for (i = 0; i < HUGE_ANIM_LIGHT_COUNT; i++) {
        unpackLightParams(&inputParams[g_d_GameSettings.stadiumLightsRow].lights[i], &sceneLights.lights[i]);
    }

    LITClearAmbientOverride();

    if (inputParams[g_d_GameSettings.stadiumLightsRow].ambient.a != 0) {
        LITSetAmbientOverride(1, inputParams[g_d_GameSettings.stadiumLightsRow].ambient);
    }

    initStadiumLights(light);

    if (hugeAnimStruct.actorTables[3] != NULL) {
        for (i = 0; i < hugeAnimStruct.actorTables[3]->count; i++) {
            storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, hugeAnimStruct.lights[0],
                        hugeAnimStruct.lights[1], hugeAnimStruct.lights[2], hugeAnimStruct.lights[3]);
        }
    }
}

static inline void resetActorSlot(s32 slot) {
    hugeAnimStruct.poolObjects[slot].actorSlot = slot;
    hugeAnimStruct.objects[slot] = NULL;
    hugeAnimStruct.slotOwner[slot] = -1;
    hugeAnimStruct.poolObjects[slot].player = -1;
}

/* ModelInitTask.step in initMinigameModelsTask. The default case (any later step) is the finish. */
enum MINIGAME_MODEL_INIT_STEP {
    MINIGAME_MODEL_INIT_SETUP,        // the memory, hand pose slots and hand item sets
    MINIGAME_MODEL_INIT_START_BALLS,  // inserts loadBallModelsTask and sets ballModelsLoading
    MINIGAME_MODEL_INIT_WAIT_BALLS,   // waits for ballModelsLoading to clear; toy field goes on to the common files
    MINIGAME_MODEL_INIT_LOAD_COMMON,  // loads MinigameCommonFiles into hugeAnimStruct.archive
    MINIGAME_MODEL_INIT_WAIT_COMMON,  // waits for the common files
    MINIGAME_MODEL_INIT_SETUP_BALLS,  // shadows and ball models
    MINIGAME_MODEL_INIT_RESET_ANIM,   // resetAnimObjects, and the toy field coins
};

void initMinigameModelsTask(void) {
    ModelInitTask* task = (ModelInitTask*)currentDrawingItem;
    u8* itemState = &task->step;
    ModelInitTask* fresh;
    s32 k;
    u32 effect;
    u32 maxSize;
    u32 size;
    u8* pool;

    switch (*itemState) {
    case MINIGAME_MODEL_INIT_SETUP:
        setupAnimationModelMemory();
        initActorArray(((g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) + 1) * MINIGAME_PLAYER_COUNT);
        for (effect = 4; effect < STADIUM_POOL_COUNT; effect++) {
            handPoses[effect].objIndex = -1;
        }
        maxSize = maxListedFileSize();
        size = (maxSize + 0x1F) & ~0x1F;
        pool = _OSAllocFromHeap(0x20, size * 4);
        handPoseMemory = pool;
        handPoses[0].loaded = (void**)pool;
        handPoses[0].objIndex = -1;
        *(s8*)&handPoses[0].slot = -1;
        handPoses[1].loaded = (void**)((uptr)pool + size);
        handPoses[1].objIndex = -1;
        *(s8*)&handPoses[1].slot = -1;
        handPoses[2].loaded = (void**)((uptr)pool + size * 2);
        handPoses[2].objIndex = -1;
        *(s8*)&handPoses[2].slot = -1;
        handPoses[3].loaded = (void**)((uptr)pool + size * 3);
        handPoses[3].objIndex = -1;
        *(s8*)&handPoses[3].slot = -1;
        allocHandItemSets(MINIGAME_PLAYER_COUNT);
        hugeAnimStruct.handItemActors = initHandItemActorBuffers();
        for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
            resetActorSlot(k);
        }
        clearBankFlags();
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        hugeAnimStruct.lineupLoadStep = 0;
        hugeAnimStruct.endOfGameLineup = 0;
        (*itemState)++;
        break;
    case MINIGAME_MODEL_INIT_START_BALLS:
        fresh = (ModelInitTask*)insertSceneTask(loadBallModelsTask, 0);
        fresh->step = 0;
        fresh->_16 = 0;
        fresh->_17 = 0xFF;
        hugeAnimStruct.ballModelsLoading = 1;
        (*itemState)++;
        break;
    case MINIGAME_MODEL_INIT_WAIT_BALLS:
        if (hugeAnimStruct.ballModelsLoading == 0) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                *itemState = *itemState + 1;
            } else {
                *itemState = MINIGAME_MODEL_INIT_SETUP_BALLS;
            }
        }
        break;
    case MINIGAME_MODEL_INIT_LOAD_COMMON:
        hugeAnimStruct.archive = (u32*)ARAMTransfer(MinigameCommonFiles, 0, 0, 0);
        (*itemState)++;
        break;
    case MINIGAME_MODEL_INIT_WAIT_COMMON:
        if (MODEL_ANIM_READY) {
            *itemState = *itemState + 1;
        }
        break;
    case MINIGAME_MODEL_INIT_SETUP_BALLS:
        enableStadiumShadows();
        hugeAnimStruct.modelsReady = 0;
        hugeAnimStruct.pitchOnlyMode = 0;
        hugeAnimStruct.lineupLoadStopped = 0;
        initBallModels();
        (*itemState)++;
        break;
    case MINIGAME_MODEL_INIT_RESET_ANIM:
        resetAnimObjects();
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            initToyFieldCoins();
        }
        (*itemState)++;
        break;
    default:
        hugeAnimStruct.modelInitDone = 1;
        hugeAnimStruct.modelsReady = 1;
        removeCurrentDrawingItem();
        break;
    }
}

void startMinigameModelInit(void) {
    StadiumLightInput* light = sceneLights.lights;
    DrawingSceneStruct* task;
    s32 i;

    task = insertSceneTask(initMinigameModelsTask, 0);
    ((ModelInitTask*)task)->step = 0;
    task->currentDrawingItem->state = 0;

    for (i = 0; i < HUGE_ANIM_LIGHT_COUNT; i++) {
        unpackLightParams(&inputParams[g_d_GameSettings.stadiumLightsRow].lights[i], &sceneLights.lights[i]);
    }

    LITClearAmbientOverride();

    if (inputParams[g_d_GameSettings.stadiumLightsRow].ambient.a != 0) {
        LITSetAmbientOverride(1, inputParams[g_d_GameSettings.stadiumLightsRow].ambient);
    }

    initStadiumLights(light);

    if (hugeAnimStruct.actorTables[3] != NULL) {
        for (i = 0; i < hugeAnimStruct.actorTables[3]->count; i++) {
            storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, hugeAnimStruct.lights[0],
                        hugeAnimStruct.lights[1], hugeAnimStruct.lights[2], hugeAnimStruct.lights[3]);
        }
    }
}

static inline void initHandPool(void) {
    s32 i;
    u32 maxSize;
    u8* pool;
    s32 count;

    handPoseGroupWanted[0] = 0;
    handPoseGroupWanted[1] = 0;
    handPoseGroupWanted[2] = 0;
    handPoseGroupWanted[3] = 0;
    count = 1;
    handPoseGroupWanted[4] = count;
    for (i = count; i < STADIUM_POOL_COUNT; i++) {
        handPoses[i].objIndex = -2;
    }
    if (count != 0) {
        maxSize = maxListedFileSize();
        pool = _OSAllocFromHeap(0x20, (maxSize + 0x1F) & ~0x1F);
        handPoses[0].loaded = (void**)pool;
        handPoseMemory = pool;
        handPoses[0].objIndex = -1;
        *(s8*)&handPoses[0].slot = -1;
    }
}

void initMatchModelMemory(int mode) {
    s32 k;
    s32 slot;

    allocMatchModelMemory(mode);
    initHandPool();
    allocMatchHandItems(mode);
    hugeAnimStruct.modelEntries = initHandItemActorBuffers();
    allocMatchAnimBanks(mode);
    initActorArray(STADIUM_POOL_COUNT);
    slot = 0;
    for (k = 0; k < HUGE_ANIM_FIELDER_COUNT; k++, slot++) {
        resetActorSlot(slot);
    }
    for (k = 0; k < STADIUM_POOL_COUNT - ACTOR_SLOT_OFFENCE_FIRST; k++, slot++) {
        resetActorSlot(slot);
    }
    clearBankFlags();
}

/* ModelInitTask.step in lineupModelLoadTask. Step 2 runs the same code as MATCH_MODEL_INIT_START_BALLS.
 * Steps 4 and 5 are never set. */
enum LINEUP_MODEL_LOAD_STEP {
    LINEUP_MODEL_LOAD_START,         // resets the load state and the lineup step
    LINEUP_MODEL_LOAD_CHARACTERS,    // loadLineupCharacters, then the ball models
    LINEUP_MODEL_LOAD_START_BALLS,   // inserts loadBallModelsTask and sets ballModelsLoading
    LINEUP_MODEL_LOAD_WAIT_BALLS = 3, // waits for ballModelsLoading to clear
    LINEUP_MODEL_LOAD_SETUP = 6,     // shadows and ball models
    LINEUP_MODEL_LOAD_RESET_ANIM,    // resetAnimObjects
    LINEUP_MODEL_LOAD_FINISH,        // sets modelsReady and removes the task
};

void lineupModelLoadTask(void) {
    ModelInitTask *node = (ModelInitTask *)currentDrawingItem;

    if (hugeAnimStruct.lineupLoadStopped != 0) {
        return;
    }

    switch (node->step) {
    case LINEUP_MODEL_LOAD_START:
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        hugeAnimStruct.lineupLoadStep = 0;
        hugeAnimStruct.endOfGameLineup = 0;
        hugeAnimStruct.runnerLoadIndex = 0;
        node->_16 = 0;
        node->_18 = 0;
        node->step = LINEUP_MODEL_LOAD_CHARACTERS;
        break;
    case LINEUP_MODEL_LOAD_CHARACTERS:
        if (loadLineupCharacters(g_d_GameSettings.home_AwaySetting ^ 1) != FALSE) {
            node->step = LINEUP_MODEL_LOAD_START_BALLS;
        }
        break;
    case LINEUP_MODEL_LOAD_START_BALLS: {
        ModelInitTask *fresh =
            (ModelInitTask *)insertSceneTask(loadBallModelsTask, 0);

        fresh->step = 0;
        fresh->_16 = 0;
        fresh->_17 = 0xFF;
        hugeAnimStruct.ballModelsLoading = 1;
        node->step++;
        break;
    }
    case LINEUP_MODEL_LOAD_WAIT_BALLS:
        if (hugeAnimStruct.ballModelsLoading == 0) {
            node->step = LINEUP_MODEL_LOAD_SETUP;
        }
        break;
    case LINEUP_MODEL_LOAD_SETUP:
        enableStadiumShadows();
        hugeAnimStruct.lineupLoadStopped = 0;
        hugeAnimStruct.modelsReady = 0;
        hugeAnimStruct.pitchOnlyMode = 0;
        initBallModels();
        node->step++;
        break;
    case LINEUP_MODEL_LOAD_RESET_ANIM:
        resetAnimObjects();
        node->step++;
        break;
    case LINEUP_MODEL_LOAD_FINISH:
        hugeAnimStruct.modelsReady = 1;
        node->parent->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        break;
    default:
        break;
    }
}

void startLineupModelLoad(void) {
    DrawingSceneStruct* item = insertSceneTask(lineupModelLoadTask, 0);

    ((ModelInitTask*)item)->step = 0;
    item->currentDrawingItem->state = 0;
    hugeAnimStruct.lineupLoadStopped = 0;
    characterLoadIndex = 0;
}

void shadowMapBeginCallback(ActorObjectTable** table, ShadowState* state) {
    setupFlatShadowTev();
}

void drawActorShadow(StadiumModel* model, Mtx camera) {
    Mtx world;
    Mtx trans;
    GXColor color;
    Actor* skinActor;
    sBone* bone;
    CharacterModel* obj;
    BOOL isToyField;
    u16 index = ((ActorObjectEntry*)model)->slot;

    isToyField = g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD;
    obj = &hugeAnimStruct.poolObjects[index];
    if (obj->drawMode == DRAW_MODE_SHADOW_FADE) {
        f32 height = obj->pos.y;
        f32 fade;

        if (height < 0.0f) {
            height = -height;
        }
        fade = (shadowFadeHeight - height) / shadowFadeHeight;
        if (fade > 1.0f) {
            fade = 1.0f;
        } else if (fade < 0.0f) {
            fade = 0.0f;
        }
        color.r = color.g = color.b = fadeColorChannel(fade, getShadowGreyLevel());
        color.a = 0xFF;
    } else {
        if (obj->drawMode != DRAW_MODE_NORMAL || obj->alpha == 0) {
            return;
        }
        color.r = color.g = color.b = getShadowGreyLevel();
        color.a = obj->alpha;
    }
    GXSetChanMatColor(GX_COLOR0A0, color);
    if (isToyField) {
        PSMTXTrans(trans, obj->pos.x, obj->pos.y, obj->pos.z);
    } else {
        PSMTXTrans(trans, obj->pos.x, obj->pos.y, obj->pos.z);
    }
    if (!isToyField) {
        PSMTXConcat(camera, trans, world);
        skinActor = ((ActorObjectEntry*)model)->actor;
        for (bone = (sBone*)skinActor->drawPriorityList.Head; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
            if (bone->dispObj != NULL) {
                DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
                drawDisplayObjectFlat(bone->dispObj, world, 1);
            }
        }
        skinActor = ((ActorObjectEntry*)model)->actor;
        if (skinActor->skinObject != NULL) {
            if (skinActor->skHeader != NULL) {
                drawDisplayObjectFlat(skinActor->skinObject, world, 0);
            } else {
                DOVARenderSkin(skinActor->skinObject, camera, skinActor->skinMtxArray, skinActor->skinInvTransposeMtxArray,
                               0, NULL);
            }
        }
        color.r = color.g = color.b = getShadowGreyLevel();
        color.a = 0xFF;
        GXSetChanMatColor(GX_COLOR0A0, color);
        return;
    }

    color.r = color.g = color.b = toyFieldShadowGrey;
    color.a = toyFieldShadowAlpha;
    LITSetAmbientOverride(1, color);
    PSMTXConcat(camera, trans, world);
#if VERSION >= VERSION_JP // the demos call the function without an instance number
    drawActorEntry((ActorObjectEntry*)model, 0, world);
#else
    drawActorObjectEntry(model, world);
#endif
}

void drawShadowMap(void) {
    BOOL isToyField = g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD;
    ShadowCamera cam;
    f32 projection[7];
    f32 viewport[6];
    Vec toEye;
    Vec dir;
    u32 scissorLeft;
    u32 scissorTop;
    u32 scissorWidth;
    u32 scissorHeight;
    camera_803c639c_s* view;
    f32 mag;

    if (hugeAnimStruct.shadowMapOn != 0 && getShadowMapSuppressed() == 0) {
        DrawShadows(hugeAnimStruct.shadowsOn);
    } else {
        DrawShadows(FALSE);
        return;
    }

    GXGetProjectionv(projection);
    GXGetViewportv(viewport);
    GXGetScissor(&scissorLeft, &scissorTop, &scissorWidth, &scissorHeight);
    setShadowUpFlipped(isToyField);
    if (isToyField) {
        view = getDrawCamera(getCurrentDrawView());
        PSVECSubtract(&view->eye, &view->target, &toEye);
        toEye.y = 2.0f * -toEye.y;
        mag = PSVECMag(&toEye);
        if (mag) {
            PSVECNormalize(&toEye, &toEye);
            dir = toEye;
            setShadowLightDir(0, dir);
        }
    } else {
        DOSetShadowStageCallback(NULL);
    }

    if (GetDrawShadows()) {
        ((Vec*)&cam)[0] = getDrawCamera(0)->eye;
        ((Vec*)&cam)[2] = getDrawCamera(0)->target;
        ((Vec*)&cam)[1] = getDrawCamera(0)->Up;
        PSMTXCopy(getDrawCamera(0)->view, cam.viewMtx);
        setShadowViewport(hugeAnimStruct.actorTables[0], &cam);
        setShadowModelCallback(drawActorShadow);
        drawActorTableShadows(hugeAnimStruct.actorTables[0]);
        if ((void (*)(void))hugeAnimStruct.extraShadowCallback != NULL) {
            ((void (*)(void))hugeAnimStruct.extraShadowCallback)();
        }
        if (isToyField) {
            captureShadowTexture();
        } else {
            copyShadowTexture();
        }
    }

    if (afterShadowMapCallback != NULL) {
        afterShadowMapCallback();
        afterShadowMapCallback = NULL;
    }
    GXSetScissor(scissorLeft, scissorTop, scissorWidth, scissorHeight);
    GXSetViewport(viewport[0], viewport[1], viewport[2], viewport[3], viewport[4], viewport[5]);
    GXSetProjectionv(projection);
    GXInvalidateTexAll();
}

void clearExtraShadowCallback(void) {
    hugeAnimStruct.extraShadowCallback = 0;
}

void setExtraShadowCallback(void (*func)(void)) {
    hugeAnimStruct.extraShadowCallback = (s32)func;
}

void restoreAnimationStructures(void) {
    s32 i;
    CharacterModel* obj;

    memcpy(hugeAnimStruct.pool, destAnimStructs, sizeof(hugeAnimStruct.pool));
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        obj = hugeAnimStruct.objects[i];
        if (obj != NULL) {
            if (obj->drawMode != DRAW_MODE_HIDDEN || i <= HUGE_ANIM_FIELDER_COUNT - 1) {
                applyCharacterAnimation(i, obj->animId, obj->loop, obj->keepRootMotion, DEMO_VALUE(obj->framesInAnim, obj->framesInAnim + 1), obj->mirrored, 0);
            }
        }
    }
}

void copyAnimationStructures(void) {
    memcpy(destAnimStructs, hugeAnimStruct.pool, sizeof(destAnimStructs));
}

static inline void setActorMirrored(CharacterModel* obj, int mirrored) {
    ActorObjectEntry* entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];

    if (mirrored == 0) {
        entry->mirrorBones = 0;
    } else {
        entry->mirrorBones = (u32)obj->mirrorBones;
    }
}

void setCharacterMirrored(int index, int mirrored) {
    CharacterModel* obj = hugeAnimStruct.objects[index];

    if (obj != NULL) {
        setActorMirrored(obj, mirrored);
    }
}

s32 countHalfUnitStepsToGround(int index, int mode) {
    CharacterModel* obj = hugeAnimStruct.objects[index];
    s32 part = 1;
    s32 steps = 0;
    f32 diff;
    f32 limit;
    s32 bone;
    Vec v;

    if (obj == NULL) {
        return 0;
    }
    switch (mode) {
    case 1:
        part = 2;
        break;
    case 0:
        part = 3;
        break;
    case 2:
        part = 1;
        break;
    }
    if (obj != NULL) {
        if (obj != NULL) {
            bone = obj->partBones[part];
        } else {
            bone = NO_BONE;
        }
        if (bone == NO_BONE) {
            diff = 0.0f;
        } else {
            ACTGetBonePosition(*(void**)((u8*)hugeAnimStruct.actorTables[0] + obj->actorSlot * 0x90 + 0x34), bone, &v);
            diff = v.y;
            diff += obj->pos.y;
        }
    }
    diff = diff - obj->pos.y;
    if (diff < 0.0f && diff >= -30.0f) {
        limit = -0.5f;
        steps = 1;
        for (;;) {
            if (diff > limit) break;
            limit -= 0.5f;
            steps++;
        }
    } else if (diff >= 0.5f && diff < 30.0f) {
        limit = 0.5f;
        for (;;) {
            if (diff < limit) break;
            limit += 0.5f;
            steps--;
        }
    }
    return steps;
}

void applyRootBoneOffset(int index, BOOL apply) {
    CharacterModel* obj = hugeAnimStruct.objects[index];
    Vec moved;

    if (obj != NULL) {
        int slot = obj->actorSlot;

        if (apply && obj->rootMotionKept == 0) {
            moved = setActorBoneRange(slot, getOffsetBone(obj, 0), getOffsetBone(obj, 0));
            obj->pos.x = obj->pos.x + moved.x;
            obj->pos.y = obj->pos.y + moved.y;
            obj->pos.z = obj->pos.z + moved.z;
            obj->rootMotionKept = 1;
        }
    }
}

void setCharacterRootMotion(int index, BOOL alt) {
    CharacterModel* obj = hugeAnimStruct.objects[index];

    if (obj != NULL) {
        int slot = obj->actorSlot;

        if (!alt) {
            setActorBoneRange(slot, getOffsetBone(obj, 0), getOffsetBone(obj, 4));
        } else {
            setActorBoneRange(slot, getOffsetBone(obj, 0), getOffsetBone(obj, 0));
        }
    }
}

#if VERSION < VERSION_JP // nothing calls this
s32 getCharacterPartMtx(int objIndex, int part, Mtx* out) {
    CharacterModel* obj = hugeAnimStruct.objects[objIndex];
    int bone;

    if (obj == NULL) {
        return 0;
    }
    bone = getPartBone(obj, part);
    if (bone == NO_BONE) {
        return 0;
    }
    ACTGetBoneMtx(*(Actor**)((u8*)hugeAnimStruct.actorTables[0] + obj->actorSlot * sizeof(ActorObjectEntry) + 0x34), bone, *out);
    // BUG: adds to the first element of matrix rows past the end of out, as out is a pointer to the matrix.
    *out[0][3] += obj->pos.x;
    *out[1][3] += obj->pos.y;
    *out[2][3] += obj->pos.z;
    return 0;
}
#endif

BOOL getAnimationCollisionOffset(int animIdx, int node, Vec* out) {
    CharacterModel* obj;
    int bone;
    u8* trackBlock;
    void* actor;

    obj = ((CharacterModel**)hugeAnimStruct.objects)[animIdx];
    if (obj == NULL) {
        return FALSE;
    }

    if (obj != NULL) {
        bone = obj->partBones[node];
    } else {
        bone = NO_BONE;
    }
    if (bone == NO_BONE) {
        return FALSE;
    }

    trackBlock = (u8*)hugeAnimStruct.actorTables[0];
    actor = ((ActorObjectTable*)trackBlock)->entries[obj->actorSlot].actor;
    ACTTransformByBoneMtx(actor, (u16)bone, out);

    out->x = out->x + obj->pos.x;
    out->y = out->y + obj->pos.y;
    out->z = out->z + obj->pos.z;
    return TRUE;
}

BOOL getCharacterPartPosition(int objIndex, int part, VecXYZ* out) {
    CharacterModel* obj = ((CharacterModel*)hugeAnimStruct.objects[objIndex]);
    int bone;
    Vec v;

    if (obj == NULL) {
        return FALSE;
    }
    bone = getPartBone(obj, part);
    if (bone == NO_BONE) {
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        return FALSE;
    }
    ACTGetBonePosition(*(Actor**)((u8*)hugeAnimStruct.actorTables[0] + obj->actorSlot * sizeof(ActorObjectEntry) + 0x34), bone, &v);
    out->x = v.x;
    out->y = v.y;
    out->z = v.z;
    out->x += obj->pos.x;
    out->y += obj->pos.y;
    out->z += obj->pos.z;
    return TRUE;
}

void QueueCharacterAnimation(int objIndex, int animId, int loop, int keepRootMotion, int startFrame, u8 mirrored, int blendFrames) {
    CharacterModel* obj = hugeAnimStruct.objectPtrs[objIndex];

    obj->queuedAnimId = animId;
    obj->queuedStartFrame = startFrame;
    obj->queuedLoop = loop;
    obj->queuedKeepRootMotion = keepRootMotion;
    obj->queuedMirrored = mirrored;
    obj->queuedIsBatOrPitch = 0;
    if (blendFrames == -1) {
        obj->queuedBlendFrames = 5;
    } else {
        obj->queuedBlendFrames = blendFrames;
    }
    if ((animId >= CHARACTER_ANIM_PITCHER_STANCE && animId < CHARACTER_ANIM_BATTER_STANCE) ||
        (animId >= CHARACTER_ANIM_BATTER_STANCE && animId < CHARACTER_ANIM_MENU_IDLE)) {
        hugeAnimStruct.objectPtrs[objIndex]->queuedIsBatOrPitch = 1;
    }
}

void AnimateCharacter(int objIndex, int animId, int loop, int start, int keepRootMotion, s16 startFrame, u8 mirrored, int blendFrames) {
    CharacterModel* obj = hugeAnimStruct.objectPtrs[objIndex];

    if (obj == NULL) {
        return;
    }
    if ((u8)start == ANIM_START_NOW && obj->animId == animId) {
        return;
    }
    if ((u8)start == ANIM_START_RESTART) {
        start = ANIM_START_NOW;
    }
    obj->nextAnimId = animId;
    obj->nextStartFrame = startFrame;
    obj->nextLoop = loop;
    obj->nextStart = start;
    obj->nextKeepRootMotion = keepRootMotion;
    obj->nextMirrored = mirrored;
    obj->nextIsBatOrPitch = 0;
    if (blendFrames == -1) {
        obj->nextBlendFrames = 5;
    } else {
        obj->nextBlendFrames = blendFrames;
    }
    obj->queuedAnimId = -1;
    if ((animId >= CHARACTER_ANIM_PITCHER_STANCE && animId < CHARACTER_ANIM_BATTER_STANCE) ||
        (animId >= CHARACTER_ANIM_BATTER_STANCE && animId < CHARACTER_ANIM_MENU_IDLE)) {
        hugeAnimStruct.objectPtrs[objIndex]->nextIsBatOrPitch = 1;
    }
}

static inline s32 getAnimBoneAt(s32 index, int which) {
    return hugeAnimStruct.objects[index] != NULL
               ? ((CharacterModel*)hugeAnimStruct.objects[index])->partBones[which]
               : NO_BONE;
}

void applyOrClearCharacterAnimation(s32 index, int anim, u8 loop, u8 keepRootMotion, s16 frame, u8 mirrored, s32 blendFrames) {
    f32 blend = 0.0f;
    CharacterModel* obj;
    ActorObjectEntry* entry;
    s32 kind;
    s32 seq;
    ANIMBank* bank;
    s32 slot;
    CharacterModel* cur;
    BOOL valid;

    obj = hugeAnimStruct.objects[index];
    if (obj == NULL) {
        return;
    }
    entry = getAnimObjectActor((CharacterModel*)obj);
    if ((u8)blendFrames != 0) {
#if VERSION >= VERSION_EU
        if (g_System.is50Hz) {
            blendFrames = (u8)((u8)blendFrames * 5 / 6);
            if (blendFrames == 0) {
                blendFrames = 1;
            }
        }
#endif
        blend = 1.0f / (f32)(u8)blendFrames;
    }
    if (obj->isBatOrPitch == 0) {
        ACTSetBoneBlendFlags(obj->actor, getAnimBoneAt(index, 4), BONE_BLEND_LINEAR | BONE_BLEND_SNAP_X | BONE_BLEND_SNAP_Y);
    } else {
        ACTSetBoneBlendFlags(obj->actor, getAnimBoneAt(index, 4), BONE_BLEND_LINEAR);
        ACTSetBoneBlendFlags(entry->actor, getAnimBoneAt(index, 4), BONE_BLEND_LINEAR);
        ACTSetBlendStep(entry->actor, 0.125f);
        entry->actor->blendWeight = 0.0f;
    }

    if (anim < 0) {
        valid = FALSE;
    } else {
        if (anim < ANIM_ID_RUNNER_FIRST) {
            seq = anim;
            kind = ANIM_BANK_FIELDER;
        } else if (anim < ANIM_ID_CATCHER_FIRST) {
            seq = anim - ANIM_ID_RUNNER_FIRST;
            kind = ANIM_BANK_RUNNER;
        } else if (anim < ANIM_ID_PITCHING_FIRST) {
            seq = anim - ANIM_ID_CATCHER_FIRST;
            kind = ANIM_BANK_CATCHER;
        } else if (anim < ANIM_ID_BATTING_FIRST) {
            seq = anim - ANIM_ID_PITCHING_FIRST;
            kind = ANIM_BANK_PITCHING;
        } else if (anim < ANIM_ID_EVENT_FIRST) {
            seq = anim - ANIM_ID_BATTING_FIRST;
            kind = ANIM_BANK_BATTING;
        } else {
            kind = ANIM_BANK_EVENT;
            seq = anim - ANIM_ID_EVENT_FIRST;
        }
        valid = TRUE;
    }
    if (valid) {
        bank = obj->banks[kind];
        if (bank != NULL) {
            if (seq >= bank->numSequences) {
                return;
            }
            if (seq < 0) {
                return;
            }
            entry->anim = bank;
            entry->seqNum = seq;
            entry->frame = 0.0f;
            entry->animPending = TRUE;
            entry->speedPending = entry->framePending = (bank != NULL);
            entry->blendTime = blend;
        }
    } else {
        entry->anim = NULL;
        entry->seqNum = 0;
        entry->frame = 0.0f;
        entry->animPending = TRUE;
        entry->framePending = FALSE;
        entry->speedPending = FALSE;
        entry->blendTime = 0.0f;
        return;
    }
    if (obj->handPose != NULL) {
        selectMorphTrack(&obj->handPose->effect, kind, seq);
    }
    if (obj->handItems != NULL) {
        selectHandItems(obj, kind, seq);
    }
    if (loop != 0) {
        entry->loopAnim = LOOP_ANIM_APPLY | LOOP_ANIM_LOOP;
    } else {
        entry->loopAnim = LOOP_ANIM_APPLY;
    }
    entry->frame = (f32)frame * obj->speed;
    entry->framePending = TRUE;

    cur = hugeAnimStruct.objects[index];
    if (cur != NULL) {
        slot = cur->actorSlot;
        if (keepRootMotion == 0) {
            setActorBoneRange(slot, getAnimBone(cur, 0), getAnimBone(cur, 4));
        } else {
            setActorBoneRange(slot, getAnimBone(cur, 0), getAnimBone(cur, 0));
        }
    }
    cur = hugeAnimStruct.objects[index];
    if (cur != NULL) {
        setActorMirrored(cur, mirrored);
    }
    obj->rootMotionKept = keepRootMotion;
}

void applyCharacterAnimation(s32 index, int anim, u8 loop, u8 keepRootMotion, s16 frame, u8 mirrored, s32 blendFrames) {
    f32 blend = 0.0f;
    CharacterModel* obj;
    ActorObjectEntry* entry;
    s32 kind UNSET(ANIM_BANK_FIELDER); // these two are not set for animation -1
    s32 seq UNSET(-1);
    ANIMBank* bank;
    s32 slot;
    CharacterModel* cur;

    obj = hugeAnimStruct.objects[index];
    if (obj == NULL) {
        return;
    }
    entry = getAnimObjectActor((CharacterModel*)obj);
    if ((u8)blendFrames != 0) {
#if VERSION >= VERSION_EU
        if (g_System.is50Hz) {
            blendFrames = (u8)((u8)blendFrames * 5 / 6);
            if (blendFrames == 0) {
                blendFrames = 1;
            }
        }
#endif
        blend = 1.0f / (f32)(u8)blendFrames;
    }
    if (obj->isBatOrPitch == 0) {
        ACTSetBoneBlendFlags(obj->actor, getAnimBoneAt(index, 4), BONE_BLEND_LINEAR | BONE_BLEND_SNAP_X | BONE_BLEND_SNAP_Y);
    } else {
        ACTSetBoneBlendFlags(obj->actor, getAnimBoneAt(index, 4), BONE_BLEND_LINEAR);
        ACTSetBoneBlendFlags(entry->actor, getAnimBoneAt(index, 4), BONE_BLEND_LINEAR);
        ACTSetBlendStep(entry->actor, 0.125f);
        entry->actor->blendWeight = 0.0f;
    }

    if (anim >= 0) {
        if (anim < ANIM_ID_RUNNER_FIRST) {
            seq = anim;
            kind = ANIM_BANK_FIELDER;
        } else if (anim < ANIM_ID_CATCHER_FIRST) {
            seq = anim - ANIM_ID_RUNNER_FIRST;
            kind = ANIM_BANK_RUNNER;
        } else if (anim < ANIM_ID_PITCHING_FIRST) {
            seq = anim - ANIM_ID_CATCHER_FIRST;
            kind = ANIM_BANK_CATCHER;
        } else if (anim < ANIM_ID_BATTING_FIRST) {
            seq = anim - ANIM_ID_PITCHING_FIRST;
            kind = ANIM_BANK_PITCHING;
        } else if (anim < ANIM_ID_EVENT_FIRST) {
            seq = anim - ANIM_ID_BATTING_FIRST;
            kind = ANIM_BANK_BATTING;
        } else {
            kind = ANIM_BANK_EVENT;
            seq = anim - ANIM_ID_EVENT_FIRST;
        }
    }
    bank = obj->banks[kind];
    if (bank != NULL) {
        if (seq >= bank->numSequences) {
            return;
        }
        if (seq < 0) {
            return;
        }
        entry->anim = bank;
        entry->seqNum = seq;
        entry->frame = 0.0f;
        entry->animPending = TRUE;
        entry->speedPending = entry->framePending = (bank != NULL);
        entry->blendTime = blend;
    }
    if (obj->handPose != NULL) {
        selectMorphTrack(&obj->handPose->effect, kind, seq);
    }
    if (obj->handItems != NULL && obj->handItems->ready != 0) {
        selectMorphTrack(&obj->handItems->blocks[1].effect, kind, seq);
        selectMorphTrack(&obj->handItems->blocks[0].effect, kind, seq);
    }
    if (loop != 0) {
        entry->loopAnim = LOOP_ANIM_APPLY | LOOP_ANIM_LOOP;
    } else {
        entry->loopAnim = LOOP_ANIM_APPLY;
    }
    entry->frame = (f32)frame * obj->speed;
    entry->framePending = TRUE;

    cur = hugeAnimStruct.objects[index];
    if (cur != NULL) {
        slot = cur->actorSlot;
        if (keepRootMotion == 0) {
            setActorBoneRange(slot, getAnimBone(cur, 0), getAnimBone(cur, 4));
        } else {
            setActorBoneRange(slot, getAnimBone(cur, 0), getAnimBone(cur, 0));
        }
    }
    cur = hugeAnimStruct.objects[index];
    if (cur != NULL) {
        setActorMirrored(cur, mirrored);
    }
    obj->rootMotionKept = keepRootMotion;
}

void advanceCharacterAnimations(u32* changedMask) {
    CharacterModel* obj;
    s32 i;

    *changedMask = 0;
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        f32 time;
        f32 animTime;
        s32 bone;
        s16 next;
        s16 frame;

        obj = hugeAnimStruct.objects[i];
        if (obj == NULL) {
            continue;
        }
        if (obj->drawMode == DRAW_MODE_HIDDEN) {
            continue;
        }
        if (obj->framesInAnim < 600 && g_System.animationsFrozen == 0 && highLevelSimulationFlag[0] == 0 &&
            obj->freezeFrame == 0) {
            obj->framesInAnim++;
        }
        animTime = 1.0f;
        if (hugeAnimStruct.objects[i] != NULL) {
            bone = hugeAnimStruct.objectPtrs[i]->partBones[4];
        } else {
            bone = NO_BONE;
        }
#ifndef __MWERKS__
        if (bone != NO_BONE && replacedAnims[obj->actorSlot].replaced) {
            struct ANIMPipe* pipe = ((Actor*)hugeAnimStruct.actorTables[0]->entries[obj->actorSlot].actor)->boneArray[bone]->animPipe;

            animTime = replacedAnimTimeLeft(&replacedAnims[obj->actorSlot], pipe);
        } else
#endif
        if (bone != NO_BONE) {
            animTime = ACTGetBoneAnimTimeLeft(hugeAnimStruct.actorTables[0]->entries[obj->actorSlot].actor, bone);
        }
        obj->animFrame = (s16)(animTime / obj->speed);
#if VERSION >= VERSION_JP // the demos have no forced frame
        next = obj->forcedAnimFrame;
        if (next >= 0) {
            obj->animFrame = next;
        }
        obj->forcedAnimFrame = -1;
#endif

        if (obj->nextStart == ANIM_START_NOW || (obj->nextStart == ANIM_START_AFTER_CURRENT && obj->animFrame == 0 && obj->framesInAnim > 1) ||
            obj->animId == -1) {
            *changedMask |= 1 << i;
            next = obj->nextAnimId;
            if (next >= 0) {
                frame = obj->nextStartFrame;
                time = frame;
                if (g_d_GameSettings.minigamesEnabled != 0 && g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                    applyOrClearCharacterAnimation(i, next, obj->nextLoop, obj->nextKeepRootMotion, frame, obj->nextMirrored, obj->nextBlendFrames);
                } else {
                    applyCharacterAnimation(i, next, obj->nextLoop, obj->nextKeepRootMotion, frame, obj->nextMirrored, obj->nextBlendFrames);
                }
#ifndef __MWERKS__
                replacedAnims[obj->actorSlot].replaced = FALSE;
#endif
                obj->prevAnimId = obj->animId;
                obj->animId = obj->nextAnimId;
                obj->nextAnimId = -1;
                obj->loop = obj->nextLoop;
                obj->keepRootMotion = obj->nextKeepRootMotion;
                obj->mirrored = obj->nextMirrored;
                obj->blendFrames = obj->nextBlendFrames;
                obj->isBatOrPitch = obj->nextIsBatOrPitch;
                obj->framesInAnim = 0;
                next = obj->queuedAnimId;
                if (next >= 0) {
                    obj->nextAnimId = next;
                    obj->nextStartFrame = obj->queuedStartFrame;
                    obj->nextLoop = obj->queuedLoop;
                    obj->nextKeepRootMotion = obj->queuedKeepRootMotion;
                    obj->nextStart = ANIM_START_AFTER_CURRENT;
                    obj->nextMirrored = obj->queuedMirrored;
                    obj->nextBlendFrames = obj->queuedBlendFrames;
                    obj->nextIsBatOrPitch = obj->queuedIsBatOrPitch;
                    obj->queuedAnimId = -1;
                    continue;
                }
            } else {
                time = 0.0f;
            }
            obj->nextStart = ANIM_START_NONE;
        } else {
            time = ACTGetAnimTime(hugeAnimStruct.actorTables[0]->entries[obj->actorSlot].actor);
        }
        if (highLevelSimulationFlag[0] == 0) {
            runAnimEffect(obj, obj->animId, getStadiumSurface(g_d_GameSettings.StadiumID, obj->surfaceType), time);
        }
    }
}

void resetCharacterAnimStates(int unused) {
    s32 i;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        CharacterModel* p = &hugeAnimStruct.poolObjects[i];

        p->prevAnimId = -1;
        p->animId = -1;
        p->nextAnimId = -1;
        p->queuedAnimId = -1;
        p->animFrame = 0;
        p->framesInAnim = 0;
        p->nextStart = ANIM_START_NOW;
        p->loop = 0;
        p->keepRootMotion = 0;
        p->rootMotionKept = 0;
        p->blendFrames = 0;
        p->nextBlendFrames = 0;
        p->queuedBlendFrames = 0;
        p->freezeFrame = 0;
    }
}

BOOL loadFielderActors(int charID) {
    do {
        if (highLevelSimulationFlag[3] == 0) {
            if (!MODEL_ANIM_READY) {
                break;
            }
            highLevelSimulationFlag[3] = 1;
        }
        if (highLevelSimulationFlag[3] == 1) {
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[charID * CHARACTER_FILE_COUNT + CHAR_FILE_CATCHER], (s32)hugeAnimStruct.animBanks[15], 0, 0);
            highLevelSimulationFlag[3] = 2;
        } else if (highLevelSimulationFlag[3] == 2 && MODEL_ANIM_READY) {
            ANIMGet(hugeAnimStruct.animBanks[15]);
            if (hugeAnimStruct.objectPtrs[1]->catcherBank == NULL) {
                hugeAnimStruct.objectPtrs[1]->catcherBank = hugeAnimStruct.animBanks[15];
            }
            return TRUE;
        }
    } while (0);
    highLevelSimulationFlag[0] = 0;
    return FALSE;
}

int loadAndAnimateCharacter(int charSlot, int objSlot) {
    if (highLevelSimulationFlag[2] == 0) {
        if (!MODEL_ANIM_READY) {
            return 0;
        }
        {
            ActorObjectTable* table = hugeAnimStruct.actorTables[1];
            int offset;
            Actor* actor = table->entries[4].actor;
            struct ANIMPipe* pipe = actor->boneArray[0]->animPipe;

            if (pipe != NULL && pipe->currentTrack != NULL) {
                int i;
                f32 threshold = 1.0f;

                for (i = 0, offset = 0; i < actor->totalBones; offset += sizeof(*actor->boneArray), i++) {
                    ACTSetBoneTrack(*(sBone**)((u8*)actor->boneArray + offset), NULL, 0.0f, actor->blendWeight < threshold);
                }
                table->entries[4].animPending = 0;
                table->entries[4].framePending = 0;
                table->entries[4].speedPending = 0;
                table->entries[4].blendTime = 0.0f;
            }
        }
        highLevelSimulationFlag[2] = 1;
    }

    if (highLevelSimulationFlag[2] == 1) {
        if (g_d_GameSettings.minigamesEnabled) {
            s32 idx;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
                idx = charSlot * CHARACTER_FILE_COUNT + CHAR_FILE_MINIGAME_BATTING;
            } else {
                idx = charSlot * CHARACTER_FILE_COUNT + CHAR_FILE_BATTING;
            }
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[idx], SLOT_ANIM_BANK(0, SLOT_BANK_BATTING), 0, 0);
        } else if (charSlot == hugeAnimStruct.loadSlots[1].index) {
            memcpy(hugeAnimStruct.animBanks[0], hugeAnimStruct.loadSlots[1].dest, hugeAnimStruct.loadSlots[1].size);
            goto attach;
        } else {
            s32 idx;
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
                idx = charSlot * CHARACTER_FILE_COUNT + CHAR_FILE_PRACTICE_BATTING;
            } else {
                idx = charSlot * CHARACTER_FILE_COUNT + CHAR_FILE_BATTING;
            }
            ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[idx], (s32)hugeAnimStruct.animBanks[0], 0, 0);
        }
        highLevelSimulationFlag[2] = 2;
    } else if (highLevelSimulationFlag[2] == 2 && MODEL_ANIM_READY) {
        if (g_d_GameSettings.minigamesEnabled) {
            ANIMGet((ANIMBank*)SLOT_ANIM_BANK(0, SLOT_BANK_BATTING));
            {
                CharacterModel* obj = hugeAnimStruct.objectPtrs[objSlot];
                if (obj->battingBank == NULL) {
                    obj->battingBank = (ANIMBank*)SLOT_ANIM_BANK(0, SLOT_BANK_BATTING);
                }
            }
        } else {
        attach: // a second copy of these lines does not match
            ANIMGet(hugeAnimStruct.animBanks[0]);
            {
                CharacterModel* obj = hugeAnimStruct.objectPtrs[objSlot];
                if (obj->battingBank == NULL) {
                    obj->battingBank = hugeAnimStruct.animBanks[0];
                }
            }
        }
        hugeAnimStruct._2D68 = (s16)charSlot;
        return 1;
    }

    highLevelSimulationFlag[0] = 0;
    return 0;
}

BOOL loadCharacterAnimation(int charID) {
    if (highLevelSimulationFlag[1] == 0) {
        if (!MODEL_ANIM_READY) {
            goto fail;
        }
        highLevelSimulationFlag[1] = 1;
    }
    if (highLevelSimulationFlag[1] == 1) {
        int file;

        if (g_d_GameSettings.minigamesEnabled || g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            file = charID * CHARACTER_FILE_COUNT + CHAR_FILE_MINIGAME_PITCHING;
        } else {
            file = charID * CHARACTER_FILE_COUNT + CHAR_FILE_PITCHING;
        }
        ARAMTransfer(&((MatchFileDescriptor*)characterFiles)[file], (s32)hugeAnimStruct.animBanks[14], 0, 0);
        highLevelSimulationFlag[1] = 2;
    } else if (highLevelSimulationFlag[1] == 2 && MODEL_ANIM_READY) {
        ANIMGet(hugeAnimStruct.animBanks[14]);
        if (hugeAnimStruct.objectPtrs[ACTOR_SLOT_PITCHER]->pitchingBank == NULL) {
            hugeAnimStruct.objectPtrs[ACTOR_SLOT_PITCHER]->pitchingBank = hugeAnimStruct.animBanks[14];
        }
        return TRUE;
    }
fail: // written out at the goto, this does not match
    highLevelSimulationFlag[0] = 0;
    return FALSE;
}

void setLightsForStadium(int stadium) {
    g_d_GameSettings.stadiumLightsRow = stadium;
    loadStadiumLights(stadium);
    setLightDirection(&sceneLights.lights[0]);
}

void setCustomLights(u8 (*lights)[10], int count) {
    int i;

    for (i = 0; i < count; i++) {
        unpackLightParams(lights[i], &sceneLights.lights[i]);
    }
    setLightDirection(&sceneLights.lights[0]);
}

void initStadiumLighting(void) {
    int stadium;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        stadium = g_d_GameSettings.StadiumID + 7;
    } else {
        stadium = g_d_GameSettings.StadiumID;
    }
    g_d_GameSettings.stadiumLightsRow = stadium;
    loadStadiumLights(stadium);
    setLightDirection(&sceneLights.lights[0]);
}

void initLightsFromStadiumParams(void) {
    StadiumLightInput* light = sceneLights.lights;

    applyStadiumLightParams();
    initStadiumLights(light);
}

void setupStadiumAndPropLights(void) {
    s32 i;

    setupStadiumLighting();

    if (hugeAnimStruct.actorTables[3] != NULL) {
        for (i = 0; i < hugeAnimStruct.actorTables[3]->count; i++) {
            storeActorDrawArgs(&hugeAnimStruct.actorTables[3]->entries[i], 4, hugeAnimStruct.lights[0],
                        hugeAnimStruct.lights[1], hugeAnimStruct.lights[2], hugeAnimStruct.lights[3]);
        }
    }
}

void setCharacterCastsShadow(int index, int enable) {
    CharacterModel* obj = hugeAnimStruct.objects[index];
    Actor* actor;

    if (obj == NULL) {
        return;
    }
    actor = hugeAnimStruct.actorTables[0]->entries[obj->actorSlot].actor;
    if (enable != 0) {
        actor->drawFlags |= ACT_DRAW_CASTS_SHADOW;
    } else {
        actor->drawFlags &= (u8)~ACT_DRAW_CASTS_SHADOW;
    }
}

void applyUniformScaleToObject(f32 scale, int model) {
    CTRLSetScale(&hugeAnimStruct.actorTables[2]->entries[model].control, scale, scale, scale);
}

void applyNonUniformScaleToObject(f32 x, f32 y, f32 z, int model) {
    CTRLSetScale(&hugeAnimStruct.actorTables[2]->entries[model].control, x, y, z);
}

void baseballCTRLSetScale(f32 x, f32 y, f32 z, int model) {
    CTRLSetScale(&hugeAnimStruct.actorTables[1]->entries[model].control, x, y, z);
}

void setHandModelAttached(s32 playerIdx, s32 slot, BOOL attach) {
    HandItemSet* owner;
    CharacterModel* obj = ((CharacterModel*)hugeAnimStruct.objects[playerIdx]);
    s32 boneID;
    Actor* actor;
    sBone* bone;
    Actor* src;
    s32 i;

    boneID = getHandBone(playerIdx, slot);
    if (boneID == NO_BONE) {
        return;
    }

    i = 0;
    do {
        actor = (&obj->actor)[i];
        if (!attach) {
            if (actor != NULL && (bone = actor->boneArray[boneID]) != NULL) {
                bone->dispObj = NULL;
            }
        } else if (handItemFileBase[obj->charId] >= 0) {
            owner = obj->handItems;
            if (owner != NULL) {
                bone = actor->boneArray[boneID];
                if (slot & 1) {
                    src = hugeAnimStruct.modelEntries[owner->blocks[1].slot].actor;
                } else {
                    src = hugeAnimStruct.modelEntries[owner->blocks[0].slot].actor;
                }
                if (src == NULL) {
                    return;
                }
                copyLastDispObj(bone, src);
                return;
            }
        }
    } while (i-- != 0);
}

static inline void applyModelEffects(CharacterModel* obj, ActorObjectEntry* entry) {
    HandItemSet* current;
    StadiumModel* modelEntry;
    HandItemSet* owner;

    if (obj->handPose != NULL) {
        applyMorphTrack(entry, obj->handPose->effect.file, &obj->handPose->effect.ctl, -1);
    }
    owner = obj->handItems;
    if (owner != NULL && owner->blocks[0].effect.header != NULL && owner->blocks[1].effect.header != NULL &&
        owner->ready != 0) {
        s16 anim = obj->animId;

        if (anim >= CHARACTER_ANIM_HOME_RUN_LAP && anim <= CHARACTER_ANIM_HOME_RUN_END && obj->battingStance == 0) {
            modelEntry = (StadiumModel*)&hugeAnimStruct.modelEntries[owner->blocks[0].slot].actor;
            applyMorphTrack(modelEntry, owner->blocks[0].effect.file, &owner->blocks[1].effect.ctl,
                        getHandMorphTarget(obj, 0));

            /* The second file still comes from the original owner. */
            current = obj->handItems;
            modelEntry = (StadiumModel*)&hugeAnimStruct.modelEntries[current->blocks[1].slot].actor;
            applyMorphTrack(modelEntry, owner->blocks[1].effect.file, &current->blocks[0].effect.ctl,
                        getHandMorphTarget(obj, 1));
        } else {
            modelEntry = (StadiumModel*)&hugeAnimStruct.modelEntries[owner->blocks[0].slot].actor;
            applyMorphTrack(modelEntry, owner->blocks[0].effect.file, &owner->blocks[0].effect.ctl,
                        getHandMorphTarget(obj, 1));
            owner = obj->handItems;
            modelEntry = (StadiumModel*)&hugeAnimStruct.modelEntries[owner->blocks[1].slot].actor;
            applyMorphTrack(modelEntry, owner->blocks[1].effect.file, &owner->blocks[1].effect.ctl,
                        getHandMorphTarget(obj, 0));
        }
    }
}

static inline void updateModelControl(CharacterModel* obj) {
    f32 scale;
    MorphTrackState* secondControl;
    MorphTrackState* firstControl;
    MorphTrackState* effectControl;
    ActorObjectEntry* entry;

    entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
    if (obj->handPose != NULL) {
        effectControl = &obj->handPose->effect.ctl;
    } else {
        effectControl = NULL;
    }
    if (obj->handItems != NULL) {
        firstControl = &obj->handItems->blocks[0].effect.ctl;
        secondControl = &obj->handItems->blocks[1].effect.ctl;
    } else {
        firstControl = NULL;
        secondControl = NULL;
    }

    entry->applyControl = obj->drawMode;
    CTRLSetRotation(&entry->control, RAD2DEG * obj->rotation.x, RAD2DEG * obj->rotation.y,
                    RAD2DEG * obj->rotation.z);
    scale = charSizeMultipliers[obj->charId][hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_OFF_CENTER];
    CTRLSetScale(&entry->control, scale, scale, scale);
    if (highLevelSimulationFlag[0] != 0) {
        entry->speed = 0.0f;
        entry->speedPending = TRUE;
        if (effectControl != NULL) {
            effectControl->active = FALSE;
        }
        if (firstControl != NULL) {
            firstControl->active = FALSE;
        }
        if (secondControl != NULL) {
            secondControl->active = FALSE;
        }
    } else if (obj->freezeFrame != 0) {
        entry->speed = 0.0f;
        entry->speedPending = TRUE;
        obj->freezeFrame = 0;
        if (effectControl != NULL) {
            effectControl->active = FALSE;
        }
        if (firstControl != NULL) {
            firstControl->active = FALSE;
        }
        if (secondControl != NULL) {
            secondControl->active = FALSE;
        }
    } else {
        entry->speed = obj->speed;
        entry->speedPending = TRUE;
        if (effectControl != NULL) {
            effectControl->speed = obj->speed;
        }
        if (firstControl != NULL) {
            firstControl->speed = obj->speed;
        }
        if (secondControl != NULL) {
            secondControl->speed = obj->speed;
        }
        if (effectControl != NULL) {
            effectControl->active = TRUE;
        }
        if (firstControl != NULL) {
            firstControl->active = TRUE;
        }
        if (secondControl != NULL) {
            secondControl->active = TRUE;
        }
    }

}

void updateModelAnimations(void) {
    u32 changedMask;
    CharacterModel* obj;
    s32 i;
    Actor* actor;
    Vec point;
    Vec transformed;
    Mtx mtx;
    PMEffect* item;

    if (hugeAnimStruct.drawMode != HUGE_ANIM_DRAW_OFF && hugeAnimStruct.modelsReady != 0) {
        if (g_System.animationsFrozen != 0) {
            highLevelSimulationFlag[0] = 1;
        }
        advanceCharacterAnimations(&changedMask);
        updateSpecialCharacterParts();

        for (i = 0; i < hugeAnimStruct.actorTables[0]->count; i++) {
            hugeAnimStruct.actorTables[0]->entries[i].applyControl = 0;
        }

        for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
            HandItemSet* owner;
            CharacterModel* model = hugeAnimStruct.objectPtrs[i];

            if (model == NULL) {
                continue;
            }
            updateModelControl(model);
            if (model->animFrame != 0) {
                if (model->handPose != NULL) {
                    advanceMorphTrack(&model->handPose->effect.ctl);
                }
                owner = model->handItems;
                if (owner != NULL && owner->blocks[0].effect.header != NULL && owner->blocks[1].effect.header != NULL &&
                    owner->ready != 0) {
                    advanceMorphTrack(&owner->blocks[0].effect.ctl);
                    advanceMorphTrack(&model->handItems->blocks[1].effect.ctl);
                }
            }
        }

        updateCharacterActors(hugeAnimStruct.actorTables[0]);

        for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
            ActorObjectEntry* entry;

            obj = hugeAnimStruct.objectPtrs[i];

            if (obj == NULL) {
                continue;
            }
            if (obj->drawMode == DRAW_MODE_HIDDEN) {
                continue;
            }
            entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
            actor = entry->actor;
            if ((actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_ON_SCREEN)) == 0) {
                continue;
            }
            if (actor != NULL) {
                point.x = point.y = point.z = 0.0f;
                ACTGetBoneMtx(actor, actor->boundsBone, mtx);
                PSMTXTransApply(mtx, mtx, obj->pos.x, obj->pos.y, obj->pos.z);
                PSMTXMultVec(mtx, &point, &point);
                transformed = point;
                addShadowBoundsPoint(transformed);
            }
            applyModelEffects(obj, entry);
        }

        if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_CHARACTERS) {
            highLevelSimulationFlag[0] = 0;
            return;
        }
        highLevelSimulationFlag[0] = 0;
        if (hugeAnimStruct.ballModels != 0) {
            if (PROP_EFFECTS[5].visible != 0) {
                advanceMorphTrack(PROP_MORPH_MEMBER(0, ctl));
                applyMorphTrack(&hugeAnimStruct.actorTables[1]->entries[5], PROP_MORPH(0)->file, PROP_MORPH_MEMBER(0, ctl), -1);
            }
            if (PROP_EFFECTS[6].visible != 0) {
                advanceMorphTrack(PROP_MORPH_MEMBER(1, ctl));
                applyMorphTrack(&hugeAnimStruct.actorTables[1]->entries[6], PROP_MORPH(1)->file, PROP_MORPH_MEMBER(1, ctl), -1);
            }
            for (i = 0; i < 25; i++) {
                item = &PROP_EFFECTS[i];
                if (i == 4) {
                    item->visible = 0;
                    hugeAnimStruct.actorTables[1]->entries[i].applyControl = item->visible;
                }
                hugeAnimStruct.actorTables[1]->entries[i].applyControl = item->visible & 1;
                if (item->visible != 0) {
                    CTRLSetTranslation(&hugeAnimStruct.actorTables[1]->entries[i].control, item->pos.x, item->pos.y,
                                       item->pos.z);
                    CTRLSetRotation(&hugeAnimStruct.actorTables[1]->entries[i].control, RAD2DEG * item->rot.x,
                                    RAD2DEG * item->rot.y, RAD2DEG * item->rot.z);
                }
            }
            updateActorObjectTable(hugeAnimStruct.actorTables[1], getDrawCamera(0)->view);
        }
        if (hugeAnimStruct.actorCount != 0) {
            for (i = 0; i < hugeAnimStruct.actorCount; i++) {
                item = &((PMEffect*)hugeAnimStruct.actorEntries)[i];
                hugeAnimStruct.actorTables[2]->entries[i].applyControl = item->visible & 1;
                if (item->visible != 0) {
                    CTRLSetTranslation(&hugeAnimStruct.actorTables[2]->entries[i].control, item->pos.x, item->pos.y,
                                       item->pos.z);
                    CTRLSetRotation(&hugeAnimStruct.actorTables[2]->entries[i].control, RAD2DEG * item->rot.x,
                                    RAD2DEG * item->rot.y, RAD2DEG * item->rot.z);
                }
            }
            updateActorObjectTable(hugeAnimStruct.actorTables[2], getDrawCamera(0)->view);
        }
        if (hugeAnimStruct.hookA != NULL) {
            hugeAnimStruct.hookA(getDrawCamera(0)->view);
            hugeAnimStruct.hookA = NULL;
        }
    }
}

void updateCharacterActors(ActorObjectTable* table) {
    Mtx trans;
    ActorObjectEntry* entry;
    u16 i;
    s32 viewIndex;
    s32 shift;
    MtxPtr view;
    u16 mode;
    CharacterModel* obj;
    Actor* actor;
    u8 mask;

    for (i = 0; i < table->count; i++) {
        obj = hugeAnimStruct.objectPtrs[i];
        if (obj != NULL && obj->drawMode != DRAW_MODE_HIDDEN) {
            entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
            if (entry->actor != NULL) {
                if (entry->animPending != 0) {
                    ACTSetAnimation(entry->actor, entry->anim, NULL, entry->seqNum, 0.0f, entry->blendTime);
                }
                if (entry->framePending != 0) {
                    setActorAnimFrame(entry->actor, entry->frame);
                }
                if (entry->speedPending != 0) {
                    ACTSetSpeed(entry->actor, entry->speed);
                }
                if (entry->loopAnim & LOOP_ANIM_APPLY) {
                    ACTSetLoop(entry->actor, (u8)(entry->loopAnim & LOOP_ANIM_LOOP));
                }
                ACTSetMirrorBoneMap(entry->actor, entry->mirrorBones);
                if (entry->applyControl != 0) {
                    applyActorControl(entry);
                }
                for (mode = 0; mode < getScissorMode(); mode++) {
                    viewIndex = mode;
                    view = getDrawCamera(viewIndex)->view;
                    shift = mode * 3;
                    mask = ~(ACT_DRAW_VISIBILITY_MASK << shift);
                    if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_OFF_CENTER) {
                        entry->actor->drawFlags = ACT_DRAW_ON_SCREEN;
                    } else {
                        PSMTXTrans(trans, obj->pos.x, obj->pos.y, obj->pos.z);
                        PSMTXConcat(view, trans, trans);
                        actor = entry->actor;
                        actor->drawFlags = (actor->drawFlags & mask) |
                                       ((u8)ACTGetVisibility(viewIndex, actor, trans) << shift);
                    }
                }
                entry->animPending = 0;
                entry->framePending = 0;
                entry->speedPending = 0;
                entry->loopAnim &= LOOP_ANIM_LOOP;
            }
        }
    }
}

void renderActorInView(Actor* actor, int group, MtxPtr camera, u8 numLights, ...) {
    va_list list;
    sBone* bone;

    if (actor->drawFlags & (ACT_DRAW_ON_SCREEN << (group * 3))) {
        if (actor->skinObject != NULL) {
            GXInvalidateVtxCache();
            va_start(list, numLights);
            if (actor->skHeader != NULL) {
                DOVARender(actor->skinObject, camera, numLights, &list);
            } else {
                DOVARenderSkin(actor->skinObject, camera, actor->skinMtxArray, actor->skinInvTransposeMtxArray, numLights, &list);
            }
            va_end(list);
        }

        for (bone = (sBone*)actor->drawPriorityList.Head; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
            if (bone->dispObj != NULL) {
                DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            }
            va_start(list, numLights);
            DOVARender(bone->dispObj, camera, numLights, &list);
            va_end(list);
        }
    }
}

void drawActorEntryInView(ActorObjectEntry* entry, int group, MtxPtr camera) {
    drawActorEntry(entry, group, camera);
}

void drawCharacterActors(ActorObjectTable* table, int group, MtxPtr camera) {
    ActorObjectEntry* entry;
    CharacterModel* obj;
    u16 i;
    u8 alpha = 0xFF;
    GXColor ambient = inputParams[g_d_GameSettings.stadiumLightsRow].ambient;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    for (i = 0; i < table->count; i++) {
        Mtx trans;

        obj = hugeAnimStruct.objects[i];
        if (obj == NULL) {
            continue;
        }
        if (obj->drawMode == DRAW_MODE_NOT_DRAWN) {
            continue;
        }
        entry = &hugeAnimStruct.actorTables[0]->entries[obj->actorSlot];
        if (entry->actor == NULL) {
            continue;
        }
        if (entry->applyControl == 0) {
            continue;
        }
        if (alpha != obj->alpha) {
            alpha = obj->alpha;
            if (0xFF - alpha != 0) {
                ambient.a = alpha;
                if (alpha == 0) {
                    continue;
                }
                LITSetAmbientOverride(1, ambient);
            } else {
                LITSetAmbientOverride(1, inputParams[g_d_GameSettings.stadiumLightsRow].ambient);
            }
        }
        PSMTXTrans(trans, obj->pos.x, obj->pos.y, obj->pos.z);
        PSMTXConcat(camera, trans, trans);
        DOSetTevSetupCallback((DOTevSetupCallback)obj->tevCallback);
        drawingActorObject = (u32)obj;
        drawActorEntryInView(entry, group, trans);
    }
    DOClearTevSetupCallback();
}

void setStadiumDrawHook(void (*func)(Mtx view, int flag, u32 pass)) {
    stadiumDrawHooks[drawBufferIndex] = func;
}

void clearStadiumDrawHooks(void) {
    stadiumDrawHooks[0] = NULL;
    stadiumDrawHooks[1] = NULL;
}

void drawActorsOffCenter(void) {
    ActorObjectEntry* entry;
    s32 i;
    Mtx44 proj;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    for (i = 0; i < hugeAnimStruct.actorTables[0]->count; i++) {
        CharacterModel* obj = hugeAnimStruct.objects[i];
        f32 x;
        f32 y;

        if (obj == NULL) {
            continue;
        }
        entry = &hugeAnimStruct.actorTables[0]->entries[i];
        if (entry->actor == NULL) {
            continue;
        }
        if (entry->applyControl == 0) {
            continue;
        }
        x = obj->pos.x / 1280.0f;
        y = obj->pos.y / 1280.0f;
        C_MTXFrustum(proj, -0.175f + y, 0.175f + y, 0.25f + x, -0.25f + x, 1.0f, 512.0f);
#if VERSION >= VERSION_EU
        C_MTXFrustum(proj, -FRUSTUM_HALF_HEIGHT + y, FRUSTUM_HALF_HEIGHT + y, 0.25f + x, -0.25f + x, 1.0f, 512.0f);
#endif
        GXSetProjection(proj, GX_PERSPECTIVE);
        drawActorEntry(entry, 0, getDrawCamera(0)->view);
    }
}

static inline void applyStadiumLights(void) {
    s32 i;
    StadiumLightInput* light;
    Vec dir;

    light = sceneLights.lights;
    if (hugeAnimStruct.stadiumLightsActive != 0) {
        LITSetAmbientOverride(inputParams[g_d_GameSettings.stadiumLightsRow].ambient.a != 0, inputParams[g_d_GameSettings.stadiumLightsRow].ambient);
        for (i = 0; i < 4; i++) {
            LITInitAttn(hugeAnimStruct.lights[i], 1.0f, 0.0f, 0.0f, 1.0f,
                        0.0f, 0.0f);
            LITInitPos(hugeAnimStruct.lights[i], light[i].pos.x, light[i].pos.y, light[i].pos.z);
            LITInitColor(hugeAnimStruct.lights[i], light[i].color);
            dir.x = light[i].pos.x;
            dir.y = light[i].pos.y;
            dir.z = light[i].pos.z;
            PSVECNormalize(&dir, &dir);
            LITInitDir(hugeAnimStruct.lights[i], dir.x, dir.y, dir.z);
            LITXForm(hugeAnimStruct.lights[i], getDrawCamera(0)->view);
        }
    }
}

void drawScene3D(void) {
    int mode;
    ActorObjectEntry* overlay;

    GXSetCurrentGXThread();
    if (hugeAnimStruct.drawMode != HUGE_ANIM_DRAW_OFF) {
        applyStadiumLights();
        mode = getScissorMode() - 1;
        do {
            setScissorAndProjection(mode);
            if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_OBJECTS) {
                RUN_STADIUM_HOOK(mode, 0);
                RUN_AND_CLEAR_STADIUM_HOOK(mode);
                if (hugeAnimStruct.actorCount != 0) {
                    DRAW_OVERLAY_TABLE(overlay);
                }
                if (hugeAnimStruct.stadiumVisible != 0) {
                    setParticleViewMtx(getDrawCamera(getCurrentDrawView())->view);
                    updateAndDrawParticles();
                }
            } else if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_OFF_CENTER) {
                drawActorsOffCenter();
            } else if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_CHARACTERS) {
#if VERSION >= VERSION_JP // the demos don't set where the depth is compared
                GXSetZCompLoc(GX_FALSE);
#endif
                drawCharacterActors(hugeAnimStruct.actorTables[0], mode, getDrawCamera(mode)->view);
            } else if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_CHARACTERS_OVERLAY) {
                drawCharacterActors(hugeAnimStruct.actorTables[0], mode, getDrawCamera(mode)->view);
                if (hugeAnimStruct.actorCount != 0) {
                    DRAW_OVERLAY_TABLE(overlay);
                }
                setParticleViewMtx(getDrawCamera(getCurrentDrawView())->view);
                updateAndDrawParticles();
            } else if (hugeAnimStruct.drawMode != HUGE_ANIM_DRAW_OFF) {
                RUN_STADIUM_HOOK(mode, 0);
                if (hugeAnimStruct.modelsReady != 0) {
                    drawCharacterActors(hugeAnimStruct.actorTables[0], mode, getDrawCamera(mode)->view);
                    drawActorObjectTable(hugeAnimStruct.actorTables[1], getDrawCamera(mode)->view);
                    if (hugeAnimStruct.actorCount != 0) {
                        DRAW_OVERLAY_TABLE(overlay);
                    }
                    if (hugeAnimStruct.hookB != NULL) {
                        hugeAnimStruct.hookB(getDrawCamera(mode)->view);
                        hugeAnimStruct.hookB = NULL;
                    }
                }
                RUN_AND_CLEAR_STADIUM_HOOK(mode);
                if (hugeAnimStruct.stadiumVisible != 0) {
                    setParticleViewMtx(getDrawCamera(getCurrentDrawView())->view);
                    updateAndDrawParticles();
                }
            }
        } while (mode-- != 0);
        GXSetScissor(0, 0, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT);
    } else {
        if (hugeAnimStruct.stadiumLoaded != 0 && hugeAnimStruct.stadiumVisible != 0) {
            RUN_STADIUM_HOOK(0, 0);
            if (STADIUM_HOOK() != NULL) {
                STADIUM_HOOK()(getDrawCamera(0)->view, 1, 1);
                STADIUM_HOOK() = NULL;
            }
        }
        setParticleViewMtx(getDrawCamera(getCurrentDrawView())->view);
        updateAndDrawParticles();
    }
}

void applyCharacterActorControls(void) {
    if (hugeAnimStruct.drawMode != HUGE_ANIM_DRAW_OFF && hugeAnimStruct.drawMode != HUGE_ANIM_DRAW_OBJECTS) {
        applyActorControls(hugeAnimStruct.actorTables[0]);
    }
}

void resetGameStadiumStateOnExit(void) {
    s32 i;
    s32 j;

    hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
    hugeAnimStruct.stadiumFileHeader = 0;
    hugeAnimStruct.stadiumObjectLoading = 0;
    for (i = 0; i < 0x15; i++) {
        hugeAnimStruct._000C[i] = 0;
    }

    for (i = 0; i < 5; i++) {
        hugeAnimStruct.actorTables[i] = 0;
    }
    for (i = 0; i < STADIUM_POOL_COUNT; i++) {
        hugeAnimStruct.poolObjects[i].active = 0;
        hugeAnimStruct.objects[i] = NULL;
    }

    for (i = 0; i < 3; i++) {
        hugeAnimStruct.words2C84[i] = 0;
    }

    for (i = 0; i < 16; i++) {
        hugeAnimStruct.words2C84[10 + i] = 0;
        for (j = 0; j < 4; j++) {
            *(s32*)(HA((u32)(i * 4)) + j * 0x14 + OFFSET_OF(HugeAnimStruct, slotAnimBanks)) = 0; // slotAnimBanks[j][i], if it were declared [4][5]
        }
    }

    for (i = 0; i < STADIUM_POOL_COUNT; i++) {
        hugeAnimStruct.slotOwner[i] = -1;
    }

    for (i = 0; i < 4; i++) {
        ((s32*)&hugeAnimStruct.ballModels)[i] = 0;
    }

    hugeAnimStruct.modelsReady = 0;
    hugeAnimStruct.stadiumLightsActive = 0;
    hugeAnimStruct.extraShadowCallback = 0;
    hugeAnimStruct.shadowMapOn = 0;
    hugeAnimStruct.shadowsOn = 0;
    DrawShadows(0);
}

void resetAnimObjects(void) {
    int i;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        CharacterModel* obj = &hugeAnimStruct.poolObjects[i];

        obj->active = 0;
        obj->drawMode = DRAW_MODE_HIDDEN;
        obj->speed = ANIMATION_STEP;
        obj->prevAnimId = 0;
        obj->animId = 0;
        obj->nextAnimId = 0;
        obj->framesInAnim = 0;
        obj->nextStart = ANIM_START_NOW;
        obj->rootMotionKept = 0;
        obj->_273 = 0;
        obj->isHoldingBall = 0;
        obj->isBatter = 0;
        obj->tevCallback = 0;
        obj->pos.x = 0.0f;
        obj->pos.y = 0.0f;
        obj->pos.z = 0.0f;
        obj->rotation.x = 0.0f;
        obj->rotation.y = 0.0f;
        obj->rotation.z = 0.0f;
#if VERSION >= VERSION_JP // the demos have no forced frame
        obj->forcedAnimFrame = -1;
#endif
    }
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        if (hugeAnimStruct.objects[i] != NULL) {
            hugeAnimStruct.objectPtrs[i]->active = 1;
        }
    }
    for (i = 0; i < BALL_MODEL_COUNT; i++) {
        ((PMEffect*)hugeAnimStruct.ballModels)[i].visible = FALSE;
        ((PMEffect*)hugeAnimStruct.ballModels)[i].pos.x = 0.0f;
        ((PMEffect*)hugeAnimStruct.ballModels)[i].pos.y = 0.0f;
        ((PMEffect*)hugeAnimStruct.ballModels)[i].pos.z = 0.0f;
        ((PMEffect*)hugeAnimStruct.ballModels)[i].rot.x = 0.0f;
        ((PMEffect*)hugeAnimStruct.ballModels)[i].rot.y = 0.0f;
        ((PMEffect*)hugeAnimStruct.ballModels)[i].rot.z = 0.0f;
    }
    hugeAnimStruct.actorCount = 0;
}

void initToyFieldCoins(void) {
    enum { MODEL_COUNT = 1, EFFECT_COUNT = 30 };
    u32* archive;
    void* data;
    void* geo;
    void* tex;
    int i;
    s32 count;

    count = hugeAnimStruct.actorCount = EFFECT_COUNT;

    archive = hugeAnimStruct.archive;
    hugeAnimStruct.sources[0].layout = (u8*)archive + archive[0];
    hugeAnimStruct.sources[0].geometry = (u8*)archive + archive[1];
    hugeAnimStruct.sources[0].texture = (u8*)archive + archive[2];

    for (i = 0; i < MODEL_COUNT; i++) {
        data = hugeAnimStruct.sources[i].layout;
        geo = hugeAnimStruct.sources[i].geometry;
        tex = hugeAnimStruct.sources[i].texture;

        LoadActorLayout(data);
        convertGeometryAndSknHeader(geo, 0);
        haveActLayoutPointToGeoHeader(data, geo);
        convertTextureHeader(tex);
        UpdateTexturePalettePointers(geo, tex);
    }

    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(count);

    for (i = 0; i < EFFECT_COUNT; i++) {
        initActorObjectEntry(hugeAnimStruct.actorTables[2], i, i, hugeAnimStruct.sources[0].layout, 0, 0);
        storeActorDrawArgs(&hugeAnimStruct.actorTables[2]->entries[i], 4, hugeAnimStruct.lights[0], hugeAnimStruct.lights[1],
                           hugeAnimStruct.lights[2], hugeAnimStruct.lights[3]);
        CTRLSetTranslation(&hugeAnimStruct.actorTables[2]->entries[i].control, 0.0f, 0.0f, 0.0f);
        CTRLSetRotation(&hugeAnimStruct.actorTables[2]->entries[i].control, 0.0f, 0.0f, 0.0f);
    }

    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, count * sizeof(PMEffect));
    for (i = 0; i < count; i++) {
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].pos.x = 0.0f;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].pos.y = 0.0f;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].pos.z = 0.0f;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].rot.x = 0.0f;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].rot.y = 0.0f;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].rot.z = 0.0f;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].visible = FALSE;
        ((PMEffect*)hugeAnimStruct.actorEntries)[i].update = NULL;
    }
}

static inline void setEntrySequence(ActorObjectEntry* entry, void* anim, int seq, f32 blend) {
    entry->anim = anim;
    entry->seqNum = seq;
    entry->frame = 0.0f;
    entry->animPending = TRUE;
    entry->speedPending = entry->framePending = (anim != NULL);
    entry->blendTime = blend;
}

void initBallModels(void) {
    void* geo;
    void* tex;
    u8 set;
    s32 i;
    void* layout;
    s32 idx;
    f32 zero;

    for (i = 0; i < BALL_MODEL_ARCHIVE_MODEL_COUNT; i++) {
        layout = ((BallModelArchive*)hugeAnimStruct.actLayout)->models[i].layout;
        geo = ((BallModelArchive*)hugeAnimStruct.actLayout)->models[i].geometry;
        tex = ((BallModelArchive*)hugeAnimStruct.actLayout)->models[i].texture;
        LoadActorLayout(layout);
        convertGeometryAndSknHeader(geo, NULL);
        haveActLayoutPointToGeoHeader(layout, geo);
        if (i == 11) {
            tex = ((BallModelArchive*)hugeAnimStruct.actLayout)->models[10].texture;
        } else {
            convertTextureHeader(tex);
        }
        UpdateTexturePalettePointers(geo, tex);
    }
    ANIMGet(((BallModelArchive*)hugeAnimStruct.actLayout)->animBank);
    relocateMorphFile(((BallModelArchive*)hugeAnimStruct.actLayout)->morphs[0].file);
    PROP_MORPH(0)->header = ((BallModelArchive*)hugeAnimStruct.actLayout)->morphs[0].header;
    bindMorphFile(((BallModelArchive*)hugeAnimStruct.actLayout)->morphs[0].file, PROP_MORPH(0));
    selectMorphTrack(PROP_MORPH(0), 0, 0);
    relocateMorphFile(((BallModelArchive*)hugeAnimStruct.actLayout)->morphs[1].file);
    PROP_MORPH(1)->header = ((BallModelArchive*)hugeAnimStruct.actLayout)->morphs[1].header;
    bindMorphFile(((BallModelArchive*)hugeAnimStruct.actLayout)->morphs[1].file, PROP_MORPH(1));
    selectMorphTrack(PROP_MORPH(1), 0, 0);

    hugeAnimStruct.actorTables[1] = ActorObjectInitTable(BALL_MODEL_COUNT);
    for (i = 0; i < BALL_MODEL_COUNT; i++) {
        ActorObjectEntry* entry;

        idx = (set = ballModelFileSets[i]) * 3;
        layout = (void*)((u32*)hugeAnimStruct.actLayout)[idx];
        if (set < 16) {
            initActorObjectEntry(hugeAnimStruct.actorTables[1], (u16)i, (u16)i, layout, 0, 0);
        } else {
            initActorObjectEntry(hugeAnimStruct.actorTables[1], (u16)i, (u16)i, layout, (u32)((BallModelArchive*)hugeAnimStruct.actLayout)->animBank, 0);
            entry = &hugeAnimStruct.actorTables[1]->entries[i];
            setEntrySequence(entry, entry->anim, 0, 0.0f);
            ACTSetAnimation(entry->actor, entry->anim, NULL, entry->seqNum, 0.0f, entry->blendTime);
            ACTSetLoop(entry->actor, 0);
        }
        set = ballModelFileSets[i];
        if (set == 0 || set == 4 || (u8)(set - 7) <= 3 || (u8)(set - 12) <= 6 || set == 0x13) {
            storeActorDrawArgs(&hugeAnimStruct.actorTables[1]->entries[i], 4, (u32)hugeAnimStruct.lights[0], (u32)hugeAnimStruct.lights[1], (u32)hugeAnimStruct.lights[2],
                        (u32)hugeAnimStruct.lights[3]);
        } else {
            storeActorDrawArgs(&hugeAnimStruct.actorTables[1]->entries[i], 0, 0, 0, 0);
        }
        CTRLSetTranslation(&hugeAnimStruct.actorTables[1]->entries[i].control, 0.0f, 0.0f,
                           0.0f);
        CTRLSetRotation(&hugeAnimStruct.actorTables[1]->entries[i].control, 0.0f, 0.0f,
                        0.0f);
        if (i == 5) {
            bindMorphTracksToActor(*(void**)PROP_MORPH_MEMBER(0, file), &hugeAnimStruct.actorTables[1]->entries[i]);
        } else if (i == 6) {
            bindMorphTracksToActor(*(void**)PROP_MORPH_MEMBER(1, file), &hugeAnimStruct.actorTables[1]->entries[i]);
        }
    }

    hugeAnimStruct.ballModels = _OSAllocFromHeap(0x20, BALL_MODEL_COUNT * 0x28);
    zero = 0.0f;
    for (i = 0; i < BALL_MODEL_COUNT; i++) {
        PROP_EFFECTS[i].pos.x = zero;
        PROP_EFFECTS[i].pos.y = zero;
        PROP_EFFECTS[i].pos.z = zero;
        PROP_EFFECTS[i].rot.x = zero;
        PROP_EFFECTS[i].rot.y = zero;
        PROP_EFFECTS[i].rot.z = zero;
        PROP_EFFECTS[i].visible = FALSE;
        PROP_EFFECTS[i].update = NULL;
    }
}

void initMirrorBoneMap(MirrorBoneOwner* owner) {
    s32 i;
    u16(*pairs)[2];

    for (i = 0; i < SHORT_TABLE_COUNT; i++) {
        owner->order[i] = i;
    }

    swapMirrorPairsNonEmpty(owner, mirrorBonePairs);

    switch (owner->charId) {
    case CHAR_ID_PARATROOPA_RED:
    case CHAR_ID_PARATROOPA_GREEN:
        pairs = paratroopaMirrorPairs;
        break;
    case CHAR_ID_PARAGOOMBA:
        pairs = paragoombaMirrorPairs;
        break;
    case CHAR_ID_BIRDO:
        pairs = birdoMirrorPairs;
        break;
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_SHYGUY_BLACK:
        pairs = shyGuyMirrorPairs;
        break;
    default:
        pairs = NULL;
        break;
    }

    if (pairs != NULL) {
        swapMirrorPairs(owner, pairs);
    }
}

void setCharacterLight(ActorObjectEntry* entry) {
    if ((void*)entry->drawArgs[0] != NULL) {
        setLITLightPtr((void*)entry->drawArgs[0]);
    }
}

