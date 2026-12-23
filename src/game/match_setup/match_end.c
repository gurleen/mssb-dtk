#include "game/match_setup/match_end.h"
#include "game/match_setup/match_loading.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_flow.h"
#include "game/challenge/scout_state.h"
#include "mem.h"
#include "Dolphin/rand.h"
#include "game/replay/replay_inputs.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/animation/animation_dispatch.h"
#include "game/animation/scene_effects.h"
#include "main/text/text.h"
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
#include "main/mcard/mcard_scene.h"
#include "main/system/scene_task_list.h"
#include "game/match_setup/pause_menu.h"
#include "game/hud/match_hud_state.h"
#include "main/system/system_state.h"
#include "game/camera/camera_script.h"
#include "main/frontend/character_select.h"
#include "game/match_setup/match_transitions.h"
#include "menus/challenge/challenge_tables.h"
#define REP_HEADER_DATA_FN getRepHeaderData_matchEnd
#include "header_rep_data.h"
#include "main/sound/sound_ids.h"
#include "game/match_setup/gameplay_tables.h"
#include "main/sound/sound_setup.h"


// .text:0x0005BD40 size:0x6D8 mapped:0x8069ADD4
void matchEndGameScreenFunction(void) {
    s8 mvp;
    InputStruct* input = &g_Controls[DEMO_VALUE(g_System.titlePort, (u8)g_System.titlePort)];
    u32 stage = g_GameLogic.gameStatusStep;

    if (stage >= MVP_END_GAME_STEP_START) {
        if (pauseControl.stateFrames < (S16_MAX - 1)) {
            (pauseControl.stateFrames)++;
        } else {
            pauseControl.stateFrames = S16_MAX;
        }
    }
    switch (stage) {
    case MVP_END_GAME_STEP_INIT:
        pauseControl.cursor = 0;
        pauseControl._1DB = 0;
        pauseControl.side = 0;
        pauseControl.stateFrames = 0;
        g_GameLogic.scoreBook_teamDisplayed = 0;
        g_GameLogic.scoreBook_batter_pitcherStatsDisplayed = 0;
        g_GameLogic.scoreBook_scrollIndex = 0;
        g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 0;
        g_GameLogic._118 = 0;
        g_GameLogic.endGameScreenShown = -1;
        if (!g_d_GameSettings.exhibitionMatchInd) {
            awardChallengeCoins();
        }
#if VERSION < VERSION_JP // the demos start the music before the MVP is loaded
        queueSceneMusic(-1);
#endif
        g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_LOAD_UI;
        break;
    case MVP_END_GAME_STEP_LOAD_UI:
        if (loadUIContainer(&CommonUIFiles_matchEnd[1], MATCH_UI_TAG_STAT_BOOK) != 0) {
            g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 0;
            g_MatchHudState[MATCH_HUD_END_FILES_LOADED] = 1;
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_LOAD_MVP_CHARACTER;
        }
        break;
    case MVP_END_GAME_STEP_LOAD_MVP_CHARACTER:
        if (loadMVPCharacter() != 0) {
#if VERSION >= VERSION_JP // the demos have already started the music
            queueSceneMusic(-1);
#endif
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_START;
        }
        break;
    case MVP_END_GAME_STEP_START:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_MVP_BANNER;
        break;
    case MVP_END_GAME_STEP_MVP_BANNER:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(180)) {
            g_GameLogic.framesInGameStatus_copy = 0;
            if (g_GameLogic.humanMvpInd != 0) {
                if (!g_d_GameSettings.exhibitionMatchInd) {
                    g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_SCOREBOARD;
                } else {
                    g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_SAVE_CARD;
                }
            } else {
                g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_SCOREBOARD;
            }
        }
        break;
    case MVP_END_GAME_STEP_MESSAGE_BOX:
        if (g_GameLogic.framesInGameStatus_copy == 1) {
            messageBox_open(7, 0, 0, TEXT_BANK_MENUS, TEXT_MENUS_MVP_RECORDED);
            mvp = StatsScreenScores.mvpRosterLoc[0];
            if (mvp >= 0) {
                messageBox_setSubstrings(inMemRoster[0][mvp].stats.CharID, 0, 0, 0);
            } else {
                mvp = StatsScreenScores.mvpRosterLoc[1];
                if (mvp >= 0) {
                    messageBox_setSubstrings(inMemRoster[0][mvp].stats.CharID, 0, 0, 0);
                }
            }
        }
        if (g_GameLogic.framesInGameStatus_copy >= 0x14 && (input->newButtonInput & INPUT_BUTTON_A)) {
            messageBox_close();
        }
        if (messageBox.state == 4) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_SAVE_CARD;
        }
        break;
    case MVP_END_GAME_STEP_SAVE_CARD:
        if (endGame_memoryCardSaveStep(0) != 0) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_SCOREBOARD;
        }
        break;
    case MVP_END_GAME_STEP_SCOREBOARD:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            endOfGame_menuControl();
        }
        break;
    case MVP_END_GAME_STEP_STAT_BOOK_CLOSE:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            pauseControl.side ^= 1;
            pauseControl.stateFrames = 0;
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_SCOREBOARD;
        }
        break;
    case MVP_END_GAME_STEP_FADE_OUT:
        if (g_GameLogic.playOverFadeOutStarted >= 0) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        } else if (!g_d_GameSettings.exhibitionMatchInd) {
            if (g_d_GameSettings.bJMatchInd == 1) {
                changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.captain]);
            } else {
                changeSceneWithPortrait(SCENE_TRANSITION_PORTRAIT_OUT, challengeTransitionPortraitIDs[g_Challenge.opponentCaptain]);
            }
        } else {
            changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_DONE;
            g_GameLogic.framesInGameStatus_copy = 0;
        }
        break;
    case MVP_END_GAME_STEP_DONE:
        if (g_GameLogic.framesInGameStatus_copy > 0xA) {
            stopStreamedMusic();
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_EXIT;
            g_MatchHudState[MATCH_HUD_SCOREBOARD_REMOVE] = 1;
        }
        break;
    case MVP_END_GAME_STEP_EXIT:
        if (g_GameLogic.playOverFadeOutStarted >= 0) {
            SetGameStatus(GAME_STATUS_CHAMPIONSHIP);
        } else {
            g_GameLogic.exitingToMenu = 1;
            g_GameLogic.framesOfExitingToMenu = 1;
        }
        break;
    }
}

// .text:0x0005BA2C size:0x314 mapped:0x8069AAC0
void endOfGame_menuControl(void) {
    InputStruct* input = &g_Controls[g_System.titlePort];

    if (pauseControl.side == 0) {
#if VERSION < VERSION_JP // the demos leave the screen after 20 seconds
        if (g_GameLogic.framesInGameStatus_copy > 1200) {
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_FADE_OUT;
        } else
#endif
        if (input->newButtonInput & INPUT_BUTTON_A) {
            if (pauseControl.cursor == 0) {
                g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_FADE_OUT;
                sndFXStartEx(MENU_SFX_CONFIRM,menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            } else {
                g_MatchHudState[MATCH_HUD_SCOREBOARD_CLOSE] = 1;
                g_GameLogic.framesInGameStatus_copy = 0;
                g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_STAT_BOOK_CLOSE;
                sndFXStartEx(MENU_SFX_CONFIRM,menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            }
#if VERSION >= VERSION_JP // the demos can't move the cursor to the stat book; they only play a sound for left and right together
        } else if (input->newButtonInput & INPUT_BUTTON_RIGHT) {
            if (pauseControl.cursor == 0) {
                pauseControl.cursor = 1;
                sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (input->newButtonInput & INPUT_BUTTON_LEFT) {
            if (pauseControl.cursor == 1) {
                pauseControl.cursor = 0;
                sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        }
#else
        } else if ((input->newButtonInput & INPUT_BUTTON_RIGHT) && (input->newButtonInput & INPUT_BUTTON_LEFT)) {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
        }
#endif
    } else if (g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] == 0) {
        if (input->newButtonInput & INPUT_BUTTON_B) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = MVP_END_GAME_STEP_STAT_BOOK_CLOSE;
            sndFXStartEx(MENU_SFX_CANCEL,menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        } else if ((input->newButtonInput & INPUT_TRIGGER_R) || (input->newButtonInput & INPUT_TRIGGER_L)) {
            if (input->newButtonInput & INPUT_TRIGGER_L) {
                g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 0;
            } else {
                g_GameLogic.scoreBook_logoFadeDirectionLeft_Right = 1;
            }
            g_GameLogic.scoreBook_teamDisplayed ^= 1;
            sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if (input->newButtonInput & INPUT_BUTTON_RIGHT) {
            if (g_GameLogic.scoreBook_batter_pitcherStatsDisplayed == 0) {
                g_GameLogic.scoreBook_batter_pitcherStatsDisplayed = 1;
                sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (input->newButtonInput & INPUT_BUTTON_LEFT) {
            if (g_GameLogic.scoreBook_batter_pitcherStatsDisplayed == 1) {
                g_GameLogic.scoreBook_batter_pitcherStatsDisplayed = 0;
                sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (input->buttonInput & INPUT_BUTTON_UP) {
            if (g_GameLogic.scoreBook_scrollIndex != 0) {
                g_GameLogic.scoreBook_scrollIndex--;
                sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else if (input->buttonInput & INPUT_BUTTON_DOWN) {
            if (g_GameLogic.scoreBook_scrollIndex < 4) {
                g_GameLogic.scoreBook_scrollIndex++;
                sndFXStartEx(MENU_SFX_CURSOR,menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        }
    }
}

// .text:0x0005B5A0 size:0x48C mapped:0x8069A634
void startChallengeModeMatch(void) {
    int i;
    int j;

#if VERSION >= VERSION_JP // the demos clear the coins only for a Challenge match
    g_d_GameSettings.challengeMinigame_baseCoinsEarned = 0;
    g_d_GameSettings.bJMatchRelated = 0;
#endif
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        if (g_GameLogic.teamIsCPU[g_GameLogic.homeTeamInd] != 0) {
            g_GameLogic.AIDifficulty0Special3Weak[0] = challengeAIDifficulty[g_d_GameSettings.challengeDifficulty];
        } else {
            g_GameLogic.AIDifficulty0Special3Weak[1] = challengeAIDifficulty[g_d_GameSettings.challengeDifficulty];
        }
#if VERSION < VERSION_JP // the demos clear the coins here, so only for Challenge matches
        g_d_GameSettings.challengeMinigame_baseCoinsEarned = 0;
        g_d_GameSettings.bJMatchRelated = 0;
#endif
        if (g_d_GameSettings.bJMatchInd == TRUE) {
            int idx;
            s16 flags;
            int batter;

            g_Scores.Inning = INNINGS_PER_GAME;
            g_Scores.inningLimit = INNINGS_PER_GAME;
            g_Scores.maxNumberOfExtraInnings = 9;
            g_Scores.halfInning = 1;
            g_GameLogic.battingTeamIsHome ^= 1;
            g_GameLogic.fieldingTeamIsHome ^= 1;
            g_GameLogic.teamBatting ^= 1;
            g_GameLogic.teamFielding ^= 1;

            idx = rand() % 2;
            g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome] =
                challengeMatchSituations[g_d_GameSettings.home_AwaySetting][g_d_GameSettings.challengeDifficulty][idx].currentBatter;
            g_BallsStrikesOuts.outs = g_BallsStrikesOuts.storedOuts =
                challengeMatchSituations[g_d_GameSettings.home_AwaySetting][g_d_GameSettings.challengeDifficulty][idx].outs;
            g_Scores.scores[g_GameLogic.battingTeamIsHome].total =
                challengeMatchSituations[g_d_GameSettings.home_AwaySetting][g_d_GameSettings.challengeDifficulty][idx].score;
            if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total < 0) {
                g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total =
                    -g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
                g_Scores.scores[g_GameLogic.battingTeamIsHome].total = 0;
            }

            flags = challengeMatchSituations[g_d_GameSettings.home_AwaySetting][g_d_GameSettings.challengeDifficulty][idx].runnerFlags;
            batter = g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome];
            g_Runners[1].rosterID = -1;
            g_Runners[2].rosterID = -1;
            g_Runners[3].rosterID = -1;

            if (flags & CHALLENGE_RUNNER_ON_FIRST) {
                InMemRunnerType* runner;

                if (--batter < 1) {
                    batter = PLAYERS_PER_TEAM;
                }
                runner = &g_Runners[1];
                runner->rosterID =
                    g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][batter][0];
            }
            if (flags & CHALLENGE_RUNNER_ON_SECOND) {
                InMemRunnerType* runner;

                if (--batter < 1) {
                    batter = PLAYERS_PER_TEAM;
                }
                runner = &g_Runners[2];
                runner->rosterID =
                    g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][batter][0];
            }
            if (flags & CHALLENGE_RUNNER_ON_THIRD) {
                InMemRunnerType* runner;

                if (--batter < 1) {
                    batter = PLAYERS_PER_TEAM;
                }
                runner = &g_Runners[3];
                runner->rosterID =
                    g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][batter][0];
            }
            setBatterContactConstants();
            running_initRunner();
            g_d_GameSettings.home_AwaySetting ^= 1;
        } else {
#if VERSION >= VERSION_JP // the demos give the long match to any of Bowser's last matches, not to his place on the map
            if (Static_Stats_Tables.captainSelectedID[1] == CHAR_ID_BOWSER || g_Challenge.currentNode == CHALLENGE_MAP_NODE_BOWSER_CAPTAIN) {
#else
            if (g_Challenge.finalBowserMatch != 0 || g_Challenge.finalBowserMatchPlayed != 0 || Static_Stats_Tables.captainSelectedID[1] == CHAR_ID_BOWSER) {
#endif
                g_Scores.inningLimit = challengeInnings[g_d_GameSettings.challengeDifficulty].finalBossInningLimit;
            } else {
                g_Scores.inningLimit = challengeInnings[g_d_GameSettings.challengeDifficulty].inningLimit;
            }
            g_Scores.maxNumberOfExtraInnings = g_Scores.inningLimit + 3;
        }
        g_Scores.mercyThreshold = challengeInnings[g_d_GameSettings.challengeDifficulty].mercyThreshold;
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
            if (g_Challenge.characters[i].inGameMissionTracker[j].starMissionStatus != STAR_MISSION_TRACKING_COMPLETED_SAVED) {
                g_Challenge.characters[i].inGameMissionTracker[j].starMissionStatus = STAR_MISSION_TRACKING_NOT_COMPLETED;
            }
        }
    }
}

// Which side won, as awardChallengeCoins sees it. The value picks a row of challenge_baseCoinsAwarded.
typedef enum _COIN_AWARD_RESULT {
    COIN_AWARD_RESULT_HOME_WON = 0, // winnerCd is homeTeamInd
    COIN_AWARD_RESULT_TIE = 1,      // winnerCd is WINNER_CD_TIE
    COIN_AWARD_RESULT_AWAY_WON = 2, // any other winner
} COIN_AWARD_RESULT;

// .text:0x0005B41C size:0x184 mapped:0x8069A4B0
void awardChallengeCoins(void) {
    int result = COIN_AWARD_RESULT_AWAY_WON;
    int diff;

    if (g_Scores.winnerCd == WINNER_CD_TIE) {
        result = COIN_AWARD_RESULT_TIE;
    } else if (g_Scores.winnerCd == g_GameLogic.homeTeamInd) {
        result = COIN_AWARD_RESULT_HOME_WON;
    }
    if (g_d_GameSettings.bJMatchInd == 0) {
        g_d_GameSettings.challengeMinigame_baseCoinsEarned += challenge_baseCoinsAwarded[result];
        diff = __abs(g_Scores.scores[g_GameLogic.homeTeamInd].total - g_Scores.scores[g_GameLogic.homeTeamInd ^ 1].total);
        if (result == COIN_AWARD_RESULT_HOME_WON) {
            g_d_GameSettings.challengeMinigame_baseCoinsEarned += diff * challenge_baseCoinsAwarded[3] / 100;
        } else if (result == COIN_AWARD_RESULT_AWAY_WON) {
            g_d_GameSettings.challengeMinigame_baseCoinsEarned += diff * challenge_baseCoinsAwarded[4] / 100;
        }
        g_d_GameSettings.challengeMinigame_baseCoinsEarned +=
            g_GameLogic.TeamStars[0] * challenge_baseCoinsAwarded[5] / 100;
    } else {
        g_d_GameSettings.challengeMinigame_baseCoinsEarned += challenge_baseCoinsAwarded[result + 9];
        g_d_GameSettings.bJMatchRelated += challenge_baseCoinsAwarded[result + 12];
    }
}

// .text:0x0005B408 size:0x14 mapped:0x8069A49C
void exitMenu_resetFrame(void) {
    g_GameLogic.frame_exitMenuShowing = 0;
}

// .text:0x0005B380 size:0x88 mapped:0x8069A414
int exitMenu_main(u16 buttons) {
    if (g_GameLogic.frame_exitMenuShowing < (S16_MAX - 1)) {
        g_GameLogic.frame_exitMenuShowing++;
    } else {
        g_GameLogic.frame_exitMenuShowing = S16_MAX;
    }
    if (g_GameLogic.frame_exitMenuShowing > 0x14) {
        int result = messageBox_handleInput(buttons);
        if (result == 1) {
            return EXIT_MENU_RESULT_QUIT;
        } else if (result == 2) {
            messageBox_close();
        } else if (result == 4) {
            return EXIT_MENU_RESULT_CANCEL;
        }
    }
    return EXIT_MENU_RESULT_WAITING;
}

// .text:0x0005B368 size:0x18 mapped:0x8069A3FC
void endGame_resetSaveStage(void) {
    g_GameLogic.frames_memoryCardWriteOnMVP = 0;
    g_GameLogic.endGameStage = 0;
}

// g_GameLogic.endGameStage while the MVP is saved to the memory card
typedef enum _END_GAME_SAVE_STAGE {
    END_GAME_SAVE_STAGE_START = 0,        // starts the memory card save task
    END_GAME_SAVE_STAGE_WAIT_RESULT = 1,  // waits for the save task to finish
} END_GAME_SAVE_STAGE;

// .text:0x0005B220 size:0x148 mapped:0x8069A2B4
int endGame_memoryCardSaveStep(int caller) {
#if VERSION >= VERSION_JP // the demos never save here
    if (g_GameLogic.frames_memoryCardWriteOnMVP < (S16_MAX - 1)) {
        g_GameLogic.frames_memoryCardWriteOnMVP++;
    } else {
        g_GameLogic.frames_memoryCardWriteOnMVP = S16_MAX;
    }
    switch (g_GameLogic.endGameStage) {
    case END_GAME_SAVE_STAGE_START:
        if (caller == 1 && g_Minigame.grandPrixInd == 0 && g_Minigame.difficultyUnlockedInd == 0 && g_Minigame.grandPrixUnlockedInd == 0 &&
            g_Minigame.newRecordRank == 0) {
            return 1;
        }
        startMemoryCardTask(g_System.titlePort, 0, 0, 1, 0, MCARD_OPERATION_SAVE_OPTIONS, 5, 0, MCARD_DIALOG_SAVE);
        g_GameLogic.endGameStage++;
        break;
    case END_GAME_SAVE_STAGE_WAIT_RESULT:
        if (currentDrawingItem->state == MCARD_RESULT_OK || currentDrawingItem->state == MCARD_RESULT_DECLINED ||
            currentDrawingItem->state == MCARD_RESULT_GAVE_UP || currentDrawingItem->state == MCARD_RESULT_RETRY) {
            g_GameLogic.endGameStage++;
        }
        break;
    default:
        return 1;
    }
    return 0;
#else
    return 1;
#endif
}
