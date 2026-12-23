#include "game/pitching/pitcher_stamina.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/stat_lookups.h"
#include "main/team_management/roster_data.h"
#include "game/math/game_math.h"
#include "game/batting/batter_ai.h"
#include "game/match_setup/inning_phase.h"
#include "game/match_setup/pause_menu.h"

#define LINEUP_SLOTS 10


typedef struct {
    int rosterID;
    int differentClass;
} RelieverCandidate;

#define LINEUP_DST(i) pauseControl.cpuLineup[g_GameLogic.teamFielding][i]
#define LINEUP_SRC(i) g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i]

#define COPY_BATTING_LINEUP()                                \
    for (i = 0; i < LINEUP_SLOTS; i++) {                     \
        LINEUP_DST(i).rosterID = LINEUP_SRC(i)[0];           \
        LINEUP_DST(i).currentRosterID = LINEUP_SRC(i)[0];    \
        LINEUP_DST(i).position = LINEUP_SRC(i)[1];           \
        LINEUP_DST(i).currentPosition = LINEUP_SRC(i)[1];    \
    }

// .text:0x0001DD68 size:0x150 mapped:0x8065CDFC
void updateHighUrgencySituationTracker(void) {
    u8 inning;
    int battingScore;
    int runners;
    int fieldingScore;
    g_AiLogic.unused_highUrgencySituationTracker = 1;
    runners = 0;
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) {
        runners = 1;
    }
    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_SECOND) {
        runners++;
    }
    inning = g_Scores.inningPhase;
    // >= INNING_PHASE_FINAL includes extra innings.
    if (inning >= INNING_PHASE_FINAL && g_Scores.halfInning != 0 && runners != 0) {
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total + runners >
            g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
            g_AiLogic.unused_highUrgencySituationTracker = 4;
            return;
        }
    }
    if (inning >= INNING_PHASE_LATE && runners != 0) {
        battingScore = g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
        fieldingScore = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
        if (battingScore < fieldingScore && battingScore + runners >= fieldingScore) {
            g_AiLogic.unused_highUrgencySituationTracker = 3;
            return;
        } else if (battingScore == fieldingScore) {
            g_AiLogic.unused_highUrgencySituationTracker = 2;
            return;
        }
    }
    if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total + 5 <
        g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
        g_AiLogic.unused_highUrgencySituationTracker = 0;
    }
}

// .text:0x0001DD48 size:0x20 mapped:0x8065CDDC
void trackLastPitchInfo(void) {
    batterAITrackLastPitch();
}

// .text:0x0001DC30 size:0x118 mapped:0x8065CCC4
void cpuCheckPitcherRelief(void) {
    int changed;
    int i;
    if (g_GameLogic.teamIsCPU[g_GameLogic.teamFielding] != 0) {
        changed = 0;
        COPY_BATTING_LINEUP();
        changed |= pitcherRelief_pickReliever();
        if (changed) {
            pauseControl.cpuPitcherChangePending[g_GameLogic.teamFielding] = 1;
        }
    }
}

// .text:0x0001DB5C size:0xD4 mapped:0x8065CBF0
void pitcherRelief_updateLineup(void) {
    int i;
    COPY_BATTING_LINEUP();
    pitcherRelief_pickReliever();
}

// .text:0x0001D86C size:0x2F0 mapped:0x8065C900
BOOL pitcherRelief_pickReliever(void) {
    // Kept gotos: a break needs a second test of i after the loop.
    RelieverCandidate cand[9];
    int nCand;
    int team = g_GameLogic.teamFielding;
    int pitcher = pauseControl.cpuLineup[team][0].rosterID;
    int newPitcher;
    int pitcherClass;
    int i;
    int pick;
    int nDiff;
#if VERSION >= VERSION_US
    int pos;
#endif

    if (getAdjustedPitcherStamina(team, pitcher, 0) >= pitcherStaminaChangesAndPenalties[3]) {
        return 0;
    }
    for (i = 0, nCand = 0; i < 9; i++) {
#if VERSION >= VERSION_JP // the demos leave out a pitcher who is exactly at the limit
        if (getAdjustedPitcherStamina(g_GameLogic.teamFielding, i, 0) >= pitcherStaminaChangesAndPenalties[3]) {
#else
        if (getAdjustedPitcherStamina(g_GameLogic.teamFielding, i, 0) > pitcherStaminaChangesAndPenalties[3]) {
#endif
            cand[nCand].rosterID = i;
            nCand++;
        }
    }
    if (nCand == 0) {
        return 0;
    }
#if VERSION >= VERSION_JP // the demos read the class of the wrong character: i is one past the last roster slot here
    pitcherClass = inMemRoster[team][pitcher].stats.CharacterClass;
#else
    pitcherClass = inMemRoster[team][i].stats.CharacterClass;
#endif
    for (i = 0, nDiff = 0; i < nCand; i++) {
        cand[i].differentClass = 0;
        if (pitcherClass != inMemRoster[team][cand[i].rosterID].stats.CharacterClass) {
            cand[i].differentClass = 1;
            nDiff++;
        }
    }
    if (nDiff != 0) {
        pick = RandomInt_Sim(nDiff);
        for (i = 0; i < nCand; i++) {
            if (cand[i].differentClass != 0) {
                if (pick == 0) {
                    newPitcher = cand[i].rosterID;
                    goto found;
                }
                pick--;
            }
        }
    }
    pick = RandomInt_Sim(nCand);
    for (i = 0; i < nCand; i++) {
        if (pick == 0) {
            newPitcher = cand[i].rosterID;
            goto found;
        }
        pick--;
    }
    return 0;

found: // goto: a helper or a break changes the code
    for (i = 1; i < LINEUP_SLOTS; i++) {
        if (newPitcher == pauseControl.cpuLineup[team][i].rosterID) {
#if VERSION >= VERSION_US
            pos = pauseControl.cpuLineup[team][i].position;
#endif
            pauseControl.cpuLineup[team][i].currentPosition = 0;
            pauseControl.cpuLineup[team][0].currentRosterID = newPitcher;
        }
    }
    for (i = 1; i < LINEUP_SLOTS; i++) {
        if (pitcher == pauseControl.cpuLineup[team][i].rosterID) {
            pauseControl.cpuLineup[team][i].currentPosition = US_JP(pos, pitcher);
        }
    }
    return 1;
}
