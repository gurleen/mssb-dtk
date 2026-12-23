#include "game/stats/run_scoring.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/roster_data.h"
#include "game/hud/hud_gauges.h"
#include "game/hud/hud_scoreboard.h"
#include "main/system/scene_task_list.h"
#include "game/match_setup/pause_menu.h"
#include "game/match_setup/inning_phase.h"

// .text:0x0009C794 size:0x35C mapped:0x806DB828
void runScored(void) {
    int scoringRunners;
    int i;
    int fieldingScore = g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
    int battingScore = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
    int prevScore = g_Scores.battingTeamScoreAtStartOfPlay;
    BOOL runScoredThisPlay = 0;

    if (g_Scores.runsScoredThisPlay == 0) {
        return;
    }
    if (prevScore == 0 && battingScore == 0) {
        storedInningInfo.inningOfFirstRun = g_Scores.Inning;
        storedInningInfo.firstRunHalfInningBottomInd = g_Scores.halfInning;
        storedInningInfo.inningOfGoAheadRun = g_Scores.Inning;
        storedInningInfo.halfInningOfGoAheadRun = g_Scores.halfInning;
        StatsScreenScores.goAheadRunPitcher = g_Pitcher.rosterID;
        runScoredThisPlay = 1;
    } else if (fieldingScore == battingScore) {
        storedInningInfo.inningOfLastTie = g_Scores.Inning;
        storedInningInfo.lastTieHalfInningBottomInd = g_Scores.halfInning;
        storedInningInfo.timesTied++;
    } else if (fieldingScore > battingScore) {
        if (prevScore == battingScore) {
            if (storedInningInfo.inningOfLastTie != 0 && storedInningInfo.lastTieHalfInningBottomInd == g_Scores.halfInning) {
                storedInningInfo.inningOfComeback = g_Scores.Inning;
                storedInningInfo.lastComebackHalfInningBottomInd = g_Scores.halfInning;
                storedInningInfo.comebackCount++;
                storedInningInfo.inningOfGoAheadRun = g_Scores.Inning;
                storedInningInfo.halfInningOfGoAheadRun = g_Scores.halfInning;
            } else {
                storedInningInfo.inningOfTieBroken = g_Scores.Inning;
                storedInningInfo.halfInningOfTieBroken = g_Scores.halfInning;
                storedInningInfo.tiesBroken++;
                storedInningInfo.inningOfGoAheadRun = g_Scores.Inning;
                storedInningInfo.halfInningOfGoAheadRun = g_Scores.halfInning;
            }
            StatsScreenScores.goAheadRunPitcher = g_Pitcher.rosterID;
            runScoredThisPlay = 1;
        } else if (prevScore < battingScore) {
            storedInningInfo.inningOfComeback = g_Scores.Inning;
            storedInningInfo.lastComebackHalfInningBottomInd = g_Scores.halfInning;
            storedInningInfo.comebackCount++;
            storedInningInfo.inningOfGoAheadRun = g_Scores.Inning;
            storedInningInfo.halfInningOfGoAheadRun = g_Scores.halfInning;
            StatsScreenScores.goAheadRunPitcher = g_Pitcher.rosterID;
            runScoredThisPlay = 1;
        }
    }
    if (fieldingScore > battingScore && g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0) {
        storedInningInfo.walkOffInning = g_Scores.Inning;
        StatsScreenScores.walkOffBatter = g_Batter.rosterID;
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            StatsScreenScores.walkOffRunner = g_Batter.rosterID;
            StatsScreenScores.walkOffHomeRunBatter = g_Batter.rosterID;
        } else {
            scoringRunners = 0;
            for (i = 3; i >= 0; i--) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                    scoringRunners++;
                    if (prevScore + scoringRunners > battingScore) {
                        StatsScreenScores.walkOffRunner = g_Runners[i].rosterID;
                        break;
                    }
                }
            }
        }
    }
    if (runScoredThisPlay == 0) {
        return;
    }
    if (g_Scores.inningPhase >= INNING_PHASE_LATE) {
        if (storedInningInfo.batterResultBase > 0) {
            StatsScreenScores.lateGoAheadHitTeam = g_GameLogic.teamBatting;
            StatsScreenScores.lateGoAheadHitBatter = g_Batter.rosterID;
        } else {
            StatsScreenScores.lateGoAheadHitTeam = -1;
            StatsScreenScores.lateGoAheadHitBatter = -1;
        }
    }
    StatsScreenScores.goAheadRbiTeam = g_GameLogic.teamBatting;
    StatsScreenScores.goAheadRbiBatter = g_Batter.rosterID;
    if (storedInningInfo.batterResultBase > 0) {
        StatsScreenScores.goAheadRbiWasHit = 1;
    } else {
        StatsScreenScores.goAheadRbiWasHit = 0;
    }
}
