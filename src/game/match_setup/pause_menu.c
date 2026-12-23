#include "game/match_setup/pause_menu.h"
#include "game/match_setup/game_logic_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "game/animation/scene_effects.h"
#include "game/baserunning/runner.h"
#include "game/fielding/fielder.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_end.h"
#include "game/pitching/pitcher.h"
#include "game/character_stats.h"
#include "game/camera/camera.h"
#include "main/model/model.h"
#include "main/ui/scene_transition.h"
#include "main/frontend/character_select.h"
#include "main/ui/spani_default.h"
#include "game/batting/batter.h"
#include "game/hud/match_hud_state.h"
#include "musyx/musyx.h"
#include "game/camera/camera_script.h"
#define REP_HEADER_DATA_FN getRepHeaderData_pauseMenu
#include "header_rep_data.h"
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/system/main.h"
#include "game/sound/m_sound.h"
#include "main/sound/sound_ids.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/match_loading.h"
#include "game/match_setup/match_transitions.h"
#include "game/match_setup/roster_init.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/team_management.h"

// Common .bss owned by this TU (0x34C90-0x34EF4): the pause menu is the main
// user of the block, between m_sound.c's commons and g_Practice's.
PauseControl pauseControl;

extern u8 CommonUIFiles_pauseMenu[0x3E0];

// pauseControl.cpuSwapStep: the button presses the CPU sends to swap two players on the lineup screen.
typedef enum _CPU_SWAP_STEP {
    CPU_SWAP_STEP_MOVE_DOWN = 0,         // presses DOWN three times (pauseControl.cpuSwapStepCount)
    CPU_SWAP_STEP_PICK_UP = 1,           // presses A to pick up the first player
    CPU_SWAP_STEP_WAIT = 2,              // waits two presses, then moves on
    CPU_SWAP_STEP_MOVE_TO_POSITION = 3,  // only moves the cursor to the target position; CPU_SWAP_STEP_PLACE presses A
    CPU_SWAP_STEP_PLACE = 4,             // presses A to place the player
    CPU_SWAP_STEP_PRESS_B = 5,           // waits two presses, then presses B
    CPU_SWAP_STEP_FINISH_PITCHER_CHANGE = 6, // presses A and sets cpuPitcherChangeDone for the fielding team
} CPU_SWAP_STEP;
// The options of one pause menu, top to bottom.
typedef struct PauseOptionList {
    /* 0x0 */ u8 count;
    /* 0x1 */ E(u8, PAUSE_OPTION) options[7];
} PauseOptionList;

extern PauseOptionList pauseMenuOptions[2][2];
void pauseMenu_handleBattingTeamInput(void);
void pauseMenu_handleFieldingTeamInput(void);

void loadPauseMenu(void);
void pauseMenu_updateFieldingTeamMenu(void);
void pauseMenu_resumeAfterLineupChange(void);
void positionSwap(void);
void controlOptionsMenu(void);
void positionSwapScreenInputs(void);
void pauseMenu_updateBattingTeamMenu(void);

// Applies each human team's auto-run and auto-fielding options to the game logic.
static inline void pauseMenu_applyTeamControlOptions(int i) {
    if (g_GameLogic.teamIsCPU[i] == FALSE) {
        if (TEAM_CONTROL_OPTIONS(i).autoRunning != FALSE) {
            g_GameLogic.autoRunningInd[g_GameLogic.homeTeamInd ^ i] = TRUE;
        } else {
            g_GameLogic.autoRunningInd[g_GameLogic.homeTeamInd ^ i] = FALSE;
        }
        if (TEAM_CONTROL_OPTIONS(i).autoFielding != FALSE) {
            g_GameLogic.teamAIInd[g_GameLogic.homeTeamInd ^ i] = TRUE;
            g_GameLogic.autoFielding[g_GameLogic.homeTeamInd ^ i] = TRUE;
        } else {
            g_GameLogic.teamAIInd[g_GameLogic.homeTeamInd ^ i] = FALSE;
            g_GameLogic.autoFielding[g_GameLogic.homeTeamInd ^ i] = FALSE;
        }
    }
}

// Plays the pause menu's sound effect `sfx` with the table's per-entry volume byte.
static inline void pauseMenu_playSound(int sfx, int tableIndex) {
    sndFXStartEx(sfx, menuFxVolumes[tableIndex], SOUND_PAN_CENTER, 0);
}

// Injects `button` as the pause menu's simulated button input and restarts the input delay.
static inline void pauseMenu_pressButton(int button) {
    pauseControl.input[PAUSE_INPUT_HELD] = button;
    pauseControl.input[PAUSE_INPUT_NEW] = button;
    pauseControl.input[PAUSE_INPUT_REPEAT] = button;
    pauseControl.cpuInputDelay = 0xD;
}

void setPausedTo0AndOtherStateVars(void) {
    pauseControl.isPaused = 0;
    pauseControl._1D6 = 0;
    pauseControl._1D7 = 0;
}

void pauseMenu_setScreen(int screen) {
    pauseControl.screen = screen;
    pauseControl.state = 0;
    pauseControl.counter = 0;
    pauseControl._00E = 0;
    pauseControl._010 = 0;
}

BOOL pauseMenu_simulateButton(int button) {
    if (pauseControl.cpuInputDelay <= 0) {
        pauseControl.input[PAUSE_INPUT_HELD] = button;
        pauseControl.input[PAUSE_INPUT_NEW] = button;
        pauseControl.input[PAUSE_INPUT_REPEAT] = button;
        pauseControl.cpuInputDelay = 0xD;
        return TRUE;
    }
    return FALSE;
}

void match_checkForPause(void) {
    if (hugeAnimStruct.loadSlots[0].state != FALSE) {
        return;
    }
    if (hugeAnimStruct.loadSlots[1].state != FALSE) {
        return;
    }
#if VERSION >= VERSION_US
    if (hugeAnimStruct.loadSlots[2].state != FALSE) {
        return;
    }
#endif
    if (g_d_GameSettings.exhibitionMatchInd == FALSE && g_MatchHudState[MATCH_HUD_SCOUT_MISSION] != FALSE) {
        return;
    }
    if (g_Pitcher.pitchTotalTimeCounter > 0) {
        return;
    }
    if (pauseControl.isPaused != FALSE) {
        return;
    }
#if VERSION >= VERSION_US
    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_WINDUP) {
        return;
    }
#endif

    pauseControl.cpuInControl = 0;
    if (pauseControl.cpuPitcherChangePending[g_GameLogic.teamFielding] != 0) {
        pauseControl.side = 0;
        pauseControl.cpuPitcherChangePending[g_GameLogic.teamFielding] = 0;
        pauseControl.cpuPitcherChangeDone[g_GameLogic.teamFielding] = 0;
    } else if (pauseControl.cpuPitcherChangePending[g_GameLogic.teamBatting] != 0) {
        pauseControl.side = 1;
        pauseControl.cpuPitcherChangePending[g_GameLogic.teamBatting] = 0;
        pauseControl.cpuPitcherChangeDone[g_GameLogic.teamBatting] = 0;
    } else if (g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] == 0 &&
               (g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]].newButtonInput & INPUT_BUTTON_START))
    {
        pauseControl.side = 0;
    } else if (g_GameLogic.teamIsCPU[g_GameLogic.teamBatting] == 0 &&
               (g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]].newButtonInput & INPUT_BUTTON_START))
    {
        pauseControl.side = 1;
    } else {
        return;
    }
    pauseControl.isPaused = TRUE;
    pauseMenu_setScreen(PAUSE_SCREEN_OPENING);
    QueueTextToDisplay(HUD_BANNER_PAUSED, 0);
    sound_crowd_EffectsStruct.musicFadeState = TRUE;
    sound_crowd_EffectsStruct.musicFadeFrames = FRAMES(60) - 1;
}

// Frames the pause counter runs before the pause screen opens (60 frames, one second at 60 fps)
#define PAUSE_SCREEN_OPEN_FRAMES 0x3C

void transitionToPauseScreen(void) {
    if (pauseControl.counter < (S16_MAX - 1)) {
        pauseControl.counter = pauseControl.counter + 1;
    } else {
        pauseControl.counter = S16_MAX;
    }

    highLevelSimulationFlag[0] = TRUE;
    if (pauseControl.counter > FRAMES(PAUSE_SCREEN_OPEN_FRAMES)) {
        if (pauseControl.side == FALSE) {
            if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
                pauseControl.optionSet = PAUSE_OPTION_SET_CHALLENGE_FIELDING;
            } else {
                pauseControl.optionSet = PAUSE_OPTION_SET_EXHIBITION_FIELDING;
            }
        } else {
            if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
                pauseControl.optionSet = PAUSE_OPTION_SET_CHALLENGE_BATTING;
            } else {
                pauseControl.optionSet = PAUSE_OPTION_SET_EXHIBITION_BATTING;
            }
        }
        pauseControl.screen = PAUSE_SCREEN_LOADING;
        pauseControl.state = 0;
        pauseControl.counter = 0;
        pauseControl._00E = 0;
        pauseControl._010 = 0;
        SetGameStatus(GAME_STATUS_PAUSED);
#if VERSION >= VERSION_JP // the demos don't stop the animations here or restart the stadium's particles
        pauseAnimations();
        spawnStadiumAmbientParticles();
#endif
    } else {
        atBat_Fielders();
        running_main();
    }
}

void pauseMenu_update(void) {
    if (pauseControl.counter < (S16_MAX - 1)) {
        pauseControl.counter = pauseControl.counter + 1;
    } else {
        pauseControl.counter = S16_MAX;
    }
    if (pauseControl.stateFrames < (S16_MAX - 1)) {
        pauseControl.stateFrames = pauseControl.stateFrames + 1;
    } else {
        pauseControl.stateFrames = S16_MAX;
    }

    highLevelSimulationFlag[0] = TRUE;
    if (pauseControl.cpuInControl != FALSE) {
        pauseControl.input[PAUSE_INPUT_HELD] = 0;
        pauseControl.input[PAUSE_INPUT_NEW] = 0;
        pauseControl.input[PAUSE_INPUT_REPEAT] = 0;
        pauseControl.cpuInputDelay = pauseControl.cpuInputDelay - 1;
        if (pauseControl.cpuInputDelay < 0) {
            pauseControl.cpuInputDelay = 0xC;
        }
    } else {
        pauseControl.input[PAUSE_INPUT_HELD] = g_Controls[g_GameLogic.teamPort[pauseControl.port]].buttonInput;
        pauseControl.input[PAUSE_INPUT_NEW] = g_Controls[g_GameLogic.teamPort[pauseControl.port]].newButtonInput;
        pauseControl.input[PAUSE_INPUT_REPEAT] = g_Controls[g_GameLogic.teamPort[pauseControl.port]].repeatButtonInput;
    }

    switch (pauseControl.screen) {
    case PAUSE_SCREEN_OPENING:
        break;
    case PAUSE_SCREEN_LOADING:
        loadPauseMenu();
        break;
    case PAUSE_SCREEN_FIELDING_MENU:
        pauseMenu_updateFieldingTeamMenu();
        break;
    case PAUSE_SCREEN_FIELDING_RESUME:
        pauseMenu_resumeAfterLineupChange();
        break;
    case PAUSE_SCREEN_FIELDER_SWAP:
    case PAUSE_SCREEN_FIELDING_SCOUT_FLAGS:
    case PAUSE_SCREEN_FIELDING_STAR_MISSIONS:
        positionSwap();
        break;
    case PAUSE_SCREEN_FIELDING_CONTROLS:
        pauseMenuControl(0);
        break;
    case PAUSE_SCREEN_FIELDING_HOW_TO_PLAY:
        howToPlayScreen();
        break;
    case PAUSE_SCREEN_BATTING_MENU:
        pauseMenu_updateBattingTeamMenu();
        break;
    case PAUSE_SCREEN_BATTING_RESUME:
        pauseMenu_resumeMatch();
        break;
    case PAUSE_SCREEN_BATTER_SWAP:
    case PAUSE_SCREEN_BATTING_SCOUT_FLAGS:
    case PAUSE_SCREEN_BATTING_STAR_MISSIONS:
        positionSwap();
        break;
    case PAUSE_SCREEN_BATTING_CONTROLS:
        pauseMenuControl(1);
        break;
    case PAUSE_SCREEN_BATTING_HOW_TO_PLAY:
        howToPlayScreen();
        break;
    }
}

// Pairs the next pitcher and fielder lineup entries with their actor loads.
void pauseMenu_loadChangedPitcherAndCatcher(void) {
    if (pauseControl.pendingPitcher >= 0) {
        if (pauseControl.loadedPitcher == pauseControl.pendingPitcher) {
            pauseControl.pendingPitcher = -1;
        } else if (pauseControl.loadingPitcher < 0) {
            pauseControl.loadingPitcher = pauseControl.pendingPitcher;
            g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] = 0;
            g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0] =
                lineUpInfoStruct[pauseControl.port][pauseControl.pendingPitcher].rosterSlot;
            loadPitcherActor();
        } else if (loadPitcherActor() != 0) {
            pauseControl.loadedPitcher = pauseControl.loadingPitcher;
            pauseControl.pendingPitcher = -1;
            pauseControl.loadingPitcher = -1;
        }
    } else if (pauseControl.pendingCatcher >= 0) {
        if (pauseControl.loadedCatcher == pauseControl.loadingCatcher) {
            pauseControl.pendingCatcher = -1;
#if VERSION >= VERSION_JP // the demos leave this set
            pauseControl.loadingCatcher = -1;
#endif
        } else if (pauseControl.loadingCatcher < 0) {
            pauseControl.loadingCatcher = pauseControl.pendingCatcher;
            highLevelSimulationFlag[3] = 0;
        } else if (loadFielderActors(
                       inMemRoster[pauseControl.port][lineUpInfoStruct[pauseControl.port][pauseControl.pendingCatcher].rosterSlot]
                           .stats.CharID)) {
            pauseControl.loadedCatcher = pauseControl.loadingCatcher;
            pauseControl.pendingCatcher = -1;
            pauseControl.loadingCatcher = -1;
        }
    }
}

void loadPauseMenu(void) {
    if (pauseControl.counter <= 1) {
        if (pauseControl.side == FALSE) {
            pauseControl.port = g_GameLogic.teamFielding;
            if (g_GameLogic.pausesThisHalfInning[g_GameLogic.teamFielding] < 0xFE) {
                g_GameLogic.pausesThisHalfInning[g_GameLogic.teamFielding]++;
            } else {
                g_GameLogic.pausesThisHalfInning[g_GameLogic.teamFielding] = 0xFF;
            }
            if (g_GameLogic.pausesThisAtBat[g_GameLogic.teamFielding] < 0xFE) {
                g_GameLogic.pausesThisAtBat[g_GameLogic.teamFielding]++;
            } else {
                g_GameLogic.pausesThisAtBat[g_GameLogic.teamFielding] = 0xFF;
            }
        } else {
            pauseControl.port = g_GameLogic.teamBatting;
            if (g_GameLogic.pausesThisHalfInning[g_GameLogic.teamBatting] < 0xFE) {
                g_GameLogic.pausesThisHalfInning[g_GameLogic.teamBatting]++;
            } else {
                g_GameLogic.pausesThisHalfInning[g_GameLogic.teamBatting] = 0xFF;
            }
            if (g_GameLogic.pausesThisAtBat[g_GameLogic.teamBatting] < 0xFE) {
                g_GameLogic.pausesThisAtBat[g_GameLogic.teamBatting]++;
            } else {
                g_GameLogic.pausesThisAtBat[g_GameLogic.teamBatting] = 0xFF;
            }
        }

        pauseMenu_initPitcherCatcherSlots();

        pauseControl.cursor = 0;
        pauseControl.cpuInputDelay = 0xD;
        pauseControl.cpuInControl = FALSE;
        pauseControl.cpuSwapStep = CPU_SWAP_STEP_MOVE_DOWN;
        pauseControl.cpuSwapStepCount = 0;
        if (g_GameLogic.teamIsCPU[pauseControl.port] != FALSE) {
            pauseControl.cpuInControl = TRUE;
        }

        pauseControl._1DB = 0;
        pauseControl._1DC = 0;
        if (g_GameLogic.playBatterWalkupAnimation != FALSE) {
            g_GameLogic.playBatterWalkupAnimation = 2;
        }
        pauseMenuCameraAngle();
    } else {
        if (loadUIContainer(CommonUIFiles_pauseMenu + 0x20, 0x13) != 0) {
            if (pauseControl.side == FALSE) {
                pauseControl.screen = PAUSE_SCREEN_FIELDING_MENU;
                pauseControl.state = PAUSE_MENU_STATE_OPEN;
                pauseControl.counter = 0;
                pauseControl._00E = 0;
                pauseControl._010 = 0;
            } else {
                pauseControl.screen = PAUSE_SCREEN_BATTING_MENU;
                pauseControl.state = PAUSE_MENU_STATE_OPEN;
                pauseControl.counter = 0;
                pauseControl._00E = 0;
                pauseControl._010 = 0;
            }
        }
    }
}

void pauseMenu_initPitcherCatcherSlots(void) {
    int i;

    pauseControl.pendingPitcher = -1;
    pauseControl.loadingPitcher = -1;
    pauseControl.pendingCatcher = -1;
    pauseControl.loadingCatcher = -1;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (lineUpInfoStruct[pauseControl.port][i].fieldingPosition == FIELDING_POSITION_PITCHER) {
            pauseControl.loadedPitcher = i;
        }
        if (lineUpInfoStruct[pauseControl.port][i].fieldingPosition == FIELDING_POSITION_CATCHER) {
            pauseControl.loadedCatcher = i;
        }
    }
}

void pauseMenu_updateBattingTeamMenu(void) {
    BOOL isChallenge;
    s32 i;
    int result;

    isChallenge = FALSE;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        isChallenge = TRUE;
    }
    switch (pauseControl.state) {
    case PAUSE_MENU_STATE_OPEN:
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_MENU_STATE_APPEAR;
        if (sound_crowd_EffectsStruct.musicFadeState != FALSE) {
            sound_crowd_EffectsStruct.musicFadeState = 2;
            sound_crowd_EffectsStruct.musicFadeFrames = 0x78;
        }
        break;
    case PAUSE_MENU_STATE_APPEAR:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_MENU_STATE_CHOOSE;
        }
        break;
    case PAUSE_MENU_STATE_CHOOSE:
        pauseMenu_handleBattingTeamInput();
        pauseControl.stateFrames = 0;
        break;
    case PAUSE_MENU_STATE_RESUME_FADE:
        if (pauseControl.stateFrames == 1) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = 5;
        }
        if (sceneTransition.covered != FALSE) {
            pauseControl.state = PAUSE_MENU_STATE_RESUME;
        }
        break;
    case PAUSE_MENU_STATE_RESUME:
        switch (pauseMenuOptions[isChallenge][1].options[pauseControl.cursor]) {
        case PAUSE_OPTION_RESUME:
            pauseMenu_setScreen(PAUSE_SCREEN_BATTING_RESUME);
            break;
        }
        pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
        break;
    case PAUSE_MENU_STATE_LEAVE_FOR_SCREEN:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_MENU_STATE_OPEN_SCREEN;
        }
        break;
    case PAUSE_MENU_STATE_OPEN_SCREEN:
        result = pauseMenuOptions[isChallenge][1].options[pauseControl.cursor];
        switch (result) {
        case PAUSE_OPTION_LINEUP:
            pauseMenu_setScreen(PAUSE_SCREEN_BATTER_SWAP);
            break;
        case PAUSE_OPTION_HOW_TO_PLAY:
            pauseControl.helpTopic = 0;
            pauseMenu_setScreen(PAUSE_SCREEN_BATTING_HOW_TO_PLAY);
            break;
        case PAUSE_OPTION_CONTROLS:
            pauseMenu_setScreen(PAUSE_SCREEN_BATTING_CONTROLS);
            break;
        case PAUSE_OPTION_SCOUT_FLAGS:
            pauseMenu_setScreen(PAUSE_SCREEN_BATTING_SCOUT_FLAGS);
            break;
        case PAUSE_OPTION_STAR_MISSIONS:
            pauseMenu_setScreen(PAUSE_SCREEN_BATTING_STAR_MISSIONS);
            break;
        }
        break;
    case PAUSE_MENU_STATE_QUIT_PROMPT:
        result = exitMenu_main((u16)pauseControl.input[PAUSE_INPUT_NEW]);
        switch (result) {
        case EXIT_MENU_RESULT_QUIT:
            g_GameLogic.framesInGameStatus_copy = 0;
            pauseControl.state = PAUSE_MENU_STATE_QUIT;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            pauseControl.state = PAUSE_MENU_STATE_CHOOSE;
            break;
        }
        break;
    case PAUSE_MENU_STATE_QUIT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
                if (g_d_GameSettings.bJMatchInd == 1) {
                    changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.captain]);
                } else {
                    changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.opponentCaptain]);
                }
            } else {
                changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
            }
        }
        if (sceneTransition.covered != FALSE) {
            g_GameLogic.framesOfExitingToMenu = TRUE;
            pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
            g_d_GameSettings.quitFromPause = TRUE;
#if VERSION < VERSION_JP // the demos only go back to the menus after a match that was quit
            setReturnToMenuAfterMatch(1);
#endif
            freeUIContainer(0x13);
            messageBox_forceClosed();
        }
        break;
    }
}

void pauseMenu_handleBattingTeamInput(void) {
    int isChallenge;
    int i;

    isChallenge = FALSE;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        isChallenge = TRUE;
    }
    if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_START) {
        for (i = 1; i < 7; i++) {
            if (pauseMenuOptions[isChallenge][1].options[i - 1] == PAUSE_OPTION_RESUME) {
                pauseControl.cursor = i - 1;
                break;
            }
        }
        pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
        pauseMenu_playSound(MENU_SFX_CONFIRM, 1);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_A) {
        switch (pauseMenuOptions[isChallenge][1].options[pauseControl.cursor]) {
        case PAUSE_OPTION_QUIT:
            exitMenu_resetFrame();
            pauseControl.state = PAUSE_MENU_STATE_QUIT_PROMPT;
            pauseMenu_playSound(MENU_SFX_CONFIRM, 1);
            break;
        case PAUSE_OPTION_SCOUT_FLAGS:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_STAR_MISSIONS:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_LINEUP:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_CONTROLS:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_HOW_TO_PLAY:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        default:
            pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
            break;
        }
        pauseMenu_playSound(MENU_SFX_CONFIRM, 1);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_B) {
        if (pauseMenuOptions[isChallenge][1].options[pauseControl.cursor] != PAUSE_OPTION_RESUME) {
            for (i = 1; i < 7; i++) {
                if (pauseMenuOptions[isChallenge][1].options[i - 1] == PAUSE_OPTION_RESUME) {
                    pauseControl.cursor = i - 1;
                    break;
                }
            }
        } else {
            pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
        }
        pauseMenu_playSound(MENU_SFX_CANCEL, 2);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_REPEAT] & INPUT_BUTTON_UP) {
        if (pauseControl.cursor == 0) {
            pauseControl.cursor = pauseMenuOptions[isChallenge][1].count - 1;
        } else {
            pauseControl.cursor = pauseControl.cursor - 1;
        }
        pauseMenu_playSound(MENU_SFX_CURSOR, 0);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_REPEAT] & INPUT_BUTTON_DOWN) {
        pauseControl.cursor = pauseControl.cursor + 1;
        if (pauseControl.cursor >= pauseMenuOptions[isChallenge][1].count) {
            pauseControl.cursor = 0;
        }
        pauseMenu_playSound(MENU_SFX_CURSOR, 0);
    }
}

void pauseMenu_resumeMatch(void) {
    int i;

    if (pauseControl.counter <= 1) {
        highLevelSimulationFlag[2] = FALSE;
        freeUIContainer(0x13);
    }
    resetPitcherValuesBetweenBatters(TRUE);
    setBatterContactConstants();
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        pauseMenu_applyTeamControlOptions(i);
    }
    camScript_stop();
    camScript_releaseFov();
    hugeAnimStruct.stadiumVisible = TRUE;
    g_GameLogic.playersResetPending = TRUE;
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_DEFAULT);
}

void pauseMenu_updateFieldingTeamMenu(void) {
    BOOL isChallenge;
    s32 i;
    int result;

    isChallenge = FALSE;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        isChallenge = TRUE;
    }
    switch (pauseControl.state) {
    case PAUSE_MENU_STATE_OPEN:
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            pauseControl.fieldingPositions[i] = lineUpInfoStruct[pauseControl.port][i].fieldingPosition;
        }
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_MENU_STATE_APPEAR;
        pauseControl.lineupChanged = FALSE;
        if (sound_crowd_EffectsStruct.musicFadeState != FALSE) {
            sound_crowd_EffectsStruct.musicFadeState = 2;
            sound_crowd_EffectsStruct.musicFadeFrames = 0x78;
        }
        break;
    case PAUSE_MENU_STATE_APPEAR:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_MENU_STATE_CHOOSE;
        }
        break;
    case PAUSE_MENU_STATE_CHOOSE:
        pauseMenu_handleFieldingTeamInput();
        pauseControl.stateFrames = 0;
        break;
    case PAUSE_MENU_STATE_RESUME_FADE:
        if (pauseControl.stateFrames == 1) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = 5;
        }
        if (sceneTransition.covered != FALSE) {
            pauseControl.state = PAUSE_MENU_STATE_RESUME;
        }
        break;
    case PAUSE_MENU_STATE_RESUME:
        switch (pauseMenuOptions[isChallenge][0].options[pauseControl.cursor]) {
        case PAUSE_OPTION_RESUME:
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_RESUME);
            break;
        }
        pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
        break;
    case PAUSE_MENU_STATE_LEAVE_FOR_SCREEN:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_MENU_STATE_OPEN_SCREEN;
        }
        break;
    case PAUSE_MENU_STATE_OPEN_SCREEN:
        result = pauseMenuOptions[isChallenge][0].options[pauseControl.cursor];
        switch (result) {
        case PAUSE_OPTION_LINEUP:
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDER_SWAP);
            break;
        case PAUSE_OPTION_HOW_TO_PLAY:
            pauseControl.helpTopic = 1;
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_HOW_TO_PLAY);
            break;
        case PAUSE_OPTION_CONTROLS:
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_CONTROLS);
            break;
        case PAUSE_OPTION_SCOUT_FLAGS:
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_SCOUT_FLAGS);
            break;
        case PAUSE_OPTION_STAR_MISSIONS:
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_STAR_MISSIONS);
            break;
        }
        break;
    case PAUSE_MENU_STATE_QUIT_PROMPT:
        result = exitMenu_main((u16)pauseControl.input[PAUSE_INPUT_NEW]);
        switch (result) {
        case EXIT_MENU_RESULT_QUIT:
            g_GameLogic.framesInGameStatus_copy = 0;
            pauseControl.state = PAUSE_MENU_STATE_QUIT;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            pauseControl.state = PAUSE_MENU_STATE_CHOOSE;
            break;
        }
        break;
    case PAUSE_MENU_STATE_QUIT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
                if (g_d_GameSettings.bJMatchInd == 1) {
                    changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.captain]);
                } else {
                    changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.opponentCaptain]);
                }
            } else {
                changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
            }
        }
        if (sceneTransition.covered != FALSE) {
            g_GameLogic.framesOfExitingToMenu = TRUE;
            pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
            g_d_GameSettings.quitFromPause = TRUE;
#if VERSION < VERSION_JP // the demos only go back to the menus after a match that was quit
            setReturnToMenuAfterMatch(1);
#endif
            freeUIContainer(0x13);
            messageBox_forceClosed();
        }
        break;
    }
}

void pauseMenu_handleFieldingTeamInput(void) {
    int isChallenge;
    int i;

    isChallenge = FALSE;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        isChallenge = TRUE;
    }
    if (pauseControl.cpuInControl != FALSE) {
        if (pauseControl.cpuPitcherChangeDone[g_GameLogic.teamFielding] != FALSE) {
            if (pauseMenuOptions[isChallenge][0].options[pauseControl.cursor] == PAUSE_OPTION_RESUME) {
                if (pauseControl.cpuInputDelay <= 0) {
                    pauseMenu_pressButton(INPUT_BUTTON_A);
                }
            } else {
                if (pauseControl.cpuInputDelay <= 0) {
                    pauseMenu_pressButton(INPUT_BUTTON_UP);
                }
            }
        } else {
            if (pauseMenuOptions[isChallenge][0].options[pauseControl.cursor] == PAUSE_OPTION_LINEUP) {
                if (pauseControl.cpuInputDelay <= 0) {
                    pauseMenu_pressButton(INPUT_BUTTON_A);
                }
            } else {
                if (pauseControl.cpuInputDelay <= 0) {
                    pauseMenu_pressButton(INPUT_BUTTON_DOWN);
                }
            }
        }
    }

    if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_START) {
        for (i = 1; i < 7; i++) {
            if (pauseMenuOptions[isChallenge][0].options[i - 1] == PAUSE_OPTION_RESUME) {
                pauseControl.cursor = i - 1;
                break;
            }
        }
        pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
        pauseMenu_playSound(MENU_SFX_CONFIRM, 1);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_A) {
        switch (pauseMenuOptions[isChallenge][0].options[pauseControl.cursor]) {
        case PAUSE_OPTION_QUIT:
            exitMenu_resetFrame();
            pauseControl.state = PAUSE_MENU_STATE_QUIT_PROMPT;
            break;
        case PAUSE_OPTION_SCOUT_FLAGS:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_STAR_MISSIONS:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_CONTROLS:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_LINEUP:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        case PAUSE_OPTION_HOW_TO_PLAY:
            pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
            pauseControl.stateFrames = 0;
            pauseControl.state = PAUSE_MENU_STATE_LEAVE_FOR_SCREEN;
            break;
        default:
            pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
            break;
        }
        pauseMenu_playSound(MENU_SFX_CONFIRM, 1);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_B) {
        if (pauseMenuOptions[isChallenge][0].options[pauseControl.cursor] != PAUSE_OPTION_RESUME) {
            for (i = 1; i < 7; i++) {
                if (pauseMenuOptions[isChallenge][0].options[i - 1] == PAUSE_OPTION_RESUME) {
                    pauseControl.cursor = i - 1;
                    break;
                }
            }
        } else {
            pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
        }
        pauseMenu_playSound(MENU_SFX_CANCEL, 2);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_REPEAT] & INPUT_BUTTON_UP) {
        if (pauseControl.cursor == 0) {
            pauseControl.cursor = pauseMenuOptions[isChallenge][0].count - 1;
        } else {
            pauseControl.cursor = pauseControl.cursor - 1;
        }
        pauseMenu_playSound(MENU_SFX_CURSOR, 0);
        return;
    }

    if (pauseControl.input[PAUSE_INPUT_REPEAT] & INPUT_BUTTON_DOWN) {
        pauseControl.cursor = pauseControl.cursor + 1;
        if (pauseControl.cursor >= pauseMenuOptions[isChallenge][0].count) {
            pauseControl.cursor = 0;
        }
        pauseMenu_playSound(MENU_SFX_CURSOR, 0);
    }
}

void pauseMenu_resumeAfterLineupChange(void) {
    int i;

    if (pauseControl.state == RESUME_LINEUP_STATE_APPLY) {
        freeUIContainer(0x13);
        pauseMenu_applyFieldingPositions();
        g_MatchHudState[MATCH_HUD_FIELDERS_LOAD_STEP] = 0;
        pauseControl.state = pauseControl.state + 1;
    } else if (pauseControl.state == RESUME_LINEUP_STATE_LOAD_FIELDERS) {
        if (pauseControl.lineupChanged == FALSE) {
            pauseControl.state = pauseControl.state + 1;
        } else if (loadFieldingTeamGraphics() != FALSE) {
            pauseControl.state = pauseControl.state + 1;
        }
    } else if (pauseControl.state == RESUME_LINEUP_STATE_LOAD_BATTERY) {
        pauseMenu_loadChangedPitcherAndCatcher();
        if (pauseControl.pendingPitcher >= 0 || pauseControl.loadingPitcher >= 0 ||
            pauseControl.pendingCatcher >= 0 || pauseControl.loadingCatcher >= 0) {
            return;
        }
        pauseControl.state++;
    } else {
        resetPitcherValuesBetweenBatters(TRUE);
        setBatterContactConstants();
        camScript_stop();
        camScript_releaseFov();
        hugeAnimStruct.stadiumVisible = TRUE;
        g_GameLogic.playersResetPending = TRUE;
        for (i = 0; i < TEAMS_PER_GAME; i++) {
            pauseMenu_applyTeamControlOptions(i);
        }
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        if (g_GameLogic.playOverInd != FALSE) {
            SetGameStatus(GAME_STATUS_STAR_CHANCE_VS);
        } else {
            SetGameStatus(GAME_STATUS_DEFAULT);
        }
    }
}

void positionSwap(void) {
    switch (pauseControl.state) {
    case PAUSE_LINEUP_STATE_OPEN:
        pauseControl.stateFrames = 0;
        g_TeamManagement.teamMenuType[pauseControl.port] =
            pauseControl.screen == PAUSE_SCREEN_FIELDER_SWAP ? TEAM_MENU_TYPE_FIELDER_SWAP : TEAM_MENU_TYPE_BATTER_SWAP;
        if (pauseControl.screen == PAUSE_SCREEN_BATTING_SCOUT_FLAGS || pauseControl.screen == PAUSE_SCREEN_FIELDING_SCOUT_FLAGS) {
            g_TeamManagement.teamMenuType[pauseControl.port] = TEAM_MENU_TYPE_SCOUT_FLAGS;
        } else if (pauseControl.screen == PAUSE_SCREEN_BATTING_STAR_MISSIONS || pauseControl.screen == PAUSE_SCREEN_FIELDING_STAR_MISSIONS) {
            g_TeamManagement.teamMenuType[pauseControl.port] = TEAM_MENU_TYPE_STAR_MISSIONS;
        }
        pauseControl.state = PAUSE_LINEUP_STATE_START_APPEAR;
        break;
    case 1:
        break;
    case PAUSE_LINEUP_STATE_START_APPEAR:
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_LINEUP_STATE_APPEAR;
        break;
    case PAUSE_LINEUP_STATE_APPEAR:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_LINEUP_STATE_INPUT;
        }
        break;
    case PAUSE_LINEUP_STATE_INPUT:
        positionSwapScreenInputs();
        break;
    case PAUSE_LINEUP_STATE_START_LEAVE:
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_LINEUP_STATE_LEAVE;
        break;
    case PAUSE_LINEUP_STATE_LEAVE:
        if (pauseControl.stateFrames > 0x14) {
            if (pauseControl.screen == PAUSE_SCREEN_BATTER_SWAP || pauseControl.screen == PAUSE_SCREEN_BATTING_SCOUT_FLAGS || pauseControl.screen == PAUSE_SCREEN_BATTING_STAR_MISSIONS) {
                pauseMenu_setScreen(PAUSE_SCREEN_BATTING_MENU);
            } else {
                pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_MENU);
            }
        }
        break;
    }
}

void positionSwapScreenInputs(void) {
    u16 buttons;
    int step;
    int i;
    int found;
    int action;

    if (pauseControl.cpuInControl != FALSE) {
        buttons = 0;
        if (pauseControl.cpuInputDelay <= 0) {
            step = pauseControl.cpuSwapStep;
            switch (step) {
            case CPU_SWAP_STEP_MOVE_DOWN:
                buttons = INPUT_BUTTON_DOWN;
                if (++pauseControl.cpuSwapStepCount >= 3) {
                    pauseControl.cpuSwapStepCount = 0;
                    pauseControl.cpuSwapStep = step + 1;
                }
                break;
            case CPU_SWAP_STEP_PICK_UP:
                pauseControl.cpuSwapStepCount = 0;
                pauseControl.cpuSwapStep = step + 1;
                buttons = INPUT_BUTTON_A;
                break;
            case CPU_SWAP_STEP_WAIT:
                if (++pauseControl.cpuSwapStepCount >= 2) {
                    pauseControl.cpuSwapStepCount = 0;
                    pauseControl.cpuSwapStep = step + 1;
                }
                break;
            case CPU_SWAP_STEP_MOVE_TO_POSITION:
                found = g_GameLogic.teamFielding;
                for (i = 1; i <= PLAYERS_PER_TEAM; i++) {
                    if (pauseControl.cpuLineup[found][i].currentPosition == FIELDING_POSITION_PITCHER) {
                        action = pauseControl.cpuLineup[found][i].position;
                        break;
                    }
                }
                if (pauseControl.cpuSwapStepCount == 0) {
                    if (action == FIELDING_POSITION_CATCHER) {
                        buttons = INPUT_BUTTON_DOWN;
                        pauseControl.cpuSwapStep++;
                    } else if (action == FIELDING_POSITION_SECOND_BASE || action == FIELDING_POSITION_SHORTSTOP || action == FIELDING_POSITION_CENTER_FIELD) {
                        buttons = INPUT_BUTTON_UP;
                        if (action == FIELDING_POSITION_SHORTSTOP) {
                            pauseControl.cpuSwapStep++;
                        }
                    } else if (action == FIELDING_POSITION_FIRST_BASE || action == FIELDING_POSITION_RIGHT_FIELD) {
                        buttons = INPUT_BUTTON_RIGHT;
                        if (action == FIELDING_POSITION_FIRST_BASE) {
                            pauseControl.cpuSwapStep++;
                        }
                    } else {
                        buttons = INPUT_BUTTON_LEFT;
                        if (action == FIELDING_POSITION_THIRD_BASE) {
                            pauseControl.cpuSwapStep++;
                        }
                    }
                    pauseControl.cpuSwapStepCount = pauseControl.cpuSwapStepCount + 1;
                } else {
                    buttons = INPUT_BUTTON_UP;
                    if (action == FIELDING_POSITION_SECOND_BASE) {
                        buttons = INPUT_BUTTON_RIGHT;
                    }
                    pauseControl.cpuSwapStep++;
                }
                break;
            case CPU_SWAP_STEP_PLACE:
                pauseControl.cpuSwapStepCount = 0;
                pauseControl.cpuSwapStep = step + 1;
                buttons = INPUT_BUTTON_A;
                break;
            case CPU_SWAP_STEP_PRESS_B:
                if (++pauseControl.cpuSwapStepCount >= 2) {
                    pauseControl.cpuSwapStepCount = 0;
                    pauseControl.cpuSwapStep = step + 1;
                    buttons = INPUT_BUTTON_B;
                }
                break;
            case CPU_SWAP_STEP_FINISH_PITCHER_CHANGE:
                if (++pauseControl.cpuSwapStepCount >= 2) {
                    buttons = INPUT_BUTTON_A;
                    pauseControl.cpuPitcherChangeDone[g_GameLogic.teamFielding] = 1;
                }
                break;
            }
        }
        for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
            if (i == pauseControl.port) {
                g_TeamManagement.playerInputs[i].currentHeldInput = buttons;
                g_TeamManagement.playerInputs[i].newInput = buttons;
                g_TeamManagement.playerInputs[i].processedInput = buttons;
            } else {
                g_TeamManagement.playerInputs[i].currentHeldInput = 0;
                g_TeamManagement.playerInputs[i].newInput = 0;
                g_TeamManagement.playerInputs[i].processedInput = 0;
            }
        }
    } else {
        for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
            if (i == pauseControl.port) {
                g_TeamManagement.playerInputs[i].currentHeldInput = g_Controls[g_GameLogic.teamPort[pauseControl.port]].buttonInput;
                g_TeamManagement.playerInputs[i].newInput = g_Controls[g_GameLogic.teamPort[pauseControl.port]].newButtonInput;
                g_TeamManagement.playerInputs[i].processedInput = g_Controls[g_GameLogic.teamPort[pauseControl.port]].repeatButtonInput;
            } else {
                g_TeamManagement.playerInputs[i].currentHeldInput = 0;
                g_TeamManagement.playerInputs[i].newInput = 0;
                g_TeamManagement.playerInputs[i].processedInput = 0;
            }
        }
    }

    if (pauseControl.screen == PAUSE_SCREEN_FIELDER_SWAP || pauseControl.screen == PAUSE_SCREEN_BATTER_SWAP || pauseControl.screen == PAUSE_SCREEN_BATTING_SCOUT_FLAGS ||
        pauseControl.screen == PAUSE_SCREEN_FIELDING_SCOUT_FLAGS || pauseControl.screen == PAUSE_SCREEN_FIELDING_STAR_MISSIONS || pauseControl.screen == PAUSE_SCREEN_BATTING_STAR_MISSIONS) {
        if (g_TeamManagement.onMainPauseMenu != 0) {
            pauseControl.state = PAUSE_LINEUP_STATE_START_LEAVE;
            if (pauseControl.screen == PAUSE_SCREEN_FIELDER_SWAP) {
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    if (pauseControl.fieldingPositions[i] != lineUpInfoStruct[pauseControl.port][i].fieldingPosition) {
                        if (lineUpInfoStruct[pauseControl.port][i].fieldingPosition == FIELDING_POSITION_PITCHER) {
                            pauseControl.pendingPitcher = i;
                        } else if (lineUpInfoStruct[pauseControl.port][i].fieldingPosition == FIELDING_POSITION_CATCHER) {
                            pauseControl.pendingCatcher = i;
                        }
                        pauseControl.fieldingPositions[i] = lineUpInfoStruct[pauseControl.port][i].fieldingPosition;
                    }
                }
            }
        }
    }
}

// Copy defensive assignments back to the lineup and update the pitcher slot.
void pauseMenu_applyFieldingPositions(void) {
    int pitcherId;
    int i;
    int j;

    pitcherId = g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (j = 1; j <= PLAYERS_PER_TEAM; j++) {
            if (i == g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][j][0]) {
                if (g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][j][1] !=
                    pauseControl.fieldingPositions[i]) {
                    pauseControl.lineupChanged = TRUE;
                }
                g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][j][1] =
                    pauseControl.fieldingPositions[i];
                if (pauseControl.fieldingPositions[i] == FIELDING_POSITION_PITCHER) {
                    g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0] = i;
                    if (pitcherId !=
                        g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]) {
                        g_GameLogic.playOverInd = TRUE;
                    }
                }
            }
        }
    }
    initFielders();
    setPitcherStatsToInMemPitcher(g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]);
}

void pauseMenuControl(int side) {
    switch (pauseControl.state) {
    case PAUSE_CONTROLS_STATE_OPEN:
        pauseControl.controlOptionRow[pauseControl.port] = CONTROL_OPTION_ROW_NONE;
        if (g_GameLogic.teamIsCPU[pauseControl.port ^ 1] == FALSE) {
            pauseControl.controlOptionRow[pauseControl.port ^ 1] = CONTROL_OPTION_ROW_EASY_BATTING;
        } else {
            pauseControl.controlOptionRow[pauseControl.port ^ 1] = CONTROL_OPTION_ROW_CPU_TEAM;
        }
        pauseControl.state = PAUSE_CONTROLS_STATE_START_APPEAR;
        break;
    case PAUSE_CONTROLS_STATE_START_APPEAR:
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_CONTROLS_STATE_APPEAR;
        break;
    case PAUSE_CONTROLS_STATE_APPEAR:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_CONTROLS_STATE_INPUT;
        }
        break;
    case PAUSE_CONTROLS_STATE_INPUT:
        controlOptionsMenu();
        break;
    case PAUSE_CONTROLS_STATE_START_LEAVE:
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_CONTROLS_STATE_LEAVE;
        break;
    case PAUSE_CONTROLS_STATE_LEAVE:
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_CONTROLS_STATE_DONE;
        }
        break;
    case PAUSE_CONTROLS_STATE_DONE:
        if (side == 0) {
            pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_MENU);
        } else {
            pauseMenu_setScreen(PAUSE_SCREEN_BATTING_MENU);
        }
        break;
    }
}

// Toggles one of the per-team control options from the directional input on a side's menu row.
void controlOptionsMenu(void) {
    int i;
    InputStruct* input;

    for (i = 0; i < TEAMS_PER_GAME; i++) {
        input = &g_Controls[g_GameLogic.teamPort[i]];
        if (g_GameLogic.teamIsCPU[i] != 0) {
            continue;
        }
        if (input->newButtonInput & INPUT_BUTTON_A) {
            if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_NONE) {
                pauseMenu_playSound(MENU_SFX_CONFIRM, 1);
                pauseControl.state = PAUSE_CONTROLS_STATE_START_LEAVE;
            }
        } else if (input->repeatButtonInput & INPUT_BUTTON_UP) {
            if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_NONE) {
                pauseControl.controlOptionRow[i] = CONTROL_OPTION_ROW_DROP_SPOT;
            } else if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_EASY_BATTING) {
                if (i == pauseControl.port) {
                    pauseControl.controlOptionRow[i] = CONTROL_OPTION_ROW_NONE;
                } else {
                    pauseControl.controlOptionRow[i] = CONTROL_OPTION_ROW_DROP_SPOT;
                }
            } else {
                pauseControl.controlOptionRow[i]--;
            }
            pauseMenu_playSound(MENU_SFX_CURSOR, 0);
        } else if (input->repeatButtonInput & INPUT_BUTTON_DOWN) {
            if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_DROP_SPOT) {
                if (i == pauseControl.port) {
                    pauseControl.controlOptionRow[i] = CONTROL_OPTION_ROW_NONE;
                } else {
                    pauseControl.controlOptionRow[i] = CONTROL_OPTION_ROW_EASY_BATTING;
                }
            } else {
                pauseControl.controlOptionRow[i]++;
            }
            pauseMenu_playSound(MENU_SFX_CURSOR, 0);
        } else if (input->repeatButtonInput & INPUT_BUTTON_RIGHT) {
            if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_NONE) {
                continue;
            }
            switch (pauseControl.controlOptionRow[i]) {
            case CONTROL_OPTION_ROW_EASY_BATTING:
                if (!inningSetting.controlOptions[g_GameLogic.teamPort[i]].easyBatting) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].easyBatting = TRUE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            case CONTROL_OPTION_ROW_AUTO_FIELDING:
                if (!inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoFielding) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoFielding = TRUE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            case CONTROL_OPTION_ROW_AUTO_RUNNING:
                if (!inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoRunning) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoRunning = TRUE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            case CONTROL_OPTION_ROW_DROP_SPOT:
                if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].dropSpot == TRUE) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].dropSpot = FALSE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            }
        } else if (input->repeatButtonInput & INPUT_BUTTON_LEFT) {
            if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_NONE) {
                continue;
            }
            switch (pauseControl.controlOptionRow[i]) {
            case CONTROL_OPTION_ROW_EASY_BATTING:
                if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].easyBatting) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].easyBatting = FALSE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            case CONTROL_OPTION_ROW_AUTO_FIELDING:
                if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoFielding) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoFielding = FALSE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            case CONTROL_OPTION_ROW_AUTO_RUNNING:
                if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoRunning) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoRunning = FALSE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            case CONTROL_OPTION_ROW_DROP_SPOT:
                if (!inningSetting.controlOptions[g_GameLogic.teamPort[i]].dropSpot) {
                    inningSetting.controlOptions[g_GameLogic.teamPort[i]].dropSpot = TRUE;
                    pauseMenu_playSound(MENU_SFX_CURSOR, 0);
                }
                break;
            }
        }
    }
}

void howToPlayScreen(void) {
    switch (pauseControl.state) {
    case PAUSE_HELP_STATE_OPEN:
        pauseControl.stateFrames = 0;
        pauseControl.helpPage = TRUE;
        pauseControl.helpPageCount = 3;
        pauseControl.state = PAUSE_HELP_STATE_START_APPEAR;
        break;
    case 1:
        break;
    case PAUSE_HELP_STATE_START_APPEAR:
        pauseControl.stateFrames = 0;
        pauseControl.state = PAUSE_HELP_STATE_APPEAR;
        break;
    case PAUSE_HELP_STATE_APPEAR:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        if (pauseControl.stateFrames > 0x14) {
            pauseControl.state = PAUSE_HELP_STATE_INPUT;
        }
        break;
    case PAUSE_HELP_STATE_INPUT:
        howToPlay_handleInput();
        pauseControl.stateFrames = 0;
        break;
    case PAUSE_HELP_STATE_LEAVE:
        if (pauseControl.stateFrames > 0x14 && g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] == FALSE) {
            pauseControl.state = PAUSE_HELP_STATE_DONE;
        }
        break;
    case PAUSE_HELP_STATE_DONE:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            pauseControl.state = PAUSE_HELP_STATE_OPEN;
            SetGameStatus(GAME_STATUS_PAUSED);
        } else {
            if (pauseControl.side == FALSE) {
                pauseMenu_setScreen(PAUSE_SCREEN_FIELDING_MENU);
            } else {
                pauseMenu_setScreen(PAUSE_SCREEN_BATTING_MENU);
            }
        }
        break;
    }
}

void howToPlay_handleInput(void) {
    if (g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] == FALSE) {
        if (pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_B) {
            pauseControl.state = PAUSE_HELP_STATE_LEAVE;
            pauseMenu_playSound(MENU_SFX_CANCEL, 2);
        } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            if ((pauseControl.input[PAUSE_INPUT_REPEAT] & INPUT_BUTTON_LEFT) && pauseControl.helpPage != 0) {
                pauseControl.helpPage--;
                pauseMenu_playSound(MENU_SFX_CURSOR, 0);
            } else if ((pauseControl.input[PAUSE_INPUT_REPEAT] & INPUT_BUTTON_RIGHT) && pauseControl.helpPage < pauseControl.helpPageCount - 1) {
                pauseControl.helpPage++;
                pauseMenu_playSound(MENU_SFX_CURSOR, 0);
            }
        }
    }
}

// Pause menu data tables.
u8 lbl_3_data_F510[40] = {
    0x02, 0x05, 0x04, 0x03, 0x08, 0x03, 0x04, 0x05, 0x02, 0x06, 0x00, 0x01,
    0x08, 0x06, 0x07, 0x01, 0x02, 0x00, 0x07, 0x04, 0x04, 0x03, 0x01, 0x02, 0x05, 0x01, 0x02, 0x04,
    0x06, 0x08, 0x07, 0x06, 0x08, 0x05, 0x03, 0x03, 0x05, 0x07, 0x04, 0x06,
};

u8 CommonUIFiles_pauseMenu[992] = {
    ASSET_BYTES(ASSET_TEX_IN_GAME_HUD_TEXT_COUNTS_TEAM_NAMES_RESULTS),
    ASSET_BYTES(ASSET_TEX_HUD_FRAMES),
    ASSET_BYTES(ASSET_TEX_CONTROLS_SCREEN),
    ASSET_BYTES(ASSET_TEX_RESULTS_AND_RANKING_SCREENS),
    ASSET_BYTES(ASSET_TEX_PLAY_CALL_TEXT_DOUBLE_LIGHTNING),
    ASSET_BYTES(ASSET_TEX_MENU_BARS_AND_CURSORS),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_BATTING_MARIO),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_PITCHING_BOWSER),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_3),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_4),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_5),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_6),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_7),
    ASSET_BYTES(ASSET_TEX_HELP_SCREENS_8),
    ASSET_BYTES(ASSET_TEX_PRACTICE_ICONS_BALL_BAT_GOOD_JOB),
    ASSET_BYTES(ASSET_TEX_TEXT_GLYPH_SHEETS),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_MARIO),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_LUIGI),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_PEACH),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_DAISY),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_YOSHI),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_BIRDO),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_WARIO),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_BOWSER),
    ASSET_BYTES(ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR),
    ASSET_BYTES(ASSET_TEX_HELP_TEXT_PAGES),
    ASSET_BYTES(ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS),
    ASSET_BYTES(ASSET_TEX_RECORDS_BOOK),
    ASSET_BYTES(ASSET_STADIUM_PREVIEWS),
    ASSET_BYTES(ASSET_TEX_OPTIONS_SCREEN_TEXT),
    ASSET_BYTES(ASSET_TEX_TITLE_SCREEN_LOGO_AND_ARTWORK),
    ASSET_BYTES(ASSET_TEX_TITLE_SCREEN_MARIO_AND_DK_ARTWORK),
    ASSET_BYTES(ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP),
    ASSET_BYTES(ASSET_TEX_CHARACTER_PORTRAITS_DOTTED),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_1),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_2),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_3),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_4),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_5),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_6),
    ASSET_BYTES(ASSET_TEX_BLANK_TEXTURE_7),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_WELCOME_TO_MARIO_SUPERSTAR_BASEBALL),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_WHAT_S_A_STAR_CHANCE),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_STAR_CHANCE),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_WHAT_S_CHEMISTRY),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_WATCH_YOUR_STAMINA),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_BLOCKS),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_WATCH_OUT_FOR_BARRELS),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_CAREFUL_WHEN_YOU_CROSS_THE_RIVER),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_A_KLAPTRAP),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_STAY_AWAY_FROM_CHAIN_CHOMPS),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_FORECAST_SANDSTORMS),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_TEAM_STARS_ARE_HIDDEN_IN_THE_SAND),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_PIRANHA_PLANT_INFESTATION),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_STAR_PIRANHA_PLANT),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_THWOMPS_CAN_BE_A_PAIN),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_DON_T_GET_BURNT),
    ASSET_BYTES(ASSET_TEX_LOADING_TIP_AIM_FOR_THE_STAR_PANEL),
};

// [exhibition, challenge][fielding team, batting team]
PauseOptionList pauseMenuOptions[2][2] = {
    {
#if VERSION >= VERSION_JP // in the demos an exhibition match can't change the lineup or the control options
        { 5, { PAUSE_OPTION_RESUME, PAUSE_OPTION_LINEUP, PAUSE_OPTION_CONTROLS, PAUSE_OPTION_HOW_TO_PLAY, PAUSE_OPTION_QUIT } },
        { 4, { PAUSE_OPTION_RESUME, PAUSE_OPTION_CONTROLS, PAUSE_OPTION_HOW_TO_PLAY, PAUSE_OPTION_QUIT } },
#else
        { 3, { PAUSE_OPTION_RESUME, PAUSE_OPTION_HOW_TO_PLAY, PAUSE_OPTION_QUIT } },
        { 3, { PAUSE_OPTION_RESUME, PAUSE_OPTION_HOW_TO_PLAY, PAUSE_OPTION_QUIT } },
#endif
    },
    {
        { 7, { PAUSE_OPTION_RESUME, PAUSE_OPTION_SCOUT_FLAGS, PAUSE_OPTION_STAR_MISSIONS, PAUSE_OPTION_LINEUP,
               PAUSE_OPTION_CONTROLS, PAUSE_OPTION_HOW_TO_PLAY, PAUSE_OPTION_QUIT } },
        { 6, { PAUSE_OPTION_RESUME, PAUSE_OPTION_SCOUT_FLAGS, PAUSE_OPTION_STAR_MISSIONS, PAUSE_OPTION_CONTROLS,
               PAUSE_OPTION_HOW_TO_PLAY, PAUSE_OPTION_QUIT } },
    },
};
