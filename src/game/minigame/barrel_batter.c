#include "game/minigame/barrel_batter.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/hud/match_hud_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_barrelBatter
#include "header_rep_data.h"
#include "musyx/musyx.h"
#include "game/sound/m_sound.h"
#include "game/match_setup/roster_init.h"
#include "game/ball/ball_physics.h"
#include "game/pitching/pitcher.h"
#include "game/batting/batter.h"
#include "game/baserunning/runner.h"
#include "game/fielding/fielder.h"
#include "game/animation/scene_effects.h"
#include "Dolphin/stl.h"
#include "game/math/game_math.h"
#include "main/ui/scene_transition.h"
#include "game/minigame/toy_field.h"
#include "game/match_setup/match_loading.h"
#include "game/match_setup/match_main.h"
#include "main/effects/dust.h"
#include "game/minigame/minigame_effects.h"
#include "main/system/sub.h"
#include "main/system/video_rate.h"
#include "game/camera/camera_script.h"
#include "game/match_setup/scene_skip.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/minigame_tables.h"
#include "game/replay/replay_inputs.h"
#include "game/replay/replay_state.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"


// Indexes of bB_dropConsts
enum {
    BB_BASE_BLOW_UP_DELAY,
    BB_BLOW_UP_DELAY_INCREMENT,
    BB_BOMB_BARREL_THRESHOLD
};

// g_Minigame.bB_aiSwingStage
enum {
    BB_AI_SWING_PRESS_A,
    BB_AI_SWING_PRESS_DIRECTION,
    BB_AI_SWING_HOLD
};

typedef struct {
    s8 barrelIndex;
    s8 barrelsCleared;
    s16 score;
} BB_AICandidate;

static inline void bB_shiftBarrelDown(int i) {
    g_Minigame.barrels[i - 1].barrelState = g_Minigame.barrels[i].barrelState;
    g_Minigame.barrels[i - 1].barrelColour = g_Minigame.barrels[i].barrelColour;
    g_Minigame.barrels[i - 1].currentPos.x = g_Minigame.barrels[i].currentPos.x;
    g_Minigame.barrels[i - 1].currentPos.y = g_Minigame.barrels[i].currentPos.y;
    g_Minigame.barrels[i - 1].currentPos.z = g_Minigame.barrels[i].currentPos.z;
    g_Minigame.barrels[i].barrelState = BB_BARREL_STATE_EMPTY;
}

static inline BB_barrelStruct *bB_getBarrel(int barrelIndex) {
    return &g_Minigame.barrels[barrelIndex];
}

// .text:0x001324E8 size:0x9F4 mapped:0x8077157C
void barrelBatterSwitcher(void) {
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_LOAD_GAME:
        bB_LoadGame();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
        bB_TransitionToMinigameStart();
        break;
    case GAME_STATUS_TRANSITION_TO_MINIGAME_START:
        bB_nextRound();
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        bB_startTurn();
        break;
    case GAME_STATUS_DEFAULT:
        bB_prepareNextPitch();
        break;
    case GAME_STATUS_AT_BAT:
        bB_AtBat();
        break;
    case GAME_STATUS_LIVE_BALL:
        bB_liveBallUpdate();
        break;
    case GAME_STATUS_TRANSITION:
        barrelBatterTransitionToMainFunction();
        break;
    case GAME_STATUS_MINIGAME_NEW_ROUND:
        bB_nextRoundOrPostgame();
        break;
    case GAME_STATUS_INNING_TRANSITION:
        bB_inningTransition();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_POSTGAME:
        bB_endGame();
        break;
    case GAME_STATUS_GAME_START_MOVIE:
    case GAME_STATUS_END_OF_GAME:
    case GAME_STATUS_0xA:
    case GAME_STATUS_PAUSED:
    case GAME_STATUS_0xC:
    case GAME_STATUS_HOW_TO_PLAY_SCREEN:
    case GAME_STATUS_MVP_END_GAME:
    case GAME_STATUS_0x10:
    case GAME_STATUS_0x11:
    case GAME_STATUS_0x12:
    case GAME_STATUS_HOMERUN_END:
    case GAME_STATUS_HOMERUN_LAP:
    case GAME_STATUS_BATTER_CELEBRATION:
    case GAME_STATUS_STAR_CHANCE_VS:
    case GAME_STATUS_CHAMPIONSHIP:
    case GAME_STATUS_0x18:
        break;
    }
}

// .text:0x001323CC size:0x11C mapped:0x80771460
void bB_dropFallingBarrels(void) {
    u32 i;

    for (i = 0; i < BB_BARREL_COUNT; i++) {
        if (g_Minigame.barrels[i].barrelState == BB_BARREL_STATE_DROPPING) {
            bB_dropBarrel(i);
        }
    }
}

// .text:0x001320BC size:0x310 mapped:0x80771150
// g_GameLogic.gameStatusStep in bB_LoadGame
typedef enum _BB_LOAD_STEP {
    BB_LOAD_STEP_SETUP = 0,
} BB_LOAD_STEP;

void bB_LoadGame(void) {
    int i;

    if (g_GameLogic.gameStatusStep == BB_LOAD_STEP_SETUP) {
#if VERSION >= VERSION_JP // the demos don't clear the HUD popups here
        clearHudPopupQueue();
#endif

        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_BARREL_BATTER;

        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.miniGameCurrentPoints[i] = 0;
            g_Minigame.miniGameLatestPoints[i] = 0;
            g_Minigame.minigamePoints_current_Latest[i][0] = 0;
            g_Minigame.minigamePoints_current_Latest[i][1] = 0;
            g_Minigame.playerSlots.participantSlot[i] = -1;
            g_Minigame.playerSlots.fielderIndex[i] = -1;
            g_Minigame.playerSlots.runnerPlayerIndex[i] = -1;
            g_Minigame.playerSlots.playerRunnerIndex[i] = -1;
            g_Minigame.playerSlots.batterInd[i] = TRUE;
        }

        g_Scores.Inning = 0;
        g_Minigame.pointsReqToWin_challenge = 0;
        g_Minigame.winLossResult = MINIGAME_RESULT_NONE;
        *(s8 *)&g_Minigame.minigamePlayerSelectedOrder = -1;
        g_Minigame.rosterID = -1;
        g_Minigame.minigameElapsedFrames = 0;
        g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw = 0;
        g_Minigame.bB_bombBarrelID_bOD_hrPitch = -1;

        if (g_Minigame.multiPlayerInd == 0) {
            g_Scores.inningLimit = 1;
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                g_Minigame.playerSlots.aiStrength[i] =
                    minigameAIStrengthTable[g_Minigame.GameMode_MiniGame][g_Minigame.soloMinigameDifficulty];
            }
            if (g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD) {
                g_Minigame.pointsReqToWin_challenge = bB_challengePointsRequired[g_Minigame.soloMinigameDifficulty];
            }
        } else {
            if (g_Minigame.grandPrixInd != 0) {
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    g_Minigame.playerSlots.aiStrength[i] = minigameAIStrengthTable[MINI_GAME_ID_MARIO_GRAND_PRIX][0];
                }
            }
            g_Scores.inningLimit = bB_turnConsts[BB_TURN_CONST_MULTIPLAYER_ROUNDS];
        }

        bB_resetBarrels();

        g_Minigame.turnNumberWithinRound = 0;
        g_Minigame.barrelBatter_scoreCalculatedInd = 0;
        g_Minigame.barrelBatterChargeMeter = 0;
        g_GameLogic.gameStatusStep++;
    } else {
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
    }
}

// .text:0x0013207C size:0x40 mapped:0x80771110
void bB_TransitionToMinigameStart(void) {
    sndFXStartEx(MENU_SFX_MINIGAME_START, MENU_FX_VOLUME(6), SOUND_PAN_CENTER, 0);
    SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
}

// .text:0x00131FFC size:0x80 mapped:0x80771090
void bB_nextRound(void) {
    g_Scores.Inning++;
    g_Minigame.turnNumberWithinRound = 0;

    if (g_Minigame.multiPlayerInd == 0) {
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        return;
    }

    minigameQueueHudEvent(MINIGAME_HUD_EVENT_NEW_ROUND, 0);
    if (g_Scores.Inning == 1) {
        minigames_shufflePlayOrder();
    }
    SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
}

// .text:0x00131EC4 size:0x138 mapped:0x80770F58
// g_GameLogic.gameStatusStep in bB_startTurn (the default case is the first pitch, not a step)
typedef enum _BB_TURN_START_STEP {
    BB_TURN_START_STEP_SETUP = 0, // picks the batter and resets the turn
    BB_TURN_START_STEP_LOAD_BATTER = 1,
} BB_TURN_START_STEP;

void bB_startTurn(void) {
    switch (g_GameLogic.gameStatusStep) {
    case BB_TURN_START_STEP_SETUP:
        g_Minigame.rosterID = g_Minigame.playerSlots.playOrder[g_Minigame.turnNumberWithinRound];
        g_GameLogic.playersResetPending = TRUE;
        g_Minigame.miniGameTurnCounter = 0;
        g_Minigame.batterTurnOverInd = 0;
        if (g_Minigame.multiPlayerInd == 0) {
            g_Minigame.bB_pitchesRemainingInTurn = bB_turnConsts[g_Minigame.soloMinigameDifficulty];
        } else {
            g_Minigame.bB_pitchesRemainingInTurn = bB_turnConsts[BB_TURN_CONST_MULTIPLAYER_PITCHES];
        }
        resetBallValuesBetweenBatters();
        resetPitcherValuesBetweenBatters(0);
        setPitcherStatsToInMemPitcher(-1);
        setBatterContactConstants();
        setInMemBatterConstants(g_Minigame.rosterID);
        highLevelSimulationFlag[2] = 0;
        g_GameLogic.gameStatusStep++;
        break;
    case BB_TURN_START_STEP_LOAD_BATTER:
        if (loadBatterActor() != 0) {
            g_PlayAnimState[1] = 1;
            g_GameLogic.gameStatusStep++;
        }
        break;
    default:
        g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 1;
        SetGameStatus(GAME_STATUS_DEFAULT);
        break;
    }
}

// .text:0x00131C88 size:0x23C mapped:0x80770D1C
void bB_prepareNextPitch(void) {
    bB_resetPlayStructs();
    bB_startDropAll();

    g_Minigame.bOD_fireworkBurstCount = 0;
    g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
    g_Minigame.barrelBatter_scoreCalculatedInd = 0;
    g_Minigame.barrelBatter_hitBarrelID = -1;
    g_Minigame.barrelBatter_barrelsHit = 0;
    g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw = 0;
    g_Ball.totalFramesAtPlay = 0;
    g_Ball.framesSinceHit = -1;
    g_Batter.swingInd = FALSE;
    g_Batter.framesSinceStartOfSwing = 0;
    g_Pitcher.windupCountdownUntilBallReleased = bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_WINDUP];

    if (g_GameLogic.playersResetPending) {
        g_GameLogic.playersJustReset = TRUE;
        g_GameLogic.hudElementLoadingInd = TRUE;
    } else {
        g_GameLogic.playersJustReset = FALSE;
    }
    g_GameLogic.playersResetPending = FALSE;

    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_AT_BAT);
}

// .text:0x00131540 size:0x748 mapped:0x807705D4
// g_GameLogic.gameStatusStep in barrelBatterTransitionToMainFunction (the end of a turn)
typedef enum _BB_TURN_END_STEP {
    BB_TURN_END_STEP_DROP_BARRELS = 0,
    BB_TURN_END_STEP_WAIT = 1, // waits for the win or turn-end frames
    BB_TURN_END_STEP_FADE_OUT = 2,
    BB_TURN_END_STEP_NEXT = 3, // next batter, a new round, or the end of a solo game
} BB_TURN_END_STEP;

void barrelBatterTransitionToMainFunction(void) {
    switch (g_GameLogic.gameStatusStep) {
    case BB_TURN_END_STEP_DROP_BARRELS:
        bB_startDropAll();
        g_Minigame.turnNumberWithinRound++;
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep++;
        break;
    case BB_TURN_END_STEP_WAIT:
        if (g_Minigame.winLossResult == MINIGAME_RESULT_WIN) {
            if (g_GameLogic.framesInGameStatus_copy >= bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_WIN_WAIT]) {
                g_GameLogic.gameStatusStep++;
            }
        } else {
            if (g_GameLogic.framesInGameStatus_copy >= bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_TURN_END_WAIT]) {
                g_GameLogic.gameStatusStep++;
            }
        }
        break;
    case BB_TURN_END_STEP_FADE_OUT:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        g_GameLogic.gameStatusStep++;
        break;
    case BB_TURN_END_STEP_NEXT:
        if (sceneTransition.covered != 0) {
            if (g_Minigame.multiPlayerInd != 0) {
                if (g_Minigame.turnNumberWithinRound < g_Minigame.miniGameNumberOfParticipants) {
                    SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
                } else {
                    SetGameStatus(GAME_STATUS_MINIGAME_NEW_ROUND);
                }
            } else {
                minigameCalculateRankings();
                SetGameStatus(GAME_STATUS_MVP_END_GAME);
                bB_resetBarrels();
                bB_startDropAll();
            }
            barrelBatter_stopBarrelExplosions();
            g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 1;
        }
        break;
    }

    bB_updateBarrels();
}

// .text:0x001312D4 size:0x26C mapped:0x80770368
void bB_endGame(void) {
#if VERSION < VERSION_JP // the later versions play this sound when the last turn ends
    sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
#endif
    minigameCalculateRankings();
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    bB_resetBarrels();
    bB_startDropAll();
}

// .text:0x0013128C size:0x48 mapped:0x80770320
void bB_nextRoundOrPostgame(void) {
    if (g_Scores.Inning >= g_Scores.inningLimit) {
        SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_POSTGAME);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
    }
}

// .text:0x0013119C size:0xF0 mapped:0x80770230
// g_GameLogic.gameStatusStep in bB_inningTransition
typedef enum _BB_INNING_STEP {
    BB_INNING_STEP_FADE_IN = 0,
    BB_INNING_STEP_WAIT_SKIP = 1, // waits for the intro timer, or a press of START or A
    BB_INNING_STEP_FADE_OUT = 2,
    BB_INNING_STEP_PREPARE_NEXT_PLAY = 3,
} BB_INNING_STEP;

void bB_inningTransition(void) {
    switch (g_GameLogic.gameStatusStep) {
    case BB_INNING_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.gameStatusStep = BB_INNING_STEP_WAIT_SKIP;
        break;
    case BB_INNING_STEP_WAIT_SKIP:
        if (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][2] ||
            (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][1] &&
             checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A))) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            g_GameLogic.gameStatusStep = BB_INNING_STEP_FADE_OUT;
        }
        break;
    case BB_INNING_STEP_FADE_OUT:
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = BB_INNING_STEP_PREPARE_NEXT_PLAY;
        }
        break;
    case BB_INNING_STEP_PREPARE_NEXT_PLAY:
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        break;
    }
}

// .text:0x00131114 size:0x88 mapped:0x807701A8
void bB_resetPlayStructs(void) {
    setInMemBatterConstants(g_Minigame.rosterID);
    setDefaultInMemBall();
    setDefaultInMemPitcher();
    setDefaultInMemBatter();
    running_setDefaultRunners();
    setDefaultInMemFielder();
    memset(&g_Minigame.aiInputs, 0, 0x78);
#if VERSION >= VERSION_JP // the demos don't restart the animations and the stadium's particles between pitches
    pauseAnimations();
    spawnStadiumAmbientParticles();
#endif
    g_FieldingLogic.playOverCounter = 0;
    g_SimulationControl.holdInd = 0;
    g_SimulationControl.holdFrames = 4;
}

// .text:0x00130C6C size:0x4A8 mapped:0x8076FD00
void bB_AtBat(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (checkForPauses()) {
            return;
        }
        if (g_Minigame.miniGameTurnCounter != 0 || g_GameLogic.framesInGameStatus >= bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_FIRST_PITCH_DELAY]) {
            atBat_Pitcher();
        }
        bB_AI();
        atBat_batter();
        bB_clearAIControlled();
        running_main();
        bB_updateBarrels();
    }
    barrelBatterUpdateTurnOver();
}

// .text:0x00130ACC size:0x1A0 mapped:0x8076FB60
void barrelBatterUpdateTurnOver(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT) {
            if (g_Minigame.bB_pitchesRemainingInTurn == 0) {
                g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
                g_Minigame.batterTurnOverInd = 2;
            }
            g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw = 0;
            g_Minigame.bB_bombBarrelID_bOD_hrPitch = -1;
        }
    } else {
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
            g_GameLogic.CountdownUntilFade = bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_MISS_COUNTDOWN];
        }
        g_GameLogic.CountdownUntilFade--;
        if (g_Minigame.batterTurnOverInd != 0) {
            if (g_GameLogic.CountdownUntilFade <= 0) {
                bB_endTurnTransition();
            }
        } else if (g_GameLogic.CountdownUntilFade <= 0) {
            SetGameStatus(GAME_STATUS_DEFAULT);
        }
#if VERSION >= VERSION_JP // the demos play this sound a little later, in bB_endGame
        if (g_Minigame.batterTurnOverInd != 0 &&
            (g_Minigame.multiPlayerInd == 0 ||
             (g_Minigame.multiPlayerInd != 0 &&
              g_Minigame.turnNumberWithinRound + 1 >= g_Minigame.miniGameNumberOfParticipants &&
              g_Scores.Inning >= g_Scores.inningLimit)) &&
            g_Minigame.winLossResult == MINIGAME_RESULT_NONE && g_GameLogic.CountdownUntilFade == 1) {
            sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
        }
#endif
    }
}

// .text:0x00130A80 size:0x4C mapped:0x8076FB14
void bB_endTurnTransition(void) {
    g_Minigame.bB_bombBarrelID_bOD_hrPitch = -1;
    g_GameLogic.playersResetPending = TRUE;
    g_GameLogic.playersJustReset = TRUE;
    g_GameLogic.hudHiddenBetweenPlays = TRUE;
    SetGameStatus(GAME_STATUS_TRANSITION);
}

// .text:0x001307D0 size:0x2B0 mapped:0x8076F864
void bB_liveBallUpdate(void) {
    ballPhysics();
    bB_updateBarrels();
    barrelBatterLiveBallSubFun();
}

// .text:0x00130288 size:0x548 mapped:0x8076F31C
void barrelBatterLiveBallSubFun(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Ball.framesSinceHit >= bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_LIVE_BALL]) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            if (g_Minigame.multiPlayerInd == 0 && g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD &&
                g_Minigame.miniGameCurrentPoints[g_Minigame.rosterID] >= g_Minigame.pointsReqToWin_challenge) {
                g_Minigame.batterTurnOverInd = 2;
                g_Minigame.winLossResult = MINIGAME_RESULT_WIN;
                g_Minigame.challenge_minigame_haven_tWonYetIndicator = 0;
                minigameQueueHudEvent(MINIGAME_HUD_EVENT_GOAL_REACHED, bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_GOAL_BANNER_DELAY]);
            }

            if (g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw != 0) {
                g_Minigame.bB_pitchesRemainingInTurn += bB_turnConsts[g_Minigame.multiPlayerInd + BB_TURN_CONST_BOMB_BONUS_PITCHES];
            }

            if (g_Minigame.bB_pitchesRemainingInTurn == 0) {
                g_Minigame.batterTurnOverInd = 2;
            }
        }
    }

    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        return;
    }
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
        g_GameLogic.CountdownUntilFade = bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_HIT_COUNTDOWN];
    }

    g_GameLogic.CountdownUntilFade--;
    if (g_GameLogic.CountdownUntilFade <= 0) {
        if (bB_noBarrelsBouncing()) {
            bB_refillBarrelsAfterTurn();
        }
    }

#if VERSION >= VERSION_JP // the demos play this sound a little later, in bB_endGame
    if (g_Minigame.batterTurnOverInd != 0 &&
        (g_Minigame.multiPlayerInd == 0 ||
         (g_Minigame.multiPlayerInd != 0 &&
          g_Minigame.turnNumberWithinRound + 1 >= g_Minigame.miniGameNumberOfParticipants &&
          g_Scores.Inning >= g_Scores.inningLimit)) &&
        g_Minigame.winLossResult == MINIGAME_RESULT_NONE && g_GameLogic.CountdownUntilFade == 1) {
        sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
    }
#endif
}

// .text:0x0012FFD4 size:0x2B4 mapped:0x8076F068
void bB_refillBarrelsAfterTurn(void) {
    g_Minigame.bB_bombBarrelID_bOD_hrPitch = -1;
    bB_collapseBlownUpBarrels();

    bB_chooseBombBarrel_dropNewBarrels();
    if (g_Minigame.batterTurnOverInd != 0) {
        SetGameStatus(GAME_STATUS_TRANSITION);
    } else {
        SetGameStatus(GAME_STATUS_DEFAULT);
    }
}

// .text:0x0012FE84 size:0x150 mapped:0x8076EF18
void bB_resetBarrels(void) {
    int i;
    for (i = 0; i < BB_BARREL_COUNT; i++) {
        g_Minigame.barrels[i].barrelState = BB_BARREL_STATE_DROPPING;
        g_Minigame.barrels[i].animationCounter = 0;
        g_Minigame.barrels[i].bouncingInd = FALSE;
        g_Minigame.barrels[i].desiredPos.x = barrelBaseCoordinates[i].x;
        g_Minigame.barrels[i].desiredPos.y = barrelBaseCoordinates[i].y;
        g_Minigame.barrels[i].desiredPos.z = barrelBaseCoordinates[i].z;
        g_Minigame.barrels[i].currentPos.x = barrelBaseCoordinates[i].x;
        g_Minigame.barrels[i].currentPos.y = barrelBaseCoordinates[i].y;
        g_Minigame.barrels[i].currentPos.z = barrelBaseCoordinates[i].z;
        g_Minigame.barrels[i].currentPos.y += bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_DROP_HEIGHT];
        g_Minigame.barrels[i].currentPos.y += (i % BB_ROWS) * 10 - (RandomInt_Sim(0x65) * 5) / 100.0;
        g_Minigame.barrels[i].barrelColour = RandomInt_Sim(3);
    }
}

// .text:0x0012FD6C size:0x118 mapped:0x8076EE00
void bB_startDropAll(void) {
    int i;
    for (i = 0; i < BB_BARREL_COUNT; i++) {
        if (g_Minigame.barrels[i].barrelState != BB_BARREL_STATE_EMPTY) {
            g_Minigame.barrels[i].posAtStartOfTurn.x = g_Minigame.barrels[i].currentPos.x;
            g_Minigame.barrels[i].posAtStartOfTurn.y = g_Minigame.barrels[i].currentPos.y;
            g_Minigame.barrels[i].posAtStartOfTurn.z = g_Minigame.barrels[i].currentPos.z;
            g_Minigame.barrels[i].barrelState = BB_BARREL_STATE_DROPPING;
        }
        g_Minigame.barrels[i].animationCounter = 0;
    }
}

// .text:0x0012FAC4 size:0x2A8 mapped:0x8076EB58
void bB_updateBarrels(void) {
    BB_barrelStruct *barrel;
    int i;

    bB_checkIfBarrelHitAndCalculateScore();
    for (i = 0; i < BB_BARREL_COUNT; i++) {
        barrel = &g_Minigame.barrels[i];

        SATURATING_INCREMENT(barrel->animationCounter);

        if (barrel->barrelState == BB_BARREL_STATE_DROPPING) {
            bB_dropBarrel(i);
        }
        if (barrel->barrelState == BB_BARREL_STATE_READY_TO_BLOW_UP) {
            bB_blowUpBarrelWhenReady(i);
        }
        if (barrel->bouncingInd != 0) {
            bB_updateBarrelBounce(i);
        }
    }
}

// .text:0x0012F9D4 size:0xF0 mapped:0x8076EA68
void bB_dropBarrel(int barrelIndex) {
    BB_barrelStruct *barrel = &g_Minigame.barrels[barrelIndex];

    barrel->currentPos.y = barrel->currentPos.y + bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_FALL_VELOCITY];
    if (barrel->currentPos.y < barrel->desiredPos.y) {
        barrel->currentPos.y = barrel->desiredPos.y;
        if (barrel->posAtStartOfTurn.y != barrel->desiredPos.y) {
            Vec pos;
            pos.x = barrel->currentPos.x;
            pos.y = barrel->currentPos.y;
            pos.z = barrel->currentPos.z;
            pos.y = -pos.y;
            pos.z = pos.z - 1.0f;
            if (barrel->currentPos.y <= 0.0f) {
                spawnColoredDust(&pos, TRUE);
                callSfx(SFX_MINI_BARREL_LAND);
            } else {
                spawnColoredDust(&pos, FALSE);
                callSfx(SFX_MINI_BARREL_LAND_ON_BARREL);
            }
        }
        barrel->barrelState = BB_BARREL_STATE_NEUTRAL;
    }
}

// .text:0x0012F624 size:0x3B0 mapped:0x8076E6B8
void bB_checkIfBarrelHitAndCalculateScore(void) {
    BOOL barrelHitFlags[BB_BARREL_COUNT];
    s32 counter;
    int barrelRow;
    int barrelColumn;
    int delayToBlowUp;
    BOOL loopAgainInd;
    int barrelID;

    counter = g_Ball.framesSinceHit;
    if (counter <= 0 || g_Minigame.barrelBatter_scoreCalculatedInd ||
        g_Ball.ballPosition.z < barrelBaseCoordinates[0].z - bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HALF_WIDTH] ||
        g_Batter.contactType < HIT_CONTACT_TYPE_RIGHT_NICE || g_Batter.contactType > HIT_CONTACT_TYPE_LEFT_NICE) {
        return;
    }

    for (barrelRow = 0; barrelRow < BB_ROWS; barrelRow++) {
        if (g_Ball.ballPosition.y < barrelBaseCoordinates[barrelRow].y + bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HEIGHT]) {
            break;
        }
    }

    if (barrelRow < BB_ROWS && !(g_Ball.ballPosition.x < barrelBaseCoordinates[0].x - bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HALF_WIDTH])) {
        for (barrelColumn = 0; barrelColumn < BB_BARREL_COUNT; barrelColumn += BB_ROWS) {
            if (g_Ball.ballPosition.x < barrelBaseCoordinates[barrelColumn].x + bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HALF_WIDTH]) {
                break;
            }
        }

        if (barrelColumn < BB_BARREL_COUNT) {
            g_Minigame.barrelBatter_hitBarrelID = barrelColumn + barrelRow;
            for (counter = 0; counter < BB_BARREL_COUNT; counter++) {
                barrelHitFlags[counter] = FALSE;
            }

            delayToBlowUp = bB_dropConsts[VIDEO_RATE][BB_BASE_BLOW_UP_DELAY];
            barrelID = g_Minigame.barrelBatter_hitBarrelID;
            g_Minigame.barrels[barrelID].barrelState = BB_BARREL_STATE_READY_TO_BLOW_UP;
            g_Minigame.barrels[barrelID].animationCounter = 0;
            g_Minigame.barrels[barrelID].delayUntilBlownUp = delayToBlowUp;
            delayToBlowUp += bB_dropConsts[VIDEO_RATE][BB_BLOW_UP_DELAY_INCREMENT];

            if (g_Minigame.bB_bombBarrelID_bOD_hrPitch == barrelID && g_Minigame.barrels[barrelID].barrelColour == BB_BARREL_COLOUR_BROWN) {
                g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw = TRUE;
            }

            while (TRUE) {
                loopAgainInd = FALSE;
                for (counter = 0; counter < BB_BARREL_COUNT; counter++) {
                    if (g_Minigame.barrels[counter].barrelState == BB_BARREL_STATE_READY_TO_BLOW_UP &&
                        g_Minigame.barrels[counter].delayUntilBlownUp != delayToBlowUp &&
                        barrelHitFlags[counter] == FALSE) {
                        if (g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw != 0) {
                            bB_connectingBarrels(counter, delayToBlowUp, TRUE);
                        } else {
                            bB_connectingBarrels(counter, delayToBlowUp, FALSE);
                        }
                        barrelHitFlags[counter] = TRUE;
                        loopAgainInd = TRUE;
                        g_Minigame.barrelBatter_barrelsHit++;
                    }
                }
                if (!loopAgainInd) {
                    break;
                }
                delayToBlowUp += bB_dropConsts[VIDEO_RATE][BB_BLOW_UP_DELAY_INCREMENT];
            }

            if (g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw == 0 && g_Minigame.barrelBatter_barrelsHit >= 2) {
                g_Minigame.barrelBatterChargeMeter += g_Minigame.barrelBatter_barrelsHit - 1;
            }

            bB_awardBarrelPoints();
        }
    }

    g_Minigame.barrelBatter_scoreCalculatedInd = TRUE;
}

// .text:0x0012F424 size:0x200 mapped:0x8076E4B8
void bB_connectingBarrels(int barrelNum, int blowUpDelay, BOOL bombBarrelHitInd) {
    int barrelColour = g_Minigame.barrels[barrelNum].barrelColour;

    if (barrelNum % BB_ROWS != BB_ROWS - 1) {
        int barrelAbove = barrelNum + 1;
        if (g_Minigame.barrels[barrelAbove].barrelState == BB_BARREL_STATE_NEUTRAL &&
            barrelAbove != g_Minigame.bB_bombBarrelID_bOD_hrPitch &&
            (g_Minigame.barrels[barrelAbove].barrelColour == barrelColour || bombBarrelHitInd)) {
            g_Minigame.barrels[barrelAbove].barrelState = BB_BARREL_STATE_READY_TO_BLOW_UP;
            g_Minigame.barrels[barrelAbove].animationCounter = 0;
            g_Minigame.barrels[barrelAbove].delayUntilBlownUp = blowUpDelay;
        }
    }

    if ((s32)barrelNum % BB_ROWS != 0) {
        int barrelBelow = barrelNum - 1;
        if (g_Minigame.barrels[barrelBelow].barrelState == BB_BARREL_STATE_NEUTRAL &&
            barrelBelow != g_Minigame.bB_bombBarrelID_bOD_hrPitch &&
            (g_Minigame.barrels[barrelBelow].barrelColour == barrelColour || bombBarrelHitInd)) {
            g_Minigame.barrels[barrelBelow].barrelState = BB_BARREL_STATE_READY_TO_BLOW_UP;
            g_Minigame.barrels[barrelBelow].animationCounter = 0;
            g_Minigame.barrels[barrelBelow].delayUntilBlownUp = blowUpDelay;
        }
    }

    if (barrelNum / BB_ROWS > 0) {
        int barrelToLeft = barrelNum - BB_ROWS;
        if (g_Minigame.barrels[barrelToLeft].barrelState == BB_BARREL_STATE_NEUTRAL &&
            barrelToLeft != g_Minigame.bB_bombBarrelID_bOD_hrPitch &&
            (g_Minigame.barrels[barrelToLeft].barrelColour == barrelColour || bombBarrelHitInd)) {
            g_Minigame.barrels[barrelToLeft].barrelState = BB_BARREL_STATE_READY_TO_BLOW_UP;
            g_Minigame.barrels[barrelToLeft].animationCounter = 0;
            g_Minigame.barrels[barrelToLeft].delayUntilBlownUp = blowUpDelay;
        }
    }

    if (barrelNum / BB_ROWS < BB_COLUMNS - 1) {
        int barrelToRight = barrelNum + BB_ROWS;
        if (g_Minigame.barrels[barrelToRight].barrelState == BB_BARREL_STATE_NEUTRAL &&
            barrelToRight != g_Minigame.bB_bombBarrelID_bOD_hrPitch &&
            (g_Minigame.barrels[barrelToRight].barrelColour == barrelColour || bombBarrelHitInd)) {
            g_Minigame.barrels[barrelToRight].barrelState = BB_BARREL_STATE_READY_TO_BLOW_UP;
            g_Minigame.barrels[barrelToRight].animationCounter = 0;
            g_Minigame.barrels[barrelToRight].delayUntilBlownUp = blowUpDelay;
        }
    }
}

// .text:0x0012F28C size:0x198 mapped:0x8076E320
void bB_blowUpBarrelWhenReady(int barrelIndex) {
    BB_barrelStruct *barrel = &g_Minigame.barrels[barrelIndex];

    if (barrel->animationCounter >= barrel->delayUntilBlownUp) {
        barrel->barrelState = BB_BARREL_STATE_BLOWN_UP;
        barrel->animationCounter = 0;
        bB_bounceBarrelAbove(barrelIndex);
        rumblePlayer(g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID], 0);
    }
}

// .text:0x0012EFA4 size:0x2E8 mapped:0x8076E038
void bB_updateBarrelBounce(int barrelIndex) {
    BB_barrelStruct *barrel = &g_Minigame.barrels[barrelIndex];

    barrel->currentPos.y += barrel->bounceVelocityY;
    if (barrel->bounceVelocityY > 0.0f && barrelIndex % BB_ROWS == 1) {
        BB_barrelStruct *next = &g_Minigame.barrels[barrelIndex + 1];

        if (next->barrelState != BB_BARREL_STATE_BLOWN_UP && next->bouncingInd == FALSE) {
            bB_bounceBarrelAbove(barrelIndex);
        }
        if (next->currentPos.y - barrel->currentPos.y < bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HEIGHT]) {
            barrel->bounceVelocityY -= bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_GRAVITY];
        }
    }

    barrel->bounceVelocityY -= bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_GRAVITY];
    if (barrel->bounceVelocityY > 0.0f && barrelIndex % BB_ROWS == 2 &&
        barrel->currentPos.y - bB_getBarrel(barrelIndex - 1)->currentPos.y < bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HEIGHT]) {
        barrel->bounceVelocityY += bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_GRAVITY];
    }

    if (barrel->currentPos.y < barrel->bounceFloorY) {
        barrel->currentPos.y = barrel->bounceFloorY;
        barrel->bounceVelocityY = 0.0f;
        barrel->bouncingInd = FALSE;
        if (barrel->barrelState != BB_BARREL_STATE_BLOWN_UP) {
            Vec pos;
            pos.x = barrel->currentPos.x;
            pos.y = barrel->currentPos.y;
            pos.z = barrel->currentPos.z;
            pos.z -= 1.0f;
            pos.y = -barrel->bounceFloorY;
            if (0.0f == barrel->bounceFloorY) {
                spawnColoredDust(&pos, TRUE);
                callSfx(SFX_MINI_BARREL_LAND);
            } else {
                spawnColoredDust(&pos, FALSE);
                callSfx(SFX_MINI_BARREL_LAND_ON_BARREL);
            }
        }
    }
}

// .text:0x0012EE68 size:0x13C mapped:0x8076DEFC
void bB_bounceBarrelAbove(int barrelIndex) {
    int row = barrelIndex % BB_ROWS;
    BB_barrelStruct *barrel = &g_Minigame.barrels[barrelIndex];
    BB_barrelStruct *nextBarrel;

    if (row == BB_ROWS - 1) {
        return;
    }

    nextBarrel = &g_Minigame.barrels[barrelIndex + 1];

    if (nextBarrel->barrelState == BB_BARREL_STATE_BLOWN_UP) {
        return;
    }
    if (nextBarrel->barrelState == BB_BARREL_STATE_READY_TO_BLOW_UP) {
        if (nextBarrel->currentPos.y - barrel->currentPos.y > bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HEIGHT] + 0.3) {
            return;
        }
    }

    nextBarrel->bouncingInd = TRUE;
    nextBarrel->bounceVelocityY = bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_BOUNCE_VELOCITY];

    if ((barrelIndex + 1) % BB_ROWS == 1) {
        nextBarrel->bounceFloorY = barrelBaseCoordinates[barrelIndex].y;
    } else {
        u8 neighbourSettled = FALSE;
        neighbourSettled |= g_Minigame.barrels[barrelIndex - 1].barrelState == BB_BARREL_STATE_NEUTRAL;
        neighbourSettled |= g_Minigame.barrels[barrelIndex].barrelState == BB_BARREL_STATE_NEUTRAL;
        nextBarrel->bounceFloorY = barrelBaseCoordinates[neighbourSettled].y;
    }
}

// .text:0x0012ED80 size:0xE8 mapped:0x8076DE14
E(u8, BOOL) bB_noBarrelsBouncing(void) {
    int i;
    for (i = 1; i < BB_BARREL_COUNT; i += BB_ROWS) {
        if (g_Minigame.barrels[i].bouncingInd) {
            return FALSE;
        }
        if (g_Minigame.barrels[i + 1].bouncingInd) {
            return FALSE;
        }
    }
    return TRUE;
}

// .text:0x0012EB10 size:0x270 mapped:0x8076DBA4
void bB_collapseBlownUpBarrels(void) {
    int column;
    int row;
    int k;
    int index;

    for (column = 0; column < BB_COLUMNS; column++) {
        for (row = 0; row < BB_ROWS - 1; row++) {
            for (;;) {
                index = column * BB_ROWS + row;
                if (g_Minigame.barrels[index].barrelState != BB_BARREL_STATE_BLOWN_UP) {
                    break;
                }
                for (k = row + 1; k < BB_ROWS; k++) {
                    bB_shiftBarrelDown(column * BB_ROWS + k);
                }
            }
        }
    }

    for (column = 0; column < BB_COLUMNS; column++) {
        index = column * BB_ROWS + 2;
        if (g_Minigame.barrels[index].barrelState == BB_BARREL_STATE_BLOWN_UP) {
            g_Minigame.barrels[index].barrelState = BB_BARREL_STATE_EMPTY;
        }
    }
}

// .text:0x0012E8FC size:0x214 mapped:0x8076D990
void bB_chooseBombBarrel_dropNewBarrels(void) {
    BOOL bombBarrelChosen = FALSE;
    int barrelsUntilBomb;
    int i;

    if (g_Minigame.barrelBatterChargeMeter >= bB_dropConsts[VIDEO_RATE][BB_BOMB_BARREL_THRESHOLD]) {
        for (i = 0, barrelsUntilBomb = 0; i < BB_BARREL_COUNT; i++) {
            if (g_Minigame.barrels[i].barrelState == BB_BARREL_STATE_EMPTY) {
                barrelsUntilBomb++;
            }
        }
        barrelsUntilBomb = RandomInt_Sim(barrelsUntilBomb);
        g_Minigame.barrelBatterChargeMeter = 0;
        bombBarrelChosen = TRUE;
    }

    for (i = 0; i < BB_BARREL_COUNT; i++) {
        if (g_Minigame.barrels[i].barrelState == BB_BARREL_STATE_EMPTY) {
            g_Minigame.barrels[i].barrelState = BB_BARREL_STATE_DROPPING;
            g_Minigame.barrels[i].animationCounter = 0;
            g_Minigame.barrels[i].currentPos.x = barrelBaseCoordinates[i].x;
            g_Minigame.barrels[i].currentPos.y = barrelBaseCoordinates[i].y;
            g_Minigame.barrels[i].currentPos.z = barrelBaseCoordinates[i].z;
            g_Minigame.barrels[i].currentPos.y += bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_DROP_HEIGHT];
            g_Minigame.barrels[i].currentPos.y += (i % BB_ROWS) * 10 - (RandomInt_Sim(0x65) * 5) / 100.0;
            g_Minigame.barrels[i].barrelColour = RandomInt_Sim(3);
            if (bombBarrelChosen) {
                if (barrelsUntilBomb == 0) {
                    barrelsUntilBomb = -1;
                    g_Minigame.barrels[i].barrelColour = BB_BARREL_COLOUR_BROWN;
                    g_Minigame.bB_bombBarrelID_bOD_hrPitch = (s16)i;
                } else if (barrelsUntilBomb > 0) {
                    barrelsUntilBomb--;
                }
            }
        }
    }
}

// .text:0x0012E83C size:0xC0 mapped:0x8076D8D0
void bB_awardBarrelPoints(void) {
    int points;

    if (g_Minigame.barrelBatter_barrelsHit <= 1) {
        points = bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_POINTS_PER_BARREL] * g_Minigame.barrelBatter_barrelsHit;
    } else {
        points = g_Minigame.barrelBatter_barrelsHit * ((g_Minigame.barrelBatter_barrelsHit - 1) * bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_POINTS_PER_BARREL]);
    }

    g_Minigame.miniGameCurrentPoints[g_Minigame.rosterID] += points;
    g_Minigame.bB_totalPoints = points;
    if (!g_d_GameSettings.exhibitionMatchInd && g_Minigame.rosterID == scoutState.humanTeam) {
        starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_BARREL_BATTER_BARRELS, points, g_Minigame.barrelBatter_barrelsHit);
    }
}

// .text:0x0012E808 size:0x34 mapped:0x8076D89C
void bB_clearAIInputs(void) {
    memset(&g_Minigame.aiInputs, 0, 0x78);
}

// .text:0x0012E384 size:0x484 mapped:0x8076D418
u8 bB_countConnectedBarrels(BB_SimBarrel *barrels, s8 barrelIndex, u8 colour) {
    u8 count;

    if (colour == barrels[barrelIndex].colour && barrels[barrelIndex].state == BB_BARREL_STATE_NEUTRAL) {
        barrels[barrelIndex].state = BB_BARREL_STATE_EMPTY;
        count = 1;
        if (barrelIndex / BB_ROWS > 0) {
            count += bB_countConnectedBarrels(barrels, barrelIndex - BB_ROWS, colour);
        }
        if (barrelIndex / BB_ROWS < BB_COLUMNS - 1) {
            count += bB_countConnectedBarrels(barrels, barrelIndex + BB_ROWS, colour);
        }
        if (barrelIndex % BB_ROWS > 0) {
            count += bB_countConnectedBarrels(barrels, barrelIndex - 1, colour);
        }
        if (barrelIndex % BB_ROWS < BB_ROWS - 1) {
            count += bB_countConnectedBarrels(barrels, barrelIndex + 1, colour);
        }
        return count;
    }
    return 0;
}

// .text:0x0012E17C size:0x208 mapped:0x8076D210
void bB_scoreEachBarrelChoice(s8 *barrelsCleared, s16 *scores, u8 chainBonusInd) {
    BB_SimBarrel simulated[BB_BARREL_COUNT];
    BB_SimBarrel scratch[BB_BARREL_COUNT];
    s8 j;
    s8 k;
    s8 pass;
    s8 i;
    s8 row;
    s8 column;
    s8 followUpCleared;
    s16 score;
    s16 bestFollowUp;

    i = 0;
    do {
        j = 0;
        do {
            simulated[j].state = g_Minigame.barrels[j].barrelState;
            simulated[j].colour = g_Minigame.barrels[j].barrelColour;
        } while (++j < BB_BARREL_COUNT);
        barrelsCleared[i] = bB_countConnectedBarrels(simulated, i, simulated[i].colour);
        if (barrelsCleared[i] >= 2) {
            scores[i] = (barrelsCleared[i] - 1) * barrelsCleared[i];
        } else {
            scores[i] = barrelsCleared[i];
        }

        if (chainBonusInd) {
            pass = 0;
            do {
                row = 0;
                do {
                    column = 0;
                    do {
                        if (simulated[row + column * BB_ROWS].state != BB_BARREL_STATE_NEUTRAL) {
                            memcpy(&simulated[row + column * BB_ROWS], &simulated[row + 1 + column * BB_ROWS], sizeof(BB_SimBarrel));
                            simulated[row + 1 + column * BB_ROWS].state = BB_BARREL_STATE_EMPTY;
                        }
                    } while (++column < BB_COLUMNS);
                } while (++row < BB_ROWS - 1);
            } while (++pass < 2);

            bestFollowUp = 0;
            j = 0;
            do {
                k = 0;
                do {
                    memcpy(&scratch[k], &simulated[k], sizeof(BB_SimBarrel));
                } while (++k < BB_BARREL_COUNT);
                followUpCleared = (s8)bB_countConnectedBarrels(scratch, j, scratch[j].colour);
                if (followUpCleared >= 2) {
                    score = (followUpCleared - 1) * followUpCleared;
                } else {
                    score = followUpCleared;
                }
                if (score > bestFollowUp) {
                    bestFollowUp = score;
                }
            } while (++j < BB_BARREL_COUNT);
            scores[i] += bestFollowUp;
        }
    } while (++i < BB_BARREL_COUNT);
}

// .text:0x0012E084 size:0xF8 mapped:0x8076D118
int bB_AI_compareCandidates(const void *a, const void *b) {
    const BB_AICandidate *x = a;
    const BB_AICandidate *y = b;
    MiniGameStruct *mg = &g_Minigame;
    s8 distX;
    s8 distY;

    if (x->score != y->score) {
        return y->score - x->score;
    }
    if (x->barrelsCleared != y->barrelsCleared) {
        if (mg->bB_aiPrefersFewestBarrelsInd != 0) {
            return x->barrelsCleared - y->barrelsCleared;
        }
        return y->barrelsCleared - x->barrelsCleared;
    }
    distX = __abs(BB_COLUMNS / 2 - x->barrelIndex / BB_ROWS);
    distY = __abs(BB_COLUMNS / 2 - y->barrelIndex / BB_ROWS);
    if (distX != distY) {
        return distX - distY;
    }
    distX = __abs(BB_ROWS / 2 - x->barrelIndex % BB_ROWS);
    distY = __abs(BB_ROWS / 2 - y->barrelIndex % BB_ROWS);
    return distX - distY;
}

// .text:0x0012DDCC size:0x2B8 mapped:0x8076CE60
void bB_AI_setSwingVariables(void) {
    MiniGameStruct *mg = &g_Minigame;
    u8 aiStrength = mg->playerSlots.aiStrength[mg->rosterID];
    s16 bombBarrel;
    s8 column;
    s8 row;
    u32 prefersFewestBarrels;
    s8 i;
    s8 barrelsCleared[BB_BARREL_COUNT];
    s16 scores[BB_BARREL_COUNT];
    BB_AICandidate candidates[BB_BARREL_COUNT];

    bombBarrel = mg->bB_bombBarrelID_bOD_hrPitch;
    if (bombBarrel >= 0) {
        column = bombBarrel / BB_ROWS;
        row = bombBarrel % BB_ROWS;
    } else {
        if (mg->bB_pitchesRemainingInTurn > 2 && bBAI_canPreferFewestBarrels[aiStrength] != 0) {
            prefersFewestBarrels = RandomInt_Game(100) < bBAI_chanceToPreferFewestBarrels[aiStrength];
        } else {
            prefersFewestBarrels = FALSE;
        }

        if (prefersFewestBarrels) {
            bB_scoreEachBarrelChoice(barrelsCleared, scores, TRUE);
        } else {
            bB_scoreEachBarrelChoice(barrelsCleared, scores, FALSE);
        }

        i = 0;
        do {
            candidates[i].barrelIndex = i;
            candidates[i].barrelsCleared = barrelsCleared[i];
            candidates[i].score = scores[i];
            i++;
        } while (i < BB_BARREL_COUNT);

        if (prefersFewestBarrels) {
            mg->bB_aiPrefersFewestBarrelsInd = TRUE;
        } else {
            mg->bB_aiPrefersFewestBarrelsInd = FALSE;
        }
        insertionSort(bB_AI_compareCandidates, candidates, candidates, sizeof(BB_AICandidate), BB_BARREL_COUNT);

        column = candidates[0].barrelIndex / BB_ROWS;
        row = candidates[0].barrelIndex % BB_ROWS;
    }

    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        column = BB_COLUMNS - 1 - column;
    }

    mg->bB_aiSwingFrame = swingTimingFrames[VIDEO_RATE][0][1] + bBAI_swingFrameOffsetByColumn[column];

    switch (row) {
    case 0:
        mg->bB_aiVertButton = INPUT_BUTTON_UP;
        break;
    case 1:
    default:
        mg->bB_aiVertButton = 0;
        break;
    case 2:
        mg->bB_aiVertButton = INPUT_BUTTON_DOWN;
        break;
    }

    if (RandomInt_Game(100) < bBAI_chanceToMissTimeSwing[aiStrength]) {
        mg->bB_aiSwingFrame += (RandomInt_Game(2) ? 1 : -1) *
                              (RandomInt_Game(bBAI_framesMistimedBy[VIDEO_RATE][aiStrength]) + 1);
    }

    if (RandomInt_Game(100) < bBAI_chanceToOverrideVertAngleToMiddleRow[aiStrength]) {
        mg->bB_aiVertButton = 0;
    }
}

// .text:0x0012DD88 size:0x44 mapped:0x8076CE1C
BOOL bB_areAllBarrelsNeutral(void) {
    u32 i;

    i = 0;
    do {
        if (g_Minigame.barrels[i].barrelState != BB_BARREL_STATE_NEUTRAL) {
            break;
        }
        i++;
    } while (i < BB_BARREL_COUNT);
    return i >= BB_BARREL_COUNT;
}

// .text:0x0012DB80 size:0x208 mapped:0x8076CC14
void bB_AI(void) {
    MiniGameStruct *mg = &g_Minigame;
    s8 i;

    i = 0;
    do {
        g_Minigame.isAIControlled[i] = FALSE;
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);

    i = 0;
    do {
        s8 character = g_Minigame.playerSlots.characterIndex[i];

        if (character >= 0 && character < MINIGAME_PLAYER_COUNT && i == g_Minigame.rosterID && g_Minigame.playerSlots.aiControlledInd[i]) {
            g_Minigame.isAIControlled[character] = 1;
            memset(&g_Minigame.aiInputs[character], 0, sizeof(InputStruct));
            switch (g_Pitcher.pitcherActionState) {
            case PITCHER_ACTION_STATE_IN_AIR:
                if (mg->bB_aiSwingChosenInd != 0) {
                    if (g_Pitcher.framesUntilBallReachesBatterZ <= mg->bB_aiSwingFrame) {
                        switch (mg->bB_aiSwingStage) {
                        case BB_AI_SWING_PRESS_A:
                            g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A;
                            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
                            mg->bB_aiSwingStage++;
                            break;
                        case BB_AI_SWING_PRESS_DIRECTION:
                            g_Minigame.aiInputs[character].newButtonInput |= mg->bB_aiVertButton;
                            g_Minigame.aiInputs[character].buttonInput |= mg->bB_aiVertButton | INPUT_BUTTON_A;
                            mg->bB_aiSwingStage++;
                            break;
                        case BB_AI_SWING_HOLD:
                            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
                            if (g_Batter.framesSinceStartOfSwing > 0) {
                                g_Minigame.aiInputs[character].buttonInput |= mg->bB_aiVertButton;
                            }
                            break;
                        }
                    }
                } else if (bB_areAllBarrelsNeutral()) {
                    bB_AI_setSwingVariables();
                    mg->bB_aiSwingChosenInd = TRUE;
                }
                break;
            }
        }
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
}

// .text:0x0012DB54 size:0x2C mapped:0x8076CBE8
void bB_clearAIControlled(void) {
    s8 i;

    i = 0;
    do {
        g_Minigame.isAIControlled[(int)i] = FALSE;
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
}
