#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_toyField
#include "game/minigame/toy_field.h"
#include "game/challenge/star_missions.h"
#include "game/challenge/scout_state.h"
#include "game/stadium/stadium_framework.h"
#include "game/hud/match_hud_state.h"
#include "header_rep_data.h"
#include "game/math/vec_math.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/batting/at_bat_results.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "game/math/game_math.h"
#include "game/match_setup/pause_menu.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_end.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/scene_skip.h"
#include "game/match_setup/roster_init.h"
#include "game/match_setup/ai_defaults.h"
#include "game/match_setup/transition_init.h"
#include "game/ball/ball_physics.h"
#include "game/ball/foul_detection.h"
#include "game/pitching/pitcher.h"
#include "game/pitching/pitcher_stamina.h"
#include "game/batting/batter.h"
#include "game/fielding/fielder.h"
#include "game/animation/scene_effects.h"
#include "game/stadium/sta_c6.h"
#include "game/match_setup/at_bat_setup.h"
#include "game/minigame/minigame_fielder_anim.h"
#include "game/stadium/stadium_draw.h"
#include "game/minigame/minigame_effects.h"
#include "game/minigame/minigame_models.h"
#include "musyx/musyx.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "main/ui/scene_transition.h"
#include "main/effects/hand_foot_effects.h"
#include "main/frontend/character_select.h"
#include "main/sound/sound_setup.h"
#include "main/graphics/camera_projection.h"
#include "main/system/scene_task_list.h"
#include "main/system/video_rate.h"
#include "HugeAnimStruct.h"
#include "game/minigame/minigame_winner_spotlight.h"
#include "game/minigame/minigame_framework.h"
#include "game/sound/sound_bank_loading.h"
#include "game/camera/camera_script.h"
#include "game/minigame/minigame_tables.h"
#include "game/sound/m_sound.h"
#include "main/sound/sound_ids.h"
#include "game/match_setup/match_loading.h"
#include "game/replay/replay_inputs.h"
#include "game/replay/replay_state.h"
#include "main/model/model.h"

// Frames the pause menu waits in OPEN_WAIT before the menu opens (pauseControl.stateFrames).
#define TOY_FIELD_PAUSE_OPEN_FRAMES 20


u8 minigamePauseMenuActions[20] = {
#if VERSION >= VERSION_JP // the demos' solo menu has no "retry" and no "minigame select"
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x00, 0x02,
#else
    0x00, 0x02, 0x03, 0x05, 0x00, 0x00, 0x00, 0x02,
#endif
    0x03, 0x04, 0x05, 0x00, 0x00, 0x02, 0x03, 0x05,
    0x00, 0x00, 0x00, 0x00,
};
u8 postMinigameMenuActions[16] = {
#if VERSION >= VERSION_JP // the demos' first menu only has "retry" and "quit"
    0x00, 0x02, 0x01, 0x03, 0x04, 0x05, 0x00, 0x01,
#else
    0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x01,
#endif
    0x03, 0x04, 0x00, 0x01, 0x03, 0x04, 0x00, 0x00,
};
u8 aILevel[4] = {
    0x03, 0x02, 0x01, 0x00,
};
u8 mapping_minigame_Stadium[8] = {
    0x06, 0x00, 0x04, 0x05, 0x02, 0x03, 0x01, 0x00,
};
u8 minigameHandednessModes[8] = {
    0x00, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x00,
};
u8 minigameParticipantCounts[36] = {
    0x04, 0x04, 0x04, 0x04, 0x04, 0x01, 0x01, 0x01,
    0x01, 0x02, 0x04, 0x04, 0x04, 0x01, 0x04, 0x01,
    0x01, 0x01, 0x01, 0x02, 0x04, 0x04, 0x04, 0x04,
    0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
    0x04, 0x04, 0x04, 0x00,
};
u8 minigameChallengeOpponentCounts[8] = {
    0x03, 0x00, 0x00, 0x00, 0x03, 0x03, 0x00, 0x00,
};
u8 minigameChallengeOpponentPools[EU_VALUE(49, 44)] = {
    0x03, 0x13, 0x30, 0x32, 0xFF, 0xFF, 0xFF, 0x00,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0x04, 0x0C, 0x2A, 0x14,
    0x2B, 0xFF, 0xFF, 0x05, 0x10, 0x2C, 0x2D, 0x2E,
    0x2F, 0xFF,
#if VERSION >= VERSION_EU
    0x03, 0x00, 0x04, 0x06, 0xFF, 0xFF, 0xFF, // for the toy field when Bowser is the Challenge captain; the other releases have no such row
#endif
};
u8 minigameChallengeAIStrength[8] = {
    0x00, 0x01, 0x02, 0x03, 0x03, 0x00, 0x00, 0x00,
};
u8 toyField_challengeAIStrength[4] = {
    2, 0, 0, 0,
};
f32 toyFieldFielderStartCoords[3][2] = {
    0.0f, 70.0f,
    12.0f, 40.0f,
    -12.0f, 40.0f,
};
s16 toyField_turnEndFadeFrames[VIDEO_RATES][3] = {
    { 120, 90, 20 },
#if VERSION >= VERSION_EU // 50 Hz
    { 100, 75, 18 },
#endif
};
u8 toyField_turnsByInningOption[8] = {
    0x0A, 0x14, 0x1E, 0x28, 0x32, 0x0A, 0x00, 0x00,
};
// panel collision code 0x70..0x78 -> TOY_FIELD_RESULT
u8 toyField_panelResults[12] = {
    0,
    TOY_FIELD_RESULT_CAUGHT,
    TOY_FIELD_RESULT_SINGLE,
    TOY_FIELD_RESULT_GROUND_RULE_DOUBLE,
    TOY_FIELD_RESULT_TRIPLE,
    TOY_FIELD_RESULT_HOMERUN,
    9,
    10,
    11,
};
s16 toyField_slotConsts[VIDEO_RATES][6] = {
    { 10, 20, 30, 10, 100, 0 },
#if VERSION >= VERSION_EU // 50 Hz
    { 8, 17, 25, 8, 100, 0 },
#endif
};
s16 toyField_reelSymbols[3][TOY_FIELD_REEL_SYMBOL_COUNT] = {
    { 0, 2, 3, 4, 5, 6, 7 },
    { 5, 0, 3, 2, 7, 4, 6 },
    { 4, 0, 6, 3, 5, 7, 2 },
};
u8 toyField_slotEventWeights[3][3][3][8] = {
    {
        {
            { 20, 0, 13, 20, 0, 2, 5, 40 },
            { 20, 0, 15, 15, 12, 3, 10, 25 },
            { 30, 0, 25, 0, 20, 5, 10, 10 },
        },
        {
            { 10, 0, 5, 10, 0, 0, 5, 70 },
            { 20, 0, 15, 15, 12, 3, 10, 25 },
            { 30, 0, 25, 0, 20, 5, 10, 10 },
        },
        {
            { 5, 0, 5, 5, 0, 0, 5, 80 },
            { 20, 0, 15, 15, 12, 3, 10, 25 },
            { 30, 0, 25, 0, 20, 5, 10, 10 },
        },
    },
    {
        {
            { 20, 0, 13, 20, 0, 2, 5, 40 },
            { 20, 0, 15, 15, 12, 3, 10, 25 },
            { 30, 0, 25, 0, 20, 5, 10, 10 },
        },
        {
            { 10, 0, 5, 10, 0, 0, 5, 70 },
            { 20, 0, 15, 15, 12, 3, 10, 25 },
            { 30, 0, 25, 0, 20, 5, 10, 10 },
        },
        {
            { 5, 0, 5, 5, 0, 0, 5, 80 },
            { 20, 0, 15, 15, 12, 3, 10, 25 },
            { 30, 0, 25, 0, 20, 5, 10, 10 },
        },
    },
    {
        {
            { 20, 0, 11, 30, 0, 0, 0, 39 },
            { 15, 0, 15, 30, 30, 0, 0, 10 },
            { 20, 0, 20, 30, 30, 0, 0, 0 },
        },
        {
            { 10, 0, 10, 20, 0, 0, 10, 50 },
            { 15, 0, 5, 20, 40, 0, 10, 10 },
            { 10, 0, 10, 10, 50, 10, 10, 0 },
        },
        {
            { 10, 0, 10, 15, 0, 0, 5, 60 },
            { 15, 0, 5, 20, 30, 5, 10, 10 },
            { 10, 0, 10, 10, 50, 10, 10, 0 },
        },
    },
};
f32 toyField_coinSpawnAreas[10][4] = {
    { 17.7f, 37.1f, 9.0f, 14.0f },
    { 0.0f, 52.0f, 9.0f, 14.0f },
    { -17.7f, 37.1f, 9.0f, 14.0f },
    { 34.2f, 53.6f, 9.0f, 14.0f },
    { 20.0f, 71.0f, 9.0f, 14.0f },
    { 0.0f, 76.8f, 9.0f, 14.0f },
    { -20.0f, 71.0f, 9.0f, 14.0f },
    { -34.2f, 53.6f, 9.0f, 14.0f },
    { 21.0f, 96.5f, 9.0f, 15.0f },
    { -21.0f, 96.5f, 9.0f, 15.0f },
};
u8 lbl_3_data_18B68[32] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x01, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
};
f32 toyField_coinPickupRadii[5] = {
    0.84f, 0.88f, 0.92f, 0.96f, 1.0f,
};
f32 toyField_coinPhysicsConsts[VIDEO_RATES][5] = {
    { 0.004f, 0.985f, 0.65f, 0.5f, 1.5f },
#if VERSION >= VERSION_EU // 50 Hz
    { 0.004f, 0.985f, 0.65f, 0.5f, 1.5f },
#endif
};
s16 toyField_coinLifetimeFrames[VIDEO_RATES][4] = {
    { 240, 180, 180, 150 },
#if VERSION >= VERSION_EU // 50 Hz
    { 200, 150, 150, 125 },
#endif
};
typedef struct {
    s16 batter;
    s16 pitcher;
    s16 fielder;
} ToyFieldScore;

ToyFieldScore toyFieldScoreTable[24] = {
    {10, 0, 0},
    {20, 0, 0},
    {30, 0, 0},
    {40, 0, -20},
    {40, -40, 0},
    {30, -10, -10},
    {60, -20, -20},
    {90, -30, -30},
    {120, -40, -40},
    {0, 0, 0},
    {0, 0, 0},
    {0, 0, 0},
    {200, 0, 0},
    {50, 0, 0},
    {100, 0, 0},
    {30, 0, 0},
    {0, 0, 0},
    {0, 0, 0},
    {-90, 30, 30},
    {0, 0, 0},
    {-50, 0, 50},
    {0, 0, 0},
    {-30, 30, 0},
    {20, -20, 0},
};
s16 minigameTuningConstants[VIDEO_RATES][9] = {
    { 100, 180, 600, 279, 3, 1, 60, 70, 2 },
#if VERSION >= VERSION_EU // 50 Hz
    { 100, 150, 500, 233, 3, 1, 50, 70, 2 },
#endif
};

#define TOY_FIELD_COIN_COUNT 100


#define SATURATING_BYTE_INCREMENT(counter) \
    if ((counter) < 0xFE) {                 \
        (counter)++;                        \
    } else {                                \
        (counter) = 0xFF;                   \
    }

#define TOY_FIELD_COIN_GRAVITY (toyField_coinPhysicsConsts[VIDEO_RATE][0])
#define TOY_FIELD_COIN_DAMPING (toyField_coinPhysicsConsts[VIDEO_RATE][1])
#define TOY_FIELD_COIN_BOUNCE (toyField_coinPhysicsConsts[VIDEO_RATE][2])
#define TOY_FIELD_COIN_FLOOR (toyField_coinPhysicsConsts[VIDEO_RATE][3])
#define TOY_FIELD_COIN_VISIBLE(i) (g_Minigame.coinState[i])
#define TOY_FIELD_COIN_POSITION(i) (g_Minigame.coinPos[i])
#define TOY_FIELD_COIN_VELOCITY(i) (g_Minigame.coinVelocity[i])
#define TOY_FIELD_PITCHER_SLOT (*(s8*)&g_Minigame.minigamePlayerSelectedOrder)
#define TOY_FIELD_TURN_PLAYER (*(s8*)&g_Minigame.toyField_turnPlayer)
#define TOY_FIELD_FIELDER_SLOT(i) (g_Minigame.playerSlots.participantSlot[(i)])
#define TOY_FIELD_FIELDER(slot) g_Fielders[(s8)g_Minigame.minigameFielderIndex[(slot)]]

static inline void toyFieldPlayHazardSound(int idOffset, int fxOffset) {
    int stadium = g_d_GameSettings.StadiumID;
    SND_VOICEID voice = sndFXStartEx(
        stadiumHazardSoundIDBases[stadium] + idOffset,
        g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD ? toyFieldHazardSoundMix[fxOffset]
                                                                 : stadiumHazardSoundMix[stadium * HAZARD_SOUND_MIX_PER_STADIUM + fxOffset],
        SOUND_PAN_CENTER, 0);
    sndFXCtrl(voice, 0x5B,
              g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                  ? toyFieldHazardSoundMix[fxOffset + 1]
                  : stadiumHazardSoundMix[stadium * HAZARD_SOUND_MIX_PER_STADIUM + fxOffset + 1]);
}

static inline void toyFieldRecordPoints(void) {
    int i;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.miniGameLatestPoints[i] != 0) {
            g_Minigame.minigamePoints_current_Latest[i][0] = g_Minigame.miniGameCurrentPoints[i];
            g_Minigame.minigamePoints_current_Latest[i][1] = g_Minigame.miniGameLatestPoints[i];
        }
    }
}

static inline void toyFieldQueueTurnEndText(void) {
    s16 turn = g_Minigame.toyField_turnNumber;
    s16 selectedTurns = g_Minigame.toyField_selectedTurns;
    if (turn >= selectedTurns && g_Minigame.playerSlots.rank[g_Minigame.rosterID] == 1) {
        QueueTextToDisplay(13, 0);
    } else if ((u8)g_Minigame.rosterID != (s8)g_Minigame.toyField_turnPlayer) {
        if (turn >= selectedTurns) {
            QueueTextToDisplay(13, 0);
        } else {
            QueueTextToDisplay(5, 0);
        }
    }
}

static inline f32 toyFieldCoinDistanceToFielder(int coin, int slot) {
    InMemFielder* fielder = &TOY_FIELD_FIELDER(TOY_FIELD_FIELDER_SLOT(slot));
    return dolsqrtf2(SQ(TOY_FIELD_COIN_POSITION(coin).x - fielder->pos.x) + SQ(TOY_FIELD_COIN_POSITION(coin).z - fielder->pos.z));
}

#define TOY_FIELD_ROLE_HISTORY(i) (g_Minigame.toyField_roleRecord[(i)][0])
#define TOY_FIELD_ROLE_STREAK(i) (g_Minigame.toyField_roleRecord[(i)][1])

static inline void toyFieldTrackRole(int i, u32 role) {
    if (TOY_FIELD_ROLE_HISTORY(i) == role) {
        SATURATING_BYTE_INCREMENT(TOY_FIELD_ROLE_STREAK(i));
    } else {
        TOY_FIELD_ROLE_HISTORY(i) = role;
        TOY_FIELD_ROLE_STREAK(i) = 1;
    }
}

// .text:0x000DFBAC size:0xABC mapped:0x8071EC40
void toyfieldSimulation(void) {
    int i;
    s16* latest;

    g_GameLogic.hudElementLoadingInd = 0;
    g_GameLogic.hudHiddenBetweenPlays = 0;
    // miniGameLatestPoints. Naming the array changes the code, so the offset stays.
    latest = (s16*)((u8*)&g_Minigame + 0x1898);
    g_Minigame._19A1 = 0;
    g_Minigame._1925 = 0;
    latest[0] = 0;
    latest[1] = 0;
    latest[2] = 0;
    latest[3] = 0;
    SATURATING_INCREMENT(g_Ball.totalFramesAtPlay);
    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_0x1B:
        toyFieldWaitForCharacterLoad();
        break;
    case GAME_STATUS_TOY_STADIUM_LOAD:
        toyFieldStadiumLoad();
        break;
    case GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT:
        toyFieldCharSelectSwitcher();
        break;
    case GAME_STATUS_MINIGAME_READY:
        minigameReadySwitcher();
        break;
    case GAME_STATUS_MINIGAME_POST_MENU:
        toyFieldPostMenu();
        break;
    case GAME_STATUS_0x25:
        toyFieldApplyGameSettings();
        break;
    case GAME_STATUS_DEFAULT:
        toyField_prepareNextPitch();
        break;
    case GAME_STATUS_AT_BAT:
        toyFieldAtBat();
        break;
    case GAME_STATUS_LIVE_BALL:
        toyFieldLiveBall();
        break;
    case GAME_STATUS_INNING_TRANSITION:
        toyFieldInningTransition();
        break;
    case GAME_STATUS_GAME_START_MOVIE:
        toyFieldGameStartMovie();
        break;
    case GAME_STATUS_TRANSITION_TO_MINIGAME_START:
        toyFieldTransitionToMinigameStart();
        break;
    case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
        toyFieldTransitionPrepareNextPlay();
        break;
    case GAME_STATUS_TRANSITION:
        toyFieldEndTurn();
        break;
    case GAME_STATUS_END_OF_GAME:
        toyField_endOfGame();
        break;
    case GAME_STATUS_MVP_END_GAME:
        minigameEndSwitcher();
        break;
    case GAME_STATUS_0x24:
        minigameResultsSwitcher();
        break;
    case GAME_STATUS_PAUSED:
        toyFieldPause();
        break;
    case GAME_STATUS_HOW_TO_PLAY_SCREEN:
        highLevelSimulationFlag[0] = TRUE;
        SATURATING_INCREMENT(pauseControl.stateFrames);
        pauseControl.input[0] = g_Controls[pauseControl.port].buttonInput;
        pauseControl.input[1] = g_Controls[pauseControl.port].newButtonInput;
        pauseControl.input[2] = g_Controls[pauseControl.port].repeatButtonInput;
        howToPlayScreen();
        break;
    }
    if (g_Minigame.toyField_runsAwardState == TOY_FIELD_RUNS_AWARD_START) {
        int type = g_Minigame.toyField_runsScored + 4;
        if (type == 20 || type == 21) {
            latest[g_Minigame.rosterID] += g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].batter;
            latest[TOY_FIELD_PITCHER_SLOT] +=
                g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].pitcher;
            g_Minigame.miniGameLatestPoints[g_Fielders[g_Ball.fielderWBallIndex].minigamePlayerSlot] +=
                g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].fielder;
        } else {
            s16 fielderPoints;

            latest[g_Minigame.rosterID] += g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].batter;
            fielderPoints = toyFieldScoreTable[type].fielder;
            latest[TOY_FIELD_PITCHER_SLOT] +=
                g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].pitcher;
            latest[TOY_FIELD_FIELDER_SLOT(1)] += g_Minigame.toyField_pointMultiplier * fielderPoints;
            latest[TOY_FIELD_FIELDER_SLOT(2)] += g_Minigame.toyField_pointMultiplier * fielderPoints;
        }
        toyFieldRecordPoints();
        g_Minigame.toyField_runsAwardState = TOY_FIELD_RUNS_AWARD_AWARDED;
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.miniGameCurrentPoints[i] += g_Minigame.miniGameLatestPoints[i];
        if (g_Minigame.miniGameCurrentPoints[i] > 999) {
            g_Minigame.miniGameCurrentPoints[i] = 999;
        }
        if (g_Minigame.miniGameCurrentPoints[i] < 0) {
            g_Minigame.miniGameCurrentPoints[i] = 0;
        }
    }
    if (sound_crowd_EffectsStruct.coinSoundCooldown != 0) {
        sound_crowd_EffectsStruct.coinSoundCooldown--;
    }
    minigameCalculateRankings();
}

// .text:0x000DFA20 size:0x18C mapped:0x8071EAB4
void toyFieldInit(void) {
    int i;
    g_GameLogic.secondaryGameMode = SECONDARY_GAME_MODE_TOY_FIELD;
    insertSceneTask(initCameraTask, 2);
    insertSceneTask(drawStadium, 4);
    g_d_GameSettings.minigameID = 0;
    g_Minigame.GameMode_MiniGame = MINI_GAME_ID_NONE;
    g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
    g_Minigame.loadedStadiumID = -1;
    g_Minigame.charLoadSlot = -1;
    g_Minigame.targetParticipantCount = 2;
    g_Minigame.joinedPlayerCount = 1;
    g_Minigame.grandPrixInd = 0;
    g_Minigame._19A7 = lbl_3_data_21270[0];
    g_Minigame.retryInd = 0;
    g_Minigame.nextDifficultyInd = 0;
    g_Minigame.menuMusicStartedInd = 0;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.selectSlotState[i] = -1;
        g_Minigame.selectSlots[i].charID = CHAR_ID_NONE;
        g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
        g_Minigame.selectSlots[i].pendingCharID = CHAR_ID_NONE;
        g_Minigame.charLoadQueue[i] = -1;
        g_Minigame.charChangeFrames[i] = FRAMES(20);
        g_Minigame.charLoadPending[i] = 0;
    }
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.playerSlots.characterIndex[i] = -1;
        g_Minigame.playerSlots.aiControlledInd[i] = FALSE;
    }
    g_Minigame.miniGameNumberOfParticipants = 0;
    sound_crowd_EffectsStruct.coinSoundCooldown = 0;
    initializeMinigameData();
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        g_Minigame.challengeModeInd = 1;
        SetGameStatus(GAME_STATUS_0x25);
    } else {
        SetGameStatus(GAME_STATUS_0x1B);
    }
}

// .text:0x000DF8D4 size:0x14C mapped:0x8071E968
void initializeMinigameData(void) {
    int i;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.miniGameCurrentPoints[i] = minigameTuningConstants[VIDEO_RATE][0];
        g_Minigame.playerSlots.rank[i] = 0;
        g_Minigame.playerSlots.participantSlot[i] = -1;
        g_Minigame.playerSlots.fielderIndex[i] = -1;
        g_Minigame.playerSlots.runnerPlayerIndex[i] = -1;
        g_Minigame.playerSlots.playOrder[i] = -1;
        g_Minigame.playerSlots.shufflePool[i] = i;
        TOY_FIELD_ROLE_HISTORY(i) = 0xFF;
    }
    g_Minigame.toyField_runnerOnHome = 0;
    g_Minigame.toyField_runnerOnFirst = 0;
    g_Minigame.toyField_runnerOnSecond = 0;
    g_Minigame.toyField_runnerOnThird = 0;
    g_Minigame.turnNumberWithinRound = 0;
    g_Minigame.toyField_coinsRemaining = 0;
    g_Minigame.toyField_maxOuts = 3;
    g_Minigame.toyField_allHitsTurns = 0;
    g_Minigame.challenge_minigame_haven_tWonYetIndicator = TRUE;
    g_Minigame.endSequencePhase = END_SEQUENCE_PHASE_IDLE;

    g_Minigame._1911 = 0;
    g_Minigame.toyField_pointMultiplier = 1;
    g_Minigame.toyfield_waitFor_CoinsX2_AnimationToEnd = 0;
    g_Minigame.toyField_runsAwardState = TOY_FIELD_RUNS_AWARD_NONE;
    g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_NONE;
    g_Minigame.toyField_allPanelsHitFrames = 0;
    g_Minigame.toyField_selectedTurns = toyField_turnsByInningOption[g_Minigame.toyField_inningOptions[0]];
    g_Minigame.toyField_turnNumber = 0;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
        g_Minigame.toyField_selectedTurns = toyField_turnsByInningOption[5];
    }
    setPitchingConstants();
    initializeInMemBatter();
    initBallAndGameStateOnLoad();
    initializeFielderConstants();
    initializeAIConstants();
}

// .text:0x000DF820 size:0xB4 mapped:0x8071E8B4
void toyFieldWaitForCharacterLoad(void) {
    int i;
    minigameCharLoadQueueUpdate();
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.selectSlots[i].charID != g_Minigame.selectSlots[i].loadedCharID) {
            break;
        }
    }
    if (i >= 4) {
        SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
    }
}

// .text:0x000DF6D4 size:0x14C mapped:0x8071E768
// g_GameLogic.gameStatusStep in toyFieldApplyGameSettings
typedef enum _TOY_FIELD_SETTINGS_STEP {
    TOY_FIELD_SETTINGS_STEP_SETUP_OPPONENTS = 0,
} TOY_FIELD_SETTINGS_STEP;

void toyFieldApplyGameSettings(void) {
    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_SETTINGS_STEP_SETUP_OPPONENTS:
        toyFieldSetupOpponents();
        g_GameLogic.gameStatusStep++;
        break;
    }
    g_Minigame.challengeModeInd = 1;
    g_Minigame.selectSlotState[g_d_GameSettings.humanMinigameSlot] = g_d_GameSettings.humanMinigameSlot;
    scoutState.humanTeam = g_d_GameSettings.humanMinigameSlot;
    g_Minigame.GameMode_MiniGame = g_d_GameSettings.minigameID;
    g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
    SetGameStatus(GAME_STATUS_0x1B);
}

// .text:0x000DF608 size:0xCC mapped:0x8071E69C
void toyFieldSetupOpponents(void) {
    int i;
    int opponent;

    g_Minigame.selectSlotState[g_d_GameSettings.humanMinigameSlot] = 0;
    opponent = 0;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_d_GameSettings.humanMinigameSlot != i) {
            g_Minigame.playerSlots.aiStrength[i] = toyField_challengeAIStrength[opponent];
            opponent++;
        }
    }
    g_Minigame.miniGameNumberOfParticipants = minigameChallengeOpponentCounts[g_Minigame.GameMode_MiniGame] + 1;
    g_Minigame.humanPlayerCount = 1;
    g_Minigame.multiPlayerInd = TRUE;
    g_Scores.inningLimit = 1;
}

// .text:0x000DF3D8 size:0x230 mapped:0x8071E46C
// g_GameLogic.gameStatusStep in toyFieldGameStartMovie (the intro before the first inning)
typedef enum _TOY_FIELD_MOVIE_STEP {
    TOY_FIELD_MOVIE_STEP_SETUP = 0,
    TOY_FIELD_MOVIE_STEP_WAIT_CHAR_LOAD = 1, // challenge mode; the characters are already chosen
    TOY_FIELD_MOVIE_STEP_WAIT_CHAR_FILES = 2,
    TOY_FIELD_MOVIE_STEP_WAIT_ANIM_BANKS = 3, // falls through from WAIT_CHAR_FILES
    TOY_FIELD_MOVIE_STEP_WAIT_PLAYER_SOUND = 4,
    // 5 is never set
    TOY_FIELD_MOVIE_STEP_INTRO_CAMERA = 6, // a retry skips here from WAIT_ANIM_BANKS
    TOY_FIELD_MOVIE_STEP_INTRO_FADE_OUT = 7,
    TOY_FIELD_MOVIE_STEP_FINISH = 8,
} TOY_FIELD_MOVIE_STEP;

void toyFieldGameStartMovie(void) {
    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_MOVIE_STEP_SETUP:
        toyField_reloadLayout();
        changeSceneWithPortrait(SCENE_TRANSITION_OVERLAY_PLAY, 0);
        g_Minigame.toyField_selectedTurns = toyField_turnsByInningOption[g_Minigame.toyField_inningOptions[0]];
        if (g_d_GameSettings.exhibitionMatchInd == FALSE) {
            g_Minigame.toyField_selectedTurns = toyField_turnsByInningOption[5];
        }
        hugeAnimStruct.stadiumVisible = 1;
        hugeAnimStruct.bankLoopStep = 0;
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OBJECTS;

        if (g_Minigame.challengeModeInd != 0) {
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_WAIT_CHAR_LOAD;
        } else {
            loadToyFieldCharacterFiles();
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_WAIT_CHAR_FILES;
        }
        break;
    case TOY_FIELD_MOVIE_STEP_WAIT_CHAR_LOAD:
        minigameCharLoadQueueUpdate();
        if ((s8)g_Minigame.charLoadQueue[0] < 0) {
            loadToyFieldCharacterFiles();
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_WAIT_CHAR_FILES;
        }
        break;
    case TOY_FIELD_MOVIE_STEP_WAIT_CHAR_FILES:
        if (updateToyFieldCharacterLoad() == 0) {
            break;
        }
        g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_WAIT_ANIM_BANKS;
    case TOY_FIELD_MOVIE_STEP_WAIT_ANIM_BANKS:
        if (loadAllMinigameAnimBanks() == 0) {
            break;
        }
        if (g_Minigame.retryInd != 0) {
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_INTRO_CAMERA;
        } else {
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_WAIT_PLAYER_SOUND;
        }
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        break;
    case TOY_FIELD_MOVIE_STEP_WAIT_PLAYER_SOUND:
        if (soundBank_loadMinigamePlayersStep() != 0) {
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_INTRO_CAMERA;
        }
        break;
    case TOY_FIELD_MOVIE_STEP_INTRO_CAMERA:
        if (sceneTransition.done != 0) {
            if (g_GameLogic.framesInGameStatus >= FRAMES(240) || camScript_isFinished() != 0) {
                if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_START) != 0) {
                    g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_INTRO_FADE_OUT;
                }
            }
        }
        break;
    case TOY_FIELD_MOVIE_STEP_INTRO_FADE_OUT:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            g_GameLogic.gameStatusStep = TOY_FIELD_MOVIE_STEP_FINISH;
        }
        break;
    case TOY_FIELD_MOVIE_STEP_FINISH:
        toyFieldInitCoinModels();
        g_Minigame.retryInd = 0;
        g_Minigame.toyField_basesLoadedTurns = 0;
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_SCENE;
        SetGameStatus(GAME_STATUS_TRANSITION_TO_MINIGAME_START);
        break;
    }
}

// .text:0x000DF25C size:0x17C mapped:0x8071E2F0
void toyFieldTransitionToMinigameStart(void) {
    int i;
    int j;
    int remaining;
    int pickedCount;
    g_Scores.Inning++;
    g_Scores.inningPhase = evaluateInningCondition(g_Scores.Inning);
    g_BallsStrikesOuts.outs = 0;
    g_BallsStrikesOuts.storedOuts = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xD5)] = 1;
    g_Minigame.turnNumberWithinRound = 0;
    g_Minigame.toyField_maxOuts = 3;
    g_Minigame.panelHitInd = FALSE;
    g_Minigame.toyField_walkupAnimPendingInd = 1;
    g_Minigame.toyField_turnsThisRound = 0;
    g_Minigame.toyField_outsRemaining = 3;
    g_Minigame._1911 = 0;
    g_Minigame.toyField_runnerOnHome = 0;
    g_Minigame.toyField_runnerOnFirst = 0;
    g_Minigame.toyField_runnerOnSecond = 0;
    g_Minigame.toyField_runnerOnThird = 0;
    for (i = 0; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        g_Minigame.playerSlots.shufflePool[i] = i;
    }
    remaining = g_Minigame.miniGameNumberOfParticipants;
    pickedCount = 0;
    for (i = 0; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        int skip = RandomInt_Sim(remaining);
        for (j = 0; j < g_Minigame.miniGameNumberOfParticipants; j++) {
            if (g_Minigame.playerSlots.shufflePool[j] >= 0) {
                if (skip == 0) {
                    g_Minigame.playerSlots.playOrder[pickedCount] = j;
                    g_Minigame.playerSlots.shufflePool[j] = -1;
                    remaining--;
                    pickedCount++;
                    break;
                }
                skip--;
            }
        }
    }
    changeScene(SCENE_TRANSITION_FADE_IN, 6);
    SetGameStatus(GAME_STATUS_INNING_TRANSITION);
}

// .text:0x000DF00C size:0x250 mapped:0x8071E0A0
// g_GameLogic.gameStatusStep in toyFieldTransitionPrepareNextPlay. Steps 2 and up are the pitches (default case).
typedef enum _TOY_FIELD_PREPARE_PLAY_STEP {
    TOY_FIELD_PREPARE_PLAY_STEP_RESET_PLAYERS = 0,
    TOY_FIELD_PREPARE_PLAY_STEP_LOAD_BATTER = 1,
} TOY_FIELD_PREPARE_PLAY_STEP;

void toyFieldTransitionPrepareNextPlay(void) {
    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_PREPARE_PLAY_STEP_RESET_PLAYERS:
        if (g_Minigame.toyField_allHitsTurns == 1) {
            if (!(u8)toyField_reloadLayout()) {
                break;
            }
            g_Minigame.toyField_allHitsTurns = 0;
        }
        if (g_Minigame.toyField_basesLoadedTurns != 0) {
            g_Minigame.toyField_basesLoadedTurns--;
        }
        g_Minigame.playerSlots.fielderIndex[0] = -1;
        g_Minigame.playerSlots.fielderIndex[1] = -1;
        g_Minigame.playerSlots.fielderIndex[2] = -1;
        g_Minigame.playerSlots.fielderIndex[3] = -1;
        toyFieldAssignTurnRoles();
        resetBallValuesBetweenBatters();
        resetPitcherValuesBetweenBatters(0);
        setBatterContactConstants();
        initializeMiniGameCharacters();
        toyField_placeFielders();
        betweenABSetPitcherBatter();
        minigame_applySelectedHandedness(0);
        g_PlayAnimState[1] = 1;
        g_GameLogic.playersResetPending = TRUE;
        g_GameLogic.playersJustReset = TRUE;
        g_BallsStrikesOuts.strikes = 0;
        g_BallsStrikesOuts.balls = 0;
        highLevelSimulationFlag[2] = 0;
        g_GameLogic.gameStatusStep++;
        break;
    case TOY_FIELD_PREPARE_PLAY_STEP_LOAD_BATTER:
        if (g_Minigame.toyField_newBatterInd != 0) {
            if (loadBatterActor() != 0) {
                g_PlayAnimState[1] = 1;
                g_GameLogic.gameStatusStep++;
            }
        } else {
            g_GameLogic.gameStatusStep++;
        }
        break;
    default:
        toyField_prepareNextPitch();
        g_Minigame.toyField_turnsThisRound++;
        if (g_Minigame.toyField_turnsThisRound == 1) {
            g_Minigame._1911 = 1;
        }
        SATURATING_INCREMENT(g_Minigame.toyField_turnNumber);
        if (g_Minigame.toyField_turnNumber < g_Minigame.toyField_selectedTurns && g_Minigame.toyField_turnNumber % 10 == 1) {
            g_Minigame.toyField_next_CoinsX2_TurnNumber = 4 + RandomInt_Sim(6) + g_Minigame.toyField_turnNumber;
        }
        if (g_Minigame.toyField_next_CoinsX2_TurnNumber == g_Minigame.toyField_turnNumber) {
            g_Minigame.toyField_pointMultiplier = 2;
        } else {
            g_Minigame.toyField_pointMultiplier = 1;
        }
        break;
    }
}

// .text:0x000DEB90 size:0x47C mapped:0x8071DC24
void toyFieldAssignTurnRoles(void) {
    int i;
    int nextSlot;
    g_Minigame.toyField_newBatterInd = FALSE;
    if (g_Minigame.toyField_turnNumber == 0) {
        int skip;
        g_Minigame.toyField_newBatterInd = TRUE;
        skip = RandomInt_Sim(3);
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.rosterID != i) {
                if (skip == 0) {
                    g_Minigame.minigamePlayerSelectedOrder = i;
                    break;
                }
                skip--;
            }
        }
        nextSlot = 1;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (g_Minigame.rosterID != i && TOY_FIELD_PITCHER_SLOT != i) {
                g_Minigame.playerSlots.participantSlot[nextSlot] = i;
                nextSlot++;
            }
        }
    } else {
        if ((u8)g_Minigame.rosterID == TOY_FIELD_TURN_PLAYER) {
            QueueTextToDisplay(0x15, 0);
        } else {
            if (g_Minigame.playerSlots.participantSlot[1] == TOY_FIELD_TURN_PLAYER) {
                g_Minigame.minigamePlayerSelectedOrder = g_Minigame.playerSlots.participantSlot[2];
            } else if (g_Minigame.playerSlots.participantSlot[2] == TOY_FIELD_TURN_PLAYER) {
                g_Minigame.minigamePlayerSelectedOrder = g_Minigame.playerSlots.participantSlot[1];
            } else if (TOY_FIELD_ROLE_STREAK(g_Minigame.playerSlots.participantSlot[1]) < TOY_FIELD_ROLE_STREAK(g_Minigame.playerSlots.participantSlot[2])) {
                g_Minigame.minigamePlayerSelectedOrder = g_Minigame.playerSlots.participantSlot[2];
            } else if (TOY_FIELD_ROLE_STREAK(g_Minigame.playerSlots.participantSlot[1]) > TOY_FIELD_ROLE_STREAK(g_Minigame.playerSlots.participantSlot[2])) {
                g_Minigame.minigamePlayerSelectedOrder = g_Minigame.playerSlots.participantSlot[1];
            } else {
                int pick = RandomInt_Sim(2) + 1;
                g_Minigame.minigamePlayerSelectedOrder = g_Minigame.playerSlots.participantSlot[pick];
            }
            g_Minigame.rosterID = g_Minigame.toyField_turnPlayer;
            g_Minigame.toyField_newBatterInd = TRUE;
        }
        {
            s8 j;
            nextSlot = 1;
            for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
                if (j != TOY_FIELD_PITCHER_SLOT && j != g_Minigame.rosterID) {
                    g_Minigame.playerSlots.participantSlot[nextSlot] = j;
                    nextSlot++;
                }
            }
        }
    }
    g_Minigame.playerSlots.batterInd[g_Minigame.rosterID] = TRUE;
    setInMemBatterConstants(g_Minigame.rosterID);
    g_Minigame.toyField_turnPlayer = g_Minigame.rosterID;
    g_Minigame.playerSlots.participantSlot[0] = g_Minigame.minigamePlayerSelectedOrder;
    g_Minigame.playerSlots.batterInd[TOY_FIELD_PITCHER_SLOT] = FALSE;
    g_Minigame.playerSlots.fielderIndex[TOY_FIELD_PITCHER_SLOT] = 0;
    g_Fielders[g_Minigame.playerSlots.fielderIndex[TOY_FIELD_PITCHER_SLOT]].minigamePlayerSlot = g_Minigame.playerSlots.participantSlot[0];
    g_Minigame.playerSlots.batterInd[g_Minigame.playerSlots.participantSlot[1]] = FALSE;
    g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[1]] = 3;
    g_Fielders[g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[1]]].minigamePlayerSlot = g_Minigame.playerSlots.participantSlot[1];
    g_Minigame.playerSlots.batterInd[g_Minigame.playerSlots.participantSlot[2]] = FALSE;
    g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[2]] = 4;
    g_Fielders[g_Minigame.playerSlots.fielderIndex[g_Minigame.playerSlots.participantSlot[2]]].minigamePlayerSlot = g_Minigame.playerSlots.participantSlot[2];
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (g_Minigame.playerSlots.participantSlot[0] == i) {
            toyFieldTrackRole(i, 0);
        } else if (g_Minigame.rosterID == i) {
            toyFieldTrackRole(i, 1);
        } else {
            toyFieldTrackRole(i, 2);
        }
    }
    g_Minigame.turnNumberWithinRound = 0;
    g_Minigame.playerSlots.playOrder[0] = g_Minigame.rosterID;
    g_Minigame.playerSlots.playOrder[1] = TOY_FIELD_PITCHER_SLOT;
    g_Minigame.playerSlots.playOrder[2] = g_Minigame.playerSlots.participantSlot[1];
    g_Minigame.playerSlots.playOrder[3] = g_Minigame.playerSlots.participantSlot[2];
}

// .text:0x000DE744 size:0x44C mapped:0x8071D7D8
void toyField_prepareNextPitch(void) {
    s32 i;
    toyField_resetPlayStructs();
    resetPlayHudFlags();
    VEC_COPY(&g_Runners[0].positionStored, &g_Runners[0].position);
    g_Runners[0].unused_batterRunnerInd = 1;
    g_Runners[0].battingHand = g_Batter.batterHand;
    g_Runners[0].batterStayInBattersBoxReason = BATTER_STAY_REASON_NOT_IN_PLAY;
    g_Runners[0].position.x = g_Batter.batterPos.x;
    g_Runners[0].position.y = 0.0f;
    g_Runners[0].position.z = g_Batter.batterPos.z;
    g_Runners[0].runningAngle = PI;
    g_GameLogic.CountdownUntilFade = 10000;
    g_BallsStrikesOuts.storedOuts = g_BallsStrikesOuts.outs;
    g_BallsStrikesOuts.outs = 0;
    g_BallsStrikesOuts.storedOuts = 0;
    g_Ball.totalFramesAtPlay = 0;
    pauseControl.isPaused = 0;
    g_Scores.gameEndBannerQueued = 0;
    g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_PLAYING;
    g_Minigame.batterTurnOverInd = FALSE;
    g_Minigame.toyField_turnResult = TOY_FIELD_RESULT_NONE;
    g_Minigame.framesSincePanelHit = 0;
    g_Minigame.toyField_runsScored = 0;
    g_Minigame.toyField_runnerOnHome = 1;
    g_Minigame.toyField_firstPanelHitCode = 0;
    g_Minigame.toyField_coinsRemaining = 0;
    g_Minigame.panelHitInd = FALSE;
    g_Minigame.toyField_pointsCountingInd = 0;
    g_Minigame.toyField_slotStage = TOY_FIELD_SLOT_SPINNING;
    g_Minigame.toyField_slotResultFrames = 0;
    g_Minigame._19A3 = 0;
    g_Minigame.TF_framesSinceHittingPanel = 0;
    g_Minigame.TF_ballDespawnedInd = FALSE;
    g_Minigame._190E = 0;
    g_Minigame.toyField_bouncePanelResult = 0;
    g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_NONE;
    g_Minigame.toyField_framesSinceTurnEndText = 0;
    g_Minigame.toyField_turnPlayerRunsHomeInd = 0;
    g_Minigame.toyField_runsAwardState = TOY_FIELD_RUNS_AWARD_NONE;
    g_Minigame.toyField_allPanelsHitFrames = 0;
    if (g_Minigame.toyField_allPanelsBonusState == TOY_FIELD_ALL_PANELS_DONE) {
        toyField_resetHitPanels();
    }
    g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_NONE;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.minigamePoints_current_Latest[i][0] = g_Minigame.miniGameCurrentPoints[i];
        g_Minigame.minigamePoints_current_Latest[i][1] = 0;
        g_Minigame.toyField_eventPlayers[i] = -1;
    }
    for (i = 0; i < TOY_FIELD_COIN_COUNT; i++) {
        g_Minigame.coinState[i] = FALSE;
    }
    for (i = 0; i < NUM_BASES; i++) {
        if ((&g_Minigame.toyField_runnerOnHome)[i] != 0) {
            (&g_Minigame.toyField_runnerBase0)[i] = i;
        } else {
            (&g_Minigame.toyField_runnerBase0)[i] = -1;
        }
        g_Minigame.toyField_prevRunnerOn[i] = (&g_Minigame.toyField_runnerOnHome)[i];
    }
    g_FieldingLogic.playOverInd = FALSE;
    g_FieldingLogic.framesSincePlayEnded = 0;
    g_FieldingLogic.unused_always0__ = 0;
    g_FieldingLogic.hasProcessedFoulBall = 0;
    g_FieldingLogic.canEndPlayOnLooseBallInd = FALSE;
    g_FieldingLogic.always0_suppressErrorInd = 0;
    g_FieldingLogic.framesSince3rdOutWasMade = 0;
    g_RunningLogic.predictedHomeRunInd = 0;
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

// .text:0x000DE610 size:0x134 mapped:0x8071D6A4
void toyFieldEndTurn(void) {
    g_Minigame.panelHitInd = FALSE;
    if (g_Minigame.toyField_allHitsTurns != 0) {
        g_Minigame.toyField_allHitsTurns--;
        if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
            g_Minigame.toyField_allHitsTurns = 3;
        }
    }
    g_BallsStrikesOuts.outs = 0;
    g_BallsStrikesOuts.storedOuts = 0;
    g_Minigame.toyField_walkupAnimPendingInd = 1;
    if (g_Minigame.rosterID != (s8)g_Minigame.toyField_turnPlayer || g_Minigame.playerSlots.rank[g_Minigame.rosterID] == 1) {
        if (g_Minigame.toyField_turnNumber >= g_Minigame.toyField_selectedTurns) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_INIT;
            SetGameStatus(GAME_STATUS_MVP_END_GAME);
            return;
        }
    }
    if (g_Minigame.toyField_turnNumber < g_Minigame.toyField_selectedTurns &&
        g_Minigame.toyField_turnNumber % 10 == 0) {
        SetGameStatus(GAME_STATUS_INNING_TRANSITION);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
    }
}

// .text:0x000DE4FC size:0x114 mapped:0x8071D590
void minigameCalculateRankings(void) {
    int i;
    int j;
    int firstTied;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        g_Minigame.playerSlots.rank[i] = 0;
        g_Minigame.playerSlots.rankCopy[i] = 0;
    }
    for (i = 0; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        s16 points = g_Minigame.miniGameCurrentPoints[i];
        int rank = 1;
        for (j = 0; j < g_Minigame.miniGameNumberOfParticipants; j++) {
            if (g_Minigame.miniGameCurrentPoints[j] > points) {
                rank++;
            }
        }
        g_Minigame.playerSlots.rank[i] = rank;
        g_Minigame.playerSlots.rankCopy[i] = rank;
    }
    for (firstTied = 0; firstTied < MINIGAME_PLAYER_COUNT; firstTied++) {
        if (g_Minigame.playerSlots.rank[firstTied] > 1) {
            break;
        }
    }
    if (firstTied >= 4 && g_Minigame.miniGameNumberOfParticipants > 1) {
        g_Minigame.challenge_minigame_haven_tWonYetIndicator = TRUE;
    } else {
        g_Minigame.challenge_minigame_haven_tWonYetIndicator = FALSE;
    }
}

// .text:0x000DE308 size:0x1F4 mapped:0x8071D39C
void toyFieldAwardPoints(int type) {
    if (type == 20 || type == 21) {
        g_Minigame.miniGameLatestPoints[g_Minigame.rosterID] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].batter;
        g_Minigame.miniGameLatestPoints[TOY_FIELD_PITCHER_SLOT] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].pitcher;
        g_Minigame.miniGameLatestPoints[g_Fielders[g_Ball.fielderWBallIndex].minigamePlayerSlot] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].fielder;
    } else {
        g_Minigame.miniGameLatestPoints[g_Minigame.rosterID] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].batter;
        g_Minigame.miniGameLatestPoints[TOY_FIELD_PITCHER_SLOT] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].pitcher;
        g_Minigame.miniGameLatestPoints[TOY_FIELD_FIELDER_SLOT(1)] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].fielder;
        g_Minigame.miniGameLatestPoints[TOY_FIELD_FIELDER_SLOT(2)] +=
            g_Minigame.toyField_pointMultiplier * toyFieldScoreTable[type].fielder;
    }
    toyFieldRecordPoints();
}

// .text:0x000DDFA0 size:0x368 mapped:0x8071D034
void toyFieldAtBat(void) {
    if (g_Pitcher.pitchTotalTimeCounter <= 0 && pauseControl.isPaused == 0) {
        toyFieldCheckForPause();
    }
    if (pauseControl.isPaused != 0) {
        toyFieldWaitForPause();
    } else {
        atBat_Pitcher();
        atBat_batter();
        miniGameFielding();
        if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_NONE && g_Pitcher.strikeOutOrWalk != AT_BAT_END_NONE) {
            if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                g_Minigame.toyField_turnResult = TOY_FIELD_RESULT_CAUGHT;
            } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK) {
                g_Minigame.toyField_turnResult = TOY_FIELD_RESULT_WALK;
            } else {
                g_Minigame.toyField_turnResult = TOY_FIELD_RESULT_HIT_BY_PITCH;
            }
        }
        if (g_Minigame.toyField_turnResult != TOY_FIELD_RESULT_NONE) {
            toyField_processBallResult();
        }
        if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
            toyFieldAtBatOutcome();
        }
    }
}

// .text:0x000DDF1C size:0x84 mapped:0x8071CFB0
void toyField_resetPlayStructs(void) {
    setPitcherStatsToInMemPitcher(TOY_FIELD_PITCHER_SLOT);
    setDefaultInMemBall();
    setDefaultInMemPitcher();
    setDefaultInMemBatter();
    setDefaultInMemFielder();
    setDefaultAIValues();
#if VERSION >= VERSION_JP // the demos don't restart the animations and the stadium's particles between turns
    pauseAnimations();
    setAnimEffectsEnabled(TRUE);
    spawnStadiumAmbientParticles();
#endif
    g_FieldingLogic.playOverCounter = 0;
    g_GameLogic.homeRunWordAnimationCompletedInd = 0;
    g_SimulationControl.holdInd = 0;
    g_SimulationControl.holdFrames = 4;
}

// .text:0x000DDD60 size:0x1BC mapped:0x8071CDF4
void toyFieldAtBatOutcome(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
        g_GameLogic.CountdownUntilFade = toyField_turnEndFadeFrames[VIDEO_RATE][0];
    }
    g_GameLogic.CountdownUntilFade--;
    if (g_Minigame.toyField_pointsCountingInd != 0 && g_GameLogic.CountdownUntilFade < toyField_turnEndFadeFrames[VIDEO_RATE][1]) {
        g_GameLogic.CountdownUntilFade = toyField_turnEndFadeFrames[VIDEO_RATE][1];
    }
    if (g_GameLogic.CountdownUntilFade == toyField_turnEndFadeFrames[VIDEO_RATE][1] - 10) {
        toyFieldQueueTurnEndText();
    }
    if (g_GameLogic.CountdownUntilFade == 7) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
    if (g_GameLogic.CountdownUntilFade <= 0) {
        toyFieldFinishTurn();
    }
}

// .text:0x000DD9A4 size:0x3BC mapped:0x8071CA38
void toyFieldLiveBall(void) {
    if (g_Minigame.TF_framesSinceHittingPanel != 0 && g_Ball.fielderWBallIndex < 0) {
        if (g_Minigame.TF_framesSinceHittingPanel < minigameTuningConstants[VIDEO_RATE][6]) {
            g_Minigame.TF_framesSinceHittingPanel++;
        } else if (g_Minigame.TF_ballDespawnedInd == FALSE) {
            g_Minigame.TF_ballDespawnedInd = TRUE;
            toyFieldPlayHazardSound(TOY_FIELD_SOUND_BALL_DESPAWN, TOY_FIELD_SOUND_BALL_DESPAWN * 2);
        }
    }
    ballPhysics();
    miniGameDash();
    if (g_Minigame.toyField_allPanelsHitFrames != 0) {
        if (g_Minigame.toyField_allPanelsBonusState == TOY_FIELD_ALL_PANELS_NONE) {
            toyFieldApplyBallResult();
        }
    } else if (g_Minigame.toyField_ballResult != TOY_FIELD_RESULT_NONE && g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_NONE) {
        toyFieldApplyBallResult();
    } else if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_NONE) {
        processToyFieldBallState();
    }
    if (g_Minigame.toyField_turnResult != TOY_FIELD_RESULT_NONE) {
        toyField_processBallResult();
    }
    if (g_Minigame.turnOverStatus != MINIGAME_TURN_STATUS_PLAYING) {
        toyFieldLiveBallOutcome();
    }
}

// .text:0x000DD3FC size:0x5A8 mapped:0x8071C490
void toyFieldLiveBallOutcome(void) {
    if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_JUST_ENDED) {
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_COUNTDOWN;
        g_GameLogic.CountdownUntilFade = toyField_turnEndFadeFrames[VIDEO_RATE][0];
        if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_FOUL && g_Ball.foulBuntStrikeoutInd == 0) {
            g_GameLogic.CountdownUntilFade = toyField_turnEndFadeFrames[VIDEO_RATE][2];
        }
    }
    g_GameLogic.CountdownUntilFade--;
    if (g_Minigame.toyField_pointsCountingInd != 0 && g_Minigame.toyField_allPanelsBonusState == TOY_FIELD_ALL_PANELS_NONE && g_GameLogic.CountdownUntilFade < toyField_turnEndFadeFrames[VIDEO_RATE][1]) {
        g_GameLogic.CountdownUntilFade = toyField_turnEndFadeFrames[VIDEO_RATE][1];
    }
    if (g_Minigame.toyField_coinsRemaining != 0 && g_GameLogic.CountdownUntilFade < toyField_turnEndFadeFrames[VIDEO_RATE][1]) {
        g_GameLogic.CountdownUntilFade = toyField_turnEndFadeFrames[VIDEO_RATE][1];
    }

    if (g_Minigame.toyField_allPanelsBonusState != TOY_FIELD_ALL_PANELS_NONE && g_Minigame.toyField_allPanelsBonusState < TOY_FIELD_ALL_PANELS_DONE) {
        int i;
        if (g_GameLogic.CountdownUntilFade <= toyField_turnEndFadeFrames[VIDEO_RATE][1] - 10) {
            g_GameLogic.CountdownUntilFade++;
        }
        if (g_Minigame.toyField_allPanelsBonusState == TOY_FIELD_ALL_PANELS_START) {
            toyFieldAwardPoints(12);
            g_Minigame.toyField_allPanelsBonusFrames = 0;
            g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_COUNTING;
            for (i = 0; i < NUM_BASES; i++) {
                if (g_Minigame.toyField_prevRunnerOn[i] != 0) {
                    (&g_Minigame.toyField_runnerOnHome)[i] = 0;
                }
            }
#if VERSION >= VERSION_JP // the demos play the sound with music off too
            if (audioFileDescriptors.enableMusic == TRUE)
#endif
            {
                toyFieldPlayHazardSound(TOY_FIELD_SOUND_ALL_PANELS_BONUS, TOY_FIELD_SOUND_ALL_PANELS_BONUS * 2);
            }
        }
        SATURATING_INCREMENT(g_Minigame.toyField_allPanelsBonusFrames);
        if (g_Minigame.toyField_allPanelsBonusFrames > minigameTuningConstants[VIDEO_RATE][3]) {
            g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_DONE;
        }
    }

    if (g_Minigame.TF_ballDespawnedInd == FALSE && g_Ball.fielderWBallIndex < 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE &&
        g_Ball.AtBat_ContactResult >= 0) {
        if (g_GameLogic.CountdownUntilFade <=
            toyField_turnEndFadeFrames[VIDEO_RATE][1] - 10 + specialFielderActionConstants[VIDEO_RATE].standardCatchSearchFrames) {
            g_GameLogic.CountdownUntilFade++;
        }
    }
    if (g_GameLogic.CountdownUntilFade == toyField_turnEndFadeFrames[VIDEO_RATE][1] - 10) {
        if (g_Minigame.toyField_runsAwardState == TOY_FIELD_RUNS_AWARD_START || g_Minigame.toyField_runsAwardState == TOY_FIELD_RUNS_AWARD_AWARDED || (g_Minigame.toyField_runsAwardState != TOY_FIELD_RUNS_AWARD_BANNER_DONE && g_Minigame.toyField_runsScored != 0)) {
            g_GameLogic.CountdownUntilFade++;
        } else {
            toyFieldQueueTurnEndText();
        }
        SATURATING_INCREMENT(g_Minigame.toyField_framesSinceTurnEndText);
    }
    if (g_GameLogic.CountdownUntilFade == 7) {
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
    if (g_GameLogic.CountdownUntilFade <= 0) {
        toyFieldFinishTurn();
    }
}

// .text:0x000DD37C size:0x80 mapped:0x8071C410
void toyFieldFinishTurn(void) {
    if (g_Minigame.toyField_allPanelsBonusState != TOY_FIELD_ALL_PANELS_NONE) {
        camScript_stop();
        camScript_releaseFov();
    }
    g_GameLogic.playersResetPending = 1;
    g_GameLogic.playersJustReset = 1;
    g_GameLogic.hudHiddenBetweenPlays = 1;
    trackLastPitchInfo();
    if (g_Minigame.batterTurnOverInd == FALSE) {
        toyField_placeFielders();
        SetGameStatus(GAME_STATUS_DEFAULT);
    } else {
        SetGameStatus(GAME_STATUS_TRANSITION);
    }
}

// .text:0x000DD1A8 size:0x1D4 mapped:0x8071C23C
// g_GameLogic.gameStatusStep in toyFieldInningTransition
typedef enum _TOY_FIELD_INNING_STEP {
    TOY_FIELD_INNING_STEP_PICK_ROSTER = 0, // fades in and picks the roster for the first turn
    TOY_FIELD_INNING_STEP_WAIT = 1,
    TOY_FIELD_INNING_STEP_FADE_OUT = 2,
} TOY_FIELD_INNING_STEP;

void toyFieldInningTransition(void) {
    BOOL done;
    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_INNING_STEP_PICK_ROSTER:
        if (g_Minigame.toyField_turnNumber == 0) {
            if (RandomInt_Sim(100) < minigameTuningConstants[VIDEO_RATE][7] || g_Minigame.humanPlayerCount == 4) {
                int attempts = 0;
                do {
                    g_Minigame.rosterID = RandomInt_Sim(4);
                    attempts++;
                } while (attempts < 100 && g_Minigame.playerSlots.aiControlledInd[(s8)g_Minigame.rosterID] != 0);
            } else {
                int attempts = 0;
                do {
                    g_Minigame.rosterID = RandomInt_Sim(4);
                    attempts++;
                } while (attempts < 100 && g_Minigame.playerSlots.aiControlledInd[(s8)g_Minigame.rosterID] == 0);
            }
        }
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.framesInGameStatus_copy = 0;
        g_GameLogic.gameStatusStep = TOY_FIELD_INNING_STEP_WAIT;
        break;
    case TOY_FIELD_INNING_STEP_WAIT:
        done = FALSE;
        if (g_GameLogic.framesInGameStatus >= minigameTuningConstants[VIDEO_RATE][2]) {
            done = TRUE;
        } else if (g_GameLogic.framesInGameStatus_copy >= minigameTuningConstants[VIDEO_RATE][1]) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                done = TRUE;
            }
        }
        if (done) {
            g_GameLogic.gameStatusStep = TOY_FIELD_INNING_STEP_FADE_OUT;
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        break;
    case TOY_FIELD_INNING_STEP_FADE_OUT:
        if (sceneTransition.covered != 0) {
            camScript_stop();
            camScript_releaseFov();
            SetGameStatus(GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY);
        }
        break;
    }
}

// .text:0x000DD000 size:0x1A8 mapped:0x8071C094
// g_GameLogic.gameStatusStep in toy_endOfGame
typedef enum _TOY_FIELD_END_STEP {
    TOY_FIELD_END_STEP_FADE_IN = 0,
    TOY_FIELD_END_STEP_WAIT_RESULTS = 1,
    TOY_FIELD_END_STEP_RESULTS_DONE = 2, // 30 frames, then the challenge exit or the post-game menu
    TOY_FIELD_END_STEP_POST_MENU = 3,
    TOY_FIELD_END_STEP_CHALLENGE_FADE_OUT = 4,
    TOY_FIELD_END_STEP_EXIT = 5,
} TOY_FIELD_END_STEP;

void toyField_endOfGame(void) {
    switch (g_GameLogic.gameStatusStep) {
    case TOY_FIELD_END_STEP_FADE_IN:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        g_GameLogic.gameStatusStep = TOY_FIELD_END_STEP_WAIT_RESULTS;
        break;
    case TOY_FIELD_END_STEP_WAIT_RESULTS:
        if (g_GameLogic.framesInGameStatus > FRAMES(1800)) {
            g_GameLogic.gameStatusStep = TOY_FIELD_END_STEP_RESULTS_DONE;
            g_GameLogic.framesInGameStatus_copy = 0;
        } else if (g_GameLogic.framesInGameStatus > FRAMES(300)) {
            if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START)) {
                g_GameLogic.gameStatusStep = TOY_FIELD_END_STEP_RESULTS_DONE;
                g_GameLogic.framesInGameStatus_copy = 0;
            }
        }
        break;
    case TOY_FIELD_END_STEP_RESULTS_DONE:
        if (g_GameLogic.framesInGameStatus_copy > 30) {
            if (g_Minigame.challengeModeInd != 0) {
                g_GameLogic.gameStatusStep = TOY_FIELD_END_STEP_CHALLENGE_FADE_OUT;
            } else {
                g_GameLogic.gameStatusStep = TOY_FIELD_END_STEP_POST_MENU;
            }
        }
        break;
    case TOY_FIELD_END_STEP_POST_MENU:
        pauseControl.screen = 0;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_INIT;
        SetGameStatus(GAME_STATUS_MINIGAME_POST_MENU);
        break;
    case TOY_FIELD_END_STEP_CHALLENGE_FADE_OUT:
        changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
        if (sceneTransition.covered != 0) {
            g_GameLogic.gameStatusStep = 10; // nothing handles step 10 in this function, as in the original
        }
        break;
    case TOY_FIELD_END_STEP_EXIT:
        if (g_Minigame.challenge_minigame_haven_tWonYetIndicator != 0) {
            g_d_GameSettings.minigameResultRank = 0;
        } else {
            g_d_GameSettings.minigameResultRank = g_Minigame.playerSlots.rank[g_d_GameSettings.humanMinigameSlot];
        }
        g_GameLogic.framesOfExitingToMenu = 1;
        break;
    }
}

// .text:0x000DCF44 size:0xBC mapped:0x8071BFD8
void toyFieldCheckForPause(void) {
    int i;
    for (i = 0; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        s8 port = g_Minigame.playerSlots.characterIndex[i];
        if (port >= 0 && g_Minigame.playerSlots.aiControlledInd[i] == 0 &&
            (g_Controls[port].newButtonInput & INPUT_BUTTON_START)) {
            pauseControl.isPaused = 1;
            pauseControl.port = g_Minigame.playerSlots.characterIndex[i];
            pauseMenu_setScreen(0);
            QueueTextToDisplay(14, 0);
            break;
        }
    }
}

// .text:0x000DCED0 size:0x74 mapped:0x8071BF64
void toyFieldWaitForPause(void) {
    SATURATING_INCREMENT(pauseControl.counter);
    highLevelSimulationFlag[0] = TRUE;
    if (pauseControl.counter > FRAMES(60)) {
        pauseMenu_setScreen(1);
        SetGameStatus(GAME_STATUS_PAUSED);
    } else {
        miniGameFielding();
    }
}

// .text:0x000DCC80 size:0x250 mapped:0x8071BD14
void toyFieldPause(void) {
    SATURATING_INCREMENT(pauseControl.counter);
    SATURATING_INCREMENT(pauseControl.stateFrames);
    highLevelSimulationFlag[0] = TRUE;
    pauseControl.input[0] = g_Controls[pauseControl.port].buttonInput;
    pauseControl.input[1] = g_Controls[pauseControl.port].newButtonInput;
    pauseControl.input[2] = g_Controls[pauseControl.port].repeatButtonInput;
    switch (pauseControl.state) {
    case TOY_FIELD_PAUSE_STATE_INIT:
        pauseControl.cursor = 0;
        pauseControl.isPaused = 0;
        pauseControl.optionSet = TOY_FIELD_MENU_PAUSE;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_OPENING;
        break;
    case TOY_FIELD_PAUSE_STATE_OPENING:
        pauseControl.stateFrames = 0;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_OPEN_WAIT;
        break;
    case TOY_FIELD_PAUSE_STATE_OPEN_WAIT:
        if (pauseControl.stateFrames >= TOY_FIELD_PAUSE_OPEN_FRAMES) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_MENU;
        }
        break;
    case TOY_FIELD_PAUSE_STATE_MENU:
        toyFieldPauseMenuInput();
        pauseControl.stateFrames = 0;
        break;
    case TOY_FIELD_PAUSE_STATE_RESUME:
        pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_RESUME_WAIT;
        break;
    case TOY_FIELD_PAUSE_STATE_RESUME_WAIT:
        if (pauseControl.optionListExit == OPTION_LIST_EXIT_DONE) {
            SetGameStatus(GAME_STATUS_AT_BAT);
        }
        break;
    case TOY_FIELD_PAUSE_STATE_HOW_TO_PLAY:
        pauseControl.optionListExit = OPTION_LIST_EXIT_ANIMATE;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_HOW_TO_PLAY_WAIT;
        break;
    case TOY_FIELD_PAUSE_STATE_HOW_TO_PLAY_WAIT:
        if (pauseControl.optionListExit == OPTION_LIST_EXIT_DONE) {
            pauseControl.helpTopic = 2;
            pauseControl.state = TOY_FIELD_PAUSE_STATE_INIT;
            SetGameStatus(GAME_STATUS_HOW_TO_PLAY_SCREEN);
        }
        break;
    case TOY_FIELD_PAUSE_STATE_HELP_PAGES:
        minigamePauseHelpUpdate();
        break;
    case TOY_FIELD_PAUSE_STATE_QUIT_PROMPT:
        switch (exitMenu_main(pauseControl.input[1])) {
        case EXIT_MENU_RESULT_QUIT:
            g_GameLogic.framesInGameStatus_copy = 0;
            pauseControl.state = TOY_FIELD_PAUSE_STATE_QUIT;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            pauseControl.state = TOY_FIELD_PAUSE_STATE_MENU;
            break;
        }
        break;
    case TOY_FIELD_PAUSE_STATE_QUIT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
            g_d_GameSettings.quitFromPause = 1;
            messageBox_forceClosed();
            g_GameLogic.framesOfExitingToMenu = 1;
        }
        break;
    }
}

// .text:0x000DCA68 size:0x218 mapped:0x8071BAFC
void toyFieldPauseMenuInput(void) {
    if (pauseControl.input[1] & INPUT_BUTTON_START) {
        pauseControl.state = TOY_FIELD_PAUSE_STATE_RESUME;
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
    } else if (pauseControl.input[1] & INPUT_BUTTON_A) {
        if (pauseControl.cursor == 0) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_RESUME;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        } else if (pauseControl.cursor == 1) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_HELP_PAGES;
            pauseControl.minigameHelpState = MINIGAME_PAUSE_HELP_STAGE_INIT;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        } else if (pauseControl.cursor == 2) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_HOW_TO_PLAY;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        } else if (pauseControl.cursor == 3) {
            exitMenu_resetFrame();
            pauseControl.state = TOY_FIELD_PAUSE_STATE_QUIT_PROMPT;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        }
    } else if (pauseControl.input[1] & INPUT_BUTTON_B) {
        if (pauseControl.cursor != 0) {
            pauseControl.cursor = 0;
        } else {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_RESUME;
        }
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
    } else if (((u16*)pauseControl.input)[2] & INPUT_BUTTON_UP) {
        if (pauseControl.cursor > 0) {
            pauseControl.cursor--;
        } else {
            pauseControl.cursor = 3;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (((u16*)pauseControl.input)[2] & INPUT_BUTTON_DOWN) {
        pauseControl.cursor++;
        if (pauseControl.cursor >= 4) {
            pauseControl.cursor = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    }
}

// .text:0x000DC6E8 size:0x380 mapped:0x8071B77C
void toyFieldPostMenu(void) {
    SATURATING_INCREMENT(pauseControl.stateFrames);
    switch (pauseControl.state) {
    case TOY_FIELD_PAUSE_STATE_INIT:
        pauseControl.cursor = 0;
        pauseControl.optionSet = TOY_FIELD_MENU_POST;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_OPENING;
        break;
    case TOY_FIELD_PAUSE_STATE_OPENING:
        pauseControl.stateFrames = 0;
        pauseControl.state = TOY_FIELD_PAUSE_STATE_OPEN_WAIT;
        break;
    case TOY_FIELD_PAUSE_STATE_OPEN_WAIT:
        if (pauseControl.stateFrames >= TOY_FIELD_PAUSE_OPEN_FRAMES) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_MENU;
        }
        break;
    case TOY_FIELD_PAUSE_STATE_MENU:
        toyFieldPostMenuInput();
        pauseControl.stateFrames = 0;
        break;
    case TOY_FIELD_PAUSE_STATE_POST_FADE:
        if (pauseControl.stateFrames >= 20) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_POST_EXIT;
        }
        break;
    case TOY_FIELD_PAUSE_STATE_POST_EXIT: {
        BOOL start;
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;

        pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
        start = FALSE;
        if (pauseControl.cursor == 0) {
            SetGameStatus(GAME_STATUS_GAME_START_MOVIE);
            g_Minigame.retryInd = 1;
            start = TRUE;
        } else if (pauseControl.cursor == 1) {
            g_Minigame.nextGameStatus = GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT;
            SetGameStatus(GAME_STATUS_TOY_STADIUM_LOAD);
            start = TRUE;
        }
        if (start) {
            initializeMinigameData();
            minigameWinnerSpotlight_stop();
            minigameWinnerStars_stop();
            if (pauseControl.cursor == 1) {
                mm_UnloadModels();
            }
        }
        break;
    }
    case POST_TOY_FIELD_STATE_QUIT_PROMPT:
        switch (exitMenu_main(g_Controls[pauseControl.port].newButtonInput)) {
        case EXIT_MENU_RESULT_QUIT:
            minigameWinnerSpotlight_stop();
            minigameWinnerStars_stop();
            g_GameLogic.framesInGameStatus_copy = 0;
            pauseControl.state = TOY_FIELD_PAUSE_STATE_QUIT;
            break;
        case EXIT_MENU_RESULT_CANCEL:
            pauseControl.state = TOY_FIELD_PAUSE_STATE_MENU;
            break;
        }
        break;
    case POST_TOY_FIELD_STATE_QUIT:
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(45)) {
            changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            pauseControl.optionListExit = OPTION_LIST_EXIT_NOW;
            messageBox_forceClosed();
            g_GameLogic.framesOfExitingToMenu = 1;
        }
        break;
    }
}

// .text:0x000DC5A4 size:0x144 mapped:0x8071B638
void toyFieldPostMenuInput(void) {
    int pressed = checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A);
    if (pressed) {
        pauseControl.port = pressed - 1;
        if (pauseControl.cursor == 2) {
            exitMenu_resetFrame();
            pauseControl.state = TOY_FIELD_PAUSE_STATE_QUIT_PROMPT;
        } else {
            pauseControl.state = TOY_FIELD_PAUSE_STATE_POST_FADE;
        }
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
    } else if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_UP)) {
        if (pauseControl.cursor != 0) {
            pauseControl.cursor--;
        } else {
            pauseControl.cursor = 2;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_DOWN)) {
        pauseControl.cursor++;
        if (pauseControl.cursor >= 3) {
            pauseControl.cursor = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    }
}

// .text:0x000DC380 size:0x224 mapped:0x8071B414
void processToyFieldBallState(void) {
    if (g_Ball.framesSinceLastBounce == 0 && g_Ball.wallBounceFrames != 3) {
        s32 code = g_Ball.collisionCode;
        if (code >= 0x80) {
            code -= 0x80;
        }
        if (code >= 0x70 && code < 0x79) {
            g_Minigame.toyField_bouncePanelResult = toyField_panelResults[code - 0x70];
        }
    }

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
        g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_FOUL;
    } else if (g_Minigame.toyField_firstPanelHitCode != 0) {
        g_Minigame.toyField_ballResult = toyField_panelResults[g_Minigame.toyField_firstPanelHitCode - 0x70];
    } else if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_HOMERUN;
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
            g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_GROUND_RULE_DOUBLE;
        } else {
            g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_FOUL;
        }
        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
    } else if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        if (g_Ball.ballState == BALL_STATE_HELD) {
            InMemFielder* fielder = &g_Fielders[g_Ball.fielderWBallIndex];
            if (fielder->hitKnockbackCountdown != 0 || fielder->catchAnimLockInd != 0) {
                return;
            }
        } else if (!(g_Ball.ballVelocity < 0.003f || g_Ball.groundRuleDoubleInd != 0 ||
                     g_Ball.ballStoppingCode1ReallySlow2Stopped == BALL_STOPPING_CODE_STOPPED)) {
            return;
        }
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
            g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_CAUGHT;
        } else {
            if (g_Minigame.toyField_bouncePanelResult == 0) {
                if (foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
                    g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_FOUL;
                } else {
                    g_Minigame.toyField_ballResult = TOY_FIELD_RESULT_CAUGHT;
                }
            } else {
                g_Minigame.toyField_ballResult = g_Minigame.toyField_bouncePanelResult;
            }
            g_Minigame.lastKnownBallPosX = g_Ball.ballPosition.x;
            g_Minigame.lastKnownBallPosZ = g_Ball.ballPosition.z;
            g_Minigame.TF_framesSinceHittingPanel = 1;
        }
    }
}

// .text:0x000DC240 size:0x140 mapped:0x8071B2D4
void toyFieldApplyBallResult(void) {
    g_Minigame.toyField_turnResult = g_Minigame.toyField_ballResult;
    if (toyField_areAllPanelsHit()) {
        if (g_Minigame.toyField_allPanelsHitFrames == 0) {
            g_Minigame.toyField_turnResult = TOY_FIELD_RESULT_ALL_PANELS_HIT;
        }
        if (g_Minigame.toyField_allPanelsHitFrames > 60) {
            g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_START;
        } else if (g_Minigame.toyField_allPanelsHitFrames < 0xFE) {
            g_Minigame.toyField_allPanelsHitFrames++;
        } else {
            g_Minigame.toyField_allPanelsHitFrames = 0xFF;
        }
    } else if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_CAUGHT || g_Ball.foulBuntStrikeoutInd != 0) {
        if (g_Ball.foulBuntStrikeoutInd == 0) {
            QueueTextToDisplay(1, 0);
        }
        g_Minigame.toyField_turnPlayer = g_Minigame.minigamePlayerSelectedOrder;
        if (g_Ball.fielderWBallIndex >= 0) {
            g_Minigame.toyField_turnPlayer = g_Fielders[g_Ball.fielderWBallIndex].minigamePlayerSlot;
        }
    } else if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_FOUL) {
        foulBall();
    } else if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_HOMERUN) {
        QueueTextToDisplay(15, 0);
    }
}

// .text:0x000DA834 size:0x1A0C mapped:0x807198C8
void toyField_processBallResult(void) {
    int i;
    int j;
    SATURATING_INCREMENT(g_Minigame.framesSincePanelHit);
    if (g_Minigame.framesSincePanelHit <= 1) {
        if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_FOUL && g_Ball.foulBuntStrikeoutInd == 0) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            toyFieldAwardPoints(11);
            return;
        }
        g_Minigame.panelHitInd = TRUE;
        if (g_Minigame.toyField_turnResult >= TOY_FIELD_RESULT_FOUL && g_Minigame.toyField_turnResult <= TOY_FIELD_RESULT_HIT_BY_PITCH) {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            switch (g_Minigame.toyField_turnResult) {
            case TOY_FIELD_RESULT_FOUL:
                toyFieldAwardPoints(22);
                break;
            case TOY_FIELD_RESULT_CAUGHT:
                if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT || g_Ball.foulBuntStrikeoutInd != 0) {
                    toyFieldAwardPoints(22);
                } else if (g_Minigame.toyField_firstPanelHitCode == 0x71) {
                    toyFieldAwardPoints(9);
                } else {
                    toyFieldAwardPoints(10);
                }
                break;
            case TOY_FIELD_RESULT_SINGLE:
                toyFieldAwardPoints(0);
                break;
            case TOY_FIELD_RESULT_GROUND_RULE_DOUBLE:
                toyFieldAwardPoints(1);
                break;
            case TOY_FIELD_RESULT_TRIPLE:
                toyFieldAwardPoints(2);
                break;
            case TOY_FIELD_RESULT_HOMERUN:
                if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
                    toyFieldAwardPoints(4);
                } else {
                    toyFieldAwardPoints(3);
                }
                break;
            case TOY_FIELD_RESULT_WALK:
                toyFieldAwardPoints(23);
                break;
            case TOY_FIELD_RESULT_HIT_BY_PITCH:
                toyFieldAwardPoints(23);
                break;
            }
            if (g_Minigame.toyField_turnResult >= TOY_FIELD_RESULT_SINGLE && g_Minigame.toyField_turnResult <= TOY_FIELD_RESULT_HOMERUN) {
                toyFieldPlayHazardSound(TOY_FIELD_SOUND_HIT_RESULT, TOY_FIELD_SOUND_HIT_RESULT * 2);
            }
            if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_CAUGHT || g_Ball.foulBuntStrikeoutInd != 0) {
                if (g_Ball.fielderWBallIndex >= 0) {
                    g_Minigame.toyField_turnPlayer = g_Fielders[g_Ball.fielderWBallIndex].minigamePlayerSlot;
                } else {
                    g_Minigame.toyField_turnPlayer = g_Minigame.minigamePlayerSelectedOrder;
                }
            }
        } else if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_SLOT_MACHINE) {
            toyField_startSlotMachine();
            toyFieldPickEventTargets();
            g_Minigame.TF_framesSinceHittingPanel = 1;
        } else if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_COIN_PANEL_1 || g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_COIN_PANEL_2) {
            if (g_Minigame.lastKnownBallPosX < 0.0f) {
                toyFieldSpawnCoins(30, 6);
            } else {
                toyFieldSpawnCoins(30, 4);
            }
            g_Minigame.TF_framesSinceHittingPanel = 1;
            g_Minigame.toyField_coinLifetimeRow = 0;
        } else {
            g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
        }
        if (g_Minigame.toyField_turnResult >= TOY_FIELD_RESULT_SINGLE && g_Minigame.toyField_turnResult <= TOY_FIELD_RESULT_HOMERUN) {
            int shift = g_Minigame.toyField_turnResult - (TOY_FIELD_RESULT_SINGLE - 1);
            for (i = 0; i < shift; i++) {
                if (g_Minigame.toyField_runnerOnThird != 0) {
                    g_Minigame.toyField_runsScored++;
                }
                for (j = 3; j > 0; j--) {
                    (&g_Minigame.toyField_runnerOnHome)[j] = (&g_Minigame.toyField_runnerOnHome)[j - 1];
                    (&g_Minigame.toyField_runnerOnHome)[j - 1] = 0;
                }
            }
            for (i = 0; i < 4; i++) {
                if ((&g_Minigame.toyField_runnerBase0)[i] >= 0) {
                    (&g_Minigame.toyField_runnerBase0)[i] += shift;
                    if ((&g_Minigame.toyField_runnerBase0)[i] >= 4) {
                        (&g_Minigame.toyField_runnerBase0)[i] = 4;
                    }
                }
            }
        }
        if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_WALK || g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_HIT_BY_PITCH) {
            int count;
            if (g_Minigame.toyField_runnerOnThird != 0) {
                g_Minigame.toyField_runsScored++;
            }
            for (count = 1; count < 4; count++) {
                if ((&g_Minigame.toyField_runnerOnHome)[count] == 0) {
                    break;
                }
            }
            for (j = count; j >= 1; j--) {
                (&g_Minigame.toyField_runnerOnHome)[j] = (&g_Minigame.toyField_runnerOnHome)[j - 1];
                (&g_Minigame.toyField_runnerOnHome)[j - 1] = 0;
            }
            for (i = 0; i < 4; i++) {
                if ((&g_Minigame.toyField_runnerBase0)[i] < 0) {
                    break;
                }
                (&g_Minigame.toyField_runnerBase0)[i]++;
                if ((&g_Minigame.toyField_runnerBase0)[i] >= 4) {
                    (&g_Minigame.toyField_runnerBase0)[i] = 4;
                }
            }
        }
        for (i = 0; i < 4; i++) {
            if (g_Ball.fielderWBallIndex >= 0 && (s8)g_Minigame.minigameFielderIndex[i] == g_Ball.fielderWBallIndex) {
                if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                    toyFieldAwardPoints(20);
                } else {
                    toyFieldAwardPoints(21);
                }
                break;
            }
        }
        g_Minigame.batterTurnOverInd = TRUE;
    } else {
        if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_SLOT_MACHINE) {
            if (g_Minigame.toyField_slotStage == TOY_FIELD_SLOT_SPINNING) {
                SATURATING_INCREMENT(g_Minigame.toyField_slotSpinFrames);
                for (i = 0; i < 3; i++) {
                    u8 state = g_Minigame.toyField_reelState[i];
                    if (state == TOY_FIELD_REEL_SPINNING) {
                        if (g_Minigame.toyField_slotSpinFrames > toyField_slotConsts[VIDEO_RATE][i]) {
                            g_Minigame.toyField_reelState[i] = TOY_FIELD_REEL_SLOWING;
                        }
                    } else if (state == TOY_FIELD_REEL_SLOWING) {
                        if (i == 0) {
                            if (g_Minigame.toyField_slotSpinFrames > toyField_slotConsts[VIDEO_RATE][3]) {
                                g_Minigame.toyField_reelState[i] = TOY_FIELD_REEL_STOPPING;
                            }
                        } else if (i == 2) {
                            if (g_Minigame.toyField_reelHudStage[i - 1] == TOY_FIELD_REEL_HUD_STAGE_STOPPED) {
                                g_Minigame.toyField_reelState[i] = TOY_FIELD_REEL_STOPPING;
                            }
                        } else {
                            if (g_Minigame.toyField_reelHudStage[i - 1] >= TOY_FIELD_REEL_HUD_STAGE_STOPPING) {
                                g_Minigame.toyField_reelState[i] = TOY_FIELD_REEL_STOPPING;
                            }
                        }
                    }
                }
            } else if (g_Minigame.toyField_slotStage != 1) {
                if (g_Minigame.toyField_slotStage == TOY_FIELD_SLOT_APPLY_EVENT) {
                    toyField_applySlotEvent();
                    g_Minigame.toyField_slotStage = TOY_FIELD_SLOT_EVENT_APPLIED;
                } else {
                    if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_ALL_HITS) {
                        g_Minigame.toyField_allHitsTurns = 3;
                        if (g_Minigame.toyField_slotResultFrames == 1) {
                            toyField_reloadLayout();
                        }
                    }
                    SATURATING_INCREMENT(g_Minigame.toyField_slotResultFrames);
                }
            }
        }
        if (g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_COIN_PANEL_1 || g_Minigame.toyField_turnResult == TOY_FIELD_RESULT_COIN_PANEL_2) {
            toyFieldUpdateCoins();
        }
    }
}

// .text:0x000DA640 size:0x1F4 mapped:0x807196D4
void toyFieldSpawnCoins(int count, int type) {
    int i;
    f32 spread;

    g_Minigame.toyField_coinsRemaining = count;
    g_Minigame.panelHitInd = TRUE;
    spread = toyField_coinSpawnAreas[type][2];
    g_Minigame.coinFrameCounter[0] = 0;
    if (count >= 20) {
        spread = toyField_coinSpawnAreas[type][3];
    }
    for (i = 0; i < count; i++) {
        int angle;
        int roll;
        f32 radius;
        f32 cosine;
        f32 sine;
        f32 speed;
        TOY_FIELD_COIN_VISIBLE(i) = TRUE;
        TOY_FIELD_COIN_POSITION(i).y = 0.8f;
        roll = rand();
        radius = 0.001f * (roll % (int)(1000.0f * spread));
        angle = rand() % SANG_MAX_ANGLE;
        angle = normalizeAngle(angle);
        getComponentsFromSAng(angle, &cosine, &sine);
        TOY_FIELD_COIN_POSITION(i).x = cosine * radius + toyField_coinSpawnAreas[type][0];
        TOY_FIELD_COIN_POSITION(i).z = sine * radius + toyField_coinSpawnAreas[type][1];
        speed = RandomF32_Game_Range(0.0f, 0.03f);
        TOY_FIELD_COIN_VELOCITY(i).x = cosine * speed;
        TOY_FIELD_COIN_VELOCITY(i).z = sine * speed;
        TOY_FIELD_COIN_VELOCITY(i).y = RandomF32_Game_Range(0.08f, 0.12f);
    }
}

// .text:0x000D9EA0 size:0x7A0 mapped:0x80718F34
void toyFieldUpdateCoins(void) {
    int i;

    if (g_Minigame.toyField_coinsRemaining != 0) {
        SATURATING_INCREMENT(g_Minigame.coinFrameCounter[0]);
        for (i = 0; i < TOY_FIELD_COIN_COUNT; i++) {
            if (TOY_FIELD_COIN_VISIBLE(i) != 0) {
                if (g_Minigame.coinFrameCounter[0] > toyField_coinLifetimeFrames[VIDEO_RATE][g_Minigame.toyField_coinLifetimeRow * 2]) {
                    TOY_FIELD_COIN_VISIBLE(i) = FALSE;
                } else {
                    TOY_FIELD_COIN_VELOCITY(i).y -= TOY_FIELD_COIN_GRAVITY;
                    TOY_FIELD_COIN_VELOCITY(i).x *= TOY_FIELD_COIN_DAMPING;
                    TOY_FIELD_COIN_VELOCITY(i).y *= TOY_FIELD_COIN_DAMPING;
                    TOY_FIELD_COIN_VELOCITY(i).z *= TOY_FIELD_COIN_DAMPING;
                    TOY_FIELD_COIN_POSITION(i).x += TOY_FIELD_COIN_VELOCITY(i).x;
                    TOY_FIELD_COIN_POSITION(i).y += TOY_FIELD_COIN_VELOCITY(i).y;
                    TOY_FIELD_COIN_POSITION(i).z += TOY_FIELD_COIN_VELOCITY(i).z;
                    if (TOY_FIELD_COIN_POSITION(i).y <= TOY_FIELD_COIN_FLOOR) {
                        TOY_FIELD_COIN_POSITION(i).y = TOY_FIELD_COIN_FLOOR;
                        TOY_FIELD_COIN_VELOCITY(i).y = -TOY_FIELD_COIN_VELOCITY(i).y;
                        TOY_FIELD_COIN_VELOCITY(i).x *= TOY_FIELD_COIN_BOUNCE;
                        TOY_FIELD_COIN_VELOCITY(i).y *= TOY_FIELD_COIN_BOUNCE;
                        TOY_FIELD_COIN_VELOCITY(i).z *= TOY_FIELD_COIN_BOUNCE;
                    }
                }
            }
        }

        for (i = 0; i < TOY_FIELD_COIN_COUNT; i++) {
            if (TOY_FIELD_COIN_VISIBLE(i) != 0) {
                f32 nearest0;
                f32 nearest1;
                f32 nearest2;
                f32 distance;
                int slot;
                nearest1 = nearest2 = 999.9f;
                nearest0 = toyFieldCoinDistanceToFielder(i, 0);
                if (TOY_FIELD_FIELDER_SLOT(1) >= 0) {
                    nearest1 = toyFieldCoinDistanceToFielder(i, 1);
                }
                if (TOY_FIELD_FIELDER_SLOT(2) >= 0) {
                    nearest2 = toyFieldCoinDistanceToFielder(i, 2);
                }
                if (nearest0 < nearest2) {
                    if (nearest0 < nearest1) {
                        slot = TOY_FIELD_FIELDER_SLOT(0);
                        distance = nearest0;
                    } else {
                        slot = TOY_FIELD_FIELDER_SLOT(1);
                        distance = nearest1;
                    }
                } else if (nearest1 < nearest2) {
                    slot = TOY_FIELD_FIELDER_SLOT(1);
                    distance = nearest1;
                } else {
                    slot = TOY_FIELD_FIELDER_SLOT(2);
                    distance = nearest2;
                }
                if (distance < toyField_coinPickupRadii[TOY_FIELD_FIELDER(slot).Weight]) {
                    TOY_FIELD_COIN_VISIBLE(i) = FALSE;
                    g_Minigame.miniGameCurrentPoints[slot] +=
                        minigameTuningConstants[VIDEO_RATE][8] * g_Minigame.toyField_pointMultiplier;
                    if (--g_Minigame.toyField_coinsRemaining == 0 && g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
                        g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
                    }
                    if (sound_crowd_EffectsStruct.coinSoundCooldown == 0) {
                        toyFieldPlayHazardSound(TOY_FIELD_SOUND_COIN, TOY_FIELD_SOUND_COIN * 2);
                        sound_crowd_EffectsStruct.coinSoundCooldown = coinSoundCooldownFrames[0];
                    }
                }
            }
        }

        if (g_Minigame.coinFrameCounter[0] > toyField_coinLifetimeFrames[VIDEO_RATE][g_Minigame.toyField_coinLifetimeRow * 2]) {
            if (g_Minigame.turnOverStatus == MINIGAME_TURN_STATUS_PLAYING) {
                g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
            }
            if (g_Minigame.toyField_coinsRemaining != 0) {
                g_Minigame.miniGameLatestPoints[g_Minigame.rosterID] =
                    g_Minigame.toyField_coinsRemaining * g_Minigame.toyField_pointMultiplier;
                g_Minigame.minigamePoints_current_Latest[g_Minigame.rosterID][0] =
                    g_Minigame.miniGameCurrentPoints[g_Minigame.rosterID];
                g_Minigame.minigamePoints_current_Latest[g_Minigame.rosterID][1] =
                    g_Minigame.miniGameLatestPoints[g_Minigame.rosterID];
                g_Minigame.toyField_coinsRemaining = 0;
            }
        }
    }
}

#define TOY_FIELD_NEXT_PANEL_CODE(dst, code)                 \
    do {                                                     \
        int k;                                               \
        for (k = 0; k < TOY_FIELD_REEL_SYMBOL_COUNT; k++) {                            \
            if ((code) == toyField_reelSymbols[2][k]) {          \
                break;                                       \
            }                                                \
        }                                                    \
        k++;                                                 \
        if (k >= TOY_FIELD_REEL_SYMBOL_COUNT) {                                        \
            k = 0;                                           \
        }                                                    \
        (dst) = toyField_reelSymbols[2][k];                      \
    } while (0)

// .text:0x000D9A30 size:0x470 mapped:0x80718AC4
void toyField_startSlotMachine(void) {
    int stage = 0;
    int rank = 1;
    BOOL special = FALSE;
    int i;
    int third;
    int flags;
    int mine;
    u8 mode;

    third = g_Minigame.toyField_selectedTurns / 3;
    // BUG: the larger limit is tested first, so stage 1 can never be chosen.
    if (third * 2 > g_Minigame.toyField_turnNumber) {
        stage = 2;
    } else if (third > g_Minigame.toyField_turnNumber) {
        stage = 1;
    }

    flags = 0;
    mine = g_Minigame.miniGameCurrentPoints[g_Minigame.rosterID];
    for (i = 0; i < g_Minigame.miniGameNumberOfParticipants; i++) {
        if (i != g_Minigame.rosterID) {
            s16 other = g_Minigame.miniGameCurrentPoints[i];
            if (mine < other) {
                flags |= 1;
            }
            if (mine > other) {
                flags |= 0x10;
            }
        }
    }
    if (!(flags & 1)) {
        rank = 0;
    } else if (!(flags & 0x10)) {
        rank = 2;
    }

    mode = RandomIndexFromWeights(toyField_slotEventWeights[g_Minigame.miniGameNumberOfParticipants - 2][stage][rank], 8);
    g_Minigame.toyField_slotEvent = mode;
    if (g_d_GameSettings.exhibitionMatchInd == FALSE && g_Minigame.rosterID == scoutState.humanTeam) {
        starMissionsMinigamesSpecialAction(STAR_MISSION_MINIGAME_EVENT_TOY_FIELD, mode, 0);
    }

    if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_LOSE_POINTS) {
        if (g_Minigame.toyField_runnerOnFirst == 0 && g_Minigame.toyField_runnerOnSecond == 0 &&
            g_Minigame.toyField_runnerOnThird == 0) {
            g_Minigame.toyField_slotEvent = TOY_FIELD_SLOT_EVENT_OUT;
        } else if (rand() % 100 < toyField_slotConsts[VIDEO_RATE][5]) {
            g_Minigame.toyField_slotEvent = TOY_FIELD_SLOT_EVENT_OUT;
        }
        if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_OUT) {
            if (rand() % 99 < toyField_slotConsts[VIDEO_RATE][4]) {
                special = TRUE;
            }
        }
    }

    for (i = 0; i < 3; i++) {
        g_Minigame.toyField_reelPos[i] = RandomInt_Sim(TOY_FIELD_REEL_SYMBOL_COUNT);
        g_Minigame.toyField_reelState[i] = TOY_FIELD_REEL_SPINNING;
        if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_OUT) {
            if (special) {
                if (i == 0) {
                    g_Minigame.toyField_reelTarget[0] = toyField_reelSymbols[i][RandomInt_Sim(TOY_FIELD_REEL_SYMBOL_COUNT)];
                } else if (i == 1) {
                    g_Minigame.toyField_reelTarget[1] = g_Minigame.toyField_reelTarget[0];
                } else {
                    TOY_FIELD_NEXT_PANEL_CODE(g_Minigame.toyField_reelTarget[2], g_Minigame.toyField_reelTarget[0]);
                }
            } else {
                g_Minigame.toyField_reelTarget[i] = toyField_reelSymbols[i][RandomInt_Sim(TOY_FIELD_REEL_SYMBOL_COUNT)];
                if (i == 2 && g_Minigame.toyField_reelTarget[0] == g_Minigame.toyField_reelTarget[1] && g_Minigame.toyField_reelTarget[0] == g_Minigame.toyField_reelTarget[2]) {
                    TOY_FIELD_NEXT_PANEL_CODE(g_Minigame.toyField_reelTarget[2], g_Minigame.toyField_reelTarget[2]);
                }
            }
        } else {
            g_Minigame.toyField_reelTarget[i] = g_Minigame.toyField_slotEvent;
        }
    }
    g_Minigame.toyField_slotSpinFrames = 0;
}

// .text:0x000D9868 size:0x1C8 mapped:0x807188FC
void toyFieldPickEventTargets(void) {
    u8 order[4][2];
    u32 count;
    u32 i;
    int slot;

    minigame_rankPlayers(order, MINIGAME_RANK_BY_POINTS);
    count = 0;
    i = 0;
    do {
        if (order[i][1] == 0) {
            count++;
        }
    } while (++i < g_Minigame.miniGameNumberOfParticipants);
    switch (g_Minigame.toyField_slotEvent) {
    case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ALL:
        g_Minigame.toyField_eventActor = g_Minigame.rosterID;
        i = 0;
        slot = 1;
        do {
            if (i != g_Minigame.rosterID) {
                g_Minigame.toyField_eventPlayers[slot++] = i;
            }
        } while (++i < g_Minigame.miniGameNumberOfParticipants);
        break;
    case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ONE:
        g_Minigame.toyField_eventActor = g_Minigame.rosterID;
        do {
            g_Minigame.toyField_eventVictim = RandomInt_Sim(g_Minigame.miniGameNumberOfParticipants);
        } while (g_Minigame.toyField_eventVictim == g_Minigame.toyField_eventActor);
        break;
    case TOY_FIELD_SLOT_EVENT_STEAL_FROM_LEADER:
    case TOY_FIELD_SLOT_EVENT_SWAP_POINTS:
        g_Minigame.toyField_eventActor = g_Minigame.rosterID;
        if (count == 1 && order[0][0] == g_Minigame.rosterID) {
            count = 0;
            i = 0;
            do {
                if (order[i][1] == 1) {
                    count++;
                }
            } while (++i < g_Minigame.miniGameNumberOfParticipants);
            g_Minigame.toyField_eventVictim = order[1 + RandomInt_Sim(count)][0];
        } else {
            do {
                g_Minigame.toyField_eventVictim = order[RandomInt_Sim(count)][0];
            } while (g_Minigame.toyField_eventVictim == g_Minigame.toyField_eventActor);
        }
        break;
    }
}

// .text:0x000D8CD0 size:0xB98 mapped:0x80717D64
void toyField_applySlotEvent(void) {
    s32 i;
    g_Minigame.toyField_slotResultFrames = 0;
    if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_STEAL_FROM_ALL || g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_STEAL_FROM_ONE || g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_STEAL_FROM_LEADER || g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_SWAP_POINTS) {
        switch (g_Minigame.toyField_slotEvent) {
        case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ALL: {
            g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventActor] = 0;
            i = 1;
            do {
                int points = toyFieldScoreTable[15].batter * g_Minigame.toyField_pointMultiplier;
                if (g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventPlayers[i]] < points) {
                    points = g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventPlayers[i]];
                }
                g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventActor] += points;
                g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventPlayers[i]] = -points;
                i++;
            } while (i < g_Minigame.miniGameNumberOfParticipants);
            toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_POINTS, TOY_FIELD_SOUND_STEAL_POINTS * 2);
            break;
        }
        case TOY_FIELD_SLOT_EVENT_STEAL_FROM_ONE: {
            int points = toyFieldScoreTable[13].batter * g_Minigame.toyField_pointMultiplier;
            if (g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventVictim] < points) {
                points = g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventVictim];
            }
            g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventActor] = points;
            g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventVictim] = -points;
            toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_POINTS, TOY_FIELD_SOUND_STEAL_POINTS * 2);
            break;
        }
        case TOY_FIELD_SLOT_EVENT_STEAL_FROM_LEADER: {
            int points = toyFieldScoreTable[14].batter * g_Minigame.toyField_pointMultiplier;
            if (g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventVictim] < points) {
                points = g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventVictim];
            }
            g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventActor] = points;
            g_Minigame.miniGameLatestPoints[g_Minigame.toyField_eventVictim] = -points;
            toyFieldPlayHazardSound(TOY_FIELD_SOUND_STEAL_POINTS, TOY_FIELD_SOUND_STEAL_POINTS * 2);
            break;
        }
        case TOY_FIELD_SLOT_EVENT_SWAP_POINTS: {
            s16 temp = g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventActor];
            g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventActor] = g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventVictim];
            g_Minigame.miniGameCurrentPoints[g_Minigame.toyField_eventVictim] = temp;
            toyFieldPlayHazardSound(TOY_FIELD_SOUND_SWAP_POINTS, TOY_FIELD_SOUND_SWAP_POINTS * 2);
            break;
        }
        }
        if (g_Minigame.toyField_slotEvent != TOY_FIELD_SLOT_EVENT_SWAP_POINTS) {
            toyFieldRecordPoints();
        }
    } else if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_LOSE_POINTS) {
        g_Minigame.toyField_turnResult = TOY_FIELD_RESULT_CAUGHT;
        toyFieldPlayHazardSound(TOY_FIELD_SOUND_LOSE_POINTS, TOY_FIELD_SOUND_LOSE_POINTS * 2);
        toyFieldAwardPoints(18);
    } else if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_BASES_LOADED) {
        g_Minigame.toyField_basesLoadedTurns = 2;
        g_Minigame.toyField_turnPlayer = g_Minigame.rosterID;
        toyFieldPlayHazardSound(TOY_FIELD_SOUND_BASES_LOADED, TOY_FIELD_SOUND_BASES_LOADED * 2);
        toyFieldAwardPoints(16);
        g_Minigame.toyField_runnerOnFirst = 1;
        g_Minigame.toyField_runnerOnSecond = 1;
        g_Minigame.toyField_runnerOnThird = 1;
    } else if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_ALL_HITS) {
        g_Minigame.toyField_turnPlayer = g_Minigame.rosterID;
        toyFieldPlayHazardSound(TOY_FIELD_SOUND_ALL_HITS, TOY_FIELD_SOUND_ALL_HITS * 2);
        toyFieldAwardPoints(17);
    }
    g_Minigame.turnOverStatus = MINIGAME_TURN_STATUS_JUST_ENDED;
    if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_LOSE_POINTS || g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_OUT) {
        g_BallsStrikesOuts.outs++;
        QueueTextToDisplay(1, 0);
        if (g_Minigame.rosterID == (s8)g_Minigame.toyField_turnPlayer) {
            g_Minigame.toyField_turnPlayer = g_Minigame.minigamePlayerSelectedOrder;
        }
    }
    if (g_Minigame.toyField_slotEvent == TOY_FIELD_SLOT_EVENT_BASES_LOADED) {
        g_Minigame.toyField_outsRemaining = g_Minigame.toyField_maxOuts;
    } else {
        g_Minigame.batterTurnOverInd = TRUE;
    }
}

// .text:0x000D8A10 size:0x2C0 mapped:0x80717AA4
void toyField_updateAllPanelsBonus(void) {
    if (g_Minigame.toyField_allPanelsBonusState == TOY_FIELD_ALL_PANELS_START) {
        int i;
        toyFieldAwardPoints(12);
        g_Minigame.toyField_allPanelsBonusFrames = 0;
        g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_COUNTING;
        for (i = 0; i < NUM_BASES; i++) {
            if (g_Minigame.toyField_prevRunnerOn[i] != 0) {
                (&g_Minigame.toyField_runnerOnHome)[i] = 0;
            }
        }
#if VERSION >= VERSION_JP // the demos play the sound with music off too
        if (audioFileDescriptors.enableMusic == TRUE)
#endif
        {
            toyFieldPlayHazardSound(TOY_FIELD_SOUND_ALL_PANELS_BONUS, TOY_FIELD_SOUND_ALL_PANELS_BONUS * 2);
        }
    }
    SATURATING_INCREMENT(g_Minigame.toyField_allPanelsBonusFrames);
    if (g_Minigame.toyField_allPanelsBonusFrames > minigameTuningConstants[VIDEO_RATE][3]) {
        g_Minigame.toyField_allPanelsBonusState = TOY_FIELD_ALL_PANELS_DONE;
    }
}
