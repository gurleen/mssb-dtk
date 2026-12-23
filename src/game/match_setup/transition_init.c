#include "game/match_setup/transition_init.h"
#include "game/hud/match_hud_state.h"
#include "game/ball/ball_visuals.h"
#include "game/animation/defence_animation.h"
#include "game/animation/offence_animation.h"
#include "game/match_setup/match_transitions.h"
#include "game/batting/star_hit_sprites.h"
#include "game/practice/practice_scene.h"
#include "game/match_setup/match_scene.h"
#include "game/animation/animation_dispatch.h"
#define REP_HEADER_DATA_FN getRepHeaderData_transitionInit
#include "header_rep_data.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "HugeAnimStruct.h"
#include "game/animation/animation_init.h"
#include "game/camera/cutscene_state.h"
#include "game/stadium/stadium_framework.h"
#include "game/minigame/minigame_fielder_anim.h"


#define TRANSITION_OBJECT_COUNT 13

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])


// .text:0x0006C1D8 size:0x238 mapped:0x806AB26C
void graphicsFunction_nonMiniGame(void) {
    GameInitVariables* settings;
    u8 status;
    u8 mode;

    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_LOAD_GAME) {
        return;
    }
    settings = &g_d_GameSettings;
    mode = settings->GameModeSelected;
    if (mode == GAME_TYPE_PRACTICE && g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU &&
        g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
        practice_showOnlySelectedCharacter();
    } else if (status != GAME_STATUS_GAME_START_MOVIE && hugeAnimStruct.drawMode != HUGE_ANIM_DRAW_OFF) {

        if (g_pCutsceneState->activeInd != 0) {
            syncAnimObjectsToFieldersAndRunners();
        } else if (((u8)(status - GAME_STATUS_PAUSED) <= 1 ||
                    g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU ||
                    g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_LOAD_PRACTICE_SCREEN ||
                    (mode == GAME_TYPE_PRACTICE && g_Practice.tutorialState == TUTORIAL_STATE_LOADING)) &&
                   !(mode == GAME_TYPE_TOY_FIELD && status == GAME_STATUS_PAUSED)) {
            hideBallModels();
            hideAllFielderModels();
            hideAllRunnerModels();
            hideBallModel4();
            g_HudEventQueue.currentEvent = HUD_BANNER_NONE;
        } else {
            ballAnimations();
            displayBallTrail();
            animateDefence();
            animateOffence();
            emptyFunction();
            animateShadows_nonBall();
            updateAtBatEffects();
        }
    }
    if (settings->GameModeSelected == GAME_TYPE_PRACTICE) {
        animatePracticeScene();
    } else {
        animateMatchScene();
    }
}

// .text:0x0006C150 size:0x88 mapped:0x806AB1E4
void initMatchAnimationState(void) {
    MATCH_HUD_S16(MATCH_HUD_LOAD_BATTER_CHAR) = -1;
    MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR) = -1;
    MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR_2) = -1;
    ballVisuals_resetStarTypeAndTrail();
    resetPlayAnimationStates();
    initMatchHud();
    if (g_d_GameSettings.minigamesEnabled) {
        hugeAnimStruct.stadiumVisible = 0;
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_SCENE;
        hugeAnimStruct.stadiumVisible = 1;
    }
}

// .text:0x0006C13C size:0x14 mapped:0x806AB1D0
void clearInningOverBannerFlag(void) {
    g_Scores.sideRetiredBannerQueued = 0;
}

// .text:0x0006C108 size:0x34 mapped:0x806AB19C
void clearVsMatchupFlag(void) {
    fn_3_B93C8(1);
    g_MatchHudState[MATCH_HUD_VS_MATCHUP] = 0;
}

// .text:0x0006C0E0 size:0x28 mapped:0x806AB174
void resetPlayHudFlags(void) {
    MATCH_HUD_S16(0x90) = -1;
    MATCH_HUD_S16(0x92) = 0;
    g_MatchHudState[MATCH_HUD_OUT_BANNERS] = 0;
#if VERSION >= VERSION_JP // not in the demos
    g_MatchHudState[MATCH_HUD_TOY_FIELD_SIDE_OVER_QUEUED] = 0;
    g_MatchHudState[MATCH_HUD_SCOUT_COUNTDOWN_SHOWN] = 0;
#endif
}

// .text:0x0006C000 size:0xE0 mapped:0x806AB094
void practice_showOnlySelectedCharacter(void) {
    int i;
    AnimObject* obj;

    hugeAnimStruct._2D68 = -1;
    for (i = 0; i < TRANSITION_OBJECT_COUNT; i++) {
        if (ANIM_OBJ(i) != NULL) {
            ANIM_OBJ(i)->displayState = 0;
        }
    }
    if (g_Practice.practiceState != PRACTICE_STATE_6 && g_Practice.practiceState > PRACTICE_STATE_1) {
        obj = ANIM_OBJ(ACTOR_SLOT_BATTER);
        if (obj != NULL && g_Minigame.charLoadPending[0] == 0 && (s8)g_Minigame.selectSlots[0].loadedCharID >= 0 &&
#if VERSION >= VERSION_JP // the demos don't wait for the character to be ready
            (s8)g_Minigame.selectSlots[0].charReadyInd != 0 &&
#endif
            (s8)g_Minigame.selectSlotState[0] >= 0) {
            obj->displayState = 1;
            obj->pos.x = charSelectFielderPositions[0][0];
            obj->pos.y = -charSelectFielderPositions[0][1];
            obj->pos.z = charSelectFielderPositions[0][2];
            obj->rotation.x = 0.0f;
            obj->rotation.y = 0.0f;
            obj->rotation.z = 0.0f;
        }
    }
}

// .text:0x0006BEA4 size:0x15C mapped:0x806AAF38
void syncAnimObjectsToFieldersAndRunners(void) {
    int i;
    AnimObject* obj;
    InMemRunnerType* runner;

    hideBallModels();
    hideAllFielderModels();
    hideAllRunnerModels();
    g_HudEventQueue.currentEvent = HUD_BANNER_NONE;
    for (i = 0; i < TRANSITION_OBJECT_COUNT; i++) {
        if (g_pCutsceneState->setupEntry[i] < 0) {
            continue;
        }
        obj = ANIM_OBJ(i);
        if (obj == NULL) {
            continue;
        }
        obj->displayState = g_pCutsceneState->visibleInd[i];
        if (i <= 8) {
            g_pCutsceneState->setupAppliedInd[i] = 0;
            if (g_Fielders[i].rosterLocation != -1) {
                obj->pos.x = g_Fielders[i].pos.x;
                obj->pos.y = g_Fielders[i].pos.y;
                obj->pos.z = g_Fielders[i].pos.z;
                obj->rotation.y = g_Fielders[i].desiredMovementDirection;
            }
        } else if (i <= 12) {
            runner = &g_Runners[i - ACTOR_SLOT_BATTER];
            g_pCutsceneState->setupAppliedInd[i] = 0;
            if (runner->rosterID != -1) {
                obj->pos.x = runner->position.x;
                obj->pos.y = runner->position.y;
                obj->pos.z = runner->position.z;
                obj->rotation.y = runner->runningAngle;
            }
        }
        obj->rotation.x = 0.0f;
        obj->rotation.z = 0.0f;
    }
}
