#define SQRT2_LINKAGE static
#include "game/camera/camera_script.h"
#include "game/animation/anim_object.h"
#include "main/graphics/screen_size.h"
#include "main/file/dvd_cancel.h"
#include "main/file/dvdsys.h"
#include "main/system/memory_stack.h"
#include "game/math/vec_math.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/challenge/challenge_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "game/camera/camera.h"
#include "game/camera/cutscene_state.h"
#include "game/math/game_math.h"
#include "game/animation/animation_init.h"
#include "game/animation/scene_effects.h"
#include "game/hud/runner_items.h"
#include "game/stats/stat_tracking.h"
#include "main/graphics/camera_projection.h"
#include "Dolphin/rand.h"
#include "Dolphin/stl.h"
#include "Dolphin/mtxext.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "C3/actor/act.h"
#include "main/ui/scene_transition.h"
#include "main/system/scene_task_list.h"
#include "game/hud/match_hud_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_cameraScript
#include "header_rep_data.h"
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "game/match_setup/versus_screens.h"
#include "main/model/model.h"

/* MSL declares fabs as an inline function; stl/math.h maps it straight onto the
 * __fabs intrinsic, which allocates registers differently. */
#ifdef __MWERKS__
#undef fabs
static inline f64 fabs(f64 x) {
    return __fabs(x);
}
#endif

// A place CAM_CMD_WALK_TO sends a slot to (0x14 bytes).
typedef struct CamWalkTarget {
    /* 0x00 */ VecXYZ pos;
    /* 0x0C */ f32 speed;
    /* 0x10 */ u8 slot;
} CamWalkTarget; // size 0x14

// currentDrawingItem as the script scene and loadFielderModelsTask use it.
typedef struct CamTaskNode {
    /* 0x00 */ u8 _00[0xC];
    /* 0x0C */ struct CamTaskNode* parent; // the scene that inserted it
    /* 0x10 */ s16 modelsLoadedInd;        // in the parent, for CAM_CMD_WAIT_FIELDER_MODELS
    /* 0x12 */ u8 _12[0xC];
    /* 0x1E */ u16 slot;
    /* 0x20 */ u8 _20[2];
    /* 0x22 */ s16 state;
} CamTaskNode;

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

// Camera data tables, .data 0x1C0A8-0x21010 (address order). Jump tables for the
// switches in the camera script code are emitted by the compiler and not listed here.
s32 camScene_unused109[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_unused0[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 4,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_unused1[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_TARGET, 4,
    CAM_CMD_SET_MOTION, 0,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_SET_MOTION, 1,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_SET_MOTION, 2,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_unused2[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 0,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 1,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_unused3[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, 3,
    CAM_CMD_SET_MOTION, 3,
    CAM_CMD_WAIT, 1800,
    CAM_CMD_END,
};
s32 camScene_unused4[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_WAIT, 60,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_WAIT, 60,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_WAIT, 60,
    CAM_CMD_END,
};
s32 camScene_unused5[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_unused6[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_09B2, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_unused7[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_09B2, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartMarioStadium[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartBowsersCastle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 152,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 153,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartWarioPalace[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 149,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 150,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 151,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartYoshiPark[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 161,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 162,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 163,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartPeachGarden[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 154,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 155,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 156,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartDKJungle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 158,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 160,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameStartToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangeMarioStadium[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_MARIO_STADIUM, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangeBowsersCastle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_BOWSERS_CASTLE, 7,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangeWarioPalace[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_WARIO_PALACE, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangeYoshiPark[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_YOSHI_PARK, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangePeachGarden[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_PEACH_GARDEN, 7,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangeDKJungle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_DK_JUNGLE, 7,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_inningChangeToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_MARIO_STADIUM, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndMarioStadium[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 196,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 197,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndBowsersCastle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 206,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 207,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 208,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndWarioPalace[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 200,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 201,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndYoshiPark[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 202,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 203,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndPeachGarden[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 198,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 199,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 190,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndDKJungle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 204,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 195,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 205,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameEndToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 186,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_pauseMarioStadium[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 186,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_pauseBowsersCastle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 186,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_pauseWarioPalace[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 186,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_pauseYoshiPark[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 186,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 192,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_pausePeachGarden[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 189,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 190,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 191,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_pauseDKJungle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 193,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 194,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 195,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_pauseToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 186,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 187,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 188,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_challengeStartMarioStadium[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_challengeStartBowsersCastle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 152,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 153,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_challengeStartWarioPalace[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 149,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 150,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 151,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_challengeStartYoshiPark[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 161,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 162,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 163,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_challengeStartPeachGarden[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 154,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 155,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 156,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_challengeStartDKJungle[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 158,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 160,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartBobombDerby[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 268,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 269,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 270,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartStarDash[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 152,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 153,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartChainChompSprint[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 149,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 150,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 151,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartPiranhaPanic[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 161,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 271,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 272,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartWallBall[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 154,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 155,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 156,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartBarrelBatter[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 158,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 160,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameStartToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_TOY_FIELD_START1, 3,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_TOY_FIELD_START2, 4,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_TOY_FIELD_START3, 3,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangeBobombDerby[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_MARIO_STADIUM, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangeStarDash[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_BOWSERS_CASTLE, 7,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangeChainChompSprint[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_WARIO_PALACE, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangePiranhaPanic[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_YOSHI_PARK, 5,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangeWallBall[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_PEACH_GARDEN, 7,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangeBarrelBatter[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_INNING_CHANGE_DK_JUNGLE, 7,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameInningChangeToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_LOOP_START, -1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_TOY_FIELD_INNING_CHANGE1, 2,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_TOY_FIELD_INNING_CHANGE2, 2,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_TOY_FIELD_INNING_CHANGE3, 2,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_LOOP_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndBobombDerby[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndStarDash[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndChainChompSprint[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndPiranhaPanic[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndWallBall[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndBarrelBatter[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_minigameEndToyField[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 146,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 147,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION, 148,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camMotionsUnused0[] = { 146, 147, 148 };
s32 camMotionsUnused1[] = { 146, 147, 148 };
s32 camMotionsUnused2[] = { 146, 147, 148 };
s32 camMotionsBodyCheckHitLeft[] = { 7, 8, 9 };
s32 camMotionsBodyCheckHitRight[] = { 10, 11, 12 };
s32 camMotionsUnused5[] = { 21, 22, 23 };
s32 camMotionsUnused6[] = { 24, 25, 22 };
s32 camMotionsHomeRunTrot[] = { 33, 34, 35, 36, 35, 34 };
s32 camMotionsReplayPitchA[] = { 15, 16, 17, 18, 19, 20 };
s32 camMotionsBatterCloseUpRightHanded[] = { 215, 216, 217, 218, 219, 220 };
s32 camMotionsBatterCloseUpLeftHanded[] = { 221, 222, 223, 224, 225, 226 };
s32 camMotionsStarChanceMatchupRightHanded[] = { 209, 210, 211 };
s32 camMotionsStarChanceMatchupLeftHanded[] = { 212, 213, 214 };
s32 camMotionsStarChanceMatchup[] = { 244, 245, 246 };
s32 camMotionsStarChanceSecondCloseUp[] = { 247, 248, 249 };
s32 camMotionsStarChanceSecondThirdCloseUp[] = { 254, 255 };
s32 camMotionsStarChanceThirdCloseUp[] = { 250, 251, 252 };
s32 camMotionsStarChanceBasesLoadedCloseUp[] = { 256, 257, 258 };
s32 camMotionsStarChanceSecond[] = { 229, 230, 231, 232, 233 };
s32 camMotionsStarChanceThird[] = { 237, 238, 239 };
s32 camMotionsStarChanceSecondThird[] = { 234, 235, 236 };
s32 camMotionsUnused21[] = { 227, 228 };
s32 camMotionsSplitLeftHandedA[] = { 260 };
s32 camMotionsSplitRightHandedB[] = { 261 };
s32 camMotionsSplitLeftHandedB[] = { 262 };
s32 camMotionsSplitRightHandedA[] = { 263 };
s32 camMotionsHomeRunBallHitLeft[] = { 49, 51 };
s32 camMotionsHomeRunBallHitRight[] = { 50, 52 };
s32 camMotionsHomeRunPitch[] = { 13, 14 };
s32 camMotionsReplayPitchB[] = { 88, 89, 90, 91 };
s32 camMotionsReplayHitLeft[] = { 102, 103, 104 };
s32 camMotionsReplayHitRight[] = { 105, 106, 107 };
s32 camMotionsRbiContactHitLeft[] = { 108, 109, 110, 116 };
s32 camMotionsRbiContactHitRight[] = { 47, 112, 113, 117 };
s32 camMotionsUnused34[] = { 48, 114 };
s32 camMotionsUnused35[] = { 111, 115 };
s32 camMotionsScoringRunner[] = { 95, 96 };
s32 camMotionsRunScored[] = { 99, 101 };
s32 camMotionsStrikeoutPitcher[] = { 131, 132 };
s32 camMotionsUnused39[] = { 146, 164, 165 };
s32 camMotionsUnused40[] = { 147, 166 };
s32 camMotionsUnused41[] = { 148, 167, 168 };
s32 camMotionsUnused42[] = { 157, 158 };
s32 camMotionsUnused43[] = { 159, 160 };
s32 camMotionsInningChangeMarioStadium[] = { 164, 165, 166, 167, 168 };
s32 camMotionsInningChangePeachGarden[] = { 164, 165, 166, 184, 169, 170, 171 };
s32 camMotionsInningChangeWarioPalace[] = { 172, 173, 174, 175, 176 };
s32 camMotionsInningChangeYoshiPark[] = { 177, 178, 179, 180, 181 };
s32 camMotionsInningChangeDKJungle[] = { 164, 165, 166, 167, 168, 182, 183 };
s32 camMotionsInningChangeBowsersCastle[] = { 164, 165, 166, 167, 168, 184, 185 };
s32 camMotionsUnused50[] = { 141 };
s32 camMotionsUnused51[] = { 142 };
s32 camMotionsUnused52[] = { 143 };
s32 camMotionsUnused53[] = { 144 };
s32 camMotionsUnused54[] = { 123, 124, 125 };
#if VERSION < VERSION_JP // the demos have one set of catch motions for both sides
s32 camMotionsCatch[] = { 127, 128, 129, 130 };
#else
s32 camMotionsCatchHitLeft[] = { 129, 130 };
s32 camMotionsCatchHitRight[] = { 127, 128 };
#endif
s32 camMotionsToyFieldStart1[] = { 288, 289, 290 };
s32 camMotionsToyFieldStart2[] = { 291, 292, 293, 294 };
s32 camMotionsToyFieldStart3[] = { 295, 296, 297 };
s32 camMotionsToyFieldInningChange1[] = { 298, 299 };
s32 camMotionsToyFieldInningChange2[] = { 300, 301 };
s32 camMotionsToyFieldInningChange3[] = { 302, 303 };
s32 camMotionsResults[] = { 264, 265 };
s32 camMotionsGameResultsEnd[] = { 266, 267 };
s32 camMotionsStarChancePlayOver[] = { 306, 307, 308 };
s32 camMotionsUnused66[] = { 310, 311, 312 };
s32 camMotionsSoloMinigameResultsEnd[] = { 273, 274 };
s32* camMotionSets[] = {
    camMotionsUnused0, camMotionsUnused1,
    camMotionsUnused2, camMotionsBodyCheckHitLeft, camMotionsBodyCheckHitRight, camMotionsUnused5,
    camMotionsUnused6, camMotionsHomeRunTrot, camMotionsReplayPitchA, camMotionsBatterCloseUpRightHanded,
    camMotionsBatterCloseUpLeftHanded, camMotionsStarChanceMatchupRightHanded, camMotionsStarChanceMatchupLeftHanded, camMotionsStarChanceMatchup,
    camMotionsStarChanceSecondCloseUp, camMotionsStarChanceSecondThirdCloseUp, camMotionsStarChanceThirdCloseUp, camMotionsStarChanceBasesLoadedCloseUp,
    camMotionsStarChanceSecond, camMotionsStarChanceThird, camMotionsStarChanceSecondThird, camMotionsUnused21,
    camMotionsSplitLeftHandedA, camMotionsSplitRightHandedB, camMotionsSplitLeftHandedB, camMotionsSplitRightHandedA,
    camMotionsHomeRunBallHitLeft, camMotionsHomeRunBallHitRight, camMotionsHomeRunPitch, camMotionsReplayPitchB,
    camMotionsReplayHitLeft, camMotionsReplayHitRight, camMotionsRbiContactHitLeft, camMotionsRbiContactHitRight,
    camMotionsUnused34, camMotionsUnused35, camMotionsScoringRunner, camMotionsRunScored,
    camMotionsStrikeoutPitcher, camMotionsUnused39, camMotionsUnused40, camMotionsUnused41,
    camMotionsUnused42, camMotionsUnused43, camMotionsInningChangeMarioStadium, camMotionsInningChangePeachGarden,
    camMotionsInningChangeWarioPalace, camMotionsInningChangeYoshiPark, camMotionsInningChangeDKJungle, camMotionsInningChangeBowsersCastle,
    camMotionsUnused50, camMotionsUnused51, camMotionsUnused52, camMotionsUnused53,
    camMotionsUnused54,
#if VERSION < VERSION_JP // one set for both sides
    camMotionsCatch,
#else
    camMotionsCatchHitLeft, camMotionsCatchHitRight,
#endif
    camMotionsToyFieldStart1,
    camMotionsToyFieldStart2, camMotionsToyFieldStart3, camMotionsToyFieldInningChange1, camMotionsToyFieldInningChange2,
    camMotionsToyFieldInningChange3, camMotionsResults, camMotionsGameResultsEnd, camMotionsStarChancePlayOver,
    camMotionsUnused66, camMotionsSoloMinigameResultsEnd,
};
s32 replayScenesHomeRun[] = {
    CAM_SCENE_REPLAY_HOME_RUN1,
    CAM_SCENE_REPLAY_HOME_RUN2,
    CAM_SCENE_REPLAY_HOME_RUN3,
};
s32 replayScenesLongHomeRun[] = {
    CAM_SCENE_REPLAY_HOME_RUN1,
    CAM_SCENE_REPLAY_HOME_RUN2,
    CAM_SCENE_REPLAY_HOME_RUN3,
};
s32 replayScenesRbiHit[] = {
    CAM_SCENE_REPLAY_RBI_HIT1,
    CAM_SCENE_REPLAY_RBI_HIT2,
    CAM_SCENE_REPLAY_RBI_HIT1,
};
s32 replayScenesSacFly[] = {
    CAM_SCENE_REPLAY_SAC_FLY,
    CAM_SCENE_REPLAY_SAC_FLY,
    CAM_SCENE_REPLAY_SAC_FLY,
};
s32 replayScenesStrikeout[] = {
    CAM_SCENE_REPLAY_STRIKEOUT1,
    CAM_SCENE_REPLAY_STRIKEOUT2,
    CAM_SCENE_REPLAY_STRIKEOUT2,
};
s32 replayScenesBigCatch[] = {
    CAM_SCENE_REPLAY_BIG_CATCH,
    CAM_SCENE_REPLAY_BIG_CATCH,
    CAM_SCENE_REPLAY_BIG_CATCH,
};
s32 replayScenesForceOut[] = {
    CAM_SCENE_REPLAY_FORCE_OUT,
    CAM_SCENE_REPLAY_FORCE_OUT,
    CAM_SCENE_REPLAY_FORCE_OUT,
};
// Scenes camera_replay picks one of at random, three for each kind of play.
enum REPLAY_SCENES {
    REPLAY_SCENES_HOME_RUN,
    REPLAY_SCENES_LONG_HOME_RUN,
    REPLAY_SCENES_RBI_HIT,
    REPLAY_SCENES_SAC_FLY,
    REPLAY_SCENES_STRIKEOUT, // always the second, but not in the demos
    REPLAY_SCENES_BIG_CATCH,
    REPLAY_SCENES_FORCE_OUT, // no replay is stored with its reason
};
s32 *replaySceneSets[] = {
    replayScenesHomeRun, replayScenesLongHomeRun, replayScenesRbiHit, replayScenesSacFly,
    replayScenesStrikeout, replayScenesBigCatch, replayScenesForceOut,
};
VecXYZ camTargetOffsets[2] = {
    {0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f},
};
s32 camScene_replayHomeRun1[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 8000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 8000, 2000, 1,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_A, 6,
    CAM_CMD_WAIT_CONTACT, -2,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 54, 55,
    CAM_CMD_HOLD_SIMULATION, 110,
    CAM_CMD_SHOW_SLOT, 1, 0,
    CAM_CMD_WAIT_DEAD_BALL, -60,
    CAM_CMD_SET_MOTION_BY_HIT_SIDE, 49, 50,
    CAM_CMD_WAIT_DEAD_BALL, 60,
    CAM_CMD_WAIT_DEAD_BALL, 600,
    CAM_CMD_END,
};
s32 camScene_replayHomeRun2[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 8000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 8000, 2000, 1,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_HOME_RUN_PITCH, 2,
    CAM_CMD_WAIT_CONTACT, -2,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 41, 42,
    CAM_CMD_HOLD_SIMULATION, 87,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION, 53,
    CAM_CMD_WAIT_DEAD_BALL, -30,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_HOME_RUN_BALL_HIT_LEFT, CAM_MOTIONS_HOME_RUN_BALL_HIT_RIGHT, 2,
    CAM_CMD_WAIT_DEAD_BALL, 60,
    CAM_CMD_WAIT_DEAD_BALL, 600,
    CAM_CMD_END,
};
s32 camScene_replayHomeRun3[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 8000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 8000, 2000, 1,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_A, 6,
    CAM_CMD_WAIT_PITCH_RELEASE, 15,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 37, 38,
    CAM_CMD_HOLD_SIMULATION, 50,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 44, 45,
    CAM_CMD_WAIT_CONTACT, 0,
    CAM_CMD_HOLD_SIMULATION, 2,
    CAM_CMD_WAIT_CONTACT, 20,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_MOTION_BY_HIT_SIDE, 47, 48,
    CAM_CMD_WAIT_DEAD_BALL, -40,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_HOME_RUN_BALL_HIT_LEFT, CAM_MOTIONS_HOME_RUN_BALL_HIT_RIGHT, 2,
    CAM_CMD_WAIT_DEAD_BALL, 60,
    CAM_CMD_WAIT_DEAD_BALL, 600,
    CAM_CMD_END,
};
s32 camScene_replayRbiHit1[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 92, 93,
    CAM_CMD_WAIT, 50,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_B, 4,
    CAM_CMD_WAIT_CONTACT, -5,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_RBI_CONTACT_HIT_LEFT, CAM_MOTIONS_RBI_CONTACT_HIT_RIGHT, 4,
    CAM_CMD_WAIT_CONTACT, 80,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_REPLAY_HIT_LEFT, CAM_MOTIONS_REPLAY_HIT_RIGHT, 3,
    CAM_CMD_WAIT, 40,
    CAM_CMD_GOTO_IF_SCORER_FROM_THIRD, CAM_SCENE_REPLAY_RBI_HIT_FROM_THIRD,
    CAM_CMD_WAIT_SCORER_ON_THIRD, -30,
    CAM_CMD_SET_TARGET_SCORER,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SCORING_RUNNER, 2,
    CAM_CMD_WAIT_SCORER_ON_THIRD, 30,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION, 94,
    CAM_CMD_WAIT_RUNNER_SCORED, -30,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_RUN_SCORED, 2,
    CAM_CMD_WAIT_RUNNER_SCORED, 10,
    CAM_CMD_SET_MOTION, 100,
    CAM_CMD_WAIT_RUNNER_SCORED, 150,
    CAM_CMD_END,
};
s32 camScene_replayRbiHit2[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 92, 93,
    CAM_CMD_WAIT, 50,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_B, 4,
    CAM_CMD_WAIT_CONTACT, 5,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 11000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 11000, 2000, 1,
    CAM_CMD_SET_TARGET_FOLLOW_HEADING, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION, 126,
    CAM_CMD_WAIT_CONTACT, 80,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_REPLAY_HIT_LEFT, CAM_MOTIONS_REPLAY_HIT_RIGHT, 3,
    CAM_CMD_WAIT, 40,
    CAM_CMD_GOTO_IF_SCORER_FROM_THIRD, CAM_SCENE_REPLAY_RBI_HIT_FROM_THIRD,
    CAM_CMD_WAIT_SCORER_ON_THIRD, -30,
    CAM_CMD_SET_TARGET_SCORER,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SCORING_RUNNER, 2,
    CAM_CMD_WAIT_SCORER_ON_THIRD, 30,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION, 94,
    CAM_CMD_WAIT_RUNNER_SCORED, -30,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_RUN_SCORED, 2,
    CAM_CMD_WAIT_RUNNER_SCORED, 10,
    CAM_CMD_SET_MOTION, 100,
    CAM_CMD_WAIT_RUNNER_SCORED, 150,
    CAM_CMD_END,
};
s32 camScene_replayRbiHitFromThird[] = {
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION_BY_HIT_SIDE, 97, 98,
    CAM_CMD_WAIT_RUNNER_SCORED, 150,
    CAM_CMD_END,
};
s32 camScene_replaySacFly[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_A, 6,
    CAM_CMD_WAIT_CONTACT, -3,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION_BY_HIT_SIDE, 97, 98,
    CAM_CMD_WAIT_BALL_HELD, -80,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 99,
    CAM_CMD_WAIT_BALL_HELD, -20,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION_BY_HIT_SIDE, 97, 98,
    CAM_CMD_WAIT_RUNNER_SCORED, -90,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_RUN_SCORED, 2,
    CAM_CMD_WAIT_RUNNER_SCORED, 60,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 100,
    CAM_CMD_WAIT_RUNNER_SCORED, 150,
    CAM_CMD_END,
};
s32 camScene_replayStrikeout1[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STRIKEOUT_PITCHER, 2,
    CAM_CMD_WAIT, 50,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_B, 2,
    CAM_CMD_WAIT_PITCH_RELEASE, 30,
#if VERSION >= VERSION_JP // the demos keep the bone's first position here
    CAM_CMD_SET_TRACK_BONE, 1,
#endif
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 133, 135,
    CAM_CMD_WAIT, 600,
#if VERSION >= VERSION_JP // the demos did not turn it on
    CAM_CMD_SET_TRACK_BONE, 0,
#endif
    CAM_CMD_END,
};
s32 camScene_replayStrikeout2[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STRIKEOUT_PITCHER, 2,
    CAM_CMD_WAIT, 50,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_B, 2,
    CAM_CMD_WAIT_STRIKEOUT, -5,
    CAM_CMD_SHOW_SLOT, 1, 0,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 139, 140,
    CAM_CMD_WAIT, 60,
    CAM_CMD_CROSSFADE, 5,
    CAM_CMD_WAIT, 1,
#if VERSION >= VERSION_JP // the demos keep the bone's first position here
    CAM_CMD_SET_TRACK_BONE, 1,
#endif
    CAM_CMD_WAIT, 10,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 9,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 137, 138,
    CAM_CMD_WAIT, 600,
#if VERSION >= VERSION_JP // the demos did not turn it on
    CAM_CMD_SET_TRACK_BONE, 0,
#endif
    CAM_CMD_END,
};
s32 camScene_replayBigCatch[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_REPLAY_PITCH_A, 6,
    CAM_CMD_WAIT_CONTACT, -5,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
#if VERSION < VERSION_JP // the demos follow the flying ball and freeze the match just before the catch
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_RBI_CONTACT_HIT_LEFT, CAM_MOTIONS_RBI_CONTACT_HIT_RIGHT, 4,
    CAM_CMD_WAIT_CONTACT, 7,
    CAM_CMD_SET_TARGET_FOLLOW_HEADING, CAM_TARGET_BALL,
    CAM_CMD_SET_MOTION, 126,
    CAM_CMD_WAIT_BALL_HELD, -2,
    CAM_CMD_SET_TARGET_FOLLOW_HEADING, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_CATCH, 4,
    CAM_CMD_HOLD_SIMULATION, 20,
    CAM_CMD_WAIT_BALL_HELD, 0,
    CAM_CMD_SET_TARGET_FIRST_CATCHER,
    CAM_CMD_WAIT, 60,
#else
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_REPLAY_HIT_LEFT, CAM_MOTIONS_REPLAY_HIT_RIGHT, 3,
    CAM_CMD_WAIT_BALL_HELD, -5,
    CAM_CMD_SET_EYE_SPRING, 3000, 1000, 1,
    CAM_CMD_SET_AIM_SPRING, 3000, 1000, 1,
    CAM_CMD_SET_TARGET_FIRST_CATCHER,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_CATCH_HIT_LEFT, CAM_MOTIONS_CATCH_HIT_RIGHT, 2,
    CAM_CMD_WAIT, 30,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 7000, 2000, 1,
    CAM_CMD_WAIT, 80,
#endif
    CAM_CMD_GOTO_IF_BODY_CHECK, CAM_SCENE_REPLAY_BIG_CATCH_BODY_CHECK,
    CAM_CMD_WAIT, 60,
    CAM_CMD_END,
};
s32 camScene_unused73[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_GOTO_IF_BODY_CHECK, CAM_SCENE_REPLAY_BIG_CATCH_BODY_CHECK,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_replayBigCatchBodyCheck[] = {
    CAM_CMD_WAIT, 60,
    CAM_CMD_SET_TARGET, CAM_TARGET_BALL,
    CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE, CAM_MOTIONS_BODY_CHECK_HIT_LEFT, CAM_MOTIONS_BODY_CHECK_HIT_RIGHT, 2,
    CAM_CMD_END,
};
s32 camScene_replayForceOut[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 9000, 2000, 1,
    CAM_CMD_SET_MOTION, 5,
    CAM_CMD_WAIT, 90,
    CAM_CMD_END,
};
AnimSetupEntry animSetupEntries[113] = {
    { {0.0f, -0.26f, 19.0f}, 0.0f, 63, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -3.0f}, 4.0f, 2, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {20.0f, 0.0f, 25.0f}, 0.6f, 2, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {12.0f, 0.0f, 40.0f}, 0.0f, 2, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {-20.0f, 0.0f, 25.0f}, -0.6f, 2, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {-12.0f, 0.0f, 40.0f}, 0.0f, 2, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {-40.0f, 0.0f, 67.0f}, 0.0f, 2, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 85.0f}, 0.0f, 2, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {40.0f, 0.0f, 67.0f}, 0.0f, 2, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -3.0f}, 4.0f, 0, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {20.0f, 0.0f, 25.0f}, 0.6f, 0, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {12.0f, 0.0f, 40.0f}, 0.0f, 0, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {-20.0f, 0.0f, 25.0f}, -0.6f, 0, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {-12.0f, 0.0f, 40.0f}, 0.0f, 0, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {-40.0f, 0.0f, 67.0f}, 0.0f, 0, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 85.0f}, 0.0f, 0, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {40.0f, 0.0f, 67.0f}, 0.0f, 0, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, -0.09f, 16.8f}, 0.0f, 4, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -3.0f}, 4.0f, 4, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {20.5f, 0.0f, 26.0f}, 0.6f, 4, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {12.0f, 0.0f, 40.0f}, 0.0f, 4, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {-20.0f, 0.0f, 25.0f}, -0.6f, 4, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {-12.0f, 0.0f, 40.0f}, 0.0f, 4, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {-40.0f, 0.0f, 67.0f}, 0.0f, 4, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 85.0f}, 0.0f, 4, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {40.0f, 0.0f, 67.0f}, 0.0f, 4, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, -0.09f, 16.8f}, 0.0f, 70, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, -0.09f, 18.8f}, 0.0f, 71, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -3.9f}, -2.9f, 62, 0, 1, 0, 0, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -4.0f}, -2.9f, 61, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -5.2f}, -2.9f, 61, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {18.23f, 0.0f, 20.4f}, 0.7853982f, 57, 0, 10, 0, 1, 3, 1, 0, {0, 0} },
    { {-1.5f, 0.0f, 38.0f}, -0.5235988f, 57, 0, 11, 0, 1, 3, 1, 0, {0, 0} },
    { {-17.5f, 0.0f, 18.3f}, -2.0943952f, 57, 0, 12, 0, 1, 3, 1, 0, {0, 0} },
    { {18.23f, 0.0f, 20.4f}, 0.7853982f, 57, 0, 10, 0, 0, 3, 1, 0, {0, 0} },
    { {-1.5f, 0.0f, 38.0f}, -0.5235988f, 57, 0, 11, 0, 0, 3, 1, 0, {0, 0} },
    { {-18.5f, 0.0f, 18.5f}, -2.0943952f, 57, 0, 12, 0, 0, 3, 1, 0, {0, 0} },
    { {18.23f, 0.0f, 20.4f}, 2.7052603f, 53, 0, 10, 0, 0, 3, 0, 0, {0, 0} },
    { {-1.5f, 0.0f, 38.0f}, 1.0471976f, 53, 0, 11, 0, 0, 3, 0, 0, {0, 0} },
    { {-17.5f, 0.0f, 18.3f}, -0.5235988f, 53, 0, 12, 0, 0, 3, 0, 0, {0, 0} },
    { {15.3f, 0.0f, 19.1f}, 0.7853982f, 57, 0, 10, 0, 1, 3, 0, 1, {0, 0} },
    { {-5.1f, 0.0f, 29.7f}, DEMO_VALUE(-0.61086524f, -0.75049156f), 57, 0, 11, 0, 1, 3, 0, 1, {0, 0} },
    { {-18.2f, 0.0f, 18.2f}, DEMO_VALUE(-2.1816616f, -2.268928f), 57, 0, 12, 0, 1, 3, 0, 1, {0, 0} },
    { {17.23f, 0.0f, 21.0f}, 0.7853982f, 58, 0, 9, 0, 0, 3, 1, 0, {0, 0} },
    { {-1.5f, 0.0f, 38.0f}, -0.5235988f, 58, 0, 9, 0, 0, 3, 1, 0, {0, 0} },
    { {-18.5f, 0.0f, 18.5f}, 4.886922f, 58, 0, 9, 0, 0, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 58, 0, 9, 0, 0, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 58, 0, 9, 0, 0, 3, 1, 0, {0, 0} },
    { {-0.0f, 0.0f, 0.6f}, -0.85f, 59, 0, 9, 2, 1, 3, 1, 0, {0, 0} },
    { {0.15f, 0.0f, 0.3f}, -0.7853982f, 60, 0, 9, 2, 0, 3, 1, 0, {0, 0} },
    { {9.23f, 0.0f, 29.4f}, 2.268928f, 59, 0, 9, 2, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 75, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 75, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 102, 0, 9, 1, 0, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 102, 0, 9, 1, 0, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 103, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 103, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 103, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 103, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 85, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 85, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 86, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 86, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 99, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 99, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 0.1f}, 3.1415927f, 103, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {-2.0f, 0.0f, 0.1f}, 3.1415927f, 103, 0, 9, 1, 1, 3, 1, 0, {0, 0} },
    { {0.0f, -0.26f, 19.0f}, 0.0f, 72, 0, 0, 0, 0, 3, 1, 0, {0, 0} },
    { {0.0f, -0.22f, 18.6f}, 0.0f, 108, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -3.0f}, 4.0f, 108, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {20.0f, 0.0f, 25.0f}, 0.6f, 108, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {12.0f, 0.0f, 40.0f}, 0.0f, 108, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {-20.0f, 0.0f, 25.0f}, -0.6f, 108, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {-12.0f, 0.0f, 40.0f}, 0.0f, 108, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {-40.0f, 0.0f, 67.0f}, 0.0f, 108, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 85.0f}, 0.0f, 108, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {40.0f, 0.0f, 67.0f}, 0.0f, 108, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 18.9f}, 0.0f, 108, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 14.0f}, 3.1415927f, 108, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {4.0f, 0.0f, 18.6f}, 1.5707964f, 108, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 22.6f}, 0.0f, 108, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {-3.0f, 0.0f, 16.6f}, 3.9269907f, 108, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {-3.0f, 0.0f, 20.0f}, 5.497787f, 108, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {-4.0f, 0.0f, 18.0f}, 4.712389f, 108, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {3.0f, 0.0f, 20.0f}, 0.7853982f, 108, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {3.0f, 0.0f, 16.0f}, 2.3561945f, 108, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, US_JP(0.2f, 0.0f), 30.0f}, 0.0f, 108, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {3.0f, US_JP(0.2f, 0.0f), 30.0f}, 0.0f, 108, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {-3.0f, US_JP(0.2f, 0.0f), 30.0f}, 0.0f, 108, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {6.0f, 0.0f, 30.0f}, 0.0f, 108, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {-6.0f, 0.0f, 30.0f}, 0.0f, 108, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {9.0f, 0.0f, 30.0f}, 0.0f, 108, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {-9.0f, 0.0f, 30.0f}, 0.0f, 108, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {12.0f, 0.0f, 30.0f}, 0.0f, 108, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {-12.0f, 0.0f, 30.0f}, 0.0f, 108, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, -0.22f, 18.6f}, 0.0f, 108, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {5.0f, 0.0f, 18.6f}, 1.0f, 108, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {-5.0f, 0.0f, 18.6f}, -1.0f, 108, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {-3.5f, 0.0f, 16.6f}, -1.6f, 108, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {3.5f, 0.0f, 20.6f}, 0.6f, 108, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {-4.5f, 0.0f, 20.6f}, -0.6f, 108, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, 21.0f}, 0.0f, 108, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, 21.0f}, 0.5f, 108, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {-2.5f, 0.0f, 20.6f}, 0.0f, 108, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
    { {0.0f, 0.0f, -5.0f}, 0.0f, 108, 0, 0, 0, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, -4.0f}, 0.0f, 108, 0, 1, 0, 1, 3, 1, 0, {0, 0} },
    { {2.0f, 0.0f, -4.0f}, 0.0f, 108, 0, 2, 0, 1, 3, 1, 0, {0, 0} },
    { {4.0f, 0.0f, -3.0f}, 0.0f, 108, 0, 3, 0, 1, 3, 1, 0, {0, 0} },
    { {4.0f, 0.0f, -3.0f}, 0.0f, 108, 0, 4, 0, 1, 3, 1, 0, {0, 0} },
    { {6.0f, 0.0f, -2.0f}, 0.0f, 108, 0, 5, 0, 1, 3, 1, 0, {0, 0} },
    { {6.0f, 0.0f, -2.0f}, 0.0f, 108, 0, 6, 0, 1, 3, 1, 0, {0, 0} },
    { {8.0f, 0.0f, -1.0f}, 0.0f, 108, 0, 7, 0, 1, 3, 1, 0, {0, 0} },
    { {8.0f, 0.0f, -1.0f}, 0.0f, 108, 0, 8, 0, 1, 3, 1, 0, {0, 0} },
};
u32 animSetupFielderEntries[] = {
    0, US_JP(0x3e4ccccd, 0x00000000), 0x41d00000, 0, 0x6e0000, 0x3, 0x1000000, 0x40400000, US_JP(0x3e4ccccd, 0x00000000), 0x41f00000,
    0, 0x6c0000, 0x1000103, 0x1000000, 0xc0400000, US_JP(0x3e4ccccd, 0x00000000), 0x41f00000, 0, 0x6c0000, 0x2000103,
    0x1000000, 0x40c00000, 0, 0x41f00000, 0, 0x6c0000, 0x3000103, 0x1000000, 0xc0c00000, 0,
    0x41f00000, 0, 0x6c0000, 0x4000103, 0x1000000, 0x41100000, 0, 0x41f00000, 0, 0x6c0000,
    0x5000103, 0x1000000, 0xc1100000, 0, 0x41f00000, 0, 0x6c0000, 0x6000103, 0x1000000, 0x41400000,
    0, 0x41f00000, 0, 0x6c0000, 0x7000103, 0x1000000, 0xc1400000, 0, 0x41f00000, 0,
    0x6c0000, 0x8000103, 0x1000000,
};
CamWalkTarget camWalkTargets[5] = {
    {{-0.0f, 0.0f, 40.0f}, 0.06f, 9},
    {{-18.5f, 0.0f, 18.5f}, 0.06f, 9},
    {{13.8f, 0.0f, 23.8f}, 0.04f, 10},
    {{-5.2f, 0.0f, 33.7f}, 0.04f, 11},
    {{-13.3f, 0.0f, 14.0f}, 0.04f, 12},
};
f32 characterWalkSpeeds[] = {
    0.06f, 0.06f, 0.08f, 0.06f, 0.04f, 0.06f, 0.05f, 0.04f, 0.05f, 0.04f,
    0.06f, 0.09f, 0.04f, 0.06f, 0.06f, 0.04f, 0.04f, 0.06f, 0.05f, 0.06f,
    0.04f, 0.06f, 0.06f, 0.06f, 0.04f, 0.04f, 0.04f, 0.06f, 0.05f, 0.06f,
    0.06f, 0.06f, 0.06f, 0.06f, 0.06f, 0.06f, 0.06f, 0.06f, 0.05f, 0.06f,
    0.05f, 0.05f, 0.04f, 0.04f, 0.04f, 0.04f, 0.04f, 0.04f, 0.06f, 0.06f,
    0.06f, 0.06f, 0.06f, 0.06f,
};
CHECK_ROWS(characterWalkSpeeds, NUM_CHOOSABLE_CHARACTERS);
f32 characterWalkStopFrames[] = {
    0.0f, 0.0f, 0.0f, 0.0f, 7.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f,
};
CHECK_ROWS(characterWalkStopFrames, NUM_CHOOSABLE_CHARACTERS);
#if VERSION >= VERSION_JP // the demos wait for the end of the captain's animation
f32 championshipPoseFrames[6] = {
    100.0f, 238.0f, 245.0f, 135.0f, 211.0f, 165.0f,
};
#endif
s32 camScene_homeRunTrot[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 210,
    CAM_CMD_ANIM_SETUP, 50, CAM_CMD_ANIM_SETUP, 17, CAM_CMD_ANIM_SETUP, 18, CAM_CMD_ANIM_SETUP, 19,
    CAM_CMD_ANIM_SETUP, 20, CAM_CMD_ANIM_SETUP, 21, CAM_CMD_ANIM_SETUP, 22, CAM_CMD_ANIM_SETUP, 23,
    CAM_CMD_ANIM_SETUP, 24, CAM_CMD_ANIM_SETUP, 25,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_HOME_RUN_TROT, 6,
    CAM_CMD_WALK_TO_AT_CHARACTER_SPEED, 0,
    CAM_CMD_WAIT_WALK_END, 9,
    CAM_CMD_WALK_TO_AT_CHARACTER_SPEED, 1,
    CAM_CMD_WAIT_WALK_END, 9,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_unused77[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_unused78[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_homeRunCelebration[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 0,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_SCENE_LENGTH, 600,
    CAM_CMD_ANIM_SETUP, 17, CAM_CMD_ANIM_SETUP, 19, CAM_CMD_ANIM_SETUP, 20, CAM_CMD_ANIM_SETUP, 21,
    CAM_CMD_ANIM_SETUP, 22, CAM_CMD_ANIM_SETUP, 23, CAM_CMD_ANIM_SETUP, 24, CAM_CMD_ANIM_SETUP, 25,
    CAM_CMD_ANIM_SETUP, 49,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION_HOME_RUN_BY_BATTER,
#if VERSION >= VERSION_JP // the demos only wait for the animation
    CAM_CMD_WAIT, 180,
#endif
    CAM_CMD_WAIT_ANIM_END, 9,
    CAM_CMD_END,
};
s32 camScene_unused80[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_unused81[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_singleCelebration[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 180,
#if VERSION >= VERSION_JP // the demos keep the bone's first position here
    CAM_CMD_SET_TRACK_BONE, 1,
#endif
    CAM_CMD_ANIM_SETUP, 28, CAM_CMD_ANIM_SETUP, 19, CAM_CMD_ANIM_SETUP, 20, CAM_CMD_ANIM_SETUP, 21,
    CAM_CMD_ANIM_SETUP, 22, CAM_CMD_ANIM_SETUP, 23, CAM_CMD_ANIM_SETUP, 24, CAM_CMD_ANIM_SETUP, 25,
    CAM_CMD_ANIM_SETUP, 43,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_MOTION_SINGLE_BY_BATTER,
    CAM_CMD_WAIT_ANIM_END, 9,
#if VERSION >= VERSION_JP // the demos did not turn it on
    CAM_CMD_SET_TRACK_BONE, 0,
#endif
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_doubleCelebration[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 180,
#if VERSION >= VERSION_JP // the demos keep the bone's first position here
    CAM_CMD_SET_TRACK_BONE, 1,
#endif
    CAM_CMD_ANIM_SETUP, 28, CAM_CMD_ANIM_SETUP, 19, CAM_CMD_ANIM_SETUP, 20, CAM_CMD_ANIM_SETUP, 21,
    CAM_CMD_ANIM_SETUP, 22, CAM_CMD_ANIM_SETUP, 23, CAM_CMD_ANIM_SETUP, 24, CAM_CMD_ANIM_SETUP, 25,
    CAM_CMD_ANIM_SETUP, 44,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_MOTION_DOUBLE_BY_BATTER,
    CAM_CMD_WAIT_ANIM_END, 9,
#if VERSION >= VERSION_JP // the demos did not turn it on
    CAM_CMD_SET_TRACK_BONE, 0,
#endif
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_tripleCelebration[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 180,
#if VERSION >= VERSION_JP // the demos keep the bone's first position here
    CAM_CMD_SET_TRACK_BONE, 1,
#endif
    CAM_CMD_ANIM_SETUP, 28, CAM_CMD_ANIM_SETUP, 19, CAM_CMD_ANIM_SETUP, 20, CAM_CMD_ANIM_SETUP, 21,
    CAM_CMD_ANIM_SETUP, 22, CAM_CMD_ANIM_SETUP, 23, CAM_CMD_ANIM_SETUP, 24, CAM_CMD_ANIM_SETUP, 25,
    CAM_CMD_ANIM_SETUP, 45,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_MOTION_TRIPLE_BY_BATTER,
    CAM_CMD_WAIT_ANIM_END, 9,
#if VERSION >= VERSION_JP // the demos did not turn it on
    CAM_CMD_SET_TRACK_BONE, 0,
#endif
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_starChanceSecond[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 240,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 32,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_SECOND, 5,
    CAM_CMD_WAIT, 60,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_starChanceThird[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 240,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_THIRD, 3,
    CAM_CMD_WAIT, 70,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_starChanceSecondThird[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 270,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_SECOND_THIRD, 3,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 60,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_starChanceBasesLoaded[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 1,
    CAM_CMD_SET_EYE_SPRING, 10000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 10000, 2000, 1,
    CAM_CMD_SET_SCENE_LENGTH, 300,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_MOTION, 240,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 55,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_SCRIPT_FRAME, 60,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_MOTION, 241,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 115,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_SCRIPT_FRAME, 120,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_MOTION, 242,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_SCRIPT_FRAME, 165,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_SCRIPT_FRAME, 180,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 243,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_starChanceMatchup[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 330,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_MATCHUP, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 10,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 15,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 20,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_starChanceFinalTwoOuts[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 180,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 30, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_STAR_CHANCE_MATCHUP_LEFT_HANDED, CAM_MOTIONS_STAR_CHANCE_MATCHUP_RIGHT_HANDED, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 20,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 25,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 30,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_starChanceSecondCloseUp[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 500,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_SECOND_CLOSE_UP, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 5,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 10,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_SCRIPT_FRAME, 110,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 53, 54,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_BATTER_CLOSE_UP_LEFT_HANDED, CAM_MOTIONS_BATTER_CLOSE_UP_RIGHT_HANDED, 6,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_ANIM_END, 9,
    CAM_CMD_END,
};
s32 camScene_starChanceThirdCloseUp[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 330,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_THIRD_CLOSE_UP, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 10,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 15,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_SCRIPT_FRAME, 120,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_SCRIPT_FRAME, 130,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 53, 54,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_BATTER_CLOSE_UP_LEFT_HANDED, CAM_MOTIONS_BATTER_CLOSE_UP_RIGHT_HANDED, 6,
    CAM_CMD_WAIT_ANIM_END, 9,
    CAM_CMD_END,
};
s32 camScene_starChanceSecondThirdCloseUp[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 400,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 11, CAM_CMD_ANIM_SETUP, 12,
    CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15, CAM_CMD_ANIM_SETUP, 16,
    CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_SECOND_THIRD_CLOSE_UP, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 5,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 10,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_SCRIPT_FRAME, 105,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_SCRIPT_FRAME, 110,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 53, 54,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_BATTER_CLOSE_UP_LEFT_HANDED, CAM_MOTIONS_BATTER_CLOSE_UP_RIGHT_HANDED, 6,
    CAM_CMD_WAIT_ANIM_END, 9,
    CAM_CMD_END,
};
s32 camScene_starChanceBasesLoadedCloseUp[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 330,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 29, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16, CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_BASES_LOADED_CLOSE_UP, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 5,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 20,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 40,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_SCRIPT_FRAME, 180,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 53, 54,
    CAM_CMD_SET_TARGET, CAM_TARGET_BATTER_RUNNER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_BATTER_CLOSE_UP_LEFT_HANDED, CAM_MOTIONS_BATTER_CLOSE_UP_RIGHT_HANDED, 6,
    CAM_CMD_WAIT_ANIM_END, 9,
    CAM_CMD_END,
};
s32 camScene_unused95[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 180,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 30, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_STAR_CHANCE_MATCHUP_LEFT_HANDED, CAM_MOTIONS_STAR_CHANCE_MATCHUP_RIGHT_HANDED, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 5,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 20,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 40,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_SCRIPT_FRAME, 170,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_starChanceMatchupSplit[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 339,
    CAM_CMD_ANIM_SETUP, 0, CAM_CMD_ANIM_SETUP, 30, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11,
    CAM_CMD_ANIM_SETUP, 12, CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15,
    CAM_CMD_ANIM_SETUP, 16,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND, CAM_MOTIONS_STAR_CHANCE_MATCHUP_LEFT_HANDED, CAM_MOTIONS_STAR_CHANCE_MATCHUP_RIGHT_HANDED, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 5,
    CAM_CMD_ANIM_SETUP, 37,
    CAM_CMD_WALK_TO, 2,
    CAM_CMD_WAIT_SCRIPT_FRAME, 10,
    CAM_CMD_ANIM_SETUP, 38,
    CAM_CMD_WALK_TO, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 15,
    CAM_CMD_ANIM_SETUP, 39,
    CAM_CMD_WALK_TO, 4,
    CAM_CMD_WAIT_SCRIPT_FRAME, 30,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 53, 54,
    CAM_CMD_WAIT_ANIM_END, 9,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_WAIT_WALK_END, 10,
    CAM_CMD_WAIT_ANIM_END, 10,
    CAM_CMD_ANIM_SETUP, 40,
    CAM_CMD_WAIT_WALK_END, 11,
    CAM_CMD_WAIT_ANIM_END, 11,
    CAM_CMD_ANIM_SETUP, 41,
    CAM_CMD_WAIT_WALK_END, 12,
    CAM_CMD_WAIT_ANIM_END, 12,
    CAM_CMD_ANIM_SETUP, 42,
    CAM_CMD_WAIT_SCRIPT_FRAME, 160,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_START_SPLIT_SCREEN_BY_BATTER_HAND, CAM_SCENE_SPLIT_LEFT_HANDED_A, CAM_SCENE_SPLIT_LEFT_HANDED_B, CAM_SCENE_SPLIT_RIGHT_HANDED_A, CAM_SCENE_SPLIT_RIGHT_HANDED_B,
};
s32 camScene_splitLeftHandedA[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_ANIM_SETUP, 0,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SPLIT_LEFT_HANDED_A, 1,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_splitLeftHandedB[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_ANIM_SETUP, 0,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SPLIT_LEFT_HANDED_B, 1,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_splitRightHandedB[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_ANIM_SETUP, 0,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SPLIT_RIGHT_HANDED_B, 1,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_splitRightHandedA[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_ANIM_SETUP, 0,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SPLIT_RIGHT_HANDED_A, 1,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
#if VERSION < VERSION_JP // the demos have two scripts, in three copies each. They end with the captain's animation, and no command turns skipping off while the models load
#define DEMO_CHAMPIONSHIP_SCRIPT { \
    CAM_CMD_BEGIN, \
    CAM_CMD_SET_MOTION_LOOP, 0, \
    CAM_CMD_SET_SCENE_LENGTH, 2100, \
    CAM_CMD_ASSIGN_NON_CAPTAIN_SLOTS, \
    CAM_CMD_START_SCREEN_PARTICLES, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 68, 68, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 69, 69, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 70, 70, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 71, 71, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 72, 72, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 73, 73, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 74, 74, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 75, 75, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 76, 76, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_SET_MOTION, 275, \
    CAM_CMD_WAIT_MOTION_END, \
    CAM_CMD_CROSSFADE, 30, \
    CAM_CMD_WAIT, 1, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_SET_MOTION, 276, \
    CAM_CMD_WAIT_MOTION_END, \
    CAM_CMD_CROSSFADE, 30, \
    CAM_CMD_WAIT, 1, \
    CAM_CMD_FADE_OUT, \
    CAM_CMD_WAIT_SCREEN_COVERED, \
    CAM_CMD_SHOW_FIELDERS, 0, \
    CAM_CMD_LOAD_FIELDER_MODELS, \
    CAM_CMD_WAIT_FIELDER_MODELS, \
    CAM_CMD_SHOW_FIELDERS, 1, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 86, 86, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 87, 87, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 88, 88, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 89, 89, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 90, 90, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 91, 91, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 92, 92, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 93, 93, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 94, 94, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_SET_MOTION, 279, \
    CAM_CMD_FADE_IN, \
    CAM_CMD_WAIT, 350, \
    CAM_CMD_CROSSFADE, 30, \
    CAM_CMD_WAIT, 1, \
    CAM_CMD_FIELDER_ANIM_SETUP, 0, CAM_CMD_FIELDER_ANIM_SETUP, 1, CAM_CMD_FIELDER_ANIM_SETUP, 2, \
    CAM_CMD_FIELDER_ANIM_SETUP, 3, CAM_CMD_FIELDER_ANIM_SETUP, 4, CAM_CMD_FIELDER_ANIM_SETUP, 5, \
    CAM_CMD_FIELDER_ANIM_SETUP, 6, CAM_CMD_FIELDER_ANIM_SETUP, 7, CAM_CMD_FIELDER_ANIM_SETUP, 8, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_GIVE_CAPTAIN_CUP, \
    CAM_CMD_SET_MOTION_BY_CAPTAIN_2, \
    CAM_CMD_WAIT_CAPTAIN_ANIM_END, 0, \
    CAM_CMD_STOP_SCREEN_PARTICLES, \
    CAM_CMD_END, \
}
#define DEMO_CHAMPIONSHIP_SCRIPT_2 { \
    CAM_CMD_BEGIN, \
    CAM_CMD_SET_MOTION_LOOP, 0, \
    CAM_CMD_SET_SCENE_LENGTH, 2100, \
    CAM_CMD_ASSIGN_NON_CAPTAIN_SLOTS, \
    CAM_CMD_START_SCREEN_PARTICLES, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 68, 68, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 69, 69, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 70, 70, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 71, 71, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 72, 72, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 73, 73, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 74, 74, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 75, 75, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 76, 76, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_SET_MOTION, 275, \
    CAM_CMD_WAIT_MOTION_END, \
    CAM_CMD_CROSSFADE, 60, \
    CAM_CMD_WAIT, 1, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 77, 77, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 78, 78, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 79, 79, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 80, 80, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 81, 81, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 82, 82, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 83, 83, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 84, 84, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 85, 85, \
    CAM_CMD_SET_MOTION, 280, \
    CAM_CMD_WAIT, 210, \
    CAM_CMD_CROSSFADE, 30, \
    CAM_CMD_WAIT, 1, \
    CAM_CMD_FADE_OUT, \
    CAM_CMD_WAIT_SCREEN_COVERED, \
    CAM_CMD_SHOW_FIELDERS, 0, \
    CAM_CMD_LOAD_FIELDER_MODELS, \
    CAM_CMD_WAIT_FIELDER_MODELS, \
    CAM_CMD_SHOW_FIELDERS, 1, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 86, 86, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 87, 87, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 88, 88, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 89, 89, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 90, 90, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 91, 91, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 92, 92, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 93, 93, \
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 94, 94, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_SET_MOTION, 279, \
    CAM_CMD_FADE_IN, \
    CAM_CMD_WAIT, 350, \
    CAM_CMD_CROSSFADE, 20, \
    CAM_CMD_WAIT, 1, \
    CAM_CMD_FIELDER_ANIM_SETUP, 0, CAM_CMD_FIELDER_ANIM_SETUP, 1, CAM_CMD_FIELDER_ANIM_SETUP, 2, \
    CAM_CMD_FIELDER_ANIM_SETUP, 3, CAM_CMD_FIELDER_ANIM_SETUP, 4, CAM_CMD_FIELDER_ANIM_SETUP, 5, \
    CAM_CMD_FIELDER_ANIM_SETUP, 6, CAM_CMD_FIELDER_ANIM_SETUP, 7, CAM_CMD_FIELDER_ANIM_SETUP, 8, \
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE, \
    CAM_CMD_GIVE_CAPTAIN_CUP, \
    CAM_CMD_SET_MOTION_BY_CAPTAIN_2, \
    CAM_CMD_WAIT_CAPTAIN_ANIM_END, 0, \
    CAM_CMD_STOP_SCREEN_PARTICLES, \
    CAM_CMD_END, \
}
s32 camScene_championshipWalkOff[] = DEMO_CHAMPIONSHIP_SCRIPT;
s32 camScene_championship[] = DEMO_CHAMPIONSHIP_SCRIPT;
s32 camScene_demo103[] = DEMO_CHAMPIONSHIP_SCRIPT;
s32 camScene_demo104[] = DEMO_CHAMPIONSHIP_SCRIPT_2;
s32 camScene_demo105[] = DEMO_CHAMPIONSHIP_SCRIPT_2;
s32 camScene_demo106[] = DEMO_CHAMPIONSHIP_SCRIPT_2;
#else
s32 camScene_championshipWalkOff[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 2100,
    CAM_CMD_ASSIGN_NON_CAPTAIN_SLOTS,
    CAM_CMD_START_SCREEN_PARTICLES,
    CAM_CMD_SET_STADIUM_LIGHTS, 4,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 68, 68, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 69, 69,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 70, 70, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 71, 71,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 72, 72, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 73, 73,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 74, 74, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 75, 75,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 76, 76,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 275,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 30,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 276,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 30,
    CAM_CMD_WAIT, 1,
    CAM_CMD_STOP_SCREEN_PARTICLES,
    CAM_CMD_SET_CHAMPIONSHIP_SKIP, 0,
    CAM_CMD_WAIT, 1,
    CAM_CMD_FADE_OUT,
    CAM_CMD_WAIT_SCREEN_COVERED,
    CAM_CMD_SHOW_FIELDERS, 0,
    CAM_CMD_LOAD_FIELDER_MODELS,
    CAM_CMD_WAIT_FIELDER_MODELS,
    CAM_CMD_SHOW_FIELDERS, 1,
    CAM_CMD_SET_CHAMPIONSHIP_SKIP, 1,
    CAM_CMD_START_SCREEN_PARTICLES,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 86, 86, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 87, 87,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 88, 88, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 89, 89,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 90, 90, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 91, 91,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 92, 92, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 93, 93,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 94, 94,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 279,
    CAM_CMD_FADE_IN,
    CAM_CMD_WAIT, 350,
    CAM_CMD_CROSSFADE, 30,
    CAM_CMD_WAIT, 1,
    CAM_CMD_FIELDER_ANIM_SETUP, 0, CAM_CMD_FIELDER_ANIM_SETUP, 1, CAM_CMD_FIELDER_ANIM_SETUP, 2,
    CAM_CMD_FIELDER_ANIM_SETUP, 3, CAM_CMD_FIELDER_ANIM_SETUP, 4, CAM_CMD_FIELDER_ANIM_SETUP, 5,
    CAM_CMD_FIELDER_ANIM_SETUP, 6, CAM_CMD_FIELDER_ANIM_SETUP, 7, CAM_CMD_FIELDER_ANIM_SETUP, 8,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_GIVE_CAPTAIN_CUP,
    CAM_CMD_SET_MOTION_BY_CAPTAIN_2,
    CAM_CMD_WAIT_CHAMPIONSHIP_POSE,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
s32 camScene_championship[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_SCENE_LENGTH, 2100,
    CAM_CMD_ASSIGN_NON_CAPTAIN_SLOTS,
    CAM_CMD_START_SCREEN_PARTICLES,
    CAM_CMD_SET_STADIUM_LIGHTS, 4,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 68, 68, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 69, 69,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 70, 70, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 71, 71,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 72, 72, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 73, 73,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 74, 74, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 75, 75,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 76, 76,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 275,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 60,
    CAM_CMD_WAIT, 1,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 77, 77, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 78, 78,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 79, 79, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 80, 80,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 81, 81, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 82, 82,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 83, 83, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 84, 84,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 85, 85,
    CAM_CMD_SET_MOTION, 280,
    CAM_CMD_WAIT, 210,
    CAM_CMD_CROSSFADE, 30,
    CAM_CMD_WAIT, 1,
    CAM_CMD_STOP_SCREEN_PARTICLES,
    CAM_CMD_SET_CHAMPIONSHIP_SKIP, 0,
    CAM_CMD_WAIT, 1,
    CAM_CMD_FADE_OUT,
    CAM_CMD_WAIT_SCREEN_COVERED,
    CAM_CMD_SHOW_FIELDERS, 0,
    CAM_CMD_LOAD_FIELDER_MODELS,
    CAM_CMD_WAIT_FIELDER_MODELS,
    CAM_CMD_SHOW_FIELDERS, 1,
    CAM_CMD_SET_CHAMPIONSHIP_SKIP, 1,
    CAM_CMD_START_SCREEN_PARTICLES,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 86, 86, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 87, 87,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 88, 88, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 89, 89,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 90, 90, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 91, 91,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 92, 92, CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 93, 93,
    CAM_CMD_ANIM_SETUP_BY_CAPTAIN, 94, 94,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 279,
    CAM_CMD_FADE_IN,
    CAM_CMD_WAIT, 350,
    CAM_CMD_CROSSFADE, 20,
    CAM_CMD_WAIT, 1,
    CAM_CMD_FIELDER_ANIM_SETUP, 0, CAM_CMD_FIELDER_ANIM_SETUP, 1, CAM_CMD_FIELDER_ANIM_SETUP, 2,
    CAM_CMD_FIELDER_ANIM_SETUP, 3, CAM_CMD_FIELDER_ANIM_SETUP, 4, CAM_CMD_FIELDER_ANIM_SETUP, 5,
    CAM_CMD_FIELDER_ANIM_SETUP, 6, CAM_CMD_FIELDER_ANIM_SETUP, 7, CAM_CMD_FIELDER_ANIM_SETUP, 8,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_GIVE_CAPTAIN_CUP,
    CAM_CMD_SET_MOTION_BY_CAPTAIN_2,
    CAM_CMD_WAIT_CHAMPIONSHIP_POSE,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
    CAM_CMD_BEGIN,
    CAM_CMD_END,
};
#endif
s32 camScene_toyFieldTurnEnd[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 0,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 304,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_CROSSFADE, 30,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION, 305,
    CAM_CMD_WAIT_MOTION_END,
    CAM_CMD_END,
};
s32 camScene_gameResults[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 0,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_RESULTS, 2,
    CAM_CMD_WAIT, 110,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_GAME_RESULTS_END, 2,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_soloMinigameResults[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 0,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_RESULTS, 2,
    CAM_CMD_WAIT, 110,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_SOLO_MINIGAME_RESULTS_END, 2,
    CAM_CMD_WAIT_LAST_FRAME,
#if VERSION >= VERSION_JP // the demos hold no picture that has to be waited for
    CAM_CMD_WAIT, 1,
#endif
    CAM_CMD_END,
};
s32 camScene_starChancePlayOver[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_SET_FILTER, 0,
    CAM_CMD_SET_EYE_SPRING, 7000, 2000, 1,
    CAM_CMD_SET_AIM_SPRING, 1000, 2000, 1,
    CAM_CMD_SET_SCENE_LENGTH, 300,
    CAM_CMD_ANIM_SETUP, 67, CAM_CMD_ANIM_SETUP, 10, CAM_CMD_ANIM_SETUP, 11, CAM_CMD_ANIM_SETUP, 12,
    CAM_CMD_ANIM_SETUP, 13, CAM_CMD_ANIM_SETUP, 14, CAM_CMD_ANIM_SETUP, 15, CAM_CMD_ANIM_SETUP, 16,
    CAM_CMD_ANIM_SETUP, 31, CAM_CMD_ANIM_SETUP, 32, CAM_CMD_ANIM_SETUP, 33,
    CAM_CMD_ANIM_SETUP_BY_BATTER_HAND, 51, 52,
    CAM_CMD_SET_TARGET, CAM_TARGET_PITCHER,
    CAM_CMD_SET_TARGET_DEFAULT_BONE, 0,
    CAM_CMD_SET_RANDOM_MOTION, CAM_MOTIONS_STAR_CHANCE_PLAY_OVER, 3,
    CAM_CMD_WAIT_SCRIPT_FRAME, 120,
    CAM_CMD_CROSSFADE, 15,
    CAM_CMD_WAIT, 1,
#if VERSION < VERSION_JP // one motion for left- and right-handed batters, and the camera stays on the pitcher
    CAM_CMD_SET_MOTION, 313,
#else
    CAM_CMD_SET_TARGET, CAM_TARGET_NONE,
    CAM_CMD_SET_MOTION_BY_BATTER_HAND, 314, 313,
#endif
    CAM_CMD_WAIT_ANIM_END, 0,
    CAM_CMD_ANIM_SETUP, 0,
    CAM_CMD_WAIT_SCRIPT_FRAME, 250,
    CAM_CMD_END,
};
s32 camScene_starChanceSetup1[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_SET_MOTION_LOOP, 0,
    CAM_CMD_END,
};
s32 camScene_unusedSplit[] = {
    CAM_CMD_BEGIN,
    CAM_CMD_START_SPLIT_SCREEN, CAM_SCENE_SPLIT_LEFT_HANDED_A, CAM_SCENE_SPLIT_LEFT_HANDED_A,
    CAM_CMD_END,
};
s32 *camSceneScripts[] = {
    camScene_unused0, camScene_unused1, camScene_unused2, camScene_unused3,
    camScene_unused4, camScene_unused5, camScene_unused6, camScene_unused7,
    camScene_gameStartMarioStadium, camScene_gameStartBowsersCastle, camScene_gameStartWarioPalace, camScene_gameStartYoshiPark,
    camScene_gameStartPeachGarden, camScene_gameStartDKJungle, camScene_gameStartToyField, camScene_inningChangeMarioStadium,
    camScene_inningChangeBowsersCastle, camScene_inningChangeWarioPalace, camScene_inningChangeYoshiPark, camScene_inningChangePeachGarden,
    camScene_inningChangeDKJungle, camScene_inningChangeToyField, camScene_gameEndMarioStadium, camScene_gameEndBowsersCastle,
    camScene_gameEndWarioPalace, camScene_gameEndYoshiPark, camScene_gameEndPeachGarden, camScene_gameEndDKJungle,
    camScene_gameEndToyField, camScene_pauseMarioStadium, camScene_pauseBowsersCastle, camScene_pauseWarioPalace,
    camScene_pauseYoshiPark, camScene_pausePeachGarden, camScene_pauseDKJungle, camScene_pauseToyField,
    camScene_minigameStartBobombDerby, camScene_minigameStartStarDash, camScene_minigameStartChainChompSprint, camScene_minigameStartPiranhaPanic,
    camScene_minigameStartWallBall, camScene_minigameStartBarrelBatter, camScene_minigameStartToyField, camScene_minigameInningChangeBobombDerby,
    camScene_minigameInningChangeStarDash, camScene_minigameInningChangeChainChompSprint, camScene_minigameInningChangePiranhaPanic, camScene_minigameInningChangeWallBall,
    camScene_minigameInningChangeBarrelBatter, camScene_minigameInningChangeToyField, camScene_minigameEndBobombDerby, camScene_minigameEndStarDash,
    camScene_minigameEndChainChompSprint, camScene_minigameEndPiranhaPanic, camScene_minigameEndWallBall, camScene_minigameEndBarrelBatter,
    camScene_minigameEndToyField, camScene_challengeStartMarioStadium, camScene_challengeStartBowsersCastle, camScene_challengeStartWarioPalace,
    camScene_challengeStartYoshiPark, camScene_challengeStartPeachGarden, camScene_challengeStartDKJungle, camScene_replayHomeRun1,
    camScene_replayHomeRun2, camScene_replayHomeRun3, camScene_replayRbiHit1, camScene_replayRbiHit2,
    camScene_replayRbiHitFromThird, camScene_replaySacFly, camScene_replayStrikeout1, camScene_replayStrikeout2,
    camScene_replayBigCatch, camScene_unused73, camScene_replayBigCatchBodyCheck, camScene_replayForceOut,
    camScene_homeRunTrot, camScene_unused77, camScene_unused78, camScene_homeRunCelebration,
    camScene_unused80, camScene_unused81, camScene_singleCelebration, camScene_doubleCelebration,
    camScene_tripleCelebration, camScene_starChanceSecond, camScene_starChanceThird, camScene_starChanceSecondThird,
    camScene_starChanceBasesLoaded, camScene_starChanceMatchup, camScene_starChanceFinalTwoOuts, camScene_starChanceSecondCloseUp,
    camScene_starChanceThirdCloseUp, camScene_starChanceSecondThirdCloseUp, camScene_starChanceBasesLoadedCloseUp, camScene_unused95,
    camScene_starChanceMatchupSplit, camScene_splitLeftHandedA, camScene_splitLeftHandedB, camScene_splitRightHandedB,
    camScene_splitRightHandedA, camScene_championshipWalkOff, camScene_championship,
#if VERSION < VERSION_JP // the demos have four more scripts
    camScene_demo103, camScene_demo104, camScene_demo105, camScene_demo106,
#endif
    camScene_toyFieldTurnEnd,
    camScene_gameResults, camScene_soloMinigameResults, camScene_starChancePlayOver, camScene_starChanceSetup1,
    camScene_unusedSplit, camScene_unused109,
};
s32 camTrackKeySizes[] = {
    52, 56, 48,
};
s32 camTrackKeyVecCounts[] = {
    7, 7, 6,
};
u32 cameraDataFileDescriptor[] = {
    ASSET_DATA_CAMERA_DATA_SETS,
};
VecXYZ camAxisY = {0.0f, 1.0f, 0.0f};
VecXYZ camAxisZ = {0.0f, 0.0f, 1.0f};
VecXYZ camAxisNegZ = {0.0f, 0.0f, -1.0f};

static s16 lbl_3_bss_B67C[14];
static s16 camDebugPointCount;
static s16 pad_05_0000B678_bss;

#define CAM_POINT_CAPACITY 1000
// Value of an unused overlay point (x, y and z).
#define CAM_POINT_UNUSED (-1000.0f)

#define CTX (g_CamScriptContext.script)

#define CAM_PI 3.1415927f
#define CAM_HALF_PI 1.5707964f
#define CAM_BALL_FOV 0.87266463f // 50 degrees
#define CAM_TIME_FRAME 0x10000   // one frame of CamScript.motionTime
#define CAM_TIME_FRAME_SHIFT 16   // the frame number is the motionTime value shifted right this far
#define CAM_TIME_FRACTION_MASK 0xFFFF // the part of a motionTime value below one frame
// scripts[0] and scripts[1] are the two screen halves; scripts[2] and scripts[3] are never used.
#define CAM_SCRIPTS_IN_USE 2
// A scene's CAM_CMD_END jumps the cutscene to this many frames before its end: 0x5C for the
// championship, 8 for the rest.
#define CAM_END_SKIP_FRAMES_CHAMPIONSHIP 0x5C
#define CAM_END_SKIP_FRAMES 8
// Parent depth for camMotion_evalTrack, large enough to walk the whole parent chain.
#define CAM_EVAL_DEPTH_ALL 0xFF

// CamScript.updateState
typedef enum CAM_UPDATE_STATE {
    CAM_UPDATE_RUN_COMMANDS = 0,
    CAM_UPDATE_WAIT_RUNNING = 1
} CAM_UPDATE_STATE;

// CamTaskNode.state in loadFielderModelsTask
typedef enum FIELDER_MODEL_LOAD_STATE {
    FIELDER_MODEL_LOAD_START = 0,
    FIELDER_MODEL_LOAD_STEP = 1,
    FIELDER_MODEL_LOAD_DONE = 2
} FIELDER_MODEL_LOAD_STATE;

#define CAM_FILTER_LOOK_AT(target) \
    if (CTX->filterInd != 0) { \
        Vec _out; \
        Vec _prevOut; \
        Vec _in; \
        Vec _prevIn; \
        Vec _unused; \
        memcpy(&_unused, (target), sizeof(Vec)); \
        _prevOut.x = CTX->aimFilterPrevOut.x; \
        _prevOut.y = CTX->aimFilterPrevOut.y; \
        _prevOut.z = CTX->aimFilterPrevOut.z; \
        memcpy(&_in, (target), sizeof(Vec)); \
        _prevIn.x = CTX->aimFilterPrevIn.x; \
        _prevIn.y = CTX->aimFilterPrevIn.y; \
        _prevIn.z = CTX->aimFilterPrevIn.z; \
        _out = camFilterStep(_prevOut, _in, _prevIn, 0.01f, CTX->aimSpringStiffness, CTX->aimSpringDamping, CTX->aimSpringLength); \
        CTX->aimFilterPrevIn.x = (target)->x; \
        CTX->aimFilterPrevIn.y = (target)->y; \
        CTX->aimFilterPrevIn.z = (target)->z; \
        CTX->aimFilterPrevOut.x = _out.x; \
        CTX->aimFilterPrevOut.y = _out.y; \
        CTX->aimFilterPrevOut.z = _out.z; \
        (target)->x = _out.x; \
        (target)->y = _out.y; \
        (target)->z = _out.z; \
    }

#define CAM_INIT_POS_FILTER() \
    CTX->eyeFilterPrevIn.x = g_pCamera->eye.x; \
    CTX->eyeFilterPrevIn.y = g_pCamera->eye.y; \
    CTX->eyeFilterPrevIn.z = g_pCamera->eye.z; \
    CTX->eyeFilterPrevOut.x = 0.00001f + g_pCamera->eye.x; \
    CTX->eyeFilterPrevOut.y = 0.00001f + g_pCamera->eye.y; \
    CTX->eyeFilterPrevOut.z = 0.00001f + g_pCamera->eye.z

// Component c of the sample at t in segment i, times 6 (uniform cubic B-spline).
#define CAM_BSPLINE(c) \
    ((-1.0f * t3 + 3.0f * t2 - 3.0f * t + 1.0f) * spline->pts[i].v[c] + \
     (3.0f * t3 - 6.0f * t2 + 4.0f) * spline->pts[i + 1].v[c] + \
     (-3.0f * t3 + 3.0f * t2 + 3.0f * t + 1.0f) * spline->pts[i + 2].v[c] + t3 * spline->pts[i + 3].v[c])

// The same, times 2, on a Catmull-Rom spline.
#define CAM_CATMULL_ROM(c) \
    ((-1.0f * t3 + 2.0f * t2 - t) * spline->pts[i].v[c] + \
     (3.0f * t3 - 5.0f * t2 + 2.0f) * spline->pts[i + 1].v[c] + \
     (-3.0f * t3 + 4.0f * t2 + t) * spline->pts[i + 2].v[c] + (t3 - t2) * spline->pts[i + 3].v[c])

#define CAM_EVAL_VIEW_BODY(script, time, trackIdx, depth, outp) \
        memset(&ev, 0, sizeof(ev)); \
        ev.m[3][3] = 1.0f; \
        ev.m[2][2] = 1.0f; \
        ev.m[1][1] = 1.0f; \
        ev.m[0][0] = 1.0f; \
        ev._40 = 1.0f; \
        camMotion_evalTrack((script), (time), (trackIdx), (depth), &ev); \
        memcpy(&(outp)->pos, &ev.eye, sizeof(VecXYZ)); \
        memcpy(&(outp)->tgt, &ev.target, sizeof(VecXYZ)); \
        memcpy(&(outp)->scale, &ev.scale, sizeof(VecXYZ)); \
        (outp)->fov = ev.fov; \
        PSMTX44MultVec(ev.m, (Vec*)&camAxisY, (Vec*)&(outp)->axes[0]); \
        PSVECNormalize((Vec*)&(outp)->axes[0], (Vec*)&(outp)->axes[0]); \
        basisY = (outp)->axes[1]; \
        PSMTX44MultVec(ev.m, (Vec*)&camAxisZ, (Vec*)&basisY); \
        PSVECNormalize((Vec*)&basisY, (Vec*)&basisY); \
        basisZ = (outp)->axes[2]; \
        PSMTX44MultVec(ev.m, (Vec*)&camAxisNegZ, (Vec*)&basisZ); \
        PSVECNormalize((Vec*)&basisZ, (Vec*)&basisZ); \
        (outp)->yaw = ev.yaw; \
        (outp)->pitch = ev.pitch; \
        (outp)->type = ev.type

static inline void camEvalView(u8* script, u32 time, s16 trackIdx, u8 depth, CamView* out) {
    CamEval ev;
    VecXYZ basisY;
    VecXYZ basisZ;
    CAM_EVAL_VIEW_BODY(script, time, trackIdx, depth, out);
}

static inline void camSetView(void) {
    CamView view;
    u32 time = CTX->motionTime;
    u8* script = CTX->motion;
    camEvalView(script, time, 0, 0, &view);
    memcpy(&CTX->motionEye, &view.pos, sizeof(VecXYZ));
    CTX->fov = view.fov;
    CTX->motionYaw = view.yaw;
    CTX->motionPitch = view.pitch;
    CTX->motionTrackType = view.type;
    memcpy(&CTX->motionTarget, &view.tgt, sizeof(VecXYZ));
    g_pCamera->viewEye.x = view.pos.x;
    g_pCamera->viewEye.y = view.pos.y;
    g_pCamera->viewEye.z = view.pos.z;
    g_pCamera->viewYawRad = view.yaw;
    g_pCamera->viewPitchRad = view.pitch;
    g_pCamera->viewYaw = normalizeAngleToRange(radianAngleReduction(g_pCamera->viewYawRad));
    g_pCamera->viewYaw = normalizeAngleToRange(radianAngleReduction(g_pCamera->viewYawRad));
    g_pCamera->zoom = 1.0f;
}

#define CAM_LOAD_MOTION() \
    do { \
        CTX->numMotions = camMotionTable_count(g_pCamera->scripts[0].motionTable); \
        memcpy(CTX->motion, camMotionTable_getEntry(g_pCamera->scripts[0].motionTable, CTX->motionId), 0x8000); \
        camScript_resetMotion(); \
        camMotion_relocate(CTX->motion); \
        camSetView(); \
    } while (0)

// .text:0x00106E50 size:0x60
BOOL camScript_loadMotionFile(void) {
    if (g_DiskLoader.loadStatus.bytes[1] == 1) {
        g_Camera.scripts[0].motionTable = ARAMTransfer(cameraDataFileDescriptor, 0, 0, 0);
        return TRUE;
    }
    return FALSE;
}

// .text:0x00106DFC size:0x54
void camScript_allocMotionBuffers(void) {
    g_Camera.scripts[0].motion = _OSAllocFromHeap(4, 0x8000);
    g_Camera.scripts[1].motion = _OSAllocFromHeap(4, 0x8000);
}

// .text:0x00106BA0 size:0x25C mapped:0x80745C34
void camScript_initScripts(void) {
    int i;
    for (i = 0; i < CAM_SCRIPTS_IN_USE; i++) {
        g_Camera.scripts[i].numSplineKeys = 1;
        g_Camera.scripts[i].motionTime = 0;
        g_Camera.scripts[i].motionLength = 0;
        g_Camera.scripts[i].targetId = CAM_TARGET_NONE;
        g_Camera.scripts[i].runningInd = 0;
        g_Camera.scripts[i].motionLoopInd = 0;
        g_Camera.scripts[i]._09AF = 0;
        g_Camera.scripts[i]._09B0 = 0;
        g_Camera.scripts[i].sceneId = 0;
        g_Camera.scripts[i]._0928 = 0;
        g_Camera.scripts[i]._09B2 = 0;
        g_Camera.scripts[i].filterInd = 0;
        g_Camera.scripts[i]._09B3 = 0;
        g_Camera.scripts[i].followTargetInd = 0;
        g_Camera.scripts[i]._09B6 = 0;
        g_Camera.scripts[i].trackBoneInd = 0;
        g_Camera.scripts[i].aimFilterPrevOut.x = 0.0f;
        g_Camera.scripts[i].aimFilterPrevOut.y = 0.0f;
        g_Camera.scripts[i].aimFilterPrevOut.z = 0.0f;
        g_Camera.scripts[i].aimFilterPrevIn.x = 0.0f;
        g_Camera.scripts[i].aimFilterPrevIn.y = 0.0f;
        g_Camera.scripts[i].aimFilterPrevIn.z = 1.0f;
        g_Camera.scripts[i].lastTargetPos.x = 1.0f;
        g_Camera.scripts[i].lastTargetPos.y = 1.0f;
        g_Camera.scripts[i].lastTargetPos.z = 1.0f;
        g_Camera.scripts[i].eyeSpringStiffness = 7.0f;
        g_Camera.scripts[i].eyeSpringDamping = 2.0f;
        g_Camera.scripts[i].eyeSpringLength = 0.001f;
        g_Camera.scripts[i].aimSpringStiffness = 1.0f;
        g_Camera.scripts[i].aimSpringDamping = 2.0f;
        g_Camera.scripts[i].aimSpringLength = 0.001f;
        g_Camera.scripts[i]._094A = 0;
        memset(g_Camera.scripts[i].splineSegmentSteps, 0, sizeof(g_Camera.scripts[i].splineSegmentSteps));
        memcpy(&g_Camera.scripts[i].eyeFilterPrevOut, &g_pCamera->target, sizeof(VecXYZ));
    }
    g_pCamera->splitScreenStarted = 0;
    camSpline_resetBoth();
}

// .text:0x001069C0 size:0x1E0 mapped:0x80745A54
void camScript_resetMotion(void) {
    s32 i;
    CTX->numSplineKeys = 1;
    CTX->motionTime = 0;
    CTX->motionLength = 0;
    CTX->_0928 = 0;
    for (i = 0; i < 0x200; i++) {
        CTX->splineSegmentSteps[i] = 0;
    }
    camSpline_resetBoth();
}

// .text:0x001069B0 size:0x10 mapped:0x80745A44
u8* camMotionTable_getEntry(u32* table, int idx) {
    return (u8*)table + table[idx];
}

// .text:0x0010698C size:0x24 mapped:0x80745A20
int camMotionTable_count(u32* table) {
    int count = 0;
    while (*table != 0) {
        table++;
        count++;
    }
    return count;
}

static inline void camGetActorPosition(s32 slot, VecXYZ* pos) {
    memset(pos, 0, sizeof(VecXYZ));
    if (getCharacterPartPosition(slot, CTX->targetBone, pos) == 0) {
        memset(pos, 0, sizeof(VecXYZ));
        getCharacterPartPosition(slot, 4, pos);
    }
}

// BUG: copies the pointer and what follows it on the stack, not *out. bonePos follows it, and a pointer
// read as a float is nearly zero.
#ifdef __MWERKS__
#define SET_LAST_TARGET_POS() memcpy(&CTX->lastTargetPos, &out, sizeof(VecXYZ))
#else
#define SET_LAST_TARGET_POS() \
    (CTX->lastTargetPos.x = 0.0f, CTX->lastTargetPos.y = bonePos.x, CTX->lastTargetPos.z = bonePos.y)
#endif

// .text:0x00106270 size:0x71C mapped:0x80745304
void camScript_getTargetPosition(VecXYZ* out) {
    g_Stats_s* stats = &g_Stats;
    s16 targetId = CTX->targetId;
    VecXYZ bonePos UNSET({ 0 });
    InMemRunnerType* runner;

    if (targetId < CAM_TARGET_BATTER_RUNNER && targetId >= 0) {
        memcpy(out, &g_Fielders[targetId].pos, sizeof(VecXYZ));
        if (g_Fielders[targetId].rosterLocation != -1) {
            if (ANIM_OBJ(targetId) != NULL) {
#if VERSION >= VERSION_JP // the demos look at the fielder of a big catch as at any other
                if (stats->replayInd != 0 && stats->replayReason == REPLAY_REASON_BIG_CATCH) {
                    memset(out, 0, sizeof(VecXYZ));
                    getCharacterPartPosition(targetId, 4, out);
                }
#endif
                if (CTX->targetBone == -1) {
                    CTX->targetBone = cameraTargetBodyParts[g_Fielders[targetId].CharID];
                    CTX->boneSampleFrames = 0;
                }
                camGetActorPosition(targetId, &bonePos);
                if (CTX->trackBoneInd == 0) {
                    if (CTX->targetBone != CTX->prevTargetBone || CTX->prevTargetId != CTX->targetId || CTX->prevMotionId != CTX->motionId ||
                        CTX->targetCharId != g_Fielders[targetId].CharID) {
                        CTX->boneSampleFrames = 0;
                    }
                    if (CTX->boneSampleFrames < 1) {
                        memcpy(&CTX->heldBonePos, &bonePos, sizeof(VecXYZ));
                        CTX->boneSampleFrames++;
                    } else {
                        memcpy(&bonePos, &CTX->heldBonePos, sizeof(VecXYZ));
                        if (CTX->boneSampleFrames < DEMO_VALUE(1, 3)) {
                            CTX->boneSampleFrames++;
                        }
                    }
                } else {
                    memcpy(&CTX->heldBonePos, &bonePos, sizeof(VecXYZ));
                }
#if VERSION >= VERSION_JP // the same
                if (stats->replayInd != 0 && stats->replayReason == REPLAY_REASON_BIG_CATCH) {
                    out->y = -1.0f * out->y + g_Fielders[targetId].actionYOffset + camTargetOffsets[CTX->targetOffsetIdx].y;
                    out->x = out->x + camTargetOffsets[CTX->targetOffsetIdx].x;
                    out->z = out->z + camTargetOffsets[CTX->targetOffsetIdx].z;
                } else
#endif
                {
                    out->y = -1.0f * bonePos.y + g_Fielders[targetId].actionYOffset + camTargetOffsets[CTX->targetOffsetIdx].y;
                    out->x = bonePos.x + camTargetOffsets[CTX->targetOffsetIdx].x;
                    out->z = bonePos.z + camTargetOffsets[CTX->targetOffsetIdx].z;
                }
            }
        } else {
            SET_LAST_TARGET_POS();
        }
        CTX->targetCharId = g_Fielders[targetId].CharID;
    } else if (targetId < CAM_TARGET_BALL && targetId >= 0) {
        runner = &g_Runners[targetId - CAM_TARGET_BATTER_RUNNER];
        memcpy(out, &runner->position, sizeof(VecXYZ));
        if (runner->rosterID != -1) {
            if (ANIM_OBJ(targetId) != NULL) {
                if (CTX->targetBone == -1) {
                    CTX->targetBone = cameraTargetBodyParts[runner->charID];
                    CTX->boneSampleFrames = 0;
                }
                camGetActorPosition(targetId, &bonePos);
                bonePos.x = bonePos.x - runner->position.x;
                bonePos.y = bonePos.y - runner->position.y;
                bonePos.z = bonePos.z - runner->position.z;
                if (CTX->targetBone != CTX->prevTargetBone || CTX->prevTargetId != CTX->targetId || CTX->prevMotionId != CTX->motionId ||
                    CTX->targetCharId != runner->charID) {
                    CTX->boneSampleFrames = 0;
                }
                if (CTX->boneSampleFrames < 1) {
                    memcpy(&CTX->heldBonePos, &bonePos, sizeof(VecXYZ));
                    CTX->boneSampleFrames++;
                } else {
                    memcpy(&bonePos, &CTX->heldBonePos, sizeof(VecXYZ));
#if VERSION >= VERSION_JP // the demos only take one sample
                    if (CTX->boneSampleFrames < 3) {
                        CTX->boneSampleFrames++;
                    }
#endif
                }
                out->y = -1.0f * bonePos.y + out->y + camTargetOffsets[CTX->targetOffsetIdx].y;
                out->x = out->x + bonePos.x + camTargetOffsets[CTX->targetOffsetIdx].x;
                out->z = out->z + bonePos.z + camTargetOffsets[CTX->targetOffsetIdx].z;
            }
            CTX->targetCharId = runner->charID;
        }
        SET_LAST_TARGET_POS();
    } else if (targetId == CAM_TARGET_BALL) {
        memcpy(out, &g_Ball, sizeof(VecXYZ));
        memcpy(&CTX->lastTargetPos, &g_Ball, sizeof(VecXYZ));
    } else if (targetId == CAM_TARGET_NONE) {
        memcpy(out, out, sizeof(VecXYZ));
        memcpy(&CTX->lastTargetPos, out, sizeof(VecXYZ));
    } else if (targetId == CAM_TARGET_LAST_POSITION) {
        memcpy(out, &CTX->lastTargetPos, sizeof(VecXYZ));
    }
}

// .text:0x0010617C size:0xF4 mapped:0x80745210
BOOL camGetActorBonePosition(int idx, int bone, Vec* out) {
    AnimObject* actor = ANIM_OBJ(idx);
    Vec bonePos;
    if (actor == NULL) {
        return FALSE;
    }
    bone = actor->partBones[bone];
    if (bone == U16_MAX) {
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        return FALSE;
    }
    ACTGetBonePosition(getAnimObjectActor((CharacterModel*)actor)->actor, bone, &bonePos);
    out->x = bonePos.x;
    out->y = bonePos.y;
    out->z = bonePos.z;
    out->x = out->x + actor->pos.x;
    out->y = out->y + actor->pos.y;
    out->z = out->z + actor->pos.z;
    return TRUE;
}

// .text:0x001060D8 size:0xA4 mapped:0x8074516C
void camDebugPoints_clear(void) {
    VecXYZ* points = CTX->debugPoints;
    s32 i;
    camDebugPointCount = 0;
    for (i = 0; i < CAM_POINT_CAPACITY; i++) {
        points[i].x = points[i].y = points[i].z = CAM_POINT_UNUSED;
    }
}

// .text:0x00106014 size:0xC4 mapped:0x807450A8
void camDebugPoints_add(f32 x, f32 y, f32 z) {
    VecXYZ* points = CTX->debugPoints;
    if (camDebugPointCount == 0) {
        points[camDebugPointCount].x = x;
        points[camDebugPointCount].y = y;
        points[camDebugPointCount].z = z;
        camDebugPointCount++;
        return;
    }
    if (x == points[camDebugPointCount - 1].x) {
        return;
    }
    if (y == points[camDebugPointCount - 1].y) {
        return;
    }
    if (z == points[camDebugPointCount - 1].z) {
        return;
    }
    points[camDebugPointCount].x = x;
    points[camDebugPointCount].y = y;
    points[camDebugPointCount].z = z;
    if (camDebugPointCount >= CAM_POINT_CAPACITY) {
        return;
    }
    camDebugPointCount++;
}

// .text:0x00105E00 size:0x214 mapped:0x80744E94
void camDebug_drawRect(s16 x, s16 y, s16 w, s16 h) {
    Mtx44 proj;
    Mtx mtx;
    s16 right = x + w;
    s16 bottom = y + h;

    C_MTXOrtho(proj, 0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, 0.0f, -100.0f);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    PSMTXIdentity(mtx);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetCullMode(GX_CULL_NONE);
    GXSetColorUpdate(GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_S16, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGB, GX_RGBA8, 0);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition2u16(x, y);
    GXColor4u8(0, 255, 0, 200);
    GXPosition2u16(right, y);
    GXColor4u8(0, 255, 0, 200);
    GXPosition2u16(right, bottom);
    GXColor4u8(0, 255, 0, 200);
    GXPosition2u16(x, bottom);
    GXColor4u8(0, 255, 0, 200);
}

// .text:0x00105CDC size:0x124 mapped:0x80744D70
void camDebugPoints_draw(void) {
    VecXYZ* points = CTX->debugPoints;
    int i;
    for (i = 0; i < CAM_POINT_CAPACITY; i++) {
        VecXYZ* point = &points[i];
        if ((double)CAM_POINT_UNUSED != point->x && (double)CAM_POINT_UNUSED != point->y && (double)CAM_POINT_UNUSED != point->z) {
            int wholeX = (int)point->x;
            int wholeZ = (int)point->z;
            int screenX = wholeX * 320 + 320;
            int screenY = wholeZ * (GAME_SCREEN_HEIGHT / 2) + GAME_SCREEN_HEIGHT / 2;
            // No effect; breakpoint hooks.
            if (i == 0x87) {
                i = 0x87;
            }
            if (i == 5) {
                i = 5;
            }
            camDebug_drawRect(screenX / 50 + 150, -screenY / 50 + 400, 2, 2);
        }
    }
}

// .text:0x00105C84 size:0x58 mapped:0x80744D18
void camMotion_relocate(u8* data) {
    CamMotionHdr* motion = (CamMotionHdr*)data;
    u32* offsets = (u32*)motion->streams;
    s16 i;

    offsets[0] += (u32)motion;
    for (i = 0; i < motion->numTracks; i++) {
        offsets[i + 1] += (u32)motion;
    }
    CTX->motionLength = (u32)motion->length << CAM_TIME_FRAME_SHIFT;
}

typedef struct CamTimeKey {
    u16 frame;
    u16 value;
} CamTimeKey;

typedef struct CamTimeTable {
    u16 count;
    u16 _02;
    CamTimeKey entries[1];
} CamTimeTable;

// .text:0x00105C28 size:0x5C mapped:0x80744CBC
u32 camMotion_findTimeKey(u8* script, u32 time) {
    u16 frac;
    u32 found;
    u16 frame;
    u16 count;
    CamTimeKey* entry;
    CamTimeKey* last;
    CamTimeTable* table;

    table = (CamTimeTable*)((CamMotionHdr*)script)->streams[0];
    frame = time >> CAM_TIME_FRAME_SHIFT;
    frac = time & CAM_TIME_FRACTION_MASK;
    found = 0;
    count = table->count;
    entry = table->entries;
    do {
        last = entry;
        if (entry->frame == frame && frac == 0) {
            found = entry->value;
        }
        entry++;
        if (entry->frame > frame) {
            break;
        }
        count--;
    } while (count != 0);
    return found | ((u32)last->value << 16);
}

// .text:0x00105BD8 size:0x50 mapped:0x80744C6C
void camEval_reset(CamEval* eval) {
    memset(eval, 0, sizeof(CamEval));
    eval->m[3][3] = 1.0f;
    eval->m[2][2] = 1.0f;
    eval->m[1][1] = 1.0f;
    eval->m[0][0] = 1.0f;
    eval->_40 = 1.0f;
}

// .text:0x00105ACC size:0x10C mapped:0x80744B60
void camQuatToMtx(f32* quat, Mtx out) {
    f32 wx, wy, wz, xx, yy, yz, xy, xz, zz, x2, y2, z2;
#ifdef __MWERKS__
    Mtx m; // BUG: the code below writes a fourth row, past its end.
#else
    Mtx44 m;
#endif

    x2 = quat[0] + quat[0];
    y2 = quat[1] + quat[1];
    z2 = quat[2] + quat[2];
    xx = quat[0] * x2;
    xy = quat[0] * y2;
    xz = quat[0] * z2;
    yy = quat[1] * y2;
    yz = quat[1] * z2;
    zz = quat[2] * z2;
    wx = quat[3] * x2;
    wy = quat[3] * y2;
    wz = quat[3] * z2;

    m[0][0] = 1.0f - (yy + zz);
    m[1][0] = xy - wz;
    m[2][0] = xz + wy;
    m[3][0] = 0.0f;
    m[0][1] = xy + wz;
    m[1][1] = 1.0f - (xx + zz);
    m[2][1] = yz - wx;
    m[3][1] = 0.0f;
    m[0][2] = xz - wy;
    m[1][2] = yz + wx;
    m[2][2] = 1.0f - (xx + yy);
    m[3][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][3] = 1.0f;
    memcpy(out, m, sizeof(Mtx));
}

// .text:0x00105A10 size:0xBC mapped:0x80744AA4
void camVecLerp(Vec* out, Vec* to, Vec* from, f32 fraction) {
    Quaternion result;
    Quaternion toCopy;
    Quaternion fromCopy;
    memcpy(&toCopy, to, sizeof(VecXYZ));
    memcpy(&fromCopy, from, sizeof(VecXYZ));
    result.x = toCopy.x * fraction + fromCopy.x * (1.0f - fraction);
    result.y = toCopy.y * fraction + fromCopy.y * (1.0f - fraction);
    result.z = toCopy.z * fraction + fromCopy.z * (1.0f - fraction);
    memcpy(out, &result, sizeof(VecXYZ));
}

typedef struct CamChannel {
    /* 0x00 */ s16 parent;
    /* 0x02 */ u16 _02;
    /* 0x04 */ u16 count;
    /* 0x06 */ u8 type;
    /* 0x07 */ u8 flags;
    /* 0x08 */ s32 target;
    /* 0x0C */ u8 keys[1];
} CamChannel;

typedef struct CamTrackKey {
    /* 0x00 */ u16 frame;
    /* 0x02 */ u16 _02;
    /* 0x04 */ Vec position;
    union {
        struct {
            /* 0x10 */ Vec angles;
            /* 0x1C */ Vec scale;
            /* 0x28 */ f32 _28;
            /* 0x2C */ union {
                f32 fov; // CAM_TRACK_CAMERA: fov in radians, copied to view->fov
                f32 _2C; // CAM_TRACK_OBJECT: wrapped into -1 to 1 and copied to view->_44, which nothing reads
            };
            /* 0x30 */ f32 _30;
        } transform;
        struct {
            /* 0x10 */ f32 roll;
            /* 0x14 */ Vec scale;
            /* 0x20 */ f32 _20;
            /* 0x24 */ f32 fov; // CAM_TRACK_AIMED_CAMERA: fov in radians, copied to view->fov
            /* 0x28 */ f32 _28;
        } aim;
    } data;
} CamTrackKey;

typedef struct CamKeyVectors {
    u32 _00;
    Vec values[7];
} CamKeyVectors;

// The interpolation loop writes up to seven vectors. Child evaluation reuses the tail after 0x40.
enum { CAM_EVAL_CHILD_OFFSET = 0x40 };

typedef union CamEvalScratch {
    CamKeyVectors interp;
    struct {
        CamTrackKey key;
        u8 _34[CAM_EVAL_CHILD_OFFSET - sizeof(CamTrackKey)];
        CamEval child;
    } eval;
} CamEvalScratch;

// .text:0x001054D0 size:0x540 mapped:0x80744564
void camSpline_addMotionKey(CamMotionHdr* script, u32 time, s16 trackIdx) {
    u16 frac = time & CAM_TIME_FRACTION_MASK;
    CamChannel* track = (CamChannel*)script->streams[trackIdx + 1];
    u32 stride = camTrackKeySizes[track->type];
    u16 count = track->count;
    u8* keys = track->keys;
    u32 frame = time >> CAM_TIME_FRAME_SHIFT;
    CamTrackKey* key = (CamTrackKey*)(keys + (count - 1) * stride);
    u8 added = 0;

    if (count == 1) {
        CTX->splineSegmentSteps[CTX->numSplineKeys] = key->frame;
        added = 1;
    } else if (frame <= key->frame) {
        if (frame == key->frame) {
            CTX->splineSegmentSteps[CTX->numSplineKeys] = key->frame;
            added = 1;
        } else {
            u16 nextFrame;
            key = (CamTrackKey*)keys;
            keys += stride;
            while (((u32)(nextFrame = ((CamTrackKey*)keys)->frame) << CAM_TIME_FRAME_SHIFT) <= time) {
                key = (CamTrackKey*)keys;
                keys += stride;
            }
            if (key->frame == frame && frac == 0) {
                CTX->splineSegmentSteps[CTX->numSplineKeys] = nextFrame - key->frame;
                added = 1;
            }
        }
    }
    if (added) {
        switch (track->type) {
        case CAM_TRACK_OBJECT:
            if (CTX->numSplineKeys == 1) {
                memcpy(CTX->splineKeys[0].pos, &key->position, sizeof(Vec));
                CTX->splineKeys[0].pos[1] *= -1.0;
                CTX->splineKeys[0].yaw = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
                CTX->splineKeys[0].pitch = key->data.transform.angles.x - CAM_HALF_PI;
                CTX->splineSegmentSteps[0] = CTX->splineSegmentSteps[CTX->numSplineKeys];
            }
            memcpy(CTX->splineKeys[CTX->numSplineKeys].pos, &key->position, sizeof(Vec));
            CTX->splineKeys[CTX->numSplineKeys].pos[1] *= -1.0;
            CTX->splineKeys[CTX->numSplineKeys].yaw = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
            CTX->splineKeys[CTX->numSplineKeys].pitch = key->data.transform.angles.x - CAM_HALF_PI;
            CTX->splineKeys[CTX->numSplineKeys].frame = frame;
            break;
        case CAM_TRACK_CAMERA:
            if (CTX->numSplineKeys == 1) {
                memcpy(CTX->splineKeys[0].pos, &key->position, sizeof(Vec));
                CTX->splineKeys[0].pos[1] *= -1.0;
                CTX->splineKeys[0].yaw = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
                CTX->splineKeys[0].pitch = key->data.transform.angles.x - CAM_HALF_PI;
                CTX->splineSegmentSteps[0] = CTX->splineSegmentSteps[CTX->numSplineKeys];
            }
            memcpy(CTX->splineKeys[CTX->numSplineKeys].pos, &key->position, sizeof(Vec));
            CTX->splineKeys[CTX->numSplineKeys].pos[1] *= -1.0;
            CTX->splineKeys[CTX->numSplineKeys].yaw = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
            CTX->splineKeys[CTX->numSplineKeys].pitch = key->data.transform.angles.x - CAM_HALF_PI;
            CTX->splineKeys[CTX->numSplineKeys].frame = frame;
            break;
        case CAM_TRACK_AIMED_CAMERA:
            if (CTX->numSplineKeys == 1) {
                memcpy(CTX->splineKeys[0].pos, &key->position, sizeof(Vec));
                CTX->splineKeys[0].pos[1] *= -1.0;
                CTX->splineSegmentSteps[0] = CTX->splineSegmentSteps[CTX->numSplineKeys];
            }
            memcpy(CTX->splineKeys[CTX->numSplineKeys].pos, &key->position, sizeof(Vec));
            CTX->splineKeys[CTX->numSplineKeys].pos[1] *= -1.0;
            CTX->splineKeys[CTX->numSplineKeys].frame = frame;
            break;
        }
        if (CTX->numSplineKeys < 0x200) {
            CTX->numSplineKeys++;
        }
    }
}

// .text:0x001054CC size:0x4 mapped:0x80744560
void fn_3_1054CC(void) {
    return;
}

static inline void camChannelTranslation(Mtx44 trans, const CamTrackKey* key) {
    PSMTX44Identity(trans);
    trans[3][0] = key->position.x;
    trans[3][1] = -1.0f * key->position.y;
    trans[3][2] = key->position.z;
}

static inline void camChannelScale(Mtx44 scale, CamEval* view, const Vec* factors) {
    PSMTX44Identity(scale);
    scale[0][0] = factors->x;
    scale[1][1] = factors->y;
    scale[2][2] = factors->z;
    view->scale.x = factors->x;
    view->scale.y = factors->y;
    view->scale.z = factors->z;
}

static inline void camChannelPose(CamEval* view, const CamTrackKey* key) {
    view->eye.x = key->position.x;
    view->eye.y = -1.0f * key->position.y;
    view->eye.z = key->position.z;
    view->yaw = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
    view->pitch = key->data.transform.angles.x - CAM_HALF_PI;
}

static inline void camChannelRotation(Mtx44 rot, Mtx44 rotX, Mtx44 rotY, const Vec* angles) {
    PSMTX44Identity(rot);
    PSMTX44RotRad(rotX, 'X', angles->x);
    PSMTX44RotRad(rotY, 'Y', angles->y);
    PSMTX44Concat(rot, rotX, rot);
    PSMTX44Concat(rot, rotY, rot);
}

// .text:0x00104B3C size:0x990 mapped:0x80743BD0
void camMotion_evalTrack(u8* script, u32 time, s16 trackIdx, u8 depth, CamEval* view) {
    CamEvalScratch scratch;
    Mtx44 identity;
    Mtx44 trans;
    Mtx44 rot;
    Mtx44 scale;
    Mtx44 rollRot;
    Mtx44 rotX;
    Mtx44 rotY;
    Vec axes[3];
    Vec vec;
    Vec from;
    Vec to;
    Vec target;
    CamMotionHdr* motion = (CamMotionHdr*)script;
    CamChannel* track = (CamChannel*)motion->streams[trackIdx + 1];
    u8* keys = track->keys;
    CamTrackKey* key;
    CamTrackKey* next;
    u16 frame;
    u16 frac;
    s32 stride;
    u32 i;
    f32 fraction;
    f32 angle;

    if (track->parent >= 0 && depth != 0) {
        camMotion_evalTrack(script, time, track->parent, depth - 1, view);
    }
    frame = time >> CAM_TIME_FRAME_SHIFT;
    stride = camTrackKeySizes[track->type];
    frac = time;
    key = (CamTrackKey*)(keys + (track->count - 1) * stride);
    if (track->count != 1 && frame < key->frame) {
        key = (CamTrackKey*)keys;
        next = (CamTrackKey*)(keys + stride);
        while (((u32)next->frame << CAM_TIME_FRAME_SHIFT) <= time) {
            key = next;
            next = (CamTrackKey*)((u8*)next + stride);
        }
        if (key->frame != frame || frac != 0) {
            fraction = ((f32)(time - ((u32)key->frame << CAM_TIME_FRAME_SHIFT)) / 65536.0f) / (f32)(next->frame - key->frame);
            i = 0;
            do {
                camVecLerp(&scratch.interp.values[i], &((CamKeyVectors*)next)->values[i],
                           &((CamKeyVectors*)key)->values[i], fraction);
                i++;
            } while (i < camTrackKeyVecCounts[track->type]);
            key = &scratch.eval.key;
        }
    }
    PSMTX44Identity(identity);
    switch (track->type) {
    case CAM_TRACK_OBJECT:
        view->type = CAM_TRACK_OBJECT;
        camChannelTranslation(trans, key);
        camChannelPose(view, key);
        vec.x = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
        vec.y = key->data.transform.angles.x - CAM_HALF_PI;
        vec.z = key->data.transform.angles.z;
        camChannelRotation(rot, rotX, rotY, &vec);
        camChannelScale(scale, view, &key->data.transform.scale);
        if (track->flags & 1) {
            view->_40 *= key->data.transform._28;
        } else {
            view->_40 = key->data.transform._28;
        }
        view->_44 = key->data.transform._2C;
        if (view->_44 >= 0.0f) {
            while ((f32)fabs(view->_44) > 1.0f) {
                view->_44 -= 1.0f;
            }
        } else {
            while ((f32)fabs(view->_44) > 1.0f) {
                view->_44 += 1.0f;
            }
        }
        view->_48 = key->data.transform._30;
        if (view->_48 >= 0.0f) {
            while ((f32)fabs(view->_48) > 1.0f) {
                view->_48 -= 1.0f;
            }
        } else {
            while ((f32)fabs(view->_48) > 1.0f) {
                view->_48 += 1.0f;
            }
        }
        break;
    case CAM_TRACK_CAMERA:
        view->type = CAM_TRACK_CAMERA;
        camChannelTranslation(trans, key);
        camChannelPose(view, key);
        vec.x = key->data.transform.angles.x - CAM_HALF_PI;
        vec.y = -1.0f * key->data.transform.angles.y + CAM_HALF_PI;
        vec.z = key->data.transform.angles.z;
        camChannelRotation(rot, rotX, rotY, &vec);
        camChannelScale(scale, view, &key->data.transform.scale);
        view->fov = key->data.transform.fov;
        view->_50 = key->data.transform._30;
        view->_54 = key->data.transform._30;
        break;
    case CAM_TRACK_AIMED_CAMERA:
        view->type = CAM_TRACK_AIMED_CAMERA;
        camChannelTranslation(trans, key);
        vec.x = trans[3][0];
        vec.y = trans[3][1];
        vec.z = trans[3][2];
        PSMTX44Identity(rot);
        camEval_reset(&scratch.eval.child);
        camMotion_evalTrack(script, time, track->target, CAM_EVAL_DEPTH_ALL, (CamEval*)((u8*)&scratch + CAM_EVAL_CHILD_OFFSET));
        target.x = view->target.x = scratch.eval.child.eye.x;
        target.y = view->target.y = scratch.eval.child.eye.y;
        target.z = view->target.z = scratch.eval.child.eye.z;
        if (CTX->followTargetInd == 1) {
            PSVECSubtract(&vec, &target, &vec);
            camScript_getTargetPosition((VecXYZ*)&target);
            PSVECAdd(&target, &vec, &vec);
            memcpy(&view->eye, &vec, sizeof(Vec));
        } else {
            memcpy(&view->eye, &vec, sizeof(Vec));
        }
        PSVECSubtract((Vec*)&view->target, (Vec*)&view->eye, &vec);
        view->yaw = atan2(-vec.x, -vec.z);
        view->pitch = atan2(-vec.z, -vec.y);
        axes[1].x = rot[1][0];
        axes[1].y = rot[1][1];
        axes[1].z = rot[1][2];
        from.x = scratch.eval.child.m[3][0];
        from.y = scratch.eval.child.m[3][1];
        from.z = scratch.eval.child.m[3][2];
        to.x = trans[3][0];
        to.y = trans[3][1];
        to.z = trans[3][2];
        PSVECSubtract(&from, &to, &axes[1]);
        PSVECNormalize(&axes[1], &axes[1]);
        rot[1][0] = axes[1].x;
        rot[1][1] = axes[1].y;
        rot[1][2] = axes[1].z;
        if (rot[1][0] == 0.0f && rot[1][2] == 0.0f) {
            vec.y = 0.0f;
            vec.x = 0.0f;
            vec.z = 1.0f;
        } else {
            vec.z = 0.0f;
            vec.x = 0.0f;
            vec.y = -1.0f;
        }
        axes[0].x = rot[0][0];
        axes[0].y = rot[0][1];
        axes[0].z = rot[0][2];
        PSVECCrossProduct(&axes[1], &vec, &axes[0]);
        PSVECNormalize(&axes[0], &axes[0]);
        PSVECCrossProduct(&axes[0], &axes[1], &axes[2]);
        PSVECNormalize(&axes[2], &axes[2]);
        rot[0][0] = axes[0].x;
        rot[0][1] = axes[0].y;
        rot[0][2] = axes[0].z;
        rot[1][0] = axes[1].x;
        rot[1][1] = axes[1].y;
        rot[1][2] = axes[1].z;
        rot[2][0] = axes[2].x;
        rot[2][1] = axes[2].y;
        rot[2][2] = axes[2].z;
        angle = key->data.aim.roll;
        if (angle >= 0.0f) {
            while ((f32)fabs(angle) > CAM_PI) {
                angle -= (2.0f * CAM_PI);
            }
        } else {
            while ((f32)fabs(angle) > CAM_PI) {
                angle += (2.0f * CAM_PI);
            }
        }
        PSMTX44RotRad(rotY, 'Y', -angle);
        PSMTX44Concat(identity, rotY, rollRot);
        PSMTX44Concat(rot, rollRot, rot);
        camChannelScale(scale, view, &key->data.aim.scale);
        view->fov = key->data.aim.fov;
        view->_50 = key->data.aim._28;
        view->_54 = key->data.aim._28;
        break;
    }
    PSMTX44Concat(view->m, trans, view->m);
    PSMTX44Concat(view->m, rot, view->m);
    PSMTX44Concat(view->m, scale, view->m);
}

// .text:0x00104B20 size:0x1C mapped:0x80743BB4
void camView_getNegZAxis(Vec* out, CamView* view) {
    const volatile VecXYZ* axis = &view->axes[2];
    f32 z;
    f32 y;
    f32 x;

    x = axis->x;
    y = axis->y;
    z = axis->z;
    out->x = x;
    out->y = y;
    out->z = z;
}

// .text:0x00104AD4 size:0x4C mapped:0x80743B68
void camMtx_getYAxis(Vec* out, Mtx44 m) {
    PSMTX44MultVec(m, (Vec*)&camAxisY, out);
    PSVECNormalize(out, out);
}

// .text:0x00104A88 size:0x4C mapped:0x80743B1C
void camMtx_getZAxis(Vec* out, Mtx44 m) {
    PSMTX44MultVec(m, (Vec*)&camAxisZ, out);
    PSVECNormalize(out, out);
}

// .text:0x00104A3C size:0x4C mapped:0x80743AD0
void camMtx_getNegZAxis(Vec* out, Mtx44 m) {
    PSMTX44MultVec(m, (Vec*)&camAxisNegZ, out);
    PSVECNormalize(out, out);
}

// .text:0x001048E0 size:0x15C mapped:0x80743974
void camEvalViewAtTime(u8* script, u32 time, s16 trackIdx, u8 depth, CamView* out) {
    CamEval ev;
    VecXYZ basisY;
    VecXYZ basisZ;
    CAM_EVAL_VIEW_BODY(script, time, trackIdx, depth, out);
}

// .text:0x00104740 size:0x1A0 mapped:0x807437D4
void camScript_initFilters(void) {
    CamScript* script = CTX;
    if (script->motionTrackType == CAM_TRACK_AIMED_CAMERA) {
        script->aimFilterPrevIn.x = 0.00001f + g_pCamera->target.x;
        CTX->aimFilterPrevIn.y = 0.00001f + g_pCamera->target.y;
        CTX->aimFilterPrevIn.z = 0.00001f + g_pCamera->target.z;
        CTX->aimFilterPrevOut.x = 0.00002f + g_pCamera->target.x;
        CTX->aimFilterPrevOut.y = 0.00002f + g_pCamera->target.y;
        CTX->aimFilterPrevOut.z = 0.00002f + g_pCamera->target.z;
    } else {
        script->aimFilterPrevIn.x = 0.00001f + g_pCamera->viewYawRad;
        CTX->aimFilterPrevIn.y = 0.00001f + g_pCamera->viewPitchRad;
        CTX->aimFilterPrevIn.z = 0.0f;
        CTX->aimFilterPrevOut.x = 0.00001f + g_pCamera->viewYawRad;
        CTX->aimFilterPrevOut.y = 0.00001f + g_pCamera->viewPitchRad;
        CTX->aimFilterPrevOut.z = 0.0f;
    }
    CAM_INIT_POS_FILTER();
}

// .text:0x001045A8 size:0x198 mapped:0x8074363C
void camera_aimFromRadianAngles(void) {
    f32 sinPitch;
    f32 cosYaw;
    f32 yaw;
    f32 pitch;
    f32 radius;
    f32 sinYaw;
    f32 offsetX;
    f32 offsetY;
    f32 offsetZ;
    pitch = radianAngleReduction(g_pCamera->viewPitchRad);
    radius = 20.0f * COSF(pitch);
    sinPitch = SINF(pitch);
    yaw = radianAngleReduction(g_pCamera->viewYawRad);
    cosYaw = COSF(yaw);
    sinYaw = SINF(yaw);
    offsetX = cosYaw * radius;
    offsetY = 20.0f * sinPitch;
    offsetZ = sinYaw * radius;
    g_pCamera->viewEye.x = cosYaw * g_pCamera->moveForward + g_pCamera->viewEye.x;
    g_pCamera->viewEye.z = sinYaw * g_pCamera->moveForward + g_pCamera->viewEye.z;
    g_pCamera->viewEye.x = sinYaw * g_pCamera->moveSideways + g_pCamera->viewEye.x;
    g_pCamera->viewEye.z = g_pCamera->viewEye.z - cosYaw * g_pCamera->moveSideways;
    g_pCamera->target.x = offsetX + g_pCamera->viewEye.x;
    g_pCamera->target.y = offsetY + g_pCamera->viewEye.y;
    g_pCamera->target.z = offsetZ + g_pCamera->viewEye.z;
    g_pCamera->eye.x = g_pCamera->viewEye.x;
    g_pCamera->eye.y = g_pCamera->viewEye.y;
    g_pCamera->eye.z = g_pCamera->viewEye.z;
    g_pCamera->moveForward = 0.0f;
    g_pCamera->moveSideways = 0.0f;
}

// .text:0x00104338 size:0x270 mapped:0x807433CC
void camScript_loadMotionView(void) {
    camSetView();
}

// .text:0x001040D8 size:0x260 mapped:0x8074316C
void camFilterPosition(void) {
    Vec result;
    Vec prevOut;
    Vec in;
    Vec prevIn;
    Vec eye;

    if (CTX->filterInd != 0) {
        VEC_COPY(&eye, &g_pCamera->eye);
        VEC_COPY(&prevOut, &CTX->eyeFilterPrevOut);
        VEC_COPY(&in, &eye);
        VEC_COPY(&prevIn, &CTX->eyeFilterPrevIn);
        result = camFilterStep(prevOut, in, prevIn, 0.01f, CTX->eyeSpringStiffness,
                            CTX->eyeSpringDamping, CTX->eyeSpringLength);
        VEC_COPY(&g_pCamera->eye, &result);
        VEC_COPY(&CTX->eyeFilterPrevOut, &result);
        VEC_COPY(&CTX->eyeFilterPrevIn, &eye);
    }
}

// .text:0x00103E7C size:0x25C mapped:0x80742F10
void camFilterAngles(f32* angles) {
    if (CTX->filterInd != 0) {
        Vec out;
        Vec prevOut;
        Vec in;
        Vec prevIn;
        angles[0] = radianAngleReduction(angles[0]);
        angles[1] = radianAngleReduction(angles[1]);
        prevOut.x = CTX->aimFilterPrevOut.x;
        prevOut.y = CTX->aimFilterPrevOut.y;
        prevOut.z = CTX->aimFilterPrevOut.z;
        in.x = angles[0];
        in.y = angles[1];
        in.z = 0.0f;
        prevIn.x = CTX->aimFilterPrevIn.x;
        prevIn.y = CTX->aimFilterPrevIn.y;
        prevIn.z = CTX->aimFilterPrevIn.z;
        out = camFilterStep(prevOut, in, prevIn, 0.01f, CTX->aimSpringStiffness, CTX->aimSpringDamping, CTX->aimSpringLength);
        CTX->aimFilterPrevIn.x = angles[0];
        CTX->aimFilterPrevIn.y = angles[1];
        CTX->aimFilterPrevIn.z = 0.0f;
        CTX->aimFilterPrevOut.x = out.x;
        CTX->aimFilterPrevOut.y = out.y;
        CTX->aimFilterPrevOut.z = out.z;
        angles[0] = out.x;
        angles[1] = out.y;
    }
}

// .text:0x00103C30 size:0x24C mapped:0x80742CC4
void camFilterLookAt(VecXYZ* target) {
    CAM_FILTER_LOOK_AT(target);
}

static inline f32 camProjectionDepth(f32 cameraZ, f32 ballZ) {
    f32 dist = ballZ - cameraZ;
    if (dist < 0.0f) {
        dist = -ballZ - cameraZ;
    }
    return dist;
}

// The two functions below share these steps. The ball cam eye positions also repeat, but give other registers as inlines.
static inline void camResetEyeFilter(void) {
    VEC_COPY(&CTX->eyeFilterPrevIn, &g_pCamera->eye);
    CTX->eyeFilterPrevOut.x = 0.00001f + g_pCamera->eye.x;
    CTX->eyeFilterPrevOut.y = 0.00001f + g_pCamera->eye.y;
    CTX->eyeFilterPrevOut.z = 0.00001f + g_pCamera->eye.z;
}

static inline void camResetAimFilter(void) {
    CTX->aimFilterPrevIn.x = 0.00001f + g_pCamera->target.x;
    CTX->aimFilterPrevIn.y = 0.00001f + g_pCamera->target.y;
    CTX->aimFilterPrevIn.z = 0.00001f + g_pCamera->target.z;
    CTX->aimFilterPrevOut.x = 0.00002f + g_pCamera->target.x;
    CTX->aimFilterPrevOut.y = 0.00002f + g_pCamera->target.y;
    CTX->aimFilterPrevOut.z = 0.00002f + g_pCamera->target.z;
}

static inline void camClampTargetHeight(void) {
    if (g_pCamera->target.y < 0.1f) {
        g_pCamera->target.y = 0.1f;
    }
}

static inline void camClampEyeHeight(void) {
    if (g_pCamera->eye.y < 0.1f) {
        g_pCamera->eye.y = 0.1f;
    }
}

// Turns the eye around center.
static inline void camRotateEyeAround(Mtx rot, Vec* offset, const VecXYZ* center) {
    memcpy(offset, &g_pCamera->eye, sizeof(Vec));
    offset->x = g_pCamera->eye.x - center->x;
    offset->y = g_pCamera->eye.y - center->y;
    offset->z = g_pCamera->eye.z - center->z;
    PSMTXMultVec(rot, offset, offset);
    offset->x += center->x;
    offset->y += center->y;
    offset->z += center->z;
    memcpy(&g_pCamera->eye, offset, sizeof(Vec));
}

static inline void camGetBallCamTarget(VecXYZ* target) {
    switch (CTX->ballCamMode) {
    case CAM_BALL_MODE_LOOK_AHEAD:
        target->x = g_Ball.ballPosition.x + (g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x);
        target->y = g_Ball.ballPosition.y + (g_Ball.ballPosition.y - g_Ball.pastCoordinates[0].y);
        target->z = g_Ball.ballPosition.z + (g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z);
        break;
    case CAM_BALL_MODE_LOOK_AHEAD_LEVEL:
        target->x = g_Ball.ballPosition.x + (g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x);
        target->y = g_Ball.ballPosition.y;
        target->z = g_Ball.ballPosition.z + (g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z);
        break;
    case CAM_BALL_MODE_LOOK_BACK:
        VEC_COPY(target, &g_Ball.pastCoordinates[2]);
        break;
    case CAM_BALL_MODE_LOOK_BACK_LEVEL:
        target->x = g_Ball.pastCoordinates[2].x;
        target->y = g_Ball.pastCoordinates[1].y;
        target->z = g_Ball.pastCoordinates[2].z;
        break;
    case CAM_BALL_MODE_BEHIND:
    case CAM_BALL_MODE_BEHIND_LEVEL:
    case CAM_BALL_MODE_AHEAD:
    case CAM_BALL_MODE_AHEAD_LEVEL:
    case CAM_BALL_MODE_TURN_WITH_PATH:
        memcpy(target, &CTX->motionTarget, sizeof(Vec));
        camScript_getTargetPosition(target);
        break;
    }
}

// .text:0x00101CC4 size:0x1F6C mapped:0x80740D58
void camScript_snapView(void) {
    Mtx rot;
    VecXYZ target;
    Vec offset;
    f32 angles[2];
    Vec delta;
    f32 factor;
    f32 stepZ;
    f32 dist;
    f32 dx;
    f32 dz;
    f32 scale;
    s16 id = CTX->targetId;

    if (CTX->ballCamActive == 0) {
        switch (CTX->motionTrackType) {
        case CAM_TRACK_OBJECT:
        case CAM_TRACK_CAMERA:
            memcpy(&g_pCamera->eye, &g_pCamera->viewEye, sizeof(Vec));
            camClampEyeHeight();
            camResetEyeFilter();
            angles[0] = radianAngleReduction(g_pCamera->viewYawRad);
            angles[1] = radianAngleReduction(g_pCamera->viewPitchRad);
            CTX->aimFilterPrevIn.x = angles[0];
            CTX->aimFilterPrevIn.y = angles[1];
            CTX->aimFilterPrevIn.z = 0.0f;
            CTX->aimFilterPrevOut.x = 0.00001f + angles[0];
            CTX->aimFilterPrevOut.y = 0.00001f + angles[1];
            CTX->aimFilterPrevOut.z = 0.0f;
            camFilterAngles(angles);
            delta.x = 100.0f * cosf_kludge(angles[0]) * cosf_kludge(angles[1]);
            delta.y = 100.0f * sinf_kludge(angles[1]);
            delta.z = 100.0f * sinf_kludge(angles[0]) * cosf_kludge(angles[1]);
            g_pCamera->target.x = g_pCamera->viewEye.x + delta.x;
            g_pCamera->target.y = g_pCamera->viewEye.y + delta.y;
            g_pCamera->target.z = g_pCamera->viewEye.z + delta.z;
            camFilterPosition();
            camClampTargetHeight();
            break;
        case CAM_TRACK_AIMED_CAMERA:
            if (CTX->followHeadingInd == 0) {
                VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
                camClampEyeHeight();
                camResetEyeFilter();
                memcpy(&target, &CTX->motionTarget, sizeof(Vec));
                camScript_getTargetPosition(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camResetAimFilter();
                camFilterLookAt(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camFilterPosition();
                camClampTargetHeight();
            } else if (CTX->followHeadingInd == 1) {
                VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
                camClampEyeHeight();
                if (id < CAM_TARGET_BATTER_RUNNER && id >= 0) {
                    f32 heading = g_Fielders[id].desiredMovementDirection;
                    heading = CAM_HALF_PI + heading;
                    PSMTXRotRad(rot, 'Y', -radianAngleReduction(heading));
                    camRotateEyeAround(rot, &offset, &g_Fielders[id].pos);
                } else if (id < CAM_TARGET_BALL && id >= 0) {
                    PSMTXRotRad(rot, 'Y', radianAngleReduction(g_Runners[id - CAM_TARGET_BATTER_RUNNER].runningAngle));
                    camRotateEyeAround(rot, &offset, &g_Runners[id - CAM_TARGET_BATTER_RUNNER].position);
                } else if (id == CAM_TARGET_BALL) {
                    dz = g_Ball.pastCoordinates[0].z - g_Ball.ballPosition.z;
                    dx = g_Ball.pastCoordinates[0].x - g_Ball.ballPosition.x;
                    PSMTXRotRad(rot, 'Y', atan2(-dx, -dz));
                    camRotateEyeAround(rot, &offset, &g_Ball.ballPosition);
                }
                memcpy(&target, &CTX->motionTarget, sizeof(Vec));
                camScript_getTargetPosition(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camResetAimFilter();
                camFilterLookAt(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camFilterPosition();
                camClampTargetHeight();
            }
            break;
        }
    } else {
        switch (CTX->ballCamMode) {
        case CAM_BALL_MODE_LOOK_AHEAD:
        case CAM_BALL_MODE_LOOK_AHEAD_LEVEL:
            CTX->fov = CAM_BALL_FOV;
            VEC_COPY(&g_pCamera->eye, &g_Ball.ballPosition);
            break;
        case CAM_BALL_MODE_LOOK_BACK:
        case CAM_BALL_MODE_LOOK_BACK_LEVEL:
            CTX->fov = CAM_BALL_FOV;
            VEC_COPY(&g_pCamera->eye, &g_Ball.pastCoordinates[1]);
            break;
        case CAM_BALL_MODE_BEHIND: {
            f32 ballZ = g_Ball.ballPosition.z;

            delta.z = ballZ - g_pCamera->viewEye.z;
            if (delta.z < 0.0f) {
                delta.z = -ballZ - g_pCamera->viewEye.z;
            }
            stepZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            delta.x = g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x;
            delta.y = g_Ball.ballPosition.y - g_Ball.pastCoordinates[0].y;
            if (stepZ == 0.0f) {
                stepZ = 0.0001f;
            }
            factor = delta.z / stepZ;
            g_pCamera->eye.x = (g_Ball.ballPosition.x + delta.x) - delta.x * factor;
            g_pCamera->eye.y = (g_Ball.ballPosition.y + delta.y) - delta.y * factor;
            g_pCamera->eye.z = (g_Ball.ballPosition.z + stepZ) - stepZ * factor;
            break;
        }
        case CAM_BALL_MODE_AHEAD: {
            f32 motionX;
            f32 motionY;
            f32 motionZ;

            dist = camProjectionDepth(g_pCamera->viewEye.z, g_Ball.ballPosition.z);
            motionZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            motionX = g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x;
            motionY = g_Ball.ballPosition.y - g_Ball.pastCoordinates[0].y;
            if (motionZ == 0.0f) {
                motionZ = 0.0001f;
            }
            scale = dist / motionZ;
            g_pCamera->eye.x = motionX * scale + (g_Ball.ballPosition.x - motionX);
            g_pCamera->eye.y = motionY * scale + (g_Ball.ballPosition.y - motionY);
            g_pCamera->eye.z = motionZ * scale + (g_Ball.ballPosition.z - motionZ);
            break;
        }
        case CAM_BALL_MODE_BEHIND_LEVEL: {
            f32 depth;
            f32 ratio;
            f32 stepX;
            f32 hitX;
            f32 deltaZ;

            depth = g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            if (depth < 0.0f) {
                depth = -g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            }
            deltaZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            stepX = (hitX = g_Ball.ballPosition.x) - g_Ball.pastCoordinates[0].x;
            if (deltaZ == 0.0f) {
                deltaZ = 0.0001f;
            }
            ratio = depth / deltaZ;
            g_pCamera->eye.x = (hitX + stepX) - stepX * ratio;
            g_pCamera->eye.y = g_Ball.ballPosition.y;
            g_pCamera->eye.z = (g_Ball.ballPosition.z + deltaZ) - deltaZ * ratio;
            break;
        }
        case CAM_BALL_MODE_AHEAD_LEVEL: {
            f32 depth;
            f32 ratio;
            f32 stepX;
            f32 hitX;
            f32 deltaZ;

            depth = g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            if (depth < 0.0f) {
                depth = -g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            }
            deltaZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            stepX = (hitX = g_Ball.ballPosition.x) - g_Ball.pastCoordinates[0].x;
            if (deltaZ == 0.0f) {
                deltaZ = 0.0001f;
            }
            ratio = depth / deltaZ;
            g_pCamera->eye.x = stepX * ratio + (hitX - stepX);
            g_pCamera->eye.y = g_Ball.ballPosition.y;
            g_pCamera->eye.z = deltaZ * ratio + (g_Ball.ballPosition.z - deltaZ);
            break;
        }
        case CAM_BALL_MODE_TURN_WITH_PATH:
            VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
            dz = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            dx = g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x;
            PSMTXRotRad(rot, 'Y', -radianAngleReduction(CAM_HALF_PI + game_atan2(dx, dz)));
            camRotateEyeAround(rot, &offset, &g_Ball.ballPosition);
            break;
        }
        if (g_pCamera->eye.y < 1.0f) {
            g_pCamera->eye.y = 1.0f;
        }
        camResetEyeFilter();
        camGetBallCamTarget(&target);
        VEC_COPY(&g_pCamera->target, &target);
        camResetAimFilter();
        camFilterLookAt(&target);
        VEC_COPY(&g_pCamera->target, &target);
        camFilterPosition();
        camClampTargetHeight();
    }
}

// .text:0x001000D8 size:0x1BEC mapped:0x8073F16C
void camScript_updateView(void) {
    Mtx rot;
    VecXYZ target;
    Vec offset;
    f32 angles[2];
    Vec delta;
    f32 factor;
    f32 stepZ;
    f32 dist;
    f32 dx;
    f32 dz;
    f32 scale;
    s16 id = CTX->targetId;

    if (CTX->ballCamActive == 0) {
        switch (CTX->motionTrackType) {
        case CAM_TRACK_OBJECT:
        case CAM_TRACK_CAMERA:
            VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
            camClampEyeHeight();
            angles[0] = radianAngleReduction(g_pCamera->viewYawRad);
            angles[1] = radianAngleReduction(g_pCamera->viewPitchRad);
            camFilterAngles(angles);
            delta.x = 100.0f * cosf_kludge(angles[0]) * cosf_kludge(angles[1]);
            delta.y = 100.0f * sinf_kludge(angles[1]);
            delta.z = 100.0f * sinf_kludge(angles[0]) * cosf_kludge(angles[1]);
            g_pCamera->target.x = g_pCamera->viewEye.x + delta.x;
            g_pCamera->target.y = g_pCamera->viewEye.y + delta.y;
            g_pCamera->target.z = g_pCamera->viewEye.z + delta.z;
            camFilterPosition();
            break;
        case CAM_TRACK_AIMED_CAMERA:
#if VERSION >= VERSION_JP // the demos also smooth the first frames of a new target
            if (id < CAM_TARGET_BALL && id >= 0 && CTX->boneSampleFrames <= 2) {
                camScript_snapView();
            }
#endif
            if (CTX->followHeadingInd == 0) {
                VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
                camClampEyeHeight();
                memcpy(&target, &CTX->motionTarget, sizeof(Vec));
                camScript_getTargetPosition(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camFilterLookAt(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camFilterPosition();
            } else if (CTX->followHeadingInd == 1) {
                VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
                camClampEyeHeight();
                if (id < CAM_TARGET_BATTER_RUNNER && id >= 0) {
                    f32 heading = g_Fielders[id].desiredMovementDirection;
                    heading = CAM_HALF_PI + heading;
                    PSMTXRotRad(rot, 'Y', -radianAngleReduction(heading));
                    camRotateEyeAround(rot, &offset, &g_Fielders[id].pos);
                } else if (id < CAM_TARGET_BALL && id >= 0) {
                    PSMTXRotRad(rot, 'Y', radianAngleReduction(g_Runners[id - CAM_TARGET_BATTER_RUNNER].runningAngle));
                    camRotateEyeAround(rot, &offset, &g_Runners[id - CAM_TARGET_BATTER_RUNNER].position);
                } else if (id == CAM_TARGET_BALL) {
                    dz = g_Ball.pastCoordinates[0].z - g_Ball.ballPosition.z;
                    dx = g_Ball.pastCoordinates[0].x - g_Ball.ballPosition.x;
                    PSMTXRotRad(rot, 'Y', atan2(-dx, -dz));
                    camRotateEyeAround(rot, &offset, &g_Ball.ballPosition);
                }
                memcpy(&target, &CTX->motionTarget, sizeof(Vec));
                camScript_getTargetPosition(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camFilterLookAt(&target);
                VEC_COPY(&g_pCamera->target, &target);
                camFilterPosition();
            }
            camClampTargetHeight();
            break;
        }
    } else {
        switch (CTX->ballCamMode) {
        case CAM_BALL_MODE_LOOK_AHEAD:
        case CAM_BALL_MODE_LOOK_AHEAD_LEVEL:
            CTX->fov = CAM_BALL_FOV;
            VEC_COPY(&g_pCamera->eye, &g_Ball.ballPosition);
            break;
        case CAM_BALL_MODE_LOOK_BACK:
        case CAM_BALL_MODE_LOOK_BACK_LEVEL:
            CTX->fov = CAM_BALL_FOV;
            VEC_COPY(&g_pCamera->eye, &g_Ball.pastCoordinates[1]);
            break;
        case CAM_BALL_MODE_BEHIND: {
            f32 ballZ = g_Ball.ballPosition.z;

            delta.z = ballZ - g_pCamera->viewEye.z;
            if (delta.z < 0.0f) {
                delta.z = -ballZ - g_pCamera->viewEye.z;
            }
            stepZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            delta.x = g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x;
            delta.y = g_Ball.ballPosition.y - g_Ball.pastCoordinates[0].y;
            if (stepZ == 0.0f) {
                stepZ = 0.0001f;
            }
            factor = delta.z / stepZ;
            g_pCamera->eye.x = (g_Ball.ballPosition.x + delta.x) - delta.x * factor;
            g_pCamera->eye.y = (g_Ball.ballPosition.y + delta.y) - delta.y * factor;
            g_pCamera->eye.z = (g_Ball.ballPosition.z + stepZ) - stepZ * factor;
            break;
        }
        case CAM_BALL_MODE_AHEAD: {
            f32 motionX;
            f32 motionY;
            f32 motionZ;

            dist = camProjectionDepth(g_pCamera->viewEye.z, g_Ball.ballPosition.z);
            motionZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            motionX = g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x;
            motionY = g_Ball.ballPosition.y - g_Ball.pastCoordinates[0].y;
            if (motionZ == 0.0f) {
                motionZ = 0.0001f;
            }
            scale = dist / motionZ;
            g_pCamera->eye.x = motionX * scale + (g_Ball.ballPosition.x - motionX);
            g_pCamera->eye.y = motionY * scale + (g_Ball.ballPosition.y - motionY);
            g_pCamera->eye.z = motionZ * scale + (g_Ball.ballPosition.z - motionZ);
            break;
        }
        case CAM_BALL_MODE_BEHIND_LEVEL: {
            f32 depth;
            f32 ratio;
            f32 stepX;
            f32 hitX;
            f32 deltaZ;

            depth = g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            if (depth < 0.0f) {
                depth = -g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            }
            deltaZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            stepX = (hitX = g_Ball.ballPosition.x) - g_Ball.pastCoordinates[0].x;
            if (deltaZ == 0.0f) {
                deltaZ = 0.0001f;
            }
            ratio = depth / deltaZ;
            g_pCamera->eye.x = (hitX + stepX) - stepX * ratio;
            g_pCamera->eye.y = g_Ball.ballPosition.y;
            g_pCamera->eye.z = (g_Ball.ballPosition.z + deltaZ) - deltaZ * ratio;
            break;
        }
        case CAM_BALL_MODE_AHEAD_LEVEL: {
            f32 depth;
            f32 ratio;
            f32 stepX;
            f32 hitX;
            f32 deltaZ;

            depth = g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            if (depth < 0.0f) {
                depth = -g_Ball.ballPosition.z - g_pCamera->viewEye.z;
            }
            deltaZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            stepX = (hitX = g_Ball.ballPosition.x) - g_Ball.pastCoordinates[0].x;
            if (deltaZ == 0.0f) {
                deltaZ = 0.0001f;
            }
            ratio = depth / deltaZ;
            g_pCamera->eye.x = stepX * ratio + (hitX - stepX);
            g_pCamera->eye.y = g_Ball.ballPosition.y;
            g_pCamera->eye.z = deltaZ * ratio + (g_Ball.ballPosition.z - deltaZ);
            break;
        }
        case CAM_BALL_MODE_TURN_WITH_PATH:
            VEC_COPY(&g_pCamera->eye, &g_pCamera->viewEye);
            dz = g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z;
            dx = g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x;
            PSMTXRotRad(rot, 'Y', -radianAngleReduction(CAM_HALF_PI + game_atan2(dx, dz)));
            camRotateEyeAround(rot, &offset, &g_Ball.ballPosition);
            break;
        }
        if (g_pCamera->eye.y < 1.0f) {
            g_pCamera->eye.y = 1.0f;
        }
        camGetBallCamTarget(&target);
        VEC_COPY(&g_pCamera->target, &target);
        camFilterLookAt(&target);
        VEC_COPY(&g_pCamera->target, &target);
        camFilterPosition();
        camClampTargetHeight();
    }
}

// .text:0x0010007C size:0x5C mapped:0x8073F110
BOOL camScript_updateSimulationHold(void) {
    if (CTX->activeInd == 1) {
        if (CTX->holdSimulationFrames != 0) {
            g_System.animationsFrozen = 1;
            return FALSE;
        }
        g_System.animationsFrozen = 0;
        return TRUE;
    }
    return TRUE;
}

// .text:0x00100038 size:0x44 mapped:0x8073F0CC
void camScript_advanceTime(void) {
    if (CTX->motionTime > CTX->motionLength) {
        if (CTX->motionLoopInd == 0) {
            CTX->motionTime = CTX->motionLength;
        } else {
            CTX->motionTime = 0;
        }
    } else {
        CTX->motionTime += CAM_TIME_FRAME;
    }
}

// .text:0x00100018 size:0x20 mapped:0x8073F0AC
BOOL fn_3_100018(void) {
    return CTX->_09B6 == 1;
}

static inline AnimObject* camActorAt(int slot) {
    return ANIM_OBJ(slot);
}

#define CAM_FIND_CAPTAIN(value, idx, actor, match) \
    do { \
        value = 0; \
        for (idx = 0; idx < PLAYERS_PER_TEAM; idx++) { \
            actor = ANIM_OBJ(idx); \
            if (gameLogic->Team_CaptainRosterLoc[settings->humanTeamNumber] == actor->rosterLoc) { \
                value = (match); \
            } \
        } \
    } while (0)

// .text:0x000FDB30 size:0x24E8 mapped:0x8073CBC4
BOOL camScript_runCommands(void) {
    CamTaskNode* task = (CamTaskNode*)currentDrawingItem;
    CamScript* ctx = CTX;
    GameInitVariables* settings = &g_d_GameSettings;
    GameControlsStruct* gameLogic = &g_GameLogic;
    u8* anim = g_MatchHudState;
    int captain = g_Challenge.captain;
    int difficulty = g_Challenge.difficulty;
    int value;
    int idx;
    int i;
    AnimObject* captainActor;
    s32* table;

    g_pCamera->scripts[0].scriptFrame += 1;
    if (g_pCamera->scripts[0].scriptFrame == 10000) {
        g_pCamera->scripts[0].scriptFrame = 0;
    }

    if (ctx->waitFrames != 0) {
        ctx->waitFrames--;
        camScript_advanceTime();
        return FALSE;
    }
    if (ctx->holdSimulationFrames != 0) {
        ctx->holdSimulationFrames--;
        camScript_advanceTime();
        return FALSE;
    }

    while (TRUE) {
        switch (ctx->cmd[0]) {
        case CAM_CMD_BEGIN:
            idx = g_pCamera->viewport;
            g_pCamera->scripts[idx].motionTime = 0;
            g_pCamera->scripts[idx].motionLength = 0;
            g_pCamera->scripts[idx].targetId = CAM_TARGET_NONE;
            g_pCamera->scripts[idx].eyeSpringStiffness = 9.0f;
            g_pCamera->scripts[idx].eyeSpringDamping = 2.0f;
            g_pCamera->scripts[idx].eyeSpringLength = 0.001f;
            g_pCamera->scripts[idx].aimSpringStiffness = 9.0f;
            g_pCamera->scripts[idx].aimSpringDamping = 2.0f;
            g_pCamera->scripts[idx].aimSpringLength = 0.001f;
            g_pCamera->scripts[idx].randomRoll = RandomInt_Sim(0x10000);
            g_pCamera->scripts[idx].crossfadeActive = 0;
            g_pCamera->scripts[idx]._09B2 = 0;
            g_pCamera->scripts[idx].filterInd = 0;
            g_pCamera->scripts[idx]._09B3 = 0;
            g_pCamera->scripts[idx].followTargetInd = 0;
            g_pCamera->scripts[idx].followHeadingInd = 0;
            g_pCamera->scripts[idx].ballCamActive = 0;
            g_pCamera->scripts[idx].targetBone = -1;
            g_pCamera->scripts[idx].prevTargetBone = g_pCamera->scripts[idx].targetBone;
            g_pCamera->scripts[idx].targetOffsetIdx = 0;
            g_pCamera->scripts[idx].splitScreenInd = 0;
#if VERSION >= VERSION_JP // the demos leave it as the scene before did
            g_pCamera->scripts[idx].trackBoneInd = 0;
#endif
            g_pCamera->scripts[idx].finishedInd = 0;
            g_pCamera->scripts[0].scriptFrame = 0;
            ctx->cmd += 1;
            continue;
        case CAM_CMD_END:
            if (g_Stats.replayInd != 0) {
                g_Stats.replayPending = REPLAY_PENDING_END_FADE_OUT;
            } else if (g_pCutsceneState->kind == CUTSCENE_KIND_CHAMPIONSHIP) {
                int skipToFrame = g_pCutsceneState->endFrame - CAM_END_SKIP_FRAMES_CHAMPIONSHIP;
                if (g_pCutsceneState->frame < skipToFrame) {
                    g_pCutsceneState->frame = skipToFrame;
                }
            } else {
                int skipToFrame = g_pCutsceneState->endFrame - CAM_END_SKIP_FRAMES;
                if (g_pCutsceneState->frame < skipToFrame) {
                    g_pCutsceneState->frame = skipToFrame;
                }
            }
            g_pCamera->scripts[g_pCamera->viewport].splitScreenInd = 0;
            setScissorMode(SCISSOR_MODE_FULL);
            anim[0xAD] = 0;
            ctx->finishedInd = 1;
            return TRUE;
        case CAM_CMD_WAIT:
            camScript_advanceTime();
            ctx->waitFrames = ctx->cmd[1];
            ctx->cmd += 2;
            break;
        case CAM_CMD_WAIT_98:
            camScript_advanceTime();
            ctx->waitFrames = ctx->cmd[1];
            ctx->cmd += 2;
            break;
        case CAM_CMD_WAIT_MOTION_END:
            if (CTX->motionTime > CTX->motionLength) {
                ctx->cmd += 1;
                continue;
            }
            CTX->motionTime += CAM_TIME_FRAME;
            break;
        case CAM_CMD_SET_MOTION:
            CTX->motionId = ctx->cmd[1];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_MOTION_BY_BATTER_HAND:
            CTX->motionId = (g_Batter.batterHand == BATTING_HAND_LEFT) ? ctx->cmd[1] : ctx->cmd[2];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 3;
            continue;
        case CAM_CMD_SET_MOTION_BY_HIT_SIDE:
            CTX->motionId = (CTX->hitAngle > 1000) ? ctx->cmd[1] : ctx->cmd[2];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 3;
            continue;
        case CAM_CMD_SET_TARGET:
            CTX->followHeadingInd = 0;
            CTX->followTargetInd = 0;
            CTX->targetId = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_TARGET_FOLLOW:
            CTX->followHeadingInd = 0;
            CTX->followTargetInd = 1;
            CTX->targetId = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_TARGET_FOLLOW_HEADING:
            CTX->followHeadingInd = 1;
            CTX->followTargetInd = 1;
            CTX->targetId = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_TARGET_BATTER_RUNNER:
            CTX->followHeadingInd = 0;
            CTX->targetId = CAM_TARGET_BATTER_RUNNER;
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SET_TARGET_FIRST_CATCHER:
            CTX->followHeadingInd = 0;
            CTX->followTargetInd = 1;
            CTX->targetId = storedInningInfo.catches[0].fielderIndex;
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SET_MOTION_LOOP:
            CTX->motionLoopInd = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_09B2:
            CTX->_09B2 = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_FILTER:
            CTX->filterInd = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_09B3:
            CTX->_09B3 = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_FOLLOW_TARGET:
            CTX->followTargetInd = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_EYE_SPRING:
            CTX->eyeSpringStiffness = (f32)ctx->cmd[1] / 1000.0f;
            CTX->eyeSpringDamping = (f32)ctx->cmd[2] / 1000.0f;
            CTX->eyeSpringLength = (f32)ctx->cmd[3] / 1000.0f;
            ctx->cmd += 4;
            continue;
        case CAM_CMD_SET_AIM_SPRING:
            CTX->aimSpringStiffness = (f32)ctx->cmd[1] / 1000.0f;
            CTX->aimSpringDamping = (f32)ctx->cmd[2] / 1000.0f;
            CTX->aimSpringLength = (f32)ctx->cmd[3] / 1000.0f;
            ctx->cmd += 4;
            continue;
        case CAM_CMD_SET_RANDOM_MOTION:
            table = camMotionSets[ctx->cmd[1]];
            CTX->motionId = table[RandomInt_Sim(ctx->cmd[2])];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 3;
            continue;
        case CAM_CMD_SET_RANDOM_MOTION_BY_HIT_SIDE:
            if (CTX->hitAngle > 1000) {
                table = camMotionSets[ctx->cmd[1]];
            } else {
                table = camMotionSets[ctx->cmd[2]];
            }
            CTX->motionId = table[RandomInt_Sim(ctx->cmd[3])];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 4;
            continue;
        case CAM_CMD_SET_RANDOM_MOTION_BY_BATTER_HAND:
            if (g_Batter.batterHand == BATTING_HAND_LEFT) {
                table = camMotionSets[ctx->cmd[1]];
            } else {
                table = camMotionSets[ctx->cmd[2]];
            }
            CTX->motionId = table[RandomInt_Sim(ctx->cmd[3])];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 4;
            continue;
        case CAM_CMD_WAIT_PITCH_RELEASE:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter == CTX->pitchReleaseFrame + ctx->cmd[1]) {
                ctx->cmd += 2;
                continue;
            }
            break;
        case CAM_CMD_WAIT_SWING_START:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->swingStartFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_CONTACT:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->contactFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_PREDICTED_HIT:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->predictedHitFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_DEAD_BALL:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->deadBallFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_BALL_HELD:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->ballHeldFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_BODY_CHECK:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->bodyCheckFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_RUNNER_ADVANCE:
            camScript_advanceTime();
            // BUG: adds the offset to the flag instead of runnerAdvanceFrames. No script uses the command.
            if (g_Stats.playFrameCounter != CTX->runnerAdvancedInd[ctx->cmd[1]] + ctx->cmd[2]) {
                break;
            }
            ctx->cmd += 3;
            continue;
        case CAM_CMD_HOLD_SIMULATION:
            camScript_advanceTime();
            ctx->holdSimulationFrames = ctx->cmd[1];
            ctx->cmd += 2;
            break;
        case CAM_CMD_WAIT_SCORER_ON_THIRD: {
            CamScript* script;
            u8 runner;
            camScript_advanceTime();
            script = CTX;
            runner = script->lastRunnerScored;
            if (g_Stats.playFrameCounter == script->runnerOnThirdFrames[runner] + ctx->cmd[1]) {
                ctx->cmd += 2;
                continue;
            }
            if (runner != 3) {
                break;
            }
            ctx->cmd += 2;
            continue;
        }
        case CAM_CMD_SET_TARGET_SCORER:
            CTX->followHeadingInd = 0;
            CTX->followTargetInd = 0;
            // lastRunnerScored is a g_Runners slot. Slot 1 gives the runner from first; every other slot,
            // slot 3 (from third) included, gives the runner from second. So CAM_TARGET_RUNNER_FROM_THIRD
            // is never used here.
            if (CTX->lastRunnerScored == RUNNER_SLOT_FROM_FIRST) {
                CTX->targetId = CAM_TARGET_RUNNER_FROM_FIRST;
            } else {
                CTX->targetId = CAM_TARGET_RUNNER_FROM_SECOND;
            }
            ctx->cmd += 1;
            continue;
        case CAM_CMD_WAIT_RUNNER_SCORED:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->runnerScoredFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_SAC_FLY_ATTEMPT:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->sacFlyAttemptFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SKIP_28:
            ctx->cmd += 4;
            break;
        case CAM_CMD_GOTO_IF_SCORER_FROM_THIRD:
            if (CTX->lastRunnerScored == RUNNER_SLOT_FROM_THIRD) {
                ctx->cmd = camSceneScripts[ctx->cmd[1]];
            } else {
                ctx->cmd += 2;
            }
            continue;
        case CAM_CMD_GOTO_IF_BODY_CHECK:
            if (CTX->bodyCheckFrame != 0) {
                ctx->cmd = camSceneScripts[ctx->cmd[1]];
            } else {
                ctx->cmd += 2;
            }
            continue;
        case CAM_CMD_WAIT_STRIKEOUT:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->strikeoutFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_SCENE_LENGTH:
#if VERSION < VERSION_JP // the demos hold the last picture of the scene before, unless it fades
            if (CTX->crossfadeActive == 0 && CTX->holdPictureActive == 0) {
                CTX->holdPictureActive = 1;
                CTX->holdPictureFrames = 2;
                insertSceneTask(cutscene_holdPictureTask, 6);
            }
#endif
            g_pCamera->scripts[0].scriptFrame = 0;
            g_pCutsceneState->endFrame = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_ANIM_SETUP:
            animSetup_applyEntry(ctx->cmd[1], 0);
            ctx->cmd += 2;
            continue;
        case CAM_CMD_QUEUE_ANIM_SETUP:
            animSetup_applyEntry(ctx->cmd[1], 1);
            ctx->cmd += 2;
            continue;
        case CAM_CMD_ANIM_SETUP_BY_BATTER_HAND:
            if (g_Batter.batterHand == BATTING_HAND_LEFT) {
                animSetup_applyEntry(ctx->cmd[1], 0);
                ctx->cmd += 3;
            } else {
                animSetup_applyEntry(ctx->cmd[2], 0);
                ctx->cmd += 3;
            }
            continue;
        case CAM_CMD_WAIT_LAST_FRAME:
            camScript_advanceTime();
            if (g_pCutsceneState->endFrame - 1 != g_pCutsceneState->frame) {
                break;
            }
#if VERSION >= VERSION_JP // the demos hold the picture when the next scene sets its length
            if (g_pCamera->scripts[0].holdPictureActive == 0) {
                g_pCamera->scripts[0].holdPictureActive = 1;
                g_pCamera->scripts[0].holdPictureFrames = 2;
                insertSceneTask(cutscene_holdPictureTask, 6);
            }
#endif
            ctx->cmd += 1;
            continue;
        case CAM_CMD_REQUEST_REPLAY:
            stats_requestReplay();
            ctx->cmd += 1;
            continue;
        case CAM_CMD_REQUEST_REPLAY_2:
            stats_requestReplay2();
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SKIP_44:
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WALK_TO: {
            u8 idx;
            g_pCutsceneState->walkMode = CUTSCENE_WALK_MODE_TARGET_SPEED;
            value = ctx->cmd[1];
            idx = camWalkTargets[value].slot;
            g_pCutsceneState->walks[idx].doneInd = 0;
            g_pCutsceneState->walks[idx].activeInd = 1;
            g_pCutsceneState->walks[idx].speed = camWalkTargets[value].speed;
            memcpy(&g_pCutsceneState->walks[idx].pos, &camWalkTargets[value].pos, sizeof(VecXYZ));
            ctx->cmd += 2;
            continue;
        }
        case CAM_CMD_WALK_TO_AT_CHARACTER_SPEED: {
            CamWalkTarget* entry;
            AnimObject* actor;
            u8 idx;
            g_pCutsceneState->walkMode = CUTSCENE_WALK_MODE_CHARACTER_SPEED;
            entry = &camWalkTargets[ctx->cmd[1]];
            idx = entry->slot;
            actor = ANIM_OBJ(idx);
            g_pCutsceneState->walks[idx].doneInd = 0;
            g_pCutsceneState->walks[idx].activeInd = 1;
            g_pCutsceneState->walks[idx].speed = characterWalkSpeeds[actor->charId];
            memcpy(&g_pCutsceneState->walks[idx].pos, &entry->pos, sizeof(VecXYZ));
            ctx->cmd += 2;
            continue;
        }
        case CAM_CMD_WALK_TO_DURING_ANIM: {
            CamWalkTarget* entry;
            AnimObject* actor;
            u8 idx;
            f32 frames;
            g_pCutsceneState->walkMode = CUTSCENE_WALK_MODE_DURING_ANIM;
            entry = &camWalkTargets[ctx->cmd[1]];
            idx = entry->slot;
            actor = ANIM_OBJ(idx);
            if (actor != NULL) {
                g_pCutsceneState->walks[idx].doneInd = 0;
                g_pCutsceneState->walks[idx].activeInd = 1;
                memcpy(&g_pCutsceneState->walks[idx].pos, &entry->pos, sizeof(VecXYZ));
                g_pCutsceneState->walks[idx].dist =
                    0.3f + (f32)fabs(PSVECDistance((Vec*)&g_pCutsceneState->walks[idx].pos, (Vec*)&actor->pos));
                frames = actor->framesLeft / 2;
                if (frames == 0.0f) {
                    frames = 1.0f;
                }
                g_pCutsceneState->walks[idx].speed = g_pCutsceneState->walks[idx].dist / frames;
                g_pCutsceneState->walks[idx].walkFrames = frames;
                g_pCutsceneState->walks[idx].stopFrames = characterWalkStopFrames[actor->charId];
            }
            ctx->cmd += 2;
            continue;
        }
        case CAM_CMD_GOTO:
            ctx->cmd = camSceneScripts[ctx->cmd[1]];
            continue;
        case CAM_CMD_ROLL_RANDOM:
            CTX->randomRoll = RandomInt_Sim(0x10000);
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SET_MOTION_ROLLED:
            value = CTX->randomRoll % ctx->cmd[2];
            CTX->motionId = camMotionSets[ctx->cmd[1] + value][ctx->cmd[3]];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 4;
            continue;
        case CAM_CMD_CROSSFADE:
            if (FADE_CAMERA_SCRIPT->crossfadeActive == 0) {
                FADE_CAMERA_SCRIPT->crossfadeActive = 1;
                FADE_CAMERA_SCRIPT->crossfadeFrames = ctx->cmd[1];
                insertSceneTask(cutscene_crossfadeTask, 6);
            }
            ctx->cmd += 2;
            continue;
#if VERSION >= VERSION_JP // the demos do not have this command
        case CAM_CMD_HOLD_PICTURE:
            if (g_pCamera->scripts[0].holdPictureActive == 0) {
                g_pCamera->scripts[0].holdPictureActive = 1;
                g_pCamera->scripts[0].holdPictureFrames = ctx->cmd[1];
                insertSceneTask(cutscene_holdPictureTask, 6);
            }
            ctx->cmd += 2;
            continue;
#endif
        case CAM_CMD_SET_MOTION_ROLLED_BY_BATTER_HAND: {
            int firstSet;
            if (g_Batter.batterHand == BATTING_HAND_LEFT) {
                firstSet = ctx->cmd[1];
            } else {
                firstSet = ctx->cmd[2];
            }
            CTX->motionId = camMotionSets[firstSet + CTX->randomRoll % ctx->cmd[3]][ctx->cmd[4]];
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 5;
            continue;
        }
        case CAM_CMD_WAIT_ANIM_END:
            camScript_advanceTime();
            if (CTX->motionTime > 3 * CAM_TIME_FRAME && isActorAnimFinished(ctx->cmd[1]) != 0) {
                ctx->cmd += 2;
                continue;
            }
            break;
        case CAM_CMD_WAIT_CAPTAIN_ANIM_END:
            camScript_advanceTime();
            if (CTX->motionTime > 3 * CAM_TIME_FRAME && isCaptainFielderAnimFinished(ctx->cmd[1]) != 0) {
                ctx->cmd += 2;
                continue;
            }
            break;
        case CAM_CMD_SHOW_SLOT:
            cutscene_setActorDisplayState(ctx->cmd[1], ctx->cmd[2]);
            ctx->cmd += 3;
            continue;
        case CAM_CMD_BALL_CAM_LOOK_AHEAD:
        case CAM_CMD_BALL_CAM_LOOK_AHEAD_LEVEL:
        case CAM_CMD_BALL_CAM_LOOK_BACK:
        case CAM_CMD_BALL_CAM_LOOK_BACK_LEVEL:
            CTX->ballCamActive = ctx->cmd[1];
            CTX->targetId = CAM_TARGET_BALL;
            CTX->filterInd = 0;
            switch (ctx->cmd[0]) {
            case CAM_CMD_BALL_CAM_LOOK_AHEAD:
                CTX->ballCamMode = CAM_BALL_MODE_LOOK_AHEAD;
                break;
            case CAM_CMD_BALL_CAM_LOOK_AHEAD_LEVEL:
                CTX->ballCamMode = CAM_BALL_MODE_LOOK_AHEAD_LEVEL;
                break;
            case CAM_CMD_BALL_CAM_LOOK_BACK:
                CTX->ballCamMode = CAM_BALL_MODE_LOOK_BACK;
                break;
            case CAM_CMD_BALL_CAM_LOOK_BACK_LEVEL:
                CTX->ballCamMode = CAM_BALL_MODE_LOOK_BACK_LEVEL;
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_BALL_CAM_BEHIND:
        case CAM_CMD_BALL_CAM_BEHIND_LEVEL:
        case CAM_CMD_BALL_CAM_AHEAD:
        case CAM_CMD_BALL_CAM_AHEAD_LEVEL:
        case CAM_CMD_BALL_CAM_TURN_WITH_PATH:
            CTX->followHeadingInd = 0;
            CTX->followTargetInd = 1;
            CTX->targetId = CAM_TARGET_BALL;
            CTX->ballCamActive = ctx->cmd[1];
            CTX->targetId = CAM_TARGET_BALL;
            switch (ctx->cmd[0]) {
            case CAM_CMD_BALL_CAM_BEHIND:
                CTX->ballCamMode = CAM_BALL_MODE_BEHIND;
                break;
            case CAM_CMD_BALL_CAM_BEHIND_LEVEL:
                CTX->ballCamMode = CAM_BALL_MODE_BEHIND_LEVEL;
                break;
            case CAM_CMD_BALL_CAM_AHEAD:
                CTX->ballCamMode = CAM_BALL_MODE_AHEAD;
                break;
            case CAM_CMD_BALL_CAM_AHEAD_LEVEL:
                CTX->ballCamMode = CAM_BALL_MODE_AHEAD_LEVEL;
                break;
            case CAM_CMD_BALL_CAM_TURN_WITH_PATH:
                CTX->ballCamMode = CAM_BALL_MODE_TURN_WITH_PATH;
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_WAIT_BIG_PLAY:
            camScript_advanceTime();
            if (g_Stats.playFrameCounter != CTX->bigPlayFrame + ctx->cmd[1]) {
                break;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_TARGET_DEFAULT_BONE: {
            int target = CTX->targetId;
            if (target < CAM_TARGET_BATTER_RUNNER && target >= 0) {
                CTX->targetBone = cameraTargetBodyParts[g_Fielders[target].CharID];
            } else if (target < CAM_TARGET_BALL && target >= 0) {
                CTX->targetBone = cameraTargetBodyParts[g_Runners[target - CAM_TARGET_BATTER_RUNNER].charID];
            }
            ctx->cmd += 2;
            continue;
        }
        case CAM_CMD_SET_TARGET_BONE_FROM_FIELDER:
            CTX->targetBone = cameraTargetBodyParts[g_Fielders[ctx->cmd[1]].CharID];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_SPLIT_SCREEN:
            CTX->splitScreenInd = ctx->cmd[1];
            if (CTX->splitScreenInd == 1) {
                setScissorMode(SCISSOR_MODE_SPLIT);
                anim[0xAD] = 1;
            } else {
                setScissorMode(SCISSOR_MODE_FULL);
                anim[0xAD] = 0;
            }
            ctx->cmd += 2;
            continue;
        case CAM_CMD_START_SPLIT_SCREEN:
        case CAM_CMD_START_SPLIT_SCREEN_BY_BATTER_HAND: {
            int scene;
            int secondScene;
            CTX->splitScreenInd = 1;
            if (ctx->cmd[2] >= 0) {
                setScissorMode(SCISSOR_MODE_SPLIT);
                anim[0xAD] = 1;
            } else {
                setScissorMode(SCISSOR_MODE_FULL);
                anim[0xAD] = 0;
            }
            if (ctx->cmd[0] == CAM_CMD_START_SPLIT_SCREEN) {
                scene = ctx->cmd[1];
                secondScene = ctx->cmd[2];
            } else if (g_Batter.batterHand == BATTING_HAND_LEFT) {
                scene = ctx->cmd[1];
                secondScene = ctx->cmd[2];
            } else {
                scene = ctx->cmd[3];
                secondScene = ctx->cmd[4];
            }
            g_pCamera->scripts[1].activeInd = 1;
            g_pCamera->scripts[1].useScriptFov = 1;
            g_pCamera->scripts[1]._09AF = 1;
            g_pCamera->scripts[1]._09B0 = 1;
            g_pCamera->scripts[1].finishedInd = 0;
            g_pCamera->scripts[1].waitFrames = 0;
            g_pCamera->scripts[1].holdSimulationFrames = 0;
            g_pCamera->scripts[1].sceneId = secondScene;
            g_pCamera->scripts[1].runningInd = 1;
            g_pCamera->scripts[1].motionTime = 0;
            g_pCamera->scripts[1].updateState = CAM_UPDATE_RUN_COMMANDS;
            g_pCamera->scripts[1].cmd = camSceneScripts[secondScene];
            g_pCamera->scripts[0].cmd = camSceneScripts[scene];
            g_pCamera->splitScreenStarted = 1;
            break;
        }
        case CAM_CMD_LOOP_START:
            ctx->loopCount = ctx->cmd[1];
            ctx->loopsDone = 0;
            ctx->loopStart = ctx->cmd + 2;
            ctx->cmd += 2;
            continue;
        case CAM_CMD_LOOP_END:
            if (ctx->loopCount == -1) {
                ctx->cmd = ctx->loopStart;
                continue;
            }
            if (ctx->loopsDone == ctx->loopCount) {
                ctx->cmd += 1;
                continue;
            }
            ctx->loopsDone++;
            ctx->cmd = ctx->loopStart;
            continue;
        case CAM_CMD_WAIT_WALK_END:
            camScript_advanceTime();
            idx = ctx->cmd[1];
            if (ANIM_OBJ(idx) == NULL) {
                ctx->cmd += 2;
                continue;
            }
            if (g_pCutsceneState->walks[idx].doneInd != 1) {
                break;
            }
            g_pCutsceneState->walkMode = CUTSCENE_WALK_MODE_NONE;
            ctx->cmd += 2;
            continue;
        case CAM_CMD_GOTO_IF_LANDING_ZONE_BELOW_2:
            if (g_Ball.landingSpotZoneAwayFromHome <= BALL_ZONE_IF_DIRT) {
                ctx->cmd = camSceneScripts[ctx->cmd[1]];
            } else {
                ctx->cmd += 2;
            }
            continue;
        case CAM_CMD_ANIM_SETUP_BY_CAPTAIN:
            if (gameLogic->Team_CaptainRosterLoc[settings->humanTeamNumber] ==
                camActorAt(animSetupEntries[ctx->cmd[1]].slot)->rosterLoc) {
                animSetup_applyEntry(ctx->cmd[1], 0);
                ctx->cmd += 3;
            } else {
                animSetup_applyEntry(ctx->cmd[2], 0);
                ctx->cmd += 3;
            }
            continue;
        case CAM_CMD_SET_TARGET_CAPTAIN:
            CAM_FIND_CAPTAIN(value, idx, captainActor, idx);
            CTX->followHeadingInd = 0;
            CTX->followTargetInd = 0;
            CTX->targetId = value;
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SKIP_74:
            ctx->cmd += 1;
            continue;
        case CAM_CMD_FIELDER_ANIM_SETUP:
            animSetup_applyFielderEntry(ctx->cmd[1]);
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_TRACK_BONE:
            CTX->trackBoneInd = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_START_SCREEN_PARTICLES:
            screenParticles_startFromScript();
            ctx->cmd += 1;
            continue;
        case CAM_CMD_STOP_SCREEN_PARTICLES:
            screenParticles_stop();
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SET_MOTION_HOME_RUN_BY_BATTER:
        case CAM_CMD_SET_MOTION_SINGLE_BY_BATTER:
        case CAM_CMD_SET_MOTION_DOUBLE_BY_BATTER:
        case CAM_CMD_SET_MOTION_TRIPLE_BY_BATTER: {
            InMemRunnerType* batter = &g_Runners[0];
            switch (ctx->cmd[0]) {
            case CAM_CMD_SET_MOTION_HOME_RUN_BY_BATTER:
                CTX->motionId = homeRunCameraMotionIDs[batter->charID];
                break;
            case CAM_CMD_SET_MOTION_SINGLE_BY_BATTER:
                CTX->motionId = singleCameraMotionIDs[batter->charID];
                break;
            case CAM_CMD_SET_MOTION_DOUBLE_BY_BATTER:
                CTX->motionId = doubleCameraMotionIDs[batter->charID];
                break;
            case CAM_CMD_SET_MOTION_TRIPLE_BY_BATTER:
                CTX->motionId = tripleCameraMotionIDs[batter->charID];
                break;
            default:
                CTX->motionId = 0;
                break;
            }
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 1;
            continue;
        }
        case CAM_CMD_SET_MOTION_BY_CAPTAIN:
        case CAM_CMD_SET_MOTION_BY_CAPTAIN_2:
            CAM_FIND_CAPTAIN(value, idx, captainActor, captainActor->charId);
            switch (value) {
            case CHAR_ID_MARIO:
                idx = 0;
                break;
            case CHAR_ID_PEACH:
                idx = 1;
                break;
            case CHAR_ID_WARIO:
                idx = 2;
                break;
            case CHAR_ID_DK:
                idx = 3;
                break;
            case CHAR_ID_YOSHI:
                idx = 4;
                break;
            case CHAR_ID_BOWSER:
                idx = 5;
                break;
            default:
                idx = 0;
                break;
            }
            if (ctx->cmd[0] == CAM_CMD_SET_MOTION_BY_CAPTAIN) {
                CTX->motionId = captainCameraMotionIDs[idx];
            } else {
                CTX->motionId = championshipCameraMotionIDs[idx];
            }
            CTX->motionTime = 0;
            camScript_startMotion();
            ctx->cmd += 1;
            continue;
        case CAM_CMD_GIVE_CAPTAIN_CUP:
            CAM_FIND_CAPTAIN(value, idx, captainActor, idx);
            attachPropToBone36(value, difficulty);
            ctx->cmd += 1;
            continue;
        case CAM_CMD_TAKE_CAPTAIN_CUP:
            CAM_FIND_CAPTAIN(value, idx, captainActor, idx);
            attachPropToBone36(value, 4);
            ctx->cmd += 1;
            continue;
        case CAM_CMD_ASSIGN_NON_CAPTAIN_SLOTS:
            assignFielderRosterSlotsSkippingCaptain();
            ctx->cmd += 1;
            continue;
        case CAM_CMD_LOAD_FIELDER_MODELS: {
            CamTaskNode* created = (CamTaskNode*)insertSceneTask(loadFielderModelsTask, 4);
            task->modelsLoadedInd = 0;
            created->state = 0;
            created->slot = 0;
            ctx->cmd += 1;
            continue;
        }
        case CAM_CMD_WAIT_FIELDER_MODELS:
            if (task->modelsLoadedInd == 1) {
                ctx->cmd += 1;
            }
            break;
        case CAM_CMD_FADE_IN:
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            ctx->cmd += 1;
            continue;
        case CAM_CMD_SKIP_94:
            ctx->cmd += 1;
            continue;
        case CAM_CMD_FADE_OUT:
            camScript_advanceTime();
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            ctx->cmd += 1;
            continue;
        case CAM_CMD_WAIT_SCREEN_COVERED:
            if (sceneTransition.covered != 0) {
                ctx->cmd += 1;
            }
            break;
        case CAM_CMD_SHOW_FIELDERS:
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                cutscene_setActorDisplayState(i, ctx->cmd[1]);
            }
            ctx->cmd += 2;
            break;
        case CAM_CMD_WAIT_SCRIPT_FRAME:
            camScript_advanceTime();
            if (ctx->cmd[1] > g_pCamera->scripts[0].scriptFrame) {
                break;
            }
            ctx->cmd += 2;
            continue;
#if VERSION >= VERSION_JP // the demos do not have these three commands
        case CAM_CMD_WAIT_CHAMPIONSHIP_POSE:
            camScript_advanceTime();
            g_pCutsceneState->championshipPoseFrame += 1;
            if ((f32)g_pCutsceneState->championshipPoseFrame >= 2.0f * championshipPoseFrames[captain]) {
                ctx->cmd += 1;
                continue;
            }
            break;
        case CAM_CMD_SET_CHAMPIONSHIP_SKIP:
            g_pCutsceneState->skipAllowedInd = ctx->cmd[1];
            ctx->cmd += 2;
            continue;
        case CAM_CMD_SET_STADIUM_LIGHTS:
            setLightsForStadium(ctx->cmd[1]);
            ctx->cmd += 2;
            continue;
#endif
        default:
            break;
        }
        return FALSE;
    }
}

#undef CAM_FIND_CAPTAIN

// .text:0x000FDA1C size:0x114 mapped:0x8073CAB0
void loadFielderModelsTask(void) {
    CamTaskNode* task = (CamTaskNode*)currentDrawingItem;
    switch (task->state) {
    case FIELDER_MODEL_LOAD_START:
        task->state = FIELDER_MODEL_LOAD_STEP;
        break;
    case FIELDER_MODEL_LOAD_STEP: {
        u16 i = task->slot;
        AnimObject* actor = ANIM_OBJ(i);
#if VERSION >= VERSION_JP // the demos also load the captain's model again
        InMemFielder* fielder = &g_Fielders[i];
        if (fielder->rosterLocSkippingCap == 0) {
            if (i < PLAYERS_PER_TEAM) {
                task->slot = i + 1;
                task->state = FIELDER_MODEL_LOAD_START;
            } else {
                task->state = FIELDER_MODEL_LOAD_DONE;
            }
        } else if (actor == NULL || (u8)LoadModel(actor) != 0) {
#else
        if ((u8)LoadModel(actor) != 0) {
#endif
            if (task->slot < PLAYERS_PER_TEAM) {
                task->slot = task->slot + 1;
                task->state = FIELDER_MODEL_LOAD_START;
            } else {
                task->state = FIELDER_MODEL_LOAD_DONE;
            }
        }
        break;
    }
    case FIELDER_MODEL_LOAD_DONE:
        task->parent->modelsLoadedInd = 1;
        removeCurrentDrawingItem();
        task->state = FIELDER_MODEL_LOAD_START;
        break;
    }
}

// .text:0x000FD9FC size:0x20 mapped:0x8073CA90
BOOL camScript_isFinished(void) {
    return CTX->finishedInd == 1;
}

// .text:0x000FD670 size:0x38C mapped:0x8073C704
void camScript_update(void) {
    if (g_GameLogic.framesOfExitingToMenu == 0) {
        camSetView();
        camScript_updateView();
        CTX->prevTargetBone = CTX->targetBone;
        CTX->prevTargetId = CTX->targetId;
        CTX->prevMotionId = CTX->motionId;
        switch (CTX->updateState) {
        case CAM_UPDATE_RUN_COMMANDS:
            if (CTX->runningInd != 0) {
                if (camScript_runCommands() != 0) {
                    CTX->runningInd = 0;
                    CTX->_09AF = 0;
                    CTX->_09B0 = 0;
                }
            } else if (CTX->playMotionOnlyInd == 1) {
                camMotion_findTimeKey(CTX->motion, CTX->motionTime);
                if (CTX->motionTime >= CTX->motionLength - 1) {
                    CTX->playMotionOnlyInd = 0;
                } else {
                    CTX->motionTime += CAM_TIME_FRAME;
                }
            }
            break;
        case CAM_UPDATE_WAIT_RUNNING:
            if (CTX->runningInd == 0) {
                CTX->updateState = CAM_UPDATE_RUN_COMMANDS;
            }
            break;
        }
    }
}

// .text:0x000FD5A8 size:0xC8 mapped:0x8073C63C
void camSpline_resetBoth(void) {
    CamSpline* spline;
    VecXYZ up = {0.0f, 1.0f, 0.0f};
    int i;
    for (i = 0; i < CAM_SCRIPTS_IN_USE; i++) {
        spline = &g_Camera.scripts[i].spline;
        spline->numPts = 0;
        spline->_08 = 0;
        spline->up = up;
        spline->segmentSteps = 0;
        spline->numSamples = 0;
        spline->_24 = 0;
        spline->curveType = 0;
        spline->_2C = 0.0f;
        spline->_30 = 0;
        spline->_34 = 0;
        spline->_38 = 0;
        spline->_3C = 0;
        spline->_40 = 0;
        spline->_44 = 0.0f;
    }
}

// .text:0x000FD51C size:0x8C mapped:0x8073C5B0
void camSpline_reset(int idx) {
    CamSpline* spline = &g_Camera.scripts[idx].spline;
    VecXYZ up = {0.0f, 1.0f, 0.0f};
    spline->numPts = 0;
    spline->_08 = 0;
    spline->up = up;
    spline->segmentSteps = 0;
    spline->numSamples = 0;
    spline->_24 = 0;
    spline->curveType = 0;
    spline->_2C = 0.0f;
    spline->_30 = 0;
    spline->_34 = 0;
    spline->_38 = 0;
    spline->_3C = 0;
    spline->_40 = 0;
    spline->_44 = 0.0f;
}

// .text:0x000FD4DC size:0x40 mapped:0x8073C570
void camSpline_rebuild(void) {
    CamScript* ctx = CTX;
    if ((ctx->motionTime >> CAM_TIME_FRAME_SHIFT) == 0) {
        ctx->spline.numPts = ctx->numSplineKeys;
    }
    camSpline_sampleCurve();
}

// .text:0x000FD408 size:0xD4 mapped:0x8073C49C
static inline void camSampleAt(CamSpline* spline, u32 idx, VecXYZ* outPos, f32* outExtra) {
    if (spline->numSamples > idx) {
        memcpy(outPos, &spline->samples[idx], sizeof(VecXYZ));
        outExtra[0] = spline->samples[idx].v[3];
        outExtra[1] = spline->samples[idx].v[4];
    } else {
        memcpy(outPos, &spline->samples[spline->numSamples - 1], sizeof(VecXYZ));
        outExtra[0] = spline->samples[spline->numSamples - 1].v[3];
        outExtra[1] = spline->samples[spline->numSamples - 1].v[4];
    }
}

void camSpline_getSample(u32 idx, VecXYZ* outPos, f32* outExtra) {
    camSampleAt(&CTX->spline, idx, outPos, outExtra);
}

// .text:0x000FCF24 size:0x4E4 mapped:0x8073BFB8
void camSpline_sampleCurve(void) {
    CamSpline* spline = &CTX->spline;
    int j;
    int i;
    int k;
    int total = 0;
    for (i = 0; i < spline->numPts - 3; i++) {
        for (k = 0; k < 4; k++) {
            spline->pts[i + k].v[0] = CTX->splineKeys[i + k].pos[0];
            spline->pts[i + k].v[1] = CTX->splineKeys[i + k].pos[1];
            spline->pts[i + k].v[2] = CTX->splineKeys[i + k].pos[2];
            spline->pts[i + k].v[3] = CTX->splineKeys[i + k].yaw;
            spline->pts[i + k].v[4] = CTX->splineKeys[i + k].pitch;
        }
        spline->segmentSteps = CTX->splineSegmentSteps[i];
        {
            CamPoint* points = &spline->pts[i];
            if (points[1].v[0] == points[2].v[0] && points[2].v[0] == points[3].v[0] && points[1].v[1] == points[2].v[1] &&
                points[2].v[1] == points[3].v[1] && points[1].v[2] == points[2].v[2] && points[2].v[2] == points[3].v[2]) {
                CTX->splineSegmentSteps[i] = 0;
                spline->segmentSteps = 0;
            }
        }
        for (j = 0; j < spline->segmentSteps; j++) {
            f32 t = (f32)j / (f32)spline->segmentSteps;
            f32 t2 = t * t;
            f32 t3 = t2 * t;
            if (spline->curveType == 0) {
                spline->samples[total].v[0] = CAM_BSPLINE(0) / 6.0f;
                spline->samples[total].v[1] = CAM_BSPLINE(1) / 6.0f;
                spline->samples[total].v[2] = CAM_BSPLINE(2) / 6.0f;
                spline->samples[total].v[3] = CAM_BSPLINE(3) / 6.0f;
                spline->samples[total].v[4] = CAM_BSPLINE(4) / 6.0f;
            } else {
                spline->samples[total].v[0] = CAM_CATMULL_ROM(0) / 2.0f;
                spline->samples[total].v[1] = CAM_CATMULL_ROM(1) / 2.0f;
                spline->samples[total].v[2] = CAM_CATMULL_ROM(2) / 2.0f;
                spline->samples[total].v[3] = CAM_CATMULL_ROM(3) / 2.0f;
                spline->samples[total].v[4] = CAM_CATMULL_ROM(4) / 2.0f;
            }
            total++;
        }
    }
    spline->numSamples = total;
}

// .text:0x000FCEB0 size:0x74 mapped:0x8073BF44
int camSpline_findDistance(f32 dist) {
    CamSpline* spline = &CTX->spline;
    int i = 0;
    if (dist < 0.0) {
        return -1;
    }
    while (i < spline->numSamples && dist > spline->samples[i].v[15]) {
        i++;
    }
    if (i >= spline->numSamples) {
        return -1;
    }
    return i;
}

// .text:0x000FCE38 size:0x78 mapped:0x8073BECC
int camSpline_findDistanceFrom(int idx, f32 dist) {
    CamSpline* spline = &CTX->spline;
    while (idx < spline->numSamples && dist > spline->samples[idx].v[15]) {
        idx++;
    }
    while (idx > 0 && dist <= spline->samples[idx - 1].v[15]) {
        idx--;
    }
    return idx;
}

// .text:0x000FC938 size:0x500 mapped:0x8073B9CC
void camScript_startMotion(void) {
    CAM_LOAD_MOTION();
    camScript_snapView();
}

// .text:0x000FC448 size:0x4F0 mapped:0x8073B4DC
void camScript_initMotions(void) {
    int i;
    for (i = 0; i < CAM_SCRIPTS_IN_USE; i++) {
        g_CamScriptContext.script = &g_Camera.scripts[i];
        CAM_LOAD_MOTION();
        camScript_snapView();
    }
}

static inline void camera_setScene(s32 scene) {
    CamScript *cam = CTX;

    cam->activeInd = TRUE;
    CTX->useScriptFov = TRUE;
    CTX->_09AF = TRUE;
    CTX->_09B0 = TRUE;
    cam->finishedInd = 0;
    cam->waitFrames = 0;
    cam->holdSimulationFrames = 0;
    CTX->sceneId = scene;
    CTX->cmd = camSceneScripts[scene];
    CTX->runningInd = TRUE;
    CTX->motionTime = 0;
    CTX->updateState = CAM_UPDATE_RUN_COMMANDS;
}

static inline void camera_startReplayScene(int kind) {
    s32 scene = replaySceneSets[kind][RandomInt_Sim(3)];

    camera_setScene(scene);
}

// .text:0x000FC2FC size:0x14C
Vec camFilterStep(Vec prevOut, Vec cur, Vec prevIn, f32 scale, f32 stiffness, f32 damping, f32 length) {
    Vec toCur;
    Vec dInScaled;
    Vec dIn;
    f32 dist;
    f32 mag;

    PSVECSubtract(&prevOut, &cur, &toCur);
    dist = PSVECDistance(&prevOut, &cur);
    PSVECSubtract(&prevIn, &cur, &dIn);
    PSVECScale(&dIn, scale, &dInScaled);
    mag = stiffness * (length - dist) + damping * (PSVECDotProduct(&dInScaled, &toCur) / dist);
    PSVECNormalize(&toCur, &toCur);
    PSVECScale(&toCur, mag * scale, &toCur);
    PSVECAdd(&prevOut, &toCur, &prevOut);
    return prevOut;
}

// .text:0x000FBE24 size:0x4D8
void camera_replay(void) {
    switch (g_Stats.replayReason) {
    case REPLAY_REASON_HOME_RUN:
    case REPLAY_REASON_WALK_OFF_HOME_RUN:
        camera_startReplayScene(REPLAY_SCENES_HOME_RUN);
        break;
    case REPLAY_REASON_RBI_HIT:
    case REPLAY_REASON_RBI_HIT_BATTER_SAFE:
    case REPLAY_REASON_10:
        camera_startReplayScene(REPLAY_SCENES_RBI_HIT);
        break;
    case REPLAY_REASON_SAC_FLY:
    case REPLAY_REASON_WALK_OFF_SAC_FLY:
        camera_startReplayScene(REPLAY_SCENES_SAC_FLY);
        break;
    case REPLAY_REASON_STRIKEOUT:
#if VERSION < VERSION_JP // the demos pick one of the three
        camera_startReplayScene(REPLAY_SCENES_STRIKEOUT);
#else
        camera_setScene(replaySceneSets[REPLAY_SCENES_STRIKEOUT][1]);
#endif
        break;
    case REPLAY_REASON_BIG_CATCH:
        camera_startReplayScene(REPLAY_SCENES_BIG_CATCH);
        break;
    case REPLAY_REASON_BIG_FORCE_OUT:
        camera_startReplayScene(REPLAY_SCENES_FORCE_OUT);
        break;
    case REPLAY_REASON_LONG_HOME_RUN:
        camera_startReplayScene(REPLAY_SCENES_LONG_HOME_RUN);
        break;
    case REPLAY_REASON_NONE:
    case REPLAY_REASON_OTHER:
    case REPLAY_REASON_12:
    default:
        camera_startReplayScene(REPLAY_SCENES_HOME_RUN);
        break;
    }
}

// .text:0x000FBDAC size:0x78
void camera_switchScene(int scene) {
    camera_setScene(scene);
}

// .text:0x000FBD70 size:0x3C
void camScript_stop(void) {
    CamScript *cam = CTX;

    cam->_09AF = FALSE;
    CTX->_09B0 = FALSE;
    CTX->runningInd = FALSE;
    CTX->activeInd = FALSE;
    CTX->_09B6 = FALSE;
    cam->finishedInd = 0;
}

// .text:0x000FBD58 size:0x18
void camScript_releaseFov(void) {
    CTX->useScriptFov = FALSE;
}
