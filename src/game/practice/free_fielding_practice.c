#include "game/practice/free_fielding_practice.h"
#define REP_HEADER_DATA_FN getRepHeaderData_freeFieldingPractice
#include "header_rep_data.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/roster_data.h"
#include "game/practice/guided_practice.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_flow.h"
#include "game/pitching/pitcher.h"
#include "game/baserunning/runner.h"
#include "game/ball/ball_physics.h"
#include "game/fielding/fielder.h"
#include "main/model/model.h"
#include "HugeAnimStruct.h"
#include "game/match_setup/match_transitions.h"
#include "game/practice/practice_menu.h"
#include "game/math/saturating_increment.h"
#include "main/system/video_rate.h"
#include "game/hud/match_hud_state.h"


void freeFieldingPracticeControl(void) {
    switch (g_Practice.tutorialState) {
    case TUTORIAL_STATE_LOADING:
        freeFieldingPracticeSetup();
        break;
    case TUTORIAL_STATE_PLAYER_CONTROL:
        freeFieldingPracticeRunFrame();
        break;
    }
}

void freeFieldingPracticeSetup(void) {
    switch (g_Practice.practiceState) {
    case PRACTICE_STATE_0:
        hugeAnimStruct.loadState = 0;
        hugeAnimStruct.lineupLoadStep = 0;
        hugeAnimStruct.endOfGameLineup = 0;
        g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] = 0;
        g_Practice.characterLoadStarted = 0;
        g_Practice.completionMenuActive = 0;
        hugeAnimStruct.pitchOnlyMode = 0;
        freeFieldingPracticeLoadCharacters();
        fieldingPractice_resetMem();
        releaseAnimObject(ACTOR_SLOT_BATTER);
        updatePracticeTransitionState(PRACTICE_STATE_1);
        break;
    case PRACTICE_STATE_1:
        if (loadLineupCharacters(g_GameLogic.teamFielding)) {
            updatePracticeTransitionState(PRACTICE_STATE_2);
        }
        break;
    case PRACTICE_STATE_2:
        if (loadPitcherActor()) {
            updatePracticeTransitionState(PRACTICE_STATE_3);
        }
        break;
    case PRACTICE_STATE_3: {
        int team = g_GameLogic.battingTeamIsHome;
        int batting = g_GameLogic.teamBatting;
        int batter = g_GameLogic.currentBatterPerTeam[team];
        CharacterStats (*row)[PLAYERS_PER_TEAM];

        row = inMemRoster;
        row += batting;
        batter = g_GameLogic.battingOrderAndPositionMapping[team][batter][0];
        if (preloadBatterAnimBank((*row)[batter].stats.CharID)) {
            updatePracticeTransitionState(PRACTICE_STATE_4);
        }
        break;
    }
    case PRACTICE_STATE_4:
        if (practice_loadCharacterVoices()) {
            updatePracticeTransitionState(PRACTICE_STATE_7);
        }
        break;
    case PRACTICE_STATE_5:
    case PRACTICE_STATE_6:
        break;
    case PRACTICE_STATE_7:
        practice_finishLoading();
        g_GameLogic.freeFieldingPracticeInd = 1;
        g_GameLogic.TeamStars[0] = MAX_TEAM_STARS;
        g_GameLogic.TeamStars[1] = MAX_TEAM_STARS;
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        setTutorialState(TUTORIAL_STATE_PLAYER_CONTROL);
        break;
    }
}

void freeFieldingPracticeLoadCharacters(void) {
    MinigameSelectSlot* slots;
    int i;
    int j;

    i = 0;
    do {
        practice_loadCharacter(0, i, practiceLineupCharIDs[i + PLAYERS_PER_TEAM], -1);
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_FIELDING) {
            practice_loadCharacter(1, i, practiceLineupCharIDs[i + 2 * PLAYERS_PER_TEAM], -1);
        } else {
            practice_loadCharacter(1, i, practiceLineupCharIDs[i], -1);
        }
        i++;
    } while (i < PLAYERS_PER_TEAM);

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        slots = g_Minigame.selectSlots;

        if (slots[g_Practice.playerPort].charID == CHAR_ID_LUIGI) {
            practice_loadCharacter(0, 0, CHAR_ID_MARIO, -1);
        } else {
            practice_loadCharacter(0, 0, CHAR_ID_LUIGI, -1);
        }
        practice_loadCharacter(1, 0, slots[g_Practice.playerPort].charID, g_Minigame.battingHandedness[g_Practice.playerPort]);
    } else {
        BOOL found;

        practice_loadCharacter(0, 0, g_Minigame.selectSlots[g_Practice.playerPort].charID, g_Minigame.battingHandedness[g_Practice.playerPort]);
        found = FALSE;
        for (j = 1; j < PLAYERS_PER_TEAM; j++) {
            if (g_Minigame.selectSlots[g_Practice.playerPort].charID == inMemRoster[0][j].stats.CharID) {
                practice_loadCharacter(0, j, CHAR_ID_SHYGUY_GREEN, -1);
                found = TRUE;
                break;
            }
        }
        if (!found) {
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (inMemRoster[1][j].stats.CharID == g_Minigame.selectSlots[g_Practice.playerPort].charID) {
                    if (j == 0 || j == 1 || j == 8) {
                        practice_loadCharacter(1, j, CHAR_ID_DIDDY, -1);
                    } else if (j == 2 || j == 3 || j == 4) {
                        practice_loadCharacter(1, j, CHAR_ID_BOWSERJR, -1);
                    } else {
                        practice_loadCharacter(1, j, CHAR_ID_BIRDO, -1);
                    }
                    break;
                }
            }
        }
    }
}

void fieldingPractice_resetMem(void) {
    g_GameLogic.teamIsCPU[0] = 0;
    g_GameLogic.pitcherAIInd[0] = 0;
    g_GameLogic.teamAIInd[0] = 0;
    g_GameLogic.autoFielding[0] = 0;
    g_GameLogic.batterAIInd[0] = 0;
    g_GameLogic.autoRunningInd[0] = 0;
    g_GameLogic.teamIsCPU[1] = 0;
    g_GameLogic.pitcherAIInd[1] = 0;
    g_GameLogic.teamAIInd[1] = 0;
    g_GameLogic.autoFielding[1] = 0;
    g_GameLogic.batterAIInd[1] = 0;
    g_GameLogic.autoRunningInd[1] = 0;
    g_Practice.pitcherAIInd = 0;
    g_Practice.batterAIInd = 0;
    g_Practice.freePracticeInd_writeOnly = 0;
    g_Practice.freeFieldingInd_writeOnly = 0;
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        g_Practice.pitcherAIInd = 1;
        g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] = 1;
        g_Practice.freePracticeInd_writeOnly = 1;
        g_GameLogic.pitcherAIInd[g_GameLogic.fieldingTeamIsHome] = 1;
        g_Practice.rosterID = 1;
        g_GameLogic.teamAIInd[g_GameLogic.fieldingTeamIsHome] = 1;
        g_GameLogic.autoFielding[g_GameLogic.fieldingTeamIsHome] = 1;
    } else {
        g_Practice.batterAIInd = 1;
        g_GameLogic.teamIsCPU[g_GameLogic.teamBatting] = 1;
        g_Practice.freeFieldingInd_writeOnly = 1;
        g_GameLogic.batterAIInd[g_GameLogic.battingTeamIsHome] = 1;
        g_GameLogic.autoRunningInd[g_GameLogic.battingTeamIsHome] = 1;
    }
    g_Practice.frames_sincePracticeCompleted = 0;
    resetCount();
    running_resetRunners();
    resetInMemBall();
    resetInMemPitcher();
    resetInMemFielders();
    g_GameLogic.gameStartBannerShownInd = 0;
    g_GameLogic.currentBatterPerTeam[0] = 1;
    g_GameLogic.currentBatterPerTeam[1] = 1;
}

void freeFieldingPracticeRunFrame(void) {
    g_GameLogic.hudElementLoadingInd = 0;
    g_GameLogic.hudHiddenBetweenPlays = 0;
    SATURATING_INCREMENT(g_Ball.totalFramesAtPlay);
    SATURATING_INCREMENT_U16(g_Practice.frames_sinceMovedToFromMenu);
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
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        matchTransitionPrepareNextAB();
        if (g_GameLogic.framesInGameStatus == 1) {
            freePractice_resetBetweenPlays();
        }
        break;
    case GAME_STATUS_TRANSITION:
        freeFieldingPracticeTransition();
        break;
    case GAME_STATUS_0xA:
        loadRunnersThenStartPlay();
        break;
    }
    if (g_Practice.practiceLevel != PRACTICE_LEVEL_FREE_FIELDING && g_Practice.practiceLevel != PRACTICE_LEVEL_FREE_BAT_AND_RUNNING) {
        g_BallsStrikesOuts.outs = 0;
    }
}

void freePractice_resetBetweenPlays(void) {
    int slots[4];
    int i;
    int j;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        for (i = 0; i < 4; i++) {
            slots[i] = i + 1;
        }
        for (i = 0; i < 4; i++) {
            for (j = 1; j < 4; j++) {
                if (g_Runners[j].rosterID == slots[i]) {
                    slots[i] = -1;
                }
            }
        }
        for (i = 0; i < 4; i++) {
            if (slots[i] >= 0) {
                g_Practice.rosterID = slots[i];
                break;
            }
        }
    }
    if (g_GameLogic.TeamStars[0] == 0) {
        g_GameLogic.TeamStars[0] = MAX_TEAM_STARS;
    }
    if (g_GameLogic.TeamStars[1] == 0) {
        g_GameLogic.TeamStars[1] = MAX_TEAM_STARS;
    }
    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        g_BallsStrikesOuts.outs = 0;
    }
    g_Practice.goalReachedInd = 0;
}

void freeFieldingPracticeTransition(void) {
    releaseRunnerActors();
    g_GameLogic.writeOnly_always0 = 0;
    g_GameLogic.writeOnly_always0_2 = 0;
#if VERSION >= VERSION_JP // the demos don't start over after three outs
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
            g_BallsStrikesOuts.outs = 0;
        }
    }
#endif
    SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
}

void practice_startPitchAfter90Frames(void) {
    if (g_Pitcher.currentStateFrameCounter > practicePitchDelayFrames[VIDEO_RATE][0]) {
        pitcherAITransitionFromPrePitchToWindup(2);
    }
}
