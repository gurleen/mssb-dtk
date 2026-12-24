#define REP_HEADER_DATA_FN getRepHeaderData_starDash
#include "game/minigame/star_dash.h"
#include "game/minigame/kinoko.h"
#include "game/minigame/minigame_effects.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "header_rep_data.h"
#include "game/math/vec_math.h"
#include "game/match_setup/game_logic_types.h"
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
#include "game/match_setup/scene_skip.h"
#include "game/baserunning/runner.h"
#include "game/math/spline.h"
#include "game/ball/ball_physics.h"
#include "game/ball/collision_primitives.h"
#include "game/fielding/fielder.h"
#include "game/minigame/toy_field.h"
#include "game/stadium/stadium_framework.h"
#include "game/stadium/sta_c1.h"
#include "main/effects/dust.h"
#include "main/ui/scene_transition.h"
#include "main/effects/particle_effects.h"
#include "main/system/sub.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "stl/math.h"
#include "main/system/memory_stack.h"
#include "musyx/musyx.h"
#include "main/system/system_state.h"
#include "game/minigame/minigame_framework.h"
#include "game/stadium/sta_c5.h"
#include "game/minigame/minigame_tables.h"
#include "main/system/video_rate.h"
#include "game/match_setup/gameplay_tables.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"
#include "main/system/main.h"

/* MSL declares fabs as an inline function; stl/math.h maps it straight onto the
 * __fabs intrinsic, which allocates registers differently. */
#ifdef __MWERKS__
#undef fabs
static inline f64 fabs(f64 x) {
    return __fabs(x);
}
#endif


typedef struct {
    f32 nx;
    f32 nz;
    f32 d;
} SDSide;

#define SD_PLAYER_COUNT ((int)ARRAY_SIZE(g_Minigame.sD_aiState.ai))
#define SD_COIN_COUNT ((int)ARRAY_SIZE(g_Minigame.coinState))
#define SD_BAG_CAPACITY ((int)ARRAY_SIZE(g_Minigame.sD_coinBag.coin))

#define SD_COUNTER_MAX S16_MAX

/* The fielder controlled by player slot p. */
#define SD_AI_ANGLE(character) g_Minigame.aiInputs[character].controlStickAngle
#define SD_FIELDER(p) g_Fielders[g_Minigame.playerSlots.fielderIndex[p]]

/* Half extents of a thwomp's rectangular footprint along X and Z. */
#define SD_THWOMP_HALF_X 3.5f
#define SD_THWOMP_HALF_Z 3.125f

s8 sD_pulseStep = -1;

static u8 lbl_3_bss_B784[0xC]; /* never referenced */
static u8 sD_thwompDifficulty;
static u8 sD_thwompCount;
static u8 sD_pulseTexData[0x40] ATTRIBUTE_ALIGN(32);
static GXTexObj sD_pulseTexObj;
static s32 sD_pulseFrame;
static s16 sD_cameraShakeFrames;
static u8 lbl_3_bss_B700;

typedef struct {
    f32 distSq;
    s16 points;
    u8 player;
} SDTargetEntry;

int sD_CompareTargetPoints(const void* a, const void* b);
int sD_CompareTargetDist(const void* a, const void* b);

static inline void sdUpdatePulseTexture(void) {
    int value;
    int i;

    sD_pulseFrame += !g_System.animationsFrozen;
    if ((sD_pulseFrame & 1) == 0) {
        value = sD_pulseTexData[getTiledTexelOffset(0, 0, 4, 4)];
        value += sD_pulseStep * 2;
        if (value > 255) {
            value = 255;
        } else if (value < 0) {
            value = 0;
        }
        for (i = 0; i < 32; i += 2) {
            sD_pulseTexData[i] = value;
        }
        DCFlushRange(sD_pulseTexData, 0x40);
        if (value + sD_pulseStep * 2 > 255 || value + sD_pulseStep * 2 < 0) {
            sD_pulseStep *= -1;
        }
    }
}

static inline void sdBounce(VecXYZ* pos, VecXYZ* vel, VecSrcDst* probe, CollisionStruct* hit) {
    f32 dot;
    u32 type;

    probe->dst.x = pos->x;
    probe->dst.y = -pos->y;
    probe->dst.z = pos->z;
    type = checkCollision(probe, hit, 0, FALSE);
    if (type == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
        hit->normal.y *= -1.0f;
        dot = vel->x * hit->normal.x + vel->y * hit->normal.y + vel->z * hit->normal.z;
        dot *= 2.0f;
        vel->x = vel->x - dot * hit->normal.x;
        vel->y = vel->y - dot * hit->normal.y;
        vel->z = vel->z - dot * hit->normal.z;
        pos->x = hit->position.x;
        pos->y = -hit->position.y;
        pos->z = hit->position.z;
    }
}

// The thwomps' waits are counted at 60 frames per second at both video rates.
#define SD_THWOMP_FRAMES_PER_SECOND 60

static inline void sdResetThwomp(SDThwomp* item, u32 level) {
    s16 lo;
    s16 hi;
    int r;

    item->state = SD_THWOMP_STATE_WAIT;
    item->frames = 0;
    lo = sD_thwompTimingRanges[g_Minigame.soloMinigameDifficulty][level][0];
    hi = sD_thwompTimingRanges[g_Minigame.soloMinigameDifficulty][level][1];
#ifndef __MWERKS__
    // BUG: level is 4 in the last seconds. At the highest difficulty that is past the table, in the one after it.
    if (g_Minigame.soloMinigameDifficulty * 4 + level >= 4 * 4) {
        lo = sD_thwompHoverSeconds[0][0];
        hi = sD_thwompHoverSeconds[0][1];
    }
#endif
    r = RandomInt_Sim((hi - lo) * SD_THWOMP_FRAMES_PER_SECOND);
    item->timer = lo * SD_THWOMP_FRAMES_PER_SECOND + r;
}

static inline void sdResetFireBarFlames(f32 y) {
    int i;

    for (i = 0; i < (s32)ARRAY_SIZE(g_Minigame.sD_fireBarFlames); i++) {
        g_Minigame.sD_fireBarFlames[i].active = FALSE;
        g_Minigame.sD_fireBarFlames[i].pos.y = y;
        g_Minigame.sD_fireBarFlames[i]._22 = 0;
    }
}

// .text:0x0013C468 size:0x328 mapped:0x8077B4FC
void starDashSwitcher(void) {
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_LOAD_GAME:
        sD_LoadGame();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING:
        sD_RoundIntro();
        break;
    case GAME_STATUS_DEFAULT:
        sD_StartPlay();
        break;
    case GAME_STATUS_LIVE_BALL:
        starDashLiveBall();
        break;
    case GAME_STATUS_TRANSITION_MINIGAME_POSTGAME:
        sD_Postgame();
        break;
    }
    if (sound_crowd_EffectsStruct.coinSoundCooldown != 0) {
        sound_crowd_EffectsStruct.coinSoundCooldown--;
    }
}

// .text:0x0013C464 size:0x4 mapped:0x8077B4F8
void sD_EmptyHook(void) {
    return;
}

// .text:0x0013BCB8 size:0x7AC mapped:0x8077AD4C
// g_GameLogic.gameStatusStep in sD_LoadGame
typedef enum _SD_LOAD_STEP {
    SD_LOAD_STEP_SETUP = 0,
} SD_LOAD_STEP;

void sD_LoadGame(void) {
    int i;
    InMemFielder* fielder;
    u8 strength;
    int n;

    if (g_GameLogic.gameStatusStep == SD_LOAD_STEP_SETUP) {
#if VERSION >= VERSION_JP // the demos don't clear the HUD popups here
        clearHudPopupQueue();
#endif
        g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_STAR_DASH;
        g_Minigame.minigameElapsedFrames = 0;
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
        g_Minigame.winLossResult = MINIGAME_RESULT_NONE;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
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
        g_Minigame.pointsReqToWin_challenge = 0;
        *(s8*)&g_Minigame.minigamePlayerSelectedOrder = -1;
        g_Minigame.rosterID = -1;
        sound_crowd_EffectsStruct.coinSoundCooldown = 0;
        if (!g_Minigame.multiPlayerInd) {
            g_Minigame.minigameFramesRemaining = sD_timeLimitSeconds[g_Minigame.soloMinigameDifficulty] * MINIGAME_FRAMES_PER_SECOND;
            strength = minigameAIStrengthTable[g_Minigame.GameMode_MiniGame][g_Minigame.soloMinigameDifficulty];
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                g_Minigame.playerSlots.aiStrength[i] = strength;
            }
        } else {
            if (g_Minigame.grandPrixInd) {
                strength = minigameAIStrengthTable[MINI_GAME_ID_MARIO_GRAND_PRIX][0];
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    g_Minigame.playerSlots.aiStrength[i] = strength;
                }
            }
            g_Minigame.minigameFramesRemaining = sD_timeLimitSeconds[MINIGAME_TABLE_ROW_MULTIPLAYER] * MINIGAME_FRAMES_PER_SECOND;
        }
        setDefaultInMemFielder();
        for (i = 0, n = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.playerSlots.characterIndex[i] >= 0) {
                g_Minigame.playerSlots.participantSlot[n] = i;
                g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[n]] = n + 2;
                setFielderValues(i, g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[n]]);
                fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[n]]];
                g_Minigame.starDashStunType[i] = SD_STUN_NONE;
                fielder->minigamePlayerSlot = i;
                fielder->pos.x = sD_fielderStartPositions[n].x;
                fielder->pos.z = sD_fielderStartPositions[n].z;
                fielder->pos.y = 0.0f;
                fielder->actionYOffset = 0.0f;
                fielder->lockoutDuration = 0;
                fielder->desiredMovementDirection = -1.5707964f;
                n++;
            }
        }
        for (i = 0; i < (s32)ARRAY_SIZE(g_Minigame.coinState); i++) {
            g_Minigame.coinState[i] = SD_COIN_STATE_FREE;
        }
        g_Minigame.sD_coinSpawnTimer = 30;
        g_Minigame.sD_spawnedCoins = 0;
        g_Minigame.sD_coinSpawnCount = 0;
        g_Minigame.sD_coinBag.active = 0;
        g_Minigame.sD_starActiveInd = FALSE;
        g_Minigame.sD_starSpawnTimer = MINIGAME_FRAMES_PER_SECOND * 10;
        g_Minigame.starDashStarHolderSigned = -1;
        g_Minigame.starDashFireBarPhase = SD_FIRE_BAR_OFF;
        g_Minigame.sD_fireBarWave = 0;
        for (i = 0; i < (int)ARRAY_SIZE(g_Minigame.sD_fireBars); i++) {
            g_Minigame.sD_fireBars[i].start.y = sD_fireBarCenter.y;
            g_Minigame.sD_fireBars[i].end.y = sD_fireBarCenter.y;
            g_Minigame.sD_fireBarAngles[i] = i * ANGLE4K(90);
        }
        sdResetFireBarFlames(sD_fireBarCenter.y);
        if (g_Minigame.multiPlayerInd == 0 && g_Minigame.grandPrixInd == 0) {
            sD_thwompDifficulty = g_Minigame.soloMinigameDifficulty;
            sD_thwompCount = sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty];
        } else {
            sD_thwompDifficulty = MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE;
            sD_thwompCount = 4;
        }
        for (i = 0; i < (s32)ARRAY_SIZE(g_Minigame.sD_thwomps); i++) {
            memset(&g_Minigame.sD_thwomps[i].pos, 0, sizeof(Vec));
            memset(&g_Minigame.sD_thwomps[i].vel, 0, sizeof(Vec));
            memset(&g_Minigame.sD_thwomps[i].rot, 0, sizeof(Vec));
            memset(&g_Minigame.sD_thwomps[i].rotVel, 0, sizeof(Vec));
            g_Minigame.sD_thwomps[i].state = SD_THWOMP_STATE_WAIT;
        }
        for (i = 0; i < sD_thwompCount; i++) {
            g_Minigame.sD_thwomps[i].timer = sD_thwompTimingRanges[g_Minigame.soloMinigameDifficulty][0][0] * SD_THWOMP_FRAMES_PER_SECOND +
                               RandomInt_Sim((sD_thwompTimingRanges[g_Minigame.soloMinigameDifficulty][0][1] -
                                                  sD_thwompTimingRanges[g_Minigame.soloMinigameDifficulty][0][0]) * SD_THWOMP_FRAMES_PER_SECOND);
            g_Minigame.sD_thwomps[i].sectorStart = 360 / sD_thwompCount * i;
            g_Minigame.sD_thwomps[i].sectorEnd = g_Minigame.sD_thwomps[i].sectorStart + 360 / sD_thwompSectorDivisors[sD_thwompDifficulty];
        }
        g_Minigame._1D78[0] = 0;
        g_Minigame._1D78[1] = 0;
        g_Minigame._1D78[2] = 0;
        g_Minigame._1D78[3] = 0;
        g_Minigame._1D76 = 0;
        g_Minigame.powerup.timer = sD_powerupTimers[VIDEO_RATE][0];
        g_Minigame.powerup.activeInd = SD_POWERUP_NONE;
        g_Minigame.playerIDWithPowerup[0] = -1;
        sD_InitPulseTexture();
        kinoko_initPulseTextures();
        resetParticleSystem();
        updateAndDrawParticles();
        initParticleSystem();
        castleFlame_spawnAll();
        g_GameLogic.gameStatusStep++;
    } else {
        SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
    }
}

// .text:0x0013BBF4 size:0xC4 mapped:0x8077AC88
// g_GameLogic.gameStatusStep in sD_RoundIntro (the intro before the first pitch)
typedef enum _SD_INTRO_STEP {
    SD_INTRO_STEP_START = 0, // queues the start HUD event and fades in
    SD_INTRO_STEP_WAIT = 1,
    SD_INTRO_STEP_DONE = 2, // starts the game
} SD_INTRO_STEP;

void sD_RoundIntro(void) {
    switch (g_GameLogic.gameStatusStep) {
    case SD_INTRO_STEP_START:
        minigameQueueHudEvent(MINIGAME_HUD_EVENT_START, minigameIntroFrames[VIDEO_RATE][0]);
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = SD_INTRO_STEP_WAIT;
        break;
    case SD_INTRO_STEP_WAIT:
        if (g_GameLogic.framesInGameStatus_copy > minigameIntroFrames[VIDEO_RATE][0] + minigameIntroFrames[VIDEO_RATE][1]) {
            g_GameLogic.gameStatusStep = SD_INTRO_STEP_DONE;
        }
        break;
    case SD_INTRO_STEP_DONE:
        SetGameStatus(GAME_STATUS_DEFAULT);
        break;
    }
}

// .text:0x0013BB30 size:0xC4 mapped:0x8077ABC4
void sD_StartPlay(void) {
    setDefaultInMemBall();
    sD_InitAI();
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_LIVE_BALL);
}

// .text:0x0013B9C4 size:0x16C mapped:0x8077AA58
void sD_Postgame(void) {
    u32 i;

    minigameTrail_finish();
    minigameCalculateRankings();
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    clearAllActorTevCallbacks();
    for (i = 0; i < SD_COIN_COUNT; i++) {
        g_Minigame.coinState[i] = SD_COIN_STATE_FREE;
    }
    g_Minigame.sD_coinSpawnTimer = 30;
    g_Minigame.sD_spawnedCoins = 0;
    g_Minigame.sD_thwomps[0].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.sD_thwomps[1].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.sD_thwomps[2].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.sD_thwomps[3].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.powerup.activeInd = SD_POWERUP_NONE;
}

// .text:0x0013B284 size:0x740 mapped:0x8077A318
void starDashLiveBall(void) {
    if (checkForPauses()) {
        return;
    }
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        g_Minigame.minigameElapsedFrames++;
    }
    if (g_Minigame.minigameFramesRemaining != 0 && --g_Minigame.minigameFramesRemaining < MINIGAME_FRAMES_PER_SECOND * 10 &&
        g_Minigame.minigameFramesRemaining != 0 && g_Minigame.minigameFramesRemaining % MINIGAME_FRAMES_PER_SECOND == 0) {
        callSfx(minigameSoundIDs[40]); // SFX_MINI_COUNTDOWN_TICK
    }
    sD_UpdateAI();
    miniGameDash();
    sD_ClearAIInputFlags();
    sD_UpdateStuns();
    sD_UpdateCoins();
    sD_CheckCoinBag();
    sD_UpdateStarAndHolder();
    sD_RotateFireBars();
    sD_UpdateThwomps();
    sD_UpdatePowerup();
    sD_PushCoinsOutOfPillar();
    sD_UpdateTimeUp();
}

// .text:0x0013AFE4 size:0x2A0 mapped:0x8077A078
void sD_UpdateTimeUp(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (g_Minigame.minigameFramesRemaining == 0) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            minigameQueueHudEvent(MINIGAME_HUD_EVENT_TIME_UP, 0);
            sndFXStartEx(MENU_SFX_MINIGAME_END, MENU_FX_VOLUME(7), SOUND_PAN_CENTER, 0);
        }
        return;
    }
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
        g_GameLogic.CountdownUntilFade = sD_frameConsts[VIDEO_RATE][0];
        starDash_stopAllSparks();
    }
    if (--g_GameLogic.CountdownUntilFade == 7) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
    if (g_GameLogic.CountdownUntilFade <= 0) {
        sD_EndGame();
    }
}

// .text:0x0013AE1C size:0x1C8 mapped:0x80779EB0
void sD_EndGame(void) {
    u32 i;

    minigameCalculateRankings();
    if (g_Minigame.soloMinigameDifficulty <= MINIGAME_DIFFICULTY_MULTIPLAYER_CHALLENGE_HARD && g_Minigame.multiPlayerInd == 0) {
        if (g_Minigame.playerSlots.rank[g_Minigame.soloPlayerSlot] == 1 && g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
            g_Minigame.winLossResult = MINIGAME_RESULT_WIN;
        } else {
            g_Minigame.winLossResult = MINIGAME_RESULT_LOSS;
        }
    }
    SetGameStatus(GAME_STATUS_MVP_END_GAME);
    clearAllActorTevCallbacks();
    for (i = 0; i < SD_COIN_COUNT; i++) {
        g_Minigame.coinState[i] = SD_COIN_STATE_FREE;
    }
    g_Minigame.sD_coinSpawnTimer = 30;
    g_Minigame.sD_spawnedCoins = 0;
    g_Minigame.sD_thwomps[0].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.sD_thwomps[1].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.sD_thwomps[2].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.sD_thwomps[3].state = SD_THWOMP_STATE_WAIT;
    g_Minigame.powerup.activeInd = SD_POWERUP_NONE;
}

// .text:0x0013ADC0 size:0x5C mapped:0x80779E54
void sD_ReflectVec(Vec* out, Vec* in, Vec* normal) {
    f32 dot = in->x * normal->x + in->y * normal->y + in->z * normal->z;

    dot *= 2.0f;
    out->x = in->x - dot * normal->x;
    out->y = in->y - dot * normal->y;
    out->z = in->z - dot * normal->z;
}

// .text:0x0013ACB4 size:0x10C mapped:0x80779D48
void sD_ReflectStarArc(CollisionStruct* hit) {
    Vec normal;
    Vec rel;
    Vec out;

    normal.x = -hit->normal.z;
    normal.y = 0.0f;
    normal.z = hit->normal.x;
    rel.x = hit->position.x - g_Minigame.sD_starPath[0].x;
    rel.y = 0.0f;
    rel.z = hit->position.z - g_Minigame.sD_starPath[0].z;
    if (rel.x * normal.x + rel.z * normal.z > 0.0f) {
        normal.x *= -1.0f;
        normal.z *= -1.0f;
    }
    sD_ReflectVec(&out, &rel, &normal);
    g_Minigame.sD_starPath[0].x = hit->position.x + out.x;
    g_Minigame.sD_starPath[0].z = hit->position.z + out.z;
    rel.x = hit->position.x - g_Minigame.sD_starPath[2].x;
    rel.z = hit->position.z - g_Minigame.sD_starPath[2].z;
    normal.x *= -1.0f;
    normal.z *= -1.0f;
    sD_ReflectVec(&out, &rel, &normal);
    g_Minigame.sD_starPath[2].x = hit->position.x + out.x;
    g_Minigame.sD_starPath[2].z = hit->position.z + out.z;
    g_Minigame.sD_starPath[1].x = 0.5f * (g_Minigame.sD_starPath[2].x + g_Minigame.sD_starPath[0].x);
    g_Minigame.sD_starPath[1].z = 0.5f * (g_Minigame.sD_starPath[2].z + g_Minigame.sD_starPath[0].z);
}

// .text:0x0013AA78 size:0x23C mapped:0x80779B0C
void sD_UpdateStarAndHolder(void) {
    if (g_Minigame.sD_starActiveInd != 0) {
        sD_UpdateStar();
    } else {
        sD_UpdateStarSpawn();
    }
    if ((s8)g_Minigame.starDashStarHolder >= 0) {
        if (--g_Minigame.sD_starHolderFrames < 0 || g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
            starDash_stopSparks(g_Minigame.starDashStarHolder);
            clearActorTevCallback(g_Minigame.starDashStarHolderSigned);
            g_Minigame.starDashStarHolderSigned = -1;
        }
    }
}

// .text:0x0013A89C size:0x1DC mapped:0x80779930
void sD_UpdateStarSpawn(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        if (--g_Minigame.sD_starSpawnTimer <= 0) {
            g_Minigame.sD_starPos.x = sD_starSpawnPos.x;
            g_Minigame.sD_starPos.y = sD_starSpawnPos.y;
            g_Minigame.sD_starPos.z = sD_starSpawnPos.z;
            g_Minigame.sD_starBounces = 0;
            sD_NewStarArc();
            g_Minigame.sD_starActiveInd = TRUE;
            g_Minigame.sD_starFrames = 0;
            g_Minigame.sD_starSpawnTimer = sD_starTimings[VIDEO_RATE][2];
            starDash_startSparks(4);
            minigame_playItemSpawnSfx();
        }
    }
}

// .text:0x0013A724 size:0x178 mapped:0x807797B8
void sD_NewStarArc(void) {
    Vec rel;
    f32 speed;
    f32 unused;

    g_Minigame.sD_starPath[0].x = g_Minigame.sD_starPos.x;
    g_Minigame.sD_starPath[0].y = g_Minigame.sD_starPos.y;
    g_Minigame.sD_starPath[0].z = g_Minigame.sD_starPos.z;
    g_Minigame.sD_starPathDuration = RandomInt_Game_Range(sD_starTimings[VIDEO_RATE][3], sD_starTimings[VIDEO_RATE][4]);
    speed = RandomF32_Game_Range(sD_starConsts[0], sD_starConsts[1]);
    rel.x = sD_starSpawnPos.x - g_Minigame.sD_starPos.x;
    rel.y = sD_starSpawnPos.y - g_Minigame.sD_starPos.y;
    rel.z = sD_starSpawnPos.z - g_Minigame.sD_starPos.z;
    unused = dolsqrtf2(rel.x * rel.x + rel.z * rel.z);
    getComponentsFromSAng(RandomInt_Sim(0x1000), &rel.x, &rel.z);
    g_Minigame.sD_starPath[2].x = rel.x * speed + g_Minigame.sD_starPath[0].x;
    g_Minigame.sD_starPath[2].z = rel.z * speed + g_Minigame.sD_starPath[0].z;
    g_Minigame.sD_starPath[2].y = sD_starConsts[4];
    g_Minigame.sD_starPath[1].x = 0.5f * (g_Minigame.sD_starPath[0].x + g_Minigame.sD_starPath[2].x);
    g_Minigame.sD_starPath[1].z = 0.5f * (g_Minigame.sD_starPath[0].z + g_Minigame.sD_starPath[2].z);
    g_Minigame.sD_starPath[1].y = g_Minigame.sD_starPath[0].y + RandomF32_Game_Range(sD_starConsts[2], sD_starConsts[3]);
    g_Minigame.sD_starPathFrames = 0;
}

// .text:0x0013A0AC size:0x678 mapped:0x80779140
void sD_UpdateStar(void) {
    u32 collision;
    VecSrcDst probe;
    CollisionStruct hit;
    InMemFielder* fielder;
    f32 bestDist;
    f32 dist;
    f32 dx;
    f32 dz;
    int best;
    int p;

    g_Minigame.sD_starFrames++;
    g_Minigame.sD_starPathFrames++;
    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        g_Minigame.sD_starActiveInd = FALSE;
    } else if (g_Minigame.sD_starFrames > sD_starTimings[VIDEO_RATE][0]) {
        g_Minigame.sD_starActiveInd = FALSE;
        starDash_stopSparks(4);
    } else {
        probe.src.x = g_Minigame.sD_starPos.x;
        probe.src.y = -(sD_starConsts[2] / 2.0f);
        probe.src.z = g_Minigame.sD_starPos.z;
        spline3D_evaluate((Vec*)&g_Minigame.sD_starPos, (Vec*)g_Minigame.sD_starPath, 3, (f32)g_Minigame.sD_starPathFrames / (f32)g_Minigame.sD_starPathDuration);
        probe.dst.x = g_Minigame.sD_starPos.x;
        probe.dst.y = -(sD_starConsts[2] / 2.0f);
        probe.dst.z = g_Minigame.sD_starPos.z;
        collision = checkCollision(&probe, &hit, 0, FALSE);
        if (collision == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
            sD_ReflectStarArc(&hit);
            g_Minigame.sD_starPos.x = hit.position.x;
#ifdef __MWERKS__
            /* probe follows hit in the stack frame, so this reads probe.src.z. */
            g_Minigame.sD_starPos.z = ((VecSrcDst*)(&hit + 1))->src.z;
#else
            g_Minigame.sD_starPos.z = probe.src.z;
#endif
        }
        if (g_Minigame.sD_starPos.y <= sD_starConsts[4]) {
            g_Minigame.sD_starPos.y = sD_starConsts[4];
            g_Minigame.sD_starBounces++;
            sD_NewStarArc();
        }
        bestDist = 999.9f;
        for (p = 0, best = -1; p < SD_PLAYER_COUNT; p++) {
            if (g_Minigame.playerSlots.fielderIndex[p] >= 0) {
                fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[p]];
                if (!(fielder->height + fielder->actionYOffset <
                      g_Minigame.sD_starPos.y - sD_starConsts[5])) {
                    f32 sqX;
                    f32 sqZ;

                    dx = g_Minigame.sD_starPos.x - fielder->pos.x;
                    dz = g_Minigame.sD_starPos.z - fielder->pos.z;
                    sqX = dx * dx;
                    sqZ = dz * dz;
                    dist = dolsqrtf2(sqX + sqZ);
                    if (dist < sD_starConsts[5] + fielderHitRadius_ByWeight[fielder->Weight] &&
                        dist < bestDist) {
                        bestDist = dist;
                        best = p;
                    }
                }
            }
        }
        if (best >= 0) {
            g_Minigame.miniGameCurrentPoints[best] += sD_starTimings[VIDEO_RATE][5];
            g_Minigame.sD_starActiveInd = FALSE;
            g_Minigame.starDashStarHolder = best;
            g_Minigame.sD_starHolderFrames = sD_starTimings[VIDEO_RATE][1];
            starDash_stopSparks(4);
            if (g_Minigame.playerIDWithPowerup[0] == best) {
                clearActorTevCallback(best);
                if (g_Minigame.sD_powerupSpeedFactor == &sD_powerupConsts[VIDEO_RATE].slowDownFactor) {
                    g_Minigame.playerIDWithPowerup[0] = -1;
                }
            }
            starDash_startSparks(best);
            setActorTevCallback(best, (u32)sD_PulseTevCallback);
            if (g_d_GameSettings.exhibitionMatchInd == 0 && best == scoutState.humanTeam) {
                starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_CHAIN_CHOMP_SPRINT, 0, 0);
            }
        }
    }
}

// .text:0x0013A048 size:0x64 mapped:0x807790DC
void minigame_transferPoints(int toTeam, int fromTeam) {
    if (g_Minigame.miniGameCurrentPoints[fromTeam] < sD_coinConsts[VIDEO_RATE].stolenPoints) {
        g_Minigame.miniGameCurrentPoints[toTeam] += g_Minigame.miniGameCurrentPoints[fromTeam];
        g_Minigame.miniGameCurrentPoints[fromTeam] = 0;
    } else {
        g_Minigame.miniGameCurrentPoints[toTeam] += sD_coinConsts[VIDEO_RATE].stolenPoints;
        g_Minigame.miniGameCurrentPoints[fromTeam] -= sD_coinConsts[VIDEO_RATE].stolenPoints;
    }
}

// .text:0x00139F84 size:0xC4 mapped:0x80779018
void sD_UpdateCoins(void) {
    sD_SpawnCoins();
    sD_UpdateLooseCoins();
    sD_UpdateCollectedCoins();
}

// .text:0x00139CA0 size:0x2E4 mapped:0x80778D34
void sD_SpawnCoins(void) {
    SDCoinBag* burst = NULL;
    int i;
    u8 burstMode = FALSE;
    int count;
    int left;
    int angle;
    int spread;
    f32 base;
    f32 speed;

    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        return;
    }
    if (--g_Minigame.sD_coinSpawnTimer > 0) {
        return;
    }
    count = sD_coinConsts[VIDEO_RATE].coinsPerSpawn;
    if (g_Minigame.sD_coinSpawnCount % sD_coinConsts[VIDEO_RATE].spawnsPerBag == 0 && SD_COIN_COUNT - g_Minigame.sD_spawnedCoins >= SD_BAG_CAPACITY && g_Minigame.sD_coinBag.active == 0) {
        burst = &g_Minigame.sD_coinBag;
        burst->active = TRUE;
        count = SD_BAG_CAPACITY;
        burstMode = TRUE;
    }
    angle = RandomInt_Sim(0x1000);
    base = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][2], sD_coinPhysicsConsts[VIDEO_RATE][3]);
    for (i = 0; i < SD_COIN_COUNT; i++) {
        if (burstMode) {
            if (count != 0) {
                if (g_Minigame.coinState[i] == SD_COIN_STATE_FREE) {
                    g_Minigame.coinState[i] = SD_COIN_STATE_IN_BAG;
                    g_Minigame.coinFrameCounter[i] = 0;
                    g_Minigame.sD_spawnedCoins++;
                    burst->coin[count - 1] = i;
                    count--;
                }
            } else {
                burst->pos.x = sD_starSpawnPos.x;
                burst->pos.y = sD_starSpawnPos.y;
                burst->pos.z = sD_starSpawnPos.z;
                getComponentsFromSAng(angle + (RandomInt_Sim(sD_coinConsts[VIDEO_RATE].angleSpread * 2) - sD_coinConsts[VIDEO_RATE].angleSpread),
                                      &burst->vel.x, &burst->vel.z);
                speed = base + RandomF32_Game_Range(-sD_coinPhysicsConsts[VIDEO_RATE][4], sD_coinPhysicsConsts[VIDEO_RATE][4]);
                burst->vel.x *= speed;
                burst->vel.z *= speed;
                burst->vel.y = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][5], sD_coinPhysicsConsts[VIDEO_RATE][6]);
                break;
            }
        } else if (g_Minigame.coinState[i] == SD_COIN_STATE_FREE) {
            g_Minigame.coinPos[i].x = sD_starSpawnPos.x;
            g_Minigame.coinPos[i].y = sD_starSpawnPos.y;
            g_Minigame.coinPos[i].z = sD_starSpawnPos.z;
            spread = RandomInt_Sim(sD_coinConsts[VIDEO_RATE].angleSpread * 2) - sD_coinConsts[VIDEO_RATE].angleSpread;
            getComponentsFromSAng(angle + spread, &g_Minigame.coinVelocity[i].x, &g_Minigame.coinVelocity[i].z);
            speed = base + RandomF32_Game_Range(-sD_coinPhysicsConsts[VIDEO_RATE][4], sD_coinPhysicsConsts[VIDEO_RATE][4]);
            g_Minigame.coinVelocity[i].x *= speed;
            g_Minigame.coinVelocity[i].z *= speed;
            g_Minigame.coinVelocity[i].y = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][0], sD_coinPhysicsConsts[VIDEO_RATE][1]);
            g_Minigame.coinState[i] = SD_COIN_STATE_LOOSE;
            g_Minigame.coinFrameCounter[i] = 0;
            g_Minigame.sD_spawnedCoins++;
            g_Minigame.sD_coinSpawnCount++;
            left = --count;
            if (left <= 0) {
                callSfx(SFX_MINI_STAR_DASH_COINS_SCATTER);
                break;
            }
        }
    }
    g_Minigame.sD_coinSpawnTimer = RandomInt_Game_Range(sD_coinConsts[VIDEO_RATE].minSpawnFrames, sD_coinConsts[VIDEO_RATE].maxSpawnFrames);
}

// .text:0x00139808 size:0x498 mapped:0x8077889C
void sD_UpdateLooseCoins(void) {
    int i;
    int p;
    int best;
    VecSrcDst probe;
    CollisionStruct hit;
    f32 bestDistSq;
    f32 reach;
    f32 dx;
    f32 dz;
    f32 distSq;
    InMemFielder* fielder;

    for (i = 0; i < SD_COIN_COUNT; i++) {
        if (g_Minigame.coinState[i] != SD_COIN_STATE_LOOSE) {
            continue;
        }
        g_Minigame.coinFrameCounter[i]++;
        if (g_Minigame.coinFrameCounter[i] > sD_coinConsts[VIDEO_RATE].lifetimeFrames) {
            g_Minigame.coinState[i] = SD_COIN_STATE_FREE;
            g_Minigame.sD_spawnedCoins--;
            continue;
        }
        probe.src.x = g_Minigame.coinPos[i].x;
        probe.src.y = -g_Minigame.coinPos[i].y;
        probe.src.z = g_Minigame.coinPos[i].z;
        g_Minigame.coinVelocity[i].y += sD_coinPhysicsConsts[VIDEO_RATE][11];
        g_Minigame.coinPos[i].x += g_Minigame.coinVelocity[i].x;
        g_Minigame.coinPos[i].y += g_Minigame.coinVelocity[i].y;
        g_Minigame.coinPos[i].z += g_Minigame.coinVelocity[i].z;
        if (g_Minigame.coinPos[i].y < sD_coinPhysicsConsts[VIDEO_RATE][14]) {
            g_Minigame.coinPos[i].y = sD_coinPhysicsConsts[VIDEO_RATE][14];
            g_Minigame.coinVelocity[i].y = g_Minigame.coinVelocity[i].y * -sD_coinPhysicsConsts[VIDEO_RATE][12];
            g_Minigame.coinVelocity[i].x *= sD_coinPhysicsConsts[VIDEO_RATE][13];
            g_Minigame.coinVelocity[i].z *= sD_coinPhysicsConsts[VIDEO_RATE][13];
        }
        sdBounce(&g_Minigame.coinPos[i], &g_Minigame.coinVelocity[i], &probe, &hit);
        probe.dst.x = g_Minigame.coinPos[i].x;
        probe.dst.y = -g_Minigame.coinPos[i].y;
        probe.dst.z = g_Minigame.coinPos[i].z;
        if (sD_CollideWithThwomps(&probe, (Vec*)&g_Minigame.coinVelocity[i], &hit, sD_coinPhysicsConsts[VIDEO_RATE][15])) {
            g_Minigame.coinPos[i].x = hit.position.x;
            g_Minigame.coinPos[i].y = hit.position.y;
            g_Minigame.coinPos[i].z = hit.position.z;
            memcpy(&g_Minigame.coinVelocity[i], &hit.normal, sizeof(Vec));
            sdBounce(&g_Minigame.coinPos[i], &g_Minigame.coinVelocity[i], &probe, &hit);
        }
        if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
            bestDistSq = 99999.9f;
            for (p = 0, best = -1; p < MINIGAME_PLAYER_COUNT; p++) {
                if (g_Minigame.playerSlots.fielderIndex[p] >= 0 &&
                    (g_Minigame.starDashStunType[p] == SD_STUN_NONE || g_Minigame.starDashStunType[p] == SD_STUN_RECOVERING)) {
                    fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[p]];
                    if (fielder->isJump == 0 || fielder->jumpCountUp <= 3) {
                        if (!(fielder->height + fielder->actionYOffset <
                              g_Minigame.coinPos[i].y)) {
                            reach = fielderHitRadius_ByWeight[fielder->Weight] + sD_coinPhysicsConsts[VIDEO_RATE][15];
                            dx = fielder->pos.x - g_Minigame.coinPos[i].x;
                            dz = fielder->pos.z - g_Minigame.coinPos[i].z;
                            reach *= reach;
                            distSq = dx * dx + dz * dz;
                            if (distSq < reach &&
                                distSq < bestDistSq) {
                                bestDistSq = distSq;
                                best = p;
                            }
                        }
                    }
                }
            }
            if (best >= 0) {
                g_Minigame.miniGameCurrentPoints[best] += sD_coinConsts[VIDEO_RATE].points;
                g_Minigame.coinState[i] = SD_COIN_STATE_COLLECTED;
                g_Minigame.coinVelocity[i].z = 0.0f;
                g_Minigame.coinVelocity[i].x = 0.0f;
                g_Minigame.coinVelocity[i].y = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][0], sD_coinPhysicsConsts[VIDEO_RATE][1]);
                g_Minigame.coinFrameCounter[i] = 0;
                if (sound_crowd_EffectsStruct.coinSoundCooldown == 0) {
                    callSfx(SFX_MINI_STAR_DASH_COIN_COLLECT);
                    sound_crowd_EffectsStruct.coinSoundCooldown = coinSoundCooldownFrames[1];
                }
            }
        }
    }
}

// .text:0x0013974C size:0xBC mapped:0x807787E0
void sD_UpdateCollectedCoins(void) {
    u32 i;

    for (i = 0; i < SD_COIN_COUNT; i++) {
        if (g_Minigame.coinState[i] == SD_COIN_STATE_COLLECTED) {
            g_Minigame.coinFrameCounter[i]++;
            PSVECAdd((Vec*)&g_Minigame.coinPos[i], (Vec*)&g_Minigame.coinVelocity[i], (Vec*)&g_Minigame.coinPos[i]);
            g_Minigame.coinVelocity[i].y += sD_coinPhysicsConsts[VIDEO_RATE][11];
            if (g_Minigame.coinVelocity[i].y < 0.0f) {
                g_Minigame.coinState[i] = SD_COIN_STATE_FREE;
                g_Minigame.sD_spawnedCoins--;
            }
        }
    }
}

// .text:0x00139700 size:0x4C mapped:0x80778794
void sD_CheckCoinBag(void) {
    if (g_Minigame.sD_coinBag.active != 0) {
#if VERSION >= VERSION_JP // the demos keep the coin bag when time runs out
        if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
            g_Minigame.sD_coinBag.active = 0;
        } else
#endif
        {
            sD_UpdateCoinBag();
        }
    }
}

// .text:0x001391C0 size:0x540 mapped:0x80778254
void sD_UpdateCoinBag(void) {
    SDCoinBag* bag = &g_Minigame.sD_coinBag;
    VecSrcDst seg;
    CollisionStruct col;
    u32 type;
    int i;
    int who;
    int angle;
    s32 coin;
    f32 reach;
    f32 dx;
    f32 best;
    f32 dz;
    f32 dist;
    f32 speed;
    f32 scale;
    InMemFielder* fielder;

    seg.src.x = bag->pos.x;
    seg.src.y = -bag->pos.y;
    seg.src.z = bag->pos.z;
    bag->vel.y += sD_coinPhysicsConsts[VIDEO_RATE][11];
    bag->pos.x = bag->vel.x + bag->pos.x;
    bag->pos.y = bag->vel.y + bag->pos.y;
    bag->pos.z = bag->vel.z + bag->pos.z;
    seg.dst.x = bag->pos.x;
    seg.dst.y = -bag->pos.y;
    seg.dst.z = bag->pos.z;
    type = checkCollision(&seg, &col, 0, FALSE);
    if (type == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
        col.normal.y *= -1.0f;
        sD_ReflectVec((Vec*)&bag->vel, (Vec*)&bag->vel, (Vec*)&col.normal);
        bag->pos.x = col.position.x;
        bag->pos.y = -col.position.y;
        bag->pos.z = col.position.z;
    }
    seg.dst.x = bag->pos.x;
    seg.dst.y = -bag->pos.y;
    seg.dst.z = bag->pos.z;
    if (sD_CollideWithThwomps(&seg, (Vec*)&bag->vel, &col, sD_coinPhysicsConsts[VIDEO_RATE][15])) {
        bag->pos.x = col.position.x;
        bag->pos.y = col.position.y;
        bag->pos.z = col.position.z;
        memcpy(&bag->vel, &col.normal, sizeof(Vec));
        seg.dst.x = bag->pos.x;
        seg.dst.y = -bag->pos.y;
        seg.dst.z = bag->pos.z;
        type = checkCollision(&seg, &col, 0, FALSE);
        if (type == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
            col.normal.y *= -1.0f;
            sD_ReflectVec((Vec*)&bag->vel, (Vec*)&bag->vel, (Vec*)&col.normal);
            bag->pos.x = col.position.x;
            bag->pos.y = -col.position.y;
            bag->pos.z = col.position.z;
        }
    }
    if (bag->pos.y < sD_coinPhysicsConsts[VIDEO_RATE][14]) {
        for (i = 0; i < SD_BAG_CAPACITY; i++) {
            coin = bag->coin[i];
            g_Minigame.coinPos[coin].x = bag->pos.x;
            g_Minigame.coinPos[coin].y = bag->pos.y;
            g_Minigame.coinPos[coin].z = bag->pos.z;
            angle = RandomInt_Sim(0x1000);
            angle += RandomInt_Sim(sD_coinConsts[VIDEO_RATE].angleSpread * 2) - sD_coinConsts[VIDEO_RATE].angleSpread;
            getComponentsFromSAng(angle, &g_Minigame.coinVelocity[coin].x, &g_Minigame.coinVelocity[coin].z);
            scale = RandomF32_Game_Range(-sD_coinPhysicsConsts[VIDEO_RATE][9], sD_coinPhysicsConsts[VIDEO_RATE][10]);
            g_Minigame.coinVelocity[coin].x *= scale;
            g_Minigame.coinVelocity[coin].z *= scale;
            g_Minigame.coinVelocity[coin].y = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][7], sD_coinPhysicsConsts[VIDEO_RATE][8]);
            g_Minigame.coinState[coin] = SD_COIN_STATE_LOOSE;
            g_Minigame.coinFrameCounter[coin] = 0;
        }
        bag->active = FALSE;
        return;
    }
    best = 99999.9f;
    for (i = 0, who = -1; i < SD_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.fielderIndex[i] < 0) {
            continue;
        }
        if (g_Minigame.starDashStunType[i] != SD_STUN_NONE && g_Minigame.starDashStunType[i] != SD_STUN_RECOVERING) {
            continue;
        }
        fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[i]];
        if (fielder->isJump != 0 && fielder->jumpCountUp > 3) {
            continue;
        }
        if (fielder->height + fielder->actionYOffset < bag->pos.y) {
            continue;
        }
        reach = fielderHitRadius_ByWeight[fielder->Weight] + sD_coinPhysicsConsts[VIDEO_RATE][15];
        dz = fielder->pos.z - bag->pos.z;
        dx = fielder->pos.x - bag->pos.x;
        reach *= reach;
        dist = dx * dx + dz * dz;
        if (dist < reach && dist < best) {
            best = dist;
            who = i;
        }
    }
    if (who >= 0) {
        g_Minigame.miniGameCurrentPoints[who] += sD_coinConsts[VIDEO_RATE].points * SD_BAG_CAPACITY;
        for (i = 0; i < SD_BAG_CAPACITY; i++) {
            coin = bag->coin[i];
            g_Minigame.coinPos[coin].x = bag->pos.x;
            g_Minigame.coinPos[coin].y = bag->pos.y;
            g_Minigame.coinPos[coin].z = bag->pos.z;
            angle = RandomInt_Sim(0x1000);
            speed = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][2], sD_coinPhysicsConsts[VIDEO_RATE][3]);
            g_Minigame.coinState[coin] = SD_COIN_STATE_COLLECTED;
            getComponentsFromSAng(angle, &g_Minigame.coinVelocity[coin].x, &g_Minigame.coinVelocity[coin].z);
            scale = speed + RandomF32_Game_Range(-sD_coinPhysicsConsts[VIDEO_RATE][4], sD_coinPhysicsConsts[VIDEO_RATE][4]);
            g_Minigame.coinVelocity[coin].x *= scale;
            g_Minigame.coinVelocity[coin].z *= scale;
            g_Minigame.coinVelocity[coin].y = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][0], sD_coinPhysicsConsts[VIDEO_RATE][1]);
            g_Minigame.coinFrameCounter[coin] = 0;
        }
        callSfx(SFX_MINI_COIN_BAG_OPEN);
        sound_crowd_EffectsStruct.coinSoundCooldown = coinSoundCooldownFrames[1];
        bag->active = FALSE;
    }
}

// .text:0x00138AA4 size:0x71C mapped:0x80777B38
void sD_UpdateThwomps(void) {
    u32 i;

    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
        for (i = 0; i < sD_thwompCount; i++) {
            if (i >= 4) {
                break;
            }
            switch (g_Minigame.sD_thwomps[i].state) {
            case SD_THWOMP_STATE_WAIT:
                sD_ThwompWait(&g_Minigame.sD_thwomps[i]);
                break;
            case SD_THWOMP_STATE_HOVER:
                sD_ThwompHover(&g_Minigame.sD_thwomps[i]);
                break;
            case SD_THWOMP_STATE_FALL:
                sD_ThwompFall(&g_Minigame.sD_thwomps[i]);
                break;
            case SD_THWOMP_STATE_GROUNDED:
                sD_ThwompGrounded(&g_Minigame.sD_thwomps[i]);
                break;
            case SD_THWOMP_STATE_KICKED:
                sD_ThwompKicked(&g_Minigame.sD_thwomps[i]);
                break;
            case SD_THWOMP_STATE_RISE:
                sD_ThwompRise(&g_Minigame.sD_thwomps[i]);
                break;
            }
        }
    }
}

// .text:0x001384B4 size:0x5F0 mapped:0x80777548
void sD_ThwompPlace(SDThwomp* item) {
    Vec center = {0.0f, 0.0f, 20.0f};
    Vec rel;
    Vec dir;
    Vec spawn;
    Vec axis = {1.0f, 0.0f, 0.0f};
    s32 list[SD_COIN_COUNT];
    u32 hits = 0;
    u32 i;
    f32 varZ;
    f32 varX;
    f32 meanX;
    f32 sumZ = 0.0f;
    f32 meanZ;
    f32 sumX = 0.0f;
    f32 sdX;
    f32 sdZ;
    f32 angle;
    f32 mag;
    f32 along;
    f32 projX;
    f32 rejX;
    f32 projZ;
    f32 rejZ;
    VecXZ direction;
    f32 minX;
    f32 spawnX;
    f32 spawnZ;
    f32 minZ;

    for (i = 0; i < SD_COIN_COUNT; i++) {
        if (g_Minigame.coinState[i] == SD_COIN_STATE_LOOSE) {
            rel.x = g_Minigame.coinPos[i].x - center.x;
            rel.y = 0.0f;
            rel.z = g_Minigame.coinPos[i].z - center.z;
            PSVECNormalize(&rel, &dir);
            angle = 57.29578f * (f32)acos(PSVECDotProduct(&axis, &dir));
            if (dir.z < 0.0f) {
                angle = 360.0f - angle;
            }
            if (angle >= item->sectorStart && angle <= item->sectorEnd) {
                sumX += rel.x;
                sumZ += rel.z;
                list[hits] = i;
                hits++;
            }
        }
    }
    if (hits != 0) {
        meanX = sumX / (f32)hits;
        meanZ = sumZ / (f32)hits;
        varX = varZ = 0.0f;
        for (i = 0; i < hits; i++) {
            rel.x = g_Minigame.coinPos[list[i]].x - center.x;
            rel.z = g_Minigame.coinPos[list[i]].z - center.z;
            varX += pow(rel.x - meanX, 2.0);
            varZ += pow(rel.z - meanZ, 2.0);
        }
        sdX = sqrt(varX / (f32)hits);
        sdZ = sqrt(varZ / (f32)hits);
        spawn.x = spawn.y = spawn.z = 0.0f;
        if (sdX > 7.0f) {
            spawn.x = sdX * (fabs(meanX) / meanX) + meanX;
        } else {
            spawn.x = meanX;
        }
        if (sdZ > 6.25f) {
            spawn.z = sdZ * (fabs(meanZ) / meanZ) + meanZ;
        } else {
            spawn.z = meanZ;
        }
        mag = sqrt(pow(spawn.x, 2.0) + pow(spawn.z, 2.0));
        if (mag < 5.0f) {
            PSVECNormalize(&spawn, &spawn);
            spawn.x *= 5.0f;
            spawn.z *= 5.0f;
        } else if (mag > 15.0f) {
            PSVECNormalize(&spawn, &spawn);
            spawn.x *= 15.0f;
            spawn.z *= 15.0f;
        }
    } else {
        angle = item->sectorStart;
        angle = 0.017453292f * (angle + (item->sectorEnd - angle) * ((f32)rand() / 32767.0f));
        spawn.x = cos(angle);
        spawn.z = sin(angle);
        spawn.y = 0.0f;
        PSVECNormalize(&spawn, &spawn);
        PSVECScale(&spawn, 10.0f * ((f32)rand() / 32767.0f) + 5.0f, &spawn);
    }
    direction.x = cos(0.017453292f * item->sectorEnd);
    direction.z = sin(0.017453292f * item->sectorEnd);
    spawnX = spawn.x;
    spawnZ = spawn.z;
    along = spawnX * direction.x + spawnZ * direction.z;
    projX = direction.x * along;
    projZ = direction.z * along;
    rejX = spawnX - projX;
    rejZ = spawnZ - projZ;
    minX = (f64)SD_THWOMP_HALF_X * (fabs(rejX) / rejX);
    minZ = (f64)SD_THWOMP_HALF_Z * (fabs(rejZ) / rejZ);
    if (fabs(rejX) < fabs(minX)) {
        spawn.x = projX + minX;
    }
    if (fabs(rejZ) < fabs(minZ)) {
        spawn.z = projZ + minZ;
    }
    item->pos.x = spawn.x + center.x;
    item->pos.y = sD_thwompConsts[VIDEO_RATE][0];
    item->pos.z = spawn.z + center.z;
    memset(&item->rot, 0, sizeof(Vec));
    memset(&item->rotVel, 0, sizeof(Vec));
    item->frames = 0;
    item->state = SD_THWOMP_STATE_HOVER;
}

// .text:0x00138448 size:0x6C mapped:0x807774DC
void sD_ThwompWait(SDThwomp* item) {
    if (g_Minigame.sD_starActiveInd == 0) {
        if (item->frames < (SD_COUNTER_MAX - 1)) {
            item->frames++;
        } else {
            item->frames = SD_COUNTER_MAX;
        }
        if (item->frames >= item->timer) {
            item->stunSfxPending = FALSE;
            sD_ThwompPlace(item);
        }
    }
}

// .text:0x001382E0 size:0x168 mapped:0x80777374
void sD_ThwompHover(SDThwomp* item) {
    u32 level;
    u32 rawLevel;

    level = rawLevel = g_Minigame.minigameElapsedFrames / MINIGAME_FRAMES_PER_SECOND / 20;
    if (g_Minigame.sD_starActiveInd != 0) {
        sdResetThwomp(item, rawLevel);
    } else {
        if (item->frames < (SD_COUNTER_MAX - 1)) {
            item->frames++;
        } else {
            item->frames = SD_COUNTER_MAX;
        }
        if (level > 3) {
            level = 3;
        }
        if (item->frames / MINIGAME_FRAMES_PER_SECOND >= sD_thwompHoverSeconds[sD_thwompDifficulty][level]) {
            item->vel.z = 0.0f;
            item->vel.x = 0.0f;
            item->vel.y = -sD_thwompConsts[VIDEO_RATE][1];
            item->state = SD_THWOMP_STATE_FALL;
            item->frames = 0;
        }
    }
}

// .text:0x0013802C size:0x2B4 mapped:0x807770C0
void sD_ThwompFall(SDThwomp* item) {
    if (g_Minigame.sD_starActiveInd != 0) {
        item->vel.y = sD_thwompConsts[VIDEO_RATE][5];
        item->state = SD_THWOMP_STATE_RISE;
        item->frames = 0;
    } else {
        PSVECAdd((Vec*)&item->pos, (Vec*)&item->vel, (Vec*)&item->pos);
        if (sD_ThwompHitPlayers(item)) {
            g_Minigame._1D78[item->owner] = 0;
            callSfx(SFX_MINI_THWOMP_HIT_PLAYER);
        } else if (item->pos.y <= 0.0f) {
            item->pos.y = 0.0f;
            memset(&item->vel, 0, sizeof(Vec));
            item->frames = 0;
            item->state = SD_THWOMP_STATE_GROUNDED;
            sD_cameraShakeFrames = sD_cameraShakeDuration[VIDEO_RATE];
            setCameraShakeCallback(sD_CameraShakeCallback);
            sD_ThwompScatterCoins((Vec*)item);
            g_Minigame._1D78[item->owner] = 0;
            callSfx(SFX_MINI_THWOMP_LAND);
        }
    }
}

// .text:0x00137F14 size:0x118 mapped:0x80776FA8
void sD_ThwompGrounded(SDThwomp* item) {
    if (g_Minigame.sD_starActiveInd != 0) {
        item->vel.y = sD_thwompConsts[VIDEO_RATE][5];
        item->state = SD_THWOMP_STATE_RISE;
        item->frames = 0;
    } else {
        if (item->stunSfxPending != 0) {
            item->stunSfxFrames++;
            if (item->stunSfxFrames >= 10) {
                callSfx(SFX_MINI_THWOMP_AFTER_LAND);
                item->stunSfxPending = FALSE;
            }
        }
        if (item->frames < (SD_COUNTER_MAX - 1)) {
            item->frames++;
        } else {
            item->frames = SD_COUNTER_MAX;
        }
        if (!sD_ThwompHitPlayers(item) && (f32)item->frames >= sD_thwompConsts[VIDEO_RATE][6]) {
            item->vel.y = sD_thwompConsts[VIDEO_RATE][5];
            item->state = SD_THWOMP_STATE_RISE;
            item->frames = 0;
        }
    }
}

// .text:0x00137DE4 size:0x130 mapped:0x80776E78
void sD_ThwompKicked(SDThwomp* item) {
    u32 level;

    PSVECAdd((Vec*)&item->pos, (Vec*)&item->vel, (Vec*)&item->pos);
    PSVECAdd((Vec*)&item->rot, (Vec*)&item->rotVel, (Vec*)&item->rot);
    if (item->frames < (SD_COUNTER_MAX - 1)) {
        item->frames++;
    } else {
        item->frames = SD_COUNTER_MAX;
    }
    if ((f32)item->frames >= sD_thwompConsts[VIDEO_RATE][7]) {
        level = g_Minigame.minigameElapsedFrames / MINIGAME_FRAMES_PER_SECOND / 20;
        if (level > 3) {
            level = 3;
        }
        sdResetThwomp(item, level);
    }
}

// .text:0x00137CF8 size:0xEC mapped:0x80776D8C
void sD_ThwompRise(SDThwomp* item) {
    u32 level;

    PSVECAdd((Vec*)&item->pos, (Vec*)&item->vel, (Vec*)&item->pos);
    if (!sD_ThwompHitPlayers(item) && item->pos.y >= sD_thwompConsts[VIDEO_RATE][0]) {
        level = g_Minigame.minigameElapsedFrames / MINIGAME_FRAMES_PER_SECOND / 20;
        if (level > 3) {
            level = 3;
        }
        sdResetThwomp(item, level);
    }
}

// .text:0x00137B10 size:0x1E8 mapped:0x80776BA4
u8 sD_ThwompHitPlayers(SDThwomp* item) {
    int p;
    u8 result = FALSE;
    InMemFielder* fielder;
    Vec launch;
    f32 y;
    f32 limit;
    f32 dx;
    f32 dz;

    for (p = 0; p < MINIGAME_PLAYER_COUNT; p++) {
        if (g_Minigame.playerSlots.fielderIndex[p] >= 0 &&
            (g_Minigame.starDashStunType[p] == SD_STUN_NONE || g_Minigame.starDashStunType[p] == SD_STUN_RECOVERING)) {
            if (item->state == SD_THWOMP_STATE_FALL || p == g_Minigame.starDashStarHolderSigned) {
                fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[p]];
                y = fielder->jumpY + (fielder->actionYOffset + fielder->pos.y);
                limit = (y < item->pos.y) ? fielder->height : 12.0f;
                if (!(limit < fabs(y - item->pos.y))) {
                    dx = fabs(item->pos.x - fielder->pos.x);
                    dz = fabs(item->pos.z - fielder->pos.z);
                    if (dx <= SD_THWOMP_HALF_X && dz <= SD_THWOMP_HALF_Z) {
                        if (p == g_Minigame.starDashStarHolderSigned) {
                            if (!result) {
                                launch.x = fielder->xMovementDir;
                                launch.z = fielder->zMovementDir;
                                result = TRUE;
                                launch.y = 0.0f;
                                PSVECScale(&launch, sD_thwompConsts[VIDEO_RATE][2], &launch);
                                launch.y = sD_thwompConsts[VIDEO_RATE][3];
                                memcpy(&item->vel, &launch, sizeof(Vec));
                                item->rotVel.x = sD_thwompConsts[VIDEO_RATE][4];
                                item->frames = 0;
                                item->state = SD_THWOMP_STATE_KICKED;
                            }
                        } else {
                            g_Minigame.starDashStunType[p] = SD_STUN_JUST_HIT;
                            g_Minigame.starDashCollisionPushDelta[p].x = fielder->pos.x - item->pos.x;
                            g_Minigame.starDashCollisionPushDelta[p].z = fielder->pos.z - item->pos.z;
                            item->stunSfxPending = TRUE;
                            item->stunSfxFrames = 0;
                        }
                    }
                }
            }
        }
    }
    return result;
}

// .text:0x001379A0 size:0x170 mapped:0x80776A34
BOOL sD_IsBlockedByThwomp(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    SDThwomp* item;
    u32 player;
    u32 i;
    f32 y;
    f32 limit;
    f32 dx;
    f32 dz;

    for (player = 0; player < MINIGAME_PLAYER_COUNT; player++) {
        if (g_Minigame.playerSlots.fielderIndex[player] == fielderIndex) {
            break;
        }
    }
    if (player == g_Minigame.starDashStarHolderSigned) {
        return FALSE;
    }
    for (i = 0; i < sD_thwompCount; i++) {
        item = &g_Minigame.sD_thwomps[i];
        if (item->state == SD_THWOMP_STATE_GROUNDED || item->state == SD_THWOMP_STATE_RISE) {
            y = fielder->jumpY + (fielder->actionYOffset + fielder->pos.y);
            if (y < item->pos.y) {
                limit = fielder->height;
            } else {
                limit = 12.0f;
            }
            if (!(limit < fabs(y - item->pos.y))) {
                dx = fielder->pos.x + fielder->velocityX;
                dz = fielder->pos.z + fielder->velocityZ;
                dx = fabs(item->pos.x - dx);
                dz = fabs(item->pos.z - dz);
                if (dx < SD_THWOMP_HALF_X && dz < SD_THWOMP_HALF_Z) {
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

// .text:0x001373E0 size:0x5C0 mapped:0x80776474
u8 sD_CollideWithThwomps(VecSrcDst* segment, Vec* velocity, CollisionStruct* out, f32 radius) {
    SDSide sides[4] = {{-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}};
    SDThwomp* item;
    u32 i;
    u8 pushedOut;
    SDSide* side;
    Vec dstDiff;
    Vec toSrc;
    Vec toDst;
    Vec hit;
    Vec dir;
    f32 limit;
    f32 t;
    f32 ratio;
    f32 signX;
    f32 signZ;

    for (i = 0; i < sD_thwompCount; i++) {
        item = &g_Minigame.sD_thwomps[i];
        pushedOut = TRUE;
        if (item->state > SD_THWOMP_STATE_HOVER || item->state == SD_THWOMP_STATE_KICKED) {
            if (item->pos.y > -segment->dst.y) {
                limit = 2.0f * radius;
            } else {
                limit = 12.0f;
            }
            if (!(limit < fabs(item->pos.y + segment->dst.y))) {
                PSVECSubtract(&segment->dst, (Vec*)&item->pos, &dstDiff);
                if (!(fabs(dstDiff.x) > (SD_THWOMP_HALF_X + radius)) && !(fabs(dstDiff.z) > (SD_THWOMP_HALF_Z + radius))) {
                    if (PSVECMag(&dstDiff)) {
                        PSVECNormalize(&dstDiff, &toDst);
                    } else {
                        memset(&toDst, 0, sizeof(Vec));
                    }
                    PSVECSubtract(&segment->dst, &segment->src, &dir);
                    if (PSVECMag(&dir)) {
                        PSVECNormalize(&dir, &dir);
                    } else {
                        memset(&dir, 0, sizeof(Vec));
                    }
                    dir.y = 0.0f;
                    toDst.y = 0.0f;
                    if (!(PSVECDotProduct(&toDst, &dir) > 0.0f)) {
                        PSVECSubtract(&segment->src, (Vec*)&item->pos, &toSrc);
                        if (fabs(toSrc.x) <= (SD_THWOMP_HALF_X + radius) && fabs(toSrc.z) <= (SD_THWOMP_HALF_Z + radius)) {
                            PSVECSubtract(&segment->src, &segment->dst, &dir);
                            dir.y = 0.0f;
                            if (PSVECMag(&dir)) {
                                PSVECNormalize(&dir, &dir);
                                segment->dst.x = segment->src.x;
                                segment->dst.z = segment->src.z;
                                pushedOut = FALSE;
                                segment->src.x = 7.0f * dir.x + segment->src.x;
                                segment->src.z = 6.25f * dir.z + segment->src.z;
                            } else {
                                ratio = toDst.z / toDst.x;
                                signZ = toDst.z;
                                signX = toDst.x;
                                if (0.8928571343421936 < fabs(ratio)) {
                                    signZ = fabs(signZ) / signZ;
                                } else if (0.8928571343421936 > fabs(ratio)) {
                                    signX = fabs(signX) / signX;
                                } else {
                                    signZ = fabs(signZ) / signZ;
                                    signX = fabs(signX) / signX;
                                }
                                out->position.x = signX * (SD_THWOMP_HALF_X + radius) + item->pos.x;
                                out->position.y = -segment->src.y;
                                out->position.z = signZ * (SD_THWOMP_HALF_Z + radius) + item->pos.z;
                                out->normal.x = -1.0f * velocity->x;
                                out->normal.y = velocity->y;
                                out->normal.z = -1.0f * velocity->z;
                                return TRUE;
                            }
                        }
                        PSVECSubtract(&segment->dst, &segment->src, &dir);
                        side = (dir.x > 0.0f) ? &sides[0] : &sides[1];
                        side->d = side->nx * ((SD_THWOMP_HALF_X + radius) * (fabs(side->nx) / side->nx) + item->pos.x);
                        t = -(segment->src.x * side->nx + segment->src.z * side->nz - side->d) /
                            (dir.x * side->nx + dir.z * side->nz);
                        hit.x = dir.x * t + segment->src.x;
                        hit.y = -segment->src.y;
                        hit.z = dir.z * t + segment->src.z;
                        if (fabs(hit.z - item->pos.z) <= (SD_THWOMP_HALF_Z + radius) && t >= 0.0f) {
                            memcpy(&out->normal, velocity, sizeof(Vec));
                            out->normal.x *= -1.0f;
                        } else {
                            side = (dir.z > 0.0f) ? &sides[3] : &sides[2];
                            side->d = side->nz * (item->pos.z + (SD_THWOMP_HALF_Z + radius) * fabs(side->nz) / side->nz);
                            t = -(segment->src.x * side->nx + segment->src.z * side->nz - side->d) /
                                (dir.x * side->nx + dir.z * side->nz);
                            hit.x = dir.x * t + segment->src.x;
                            hit.y = -segment->src.y;
                            hit.z = dir.z * t + segment->src.z;
                            memcpy(&out->normal, velocity, sizeof(Vec));
                            out->normal.z *= -1.0f;
                        }
                        if (pushedOut) {
                            memcpy(&out->position, &hit, sizeof(Vec));
                        } else {
                            segment->dst.y *= -1.0f;
                            memcpy(&out->position, &segment->dst, sizeof(Vec));
                        }
                        return TRUE;
                    }
                }
            }
        }
    }
    return FALSE;
}

// .text:0x00137224 size:0x1BC mapped:0x807762B8
void sD_ThwompScatterCoins(Vec* pos) {
    u32 i;
    Vec coin;
    Vec diff;
    Vec kick;
    f32 strength;

    for (i = 0; i < SD_COIN_COUNT; i++) {
        if (g_Minigame.coinState[i] == SD_COIN_STATE_LOOSE && !(g_Minigame.coinPos[i].y > sD_coinPhysicsConsts[VIDEO_RATE][14]) &&
            !(g_Minigame.coinVelocity[i].y > 0.05)) {
            coin.x = g_Minigame.coinPos[i].x;
            coin.y = g_Minigame.coinPos[i].y;
            coin.z = g_Minigame.coinPos[i].z;
            PSVECSubtract(&coin, pos, &diff);
            strength = (36.0f - PSVECMag(&diff)) / 36.0f;
            diff.y = 0.0f;
            if (!PSVECMag(&diff)) {
                diff.z = -1.0f;
            }
            PSVECNormalize(&diff, &diff);
            kick.x = 0.0f;
            kick.z = 0.0f;
            kick.y = 0.05f * (2.0 * ((f32)rand() / 32767.0f - 0.5)) + 0.3f;
            PSVECScale(&kick, strength, &kick);
            PSVECAdd(&kick, (Vec*)&g_Minigame.coinVelocity[i], (Vec*)&g_Minigame.coinVelocity[i]);
        }
    }
}

// .text:0x001371E8 size:0x3C mapped:0x8077627C
void sD_StartCameraShake(void) {
    sD_cameraShakeFrames = sD_cameraShakeDuration[VIDEO_RATE];
    setCameraShakeCallback(sD_CameraShakeCallback);
}

// .text:0x001370A0 size:0x148 mapped:0x80776134
void sD_CameraShakeCallback(camera_803c639c_s* cam) {
    Vec offset;
    Mtx invView;

    memset(&offset, 0, sizeof(Vec));
    offset.y = sD_cameraShakeAmplitude * (2.0 * ((f32)rand() / 32767.0f - 0.5));
    PSMTXInverse(cam->view, invView);
    PSMTXMultVecSR(invView, &offset, &offset);
    cam->eye.x += offset.x;
    cam->eye.y += offset.y;
    cam->eye.z += offset.z;
    cam->target.x += offset.x;
    cam->target.y += offset.y;
    cam->target.z += offset.z;
    if (--sD_cameraShakeFrames <= 0) {
        sD_cameraShakeFrames = 0;
        clearCameraShakeCallback();
    }
}

// .text:0x00136EA4 size:0x1FC mapped:0x80775F38
void sD_UpdatePowerup(void) {
    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        g_Minigame.playerIDWithPowerup[0] = -1;
        g_Minigame.powerup.activeInd = SD_POWERUP_NONE;
    } else if (g_Minigame.powerup.activeInd != SD_POWERUP_NONE) {
        sD_UpdateLoosePowerup(&g_Minigame.powerup);
    } else {
        sD_UpdatePowerupTimer(&g_Minigame.powerup);
    }
}

// .text:0x00136CF4 size:0x1B0 mapped:0x80775D88
void sD_UpdatePowerupTimer(MinigamePowerupStruct* powerup) {
    f32 angle;

    if (g_Minigame.playerIDWithPowerup[0] != -1) {
        if (--g_Minigame.powerupHoldFrames <= 0) {
            if ((s8)g_Minigame.starDashStarHolder != g_Minigame.playerIDWithPowerup[0]) {
                clearActorTevCallback(g_Minigame.playerIDWithPowerup[0]);
            }
            g_Minigame.playerIDWithPowerup[0] = -1;
        }
    } else {
        powerup->timer--;
        if (powerup->timer <= 0) {
            if ((s8)(rand() % 100 - sD_powerupRollThreshold) < 0) {
                powerup->activeInd = SD_POWERUP_SPEED_UP;
            } else {
                powerup->activeInd = SD_POWERUP_SLOW_DOWN;
            }
            powerup->pos.x = sD_starSpawnPos.x;
            powerup->pos.y = sD_starSpawnPos.y;
            powerup->pos.z = sD_starSpawnPos.z;
            powerup->velocity.y = sD_powerupConsts[VIDEO_RATE].launchSpeedY;
            angle = 360.0f * ((f32)rand() / 32767.0f);
            angle = 0.017453292f * angle;
            powerup->velocity.x = sD_powerupConsts[VIDEO_RATE].launchSpeed * (f32)cos(angle);
            powerup->velocity.z = sD_powerupConsts[VIDEO_RATE].launchSpeed * (f32)sin(angle);
            powerup->timer = sD_powerupTimers[VIDEO_RATE][1];
        }
    }
}

// .text:0x0013688C size:0x468 mapped:0x80775920
void sD_UpdateLoosePowerup(MinigamePowerupStruct* powerup) {
    VecSrcDst probe;
    CollisionStruct hit;
    f32 bestDistSq;
    f32 dx;
    f32 dz;
    f32 distSq;
    f32 reach;
    int p;
    int best;
    InMemFielder* fielder;

    probe.src.x = powerup->pos.x;
    probe.src.y = -powerup->pos.y;
    probe.src.z = powerup->pos.z;
    powerup->velocity.y += sD_powerupConsts[VIDEO_RATE].gravity;
    powerup->pos.x = powerup->velocity.x + powerup->pos.x;
    powerup->pos.y = powerup->velocity.y + powerup->pos.y;
    powerup->pos.z = powerup->velocity.z + powerup->pos.z;
    if (powerup->pos.y < 0.0f) {
        powerup->pos.y = 0.0f;
        powerup->velocity.y = 0.0f;
    }
    sdBounce(&powerup->pos, &powerup->velocity, &probe, &hit);
    probe.dst.x = powerup->pos.x;
    probe.dst.y = -powerup->pos.y;
    probe.dst.z = powerup->pos.z;
    if (sD_CollideWithThwomps(&probe, (Vec*)&powerup->velocity, &hit, sD_powerupConsts[VIDEO_RATE].radius)) {
        powerup->pos.x = hit.position.x;
        powerup->pos.y = hit.position.y;
        powerup->pos.z = hit.position.z;
        memcpy(&powerup->velocity, &hit.normal, sizeof(Vec));
        sdBounce(&powerup->pos, &powerup->velocity, &probe, &hit);
    }
    bestDistSq = 99999.9f;
    for (p = 0, best = -1; p < MINIGAME_PLAYER_COUNT; p++) {
        if (g_Minigame.playerSlots.fielderIndex[p] >= 0 &&
            (g_Minigame.starDashStunType[p] == SD_STUN_NONE || g_Minigame.starDashStunType[p] == SD_STUN_RECOVERING)) {
            fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[p]];
            if (fielder->isJump == 0 || fielder->jumpCountUp <= 3) {
                if (!(fielder->height + fielder->actionYOffset < powerup->pos.y)) {
                    reach = fielderHitRadius_ByWeight[fielder->Weight] + sD_powerupConsts[VIDEO_RATE].radius;
                    dx = fielder->pos.x - powerup->pos.x;
                    dz = fielder->pos.z - powerup->pos.z;
                    reach *= reach;
                    distSq = dx * dx + dz * dz;
                    if (distSq < reach &&
                        distSq < bestDistSq) {
                        bestDistSq = distSq;
                        best = p;
                    }
                }
            }
        }
    }
    if (best >= 0) {
        g_Minigame.playerIDWithPowerup[0] = best;
        g_Minigame.powerupHoldFrames = sD_powerupTimers[VIDEO_RATE][2];
        if (g_Minigame.powerup.activeInd == SD_POWERUP_SLOW_DOWN) {
            if ((s8)g_Minigame.starDashStarHolder == best) {
                starDash_stopSparks(g_Minigame.starDashStarHolder);
                clearActorTevCallback(best);
                g_Minigame.starDashStarHolderSigned = -1;
            }
            g_Minigame.sD_powerupSpeedFactor = &sD_powerupConsts[VIDEO_RATE].slowDownFactor;
            callSfx(SFX_MINI_POWERUP_SLOW_DOWN);
            kinoko_startPulseGlow(best, 0);
        } else {
            g_Minigame.sD_powerupSpeedFactor = &sD_powerupConsts[VIDEO_RATE].speedUpFactor;
            callSfx(SFX_MINI_POWERUP_SPEED_UP);
            kinoko_startRibbon(best);
        }
        powerup->activeInd = SD_POWERUP_NONE;
        powerup->timer = sD_powerupTimers[VIDEO_RATE][0];
    } else {
        powerup->timer--;
        if (powerup->timer <= 0) {
            powerup->activeInd = SD_POWERUP_NONE;
            powerup->timer = sD_powerupTimers[VIDEO_RATE][0];
        }
    }
}

// .text:0x00136220 size:0x66C mapped:0x807752B4
void sD_UpdateStuns(void) {
    InMemFielder* fielder;
    int p;
    VecSrcDst probe;
    CollisionStruct hit;
    u32 type;
    f32 len;
    f32 dx;
    f32 dz;
    f32 dist;

    for (p = 0; p < MINIGAME_PLAYER_COUNT; p++) {
        if (g_Minigame.playerSlots.fielderIndex[p] < 0) {
            continue;
        }
        fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[p]];
        if (fielder->onFire == 0) {
            if (g_Minigame.starDashStunType[p] == SD_STUN_JUST_HIT) {
                len = VEC_LENGTH_XZ(&g_Minigame.starDashCollisionPushDelta[p]);
                g_Minigame.starDashCollisionPushDelta[p].x *= sD_stunPushFactors[VIDEO_RATE][0] / len;
                g_Minigame.starDashCollisionPushDelta[p].z *= sD_stunPushFactors[VIDEO_RATE][0] / len;
                g_Minigame.starDashCollisionPushDelta[p].y = 0.0f;
                g_Minigame.sD_stunFrames[p] = 0;
                g_Minigame.starDashStunType[p] = SD_STUN_STUNNED;
                if (g_Minigame.playerIDWithPowerup[0] == p) {
                    clearActorTevCallback(g_Minigame.playerIDWithPowerup[0]);
                    g_Minigame.playerIDWithPowerup[0] = -1;
                }
                sD_DropCoins(p);
                callSfx(SFX_MINI_STAR_DASH_STUN);
                playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
                rumblePlayer(g_Minigame.playerSlots.characterIndex[p], 2);
            } else if (g_Minigame.starDashStunType[p] == SD_STUN_STUNNED) {
                g_Minigame.sD_stunFrames[p]++;
                len = VEC_LENGTH_XZ(&g_Minigame.starDashCollisionPushDelta[p]);
                if (len > 0.0f) {
                    probe.src.x = fielder->pos.x;
                    probe.src.y = -1.0f;
                    probe.src.z = fielder->pos.z;
                    probe.dst.x = 2.0f * g_Minigame.starDashCollisionPushDelta[p].x + fielder->pos.x;
                    probe.dst.y = -1.0f;
                    probe.dst.z = 2.0f * g_Minigame.starDashCollisionPushDelta[p].z + fielder->pos.z;
                    type = checkCollision(&probe, &hit, 0, FALSE);
                    if (type) {
                        g_Minigame.starDashCollisionPushDelta[p].x = 0.0f;
                        g_Minigame.starDashCollisionPushDelta[p].z = 0.0f;
                    }
                    fielder->pos.x += g_Minigame.starDashCollisionPushDelta[p].x;
                    fielder->pos.y += g_Minigame.starDashCollisionPushDelta[p].y;
                    fielder->pos.z += g_Minigame.starDashCollisionPushDelta[p].z;
                    g_Minigame.starDashCollisionPushDelta[p].x *= sD_stunPushFactors[VIDEO_RATE][1];
                    g_Minigame.starDashCollisionPushDelta[p].z *= sD_stunPushFactors[VIDEO_RATE][1];
                }
                if (g_Minigame.sD_stunFrames[p] > sD_frameConsts[VIDEO_RATE][1]) {
                    g_Minigame.starDashStunType[p] = SD_STUN_RECOVERING;
                    fielder->velocityX = 0.0f;
                    fielder->velocityZ = 0.0f;
                    g_Minigame.sD_stunFrames[p] = 0;
                    fielder->currentVelocity = 0.0f;
                }
            } else if (g_Minigame.starDashStunType[p] == SD_STUN_RECOVERING) {
                g_Minigame.sD_stunFrames[p]++;
                if (g_Minigame.sD_stunFrames[p] > sD_frameConsts[VIDEO_RATE][2]) {
                    g_Minigame.starDashStunType[p] = SD_STUN_NONE;
                }
            }
        }
#if VERSION >= VERSION_JP // the demos don't push a player out of a wall
        probe.src.x = fielder->pos.x;
        probe.src.y = -1.0f;
        probe.src.z = fielder->pos.z;
        probe.dst.x = fielder->pos.x;
        probe.dst.y = 1.0f;
        probe.dst.z = fielder->pos.z;
        type = checkCollision(&probe, &hit, 0, FALSE) & (BALL_COLLISION_TYPE_FOUL - 1);
        if (!(type != BALL_COLLISION_TYPE_WALL && type != BALL_COLLISION_TYPE_STRUCTURE &&
              type - BALL_COLLISION_TYPE_PIT_WALL > BALL_COLLISION_TYPE_PIT - BALL_COLLISION_TYPE_PIT_WALL &&
              type != BALL_COLLISION_TYPE_UNCLIMBABLE_WALL)) {
            // BUG: takes the Z distance from the X coordinate.
            dz = base_MoundCoordinates[4].x - fielder->pos.z;
            dx = base_MoundCoordinates[4].x - fielder->pos.x;
            dist = dolsqrtf2(dx * dx + dz * dz);
            if (dist == 0.0f) {
                fielder->pos.x = sD_fielderStartPositions[p].x;
                fielder->pos.z = sD_fielderStartPositions[p].z;
            } else {
                dx /= dist;
                dz /= dist;
                if (dist < 7.0f) {
                    fielder->pos.x -= 0.2f * dx;
                    fielder->pos.z -= 0.2f * dz;
                } else {
                    fielder->pos.x += 0.2f * dx;
                    fielder->pos.z += 0.2f * dz;
                }
            }
        }
#endif
    }
}

// .text:0x001360BC size:0x164 mapped:0x80775150
void sD_DropCoins(int player) {
    InMemFielder* fielder;
    int i;
    int count;
    int n;
    int points;

    fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[player]];
    g_Minigame.hudPulseInd[player] = TRUE;
    n = sD_frameConsts[VIDEO_RATE][3];
    points = g_Minigame.miniGameCurrentPoints[player];
    if (points < n) {
        n = points;
    }
    if (n == 0) {
        return;
    }

    for (i = 0, count = 0; i < 50; i++) {
        if (g_Minigame.coinState[i] == SD_COIN_STATE_FREE) {
            g_Minigame.coinPos[i].x = fielder->pos.x;
            g_Minigame.coinPos[i].y = fielder->pos.y;
            g_Minigame.coinPos[i].z = fielder->pos.z;
            g_Minigame.coinPos[i].y = fielder->height;
            g_Minigame.coinVelocity[i].y = sD_coinPhysicsConsts[VIDEO_RATE][18];
            getComponentsFromSAng(RandomInt_Sim(0x1000), &g_Minigame.coinVelocity[i].x,
                                  &g_Minigame.coinVelocity[i].z);
            {
                f32 speed = RandomF32_Game_Range(sD_coinPhysicsConsts[VIDEO_RATE][16], sD_coinPhysicsConsts[VIDEO_RATE][17]);
                g_Minigame.coinVelocity[i].x *= speed;
                g_Minigame.coinVelocity[i].z *= speed;
            }
            g_Minigame.coinState[i] = SD_COIN_STATE_LOOSE;
            g_Minigame.coinFrameCounter[i] = 0;
            g_Minigame.sD_spawnedCoins++;
            count++;
            if (count >= n) {
                break;
            }
        }
    }
    callSfx(SFX_MINI_STAR_DASH_COINS_SCATTER);
    g_Minigame.miniGameCurrentPoints[player] -= n;
}

// .text:0x00136048 size:0x74 mapped:0x807750DC
void sD_RotateFireBars(void) {
    s32 p;

    for (p = 0; p < (s32)ARRAY_SIZE(g_Minigame.sD_fireBarAngles); p++) {
        g_Minigame.sD_fireBarAngles[p] += sD_fireBarAngleStep;
        g_Minigame.sD_fireBarAngles[p] = normalizeAngle(g_Minigame.sD_fireBarAngles[p]);
    }
}

// .text:0x00135FF4 size:0x54 mapped:0x80775088
void sD_CheckFireBarStart(void) {
    int start = sD_fireBarWaveTimes[g_Minigame.sD_fireBarWave][0] * MINIGAME_FRAMES_PER_SECOND;

    if (start == g_Minigame.minigameElapsedFrames) {
        g_Minigame.starDashFireBarPhase = SD_FIRE_BAR_GROWING;
        g_Minigame.sD_fireBarFrames = 0;
        g_Minigame.sD_fireBarExtent = 0.0f;
        g_Minigame.sD_fireBarWave++;
    }
}

// .text:0x00135F4C size:0xA8 mapped:0x80774FE0
void sD_FireBarGrow(void) {
    g_Minigame.sD_fireBarFrames++;
    g_Minigame.sD_fireBarExtent = (f32)g_Minigame.sD_fireBarFrames / (f32)sD_fireBarGrowParams[0];
    sD_UpdateFireBars();
    if (g_Minigame.sD_fireBarFrames >= sD_fireBarGrowParams[0]) {
        g_Minigame.starDashFireBarPhase = SD_FIRE_BAR_OUT;
    }
}

// .text:0x00135E98 size:0xB4 mapped:0x80774F2C
void sD_FireBarShrink(void) {
    g_Minigame.sD_fireBarFrames++;
    g_Minigame.sD_fireBarExtent = 1.0f - (f32)g_Minigame.sD_fireBarFrames / (f32)sD_fireBarGrowParams[0];
    sD_UpdateFireBars();
    if (g_Minigame.sD_fireBarFrames >= sD_fireBarGrowParams[0]) {
        g_Minigame.starDashFireBarPhase = SD_FIRE_BAR_OFF;
    }
}

// .text:0x00135E38 size:0x60 mapped:0x80774ECC
void sD_FireBarHold(void) {
    int end;

    sD_UpdateFireBars();
    end = sD_fireBarWaveTimes[g_Minigame.sD_fireBarWave - 1][1] * MINIGAME_FRAMES_PER_SECOND;
    if (end == g_Minigame.minigameElapsedFrames) {
        g_Minigame.starDashFireBarPhase = SD_FIRE_BAR_SHRINKING;
        g_Minigame.sD_fireBarFrames = 0;
    }
}

// .text:0x00135C18 size:0x220 mapped:0x80774CAC
void sD_UpdateFireBars(void) {
    int p;
    int k;
    int idx;
    f32 vx;
    f32 vz;
    f32 span;
    f32 outerR;
    f32 stepLen;
    f32 d;

    span = g_Minigame.sD_fireBarExtent * sD_fireBarRadii[1] - sD_fireBarRadii[0];
    stepLen = (sD_fireBarRadii[1] - sD_fireBarRadii[0]) / (f32)sD_fireBarGrowParams[1];
    outerR = span + sD_fireBarRadii[0];
    for (p = 0, idx = 0; p < (s32)ARRAY_SIZE(g_Minigame.sD_fireBarAngles); p++) {
        getComponentsFromSAng(g_Minigame.sD_fireBarAngles[p], &vx, &vz);
        g_Minigame.sD_fireBars[p].start.x = vx * sD_fireBarRadii[0] + sD_fireBarCenter.x;
        g_Minigame.sD_fireBars[p].start.z = vz * sD_fireBarRadii[0] + sD_fireBarCenter.z;
        g_Minigame.sD_fireBars[p].end.x = vx * outerR + sD_fireBarCenter.x;
        g_Minigame.sD_fireBars[p].end.z = vz * outerR + sD_fireBarCenter.z;
        vx = (g_Minigame.sD_fireBars[p].end.x - g_Minigame.sD_fireBars[p].start.x) / span;
        vz = (g_Minigame.sD_fireBars[p].end.z - g_Minigame.sD_fireBars[p].start.z) / span;
        d = span;
        for (k = 0; k < sD_fireBarGrowParams[1]; k++, idx++) {
            g_Minigame.sD_fireBarFlames[idx].pos.x = vx * d + g_Minigame.sD_fireBars[p].start.x;
            g_Minigame.sD_fireBarFlames[idx].pos.z = vz * d + g_Minigame.sD_fireBars[p].start.z;
            if (d < 0.0f) {
                g_Minigame.sD_fireBarFlames[idx].active = FALSE;
            } else {
                d -= stepLen;
                if (g_Minigame.sD_fireBarFlames[idx].active) {
                    starDash_drawFireBarTrail(idx, g_Minigame.sD_fireBarFlames[idx].pos.x, -g_Minigame.sD_fireBarFlames[idx].pos.y, g_Minigame.sD_fireBarFlames[idx].pos.z);
                } else {
                    minigameTrail_setPoint(idx, g_Minigame.sD_fireBarFlames[idx].pos.x, -g_Minigame.sD_fireBarFlames[idx].pos.y, g_Minigame.sD_fireBarFlames[idx].pos.z);
                    g_Minigame.sD_fireBarFlames[idx].active = TRUE;
                }
            }
        }
    }
}

// .text:0x00135A64 size:0x1B4 mapped:0x80774AF8
void sD_FireBarBurnPlayers(void) {
    InMemFielder* fielder;
    int p;
    int k;
    int angle;
    int diff;
    f32 dist;

    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING && !(g_Minigame.sD_fireBarExtent < 0.3f)) {
        for (p = 0; p < SD_PLAYER_COUNT; p++) {
            if (g_Minigame.playerSlots.fielderIndex[p] < 0) {
                continue;
            }
            if (p == g_Minigame.starDashStarHolderSigned) {
                continue;
            }
            if (g_Minigame.starDashStunType[p] != SD_STUN_NONE) {
                continue;
            }
            fielder = &SD_FIELDER(p);
            if (fielder->isJump != 0 && fielder->jumpCountUp > 3) {
                continue;
            }
            angle = calculateAngleFromCoordinates(fielder->pos.x - sD_starSpawnPos.x, fielder->pos.z - sD_starSpawnPos.z);
            for (k = 0; k < (int)ARRAY_SIZE(g_Minigame.sD_fireBars); k++) {
                diff = getDifferenceInAngle(angle, g_Minigame.sD_fireBarAngles[k]);
                if (diff > 0x200) {
                    continue;
                }
                dist = calculateBallInterceptDistance(&g_Minigame.sD_fireBars[k].start, &g_Minigame.sD_fireBars[k].end, &fielder->pos, NULL);
                if (dist < sD_fireBarRadii[2] + fielderHitRadius_ByWeight[fielder->Weight] && dist >= 0.0f) {
                    sD_DropCoins(p);
                    g_Minigame.starDashStunType[p] = SD_STUN_RECOVERING;
                    g_Minigame.sD_stunFrames[p] = 0;
                    fielder_setOnFire(g_Minigame.playerSlots.fielderIndex[p], 2);
                    rumblePlayer(g_Minigame.playerSlots.characterIndex[p], 2);
                    break;
                }
            }
        }
    }
}

// .text:0x00135924 size:0x140 mapped:0x807749B8
void sD_PushCoinsOutOfPillar(void) {
    u32 i;

#if VERSION <= VERSION_JP
    for (i = 0; i < 4; i++) {
        Vec* pos = (Vec*)&g_Fielders[i].pos;
        if (pos != NULL) {
            sD_KeepOutOfPillar(pos);
        }
    }

#endif
    for (i = 0; i < SD_COIN_COUNT; i++) {
        if (g_Minigame.coinState[i] == SD_COIN_STATE_LOOSE && g_Minigame.coinPos[i].y < 3.0f) {
            sD_KeepOutOfPillar((Vec*)&g_Minigame.coinPos[i]);
        }
    }
}

// .text:0x0013583C size:0xE8 mapped:0x807748D0
void sD_KeepOutOfPillar(Vec* pos) {
    Vec center = {0.0f, 0.0f, 20.0f};
    Vec diff;

    if (pos == NULL) {
        return;
    }
    PSVECSubtract(pos, &center, &diff);
    diff.y = 0.0f;
    if (PSVECMag(&diff) <= 3.5f) {
        sD_PushToPillarEdge(pos, &diff);
    }
}

// .text:0x001357A4 size:0x98 mapped:0x80774838
void sD_PushToPillarEdge(Vec* out, Vec* dir) {
    Vec base = {0.0f, 0.0f, 20.0f};
    Vec offset;

    if (!out || !dir) {
        return;
    }
    PSVECNormalize(dir, &offset);
    PSVECScale(&offset, 3.5f, &offset);
    out->x = base.x + offset.x;
    out->z = base.z + offset.z;
}

// .text:0x001356F8 size:0xAC mapped:0x8077478C
void sD_InitAI(void) {
    SDAI* players = g_Minigame.sD_aiState.ai;
    SDAI* ai;
    u8 strength;
    u32 i;

    memset(&g_Minigame.aiInputs, 0, 0x78);
    i = 0;
    do {
        ai = &players[i];
        strength = g_Minigame.playerSlots.aiStrength[i];
        ai->angle = -1;
        ai->avoidMargin = RandomInt_Game(100) < sD_aiFireBarWideAvoidChance[strength] ? 3.0f : 1.5f;
    } while (++i < SD_PLAYER_COUNT);
}

// .text:0x00135698 size:0x60 mapped:0x8077472C
int sD_CompareCoinEntries(const void* a, const void* b) {
    const SDCoinEntry* ea = a;
    const SDCoinEntry* eb = b;

    if (ea->valid != 0 && eb->valid == 0) {
        return -1;
    }
    if (ea->valid == 0 && eb->valid != 0) {
        return 1;
    }
    if (ea->score < eb->score) {
        return -1;
    }
    return ea->score > eb->score;
}

// .text:0x0013564C size:0x4C mapped:0x807746E0
int sD_GetQuadrant(f32 x, f32 z) {
    if (x >= 0.0f) {
        if (z >= 0.0f) {
            return 0;
        }
        return 3;
    }
    if (z >= 0.0f) {
        return 1;
    }
    return 2;
}

// .text:0x00135600 size:0x4C mapped:0x80774694
void sD_ToFireBarSpace(f32 x, f32 z, f32* outX, f32* outZ) {
    SDAIState* st = &g_Minigame.sD_aiState;

    x -= sD_fireBarCenter.x;
    z -= sD_fireBarCenter.z;
    *outX = x * st->rotCos - z * st->rotSin;
    *outZ = x * st->rotSin + z * st->rotCos;
}

#pragma dont_inline on // the compiler would inline this into its caller
// .text:0x00135520 size:0xE0 mapped:0x807745B4
u32 sD_FireBarZone(f32 x, f32 z, f32 radius) {
    if (x >= 0.0f) {
        if (z >= 0.0f) {
            if (z <= radius) {
                return 1;
            }
            if (x <= radius) {
                return 2;
            }
        } else {
            if (x <= radius) {
                return 1;
            }
            if (z >= -radius) {
                return 2;
            }
        }
    } else {
        if (z >= 0.0f) {
            if (x >= -radius) {
                return 1;
            }
            if (z <= radius) {
                return 2;
            }
        } else {
            if (z >= -radius) {
                return 1;
            }
            if (x >= -radius) {
                return 2;
            }
        }
    }
    return 0;
}
#pragma dont_inline reset

// .text:0x001354BC size:0x64 mapped:0x80774550
BOOL sD_IsNearThwomp(u32 item, f32 x, f32 z) {
    BOOL result = FALSE;
    f32 dx = fabs(g_Minigame.sD_thwomps[item].pos.x - x);
    f32 dz = fabs(g_Minigame.sD_thwomps[item].pos.z - z);

    if (dx <= 4.7f && dz <= 4.325f) {
        result = TRUE;
    }
    return result;
}

// .text:0x001350BC size:0x400 mapped:0x80774150
SDCoinEntry* sD_AIRankCoins(u32 player, u32 quadrant, u32 count, SDCoinEntry* coins) {
    u32 strength = g_Minigame.playerSlots.aiStrength[player];
    u32 k;
    u32 j;
    u32 i;
    f32 x;
    f32 z;
    f32 dx;
    f32 dz;
    f32 dist;
    InMemFielder* fielder;

    if (count != 0) {
        i = 0;
        do {
            coins[i].valid = TRUE;
            z = g_Minigame.coinPos[coins[i].coin].z;
            x = g_Minigame.coinPos[coins[i].coin].x;
            dx = x - sD_fireBarCenter.x;
            dz = z - sD_fireBarCenter.z;
            if (dx * dx + dz * dz < 20.25f) {
                coins[i].valid = FALSE;
            } else if (player != g_Minigame.starDashStarHolderSigned) {
                if (g_Minigame.starDashStarHolderSigned >= 0) {
                    fielder = &g_Fielders[g_Minigame.playerSlots.fielderIndex[g_Minigame.starDashStarHolderSigned]];
                    dx = x - fielder->pos.x;
                    dz = z - fielder->pos.z;
                    if (dx * dx + dz * dz <= sD_aiHolderChaseRadii[strength] * sD_aiHolderChaseRadii[strength]) {
                        coins[i].valid = FALSE;
                    }
                }
                if (coins[i].valid) {
                    j = 0;
                    do {
                        if (g_Minigame.sD_thwomps[j].state >= SD_THWOMP_STATE_HOVER && g_Minigame.sD_thwomps[j].state <= SD_THWOMP_STATE_GROUNDED && sD_IsNearThwomp(j, x, z)) {
                            coins[i].valid = FALSE;
                            break;
                        }
                    } while (++j < sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty]);
                }
                if (coins[i].valid && g_Minigame.powerup.activeInd == SD_POWERUP_SLOW_DOWN) {
                    dx = x - g_Minigame.powerup.pos.x;
                    dz = z - g_Minigame.powerup.pos.z;
                    if (dx * dx + dz * dz <= sD_aiPowerup2Radii[strength] * sD_aiPowerup2Radii[strength]) {
                        coins[i].valid = FALSE;
                    }
                }
            }
            dx = g_Minigame.coinPos[coins[i].coin].x - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.x;
            dz = g_Minigame.coinPos[coins[i].coin].z - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.z;
            coins[i].score = dx * dx + dz * dz;
            for (k = 0; k < g_Minigame.miniGameNumberOfParticipants; k++) {
                if (k == player) {
                    continue;
                }
                dx = g_Minigame.coinPos[coins[i].coin].x - g_Fielders[g_Minigame.playerSlots.fielderIndex[k]].pos.x;
                dz = g_Minigame.coinPos[coins[i].coin].z - g_Fielders[g_Minigame.playerSlots.fielderIndex[k]].pos.z;
                dist = dx * dx + dz * dz;
                if (dist < 36.0f && dist < coins[i].score) {
                    coins[i].score += 100.0f;
                }
            }
            if (g_Minigame.starDashFireBarPhase != SD_FIRE_BAR_OFF && player != g_Minigame.starDashStarHolderSigned) {
                if (coins[i].quadrant == ((quadrant + 1) & 3)) {
                    coins[i].score += 10000.0f;
                } else if (coins[i].quadrant == ((quadrant + 2) & 3)) {
                    coins[i].score += 400.0f;
                }
                if (sD_FireBarZone(coins[i].x, coins[i].z, 2.0f * sD_fireBarRadii[2])) {
                    coins[i].valid = FALSE;
                }
            }
        } while (++i < count);
        insertionSort(sD_CompareCoinEntries, coins, coins, sizeof(SDCoinEntry), count);
        return coins;
    }
    return NULL;
}

// .text:0x00134D4C size:0x370 mapped:0x80773DE0
u32 sD_SegmentHitsCircle(f32 cx, f32 cz, f32 radius, f32 ax, f32 az, f32 bx, f32 bz) {
    VecXZ delta;
    f32 dist;
    f32 ez;
    f32 ex;
    f32 len;
    f32 nx;
    f32 nz;
    f32 t;
    f32 disc;
    f32 sqX;
    f32 sqZ;

    delta.z = cz;
    delta.x = cx;
    delta.x -= ax;
    delta.z -= az;
    sqX = delta.x * delta.x;
    sqZ = delta.z * delta.z;
    dist = dolsqrtf2(sqX + sqZ);
    ex = bx - ax;
    ez = bz - az;
    sqX = ex * ex;
    sqZ = ez * ez;
    len = dolsqrtf2(sqX + sqZ);
    nz = ez / len;
    nx = ex / len;
    t = delta.x * nx + delta.z * nz;
    if (dist < radius) {
        return 1;
    }
    if (dist == radius && t > 0.0f) {
        return 2;
    }
    if (t > 0.0f) {
        disc = t * t + (radius * radius - dist * dist);
        if (disc >= 0.0f && t - dolsqrtf2(disc) <= len) {
            return 3;
        }
    }
    return 0;
}

// .text:0x00134C80 size:0xCC mapped:0x80773D14
u32 sD_AIPathBlocked(u32 player, int a, u32 b, f32 x, f32 z) {
    if (g_Minigame.starDashFireBarPhase != SD_FIRE_BAR_OFF && player != (s8)g_Minigame.starDashStarHolder) {
        if (b == ((a + 1) & 3) || b == ((a + 2) & 3)) {
            return TRUE;
        }
    }
    return !!sD_SegmentHitsCircle(sD_fireBarCenter.x, sD_fireBarCenter.z, 4.5f,
                         g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.x,
                         g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.z, x, z);
}

// .text:0x0013493C size:0x344 mapped:0x807739D0
int sD_AIRouteAroundCenter(u32 player, f32* targetX, f32* targetZ, u32 depth) {
    f32 angle;
    f32 x1;
    f32 z1;
    f32 x2;
    f32 z2;
    f32 dx;
    f32 dz;
    f32 dist1;
    f32 dist2;
    f32 rotX;
    f32 rotZ;

    dx = *targetX - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.x;
    dz = *targetZ - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.z;
    angle = atan2(dz, dx);
    if (g_Minigame.starDashFireBarPhase != SD_FIRE_BAR_OFF && player != (s8)g_Minigame.starDashStarHolder) {
        angle += HALF_PI;
        angle = radianAngleReduction(angle);
        *targetX = 8.0f * COSF(angle) + sD_fireBarCenter.x;
        *targetZ = 8.0f * SINF(angle) + sD_fireBarCenter.z;
    } else {
        angle = radianAngleReduction(angle - HALF_PI);
        x1 = 8.0f * COSF(angle) + sD_fireBarCenter.x;
        z1 = 8.0f * SINF(angle) + sD_fireBarCenter.z;
        dx = x1 - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.x;
        dz = z1 - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.z;
        angle += PI;
        // BUG: adds dz twice where dz * dz was meant, here and for dist2.
        dist1 = dz + (dx * dx + dz);
        angle = radianAngleReduction(angle);
        x2 = 8.0f * COSF(angle) + sD_fireBarCenter.x;
        z2 = 8.0f * SINF(angle) + sD_fireBarCenter.z;
        dx = x2 - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.x;
        dz = z2 - g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.z;
        dist2 = dz + (dx * dx + dz);
        if (dist1 < dist2) {
            *targetX = x1;
            *targetZ = z1;
        } else {
            *targetX = x2;
            *targetZ = z2;
        }
    }
    if (depth != 0) {
        if (sD_SegmentHitsCircle(sD_fireBarCenter.x, sD_fireBarCenter.z, 4.5f,
                        g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.x,
                        g_Fielders[g_Minigame.playerSlots.fielderIndex[player]].pos.z, *targetX, *targetZ)) {
            sD_AIRouteAroundCenter(player, targetX, targetZ, depth - 1);
        }
    }
    sD_ToFireBarSpace(*targetX, *targetZ, &rotX, &rotZ);
    return sD_GetQuadrant(rotX, rotZ);
}

// .text:0x00134918 size:0x24 mapped:0x807739AC
int sD_CompareTargetDist(const void* a, const void* b) {
    if (((const SDTargetEntry*)a)->distSq < ((const SDTargetEntry*)b)->distSq) {
        return -1;
    }
    return ((const SDTargetEntry*)a)->distSq > ((const SDTargetEntry*)b)->distSq;
}

// .text:0x00134908 size:0x10 mapped:0x8077399C
int sD_CompareTargetPoints(const void* a, const void* b) {
    return ((const SDTargetEntry*)b)->points - ((const SDTargetEntry*)a)->points;
}

// .text:0x00134658 size:0x2B0 mapped:0x807736EC
void sD_AIPickTargetPlayer(u32 target, f32* outX, f32* outZ, u32* outQuadrant) {
    SDTargetEntry entries[4];
    u32 i;
    u32 count;
    f32 dx;
    f32 dz;

    count = 0;
    i = 0;
    do {
        InMemFielder* other;
        InMemFielder* self;

        if (i == target) {
            continue;
        }
        if (g_Minigame.starDashStunType[i] != SD_STUN_NONE) {
            continue;
        }
        other = &g_Fielders[g_Minigame.playerSlots.fielderIndex[i]];
        if (other->onFire != 0) {
            continue;
        }
        self = &g_Fielders[g_Minigame.playerSlots.fielderIndex[target]];
        dx = other->pos.x - self->pos.x;
        dz = other->pos.z - self->pos.z;
        entries[count].distSq = dx * dx + dz * dz;
        entries[count].points = g_Minigame.miniGameCurrentPoints[i];
        entries[count].player = i;
        count++;
    } while (++i < MINIGAME_PLAYER_COUNT);
    if (count != 0) {
        u32 k;
        insertionSort(sD_CompareTargetDist, entries, entries, 8, count);
        k = 0;
        do {
            if (entries[k].distSq <= 4.0f && entries[k].points > 0) {
                *outX = g_Fielders[g_Minigame.playerSlots.fielderIndex[entries[k].player]].pos.x;
                *outZ = g_Fielders[g_Minigame.playerSlots.fielderIndex[entries[k].player]].pos.z;
                *outQuadrant = sD_GetQuadrant(*outX, *outZ);
                return;
            }
        } while (++k < count);
        insertionSort(sD_CompareTargetPoints, entries, entries, 8, count);
        if (entries[0].points > 0) {
            *outX = g_Fielders[g_Minigame.playerSlots.fielderIndex[entries[0].player]].pos.x;
            *outZ = g_Fielders[g_Minigame.playerSlots.fielderIndex[entries[0].player]].pos.z;
            *outQuadrant = sD_GetQuadrant(*outX, *outZ);
        }
    }
}

// .text:0x001345AC size:0xAC mapped:0x80773640
s16 sD_AITurnToward(s16 a, s16 b, u32 c) {
    s16 step;

    if (a < 0 || b < 0) {
        return b;
    }
    step = angleDifferenceNormalized(b, a) / sD_aiTurnDivisors[VIDEO_RATE][c];
    if (step == 0 || __abs(step) > 1500) {
        return b;
    }
    return normalizeAngle(a + step);
}

// .text:0x001344BC size:0xF0 mapped:0x80773550
BOOL sD_IsAheadAroundCenter(int a, int b) {
    f32 bX;
    f32 bZ;
    f32 aAngle;
    s16 bAngle;

    bX = SD_FIELDER((s32)b).pos.x - sD_fireBarCenter.x;
    bZ = SD_FIELDER((s32)b).pos.z - sD_fireBarCenter.z;
    aAngle = atan2(SD_FIELDER((s32)a).pos.z - sD_fireBarCenter.z,
                   SD_FIELDER((s32)a).pos.x - sD_fireBarCenter.x);
    bAngle = radToShortAngle(atan2(bZ, bX));
    return angleDifferenceNormalized(radToShortAngle(aAngle), bAngle) >= 0;
}

// .text:0x0013334C size:0x1170 mapped:0x807723E0
static inline s16 sdTangentAngle(s32 p, int offset) {
    s16 angle = radToShortAngle(atan2(-(SD_FIELDER(p).pos.x - sD_fireBarCenter.x),
                                     SD_FIELDER(p).pos.z - sD_fireBarCenter.z));

    return normalizeAngle(angle + offset);
}

static inline f32 sD_Sinf(f32 x) {
    return sin(x);
}

static inline f32 sD_Cosf(f32 x) {
    return cos(x);
}

// SDAI.state (the AI for Star Dash players that are not controlled by a human).
typedef enum _SD_AI_STATE {
    SD_AI_STATE_DRIVE = 0, // steer toward a target, and avoid the fire bars when they are out
    SD_AI_STATE_AVOID_FIRE_BAR_START = 1, // sets the countdown, then falls through to JUMP
    SD_AI_STATE_AVOID_FIRE_BAR_JUMP = 2, // turn to run along the fire bar, count down, then jump
    SD_AI_STATE_AVOID_FIRE_BAR_LANDING = 3, // wait until the jump lands
} SD_AI_STATE;

void sD_UpdateAI(void) {
    SDAIState* state = &g_Minigame.sD_aiState;
    SDCoinEntry* coins;
    SDCoinEntry* coin;
    InMemFielder* fielder;
    u32 count;
    int starQuadrant;
    int bagQuadrant;
    int boxQuadrant;
    int quadrant;
    f32 targetX;
    f32 targetZ;
    u32 targetQuadrant;
    f32 playerX;
    f32 playerZ;
    f32 x;
    f32 z;
    f32 dx;
    f32 dz;
    s16 away;
    s16 tangent;
    int offset;
    u8 strength;
    s8 character;
    s8 i;
    s8 j;

    coins = _OSAllocFromHeap(4, 50 * sizeof(SDCoinEntry));
    i = 0;
    do {
        g_Minigame.aiDrivenInputInd[i] = 0;
    } while (++i < SD_PLAYER_COUNT);
    state->rotSin = sD_Sinf(-shortAngleF32ToRad(g_Minigame.sD_fireBarAngles[0]));
    state->rotCos = sD_Cosf(-shortAngleF32ToRad(g_Minigame.sD_fireBarAngles[0]));
    if (g_Minigame.sD_starActiveInd != 0) {
        sD_ToFireBarSpace(g_Minigame.sD_starPos.x, g_Minigame.sD_starPos.z, &x, &z);
        starQuadrant = sD_GetQuadrant(x, z);
    } else {
        starQuadrant = 4;
    }
    if (g_Minigame.sD_coinBag.active != 0) {
        sD_ToFireBarSpace(g_Minigame.sD_coinBag.pos.x, g_Minigame.sD_coinBag.pos.z, &x, &z);
        bagQuadrant = sD_GetQuadrant(x, z);
    } else {
        bagQuadrant = 4;
    }
    if (g_Minigame.powerup.activeInd == SD_POWERUP_SPEED_UP) {
        sD_ToFireBarSpace(g_Minigame.powerup.pos.x, g_Minigame.powerup.pos.z, &x, &z);
        boxQuadrant = sD_GetQuadrant(x, z);
    } else {
        boxQuadrant = 4;
    }
    count = 0;
    i = 0;
    do {
        if (g_Minigame.coinState[i] == SD_COIN_STATE_LOOSE) {
            coin = &coins[count];
            coin->coin = i;
            sD_ToFireBarSpace(g_Minigame.coinPos[i].x, g_Minigame.coinPos[i].z, &coin->x, &coin->z);
            coin->quadrant = sD_GetQuadrant(coin->x, coin->z);
            count++;
        }
    } while (++i < SD_COIN_COUNT);
    i = 0;
    do {
        character = g_Minigame.playerSlots.characterIndex[i];
        if (character < 0 || character >= SD_PLAYER_COUNT || g_Minigame.playerSlots.aiControlledInd[i] == 0) {
            continue;
        }
        g_Minigame.aiDrivenInputInd[character] = 1;
        memset(&g_Minigame.aiInputs[character], 0, sizeof(InputStruct));
        SD_AI_ANGLE(character) = -1;
        strength = g_Minigame.playerSlots.aiStrength[i];
        fielder = &SD_FIELDER(i);
        sD_ToFireBarSpace(fielder->pos.x, fielder->pos.z, &playerX, &playerZ);
        quadrant = sD_GetQuadrant(playerX, playerZ);
        switch (state->ai[i].state) {
        case SD_AI_STATE_DRIVE:
            if (drawBufferIndex != 0 &&
                g_FieldingLogic.fielderDashByPort[i].sprintSpeedMultiplier <= sD_aiSprintThresholds[strength] &&
                (g_Minigame.starDashFireBarPhase == SD_FIRE_BAR_OFF || i == g_Minigame.starDashStarHolderSigned || sD_FireBarZone(playerX, playerZ, 5.0f) == 0)) {
                g_Minigame.aiInputs[character].buttonInput =
                    g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_B;
            }
            targetQuadrant = 4;
            if (i == g_Minigame.starDashStarHolderSigned) {
                sD_AIPickTargetPlayer(i, &targetX, &targetZ, &targetQuadrant);
            }
            if (targetQuadrant == 4 && g_Minigame.sD_starActiveInd != 0) {
                targetX = g_Minigame.sD_starPos.x;
                targetZ = g_Minigame.sD_starPos.z;
                targetQuadrant = starQuadrant;
            }
            if (targetQuadrant == 4 && g_Minigame.sD_coinBag.active != 0) {
                dx = SD_FIELDER(i).pos.x - g_Minigame.sD_coinBag.pos.x;
                dz = SD_FIELDER(i).pos.z - g_Minigame.sD_coinBag.pos.z;
                if (dx * dx + dz * dz <= sD_aiCoinBagRadii[strength] * sD_aiCoinBagRadii[strength]) {
                    j = 0;
                    do {
                        if (g_Minigame.sD_thwomps[j].state >= SD_THWOMP_STATE_HOVER && g_Minigame.sD_thwomps[j].state <= SD_THWOMP_STATE_GROUNDED &&
                            sD_IsNearThwomp(j, g_Minigame.sD_coinBag.pos.x, g_Minigame.sD_coinBag.pos.z)) {
                            break;
                        }
                    } while (++j < sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty]);
                    if (j >= sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty]) {
                        targetX = g_Minigame.sD_coinBag.pos.x;
                        targetZ = g_Minigame.sD_coinBag.pos.z;
                        targetQuadrant = bagQuadrant;
                    }
                }
            }
            if (targetQuadrant == 4 && g_Minigame.powerup.activeInd == SD_POWERUP_SPEED_UP) {
                dx = SD_FIELDER(i).pos.x - g_Minigame.powerup.pos.x;
                dz = SD_FIELDER(i).pos.z - g_Minigame.powerup.pos.z;
                if (dx * dx + dz * dz <= sD_aiPowerup1Radii[strength] * sD_aiPowerup1Radii[strength]) {
                    j = 0;
                    do {
                        if (g_Minigame.sD_thwomps[j].state >= SD_THWOMP_STATE_HOVER && g_Minigame.sD_thwomps[j].state <= SD_THWOMP_STATE_GROUNDED &&
                            sD_IsNearThwomp(j, g_Minigame.powerup.pos.x, g_Minigame.powerup.pos.z)) {
                            break;
                        }
                    } while (++j < sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty]);
                    if (j >= sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty]) {
                        targetX = g_Minigame.powerup.pos.x;
                        targetZ = g_Minigame.powerup.pos.z;
                        targetQuadrant = boxQuadrant;
                    }
                }
            }
            if (targetQuadrant == 4 && g_Minigame.minigameFramesRemaining != 0) {
                coin = sD_AIRankCoins(i, quadrant, count, coins);
                if (coin != NULL && coin->valid) {
                    targetX = g_Minigame.coinPos[coin->coin].x;
                    targetZ = g_Minigame.coinPos[coin->coin].z;
                    targetQuadrant = coin->quadrant;
                }
            }
            if (targetQuadrant != 4) {
                if (sD_AIPathBlocked(i, quadrant, targetQuadrant, targetX, targetZ)) {
                    targetQuadrant = sD_AIRouteAroundCenter(i, &targetX, &targetZ, 2);
                }
                SD_AI_ANGLE(character) = sD_AITurnToward(state->ai[i].angle,
                    radToShortAngle(atan2(targetZ - SD_FIELDER(i).pos.z,
                                          targetX - SD_FIELDER(i).pos.x)),
                    strength);
            }
            if (g_Minigame.starDashStarHolderSigned >= 0 && i != g_Minigame.starDashStarHolderSigned) {
                dx = SD_FIELDER(i).pos.x - SD_FIELDER(g_Minigame.starDashStarHolderSigned).pos.x;
                dz = SD_FIELDER(i).pos.z - SD_FIELDER(g_Minigame.starDashStarHolderSigned).pos.z;
                if (dx * dx + dz * dz <= sD_aiHolderChaseRadii[strength] * sD_aiHolderChaseRadii[strength]) {
                    offset = sD_IsAheadAroundCenter(g_Minigame.starDashStarHolderSigned, i) ? 0 : 0x800;
                    away = radToShortAngle(atan2(dz, dx));
                    tangent = sdTangentAngle(i, offset);
                    SD_AI_ANGLE(character) =
                        normalizeAngle(radToShortAngle(atan2(dz, dx)) + angleDifferenceNormalized(tangent, away) / 2);
                }
            }
            if (i != g_Minigame.starDashStarHolderSigned) {
                j = 0;
                do {
                    if (g_Minigame.sD_thwomps[j].state >= SD_THWOMP_STATE_HOVER && g_Minigame.sD_thwomps[j].state <= SD_THWOMP_STATE_GROUNDED) {
                        dx = SD_FIELDER(i).pos.x - g_Minigame.sD_thwomps[j].pos.x;
                        dz = SD_FIELDER(i).pos.z - g_Minigame.sD_thwomps[j].pos.z;
                        if (dx * dx + dz * dz <= sD_aiThwompAvoidRadii[strength] * sD_aiThwompAvoidRadii[strength]) {
                            away = radToShortAngle(atan2(dz, dx));
                            SD_AI_ANGLE(character) = sD_AITurnToward(
                                SD_AI_ANGLE(character),
                                normalizeAngle(SD_AI_ANGLE(character) +
                                               angleDifferenceNormalized(away, SD_AI_ANGLE(character)) / 2),
                                strength);
                        }
                    }
                } while (++j < sD_thwompSectorDivisors[g_Minigame.soloMinigameDifficulty]);
            }
            if (g_Minigame.powerup.activeInd == SD_POWERUP_SLOW_DOWN) {
                dx = SD_FIELDER(i).pos.x - g_Minigame.powerup.pos.x;
                dz = SD_FIELDER(i).pos.z - g_Minigame.powerup.pos.z;
                if (dx * dx + dz * dz <= sD_aiPowerup2Radii[strength] * sD_aiPowerup2Radii[strength]) {
                    away = radToShortAngle(atan2(dz, dx));
                    SD_AI_ANGLE(character) = sD_AITurnToward(
                        SD_AI_ANGLE(character),
                        normalizeAngle(SD_AI_ANGLE(character) +
                                       angleDifferenceNormalized(away, SD_AI_ANGLE(character)) / 2),
                        strength);
                }
            }
            if (g_Minigame.starDashFireBarPhase != SD_FIRE_BAR_OFF && i != g_Minigame.starDashStarHolderSigned) {
                if (sD_FireBarZone(playerX, playerZ,
                                    0.20943952f * dolsqrtf2(playerX * playerX + playerZ * playerZ) + state->ai[i].avoidMargin) == 1) {
                    state->ai[i].avoidMargin = RandomInt_Game(100) < sD_aiFireBarWideAvoidChance[strength] ? 3.0f : 1.5f;
                    SD_AI_ANGLE(character) = sdTangentAngle(i, 0);
                    state->ai[i].state = SD_AI_STATE_AVOID_FIRE_BAR_START;
                }
            }
            break;
        case SD_AI_STATE_AVOID_FIRE_BAR_START:
            state->ai[i].counter = 1;
            state->ai[i].state = SD_AI_STATE_AVOID_FIRE_BAR_JUMP;
        case SD_AI_STATE_AVOID_FIRE_BAR_JUMP:
            SD_AI_ANGLE(character) = sdTangentAngle(i, 0);
            if (state->ai[i].counter-- <= 0) {
                g_Minigame.aiInputs[character].buttonInput |= INPUT_BUTTON_A;
                g_Minigame.aiInputs[character].newButtonInput |= INPUT_BUTTON_A;
                state->ai[i].state = SD_AI_STATE_AVOID_FIRE_BAR_LANDING;
            }
            break;
        case SD_AI_STATE_AVOID_FIRE_BAR_LANDING:
            if (fielder->isJump == 0) {
                state->ai[i].state = SD_AI_STATE_DRIVE;
            }
            break;
        }
        state->ai[i].angle = SD_AI_ANGLE(character);
    } while (++i < SD_PLAYER_COUNT);
    freeMemoryBlock(coins);
}

// .text:0x00133320 size:0x2C mapped:0x807723B4
void sD_ClearAIInputFlags(void) {
    s8 i = 0;

    do {
        g_Minigame.aiDrivenInputInd[i] = 0;
    } while (++i < MINIGAME_PLAYER_COUNT);
}

// .text:0x00133200 size:0x120 mapped:0x80772294
void sD_InitPulseTexture(void) {
    u32 i;
    u32 j;
    u32 offset;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            offset = getTiledTexelOffset(j, i, 4, 4);
            if (offset < 32) {
                sD_pulseTexData[offset + 2] = 0xFF;
                sD_pulseTexData[offset] = 0xFF;
                sD_pulseTexData[offset + 3] = 0x96;
                sD_pulseTexData[offset + 1] = 0x96;
            } else {
                sD_pulseTexData[offset + 2] = 0x96;
                sD_pulseTexData[offset] = 0x96;
                sD_pulseTexData[offset + 3] = 0x96;
                sD_pulseTexData[offset + 1] = 0x96;
            }
        }
    }
    GXInitTexObj(&sD_pulseTexObj, sD_pulseTexData, 4, 4, GX_TF_RGBA8, GX_REPEAT, GX_REPEAT, GX_DISABLE);
    GXInitTexObjLOD(&sD_pulseTexObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_DISABLE, GX_DISABLE, GX_ANISO_1);
    sD_pulseStep = -1;
    sD_pulseFrame = 0;
}

// .text:0x001330E4 size:0x11C mapped:0x80772178
void sD_UpdatePulseTexture(void) {
    sdUpdatePulseTexture();
}

// .text:0x00132EDC size:0x208 mapped:0x80771F70
void sD_PulseTevCallback(void* model, GXTevStageID* stage, GXTexCoordID* coord, GXTexMapID* map, s8* nStages, s8* nCoords, Mtx camera) {
    sdUpdatePulseTexture();
    GXLoadTexObj(&sD_pulseTexObj, *map);
    GXSetTexCoordGen2(*coord, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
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
}
