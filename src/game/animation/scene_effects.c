#include "game/animation/scene_effects.h"
#include "game/animation/firework_point.h"
#include "game/pitching/pitcher_fire_effect.h"
#include "main/model/actor_draw_table.h"
#include "game/pitching/perfect_pitch_gfx.h"
#include "game/batting/star_swing_bowser.h"
#include "game/batting/star_swing_wario_waluigi.h"
#include "main/ui/spani_default.h"
#include "main/file/dvdsys.h"
#include "game/stadium/sta_c4.h"
#include "main/effects/particle_effects.h"
#include "game/batting/charge_effects.h"
#include "game/batting/star_swing_peach_daisy.h"
#include "game/ball/ball_visuals.h"
#include "main/graphics/texture_header.h"
#include "game/minigame/minigame_winner_spotlight.h"
#include "main/effects/hand_foot_effects.h"
#include "main/system/memory_stack.h"
#include "game/math/spline.h"
#define REP_HEADER_DATA_FN getRepHeaderData_sceneEffects
#include "header_rep_data.h"
#include "game/math/vec_math.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/sound/m_sound.h"
#include "game/match_setup/match_loading.h"
#include "main/model/morph_tracks.h"
#include "main/ui/ui_records.h"
#include "main/model/actor_object.h"
#include "C3/control.h"
#include "game/animation/actor_transform.h"
#include "C3/actor.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "Dolphin/stl.h"
#include "stl/math.h"
#include "stl/mem.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/camera_projection.h"
#include "main/graphics/sprt.h"
#include "Dolphin/mtxext.h"
#include "main/file/dvd_cancel.h"
#include "HugeAnimStruct.h"
#include "game/animation/anim_object.h"
#include "game/animation/scene_fx.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/effects/dust.h"
#include "main/graphics/screen_size.h"
#include "C3/geoPalette/geoPalette.h"
#include "game/ball/collision_primitives.h"
#include "game/camera/camera.h"
#include "game/stadium/sta_c1.h"
#include "game/stadium/sta_c2.h"
#include "game/stadium/stadium_framework.h"
#include "main/effects/frame_effect_hooks.h"
#include "main/graphics/graphic.h"
#include "main/graphics/shadow_blob.h"
#include "main/model/model.h"
#include "main/system/main.h"
#include "main/system/sub.h"
#include "main/text/text.h"
#include "C3/actor/act.h"
#include "C3/anim.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"

/* MSL declares fabs as an inline function; stl/math.h maps it straight onto the
 * __fabs intrinsic, which allocates registers differently. */
#ifdef __MWERKS__
#undef fabs
static inline f64 fabs(f64 x) {
    return __fabs(x);
}
#endif

SceneFx g_SceneEffects;
typedef struct _SceneParticle {
    /*0x000*/ struct _SceneParticle* next;
    /*0x004*/ f32 x;
    /*0x008*/ f32 y;
    /*0x00C*/ f32 scale; // also the draw order: sceneParticle_sortByDepth
    /*0x010*/ f32 velX;
    /*0x014*/ f32 velY;
    /*0x018*/ f32 velZ;
    /*0x01C*/ f32 rotX;
    /*0x020*/ f32 rotY;
    /*0x024*/ f32 rotZ;
    /*0x028*/ f32 rotSpeedX;
    /*0x02C*/ f32 rotSpeedY;
    /*0x030*/ f32 rotSpeedZ;
    /*0x034*/ u8 _034[0x4];
    /*0x038*/ f32 width;
    /*0x03C*/ f32 height;
    /*0x040*/ union {
        u32 colorFront; // RGBA
        u8 colorFrontRGBA[4];
    };
    /*0x044*/ union {
        u32 colorBack; // RGBA
        u8 colorBackRGBA[4];
    };
    /*0x048*/ s16 startDelay; // frames until it starts moving
    /*0x04A*/ s16 index;
} SceneParticle; // size: 0x4C
typedef struct _SceneNode {
    /*0x000*/ u8 _000[0x14];
    /*0x014*/ u16 idxA;
    /*0x016*/ u16 idxB;
    /*0x018*/ s16 frame;
    /*0x01A*/ u8 _pad1A[0x26];
} SceneNode; // size: 0x40


// MWCC lays .bss statics out in reverse declaration order.
static u8 lbl_3_bss_9D00[0x20];
static s16 lbl_3_bss_9CFE;
static s16 batterSwingTrailSkipFrame;
static VecXYZ batterSwingTrailLastPoint[2];
static VecXYZ batterSwingTrailPoints[2][18];
static VecXYZ sunViewPos[37];
static VecXYZ sunFlareAxis;
static u32 fireworkColorSeed;
static f32 footprintDirX;
static s32 contactBurstSolidWhite;
static u8 batterSwingTrailState;
static s32 batterSwingTrailAlpha;
static s16 batterSwingTrailFrame;
static s16 batterSwingTrailPointCount;
static u8 lbl_3_bss_9950;
typedef void (*SceneAnimHook)(int);

typedef enum _HUD_KEY_TYPE {
    HUD_KEY_TYPE_LINEAR = 0,
    HUD_KEY_TYPE_COSINE = 1, // a half wave around the value, see spriteAnim_interpKeys
} HUD_KEY_TYPE;

// The index into HudNode.ch, count and index. spriteAnim_evalNode reads each channel into one part of the node's matrix; ALPHA is the value it returns.
typedef enum _HUD_NODE_CHANNEL {
    HUD_NODE_CHANNEL_SCALE_X = 0,
    HUD_NODE_CHANNEL_SCALE_Y = 1,
    HUD_NODE_CHANNEL_TRANSLATE_X = 2,
    HUD_NODE_CHANNEL_TRANSLATE_Y = 3,
    HUD_NODE_CHANNEL_TRANSLATE_Z = 4,
    HUD_NODE_CHANNEL_ROTATE_Y = 5,
    HUD_NODE_CHANNEL_ROTATE_Z = 6,
    HUD_NODE_CHANNEL_ALPHA = 7,
} HUD_NODE_CHANNEL;

// batterSwingTrailState. HOLD is what the FADE_IN case sets (state + 1) once the trail is fully opaque. The switch has no case for HOLD, so the trail stays drawn until batterSwingTrail_fadeOut sets FADE_OUT.
typedef enum _BATTER_SWING_TRAIL_STATE {
    BATTER_SWING_TRAIL_STATE_INIT = 0,
    BATTER_SWING_TRAIL_STATE_FADE_IN = 1,
    BATTER_SWING_TRAIL_STATE_HOLD = 2,
    BATTER_SWING_TRAIL_STATE_FADE_OUT = 3,
} BATTER_SWING_TRAIL_STATE;
#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])
#define ANIM_POOL(i) ((AnimObject*)hugeAnimStruct.pool[i])

typedef struct _SunLayerSet {
    SunLayer layers[10];
} SunLayerSet;
#define CONTACT_BURST_RING_COUNT 96 // points on the ring of one contact burst
typedef struct _ContactWordBuf {
    /*0x000*/ u32 _000;
    /*0x004*/ void (*draw)(struct _ContactWordBuf* buf);
    /*0x008*/ Mtx view;
    /*0x038*/ VecXYZ pos;
    /*0x044*/ s32 count;
    /*0x048*/ f32 invZoom;
    /*0x04C*/ f32 ring[CONTACT_BURST_RING_COUNT][2];
} ContactWordBuf; // size: 0x34C

typedef struct _ContactWordNode {
    /*0x00*/ u8 _00[0x10];
    /*0x10*/ s16 state;
    /*0x12*/ u8 _12[2];
    /*0x14*/ VecXYZ pos;
    /*0x20*/ s32 count;
    /*0x24*/ ContactWordBuf* buf;
} ContactWordNode;
typedef struct _HudKey {
    /*0x00*/ f32 value;
    /*0x04*/ f32 amp;
    /*0x08*/ u16 type : 4;
    /*0x08*/ u16 frame : 12;
    /*0x0A*/ u8 rising;
    /*0x0B*/ u8 flags;
} HudKey; // size: 0xC

typedef struct _HudNode {
    /*0x00*/ f32 x;
    /*0x04*/ f32 y;
    /*0x08*/ f32 w;
    /*0x0C*/ f32 h;
    /*0x10*/ u16 texture;
    /*0x12*/ u16 subTexture;
    /*0x14*/ HudKey* ch[8];
    /*0x34*/ u8 count[8];
    /*0x3C*/ u8 index[8];
} HudNode; // size: 0x44

typedef struct _HudObj {
    /*0x00*/ HudNode* nodes;
    /*0x04*/ void** textures;
    /*0x08*/ s32 count;
    /*0x0C*/ u8 _0C[4];
    /*0x10*/ f32 frame;
    /*0x14*/ f32 time;
} HudObj;

typedef f32 (*HudEvalFn)(HudNode* node, int frame, Mtx out, f32 t);
typedef struct _SceneEffect {
    /*0x00*/ u8 _00[0xC];
    /*0x0C*/ SceneParticle* head;
    /*0x10*/ u8 _10[4];
    /*0x14*/ u16 _14flags : 4;
    /*0x14*/ u16 count : 12;
} SceneEffect;
typedef struct _SceneSortEntry {
    SceneParticle* p;
    f32 depth;
} SceneSortEntry;
typedef struct _SunSpriteVtx {
    /*0x00*/ VecXYZ pos;
    /*0x0C*/ u32 color;
    /*0x10*/ s16 u;
    /*0x12*/ s16 v;
} SunSpriteVtx; // size: 0x14
typedef struct _SceneUiRecord {
    /*0x000*/ u8 _000[0x48];
    /*0x048*/ f32 x;
    /*0x04C*/ f32 y;
    /*0x050*/ f32 z;
    /*0x054*/ u32 flags;
    /*0x058*/ u32 rgba;
    /*0x05C*/ u32 frame;
    /*0x060*/ u8 _060[0x9];
    /*0x069*/ u8 playMode;
    /*0x06A*/ u8 _06A[0x56];
} SceneUiRecord; // size: 0xC0

#define UI_REC(k) ((SceneUiRecord*)graphicsRelatedArray[node->idxA + (k)].object)
typedef struct _SceneBone {
    /*0x00*/ u8 _00[0xEC];
    /*0xEC*/ MtxPtr worldMtx;
} SceneBone;

typedef struct _SceneBoneList {
    /*0x00*/ u8 _00[0x18];
    /*0x18*/ SceneBone** bones;
    /*0x1C*/ u8 _1C[0x98 - 0x1C];
    /*0x98*/ u8 drawFlags;
} SceneBoneList;

typedef struct _SceneAnimModel {
    /*0x00*/ SceneBoneList* list;
} SceneAnimModel;


typedef void (*SceneStarFn)(void* arg);


static u8 stadiumFootprintsEnabled[8] = {
    0, 0, 1, 0, 0, 0, 0, 0,
};

static u8 stadiumFootprintColors[24] = {
    0, 0, 0,
    0, 0, 0,
    92, 64, 22,
    0, 0, 0,
    0, 0, 0,
    0, 0, 0,
    0, 0, 0,
    0, 0, 0,
};

static f32 footprintSizes[][2] = {
    { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.5f, 1.5f }, { 0.6f, 0.6f }, { 0.5f, 0.5f }, { 0.5f, 0.5f },
    { 1.4f, 1.4f }, { 0.5f, 0.5f }, { 0.5f, 0.5f }, { 1.5f, 1.5f }, { 1.2f, 1.2f }, { 1.2f, 1.2f },
    { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.0f, 1.0f }, { 1.2f, 1.2f }, { 1.3f, 1.3f }, { 1.3f, 1.3f },
    { 1.0f, 1.0f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f },
    { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f },
    { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f },
    { 1.2f, 1.2f }, { 1.0f, 1.0f }, { 1.4f, 1.4f }, { 0.7f, 0.7f }, { 1.2f, 1.2f }, { 1.2f, 1.2f },
    { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.3f, 1.3f }, { 1.3f, 1.3f }, { 1.3f, 1.3f }, { 1.3f, 1.3f },
    { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f }, { 1.2f, 1.2f },
};
CHECK_ROWS(footprintSizes, NUM_CHOOSABLE_CHARACTERS);

static u8 effectFileObjectTypes[6] = {
    1, 0, 0, 1, 2, 1,
};

static MatchFileDescriptor teamStarModelFileDescriptorGame = { ASSET_PROP_TEAM_STAR };

static SceneStarFn effectFileReadyCallbacks[55] = {
    fireEffect_initTexture, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL,
};

static UIRecordDescriptor contactWordRecords[12] = {
    { 0, 0x14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 4, 0.015f, TRUE, 1, 0 },
    { 0, 0x14, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 4, 0.015f, TRUE, 1, 0 },
    { 0, 0x13, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 4, 0.015f, TRUE, 1, 0 },
    { 0, 0x12, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 4, 0.015f, TRUE, 1, 0 },
    { 0, 0x10, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 4, 0.0f, FALSE, 0, 0 },
    { 0, 0xE, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 4, 0.0f, FALSE, 0, 0 },
    { 0, 0xF, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 4, 0.0f, FALSE, 0, 0 },
    { 0, 0x10, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 4, 0.0f, FALSE, 0, 0 },
    { 0, 0xE, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 4, 0.0f, FALSE, 0, 0 },
    { 0, 0xF, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 4, UI_NO_PARENT, 4, 0.0f, FALSE, 0, 0 },
    { 0, 0x16, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 4, 0.05f, TRUE, 0, 0 },
    { UI_DESC_END },
};

static MatchFileDescriptor contactWordModelsFileDescriptor = { ASSET_PROP_CONTACT_WORDS };

static s32 batterSwingTrailParams[9] = {
    0, -30000, 0, 0, -180000, 0,
    25, 9, 0,
};

static ContactWordBuf contactBurstBuffers[4] = {
    { 0, contactBurst_draw },
    { 0, contactBurst_draw },
    { 0, contactBurst_draw },
    { 0, contactBurst_draw },
};

static s32 contactBurstFlipY = -1;

static SunLayerSet sunLayers[15] = {
    { {
        { { 0.0f, 1.0f, 115.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 135.0f }, 0, 1, 0 },
        { { 0.26f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.66f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.88f, 1.0f, 40.0f }, 2, 2, 0 },
        { { 0.0f, 1.125f, 70.0f }, 0, 3, 0 },
        { { 0.0f, 1.0f, 80.0f }, 3, 3, 0 },
        { { 260.0f, -250.0f, -450.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 0.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 100.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { 300.0f, -200.0f, 300.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 60.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 40.0f }, 0, 1, 0 },
        { { 0.26f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.66f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.88f, 1.0f, 40.0f }, 2, 2, 0 },
        { { 0.0f, 2.0f, 30.0f }, 0, 3, 0 },
        { { 0.0f, 1.0f, 40.0f }, 3, 3, 0 },
        { { -184.0f, -100.0f, -64.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 100.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 100.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { -300.0f, -200.0f, 300.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 50.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 40.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 100.0f }, 3, 3, 0 },
        { { 120.0f, -108.0f, 370.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { -0.5f, 1.0f, 15.0f }, 0, 2, 1 },
        { { 0.0f, 1.0f, 80.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 8.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 8.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 25.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { -180.0f, -175.0f, 9.5f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 0.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 100.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { 300.0f, -200.0f, 300.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 0.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 135.0f }, 0, 1, 0 },
        { { 0.26f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.66f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.88f, 1.0f, 40.0f }, 2, 2, 0 },
        { { 0.0f, 1.125f, 70.0f }, 0, 3, 0 },
        { { 0.0f, 1.0f, 80.0f }, 3, 3, 0 },
        { { 260.0f, -250.0f, -450.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 0.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 100.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { 300.0f, -200.0f, 300.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 60.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 40.0f }, 0, 1, 0 },
        { { 0.26f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.66f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.88f, 1.0f, 40.0f }, 2, 2, 0 },
        { { 0.0f, 2.0f, 30.0f }, 0, 3, 0 },
        { { 0.0f, 1.0f, 40.0f }, 3, 3, 0 },
        { { -184.0f, -100.0f, -64.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 100.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 100.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { -300.0f, -200.0f, 300.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 50.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 40.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 100.0f }, 3, 3, 0 },
        { { 120.0f, -108.0f, 370.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { -0.5f, 1.0f, 15.0f }, 0, 2, 1 },
        { { 0.0f, 1.0f, 80.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 8.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 8.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 25.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { -180.0f, -175.0f, 9.5f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 0.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 100.0f }, 0, 1, 1 },
        { { 0.2f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.6f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.7f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.9f, 1.0f, 30.0f }, 2, 2, 0 },
        { { 0.0f, 1.0f, 110.0f }, 3, 3, 0 },
        { { 300.0f, -200.0f, 300.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
    { {
        { { 0.0f, 1.0f, 115.0f }, 0, 0, 1 },
        { { 0.0f, 1.0f, 135.0f }, 0, 1, 0 },
        { { 0.26f, 1.0f, 15.0f }, 1, 2, 0 },
        { { 0.4f, 1.0f, 10.0f }, 1, 2, 0 },
        { { 0.66f, 1.0f, 20.0f }, 1, 2, 0 },
        { { 0.88f, 1.0f, 40.0f }, 2, 2, 0 },
        { { 0.0f, 1.125f, 70.0f }, 0, 3, 0 },
        { { 0.0f, 1.0f, 80.0f }, 3, 3, 0 },
        { { 260.0f, -250.0f, -450.0f }, 0, 4, 0 },
        { { 0.0f, 0.0f, 0.0f }, 0, 0, 0 },
    } },
};

static f32 footprintDirZ = -1.0f;

static s32 lbl_3_data_12CB8[13] = {
    0, 0, 2, 80000, 30000, 78000,
    50, 5, 109000, 101000, 40, 12800000,
    8000000,
};

// Only the demos have code that uses this one.
static SkidMarkParams footSkidMarkParams = { NULL, 0, 40000, 128, 64 };

/* Firework shapes. debug/character_viewer.c has a copy. */
static FireworkPoint fireworkPoints0[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint fireworkPoints1[81] = {
    {0x8050, 0x8000, 0x8000, 0x8000}, {0, 0x5DAB, 0x5319, 0x3E5A}, {0, 0x8000, 0x386E, 0x3E5A}, {0, 0x5772, 0x28ED, 0x3E5A},
    {0, 0x48CC, 0, 0x3E5A}, {0, 0x2D7F, 0x21DA, 0x3E5A}, {0, 0x0223, 0x2335, 0x3E5A}, {0, 0x19CA, 0x47A8, 0x3E5A},
    {0, 0x0DAC, 0x7165, 0x3E5A}, {0, 0x3791, 0x6618, 0x3E5A}, {0, 0x5B76, 0x7E83, 0x3E5A}, {0, 0x17D1, 0x2287, 0x3E5A},
    {0, 0x0DF6, 0x356D, 0x3E5A}, {0, 0x5021, 0x1475, 0x3E5A}, {0, 0x3B26, 0x10EB, 0x3E5A}, {0, 0x6ED5, 0x45C2, 0x3E5A},
    {0, 0x6BBA, 0x30AE, 0x3E5A}, {0, 0x4982, 0x724E, 0x3E5A}, {0, 0x5C92, 0x68CD, 0x3E5A}, {0, 0x13BA, 0x5C86, 0x3E5A},
    {0, 0x229E, 0x6BBD, 0x3E5A}, {0, 0x22AA, 0x222F, 0x3E5A}, {0, 0x0CFC, 0x22DD, 0x3E5A}, {0, 0x13E1, 0x3E8A, 0x3E5A},
    {0, 0x080C, 0x2C52, 0x3E5A}, {0, 0x53C9, 0x1EB1, 0x3E5A}, {0, 0x4C75, 0x0A3C, 0x3E5A}, {0, 0x3451, 0x1964, 0x3E5A},
    {0, 0x41F7, 0x0875, 0x3E5A}, {0, 0x6640, 0x4C6F, 0x3E5A}, {0, 0x776A, 0x3F18, 0x3E5A}, {0, 0x6198, 0x2CCC, 0x3E5A},
    {0, 0x75DD, 0x348C, 0x3E5A}, {0, 0x4089, 0x6C31, 0x3E5A}, {0, 0x527A, 0x7867, 0x3E5A}, {0, 0x5D1D, 0x5DF4, 0x3E5A},
    {0, 0x5C04, 0x73A8, 0x3E5A}, {0, 0x10B3, 0x66F6, 0x3E5A}, {0, 0x16C4, 0x5217, 0x3E5A}, {0, 0x2D16, 0x68E9, 0x3E5A},
    {0, 0x1826, 0x6E91, 0x3E5A}, {1, 0x50ED, 0x4C34, 0x3E5A}, {1, 0x65A1, 0x3C1F, 0x3E5A}, {1, 0x4D2D, 0x32C3, 0x3E5A},
    {1, 0x4457, 0x1A14, 0x3E5A}, {1, 0x33DF, 0x2E81, 0x3E5A}, {1, 0x19B7, 0x2F51, 0x3E5A}, {1, 0x27FC, 0x454E, 0x3E5A},
    {1, 0x20AD, 0x5E7A, 0x3E5A}, {1, 0x39F0, 0x57A8, 0x3E5A}, {1, 0x4F98, 0x6665, 0x3E5A}, {1, 0x26CC, 0x2EE8, 0x3E5A},
    {1, 0x20DB, 0x3A4E, 0x3E5A}, {1, 0x48C1, 0x266C, 0x3E5A}, {1, 0x3C1A, 0x244B, 0x3E5A}, {1, 0x5B48, 0x4429, 0x3E5A},
    {1, 0x5966, 0x3771, 0x3E5A}, {1, 0x44C3, 0x5F05, 0x3E5A}, {1, 0x5043, 0x594C, 0x3E5A}, {1, 0x2453, 0x51E4, 0x3E5A},
    {1, 0x2D4F, 0x5B12, 0x3E5A}, {1, 0x2D54, 0x2EB4, 0x3E5A}, {1, 0x2042, 0x2F1D, 0x3E5A}, {1, 0x246A, 0x3FCE, 0x3E5A},
    {1, 0x1D49, 0x34D1, 0x3E5A}, {1, 0x4AF8, 0x2C99, 0x3E5A}, {1, 0x468C, 0x2042, 0x3E5A}, {1, 0x37FC, 0x2965, 0x3E5A},
    {1, 0x4037, 0x1F2E, 0x3E5A}, {1, 0x561B, 0x4830, 0x3E5A}, {1, 0x6073, 0x4023, 0x3E5A}, {1, 0x534A, 0x351A, 0x3E5A},
    {1, 0x5F85, 0x39C8, 0x3E5A}, {1, 0x3F59, 0x5B57, 0x3E5A}, {1, 0x4A2F, 0x62B6, 0x3E5A}, {1, 0x5098, 0x52C1, 0x3E5A},
    {1, 0x4FED, 0x5FD7, 0x3E5A}, {1, 0x227F, 0x5830, 0x3E5A}, {1, 0x2628, 0x4B97, 0x3E5A}, {1, 0x33A1, 0x595D, 0x3E5A},
    {1, 0x26FD, 0x5CC8, 0x3E5A},
};

static FireworkPoint fireworkPoints2[81] = {
    {0x8050, 0x8000, 0x8000, 0x8000}, {0, 0x6120, 0x3828, 0x3C7E}, {0, 0x69EF, 0x0F41, 0x3C7E}, {0, 0x4273, 0x1CE8, 0x3C7E},
    {0, 0x1E50, 0x07CA, 0x3C7E}, {0, 0x1F20, 0x31A5, 0x3C7E}, {0, 0, 0x4D7A, 0x3C7E}, {0, 0x27FC, 0x59B8, 0x3C7E},
    {0, 0x38E2, 0x7FFF, 0x3C7E}, {0, 0x50C6, 0x5DBE, 0x3C7E}, {0, 0x7A5A, 0x598A, 0x3C7E}, {0, 0x0F90, 0x3F91, 0x3C7E},
    {0, 0x13FE, 0x539A, 0x3C7E}, {0, 0x3060, 0x1259, 0x3C7E}, {0, 0x1EB8, 0x1CB9, 0x3C7E}, {0, 0x6589, 0x23B4, 0x3C7E},
    {0, 0x562F, 0x1613, 0x3C7E}, {0, 0x6591, 0x5BA4, 0x3C7E}, {0, 0x6DBF, 0x48DA, 0x3C7E}, {0, 0x306E, 0x6CDC, 0x3C7E},
    {0, 0x44D4, 0x6EDD, 0x3C7E}, {0, 0x1758, 0x389B, 0x3C7E}, {0, 0x07C8, 0x4684, 0x3C7E}, {0, 0x1DFC, 0x56A8, 0x3C7E},
    {0, 0x09FD, 0x508A, 0x3C7E}, {0, 0x3968, 0x17A2, 0x3C7E}, {0, 0x2758, 0x0D13, 0x3C7E}, {0, 0x1EEC, 0x272F, 0x3C7E},
    {0, 0x1E84, 0x1240, 0x3C7E}, {0, 0x6353, 0x2DEE, 0x3C7E}, {0, 0x67BC, 0x197A, 0x3C7E}, {0, 0x4C50, 0x197D, 0x3C7E},
    {0, 0x600F, 0x12AB, 0x3C7E}, {0, 0x5B2C, 0x5CB0, 0x3C7E}, {0, 0x6FF7, 0x5A98, 0x3C7E}, {0, 0x6770, 0x4081, 0x3C7E},
    {0, 0x740E, 0x5131, 0x3C7E}, {0, 0x34A8, 0x766F, 0x3C7E}, {0, 0x2C36, 0x634B, 0x3C7E}, {0, 0x4ACC, 0x664E, 0x3C7E},
    {0, 0x3EDA, 0x7770, 0x3C7E}, {1, 0x5377, 0x3AF4, 0x3C7E}, {1, 0x58C7, 0x2249, 0x3C7E}, {1, 0x40F4, 0x2A87, 0x3C7E},
    {1, 0x2B2B, 0x1DCB, 0x3C7E}, {1, 0x2BA8, 0x3709, 0x3C7E}, {1, 0x18DF, 0x47D1, 0x3C7E}, {1, 0x30FF, 0x4F34, 0x3C7E},
    {1, 0x3B30, 0x664B, 0x3C7E}, {1, 0x499A, 0x51A1, 0x3C7E}, {1, 0x62AD, 0x4F19, 0x3C7E}, {1, 0x2244, 0x3F6D, 0x3C7E},
    {1, 0x24EF, 0x4B83, 0x3C7E}, {1, 0x360E, 0x2427, 0x3C7E}, {1, 0x2B69, 0x2A69, 0x3C7E}, {1, 0x561F, 0x2EA0, 0x3C7E},
    {1, 0x4CDE, 0x2668, 0x3C7E}, {1, 0x5625, 0x505B, 0x3C7E}, {1, 0x5B13, 0x4508, 0x3C7E}, {1, 0x3619, 0x5ABE, 0x3C7E},
    {1, 0x4265, 0x5BF6, 0x3C7E}, {1, 0x26F6, 0x3B3B, 0x3C7E}, {1, 0x1D91, 0x439F, 0x3C7E}, {1, 0x2AF7, 0x4D5B, 0x3C7E},
    {1, 0x1EE7, 0x49AA, 0x3C7E}, {1, 0x3B82, 0x2756, 0x3C7E}, {1, 0x309C, 0x20F9, 0x3C7E}, {1, 0x2B88, 0x30B8, 0x3C7E},
    {1, 0x2B49, 0x241A, 0x3C7E}, {1, 0x54C9, 0x34C9, 0x3C7E}, {1, 0x5772, 0x2874, 0x3C7E}, {1, 0x46E9, 0x2877, 0x3C7E},
    {1, 0x52D3, 0x2458, 0x3C7E}, {1, 0x4FDE, 0x50FF, 0x3C7E}, {1, 0x5C69, 0x4FBA, 0x3C7E}, {1, 0x5743, 0x3FFE, 0x3C7E},
    {1, 0x5EE0, 0x4A0F, 0x3C7E}, {1, 0x38A3, 0x6085, 0x3C7E}, {1, 0x338C, 0x54FB, 0x3C7E}, {1, 0x45FE, 0x56CB, 0x3C7E},
    {1, 0x3EC9, 0x6120, 0x3C7E},
};

static FireworkPoint fireworkPoints3[81] = {
    {0x8050, 0x8000, 0x8000, 0x8000}, {0, 0x5C78, 0x29EB, 0x3AC7}, {0, 0x56B2, 0, 0x3AC7}, {0, 0x35E3, 0x1AA4, 0x3AC7},
    {0, 0x0C40, 0x1313, 0x3AC7}, {0, 0x1B81, 0x3A90, 0x3AC7}, {0, 0x078B, 0x5FC6, 0x3AC7}, {0, 0x31C6, 0x5D95, 0x3AC7},
    {0, 0x4F13, 0x7C1D, 0x3AC7}, {0, 0x59EF, 0x534B, 0x3AC7}, {0, 0x8000, 0x40EC, 0x3AC7}, {0, 0x1185, 0x4D2C, 0x3AC7},
    {0, 0x1CA9, 0x5EAF, 0x3AC7}, {0, 0x2110, 0x16DA, 0x3AC7}, {0, 0x13DF, 0x26D1, 0x3AC7}, {0, 0x5994, 0x14F6, 0x3AC7},
    {0, 0x4649, 0x0D52, 0x3AC7}, {0, 0x6CF7, 0x4A1C, 0x3AC7}, {0, 0x6E3B, 0x356D, 0x3AC7}, {0, 0x406D, 0x6CD9, 0x3AC7},
    {0, 0x5481, 0x67B5, 0x3AC7}, {0, 0x1682, 0x43DE, 0x3AC7}, {0, 0x0C88, 0x567B, 0x3AC7}, {0, 0x2738, 0x5E22, 0x3AC7},
    {0, 0x121A, 0x5F39, 0x3AC7}, {0, 0x2B7B, 0x18BE, 0x3AC7}, {0, 0x16A8, 0x14F6, 0x3AC7}, {0, 0x17AF, 0x30B2, 0x3AC7},
    {0, 0x1010, 0x1CF1, 0x3AC7}, {0, 0x5B06, 0x1F72, 0x3AC7}, {0, 0x5824, 0x0A7B, 0x3AC7}, {0, 0x3E18, 0x13FB, 0x3AC7},
    {0, 0x4E7E, 0x06A9, 0x3AC7}, {0, 0x6372, 0x4EB2, 0x3AC7}, {0, 0x767A, 0x4582, 0x3AC7}, {0, 0x655B, 0x2FAC, 0x3AC7},
    {0, 0x771D, 0x3B2B, 0x3AC7}, {0, 0x47C1, 0x747B, 0x3AC7}, {0, 0x391B, 0x6537, 0x3AC7}, {0, 0x5737, 0x5D7F, 0x3AC7},
    {0, 0x51C9, 0x71E9, 0x3AC7}, {1, 0x5075, 0x3150, 0x3AC7}, {1, 0x4CF8, 0x1807, 0x3AC7}, {1, 0x392E, 0x2818, 0x3AC7},
    {1, 0x2012, 0x2387, 0x3AC7}, {1, 0x2945, 0x3B5A, 0x3AC7}, {1, 0x1D3B, 0x51CB, 0x3AC7}, {1, 0x36B5, 0x5077, 0x3AC7},
    {1, 0x485F, 0x62E2, 0x3AC7}, {1, 0x4EEC, 0x4A45, 0x3AC7}, {1, 0x65E2, 0x3F2F, 0x3AC7}, {1, 0x233F, 0x4691, 0x3AC7},
    {1, 0x29F8, 0x5123, 0x3AC7}, {1, 0x2CA0, 0x25D0, 0x3AC7}, {1, 0x24AB, 0x2F6F, 0x3AC7}, {1, 0x4EB8, 0x24AB, 0x3AC7},
    {1, 0x4315, 0x200F, 0x3AC7}, {1, 0x5A66, 0x44B9, 0x3AC7}, {1, 0x5B2A, 0x383E, 0x3AC7}, {1, 0x3F8A, 0x59AD, 0x3AC7},
    {1, 0x4BA7, 0x5694, 0x3AC7}, {1, 0x2642, 0x40F7, 0x3AC7}, {1, 0x203C, 0x4C2E, 0x3AC7}, {1, 0x3057, 0x50CD, 0x3AC7},
    {1, 0x239A, 0x5176, 0x3AC7}, {1, 0x32E9, 0x26F3, 0x3AC7}, {1, 0x2658, 0x24AB, 0x3AC7}, {1, 0x26F8, 0x3564, 0x3AC7},
    {1, 0x225F, 0x297C, 0x3AC7}, {1, 0x4F95, 0x2AFC, 0x3AC7}, {1, 0x4DD8, 0x1E58, 0x3AC7}, {1, 0x3E20, 0x2413, 0x3AC7},
    {1, 0x4806, 0x1C0B, 0x3AC7}, {1, 0x54AA, 0x477F, 0x3AC7}, {1, 0x6024, 0x41F5, 0x3AC7}, {1, 0x55CF, 0x34C7, 0x3AC7},
    {1, 0x6088, 0x3BB8, 0x3AC7}, {1, 0x43F4, 0x5E49, 0x3AC7}, {1, 0x3B20, 0x5513, 0x3AC7}, {1, 0x4D48, 0x506C, 0x3AC7},
    {1, 0x4A03, 0x5CBB, 0x3AC7},
};

static FireworkPoint fireworkPoints4[67] = {
    {0x8042, 0x8000, 0x8000, 0x8000}, {0, 0x4154, 0x3EAB, 0x0104}, {0, 0x78D3, 0x5C74, 0x4000}, {0, 0x5F1D, 0x072C, 0x4000},
    {0, 0x09D5, 0x20E2, 0x4000}, {0, 0x238B, 0x762A, 0x4000}, {0, 0x4154, 0x3EAB, 0x7EFB}, {0, 0x5691, 0x4A11, 0x05CF},
    {0, 0x6892, 0x53BB, 0x1376}, {0, 0x7499, 0x5A30, 0x27E5}, {0, 0x4CBA, 0x296E, 0x05CF}, {0, 0x5664, 0x176D, 0x1376},
    {0, 0x5CD9, 0x0B66, 0x27E5}, {0, 0x2C17, 0x3345, 0x05CF}, {0, 0x1A16, 0x299B, 0x1376}, {0, 0x0E0E, 0x2326, 0x27E5},
    {0, 0x35EE, 0x53E8, 0x05CF}, {0, 0x2C44, 0x65E9, 0x1376}, {0, 0x25CF, 0x71F1, 0x27E5}, {0, 0x5691, 0x4A11, 0x7A30},
    {0, 0x6892, 0x53BB, 0x6C89}, {0, 0x7499, 0x5A30, 0x581A}, {0, 0x4CBA, 0x296E, 0x7A30}, {0, 0x5664, 0x176D, 0x6C89},
    {0, 0x5CD9, 0x0B66, 0x581A}, {0, 0x2C17, 0x3345, 0x7A30}, {0, 0x1A16, 0x299B, 0x6C89}, {0, 0x0E0E, 0x2326, 0x581A},
    {0, 0x35EE, 0x53E8, 0x7A30}, {0, 0x2C44, 0x65E9, 0x6C89}, {0, 0x25CF, 0x71F1, 0x581A}, {0, 0x8000, 0x44F3, 0x4000},
    {0, 0x7DA2, 0x2C7D, 0x4000}, {0, 0x7216, 0x16CC, 0x4000}, {0, 0x479C, 0, 0x4000}, {0, 0x2F26, 0x025D, 0x4000},
    {0, 0x1974, 0x0DE9, 0x4000}, {0, 0x02A8, 0x3863, 0x4000}, {0, 0x0506, 0x50D9, 0x4000}, {0, 0x1092, 0x668B, 0x4000},
    {0, 0x3B0C, 0x7D57, 0x4000}, {0, 0x5382, 0x7AF9, 0x4000}, {0, 0x6933, 0x6F6D, 0x4000}, {0, 0x6425, 0x342C, 0x0C92},
    {0, 0x782D, 0x3D99, 0x210E}, {0, 0x6FA1, 0x213F, 0x210E}, {0, 0x36D5, 0x1BDA, 0x0C92}, {0, 0x4042, 0x07D2, 0x210E},
    {0, 0x23E8, 0x105E, 0x210E}, {0, 0x1E83, 0x492A, 0x0C92}, {0, 0x0A7B, 0x3FBD, 0x210E}, {0, 0x1307, 0x5C17, 0x210E},
    {0, 0x4BD3, 0x617C, 0x0C92}, {0, 0x4266, 0x7584, 0x210E}, {0, 0x5EC0, 0x6CF8, 0x210E}, {0, 0x6425, 0x342C, 0x736D},
    {0, 0x6FA1, 0x213F, 0x5EF1}, {0, 0x782D, 0x3D99, 0x5EF1}, {0, 0x36D5, 0x1BDA, 0x736D}, {0, 0x23E8, 0x105E, 0x5EF1},
    {0, 0x4042, 0x07D2, 0x5EF1}, {0, 0x1E83, 0x492A, 0x736D}, {0, 0x1307, 0x5C17, 0x5EF1}, {0, 0x0A7B, 0x3FBD, 0x5EF1},
    {0, 0x4BD3, 0x617C, 0x736D}, {0, 0x5EC0, 0x6CF8, 0x5EF1}, {0, 0x4266, 0x7584, 0x5EF1},
};

static FireworkPoint fireworkPoints5[43] = {
    {0x802A, 0x8000, 0x8000, 0x8000}, {0, 0x4066, 0x3F99, 0x00B9}, {0, 0x6033, 0x0C25, 0x53F9}, {0, 0x0CF3, 0x2BF1, 0x2085},
    {0, 0x73DA, 0x2BF1, 0x2085}, {0, 0x209A, 0x0C25, 0x53F9}, {0, 0x209A, 0x730C, 0x53F9}, {0, 0x73DA, 0x5340, 0x2085},
    {0, 0x0CF3, 0x5340, 0x2085}, {0, 0x6033, 0x730C, 0x53F9}, {0, 0x2CBF, 0x5F65, 0x73C5}, {0, 0x8000, 0x3F99, 0x4052},
    {0, 0x2CBF, 0x1FCC, 0x73C5}, {0, 0x4066, 0, 0x4052}, {0, 0x0CF3, 0x5340, 0x601E}, {0, 0x2CBF, 0x1FCC, 0x0CDE},
    {0, 0x2CBF, 0x5F65, 0x0CDE}, {0, 0x6033, 0x0C25, 0x2CAB}, {0, 0x6033, 0x730C, 0x2CAB}, {0, 0x73DA, 0x5340, 0x601E},
    {0, 0x209A, 0x730C, 0x2CAB}, {0, 0x4066, 0x3F99, 0x7FEB}, {0, 0x0CF3, 0x2BF1, 0x601E}, {0, 0x73DA, 0x2BF1, 0x601E},
    {0, 0x209A, 0x0C25, 0x2CAB}, {0, 0x540E, 0x1FCC, 0x0CDE}, {0, 0x00CD, 0x3F99, 0x4052}, {0, 0x540E, 0x5F65, 0x0CDE},
    {0, 0x4066, 0x7F32, 0x4052}, {0, 0x540E, 0x5F65, 0x73C5}, {0, 0x540E, 0x1FCC, 0x73C5}, {0, 0x4066, 0x2327, 0x2EBE},
    {0, 0x4066, 0x5C0A, 0x2EBE}, {0, 0x51FA, 0x3F99, 0x5CC3}, {0, 0x23F5, 0x2E05, 0x4052}, {0, 0x51FA, 0x3F99, 0x23E1},
    {0, 0x4066, 0x5C0A, 0x51E6}, {0, 0x4066, 0x2327, 0x51E6}, {0, 0x2ED2, 0x3F99, 0x23E1}, {0, 0x5CD8, 0x512D, 0x4052},
    {0, 0x2ED2, 0x3F99, 0x5CC3}, {0, 0x5CD8, 0x2E05, 0x4052}, {0, 0x23F5, 0x512D, 0x4052},
};

static FireworkPoint fireworkPoints6[43] = {
    {0x802A, 0x8000, 0x8000, 0x8000}, {0, 0x4316, 0x3D0E, 0x0354}, {0, 0x5BC9, 0x6E74, 0x2576}, {0, 0x79B3, 0x34D5, 0x2576},
    {0, 0x4C24, 0x0693, 0x2576}, {0, 0x1212, 0x239C, 0x2576}, {0, 0x1BBD, 0x63D0, 0x2576}, {0, 0x741A, 0x5681, 0x5CB1},
    {0, 0x6A6F, 0x164D, 0x5CB1}, {0, 0x2A63, 0x0BA9, 0x5CB1}, {0, 0x0C79, 0x4548, 0x5CB1}, {0, 0x3A08, 0x738A, 0x5CB1},
    {0, 0x4316, 0x3D0E, 0x7ED3}, {0, 0x519B, 0x5A18, 0x0C8D}, {0, 0x6330, 0x3839, 0x0C8D}, {0, 0x4868, 0x1D09, 0x0C8D},
    {0, 0x2646, 0x2E1A, 0x0C8D}, {0, 0x2BF5, 0x53D6, 0x0C8D}, {0, 0x71B4, 0x5542, 0x209D}, {0, 0x6882, 0x1833, 0x209D},
    {0, 0x2B99, 0x0E14, 0x209D}, {0, 0x0F26, 0x44E1, 0x209D}, {0, 0x3A7A, 0x70DF, 0x209D}, {0, 0x6E6A, 0x690C, 0x4114},
    {0, 0x7A50, 0x2171, 0x4114}, {0, 0x39E4, 0, 0x4114}, {0, 0x062D, 0x32EF, 0x4114}, {0, 0x26A3, 0x73DC, 0x4114},
    {0, 0x4C48, 0x7A1D, 0x4114}, {0, 0x8000, 0x472E, 0x4114}, {0, 0x5F89, 0x0641, 0x4114}, {0, 0x17C2, 0x1111, 0x4114},
    {0, 0x0BDC, 0x58AC, 0x4114}, {0, 0x7707, 0x353C, 0x618A}, {0, 0x4BB2, 0x093E, 0x618A}, {0, 0x1478, 0x24DB, 0x618A},
    {0, 0x1DAA, 0x61EA, 0x618A}, {0, 0x5A94, 0x6C09, 0x618A}, {0, 0x5FE6, 0x4C03, 0x759A}, {0, 0x5A37, 0x2647, 0x759A},
    {0, 0x3492, 0x2005, 0x759A}, {0, 0x22FC, 0x41E4, 0x759A}, {0, 0x3DC4, 0x5D14, 0x759A},
};

static FireworkPoint fireworkPoints7[93] = {
    {0x805C, 0x8000, 0x8000, 0x8000}, {0, 0x4205, 0x3DD3, 0x0108}, {0, 0x7A46, 0x3DD3, 0x23CC}, {0, 0x5367, 0x0853, 0x23CC},
    {0, 0x1483, 0x1CC2, 0x23CC}, {0, 0x1483, 0x5EE3, 0x23CC}, {0, 0x5367, 0x7352, 0x23CC}, {0, 0x6F88, 0x1CC2, 0x5C0C},
    {0, 0x30A3, 0x0853, 0x5C0C}, {0, 0x09C5, 0x3DD3, 0x5C0C}, {0, 0x30A3, 0x7352, 0x5C0C}, {0, 0x6F88, 0x5EE3, 0x5C0C},
    {0, 0x4205, 0x3DD3, 0x7ED0}, {0, 0x58B5, 0x3DD3, 0x0544}, {0, 0x6C57, 0x3DD3, 0x1166}, {0, 0x4908, 0x283F, 0x0544},
    {0, 0x4F19, 0x1593, 0x1166}, {0, 0x2FAB, 0x307D, 0x0544}, {0, 0x1FC9, 0x24F3, 0x1166}, {0, 0x2FAB, 0x4B28, 0x0544},
    {0, 0x1FC9, 0x56B2, 0x1166}, {0, 0x4908, 0x5366, 0x0544}, {0, 0x4F19, 0x6612, 0x1166}, {0, 0x735A, 0x283F, 0x1F6B},
    {0, 0x65C9, 0x1593, 0x1F6B}, {0, 0x3CBE, 0x083D, 0x1F6B}, {0, 0x26CB, 0x0F5F, 0x1F6B}, {0, 0x0D6E, 0x3249, 0x1F6B},
    {0, 0x0D6E, 0x495D, 0x1F6B}, {0, 0x26CB, 0x6C46, 0x1F6B}, {0, 0x3CBE, 0x7368, 0x1F6B}, {0, 0x65C9, 0x6612, 0x1F6B},
    {0, 0x735A, 0x5366, 0x1F6B}, {0, 0x7EB2, 0x307D, 0x361B}, {0, 0x7AF2, 0x24F3, 0x49BD}, {0, 0x4816, 0, 0x361B},
    {0, 0x3BF4, 0, 0x49BD}, {0, 0x0919, 0x24F3, 0x361B}, {0, 0x0559, 0x307D, 0x49BD}, {0, 0x18C6, 0x6C46, 0x361B},
    {0, 0x2297, 0x7368, 0x49BD}, {0, 0x6174, 0x7368, 0x361B}, {0, 0x6B45, 0x6C46, 0x49BD}, {0, 0x7EB2, 0x4B28, 0x361B},
    {0, 0x7AF2, 0x56B2, 0x49BD}, {0, 0x6174, 0x083D, 0x361B}, {0, 0x6B45, 0x0F5F, 0x49BD}, {0, 0x18C6, 0x0F5F, 0x361B},
    {0, 0x2297, 0x083D, 0x49BD}, {0, 0x0919, 0x56B2, 0x361B}, {0, 0x0559, 0x4B28, 0x49BD}, {0, 0x4816, 0x7BA6, 0x361B},
    {0, 0x3BF4, 0x7BA6, 0x49BD}, {0, 0x5D3F, 0x0F5F, 0x606D}, {0, 0x474C, 0x083D, 0x606D}, {0, 0x1E42, 0x1593, 0x606D},
    {0, 0x10B1, 0x283F, 0x606D}, {0, 0x10B1, 0x5366, 0x606D}, {0, 0x1E42, 0x6612, 0x606D}, {0, 0x474C, 0x7368, 0x606D},
    {0, 0x5D3F, 0x6C46, 0x606D}, {0, 0x769D, 0x495D, 0x606D}, {0, 0x769D, 0x3248, 0x606D}, {0, 0x5460, 0x307D, 0x7A94},
    {0, 0x6442, 0x24F3, 0x6E72}, {0, 0x3B03, 0x283F, 0x7A94}, {0, 0x34F1, 0x1593, 0x6E72}, {0, 0x2B55, 0x3DD3, 0x7A94},
    {0, 0x17B4, 0x3DD3, 0x6E72}, {0, 0x3B03, 0x5366, 0x7A94}, {0, 0x34F1, 0x6612, 0x6E72}, {0, 0x5460, 0x4B28, 0x7A94},
    {0, 0x6442, 0x56B2, 0x6E72}, {0, 0x602D, 0x27E9, 0x0D44}, {0, 0x3680, 0x1A5F, 0x0D44}, {0, 0x1CBF, 0x3DD3, 0x0D44},
    {0, 0x3680, 0x6146, 0x0D44}, {0, 0x602D, 0x53BC, 0x0D44}, {0, 0x8000, 0x3DD3, 0x4A9C}, {0, 0x552C, 0x02E1, 0x4A9C},
    {0, 0x0FE1, 0x1965, 0x4A9C}, {0, 0x0FE1, 0x6240, 0x4A9C}, {0, 0x552C, 0x78C4, 0x4A9C}, {0, 0x7429, 0x1965, 0x353C},
    {0, 0x2EDE, 0x02E1, 0x353C}, {0, 0x040B, 0x3DD3, 0x353C}, {0, 0x2EDE, 0x78C4, 0x353C}, {0, 0x7429, 0x6240, 0x353C},
    {0, 0x4D8A, 0x1A5F, 0x7294}, {0, 0x23DD, 0x27E9, 0x7294}, {0, 0x23DD, 0x53BC, 0x7294}, {0, 0x4D8A, 0x6146, 0x7294},
    {0, 0x674C, 0x3DD3, 0x7294},
};

static FireworkPoint fireworkPoints8[135] = {
    {0x8086, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x144B}, {0, 0x6717, 0x4000, 0x2C74}, {0, 0x4C14, 0x1AD2, 0x2C74},
    {0, 0x2060, 0x2906, 0x2C74}, {0, 0x2060, 0x56F9, 0x2C74}, {0, 0x4C14, 0x652D, 0x2C74}, {0, 0x5F9F, 0x2906, 0x538B},
    {0, 0x33EB, 0x1AD2, 0x538B}, {0, 0x18E8, 0x4000, 0x538B}, {0, 0x33EB, 0x652D, 0x538B}, {0, 0x5F9F, 0x56F9, 0x538B},
    {0, 0x4000, 0x4000, 0x6BB4}, {0, 0x56F9, 0x4000, 0x1AD2}, {0, 0x4719, 0x2A25, 0x1AD2}, {0, 0x2D69, 0x327E, 0x1AD2},
    {0, 0x2D69, 0x4D81, 0x1AD2}, {0, 0x4719, 0x55DA, 0x1AD2}, {0, 0x5E13, 0x2A25, 0x2906}, {0, 0x3483, 0x1CA4, 0x2906},
    {0, 0x1AD2, 0x4000, 0x2906}, {0, 0x3483, 0x635B, 0x2906}, {0, 0x5E13, 0x55DA, 0x2906}, {0, 0x6990, 0x327E, 0x4000},
    {0, 0x4000, 0x144B, 0x4000}, {0, 0x166F, 0x327E, 0x4000}, {0, 0x264F, 0x635B, 0x4000}, {0, 0x59B0, 0x635B, 0x4000},
    {0, 0x6990, 0x4D81, 0x4000}, {0, 0x59B0, 0x1CA4, 0x4000}, {0, 0x264F, 0x1CA4, 0x4000}, {0, 0x166F, 0x4D81, 0x4000},
    {0, 0x4000, 0x6BB4, 0x4000}, {0, 0x4B7C, 0x1CA4, 0x56F9}, {0, 0x21EC, 0x2A25, 0x56F9}, {0, 0x21EC, 0x55DA, 0x56F9},
    {0, 0x4B7C, 0x635B, 0x56F9}, {0, 0x652D, 0x4000, 0x56F9}, {0, 0x5296, 0x327E, 0x652D}, {0, 0x38E6, 0x2A25, 0x652D},
    {0, 0x2906, 0x4000, 0x652D}, {0, 0x38E6, 0x55DA, 0x652D}, {0, 0x5296, 0x4D81, 0x652D}, {1, 0x4000, 0x4000, 0},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C},
};

static FireworkPoint fireworkPoints9[135] = {
    {0x8086, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x144B}, {0, 0x6717, 0x4000, 0x2C74}, {0, 0x4C14, 0x1AD2, 0x2C74},
    {0, 0x2060, 0x2906, 0x2C74}, {0, 0x2060, 0x56F9, 0x2C74}, {0, 0x4C14, 0x652D, 0x2C74}, {0, 0x5F9F, 0x2906, 0x538B},
    {0, 0x33EB, 0x1AD2, 0x538B}, {0, 0x18E8, 0x4000, 0x538B}, {0, 0x33EB, 0x652D, 0x538B}, {0, 0x5F9F, 0x56F9, 0x538B},
    {0, 0x4000, 0x4000, 0x6BB4}, {0, 0x56F9, 0x4000, 0x1AD2}, {0, 0x4719, 0x2A25, 0x1AD2}, {0, 0x2D69, 0x327E, 0x1AD2},
    {0, 0x2D69, 0x4D81, 0x1AD2}, {0, 0x4719, 0x55DA, 0x1AD2}, {0, 0x5E13, 0x2A25, 0x2906}, {0, 0x3483, 0x1CA4, 0x2906},
    {0, 0x1AD2, 0x4000, 0x2906}, {0, 0x3483, 0x635B, 0x2906}, {0, 0x5E13, 0x55DA, 0x2906}, {0, 0x6990, 0x327E, 0x4000},
    {0, 0x4000, 0x144B, 0x4000}, {0, 0x166F, 0x327E, 0x4000}, {0, 0x264F, 0x635B, 0x4000}, {0, 0x59B0, 0x635B, 0x4000},
    {0, 0x6990, 0x4D81, 0x4000}, {0, 0x59B0, 0x1CA4, 0x4000}, {0, 0x264F, 0x1CA4, 0x4000}, {0, 0x166F, 0x4D81, 0x4000},
    {0, 0x4000, 0x6BB4, 0x4000}, {0, 0x4B7C, 0x1CA4, 0x56F9}, {0, 0x21EC, 0x2A25, 0x56F9}, {0, 0x21EC, 0x55DA, 0x56F9},
    {0, 0x4B7C, 0x635B, 0x56F9}, {0, 0x652D, 0x4000, 0x56F9}, {0, 0x5296, 0x327E, 0x652D}, {0, 0x38E6, 0x2A25, 0x652D},
    {0, 0x2906, 0x4000, 0x652D}, {0, 0x38E6, 0x55DA, 0x652D}, {0, 0x5296, 0x4D81, 0x652D}, {1, 0x4000, 0x4000, 0},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C},
};

static FireworkPoint fireworkPoints10[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint fireworkPoints11[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint fireworkPoints12[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint fireworkPoints13[743] = {
    {0x82E6, 0x8000, 0x8000, 0x8000}, {0, 0x3FB7, 0x3F6D, 0x26E7}, {0, 0x563B, 0x3F6D, 0x34D2}, {0, 0x46AC, 0x2A04, 0x34D2},
    {0, 0x2D80, 0x3231, 0x34D2}, {0, 0x2D80, 0x4CA9, 0x34D2}, {0, 0x46AC, 0x54D7, 0x34D2}, {0, 0x51EE, 0x3231, 0x4B55},
    {0, 0x38C2, 0x2A04, 0x4B55}, {0, 0x2933, 0x3F6D, 0x4B55}, {0, 0x38C2, 0x54D7, 0x4B55}, {0, 0x51EE, 0x4CA9, 0x4B55},
    {0, 0x3FB7, 0x3F6D, 0x5940}, {1, 0x3FB7, 0x3F6D, 0x26E7}, {1, 0x563B, 0x3F6D, 0x34D2}, {1, 0x46AC, 0x2A04, 0x34D2},
    {1, 0x2D80, 0x3231, 0x34D2}, {1, 0x2D80, 0x4CA9, 0x34D2}, {1, 0x46AC, 0x54D7, 0x34D2}, {1, 0x51EE, 0x3231, 0x4B55},
    {1, 0x38C2, 0x2A04, 0x4B55}, {1, 0x2933, 0x3F6D, 0x4B55}, {1, 0x38C2, 0x54D7, 0x4B55}, {1, 0x51EE, 0x4CA9, 0x4B55},
    {1, 0x3FB7, 0x3F6D, 0x5940}, {1, 0x48CC, 0x3F6D, 0x2899}, {1, 0x50A7, 0x3F6D, 0x2D74}, {1, 0x4285, 0x36CA, 0x2899},
    {1, 0x44F3, 0x2F51, 0x2D74}, {1, 0x385E, 0x3A17, 0x2899}, {1, 0x3203, 0x3579, 0x2D74}, {1, 0x385E, 0x44C4, 0x2899},
    {1, 0x3203, 0x4962, 0x2D74}, {1, 0x4285, 0x4810, 0x2899}, {1, 0x44F3, 0x4F89, 0x2D74}, {1, 0x5376, 0x36CA, 0x3311},
    {1, 0x4E08, 0x2F51, 0x3311}, {1, 0x3D9A, 0x29FB, 0x3311}, {1, 0x34D1, 0x2CD6, 0x3311}, {1, 0x2AAA, 0x3ACF, 0x3311},
    {1, 0x2AAA, 0x440C, 0x3311}, {1, 0x34D1, 0x5205, 0x3311}, {1, 0x3D9A, 0x54E0, 0x3311}, {1, 0x4E08, 0x4F89, 0x3311},
    {1, 0x5376, 0x4810, 0x3311}, {1, 0x5800, 0x3A17, 0x3C26}, {1, 0x5680, 0x3579, 0x4401}, {1, 0x4225, 0x26AE, 0x3C26},
    {1, 0x3D49, 0x26AE, 0x4401}, {1, 0x28EE, 0x3579, 0x3C26}, {1, 0x276E, 0x3A17, 0x4401}, {1, 0x2F35, 0x5205, 0x3C26},
    {1, 0x3322, 0x54E0, 0x4401}, {1, 0x4C4C, 0x54E0, 0x3C26}, {1, 0x5039, 0x5205, 0x4401}, {1, 0x5800, 0x44C4, 0x3C26},
    {1, 0x5680, 0x4962, 0x4401}, {1, 0x4C4C, 0x29FB, 0x3C26}, {1, 0x5039, 0x2CD6, 0x4401}, {1, 0x2F35, 0x2CD6, 0x3C26},
    {1, 0x3322, 0x29FB, 0x4401}, {1, 0x28EE, 0x4962, 0x3C26}, {1, 0x276E, 0x44C4, 0x4401}, {1, 0x4225, 0x582C, 0x3C26},
    {1, 0x3D49, 0x582C, 0x4401}, {1, 0x4A9D, 0x2CD6, 0x4D16}, {1, 0x41D4, 0x29FB, 0x4D16}, {1, 0x3166, 0x2F51, 0x4D16},
    {1, 0x2BF8, 0x36CA, 0x4D16}, {1, 0x2BF8, 0x4810, 0x4D16}, {1, 0x3166, 0x4F89, 0x4D16}, {1, 0x41D4, 0x54E0, 0x4D16},
    {1, 0x4A9D, 0x5205, 0x4D16}, {1, 0x54C4, 0x440C, 0x4D16}, {1, 0x54C4, 0x3ACF, 0x4D16}, {1, 0x4710, 0x3A17, 0x578E},
    {1, 0x4D6B, 0x3579, 0x52B3}, {1, 0x3CE9, 0x36CA, 0x578E}, {1, 0x3A7B, 0x2F51, 0x52B3}, {1, 0x36A2, 0x3F6D, 0x578E},
    {1, 0x2EC7, 0x3F6D, 0x52B3}, {1, 0x3CE9, 0x4810, 0x578E}, {1, 0x3A7B, 0x4F89, 0x52B3}, {1, 0x4710, 0x44C4, 0x578E},
    {1, 0x4D6B, 0x4962, 0x52B3}, {1, 0x4BC9, 0x36A8, 0x2BCD}, {1, 0x3B1B, 0x313D, 0x2BCD}, {1, 0x30CB, 0x3F6D, 0x2BCD},
    {1, 0x3B1B, 0x4D9E, 0x2BCD}, {1, 0x4BC9, 0x4832, 0x2BCD}, {1, 0x5885, 0x3F6D, 0x445B}, {1, 0x4761, 0x27D6, 0x445B},
    {1, 0x2BA5, 0x30D9, 0x445B}, {1, 0x2BA5, 0x4E02, 0x445B}, {1, 0x4761, 0x5705, 0x445B}, {1, 0x53C9, 0x30D9, 0x3BCC},
    {1, 0x380D, 0x27D6, 0x3BCC}, {1, 0x26E9, 0x3F6D, 0x3BCC}, {1, 0x380D, 0x5705, 0x3BCC}, {1, 0x53C9, 0x4E02, 0x3BCC},
    {1, 0x4453, 0x313D, 0x545A}, {1, 0x33A5, 0x36A8, 0x545A}, {1, 0x33A5, 0x4832, 0x545A}, {1, 0x4453, 0x4D9E, 0x545A},
    {1, 0x4EA2, 0x3F6D, 0x545A}, {2, 0x4011, 0x3F26, 0x1D8A}, {2, 0x5EF5, 0x3F26, 0x30A1}, {2, 0x499D, 0x21C5, 0x30A1},
    {2, 0x2713, 0x2CFE, 0x30A1}, {2, 0x2713, 0x514E, 0x30A1}, {2, 0x499D, 0x5C87, 0x30A1}, {2, 0x590F, 0x2CFE, 0x4F86},
    {2, 0x3685, 0x21C5, 0x4F86}, {2, 0x212D, 0x3F26, 0x4F86}, {2, 0x3685, 0x5C87, 0x4F86}, {2, 0x590F, 0x514E, 0x4F86},
    {2, 0x4011, 0x3F26, 0x629D}, {2, 0x5239, 0x3F26, 0x22B2}, {2, 0x45AD, 0x2DE1, 0x22B2}, {2, 0x3160, 0x347A, 0x22B2},
    {2, 0x3160, 0x49D2, 0x22B2}, {2, 0x45AD, 0x506B, 0x22B2}, {2, 0x57D6, 0x2DE1, 0x2DEB}, {2, 0x36FD, 0x2335, 0x2DEB},
    {2, 0x22B0, 0x3F26, 0x2DEB}, {2, 0x36FD, 0x5B17, 0x2DEB}, {2, 0x57D6, 0x506B, 0x2DEB}, {2, 0x60EA, 0x347A, 0x4013},
    {2, 0x4011, 0x1C9C, 0x4013}, {2, 0x1F38, 0x347A, 0x4013}, {2, 0x2BC4, 0x5B17, 0x4013}, {2, 0x545E, 0x5B17, 0x4013},
    {2, 0x60EA, 0x49D2, 0x4013}, {2, 0x545E, 0x2335, 0x4013}, {2, 0x2BC4, 0x2335, 0x4013}, {2, 0x1F38, 0x49D2, 0x4013},
    {2, 0x4011, 0x61B0, 0x4013}, {2, 0x4925, 0x2335, 0x523C}, {2, 0x284C, 0x2DE1, 0x523C}, {2, 0x284C, 0x506B, 0x523C},
    {2, 0x4925, 0x5B17, 0x523C}, {2, 0x5D72, 0x3F26, 0x523C}, {2, 0x4EC2, 0x347A, 0x5D75}, {2, 0x3A75, 0x2DE1, 0x5D75},
    {2, 0x2DE9, 0x3F26, 0x5D75}, {2, 0x3A75, 0x506B, 0x5D75}, {2, 0x4EC2, 0x49D2, 0x5D75}, {3, 0x4585, 0x4E5B, 0x1483},
    {3, 0x6B7E, 0x453E, 0x31C9}, {3, 0x4FDB, 0x2075, 0x2180}, {3, 0x2180, 0x2FB3, 0x208B}, {3, 0x207D, 0x5DE6, 0x303D},
    {3, 0x4E38, 0x6B37, 0x3AE5}, {3, 0x5EF1, 0x20F4, 0x4FE9}, {3, 0x3136, 0x13A4, 0x4542}, {3, 0x13F0, 0x399D, 0x4E5E},
    {3, 0x2F93, 0x5E65, 0x5EA7}, {3, 0x5DEE, 0x4F28, 0x5F9B}, {3, 0x39E9, 0x3080, 0x6BA4}, {3, 0x55BD, 0x4D00, 0x198A},
    {3, 0x62FD, 0x49D2, 0x23C1}, {3, 0x4A97, 0x3E2B, 0x12F8}, {3, 0x4E33, 0x2E26, 0x1781}, {3, 0x37E6, 0x4450, 0x1296},
    {3, 0x2B53, 0x399D, 0x16C9}, {3, 0x377D, 0x56F2, 0x18EA}, {3, 0x2A90, 0x5C5F, 0x2298}, {3, 0x49EE, 0x5C51, 0x1D36},
    {3, 0x4CF7, 0x6663, 0x2A9C}, {3, 0x6729, 0x3750, 0x28FE}, {3, 0x5D83, 0x2A79, 0x234F}, {3, 0x3FAC, 0x21C9, 0x1C5B},
    {3, 0x2F7F, 0x271B, 0x1C06}, {3, 0x1C64, 0x3FE2, 0x21F8}, {3, 0x1C0A, 0x5002, 0x2772}, {3, 0x2E12, 0x6803, 0x3213},
    {3, 0x3E08, 0x6CA8, 0x35CB}, {3, 0x5C48, 0x62B7, 0x366A}, {3, 0x667F, 0x5576, 0x333C}, {3, 0x6D3E, 0x3783, 0x3BB6},
    {3, 0x68DD, 0x2AD9, 0x463A}, {3, 0x4602, 0x1678, 0x2B2A}, {3, 0x3B50, 0x11FF, 0x37A4}, {3, 0x1754, 0x3140, 0x2E1E},
    {3, 0x1299, 0x34B6, 0x3E1C}, {3, 0x21B7, 0x62D7, 0x407F}, {3, 0x26FA, 0x6304, 0x50B1}, {3, 0x56D0, 0x66B6, 0x48E5},
    {3, 0x5C4B, 0x5CEB, 0x55B5}, {3, 0x6CD5, 0x4A25, 0x420B}, {3, 0x681A, 0x4D9B, 0x5209}, {3, 0x5874, 0x1BD7, 0x2F76},
    {3, 0x5DB7, 0x1C03, 0x3FA8}, {3, 0x2323, 0x21EF, 0x2A72}, {3, 0x289E, 0x1824, 0x3742}, {3, 0x1691, 0x5402, 0x39ED},
    {3, 0x1230, 0x4758, 0x4471}, {3, 0x441E, 0x6CDC, 0x4883}, {3, 0x396C, 0x6862, 0x54FD}, {3, 0x515C, 0x16D8, 0x4E14},
    {3, 0x4166, 0x1232, 0x4A5C}, {3, 0x2326, 0x1C24, 0x49BD}, {3, 0x18EF, 0x2965, 0x4CEB}, {3, 0x1845, 0x478B, 0x5729},
    {3, 0x21EB, 0x5461, 0x5CD8}, {3, 0x3FC2, 0x5D11, 0x63CC}, {3, 0x4FEF, 0x57C0, 0x6421}, {3, 0x630A, 0x3EF8, 0x5E2F},
    {3, 0x6364, 0x2ED8, 0x58B5}, {3, 0x47F1, 0x27E8, 0x673D}, {3, 0x54DE, 0x227B, 0x5D8F}, {3, 0x3580, 0x228A, 0x62F1},
    {3, 0x3277, 0x1877, 0x558B}, {3, 0x29B1, 0x31DA, 0x669D}, {3, 0x1C71, 0x3508, 0x5C66}, {3, 0x34D7, 0x40B0, 0x6D2F},
    {3, 0x313B, 0x50B4, 0x68A6}, {3, 0x4788, 0x3A8A, 0x6D91}, {3, 0x541B, 0x453D, 0x695E}, {3, 0x5ACE, 0x3BAE, 0x1A92},
    {3, 0x3C80, 0x32DB, 0x1383}, {3, 0x291A, 0x4C05, 0x198C}, {3, 0x3B6A, 0x6465, 0x2457}, {3, 0x5A22, 0x5A4C, 0x24F9},
    {3, 0x6C1A, 0x3BF1, 0x4D33}, {3, 0x4DA7, 0x136A, 0x3B42}, {3, 0x1A94, 0x2435, 0x3A34}, {3, 0x1977, 0x571C, 0x4B7F},
    {3, 0x4BD9, 0x65C7, 0x573D}, {3, 0x65F7, 0x27BF, 0x34A8}, {3, 0x3395, 0x1913, 0x28EA}, {3, 0x1354, 0x42EA, 0x32F4},
    {3, 0x31C7, 0x6B70, 0x44E5}, {3, 0x64DA, 0x5AA6, 0x45F2}, {3, 0x4404, 0x1A76, 0x5BD0}, {3, 0x254C, 0x248F, 0x5B2E},
    {3, 0x24A0, 0x432C, 0x6595}, {3, 0x42EE, 0x4BFF, 0x6CA4}, {3, 0x5654, 0x32D5, 0x669B}, {4, 0x4962, 0x52A9, 0x0C16},
    {4, 0x7557, 0x46A3, 0x31BD}, {4, 0x54A5, 0x1AB5, 0x1B7A}, {4, 0x1CC6, 0x2DA4, 0x17AA}, {4, 0x1AF1, 0x6545, 0x2B92},
    {4, 0x51AD, 0x74B8, 0x3BAF}, {4, 0x63E5, 0x1A2F, 0x5495}, {4, 0x2D29, 0x0ABD, 0x4478}, {4, 0x0980, 0x38D2, 0x4E6A},
    {4, 0x2A32, 0x64C0, 0x64AD}, {4, 0x6210, 0x51D1, 0x687D}, {4, 0x3574, 0x2CCC, 0x7411}, {4, 0x5549, 0x51D1, 0x0F8B},
    {4, 0x601F, 0x5016, 0x155F}, {4, 0x695B, 0x4D8F, 0x1D49}, {4, 0x708C, 0x4A5B, 0x26E6}, {4, 0x4D42, 0x4707, 0x0A14},
    {4, 0x5075, 0x3B0A, 0x0AB5}, {4, 0x52D2, 0x2F48, 0x0DF1}, {4, 0x543E, 0x2453, 0x139F}, {4, 0x3F8A, 0x4BAE, 0x0924},
    {4, 0x35B0, 0x441D, 0x08E1}, {4, 0x2C50, 0x3C55, 0x0B50}, {4, 0x23DF, 0x34B8, 0x1052}, {4, 0x3F17, 0x5956, 0x0E08},
    {4, 0x34CF, 0x5EC4, 0x126B}, {4, 0x2B0D, 0x62AD, 0x1908}, {4, 0x2249, 0x64E1, 0x218E}, {4, 0x4C87, 0x5D21, 0x11FD},
    {4, 0x4F09, 0x662A, 0x1A23}, {4, 0x50C7, 0x6D53, 0x2424}, {4, 0x51AC, 0x7241, 0x2F82}, {4, 0x7350, 0x3C9E, 0x2AAD},
    {4, 0x6EC1, 0x32C1, 0x24A8}, {4, 0x67E1, 0x2985, 0x1FFB}, {4, 0x5F09, 0x215F, 0x1CDE}, {4, 0x4949, 0x1B3C, 0x1677},
    {4, 0x3D73, 0x1D8C, 0x137C}, {4, 0x31B5, 0x2186, 0x12AF}, {4, 0x26A3, 0x26FB, 0x141A}, {4, 0x1878, 0x394A, 0x180D},
    {4, 0x1610, 0x4540, 0x1A65}, {4, 0x15AE, 0x50F1, 0x1E94}, {4, 0x1755, 0x5BCA, 0x2466}, {4, 0x2452, 0x6D3E, 0x2D3E},
    {4, 0x2F06, 0x72FE, 0x2FD6}, {4, 0x3A87, 0x763D, 0x3339}, {4, 0x4645, 0x76D3, 0x373D}, {4, 0x5C77, 0x6F4D, 0x38C1},
    {4, 0x65D6, 0x6790, 0x362E}, {4, 0x6D55, 0x5DE1, 0x3417}, {4, 0x7295, 0x52B8, 0x3296}, {4, 0x770F, 0x3C7D, 0x38B3},
    {4, 0x760F, 0x3281, 0x4005}, {4, 0x7265, 0x2929, 0x4757}, {4, 0x6C3D, 0x20EC, 0x4E4F}, {4, 0x4D4F, 0x12AA, 0x2177},
    {4, 0x454D, 0x0CD3, 0x28F4}, {4, 0x3D01, 0x0978, 0x3191}, {4, 0x34D3, 0x08C3, 0x3AE4}, {4, 0x142F, 0x2E60, 0x209C},
    {4, 0x0DB5, 0x2FF4, 0x2B17}, {4, 0x09A8, 0x324D, 0x3699}, {4, 0x083B, 0x354F, 0x4291}, {4, 0x1AA0, 0x6953, 0x374F},
    {4, 0x1C1B, 0x6B58, 0x437A}, {4, 0x1F50, 0x6B3B, 0x4F7B}, {4, 0x2416, 0x6900, 0x5ABB}, {4, 0x57BC, 0x720C, 0x4633},
    {4, 0x5C9A, 0x6CEB, 0x5069}, {4, 0x600C, 0x6595, 0x59D4}, {4, 0x61E5, 0x5C66, 0x61FD}, {4, 0x769B, 0x4A26, 0x3D96},
    {4, 0x752E, 0x4D28, 0x498E}, {4, 0x7121, 0x4F81, 0x5510}, {4, 0x6AA7, 0x5115, 0x5F8B}, {4, 0x5AC0, 0x1675, 0x256C},
    {4, 0x5F86, 0x1439, 0x30AC}, {4, 0x62BB, 0x141D, 0x3CAD}, {4, 0x6436, 0x1622, 0x48D8}, {4, 0x1CF1, 0x230F, 0x1E2A},
    {4, 0x1ECB, 0x19E0, 0x2653}, {4, 0x223C, 0x128A, 0x2FBE}, {4, 0x271B, 0x0D69, 0x39F4}, {4, 0x1299, 0x5E89, 0x31D8},
    {4, 0x0C71, 0x564C, 0x38CF}, {4, 0x08C7, 0x4CF4, 0x4022}, {4, 0x07C8, 0x42F7, 0x4774}, {4, 0x4A04, 0x76B2, 0x4543},
    {4, 0x41D6, 0x75FD, 0x4E96}, {4, 0x3989, 0x72A2, 0x5733}, {4, 0x3187, 0x6CCB, 0x5EB0}, {4, 0x5A84, 0x1237, 0x52E9},
    {4, 0x4FD0, 0x0C77, 0x5051}, {4, 0x444F, 0x0937, 0x4CEE}, {4, 0x3891, 0x08A2, 0x48EA}, {4, 0x225F, 0x1028, 0x4766},
    {4, 0x1900, 0x17E5, 0x49F9}, {4, 0x1181, 0x2194, 0x4C10}, {4, 0x0C41, 0x2CBD, 0x4D91}, {4, 0x0B86, 0x42D7, 0x557A},
    {4, 0x1016, 0x4CB4, 0x5B7F}, {4, 0x16F5, 0x55F0, 0x602C}, {4, 0x1FCE, 0x5E15, 0x6349}, {4, 0x358D, 0x6439, 0x69B0},
    {4, 0x4163, 0x61E9, 0x6CAB}, {4, 0x4D21, 0x5DEE, 0x6D78}, {4, 0x5833, 0x587A, 0x6C0D}, {4, 0x665F, 0x462B, 0x681A},
    {4, 0x68C6, 0x3A35, 0x65C2}, {4, 0x6929, 0x2E84, 0x6193}, {4, 0x6782, 0x23AA, 0x5BC1}, {4, 0x3FC0, 0x261E, 0x721F},
    {4, 0x4A07, 0x20B1, 0x6DBC}, {4, 0x53C9, 0x1CC8, 0x671F}, {4, 0x5C8D, 0x1A93, 0x5E99}, {4, 0x324F, 0x2253, 0x6E2A},
    {4, 0x2FCE, 0x194B, 0x6604}, {4, 0x2E0F, 0x1222, 0x5C03}, {4, 0x2D2A, 0x0D34, 0x50A5}, {4, 0x298D, 0x2DA4, 0x709C},
    {4, 0x1EB8, 0x2F5F, 0x6AC8}, {4, 0x157B, 0x31E6, 0x62DE}, {4, 0x0E4A, 0x3519, 0x5941}, {4, 0x3195, 0x386D, 0x7613},
    {4, 0x2E62, 0x446A, 0x7572}, {4, 0x2C04, 0x502D, 0x7236}, {4, 0x2A99, 0x5B21, 0x6C88}, {4, 0x3F4C, 0x33C7, 0x7703},
    {4, 0x4926, 0x3B58, 0x7746}, {4, 0x5286, 0x4320, 0x74D7}, {4, 0x5AF7, 0x4ABD, 0x6FD5}, {4, 0x591E, 0x45C2, 0x0E70},
    {4, 0x63E9, 0x437D, 0x1579}, {4, 0x5C3E, 0x392F, 0x1041}, {4, 0x6CE3, 0x405A, 0x1F04}, {4, 0x66B3, 0x364F, 0x18F9},
    {4, 0x5E54, 0x2CCB, 0x151B}, {4, 0x4332, 0x3F92, 0x07FC}, {4, 0x4621, 0x32F2, 0x09BE}, {4, 0x3907, 0x3762, 0x08D9},
    {4, 0x482F, 0x268B, 0x0E96}, {4, 0x3BA4, 0x2A28, 0x0C4C}, {4, 0x2F4F, 0x2EF9, 0x0CE3}, {4, 0x34E9, 0x5207, 0x0BF8},
    {4, 0x2A9E, 0x4A01, 0x0CDE}, {4, 0x2A30, 0x570C, 0x1189}, {4, 0x20E2, 0x419E, 0x10E9}, {4, 0x1F97, 0x4E68, 0x141F},
    {4, 0x2011, 0x5A63, 0x19C6}, {4, 0x4201, 0x639F, 0x14E2}, {4, 0x3766, 0x68CC, 0x1A87}, {4, 0x443C, 0x6C6B, 0x1E4F},
    {4, 0x2D4B, 0x6C28, 0x22C8}, {4, 0x394F, 0x70F7, 0x25A2}, {4, 0x45AA, 0x7309, 0x29F5}, {4, 0x5862, 0x5C0A, 0x1669},
    {4, 0x5ACE, 0x64C5, 0x1FD9}, {4, 0x632B, 0x59F6, 0x1D84}, {4, 0x5C44, 0x6B60, 0x2B80}, {4, 0x6542, 0x6212, 0x28A2},
    {4, 0x6C25, 0x56DB, 0x2712}, {4, 0x776D, 0x3FD5, 0x44F2}, {4, 0x74CE, 0x42A3, 0x5173}, {4, 0x753C, 0x3597, 0x4CC8},
    {4, 0x6F15, 0x44C5, 0x5D75}, {4, 0x70DD, 0x382D, 0x59BD}, {4, 0x6FE6, 0x2C00, 0x5498}, {4, 0x530B, 0x0EF3, 0x2C2C},
    {4, 0x5759, 0x0D6F, 0x386E}, {4, 0x4A83, 0x09D0, 0x34A7}, {4, 0x59E8, 0x0E73, 0x459F}, {4, 0x4E21, 0x0981, 0x4216},
    {4, 0x4189, 0x0793, 0x3E72}, {4, 0x14E1, 0x2405, 0x27EE}, {4, 0x1771, 0x1B1F, 0x312B}, {4, 0x0F14, 0x25ED, 0x3380},
    {4, 0x1BF4, 0x144F, 0x3BE1}, {4, 0x12C6, 0x1D9F, 0x3E09}, {4, 0x0C13, 0x28D4, 0x404F}, {4, 0x12D6, 0x61EC, 0x3E14},
    {4, 0x0D67, 0x58C7, 0x45B2}, {4, 0x1512, 0x6315, 0x4AEB}, {4, 0x0AD8, 0x4E3F, 0x4DB3}, {4, 0x10D4, 0x58B9, 0x532F},
    {4, 0x1966, 0x61CF, 0x579C}, {4, 0x4FBF, 0x731C, 0x5003}, {4, 0x471B, 0x7133, 0x59A6}, {4, 0x5435, 0x6CC3, 0x5A8B},
    {4, 0x3E38, 0x6C33, 0x6274}, {4, 0x4AFA, 0x6922, 0x644F}, {4, 0x5718, 0x63C4, 0x6426}, {4, 0x6C00, 0x1D89, 0x4213},
    {4, 0x69C4, 0x1C60, 0x353C}, {4, 0x716F, 0x26AD, 0x3A75}, {4, 0x6570, 0x1DA6, 0x288B}, {4, 0x6E03, 0x26BC, 0x2CF7},
    {4, 0x73FF, 0x3136, 0x3274}, {4, 0x2F18, 0x0C59, 0x3024}, {4, 0x2AA1, 0x12B2, 0x259C}, {4, 0x37BB, 0x0E41, 0x2681},
    {4, 0x27BE, 0x1BB1, 0x1C01}, {4, 0x33DC, 0x1653, 0x1BD8}, {4, 0x409E, 0x1342, 0x1DB3}, {4, 0x0769, 0x3FA0, 0x3B35},
    {4, 0x099A, 0x49DE, 0x335F}, {4, 0x0A08, 0x3CD2, 0x2EB4}, {4, 0x0EF0, 0x5375, 0x2B8F}, {4, 0x0DF9, 0x4748, 0x266A},
    {4, 0x0FC1, 0x3AB0, 0x22B2}, {4, 0x2BCB, 0x7081, 0x53FB}, {4, 0x3453, 0x75A5, 0x4B80}, {4, 0x277D, 0x7206, 0x47B8},
    {4, 0x3D4D, 0x77E2, 0x41B5}, {4, 0x30B5, 0x75F4, 0x3E10}, {4, 0x24EE, 0x7102, 0x3A88}, {4, 0x69F6, 0x5B70, 0x5839},
    {4, 0x6FC2, 0x5988, 0x4CA7}, {4, 0x6765, 0x6456, 0x4EFC}, {4, 0x72C3, 0x56A1, 0x3FD8}, {4, 0x6C10, 0x61D6, 0x421D},
    {4, 0x62E2, 0x6B26, 0x4446}, {4, 0x3CD5, 0x1BD6, 0x6B45}, {4, 0x3A9A, 0x130A, 0x61D8}, {4, 0x4770, 0x16A9, 0x65A0},
    {4, 0x392C, 0x0C6C, 0x5632}, {4, 0x4587, 0x0E7E, 0x5A85}, {4, 0x518B, 0x134D, 0x5D5F}, {4, 0x2675, 0x236B, 0x69BE},
    {4, 0x1BAB, 0x257F, 0x62A3}, {4, 0x2408, 0x1AB0, 0x604E}, {4, 0x12B1, 0x289A, 0x5915}, {4, 0x1995, 0x1D63, 0x5785},
    {4, 0x2292, 0x1415, 0x54A7}, {4, 0x25B9, 0x39B3, 0x71B7}, {4, 0x2298, 0x4645, 0x6FE6}, {4, 0x1AEE, 0x3BF8, 0x6AAE},
    {4, 0x2082, 0x52AA, 0x6B0C}, {4, 0x1823, 0x4926, 0x672E}, {4, 0x11F3, 0x3F1B, 0x6123}, {4, 0x3BA5, 0x3FE3, 0x782B},
    {4, 0x45D0, 0x4812, 0x774E}, {4, 0x38B6, 0x4C83, 0x7669}, {4, 0x4F87, 0x507C, 0x7344}, {4, 0x4332, 0x554C, 0x73DB},
    {4, 0x36A7, 0x58EA, 0x7191}, {4, 0x49ED, 0x2D6E, 0x742F}, {4, 0x54A6, 0x2869, 0x6E9E}, {4, 0x5438, 0x3574, 0x7349},
    {4, 0x5EC5, 0x2512, 0x6661}, {4, 0x5F3F, 0x310C, 0x6C08}, {4, 0x5DF4, 0x3DD7, 0x6F3E}, {5, 0x3FFD, 0x3F87, 0x0027},
    {5, 0x7929, 0x3F87, 0x237D}, {5, 0x51A8, 0x0927, 0x237D}, {5, 0x11BC, 0x1DEC, 0x237D}, {5, 0x11BC, 0x6122, 0x237D},
    {5, 0x51A8, 0x75E7, 0x237D}, {5, 0x6E3E, 0x1DEC, 0x5CAA}, {5, 0x2E52, 0x0927, 0x5CAA}, {5, 0x06D0, 0x3F87, 0x5CAA},
    {5, 0x2E52, 0x75E7, 0x5CAA}, {5, 0x6E3E, 0x6122, 0x5CAA}, {5, 0x3FFD, 0x3F87, 0x8000}, {5, 0x4E07, 0x3F87, 0x01B7},
    {5, 0x5B61, 0x3F87, 0x0652}, {5, 0x6765, 0x3F87, 0x0DBF}, {5, 0x717D, 0x3F87, 0x17A1}, {5, 0x4453, 0x322D, 0x01B7},
    {5, 0x4874, 0x257A, 0x0652}, {5, 0x4C2A, 0x1A0D, 0x0DBF}, {5, 0x4F49, 0x1074, 0x17A1}, {5, 0x34A1, 0x3747, 0x01B7},
    {5, 0x29D4, 0x2F6E, 0x0652}, {5, 0x201B, 0x285E, 0x0DBF}, {5, 0x17F1, 0x226F, 0x17A1}, {5, 0x34A1, 0x47C8, 0x01B7},
    {5, 0x29D4, 0x4FA1, 0x0652}, {5, 0x201B, 0x56B1, 0x0DBF}, {5, 0x17F1, 0x5CA0, 0x17A1}, {5, 0x4453, 0x4CE1, 0x01B7},
    {5, 0x4874, 0x5995, 0x0652}, {5, 0x4C2A, 0x6502, 0x0DBF}, {5, 0x4F49, 0x6E9B, 0x17A1}, {5, 0x75D3, 0x322D, 0x204F},
    {5, 0x6FDC, 0x257A, 0x1EAD}, {5, 0x678F, 0x1A0D, 0x1EAD}, {5, 0x5D53, 0x1074, 0x204F}, {5, 0x43ED, 0x0833, 0x204F},
    {5, 0x3601, 0x09F3, 0x1EAD}, {5, 0x2892, 0x0E50, 0x1EAD}, {5, 0x1C48, 0x1515, 0x204F}, {5, 0x0C96, 0x2AB0, 0x204F},
    {5, 0x09F2, 0x3877, 0x1EAD}, {5, 0x09F2, 0x4697, 0x1EAD}, {5, 0x0C96, 0x545F, 0x204F}, {5, 0x1C48, 0x69FA, 0x204F},
    {5, 0x2892, 0x70BE, 0x1EAD}, {5, 0x3601, 0x751C, 0x1EAD}, {5, 0x43ED, 0x76DB, 0x204F}, {5, 0x5D53, 0x6E9B, 0x204F},
    {5, 0x678F, 0x6502, 0x1EAD}, {5, 0x6FDC, 0x5995, 0x1EAD}, {5, 0x75D3, 0x4CE1, 0x204F}, {5, 0x7CD8, 0x3747, 0x2E59},
    {5, 0x7D8E, 0x2F6E, 0x3A11}, {5, 0x7B43, 0x285E, 0x4615}, {5, 0x7613, 0x226F, 0x51CE}, {5, 0x4AF2, 0x031A, 0x2E59},
    {5, 0x43B3, 0, 0x3A11}, {5, 0x3C46, 0, 0x4615}, {5, 0x3508, 0x031A, 0x51CE}, {5, 0x09E7, 0x226F, 0x2E59},
    {5, 0x04B7, 0x285E, 0x3A11}, {5, 0x026B, 0x2F6E, 0x4615}, {5, 0x0321, 0x3747, 0x51CE}, {5, 0x139B, 0x69FA, 0x2E59},
    {5, 0x17A4, 0x70BE, 0x3A11}, {5, 0x1DA6, 0x751C, 0x4615}, {5, 0x2555, 0x76DB, 0x51CE}, {5, 0x5AA4, 0x76DB, 0x2E59},
    {5, 0x6254, 0x751C, 0x3A11}, {5, 0x6856, 0x70BE, 0x4615}, {5, 0x6C5F, 0x69FA, 0x51CE}, {5, 0x7CD8, 0x47C8, 0x2E59},
    {5, 0x7D8E, 0x4FA1, 0x3A11}, {5, 0x7B43, 0x56B1, 0x4615}, {5, 0x7613, 0x5CA0, 0x51CE}, {5, 0x5AA4, 0x0833, 0x2E59},
    {5, 0x6254, 0x09F3, 0x3A11}, {5, 0x6856, 0x0E50, 0x4615}, {5, 0x6C5F, 0x1515, 0x51CE}, {5, 0x139B, 0x1515, 0x2E59},
    {5, 0x17A4, 0x0E50, 0x3A11}, {5, 0x1DA6, 0x09F3, 0x4615}, {5, 0x2555, 0x0833, 0x51CE}, {5, 0x09E7, 0x5CA0, 0x2E59},
    {5, 0x04B7, 0x56B1, 0x3A11}, {5, 0x026B, 0x4FA1, 0x4615}, {5, 0x0321, 0x47C8, 0x51CE}, {5, 0x4AF2, 0x7BF5, 0x2E59},
    {5, 0x43B3, 0x7F0F, 0x3A11}, {5, 0x3C46, 0x7F0F, 0x4615}, {5, 0x3508, 0x7BF5, 0x51CE}, {5, 0x63B2, 0x1515, 0x5FD8},
    {5, 0x5768, 0x0E50, 0x617A}, {5, 0x49F9, 0x09F3, 0x617A}, {5, 0x3C0D, 0x0833, 0x5FD8}, {5, 0x22A7, 0x1074, 0x5FD8},
    {5, 0x186B, 0x1A0D, 0x617A}, {5, 0x101D, 0x257A, 0x617A}, {5, 0x0A26, 0x322D, 0x5FD8}, {5, 0x0A26, 0x4CE1, 0x5FD8},
    {5, 0x101D, 0x5995, 0x617A}, {5, 0x186B, 0x6502, 0x617A}, {5, 0x22A7, 0x6E9B, 0x5FD8}, {5, 0x3C0D, 0x76DB, 0x5FD8},
    {5, 0x49F9, 0x751C, 0x617A}, {5, 0x5768, 0x70BE, 0x617A}, {5, 0x63B2, 0x69FA, 0x5FD8}, {5, 0x7364, 0x545F, 0x5FD8},
    {5, 0x7608, 0x4697, 0x617A}, {5, 0x7608, 0x3877, 0x617A}, {5, 0x7364, 0x2AB0, 0x5FD8}, {5, 0x4B58, 0x3747, 0x7E70},
    {5, 0x5626, 0x2F6E, 0x79D5}, {5, 0x5FDF, 0x285E, 0x7268}, {5, 0x6809, 0x226F, 0x6886}, {5, 0x3BA6, 0x322D, 0x7E70},
    {5, 0x3786, 0x257A, 0x79D5}, {5, 0x33CF, 0x1A0D, 0x7268}, {5, 0x30B1, 0x1074, 0x6886}, {5, 0x31F3, 0x3F87, 0x7E70},
    {5, 0x2498, 0x3F87, 0x79D5}, {5, 0x1894, 0x3F87, 0x7268}, {5, 0x0E7D, 0x3F87, 0x6886}, {5, 0x3BA6, 0x4CE1, 0x7E70},
    {5, 0x3786, 0x5995, 0x79D5}, {5, 0x33CF, 0x6502, 0x7268}, {5, 0x30B1, 0x6E9B, 0x6886}, {5, 0x4B58, 0x47C8, 0x7E70},
    {5, 0x5626, 0x4FA1, 0x79D5}, {5, 0x5FDF, 0x56B1, 0x7268}, {5, 0x6809, 0x5CA0, 0x6886}, {5, 0x5283, 0x3212, 0x0465},
    {5, 0x6015, 0x31F4, 0x0A7D}, {5, 0x56D1, 0x2533, 0x0A7D}, {5, 0x6C28, 0x31EF, 0x13EA}, {5, 0x6460, 0x2518, 0x12A7},
    {5, 0x5A91, 0x19B9, 0x13EA}, {5, 0x38E9, 0x29C0, 0x0465}, {5, 0x3CFE, 0x1CCF, 0x0A7D}, {5, 0x2E01, 0x21AE, 0x0A7D},
    {5, 0x40B5, 0x1152, 0x13EA}, {5, 0x3217, 0x14C1, 0x12A7}, {5, 0x243F, 0x1A91, 0x13EA}, {5, 0x2917, 0x3F87, 0x0465},
    {5, 0x1E0B, 0x37A6, 0x0A7D}, {5, 0x1E0B, 0x4769, 0x0A7D}, {5, 0x1443, 0x3091, 0x13EA}, {5, 0x1303, 0x3F87, 0x12A7},
    {5, 0x1443, 0x4E7E, 0x13EA}, {5, 0x38E9, 0x554F, 0x0465}, {5, 0x2E01, 0x5D61, 0x0A7D}, {5, 0x3CFE, 0x6240, 0x0A7D},
    {5, 0x243F, 0x647D, 0x13EA}, {5, 0x3217, 0x6A4D, 0x12A7}, {5, 0x40B5, 0x6DBD, 0x13EA}, {5, 0x5283, 0x4CFD, 0x0465},
    {5, 0x56D1, 0x59DB, 0x0A7D}, {5, 0x6015, 0x4D1B, 0x0A7D}, {5, 0x5A91, 0x6556, 0x13EA}, {5, 0x6460, 0x59F7, 0x12A7},
    {5, 0x6C28, 0x4D20, 0x13EA}, {5, 0x7F9C, 0x3F87, 0x39DE}, {5, 0x7F19, 0x4769, 0x4679}, {5, 0x7F19, 0x37A6, 0x4679},
    {5, 0x7B0B, 0x4E7E, 0x536F}, {5, 0x7CBB, 0x3F87, 0x53FD}, {5, 0x7B0B, 0x3091, 0x536F}, {5, 0x53A6, 0x0306, 0x39DE},
    {5, 0x5AFC, 0x05F1, 0x4679}, {5, 0x4BFF, 0x0112, 0x4679}, {5, 0x6078, 0x0BFD, 0x536F}, {5, 0x52C2, 0x05C3, 0x53FD},
    {5, 0x4401, 0x02BE, 0x536F}, {5, 0x0C85, 0x1A22, 0x39DE}, {5, 0x1190, 0x140F, 0x4679}, {5, 0x084C, 0x20CF, 0x4679},
    {5, 0x1902, 0x10B6, 0x536F}, {5, 0x0ED9, 0x1BD3, 0x53FD}, {5, 0x076B, 0x28EC, 0x536F}, {5, 0x0C85, 0x64EC, 0x39DE},
    {5, 0x084C, 0x5E40, 0x4679}, {5, 0x1190, 0x6B00, 0x4679}, {5, 0x076B, 0x5622, 0x536F}, {5, 0x0ED9, 0x633B, 0x53FD},
    {5, 0x1902, 0x6E58, 0x536F}, {5, 0x53A6, 0x7C09, 0x39DE}, {5, 0x4BFF, 0x7DFC, 0x4679}, {5, 0x5AFC, 0x791E, 0x4679},
    {5, 0x4401, 0x7C51, 0x536F}, {5, 0x52C2, 0x794C, 0x53FD}, {5, 0x6078, 0x7311, 0x536F}, {5, 0x7375, 0x1A22, 0x4649},
    {5, 0x6E6A, 0x140F, 0x39AE}, {5, 0x77AE, 0x20CF, 0x39AE}, {5, 0x66F8, 0x10B6, 0x2CB7}, {5, 0x7121, 0x1BD3, 0x2C2A},
    {5, 0x788F, 0x28EC, 0x2CB7}, {5, 0x2C54, 0x0306, 0x4649}, {5, 0x24FD, 0x05F1, 0x39AE}, {5, 0x33FB, 0x0112, 0x39AE},
    {5, 0x1F82, 0x0BFD, 0x2CB7}, {5, 0x2D38, 0x05C3, 0x2C2A}, {5, 0x3BF8, 0x02BE, 0x2CB7}, {5, 0x005E, 0x3F87, 0x4649},
    {5, 0x00E0, 0x4769, 0x39AE}, {5, 0x00E0, 0x37A6, 0x39AE}, {5, 0x04EF, 0x4E7E, 0x2CB7}, {5, 0x033F, 0x3F87, 0x2C2A},
    {5, 0x04EF, 0x3091, 0x2CB7}, {5, 0x2C54, 0x7C09, 0x4649}, {5, 0x33FB, 0x7DFC, 0x39AE}, {5, 0x24FD, 0x791E, 0x39AE},
    {5, 0x3BF8, 0x7C51, 0x2CB7}, {5, 0x2D38, 0x794C, 0x2C2A}, {5, 0x1F82, 0x7311, 0x2CB7}, {5, 0x7375, 0x64EC, 0x4649},
    {5, 0x77AE, 0x5E40, 0x39AE}, {5, 0x6E6A, 0x6B00, 0x39AE}, {5, 0x788F, 0x5622, 0x2CB7}, {5, 0x7121, 0x633B, 0x2C2A},
    {5, 0x66F8, 0x6E58, 0x2CB7}, {5, 0x4710, 0x29C0, 0x7BC1}, {5, 0x42FB, 0x1CCF, 0x75AA}, {5, 0x51F9, 0x21AE, 0x75AA},
    {5, 0x3F45, 0x1152, 0x6C3D}, {5, 0x4DE3, 0x14C1, 0x6D80}, {5, 0x5BBB, 0x1A91, 0x6C3D}, {5, 0x2D76, 0x3212, 0x7BC1},
    {5, 0x1FE5, 0x31F4, 0x75AA}, {5, 0x2928, 0x2533, 0x75AA}, {5, 0x13D1, 0x31EF, 0x6C3D}, {5, 0x1B9A, 0x2518, 0x6D80},
    {5, 0x2569, 0x19B9, 0x6C3D}, {5, 0x2D76, 0x4CFD, 0x7BC1}, {5, 0x2928, 0x59DB, 0x75AA}, {5, 0x1FE5, 0x4D1B, 0x75AA},
    {5, 0x2569, 0x6556, 0x6C3D}, {5, 0x1B9A, 0x59F7, 0x6D80}, {5, 0x13D1, 0x4D20, 0x6C3D}, {5, 0x4710, 0x554F, 0x7BC1},
    {5, 0x51F9, 0x5D61, 0x75AA}, {5, 0x42FB, 0x6240, 0x75AA}, {5, 0x5BBB, 0x647D, 0x6C3D}, {5, 0x4DE3, 0x6A4D, 0x6D80},
    {5, 0x3F45, 0x6DBD, 0x6C3D}, {5, 0x56E3, 0x3F87, 0x7BC1}, {5, 0x61EF, 0x37A6, 0x75AA}, {5, 0x61EF, 0x4769, 0x75AA},
    {5, 0x6BB6, 0x3091, 0x6C3D}, {5, 0x6CF6, 0x3F87, 0x6D80}, {5, 0x6BB6, 0x4E7E, 0x6C3D},
};

static FireworkPoint* fireworkShapes[14] = {
    fireworkPoints0, fireworkPoints1, fireworkPoints2, fireworkPoints3,
    fireworkPoints4, fireworkPoints5, fireworkPoints6, fireworkPoints7,
    fireworkPoints8, fireworkPoints9, fireworkPoints10, fireworkPoints11,
    fireworkPoints12, fireworkPoints13,
};

/* Factor on the speed of each shape, 100000 = 1. */
static s32 fireworkSpeedScales[14] = {
    140000, 70000, 110000, 140000, 100000, 110000, 120000,
    129999, 129999, 129999, 120000, 140000, 129999, 180000,
};

static u32 lbl_3_data_16EC0[3] = {
    0x8F5C0AFF, 0xFF0000FF, 0xF1DA95FF,
};

/* A shape's own colours, or NULL for a part of fireworkColors. */
static u32* fireworkShapeColors[14] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL,
};

/* A shape starts at one of the first 16 and adds the color of each point. */
static u32 fireworkColors[24] = {
    0xFF4040FF, 0x40FF40FF, 0x4040FFFF, 0xFFFF40FF, 0xFF40FFFF, 0x40FFFFFF, 0xFF6060FF, 0x60FF60FF,
    0x6060FFFF, 0xFFFF60FF, 0xFF60FFFF, 0x60FFFFFF, 0xF5FFFAFF, 0x60FFFFFF, 0xFFD700FF, 0xFF60FFFF,
    0xFFFF60FF, 0x98FB98FF, 0x6060FFFF, 0x7FFFD4FF, 0x60FF60FF, 0xAFEEEEFF, 0x40FFFFFF, 0xFF6060FF,
};

static FireworkParams fireworkParams = {
    0, 11, 150000, 300,
    400, 500, 300, 255, 2, 15, 100, 100, 10, 64, 64, 192, 60, 128,
};

static ParticleBurstParams fireworkSparkParams = {
    0, 12, 1, 480000,
    30000, 68000, 40, 20, 101000, 101000, 0, 128, 12000000, 0, 0, 0, 0, 0, 0, 0,
};

static f32 lbl_3_data_16FFC = 0.5f;

static s32 footGroundedHeights[] = {
    55000, 50000, 50000, 50000, 50000, 25000,
    52999, 24000, 24000, 50000, 50000, 120000,
    50000, 24000, -10010000, 35000, 50000, 50000,
    50000, 50000, 50000, 50000, 50000, 50000,
    50000, 50000, 50000, 50000, 30000, 24000,
    24000, 24000, 24000, 50000, 50000, 50000,
    50000, -10010000, 40000, 50000, 37000, 50000,
    50000, 50000, 52999, 52999, 52999, 52999,
    50000, 50000, 50000, 50000, 50000, 50000,
};
CHECK_ROWS(footGroundedHeights, NUM_CHOOSABLE_CHARACTERS);

static s32 screenParticleParams[6] = {
    50, 2000, 1200000, 100000, 100000, 60,
};

extern int sceneParticle_compareDepth(const void* aPtr, const void* bPtr);

void sceneFx_clearPaused(void);
void sceneFx_queueClearPaused(void);

// .text:0x000C0824 size:0x30
void sceneFx_queueClearPaused(void) {
    insertSceneTask(sceneFx_clearPaused, 0xFFFF);
}

// .text:0x000C0810 size:0x14
void sceneFx_clearPaused(void) {
    g_SceneEffects.paused = FALSE;
}

// .text:0x000C07B0 size:0x60 mapped:0x8070A844
void batterSwingTrail_start(void) {
    if (particleGroupTypeExists(0x10) != 0 || allocParticleEffect(batterSwingTrail_draw, DEMO_VALUE(1, PARTICLE_PRIORITY_DEFAULT), 0, 0, 0, 0x10) != NULL) {
        batterSwingTrailState = BATTER_SWING_TRAIL_STATE_INIT;
    }
}

// .text:0x000C07A0 size:0x10 mapped:0x8070A834
void batterSwingTrail_fadeOut(void) {
    batterSwingTrailState = BATTER_SWING_TRAIL_STATE_FADE_OUT;
}

// .text:0x000C0770 size:0x30 mapped:0x8070A804
void batterSwingTrail_stop(void) {
    freeParticleGroupsOfType(0x10);
    batterSwingTrailPointCount = 0;
}

// .text:0x000C0134 size:0x63C mapped:0x806FF1C8
int batterSwingTrail_draw(u8* group) {
    Vec spline[2][48];
    Vec off[2];
    Vec tmp;
    SceneBone* bone;
    SceneAnimModel* model;
    AnimObject* actor;
    int i;
    int m;
    int color;
    f32 t;
    u16 boneIndex;
    u8 state;

    // Duplicate character IDs use the first actor, even outside the nine fielding slots.
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        actor = ANIM_OBJ(i);
        if (actor != NULL && actor->charId == (s8)g_Batter.charID) {
            break;
        }
    }
    if (i >= HUGE_ANIM_OBJECT_COUNT) {
        return 1;
    }
    model = (struct _SceneAnimModel*)getAnimObjectActor((CharacterModel*)actor);
    state = batterSwingTrailState;
    switch (state) {
    case BATTER_SWING_TRAIL_STATE_INIT:
        batterSwingTrailAlpha = 0;
        batterSwingTrailFrame = 0;
        batterSwingTrailPointCount = 1;
        batterSwingTrailSkipFrame = 0;
        batterSwingTrailState = state + 1;
        break;
    case BATTER_SWING_TRAIL_STATE_FADE_IN:
#if VERSION >= VERSION_JP // the demos don't freeze the trail as a whole, only its counters
        if (g_System.animationsFrozen == 0)
#endif
        {
            batterSwingTrailAlpha += (g_System.animationsFrozen == 0) << 4;
            batterSwingTrailPointCount += (batterSwingTrailSkipFrame | (g_System.animationsFrozen != 0)) == 0;
            if (batterSwingTrailAlpha >= 0xFF) {
                batterSwingTrailAlpha = 0xFF;
                batterSwingTrailState = state + 1;
            }
        }
        break;
    case BATTER_SWING_TRAIL_STATE_FADE_OUT:
#if VERSION >= VERSION_JP // the demos don't freeze the trail as a whole
        if (g_System.animationsFrozen == 0)
#endif
        {
            batterSwingTrailAlpha -= (g_System.animationsFrozen == 0) << 4;
            batterSwingTrailPointCount -= (batterSwingTrailSkipFrame | (g_System.animationsFrozen != 0)) == 0;
            if (batterSwingTrailPointCount < 2) {
                batterSwingTrailAlpha = 0;
                batterSwingTrailState = BATTER_SWING_TRAIL_STATE_INIT;
                return 1;
            }
        }
        break;
    }
#if VERSION >= VERSION_JP // the demos don't freeze the trail as a whole
    if (g_System.animationsFrozen == 0)
#endif
    {
        boneIndex = actor->partBones[batterSwingTrailParams[6]];
        if (boneIndex != 0xFFFF) {
            bone = model->list->bones[boneIndex];
            off[0].x = (f32)batterSwingTrailParams[0] / 100000.0f;
            off[0].y = (f32)batterSwingTrailParams[1] / 100000.0f;
            off[0].z = (f32)batterSwingTrailParams[2] / 100000.0f;
            off[1].x = (f32)batterSwingTrailParams[3] / 100000.0f;
            off[1].y = (f32)batterSwingTrailParams[4] / 100000.0f;
            off[1].z = (f32)batterSwingTrailParams[5] / 100000.0f;
            if (batterSwingTrailPointCount > 1 && batterSwingTrailSkipFrame == 0 && g_System.animationsFrozen == 0) {
                batterSwingTrailPoints[0][0].x = batterSwingTrailLastPoint[0].x;
                batterSwingTrailPoints[0][0].y = batterSwingTrailLastPoint[0].y;
                batterSwingTrailPoints[0][0].z = batterSwingTrailLastPoint[0].z;
                batterSwingTrailPoints[1][0].x = batterSwingTrailLastPoint[1].x;
                batterSwingTrailPoints[1][0].y = batterSwingTrailLastPoint[1].y;
                batterSwingTrailPoints[1][0].z = batterSwingTrailLastPoint[1].z;
                memmove(&batterSwingTrailPoints[0][1], &batterSwingTrailPoints[0][0], (batterSwingTrailPointCount - 1) * sizeof(Vec));
                memmove(&batterSwingTrailPoints[1][1], &batterSwingTrailPoints[1][0], (batterSwingTrailPointCount - 1) * sizeof(Vec));
            }
            PSMTXMultVec(bone->worldMtx, &off[0], &tmp);
            batterSwingTrailPoints[0][0].x = actor->pos.x + tmp.x;
            batterSwingTrailPoints[0][0].y = actor->pos.y + tmp.y;
            batterSwingTrailPoints[0][0].z = actor->pos.z + tmp.z;
            PSMTXMultVec(bone->worldMtx, &off[1], &tmp);
            batterSwingTrailPoints[1][0].x = actor->pos.x + tmp.x;
            batterSwingTrailPoints[1][0].y = actor->pos.y + tmp.y;
            batterSwingTrailPoints[1][0].z = actor->pos.z + tmp.z;
            if (batterSwingTrailSkipFrame == 0 && g_System.animationsFrozen == 0) {
                batterSwingTrailLastPoint[0].x = batterSwingTrailPoints[0][0].x;
                batterSwingTrailLastPoint[0].y = batterSwingTrailPoints[0][0].y;
                batterSwingTrailLastPoint[0].z = batterSwingTrailPoints[0][0].z;
                batterSwingTrailLastPoint[1].x = batterSwingTrailPoints[1][0].x;
                batterSwingTrailLastPoint[1].y = batterSwingTrailPoints[1][0].y;
                batterSwingTrailLastPoint[1].z = batterSwingTrailPoints[1][0].z;
            }
        }
        batterSwingTrailFrame = (batterSwingTrailFrame + (g_System.animationsFrozen == 0)) % 16;
    }
    if (batterSwingTrailPointCount >= 3) {
        spline3D_resample(spline[0], (Vec*)batterSwingTrailPoints[0], batterSwingTrailPointCount, batterSwingTrailPointCount * 3 + 1);
        spline3D_resample(spline[1], (Vec*)batterSwingTrailPoints[1], batterSwingTrailPointCount, batterSwingTrailPointCount * 3 + 1);
        GXLoadPosMtxImm(getDrawCamera(getCurrentDrawView())->view, GX_PNMTX0);
        loadParticleTexture((void*)g_SceneEffects.texture, 1, 0, 0);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
        GXSetCullMode(GX_CULL_NONE);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, ((batterSwingTrailPointCount - 1) * 3 + 1) * 2);
        m = (batterSwingTrailPointCount - 1) * 3;
        for (i = 0; i < (batterSwingTrailPointCount - 1) * 3 + 1; i++) {
            color = (batterSwingTrailAlpha - i * batterSwingTrailAlpha / m) | 0xFFFFFF00;
            GXPosition3f32(spline[0][i].x, spline[0][i].y, spline[0][i].z);
            GXColor1u32(color);
            t = (f32)i / (f32)m;
            GXTexCoord2f32(t, 0.0f);
            GXPosition3f32(spline[1][i].x, spline[1][i].y, spline[1][i].z);
            GXColor1u32(color);
            GXTexCoord2f32(t, 1.0f);
        }
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    }
    batterSwingTrailSkipFrame = (batterSwingTrailSkipFrame + 2 - (g_System.animationsFrozen == 0)) % 2;
    return 0;
}

// .text:0x000BFDA4 size:0x390 mapped:0x806FEE38
f32 spriteAnim_interpKeys(HudKey* keys, int count, int endFrame, u8 index, u8* outIndex, f32 t) {
    int dir;
    f32 span;
    f32 value;
    f32 delta;
    f32 half;
    f32 sign;
    f32 localT;
    HudKey* next;

    if (index < count - 1 && (f32)keys[index + 1].frame <= t) {
        dir = 1;
    } else if (index != 0 && (f32)keys[index].frame > t) {
        dir = -1;
    }
    while ((index < count - 1 && (f32)keys[index + 1].frame <= t) || (index != 0 && (f32)keys[index].frame > t)) {
        index += dir;
    }
    if (index == count - 1) {
        span = endFrame - keys[index].frame;
        next = &keys[index];
    } else {
        span = keys[index + 1].frame - keys[index].frame;
        next = &keys[index + 1];
    }
    value = keys[index].value;
    localT = t - keys[index].frame;
    delta = next->value - value;
    switch (keys[index].type) {
    case HUD_KEY_TYPE_LINEAR:
        t = value + delta * localT / span;
        break;
    case HUD_KEY_TYPE_COSINE:
        half = keys[index].amp / 2;
        if (keys[index].rising != 0) {
            sign = half;
        } else {
            sign = -half;
        }
        if (keys[index].flags & 1) {
            if (keys[index].rising != 0) {
                delta -= keys[index].amp;
            } else {
                delta += keys[index].amp;
            }
        }
        t = half * cos(3.1415927f * ((f32)keys[index].rising + localT * (f32)keys[index].flags / span)) +
            ((value + sign) + delta * localT / span);
        break;
    case 2:
        break;
    }
    if (outIndex != NULL) {
        *outIndex = index;
    }
    return t;
}

// .text:0x000BFB3C size:0x268 mapped:0x806FEBD0
f32 spriteAnim_evalNode(HudNode* node, int frame, Mtx out, f32 t) {
    Mtx tmp;
    f32 v;

    PSMTXIdentity(out);
    PSMTXIdentity(tmp);
    if (node->ch[HUD_NODE_CHANNEL_SCALE_X] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_SCALE_X], node->count[HUD_NODE_CHANNEL_SCALE_X], frame, node->index[HUD_NODE_CHANNEL_SCALE_X], &node->index[HUD_NODE_CHANNEL_SCALE_X], t);
    } else {
        v = 1.0f;
    }
    out[0][0] = v;
    if (node->ch[HUD_NODE_CHANNEL_SCALE_Y] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_SCALE_Y], node->count[HUD_NODE_CHANNEL_SCALE_Y], frame, node->index[HUD_NODE_CHANNEL_SCALE_Y], &node->index[HUD_NODE_CHANNEL_SCALE_Y], t);
    } else {
        v = 1.0f;
    }
    out[1][1] = v;
    if (node->ch[HUD_NODE_CHANNEL_ROTATE_Z] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_ROTATE_Z], node->count[HUD_NODE_CHANNEL_ROTATE_Z], frame, node->index[HUD_NODE_CHANNEL_ROTATE_Z], &node->index[HUD_NODE_CHANNEL_ROTATE_Z], t);
    } else {
        v = 0.0f;
    }
    if (v) {
        PSMTXRotRad(tmp, 'Z', v);
        PSMTXConcat(tmp, out, out);
    }
    if (node->ch[HUD_NODE_CHANNEL_ROTATE_Y] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_ROTATE_Y], node->count[HUD_NODE_CHANNEL_ROTATE_Y], frame, node->index[HUD_NODE_CHANNEL_ROTATE_Y], &node->index[HUD_NODE_CHANNEL_ROTATE_Y], t);
    } else {
        v = 0.0f;
    }
    if (v) {
        PSMTXRotRad(tmp, 'Y', v);
        PSMTXConcat(tmp, out, out);
    }
    PSMTXIdentity(tmp);
    if (node->ch[HUD_NODE_CHANNEL_TRANSLATE_X] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_TRANSLATE_X], node->count[HUD_NODE_CHANNEL_TRANSLATE_X], frame, node->index[HUD_NODE_CHANNEL_TRANSLATE_X], &node->index[HUD_NODE_CHANNEL_TRANSLATE_X], t);
    } else {
        v = 0.0f;
    }
    tmp[0][3] = v;
    if (node->ch[HUD_NODE_CHANNEL_TRANSLATE_Y] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_TRANSLATE_Y], node->count[HUD_NODE_CHANNEL_TRANSLATE_Y], frame, node->index[HUD_NODE_CHANNEL_TRANSLATE_Y], &node->index[HUD_NODE_CHANNEL_TRANSLATE_Y], t);
    } else {
        v = 0.0f;
    }
    tmp[1][3] = v;
    if (node->ch[HUD_NODE_CHANNEL_TRANSLATE_Z] != NULL) {
        v = spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_TRANSLATE_Z], node->count[HUD_NODE_CHANNEL_TRANSLATE_Z], frame, node->index[HUD_NODE_CHANNEL_TRANSLATE_Z], &node->index[HUD_NODE_CHANNEL_TRANSLATE_Z], t);
    } else {
        v = 0.0f;
    }
    tmp[2][3] = v;
    PSMTXConcat(tmp, out, out);
    if (node->ch[HUD_NODE_CHANNEL_ALPHA] != NULL) {
        return spriteAnim_interpKeys(node->ch[HUD_NODE_CHANNEL_ALPHA], node->count[HUD_NODE_CHANNEL_ALPHA], frame, node->index[HUD_NODE_CHANNEL_ALPHA], &node->index[HUD_NODE_CHANNEL_ALPHA], t);
    }
    return 1.0f;
}

// .text:0x000BF8F8 size:0x244 mapped:0x806FE98C
void spriteAnim_draw(HudObj* obj, Mtx view, Vec* origin, HudEvalFn eval) {
    Mtx concat;
    Mtx inv;
    VecXYZ quad[4];
    Vec out;
    u8 alpha;
    int i;
    int j;

    if (eval == NULL) {
        eval = spriteAnim_evalNode;
    }
    PSMTXInverse(view, inv);
    inv[0][3] = 0.0f;
    inv[1][3] = 0.0f;
    inv[2][3] = 0.0f;
    memset(quad, 0, sizeof(quad));
    for (i = 0; i < obj->count; i++) {
        alpha = 255.0f * eval(&obj->nodes[i], (int)obj->frame, concat, obj->time);
        if (alpha != 0) {
            quad[0].x = obj->nodes[i].x;
            quad[0].y = obj->nodes[i].y;
            quad[1].x = obj->nodes[i].x + obj->nodes[i].w;
            quad[1].y = obj->nodes[i].y;
            quad[2].x = obj->nodes[i].x + obj->nodes[i].w;
            quad[2].y = obj->nodes[i].y + obj->nodes[i].h;
            quad[3].x = obj->nodes[i].x;
            quad[3].y = obj->nodes[i].y + obj->nodes[i].h;
            PSMTXConcat(inv, concat, concat);
            loadParticleTexture(obj->textures[obj->nodes[i].texture], obj->nodes[i].subTexture, 0, 0);
            GXBegin(GX_QUADS, GX_VTXFMT0, 4);
            for (j = 0; j < 4; j++) {
                PSMTXMultVec(concat, (Vec*)&quad[j], &out);
                GXPosition3f32(origin->x + out.x, origin->y + out.y, origin->z + out.z);
                GXColor1u32(0xFFFFFF00 | alpha);
                GXTexCoord2f32((f32)particleQuadTexCoords[j * 2], (f32)particleQuadTexCoords[j * 2 + 1]);
            }
        }
    }
}

// .text:0x000BF878 size:0x80 mapped:0x806FE90C
BOOL sceneFx_requestEffectFile(void) {
    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        g_SceneEffects.hudModel = ARAMTransfer(&teamStarModelFileDescriptorGame, 0, 0, 0);
        insertSceneTask(sceneFx_initEffectFile, 0);
        g_SceneEffects.hudLoaded = TRUE;
        return TRUE;
    }
    return FALSE;
}

// .text:0x000BF6C0 size:0x1B8 mapped:0x806FE754
void sceneFx_initEffectFile(void) {
    u32 out[6];
    u8* hud;
    int i;
    AnimObject* actor;

    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        processStadiumFileObjects(effectFileObjectTypes, ARRAY_COUNT(effectFileObjectTypes), (u8*)g_SceneEffects.hudModel, out);
        g_SceneEffects.texture = ((u32*)g_SceneEffects.hudModel)[0];
        setEffectTexture((void*)g_SceneEffects.texture);
        registerUIContainer(((void**)g_SceneEffects.hudModel)[1], ((void**)g_SceneEffects.hudModel)[2], 4);
        hugeAnimStruct.actorTables[4] = ActorObjectInitTable(1);
        initActorObjectEntry(hugeAnimStruct.actorTables[4], 0, 0, ((void**)g_SceneEffects.hudModel)[out[4]], 0, 0);
        resetShadowBlobs(stadiumFootprintsEnabled[g_d_GameSettings.StadiumID]);
        setShadowBlobColor(stadiumFootprintColors[g_d_GameSettings.StadiumID * 3], stadiumFootprintColors[g_d_GameSettings.StadiumID * 3 + 1], stadiumFootprintColors[g_d_GameSettings.StadiumID * 3 + 2]);
        hud = ((u8**)g_SceneEffects.hudModel)[6];
        g_SceneEffects._3B1 = 1;
        for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
            actor = ANIM_OBJ(i);
            if (actor != NULL) {
                setShadowBlobTexture(i, (TextureBody*)(hud + 4), footprintSizes[actor->charId][0], footprintSizes[actor->charId][1]);
            } else {
                setShadowBlobTexture(i, (TextureBody*)(hud + 4), footprintSizes[0][0], footprintSizes[0][1]);
            }
        }
        ballTrail_initTextures((void*)g_SceneEffects.texture);
        g_SceneEffects.contactWordFiles = ARAMTransfer(&contactWordModelsFileDescriptor, 0, 0, 0);
        currentDrawingItem->func = contactWord_loadModels;
    }
}

// .text:0x000BF238 size:0x488 mapped:0x806FE2CC
void contactWord_loadModels(void) {
    void* tex;
    void* layout;
    void* geo;
    s32 i;
    s32 actorCount;
    void* anim;
    ActorObjectEntry* act;
    MorphEffect* effect;

    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        actorCount = 0;
        g_SceneEffects.actorList = ActorObjectInitTable(7);
        for (i = 0; i < 44; i++) {
            if (g_SceneEffects.contactWordFiles[i] != 0) {
                g_SceneEffects.contactWordFiles[i] += (u32)g_SceneEffects.contactWordFiles;
                switch (i) {
                case 0:
                case 8:
                case 18:
                case 24:
                case 30:
                case 36:
                    tex = (void*)g_SceneEffects.contactWordFiles[i];
                    convertTextureHeader(tex);
                    break;
                case 1:
                case 9:
                case 19:
                case 25:
                case 31:
                case 37:
                    layout = (void*)g_SceneEffects.contactWordFiles[i];
                    LoadActorLayout(layout);
                    break;
                case 2:
                case 10:
                case 20:
                case 26:
                case 32:
                case 38:
                    geo = (void*)g_SceneEffects.contactWordFiles[i];
                    convertGeometryAndSknHeader(geo, NULL);
                    break;
                case 3:
                case 11:
                case 21:
                case 27:
                case 33:
                case 39:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    ANIMGet(anim);
                    UpdateTexturePalettePointers(geo, tex);
                    haveActLayoutPointToGeoHeader(layout, geo);
                    initActorObjectEntry(g_SceneEffects.actorList, (u16)actorCount, (u16)actorCount, layout, (int)anim, 0);
                    act = &g_SceneEffects.actorList->entries[actorCount];
                    ACTSetAnimation(act->actor, act->anim, NULL, act->seqNum, 0.0f, act->blendTime);
                    actorCount++;
                    break;
                case 4:
                case 5:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    effect = &g_SceneEffects.effects[i - 4];
                    effect->file = anim;
                    relocateMorphFile(anim);
                    bindMorphTracksToActor(anim, &g_SceneEffects.actorList->entries[0]);
                    break;
                case 12:
                case 13:
                case 14:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    effect = &g_SceneEffects.effects[i - 10];
                    effect->file = anim;
                    relocateMorphFile(anim);
                    bindMorphTracksToActor(anim, &g_SceneEffects.actorList->entries[1]);
                    break;
                case 22:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    effect = &g_SceneEffects.effects[i - 17];
                    effect->file = anim;
                    relocateMorphFile(anim);
                    bindMorphTracksToActor(anim, &g_SceneEffects.actorList->entries[2]);
                    break;
                case 28:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    effect = &g_SceneEffects.effects[i - 22];
                    effect->file = anim;
                    relocateMorphFile(anim);
                    bindMorphTracksToActor(anim, &g_SceneEffects.actorList->entries[3]);
                    break;
                case 34:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    effect = &g_SceneEffects.effects[i - 27];
                    effect->file = anim;
                    relocateMorphFile(anim);
                    bindMorphTracksToActor(anim, &g_SceneEffects.actorList->entries[4]);
                    break;
                case 40:
                case 41:
                    anim = (void*)g_SceneEffects.contactWordFiles[i];
                    effect = &g_SceneEffects.effects[i - 32];
                    effect->file = anim;
                    relocateMorphFile(anim);
                    bindMorphTracksToActor(anim, &g_SceneEffects.actorList->entries[5]);
                    break;
                case 6:
                case 7:
                    {
                        int index = i - 6;
                        g_SceneEffects.effects[index].header = (void*)g_SceneEffects.contactWordFiles[i];
                        effect = &g_SceneEffects.effects[index];
                        bindMorphFile(effect->file, effect);
                        selectMorphTrack(effect, 0, 0);
                    }
                    break;
                case 15:
                case 16:
                case 17:
                    {
                        int index = i - 13;
                        g_SceneEffects.effects[index].header = (void*)g_SceneEffects.contactWordFiles[i];
                        effect = &g_SceneEffects.effects[index];
                        bindMorphFile(effect->file, effect);
                        selectMorphTrack(effect, 0, 0);
                    }
                    break;
                case 23:
                    {
                        int index = i - 18;
                        g_SceneEffects.effects[index].header = (void*)g_SceneEffects.contactWordFiles[i];
                        effect = &g_SceneEffects.effects[index];
                        bindMorphFile(effect->file, effect);
                        selectMorphTrack(effect, 0, 0);
                    }
                    break;
                case 29:
                    {
                        int index = i - 23;
                        g_SceneEffects.effects[index].header = (void*)g_SceneEffects.contactWordFiles[i];
                        effect = &g_SceneEffects.effects[index];
                        bindMorphFile(effect->file, effect);
                        selectMorphTrack(effect, 0, 0);
                    }
                    break;
                case 35:
                    {
                        int index = i - 28;
                        g_SceneEffects.effects[index].header = (void*)g_SceneEffects.contactWordFiles[i];
                        effect = &g_SceneEffects.effects[index];
                        bindMorphFile(effect->file, effect);
                        selectMorphTrack(effect, 0, 0);
                    }
                    break;
                case 42:
                case 43:
                    {
                        int index = i - 34;
                        g_SceneEffects.effects[index].header = (void*)g_SceneEffects.contactWordFiles[i];
                        effect = &g_SceneEffects.effects[index];
                        bindMorphFile(effect->file, effect);
                        selectMorphTrack(effect, 0, 0);
                    }
                    break;
                }
            }
        }
        g_SceneEffects.hudLoaded = 0;
#if VERSION >= VERSION_JP // the demos keep the same task, with its own priority
        insertSceneTask(contactWord_init, 6);
        removeCurrentDrawingItem();
#else
        currentDrawingItem->func = contactWord_init;
#endif
    }
}

// .text:0x000BF20C size:0x2C mapped:0x806FE2A0
void sceneFx_clearAnimEventHooks(void) {
    setAnimEventOneShotHook(0);
    setAnimEventLoopHook(0);
}

// .text:0x000BF1AC size:0x60 mapped:0x806FE240
void pauseAnimations(void) {
    int i;

#if VERSION >= VERSION_JP // the demos start the particle system over
    resetParticleSystem();
#else
    initParticleSystem();
#endif
    chargeEffect_stopAll();
    perfectPitchTrail_stopAll();
    i = HUGE_ANIM_OBJECT_COUNT - 1;
    do {
        ANIM_POOL(i)->tevCallback = NULL;
    } while (i-- != 0);
    g_SceneEffects.paused = TRUE;
}

// .text:0x000BF158 size:0x54 mapped:0x806FE1EC
void spawnStadiumAmbientParticles(void) {
    if (g_d_GameSettings.StadiumID == STADIUM_ID_BOWSERS_CASTLE) {
        castleFlame_spawnAll();
    } else if (g_d_GameSettings.StadiumID == STADIUM_ID_WARIO_PALACE) {
        palaceFlame_spawnAll();
    } else if (g_d_GameSettings.StadiumID == STADIUM_ID_PEACH_GARDEN) {
        peachGarden_spawnFountainSpray();
    }
}

// .text:0x000BF070 size:0xE8 mapped:0x806FE104
void footprints_init(void) {
    u8* hud;
    int i;
    AnimObject* actor;

    resetShadowBlobs(stadiumFootprintsEnabled[g_d_GameSettings.StadiumID]);
    setShadowBlobColor(stadiumFootprintColors[g_d_GameSettings.StadiumID * 3], stadiumFootprintColors[g_d_GameSettings.StadiumID * 3 + 1], stadiumFootprintColors[g_d_GameSettings.StadiumID * 3 + 2]);
    hud = ((u8**)g_SceneEffects.hudModel)[6];
    g_SceneEffects._3B1 = 1;
    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        actor = ANIM_OBJ(i);
        if (actor != NULL) {
            setShadowBlobTexture(i, (TextureBody*)(hud + 4), footprintSizes[actor->charId][0], footprintSizes[actor->charId][1]);
        } else {
            setShadowBlobTexture(i, (TextureBody*)(hud + 4), footprintSizes[0][0], footprintSizes[0][1]);
        }
    }
}

// .text:0x000BEFF8 size:0x78 mapped:0x806FE08C
void contactWord_init(void) {
    DrawingSceneStruct* item = currentDrawingItem;

    g_SceneEffects.sceneItem = item;
    addGraphicsElementToScene(item, contactWordRecords);
    ((SceneNode*)item)->frame = 0;
    currentDrawingItem->func = contactWord_update;
    g_SceneEffects.flags = 0;
}

static inline BOOL uiRecordDone(SceneUiRecord* rec) {
    return rec->playMode == 2 ? TRUE : FALSE;
}

// .text:0x000BE1D4 size:0xE24 mapped:0x806FD268
void contactWord_update(void) {
    SceneNode* node = (SceneNode*)currentDrawingItem;
    Vec pos;
    SceneAnimModel* pitcherModel;
    AnimObject* actor;
#if VERSION >= VERSION_JP // the demos change the overlay's alpha at once
    u8 alpha;
#endif
    int i;

    if (g_SceneEffects.sceneItem == NULL) {
        removeCurrentDrawingItem();
        return;
    }
    if (g_SceneEffects.flags & SCENE_FX_CONTACT_WORD) {
        if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
            UI_REC(g_SceneEffects.contactHandle)->flags &= ~2;
            UI_REC(g_SceneEffects.contactHandle)->frame = 0;
            g_SceneEffects.flags &= ~SCENE_FX_CONTACT_WORD;
        } else {
            UI_REC(g_SceneEffects.contactKind)->x = g_SceneEffects.contactPos.x;
            UI_REC(g_SceneEffects.contactKind)->y = g_SceneEffects.contactPos.y;
            UI_REC(g_SceneEffects.contactKind)->z = g_SceneEffects.contactPos.z;
            if (g_SceneEffects.flags & SCENE_FX_CONTACT_WORD_START) {
                if (g_SceneEffects.contactKind == CONTACT_WORD_STAR) {
                    g_SceneEffects.contactHandle = 3;
                } else {
                    g_SceneEffects.contactHandle = g_SceneEffects.contactKind;
                }
                UI_REC(g_SceneEffects.contactHandle)->flags |= 2;
                g_SceneEffects.flags &= ~SCENE_FX_CONTACT_WORD;
                g_SceneEffects.flags |= SCENE_FX_CONTACT_WORD_RUNNING;
                if (g_SceneEffects.contactKind == CONTACT_WORD_STAR) {
                    g_SceneEffects.flags |= SCENE_FX_CAPTAIN_SWING_START;
                }
            } else if (uiRecordDone(UI_REC(g_SceneEffects.contactHandle))) {
                if (g_Ball.framesSinceHit > 0) {
                    UI_REC(g_SceneEffects.contactHandle)->flags &= ~2;
                    UI_REC(g_SceneEffects.contactHandle)->frame = 0;
                    g_SceneEffects.flags &= ~SCENE_FX_CONTACT_WORD;
                }
            }
        }
    }
    if (g_SceneEffects.flags & SCENE_FX_STAR_PITCH) {
        if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
            UI_REC(7)->flags &= ~2;
            UI_REC(7)->frame = 0;
            UI_REC(8)->flags &= ~2;
            UI_REC(9)->flags &= ~2;
            UI_REC(8)->frame = 0;
            UI_REC(9)->frame = 0;
            g_SceneEffects.flags &= ~SCENE_FX_STAR_PITCH;
        } else {
            // Only the first actor with the pitcher character ID controls the overlay.
            pitcherModel = NULL;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                actor = ANIM_OBJ(i);
                if (actor != NULL && actor->charId == g_Pitcher.charID) {
                    pitcherModel = (struct _SceneAnimModel*)getAnimObjectActor((CharacterModel*)actor);
                    break;
                }
            }
            if (pitcherModel != NULL && (pitcherModel->list->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_ON_SCREEN)) == 0) {
#if VERSION >= VERSION_JP
                alpha = 0;
#else // the demos change the overlay's alpha on every frame, not only when a part starts
                UI_REC(7)->rgba &= 0xFFFFFF00;
                UI_REC(8)->rgba &= 0xFFFFFF00;
                UI_REC(9)->rgba &= 0xFFFFFF00;
#endif
            } else {
#if VERSION >= VERSION_JP // the demos change the overlay's alpha at once
                alpha = 0xFF;
#else
                UI_REC(7)->rgba = (UI_REC(7)->rgba & 0xFFFFFF00) | 0xFF;
                UI_REC(8)->rgba = (UI_REC(8)->rgba & 0xFFFFFF00) | 0xFF;
                UI_REC(9)->rgba = (UI_REC(9)->rgba & 0xFFFFFF00) | 0xFF;
#endif
            }
            PSMTXMultVec(getDrawCamera(0)->view, (Vec*)&g_SceneEffects.starPitchEffectPos, &pos);
            PSMTX44MultVec(getDrawCamera(0)->proj, &pos, &pos);
            if (g_Stats.replayInd != 0) {
                pos.y = 0.0f;
            }
            pos.x *= 320.0f;
            pos.y *= (f32)(GAME_SCREEN_HEIGHT / 2);
            for (i = 4; i < 10; i++) {
                overrideUIPartTexture(node, 8, i, 0xD, g_SceneEffects.starEffectCaptain - 1);
            }
            for (i = 1; i < 5; i++) {
                setUIPartColorFromElement((DrawingSceneStruct*)node, 6, i, 0x11, g_SceneEffects.starEffectCaptain - 1);
            }
            if (g_SceneEffects.flags & SCENE_FX_STAR_PITCH_START) {
                g_SceneEffects.flags &= ~SCENE_FX_STAR_PITCH;
                g_SceneEffects.flags |= SCENE_FX_STAR_PITCH_RUNNING;
                UI_REC(7)->x = 320.0f + pos.x;
                UI_REC(7)->y = (f32)(GAME_SCREEN_HEIGHT / 2) - pos.y;
                UI_REC(7)->z = 0.0f;
                UI_REC(7)->flags |= 2;
#if VERSION >= VERSION_JP // the demos have already set the alpha above
                UI_REC(7)->rgba = (UI_REC(7)->rgba & 0xFFFFFF00) | alpha;
#endif
                playSoundEffect(SFX_STAR_EFFECT_START);
            } else if (UI_FRAME_NUMBER(UI_REC(7)->frame) == 0x23) {
                UI_REC(7)->flags &= ~2;
                UI_REC(7)->frame = 0;
                if (g_SceneEffects.starEffectCaptain != CAPTAIN_STAR_TYPE_NONE) {
                    UI_REC(8)->x = 320.0f;
                    UI_REC(8)->y = (f32)(GAME_SCREEN_HEIGHT / 2) - pos.y;
                    UI_REC(8)->z = 0.0f;
                    UI_REC(9)->x = 320.0f;
                    UI_REC(9)->y = (f32)(GAME_SCREEN_HEIGHT / 2);
                    UI_REC(9)->z = 0.0f;
                    UI_REC(8)->flags |= 2;
                    UI_REC(9)->flags |= 2;
#if VERSION >= VERSION_JP // the demos have already set the alpha above
                    UI_REC(8)->rgba = (UI_REC(8)->rgba & 0xFFFFFF00) | alpha;
                    UI_REC(9)->rgba = (UI_REC(9)->rgba & 0xFFFFFF00) | alpha;
#endif
                    contactBurst_startAtBatter();
                    playSoundEffect(SFX_CAPTAIN_STAR_BURST);
                } else {
                    g_SceneEffects.flags &= ~SCENE_FX_STAR_PITCH;
                }
            } else if (UI_FRAME_NUMBER(UI_REC(8)->frame) == 0x3C) {
                UI_REC(8)->flags &= ~2;
                UI_REC(9)->flags &= ~2;
                UI_REC(8)->frame = 0;
                UI_REC(9)->frame = 0;
                g_SceneEffects.flags &= ~SCENE_FX_STAR_PITCH;
            }
        }
    }
    if (g_SceneEffects.flags & SCENE_FX_CAPTAIN_SWING) {
        if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
            UI_REC(5)->flags &= ~2;
            UI_REC(6)->flags &= ~2;
            UI_REC(5)->frame = 0;
            UI_REC(6)->frame = 0;
            g_SceneEffects.flags &= ~SCENE_FX_CAPTAIN_SWING;
        } else if (g_SceneEffects.starEffectCaptain != CAPTAIN_STAR_TYPE_NONE) {
            PSMTXMultVec(getDrawCamera(0)->view, (Vec*)&g_SceneEffects.starSwingEffectPos, &pos);
            PSMTX44MultVec(getDrawCamera(0)->proj, &pos, &pos);
            pos.x *= 320.0f;
            pos.y *= (f32)(GAME_SCREEN_HEIGHT / 2);
            for (i = 4; i < 10; i++) {
                overrideUIPartTexture(node, 5, i, 0xD, g_SceneEffects.starEffectCaptain - 1);
            }
            for (i = 1; i < 5; i++) {
                setUIPartColorFromElement((DrawingSceneStruct*)node, 6, i, 0x11, g_SceneEffects.starEffectCaptain - 1);
            }
            UI_REC(5)->x = 320.0f;
            UI_REC(5)->y = (f32)(GAME_SCREEN_HEIGHT / 2) - pos.y;
            UI_REC(5)->z = 0.0f;
            UI_REC(6)->x = 320.0f;
            UI_REC(6)->y = (f32)(GAME_SCREEN_HEIGHT / 2);
            UI_REC(6)->z = 0.0f;
            if (g_SceneEffects.flags & SCENE_FX_CAPTAIN_SWING_START) {
                UI_REC(5)->flags |= 2;
                UI_REC(6)->flags |= 2;
                g_SceneEffects.flags &= ~SCENE_FX_CAPTAIN_SWING;
                g_SceneEffects.flags |= SCENE_FX_CAPTAIN_SWING_RUNNING;
            } else if (UI_FRAME_NUMBER(UI_REC(5)->frame) == 0x34) {
                UI_REC(5)->flags &= ~2;
                UI_REC(6)->flags &= ~2;
                UI_REC(5)->frame = 0;
                UI_REC(6)->frame = 0;
                g_SceneEffects.flags &= ~SCENE_FX_CAPTAIN_SWING;
            }
        } else {
            g_SceneEffects.flags &= ~SCENE_FX_CAPTAIN_SWING;
        }
    }
    if (g_SceneEffects.flags & SCENE_FX_STAR_SWING) {
        if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
            UI_REC(4)->flags &= ~2;
            UI_REC(4)->frame = 0;
            g_SceneEffects.flags &= ~SCENE_FX_STAR_SWING;
        } else {
            PSMTXMultVec(getDrawCamera(0)->view, (Vec*)&g_SceneEffects.starSwingEffectPos, &pos);
            PSMTX44MultVec(getDrawCamera(0)->proj, &pos, &pos);
            pos.x *= 320.0f;
            pos.y *= (f32)(GAME_SCREEN_HEIGHT / 2);
            UI_REC(4)->x = 320.0f + pos.x;
            UI_REC(4)->y = (f32)(GAME_SCREEN_HEIGHT / 2) - pos.y;
            UI_REC(4)->z = 0.0f;
            if (g_SceneEffects.flags & SCENE_FX_STAR_SWING_START) {
                UI_REC(4)->flags |= 2;
                g_SceneEffects.flags &= ~SCENE_FX_STAR_SWING;
                g_SceneEffects.flags |= SCENE_FX_STAR_SWING_RUNNING;
                playSoundEffect(SFX_STAR_EFFECT_START);
            } else if (UI_FRAME_NUMBER(UI_REC(4)->frame) == 0x23) {
                UI_REC(4)->flags &= ~2;
                UI_REC(4)->frame = 0;
                g_SceneEffects.flags &= ~SCENE_FX_STAR_SWING;
                playSoundEffect(SFX_CAPTAIN_STAR_BURST);
            }
        }
    }
    if (g_SceneEffects.flags & SCENE_FX_STAR_MARKER) {
        if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
            UI_REC(10)->flags &= ~2;
            UI_REC(10)->frame = 0;
            g_SceneEffects.flags &= ~SCENE_FX_STAR_MARKER;
        } else {
            UI_REC(10)->x = g_SceneEffects.starMarker.pos.x;
            UI_REC(10)->y = g_SceneEffects.starMarker.pos.y;
            UI_REC(10)->z = g_SceneEffects.starMarker.pos.z;
            if (g_SceneEffects.flags & SCENE_FX_STAR_MARKER_START) {
                UI_REC(10)->flags |= 2;
                g_SceneEffects.flags &= ~SCENE_FX_STAR_MARKER;
                g_SceneEffects.flags |= SCENE_FX_STAR_MARKER_RUNNING;
            } else if (g_SceneEffects.starMarker.active == 0) {
                UI_REC(10)->flags &= ~2;
                UI_REC(10)->frame = 0;
                g_SceneEffects.flags &= ~SCENE_FX_STAR_MARKER;
            } else if (uiRecordDone(UI_REC(10))) {
                UI_REC(10)->frame = 0;
            }
        }
    }
}

// .text:0x000BE174 size:0x60 mapped:0x806FD208
void setContactWordSprite(int kind, f32 x, f32 y, f32 z) {
    DrawingSceneStruct* item;

    g_SceneEffects.flags |= SCENE_FX_CONTACT_WORD_START;
    g_SceneEffects.contactPos.x = x;
    g_SceneEffects.contactPos.y = y;
    g_SceneEffects.contactPos.z = z;
    g_SceneEffects.contactKind = kind;
    if (kind == CONTACT_WORD_STAR) {
        item = insertSceneTask(contactBurst_startAtBall, 3);
        item->state = 2;
    }
}

// .text:0x000BE140 size:0x34 mapped:0x806FD1D4
void contactBurst_queueAtBall(void) {
    DrawingSceneStruct* item = insertSceneTask(contactBurst_startAtBall, 3);

    item->state = 2;
}

// .text:0x000BDF74 size:0x1CC mapped:0x806FD008
void contactBurst_startAtBall(void) {
    ContactWordNode* node = (ContactWordNode*)currentDrawingItem;
    VecXYZ* ball;
    int i;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (node->state != 0) {
        node->state--;
    } else {
        ball = &g_Ball.physicsSubstruct.futureCoordsAndDist[0].pos;
        node->pos.x = ball->x;
        node->pos.y = -ball->y;
        node->pos.z = ball->z;
        node->count = framesToSwitchCam[1] - 2;
        node->buf = &contactBurstBuffers[2];
        for (i = 0; i < CONTACT_BURST_RING_COUNT; i++) {
            f32 angle = 6.2831855f * (f32)rand() / 32767.0f;

            contactBurstBuffers[2].ring[i][0] = 400.0 * cos(angle);
            contactBurstBuffers[2].ring[i][1] = 400.0 * sin(angle);
        }
        memcpy(contactBurstBuffers[3].ring, contactBurstBuffers[2].ring, sizeof(contactBurstBuffers[2].ring));
        currentDrawingItem->func = contactBurst_update;
    }
}

// .text:0x000BDE14 size:0x160 mapped:0x806FCEA8
void contactBurst_startAtBatter(void) {
    ContactWordNode* node = (ContactWordNode*)insertSceneTask(contactBurst_update, 3);
    int i;

    getCharacterPartPosition(0, 7, &node->pos);
    node->count = framesToSwitchCam[1] - 2;
    node->buf = &contactBurstBuffers[0];
    for (i = 0; i < CONTACT_BURST_RING_COUNT; i++) {
        f32 angle = 6.2831855f * (f32)rand() / 32767.0f;

        contactBurstBuffers[0].ring[i][0] = 400.0 * cos(angle);
        contactBurstBuffers[0].ring[i][1] = 400.0 * sin(angle);
    }
    memcpy(contactBurstBuffers[1].ring, contactBurstBuffers[0].ring, sizeof(contactBurstBuffers[0].ring));
}

// .text:0x000BDCA4 size:0x170 mapped:0x806FCD38
void contactBurst_update(void) {
    ContactWordNode* node = (ContactWordNode*)currentDrawingItem;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else {
        node->count -= (g_System.animationsFrozen != 2);
        node->buf[drawBufferIndex].invZoom = 1.0f / getCameraByMode(0)->zoom;
        node->buf[drawBufferIndex].pos.x = node->pos.x;
        node->buf[drawBufferIndex].pos.y = node->pos.y;
        node->buf[drawBufferIndex].pos.z = node->pos.z;
        node->buf[drawBufferIndex].count = node->count;
        PSMTXCopy(getCameraByMode(0)->view, node->buf[drawBufferIndex].view);
        addDrawCallback(0, (void*)&node->buf[drawBufferIndex]);
        if (node->count == 0) {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x000BD8FC size:0x3A8 mapped:0x806FC990
void contactBurst_draw(ContactWordBuf* buf) {
    Mtx ident;
    VecXYZ v;
    VecXYZ n;
    f32 pos[2];
    struct {
        u32 outer;
        u32 inner;
    } colors;
    f32 cx;
    f32 cy;
    f32 x;
    f32 y;
    f32 scale;
    int i;
    int t;
    int count;

    if (contactBurstSolidWhite != 0) {
        colors.outer = 0xFFFFFFFF;
        colors.inner = colors.outer;
    } else {
        count = buf->count;
        t = framesToSwitchCam[1] - 0x12;
        if (count < t) {
            colors.outer = colors.inner = (count * 0xFF / t) | 0xFFFFFF00;
        } else if (count < framesToSwitchCam[1] - 10) {
            colors.inner = ((count - t) * 0x7F8 / 8) | 0xFFFFFF00;
            colors.outer = 0xFFFFFFFF;
        } else {
            colors.inner = 0xFFFFFF00;
            colors.outer = ((framesToSwitchCam[1] - 2 - count) * 0xFF / 8) | colors.inner;
        }
    }
    scale = 0.00078125f * buf->invZoom;
    projectPointsToScreen(getCameraByMode(0), buf->view, (Vec*)&buf->pos, pos, 1, contactBurstFlipY);
    cx = (-(640.0f * pos[0] + -320.0f)) * scale;
    cy = (-((f32)GAME_SCREEN_HEIGHT * pos[1] + -(f32)(GAME_SCREEN_HEIGHT / 2))) * scale;
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    PSMTXIdentity(ident);
    GXLoadPosMtxImm(ident, 0);
    GXSetCurrentMtx(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetProjection(getCameraByMode(0)->proj, GX_PERSPECTIVE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetCullMode(GX_CULL_NONE);
    GXBegin(GX_TRIANGLES, GX_VTXFMT0, CONTACT_BURST_RING_COUNT * 3);
    for (i = 0; i < CONTACT_BURST_RING_COUNT; i++) {
        x = buf->ring[i][0] * scale;
        y = buf->ring[i][1] * scale;
        v.x = cx - x;
        v.y = cy - y;
        v.z = 0.0f;
        PSVECScale((Vec*)&v, 0.75f, (Vec*)&v);
        n.x = v.y;
        n.y = -v.x;
        n.z = 0.0f;
        PSVECNormalize((Vec*)&n, (Vec*)&n);
        PSVECScale((Vec*)&n, 0.003125f, (Vec*)&n);
        GXPosition3f32(x - n.x, y - n.y, -1.0f);
        GXColor1u32(colors.outer);
        GXPosition3f32(x + n.x, y + n.y, -1.0f);
        GXColor1u32(colors.outer);
        GXPosition3f32(x + v.x, y + v.y, -1.0f);
        GXColor1u32(colors.inner);
    }
}

// .text:0x000BD8D8 size:0x24 mapped:0x806FC96C
void stadiumStar_installDrawHooks(void) {
    hugeAnimStruct.hookA = stadiumStar_setTransforms;
    hugeAnimStruct.hookB = stadiumStar_draw;
}

// .text:0x000BD80C size:0xCC mapped:0x806FC8A0
void stadiumStar_setTransforms(MtxPtr view) {
    SceneStarMarker* star;
    int i;

    for (i = 0; i < 1; i++) {
        star = &g_SceneEffects.starMarker + i;
        if (star->active != 0) {
            CTRLSetTranslation(&hugeAnimStruct.actorTables[4]->entries[i].control, star->pos.x, star->pos.y,
                               star->pos.z);
            CTRLSetRotation(&hugeAnimStruct.actorTables[4]->entries[i].control, RAD2DEG * star->rot.x,
                            RAD2DEG * star->rot.y, RAD2DEG * star->rot.z);
            storeActorDrawArgs(&hugeAnimStruct.actorTables[4]->entries[i], 4, hugeAnimStruct.lights[0],
                               hugeAnimStruct.lights[1], hugeAnimStruct.lights[2], hugeAnimStruct.lights[3]);
        }
    }
    updateActorObjectTable(hugeAnimStruct.actorTables[4], view);
}

// .text:0x000BD7DC size:0x30 mapped:0x806FC870
void stadiumStar_draw(MtxPtr view) {
    drawActorObjectTable(hugeAnimStruct.actorTables[4], view);
}

// .text:0x000BD7D8 size:0x4 mapped:0x806FC86C
void fn_3_BD7D8(void) {
}

// .text:0x000BD7D0 size:0x8 mapped:0x806FC864
BOOL fn_3_BD7D0(void) {
    return TRUE;
}

// .text:0x000BD758 size:0x78 mapped:0x806FC7EC
void sceneFx_runFileReadyCallback(void) {
    SceneNode* node = (SceneNode*)currentDrawingItem;

    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        g_SceneEffects._418 = 0;
        effectFileReadyCallbacks[node->idxA](g_SceneEffects.effectFiles[node->idxB]);
        removeCurrentDrawingItem();
    }
}

// .text:0x000BD6AC size:0xAC mapped:0x806FC740
void captainStarEffect_start(BOOL isBatter, f32 x, f32 y, f32 z) {
    SceneFx* fx = &g_SceneEffects;
    u8 type;

    fx->starEffectActive = TRUE;
    fx->starEffectPos.x = x;
    fx->starEffectPos.y = y;
    fx->starEffectPos.z = z;
    fx->starEffectFrames = 0;
    if (isBatter) {
        type = g_Ball.currentStarSwing;
        switch (type) {
        case CAPTAIN_STAR_TYPE_PEACH:
        case CAPTAIN_STAR_TYPE_DAISY:
            peachDaisyStarEffect_setup(type == CAPTAIN_STAR_TYPE_DAISY);
            break;
        }
    } else {
        type = g_Pitcher.starPitchType;
        switch (type) {
        case CAPTAIN_STAR_TYPE_PEACH:
        case CAPTAIN_STAR_TYPE_DAISY:
            peachDaisyStarEffect_setup(type == CAPTAIN_STAR_TYPE_DAISY);
            break;
        }
    }
}

// .text:0x000BD504 size:0x1A8 mapped:0x806FC598
void captainStarEffect_update(f32 x, f32 y, f32 z, BOOL isBatter) {
    u8 type;

    if (g_System.animationsFrozen == 0) {
        memcpy(&g_SceneEffects.starEffectPrevPos, &g_SceneEffects.starEffectPos, sizeof(VecXYZ));
        g_SceneEffects.starEffectPos.x = x;
        g_SceneEffects.starEffectPos.y = y;
        g_SceneEffects.starEffectPos.z = z;
    }
    if (g_SceneEffects.starEffectActive != 0) {
        if (isBatter) {
            type = g_Ball.currentStarSwing;
            switch (type) {
            case CAPTAIN_STAR_TYPE_MARIO:
            case CAPTAIN_STAR_TYPE_LUIGI:
                fireStarSwing_spawnTrail(type);
                break;
            case CAPTAIN_STAR_TYPE_BOWSER:
            case CAPTAIN_STAR_TYPE_BOWSERJR:
                bowserStarSwing_spawnTrail();
                break;
            case CAPTAIN_STAR_TYPE_WARIO:
            case CAPTAIN_STAR_TYPE_WALUIGI:
                garlicStarSwing_start(type);
                break;
            case CAPTAIN_STAR_TYPE_PEACH:
            case CAPTAIN_STAR_TYPE_DAISY:
                break;
            }
        } else {
            type = g_Pitcher.starPitchType;
            switch (type) {
            case CAPTAIN_STAR_TYPE_MARIO:
            case CAPTAIN_STAR_TYPE_LUIGI:
                fireStarSwing_spawnTrail(type);
                break;
            case CAPTAIN_STAR_TYPE_BOWSER:
            case CAPTAIN_STAR_TYPE_BOWSERJR:
                bowserStarSwing_spawnTrail();
                break;
            case CAPTAIN_STAR_TYPE_PEACH:
            case CAPTAIN_STAR_TYPE_DAISY:
                peachDaisyStarPitch_updateEffectTarget(type == CAPTAIN_STAR_TYPE_DAISY);
                break;
            }
        }
        if (g_System.animationsFrozen == 0) {
            g_SceneEffects.starEffectFrames++;
        }
    }
}

// .text:0x000BD4F0 size:0x14 mapped:0x806FC584
void captainStarEffect_stop(void) {
    g_SceneEffects.starEffectActive = FALSE;
}

// .text:0x000BD434 size:0xBC mapped:0x806FC4C8
void setSunLocation(int stadiumID, int timeOfDay) {
    SunLayer* layer;
    int i;

    g_SceneEffects.sunLayers = sunLayers[stadiumID + timeOfDay * 7].layers;
    g_SceneEffects.sunPeriod = 1.5 * FRAMES_PER_SECOND * FRAMES_PER_SECOND;
    g_SceneEffects.sunTick = 0;
    g_SceneEffects.sunFlareTilt = 0.3125f;
    g_SceneEffects.sunFlareSpin = 0.0002f;
    g_SceneEffects.sunFlareStretch = 0.5f;
    for (i = 0, layer = g_SceneEffects.sunLayers; layer->kind < SUN_LAYER_KIND_SUN_POS; layer++, i++) {
    }
    g_SceneEffects.sunActive = TRUE;
    g_SceneEffects.sunPos.x = g_SceneEffects.sunLayers[i].pos.x;
    g_SceneEffects.sunPos.y = g_SceneEffects.sunLayers[i].pos.y;
    g_SceneEffects.sunPos.z = g_SceneEffects.sunLayers[i].pos.z;
    g_SceneEffects.sunFlareSize = 128.0f;
}

// .text:0x000BD1D8 size:0x25C mapped:0x806FC26C
void updateSunScreenPos(Mtx view) {
    camera_803c639c_s* cam = getCameraByMode(0);
    f32 invZoom = 1.0f / cam->zoom;
    VecSrcDst seg;
    CollisionStruct hit;
    Vec tmp;
    f32 halfH;
    f32 negH;
    f32 halfW;
    f32 negW;
    u8 inside;
    f32 top;
    f32 bottom;
    f32 left;
    f32 right;

    g_SceneEffects.sunTick = (u32)(g_SceneEffects.sunTick + 1) % (u32)g_SceneEffects.sunPeriod;
    PSVECScale((Vec*)&g_SceneEffects.sunPos, 1.0f, &tmp);
    PSMTXMultVec(view, &tmp, (Vec*)&sunViewPos[0]);
    if (sunViewPos[0].z <= -1.0f) {
        halfH = -(f32)GAME_SCREEN_HEIGHT * sunViewPos[0].z / 2 / -1280.0f * invZoom;
        halfW = 640.0f * sunViewPos[0].z / 2 / -1280.0f * invZoom;
        top = 384.0f + sunViewPos[0].y;
        negW = -halfW;
        negH = -halfH;
        bottom = sunViewPos[0].y - 384.0f;
        right = 384.0f + sunViewPos[0].x;
        left = sunViewPos[0].x - 384.0f;
        inside = FALSE;
        if (halfH < top && bottom < negH && halfW > left && right > negW) {
            inside = TRUE;
        }
        g_SceneEffects.sunOnScreen = inside;
        if (inside) {
            sunFlareAxis.x = 2.0f * -sunViewPos[0].x;
            sunFlareAxis.y = 2.0f * -sunViewPos[0].y;
            sunFlareAxis.z = 0.0f;
            if (g_StadiumDetails.numCollisionBoxes_77C != 0) {
                memcpy(&seg.src, &getCameraByMode(0)->eye, sizeof(Vec));
                memcpy(&seg.dst, &g_SceneEffects.sunPos, sizeof(Vec));
                g_SceneEffects.sunVisible = checkStadiumBoundingBoxCollision(&seg, &hit);
                if (g_SceneEffects.sunVisible == 0) {
                    memcpy(&seg.dst, &getCameraByMode(0)->eye, sizeof(Vec));
                    memcpy(&seg.src, &g_SceneEffects.sunPos, sizeof(Vec));
                    g_SceneEffects.sunVisible = checkStadiumBoundingBoxCollision(&seg, &hit);
                }
            }
        }
    } else {
        g_SceneEffects.sunOnScreen = FALSE;
    }
}

// .text:0x000BD1D4 size:0x4 mapped:0x806FC268
void fn_3_BD1D4(void) {
}

// View-space depth of the sun relative to the 1280-unit projection distance.
#define SUN_DEPTH_SCALE (-sunViewPos[0].z / 1280.0f)

// .text:0x000BCA20 size:0x7B4 mapped:0x806FBAB4
void drawSun(void) {
    f32 invZoom = 1.0f / getCameraByMode(0)->zoom;
    SunLayer* layer;
    SunLayer* layers;
    SunSpriteVtx sprite[4];
    Mtx rot;
    VecXYZ quad[4];
    Vec toSun;
    Vec axis;
    Quaternion qTilt;
    Quaternion qSpin;
    f32 dist;
    f32 halfDiag;
    f32 size;
    f32 fade;
    f32 angle;
    f32 depthScale;
    f32 c;
    f32 s;
    f32 spin;
    f32 tilt;
    f32 k;
    f32 spinSin;
    f32 spinCos;
    f32 tiltSin;
    f32 tiltCos;
    int alpha;
    int n;
    int i;

    depthScale = SUN_DEPTH_SCALE;
    if (g_SceneEffects.sunOnScreen != 0) {
        layers = g_SceneEffects.sunLayers;
        selectSpriteRenderState(10);
        setCurrentSpriteProjection((MtxPtr)getCameraByMode(0), 0);
        setTextRenderingMode(2);
        toSun.x = sunViewPos[0].x;
        toSun.y = sunViewPos[0].y;
        toSun.z = 0.0f;
        dist = PSVECMag(&toSun);
        toSun.x = 640.0f * sunViewPos[0].z * invZoom / 2 / -1280.0f;
        toSun.y = (f32)GAME_SCREEN_HEIGHT * sunViewPos[0].z * invZoom / 2 / -1280.0f;
        toSun.z = 0.0f;
        halfDiag = PSVECMag(&toSun);
        fade = -255.0f * dist / halfDiag;
        angle = 3.1415925f * (f32)(u32)(g_SceneEffects.sunTick * 2) / (f32)(u32)g_SceneEffects.sunPeriod;
        axis.x = sunFlareAxis.y;
        axis.y = -sunFlareAxis.x;
        axis.z = 0.0f;
        PSVECNormalize(&axis, &axis);
        n = 0;
        while ((layer = &layers[n])->pos.z) {
            if (layer->zMode == 0 && g_SceneEffects.sunVisible != 0) {
                n++;
                continue;
            }
            setSpriteZPreset(layer->zMode);
            PSVECScale((Vec*)&sunFlareAxis, layer->pos.x, &toSun);
            PSVECAdd((Vec*)&sunViewPos[0], &toSun, &toSun);
            size = g_SceneEffects.sunFlareSize * layer->pos.z / 100.0f;
            switch (layer->kind) {
            case SUN_LAYER_KIND_SPIN:
            case SUN_LAYER_KIND_SPIN_MIRRORED:
                alpha = 255;
                break;
            case SUN_LAYER_KIND_SQUARE:
            case SUN_LAYER_KIND_TILTED:
                alpha = (int)(fade * layer->pos.y + 255.0f);
                break;
            }
            if (alpha > 0) {
                alpha |= 0xFFFFFF00;
                switch (layer->kind) {
                case SUN_LAYER_KIND_SPIN:
                    c = size * cos(angle);
                    s = size * sin(angle);
                    quad[0].x = depthScale * (toSun.x - c);
                    quad[0].y = depthScale * (toSun.y - s);
                    quad[0].z = toSun.z * depthScale;
                    quad[1].x = depthScale * (toSun.x - s);
                    quad[1].y = depthScale * (toSun.y + c);
                    quad[1].z = toSun.z * depthScale;
                    quad[2].x = depthScale * (toSun.x + c);
                    quad[2].y = depthScale * (toSun.y + s);
                    quad[2].z = toSun.z * depthScale;
                    quad[3].x = depthScale * (toSun.x + s);
                    quad[3].y = depthScale * (toSun.y - c);
                    quad[3].z = toSun.z * depthScale;
                    break;
                case SUN_LAYER_KIND_SPIN_MIRRORED:
                    c = -size * cos(angle);
                    s = size * sin(angle);
                    quad[0].x = depthScale * (toSun.x - c);
                    quad[0].y = depthScale * (toSun.y - s);
                    quad[0].z = toSun.z * depthScale;
                    quad[1].x = depthScale * (toSun.x - s);
                    quad[1].y = depthScale * (toSun.y + c);
                    quad[1].z = toSun.z * depthScale;
                    quad[2].x = depthScale * (toSun.x + c);
                    quad[2].y = depthScale * (toSun.y + s);
                    quad[2].z = toSun.z * depthScale;
                    quad[3].x = depthScale * (toSun.x + s);
                    quad[3].y = depthScale * (toSun.y - c);
                    quad[3].z = toSun.z * depthScale;
                    break;
                case SUN_LAYER_KIND_SQUARE:
                    quad[0].x = depthScale * (toSun.x - size);
                    quad[0].y = depthScale * (toSun.y - size);
                    quad[0].z = toSun.z * depthScale;
                    quad[1].x = depthScale * (toSun.x - size);
                    quad[1].y = depthScale * (toSun.y + size);
                    quad[1].z = toSun.z * depthScale;
                    quad[2].x = depthScale * (toSun.x + size);
                    quad[2].y = depthScale * (toSun.y + size);
                    quad[2].z = toSun.z * depthScale;
                    quad[3].x = depthScale * (toSun.x + size);
                    quad[3].y = depthScale * (toSun.y - size);
                    quad[3].z = toSun.z * depthScale;
                    break;
                case SUN_LAYER_KIND_TILTED:
                    spin = 3.1415925f * (2.0f * (sunViewPos[0].x + sunViewPos[0].y));
                    spin *= g_SceneEffects.sunFlareSpin;
                    spinSin = SINF(spin);
                    spinCos = COSF(spin);
                    qSpin.z = spinSin;
                    qSpin.w = spinCos;
                    qSpin.x = 0.0f;
                    qSpin.y = 0.0f;
                    tilt = 3.141592502593994 * (0.5 * (g_SceneEffects.sunFlareTilt * dist)) / halfDiag / 2;
                    tiltSin = SINF(tilt);
                    tiltCos = COSF(tilt);
                    qTilt.w = tiltCos;
                    qTilt.x = axis.x * tiltSin;
                    qTilt.y = axis.y * tiltSin;
                    qTilt.z = axis.z * tiltSin;
                    PSQUATMultiply(&qTilt, &qSpin, &qTilt);
                    PSMTXQuat(rot, &qTilt);
                    k = 1.0f + g_SceneEffects.sunFlareStretch * dist / halfDiag;
                    size = size * (invZoom * (k * k));
                    quad[0].x = -size * SUN_DEPTH_SCALE;
                    quad[0].y = -size * SUN_DEPTH_SCALE;
                    quad[0].z = 0.0f;
                    quad[1].x = -size * SUN_DEPTH_SCALE;
                    quad[1].y = size * SUN_DEPTH_SCALE;
                    quad[1].z = 0.0f;
                    quad[2].x = size * SUN_DEPTH_SCALE;
                    quad[2].y = size * SUN_DEPTH_SCALE;
                    quad[2].z = 0.0f;
                    quad[3].x = size * SUN_DEPTH_SCALE;
                    quad[3].y = -size * SUN_DEPTH_SCALE;
                    quad[3].z = 0.0f;
                    for (i = 0; i < 4; i++) {
                        PSMTXMultVec(rot, (Vec*)&quad[i], (Vec*)&quad[i]);
                        quad[i].x += depthScale * (toSun.x + quad[i].x);
                        quad[i].y += depthScale * (toSun.y + quad[i].y);
                        quad[i].z += depthScale * (toSun.z + quad[i].z);
                    }
                    break;
                }
                sprite[0].pos.x = quad[0].x;
                sprite[0].pos.y = quad[0].y;
                sprite[0].pos.z = quad[0].z;
                sprite[1].pos.x = quad[1].x;
                sprite[1].pos.y = quad[1].y;
                sprite[1].pos.z = quad[1].z;
                sprite[2].pos.x = quad[2].x;
                sprite[2].pos.y = quad[2].y;
                sprite[2].pos.z = quad[2].z;
                sprite[3].pos.x = quad[3].x;
                sprite[3].pos.y = quad[3].y;
                sprite[3].pos.z = quad[3].z;
                sprite[0].u = 0;
                sprite[0].v = 0;
                sprite[1].u = 0;
                sprite[1].v = 0x400;
                sprite[2].u = 0x400;
                sprite[2].v = 0x400;
                sprite[3].u = 0x400;
                sprite[3].v = 0;
                sprite[0].color = alpha;
                sprite[1].color = alpha;
                sprite[2].color = alpha;
                sprite[3].color = alpha;
                DrawSprite_TexObj(sprite, g_SceneEffects.textures + (layer->texture << 5));
            }
            n++;
        }
    }
}

// .text:0x000BC888 size:0x198 mapped:0x806FB91C
void footprints_update(void) {
    AnimObject* actor;
    s32 i;
    s32 flags;
    Mtx rot;
    Vec pos;
    Vec vel;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        if (ANIM_OBJ(i) != NULL) {
            actor = ANIM_OBJ(i);
            if (actor->displayState == 0) {
                actor->footLanded = 0;
            } else {
                PSMTXRotRad(rot, 'Y', actor->rotation.y);
                vel.x = footprintDirX;
                vel.y = 0.0f;
                vel.z = footprintDirZ;
                PSMTXMultVec(rot, &vel, &vel);
                flags = actor->footFlags & (FOOT_FLAG_22_ON_GROUND | FOOT_FLAG_22_WAS_ON_GROUND);
                if (flags == FOOT_FLAG_22_WAS_ON_GROUND && (actor->terrain & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_DIRT) {
                    getCharacterPartPosition(i, PART_RIGHT_FOOT, (VecXYZ*)&pos);
                    pos.y = 0.0f;
                    queueShadowBlob(i, &pos, &vel, !actor->fieldingArm);
                }
                actor->footLanded = (flags == FOOT_FLAG_22_ON_GROUND);
                flags = actor->footFlags & (FOOT_FLAG_1E_ON_GROUND | FOOT_FLAG_1E_WAS_ON_GROUND);
                if (flags == FOOT_FLAG_1E_WAS_ON_GROUND && (actor->terrain & BALL_COLLISION_KIND_MASK) == BALL_COLLISION_TYPE_DIRT) {
                    getCharacterPartPosition(i, PART_LEFT_FOOT, (VecXYZ*)&pos);
                    pos.y = 0.0f;
                    queueShadowBlob(i, &pos, &vel, actor->fieldingArm);
                }
                actor->footLanded |= (flags == FOOT_FLAG_1E_ON_GROUND) << 1;
            }
        }
    }
}

// .text:0x000BC850 size:0x38 mapped:0x806FB91C
void footprints_setSizeForCharacter(int blobIndex, int charId) {
    setShadowBlobTexScale(blobIndex, footprintSizes[charId][0], footprintSizes[charId][1]);
}

#if VERSION < VERSION_JP // only in the demos, and nothing calls it: leaves skid marks at both feet of a character
void extendFootSkidMarks(int objIndex) {
    AnimObject* actor = ANIM_OBJ(objIndex);
    Mtx foot;
    Vec pos;

    if (actor == NULL || actor->displayState == 0) {
        return;
    }
    if (actor->charId == CHAR_ID_BOO || actor->charId == CHAR_ID_KINGBOO) {
        return;
    }
    getCharacterPartMtx(objIndex, 0x22, &foot);
    pos.x = foot[0][3];
    pos.y = -0.001f;
    pos.z = foot[2][3];
    if (!extendSkidMark(&pos, objIndex * 2)) {
        spawnSkidMark(&pos, objIndex * 2, &footSkidMarkParams);
    }
    getCharacterPartMtx(objIndex, 0x1E, &foot);
    pos.x = foot[0][3];
    pos.y = -0.001f;
    pos.z = foot[2][3];
    if (!extendSkidMark(&pos, objIndex * 2 + 1)) {
        spawnSkidMark(&pos, objIndex * 2 + 1, &footSkidMarkParams);
    }
}
#endif

// .text:0x000BC6D8 size:0x178 mapped:0x806FB76C
void launchFirework(Vec* from, Vec* to, int pattern, int flash) {
    FireworkParams* slot = &fireworkParams;
    s32 savedRadius = slot->radius;
    u32* colors;

    fireworkSparkParams.texture = (void*)(fireworkParams.texture = ((u32*)&g_StadiumDetails)[1]);
    slot->radius = (s32)((f32)savedRadius * ((f32)fireworkSpeedScales[pattern % 14] / 100000.0f));
    colors = fireworkShapeColors[pattern] != NULL ? fireworkShapeColors[pattern] : &fireworkColors[fireworkColorSeed & 0xF];
    spawnFirework(from, to, &fireworkParams, fireworkShapes[pattern % 14], colors, &fireworkSparkParams, flash);
    fireworkColorSeed += rand();
    slot->radius = savedRadius;
    if (pattern == 13) {
        callSfx(SFX_MINI_FIREWORK_KING_BOMB);
    } else if (pattern >= 4 && pattern <= 7) {
        callSfx(SFX_MINI_FIREWORK_SMALL);
    } else {
        callSfx(SFX_MINI_FIREWORK_BIG);
    }
}

// .text:0x000BC2DC size:0x3FC mapped:0x806FB370
void updateFootFlags(void) {
    AnimObject* actor;
    int i;
    Vec pos;
    FielderDash* dash;

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        actor = ANIM_OBJ(i);
        if (actor != NULL) {
            actor->footFlags >>= 1;
            actor->footFlags = (actor->footFlags & 0x1F) << 3;
            getCharacterPartPosition(i, PART_LEFT_FOOT, (VecXYZ*)&pos);
            actor->footFlags |= ((actor->pos.y - pos.y) < (f32)footGroundedHeights[actor->charId] / 100000.0f) << 1;
            getCharacterPartPosition(i, PART_RIGHT_FOOT, (VecXYZ*)&pos);
            actor->footFlags |= ((actor->pos.y - pos.y) < (f32)footGroundedHeights[actor->charId] / 100000.0f) << 2;
        }
    }
    if (g_d_GameSettings.minigamesEnabled != 0) {
        dash = (FielderDash*)&g_FieldingLogic;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (ANIM_OBJ(i) != NULL && dash[i].sprintingState != DASH_STATE_NONE && i == dash[i].dashingFielderIndex) {
                ANIM_OBJ(i)->footFlags |= FOOT_FLAG_DASHING;
            }
        }
    } else {
        dash = (FielderDash*)&g_FieldingLogic;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (ANIM_OBJ(i) != NULL && dash->sprintingState != DASH_STATE_NONE && i == dash->dashingFielderIndex) {
                ANIM_OBJ(i)->footFlags |= FOOT_FLAG_DASHING;
            }
        }
    }
    for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
        actor = ANIM_OBJ(ACTOR_SLOT_BATTER + i);
        if (actor != NULL && g_Runners[i].mashPercent >= 0.75f) {
            actor->footFlags |= FOOT_FLAG_DASHING;
        }
    }
}

// .text:0x000BC274 size:0x68 mapped:0x806FB308
BOOL isFootOnGround(AnimObject* actor, VecXYZ* actorPos, VecXYZ* footPos) {
    return (actorPos->y - footPos->y) < (f32)footGroundedHeights[actor->charId] / 100000.0f;
}

// .text:0x000BC25C size:0x18 mapped:0x806FB2F0
void contactWord_queueStarSwingOverlay(void) {
    g_SceneEffects.flags |= SCENE_FX_CAPTAIN_SWING_START;
}

// .text:0x000BC224 size:0x38 mapped:0x806FB2B8
void contactWord_removeSceneElement(void) {
    removeGraphicsElementFromScene(g_SceneEffects.sceneItem);
    g_SceneEffects.sceneItem = NULL;
}

// .text:0x000BBF94 size:0x290 mapped:0x806FB028
void updateSceneEffects(void) {
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_DEFAULT:
    case GAME_STATUS_INNING_TRANSITION:
    case GAME_STATUS_LOAD_GAME:
    case GAME_STATUS_TRANSITION_TO_MINIGAME_START:
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
    case GAME_STATUS_TRANSITION:
    case GAME_STATUS_END_OF_GAME:
    case GAME_STATUS_0xA:
    case GAME_STATUS_PAUSED:
    case GAME_STATUS_0xC:
    case GAME_STATUS_HOW_TO_PLAY_SCREEN:
#if VERSION < VERSION_JP // the demos also pause the effects on the MVP screen
    case GAME_STATUS_MVP_END_GAME:
#endif
    case GAME_STATUS_TRANSITION_MINIGAME_POSTGAME:
    case GAME_STATUS_0x10:
    case GAME_STATUS_0x11:
    case GAME_STATUS_0x12:
    case GAME_STATUS_0x18:
    case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
    case GAME_STATUS_0x1B:
    case GAME_STATUS_MINIGAME_SELECT:
    case GAME_STATUS_TOY_STADIUM_LOAD:
    case GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT:
    case GAME_STATUS_0x1F:
    case GAME_STATUS_0x20:
    case GAME_STATUS_MINIGAME_READY:
    case GAME_STATUS_MINIGAME_POST_MENU:
    case GAME_STATUS_0x23:
    case GAME_STATUS_0x24:
    case GAME_STATUS_0x25:
    case GAME_STATUS_0x26:
    case GAME_STATUS_0x27:
    case GAME_STATUS_0x28:
    case GAME_STATUS_0x29:
        g_SceneEffects.paused = 1;
        break;
    }
    if (g_GameLogic.gameStatus < GAME_STATUS_0x1B) {
        updateFootFlags();
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL ||
        g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END ||
        g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP || g_GameLogic.gameStatus == GAME_STATUS_STAR_CHANCE_VS ||
        g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP) {
        footprints_update();
    }
    if (g_SceneEffects.winnerSpotlightActive != 0) {
        minigameWinnerSpotlight_queue(g_SceneEffects.winnerSpotlightSlots[0], g_SceneEffects.winnerSpotlightSlots[1], g_SceneEffects.winnerSpotlightSlots[2], g_SceneEffects.winnerSpotlightSlots[3], g_SceneEffects.winnerSpotlightSlots[4]);
    }
    actorFx_queueFrameReset();
    setAnimEventOneShotHook((EffectHook)actorFx_onAnimEventOneShot);
    setAnimEventLoopHook((EffectHook)actorFx_onAnimEventLoop);
    if (marioHandOnFire_endFireAnimation(TRUE)) {
        animatePitchersHandOnFire();
#if VERSION >= VERSION_JP // the demos have no sound for Mario's hand catching fire
        if (getMarioHandFireStarted()) {
            playSoundEffect(SFX_MARIO_HAND_FIRE);
        }
#endif
    }
}

// .text:0x000BBBC4 size:0x3D0 mapped:0x806FAC58
void screenParticles_startFromScript(void) {
    SceneEffect* effect = allocParticleEffect(screenParticles_draw, PARTICLE_PRIORITY_DEFAULT, 0, screenParticleParams[0], 1, 0x19);

    if (effect != NULL) {
        screenParticles_init(effect);
    }
}

// .text:0x000BB7F4 size:0x3D0 mapped:0x806FA888
void screenParticles_start(void) {
    SceneEffect* effect = allocParticleEffect(screenParticles_draw, PARTICLE_PRIORITY_DEFAULT, 0, screenParticleParams[0], 1, 0x19);

    if (effect != NULL) {
        screenParticles_init(effect);
    }
}

// .text:0x000BB454 size:0x3A0 mapped:0x806FA4E8
void screenParticles_init(SceneEffect* effect) {
    SceneParticle* p = effect->head;
    u32 i = 0;
    int n;

    do {
        p->index = i;
        p->width = (f32)screenParticleParams[3] / 100000.0f;
        p->height = (f32)screenParticleParams[4] / 100000.0f;
        screenParticles_respawn(p);
        n = screenParticleParams[0] / 5;
        p->startDelay = ((i % 5) * n + rand() % n) * 2;
        i++;
        p = p->next;
    } while (p != NULL);
}

// .text:0x000BB15C size:0x2F8 mapped:0x806FA1F0
void screenParticles_respawn(SceneParticle* p) {
    u8 base = screenParticleParams[5];
    u8 range = 0xFF - screenParticleParams[5];
    f32 speed;

    p->x = (f32)(p->index * 2) / (f32)screenParticleParams[0] - 1.0f;
    p->y = -1.0f;
    p->scale = 50.0f * ((f32)rand() / 32767.0f) + 50.0f;
    screenParticles_setVelocity(p, 0.0f);
    p->rotZ = 0.0f;
    p->rotY = 0.0f;
    p->rotX = 0.0f;
    speed = (f32)screenParticleParams[2] / 100000.0f;
    p->rotSpeedX = speed * ((f32)rand() / 32767.0f);
    p->rotSpeedY = speed * ((f32)rand() / 32767.0f);
    p->rotSpeedZ = speed * ((f32)rand() / 32767.0f);
    // BUG: the front colour's red is never set here, unlike the back colour's.
    p->colorBackRGBA[RGBA_CHANNEL(3)] = 0xFF;
    p->colorFrontRGBA[RGBA_CHANNEL(3)] = 0xFF;
    p->colorFrontRGBA[RGBA_CHANNEL(1)] = base + rand() % range;
    p->colorFrontRGBA[RGBA_CHANNEL(2)] = base + rand() % range;
    p->colorBackRGBA[RGBA_CHANNEL(0)] = base + rand() % range;
    p->colorBackRGBA[RGBA_CHANNEL(1)] = base + rand() % range;
    p->colorBackRGBA[RGBA_CHANNEL(2)] = base + rand() % range;
}

// .text:0x000BB07C size:0xE0 mapped:0x806FA110
void screenParticles_setVelocity(SceneParticle* p, f32 angle) {
    struct {
        f32 x;
        f32 y;
    } dir;
    f32 rad = 0.017453292f * angle;

    dir.x = SINF(rad);
    dir.y = COSF(rad);

    p->velX = dir.x * (f32)screenParticleParams[1] / 100000.0f;
    p->velY = dir.y * (f32)screenParticleParams[1] / 100000.0f;
    p->velZ = 0.0f;
}

// .text:0x000BA7F4 size:0x888 mapped:0x806F9888
int screenParticles_draw(SceneEffect* effect) {
    Vec up = { 0.0f, 1.0f, 0.0f };
    Vec dir;
    SceneParticle* p;
    SceneParticle* head;
    f32 angle;
    f32 delta;

    screenParticles_setupColorGX();

    head = sceneParticle_sortByDepth(effect->head, effect->count);
    effect->head = head;

    p = head;
    do {
        if (p->startDelay <= 0) {
            screenParticles_drawQuad(p);
            PSVECAdd((Vec*)&p->velX, (Vec*)&p->x, (Vec*)&p->x);
            PSVECAdd((Vec*)&p->rotSpeedX, (Vec*)&p->rotX, (Vec*)&p->rotX);
            if (fabs(p->x) > 1.0) {
                p->x = fabs(p->x) / p->x;
                p->velX *= -1.0f;
            } else if (rand() % 5 == 0) {
                memcpy(&dir, &p->velX, sizeof(Vec));
                PSVECNormalize(&dir, &dir);
                angle = 57.29578f * (f32)acos(PSVECDotProduct(&up, &dir));
                if (dir.x < 0.0f) {
                    angle *= -1.0f;
                }
                delta = 20.0 * (2.0 * ((f32)rand() / 32767.0f - 0.5));
                if (fabs(angle + delta) > 20.0) {
                    angle = 20.0 * (fabs(angle) / angle);
                } else {
                    angle = angle + delta;
                }
                screenParticles_setVelocity(p, angle);
            }
            if (p->y > 1.0f) {
                screenParticles_respawn(p);
            }
        } else {
            p->startDelay--;
        }
        p = p->next;
    } while (p != NULL);

    screenParticles_setupTexturedGX();
    return 0;
}

// .text:0x000BA538 size:0x2BC mapped:0x806F95CC
void screenParticles_drawQuad(SceneParticle* quad) {
    Control ctrl;
    VecXYZ verts[4];
    Mtx mtx;
    Mtx44 proj;
    f32 halfW;
    f32 halfH;
    int i;

    halfW = quad->width / 2.0f;
    halfH = quad->height / 2.0f;
    ctrl.type = 0;
    verts[0].x = -halfW;
    verts[0].y = -halfH;
    verts[1].x = halfW;
    verts[1].y = -halfH;
    verts[2].x = halfW;
    verts[2].y = halfH;
    verts[3].x = -halfW;
    verts[3].y = halfH;
    verts[0].z = verts[1].z = verts[2].z = verts[3].z = 0.0f;
    CTRLSetRotation(&ctrl, quad->rotX, quad->rotY, quad->rotZ);
    CTRLSetTranslation(&ctrl, 0.5f * quad->x / 2.0f * quad->scale, (2.0f * FRUSTUM_HALF_HEIGHT) * quad->y / 2.0f * quad->scale, -1.5f);
    CTRLBuildMatrix(&ctrl, mtx);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    C_MTXOrtho(proj, quad->scale * -FRUSTUM_HALF_HEIGHT, quad->scale * FRUSTUM_HALF_HEIGHT, quad->scale * 0.25f, quad->scale * -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    GXSetCullMode(GX_CULL_BACK);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(verts[i].x, verts[i].y, verts[i].z);
        GXColor1u32(quad->colorFront);
    }
    GXSetCullMode(GX_CULL_FRONT);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(verts[i].x, verts[i].y, verts[i].z);
        GXColor1u32(quad->colorBack);
    }
}

// .text:0x000BA3EC size:0x14C
void screenParticles_setupColorGX(void) {
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
}

// .text:0x000BA268 size:0x184
void screenParticles_setupTexturedGX(void) {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXLoadPosMtxImm(getCameraByMode(0)->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(getCameraByMode(0)->proj, GX_PERSPECTIVE);
}

// .text:0x000BA1A0 size:0xC8
SceneParticle* sceneParticle_sortByDepth(SceneParticle* head, int count) {
    SceneSortEntry* sorted;
    SceneSortEntry* e;
    SceneParticle* p;

    sorted = _OSAllocFromHeap(0x20, count * sizeof(SceneSortEntry));
    e = sorted;
    for (p = head; p != NULL; p = p->next) {
        e->p = p;
        e->depth = p->scale;
        e++;
    }
    insertionSort(sceneParticle_compareDepth, (void*)sorted, (void*)sorted, sizeof(SceneSortEntry), count);
    head = sorted[0].p;
    e = sorted;
    while (--count != 0) {
        e->p->next = e[1].p;
        e++;
    }
    e->p->next = NULL;
    freeMemoryBlock(sorted);
    return head;
}

// .text:0x000BA174 size:0x2C
int sceneParticle_compareDepth(const void* aPtr, const void* bPtr) {
    SceneSortEntry* a = (SceneSortEntry*)aPtr;
    SceneSortEntry* b = (SceneSortEntry*)bPtr;
    if (a->depth < b->depth) {
        return 1;
    }
    if (a->depth > b->depth) {
        return -1;
    }
    return 0;
}

// .text:0x000BA150 size:0x24
void screenParticles_stop(void) {
    freeParticleGroupsOfType(0x19);
}
