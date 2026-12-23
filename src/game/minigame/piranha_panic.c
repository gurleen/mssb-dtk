#define REP_HEADER_DATA_FN getRepHeaderData_piranhaPanic
#include "game/minigame/piranha_panic.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/minigame/minigame_models.h"
#include "header_rep_data.h"
#include "game/baserunning/runner.h"
#include "game/batting/at_bat_results.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/model/model.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/math/game_math.h"
#include "game/sound/m_sound.h"
#include "game/match_setup/scene_skip.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/roster_init.h"
#include "game/match_setup/match_loading.h"
#include "game/fielding/fielder.h"
#include "main/effects/particle_effects.h"
#include "musyx/musyx.h"
#include "game/minigame/toy_field.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "stl/math.h"
#include "main/ui/scene_transition.h"
#include "main/system/sub.h"
#include "HugeAnimStruct.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/minigame_tables.h"
#include "game/minigame/minigame_effects.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/character_constants.h"
#include "main/effects/terrain_effects.h"
#include "main/sound/sound_setup.h"
#include "C3/geoPalette/DisplayObject.h"


f32 pP_piranhaRestAngles[3] = { 0.5f, 0.0f, -0.5f };
s8 pP_pulseStep = -1;


static u8 lbl_3_bss_B840[0x10];
static u8 pP_pulseTexels[4 * 4 * 4] ATTRIBUTE_ALIGN(32);
static u32 pP_pulseFrame;
static GXTexObj pP_pulseTexObj;
static u8 pP_pulseDrawCount;
static u8 lbl_3_bss_B7C0;

/* minigamePlayerSelectedOrder is -1 when no player is selected; it is written
 * through a signed-byte lvalue (the shared header still declares it u8). */
#define MINIGAME_SELECTED_ORDER (*(s8*)&g_Minigame.minigamePlayerSelectedOrder)
#define PP_BALL_POS(i) (g_Minigame.pP_ballPos[i])
#define PP_BALL_VEL(i) (g_Minigame.pP_ballVelocity[i])
#define PP_SPAWNER(i) (&g_Minigame.pP_spawners[i])
#define PP_PROJECTILE(i) (&g_Minigame.pP_projectiles[i])

static inline void ppRetractActiveSpawners(void) {
    int i;

    if (g_Minigame.pP_bigPiranhaPendingState == 2) {
        for (i = 0; i < PP_SPAWNER_COUNT; i++) {
            if (PP_SPAWNER(i)->mode == PP_SPAWNER_MODE_ACTIVE) {
                PP_SPAWNER(i)->mode = PP_SPAWNER_MODE_RETRACTING;
                PP_SPAWNER(i)->modeFrames = 0;
            }
        }
    }
}

// .text:0x001471C4 size:0x194 mapped:0x80786258
void piranhaPanicSwitcher(void) {
    switch (g_GameLogic.gameStatus) {
        case GAME_STATUS_LOAD_GAME:
            pP_LoadGame();
            break;
        case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
            pP_RoundIntro();
            break;
        case GAME_STATUS_DEFAULT:
            pP_StartPlay();
            break;
        case GAME_STATUS_LIVE_BALL:
            piranhaPanicLiveBall();
            break;
    }
}

// .text:0x001471C0 size:0x4 mapped:0x80786254
void pP_EmptyHook(void) {
}

// .text:0x00146A90 size:0x730 mapped:0x80785B24
// g_GameLogic.gameStatusStep in pP_LoadGame
typedef enum _PP_LOAD_STEP {
    PP_LOAD_STEP_SETUP = 0,
} PP_LOAD_STEP;

void pP_LoadGame(void) {
    InMemFielder* fielder;
    s32 i;
    s32 j;
    s32 p;
    s32 k;

    if (g_GameLogic.gameStatusStep == PP_LOAD_STEP_SETUP) {
#if VERSION >= VERSION_JP // the demos don't clear the HUD popups before a game
        clearHudPopupQueue();
#endif
        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_PIRANHA_PANIC;
        g_Minigame.minigameElapsedFrames = 0;
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
        g_Minigame.winLossResult = MINIGAME_RESULT_NONE;
        for (i = 0; i < PP_PLAYER_COUNT; i++) {
            g_Minigame.miniGameCurrentPoints[i] = 0;
            g_Minigame.miniGameLatestPoints[i] = 0;
            g_Minigame.minigamePoints_current_Latest[i][0] = 0;
            g_Minigame.minigamePoints_current_Latest[i][1] = 0;
            g_Minigame.playerSlots.participantSlot[i] = -1;
            g_Minigame.playerSlots.fielderIndex[i] = -1;
            g_Minigame.playerSlots.runnerPlayerIndex[i] = -1;
            g_Minigame.playerSlots.playerRunnerIndex[i] = -1;
            g_Minigame.playerSlots.batterInd[i] = 0;
        }
        g_Scores.Inning = 0;
        g_Minigame.pointsReqToWin_challenge = 0;
        g_Minigame.turnNumberWithinRound = 0;
        MINIGAME_SELECTED_ORDER = -1;
        g_Minigame.rosterID = -1;
        g_Minigame.minigameElapsedFrames = 0;
        if (g_Minigame.multiPlayerInd == 0) {
            u8 value;
            g_Minigame.minigameFramesRemaining = pP_timeLimitSeconds[g_Minigame.soloMinigameDifficulty] * MINIGAME_FRAMES_PER_SECOND;
            value = minigameAIStrengthTable[g_Minigame.GameMode_MiniGame][g_Minigame.soloMinigameDifficulty];
            g_Minigame.playerSlots.aiStrength[0] = value;
            g_Minigame.playerSlots.aiStrength[1] = value;
            g_Minigame.playerSlots.aiStrength[2] = value;
            g_Minigame.playerSlots.aiStrength[3] = value;
        } else {
            if (g_Minigame.grandPrixInd != 0) {
                u8 value = minigameAIStrengthTable[MINI_GAME_ID_MARIO_GRAND_PRIX][0];
                g_Minigame.playerSlots.aiStrength[0] = value;
                g_Minigame.playerSlots.aiStrength[1] = value;
                g_Minigame.playerSlots.aiStrength[2] = value;
                g_Minigame.playerSlots.aiStrength[3] = value;
            }
            g_Minigame.minigameFramesRemaining = pP_timeLimitSeconds[MINIGAME_TABLE_ROW_MULTIPLAYER] * MINIGAME_FRAMES_PER_SECOND;
        }
        pPRelated();
        setDefaultInMemFielder();
        for (i = 0, p = 0; i < PP_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] < 0) {
                continue;
            }
            g_Minigame.playerSlots.participantSlot[p] = i;
            g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[p]] = p + 2;
            setFielderValues(i, g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[p]]);
            fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[p]]];
            fielder->minigamePlayerSlot = i;
            fielder->pos.x = pP_fielderStartPositions[p].x;
            fielder->pos.y = pP_fielderStartPositions[p].y;
            fielder->pos.z = pP_fielderStartPositions[p].z;
            fielder->actionYOffset = pP_standYOffsets[1];
            fielder->lockoutDuration = 0;
            fielder->currentVelocity = 0.0f;
            fielder->desiredMovementDirection = 1.5707964f;
            g_Minigame.pP_heldBalls[i][0] = -1;
            g_Minigame.pP_heldBalls[i][1] = -1;
            g_Minigame.pP_heldBalls[i][2] = -1;
            g_Minigame.pP_spawnCount[i] = 0;
            g_Minigame.pP_swingFrames[i] = -1;
            g_Minigame.pP_throwDirection[i] = -1;
            g_Minigame.pP_hitState[i] = PP_HIT_STATE_NONE;
            g_Minigame.pP_hitCount[i] = 0;
            g_Minigame.pP_scoreEntryCount[i] = 0;
            g_Minigame.pP_playerState[i] = PP_CROUCH_STATE_STANDING;
            g_Minigame.pP_goalIndex[i] = i;
            g_Minigame.pP_timesHit[i] = 0;
            for (k = 0; k < PP_SCORE_ENTRY_COUNT; k++) {
                g_Minigame.pP_scoreEntries[i][k] = 0;
            }
            g_Minigame.pP_targetedInd[i] = 0;
            p++;
        }
        for (j = 0; j < PP_BALL_SLOT_COUNT; j++) {
            g_Minigame.pP_ballState[j] = PP_BALL_STATE_FREE;
            g_Minigame.pP_ballOwnerAndTarget[j] = -1;
        }
        g_Minigame._1B4C = 60;
        pP_RefillHeldBalls();
        for (k = 0; k < PP_SPAWNER_COUNT; k++) {
            PPSpawner* sp = PP_SPAWNER(k);
            sp->mode = PP_SPAWNER_MODE_HIDDEN;
            sp->isBig = 0;
            sp->spitPendingInd = 0;
            sp->modeFrames = 0;
            sp->modeTimer = -1;
            sp->framesSinceHit = 0;
            sp->bigSpitFrames = 0;
            sp->_22 = 0;
            sp->anim = PP_SPAWNER_ANIM_NONE;
            sp->pos.x = pP_spawnerPositions.points[k][0].x;
            sp->pos.y = pP_spawnerPositions.points[k][0].y;
            sp->pos.z = pP_spawnerPositions.points[k][0].z;
            sp->queue[0] = -1;
            sp->queue[1] = -1;
            sp->queue[2] = -1;
            sp->queue[3] = -1;
        }
        g_Minigame.pP_holeUsedInd[0] = 0;
        g_Minigame.pP_holeUsedInd[1] = 0;
        g_Minigame.pP_holeUsedInd[2] = 0;
        g_Minigame.pP_holeUsedInd[3] = 0;
        g_Minigame.pP_bigPiranhaPendingState = 0;
        g_Minigame.pP_bigPiranhaActiveInd = 0;
        g_Minigame.pP_bigPiranhasSpawned = 0;
        if (g_Minigame.multiPlayerInd == 0) {
            g_Minigame._1B4E = RandomInt_Game_Range(pP_bigPiranhaTimes[g_Minigame.soloMinigameDifficulty][0], pP_bigPiranhaTimes[g_Minigame.soloMinigameDifficulty][1]) * MINIGAME_FRAMES_PER_SECOND;
        } else {
            g_Minigame._1B4E = RandomInt_Game_Range(pP_bigPiranhaTimes[MINIGAME_TABLE_ROW_MULTIPLAYER][0], pP_bigPiranhaTimes[MINIGAME_TABLE_ROW_MULTIPLAYER][1]) * MINIGAME_FRAMES_PER_SECOND;
        }
        resetParticleSystem();
        updateAndDrawParticles();
        initParticleSystem();
        for (j = 0; j < PP_PROJECTILE_COUNT; j++) {
            PP_PROJECTILE(j)->state = PP_PROJECTILE_STATE_FREE;
        }
        minigameTrail_alloc(PP_PROJECTILE_COUNT);
        g_GameLogic.gameStatusStep++;
    } else {
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
    }
    pP_InitPulseTexture();
}

// .text:0x001469CC size:0xC4 mapped:0x80785A60
// g_GameLogic.gameStatusStep in pP_RoundIntro (the intro before the first pitch)
typedef enum _PP_INTRO_STEP {
    PP_INTRO_STEP_START = 0, // queues the start HUD event and fades in
    PP_INTRO_STEP_WAIT = 1,
    PP_INTRO_STEP_DONE = 2, // starts the game
} PP_INTRO_STEP;

void pP_RoundIntro(void) {
    switch (g_GameLogic.gameStatusStep) {
        case PP_INTRO_STEP_START:
            minigameQueueHudEvent(MINIGAME_HUD_EVENT_START, minigameIntroFrames[VIDEO_RATE][0]);
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            g_GameLogic.framesInGameStatus_copy = 0;
            g_GameLogic.gameStatusStep = PP_INTRO_STEP_WAIT;
            break;
        case PP_INTRO_STEP_WAIT:
            if (g_GameLogic.framesInGameStatus_copy > minigameIntroFrames[VIDEO_RATE][0] + minigameIntroFrames[VIDEO_RATE][1]) {
                g_GameLogic.gameStatusStep = PP_INTRO_STEP_DONE;
            }
            break;
        case PP_INTRO_STEP_DONE:
            SetGameStatus(GAME_STATUS_DEFAULT);
            break;
    }
}

// .text:0x00146928 size:0xA4 mapped:0x807859BC
void pP_StartPlay(void) {
    pP_InitAI();
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_LIVE_BALL);
}

// .text:0x00146408 size:0x520 mapped:0x8078549C
void piranhaPanicLiveBall(void) {
    if (checkForPauses()) {
        return;
    }
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        g_Minigame.minigameElapsedFrames++;
    }
    if (g_Minigame.minigameFramesRemaining != 0) {
        g_Minigame.minigameFramesRemaining--;
        if (g_Minigame.minigameFramesRemaining < MINIGAME_FRAMES_PER_SECOND * 10 && g_Minigame.minigameFramesRemaining != 0 && g_Minigame.minigameFramesRemaining % MINIGAME_FRAMES_PER_SECOND == 0) {
            callSfx(minigameSoundIDs[0x28]); // SFX_MINI_COUNTDOWN_TICK
        }
    }
    pP_UpdateBalls();
    pP_UpdatePiranhas();
    pP_UpdateProjectiles();
    pP_UpdateAI();
    pP_UpdatePlayers();
    pP_TallyScores();
    pP_UpdateTimeUp();
}

// .text:0x001461A4 size:0x264 mapped:0x80785238
void pP_UpdateTimeUp(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Minigame.minigameFramesRemaining == 0) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            minigameQueueHudEvent(MINIGAME_HUD_EVENT_TIME_UP, 0);
            sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
        }
    } else {
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
            g_GameLogic.CountdownUntilFade = pP_frameConsts[VIDEO_RATE][17];
        }
        g_GameLogic.CountdownUntilFade--;
        if (g_GameLogic.CountdownUntilFade == 7) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        if (g_GameLogic.CountdownUntilFade <= 0) {
            pP_Postgame();
        }
    }
}

// .text:0x00145FF4 size:0x1B0 mapped:0x80785088
void pP_Postgame(void) {
    u32 i;

    minigameTrail_finish();
    minigameCalculateRankings();
    if (g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD && g_Minigame.multiPlayerInd == 0) {
        if (g_Minigame.playerSlots.rank[(s8)g_Minigame.soloPlayerSlot] == 1 && g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
            g_Minigame.winLossResult = MINIGAME_RESULT_WIN;
        } else {
            g_Minigame.winLossResult = MINIGAME_RESULT_LOSS;
        }
    }
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    for (i = 0; i < PP_BALL_COUNT; i++) {
        g_Minigame.pP_ballState[i] = PP_BALL_STATE_FREE;
        g_Minigame.pP_ballOwner[i] = -1;
    }
    g_Minigame._1B4C = 60;
    for (i = 0; i < PP_SPAWNER_COUNT; i++) {
        pP_UpdateHiddenPiranha(i);
        PP_SPAWNER(i)->mode = PP_SPAWNER_MODE_ACTIVE;
        PP_SPAWNER(i)->modeTimer = 1;
        PP_SPAWNER(i)->isBig = 0;
    }
    bobOmbFuseSpark_stopFollow();
}

// .text:0x00145EB8 size:0x13C mapped:0x80784F4C
void pP_UpdateBalls(void) {
    int i;

    pP_RefillHeldBalls();
    for (i = 0; i < PP_BALL_COUNT; i++) {
        u8 state = g_Minigame.pP_ballState[i];
        if (state == PP_BALL_STATE_FLYING || state == PP_BALL_STATE_LOBBED) {
            pP_UpdateThrownBall(i);
        } else if (state == PP_BALL_STATE_HELD) {
            pP_SetHeldBallPos(i);
        }
    }
}

// .text:0x00145B98 size:0x320 mapped:0x80784C2C
void pP_RefillHeldBalls(void) {
    int open[PP_PLAYER_COUNT];
    int i;
    int j;
    int openCount;
    int k;

    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        return;
    }
    for (i = 0; i < PP_PLAYER_COUNT; i++) {
        if ((s8)g_Minigame.playerSlots.characterIndex[i] < 0) {
            continue;
        }
        if (g_Minigame.pP_heldBalls[i][2] < 0) {
            for (k = 0; k < PP_HELD_BALL_COUNT; k++) {
                for (j = 0; j < PP_BALL_COUNT; j++) {
                    if (g_Minigame.pP_ballState[j] == PP_BALL_STATE_FREE) {
                        g_Minigame.pP_heldBalls[i][k] = j;
                        g_Minigame.pP_ballOwner[j] = i;
                        g_Minigame.pP_ballState[j] = PP_BALL_STATE_HELD;
                        g_Minigame.pP_ballFrames[j] = 0;
                        g_Minigame.pP_ballKind[j] = RandomInt_Game(4);
                        g_Minigame.pP_heldBallGrowingInd[j] = 0;
                        g_Minigame.pP_heldBallScaleFrames[j] = 0;
                        g_Minigame.pP_spawnCount[i]++;
                        pP_SetHeldBallPos(j);
                        break;
                    }
                }
            }
        } else if (g_Minigame.pP_heldBalls[i][0] < 0) {
            g_Minigame.pP_heldBalls[i][0] = g_Minigame.pP_heldBalls[i][1];
            g_Minigame.pP_heldBalls[i][1] = g_Minigame.pP_heldBalls[i][2];
            for (j = 0; j < PP_BALL_COUNT; j++) {
                if (g_Minigame.pP_ballState[j] == PP_BALL_STATE_FREE) {
                    g_Minigame.pP_heldBalls[i][2] = j;
                    g_Minigame.pP_ballOwner[j] = i;
                    g_Minigame.pP_ballState[j] = PP_BALL_STATE_HELD;
                    g_Minigame.pP_ballFrames[j] = 0;
                    g_Minigame.pP_heldBallGrowingInd[j] = 0;
                    g_Minigame.pP_heldBallScaleFrames[j] = 0;
                    g_Minigame.pP_spawnCount[i]++;
                    if (g_Minigame.pP_spawnCount[i] <= pP_frameConsts[VIDEO_RATE][1]) {
                        int unusedIdx[PP_PLAYER_COUNT] = {0, 1, 2, 3};
                        openCount = 0;
                        for (k = 0; k < PP_PLAYER_COUNT; k++) {
                            if (g_Minigame.pP_holeUsedInd[k] == TRUE) {
                                open[openCount] = k;
                                openCount++;
                            }
                        }
                        if (openCount == 0) {
                            g_Minigame.pP_ballKind[j] = RandomInt_Game(4);
                        } else {
                            g_Minigame.pP_ballKind[j] = open[RandomInt_Game(openCount)];
                        }
                    } else {
                        g_Minigame.pP_ballKind[j] = PP_BALL_KIND_BOMB;
                        g_Minigame.pP_spawnCount[i] = 0;
                    }
                    break;
                }
            }
        }
    }
}

// .text:0x00145AD0 size:0xC8 mapped:0x80784B64
void pP_SetHeldBallPos(int p) {
    int owner = g_Minigame.pP_ballOwner[p];
    int k;

    for (k = 0; k < PP_HELD_BALL_COUNT; k++) {
        if (g_Minigame.pP_heldBalls[owner][k] == p) {
            break;
        }
    }
    PP_BALL_POS(p).x = pP_goalBallPositions[g_Minigame.pP_goalIndex[owner]][k].x;
    PP_BALL_POS(p).y = pP_goalBallPositions[g_Minigame.pP_goalIndex[owner]][k].y;
    PP_BALL_POS(p).z = pP_goalBallPositions[g_Minigame.pP_goalIndex[owner]][k].z;
}

static inline Vec ppForward(void) {
    Vec forward = {0.0f, 0.0f, -1.0f};
    return forward;
}

// .text:0x001453BC size:0x714 mapped:0x80784450
void pP_UpdateThrownBall(int p) {
    int player;
    PPSpawner* sp;
    s8 gain;
    int target;
    InMemFielder* fielder;
    Vec dir;
    Vec unusedDir = {0.0f, 0.0f, -1.0f};
    VecXYZ hitPos;
    f32 dist;
    int remaining;
    s8 victim;
    int k;

    player = g_Minigame.pP_ballOwner[p];

    SATURATING_INCREMENT(g_Minigame.pP_ballFrames[p]);
    if (g_Minigame.pP_ballState[p] == PP_BALL_STATE_LOBBED) {
        PP_BALL_VEL(p).y += pP_ballPhysicsConsts[VIDEO_RATE][11];
        if (g_Minigame.pP_ballKind[p] != PP_BALL_KIND_BOMB) {
            PP_BALL_VEL(p).x *= pP_ballPhysicsConsts[VIDEO_RATE][12];
            PP_BALL_VEL(p).z *= pP_ballPhysicsConsts[VIDEO_RATE][12];
        } else if (g_Minigame.pP_ballFrames[p] >= pP_frameConsts[VIDEO_RATE][23]) {
            victim = -1 - g_Minigame.pP_ballTarget[p];
            piranhaPanic_spawnBombExplosion((Vec*)&PP_BALL_POS(p));
            callSfx(SFX_MINI_BOMB_EXPLODE);
            bobOmbFuseSpark_removeFollow(p);
            if (g_Minigame.pP_playerState[victim] == PP_CROUCH_STATE_STANDING && g_Minigame.pP_hitState[victim] == PP_HIT_STATE_NONE) {
                fielder = &g_Fielders[(s8)g_Minigame.playerSlots.fielderIndex[victim]];
                g_Minigame.pP_hitState[victim] = PP_HIT_STATE_KNOCKED_BACK;
                g_Minigame.pP_stateFrames[victim] = pP_frameConsts[VIDEO_RATE][14];
                g_Minigame.pP_hitCount[victim] = 0;
                dir.x = dir.y = 0.0f;
                dir.z = -1.0f;
                PSVECNormalize(&dir, &dir);
                fielder->xMovementDir = dir.x;
                fielder->zMovementDir = dir.z;
                fielder->currentVelocity = pP_ballPhysicsConsts[VIDEO_RATE][15];
                g_Minigame.hudPulseInd[victim] = TRUE;
                rumblePlayer(g_Minigame.playerSlots.characterIndex[victim], 2);
                // BUG: a u8 is always below 0xFFFE, so the count wraps instead of stopping at 0xFF.
                if (g_Minigame.pP_timesHit[victim] < 0xFFFE) {
                    g_Minigame.pP_timesHit[victim]++;
                } else {
                    g_Minigame.pP_timesHit[victim] = 0xFF;
                }
            }
            g_Minigame.pP_ballState[p] = PP_BALL_STATE_FREE;
            g_Minigame.pP_ballFrames[p] = 0;
            return;
        }
    }
    PP_BALL_POS(p).x += PP_BALL_VEL(p).x;
    PP_BALL_POS(p).y += PP_BALL_VEL(p).y;
    PP_BALL_POS(p).z += PP_BALL_VEL(p).z;
    if (PP_BALL_POS(p).y < 0.0f) {
        g_Minigame.pP_ballState[p] = PP_BALL_STATE_FREE;
        g_Minigame.pP_ballFrames[p] = 0;
        if (g_Minigame.pP_ballKind[p] == PP_BALL_KIND_BOMB) {
            bobOmbFuseSpark_removeFollow(p);
        }
        return;
    }

    target = g_Minigame.pP_ballTarget[p];
    if (target >= 0) {
        f32 x = PP_BALL_POS(p).x;
        f32 z = PP_BALL_POS(p).z;

        dist = dolsqrtf2(SQ(x - pP_spawnerPositions.points[target][1].x) + SQ(z - pP_spawnerPositions.points[target][1].z));
        sp = PP_SPAWNER(target);
        if (sp->mode == PP_SPAWNER_MODE_ACTIVE && dist < pP_ballPhysicsConsts[VIDEO_RATE][1]) {
            if (g_Minigame.pP_ballKind[p] == sp->kind || sp->kind == PP_PIRANHA_KIND_ANY_BALL || g_Minigame.pP_ballKind[p] == PP_BALL_KIND_BOMB) {
                gain = (g_Minigame.pP_ballKind[p] == PP_BALL_KIND_BOMB) ? pP_frameConsts[VIDEO_RATE][24] : 1;
                memcpy(&hitPos, &PP_BALL_POS(p), sizeof(VecXYZ));
                hitPos.y *= -1.0f;
                if (g_Minigame.pP_ballKind[p] == PP_BALL_KIND_BOMB) {
                    piranhaPanic_spawnBombExplosion((Vec*)&hitPos);
                    bobOmbFuseSpark_removeFollow(p);
                } else {
                    spawnFlareBurstAtPos((Vec*)&hitPos);
                }
                if (g_Minigame.pP_ballKind[p] == PP_BALL_KIND_BOMB) {
                    callSfx(SFX_MINI_BOMB_EXPLODE);
                } else {
                    callSfx(SFX_MINI_PIRANHA_BALL_HIT);
                }
                remaining = sp->hitsLeft - gain;
                if ((s16)remaining <= 0) {
                    sp->hitsLeft = 0;
                } else {
                    sp->hitsLeft = remaining;
                }
                g_Minigame.pP_hitCount[player]++;
                g_Minigame.pP_scoreEntries[player][g_Minigame.pP_scoreEntryCount[player]] = gain * pP_piranhaPoints[sp->isBig * 2 + 1];
                g_Minigame.pP_scoreEntryCount[player]++;
                sp->queue[0] = -1;
                sp->queue[1] = -1;
                sp->queue[2] = -1;
                sp->queue[3] = -1;
                sp->spitPendingInd = 0;
                if (sp->hitsLeft == 0) {
                    g_Minigame.pP_scoreEntries[player][g_Minigame.pP_scoreEntryCount[player]] = pP_piranhaPoints[sp->isBig * 2];
                    g_Minigame.pP_scoreEntryCount[player]++;
                    if (sp->kind == PP_PIRANHA_KIND_ANY_BALL) {
                        g_Minigame.pP_bigPiranhaActiveInd = 0;
                        sp->spitPendingInd = 0;
                    } else if (g_Minigame.pP_bigPiranhaPendingState != 0) {
                        g_Minigame.pP_bigPiranhaPendingState = 2;
                    }
                    sp->modeTimer = pP_frameConsts[VIDEO_RATE][8] - pP_frameConsts[VIDEO_RATE][9];
                    sp->modeFrames = 0;
                    sp->mode = PP_SPAWNER_MODE_DEFEATED;
                    g_Minigame.pP_holeUsedInd[sp->kind] = 0;
                    if (!g_d_GameSettings.exhibitionMatchInd && player == scoutState.humanTeam) {
                        starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_PIRANHA_PANIC, sp->kind, 0);
                    }
                }
                sp->framesSinceHit = 1;
            } else {
                u8 queued = sp->anim;
                if ((queued == 3 && sp->spitPendingInd == 0) || queued == 0) {
                    if (sp->spitPendingInd == 0) {
                        sp->spitWindupFrames = 0;
                    }
                    for (k = 0; k < PP_PLAYER_COUNT; k++) {
                        if (sp->queue[k] < 0) {
                            sp->queue[k] = g_Minigame.pP_ballOwner[p];
                            sp->spitPendingInd = 1;
                            sp->bigSpitFrames = 0;
                            break;
                        }
                    }
                    g_Minigame.pP_hitCount[player] = 0;
                }
            }
            g_Minigame.pP_ballState[p] = PP_BALL_STATE_FREE;
            g_Minigame.pP_ballFrames[p] = 0;
            return;
        }
    }
    if (g_Minigame.pP_ballFrames[p] > pP_frameConsts[VIDEO_RATE][0]) {
        g_Minigame.pP_ballState[p] = PP_BALL_STATE_FREE;
        g_Minigame.pP_ballFrames[p] = 0;
        if (g_Minigame.pP_ballKind[p] == PP_BALL_KIND_BOMB) {
            bobOmbFuseSpark_removeFollow(p);
        }
    }
}

// .text:0x00144CB8 size:0x704 mapped:0x80783D4C
void pP_UpdatePlayers(void) {
    InMemFielder* fielder;
    InputStruct* input;
    s8 order[PP_PLAYER_COUNT];
    int k;
    s8 swap;
    s8 choice;
    s8 direction;
    int a;
    int count;
    int target;
    int i;

    for (i = 0; i < PP_PLAYER_COUNT; i++) {
        s8 fielderIndex = g_Minigame.playerSlots.fielderIndex[i];
        u16 pressed;
        if (fielderIndex < 0) {
            continue;
        }
        fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[i]];
        input = &g_Controls[(s8)g_Minigame.playerSlots.characterIndex[i]];
        if (g_Minigame.playerSlots.aiControlledInd[i] != 0) {
            input = &g_Minigame.aiInputs[(s8)g_Minigame.playerSlots.characterIndex[i]];
        }
        if (g_Minigame.pP_playerState[i] != PP_CROUCH_STATE_STANDING) {
            pP_UpdateCrouch(i);
        } else if (g_Minigame.pP_hitState[i] == PP_HIT_STATE_KNOCKED_BACK) {
            g_Minigame.pP_stateFrames[i]--;
            if (g_Minigame.pP_stateFrames[i] <= 0) {
                g_Minigame.pP_hitState[i] = PP_HIT_STATE_RECOVERING;
                g_Minigame.pP_stateFrames[i] = pP_frameConsts[VIDEO_RATE][15];
            } else {
                fielder->pos.x = fielder->xMovementDir * pP_ballPhysicsConsts[VIDEO_RATE][14] + fielder->pos.x;
                fielder->pos.y += fielder->currentVelocity;
                fielder->pos.z = fielder->zMovementDir * pP_ballPhysicsConsts[VIDEO_RATE][14] + fielder->pos.z;
                fielder->currentVelocity -= pP_ballPhysicsConsts[VIDEO_RATE][16];
            }
            piranhaPanic_emitFielderHitFire((AnimObject*)hugeAnimStruct.objects[i]);
        } else if (g_Minigame.pP_hitState[i] == PP_HIT_STATE_RECOVERING) {
            if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
                continue;
            }
            g_Minigame.pP_stateFrames[i]--;
            if (g_Minigame.pP_stateFrames[i] <= 0) {
                fielder->pos.x = pP_fielderStartPositions[g_Minigame.pP_goalIndex[i]].x;
                fielder->pos.y = pP_fielderStartPositions[g_Minigame.pP_goalIndex[i]].y;
                fielder->pos.z = pP_fielderStartPositions[g_Minigame.pP_goalIndex[i]].z;
                g_Minigame.pP_hitState[i] = PP_HIT_STATE_NONE;
                g_Minigame.pP_playerState[i] = PP_CROUCH_STATE_CROUCHED;
                fielder->actionYOffset = pP_standYOffsets[0];
            }
        } else if (g_Minigame.pP_swingFrames[i] >= 0) {
            int swing;
            g_Minigame.pP_swingFrames[i]++;
            swing = LERPToNewRange_Float(g_Minigame.pP_hitCount[i], 0, pP_frameConsts[VIDEO_RATE][19], pP_frameConsts[VIDEO_RATE][2], pP_frameConsts[VIDEO_RATE][3]);
            if (g_Minigame.pP_swingFrames[i] == pP_frameConsts[VIDEO_RATE][4]) {
                pP_ReleaseThrow(i);
                g_Minigame.pP_heldBalls[i][0] = -1;
            } else if (g_Minigame.pP_swingFrames[i] >= swing) {
                g_Minigame.pP_swingFrames[i] = -1;
                g_Minigame.pP_throwDirection[i] = -1;
            }
        } else {
            pressed = input->newButtonInput;
            if (pressed & INPUT_BUTTON_B) {
                if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
                    continue;
                }
                g_Minigame.pP_throwDirection[i] = PP_THROW_DIRECTION_PLAYER;
            } else if (pressed & INPUT_BUTTON_A) {
                if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
                    continue;
                }
                if (input->controlStickAngle >= ANGLE4K(315) || (input->buttonInput & INPUT_BUTTON_RIGHT)) {
                    g_Minigame.pP_throwDirection[i] = PP_THROW_DIRECTION_RIGHT;
                } else if (input->controlStickAngle >= ANGLE4K(225)) {
                    continue;
                } else if (input->controlStickAngle >= ANGLE4K(135) || (input->buttonInput & INPUT_BUTTON_LEFT)) {
                    g_Minigame.pP_throwDirection[i] = PP_THROW_DIRECTION_LEFT;
                } else if (input->controlStickAngle >= ANGLE4K(45) || (input->buttonInput & INPUT_BUTTON_UP)) {
                    g_Minigame.pP_throwDirection[i] = PP_THROW_DIRECTION_UP;
                } else if (input->controlStickAngle < 0 && (input->buttonInput & INPUT_BUTTON_RIGHT) == 0) {
                    continue;
                } else {
                    g_Minigame.pP_throwDirection[i] = PP_THROW_DIRECTION_RIGHT;
                }
            } else {
                goto check_down; // moving the block here changes the code
            }

            target = g_Minigame.pP_heldBalls[i][0];
            if (g_Minigame.pP_ballKind[target] != PP_BALL_KIND_BOMB || g_Minigame.pP_throwDirection[i] != PP_THROW_DIRECTION_PLAYER) {
                g_Minigame.pP_ballTarget[target] = g_Minigame.pP_throwDirection[i];
                fielder->throwTarget.x = pP_spawnerPositions.points[g_Minigame.pP_ballTarget[target]][1].x;
                fielder->throwTarget.y = pP_spawnerPositions.points[g_Minigame.pP_ballTarget[target]][1].y;
                fielder->throwTarget.z = pP_spawnerPositions.points[g_Minigame.pP_ballTarget[target]][1].z;
            } else {
                for (k = 0, count = 0; k < PP_PLAYER_COUNT; k++) {
                    if (k != i) {
                        order[count] = k;
                        count++;
                    }
                }
                for (k = 0; k < PP_PLAYER_COUNT - 2; k++) {
                    for (a = k + 1; a < PP_PLAYER_COUNT - 1; a++) {
                        if (g_Minigame.miniGameCurrentPoints[order[k]] < g_Minigame.miniGameCurrentPoints[order[a]]) {
                            swap = order[k];
                            order[k] = order[a];
                            order[a] = swap;
                        }
                    }
                }
                choice = rand() % 100;
                for (a = 0; a < PP_PLAYER_COUNT - 1; a++) {
                    choice -= pP_opponentRankWeights[a];
                    if (choice < 0) {
                        choice = order[a];
                        break;
                    }
                }
                direction = __abs(choice - i) / (choice - i);
                g_Minigame.pP_ballTarget[target] = -1 - choice;
                fielder->throwTarget.x = pP_fielderStartPositions[choice].x + 1.5 * direction;
                fielder->throwTarget.y = 0.0f;
                fielder->throwTarget.z = pP_fielderStartPositions[choice].z;
            }
            g_Minigame.pP_throwBall[i] = g_Minigame.pP_heldBalls[i][0];
            g_Minigame.pP_ballState[target] = PP_BALL_STATE_THROW_AT_PIRANHA;
            g_Minigame.pP_swingFrames[i] = 0;
            if (g_Minigame.pP_throwDirection[i] == PP_THROW_DIRECTION_PLAYER) {
                g_Minigame.pP_ballState[target] = PP_BALL_STATE_THROW_AT_PLAYER;
            }
            fielder->desiredMovementDirection = game_atan2(fielder->throwTarget.x - fielder->pos.x, fielder->throwTarget.z - fielder->pos.z);
            continue;
        check_down:
            if (input->buttonInput & INPUT_BUTTON_DOWN) {
                g_Minigame.pP_playerState[i] = PP_CROUCH_STATE_CROUCHING;
                g_Minigame.pP_downFrames[i] = 0;
                callSfx(SFX_MINI_PIRANHA_CROUCH);
            }
        }
    }
}

// .text:0x00144ADC size:0x1DC mapped:0x80783B70
void pP_UpdateCrouch(int p) {
    InMemFielder* fielder;
    InputStruct* input;
    f32 delta;

    input = &g_Controls[(s8)g_Minigame.playerSlots.characterIndex[p]];
    fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[p]];

    if (g_Minigame.playerSlots.aiControlledInd[p] != 0) {
        input = &g_Minigame.aiInputs[(s8)g_Minigame.playerSlots.characterIndex[p]];
    }
    SATURATING_INCREMENT(g_Minigame.pP_downFrames[p]);
    switch (g_Minigame.pP_playerState[p]) {
        case PP_CROUCH_STATE_CROUCHING:
            delta = pP_standYOffsets[0] - pP_standYOffsets[1];
            fielder->actionYOffset = delta * ((f32)g_Minigame.pP_downFrames[p] / (f32)pP_frameConsts[VIDEO_RATE][16]) + pP_standYOffsets[1];
            if (g_Minigame.pP_downFrames[p] >= pP_frameConsts[VIDEO_RATE][16]) {
                g_Minigame.pP_playerState[p] = PP_CROUCH_STATE_CROUCHED;
                g_Minigame.pP_downFrames[p] = 0;
            }
            break;
        case PP_CROUCH_STATE_CROUCHED:
            if (!(input->buttonInput & INPUT_BUTTON_DOWN)) {
                g_Minigame.pP_playerState[p] = PP_CROUCH_STATE_STANDING_UP;
                g_Minigame.pP_downFrames[p] = 0;
            }
            break;
        case PP_CROUCH_STATE_STANDING_UP:
            delta = pP_standYOffsets[1] - pP_standYOffsets[0];
            fielder->actionYOffset = delta * ((f32)g_Minigame.pP_downFrames[p] / (f32)pP_frameConsts[VIDEO_RATE][16]) + pP_standYOffsets[0];
            if (g_Minigame.pP_downFrames[p] >= pP_frameConsts[VIDEO_RATE][16]) {
                g_Minigame.pP_playerState[p] = PP_CROUCH_STATE_STANDING;
                g_Minigame.pP_downFrames[p] = 0;
            }
            break;
    }
}

// .text:0x0014471C size:0x3C0 mapped:0x807837B0
void pP_ReleaseThrow(int p) {
    InMemFielder* fielder = &g_Fielders[(s8)g_Minigame.playerSlots.fielderIndex[p]];
    int character = g_Minigame.playerSlots.characterIndex[p];
    int target = g_Minigame.pP_throwBall[p];
    VecXYZ pos;

    if (fielder->CharID == CHAR_ID_PETEY) {
        getCharacterPartPosition(character, 9, &pos);
    } else if (fielder->throwingHandedness == 0) {
        getCharacterPartPosition(character, PART_RIGHT_HAND, &pos);
    } else {
        getCharacterPartPosition(character, PART_LEFT_HAND, &pos);
    }
    g_Minigame.pP_ballPos[target].x = pos.x;
    g_Minigame.pP_ballPos[target].y = -pos.y;
    g_Minigame.pP_ballPos[target].z = pos.z;
    pos.x = fielder->throwTarget.x - g_Minigame.pP_ballPos[target].x;
    pos.y = fielder->throwTarget.y - g_Minigame.pP_ballPos[target].y;
    pos.z = fielder->throwTarget.z - g_Minigame.pP_ballPos[target].z;
    if (g_Minigame.pP_ballState[target] == PP_BALL_STATE_THROW_AT_PLAYER) {
        if (g_Minigame.pP_ballKind[target] != PP_BALL_KIND_BOMB) {
            f32 dist = dolsqrtf2(SQ(pos.x) + SQ(pos.z));
            f32 scale;
            if (p == 0 || p == 3) {
                scale = pP_ballPhysicsConsts[VIDEO_RATE][8] / dist;
            } else {
                scale = pP_ballPhysicsConsts[VIDEO_RATE][9] / dist;
            }
            PP_BALL_VEL(target).x = pos.x * scale;
            PP_BALL_VEL(target).z = pos.z * scale;
            PP_BALL_VEL(target).y = pP_ballPhysicsConsts[VIDEO_RATE][10];
        } else {
            PP_BALL_VEL(target).x = (fielder->throwTarget.x - g_Minigame.pP_ballPos[target].x) / (pP_frameConsts[VIDEO_RATE][23] + 10);
            PP_BALL_VEL(target).z = (fielder->throwTarget.z - g_Minigame.pP_ballPos[target].z) / (pP_frameConsts[VIDEO_RATE][23] + 10);
            PP_BALL_VEL(target).y = (-pP_ballPhysicsConsts[VIDEO_RATE][11] * (pP_frameConsts[VIDEO_RATE][23] + 10)) / 2.0f;
        }
        g_Minigame.pP_ballState[target] = PP_BALL_STATE_LOBBED;
    } else {
        f32 frames = (f32)LERPToNewRange_Float(fielder->throwingArm, 0, 100, pP_throwFramesRange[VIDEO_RATE][0], pP_throwFramesRange[VIDEO_RATE][1]);
        PP_BALL_VEL(target).x = pos.x / frames;
        PP_BALL_VEL(target).y = pos.y / frames;
        PP_BALL_VEL(target).z = pos.z / frames;
        g_Minigame.pP_ballState[target] = PP_BALL_STATE_FLYING;
    }
    g_Minigame.pP_ballFrames[target] = 0;
    if (g_Minigame.pP_ballKind[target] == PP_BALL_KIND_BOMB) {
        callSfx(SFX_MINI_BOMB_THROW);
    }
}

// .text:0x0014443C size:0x2E0 mapped:0x807834D0
void pP_UpdatePiranhas(void) {
    f32 delta;
    int k;

    pP_ScheduleBigPiranha();
    for (k = 0; k < PP_SPAWNER_COUNT; k++) {
        PPSpawner* sp = PP_SPAWNER(k);
        SATURATING_INCREMENT(sp->framesSinceAppeared);
        SATURATING_INCREMENT(sp->modeFrames);
        if (sp->framesSinceHit != 0) {
            SATURATING_INCREMENT(sp->framesSinceHit);
        }
        if (sp->mode == PP_SPAWNER_MODE_HIDDEN) {
            pP_UpdateHiddenPiranha(k);
        } else if (sp->mode == PP_SPAWNER_MODE_EMERGING) {
            sp->modeTimer--;
            delta = pP_spawnerYRanges[sp->isBig * 2 + 1] - pP_spawnerYRanges[sp->isBig * 2];
            sp->pos.y = delta * ((f32)sp->modeFrames / (f32)pP_frameConsts[VIDEO_RATE][5]) + pP_spawnerYRanges[sp->isBig * 2];
            if (sp->modeTimer <= 0) {
                sp->mode = PP_SPAWNER_MODE_ACTIVE;
                sp->modeFrames = 0;
            }
        } else if (sp->mode == PP_SPAWNER_MODE_ACTIVE) {
            ppRetractActiveSpawners();
            pP_PiranhaSpit(k);
        } else if (sp->mode == PP_SPAWNER_MODE_RETRACTING) {
            // BUG: starts from the hidden height, not the raised one, so the plant drops at once.
            delta = pP_spawnerYRanges[sp->isBig * 2] - pP_spawnerYRanges[sp->isBig * 2 + 1];
            sp->pos.y = delta * ((f32)sp->modeFrames / (f32)pP_frameConsts[VIDEO_RATE][6]) + pP_spawnerYRanges[sp->isBig * 2];
            if (sp->modeFrames >= pP_frameConsts[VIDEO_RATE][6]) {
                sp->mode = PP_SPAWNER_MODE_HIDDEN;
                sp->modeFrames = 0;
                g_Minigame.pP_holeUsedInd[sp->kind] = 0;
                if (g_Minigame.pP_bigPiranhaActiveInd != 0) {
                    g_Minigame.pP_bigPiranhaActiveInd = 0;
                }
            }
        } else if (sp->mode == PP_SPAWNER_MODE_DEFEATED) {
            if (sp->modeTimer != 0) {
                sp->modeTimer--;
            }
            if (sp->modeFrames >= pP_frameConsts[VIDEO_RATE][8]) {
                sp->mode = PP_SPAWNER_MODE_HIDDEN;
                sp->modeFrames = 0;
            }
        }
    }
}

// .text:0x0014423C size:0x200 mapped:0x807832D0
void pP_ScheduleBigPiranha(void) {
    int low;
    int high;
    int k;

    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        return;
    }
    if (g_Minigame.pP_bigPiranhaActiveInd != 0) {
        PPSpawner* sp = PP_SPAWNER(1);
        if (sp->mode != PP_SPAWNER_MODE_ACTIVE) {
            return;
        }
        if (sp->framesSinceAppeared < pP_bigPiranhaTimes[g_Minigame.soloMinigameDifficulty][g_Minigame.pP_bigPiranhasSpawned * 3 - 1] * MINIGAME_FRAMES_PER_SECOND) {
            return;
        }
        sp->mode = PP_SPAWNER_MODE_RETRACTING;
        sp->spitPendingInd = 0;
        sp->modeFrames = 0;
        return;
    }
    if (g_Minigame.pP_bigPiranhasSpawned >= 2) {
        return;
    }
    if (g_Minigame.multiPlayerInd == 0) {
        low = pP_bigPiranhaTimes[g_Minigame.soloMinigameDifficulty][g_Minigame.pP_bigPiranhasSpawned * 3] * MINIGAME_FRAMES_PER_SECOND;
        high = pP_bigPiranhaTimes[g_Minigame.soloMinigameDifficulty][g_Minigame.pP_bigPiranhasSpawned * 3 + 1] * MINIGAME_FRAMES_PER_SECOND;
    } else {
        low = pP_bigPiranhaTimes[MINIGAME_TABLE_ROW_MULTIPLAYER][g_Minigame.pP_bigPiranhasSpawned * 3] * MINIGAME_FRAMES_PER_SECOND;
        high = pP_bigPiranhaTimes[MINIGAME_TABLE_ROW_MULTIPLAYER][g_Minigame.pP_bigPiranhasSpawned * 3 + 1] * MINIGAME_FRAMES_PER_SECOND;
    }
    if (g_Minigame.minigameElapsedFrames < low || g_Minigame.minigameElapsedFrames > high) {
        g_Minigame.pP_bigPiranhaPendingState = 0;
        return;
    }
    for (k = 0; k < PP_SPAWNER_COUNT; k++) {
        if (PP_SPAWNER(k)->mode != PP_SPAWNER_MODE_HIDDEN) {
            break;
        }
    }
    if (k < PP_SPAWNER_COUNT) {
        if (g_Minigame.pP_bigPiranhaPendingState != 0) {
            return;
        }
        g_Minigame.pP_bigPiranhaPendingState = 2;
        return;
    }
    {
        PPSpawner* sp = PP_SPAWNER(1);
        sp->mode = PP_SPAWNER_MODE_EMERGING;
        sp->isBig = TRUE;
        sp->kind = PP_PIRANHA_KIND_ANY_BALL;
        sp->hitsLeft = pP_hitsRequiredByKind[g_Minigame.pP_bigPiranhasSpawned + 4];
        sp->framesSinceAppeared = 0;
        sp->modeFrames = 0;
        sp->modeTimer = pP_frameConsts[VIDEO_RATE][5];
        sp->bigSpitFrames = 0;
        sp->spitPendingInd = 0;
        sp->pos.y = pP_spawnerYRanges[3];
        sp->queue[0] = -1;
        sp->queue[1] = -1;
        sp->queue[2] = -1;
        sp->queue[3] = -1;
        g_Minigame.pP_bigPiranhaActiveInd = TRUE;
        g_Minigame.pP_bigPiranhaPendingState = 0;
        g_Minigame.pP_bigPiranhasSpawned++;
    }
}

// .text:0x0014402C size:0x210 mapped:0x807830C0
void pP_UpdateHiddenPiranha(int idx) {
    int free[PP_BALL_COLOUR_COUNT];
    int* freeEnd;
    int freeCount;
    int k;

    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Minigame.pP_spawners[idx].modeTimer < 0) {
            g_Minigame.pP_spawners[idx].modeTimer = RandomInt_Game_Range(pP_spawnDelayRange[VIDEO_RATE][0], pP_spawnDelayRange[VIDEO_RATE][1]);
        } else if (g_Minigame.pP_bigPiranhaActiveInd == 0 && g_Minigame.pP_bigPiranhaPendingState == 0) {
            g_Minigame.pP_spawners[idx].modeTimer--;
            if (g_Minigame.pP_spawners[idx].modeTimer == 0) {
                freeEnd = free;
                for (k = 0, freeCount = 0; k < PP_BALL_COLOUR_COUNT; k++) {
                    if (g_Minigame.pP_holeUsedInd[k] == 0) {
                        *freeEnd++ = k;
                        freeCount++;
                    }
                }
                g_Minigame.pP_spawners[idx].kind = free[RandomInt_Sim(freeCount)];
                g_Minigame.pP_holeUsedInd[g_Minigame.pP_spawners[idx].kind] = TRUE;
                g_Minigame.pP_spawners[idx].hitsLeft = pP_hitsRequiredByKind[g_Minigame.pP_spawners[idx].kind];
                g_Minigame.pP_spawners[idx].modeTimer = pP_frameConsts[VIDEO_RATE][5];
                g_Minigame.pP_spawners[idx].framesSinceAppeared = 0;
                g_Minigame.pP_spawners[idx].modeFrames = 0;
                g_Minigame.pP_spawners[idx].framesSinceHit = 0;
                g_Minigame.pP_spawners[idx].mode = PP_SPAWNER_MODE_EMERGING;
                g_Minigame.pP_spawners[idx].isBig = 0;
                g_Minigame.pP_spawners[idx].pos.y = pP_spawnerYRanges[1];
                // BUG: adds the lower limit twice. Nothing reads the result.
                g_Minigame.pP_spawners[idx]._22 = lbl_3_data_21E04[VIDEO_RATE][0] + RandomInt_Game_Range(lbl_3_data_21E04[VIDEO_RATE][0], lbl_3_data_21E04[VIDEO_RATE][1]);
                g_Minigame.pP_spawners[idx]._24 = g_Minigame.pP_spawners[idx]._22;
                g_Minigame.pP_spawners[idx].targetFielder = -1;
                g_Minigame.pP_spawners[idx]._14 = 0.0f;
                g_Minigame.pP_spawners[idx]._0C = 0.0f;
                g_Minigame.pP_spawners[idx].angle = pP_piranhaRestAngles[idx];
            }
        }
    }
}

// .text:0x00143FAC size:0x80 mapped:0x80783040
void pP_UpdateActivePiranha(int idx) {
    int i;

    if (g_Minigame.pP_bigPiranhaPendingState == 2) {
        for (i = 0; i < PP_SPAWNER_COUNT; i++) {
            PPSpawner* sp = PP_SPAWNER(i);
            if (sp->mode == PP_SPAWNER_MODE_ACTIVE) {
                sp->mode = PP_SPAWNER_MODE_RETRACTING;
                sp->modeFrames = 0;
            }
        }
    }
    pP_PiranhaSpit(idx);
}

// .text:0x001439EC size:0x5C0 mapped:0x80782A80
void pP_PiranhaSpit(int idx) {
    PPSpawner* sp = PP_SPAWNER(idx);

    if (sp->isBig != 0) {
        sp->bigSpitFrames++;
        if (sp->bigSpitFrames == 1) {
            sp->spitPendingInd = 0;
        }
        if (sp->bigSpitFrames >= pP_frameConsts[VIDEO_RATE][12]) {
            int i;
            sp->bigSpitFrames = 0;
            for (i = 0; i < PP_PLAYER_COUNT; i++) {
                pP_SpawnProjectile(idx, i);
                callSfx(SFX_MINI_PIRANHA_SPIT);
            }
            sp->spitPendingInd = 1;
        }
    } else if (sp->spitPendingInd != 0) {
        sp->spitWindupFrames++;
        if (sp->spitWindupFrames == pP_frameConsts[VIDEO_RATE][13]) {
            pP_SpawnProjectile(idx, sp->queue[0]);
            sp->targetFielder = -1;
            sp->queue[0] = sp->queue[1];
            sp->queue[1] = sp->queue[2];
            sp->queue[2] = sp->queue[3];
            sp->queue[3] = -1;
            if (sp->queue[0] < 0) {
                sp->spitPendingInd = 0;
            }
            sp->spitWindupFrames = 0;
            callSfx(SFX_MINI_PIRANHA_SPIT);
        }
    }
}

// .text:0x00143770 size:0x27C mapped:0x80782804
static inline f32 ppAimAngle(f32 cosine) {
    return acos((f64)cosine);
}

BOOL pP_PiranhaAimAtPlayer(PPSpawner* sp) {
    int preferred[PP_PLAYER_COUNT];
    int fallback[PP_PLAYER_COUNT];
    Vec toFielder;
    Vec forward = ppForward();
    int preferredCount;
    int fallbackCount;
    f32 angle;

    if (sp->spitPendingInd == 0) {
        int* list;
        int* count;
        int i;

        for (i = 0; i < PP_PLAYER_COUNT; i++) {
            preferred[i] = -1;
        }
        preferredCount = 0;
        fallbackCount = 0;
        for (i = 0; i < PP_PLAYER_COUNT; i++) {
            if (g_Minigame.pP_hitState[i] == PP_HIT_STATE_NONE) {
                if (g_Minigame.pP_targetedInd[i] == 0) {
                    preferred[preferredCount] = i;
                    preferredCount++;
                }
                fallback[i] = i;
                fallbackCount++;
            }
        }
        if (preferredCount == 0) {
            if (fallbackCount == 0) {
                for (fallbackCount = 0; fallbackCount < PP_PLAYER_COUNT; fallbackCount++) {
                    fallback[fallbackCount] = fallbackCount;
                }
            }
            list = fallback;
            count = &fallbackCount;
        } else {
            list = preferred;
            count = &preferredCount;
        }
        sp->targetPlayer = list[RandomInt_Sim(*count)];
        sp->targetFielder = g_Minigame.playerSlots.fielderIndex[sp->targetPlayer];
        g_Minigame.pP_targetedInd[sp->targetPlayer] = TRUE;
    } else {
        sp->targetFielder = g_Minigame.playerSlots.fielderIndex[sp->queue[0]];
    }
    PSVECSubtract((Vec*)&g_Fielders[sp->targetFielder].pos, (Vec*)sp, &toFielder);
    toFielder.y = 0.0f;
    if (PSVECMag(&toFielder)) {
        PSVECNormalize(&toFielder, &toFielder);
    }
    angle = ppAimAngle(PSVECDotProduct(&toFielder, &forward));
    if (toFielder.x < 0.0f) {
        angle = 360.0 * 0.017453292f - angle;
    }
    sp->angle = -angle;
    return TRUE;
}

// .text:0x00143714 size:0x5C mapped:0x807827A8
void pP_UpdateProjectiles(void) {
    int i;

    for (i = 0; i < PP_PROJECTILE_COUNT; i++) {
        if (PP_PROJECTILE(i)->state != PP_PROJECTILE_STATE_FREE) {
            pP_UpdateProjectile(i);
        }
    }
}

// .text:0x00143358 size:0x3BC mapped:0x807823EC
void pP_UpdateProjectile(int idx) {
    PPProjectile* obj = PP_PROJECTILE(idx);
    InMemFielder* fielder;
    Vec dir;
    f32 dx;
    f32 dz;
    f32 xx;
    f32 zz;
    f32 dist;
    int i;

    obj->frames++;
    if (obj->frames > pP_frameConsts[VIDEO_RATE][10]) {
        obj->state = PP_PROJECTILE_STATE_FREE;
        return;
    }
    obj->pos.x += obj->vel.x;
    obj->pos.y += obj->vel.y;
    obj->pos.z += obj->vel.z;
    if (obj->state == PP_PROJECTILE_STATE_LOBBED) {
        obj->vel.y += obj->gravity;
    }
    if (obj->pos.y < pP_ballPhysicsConsts[VIDEO_RATE][13]) {
        if (obj->pos.z < 0.0f) {
            if (obj->state == PP_PROJECTILE_STATE_LOBBED) {
                g_Minigame.pP_targetedInd[obj->targetPlayer] = 0;
            }
            obj->state = PP_PROJECTILE_STATE_FREE;
            return;
        }
        obj->vel.y = -obj->vel.y;
    }
    for (i = 0; i < PP_PLAYER_COUNT; i++) {
        s8 fielderIndex = g_Minigame.playerSlots.fielderIndex[i];
        if (fielderIndex < 0) {
            continue;
        }
        fielder = &g_Fielders[fielderIndex];
        if (g_Minigame.pP_playerState[i] != PP_CROUCH_STATE_STANDING) {
            continue;
        }
        dx = obj->pos.x - fielder->pos.x;
        dz = obj->pos.z - fielder->pos.z;
        xx = dx * dx;
        zz = dz * dz;
        dist = dolsqrtf2(xx + zz);
        if (fielderHitRadius_ByWeight[fielder->Weight] + pP_ballPhysicsConsts[VIDEO_RATE][2] > dist) {
            Vec unusedDir = {0.0f, 0.0f, -1.0f};
            if (obj->state == PP_PROJECTILE_STATE_LOBBED) {
                g_Minigame.pP_targetedInd[obj->targetPlayer] = 0;
            }
            obj->state = PP_PROJECTILE_STATE_FREE;
            if (g_Minigame.pP_hitState[i] != PP_HIT_STATE_NONE) {
                return;
            }
            g_Minigame.pP_hitState[i] = PP_HIT_STATE_KNOCKED_BACK;
            g_Minigame.pP_stateFrames[i] = pP_frameConsts[VIDEO_RATE][14];
            g_Minigame.pP_hitCount[i] = 0;
            dir.x = obj->vel.x;
            dir.y = 0.0f;
            dir.z = obj->vel.z;
            PSVECNormalize(&dir, &dir);
            fielder->xMovementDir = dir.x;
            fielder->zMovementDir = dir.z;
            fielder->currentVelocity = pP_ballPhysicsConsts[VIDEO_RATE][15];
            g_Minigame.hudPulseInd[i] = TRUE;
            rumblePlayer(g_Minigame.playerSlots.characterIndex[i], 2);
            // BUG: never false for a u8, as in pP_UpdateThrownBall.
            if (g_Minigame.pP_timesHit[i] < 0xFFFE) {
                g_Minigame.pP_timesHit[i]++;
            } else {
                g_Minigame.pP_timesHit[i] = 0xFF;
            }
            return;
        }
    }
}

// .text:0x001430D0 size:0x288 mapped:0x80782164
void pP_SpawnProjectile(int spawnerIndex, int owner) {
    PPProjectile* obj;
    int j;

    for (j = 0; j < PP_PROJECTILE_COUNT; j++) {
        if (PP_PROJECTILE(j)->state == PP_PROJECTILE_STATE_FREE) {
            break;
        }
    }
    if (j < PP_PROJECTILE_COUNT) {
        InMemFielder* fielder;
        f32 yOffset;
        f32 scaled;
        f32 dx;
        f32 dy;
        f32 dz;
        obj = PP_PROJECTILE(j);
        mm_GetPiranhaSpitPos(spawnerIndex, &obj->pos);
        fielder = &g_Fielders[(s8)g_Minigame.playerSlots.fielderIndex[owner]];
        dx = pP_fielderStartPositions[g_Minigame.pP_goalIndex[owner]].x - obj->pos.x;
        dy = pP_fielderStartPositions[g_Minigame.pP_goalIndex[owner]].y - obj->pos.y;
        dz = pP_fielderStartPositions[g_Minigame.pP_goalIndex[owner]].z - obj->pos.z;
        scaled = 0.01f * ((f32)characterHeightsCm[fielder->CharID] * charSizeMultipliers[fielder->CharID][0]);
        yOffset = pP_standYOffsets[1] + scaled;
        dy += yOffset;
        obj->vel.x = dx / (f32)pP_frameConsts[VIDEO_RATE][21];
        obj->vel.y = dy / (f32)pP_frameConsts[VIDEO_RATE][21];
        obj->vel.z = dz / (f32)pP_frameConsts[VIDEO_RATE][21];
        obj->state = PP_PROJECTILE_STATE_STRAIGHT;
        obj->frames = 0;
        obj->targetPlayer = owner;
        minigameTrail_setPoint(j, obj->pos.x, -obj->pos.y, obj->pos.z);
    }
}

// .text:0x00142DB4 size:0x31C mapped:0x80781E48
void pP_SpawnLobbedProjectile(int idx) {
    PPSpawner* sp = PP_SPAWNER(idx);
    PPProjectile* obj;
    int j;

    for (j = 0; j < PP_PROJECTILE_COUNT; j++) {
        if (PP_PROJECTILE(j)->state == PP_PROJECTILE_STATE_FREE) {
            break;
        }
    }
    if (j < PP_PROJECTILE_COUNT) {
        InMemFielder* fielder;
        f32 yOffset;
        f32 scaled;
        f32 dx;
        f32 dy;
        f32 dz;
        obj = PP_PROJECTILE(j);
        if (sp->isBig != 0) {
            obj->pos.x = pP_spawnerPositions.points[idx][3].x;
            obj->pos.y = pP_spawnerPositions.points[idx][3].y;
            obj->pos.z = pP_spawnerPositions.points[idx][3].z;
        } else {
            obj->pos.x = pP_spawnerPositions.points[idx][2].x;
            obj->pos.y = pP_spawnerPositions.points[idx][2].y;
            obj->pos.z = pP_spawnerPositions.points[idx][2].z;
        }
        obj->_22 = sp->targetPlayer;
        fielder = &g_Fielders[sp->targetFielder];
        obj->targetPlayer = sp->targetPlayer;
        dx = pP_fielderStartPositions[g_Minigame.pP_goalIndex[sp->targetPlayer]].x - obj->pos.x;
        dy = pP_fielderStartPositions[g_Minigame.pP_goalIndex[sp->targetPlayer]].y - obj->pos.y;
        dz = pP_fielderStartPositions[g_Minigame.pP_goalIndex[sp->targetPlayer]].z - obj->pos.z;
        scaled = 0.01f * ((f32)characterHeightsCm[fielder->CharID] * charSizeMultipliers[fielder->CharID][0]);
        yOffset = pP_standYOffsets[1] + scaled;
        dy += yOffset;
        obj->vel.x = dx / (f32)pP_frameConsts[VIDEO_RATE][22];
        obj->vel.y = dy / (f32)pP_frameConsts[VIDEO_RATE][22];
        obj->vel.z = dz / (f32)pP_frameConsts[VIDEO_RATE][22];
        obj->gravity = 0.0f;
        obj->state = PP_PROJECTILE_STATE_LOBBED;
        obj->frames = 0;
        minigameTrail_setPoint(j, obj->pos.x, -obj->pos.y, obj->pos.z);
    }
}

// .text:0x00142CA8 size:0x10C mapped:0x80781D3C
void pP_TallyScores(void) {
    int i;
    int j;

    for (i = 0; i < PP_PLAYER_COUNT; i++) {
        for (j = 0; j < (s32)PP_SCORE_ENTRY_COUNT; j++) {
            g_Minigame.miniGameCurrentPoints[i] += g_Minigame.pP_scoreEntries[i][j];
            g_Minigame.pP_scoreEntries[i][j] = 0;
        }
        g_Minigame.pP_scoreEntryCount[i] = 0;
    }
}

// .text:0x00142C18 size:0x90 mapped:0x80781CAC
void pP_InitAI(void) {
    PPAI* players = g_Minigame.pP_ai;
    PPAI* ai;
    s8 i;

    memset(&g_Minigame.aiInputs, 0, 0x78);
    i = 0;
    do {
        u8 aiStrength;
        ai = &players[i];
        aiStrength = g_Minigame.playerSlots.aiStrength[i];
        ai->selection = 1; // spawner index (the plant up, index 1), not a throw direction
        ai->timer = RandomInt_Game_Range(pP_aiActionDelayRanges[VIDEO_RATE][aiStrength][0], pP_aiActionDelayRanges[VIDEO_RATE][aiStrength][1]);
    } while (++i < PP_PLAYER_COUNT);
}

// .text:0x001428F0 size:0x328 mapped:0x80781984
u8 pP_AIThrow(s8 slot, u8 force) {
    int index = slot;
    PPAI* players = g_Minigame.pP_ai;
    PPAI* ai;
    s8 character;
    u8 aiStrength;
    s8 target;
    s8 found;
    s8 selection;
    s8 i;
    u8 hit;
    s8 count;
    u8 targetKind;

    found = -1;
    hit = FALSE;
    count = 0;
    ai = &players[index];
    selection = ai->selection;
    character = g_Minigame.playerSlots.characterIndex[slot];
    aiStrength = g_Minigame.playerSlots.aiStrength[slot];
    if (g_Minigame.pP_ai[slot].timer >= 0) {
        ai->timer--;
    }
    target = g_Minigame.pP_heldBalls[slot][0];
    if (target < 0) {
        return FALSE;
    }
    i = 0;
    do {
        if (g_Minigame.pP_spawners[i].mode == PP_SPAWNER_MODE_ACTIVE) {
            count++;
            // BUG: looks at the selected plant on every pass, not at plant i.
            if (g_Minigame.pP_spawners[selection].kind == PP_PIRANHA_KIND_ANY_BALL) {
                found = i;
                break;
            }
        }
        i++;
    } while (i < PP_SPAWNER_COUNT);
    if (found < 0 && ai->timer >= 0 && !force) {
        return FALSE;
    }
    targetKind = g_Minigame.pP_ballKind[target];
    if (!(targetKind == PP_BALL_KIND_BOMB && (count == 0 || RandomInt_Game(100) < pP_aiBombPlayerChance[aiStrength]))) {
        if (count == 0) {
            return FALSE;
        }
        if (RandomInt_Game(100) < pP_aiAnyThrowChance[aiStrength]) {
            hit = TRUE;
        }
        if (!hit) {
            if (g_Minigame.pP_spawners[selection].mode == PP_SPAWNER_MODE_ACTIVE) {
                u8 kind = g_Minigame.pP_spawners[selection].kind;
                if (targetKind == kind || targetKind == PP_BALL_KIND_BOMB || kind == PP_PIRANHA_KIND_ANY_BALL) {
                    hit = TRUE;
                }
            }
        }
        if (!hit) {
            i = 0;
            do {
                if (g_Minigame.pP_spawners[i].mode == PP_SPAWNER_MODE_ACTIVE) {
                    u8 kind = g_Minigame.pP_spawners[i].kind;
                    if (targetKind == kind || targetKind == PP_BALL_KIND_BOMB || kind == PP_PIRANHA_KIND_ANY_BALL) {
                        selection = i;
                        hit = TRUE;
                        break;
                    }
                }
                i++;
            } while (i < PP_SPAWNER_COUNT);
        }
    }
    if (hit) {
        switch (selection) {
            case PP_THROW_DIRECTION_RIGHT:
                g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A | INPUT_BUTTON_RIGHT;
                g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A | INPUT_BUTTON_RIGHT;
                break;
            case PP_THROW_DIRECTION_UP:
                g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A | INPUT_BUTTON_UP;
                g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A | INPUT_BUTTON_UP;
                break;
            case PP_THROW_DIRECTION_LEFT:
                g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A | INPUT_BUTTON_LEFT;
                g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A | INPUT_BUTTON_LEFT;
                break;
        }
        ai->selection = selection;
    } else {
        g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_B;
        g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_B;
    }
    ai->timer = RandomInt_Game_Range(pP_aiActionDelayRanges[VIDEO_RATE][aiStrength][0], pP_aiActionDelayRanges[VIDEO_RATE][aiStrength][1]);
    return TRUE;
}

// .text:0x00142570 size:0x380 mapped:0x80781604
int pP_AIFramesUntilHit(s8 slot) {
    int best;
    InMemFielder* fielder;
    u8 found;
    PPProjectile* obj;
    int frames;
    s8 i;
    f32 speed;
    f32 dx;
    f32 dz;
    f32 reach;
    f32 dist;

    fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[slot]];
    reach = fielderHitRadius_ByWeight[fielder->Weight] + pP_ballPhysicsConsts[VIDEO_RATE][2];
    best = 10000;
    found = FALSE;
    i = 0;
    do {
        obj = PP_PROJECTILE(i);
        if (obj->state != PP_PROJECTILE_STATE_FREE) {
            dx = fielder->pos.x - obj->pos.x;
            dz = fielder->pos.z - obj->pos.z;
            dist = dolsqrtf2(dx * dx + dz * dz);
            if (dist < reach) {
                return 0;
            }
            dx /= dist;
            dz /= dist;
            speed = dolsqrtf2(obj->vel.x * obj->vel.x + obj->vel.z * obj->vel.z);
            if (dx * (obj->vel.x / speed) + dz * (obj->vel.z / speed) >= 0.9994f) {
                frames = (int)((dist - reach) / speed);
                if (frames < best) {
                    best = frames;
                }
                found = TRUE;
            }
        }
    } while (++i < PP_PROJECTILE_COUNT);
    i = 0;
    do {
        if (g_Minigame.pP_ballState[i] == PP_BALL_STATE_LOBBED && g_Minigame.pP_ballKind[i] == PP_BALL_KIND_BOMB && slot == -1 - g_Minigame.pP_ballTarget[i]) {
            frames = pP_frameConsts[VIDEO_RATE][23] - g_Minigame.pP_ballFrames[i];
            if (frames >= 0) {
                if (frames < best) {
                    best = frames;
                }
                found = TRUE;
            }
        }
    } while (++i < PP_BALL_COUNT);
    return found ? best : -1;
}

// .text:0x00142284 size:0x2EC mapped:0x80781318
// Actions drawn from pP_aiActionWeights when an AI player is choosing (PP_AI_STATE_CHOOSE)
typedef enum _PP_AI_ACTION {
    PP_AI_ACTION_THROW_OR_CROUCH_HIT_SCALED = 0, // throws if the target is past a threshold that grows with hits, else crouches. The scale input range is 0 to pP_frameConsts[19], which is 0, so the threshold is always the end value
    PP_AI_ACTION_THROW_OR_CROUCH_FIXED = 1, // throws if the target is past a fixed threshold, else crouches
    PP_AI_ACTION_CROUCH = 2,
    PP_AI_ACTION_FORCED_THROW = 3, // pP_AIThrow with force set
} PP_AI_ACTION;

void pP_UpdateAI(void) {
    int target[PP_PLAYER_COUNT];
    PPAI* ai = g_Minigame.pP_ai;
    s8 i;

    i = 0;
    do {
        s8 character = g_Minigame.playerSlots.characterIndex[i];
        if (character >= 0 && character < PP_PLAYER_COUNT) {
            target[i] = pP_AIFramesUntilHit(i);
            if (g_Minigame.playerSlots.aiControlledInd[i] != 0) {
                u8 aiStrength;
                memset(&g_Minigame.aiInputs[character], 0, sizeof(InputStruct));
                aiStrength = g_Minigame.playerSlots.aiStrength[i];
                switch (ai[i].state) {
                    case PP_AI_STATE_CHOOSE:
                        if (target[i] >= 0) {
                            switch (RandomIndexFromWeights(pP_aiActionWeights[aiStrength], 4)) {
                                case PP_AI_ACTION_THROW_OR_CROUCH_HIT_SCALED:
                                    if (target[i] > LERPToNewRange_Float(g_Minigame.pP_hitCount[i], 0, pP_frameConsts[VIDEO_RATE][19], pP_frameConsts[VIDEO_RATE][2], pP_frameConsts[VIDEO_RATE][3]) + 3) {
                                        if (pP_AIThrow(i, FALSE)) {
                                            ai[i].state = PP_AI_STATE_THROW;
                                        }
                                    } else {
                                        g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_DOWN;
                                        g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_DOWN;
                                        ai[i].state = PP_AI_STATE_START_CROUCH;
                                    }
                                    break;
                                case PP_AI_ACTION_THROW_OR_CROUCH_FIXED:
                                    if (target[i] > pP_frameConsts[VIDEO_RATE][2] + 3) {
                                        if (pP_AIThrow(i, FALSE)) {
                                            ai[i].state = PP_AI_STATE_THROW;
                                        }
                                    } else {
                                        g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_DOWN;
                                        g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_DOWN;
                                        ai[i].state = PP_AI_STATE_START_CROUCH;
                                    }
                                    break;
                                case PP_AI_ACTION_CROUCH:
                                    g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_DOWN;
                                    g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_DOWN;
                                    ai[i].state = PP_AI_STATE_START_CROUCH;
                                    break;
                                case PP_AI_ACTION_FORCED_THROW:
                                    if (pP_AIThrow(i, TRUE)) {
                                        ai[i].state = PP_AI_STATE_THROW;
                                    }
                                    break;
                            }
                        } else {
                            if (pP_AIThrow(i, FALSE)) {
                                ai[i].state = PP_AI_STATE_THROW;
                            }
                        }
                        break;
                    case PP_AI_STATE_THROW:
                        if (g_Minigame.pP_throwDirection[i] < 0) {
                            ai[i].state = PP_AI_STATE_CHOOSE;
                        }
                        break;
                    case PP_AI_STATE_START_CROUCH:
                        g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_DOWN;
                        if (g_Minigame.pP_playerState[i] != PP_CROUCH_STATE_CROUCHING) {
                            ai[i].state = PP_AI_STATE_CROUCH_HOLD;
                        }
                        break;
                    case PP_AI_STATE_CROUCH_HOLD:
                        if (target[i] >= 0) {
                            g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_DOWN;
                        } else {
                            ai[i].state = PP_AI_STATE_STAND_UP;
                        }
                        break;
                    case PP_AI_STATE_STAND_UP:
                        if (g_Minigame.pP_playerState[i] != PP_CROUCH_STATE_STANDING_UP) {
                            ai[i].state = PP_AI_STATE_CHOOSE;
                        }
                        break;
                }
            }
        } else {
            target[i] = -1;
        }
        i++;
    } while (i < PP_PLAYER_COUNT);
}

// .text:0x0014225C size:0x28 mapped:0x807812F0
void pP_SetPulseTevCallback(void) {
    DOSetTevSetupCallback(pP_PulseTevCallback);
}

static inline s32 ppTexelByteOffset(s32 texel) {
    return texel * 4;
}

// .text:0x00142088 size:0x1D4 mapped:0x8078111C
void pP_InitPulseTexture(void) {
    u32 y;
    u32 x;
    u32 offset;

    for (y = 0; y < 4; y++) {
        for (x = 0; x < 4; x++) {
            offset = ppTexelByteOffset(pP_TiledTexelIndex(x, y, 4));
            if (offset < 32) {
                pP_pulseTexels[offset + 0] = pP_pulseTexels[offset + 2] = 255;
                pP_pulseTexels[offset + 1] = pP_pulseTexels[offset + 3] = 150;
            } else {
                pP_pulseTexels[offset + 0] = pP_pulseTexels[offset + 2] = 0;
                pP_pulseTexels[offset + 1] = pP_pulseTexels[offset + 3] = 0;
            }
        }
    }
    GXInitTexObj(&pP_pulseTexObj, pP_pulseTexels, 4, 4, GX_TF_RGBA8, GX_REPEAT, GX_REPEAT, GX_DISABLE);
    GXInitTexObjLOD(&pP_pulseTexObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_DISABLE, GX_DISABLE, GX_ANISO_1);
    pP_pulseStep = -1;
    pP_pulseFrame = 0;
    pP_pulseDrawCount = 0;
}

// .text:0x00142030 size:0x58 mapped:0x807810C4
s32 pP_TiledTexelIndex(int x, int y, s32 width) {
    return (y / 4) * 4 * width + (x / 4) * 4 * 4 + (y % 4) * 4 + x % 4;
}

static inline u8* ppPulseTexel(s32 x, s32 y, s32 width) {
    return &pP_pulseTexels[pP_TiledTexelIndex(x, y, width)];
}

// .text:0x00141F30 size:0x100 mapped:0x80780FC4
void pP_UpdatePulseTexture(void) {
    int value;
    int i;

    pP_pulseFrame += !g_System.animationsFrozen;
    if ((pP_pulseFrame & 1) == 0) {
        u8* tex = ppPulseTexel(0, 0, 4);
        value = tex[0];
        value += pP_pulseStep * 2;
        if (value > 255) {
            value = 255;
        } else if (value < 0) {
            value = 0;
        }
        for (i = 0; i < 32; i += 2) {
            tex[i] = value;
        }
        DCFlushRange(pP_pulseTexels, 0x40);
        if (value + pP_pulseStep * 2 > 255 || value + pP_pulseStep * 2 < 0) {
            pP_pulseStep *= -1;
        }
    }
}

// .text:0x00141C8C size:0x2A4 mapped:0x80780D20
void pP_PulseTevCallback(struct DODisplayObj* model, GXTevStageID* stage, GXTexCoordID* coord, GXTexMapID* map, u8* nStages, u8* nCoords, Mtx view) {
    Mtx texMtx;
    Mtx postMtx;
    Mtx trans;

    pP_UpdatePulseTexture();
    GXLoadTexObj(&pP_pulseTexObj, *map);
    PSMTXIdentity(texMtx);
    PSMTXScale(postMtx, 0.5f, -0.5f, 0.0f);
    PSMTXTrans(trans, 0.5f, 0.5f, 1.0f);
    PSMTXConcat(trans, postMtx, postMtx);
    GXLoadTexMtxImm(texMtx, GX_TEXMTX0 + *map * 3, GX_MTX3x4);
    GXLoadTexMtxImm(postMtx, GX_PTTEXMTX0 + *map * 3, GX_MTX3x4);
    GXSetTexCoordGen2(*coord, GX_TG_MTX3X4, GX_TG_POS, GX_TEXMTX0 + *map * 3, GX_TRUE, GX_PTTEXMTX0 + *map * 3);
    GXSetTevOrder(*stage, *coord, *map, GX_COLOR_NULL);
    GXSetTevColorIn(*stage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_TEXA, GX_CC_CPREV);
    GXSetTevColorOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
    GXSetTevAlphaIn(*stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
    (*stage)++;
    (*coord)++;
    (*map)++;
    (*nStages)++;
    (*nCoords)++;
    pP_CountPulseDraws();
}

// .text:0x00141C44 size:0x48 mapped:0x80780CD8
void pP_CountPulseDraws(void) {
    pP_pulseDrawCount++;
    if (pP_pulseDrawCount >= 6) {
        pP_pulseDrawCount = 0;
        DOClearTevSetupCallback();
    }
}
