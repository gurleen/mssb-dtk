#include "game/match_setup/match_main.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/match_end.h"
#include "game/challenge/scout_state.h"
#include "mem.h"
#include "Dolphin/rand.h"
#include "game/replay/replay_inputs.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/animation/animation_dispatch.h"
#include "game/animation/animation_init.h"
#include "game/animation/scene_effects.h"
#include "game/ball/ball_physics.h"
#include "game/baserunning/play_result_tracking.h"
#include "game/baserunning/runner.h"
#include "game/batting/at_bat_results.h"
#include "game/batting/batter.h"
#include "game/camera/camera.h"
#include "game/fielding/fielder.h"
#include "game/match_setup/ai_defaults.h"
#include "game/match_setup/controller_input.h"
#include "game/replay/replay_state.h"
#include "game/stats/result_stats.h"
#include "game/match_setup/roster_init.h"
#include "game/stats/stat_tracking.h"
#include "game/match_setup/transition_init.h"
#include "game/match_setup/versus_screens.h"
#include "game/math/game_math.h"
#include "game/pitching/pitcher.h"
#include "game/pitching/pitcher_stamina.h"
#include "game/sound/m_sound.h"
#include "game/stadium/stadium_framework.h"
#include "musyx/musyx.h"
#include "main/effects/hand_foot_effects.h"
#include "main/challenge/challenge_progress.h"
#include "main/model/model.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "main/sound/menu_music.h"
#include "main/file/dvd_cancel.h"
#include "main/system/scene_task_list.h"
#include "game/match_setup/pause_menu.h"
#include "game/hud/match_hud_state.h"
#include "game/camera/camera_script.h"
#include "game/sound/sound_bank_loading.h"
#include "game/match_setup/match_scene.h"
#include "game/minigame/toy_field.h"
#include "game/minigame/minigame_framework.h"
#include "game/challenge/star_missions.h"
#include "game/match_setup/match_loading.h"
#include "game/practice/practice_menu.h"
#include "game/minigame/minigame_fielder_anim.h"
#define REP_HEADER_DATA_FN getRepHeaderData_matchMain
#include "header_rep_data.h"
#include "game/stadium/stadium_draw.h"
#include "game/camera/cutscene_state.h"
#include "HugeAnimStruct.h"
#include "main/system/system_state.h"

CutsceneState cutsceneStateStorage;
CutsceneState* g_pCutsceneState;

// g_GameLogic.logo[n].ID is a team name ID: captain * 4 + the colour variation
#define LOGO_VARIATIONS_PER_CAPTAIN 4


// .text:0x0005B0C4 size:0x15C mapped:0x8069A158
void gameSimulationFunction(void) {
    g_d_GameSettings.FrameCountWhileNotAtMainMenu++;
    g_System.animationsFrozen = 0;
    g_System.animationsFrozen = 0;
    camScript_updateSimulationHold();
    if (g_SimulationControl.holdInd != 0) {
        if (g_SimulationControl.holdFrames == 0) {
            g_SimulationControl.holdInd = 0;
        } else {
            g_SimulationControl.holdFrames--;
            highLevelSimulationFlag[0] = 1;
            goto graphics; // an inline helper for this countdown changes the code
        }
    }
    if (g_GameLogic.PauseSimulationFrameCount != 0) {
        g_GameLogic.PauseSimulationFrameCount--;
        if (g_GameLogic.PauseSimulationFrameCount != 0) {
            g_System.animationsFrozen = 1;
        } else {
            g_System.animationsFrozen = 0;
        }
    }
    if (g_System.animationsFrozen == 0) {
        FrameCountOfEntireGame.frameCount++;
        simulate1FrameOfTheGame();
    }
graphics:
    if (g_d_GameSettings.minigamesEnabled) {
        graphicsFunction_minigames();
    } else {
        graphicsFunction_nonMiniGame();
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            practice_updatePropModels();
        }
    }
    cameraControl();
    soundControl();
    FrameCountOfEntireGame.ballRandomInt1 = g_Ball.StaticRandomInt1;
    FrameCountOfEntireGame.ballRandomInt2 = g_Ball.StaticRandomInt2;
    FrameCountOfEntireGame.unused_totalFrameCount++;
}

// .text:0x0005AE9C size:0x228 mapped:0x80699F30
void initMatchSettingsAndStartLoad(void) {
    changeScene(SCENE_TRANSITION_RANDOM_OUT, 0);
    g_GameLogic.framesOfExitingToMenu = 0;
    g_SimulationControl.loadStep = 0;
#if VERSION >= VERSION_JP // the demos don't clear these three at the start of a load
    g_SimulationControl.demoExitLoadCancelled = 0;
#endif
    hugeAnimStruct.stadiumVisible = 0;
    g_d_GameSettings.minigamesEnabled = 0;
    g_d_GameSettings.quitFromPause = 0;
    g_d_GameSettings.someChallengeModeFlag = 0;
    hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
    hugeAnimStruct.actorTables[3] = NULL;
    hugeAnimStruct.modelsReady = 0;
    hugeAnimStruct.pitchOnlyMode = 0;
    g_MatchHudState[MATCH_HUD_TRANSITION_TEXTURE_LOADED] = 0;
    g_d_GameSettings.matchUnloaded = 0;
#if VERSION >= VERSION_JP // the demos don't clear these here, only at the start of a Challenge match
    g_d_GameSettings.challengeMinigame_baseCoinsEarned = 0;
    g_d_GameSettings.bJMatchRelated = 0;
#endif
    hugeAnimStruct.loadSlots[0].index = -1;
    hugeAnimStruct.loadSlots[1].index = -1;
    hugeAnimStruct.loadSlots[2].index = -1;
    g_GameLogic.teamPort[0] = g_d_GameSettings.PlayerPorts[0];
    g_GameLogic.teamPort[1] = g_d_GameSettings.PlayerPorts[1] % PAD_MAX_CONTROLLERS;
    g_GameLogic.logo[0].ID = Static_Stats_Tables.teamName[g_d_GameSettings.home_AwaySetting];
    g_GameLogic.logo[1].ID = Static_Stats_Tables.teamName[g_d_GameSettings.home_AwaySetting ^ 1];
    g_GameLogic.logo[0].variationID = g_GameLogic.logo[0].ID % LOGO_VARIATIONS_PER_CAPTAIN;
    g_GameLogic.logo[1].variationID = g_GameLogic.logo[1].ID % LOGO_VARIATIONS_PER_CAPTAIN;
    g_GameLogic.logo[0].captain = g_GameLogic.logo[0].ID / LOGO_VARIATIONS_PER_CAPTAIN;
    g_GameLogic.logo[1].captain = g_GameLogic.logo[1].ID / LOGO_VARIATIONS_PER_CAPTAIN;
    g_Scores.mercyThreshold = inningSetting.runsNeededForMercy;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD ||
        g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        g_d_GameSettings.minigamesEnabled = 1;
    }
    memset(&g_Minigame, 0, sizeof(g_Minigame));
    g_Minigame.GameMode_MiniGame = 0;
    sndVolume(0x7F, 0xA, 0xFF);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD ||
        g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        hugeAnimStruct.modelInitDone = 0;
        g_MatchHudState[MATCH_HUD_BYTE(0xD7)] = 0;
        currentDrawingItem->func = loadMinigameFiles;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        currentDrawingItem->func = loadPracticeFiles;
    } else {
        currentDrawingItem->func = loadMatchFiles;
    }
}

// .text:0x0005AE0C size:0x90 mapped:0x80699EA0
void initMatchAndStartSimulation(void) {
    resetInputTrackers();
    g_SimulationControl.demoExitInd = 0;
    g_SimulationControl._07 = 0;
    initGameState();
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        toyFieldInit();
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        minigames_init();
    }
    g_Minigame.charSoundGroupsLoadedInd = 0;
    initMatchAnimationState();
    sound_initMatchSound();
    currentDrawingItem->func = gameSimulationFunction;
}

// .text:0x0005ACA0 size:0x16C mapped:0x80699D34
void simulate1FrameOfTheGame(void) {
    if (g_GameLogic.framesOfExitingToMenu != 0) {
        exitToMenuControl();
        return;
    }
    if (g_GameLogic.framesInGameStatus < 0xFFFE) {
        g_GameLogic.framesInGameStatus++;
    } else {
        g_GameLogic.framesInGameStatus = 0xFFFF;
    }
    if (g_GameLogic.framesInGameStatus_copy < 0xFFFE) {
        g_GameLogic.framesInGameStatus_copy++;
    } else {
        g_GameLogic.framesInGameStatus_copy = 0xFFFF;
    }
    UpdateRandomInts();
    UpdateControllerInputs();
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        replay_update();
    }
    updateFielderAndBatterAnimState();
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        practiceSimulation();
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        toyfieldSimulation();
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        minigameSimulation();
    } else if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_NONE) {
        baseballMatchSimulation();
    }
    if (g_d_GameSettings.minigamesEnabled) {
        minigameAnimations();
    } else {
        matchAnimations();
    }
    updateSceneEffects();
    if (hugeAnimStruct.stadiumLoaded != 0) {
        updateStadiumObjects();
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO && g_System.demoState == DEMO_STATE_NONE) {
        g_System.demoState = DEMO_STATE_RUNNING;
    }
}

// .text:0x0005A87C size:0x424 mapped:0x80699910
void initGameState(void) {
    int home;
    u32 mode;
    int i;

    g_System.animationsFrozen = 0;
    FrameCountOfEntireGame.frameCount = 0;
    FrameCountOfEntireGame.unused_totalFrameCount = 0;
    g_SimulationControl.randomCounter = g_d_GameSettings.FrameCountWhileNotAtMainMenu;
    g_SimulationControl.holdInd = 0;
    g_SimulationControl.holdFrames = 4;
    g_d_GameSettings.humanTeamNumber = 0;
    g_GameLogic.gameStatusStep = 0;
    g_GameLogic.EventTriggers_EndOfGame = 0;
    g_GameLogic.exitingToMenu = 0;
    g_GameLogic.sceneID = SCENE_ID_0;
    g_GameLogic.gameStartBannerShownInd = 0;
    g_GameLogic._124 = 0;
    g_GameLogic.playersResetPending = 1;
    g_GameLogic.playersJustReset = 1;
    g_GameLogic.winType = WIN_TYPE_0;
    g_GameLogic.pausesThisHalfInning[0] = 0;
    g_GameLogic.pausesThisHalfInning[1] = 0;
    g_GameLogic.pausesThisAtBat[0] = 0;
    g_GameLogic.pausesThisAtBat[1] = 0;
    g_GameLogic.framesInAtBatScene = -1;
    g_GameLogic.framesInLiveBallScene = -1;
    g_GameLogic.playOverFadeOutStarted = -1;
    g_GameLogic.PauseSimulationFrameCount = 0;
    g_Practice.practiceLevel = 0;
    g_pCutsceneState = &cutsceneStateStorage;
    g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_NONE;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_LOAD_PRACTICE_SCREEN;
    }
    camera_init();
    mode = g_d_GameSettings.GameModeSelected;
    g_Scores.inningLimit = inningSetting.inningCount;
    g_Scores.maxNumberOfExtraInnings = DEMO_VALUE(inningSetting.inningCount, inningSetting.inningCount + 3); // the demos have no extra innings
    if (mode == GAME_TYPE_DEMO) {
        g_Scores.maxNumberOfExtraInnings = 5;
        g_Scores.inningLimit = 5;
    }
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        g_GameLogic.teamIsCPU[i] = 0;
        g_GameLogic.pitcherAIInd[i] = 0;
        g_GameLogic.batterAIInd[i] = 0;
        g_GameLogic.teamAIInd[i] = 0;
        g_GameLogic.autoFielding[i] = 0;
        g_GameLogic.autoRunningInd[i] = 0;
    }
    home = g_d_GameSettings.home_AwaySetting;
    g_GameLogic.AIDifficulty0Special3Weak[0] = inningSetting.aiDifficulty;
    g_GameLogic.AIDifficulty0Special3Weak[1] = inningSetting.aiDifficulty;
    configureTeamsForGame_Unused(0, home, g_d_GameSettings.challengeCaptains[g_d_GameSettings.home_AwaySetting],
                                 g_d_GameSettings.challengeCaptains[g_d_GameSettings.home_AwaySetting ^ 1]);
    if (mode == GAME_TYPE_PRACTICE) {
        g_GameLogic.AIDifficulty0Special3Weak[home] = 1;
        g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.homeTeamInd ^ 1] = 1;
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        g_GameLogic.teamIsCPU[1] = 1;
        g_GameLogic.pitcherAIInd[home ^ 1] = 1;
        g_GameLogic.batterAIInd[g_GameLogic.homeTeamInd ^ 1] = 1;
        scoutState.humanTeam = 0;
        g_GameLogic.teamAIInd[g_GameLogic.homeTeamInd ^ 1] = 1;
        g_GameLogic.autoFielding[g_GameLogic.homeTeamInd ^ 1] = 1;
        g_GameLogic.autoRunningInd[g_GameLogic.homeTeamInd ^ 1] = 1;
        g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.homeTeamInd] = 1;
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_CPU_VS_1_PLAYER) {
        g_GameLogic.teamIsCPU[0] = 1;
        g_GameLogic.pitcherAIInd[home] = 1;
        g_GameLogic.batterAIInd[g_GameLogic.homeTeamInd] = 1;
        scoutState.humanTeam = 1;
        g_GameLogic.teamAIInd[g_GameLogic.homeTeamInd] = 1;
        g_GameLogic.autoFielding[g_GameLogic.homeTeamInd] = 1;
        g_GameLogic.autoRunningInd[g_GameLogic.homeTeamInd] = 1;
        g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.homeTeamInd ^ 1] = 1;
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_CPU_VS_CPU) {
        g_GameLogic.teamIsCPU[1] = 1;
        g_GameLogic.teamIsCPU[0] = 1;
        g_GameLogic.pitcherAIInd[1] = 1;
        g_GameLogic.pitcherAIInd[0] = 1;
        g_GameLogic.batterAIInd[1] = 1;
        g_GameLogic.batterAIInd[0] = 1;
        g_GameLogic.teamAIInd[1] = 1;
        g_GameLogic.teamAIInd[0] = 1;
        g_GameLogic.autoFielding[1] = 1;
        g_GameLogic.autoFielding[0] = 1;
        g_GameLogic.autoRunningInd[1] = 1;
        g_GameLogic.autoRunningInd[0] = 1;
    } else {
        g_GameLogic.AIDifficulty0Special3Weak[0] = 1;
        g_GameLogic.AIDifficulty0Special3Weak[1] = 1;
    }
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        if (g_GameLogic.teamIsCPU[i] == 0) {
            if (TEAM_CONTROL_OPTIONS(i).autoBatting != 0) {
                g_GameLogic.batterAIInd[g_GameLogic.homeTeamInd ^ i] = 1;
            }
            if (TEAM_CONTROL_OPTIONS(i).autoPitching != 0) {
                g_GameLogic.pitcherAIInd[g_GameLogic.homeTeamInd ^ i] = 1;
            }
            if (TEAM_CONTROL_OPTIONS(i).autoRunning != 0) {
                g_GameLogic.autoRunningInd[g_GameLogic.homeTeamInd ^ i] = 1;
            }
            if (TEAM_CONTROL_OPTIONS(i).autoFielding != 0) {
                g_GameLogic.teamAIInd[g_GameLogic.homeTeamInd ^ i] = 1;
                g_GameLogic.autoFielding[g_GameLogic.homeTeamInd ^ i] = 1;
            }
        }
    }
    clearScoutState();
    initializeGame();
}

// framesOfExitingToMenu values that start a step of exitToMenuControl; the other frames just count
typedef enum _EXIT_TO_MENU_STEP {
    EXIT_TO_MENU_STEP_CLEANUP = 1,         // pauses and removes the match scene and stadium
    EXIT_TO_MENU_STEP_STOP_SOUNDS = 0x1D,  // stops all sound
    EXIT_TO_MENU_STEP_SET_EXIT_CODE = 0x1E, // sets g_System.matchExitCode
} EXIT_TO_MENU_STEP;

// .text:0x0005A6FC size:0x180 mapped:0x80699790
void exitToMenuControl(void) {
    switch (g_GameLogic.framesOfExitingToMenu) {
    case EXIT_TO_MENU_STEP_CLEANUP:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_d_GameSettings.bJMatchInd == 1) {
            g_d_GameSettings.home_AwaySetting ^= 1;
        }
        pauseAnimations();
        g_MatchHudState[MATCH_HUD_REMOVE_ALL] = 1;
        if (g_d_GameSettings.minigamesEnabled) {
            soundBank_unloadMinigamePlayers();
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
                cleanupStadium();
            }
        } else {
            cleanupStadium();
        }
        clearStadiumDrawHooks();
        contactWord_removeSceneElement();
        unregisterMatchHudObjects();
        resetGameStadiumStateOnExit();
        sound_resetVolume();
#if VERSION >= VERSION_JP // the demos don't stop the streamed music here
        stopStreamedMusic();
#endif
        g_GameLogic.framesOfExitingToMenu++;
        g_d_GameSettings.matchUnloaded = 1;
        break;
    case 2:
        g_GameLogic.framesOfExitingToMenu++;
        break;
    case EXIT_TO_MENU_STEP_STOP_SOUNDS:
        sound_stopAllForExit();
        g_GameLogic.framesOfExitingToMenu++;
        break;
    case EXIT_TO_MENU_STEP_SET_EXIT_CODE:
        if (g_GameLogic.exitingToMenu != 0) {
            g_System.matchExitCode = 2;
        } else {
            g_System.matchExitCode = 1;
        }
        g_d_GameSettings.minigamesEnabled = 0;
        break;
    default:
        g_GameLogic.framesOfExitingToMenu++;
        break;
    }
}

// .text:0x0005A6D4 size:0x28 mapped:0x80699768
void SetGameStatus(int status) {
    g_GameLogic.gameStatus_prev = g_GameLogic.gameStatus;
    g_GameLogic.framesInGameStatus = 0;
    g_GameLogic.gameStatus = status;
    g_GameLogic.framesInGameStatus_copy = 0;
    g_GameLogic.gameStatusStep = 0;
}

// .text:0x0005A6A0 size:0x34 mapped:0x80699734
void configureTeamsForGame_Unused(int battingTeamIsHome, int homeTeamInd, int team0, int team1) {
    g_GameLogic.battingTeamIsHome = battingTeamIsHome;
    g_GameLogic.fieldingTeamIsHome = battingTeamIsHome ^ 1;
    g_GameLogic.homeTeamInd = homeTeamInd;
    g_GameLogic.teamBatting = homeTeamInd ^ battingTeamIsHome;
    g_GameLogic.teamFielding = g_GameLogic.teamBatting ^ 1;
    g_GameLogic._1C[0] = team0;
    g_GameLogic._1C[1] = team1;
}

// .text:0x0005A684 size:0x1C mapped:0x80699718
void resetCount(void) {
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    g_BallsStrikesOuts.outs = 0;
    g_BallsStrikesOuts.forcedOutToEndInningInd = 0;
}
