#define REP_HEADER_DATA_FN getRepHeaderData_rep7730
#define SQRT2_LINKAGE static
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "debug/test_scenes.h"
#include "main/file/dvd_cancel.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXTev.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/GX/GXTexture.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXFrameBuffer.h"
#include "Dolphin/mtx.h"
#include "Dolphin/mtxext.h"
#include "Dolphin/os.h"
#include "C3/control.h"
#include "stl/math.h"
#include "main/system/sub.h"
#include "main/system/memory_stack.h"
#include "Dolphin/GX/GXPixel.h"
#include "stl/mem.h"
#include "Dolphin/rand.h"
#include "main/text/text.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/ui/ui_draw.h"
#include "main/file/assets.h"
#include "main/graphics/texture_header.h"
#include "debug/debug_menu.h"
#include "debug/stadium_viewer/stadium_viewer.h"
#include "main/system/system_state.h"
#include "main/graphics/graphic.h"
#include "main/file/dvdsys.h"
#include "C3/actor/act.h"
#include "C3/geoPalette/geoPalette.h"
#include "main/model/actor_object.h"
#include "main/model/actor_draw_table.h"
#include "C3/light/light.h"
#include "debug/character_viewer.h"
#include "main/graphics/screen_size.h"
#include "main/graphics/gx_perf_overlay.h"
#include "main/graphics/sprt.h"
#include "main/system/main.h"


#define TEST_MENU_ENTRY_COUNT 4
/* The chain test has this many actor links; their table and the loops over it use the same count. */
#define CHAIN_ACTOR_COUNT 20


// BUG: charView_freeCamera works on a CharViewCamera, which is 0x11C bytes with the pitch at +0xF0. gTestCamera is 0x58
// bytes, so the calls below read and write gRopeViewMtx and gRopeNodes past its end.
#define TEST_CAMERA ((CharViewCamera *)&gTestCamera)

#define SCENE_HEADER                                  \
    /* 0x00 */ void (*func)(void);                    \
    /* 0x04 */ DrawingSceneStruct *prev;              \
    /* 0x08 */ DrawingSceneStruct *next;              \
    /* 0x0C */ DrawingSceneStruct *parent;            \
    /* 0x10 */ s16 state; /* 1: tell the scene to end */ \
    /* 0x12 */ u16 priority

/* These replace DrawingSceneStruct, one per test scene: a task keeps its own data from +0x14. */
typedef struct TestMenuScene {
    SCENE_HEADER;
    /* 0x14 */ u8 cursor; // index of gTestMenuEntries
} TestMenuScene;

/* SpriteViewScene.cursor */
enum SPRITE_VIEW_ROW {
    SPRITE_ROW_SPRITE,
    SPRITE_ROW_PLAY,
    SPRITE_ROW_KEY,
    SPRITE_ROW_TEXTURE,
    SPRITE_ROW_X,
    SPRITE_ROW_Y,
    SPRITE_ROW_COUNT,
};

typedef struct SpriteViewScene {
    SCENE_HEADER;
    /* 0x14 */ DrawingSceneStruct *sprite; // child task that owns the shown record
    /* 0x18 */ u16 spriteCount;
    /* 0x1A */ s16 x;
    /* 0x1C */ s16 y;
    /* 0x1E */ u8 loadState;
    /* 0x1F */ u8 fileCount;
    /* 0x20 */ u8 fileIndex; // entry of gSpriteViewFiles
    /* 0x21 */ u8 spriteIndex;
    /* 0x22 */ u8 cursor;
    /* 0x23 */ E(u8, BOOL) manualFrame;
    /* 0x24 */ u8 keyIndex;
} SpriteViewScene;

/* RopeTestScene.cursor */
enum ROPE_TEST_ROW {
    ROPE_ROW_NODE_COUNT,
    ROPE_ROW_SUBSTEPS,
    ROPE_ROW_STIFFNESS,
    ROPE_ROW_DAMPING,
    ROPE_ROW_REST_LENGTH,
    ROPE_ROW_MASS,
    ROPE_ROW_WIND_STRENGTH,
    ROPE_ROW_DRAG,
    ROPE_ROW__26, // RopeTestScene._26, which nothing else reads
    ROPE_ROW_FRICTION,
    ROPE_ROW_FLOOR_HEIGHT,
    ROPE_ROW_COUNT,
};

/* Fixed point: the comment gives the unit. */
typedef struct RopeTestScene {
    SCENE_HEADER;
    /* 0x14 */ f32 floorPush;
    /* 0x18 */ u16 stiffness;    // 1/64
    /* 0x1A */ u16 restLength;
    /* 0x1C */ u16 damping;      // 1/64
    /* 0x1E */ u16 friction;     // 1/64
    /* 0x20 */ u16 drag;         // 1/10000
    /* 0x22 */ u16 windStrength;
    /* 0x24 */ u16 mass;         // 1/64
    /* 0x26 */ u16 _26;          // only edited
    /* 0x28 */ u16 floorHeight;  // 1/1000, read by ropeTest_calcForces only
    /* 0x2A */ u8 substeps;
    /* 0x2B */ u8 nodeCount;
    /* 0x2C */ u8 cursor;
} RopeTestScene;

/* WaveTestScene.cursor */
enum WAVE_TEST_ROW {
    WAVE_ROW_COLS,
    WAVE_ROW_ROWS,
    WAVE_ROW_PAUSED,
    WAVE_ROW_FAR_Z,
    WAVE_ROW_NEAR_Z,
    WAVE_ROW_WAVE_ON,
    WAVE_ROW_SPLASH_HEIGHT,
    WAVE_ROW__20, // WaveTestScene._20, which nothing else reads
    WAVE_ROW_COUNT,
};

typedef struct WaveTestScene {
    SCENE_HEADER;
    /* 0x14 */ f32 farZ;
    /* 0x18 */ f32 nearZ;
    /* 0x1C */ f32 splashHeight;
    /* 0x20 */ f32 _20; // only edited
    /* 0x24 */ u16 frame;
    /* 0x26 */ u8 cursor;
    /* 0x27 */ u8 cols;
    /* 0x28 */ u8 rows;
    /* 0x29 */ u8 visibleCols;
    /* 0x2A */ E(u8, BOOL) paused;
    /* 0x2B */ E(u8, BOOL) waveOn;
    /* 0x2C */ u8 pingPong; // its low bit picks the current half of gWaveHeights
} WaveTestScene;

/* ChainTestScene.cursor */
enum CHAIN_TEST_ROW {
    CHAIN_ROW_SUBSTEPS,
    CHAIN_ROW_NODE_COUNT,
    CHAIN_ROW_REST_LENGTH,
    CHAIN_ROW_MASS,
    CHAIN_ROW_STIFFNESS,
    CHAIN_ROW_DAMPING,
    CHAIN_ROW_FRICTION,
    CHAIN_ROW_DRAG,
    CHAIN_ROW_WIND_STRENGTH,
    CHAIN_ROW_DRAW_SHADOW,
    CHAIN_ROW_END_FIXED,
    CHAIN_ROW_SCALE_X,
    CHAIN_ROW_SCALE_Y,
    CHAIN_ROW_SCALE_Z,
    CHAIN_ROW_COUNT,
};

/* The chain model file: offsets from its start. */
typedef struct ChainModelFile {
    /* 0x0 */ u32 layoutOffset;
    /* 0x4 */ u32 geometryOffset;
} ChainModelFile;

typedef struct ChainTestScene {
    SCENE_HEADER;
    /* 0x14 */ ChainModelFile *modelFile;
    /* 0x18 */ f32 mass;
    /* 0x1C */ f32 windStrength;
    /* 0x20 */ u8 substeps;
    /* 0x21 */ u8 nodeCount;
    /* 0x22 */ E(u8, BOOL) drawShadow;
    /* 0x23 */ E(u8, BOOL) endFixed;
    /* 0x24 */ E(u8, BOOL) drawLines;
    /* 0x25 */ u8 cursor; // the load tasks count their steps here
} ChainTestScene;

/* TexTestScene.cursor in tile mode */
enum TEX_TEST_TILES_ROW {
    TEX_TILES_ROW_MODE,
    TEX_TILES_ROW_PERF_COUNTER_0,
    TEX_TILES_ROW_PERF_COUNTER_1,
    TEX_TILES_ROW_QUAD_COUNT,
    TEX_TILES_ROW_TILE_SIZE,
    TEX_TILES_ROW_LAYER_COUNT,
    TEX_TILES_ROW_COUNT,
};

/* TexTestScene.cursor in full screen mode */
enum TEX_TEST_FULL_ROW {
    TEX_FULL_ROW_MODE,
    TEX_FULL_ROW_PERF_COUNTER_0,
    TEX_FULL_ROW_PERF_COUNTER_1,
    TEX_FULL_ROW_QUAD_COUNT,
    TEX_FULL_ROW_COUNT,
};

enum TEX_TEST_MODE {
    TEX_TEST_TILES,
    TEX_TEST_FULL_SCREEN,
    TEX_TEST_MODE_COUNT,
};

#define TEX_TEST_MAX_LAYERS 4
/* The test has this many textures, and this many quads at most. */
#define TEX_TEST_TEXTURE_COUNT 8
#define TEX_TEST_MAX_QUADS 0x1000
/* Set in gTexTestTextures entries whose texture has a palette. The rest is the texture object index. */
#define TEX_TEST_HAS_TLUT 0x80000000

typedef struct TexTestScene {
    SCENE_HEADER;
    /* 0x14 */ TextureHeader *textures;
    /* 0x18 */ StadiumFile *file;
    /* 0x1C */ u32 quadCount;
    /* 0x20 */ u8 mode; // TEX_TEST_MODE, index of gTexTestDrawFuncs
    /* 0x21 */ u8 cursor; // texTest_load counts its steps here
    /* 0x22 */ u8 layerCount; // TEV stages
    /* 0x23 */ u8 tileSize;
    /* 0x24 */ u8 _24; // only cleared
} TexTestScene;

/* The body simulation's menu row. The rows of the current mode follow these. */
enum BODY_SIM_ROW {
    BODY_SIM_ROW_MODE,
    BODY_SIM_ROW_RESET,
    BODY_SIM_ROW_APPLY,
    BODY_SIM_ROW_LENGTH,
    BODY_SIM_ROW_CENTER,
    BODY_SIM_ROW_RADIUS,
    BODY_SIM_ROW_MASS,
    BODY_SIM_ROW_DRAG,
    BODY_SIM_ROW_COUNT,
};

enum BODY_SIM_FORCE_ROW {
    BODY_SIM_FORCE_ROW_POINT,
    BODY_SIM_FORCE_ROW_X,
    BODY_SIM_FORCE_ROW_Y,
    BODY_SIM_FORCE_ROW_Z,
    BODY_SIM_FORCE_ROW_COUNT,
};

enum BODY_SIM_SPIN_ROW {
    BODY_SIM_SPIN_ROW_X,
    BODY_SIM_SPIN_ROW_Y,
    BODY_SIM_SPIN_ROW_Z,
    BODY_SIM_SPIN_ROW_COUNT,
};

enum {
    BODY_SIM_MENU = 1,
    BODY_SIM_DRAW_ROD = 2,
    BODY_SIM_APPLY_FORCE = 4
};

/* BodySimScene.mode. Only the force mode has table entries; the code wraps the mode at 8. */
enum BODY_SIM_MODE {
    BODY_SIM_MODE_FORCE,
};

typedef struct BodySimScene {
    SCENE_HEADER;
    /* 0x14 */ f32 length;
    /* 0x18 */ f32 center;
    /* 0x1C */ f32 radius;
    /* 0x20 */ f32 mass;
    /* 0x24 */ f32 drag;
    /* 0x28 */ s32 mode; // BODY_SIM_MODE, index of gBodySimEditFuncs
    /* 0x2C */ u32 flags; // BODY_SIM_*
} BodySimScene;

#define BODY_SIM_SCENE ((BodySimScene *)currentDrawingItem)

typedef struct TileAnimScene {
    SCENE_HEADER;
    /* 0x14 */ StadiumFile *file;
    /* 0x18 */ TextureHeader *textures;
    /* 0x1C */ u16 frameCount;
    /* 0x1E */ u16 frame;
    /* 0x20 */ u16 timer;
    /* 0x22 */ u16 frameDelay;
    /* 0x24 */ u16 _24;
    /* 0x26 */ u16 _26;
    /* 0x28 */ u16 firstTexture;
    /* 0x2C */ TextureBody *texture; // a copy, the target of tileAnim_copyTiles
} TileAnimScene;

#define SPRITE_RECORD(item) \
    ((UIRecord *)graphicsRelatedArray[((MenuScene *)(item)->sprite)->firstHandle].object)

/* A layout's element table, as in spani_default.c: element i points to its parts. */
typedef struct LayoutTable {
    /* 0x0 */ u32 count;
    /* 0x4 */ u32 _04;
    /* 0x8 */ void *entries[1];
} LayoutTable;

typedef struct LayoutPart {
    /* 0x0 */ u16 frameCount;
    /* 0x2 */ u16 frameSize;
    /* 0x4 */ LayoutFrameInfo frames[1];
} LayoutPart;

#define LAYOUT_ELEMENTS(slot) ((LayoutTable *)((UILayout *)textureContainerSlots[slot].layout)->elementTable)

/* The position UIRecordDescriptor keeps in its unk4. */

/* What ropeTest_calcForces works on: RopeNode without its invMass. Nothing calls that function. */
typedef struct RopeTestNode {
    /* 0x00 */ f32 mass;
    /* 0x04 */ u8 _04[4];
    /* 0x08 */ Vec pos;
    /* 0x14 */ u8 _14[0xC];
    /* 0x20 */ Vec vel;
    /* 0x2C */ Vec force;
    /* 0x38 */ u32 pinned;
} RopeTestNode; // size: 0x3C

typedef struct BodySimForce {
    /* 0x0 */ f32 point; // where on the rod, 0: endB, 1: endA
    /* 0x4 */ Vec force;
} BodySimForce;

typedef struct {
    u32 files[0x40][4];
    char names[0x3AC];
} DebugFileTable;

static DebugFileTable gSpriteViewFiles = {
    {
        {ASSET_TEX_MENU_FONT_NINTENDO_LOGO_AND_FRAMES},
        {ASSET_TEX_IN_GAME_HUD_TEXT_COUNTS_TEAM_NAMES_RESULTS},
        {ASSET_TEX_HUD_FRAMES},
        {ASSET_TEX_CONTROLS_SCREEN},
        {ASSET_TEX_RESULTS_AND_RANKING_SCREENS},
        {ASSET_TEX_PLAY_CALL_TEXT_DOUBLE_LIGHTNING},
        {ASSET_TEX_MENU_BARS_AND_CURSORS},
        {ASSET_TEX_HELP_SCREENS_BATTING_MARIO},
        {ASSET_TEX_HELP_SCREENS_PITCHING_BOWSER},
        {ASSET_TEX_HELP_SCREENS_3},
        {ASSET_TEX_HELP_SCREENS_4},
        {ASSET_TEX_HELP_SCREENS_5},
        {ASSET_TEX_HELP_SCREENS_6},
        {ASSET_TEX_HELP_SCREENS_7},
        {ASSET_TEX_HELP_SCREENS_8},
        {ASSET_TEX_PRACTICE_ICONS_BALL_BAT_GOOD_JOB},
        {ASSET_TEX_TEXT_GLYPH_SHEETS},
        {ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS},
        {ASSET_TEX_TEAM_NAME_LOGOS_MARIO},
        {ASSET_TEX_TEAM_NAME_LOGOS_LUIGI},
        {ASSET_TEX_TEAM_NAME_LOGOS_PEACH},
        {ASSET_TEX_TEAM_NAME_LOGOS_DAISY},
        {ASSET_TEX_TEAM_NAME_LOGOS_YOSHI},
        {ASSET_TEX_TEAM_NAME_LOGOS_BIRDO},
        {ASSET_TEX_TEAM_NAME_LOGOS_WARIO},
        {ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI},
        {ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG},
        {ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG},
        {ASSET_TEX_TEAM_NAME_LOGOS_BOWSER},
        {ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR},
        {ASSET_TEX_HELP_TEXT_PAGES},
        {ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS},
        {ASSET_TEX_RECORDS_BOOK},
        {ASSET_STADIUM_PREVIEWS},
        {ASSET_TEX_OPTIONS_SCREEN_TEXT},
        {ASSET_TEX_TITLE_SCREEN_LOGO_AND_ARTWORK},
        {ASSET_TEX_TITLE_SCREEN_MARIO_AND_DK_ARTWORK},
        {ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP},
        {ASSET_TEX_CHARACTER_PORTRAITS_DOTTED},
        {ASSET_TEX_BLANK_TEXTURE_1},
        {ASSET_TEX_BLANK_TEXTURE_2},
        {ASSET_TEX_BLANK_TEXTURE_3},
        {ASSET_TEX_BLANK_TEXTURE_4},
        {ASSET_TEX_BLANK_TEXTURE_5},
        {ASSET_TEX_BLANK_TEXTURE_6},
        {ASSET_TEX_BLANK_TEXTURE_7},
        {ASSET_TEX_LOADING_TIP_WELCOME_TO_MARIO_SUPERSTAR_BASEBALL},
        {ASSET_TEX_LOADING_TIP_WHAT_S_A_STAR_CHANCE},
        {ASSET_TEX_LOADING_TIP_STAR_CHANCE},
        {ASSET_TEX_LOADING_TIP_WHAT_S_CHEMISTRY},
        {ASSET_TEX_LOADING_TIP_WATCH_YOUR_STAMINA},
        {ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_BLOCKS},
        {ASSET_TEX_LOADING_TIP_WATCH_OUT_FOR_BARRELS},
        {ASSET_TEX_LOADING_TIP_CAREFUL_WHEN_YOU_CROSS_THE_RIVER},
        {ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_A_KLAPTRAP},
        {ASSET_TEX_LOADING_TIP_STAY_AWAY_FROM_CHAIN_CHOMPS},
        {ASSET_TEX_LOADING_TIP_FORECAST_SANDSTORMS},
        {ASSET_TEX_LOADING_TIP_TEAM_STARS_ARE_HIDDEN_IN_THE_SAND},
        {ASSET_TEX_LOADING_TIP_PIRANHA_PLANT_INFESTATION},
        {ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_STAR_PIRANHA_PLANT},
        {ASSET_TEX_LOADING_TIP_THWOMPS_CAN_BE_A_PAIN},
        {ASSET_TEX_LOADING_TIP_DON_T_GET_BURNT},
        {ASSET_TEX_LOADING_TIP_AIM_FOR_THE_STAR_PANEL},
        {0x0, 0x0, 0x0, 0x0}
    },
    "game_td\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "result\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "operation\0\0\0\0\0\0\0\0\0\0\0"
    "game_toy\0\0\0\0\0\0\0\0\0\0\0\0"
    "game_slot\0\0\0\0\0\0\0\0\0\0\0"
    "score\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "rule_toy\0\0\0\0\0\0\0\0\0\0\0\0"
    "rule_mini_01\0\0\0\0\0\0\0\0"
    "rule_mini_02\0\0\0\0\0\0\0\0"
    "rule_mini_03\0\0\0\0\0\0\0\0"
    "rule_mini_05\0\0\0\0\0\0\0\0"
    "rule_mini_04\0\0\0\0\0\0\0\0"
    "rule_mini_06\0\0\0\0\0\0\0\0"
    "rule_mini_07\0\0\0\0\0\0\0\0"
    "training\0\0\0\0\0\0\0\0\0\0\0\0"
    "common\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_all\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_00\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_01\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_02\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_03\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_04\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_05\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_06\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_07\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_08\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_09\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_10\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_11\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "chara_sel\0\0\0\0\0\0\0\0\0\0\0"
    "select\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "dictionary\0\0\0\0\0\0\0\0\0\0"
    "score\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "end\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "option\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "logo_all\0\0\0\0\0\0\0\0\0\0\0\0"
    "title\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "comingsoon\0\0\0\0\0\0\0\0\0\0"
    "bg_test\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "load\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade00\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade01\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade02\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade03\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade04\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade05\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "fade06\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
};

static UIRecordDescriptor gSpriteViewDesc[2] = {
    {0, 0, {0}, 0xFFFFFFFF, 1, 4, 0xFF},
    {UI_DESC_END},
};

static u32 gRopeNodeColors[8][7] = {
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF},
    {0xFF0000FF, 0x00FF00FF, 0xFFFF00FF, 0x0000FFFF, 0xFF00FFFF, 0x00FFFFFF, 0xFFFFFFFF}
};

static u32 lbl_1_data_10464 = 100;
static f32 gRopeDefaultStiffness = 200.0f;
static f32 gRopeDefaultDamping = 100.0f;
static f32 gRopeDefaultRestLength = 20.0f;
static u32 gRopeDefaultSubsteps = 10;
static f32 gRopeDefaultMass = 1.0f;
static f32 gRopeDefaultDrag = 1.0f;
static Vec gRopeCamUp = {0.0f, -1.0f, 0.0f};
static Vec gRopeCamEye = {0.0f, 0.0f, -5.0f};
static Vec gRopeCamTarget = {0.0f, 0.0f, 0.0f};
static f32 gRopeVectorScale = 50.0f;
static void (*gTestMenuEntries[TEST_MENU_ENTRY_COUNT])(void) = {testMenu_initBodySim, waveTest_init, chainTest_init, texTest_init};
static f32 lbl_1_data_104B8 = 0.3f;
static f32 gWaveCellSize = 0.031496063f;
static f32 gWaveSpeed = 1.0f;
static f32 gWaveDamping = 0.98f;
static f32 lbl_1_data_104C8 = 0.05f;
static u32 lbl_1_data_104CC = 0x400;
static f32 gChainLinkScale[3] = {0.125f, 0.125f, 0.125f};
static u32 gChainLineColors[6] = {0xFF8080FF, 0x80FF80FF, 0x8080FFFF, 0xFFFF80FF, 0xFF80FFFF, 0x80FFFFFF};
static u32 chainModelFileDescriptorDebug[4] = {ASSET_PROP_CHAIN};
static char lbl_1_data_10504[2] = ">";
static void (*gTexTestInputFuncs[2])(TexTestScene *) = {texTest_editTiles, texTest_editFullScreen};
static void (*gTexTestDrawFuncs[2])(TexTestScene *) = {texTest_drawTiles, texTest_drawFullScreen};
static u32 TexTestStadiumFiles_debug[][4] = {
    {ASSET_STADIUM_MARIO_STADIUM},
    {ASSET_STADIUM_MARIO_STADIUM_MINIGAME},
    {ASSET_STADIUM_MARIO_STADIUM_PRACTICE},
    {ASSET_STADIUM_BOWSERS_CASTLE},
    {ASSET_STADIUM_BOWSERS_CASTLE_MINIGAME},
    {ASSET_STADIUM_BOWSERS_CASTLE_PRACTICE},
    {ASSET_STADIUM_WARIO_PALACE},
    {ASSET_STADIUM_WARIO_PALACE},
    {ASSET_STADIUM_WARIO_PALACE},
    {ASSET_STADIUM_YOSHI_PARK},
    {ASSET_STADIUM_YOSHI_PARK_MINIGAME},
    {ASSET_STADIUM_YOSHI_PARK},
    {ASSET_STADIUM_PEACH_GARDEN},
    {ASSET_STADIUM_PEACH_GARDEN_MINIGAME},
#if VERSION >= VERSION_JP
    {ASSET_STADIUM_PEACH_GARDEN},
#else // practice in the demos has the minigames' file
    {ASSET_STADIUM_PEACH_GARDEN_MINIGAME},
#endif
    {ASSET_STADIUM_DK_JUNGLE},
    {ASSET_STADIUM_DK_JUNGLE},
    {ASSET_STADIUM_DK_JUNGLE},
    {ASSET_STADIUM_TOY_FIELD},
    {ASSET_STADIUM_TOY_FIELD},
    {ASSET_STADIUM_TOY_FIELD}
};
CHECK_ROWS(TexTestStadiumFiles_debug, NUM_STADIUMS * 3);
// BUG: the mode goes up to 7, but these three tables have one entry.
#ifdef __MWERKS__
#define BODY_SIM_MODE_LIMIT 8
#else
#define BODY_SIM_MODE_LIMIT 1
#endif
static s16 (*gBodySimEditFuncs[1])(s16, u16, u16, u16) = {(s16 (*)(s16, u16, u16, u16))bodySim_editForce};
static void (*gBodySimDrawFuncs[1])(s16) = {bodySim_drawForceParams};
static s32 gBodySimParamCounts[1] = {BODY_SIM_FORCE_ROW_COUNT};
static u32 TileAnimStadiumFiles_debug[][4] = {
    {ASSET_STADIUM_MARIO_STADIUM},
    {ASSET_STADIUM_MARIO_STADIUM_MINIGAME},
    {ASSET_STADIUM_MARIO_STADIUM_PRACTICE},
    {ASSET_STADIUM_BOWSERS_CASTLE},
    {ASSET_STADIUM_BOWSERS_CASTLE_MINIGAME},
    {ASSET_STADIUM_BOWSERS_CASTLE_PRACTICE},
    {ASSET_STADIUM_WARIO_PALACE},
    {ASSET_STADIUM_WARIO_PALACE},
    {ASSET_STADIUM_WARIO_PALACE},
    {ASSET_STADIUM_YOSHI_PARK},
    {ASSET_STADIUM_YOSHI_PARK_MINIGAME},
    {ASSET_STADIUM_YOSHI_PARK},
    {ASSET_STADIUM_PEACH_GARDEN},
    {ASSET_STADIUM_PEACH_GARDEN_MINIGAME},
#if VERSION >= VERSION_JP
    {ASSET_STADIUM_PEACH_GARDEN},
#else // practice in the demos has the minigames' file
    {ASSET_STADIUM_PEACH_GARDEN_MINIGAME},
#endif
    {ASSET_STADIUM_DK_JUNGLE},
    {ASSET_STADIUM_DK_JUNGLE},
    {ASSET_STADIUM_DK_JUNGLE},
    {ASSET_STADIUM_TOY_FIELD},
    {ASSET_STADIUM_TOY_FIELD},
    {ASSET_STADIUM_TOY_FIELD}
};
CHECK_ROWS(TileAnimStadiumFiles_debug, NUM_STADIUMS * 3);
static u8 gTileAnimMap[0x20] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A
};
typedef struct {
    /* 0x00 */ u32 _00;
    /* 0x04 */ void (*func)(void *);
    /* 0x08 */ TextureBody *dst;
    /* 0x0C */ TextureBody *src;
    /* 0x10 */ u8 *map;
    /* 0x14 */ u16 _14;
    /* 0x16 */ u16 _16;
    /* 0x18 */ E(u8, BOOL) copyTiles;
} TileAnimDrawNode; // size: 0x1C

static TileAnimDrawNode gTileAnimDraw[2] = {
    {0, tileAnim_draw},
    {0, tileAnim_draw}
};

static Mtx44 gTestProjMtx;
static u8 lbl_1_bss_45890[0x1780]; // unread
static RopeParams gRopeParams;
static RopeNode gRopeNodes[100];
static Mtx gRopeViewMtx;
#ifdef __MWERKS__
static DbgCamera gTestCamera;
#else // room for all that charView_freeCamera uses, see TEST_CAMERA
static CharViewCamera gTestCameraStorage;
#define gTestCamera (*(DbgCamera *)&gTestCameraStorage)
#endif
typedef struct {
    f32 x;
    f32 z;
    f32 y;
} GridPoint; // size: 0xC

#define GRID_COLS EU_VALUE(124, 112)
#define GRID_ROWS 160
/* The smallest size the wave test's cols and rows cycle to. */
#define WAVE_TEST_MIN_GRID_SIZE 2

/* The height field wraps around at its edges. */
#define WAVE_ROWS 32
#define WAVE_COLS 128

static GridPoint gWaveGrid[GRID_ROWS][GRID_COLS];
static f32 gWaveHeights[2 * WAVE_ROWS * WAVE_COLS]; // two buffers, this step's and the last one's
static f32 gWaveCosTable[0x80];

static RopeNode gChainNodes[20];
static RopeParams gChainRope;
static f32 lbl_1_bss_6FB4;
static Vec gChainEndPos;
static void *gChainLight;
static GXTexObj gTexTestTexObjs[TEX_TEST_TEXTURE_COUNT];
static GXTlutObj gTexTestTlutObjs[TEX_TEST_TEXTURE_COUNT];
static u32 gTexTestTextures[TEX_TEST_TEXTURE_COUNT];
static DbgCam gBodySimCamera;
static RigidBody gBodySimRod;
static BodySimForce gBodySimForce;
static ActorObjectTable *gChainActors;
static s32 gSpriteViewTextureIndex;
static s32 gSpriteViewShowTexture;

/* SpriteViewScene.loadState, used by spriteView_loadFile. */
enum SPRITE_VIEW_LOAD_STATE {
    SPRITE_VIEW_LOAD_CONTAINER,
    SPRITE_VIEW_LOAD_SPRITE,
};

// .text:0x00026AF8 size:0x84
void spriteView_init(void) {
    SpriteViewScene *item = (SpriteViewScene *)currentDrawingItem;

    item->loadState = SPRITE_VIEW_LOAD_CONTAINER;
    item->fileIndex = 0;
    item->spriteIndex = 0;
    item->fileCount = 0;
    item->cursor = 0;
    while (gSpriteViewFiles.files[item->fileCount][0] != 0) {
        item->fileCount += 1;
    }
    unregisterTransientUIContainers();
    currentDrawingItem->func = spriteView_selectFile;
}

// .text:0x00026A34 size:0xC4
void ropeTest_setupDraw(void) {
    GXSetProjection(gTestProjMtx, GX_PERSPECTIVE);
    GXClearVtxDesc();
    GXSetCullMode(GX_CULL_NONE);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
}

// .text:0x00026928 size:0x10C
void spriteView_selectFile(void) {
    SpriteViewScene *item = (SpriteViewScene *)currentDrawingItem;
    u16 rep = g_PadInput[0].rep;

    if (rep & INPUT_BUTTON_RIGHT) {
        item->fileIndex += 1;
        if (item->fileIndex == item->fileCount) {
            item->fileIndex = 0;
        }
    } else if (rep & INPUT_BUTTON_LEFT) {
        if (item->fileIndex == 0) {
            item->fileIndex = item->fileCount;
        }
        item->fileIndex -= 1;
    } else if (g_PadInput[0].trg & INPUT_BUTTON_A) {
        item->loadState = SPRITE_VIEW_LOAD_CONTAINER;
        currentDrawingItem->func = spriteView_loadFile;
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
    } else if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        item->func = ropeTest_init;
    }

    selectSpriteRenderState(4);
    clearSpriteLayerZ();
}

// .text:0x000267F4 size:0x134
void spriteView_loadFile(void) {
    SpriteViewScene *item = (SpriteViewScene *)currentDrawingItem;

    switch (item->loadState) {
    case SPRITE_VIEW_LOAD_CONTAINER: {
        u8 idx = item->fileIndex;
        u32 *entry = gSpriteViewFiles.files[idx];

        if (loadUIContainer(entry, 0) != 0) {
            item->loadState += 1;
        }
        break;
    }
    case SPRITE_VIEW_LOAD_SPRITE: {
        s32 slot;

        item->sprite = insertSceneTask(spriteView_spriteTask, 1);
        (item->sprite)->state = 0;

        slot = getUIContainerSlot(0);
        if (slot == -1) {
            OSPanic("spr.c", EU_VALUE(0xF6, 0xF5), "It is a number not registered. \n");
        }

        item->spriteCount = LAYOUT_ELEMENTS(slot)->count;
        addGraphicsElementToScene(item->sprite, gSpriteViewDesc);

        item->spriteIndex = 0;
        item->cursor = 0;
        item->keyIndex = 0;
        item->x = 0;
        item->y = 0;
        currentDrawingItem->func = spriteView_update;
        break;
    }
    }
}

// .text:0x000267BC size:0x38
void spriteView_spriteTask(void) {
    if (currentDrawingItem->state != 0) {
        removeCurrentDrawingItem();
    }
}

// .text:0x00025F98 size:0x824
void spriteView_update(void) {
    SpriteViewScene *item = (SpriteViewScene *)currentDrawingItem;
    s32 row;
    LayoutFrameInfo info;

    for (row = 0; row < SPRITE_ROW_COUNT; row++) {
        switch (row) {
        case SPRITE_ROW_SPRITE:
            if (row == item->cursor) {
                u16 rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_RIGHT) {
                    removeGraphicsElementFromScene(item->sprite);
                    item->spriteIndex += 1;
                    if (item->spriteIndex == item->spriteCount) {
                        item->spriteIndex = 0;
                    }
                    item->keyIndex = 0;
                    gSpriteViewDesc[0].elementIndex = item->spriteIndex;
                    addGraphicsElementToScene(item->sprite, gSpriteViewDesc);
                } else if (rep & INPUT_BUTTON_LEFT) {
                    removeGraphicsElementFromScene(item->sprite);
                    if (item->spriteIndex == 0) {
                        item->spriteIndex = (u8)item->spriteCount;
                    }
                    item->spriteIndex -= 1;
                    item->keyIndex = 0;
                    gSpriteViewDesc[0].elementIndex = item->spriteIndex;
                    addGraphicsElementToScene(item->sprite, gSpriteViewDesc);
                } else {
                    if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                        SPRITE_RECORD(item)->playMode = UI_PLAY_FORWARD;
                    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
                        SPRITE_RECORD(item)->playMode = UI_PLAY_STOP;
                    } else if (g_PadInput[0].trg & INPUT_BUTTON_X) {
                        SPRITE_RECORD(item)->frame = 0;
                    }
                }
            }
            break;
        case SPRITE_ROW_PLAY:
            if (row == item->cursor) {
                if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                    item->manualFrame = !item->manualFrame;
                }
                if (item->manualFrame) {
                    SPRITE_RECORD(item)->playMode = UI_PLAY_STOP;
                } else {
                    SPRITE_RECORD(item)->playMode = UI_PLAY_FORWARD;
                }
                {
                    u16 rep = g_PadInput[0].rep;
                    if (rep & INPUT_BUTTON_RIGHT) {
                        if (item->manualFrame) {
                            SPRITE_RECORD(item)->playMode = UI_PLAY_FORWARD;
                        }
                    } else if (rep & INPUT_BUTTON_LEFT) {
                        if (item->manualFrame) {
                            SPRITE_RECORD(item)->playMode = UI_PLAY_BACKWARD;
                        }
                    }
                }
            }
            break;
        case SPRITE_ROW_KEY: {
            if (row == item->cursor) {
                u16 rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_RIGHT) {
                    item->keyIndex += 1;
                } else if (rep & INPUT_BUTTON_LEFT) {
                    item->keyIndex -= 1;
                }
            }
            getUIPartRecord(textureContainerSlots[SPRITE_RECORD(item)->textureSlot].layout, item->spriteIndex, 0,
                item->keyIndex, &info);
            break;
        }
        case SPRITE_ROW_TEXTURE: {
            if (row == item->cursor) {
                u16 rep = g_PadInput[0].rep;
                LayoutTable *element;

                if (rep & INPUT_BUTTON_RIGHT) {
                    info.textureIndex += 1;
                } else if (rep & INPUT_BUTTON_LEFT) {
                    info.textureIndex -= 1;
                }

                element = LAYOUT_ELEMENTS(SPRITE_RECORD(item)->textureSlot);
                element = element->entries[item->spriteIndex];
                ((LayoutPart *)element->entries[1])->frames[0].textureIndex = info.textureIndex;
            }
            break;
        }
        case SPRITE_ROW_X:
            if (row == item->cursor) {
                u16 rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_Y) {
                    item->x = 0;
                } else if (rep & INPUT_BUTTON_X) {
                    item->x = 0x140;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->x += 8;
                } else if (rep & INPUT_BUTTON_LEFT) {
                    item->x -= 8;
                }
                gSpriteViewDesc[0].pos.x = (f32)item->x;
                SPRITE_RECORD(item)->pos.x = (f32)item->x;
            }
            break;
        case SPRITE_ROW_Y:
            if (row == item->cursor) {
                u16 rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_Y) {
                    item->y = 0;
                } else if (rep & INPUT_BUTTON_X) {
                    item->y = 0xe0;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->y += 8;
                } else if (rep & INPUT_BUTTON_LEFT) {
                    item->y -= 8;
                }
                gSpriteViewDesc[0].pos.y = (f32)item->y;
                SPRITE_RECORD(item)->pos.y = (f32)item->y;
            }
            break;
        }
    }

    if (g_PadInput[0].trg & INPUT_BUTTON_DOWN) {
        item->cursor += 1;
        if (item->cursor == SPRITE_ROW_COUNT) {
            item->cursor = 0;
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_UP) {
        if (item->cursor == 0) {
            item->cursor = SPRITE_ROW_COUNT;
        }
        item->cursor -= 1;
    }

    if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        removeGraphicsElementFromScene(item->sprite);
        item->sprite->state = SCENE_STATE_DONE;
        currentDrawingItem->func = spriteView_selectFile;
        unregisterTransientUIContainers();
    }

    {
        Mtx localMtx = {
            {1.0f, 0.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f, 0.0f},
            {0.0f, 0.0f, 1.0f, 0.0f},
        };

        if (gSpriteViewShowTexture != 0) {
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 0);
        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        GXSetNumChans(0);
        GXSetNumTexGens(1);
        GXSetNumTevStages(1);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        GXLoadPosMtxImm(localMtx, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        SetDisplayStateTexture((TextureBody *)&textureContainerSlots[SPRITE_RECORD(item)->textureSlot].textures->records[gSpriteViewTextureIndex], 0, 0);

        GXBegin(GX_QUADS, GX_VTXFMT0, 4);

        GX_WRITE_F32((-0.5f));
        GX_WRITE_F32((-0.35f));
        GX_WRITE_F32((-2.0f));
        GX_WRITE_U16(0);
        GX_WRITE_U16(0);

        GX_WRITE_F32((-0.5f));
        GX_WRITE_F32(0.35f);
        GX_WRITE_F32((-2.0f));
        GX_WRITE_U16(0);
        GX_WRITE_U16(1);

        GX_WRITE_F32(0.5f);
        GX_WRITE_F32(0.35f);
        GX_WRITE_F32((-2.0f));
        GX_WRITE_U16(1);
        GX_WRITE_U16(1);

        GX_WRITE_F32(0.5f);
        GX_WRITE_F32((-0.35f));
        GX_WRITE_F32((-2.0f));
        GX_WRITE_U16(1);
        GX_WRITE_U16(0);
        }
    }
}

// .text:0x00025C68 size:0x330
void ropeTest_init(void) {
    RopeTestScene *item = (RopeTestScene *)currentDrawingItem;
    u32 clearColor = 0;
    u8 substeps;
    f32 substepsF;
    f32 timeStep;
    f32 mass;
    RopeTestScene *cur;

    GXSetCopyClear(*(GXColor *)&clearColor, 0xffffff);

    C_MTXFrustum(gTestProjMtx, -(f32)(GAME_SCREEN_HEIGHT / 2), (f32)(GAME_SCREEN_HEIGHT / 2), (-320.0f),
        320.0f, 1.0f, 512.0f);

    C_MTXLookAt(gRopeViewMtx, &gRopeCamEye, &gRopeCamUp,
        &gRopeCamTarget);

    item->stiffness = (s16)(s32)(gRopeDefaultStiffness * 64.0f);
    item->damping = (s16)(s32)(gRopeDefaultDamping * 64.0f);
    item->restLength = (s16)(s32)gRopeDefaultRestLength;
    item->friction = 0x20;
    item->substeps = (u8)(s32)gRopeDefaultSubsteps;
    item->windStrength = 0xa;
    item->nodeCount = 0x14;
    item->drag = (s16)(s32)(gRopeDefaultDrag * 64.0f);
    item->mass = (s16)(s32)(gRopeDefaultMass * 64.0f);
    item->floorPush = 0.5f;
    item->_26 = 0x64;
    item->floorHeight = 0xa;

    cur = (RopeTestScene *)currentDrawingItem;
    ropeSetDefaults(&gRopeParams);

    gRopeParams.restLength = (f32)cur->restLength;
    gRopeParams.floorPush = cur->floorPush;
    gRopeParams.stiffness = (f32)cur->stiffness / 64.0f;
    gRopeParams.damping = (f32)cur->damping / 64.0f;
    gRopeParams.friction = (f32)cur->friction / 64.0f;
    gRopeParams.drag = (f32)cur->drag / 10000.0f;

    substeps = cur->substeps;
    gRopeParams.substeps = substeps;
    substepsF = (f32)(s32)substeps;
    timeStep = 1.0f / substepsF;
    gRopeParams.timeStep = timeStep;
    gRopeParams.timeStepSq = timeStep * timeStep;
    gRopeParams.velScale = 1.0f / (2.0f * timeStep);

    if (g_PadInput[0].hold & INPUT_TRIGGER_L) {
        gRopeParams.substeps = 1;
    }

    mass = (f32)cur->mass / 64.0f;
    ropeInit(cur->nodeCount, &gRopeParams, gRopeNodes, 10.0f,
        mass);

    currentDrawingItem->func = ropeTest_update;
    item->cursor = 0;
}


static inline void applyRopeParams(void) {
    RopeTestScene *item = (RopeTestScene *)currentDrawingItem;
    u8 substeps;
    f32 substepsF;
    f32 timeStep;
    f32 mass;

    ropeSetDefaults(&gRopeParams);

    gRopeParams.restLength = (f32)item->restLength;
    gRopeParams.floorPush = item->floorPush;
    gRopeParams.stiffness = (f32)item->stiffness / 64.0f;
    gRopeParams.damping = (f32)item->damping / 64.0f;
    gRopeParams.friction = (f32)item->friction / 64.0f;
    gRopeParams.drag = (f32)item->drag / 10000.0f;

    substeps = item->substeps;
    gRopeParams.substeps = substeps;
    substepsF = (f32)(s32)substeps;
    timeStep = 1.0f / substepsF;
    gRopeParams.timeStep = timeStep;
    gRopeParams.timeStepSq = timeStep * timeStep;
    gRopeParams.velScale = 1.0f / (2.0f * timeStep);

    if (g_PadInput[0].hold & INPUT_TRIGGER_L) {
        gRopeParams.substeps = 1;
    }

    mass = (f32)item->mass / 64.0f;
    ropeInit(item->nodeCount, &gRopeParams, gRopeNodes, 10.0f, mass);
}

static inline void drawRopeNodes(s32 count) {
    u8 width;
    GXTexOffset offset;
    s32 i;

    GXGetLineWidth(&width, &offset);
    GXSetLineWidth(0x18, offset);
    GXBegin(GX_LINESTRIP, GX_VTXFMT0, (u16)count);

    i = count;
    while (i-- != 0) {
        RopeNode *p = &gRopeNodes[i];

        GX_WRITE_F32(p->pos.x);
        GX_WRITE_F32(p->pos.y);
        GX_WRITE_F32(p->pos.z);
        GX_WRITE_U32(((u32 *)gRopeNodeColors)[i]);
    }

    GXSetLineWidth(width, offset);
    GXBegin(GX_LINES, GX_VTXFMT0, (u16)(count * 4));

    i = count;
    while (i-- != 0) {
        RopeNode *p = &gRopeNodes[i];
        u32 *color = &((u32 *)gRopeNodeColors)[i];

        GX_WRITE_F32(p->pos.x);
        GX_WRITE_F32(p->pos.y);
        GX_WRITE_F32(p->pos.z);
        GX_WRITE_U32(*color);

        GX_WRITE_F32(gRopeVectorScale * p->force.x + p->pos.x);
        GX_WRITE_F32(gRopeVectorScale * p->force.y + p->pos.y);
        GX_WRITE_F32(gRopeVectorScale * p->force.z + p->pos.z);
        GX_WRITE_U32(*color);

        GX_WRITE_F32(p->pos.x);
        GX_WRITE_F32(p->pos.y);
        GX_WRITE_F32(p->pos.z);
        GX_WRITE_U32(*color ^ 0xffffff00);

        GX_WRITE_F32(gRopeVectorScale * p->vel.x + p->pos.x);
        GX_WRITE_F32(gRopeVectorScale * p->vel.y + p->pos.y);
        GX_WRITE_F32(gRopeVectorScale * p->vel.z + p->pos.z);
        GX_WRITE_U32(*color ^ 0xffffff00);
    }
}

// .text:0x00025064 size:0xC04
void ropeTest_update(void) {
    RopeTestScene *item = (RopeTestScene *)currentDrawingItem;
    s32 row;
    s32 fineStep;
    s32 coarseStep;

    if (g_PadInput[0].hold & INPUT_TRIGGER_R) {
        fineStep = 4;
        coarseStep = 1;
    } else {
        fineStep = 0x40;
        coarseStep = 0xa;
    }

    for (row = 0; row < ROPE_ROW_COUNT; row++) {
        u16 rep;

        switch (row) {
        case ROPE_ROW_NODE_COUNT:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->nodeCount -= 1;
                    applyRopeParams();
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->nodeCount += 1;
                    applyRopeParams();
                }
            }
            break;
        case ROPE_ROW_SUBSTEPS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->substeps -= 1;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->substeps += 1;
                }
                if (item->substeps == 0) {
                    item->substeps = 1;
                }
            }
            break;
        case ROPE_ROW_STIFFNESS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->stiffness -= fineStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->stiffness += fineStep;
                }
            }
            break;
        case ROPE_ROW_DAMPING:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->damping -= fineStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->damping += fineStep;
                }
            }
            break;
        case ROPE_ROW_REST_LENGTH:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->restLength -= coarseStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->restLength += coarseStep;
                }
            }
            break;
        case ROPE_ROW_MASS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->mass -= fineStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->mass += fineStep;
                }
            }
            break;
        case ROPE_ROW_WIND_STRENGTH:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->windStrength -= 1;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->windStrength += 1;
                }
            }
            break;
        case ROPE_ROW_DRAG:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->drag -= coarseStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->drag += coarseStep;
                }
            }
            break;
        case ROPE_ROW__26:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->_26 -= coarseStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->_26 += coarseStep;
                }
            }
            break;
        case ROPE_ROW_FRICTION:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->friction -= fineStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->friction += fineStep;
                }
            }
            break;
        case ROPE_ROW_FLOOR_HEIGHT:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->floorHeight -= coarseStep;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->floorHeight += coarseStep;
                }
            }
            break;
        }
    }

    {
        u16 rep = g_PadInput[0].rep;

        if (rep & INPUT_BUTTON_UP) {
            if (item->cursor == 0) {
                item->cursor = ROPE_ROW_COUNT;
            }
            item->cursor -= 1;
        } else if (rep & INPUT_BUTTON_DOWN) {
            item->cursor += 1;
            if (item->cursor == ROPE_ROW_COUNT) {
                item->cursor = 0;
            }
        } else if (g_PadInput[0].trg & INPUT_BUTTON_A) {
            applyRopeParams();
        } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
            u32 clearColor = BE32(0x11775500);

            GXSetCopyClear(*(GXColor *)&clearColor, 0xFFFFFF);

            currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
            removeCurrentDrawingItem();
        }
    }

    ropeTest_step();

    GXSetProjection(gTestProjMtx, GX_PERSPECTIVE);
    GXClearVtxDesc();
    GXSetCullMode(GX_CULL_NONE);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXLoadPosMtxImm(gRopeViewMtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    debugDrawGrid(0xb, 0xb, 50.0f);

    drawRopeNodes(item->nodeCount);
}

// .text:0x00024C4C size:0x418
void ropeTest_calcForces(RopeTestNode *nodes, s32 count, Vec *force, f32 stiffness, f32 damping, f32 restLength, f32 drag) {
    RopeTestScene *item = (RopeTestScene *)currentDrawingItem;
    f32 windDrag = (-1.0f) * drag;
    f32 firstNode = 1.0f;
    f32 zero = 0.0f;
    RopeTestNode *node;
    RopeTestNode *next;
    s32 i;
    s32 j;
    Vec v;
    Vec relVel;
    Vec link;

    i = count;
    while (i-- != 0) {
        node = &nodes[i];

        if (node->pinned != 0) {
            node->force.z = 0.0f;
            node->force.y = 0.0f;
            node->force.x = 0.0f;
        } else {
            node->force.z = 0.0f;
            node->force.x = 0.0f;
            node->force.y = (-9.80665f) * node->mass;
        }

        {
            f32 speed = PSVECMag(&node->vel);

            if (speed != zero) {
                PSVECScale(&node->vel, windDrag, &v);
                PSVECNormalize(&v, &v);
                PSVECScale(&v, ((f32)item->drag / 10000.0f) * (speed * speed), &v);
                PSVECAdd(&node->force, &v, &node->force);
            }
        }

        if (firstNode != zero) {
            PSVECAdd(&node->force, force, &node->force);
            firstNode = 0.0f;
        }
    }

    j = count;
    while (--j != 0) {
        f32 linkLength;
        f32 dampForce;
        f32 springForce;

        node = &nodes[j];
        next = &nodes[j - 1];

        PSVECSubtract(&node->pos, &next->pos, &v);
        PSVECSubtract(&node->vel, &next->vel, &relVel);
        PSVECScale(&relVel, drag, &relVel);
        linkLength = PSVECMag(&v);
        dampForce = damping * (PSVECDotProduct(&relVel, &v) / linkLength);
        PSVECNormalize(&v, &link);
        springForce = stiffness * (linkLength - restLength);
        PSVECScale(&link, -(springForce + dampForce), &link);

        if (node->pinned == 0) {
            PSVECAdd(&node->force, &link, &node->force);
        }

        PSVECScale(&link, (-1.0f), &link);

        if (next->pinned == 0) {
            PSVECAdd(&next->force, &link, &next->force);
        }
    }

    i = count;
    while (i-- != 0) {
        node = &nodes[i];

        if (node->pinned == 0 && node->pos.y <= (f32)item->floorHeight / 1000.0f) {
            f32 speed = PSVECMag(&node->vel);

            if (speed != 0.0f) {
                f32 friction = (f32)item->friction / 64.0f * node->force.y;
                f32 horizontal;

                if (friction < 0.0f) {
                    friction = -friction;
                }

                memcpy(&v, &node->force, sizeof(Vec));
                v.y = 0.0f;

                horizontal = PSVECMag(&v);
                if (horizontal) {
                    PSVECNormalize(&v, &v);
                    if (friction > horizontal) {
                        PSVECScale(&v, -horizontal, &v);
                    } else {
                        PSVECScale(&v, -friction, &v);
                    }
                    PSVECAdd(&v, &node->force, &node->force);
                }
            }
        }
    }
}


// .text:0x00024A8C size:0x1C0
void ropeTest_applyParams(void) {
    RopeTestScene *item = (RopeTestScene *)currentDrawingItem;
    u8 substeps;
    f32 substepsF;
    f32 timeStep;
    f32 mass;

    ropeSetDefaults(&gRopeParams);

    gRopeParams.restLength = (f32)item->restLength;
    gRopeParams.floorPush = item->floorPush;
    gRopeParams.stiffness = (f32)item->stiffness / 64.0f;
    gRopeParams.damping = (f32)item->damping / 64.0f;
    gRopeParams.friction = (f32)item->friction / 64.0f;
    gRopeParams.drag = (f32)item->drag / 10000.0f;

    substeps = item->substeps;
    gRopeParams.substeps = substeps;
    substepsF = (f32)(s32)substeps;
    timeStep = 1.0f / substepsF;
    gRopeParams.timeStep = timeStep;
    gRopeParams.timeStepSq = timeStep * timeStep;
    gRopeParams.velScale = 1.0f / (2.0f * timeStep);

    if (g_PadInput[0].hold & INPUT_TRIGGER_L) {
        gRopeParams.substeps = 1;
    }

    mass = (f32)item->mass;
    mass /= 64.0f;
    ropeInit(item->nodeCount, &gRopeParams, gRopeNodes, 10.0f, mass);
}


// .text:0x000248BC size:0x1D0
void ropeTest_draw(s32 count) {
    u8 width;
    GXTexOffset offset;
    s32 i;

    GXGetLineWidth(&width, &offset);
    GXSetLineWidth(0x18, offset);
    GXBegin(GX_LINESTRIP, GX_VTXFMT0, (u16)count);

    i = count;
    while (i-- != 0) {
        RopeNode *p = &gRopeNodes[i];

        GX_WRITE_F32(p->pos.x);
        GX_WRITE_F32(p->pos.y);
        GX_WRITE_F32(p->pos.z);
        GX_WRITE_U32(((u32 *)gRopeNodeColors)[i]);
    }

    GXSetLineWidth(width, offset);
    GXBegin(GX_LINES, GX_VTXFMT0, (u16)(count * 4));

    i = count;
    while (i-- != 0) {
        RopeNode *p = &gRopeNodes[i];
        u32 *color = &((u32 *)gRopeNodeColors)[i];

        GX_WRITE_F32(p->pos.x);
        GX_WRITE_F32(p->pos.y);
        GX_WRITE_F32(p->pos.z);
        GX_WRITE_U32(*color);

        GX_WRITE_F32(gRopeVectorScale * p->force.x + p->pos.x);
        GX_WRITE_F32(gRopeVectorScale * p->force.y + p->pos.y);
        GX_WRITE_F32(gRopeVectorScale * p->force.z + p->pos.z);
        GX_WRITE_U32(*color);

        GX_WRITE_F32(p->pos.x);
        GX_WRITE_F32(p->pos.y);
        GX_WRITE_F32(p->pos.z);
        GX_WRITE_U32(*color ^ 0xffffff00);

        GX_WRITE_F32(gRopeVectorScale * p->vel.x + p->pos.x);
        GX_WRITE_F32(gRopeVectorScale * p->vel.y + p->pos.y);
        GX_WRITE_F32(gRopeVectorScale * p->vel.z + p->pos.z);
        GX_WRITE_U32(*color ^ 0xffffff00);
    }
}

// .text:0x000247A0 size:0x11C
void ropeTest_step(void) {
    RopeTestScene *item = (RopeTestScene *)currentDrawingItem;
    Vec wind;

    wind.x = (f32)item->windStrength *
             ((f32)g_PadInput[0].stickX * gRopeNodes[item->nodeCount - 1].mass);
    wind.y = (f32)item->windStrength *
             ((f32)g_PadInput[0].substickY * gRopeNodes[item->nodeCount - 1].mass);
    wind.z = (f32)item->windStrength *
             ((f32)g_PadInput[0].stickY * gRopeNodes[item->nodeCount - 1].mass);

    ropeStep(&gRopeParams, gRopeNodes, item->nodeCount, &wind);
}

// .text:0x00024778 size:0x28
void testMenu_init(void) {
    ((TestMenuScene *)currentDrawingItem)->cursor = 0;
    currentDrawingItem->func = testMenu_select;
}

// .text:0x000246AC size:0xCC
void testMenu_select(void) {
    TestMenuScene *item = (TestMenuScene *)currentDrawingItem;
    u16 rep = g_PadInput[0].rep;

    if (rep & INPUT_BUTTON_UP) {
        if (item->cursor == 0) {
            item->cursor = TEST_MENU_ENTRY_COUNT;
        }
        item->cursor -= 1;
    } else if (rep & INPUT_BUTTON_DOWN) {
        item->cursor += 1;
        if (item->cursor == TEST_MENU_ENTRY_COUNT) {
            item->cursor = 0;
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_A) {
        item->func = gTestMenuEntries[item->cursor];
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        item->parent->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
    }
}

// .text:0x00024410 size:0x29C
void waveTest_init(void) {
    WaveTestScene *item = (WaveTestScene *)currentDrawingItem;
    s32 j;

    testScenes_initCamera(gTestProjMtx, &gTestCamera.eye, &gTestCamera.target);

    gTestCamera.pitch = 0;
    gTestCamera.forward = 0.0f;
    gTestCamera.yaw = 0;

    item->cols = 0x40;
    item->visibleCols = 0x40;
    item->rows = 0x40;
    item->paused = FALSE;
    item->farZ = 500.0f;
    item->nearZ = 32.0f;
    item->frame = 0;
    item->splashHeight = 0.15f;
    item->_20 = 0.08f;
    item->waveOn = TRUE;

    {
        f32 c1 = 3.1415925f;
        f32 c2 = 2.0f;
        f32 c3 = 0.0078125f;

        for (j = 0; j < 0x80; j++) {
            f32 angle = c1 * (c2 * ((f32)j * c3));

            gWaveCosTable[j] = (f32)cos((f64)angle);
        }
    }

    item->pingPong = 0;
    memset(gWaveHeights, 0, sizeof(gWaveHeights));

    {
        s32 i;
        s32 idx;

        for (i = 0; i < 0x20; i++) {
            idx = (rand() % WAVE_ROWS) * WAVE_COLS;
            idx += rand() % WAVE_COLS;
            gWaveHeights[idx] = 1.0f;
        }
    }

    currentDrawingItem->func = waveTest_update;
}

// .text:0x00023B54 size:0x8BC
static inline f32 gridFrac(f32 x) {
    s32 n;

    if (x < 0.0f) {
        n = (s32)-x;
    } else {
        n = (s32)x;
    }
    n = n / 2 * 2;
    if (x < 0.0f) {
        x = x + (f32)(n + 2);
    } else {
        x = x - (f32)n;
    }
    return x;
}

void waveTest_update(void) {
    u16 rep;
    s32 row;
    s32 r;
    s32 c;
    f32 maxZ UNSET(0.0f); // these two are not set while the test is paused
    f32 minZ UNSET(0.0f);
    WaveTestScene *item = (WaveTestScene *)currentDrawingItem;

    for (row = 0; row < WAVE_ROW_COUNT; row++) {
        switch (row) {
        case WAVE_ROW_COLS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (item->cols == WAVE_TEST_MIN_GRID_SIZE) {
                        item->cols = GRID_COLS;
                    }
                    item->cols -= 1;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    if (item->cols == GRID_COLS) {
                        item->cols = WAVE_TEST_MIN_GRID_SIZE;
                    }
                    item->cols += 1;
                }
            }
            break;
        case WAVE_ROW_ROWS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (item->rows == WAVE_TEST_MIN_GRID_SIZE) {
                        item->rows = GRID_ROWS;
                    }
                    item->rows -= 1;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    if (item->rows == GRID_ROWS) {
                        item->rows = WAVE_TEST_MIN_GRID_SIZE;
                    }
                    item->rows += 1;
                }
            }
            break;
        case WAVE_ROW_PAUSED:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
                    item->paused = !item->paused;
                }
            }
            break;
        case WAVE_ROW_FAR_Z:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (item->farZ > 1.0f) {
                        item->farZ -= 1.0f;
                    }
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    if (item->farZ < 512.0f) {
                        item->farZ += 1.0f;
                    }
                }
            }
            break;
        case WAVE_ROW_NEAR_Z:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (item->nearZ > 1.0f) {
                        item->nearZ -= 1.0f;
                    }
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    if (item->nearZ < 512.0f) {
                        item->nearZ += 1.0f;
                    }
                }
            }
            break;
        case WAVE_ROW_WAVE_ON:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
                    item->waveOn = !item->waveOn;
                }
            }
            break;
        case WAVE_ROW_SPLASH_HEIGHT:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (item->splashHeight > 0.0f) {
                        item->splashHeight -= 0.001f;
                    }
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    if (item->splashHeight < 1.0f) {
                        item->splashHeight += 0.001f;
                    }
                }
            }
            break;
        case WAVE_ROW__20:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (item->_20 > 0.0f) {
                        item->_20 -= 0.001f;
                    }
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    if (item->_20 < 1.0f) {
                        item->_20 += 0.001f;
                    }
                }
            }
            break;
        }
    }

    rep = g_PadInput[0].rep;

    if (rep & INPUT_BUTTON_UP) {
        if (item->cursor == 0) {
            item->cursor = WAVE_ROW_COUNT;
        }
        item->cursor -= 1;
    } else if (rep & INPUT_BUTTON_DOWN) {
        item->cursor += 1;
        if (item->cursor == WAVE_ROW_COUNT) {
            item->cursor = 0;
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        currentDrawingItem->func = testMenu_init;
    } else if (rep & INPUT_BUTTON_A) {
        s32 idx;
        s32 i;

        for (i = 0; i < 0x10; i++) {
            idx = (rand() % WAVE_ROWS) * WAVE_COLS;
            idx += rand() % WAVE_COLS;
            gWaveHeights[idx] += item->splashHeight;
        }
    }

    charView_freeCamera(TEST_CAMERA);

    if (item->paused == FALSE) {
        item->visibleCols = waveTest_buildVisibleGrid(gTestProjMtx, gTestCamera.view,
            item->cols, item->rows, item->nearZ, item->farZ);

        if (item->waveOn != FALSE) {
            u8 pingFlag = item->pingPong;

            item->pingPong += 1;
            waveTest_stepHeights(WAVE_ROWS, WAVE_COLS, gWaveHeights + (1 - (pingFlag & 1)) * (WAVE_ROWS * WAVE_COLS),
                       gWaveHeights + (pingFlag & 1) * (WAVE_ROWS * WAVE_COLS), gWaveHeights + (1 - (pingFlag & 1)) * (WAVE_ROWS * WAVE_COLS));

            maxZ = (-100.0f);
            minZ = 100.0f;

            for (r = 0; r < item->rows; r++) {
                for (c = 0; c < item->visibleCols; c++) {
                    GridPoint *p = &gWaveGrid[r][c];
                    f32 x = p->x;
                    f32 z = p->z;
                    u8 ping = item->pingPong;
                    f32 u = 64.0f * gridFrac(x);
                    f32 v = gridFrac(z);
                    s32 idx = (s32)u;

                    idx += (s32)(16.0f * v) * WAVE_COLS;
                    p->y = ((f32 (*)[WAVE_ROWS * WAVE_COLS])gWaveHeights)[ping & 1][idx];

                    if (p->y < minZ) {
                        minZ = p->y;
                    } else if (p->y > maxZ) {
                        maxZ = p->y;
                    }
                }
            }
        } else {
            minZ = 0.0f;
            maxZ = minZ;

            for (r = 0; r < item->rows; r++) {
                for (c = 0; c < item->visibleCols; c++) {
                    gWaveGrid[r][c].y = minZ;
                }
            }
        }
    }

    waveTest_draw(maxZ, minZ, 10, 10, item->visibleCols, item->rows);
    item->frame += 1;
}

// .text:0x00023AD8 size:0x7C
void testScenes_initCamera(Mtx44 m, Vec *eye, Vec *target) {
    f32 zero = 0.0f;
    f32 z = (-10.0f);

    eye->x = zero;
    eye->y = zero;
    eye->z = z;
    target->x = zero;
    target->y = zero;
    target->z = zero;

    C_MTXFrustum(m, -FRUSTUM_HALF_HEIGHT, FRUSTUM_HALF_HEIGHT, 0.25f, (-0.25f),
        1.0f, 512.0f);
}

// .text:0x00023804 size:0x2D4
void waveTest_draw(f32 maxHeight, f32 minHeight, s32 arg0, s32 arg1, s32 cols, s32 rows) {
    s32 rowCount;

    GXSetProjection(gTestProjMtx, GX_PERSPECTIVE);
    GXClearVtxDesc();
    GXSetCullMode(GX_CULL_NONE);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXLoadPosMtxImm(gTestCamera.view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    rowCount = rows;
    while (--cols != 0) {
        rows = rowCount;
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, rowCount * 2);

        while (rows-- != 0) {
            GridPoint *p = &gWaveGrid[0][cols] + rows * GRID_COLS;

            GX_WRITE_F32(p[0].x);
            GX_WRITE_F32(p[0].y);
            GX_WRITE_F32(p[0].z);
            if (cols & 1) {
                GX_WRITE_U32(0xffffffff);
            } else {
                GX_WRITE_U32(0xffff);
            }

            GX_WRITE_F32(p[-1].x);
            GX_WRITE_F32(p[-1].y);
            GX_WRITE_F32(p[-1].z);
            if (cols & 1) {
                GX_WRITE_U32(0xffff);
            } else {
                GX_WRITE_U32(0xffffffff);
            }
        }
    }

    GXBegin(GX_LINESTRIP, GX_VTXFMT0, 8);

    GX_WRITE_F32((-25.0f));
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32((-25.0f));
    GX_WRITE_U32(0xff0000ff);

    GX_WRITE_F32((-25.0f));
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32(25.0f);
    GX_WRITE_U32(0xff0000ff);

    GX_WRITE_F32((-25.0f));
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32(25.0f);
    GX_WRITE_U32(0xffff);

    GX_WRITE_F32(25.0f);
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32(25.0f);
    GX_WRITE_U32(0xffff);

    GX_WRITE_F32(25.0f);
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32(25.0f);
    GX_WRITE_U32(0xff0000ff);

    GX_WRITE_F32(25.0f);
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32((-25.0f));
    GX_WRITE_U32(0xff0000ff);

    GX_WRITE_F32(25.0f);
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32((-25.0f));
    GX_WRITE_U32(0xffff);

    GX_WRITE_F32((-25.0f));
    GX_WRITE_F32(0.0f);
    GX_WRITE_F32((-25.0f));
    GX_WRITE_U32(0xffff);
}

// .text:0x00023098 size:0x76C
s32 waveTest_buildVisibleGrid(Mtx44 proj, Mtx view, s32 cols, s32 rows, f32 nearZ, f32 farZ) {
    Mtx44 m;
    Mtx inv;
    Vec ray[4];
    Vec base[4];
    Vec dir;
    Vec origin;
    f32 t[4];
    f32 d;
    f32 halfW0;
    f32 halfW1;
    f32 halfH0;
    f32 halfH1;
    f32 dy;
    s32 i;
    s32 k;
    s32 last;

    origin.x = 0.0f;
    origin.y = 0.0f;
    origin.z = 0.0f;
    dir.x = 0.0f;
    dir.y = -1.0f;
    dir.z = 0.0f;

    PSMTXMultVec(view, &origin, &origin);
    PSMTXMultVec(view, &dir, &dir);
    PSVECSubtract(&dir, &origin, &dir);
    PSVECNormalize(&dir, &dir);
    d = -PSVECDotProduct(&dir, &origin);

    base[0].y = 0.0f;
    ray[0].x = 0.0f;
    halfW0 = 640.0f * nearZ / 1280.0f / 2.0f;
    halfH0 = (f32)GAME_SCREEN_HEIGHT * nearZ / 1280.0f / 2.0f;
    nearZ = -nearZ;
    base[0].x = halfW0;
    ray[0].z = 0.0f;
    halfW1 = 640.0f * farZ / 1280.0f / 2.0f;
    base[1].x = halfW1;
    base[1].y = 0.0f;
    base[1].z = -farZ;
    ray[0].y = halfH0;
    base[0].z = nearZ;
    ray[1].x = 0.0f;
    base[2].x = halfW1;
    halfH1 = (f32)GAME_SCREEN_HEIGHT * farZ / 1280.0f / 2.0f;
    base[2].z = -farZ;
    ray[2].x = halfW0 - halfW1;
    ray[2].z = nearZ - base[2].z;
    ray[1].y = halfH1;
    base[3].x = halfW1;
    base[3].y = -halfH1;
    ray[2].y = halfH0 - halfH1;
    ray[1].z = 0.0f;
    base[2].y = halfH1;
    base[3].z = base[1].z;
    ray[3].x = halfW0 - halfW1;
    ray[3].y = -ray[2].y;
    ray[3].z = nearZ - base[3].z;

    for (i = 0; i < 4; i++) {
        t[i] = PSVECDotProduct(&dir, &ray[i]);
        if (t[i] == 0.0f) {
            ray[i].z = 0.0f;
        } else {
            t[i] = -(d + PSVECDotProduct(&dir, &base[i])) / t[i];
            PSVECScale(&ray[i], t[i], &ray[i]);
            PSVECAdd(&base[i], &ray[i], &ray[i]);
        }
        if (t[i] < 0.0f) {
            t[i] = -t[i];
        }
    }

    if (ray[2].z <= nearZ && ray[2].z >= -farZ && ray[3].z <= nearZ && ray[3].z >= -farZ) {
        memcpy(&ray[0], &ray[2], sizeof(Vec));
        memcpy(&ray[1], &ray[3], sizeof(Vec));
    } else if (!(t[0] <= 1.0f && t[1] <= 1.0f)) {
        if (t[0] <= 1.0f || t[1] <= 1.0f) {
            if (ray[2].z <= nearZ && ray[2].z >= -farZ) {
                memcpy(&ray[3], &ray[2], sizeof(Vec));
            }
            if (t[0] < 1.0f) {
                memcpy(&ray[1], &ray[3], sizeof(Vec));
            } else {
                memcpy(&ray[0], &ray[3], sizeof(Vec));
            }
        } else {
            return 0;
        }
    }

    PSMTXInverse(view, inv);

    PSMTXMultVec(inv, &ray[1], &ray[2]);
    last = rows - 1;
    gWaveGrid[last][0].x = ray[2].x;
    gWaveGrid[last][0].z = ray[2].z;
    ray[2].x = -ray[1].x;
    ray[2].y = ray[1].y;
    ray[2].z = ray[1].z;
    PSMTXMultVec(inv, &ray[2], &ray[2]);
    gWaveGrid[0][0].x = ray[2].x;
    gWaveGrid[0][0].z = ray[2].z;

    PSMTXMultVec(inv, &ray[0], &ray[2]);
    gWaveGrid[last][1].x = ray[2].x;
    gWaveGrid[last][1].z = ray[2].z;
    ray[2].x = -ray[0].x;
    ray[2].y = ray[0].y;
    ray[2].z = ray[0].z;
    PSMTXMultVec(inv, &ray[2], &ray[2]);
    gWaveGrid[0][1].x = ray[2].x;
    gWaveGrid[0][1].z = ray[2].z;

    PSMTX44Identity(m);
    memcpy(m, view, sizeof(Mtx));
    PSMTX44Concat(proj, m, m);
    C_MTX44Inverse(m, m);
    PSMTX44MultVec(proj, &ray[0], &ray[0]);
    PSMTX44MultVec(proj, &ray[1], &ray[1]);

    dy = ray[0].y - ray[1].y;
    if (dy < 0.0f) {
        dy = -dy;
    }

    cols = (f32)cols * (dy + 2.0f / (f32)cols) / 2.0f;
    if (cols < 2) {
        cols = 2;
    }

    k = cols - 1;
    gWaveGrid[0][k].x = gWaveGrid[0][1].x;
    gWaveGrid[0][k].z = gWaveGrid[0][1].z;
    gWaveGrid[last][k].x = gWaveGrid[last][1].x;
    gWaveGrid[last][k].z = gWaveGrid[last][1].z;

    PSVECSubtract(&ray[0], &ray[1], &ray[2]);

    while (--k != 0) {
        PSVECScale(&ray[2], (f32)k / (f32)(cols - 1), &ray[3]);
        PSVECAdd(&ray[1], &ray[3], &ray[3]);
        PSMTX44MultVec(m, &ray[3], &origin);
        gWaveGrid[last][k].x = origin.x;
        gWaveGrid[last][k].z = origin.z;
        ray[3].x = -ray[3].x;
        PSMTX44MultVec(m, &ray[3], &origin);
        gWaveGrid[0][k].x = origin.x;
        gWaveGrid[0][k].z = origin.z;
    }

    ray[0].y = 0.0f;
    ray[1].y = 0.0f;

    for (i = 0; i < cols; i++) {
        ray[0].x = gWaveGrid[0][i].x;
        ray[0].z = gWaveGrid[0][i].z;
        k = rows - 1;
        ray[1].x = gWaveGrid[k][i].x - gWaveGrid[0][i].x;
        ray[1].z = gWaveGrid[k][i].z - gWaveGrid[0][i].z;
        while (--k != 0) {
            PSVECScale(&ray[1], (f32)k / (f32)(rows - 1), &ray[2]);
            PSVECAdd(&ray[0], &ray[2], &ray[2]);
            gWaveGrid[k][i].x = ray[2].x;
            gWaveGrid[k][i].z = ray[2].z;
        }
    }

    return cols;
}

// .text:0x00022F4C size:0x14C
void waveTest_stepHeights(s32 n, s32 m, f32 *dst, f32 *src, f32 *other) {
    f64 wSq;
    f32 coeffNeighbor;
    f32 coeffCenter;
    s32 i;
    s32 j;

    wSq = (0.016666666666666666 * gWaveSpeed) / gWaveCellSize;
    wSq = wSq * wSq;
    coeffNeighbor = (f32)wSq;
    coeffCenter = (f32)(2.0 - 4.0 * wSq);

    for (i = 0; i < n; i++) {
        j = 0;
        while (j < m) {
            s32 t = i * m + j;
            f32 val = src[t];
            f32 prev = other[t];
            s32 right = (j + 1) % m;
            s32 left = (j + m - 1) % m;

            dst[t] = coeffCenter * val
                + coeffNeighbor * (src[right + i * m] + (src[left + i * m]
                    + (src[j + m * ((i + n - 1) % n)] + src[j + m * ((i + 1) % n)])))
                - prev;
            j++;
            dst[t] *= gWaveDamping;
        }
    }
}

// .text:0x00022DF4 size:0x158
void chainTest_setDefaults(ChainTestScene *scene) {
    scene->mass = 0.01f;
    scene->windStrength = 20.0f;
    scene->cursor = 0;
    scene->substeps = 10;
    scene->nodeCount = 10;
    scene->drawShadow = TRUE;
    scene->endFixed = FALSE;
    scene->drawLines = FALSE;

    ropeSetDefaults(&gChainRope);

    chainTest_resetRope(scene);
}

// .text:0x00022874 size:0x580
BOOL chainTest_editParams(ChainTestScene *unused) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem;
    s32 step;
    s32 row;
    u8 oldNodeCount;
    u16 rep;

    if (g_PadInput[0].hold & INPUT_TRIGGER_R) {
        step = 100;
    } else if (g_PadInput[0].triggerR >= 0x50) {
        step = 1;
    } else {
        step = 10;
    }

    for (row = 0; row < CHAIN_ROW_COUNT; row++) {
        switch (row) {
        case CHAIN_ROW_SUBSTEPS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->substeps -= 1;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->substeps += 1;
                }
                if (item->substeps == 0) {
                    item->substeps += 1;
                }
            }
            break;
        case CHAIN_ROW_NODE_COUNT:
            oldNodeCount = item->nodeCount;
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->nodeCount = oldNodeCount - 1;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->nodeCount = oldNodeCount + 1;
                }
                if (item->nodeCount < 2) {
                    item->nodeCount += 1;
                }
            }
            break;
        case CHAIN_ROW_REST_LENGTH:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainRope.restLength -= 0.001f * (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainRope.restLength += 0.001f * (f32)step;
                }
            }
            break;
        case CHAIN_ROW_MASS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->mass -= 0.01f * (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->mass += 0.01f * (f32)step;
                }
            }
            break;
        case CHAIN_ROW_STIFFNESS:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainRope.stiffness -= 0.01f * (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainRope.stiffness += 0.01f * (f32)step;
                }
            }
            break;
        case CHAIN_ROW_DAMPING:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainRope.damping -= 0.01f * (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainRope.damping += 0.01f * (f32)step;
                }
            }
            break;
        case CHAIN_ROW_FRICTION:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainRope.friction -= 0.01f * (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainRope.friction += 0.01f * (f32)step;
                }
            }
            break;
        case CHAIN_ROW_DRAG:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainRope.drag -= 0.0001f * (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainRope.drag += 0.0001f * (f32)step;
                }
            }
            break;
        case CHAIN_ROW_WIND_STRENGTH:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    item->windStrength -= (f32)step;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    item->windStrength += (f32)step;
                }
            }
            break;
        case CHAIN_ROW_DRAW_SHADOW:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
                    item->drawShadow = !item->drawShadow;
                }
            }
            break;
        case CHAIN_ROW_END_FIXED:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
                    item->endFixed = !item->endFixed;
                }
            }
            break;
        case CHAIN_ROW_SCALE_X:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainLinkScale[0] -= 0.125;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainLinkScale[0] += 0.125;
                }
            }
            break;
        case CHAIN_ROW_SCALE_Y:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainLinkScale[1] -= 0.125;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainLinkScale[1] += 0.125;
                }
            }
            break;
        case CHAIN_ROW_SCALE_Z:
            if (row == item->cursor) {
                rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    gChainLinkScale[2] -= 0.125;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gChainLinkScale[2] += 0.125;
                }
            }
            break;
        }
    }

    rep = g_PadInput[0].rep;

    if (rep & INPUT_BUTTON_UP) {
        if (item->cursor == 0) {
            item->cursor = CHAIN_ROW_COUNT;
        }
        item->cursor -= 1;
    } else if (rep & INPUT_BUTTON_DOWN) {
        item->cursor += 1;
        if (item->cursor == CHAIN_ROW_COUNT) {
            item->cursor = 0;
        }
    }

    return oldNodeCount != item->nodeCount;
}

// .text:0x00022644 size:0x230
void chainTest_init(void) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem;

    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    item->cursor = 0;

    chainTest_setDefaults((ChainTestScene *)currentDrawingItem);

    testScenes_initCamera(gTestProjMtx, &gTestCamera.eye, &gTestCamera.target);

    currentDrawingItem->func = chainTest_waitLoad;
}

/* ChainTestScene.cursor while chainTest_waitLoad runs: the load starts, then the scene waits for it. */
enum CHAIN_TEST_WAIT_STEP {
    CHAIN_TEST_START_LOAD,
    CHAIN_TEST_WAIT_LOAD,
};

// .text:0x000225B8 size:0x8C
void chainTest_waitLoad(void) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem;
    ChainTestScene *newItem;

    switch (item->cursor) {
    case CHAIN_TEST_START_LOAD:
        newItem = (ChainTestScene *)insertSceneTask(chainTest_loadTask, 1);
        newItem->cursor = 0;
        newItem->state = 0;
        item->cursor += 1;
        break;
    case CHAIN_TEST_WAIT_LOAD:
        if (item->state != 0) {
            item->func = chainTest_update;
        }
        break;
    }
}

static inline void updateChainLinks(RopeNode *nodes, s32 linkCount, Mtx view) {
    ActorObjectEntry *link;
    s32 j;

    j = CHAIN_ACTOR_COUNT;
    while (j-- != 0) {
        RopeNode *node;
        Mtx m;
        Vec diff;
        Vec v;
        Quaternion q1;
        Quaternion q2;

        link = &gChainActors->entries[j];
        node = &nodes[j];

        link->applyControl = linkCount > j;

        if (j < linkCount) {
            PSVECSubtract(&nodes[j + 1].pos, &node->pos, &diff);
            PSVECScale(&diff, 0.5f, &v);
            PSVECAdd(&node->pos, &v, &v);
            CTRLSetTranslation(&link->control, v.x, -v.y, v.z);

            if (PSVECMag(&diff)) {
                f32 angle1;

                PSVECNormalize(&diff, &diff);
                diff.y = -diff.y;

                angle1 = (f32)((3.141592502593994 * (2.5 + (f64)(j & 1))) / 6.0);

                v.x = 1.0f;
                v.y = 0.0f;
                v.z = 0.0f;

                C_QUATRotAxisRad(&q1, &v, angle1);

                {
                    f32 dot = PSVECDotProduct(&diff, &v);
                    f32 angle2 = (f32)acos(dot);
                    f32 mag2;

                    PSVECCrossProduct(&v, &diff, &v);
                    mag2 = PSVECMag(&v);

                    if (mag2) {
                        C_QUATRotAxisRad(&q2, &v, angle2);
                        PSQUATMultiply(&q2, &q1, &q1);
                    }
                }

                CTRLSetQuat(&link->control, q1.x, q1.y, q1.z, q1.w);
            }

            CTRLSetScale(&link->control, gChainLinkScale[0], gChainLinkScale[1], gChainLinkScale[2]);
            applyActorControl(link);
        }

        PSMTXTrans(m, 0.0f, 0.0f, 0.0f);
        PSMTXConcat(view, m, m);

        link->actor->drawFlags |= ACT_DRAW_ON_SCREEN | ACT_DRAW_SHADOW_VISIBLE;
    }

    drawActorObjectTable(gChainActors, view);
}

// .text:0x00021CE8 size:0x8D0
void chainTest_editUpdate(void) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem;
    Vec wind;
    RopeNode *chain;
    s32 i;

    if (chainTest_editParams(item) != 0 || (g_PadInput[0].trg & INPUT_BUTTON_A)) {
        chainTest_resetRope(item);
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        currentDrawingItem->func = chainTest_update;
    }

    if (item->endFixed != FALSE) {
        f32 windMul;
        s8 stickX;
        s8 substickY;
        s8 stickY;

        if (g_PadInput[3].triggerR >= 0x50) {
            windMul = 0.0001f * item->windStrength;
        } else {
            windMul = 0.00001f * item->windStrength;
        }

        chain = gChainNodes;
        stickX = g_PadInput[3].stickX;
        substickY = g_PadInput[3].substickY;
        stickY = g_PadInput[3].stickY;
        chain[item->nodeCount - 1].pos.x += (f32)stickX * windMul;
        chain[item->nodeCount - 1].pos.y += (f32)substickY * windMul;
        chain[item->nodeCount - 1].pos.z += (f32)stickY * windMul;

        memcpy(&chain[item->nodeCount - 1].prevPos, &chain[item->nodeCount - 1].pos, sizeof(Vec));

        wind.x = 0.0f;
        wind.y = 0.0f;
        wind.z = 0.0f;
    } else {
        u8 stickX = g_PadInput[3].stickX;
        u8 substickY = g_PadInput[3].substickY;
        u8 stickY = g_PadInput[3].stickY;
        f32 windDrag = item->windStrength;

        wind.x = windDrag * ((f32)(s8)stickX * gChainNodes[item->nodeCount - 1].mass);
        wind.y = windDrag * ((f32)(s8)substickY * gChainNodes[item->nodeCount - 1].mass);
        wind.z = windDrag * ((f32)(s8)stickY * gChainNodes[item->nodeCount - 1].mass);
    }

    ropeStep(&gChainRope, gChainNodes, item->nodeCount, &wind);

    GXSetProjection(gTestProjMtx, GX_PERSPECTIVE);
    GXClearVtxDesc();
    GXSetCullMode(GX_CULL_NONE);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXLoadPosMtxImm(gTestCamera.view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    chainTest_drawGrid();

    chainTest_drawLines(item);

    updateChainLinks(gChainNodes, item->nodeCount - 1, gTestCamera.view);
}

// .text:0x00021408 size:0x8E0
void chainTest_update(void) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem;
    Vec wind;
    RopeNode *chain;
    s32 i;

    if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        item->func = chainTest_editUpdate;
    } else if (g_PadInput[0].trg & INPUT_BUTTON_A) {
        chainTest_resetRope(item);
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        gChainActors = NULL;
        item->func = testMenu_init;
    }

    charView_freeCamera(TEST_CAMERA);

    if (item->endFixed != FALSE) {
        f32 windMul;
        s8 stickX;
        s8 substickY;
        s8 stickY;

        if (g_PadInput[3].triggerR >= 0x50) {
            windMul = 0.0001f * item->windStrength;
        } else {
            windMul = 0.00001f * item->windStrength;
        }

        chain = gChainNodes;
        stickX = g_PadInput[3].stickX;
        substickY = g_PadInput[3].substickY;
        stickY = g_PadInput[3].stickY;
        chain[item->nodeCount - 1].pos.x += (f32)stickX * windMul;
        chain[item->nodeCount - 1].pos.y += (f32)substickY * windMul;
        chain[item->nodeCount - 1].pos.z += (f32)stickY * windMul;

        memcpy(&chain[item->nodeCount - 1].prevPos, &chain[item->nodeCount - 1].pos, sizeof(Vec));

        wind.x = 0.0f;
        wind.y = 0.0f;
        wind.z = 0.0f;
    } else {
        u8 stickX = g_PadInput[3].stickX;
        u8 substickY = g_PadInput[3].substickY;
        u8 stickY = g_PadInput[3].stickY;
        f32 windDrag = item->windStrength;

        wind.x = windDrag * ((f32)(s8)stickX * gChainNodes[item->nodeCount - 1].mass);
        wind.y = windDrag * ((f32)(s8)substickY * gChainNodes[item->nodeCount - 1].mass);
        wind.z = windDrag * ((f32)(s8)stickY * gChainNodes[item->nodeCount - 1].mass);
    }

    ropeStep(&gChainRope, gChainNodes, item->nodeCount, &wind);

    GXSetProjection(gTestProjMtx, GX_PERSPECTIVE);
    GXClearVtxDesc();
    GXSetCullMode(GX_CULL_NONE);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXLoadPosMtxImm(gTestCamera.view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    chainTest_drawGrid();

    chainTest_drawLines(item);

    if (gChainActors != NULL) {
        updateChainLinks(gChainNodes, item->nodeCount - 1, gTestCamera.view);
    }
}

// .text:0x00021298 size:0x170
void chainTest_drawLines(ChainTestScene *scene) {
    s32 i;
    RopeNode *entry;

    if (scene->drawShadow != FALSE) {
        GXBegin(GX_LINESTRIP, GX_VTXFMT0, (scene->nodeCount - 1) * 2);

        i = scene->nodeCount;
        while (--i != 0) {
            entry = &gChainNodes[i];

            GX_WRITE_F32(entry->pos.x);
            GX_WRITE_F32(0.0f);
            GX_WRITE_F32(entry->pos.z);
            GX_WRITE_U32(0x80);

            GX_WRITE_F32(entry[-1].pos.x);
            GX_WRITE_F32(0.0f);
            GX_WRITE_F32(entry[-1].pos.z);
            GX_WRITE_U32(0x80);
        }
    }

    if (scene->drawLines != FALSE) {
        GXBegin(GX_LINESTRIP, GX_VTXFMT0, (scene->nodeCount - 1) * 2);

        i = scene->nodeCount;
        while (--i != 0) {
            u32 color;

            entry = &gChainNodes[i];

            GX_WRITE_F32(entry->pos.x);
            GX_WRITE_F32(-entry->pos.y);
            GX_WRITE_F32(entry->pos.z);
            color = gChainLineColors[i % 6];
            GX_WRITE_U32(color);

            GX_WRITE_F32(entry[-1].pos.x);
            GX_WRITE_F32(-entry[-1].pos.y);
            GX_WRITE_F32(entry[-1].pos.z);
            GX_WRITE_U32(color);
        }
    }
}

// .text:0x00021180 size:0x118
void chainTest_resetRope(ChainTestScene *scene) {
    f32 one = 1.0f;
    f32 perSubstep;
    f32 two = 2.0f;
    f32 timeStep;
    f32 twoSteps;
    f32 timeStepSq;
    f32 velScale;
    u8 nodeCount;

    gChainRope.substeps = scene->substeps;
    perSubstep = one / (f32)gChainRope.substeps;
    timeStep = perSubstep / 60.0f;
    twoSteps = two * timeStep;
    gChainRope.timeStep = timeStep;
    timeStepSq = timeStep * timeStep;
    velScale = one / twoSteps;
    gChainRope.timeStepSq = timeStepSq;
    gChainRope.velScale = velScale;

    if (g_PadInput[0].hold & INPUT_BUTTON_X) {
        gChainRope.substeps = 1;
    }

    nodeCount = scene->nodeCount;
    ropeInit(nodeCount, &gChainRope, gChainNodes, 0.2f, scene->mass);

    {
        s32 last = scene->nodeCount - 1;

        gChainEndPos.x = gChainNodes[last].pos.x;
        gChainEndPos.y = gChainNodes[last].pos.y;
        gChainEndPos.z = gChainNodes[last].pos.z;
        gChainNodes[last].pinned = scene->endFixed;
    }
}

// .text:0x00021040 size:0x140
void chainTest_drawGrid(void) {
    s32 i;

    GXBegin(GX_LINES, GX_VTXFMT0, 0x2c);

    for (i = 0; i < 11; i++) {
        u32 color = 0xFFFFFFFF;

        if (i == 5) {
            color = 0xFF0000FF;
        }

        GX_WRITE_F32((f32)((i - 5) * 10));
        GX_WRITE_F32(0.0f);
        GX_WRITE_F32(-50.0f);
        GX_WRITE_U32(color);

        GX_WRITE_F32((f32)((i - 5) * 10));
        GX_WRITE_F32(0.0f);
        GX_WRITE_F32(50.0f);
        GX_WRITE_U32(color);

        if (i == 5) {
            color = 0x00FF00FF;
        }

        GX_WRITE_F32(-50.0f);
        GX_WRITE_F32(0.0f);
        GX_WRITE_F32((f32)((i - 5) * 10));
        GX_WRITE_U32(color);

        GX_WRITE_F32(50.0f);
        GX_WRITE_F32(0.0f);
        GX_WRITE_F32((f32)((i - 5) * 10));
        GX_WRITE_U32(color);
    }
}

/* States of chainTest_loadModel. */
enum CHAIN_MODEL_LOAD_STATE {
    CHAIN_MODEL_LOAD_START,
    CHAIN_MODEL_LOAD_WAIT_DISK,
};

// .text:0x00020F8C size:0xB4
void chainTest_loadModel(void) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem->currentDrawingItem;

    switch (currentDrawingItem->state) {
    case CHAIN_MODEL_LOAD_START:
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }
        item->modelFile = ARAMTransfer(chainModelFileDescriptorDebug, 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->state += 1;
        break;
    case CHAIN_MODEL_LOAD_WAIT_DISK:
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }
        item->state = SCENE_STATE_DONE;
        break;
    }
}

// .text:0x00020E00 size:0x18C
void chainTest_setupModel(ChainTestScene *scene) {
    u16 j;
    GXColor lightColor = {0x80, 0x80, 0xFF, 0xFF};
    GXColor color;
    ChainModelFile *file;
    u32 layoutOffset;
    u32 geoOffset;
    u8 *layout;
    u8 *geo;

    LITAlloc(&gChainLight);
    LITInitAttn(gChainLight, 1.0f, 0.0f, 0.0f,
                1.0f, 0.0f, 0.0f);
    LITInitPos(gChainLight, 5.0f, 5.0f, 5.0f);
    LITInitDir(gChainLight, 0.0f, 0.0f, 0.0f);

    color = lightColor;
    LITInitColor(gChainLight, color);

    file = scene->modelFile;
    layoutOffset = file->layoutOffset;
    geoOffset = file->geometryOffset;
    layout = (u8 *)file + layoutOffset;
    geo = (u8 *)file + geoOffset;

    // Cast: ActorObjectInitTable takes one count argument; this call passes three.
#ifdef __MWERKS__
    gChainActors = ((void *(*)(s32, u32, void *))ActorObjectInitTable)(CHAIN_ACTOR_COUNT, layoutOffset, file);
#else
    gChainActors = ActorObjectInitTable(CHAIN_ACTOR_COUNT);
#endif

    LoadActorLayout(layout);
    convertGeometryAndSknHeader(geo, 0);
    haveActLayoutPointToGeoHeader(layout, geo);

    for (j = 0; j < CHAIN_ACTOR_COUNT; j++) {
        initActorObjectEntry(gChainActors, j, j, layout, 0, 0);
        ACTSetBoundsBone(gChainActors->entries[j].actor, 0);
        storeActorDrawArgs(&gChainActors->entries[j], 1, gChainLight);
    }
}

// .text:0x00020DC8 size:0x38
void chainTest_startLoad(void) {
    ChainTestScene *item = (ChainTestScene *)insertSceneTask(chainTest_loadTask, 1);

    item->cursor = 0;
    item->state = 0;
}

/* States of chainTest_loadTask, held in its cursor. */
enum CHAIN_LOAD_STATE {
    CHAIN_LOAD_START_MODEL,
    CHAIN_LOAD_WAIT_MODEL,
};

// .text:0x00020BD8 size:0x1F0
void chainTest_loadTask(void) {
    ChainTestScene *item = (ChainTestScene *)currentDrawingItem;
    u8 state = item->cursor;

    switch (state) {
    case CHAIN_LOAD_START_MODEL: {
        ChainTestScene *newItem = (ChainTestScene *)insertSceneTask(chainTest_loadModel, 1);

        newItem->state = 0;
        item->cursor += 1;
        break;
    }
    case CHAIN_LOAD_WAIT_MODEL: {
        if (item->state != 0) {
            chainTest_setupModel(item);

            item->parent->state = SCENE_STATE_DONE;
            removeCurrentDrawingItem();
        }
        break;
    }
    }
}

// .text:0x00020950 size:0x288
void chainTest_drawLinks(RopeNode *nodes, s32 linkCount, Mtx view) {
    ActorObjectEntry *link;
    s32 j;

    j = CHAIN_ACTOR_COUNT;
    while (j-- != 0) {
        RopeNode *node;
        Mtx m;
        Vec diff;
        Vec v;
        Quaternion q1;
        Quaternion q2;

        link = &gChainActors->entries[j];
        node = &nodes[j];

        link->applyControl = linkCount > j;

        if (j < linkCount) {
            PSVECSubtract(&nodes[j + 1].pos, &node->pos, &diff);
            PSVECScale(&diff, 0.5f, &v);
            PSVECAdd(&node->pos, &v, &v);
            CTRLSetTranslation(&link->control, v.x, -v.y, v.z);

            if (PSVECMag(&diff)) {
                f32 angle1;

                PSVECNormalize(&diff, &diff);
                diff.y = -diff.y;

                angle1 = (f32)((3.141592502593994 * (2.5 + (f64)(j & 1))) / 6.0);

                v.x = 1.0f;
                v.y = 0.0f;
                v.z = 0.0f;

                C_QUATRotAxisRad(&q1, &v, angle1);

                {
                    f32 dot = PSVECDotProduct(&diff, &v);
                    f32 angle2 = (f32)acos(dot);
                    f32 mag2;

                    PSVECCrossProduct(&v, &diff, &v);
                    mag2 = PSVECMag(&v);

                    if (mag2) {
                        C_QUATRotAxisRad(&q2, &v, angle2);
                        PSQUATMultiply(&q2, &q1, &q1);
                    }
                }

                CTRLSetQuat(&link->control, q1.x, q1.y, q1.z, q1.w);
            }

            CTRLSetScale(&link->control, gChainLinkScale[0], gChainLinkScale[1], gChainLinkScale[2]);
            applyActorControl(link);
        }

        PSMTXTrans(m, 0.0f, 0.0f, 0.0f);
        PSMTXConcat(view, m, m);

        link->actor->drawFlags |= ACT_DRAW_ON_SCREEN | ACT_DRAW_SHADOW_VISIBLE;
    }

    drawActorObjectTable(gChainActors, view);
}

// .text:0x00020890 size:0xC0
void texTest_setupProjection(void) {
    f32 c = 0.0f;

    C_MTXOrtho(gTestProjMtx, c, (f32)GAME_SCREEN_HEIGHT, c,
        640.0f, 0.5f, (-1.0f));
    GXSetProjection(gTestProjMtx, GX_ORTHOGRAPHIC);

    {
        Mtx m;

        PSMTXIdentity(m);
        GXLoadPosMtxImm(m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXLoadTexMtxImm(m, GX_TEXMTX0, GX_MTX2x4);
    }

    setGXPerfOverlayEnabled(3);
    setGXPerfCounter(0, 0x20);
    setGXPerfCounter(1, 0);
}

// .text:0x000207D4 size:0xBC
void texTest_setupVtxFormat(void) {
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 8);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
}

// .text:0x00020640 size:0x194
void texTest_setupTevStages(TexTestScene *scene, u32 *entries) {
    s32 i;

    GXSetNumTevStages(scene->layerCount);
    GXSetNumTexGens(scene->layerCount);

    for (i = 0; i < scene->layerCount; i++) {
        u32 entry;

        GXSetTexCoordGen2(i, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);

        if (i != 0) {
            GXSetTevColorIn(i, GX_CC_CPREV, GX_CC_TEXC, GX_CC_RASA, GX_CC_ZERO);
            GXSetTevColorOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
            GXSetTevAlphaOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        } else {
            GXSetTevColorIn(i, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
            GXSetTevColorOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
            GXSetTevAlphaOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        }

        entry = entries[i];
        {
            u32 tlutIdx = entry & ~TEX_TEST_HAS_TLUT;

            GXLoadTexObj(&gTexTestTexObjs[entry], i);

            if (entry & TEX_TEST_HAS_TLUT) {
                GXLoadTlut(&gTexTestTlutObjs[tlutIdx], i);
            }
        }
    }
}

// .text:0x0002051C size:0x124
s32 texTest_initTexObj(TextureBody *tex, GXTexObj *texObj, GXTlutObj *tlutObj, u32 tlutName) {
    u8 minLOD = tex->minLOD;
    u8 maxLOD = tex->maxLOD;
    s32 useMip = (minLOD != maxLOD);

    if (tex->tlut != 0) {
        GXInitTexObjCI(texObj, tex->pixels, tex->width, tex->height,
            tex->gxFormat, tex->wrapS, tex->wrapT, useMip, tlutName);
        GXInitTlutObj(tlutObj, tex->tlut, tex->tlutFormat, tex->tlutEntries);
    } else {
        GXInitTexObj(texObj, tex->pixels, tex->width, tex->height,
            tex->gxFormat, tex->wrapS, tex->wrapT, useMip);
    }

    GXInitTexObjLOD(texObj, tex->minFilter, tex->magFilter, (f32)tex->minLOD, (f32)tex->maxLOD,
        tex->lodBias, 0, 0, 0);

    return !!tex->tlut;
}

// .text:0x0002040C size:0x110
void texTest_init(void) {
    f32 c = 0.0f;
    TexTestScene *item = (TexTestScene *)currentDrawingItem;

    item->quadCount = 0;
    item->tileSize = 0;
    item->_24 = 0;
    item->mode = TEX_TEST_TILES;
    item->cursor = 0;
    item->layerCount = 1;

    C_MTXOrtho(gTestProjMtx, c, (f32)GAME_SCREEN_HEIGHT, c,
        640.0f, 0.5f, (-1.0f));
    GXSetProjection(gTestProjMtx, GX_ORTHOGRAPHIC);

    {
        Mtx m;

        PSMTXIdentity(m);
        GXLoadPosMtxImm(m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXLoadTexMtxImm(m, GX_TEXMTX0, GX_MTX2x4);
    }

    setGXPerfOverlayEnabled(3);
    setGXPerfCounter(0, 0x20);
    setGXPerfCounter(1, 0);
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    currentDrawingItem->func = texTest_load;
}

// .text:0x000202A4 size:0x168
void texTest_update(void) {
    TexTestScene *item = (TexTestScene *)currentDrawingItem;

    drawGXPerfOverlay();
    gTexTestInputFuncs[item->mode](item);

    if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        u32 colorWord = BE32(0x11775500);

        GXSetCopyClear(*(GXColor *)&colorWord, 0xffffff);
        currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
    }

    selectGXPerfCounters();
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 8);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);

    gTexTestDrawFuncs[item->mode](item);

    readGXPerfMetrics();
}

/* TexTestScene.cursor while texTest_load runs */
enum TEX_TEST_LOAD_STATE {
    TEX_TEST_LOAD_START_FILE,
    TEX_TEST_LOAD_WAIT_FILE,
};

// .text:0x0002004C size:0x258
void texTest_load(void) {
    u32 i;
    TexTestScene *item = (TexTestScene *)currentDrawingItem;
    u32 indices[9] = {5, 6, 7, 8, 9, 0xd, 0x60, 0x61, 0x55};

    switch (item->cursor) {
    case TEX_TEST_LOAD_START_FILE: {
        item->file = ARAMTransfer(TexTestStadiumFiles_debug, 0, DISK_LOAD_DECOMPRESS, 0);
        item->cursor += 1;
        break;
    }
    case TEX_TEST_LOAD_WAIT_FILE: {
        StadiumFile *file;

        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }

        file = item->file;
        item->textures = (TextureHeader *)((u8 *)file + (u32)file->textures);
        convertTextureHeader(item->textures);

        for (i = 0; i < TEX_TEST_TEXTURE_COUNT; i++) {
            gTexTestTextures[i] = i;

            if (texTest_initTexObj((TextureBody *)&item->textures->records[indices[i]], &gTexTestTexObjs[i],
                           &gTexTestTlutObjs[i], i)) {
                gTexTestTextures[i] |= TEX_TEST_HAS_TLUT;
            }
        }

        item->cursor = 0;
        currentDrawingItem->func = texTest_update;
        break;
    }
    }
}

// .text:0x0001FD78 size:0x2D4
void texTest_editTiles(TexTestScene *item) {
    u32 step = (g_PadInput[0].hold & INPUT_TRIGGER_R) ? 0x64 : 1;
    s32 i;

    for (i = 0; i < TEX_TILES_ROW_COUNT; i++) {
        u8 sel = item->cursor;

        switch (i) {
        case TEX_TILES_ROW_MODE:
            if (i == sel) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    if (item->mode == TEX_TEST_TILES) {
                        item->mode = TEX_TEST_MODE_COUNT;
                    }
                    item->mode -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    item->mode += 1;
                    if (item->mode == TEX_TEST_MODE_COUNT) {
                        item->mode = TEX_TEST_TILES;
                    }
                }
            }
            break;
        case TEX_TILES_ROW_PERF_COUNTER_0: {
            s32 delta = getGXPerfCounter(0);

            if (i == item->cursor) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    delta -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    delta += 1;
                }
                setGXPerfCounter(0, delta);
            }
            break;
        }
        case TEX_TILES_ROW_PERF_COUNTER_1: {
            s32 delta = getGXPerfCounter(1);

            if (i == item->cursor) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    delta -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    delta += 1;
                }
                setGXPerfCounter(1, delta);
            }
            break;
        }
        case TEX_TILES_ROW_QUAD_COUNT:
            if (i == sel) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    if (item->quadCount <= step) {
                        item->quadCount = 0;
                    } else {
                        item->quadCount -= step;
                    }
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    item->quadCount += step;
                    if (item->quadCount > TEX_TEST_MAX_QUADS) {
                        item->quadCount = TEX_TEST_MAX_QUADS;
                    }
                }
            }
            break;
        case TEX_TILES_ROW_TILE_SIZE:
            if (i == sel) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    item->tileSize -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    item->tileSize += 1;
                }
            }
            break;
        case TEX_TILES_ROW_LAYER_COUNT:
            if (i == sel) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    if (item->layerCount > 1) {
                        item->layerCount -= 1;
                    }
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    if (item->layerCount < TEX_TEST_MAX_LAYERS) {
                        item->layerCount += 1;
                    }
                }
            }
            break;
        }
    }

    {
        u16 btn = g_PadInput[0].rep;

        if (btn & INPUT_BUTTON_UP) {
            if (item->cursor == 0) {
                item->cursor = TEX_TILES_ROW_COUNT;
            }
            item->cursor -= 1;
        } else if (btn & INPUT_BUTTON_DOWN) {
            item->cursor += 1;
            if (item->cursor == TEX_TILES_ROW_COUNT) {
                item->cursor = 0;
            }
        }
    }
}

// .text:0x0001F900 size:0x478
void texTest_drawTiles(TexTestScene *item) {
    s32 n;

    for (n = 0; n < item->quadCount; n++) {
        s32 cell = (n % 480) % 48;
        s32 xIdx = cell % 8;
        s32 yIdx = cell / 8;
        u32 entries[TEX_TEST_MAX_LAYERS];
        s32 i;

        for (i = 0; i < item->layerCount; i++) {
            entries[i] = gTexTestTextures[(xIdx + yIdx) % TEX_TEST_TEXTURE_COUNT];
        }

        GXSetNumTevStages(item->layerCount);
        GXSetNumTexGens(item->layerCount);

        for (i = 0; i < item->layerCount; i++) {
            u32 idx;

            GXSetTexCoordGen2(i, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);

            if (i != 0) {
                GXSetTevColorIn(i, GX_CC_CPREV, GX_CC_TEXC, GX_CC_RASA, GX_CC_ZERO);
                GXSetTevColorOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
                GXSetTevAlphaOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            } else {
                GXSetTevColorIn(i, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
                GXSetTevColorOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
                GXSetTevAlphaOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            }

            idx = entries[i] & ~TEX_TEST_HAS_TLUT;
            GXLoadTexObj(&gTexTestTexObjs[idx], i);
            if ((entries[i] & TEX_TEST_HAS_TLUT) != 0) {
                GXLoadTlut(&gTexTestTlutObjs[idx], i);
            }
        }

        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        {
            GXPosition3f32((f32)(xIdx * item->tileSize), (f32)(yIdx * item->tileSize), 0.0f);
            GX_WRITE_U32(-128);
            GX_WRITE_U16(0);
            GX_WRITE_U16(0);

            GXPosition3f32((f32)(xIdx * item->tileSize), (f32)(yIdx * item->tileSize + item->tileSize), 0.0f);
            GX_WRITE_U32(-128);
            GX_WRITE_U16(0);
            GX_WRITE_U16(0x100);

            GXPosition3f32((f32)(xIdx * item->tileSize + item->tileSize), (f32)(yIdx * item->tileSize + item->tileSize), 0.0f);
            GX_WRITE_U32(-128);
            GX_WRITE_U16(0x100);
            GX_WRITE_U16(0x100);

            GXPosition3f32((f32)(xIdx * item->tileSize + item->tileSize), (f32)(yIdx * item->tileSize), 0.0f);
            GX_WRITE_U32(-128);
            GX_WRITE_U16(0x100);
            GX_WRITE_U16(0);
        }
    }
}

// texTest_setupTevStages's body, except entries[i] is re-read for the palette test: the copy
// inlined into texTest_drawFullScreen differs from the standalone function in that one load.
static inline void setupTevStages(TexTestScene *scene, u32 *entries) {
    s32 i;

    GXSetNumTevStages(scene->layerCount);
    GXSetNumTexGens(scene->layerCount);

    for (i = 0; i < scene->layerCount; i++) {
        u32 entry;

        GXSetTexCoordGen2(i, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);

        if (i != 0) {
            GXSetTevColorIn(i, GX_CC_CPREV, GX_CC_TEXC, GX_CC_RASA, GX_CC_ZERO);
            GXSetTevColorOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
            GXSetTevAlphaOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        } else {
            GXSetTevColorIn(i, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
            GXSetTevColorOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
            GXSetTevAlphaOp(i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        }

        entry = entries[i];
        {
            u32 tlutIdx = entry & ~TEX_TEST_HAS_TLUT;

            GXLoadTexObj(&gTexTestTexObjs[entry], i);

            if (entries[i] & TEX_TEST_HAS_TLUT) {
                GXLoadTlut(&gTexTestTlutObjs[tlutIdx], i);
            }
        }
    }
}

// .text:0x0001F618 size:0x2E8
void texTest_drawFullScreen(TexTestScene *item) {
    s32 outerCount = item->quadCount;

    while (outerCount-- != 0) {
        u32 entries[1];

        entries[0] = outerCount % 4;

        setupTevStages(item, entries);

        GXBegin(GX_QUADS, GX_VTXFMT0, 4);

        GXPosition3f32(0.0f, 0.0f, 0.5f - 0.0001f * (f32)outerCount);
        GXColor1u32(0xFFFFFF80);
        GXTexCoord2u16(0, 0);

        GXPosition3f32(0.0f, (f32)GAME_SCREEN_HEIGHT, 0.5f - 0.0001f * (f32)outerCount);
        GXColor1u32(0xFFFFFF80);
        GXTexCoord2u16(0, 0x100);

        GXPosition3f32(640.0f, (f32)GAME_SCREEN_HEIGHT, 0.5f - 0.0001f * (f32)outerCount);
        GXColor1u32(0xFFFFFF80);
        GXTexCoord2u16(0x100, 0x100);

        GXPosition3f32(640.0f, 0.0f, 0.5f - 0.0001f * (f32)outerCount);
        GXColor1u32(0xFFFFFF80);
        GXTexCoord2u16(0x100, 0);
    }
}

// .text:0x0001F418 size:0x200
void texTest_editFullScreen(TexTestScene *item) {
    s32 i;

    for (i = 0; i < TEX_FULL_ROW_COUNT; i++) {
        u8 sel = item->cursor;

        switch (i) {
        case TEX_FULL_ROW_MODE:
            if (i == sel) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    if (item->mode == TEX_TEST_TILES) {
                        item->mode = TEX_TEST_MODE_COUNT;
                    }
                    item->mode -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    item->mode += 1;
                    if (item->mode == TEX_TEST_MODE_COUNT) {
                        item->mode = TEX_TEST_TILES;
                    }
                }
            }
            break;
        case TEX_FULL_ROW_PERF_COUNTER_0: {
            s32 delta = getGXPerfCounter(0);

            if (i == item->cursor) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    delta -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    delta += 1;
                }
                setGXPerfCounter(0, delta);
            }
            break;
        }
        case TEX_FULL_ROW_PERF_COUNTER_1: {
            s32 delta = getGXPerfCounter(1);

            if (i == item->cursor) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    delta -= 1;
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    delta += 1;
                }
                setGXPerfCounter(1, delta);
            }
            break;
        }
        case TEX_FULL_ROW_QUAD_COUNT:
            if (i == sel) {
                u16 btn = g_PadInput[0].rep;

                if (btn & INPUT_BUTTON_LEFT) {
                    if (item->quadCount != 0) {
                        item->quadCount -= 1;
                    }
                } else if (btn & INPUT_BUTTON_RIGHT) {
                    item->quadCount += 1;
                }
            }
            break;
        }
    }

    {
        u16 btn = g_PadInput[0].rep;

        if (btn & INPUT_BUTTON_UP) {
            if (item->cursor == 0) {
                item->cursor = TEX_FULL_ROW_COUNT;
            }
            item->cursor -= 1;
        } else if (btn & INPUT_BUTTON_DOWN) {
            item->cursor += 1;
            if (item->cursor == TEX_FULL_ROW_COUNT) {
                item->cursor = 0;
            }
        }
    }
}

// .text:0x0001F2D8 size:0x140
void testMenu_initBodySim(void) {

    dbgCam_init(&gBodySimCamera);

    currentDrawingItem->func = testMenu_updateBodySim;
    BODY_SIM_SCENE->flags = 0;
    BODY_SIM_SCENE->mode = BODY_SIM_MODE_FORCE;
    BODY_SIM_SCENE->length = 2.0f;
    BODY_SIM_SCENE->center = 0.2f;
    BODY_SIM_SCENE->radius = 0.2f;
    BODY_SIM_SCENE->mass = 1.0f;
    BODY_SIM_SCENE->drag = 1.0f;

    {
        BodySimScene *cur;

        rodInitY(&gBodySimRod, BODY_SIM_SCENE->length, BODY_SIM_SCENE->center,
            BODY_SIM_SCENE->radius, BODY_SIM_SCENE->mass);
        cur = BODY_SIM_SCENE;
        gBodySimRod.drag = -cur->drag;
        gBodySimRod.pos.y += 2.0f;
        cur->flags &= ~BODY_SIM_DRAW_ROD;
        BODY_SIM_SCENE->flags |= BODY_SIM_DRAW_ROD;
    }
    currentDrawingItem->state = 0;

    gBodySimForce.point = 0.0f;
    gBodySimForce.force.x = 0.0f;
    gBodySimForce.force.y = 0.0f;
    gBodySimForce.force.z = 0.0f;
}

// .text:0x0001F23C size:0x9C
void bodySim_reset(RigidBody *rod) {
    BodySimScene *item = BODY_SIM_SCENE;

    rodInitY(&gBodySimRod, item->length, item->center, item->radius,
        item->mass);

    rod->drag = -BODY_SIM_SCENE->drag;
    rod->pos.y += 2.0f;
    BODY_SIM_SCENE->flags &= ~BODY_SIM_DRAW_ROD;
    BODY_SIM_SCENE->flags |= BODY_SIM_DRAW_ROD;
}

// .text:0x0001F05C size:0x1E0
void testMenu_updateBodySim(void) {
    BodySimScene *item = BODY_SIM_SCENE;

    if (item->flags & BODY_SIM_MENU) {
        s16 newState = bodySim_handleMenu(item->state, g_PadInput[0].hold, g_PadInput[0].trg,
                                   g_PadInput[0].rep);

        currentDrawingItem->state = newState;
    } else {
        dbgCam_control(&gBodySimCamera, g_PadInput[0].hold, g_PadInput[0].trg,
                    g_PadInput[0].rep, (DbgCamInput *)&g_PadInput[0].stickX);
    }

    if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        item = BODY_SIM_SCENE;

        if (item->flags & BODY_SIM_MENU) {
            item->func = testMenu_init;
        } else {
            item->flags ^= BODY_SIM_MENU;
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        item = BODY_SIM_SCENE;
        item->flags ^= BODY_SIM_MENU;
    }

    dbgCam_updateMatrices(&gBodySimCamera);
    item = BODY_SIM_SCENE;

    switch (item->mode) {
    case BODY_SIM_MODE_FORCE:
        if (item->flags & BODY_SIM_APPLY_FORCE) {
            item->flags ^= BODY_SIM_APPLY_FORCE;

            {
                Vec force;

                force.x = gBodySimForce.force.x;
                force.y = gBodySimForce.force.y;
                force.z = gBodySimForce.force.z;
                rodApplyForce(&gBodySimRod, &force, gBodySimForce.point);
            }
        }

        rodStepBounce(&gBodySimRod);
        break;
    }

    item = BODY_SIM_SCENE;

    if (item->flags & BODY_SIM_MENU) {
        void (*fn)(s16) = gBodySimDrawFuncs[item->mode];

        fn((s16)(item->state - BODY_SIM_ROW_COUNT));
    }

    dbgCam_load(&gBodySimCamera, 0);
    debugDrawGrid(0x14, 0x14, 1.0f);
    item = BODY_SIM_SCENE;

    if (item->flags & BODY_SIM_DRAW_ROD) {
        bodySim_drawRod(&gBodySimRod);
    }
}

// .text:0x0001EFF4 size:0x68
void bodySim_draw(void) {
    dbgCam_load(&gBodySimCamera, 0);
    debugDrawGrid(0x14, 0x14, 1.0f);

    if (BODY_SIM_SCENE->flags & BODY_SIM_DRAW_ROD) {
        bodySim_drawRod(&gBodySimRod);
    }
}

// .text:0x0001E90C size:0x6E8
s16 bodySim_handleMenu(s16 row, u16 hold, u16 trg, u16 rep) {
    BodySimScene *item = BODY_SIM_SCENE;
    f32 length = item->length;
    f32 center = item->center;
    f32 radius = item->radius;
    f32 mass = item->mass;
    f32 drag = item->drag;
    s16 newRow = gBodySimEditFuncs[item->mode]((s16)(row - BODY_SIM_ROW_COUNT), hold, trg, rep) + BODY_SIM_ROW_COUNT;

    if (row != newRow) {
        s32 rowCount = gBodySimParamCounts[BODY_SIM_SCENE->mode] + BODY_SIM_ROW_COUNT;
        row = (newRow + rowCount) % rowCount;
    } else if (trg & INPUT_BUTTON_A) {
        switch (row) {
        case BODY_SIM_ROW_MODE:
            break;
        case BODY_SIM_ROW_RESET: {
            BodySimScene *cur;

            rodInitY(&gBodySimRod, BODY_SIM_SCENE->length, BODY_SIM_SCENE->center,
                BODY_SIM_SCENE->radius, BODY_SIM_SCENE->mass);
            cur = BODY_SIM_SCENE;
            {
                f32 z = -cur->drag;

                gBodySimRod.pos.y += 2.0f;
                gBodySimRod.drag = z;
            }
            cur->flags &= ~BODY_SIM_DRAW_ROD;
            BODY_SIM_SCENE->flags |= BODY_SIM_DRAW_ROD;
            break;
        }
        case BODY_SIM_ROW_APPLY:
            BODY_SIM_SCENE->flags ^= BODY_SIM_APPLY_FORCE;
            break;
        case BODY_SIM_ROW_LENGTH:
            break;
        }
    } else if (rep & INPUT_BUTTON_LEFT) {
        switch (row) {
        case BODY_SIM_ROW_MODE:
            BODY_SIM_SCENE->mode = (BODY_SIM_SCENE->mode + BODY_SIM_MODE_LIMIT - 1) % BODY_SIM_MODE_LIMIT;
            break;
        case BODY_SIM_ROW_LENGTH:
            length = stepClampedValue(hold, TRUE, length, 0.0001f, 0.01f, 0.1f, 1.0f, 10.0f);
            break;
        case BODY_SIM_ROW_CENTER:
            center = stepClampedValue(hold, TRUE, center, 0.0001f, 0.01f, 0.1f, 0.0f, 1.0f);
            break;
        case BODY_SIM_ROW_RADIUS:
            radius = stepClampedValue(hold, TRUE, radius, 0.0001f, 0.01f, 0.1f, 1.0f, 10.0f);
            break;
        case BODY_SIM_ROW_DRAG:
            drag = stepClampedValue(hold, TRUE, drag, 0.0001f, 0.01f, 0.1f, 0.0f, 10.0f);
            break;
        }
    } else if (rep & INPUT_BUTTON_RIGHT) {
        switch (row) {
        case BODY_SIM_ROW_MODE:
            BODY_SIM_SCENE->mode = (BODY_SIM_SCENE->mode + 1) % BODY_SIM_MODE_LIMIT;
            break;
        case BODY_SIM_ROW_LENGTH:
            length = stepClampedValue(hold, FALSE, length, 0.0001f, 0.01f, 0.1f, 1.0f, 10.0f);
            break;
        case BODY_SIM_ROW_CENTER:
            center = stepClampedValue(hold, FALSE, center, 0.0001f, 0.01f, 0.1f, 0.0f, 1.0f);
            break;
        case BODY_SIM_ROW_RADIUS:
            radius = stepClampedValue(hold, FALSE, radius, 0.0001f, 0.01f, 0.1f, 1.0f, 10.0f);
            break;
        case BODY_SIM_ROW_MASS:
            mass = stepClampedValue(hold, FALSE, mass, 0.0001f, 0.01f, 0.1f, 0.0f, 10.0f);
            break;
        case BODY_SIM_ROW_DRAG:
            drag = stepClampedValue(hold, FALSE, drag, 0.0001f, 0.01f, 0.1f, 0.0f, 10.0f);
            break;
        }
    } else if (rep & INPUT_BUTTON_UP) {
        if (row < BODY_SIM_ROW_COUNT) {
            s32 paramCount = gBodySimParamCounts[BODY_SIM_SCENE->mode];

            row = (paramCount + BODY_SIM_ROW_COUNT - 1 + row) % (paramCount + BODY_SIM_ROW_COUNT);
        }
    } else if (rep & INPUT_BUTTON_DOWN) {
        if (row < BODY_SIM_ROW_COUNT) {
            s32 rowCount = gBodySimParamCounts[BODY_SIM_SCENE->mode] + BODY_SIM_ROW_COUNT;

            row = (row + 1) % rowCount;
        }
    }

    BODY_SIM_SCENE->length = length;
    BODY_SIM_SCENE->center = center;
    BODY_SIM_SCENE->radius = radius;
    BODY_SIM_SCENE->mass = mass;
    BODY_SIM_SCENE->drag = drag;

    return row;
}

// .text:0x0001E8C0 size:0x4C
void bodySim_drawModeParams(s32 row) {
    gBodySimDrawFuncs[BODY_SIM_SCENE->mode]((s16)(row - BODY_SIM_ROW_COUNT));
}

// .text:0x0001E5D0 size:0x2F0
void bodySim_drawRod(RigidBody *rod) {
    Vec v2;
    Vec v1;
    Vec *pv2;

    debugSetupVtxFormat(GX_PASSCLR, 0, FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);

    PSMTXMultVec(rod->mtx, &rod->endB, &v1);
    PSMTXMultVec(rod->mtx, &rod->endA, pv2 = &v2);

    GXBegin(GX_LINES, GX_VTXFMT0, 2);
    GX_WRITE_F32(v1.x);
    GX_WRITE_F32(v1.y);
    GX_WRITE_F32(v1.z);
    GX_WRITE_U8(0xff);
    GX_WRITE_U8(0x40);
    GX_WRITE_U8(0x40);
    GX_WRITE_U8(0xff);
    GX_WRITE_F32(v2.x);
    GX_WRITE_F32(v2.y);
    GX_WRITE_F32(v2.z);
    GX_WRITE_U8(0x40);
    GX_WRITE_U8(0xff);
    GX_WRITE_U8(0x40);
    GX_WRITE_U8(0xff);

    GXBegin(GX_LINES, GX_VTXFMT0, 4);
    PSVECScale(&rod->pos, 1.0f, &v1);
    PSVECAdd(&v1, (Vec *)&rod->quat, pv2);
    GX_WRITE_F32(v1.x);
    GX_WRITE_F32(v1.y);
    GX_WRITE_F32(v1.z);
    GX_WRITE_U8(0xff);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0xff);
    GX_WRITE_F32(v2.x);
    GX_WRITE_F32(v2.y);
    GX_WRITE_F32(v2.z);
    GX_WRITE_U8(0xff);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0xff);

    PSVECScale(&rod->localSpin, 1.0f, pv2);
    PSVECAdd(&v1, pv2, pv2);

    GX_WRITE_F32(v1.x);
    GX_WRITE_F32(v1.y);
    GX_WRITE_F32(v1.z);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0xff);
    GX_WRITE_U8(0xff);
    GX_WRITE_F32(v2.x);
    GX_WRITE_F32(v2.y);
    GX_WRITE_F32(v2.z);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0);
    GX_WRITE_U8(0xff);
    GX_WRITE_U8(0xff);

    if (BODY_SIM_SCENE->mode == BODY_SIM_MODE_FORCE) {
        PSVECSubtract(&rod->endA, &rod->endB, &v1);
        PSVECScale(&v1, gBodySimForce.point, &v1);
        PSVECAdd(&rod->endB, &v1, &v1);
        PSMTXMultVec(rod->mtx, &v1, &v1);
        v2.x = gBodySimForce.force.x;
        v2.y = gBodySimForce.force.y;
        v2.z = gBodySimForce.force.z;
        PSVECAdd(&v1, pv2, pv2);

        GXBegin(GX_LINES, GX_VTXFMT0, 2);
        GX_WRITE_F32(v1.x);
        GX_WRITE_F32(v1.y);
        GX_WRITE_F32(v1.z);
        GX_WRITE_U8(0xff);
        GX_WRITE_U8(0);
        GX_WRITE_U8(0xff);
        GX_WRITE_U8(0xff);
        GX_WRITE_F32(v2.x);
        GX_WRITE_F32(v2.y);
        GX_WRITE_F32(v2.z);
        GX_WRITE_U8(0xff);
        GX_WRITE_U8(0);
        GX_WRITE_U8(0xff);
        GX_WRITE_U8(0xff);
    }
}

static inline void stepValue(f32 *p, u16 hold, BOOL negative, f32 min, f32 max) {
    f32 offset = 0.01f;
    f32 value = *p;

    if (hold & INPUT_TRIGGER_L) {
        offset = 0.0001f;
    } else if (hold & INPUT_TRIGGER_R) {
        offset = 0.1f;
    }

    if (negative) {
        offset = -offset;
    }

    value += offset;
    if (value < min) {
        value = min;
    }

    if (value > max) {
        value = max;
    }

    *p = value;
}

// .text:0x0001E290 size:0x340
s32 bodySim_editSpin(s32 row, u16 hold, u32 trg, u16 rep) {
    if ((s16)row < 0 || (s16)row >= BODY_SIM_SPIN_ROW_COUNT) {
        return row;
    }

    if (rep & INPUT_BUTTON_LEFT) {
        switch ((s16)row) {
        case BODY_SIM_SPIN_ROW_X:
            stepValue(&gBodySimRod.localSpin.x, hold, TRUE, -10.0f, 10.0f);
            break;
        case BODY_SIM_SPIN_ROW_Y:
            stepValue(&gBodySimRod.localSpin.y, hold, TRUE, -10.0f, 10.0f);
            break;
        case BODY_SIM_SPIN_ROW_Z:
            stepValue(&gBodySimRod.localSpin.z, hold, TRUE, -10.0f, 10.0f);
            break;
        }
    } else if (rep & INPUT_BUTTON_RIGHT) {
        switch ((s16)row) {
        case BODY_SIM_SPIN_ROW_X:
            stepValue(&gBodySimRod.localSpin.x, hold, FALSE, -10.0f, 10.0f);
            break;
        case BODY_SIM_SPIN_ROW_Y:
            stepValue(&gBodySimRod.localSpin.y, hold, FALSE, -10.0f, 10.0f);
            break;
        case BODY_SIM_SPIN_ROW_Z:
            stepValue(&gBodySimRod.localSpin.z, hold, FALSE, -10.0f, 10.0f);
            break;
        }
    } else {
        if (rep & INPUT_BUTTON_UP) {
            row -= 1;
        } else if (rep & INPUT_BUTTON_DOWN) {
            row += 1;
        }
    }

    return row;
}

// .text:0x0001E28C size:0x4
void fn_1_1E28C(void) {
    return;
}

// .text:0x0001DE60 size:0x42C
s32 bodySim_editForce(s32 row, u16 hold, u32 trg, u16 rep) {
    if ((s16)row < 0 || (s16)row >= BODY_SIM_FORCE_ROW_COUNT) {
        return row;
    }

    if (rep & INPUT_BUTTON_LEFT) {
        switch ((s16)row) {
        case BODY_SIM_FORCE_ROW_POINT:
            stepValue(&gBodySimForce.point, hold, TRUE, 0.0f, 1.0f);
            break;
        case BODY_SIM_FORCE_ROW_X:
            stepValue(&gBodySimForce.force.x, hold, TRUE, -10.0f, 10.0f);
            break;
        case BODY_SIM_FORCE_ROW_Y:
            stepValue(&gBodySimForce.force.y, hold, TRUE, -10.0f, 10.0f);
            break;
        case BODY_SIM_FORCE_ROW_Z:
            stepValue(&gBodySimForce.force.z, hold, TRUE, -10.0f, 10.0f);
            break;
        }
    } else if (rep & INPUT_BUTTON_RIGHT) {
        switch ((s16)row) {
        case BODY_SIM_FORCE_ROW_POINT:
            stepValue(&gBodySimForce.point, hold, FALSE, 0.0f, 1.0f);
            break;
        case BODY_SIM_FORCE_ROW_X:
            stepValue(&gBodySimForce.force.x, hold, FALSE, -10.0f, 10.0f);
            break;
        case BODY_SIM_FORCE_ROW_Y:
            stepValue(&gBodySimForce.force.y, hold, FALSE, -10.0f, 10.0f);
            break;
        case BODY_SIM_FORCE_ROW_Z:
            stepValue(&gBodySimForce.force.z, hold, FALSE, -10.0f, 10.0f);
            break;
        }
    } else {
        if (rep & INPUT_BUTTON_UP) {
            row -= 1;
        } else if (rep & INPUT_BUTTON_DOWN) {
            row += 1;
        }
    }

    return row;
}

// .text:0x0001DE5C size:0x4
void bodySim_drawForceParams(s16 row) {
    return;
}

// .text:0x0001DE50 size:0xC
f32 bodySim_getForcePoint(void) {
    return gBodySimForce.point;
}

// .text:0x0001DE40 size:0x10
f32 bodySim_getForceX(void) {
    return gBodySimForce.force.x;
}

// .text:0x0001DE30 size:0x10
f32 bodySim_getForceY(void) {
    return gBodySimForce.force.y;
}

// .text:0x0001DE20 size:0x10
f32 bodySim_getForceZ(void) {
    return gBodySimForce.force.z;
}

// .text:0x0001DE14 size:0xC
void bodySim_setForcePoint(f32 arg0) {
    gBodySimForce.point = arg0;
}

// .text:0x0001DE04 size:0x10
void bodySim_setForceX(f32 arg0) {
    gBodySimForce.force.x = arg0;
}

// .text:0x0001DDF4 size:0x10
void bodySim_setForceY(f32 arg0) {
    gBodySimForce.force.y = arg0;
}

// .text:0x0001DDE4 size:0x10
void bodySim_setForceZ(f32 arg0) {
    gBodySimForce.force.z = arg0;
}

// .text:0x0001DD94 size:0x50
void bodySim_applyForce(void) {
    Vec force;

    force.x = gBodySimForce.force.x;
    force.y = gBodySimForce.force.y;
    force.z = gBodySimForce.force.z;
    rodApplyForce(&gBodySimRod, &force, gBodySimForce.point);
}

// .text:0x0001DD48 size:0x4C
f32 stepClampedValue(u16 hold, BOOL negative, f32 value, f32 fineStep, f32 step, f32 bigStep, f32 min, f32 max) {
    f32 offset = step;

    if (hold & INPUT_TRIGGER_L) {
        offset = fineStep;
    } else if (hold & INPUT_TRIGGER_R) {
        offset = bigStep;
    }

    if (negative) {
        offset = -offset;
    }

    value += offset;
    if (value < min) {
        value = min;
    }

    if (value > max) {
        value = max;
    }

    return value;
}

// .text:0x0001DCE4 size:0x64
void tileAnim_load(void) {
    TileAnimScene *item = (TileAnimScene *)currentDrawingItem;

    item->file = ARAMTransfer(TileAnimStadiumFiles_debug, 0, DISK_LOAD_DECOMPRESS, 0);
    currentDrawingItem->func = tileAnim_setup;
}

// .text:0x0001DA54 size:0x290
void tileAnim_setup(void) {
    TileAnimScene *item = (TileAnimScene *)currentDrawingItem;

    if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
        return;
    }

    {
        StadiumFile *file = item->file;
        u32 size;

        item->textures = (TextureHeader *)((u8 *)file + (u32)file->textures);
        convertTextureHeader(item->textures);

        item->firstTexture = 2;
        item->frameCount = 3;
        item->frame = 0;
        item->frameDelay = 3;
        item->timer = 3;
        item->_24 = 0;
        item->_26 = 0;

        item->texture = _OSAllocFromHeap(0x20, 0x20);
        memcpy(item->texture, &item->textures->records[2], sizeof(TextureBody));

        if (item->texture->tlut != 0) {
            switch (item->texture->tlutFormat) {
            case GX_TL_IA8:
            case GX_TL_RGB565:
            case GX_TL_RGB5A3:
                size = item->texture->tlutEntries * 2;
                item->texture->tlut = _OSAllocFromHeap(0x20, size);
                memcpy(item->texture->tlut, ((TextureBody *)&item->textures->records[2])->tlut, size);
                break;
            }

            DCStoreRangeNoSync(item->texture->tlut, size);

            switch (item->texture->gxFormat) {
            case GX_TF_C4:
                size = (((item->texture->width + 7) / 8) * 8) * (((item->texture->height + 7) / 8) * 8);
                break;
            case GX_TF_C8:
                size = (((item->texture->width + 7) / 8) * 8) * (((item->texture->height + 3) / 4) * 4);
                break;
            default:
                setMemoryStackLo((void *)g_System.heapLoAfterRel);
                currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
                removeCurrentDrawingItem();
                return;
            }
        } else {
            switch (item->texture->gxFormat) {
            case GX_TF_CMPR:
                size = (((item->texture->width + 7) / 8) * 8) * (((item->texture->height + 7) / 8) * 8);
                break;
            default:
                setMemoryStackLo((void *)g_System.heapLoAfterRel);
                currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
                removeCurrentDrawingItem();
                return;
            }
        }

        item->texture->pixels = _OSAllocFromHeap(0x20, size);
        memcpy(item->texture->pixels, ((TextureBody *)&item->textures->records[2])->pixels, size);
        DCStoreRangeNoSync(item->texture->pixels, size);
        PPCSync();

        currentDrawingItem->func = tileAnim_update;
    }
}

// .text:0x0001D944 size:0x110
void tileAnim_update(void) {
    TileAnimScene *item = (TileAnimScene *)currentDrawingItem;
    u16 mod;

    if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        return;
    }

    if (--(item->timer) == 0) {
        item->timer = item->frameDelay;
        mod = (item->frame + 1) % item->frameCount;
        item->frame = mod;
    }

    gTileAnimDraw[drawBufferIndex].src =
        (TextureBody *)&item->textures->records[item->firstTexture + item->frame];
    gTileAnimDraw[drawBufferIndex]._14 = item->_24;
    gTileAnimDraw[drawBufferIndex]._16 = item->_26;
    gTileAnimDraw[drawBufferIndex].copyTiles = TRUE;
    gTileAnimDraw[drawBufferIndex].map = gTileAnimMap;
    gTileAnimDraw[drawBufferIndex].dst = item->texture;
    addDrawCallback(0, (DrawCallbackNode *)&gTileAnimDraw[drawBufferIndex]);
}

// .text:0x0001D694 size:0x2B0
void tileAnim_draw(void *arg0) {
    TileAnimDrawNode *node = arg0;

    if (node->copyTiles != FALSE) {
        tileAnim_copyTiles(node->src, node->dst, node->map, 32, 64);
    }

    {
        /* The original declares the projection as a 3x4 Mtx, so C_MTXOrtho's
           4x4 result overruns it by one row; the frame layout depends on it. */
        Mtx mtx;
        Mtx mtx2;

        C_MTXOrtho(mtx, 0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, 0.0f, 1.0f);
        PSMTXIdentity(mtx2);
        GXSetProjection(mtx, GX_ORTHOGRAPHIC);
        GXLoadPosMtxImm(mtx2, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        gOz_GXSetTexture(GX_MODULATE, 0, FALSE);
        SetDisplayStateTexture(node->dst, 0, 0);

        GXBegin(GX_QUADS, GX_VTXFMT0, 4);

        GXPosition3f32(0.0f, 0.0f, -0.5f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(0, 0);

        GXPosition3f32(0.0f, (f32)node->dst->height, -0.5f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(0, 1);

        GXPosition3f32((f32)node->dst->width, (f32)node->dst->height, -0.5f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(1, 1);

        GXPosition3f32((f32)node->dst->width, 0.0f, -0.5f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(1, 0);
    }
}


// .text:0x0001D590 size:0x104
void tileAnim_copyTiles(TextureBody *src, TextureBody *dst, u8 *map, s32 w, s32 h) {
    s32 i;
    s32 j;
    s32 rows;
    s32 cols;

    memset(dst->pixels, 0, dst->width * dst->height);

    rows = dst->height / h;
    cols = dst->width / w;

    for (i = 0; i < rows; i++) {
        for (j = 0; j < cols; j++) {
            if (j & drawBufferIndex) {
                copyTextureRect(src, dst, w * (map[i * cols + j] % cols), h * (map[i * cols + j] / cols), w, h, j * w, i * h);
            }
        }
    }

    DCStoreRange(dst->pixels, dst->width * dst->height);
}
