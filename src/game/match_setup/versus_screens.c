#include "game/match_setup/versus_screens.h"
#include "game/animation/character_anims.h"
#include "game/challenge/scout_state.h"
#include "game/challenge/star_mission_data.h"
#include "game/hud/match_hud_state.h"
#include "main/file/dvd_cancel.h"
#include "game/match_setup/match_main.h"
#include "game/animation/animation_dispatch.h"
#include "game/sound/m_sound.h"
#include "game/match_setup/match_transitions.h"
#include "game/match_setup/match_flow.h"
#include "game/minigame/minigame_effects.h"
#include "game/hud/runner_items.h"
#include "main/graphics/camera_projection.h"
#include "main/graphics/screen_size.h"
#include "game/challenge/star_missions.h"
#include "menus/challenge/challenge_tables.h"
#include "game/match_setup/scene_skip.h"
#define REP_HEADER_DATA_FN getRepHeaderData_versus_screens
#include "header_rep_data.h"

#include "game/math/vec_math.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/score_types.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/match_setup/inning_phase.h"
#include "game/camera/camera_script.h"
#include "game/camera/camera.h"
#include "main/ui/scene_transition.h"
#include "main/system/scene_task_list.h"
#include "game/ball/ball_physics.h"
#include "game/pitching/pitcher.h"
#include "game/batting/batter.h"
#include "game/baserunning/runner.h"
#include "game/fielding/fielder.h"
#include "game/match_setup/ai_defaults.h"
#include "game/animation/animation_init.h"
#include "game/math/game_math.h"
#include "game/camera/cutscene_state.h"
#include "game/stadium/stadium_hazards.h" // screenBlurState
#include "Dolphin/mtx.h"
#include "stl/math.h"
#include "stl/string.h"
#include "stl/stdlib.h"
#include "HugeAnimStruct.h"
#include "game/match_setup/character_constants.h"
#include "main/model/model.h"


// Steps inside gameStatusStep for GAME_STATUS_BATTER_CELEBRATION (postReplayBatterCelebration).
typedef enum _POST_REPLAY_CELEBRATION_STEP {
#if VERSION >= VERSION_JP // the demos wait for the load in the camera step
    POST_REPLAY_CELEBRATION_STEP_WAIT_FOR_LOAD = 0,
#endif
    POST_REPLAY_CELEBRATION_STEP_START_CAMERA = DEMO_VALUE(0, 1),
    POST_REPLAY_CELEBRATION_STEP_RESET_FRAMES = DEMO_VALUE(1, 2),
    POST_REPLAY_CELEBRATION_STEP_PLAY_CUTSCENE = DEMO_VALUE(2, 3),
    POST_REPLAY_CELEBRATION_STEP_FINISH = DEMO_VALUE(4, 5),
} POST_REPLAY_CELEBRATION_STEP;

// Steps inside gameStatusStep for homeRunEnd. Step 3 is never set.
typedef enum _HOME_RUN_END_STEP {
    HOME_RUN_END_STEP_WAIT_FOR_LOAD = 0,
    HOME_RUN_END_STEP_START_CAMERA = 1,
    HOME_RUN_END_STEP_PLAY_CUTSCENE = 2,
    HOME_RUN_END_STEP_FINISH = 4,
} HOME_RUN_END_STEP;

// Steps inside gameStatusStep for homeRunTrot. The step before FINISH_CUTSCENE has no body and stays a number.
typedef enum _HOME_RUN_TROT_STEP {
#if VERSION >= VERSION_JP // the demos wait for the load in the camera step
    HOME_RUN_TROT_STEP_WAIT_FOR_LOAD = 0,
#endif
    HOME_RUN_TROT_STEP_START_CAMERA = DEMO_VALUE(0, 1),
    HOME_RUN_TROT_STEP_FADE_IN_AND_SHAKE = DEMO_VALUE(1, 2),
    HOME_RUN_TROT_STEP_PLAY_CUTSCENE = DEMO_VALUE(2, 3),
    HOME_RUN_TROT_STEP_FINISH_CUTSCENE = DEMO_VALUE(4, 5),
    HOME_RUN_TROT_STEP_RETURN_TO_GAME = DEMO_VALUE(5, 6),
} HOME_RUN_TROT_STEP;

// Steps inside gameStatusStep for starChanceVsScreen.
typedef enum _STAR_CHANCE_VS_STEP {
    STAR_CHANCE_VS_STEP_WAIT_FOR_LOAD = 0,
    STAR_CHANCE_VS_STEP_START_CAMERA = 1,
    STAR_CHANCE_VS_STEP_PLAY_CUTSCENE = 2,
#if VERSION >= VERSION_JP // the demos finish at the end of the cutscene step
    STAR_CHANCE_VS_STEP_FINISH = 3,
#endif
} STAR_CHANCE_VS_STEP;

// Steps inside gameStatusStep for championshipScreen.
typedef enum _CHAMPIONSHIP_STEP {
    CHAMPIONSHIP_STEP_WAIT_FOR_LOAD = 0,
#if VERSION >= VERSION_JP // the demos don't load the captain
    CHAMPIONSHIP_STEP_WAIT_FOR_CAPTAIN = 1,
#endif
    CHAMPIONSHIP_STEP_START_CAMERA = DEMO_VALUE(1, 2),
    CHAMPIONSHIP_STEP_PLAY_CUTSCENE = DEMO_VALUE(2, 3),
    CHAMPIONSHIP_STEP_WAIT_FOR_TRANSITION = DEMO_VALUE(3, 4),
    CHAMPIONSHIP_STEP_EXIT_TO_MENU = DEMO_VALUE(4, 5),
} CHAMPIONSHIP_STEP;

// Steps inside gameStatusStep for vsScreenSetup_update, a short VS scene. Step 2 ends the scene when its last frame plays.
typedef enum _VS_SCREEN_SETUP_STEP {
    VS_SCREEN_SETUP_STEP_EXIT_WHEN_LOADED = 0,
    VS_SCREEN_SETUP_STEP_START_CAMERA = 1,
    VS_SCREEN_SETUP_STEP_PLAY_CUTSCENE = 2,
} VS_SCREEN_SETUP_STEP;

// Steps for cutscene_holdPictureTask (holdPictureTaskState). Step 2 has no body and stays a number.
typedef enum _HOLD_PICTURE_STATE {
    HOLD_PICTURE_STATE_CAPTURE = 0,
    HOLD_PICTURE_STATE_HOLD = 1,
} HOLD_PICTURE_STATE;

// Steps for cutscene_crossfadeTask (crossfadeTaskState.state). Step 2 has no body and stays a number.
typedef enum _CROSSFADE_STATE {
    CROSSFADE_STATE_CAPTURE = 0,
    CROSSFADE_STATE_FADE = 1,
} CROSSFADE_STATE;

// Frames of the championship scene's fades, in and out, and of its music fade.
#define CHAMPIONSHIP_FADE_FRAMES 0x5A
// Frames of the fade out that ends a cutscene (the scene fades for 6 frames). It starts 7 frames before the end, and a skip jumps to 8 before the end.
#define CUTSCENE_END_FADE_FRAMES 6
// A cutscene can be skipped once the game status has run this many frames.
#define CUTSCENE_SKIP_DELAY_FRAMES FRAMES(60)


AnimSetupEntry animSetupScriptEntries[18] = {
    { {0.0f, 0.0f, 15.0f}, 0.0f, 2, 0, 0, 0, 1, 0, 0, 0, {0, 0} },
    { {0.0f, 0.0f, -3.0f}, 0.0f, 2, 0, 1, 0, 1, 0, 0, 0, {0, 0} },
    { {2e+01f, 0.0f, 25.0f}, 0.6f, 2, 0, 2, 0, 1, 0, 0, 0, {0, 0} },
    { {12.0f, 0.0f, 4e+01f}, 0.0f, 2, 0, 3, 0, 1, 0, 0, 0, {0, 0} },
    { {-2e+01f, 0.0f, 25.0f}, -0.6f, 2, 0, 4, 0, 1, 0, 0, 0, {0, 0} },
    { {-12.0f, 0.0f, 4e+01f}, 0.0f, 2, 0, 5, 0, 1, 0, 0, 0, {0, 0} },
    { {-4e+01f, 0.0f, 67.0f}, 0.0f, 2, 0, 6, 0, 1, 0, 0, 0, {0, 0} },
    { {0.0f, 0.0f, 85.0f}, 0.0f, 2, 0, 7, 0, 1, 0, 0, 0, {0, 0} },
    { {4e+01f, 0.0f, 67.0f}, 0.0f, 2, 0, 8, 0, 1, 0, 0, 0, {0, 0} },
    { {-0.0f, 0.0f, 0.6f}, -0.85f, 59, 0, 9, 2, 1, 0, 0, 0, {0, 0} },
    { {0.15f, 0.0f, 0.3f}, -0.85f, 60, 40, 9, 2, 1, 0, 0, 0, {0, 0} },
    { {0.1f, 0.0f, 0.5f}, -0.85f, 60, 0, 9, 2, 1, 0, 0, 0, {0, 0} },
    { {0.0f, -0.09f, 16.8f}, 0.0f, 69, 0, 0, 0, 1, 0, 0, 0, {0, 0} },
    { {0.0f, -0.09f, 16.8f}, 0.0f, 69, 0, 0, 0, 1, 0, 0, 0, {0, 0} },
    { {-1.2f, 0.0f, -2.2f}, -2.9f, 69, 0, 1, 0, 1, 0, 0, 0, {0, 0} },
    { {-1.2f, 0.0f, -2.2f}, -2.9f, 69, 0, 1, 0, 1, 0, 0, 0, {0, 0} },
    { {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0, 0, 0, 0, 0, 0, {0, 0} },
    { {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0, 0, 0, 0, 0, 0, {0, 0} }
};

u8 animSetupScript0[8] = {18, 23, 11, 14, 10, 254, 0, 0};

u8 animSetupScript1[8] = {18, 24, 11, 14, 16, 254, 0, 0};

u8 animSetupScript2[8] = {18, 26, 12, 15, 17, 2, 9, 254};

u8 animSetupScript3[8] = {18, 25, 13, 14, 17, 4, 10, 254};

u8 *animSetupScripts[4] = {
    animSetupScript0, animSetupScript1, animSetupScript2, animSetupScript3,
};

s8 vsSituationExhibitionOnly[VS_SITUATION_COUNT] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1,
};

s32 vsSituationCameraScenes[VS_SITUATION_COUNT] = {
    CAM_SCENE_STAR_CHANCE_SECOND, CAM_SCENE_STAR_CHANCE_THIRD,
    CAM_SCENE_STAR_CHANCE_SECOND_THIRD, CAM_SCENE_STAR_CHANCE_BASES_LOADED,
    CAM_SCENE_STAR_CHANCE_SECOND, CAM_SCENE_STAR_CHANCE_THIRD,
    CAM_SCENE_STAR_CHANCE_SECOND_THIRD, CAM_SCENE_STAR_CHANCE_BASES_LOADED,
    CAM_SCENE_STAR_CHANCE_MATCHUP, CAM_SCENE_STAR_CHANCE_SECOND,
    CAM_SCENE_STAR_CHANCE_THIRD, CAM_SCENE_STAR_CHANCE_SECOND_THIRD,
    CAM_SCENE_STAR_CHANCE_BASES_LOADED, CAM_SCENE_STAR_CHANCE_MATCHUP,
    CAM_SCENE_STAR_CHANCE_SECOND_CLOSE_UP, CAM_SCENE_STAR_CHANCE_THIRD_CLOSE_UP,
    CAM_SCENE_STAR_CHANCE_SECOND_THIRD_CLOSE_UP, CAM_SCENE_STAR_CHANCE_BASES_LOADED_CLOSE_UP,
    CAM_SCENE_STAR_CHANCE_SECOND_CLOSE_UP, CAM_SCENE_STAR_CHANCE_THIRD_CLOSE_UP,
    CAM_SCENE_STAR_CHANCE_SECOND_THIRD_CLOSE_UP, CAM_SCENE_STAR_CHANCE_BASES_LOADED_CLOSE_UP,
    CAM_SCENE_STAR_CHANCE_MATCHUP_SPLIT, CAM_SCENE_STAR_CHANCE_SECOND_CLOSE_UP,
    CAM_SCENE_STAR_CHANCE_THIRD_CLOSE_UP, CAM_SCENE_STAR_CHANCE_SECOND_THIRD_CLOSE_UP,
    CAM_SCENE_STAR_CHANCE_BASES_LOADED_CLOSE_UP, CAM_SCENE_STAR_CHANCE_MATCHUP_SPLIT,
    CAM_SCENE_STAR_CHANCE_MATCHUP_SPLIT, CAM_SCENE_STAR_CHANCE_FINAL_TWO_OUTS,
    CAM_SCENE_STAR_CHANCE_FINAL_TWO_OUTS, CAM_SCENE_STAR_CHANCE_MATCHUP_SPLIT,
    CAM_SCENE_STAR_CHANCE_MATCHUP_SPLIT,
};

s32 homerun_cameraSceneIDs[] = {
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION, CAM_SCENE_HOME_RUN_CELEBRATION,
    CAM_SCENE_HOME_RUN_CELEBRATION,
};
CHECK_ROWS(homerun_cameraSceneIDs, CHARACTER_TABLE_LENGTH);

s32 single_cameraSceneIDs[] = {
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
    CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION, CAM_SCENE_SINGLE_CELEBRATION,
};
CHECK_ROWS(single_cameraSceneIDs, CHARACTER_TABLE_LENGTH);

s32 double_cameraSceneIDs[] = {
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
    CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION, CAM_SCENE_DOUBLE_CELEBRATION,
};
CHECK_ROWS(double_cameraSceneIDs, CHARACTER_TABLE_LENGTH);

s32 triple_cameraSceneIDs[] = {
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
    CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION, CAM_SCENE_TRIPLE_CELEBRATION,
};
CHECK_ROWS(triple_cameraSceneIDs, CHARACTER_TABLE_LENGTH);

s32 championshipWalkOff_cameraSceneIDs[6] = {
    CAM_SCENE_CHAMPIONSHIP_WALK_OFF, CAM_SCENE_CHAMPIONSHIP_WALK_OFF, CAM_SCENE_CHAMPIONSHIP_WALK_OFF,
    CAM_SCENE_CHAMPIONSHIP_WALK_OFF, CAM_SCENE_CHAMPIONSHIP_WALK_OFF, CAM_SCENE_CHAMPIONSHIP_WALK_OFF,
};

s32 championship_cameraSceneIDs[6] = {
#if VERSION >= VERSION_JP
    CAM_SCENE_CHAMPIONSHIP, CAM_SCENE_CHAMPIONSHIP, CAM_SCENE_CHAMPIONSHIP,
    CAM_SCENE_CHAMPIONSHIP, CAM_SCENE_CHAMPIONSHIP, CAM_SCENE_CHAMPIONSHIP,
#else // the demos have another script for this scene
    CAM_SCENE_DEMO_104, CAM_SCENE_DEMO_104, CAM_SCENE_DEMO_104,
    CAM_SCENE_DEMO_104, CAM_SCENE_DEMO_104, CAM_SCENE_DEMO_104,
#endif
};

VsSituation vsSituations[VS_SITUATION_COUNT] = {
    { 1, -1, -1, -1, 1, 0, -1, -1, -1, 0, 1, -1, 96, 0, 0, 0 },
    { 1, -1, -1, -1, 0, 1, -1, -1, -1, 0, 1, -1, 97, 0, 0, 0 },
    { 1, -1, -1, 0, 1, 1, -1, -1, -1, 0, 1, -1, 98, 0, 0, 0 },
    { 1, -1, -1, 1, 1, 1, -1, -1, -1, 0, 1, -1, 99, 0, 0, 0 },
    { 2, -1, -1, -1, 1, 0, 1, -1, -1, 0, 1, -1, 96, 0, 0, 0 },
    { 2, -1, -1, -1, 0, 1, 1, -1, -1, 0, 1, -1, 97, 0, 0, 0 },
    { 2, -1, -1, 0, 1, 1, 1, -1, -1, 0, 1, -1, 98, 0, 0, 0 },
    { 2, -1, -1, 1, 1, 1, -1, -1, -1, 0, 1, -1, 99, 0, 0, 0 },
    { 2, -1, -1, -1, 1, -1, -1, -1, 1, 0, 1, 1, 100, 0, 0, 0 },
    { 3, -1, -1, -1, 1, 0, 1, -1, -1, 0, 1, -1, 96, 0, 0, 0 },
    { 3, -1, -1, -1, 0, 1, 1, -1, -1, 0, 1, -1, 97, 0, 0, 0 },
    { 3, -1, -1, 0, 1, 1, 1, -1, -1, 0, 1, -1, 98, 0, 0, 0 },
    { 3, -1, -1, 1, 1, 1, -1, -1, -1, 0, 1, -1, 99, 0, 0, 0 },
    { 3, -1, -1, -1, 1, -1, -1, -1, 1, 0, 1, 1, 100, 0, 0, 0 },
    { 1, -1, -1, -1, 1, 0, -1, -1, -1, 0, 1, 1, 96, 0, 0, 0 },
    { 1, -1, -1, -1, 0, 1, -1, -1, -1, 0, 1, 1, 97, 0, 0, 0 },
    { 1, -1, -1, 0, 1, 1, -1, -1, -1, 0, 1, 1, 98, 0, 0, 0 },
    { 1, -1, -1, 1, 1, 1, -1, -1, -1, 0, 1, 1, 99, 0, 0, 0 },
    { 2, -1, -1, -1, 1, 0, 2, -1, -1, 0, 1, 1, 96, 0, 0, 0 },
    { 2, -1, -1, -1, 0, 1, 2, -1, -1, 0, 1, 1, 97, 0, 0, 0 },
    { 2, -1, -1, 0, 1, 1, 2, -1, -1, 0, 1, 1, 98, 0, 0, 0 },
    { 2, -1, -1, 1, 1, 1, -1, -1, -1, 0, 1, 1, 99, 0, 0, 0 },
    { 2, -1, -1, -1, 1, -1, -1, -1, 1, 0, 1, 1, 100, 0, 0, 0 },
    { 3, -1, -1, -1, 1, 0, 2, -1, -1, 0, 1, 1, 96, 0, 0, 0 },
    { 3, -1, -1, -1, 0, 1, 2, -1, -1, 0, 1, 1, 97, 0, 0, 0 },
    { 3, -1, -1, 0, 1, 1, 2, -1, -1, 0, 1, 1, 98, 0, 0, 0 },
    { 3, -1, -1, 1, 1, 1, -1, -1, -1, 0, 1, 1, 99, 0, 0, 0 },
    { 3, -1, -1, -1, 1, -1, -1, -1, 1, 0, 1, 1, 100, 0, 0, 0 },
    { 1, -1, -1, -1, -1, -1, -1, -1, 1, 1, 1, 1, 100, 0, 0, 0 },
    { 4, -1, 2, -1, -1, -1, -1, 0, -1, 0, 1, 1, 99, 0, 0, 0 },
    { 4, -1, 2, -1, -1, -1, -1, 1, -1, 0, 1, 1, 99, 0, 0, 0 },
    { 4, -1, -1, -1, -1, -1, -1, -1, 1, 0, 1, 1, 100, 0, 0, 0 },
    { 4, -1, -1, -1, -1, -1, -1, -1, 1, 0, 1, 1, 100, 0, 0, 0 },
};

u8 vsMatchupTable[][CHARACTER_TABLE_LENGTH] = {
    { 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
};
CHECK_ROWS(vsMatchupTable, CHARACTER_TABLE_LENGTH);

s32 homeRunCameraMotionIDs[] = {
    56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71,
    72, 73, 74, 75, 76, 77, 77, 77,
    78, 78, 78, 79, 80, 69, 69, 69,
    69, 81, 81, 81, 81, 82, 83, 84,
    85, 86, 68, 76, 72, 72, 72, 72,
    87, 87, 87, 87, 79, 79, 26,
};
CHECK_ROWS(homeRunCameraMotionIDs, CHARACTER_TABLE_LENGTH);

s32 singleCameraMotionIDs[] = {
    120, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 121, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118,
};
CHECK_ROWS(singleCameraMotionIDs, CHARACTER_TABLE_LENGTH);

s32 doubleCameraMotionIDs[] = {
    120, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 121, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118, 118,
    118, 118, 118, 118, 118, 118, 118,
};
CHECK_ROWS(doubleCameraMotionIDs, CHARACTER_TABLE_LENGTH);

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

typedef struct VsFadeItem {
    /*0x00*/ u8 _00[0x1E];
    /*0x1E*/ u16 frame;
    /*0x20*/ u16 alpha;
    /*0x22*/ s16 shakeState; // homeRunTrot_shakeCameraOnFootsteps
} VsFadeItem;

s32 tripleCameraMotionIDs[] = {
    0x78, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
    0x76, 0x76, 0x79, 0x76, 0x76, 0x76, 0x76, 0x76,
    0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
    0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
    0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
    0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
    0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
};
CHECK_ROWS(tripleCameraMotionIDs, CHARACTER_TABLE_LENGTH);

s32 captainCameraMotionIDs[6] = {
    0x11C, 0x11D, 0x11E, 0x11A, 0x11F, 0x11B,
};

s32 championshipCameraMotionIDs[6] = {
    0x11C, 0x11D, 0x11E, 0x11A, 0x11F, 0x11B,
};

s32 cameraTargetBodyParts[] = {
    0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9,
    0x9, 0x4E, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9,
    0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9,
    0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9,
    0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x34, 0x9,
    0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x9,
    0x9, 0x9, 0x9, 0x9, 0x9, 0x9,
};
CHECK_ROWS(cameraTargetBodyParts, NUM_CHOOSABLE_CHARACTERS);

static struct {
    s32 state;
    u8 _04[0x24];
} crossfadeTaskState;
static s32 holdPictureTaskState;
static s32 pad_05_00000098_bss;

static inline void vsScreenAdvanceFrame(void) {
    if (g_pCutsceneState->frame < S16_MAX - 1) {
        g_pCutsceneState->frame++;
    } else {
        g_pCutsceneState->frame = S16_MAX;
    }
}

static inline void vsScreenBegin(int mode) {
    s32 i;

    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        g_pCutsceneState->setupEntry[i] = -1;
        memset(&g_pCutsceneState->walks[i], 0, sizeof(CutsceneWalk));
        g_pCutsceneState->visibleInd[i] = 0;
    }
    resetAndRunAnimations(0);
    g_pCutsceneState->activeInd = 1;
    g_pCutsceneState->frame = 0;
#if VERSION >= VERSION_JP // the demos do not reset these
    g_pCutsceneState->skippedInd = 0;
#endif
    g_pCutsceneState->kind = mode;
    g_pCutsceneState->_25F = 1;
#if VERSION >= VERSION_JP // the demos do not reset these
    g_pCutsceneState->_27D = 0;
    g_pCutsceneState->shakeCameraInd = 0;
    g_pCutsceneState->championshipPoseFrame = 0;
    g_pCutsceneState->skipAllowedInd = 1;
#endif
}

// .text:0x00024708 size:0x2E0 mapped:0x8066379C
void cutscene_moveActorsToTargets(void) {
    AnimObject *obj;
    InMemRunnerType *runner;
    s32 i;

    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        f32 dist;

        obj = ANIM_OBJ(i);

        if (obj == NULL) {
            continue;
        }
        if (g_pCutsceneState->walks[i].activeInd != 1) {
            continue;
        }
        if (g_pCutsceneState->walkMode == CUTSCENE_WALK_MODE_DURING_ANIM && g_pCutsceneState->walks[i].stopFrames > (f32)obj->framesLeft) {
        } else if (i <= 8) {
            dist = PSVECDistance((Vec *)&g_Fielders[i], (Vec *)&g_pCutsceneState->walks[i].pos);
        } else if (i <= 12) {
            Mtx m;
            Vec v;
            f32 diff;

            runner = &g_Runners[i - 9];
            g_pCutsceneState->walks[i].targetAngle =
                ATAN2F(-(g_pCutsceneState->walks[i].pos.x - runner->position.x),
                       -(g_pCutsceneState->walks[i].pos.z - runner->position.z));
            PSMTXRotRad(m, 'Y', g_pCutsceneState->walks[i].angle);
            v.x = 0.0f;
            v.y = 0.0f;
            v.z = g_pCutsceneState->walks[i].speed;
            PSMTXMultVec(m, &v, &v);
            runner->position.x = runner->position.x - v.x;
            runner->position.z = runner->position.z - v.z;
            diff = radianAngleReduction(g_pCutsceneState->walks[i].angle - g_pCutsceneState->walks[i].targetAngle);
            if ((diff < 0.02 && diff > 0.0f) || (diff > -0.02 && diff < 0.0f)) {
            } else if (diff < 0.0f) {
                g_pCutsceneState->walks[i].angle += 0.017453292f;
            } else {
                g_pCutsceneState->walks[i].angle -= 0.017453292f;
            }
            runner->runningAngle = g_pCutsceneState->walks[i].angle;
            dist = PSVECDistance((Vec *)runner, (Vec *)&g_pCutsceneState->walks[i].pos);
        }

        if (g_pCutsceneState->walkMode == CUTSCENE_WALK_MODE_DURING_ANIM) {
            if (obj->framesLeft == 0) {
                g_pCutsceneState->walks[i].doneInd = 1;
                g_pCutsceneState->walks[i].activeInd = 0;
            }
        } else if (dist < 3.0f) {
            g_pCutsceneState->walks[i].doneInd = 1;
            g_pCutsceneState->walks[i].activeInd = 0;
        }
    }
}

// .text:0x00024630 size:0xD8 mapped:0x806636C4
void vsScreen_finish(void) {
    s32 i;

    setScissorMode(1);
    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        g_pCutsceneState->visibleInd[i] = 0;
    }
    g_pCutsceneState->activeInd = FALSE;
}

// .text:0x00024598 size:0x98 mapped:0x8066362C
void vsScreen_advanceAndFadeOut(void) {
    vsScreenAdvanceFrame();
    if (g_pCutsceneState->frame == g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 1)) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
    if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
        g_GameLogic.gameStatusStep = g_GameLogic.gameStatusStep + 1;
    }
}

// .text:0x000240F8 size:0x4A0 mapped:0x8066318C
void postReplayBatterCelebration(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    s32 i;

    switch (g_GameLogic.gameStatusStep) {
#if VERSION >= VERSION_JP // the demos don't hold the last picture of the replay
    case POST_REPLAY_CELEBRATION_STEP_WAIT_FOR_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            g_pCamera->scripts[0].holdPictureActive = 1;
            g_pCamera->scripts[0].holdPictureFrames = 2;
            insertSceneTask(cutscene_holdPictureTask, 6);
            g_GameLogic.gameStatusStep = POST_REPLAY_CELEBRATION_STEP_START_CAMERA;
        }
        break;
#endif
    case POST_REPLAY_CELEBRATION_STEP_START_CAMERA:
#if VERSION < VERSION_JP // the demos wait for the disc load here, not in a step of its own
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }
#endif
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        vsScreenBegin(CUTSCENE_KIND_BATTER_CELEBRATION);
        if (g_Runners[0].baseStandingOn == BASE_FIRST) {
            camera_switchScene(single_cameraSceneIDs[g_Runners[0].charID]);
        } else if (g_Runners[0].baseStandingOn == BASE_SECOND) {
            camera_switchScene(double_cameraSceneIDs[g_Runners[0].charID]);
        } else if (g_Runners[0].baseStandingOn == BASE_THIRD) {

            camera_switchScene(triple_cameraSceneIDs[g_Runners[0].charID]);
        } else {
            camera_switchScene(single_cameraSceneIDs[g_Runners[0].charID]);
        }
        g_GameLogic.gameStatusStep = POST_REPLAY_CELEBRATION_STEP_RESET_FRAMES;
        break;
    case POST_REPLAY_CELEBRATION_STEP_RESET_FRAMES:
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = POST_REPLAY_CELEBRATION_STEP_PLAY_CUTSCENE;
    case POST_REPLAY_CELEBRATION_STEP_PLAY_CUTSCENE:
        cutscene_moveActorsToTargets();
        vsScreenAdvanceFrame();
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A) && g_pCutsceneState->frame < g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 2) &&
            settings->GameModeSelected != GAME_TYPE_DEMO) {
            if (g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES) {
                g_pCutsceneState->skippedInd = TRUE;
                g_pCutsceneState->frame = g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 2);
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }
        } else if (g_pCutsceneState->frame == g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 1)) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
            g_GameLogic.gameStatusStep = POST_REPLAY_CELEBRATION_STEP_FINISH;
        }
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            if (i == 0 || i == 1 || i == 9) {
                setCharacterCastsShadow(i, 1);
            } else {
                setCharacterCastsShadow(i, 0);
            }
        }
        break;
    case POST_REPLAY_CELEBRATION_STEP_FINISH:
        vsScreen_finish();
        camScript_stop();
        camScript_releaseFov();
        replaceGameStructs_postReplay(1);
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            setCharacterCastsShadow(i, 1);
        }
        break;
    }

    if (ANIM_OBJ(ACTOR_SLOT_BATTER)->animId == CHARACTER_ANIM_HOME_RUN_LAP) {
        int voiceFrame = FRAMES(CELEBRATION_VOICE_FRAME(characterStaticIndexes[g_Batter.charID].requirementRow, 2));

#if VERSION >= VERSION_EU
        // Scaled to the video rate a second time.
        if (g_System.is50Hz) {
            voiceFrame = voiceFrame * 5 / 6;
        }
#endif
        if (ANIM_OBJ(ACTOR_SLOT_BATTER)->frame == voiceFrame) {
            playCharacterSound(g_Batter.charID, VOICE_HAPPY);
        }
    }
}

// .text:0x00023CEC size:0x40C mapped:0x80662D80
void homeRunEnd(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    s32 i;

    switch (g_GameLogic.gameStatusStep) {
    case HOME_RUN_END_STEP_WAIT_FOR_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            g_GameLogic.gameStatusStep = HOME_RUN_END_STEP_START_CAMERA;
#if VERSION >= VERSION_JP // not in the demos; the next step does it too
            g_GameLogic.framesInGameStatus_copy = 0;
#endif
        }
        break;
    case HOME_RUN_END_STEP_START_CAMERA:
        vsScreenBegin(CUTSCENE_KIND_HOME_RUN_END);
        camera_switchScene(homerun_cameraSceneIDs[g_Runners[0].charID]);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = HOME_RUN_END_STEP_PLAY_CUTSCENE;
        break;
    case HOME_RUN_END_STEP_PLAY_CUTSCENE:
        cutscene_moveActorsToTargets();
        vsScreenAdvanceFrame();
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A) && g_pCutsceneState->frame < g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 1) &&
            settings->GameModeSelected != GAME_TYPE_DEMO) {
            if (g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES) {
                g_pCutsceneState->skippedInd = TRUE;
                g_pCutsceneState->frame = g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 2);
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }
        } else if (g_pCutsceneState->frame == g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 1)) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
            g_GameLogic.gameStatusStep = HOME_RUN_END_STEP_FINISH;
        }
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            if (i == 0 || i == 1 || i == 9) {
                setCharacterCastsShadow(i, 1);
            } else {
                setCharacterCastsShadow(i, 0);
            }
        }
        break;
    case HOME_RUN_END_STEP_FINISH:
        vsScreen_finish();
        camScript_stop();
        camScript_releaseFov();
        replaceGameStructs_postReplay(1);
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            setCharacterCastsShadow(i, 1);
        }
        break;
    }

    if (ANIM_OBJ(ACTOR_SLOT_BATTER)->animId == CHARACTER_ANIM_HOME_RUN_END) {
        if (ANIM_OBJ(ACTOR_SLOT_BATTER)->frame == FRAMES(CELEBRATION_VOICE_FRAME(characterStaticIndexes[g_Batter.charID].requirementRow, 0))) {
            playCharacterSound(g_Batter.charID, VOICE_HAPPY);
        }
    }
}

// .text:0x00023890 size:0x45C mapped:0x80662924
void homeRunTrot(void) {
    DrawingSceneStruct *cur = currentDrawingItem;
    GameInitVariables *settings = &g_d_GameSettings;
    s32 i;

    switch (g_GameLogic.gameStatusStep) {
#if VERSION >= VERSION_JP // the demos don't hold the last picture of the play
    case HOME_RUN_TROT_STEP_WAIT_FOR_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            g_pCamera->scripts[0].holdPictureActive = 1;
            g_pCamera->scripts[0].holdPictureFrames = 2;
            insertSceneTask(cutscene_holdPictureTask, 6);
            g_GameLogic.gameStatusStep = HOME_RUN_TROT_STEP_START_CAMERA;
        }
        break;
#endif
    case HOME_RUN_TROT_STEP_START_CAMERA:
#if VERSION < VERSION_JP // the demos wait for the disc load here, not in a step of its own
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }
#endif
        vsScreenBegin(CUTSCENE_KIND_HOME_RUN_TROT);
        camera_switchScene(CAM_SCENE_HOME_RUN_TROT);
        g_GameLogic.gameStatusStep = HOME_RUN_TROT_STEP_FADE_IN_AND_SHAKE;
        break;
    case HOME_RUN_TROT_STEP_FADE_IN_AND_SHAKE: {
        VsFadeItem *item;

        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_pCutsceneState->shakeCameraInd = 1;
        item = (VsFadeItem *)insertSceneTask(homeRunTrot_shakeCameraOnFootsteps, 4);
        cur->state = 0;
        item->shakeState = 0;
        item->frame = 0;
        g_GameLogic.gameStatusStep = HOME_RUN_TROT_STEP_PLAY_CUTSCENE;
        break;
    }
    case HOME_RUN_TROT_STEP_PLAY_CUTSCENE:
        cutscene_moveActorsToTargets();
        vsScreenAdvanceFrame();
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A)) {
            // The demos can skip later, which moves the scene back to 31 frames before its end.
            if (g_pCutsceneState->frame < g_pCutsceneState->endFrame - DEMO_VALUE(CUTSCENE_END_FADE_FRAMES, FRAMES(30)) - 1 && settings->GameModeSelected != GAME_TYPE_DEMO &&
                g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES && g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] == 0) {
                g_pCutsceneState->skippedInd = TRUE;
                g_pCutsceneState->frame = g_pCutsceneState->endFrame - FRAMES(30) - 1;
            }
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame - FRAMES(30) - 1) {
            g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] = 1;
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
            g_GameLogic.gameStatusStep = HOME_RUN_TROT_STEP_FINISH_CUTSCENE;
        }
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            if (i == 0 || i == 1 || i == 9) {
                setCharacterCastsShadow(i, 1);
            } else {
                setCharacterCastsShadow(i, 0);
            }
        }
        break;
    case DEMO_VALUE(3, 4):
        break;
    case HOME_RUN_TROT_STEP_FINISH_CUTSCENE:
        g_pCutsceneState->shakeCameraInd = 0;
        vsScreen_finish();
        camScript_stop();
        camScript_releaseFov();
        g_GameLogic.gameStatusStep = HOME_RUN_TROT_STEP_RETURN_TO_GAME;
        break;
    case HOME_RUN_TROT_STEP_RETURN_TO_GAME:
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            setCharacterCastsShadow(i, 1);
        }
        stopStreamedMusic();
        if (g_pCutsceneState->skippedInd != 0) {
            SetGameStatus(g_GameLogic.gameStatus_prev);
            g_Stats.replayPending = REPLAY_PENDING_QUEUED;
        } else {
            SetGameStatus(g_GameLogic.gameStatus_prev);
            g_Stats.replayPending = REPLAY_PENDING_QUEUED;
        }
        break;
    }
}

// .text:0x000234BC size:0x3D4 mapped:0x80662550
void starChanceVsScreen(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    s32 i;

    switch (g_GameLogic.gameStatusStep) {
    case STAR_CHANCE_VS_STEP_WAIT_FOR_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            if (g_GameLogic.playOverInd == 0 && chooseVsScreenSituation() == 0) {
                g_pCutsceneState->activeInd = FALSE;
                changeScene(SCENE_TRANSITION_FADE_IN, 6);
                camScript_releaseFov();
                SetGameStatus(GAME_STATUS_DEFAULT);
            } else {
                setDefaultInMemBall();
                setDefaultInMemPitcher();
                setDefaultInMemBatter();
                running_setDefaultRunners();
                setDefaultInMemFielder();
                setDefaultAIValues();
                g_Pitcher.playStartOfGameAnimation = 0;
                g_GameLogic.scoutFlag_VsScreenInd = 1;
                g_GameLogic.gameStatusStep = STAR_CHANCE_VS_STEP_START_CAMERA;
            }
        }
        break;
    case STAR_CHANCE_VS_STEP_START_CAMERA:
        vsScreenBegin(CUTSCENE_KIND_STAR_CHANCE_VS);
        if (g_GameLogic.playOverInd == 1) {
            camera_switchScene(CAM_SCENE_STAR_CHANCE_PLAY_OVER);
        } else {
            camera_switchScene(vsSituationCameraScenes[g_pCutsceneState->situation]);
        }
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = STAR_CHANCE_VS_STEP_PLAY_CUTSCENE;
        break;
    case STAR_CHANCE_VS_STEP_PLAY_CUTSCENE:
        cutscene_moveActorsToTargets();
        if (g_pCutsceneState->frame == 9) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
        }
        vsScreenAdvanceFrame();
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            setCharacterCastsShadow(i, 1);
        }
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A)) {
            if (g_pCutsceneState->frame < g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 1) && settings->GameModeSelected != GAME_TYPE_DEMO &&
                g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES) {
                g_pCutsceneState->frame = g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 2);
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
#if VERSION >= VERSION_JP // the demos finish in this step, not in one of its own
            g_GameLogic.gameStatusStep = STAR_CHANCE_VS_STEP_FINISH;
        }
        break;
    case STAR_CHANCE_VS_STEP_FINISH:
        vsScreen_finish();
        camScript_stop();
        camScript_releaseFov();
        SetGameStatus(GAME_STATUS_DEFAULT);
        break;
#else
            vsScreen_finish();
            camScript_stop();
            camScript_releaseFov();
            SetGameStatus(GAME_STATUS_DEFAULT);
        }
        break;
#endif
    }
}

// .text:0x000230D4 size:0x3E8 mapped:0x80662168
void vsScreenSetup_update(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    s32 i;

    switch (g_GameLogic.gameStatusStep) {
    case VS_SCREEN_SETUP_STEP_EXIT_WHEN_LOADED:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            vsScreen_finish();
            camScript_stop();
            camScript_releaseFov();
            SetGameStatus(GAME_STATUS_DEFAULT);
        }
        break;
    case VS_SCREEN_SETUP_STEP_START_CAMERA:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        vsScreenBegin(CUTSCENE_KIND_1);
        camera_switchScene(CAM_SCENE_STAR_CHANCE_SETUP1);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = VS_SCREEN_SETUP_STEP_PLAY_CUTSCENE;
        break;
    case VS_SCREEN_SETUP_STEP_PLAY_CUTSCENE:
        if (g_pCutsceneState->frame == 9) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
        }
        vsScreenAdvanceFrame();
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            setCharacterCastsShadow(i, 1);
        }
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A)) {
            if (g_pCutsceneState->frame < g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 1) && settings->GameModeSelected != GAME_TYPE_DEMO &&
                g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES) {
                g_pCutsceneState->frame = g_pCutsceneState->endFrame - (CUTSCENE_END_FADE_FRAMES + 2);
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
            vsScreen_finish();
            camScript_stop();
            camScript_releaseFov();
            SetGameStatus(GAME_STATUS_DEFAULT);
        }
        break;
    }
}

// .text:0x00022C20 size:0x4B4 mapped:0x80661CB4
void championshipScreen(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    StoredInningInfo *inning = &storedInningInfo;
    s32 i;

    switch (g_GameLogic.gameStatusStep) {
    case CHAMPIONSHIP_STEP_WAIT_FOR_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            minigameWinnerStars_stop();
#if VERSION >= VERSION_JP // the demos don't load the captain
            g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
            g_GameLogic.gameStatusStep = CHAMPIONSHIP_STEP_WAIT_FOR_CAPTAIN;
        }
        break;
    case CHAMPIONSHIP_STEP_WAIT_FOR_CAPTAIN:
        if (championshipScreen_loadCaptain()) {
#endif
            g_GameLogic.gameStatusStep = CHAMPIONSHIP_STEP_START_CAMERA;
        }
        break;
    case CHAMPIONSHIP_STEP_START_CAMERA:
        queueSceneMusic(-1);
        vsScreenBegin(CUTSCENE_KIND_CHAMPIONSHIP);
        {
            ChallengeState *tracker = &g_Challenge;

            if (inning->walkOffInning != 0) {
                camera_switchScene(championshipWalkOff_cameraSceneIDs[tracker->captain]);
            } else {
                camera_switchScene(championship_cameraSceneIDs[tracker->captain]);
            }
        }
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = CHAMPIONSHIP_STEP_PLAY_CUTSCENE;
        break;
    case CHAMPIONSHIP_STEP_PLAY_CUTSCENE:
        if (g_pCutsceneState->frame == 9) {
            changeScene(SCENE_TRANSITION_FADE_IN, CHAMPIONSHIP_FADE_FRAMES);
        }
        vsScreenAdvanceFrame();
        for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
            setCharacterCastsShadow(i, 1);
        }
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A) && g_pCutsceneState->frame < g_pCutsceneState->endFrame - (CHAMPIONSHIP_FADE_FRAMES + 1) &&
            settings->GameModeSelected != GAME_TYPE_DEMO) {
#if VERSION >= VERSION_JP // the demos can always skip the championship scene
            if (g_pCutsceneState->skipAllowedInd == 1 && g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES) {
#else
            if (g_GameLogic.framesInGameStatus_copy > CUTSCENE_SKIP_DELAY_FRAMES) {
#endif
                g_pCutsceneState->frame = g_pCutsceneState->endFrame - (CHAMPIONSHIP_FADE_FRAMES + 2);
                changeScene(SCENE_TRANSITION_FADE_OUT, CHAMPIONSHIP_FADE_FRAMES);
                sound_crowd_EffectsStruct.musicFadeState = 1;
                sound_crowd_EffectsStruct.musicFadeFrames = CHAMPIONSHIP_FADE_FRAMES;
            }
        } else if (g_pCutsceneState->frame == g_pCutsceneState->endFrame - (CHAMPIONSHIP_FADE_FRAMES + 1)) {
            changeScene(SCENE_TRANSITION_FADE_OUT, CHAMPIONSHIP_FADE_FRAMES);
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = CHAMPIONSHIP_FADE_FRAMES;
        }
        if (g_pCutsceneState->frame == g_pCutsceneState->endFrame) {
            g_GameLogic.gameStatusStep = CHAMPIONSHIP_STEP_WAIT_FOR_TRANSITION;
        }
        break;
    case CHAMPIONSHIP_STEP_WAIT_FOR_TRANSITION:
        if (sceneTransition.covered != 0) {
            vsScreen_finish();
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = CHAMPIONSHIP_STEP_EXIT_TO_MENU;
        }
        break;
    case CHAMPIONSHIP_STEP_EXIT_TO_MENU:
        g_GameLogic.exitingToMenu = 1;
        g_GameLogic.framesOfExitingToMenu = 1;
        break;
    }

#if VERSION >= VERSION_JP // the captain has no voice in the demos
    {
        int team = scoutState.humanTeam;
        int charID = inMemRoster[team][g_GameLogic.Team_CaptainRosterLoc[team]].stats.CharID;

        if (g_pCutsceneState->frame == FRAMES(CELEBRATION_VOICE_FRAME(characterStaticIndexes[charID].requirementRow, 3))) {
            playCharacterSound(charID, VOICE_NO_1);
        }
    }
#endif
}

// .text:0x00022C10 size:0x10 mapped:0x80661CA4
void versusScreen_emptyLoop(void) {
    s32 i;

    for (i = 13; i != 0; i--) {
    }
}

// .text:0x00022ABC size:0x154 mapped:0x80661B50
int vsScreen_getTyingRunThreat(void) {
#if VERSION >= VERSION_JP // the demos don't check which team leads
    GameScoresControlsStruct *scores = &g_Scores;
#endif
    int runners;
    BOOL trailing = DEMO_VALUE(-1, FALSE); // BUG: -1 also counts as trailing, so the demos always return 1 or 2

    runners = 0;
    if (g_Runners[1].rosterID != -1) {
        runners++;
    }
    if (g_Runners[2].rosterID != -1) {
        runners++;
    }
    if (g_Runners[3].rosterID != -1) {
        runners++;
    }
#if VERSION >= VERSION_JP
    if (__abs(scores->scoreDifference) <= 4 && runners == 3 &&
        scores->scores[g_GameLogic.battingTeamIsHome].total <=
            scores->scores[g_GameLogic.fieldingTeamIsHome].total) {
#else // the demos take the difference with its sign and don't check who leads
    if (g_Scores.scoreDifference <= 4 && runners == 3) {
#endif
        trailing = TRUE;
    }

    runners = 0;
    if (g_Runners[2].rosterID != -1) {
        runners++;
    }
    if (g_Runners[3].rosterID != -1) {
        runners++;
    }
#if VERSION >= VERSION_JP // the demos don't check which team leads, and a negative difference also passes
    if (__abs(scores->scoreDifference) <= runners && runners > 0 &&
        scores->scores[g_GameLogic.battingTeamIsHome].total <=
            scores->scores[g_GameLogic.fieldingTeamIsHome].total) {
#else
    if (g_Scores.scoreDifference <= runners && runners > 0) {
#endif
        trailing = TRUE;
    }

    if (trailing) {
        if (g_Batter.aiControlledInd != 0) {
            return 1;
        } else {
            return 2;
        }
    }
    return -1;
}

// .text:0x00022A20 size:0x9C mapped:0x80661AB4
BOOL vsScreen_isHumanTrailing(void) {
    if (g_Batter.aiControlledInd) {
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total <
            g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
            return FALSE;
        }
        return TRUE;
    }
    if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total <
        g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x00022948 size:0xD8 mapped:0x806619DC
void resetVsSituations(void) {
    s32 i;

    for (i = 0; i < VS_SITUATION_COUNT; i++) {
        vsSituations[i].usedThisGame = 0;
        vsSituations[i].usedThisInning = 0;
        vsSituations[i].captainsUsed = 0;
    }
    g_pCutsceneState->lastSituationRank = 0;
}

// .text:0x00022944 size:0x4 mapped:0x806619D8
void fn_3_22944(void) {
    return;
}

// .text:0x00022850 size:0xF4 mapped:0x806618E4
void resetVsSituationsForInning(void) {
    s32 i;

    for (i = 0; i < VS_SITUATION_COUNT; i++) {
        vsSituations[i].usedThisInning = 0;
        vsSituations[i].captainsUsed = 0;
    }
    g_pCutsceneState->lastSituationRank = 0;
}

// .text:0x0002281C size:0x34 mapped:0x806618B0
BOOL isActorAnimFinished(int index) {
    if (ANIM_OBJ(index) == NULL) {
        return TRUE;
    }
    return ANIM_OBJ(index)->framesLeft == 0;
}

// .text:0x0002273C size:0xE0 mapped:0x806617D0
BOOL isCaptainFielderAnimFinished(int unused) {
    s32 i;

    for (i = 0; i < 9; i++) {
        if (g_Fielders[i].rosterLocSkippingCap == 0) {
            if (ANIM_OBJ(i) == NULL) {
                return TRUE;
            }
            if (ANIM_OBJ(i)->framesLeft == 0) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

// .text:0x00021F14 size:0x828 mapped:0x80660FA8
BOOL chooseVsScreenSituation(void) {
    ChallengeState* tracker = &g_Challenge;
    GameInitVariables* settings = &g_d_GameSettings;
    ScoutState* scout = &scoutState;
    BOOL scoutMission = FALSE;
    BOOL ok;
    int i;
    int result;
    CutsceneState* state;
    s8 idx;

    if (settings->exhibitionMatchInd == 0) {
        if (tracker->opponentCaptain == CHALLENGE_CAPTAIN_BOWSER ||
#if VERSION >= VERSION_JP // the demos check for Bowser's last match, not for his place on the map
            tracker->currentNode == CHALLENGE_MAP_NODE_BOWSER_CAPTAIN) {
#else
            tracker->finalBowserMatch != 0) {
#endif
            scoutMission = FALSE;
        } else {
            scoutMission = decideScoutFlagMission();
        }
    }

    if (settings->exhibitionMatchInd == 0) {
        if (scoutMission) {
            if (scoutMissionTable[scout->scoutMissionID].starMission != 0) {
                g_pCutsceneState->situation = VS_SITUATION_CAPTAIN_MATCHUP;
                tracker->scoutMissionPending = 0;
                return TRUE;
            }
        }
        return FALSE;
    }

    g_pCutsceneState->situation = -1;
    for (i = 0; i < VS_SITUATION_COUNT; i++) {
        if (i == 45) {
            i = 45;
        }
        ok = TRUE;

        if (g_Scores.inningPhase != vsSituations[i].inningPhase) {
            if (vsSituations[i].inningPhase == INNING_PHASE_EARLY && g_Scores.inningPhase != INNING_PHASE_EARLY && g_Scores.inningPhase != INNING_PHASE_NONE) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase != INNING_PHASE_EARLY && (g_Scores.inningPhase == INNING_PHASE_EARLY || g_Scores.inningPhase == INNING_PHASE_NONE)) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase == INNING_PHASE_MIDDLE && g_Scores.inningPhase != INNING_PHASE_MIDDLE) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase != INNING_PHASE_MIDDLE && g_Scores.inningPhase == INNING_PHASE_MIDDLE) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase == INNING_PHASE_LATE && g_Scores.inningPhase != INNING_PHASE_LATE) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase != INNING_PHASE_LATE && g_Scores.inningPhase == INNING_PHASE_LATE) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase == INNING_PHASE_FINAL && g_Scores.inningPhase < INNING_PHASE_FINAL) {
                ok = FALSE;
            } else if (vsSituations[i].inningPhase != INNING_PHASE_FINAL && g_Scores.inningPhase >= INNING_PHASE_FINAL) {
                ok = FALSE;
            }
        }

        if (vsSituations[i].outs != -1 && g_BallsStrikesOuts.outs != vsSituations[i].outs) {
            ok = FALSE;
        }

        if (vsSituations[i].runnerOnFirst != -1) {
            if (vsSituations[i].runnerOnFirst == 1 && g_Runners[1].rosterID == -1) {
                ok = FALSE;
            } else if (vsSituations[i].runnerOnFirst == 0 && g_Runners[1].rosterID != -1) {
                ok = FALSE;
            }
        }
        if (vsSituations[i].runnerOnSecond != -1) {
            if (vsSituations[i].runnerOnSecond == 1 && g_Runners[2].rosterID == -1) {
                ok = FALSE;
            } else if (vsSituations[i].runnerOnSecond == 0 && g_Runners[2].rosterID != -1) {
                ok = FALSE;
            }
        }
        if (vsSituations[i].runnerOnThird != -1) {
            if (vsSituations[i].runnerOnThird == 1 && g_Runners[3].rosterID == -1) {
                ok = FALSE;
            } else if (vsSituations[i].runnerOnThird == 0 && g_Runners[3].rosterID != -1) {
                ok = FALSE;
            }
        }

        if (vsSituations[i].leadRequirement != -1) {
            result = vsScreen_getTyingRunThreat();
            if (vsSituations[i].leadRequirement == 0 && result != 0) {
                ok = FALSE;
            }
            if (vsSituations[i].leadRequirement == 1 && result != 1) {
                ok = FALSE;
            }
            if (vsSituations[i].leadRequirement == 2 && result != 2) {
                ok = FALSE;
            }
        }

        if (vsSituations[i].scoreOrder != -1) {
            result = vsScreen_isHumanTrailing();
            if (vsSituations[i].scoreOrder == 0 && result != 0) {
                ok = FALSE;
            } else if (vsSituations[i].scoreOrder == 1 && result != 1) {
                ok = FALSE;
            }
        }

        if (vsSituations[i].captainMatchup != -1) {
            if (vsSituations[i].captainMatchup == 1 && vsMatchupTable[g_Batter.charID][g_Pitcher.charID] == 0) {
                if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting] != g_Batter.charID ||
                    g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding] != g_Pitcher.charID) {
                    ok = FALSE;
                }
            } else if (vsSituations[i].captainMatchup == 0 &&
                       vsMatchupTable[g_Batter.charID][g_Pitcher.charID] == 1) {
                ok = FALSE;
            }
        }
        if (vsSituations[i].oncePerGame != -1 && vsSituations[i].oncePerGame != 0 && vsSituations[i].usedThisGame != 0) {
            ok = FALSE;
        }
        if (vsSituations[i].oncePerInning != -1 && vsSituations[i].oncePerInning != 0) {
            if (vsSituations[i].usedThisInning != 0) {
                if (vsSituations[i].captainMatchup == 1 && vsMatchupTable[g_Batter.charID][g_Pitcher.charID] == 1) {
                    if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting] == g_Batter.charID &&
                        g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding] == g_Pitcher.charID) {
                        if (vsSituations[i].captainsUsed != 0) {
                            ok = FALSE;
                        }
                    } else {
                        ok = FALSE;
                    }
                } else {
                    ok = FALSE;
                }
            } else if (g_pCutsceneState->lastSituationRank >= vsSituations[i].priority) {
                ok = FALSE;
            }
        }
        if (ok) {
            g_pCutsceneState->situation = i;
        }
    }
    state = g_pCutsceneState;
    idx = state->situation;
    if (idx != -1) {
        if (!settings->exhibitionMatchInd && vsSituationExhibitionOnly[idx] == 1) { // never true here: the table loop above only runs in exhibition games
            state->situation = -1;
            return FALSE;
        }
        if (vsSituations[idx].oncePerGame == 1) {
            vsSituations[idx].usedThisGame = 1;
        }
        if (vsSituations[state->situation].oncePerInning == 1) {
            vsSituations[state->situation].usedThisInning = 1;
            if (vsSituations[state->situation].captainMatchup == 1 &&
                vsMatchupTable[g_Batter.charID][g_Pitcher.charID] == 1) {
                if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting] == g_Batter.charID &&
                    g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding] == g_Pitcher.charID) {
                    vsSituations[state->situation].captainsUsed = 1;
                }
                g_MatchHudState[MATCH_HUD_VS_MATCHUP] = 1;
                g_MatchHudState[MATCH_HUD_VS_MATCHUP_PITCHER] = g_Pitcher.rosterID;
            }
        }
        state->lastSituationRank = vsSituations[state->situation].priority;
        return TRUE;
    }
    return FALSE;
}

// .text:0x00021DE4 size:0x130 mapped:0x80660E78
// Keeps the last picture of the scene before on screen for holdPictureFrames.
void cutscene_holdPictureTask(void) {
    VsFadeItem *item = (VsFadeItem *)currentDrawingItem;

    switch (holdPictureTaskState) {
    case HOLD_PICTURE_STATE_CAPTURE:
        item->frame = 0;
        item->alpha = 0xFF;
        screenBlurState.flags = UI_BLUR_CAPTURE_ONCE | UI_BLUR_TINT;
        screenBlurState.scale = 1.0f;
        screenBlurState.textureHeight = GAME_SCREEN_HEIGHT;
        screenBlurState.repeat = 1;
        screenBlurState.textMode = 0;
        screenBlurState.red = 0xFF;
        screenBlurState.green = 0xFF;
        screenBlurState.blue = 0xFF;
        screenBlurState.alpha = 0xFF;
        holdPictureTaskState = holdPictureTaskState + 1;
        break;
    case HOLD_PICTURE_STATE_HOLD:
        screenBlurState.flags = UI_BLUR_TINT;
        screenBlurState.scale = 1.0f;
        screenBlurState.textureHeight = GAME_SCREEN_HEIGHT;
        screenBlurState.repeat = 1;
        screenBlurState.textMode = 0;
        screenBlurState.red = 0xFF;
        screenBlurState.green = 0xFF;
        screenBlurState.blue = 0xFF;
        screenBlurState.alpha = 0xFF;
        item->frame = item->frame + 1;
        if (FADE_CAMERA_SCRIPT->holdPictureFrames <= item->frame) {
            FADE_CAMERA_SCRIPT->holdPictureActive = 0;
            removeCurrentDrawingItem();
            holdPictureTaskState = HOLD_PICTURE_STATE_CAPTURE;
        }
        break;
    case 2:
        break;
    }
}

// .text:0x00021C90 size:0x154 mapped:0x80660D24
// Fades the last picture of the scene before out over the new one.
void cutscene_crossfadeTask(void) {
    VsFadeItem *item = (VsFadeItem *)currentDrawingItem;

    switch (crossfadeTaskState.state) {
    case CROSSFADE_STATE_CAPTURE:
        item->frame = 0;
        item->alpha = 0xFF;
        screenBlurState.flags = UI_BLUR_CAPTURE_ONCE | UI_BLUR_TINT;
        screenBlurState.scale = 1.0f;
        screenBlurState.textureHeight = GAME_SCREEN_HEIGHT;
        screenBlurState.repeat = 1;
        screenBlurState.textMode = 0;
        screenBlurState.red = 0xFF;
        screenBlurState.green = 0xFF;
        screenBlurState.blue = 0xFF;
        screenBlurState.alpha = item->alpha;
        crossfadeTaskState.state = crossfadeTaskState.state + 1;
        break;
    case CROSSFADE_STATE_FADE:
        screenBlurState.flags = UI_BLUR_TINT;
        screenBlurState.scale = 1.0f;
        screenBlurState.textureHeight = GAME_SCREEN_HEIGHT;
        screenBlurState.repeat = 1;
        screenBlurState.textMode = 0;
        screenBlurState.red = 0xFF;
        screenBlurState.green = 0xFF;
        screenBlurState.blue = 0xFF;
        screenBlurState.alpha = item->alpha;
        item->frame = item->frame + 1;
        if (FADE_CAMERA_SCRIPT->crossfadeFrames <= item->frame) {
            FADE_CAMERA_SCRIPT->crossfadeActive = 0;
            removeCurrentDrawingItem();
            crossfadeTaskState.state = CROSSFADE_STATE_CAPTURE;
        } else {
            item->alpha = 0xFF - (item->frame * 0xFF) / FADE_CAMERA_SCRIPT->crossfadeFrames;
        }
        break;
    case 2:
        break;
    }
}
