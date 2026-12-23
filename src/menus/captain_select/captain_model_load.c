#include "menus/captain_select/captain_model_load.h"
#include "main/challenge/unlocks.h"
#include "menus/captain_select/captain_select.h"
#include "menus/system/yd_step.h"
#include "menus/character_select/menu_cursors.h"
#define REP_HEADER_DATA_FN getRepHeaderData_captainModelLoad
#include "header_rep_data.h"
#include "menus/system/debug_menu_text.h"
#include "game/math/vectors.h"
#include "main/frontend/character_select.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "menus/system/menu_screen.h"
#define SQRT2_LINKAGE static
#include "main/system/scene_task_list.h"
#include "main/model/actor_object.h"
#include "main/file/dvd_cancel.h"
#include "main/system/memory_stack.h"
#include "main/model/morph_tracks.h"
#include "main/model/model.h"
#include "main/model/actor_array.h"
#include "main/model/actor_draw_table.h"
#include "main/graphics/texture_header.h"
#include "main/model/objinit.h"
#include "C3/skinning.h"
#include "main/file/dvdsys.h"
#include "C3/actor.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "C3/control.h"
#include "C3/anim.h"
#include "C3/geoPalette/geoPalette.h"
#include "C3/geoPalette/DisplayObject.h"
#include "Dolphin/mtx.h"
#include "Dolphin/GX/GXPixel.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/stl.h"
#include "menus/character_select/css_work.h"
#include "menus/captain_select/captain_state.h"
#include "main/file/character_files.h"
#include "main/frontend/game_set_up_step.h"
#include "main/model/bone_callbacks.h"
#include "main/model/hand_items.h"
#include "static/menu_control.h"


#define CAP_MODEL_COUNT 13
#define BONE_SLOT_NONE 0xFFFF

typedef struct {
    /* 0x00 */ u32 _00;
    /* 0x04 */ u32 sizeFlags; // low 28 bits: size of the file
    /* 0x08 */ u32 _08;
    /* 0x0C */ u32 _0C;
} ModelFileEntry; // size: 0x10

/* Scene state of the load-screen tasks; shares the DrawingSceneStruct header. */
typedef struct {
    /* 0x00 */ u8 _00[0x10];
    /* 0x10 */ s16 _10;
    /* 0x12 */ u8 _12[2];
    /* 0x14 */ CharacterModel *slot;
    /* 0x18 */ E(s8, CHAR_ID) charIDs[CAP_PORT_COUNT];
    /* 0x1C */ u8 stage;
    /* 0x1D */ u8 step;
    /* 0x1E */ u8 index;
    /* 0x1F */ u8 _1F;
    /* 0x20 */ u8 showOnLoad;
    /* 0x21 */ u8 loadStep;
} CapLoadTask;

// CapLoadTask.stage in captainSelectLoad_drawTask
enum {
    CAP_LOAD_STAGE_SETUP,
    CAP_LOAD_STAGE_START_INITIAL_LOADS,
    CAP_LOAD_STAGE_UPDATE,
};

// CapLoadTask.step in captainSelectLoad_loadInitialModelsTask and captainSelectLoad_loadQueuedModelsTask
enum {
    CAP_LOAD_STEP_PREPARE,
    CAP_LOAD_STEP_TRANSFER,
};

// CapLoadTask.loadStep in captainSelectLoad_transferModel
enum {
    CAP_TRANSFER_STEP_START,
    CAP_TRANSFER_STEP_REQUEST_ARAM,
    CAP_TRANSFER_STEP_WAIT_DISK,
};

// mode in captainSelectLoad_loadQueuedModelsTask (Static_Stats_Tables.captainModelSource)
enum {
    CAP_LOAD_SOURCE_CAPTAIN,
    // Ports 0 and 1 load from inMemRoster; ports 2 and 3 load from menuCursors.captain.
    CAP_LOAD_SOURCE_ROSTER,
};

#define HUGE_ANIM_OBJECT_T CharacterModel
#define HUGE_ANIM_RECORD_T HandItemSet
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/graphics/screen_size.h"
#include "main/graphics/camera_projection.h"
static u8 lbl_2_bss_1230[0x368];
static u8 *captainHandPoseFileBuffer;
static u8 *captainHandFileBuffer;
static CapLoadTask *captainLoadQueueTask;
static u8 lbl_2_bss_1220[4];
/* A HandPart whose slot byte is a signed character id, as model.c's handPoses use it. HandPart has
 * it unsigned, and storing -1 there compiles differently in captainSelectLoad_allocHandPoseBuffers. */
typedef struct CaptainHandPose {
    /* 0x00 */ void **loaded;
    /* 0x04 */ MorphEffect effect;
    /* 0x60 */ E(s8, CHAR_ID) charId; // -1 when no file is loaded
    /* 0x61 */ s8 objIndex;
    /* 0x62 */ u8 _62[2];
} CaptainHandPose; // size: 0x64

CaptainHandPose captainHandPoseBuffers[CAP_PORT_COUNT];


DebugMenuText debugMenuText_captainModelLoad = {
    { "BAT FIRST", "BAT LAST" },
    "FL",
    "PC",
    { "RR", "RL", "LR", "LL" },
    { "OFF", "ON" },
    { "SELECT DEBUG MENU", "HIDE CHARA SET", "STAR PLAYER SET", "KOOPA STA FLAG SET", "CHALLE LEVEL FREE SET" },
    { "1P >", "COM1>", "2P >", "COM2>", "3P >", "COM3>", "4P >", "COM4>" },
    { 0x0000FF0F, 0x0000880F, 0x00000FFF, 0x0000088F, 0x0000F0FF, 0x0000808F, 0x0000F00F, 0x0000800F },
    { 0, 4, 10, 6, 2, 9, 1, 5, 11, 17, 3, 19 },
    { 0, 2, 6, 8, 4, 10, 1, 3, 7, 5, 9, 11 },
    { 0, 0, 6, 2, 8, 4, 10, 5, 11, 3, 9, 1, 7, 0, 0, 0 },
};

/* Read by captain_select.c. */
f32 captainSelectCameraStart[3] = { 0.8f, -1.1f, -4.9f };

/* Captain-select model positions, one per team (read by captain_select.c). */
f32 captainModelScreenOffsets[2][3] = {
    { -225.0f, -35.0f, 0.0f },
    { 95.0f, -35.0f, 0.0f },
};

/* Unreferenced: u16 and u8 index tables followed by f32 scales (0.7, 0.4, ...). */
u32 lbl_2_data_2110[0xC3] = {
    0x00160010, 0x00170011, 0x00180012, 0x00190013, 0x001A0014, 0x001B0015,
    0x0020001C, 0x0021001D, 0x0022001E, 0x0023001F, 0x00260025, 0x00280027,
    0x003D003C, 0xFFFF0000, 0x004A004B, 0xFFFF0000, 0x002F0034, 0x00300035,
    0x00310036, 0x00320037, 0x00330038, 0xFFFF0000, 0x00410047, 0x00420048,
    0x00430049, 0x0044004A, 0x0045004B, 0x0046004C, 0xFFFF0000, 0x002F0034,
    0xFFFF0000, 0x00000001, 0x00020003, 0x00040005, 0x00060007, 0x00080009,
    0x000E000F, 0x000D000C, 0x000B000A, 0x00160017, 0x00180019, 0x001A001B,
    0x00100011, 0x00120013, 0x00140015, 0x00200021, 0x00220023, 0x001C001D,
    0x001E001F, 0x00240026, 0x00250028, 0x00270029, 0x002A002B, 0x002C002D,
    0x002E002F, 0x00300031, 0x00320033, 0x00340035, 0x00360037, 0x00380039,
    0x003A003B, 0x003D003C, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00010203, 0x04050607, 0x08090A0B, 0x0C0D000E, 0x0F101112, 0x13141516,
    0x17000000, 0x00000000, 0x00000000, 0x00000000, 0x00000100, 0x00000000,
    0x01000000, 0x01010101, 0x00000000, 0x00000000, 0x00010000, 0x00000101,
    0x00000000, 0x00000000, 0x01010000, 0x3F333333, 0x3F333333, 0x3F333333,
    0x3F333333, 0x3F333333, 0x3F333333, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3E800000, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3E800000, 0x3E99999A, 0x3E99999A, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3E99999A, 0x3E99999A, 0x3E99999A, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3E4CCCCD, 0x3E4CCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
    0x3ECCCCCD, 0x3ECCCCCD, 0x3ECCCCCD,
};

/* One Captain Select model per character, indexed by CHAR_ID. */
ModelFileEntry CharacterCaptainSelectModelFiles[] = {
    { ASSET_PROP_CAPTAIN_SELECT_MARIO },
    { ASSET_PROP_CAPTAIN_SELECT_LUIGI },
    { ASSET_PROP_CAPTAIN_SELECT_DONKEY_KONG },
    { ASSET_PROP_CAPTAIN_SELECT_DIDDY_KONG },
    { ASSET_PROP_CAPTAIN_SELECT_PEACH },
    { ASSET_PROP_CAPTAIN_SELECT_DAISY },
    { ASSET_PROP_CAPTAIN_SELECT_YOSHI },
    { ASSET_PROP_CAPTAIN_SELECT_BABY_MARIO },
    { ASSET_PROP_CAPTAIN_SELECT_BABY_LUIGI },
    { ASSET_PROP_CAPTAIN_SELECT_BOWSER },
    { ASSET_PROP_CAPTAIN_SELECT_WARIO },
    { ASSET_PROP_CAPTAIN_SELECT_WALUIGI },
    { ASSET_PROP_CAPTAIN_SELECT_KOOPA_TROOPA_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_TOAD_RED },
    { ASSET_PROP_CAPTAIN_SELECT_BOO },
    { ASSET_PROP_CAPTAIN_SELECT_TOADETTE },
    { ASSET_PROP_CAPTAIN_SELECT_SHY_GUY_RED },
    { ASSET_PROP_CAPTAIN_SELECT_BIRDO },
    { ASSET_PROP_CAPTAIN_SELECT_MONTY_MOLE },
    { ASSET_PROP_CAPTAIN_SELECT_BOWSER_JR },
    { ASSET_PROP_CAPTAIN_SELECT_PARATROOPA_RED },
    { ASSET_PROP_CAPTAIN_SELECT_PIANTA_BLUE },
    { ASSET_PROP_CAPTAIN_SELECT_PIANTA_RED },
    { ASSET_PROP_CAPTAIN_SELECT_PIANTA_YELLOW },
    { ASSET_PROP_CAPTAIN_SELECT_NOKI_BLUE },
    { ASSET_PROP_CAPTAIN_SELECT_NOKI_RED },
    { ASSET_PROP_CAPTAIN_SELECT_NOKI_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_HAMMER_BRO },
    { ASSET_PROP_CAPTAIN_SELECT_TOADSWORTH },
    { ASSET_PROP_CAPTAIN_SELECT_TOAD_BLUE },
    { ASSET_PROP_CAPTAIN_SELECT_TOAD_YELLOW },
    { ASSET_PROP_CAPTAIN_SELECT_TOAD_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_TOAD_PURPLE },
    { ASSET_PROP_CAPTAIN_SELECT_MAGIKOOPA_BLUE },
    { ASSET_PROP_CAPTAIN_SELECT_MAGIKOOPA_RED },
    { ASSET_PROP_CAPTAIN_SELECT_MAGIKOOPA_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_MAGIKOOPA_YELLOW },
    { ASSET_PROP_CAPTAIN_SELECT_KING_BOO },
    { ASSET_PROP_CAPTAIN_SELECT_PETEY_PIRANHA },
    { ASSET_PROP_CAPTAIN_SELECT_DIXIE_KONG },
    { ASSET_PROP_CAPTAIN_SELECT_GOOMBA },
    { ASSET_PROP_CAPTAIN_SELECT_PARAGOOMBA },
    { ASSET_PROP_CAPTAIN_SELECT_KOOPA_TROOPA_RED },
    { ASSET_PROP_CAPTAIN_SELECT_PARATROOPA_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_SHY_GUY_BLUE },
    { ASSET_PROP_CAPTAIN_SELECT_SHY_GUY_YELLOW },
    { ASSET_PROP_CAPTAIN_SELECT_SHY_GUY_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_SHY_GUY_BLACK },
    { ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_GRAY },
    { ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_GREEN },
    { ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_RED },
    { ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_BLUE },
    { ASSET_PROP_CAPTAIN_SELECT_FIRE_BRO },
    { ASSET_PROP_CAPTAIN_SELECT_BOOMERANG_BRO },
};
CHECK_ROWS(CharacterCaptainSelectModelFiles, NUM_CHOOSABLE_CHARACTERS);

ModelFileEntry *captainHandModelFiles = (ModelFileEntry *)CharacterHandFiles;
ModelFileEntry *captainHandPoseFiles[3] = { (ModelFileEntry *)HandPoseEventSetFiles, (ModelFileEntry *)1, (ModelFileEntry *)1 };
s32 captainHandPartFileIndexes[2] = { BE32(0x0506090B), BE32(0x07080A0C) };
u8 captainAnimHandSeqs[4] = { 0, 1, 2, 0 };


void captainSelectLoad_drawPreviews(ActorObjectTable *table, Mtx cam);
void captainSelectLoad_applyVisibleActorAnims(ActorObjectTable *table);
void captainSelectLoad_allocModelFileBuffers(void);
void captainSelectLoad_allocHandPoseBuffers(void);
void captainSelectLoad_allocHandFileBuffers(void);
void captainSelectLoad_initHandRecord(u8 idx);
void captainSelectLoad_clearModelFiles(void);
void captainSelectLoad_setActorLight(ActorObjectEntry *entry);
void captainSelectLoad_loadQueuedModelsTask(void);
void captainSelectLoad_loadInitialModelsTask(void);
void captainSelectLoad_drawTask(void);
BOOL captainSelectLoad_queuePort(s32 port);
void captainSelectLoad_transferModel(CapLoadTask *task);
void captainSelectLoad_initModelBuffers(void);
void captainSelectLoad_setupModel(u8 idx);
void captainSelectLoad_resetModelSlots(void);
void captainSelectLoad_checkModelAnimsSettled(void);
void captainSelectLoad_playModelAnim(s32 idx, s32 anim, u8 loop, s8 val, s16 frameScale, s32 unused, u8 speedDiv);
void captainSelect_setModelVisible(int idx, int flag);
u8 captainSelect_isModelVisible(int idx);
u8 captainSelect_getShowModelOnLoad(int port);
void captainSelectLoad_updateModels(void);

#define TASK ((CapLoadTask *)currentDrawingItem)

// .text:0x0001937C size:0x140 mapped:0x80658410
void captainSelectLoad_drawPreviews(ActorObjectTable *table, Mtx cam) {
    Mtx44 proj;
    u16 i;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    for (i = 0; i < table->count; i++) {
        CharacterModel *obj = hugeAnimStruct.objectPtrs[i];
        if (obj != NULL) {
            ActorObjectEntry *e = &table->entries[i];
            if (e->actor != NULL && e->applyControl != 0) {
                f32 w = obj->pos.x / 1280.0f;
                f32 h = obj->pos.y / 1280.0f;
                C_MTXFrustum(proj, -FRUSTUM_HALF_HEIGHT + h, FRUSTUM_HALF_HEIGHT + h, 0.25f + w, -0.25f + w, 1.0f, 512.0f);
                GXSetProjection(proj, GX_PERSPECTIVE);
                drawActorObjectEntry(e, cam);
            }
        }
    }
}

// .text:0x00019224 size:0x158 mapped:0x806582B8
void captainSelectLoad_applyVisibleActorAnims(ActorObjectTable *table) {
    int i;

    for (i = 0; (u16)i < table->count; i++) {
        CharacterModel *obj = hugeAnimStruct.objectPtrs[(u16)i];
        if (obj != NULL && obj->drawMode != DRAW_MODE_HIDDEN) {
            ActorObjectEntry *e = &table->entries[(u16)i];
            u8 bp;
            if (e->actor != NULL) {
                if (e->animPending != 0) {
                    ACTSetAnimation(e->actor, e->anim, NULL, e->seqNum, 0.0f, e->blendTime);
                }
                if (e->framePending != 0) {
                    setActorAnimFrame(e->actor, e->frame);
                }
                if (e->speedPending != 0) {
                    ACTSetSpeed(e->actor, e->speed);
                }
                bp = e->loopAnim;
                if (bp & 2) {
                    ACTSetLoop(e->actor, (u8)(bp & 1));
                }
                ACTSetMirrorBoneMap(e->actor, e->mirrorBones);
                if (e->applyControl != 0) {
                    applyActorControl(e);
                }
                e->actor->drawFlags = ACT_DRAW_ON_SCREEN;
                e->animPending = 0;
                e->framePending = 0;
                e->speedPending = 0;
                e->loopAnim &= 1;
            }
        }
    }
}

// .text:0x000190DC size:0x148 mapped:0x80658170
void captainSelectLoad_applyActorAnims(ActorObjectTable *table, MtxPtr view) {
    int i;
    u16 idx;

    for (i = 0; (u16)i < table->count; i++) {
        idx = i;
        if ((*(u8**)&hugeAnimStruct.actorEntries) + idx * 0x28 != NULL) {
            ActorObjectEntry *e = &table->entries[idx];
            u8 bp;
            if (e->actor != NULL) {
                if (e->animPending != 0) {
                    ACTSetAnimation(e->actor, e->anim, NULL, e->seqNum, 0.0f, e->blendTime);
                }
                if (e->framePending != 0) {
                    setActorAnimFrame(e->actor, e->frame);
                }
                if (e->speedPending != 0) {
                    ACTSetSpeed(e->actor, e->speed);
                }
                bp = e->loopAnim;
                if (bp & 2) {
                    ACTSetLoop(e->actor, (u8)(bp & 1));
                }
                ACTSetMirrorBoneMap(e->actor, e->mirrorBones);
                if (e->applyControl != 0) {
                    applyActorControl(e);
                }
                e->actor->drawFlags = ACT_DRAW_ON_SCREEN;
                e->animPending = 0;
                e->framePending = 0;
                e->speedPending = 0;
                e->loopAnim &= 1;
            }
        }
    }
}

// .text:0x000190B8 size:0x24 mapped:0x8065814C
void captainSelectLoad_setActorLight(ActorObjectEntry *entry) {
    setLITLightPtr((void *)entry->drawArgs[0]);
}

// .text:0x00018FBC size:0xFC mapped:0x80658050
void captainSelectLoadScreen(void) {
    DrawingSceneStruct *task = insertSceneTask(captainSelectLoad_drawTask, 0x6000);
    int i;

    capSelectState.initialModelsLoaded = 0;
    capSelectState.modelLoaderIdle = TRUE;
    if (Static_Stats_Tables.screenVisited[1] == 0) {
        for (i = 0; i < capSelectState.modelSlotCount; i++) {
            capSelectState.loadingSlot[i] = -1;
        }
        ((CapLoadTask *)task)->stage = CAP_LOAD_STAGE_SETUP;
    } else {
        for (i = 0; i < capSelectState.modelSlotCount; i++) {
            capSelectState.modelLoadRequested[i] = FALSE;
        }
        ((CapLoadTask *)task)->stage = CAP_LOAD_STAGE_SETUP;
    }
    capSelectState.loadQueueHead = 0;
    capSelectState.loadQueueTail = 0;
    if (capSelectState.loadQueueHead < CAPTAIN_LOAD_QUEUE_SIZE) {
        capSelectState.loadQueue[0] = -1;
        capSelectState.loadQueue[1] = -1;
        capSelectState.loadQueue[2] = -1;
        capSelectState.loadQueue[3] = -1;
        capSelectState.loadQueue[4] = -1;
        capSelectState.loadQueue[5] = -1;
        capSelectState.loadQueue[6] = -1;
        capSelectState.loadQueue[7] = -1;
        capSelectState.loadQueue[8] = -1;
        capSelectState.loadQueue[9] = -1;
    }
}

// .text:0x000188EC size:0x6D0 mapped:0x80657980
void captainSelectLoad_drawTask(void) {
    CapLoadTask *task = TASK;
    CapLoadTask *t;
    s32 i;

    hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
    hugeAnimStruct.modelsReady = 0;
    switch (task->stage) {
    case CAP_LOAD_STAGE_SETUP:
        captainSelect_loadLights();
        captainSelect_setupCameraProjection();
        captainSelectLoad_initModelBuffers();
        captainSelectLoad_resetModelSlots();
        task->stage++;
        break;
    case CAP_LOAD_STAGE_START_INITIAL_LOADS:
        t = (CapLoadTask *)insertSceneTask(captainSelectLoad_loadInitialModelsTask, 0);
        t->step = CAP_LOAD_STEP_PREPARE;
        t->_1F = 0;
        t->index = 0;
        task->stage++;
        break;
    case CAP_LOAD_STAGE_UPDATE:
        if (captainLoadFlags.leaving != 0) {
            for (i = 0; i < capSelectState.modelSlotCount; i++) {
                if (capSelectState.modelAnimSettled[i] == 0) {
                    goto notDone;
                }
            }
            for (i = 0; i < capSelectState.modelSlotCount; i++) {
                hugeAnimStruct.objectPtrs[i] = NULL;
            }
            removeCurrentDrawingItem();
            break;
        }
    notDone: // goto: testing i after the loop, or an inline check, does not match
        if (capSelectState.initialModelsLoaded != 0) {
            captainSelectLoad_updateModels();
        }
        break;
    }
}

// .text:0x00018748 size:0x1A4 mapped:0x806577DC
void captainSelectLoad_loadInitialModelsTask(void) {
    CapLoadTask *task = TASK;
    int i;

    switch (task->step) {
    case CAP_LOAD_STEP_PREPARE:
        for (i = 0; i < capSelectState.modelSlotCount; i++) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                task->charIDs[i] = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[task->index]];
            } else {
                task->charIDs[i] = mapCaptainCursorPositionToCharID[menuCursors.captain[task->index]];
            }
            if (task->index == 2) {
                task->index = 0;
            }
        }
        task->_10 = 0;
        task->loadStep = CAP_TRANSFER_STEP_START;
        task->step++;
    case CAP_LOAD_STEP_TRANSFER:
        captainSelectLoad_transferModel(task);
        if (capSelectState.modelLoadDone != 0) {
            capSelectState.modelLoadDone = FALSE;
            capSelectState._32 = 0;
            task->loadStep = CAP_TRANSFER_STEP_START;
            task->_10 = 0;
            task->index++;
            if (task->index >= capSelectState.modelSlotCount) {
                task->index = 0;
                task->step = CAP_LOAD_STEP_PREPARE;
                capSelectState.initialModelsLoaded = 1;
                removeCurrentDrawingItem();
            } else {
                task->step = CAP_LOAD_STEP_PREPARE;
            }
        } else if (captainLoadFlags.leaving != 0) {
            task->index = 0;
            task->step = CAP_LOAD_STEP_PREPARE;
            removeCurrentDrawingItem();
        }
        break;
    }
}

// .text:0x00018650 size:0xF8 mapped:0x806576E4
BOOL captainSelectLoad_queuePort(s32 port) {
    int head = ((s8)capSelectState.loadQueueHead + 1) % CAPTAIN_LOAD_QUEUE_SIZE;

    if (head != (s8)capSelectState.loadQueueTail) {
        if (captainLoadQueueTask == NULL) {
            if ((captainLoadQueueTask = (CapLoadTask *)insertSceneTask(captainSelectLoad_loadQueuedModelsTask, 0xFFFF)) != NULL) {
                captainLoadQueueTask->stage = CAP_LOAD_STAGE_SETUP;
                captainLoadQueueTask->step = CAP_LOAD_STEP_PREPARE;
            } else {
                return FALSE;
            }
        }
        capSelectState.loadQueue[(s8)capSelectState.loadQueueHead] = port;
        capSelectState.loadQueueHead = head;
        capSelectState.modelLoadQueued[port] = 1;
        return TRUE;
    }
    return FALSE;
}

// .text:0x00018398 size:0x2B8 mapped:0x8065742C
void captainSelectLoad_loadQueuedModelsTask(void) {
    CapLoadTask *task = TASK;
    u8 gameMode;
    u8 mode;

    switch (task->step) {
    case CAP_LOAD_STEP_PREPARE: {
        s8 port = capSelectState.loadQueue[(s8)capSelectState.loadQueueTail];
        if (port == -1) {
            capSelectState.modelLoadDone = FALSE;
            capSelectState.modelLoaderIdle = TRUE;
            capSelectState.modelLoadBusy = FALSE;
            capSelectState._32 = 0;
            captainLoadQueueTask = NULL;
            removeCurrentDrawingItem();
            break;
        }
        task->index = port;
        capSelectState.loadQueue[(s8)capSelectState.loadQueueTail] = -1;
        capSelectState.loadQueueTail = ((s8)capSelectState.loadQueueTail + 1) % CAPTAIN_LOAD_QUEUE_SIZE;
        capSelectState.modelLoadBusy = TRUE;
        capSelectState.modelLoaderIdle = FALSE;
        capSelectState.loadingSlot[task->index] = task->index;
        task->step = CAP_LOAD_STEP_TRANSFER;
        task->_10 = 0;
        gameMode = g_d_GameSettings.GameModeSelected;
        mode = Static_Stats_Tables.captainModelSource;
        if (mode == CAP_LOAD_SOURCE_CAPTAIN) {
            if (gameMode == GAME_TYPE_CHALLENGE) {
                task->charIDs[task->index] = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors.captain[(u8)task->index]];
            } else {
                task->charIDs[task->index] = mapCaptainCursorPositionToCharID[menuCursors.captain[(u8)task->index]];
            }
            if (task->index == 2) {
                task->index = 0;
            }
        } else if (mode == CAP_LOAD_SOURCE_ROSTER) {
            int idx = task->index;

            switch (idx) {
            case 0:
            case 1:
                task->charIDs[idx] = inMemRoster[idx][menuCursors.rosterCursor[idx] - (idx * 11 + 2)].stats.CharID;
                break;
            case 2:
            case 3:
                task->charIDs[idx] = menuCursors.captain[2 + idx];
                break;
            }
        }
    }
    case CAP_LOAD_STEP_TRANSFER:
        captainSelectLoad_transferModel(task);
        if (captainLoadFlags.leaving != 0 && captainLoadFlags.loading == 0) {
            capSelectState.modelLoadDone = FALSE;
            capSelectState.modelLoaderIdle = TRUE;
            capSelectState.modelLoadBusy = FALSE;
            capSelectState._32 = 0;
            captainLoadQueueTask = NULL;
            task->step = CAP_LOAD_STEP_PREPARE;
            removeCurrentDrawingItem();
        } else if (capSelectState.modelLoadDone != 0) {
            capSelectState.modelLoadDone = FALSE;
            capSelectState.modelLoadBusy = FALSE;
            task->step = CAP_LOAD_STEP_PREPARE;
        }
        break;
    }
}

// .text:0x00018148 size:0x250 mapped:0x806571DC
void captainSelectLoad_transferModel(CapLoadTask *task) {
    switch (task->loadStep) {
    case CAP_TRANSFER_STEP_START:
        task->slot = &hugeAnimStruct.poolObjects[task->index];
        task->slot->charId = task->charIDs[task->index];
        task->showOnLoad = capSelectState.showModelOnLoad[task->index];
        hugeAnimStruct.poolObjects[task->index].drawMode = DRAW_MODE_HIDDEN;
        task->slot->animFrame = -1;
        captainLoadFlags.loading = 1;
        task->loadStep++;
        break;
    case CAP_TRANSFER_STEP_REQUEST_ARAM:
        ARAMTransfer(&CharacterCaptainSelectModelFiles[(s8)task->charIDs[task->index]], (s32)task->slot->modelData, 0, 0);
        task->loadStep++;
        break;
    case CAP_TRANSFER_STEP_WAIT_DISK:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            u8 cpuCode;

            captainSelectLoad_setupModel(task->index);
            cpuCode = g_d_GameSettings.p2_CPU_match_code;
            if (cpuCode == P2_CPU_CODE_1_PLAYER_GAME && gameSetUpStep.portCaptainSlot[0] == 0 && task->index == 1) {
                hugeAnimStruct.poolObjects[task->index].drawMode = DRAW_MODE_HIDDEN;
            } else {
                hugeAnimStruct.poolObjects[task->index].drawMode = task->showOnLoad != 0;
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE || cpuCode != 0 ||
                menuControlVariables->previousScreen == MENU_SCREEN_MAIN_MENU) {
                captainSelect_setModelAnim(task->index, CAP_MODEL_ANIM_DESELECT);
#if VERSION >= VERSION_JP
            } else if (capSelectState.captainLocked[0] != 0) {
#else // the demos do this even if the first captain isn't locked
            } else {
#endif
                captainSelect_setModelAnim(task->index, task->index != 0);
            }
            task->loadStep = CAP_TRANSFER_STEP_START;
            capSelectState._32 = 1;
            capSelectState.modelLoadDone = TRUE;
            captainLoadFlags.loading = 0;
            capSelectState.modelLoadQueued[task->index] = 0;
        }
        break;
    }
}

// .text:0x00017ED8 size:0x270 mapped:0x80656F6C
void captainSelectLoad_initModelBuffers(void) {
    captainSelectLoad_allocModelFileBuffers();
    allocHandItemSets(capSelectState.modelSlotCount);
    hugeAnimStruct.handItemActors = initHandItemActorBuffers();
    initActorArray(4);
}

// .text:0x00017C88 size:0x250 mapped:0x80656D1C
void captainSelectLoad_allocModelFileBuffers(void) {
    s32 i, j;
    u32 maxSize = 0;
    u32 size;

    // The 12 is a row bound. The loop always leaves at CHAR_ID_MAX first, so the row count never matters.
    for (i = 0; i < 12; i++) {
        for (j = 0; j < CSS_GRID_COLUMNS; j++) {
            if (i * CSS_GRID_COLUMNS + j == CHAR_ID_MAX) {
                goto done;
            }
            size = CharacterCaptainSelectModelFiles[Static_Stats_Tables.characterStats[i][j].stats.CharID].sizeFlags & 0x0FFFFFFF;
            if (maxSize < size) {
                maxSize = size;
            }
        }
    }
done: // goto: leaves both loops; an inline that returns maxSize does not match
    size = (maxSize + 31) & ~31;
    hugeAnimStruct.modelData = _OSAllocFromHeap(32, size * capSelectState.modelSlotCount);
    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        hugeAnimStruct.poolObjects[i].modelData = ((u8 *)hugeAnimStruct.modelData + size * i);
    }
}

// .text:0x00017AB8 size:0x1D0 mapped:0x80656B4C
void captainSelectLoad_allocHandPoseBuffers(void) {
    int size = ((captainHandPoseFiles[0]->sizeFlags & 0x0FFFFFFF) + 31) & ~31;
    int i;

    captainHandPoseFileBuffer = _OSAllocFromHeap(32, size * capSelectState.modelSlotCount);
    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        captainHandPoseBuffers[i].loaded = (void **)(captainHandPoseFileBuffer + size * i);
        captainHandPoseBuffers[i].objIndex = -1;
        captainHandPoseBuffers[i].charId = -1;
    }
}

// .text:0x00017648 size:0x470 mapped:0x806566DC
void captainSelectLoad_allocHandFileBuffers(void) {
    s32 i, j, k;
    u32 maxSize = 0;
    u32 size;

    // Not a proven bug: this sizes the buffers from the first character's hand files, and 20 of the
    // 324 hand files are larger, but nothing loads one here. captainSelectLoad_setupModel points
    // blocks[] at the captain's own model file, which holds its hands.
    // The 12 is a row bound. The test on j leaves both loops at j = 1 of row 0 at the latest.
    for (i = 0; i < 12; i++) {
        for (j = 0; j < CSS_GRID_COLUMNS; j++) {
            if (i * CSS_GRID_COLUMNS + j == CHAR_ID_MAX || j != 0) {
                goto done;
            }
            for (k = 0; k < 6; k++) {
                size = captainHandModelFiles[Static_Stats_Tables.characterStats[i][j].stats.CharID + k].sizeFlags & 0x0FFFFFFF;
                if (maxSize < size) {
                    maxSize = size;
                }
            }
        }
    }
done: // goto: leaves both loops, as in captainSelectLoad_allocModelFileBuffers
    size = (maxSize + 31) & ~31;
    captainHandFileBuffer = _OSAllocFromHeap(32, size * capSelectState.modelSlotCount * 2);
    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        hugeAnimStruct.recordObjects[i].blocks[0].loaded = (void **)(captainHandFileBuffer + size * (i * 2));
        hugeAnimStruct.recordObjects[i].blocks[1].loaded = (void **)(captainHandFileBuffer + size * (i * 2 + 1));
    }
    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        hugeAnimStruct.recordObjects[i].charId = CHAR_ID_NONE;
        hugeAnimStruct.recordObjects[i].lastObjIndex = -1;
        hugeAnimStruct.recordObjects[i].objIndex = -1;
        hugeAnimStruct.recordObjects[i].fieldingArm = 0xFF;
        hugeAnimStruct.recordObjects[i].texPalette = 0;
        hugeAnimStruct.recordObjects[i].ready = 0;
        hugeAnimStruct.recordObjects[i].blocks[0].slot = i * 2;
        hugeAnimStruct.recordObjects[i].blocks[1].slot = i * 2 + 1;
    }
}

static inline u8 isSpecialHandChar(s8 id) {
    BOOL result = FALSE;

    if (id == CHAR_ID_MONTY || id == CHAR_ID_PETEY || id == CHAR_ID_GOOMBA || id == CHAR_ID_PARAGOOMBA) {
        result = TRUE;
    }
    return result != FALSE;
}

static inline ActorObjectEntry *captainActor(u8 index) {
    return &hugeAnimStruct.actorTables[0]->entries[index];
}

// .text:0x00016F78 size:0x6D0 mapped:0x8065600C
void captainSelectLoad_setupModel(u8 idx) {
    CharacterModel *slot = &hugeAnimStruct.poolObjects[idx];
    void *tex;
    void *layout;
    void *geo;
    void *skn;
    void *anim;
    ActorObjectEntry *entry;
    u16 bones;
    s32 id;
    u16 boneID;
    s32 k;
    s32 handL;
    u32 *base;
    s32 handR;
    HandItemSet *capEntry;
    VecXYZ *pos;
    void *file13;
    void *file14;
    ActorObjectEntry *e;
    void *bank;

    slot->actorSlot = idx;
    base = slot->modelData;
    for (k = 0; k < 15; k++) {
        if (MODEL_FILES(slot)[k] == 0) {
            break;
        }
        MODEL_FILES(slot)[k] = (u32)base + base[k];
    }
    tex = (void *)MODEL_FILES(slot)[0];
    layout = (void *)MODEL_FILES(slot)[1];
    geo = (void *)MODEL_FILES(slot)[2];
    skn = (void *)MODEL_FILES(slot)[3];
    convertTextureHeader(tex);
    LoadActorLayout(layout);
    convertGeometryAndSknHeader(geo, skn);
    haveActLayoutPointToGeoHeader(layout, geo);
    UpdateTexturePalettePointers(geo, tex);
    anim = slot->banks[5] = (void *)MODEL_FILES(slot)[4];
    ANIMGet(slot->banks[5]);
    entry = getAnimObjectActor(slot);
    initCharacterActorEntry(entry, idx, idx, layout, anim, (int)skn);

    e = &hugeAnimStruct.actorTables[0]->entries[idx];
    bank = slot->banks[5];
    e->anim = bank;
    e->seqNum = 0;
    e->frame = 0.0f;
    e->animPending = 1;
    e->speedPending = e->framePending = bank != NULL;
    e->blendTime = 0.0f;
    bones = hugeAnimStruct.actorTables[0]->entries[idx].actor->totalBones;
    memset(slot->partBones, 0xFF, 50 * sizeof(slot->partBones[0]));
    for (k = 0; k < bones; k++) {
        boneID = hugeAnimStruct.actorTables[0]->entries[idx].actor->boneArray[k]->boneID;
        if (boneID != BONE_SLOT_NONE) {
            slot->partBones[boneID] = k;
        }
    }
    storeActorDrawArgs(&hugeAnimStruct.actorTables[0]->entries[idx], 4, ((u32*)hugeAnimStruct.lights)[0], ((u32*)hugeAnimStruct.lights)[1],
                ((u32*)hugeAnimStruct.lights)[2], ((u32*)hugeAnimStruct.lights)[3]);
    slot->rotation.x = slot->rotation.y = slot->rotation.z = 0.0f;
    CTRLSetTranslation(&hugeAnimStruct.actorTables[0]->entries[idx].control, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation(&hugeAnimStruct.actorTables[0]->entries[idx].control, 0.0f, 0.0f, 0.0f);
    e = &hugeAnimStruct.actorTables[0]->entries[idx];
    e->speed = ANIMATION_STEP;
    e->speedPending = 1;
    ACTSetBoundsBone(hugeAnimStruct.actorTables[0]->entries[idx].actor,
                hugeAnimStruct.objectPtrs[idx] != NULL ? hugeAnimStruct.objectPtrs[idx]->partBones[4] : BONE_SLOT_NONE);
    initMirrorBoneMap((MirrorBoneOwner *)hugeAnimStruct.objectPtrs[idx]);
    pos = (VecXYZ *)captainModelScreenOffsets[idx];
    slot->pos.x = pos->x;
    slot->pos.y = pos->y;
    slot->pos.z = pos->z;
    slot->speed = ANIMATION_STEP;
    slot->drawMode = DRAW_MODE_HIDDEN;
    captainActor(idx)->callback = captainSelectLoad_setActorLight;
    slot->actor = entry->actor;
    id = slot->partBones[19];
    ACTAppendToDrawList(entry->actor, id);
    id = slot->partBones[25];
    ACTAppendToDrawList(entry->actor, id);

    id = slot->partBones[3];
    if (id != BONE_SLOT_NONE) {
        ACTSetBoneBlendFlags(slot->actor, id, BONE_BLEND_LINEAR | BONE_BLEND_SNAP_X | BONE_BLEND_SNAP_Y);
    }
    id = slot->partBones[3];
    if (id != BONE_SLOT_NONE) {
        ACTShareBoneDisplayObject(entry->actor, id, 0, 0);
        entry->actor->boneArray[(u16)id]->holdTranslation = TRUE;
    }
    id = slot->partBones[2];
    if (id != BONE_SLOT_NONE) {
        ACTShareBoneDisplayObject(entry->actor, id, 0, 0);
        entry->actor->boneArray[(u16)id]->holdTranslation = TRUE;
    }
    id = slot->partBones[1];
    if (id != BONE_SLOT_NONE) {
        ACTShareBoneDisplayObject(entry->actor, id, 0, 0);
        entry->actor->boneArray[(u16)id]->holdTranslation = TRUE;
    }
    id = slot->partBones[36];
    if (id != BONE_SLOT_NONE) {
        ACTShareBoneDisplayObject(entry->actor, id, 0, 0);
    }
    id = slot->partBones[46];
    if (id != BONE_SLOT_NONE) {
        ACTShareBoneDisplayObject(entry->actor, id, 0, 0);
        entry->actor->boneArray[(u16)id]->holdTranslation = TRUE;
    }

    capEntry = &hugeAnimStruct.recordObjects[slot->actorSlot];
    if (MODEL_FILES(slot)[5] != 0) {
        slot->handItems = &hugeAnimStruct.recordObjects[idx];
        capEntry->blocks[0].loaded = slot->modelData;
        setupHandItemModel((HandPart*)capEntry, (void*)tex, (u8*)&captainHandPartFileIndexes[0]);
        capEntry->blocks[1].loaded = slot->modelData;
        setupHandItemModel(&capEntry->blocks[1], tex, (u8*)&captainHandPartFileIndexes[1]);
    }

    if (isSpecialHandChar(slot->charId) & 1) {
        switch (slot->charId) {
        case CHAR_ID_MONTY:
            handL = 4;
            handR = 5;
            break;
        case CHAR_ID_PETEY:
            handL = 2;
            handR = 3;
            break;
        case CHAR_ID_GOOMBA:
        case CHAR_ID_PARAGOOMBA:
            handL = 6;
            handR = 7;
            break;
        }
    } else {
        handL = 1;
        handR = 0;
    }
    setHandModelAttached(idx, handL, TRUE);
    setHandModelAttached(idx, handR, TRUE);
    file13 = (void *)MODEL_FILES(slot)[13];
    if (file13 != NULL) {
        file14 = (void *)MODEL_FILES(slot)[14];
        if (file14 != NULL) {
            relocateMorphFile(file13);
            bindObjectHandPose(idx, file13, file14);
            bindMorphTracksToActor(file13, entry);
        }
    }
    slot->handItems->ready = 1;
    slot->handItems->blocks[0].effect.ctl.speed = slot->handItems->blocks[1].effect.ctl.speed = ANIMATION_STEP;
    switch (slot->charId) {
    case CHAR_ID_DK:
        setDonkeyKongMirrorCallback(slot, (Actor**)entry);
        break;
    case CHAR_ID_BOWSERJR:
        slot->active = 1;
        hideBowserJrSpareHandPart(slot, entry);
        break;
    }
    captainSelectLoad_playModelAnim(idx, 0, TRUE, 0, 0, 0, 0);
}

// .text:0x00016F0C size:0x6C mapped:0x80655FA0
void captainSelectLoad_initHandRecord(u8 idx) {
    CharacterModel *slot;
    E(u8, CHAR_ID) charID;
    s8 objIndex;

    slot = &hugeAnimStruct.poolObjects[idx];
    charID = slot->charId;
    objIndex = slot->objIndex;

    if (hugeAnimStruct.recordObjects[idx].objIndex == -1) {
        hugeAnimStruct.recordObjects[idx].charId = charID;
        hugeAnimStruct.recordObjects[idx].lastObjIndex = hugeAnimStruct.recordObjects[idx].objIndex;
        hugeAnimStruct.recordObjects[idx].objIndex = objIndex;
        hugeAnimStruct.recordObjects[idx].fieldingArm = slot->mirrored;
    }
    slot->handItems = &hugeAnimStruct.recordObjects[idx];
}

// .text:0x00016DA8 size:0x164 mapped:0x80655E3C
void captainSelectLoad_resetModelSlots(void) {
    int i;
    u8 *p;

    hugeAnimStruct.actorCount = 0;
    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        hugeAnimStruct.objectPtrs[i] = &hugeAnimStruct.poolObjects[i];
    }
    i = 3;
    p = (u8 *)&capSelectState + 3; /* walks modelLoadQueued[3..0] */
    do {
        p[CAP_STATE_MODEL_LOAD_QUEUED] = 0;
        p--;
    } while (i-- != 0);
    if (menuControlVariables->previousScreen == MENU_SCREEN_MAIN_MENU || g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        capSelectState.showModelOnLoad[0] = TRUE;
        capSelectState.showModelOnLoad[1] = FALSE;
    } else {
        capSelectState.showModelOnLoad[0] = TRUE;
        capSelectState.showModelOnLoad[1] = TRUE;
    }
}

// .text:0x00016D38 size:0x70 mapped:0x80655DCC
void captainSelectLoad_clearModelFiles(void) {
    int i;

    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        memset(hugeAnimStruct.poolObjects[i].modelData, 0, 0x5C);
    }
}

// .text:0x00016CE0 size:0x58 mapped:0x80655D74
void captainSelectLoad_checkModelAnimsSettled(void) {
    CharacterModel *slot;
    s32 i;

    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        slot = hugeAnimStruct.objectPtrs[i];
        if (slot != NULL && slot->animId == 0x6B) {
            capSelectState.modelAnimSettled[i] = TRUE;
        }
    }
}

static inline void checkCaptainEffect(const MorphEffect *effect) {
    if (effect == NULL) {
        return;
    }
    ASSERT(effect->seqTables[5] != NULL);
}

// .text:0x00016A98 size:0x248 mapped:0x80655B2C
void captainSelectLoad_playModelAnim(s32 idx, s32 anim, u8 loop, s8 val, s16 frameScale, s32 unused, u8 speedDiv) {
    CharacterModel *obj;
    ActorObjectEntry *e;
    f32 speed = 0.0f;
    int boneKind;
    int animIdx;
    u8 seq;

    obj = hugeAnimStruct.objectPtrs[idx];
    if (obj != NULL) {
        e = getAnimObjectActor(obj);
        if (speedDiv != 0) {
            speed = 1.0f / speedDiv;
        }
        if (obj->isBatOrPitch == 0) {
            ACTSetBoneBlendFlags(obj->actor,
                                 hugeAnimStruct.objectPtrs[idx] != NULL ? hugeAnimStruct.objectPtrs[idx]->partBones[4] : BONE_SLOT_NONE,
                        BONE_BLEND_LINEAR | BONE_BLEND_SNAP_X | BONE_BLEND_SNAP_Y);
        } else {
            ACTSetBoneBlendFlags(obj->actor,
                                 hugeAnimStruct.objectPtrs[idx] != NULL ? hugeAnimStruct.objectPtrs[idx]->partBones[4] : BONE_SLOT_NONE, BONE_BLEND_LINEAR);
        }
        if (anim < 3) {
            boneKind = 5;
            animIdx = anim;
        }
        seq = captainAnimHandSeqs[animIdx];
        if (obj->handPose != NULL) {
            selectMorphTrack(&obj->handPose->effect, 5, seq);
        }
        if (obj->handItems != NULL && obj->handItems->ready != 0) {
            checkCaptainEffect(&obj->handItems->blocks[1].effect);
            selectMorphTrack(&obj->handItems->blocks[1].effect, 5, seq);
            checkCaptainEffect(&obj->handItems->blocks[0].effect);
            selectMorphTrack(&obj->handItems->blocks[0].effect, 5, seq);
        }
        if (idx < capSelectState.modelSlotCount) {
            void *bank = obj->banks[boneKind];
            if (bank != NULL) {
                if (animIdx >= *(u16 *)((u8 *)bank + 0xA)) {
                    return;
                }
                e->anim = bank;
                e->seqNum = animIdx;
                e->frame = 0.0f;
                e->animPending = TRUE;
                e->framePending = bank != NULL;
                e->speedPending = bank != NULL;
                e->blendTime = speed;
            }
        }
        if (loop != 0) {
            e->loopAnim = 3;
        } else {
            e->loopAnim = 2;
        }
        e->frame = frameScale * obj->speed;
        e->framePending = TRUE;
        obj->rootMotionKept = val;
    }
}

// .text:0x00016A74 size:0x24 mapped:0x80655B08
void captainSelect_setModelVisible(int idx, int flag) {
    hugeAnimStruct.poolObjects[idx].drawMode = flag != 0;
}

// .text:0x00016A5C size:0x18 mapped:0x80655AF0
u8 captainSelect_isModelVisible(int idx) {
    return hugeAnimStruct.poolObjects[idx].drawMode;
}

// .text:0x00016A48 size:0x14 mapped:0x80655ADC
void captainSelect_setShowModelOnLoad(int port, int value) {
    capSelectState.showModelOnLoad[port] = value;
}

// .text:0x00016A34 size:0x14 mapped:0x80655AC8
u8 captainSelect_getShowModelOnLoad(int port) {
    return capSelectState.showModelOnLoad[port];
}

// .text:0x00016870 size:0x1C4 mapped:0x80655904
void captainSelectLoad_updateModels(void) {
    s32 i;

    for (i = 0; i < capSelectState.modelSlotCount; i++) {
        if (capSelectState.modelLoadRequested[i] != 0 && captainSelectLoad_queuePort(i)) {
            capSelectState.modelLoadRequested[i] = FALSE;
        }
    }
    hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF_CENTER;
    hugeAnimStruct.modelsReady = 1;
    captainSelect_updateCamera();
    PSMTXCopy(captainSelectCamera.viewMtx, getCameraByMode(0)->view);
    captainSelectLoad_checkModelAnimsSettled();
}
