#include "game/match_setup/match_flow.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_end.h"
#include "game/challenge/scout_state.h"
#include "mem.h"
#include "Dolphin/rand.h"
#include "game/replay/replay_inputs.h"
#include "game/ball/ball_types.h"
#include "game/challenge/challenge_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/scene_skip.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/match_setup/inning_phase.h"
#include "game/animation/animation_dispatch.h"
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
#include "game/match_setup/match_transitions.h"
#include "game/challenge/star_missions.h"
#include "game/match_setup/at_bat_setup.h"
#include "main/graphics/camera_projection.h"
#include "game/sound/sound_bank_loading.h"
#include "game/practice/guided_practice.h"
#define REP_HEADER_DATA_FN getRepHeaderData_matchFlow
#include "header_rep_data.h"
#include "game/stadium/stadium_draw.h"
#include "HugeAnimStruct.h"

#include "game/animation/animation_init.h"
#include "game/camera/cutscene_state.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/match_loading.h"
#include "main/ui/match_transition.h"


// Lockout frames at the start of an at-bat, counted down in atBatScreen (set when a new at-bat or inning starts)
#define AT_BAT_LOCKOUT_FRAMES FRAMES(90)
// A score in one inning or the total is capped here.
#define MAX_SCORE 99

// Steps inside gameStatusStep, one set per gameStatus. Each value is the step number the code uses.
typedef enum _LOAD_GAME_STEP {
    LOAD_GAME_STEP_CAMERA = 0,  // GAME_STATUS_LOAD_GAME: set up the camera task
    LOAD_GAME_STEP_STADIUM = 1, // draw the stadium
    LOAD_GAME_STEP_START_MOVIE = 2, // any later step: SetGameStatus starts the start movie
} LOAD_GAME_STEP;

typedef enum _GAME_START_MOVIE_STEP {
    GAME_START_MOVIE_STEP_INIT = 0,
    GAME_START_MOVIE_STEP_RELOAD_FIELD = 1,
    GAME_START_MOVIE_STEP_LOAD_PITCHER = 2,
    GAME_START_MOVIE_STEP_LOAD_FIELDERS = 5,
    GAME_START_MOVIE_STEP_LOAD_RUNNERS = 6,
    GAME_START_MOVIE_STEP_LOAD_BATTER = 7,
    GAME_START_MOVIE_STEP_WAIT_FOR_SKIP = 8,
    GAME_START_MOVIE_STEP_FADE_OUT = 9,
    GAME_START_MOVIE_STEP_DONE = 10,
} GAME_START_MOVIE_STEP;

typedef enum _PREPARE_NEXT_AB_STEP {
    PREPARE_NEXT_AB_STEP_RESET = 0,
    PREPARE_NEXT_AB_STEP_LOAD_RUNNERS = 1,
    PREPARE_NEXT_AB_STEP_LOAD_BATTER = 2,
    PREPARE_NEXT_AB_STEP_LOAD_VOICE = 3,  // only loads in practice level 7 (g_Practice.practiceLevel); other modes pass through
} PREPARE_NEXT_AB_STEP;

typedef enum _INNING_CHANGE_STEP {
    INNING_CHANGE_STEP_SWITCH_HALF = 0,
    INNING_CHANGE_STEP_LOAD_FIELDING_TEAM = 1,
    INNING_CHANGE_STEP_LOAD_FIELDERS = 2,
    INNING_CHANGE_STEP_LOAD_PITCHER = 3,
    INNING_CHANGE_STEP_WAIT_FOR_CAMERA = 6,
    INNING_CHANGE_STEP_FADE_OUT = 7,
    INNING_CHANGE_STEP_WAIT_FOR_FADE = 8,
    INNING_CHANGE_STEP_PREPARE_NEXT_PLAY = 9,
} INNING_CHANGE_STEP;

typedef enum _END_OF_MATCH_STEP {
    END_OF_MATCH_STEP_FADE_IN = 0,
    END_OF_MATCH_STEP_WAIT_FOR_SCOREBOARD = 1,
    END_OF_MATCH_STEP_FADE_OUT = 2,
    END_OF_MATCH_STEP_WAIT_FOR_FADE = 3,
    END_OF_MATCH_STEP_CHOOSE_SCREEN = 4,
    END_OF_MATCH_STEP_STOP_MUSIC = 5,
    END_OF_MATCH_STEP_EXIT = 6,
} END_OF_MATCH_STEP;

// .text:0x0006011C size:0x64C mapped:0x8069F1B0
void baseballMatchSimulation(void) {
    s16 loadIndex;

    g_GameLogic.hudElementLoadingInd = 0;
    g_GameLogic.hudHiddenBetweenPlays = 0;
    if (g_Ball.totalFramesAtPlay < (S16_MAX - 1)) {
        g_Ball.totalFramesAtPlay++;
    } else {
        g_Ball.totalFramesAtPlay = S16_MAX;
    }
    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        g_FieldingLogic.framesSince3rdOutWasMade++;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO && g_GameLogic.gameStatus != GAME_STATUS_GAME_START_MOVIE) {
        demo_checkForExit();
    }
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_DEFAULT:
        newPitch();
        break;
    case GAME_STATUS_AT_BAT:
        atBatScreen();
        break;
    case GAME_STATUS_LIVE_BALL:
        simulateLiveBallCore();
        break;
    case GAME_STATUS_LOAD_GAME:
        matchStartFadeIn();
        break;
    case GAME_STATUS_GAME_START_MOVIE:
        gameStartMovie_update();
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        matchTransitionPrepareNextAB();
        break;
    case GAME_STATUS_TRANSITION:
        settingGameStatus();
        break;
    case GAME_STATUS_INNING_TRANSITION:
        inningChange();
        break;
    case GAME_STATUS_END_OF_GAME:
        endOfMatch();
        break;
    case GAME_STATUS_0xA:
        loadRunnersThenStartPlay();
        break;
    case GAME_STATUS_PAUSED:
        pauseMenu_update();
        break;
    case GAME_STATUS_HOMERUN_END:
        homeRunEnd();
        break;
    case GAME_STATUS_HOMERUN_LAP:
        homeRunTrot();
        break;
    case GAME_STATUS_BATTER_CELEBRATION:
        postReplayBatterCelebration();
        break;
    case GAME_STATUS_STAR_CHANCE_VS:
        starChanceVsScreen();
        break;
    case GAME_STATUS_CHAMPIONSHIP:
        championshipScreen();
        break;
    case GAME_STATUS_0x18:
        vsScreenSetup_update();
        break;
    case GAME_STATUS_MVP_END_GAME:
        matchEndGameScreenFunction();
        break;
    }
    setAtBatResult();
    updateCrowdSounds();
    adjustBallSoundEffectBasedOnHeight();
    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_DEMO || g_SimulationControl.demoExitInd == 0) {
#if VERSION >= VERSION_JP // the demos also load during a pause
            if (pauseControl.isPaused == 0)
#endif
            {
                loadIndex = MATCH_HUD_S16(MATCH_HUD_LOAD_BATTER_CHAR);
                if (loadIndex >= 0) {
                    if (preloadBatterSecondaryModel(loadIndex)) {
                        MATCH_HUD_S16(MATCH_HUD_LOAD_BATTER_CHAR) = -1;
                    }
                } else {
                    loadIndex = MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR);
                    if (loadIndex >= 0) {
                        if (preloadBatterAnimBank(loadIndex)) {
                            MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR) = -1;
                        }
                    } else {
                        loadIndex = MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR_2);
                        if (loadIndex >= 0) {
                            if (preloadBatterModel(loadIndex)) {
                                MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR_2) = -1;
                            }
                        }
                    }
                }
            }
        }
    }
}

// .text:0x0005FF10 size:0x20C mapped:0x8069EFA4
void initializeGame(void) {
    s32 i;

    initRosterForMatch();
    g_GameLogic.currentBatterPerTeam[0] = 1;
    g_GameLogic.currentBatterPerTeam[1] = 1;
    g_GameLogic.TeamStars[0] = Static_Stats_Tables.startingChemStars[0];
    g_GameLogic.TeamStars[1] = Static_Stats_Tables.startingChemStars[1];
#if VERSION < VERSION_JP // the demos always give both teams five stars
    g_GameLogic.TeamStars[0] = 5;
    g_GameLogic.TeamStars[1] = 5;
#endif
    if (inningSetting.starSkillsSetting == 0) {
        g_GameLogic.TeamStars[0] = 0;
        g_GameLogic.TeamStars[1] = 0;
    }
    g_GameLogic.starChanceState = STAR_CHANCE_STATE_NONE;
    g_GameLogic.freeFieldingPracticeInd = 0;
    g_GameLogic.gameOverInd = 0;
    g_GameLogic.scoutFlag_VsScreenInd = 0;
    g_GameLogic.playBatterWalkupAnimation = 0;
    g_Scores.winnerCd = WINNER_CD_NONE;
    g_Scores.lastLeadChangeInning = 0;
    g_Scores.Inning = 1;
    g_Scores.halfInning = 0;
    g_Scores.atBatTransitionsThisInning = 0;
    for (i = 0; i < 19; i++) {
        (&g_Scores.scores[0].total)[i] = 0;
        (&g_Scores.scores[1].total)[i] = 0;
        (&g_Scores.hits[0].total)[i] = 0;
        (&g_Scores.hits[1].total)[i] = 0;
    }
    g_Scores.stealSuccesses[0] = 0;
    g_Scores.winPitcherCandidate[0] = -1;
    g_Scores.lossPitcherCandidate[0] = -1;
    g_Scores.savePitcherCandidate[0] = -1;
    g_Scores.starterLeadState[0] = 0;
    g_Scores.startingPitcher[0] = g_GameLogic.battingOrderAndPositionMapping[0][0][0];
    g_Scores.pitchersUsed[0] = 1;
    g_Scores.pitchersUsedWhenLeadTaken[0] = 1;
    g_Scores.stealSuccesses[1] = 0;
    g_Scores.winPitcherCandidate[1] = -1;
    g_Scores.lossPitcherCandidate[1] = -1;
    g_Scores.savePitcherCandidate[1] = -1;
    g_Scores.starterLeadState[1] = 0;
    g_Scores.startingPitcher[1] = g_GameLogic.battingOrderAndPositionMapping[1][0][0];
    g_Scores.pitchersUsed[1] = 1;
    g_Scores.pitchersUsedWhenLeadTaken[1] = 1;
    SetGameStatus(GAME_STATUS_LOAD_GAME);
    setPitchingConstants();
    initializeInMemBatter();
    initBallAndGameStateOnLoad();
    initializeFielderConstants();
    running_resetLeadoffDefaults();
    initializeAIConstants();
    initializeStats();
    initializeInningTrackers();
    initializeReplayVariables();
    initializeSounds();
    initVsSituations();
    initializeSoundEmitters();
    resetMenuMusic();
}

// .text:0x0005FE88 size:0x88 mapped:0x8069EF1C
void matchStartFadeIn(void) {
    switch (g_GameLogic.gameStatusStep) {
    case LOAD_GAME_STEP_CAMERA:
        insertSceneTask(initCameraTask, 2);
        g_GameLogic.gameStatusStep = LOAD_GAME_STEP_STADIUM;
        break;
    case LOAD_GAME_STEP_STADIUM:
        insertSceneTask(drawStadium, 4);
        g_GameLogic.gameStatusStep = LOAD_GAME_STEP_START_MOVIE;
        break;
    default:
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
        break;
    }
}

// .text:0x0005F930 size:0x558 mapped:0x8069E9C4
void gameStartMovie_update(void) {
    s32 i;
    int charID;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO) {
        if (g_SimulationControl.demoExitInd == 0) {
            if (g_PadInput[0].trg & INPUT_BUTTON_START) {
                g_SimulationControl.demoExitInd = 1;
            }
        } else if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            u32 state = g_GameLogic.gameStatusStep;

            if (state == GAME_START_MOVIE_STEP_RELOAD_FIELD) {
                hugeAnimStruct.lineupLoadStopped = 1;
            }
            if (state == GAME_START_MOVIE_STEP_RELOAD_FIELD || state >= GAME_START_MOVIE_STEP_WAIT_FOR_SKIP || g_GameLogic.framesInGameStatus_copy == 1) {
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
                if (g_GameLogic.framesInGameStatus_copy == 1) {
                    g_GameLogic.framesInGameStatus_copy = 0;
                }
                if (sceneTransition.covered != 0) {
                    g_GameLogic.framesOfExitingToMenu = 1;
                }
                return;
            }
        }
    }
    switch (g_GameLogic.gameStatusStep) {
    case GAME_START_MOVIE_STEP_INIT:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            startChallengeModeMatch();
        }
        initNewInning();
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_RELOAD_FIELD;
        changeScene(US_JP_DEMO(SCENE_TRANSITION_LOADING_IN, SCENE_TRANSITION_LOADING_IN, SCENE_TRANSITION_FADE_IN), 6);
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
        g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] = 0;
        highLevelSimulationFlag[2] = 0;
        highLevelSimulationFlag[3] = 0;
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        hugeAnimStruct.lineupLoadStep = 0;
        hugeAnimStruct.endOfGameLineup = 0;
        break;
    case GAME_START_MOVIE_STEP_RELOAD_FIELD:
        if (reloadFieldModelsStep(g_GameLogic.framesInGameStatus_copy) != 0) {
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_LOAD_PITCHER;
            g_GameLogic.framesInGameStatus_copy = 0;
            hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
#if VERSION >= VERSION_JP // the demos have no loading tip texture to free
            if (g_MatchHudState[MATCH_HUD_TRANSITION_TEXTURE_LOADED] != 0) {
                freeSceneTransitionTexture();
            }
#endif
        }
        break;
    case GAME_START_MOVIE_STEP_LOAD_PITCHER:
        if (loadPitcherActor() != 0) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_LOAD_FIELDERS;
        }
        break;
    case GAME_START_MOVIE_STEP_LOAD_FIELDERS:
        for (i = 1; i <= PLAYERS_PER_TEAM; i++) {
            if (g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][1] == FIELDING_POSITION_CATCHER) {
                charID = inMemRoster[g_GameLogic.teamFielding]
                                        [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][0]]
                                            .stats.CharID;
            }
        }
        if (loadFielderActors(charID) != 0) {
            g_GameLogic.framesInGameStatus_copy = 0;
            hugeAnimStruct._3081 = 0;
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_LOAD_RUNNERS;
        }
        break;
    case GAME_START_MOVIE_STEP_LOAD_RUNNERS:
        if (loadRunnerActors() != 0) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_LOAD_BATTER;
        }
        break;
    case GAME_START_MOVIE_STEP_LOAD_BATTER:
        if (loadBatterActor() != 0) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_WAIT_FOR_SKIP;
        }
        break;
    case GAME_START_MOVIE_STEP_WAIT_FOR_SKIP:
        if (g_GameLogic.framesInGameStatus >= FRAMES(240)) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO ||
                g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_CPU_VS_CPU) {
                g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_FADE_OUT;
            } else if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_B | INPUT_BUTTON_A)) {
                g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_FADE_OUT;
            }
        }
        if (camScript_isFinished() != 0) {
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_FADE_OUT;
        }
        break;
    case GAME_START_MOVIE_STEP_FADE_OUT:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = GAME_START_MOVIE_STEP_DONE;
        }
        break;
    case GAME_START_MOVIE_STEP_DONE:
        g_pCutsceneState->activeInd = 1;
        camScript_stop();
        SetGameStatus(GAME_STATUS_STAR_CHANCE_VS);
        break;
    }
    for (i = 0; i < 9; i++) {
    }
}

// .text:0x0005F7A8 size:0x188 mapped:0x8069E83C
void initNewInning(void) {
    inningImportanceAI();
    resetCount();
    resetInMemPitcher();
    resetInMemFielders();
    running_resetRunners();
    copyLineupsForPauseMenu();
    setPausedTo0AndOtherStateVars();
    clearInningOverBannerFlag();
    resetGameControlVars_duringNewInning();
    setBatterContactConstants();
    running_initRunner();
    intializeRunnersDuringTransition();
    betweenABSetPitcherBatter();
    clearVsMatchupFlag();
    g_BallsStrikesOuts.strikes = 0;
    g_BallsStrikesOuts.balls = 0;
    g_BallsStrikesOuts.pitcherChargedWithWalk = -1;
    g_BallsStrikesOuts.unused_21 = 0;
    g_GameLogic.frameCountdownAtBeginningOfAtBatLockout = AT_BAT_LOCKOUT_FRAMES;
    g_GameLogic.humanMvpInd = 0;
}

// .text:0x0005F720 size:0x88 mapped:0x8069E7B4
void practiceNewBatter(void) {
    setDefaultInMemBall();
    setDefaultInMemPitcher();
    setDefaultInMemBatter();
    running_setDefaultRunners();
    setDefaultInMemFielder();
    setDefaultAIValues();
#if VERSION >= VERSION_JP // the demos never switch the animation effects off and on
    setAnimEffectsEnabled(1);
#endif
    setPitcherStatsToInMemPitcher(g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]);
    g_FieldingLogic.playOverCounter = 0;
    g_GameLogic.homeRunWordAnimationCompletedInd = 0;
    g_SimulationControl.holdInd = 0;
    g_SimulationControl.holdFrames = 4;
}

// .text:0x0005F3FC size:0x324 mapped:0x8069E490
void matchTransitionPrepareNextAB(void) {
    switch (g_GameLogic.gameStatusStep) {
    case PREPARE_NEXT_AB_STEP_RESET:
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
        g_GameLogic.scoutFlag_VsScreenInd = 0;
        g_GameLogic.playBatterWalkupAnimation = 1;
        resetBallValuesBetweenBatters();
        resetPitcherValuesBetweenBatters(0);
        setBatterContactConstants();
        running_initRunner();
        running_setDefaultRunners();
        initializeMiniGameCharacters();
        betweenABSetPitcherBatter();
        intializeRunnersDuringTransition();
        clearHudPopupQueue();
        clearVsMatchupFlag();
        g_BallsStrikesOuts.strikes = 0;
        g_BallsStrikesOuts.balls = 0;
        g_BallsStrikesOuts.pitcherChargedWithWalk = -1;
        g_BallsStrikesOuts.unused_21 = 0;
        g_GameLogic.playersResetPending = 1;
        g_GameLogic.playersJustReset = 1;
        g_GameLogic.frameCountdownAtBeginningOfAtBatLockout = AT_BAT_LOCKOUT_FRAMES;
        g_GameLogic.pausesThisAtBat[0] = 0;
        g_GameLogic.pausesThisAtBat[1] = 0;
        if (g_Scores.atBatTransitionsThisInning < 0xFE) {
            g_Scores.atBatTransitionsThisInning++;
        } else {
            g_Scores.atBatTransitionsThisInning = 0xFF;
        }
        g_GameLogic.gameStatusStep++;
    case PREPARE_NEXT_AB_STEP_LOAD_RUNNERS:
        if (loadRunnerActors() == 0) {
            break;
        }
        highLevelSimulationFlag[2] = 0;
        g_GameLogic.gameStatusStep++;
    case PREPARE_NEXT_AB_STEP_LOAD_BATTER:
        if (loadBatterActor() == 0) {
            break;
        }
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep++;
    case PREPARE_NEXT_AB_STEP_LOAD_VOICE:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.practiceLevel == 7) {
            if (g_GameLogic.framesInGameStatus_copy == 0) {
                soundBank_unloadCharacter(g_Practice.loadedVoiceCharID2);
                g_Practice.loadedVoiceCharID2 =
                    inMemRoster[g_GameLogic.teamBatting][g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome] - 1]
                        .stats.CharID;
                sound_crowd_EffectsStruct.characterBankLoadStep = 0;
            }
            if (soundBank_loadCharacterStep(g_Practice.loadedVoiceCharID2) == 0) {
                break;
            }
        }
        g_GameLogic.gameStatusStep++;
    default:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO && g_SimulationControl.demoExitInd != 0) {
            break;
        }
        if (g_GameLogic.freeFieldingPracticeInd != 0) {
            newPitch();
            break;
        }
        SetGameStatus(GAME_STATUS_STAR_CHANCE_VS);
        cpuCheckPitcherRelief();
        g_GameLogic.starChanceState = STAR_CHANCE_STATE_NONE;
        g_MatchHudState[MATCH_HUD_STAR_CHANCE] = HUD_OPEN_STATE_CLOSED;
        if (inningSetting.starSkillsSetting != 0) {
            if (!g_d_GameSettings.exhibitionMatchInd) {
                if (scoutState.scoutMissionID != SCOUT_MISSION_NONE) {
                    break;
                }
            }
            if (g_GameLogic.TeamStars[0] >= MAX_TEAM_STARS && g_GameLogic.TeamStars[1] >= MAX_TEAM_STARS) {
                break;
            }
            if ((g_RunningLogic.runnersAtStartOfPlayMask & 0xFFF0) != 0) {
                break;
            }
            if (RandomInt_Sim(100) < starChanceProb[0]) {
                g_GameLogic.starChanceState = STAR_CHANCE_STATE_ACTIVE;
                g_MatchHudState[MATCH_HUD_STAR_CHANCE] = HUD_OPEN_STATE_REQUESTED;
            }
        }
        break;
    }
}

// .text:0x0005F154 size:0x2A8 mapped:0x8069E1E8
void newPitch(void) {
    int diff;

    practiceNewBatter();
    g_GameLogic._12F = 0;
    g_GameLogic.unused_always0 = 0;
    g_GameLogic.CountdownUntilFade = 999;
    g_Scores.runsWaitingToBeAddedToScore = 0;
    g_Scores.inningRunsAtStartOfPlay = g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1];
    g_Scores.battingTeamScoreAtStartOfPrevPlay = g_Scores.battingTeamScoreAtStartOfPlay;
    diff = g_Scores.scores[0].total - g_Scores.scores[1].total;
    g_GameLogic.PauseSimulationFrameCount = 0;
    g_GameLogic.playOver = 0;
    g_GameLogic.walkOffWinInd = 0;
    g_GameLogic.stadiumStarObtained = 0;
    g_Scores.battingTeamScoreAtStartOfPlay = g_Scores.scores[g_Scores.halfInning].total;
    g_Scores.runsScoredThisPlay = 0;
    g_Scores.fairBallCallQueued = 0;
    g_Scores.gameEndBannerQueued = 0;
    if (diff < S16_MIN) {
        diff = S16_MIN;
    }
    if (diff > S16_MAX) {
        diff = S16_MAX;
    }
    g_Scores.scoreDifference = __abs(diff);
    g_BallsStrikesOuts.storedOuts = g_BallsStrikesOuts.outs;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0] = -1;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1] = -1;
    g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[2] = -1;
    g_BallsStrikesOuts.GameControls_StrikeBallBitVector = g_BallsStrikesOuts.balls + g_BallsStrikesOuts.strikes * 16;
    g_BallsStrikesOuts.howRunnerReachedBase = 0;
    g_Ball.totalFramesAtPlay = 0;
    g_FieldingLogic.playOverInd = 0;
    g_FieldingLogic.framesSincePlayEnded = 0;
    g_FieldingLogic.unused_always0__ = 0;
    g_FieldingLogic.hasProcessedFoulBall = 0;
    g_FieldingLogic.canEndPlayOnLooseBallInd = 0;
    g_FieldingLogic.always0_suppressErrorInd = 0;
    g_FieldingLogic.framesSince3rdOutWasMade = 0;
    g_RunningLogic.predictedHomeRunInd = 0;
    pauseControl.isPaused = 0;
    g_Practice.homeRunWaitSkipped = 0;
    if (g_GameLogic.playersResetPending != 0) {
        g_GameLogic.playersJustReset = 1;
        g_GameLogic.hudElementLoadingInd = 1;
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
    } else {
        g_GameLogic.playersJustReset = 0;
    }
    g_GameLogic.playersResetPending = 0;
    SetGameStatus(GAME_STATUS_AT_BAT);
    if (g_GameLogic.playOverInd != 0) {
        g_GameLogic.playOverInd--;
    }
    if (g_GameLogic.freeFieldingPracticeInd == 0 && g_GameLogic.gameStartBannerShownInd == 0) {
        QueueTextToDisplay(HUD_BANNER_GAME_START, 0);
        g_GameLogic.gameStartBannerShownInd = 1;
    }
    setRunnerOnBaseIndicators();
    setDefaultPlayTrackingVariables1();
    resetPlayHudFlags();
    resetBatterReaction();
    stopCrowdReactionSounds();
    if (sound_crowd_EffectsStruct.musicFadeState != 0) {
        sound_crowd_EffectsStruct.musicFadeState = 2;
        sound_crowd_EffectsStruct.musicFadeFrames = 0x78;
    }
}

// .text:0x0005EFEC size:0x168 mapped:0x8069E080
void atBatScreen(void) {
    if (g_GameLogic.freeFieldingPracticeInd != 0) {
        if (practice_checkForPause() != 0) {
            return;
        }
        if (g_Practice.pauseMenuLoading != 0) {
            return;
        }
    } else {
        match_checkForPause();
        if (pauseControl.isPaused != 0) {
            transitionToPauseScreen();
            return;
        }
    }
    if (g_GameLogic.frameCountdownAtBeginningOfAtBatLockout != 0) {
        g_GameLogic.frameCountdownAtBeginningOfAtBatLockout--;
    }
    atBat_Pitcher();
    atBat_batter();
    atBat_Fielders();
    running_main();
    processScoreChanges(0);
    if (g_GameLogic.freeFieldingPracticeInd == 0) {
        if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING || (g_BallsStrikesOuts.storedOuts == 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT)) {
            if (g_GameLogic.EventTriggers_EndOfGame == 0) {
                endOfGameCheck(0);
                if (g_GameLogic.EventTriggers_EndOfGame != 0) {
                    QueueTextToDisplay(HUD_BANNER_GAME_END, 0);
                } else if (g_Scores.sideRetiredBannerQueued == 0) {
                    QueueTextToDisplay(HUD_BANNER_SIDE_OVER, 0);
                    g_Scores.sideRetiredBannerQueued = 1;
                }
            }
        }
    }
    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_POST_HIT) {
        endBatterTransition();
    }
}

// .text:0x0005EE58 size:0x194 mapped:0x8069DEEC
void endBatterTransition(void) {
    if (g_Stats.replayInd != 0) {
        return;
    }
    recordPlayStatsForReplay();
    postPlayTrackStats();
    g_GameLogic.playOverInd = 0;
    if (g_GameLogic.freeFieldingPracticeInd != 0) {
        running_transferRunnerToNextIndex();
        iterateBatter(g_GameLogic.battingTeamIsHome);
    } else if (g_GameLogic.EventTriggers_EndOfGame != 0) {
        if (!g_d_GameSettings.exhibitionMatchInd) {
            if (g_GameLogic.homeTeamInd ^ (g_Scores.winnerCd == g_d_GameSettings.humanTeamNumber)) {
                challenge_checkRecruitment();
            }
        }
    } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        if (g_FieldingLogic.liveBallReason < PICKOFF_STEAL_CODE_PICKOFF ||
            g_FieldingLogic.liveBallReason > PICKOFF_STEAL_CODE_UNUSED_3 || g_BallsStrikesOuts.balls >= BALLS_PER_WALK) {
            iterateBatter(g_GameLogic.battingTeamIsHome);
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (g_Practice.practiceLevel == 7 || g_Practice.practiceLevel == 6) {
                running_transferRunnerToNextIndex();
            }
        }
    } else {
        running_transferRunnerToNextIndex();
        iterateBatter(g_GameLogic.battingTeamIsHome);
    }
    SetGameStatus(GAME_STATUS_TRANSITION);
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_NONE && g_Stats.replayPending == REPLAY_PENDING_REQUESTED) {
        g_Stats.replayPending = REPLAY_PENDING_QUEUED;
    }
    pauseAnimations();
    spawnStadiumAmbientParticles();
}

// .text:0x0005EDD8 size:0x80 mapped:0x8069DE6C
void simulateLiveBallCore(void) {
    ballPhysics();
    fielderMainFunction();
    running_main();
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        handleDeadBall();
    }
    processScoreChanges(0);
    checkIfPlayOver();
    if (g_GameLogic.freeFieldingPracticeInd == 0) {
        midPlay_trackStats();
        if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
            endOfGameCheck(0);
        }
    }
}

// .text:0x0005ED98 size:0x40 mapped:0x8069DE2C
void switchFromAtBatToLiveBall(void) {
    SetGameStatus(GAME_STATUS_LIVE_BALL);
    g_FieldingLogic.playOverCounter = 0;
    g_Pitcher.peachDaisyStarAnimationOn = 0;
}

// .text:0x0005E2C4 size:0xAD4 mapped:0x8069D358
void checkIfPlayOver(void) {
    int allRunnersDone = 1;
    int count = 0;
    s16 endFrame = FRAMES(120);
    int i;
    int showReplay;

    if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE &&
        g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        g_FieldingLogic.playOverCounter = 0;
        return;
    }
    if (g_FieldingLogic.canEndPlayOnLooseBallInd != 0 && g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] == 0) {
        if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING && g_RunningLogic.runnersOnFieldMask != 0) {
            g_FieldingLogic.playOverCounter = 0;
        }
        g_FieldingLogic.canEndPlayOnLooseBallInd = 0;
    }
    if (g_FieldingLogic.framesSincePlayEnded != 0) {
        if (g_FieldingLogic.framesSincePlayEnded < (S16_MAX - 1)) {
            g_FieldingLogic.framesSincePlayEnded++;
        } else {
            g_FieldingLogic.framesSincePlayEnded = S16_MAX;
        }
        if (g_FieldingLogic.framesSincePlayEnded > FRAMES(90)) {
            g_FieldingLogic.framesSincePlayEnded = 0;
#if VERSION < VERSION_JP // the demos also clear the play over flag here
            g_FieldingLogic.playOverInd = 0;
#endif
        }
    }
    for (i = 0; i < NUM_BASES; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
            if (g_Runners[i].baseStandingOn < 0) {
                allRunnersDone = 0;
            } else if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && g_Runners[i].overrun1BStage == OVERRUN_STAGE_NONE) {
                allRunnersDone = 0;
            } else if (g_Runners[i].baseStandingOn != g_Runners[i].currentBase) {
                allRunnersDone = 0;
            }
            if (g_Runners[i].tagUpStatus == TAG_UP_TYPE_MUST_RETURN) {
                allRunnersDone = 0;
            }
            if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                allRunnersDone = 0;
            }
            count++;
        }
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.practiceLevel != 6 &&
            g_Practice.practiceLevel != 7) {
            if (g_Practice.homeRunWaitSkipped == 0) {
                if (g_Controls[g_Practice.playerPort].newButtonInput & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                    g_Practice.homeRunWaitSkipped = 1;
                }
                endFrame = 0x12C;
            } else {
                endFrame = 0x2D;
            }
        } else {
            endFrame = FRAMES(120);
            if (g_GameLogic.homeRunWordAnimationCompletedInd == 0 && g_FieldingLogic.playOverCounter == endFrame - 2) {
                g_GameLogic.homeRunWordAnimationCompletedInd = 1;
                scoreAllActiveRunners();
            }
        }
#if VERSION >= VERSION_JP // the demos also end the play early on a foul that ends the game
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && g_GameLogic.EventTriggers_EndOfGame == 0) {
#else
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
#endif
        endFrame = FRAMES(60);
    } else if (g_GameLogic.EventTriggers_EndOfGame != 0 && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
        endFrame = FRAMES(120) + FRAMES(90);
        if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0) {
            QueueTextToDisplay(HUD_BANNER_GAME_END, 0);
        }
    } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        endFrame = FRAMES(120);
    } else if (count == 0 && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN && g_Ball.ballInitialHitDoneInd != 0 &&
               g_Ball.ballState != BALL_STATE_HIT) {
        endFrame = FRAMES(120);
    } else if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE || g_Ball.deadBallReason == DEAD_BALL_REASON_BALL_DEAD) {
            endFrame = FRAMES(120);
        } else {
            endFrame = FRAMES(60);
        }
    } else {
        if (g_GameLogic.playOver == 0 && g_Ball.ballState == BALL_STATE_LOOSE && g_GameLogic.walkOffWinInd == 0) {
            endFrame = FRAMES(300);
        }
        if (g_GameLogic.walkOffWinInd == 0) {
            if (g_Ball.ballState == BALL_STATE_HIT &&
                g_Runners[0].runnerStatus != RUNNER_STATUS_SCORED_DURING_PLAY) {
                g_FieldingLogic.playOverCounter = 0;
                return;
            }
            if (allRunnersDone == 0) {
                g_FieldingLogic.playOverCounter = 0;
                return;
            }
        }
    }
    if (g_FieldingLogic.playOverCounter < (S16_MAX - 1)) {
        g_FieldingLogic.playOverCounter++;
    } else {
        g_FieldingLogic.playOverCounter = S16_MAX;
    }
    if (g_GameLogic.framePlayEnd > endFrame) {
        if (g_FieldingLogic.playOverCounter > endFrame - EU_VALUE(FRAMES(-30), 90)) {
            g_FieldingLogic.playOverCounter = 0;
            g_FieldingLogic.framesSincePlayEnded = 0;
        }
    } else if (g_GameLogic.framePlayEnd < endFrame) {
        if (g_FieldingLogic.playOverInd != 0) {
            endFrame = g_GameLogic.framePlayEnd;
        }
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && g_Ball.matchFramesAndBallAngle.ballOverWallFrames == FRAMES(180) &&
        g_Stats.replayInd == 0) {
        recordPlayStatsForReplay();
    }
    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutMissionID != SCOUT_MISSION_NONE && g_Stats.replayInd == 0 &&
        g_GameLogic.playOver != 0 && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
        scoutState.scoutCountdown--;
        if (g_FieldingLogic.playOverCounter >= endFrame || scoutState.scoutCountdown <= 5) {
            recordPlayStatsForReplay();
        }
        if (scoutState.scoutCountdown == 5 && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
            g_GameLogic.walkOffWinInd = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            if (scoutState.scoutResult != SCOUT_RESULT_PENDING) {
                fadeOutMusicOverFrames(6);
            }
        }
        if (scoutState.scoutCountdown <= 0) {
            endPlayAndPickNextStatus();
        }
        if (g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN && g_Stats.replayPending != REPLAY_PENDING_NONE &&
            scoutState.scoutCountdown == FRAMES(30)) {
            g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] = 1;
        }
    } else if (g_FieldingLogic.playOverCounter >= endFrame) {
        if (g_Stats.replayInd == 0) {
            recordPlayStatsForReplay();
        }
        endPlayAndPickNextStatus();
    } else if (g_FieldingLogic.playOverCounter == endFrame - 6) {
        if (g_Stats.replayInd == 0 && g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] == 0 && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
            g_GameLogic.walkOffWinInd = 1;
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
    }
    if (g_FieldingLogic.playOverCounter == endFrame - FRAMES(30)) {
        determineIfReplayShouldPlay();
        showReplay = 1;
        g_GameLogic.playOver = 1;
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && g_Ball.foulBuntStrikeoutInd == 0) {
            g_GameLogic.playOver = 0;
            showReplay = 0;
        } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE &&
                   g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_4 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_NONE) {
            showReplay = 0;
            if (g_BallsStrikesOuts.outs < g_BallsStrikesOuts.storedOuts) {
                g_GameLogic.playOver = 0;
            }
        }
        if (g_Stats.replayPending != REPLAY_PENDING_NONE) {
            showReplay = 1;
        }
        if (showReplay != 0) {
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = FRAMES(30) - 1;
        }
        g_FieldingLogic.playOverInd = 1;
        g_FieldingLogic.framesSincePlayEnded = 1;
        if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_ACTIVE) {
            if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL || g_Ball.foulBuntStrikeoutInd != 0) {
                int team;

                if (g_BallsStrikesOuts.outs > g_BallsStrikesOuts.storedOuts) {
                    g_GameLogic.starChanceState = STAR_CHANCE_STATE_WON_BY_FIELDING_TEAM;
                    team = g_GameLogic.teamFielding;
                } else {
                    g_GameLogic.starChanceState = STAR_CHANCE_STATE_WON_BY_BATTING_TEAM;
                    team = g_GameLogic.teamBatting;
                }
                if (g_GameLogic.TeamStars[team] < MAX_TEAM_STARS && g_GameLogic.EventTriggers_EndOfGame == 0) {
                    g_GameLogic.TeamStars[team]++;
                    if (g_Stats.replayInd == 0) {
                        playSoundEffect(SFX_STAR_EARNED);
                    }
                }
            }
        }
        if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutMissionID != SCOUT_MISSION_NONE &&
            g_Stats.replayInd == 0 && g_GameLogic.playOver != 0) {
            scoutFlag_checkMissionSuccess();
            if (g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
                scoutState.scoutCountdown = 0x78;
            }
            if (scoutState.scoutFlag == 0) {
                if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) {
                    g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 1;
#if VERSION >= VERSION_JP // the demos show the result after a steal or pickoff only for one mission
                } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING || scoutState.scoutResult != SCOUT_RESULT_PENDING) {
                    g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 1;
                } else {
                    scoutState.scoutCountdown = 8;
                }
#else
                } else if (scoutState.scoutMissionID == SCOUT_MISSION_STEAL_SECOND_BASE && scoutState.scoutResult != SCOUT_RESULT_PENDING) {
                    g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 1;
                } else if (scoutState.scoutResult == SCOUT_RESULT_PENDING) {
                    scoutState.scoutCountdown = 8;
                }
#endif
            } else if (g_Stats.replayPending != REPLAY_PENDING_NONE) {
                scoutState.scoutCountdown = endFrame - EU_VALUE(FRAMES(-16), 76);
            } else {
                scoutState.scoutCountdown = 8;
            }
        }
        g_Stats.unused_playEndHandledInd = 1;
    } else if (g_FieldingLogic.playOverCounter - 1 == endFrame - FRAMES(30)) {
        if (scoutState.scoutResult == SCOUT_RESULT_PENDING && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN &&
            g_Stats.replayPending != REPLAY_PENDING_NONE) {
            g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] = 1;
        }
    }
    g_GameLogic.framePlayEnd = endFrame;
    g_GameLogic.CountdownUntilFade = endFrame - g_FieldingLogic.playOverCounter;
}

// .text:0x0005DF54 size:0x370 mapped:0x8069CFE8
void endPlayAndPickNextStatus(void) {
    int didTransition = 0;

    if (g_Stats.replayInd != 0) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO && g_SimulationControl.demoExitInd != 0) {
        return;
    }
    g_GameLogic.playersResetPending = 1;
    g_GameLogic.playersJustReset = 1;
    g_GameLogic.hudHiddenBetweenPlays = 1;
    g_GameLogic.playBatterWalkupAnimation = 0;
    postPitchStatUpdating(1);
    trackLastPitchInfo();
    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE && g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING &&
        g_GameLogic.EventTriggers_EndOfGame == 0) {
        didTransition = handleABEndEvent();
    }
    postPlayTrackStats();
    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutResult != SCOUT_RESULT_PENDING) {
        scoutState.scoutMissionID = SCOUT_MISSION_NONE;
        scoutState.scoutResult = SCOUT_RESULT_PENDING;
    }
    if (g_GameLogic.EventTriggers_EndOfGame != 0) {
        SetGameStatus(GAME_STATUS_TRANSITION);
        didTransition = 1;
    } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        SetGameStatus(GAME_STATUS_TRANSITION);
        if (g_FieldingLogic.liveBallReason >= PICKOFF_STEAL_CODE_PICKOFF &&
            g_FieldingLogic.liveBallReason <= PICKOFF_STEAL_CODE_UNUSED_3 && g_BallsStrikesOuts.balls < BALLS_PER_WALK && g_BallsStrikesOuts.strikes < STRIKES_PER_OUT) {
            if (g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome] == 1) {
                storedInningInfo.timesThroughLineup[g_GameLogic.battingTeamIsHome]--;
            }
        } else {
            iterateBatter(g_GameLogic.battingTeamIsHome);
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (g_Practice.practiceLevel == 7 || g_Practice.practiceLevel == 6) {
                running_transferRunnerToNextIndex();
            }
        }
        didTransition = 1;
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && g_Ball.foulBuntStrikeoutInd == 0) {
        running_resetRunnersAfterFoulBall();
        SetGameStatus(GAME_STATUS_DEFAULT);
        didTransition = 1;
    } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE &&
               g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_4) {
        running_transferRunnerToNextIndex();
        if (didTransition != 0) {
            iterateBatter(g_GameLogic.battingTeamIsHome);
            SetGameStatus(GAME_STATUS_TRANSITION);
            didTransition = 1;
        } else {
            SetGameStatus(GAME_STATUS_0xA);
            didTransition = 1;
        }
    } else {
        running_transferRunnerToNextIndex();
        iterateBatter(g_GameLogic.battingTeamIsHome);
        SetGameStatus(GAME_STATUS_TRANSITION);
        didTransition = 1;
    }
    pauseAnimations();
#if VERSION >= VERSION_JP // the demos never turn the animation effects off
    setAnimEffectsEnabled(0);
#endif
    spawnStadiumAmbientParticles();
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_NONE && g_Stats.replayPending == REPLAY_PENDING_REQUESTED && didTransition != 0) {
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && g_Stats.replayInd == 0) {
            SetGameStatus(GAME_STATUS_HOMERUN_LAP);
        } else {
            g_Stats.replayPending = REPLAY_PENDING_QUEUED;
            stopStreamedMusic();
        }
#if VERSION >= VERSION_US
        setAnimEffectsEnabled(1);
#endif
    }
}

// .text:0x0005DD30 size:0x224 mapped:0x8069CDC4
void handleDeadBall(void) {
    int count = 0;
    int i;

    if (g_Ball.deadBallRBIsAddedInd != 0) {
        return;
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
        if (g_Runners[2].runnerStatus != RUNNER_STATUS_NONE) {
            g_Runners[2].scoredOnDeadBall = 1;
            count = 1;
        }
        if (g_Runners[3].runnerStatus != RUNNER_STATUS_NONE) {
            g_Runners[DEMO_VALUE(2, 3)].scoredOnDeadBall = 1; // BUG: the demos mark the runner from second again
            count++;
        }
        if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 &&
            g_Scores.scores[0].total == g_Scores.inningRunsAtStartOfPlay && count == 2) {
            g_Runners[2].scoredOnDeadBall = 0;
            count = 1;
        }
        g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1] = g_Scores.inningRunsAtStartOfPlay;
        g_Ball.deadBallRBIsAddedInd = 1;
        storedInningInfo.rbisWaitingToBeAddedToScore = count;
        g_Scores.runsWaitingToBeAddedToScore = count;
#if VERSION >= VERSION_JP // the demos leave the ball in the air
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
        }
#endif
    } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_BALL_DEAD) {
        for (i = 3; i >= 0; i--) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                (i >= 2 || g_Runners[i].baseReachedAtTimeOfThrow >= 2)) {
                g_Runners[i].scoredOnDeadBall = 1;
                count++;
            }
            if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 &&
                g_Scores.scores[0].total < g_Scores.scores[1].total + count) {
                break;
            }
        }
        g_Scores.runsWaitingToBeAddedToScore = count;
        g_Ball.deadBallRBIsAddedInd = 1;
        storedInningInfo.rbisWaitingToBeAddedToScore = count;
#if VERSION >= VERSION_JP // the demos leave the ball in the air
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
        }
#endif
    }
}

// .text:0x0005DCE0 size:0x50 mapped:0x8069CD74
int handleABEndEvent(void) {
    int result = 0;

    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
        resetBatterCount();
        result = 1;
    } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK) {
        handleHPBORRunnerAdvance();
        result = 1;
    }
    return result;
}

// .text:0x0005DA9C size:0x244 mapped:0x8069CB30
void settingGameStatus(void) {
    releaseRunnerActors();
    if (g_GameLogic.EventTriggers_EndOfGame != 0) {
        if (!g_d_GameSettings.exhibitionMatchInd) {
            if (g_GameLogic.homeTeamInd ^ (g_Scores.winnerCd == g_d_GameSettings.humanTeamNumber)) {
                if (g_d_GameSettings.bJMatchInd != 1 ||
                    (g_GameLogic.homeTeamInd ^ (g_Scores.winnerCd != g_d_GameSettings.humanTeamNumber)) == 0) {
                    challenge_checkRecruitment();
                }
            }
        }
        endOfGameStats_MVP();
    }
    g_GameLogic.writeOnly_always0 = 0;
    g_GameLogic.writeOnly_always0_2 = 0;
    g_GameLogic.playOverInd = 0;
    g_Scores.runsScoredLastPlay = g_Scores.scores[g_GameLogic.battingTeamIsHome].total - g_Scores.battingTeamScoreAtStartOfPlay;
    g_Pitcher._15D = 0;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO &&
        (FrameCountOfEntireGame.frameCount >= 0x2A30 || g_SimulationControl.demoExitInd != 0)) {
        g_GameLogic.framesOfExitingToMenu = 1;
    } else if (g_GameLogic.EventTriggers_EndOfGame != 0) {
        goToInningTransitionOrEndOfGame();
    } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        goToInningTransitionOrEndOfGame();
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    }
}

// .text:0x0005D9F8 size:0xA4 mapped:0x8069CA8C
void goToInningTransitionOrEndOfGame(void) {
    if (g_Stats.replayInd == 0) {
        g_Pitcher._15C = 0;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO && g_Scores.halfInning == 0) {
            g_GameLogic.framesOfExitingToMenu = 1;
        } else if (g_GameLogic.EventTriggers_EndOfGame != 0) {
            SetGameStatus(GAME_STATUS_END_OF_GAME);
        } else {
            SetGameStatus(GAME_STATUS_INNING_TRANSITION);
        }
    }
}

// .text:0x0005D5E8 size:0x410 mapped:0x8069C67C
void inningChange(void) {
    int i;
    int charID;

    if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_SWITCH_HALF) {
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        switchHalfInning();
        inningImportanceAI();
        g_MatchHudState[MATCH_HUD_FIELDERS_LOAD_STEP] = 0;
        g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] = 0;
        highLevelSimulationFlag[3] = 0;
        hugeAnimStruct.shadowMapOn = 0;
        g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_LOAD_FIELDING_TEAM;
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_LOAD_FIELDING_TEAM) {
        if (loadFieldingTeamGraphics() != 0) {
            hugeAnimStruct._3081 = 0;
            g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_LOAD_FIELDERS;
        }
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_LOAD_FIELDERS) {
        for (i = 1; i < PLAYERS_PER_TEAM + 1; i++) {
            if (g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][1] == FIELDING_POSITION_CATCHER) {
                charID = inMemRoster[g_GameLogic.teamFielding]
                                    [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][0]]
                                        .stats.CharID;
            }
        }
        if (loadFielderActors(charID) != 0) {
            hugeAnimStruct._3081 = 0;
            g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_LOAD_PITCHER;
        }
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_LOAD_PITCHER) {
        if (loadPitcherActor() != 0) {
            g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_WAIT_FOR_CAMERA;
        }
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_WAIT_FOR_CAMERA) {
        if (g_GameLogic.framesInGameStatus >= FRAMES(120)) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_B | INPUT_BUTTON_A)) {
                g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_FADE_OUT;
            }
        }
        if (camScript_isFinished() != 0) {
            g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_FADE_OUT;
        }
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_FADE_OUT) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_WAIT_FOR_FADE;
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_WAIT_FOR_FADE) {
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = INNING_CHANGE_STEP_PREPARE_NEXT_PLAY;
        }
    } else if (g_GameLogic.gameStatusStep == INNING_CHANGE_STEP_PREPARE_NEXT_PLAY) {
        pauseAnimations();
        spawnStadiumAmbientParticles();
        hugeAnimStruct.shadowMapOn = 1;
        camScript_stop();
        camScript_releaseFov();
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    }
}

// .text:0x0005D51C size:0xCC mapped:0x8069C5B0
void switchHalfInning(void) {
    if (g_Scores.halfInning == 0) {
        g_Scores.halfInning = 1;
    } else {
        g_Scores.halfInning = 0;
        g_Scores.Inning++;
    }
    g_GameLogic.battingTeamIsHome ^= 1;
    g_GameLogic.fieldingTeamIsHome ^= 1;
    g_GameLogic.teamBatting ^= 1;
    g_GameLogic.teamFielding ^= 1;
    g_GameLogic.pausesThisHalfInning[0] = 0;
    g_GameLogic.pausesThisHalfInning[1] = 0;
    g_Scores.battingTeamScoreAtStartOfPlay = g_Scores.scores[g_Scores.halfInning].total;
    resetCount();
    running_resetRunners();
    resetInMemBall();
    resetInMemPitcher();
    resetInMemFielders();
    resetGameControlVars_duringNewInning();
    resetVsSituationsForInning();
}

// .text:0x0005D3FC size:0x120 mapped:0x8069C490
void inningImportanceAI(void) {
    GameInitVariables* settings = &g_d_GameSettings;

    g_GameLogic.writeOnly_always0 = 0;
    g_GameLogic.writeOnly_always0_2 = 0;
    g_RunningLogic._11 = 0;
    g_RunningLogic.predictedHomeRunInd = 0;
    g_RunningLogic.runnersAtStartOfPlayMask = 0;
    g_Scores.inningPhase = evaluateInningCondition(g_Scores.Inning);
    g_Scores.runsScoredLastPlay = 0;
    g_Scores.atBatTransitionsThisInning = 0;
    scoutState.scoutFlag = 0;
    clearInningOverBannerFlag();
    if (!settings->exhibitionMatchInd) {
        resetScoutChanceTier();
    }
}

// .text:0x0005D094 size:0x368 mapped:0x8069C128
void endOfGameCheck(int afterRunScored) {
    if (g_GameLogic.EventTriggers_EndOfGame != 0) {
        return;
    }
    if (afterRunScored == 0) {
        if (g_Scores.Inning >= g_Scores.inningLimit) {
            if (g_Scores.halfInning == 0) {
                if (g_Scores.scores[0].total >= g_Scores.scores[1].total) {
                    return;
                }
                g_Scores.winnerCd = 1;
                g_GameLogic.EventTriggers_EndOfGame = 1;
                g_GameLogic.winType = WIN_TYPE_2;
            } else if (g_Scores.scores[0].total < g_Scores.scores[1].total) {
                g_Scores.winnerCd = 1;
                g_GameLogic.EventTriggers_EndOfGame = 1;
                g_GameLogic.winType = WIN_TYPE_2;
            } else if (g_Scores.scores[0].total > g_Scores.scores[1].total) {
                g_Scores.winnerCd = 0;
                g_GameLogic.EventTriggers_EndOfGame = 1;
                g_GameLogic.winType = WIN_TYPE_1;
            } else {
                if (g_Scores.Inning < g_Scores.maxNumberOfExtraInnings) {
                    return;
                }
                g_Scores.winnerCd = WINNER_CD_TIE;
                g_GameLogic.EventTriggers_EndOfGame = 1;
                g_GameLogic.winType = WIN_TYPE_4;
            }
        } else {
            int diff;

            if (g_Scores.mercyThreshold == 0) {
                return;
            }
            if (g_Scores.halfInning == 0) {
                return;
            }
            diff = g_Scores.scores[g_GameLogic.battingTeamIsHome].total -
                   g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
            if (diff >= g_Scores.mercyThreshold) {
                g_Scores.winnerCd = 1;
                g_GameLogic.EventTriggers_EndOfGame = 1;
                g_GameLogic.winType = WIN_TYPE_6;
                QueueTextToDisplay(HUD_BANNER_MERCY_END, 0);
            } else {
                if (diff > -g_Scores.mercyThreshold) {
                    return;
                }
                g_Scores.winnerCd = 0;
                g_GameLogic.EventTriggers_EndOfGame = 1;
                g_GameLogic.winType = WIN_TYPE_5;
                QueueTextToDisplay(HUD_BANNER_MERCY_END, 0);
            }
        }
    } else if (afterRunScored == 1) {
        if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning == 1) {
            if (g_Scores.scores[0].total >= g_Scores.scores[1].total) {
                return;
            }
            g_Scores.winnerCd = 1;
            g_GameLogic.EventTriggers_EndOfGame = 1;
            g_GameLogic.winType = WIN_TYPE_3;
        } else {
            if (g_Scores.halfInning == 0) {
                return;
            }
            if (g_Scores.mercyThreshold == 0) {
                return;
            }
            if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total -
                    g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total <
                g_Scores.mercyThreshold) {
                return;
            }
            g_Scores.winnerCd = 1;
            g_GameLogic.EventTriggers_EndOfGame = 1;
            g_GameLogic.winType = WIN_TYPE_6;
            QueueTextToDisplay(HUD_BANNER_MERCY_END, 0);
        }
    } else {
        return;
    }
    challenge_onGameEnd();
    if (g_GameLogic.winType == WIN_TYPE_5 || g_GameLogic.winType == WIN_TYPE_6) {
        if (!g_d_GameSettings.exhibitionMatchInd) {
            if (g_d_GameSettings.humanTeamNumber == (g_Scores.winnerCd ^ g_GameLogic.homeTeamInd)) {
                recruitWholeTeamAfterMercy();
                g_d_GameSettings.someChallengeModeFlag = 1;
            }
        }
    }
}

// .text:0x0005CFD0 size:0xC4 mapped:0x8069C064
void challenge_onGameEnd(void) {
    ChallengeState* tracker = &g_Challenge;
    int a = tracker->captain;
    int b = tracker->opponentCaptain;

    if (!g_d_GameSettings.exhibitionMatchInd) {
        if (g_Scores.winnerCd <= 1) {
            if (g_Scores.winnerCd ^ (g_GameLogic.homeTeamInd == scoutState.humanTeam)) {
                if ((tracker->stage >= 4 && b == CHALLENGE_CAPTAIN_BOWSER) ||
                    (tracker->stage >= 5 && (int)tracker->finalBowserMatch == 1 && a == CHALLENGE_CAPTAIN_BOWSER)) {
                    g_GameLogic.playOverFadeOutStarted = 0;
                }
                challenge_leftoverTeammatesJoinBowserJr();
            }
        }
    }
}

// .text:0x0005CDB4 size:0x21C mapped:0x8069BE48
void endOfMatch(void) {
    switch (g_GameLogic.gameStatusStep) {
    case END_OF_MATCH_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.scoreBook_teamDisplayed = 0;
        g_MatchHudState[MATCH_HUD_FIELDERS_LOAD_STEP] = 0;
#if VERSION >= VERSION_JP // not in the demos
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
#endif
        g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_WAIT_FOR_SCOREBOARD;
        break;
    case END_OF_MATCH_STEP_WAIT_FOR_SCOREBOARD:
        if (g_GameLogic.playOverFadeOutStarted >= 0 && g_GameLogic.scoreBook_teamDisplayed == 0) {
            break;
        }
        if (g_GameLogic.framesInGameStatus >= FRAMES(40)) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_B | INPUT_BUTTON_A)) {
#if VERSION < VERSION_JP // the demos stop the camera before the fade, not when the screen is covered
                camScript_stop();
                camScript_releaseFov();
#endif
                g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_FADE_OUT;
            }
        }
        if (camScript_isFinished() != 0) {
#if VERSION < VERSION_JP // the demos stop the camera before the fade, not when the screen is covered
            camScript_stop();
            camScript_releaseFov();
#endif
            g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_FADE_OUT;
        }
        break;
    case END_OF_MATCH_STEP_FADE_OUT:
        if (!g_d_GameSettings.exhibitionMatchInd && g_d_GameSettings.bJMatchInd == 1) {
            changeSceneWithPortrait(
                SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.captain]);
        } else {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        fadeOutMusicOverFrames(-1);
        g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_WAIT_FOR_FADE;
        break;
    case END_OF_MATCH_STEP_WAIT_FOR_FADE:
        if (sceneTransition.covered != 0) {
#if VERSION >= VERSION_JP // the demos have already stopped the camera
            camScript_stop();
            camScript_releaseFov();
#endif
            g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_CHOOSE_SCREEN;
        }
        break;
    case END_OF_MATCH_STEP_CHOOSE_SCREEN:
        if (g_GameLogic.playOverFadeOutStarted >= 0) {
            SetGameStatus(GAME_STATUS_MVP_END_GAME);
#if VERSION >= VERSION_JP // the demos let the music fade out by itself
            stopStreamedMusic();
#endif
        } else if (!g_d_GameSettings.exhibitionMatchInd && g_d_GameSettings.bJMatchInd == 1) {
            g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_STOP_MUSIC;
        } else {
            SetGameStatus(GAME_STATUS_MVP_END_GAME);
#if VERSION >= VERSION_JP // the demos let the music fade out by itself
            stopStreamedMusic();
#endif
        }
        break;
    case END_OF_MATCH_STEP_STOP_MUSIC:
        stopStreamedMusic();
        g_GameLogic.gameStatusStep = END_OF_MATCH_STEP_EXIT;
        break;
    case END_OF_MATCH_STEP_EXIT:
        g_GameLogic.exitingToMenu = 1;
        g_GameLogic.framesOfExitingToMenu = 1;
        break;
    }
    if (g_GameLogic.playOverFadeOutStarted >= 0 && g_GameLogic.scoreBook_teamDisplayed == 0) {
        g_GameLogic.teamFielding = g_GameLogic.playOverFadeOutStarted;
        g_GameLogic.scoreBook_teamDisplayed = loadFieldingTeamGraphics();
    }
}

// gameStatusStep values of GAME_STATUS_0xA
typedef enum _LOAD_RUNNERS_THEN_PLAY_STEP {
    LOAD_RUNNERS_THEN_PLAY_STEP_START = 0,             // clears the runners and releases their actors
    LOAD_RUNNERS_THEN_PLAY_STEP_WAIT_FOR_ACTORS = 1,   // loads the runner actors, then starts the play
} LOAD_RUNNERS_THEN_PLAY_STEP;

// .text:0x0005CD24 size:0x90 mapped:0x8069BDB8
void loadRunnersThenStartPlay(void) {
    if (g_GameLogic.gameStatusStep == LOAD_RUNNERS_THEN_PLAY_STEP_START) {
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
        running_initRunner();
        clearVsMatchupFlag();
        releaseRunnerActors();
        g_GameLogic.gameStatusStep++;
    } else if (g_GameLogic.gameStatusStep == LOAD_RUNNERS_THEN_PLAY_STEP_WAIT_FOR_ACTORS) {
        if (loadRunnerActors() != 0) {
            highLevelSimulationFlag[2] = 0;
            SetGameStatus(GAME_STATUS_DEFAULT);
        }
    }
}

// .text:0x0005C74C size:0x5D8 mapped:0x8069B7E0
void processScoreChanges(int ignoreOuts) {
    int runnersOut = 0;
    u64 total = 0;
    s32 i;
    int diff;

    if (!((g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) &&
          g_Scores.runsWaitingToBeAddedToScore > 0)) {
        if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT && g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
            return;
        }
        if (g_Scores.runsWaitingToBeAddedToScore <= 0) {
            return;
        }
        if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING && ignoreOuts != 1) {
            return;
        }
        if (g_Stats.replayInd != 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            return;
        }
        if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 &&
            g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
            int homeTotal = g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
            int awayTotal = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total + 1;

            if (homeTotal + g_Scores.runsWaitingToBeAddedToScore > awayTotal) {
                g_Scores.runsWaitingToBeAddedToScore = awayTotal - homeTotal;
            }
            if (g_Scores.runsWaitingToBeAddedToScore < 0) {
                g_Scores.runsWaitingToBeAddedToScore = 0;
            }
        }
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) {
            if (g_Ball.ballInitialHitDoneInd == 0) {
                return;
            }
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR || g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
                return;
            }
        }
        for (i = 0; i < (int)ARRAY_COUNT(g_Runners); i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[i].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                runnersOut++;
            }
        }
#if VERSION >= VERSION_JP // the demos also hold back the runs of a home run or a ground rule double
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE)
#endif
        {
            const int* outs = &g_BallsStrikesOuts.outs;

            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                if (g_BallsStrikesOuts.forcedOutToEndInningInd == 1) {
                    return;
                }
                if (g_BallsStrikesOuts.storedOuts == 2 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                    return;
                }
            } else if (*outs + runnersOut >= OUTS_PER_HALF_INNING) {
                return;
            }
        }
    }
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
        for (i = 0; i < (int)ARRAY_COUNT(g_Runners); i++) {
            if (g_Runners[i].countsTowardRBI != 0 && g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                if (g_Stats.replayInd == 0) {
                    storedInningInfo.rbisWaitingToBeAddedToScore++;
                }
                g_Runners[i].countsTowardRBI = 0;
            }
        }
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1] =
            g_Scores.inningRunsAtStartOfPlay + g_RunningLogic.nOffensivePlayersAtStartOfPlay;
        g_Scores.runsScoredThisPlay = g_RunningLogic.nOffensivePlayersAtStartOfPlay;
    } else {
        g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1] += g_Scores.runsWaitingToBeAddedToScore;
        g_Scores.runsScoredThisPlay += g_Scores.runsWaitingToBeAddedToScore;
    }
    if (g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1] > MAX_SCORE) {
        g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1] = MAX_SCORE;
    }
    for (i = 1; i < 1 + (int)ARRAY_COUNT(g_Scores.scores[0].byInning); i++) {
        total += g_Scores.scores[g_Scores.halfInning].byInning[i - 1];
    }
    if (total > MAX_SCORE) {
        total = MAX_SCORE;
    }
    g_Scores.scores[g_Scores.halfInning].total = total;
    diff = g_Scores.scores[0].total - g_Scores.scores[1].total;
    if (diff < S16_MIN) {
        diff = S16_MIN;
    }
    if (diff > S16_MAX) {
        diff = S16_MAX;
    }
    if (diff < 0) {
        diff = -diff;
    }
    g_Scores.scoreDifference = diff;
    updatePitcherStatsOnScoreChange();
    g_Scores.runsWaitingToBeAddedToScore = 0;
    if (g_Pitcher.strikeOutOrWalk != AT_BAT_END_WALK && g_Pitcher.strikeOutOrWalk != AT_BAT_END_HIT_BY_PITCH &&
        g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
        g_MatchHudState[MATCH_HUD_RUN_SCORED] = 1;
    }
    if (g_Stats.replayInd == 0 && g_Pitcher.strikeOutOrWalk != AT_BAT_END_WALK &&
        g_Pitcher.strikeOutOrWalk != AT_BAT_END_HIT_BY_PITCH) {
        playSoundEffect(SFX_RUN_SCORED);
    }
    endOfGameCheck(1);
}

// .text:0x0005C69C size:0xB0 mapped:0x8069B730
void transitionToLiveBallWithoutContact(int isSteal) {
    g_Ball.framesSinceHit = 100;
    g_Ball.framesSincePickOff = 0;
    g_FieldingLogic.liveBallReason = isSteal + 1;
    g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_NORMAL;
    SetGameStatus(GAME_STATUS_LIVE_BALL);
    g_FieldingLogic.playOverCounter = 0;
    g_Pitcher.peachDaisyStarAnimationOn = 0;
    stealSetFielders();
    running_cancelLeadoffs();
    if (g_BallsStrikesOuts.balls >= BALLS_PER_WALK) {
        g_Runners[0].runnerStatus = RUNNER_STATUS_WALK_WHILE_STEALING;
    } else {
        g_Runners[0].runnerStatus = RUNNER_STATUS_SCORED_DEAD_BALL;
    }
}

// .text:0x0005C5C8 size:0xD4 mapped:0x8069B65C
void scoreAllActiveRunners(void) {
    int i;

    for (i = 0; i < NUM_BASES; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD ||
            g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY ||
            g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DEAD_BALL) {
            g_Scores.runsWaitingToBeAddedToScore++;
            g_Runners[i].runnerStatus = RUNNER_STATUS_SCORED_DURING_PLAY;
        }
    }
}

// .text:0x0005C530 size:0x98 mapped:0x8069B5C4
int evaluateInningCondition(int inning) {
    if (inning > g_Scores.inningLimit) {
        return INNING_PHASE_EXTRA;
    }
    if (g_Scores.inningLimit <= 3) {
        if (g_Scores.inningLimit == inning && g_Scores.halfInning != 0) {
            return INNING_PHASE_FINAL;
        }
        return INNING_PHASE_NONE;
    }
    if (inning == g_Scores.inningLimit) {
        return INNING_PHASE_FINAL;
    }
    if ((g_Scores.inningLimit == INNINGS_PER_GAME && inning >= 7) || (g_Scores.inningLimit == 7 && inning >= 6)) {
        return INNING_PHASE_LATE;
    }
    if (inning >= 4) {
        return INNING_PHASE_MIDDLE;
    }
    return INNING_PHASE_EARLY;
}

// .text:0x0005C418 size:0x118 mapped:0x8069B4AC
void demo_checkForExit(void) {
    int skippable = 0;

    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL ||
        (u8)(g_GameLogic.gameStatus - GAME_STATUS_HOMERUN_END) <= 3 ||
        g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
        skippable = 1;
    }
    if (g_SimulationControl.demoExitInd == 0) {
        if (g_PadInput[0].trg & INPUT_BUTTON_START) {
            g_SimulationControl.demoExitInd = 1;
#if VERSION < VERSION_JP // only the demos print this line
            OSReport("sNm_MatchDemoEndCont %d\n", g_GameLogic.gameStatus);
#endif
        }
    } else {
        if (skippable != 0) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
#if VERSION < VERSION_JP // the demos wait for a running load; they don't cancel it
        if (sceneTransition.covered != 0 && g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING && skippable != 0) {
            g_MatchHudState[MATCH_HUD_REMOVE_ALL] = 1;
            g_GameLogic.framesOfExitingToMenu = 1;
        }
#else
        if (sceneTransition.covered != 0 && skippable != 0) {
            if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
                g_MatchHudState[MATCH_HUD_REMOVE_ALL] = 1;
                g_GameLogic.framesOfExitingToMenu = 1;
            } else if (g_SimulationControl.demoExitLoadCancelled == 0) {
                handleDVDCancelAndARQRemoval();
                g_SimulationControl.demoExitLoadCancelled = 1;
            }
        }
#endif
    }
}
