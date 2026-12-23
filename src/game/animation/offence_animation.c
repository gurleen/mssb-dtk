#include "game/animation/offence_animation.h"
#include "game/hud/match_hud_state.h"
#include "game/minigame/minigame_fielder_anim.h"
#include "game/batting/star_hit_sprites.h"
#define REP_HEADER_DATA_FN getRepHeaderData_offenceAnimation
#include "header_rep_data.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "HugeAnimStruct.h"
#include "game/animation/animation_init.h"
#include "game/ball/ball_visuals.h"
#include "game/camera/cutscene_state.h"
#include "game/match_setup/character_constants.h"
#include "main/effects/hand_foot_effects.h"


#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

// .text:0x0006C4D0 size:0x384 mapped:0x806AB564
void animateOffence(void) {
    AnimObject* runnerObj;
    int i;
    E(s8, CHAR_ID) charId;

    if (hugeAnimStruct.loadState != FALSE) {
        hideAllRunnerModels();
        return;
    }

    if (g_GameLogic.gameStatus != GAME_STATUS_DEFAULT && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT &&
        g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL && g_GameLogic.gameStatus != GAME_STATUS_TRANSITION &&
        g_GameLogic.gameStatus != GAME_STATUS_STAR_CHANCE_VS) {
        hideAllRunnerModels();
        if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {
            minigameUpdateResultsScene();
        }
        return;
    }

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_PITCHING) {
        hideAllRunnerModels();
        return;
    }

    for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
        runnerObj = ANIM_OBJ(i + ACTOR_SLOT_BATTER);
        if (runnerObj == NULL) {
            continue;
        }
        runnerObj->terrain = g_Runners[i].runnerTerrainUnderfoot;
        if (i == 0) {
            runnerObj->firstRunner = TRUE;
        }
        if (g_Runners[i].runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_ARRIVED) {
            runnerObj->displayState = FALSE;
            continue;
        }
        if (i == 0 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
            charId = runnerObj->charId;
            if (charId == CHAR_ID_PETEY) {
                if (takePeteyHitByPitch(TRUE)) {
                    fn_3_6A254();
                }
            } else if (charId == CHAR_ID_DRYBONES_GRAY || charId == CHAR_ID_DRYBONES_GREEN ||
                       charId == CHAR_ID_DRYBONES_RED || charId == CHAR_ID_DRYBONES_BLUE) {
                runnerObj->displayState = 2;
                if (takeDryBonesHitByPitch(TRUE)) {
                    dryBonesHitByPitch_start(runnerObj->charId);
                }
                continue;
            }
        }
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_NONE || g_Runners[i].rosterID < 0) {
            runnerObj->displayState = FALSE;
        } else if (g_Runners[i].runningToDugoutStage == RUNNING_TO_DUGOUT_STAGE_ARRIVED) {
            runnerObj->displayState = FALSE;
        } else {
            runnerObj->displayState = TRUE;
            runnerObj->pos.x = g_Runners[i].position.x;
            runnerObj->pos.y = g_Runners[i].position.y;
            runnerObj->pos.z = g_Runners[i].position.z;
            runnerObj->rotation.x = 0.0f;
            runnerObj->rotation.y = g_Runners[i].runningAngle;
            runnerObj->rotation.z = 0.0f;
        }
        if (g_Stats.replayInd != FALSE) {
            runnerObj->displayState = g_pCutsceneState->visibleInd[i];
        } else if (runnerHiddenAtBat[i] != FALSE && g_GameLogic.sceneID != SCENE_ID_REPLAY_AT_BAT &&
                   g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_BASERUNNING &&
                   (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT ||
                    g_GameLogic.gameStatus == GAME_STATUS_DEFAULT ||
                    g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY ||
                    g_GameLogic.sceneID == SCENE_ID_AT_BAT)) {
            runnerObj->displayState = FALSE;
        }
    }
}

// .text:0x0006C4CC size:0x4
void fn_3_6C4CC(void) {
}

// .text:0x0006C454 size:0x78
void hideAllRunnerModels(void) {
    int i;

    for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
        if (ANIM_OBJ(i + ACTOR_SLOT_BATTER) != NULL) {
            ANIM_OBJ(i + ACTOR_SLOT_BATTER)->displayState = FALSE;
        }
    }
    hideBallModels17To20();
    AnimBlr();
}

// .text:0x0006C42C size:0x28
void fn_3_6C42C(void) {
    BALL_MODELS[4].visible = FALSE;
    *(s16*)&g_MatchHudState[0x90] = -1;
}

// .text:0x0006C428 size:0x4
void emptyFunction(void) {
}

// .text:0x0006C410 size:0x18
void hideBallModel4(void) {
    BALL_MODELS[4].visible = FALSE;
}
