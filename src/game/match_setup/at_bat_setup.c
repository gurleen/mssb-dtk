#include "game/match_setup/at_bat_setup.h"
#include "game/replay/replay_inputs.h"
#include "game/batting/batter_ai.h"
#include "game/pitching/pitcher_ai.h"
#include "game/math/game_math.h"
#include "game/match_setup/pause_menu.h"
#include "main/team_management/team_management.h"


// .text:0x0001E328 size:0xC4 mapped:0x8065D3BC
void initializeAIConstants(void) {
    g_AiLogic.aiLevelScaled[0] = (int)g_GameLogic.AIDifficulty0Special3Weak[0] * U8_MAX / 4;
    g_AiLogic.aiLevelScaled[1] = (int)g_GameLogic.AIDifficulty0Special3Weak[1] * U8_MAX / 4;
    resetBatterAIBoxPosition();
    pauseControl.cpuPitcherChangePending[0] = 0;
    pauseControl.cpuPitcherChangePending[1] = 0;
    pauseControl._21C = 0;
    pauseControl._21D = 0;
    if (g_GameLogic.teamIsCPU[g_GameLogic.homeTeamInd]) {
        g_GameLogic.runnerAIInd[0] = 1;
    }
    if (g_GameLogic.teamIsCPU[g_GameLogic.homeTeamInd ^ 1]) {
        g_GameLogic.runnerAIInd[1] = 1;
    }
    g_AiLogic.aIPitchDesiredEndingLocIndex = U8_MAX;
}

// .text:0x0001E178 size:0x1B0 mapped:0x8065D20C
void copyLineupsForPauseMenu(void) {
    s32 i;
    s32 team;

    resetLastPitchData();
    for (i = 0; i < 10; i++) {
        pauseControl.battingOrderCopy[g_GameLogic.battingTeamIsHome][i * 2] =
            g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][i][0];
        pauseControl.battingOrderCopy[g_GameLogic.battingTeamIsHome][i * 2 + 1] =
            g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][i][1];
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            pauseControl.lineupCopy[team][i] = lineUpInfoStruct[team][i].inLineup;
        }
    }
}

// .text:0x0001E154 size:0x24 mapped:0x8065D1E8
void betweenABSetPitcherBatter(void) {
    resetPitcherPreAB();
    resetBatterPreAB();
}
