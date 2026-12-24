#define REP_HEADER_DATA_FN getRepHeaderData_minigameModels
#include "game/minigame/minigame_models.h"
#include "game/hud/match_hud_state.h"
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/barrel_batter.h"
#include "game/minigame/minigame_types.h"
#include "game/minigame/wall_ball.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/minigame/star_dash.h"
#include "game/minigame/piranha_panic.h"
#include "game/math/game_math.h"
#include "game/sound/m_sound.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/toy_field_hud.h"
#include "musyx/musyx.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/ui/spani_default.h"
#include "main/model/morph_tracks.h"
#include "C3/geoPalette/geoPalette.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "game/match_setup/match_flow.h"
#include "game/fielding/fielder.h"
#include "main/model/model.h"
#include "main/graphics/camera_projection.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/text/text.h"
#include "C3/control.h"
#include "main/model/actor_object.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "main/system/memory_stack.h"
#include "main/effects/particle_effects.h"
#include "game/stadium/stadium_framework.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "C3/actor.h"
#include "C3/skinning.h"
#include "C3/anim.h"
#include "Dolphin/vec.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "stl/math.h"
#include "game/match_setup/pause_menu.h"
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "game/animation/star_sparks.h"
#include "game/stadium/stadium_draw.h"
#include "game/sound/sound_bank_loading.h"
#include "main/graphics/texture_header.h"
#include "game/minigame/minigame_tables.h"
#include "game/minigame/minigame_effects.h"
#include "game/minigame/chain_chomp_sprint.h"
#include "main/system/video_rate.h"
#include "game/match_setup/character_constants.h"
#include "main/effects/terrain_effects.h"
#include "main/system/sub.h"


static u32 MinigameCommonFiles_game[12] = { ASSET_PROP_COIN, ASSET_PROP_BALL_SHADOW, ASSET_TEXT_MATCH };
static f32 mm_machinePos[3] = { 0.0f, -0.15f, 18.5f };
static f32 mm_machineScale = 0.45f;
// Coin slots: g_Minigame.coinState and coinPos entries, and the coin models from 0x82.
#define MM_COIN_COUNT 100

static u8 lbl_3_data_22630[4] = { 0, 1, 3, 2 };
static u8 mm_wallBreakFrames[4] = { 15, 15, 15, 15 };
static u8 mm_barrelColourFrames[4] = { 2, 0, 3, 1 };
#ifdef __MWERKS__
static u8 mm_bombBarrelFlashFrames[2] = { 0, 1 };
#else // BUG: the frames of a barrel's colour go up to 11, and read what follows in big-endian order
static u8 mm_bombBarrelFlashFrames[12] = { 0, 1, 2, 6, 0x3F, 0x40, 0, 0, 0x3D, 0x4C, 0xCC, 0xCD };
#endif
static u8 mm_bombBarrelFlashInterval = 2;
static u8 mm_barrelFastExplosionFrames = 6;
static f32 lbl_3_data_22640[4] = { 0.75f, 0.05f, 3.0f, 0.02f };
static f32 mm_chainChompItemScales[3] = { 5.0f, 5.0f, 10.0f };
static u8 mm_piranhaBallColourFrames[4] = { 1, 0, 2, 3 };
static f32 mm_piranhaBallScales[2] = { 2.0f, 8.0f };
static f32 mm_heldBallMinScale = 1.0f;
static s32 mm_heldBallScaleFrames = 60;
static u8 mm_piranhaColourFrames[8] = { 2, 0, 3, 4, 1, 0, 0, 0 };
static f32 mm_piranhaScales[2][2] = { { 2.0f, 2.5f }, { 1.0f, 1.0f } };
static f32 mm_piranhaRestAngles[3] = { 0.5f, 0.0f, -0.5f };
static f32 mm_piranhaAnimSpeeds[6] = { 0.5f, 1.0f, 1.0f, 0.5f, 0.5f, 0.5f };
static s16 mm_piranhaAnimStartFrames[6] = { 0, 0, 20, 10, 0, 0 };
static u8 mm_piranhaSpitFrames[4] = { 15, 80, 0, 0 };
static u8 mm_pipeTextureFrames[8] = { 3, 1, 4, 2, 0, 0, 0, 0 };
static f32 mm_pipeScales[4] = { 1.5f, 0.7f, 1.0f, 0.5f };
static f32 mm_flameShadowScales[2] = { 1.0f, 30.0f };
static f32 mm_playerMarkerZOffset = 4.0f;

typedef struct {
    /*0x00*/ u16 frame;
    /*0x02*/ u8 _02[0x1E];
} PMMeshD; // size: 0x20

typedef struct {
    /*0x00*/ u8 _00[0xC];
    /*0x0C*/ PMMeshD* d;
} PMMeshC;

typedef struct {
    /*0x00*/ u8 _00[0x8];
    /*0x08*/ PMMeshC* c;
} PMMeshB;

typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ PMMeshB* b;
} PMMeshA;

typedef struct {
    /*0x00*/ u8 _00[0x6];
    /*0x06*/ u16 count;
    /*0x08*/ u8 _08[0x10];
    /*0x18*/ PMMeshA** parts;
    /*0x1C*/ u8 _1C[0x98 - 0x1C];
    /*0x98*/ u8 flags;
} PMModel;

/* An ActorObjectEntry (actor_object.h) of hugeAnimStruct's model table, viewed
 * with its actor typed as the mesh chain this file walks. */
typedef struct {
    /*0x00*/ PMModel* model;
    /*0x04*/ u8 _04[0x90 - 0x4];
} PMModelObj; // size: 0x90

#define PM_EFFECTS ((PMEffect*)hugeAnimStruct.actorEntries)
#define PM_MODEL_TABLE ((u8*)hugeAnimStruct.actorTables[2])

#define FX(i) (PM_EFFECTS[i])
#define PM_MODEL(i) ((PMModelObj*)(PM_MODEL_TABLE + (i) * 0x90 + 0x34))
#define PM_ACTORS ((ActorObjectTable*)PM_MODEL_TABLE)
#define PM_ENTRY(i) (&((ActorObjectTable*)PM_MODEL_TABLE)->entries[i])
#define PM_MODEL_AT(i) (&((PMModelObj*)(PM_MODEL_TABLE + 0x34))[i])

// offset is a byte offset into the entries array: index * sizeof(ActorObjectEntry).
static inline Actor* pmGetActorAt(int offset) {
    return ((ActorObjectTable*)((u8*)offset + (u32)PM_ACTORS))->entries[0].actor;
}

static inline PMMeshC* pmGetFirstMesh(int idx) {
    return ((PMModel*)pmGetActorAt(idx * sizeof(ActorObjectEntry)))->parts[0]->b->c;
}


static inline void pmSetupQuadState(void) {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_DISABLE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_DISABLE, GX_TEVPREV);
}

static inline void pmSetupQuadCamera(int sub) {
    GXLoadPosMtxImm(getCameraByMode(getCurrentDrawView())->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(getCameraByMode(getCurrentDrawView())->proj, GX_PERSPECTIVE);
    loadParticleTexture(*(void**)(g_MatchHudState + 0x6C), sub, 0, 0);
}


#define PM_COMMON_MODEL_COUNT 27
#define PM_PIRANHA_MODEL 17
#define PM_SHADOW_Y (-0.05f - 0.01f)

/* The first effect's controller starts at g_MatchHudState + 0x10. */
typedef struct {
    /*0x00*/ void* files[1];
    /*0x04*/ MorphEffect effects[1];
    /*0x60*/ void* skin;
    /*0x64*/ void* textures[3];
    /*0x70*/ ANIMBank* animations[3];
} PMCommonAssets;

#define PM_ASSETS (*(PMCommonAssets*)g_MatchHudState)

#if VERSION == VERSION_JP // the demos have the USA size
static u8 lbl_3_bss_B6C0[0x38];
#else
static u8 lbl_3_bss_B6C0[0x40];
#endif
static f32 machineRecoil;
static u32 lbl_3_bss_B6B8;


static inline void pmDisableWallBallEffects(void) {
    FX(0xFB).visible = FALSE;
    FX(0xE6).visible = FALSE;
    FX(0xED).visible = FALSE;
    FX(0xF4).visible = FALSE;
    FX(0xFC).visible = FALSE;
    FX(0x103).visible = FALSE;
    FX(0x10A).visible = FALSE;
    FX(0xE7).visible = FALSE;
    FX(0xEE).visible = FALSE;
    FX(0xF5).visible = FALSE;
    FX(0xFD).visible = FALSE;
    FX(0x104).visible = FALSE;
    FX(0x10B).visible = FALSE;
    FX(0xE8).visible = FALSE;
    FX(0xEF).visible = FALSE;
    FX(0xF6).visible = FALSE;
    FX(0xFE).visible = FALSE;
    FX(0x105).visible = FALSE;
    FX(0x10C).visible = FALSE;
    FX(0xE9).visible = FALSE;
    FX(0xF0).visible = FALSE;
    FX(0xF7).visible = FALSE;
    FX(0xFF).visible = FALSE;
    FX(0x106).visible = FALSE;
    FX(0x10D).visible = FALSE;
    FX(0xEA).visible = FALSE;
    FX(0xF1).visible = FALSE;
    FX(0xF8).visible = FALSE;
    FX(0x100).visible = FALSE;
    FX(0x107).visible = FALSE;
    FX(0x10E).visible = FALSE;
    FX(0xEB).visible = FALSE;
    FX(0xF2).visible = FALSE;
    FX(0xF9).visible = FALSE;
    FX(0x101).visible = FALSE;
    FX(0x108).visible = FALSE;
    FX(0x10F).visible = FALSE;
    FX(0xEC).visible = FALSE;
    FX(0xF3).visible = FALSE;
    FX(0xFA).visible = FALSE;
    FX(0x102).visible = FALSE;
    FX(0x109).visible = FALSE;
    FX(0x110).visible = FALSE;
}

static inline f32 pmLerp(f32 start, f32 end, f32 t) {
    return (1.0f - t) * start + end * t;
}

static inline f32 pmAcosf(f32 value) {
    return acos(value);
}

/* The step kept in g_MatchHudState[MATCH_HUD_BYTE(0xD8)] while the common archive loads. */
typedef enum _MM_COMMON_ARCHIVE_STEP {
    MM_COMMON_ARCHIVE_STEP_REQUEST,
    MM_COMMON_ARCHIVE_STEP_WAIT_LOAD,
    MM_COMMON_ARCHIVE_STEP_PARSE,
    MM_COMMON_ARCHIVE_STEP_DONE // after parse; handled by the default case, which returns TRUE
} MM_COMMON_ARCHIVE_STEP;

int mm_LoadCommonArchiveStep(void) {
    switch (g_MatchHudState[MATCH_HUD_BYTE(0xD8)]) {
    case MM_COMMON_ARCHIVE_STEP_REQUEST:
        hugeAnimStruct.archive = ARAMTransfer(&MinigameCommonFiles_game[4], 0, 0, 0);
        g_MatchHudState[MATCH_HUD_BYTE(0xD8)]++;
        break;
    case MM_COMMON_ARCHIVE_STEP_WAIT_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            g_MatchHudState[MATCH_HUD_BYTE(0xD8)]++;
        }
        break;
    case MM_COMMON_ARCHIVE_STEP_PARSE:
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            mm_ParseCommonArchive();
        }
        g_MatchHudState[MATCH_HUD_BYTE(0xD8)]++;
        break;
    default:
        return TRUE;
    }
    return FALSE;
}

void mm_ParseCommonArchive(void) {
    u32* entry;
    u32* file;
    PMCommonAssets* assets;
    int i;
    int j;

    hugeAnimStruct.actorCount = 0;
    file = hugeAnimStruct.archive;
    for (i = 0; i < PM_COMMON_MODEL_COUNT * 3; i++) {
        hugeAnimStruct.sourceWords[i] = (u32)file + file[i];
    }
    for (j = 0; j < (int)ARRAY_SIZE(PM_ASSETS.effects); j++) {
        entry = &file[i];
        PM_ASSETS.files[j] = (u8*)file + entry[0];
        PM_ASSETS.effects[j].header = (MorphFileHeader*)((u8*)file + entry[1]);
        i += 2;
    }
    PM_ASSETS.skin = (u8*)file + file[i++];
    j = 0;
    PM_ASSETS.animations[0] = (ANIMBank*)((u8*)file + file[i + j++]);
    ANIMGet(PM_ASSETS.animations[0]);
    PM_ASSETS.animations[1] = (ANIMBank*)((u8*)file + file[i + j++]);
    ANIMGet(PM_ASSETS.animations[1]);
    PM_ASSETS.animations[2] = (ANIMBank*)((u8*)file + file[i + j++]);
    ANIMGet(PM_ASSETS.animations[2]);
    PM_ASSETS.textures[0] = (u8*)file + file[i + j++];
    PM_ASSETS.textures[1] = (u8*)file + file[i + j++];
    PM_ASSETS.textures[2] = (u8*)file + file[i + j++];

    assets = &PM_ASSETS;
    for (i = 0; i < PM_COMMON_MODEL_COUNT; i++) {
        HugeAnimModelSource* src = &hugeAnimStruct.sources[i];
        void* layout = src->layout;
        void* geo = src->geometry;
        void* tex = src->texture;

        LoadActorLayout(layout);
        if (i == PM_PIRANHA_MODEL) {
            convertGeometryAndSknHeader(geo, assets->skin);
        } else {
            convertGeometryAndSknHeader(geo, NULL);
        }
        haveActLayoutPointToGeoHeader(layout, geo);
        convertTextureHeader(tex);
        UpdateTexturePalettePointers(geo, tex);
    }
    for (i = 0; i < (int)ARRAY_SIZE(PM_ASSETS.effects); i++) {
        relocateMorphFile(PM_ASSETS.files[i]);
        bindMorphFile(PM_ASSETS.files[i], &PM_ASSETS.effects[i]);
        selectMorphTrack(&PM_ASSETS.effects[i], 0, 0);
        if (i == 0) {
            PM_ASSETS.effects[i].ctl.loopsLeft = 1;
        }
    }
    convertTextureHeader(PM_ASSETS.textures[0]);
    convertTextureHeader(PM_ASSETS.textures[1]);
    convertTextureHeader(PM_ASSETS.textures[2]);
}

// .text:0x0011D2C8 size:0xE4 mapped:0x8075C35C
void mm_LoadModelAsset(int asset, int start, int count, int animation, int skin) {
    int i;

    for (i = start; i < start + count; i++) {
        initActorObjectEntry(PM_MODEL_TABLE, i, i, hugeAnimStruct.sources[asset].layout, animation, skin);
        storeActorDrawArgs(&PM_ACTORS->entries[i], 4, hugeAnimStruct.lights[0], hugeAnimStruct.lights[1], hugeAnimStruct.lights[2],
                    hugeAnimStruct.lights[3]);
        CTRLSetTranslation(&PM_ACTORS->entries[i].control, 0.0f, 0.0f, 0.0f);
        CTRLSetRotation(&PM_ACTORS->entries[i].control, 0.0f, 0.0f, 0.0f);
    }
}

// .text:0x0011D1B0 size:0x118 mapped:0x8075C244
void mm_LoadModels(void) {
    int i;

    switch (g_Minigame.GameMode_MiniGame) {
    case MINI_GAME_ID_BOBOMB_DERBY:
        mm_LoadBobombDerbyModels();
        break;
    case MINI_GAME_ID_WALLBALL:
        mm_LoadWallBallModels();
        break;
    case MINI_GAME_ID_BARREL_BATTER:
        mm_LoadBarrelBatterModels();
        break;
    case MINI_GAME_ID_CHAINCHOMP_SPRINT:
        mm_LoadChainChompModels();
        break;
    case MINI_GAME_ID_STAR_DASH:
        mm_LoadStarDashModels();
        break;
    case MINI_GAME_ID_PIRANHA_PANIC:
        mm_LoadPiranhaPanicModels();
        break;
    }
    for (i = 0; i < hugeAnimStruct.actorCount; i++) {
        FX(i).pos.x = 0.0f;
        FX(i).pos.y = 0.0f;
        FX(i).pos.z = 0.0f;
        FX(i).rot.x = 0.0f;
        FX(i).rot.y = 0.0f;
        FX(i).rot.z = 0.0f;
        FX(i).visible = FALSE;
        FX(i).update = NULL;
    }
}

// .text:0x0011CF84 size:0x22C mapped:0x8075C018
void mm_UnloadModels(void) {
    int i;

    if ((g_Minigame.grandPrixInd == 0 || g_Minigame.grandPrixRound >= GRAND_PRIX_ROUND_COUNT) && g_Minigame.retryInd == 0) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            releaseObjectParts(i);
        }
    }
    for (i = hugeAnimStruct.actorCount - 1; i >= 0; i--) {
        PM_MODEL_TABLE[i * 0x90 + 0xA0] = 0;
    }
    for (i = hugeAnimStruct.actorCount - 1; i >= 0; i--) {
        ACTFreeAnimPipes(PM_MODEL(i)->model);
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        for (i = hugeAnimStruct.actorCount - 1; i >= 0; i--) {
            ACTFree(PM_MODEL(i)->model);
        }
        freeMemoryBlock(PM_MODEL_TABLE);
        freeMemoryBlock(PM_EFFECTS);
    }
    DOClearTevSetupCallback();
    soundBank_unloadMinigamePlayers();
    if (g_Minigame.retryInd == 0 || g_Minigame.grandPrixInd != 0) {
        mm_CleanupResources();
    }
}

// .text:0x0011CF04 size:0x80 mapped:0x8075BF98
void mm_CleanupResources(void) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        hugeAnimStruct.actorCount = 0;
    }
    hugeAnimStruct.stadiumVisible = 0;
    resetParticleSystem();
    updateAndDrawParticles();
    initParticleSystem();
    freeUIContainer(0xD);
    cleanupStadium();
    freeStadiumFile();
    freeMinigameAnimBanks();
    soundBank_unloadStadium();
    soundBank_unloadMatchGroups();
    freeUIContainer(0x11);
}

// .text:0x0011CD00 size:0x204 mapped:0x8075BD94
#pragma dont_inline on // the compiler would inline this into its caller
void mm_LoadBobombDerbyModels(void) {
    hugeAnimStruct.actorCount = 3;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(13, 0, 1, 0, 0);
    mm_LoadModelAsset(14, 1, 1, 0, 0);
    mm_LoadModelAsset(15, 2, 1, 0, 0);
    PM_ASSETS.effects[0].ctl.speed = ANIMATION_STEP;
    bindMorphTracksToActor(PM_ASSETS.files[0], PM_MODEL(2));
}
#pragma dont_inline reset

// .text:0x0011C5F8 size:0x708 mapped:0x8075B68C
void mm_LoadWallBallModels(void) {
    u16 i;

    hugeAnimStruct.actorCount = 0x111;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(0, 0, 0x82, 0, 0);
    mm_LoadModelAsset(21, 0x82, 0x64, 0, 0);
    mm_LoadModelAsset(1, 0xE6, 7, 0, 0);
    mm_LoadModelAsset(2, 0xED, 7, 0, 0);
    mm_LoadModelAsset(3, 0xF4, 7, 0, 0);
    mm_LoadModelAsset(5, 0xFB, 1, 0, 0);
    mm_LoadModelAsset(6, 0xFC, 7, 0, 0);
    mm_LoadModelAsset(7, 0x103, 7, 0, 0);
    mm_LoadModelAsset(4, 0x10A, 7, 0, 0);
    for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
        mm_StartWallAnim(0xFC + i, 0);
        mm_StartWallAnim(0x103 + i, 2);
    }
}

// .text:0x0011C2CC size:0x32C mapped:0x8075B360
void mm_LoadBarrelBatterModels(void) {
    int i;

    hugeAnimStruct.actorCount = 0x20;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(8, 0, 0xF, 0, 0);
    mm_LoadModelAsset(9, 0xF, 1, 0, 0);
    mm_LoadModelAsset(10, 0x10, 0xF, 0, 0);
    mm_LoadModelAsset(16, 0x1F, 1, 0, 0);
    for (i = 0; i < 15; i++) {
        mm_StartBarrelAnim(0x10 + i);
    }
}

// .text:0x0011C02C size:0x2A0 mapped:0x8075B0C0
void mm_LoadChainChompModels(void) {
    hugeAnimStruct.actorCount = 0xA7;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(0, 0, 0x82, 0, 0);
    mm_LoadModelAsset(11, 0x82, 0x23, 0, 0);
    mm_LoadModelAsset(12, 0xA5, 1, 0, 0);
    mm_LoadModelAsset(26, 0xA6, 1, 0, 0);
}

// .text:0x0011BBA4 size:0x488 mapped:0x8075AC38
void mm_LoadStarDashModels(void) {
    hugeAnimStruct.actorCount = 0xEE;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(0, 0, 0x82, 0, 0);
    mm_LoadModelAsset(21, 0x82, 0x64, 0, 0);
    mm_LoadModelAsset(22, 0xE6, 1, 0, 0);
    mm_LoadModelAsset(23, 0xE7, 1, 0, 0);
    mm_LoadModelAsset(24, 0xE8, 1, 0, 0);
    mm_LoadModelAsset(25, 0xE9, 4, 0, 0);
    mm_LoadModelAsset(26, 0xED, 1, 0, 0);
}

// .text:0x0011B75C size:0x448 mapped:0x8075A7F0
void mm_LoadPiranhaPanicModels(void) {
    hugeAnimStruct.actorCount = 0xF4;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(0, 0, 0x82, 0, 0);
    mm_LoadModelAsset(PM_PIRANHA_MODEL, 0x82, PP_SPAWNER_COUNT, (int)PM_ASSETS.animations[2], (int)PM_ASSETS.skin);
    mm_LoadModelAsset(18, 0x85, 0x32, 0, 0);
    mm_LoadModelAsset(13, 0xB7, 0x32, 0, 0);
    mm_LoadModelAsset(19, 0xE9, 7, 0, 0);
    mm_LoadModelAsset(20, 0xF0, 4, 0, 0);
}

// .text:0x0011AC6C size:0xAF0 mapped:0x80759D00
void mm_UpdateModels(void) {
    PMEffect* fx;
    int i;

    if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B && g_GameLogic.gameStatus <= GAME_STATUS_0x29) {
        if (hugeAnimStruct.actorCount != 0) {
            for (i = 0; i < hugeAnimStruct.actorCount; i++) {
                fx = &PM_EFFECTS[i];
                if (fx != NULL) {
                    fx->visible = FALSE;
                }
            }
        }
    } else {
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
            mm_UpdatePitchingMachine();
            break;
        case MINI_GAME_ID_WALLBALL:
            mm_UpdateWallBallBlocks();
            mm_UpdateWallBallCoins();
            break;
        case MINI_GAME_ID_BARREL_BATTER:
            mm_UpdateBarrels();
            mm_UpdateBarrelBatterMachine();
            break;
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
            mm_UpdateChainChompItems();
            mm_UpdateChainChompPowerup();
            break;
        case MINI_GAME_ID_STAR_DASH:
            mm_UpdateStarDashCoins();
            mm_UpdateCoinBag();
            mm_UpdateStar();
            mm_UpdateFlameShadows();
            mm_UpdateFireBarHub();
            mm_UpdateThwomps();
            mm_UpdateStarDashPowerup();
            break;
        case MINI_GAME_ID_PIRANHA_PANIC:
            mm_UpdatePiranhaBalls();
            mm_UpdatePiranhas();
            mm_UpdateFlameShadows();
            mm_PlacePiranhaPipes();
            mm_PlacePlayerMarkers();
            break;
        }
    }
}

// .text:0x0011AB2C size:0x140 mapped:0x80759BC0
void mm_UpdatePitchingMachine(void) {
    int idx = 2;
    PMEffect* fx;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        idx = 0;
    }
    fx = &PM_EFFECTS[idx];
    if (fx != NULL) {
        fx->visible = TRUE;
        mm_PlacePitchingMachine(fx, idx);
        if (g_Pitcher.pitcherActionState >= PITCHER_ACTION_STATE_WINDUP && g_System.animationsFrozen == 0) {
            MorphTrackState* state = &PM_ASSETS.effects[0].ctl;

            if (state != NULL) {
                PM_ASSETS.effects[0].ctl.active = 1;
            }
            advanceMorphTrack(state);
            applyMorphTrack(PM_MODEL(idx), PM_ASSETS.effects[0].file, state, -1);
        } else if (g_Pitcher.pitcherActionState < PITCHER_ACTION_STATE_WINDUP) {
            if (PM_ASSETS.effects[0].ctl.loopsLeft == FALSE) {
                PM_ASSETS.effects[0].ctl.time = PM_ASSETS.effects[0].ctl.keyIndex = 0;
                PM_ASSETS.effects[0].ctl.loopsLeft = TRUE;
            }
        }
    }
}

// .text:0x0011A92C size:0x200 mapped:0x807599C0
void mm_PlacePitchingMachine(PMEffect* fx, int idx) {
    VecXYZ v;

    fx->pos.x = mm_machinePos[0];
    fx->pos.y = mm_machinePos[1];
    fx->pos.z = mm_machinePos[2];
    fx->rot.x = 0.0f;
    fx->rot.y = 0.0f;
    fx->rot.z = 0.0f;
    applyUniformScaleToObject(mm_machineScale, idx);
    if (g_Minigame.pauseInd == 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            if (g_Pitcher.pitcherActionState >= PITCHER_ACTION_STATE_IN_AIR) {
                if (g_Pitcher.currentStateFrameCounter == 1 && g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_IN_AIR) {
                    machineRecoil = 3.0f;
                    v.x = bOD_bB_pitchBallPos.x;
                    v.y = -bOD_bB_pitchBallPos.y;
                    v.z = bOD_bB_pitchBallPos.z - 0.5f;
                    spawnFadingFlareAtPos((Vec*)&v);
                    callSfx(SFX_MINI_BOBOMB_LAUNCH);
                }
                fx->pos.z += machineRecoil;
                machineRecoil = machineRecoil - 0.2 * (fx->pos.z - mm_machinePos[2]);
            }
        } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            if (g_Pitcher.currentStateFrameCounter == 1) {
                if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_PRE_PITCH) {
                    barrelBatter_spawnMachineSparks(bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_PITCH_WAIT] + bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_WINDUP], (Vec*)mm_machinePos);
                    callSfx(SFX_MINI_BARREL_MACHINE_SPARKS);
                } else if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_IN_AIR) {
                    v.x = bOD_bB_pitchBallPos.x;
                    v.y = 0.4f + bOD_bB_pitchBallPos.y;
                    v.z = bOD_bB_pitchBallPos.z - 0.5f;
                    barrelBatter_spawnReleaseRing((Vec*)&v);
                }
            }
        }
    }
}

// .text:0x0011A408 size:0x524 mapped:0x8075949C
void mm_UpdateWallBallBlocks(void) {
    PMEffect* fx;
    WallBallWall* wall;
    s32 i;
    s32 idx;
    u8 flag;

    flag = 0;
    FX(0xFB).visible = FALSE;
    for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
        wall = &g_Minigame.wallBallWalls[i];
        FX(0xE6 + i).visible = FALSE;
        FX(0xED + i).visible = FALSE;
        FX(0xF4 + i).visible = FALSE;
        FX(0xFC + i).visible = FALSE;
        FX(0x103 + i).visible = FALSE;
        FX(0x10A + i).visible = FALSE;
        if (wall->state == WALL_BALL_WALL_STATE_NONE) {
            continue;
        }
        if (wall->state == WALL_BALL_WALL_STATE_BROKEN) {
            idx = 0xFC + i + (wall->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) * 7;
            if (wall->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) {
                if (g_Minigame.wallBall_hitNoteBlock == 1) {
                    VecXYZ v;

                    v.x = wall->pos.x;
                    v.y = g_Ball.ballPosition.y;
                    v.z = wall->pos.z;
                    mm_StartWallAnim(idx, 3);
                    wallBall_spawnNoteBlockBurst((MGWeatherCtx*)PM_MODEL(idx), (Vec*)&v);
                    callSfx(SFX_MINI_NOTE_BLOCK_HIT);
                } else {
                    mm_StartWallAnim(idx, wall->kind);
                    callSfx(SFX_MINI_NOTE_BLOCK_BREAK);
                }
            } else if (wall->kind == WALL_BALL_WALL_KIND_NORMAL) {
                mm_StartWallAnim(idx, wall->kind);
                callSfx(SFX_MINI_WALL_BALL_NORMAL_BREAK);
            } else {
                if (wall->kind == WALL_BALL_WALL_KIND_BOWSER) {
                    flag = 1;
                }
                callSfx(SFX_MINI_WALL_BALL_BOWSER_BREAK);
            }
            wallBall_spawnWallHitPuff((Vec*)&wall->pos, flag);
            if (flag) {
                wall->state = WALL_BALL_WALL_STATE_NONE;
                continue;
            }
            wall->state = WALL_BALL_WALL_STATE_BREAK_ANIM;
        } else if (wall->state == WALL_BALL_WALL_STATE_BREAK_ANIM) {
            u8 t;

            idx = 0xFC + i + (wall->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) * 7;
            t = (u32)ACTGetAnimTimeLeft(PM_ENTRY((int)idx)->actor);
            if (t < mm_wallBreakFrames[wall->kind] / 2 && t % 2 == 0) {
                Actor* actor = PM_ENTRY(idx)->actor;
                u32 j;

                for (j = 0; j < actor->totalBones; j++) {
                    struct ANIMPipe* pipe = actor->boneArray[j]->animPipe;

                    if (pipe != NULL) {
                        pipe->time += pipe->speed;
                    }
                }
                continue;
            }
        } else if (wall->kind == WALL_BALL_WALL_KIND_NORMAL) {
            if (wall->strength > wallBall_pitchPowerAndCoinTable[wall->kind + 4] / 2) {
                idx = i + 0xED;
            } else {
                idx = 0xFB;
            }
        } else if (wall->kind == WALL_BALL_WALL_KIND_BOWSER) {
            idx = i + 0xF4;
        } else {
            idx = i + 0x10A;
            starSparks_spawnAtPos((Vec*)&wall->pos);
        }
        fx = &FX(idx);
        fx->visible = TRUE;
        fx->pos.x = wall->pos.x;
        fx->pos.y = -wall->pos.y;
        fx->pos.z = wall->pos.z;
        fx->rot.x = 0.0f;
        fx->rot.y = 0.0f;
        fx->rot.z = 0.0f;
        fx->rot.x = wall->tiltAngle;
        applyUniformScaleToObject(1.75f, idx);
        if (-fx->pos.y <= wallBall_wallPosTable[7].y && wall->state < WALL_BALL_WALL_STATE_BROKEN) {
            PMEffect* shadow = &FX(0xE6 + i);

            shadow->visible = TRUE;
            shadow->pos.x = fx->pos.x;
            shadow->pos.y = -fx->pos.y;
            shadow->pos.z = fx->pos.z;
            shadow->pos.y = -0.03f;
            shadow->rot.x = 0.0f;
            shadow->rot.y = 0.0f;
            shadow->rot.z = 0.0f;
            applyUniformScaleToObject(1.75f * (1.0f - -fx->pos.y / wallBall_wallPosTable[7].y), 0xE6 + i);
        }
    }
}

// .text:0x0011A38C size:0x7C mapped:0x80759420
void mm_StartWallAnim(int idx, int kind) {
    void* v;
    ActorObjectEntry* obj = PM_ENTRY(idx);

    v = PM_ASSETS.animations[0];
    obj->anim = v;
    obj->seqNum = kind;
    obj->frame = 0.0f;
    obj->animPending = 1;
    obj->framePending = v != NULL;
    obj->speedPending = v != NULL;
    obj->blendTime = 0.0f;
    obj->speed = 1.0f;
    obj->speedPending = 1;
    obj->frame = 0.0f;
    obj->framePending = 1;
    obj->loopAnim = 2;
}

// .text:0x0011A350 size:0x3C mapped:0x807593E4
u32 mm_ScanModelBones(int idx) {
    return (u32)ACTGetAnimTimeLeft(PM_MODEL_AT(idx)->model);
}

// .text:0x0011A210 size:0x140 mapped:0x807592A4
void mm_UpdateWallBallCoins(void) {
    PMEffect* fx;
    PMEffect* shadow;
    int i;

    for (i = 0; i < MM_COIN_COUNT; i++) {
        fx = &FX(0x82 + i);
        fx->visible = FALSE;
        fx->update = NULL;
        shadow = &FX(i);
        shadow->visible = FALSE;
        shadow->update = NULL;
        if (g_Minigame.coinState[i] != 0) {
            fx->visible = TRUE;
            fx->pos.x = g_Minigame.coinPos[i].x;
            fx->pos.y = -g_Minigame.coinPos[i].y;
            fx->pos.z = g_Minigame.coinPos[i].z;
            applyUniformScaleToObject(1.75f, 0x82 + i);
            if (g_Minigame.coinFrameCounter[i] <= 1) {
                fx->rot.y = RandomF32_Game_Range(-3.1415927f, 3.1415927f);
            } else {
                fx->rot.y = radianAngleReduction(0.05f + fx->rot.y);
            }
            shadow->visible = TRUE;
            shadow->pos.x = g_Minigame.coinPos[i].x;
            shadow->pos.y = -0.05f;
            shadow->pos.z = g_Minigame.coinPos[i].z;
            applyUniformScaleToObject(4.325f, i);
        }
    }
}

// .text:0x0011A20C size:0x4 mapped:0x807592A0
void mm_EmptyHook(void) {
}

// .text:0x00119F6C size:0x2A0 mapped:0x80759000
void mm_UpdateBarrels(void) {
    PMEffect* fx;
    PMEffect* e;
    PMEffect* shadow;
    PMEffect* special;
    BB_barrelStruct* barrel;
    int i;
    u8 flag;

    flag = 0;
    fx = PM_EFFECTS;
    special = &fx[15];
    fx[15].visible = FALSE;
    for (i = 0; i < BB_BARREL_COUNT; i++) {
        barrel = &g_Minigame.barrels[i];
        e = &FX(i);
        shadow = &FX(0x10 + i);
        shadow->visible = FALSE;
        e->visible = FALSE;
        if (barrel->barrelState != BB_BARREL_STATE_EMPTY) {
            if (barrel->barrelState == BB_BARREL_STATE_BLOWN_UP) {
                e = shadow;
                if (barrel->animationCounter == 0) {
                    mm_StartBarrelAnim(0x10 + i);
                    barrelBatter_spawnBarrelExplosion(i);
                    callSfx(SFX_MINI_BARREL_EXPLODE);
                }
                {
                    u32 t = (u32)ACTGetAnimTimeLeft(PM_MODEL(0x10 + i)->model);

                    if (t <= mm_barrelFastExplosionFrames) {
                        if ((t & 1) == 0) {
                            Actor* actor = PM_ACTORS->entries[0x10 + i].actor;
                            u32 j;

                            for (j = 0; j < actor->totalBones; j++) {
                                struct ANIMPipe* pipe = actor->boneArray[j]->animPipe;

                                if (pipe != NULL) {
                                    pipe->time = pipe->time + pipe->speed;
                                }
                            }
                            shadow->visible = FALSE;
                            continue;
                        } else if (t == 0) { // BUG: 0 is even, so the explosion is never released
                            barrelBatter_releaseBarrelExplosion(i);
                        }
                    }
                }
            } else if (barrel->barrelColour == BB_BARREL_COLOUR_BROWN && i == g_Minigame.bB_bombBarrelID_bOD_hrPitch) {
                flag = 1;
                e = special;
            }
            e->visible = TRUE;
            e->pos.x = barrel->currentPos.x;
            e->pos.y = -barrel->currentPos.y;
            e->pos.z = barrel->currentPos.z;
            e->rot.x = 0.0f;
            e->rot.y = 0.0f;
            e->rot.z = 0.0f;
            if (flag) {
                applyUniformScaleToObject(0.75f, 0xF);
            } else {
                applyUniformScaleToObject(0.75f, i);
            }
            if (flag) {
                flag = 0;
                e->update = mm_FlashBombBarrel;
            } else if (barrel->barrelState != BB_BARREL_STATE_BLOWN_UP) {
                e->update = mm_SetBarrelColour;
            } else {
                e->update = NULL;
            }
        }
    }
}

// .text:0x00119EE0 size:0x8C mapped:0x80758F74
void mm_SetBarrelColour(int idx) {
    const u8* colour = &g_Minigame.barrels[idx].barrelColour;
    PMMeshC* c;

    idx = idx * sizeof(ActorObjectEntry);
    c = ((PMModel*)pmGetActorAt(idx))->parts[0]->b->c;
    c->d[1].frame = mm_barrelColourFrames[*colour] * 3;
    c->d[2].frame = mm_barrelColourFrames[*colour] * 3 + 1;
    c->d[3].frame = mm_barrelColourFrames[*colour] * 3 + 2;
}

// .text:0x00119E30 size:0xB0 mapped:0x80758EC4
void mm_FlashBombBarrel(int idx) {
    PMMeshC* c;

    if (g_Minigame.barrels[g_Minigame.bB_bombBarrelID_bOD_hrPitch].animationCounter % mm_bombBarrelFlashInterval != 0) {
        return;
    }
    c = pmGetFirstMesh(idx);
    c->d[1].frame = mm_bombBarrelFlashFrames[c->d[1].frame] == 0;
    c->d[2].frame = mm_bombBarrelFlashFrames[c->d[2].frame] == 0;
    c->d[3].frame = mm_bombBarrelFlashFrames[c->d[3].frame] == 0;
}

// .text:0x00119D34 size:0xFC mapped:0x80758DC8
void mm_UpdateBarrelBatterMachine(void) {
    PMEffect* fx = &PM_EFFECTS[0x1F];

    fx->visible = TRUE;
    mm_PlacePitchingMachine(fx, 0x1F);
    if (g_System.animationsFrozen == 0 && g_GameLogic.gameStatus == GAME_STATUS_AT_BAT &&
        g_Pitcher.pitchTotalTimeCounter == bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_WINDUP]) {
        mm_StartBarrelMachineAnim();
        callSfx(SFX_MINI_BARREL_MACHINE_WINDUP);
    }
}

// .text:0x00119D28 size:0xC mapped:0x80758DBC
f32 mm_GetPitchingMachineScale(void) {
    return mm_machineScale;
}

// .text:0x00119CA8 size:0x80 mapped:0x80758D3C
void mm_StartBarrelAnim(int idx) {
    void* v;
    ActorObjectEntry* obj = PM_ENTRY(idx);

    v = PM_ASSETS.animations[1];
    obj->anim = v;
    obj->seqNum = 0;
    obj->frame = 0.0f;
    obj->animPending = 1;
    obj->framePending = v != NULL;
    obj->speedPending = v != NULL;
    obj->blendTime = 0.0f;
    obj->speed = 1.0f;
    obj->speedPending = 1;
    obj->frame = 0.0f;
    obj->framePending = 1;
    obj->loopAnim = 2;
}

// .text:0x00119C34 size:0x74 mapped:0x80758CC8
void mm_StartBarrelMachineAnim(void) {
    void* v;
    ActorObjectEntry* obj = PM_ENTRY(0x1F);

    v = PM_ASSETS.animations[1];
    obj->anim = v;
    obj->seqNum = 1;
    obj->frame = 0.0f;
    obj->animPending = 1;
    obj->framePending = v != NULL;
    obj->speedPending = v != NULL;
    obj->blendTime = 0.0f;
    obj->speed = 1.0f;
    obj->speedPending = 1;
    obj->frame = 0.0f;
    obj->framePending = 1;
    obj->loopAnim = 2;
}

// .text:0x00119934 size:0x300 mapped:0x807589C8
void mm_UpdateChainChompItems(void) {
    PMEffect* e;
    s32 i;
    PMEffect* special;
    s32 kind;
    u8 state;
    VecXYZ velocity;
    f32 angle;

    special = &FX(0xA5);
    special->visible = FALSE;
    for (i = 0; i < 15; i++) {
        e = &FX(0x82 + i);
        e->visible = FALSE;
        state = g_Minigame.coinState[i];
        /* State zero reads ccs.chompState. States 1 through 6 read the adjacent itemState array. */
        kind = (&g_Minigame.ccs.chompState)[state] - 2;
        if (kind == 2) {
            if (state >= 1 && state <= 6) {
                special->visible = TRUE;
                special->pos.x = g_Minigame.coinPos[i].x;
                special->pos.y = g_Minigame.coinPos[i].y;
                special->pos.z = g_Minigame.coinPos[i].z;
                applyUniformScaleToObject(mm_chainChompItemScales[kind], 0xA5);
                special->rot.y += 0.005f;
                if (special->rot.y > 3.1415927f) {
                    special->rot.y -= 6.2831855f;
                }
            }
        } else if (state >= 1 && state <= 6) {
            e->visible = TRUE;
            e->pos.x = g_Minigame.coinPos[i].x;
            e->pos.y = g_Minigame.coinPos[i].y;
            e->pos.z = g_Minigame.coinPos[i].z;
            applyUniformScaleToObject(mm_chainChompItemScales[kind], 0x82 + i);
            e->rot.y += 0.005f;
            if (e->rot.y > 3.1415927f) {
                e->rot.y -= 6.2831855f;
            }
        }
    }
    for (i = 15; i < 35; i++) {
        e = &FX(0x82 + i);
        e->visible = FALSE;
#if VERSION >= VERSION_JP // the demos keep the scattered coins on screen after the turn ends
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING && g_Minigame.coinState[i] == 1) {
#else
        if (g_Minigame.coinState[i] == 1) {
#endif
            e->visible = TRUE;
            e->pos.x = g_Minigame.coinPos[i].x;
            e->pos.y = -g_Minigame.coinPos[i].y;
            e->pos.z = g_Minigame.coinPos[i].z;
            applyUniformScaleToObject(5.0f, 0x82 + i);
            if (g_Minigame.coinFrameCounter[i] == 0) {
                e->rot.x = RandomF32_Game_Range(-3.1415927f, 3.1415927f);
                memcpy(&velocity, &g_Minigame.coinVelocity[i], sizeof(VecXYZ));
                velocity.y = 0.0f;
                PSVECNormalize((Vec*)&velocity, (Vec*)&velocity);
                angle = pmAcosf(velocity.x);
                if (velocity.z < 0.0f) {
                    angle = 6.2831855f - angle;
                }
                e->rot.y = angle;
            } else if (g_System.animationsFrozen == 0) {
                memcpy(&velocity, &g_Minigame.coinVelocity[i], sizeof(VecXYZ));
                velocity.y = 0.0f;
                e->rot.x += 0.05f * PSVECMag((Vec*)&velocity) / ccs_coinPhysicsConsts[VIDEO_RATE][3];
            }
        }
    }
}

// .text:0x00119878 size:0xBC mapped:0x8075890C
void mm_UpdateChainChompPowerup(void) {
    MiniGameStruct* g = &g_Minigame;
    PMEffect* fx = &PM_EFFECTS[0xA6];

    fx->visible = FALSE;
    fx->update = NULL;
    if (g->powerup.activeInd) {
#if VERSION >= VERSION_JP // the demos let the power-up blink while the Chain Chomps attack too
        if (g->powerup.timer > 60 || g->powerup.timer % 2 != 0 || g->ccs.chompState == CCS_CHOMP_STATE_PICK_TARGETS ||
            g->ccs.chompState == CCS_CHOMP_STATE_CHASE) {
#else
        if (g->powerup.timer > 60 || g->powerup.timer % 2 != 0) {
#endif
            fx->visible = TRUE;
            fx->update = mm_SetPowerupFrame;
            fx->pos.x = g->powerup.pos.x;
            fx->pos.y = -g->powerup.pos.y;
            fx->pos.z = g->powerup.pos.z;
            applyUniformScaleToObject(3.5f, 0xA6);
        }
    }
}

// .text:0x00119854 size:0x24 mapped:0x807588E8
f32 mm_GetItemScale(u8 kind) {
    if (kind > 2) {
        kind = 2;
    }
    return mm_chainChompItemScales[kind];
}

// .text:0x001194FC size:0x358 mapped:0x80758590
void mm_UpdatePiranhaBalls(void) {
    VecXYZ dir;
    VecXYZ ref = { 0.0f, 0.0f, 1.0f };
    PMEffect* a;
    PMEffect* shadow;
    int base;
    PMEffect* b;
    int i;
    int step;

    for (i = 0; i < PP_BALL_COUNT; i++) {
        a = &FX(0x85 + i);
        a->visible = FALSE;
        a->update = NULL;
        b = &FX(0xB7 + i);
        b->visible = FALSE;
        b->update = NULL;
        shadow = &FX(0x28 + i);
        shadow->visible = FALSE;
        shadow->update = NULL;
        if (g_Minigame.pP_ballState[i] != PP_BALL_STATE_FREE && g_Minigame.pP_ballState[i] != PP_BALL_STATE_THROW_AT_PIRANHA && g_Minigame.pP_ballState[i] != PP_BALL_STATE_THROW_AT_PLAYER) {
            if (g_Minigame.pP_ballKind[i] == PP_BALL_KIND_BOMB) {
                b->update = NULL;
                a = b;
                base = 0xB7;
            } else {
                a->update = mm_SetPiranhaBallColour;
                base = 0x85;
            }
            a->visible = TRUE;
            a->pos.x = g_Minigame.pP_ballPos[i].x;
            a->pos.y = -g_Minigame.pP_ballPos[i].y;
            a->pos.z = g_Minigame.pP_ballPos[i].z;
            if (g_Minigame.pP_ballState[i] == PP_BALL_STATE_HELD) {
                f32 scaleY = mm_piranhaBallScales[0] - g_Minigame.pP_heldBallScaleFrames[i] * (mm_piranhaBallScales[0] - mm_heldBallMinScale) / mm_heldBallScaleFrames;

                if (g_System.animationsFrozen == 0) {
                    applyNonUniformScaleToObject(mm_piranhaBallScales[0], scaleY, mm_piranhaBallScales[0], base + i);
                    step = g_Minigame.pP_heldBallScaleFrames[i] + (g_Minigame.pP_heldBallGrowingInd[i] * -2 + 1);
                    g_Minigame.pP_heldBallScaleFrames[i] = step;
                    if ((u8)step >= 0x3C) {
                        g_Minigame.pP_heldBallGrowingInd[i] = g_Minigame.pP_heldBallGrowingInd[i] == 0;
                    }
                    g_Minigame.pP_heldBallScaleFrames[i] += g_Minigame.pP_heldBallGrowingInd[i] * -2 + 1;
                }
                a->rot.x = 0.0f;
                a->rot.y = 0.0f;
                a->rot.z = 0.0f;
                if (g_Minigame.pP_ballKind[i] == PP_BALL_KIND_BOMB) {
                    a->pos.y -= 0.5f;
                }
            } else {
                applyUniformScaleToObject(mm_piranhaBallScales[0], base + i);
                if (g_Minigame.pP_ballState[i] != PP_BALL_STATE_LOBBED) {
                    f32 angle;

                    dir.x = g_Minigame.pP_ballVelocity[i].x;
                    dir.y = 0.0f;
                    dir.z = g_Minigame.pP_ballVelocity[i].z;
                    PSVECNormalize((Vec*)&dir, (Vec*)&dir);
                    angle = pmAcosf(PSVECDotProduct((Vec*)&ref, (Vec*)&dir));
                    if (dir.x < 0.0f) {
                        angle = 6.2831855f - angle;
                    }
                    if (g_System.animationsFrozen == 0) {
                        a->rot.y = angle;
                        a->rot.x += -0.17453292f;
                    }
                }
                if (g_Minigame.pP_ballKind[i] == PP_BALL_KIND_BOMB && g_Minigame.pP_ballFrames[i] == 1) {
                    bobOmbFuseSpark_spawnFollow(i, (Vec*)&a->pos, (Vec*)&a->rot);
                }
                if (g_Minigame.pP_ballKind[i] == PP_BALL_KIND_BOMB) {
                    a->update = mm_AttachPulseTexture;
                }
                shadow->visible = TRUE;
                shadow->pos.x = g_Minigame.pP_ballPos[i].x;
                shadow->pos.y = -0.05f;
                shadow->pos.z = g_Minigame.pP_ballPos[i].z;
                applyUniformScaleToObject(mm_piranhaBallScales[1], 0x28 + i);
            }
        }
    }
}

// .text:0x001194AC size:0x50 mapped:0x80758540
void mm_SetPiranhaBallColour(int idx) {
    u8 frame = mm_piranhaBallColourFrames[g_Minigame.pP_ballKind[idx - 0x85]];

    idx = idx * sizeof(ActorObjectEntry);
    ((PMModel*)pmGetActorAt(idx))->parts[0]->b->c->d[1].frame = frame;
}

// .text:0x00119468 size:0x44 mapped:0x807584FC
void mm_AttachPulseTexture(int idx) {
    if (PM_MODEL_AT(idx)->model->flags & 9) {
        pP_SetPulseTevCallback();
    }
}

// .text:0x001192B8 size:0x1B0 mapped:0x8075834C
void mm_UpdatePiranhas(void) {
    PMEffect* fx;
    PPSpawner* sp;
    int i;

    for (i = 0; i < PP_SPAWNER_COUNT; i++) {
        fx = &FX(0x82 + i);
        sp = &g_Minigame.pP_spawners[i];
        fx->visible = FALSE;
        if (sp->mode != PP_SPAWNER_MODE_HIDDEN) {
            fx->visible = TRUE;
            fx->pos.x = sp->pos.x;
            fx->pos.y = -sp->pos.y;
            fx->pos.z = sp->pos.z;
            if (sp->mode != PP_SPAWNER_MODE_RETRACTING) {
                applyUniformScaleToObject(mm_piranhaScales[0][sp->isBig], 0x82 + i);
            } else {
                f32 t = (f32)sp->modeFrames / (f32)pP_frameConsts[VIDEO_RATE][6];

                f32 scale = pmLerp(mm_piranhaScales[0][sp->isBig], mm_piranhaScales[1][sp->isBig], t);

                applyUniformScaleToObject(scale, 0x82 + i);
            }
            if (sp->isBig == FALSE) {
                fx->rot.y = sp->angle;
                fx->rot.x = 0.0f;
                fx->rot.z = 0.0f;
            } else {
                fx->rot.y = mm_piranhaRestAngles[i];
            }
            if (sp->mode == PP_SPAWNER_MODE_DEFEATED && sp->modeTimer <= 0 && (sp->modeFrames & 1)) {
                fx->visible = FALSE;
            }
            fx->update = mm_SetPiranhaColour;
            mm_UpdatePiranhaAnim(i);
        }
    }
}

// .text:0x00118B18 size:0x7A0 mapped:0x80757BAC
void mm_UpdatePiranhaAnim(int slot) {
    PPSpawner* sp = &g_Minigame.pP_spawners[slot];

    sp->animFrames++;
    if (sp->mode == PP_SPAWNER_MODE_EMERGING) {
        if (sp->modeFrames <= 1) {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_APPEAR, 0, 0, FALSE);
            applyUniformScaleToObject(0.01f, 0x82 + slot);
        } else {
            applyUniformScaleToObject(LinearInterpolateToNewRange(sp->modeFrames, 0.0f, pP_frameConsts[VIDEO_RATE][5],
                                                                  mm_piranhaScales[1][sp->isBig],
                                                                  mm_piranhaScales[0][sp->isBig]),
                                      0x82 + slot);
        }
        if (sp->modeTimer == 1) {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_IDLE, 0, 6, TRUE);
        }
    } else if (sp->mode == PP_SPAWNER_MODE_DEFEATED) {
        if (sp->modeFrames <= 1) {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_DEFEATED, 0, 0, FALSE);
        }
    } else if (sp->framesSinceHit == 2) {
        if (sp->isBig == 0) {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_HIT, 0, 0, FALSE);
        } else {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_BIG_HIT, 0, 0, FALSE);
        }
    } else if (sp->framesSinceHit == pP_frameConsts[VIDEO_RATE][7]) {
        if (sp->anim != PP_SPAWNER_ANIM_IDLE) {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_IDLE, 0, 6, TRUE);
        }
    } else {
        if (sp->spitPendingInd != 0 && (sp->spitWindupFrames == 1 || sp->isBig != 0)) {
            int frame = mm_piranhaSpitFrames[0] - pP_frameConsts[VIDEO_RATE][13] - 1;

            if (sp->isBig == 0) {
                pP_PiranhaAimAtPlayer(sp);
            }
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_SPIT, frame, 2, FALSE);
        }
        if (sp->anim == PP_SPAWNER_ANIM_SPIT && sp->animFrames == mm_piranhaSpitFrames[1] - mm_piranhaAnimStartFrames[3]) {
            mm_SetPiranhaAnim(slot, PP_SPAWNER_ANIM_IDLE, 0, 6, TRUE);
            g_Minigame.pP_spawners[slot]._14 = 0.0f;
            g_Minigame.pP_spawners[slot]._0C = 0.0f;
            g_Minigame.pP_spawners[slot].angle = mm_piranhaRestAngles[slot];
        }
    }
}

// .text:0x001189C8 size:0x150 mapped:0x80757A5C
void mm_SetPiranhaAnim(int slot, int kind, int frame, int divisor, u8 flag) {
    void* data;
    PPSpawner* sp = &g_Minigame.pP_spawners[slot];
    ActorObjectEntry* obj = PM_ENTRY(0x82 + slot);
    f32 rate = 0.0f;

    if (divisor != 0) {
        rate = 1.0f / divisor;
    }
    data = PM_ASSETS.animations[2];
    obj->anim = data;
    obj->seqNum = kind;
    obj->frame = 0.0f;
    obj->animPending = 1;
    obj->framePending = data != NULL;
    obj->speedPending = data != NULL;
    obj->blendTime = rate;
    obj->speed = mm_piranhaAnimSpeeds[kind];
    obj->speedPending = 1;
    obj->frame = frame + mm_piranhaAnimStartFrames[kind];
    obj->framePending = 1;
    if (flag) {
        obj->loopAnim = 3;
    } else {
        obj->loopAnim = 2;
    }
    sp->anim = kind;
    sp->animFrames = frame;
}

// .text:0x0011897C size:0x4C mapped:0x80757A10
void mm_SetPiranhaColour(int idx) {
    u8 frame = mm_piranhaColourFrames[g_Minigame.pP_spawners[idx - 0x82].kind];

    idx = idx * sizeof(ActorObjectEntry);
    ((PMMeshA*)pmGetActorAt(idx))->b->c->d[1].frame = frame;
}

// .text:0x0011887C size:0x100 mapped:0x80757910
void mm_PlacePiranhaPipes(void) {
    PMEffect* fx;
    int i;

    for (i = 0; i < 7; i++) {
        fx = &FX(0xE9 + i);
        fx->visible = TRUE;
        if (i < 4) {
            fx->pos.x = pP_fielderStartPositions[i].x;
            fx->pos.y = -pP_fielderStartPositions[i].y;
            fx->pos.z = pP_fielderStartPositions[i].z;
            fx->pos.y = 0.0f;
            applyNonUniformScaleToObject(mm_pipeScales[2], mm_pipeScales[3], mm_pipeScales[2], 0xE9 + i);
            fx->update = mm_SetPipeFrame;
        } else {
            fx->pos.x = pP_spawnerPositions.points[i - 4][0].x;
            fx->pos.y = -pP_spawnerPositions.points[i - 4][0].y;
            fx->pos.z = pP_spawnerPositions.points[i - 4][0].z;
            applyNonUniformScaleToObject(mm_pipeScales[0], mm_pipeScales[1], mm_pipeScales[0], 0xE9 + i);
            fx->update = mm_SetPipeFrame;
        }
    }
}

// .text:0x0011881C size:0x60 mapped:0x807578B0
void mm_SetPipeFrame(int idx) {
    s16 frame;

    if (idx - 0xE9 < 4) {
        frame = mm_pipeTextureFrames[idx - 0xE9];
    } else {
        frame = mm_pipeTextureFrames[4];
    }
    pmGetFirstMesh(idx)->d[1].frame = frame;
}

// .text:0x0011874C size:0xD0 mapped:0x807577E0
void mm_UpdateFlameShadows(void) {
    int i;

    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_STAR_DASH) {
        for (i = 0; i < (s32)ARRAY_SIZE(g_Minigame.sD_fireBarFlames); i++) {
            PMEffect* fx = &FX(i);
            SDFireBarFlame* flame = &g_Minigame.sD_fireBarFlames[i];

            fx->visible = FALSE;
            fx->update = NULL;
            if (flame->active) {
                fx->visible = TRUE;
                fx->pos.x = flame->pos.x;
                fx->pos.z = flame->pos.z;
                fx->pos.y = -0.01f;
                applyNonUniformScaleToObject(mm_flameShadowScales[1], 1.0f, mm_flameShadowScales[1], i);
            }
        }
    }
}

// .text:0x00118614 size:0x138 mapped:0x807576A8
void mm_AddFlameSprites(void) {
    DrawingSceneStruct* node = currentDrawingItem;
    int i;

    addGraphicsElementToScene(node, flameSpriteRecords);
    for (i = 0; i < (s32)ARRAY_SIZE(g_Minigame.sD_fireBarFlames); i++) {
        UI_RECORD((MenuScene*)node, i)->frame = UI_FRAME(2);
    }
    currentDrawingItem->func = mm_UpdateFlameSprites;
}

// .text:0x00118508 size:0x10C mapped:0x8075759C
void mm_UpdateFlameSprites(void) {
    DrawingSceneStruct* node = currentDrawingItem;
    int i;

    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_POSTGAME) {
        removeGraphicsElementFromScene(node);
        removeCurrentDrawingItem();
    } else {
        for (i = 0; i < (s32)ARRAY_SIZE(g_Minigame.sD_fireBarFlames); i++) {
            if (g_Minigame.sD_fireBarFlames[i].active == 0) {
                UI_RECORD((MenuScene*)node, i)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                UI_RECORD((MenuScene*)node, i)->flags |= UI_FLAG_VISIBLE;
                UI_RECORD((MenuScene*)node, i)->pos.x = g_Minigame.sD_fireBarFlames[i].pos.x;
                UI_RECORD((MenuScene*)node, i)->pos.y = -g_Minigame.sD_fireBarFlames[i].pos.y;
                UI_RECORD((MenuScene*)node, i)->pos.z = g_Minigame.sD_fireBarFlames[i].pos.z;
            }
        }
    }
}

// .text:0x001183FC size:0x10C mapped:0x80757490
static inline void pmPlaceMarker(int i) {
    PMEffect* fx = &PM_EFFECTS[0xF0 + i];

    fx->pos.x = pP_fielderStartPositions[i].x;
    fx->pos.y = -pP_fielderStartPositions[i].y;
    fx->pos.z = pP_fielderStartPositions[i].z;
    fx->pos.y = 0.0f;
    fx->pos.z -= mm_playerMarkerZOffset;
    fx->visible = TRUE;
}

void mm_PlacePlayerMarkers(void) {
    int i;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        pmPlaceMarker(i);
    }
}

// .text:0x00118358 size:0xA4 mapped:0x807573EC
void mm_GetPiranhaSpitPos(int slot, VecXYZ* out) {
    sBone* bone = ((Actor*)PM_MODEL(0x82 + slot)->model)->boneArray[17];

    if (slot < 0 || slot > PP_SPAWNER_COUNT - 1) {
        return;
    }
    if (out != NULL) {
        memset(out, 0, sizeof(VecXYZ));
        PSMTXMultVec(bone->forwardMtx, (Vec*)out, (Vec*)out);
        out->y *= -1.0f;
    }
}

// .text:0x00118164 size:0x1F4 mapped:0x807571F8
void mm_UpdateStarDashCoins(void) {
    PMEffect* fx;
    PMEffect* shadow;
    int i;
    int idx;

    for (i = 0; i < MM_COIN_COUNT; i++) {
        idx = 0x82 + i;
        fx = &FX(idx);
        fx->visible = FALSE;
        shadow = &FX(i);
        shadow->visible = FALSE;
        if (g_Minigame.coinState[i] == 1 || g_Minigame.coinState[i] == 3) {
            fx->visible = TRUE;
            fx->pos.x = g_Minigame.coinPos[i].x;
            fx->pos.y = -g_Minigame.coinPos[i].y;
            fx->pos.z = g_Minigame.coinPos[i].z;
            fx->rot.x = 0.0f;
            fx->rot.z = 0.0f;
            applyUniformScaleToObject(2.0f, idx);
            if (g_Minigame.coinFrameCounter[i] <= 1) {
                fx->rot.y = RandomF32_Game_Range(-3.1415927f, 3.1415927f);
            } else if (g_Minigame.coinState[i] == 1) {
                fx->rot.y = radianAngleReduction(0.05f + fx->rot.y);
            } else {
                fx->rot.y = radianAngleReduction(10.0f + fx->rot.y);
            }
            shadow->visible = TRUE;
            shadow->update = NULL;
            shadow->pos.x = g_Minigame.coinPos[i].x;
            shadow->pos.y = -0.05f;
            shadow->pos.z = g_Minigame.coinPos[i].z;
            applyUniformScaleToObject(5.0f, i);
            if (g_Minigame.coinFrameCounter[i] > sD_coinConsts[VIDEO_RATE].lifetimeFrames - 0xB4 && g_Minigame.coinState[i] == 1 &&
                (g_d_GameSettings.FrameCountWhileNotAtMainMenu & 1)) {
                fx->visible = FALSE;
                shadow->visible = FALSE;
            }
            if (g_Minigame.coinState[i] == 3 && (g_d_GameSettings.FrameCountWhileNotAtMainMenu & 1)) {
                fx->visible = FALSE;
                shadow->visible = FALSE;
            }
        }
    }
}

// .text:0x001180A4 size:0xC0 mapped:0x80757138
void mm_UpdateCoinBag(void) {
    PMEffect* fx = PM_EFFECTS;

    fx[100].visible = FALSE;
    fx[0xE6].visible = FALSE;
    if (g_Minigame.sD_coinBag.active == 1) {
        fx[0xE6].visible = TRUE;
        fx[0xE6].pos.x = g_Minigame.sD_coinBag.pos.x;
        fx[0xE6].pos.y = -g_Minigame.sD_coinBag.pos.y;
        fx[0xE6].pos.z = g_Minigame.sD_coinBag.pos.z;
        fx[0xE6].rot.x = 0.0f;
        fx[0xE6].rot.y = 0.0f;
        fx[0xE6].rot.z = 0.0f;
        fx[100].visible = TRUE;
        fx[100].update = NULL;
        fx[100].pos.x = g_Minigame.sD_coinBag.pos.x;
        fx[100].pos.y = -0.05f;
        fx[100].pos.z = g_Minigame.sD_coinBag.pos.z;
        applyUniformScaleToObject(10.0f, 100);
    }
}

// .text:0x00117FC8 size:0xDC mapped:0x8075705C
void mm_UpdateStar(void) {
    PMEffect* fx = &FX(0xE8);

    fx->visible = FALSE;
    FX(0x65).visible = FALSE;
    if (g_Minigame.sD_starActiveInd) {
        fx->visible = TRUE;
        fx->pos.x = g_Minigame.sD_starPos.x;
        fx->pos.y = -g_Minigame.sD_starPos.y;
        fx->pos.z = g_Minigame.sD_starPos.z;
        applyUniformScaleToObject(3.0f, 0xE8);
        if (g_Minigame.sD_starFrames == 0) {
            fx->rot.y = RandomF32_Game_Range(-3.1415927f, 3.1415927f);
        } else {
            fx->rot.y = radianAngleReduction(0.1f + fx->rot.y);
        }
        fx->update = mm_DrawStarGlow;
    }
}

// .text:0x00117B78 size:0x450 mapped:0x80756C0C
void mm_DrawStarGlow(int idx) {
    PMEffect* fx = &FX(idx);
    f32 uv[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
    VecXYZ v[4];
    VecXYZ tmp;
    GXColor color;
    u32 i;
    f32 half = 1.5f;
    f32 sinA;
    f32 cosA;

    pmSetupQuadState();
    v[0].z = v[1].z = half;
    v[0].x = v[3].x = -half;
    v[1].x = v[2].x = half;
    v[2].z = v[3].z = -half;
    for (i = 0; i < 4; i++) {
        memcpy(&tmp, &v[i], sizeof(VecXYZ));
        sinA = sin(-fx->rot.y);
        cosA = cos(-fx->rot.y);
        v[i].x = tmp.x * cosA + tmp.z * -sinA;
        cosA = cos(-fx->rot.y);
        sinA = sin(-fx->rot.y);
        v[i].z = tmp.x * sinA + tmp.z * cosA;
    }
    for (i = 0; i < 4; i++) {
        v[i].x += fx->pos.x;
        v[i].z += fx->pos.z;
    }
    v[0].y = v[1].y = v[2].y = v[3].y = PM_SHADOW_Y;
    color.r = color.g = color.b = 0;
    color.a = 0x9B;
    pmSetupQuadCamera(0x14);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(v[i].x, v[i].y, v[i].z);
        GXColor1u32(BE32(*(u32*)&color));
        GXTexCoord2f32(uv[i * 2], uv[i * 2 + 1]);
    }
}

// .text:0x00117AE4 size:0x94 mapped:0x80756B78
void mm_UpdateFireBarHub(void) {
    PMEffect* fx = PM_EFFECTS;

    fx[0xE7].visible = TRUE;
    fx[0xE7].pos.x = sD_fireBarCenter.x;
    fx[0xE7].pos.z = sD_fireBarCenter.z;
    fx[0xE7].pos.y = 0.0f;
    fx[0xE7].rot.x = 0.0f;
    fx[0xE7].rot.z = 0.0f;
    fx[0xE7].rot.y = shortAngleToRad(ANGLE4K(360) - g_Minigame.sD_fireBarAngles[0]);
    applyUniformScaleToObject(3.0f, 0xE7);
}

// .text:0x001179EC size:0xF8 mapped:0x80756A80
void mm_UpdateThwomps(void) {
    PMEffect* fx;
    SDThwomp* thwomp;
    u32 i;

    for (i = 0; i < 4; i++) {
        fx = &FX(0xE9 + i);
        thwomp = &g_Minigame.sD_thwomps[i];
        fx->visible = FALSE;
        fx->update = NULL;
        if (thwomp->state != SD_THWOMP_STATE_WAIT) {
            fx->visible = TRUE;
            fx->pos.x = thwomp->pos.x;
            fx->pos.y = -thwomp->pos.y;
            fx->pos.z = thwomp->pos.z;
            fx->rot.x = 0.017453292f * thwomp->rot.x;
            fx->rot.y = 0.017453292f * thwomp->rot.y;
            fx->rot.z = 0.017453292f * thwomp->rot.z;
            applyUniformScaleToObject(2.5f, 0xE9 + i);
            fx->update = mm_DrawThwompShadow;
        }
    }
}

// .text:0x00117588 size:0x464 mapped:0x8075661C
void mm_DrawThwompShadow(int idx) {
    PMEffect* fx = &FX(idx);
    SDThwomp* thwomp = &g_Minigame.sD_thwomps[idx - 0xE9];
    f32 uv[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
    f32 scale;
    f32 halfW;
    f32 halfH;
    VecXYZ v[4];
    GXColor color;
    PMModel* model;
    int part;
    int frame;
    int i;

    scale = -fx->pos.y;
    scale = 2.5f * (1.0f - (scale / 2.0f) / sD_thwompConsts[VIDEO_RATE][0]);
    pmSetupQuadState();
    halfW = 2.8f * scale / 2.0f;
    halfH = 2.5f * scale / 2.0f;
    v[0].x = v[3].x = -halfW + fx->pos.x;
    v[0].z = v[1].z = halfH + fx->pos.z;
    v[1].x = v[2].x = halfW + fx->pos.x;
    v[2].z = v[3].z = -halfH + fx->pos.z;
    v[0].y = v[1].y = v[2].y = v[3].y = PM_SHADOW_Y;
    color.r = color.g = color.b = 0;
    color.a = 0x9B;
    pmSetupQuadCamera(0x13);
    GXBegin(GX_QUADS, GX_VTXFMT0, ARRAY_SIZE(v));
    for (i = 0; i < (int)ARRAY_SIZE(v); i++) {
        GXPosition3f32(v[i].x, v[i].y, v[i].z);
        GXColor1u32(BE32(*(u32*)&color));
        GXTexCoord2f32(uv[i * 2], uv[i * 2 + 1]);
    }

    model = PM_MODEL_AT(idx)->model;
    if (thwomp->state == SD_THWOMP_STATE_HOVER || thwomp->state == SD_THWOMP_STATE_RISE) {
        frame = 0;
    } else {
        frame = 1;
    }
    for (part = 0; part < model->count; part++) {
        model->parts[part]->b->c->d[1].frame = frame;
    }
}

// .text:0x00117494 size:0xF4 mapped:0x80756528
void mm_UpdateStarDashPowerup(void) {
    MiniGameStruct* g = &g_Minigame;
    PMEffect* powerup = &FX(0xED);
    PMEffect* shadow = &FX(0x65);

    powerup->visible = FALSE;
    shadow->visible = FALSE;
    powerup->update = NULL;
    if (g->powerup.activeInd) {
        if (g->powerup.timer > 60 || g->powerup.timer % 2 != 0) {
            powerup->visible = TRUE;
            powerup->update = mm_SetPowerupFrame;
            powerup->pos.x = g->powerup.pos.x;
            powerup->pos.y = -g->powerup.pos.y;
            powerup->pos.z = g->powerup.pos.z;
            applyUniformScaleToObject(2.5f, 0xED);
            shadow->visible = TRUE;
            shadow->pos.x = g->powerup.pos.x;
            shadow->pos.y = -0.05f;
            shadow->pos.z = g->powerup.pos.z;
            applyUniformScaleToObject(12.5f, 0x65);
        }
    }
}

// .text:0x0011741C size:0x78 mapped:0x807564B0
void mm_SetPowerupFrame(int idx) {
    PMModel* model;
    s32 frame;
    int i;

    model = PM_MODEL_AT(idx)->model;
    frame = g_Minigame.powerup.activeInd == SD_POWERUP_SPEED_UP ? 0 : 2;
    for (i = 0; i < model->count; i++) {
        model->parts[i]->b->c->d[1].frame = frame;
    }
}

// .text:0x00116B74 size:0x8A8 mapped:0x80755C08
void mm_ResetModels(void) {
    switch (g_Minigame.GameMode_MiniGame) {
    case MINI_GAME_ID_BOBOMB_DERBY:
        mm_ResetPitchingMachine();
        break;
    case MINI_GAME_ID_WALLBALL:
        mm_HideWallBallEffects();
        break;
    case MINI_GAME_ID_BARREL_BATTER:
        mm_ResetPitchingMachine();
        mm_UpdateBarrels();
        break;
    case MINI_GAME_ID_CHAINCHOMP_SPRINT:
        mm_UpdateChainChompItems();
        mm_UpdateStarDashPowerup();
        break;
    case MINI_GAME_ID_STAR_DASH:
        mm_UpdateStarDashCoins();
        mm_UpdateStar();
        mm_ClearFirst40Effects();
        mm_UpdateThwomps();
        mm_UpdateStarDashPowerup();
        break;
    case MINI_GAME_ID_PIRANHA_PANIC:
        mm_UpdatePiranhaBalls();
        mm_ResetPiranhas();
        mm_ClearFirst40Effects();
        mm_PlaceExtraPipes();
        mm_HidePlayerMarkers();
        break;
    }
}

// .text:0x00116B38 size:0x3C mapped:0x80755BCC
void mm_ResetPitchingMachine(void) {
    int idx = 2;

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        idx = 0x1F;
    }
    ((u8*)PM_EFFECTS)[idx * 0x28 + 0x26] = 0;
}

// .text:0x001169D0 size:0x168 mapped:0x80755A64
void mm_HideWallBallEffects(void) {
    pmDisableWallBallEffects();
}

// .text:0x00116840 size:0x190 mapped:0x807558D4
void mm_ResetPiranhas(void) {
    int i;

    for (i = 0; i < PP_SPAWNER_COUNT; i++) {
        PMEffect* fx = &FX(0x82 + i);
        PPSpawner* sp = &g_Minigame.pP_spawners[i];

        fx->visible = FALSE;
        if (sp->mode != PP_SPAWNER_MODE_HIDDEN) {
            fx->visible = TRUE;
            fx->pos.x = sp->pos.x;
            fx->pos.y = -sp->pos.y;
            fx->pos.z = sp->pos.z;
            applyUniformScaleToObject(mm_piranhaScales[0][sp->isBig], 0x82 + i);
            fx->rot.y = mm_piranhaRestAngles[i];
            fx->update = mm_SetPiranhaColour;
            if (sp->modeTimer == 1) {
                mm_SetPiranhaAnim(i, PP_SPAWNER_ANIM_IDLE, 0, 6, TRUE);
                sp->modeTimer++;
            }
        }
    }
}

void mm_PlaceExtraPipes(void) {
    PMEffect* fx;
    int i;

    for (i = 0; i < 7; i++) {
        fx = &FX(0xE9 + i);
        fx->visible = FALSE;
        if (i >= 4) {
            fx->visible = TRUE;
            fx->pos.x = pP_spawnerPositions.points[i - 4][0].x;
            fx->pos.y = -pP_spawnerPositions.points[i - 4][0].y;
            fx->pos.z = pP_spawnerPositions.points[i - 4][0].z;
            applyNonUniformScaleToObject(mm_pipeScales[0], mm_pipeScales[1], mm_pipeScales[0], 0xE9 + i);
            fx->update = mm_SetPipeFrame;
        }
    }
}

void mm_ClearFirst40Effects(void) {
    int i;

    for (i = 0; i < 40; i++) {
        PMEffect* fx = &FX(i);

        fx->visible = FALSE;
        fx->update = NULL;
    }
}

void mm_HidePlayerMarkers(void) {
    FX(0xF0).visible = FALSE;
    FX(0xF1).visible = FALSE;
    FX(0xF2).visible = FALSE;
    FX(0xF3).visible = FALSE;
}
