#define REP_HEADER_DATA_FN getRepHeaderData_runnerItems
#include "header_rep_data.h"
#include "game/hud/runner_items.h"
#include "game/animation/animation_init.h"
#include "game/camera/camera.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "game/camera/cutscene_state.h"
#include "main/system/scene_task_list.h"
#include "HugeAnimStruct.h"


/* The drawing-script node in currentDrawingItem, with the fields this file uses. */
typedef struct RunnerDrawingNode {
    /*0x00*/ u8 _00[0x0C];
    /*0x0C*/ struct RunnerDrawingNode *parent;
    /*0x10*/ s16 done; // set on the parent when this node finishes
    /*0x12*/ u8 _12[0x18 - 0x12];
    /*0x18*/ s16 framesLeft;
    /*0x1A*/ u8 _1A[0x22 - 0x1A];
    /*0x22*/ s16 state;
} RunnerDrawingNode;

// States of RunnerDrawingNode.state in fn_3_21BDC: wait a fixed number of frames, then tell the parent.
typedef enum _TIMED_WAIT_STATE {
    TIMED_WAIT_STATE_START,
    TIMED_WAIT_STATE_COUNTING,
    TIMED_WAIT_STATE_FINISHED
} TIMED_WAIT_STATE;

// States of RunnerDrawingNode.state in homeRunTrot_shakeCameraOnFootsteps.
typedef enum _HOME_RUN_TROT_SHAKE_STATE {
    HOME_RUN_TROT_SHAKE_STATE_START,
    HOME_RUN_TROT_SHAKE_STATE_DELAY,
    HOME_RUN_TROT_SHAKE_STATE_SHAKING,
    HOME_RUN_TROT_SHAKE_STATE_FINISH
} HOME_RUN_TROT_SHAKE_STATE;

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

// .text:0x00021C7C size:0x14
void cutscene_setActorDisplayState(int slot, int value) {
    g_pCutsceneState->visibleInd[slot] = value;
}

// .text:0x00021BDC size:0xA0
void fn_3_21BDC(void) {
    RunnerDrawingNode *node = (RunnerDrawingNode *)currentDrawingItem;

    switch (node->state) {
    case TIMED_WAIT_STATE_START:
        node->state = TIMED_WAIT_STATE_COUNTING;
        node->framesLeft = 0x5A; // 90 frames
        break;
    case TIMED_WAIT_STATE_COUNTING:
        if (node->framesLeft-- == 0) {
            node->state = TIMED_WAIT_STATE_FINISHED;
        }
        break;
    case TIMED_WAIT_STATE_FINISHED:
        node->parent->done = 1;
        removeCurrentDrawingItem();
        node->state = TIMED_WAIT_STATE_START;
        break;
    }
}

// .text:0x00021AA8 size:0x134
void homeRunTrot_shakeCameraOnFootsteps(void) {
    RunnerDrawingNode *node = (RunnerDrawingNode *)currentDrawingItem;
    InMemRunnerType *runner = &g_Runners[0];
    AnimObject *obj = ANIM_OBJ(9);

    switch (node->state) {
    case HOME_RUN_TROT_SHAKE_STATE_START:
        if (runner->charID == CHAR_ID_DK || runner->charID == CHAR_ID_BOWSER) {
            node->state = HOME_RUN_TROT_SHAKE_STATE_DELAY;
        } else {
            node->state = HOME_RUN_TROT_SHAKE_STATE_FINISH;
        }
        break;
    case HOME_RUN_TROT_SHAKE_STATE_DELAY:
        if (node->framesLeft-- == 0) {
            node->state = HOME_RUN_TROT_SHAKE_STATE_SHAKING;
        }
        break;
    case HOME_RUN_TROT_SHAKE_STATE_SHAKING:
        if ((obj->footLanded & 2) || (obj->footLanded & 1)) {
            camera_startShake();
        }
        if (g_pCutsceneState->shakeCameraInd == 0) {
            node->state = HOME_RUN_TROT_SHAKE_STATE_FINISH;
        }
        break;
    case HOME_RUN_TROT_SHAKE_STATE_FINISH:
        camera_stopShake();
        g_pCutsceneState->shakeCameraInd = 0;
        ((RunnerDrawingNode *)currentDrawingItem)->parent->done = 1;
        removeCurrentDrawingItem();
        node->state = HOME_RUN_TROT_SHAKE_STATE_START;
        break;
    }
}

// .text:0x000219CC size:0xDC
void assignFielderRosterSlotsSkippingCaptain(void) {
    int i;
    int count = 0;
    GameInitVariables *settings = &g_d_GameSettings;
    GameControlsStruct *game = &g_GameLogic;
    InMemFielder *fielder;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        if (game->Team_CaptainRosterLoc[settings->humanTeamNumber] == ANIM_OBJ(i)->rosterLoc) {
            fielder->rosterLocSkippingCap = 0;
        } else {
            fielder->rosterLocSkippingCap = ++count;
        }
    }
}
