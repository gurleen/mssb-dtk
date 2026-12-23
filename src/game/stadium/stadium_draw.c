#define SQRT2_LINKAGE static
#include "game/stadium/stadium_draw.h"
#include "main/system/main.h"
#define REP_HEADER_DATA_FN getRepHeaderData_stadiumDraw
#include "header_rep_data.h"
#include "game/stadium/stadium_framework.h"
#include "game/stadium/stadium_hazards.h"
#include "game/ball/collision_primitives.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/graphics/camera_projection.h"
#include "main/file/dvdsys.h"
#include "main/ui/spani_default.h"
#include "main/system/memory_stack.h"
#include "C3/geoPalette/DisplayObject.h"
#include "Dolphin/GX/GXFrameBuffer.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "Dolphin/OS/OSCache.h"
#include "C3/control.h"
#include "C3/control/frustum.h"
#include "C3/geoPalette.h"
#include "game/animation/scene_effects.h"
#include "game/animation/scene_fx.h"
#include "game/stadium/sta_c5.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "C3/geoPalette/geoPalette.h"
#include "main/graphics/shadow_map.h"
#include "C3/skinning/SKNAsm.h"
#include "main/graphics/texture_header.h"
#include "main/graphics/shadow_blob.h"
#include "main/text/text.h"
#include "HugeAnimStruct.h"
#include "main/graphics/screen_capture.h"
#include "main/system/sub.h"
#include "main/file/assets.h"
#include "main/graphics/screen_size.h"
#include "Dolphin/GX/GXTexture.h"

static struct {
    void (*func)(void);
    u8 _04[20];
} crowdTextureSwapFunc;
StadiumDetails g_StadiumDetails;
// The call here tests the whole register, not the u8 that isDiscErrorActive returns.
#ifdef __MWERKS__
#define IS_DISC_ERROR_ACTIVE ((void* (*)(void))isDiscErrorActive)
#else
#define IS_DISC_ERROR_ACTIVE isDiscErrorActive
#endif
static const GXColor fogBlack = {0, 0, 0, 0};
#define STADIUM_EXTRA_VIEW_COUNT 0
typedef struct {
    u32 tag;
    void (*draw)(void*);
    StadiumCrowdAnim* slots[2];
} StadiumCrowdDrawTask;

// Draws one of the stadium file's two layouts (the stadium or its sky) in one view.
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ void (*draw)(void*);
    /* 0x08 */ Mtx transform;
    /* 0x38 */ Mtx view;
    /* 0x68 */ ActorLayoutFile* layout;
    /* 0x6C */ int viewIndex;
} StadiumDrawTask; // size: 0x70

typedef struct {
    /* 0x0 */ GXColor color; // the alpha byte holds the GXFogType
    /* 0x4 */ f32 startZ;
    /* 0x8 */ f32 endZ;
} StadiumFogSettings; // size: 0xC

// Full-screen blur, copied to the state in main/graphics/screen_capture.c.
typedef struct {
    /* 0x0 */ f32 scale;
    /* 0x4 */ f32 jitterX;
    /* 0x8 */ f32 jitterY;
    /* 0xC */ u8 flags;
    /* 0xD */ u8 alpha;
    /* 0xE */ u16 textureHeight;
} StadiumBlurSettings; // size: 0x10

typedef struct {
    /* 0x00 */ StadiumFogSettings fog[3];   // only the first is used
    /* 0x24 */ StadiumBlurSettings blur[3]; // at bat, live ball, other scenes
    /* 0x54 */ f32 skyRotationSpeed;        // radians per frame
    /* 0x58 */ GXColor clearColor;
    /* 0x5C */ u8 _5C;
    /* 0x5D */ u8 shadowLevel;
    /* 0x5E */ u8 _5E[2];
} StadiumDrawSettings; // size: 0x60

// The full layout of g_StadiumDetails. The tasks come in pairs, one per draw buffer.
typedef struct {
    /* 0x000 */ void* textures;
    /* 0x004 */ void* texturePalette;
    /* 0x008 */ StadiumDrawTask skyTasks[2];
    /* 0x0E8 */ StadiumDrawTask stadiumTasks[2];
    /* 0x1C8 */ StadiumDrawTask skyTasksView1[2];
    /* 0x2A8 */ StadiumDrawTask stadiumTasksView1[2];
    /* 0x388 */ StadiumDrawTask skyTasksExtra[2][2];
    /* 0x548 */ StadiumDrawTask stadiumTasksExtra[2][2];
    /* 0x708 */ u8 _708[2];
    /* 0x70A */ s16 numCollisionBoxes;
    /* 0x70C */ CollisionBox* collisionBoxes;
    /* 0x710 */ f32 skyRotation;
    /* 0x714 */ StadiumDrawSettings settings;
    /* 0x774 */ u8 isLiveBallScene;
} StadiumDrawState;

// Start of a loaded stadium file: offsets from the start of the file.
typedef struct {
    /* 0x00 */ u32 stadiumLayout;
    /* 0x04 */ u32 skyLayout;
    /* 0x08 */ u32 collision;
    /* 0x0C */ u32 stadiumGeometry;
    /* 0x10 */ u32 skyGeometry;
    /* 0x14 */ u32 textures;
    /* 0x18 */ u8 _18[0x10];
    /* 0x28 */ u32 sunTextures;
    /* 0x2C */ u32 sunBlockers; // collision boxes that hide the sun, 0 when there are none
    /* 0x30 */ u32 extraTexture; // passed to initStadiumRampTexObj, 0 when there is none
} StadiumFileHeader;

typedef struct {
    u32 tag;
    void (*draw)(void* node);
} StadiumDrawCallback;

typedef struct {
    u32 tag;
    void (*draw)(void*);
    s32 viewIndex;
} StadiumViewCallback;

#define STADIUM_DRAW_STATE ((StadiumDrawState*)&g_StadiumDetails)


GameFrameCounters FrameCountOfEntireGame = {0};
// Indexed by miniGameStadiumIndicator * NUM_STADIUMS + StadiumID. The practice
// variant only has a row for Mario Stadium.
// BUG: the practice variant of any other stadium would read past the end of the table. The menus
// set the practice variant together with Mario Stadium, so this doesn't happen in normal play.
StadiumDrawSettings stadiumDrawSettings[] = {
    { // Mario Stadium
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x00, 0x70, 266},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x80, {0, 0},
    },
    { // Bowser's Castle
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{42.0f, 1.5f, 1.5f, 0x0F, 0xA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x50, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x40, {0, 0},
    },
    { // Wario Palace
        {{{255, 220, 150, GX_FOG_NONE}, 0.0f, 512.0f},
         {{255, 220, 150, GX_FOG_NONE}, 0.0f, 512.0f},
         {{255, 220, 150, GX_FOG_NONE}, 0.0f, 512.0f}},
        {{42.0f, 1.5f, 1.5f, 0x0F, 0xA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x50, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x75, {0, 0},
    },
    { // Yoshi Park
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x0B, 0x70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x60, {0, 0},
    },
    { // Peach Garden
        {{{150, 170, 220, GX_FOG_LINEAR}, 80.0f, 300.0f},
         {{150, 170, 220, GX_FOG_LINEAR}, 80.0f, 300.0f},
         {{150, 170, 220, GX_FOG_LINEAR}, 80.0f, 300.0f}},
        {{40.0f, 1.0f, 1.0f, 0x0B, 0x70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT}},
        0.0f,
        {0x00, 0xFF, 0xFF, 0x00},
        8, 0x60, {0, 0},
    },
    { // DK Jungle
        {{{170, 190, 210, GX_FOG_REVERSEXP2}, 0.0f, 380.0f},
         {{170, 190, 210, GX_FOG_REVERSEXP2}, 0.0f, 380.0f},
         {{170, 190, 210, GX_FOG_REVERSEXP2}, 0.0f, 380.0f}},
        {{50.0f, 1.0f, 1.0f, 0x0B, 0x80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0x00, 0x80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0x0B, 0x80, GAME_SCREEN_HEIGHT}},
        0.00016362462f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x48, {0, 0},
    },
    { // Toy Field
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x00, 0x70, 266},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x80, {0, 0},
    },
    { // Mario Stadium, minigame
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x00, 0x70, 266},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x80, {0, 0},
    },
    { // Bowser's Castle, minigame
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{42.0f, 1.5f, 1.5f, 0x0F, 0xA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x50, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x40, {0, 0},
    },
    { // Wario Palace, minigame
        {{{255, 220, 150, GX_FOG_NONE}, 0.0f, 512.0f},
         {{255, 220, 150, GX_FOG_NONE}, 0.0f, 512.0f},
         {{255, 220, 150, GX_FOG_NONE}, 0.0f, 512.0f}},
        {{42.0f, 1.5f, 1.5f, 0x0F, 0xA0, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x80, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0F, 0x50, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x75, {0, 0},
    },
    { // Yoshi Park, minigame
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x0B, 0x70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x60, {0, 0},
    },
    { // Peach Garden, minigame
        {{{150, 170, 220, GX_FOG_LINEAR}, 80.0f, 300.0f},
         {{150, 170, 220, GX_FOG_LINEAR}, 80.0f, 300.0f},
         {{150, 170, 220, GX_FOG_LINEAR}, 80.0f, 300.0f}},
        {{40.0f, 1.0f, 1.0f, 0x0B, 0x70, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x0B, 0x40, GAME_SCREEN_HEIGHT}},
        0.0f,
        {0x00, 0xFF, 0xFF, 0x00},
        8, 0x60, {0, 0},
    },
    { // DK Jungle, minigame
        {{{170, 190, 210, GX_FOG_REVERSEXP2}, 0.0f, 380.0f},
         {{170, 190, 210, GX_FOG_REVERSEXP2}, 0.0f, 380.0f},
         {{170, 190, 210, GX_FOG_REVERSEXP2}, 0.0f, 380.0f}},
        {{50.0f, 1.0f, 1.0f, 0x0B, 0x80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0x00, 0x80, GAME_SCREEN_HEIGHT},
         {50.0f, 1.0f, 1.0f, 0x0B, 0x80, GAME_SCREEN_HEIGHT}},
        0.00016362462f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x48, {0, 0},
    },
    { // Toy Field, minigame
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x00, 0x70, 266},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x80, {0, 0},
    },
    { // Mario Stadium, practice
        {{{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f},
         {{170, 190, 210, GX_FOG_NONE}, 80.0f, 450.0f}},
        {{40.0f, 1.0f, 1.0f, 0x00, 0x70, 266},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT},
         {80.0f, 1.0f, 1.0f, 0x00, 0x40, GAME_SCREEN_HEIGHT}},
        2.9088822e-5f,
        {0x00, 0x00, 0x00, 0x00},
        8, 0x80, {0, 0},
    },
};
CHECK_ROWS(stadiumDrawSettings, 2 * NUM_STADIUMS + 1);

static StadiumDrawCallback objectDrawTasks[2] = {{2, drawQueuedStadiumObjects}, {2, drawQueuedStadiumObjects}};

u8 StadiumFiles_game[][16] = {
    { ASSET_BYTES(ASSET_STADIUM_MARIO_STADIUM) },
    { ASSET_BYTES(ASSET_STADIUM_MARIO_STADIUM_MINIGAME) },
    { ASSET_BYTES(ASSET_STADIUM_MARIO_STADIUM_PRACTICE) },
    { ASSET_BYTES(ASSET_STADIUM_BOWSERS_CASTLE) },
    { ASSET_BYTES(ASSET_STADIUM_BOWSERS_CASTLE_MINIGAME) },
    { ASSET_BYTES(ASSET_STADIUM_BOWSERS_CASTLE_PRACTICE) },
    { ASSET_BYTES(ASSET_STADIUM_WARIO_PALACE) },
    { ASSET_BYTES(ASSET_STADIUM_WARIO_PALACE) },
    { ASSET_BYTES(ASSET_STADIUM_WARIO_PALACE) },
    { ASSET_BYTES(ASSET_STADIUM_YOSHI_PARK) },
    { ASSET_BYTES(ASSET_STADIUM_YOSHI_PARK_MINIGAME) },
    { ASSET_BYTES(ASSET_STADIUM_YOSHI_PARK) },
    { ASSET_BYTES(ASSET_STADIUM_PEACH_GARDEN) },
    { ASSET_BYTES(ASSET_STADIUM_PEACH_GARDEN_MINIGAME) },
    { ASSET_BYTES(DEMO_VALUE(ASSET_STADIUM_MARIO_STADIUM, ASSET_STADIUM_PEACH_GARDEN)) },
    { ASSET_BYTES(ASSET_STADIUM_DK_JUNGLE) },
    { ASSET_BYTES(ASSET_STADIUM_DK_JUNGLE) },
    { ASSET_BYTES(ASSET_STADIUM_DK_JUNGLE) },
    { ASSET_BYTES(ASSET_STADIUM_TOY_FIELD) },
    { ASSET_BYTES(ASSET_STADIUM_TOY_FIELD) },
    { ASSET_BYTES(ASSET_STADIUM_TOY_FIELD) },
};
CHECK_ROWS(StadiumFiles_game, NUM_STADIUMS * STADIUM_VARIANT_COUNT);

StadiumCrowdDrawTask crowdDrawTasks[2] = {
    {2, updateStadiumCrowdTextures, {NULL, NULL}},
    {2, updateStadiumCrowdTextures, {NULL, NULL}},
};

u32 lbl_3_data_95C = 0xFFFFFF0A;

static StadiumDrawCallback fogDrawTasks[5][2] = {
    {{2, setStadiumFog}, {2, setStadiumFog}},
    {{2, setStadiumFog}, {2, setStadiumFog}},
    {{2, setStadiumFog}, {2, setStadiumFog}},
    {{2, setStadiumFog}, {2, setStadiumFog}},
    {{2, setStadiumFog}, {0, setStadiumFog}},
};

static StadiumViewCallback viewProjectionTasks[4][2] = {
    {{2, setStadiumViewProjection, 0}, {2, setStadiumViewProjection, 0}},
    {{2, setStadiumViewProjection, 1}, {2, setStadiumViewProjection, 1}},
    {{2, setStadiumViewProjection, 2}, {2, setStadiumViewProjection, 2}},
    {{2, setStadiumViewProjection, 3}, {2, setStadiumViewProjection, 3}},
};

void (*queuedStadiumObjectDraw[2])(Mtx view, int flag, u32 pass) = { 0, 0 };

// Codes with STADIUM_ATLAS_SKIP_FLAG set in a menu text string: a move, not a glyph.
typedef enum _STADIUM_TEXT_CODE {
    STADIUM_TEXT_CODE_END = 0,
    STADIUM_TEXT_CODE_NEWLINE = 1, // back to the start column, one cell down
    STADIUM_TEXT_CODE_HALF_CELL = 2, // advance half a cell
    STADIUM_TEXT_CODE_CELL = 3 // advance one cell
} STADIUM_TEXT_CODE;

#define STADIUM_ATLAS_SKIP_FLAG 0x4000
#define STADIUM_ATLAS_PAGED_FLAG 0x8000
#define STADIUM_ATLAS_COLUMNS 46
#define STADIUM_ATLAS_CELL_SIZE 22
#define STADIUM_ATLAS_HALF_CELL_SIZE 11
#define STADIUM_ATLAS_CELLS_PER_PAGE (STADIUM_ATLAS_COLUMNS * STADIUM_ATLAS_COLUMNS)
#define STADIUM_ATLAS_HALF_COLUMNS (STADIUM_ATLAS_COLUMNS * 2)
#define STADIUM_SCORE_DIGIT_WIDTH 16
#define STADIUM_SCORE_DIGIT_HEIGHT 18

void loadStadiumFile_unused(void) {
    u8 stadium = g_d_GameSettings.StadiumID;
    u8 variant = g_d_GameSettings.miniGameStadiumIndicator;
    ARAMTransfer(StadiumFiles_game[stadium * STADIUM_VARIANT_COUNT + variant], 0, 0, 0);
}

s16 rebaseStadiumPointerTable(void* base, void*** tableOut) {
    s16 count = *(u16*)base;
    void** table = (void**)((u8*)base + 4);
    void** cursor;
    int remaining;
    cursor = *tableOut = table;

    for (remaining = count; remaining >= 0; remaining--) {
        *cursor = (u8*)((uptr)*cursor + (uptr)base);
        cursor++;
    }

    return count;
}

void initStadiumFile(void* file) {
    u8* bytes = (u8*)file;
    StadiumFileHeader* header = file;
    u8* actor = bytes + header->stadiumLayout;
    u8* geometry = bytes + header->stadiumGeometry;
    u8* texture = bytes + header->textures;
    u8* pointerBlock = bytes + header->collision;
    s16 pointerCount;
    s32 index;

    pointerCount = rebaseStadiumPointerTable(pointerBlock,
        (void***)&g_StadiumDetails.pCollisionBoxes);
    g_StadiumDetails.numCollisionBoxes = pointerCount;
    AdjustActorPointers(actor);
    AdjustGEOPalettePointers((DODisplayDataPtr)geometry);
    convertTextureHeader(texture);
    UpdateTexturePalettePointers((DODisplayDataPtr)geometry, texture);
    haveActLayoutPointToGeoHeader(actor, geometry);
    ProcessActorBonesForShadows((ActorLayoutFile*)actor);
    STADIUM_DRAW_STATE->texturePalette = texture;

    PSMTXIdentity(STADIUM_DRAW_STATE->stadiumTasks[0].transform);
    STADIUM_DRAW_STATE->stadiumTasks[0].tag = 2;
    STADIUM_DRAW_STATE->stadiumTasks[0].draw = drawStadiumLayout;
    STADIUM_DRAW_STATE->stadiumTasks[0].layout = (ActorLayoutFile*)actor;
    STADIUM_DRAW_STATE->stadiumTasks[1] = STADIUM_DRAW_STATE->stadiumTasks[0];
    STADIUM_DRAW_STATE->stadiumTasksView1[0] = STADIUM_DRAW_STATE->stadiumTasks[0];
    STADIUM_DRAW_STATE->stadiumTasksView1[1] = STADIUM_DRAW_STATE->stadiumTasks[0];
    for (index = 0; index < STADIUM_EXTRA_VIEW_COUNT; index++) {
        STADIUM_DRAW_STATE->stadiumTasksExtra[index][0] = STADIUM_DRAW_STATE->stadiumTasks[0];
        STADIUM_DRAW_STATE->stadiumTasksExtra[index][1] = STADIUM_DRAW_STATE->stadiumTasks[0];
    }

    actor = bytes + header->skyLayout;
    geometry = bytes + header->skyGeometry;
    AdjustActorPointers(actor);
    AdjustGEOPalettePointers((DODisplayDataPtr)geometry);
    UpdateTexturePalettePointers((DODisplayDataPtr)geometry, texture);
    haveActLayoutPointToGeoHeader(actor, geometry);
    STADIUM_DRAW_STATE->skyTasks[0].tag = 2;
    STADIUM_DRAW_STATE->skyTasks[0].draw = drawStadiumLayout;
    STADIUM_DRAW_STATE->skyTasks[0].layout = (ActorLayoutFile*)actor;
    STADIUM_DRAW_STATE->skyTasks[1] = STADIUM_DRAW_STATE->skyTasks[0];
    STADIUM_DRAW_STATE->skyTasksView1[0] = STADIUM_DRAW_STATE->skyTasks[0];
    STADIUM_DRAW_STATE->skyTasksView1[1] = STADIUM_DRAW_STATE->skyTasks[0];
    for (index = 0; index < STADIUM_EXTRA_VIEW_COUNT; index++) {
        STADIUM_DRAW_STATE->skyTasksExtra[index][0] = STADIUM_DRAW_STATE->skyTasks[0];
        STADIUM_DRAW_STATE->skyTasksExtra[index][1] = STADIUM_DRAW_STATE->skyTasks[0];
    }

    STADIUM_DRAW_STATE->settings =
        stadiumDrawSettings[g_d_GameSettings.miniGameStadiumIndicator * NUM_STADIUMS + g_d_GameSettings.StadiumID];
    STADIUM_DRAW_STATE->textures = texture + 4;
    STADIUM_DRAW_STATE->isLiveBallScene = 0;
    setShadowGreyLevel(STADIUM_DRAW_STATE->settings.shadowLevel);

    texture = bytes + header->sunTextures;
    convertTextureHeader(texture);
    g_SceneEffects.textures = texture + 4;
    setSunLocation(g_d_GameSettings.StadiumID, g_d_GameSettings.miniGameStadiumIndicator);

    if (header->sunBlockers != 0) {
        pointerBlock = bytes + header->sunBlockers;
        pointerCount = rebaseStadiumPointerTable(pointerBlock,
            (void***)&g_StadiumDetails.pCollisionBoxes_778);
        g_StadiumDetails.numCollisionBoxes_77C = pointerCount;
    } else {
        g_StadiumDetails.numCollisionBoxes_77C = 0;
    }
    if (header->extraTexture != 0) {
        texture = bytes + header->extraTexture;
        convertTextureHeader(texture);
        initStadiumRampTexObj((TextureRecord*)texture);
    }
    setShadowCopyCallback(setStadiumCopyClear);
}

void freeStadiumFile(void) {
    u8* bytes = (u8*)hugeAnimStruct.stadiumFileHeader;
    unregisterUIContainer(5);
    GEOFreePaletteTextures((DODisplayDataPtr)(bytes + ((StadiumFileHeader*)bytes)->skyGeometry));
    GEOFreePaletteTextures((DODisplayDataPtr)(bytes + ((StadiumFileHeader*)bytes)->stadiumGeometry));
    freeMemoryBlock(hugeAnimStruct.stadiumFileHeader);
}

static inline StadiumCrowdSeat* getCrowdFan(StadiumCrowdAnim* animation, s32 index) {
    return &animation->fans[index];
}

// .text:0x00005C68 size:0x1F8 mapped:0x80644CFC
void updateStadiumCrowdTextures(void* context) {
    StadiumCrowdDrawTask* pair = context;
    StadiumCrowdAnim* animation;
    s32 index;
    s32 pass;
    s32 changed;
    s32 frame;
    s32 dstX;
    s32 dstY;
    s32 srcX;
    s32 srcY;

    GXSetCullMode(GX_CULL_BACK);
    SetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fogBlack);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    pass = ARRAY_COUNT(pair->slots);
    while (pass--) {
        animation = pair->slots[pass];
        if (animation == NULL) {
            continue;
        }
        changed = 0;
        for (index = 0; index < animation->fanCount; index++) {
            if (getCrowdFan(animation, index)->phase-- == 0) {
                getCrowdFan(animation, index)->frame = (getCrowdFan(animation, index)->frame + 1) % animation->framesPerLoop;
                dstY = (index / 8) * 64;
                dstX = (index % 8) * 32;
                frame = ((const u8*)animation->frameSequence)[getCrowdFan(animation, index)->frame];
                if (pass != 0) {
                    srcX = ((const u8(*)[2][2])animation->frameTiles)[getCrowdFan(animation, index)->type][frame][0] * 32;
                    srcY = ((const u8(*)[2][2])animation->frameTiles)[getCrowdFan(animation, index)->type][frame][1] * 64;
                } else {
                    srcX = ((const u8(*)[4][2])animation->frameTiles)[getCrowdFan(animation, index)->type][frame][0] * 32;
                    srcY = ((const u8(*)[4][2])animation->frameTiles)[getCrowdFan(animation, index)->type][frame][1] * 64;
                }
                copyTextureRect(animation->srcTexture, animation->dstTexture, srcX, srcY, 32, 64, dstX, dstY);
                getCrowdFan(animation, index)->phase = animation->ticksPerFrame;
                changed++;
            }
        }
        if (changed) {
            TextureBody* destination = animation->dstTexture;

            DCStoreRange(destination->pixels, destination->width * destination->height);
        }
    }
    if (crowdTextureSwapFunc.func != NULL) {
        crowdTextureSwapFunc.func();
    }
#if VERSION >= VERSION_JP // the demos leave the depth test before texturing
    GXSetZCompLoc(FALSE);
#endif
}

// .text:0x00005BF0 size:0x78 mapped:0x80644C84
void setStadiumFog(void* node) {
    StadiumFogSettings* fog = STADIUM_DRAW_STATE->settings.fog;
    GXColor color;
    if (crowdTextureSwapFunc.func != NULL) {
        crowdTextureSwapFunc.func();
    }
    color = fog->color;
    SetFog(fog->color.a, fog->startZ, fog->endZ, 1.0f, 512.0f, color);
}

// .text:0x00005BCC size:0x24 mapped:0x80644C60
void setStadiumViewProjection(void* context) {
    StadiumViewCallback* callback = context;

    setScissorAndProjection(callback->viewIndex);
}

// .text:0x00005BAC size:0x20 mapped:0x80644C40
void drawStadium(void) {
    drawStadiumObjects();
}

// .text:0x0000567C size:0x530 mapped:0x80644710
void drawStadiumObjects(void) {
    int i;
    StadiumBlurSettings* blur;
    StadiumDrawTask* task;

    switch (g_GameLogic.sceneID) {
    case SCENE_ID_AT_BAT:
    case SCENE_ID_LIVE_BALL:
        blur = &STADIUM_DRAW_STATE->settings.blur[g_GameLogic.sceneID - 1];
        break;
    default:
        blur = &STADIUM_DRAW_STATE->settings.blur[2];
        break;
    }
    if (hugeAnimStruct.stadiumVisible == 0) {
        return;
    }
    g_SceneEffects.sunActive = g_GameLogic.sceneID != SCENE_ID_AT_BAT;
    if (g_SceneEffects.sunActive) {
        updateSunScreenPos(getCameraByMode(0)->view);
    }
    prepareStadiumObjectDraw(getCameraByMode(0)->view);
    STADIUM_DRAW_STATE->skyRotation += STADIUM_DRAW_STATE->settings.skyRotationSpeed;
    if (STADIUM_DRAW_STATE->skyRotation >= 6.2831855f) {
        STADIUM_DRAW_STATE->skyRotation -= 6.2831855f;
    }

    if (getScissorMode() >= 2) {
        task = &STADIUM_DRAW_STATE->stadiumTasksView1[drawBufferIndex];
        task->viewIndex = 1;
        PSMTXCopy(getDrawCamera(1)->view, task->view);
        addDrawCallback(0, task);
        addDrawCallback(0, &fogDrawTasks[1][drawBufferIndex]);
        task = &STADIUM_DRAW_STATE->skyTasksView1[drawBufferIndex];
        task->viewIndex = 1;
        PSMTXRotRad(task->transform, 'Y', STADIUM_DRAW_STATE->skyRotation);
        PSMTXCopy(getDrawCamera(1)->view, task->view);
        if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_BOBOMB_DERBY) {
            addDrawCallback(0, task);
        }
        addDrawCallback(0, &viewProjectionTasks[1][drawBufferIndex]);
    }
    if (getScissorMode() > 2) {
        for (i = 0; i < STADIUM_EXTRA_VIEW_COUNT; i++) {
            task = &STADIUM_DRAW_STATE->stadiumTasksExtra[i][drawBufferIndex];
            task->viewIndex = i + 2;
            PSMTXCopy(getDrawCamera(i + 2)->view, task->view);
            addDrawCallback(0, task);
            addDrawCallback(0, &fogDrawTasks[i + 2][drawBufferIndex]);
            task = &STADIUM_DRAW_STATE->skyTasksExtra[i][drawBufferIndex];
            task->viewIndex = i + 2;
            PSMTXRotRad(task->transform, 'Y', STADIUM_DRAW_STATE->skyRotation);
            PSMTXCopy(getDrawCamera(i + 2)->view, task->view);
            if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_BOBOMB_DERBY) {
                addDrawCallback(0, task);
            }
            addDrawCallback(0, &viewProjectionTasks[i + 2][drawBufferIndex]);
        }
    }
    task = &STADIUM_DRAW_STATE->stadiumTasks[drawBufferIndex];
    task->viewIndex = 0;
    PSMTXCopy(getDrawCamera(0)->view, task->view);
    addDrawCallback(0, task);
    addDrawCallback(0, &fogDrawTasks[0][drawBufferIndex]);
    addDrawCallback(0, &objectDrawTasks[drawBufferIndex]);
    task = &STADIUM_DRAW_STATE->skyTasks[drawBufferIndex];
    task->viewIndex = 0;
    PSMTXRotRad(task->transform, 'Y', STADIUM_DRAW_STATE->skyRotation);
    PSMTXCopy(getDrawCamera(0)->view, task->view);
    addDrawCallback(0, task);
    addDrawCallback(0, &viewProjectionTasks[0][drawBufferIndex]);

    switch (g_d_GameSettings.StadiumID) {
    case STADIUM_ID_PEACH_GARDEN:
    case STADIUM_ID_MARIO_STADIUM:
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
            crowdDrawTasks[drawBufferIndex].slots[0] = stadiumObjectCollision.crowd;
            crowdDrawTasks[drawBufferIndex].slots[1] = stadiumObjectCollision.crowdAlt;
            break;
        }
    default:
        crowdDrawTasks[drawBufferIndex].slots[0] = NULL;
        crowdDrawTasks[drawBufferIndex].slots[1] = NULL;
        break;
    }
    addDrawCallback(0, &crowdDrawTasks[drawBufferIndex]);
    if (g_SceneEffects.sunActive != 0) {
        drawSun();
    }
    screenBlurState.flags = blur->flags;
    screenBlurState.scale = blur->scale;
    screenBlurState.f4 = 1.0f / getCameraByMode(0)->zoom;
    screenBlurState.alpha = blur->alpha;
    screenBlurState.jitterX = blur->jitterX;
    screenBlurState.jitterY = blur->jitterY;
    screenBlurState.textureHeight = blur->textureHeight;
    screenBlurState.textMode = 0;
    screenBlurState.red = 0xFF;
    screenBlurState.green = 0xFF;
    screenBlurState.blue = 0xFF;
    startScreenCaptureTask();
}

// .text:0x00005518 size:0x164 mapped:0x806445AC
void updateStadiumScoreboardTexture(void) {
    s16 offsets[NUM_STADIUMS] = {0x49, 0x95, 0x1DB, 0x121, 0x1B2, 0xFB, 0};
    TextureBody* textures = g_StadiumDetails.textures;
    TextureBody* scoreTexture = &textures[offsets[g_d_GameSettings.StadiumID]];
    void* texture;

    setScoreboardOrtho();
    GXSetTexCopySrc(0, 0, 512, 480);
    GXSetTexCopyDst(512, 480, GX_CTF_R4, GX_FALSE);
    drawInningScores(g_d_GameSettings.StadiumID);
    texture = scoreTexture->pixels;
    GXDrawDone();
    GXCopyTex(texture, TRUE);
    GXPixModeSync();
}

// .text:0x000053E0 size:0x138 mapped:0x80644474
void decodeStadiumAtlasGlyph(const u16* encoded, s16* column, s16* row, s16* width, s16* height, s16* page) {
    int value = *encoded;
    if (value & STADIUM_ATLAS_SKIP_FLAG) {
        return;
    }
    if (value & STADIUM_ATLAS_PAGED_FLAG) {
        u16 remainder;
        value &= 0x7FFF;
        *page = value / STADIUM_ATLAS_CELLS_PER_PAGE;
        remainder = value % STADIUM_ATLAS_CELLS_PER_PAGE;
        *column = remainder % STADIUM_ATLAS_COLUMNS;
        *row = (remainder / STADIUM_ATLAS_COLUMNS) * STADIUM_ATLAS_CELL_SIZE;
        *column *= STADIUM_ATLAS_CELL_SIZE;
        *width = STADIUM_ATLAS_CELL_SIZE;
        *height = STADIUM_ATLAS_CELL_SIZE;
    } else {
        *column = value % STADIUM_ATLAS_HALF_COLUMNS;
        *row = (value / STADIUM_ATLAS_HALF_COLUMNS) * STADIUM_ATLAS_CELL_SIZE;
        *column = (((*column / 2) * 2) + (*column % 2)) * STADIUM_ATLAS_HALF_CELL_SIZE;
        *width = STADIUM_ATLAS_HALF_CELL_SIZE;
        *height = STADIUM_ATLAS_CELL_SIZE;
        *page = 0;
    }
}

// .text:0x00004F90 size:0x450 mapped:0x80644024
void drawStadiumScoreDigits(GXTexObj* texture, s16 x, s16 y, s16 value, u8 digitSlots,
                  GXColor foreground, GXColor background, u8 outline) {
    u16** glyphs = screenTextArray.textBanks[TEXT_BANK_MENUS]->strings;
    s16 count;
    s16 digit;
    s16 remaining;
    s16 width;
    s16 column;
    s16 row;
    s16 cellWidth;
    s16 cellHeight;
    s16 page;
    s32 i;

    if (value > 99) {
        value = 99;
    }
    if (value >= 10) {
        count = 2;
    } else {
        count = 1;
    }
    if (outline) {
        if (value != 0) {
            count++;
        } else {
            count = 1;
        }
    }
    if (count > digitSlots) {
        width = digitSlots * STADIUM_SCORE_DIGIT_WIDTH / count;
    } else {
        width = STADIUM_SCORE_DIGIT_WIDTH;
    }
    x = x + digitSlots * STADIUM_SCORE_DIGIT_WIDTH - width;
    remaining = value;
    if (outline) {
        GXClearVtxDesc();
        GXSetTevColor(GX_TEVREG0, foreground);
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0, GX_CC_C0);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
        GXSetNumTexGens(0);
        GXSetNumChans(1);
        GXSetNumTevStages(1);
        GXSetLineWidth(18, GX_TO_ZERO);
        GXBegin(GX_LINES, GX_VTXFMT0, 4);
        GXPosition3f32(x, y, -0.5f);
        GXPosition3f32(x + width, y + STADIUM_SCORE_DIGIT_HEIGHT, -0.5f);
        GXPosition3f32(x + width, y, -0.5f);
        GXPosition3f32(x, y + STADIUM_SCORE_DIGIT_HEIGHT, -0.5f);
        GXEnd();
        GXSetLineWidth(6, GX_TO_ZERO);
        x -= width;
        count--;
    }
    for (i = 0; i < count; i++) {
        digit = remaining % 10;
        decodeStadiumAtlasGlyph(glyphs[digit], &column, &row, &cellWidth, &cellHeight, &page);
        drawStadiumGlyph(texture, x, y, x + width, y + STADIUM_SCORE_DIGIT_HEIGHT, column, row, cellWidth, cellHeight, foreground, background, 0);
        x -= width;
        remaining /= 10;
    }
}

// .text:0x00004A38 size:0x558 mapped:0x80643ACC
void drawInningScores(u8 stadium) {
    GXTexObj texture UNSET({ 0 }); // BUG: never given an image, so the digits are drawn from an uninitialised GXTexObj.
    GXColor colors[NUM_STADIUMS][2] = {
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
        {{0x66, 0x66, 0x66, 0xFF}, {0, 0, 0, 0xFF}},
    };
    s16 deadA[7] = {72, 148, 506, 288, 433, 252, 72};
    s16 deadB[7] = {0};
    s16 deadC[7][2] = {{16, 18}, {16, 18}, {16, 18}, {16, 18}, {16, 18}, {16, 18}, {16, 18}};
    s16 deadD[4] = {32, 16, 0, 0};
    s16 deadE[7][2] = {{6, 192}, {0, 138}};
    s16 deadF[7][2] = {{6, 214}, {0, 159}};
    s16 deadG[7][2] = {0};
    s16 firstInning[NUM_STADIUMS] = {10, 9};
    s16 topInnings[NUM_STADIUMS][2] = {{28, 192}, {18, 138}};
    s16 bottomInnings[NUM_STADIUMS][2] = {{28, 214}, {18, 159}};
    s16 topTotal[7][2] = {{250, 192}, {180, 138}};
    s16 bottomTotal[7][2] = {{250, 214}, {180, 159}};
    u8 digitSlots[NUM_STADIUMS] = {1, 1};
    s16 inningStep[7][2] = {{22, 18}, {18, 18}};
    s16 deadH[7][2] = {0};
    s16 deadI[7][2] = {0};
    s16 deadJ[7][2] = {{22, 18}, {18, 18}};
    s16 deadK[7][2] = {{0, 272}, {198, 138}};
    s16 deadL[7][2] = {{0, 298}, {198, 159}};
    u8 deadM[7] = {1, 1};
    s16 deadN[7][2] = {{24, 272}, {216, 138}};
    s16 deadO[7][2] = {{24, 298}, {216, 159}};
    s16 deadP[7][2] = {{0, 336}, {0, 362}, {0, 388}, {261, 117}, {261, 139}, {261, 161}};
    s16 deadQ[7][2] = {0};
    s16 deadR[7][2] = {0};
    s16 deadS[7][2] = {{16, 18}, {16, 16}};
    s16 deadT[7][2] = {{26, 18}, {21, 18}};
    s32 firstVisibleInning;
    s32 inning;
    s32 lastInning;
    s32 offset;
    u8 outline;
    s16* runs[2]; // runs[t][2 + 19 * t] is g_Scores.scores[t].byInning[inning - 1]

    GXInitTexObjLOD(&texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    firstVisibleInning = 1;
    if (g_Scores.Inning >= firstInning[stadium] + 1) {
        firstVisibleInning = firstInning[stadium] + 1;
    }
    lastInning = g_Scores.Inning;
    offset = 0;
    for (inning = firstVisibleInning, runs[0] = (s16*)&g_Scores + firstVisibleInning; inning <= lastInning;
         runs[0]++, inning++) {
        if (inning == g_Scores.Inning && runs[0][2] == 0 &&
            g_Scores.halfInning == 0 && g_GameLogic.EventTriggers_EndOfGame == 0) {
            break;
        }
        drawStadiumScoreDigits(&texture, topInnings[stadium][0] + offset,
                     topInnings[stadium][1], runs[0][2], 1,
                     colors[stadium][0], colors[stadium][1], 0);
        offset += inningStep[stadium][0];
    }
    drawStadiumScoreDigits(&texture, topTotal[stadium][0], topTotal[stadium][1],
                 g_Scores.scores[0].total, digitSlots[stadium],
                 colors[stadium][0], colors[stadium][1], 0);
    runs[1] = (s16*)&g_Scores + firstVisibleInning;

    if (g_GameLogic.EventTriggers_EndOfGame == 0) {
        lastInning = g_Scores.Inning + g_Scores.halfInning;
    } else {
        lastInning = g_Scores.inningLimit + 1;
    }
    offset = 0;
    for (; firstVisibleInning < lastInning; runs[1]++, firstVisibleInning++) {
        if (firstVisibleInning >= g_Scores.inningLimit && g_Scores.scores[1].total > g_Scores.scores[0].total) {
            outline = TRUE;
        } else {
            outline = FALSE;
        }
        if (firstVisibleInning == g_Scores.Inning && runs[1][21] == 0 &&
            outline == 0 && g_GameLogic.EventTriggers_EndOfGame == 0) {
            break;
        }
        drawStadiumScoreDigits(&texture, bottomInnings[stadium][0] + offset,
                     bottomInnings[stadium][1], runs[1][21], 1,
                     colors[stadium][0], colors[stadium][1], outline);
        offset += inningStep[stadium][0];
    }
    drawStadiumScoreDigits(&texture, bottomTotal[stadium][0], bottomTotal[stadium][1],
                 g_Scores.scores[1].total, digitSlots[stadium],
                 colors[stadium][0], colors[stadium][1], 0);
}

// .text:0x00004984 size:0xB4 mapped:0x80643A18
void setScoreboardOrtho(void) {
    Mtx identity;
    Mtx44 projection;
    GXSetZMode(TRUE, GX_ALWAYS, TRUE);
    GXSetScissor(0, 0, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT);
    C_MTXOrtho(projection, 0.0f, 480.0f,
               0.0f, 640.0f,
               0.5f, 1.5f);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    GXSetCullMode(GX_CULL_NONE);
    PSMTXIdentity(identity);
    GXLoadPosMtxImm(identity, 0);
    GXSetCurrentMtx(0);
}

// .text:0x000042CC size:0x6B8 mapped:0x80643360
void drawStadiumGlyph(GXTexObj* texture, s16 left, s16 top, s16 right, s16 bottom,
                  s16 textureX, s16 textureY, s16 textureWidth, s16 textureHeight,
                  GXColor foreground, GXColor background, u8 alternate) {
    volatile f32* fifo = (volatile f32*)GXFIFO_ADDR;
    f32 x0 = left;
    f32 y0 = top;
    f32 x1 = right;
    f32 y1 = bottom;
    // The SDK returns these as u16; the repo's GX prototypes declare u32.
    u32 texWidth = GXGetTexObjWidth(texture);
    u32 texHeight = GXGetTexObjHeight(texture);
    f32 u0 = (f32)textureX / (u16)texWidth;
    f32 v0 = (f32)textureY / (u16)texHeight;
    f32 u1 = (f32)(textureX + textureWidth) / (u16)texWidth;
    f32 v1 = (f32)(textureY + textureHeight) / (u16)texHeight;

    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTevColor(GX_TEVREG0, foreground);
    GXSetTevColor(GX_TEVREG1, background);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    if (!(alternate & 1)) {
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0, GX_CC_C1);
    } else {
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ONE, GX_CC_C0, GX_CC_C1);
    }
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    {
        f32 outerTop = y0 - 1.0f;
        f32 outerLeft = x0 - 1.0f;
        f32 outerRight = x1 + 1.0f;
        f32 outerBottom = y1 + 1.0f;

        *fifo = outerLeft; *fifo = outerTop; *fifo = -0.5f;
        *fifo = outerRight; *fifo = outerTop; *fifo = -0.5f;
        *fifo = outerRight; *fifo = outerBottom; *fifo = -0.5f;
        *fifo = outerLeft; *fifo = outerBottom; *fifo = -0.5f;
    }

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetNumChans(0);
    GXSetNumTexGens(1);
    GXSetNumTevStages(2);
    if (!(alternate & 1)) {
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_C0, GX_CC_C1);
        GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    } else {
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ONE);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_C0, GX_CC_C1);
        GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    }
    GXLoadTexObj(texture, GX_TEXMAP0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    *fifo = x0; *fifo = y0; *fifo = -0.5f; *fifo = u0; *fifo = v0;
    *fifo = x1; *fifo = y0; *fifo = -0.5f; *fifo = u1; *fifo = v0;
    *fifo = x1; *fifo = y1; *fifo = -0.5f; *fifo = u1; *fifo = v1;
    *fifo = x0; *fifo = y1; *fifo = -0.5f; *fifo = u0; *fifo = v1;
}

// .text:0x00003EE8 size:0x3E4 mapped:0x80642F7C
void drawStadiumTextureRect(void* textureRecord, s16 left, s16 top, s16 right, s16 bottom,
                  s16 textureX, s16 textureY, s16 textureWidth, s16 textureHeight) {
    TextureBody* record = textureRecord;
    GXTexObj texture;
    u16 height = record->height;
    u16 width = record->width;
    f32 x0 = left;
    f32 y0 = top;
    f32 x1 = right;
    f32 y1 = bottom;
    f32 s0 = (f32)textureX / width;
    f32 t0 = (f32)textureY / height;
    f32 s1 = (f32)(textureX + textureWidth) / width;
    f32 t1 = (f32)(textureY + textureHeight) / height;
    GXColor color = { 0xFF, 0xFF, 0xFF, 0xFF };

    GXInitTexObj(&texture, record->pixels, width, height, GX_TF_I4, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texture, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(0);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevColor(GX_TEVREG0, color);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXLoadTexObj(&texture, GX_TEXMAP0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(x0, y0, -0.5f);
    GXTexCoord2f32(s0, t0);
    GXPosition3f32(x1, y0, -0.5f);
    GXTexCoord2f32(s1, t0);
    GXPosition3f32(x1, y1, -0.5f);
    GXTexCoord2f32(s1, t1);
    GXPosition3f32(x0, y1, -0.5f);
    GXTexCoord2f32(s0, t1);
    GXEnd();
}

// .text:0x00003BE8 size:0x300 mapped:0x80642C7C
void drawStadiumTextureRectFixed(void* textureRecord, s16 left, s16 top, s16 right, s16 bottom,
                  s16 textureX, s16 textureY, s16 textureWidth, s16 textureHeight) {
    TextureBody* record = textureRecord;
    GXTexObj texture;
    f32 x0 = left;
    f32 y0 = top;
    f32 x1 = right;
    f32 y1 = bottom;
    GXColor color = { 0xFF, 0xFF, 0xFF, 0xFF };

    GXInitTexObj(&texture, record->pixels, record->width, record->height, GX_TF_I4, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_S16, 9);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(0);
    GXSetNumTexGens(1);
    GXSetTevColor(GX_TEVREG0, color);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXLoadTexObj(&texture, GX_TEXMAP0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(x0, y0, -0.5f);
    GXTexCoord2s16(textureX, textureY);
    GXPosition3f32(x1, y0, -0.5f);
    GXTexCoord2s16(textureX + textureWidth, textureY);
    GXPosition3f32(x1, y1, -0.5f);
    GXTexCoord2s16(textureX + textureWidth, textureY + textureHeight);
    GXPosition3f32(x0, y1, -0.5f);
    GXTexCoord2s16(textureX, textureY + textureHeight);
    GXEnd();
}

// .text:0x00003904 size:0x2E4 mapped:0x80642998
void drawStadiumAtlasText(s16 x, s16 y, int textIndex, const GXColor* foreground,
                  const GXColor* background, u8 alternate) {
    GXTexObj texture UNSET({ 0 }); // BUG: never given an image, as in drawInningScores.
    s16 column;
    s16 row;
    s16 cellWidth;
    s16 cellHeight;
    f32 drawWidth;
    f32 drawHeight;
    u16 code;
    u16* text;
    s16 initialX;

    text = screenTextArray.textBanks[TEXT_BANK_MENUS]->strings[textIndex];
    initialX = x;
    while (TRUE) {
        code = *text++;
        if (code & STADIUM_ATLAS_SKIP_FLAG) {
            switch (code & 0x3FFF) {
            case STADIUM_TEXT_CODE_END:
                return;
            case STADIUM_TEXT_CODE_HALF_CELL:
                x += STADIUM_ATLAS_HALF_CELL_SIZE;
                break;
            case STADIUM_TEXT_CODE_CELL:
                x += STADIUM_ATLAS_CELL_SIZE;
                break;
            case STADIUM_TEXT_CODE_NEWLINE:
                x = initialX;
                y += STADIUM_ATLAS_CELL_SIZE;
                break;
            }
            continue;
        }
        if (code & STADIUM_ATLAS_PAGED_FLAG) {
            code &= 0x7FFF;
            code %= STADIUM_ATLAS_CELLS_PER_PAGE;
            column = code % STADIUM_ATLAS_COLUMNS;
            row = (code / STADIUM_ATLAS_COLUMNS) * STADIUM_ATLAS_CELL_SIZE;
            column = column * STADIUM_ATLAS_CELL_SIZE;
            cellWidth = STADIUM_ATLAS_CELL_SIZE;
            cellHeight = STADIUM_ATLAS_CELL_SIZE;
            drawWidth = 16.0f;
            drawHeight = 18.0f;
        } else {
            column = code % STADIUM_ATLAS_HALF_COLUMNS;
            row = (code / STADIUM_ATLAS_HALF_COLUMNS) * STADIUM_ATLAS_CELL_SIZE;
            column = (column % 2 + column / 2 * 2) * STADIUM_ATLAS_HALF_CELL_SIZE;
            cellWidth = STADIUM_ATLAS_HALF_CELL_SIZE;
            cellHeight = STADIUM_ATLAS_CELL_SIZE;
            drawWidth = 8.0f;
            drawHeight = 18.0f;
        }
        GXInitTexObjLOD(&texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
        drawStadiumGlyph(&texture, x, y, x + drawWidth, y + drawHeight, column, row, cellWidth, cellHeight, *foreground, *background, alternate & 1);
        x += drawWidth;
    }
}

void queueStadiumObjectDraw(void (*func)(Mtx view, int flag, u32 pass)) {
    queuedStadiumObjectDraw[drawBufferIndex] = func;
}

void drawQueuedStadiumObjects(void* node) {
    int slot = !drawBufferIndex;
    if (queuedStadiumObjectDraw[slot] != 0) {
        int mode = getScissorMode() - 1;
        do {
            camera_803c639c_s* camera;
            setScissorAndProjection(mode);
            camera = getDrawCamera(mode);
            queuedStadiumObjectDraw[!drawBufferIndex](camera->view, 0, 0);
        } while (mode-- != 0);
        queuedStadiumObjectDraw[!drawBufferIndex] = 0;
    }
}

// Draws every bone of the layout whose bounding box is in view.
void drawStadiumLayout(void* object) {
    StadiumDrawTask* task = object;
    // Steps one bone at a time, so entry->bones[0] is the current bone. Indexing the bones needs other registers.
    ActorLayoutFile* entry;
    MtxPtr transform = task->transform;
    MtxPtr view = task->view;
    int i;
    ActorLayoutFile* layout = task->layout;
    struct DODisplayObj* dispObj;
    DODisplayDataPtr palette = (DODisplayDataPtr)layout->header.geoPaletteName;

    entry = layout;
    for (i = 0; i < layout->header.totalBones;
         entry = (ActorLayoutFile*)((ActorBone*)entry + 1), i++) {
        if (entry->bones[0].geoFileID == U16_MAX) {
            continue;
        }
        dispObj = (struct DODisplayObj*)palette->descriptorArray[entry->bones[0].geoFileID].layout;
        CTRLBuildMatrix(entry->bones[0].orientationCtrl, dispObj->worldMatrix);
        PSMTXConcat(transform, dispObj->worldMatrix, dispObj->worldMatrix);
        {
            Mtx modelView;
            Vec corners[8];
            PSMTXConcat(view, dispObj->worldMatrix, modelView);
            corners[0].x = dispObj->maxX; corners[0].y = dispObj->maxY; corners[0].z = dispObj->minZ;
            corners[1].x = dispObj->minX; corners[1].y = dispObj->maxY; corners[1].z = dispObj->minZ;
            corners[2].x = dispObj->minX; corners[2].y = dispObj->maxY; corners[2].z = dispObj->maxZ;
            corners[3].x = dispObj->maxX; corners[3].y = dispObj->maxY; corners[3].z = dispObj->maxZ;
            corners[4].x = dispObj->maxX; corners[4].y = dispObj->minY; corners[4].z = dispObj->minZ;
            corners[5].x = dispObj->minX; corners[5].y = dispObj->minY; corners[5].z = dispObj->minZ;
            corners[6].x = dispObj->minX; corners[6].y = dispObj->minY; corners[6].z = dispObj->maxZ;
            corners[7].x = dispObj->maxX; corners[7].y = dispObj->minY; corners[7].z = dispObj->maxZ;
            if (!checkObjectVisibility(task->viewIndex, corners, modelView)) {
                continue;
            }
        }
        if (entry->bones[0].drawFlags & ACT_BONE_Z_ALWAYS) {
            GXSetZMode(TRUE, GX_ALWAYS, TRUE);
        } else {
            GXSetZMode(TRUE, GX_LEQUAL, TRUE);
        }
        switch (entry->bones[0].drawFlags & ACT_BONE_BLEND_MASK) {
        case ACT_BONE_BLEND_ADD:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
            break;
        case ACT_BONE_BLEND_MULTIPLY:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCCOL, GX_BL_ZERO, GX_LO_CLEAR);
            break;
        default:
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        }
        DOVARender(dispObj, view, 0, 0);
    }
}

void setStadiumCopyClear(void) {
    if (IS_DISC_ERROR_ACTIVE() == 0) {
        GXColor clearColor = STADIUM_DRAW_STATE->settings.clearColor;
        GXSetCopyClear(clearColor, 0xFFFFFF);
    }
}

void setCrowdTextureSwapFunc(int func) {
    // Cast: func arrives as an int, which holds the callback address.
    crowdTextureSwapFunc.func = (void (*)(void))func;
}

void* getCrowdTextureSwapFunc(void) {
    return crowdTextureSwapFunc.func;
}
