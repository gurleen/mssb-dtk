#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_chainChompSprint
#include "game/minigame/chain_chomp_sprint.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "header_rep_data.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/scene_skip.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_powerup.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/graphics/camera_projection.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/math/game_math.h"
#include "game/sound/m_sound.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_loading.h"
#include "game/match_setup/roster_init.h"
#include "game/baserunning/runner.h"
#include "game/ball/ball_physics.h"
#include "game/batting/at_bat_results.h"
#include "game/minigame/kinoko.h"
#include "game/stadium/sta_c2.h"
#include "game/stadium/stadium_framework.h"
#include "main/effects/dust.h"
#include "main/ui/scene_transition.h"
#include "main/effects/particle_effects.h"
#include "main/system/sub.h"
#include "main/system/video_rate.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "stl/math.h"
#include "musyx/musyx.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/toy_field.h"
#include "game/minigame/minigame_hud.h"
#include "game/minigame/minigame_tables.h"
#include "game/minigame/minigame_effects.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"

// One chomp cycle is 120 frames. The AI looks at frame 48 (stop press) and frame 96 (stop roll) of a cycle.
#define CCS_CYCLE_FRAMES 120
#define CCS_CYCLE_STOP_PRESS_FRAME 48
#define CCS_CYCLE_STOP_ROLL_FRAME 96

typedef struct {
    f32 dist;
    u8 direction;
    s8 pos;
} CCSAITarget;


#define CCS_PLAYER_COUNT ((int)ARRAY_SIZE(g_Minigame.ccsAI))
#define CCS_SEGMENT_COUNT ((int)ARRAY_SIZE(g_Minigame.ccs.segmentItems))
#define CCS_ITEM_COUNT ((int)ARRAY_SIZE(g_Minigame.ccs.itemState))
#define CCS_ITEM_COIN_COUNT 15
#define CCS_DROPPED_COIN_COUNT 20

// itemState: 0 and 1 are the item slot itself. 2 to 4 are the item kinds, which match CCS_AI_TARGET_* (2 coin, 3 gem row, 4 special item).
typedef enum _CCS_ITEM_STATE {
    CCS_ITEM_STATE_EMPTY = 0,
    CCS_ITEM_STATE_RESPAWN = 1, // counting down itemTimer before the slot respawns
    CCS_ITEM_STATE_COIN = 2,
    CCS_ITEM_STATE_GEM_ROW = 3,
    CCS_ITEM_STATE_SPECIAL = 4,
} CCS_ITEM_STATE;

// The type argument of ccs_startCameraShake.
typedef enum _CCS_CAMERA_SHAKE {
    CCS_CAMERA_SHAKE_CHOMP_LAND = 0, // the chomp lands after a jump
    CCS_CAMERA_SHAKE_CHOMP_BITE = 1, // the chomp bites a runner
} CCS_CAMERA_SHAKE;

s32 lbl_3_data_265F0 = -1;

/* lbl_3_bss_B79C and lbl_3_bss_B790 are never referenced, but present in the original .bss layout */
static u8 lbl_3_bss_B79C[0x24];
static s32 ccs_cameraShakeFrames;
static f32 ccs_cameraShakeMagnitude;
static u8 lbl_3_bss_B791;
static u8 lbl_3_bss_B790;

static inline f32 ccsBasePathGap(f32 a, f32 b) {
    f32 d = a - b;
    if (d < 0.0f) {
        d += 4.0f;
    }
    if (d > 2.0f) {
        d = 4.0f - d;
    }
    return d;
}

// .text:0x00141A30 size:0x214 mapped:0x80780AC4
void chainChompSprintSwitcher(void) {
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_LOAD_GAME:
        ccs_loadGame();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
        ccs_introTransition();
        break;
    case GAME_STATUS_DEFAULT:
        ccs_startGame();
        break;
    case GAME_STATUS_LIVE_BALL:
        ccs_liveBall();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_POSTGAME:
        chainChompSprintEndGame();
        break;
    }
}

// .text:0x00141A2C size:0x4 mapped:0x80780AC0
void ccs_EmptyHook(void) {
}

// .text:0x001414AC size:0x580 mapped:0x80780540
// g_GameLogic.gameStatusStep in ccs_loadGame
typedef enum _CCS_LOAD_STEP {
    CCS_LOAD_STEP_SETUP = 0,
} CCS_LOAD_STEP;

void ccs_loadGame(void) {
    int order[CCS_PLAYER_COUNT];
    int runnerIdx;
    s32 i;

    if (g_GameLogic.gameStatusStep == CCS_LOAD_STEP_SETUP) {
#if VERSION >= VERSION_JP // the demos don't clear the HUD popups here
        clearHudPopupQueue();
#endif
        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT;
        g_Minigame.minigameElapsedFrames = 0;
        g_Minigame.ccs_timePhase = CCS_TIME_PHASE_EARLY;
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
        g_Minigame.winLossResult = MINIGAME_RESULT_NONE;
        for (i = 0; i < CCS_PLAYER_COUNT; i++) {
            g_Minigame.miniGameCurrentPoints[i] = 0;
            g_Minigame.miniGameLatestPoints[i] = 0;
            g_Minigame.minigamePoints_current_Latest[i][0] = 0;
            g_Minigame.minigamePoints_current_Latest[i][1] = 0;
            g_Minigame.playerSlots.participantSlot[i] = -1;
            g_Minigame.playerSlots.fielderIndex[i] = -1;
            g_Minigame.playerSlots.runnerPlayerIndex[i] = -1;
            g_Minigame.playerSlots.playerRunnerIndex[i] = -1;
            g_Minigame.playerSlots.batterInd[i] = 1;
        }
        g_Minigame.pointsReqToWin_challenge = 0;
        *(s8*)&g_Minigame.minigamePlayerSelectedOrder = -1;
        g_Minigame.rosterID = -1;
        if (!g_Minigame.multiPlayerInd) {
            u8 strength;
            g_Minigame.minigameFramesRemaining = ccs_timeLimitSeconds[g_Minigame.soloMinigameDifficulty] * MINIGAME_FRAMES_PER_SECOND;
            strength = minigameAIStrengthTable[g_Minigame.GameMode_MiniGame][g_Minigame.soloMinigameDifficulty];
            for (i = 0; i < CCS_PLAYER_COUNT; i++) {
                g_Minigame.playerSlots.aiStrength[i] = strength;
            }
        } else {
            if (g_Minigame.grandPrixInd) {
                u8 strength = minigameAIStrengthTable[MINI_GAME_ID_MARIO_GRAND_PRIX][0];
                for (i = 0; i < CCS_PLAYER_COUNT; i++) {
                    g_Minigame.playerSlots.aiStrength[i] = strength;
                }
            }
            g_Minigame.minigameFramesRemaining = ccs_timeLimitSeconds[MINIGAME_TABLE_ROW_MULTIPLAYER] * MINIGAME_FRAMES_PER_SECOND;
        }
        running_setDefaultRunners();
        runnerIdx = 0;
        for (i = 0; i < CCS_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                g_Minigame.playerSlots.runnerPlayerIndex[runnerIdx] = i;
                g_Minigame.playerSlots.playerRunnerIndex[i] = runnerIdx;
                g_Minigame.ccs.runFrames[runnerIdx] = 0;
                g_Minigame.miniGameCurrentPoints[runnerIdx] = 0;
                g_Minigame.ccs.runnerChompHitState[i] = 0;
                g_Runners[runnerIdx].miniGamePlayerNum = i;
                order[i] = runnerIdx;
                initializeInMemRunner(i, runnerIdx);
                g_Runners[runnerIdx].runnerStatus = RUNNER_STATUS_ON_FIELD;
                if (!g_Minigame.playerSlots.aiControlledInd[i]) {
                    g_Runners[runnerIdx].unused_batterHandednessForCCS = 0;
                } else {
                    g_Runners[runnerIdx].unused_batterHandednessForCCS = 1;
                }
                g_Runners[runnerIdx].leadOffStatus = LEADOFF_STATUS_NONE;
                runnerIdx++;
            }
        }
        if (g_Minigame.multiPlayerInd) {
            shuffleIntArray(order, g_Minigame.miniGameNumberOfParticipants, FALSE);
            for (i = 0; i < CCS_PLAYER_COUNT; i++) {
                if (g_Minigame.playerSlots.runnerPlayerIndex[i] >= 0) {
                    running_placeRunnerOnBase(i, ccs_runnerStartBases[4][order[i]]);
                }
            }
        } else {
            for (i = 0; i < CCS_PLAYER_COUNT; i++) {
                if (g_Minigame.playerSlots.runnerPlayerIndex[i] >= 0) {
                    running_placeRunnerOnBase(i, ccs_runnerStartBases[g_Minigame.soloMinigameDifficulty][i]);
                }
            }
        }
        resetParticleSystem();
        updateAndDrawParticles();
        initParticleSystem();
        g_Minigame.ccs.chompYaw = 0;
        g_Minigame.ccs.chompState = CCS_CHOMP_STATE_WAIT;
        g_Minigame.ccs.chompPos.x = ccs_chompStartPos.x;
        g_Minigame.ccs.chompPos.y = ccs_chompStartPos.y;
        g_Minigame.ccs.chompPos.z = ccs_chompStartPos.z;
        g_Minigame.ccs.chompVelocity.x = 0.0f;
        g_Minigame.ccs.chompVelocity.y = 0.0f;
        g_Minigame.ccs.chompVelocity.z = 0.0f;
        g_Minigame.ccs.chompStateTimer = 0;
        g_Minigame.ccs.chompYaw = 0xE00;
        ccs_resetPalaceObjects();
        g_Ball.ballPosition.z = 0.0f;
        g_Ball.ballPosition.y = 0.0f;
        g_Ball.ballPosition.x = 0.0f;
        lbl_3_bss_B791 = 0;
        lbl_3_data_265F0 = -1;
        for (i = 0; i < (int)ARRAY_SIZE(g_Minigame.coinState); i++) {
            g_Minigame.coinState[i] = 0;
            g_Minigame.coinFrameCounter[i] = 0;
        }
        for (i = 0; i < CCS_ITEM_COUNT; i++) {
            g_Minigame.ccs.itemState[i] = CCS_ITEM_STATE_EMPTY;
            g_Minigame.ccs.itemTimer[i] = 0;
        }
        for (i = 0; i < CCS_SEGMENT_COUNT; i++) {
            g_Minigame.ccs.segmentItems[i][0] = -1;
            g_Minigame.ccs.segmentItems[i][1] = -1;
        }
        g_Minigame.ccs.specialItemCount = 0;
        g_Minigame.ccsSpecialItemFrames[0] =
            RandomInt_Game_Range(ccs_timingConsts[VIDEO_RATE].specialItem0MinSeconds, ccs_timingConsts[VIDEO_RATE].specialItem0MaxSeconds) * MINIGAME_FRAMES_PER_SECOND;
        g_Minigame.ccsSpecialItemFrames[1] =
            RandomInt_Game_Range(ccs_timingConsts[VIDEO_RATE].specialItem1MinSeconds, ccs_timingConsts[VIDEO_RATE].specialItem1MaxSeconds) * MINIGAME_FRAMES_PER_SECOND;
        setDefaultInMemBall();
        g_Minigame.powerup.timer = ccs_powerupTimers[VIDEO_RATE][0];
        g_Minigame.powerup.activeInd = FALSE;
        g_Minigame.playerIDWithPowerup[0] = -1;
        kinoko_initPulseTextures();
        g_GameLogic.gameStatusStep++;
    } else {
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
    }
}

// .text:0x001413E4 size:0xC8 mapped:0x80780478
// g_GameLogic.gameStatusStep in ccs_introTransition (the intro before the first pitch)
typedef enum _CCS_INTRO_STEP {
    CCS_INTRO_STEP_START = 0, // queues the start HUD event and fades in
    CCS_INTRO_STEP_WAIT = 1,
    CCS_INTRO_STEP_DONE = 2, // starts the game
} CCS_INTRO_STEP;

void ccs_introTransition(void) {
    ccs_running_main();
    switch (g_GameLogic.gameStatusStep) {
    case CCS_INTRO_STEP_START:
        minigameQueueHudEvent(MINIGAME_HUD_EVENT_START, minigameIntroFrames[VIDEO_RATE][0]);
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = CCS_INTRO_STEP_WAIT;
        break;
    case CCS_INTRO_STEP_WAIT:
        if (g_GameLogic.framesInGameStatus_copy > minigameIntroFrames[VIDEO_RATE][0] + minigameIntroFrames[VIDEO_RATE][1]) {
            g_GameLogic.gameStatusStep = CCS_INTRO_STEP_DONE;
        }
        break;
    case CCS_INTRO_STEP_DONE:
        SetGameStatus(GAME_STATUS_DEFAULT);
        break;
    }
}

// .text:0x001412BC size:0x128 mapped:0x80780350
void ccs_startGame(void) {
    ccsAI_init();
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_LIVE_BALL);
}

// .text:0x001410F0 size:0x1CC mapped:0x80780184
void chainChompSprintEndGame(void) {
    u32 k;

    minigameCalculateRankings();
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    g_Minigame.ccs.chompYaw = 0;
    g_Minigame.ccs.chompState = CCS_CHOMP_STATE_WAIT;
    g_Minigame.ccs.chompPos.x = ccs_chompStartPos.x;
    g_Minigame.ccs.chompPos.y = ccs_chompStartPos.y;
    g_Minigame.ccs.chompPos.z = ccs_chompStartPos.z;
    g_Minigame.ccs.chompVelocity.x = 0.0f;
    g_Minigame.ccs.chompVelocity.y = 0.0f;
    g_Minigame.ccs.chompVelocity.z = 0.0f;
    g_Minigame.ccs.chompStateTimer = 0;
    g_Minigame.ccs.chompYaw = 0xE00;
#if VERSION < VERSION_JP // the demos start the dust effect again when the game ends
    chainChomp_spawnTrailEffect(g_Minigame.ccs.chompWaitFrames);
#endif
    for (k = 0; k < ARRAY_SIZE(g_Minigame.coinState); k++) {
        g_Minigame.coinState[k] = 0;
        g_Minigame.coinFrameCounter[k] = 0;
    }
    for (k = 0; k < ARRAY_SIZE(g_Minigame.ccs.itemState); k++) {
        g_Minigame.ccs.itemState[k] = CCS_ITEM_STATE_EMPTY;
        g_Minigame.ccs.itemTimer[k] = 0;
    }
    for (k = 0; k < ARRAY_SIZE(g_Minigame.ccs.segmentItems); k++) {
        g_Minigame.ccs.segmentItems[k][0] = -1;
        g_Minigame.ccs.segmentItems[k][1] = -1;
    }
    g_Minigame.ccs.specialItemCount = 0;
    g_Minigame.powerup.activeInd = FALSE;
    clearAllActorTevCallbacks();
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
}

// .text:0x00140CE0 size:0x410 mapped:0x8077FD74
void ccs_liveBall(void) {
    if (checkForPauses()) {
        return;
    }
    if (lbl_3_bss_B791) {
        lbl_3_bss_B791 = 0;
    }
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (++g_Minigame.minigameElapsedFrames >= 3600) {
            g_Minigame.ccs_timePhase = CCS_TIME_PHASE_LATE;
        } else if (g_Minigame.minigameElapsedFrames >= 1800) {
            g_Minigame.ccs_timePhase = CCS_TIME_PHASE_MIDDLE;
        }
    }
    if (g_Minigame.minigameFramesRemaining != 0 && --g_Minigame.minigameFramesRemaining < MINIGAME_FRAMES_PER_SECOND * 10 &&
        g_Minigame.minigameFramesRemaining != 0 && g_Minigame.minigameFramesRemaining % MINIGAME_FRAMES_PER_SECOND == 0) {
        callSfx(minigameSoundIDs[40]); // SFX_MINI_COUNTDOWN_TICK
    }
    ccsAI_update();
    ccs_running_main();
    ccsAI_clearControlled();
    ccs_countRunnerMoveFrames();
    ccs_updateItemsAndCoins();
    ccs_updateChomp();
    ccs_updatePowerup();
    ccs_updateGameEnd();
}

// .text:0x00140BCC size:0x114 mapped:0x8077FC60
void ccs_updateGameEnd(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Minigame.minigameFramesRemaining == 0) {
            minigameQueueHudEvent(MINIGAME_HUD_EVENT_TIME_UP, 0);
            sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
            chainChomp_stopItemSparkles();
            minigameHudCcsSyncDisplayedPoints();
            clearAllActorTevCallbacks();
            g_Minigame.powerup.activeInd = FALSE;
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
        }
    } else {
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
            g_GameLogic.CountdownUntilFade = ccs_timingConsts[VIDEO_RATE].turnOverFadeFrames;
        }
#if VERSION >= VERSION_JP // the demos count down during a chase too
        if (g_Minigame.ccs.chompState != CCS_CHOMP_STATE_CHASE)
#endif
        {
            g_GameLogic.CountdownUntilFade--;
        }
        if (g_GameLogic.CountdownUntilFade == 7) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            chainChomp_stopTrailEffect();
        }
        if (g_GameLogic.CountdownUntilFade <= 0) {
            ccs_finishAfterFade();
        }
    }
}

// .text:0x001409AC size:0x220 mapped:0x8077FA40
void ccs_finishAfterFade(void) {
    u32 k;

    minigameCalculateRankings();
    if (g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD && !g_Minigame.multiPlayerInd) {
        if (g_Minigame.playerSlots.rank[g_Minigame.soloPlayerSlot] == 1 &&
            !g_Minigame.challenge_minigame_haven_tWonYetIndicator) {
            g_Minigame.winLossResult = MINIGAME_RESULT_WIN;
        } else {
            g_Minigame.winLossResult = MINIGAME_RESULT_LOSS;
        }
    }
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    g_Minigame.ccs.chompYaw = 0;
    g_Minigame.ccs.chompState = CCS_CHOMP_STATE_WAIT;
    g_Minigame.ccs.chompPos.x = ccs_chompStartPos.x;
    g_Minigame.ccs.chompPos.y = ccs_chompStartPos.y;
    g_Minigame.ccs.chompPos.z = ccs_chompStartPos.z;
    g_Minigame.ccs.chompVelocity.x = 0.0f;
    g_Minigame.ccs.chompVelocity.y = 0.0f;
    g_Minigame.ccs.chompVelocity.z = 0.0f;
    g_Minigame.ccs.chompStateTimer = 0;
    g_Minigame.ccs.chompYaw = 0xE00;
#if VERSION < VERSION_JP // the demos start the dust effect again when the game ends
    chainChomp_spawnTrailEffect(g_Minigame.ccs.chompWaitFrames);
#endif
    for (k = 0; k < ARRAY_SIZE(g_Minigame.coinState); k++) {
        g_Minigame.coinState[k] = 0;
        g_Minigame.coinFrameCounter[k] = 0;
    }
    for (k = 0; k < ARRAY_SIZE(g_Minigame.ccs.itemState); k++) {
        g_Minigame.ccs.itemState[k] = CCS_ITEM_STATE_EMPTY;
        g_Minigame.ccs.itemTimer[k] = 0;
    }
    for (k = 0; k < ARRAY_SIZE(g_Minigame.ccs.segmentItems); k++) {
        g_Minigame.ccs.segmentItems[k][0] = -1;
        g_Minigame.ccs.segmentItems[k][1] = -1;
    }
    g_Minigame.ccs.specialItemCount = 0;
    g_Minigame.powerup.activeInd = FALSE;
}

// .text:0x001406F4 size:0x2B8 mapped:0x8077F788
void ccs_updateChomp(void) {
    if (g_Minigame.ccs.chompStateTimer < 0x7FFE) {
        g_Minigame.ccs.chompStateTimer++;
    } else {
        g_Minigame.ccs.chompStateTimer = 0x7FFF;
    }
    switch (g_Minigame.ccs.chompState) {
    case CCS_CHOMP_STATE_WAIT:
        ccs_updateChompWait();
        break;
    case CCS_CHOMP_STATE_JUMP:
        ccs_updateChompJump();
        break;
    case CCS_CHOMP_STATE_PICK_TARGETS:
        ccs_updateChompPickTargets();
        break;
    case CCS_CHOMP_STATE_CHASE:
        ccs_updateChompChase();
        break;
    case CCS_CHOMP_STATE_RETURN:
        ccs_updateChompReturn();
        break;
    }
}

// .text:0x001405D8 size:0x11C mapped:0x8077F66C
void ccs_updateChompWait(void) {
    if (g_Minigame.ccs.chompStateTimer <= 1) {
        u8 row;
        s16 roll;
        if (!g_Minigame.multiPlayerInd) {
            row = g_Minigame.soloMinigameDifficulty;
        } else {
            row = 4;
        }
        roll = RandomInt_Game_Range(0, 1000);
        g_Minigame.ccs.chompWaitFrames = 0;
        do {
            roll -= ccs_chompJumpRollWeights[row][g_Minigame.ccs.chompWaitFrames++];
            if (roll <= 0) {
                break;
            }
        } while (ccs_chompJumpRollWeights[row][g_Minigame.ccs.chompWaitFrames] >= 0);
        g_Minigame.ccs.chompWaitFrames *= CCS_CYCLE_FRAMES;
        g_Minigame.ccs.chompWaitFrames -= 48;
        chainChomp_spawnTrailEffect(g_Minigame.ccs.chompWaitFrames);
    } else {
        g_Minigame.ccs.chompYaw = 0xE00;
        if (g_Minigame.ccs.chompStateTimer >= g_Minigame.ccs.chompWaitFrames) {
            g_Minigame.ccs.chompState = CCS_CHOMP_STATE_JUMP;
            g_Minigame.ccs.chompStateTimer = 0;
            g_Minigame.ccs.chompVelocity.y = ccs_gameplayConsts[VIDEO_RATE].launchVelocityY;
            chainChomp_spawnLaunchFlash();
            callSfx(SFX_MINI_CHAIN_CHOMP_LAUNCH);
        }
    }
}

// .text:0x00140484 size:0x154 mapped:0x8077F518
void ccs_updateChompJump(void) {
    int i;

    if (g_Minigame.turnOverStatus) {
        return;
    }
    g_Minigame.ccs.chompPos.y += g_Minigame.ccs.chompVelocity.y;
    if (g_Minigame.ccs.chompPos.y <= 0.0f && g_Minigame.ccs.chompVelocity.y < -ccs_gameplayConsts[VIDEO_RATE].gravity) {
        g_Minigame.ccs.chompVelocity.y = 0.0f;
        g_Minigame.ccs.chompPos.y = 0.0f;
        spawnDust((Vec*)&g_Minigame.ccs.chompPos);
        callSfx(SFX_MINI_CHAIN_CHOMP_LAND);
        ccs_startCameraShake(CCS_CAMERA_SHAKE_CHOMP_LAND);
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            rumblePlayer(i, 1);
        }
    } else if (g_Minigame.ccs.chompPos.y > 0.0f) {
        g_Minigame.ccs.chompVelocity.y -= ccs_gameplayConsts[VIDEO_RATE].gravity;
    }
    if (g_Minigame.ccs.chompStateTimer >= ccs_timingConsts[VIDEO_RATE].chompJumpFrames) {
        g_Minigame.ccs.chompState = CCS_CHOMP_STATE_PICK_TARGETS;
        g_Minigame.ccs.chompStateTimer = 0;
        g_Minigame.ccs.chompVelocity.y = ccs_gameplayConsts[VIDEO_RATE].chaseHopVelocityY;
    }
}

// .text:0x00140284 size:0x200 mapped:0x8077F318
void ccs_updateChompPickTargets(void) {
    int target;
    int best;
    int threshold;
    int i;

    g_Minigame.ccs_targetHudPending = TRUE;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.ccs.targetInd[i] = -1;
    }
    best = 0;
    target = -1;
    g_Minigame.ccs.targetCount = 0;
    if (!g_Minigame.multiPlayerInd) {
        threshold = ccs_chompTargetThresholds[g_Minigame.soloMinigameDifficulty][g_Minigame.ccs_timePhase];
    } else {
        threshold = ccs_chompTargetThresholds[MINIGAME_TABLE_ROW_MULTIPLAYER][g_Minigame.ccs_timePhase];
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.playerRunnerIndex[i] >= 0 && g_Minigame.ccs.runFrames[i] > best) {
            best = g_Minigame.ccs.runFrames[i];
            target = i;
        }
    }
    if (target >= 0 && best * 100 / MINIGAME_FRAMES_PER_SECOND <= threshold) {
        target = -1;
    }
    if (target < 0) {
        g_Minigame.ccs.chompState = CCS_CHOMP_STATE_WAIT;
        g_Minigame.ccs.chompStateTimer = 0;
        return;
    }
    g_Minigame.ccs.targetInd[target] = 1;
    g_Minigame.ccs.targetCount = 1;
    for (i = target + 1; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.playerRunnerIndex[i] >= 0 && g_Minigame.ccs.runFrames[target] == g_Minigame.ccs.runFrames[i]) {
            g_Minigame.ccs.targetInd[i] = 1;
            g_Minigame.ccs.targetCount++;
        }
    }
    g_Minigame.ccs.chaseStep = 0;
    g_Minigame.ccs.chompState = CCS_CHOMP_STATE_CHASE;
    g_Minigame.ccs.chompStateTimer = 0;
}

// .text:0x0013FC24 size:0x660 mapped:0x8077ECB8
void ccs_updateChompChase(void) {
    int i;
    f32 dist;
    f32 dz;
    f32 dx;
    InMemRunnerType* runner;

    if (g_Minigame.ccs.chaseStep < 1) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.ccs.targetInd[i] == 1) {
                InMemRunnerType* target = &g_Runners[g_Minigame.playerSlots.playerRunnerIndex[i]];
                f32 moveX = target->position.x - target->positionStored.x;
                f32 moveZ = target->position.z - target->positionStored.z;
                if (fabsf(moveX) > 0.01 || fabsf(moveZ) > 0.01) {
                    return;
                }
            }
        }
    }
    if (++g_Minigame.ccs.chaseStep <= 1) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.ccs.targetInd[i] == 1) {
                g_Minigame.ccs.chasedPlayer = i;
                g_Minigame.ccs.targetInd[i] = 0;
                break;
            }
        }
        runner = &g_Runners[g_Minigame.playerSlots.playerRunnerIndex[i]];
        dx = runner->position.x - g_Minigame.ccs.chompPos.x;
        dz = runner->position.z - g_Minigame.ccs.chompPos.z;
        dist = dolsqrtf2(dx * dx + dz * dz);
        g_Minigame.ccs.chompYaw = calculateAngleFromCoordinates(dx, dz);
        if (dist < ccs_gameplayConsts[VIDEO_RATE].biteRadius) {
            g_Minigame.ccs.chompVelocity.x = dx;
            g_Minigame.ccs.chompVelocity.z = dz;
            goto hit; // a flag or a second test of the distance changes the code
        }
        g_Minigame.ccs.chompVelocity.x = dx * (ccs_gameplayConsts[VIDEO_RATE].chaseSpeed / dist);
        g_Minigame.ccs.chompVelocity.z = dz * (ccs_gameplayConsts[VIDEO_RATE].chaseSpeed / dist);
    }
    runner = &g_Runners[g_Minigame.playerSlots.playerRunnerIndex[g_Minigame.ccs.chasedPlayer]];
    g_Minigame.ccs.chompPos.x += g_Minigame.ccs.chompVelocity.x;
    g_Minigame.ccs.chompPos.y += g_Minigame.ccs.chompVelocity.y;
    g_Minigame.ccs.chompPos.z += g_Minigame.ccs.chompVelocity.z;
    if (g_Minigame.ccs.chompPos.y <= 0.0f) {
        g_Minigame.ccs.chompPos.y = 0.0f;
        g_Minigame.ccs.chompVelocity.y = ccs_gameplayConsts[VIDEO_RATE].chaseHopVelocityY;
        spawnDust((Vec*)&g_Minigame.ccs.chompPos);
        callSfx(SFX_MINI_CHAIN_CHOMP_LAND);
    } else {
        f32 vy = g_Minigame.ccs.chompVelocity.y;
        g_Minigame.ccs.chompVelocity.y = vy - ccs_gameplayConsts[VIDEO_RATE].gravity;
        if (vy > 0.0f && g_Minigame.ccs.chompVelocity.y <= 0.0f) {
            callSfx(SFX_MINI_CHAIN_CHOMP_HOP_PEAK);
        }
    }
    dz = runner->position.z - g_Minigame.ccs.chompPos.z;
    dx = runner->position.x - g_Minigame.ccs.chompPos.x;
    dist = dolsqrtf2(dx * dx + dz * dz);
    if (!(dist < ccs_gameplayConsts[VIDEO_RATE].biteRadius)) {
        return;
    }
hit:
    ccs_startCameraShake(CCS_CAMERA_SHAKE_CHOMP_BITE);
    g_Minigame.ccs.runnerChompHitState[g_Minigame.ccs.chasedPlayer] = 1;
    ccs_runnerChompHit_initKnockback(g_Minigame.playerSlots.playerRunnerIndex[g_Minigame.ccs.chasedPlayer]);
    ccs_dropCoinsOnBite(g_Minigame.ccs.chasedPlayer);
    if (g_Minigame.playerIDWithPowerup[0] == g_Minigame.ccs.chasedPlayer) {
        clearActorTevCallback(g_Minigame.playerIDWithPowerup[0]);
        g_Minigame.playerIDWithPowerup[0] = -1;
    }
    g_Minigame.miniGameCurrentPoints[g_Minigame.ccs.chasedPlayer] /= 2;
    g_Minigame.ccs_biteHudPending[g_Minigame.ccs.chasedPlayer] = TRUE;
    rumblePlayer(g_Minigame.ccs.chasedPlayer, 2);
    if (--g_Minigame.ccs.targetCount == 0) {
        g_Minigame.ccs.chompState = CCS_CHOMP_STATE_RETURN;
        g_Minigame.ccs.chompStateTimer = 0;
        g_Minigame.ccs.chasedPlayer = -1;
        g_Minigame.ccs.chompVelocity.y = ccs_gameplayConsts[VIDEO_RATE].returnHopVelocityY;
    } else {
        g_Minigame.ccs.chaseStep = 0;
    }
}

// .text:0x0013F8C4 size:0x360 mapped:0x8077E958
void ccs_updateChompReturn(void) {
    f32 dx;
    f32 dz;
    f32 dist;

    if (g_Minigame.ccs.chompStateTimer <= 1) {
        dz = ccs_chompStartPos.z - g_Minigame.ccs.chompPos.z;
        dx = ccs_chompStartPos.x - g_Minigame.ccs.chompPos.x;
        dist = dolsqrtf2(dx * dx + dz * dz);
        g_Minigame.ccs.chompVelocity.x = dx * (ccs_gameplayConsts[VIDEO_RATE].returnSpeed / dist);
        g_Minigame.ccs.chompVelocity.z = dz * (ccs_gameplayConsts[VIDEO_RATE].returnSpeed / dist);
        g_Minigame.ccs.chompYaw = calculateAngleFromCoordinates(dx, dz);
    }
    dx = ccs_chompStartPos.x - g_Minigame.ccs.chompPos.x;
    dz = ccs_chompStartPos.z - g_Minigame.ccs.chompPos.z;
    dist = dolsqrtf2(dx * dx + dz * dz);
    if (dist <= ccs_gameplayConsts[VIDEO_RATE].returnSpeed) {
        g_Minigame.ccs.chompPos.x = ccs_chompStartPos.x;
        g_Minigame.ccs.chompPos.y = ccs_chompStartPos.y;
        g_Minigame.ccs.chompPos.z = ccs_chompStartPos.z;
        g_Minigame.ccs.chompState = CCS_CHOMP_STATE_WAIT;
        g_Minigame.ccs.chompStateTimer = 0;
    } else {
        g_Minigame.ccs.chompPos.x += g_Minigame.ccs.chompVelocity.x;
        g_Minigame.ccs.chompPos.y += g_Minigame.ccs.chompVelocity.y;
        g_Minigame.ccs.chompPos.z += g_Minigame.ccs.chompVelocity.z;
        if (g_Minigame.ccs.chompPos.y <= 0.0f) {
            g_Minigame.ccs.chompPos.y = 0.0f;
            g_Minigame.ccs.chompVelocity.y = ccs_gameplayConsts[VIDEO_RATE].returnHopVelocityY;
            spawnDust((Vec*)&g_Minigame.ccs.chompPos);
            callSfx(SFX_MINI_CHAIN_CHOMP_LAND);
        } else {
            g_Minigame.ccs.chompVelocity.y -= ccs_gameplayConsts[VIDEO_RATE].gravity;
        }
    }
}

// .text:0x0013F7E4 size:0xE0 mapped:0x8077E878
void ccs_countRunnerMoveFrames(void) {
    s32 i;

    if (g_Minigame.ccs.chompState != CCS_CHOMP_STATE_JUMP) {
        return;
    }
    if (g_Minigame.ccs.chompStateTimer <= 0) {
        for (i = 0; i < CCS_PLAYER_COUNT; i++) {
            g_Minigame.ccs.runFrames[i] = 0;
        }
    }
    for (i = 0; i < CCS_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.playerRunnerIndex[i] >= 0) {
            InMemRunnerType* runner = &g_Runners[g_Minigame.playerSlots.playerRunnerIndex[i]];
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                g_Minigame.ccs.runFrames[i]++;
            }
        }
    }
}

// .text:0x0013F6C8 size:0x11C mapped:0x8077E75C
void ccs_updateItemsAndCoins(void) {
    if (g_Minigame.turnOverStatus) {
        return;
    }
    ccs_updateItemStates();
    chainChompSpringPoints();
    ccs_updateDroppedCoins();
}

// .text:0x0013F484 size:0x244 mapped:0x8077E518
void ccs_updateItemStates(void) {
    int item;
    u8 state;
    int i;

    for (item = 0; item < 6; item++) {
        state = g_Minigame.ccs.itemState[item];
        if (state == CCS_ITEM_STATE_RESPAWN) {
            g_Minigame.ccs.itemTimer[item]--;
            if (g_Minigame.ccs.itemTimer[item] <= 0) {
                g_Minigame.ccs.itemState[item] = CCS_ITEM_STATE_EMPTY;
            }
        } else if (state == CCS_ITEM_STATE_EMPTY) {
            ccs_spawnItem(item);
        } else {
            int collectedState = item + 101;
            int collected = 0;
            for (i = 0; i < CCS_ITEM_COIN_COUNT; i++) {
                if (g_Minigame.coinState[i] == collectedState) {
                    collected++;
                }
            }
            if (collected >= ccs_itemGemCounts[state - 2].count) {
                for (i = 0; i < CCS_ITEM_COIN_COUNT; i++) {
                    if (g_Minigame.coinState[i] == collectedState) {
                        g_Minigame.coinState[i] = 0;
                    }
                }
                g_Minigame.ccs.itemState[item] = CCS_ITEM_STATE_RESPAWN;
                for (i = 0; i < 4; i++) {
                    if (g_Minigame.ccs.segmentItems[i][0] == item) {
                        g_Minigame.ccs.segmentItems[i][0] = -1;
                        break;
                    }
                    if (g_Minigame.ccs.segmentItems[i][1] == item) {
                        g_Minigame.ccs.segmentItems[i][1] = -1;
                        break;
                    }
                }
                g_Minigame.ccs.itemTimer[item] = RandomInt_Game_Range(ccs_timingConsts[VIDEO_RATE].itemRespawnMinFrames, ccs_timingConsts[VIDEO_RATE].itemRespawnMaxFrames);
            }
        }
    }
}

// .text:0x0013EC44 size:0x840 mapped:0x8077DCD8
void ccs_spawnItem(int item) {
    int occupancy[CCS_SEGMENT_COUNT];
    int candidates[CCS_SEGMENT_COUNT];
    int powerupOnSeg[CCS_SEGMENT_COUNT];
    int i;
    int candidateCount;
    int j;
    int gemCount;
    int pick;
    int pos;
    int coin;
    s8 powerupSeg;

    for (i = 0; i < CCS_ITEM_COUNT; i++) {
        if (g_Minigame.ccs.itemState[i] == CCS_ITEM_STATE_GEM_ROW) {
            break;
        }
    }
    if (g_Minigame.ccs.specialItemCount < (int)ARRAY_SIZE(g_Minigame.ccsSpecialItemFrames) &&
        g_Minigame.minigameElapsedFrames > g_Minigame.ccsSpecialItemFrames[g_Minigame.ccs.specialItemCount]) {
        g_Minigame.ccs.itemState[item] = CCS_ITEM_STATE_SPECIAL;
        gemCount = ccs_itemGemCounts[2].count;
        g_Minigame.ccs.specialItemCount++;
    } else if (i < CCS_ITEM_COUNT) {
        gemCount = ccs_itemGemCounts[0].count;
        g_Minigame.ccs.itemState[item] = CCS_ITEM_STATE_COIN;
    } else {
        if (g_Minigame.minigameElapsedFrames < MINIGAME_FRAMES_PER_SECOND * 30) {
            j = 0;
        } else if (g_Minigame.minigameElapsedFrames < MINIGAME_FRAMES_PER_SECOND * 60) {
            j = 1;
        } else {
            j = 2;
        }
        j = RandomIndexFromWeights(ccs_itemWeightsByPhase[j], 2);
        gemCount = ccs_itemGemCounts[j].count;
        g_Minigame.ccs.itemState[item] = j + 2;
    }

    for (;;) {
        candidateCount = 0;
        if (g_Minigame.ccs.itemState[item] == CCS_ITEM_STATE_SPECIAL) {
            for (j = 0; j < CCS_SEGMENT_COUNT; j++) {
                occupancy[j] = 0;
                powerupOnSeg[j] = 0;
            }
            for (j = 0; j < CCS_PLAYER_COUNT; j++) {
                if (g_Minigame.playerSlots.runnerPlayerIndex[j] >= 0) {
                    if (g_Runners[j].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                        occupancy[g_Runners[j].nextBase & 3]++;
                    } else if (g_Runners[j].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                        occupancy[g_Runners[j].currentBase]++;
                    } else if (g_Runners[j].percentTowardsNextBase < 0.5f) {
                        occupancy[g_Runners[j].currentBase]++;
                    } else {
                        occupancy[g_Runners[j].currentBase]++;
                    }
                }
            }
            if (g_Minigame.powerup.activeInd) {
                powerupSeg = g_Minigame.powerup.basePathPos;
                occupancy[powerupSeg]++;
                powerupOnSeg[powerupSeg]++;
            }
            for (j = 0, i = 0; j < CCS_SEGMENT_COUNT; j++) {
                if (occupancy[j] == 0) {
                    candidates[i] = j;
                    i++;
                }
            }
            if (i != 0) {
                pos = candidates[RandomInt_Sim(i)] * 10;
                break;
            }
            for (j = 0, i = 0; j < CCS_SEGMENT_COUNT; j++) {
                if (powerupOnSeg[j] == 0) {
                    candidates[i] = j;
                    i++;
                }
            }
            pos = candidates[RandomInt_Sim(i)] * 10;
            break;
        }
        for (j = 0; j < CCS_SEGMENT_COUNT; j++) {
            occupancy[j] = 0;
            candidates[j] = -1;
            if (g_Minigame.ccs.segmentItems[j][1] >= 0) {
                occupancy[j] = 2;
            } else if (g_Minigame.ccs.segmentItems[j][0] >= 0) {
                if (g_Minigame.ccs.itemState[g_Minigame.ccs.segmentItems[j][0]] == CCS_ITEM_STATE_GEM_ROW) {
                    occupancy[j] = 5;
                } else {
                    occupancy[j] = 1;
                    if (g_Minigame.ccs.itemState[item] != CCS_ITEM_STATE_GEM_ROW) {
                        candidates[candidateCount] = j;
                        candidateCount++;
                    }
                }
            } else {
                candidates[candidateCount] = j;
                candidateCount++;
            }
        }
        if (g_Minigame.ccs.itemState[item] == CCS_ITEM_STATE_GEM_ROW) {
            if (candidateCount == 0) {
                gemCount = ccs_itemGemCounts[0].count;
                g_Minigame.ccs.itemState[item] = CCS_ITEM_STATE_COIN;
                continue;
            }
            pick = candidates[RandomInt_Sim(candidateCount)];
            pos = RandomInt_Sim(6);
            pos += pick * 10;
            pos += 2;
            break;
        }
        pick = candidates[RandomInt_Sim(candidateCount)];
        if (occupancy[pick] == 0) {
            pos = RandomInt_Sim(8);
            pos += pick * 10;
            pos += 1;
            break;
        }
        pos = pick * 10;
        pick = g_Minigame.ccs.itemValue[g_Minigame.ccs.segmentItems[pick][0]] % 10;
        candidateCount = RandomInt_Sim(8) + 1;
        for (j = 0; j < 10; j++) {
            if (pick != j) {
                if (candidateCount == 0) {
                    pos += j;
                    break;
                }
                candidateCount--;
            }
        }
        break;
    }

    if (g_Minigame.ccs.segmentItems[pos / 10][0] < 0) {
        g_Minigame.ccs.segmentItems[pos / 10][0] = item;
    } else {
        g_Minigame.ccs.segmentItems[pos / 10][1] = item;
    }
    g_Minigame.ccs.itemValue[item] = pos;
    pos *= 10;
    for (i = 0, coin = 0; i < gemCount; i++) {
        for (; coin < CCS_ITEM_COIN_COUNT; coin++) {
            if (g_Minigame.coinState[coin] == 0) {
                g_Minigame.coinState[coin] = item + 1;
                g_Minigame.coinBasePathPos[coin] = pos / 100.0f;
                g_Minigame.coinFrameCounter[coin] = 0;
                running_basePathPosition((VecXYZ*)&g_Minigame.coinPos[coin], g_Minigame.coinBasePathPos[coin], pos % 100 / 100.0f);
                chainChomp_spawnItemSparkle(coin, g_Minigame.ccs.itemState[item], (Vec*)&g_Minigame.coinPos[coin]);
                break;
            }
        }
        pos += 5;
    }
    if (g_Minigame.ccs.itemState[item] == CCS_ITEM_STATE_SPECIAL) {
        minigame_playItemSpawnSfx();
    }
}

// .text:0x0013EA30 size:0x214 mapped:0x8077DAC4
void chainChompSpringPoints(void) {
    int candidates[CCS_PLAYER_COUNT];
    int coin;
    int i;
    int type;
    int count;
    int who;

    for (coin = 0; coin < CCS_ITEM_COIN_COUNT; coin++) {
        if (g_Minigame.coinState[coin] >= 1 && g_Minigame.coinState[coin] <= 6) {
            type = g_Minigame.ccs.itemState[g_Minigame.coinState[coin] - 1] - 2;
            count = 0;
            for (i = 0; i < CCS_PLAYER_COUNT; i++) {
                candidates[i] = 0;
                if (g_Minigame.playerSlots.runnerPlayerIndex[i] >= 0) {
                    if (ccsBasePathGap(g_Minigame.coinBasePathPos[coin], g_Runners[i].fractionalBasesRan) <= ccs_gameplayConsts[VIDEO_RATE].itemPickupRange[type]) {
                        candidates[count] = i;
                        count++;
                    }
                }
            }
            if (count != 0) {
                who = candidates[RandomInt_Game(count)];
                g_Minigame.miniGameCurrentPoints[g_Minigame.playerSlots.runnerPlayerIndex[who]] += ccs_itemGemCounts[type].points;
                g_Minigame.coinState[coin] += 100;
                chainChomp_flyItemSparklesToScore(coin, who);
                if (type == 2) {
                    callSfx(SFX_MINI_BIG_GEM);
                    playCharacterSound(g_Runners[who].charID, VOICE_HAPPY);
                } else {
                    callSfx(SFX_MINI_GEM);
                }
                if (!g_d_GameSettings.exhibitionMatchInd && who == scoutState.humanTeam) {
                    starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_CHAIN_CHOMP_SPRINT, type, 0);
                }
            }
        }
    }
}

// .text:0x0013E7D4 size:0x25C mapped:0x8077D868
void ccs_dropCoinsOnBite(int player) {
    InMemRunnerType* runner = &g_Runners[g_Minigame.playerSlots.playerRunnerIndex[player]];
    int drops = g_Minigame.miniGameCurrentPoints[player] / 2;
    u32 i;

    if (drops == 0) {
        return;
    }
    if (drops > 5) {
        drops = 5;
    }
    for (i = CCS_ITEM_COIN_COUNT; i < CCS_ITEM_COIN_COUNT + CCS_DROPPED_COIN_COUNT; i++) {
        if (g_Minigame.coinState[i] != 1) {
            Vec dir;
            f32 angle;
            f32 speed;
            f32 up;
            g_Minigame.coinState[i] = 1;
            g_Minigame.coinPos[i].x = runner->position.x;
            g_Minigame.coinPos[i].y = runner->position.y;
            g_Minigame.coinPos[i].z = runner->position.z;
            memcpy(&dir, &runner->velocity, sizeof(Vec));
            dir.y = 0.0f;
            if (!PSVECMag(&dir)) {
                dir.z = 1.0f;
            }
            PSVECNormalize(&dir, &dir);
            angle = 45.0 * (2.0 * (rand() / 32767.0f - 0.5));
            angle = 0.017453292f * angle;
            dir.x = dir.x * cosf_kludge(angle) + -dir.z * sinf_kludge(angle);
            dir.z = dir.x * sinf_kludge(angle) + dir.z * cosf_kludge(angle);
            speed = RandomF32_Game_Range(ccs_coinPhysicsConsts[VIDEO_RATE][2], ccs_coinPhysicsConsts[VIDEO_RATE][3]);
            up = RandomF32_Game_Range(ccs_coinPhysicsConsts[VIDEO_RATE][0], ccs_coinPhysicsConsts[VIDEO_RATE][1]);
            g_Minigame.coinVelocity[i].x = speed * dir.x;
            g_Minigame.coinVelocity[i].y = up;
            g_Minigame.coinVelocity[i].z = speed * dir.z;
            g_Minigame.coinFrameCounter[i] = 0;
            if (--drops == 0) {
                return;
            }
        }
    }
}

// .text:0x0013E6D4 size:0x100 mapped:0x8077D768
void ccs_updateDroppedCoins(void) {
    u32 i;

    for (i = CCS_ITEM_COIN_COUNT; i < CCS_ITEM_COIN_COUNT + CCS_DROPPED_COIN_COUNT; i++) {
        if (g_Minigame.coinState) {
            PSVECAdd((Vec*)&g_Minigame.coinPos[i], (Vec*)&g_Minigame.coinVelocity[i], (Vec*)&g_Minigame.coinPos[i]);
            g_Minigame.coinVelocity[i].y += ccs_coinPhysicsConsts[VIDEO_RATE][4];
            if (g_Minigame.coinPos[i].y < 0.01) {
                g_Minigame.coinPos[i].y = 0.01f;
                g_Minigame.coinVelocity[i].x *= ccs_coinPhysicsConsts[VIDEO_RATE][5];
                g_Minigame.coinVelocity[i].z *= ccs_coinPhysicsConsts[VIDEO_RATE][5];
                g_Minigame.coinVelocity[i].y *= -ccs_coinPhysicsConsts[VIDEO_RATE][6];
            }
            if (++g_Minigame.coinFrameCounter[i] >= ccs_coinLifetimeFrames) {
                g_Minigame.coinState[i] = 0;
            }
        }
    }
}

// .text:0x0013E670 size:0x64 mapped:0x8077D704
void ccs_updatePowerup(void) {
    if (g_Minigame.turnOverStatus) {
        g_Minigame.playerIDWithPowerup[0] = -1;
        g_Minigame.powerup.activeInd = FALSE;
    } else if (g_Minigame.powerup.activeInd) {
        ccs_updatePowerupOnField(&g_Minigame.powerup);
    } else {
        ccs_updatePowerupSpawn(&g_Minigame.powerup);
    }
}

// .text:0x0013E3A4 size:0x2CC mapped:0x8077D438
void ccs_updatePowerupSpawn(MinigamePowerupStruct* powerup) {
    if (g_Minigame.playerIDWithPowerup[0] != -1) {
        if (g_Minigame.ccs.chompState != CCS_CHOMP_STATE_PICK_TARGETS && g_Minigame.ccs.chompState != CCS_CHOMP_STATE_CHASE) {
            g_Minigame.powerupHoldFrames--;
        }
        if (g_Minigame.powerupHoldFrames <= 0) {
            clearActorTevCallback(g_Minigame.playerIDWithPowerup[0]);
            g_Minigame.playerIDWithPowerup[0] = -1;
        }
    } else {
        powerup->timer--;
        if (powerup->timer <= 0) {
            int last;
            int i;
            int lap;
            int next;
            int spots[2];
            int* spot;
            InMemRunnerType* runner;
            powerup->activeInd = TRUE;
            last = 0;
            for (i = 1; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.miniGameCurrentPoints[last] > g_Minigame.miniGameCurrentPoints[i]) {
                    last = i;
                }
            }
            runner = &g_Runners[last];
            lap = (int)runner->fractionalBasesRan * 10;
            next = lap + 10;
            if (next >= 40) {
                next = 0;
            }
            if ((f32)((int)(100.0f * runner->fractionalBasesRan) % 100) < 0.5f) {
                spots[0] = lap;
                spots[1] = next;
            } else {
                spots[0] = next;
                spots[1] = lap;
            }
            spot = &spots[0];
            for (i = 0; i < CCS_ITEM_COIN_COUNT; i++) {
                if (g_Minigame.ccs.itemValue[i] == spots[0]) {
                    spot = &spots[1];
                    break;
                }
            }
            powerup->basePathPos = (f32)*spot / 10.0f;
            running_basePathPosition(&powerup->pos, powerup->basePathPos, 0.0f);
            memset(&powerup->velocity, 0, sizeof(VecXYZ));
            powerup->timer = ccs_powerupTimers[VIDEO_RATE][1];
        }
    }
}

// .text:0x0013E21C size:0x188 mapped:0x8077D2B0
#pragma dont_inline on // the compiler would inline this into its caller
void ccs_updatePowerupOnField(MinigamePowerupStruct* powerup) {
    int candidates[CCS_PLAYER_COUNT];
    int count;
    int i;
    int who;

    count = 0;
    for (i = 0; i < CCS_PLAYER_COUNT; i++) {
        candidates[i] = 0;
        if (g_Minigame.playerSlots.runnerPlayerIndex[i] >= 0) {
            if (ccsBasePathGap(powerup->basePathPos, g_Runners[i].fractionalBasesRan) <= ccs_gameplayConsts[VIDEO_RATE].itemPickupRange[3]) {
                candidates[count] = i;
                count++;
            }
        }
    }
    if (count != 0) {
        who = candidates[RandomInt_Game(count)];
        g_Minigame.playerIDWithPowerup[0] = who;
        g_Minigame.powerupHoldFrames = ccs_powerupTimers[VIDEO_RATE][2];
        powerup->activeInd = FALSE;
        powerup->timer = ccs_powerupTimers[VIDEO_RATE][0];
        callSfx(SFX_MINI_POWERUP_SPEED_UP);
        kinoko_startRibbon(who);
    } else {
        if (g_Minigame.ccs.chompState != CCS_CHOMP_STATE_PICK_TARGETS && g_Minigame.ccs.chompState != CCS_CHOMP_STATE_CHASE) {
            powerup->timer--;
        }
        if (powerup->timer <= 0) {
            powerup->activeInd = FALSE;
            powerup->timer = ccs_powerupTimers[VIDEO_RATE][0];
        }
    }
}
#pragma dont_inline reset

// .text:0x0013E174 size:0xA8 mapped:0x8077D208
void ccs_startCameraShake(u8 type) {
    switch (type) {
    case CCS_CAMERA_SHAKE_CHOMP_LAND:
        ccs_cameraShakeFrames = ccs_gameplayConsts[VIDEO_RATE].cameraShakeFrames[0];
        ccs_cameraShakeMagnitude = ccs_gameplayConsts[VIDEO_RATE].cameraShakeMagnitude[0];
        break;
    case CCS_CAMERA_SHAKE_CHOMP_BITE:
        ccs_cameraShakeFrames = ccs_gameplayConsts[VIDEO_RATE].cameraShakeFrames[1];
        ccs_cameraShakeMagnitude = ccs_gameplayConsts[VIDEO_RATE].cameraShakeMagnitude[1];
        break;
    default:
        return;
    }
    setCameraShakeCallback(ccs_cameraShakeCallback);
}

// .text:0x0013DFBC size:0x1B8 mapped:0x8077D050
void ccs_cameraShakeCallback(camera_803c639c_s* cam) {
    Vec offset;
    Mtx invView;
    int range = 1000.0f * ccs_cameraShakeMagnitude;

    offset.x = (rand() % range - range / 2) / 1000.0;
    offset.y = (rand() % range - range / 2) / 1000.0;
    offset.z = 0.0f;
    PSMTXInverse(cam->view, invView);
    PSMTXMultVecSR(invView, &offset, &offset);
    cam->eye.x += offset.x;
    cam->eye.y += offset.y;
    cam->eye.z += offset.z;
    cam->target.x += offset.x;
    cam->target.y += offset.y;
    cam->target.z += offset.z;
    if (--ccs_cameraShakeFrames <= 0) {
        ccs_cameraShakeFrames = 0;
        ccs_cameraShakeMagnitude = 0.0f;
        clearCameraShakeCallback();
    }
}

// .text:0x0013DEA4 size:0x118 mapped:0x8077CF38
void ccsAI_init(void) {
    ChainChompSprintAI* players = g_Minigame.ccsAI;
    ChainChompSprintAI* ai;
    s8 i;
    u8 strength;

    /* The reset covers the input array, the control flags and the full AI union. */
    memset(&g_Minigame.aiInputs, 0, 0x78);
    i = 0;
    do {
        ai = &players[i];
        strength = g_Minigame.playerSlots.aiStrength[i];
        ai->evadeLeadFrames = RandomInt_Game_Range(ccsAI_evadeLeadRanges[VIDEO_RATE][strength][0], ccsAI_evadeLeadRanges[VIDEO_RATE][strength][1]);
        if (RandomInt_Game(100) < ccsAI_stopChances[strength]) {
            if (ccsAI_earliestStopCycles[strength] < 8) {
                ai->stopCycle = RandomInt_Game_Range(ccsAI_earliestStopCycles[strength], 8);
            } else {
                ai->stopCycle = 8;
            }
        } else {
            ai->stopCycle = 0x7F;
        }
        ai->targetKind = CCS_AI_TARGET_COIN;
        ai->decisionDelay = RandomInt_Game_Range(ccsAI_decisionDelayRanges[VIDEO_RATE][strength][0], ccsAI_decisionDelayRanges[VIDEO_RATE][strength][1]);
    } while (++i < CCS_PLAYER_COUNT);
}

// .text:0x0013DDE0 size:0xC4 mapped:0x8077CE74
f32 ccs_basePathDistance(u8 forward, f32 from, f32 to) {
    if (from < 0.0f) {
        from += 4.0f;
    } else if (from >= 4.0f) {
        from -= 4.0f;
    }
    if (to < 0.0f) {
        to += 4.0f;
    } else if (to >= 4.0f) {
        to -= 4.0f;
    }
    if (forward == 1) {
        if (from > to) {
            return 4.0f + to - from;
        }
        return to - from;
    }
    if (from < to) {
        return 4.0f + from - to;
    }
    return from - to;
}

// .text:0x0013DC48 size:0x198 mapped:0x8077CCDC
void ccsAI_getRunnerDists(s8 runnerIdx, f32 target, f32* forward, f32* backward) {
    *forward = ccs_basePathDistance(1, g_Runners[runnerIdx].fractionalBasesRan, target);
    if (g_Runners[runnerIdx].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
        *forward += 0.15f;
    }
    *backward = ccs_basePathDistance(0, g_Runners[runnerIdx].fractionalBasesRan, target);
    if (g_Runners[runnerIdx].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
        *backward += 0.15f;
    }
}

// .text:0x0013DA50 size:0x1F8 mapped:0x8077CAE4
f32 ccsAI_getShortestDist(f32 target, s8 runnerIdx, u8* direction) {
    f32 forward;
    f32 backward;

    ccsAI_getRunnerDists(runnerIdx, target, &forward, &backward);
    if (forward < backward) {
        *direction = 1;
        return forward;
    }
    if (forward > backward) {
        *direction = 3;
        return backward;
    }
    *direction = RandomInt_Game(2) ? 1 : 3;
    return forward;
}

// .text:0x0013DA20 size:0x30 mapped:0x8077CAB4
int ccsAI_compareDistF32(f32* a, f32* b) {
    return MUL_SUB(100.0f, *a, 100.0f * *b);
}

// .text:0x0013D618 size:0x408 mapped:0x8077C6AC
f32 ccsAI_getDistPastClosestRunner(f32 target, s8 runnerIdx, u8* direction) {
    f32 dists[4];
    s8 count;
    s8 i;
    f32 dist = ccsAI_getShortestDist(target, runnerIdx, direction);

    count = 0;
    i = 0;
    do {
        s8 c = g_Minigame.playerSlots.characterIndex[i];
        if (c >= 0 && c < MINIGAME_PLAYER_COUNT && g_Minigame.ccs.runnerChompHitState[i] == 0) {
            f32 forward;
            f32 backward;
            ccsAI_getRunnerDists(i, target, &forward, &backward);
            dists[count++] = forward < backward ? forward : backward;
        }
    } while (++i < MINIGAME_PLAYER_COUNT);
    insertionSort((int (*)(const void*, const void*))ccsAI_compareDistF32, dists, dists, 4, count);
    return dist - dists[0];
}

// .text:0x0013D5E8 size:0x30 mapped:0x8077C67C
int ccsAI_compareTargetDist(f32* a, f32* b) {
    return MUL_SUB(100.0f, *a, 100.0f * *b);
}

// .text:0x0013D578 size:0x70 mapped:0x8077C60C
u8 ccsAI_isBehindInPoints(s8 player) {
    s8 i = 0;

    do {
        s8 c = g_Minigame.playerSlots.characterIndex[i];
        if (c >= 0 && c < MINIGAME_PLAYER_COUNT && g_Minigame.miniGameCurrentPoints[i] > g_Minigame.miniGameCurrentPoints[player]) {
            return TRUE;
        }
    } while (++i < MINIGAME_PLAYER_COUNT);
    return FALSE;
}

// ChainChompSprintAI.state: the input sequence the AI is in. Tap and stop steps come in pairs or triples.
typedef enum _CCS_AI_STATE {
    CCS_AI_STATE_CHOOSE = 0, // pick a target, or roll a random press
    CCS_AI_STATE_TAP_FORWARD = 1, // press Y to run forward
    CCS_AI_STATE_TAP_FORWARD_WAIT = 2,
    CCS_AI_STATE_TAP_FORWARD_AGAIN = 3, // press Y again
    CCS_AI_STATE_TAP_BACKWARD = 4, // press X to run backward
    CCS_AI_STATE_TAP_BACKWARD_WAIT = 5,
    CCS_AI_STATE_TAP_BACKWARD_AGAIN = 6, // press X again
    CCS_AI_STATE_STOP_PRESS = 7, // press the button that reverses the runner
    CCS_AI_STATE_STOP_WAIT = 8,
    CCS_AI_STATE_STOP_CYCLE = 9, // from frame 96 of a cycle, roll whether to stop on a later cycle
    CCS_AI_STATE_DODGE_START = 10, // the chomp is jumping, or close to it while it waits: decide when to dodge
    CCS_AI_STATE_DODGE_DELAY = 11,
    CCS_AI_STATE_DODGE_PRESS = 12,
    CCS_AI_STATE_REARM = 13, // the chomp is back on the ground: roll the next evade and stop plan
} CCS_AI_STATE;

// .text:0x0013C7BC size:0xDBC mapped:0x8077B850
void ccsAI_update(void) {
    s8 i;
    s8 itemPos[15];
    CCSAITarget targets[15];
    s8 special = -1;
    s8 target = -1;
    s8 count = 0;
    ChainChompSprintAI* ais = g_Minigame.ccsAI;
    s8 p;
    s8 k;
    u8 direction;

    i = 0;
    do {
        g_Minigame.ccs_aiControlledInd[i] = FALSE;
    } while (++i < MINIGAME_PLAYER_COUNT);
    p = 0;
    do {
        k = 0;
        do {
            s8 item = g_Minigame.ccs.segmentItems[p][k];
            if (item >= 0) {
                switch (g_Minigame.ccs.itemState[item]) {
                case CCS_ITEM_STATE_SPECIAL:
                    special = g_Minigame.ccs.itemValue[item];
                    break;
                case CCS_ITEM_STATE_GEM_ROW: {
                    s8 c;
                    target = g_Minigame.ccs.itemValue[item] + 1;
                    c = 0;
                    do {
                        if (g_Minigame.coinState[c] - 1 == item) {
                            if ((int)(100.0f * (0.001f + g_Minigame.coinBasePathPos[c])) == target * 10) {
                                break;
                            }
                            itemPos[count++] = 10.0f * (0.001f + g_Minigame.coinBasePathPos[c]);
                        }
                    } while (++c < 15);
                    if (c >= 15) {
                        target = -1;
                    }
                    break;
                }
                case CCS_ITEM_STATE_COIN:
                    itemPos[count++] = g_Minigame.ccs.itemValue[item];
                    break;
                }
            }
        } while (++k < 2);
    } while (++p < 4);

    i = 0;
    do {
        s8 c = g_Minigame.playerSlots.characterIndex[i];
        ChainChompSprintAI* ai = &ais[i];
        u8 strength;

        if (c < 0 || c >= 4 || !g_Minigame.playerSlots.aiControlledInd[i]) {
            continue;
        }
        g_Minigame.ccs_aiControlledInd[c] = TRUE;
        memset(&g_Minigame.aiInputs[c], 0, sizeof(InputStruct));
        strength = g_Minigame.playerSlots.aiStrength[i];
        if ((ai->state < CCS_AI_STATE_DODGE_START || ai->state > CCS_AI_STATE_REARM) &&
            (g_Minigame.ccs.chompState == CCS_CHOMP_STATE_JUMP || g_Minigame.ccs.chompWaitFrames - g_Minigame.ccs.chompStateTimer <= ai->evadeLeadFrames)) {
            ai->state = CCS_AI_STATE_DODGE_START;
        }
        switch (ai->state) {
        case CCS_AI_STATE_CHOOSE:
            if (g_Minigame.ccs.chompStateTimer / CCS_CYCLE_FRAMES == ai->stopCycle - 1 && g_Minigame.ccs.chompStateTimer % CCS_CYCLE_FRAMES >= CCS_CYCLE_STOP_PRESS_FRAME) {
                ai->state = CCS_AI_STATE_STOP_PRESS;
                break;
            }
            if (ai->bPressDelay-- <= 0) {
                g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_B;
                ai->bPressDelay = RandomInt_Game_Range(ccsAI_bPressDelayRanges[VIDEO_RATE][strength][0], ccsAI_bPressDelayRanges[VIDEO_RATE][strength][1]);
            }
            if (ai->decisionDelay-- > 0) {
                break;
            }
            ai->decisionDelay = RandomInt_Game_Range(ccsAI_decisionDelayRanges[VIDEO_RATE][strength][0], ccsAI_decisionDelayRanges[VIDEO_RATE][strength][1]);
            ai->targetKind = CCS_AI_TARGET_NONE;
            if (special >= 0) {
                f32 forward;
                f32 backward;
                ccsAI_getRunnerDists(i, (f32)special / 10.0f, &forward, &backward);
                if (forward < backward) {
                    ai->state = CCS_AI_STATE_TAP_FORWARD;
                } else if (forward > backward) {
                    ai->state = CCS_AI_STATE_TAP_BACKWARD;
                } else if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_STOPPED || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) {
                    ai->state = RandomInt_Game(2) ? CCS_AI_STATE_TAP_FORWARD : CCS_AI_STATE_TAP_BACKWARD;
                }
                ai->targetKind = CCS_AI_TARGET_SPECIAL_ITEM;
            } else if (target >= 0) {
                if (ccsAI_getDistPastClosestRunner((f32)target / 10.0f, i, &direction) <= ccsAI_targetDistThresholds[strength]) {
                    if (direction == 1) {
                        ai->state = CCS_AI_STATE_TAP_FORWARD;
                    } else {
                        ai->state = CCS_AI_STATE_TAP_BACKWARD;
                    }
                    ai->targetKind = CCS_AI_TARGET_GEM_ROW;
                }
            }
            if (ai->targetKind == CCS_AI_TARGET_NONE && count != 0) {
                k = 0;
                do {
                    targets[k].pos = itemPos[k];
                    targets[k].dist = ccsAI_getShortestDist((f32)targets[k].pos / 10.0f, i, &targets[k].direction);
                } while (++k < count);
                insertionSort((int (*)(const void*, const void*))ccsAI_compareTargetDist, targets, targets, sizeof(CCSAITarget), count);
                k = 0;
                do {
                    if (ccsAI_getDistPastClosestRunner((f32)targets[k].pos / 10.0f, i, &direction) <= ccsAI_targetDistThresholds[strength]) {
                        if (direction == 1) {
                            ai->state = CCS_AI_STATE_TAP_FORWARD;
                        } else {
                            ai->state = CCS_AI_STATE_TAP_BACKWARD;
                        }
                        ai->targetKind = CCS_AI_TARGET_COIN;
                        break;
                    }
                } while (++k < count);
            }
            if (ai->targetKind == CCS_AI_TARGET_NONE && (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_STOPPED || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED)) {
                ai->state = RandomInt_Game(2) ? CCS_AI_STATE_TAP_FORWARD : CCS_AI_STATE_TAP_BACKWARD;
            }
            break;
        case CCS_AI_STATE_TAP_FORWARD:
            if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_FORWARDS) {
                ai->state = CCS_AI_STATE_CHOOSE;
            } else {
                g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_Y;
                ai->state = CCS_AI_STATE_TAP_FORWARD_WAIT;
            }
            break;
        case CCS_AI_STATE_TAP_FORWARD_WAIT:
            ai->state = CCS_AI_STATE_TAP_FORWARD_AGAIN;
            break;
        case CCS_AI_STATE_TAP_FORWARD_AGAIN:
            g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_Y;
            ai->state = CCS_AI_STATE_CHOOSE;
            break;
        case CCS_AI_STATE_TAP_BACKWARD:
            if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_BACKWARDS) {
                ai->state = CCS_AI_STATE_CHOOSE;
            } else {
                g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_X;
                ai->state = CCS_AI_STATE_TAP_BACKWARD_WAIT;
            }
            break;
        case CCS_AI_STATE_TAP_BACKWARD_WAIT:
            ai->state = CCS_AI_STATE_TAP_BACKWARD_AGAIN;
            break;
        case CCS_AI_STATE_TAP_BACKWARD_AGAIN:
            g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_X;
            ai->state = CCS_AI_STATE_CHOOSE;
            break;
        case CCS_AI_STATE_STOP_PRESS:
            if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_X;
            } else if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_Y;
            }
            ai->state = CCS_AI_STATE_STOP_WAIT;
            break;
        case CCS_AI_STATE_STOP_WAIT:
            if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_STOPPED || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) {
                ai->state = CCS_AI_STATE_STOP_CYCLE;
            } else {
                ai->state = CCS_AI_STATE_STOP_PRESS;
            }
            break;
        case CCS_AI_STATE_STOP_CYCLE:
            if (g_Minigame.ccs.chompStateTimer % CCS_CYCLE_FRAMES >= CCS_CYCLE_STOP_ROLL_FRAME) {
                if (RandomInt_Game(100) < ccsAI_stopChances[strength]) {
                    int lap = g_Minigame.ccs.chompStateTimer / CCS_CYCLE_FRAMES + 2;
                    int lastLap = g_Minigame.ccs.chompWaitFrames / CCS_CYCLE_FRAMES + 1;
                    if (lap < lastLap) {
                        ai->stopCycle = RandomInt_Game_Range(lap, lastLap);
                    } else {
                        ai->stopCycle = lastLap;
                    }
                } else {
                    ai->stopCycle = 0x7F;
                }
                ai->state = CCS_AI_STATE_CHOOSE;
            }
            break;
        case CCS_AI_STATE_DODGE_START:
            if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_STOPPED || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) {
                ai->state = CCS_AI_STATE_REARM;
                break;
            }
            if (ai->targetKind == CCS_AI_TARGET_SPECIAL_ITEM) {
                ai->dodgeDelay = RandomInt_Game_Range(ccsAI_dodgeDelayRangesSpecial[VIDEO_RATE][strength][0], ccsAI_dodgeDelayRangesSpecial[VIDEO_RATE][strength][1]);
            } else {
                ai->dodgeDelay = RandomInt_Game_Range(ccsAI_dodgeDelayRanges[VIDEO_RATE][strength][0], ccsAI_dodgeDelayRanges[VIDEO_RATE][strength][1]);
            }
            ai->state = CCS_AI_STATE_DODGE_DELAY;
        case CCS_AI_STATE_DODGE_DELAY:
            if (ai->dodgeDelay-- <= 0) {
                if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_FORWARDS) {
                    g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_X;
                } else if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                    g_Minigame.aiInputs[c].buttonInput = g_Minigame.aiInputs[c].newButtonInput |= INPUT_BUTTON_Y;
                }
                ai->state = CCS_AI_STATE_DODGE_PRESS;
            }
            break;
        case CCS_AI_STATE_DODGE_PRESS:
            if (g_Runners[i].runningDirectionCode == RUNNER_MOVEMENT_STOPPED || g_Runners[i].nextDirectionBeingProcessed == RUNNER_MOVEMENT_STOPPED) {
                ai->state = CCS_AI_STATE_REARM;
            } else {
                ai->dodgeDelay = 1;
                ai->state = CCS_AI_STATE_DODGE_DELAY;
            }
            break;
        case CCS_AI_STATE_REARM:
            if (g_Minigame.ccs.chompState == CCS_CHOMP_STATE_WAIT || g_Minigame.ccs.chompState == CCS_CHOMP_STATE_RETURN) {
                if (ccsAI_isBehindInPoints(i) || g_Minigame.minigameFramesRemaining <= 1200) {
                    ai->evadeLeadFrames = RandomInt_Game_Range(ccsAI_evadeLeadRangesBehind[VIDEO_RATE][strength][0], ccsAI_evadeLeadRangesBehind[VIDEO_RATE][strength][1]);
                } else {
                    ai->evadeLeadFrames = RandomInt_Game_Range(ccsAI_evadeLeadRanges[VIDEO_RATE][strength][0], ccsAI_evadeLeadRanges[VIDEO_RATE][strength][1]);
                }
                if (RandomInt_Game(100) < ccsAI_stopChances[strength]) {
                    if (ccsAI_earliestStopCycles[strength] < g_Minigame.ccs.chompWaitFrames / CCS_CYCLE_FRAMES + 1) {
                        ai->stopCycle = RandomInt_Game_Range(ccsAI_earliestStopCycles[strength], g_Minigame.ccs.chompWaitFrames / CCS_CYCLE_FRAMES + 1);
                    } else {
                        ai->stopCycle = g_Minigame.ccs.chompWaitFrames / CCS_CYCLE_FRAMES + 1;
                    }
                } else {
                    ai->stopCycle = 0x7F;
                }
                ai->state = CCS_AI_STATE_CHOOSE;
            }
            break;
        }
    } while (++i < MINIGAME_PLAYER_COUNT);
}

// .text:0x0013C790 size:0x2C mapped:0x8077B824
void ccsAI_clearControlled(void) {
    s8 i = 0;

    do {
        g_Minigame.ccs_aiControlledInd[i] = FALSE;
    } while (++i < MINIGAME_PLAYER_COUNT);
}
