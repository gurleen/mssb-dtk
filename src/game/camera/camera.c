#include "game/camera/camera.h"
#include "game/math/vec_math.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/camera/camera_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/stats/at_bat_types.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/team_management/character_tables.h"
#define REP_HEADER_DATA_FN getRepHeaderData_camera
// Angle limits of the replay shot sectors, in SANG units (4096 to a turn). An angle below the low
// limit, or above SANG_ANG_270, is the left sector; above the high limit it is the right sector.
#define REPLAY_SHOT_SECTOR_LOW_ANG 0x240
#define REPLAY_SHOT_SECTOR_HIGH_ANG 0x5c0
#include "header_rep_data.h"
#include "game/camera/camera_script.h"
#include "game/camera/cutscene_state.h"
#include "game/math/game_math.h"
#include "Dolphin/gx.h"
#include "Dolphin/rand.h"
#include "game/ball/collision_primitives.h"
#include "game/math/spline.h"
#include "main/graphics/camera_projection.h"
#include "main/graphics/screen_size.h"
#include "game/replay/replay_inputs.h"

typedef struct {
    /* 0x00 */ VecXYZ eye;
    /* 0x0C */ f32 zoom;
    /* 0x10 */ sAng angles[2]; // yaw, pitch
} CamFixedView; // size 0x14

typedef struct {
    /* 0x0 */ s16 views[3]; // rows of cameraFixedViews
    /* 0x6 */ s16 segmentFrames[2]; // 0 in [1] makes the path two views long
    /* 0xA */ u8 splineInd;
    // pad to 0xc
} CamViewPath;

typedef struct {
    /* 0x00 */ f32 scalePerSpeed;
    /* 0x04 */ f32 maxSpeedScale;
    /* 0x08 */ f32 maxThrownScale;
    /* 0x0C */ f32 minHeight;
    /* 0x10 */ f32 maxHeightAboveMin;
    /* 0x14 */ f32 scalePerHeight;
    /* 0x18 */ f32 heldScale;
} LiveCamDistParams;

typedef struct {
    /* 0x0 */ f32 minDist;
    /* 0x4 */ f32 maxDist;
    /* 0x8 */ f32 zoom;
    /* 0xC */ s16 frames;
} CamActionZoomParams;

typedef struct {
    /* 0x00 */ VecXYZ eye;
    /* 0x0C */ VecXYZ target;
    // The zoom goes from ...Near to ...Far as the ball gets from nearDist to farDist away.
    /* 0x18 */ f32 zoomNear;
    /* 0x1C */ f32 zoomFar;
    /* 0x20 */ f32 heldZoomNear; // while a fielder has the ball
    /* 0x24 */ f32 heldZoomFar;
    /* 0x28 */ f32 nearDist;
    /* 0x2C */ f32 farDist;
} CamReplayShot;

// Rows of cameraFixedViews used by number.
enum CAM_VIEW {
    CAM_VIEW_AT_BAT = 1,
    CAM_VIEW_AT_BAT_PRACTICE = 2,
    CAM_VIEW_REPLAY_AT_BAT = 77, // the first of four
    CAM_VIEW_MINIGAME_0x9 = 81,
    CAM_VIEW_CHAINCHOMP_SPRINT = 82,
    CAM_VIEW_PIRANHA_PANIC = 83,
    CAM_VIEW_STAR_DASH = 84,
    CAM_VIEW_BARREL_BATTER = 85,
    CAM_VIEW_WALLBALL = 86,
    CAM_VIEW_PRACTICE_BASERUNNING = 87,
    CAM_VIEW_MENU = 88,
};

// Where a liveBallReplayShots eye is. LEFT and RIGHT are as seen from home.
enum REPLAY_SHOT_AREA {
    REPLAY_SHOT_AREA_NONE = -1,
    REPLAY_SHOT_AREA_HOME = 0,
    REPLAY_SHOT_AREA_RIGHT = 1,
    REPLAY_SHOT_AREA_LEFT = 2,
    REPLAY_SHOT_AREA_RIGHT_OUTFIELD = 3,
    REPLAY_SHOT_AREA_LEFT_OUTFIELD = 4,
};

enum PRACTICE_VIEW_STATE {
    PRACTICE_VIEW_BLEND_IN = 0,
    PRACTICE_VIEW_HOLD = 1,
    PRACTICE_VIEW_BLEND_OUT = 2,
};

static struct {
    u32 counter;
    u8 unk_4[0x50];
} cameraShake;
static u32 lbl_3_bss_40; // never used

// Common .bss owned by this TU (0xDE94-0x1323C), defined last-to-first since
// MWCC emits common symbols in reverse order. mwld inflates the first one
// (g_CamScriptContext, real size 0x240) to the whole group's size (0x2AF4).
inMemCamera g_Camera;
inMemCamera* g_pCamera;
CamScriptContext g_CamScriptContext;

s16 atBatViewIds[2] = { CAM_VIEW_AT_BAT, CAM_VIEW_AT_BAT_PRACTICE };
// Frames after the hit until the live ball camera: normally, and after a star swing.
u8 framesToSwitchCam[2] = { 25, 45 };

CamFixedView cameraFixedViews[89] = {
    { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },      { { 0.00f, 6.00f, -10.58f }, 0.63f, { 0x400, -0xc2 } },
    { { 0.00f, 5.75f, -13.50f }, 0.63f, { 0x400, 0xf39 } },   { { 0.00f, 4.50f, -11.00f }, 1.00f, { 0x400, -0xa0 } },
    { { 0.00f, 3.10f, -10.20f }, 1.28f, { 0x400, -0x6c } },   { { 0.00f, 3.02f, -8.66f }, 0.80f, { 0x400, -0x71 } },
    { { 0.00f, 8.00f, -14.50f }, 0.80f, { 0x400, -0xc8 } },   { { 0.00f, 5.40f, -7.80f }, 0.58f, { 0x400, -0xe6 } },
    { { 0.00f, 5.40f, -7.80f }, 0.58f, { 0x400, -0xe6 } },    { { 0.00f, 5.40f, -7.80f }, 0.58f, { 0x400, -0xe6 } },
    { { -21.26f, 3.91f, -9.85f }, 0.75f, { 0xa1, -0x17 } },   { { -7.74f, 3.97f, -18.00f }, 0.72f, { 0x2f3, -0x7 } },
    { { 2.51f, 1.50f, -11.78f }, 0.70f, { 0x473, 0xf } },     { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },
    { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },      { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },
    { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },      { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },
    { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },      { { 0.00f, 1.00f, -5.00f }, 1.00f, { 0x400, 0xa } },
    { { -22.82f, 9.51f, 27.07f }, 0.65f, { 0xdc8, -0x59 } },  { { -20.14f, 3.83f, 5.92f }, 0.65f, { 0xae, 0x38 } },
    { { -10.79f, 5.18f, 2.75f }, 0.75f, { 0x38d, 0x1d } },    { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },
    { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },   { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } },
    { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },   { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },
    { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } }, { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },
    { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },   { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } },
    { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },   { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },
    { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } }, { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },
    { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },   { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } },
    { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },   { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },
    { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } }, { { -30.79f, 7.76f, 40.71f }, 0.73f, { 0x2e4, 0x1e } },
    { { -30.81f, 7.61f, 40.49f }, 0.74f, { 0x14f, 0x32 } },   { { -10.65f, 2.58f, -12.77f }, 0.80f, { 0x258, -0x12 } },
    { { 55.65f, 18.80f, 70.30f }, 1.00f, { 0x9ff, -0xac } },  { { 50.85f, 18.80f, 75.15f }, 1.00f, { 0x9ff, -0xac } },
    { { 50.85f, 18.80f, 75.15f }, 1.00f, { 0x9ff, -0xac } },  { { -55.65f, 18.80f, 70.30f }, 1.00f, { 0xe07, -0xac } },
    { { -50.85f, 18.80f, 75.15f }, 1.00f, { 0xe07, -0xac } }, { { -50.85f, 18.80f, 75.15f }, 1.00f, { 0xe07, -0xac } },
    { { 13.25f, 1.55f, -11.90f }, 1.00f, { 0x716, 0xb } },    { { 13.25f, 1.55f, -11.90f }, 1.00f, { 0x406, 0xb } },
    { { 13.25f, 1.55f, -11.90f }, 1.00f, { 0x406, 0xb } },    { { -13.25f, 1.55f, -11.90f }, 1.00f, { 0xea, 0xb } },
    { { -13.25f, 1.55f, -11.90f }, 1.00f, { 0x3fa, 0xb } },   { { -13.25f, 1.55f, -11.90f }, 1.00f, { 0x3fa, 0xb } },
    { { 0.00f, 59.60f, 21.25f }, 1.00f, { 0xc00, -0x3c5 } },  { { 0.00f, 59.60f, 36.85f }, 1.00f, { 0xc00, -0x3c5 } },
    { { 0.00f, 59.60f, 36.85f }, 1.00f, { 0xc00, -0x3c5 } },  { { 10.10f, 1.40f, -7.65f }, 1.00f, { 0x64d, 0x8 } },
    { { 1.44f, 1.95f, 21.70f }, 1.00f, { 0xbbb, -0x22 } },    { { 10.10f, 1.40f, -7.65f }, 1.00f, { 0x64d, 0x8 } },
    { { -22.30f, 3.00f, -4.00f }, 1.00f, { 0x134, -0x22 } },  { { -22.30f, 3.00f, -4.40f }, 1.00f, { 0xd6, -0x22 } },
    { { 0.00f, 3.24f, -11.90f }, 1.30f, { 0x400, -0x60 } },   { { 3.61f, 0.32f, -0.34f }, 1.30f, { 0x7f5, 0x7 } },
    { { 3.61f, 1.33f, -2.01f }, 1.30f, { 0x6e7, -0x2e } },    { { 3.61f, 0.32f, -0.34f }, 1.30f, { 0x7f5, 0x7 } },
    { { 3.61f, 1.33f, -2.01f }, 1.30f, { 0x6e7, -0x2e } },    { { -3.61f, 0.32f, -0.34f }, 1.30f, { 0xb, 0x7 } },
    { { -3.61f, 1.33f, -2.01f }, 1.30f, { 0x119, -0x2e } },   { { -3.61f, 0.32f, -0.34f }, 1.30f, { 0xb, 0x7 } },
    { { -3.61f, 1.33f, -2.01f }, 1.30f, { 0x119, -0x2e } },   { { 0.00f, 0.81f, 12.04f }, 1.30f, { 0x400, 0x16 } },
    { { 0.00f, 2.45f, 12.04f }, 1.30f, { 0x400, -0x6a } },    { { 0.00f, 0.81f, 12.04f }, 1.30f, { 0x400, 0x16 } },
    { { 0.00f, 2.45f, 12.04f }, 1.30f, { 0x400, -0x6a } },    { { -4.00f, 1.00f, 32.50f }, 1.40f, { 0xc62, 0x12 } },
    { { -11.25f, 3.40f, -12.50f }, 0.80f, { 0x291, -0x5b } }, { { 4.00f, 1.00f, 32.50f }, 1.40f, { 0xb9e, 0x12 } },
    { { 11.25f, 3.40f, -12.50f }, 0.80f, { 0x56f, -0x5b } },  { { 0.00f, 57.01f, -46.52f }, 1.00f, { 0x400, 0xe24 } },
    { { 0.00f, 57.01f, -46.52f }, 1.00f, { 0x400, 0xe24 } },  { { 0.00f, 13.64f, -43.81f }, 0.89f, { 0x400, 0xfa7 } },
    { { 0.00f, 76.45f, -58.87f }, 1.57f, { 0x400, 0xe09 } },  { { 0.00f, 5.25f, -13.50f }, 0.54f, { 0x400, 0xfc5 } },
    { { -9.56f, 7.48f, -10.95f }, 0.64f, { 0x2e3, 0xf3e } },  { { 0.00f, 57.01f, -46.52f }, 1.00f, { 0x400, 0xe24 } },
    { { 0.00f, 0.80f, -20.00f }, 1.00f, { 0x400, 0x0 } },
};
CamViewPath cameraViewPaths[34] = {
    { { 0xa, 0xb, 0xc}, { 0xc8, 0x12c }, 0x1 },
    { { 0xa, 0xb, 0xc}, { 0xc8, 0x12c }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x0, 0x1, 0x2}, { 0x64, 0x64 }, 0x1 },
    { { 0x14, 0x15, 0x16}, { 0xdc, 0xb4 }, 0x1 },
    { { 0x17, 0x18, 0x19}, { 0x104, 0xb4 }, 0x1 },
    { { 0x1a, 0x1b, 0x1c}, { 0x104, 0xb4 }, 0x1 },
    { { 0x1d, 0x1e, 0x1f}, { 0x104, 0xb4 }, 0x1 },
    { { 0x20, 0x21, 0x22}, { 0x104, 0xb4 }, 0x1 },
    { { 0x23, 0x24, 0x25}, { 0x104, 0xb4 }, 0x1 },
    { { 0x26, 0x27, 0x28}, { 0x104, 0xb4 }, 0x1 },
    { { 0x29, 0x2a, 0x2b}, { 0x104, 0xb4 }, 0x1 },
    { { 0x41, 0x42, 0x43}, { 0x12c, 0x0 }, 0x0 },
    { { 0x44, 0x45, 0x46}, { 0x12c, 0x0 }, 0x0 },
    { { 0x47, 0x48, 0x49}, { 0x12c, 0x0 }, 0x0 },
    { { 0x4a, 0x4b, 0x4c}, { 0x12c, 0x0 }, 0x0 },
    { { 0x4d, 0x4e, 0x4f}, { 0x12c, 0x0 }, 0x0 },
    { { 0x3b, 0x3b, 0x3b}, { 0x64, 0x0 }, 0x0 },
    { { 0x3c, 0x3c, 0x3c}, { 0x64, 0x0 }, 0x0 },
    { { 0x3d, 0x3d, 0x3d}, { 0x64, 0x0 }, 0x0 },
    { { 0x3e, 0x3f, 0x3f}, { 0xc8, 0x0 }, 0x0 },
    { { 0x3b, 0x3b, 0x3b}, { 0x64, 0x0 }, 0x0 },
    { { 0x41, 0x42, 0x40}, { 0x3c, 0x3c }, 0x0 },
    { { 0x43, 0x44, 0x40}, { 0x3c, 0x3c }, 0x0 },
    { { 0x45, 0x46, 0x40}, { 0x3c, 0x3c }, 0x0 },
    { { 0x47, 0x48, 0x40}, { 0x3c, 0x3c }, 0x0 },
    { { 0x49, 0x4a, 0x40}, { 0x3c, 0x3c }, 0x0 },
    { { 0x4b, 0x4c, 0x40}, { 0x3c, 0x3c }, 0x0 }
};

typedef struct{
    /* 0x00 */ f32 zoneZ[5]; // z where each liveCamZones row applies, blended in between
    /* 0x14 */ f32 pullZ;    // the target's z is pulled toward this by the zone's pullWeight
    /* 0x18 */ f32 xScale;
} LiveCamTargetParams;

LiveCamTargetParams liveCamTargetParams = {
    { -20, -10, -3, 40, 100 },
    50,
    0.9,
};

typedef struct {
    /* 0x0 */ f32 pitch;
    /* 0x4 */ f32 dist;
    /* 0x8 */ f32 pullWeight;
} LiveCamZone;

LiveCamZone liveCamZones[] = {
    { -1.2, 60, 0.1 }, { -0.7, 60, 0.2 }, { -0.48, 40, 0.2 }, { -0.5, 50, 0.2 }, { -0.6, 60, 0.2 },
};

typedef struct {
    /* 0x0 */ f32 maxYawX; // the target's x where the yaw reaches maxYaw
    /* 0x4 */ f32 maxYaw;
} LiveCamYawParams;

LiveCamYawParams liveCamYawParams = {
    70,
    0.65,
};

LiveCamDistParams liveCamDistParams = {
    0.1f, 1.25f, 1.1f, 5.f, 17.f, 0.02f, 1.f,
};

CamReplayShot liveBallReplayShots[12] = {
    { { 0, 5.5, -10 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { 0, 8, -10 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { 30, 10.5, 1.5 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { 13.5, 8.5, -13.5 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { 48, 17, 22 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { -30, 10.5, 1.5 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { -13.5, 8.5, -13.5 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { -48, 17, 22 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { 17, 17, 80 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { 55.45, 8, 75.85 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { -17, 17, 80 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
    { { -55.45, 8, 75.85 }, { 0, 2, 5 }, 1, 3, 1.5, 4, 30, 100 },
};
u8 liveBallReplayShotAreas[12] = {
    0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 4,
};
CamFixedView minigameResultsViews[] = {
    { { 0.00f, 1.24f, -19.15f }, 0.86f, { 0x400, 0x25 } },  { { 0.00f, 2.58f, -12.36f }, 0.51f, { 0x400, 0xff5 } },
    { { 0.00f, 2.58f, -12.36f }, 0.51f, { 0x400, 0xff5 } }, { { 0.00f, 2.58f, -12.36f }, 0.51f, { 0x400, 0xff5 } },
    { { 0.00f, 2.58f, -12.36f }, 0.51f, { 0x400, 0xff5 } }, { { 0.00f, 2.58f, -12.36f }, 0.51f, { 0x400, 0xff5 } },
    { { 0.00f, 2.58f, -12.36f }, 0.51f, { 0x400, 0xff5 } }, { { 0.00f, 2.98f, -19.26f }, 0.71f, { 0x400, 0x1f } },
    { { 0.00f, 2.98f, -19.26f }, 0.71f, { 0x400, 0x1f } },  { { 0.00f, 2.98f, -19.26f }, 0.71f, { 0x400, 0x1f } },
    { { 0.00f, 2.98f, -14.26f }, 0.71f, { 0x400, 0x1f } },  { { 0.00f, 2.98f, -19.26f }, 0.71f, { 0x400, 0x1f } },
    { { 0.00f, 2.98f, -19.26f }, 0.71f, { 0x400, 0x1f } },  { { 0.00f, 2.98f, -19.26f }, 0.71f, { 0x400, 0x1f } },
};
CamFixedView practiceViews[1] = {
    { { 0, 5.75, -2.4 }, 0.63f, 0x0400, -0xc2 },
};
s16 practiceViewBlendFrames = 12;
CamActionZoomParams actionZoomParams[] = {
    { 25.00f, 30.00f, 1.00f, 0x2d }, { 30.00f, 35.00f, 1.00f, 0x2d }, { 25.00f, 30.00f, 1.00f, 0x3c },
    { 25.00f, 30.00f, 1.00f, 0x1e }, { 25.00f, 30.00f, 1.00f, 0x2d },
};

// FABRICATED
inline void camLoadView(CamFixedView* view) {
    VEC_COPY(&g_pCamera->viewEye, &view->eye);
    g_pCamera->viewYaw = view->angles[0];
    g_pCamera->viewPitch = view->angles[1];
    g_pCamera->zoom = view->zoom;
}

static inline void camera_setEyeAndTarget(Vec* offset, f32 cosYaw, f32 sinYaw);

#define CAM_AIM_CALCULATE(pitch, radius, sinPitch, yaw, sinYaw, cosYaw, offset) \
    do { \
        pitch = shortAngleToRad_Capped(g_pCamera->viewPitch); \
        radius = COSF(pitch) * 20.0f; \
        sinPitch = SINF(pitch); \
        yaw = shortAngleToRad_Capped(g_pCamera->viewYaw); \
        cosYaw = COSF(yaw); \
        sinYaw = SINF(yaw); \
        offset.x = cosYaw * radius; \
        offset.z = sinYaw * radius; \
        offset.y = sinPitch * 20.0f; \
        camera_setEyeAndTarget(&offset, cosYaw, sinYaw); \
    } while (0)

#define CAM_AIM_FROM_VIEW_ANGLES() \
    do { \
        f32 cosYaw; \
        f32 radius; \
        f32 pitch; \
        f32 sinPitch; \
        f32 yaw; \
        f32 sinYaw; \
        Vec offset; \
        CAM_AIM_CALCULATE(pitch, radius, sinPitch, yaw, sinYaw, cosYaw, offset); \
    } while (0)

// The two sites share the pitch and radius temporaries in reverse order.
#define CAM_AIM_PRIMARY(pitch, radius) \
    do { \
        Vec offset; \
        f32 sinPitch; \
        f32 yaw; \
        f32 sinYaw; \
        f32 cosYaw; \
        CAM_AIM_CALCULATE(pitch, radius, sinPitch, yaw, sinYaw, cosYaw, offset); \
    } while (0)

#define CAM_AIM_SECONDARY(pitch, radius) \
    do { \
        Vec offset; \
        f32 sinYaw; \
        f32 yaw; \
        f32 sinPitch; \
        f32 cosYaw; \
        CAM_AIM_CALCULATE(pitch, radius, sinPitch, yaw, sinYaw, cosYaw, offset); \
    } while (0)

// .text:0x0001CE90 size:0x9DC mapped:0x8065BF24
void cameraControl(void) {
    f32 radiusOrPitch;
    f32 pitchOrRadius;
    u8 status;

    g_pCamera = &g_Camera;
    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_DEFAULT || status == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
        camera_resetForAtBat();
    }

// A flag and an outer loop, or an inline helper called twice, compile to longer code.
rescan:
    g_pCamera->viewport = getScissorMode();
    if (g_pCamera->viewport > 2) {
        g_pCamera->viewport = 2;
    }

    while (g_pCamera->viewport != 0) {
        g_pCamera->viewport -= (g_pCamera->viewport != 0);
        g_CamScriptContext.script = &g_pCamera->scripts[g_pCamera->viewport];

        if (g_CamScriptContext.script->activeInd != 0) {
            camScript_update();
            if (g_pCamera->splitScreenStarted == 1) {
                g_pCamera->splitScreenStarted = 0;
                goto rescan;
            }
        } else if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B &&
                   g_GameLogic.gameStatus <= GAME_STATUS_MINIGAME_READY) {
            camLoadView(&cameraFixedViews[CAM_VIEW_MENU]);
            CAM_AIM_PRIMARY(pitchOrRadius, radiusOrPitch);
        } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_NONE ||
                   g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_TOY_FIELD ||
                   g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING ||
                   g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_FIELDING) {
            camera_updateForGameStatus();
        } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
            camLoadView(&cameraFixedViews[CAM_VIEW_MENU]);
            CAM_AIM_SECONDARY(radiusOrPitch, pitchOrRadius);
        } else if ((u8)(g_GameLogic.secondaryGameMode - SECONDARY_GAME_MODE_BOBOMB_DERBY) <= 3 ||
                   (u8)(g_GameLogic.secondaryGameMode - SECONDARY_GAME_MODE_STAR_DASH) <= 1 ||
                   g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PIRANHA_PANIC) {
            camera_updateForGameStatus();
        } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING) {
            camLoadView(&cameraFixedViews[CAM_VIEW_PRACTICE_BASERUNNING]);
            CAM_AIM_SECONDARY(radiusOrPitch, pitchOrRadius);
        } else if ((u8)(g_GameLogic.secondaryGameMode - SECONDARY_GAME_MODE_PRACTICE_PITCHING) <= 1 ||
                   g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING) {
            camera_updateForGameStatus();
            if (g_Practice.instructionNumber >= 0) {
                camera_updatePracticeView();
            } else {
                g_Camera.practiceViewActive = 0;
            }
        } else {
            camera_setDefaultView();
        }

        camera_applyToViewport();
        if (g_GameLogic.sceneID == SCENE_ID_LIVE_BALL) {
            ((u8*)&g_StadiumDetails)[0x774] = 1;
        } else {
            ((u8*)&g_StadiumDetails)[0x774] = 0;
        }
    }

    if (g_Stats.replayInd != 0 && g_Stats.replayReason != REPLAY_REASON_12) {
        camera_checkReplayEvents();
    }
    if (g_Stats.atBatPitchThrown != 0) {
        camera_recordPlayMarks();
    }
}

// .text:0x0001CCC8 size:0x1C8 mapped:0x8065BD5C
void camera_init(void) {
    g_pCamera = &g_Camera;
    g_pCamera->_28A6 = 0;
    g_pCamera->viewIdx = 0;
    g_pCamera->moveForward = 0.f;
    g_pCamera->moveSideways = 0.f;
    g_pCamera->actionZoomActive = 0;
    camera_resetForAtBat();
    camera_resetLiveBall();
    g_Camera.practiceViewActive = 0;
    g_Camera.practiceViewRequest = PRACTICE_VIEW_REQUEST_NONE;
    camScript_initScripts();
    camScript_initMotions();
}

// .text:0x0001CBCC size:0xFC mapped:0x8065BC60
void camera_resetForAtBat(void) {
    g_GameLogic.sceneID = SCENE_ID_AT_BAT;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
        g_pCamera->defaultAtBatView = atBatViewIds[1];
    } else {
        g_pCamera->defaultAtBatView = atBatViewIds[0];
    }
    g_pCamera->replayCamFrames = 0;
    g_pCamera->replayShot = 0;
    camera_resetLiveBall();
}

// .text:0x0001CAC0 size:0x10C mapped:0x8065BB54
void camera_applyToViewport(void) {
    camera_803c639c_s* viewportCam = getCameraByMode(g_pCamera->viewport);
    viewportCam->eye.x = g_pCamera->eye.x;
    viewportCam->eye.y = -g_pCamera->eye.y;
    viewportCam->eye.z = g_pCamera->eye.z;

    viewportCam->target.x = g_pCamera->target.x;
    viewportCam->target.y = -g_pCamera->target.y;
    viewportCam->target.z = g_pCamera->target.z;

    if (g_CamScriptContext.script->useScriptFov == 0) {
        viewportCam->zoom = g_pCamera->zoom;
    } else {
        viewportCam->zoom =
            36.0 / tan(g_CamScriptContext.script->fov * (1.f / (PI / 180.f)) / (2.f * (180.f / PI))) / 2.0 / 74.0;
    }
}

static inline void camera_setEyeAndTarget(Vec* offset, f32 cosYaw, f32 sinYaw) {
    VEC_COPY(&g_pCamera->prevEye, &g_pCamera->eye);

    g_pCamera->viewEye.x += cosYaw * g_pCamera->moveForward;
    g_pCamera->viewEye.z += sinYaw * g_pCamera->moveForward;

    g_pCamera->viewEye.x += sinYaw * g_pCamera->moveSideways;
    g_pCamera->viewEye.z -= cosYaw * g_pCamera->moveSideways;

    VEC_ADD(&g_pCamera->target, offset, &g_pCamera->viewEye);
    VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);

    g_pCamera->moveForward = 0.0f;
    g_pCamera->moveSideways = 0.0f;
}

static inline void camSelectAtBatView(void) {
    if (g_GameLogic.sceneID == SCENE_ID_REPLAY_AT_BAT) {
        if (g_pCamera->atBatCamFrames == 0) {
            g_pCamera->viewIdx = RandomInt_Sim(4) + CAM_VIEW_REPLAY_AT_BAT;
        }
    } else {
        g_pCamera->viewIdx = g_pCamera->defaultAtBatView;
    }
    camLoadView(&cameraFixedViews[g_pCamera->viewIdx]);
}

// .text:0x0001C8AC size:0x214 mapped:0x8065B940
void camera_aimFromAngles(BOOL useRadians) {
    f32 sinYaw;
    f32 cosYaw;
    f32 angle;
    f32 radius;
    Vec offset;
    if (useRadians) {
        angle = radianAngleReduction(g_pCamera->viewPitchRad);
    } else {
        angle = shortAngleToRad_Capped(g_pCamera->viewPitch);
    }
    radius = COSF(angle) * 20.f;
    cosYaw = SINF(angle) * 20.f;
    offset.y = cosYaw;
    if (useRadians) {
        angle = radianAngleReduction(g_pCamera->viewYawRad);
    }else {
        angle = shortAngleToRad_Capped(g_pCamera->viewYaw);
    }
    cosYaw = COSF(angle);
    sinYaw = SINF(angle);
    offset.x = cosYaw * radius;
    offset.z = sinYaw * radius;
    
    camera_setEyeAndTarget(&offset, cosYaw, sinYaw);
}

// .text:0x0001C8A8 size:0x4 mapped:0x8065B93C
void fn_3_1C8A8(void) {
    return;
}

// .text:0x0001C898 size:0x10 mapped:0x8065B92C
u8 camera_getSceneID(void) {
    return g_GameLogic.sceneID;
}

// .text:0x0001C684 size:0x214 mapped:0x8065B718
void camera_loadCurrentView(void) {
    f32 cosYaw;
    f32 radius;
    f32 pitch;
    f32 sinPitch;
    f32 yaw;
    f32 sinYaw;
    Vec offset;
    CamFixedView* view = &cameraFixedViews[g_pCamera->viewIdx];
    VEC_COPY(&g_pCamera->viewEye, &view->eye);
    g_pCamera->viewYaw = view->angles[0];
    g_pCamera->viewPitch = view->angles[1];
    g_pCamera->zoom = view->zoom;

    pitch = shortAngleToRad_Capped(g_pCamera->viewPitch);
    radius = COSF(pitch) * 20.f;
    sinPitch = SINF(pitch);

    yaw = shortAngleToRad_Capped(g_pCamera->viewYaw);
    cosYaw = COSF(yaw);
    sinYaw = SINF(yaw);
    
    offset.x = cosYaw * radius;
    offset.z = sinYaw * radius;
    offset.y = sinPitch * 20.f;
    camera_setEyeAndTarget(&offset, cosYaw, sinYaw);
}

static inline f32 cameraInterpolate(f32 from, f32 to, f32 fraction) {
    return (to - from) * fraction + from;
}

// .text:0x0001C1B0 size:0x4D4 mapped:0x8065B244
void camera_matchLiveBall(void) {
    int i;
    f32 zoneFraction;
    f32 zoneLength;
    f32 dist;
    f32 dirX;
    f32 dirY;
    f32 dirZ;
    f32 cosYaw;
    f32 length;
    f32 ratio;
    Vec offset;
    matchCamera_setPastAndCurrentTarget();
    camera_match_setMovement();
    for (i = 3; i > 0; i--) {
        if (g_pCamera->liveTarget.z > liveCamTargetParams.zoneZ[i]) {
            break;
        }
    }
    {
        f32 weight;
        zoneLength = (liveCamTargetParams.zoneZ[i + 1] - liveCamTargetParams.zoneZ[i]);
        zoneFraction = (g_pCamera->liveTarget.z - liveCamTargetParams.zoneZ[i]) / zoneLength;
        weight = cameraInterpolate(liveCamZones[i].pullWeight, liveCamZones[i + 1].pullWeight, ((g_pCamera->liveTarget.z - liveCamTargetParams.zoneZ[i]) / zoneLength));
        g_pCamera->liveTarget.z = -((weight * (g_pCamera->liveTarget.z - liveCamTargetParams.pullZ)) - g_pCamera->liveTarget.z);
    }
    g_pCamera->liveTarget.x *= liveCamTargetParams.xScale;
    if (g_Ball.currentStarSwing == 0 && g_pCamera->targetBlendFrames != 0) {
        f32 scale = (g_pCamera->targetBlendFrames - 1) / (f32)g_pCamera->targetBlendFrames;
        VEC_SUB(&offset, &g_pCamera->livePrevTarget, &g_pCamera->liveTarget);
        VEC_SCALE(&offset, &offset, scale);
        VEC_ADD(&g_pCamera->liveTarget, &g_pCamera->liveTarget, &offset);
        g_pCamera->targetBlendFrames--;
    }
    g_pCamera->livePitch = liveCamZones[i].pitch + zoneFraction * (liveCamZones[i + 1].pitch - liveCamZones[i].pitch);
    g_pCamera->liveDist = liveCamZones[i].dist + zoneFraction * (liveCamZones[i + 1].dist - liveCamZones[i].dist);
    camera_match_updateDistScale();
    dist = g_pCamera->liveDist * g_pCamera->liveDistScale;
    g_pCamera->liveYaw = (g_pCamera->liveTarget.x / liveCamYawParams.maxYawX) * liveCamYawParams.maxYaw;

    if (g_pCamera->liveYaw < 0.001f && g_pCamera->liveYaw > -0.001f) {
        g_pCamera->liveYaw = 0.0f;
    }
    if (g_pCamera->livePitch < 0.001f && g_pCamera->livePitch > -0.001f) {
        g_pCamera->livePitch = 0.0f;
    }
    getComponentsFromRad(g_pCamera->livePitch, &dirZ, &dirY);
    getComponentsFromRad(g_pCamera->liveYaw, &cosYaw, &dirX);

    ratio = (dirZ / cosYaw);
    dirX *= ratio;
    ratio = SQ(dirX) + SQ(dirY) + SQ(dirZ);
    length = dolsqrtf2(ratio);

    dirX /= length;
    dirY /= length;
    dirZ /= length;

    offset.x = -(dist * dirX);
    offset.y = -(dist * dirY);
    offset.z = -(dist * dirZ);

    VEC_COPY(&g_pCamera->prevEye, &g_pCamera->eye);
    VEC_COPY(&g_pCamera->target, &g_pCamera->liveTarget);
    VEC_ADD(&g_pCamera->eye, &g_pCamera->liveTarget, &offset);
    g_pCamera->zoom = 1.0f;

    if (g_pCamera->actionZoomActive != 0) {
        camera_updateActionZoom();
    }   
}

// .text:0x0001C130 size:0x80 mapped:0x8065B1C4
void camera_resetLiveBall(void) {
    g_pCamera->liveLead.x = 0.f;
    g_pCamera->liveLead.y = 0.f;
    g_pCamera->liveLead.z = 0.f;
    g_pCamera->_0C0 = 0.f;
    g_pCamera->liveDistScale = 1.f;
    g_pCamera->ballPosFrozenInd = 0;
    g_pCamera->deepHitLeadFrames = -1;
    g_pCamera->deepHitLeadX = 0.f;
    g_pCamera->deepHitLeadZ = 0.f;
    g_pCamera->deepHitLeadDist = 0.f;
    g_pCamera->targetBlendFrames = 0;
}

// .text:0x0001C0B0 size:0x80 mapped:0x8065B144
void camera_resetLiveBallWrapper(void) {
    camera_resetLiveBall();
}

// .text:0x0001BA18 size:0x698 mapped:0x8065AAAC
void matchCamera_setPastAndCurrentTarget(void) {
    int i;
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE && g_pCamera->ballPosFrozenInd == 0) {
        g_pCamera->ballPosFrozenInd = 1;
        VEC_COPY(&g_pCamera->frozenBallPos, &g_Ball.ballPosition);
    }
    
    if (g_BallsStrikesOuts.outs >= 3) {
        if (g_GameLogic.framesInLiveBallScene <= 10) {
            VEC_COPY(&g_pCamera->frozenBallPos, &g_Ball.ballPosition);
        } else {
            VEC_COPY(&g_pCamera->frozenBallPos, &g_pCamera->ballPosHistory[0]);
        }
    }

    if ((g_pCamera->ballPosFrozenInd != 0 || g_BallsStrikesOuts.outs >= 3) && g_GameLogic.framesInLiveBallScene >= 10) {
        for (i = BALL_POS_HISTORY_COUNT - 1; i > 0; i--) {
            VEC_COPY(&g_pCamera->ballPosHistory[i], &g_pCamera->ballPosHistory[i - 1]);
        }
        VEC_COPY(&g_pCamera->ballPosHistory[0], &g_pCamera->frozenBallPos);
    } else if (g_Ball.hitNoteBlockInd != 0) {
        for (i = BALL_POS_HISTORY_COUNT - 1; i > 0; i--) {
            VEC_COPY(&g_pCamera->ballPosHistory[i], &g_pCamera->ballPosHistory[i - 1]);
        }
    } else if (g_Ball.catchAnimationTotalFrames != 0 || g_Ball.fielderActionOccuring) {
        for (i = BALL_POS_HISTORY_COUNT - 1; i > 0; i--) {
            VEC_COPY(&g_pCamera->ballPosHistory[i], &g_pCamera->ballPosHistory[i - 1]);
        }
        VEC_COPY(&g_pCamera->ballPosHistory[0], &g_Ball.fielderActionCatchCoords);
    } else if (g_Ball.warioWaluGarlicIsActive != 0) {
        for (i = BALL_POS_HISTORY_COUNT - 1; i > 0; i--) {
            VEC_COPY(&g_pCamera->ballPosHistory[i], &g_Ball.warioStarHitCoords[i + 2]);
        }
        VEC_COPY(&g_pCamera->ballPosHistory[0], &g_Ball.warioStarHitCoords[0]);
        g_pCamera->targetBlendFrames = 30;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_Ball.fielderWBallIndex >= 0) {
        for (i = BALL_POS_HISTORY_COUNT - 1; i > 0; i--) {
            VEC_COPY(&g_pCamera->ballPosHistory[i], &g_pCamera->ballPosHistory[i - 1]);
        }
    } else {
        for (i = BALL_POS_HISTORY_COUNT - 1; i > 0; i--) {
            VEC_COPY(&g_pCamera->ballPosHistory[i], &g_Ball.pastCoordinates[i - 1]);
        }
        VEC_COPY(&g_pCamera->ballPosHistory[0], &g_Ball.ballPosition);
    }
}

// .text:0x0001B370 size:0x6A8 mapped:0x8065A404
void camera_match_setMovement(void) {
    Vec average;
    Vec ballMove;
    s32 i;
    f32 speed;
    average.x = 0.0f;
    average.y = 0.0f;
    average.z = 0.0f;
    VEC_COPY(&g_pCamera->livePrevTarget, &g_pCamera->liveTarget);
    for (i = 0; i < BALL_POS_HISTORY_COUNT; i++) {
        VEC_ADD(&average, &average, &g_pCamera->ballPosHistory[i]);
    }
    VEC_SCALE(&average, &average, (1.f / BALL_POS_HISTORY_COUNT));
    VEC_SUB(&ballMove, &g_pCamera->ballPosHistory[0], &g_pCamera->ballPosHistory[1]);
    speed = VEC_LENGTH_XZ(&ballMove);
    if ((g_Ball.ballState == BALL_STATE_HIT && speed > 0.f) || (g_GameLogic.framesInLiveBallScene <= 0 && speed > 0.f)) {
        ballMove.x /= speed;
        ballMove.z /= speed;
        speed *= 10.f;
        if (speed > 5.f) {
            speed = 5.f;
        }

        {
            f32 leadX = ballMove.x * speed;
            f32 leadZ = ballMove.z * speed;
            g_pCamera->liveLead.x = (leadX * 0.2f) + (g_pCamera->liveLead.x * 0.8f);
            g_pCamera->liveLead.z = (leadZ * 0.2f) + (g_pCamera->liveLead.z * 0.8f);
        }
        if (g_pCamera->deepHitLeadFrames < 0) {
            g_pCamera->deepHitLeadFrames = 0;
            if (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome > 50.f) {
                int anglePastFoulLine = 0x100;
                f32 height;
                g_pCamera->deepHitLeadFrames = g_Ball.framesUntilBallHitsGround - 10;
                g_pCamera->deepHitLeadDist = (g_Ball.physicsSubstruct.hitLandingSpotDistFromHome - 50.f) * 0.2f;
                if (g_Ball.landingSpotAngle < 0x1c0) {
                    anglePastFoulLine = g_Ball.landingSpotAngle - 0xc0;
                    if (anglePastFoulLine < 0) {
                        anglePastFoulLine = 0;
                    }
                } else if (g_Ball.landingSpotAngle > 0x640) {
                    anglePastFoulLine = 0x740 - g_Ball.landingSpotAngle;
                    if (anglePastFoulLine < 0) {
                        anglePastFoulLine = 0;
                    }
                }
                if (anglePastFoulLine < 0x100) {
                    g_pCamera->deepHitLeadDist *= anglePastFoulLine / 256.f;
                }
                height = g_Ball.maxYOfHit - 3.f;
                if (height < 0.f) {
                    height = 0.f;
                }
                if (height > 10.f) {
                    height = 10.f;
                }
                height /= 10.f;
                g_pCamera->deepHitLeadDist *= height;
            }
        }
        if (g_pCamera->deepHitLeadFrames > 0) {
            g_pCamera->deepHitLeadDist *= (g_pCamera->deepHitLeadFrames - 1) / (f32)(g_pCamera->deepHitLeadFrames);
            g_pCamera->deepHitLeadX = ballMove.x * g_pCamera->deepHitLeadDist;
            g_pCamera->deepHitLeadZ = ballMove.z * g_pCamera->deepHitLeadDist;
            g_pCamera->deepHitLeadFrames--;
        }
    } else {
        g_pCamera->liveLead.x *= 1.f - (1.f / 20);
        g_pCamera->liveLead.z *= 1.f - (1.f / 20);
        g_pCamera->deepHitLeadX *= 1.f - (1.f / 20);
        g_pCamera->deepHitLeadZ *= 1.f - (1.f / 20);
    }

    if (average.y > 3.f) {
        f32 height = average.y - 3.f;
        if (height > 20.f) {
            height = 20.f;
        }
        height *= 0.3f;
        g_pCamera->liveLead.y = (height * 0.1f) + (g_pCamera->liveLead.y * 0.9f);
    } else {
        g_pCamera->liveLead.y *= 1.f - (1 / 20.f);
    }
    g_pCamera->liveTarget.x = g_pCamera->liveLead.x + g_pCamera->deepHitLeadX + average.x;
    g_pCamera->liveTarget.y = g_pCamera->liveLead.y;
    g_pCamera->liveTarget.z = g_pCamera->liveLead.z + g_pCamera->deepHitLeadZ + average.z;
    if (g_pCamera->liveTarget.x < 0.001f && g_pCamera->liveTarget.x > -0.001f) {
        g_pCamera->liveTarget.x = 0.f;
    }
    if (g_pCamera->liveTarget.z < 0.001f && g_pCamera->liveTarget.z > -0.001f) {
        g_pCamera->liveTarget.z = 0.f;
    }
    if (g_pCamera->liveTarget.y < 0.001f) {
        g_pCamera->liveTarget.y = 0.f;
    }
}

// .text:0x0001B17C size:0x1F4 mapped:0x8065A210
void camera_match_updateDistScale(void) {
    f32 scale;
    f32 delta;
    int highBallInd = FALSE;
    if (g_pCamera->ballPosFrozenInd != 0) {
        return;
    }

    if (g_Ball.ballState == BALL_STATE_HELD) {
        scale = liveCamDistParams.heldScale;
    } else {
        f32 height;
        scale = 1.f + g_Ball.ballVelocity * liveCamDistParams.scalePerSpeed;
        if (scale > liveCamDistParams.maxSpeedScale) {
            scale = liveCamDistParams.maxSpeedScale;
        }
        if ((g_Ball.ballState == BALL_STATE_THROWN || g_Ball.ballState == BALL_STATE_LOOSE) &&
            scale > liveCamDistParams.maxThrownScale) {
            scale = liveCamDistParams.maxThrownScale;
        }
        height = g_Ball.ballPosition.y - liveCamDistParams.minHeight;
        if (height < 0.0f) {
            height = 0.0f;
        }
        if (height > liveCamDistParams.maxHeightAboveMin){
            height = liveCamDistParams.maxHeightAboveMin;
        }

        if (1.f + height * liveCamDistParams.scalePerHeight >= scale) {
            scale = 1.f + height * liveCamDistParams.scalePerHeight;
            highBallInd = TRUE;
        }
    }

    delta = scale - g_pCamera->liveDistScale;
    if (scale == 1.0f && g_pCamera->liveDistScale > 1.0f && g_pCamera->liveDistScale < 1.2f && delta < -0.002f) {
        delta = (1.0f - g_pCamera->liveDistScale) * 0.01f;
    }
    if (scale == 0.9f && g_pCamera->liveDistScale > 0.9f && g_pCamera->liveDistScale < 1.f && delta < -0.002f){
        delta = (0.9f - g_pCamera->liveDistScale) * 0.01f;
    }
    if (delta > 0.02f){
        delta = 0.02f;
    }

    if (highBallInd) {
        if (delta < -0.001f) {
            delta = -0.001f;
        }
    } else {
        if (delta < -0.003f) {
            delta = -0.003f;
        }
    }
    g_pCamera->liveDistScale += delta;
}

// .text:0x0001AEB8 size:0x2C4 mapped:0x80659F4C
void camera_updateActionZoom(void) {
    CamActionZoomParams* params = &actionZoomParams[g_pCamera->actionZoomType];
    if (g_pCamera->actionZoomDelay > 0) {
        g_pCamera->actionZoomDelay--;
        return;
    } 
    
    if (g_pCamera->actionZoomFrame == 0) {
        Vec offset;
        f32 ratio;
        VEC_SUB(&offset, &g_pCamera->target, &g_pCamera->eye);
        ratio = RandomF32_Sim_Range(params->minDist, params->maxDist) / dolsqrtf2(SQ(offset.x) + SQ(offset.y) + SQ(offset.z));
        VEC_SCALE(&offset, &offset, ratio);
        VEC_SUB(&g_pCamera->actionZoomEye, &g_pCamera->actionZoomTarget, &offset);
        g_pCamera->actionZoomZoom = params->zoom;
        g_pCamera->actionZoomLength = params->frames;
    }
    
    if (g_pCamera->actionZoomFrame < S16_MAX - 1) {
        g_pCamera->actionZoomFrame++;
    } else{
        g_pCamera->actionZoomFrame = S16_MAX;
    }
    
    VEC_COPY(&g_pCamera->target, &g_pCamera->actionZoomTarget);
    VEC_COPY(&g_pCamera->eye, &g_pCamera->actionZoomEye);
 
    g_pCamera->zoom = g_pCamera->actionZoomZoom;
    if (g_pCamera->actionZoomFrame > g_pCamera->actionZoomLength) {
        g_pCamera->actionZoomActive = 0;
    }
}

// .text:0x0001AE44 size:0x74 mapped:0x80659ED8
void camera_zoomInDuringFielderAction_slide_clamber_wallJump(u8 type, u16 delay, f32 x, f32 y, f32 z) {
    if (g_Stats.replayInd == 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        g_pCamera->actionZoomTarget.x = x;
        g_pCamera->actionZoomTarget.y = y;
        g_pCamera->actionZoomTarget.z = z;
        g_pCamera->actionZoomFrame = 0;
        g_pCamera->actionZoomDelay = delay;
        g_pCamera->actionZoomActive = 1;
        g_pCamera->actionZoomType = type;
    }
}

#define CAM_AIM_FROM_RADIAN_ANGLES() \
    do { \
        { \
            f32 pitch = radianAngleReduction(g_pCamera->viewPitchRad); \
            f32 radius = COSF(pitch) * 20.f; \
            f32 sinPitch = SINF(pitch); \
            f32 yaw = radianAngleReduction(g_pCamera->viewYawRad); \
            f32 cosYaw = COSF(yaw); \
            f32 sinYaw = SINF(yaw); \
            Vec offset; \
            offset.x = cosYaw * radius; \
            offset.z = sinYaw * radius; \
            offset.y = sinPitch * 20.f; \
            camera_setEyeAndTarget(&offset, cosYaw, sinYaw); \
        } \
        g_pCamera->viewYaw = radToShortAngle(g_pCamera->viewYawRad); \
        g_pCamera->viewPitch = normalizeAngleToRange(g_pCamera->viewPitchRad); \
    } while (0)

// .text:0x00019FA4 size:0xEA0 mapped:0x80659038
void camera_updateViewPath(void) {
    int segmentFrames;
    s32 i;
    f32 offset;
    if (g_pCamera->pathSegmentFrame < S16_MAX - 1) {
        g_pCamera->pathSegmentFrame++;
    } else {
        g_pCamera->pathSegmentFrame = S16_MAX;
    }
    if (g_pCamera->pathSplineInd != 0 && g_pCamera->pathSplineInd != 1) {
        g_pCamera->pathSplineInd = 0;
    }

    if (g_pCamera->pathDoneInd == 0) {
        segmentFrames = g_pCamera->pathSegmentFrames[g_pCamera->pathSegment];
        if (g_pCamera->pathSegmentFrame > segmentFrames) {
            g_pCamera->pathSegmentFrame = 1;
            g_pCamera->pathSegment++;
            segmentFrames = g_pCamera->pathSegmentFrames[(u8)g_pCamera->pathSegment];
            if (g_pCamera->pathSegment >= g_pCamera->pathViewCount - 1) {
                g_pCamera->pathDoneInd = 1;
            }
        }
    }
    if (g_pCamera->pathDoneInd != 0)
    {
        CamFixedView* view = &cameraFixedViews[g_pCamera->pathViews[g_pCamera->pathSegment]];
        VEC_COPY(&g_pCamera->viewEye, &view->eye);
        g_pCamera->viewYaw = view->angles[0];
        g_pCamera->viewPitch = view->angles[1];
        g_pCamera->zoom = view->zoom;
        {
            Vec offsetToTarget;
            f32 pitch = shortAngleToRad_Capped(g_pCamera->viewPitch);
            f32 radius = COSF(pitch) * 20.f;
            f32 sinPitch = SINF(pitch);

            f32 yaw = shortAngleToRad_Capped(g_pCamera->viewYaw);
            f32 cosYaw = COSF(yaw);
            f32 sinYaw = SINF(yaw);

            offsetToTarget.x = cosYaw * radius;
            offsetToTarget.z = sinYaw * radius;
            offsetToTarget.y = sinPitch * 20.f;
            camera_setEyeAndTarget(&offsetToTarget, cosYaw, sinYaw);
        }
    } else if (g_pCamera->pathSplineInd != 0) {
        int totalFrames;
        union {
            Vec points[5];
            f32 anglePoints[4];
        } buf;
        VecXZ splinePoints[5];
        VecXZ result;
        f32 t;
        for (i = 0; i < g_pCamera->pathViewCount; i++) {
            int view = g_pCamera->pathViews[i];
            VEC_COPY(&buf.points[i], &cameraFixedViews[view].eye);
        }
        totalFrames = 0;
        for (i = 0; i < g_pCamera->pathViewCount - 1; i++) {
            totalFrames += g_pCamera->pathSegmentFrames[i];
        }
        t = (f32)g_pCamera->pathFrame / (f32)totalFrames;
        spline3D_evaluate((Vec*)&g_pCamera->viewEye, buf.points, g_pCamera->pathViewCount, t);

        splinePoints[0].z = 0.0f;
        totalFrames = 0;
        for (i = 1; i < g_pCamera->pathViewCount; i++) {
            totalFrames += g_pCamera->pathSegmentFrames[i - 1];
            splinePoints[i].z = (f32)totalFrames;
        }
        camera_getViewPathAngles(0, buf.anglePoints);
        for (i = 0; i < g_pCamera->pathViewCount; i++) splinePoints[i].x = buf.anglePoints[i];
        spline2D_evaluatePoints(t, &result, splinePoints, g_pCamera->pathViewCount);
        g_pCamera->viewYawRad = shortAngleF32ToRad(result.x);

        camera_getViewPathAngles(1, buf.anglePoints);
        for (i = 0; i < g_pCamera->pathViewCount; i++) splinePoints[i].x = buf.anglePoints[i];
        spline2D_evaluatePoints(t, &result, splinePoints, g_pCamera->pathViewCount);
        g_pCamera->viewPitchRad = shortAngleF32ToRad(result.x);
        {
            int view = g_pCamera->pathViews[g_pCamera->pathSegment];
            CamFixedView* second = &cameraFixedViews[g_pCamera->pathViews[g_pCamera->pathSegment + 1]];
            offset = (f32)g_pCamera->pathSegmentFrame * (second->zoom - cameraFixedViews[view].zoom) / (f32)segmentFrames;
            g_pCamera->zoom = offset + cameraFixedViews[view].zoom;
        }
        CAM_AIM_FROM_RADIAN_ANGLES();
        if (g_pCamera->pathFrame < S16_MAX - 1) {
            g_pCamera->pathFrame++;
        } else {
            g_pCamera->pathFrame = S16_MAX;
        }
    } else {
        CamFixedView* first = &cameraFixedViews[g_pCamera->pathViews[g_pCamera->pathSegment]];
        int j;
        CamFixedView* second = &cameraFixedViews[g_pCamera->pathViews[g_pCamera->pathSegment + 1]];
        offset = (f32)g_pCamera->pathSegmentFrame * (second->eye.x - first->eye.x) / (f32)segmentFrames;
        g_pCamera->viewEye.x = offset + first->eye.x;
        offset = (f32)g_pCamera->pathSegmentFrame * (second->eye.y - first->eye.y) / (f32)segmentFrames;
        g_pCamera->viewEye.y = offset + first->eye.y;
        offset = (f32)g_pCamera->pathSegmentFrame * (second->eye.z - first->eye.z) / (f32)segmentFrames;
        g_pCamera->viewEye.z = offset + first->eye.z;
        for (j = 0; j < 2; j++) {
            f32 fromAngle = shortAngleToRad_Capped(first->angles[j]);
            f32 toAngle = shortAngleToRad_Capped(second->angles[j]);
            f32 delta = toAngle - fromAngle;
            if (delta > PI) {
                delta = -(2.f * PI - delta);
            }
            if (delta < -PI) {
                delta = 2.f * PI + delta;
            }
            delta = delta * (f32)g_pCamera->pathSegmentFrame / (f32)segmentFrames;
            if (j == 0) {
                g_pCamera->viewYawRad = delta + fromAngle;
                g_pCamera->viewYawRad = radianAngleReduction(g_pCamera->viewYawRad);
            } else {
                g_pCamera->viewPitchRad = delta + fromAngle;
                g_pCamera->viewPitchRad = radianAngleReduction(g_pCamera->viewPitchRad);
            }
        }
        offset = (f32)g_pCamera->pathSegmentFrame * (second->zoom - first->zoom) / (f32)segmentFrames;
        g_pCamera->zoom = offset + first->zoom;
        CAM_AIM_FROM_RADIAN_ANGLES();
    }
}

// .text:0x00019CB0 size:0x2F4 mapped:0x80658D44
void camera_startViewPath(s16 pathIdx) {
    int i;
    CamViewPath* path = &cameraViewPaths[pathIdx];
    
    g_pCamera->viewPathIdx = pathIdx;
    for (i = 0; i < 3; i++) {
        g_pCamera->pathViews[i] = path->views[i];
    }
    for (i = 0; i < 2; i++) {
        g_pCamera->pathSegmentFrames[i] = path->segmentFrames[i];
    }

    if (path->segmentFrames[1] == 0){
        g_pCamera->pathViewCount = 2;
        g_pCamera->pathSplineInd = 0;
    } else {
        g_pCamera->pathViewCount = 3;
        g_pCamera->pathSplineInd = path->splineInd;
    }

    {
        f32 cosYaw;
        f32 radius;
        f32 pitch;
        f32 sinPitch;
        f32 yaw;
        f32 sinYaw;
        Vec offset;
        CamFixedView* view = &cameraFixedViews[g_pCamera->pathViews[0]];
        camLoadView(view);
        g_pCamera->moveForward = 0.0f;
        g_pCamera->moveSideways = 0.0f;
        g_pCamera->pathSegmentFrame = 0;
        g_pCamera->pathFrame = 0;
        g_pCamera->pathSegment = 0;
        g_pCamera->pathDoneInd = 0;
        
        pitch = shortAngleToRad_Capped(g_pCamera->viewPitch);
        radius = COSF(pitch) * 20.f;
        sinPitch = SINF(pitch);

        yaw = shortAngleToRad_Capped(g_pCamera->viewYaw);
        cosYaw = COSF(yaw);
        sinYaw = SINF(yaw);

        offset.x = cosYaw * radius;
        offset.z = sinYaw * radius;
        offset.y = sinPitch * 20.f;

        camera_setEyeAndTarget(&offset, cosYaw, sinYaw);
    }
}

// .text:0x00019B3C size:0x174 mapped:0x80658BD0
void camera_getViewPathAngles(int axis, f32* out) {
    int angles[3];
    s32 i;
    
    for (i = 0; i < g_pCamera->pathViewCount; i++) {
        angles[i] = cameraFixedViews[g_pCamera->pathViews[i]].angles[axis];
    }

    if (axis != 0) {
        for (i = 0; i < g_pCamera->pathViewCount; i++) {
            out[i] = angles[i];
        }
    } else {
        int total = angles[0];

        out[0] = total;
        for (i = 1; i < g_pCamera->pathViewCount; i++) {
            if (angles[i] - angles[i - 1] > ANGLE4K(180)) {
                total -= ANGLE4K(360) - (angles[i] - angles[i - 1]);
            } else if (angles[i] - angles[i - 1] < -ANGLE4K(180)) {
                total += ANGLE4K(360) + (angles[i] - angles[i - 1]);
            } else {
                total += (angles[i] - angles[i - 1]);
            }
            out[i] = total;
        }
    }
}

// .text:0x000197E8 size:0x354 mapped:0x8065887C
void camera_updateLiveBallReplay(void) {
    inMemCamera* cam = g_pCamera;
    if (g_pCamera->replayCamFrames < S16_MAX - 1) {
        g_pCamera->replayCamFrames++;
    } else {
        g_pCamera->replayCamFrames = S16_MAX;
    }
    if (g_pCamera->replayShotFrames < S16_MAX - 1) {
        g_pCamera->replayShotFrames++;
    } else {
        g_pCamera->replayShotFrames = S16_MAX;
    }
    camera_replay_pickShot();
    if (g_pCamera->replayShotFrames == 1) {
        camera_replay_startShot();
    }

    if (g_pCamera->replayCamFrames > 5) {
        camera_replay_trackBall();
        camera_replay_updateZoom();
    }
    VEC_COPY(&g_pCamera->prevEye, &g_pCamera->eye);
    VEC_COPY(&g_pCamera->eye, &cam->replayEye);
    VEC_COPY(&g_pCamera->target, &cam->replayTarget);
    g_pCamera->zoom = cam->replayZoom;
}

// .text:0x00019770 size:0x78 mapped:0x80658804
void camera_replay_startShot(void) {
    int i;
    inMemCamera* cam = g_pCamera;
    CamReplayShot* shot = &liveBallReplayShots[cam->replayShot];
    for (i = 0; i < 3; i++) {
        (&cam->replayEye.x)[i] = (&shot->eye.x)[i];
        (&cam->replayTarget.x)[i] = (&shot->target.x)[i];
        (&cam->_108.x)[i] = 0.0f;
    }
    cam->replayZoom = shot->zoomNear;
    cam->replayShotFrames = 1;
}

static inline inMemCamera* getCamera(void) {
    return g_pCamera;
}

// .text:0x000195BC size:0x1B4 mapped:0x80658650
void camera_replay_trackBall(void) {
    int j;
    int i;
    const int count = 10;
    inMemCamera* cam = getCamera();
    Vec average;
    f32* sum;
    average.x = average.y = average.z = 0.f;

    for (i = 0, sum = &average.x; i < 3; i++, sum++) {
        for (j = 0; j < count; j++) {
            if (i == 1 && (&g_Ball.pastCoordinates[j].x)[i] < 1.f) {
                *sum += 1.f;
            } else {
                *sum += (&g_Ball.pastCoordinates[j].x)[i];
            }
        }
        *sum *= (1.f / count);
    }

    cam->replayTargetGoal.x = average.x;
    cam->replayTargetGoal.y = average.y * 0.85f;
    cam->replayTargetGoal.z = average.z;

    if (g_pCamera->replayShotFrames == 1) {
        VEC_COPY(&cam->replayTarget, &cam->replayTargetGoal);
    } else {
        average.x = (cam->replayTargetGoal.x - cam->replayTarget.x) * 0.2f;
        average.y = (cam->replayTargetGoal.y - cam->replayTarget.y) * 0.2f;
        average.z = (cam->replayTargetGoal.z - cam->replayTarget.z) * 0.2f;
        
        VEC_ADD(&cam->replayTarget, &cam->replayTarget, &average);
    }
}

// .text:0x000193E8 size:0x1D4 mapped:0x8065847C
void camera_replay_updateZoom(void) {
    inMemCamera* cam = g_pCamera;
    CamReplayShot* shot = &liveBallReplayShots[g_pCamera->replayShot];
    f32 dist = VEC_DISTANCE_XZ(&g_pCamera->replayTarget, &g_pCamera->replayEye);
    f32 zoomNear;
    f32 zoomFar;
    f32 zoom;

    if (dist < shot->nearDist) {
        dist = shot->nearDist;
    }
    if (dist > shot->farDist) {
        dist = shot->farDist;
    }
    
    dist -= shot->nearDist;
    zoom = dist / (shot->farDist - shot->nearDist);
    if (g_Ball.fielderWBallIndex >= 0) {
        zoomNear = shot->heldZoomNear;
        zoomFar = shot->heldZoomFar;
    } else {
        zoomNear = shot->zoomNear;
        zoomFar = shot->zoomFar;
    }
    
    zoom = zoomNear + zoom * (zoomFar - zoomNear);
    if (g_pCamera->replayShotFrames == 1) {
        cam->replayZoom = zoom;
    } else {
        dist = (zoom - cam->replayZoom);
        dist *= (1 / 10.f);
        cam->replayZoom += dist;
    }
}

// .text:0x00018FF8 size:0x3F0 mapped:0x8065808C
void camera_replay_pickShot(void) {
    inMemCamera* cam = g_pCamera;
    int area = REPLAY_SHOT_AREA_NONE;
    int shot = g_pCamera->replayShot;
    f32 x, z, dist;
    if (g_pCamera->replayCamFrames == 1) {
        x = g_Ball.physicsSubstruct.futureCoordsAndDist[300].pos.x;
        z = g_Ball.physicsSubstruct.futureCoordsAndDist[300].pos.z;
        dist = g_Ball.physicsSubstruct.futureCoordsAndDist[300].dist;
    // The compiled code keeps this block inside the first branch. Moving it after the if/else moves the code too.
    // The pick gotos are needed to match.
    pick:
        if (z < -5.0f) {
            if (x < 0.0f) {
                area = REPLAY_SHOT_AREA_RIGHT;
            } else {
                area = REPLAY_SHOT_AREA_LEFT;
            }
        } else {
            s16 ang = calculateAngleFromCoordinates(x, z);
            if (ang < REPLAY_SHOT_SECTOR_LOW_ANG || ang > SANG_ANG_270) {
                if (RandomInt_Sim(3) != 0) {
                    area = REPLAY_SHOT_AREA_LEFT;
                } else {
                    area = REPLAY_SHOT_AREA_HOME;
                }
            } else if (ang > REPLAY_SHOT_SECTOR_HIGH_ANG) {
                if (RandomInt_Sim(3) != 0) {
                    area = REPLAY_SHOT_AREA_RIGHT;
                } else {
                    area = REPLAY_SHOT_AREA_HOME;
                }
            } else if (dist > 100.0f) {
                area = RandomInt_Sim(4);
                if (x > 0.0f) {
                    // BUG: assigns where it should compare, so this always picks the left outfield.
                    if (area = REPLAY_SHOT_AREA_RIGHT_OUTFIELD) {
                        area = REPLAY_SHOT_AREA_LEFT_OUTFIELD;
                    }
                }
            } else {
                switch (RandomInt_Sim(5)) {
                    case 0:
                    case 1:
                        area = REPLAY_SHOT_AREA_RIGHT;
                        break;
                    case 2:
                    case 3:
                        area = REPLAY_SHOT_AREA_LEFT;
                        break;
                    default:
                        area = REPLAY_SHOT_AREA_HOME;
                        break;
                }
            }
        }
    } else {
        if (cam->replayShotFrames >= 30 && (g_PadInput[0].trg & PAD_BUTTON_A || g_PadInput[1].trg & PAD_BUTTON_A)) {
            x = g_Ball.ballPosition.x;
            z = g_Ball.ballPosition.z;
            dist = g_Ball.ballDistanceFromHome;
            goto pick;
        } else if (cam->replayShotFrames >= 300) {
            z = g_Ball.ballPosition.z;
            x = g_Ball.ballPosition.x;
            dist = g_Ball.ballDistanceFromHome;
            if (z < -5.0f) {
                if (x < 0.f) {
                    if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_RIGHT) {
                        return;
                    }
                } else if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_LEFT) {
                    return;
                }
                goto pick;
            } else {
                s16 ang = calculateAngleFromCoordinates(x, z);
                if (ang < REPLAY_SHOT_SECTOR_LOW_ANG || ang > SANG_ANG_270) {
                    if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_LEFT || liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_HOME || liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_RIGHT_OUTFIELD) {
                        return;
                    }
                    goto pick;
                } else if (ang > REPLAY_SHOT_SECTOR_HIGH_ANG) {
                    if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_RIGHT || liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_HOME || liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_LEFT_OUTFIELD) {
                        return;
                    }
                    goto pick;
                } else if (dist > 100.f) {
                    if (x > 0.f) {
                        if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_RIGHT_OUTFIELD) {
                            goto pick;
                        }
                    } else {
                        if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_LEFT_OUTFIELD) {
                            goto pick;
                        }
                    }
                } else if (dist < 50.f) {
                    if (liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_RIGHT_OUTFIELD || liveBallReplayShotAreas[shot] == REPLAY_SHOT_AREA_LEFT_OUTFIELD) {
                        goto pick;
                    }
                }
            }
        }
    }

    if (area >= 0) {
        switch (area) {
            case REPLAY_SHOT_AREA_HOME:
                cam->replayShot = RandomInt_Sim(2);
                break;
            case REPLAY_SHOT_AREA_RIGHT:
                cam->replayShot = RandomInt_Sim(3) + 2;
                break;
            case REPLAY_SHOT_AREA_LEFT:
                cam->replayShot = RandomInt_Sim(3) + 5;
                break;
            case REPLAY_SHOT_AREA_RIGHT_OUTFIELD:
                cam->replayShot = RandomInt_Sim(2) + 8;
                break;
            case REPLAY_SHOT_AREA_LEFT_OUTFIELD:
                cam->replayShot = RandomInt_Sim(2) + 10;
                break;
        }

        g_pCamera->replayShotFrames = 1;
    }
}

#define CAM_RESULTS_VIEW(aim) \
    do { \
        if (g_d_GameSettings.minigamesEnabled == FALSE) { \
            if (g_GameLogic.gameStatusStep == 3) { \
                camera_switchScene(CAM_SCENE_GAME_RESULTS); \
            } \
            camScript_update(); \
        } else { \
            CamFixedView* view = &minigameResultsViews[g_Minigame.GameMode_MiniGame]; \
            if (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_Minigame.soloPlayerSlot >= 0) { \
                if (g_GameLogic.gameStatusStep == 1 && g_GameLogic.framesInGameStatus_copy == 0) { \
                    camera_switchScene(CAM_SCENE_SOLO_MINIGAME_RESULTS); \
                } \
                camScript_update(); \
            } else { \
                camLoadView(view); \
                aim; \
            } \
        } \
    } while (0)

static inline void camSelectMinigameHomePlateView(void) {
    CamFixedView* view;
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_0x9) {
        view = &cameraFixedViews[CAM_VIEW_MINIGAME_0x9];
    } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
        view = &cameraFixedViews[CAM_VIEW_CHAINCHOMP_SPRINT];
    } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PIRANHA_PANIC) {
        view = &cameraFixedViews[CAM_VIEW_PIRANHA_PANIC];
    } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_STAR_DASH) {
        view = &cameraFixedViews[CAM_VIEW_STAR_DASH];
    } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_BARREL_BATTER) {
        view = &cameraFixedViews[CAM_VIEW_BARREL_BATTER];
    } else {
        view = &cameraFixedViews[CAM_VIEW_WALLBALL];
    }

    camLoadView(view);
}

static inline void resetCameraScene(void) {
    g_GameLogic.sceneID = SCENE_ID_0;
    g_GameLogic.framesInAtBatScene = -1;
    g_GameLogic.framesInLiveBallScene = -1;
    g_pCamera->atBatCamFrames = 0;
}

// .text:0x0001850C size:0xAEC mapped:0x806575A0
void camera_updateForGameStatus(void) {
    f32 radiusOrPitch;
    f32 pitchOrRadius;
    u8 status = g_GameLogic.gameStatus;
    u8 secondaryMode;

    if (status == GAME_STATUS_MVP_END_GAME || status == GAME_STATUS_MINIGAME_POST_MENU ||
        status == GAME_STATUS_0x26 || status == GAME_STATUS_0x24 || status == GAME_STATUS_0x27) {
        CAM_RESULTS_VIEW(CAM_AIM_PRIMARY(pitchOrRadius, radiusOrPitch));
    } else if (status == GAME_STATUS_LOAD_GAME) {
        resetCameraScene();
    } else if (status == GAME_STATUS_GAME_START_MOVIE) {
        camera_updateGameStart();
        resetCameraScene();
    } else if (status == GAME_STATUS_INNING_TRANSITION) {
        camera_updateInningChange();
        resetCameraScene();
    } else if (status == GAME_STATUS_END_OF_GAME) {
        camera_updateGameEnd();
        resetCameraScene();
    } else if (status == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY || status == GAME_STATUS_PAUSED ||
               status == GAME_STATUS_0xC) {
        resetCameraScene();
    } else if (g_pCutsceneState->activeInd != 0) {
        camScript_update();
        resetCameraScene();
    } else if (g_Stats.replayInd != 0 && g_Stats.replayReason != REPLAY_REASON_12 && g_Stats.replayReason != REPLAY_REASON_OTHER) {
        camera_updateReplay();
        resetCameraScene();
    } else {
        secondaryMode = g_GameLogic.secondaryGameMode;
        if (secondaryMode == SECONDARY_GAME_MODE_WALLBALL ||
            (u8)(secondaryMode - SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) <= 3 ||
            secondaryMode == SECONDARY_GAME_MODE_BARREL_BATTER) {
            camSelectMinigameHomePlateView();
            CAM_AIM_SECONDARY(radiusOrPitch, pitchOrRadius);
        } else {
            gameplay_Camera();
        }
    }
}

// .text:0x00017DA0 size:0x76C mapped:0x80656E34
void gameplay_Camera(void) {
    BOOL starSwingInd;
    s16 frames;
    u8 switchFrame;

    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT ||
        g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
        g_GameLogic.sceneID = SCENE_ID_AT_BAT;
        if (g_Stats.replayInd != 0 && (g_Stats.replayReason == REPLAY_REASON_12 || g_Stats.replayReason == REPLAY_REASON_OTHER) &&
            g_Stats.replayScenesEnabled != 0) {
            g_GameLogic.sceneID = SCENE_ID_REPLAY_AT_BAT;
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
        starSwingInd = FALSE;
        if (g_Ball.currentStarSwing != 0) {
            starSwingInd = TRUE;
        }
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
            g_GameLogic.sceneID = SCENE_ID_LIVE_BALL;
        } else {
            frames = g_Ball.framesSinceHit;
            switchFrame = framesToSwitchCam[starSwingInd];
            if (frames < switchFrame) {
                g_GameLogic.sceneID = SCENE_ID_AT_BAT;
                if (g_Stats.replayInd != 0 && (g_Stats.replayReason == REPLAY_REASON_12 || g_Stats.replayReason == REPLAY_REASON_OTHER) &&
                    g_Stats.replayScenesEnabled != 0) {
                    g_GameLogic.sceneID = SCENE_ID_REPLAY_AT_BAT;
                }
                if (frames == switchFrame - 4) {
                    g_SimulationControl.holdInd = 1;
                }
            } else {
                g_GameLogic.sceneID = SCENE_ID_LIVE_BALL;
                if (g_Stats.replayInd != 0 && (g_Stats.replayReason == REPLAY_REASON_12 || g_Stats.replayReason == REPLAY_REASON_OTHER) &&
                    g_Stats.replayScenesEnabled != 0) {
                    g_GameLogic.sceneID = SCENE_ID_REPLAY_LIVE_BALL;
                }
            }
        }
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD &&
        g_Minigame.toyField_allPanelsBonusState != 0) {
        if (g_Minigame.toyField_allPanelsBonusFrames == 1) {
            camera_switchScene(CAM_SCENE_TOY_FIELD_TURN_END);
        }
    } else if (g_GameLogic.sceneID == SCENE_ID_AT_BAT || g_GameLogic.sceneID == SCENE_ID_REPLAY_AT_BAT) {
        camSelectAtBatView();
        CAM_AIM_FROM_VIEW_ANGLES();
        if (g_GameLogic.framesInAtBatScene < S16_MAX - 1) {
            g_GameLogic.framesInAtBatScene++;
        } else {
            g_GameLogic.framesInAtBatScene = S16_MAX;
        }
        g_GameLogic.framesInLiveBallScene = -1;
        g_pCamera->actionZoomActive = 0;
        if (g_pCamera->atBatCamFrames < S16_MAX - 1) {
            g_pCamera->atBatCamFrames++;
        } else {
            g_pCamera->atBatCamFrames = S16_MAX;
        }
    } else if (g_GameLogic.sceneID == SCENE_ID_LIVE_BALL ||
               g_GameLogic.sceneID == SCENE_ID_REPLAY_LIVE_BALL) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            camera_bobombDerbyLiveBall();
        } else {
            camera_matchLiveBall_regular_replay();
        }
        if (g_GameLogic.framesInLiveBallScene < S16_MAX - 1) {
            g_GameLogic.framesInLiveBallScene++;
        } else {
            g_GameLogic.framesInLiveBallScene = S16_MAX;
        }
        g_GameLogic.framesInAtBatScene = -1;
        g_pCamera->atBatCamFrames = 0;
    } else {
        g_pCamera->atBatCamFrames = 0;
    }
}

// .text:0x00017B2C size:0x274 mapped:0x80656BC0
void camera_loadAtBatView(void) {
    camSelectAtBatView();
    CAM_AIM_FROM_VIEW_ANGLES();
}

// .text:0x00017AF0 size:0x3C mapped:0x80656B84
void camera_matchLiveBall_regular_replay(void) {
    if (g_GameLogic.sceneID == SCENE_ID_REPLAY_LIVE_BALL) {
        camera_updateLiveBallReplay();
    } else {
        camera_matchLiveBall();
    }
}

// .text:0x0001785C size:0x294 mapped:0x806568F0
void camera_loadMinigameHomePlateView(void) {
    camSelectMinigameHomePlateView();
    CAM_AIM_FROM_VIEW_ANGLES();
}

// .text:0x00017804 size:0x58 mapped:0x80656898
void camera_setDefaultView(void) {
    g_pCamera->eye.x = 0.0f;
    g_pCamera->eye.y = 0.0f;
    g_pCamera->eye.z = 0.0f;
    g_pCamera->target.x = 0.0f;
    g_pCamera->target.y = 0.0f;
    g_pCamera->target.z = 1.0f;
    g_pCamera->zoom = 1.0f;
}

// .text:0x00017760 size:0xA4 mapped:0x806567F4
void camera_updatePracticeView(void) {
    if (g_Camera.practiceViewRequest == PRACTICE_VIEW_REQUEST_GO_TO) {
        g_Camera.practiceViewRequest = PRACTICE_VIEW_REQUEST_NONE;
        g_Camera.practiceBlendLength = practiceViewBlendFrames;
        g_Camera.practiceViewActive = 1;
        g_Camera.practiceViewState = PRACTICE_VIEW_BLEND_IN;
        g_Camera.practiceViewFrames = 0;
        g_Camera.practiceBlendFrame = 0;
    } else if (g_Camera.practiceViewRequest == PRACTICE_VIEW_REQUEST_GO_BACK) {
        g_Camera.practiceViewRequest = PRACTICE_VIEW_REQUEST_NONE;
        g_Camera.practiceBlendLength = practiceViewBlendFrames;
        g_Camera.practiceViewState = PRACTICE_VIEW_BLEND_OUT;
        g_Camera.practiceBlendFrame = 0;
    }
    if (g_Camera.practiceViewActive != 0) {
        camera_blendPracticeView();
    }
}

// .text:0x0001731C size:0x444 mapped:0x806563B0
void camera_blendPracticeView(void) {
    CamFixedView* view = &practiceViews[g_Camera.practiceView];
    if (g_Camera.practiceViewFrames < S16_MAX - 1) {
        g_Camera.practiceViewFrames++;
    } else {
        g_Camera.practiceViewFrames = S16_MAX;
    }

    if (g_Camera.practiceBlendFrame < S16_MAX - 1) {
        g_Camera.practiceBlendFrame++;
    } else {
        g_Camera.practiceBlendFrame = S16_MAX;
    }

    {
        Vec offset;
        f32 dist = VEC_DISTANCE(&g_pCamera->target, &g_pCamera->eye);
        f32 cosYaw;
        f32 yaw;
        f32 pitch = shortAngleToRad_Capped(view->angles[1]);
        f32 radius = COSF(pitch) * dist;
        f32 sinYaw;
        offset.y = SINF(pitch) * dist;
        yaw = shortAngleToRad_Capped(view->angles[0]);
        cosYaw = COSF(yaw);
        sinYaw = SINF(yaw);
        offset.x = cosYaw * radius;
        offset.z = sinYaw * radius;
        if (g_Camera.practiceViewState == PRACTICE_VIEW_HOLD) {
            VEC_COPY(&g_pCamera->eye, &view->eye);
            VEC_ADD(&g_pCamera->target, &view->eye, &offset);
            g_pCamera->zoom = view->zoom;
        } else {
            Vec delta;
            f32 zoomDelta;
            f32 ratio = (f32)g_Camera.practiceBlendFrame / (f32)g_Camera.practiceBlendLength;
            if (g_Camera.practiceViewState == PRACTICE_VIEW_BLEND_OUT) {
                ratio = 1.f - ratio;
            }
            VEC_SUB(&delta, &view->eye, &g_pCamera->eye);
            VEC_SCALE(&delta, &delta, ratio);
            VEC_ADD(&g_pCamera->eye, &g_pCamera->eye, &delta);

            VEC_ADD(&delta, &offset, &view->eye);
            VEC_SUB(&delta, &delta, &g_pCamera->target);
            VEC_SCALE(&delta, &delta, ratio);
            VEC_ADD(&g_pCamera->target, &g_pCamera->target, &delta);

            zoomDelta = view->zoom - g_pCamera->zoom;
            g_pCamera->zoom += zoomDelta * ratio;

            if (g_Camera.practiceBlendFrame >= g_Camera.practiceBlendLength) {
                if (g_Camera.practiceViewState == PRACTICE_VIEW_BLEND_IN) {
                    g_Camera.practiceViewState = PRACTICE_VIEW_HOLD;
                    g_Camera.practiceBlendFrame = 0;
                } else {
                    g_Camera.practiceViewActive = 0;
                }
            }
        }
    }
}

// .text:0x00017110 size:0x20C mapped:0x806561A4
void camera_loadBaserunningPracticeView(void) {
    camLoadView(&cameraFixedViews[CAM_VIEW_PRACTICE_BASERUNNING]);
    CAM_AIM_FROM_VIEW_ANGLES();
}

// .text:0x00016F04 size:0x20C mapped:0x80655F98
void camera_bobombDerbyLiveBall(void) {
    if (g_GameLogic.framesInLiveBallScene < 0) {
        g_GameLogic.framesInLiveBallScene = 0;
    }
    if (g_GameLogic.framesInLiveBallScene < S16_MAX - 1) {
        g_GameLogic.framesInLiveBallScene++;
    } else {
        g_GameLogic.framesInLiveBallScene = S16_MAX;
    }
    bOD_Cam_liveBall();
    bOD_Cam_moveBehindHit();
}

#pragma dont_inline on // the compiler would inline this into its caller
// .text:0x00016D6C size:0x198 mapped:0x80655E00
void bOD_Cam_liveBall(void) {
    if (g_Minigame.bOD_hitFinishedInd != 0) {
        VEC_SCALE(&g_pCamera->targetVelocity, &g_pCamera->targetVelocity, 0.95f);
        VEC_ADD(&g_pCamera->target, &g_pCamera->target, &g_pCamera->targetVelocity);
    } else {
        Vec weighted;
        Vec ballPos;
        VEC_COPY(&g_pCamera->targetVelocity, &g_pCamera->target);
        VEC_COPY(&ballPos, &g_Ball.ballPosition);

        ballPos.y *= 0.75f;
        
        if (ballPos.y < 0) {
            ballPos.y = 0.f;
        }

        VEC_COPY(&weighted, &g_pCamera->target);
        VEC_SCALE(&weighted, &weighted, 9.f);

        g_pCamera->target.x = (ballPos.x + weighted.x) * 0.1f;
        g_pCamera->target.y = (ballPos.y + weighted.y) * 0.1f;
        g_pCamera->target.z = (ballPos.z + weighted.z) * 0.1f;

        VEC_SUB(&g_pCamera->targetVelocity, &g_pCamera->target, &g_pCamera->targetVelocity);
    }
}
#pragma dont_inline reset

// .text:0x00016BA0 size:0x1CC mapped:0x80655C34
void bOD_Cam_moveBehindHit(void) {
    f32 x, z;
    f32 moveX,  moveZ;
    f32 dist;
    if (g_pCamera->eye.y > 2.f) {
        g_pCamera->eye.y *= (1.f - (1.f / 200));
    }
    getComponentsFromSAng(g_Ball.Hit_HorizontalAngle, &x, &z);
    dist = dolsqrtf2(SQ(g_pCamera->eye.x) + SQ(g_pCamera->eye.z));
    x *= -dist;
    z *= -dist;
    moveX = x;
    moveZ = z;
    
    moveX -= g_pCamera->eye.x;
    moveZ -= g_pCamera->eye.z;
    moveX *= (1.f / 200);
    moveZ *= (1.f / 200);
    g_pCamera->eye.x += moveX;
    g_pCamera->eye.z += moveZ;
}

// .text:0x00016900 size:0x2A0 mapped:0x80655994
void camera_updateResultsView(void) {
    CAM_RESULTS_VIEW(CAM_AIM_FROM_VIEW_ANGLES());
}

// .text:0x000166F4 size:0x20C mapped:0x80655788
void camera_loadMenuView(void) {
    camLoadView(&cameraFixedViews[CAM_VIEW_MENU]);
    CAM_AIM_FROM_VIEW_ANGLES();
}

// .text:0x0001650C size:0x1E8 mapped:0x806555A0
BOOL projectWorldToScreen(int* outX, int* outY, BOOL behindCameraOK, f32 pX, f32 pY, f32 pZ) {
    Mtx44 frust;
    f32 proj[7];
    f32 viewport[6];
    Vec posInCam;
    f32 x, y, z;
    f32 scale = 1.f / getCameraByMode(0)->zoom;
    posInCam.x = pX;
    posInCam.y = pY;
    posInCam.z = pZ;
    PSMTXMultVec(getCameraByMode(0)->view, &posInCam, &posInCam);
    if (posInCam.z >= 0.f && !behindCameraOK) {
        return FALSE;
    }

    C_MTXFrustum(frust, -FRUSTUM_HALF_HEIGHT * scale, FRUSTUM_HALF_HEIGHT * scale, 0.25f * scale, -0.25f * scale, 1.f, 512.f);
    proj[0] = 0.f;
    proj[1] = frust[0][0];
    proj[2] = frust[2][0];
    proj[3] = frust[1][1];
    proj[4] = frust[2][1];
    proj[5] = frust[2][2];
    proj[6] = frust[3][2];
    GXGetViewportv(viewport);
    GXProject(pX, pY, pZ, getCameraByMode(0)->view, proj, viewport, &x, &y, &z);
    *outX = x;
    *outY = y;
    return TRUE;
}

// .text:0x000164A8 size:0x64 mapped:0x8065553C
// Position in the CAM_SCENE_MINIGAME_ groups.
// BUG: returns nothing for a minigame that is not in the switch.
int camera_getMinigameSceneOffset(void) {
    switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_NONE:
            return 6;
        case MINI_GAME_ID_BOBOMB_DERBY:
            return 0;
        case MINI_GAME_ID_WALLBALL:
            return 4;
        case MINI_GAME_ID_BARREL_BATTER:
            return 5;
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
            return 2;
        case MINI_GAME_ID_PIRANHA_PANIC:
            return 3;
        case MINI_GAME_ID_STAR_DASH:
            return 1;
    }
    MISSING_RETURN(0);
}

// .text:0x00016328 size:0x180 mapped:0x806553BC
void camera_updateGameStart(void) {
    GameInitVariables* settings = &g_d_GameSettings;

    if (g_GameLogic.framesInGameStatus <= 1) {
        if (settings->GameModeSelected == GAME_TYPE_CHALLENGE) {
            camera_switchScene(settings->StadiumID + CAM_SCENE_CHALLENGE_START_MARIO_STADIUM);
        } else if (settings->GameModeSelected == GAME_TYPE_MINIGAMES) {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_MINIGAME_START_BOBOMB_DERBY + camera_getMinigameSceneOffset());
        } else if (settings->GameModeSelected == GAME_TYPE_TOY_FIELD) {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_MINIGAME_START_BOBOMB_DERBY + camera_getMinigameSceneOffset());
        } else {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_GAME_START_MARIO_STADIUM + settings->StadiumID);
        }
    }
    camScript_update();
}

// .text:0x000161C0 size:0x168 mapped:0x80655254
void camera_updateInningChange(void) {    
    if (g_GameLogic.framesInGameStatus == 0) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_MINIGAME_INNING_CHANGE_BOBOMB_DERBY + camera_getMinigameSceneOffset());
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_MINIGAME_INNING_CHANGE_BOBOMB_DERBY + camera_getMinigameSceneOffset());
        } else {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_INNING_CHANGE_MARIO_STADIUM + g_d_GameSettings.StadiumID);
        }
    }
    camScript_update();
}

// .text:0x00016058 size:0x168 mapped:0x806550EC
void camera_updateGameEnd(void) {
    if (g_GameLogic.framesInGameStatus <= 1) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_MINIGAME_END_BOBOMB_DERBY + camera_getMinigameSceneOffset());
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_MINIGAME_END_BOBOMB_DERBY + camera_getMinigameSceneOffset());
        } else {
            camera_switchScene(RandomInt_Sim(0) + CAM_SCENE_GAME_END_MARIO_STADIUM + g_d_GameSettings.StadiumID);
        }
    }
    camScript_update();
}

// .text:0x00016034 size:0x24 mapped:0x806550C8
void camera_startGameResults(void) {
    camera_switchScene(CAM_SCENE_GAME_RESULTS);
}

// .text:0x00016014 size:0x20 mapped:0x806550A8
void camera_updateGameResults(void) {
    camScript_update();
}

// .text:0x00015FF0 size:0x24 mapped:0x80655084
void camera_startSoloMinigameResults(void) {
    camera_switchScene(CAM_SCENE_SOLO_MINIGAME_RESULTS);
}

// .text:0x00015FD0 size:0x20 mapped:0x80655064
void camera_updateSoloMinigameResults(void) {
    camScript_update();
}

// .text:0x00015F94 size:0x3C mapped:0x80655028
void pauseMenuCameraAngle(void) {
    camera_switchScene(CAM_SCENE_PAUSE_MARIO_STADIUM + RandomInt_Sim(0) + g_d_GameSettings.StadiumID);
}

// .text:0x00015F74 size:0x20 mapped:0x80655008
void camera_updatePauseMenu(void) {
    camScript_update();
}

// .text:0x00015F38 size:0x3C mapped:0x80654FCC
void camera_updateReplay(void) {
    if (g_pCamera->scripts[0].replayRequested == 1) {
        camera_replay();
    }
    camScript_update();
}

// .text:0x00015F18 size:0x20 mapped:0x80654FAC
void fn_3_15F18(void) {
    camScript_update();
}

// .text:0x00015D90 size:0x188 mapped:0x80654E24
void camera_resetPlayMarks(void) {
    int i;
    g_pCamera->scripts[0].ballCamActive = 0;
    g_pCamera->scripts[0].pitchReleaseFrame = 0;
    g_pCamera->scripts[0].swingStartFrame = 0;
    g_pCamera->scripts[0].contactFrame = 0;
    g_pCamera->scripts[0].predictedHitFrame = 0;
    g_pCamera->scripts[0].predictedHitCount = 0;
    g_pCamera->scripts[0].deadBallFrame = 0;
    g_pCamera->scripts[0].ballHeldFrame = 0;
    g_pCamera->scripts[0].bodyCheckFrame = 0;
    for (i = 0; i < 4; i++) {
        g_pCamera->scripts[0].runnerAdvanceFrames[i] = 0;
    }
    g_pCamera->scripts[0].hitAngle = -1;
    g_pCamera->scripts[0].outsBeforePlay = -1;
    g_pCamera->scripts[0].swingStartedInd = 0;
    g_pCamera->scripts[0].contactInd = 0;
    g_pCamera->scripts[0].predictedHitInd = 0;
    g_pCamera->scripts[0].deadBallInd = 0;
    g_pCamera->scripts[0].deadBallReason = 0;
    g_pCamera->scripts[0].ballHeldInd = 0;
    g_pCamera->scripts[0].bodyCheckInd = 0;
    g_pCamera->scripts[0].bigPlayFielderAction = 0;
    g_pCamera->scripts[0].followHeadingInd = 0;

    for (i = 0; i < 4; i++) {
        g_pCamera->scripts[0].runnerAdvancedInd[i] = 0;
        g_pCamera->scripts[0].runnerOnThirdFrames[i] = 0;
        g_pCamera->scripts[0].runnerScoredInd[i] = 0;
    }

    g_pCamera->scripts[0]._097E = -1;
    g_pCamera->scripts[0]._0980 = -1;
    g_pCamera->scripts[0]._0982 = -1;

    g_pCamera->scripts[0].replayRequested = 0;
    g_pCamera->scripts[0].runnerScoredFrame = 0;
    g_pCamera->scripts[0].lastRunnerScored = 0;
    g_pCamera->scripts[0].sacFlyAttemptFrame = 0;
    g_pCamera->scripts[0].bigPlayFielderFrame = 0;
    g_pCamera->scripts[0].strikeoutFrame = 0;
    g_pCamera->scripts[0].bigPlayFrame = 0;
    g_pCamera->scripts[0].lastFielderWithBall = -1;
}

// .text:0x00015D7C size:0x14 mapped:0x80654E10
void camera_setReplayQueued(u8 queued) {
    g_pCamera->scripts[0].replayQueuedInd = queued;
}

// .text:0x00015D64 size:0x18 mapped:0x80654DF8
void camera_requestReplay(void) {
    g_pCamera->scripts[0].replayRequested = 1;
}

// .text:0x00015D28 size:0x3C mapped:0x80654DBC
void camera_updateRequestedReplay(void) {
    if (g_pCamera->scripts[0].replayRequested == 1) {
        camera_replay();
    }
    camScript_update();
}

// A replay calls the camera_mark functions with 0 to set the event flags, a play with 1 to store the frames.
// .text:0x00015A98 size:0x290 mapped:0x80654B2C
void camera_checkReplayEvents(void) {
    camera_markPitchRelease(0);
    camera_markSwingStart(0);
    camera_markContact(0);
    camera_markPredictedHit(0);
    camera_markDeadBall(0);
    camera_markBallHeld(0);
    camera_markBodyCheck(0);
    camera_markRunnerAdvance(0);
}

// .text:0x00015524 size:0x574 mapped:0x806545B8
void camera_recordPlayMarks(void) {
    camera_markPitchRelease(1);
    camera_markSwingStart(1);
    camera_markContact(1);
    camera_markPredictedHit(1);    
    camera_markDeadBall(1);
    camera_markBallHeld(1);
    camera_markBodyCheck(1);
    camera_markRunnerAdvance(1);
    camera_markRunnersOnThird();
    camera_markRunnerScored();
    camera_markSacFlyAttempt();
    camera_markBigPlayFielder();
    camera_markStrikeout();
    camera_markHitAngle();
    camera_markStoredOuts();
}

// .text:0x000154C4 size:0x60 mapped:0x80654558
void camera_markPitchRelease(int recordInd) {
    if (g_Pitcher.windupCountdownUntilBallReleased == 1) {
        if (recordInd == 0) {
            g_pCamera->scripts[0].pitchReleasedInd = 1;
        } else if (g_Stats.replayInd == 0) {
            g_pCamera->scripts[0].pitchReleaseFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x00015458 size:0x6C mapped:0x806544EC
// Stamps the swing's start frame for the replay/camera recorders on the swing's
// first frame. batterAnimations only reaches the swing branch on frame 2 (a
// hit on frame 1 freezes framesSinceStartOfSwing at 2), so a mod that skips
// the first swing frame has to keep this == 1 test in step (ProjectRio-ASM,
// Gecko Codes/Match/Skip First Swing Frame.c; the inlined copies sit at
// camera_recordPlayMarks+0x58 and camera_checkReplayEvents+0x44).
void camera_markSwingStart(int recordInd) {
    if (g_Batter.swingInd != 0 && g_Batter.framesSinceStartOfSwing == 1) {
        if (recordInd == 0) {
            g_pCamera->scripts[0].swingStartedInd = 1;
        } else if (g_Stats.replayInd == 0) {
            g_pCamera->scripts[0].swingStartFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x000153F0 size:0x68 mapped:0x80654484
void camera_markContact(int recordInd) {
    if (g_Batter.swingInd != 0 && g_Batter.contactMadeInd == 1) {
        if (recordInd == 0) {
            g_pCamera->scripts[0].contactInd = 1;
        } else if (g_pCamera->scripts[0].contactFrame == 0) {
            g_pCamera->scripts[0].contactFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x0001537C size:0x74 mapped:0x80654410
void camera_markPredictedHit(int recordInd) {
    if (g_Batter.predictedHitOutcome != PREDICTED_HIT_OUTCOME_NONE) {
        g_pCamera->scripts[0].predictedHitCount++;
    }
    if (g_pCamera->scripts[0].predictedHitCount > 40){        
        if (recordInd == 0) {
            g_pCamera->scripts[0].predictedHitInd = 1;
        } else if (g_pCamera->scripts[0].predictedHitFrame == 0) {
            g_pCamera->scripts[0].predictedHitFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x000152E8 size:0x94 mapped:0x8065437C
void camera_markDeadBall(int recordInd) {
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        g_pCamera->scripts[0].deadBallInd = 1;
        g_pCamera->scripts[0].deadBallReason = g_Ball.deadBallReason;
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN){        
        if (recordInd == 0) {
            g_pCamera->scripts[0].deadBallInd = 1;
            g_pCamera->scripts[0].deadBallReason = g_Ball.deadBallReason;
        } else if (g_pCamera->scripts[0].deadBallFrame == 0) {
            g_pCamera->scripts[0].deadBallFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x0001527C size:0x6C mapped:0x80654310
void camera_markBallHeld(int recordInd) {
    if (g_Ball.ballState == BALL_STATE_HELD) {        
        if (recordInd == 0) {
            g_pCamera->scripts[0].ballHeldInd = 1;
        } else if (g_pCamera->scripts[0].ballHeldFrame == 0) {
            g_pCamera->scripts[0].lastFielderWithBall = g_Ball.fielderWBallIndex;
            g_pCamera->scripts[0].ballHeldFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x00015220 size:0x5C mapped:0x806542B4
void camera_markBodyCheck(int recordInd) {
    if (g_FieldingLogic.bodyCheckResultThisPlay != BODY_CHECK_RESULT_NONE) {
        if (recordInd == 0) {
            g_pCamera->scripts[0].bodyCheckInd = 1;
        } else if (g_pCamera->scripts[0].bodyCheckFrame == 0) {
            g_pCamera->scripts[0].bodyCheckFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x00015144 size:0xDC mapped:0x806541D8
void camera_markRunnerAdvance(int recordInd) {
    int i;
    for (i = 0; i < ARRAY_SIZE(g_Runners); i++) {
        if (g_Runners[i].runnerStatus != RUNNER_STATUS_ON_FIELD &&
            g_Runners[i].runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY &&
            g_Runners[i].runnerStatus != RUNNER_STATUS_SCORED_DEAD_BALL) {
            break;
        }

        if (g_Runners[i].groundVelocity[0] > 0.0f &&
            (int)g_Runners[i].fractionalBasesRan > (int)g_Runners[i].fractionalBasesRan_stored) {
            if (!recordInd) {
                g_pCamera->scripts[0].runnerAdvancedInd[i] = 1;
            } else if (g_pCamera->scripts[0].runnerAdvancedInd[i] == 0) {
                g_pCamera->scripts[0].runnerAdvanceFrames[i] = g_Stats.playFrameCounter;
            }
        }
    }
}

// .text:0x000150C0 size:0x84 mapped:0x80654154
void camera_markRunnersOnThird(void) {
    int i;
    for (i = 0; i < ARRAY_SIZE(g_Runners); i++) {
        if (g_Runners[i].baseStandingOn == BASE_THIRD) {
            g_pCamera->scripts[0].runnerOnThirdFrames[i] = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x00015004 size:0xBC mapped:0x80654098
void camera_markRunnerScored(void) {
    int i;
    for (i = 0; i < ARRAY_SIZE(g_Runners); i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY && g_pCamera->scripts[0].runnerScoredInd[i] == 0) {
            g_pCamera->scripts[0].lastRunnerScored = i;
            g_pCamera->scripts[0].runnerScoredInd[i] = 1;
            g_pCamera->scripts[0].runnerScoredFrame = g_Stats.playFrameCounter;
        }
    }
}

// .text:0x00014FC8 size:0x3C mapped:0x8065405C
void camera_markSacFlyAttempt(void) {
    if (storedInningInfo.situation == 14 && g_pCamera->scripts[0].sacFlyAttemptFrame == 0) {
        g_pCamera->scripts[0].sacFlyAttemptFrame = g_Stats.playFrameCounter;
    }
}

// .text:0x00014F68 size:0x60 mapped:0x80653FFC
void camera_markBigPlayFielder(void) {
    if (g_FieldingLogic.bigPlayPotential != 2) {
        return;
    }
    if (g_pCamera->scripts[0].bigPlayFielderAction != 0) {
        return;
    }
    g_pCamera->scripts[0].bigPlayFielderAction = g_FieldingLogic.fielderActionBeingProcessed;
    g_pCamera->scripts[0].lastFielderWithBall = g_Ball.fielderWBallIndex;
    g_pCamera->scripts[0].bigPlayFielderFrame = g_Stats.playFrameCounter;
}

// .text:0x00014F24 size:0x44 mapped:0x80653FB8
void camera_markStrikeout(void) {
    if (storedInningInfo.abResultTemporary >= DETAILED_RESULT_STRIKEOUT_SWINGING && storedInningInfo.abResultTemporary <= DETAILED_RESULT_STRIKEOUT_MISSED_BUNT && g_pCamera->scripts[0].strikeoutFrame == 0) {
        g_pCamera->scripts[0].strikeoutFrame = g_Stats.playFrameCounter;
    }
}

// .text:0x00014EE8 size:0x3C mapped:0x80653F7C
void camera_markHitAngle(void) {
    if (g_Batter.contactMadeInd == 1 && g_pCamera->scripts[0].hitAngle == -1) {
        g_pCamera->scripts[0].hitAngle = g_Ball.Hit_HorizontalAngle;
    }
}

// .text:0x00014EC0 size:0x28 mapped:0x80653F54
void camera_markStoredOuts(void) {
    if (g_pCamera->scripts[0].outsBeforePlay == -1) {
        g_pCamera->scripts[0].outsBeforePlay = g_BallsStrikesOuts.storedOuts;
    }
}

// .text:0x00014E84 size:0x3C mapped:0x80653F18
void camera_markBigPlayFrame(void) {
    if (g_FieldingLogic.bigPlayPotential == 2 && g_pCamera->scripts[0].bigPlayFrame == 0) {
        g_pCamera->scripts[0].bigPlayFrame = g_Stats.playFrameCounter;
    }
}

// .text:0x00014E50 size:0x34 mapped:0x80653EE4
void camera_startShake(void) {
    cameraShake.counter = 5;
    
    setCameraShakeCallback(&camera_shakeCallback);
}

// .text:0x00014E1C size:0x34 mapped:0x80653EB0
void camera_stopShake(void) {
    cameraShake.counter = 0;

    setCameraShakeCallback(NULL);
}

// .text:0x00014BB4 size:0x268 mapped:0x80653C48
void camera_shakeCallback(camera_803c639c_s* cam) {
    if (cameraShake.counter == 0) {
        camera_stopShake();
    } else {
        Mtx inverseView;
        Vec offset;
#ifdef __MWERKS__ // calls the rand() on the right first
        offset.x = ((rand() / 32767.f) * 0.02 + 0.02) * (-(rand() % 2 * 2) + 1);
        offset.y = ((rand() / 32767.f) * 0.05 + 0.05) * (-(rand() % 2 * 2) + 1);
        offset.z = ((rand() / 32767.f) * 0.0f + 0.0f) * (-(rand() % 2 * 2) + 1);
#else
        int sign = (-(rand() % 2 * 2) + 1);
        offset.x = ((rand() / 32767.f) * 0.02 + 0.02) * sign;
        sign = (-(rand() % 2 * 2) + 1);
        offset.y = ((rand() / 32767.f) * 0.05 + 0.05) * sign;
        sign = (-(rand() % 2 * 2) + 1);
        offset.z = ((rand() / 32767.f) * 0.0f + 0.0f) * sign;
#endif
        PSMTXInverse(cam->view, inverseView);
        PSMTXMultVecSR(inverseView, &offset, &offset);
        VEC_ADD(&cam->eye, &cam->eye, &offset);
        VEC_ADD(&cam->target, &cam->target, &offset);
        cameraShake.counter--;
    }
}
