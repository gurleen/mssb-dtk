/* Every dolsqrtf2() call here is inlined, so keep it internal. With the
 * header's default `extern` linkage MWCC also emits the out-of-line copy's
 * _half/_three local statics as weak objects at the head of .rodata, which
 * the original module does not have. */
#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_wallBall
#include "game/minigame/wall_ball.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "header_rep_data.h"
#include "game/math/vec_math.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/minigame/minigame_effects.h"
#include "game/sound/m_sound.h"
#include "game/math/game_math.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "stl/math.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_loading.h"
#include "game/match_setup/roster_init.h"
#include "game/match_setup/scene_skip.h"
#include "game/minigame/toy_field.h"
#include "game/ball/ball_physics.h"
#include "game/pitching/pitcher.h"
#include "game/fielding/fielder.h"
#include "game/stadium/sta_c4.h"
#include "musyx/musyx.h"
#include "main/effects/particle_effects.h"
#include "main/ui/scene_transition.h"
#include "main/effects/hand_foot_effects.h"
#include "game/camera/camera_script.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/minigame_tables.h"
#include "main/effects/dust.h"
#include "main/system/sub.h"
#include "main/system/video_rate.h"
#include "game/data_only/gameplay_tables.h"
#include "game/replay/replay_inputs.h"
#include "game/replay/replay_state.h"
#include "main/sound/sound_setup.h"


#define WALL_BALL_MAX_COINS 100

// .text:0x001160BC size:0x5E0
void wallBallSituationSwitcher(void) {
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_LOAD_GAME:
        wallBallInitializeValues();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
        wallBallTransitionToMinigameStart();
        break;
    case GAME_STATUS_TRANSITION_TO_MINIGAME_START:
        wallBallStartRound();
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        wallBallPrepareNextBatter();
        break;
    case GAME_STATUS_DEFAULT:
        wallBallPrepareNextPitch();
        break;
    case GAME_STATUS_AT_BAT:
        wallBallAtBat();
        break;
    case GAME_STATUS_MINIGAME_NEW_ROUND:
        wallBallCheckRoundsLeft();
        break;
    case GAME_STATUS_INNING_TRANSITION:
        wallBallRoundIntro();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_POSTGAME:
        wallBallPostgame();
        break;
    }
}

// .text:0x001160B8 size:0x4
void wallBallEmptyHook(void) {
}

// .text:0x00115C24 size:0x494
// g_GameLogic.gameStatusStep in wallBallInitializeValues
typedef enum _WALL_BALL_LOAD_STEP {
    WALL_BALL_LOAD_STEP_SETUP = 0,
} WALL_BALL_LOAD_STEP;

void wallBallInitializeValues(void) {
    int fielderIndex;
    s32 i;
    int slot;
    u8 strength;

    if (g_GameLogic.gameStatusStep == WALL_BALL_LOAD_STEP_SETUP) {
#if VERSION >= VERSION_JP // the demos don't clear the HUD popups here
        clearHudPopupQueue();
#endif
        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_WALLBALL;

        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.miniGameCurrentPoints[i] = 0;
            g_Minigame.miniGameLatestPoints[i] = 0;
            g_Minigame.minigamePoints_current_Latest[i][0] = 0;
            g_Minigame.minigamePoints_current_Latest[i][1] = 0;
            g_Minigame.playerSlots.participantSlot[i] = -1;
            g_Minigame.playerSlots.fielderIndex[i] = FIELDING_POSITION_NONE;
            g_Minigame.playerSlots.runnerPlayerIndex[i] = -1;
            g_Minigame.playerSlots.playerRunnerIndex[i] = -1;
            g_Minigame.playerSlots.batterInd[i] = FALSE;
        }

        g_Scores.Inning = 0;
        g_Minigame.turnNumberWithinRound = 0;
        g_Minigame.pointsReqToWin_challenge = 0;
        g_Minigame.rosterID = -1;
        g_Minigame.minigameElapsedFrames = 0;
        g_Minigame.winLossResult = MINIGAME_RESULT_NONE;
        g_Minigame.miniGameTurnCounter = 0;

        if (g_Minigame.multiPlayerInd == 0) {
            g_Scores.inningLimit = wallBall_inningLimits[g_Minigame.soloMinigameDifficulty];
            strength = minigameAIStrengthTable[g_Minigame.GameMode_MiniGame][g_Minigame.soloMinigameDifficulty];
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                g_Minigame.playerSlots.aiStrength[i] = strength;
            }
        } else {
            if (g_Minigame.grandPrixInd != 0) {
                strength = minigameAIStrengthTable[MINI_GAME_ID_MARIO_GRAND_PRIX][0];
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    g_Minigame.playerSlots.aiStrength[i] = strength;
                }
            }
            g_Scores.inningLimit = wallBall_inningLimits[MINIGAME_TABLE_ROW_MULTIPLAYER];
        }

        for (i = 0, slot = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                g_Minigame.playerSlots.participantSlot[slot] = i;
                fielderIndex = slot + FIELDING_POSITION_FIRST_BASE;
                g_Fielders[fielderIndex].minigamePlayerSlot = i;
                g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[slot]] = fielderIndex;
                g_Minigame.playerSlots.playOrder[slot] = i;
                slot++;
            }
        }

        setDefaultInMemFielder();
        wallBallRotatePitchers(TRUE);

        for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
            g_Minigame.wallBallWalls[i].state = WALL_BALL_WALL_STATE_NONE;
            g_Minigame.wallBallWalls[i].row = i;
            g_Minigame.wallIndexTracker[i] = i;
        }
        g_Minigame.wallBallGameState = WALL_BALL_GAME_STATE_CALCULATE_NEW_WALLS;
        g_Minigame._1A80 = 0;
        g_Minigame._1A78 = 0;
        for (i = 0; i < 2; i++) {
            g_Minigame.wallBall_noteBlockRows[i] = (i & 1) ? 0 : 6;
        }
        g_Minigame.wallBallPitcherRotationCounter = 0;
        g_Minigame.wallBallRotatePitchersInd = FALSE;
        g_Minigame.wallBall_hitNoteBlock = 0;
        g_Minigame.wallBall_hitBowserWall = 0;
        g_Minigame.wallBall_bowserWallIndex = -1;
        g_Minigame.wallBall_noteBlockExtraPoints = 0;
        g_Minigame.wallBall_finishPitcherAnimInd = 0;

        for (i = 0; i < WALL_BALL_MAX_COINS; i++) {
            g_Minigame.coinState[i] = FALSE;
        }

        resetParticleSystem();
        updateAndDrawParticles();
        initParticleSystem();
        peachGarden_spawnFountainSpray();
        g_GameLogic.gameStatusStep++;
    } else {
        g_PlayAnimState[1] = 1;
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
    }
}

// .text:0x00115BDC size:0x48
void wallBallTransitionToMinigameStart(void) {
    sndFXStartEx(MENU_SFX_MINIGAME_START, MENU_FX_VOLUME(6), SOUND_PAN_CENTER, 0);
    wallBallRotatePitchers(1);
    SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
}

// .text:0x00115B5C size:0x80
void wallBallStartRound(void) {
    g_Scores.Inning++;
    g_Minigame.turnNumberWithinRound = 0;
    SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    if (g_Minigame.multiPlayerInd != 0 || g_Minigame.grandPrixInd != 0 ||
        g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        minigameQueueHudEvent(MINIGAME_HUD_EVENT_NEW_ROUND, 0);
    }
}

// .text:0x00115AB4 size:0xA8
void wallBallPrepareNextBatter(void) {
    g_Minigame.minigamePlayerSelectedOrder = g_Minigame.playerSlots.playOrder[g_Minigame.turnNumberWithinRound];
    g_GameLogic.playersResetPending = TRUE;
    g_Minigame.miniGameLatestPoints[0] = 0;
    g_Minigame.miniGameLatestPoints[1] = 0;
    g_Minigame.miniGameLatestPoints[2] = 0;
    g_Minigame.miniGameLatestPoints[3] = 0;
    resetBallValuesBetweenBatters();
    resetPitcherValuesBetweenBatters(0);
    setPitcherStatsToInMemPitcher(*(s8*)&g_Minigame.minigamePlayerSelectedOrder);
    VEC_COPY(&g_Batter.boxPosition, &initialBoxPosition);
    SetGameStatus(GAME_STATUS_DEFAULT);
}

// .text:0x00115978 size:0x13C
void wallBallPrepareNextPitch(void) {
    wallBallResetPlayState();
    g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
    g_Minigame.ballStoppedBreakingWallsInd = FALSE;
    g_Minigame.postBallStoppedCounter = 0;
    g_Minigame.wallBallPitchPower = 0;
    g_Minigame.wallBallPitchPowerRemaining = 0;
    g_Minigame.wallBall_hitNoteBlock = 0;
    g_Minigame.wallBall_hitBowserWall = 0;
    g_Minigame.wallBall_bowserWallIndex = -1;
    g_Ball.totalFramesAtPlay = 0;

    if (g_Minigame.miniGameTurnCounter == 0) {
        if (g_GameLogic.playersResetPending != 0) {
            g_GameLogic.playersJustReset = TRUE;
            g_GameLogic.hudElementLoadingInd = TRUE;
        } else {
            g_GameLogic.playersJustReset = FALSE;
        }
        g_GameLogic.playersResetPending = FALSE;
    } else if (g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        g_Minigame.wallBallPitcherRotationCounter = 0;
        g_Minigame.wallBallRotatePitchersInd = TRUE;
#if VERSION >= VERSION_JP // the demos place the pitchers in the next frame's update
        wallBallRotatePitchers(0);
#endif
    } else {
        g_GameLogic.playersJustReset = FALSE;
    }

    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_AT_BAT);
}

// .text:0x001158F8 size:0x80
void wallBallResetPlayState(void) {
    setPitcherStatsToInMemPitcher(*(s8*)&g_Minigame.minigamePlayerSelectedOrder);
    setDefaultInMemBall();
    setDefaultInMemPitcher();
    setDefaultInMemFielder();
    memset(&g_Minigame.aiInputs, 0, 0x78);
#if VERSION >= VERSION_JP // the demos don't turn the animation effects back on here
    setAnimEffectsEnabled(TRUE);
#endif
    g_FieldingLogic.playOverCounter = 0;
    g_SimulationControl.holdInd = 0;
    g_SimulationControl.holdFrames = 4;
}

// .text:0x001158B0 size:0x48
void wallBallCheckRoundsLeft(void) {
    if (g_Scores.Inning >= g_Scores.inningLimit) {
        SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_POSTGAME);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
    }
}

// .text:0x00115828 size:0x88
void wallBallPostgame(void) {
#if VERSION < VERSION_JP // the later versions play this sound when the last turn ends
    sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
#endif
    minigameCalculateRankings();
    if (g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD &&
        g_Minigame.multiPlayerInd == 0) {
        if (g_Minigame.playerSlots.rank[(s8)g_Minigame.soloPlayerSlot] == 1 &&
            g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
            g_Minigame.winLossResult = MINIGAME_RESULT_WIN;
        } else {
            g_Minigame.winLossResult = MINIGAME_RESULT_LOSS;
        }
    }
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
}

// .text:0x00115738 size:0xF0
// g_GameLogic.gameStatusStep in wallBallRoundIntro (the intro before the first pitch)
typedef enum _WALL_BALL_INTRO_STEP {
    WALL_BALL_INTRO_STEP_FADE_IN = 0,
    WALL_BALL_INTRO_STEP_WAIT_SKIP = 1, // waits for the intro timer, or a press of START or A
    WALL_BALL_INTRO_STEP_FADE_OUT = 2,
    WALL_BALL_INTRO_STEP_PREPARE_NEXT_PLAY = 3,
} WALL_BALL_INTRO_STEP;

void wallBallRoundIntro(void) {
    switch (g_GameLogic.gameStatusStep) {
    case WALL_BALL_INTRO_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.gameStatusStep = WALL_BALL_INTRO_STEP_WAIT_SKIP;
        break;
    case WALL_BALL_INTRO_STEP_WAIT_SKIP:
        if (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][2] ||
            (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][1] &&
             checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A))) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            g_GameLogic.gameStatusStep = WALL_BALL_INTRO_STEP_FADE_OUT;
        }
        break;
    case WALL_BALL_INTRO_STEP_FADE_OUT:
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = WALL_BALL_INTRO_STEP_PREPARE_NEXT_PLAY;
        }
        break;
    case WALL_BALL_INTRO_STEP_PREPARE_NEXT_PLAY:
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        break;
    }
}

// .text:0x00115540 size:0x1F8
void wallBallAtBat(void) {
    if (checkForPauses() != 0) {
        return;
    }

    if (g_Minigame.wallBallRotatePitchersInd != 0) {
        wallBallRotatePitchers(0);
    } else if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_PITCH_OR_WAITING_FOR_PITCH) {
        wallBallMultiplayer_AIControl();
        atBat_Pitcher();
        wallBallClearAIControlled();
        wallBallCalc_WallsBroken();
    }

    if (g_Minigame.ballStoppedBreakingWallsInd) {
        if (g_Minigame.postBallStoppedCounter < 0x7FFE) {
            g_Minigame.postBallStoppedCounter++;
        } else {
            g_Minigame.postBallStoppedCounter = 0x7FFF;
        }
    }

    miniGameFielding();

    if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_CALCULATE_NEW_WALLS) {
        wallBallCalculateNewWalls();
        wallBall_clearNoteBlockBurst();
    } else if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_DROP_IN_NEW_WALLS) {
        wallBallDropInNewWalls();
    } else if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_PITCH_OR_WAITING_FOR_PITCH) {
        wallBallHandleWallHit();
        wallBallUpdateWallWobble();
    }

    wallBallUpdateCoins();
    wallBallCalculatePointsAndEndTurn();
}

// .text:0x00115108 size:0x438
void wallBallCalculatePointsAndEndTurn(void) {
    BOOL turnEnded = FALSE;

    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT) {
        if (g_Pitcher.currentStateFrameCounter > FRAMES(75) - 1) {
            turnEnded = TRUE;
        } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE &&
                   g_Pitcher.currentStateFrameCounter == FRAMES(75) - 1) {
            g_Minigame.wallBall_finishPitcherAnimInd = 1;
        }
    } else if (g_Minigame.postBallStoppedCounter > wallBall_frameConsts[VIDEO_RATE][2]) {
        turnEnded = TRUE;
    } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE &&
               g_Minigame.postBallStoppedCounter == wallBall_frameConsts[VIDEO_RATE][2]) {
        g_Minigame.wallBall_finishPitcherAnimInd = 1;
    }

    if (turnEnded) {
        int delta;

        if (g_Minigame.wallBall_hitBowserWall == 0) {
            s16 multiplier = 1;

            if (g_Minigame.multiPlayerInd != 0 || g_Minigame.grandPrixInd != 0 ||
                g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                if (g_Scores.Inning == g_Scores.inningLimit) {
                    multiplier = wallBall_lastInningMultiplier;
                }
            }

            if (g_Minigame.wallBall_hitNoteBlock == 1) {
                delta = g_Minigame.wallBall_noteBlockExtraPoints + wallBall_pitchPowerAndCoinTable[10] * multiplier;
                g_Minigame.miniGameCurrentPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] += delta;
                g_Minigame.wallBall_noteBlockExtraPoints = 0;
            } else {
                delta = g_Minigame.miniGameLatestPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] * multiplier;
                g_Minigame.miniGameCurrentPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] += delta;
            }
        } else {
            delta = 0;
            if (g_Minigame.multiPlayerInd != 0 || g_Minigame.grandPrixInd != 0 ||
                g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                s16 half;
                s16 i;

                half = g_Minigame.miniGameCurrentPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] / 2;

                g_Minigame.miniGameCurrentPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] -= half;
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (i != (s8)g_Minigame.minigamePlayerSelectedOrder) {
                        g_Minigame.miniGameCurrentPoints[i] += half / 3;
                    }
                }
                delta = -half;
            }
        }

        if (g_d_GameSettings.exhibitionMatchInd == 0 &&
            (s8)g_Minigame.minigamePlayerSelectedOrder == scoutState.humanTeam) {
            starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_WALL_BALL_NOTE_BLOCKS, delta, g_Minigame.wallBall_hitNoteBlock);
        }

#if VERSION >= VERSION_JP // the demos move the player's fielder to where the pitcher stood
        g_Minigame.wallBall_lastPitcherX = g_Pitcher.pitcherCoord.x;
        g_Minigame.wallBall_lastPitcherZ = g_Pitcher.pitcherCoord.z;
#else
        if (g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE || g_Minigame.multiPlayerInd != 0) {
            int fielder = g_Minigame.playerSlots.fielderIndex[(s8)g_Minigame.minigamePlayerSelectedOrder];

            g_Fielders[fielder].pos.x = g_Pitcher.pitcherCoord.x;
            g_Fielders[fielder].pos.z = g_Pitcher.pitcherCoord.z;
        }
#endif
        g_Minigame.turnNumberWithinRound++;

        if (g_Minigame.turnNumberWithinRound >= g_Minigame.miniGameNumberOfParticipants) {
            g_Minigame.turnNumberWithinRound -= g_Minigame.miniGameNumberOfParticipants;
            g_Scores.Inning++;

            if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0 &&
                g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                g_Scores.Inning--;
                if (g_Minigame.wallBall_hitNoteBlock == 1) {
                    if (g_Scores.inningLimit < wallBall_inningLimitThreshold) {
                        g_Scores.inningLimit++;
                    }
                } else {
                    s16 i;

                    g_Scores.inningLimit--;
                    if (g_Minigame.wallBall_hitBowserWall != 0) {
                        for (i = 0; i < 1; i++) {
                            if (g_Scores.inningLimit == 0) break;
                            g_Scores.inningLimit--;
                        }
                    }
                }
            }
        }

        wallBall_clearNoteBlockBurst();

        if (g_Scores.Inning > g_Scores.inningLimit) {
#if VERSION >= VERSION_JP // the demos play this sound a little later, in wallBallPostgame
            sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
#endif
            SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_POSTGAME);
        } else {
            g_Minigame.wallBallGameState = WALL_BALL_GAME_STATE_CALCULATE_NEW_WALLS;
            SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
            if (g_Minigame.multiPlayerInd != 0 || g_Minigame.grandPrixInd != 0 ||
                g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                if (g_Minigame.turnNumberWithinRound == 0) {
                    minigameQueueHudEvent(MINIGAME_HUD_EVENT_NEW_ROUND, 0);
                }
            }
        }
    }
}

// .text:0x0011502C size:0xDC
void wallBallTurnOverCountdown(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
        g_GameLogic.CountdownUntilFade = wallBall_frameConsts[VIDEO_RATE][0];
    }
    g_GameLogic.CountdownUntilFade--;
    if (g_GameLogic.CountdownUntilFade == 7) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
    if (g_GameLogic.CountdownUntilFade <= 0) {
        wallBallEndTurn();
    }
}

// .text:0x00114FC0 size:0x6C
void wallBallEndTurn(void) {
    g_GameLogic.playersResetPending = TRUE;
    g_GameLogic.playersJustReset = TRUE;
    g_GameLogic.hudHiddenBetweenPlays = TRUE;
    g_Minigame.turnNumberWithinRound++;
    if (g_Minigame.turnNumberWithinRound >= g_Minigame.miniGameNumberOfParticipants) {
        SetGameStatus(GAME_STATUS_MINIGAME_NEW_ROUND);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    }
}

// .text:0x00114A88 size:0x538 mapped:0x80753B1C
void wallBallRotatePitchers(int force) {
    int i;
    MiniGameStruct* base;
    g_Minigame.wallBallPitcherRotationCounter++;
    if (g_Minigame.wallBallPitcherRotationCounter == 1 || force) {
#if VERSION >= VERSION_JP // the demos do not keep the last pitcher position
        if (g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE || g_Minigame.multiPlayerInd) {
            int prior = (g_Minigame.turnNumberWithinRound + 3) % 4;
            s8 slot = g_Minigame.playerSlots.playOrder[prior];
            s8 fielderIndex = g_Minigame.minigameFielderIndex[slot];
            g_Fielders[fielderIndex].pos.x = g_Minigame.wallBall_lastPitcherX;
            g_Fielders[fielderIndex].pos.z = g_Minigame.wallBall_lastPitcherZ;
        }
#endif

        base = &g_Minigame;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            s8 character = g_Minigame.playerSlots.characterIndex[i];
            int relative;
            if (character < 0) continue;
            relative = i - base->turnNumberWithinRound;
            if (relative < 0) relative += base->miniGameNumberOfParticipants;
            if (relative == 0) {
                g_Minigame.wallBallWaitingLocations[g_Minigame.playerSlots.playOrder[i]].x = fieldingStartingCoords_regular[0].x;
                g_Minigame.wallBallWaitingLocations[g_Minigame.playerSlots.playOrder[i]].z = fieldingStartingCoords_regular[0].z;
            } else {
                g_Minigame.wallBallWaitingLocations[g_Minigame.playerSlots.playOrder[i]].x = wallBall_pitcherWaitingOffsets[relative * 2];
                g_Minigame.wallBallWaitingLocations[g_Minigame.playerSlots.playOrder[i]].z = wallBall_pitcherWaitingOffsets[relative * 2 + 1];
            }
        }
        if (force) {
            for (i = 0; i < base->miniGameNumberOfParticipants; i++) {
                s8 fielderIndex = g_Minigame.playerSlots.fielderIndex[i];
                g_Fielders[fielderIndex].pos.x = g_Minigame.wallBallWaitingLocations[i].x;
                g_Fielders[fielderIndex].pos.y = 0.0f;
                g_Fielders[fielderIndex].pos.z = g_Minigame.wallBallWaitingLocations[i].z;
            }
            return;
        }
    }
    if (g_Minigame.wallBallPitcherRotationCounter >= wallBall_frameConsts[VIDEO_RATE][1]) {
        g_Minigame.wallBallRotatePitchersInd = FALSE;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                s8 fielderIndex = g_Minigame.minigameFielderIndex[i];
                g_Fielders[fielderIndex].currentVelocity = 0.0f;
            }
        }
        return;
    }

    {
        f32 frames = (f32)(wallBall_frameConsts[VIDEO_RATE][1] - g_Minigame.wallBallPitcherRotationCounter);
        f32 factor = 1.0f / frames;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                s8 fielderIndex = g_Minigame.minigameFielderIndex[i];
                InMemFielder* fielder = &g_Fielders[fielderIndex];
                f32 dx = g_Minigame.wallBallWaitingLocations[i].x - fielder->pos.x;
                f32 dz = g_Minigame.wallBallWaitingLocations[i].z - fielder->pos.z;
                f32 distance;
                dx *= factor;
                dz *= factor;
                fielder->velocityX = dx;
                fielder->velocityZ = dz;
                fielder->pos.x += dx;
                fielder->pos.z += dz;
                distance = dolsqrtf2(dx * dx + dz * dz);
                fielder->currentVelocity = distance;
                if (fielder->currentVelocity > 0.0f) {
                    // BUG: divides dx for both directions.
                    fielder->xMovementDir = dx / fielder->currentVelocity;
                    fielder->zMovementDir = dx / fielder->currentVelocity;
                }
            }
        }
    }
}

// .text:0x00114A2C size:0x5C mapped:0x80753AC0
void wallBallUpdateWalls(void) {
    if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_CALCULATE_NEW_WALLS) {
        wallBallCalculateNewWalls();
        wallBall_clearNoteBlockBurst();
    } else if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_DROP_IN_NEW_WALLS) {
        wallBallDropInNewWalls();
    } else if (g_Minigame.wallBallGameState == WALL_BALL_GAME_STATE_PITCH_OR_WAITING_FOR_PITCH) {
        wallBallHandleWallHit();
        wallBallUpdateWallWobble();
    }
}

// .text:0x001149B8 size:0x74 mapped:0x80753A4C
int wallBallCompareWalls(const void* firstPtr, const void* secondPtr) {
    const u8* first = firstPtr;
    const u8* second = secondPtr;
    WallBallWall* firstWall = &g_Minigame.wallBallWalls[*first];
    WallBallWall* secondWall = &g_Minigame.wallBallWalls[*second];

    if (firstWall->state == WALL_BALL_WALL_STATE_STANDING && secondWall->state != WALL_BALL_WALL_STATE_STANDING) {
        return -1;
    }
    if (firstWall->state != WALL_BALL_WALL_STATE_STANDING && secondWall->state == WALL_BALL_WALL_STATE_STANDING) {
        return 1;
    }
    return firstWall->row - secondWall->row;
}

static inline void zeroWords(unsigned int* p, unsigned int count) {
    unsigned int n = 0;
    unsigned int* q = p;
    do {
        *q++ = 0;
        n++;
    } while (n < count);
}

// .text:0x00114384 size:0x634 mapped:0x80753418
void wallBallCalculateNewWalls(void) {
    unsigned int active;
    int desired;
    int candidateCount;
    unsigned int counts[3];
    int candidates[WALL_BALL_WALL_COUNT];

    if (g_Minigame.multiPlayerInd || g_Minigame.grandPrixInd ||
        g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        switch (g_Scores.Inning) {
        case 1: desired = 1; break;
        case 2: desired = 2; break;
        default: desired = 3; break;
        }
    } else {
        if (g_Minigame.miniGameTurnCounter < 6) desired = 1;
        else if (g_Minigame.miniGameTurnCounter < 11) desired = 2;
        else if (g_Minigame.miniGameTurnCounter < 16) desired = 3;
        else desired = 4;
    }

    insertionSort(wallBallCompareWalls, g_Minigame.wallIndexTracker, g_Minigame.wallIndexTracker, 1, WALL_BALL_WALL_COUNT);
    {
        unsigned int rank = 0;
        do {
            u8 index = g_Minigame.wallIndexTracker[rank];
            WallBallWall* wall = &g_Minigame.wallBallWalls[index];
            wall->row = rank;
            rank++;
        } while (rank < WALL_BALL_WALL_COUNT);
    }
    zeroWords(counts, 3);
    {
        unsigned int n;
        active = 0;
        n = 0;
        do {
            u8 index = g_Minigame.wallIndexTracker[n];
            WallBallWall* wall = &g_Minigame.wallBallWalls[index];
            if (wall->state == WALL_BALL_WALL_STATE_STANDING) {
                active++;
                counts[wall->kind]++;
            }
            n++;
        } while (n < WALL_BALL_WALL_COUNT);
    }
    {
        unsigned int rank = 0;
        do {
            u8 index = g_Minigame.wallIndexTracker[rank];
            WallBallWall* wall = &g_Minigame.wallBallWalls[index];
            wall->targetPos.x = wallBall_wallPosTable[wall->row].x;
            wall->targetPos.y = wallBall_wallPosTable[wall->row].y;
            wall->targetPos.z = wallBall_wallPosTable[wall->row].z;
            if (rank < active) {
                wall->state = WALL_BALL_WALL_STATE_SLIDING_FORWARD;
            } else {
                wall->pos.x = wall->targetPos.x;
                wall->pos.y = wall->targetPos.y;
                wall->pos.z = wall->targetPos.z;
                wall->pos.x += wallBall_wallPosTable[WALL_BALL_WALL_COUNT + wall->row].x;
                wall->pos.y += wallBall_wallPosTable[WALL_BALL_WALL_COUNT + wall->row].y;
                wall->pos.z += wallBall_wallPosTable[WALL_BALL_WALL_COUNT + wall->row].z;
                wall->state = WALL_BALL_WALL_STATE_DROPPING_IN;
                wall->kind = WALL_BALL_WALL_KIND_BOWSER;
                counts[wall->kind]++;
                wall->strength = wallBall_pitchPowerAndCoinTable[4 + wall->kind];
            }
            wall->_26 = 0;
            wall->tiltAcceleration = wall->tiltVelocity = wall->tiltAngle = 0.0f;
            rank++;
        } while (rank < WALL_BALL_WALL_COUNT);
    }

    if (active < WALL_BALL_WALL_COUNT) {
        if (counts[2] == 0) {
            u8 eligible[WALL_BALL_WALL_COUNT];
            unsigned int rank;
            u8 eligibleCount = 0;
            u8 chosen;
            for (rank = active; rank < WALL_BALL_WALL_COUNT; rank++) {
                unsigned int j = 0;
                do {
                    if (rank == g_Minigame.wallBall_noteBlockRows[j]) break;
                    j++;
                } while (j < 2);
                if (j < 2) continue;
                eligible[eligibleCount++] = rank;
            }
            if (eligibleCount) chosen = eligible[RandomInt_Game(eligibleCount)];
            else chosen = RandomInt_Game_Range(active, WALL_BALL_WALL_COUNT - 1);
            {
                WallBallWall* wall = &g_Minigame.wallBallWalls[g_Minigame.wallIndexTracker[chosen]];
                wall->kind = WALL_BALL_WALL_KIND_NOTE_BLOCK;
                wall->strength = wallBall_pitchPowerAndCoinTable[4 + wall->kind];
                counts[1]--;
            }
        }

        if (counts[1] > desired) {
            candidateCount = 0;
            {
                unsigned int rank;
                for (rank = active; rank < WALL_BALL_WALL_COUNT; rank++) {
                    WallBallWall* wall = &g_Minigame.wallBallWalls[g_Minigame.wallIndexTracker[rank]];
                    if (wall->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) continue;
                    if (rank != 0) {
                        WallBallWall* prev = &g_Minigame.wallBallWalls[g_Minigame.wallIndexTracker[rank - 1]];
                        if (prev->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) continue;
                    }
                    if (rank != WALL_BALL_WALL_COUNT - 1 && desired > 1) {
                        WallBallWall* next = &g_Minigame.wallBallWalls[g_Minigame.wallIndexTracker[rank + 1]];
                        if (next->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) continue;
                    }
                    candidates[candidateCount] = rank;
                    candidateCount++;
                }
            }
            if (candidateCount != 0) {
                while (counts[1] > desired) {
                    int selected = RandomInt_Game(candidateCount);
                    WallBallWall* wall = &g_Minigame.wallBallWalls[g_Minigame.wallIndexTracker[candidates[selected]]];
                    wall->kind = WALL_BALL_WALL_KIND_NORMAL;
                    counts[1]--;
                    wall->strength = wallBall_pitchPowerAndCoinTable[4 + wall->kind];
                    {
                        unsigned int shift = selected;
                        for (; shift < candidateCount - 1; shift++) candidates[shift] = candidates[shift + 1];
                    }
                    if (--candidateCount <= 0) break;
                }
            }
        }
    }

    {
        unsigned int n = 0;
        do {
            g_Minigame.wallBall_noteBlockRows[n + 1] = g_Minigame.wallBall_noteBlockRows[n];
            n++;
        } while (n < 1);
    }
    {
        unsigned int rank = 0;
        do {
            u8 index = g_Minigame.wallIndexTracker[rank];
            WallBallWall* wall = &g_Minigame.wallBallWalls[index];
            if (wall->kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) {
                g_Minigame.wallBall_noteBlockRows[0] = rank;
                break;
            }
            rank++;
        } while (rank < WALL_BALL_WALL_COUNT);
    }
    g_Minigame.wallBallGameState = WALL_BALL_GAME_STATE_DROP_IN_NEW_WALLS;
    g_Minigame._1A80 = 7;
}

// .text:0x00114204 size:0x180 mapped:0x80753298
void wallBallDropInNewWalls(void) {
    int i;
    int active = 0;

    for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
        WallBallWall* wall = &g_Minigame.wallBallWalls[i];
        if (wall->state == WALL_BALL_WALL_STATE_SLIDING_FORWARD) {
            wall->pos.x += wallBall_wallStateOffsets[VIDEO_RATE][3];
            wall->pos.y += wallBall_wallStateOffsets[VIDEO_RATE][4];
            wall->pos.z += wallBall_wallStateOffsets[VIDEO_RATE][5];
            if (wall->pos.z >= wall->targetPos.z) {
                wall->pos.z = wall->targetPos.z;
                wall->state = WALL_BALL_WALL_STATE_STANDING;
            }
            active++;
        }
    }

    if (active == 0) {
        for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
            WallBallWall* wall = &g_Minigame.wallBallWalls[i];
            if (wall->state == WALL_BALL_WALL_STATE_DROPPING_IN) {
                wall->pos.x += wallBall_wallStateOffsets[VIDEO_RATE][0];
                wall->pos.y += wallBall_wallStateOffsets[VIDEO_RATE][1];
                wall->pos.z += wallBall_wallStateOffsets[VIDEO_RATE][2];
                if (wall->pos.y <= wall->targetPos.y) {
                    wall->pos.y = wall->targetPos.y;
                    wall->state = WALL_BALL_WALL_STATE_STANDING;
                    spawnColoredDust((Vec*)&wall->targetPos.x, TRUE);
                    callSfx(SFX_MINI_WALL_BALL_WALL_DROP);
                }
                active++;
            }
        }
        if (active == 0) {
            g_Minigame.wallBallGameState = WALL_BALL_GAME_STATE_PITCH_OR_WAITING_FOR_PITCH;
        }
    }
}

// .text:0x00113F14 size:0x2F0 mapped:0x80752FA8
void wallBallHandleWallHit(void) {
    int i;

    if (g_Ball.pitchHangtimeCounter < 1) return;

    for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
        WallBallWall* wall = &g_Minigame.wallBallWalls[i];
        f32 ballZ = g_Ball.ballPosition.z - g_Ball.groundYForBounces - wallBall_wallBounceConsts[1];
        if (wall->state != WALL_BALL_WALL_STATE_STANDING || !(ballZ <= wall->pos.z) || g_Minigame.ballStoppedBreakingWallsInd) continue;

        wall->strength -= g_Minigame.wallBallPitchPowerRemaining;
        if ((s16)wall->strength <= 0) {
            int coin;
            u8 count;
            g_Minigame.wallBallPitchPowerRemaining = -wall->strength;
            wall->state = WALL_BALL_WALL_STATE_BROKEN;
            g_Minigame.miniGameLatestPoints[(s8)g_Minigame.minigamePlayerSelectedOrder] += wallBall_pitchPowerAndCoinTable[7 + wall->kind];
            count = (u8)wallBall_nCoinsToGenerate[wall->kind];
            for (coin = 0; coin < WALL_BALL_MAX_COINS; coin++) {
                if (g_Minigame.coinState[coin] == FALSE) {
                    f32 angle;
                    g_Minigame.coinFrameCounter[coin] = 0;
                    g_Minigame.coinState[coin] = TRUE;
                    g_Minigame.coinPos[coin].x = wallBall_coinSpawnPositions[wall->row].x;
                    g_Minigame.coinPos[coin].y = wallBall_coinSpawnPositions[wall->row].y;
                    g_Minigame.coinPos[coin].z = wallBall_coinSpawnPositions[wall->row].z;
                    angle = MTXDegToRad((f32)(rand() % 180));
                    g_Minigame.coinVelocity[coin].x = wallBall_coinPhysicsConsts[VIDEO_RATE][1] * (f32)cos(angle);
                    g_Minigame.coinVelocity[coin].z = wallBall_coinPhysicsConsts[VIDEO_RATE][1] * (f32)sin(angle);
                    g_Minigame.coinVelocity[coin].y = wallBall_coinPhysicsConsts[VIDEO_RATE][0];
                    if ((u8)--count == 0) break;
                }
            }
            rumblePlayer(g_Minigame.playerSlots.characterIndex[(s8)g_Minigame.minigamePlayerSelectedOrder], 0);
        } else {
            wall->tiltAngle = 0.0f;
            wall->tiltVelocity = wallBall_wallMotionConsts[VIDEO_RATE][0];
            wall->tiltAcceleration = wallBall_wallMotionConsts[VIDEO_RATE][1];
            callSfx(SFX_MINI_WALL_BALL_WALL_HIT);
            wallBallBounceBallOffWall();
        }
        return;
    }
}

// .text:0x00113EC0 size:0x54 mapped:0x80752F54
void wallBallBounceBallOffWall(void) {
    f32 factor = wallBall_wallBounceConsts[0];
    g_Pitcher.ballVelocity.z = -g_Pitcher.ballVelocity.z;
    g_Pitcher.ballVelocity.x *= factor;
    g_Pitcher.ballVelocity.y *= factor;
    g_Pitcher.ballVelocity.z *= factor;
    g_Minigame.ballStoppedBreakingWallsInd = TRUE;
}

// .text:0x00113D20 size:0x1A0 mapped:0x80752DB4
void wallBallUpdateWallWobble(void) {
    WallBallWall* wall;
    int i;
    s8 crossed = FALSE;

    for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
        f32 previous;
        s8 sign;
        wall = &g_Minigame.wallBallWalls[i];
        previous = wall->tiltAngle;

        if (previous == 0.0f && wall->tiltVelocity == 0.0f) {
            continue;
        }

        wall->tiltAngle = (f32)(wall->tiltVelocity * cos(previous) + wall->tiltAngle);
        if (wall->tiltAngle >= 0.0f) {
            sign = -1;
        } else {
            sign = 1;
        }

        if (previous < wall->tiltAngle) {
            if (previous < 0.0f && wall->tiltAngle >= 0.0f) crossed = TRUE;
        } else {
            if (previous > 0.0f && wall->tiltAngle <= 0.0f) crossed = TRUE;
        }

        if (crossed) {
            wall->tiltVelocity *= wallBall_wallMotionConsts[VIDEO_RATE][2];
            if (fabs(wall->tiltVelocity) < wall->tiltAcceleration * wallBall_wallMotionConsts[VIDEO_RATE][2]) {
                wall->tiltAcceleration = 0.0f;
                wall->tiltVelocity = 0.0f;
                wall->tiltAngle = 0.0f;
            }
            crossed = FALSE;
        }
        wall->tiltVelocity += sign * wall->tiltAcceleration;
    }
}

// .text:0x00113A48 size:0x2D8 mapped:0x80752ADC
void wallBallCalc_WallsBroken(void) {
    int i;
    int total;
    int remaining;

    if (g_Ball.pitchHangtimeCounter != 1) return;

    g_Minigame.wallBallPitchPower = wallBall_pitchPowerAndCoinTable[3];
    if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT) {
        g_Minigame.wallBallPitchPower = wallBall_pitchPowerAndCoinTable[2];
    } else if (g_Pitcher.ChargePitchType >= CHARGE_PITCH_TYPE_SLIDER) {
        g_Minigame.wallBallPitchPower = (s16)LinearInterpolateToNewRange(
            g_Pitcher.pitchChargeUp, 0.0f, 1.0f, (f32)wallBall_pitchPowerAndCoinTable[0], (f32)wallBall_pitchPowerAndCoinTable[1]);
    }
    g_Minigame.wallBallPitchPowerRemaining = g_Minigame.wallBallPitchPower;

    total = 0;
    {
        // Walks the struct by bytes: indexing wallIndexTracker gives other registers.
        u8* cursor = (u8*)&g_Minigame;
        i = 0;
        do {
            u8 index = cursor[(uptr)&((MiniGameStruct*)0)->wallIndexTracker];
            total += g_Minigame.wallBallWalls[index].strength;
            if (g_Minigame.wallBallWalls[index].kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) {
                i++;
                break;
            }
            i++;
            cursor++;
        } while (i < WALL_BALL_WALL_COUNT);
    }
    if (g_Minigame.wallBallPitchPower >= total) {
        if (i < WALL_BALL_WALL_COUNT) {
            u8 index = g_Minigame.wallIndexTracker[i];
            WallBallWall* wall = &g_Minigame.wallBallWalls[index];
            if (g_Minigame.wallBallPitchPower <= total + wall->strength - 1) {
                g_Minigame.wallBall_hitNoteBlock = TRUE;
            }
        } else {
            g_Minigame.wallBall_hitNoteBlock = TRUE;
        }
    }
    if (g_Minigame.wallBall_hitNoteBlock == TRUE) return;

    remaining = g_Minigame.wallBallPitchPower;
    for (i = 0; i < WALL_BALL_WALL_COUNT; i++) {
        u8 index = g_Minigame.wallIndexTracker[i];
        WallBallWall* wall = &g_Minigame.wallBallWalls[index];
        remaining -= wall->strength;
        if ((s16)remaining < 0) break;
    }
    if (--i >= 0) {
        u8 index = g_Minigame.wallIndexTracker[i];
        WallBallWall* wall = &g_Minigame.wallBallWalls[index];
        if (wall->kind == WALL_BALL_WALL_KIND_BOWSER) {
            g_Minigame.wallBall_bowserWallIndex = i;
            g_Minigame.wallBall_hitBowserWall = TRUE;
        }
    }
}

// .text:0x00113950 size:0xF8 mapped:0x807529E4
void wallBallUpdateCoins(void) {
    int i;

    for (i = 0; i < WALL_BALL_MAX_COINS; i++) {
        if (g_Minigame.coinState[i]) {
            g_Minigame.coinFrameCounter[i]++;
            g_Minigame.coinPos[i].x += g_Minigame.coinVelocity[i].x;
            g_Minigame.coinPos[i].y += g_Minigame.coinVelocity[i].y;
            g_Minigame.coinPos[i].z += g_Minigame.coinVelocity[i].z;
            g_Minigame.coinVelocity[i].y -= wallBall_coinPhysicsConsts[VIDEO_RATE][2];
            if (g_Minigame.coinPos[i].y < sD_coinPhysicsConsts[VIDEO_RATE][14]) {
                g_Minigame.coinPos[i].y = sD_coinPhysicsConsts[VIDEO_RATE][14];
                g_Minigame.coinVelocity[i].y = -g_Minigame.coinVelocity[i].y * wallBall_coinPhysicsConsts[VIDEO_RATE][3];
                g_Minigame.coinVelocity[i].x *= wallBall_coinPhysicsConsts[VIDEO_RATE][4];
                g_Minigame.coinVelocity[i].z *= wallBall_coinPhysicsConsts[VIDEO_RATE][4];
            }
            if (g_Minigame.coinFrameCounter[i] > wallBall_frameConsts[VIDEO_RATE][4]) {
                g_Minigame.coinState[i] = FALSE;
            }
        }
    }
}

// .text:0x0011391C size:0x34 mapped:0x807529B0
void wallBallClearInputs(void) {
    memset(&g_Minigame.aiInputs, 0, 0x78);
}

// .text:0x001136FC size:0x220 mapped:0x80752790
void wallBallAIPitches(void) {
    MiniGameStruct* minigame = &g_Minigame;
    int i = 0;
    u8 difficulty = minigame->playerSlots.aiStrength[(s8)minigame->minigamePlayerSelectedOrder];
    s16 minimum = 0;
    s16 maximum = S16_MAX;
    int lastSpecial = 0;

    do {
        u8 index = g_Minigame.wallIndexTracker[i];
        minimum += minigame->wallBallWalls[index].strength;
        if (minigame->wallBallWalls[index].kind == WALL_BALL_WALL_KIND_NOTE_BLOCK) {
            lastSpecial = i;
            i++;
            break;
        }
        i++;
    } while ((s8)i < WALL_BALL_WALL_COUNT);
    if ((s8)i < WALL_BALL_WALL_COUNT) {
        u8 index = g_Minigame.wallIndexTracker[(s8)i];
        WallBallWall* wall = &g_Minigame.wallBallWalls[index];
        maximum = minimum + wall->strength - 1;
    }

    if (RandomInt_Game(100) < wallBall_aiOffsetChance[difficulty][(s8)lastSpecial]) {
        int offset = RandomInt_Game_Range(wallBall_aiOffsetRange[difficulty][0], wallBall_aiOffsetRange[difficulty][1]);
        minimum += (s16)offset;
        maximum += (s16)offset;
    }

    if (minimum <= wallBall_pitchPowerAndCoinTable[2] && wallBall_pitchPowerAndCoinTable[2] <= maximum) {
        minigame->ai_wbThrowType_bbVertAngle = WALL_BALL_AI_THROW_TYPE_PERFECT;
    } else if (minimum <= wallBall_pitchPowerAndCoinTable[3] && wallBall_pitchPowerAndCoinTable[3] <= maximum) {
        minigame->ai_wbThrowType_bbVertAngle = WALL_BALL_AI_THROW_TYPE_CURVE_BALL;
    } else if (maximum >= wallBall_pitchPowerAndCoinTable[0] && minimum <= wallBall_pitchPowerAndCoinTable[1]) {
        minigame->ai_wbThrowType_bbVertAngle = WALL_BALL_AI_THROW_TYPE_CHARGE;
        if (minimum < wallBall_pitchPowerAndCoinTable[0]) minimum = wallBall_pitchPowerAndCoinTable[0];
        if (maximum > wallBall_pitchPowerAndCoinTable[1]) maximum = wallBall_pitchPowerAndCoinTable[1];
        minigame->ai_wbChargePower_bbSwingFrame = RandomInt_Game_Range(minimum, maximum);
    } else {
        minigame->ai_wbThrowType_bbVertAngle = WALL_BALL_AI_THROW_TYPE_OVERCHARGE;
    }

    if (minigame->ai_wbThrowType_bbVertAngle == WALL_BALL_AI_THROW_TYPE_PERFECT && RandomInt_Game(100) < wallBall_aiPerfectMissChance[difficulty]) {
        minigame->ai_wbThrowType_bbVertAngle = WALL_BALL_AI_THROW_TYPE_OVERCHARGE;
    }
}

// .text:0x001133C4 size:0x338 mapped:0x80752458
void wallBallMultiplayer_AIControl(void) {
    MiniGameStruct* base = &g_Minigame;
    s8 i;

    i = 0;
    do {
        g_Minigame.portOfAIBeingProcessed[i] = FALSE;
        i++;
    } while (i < 4);

    i = 0;
    do {
        s8 character = g_Minigame.playerSlots.characterIndex[i];
        if (character < 0 || character >= 4) continue;
        if ((s8)i != (s8)g_Minigame.minigamePlayerSelectedOrder) continue;
        if (!g_Minigame.playerSlots.aiControlledInd[i]) continue;

        g_Minigame.portOfAIBeingProcessed[character] = TRUE;
        memset(&g_Minigame.aiInputs[character], 0, sizeof(InputStruct));

        switch ((s8)base->wallBallAISwitchVar) {
        case WALL_BALL_AI_STATE_CALCULATE_PITCH:
            wallBallAIPitches();
            *(s8*)&base->minigameAICountDownTillAction = 60;
            base->wallBallAISwitchVar = WALL_BALL_AI_STATE_WAIT_FOR_PITCH;
            break;
        case WALL_BALL_AI_STATE_WAIT_FOR_PITCH:
            if (--*(s8*)&base->minigameAICountDownTillAction > 0) break;
            switch (base->ai_wbThrowType_bbVertAngle) {
            case WALL_BALL_AI_THROW_TYPE_PERFECT:
                base->wallBallAISwitchVar = WALL_BALL_AI_STATE_PERFECT_PITCH;
                break;
            case WALL_BALL_AI_THROW_TYPE_OVERCHARGE:
                base->wallBallAISwitchVar = WALL_BALL_AI_STATE_OVERCHARGE;
                break;
            case WALL_BALL_AI_THROW_TYPE_CHARGE:
                base->wallBallAISwitchVar = WALL_BALL_AI_STATE_CHARGE_PITCH;
                break;
            case WALL_BALL_AI_THROW_TYPE_CURVE_BALL:
            default:
                base->wallBallAISwitchVar = WALL_BALL_AI_STATE_CURVE_BALL;
                break;
            }
            break;
        case WALL_BALL_AI_STATE_PERFECT_PITCH:
            g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A;
            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            base->wallBallAISwitchVar = WALL_BALL_AI_STATE_PERFECT_PITCH_FILL_BAR;
            break;
        case WALL_BALL_AI_STATE_PERFECT_PITCH_FILL_BAR:
            if (g_Pitcher.windupCountdownUntilBallReleased < chargePitchFrames[VIDEO_RATE][2]) {
                base->wallBallAISwitchVar = WALL_BALL_AI_STATE_UNKNOWN_9;
            } else {
                g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            }
            break;
        case WALL_BALL_AI_STATE_OVERCHARGE:
            g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A;
            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            base->wallBallAISwitchVar = WALL_BALL_AI_STATE_OVERCHARGE_HOLD_A;
            break;
        case WALL_BALL_AI_STATE_OVERCHARGE_HOLD_A:
            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            break;
        case WALL_BALL_AI_STATE_CHARGE_PITCH:
            g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A;
            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            base->wallBallAISwitchVar = WALL_BALL_AI_STATE_CHARGE_PITCH_CHARGE_UP_BAR;
            break;
        case WALL_BALL_AI_STATE_CHARGE_PITCH_CHARGE_UP_BAR:
            if (g_Pitcher.framesAHeldForChargePitches == 0 &&
                (s16)LinearInterpolateToNewRange(
                    1.0f - (f32)g_Pitcher.windupCountdownUntilBallReleased / (f32)g_Pitcher.chargePitchWindupFrames,
                    0.0f, 1.0f, (f32)wallBall_pitchPowerAndCoinTable[0], (f32)wallBall_pitchPowerAndCoinTable[1]) >=
                    base->ai_wbChargePower_bbSwingFrame) {
                base->wallBallAISwitchVar = WALL_BALL_AI_STATE_UNKNOWN_9;
            } else {
                g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            }
            break;
        case WALL_BALL_AI_STATE_CURVE_BALL:
            g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A;
            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
            base->wallBallAISwitchVar = WALL_BALL_AI_STATE_UNKNOWN_9;
            break;
        case WALL_BALL_AI_STATE_UNKNOWN_9:
            break;
        }
    } while (++i < 4);
}

// .text:0x00113398 size:0x2C
void wallBallClearAIControlled(void) {
    s8 i;

    i = 0;
    do {
        g_Minigame.portOfAIBeingProcessed[i] = FALSE;
        i++;
    } while (i < 4);
}
