#define REP_HEADER_DATA_FN getRepHeaderData_pitchingPractice
#include "game/practice/pitching_practice.h"
#include "header_rep_data.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "game/practice/guided_practice.h"
#include "game/practice/practice_menu.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/transition_init.h"
#include "game/animation/animation_dispatch.h"
#include "game/ball/ball_physics.h"
#include "game/match_setup/at_bat_setup.h"
#include "game/match_setup/match_loading.h"
#include "game/pitching/pitcher.h"
#include "game/pitching/pitcher_stamina.h"
#include "game/batting/batter.h"
#include "game/baserunning/runner.h"
#include "game/fielding/fielder.h"
#include "game/match_setup/roster_init.h"
#include "game/math/saturating_increment.h"
#include "main/ui/scene_transition.h"
#include "HugeAnimStruct.h"
#include "main/model/model.h"
#include "game/hud/match_hud_state.h"


// .text:0x000B6F6C size:0x110
void baserunningPracticePrepareNextPlay(void) {
    running_resetRunnersAfterFoulBall();
    clearVsMatchupFlag();
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    g_GameLogic.gameStatusStep = TRANSITION_CALCULATION_TYPE_1;
    g_GameLogic.playersResetPending = TRUE;
    g_GameLogic.playersJustReset = TRUE;
    baserunningPracticeBeginPlay();
    resetAndRunAnimations(0);
}

// .text:0x000B6E98 size:0xD4
void baserunningPracticeBeginPlay(void) {
    practiceNewBatter();
    g_BallsStrikesOuts.storedOuts = g_BallsStrikesOuts.outs;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0] = -1;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1] = -1;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[2] = -1;
    g_BallsStrikesOuts.GameControls_StrikeBallBitVector = g_BallsStrikesOuts.balls + (g_BallsStrikesOuts.strikes << 4);
    g_BallsStrikesOuts.howRunnerReachedBase = 0;
    g_Ball.totalFramesAtPlay = 0;
    g_FieldingLogic.playOverInd = 0;
    g_FieldingLogic.framesSincePlayEnded = 0;
    g_FieldingLogic.unused_always0__ = 0;
    g_FieldingLogic.hasProcessedFoulBall = 0;
    g_FieldingLogic.canEndPlayOnLooseBallInd = 0;
    g_FieldingLogic.always0_suppressErrorInd = 0;
    g_RunningLogic.predictedHomeRunInd = 0;
    g_GameLogic.playersResetPending = 0;
    g_GameLogic.playersJustReset = 0;
    g_Practice.always0_pitcherMayWindUpInd = 0;
    g_Practice._1ED = 0;
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_LIVE_BALL);
    resetPlayHudFlags();
}

// .text:0x000B6D80 size:0x118
void practiceRunning_runFrame(void) {
    if (g_Practice.instructionNumber < 0) {
        if (practice_checkForPause() != 0) {
            return;
        }
    }
    running_main();
    practiceRunning_checkPlayEnd();
}

// .text:0x000B6C9C size:0xE4
void practiceRunning_checkPlayEnd(void) {
    s16 endFrame;

    if (g_Practice.instructionNumber >= 0) {
        if (g_Practice.allowPlayToEndIndicator != FALSE) {
            endFrame = FRAMES(60);
        } else {
            g_FieldingLogic.playOverCounter = 0;
            return;
        }
    } else {
        if (g_Runners[1].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            g_Practice.goalReachedInd = TRUE;
        }
        return;
    }
    SATURATING_INCREMENT(g_FieldingLogic.playOverCounter);
    if (g_FieldingLogic.playOverCounter >= endFrame) {
        practice_endPlay();
    } else if (g_FieldingLogic.playOverCounter == endFrame - 6) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
}

// .text:0x000B6C50 size:0x4C
void practice_endPlay(void) {
    g_Practice.allowPlayToEndIndicator = FALSE;
    g_GameLogic.playersResetPending = TRUE;
    g_GameLogic.playersJustReset = TRUE;
    trackLastPitchInfo();
    SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
}

// .text:0x000B6BA4 size:0xAC
void pitchingPracticeControl(void) {
    switch (g_Practice.tutorialState) {
    case TUTORIAL_STATE_LOADING:
        pitchingPracticeSetup();
        break;
    case TUTORIAL_STATE_DEMONSTRATION:
        pitchingPractice_BaseballControl();
        break;
    case TUTORIAL_STATE_HANDING_OVER:
        if (setUpPlayerTryingSkill() == 0) {
            pitchingPractice_BaseballControl();
        } else {
            practiceStartGuidedMessage(g_Practice.practiceLevel, FALSE);
            SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        }
        break;
    case TUTORIAL_STATE_PLAYER_CONTROL:
        pitchingPractice_BaseballControl();
        break;
    }
    g_GameLogic.TeamStars[1] = MAX_TEAM_STARS;
    g_GameLogic.TeamStars[0] = MAX_TEAM_STARS;
}

// .text:0x000B6B70 size:0x34
void pitchingPractice_disableBatter(void) {
    g_Practice.pitchingPracticeBatterEnabled = FALSE;
    setTutorialState(TUTORIAL_STATE_LOADING);
}

// .text:0x000B6994 size:0x1DC
void pitchingPracticeSetup(void) {
    switch (g_Practice.practiceState) {
    case PRACTICE_STATE_0:
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
            practice_loadCharacter(0, 0, g_Minigame.selectSlots[g_Practice.playerPort].charID,
                                   g_Minigame.battingHandedness[g_Practice.playerPort]);
            setPitcherStatsToInMemPitcher(0);
            setFielderValues(0, 0);
        } else {
            setPitcherStatsToInMemPitcher(0);
            setFielderValues(0, 0);
        }
        g_GameLogic.currentBatterPerTeam[0] = 1;
        g_GameLogic.currentBatterPerTeam[1] = 1;
        hugeAnimStruct.pitchOnlyMode = 1;
        g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] = 0;
        hugeAnimStruct.loadState = 0;
        hugeAnimStruct.lineupLoadStep = 0;
        g_Practice.characterLoadStarted = FALSE;
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
            updatePracticeTransitionState(PRACTICE_STATE_1);
        } else {
            updatePracticeTransitionState(PRACTICE_STATE_2);
        }
        break;
    case PRACTICE_STATE_1:
        if (loadLineupCharacters(g_GameLogic.teamFielding) != FALSE) {
            updatePracticeTransitionState(PRACTICE_STATE_2);
        }
        break;
    case PRACTICE_STATE_2:
        if (loadPitcherActor() != FALSE) {
            updatePracticeTransitionState(PRACTICE_STATE_4);
        }
        break;
    case PRACTICE_STATE_4:
        if (practice_loadCharacterVoices() != FALSE) {
            updatePracticeTransitionState(PRACTICE_STATE_7);
        }
        break;
    case PRACTICE_STATE_7:
        practice_finishLoading();
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
            transitionToPlayerControl();
            setTutorialState(TUTORIAL_STATE_PLAYER_CONTROL);
        } else {
            practice_resetInstructionState();
#if VERSION >= VERSION_EU
            if (g_System.is50Hz) {
                g_Practice.commandList = practice_instructions_pitchingPtrs_50hz[g_Practice.practiceLevel];
            } else {
                g_Practice.commandList = practice_instructions_pitchingPtrs[g_Practice.practiceLevel];
            }
#else
            g_Practice.commandList = practice_instructions_pitchingPtrs[g_Practice.practiceLevel];
#endif
            setTutorialState(TUTORIAL_STATE_DEMONSTRATION);
        }
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        break;
    }
}

// .text:0x000B6440 size:0x554
void pitchingPractice_BaseballControl(void) {
    g_GameLogic.hudElementLoadingInd = FALSE;
    if (g_Practice.completionMenuActive != FALSE) {
        practice_updateCompletionMenu();
        return;
    }
    if (practice_updateGuidedMessage() != FALSE) {
        return;
    }
    if (g_Practice.instructionNumber >= 0) {
        practice_giveAndDemonstrateInstructions();
        if (g_Practice.skipPracticeFrameInd != 0) {
            return;
        }
        if (g_Practice.tutorialState == TUTORIAL_STATE_HANDING_OVER) {
            return;
        }
    } else if (pitchingPracticeUpdateCompletion()) {
        return;
    }
    SATURATING_INCREMENT(g_Ball.totalFramesAtPlay);
    SATURATING_INCREMENT_U16(g_Practice.frames_sinceMovedToFromMenu);
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_DEFAULT:
        pitchingPracticeBeginPlay();
        break;
    case GAME_STATUS_AT_BAT:
        pitchingPractice_runFrame();
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        pitchingPracticePrepareNextPlay();
        break;
    }
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    g_BallsStrikesOuts.outs = 0;
}

// .text:0x000B6320 size:0x120
BOOL pitchingPracticeUpdateCompletion(void) {
    if (g_Practice.pauseMenuLoading != 0) {
        return FALSE;
    }
    if (g_Practice.goalReachedInd == 0) {
        return FALSE;
    }
    if (g_Pitcher.pitchCalledInd == 0) {
        return FALSE;
    }
    if (g_HudEventQueue.currentEvent != HUD_BANNER_NONE) {
        return FALSE;
    }
    g_Practice.frames_sincePracticeCompleted++;
    if (g_Practice.frames_sincePracticeCompleted > 0x5a) {
        if (g_Practice.levelCompleted[g_Practice.selectedPracticeType][g_Practice.practiceLevel] == 0) {
            g_Practice.progressNeedsSave = TRUE;
            g_Practice.levelCompleted[g_Practice.selectedPracticeType][g_Practice.practiceLevel] = TRUE;
            g_SaveMirror.levelCompleted[g_Practice.selectedPracticeType][g_Practice.practiceLevel] = TRUE;
        }
        g_Practice.completionMenuActive = TRUE;
        practiceResetPauseMenuState();
        practiceStartGuidedMessage(g_Practice.practiceLevel, TRUE);
        return TRUE;
    }
    return FALSE;
}

// .text:0x000B61C0 size:0x160
void pitchingPracticePrepareNextPlay(void) {
    resetBallValuesBetweenBatters();
    resetPitcherValuesBetweenBatters(0);
    setBatterContactConstants();
    running_resetRunners();
    running_initRunner();
    initializeMiniGameCharacters();
    setDefaultInMemFielder();
    betweenABSetPitcherBatter();
    clearHudPopupQueue();
    clearVsMatchupFlag();
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    g_GameLogic.gameStatusStep = TRANSITION_CALCULATION_TYPE_1;
    if (g_GameLogic.playersResetPending != 0) {
        g_GameLogic.playersJustReset = TRUE;
        g_GameLogic.hudElementLoadingInd = TRUE;
    } else {
        g_GameLogic.playersJustReset = FALSE;
    }
    g_GameLogic.playersResetPending = FALSE;
    g_GameLogic.playersJustReset = FALSE;
    pitchingPracticeBeginPlay();
    resetAndRunAnimations(0);
}

// .text:0x000B60F0 size:0xD0
void pitchingPracticeBeginPlay(void) {
    practiceNewBatter();
    g_BallsStrikesOuts.storedOuts = g_BallsStrikesOuts.outs;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0] = -1;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1] = -1;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[2] = -1;
    g_BallsStrikesOuts.GameControls_StrikeBallBitVector = g_BallsStrikesOuts.balls + (g_BallsStrikesOuts.strikes << 4);
    g_BallsStrikesOuts.howRunnerReachedBase = 0;
    g_Ball.totalFramesAtPlay = 0;
    g_FieldingLogic.playOverInd = 0;
    g_FieldingLogic.framesSincePlayEnded = 0;
    g_FieldingLogic.unused_always0__ = 0;
    g_FieldingLogic.hasProcessedFoulBall = 0;
    g_FieldingLogic.canEndPlayOnLooseBallInd = 0;
    g_FieldingLogic.always0_suppressErrorInd = 0;
    g_RunningLogic.predictedHomeRunInd = 0;
    g_GameLogic.playersResetPending = 0;
    g_GameLogic.playersJustReset = 0;
    g_Practice.attemptJudgedInd = 0;
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_AT_BAT);
    resetPlayHudFlags();
}

// .text:0x000B5F7C size:0x174
void pitchingPractice_runFrame(void) {
    if (g_Practice.instructionNumber < 0) {
        if (practice_checkForPause() != 0) {
            return;
        }
    }
    atBat_Pitcher();
    if (g_Practice.pitchingPracticeBatterEnabled != 0) {
        atBat_batter();
        running_main();
    }
    atBat_Fielders();
    if (g_Practice.instructionNumber >= 0) {
        return;
    }
    if (g_Practice.attemptJudgedInd != 0) {
        return;
    }
    pitchingPracticeCountSuccess();
}

// .text:0x000B5E7C size:0x100
void pitchingPracticeCountSuccess(void) {
    if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
        return;
    }
    if (g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT) {
        return;
    }
    switch (g_Practice.practiceLevel) {
    case PITCHING_PRACTICE_LEVEL_ANY:
        g_Practice.goalProgress++;
        break;
    case PITCHING_PRACTICE_LEVEL_CHARGE:
        if (g_Pitcher.ChargePitchType >= CHARGE_PITCH_TYPE_SLIDER) {
            g_Practice.goalProgress++;
        }
        break;
    case PITCHING_PRACTICE_LEVEL_CHANGE_UP:
        if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CHANGE_UP) {
            g_Practice.goalProgress++;
        }
        break;
    case PITCHING_PRACTICE_LEVEL_STAR:
        if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
            g_Practice.goalProgress++;
        }
        break;
    }
    if (g_Practice.goalProgress >=
        guidedPracticeThresholds[g_Practice.selectedPracticeType][g_Practice.practiceLevel]) {
        g_Practice.goalReachedInd = TRUE;
    }
    g_Practice.attemptJudgedInd = TRUE;
}
