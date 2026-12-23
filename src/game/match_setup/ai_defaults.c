#include "game/match_setup/ai_defaults.h"
#define REP_HEADER_DATA_FN getRepHeaderData_aiDefaults
#include "header_rep_data.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/match_setup/inning_phase.h"
#include "game/math/game_math.h"
#include "game/pitching/pitcher_ai.h"
#include "game/batting/batter_ai.h"
#include "game/match_setup/ai_tables.h"


static inline void setHighUrgencySituationTracker(void) {
    int runners;
    int scoreB;
    int scoreA;

    g_AiLogic.unused_highUrgencySituationTracker = 1;

    // runnersAtStartOfPlayMask is the runners on base when the play started (RUNNER_BIT_ON_* bits).
    runners = 0;
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) {
        runners = 1;
    }
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_SECOND) {
        runners++;
    }

    if (g_Scores.inningPhase >= INNING_PHASE_FINAL && g_Scores.halfInning != 0 && runners != 0) {
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total + runners >
            g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
            g_AiLogic.unused_highUrgencySituationTracker = 4;
            return;
        }
    }
    if (g_Scores.inningPhase >= INNING_PHASE_LATE && runners != 0) {
        scoreA = g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
        scoreB = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
        if (scoreA < scoreB && scoreA + runners >= scoreB) {
            g_AiLogic.unused_highUrgencySituationTracker = 3;
            return;
        }
        if (scoreA == scoreB) {
            g_AiLogic.unused_highUrgencySituationTracker = 2;
            return;
        }
    }
    if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total + 5 <
        g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
        g_AiLogic.unused_highUrgencySituationTracker = 0;
    }
}

// .text:0x0001DEB8 size:0x29C mapped:0x8065CF4C
void setDefaultAIValues(void) {
    int i;

    g_AiLogic.aIDifficultyMultiplierArray[0] = (f32)g_AiLogic.aiLevelScaled[0] / 255.0f;
    g_AiLogic.aIDifficultyMultiplierArray[1] = (f32)g_AiLogic.aiLevelScaled[1] / 255.0f;
    setHighUrgencySituationTracker();
    pitcherAINewBatter();
    batterAIPlanNextPitch();

    if (g_d_GameSettings.minigamesEnabled) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            u8* fl = (u8*)&g_FieldingLogic + i * 6;
            fl[0x78] = 0;
            fl[0x77] = 0;
            if (RandomInt_Game(100) <
                aiDashProbabilities[g_Fielders[(s8)g_Minigame.minigameFielderIndex[i]].AILevel3Weak0Powerful]) {
                fl[0x78] = 1;
            }
        }
    } else {
        u8* fl = (u8*)&g_FieldingLogic;
        fl[0x78] = 0;
        fl[0x77] = 0;
        if (RandomInt_Game(100) < aiDashProbabilities[g_Fielders[0].AILevel3Weak0Powerful]) {
            fl[0x78] = 1;
        }
    }
}
