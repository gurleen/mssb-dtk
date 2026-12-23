#define REP_HEADER_DATA_FN getRepHeaderData_rep_1C68
#include "header_rep_data.h"
#include "game/practice/baserunning_practice.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/practice/guided_practice.h"
#include "game/practice/practice_menu.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/transition_init.h"
#include "game/animation/animation_dispatch.h"
#include "game/pitching/pitcher_stamina.h"
#include "main/ui/scene_transition.h"
#include "HugeAnimStruct.h"
#include "game/match_setup/match_transitions.h"
#include "game/math/saturating_increment.h"
#include "game/hud/match_hud_state.h"
#include "main/model/model.h"


void baseRunningPracticeControl(void) {
    switch (g_Practice.tutorialState) {
    case TUTORIAL_STATE_LOADING:
        baserunningPracticeSetup();
        break;
    case TUTORIAL_STATE_DEMONSTRATION:
        baserunningPracticeRunFrame();
        break;
    case TUTORIAL_STATE_HANDING_OVER:
        if (setUpPlayerTryingSkill() == 0) {
            baserunningPracticeRunFrame();
        } else {
            practiceStartGuidedMessage(g_Practice.practiceLevel + PRACTICE_TYPE_BASERUNNING * GUIDED_MESSAGE_SETS_PER_TYPE, 0);
            SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        }
        break;
    case TUTORIAL_STATE_PLAYER_CONTROL:
        baserunningPracticeRunFrame();
        break;
    }
}

void baserunningPracticeResetTutorialState(void) {
    g_Practice._1E8 = TRUE;
    g_Practice._1E9 = TRUE;
    g_Practice._1EA = FALSE;
    g_Practice._1EB = FALSE;
    g_Practice._1E7 = FALSE;
    setTutorialState(TUTORIAL_STATE_LOADING);
}

void fn_3_B777C(int value) {
    g_Practice._1E5 = value;
    g_Practice.unused_playCounts[2] = 0;
}

void baserunningPracticeSetup(void) {
    int i;

    switch (g_Practice.practiceState) {
    case PRACTICE_STATE_0:
        g_GameLogic.currentBatterPerTeam[0] = 1;
        g_GameLogic.currentBatterPerTeam[1] = 1;
        hugeAnimStruct.pitchOnlyMode = 0;
        for (i = 0; i < ARRAY_COUNT(g_Practice.baserunningActiveRunners); i++) {
            g_Practice.baserunningActiveRunners[i] = baserunningPractice_activeRunners[g_Practice.practiceLevel * BASERUNNING_PRACTICE_RUNNER_COUNT + i];
        }
        practiceSetupRunnerStatus();
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
        highLevelSimulationFlag[2] = 0;
        g_Practice.characterLoadStarted = FALSE;
        updatePracticeTransitionState(PRACTICE_STATE_1);
        break;
    case PRACTICE_STATE_1:
        if (loadRunnerActors() != 0) {
            updatePracticeTransitionState(PRACTICE_STATE_4);
        }
        break;
    case PRACTICE_STATE_4:
        if (practice_loadCharacterVoices() != 0) {
            updatePracticeTransitionState(PRACTICE_STATE_7);
        }
        break;
    case PRACTICE_STATE_7:
        practice_finishLoading();
        practice_resetInstructionState();
#if VERSION >= VERSION_EU
        if (g_System.is50Hz) {
            g_Practice.commandList = practice_instructions_baserunningPtrs_50hz[g_Practice.practiceLevel];
        } else {
            g_Practice.commandList = practice_instructions_baserunningPtrs[g_Practice.practiceLevel];
        }
#else
        g_Practice.commandList = practice_instructions_baserunningPtrs[g_Practice.practiceLevel];
#endif
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        setTutorialState(TUTORIAL_STATE_DEMONSTRATION);
        break;
    }
}

void baserunningPracticeRunFrame(void) {
    s16 endFrame;

    g_GameLogic.hudElementLoadingInd = FALSE;
    SATURATING_INCREMENT(g_Ball.totalFramesAtPlay);
    if (g_Practice.completionMenuActive != 0) {
        practice_updateCompletionMenu();
        return;
    }
    if (practice_updateGuidedMessage() != 0) {
        running_main();
        return;
    }
    if (g_Practice.instructionNumber >= 0) {
        practice_giveAndDemonstrateInstructions();
        if (g_Practice.skipPracticeFrameInd != 0 || g_Practice.tutorialState == TUTORIAL_STATE_HANDING_OVER) {
            return;
        }
    } else if (baserunningPracticeUpdateCompletion()) {
        return;
    }

    SATURATING_INCREMENT_U16(g_Practice.frames_sinceMovedToFromMenu);

    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_DEFAULT:
        practiceNewBatter();
        g_BallsStrikesOuts.storedOuts = g_BallsStrikesOuts.outs;
        g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0] = -1;
        g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1] = -1;
        g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[2] = -1;
        g_BallsStrikesOuts.GameControls_StrikeBallBitVector = g_BallsStrikesOuts.balls + (g_BallsStrikesOuts.strikes << 4);
        g_BallsStrikesOuts.howRunnerReachedBase = REACHED_BASE_TBD;
        g_Ball.totalFramesAtPlay = 0;
        g_FieldingLogic.playOverInd = FALSE;
        g_FieldingLogic.framesSincePlayEnded = 0;
        g_FieldingLogic.unused_always0__ = 0;
        g_FieldingLogic.hasProcessedFoulBall = FALSE;
        g_FieldingLogic.canEndPlayOnLooseBallInd = FALSE;
        g_FieldingLogic.always0_suppressErrorInd = 0;
        g_RunningLogic.predictedHomeRunInd = 0;
        g_GameLogic.playersResetPending = FALSE;
        g_GameLogic.playersJustReset = FALSE;
        g_Practice.always0_pitcherMayWindUpInd = 0;
        g_Practice._1ED = 0;
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        SetGameStatus(GAME_STATUS_LIVE_BALL);
        resetPlayHudFlags();
        break;
    case GAME_STATUS_LIVE_BALL:
        if (g_Practice.instructionNumber < 0 && practice_checkForPause() != 0) {
            break;
        }
        running_main();
        if (g_Practice.instructionNumber >= 0) {
            if (g_Practice.allowPlayToEndIndicator != 0) {
                endFrame = FRAMES(60);
            } else {
                g_FieldingLogic.playOverCounter = 0;
                break;
            }
        } else {
            if (g_Runners[1].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                g_Practice.goalReachedInd = TRUE;
            }
            break;
        }
        SATURATING_INCREMENT(g_FieldingLogic.playOverCounter);
        if (g_FieldingLogic.playOverCounter >= endFrame) {
            g_Practice.allowPlayToEndIndicator = FALSE;
            g_GameLogic.playersResetPending = TRUE;
            g_GameLogic.playersJustReset = TRUE;
            trackLastPitchInfo();
            SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        } else if (g_FieldingLogic.playOverCounter == endFrame - 6) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        running_resetRunnersAfterFoulBall();
        clearVsMatchupFlag();
        g_BallsStrikesOuts.strikes = 0;
        g_BallsStrikesOuts.balls = 0;
        g_GameLogic.gameStatusStep = TRANSITION_CALCULATION_TYPE_1;
        g_GameLogic.playersResetPending = TRUE;
        g_GameLogic.playersJustReset = TRUE;
        practiceNewBatter();
        g_BallsStrikesOuts.storedOuts = g_BallsStrikesOuts.outs;
        g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0] = -1;
        g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1] = -1;
        g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[2] = -1;
        g_BallsStrikesOuts.GameControls_StrikeBallBitVector = g_BallsStrikesOuts.balls + (g_BallsStrikesOuts.strikes << 4);
        g_BallsStrikesOuts.howRunnerReachedBase = REACHED_BASE_TBD;
        g_Ball.totalFramesAtPlay = 0;
        g_FieldingLogic.playOverInd = FALSE;
        g_FieldingLogic.framesSincePlayEnded = 0;
        g_FieldingLogic.unused_always0__ = 0;
        g_FieldingLogic.hasProcessedFoulBall = FALSE;
        g_FieldingLogic.canEndPlayOnLooseBallInd = FALSE;
        g_FieldingLogic.always0_suppressErrorInd = 0;
        g_RunningLogic.predictedHomeRunInd = 0;
        g_GameLogic.playersResetPending = FALSE;
        g_GameLogic.playersJustReset = FALSE;
        g_Practice.always0_pitcherMayWindUpInd = 0;
        g_Practice._1ED = 0;
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        SetGameStatus(GAME_STATUS_LIVE_BALL);
        resetPlayHudFlags();
        resetAndRunAnimations(0);
        break;
    }
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    g_BallsStrikesOuts.outs = 0;
}

BOOL baserunningPracticeUpdateCompletion(void) {
    if (g_Practice.pauseMenuLoading != 0) {
        return FALSE;
    }
    if (g_Practice.goalReachedInd == 0) {
        return FALSE;
    }
    if (g_HudEventQueue.currentEvent != HUD_BANNER_NONE) {
        return FALSE;
    }
    g_Practice.frames_sincePracticeCompleted++;
    if (g_Practice.frames_sincePracticeCompleted > 150) {
        if (g_Practice.levelCompleted[g_Practice.selectedPracticeType][g_Practice.practiceLevel] == 0) {
            g_Practice.progressNeedsSave = TRUE;
            g_Practice.levelCompleted[g_Practice.selectedPracticeType][g_Practice.practiceLevel] = TRUE;
            g_SaveMirror.levelCompleted[g_Practice.selectedPracticeType][g_Practice.practiceLevel] = TRUE;
        }
        g_Practice.completionMenuActive = TRUE;
        practiceResetPauseMenuState();
        practiceStartGuidedMessage(g_Practice.practiceLevel + PRACTICE_TYPE_BASERUNNING * GUIDED_MESSAGE_SETS_PER_TYPE, 1);
        return TRUE;
    }
    return FALSE;
}
