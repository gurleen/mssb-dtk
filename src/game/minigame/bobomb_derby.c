#include "game/minigame/bobomb_derby.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/hud/match_hud_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_bobombDerby
#include "header_rep_data.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/barrel_batter.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/stl.h"
#include "stl/math.h"
#include "game/minigame/toy_field.h"
#include "game/minigame/minigame_effects.h"
#include "main/effects/particle_effects.h"
#include "Dolphin/rand.h"
#include "musyx/musyx.h"
#include "game/sound/m_sound.h"
#include "game/math/game_math.h"
#include "game/match_setup/roster_init.h"
#include "game/match_setup/match_loading.h"
#include "game/ball/ball_physics.h"
#include "game/baserunning/runner.h"
#include "game/batting/batter.h"
#include "game/fielding/fielder.h"
#include "game/pitching/pitcher.h"
#include "game/animation/scene_effects.h"
#include "game/animation/animation_dispatch.h"
#include "main/effects/hand_foot_effects.h"
#include "main/graphics/shadow_blob.h"
#include "main/ui/scene_transition.h"
#include "main/graphics/camera_projection.h"
#include "main/system/video_rate.h"
#include "Dolphin/mtx.h"
#include "game/match_setup/match_main.h"
#include "game/minigame/minigame_framework.h"
#include "game/camera/camera_script.h"
#include "game/match_setup/scene_skip.h"
#include "game/batting/at_bat_results.h"
#include "game/minigame/minigame_tables.h"
#include "game/replay/replay_inputs.h"
#include "game/replay/replay_state.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"

/* MWCC lays .bss out in reverse declaration order: B698 (never referenced) comes
 * first in the section, then the firework toggle at B699, then the block at B69C.
 * Nothing references that block either; docs/splits.md says why it is here. */
static u8 lbl_3_bss_B69C[0x1C];
static u8 bOD_biggerFireworkNextInd;
static u8 lbl_3_bss_B698;

/* Never called. The original unit carries this unreferenced vector in .rodata
 * right after repHeaderData, ahead of the float literal pool; an uncalled
 * inline function's local static reproduces that placement. */
inline const Vec *getLbl_3_rodata_3240(void) {
    static const Vec lbl_3_rodata_3240 = { 0.0f, -45.0f, 160.0f };
    return &lbl_3_rodata_3240;
}


#define BOD_FIREWORK_RUMBLE_COUNT 10
#define BOD_HISTORY_COUNT 10 // length of bODHistory[player]
// Solo pitch selection changes every block of this many pitches: the speed step rises once per block
// in non-challenge mode. Challenge mode changes its selection once, at pitch BOD_PITCHES_PER_BLOCK, and uses
// the first row before that.
#define BOD_PITCHES_PER_BLOCK 5
// Solo non-challenge: a home run can keep the batter in only before this pitch count.
#define BOD_HR_EXTENSION_PITCH_LIMIT 20

#define BOD_LAUNCH_FIREWORKS(pos, count) \
    launchFirework((pos), &getCameraByMode(0)->eye, (count), 1)

static inline BOOL bOD_isCurrentRoster(s8 i) {
    return i == g_Minigame.rosterID;
}

// .text:0x00112BD8 size:0x7C0 mapped:0x80751C6C
void bobOmbDerbySwitcher(void) {
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_LOAD_GAME:
        bOD_LoadGame();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
        bOD_TransitionToMinigameStart();
        break;
    case GAME_STATUS_TRANSITION_TO_MINIGAME_START:
        bOD_StartRound();
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        bOD_PrepareNextBatter();
        break;
    case GAME_STATUS_DEFAULT:
        bOD_PrepareNextPitch();
        break;
    case GAME_STATUS_AT_BAT:
        bOD_AtBat();
        break;
    case GAME_STATUS_LIVE_BALL:
        bOD_LiveBall();
        break;
    case GAME_STATUS_TRANSITION:
        bOD_EndTurn();
        break;
    case GAME_STATUS_MINIGAME_NEW_ROUND:
        bOD_CheckRoundsLeft();
        break;
    case GAME_STATUS_INNING_TRANSITION:
        bOD_RoundIntro();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_POSTGAME:
        bOD_Postgame();
        break;
    }
}

// .text:0x001128EC size:0x2EC mapped:0x80751980
void bOD_AmbientFireworks(void) {
    camera_803c639c_s *cam = getDrawCamera(0);

    if (g_Minigame.bOD_fireworksTimer <= 0) {
        Vec eye = cam->eye;
        Vec pos = cam->target;
        Vec jitter;
        Mtx invView;
        u8 count;

        PSVECSubtract(&pos, &eye, &pos);
        PSVECNormalize(&pos, &pos);
        PSVECScale(&pos, 200.0f, &pos);
        PSVECAdd(&eye, &pos, &pos);

        if (pos.y > 55.0f) {
            pos.y = 55.0f;
        }

        PSMTXInverse(cam->view, invView);

        jitter.x = (f32)((rand() % 10000) - 5000) / 250.0f;
        jitter.y = (f32)((rand() % 1000) - 500) / 100.0f;
        jitter.z = 0.0f;

        PSMTXMultVecSR(invView, &jitter, &jitter);
        PSVECAdd(&pos, &jitter, &pos);

        if (pos.y > -55.0f) {
            pos.y = -10.0f * ((f32)rand() / 32767.0f) + -55.0f;
        }

        if (bOD_biggerFireworkNextInd != 0) {
            count = rand() % 5 + 8;
        } else {
            count = rand() % 4 + 4;
        }

        launchFirework(&pos, &cam->eye, count, 0);
        bOD_biggerFireworkNextInd = !bOD_biggerFireworkNextInd;

        g_Minigame.bOD_fireworksTimer = rand() % 60 + 60;
    } else {
        g_Minigame.bOD_fireworksTimer--;
    }

    setParticleViewMtx(cam->view);
}

// .text:0x001128E8 size:0x4 mapped:0x8075197C
void bOD_UpdateFieldObjects(void) {
    return;
}

// .text:0x00112610 size:0x2D8 mapped:0x807516A4
// g_GameLogic.gameStatusStep in bOD_LoadGame
typedef enum _BOD_LOAD_STEP {
    BOD_LOAD_STEP_SETUP = 0,
} BOD_LOAD_STEP;

void bOD_LoadGame(void) {
    if (g_GameLogic.gameStatusStep == BOD_LOAD_STEP_SETUP) {
        int i;

#if VERSION >= VERSION_JP // the demos don't clear the HUD popups here
        clearHudPopupQueue();
#endif
        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_BOBOMB_DERBY;
        g_Minigame.minigameElapsedFrames = 0;

        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.miniGameCurrentPoints[i] = 0;
            g_Minigame.miniGameLatestPoints[i] = 0;
            g_Minigame.minigamePoints_current_Latest[i][0] = 0;
            g_Minigame.minigamePoints_current_Latest[i][1] = 0;
            g_Minigame.playerSlots.participantSlot[i] = -1;
            g_Minigame.playerSlots.runnerPlayerIndex[i] = -1;
            g_Minigame.playerSlots.playerRunnerIndex[i] = -1;
            g_Minigame.playerSlots.batterInd[i] = TRUE;
            g_Minigame.playerSlots.fielderIndex[i] = -1;
            g_Minigame.bOD_HitPowerOfEachChar[i] = 0;
            g_Minigame.bODCharacterHRStreakTracker[i][0] = 0;
            g_Minigame.bODCharacterHRStreakTracker[i][1] = 0;
        }

        g_Scores.Inning = 0;
        g_Minigame.turnNumberWithinRound = 0;
        g_Minigame.pointsReqToWin_challenge = 0;
        g_Minigame.winLossResult = MINIGAME_RESULT_NONE;
        *(s8*)&g_Minigame.minigamePlayerSelectedOrder = -1;
        g_Minigame.rosterID = -1;
        g_Minigame.minigameElapsedFrames = 0;
        g_Minigame.bOD_KingBombInd = FALSE;
        g_Minigame.bODAngleIndexBasedOnHitPower = 0;
        g_Minigame.bOD_fireworkBurstCount = 0;
        g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw = 0;
        g_Minigame.bB_bombBarrelID_bOD_hrPitch = 0;
        g_Minigame.bOD_fireworksTimer = 30;
        g_Minigame.bODControllerInputAllowedInd = FALSE;

        if (!g_Minigame.multiPlayerInd) {
            g_Scores.inningLimit = 1;
            g_Minigame.bODRoundStartingNumPitches = bOD_challenge_nPitches_Points[g_Minigame.soloMinigameDifficulty][0];
            g_Minigame.pointsReqToWin_challenge = bOD_challenge_nPitches_Points[g_Minigame.soloMinigameDifficulty][1];
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                g_Minigame.playerSlots.aiStrength[i] =
                    minigameAIStrengthTable[g_Minigame.GameMode_MiniGame][g_Minigame.soloMinigameDifficulty];
            }
        } else {
            if (g_Minigame.grandPrixInd) {
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    g_Minigame.playerSlots.aiStrength[i] = minigameAIStrengthTable[MINI_GAME_ID_MARIO_GRAND_PRIX][0];
                }
            }
            g_Scores.inningLimit = bOD_multiInningsAndPitches[g_Minigame.miniGameNumberOfParticipants * 2 - 4];
            g_Minigame.bODRoundStartingNumPitches = bOD_multiInningsAndPitches[g_Minigame.miniGameNumberOfParticipants * 2 - 3];
        }

        if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0) {
            if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0 &&
                g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                g_Minigame.bOD_kingBombTurn = 9;
            } else {
                g_Minigame.bOD_kingBombTurn = RandomInt_Game_Range(4, 9);
            }
            g_Minigame.bOD_kingBombInning = 1;
        } else if (g_Minigame.grandPrixInd != 0) {
            g_Minigame.bOD_kingBombTurn = RandomInt_Game_Range(0, 2);
            g_Minigame.bOD_kingBombInning = RandomInt_Game_Range(2, 3);
        } else {
            g_Minigame.bOD_kingBombTurn = 9;
            g_Minigame.bOD_kingBombInning = 1;
        }

        g_GameLogic.gameStatusStep++;
    } else {
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
    }
}

// .text:0x001125D0 size:0x40 mapped:0x80751664
void bOD_TransitionToMinigameStart(void) {
    sndFXStartEx(MENU_SFX_MINIGAME_START, MENU_FX_VOLUME(6), SOUND_PAN_CENTER, 0);
    SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
}

// .text:0x00112558 size:0x78 mapped:0x807515EC
void bOD_StartRound(void) {
    g_Scores.Inning++;
    g_Minigame.turnNumberWithinRound = 0;

    if (g_Minigame.multiPlayerInd == 0) {
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        return;
    }

    if (g_Scores.Inning == 1) {
        minigames_shufflePlayOrder();
    }
    SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    minigameQueueHudEvent(MINIGAME_HUD_EVENT_NEW_ROUND, 0);
}

// .text:0x00112450 size:0x108 mapped:0x807514E4
// g_GameLogic.gameStatusStep in bOD_PrepareNextBatter (the default case is the first pitch, not a step)
typedef enum _BOD_BATTER_STEP {
    BOD_BATTER_STEP_SETUP = 0, // picks the roster slot and resets the batter and pitcher
    BOD_BATTER_STEP_LOAD_BATTER = 1,
} BOD_BATTER_STEP;

void bOD_PrepareNextBatter(void) {
    switch (g_GameLogic.gameStatusStep) {
    case BOD_BATTER_STEP_SETUP:
        g_Minigame.rosterID = g_Minigame.playerSlots.playOrder[g_Minigame.turnNumberWithinRound];
        g_GameLogic.playersResetPending = TRUE;
        g_Minigame.miniGameTurnCounter = 0;
        g_Minigame.batterTurnOverInd = 0;
        g_Minigame.bOD_HRStreak = 0;
        resetBallValuesBetweenBatters();
        resetPitcherValuesBetweenBatters(0);
        setPitcherStatsToInMemPitcher(-1);
        setBatterContactConstants();
        setInMemBatterConstants(g_Minigame.rosterID);
        highLevelSimulationFlag[2] = 0;
        g_GameLogic.gameStatusStep++;
        break;
    case BOD_BATTER_STEP_LOAD_BATTER:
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

// .text:0x00112230 size:0x220 mapped:0x807512C4
void bOD_PrepareNextPitch(void) {
    s32 i;

    bOD_ResetPlayState();

    g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
    g_Minigame._1AC8 = 0;
    g_Minigame.bOD_hrFireworksLaunchedInd = 0;
    g_Minigame.bODControllerInputAllowedInd = TRUE;
    g_Minigame.bOD_KingBombInd = FALSE;
    g_Minigame.bOD_hitFinishedInd = FALSE;

    for (i = 0; i < BOD_FIREWORK_RUMBLE_COUNT; i++) {
        g_Minigame.bOD_celebrationAnimTimers[i] = 0;
    }

    g_Ball.totalFramesAtPlay = 0;
    g_FieldingLogic.hasProcessedFoulBall = 0;
    g_Pitcher.windupCountdownUntilBallReleased = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_WINDUP];

    if (g_GameLogic.playersResetPending != 0) {
        g_GameLogic.playersJustReset = TRUE;
        g_GameLogic.hudElementLoadingInd = TRUE;
    } else {
        g_GameLogic.playersJustReset = FALSE;
    }
    g_GameLogic.playersResetPending = FALSE;

    if (g_Minigame.miniGameNumberOfParticipants > 1) {
        g_Minigame.barrelBatter_BODPitchSelectionType = bOD_multiPitchSelectionTypes[g_Scores.Inning - 1];
    } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        int speedType = g_Minigame.miniGameTurnCounter / BOD_PITCHES_PER_BLOCK;
        if (speedType > 4) {
            speedType = 4;
        }
        g_Minigame.barrelBatter_BODPitchSelectionType = speedType;
    } else if (g_Minigame.miniGameTurnCounter < BOD_PITCHES_PER_BLOCK) {
        g_Minigame.barrelBatter_BODPitchSelectionType = soloBODPitchSelectionType[g_Minigame.soloMinigameDifficulty * 2];
    } else {
        g_Minigame.barrelBatter_BODPitchSelectionType = soloBODPitchSelectionType[g_Minigame.soloMinigameDifficulty * 2 + 1];
    }

    resetParticleSystem();
    updateAndDrawParticles();
    initParticleSystem();
    stopCrowdReactionSounds();
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_AT_BAT);
}

// .text:0x001121A4 size:0x8C mapped:0x80751238
void bOD_ResetPlayState(void) {
    setInMemBatterConstants(g_Minigame.rosterID);
    setDefaultInMemBall();
    setDefaultInMemPitcher();
    setDefaultInMemBatter();
    running_setDefaultRunners();
    setDefaultInMemFielder();
    memset(&g_Minigame.aiInputs, 0, 0x78);
#if VERSION >= VERSION_JP // the demos don't restart the animations between pitches
    pauseAnimations();
    setAnimEffectsEnabled(1);
#endif

    g_FieldingLogic.playOverCounter = 0;
    g_SimulationControl.holdInd = 0;
    g_SimulationControl.holdFrames = 4;
}

// .text:0x00112128 size:0x7C mapped:0x807511BC
void bOD_EndTurn(void) {
    g_Minigame.turnNumberWithinRound++;

    if (g_Minigame.multiPlayerInd == 0) {
        SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_POSTGAME);
    } else if (g_Minigame.turnNumberWithinRound >= g_Minigame.miniGameNumberOfParticipants) {
        SetGameStatus(GAME_STATUS_MINIGAME_NEW_ROUND);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    }

    g_MatchHudState[MATCH_HUD_BYTE(0xB7)] = 1;
}

// .text:0x001120E0 size:0x48 mapped:0x80751174
void bOD_CheckRoundsLeft(void) {
    if (g_Scores.Inning >= g_Scores.inningLimit) {
        SetGameStatus(GAME_STATUS_TRANSITION_MINIGAME_POSTGAME);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
    }
}

// .text:0x00112070 size:0x70 mapped:0x80751104
void bOD_Postgame(void) {
#if VERSION < VERSION_JP // the later versions play this sound when the last turn ends
    sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
#endif
    minigameCalculateRankings();
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    g_Minigame.bOD_fireworksTimer = rand() % 30 + 15;
    bobOmbFuseSpark_stopAtPitch();
    resetParticleSystem();
    updateAndDrawParticles();
    initParticleSystem();
}

// .text:0x00111F80 size:0xF0 mapped:0x80751014
// g_GameLogic.gameStatusStep in bOD_RoundIntro (the intro before the first batter)
typedef enum _BOD_INTRO_STEP {
    BOD_INTRO_STEP_FADE_IN = 0,
    BOD_INTRO_STEP_WAIT_SKIP = 1, // waits for the intro timer, or a press of START or A
    BOD_INTRO_STEP_FADE_OUT = 2,
    BOD_INTRO_STEP_PREPARE_NEXT_PLAY = 3,
} BOD_INTRO_STEP;

void bOD_RoundIntro(void) {
    switch (g_GameLogic.gameStatusStep) {
    case BOD_INTRO_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.gameStatusStep = BOD_INTRO_STEP_WAIT_SKIP;
        break;
    case BOD_INTRO_STEP_WAIT_SKIP:
        if (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][2] ||
            (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][1] &&
             checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START | INPUT_BUTTON_A))) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            g_GameLogic.gameStatusStep = BOD_INTRO_STEP_FADE_OUT;
        }
        break;
    case BOD_INTRO_STEP_FADE_OUT:
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = BOD_INTRO_STEP_PREPARE_NEXT_PLAY;
        }
        break;
    case BOD_INTRO_STEP_PREPARE_NEXT_PLAY:
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        break;
    }
}

// .text:0x00111C5C size:0x324 mapped:0x80750CF0
void bOD_AtBat(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (checkForPauses() != 0) {
            return;
        }

        atBat_Pitcher();
        bOD_UpdateBatterAIInputs();
        atBat_batter();

        minigameClearAIControlled();

        miniGameFielding();
        running_main();
    }

    bOD_AtBatOutcome();
}

// .text:0x00111AC4 size:0x198 mapped:0x80750B58
void bOD_AtBatOutcome(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT) {
            if (g_Minigame.miniGameTurnCounter >= g_Minigame.bODRoundStartingNumPitches) {
                g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
                g_Minigame.batterTurnOverInd = 1;
            }
            g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] = 0;
            bobOmbFuseSpark_stopAtPitch();
        }
    } else {
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
            g_GameLogic.CountdownUntilFade = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_MISS_COUNTDOWN];
        }
        g_GameLogic.CountdownUntilFade--;

#if VERSION >= VERSION_JP // the demos play this sound a little later, in bOD_Postgame
        if (g_Minigame.batterTurnOverInd != 0 &&
            (g_Minigame.multiPlayerInd == 0 ||
             (g_Minigame.multiPlayerInd != 0 &&
              g_Minigame.turnNumberWithinRound + 1 >= g_Minigame.miniGameNumberOfParticipants &&
              g_Scores.Inning >= g_Scores.inningLimit)) &&
            g_Minigame.winLossResult == MINIGAME_RESULT_NONE && g_GameLogic.CountdownUntilFade == 67) {
            sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
        }
#endif

        if (g_GameLogic.CountdownUntilFade == 7) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }

        if (g_GameLogic.CountdownUntilFade <= 0) {
            bOD_FinishTurn();
        }
    }
}

// .text:0x00111A88 size:0x3C mapped:0x80750B1C
void bOD_FinishTurn(void) {
    g_GameLogic.playersResetPending = TRUE;
    g_GameLogic.playersJustReset = TRUE;
    g_GameLogic.hudHiddenBetweenPlays = TRUE;
    SetGameStatus(GAME_STATUS_TRANSITION);
}

// .text:0x001118B4 size:0x1D4 mapped:0x80750948
void bOD_bB_Pitcher_waitingForPitch(void) {
    BOOL isBarrelBatter;
    int waitFrames;
    u8 pitchTypeReady;

    waitFrames = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_PITCH_WAIT];
    isBarrelBatter = g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER;
    pitchTypeReady = TRUE;

    if (isBarrelBatter) {
        waitFrames = bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_PITCH_WAIT];
    }
    if (!isBarrelBatter) {
        pitchTypeReady = g_Minigame.bOD_pitchTypeReadyInd;
    }

    if (g_Pitcher.currentStateFrameCounter > waitFrames && pitchTypeReady) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            g_Minigame.minigamePitchSpeedAdjustment = bOD_bB_frameConsts[VIDEO_RATE][BB_FRAMES_PITCH_SPEED];
        } else {
            BARREL_BATTER_PITCH_NUM pitchType = g_Minigame.bODPitchType;
            int speedLevel;

            if (pitchType < BARREL_BATTER_PITCH_NUM_KING) {
                if (pitchType < BARREL_BATTER_PITCH_NUM_STAR) {
                    speedLevel = pitchType * 2 + RandomIndexFromWeights(
                        &bOD_pitchSpeedWeights[g_Minigame.barrelBatter_BODPitchSelectionType * 5] + pitchType * 2, 2);
                } else {
                    speedLevel = 4;
                }
                g_Minigame.minigamePitchSpeedAdjustment = minigamePitchSpeeds_base[speedLevel] + rand() % 7 - 3;
            } else if (pitchType == BARREL_BATTER_PITCH_NUM_KING) {
                g_Minigame.bOD_KingBombInd = TRUE;
                speedLevel = RandomIndexFromWeights(&bOD_pitchSpeedWeights[g_Minigame.barrelBatter_BODPitchSelectionType * 5], 5);
                g_Minigame.minigamePitchSpeedAdjustment = minigamePitchSpeeds_base[speedLevel] + rand() % 7 - 3;
            } else {
                g_Pitcher.starPitchInd = TRUE;
                g_Pitcher.starPitchType = 1;
            }
        }

        pitcherAITransitionFromPrePitchToWindup(2);
    }
}

// .text:0x00111738 size:0x17C mapped:0x807507CC
void bOD_LiveBall(void) {
    int i;

    ballPhysics();
    bOD_SetRunnerAngleFromHit();

    if (g_Ball.bODQualifyingHitInd != 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        if (g_Ball.ballDistanceFromHome > bOD_ballConsts.fireworkDistance || g_Minigame.bOD_hrFireworksLaunchedInd != 0) {
            bOD_HomeRunFireworks();
            g_Minigame.bOD_hitFinishedInd = TRUE;
        }
    }

    for (i = 0; i < BOD_FIREWORK_RUMBLE_COUNT; i++) {
        if (g_Minigame.bOD_celebrationAnimTimers[i] != 0) {
            g_Minigame.bOD_celebrationAnimTimers[i]--;
            if (g_Minigame.bOD_celebrationAnimTimers[i] == 0) {
                rumblePlayer(g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID], 0);
            }
        }
    }

    if (g_Ball.deadBallReason == DEAD_BALL_REASON_FOUL_BALL) {
        g_Minigame.bOD_hitFinishedInd = TRUE;
    }

    updateCrowdSounds();
    bOD_LiveBallOutcome();
}

// .text:0x001112B4 size:0x484 mapped:0x80750348
void bOD_LiveBallOutcome(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Ball.framesOnGroundUntilPickedUp != 0) {
            g_GameLogic.CountdownUntilFade = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_GROUND_BALL_COUNTDOWN];
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] = 0;
        } else if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
                g_GameLogic.CountdownUntilFade = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_DEAD_BALL_COUNTDOWN];
                g_Minigame.bOD_HRStreak++;
                bOD_ScoreHomeRun();
            } else {
                g_GameLogic.CountdownUntilFade = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_DEAD_BALL_COUNTDOWN];
                g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] = 0;
            }
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
        }
    } else {
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;

            if (g_Minigame.multiPlayerInd == 0 &&
                g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD &&
                g_Minigame.miniGameCurrentPoints[g_Minigame.rosterID] >= g_Minigame.pointsReqToWin_challenge) {
                g_Minigame.batterTurnOverInd = 1;
                g_Minigame.winLossResult = MINIGAME_RESULT_WIN;
                g_Minigame.challenge_minigame_haven_tWonYetIndicator = 0;
                minigameQueueHudEvent(MINIGAME_HUD_EVENT_GOAL_REACHED, bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_GOAL_BANNER_DELAY]);
            } else if (g_Minigame.miniGameTurnCounter >= g_Minigame.bODRoundStartingNumPitches) {
                if (g_Minigame.multiPlayerInd == 0 &&
                    g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE &&
                    g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN &&
                    g_Minigame.miniGameTurnCounter < BOD_HR_EXTENSION_PITCH_LIMIT) {
                    if (g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] < g_Minigame.miniGameTurnCounter) {
                        g_Minigame.batterTurnOverInd = 1;
                    }
                } else {
                    g_Minigame.batterTurnOverInd = 1;
                }
            }
        }

        if (g_Minigame.bODControllerInputAllowedInd != 0 && g_Minigame.hudEventBannerActiveInd == 0) {
            g_GameLogic.CountdownUntilFade--;

#if VERSION >= VERSION_JP // the demos play this sound a little later, in bOD_Postgame
            if (g_Minigame.batterTurnOverInd != 0 &&
                (g_Minigame.multiPlayerInd == 0 ||
                 (g_Minigame.multiPlayerInd != 0 &&
                  g_Minigame.turnNumberWithinRound + 1 >= g_Minigame.miniGameNumberOfParticipants &&
                  g_Scores.Inning >= g_Scores.inningLimit)) &&
                g_Minigame.winLossResult == MINIGAME_RESULT_NONE && g_GameLogic.CountdownUntilFade == 67) {
                sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
            }
#endif

            if (g_GameLogic.CountdownUntilFade == 7) {
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }

            if (g_GameLogic.CountdownUntilFade <= 0) {
                bOD_FinishPitch();
            }
        }
    }
}

// .text:0x00111250 size:0x64 mapped:0x807502E4
void bOD_FinishPitch(void) {
    g_GameLogic.playersResetPending = TRUE;
    g_GameLogic.playersJustReset = TRUE;
    g_GameLogic.hudHiddenBetweenPlays = TRUE;
    setShadowMapSuppressed(0);

    if (g_Minigame.batterTurnOverInd == 1) {
        SetGameStatus(GAME_STATUS_TRANSITION);
    } else {
        SetGameStatus(GAME_STATUS_DEFAULT);
    }
}

// .text:0x001111D0 size:0x80 mapped:0x80750264
void bOD_SetRunnerAngleFromHit(void) {
    InMemRunnerType *runner = &g_Runners[0];
    s32 angle;

    if (g_BatterAnimState.reaction == BATTER_REACTION_WATCHING) {
        angle = g_Ball.Hit_HorizontalAngle;

        if (angle < ANGLE4K(45)) {
            angle = ANGLE4K(45);
        }
        if (angle > ANGLE4K(135)) {
            angle = ANGLE4K(135);
        }

        runner->runningAngle = -shortAngleToRad(angle) - 1.5707964f;
    }
}

// .text:0x00111038 size:0x198 mapped:0x807500CC
void bOD_ScoreHomeRun(void) {
    s16 hitPower = g_Ball.Hit_HorizontalPower;
    u8 streak;
    f32 points;

    g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0]++;

    if (g_Minigame.bOD_HitPowerOfEachChar[g_Minigame.rosterID] < hitPower) {
        g_Minigame.bOD_HitPowerOfEachChar[g_Minigame.rosterID] = hitPower;
    }

    points = (f32)hitPower;

    streak = g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0];
    if (streak > 1) {
        points += (f32)(bOD_scoreConsts[BOD_SCORE_STREAK_BONUS] * streak);
    }

    if (g_Minigame.bOD_KingBombInd != 0) {
        points += (f32)bOD_scoreConsts[BOD_SCORE_KING_BOMB_BONUS];
    }

    g_Minigame.miniGameLatestPoints[g_Minigame.rosterID] = (s16)points;
    g_Minigame.miniGameCurrentPoints[g_Minigame.rosterID] += (s16)points;

    if (!g_d_GameSettings.exhibitionMatchInd && g_Minigame.rosterID == scoutState.humanTeam) {
        starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_BOBOMB_DERBY_HIT, (int)points, g_Minigame.bOD_KingBombInd);
    }
}

// .text:0x00110AD4 size:0x564 mapped:0x8074FB68
void bOD_HomeRunFireworks(void) {
    Vec pos;

    if (g_Minigame.bOD_hrFireworksLaunchedInd == 0) {
        int i;

        for (i = BOD_HISTORY_COUNT - 1; i > 0; i--) {
            g_Minigame.bODHistory[g_Minigame.rosterID][i] = g_Minigame.bODHistory[g_Minigame.rosterID][i - 1];
        }
        g_Minigame.bODHistory[g_Minigame.rosterID][0] = g_Minigame.bODAngleIndexBasedOnHitPower;

        pos.x = g_Ball.ballPosition.x;
        pos.y = -g_Ball.ballPosition.y;
        pos.z = g_Ball.ballPosition.z;
        g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw = calculateAngleFromCoordinates(pos.x, pos.z);
        g_Minigame.bB_bombBarrelID_bOD_hrPitch = calculateAngleFromCoordinates(g_Ball.ballDistanceFromHome, -pos.y);

        if (g_Pitcher.starPitchInd != 0) {
            BOD_LAUNCH_FIREWORKS(&pos, RandomInt_Game_Range(0, 3));
        } else if (g_Minigame.bOD_KingBombInd != 0) {
            BOD_LAUNCH_FIREWORKS(&pos, 13);
        } else {
            BOD_LAUNCH_FIREWORKS(&pos, RandomInt_Game_Range(8, 12));
        }

        g_Minigame.bOD_hrHudEvent = TRUE;
        g_Minigame.bOD_hrFireworksLaunchedInd = TRUE;
        g_Minigame.bOD_fireworkBurstCount = 1;
        g_Minigame.bOD_fireworksTimer = RandomInt_Game_Range(bOD_fireworkTimerRanges[VIDEO_RATE][0], bOD_fireworkTimerRanges[VIDEO_RATE][1]);

        if (g_Pitcher.starPitchInd != 0) {
            g_Minigame.bODControllerInputAllowedInd = FALSE;
        } else if (g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] <= 1 || g_Minigame.bOD_KingBombInd != 0) {
            g_Minigame.bODControllerInputAllowedInd = TRUE;
            g_Minigame._1DF8[0] = 1;
        } else {
            g_Minigame.bODControllerInputAllowedInd = FALSE;
        }

        bobOmbFuseSpark_stopAtPitch();

        for (i = 0; i < BOD_FIREWORK_RUMBLE_COUNT; i++) {
            if (g_Minigame.bOD_celebrationAnimTimers[i] == 0) {
                g_Minigame.bOD_celebrationAnimTimers[i] = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_FIREWORK_RUMBLE_DELAY];
                return;
            }
        }
    } else if (g_Minigame.bODControllerInputAllowedInd == 0) {
        g_Minigame.bOD_fireworksTimer--;

        if (g_Minigame.bOD_fireworksTimer <= 0) {
            int yawAngle = rand() % bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_FIREWORK_YAW_SPREAD];
            int pitchAngle;
            f32 px;
            int i;

            if (rand() & 1) {
                yawAngle = -yawAngle;
            }
            yawAngle += g_Minigame.bB_bombBarrelHitInd_bOD_hrYaw;

            pitchAngle = rand() % bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_FIREWORK_PITCH_SPREAD];
            if (rand() & 1) {
                pitchAngle = -pitchAngle;
            }
            pitchAngle += g_Minigame.bB_bombBarrelID_bOD_hrPitch;

            getComponentsFromSAng(yawAngle, &pos.x, &pos.z);
            getComponentsFromSAng(pitchAngle, &px, &pos.y);
            pos.x *= bOD_ballConsts.fireworkDistance;
            pos.z *= bOD_ballConsts.fireworkDistance;
            pos.y /= px;
            pos.y *= -bOD_ballConsts.fireworkDistance;

            if (g_Pitcher.starPitchInd != 0) {
                BOD_LAUNCH_FIREWORKS(&pos, RandomInt_Game_Range(0, 3));
            } else if (g_Minigame.bOD_fireworkBurstCount & 1) {
                BOD_LAUNCH_FIREWORKS(&pos, RandomInt_Game_Range(4, 7));
            } else {
                BOD_LAUNCH_FIREWORKS(&pos, RandomInt_Game_Range(8, 12));
            }

            g_Minigame.bOD_fireworksTimer = RandomInt_Game_Range(bOD_fireworkTimerRanges[VIDEO_RATE][2], bOD_fireworkTimerRanges[VIDEO_RATE][3]);
            g_Minigame.bOD_fireworkBurstCount++;

            if (g_Pitcher.starPitchInd != 0) {
                if (g_Minigame.bOD_fireworkBurstCount >= 10) {
                    g_Minigame.bODControllerInputAllowedInd = TRUE;
                    g_Minigame._1DF8[0] = 1;
                }
            } else if (g_Minigame.bOD_fireworkBurstCount >= g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] ||
                       g_Minigame.bOD_fireworkBurstCount >= bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_MAX_FIREWORK_BURSTS]) {
                g_Minigame.bODControllerInputAllowedInd = TRUE;
                g_Minigame._1DF8[0] = 1;
            }

            for (i = 0; i < BOD_FIREWORK_RUMBLE_COUNT; i++) {
                if (g_Minigame.bOD_celebrationAnimTimers[i] == 0) {
                    g_Minigame.bOD_celebrationAnimTimers[i] = bOD_frameConsts[VIDEO_RATE][BOD_FRAMES_FIREWORK_RUMBLE_DELAY];
                    return;
                }
            }
        }
    }
}

// .text:0x00110A38 size:0x9C mapped:0x8074FACC
s32 bOD_EstimatePitchFrames(void) {
    if (g_Pitcher.starPitchInd != 0) {
        switch (g_Pitcher.starPitchType) {
        case 1:
            return 20;
        default:
            return 20;
        }
    }

    return (s32)(35.0f + -0.18867925f * ((f32)g_Minigame.minigamePitchSpeedAdjustment - 138.0f));
}

// .text:0x00110A04 size:0x34 mapped:0x8074FA98
void bOD_ClearInputs(void) {
    memset(&g_Minigame.aiInputs, 0, 0x78);
}

/// Choices of the batter AI: the charge stage it aims for, and the timing bucket. Both pick from three weights.
#define BOD_AI_CHOICE_COUNT 3
typedef enum _BOD_AI_CHARGE_CHOICE {
    BOD_AI_CHARGE_BEFORE_FULL,
    BOD_AI_CHARGE_FULL,
    BOD_AI_CHARGE_RUNNING_DOWN,
} BOD_AI_CHARGE_CHOICE;

// .text:0x00110634 size:0x3D0 mapped:0x8074F6C8
void bOD_BatterAI(void) {
    MiniGameStruct *mg = &g_Minigame;
    int aiStrength = mg->playerSlots.aiStrength[mg->rosterID];
    int chargeWeights[BOD_AI_CHOICE_COUNT];
    int timingWeights[BOD_AI_CHOICE_COUNT];
    s8 i;
    s16 chargeFrame;
    int timing;

    i = 0;
    do {
        chargeWeights[i] = bOD_aiBaseWeights[aiStrength][i];
        chargeWeights[i] += g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] * bOD_aiChargeWeightsPerStreak[aiStrength][i];
        if (g_Minigame.bOD_randomPitchInd != 0) {
            chargeWeights[i] += bOD_aiChargeWeightsRandomPitch[aiStrength][i];
        } else if (g_Minigame.bOD_KingBombInd != 0) {
            chargeWeights[i] += bOD_aiChargeWeightsKingBomb[aiStrength][i];
        }
        if (chargeWeights[i] < 0) {
            chargeWeights[i] = 0;
        }
        i++;
    } while (i < BOD_AI_CHOICE_COUNT);

    i = 0;
    do {
        timingWeights[i] = bOD_aiBaseWeights[aiStrength][i];
        timingWeights[i] += g_Minigame.bODCharacterHRStreakTracker[g_Minigame.rosterID][0] * bOD_aiTimingWeightsPerStreak[aiStrength][i];
        if (g_Minigame.bOD_randomPitchInd != 0) {
            timingWeights[i] += bOD_aiTimingWeightsRandomPitch[aiStrength][i];
        } else if (g_Minigame.bOD_KingBombInd != 0) {
            timingWeights[i] += bOD_aiTimingWeightsKingBomb[aiStrength][i];
        }
        if (timingWeights[i] < 0) {
            timingWeights[i] = 0;
        }
        i++;
    } while (i < BOD_AI_CHOICE_COUNT);

    chargeFrame = g_hitShorts[VIDEO_RATE].framesUntilChargeIsEnabled;
    switch (RandomIndexFromIntWeights(chargeWeights, BOD_AI_CHOICE_COUNT)) {
    case BOD_AI_CHARGE_BEFORE_FULL:
    default:
        chargeFrame += RandomInt_Game_Range(3, g_Batter.frameFullyCharged - 3);
        break;
    case BOD_AI_CHARGE_FULL:
        chargeFrame = RandomInt_Game_Range(3, g_Batter.frameChargeDownBegins - g_Batter.frameFullyCharged - 3) + g_Batter.frameFullyCharged + chargeFrame;
        break;
    case BOD_AI_CHARGE_RUNNING_DOWN:
        chargeFrame = RandomInt_Game_Range(3, g_hitShorts[VIDEO_RATE].frameChargeDownEnds) + g_Batter.frameChargeDownBegins + chargeFrame;
        break;
    }

    timing = RandomIndexFromIntWeights(timingWeights, BOD_AI_CHOICE_COUNT);
    mg->bOD_aiReleaseLeadFrames = swingTimingFrames[VIDEO_RATE][1][timing] +
        RandomInt_Game_Range(bOD_aiTimingOffsetRanges[VIDEO_RATE][aiStrength][timing * 2],
                             bOD_aiTimingOffsetRanges[VIDEO_RATE][aiStrength][timing * 2 + 1]);

    mg->bOD_aiChargeStartFrame = chargeFrame - (bOD_EstimatePitchFrames() - mg->bOD_aiReleaseLeadFrames);
    if (mg->bOD_aiChargeStartFrame < g_hitShorts[VIDEO_RATE].framesUntilChargeIsEnabled + 1) {
        mg->bOD_aiChargeStartFrame = g_hitShorts[VIDEO_RATE].framesUntilChargeIsEnabled + 1;
    }
}

// .text:0x001104D4 size:0x160
void bOD_UpdateBatterAIInputs(void) {
    MiniGameStruct* mg = &g_Minigame;
    s8 i;

    i = 0;
    do {
        g_Minigame.isAIControlled[i] = FALSE;
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);

    i = 0;
    do {
        s8 slot = g_Minigame.playerSlots.characterIndex[i];

        if (slot >= 0 && slot < MINIGAME_PLAYER_COUNT && bOD_isCurrentRoster(i) &&
            g_Minigame.playerSlots.aiControlledInd[i] != 0) {
            g_Minigame.isAIControlled[slot] = TRUE;
            memset(&g_Minigame.aiInputs[slot], 0, sizeof(InputStruct));

            switch (g_Pitcher.pitcherActionState) {
            case PITCHER_ACTION_STATE_WINDUP:
                if (mg->bOD_aiDecidedInd == 0) {
                    bOD_BatterAI();
                    mg->bOD_aiDecidedInd = TRUE;
                }
                if (g_Pitcher.windupCountdownUntilBallReleased <= mg->bOD_aiChargeStartFrame) {
                    g_Minigame.aiInputs[slot].buttonInput |= INPUT_BUTTON_A;
                }
                break;
            case PITCHER_ACTION_STATE_IN_AIR:
                if (g_Ball.pitchHangtimeCounter < g_Pitcher.frameWhenUnhittable - mg->bOD_aiReleaseLeadFrames) {
                    g_Minigame.aiInputs[slot].buttonInput |= INPUT_BUTTON_A;
                }
                break;
            }
        }
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
}

// .text:0x001104A8 size:0x2C
void minigameClearAIControlled(void) {
    s8 i;

    i = 0;
    do {
        g_Minigame.isAIControlled[i] = FALSE;
        i++;
    } while (i < MINIGAME_PLAYER_COUNT);
}
