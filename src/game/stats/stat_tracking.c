#include "game/stats/stat_tracking.h"
#define REP_HEADER_DATA_FN getRepHeaderData_statTracking
#include "header_rep_data.h"
#include "game/stats/result_stats.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/roster_init.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/fielding/fielder_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/stat_lookups.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/baserunning/play_result_tracking.h"
#include "game/stats/run_scoring.h"
#include "game/challenge/star_missions.h"
#include "game/math/saturating_increment.h"
#include "main/team_management/team_management.h"
#include "game/ball/ball_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/fielding/fielder_ai.h"
#include "game/challenge/scout_state.h"
#include "game/challenge/star_mission_data.h"
#include "main/frontend/game_settings_types.h"
#include "game/math/game_math.h"

// Lineup slot or position for a player who is not in the lineup. The lineup slot starts at 0. 0xA is set only on the
// displaced pitcher's entry when a DH is in the lineup. game_rel_entry.c writes the same value.
#define NOT_IN_LINEUP 0xA

// .text:0x0007BC0C size:0x14 mapped:0x806BACA0
void stats_requestReplay(void) {
    g_Stats.replayPending = REPLAY_PENDING_REQUESTED;
}

// .text:0x0007BBF8 size:0x14 mapped:0x806BAC8C
void stats_requestReplay2(void) {
    g_Stats.replayPending = REPLAY_PENDING_REQUESTED;
}

// .text:0x0007BBC0 size:0x38 mapped:0x806BAC54
StatisticsPitcher* getCurrentPitcherStats(void) {
    return &PitcherStats_P1_P2[g_GameLogic.teamFielding]
                              [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0]
                                                                         [0]];
}

// .text:0x0007BB74 size:0x4C mapped:0x806BAC08
StatisticsBatter* getCurrentBatterStats(void) {
    return &BatterStats_P1_P2[g_GameLogic.teamBatting]
                             [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome]
                                                                        [g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome]]
                                                                        [0]];
}

// .text:0x0007B308 size:0x86C mapped:0x806BA39C
void initializeStats(void) {
    s32 team;
    s32 i;
    PlayerAppearance* entry;
    int found;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            BatterStats_P1_P2[team][i].onFieldForAPitch = 0;
            BatterStats_P1_P2[team][i].plateAppearances = 0;
            BatterStats_P1_P2[team][i].AtBats = 0;
            BatterStats_P1_P2[team][i].Hits = 0;
            BatterStats_P1_P2[team][i].Singles = 0;
            BatterStats_P1_P2[team][i].Doubles = 0;
            BatterStats_P1_P2[team][i].Triples = 0;
            BatterStats_P1_P2[team][i].HomeRuns = 0;
            BatterStats_P1_P2[team][i].BuntSuccesses = 0;
            BatterStats_P1_P2[team][i].SacFlies = 0;
            BatterStats_P1_P2[team][i].GIDP = 0;
            BatterStats_P1_P2[team][i].Strikeouts = 0;
            BatterStats_P1_P2[team][i].Walks_4Balls = 0;
            BatterStats_P1_P2[team][i].Walks_Hit = 0;
            BatterStats_P1_P2[team][i].RBI = 0;
            BatterStats_P1_P2[team][i].runs = 0;
            BatterStats_P1_P2[team][i].BasesStolen = 0;
            BatterStats_P1_P2[team][i].AB_W_RISP = 0;
            BatterStats_P1_P2[team][i].hits_W_RISP = 0;
            BatterStats_P1_P2[team][i].runnersAdvancedAgainst = 0;
            BatterStats_P1_P2[team][i].fielder_playsInvolvedIn = 0;
            BatterStats_P1_P2[team][i].RBI_W_RISP = 0;
            BatterStats_P1_P2[team][i].HR_W_RISP = 0;
            BatterStats_P1_P2[team][i]._19 = 0;
            BatterStats_P1_P2[team][i].currentPosition[0] = 0;
            BatterStats_P1_P2[team][i].currentPosition[1] = 0;
            BatterStats_P1_P2[team][i].currentPosition[2] = 0;
            BatterStats_P1_P2[team][i].currentPosition[3] = 0;
            BatterStats_P1_P2[team][i].currentPosition[4] = 0;
            BatterStats_P1_P2[team][i].currentPosition[5] = 0;
            BatterStats_P1_P2[team][i].currentPosition[6] = 0;
            BatterStats_P1_P2[team][i].currentPosition[7] = 0;
            BatterStats_P1_P2[team][i]._22 = 0;
            BatterStats_P1_P2[team][i].BigPlays = 0;
            BatterStats_P1_P2[team][i].StarHitsActivated = 0;

            PitcherStats_P1_P2[team][i].battersFaced = 0;
            PitcherStats_P1_P2[team][i].runsAllowed = 0;
            PitcherStats_P1_P2[team][i].earnedRunsAllowed = 0;
            PitcherStats_P1_P2[team][i].walks = 0;
            PitcherStats_P1_P2[team][i].battersHit = 0;
            PitcherStats_P1_P2[team][i].hitsAllowed = 0;
            PitcherStats_P1_P2[team][i].homeRunsAllowed = 0;
            PitcherStats_P1_P2[team][i].pitchesThrown = 0;
            PitcherStats_P1_P2[team][i].stamina = pitcherStaminaChangesAndPenalties[0];
            PitcherStats_P1_P2[team][i].wasPitcher = 0;
            PitcherStats_P1_P2[team][i].wins = 0;
            PitcherStats_P1_P2[team][i].losses = 0;
            PitcherStats_P1_P2[team][i].saves = 0;
            PitcherStats_P1_P2[team][i].reliefWins = 0;
            PitcherStats_P1_P2[team][i].completeGames = 0;
            PitcherStats_P1_P2[team][i].shutouts = 0;
            PitcherStats_P1_P2[team][i].holds = 0;
            PitcherStats_P1_P2[team][i].outsAsPitcher = 0;
            PitcherStats_P1_P2[team][i].maxPitchSpeed = 0;
            PitcherStats_P1_P2[team][i].strikeouts = 0;
            PitcherStats_P1_P2[team][i].starPitchesThrown = 0;

            pitchingInfo_A_H[team][i].outsWhileLeading = 0;
            pitchingInfo_A_H[team][i].holdEligible = 0;
        }
    }

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        storedInningInfo.timesThroughLineup[team] = 1;
        storedInningInfo._48[team] = 1;
        storedInningInfo.pitchersUsed[team] = 1;
        storedInningInfo.noHitterTracker[team] = NO_HITTER_STATE_PERFECT;
        storedInningInfo.consecutiveStrikeouts[team] = 0;
        storedInningInfo.pitching[team].nABs = 0;
        storedInningInfo.consecutiveABsWithOuts[team] = 0;
        storedInningInfo.mvp[team].leader = -1;
        for (i = 1; i <= PLAYERS_PER_TEAM; i++) {
            storedInningInfo.lastAtBatHadRunnerInScoringPosition[team][i] = 0;
        }
    }

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < (int)ARRAY_COUNT(StatsScreenScores.scores[team].all); i++) {
            StatsScreenScores.scores[team].all[i] = 0xFFFF;
            StatsScreenScores.hits[team].all[i] = 0;
        }
        StatsScreenScores.stealsAgainst[team] = 0;
        StatsScreenScores.mvpRosterLoc[team] = -1;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < (int)ARRAY_COUNT(StatsScreenScores.pitcherLog[team]); i++) {
            StatsScreenScores.pitcherLog[team][i].pitcher = -1;
            StatsScreenScores.pitcherLog[team][i].inning = 0;
        }
        for (i = 0; i < (int)ARRAY_COUNT(StatsScreenScores.catcherLog[team]); i++) {
            StatsScreenScores.catcherLog[team][i] = -1;
        }
    }
    for (i = 0; i < (int)ARRAY_COUNT(StatsScreenScores.homeRunHitters); i++) {
        StatsScreenScores.homeRunHitters[i] = -1;
    }
    StatsScreenScores.winningPitcher = -1;
    StatsScreenScores.losingPitcher = -1;
    StatsScreenScores.savePitcher = -1;
    StatsScreenScores.inning = 0;
    StatsScreenScores.noHitterKind = NO_HITTER_STATE_NONE;
    StatsScreenScores.goAheadRunPitcher = -1;
    StatsScreenScores.walkOffRunner = -1;
    StatsScreenScores.walkOffBatter = -1;
    StatsScreenScores.walkOffHomeRunBatter = -1;
    StatsScreenScores.lateGoAheadHitTeam = -1;
    StatsScreenScores.lateGoAheadHitBatter = -1;
    StatsScreenScores.goAheadRbiTeam = -1;
    StatsScreenScores.goAheadRbiBatter = -1;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < (int)ARRAY_COUNT(plateAppearanceLog[team]); i++) {
            plateAppearanceLog[team][i].inning = 0;
            plateAppearanceLog[team][i].battingOrder = 0;
            plateAppearanceLog[team][i].rosterID = -1;
            plateAppearanceLog[team][i].result = 0;
            plateAppearanceLog[team][i].fielder = 0;
            plateAppearanceLog[team][i].rbis = 0;
        }
    }

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            playerAppearances[team][i].firstInning = 0;
            playerAppearances[team][i].lastInning = 0;
            playerAppearances[team][i].position = NOT_IN_LINEUP;
            playerAppearances[team][i].f = 0;
            playerAppearances[team][i].a = 9;
            playerAppearances[team][i].lineupSlot = 0;
        }
    }

    // Both passes read and write team 0; team 1's onFieldForAPitch flags are never seeded here.
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (lineUpInfoStruct[0][i].inLineup == 1) {
                BatterStats_P1_P2[0][i].onFieldForAPitch = 1;
            }
        }
    }

    PitcherStats_P1_P2[g_GameLogic.teamFielding]
                      [g_GameLogic.battingOrderAndPositionMapping[g_Scores.halfInning ^ 1][0][0]]
                          .wasPitcher = 1;
    PitcherStats_P1_P2[g_GameLogic.teamBatting]
                      [g_GameLogic.battingOrderAndPositionMapping[g_Scores.halfInning][0][0]]
                          .wasPitcher = 1;
    storedInningInfo.pitching[0].lastPitcher = g_GameLogic.battingOrderAndPositionMapping[0][0][0];
    storedInningInfo.pitching[1].lastPitcher = g_GameLogic.battingOrderAndPositionMapping[1][0][0];

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        found = 0;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            entry = &playerAppearances[team ^ g_GameLogic.homeTeamInd]
                                 [g_GameLogic.battingOrderAndPositionMapping[team][i + 1][0]];
            entry->firstInning = 1;
            entry->lastInning = 1;
            entry->position = g_GameLogic.battingOrderAndPositionMapping[team][i + 1][1];
            entry->f = 1;
            entry->a = team;
            entry->lineupSlot = i + 1;
            if (g_GameLogic.battingOrderAndPositionMapping[team][i + 1][1] == LINEUP_POSITION_DH) {
                found = 1;
            }
        }
        if (found) {
            entry = &playerAppearances[team ^ g_GameLogic.homeTeamInd]
                                 [g_GameLogic.battingOrderAndPositionMapping[team][0][0]];
            entry->firstInning = 1;
            entry->lastInning = 1;
            entry->position = 0;
            entry->f = 1;
            entry->a = 9;
            entry->lineupSlot = NOT_IN_LINEUP;
        }
    }
    storedInningInfo.nBattersThisInning2Stored = 0;
    storedInningInfo.nBattersThisInning2 = 0;
}

// .text:0x0007B130 size:0x1D8 mapped:0x806BA1C4
void resetGameControlVars_duringNewInning(void) {
    s32 slot;
    s32 team;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
            if (lineUpInfoStruct[team][slot].inLineup == 1) {
                playerAppearances[team][slot].lastInning = g_Scores.Inning;
            }
        }
    }

    storedInningInfo.atBatResultHistory[0] = 0;
    storedInningInfo.atBatResultHistory[1] = 0;
    storedInningInfo.atBatResultHistory[2] = 0;
    storedInningInfo.atBatResultHistory[3] = 0;
    storedInningInfo.atBatResultHistory[4] = 0;
    storedInningInfo.batterIDStored = -1;
    storedInningInfo.inningPitchesCompleted = 0;
    storedInningInfo.rbisWaitingToBeAddedToScoreStored = 0;
    storedInningInfo.nBattersThisInning = 1;
    storedInningInfo.nBattersThisInning2Stored = storedInningInfo.nBattersThisInning2;
    storedInningInfo.nBattersThisInning2 = 0;
    storedInningInfo.consecutiveHits = 0;
    storedInningInfo.consecutiveHits2 = 0;
    storedInningInfo.consecutiveWalks = 0;
    storedInningInfo.consecutiveHBP = 0;
    storedInningInfo.consecutiveWalksOrHBP = 0;
    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        pitchingInfo_A_H[g_GameLogic.teamFielding][slot].pitcherMark = -1;
        pitchingInfo_A_H[g_GameLogic.teamFielding][slot].lastFieldingPosition = -1;
        pitchingInfo_A_H[g_GameLogic.teamFielding][slot]._04 = -1;
    }
    pitchingInfo_A_H[g_GameLogic.teamFielding]
                    [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]]
                        .pitcherMark = 0;
}

// .text:0x0007AFE4 size:0x14C mapped:0x806BA078
void intializeRunnersDuringTransition(void) {
    int half = g_Scores.halfInning;
    int batter = g_GameLogic.currentBatterPerTeam[half];

    storedInningInfo.batterResultBase = -1;
    storedInningInfo.tentativeBatterBase = 0;
    storedInningInfo.playResultCode = PLAY_RESULT_CODE_NONE;
    storedInningInfo.runnersTargetedWhileBatterForceable = -1;
    storedInningInfo.nRunnersForcedOut = 0;
    storedInningInfo.rbisWaitingToBeAddedToScore = 0;
    if (storedInningInfo.nBattersThisInning2 < 0xFE) {
        storedInningInfo.nBattersThisInning2++;
    } else {
        storedInningInfo.nBattersThisInning2 = 0xFF;
    }
    if (batter == 1) {
        if (storedInningInfo.nBattersThisInning2 > 1 || g_Scores.Inning != 1) {
            storedInningInfo.timesThroughLineup[half]++;
        }
        setRunnerOnBaseIndicators();
    }
    storedInningInfo.strikeBallDigits[0] = 0;
    storedInningInfo.strikeBallDigits[1] = 0;
    storedInningInfo.strikeBallDigits[2] = 0;
    storedInningInfo.strikeBallDigits[3] = 0;
    storedInningInfo.strikeBallDigits[4] = 0;
    storedInningInfo.strikeBallDigits[5] = 0;
    storedInningInfo.strikeBallDigits[6] = 0;
}

// .text:0x0007AF68 size:0x7C mapped:0x806B9FFC
void setRunnerOnBaseIndicators(void) {
    s32 i;

    storedInningInfo.batterResultBase = -1;
    storedInningInfo.baserunnerTrackingState = BASERUNNER_TRACKING_NOT_STARTED;
    for (i = 1; i < NUM_BASES; i++) {
        if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE) {
            storedInningInfo.runnerForcedCd[i - 1] = RUNNER_FORCE_CODE_FORCED_TO_ADVANCE;
        } else {
            storedInningInfo.runnerForcedCd[i - 1] = RUNNER_FORCE_CODE_NONE;
        }
    }
}

// .text:0x0007AEEC size:0x7C mapped:0x806B9F80
void setRunnerOnBaseIndicators2(void) {
    s32 i;

    storedInningInfo.batterResultBase = -1;
    storedInningInfo.baserunnerTrackingState = BASERUNNER_TRACKING_NOT_STARTED;
    for (i = 1; i < NUM_BASES; i++) {
        if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE) {
            storedInningInfo.runnerForcedCd[i - 1] = RUNNER_FORCE_CODE_FORCED_TO_ADVANCE;
        } else {
            storedInningInfo.runnerForcedCd[i - 1] = RUNNER_FORCE_CODE_NONE;
        }
    }
}

// .text:0x0007AEE8 size:0x4 mapped:0x806B9F7C
void fn_3_7AEE8(void) {
    return;
}

// .text:0x0007AEA8 size:0x40 mapped:0x806B9F3C
int getBattingTeamAtBatIndex(void) {
    return g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome] +
           (storedInningInfo.timesThroughLineup[g_GameLogic.battingTeamIsHome] - 1) * PLAYERS_PER_TEAM - 1;
}

static inline int getLineupPlayer(int slot) {
    return g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][slot][0];
}

static inline int getLineupPosition(int slot) {
    return g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][slot][1];
}

// .text:0x0007AD68 size:0x140 mapped:0x806B9DFC
void updatePitcherFieldingPositions(void) {
    int k;
    int pitcher = getLineupPlayer(0);

    if (pitchingInfo_A_H[g_GameLogic.teamFielding][pitcher].pitcherMark < 0) {
        pitchingInfo_A_H[g_GameLogic.teamFielding][pitcher].pitcherMark = 0;
    } else {
        pitchingInfo_A_H[g_GameLogic.teamFielding][pitcher]._04 = 0;
    }
    for (k = 1; k <= PLAYERS_PER_TEAM; k++) {
        int pos = getLineupPosition(k);
        int idx = getLineupPlayer(k);
        if (pos > 0 && pitchingInfo_A_H[g_GameLogic.teamFielding][idx].pitcherMark == 0 &&
            pos != pitchingInfo_A_H[g_GameLogic.teamFielding][idx].lastFieldingPosition) {
            pitchingInfo_A_H[g_GameLogic.teamFielding][idx].lastFieldingPosition = pos;
        }
    }
}

// .text:0x0007AB78 size:0x1F0 mapped:0x806B9C0C
void stats_logCurrentPitcherAndCatcher(int newPitcherInd) {
    s32 i;
    int pitcher;
#ifdef __MWERKS__
    int catcher;
#else
    int catcher = 1; // BUG: not set without a catcher, as in Toy Field. The caller leaves 1 in the register.
#endif

    if (newPitcherInd != 0) {
        if (g_Scores.pitchersUsed[g_GameLogic.fieldingTeamIsHome] < 0xFE) {
            g_Scores.pitchersUsed[g_GameLogic.fieldingTeamIsHome]++;
        } else {
            g_Scores.pitchersUsed[g_GameLogic.fieldingTeamIsHome] = 0xFF;
        }
    }

    pitcher = g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
    for (i = 1; i <= PLAYERS_PER_TEAM; i++) {
        if (g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][1] == FIELDING_POSITION_CATCHER) {
            catcher = g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i][0];
            break;
        }
    }

    if (StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][0].pitcher == -1) {
        StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][0].pitcher = pitcher;
        StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][0].inning = 1;
        StatsScreenScores.catcherLog[g_GameLogic.teamFielding][0] = catcher;
        return;
    }
    for (i = 1; i < (int)ARRAY_COUNT(StatsScreenScores.pitcherLog[0]); i++) {
        if (StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][i].pitcher == -1) {
            if (StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][i - 1].pitcher != pitcher) {
                StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][i].pitcher = pitcher;
                StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][i].inning = g_Scores.Inning;
                SATURATING_INCREMENT(storedInningInfo.pitchersUsed[g_GameLogic.fieldingTeamIsHome]);
            }
            break;
        }
    }
    if (newPitcherInd == 0) {
        for (i = 1; i < 5; i++) {
            if (StatsScreenScores.catcherLog[g_GameLogic.teamFielding][i] == -1) {
                if (StatsScreenScores.catcherLog[g_GameLogic.teamFielding][i - 1] != catcher) {
                    StatsScreenScores.catcherLog[g_GameLogic.teamFielding][i] = catcher;
                }
                return;
            }
        }
    }
}

// .text:0x0007AB34 size:0x44 mapped:0x806B9BC8
void incrementPitchCount(void) {
    StatisticsPitcher* pitcher =
        &PitcherStats_P1_P2[g_GameLogic.teamFielding]
                           [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]];
    pitcher->pitchesThrown++;
}

#ifndef __MWERKS__
// BUG: some fielders have no roster entry. Their location is -1 at the start of a play, and 20 to 23 in
// practice. On the console the flag of such a fielder lands in the objects next to BatterStats_P1_P2.
static void setOnFieldForAPitch(int team, int rosterLocation) {
    int index = team * PLAYERS_PER_TEAM + rosterLocation;
    int count = TEAMS_PER_GAME * PLAYERS_PER_TEAM;
    int offset = (index - count) * (int)sizeof(StatisticsBatter) + 2;

    if (index >= 0 && index < count) {
        BatterStats_P1_P2[0][index].onFieldForAPitch = 1;
    } else if (index == -1) {
        PitcherStats_P1_P2[1][7].shutouts = 1;
    } else if (offset >= 0 && offset < 0xA0) { // the high byte of a u16 in scores or hits
#ifdef LITTLE_ENDIAN_CPU
        offset ^= 1;
#endif
        ((u8*)&StatsScreenScores)[offset] = 1;
    } else if (offset >= 0 && offset < (int)sizeof(StatsScreenScores)) {
        ((u8*)&StatsScreenScores)[offset] = 1;
    }
}
#endif

// .text:0x0007A154 size:0x9E0 mapped:0x806B91E8
void postPitchStatUpdating(int liveBallInd) {
    StatisticsPitcher* pitcherStats;
    BOOL leadChange = FALSE;
    s32 runs;
    int lead;
    s32 i;
    s32 k;
    int fieldingTeam;

    pitcherStats = getCurrentPitcherStats();
    if (g_Stats.replayInd != 0) {
        return;
    }

    for (i = 0; i < (int)ARRAY_COUNT(g_Fielders); i++) {
#ifdef __MWERKS__
        BatterStats_P1_P2[g_GameLogic.teamFielding][g_Fielders[i].rosterLocation].onFieldForAPitch = 1;
#else
        setOnFieldForAPitch(g_GameLogic.teamFielding, g_Fielders[i].rosterLocation);
#endif
    }
    for (i = 0; i < NUM_BASES; i++) {
        if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE && g_Runners[i].rosterID >= 0) {
            BatterStats_P1_P2[g_GameLogic.teamBatting][g_Runners[i].rosterID].onFieldForAPitch = 1;
        }
    }
    PitcherStats_P1_P2[g_GameLogic.teamFielding]
                      [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]]
                          .wasPitcher = 1;
    stats_logCurrentPitcherAndCatcher(0);

    if (pitcherStats->maxPitchSpeed < g_Pitcher.pitchSpeed) {
        pitcherStats->maxPitchSpeed = g_Pitcher.pitchSpeed;
    }

#if VERSION >= VERSION_JP // the demos tire the pitcher after a pickoff or steal too
    if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE)
#endif
    {
        if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE || g_Pitcher.nonCaptainStarPitchTriggeredType != 0) {
            getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, pitcherStaminaChangesAndPenalties[1]);
            if (PitcherStats_P1_P2[g_GameLogic.teamFielding]
                                  [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]]
                                      .starPitchesThrown < 0xFE) {
                PitcherStats_P1_P2[g_GameLogic.teamFielding]
                                  [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]]
                                      .starPitchesThrown++;
            } else {
                PitcherStats_P1_P2[g_GameLogic.teamFielding]
                                  [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]]
                                      .starPitchesThrown = 0xFF;
            }
        }
        if ((g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) &&
            g_RunningLogic.nOffensivePlayersAtStartOfPlay >= 4) {
            getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, pitcherStaminaChangesAndPenalties[2]);
        } else if (g_Scores.runsScoredThisPlay != 0) {
            getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, pitcherStaminaChangesAndPenalties[2] * g_Scores.runsScoredThisPlay);
        }
    }

    for (k = 1; k <= PLAYERS_PER_TEAM; k++) {
#ifndef __MWERKS__
        // BUG: the fielders of practice (20 to 23) read plateAppearanceLog here, where no result looks like NOT_IN_LINEUP
        if (g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][k][0] >= PLAYERS_PER_TEAM) {
            continue;
        }
#endif
        if (playerAppearances[g_GameLogic.teamFielding]
                        [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][k][0]]
                            .position == NOT_IN_LINEUP) {
            playerAppearances[g_GameLogic.teamFielding]
                        [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][k][0]]
                            .position = g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][k][1];
        }
    }

    lead = g_Scores.scores[g_GameLogic.battingTeamIsHome].total -
           g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
    runs = lead - (g_Scores.scores[g_GameLogic.battingTeamIsHome].byInning[g_Scores.Inning - 1] -
                   g_Scores.inningRunsAtStartOfPlay);
    if (lead >= 0 && runs <= 0) {
        leadChange = TRUE;
    }

    if (liveBallInd == 0) {
        if ((g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) &&
            g_RunningLogic.nOffensivePlayersAtStartOfPlay >= 4 && g_Runners[3].pitcherWhoLetRunnerOnBase >= 0) {
            int pitcher = g_Runners[3].pitcherWhoLetRunnerOnBase;

            fieldingTeam = g_GameLogic.teamFielding;
            SATURATING_INCREMENT_U16(PitcherStats_P1_P2[fieldingTeam][pitcher].runsAllowed);
            if (g_Runners[3].runnerDidntReachOnError != 0) {
                SATURATING_INCREMENT_U16(PitcherStats_P1_P2[fieldingTeam][pitcher].earnedRunsAllowed);
            }
            if (leadChange) {
                runs++;
                if (runs >= 0) {
                    pitchingInfo_A_H[fieldingTeam][pitcher].holdEligible = 0;
                }
            }
        }
    } else {
        int scored[NUM_BASES];
        int remaining = g_Scores.runsWaitingToBeAddedToScore;
        int outs;

        for (i = 0; i < NUM_BASES; i++) {
            scored[i] = 0;
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY ||
                g_Runners[i].scoredOnDeadBall != 0) {
                if (remaining <= 0) {
                    scored[i] = 1;
                } else {
                    remaining--;
                }
            }
        }
        outs = g_BallsStrikesOuts.storedOuts;
        if (outs == 2) {
            BOOL forced = FALSE;
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                forced = TRUE;
            } else {
                for (i = 0; i < NUM_BASES; i++) {
                    if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
                        forced = TRUE;
                    }
                }
            }
            if (forced) {
                for (i = 0; i < NUM_BASES; i++) {
                    scored[i] = 0;
                }
            }
        }
        if (outs == 1) {
            int outsLeft = 2;
            for (i = 0; i < NUM_BASES; i++) {
                if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
                    outsLeft--;
                }
            }
            if (outsLeft <= 0) {
                for (i = 0; i < NUM_BASES; i++) {
                    scored[i] = 0;
                }
            }
        }
        fieldingTeam = g_GameLogic.teamFielding;
        for (i = 3; i >= 0; i--) {
            if (scored[i] != 0 && g_Runners[i].pitcherWhoLetRunnerOnBase >= 0) {
                SATURATING_INCREMENT_U16(PitcherStats_P1_P2[fieldingTeam][g_Runners[i].pitcherWhoLetRunnerOnBase].runsAllowed);
                if (g_Runners[i].runnerDidntReachOnError != 0) {
                    if (g_FieldingLogic.processErrorCode == FIELDING_ERROR_CONFIRMED) {
                        if (i == 3 && g_FieldingLogic.errorTypeCd == FIELDING_ERROR_TYPE_DROPPED_FLY && g_Ball.landingSpotZoneAwayFromHome == BALL_ZONE_OF_DEEP) {
                            SATURATING_INCREMENT_U16(PitcherStats_P1_P2[fieldingTeam][g_Runners[i].pitcherWhoLetRunnerOnBase].earnedRunsAllowed);
                        }
                    } else {
                        SATURATING_INCREMENT_U16(PitcherStats_P1_P2[fieldingTeam][g_Runners[i].pitcherWhoLetRunnerOnBase].earnedRunsAllowed);
                    }
                }
                if (leadChange) {
                    runs++;
                    if (runs >= 0) {
                        pitchingInfo_A_H[fieldingTeam][g_Runners[i].pitcherWhoLetRunnerOnBase].holdEligible = 0;
                    }
                }
            }
        }
    }

    {
        int team = g_GameLogic.fieldingTeamIsHome;
        if (storedInningInfo.pitching[team].lastPitcher != g_GameLogic.battingOrderAndPositionMapping[team][0][0]) {
            storedInningInfo.pitching[team].lastPitcher = g_GameLogic.battingOrderAndPositionMapping[team][0][0];
            storedInningInfo.pitching[team].nABs = 0;
            storedInningInfo.inningPitchesCompleted = 0;
        }
    }

    {
        int digit = g_BallsStrikesOuts.balls + g_BallsStrikesOuts.strikes * 16;
        for (i = 0; i < (int)ARRAY_COUNT(storedInningInfo.strikeBallDigits); i++) {
            if (storedInningInfo.strikeBallDigits[i] == 0) {
                if (i <= 0 || storedInningInfo.strikeBallDigits[i - 1] != digit) {
                    storedInningInfo.strikeBallDigits[i] = digit;
                }
                break;
            }
        }
    }
    SATURATING_INCREMENT(storedInningInfo.inningPitchesCompleted);
    runScored();
    if (g_d_GameSettings.exhibitionMatchInd == 0) {
        challenge_postPitchStarMissionTracking();
    }
}

// .text:0x00079EF4 size:0x260 mapped:0x806B8F88
void updatePitcherStatsOnScoreChange(void) {
    int lead = g_Scores.scores[g_GameLogic.battingTeamIsHome].total - g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
    int battingTeam = g_GameLogic.battingTeamIsHome;
    int fieldingTeam = g_GameLogic.fieldingTeamIsHome;
    s32 i;
    int leadAfterRun;
    u8* leadState;

    if (lead > 0 && lead <= g_Scores.runsWaitingToBeAddedToScore) {
        g_Scores.lastLeadChangeInning = g_Scores.Inning;
    }
    if (lead >= 0) {
        g_Scores.lossPitcherCandidate[battingTeam] = -1;
    }
    if (lead <= g_Scores.runsWaitingToBeAddedToScore && lead > 0) {
        if (g_Scores.runsWaitingToBeAddedToScore == 1) {
            for (i = 0; i < NUM_BASES; i++) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                    g_Scores.lossPitcherCandidate[fieldingTeam] = g_Runners[i].pitcherWhoLetRunnerOnBase;
                    break;
                }
            }
        } else {
            leadAfterRun = g_Scores.runsWaitingToBeAddedToScore;
            for (i = 3; i >= 0; i--) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                    if (lead == leadAfterRun) {
                        g_Scores.lossPitcherCandidate[fieldingTeam] = g_Runners[i].pitcherWhoLetRunnerOnBase;
                        break;
                    }
                    leadAfterRun--;
                }
            }
        }
    }
    if (lead >= 0) {
        g_Scores.winPitcherCandidate[fieldingTeam] = -1;
        leadState = &g_Scores.starterLeadState[fieldingTeam];
        if (*leadState == STARTER_LEAD_STATE_STARTER) {
            // BUG: the team that lost the lead is fieldingTeam, but this counts the batting team's pitchers.
            if (g_Scores.pitchersUsed[battingTeam] == 1) {
                *leadState = STARTER_LEAD_STATE_NONE;
            } else {
                *leadState = STARTER_LEAD_STATE_RELIEVER;
            }
        }
    }
    if (lead <= g_Scores.runsWaitingToBeAddedToScore && lead > 0) {
        g_Scores.winPitcherCandidate[battingTeam] = g_Scores.lastPitcher[battingTeam];
        g_Scores.pitchersUsedWhenLeadTaken[battingTeam] = g_Scores.pitchersUsed[battingTeam];
        if (g_Scores.starterLeadState[battingTeam] == STARTER_LEAD_STATE_NONE) {
            if (g_Scores.pitchersUsed[battingTeam] == 1) {
                g_Scores.starterLeadState[battingTeam] = STARTER_LEAD_STATE_STARTER;
            } else {
                g_Scores.starterLeadState[battingTeam] = STARTER_LEAD_STATE_RELIEVER;
            }
        } else if (g_Scores.starterLeadState[battingTeam] == STARTER_LEAD_STATE_STARTER) {
            if (g_Scores.pitchersUsed[battingTeam] > 1) {
                g_Scores.starterLeadState[battingTeam] = STARTER_LEAD_STATE_RELIEVER;
            }
        }
    }
    if (lead >= 0) {
        pitchingInfo_A_H[g_GameLogic.teamFielding][g_GameLogic.battingOrderAndPositionMapping[fieldingTeam][0][0]]
            .holdEligible = 0;
    }
}

// .text:0x00079DD4 size:0x120 mapped:0x806B8E68
void checkSaveSituation(void) {
    int pitcher;
    int battingTeam = g_GameLogic.battingTeamIsHome;
    int lead = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total - g_Scores.scores[battingTeam].total;
    int fieldingTeam = g_GameLogic.fieldingTeamIsHome;

    g_Scores.savePitcherCandidate[fieldingTeam] = -1;
    if (lead <= 0) {
        return;
    }
    if (!(g_Scores.Inning + 2 < g_Scores.inningLimit ||
          (g_Scores.Inning + 2 == g_Scores.inningLimit && g_BallsStrikesOuts.outs == 0))) {
        if (lead > 3 || !(g_Scores.Inning < g_Scores.inningLimit || (g_Scores.Inning >= g_Scores.inningLimit && g_BallsStrikesOuts.outs == 0))) {
            int onBase = 0;
            s32 i;
            for (i = 1; i < NUM_BASES; i++) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    onBase++;
                }
            }
            if (lead > onBase + 2) {
                return;
            }
        }
    }
    pitcher = g_GameLogic.battingOrderAndPositionMapping[fieldingTeam][0][0];
    g_Scores.savePitcherCandidate[fieldingTeam] = pitcher;
    pitchingInfo_A_H[g_GameLogic.teamFielding][pitcher].holdEligible = 1;
}

// .text:0x00079ACC size:0x308 mapped:0x806B8B60
void midPlay_trackStats(void) {
    s32 i;
    u8* stat;

    if (storedInningInfo.batterResultBase == -1) {
        setInitialTotalBasesOnHit();
    } else if (storedInningInfo.batterResultBase >= 1) {
        adjustTotalBasesOnHit();
    }

    if (storedInningInfo.batterResultBase == 1 && storedInningInfo.runnersTargetedWhileBatterForceable == 0 &&
        g_BallsStrikesOuts.howRunnerReachedBase == REACHED_BASE_TBD) {
        if (g_FieldingLogic.processErrorCode == FIELDING_ERROR_NONE || g_Ball.lineDriveThroughPitcherInd != 0 ||
            g_FieldingLogic.const_neg1 >= 0) {
            g_BallsStrikesOuts.howRunnerReachedBase = REACHED_BASE_ON_HIT;
        }
    }

    if (g_Ball.buntInd != 0) {
        runnerResultCd_bunt();
    } else if (g_BallsStrikesOuts.storedOuts != 2 && g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
        if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_NONE) {
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.processErrorCode == FIELDING_ERROR_PENDING_DROPPED_FLY) {
                if (g_Ball.landingSpotZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
                    storedInningInfo.playResultCode = PLAY_RESULT_CODE_OUTFIELD_CATCH_FOR_OUT;
                }
            }
        } else if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_OUTFIELD_CATCH_FOR_OUT) {
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                for (i = 1; i < NUM_BASES; i++) {
                    if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                        storedInningInfo.playResultCode = PLAY_RESULT_CODE_SAC_FLY_SCORED;
                    }
                }
            }
        }
    }

    trackForceOutsThisPlay();
    update_runnersBeingTargetedWhileBatterCanBeForcedOut();
    monitorForErrors();

    if ((g_Batter.captainStarSwingActivated != CAPTAIN_STAR_TYPE_NONE || g_Batter.nonCaptainStarSwingActivated != REGULAR_STAR_SWING_NONE ||
         g_Batter.moonShotInd != 0) &&
        g_Ball.framesSinceHit == 1) {
        if (BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID].StarHitsActivated < 0xFE) {
            BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID].StarHitsActivated++;
        } else {
            BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID].StarHitsActivated = 0xFF;
        }
    }
}

// .text:0x00079A00 size:0xCC mapped:0x806B8A94
void trackForceOutsThisPlay(void) {
    if (storedInningInfo.nRunnersForcedOut == -1) {
        return;
    }
    if (storedInningInfo.nRunnersForcedOut == 0) {
        if (g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0] >= 0) {
            if (g_Runners[g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[0]].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
                storedInningInfo.nRunnersForcedOut = 1;
            } else {
                storedInningInfo.nRunnersForcedOut = -1;
            }
        }
    }
    if (storedInningInfo.nRunnersForcedOut == 1) {
        if (g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1] >= 0) {
            s16 cd = g_Runners[g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[1]].forceOutCd;
            if (cd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
                storedInningInfo.nRunnersForcedOut = 2;
            } else if (cd == -1) {
                storedInningInfo.nRunnersForcedOut = 3;
            } else {
                storedInningInfo.nRunnersForcedOut = -1;
            }
        }
    }
}

// .text:0x0007976C size:0x294 mapped:0x806B8800
void setInitialTotalBasesOnHit(void) {
    // Kept goto: skipping the second loop by testing base adds a compare.
    int runnerForced = 0;
    int base = -1;
    s32 i;

    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
        storedInningInfo.batterResultBase = 0;
        return;
    }
    if (g_Ball.ballInitialHitDoneInd != 0 && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR &&
        g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.infieldFlyIndicator == 2) {
            base = 0;
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN ||
                   g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
            base = 1;
        } else {
            for (i = 0; i < NUM_BASES; i++) {
                if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_FORCED_TO_ADVANCE) {
                    runnerForced = 1;
                }
                if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
                    runnerForced = 2;
                }
            }
            if (runnerForced == 2) {
                base = 0;
            } else if (runnerForced == 0) {
                if (storedInningInfo.baserunnerTrackingState == BASERUNNER_TRACKING_COMPLETE &&
                    g_Runners[0].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    base = 1;
                }
                if (g_Ball.fielderWithBallIndexStored2 >= 0 && g_Ball.fielderWithBallIndexStored2 <= FIELDING_POSITION_SHORTSTOP &&
                    g_Ball.ballZoneWhenCaught <= BALL_ZONE_IF_DIRT && base == 1) {
                    for (i = 1; i < NUM_BASES; i++) {
                        if (g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                            base = 0;
                            goto end;
                        }
                    }
                    for (i = 1; i < NUM_BASES; i++) {
                        if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE &&
                            g_Runners[i].baseStandingOn < 0 &&
                            g_Runners[i].runnerStatus != RUNNER_STATUS_SCORED_DURING_PLAY &&
                            g_Runners[i].currentBase <= g_Runners[i].startingBase_baseAchieved) {
                            break;
                        }
                    }
                    if (i < NUM_BASES) {
                        base = -1;
                    }
                }
            }
        }
    }
end: // goto: leaves the second loop; an inline helper for the first loop does not match
    storedInningInfo.batterResultBase = base;
}

#define FIELDER_STATS(f) BatterStats_P1_P2[g_GameLogic.teamFielding][g_Fielders[f].rosterLocation]
#define FIELDING_ORDER(i) g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][i]
#define FIELDING_POSITIONS(i) BatterStats_P1_P2[team][FIELDING_ORDER(i)[0]].currentPosition

// .text:0x000795A8 size:0x1C4 mapped:0x806B863C
void adjustTotalBasesOnHit(void) {
    int base;

    if (storedInningInfo.tentativeBatterBase > 0) {
        return;
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        storedInningInfo.batterResultBase = BASE_HOME_SCORING;
        storedInningInfo.tentativeBatterBase = BASE_HOME_SCORING;
        return;
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
        storedInningInfo.batterResultBase = BASE_SECOND;
        storedInningInfo.tentativeBatterBase = BASE_SECOND;
        return;
    }
    if (g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
        storedInningInfo.batterResultBase = BASE_HOME_SCORING;
        storedInningInfo.tentativeBatterBase = BASE_HOME_SCORING;
        return;
    }
    if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.ballState != BALL_STATE_HIT) {
        if (g_Runners[RUNNER_SLOT_BATTER].currentBase == BASE_HOME) {
            base = BASE_FIRST;
        } else if (g_Runners[RUNNER_SLOT_BATTER].percentTowardsNextBase < 0.3f) {
            if (g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY &&
                0.0f == g_Runners[RUNNER_SLOT_BATTER].percentTowardsNextBase) {
                base = g_Runners[RUNNER_SLOT_BATTER].currentBase - 1;
            } else {
                base = g_Runners[RUNNER_SLOT_BATTER].currentBase;
            }
        } else {
            base = g_Runners[RUNNER_SLOT_BATTER].nextBase;
        }
        storedInningInfo.tentativeBatterBase = -base;
    }
    if (g_Runners[RUNNER_SLOT_BATTER].currentBase == -storedInningInfo.tentativeBatterBase && storedInningInfo.tentativeBatterBase != 0) {
        storedInningInfo.tentativeBatterBase *= -1;
        if ((s8)g_Runners[RUNNER_SLOT_BATTER].baseOfFailedBodyCheck == storedInningInfo.tentativeBatterBase) {
#if VERSION >= VERSION_JP // the demos turn the result into "at most first base"
            storedInningInfo.tentativeBatterBase--;
#else
            storedInningInfo.tentativeBatterBase = -1;
#endif
        }
        storedInningInfo.batterResultBase = storedInningInfo.tentativeBatterBase;
        return;
    }
#if VERSION >= VERSION_US
    if (g_Runners[RUNNER_SLOT_BATTER].currentBase - 1 == -storedInningInfo.tentativeBatterBase &&
        storedInningInfo.tentativeBatterBase != 0 &&
        (s8)g_Runners[RUNNER_SLOT_BATTER].baseOfFailedBodyCheck == (1 - storedInningInfo.tentativeBatterBase) % NUM_BASES) {
        storedInningInfo.tentativeBatterBase *= -1;
        storedInningInfo.batterResultBase = storedInningInfo.tentativeBatterBase;
        return;
    }
#endif
    if (g_Runners[RUNNER_SLOT_BATTER].currentBase != BASE_HOME) {
        storedInningInfo.batterResultBase = g_Runners[RUNNER_SLOT_BATTER].currentBase;
    }
}

// .text:0x00079414 size:0x194 mapped:0x806B84A8
void runnerResultCd_bunt(void) {
#if VERSION >= VERSION_JP // the demos only look at the batter, not at force outs or advances
    int advanced;
    int nForced;
#endif
    int i;
    InMemRunnerType* runner;

    if (g_Ball.foulBuntStrikeoutInd) {
        storedInningInfo.playResultCode = PLAY_RESULT_CODE_FOUL_BUNT_TWO_STRIKES;
        return;
    }
    if (g_BallsStrikesOuts.storedOuts >= OUTS_PER_HALF_INNING - 1) {
        return;
    }
    if (g_RunningLogic.nOffensivePlayersAtStartOfPlay <= 1) {
        return;
    }
    if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_NONE &&
#if VERSION >= VERSION_US
        (g_Ball.ballState == BALL_STATE_HELD || g_Ball.ballState == BALL_STATE_THROWN ||
#else
        (g_Ball.ballState == BALL_STATE_THROWN ||
#endif
         g_FieldingLogic.ballHolderTargetBase >= 0 || g_FieldingLogic.runnerBeingTargettedForOut >= 0)) {
        storedInningInfo.playResultCode = PLAY_RESULT_CODE_PLAY_ONGOING;
    }
    if (storedInningInfo.playResultCode != PLAY_RESULT_CODE_PLAY_ONGOING &&
        storedInningInfo.playResultCode != PLAY_RESULT_CODE_0F) {
        return;
    }

#if VERSION >= VERSION_JP // the demos never look at force outs or at who advanced, only at the batter
    advanced = 0;
    nForced = 0;
    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        if (g_Runners[i].forceOutCd != FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
            nForced++;
        }
    }
    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        runner = &g_Runners[i];
        if (runner->currentBase > runner->startingBase_baseAchieved ||
            runner->runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
#if VERSION >= VERSION_US
            if (runner->currentBase == BASE_HOME_SCORING && runner->startingBase_baseAchieved == BASE_THIRD &&
                runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                storedInningInfo.playResultCode = PLAY_RESULT_CODE_FIELDERS_CHOICE;
                break;
            }
#endif
            if (runner->forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
                advanced++;
            }
        } else if (runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.playResultCode = PLAY_RESULT_CODE_FIELDERS_CHOICE;
            break;
        }
    }
    if (advanced != 0 && nForced == 0) {
        storedInningInfo.playResultCode = PLAY_RESULT_CODE_ALL_RUNNERS_SAFE;
    }
#else
    for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
        runner = &g_Runners[i];
        if (runner->currentBase <= runner->startingBase_baseAchieved &&
            runner->runnerStatus != RUNNER_STATUS_SCORED_DURING_PLAY &&
            runner->runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.playResultCode = PLAY_RESULT_CODE_FIELDERS_CHOICE;
            break;
        }
    }
    if (g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY &&
        g_Runners[RUNNER_SLOT_BATTER].fractionalBasesRan < 1.0f) {
        storedInningInfo.playResultCode = PLAY_RESULT_CODE_ALL_RUNNERS_SAFE;
    }
#endif
}

// .text:0x00079338 size:0xDC mapped:0x806B83CC
void checkSacFlyPlayResult(void) {
    int i;

    if (g_BallsStrikesOuts.storedOuts == OUTS_PER_HALF_INNING - 1) {
        return;
    }
    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        return;
    }
    if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_NONE) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.processErrorCode == FIELDING_ERROR_PENDING_DROPPED_FLY) {
            if (g_Ball.landingSpotZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
                storedInningInfo.playResultCode = PLAY_RESULT_CODE_OUTFIELD_CATCH_FOR_OUT;
            }
        }
    } else if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_OUTFIELD_CATCH_FOR_OUT &&
               g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
        for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                storedInningInfo.playResultCode = PLAY_RESULT_CODE_SAC_FLY_SCORED;
            }
        }
    }
}

// .text:0x00079040 size:0x2F8 mapped:0x806B80D4
void initialize_runnersBeingTargetedWhileBatterCanBeForcedOut(void) {
    int throwStrat;
    int runStrat;
    int frames;
    s16 base;

    if (storedInningInfo.runnersTargetedWhileBatterForceable != RUNNERS_TARGETED_UNINITIALIZED) {
        return;
    }
    if (g_Ball.fielderWBallIndex > FIELDING_POSITION_SHORTSTOP) {
        storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
    } else if (g_Runners[RUNNER_SLOT_BATTER].runnerStatus != RUNNER_STATUS_ON_FIELD || g_Runners[RUNNER_SLOT_BATTER].currentBase != BASE_HOME) {
        storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
    } else if (g_FieldingLogic.locationThrownTo == COVER_LOCATION_FIRST) {
        storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
    } else {
        frames = howManyFramesTheRunnerIsOutOfReach(RUNNER_SLOT_BATTER, TRUE, &throwStrat, &runStrat) + 10;
        if (g_Fielders[g_Ball.fielderWBallIndex].always0_ != 0) {
            frames += 20;
        }
        if (frames >= 0) {
            storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
            return;
        }
        base = g_FieldingLogic.locationThrownTo;
        storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NOT_THROWN_TO_BASE;
        if (base == COVER_LOCATION_HOME) {
            if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 3;
            }
            if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY &&
                g_Runners[RUNNER_SLOT_FROM_THIRD].timeStandingOnBase < 60) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 3;
            }
            if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[RUNNER_SLOT_FROM_SECOND].currentBase == BASE_THIRD &&
                storedInningInfo.runnersTargetedWhileBatterForceable == 3) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 23;
            }
        } else if (base == COVER_LOCATION_THIRD) {
            if (g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[RUNNER_SLOT_FROM_FIRST].currentBase == BASE_SECOND) {
                if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                    g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    storedInningInfo.runnersTargetedWhileBatterForceable = 123;
                } else if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    storedInningInfo.runnersTargetedWhileBatterForceable = 13;
                } else if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                    storedInningInfo.runnersTargetedWhileBatterForceable = 12;
                } else {
                    storedInningInfo.runnersTargetedWhileBatterForceable = 1;
                }
            } else if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                       g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 23;
            } else if (g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 3;
            } else if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 2;
            }
        } else if (base == COVER_LOCATION_SECOND) {
            if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 12;
            } else if (g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 2;
            } else if (g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus == RUNNER_STATUS_ON_FIELD) {
                storedInningInfo.runnersTargetedWhileBatterForceable = 1;
            }
        }
        if (storedInningInfo.runnersTargetedWhileBatterForceable == RUNNERS_TARGETED_NOT_THROWN_TO_BASE) {
            g_FieldingLogic.lastThrowingFielder = g_Ball.fielderWBallIndex;
        }
    }
}

// .text:0x00078AC4 size:0x57C mapped:0x806B7B58
void update_runnersBeingTargetedWhileBatterCanBeForcedOut(void) {
    int targeted = storedInningInfo.runnersTargetedWhileBatterForceable;
    BOOL batterSafeUnforced = FALSE;
    int i;
    u8 status;
    u8 runner2Status;
    u8 runner3Status;

    if (storedInningInfo.baserunnerTrackingState == BASERUNNER_TRACKING_NOT_STARTED && g_Ball.ballState == BALL_STATE_HELD) {
        storedInningInfo.baserunnerTrackingState = BASERUNNER_TRACKING_COMPLETE;
        if ((g_Runners[RUNNER_SLOT_BATTER].forceOutCd != FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE ||
             g_Runners[RUNNER_SLOT_BATTER].runnerStatus != RUNNER_STATUS_ON_FIELD) &&
            g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_CAUGHT && g_Ball.ballZoneAwayFromHome < BALL_ZONE_OF_SHALLOW &&
            estimatedThrowFramesBetweenTwoPoints(g_Ball.ballPosition.x, g_Ball.ballPosition.z,
                                                 base_MoundCoordinates[COVER_LOCATION_FIRST].x, base_MoundCoordinates[COVER_LOCATION_FIRST].z) + 75 <
                g_Runners[RUNNER_SLOT_BATTER].framesToNextBase) {
            storedInningInfo.baserunnerTrackingState = BASERUNNER_TRACKING_WAITING;
        }
    } else if (storedInningInfo.baserunnerTrackingState == BASERUNNER_TRACKING_NOT_STARTED && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR &&
               g_Ball.ballState != BALL_STATE_HELD && g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_ON_FIELD &&
               g_Runners[RUNNER_SLOT_BATTER].currentBase >= 1) {
        storedInningInfo.baserunnerTrackingState = BASERUNNER_TRACKING_COMPLETE;
    }

    if (storedInningInfo.baserunnerTrackingState == BASERUNNER_TRACKING_WAITING) {
        for (i = 1; i < RUNNER_SLOT_COUNT; i++) {
            if (g_Runners[i].baseStandingOn >= 0 ||
                g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                storedInningInfo.runnerForcedCd[i - 1] = RUNNER_FORCE_CODE_REACHED_NEXT_BASE;
            }
        }
        for (i = 0; i < 3; i++) {
            if (storedInningInfo.runnerForcedCd[i] == RUNNER_FORCE_CODE_FORCED_TO_ADVANCE) {
                break;
            }
        }
        if (i >= 3) {
            storedInningInfo.baserunnerTrackingState = BASERUNNER_TRACKING_COMPLETE;
        }
    }

    if (g_Runners[RUNNER_SLOT_BATTER].forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE &&
        g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_ON_FIELD) {
        batterSafeUnforced = TRUE;
    }

    if (targeted == RUNNERS_TARGETED_NOT_THROWN_TO_BASE) {
        if (batterSafeUnforced) {
            g_FieldingLogic.processErrorCode = FIELDING_ERROR_CONFIRMED;
            storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
            g_Runners[RUNNER_SLOT_BATTER].runnerDidntReachOnError = 0;
            g_FieldingLogic.errorTypeCd = FIELDING_ERROR_TYPE_FAILED_RUNDOWN;
        }
        for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY &&
                g_Runners[i].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
                storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
                break;
            }
        }
        return;
    }
    if (g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY && g_Runners[RUNNER_SLOT_BATTER].currentBase == BASE_HOME) {
        storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
    } else if ((u32)(targeted + 1) <= 1 || targeted == 4) {
        if (targeted == RUNNERS_TARGETED_UNINITIALIZED && g_Runners[RUNNER_SLOT_BATTER].currentBase >= 1 &&
            (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED || g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED)) {
            storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
        }
        if (storedInningInfo.runnersTargetedWhileBatterForceable == 4 && g_BallsStrikesOuts.howRunnerReachedBase == REACHED_BASE_TBD &&
            g_Runners[RUNNER_SLOT_BATTER].forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
            g_BallsStrikesOuts.howRunnerReachedBase = REACHED_BASE_FIELDERS_CHOICE_ERROR;
        }
    } else if (targeted >= 100) {
        if ((status = g_Runners[RUNNER_SLOT_FROM_FIRST].runnerStatus) == RUNNER_STATUS_OUT_DURING_PLAY ||
            (runner2Status = g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus) == RUNNER_STATUS_OUT_DURING_PLAY ||
            (runner3Status = g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus) == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
        } else if (g_Runners[RUNNER_SLOT_FROM_FIRST].baseStandingOn >= 0 && status != RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = 23;
        } else if (g_Runners[RUNNER_SLOT_FROM_SECOND].baseStandingOn >= 0 && runner2Status != RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = 13;
        } else if (g_Runners[RUNNER_SLOT_FROM_THIRD].baseStandingOn >= 0 && runner3Status != RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = 12;
        }
    } else if (targeted >= 10) {
        if (g_Runners[targeted / 10].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY ||
            g_Runners[targeted % 10].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
        } else if (g_Runners[targeted / 10].baseStandingOn >= 0 &&
                   g_Runners[targeted / 10].runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = targeted % 10;
        } else if (g_Runners[targeted % 10].baseStandingOn >= 0 &&
                   g_Runners[targeted % 10].runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = targeted / 10;
        }
    } else {
        status = g_Runners[targeted].runnerStatus;
        if (status == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.runnersTargetedWhileBatterForceable = RUNNERS_TARGETED_NONE;
        }
        if (((g_Runners[targeted].baseStandingOn >= 0 && status == RUNNER_STATUS_ON_FIELD) ||
             status == RUNNER_STATUS_SCORED_DURING_PLAY) &&
            batterSafeUnforced) {
            storedInningInfo.runnersTargetedWhileBatterForceable = 4;
        }
    }
}

// .text:0x00078730 size:0x394 mapped:0x806B77C4
void monitorForErrors(void) {
    int target;
    int idx;
    u8 error;
    s16 contact;

    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
        if (g_FieldingLogic.pickoffTargetStatus != PICKOFF_TARGET_STATUS_ONGOING) {
            return;
        }
        if (g_FieldingLogic.runnerTargetedOnThrowDuringSteal < 0 && g_Ball.framesSinceHit > 160) {
            g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_NONE;
            return;
        }
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF &&
            g_FieldingLogic.runnerTargetedOnThrowDuringSteal >= 0) {
            target = g_FieldingLogic.runnerTargetedOnThrowDuringSteal;
            if (target <= 3) {
                if (g_Ball.looseThrowState == LOOSE_THROW_STATE_PASSED_TARGET) {
                    g_FieldingLogic.runnerTargetedOnThrowDuringSteal += 4;
                }
            } else if (target <= 7) {
                idx = target - 4;
                if (g_Runners[idx].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                    g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_PICKED_OFF_RUNNER_ADVANCED;
                    return;
                }
                if (g_Runners[idx].baseStandingOn >= idx + 1) {
                    g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_PICKED_OFF_RUNNER_ADVANCED;
                    return;
                }
            }
        }
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_STEAL) {
            return;
        }
        if (g_FieldingLogic.runnerTargetedOnThrowDuringSteal < 0) {
            return;
        }
        target = g_FieldingLogic.runnerTargetedOnThrowDuringSteal;
        if (target <= 3) {
            if (target == 3) {
                g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_NONE;
                return;
            }
            if (g_Ball.looseThrowState != LOOSE_THROW_STATE_PASSED_TARGET) {
                return;
            }
            g_FieldingLogic.runnerTargetedOnThrowDuringSteal += 4;
            return;
        }
        if (target > 7) {
            return;
        }
        idx = target - 4;
        if (g_Runners[idx].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_STEALING_RUNNER_ADVANCED;
            return;
        }
        if (g_Runners[idx].baseStandingOn >= idx + 2) {
            g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_STEALING_RUNNER_ADVANCED;
            return;
        }
        return;
    }

    error = g_FieldingLogic.processErrorCode;
    if (error == FIELDING_ERROR_CONFIRMED && g_Runners[RUNNER_SLOT_BATTER].currentBase >= 1) {
        g_BallsStrikesOuts.howRunnerReachedBase = REACHED_BASE_ON_ERROR;
        return;
    }
    if ((error == FIELDING_ERROR_PENDING_DROPPED_FLY || error == FIELDING_ERROR_PENDING_GROUNDBALL) &&
        g_Ball.lineDriveThroughPitcherInd == 0 && (s8)g_FieldingLogic.const_neg1 < 0 &&
        g_FieldingLogic.always0_suppressErrorInd == 0 && (contact = g_Ball.AtBat_ContactResult) != BALL_RESULT_TYPE_IN_AIR &&
        g_Ball.deadBallReason == DEAD_BALL_REASON_NONE) {
        if ((g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[RUNNER_SLOT_BATTER].fractionalBasesRan >= 1.0f) ||
            g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            if (error == FIELDING_ERROR_PENDING_DROPPED_FLY) {
                g_FieldingLogic.errorTypeCd = FIELDING_ERROR_TYPE_DROPPED_FLY;
            } else {
                g_FieldingLogic.errorTypeCd = FIELDING_ERROR_TYPE_GROUNDBALL;
            }
            g_FieldingLogic.processErrorCode = FIELDING_ERROR_CONFIRMED;
            g_Runners[RUNNER_SLOT_BATTER].runnerDidntReachOnError = 0;
        }
        if (g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY &&
            (g_Runners[RUNNER_SLOT_BATTER].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE || contact == BALL_RESULT_TYPE_CAUGHT)) {
            g_FieldingLogic.processErrorCode = FIELDING_ERROR_NONE;
        }
    }
    if (g_FieldingLogic.processErrorCode >= FIELDING_ERROR_PENDING_LATE_THROW_R0 && g_FieldingLogic.processErrorCode <= 7) {
        if ((g_Runners[g_FieldingLogic.processErrorCode - FIELDING_ERROR_PENDING_LATE_THROW_R0].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[g_FieldingLogic.processErrorCode - FIELDING_ERROR_PENDING_LATE_THROW_R0].baseStandingOn >= 0 &&
             g_Runners[g_FieldingLogic.processErrorCode - FIELDING_ERROR_PENDING_LATE_THROW_R0].forceOutCd <= FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) ||
            g_Runners[g_FieldingLogic.processErrorCode - FIELDING_ERROR_PENDING_LATE_THROW_R0].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            g_FieldingLogic.processErrorCode = FIELDING_ERROR_CONFIRMED;
            g_Runners[RUNNER_SLOT_BATTER].runnerDidntReachOnError = 0;
            g_FieldingLogic.errorTypeCd = FIELDING_ERROR_TYPE_FAILED_RUNDOWN;
        }
        if (g_Runners[g_FieldingLogic.processErrorCode - FIELDING_ERROR_PENDING_LATE_THROW_R0].runnerStatus ==
            RUNNER_STATUS_OUT_DURING_PLAY) {
            g_FieldingLogic.processErrorCode = FIELDING_ERROR_NONE;
        }
    }
    if (g_FieldingLogic.processErrorCode != FIELDING_ERROR_CONFIRMED) {
        return;
    }
    if (g_BallsStrikesOuts.storedOuts != OUTS_PER_HALF_INNING - 1) {
        return;
    }
    g_Runners[RUNNER_SLOT_BATTER].runnerDidntReachOnError = 0;
    g_Runners[RUNNER_SLOT_FROM_FIRST].runnerDidntReachOnError = 0;
    g_Runners[RUNNER_SLOT_FROM_SECOND].runnerDidntReachOnError = 0;
    g_Runners[RUNNER_SLOT_FROM_THIRD].runnerDidntReachOnError = 0;
}

// .text:0x00078574 size:0x1BC mapped:0x806B7608
void checkForLateThrowError(int throwingFielder) {
    int late = FALSE;
    int runner;
    int frames;

    if (g_FieldingLogic.runnerTargetedOnThrowDuringSteal == -1) {
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF) {
            if (g_Runners[g_FieldingLogic.locationThrownTo].runnerStatus != RUNNER_STATUS_ON_FIELD) {
                g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_NONE;
                return;
            }
            g_FieldingLogic.runnerTargetedOnThrowDuringSteal = g_FieldingLogic.locationThrownTo;
        }
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL) {
            runner = (g_FieldingLogic.locationThrownTo + 3) & 3;
            if (g_Runners[runner].runnerStatus != RUNNER_STATUS_ON_FIELD) {
                g_FieldingLogic.pickoffTargetStatus = PICKOFF_TARGET_STATUS_NONE;
                return;
            }
            g_FieldingLogic.runnerTargetedOnThrowDuringSteal = runner;
        }
    }
    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE || g_Ball.numberOfThrowsDuringPlay > 1 ||
        g_FieldingLogic.locationThrownTo < 0 || g_FieldingLogic.locationThrownTo > COVER_LOCATION_THIRD) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
        return;
    }
    if ((s8)storedInningInfo.batterResultBase >= 1) {
        return;
    }
    if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
        return;
    }
    if (g_BallsStrikesOuts.outs > g_BallsStrikesOuts.storedOuts) {
        return;
    }
    runner = (g_FieldingLogic.locationThrownTo + 3) & 3;
    if (g_Runners[runner].runnerStatus != RUNNER_STATUS_ON_FIELD) {
        return;
    }
    frames = g_Ball.framesUntilThrowReachesDest + 15;
    if (g_Runners[runner].forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
        if (g_FieldingLogic.locationThrownTo != g_Runners[runner].baseRunningTowards) {
            return;
        }
        if (g_FieldingLogic.locationThrownTo == g_Runners[runner].currentBase) {
            return;
        }
        frames += 30;
    }
    if (frames < g_Runners[runner].framesToNextBase) {
        late = TRUE;
    }
    if (late) {
        g_FieldingLogic.lastThrowingFielder = throwingFielder;
        g_FieldingLogic.processErrorCode = runner + FIELDING_ERROR_PENDING_LATE_THROW_R0;
    }
}

// .text:0x00077914 size:0xC60 mapped:0x806B69A8
void postPlayTrackStats(void) {
    int pitcher = g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
    StatisticsPitcher* pitcherStats = &PitcherStats_P1_P2[g_GameLogic.teamFielding][pitcher];
    s16 result = AT_BAT_RESULT_NONE;
    int fielder = -1;
    int rbis = 0;
    u8 end;
    s8 base;
    int team;
    int i;
    int k;

    if (g_Stats.replayInd != 0) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && !g_Ball.foulBuntStrikeoutInd) {
        return;
    }

    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE &&
        g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_4) {
        steal_pickoff_incrementSteal_runsStats();
        StatsScreenScores.scores[g_GameLogic.teamBatting].byInning[g_Scores.Inning - 1] =
            g_Scores.scores[g_GameLogic.battingTeamIsHome].byInning[g_Scores.Inning - 1];
        StatsScreenScores.scores[g_GameLogic.teamBatting].total =
            g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
        StatsScreenScores.hits[g_GameLogic.teamBatting].byInning[g_Scores.Inning - 1] =
            g_Scores.hits[g_GameLogic.battingTeamIsHome].byInning[g_Scores.Inning - 1];
        StatsScreenScores.hits[g_GameLogic.teamBatting].total =
            g_Scores.hits[g_GameLogic.battingTeamIsHome].total;
        StatsScreenScores.stealsAgainst[g_GameLogic.teamBatting] =
            g_Scores.stealSuccesses[g_GameLogic.battingTeamIsHome];
        StatsScreenScores.stealsAgainst[g_GameLogic.teamFielding] =
            g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome];

        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL) {
            if (g_FieldingLogic.runnerTargetedOnThrowDuringSteal != 0) {
                if (FIELDER_STATS(FIELDING_POSITION_CATCHER).fielder_playsInvolvedIn < 0xFE) {
                    FIELDER_STATS(FIELDING_POSITION_CATCHER).fielder_playsInvolvedIn++;
                } else {
                    FIELDER_STATS(FIELDING_POSITION_CATCHER).fielder_playsInvolvedIn = 0xFF;
                }
            }
            if (g_FieldingLogic.pickoffTargetStatus == PICKOFF_TARGET_STATUS_STEALING_RUNNER_ADVANCED) {
                if (g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome] < 0xFE) {
                    g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome]++;
                } else {
                    g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome] = 0xFF;
                }
                if (FIELDER_STATS(FIELDING_POSITION_CATCHER).runnersAdvancedAgainst < 0xFE) {
                    FIELDER_STATS(FIELDING_POSITION_CATCHER).runnersAdvancedAgainst++;
                } else {
                    FIELDER_STATS(FIELDING_POSITION_CATCHER).runnersAdvancedAgainst = 0xFF;
                }
            }
        }
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF) {
            if (g_FieldingLogic.runnerTargetedOnThrowDuringSteal != 0) {
                if (FIELDER_STATS(FIELDING_POSITION_PITCHER).fielder_playsInvolvedIn < 0xFE) {
                    FIELDER_STATS(FIELDING_POSITION_PITCHER).fielder_playsInvolvedIn++;
                } else {
                    FIELDER_STATS(FIELDING_POSITION_PITCHER).fielder_playsInvolvedIn = 0xFF;
                }
            }
            if (g_FieldingLogic.pickoffTargetStatus == PICKOFF_TARGET_STATUS_STEALING_RUNNER_ADVANCED) {
                if (g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome] < 0xFE) {
                    g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome]++;
                } else {
                    g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome] = 0xFF;
                }
                if (FIELDER_STATS(FIELDING_POSITION_PITCHER).runnersAdvancedAgainst < 0xFE) {
                    FIELDER_STATS(FIELDING_POSITION_PITCHER).runnersAdvancedAgainst++;
                } else {
                    FIELDER_STATS(FIELDING_POSITION_PITCHER).runnersAdvancedAgainst = 0xFF;
                }
            }
        }
        if (g_Pitcher.strikeOutOrWalk != AT_BAT_END_STRIKEOUT && g_Pitcher.strikeOutOrWalk != AT_BAT_END_WALK) {
            if (g_BallsStrikesOuts.outs > g_BallsStrikesOuts.storedOuts) {
                if (pitcherStats->outsAsPitcher < 0xFF - g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts) {
                    pitcherStats->outsAsPitcher += g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
                } else {
                    pitcherStats->outsAsPitcher = 0xFF;
                }
                if (g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total >
                    g_Scores.scores[g_GameLogic.battingTeamIsHome].total) {
                    pitchingInfo_A_H[g_GameLogic.fieldingTeamIsHome][pitcher].outsWhileLeading +=
                        g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
                }
            }
            storedInningInfo.rbisWaitingToBeAddedToScore = 0;
            // The at-bat goes on, so skip recording its result.
            goto updatePositions;
        }
    }

    end = g_Pitcher.strikeOutOrWalk;
    if (end == AT_BAT_END_STRIKEOUT || storedInningInfo.playResultCode == PLAY_RESULT_CODE_FOUL_BUNT_TWO_STRIKES) {
        result = AT_BAT_RESULT_STRIKEOUT;
        if (storedInningInfo.consecutiveStrikeouts[g_GameLogic.fieldingTeamIsHome] < 0xFE) {
            storedInningInfo.consecutiveStrikeouts[g_GameLogic.fieldingTeamIsHome]++;
        } else {
            storedInningInfo.consecutiveStrikeouts[g_GameLogic.fieldingTeamIsHome] = 0xFF;
        }
    } else {
        storedInningInfo.consecutiveStrikeouts[g_GameLogic.fieldingTeamIsHome] = 0;
        if (end == AT_BAT_END_WALK) {
            result = AT_BAT_RESULT_WALK;
            if (storedInningInfo.consecutiveWalks < 0xFE) {
                storedInningInfo.consecutiveWalks++;
            } else {
                storedInningInfo.consecutiveWalks = 0xFF;
            }
            if (storedInningInfo.consecutiveWalksOrHBP < 0xFE) {
                storedInningInfo.consecutiveWalksOrHBP++;
            } else {
                storedInningInfo.consecutiveWalksOrHBP = 0xFF;
            }
        } else {
            storedInningInfo.consecutiveWalks = 0;
            if (end == AT_BAT_END_HIT_BY_PITCH) {
                result = AT_BAT_RESULT_HIT_BY_PITCH;
                if (storedInningInfo.consecutiveHBP < 0xFE) {
                    storedInningInfo.consecutiveHBP++;
                } else {
                    storedInningInfo.consecutiveHBP = 0xFF;
                }
                if (storedInningInfo.consecutiveWalksOrHBP < 0xFE) {
                    storedInningInfo.consecutiveWalksOrHBP++;
                } else {
                    storedInningInfo.consecutiveWalksOrHBP = 0xFF;
                }
            } else {
                storedInningInfo.consecutiveHBP = 0;
                storedInningInfo.consecutiveWalksOrHBP = 0;
                if (g_Ball.fielderWithBallIndexStored2 == FIELDING_POSITION_NONE) {
                    if (g_Ball.fielderWithBallIndexStored >= 0) {
                        g_Ball.fielderWithBallIndexStored2 = g_Ball.fielderWithBallIndexStored;
                    } else if (g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_SHALLOW) {
                        if (g_Ball.ballAngleFromHome < 0x340) {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_RIGHT_FIELD;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_RIGHT_FIELD;
                        } else if (g_Ball.ballAngleFromHome < 0x4C0) {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_CENTER_FIELD;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_CENTER_FIELD;
                        } else {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_LEFT_FIELD;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_LEFT_FIELD;
                        }
                    } else {
                        if (g_Ball.ballPosition.z < 8.0f) {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_CATCHER;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_CATCHER;
                        }
                        if (g_Ball.ballAngleFromHome < 0x300) {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_FIRST_BASE;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_FIRST_BASE;
                        } else if (g_Ball.ballAngleFromHome < 0x400) {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_SECOND_BASE;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_SECOND_BASE;
                        } else if (g_Ball.ballAngleFromHome < 0x500) {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_SHORTSTOP;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_SHORTSTOP;
                        } else {
                            g_Ball.fielderWithBallIndexStored = FIELDING_POSITION_THIRD_BASE;
                            g_Ball.fielderWithBallIndexStored2 = FIELDING_POSITION_THIRD_BASE;
                        }
                    }
                }
                if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_SAC_FLY_SCORED) {
                    result = AT_BAT_RESULT_SAC_FLY;
#if VERSION >= VERSION_JP // the demos also count it when the play result is still open
                } else if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_ALL_RUNNERS_SAFE) {
#else
                } else if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_ALL_RUNNERS_SAFE ||
                           storedInningInfo.playResultCode == PLAY_RESULT_CODE_PLAY_ONGOING) {
#endif
                    result = AT_BAT_RESULT_BUNT;
                } else if (g_FieldingLogic.processErrorCode == FIELDING_ERROR_CONFIRMED) {
                    fielder = g_FieldingLogic.lastThrowingFielder;
                    result = AT_BAT_RESULT_ERROR;
                } else if (storedInningInfo.runnersTargetedWhileBatterForceable ==
                               RUNNERS_TARGETED_NOT_THROWN_TO_BASE &&
                           g_Runners[RUNNER_SLOT_BATTER].forceOutCd != FORCE_OUT_TYPE_OUT_ON_FORCE) {
                    fielder = g_FieldingLogic.lastThrowingFielder;
                    result = AT_BAT_RESULT_ERROR;
                } else if (storedInningInfo.runnersTargetedWhileBatterForceable > 0) {
                    result = AT_BAT_RESULT_FIELDERS_CHOICE;
                } else if ((s8)storedInningInfo.batterResultBase >= 1) {
                    base = storedInningInfo.batterResultBase;
                    result = base + (AT_BAT_RESULT_SINGLE - 1);
                    if (base <= BASE_THIRD) {
                        fielder = g_Ball.fielderWithBallIndexStored2;
                    }
                    g_Scores.hits[g_GameLogic.battingTeamIsHome].byInning[g_Scores.Inning - 1]++;
                    g_Scores.hits[g_GameLogic.battingTeamIsHome].total++;
                    if (base >= BASE_HOME_SCORING && g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
                        if (storedInningInfo.consecutiveHits < 0xFE) {
                            storedInningInfo.consecutiveHits++;
                        } else {
                            storedInningInfo.consecutiveHits = 0xFF;
                        }
                    } else {
                        storedInningInfo.consecutiveHits = 0;
                    }
                } else if (storedInningInfo.nRunnersForcedOut >= 2) {
                    result = AT_BAT_RESULT_DOUBLE_PLAY;
                } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT ||
                           g_FieldingLogic.infieldFlyIndicator == 2) {
                    if (g_Ball.fieldedTerritory == FIELDED_TERRITORY_FOUL) {
                        result = AT_BAT_RESULT_CAUGHT_FOUL;
                    } else if (g_Ball.Hit_VerticalAngle > 160) {
                        result = AT_BAT_RESULT_CAUGHT;
                    } else {
                        result = AT_BAT_RESULT_CAUGHT_LINE_DRIVE;
                    }
                    fielder = g_Ball.fielderWithBallIndexStored2;
                } else {
                    result = AT_BAT_RESULT_OUT;
                    fielder = g_Ball.fielderWithBallIndexStored2;
                }
            }
        }
    }

    if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_NONE) {
        return;
    }
    if ((s8)storedInningInfo.batterResultBase >= 1) {
        if (storedInningInfo.consecutiveHits2 < 0xFE) {
            storedInningInfo.consecutiveHits2++;
        } else {
            storedInningInfo.consecutiveHits2 = 0xFF;
        }
    } else {
        storedInningInfo.consecutiveHits2 = 0;
        storedInningInfo.consecutiveHits = 0;
    }
    if (result != AT_BAT_RESULT_DOUBLE_PLAY && g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_UNUSED_4) {
        rbis = storedInningInfo.rbisWaitingToBeAddedToScore;
    }
    storedInningInfo.batterIDStored = g_Batter.rosterID;
    storedInningInfo.fielderWithBallIndexStored = g_Ball.fielderWithBallIndexStored2;
    storedInningInfo.rbisWaitingToBeAddedToScoreStored = rbis;
    storedInningInfo.storedOuts = g_BallsStrikesOuts.storedOuts;
    for (i = 4; i > 0; i--) {
        storedInningInfo.atBatResultHistory[i] = storedInningInfo.atBatResultHistory[i - 1];
    }
    storedInningInfo.atBatResultHistory[0] = result;
    if (result == AT_BAT_RESULT_STRIKEOUT || (u16)(result - AT_BAT_RESULT_OUT) <= 2 ||
        result == AT_BAT_RESULT_DOUBLE_PLAY || result == AT_BAT_RESULT_CAUGHT_FOUL) {
        storedInningInfo.consecutiveABsWithOuts[g_GameLogic.battingTeamIsHome]++;
    } else {
        storedInningInfo.consecutiveABsWithOuts[g_GameLogic.battingTeamIsHome] = 0;
    }
    SATURATING_INCREMENT(storedInningInfo.pitching[g_GameLogic.fieldingTeamIsHome].nABs);
    updateStatsBasedOnABResult(g_Batter.rosterID, result, fielder, rbis);
    g_Stats.prevAtBatResult = result;
    if (g_RunningLogic.runnersInScoringPosition != 0) {
        storedInningInfo.lastAtBatHadRunnerInScoringPosition[g_GameLogic.battingTeamIsHome]
                            [g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome]] = 1;
    } else {
        storedInningInfo.lastAtBatHadRunnerInScoringPosition[g_GameLogic.battingTeamIsHome]
                            [g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome]] = 0;
    }

updatePositions: // goto: skips the at-bat result; a wrapping if does not match
    team = g_GameLogic.teamFielding;
    for (i = 0; i <= 9; i++) {
        for (k = 0; k < 8; k++) {
            if (FIELDING_POSITIONS(i)[k] != 0) {
                break;
            }
        }
        if (k < 8) {
            continue;
        }
        if (i == 0) {
            FIELDING_POSITIONS(i)[0] = 1;
            continue;
        }
        switch (FIELDING_ORDER(i)[1]) {
            case FIELDING_POSITION_PITCHER:
                FIELDING_POSITIONS(i)[0] = 1;
                break;
            case FIELDING_POSITION_CATCHER:
                FIELDING_POSITIONS(i)[1] = 1;
                break;
            case FIELDING_POSITION_FIRST_BASE:
                FIELDING_POSITIONS(i)[2] = 1;
                break;
            case FIELDING_POSITION_SECOND_BASE:
                FIELDING_POSITIONS(i)[3] = 1;
                break;
            case FIELDING_POSITION_THIRD_BASE:
                FIELDING_POSITIONS(i)[4] = 1;
                break;
            case FIELDING_POSITION_SHORTSTOP:
                FIELDING_POSITIONS(i)[5] = 1;
                break;
            case FIELDING_POSITION_LEFT_FIELD:
            case FIELDING_POSITION_CENTER_FIELD:
            case FIELDING_POSITION_RIGHT_FIELD:
                FIELDING_POSITIONS(i)[6] = 1;
                break;
            case LINEUP_POSITION_DH:
                FIELDING_POSITIONS(i)[7] = 1;
                break;
        }
    }
    if (g_FieldingLogic.bigPlayFielderIndex >= 0) {
        if (FIELDER_STATS(g_FieldingLogic.bigPlayFielderIndex).BigPlays < 0xFE) {
            FIELDER_STATS(g_FieldingLogic.bigPlayFielderIndex).BigPlays++;
        } else {
            FIELDER_STATS(g_FieldingLogic.bigPlayFielderIndex).BigPlays = 0xFF;
        }
    }
    if (!g_d_GameSettings.exhibitionMatchInd) {
        starMissionsOffensive_StarChange_DoublePlay(result, rbis);
    }
}

// Bytes of save_state.c's SaveMirror. Its real type gives different registers here.
extern u8 g_SaveMirror[];

#define NO_HITTER_TRACKER storedInningInfo.noHitterTracker[g_GameLogic.fieldingTeamIsHome]

#define SAT_INC_U8(x)     \
    if ((x) < 0xFE) {     \
        (x)++;            \
    } else {              \
        (x) = 0xFF;       \
    }
#define SAT_INC_U16(x)    \
    if ((x) < 0xFFFE) {   \
        (x)++;            \
    } else {              \
        (x) = 0xFFFF;     \
    }

static inline void mvpAddStatPoints(int* score, int team, int k) {
    *score += mvpPointWeights.homeRun * BatterStats_P1_P2[team][k].HomeRuns;
    *score += mvpPointWeights.batterStat22 * BatterStats_P1_P2[team][k]._22;
    *score += mvpPointWeights.bigPlay * BatterStats_P1_P2[team][k].BigPlays;
    *score += mvpPointWeights.strikeout * PitcherStats_P1_P2[team][k].strikeouts;
    *score += mvpPointWeights.rbi * BatterStats_P1_P2[team][k].RBI;
    *score += mvpPointWeights.hitOrWalk * (BatterStats_P1_P2[team][k].Hits +
                                           BatterStats_P1_P2[team][k].Walks_4Balls +
                                           BatterStats_P1_P2[team][k].Walks_Hit);
    *score += mvpPointWeights.stolenBase * BatterStats_P1_P2[team][k].BasesStolen;
}

// .text:0x00076D08 size:0xC0C mapped:0x806B5D9C
void updateStatsBasedOnABResult(int rosterID, int result, int fielder, int rbis) {
    int pitcherSlot;
    StatisticsBatter* batter;
    StatisticsPitcher* pitcher;
    int count;
    int idx;
    int i;

    count = 0;
    pitcherSlot = g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
    batter = &BatterStats_P1_P2[g_GameLogic.teamBatting][rosterID];
    pitcher = &PitcherStats_P1_P2[g_GameLogic.teamFielding][pitcherSlot];
    SAT_INC_U8(batter->plateAppearances);

    idx = g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome] +
          (storedInningInfo.timesThroughLineup[g_GameLogic.battingTeamIsHome] - 1) * PLAYERS_PER_TEAM - 1;
    if (idx >= (int)ARRAY_COUNT(abResultList.results[0])) {
        for (i = 0; i < (int)ARRAY_COUNT(abResultList.results[0]) - 1; i++) {
            plateAppearanceLog[g_GameLogic.teamBatting][i].inning = plateAppearanceLog[g_GameLogic.teamBatting][i + 1].inning;
            plateAppearanceLog[g_GameLogic.teamBatting][i].battingOrder = plateAppearanceLog[g_GameLogic.teamBatting][i + 1].battingOrder;
            plateAppearanceLog[g_GameLogic.teamBatting][i].rosterID = plateAppearanceLog[g_GameLogic.teamBatting][i + 1].rosterID;
            plateAppearanceLog[g_GameLogic.teamBatting][i].result = plateAppearanceLog[g_GameLogic.teamBatting][i + 1].result;
            plateAppearanceLog[g_GameLogic.teamBatting][i].fielder = plateAppearanceLog[g_GameLogic.teamBatting][i + 1].fielder;
            plateAppearanceLog[g_GameLogic.teamBatting][i].rbis = plateAppearanceLog[g_GameLogic.teamBatting][i + 1].rbis;
            abResultList.results[g_GameLogic.teamBatting][i] = abResultList.results[g_GameLogic.teamBatting][i + 1];
        }
        idx = (int)ARRAY_COUNT(abResultList.results[0]) - 1;
    }
    plateAppearanceLog[g_GameLogic.teamBatting][idx].inning = (u8)g_Scores.Inning;
    plateAppearanceLog[g_GameLogic.teamBatting][idx].battingOrder =
        g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome];
    plateAppearanceLog[g_GameLogic.teamBatting][idx].rosterID = rosterID;
    plateAppearanceLog[g_GameLogic.teamBatting][idx].result = result;
    plateAppearanceLog[g_GameLogic.teamBatting][idx].fielder = (u8)fielder;
    plateAppearanceLog[g_GameLogic.teamBatting][idx].rbis = rbis;
    abResultList.results[g_GameLogic.teamBatting][idx] = storedInningInfo.abResultFinal;
    if (result == AT_BAT_RESULT_HOME_RUN) {
        int angle = calculateAngleFromCoordinates(g_Ball.landingSpotLocation.x, g_Ball.landingSpotLocation.z);
        if (angle < 0x380) {
            plateAppearanceLog[g_GameLogic.teamBatting][idx].fielder = FIELDING_POSITION_RIGHT_FIELD;
        } else if (angle < 0x480) {
            plateAppearanceLog[g_GameLogic.teamBatting][idx].fielder = FIELDING_POSITION_CENTER_FIELD;
        } else {
            plateAppearanceLog[g_GameLogic.teamBatting][idx].fielder = FIELDING_POSITION_LEFT_FIELD;
        }
    }

    switch (result) {
    case AT_BAT_RESULT_STRIKEOUT:
        SAT_INC_U8(batter->Strikeouts);
        count = 1;
        break;
    case AT_BAT_RESULT_WALK:
        SAT_INC_U8(batter->Walks_4Balls);
        break;
    case AT_BAT_RESULT_HIT_BY_PITCH:
        SAT_INC_U8(batter->Walks_Hit);
        break;
    case AT_BAT_RESULT_SINGLE:
        SAT_INC_U8(batter->Singles);
        SAT_INC_U8(batter->Hits);
        count = 1;
        break;
    case AT_BAT_RESULT_DOUBLE:
        SAT_INC_U8(batter->Doubles);
        SAT_INC_U8(batter->Hits);
        count = 1;
        break;
    case AT_BAT_RESULT_TRIPLE:
        SAT_INC_U8(batter->Triples);
        SAT_INC_U8(batter->Hits);
        count = 1;
        break;
    case AT_BAT_RESULT_HOME_RUN:
        SAT_INC_U8(batter->HomeRuns);
        SAT_INC_U8(batter->Hits);
        count = 1;
        stats_recordHomeRunHitter();
        break;
    case AT_BAT_RESULT_BUNT:
        SAT_INC_U8(batter->BuntSuccesses);
        break;
    case AT_BAT_RESULT_SAC_FLY:
        SAT_INC_U8(batter->SacFlies);
        break;
    case AT_BAT_RESULT_DOUBLE_PLAY:
        SAT_INC_U8(batter->GIDP);
        count = 1;
        break;
    default:
        count = 1;
        break;
    }

    if (batter->AtBats < 0xFF - count) {
        batter->AtBats += count;
    } else {
        batter->AtBats = 0xFF;
    }
    if (batter->RBI < 0xFF - rbis) {
        batter->RBI += rbis;
    } else {
        batter->RBI = 0xFF;
    }
    if (g_RunningLogic.runnersInScoringPosition != 0) {
        if (batter->AB_W_RISP < 0xFF - count) {
            batter->AB_W_RISP += count;
        } else {
            batter->AB_W_RISP = 0xFF;
        }
        if (result >= AT_BAT_RESULT_SINGLE && result <= AT_BAT_RESULT_HOME_RUN) {
            SAT_INC_U8(batter->hits_W_RISP);
        }
        if (result == AT_BAT_RESULT_HOME_RUN) {
            SAT_INC_U8(batter->HR_W_RISP);
        }
        if (rbis != 0) {
            if (batter->RBI_W_RISP < 0xFF - rbis) {
                batter->RBI_W_RISP += rbis;
            } else {
                batter->RBI_W_RISP = 0xFF;
            }
        }
    }

    count = g_Scores.scores[g_GameLogic.battingTeamIsHome].total - g_Scores.battingTeamScoreAtStartOfPlay;
    for (i = (int)ARRAY_COUNT(g_Runners) - 1; i >= 0; i--) {
        if (count <= 0) {
            break;
        }
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            SAT_INC_U8(BatterStats_P1_P2[g_GameLogic.teamBatting][g_Runners[i].rosterID].runs);
            count--;
#if VERSION >= VERSION_JP // the demos count the CPU team's runs for the star missions too
            if (g_d_GameSettings.exhibitionMatchInd == 0 && g_GameLogic.teamBatting == scoutState.humanTeam) {
#else
            if (g_d_GameSettings.exhibitionMatchInd == 0) {
#endif
                starMissionsQuantityBased(STAR_MISSION_EVENT_RUN_SCORED, g_Runners[i].rosterID);
            }
        }
    }

    g_Scores.lastPitcher[g_GameLogic.fieldingTeamIsHome] = pitcherSlot;
    SAT_INC_U16(pitcher->battersFaced);
    if (pitcher->outsAsPitcher < 0xFF - g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts) {
        pitcher->outsAsPitcher += g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
    } else {
        pitcher->outsAsPitcher = 0xFF;
    }
    if (g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total >
        g_Scores.scores[g_GameLogic.battingTeamIsHome].total) {
        pitchingInfo_A_H[g_GameLogic.fieldingTeamIsHome][pitcherSlot].outsWhileLeading +=
            g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
    }
    if (result >= AT_BAT_RESULT_SINGLE && result <= AT_BAT_RESULT_HOME_RUN) {
        SAT_INC_U16(pitcher->hitsAllowed);
    }
    if (result == AT_BAT_RESULT_HOME_RUN) {
        SAT_INC_U16(pitcher->homeRunsAllowed);
    }
    if (result == AT_BAT_RESULT_STRIKEOUT) {
        SAT_INC_U8(pitcher->strikeouts);
    }
    if (result == AT_BAT_RESULT_WALK) {
        if (g_BallsStrikesOuts.pitcherChargedWithWalk >= 0) {
            SAT_INC_U16(PitcherStats_P1_P2[g_GameLogic.teamFielding][g_BallsStrikesOuts.pitcherChargedWithWalk].walks);
        } else {
            SAT_INC_U16(pitcher->walks);
        }
    }
    if (result == AT_BAT_RESULT_HIT_BY_PITCH) {
        SAT_INC_U16(pitcher->battersHit);
    }

    if (NO_HITTER_TRACKER != NO_HITTER_STATE_NONE) {
        if (storedInningInfo.pitchersUsed[g_GameLogic.fieldingTeamIsHome] > 1) {
            NO_HITTER_TRACKER = NO_HITTER_STATE_NONE;
        } else {
            if (NO_HITTER_TRACKER == NO_HITTER_STATE_PERFECT) {
                if ((u32)(result - AT_BAT_RESULT_WALK) <= AT_BAT_RESULT_HIT_BY_PITCH - AT_BAT_RESULT_WALK ||
                    result == AT_BAT_RESULT_ERROR || result == AT_BAT_RESULT_FIELDERS_CHOICE) {
                    NO_HITTER_TRACKER = NO_HITTER_STATE_RUNNER_ALLOWED;
                }
            }
            if (NO_HITTER_TRACKER != NO_HITTER_STATE_NONE) {
                if ((u32)(result - AT_BAT_RESULT_SINGLE) <= AT_BAT_RESULT_HOME_RUN - AT_BAT_RESULT_SINGLE ||
                    g_Scores.scores[g_GameLogic.battingTeamIsHome].total > 0 ||
                    StatsScreenScores.pitcherLog[g_GameLogic.teamFielding][1].pitcher >= 0) {
                    NO_HITTER_TRACKER = NO_HITTER_STATE_NONE;
                }
            }
        }
    }

    if (g_FieldingLogic.processErrorCode == FIELDING_ERROR_CONFIRMED) {
        SAT_INC_U8(g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome]);
        SAT_INC_U8(BatterStats_P1_P2[g_GameLogic.teamFielding][g_Fielders[g_FieldingLogic.lastThrowingFielder].rosterLocation]
                       .runnersAdvancedAgainst);
    }
    if (g_Ball.fielderWithBallIndexStored >= 0 && g_Ball.fielderWithBallIndexStored <= FIELDING_POSITION_RIGHT_FIELD) {
        SAT_INC_U8(BatterStats_P1_P2[g_GameLogic.teamFielding][g_Fielders[g_Ball.fielderWithBallIndexStored].rosterLocation]
                       .fielder_playsInvolvedIn);
    }
    if (g_FieldingLogic.bigPlayPotential == 2) {
        if (g_Ball.fielderWithBallIndexStored2 >= 0) {
            SAT_INC_U8(BatterStats_P1_P2[g_GameLogic.teamFielding]
                                        [g_Fielders[g_Ball.fielderWithBallIndexStored2].rosterLocation]
                           .fielder_playsInvolvedIn);
        }
    }

    StatsScreenScores.scores[g_GameLogic.teamBatting].byInning[g_Scores.Inning - 1] =
        g_Scores.scores[g_GameLogic.battingTeamIsHome].byInning[g_Scores.Inning - 1];
    StatsScreenScores.hits[g_GameLogic.teamBatting].byInning[g_Scores.Inning - 1] =
        g_Scores.hits[g_GameLogic.battingTeamIsHome].byInning[g_Scores.Inning - 1];
    StatsScreenScores.scores[g_GameLogic.teamBatting].total =
        g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
    StatsScreenScores.hits[g_GameLogic.teamBatting].total =
        g_Scores.hits[g_GameLogic.battingTeamIsHome].total;
    StatsScreenScores.stealsAgainst[g_GameLogic.teamBatting] =
        g_Scores.stealSuccesses[g_GameLogic.battingTeamIsHome];
    StatsScreenScores.stealsAgainst[g_GameLogic.teamFielding] =
        g_Scores.stealSuccesses[g_GameLogic.fieldingTeamIsHome];
}

// .text:0x00076C78 size:0x90 mapped:0x806B5D0C
void stats_recordHomeRunHitter(void) {
    int i;

    // BUG: homeRunHitters has 30 entries, so this can write past its end.
    for (i = 0; i < 50; i++) {
        if (StatsScreenScores.homeRunHitters[i] == -1) {
            if (g_GameLogic.teamBatting == 0) {
                StatsScreenScores.homeRunHitters[i] = g_Batter.rosterID;
            } else {
                StatsScreenScores.homeRunHitters[i] = (s8)g_Batter.rosterID + PLAYERS_PER_TEAM;
            }
            return;
        }
    }
}

// .text:0x00076A9C size:0x1DC mapped:0x806B5B30
void steal_pickoff_incrementSteal_runsStats(void) {
    int i;
#if VERSION >= VERSION_JP // the demos don't count the runs scored on a steal or pickoff
    int runs;
#endif

    for (i = 1; i < 4; i++) {
        if ((g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD ||
             g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) &&
            i != g_Runners[i].currentBase) {
            if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_3 && g_Runners[i].steal_forcedBaseToGoToOnWalk == STEAL_FORCED_BASE_NONE) {
                continue;
            }
            if (g_Runners[i].forceOutCd <= FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
                SAT_INC_U8(BatterStats_P1_P2[g_GameLogic.teamBatting][g_Runners[i].rosterID].BasesStolen);
                if (g_d_GameSettings.exhibitionMatchInd == 0 && scoutState.humanTeam == g_GameLogic.teamBatting) {
                    starMissionsQuantityBased(STAR_MISSION_EVENT_STOLEN_BASE, g_Runners[i].rosterID);
                }
            }
        }
    }

#if VERSION >= VERSION_JP // the demos don't count the runs scored on a steal or pickoff
    runs = g_Scores.scores[g_GameLogic.battingTeamIsHome].total - g_Scores.battingTeamScoreAtStartOfPlay;
    for (i = 3; i >= 0; i--) {
        if (runs <= 0) {
            break;
        }
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            SAT_INC_U8(BatterStats_P1_P2[g_GameLogic.teamBatting][g_Runners[i].rosterID].runs);
            runs--;
            if (g_d_GameSettings.exhibitionMatchInd == 0 && g_GameLogic.teamBatting == scoutState.humanTeam) {
                starMissionsQuantityBased(STAR_MISSION_EVENT_RUN_SCORED, g_Runners[i].rosterID);
            }
        }
    }
#endif
}

// .text:0x00076558 size:0x544 mapped:0x806B55EC
void endOfGameStats_MVP(void) {
    int k;
    int i;
    s32 j;
    u8 tracker;

    if (g_Scores.winnerCd == 0) {
        StatsScreenScores.winnerSlot = g_GameLogic.homeTeamInd;
    }
    if (g_Scores.winnerCd == 1) {
        StatsScreenScores.winnerSlot = g_GameLogic.homeTeamInd ^ 1;
    }
    if (g_Scores.winnerCd == WINNER_CD_TIE) {
        StatsScreenScores.winnerSlot = WINNER_SLOT_TIE;
    }

    if (g_Scores.winnerCd == 0 || g_Scores.winnerCd == 1) {
        winningPitcher();
        SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot][StatsScreenScores.winningPitcher].wins);
        if (g_Scores.pitchersUsed[g_Scores.winnerCd] == 1) {
            SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot][StatsScreenScores.winningPitcher].completeGames);
            if (StatsScreenScores.scores[StatsScreenScores.winnerSlot ^ 1].total == 0) {
                SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot][StatsScreenScores.winningPitcher].shutouts);
                tracker = storedInningInfo.noHitterTracker[g_Scores.winnerCd];
                if (tracker == NO_HITTER_STATE_PERFECT) {
                    StatsScreenScores.noHitterKind = NO_HITTER_STATE_PERFECT;
                }
                if (tracker == NO_HITTER_STATE_RUNNER_ALLOWED) {
                    StatsScreenScores.noHitterKind = NO_HITTER_STATE_RUNNER_ALLOWED;
                }
            }
        }
        if (StatsScreenScores.winningPitcher != g_Scores.startingPitcher[g_Scores.winnerCd]) {
            SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot][StatsScreenScores.winningPitcher].reliefWins);
        }
        StatsScreenScores.losingPitcher = g_Scores.lossPitcherCandidate[g_Scores.winnerCd ^ 1];
        SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot ^ 1][g_Scores.lossPitcherCandidate[g_Scores.winnerCd ^ 1]].losses);
        if (g_Scores.pitchersUsed[g_Scores.winnerCd ^ 1] == 1) {
            SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot ^ 1][g_Scores.lossPitcherCandidate[g_Scores.winnerCd ^ 1]].completeGames);
        }
        if (g_Scores.savePitcherCandidate[g_Scores.winnerCd] != StatsScreenScores.winningPitcher && g_Scores.savePitcherCandidate[g_Scores.winnerCd] >= 0) {
            StatsScreenScores.savePitcher = g_Scores.savePitcherCandidate[g_Scores.winnerCd];
            SAT_INC_U8(PitcherStats_P1_P2[StatsScreenScores.winnerSlot][g_Scores.savePitcherCandidate[g_Scores.winnerCd]].saves);
        }

        for (i = 0; i < TEAMS_PER_GAME; i++) {
            for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                if (i == g_Scores.winnerCd) {
                    if (k == StatsScreenScores.winningPitcher) {
                        pitchingInfo_A_H[StatsScreenScores.winnerSlot][k].holdEligible = 0;
                    }
                    if (k == StatsScreenScores.savePitcher) {
                        pitchingInfo_A_H[StatsScreenScores.winnerSlot][k].holdEligible = 0;
                    }
                }
                if (i == (g_Scores.winnerCd ^ 1)) {
                    if (k == StatsScreenScores.losingPitcher) {
                        pitchingInfo_A_H[StatsScreenScores.winnerSlot ^ 1][k].holdEligible = 0;
                    }
                }
            }
        }
    }

    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        PitcherStats_P1_P2[0][j].holds += pitchingInfo_A_H[0][j].holdEligible;
        PitcherStats_P1_P2[1][j].holds += pitchingInfo_A_H[1][j].holdEligible;
    }
    StatsScreenScores.inning = g_Scores.Inning;
    MVPCalculation();
    if (g_d_GameSettings.exhibitionMatchInd == 0) {
        starMissionsWholeGame();
    }
}

static inline s8 readStarter(s8* slot) {
    return *slot;
}

// .text:0x00076174 size:0x3E4 mapped:0x806B5208
void winningPitcher(void) {
    s16 winner = g_Scores.winnerCd;
    int team = winner ^ g_GameLogic.homeTeamInd;
    StatisticsPitcher* incumbent;
    StatisticsPitcher* candidate;
    s8 starter;
    int bestSlot;
    StatisticsPitcher* pitchers;
    s8* starterSlot;
    int j;
    int pitcherAtLeadChange;
    int bestOuts;
    int k;

    if (g_Scores.pitchersUsed[winner] == 1) {
        StatsScreenScores.winningPitcher = g_Scores.startingPitcher[winner];
        return;
    }
    if (g_Scores.scores[1].byInning[g_Scores.Inning - 1] > 0 && winner == 1) {
        StatsScreenScores.winningPitcher = g_Scores.lastPitcher[winner];
        return;
    }
    if (g_Scores.Inning < 5) {
        StatsScreenScores.winningPitcher = g_Scores.lastPitcher[winner];
        return;
    }

    pitcherAtLeadChange = g_Scores.winPitcherCandidate[winner];
    candidate = &PitcherStats_P1_P2[team][pitcherAtLeadChange];
    if (g_Scores.starterLeadState[winner] == STARTER_LEAD_STATE_STARTER) {
        if (g_Scores.Inning == 5) {
            if (candidate->outsAsPitcher >= 12) {
                StatsScreenScores.winningPitcher = g_Scores.startingPitcher[winner];
                return;
            }
        } else {
            if (candidate->outsAsPitcher >= 15) {
                StatsScreenScores.winningPitcher = g_Scores.startingPitcher[winner];
                return;
            }
        }
        pitchers = PitcherStats_P1_P2[team];
        bestOuts = 0;
        bestSlot = -1;
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            candidate = &pitchers[k];
            if (candidate->battersFaced != 0 && pitcherAtLeadChange != k) {
                if (bestSlot == -1) {
                    bestOuts = candidate->outsAsPitcher;
                    bestSlot = k;
                } else {
                    int outDifference = candidate->outsAsPitcher - bestOuts;

                    if (outDifference >= 3) {
                        bestOuts = candidate->outsAsPitcher;
                        bestSlot = k;
                    } else if (outDifference > -3) {
                        incumbent = &pitchers[bestSlot];
                        if (candidate->earnedRunsAllowed < incumbent->earnedRunsAllowed) {
                            bestSlot = k;
                        } else if (candidate->earnedRunsAllowed == incumbent->earnedRunsAllowed) {
                            if (candidate->battersFaced - candidate->outsAsPitcher <
                                incumbent->battersFaced - incumbent->outsAsPitcher) {
                                bestSlot = k;
                            } else if (candidate->battersFaced - candidate->outsAsPitcher ==
                                incumbent->battersFaced - incumbent->outsAsPitcher) {
                                if (candidate->outsAsPitcher > bestOuts) {
                                    bestSlot = k;
                                } else if (bestOuts == candidate->outsAsPitcher) {
                                    if (candidate->pitchesThrown < incumbent->pitchesThrown) {
                                        bestSlot = k;
                                    }
                                }
                            }
                        }
                        if (candidate->outsAsPitcher > bestOuts) {
                            bestOuts = candidate->outsAsPitcher;
                        }
                    }
                }
            }
        }
        StatsScreenScores.winningPitcher = BatterStats_P1_P2[team][bestSlot]._00;
    } else {
        bestOuts = 0;
        bestSlot = -1;

        if (g_Scores.pitchersUsed[winner] == 2) {
            StatsScreenScores.winningPitcher = g_Scores.winPitcherCandidate[winner];
            return;
        }
        pitchers = PitcherStats_P1_P2[team];
        if (pitcherAtLeadChange == -1 || pitcherAtLeadChange == g_Scores.startingPitcher[winner]) {
            starterSlot = &g_Scores.startingPitcher[winner];
            starter = readStarter(starterSlot);
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (starter != j && pitcherAtLeadChange != j) {
                    if (bestSlot == -1) {
                        if (pitchingInfo_A_H[winner][j].outsWhileLeading != 0 && bestOuts == 0) {
                            bestSlot = j;
                            bestOuts = pitchingInfo_A_H[winner][j].outsWhileLeading;
                        }
                    } else if (pitchingInfo_A_H[winner][j].outsWhileLeading > bestOuts) {
                        bestSlot = j;
                        bestOuts = pitchingInfo_A_H[winner][j].outsWhileLeading;
                    } else if (bestOuts == pitchingInfo_A_H[winner][j].outsWhileLeading) {
                        incumbent = &pitchers[bestSlot];
                        candidate = &pitchers[j];
                        if (candidate->earnedRunsAllowed < incumbent->earnedRunsAllowed) {
                            bestSlot = j;
                        } else if (candidate->earnedRunsAllowed == incumbent->earnedRunsAllowed) {
                            if (candidate->battersFaced < incumbent->battersFaced) {
                                bestSlot = j;
                            } else if (candidate->battersFaced == incumbent->battersFaced) {
                                if (candidate->pitchesThrown < incumbent->pitchesThrown) {
                                    bestSlot = j;
                                }
                            }
                        }
                    }
                }
            }
            *starterSlot = starter;
        }
        if (bestSlot == -1) {
            StatsScreenScores.winningPitcher = g_Scores.winPitcherCandidate[winner];
        } else {
            StatsScreenScores.winningPitcher = BatterStats_P1_P2[team][bestSlot]._00;
        }
        if (StatsScreenScores.winningPitcher == -1) {
            StatsScreenScores.winningPitcher = g_Scores.lastPitcher[winner];
        }
    }
}

// .text:0x000759BC size:0x7B8 mapped:0x806B4A50
void MVPCalculation(void) {
    // Kept gotos: as an inline with returns this is too large for the compiler to inline.
    int winner = -1;
    int slot = -1;
    int mvpTeam;
    int k;
    int i;
    int best;
    int bestIdx;
    int score[PLAYERS_PER_TEAM];
    s16 result;

    StatsScreenScores.mvpCharID = -1;
    result = g_Scores.winnerCd;
    if (result == 0 || result == 1) {
        winner = result;
        slot = result ^ g_GameLogic.homeTeamInd;
    }
    StatsScreenScores.mvpKind = MVP_KIND_NONE;
    if (result == 0) {
        StatsScreenScores.mvpCharID = inMemRoster[slot][g_GameLogic.Team_CaptainRosterLoc[slot]].stats.CharID;
    } else if (result == 1) {
        StatsScreenScores.mvpCharID = inMemRoster[slot][g_GameLogic.Team_CaptainRosterLoc[slot]].stats.CharID;
    } else {
        // A tie leaves slot at -1. Only the captain index uses the randomly chosen side.
        StatsScreenScores.mvpCharID =
            inMemRoster[slot][g_GameLogic.Team_CaptainRosterLoc[RandomInt_Sim(TEAMS_PER_GAME)]].stats.CharID;
    }

    if (winner != WINNER_CD_TIE &&
        !((g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME ||
           g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_CPU_VS_1_PLAYER) &&
          ((g_GameLogic.teamIsCPU[0] == 0 && slot != 0) || (g_GameLogic.teamIsCPU[1] == 0 && slot == 0)))) {
        if (StatsScreenScores.walkOffHomeRunBatter >= 0) {
            mvpTeam = slot;
            storedInningInfo.mvp[winner].leader = StatsScreenScores.walkOffHomeRunBatter;
            StatsScreenScores.mvpRosterLoc[mvpTeam] = storedInningInfo.mvp[winner].leader;
            goto found;
        }
        if (StatsScreenScores.noHitterKind == NO_HITTER_STATE_PERFECT && g_Scores.inningLimit >= 5) {
            mvpTeam = slot;
            storedInningInfo.mvp[winner].leader = StatsScreenScores.pitcherLog[slot][0].pitcher;
            StatsScreenScores.mvpRosterLoc[mvpTeam] = storedInningInfo.mvp[winner].leader;
            goto found;
        }
        if (StatsScreenScores.noHitterKind == NO_HITTER_STATE_RUNNER_ALLOWED && g_Scores.inningLimit >= 5) {
            mvpTeam = slot;
            storedInningInfo.mvp[winner].leader = StatsScreenScores.pitcherLog[slot][0].pitcher;
            StatsScreenScores.mvpRosterLoc[mvpTeam] = storedInningInfo.mvp[winner].leader;
            goto found;
        }
        if (StatsScreenScores.walkOffBatter >= 0) {
            mvpTeam = slot;
            storedInningInfo.mvp[winner].leader = StatsScreenScores.walkOffBatter;
            StatsScreenScores.mvpRosterLoc[mvpTeam] = storedInningInfo.mvp[winner].leader;
            goto found;
        }
        if (winner >= 0 && StatsScreenScores.goAheadRbiTeam == slot && StatsScreenScores.lateGoAheadHitBatter == StatsScreenScores.goAheadRbiBatter) {
            mvpTeam = slot;
            storedInningInfo.mvp[winner].leader = StatsScreenScores.goAheadRbiBatter;
            StatsScreenScores.mvpRosterLoc[mvpTeam] = storedInningInfo.mvp[winner].leader;
            goto found;
        }

        for (i = 0; i < TEAMS_PER_GAME; i++) {
            for (k = 0, best = 0, bestIdx = -1; k < PLAYERS_PER_TEAM; k++) {
                int team = i ^ g_GameLogic.homeTeamInd;

                score[k] = 0;
                if (winner == i) {
                    if (k == StatsScreenScores.winningPitcher) {
                        score[k] = mvpPointWeights.winningPitcher;
                    }
                    if (k == StatsScreenScores.goAheadRbiBatter) {
                        if (StatsScreenScores.goAheadRbiWasHit != 0) {
                            score[k] = mvpPointWeights.goAheadRbiHit;
                        } else {
                            score[k] = mvpPointWeights.goAheadRbiOther;
                        }
                    }
                }
                mvpAddStatPoints(&score[k], team, k);
                if (score[k] > best) {
                    best = score[k];
                    bestIdx = k;
                }
            }
            storedInningInfo.mvp[i].leader = bestIdx;
            storedInningInfo.mvp[i].points = best;
        }
    }

    if (g_GameLogic.teamIsCPU[0] != g_GameLogic.teamIsCPU[1]) {
        mvpTeam = g_GameLogic.teamIsCPU[0] != 0;
        if (slot == mvpTeam) {
            StatsScreenScores.mvpRosterLoc[mvpTeam] = storedInningInfo.mvp[winner].leader;
            StatsScreenScores.mvpKind = MVP_KIND_WON;
        } else if (slot >= 0) {
            StatsScreenScores.mvpRosterLoc[mvpTeam] = g_GameLogic.Team_CaptainRosterLoc[mvpTeam];
            StatsScreenScores.mvpKind = MVP_KIND_LOST;
        } else {
            StatsScreenScores.mvpRosterLoc[mvpTeam] = g_GameLogic.Team_CaptainRosterLoc[mvpTeam];
            StatsScreenScores.mvpKind = MVP_KIND_TIE;
        }
    } else {
        if (slot >= 0) {
            StatsScreenScores.mvpRosterLoc[slot] = storedInningInfo.mvp[winner].leader;
            mvpTeam = slot;
            goto found;
        }
        mvpTeam = 0;
        StatsScreenScores.mvpRosterLoc[0] = g_GameLogic.Team_CaptainRosterLoc[0];
        StatsScreenScores.mvpKind = MVP_KIND_TIE;
    }
    goto mvpChosen;

found: // goto: leaves the loops; a helper for the highlight picks does not match
    StatsScreenScores.mvpKind = MVP_KIND_WON;

mvpChosen: // goto: skips the found path into the shared tail
    StatsScreenScores.mvpCharID = inMemRoster[mvpTeam][StatsScreenScores.mvpRosterLoc[mvpTeam]].stats.CharID;
    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME ||
        g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_CPU_VS_1_PLAYER) {
        if ((g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && mvpTeam == 0) ||
            (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_CPU_VS_1_PLAYER && mvpTeam == 1)) {
            if (g_Scores.inningLimit >= 5 && StatsScreenScores.mvpKind == MVP_KIND_WON) {
                if (g_d_GameSettings.exhibitionMatchInd != 0) {
#if VERSION >= VERSION_JP // the demos index this by character, not by the character's place in the records
                    g_SaveMirror[0xCF18 + characterStaticIndexes[StatsScreenScores.mvpCharID].trackerIdx] = 1;
#else
                    g_SaveMirror[0xCF18 + StatsScreenScores.mvpCharID] = 1;
#endif
                }
                g_GameLogic.humanMvpInd = 1;
            }
        }
    }
}
