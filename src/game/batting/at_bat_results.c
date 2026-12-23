#include "game/batting/at_bat_results.h"
#include "main/challenge/unlocks.h"
#include "game/ball/ball_trajectory.h"
#include "game/math/vec_math.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_types.h"
#include "game/challenge/challenge_state.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/stats/at_bat_types.h"
#include "main/team_management/character_tables.h"
#include "game/match_setup/roster_init.h" // LINEUP_POSITION_DH
#include "Dolphin/rand.h"
#include "game/replay/replay_inputs.h"


// Runners that force the one ahead of them, for g_RunningLogic.runnersAtStartOfPlayMask
#define RUNNER_ON_FIRST (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST)
#define RUNNERS_ON_FIRST_AND_SECOND (RUNNER_ON_FIRST | RUNNER_BIT_ON_SECOND)
#define BASES_LOADED (RUNNERS_ON_FIRST_AND_SECOND | RUNNER_BIT_ON_THIRD)

// g_FieldingLogic.infieldFlyIndicator; 1 is a pop-up that may still be called
#define INFIELD_FLY_CALLED 2

static inline int randomIntGame(int max) {
    int result;
    int absmax = max;
    if (absmax < 0) {
        absmax = -absmax;
    }

    if (absmax <= 1) {
        return 0;
    }

    g_Ball.StaticRandomInt1 = g_Ball.StaticRandomInt1 - ((u8)g_Ball.StaticRandomInt2) +
                              g_Ball.StaticRandomInt2 / absmax + g_Ball.totalFramesAtPlay;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
        return 0;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        g_Ball.StaticRandomInt1 += rand();
    }

    result = g_Ball.StaticRandomInt1 % absmax;
    result = ABS(result);
    if (max < 0) {
        return -result;
    } else {
        return result;
    }
}

static inline int randomIntGameAbs(int max) {
    int result;
    int orig = max;
    if (max < 0) {
        max = -max;
    }

    if (max <= 1) {
        return 0;
    }

    g_Ball.StaticRandomInt1 = g_Ball.StaticRandomInt1 - ((u8)g_Ball.StaticRandomInt2) +
                              g_Ball.StaticRandomInt2 / max + g_Ball.totalFramesAtPlay;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
        return 0;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        g_Ball.StaticRandomInt1 += rand();
    }

    result = g_Ball.StaticRandomInt1 % max;
    if (result < 0) {
        result = -result;
    }
    if (orig < 0) {
        return -result;
    } else {
        return result;
    }
}

static inline int randomIntSim(int max) {
    int result;
    int orig = max;
    if (max < 0) {
        max = -max;
    }

    if (max <= 1) {
        return 0;
    }
    g_SimulationControl.randomCounter = g_SimulationControl.randomCounter + g_d_GameSettings.FrameCountWhileNotAtMainMenu +
                                (g_d_GameSettings.FrameCountWhileNotAtMainMenu >> 1) - g_Ball.StaticRandomInt1 +
                                ((u8)g_Ball.StaticRandomInt2) + (g_SimulationControl.randomCounter / max);
    result = g_SimulationControl.randomCounter % (u32)max;
    if (result < 0) {
        result = -result;
    }
    if (orig < 0) {
        return -result;
    } else {
        return result;
    }
}

// .text:0x0009EA1C size:0xC8 mapped:0x806DDAB0
// Never called.
BOOL teamHasDesignatedHitter(int team) {
    int i;

    for (i = 1; i < 10; i++) {
        if (g_GameLogic.battingOrderAndPositionMapping[team][i][1] % 10 == LINEUP_POSITION_DH) {
            return TRUE;
        }
    }
    return FALSE;
}

// .text:0x0009E834 size:0x1E8 mapped:0x806DD8C8
BOOL isAnySuperstarAvailable(void) {
    int i;

    if (!g_d_GameSettings.exhibitionMatchInd) {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            if (g_Challenge.charIsSuperstar[i] != 0) {
                return TRUE;
            }
        }
    } else {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            if (superstarUnlocked[i] != 0) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

// .text:0x0009E7D4 size:0x60 mapped:0x806DD868
void iterateBatter(int team) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        return;
    }
    if (g_GameLogic.currentBatterPerTeam[team] == 9) {
        g_GameLogic.currentBatterPerTeam[team] = 1;
    } else {
        g_GameLogic.currentBatterPerTeam[team]++;
    }
}

// .text:0x0009E5A0 size:0x234 mapped:0x806DD634
int RandomIndexFromWeights(u8* weights, int count) {
    int buf[10];
    int total = 0;
    int i;
    int roll;

    for (i = 0; i < count; i++) {
        buf[i] = weights[i];
        total += buf[i];
    }
    roll = randomIntGame(total);
    for (i = 0; i < count; i++) {
        if (roll < buf[i]) {
            return i;
        }
        roll -= buf[i];
    }
    return 0;
}

// .text:0x0009E368 size:0x238 mapped:0x806DD3FC
int RandomIndexFromIntWeights(int* weights, int count) {
    int buf[10];
    int total = 0;
    int i;
    int roll;

    for (i = 0; i < count; i++) {
        buf[i] = weights[i];
        total += buf[i];
    }
    roll = randomIntGame(total);
    for (i = 0; i < count; i++) {
        if (roll < buf[i]) {
            return i;
        }
        roll -= buf[i];
    }
    return 0;
}

// .text:0x0009E078 size:0x2F0 mapped:0x806DD10C
void shuffleIntArray(int* values, int count, BOOL useGameRandom) {
    int source[20];
    BOOL taken[20];
    int i;
    int j;
    int roll;

    for (i = 0; i < count; i++) {
        source[i] = values[i];
        taken[i] = FALSE;
    }
    for (i = count - 1; i >= 0; i--) {
        if (useGameRandom) {
            roll = randomIntGameAbs(i + 1);
        } else {
            roll = randomIntSim(i + 1);
        }
        for (j = 0; j < count; j++) {
            if (!taken[j]) {
                if (roll == 0) {
                    values[i] = source[j];
                    taken[j] = TRUE;
                    break;
                }
                roll--;
            }
        }
    }
}

// .text:0x0009DC18 size:0x460 mapped:0x806DCCAC
void shuffleU8Array(u8* values, int count, BOOL useGameRandom) {
    int result[10];
    u32 u;

    for (u = 0; u < count; u++) {
        result[u] = values[u];
    }
    shuffleIntArray(result, count, useGameRandom);
    for (u = 0; u < count; u++) {
        values[u] = result[u];
    }
}

// .text:0x0009DBE4 size:0x34 mapped:0x806DCC78
void initializeInningTrackers(void) {
    storedInningInfo.inningOfFirstRun = 0;
    storedInningInfo.inningOfLastTie = 0;
    storedInningInfo.timesTied = 0;
    storedInningInfo.inningOfComeback = 0;
    storedInningInfo.comebackCount = 0;
    storedInningInfo.inningOfTieBroken = 0;
    storedInningInfo.tiesBroken = 0;
    storedInningInfo.inningOfGoAheadRun = 0;
    storedInningInfo.walkOffInning = 0;
}

// .text:0x0009DB5C size:0x88 mapped:0x806DCBF0
void setDefaultPlayTrackingVariables1(void) {
    int i;

    for (i = (int)ARRAY_COUNT(storedInningInfo.abResultFinalHistory) - 1; i > 0; i--) {
        storedInningInfo.abResultFinalHistory[i] = storedInningInfo.abResultFinalHistory[i - 1];
    }
    storedInningInfo.abResultFinalHistory[0] = storedInningInfo.abResultFinal;
    storedInningInfo.abResultTemporary = DETAILED_RESULT_NONE;
    storedInningInfo.abResultFinal = DETAILED_RESULT_NONE;
    storedInningInfo.situation = 0;
    for (i = 0; i < (int)ARRAY_COUNT(storedInningInfo.catches); i++) {
        storedInningInfo.catches[i].fielderIndex = -1;
        storedInningInfo.catches[i].outsDuringPossession = -1;
        storedInningInfo.catches[i].baseStandingOn = COVER_LOCATION_NONE;
    }
    storedInningInfo.fielderWithBallIndex = -1;
}

// .text:0x0009D6A4 size:0x4B8 mapped:0x806DC738
// Called every frame. Keeps track of who has held the ball and which base each of them was on, and
// works out the result of the at-bat from that.
void setAtBatResult(void) {
    BOOL fielderTracked = FALSE;
    int i;
    s16 fielder;
    s16 coverage;

    if (g_Stats.replayInd != 0) {
        return;
    }
    if (storedInningInfo.abResultFinal == DETAILED_RESULT_NONE) {
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_UNUSED_4) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_UNUSED_28;
        } else if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
            setStrikeoutOrWalkAtBatResult();
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            setHomeRunAtBatResult();
        } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
            setFoulAtBatResult();
        } else {
            if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                fielder = g_Ball.fielderWBallIndex;
                if (fielder >= 0) {
                    if (storedInningInfo.fielderWithBallIndex == -1) {
                        for (i = 0; i < (int)ARRAY_COUNT(storedInningInfo.catches); i++) {
                            if (storedInningInfo.catches[i].fielderIndex == -1) {
                                storedInningInfo.catches[i].fielderIndex = fielder;
                                storedInningInfo.catches[i].outsDuringPossession = g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
                                coverage = g_Fielders[fielder].locationResponsibleForCovering;
                                if (coverage >= 0 && coverage <= COVER_LOCATION_THIRD) {
                                    switch (coverage) {
                                        case COVER_LOCATION_HOME:
                                            if ((g_RunningLogic.runnersAtStartOfPlayMask & BASES_LOADED) == BASES_LOADED) {
                                                storedInningInfo.catches[i].baseStandingOn = COVER_LOCATION_HOME;
                                            }
                                            break;
                                        case COVER_LOCATION_FIRST:
                                            storedInningInfo.catches[i].baseStandingOn = COVER_LOCATION_FIRST;
                                            break;
                                        case COVER_LOCATION_SECOND:
                                            if ((g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_ON_FIRST) == RUNNER_ON_FIRST) {
                                                storedInningInfo.catches[i].baseStandingOn = COVER_LOCATION_SECOND;
                                            }
                                            break;
                                        default:
                                            if ((g_RunningLogic.runnersAtStartOfPlayMask & RUNNERS_ON_FIRST_AND_SECOND) == RUNNERS_ON_FIRST_AND_SECOND) {
                                                storedInningInfo.catches[i].baseStandingOn = COVER_LOCATION_THIRD;
                                            }
                                            break;
                                    }
                                }
                                break;
                            }
                        }
                        fielderTracked = TRUE;
                    } else if (storedInningInfo.fielderWithBallIndex == fielder) {
                        for (i = (int)ARRAY_COUNT(storedInningInfo.catches) - 1; i >= 0; i--) {
                            if (storedInningInfo.catches[i].fielderIndex == fielder) {
                                if (g_Ball.timeSinceBallPickedUp <= 60) {
                                    storedInningInfo.catches[i].outsDuringPossession =
                                        g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
                                }
                                break;
                            }
                        }
                        fielderTracked = TRUE;
                    }
                }
                storedInningInfo.fielderWithBallIndex = fielder;
            }
            if (g_Ball.buntInd != 0) {
                atBatBuntResult();
            } else if (!noForceOutInd_atBatResultsAfterForcedRunnersAllAdvance()) {
                if (fielderTracked) {
                    atBatResultsForOuts();
                }
                setBatterOutAtBatResult();
            }
        }
    }
    categorizeBallTrajectory();
    if (storedInningInfo.abResultFinal != DETAILED_RESULT_NONE) {
        storedInningInfo.abResultTemporary = storedInningInfo.abResultFinal;
    }
}

// .text:0x0009D600 size:0xA4 mapped:0x806DC694
void setStrikeoutOrWalkAtBatResult(void) {
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
        if (g_Batter.missedBuntStatus != MISSED_BUNT_STATUS_NONE) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_STRIKEOUT_MISSED_BUNT;
        } else if (g_Batter.missSwingOrBunt != DID_SWING_TYPE_NONE) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_STRIKEOUT_SWINGING;
        } else {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_STRIKEOUT_LOOKING;
        }
    } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK) {
        storedInningInfo.abResultTemporary = DETAILED_RESULT_WALK;
    } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
        storedInningInfo.abResultFinal = DETAILED_RESULT_HIT_BY_PITCH;
    }
}

// .text:0x0009D594 size:0x6C mapped:0x806DC628
void setHomeRunAtBatResult(void) {
    switch (g_RunningLogic.nOffensivePlayersAtStartOfPlay) {
        case 4:
            storedInningInfo.abResultFinal = DETAILED_RESULT_GRAND_SLAM;
            break;
        case 3:
            storedInningInfo.abResultFinal = DETAILED_RESULT_THREE_RUN_HOME_RUN;
            break;
        case 2:
            storedInningInfo.abResultFinal = DETAILED_RESULT_TWO_RUN_HOME_RUN;
            break;
        default:
            storedInningInfo.abResultFinal = DETAILED_RESULT_SOLO_HOME_RUN;
            break;
    }
}

// .text:0x0009D550 size:0x44 mapped:0x806DC5E4
void setFoulAtBatResult(void) {
    if (g_Ball.buntInd != 0 && g_BallsStrikesOuts.strikes >= STRIKES_PER_OUT) {
        storedInningInfo.abResultFinal = DETAILED_RESULT_STRIKEOUT_FOUL_BUNT;
    } else {
        storedInningInfo.abResultFinal = DETAILED_RESULT_FOUL;
    }
}

// .text:0x0009D374 size:0x1DC mapped:0x806DC408
BOOL noForceOutInd_atBatResultsAfterForcedRunnersAllAdvance(void) {
    s16 baseEarned;
    int runsThisPlay;
    BOOL runnerScoredOnlyRun = FALSE;

    if (g_BallsStrikesOuts.howRunnerReachedBase == REACHED_BASE_ON_HIT) {
        // _A0 is the score at the start of the play.
        runsThisPlay = g_Scores.scores[g_GameLogic.battingTeamIsHome].total - g_Scores.battingTeamScoreAtStartOfPlay;
        if (runsThisPlay == 1 && g_Runners[0].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            runnerScoredOnlyRun = TRUE;
        }
        baseEarned = g_Runners[0].baseNumberEarned_NotIncludingFieldersChoice;
        if (baseEarned == BASE_HOME && g_Runners[0].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_INSIDE_THE_PARK_HOME_RUN;
        } else if (baseEarned == BASE_THIRD) {
            if (runsThisPlay != 0 && !runnerScoredOnlyRun) {
                storedInningInfo.abResultFinal = DETAILED_RESULT_RBI_TRIPLE;
            } else {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_TRIPLE;
            }
        } else if (baseEarned == BASE_SECOND) {
            if (runsThisPlay != 0 && !runnerScoredOnlyRun) {
                storedInningInfo.abResultFinal = DETAILED_RESULT_RBI_DOUBLE;
            } else {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_DOUBLE;
            }
        } else if (baseEarned == BASE_FIRST) {
            s8 zone = g_Ball.ballZoneWhenCaught;
            if (zone >= BALL_ZONE_IF_GRASS && zone <= BALL_ZONE_IF_DIRT) {
                if (runsThisPlay != 0 && !runnerScoredOnlyRun) {
                    storedInningInfo.abResultFinal = DETAILED_RESULT_RBI_INFIELD_SINGLE;
                } else {
                    storedInningInfo.abResultTemporary = DETAILED_RESULT_INFIELD_SINGLE;
                }
            } else {
                if (runsThisPlay != 0 && !runnerScoredOnlyRun) {
                    storedInningInfo.abResultFinal = DETAILED_RESULT_RBI_SINGLE;
                } else {
                    storedInningInfo.abResultTemporary = DETAILED_RESULT_SINGLE;
                }
            }
        } else {
            if (runsThisPlay != 0 && !runnerScoredOnlyRun) {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_RBI_HIT_BASE_PENDING;
            } else {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_HIT_BASE_PENDING;
            }
        }
        return TRUE;
    }
    return FALSE;
}

// .text:0x0009D140 size:0x234 mapped:0x806DC1D4
void atBatResultsForOuts(void) {
    int tagUpOuts;
    int i;

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.infieldFlyIndicator == INFIELD_FLY_CALLED) {
        tagUpOuts = 0;
        // BUG: leaves out the runner from third.
        for (i = 1; i < 3; i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY && g_Runners[i].outType == OUT_TYPE_WHILE_TAGGING_UP) {
                tagUpOuts++;
            }
        }
        if (tagUpOuts == 2) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_TRIPLE_PLAY;
            return;
        }
        if (tagUpOuts == 1) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_FLY_OUT_DOUBLE_PLAY;
        }
    }

    if (g_BallsStrikesOuts.storedOuts + 3 == g_BallsStrikesOuts.outs && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED) {
        if (g_BallsStrikesOuts.outs == OUTS_PER_HALF_INNING || g_RunningLogic.nOffensivePlayersOnField == 0) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_TRIPLE_PLAY;
            if (storedInningInfo.catches[2].outsDuringPossession == 3 ||
                storedInningInfo.catches[3].outsDuringPossession == 3) {
                storedInningInfo.abResultFinal = DETAILED_RESULT_GROUND_BALL_TRIPLE_PLAY;
                return;
            }
        }
    }

    if (g_BallsStrikesOuts.storedOuts + 2 == g_BallsStrikesOuts.outs && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED) {
        storedInningInfo.abResultTemporary = DETAILED_RESULT_DOUBLE_PLAY;
        if (storedInningInfo.catches[2].fielderIndex == FIELDING_POSITION_FIRST_BASE && storedInningInfo.catches[0].outsDuringPossession == 0 &&
            storedInningInfo.catches[1].outsDuringPossession == 1) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_GROUND_BALL_DOUBLE_PLAY;
        }
        if (storedInningInfo.catches[3].fielderIndex >= 0 && storedInningInfo.catches[2].outsDuringPossession == 2) {
            storedInningInfo.abResultFinal = storedInningInfo.abResultTemporary;
            return;
        }
    }

    if (g_BallsStrikesOuts.storedOuts + 1 == g_BallsStrikesOuts.outs && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED &&
        storedInningInfo.catches[2].fielderIndex == FIELDING_POSITION_FIRST_BASE && storedInningInfo.catches[0].outsDuringPossession == 0) {
        s8 base = storedInningInfo.catches[1].baseStandingOn;
        if (g_Runners[(base + 3) & 3].forcedToAdvanceInd != 0 && base >= 0 && base != COVER_LOCATION_FIRST &&
            storedInningInfo.catches[1].outsDuringPossession == 1 &&
            storedInningInfo.catches[2].outsDuringPossession == 1 && storedInningInfo.catches[2].baseStandingOn == COVER_LOCATION_FIRST) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_FORCE_OUT_AT_OTHER_BASE;
        }
    }
}

// .text:0x0009CE78 size:0x2C8 mapped:0x806DBF0C
void atBatBuntResult(void) {
    BOOL runnerAdvanced;
    int i;

    if (g_RunningLogic.nOffensivePlayersAtStartOfPlay == 1 || g_BallsStrikesOuts.storedOuts == 2) {
        if ((g_Runners[0].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY &&
             g_BallsStrikesOuts.howRunnerReachedBase == REACHED_BASE_TBD) ||
            g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_BUNT_OUT;
            return;
        }
        if (g_Runners[0].forceOutCd == FORCE_OUT_TYPE_NOT_FORCED_TO_ADVANCE) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_BUNT_SINGLE;
        }
        return;
    }

    if (g_Runners[3].runnerStatus != RUNNER_STATUS_NONE && g_Runners[3].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
        if (g_Runners[3].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_SQUEEZE_BUNT_CAUGHT;
            } else {
                storedInningInfo.abResultFinal = DETAILED_RESULT_SQUEEZE_BUNT_SCORED;
            }
            return;
        }
        if (g_Runners[3].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.abResultFinal = DETAILED_RESULT_SQUEEZE_BUNT_OUT_AT_HOME;
        }
        return;
    }

    // BUG: _9E is the runs already in this inning when the play started, so this is never true. The
    // comparison looks reversed: a run scoring on the bunt would make the right side larger.
    if (g_Scores.inningRunsAtStartOfPlay > g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1]) {
        storedInningInfo.abResultTemporary = DETAILED_RESULT_SQUEEZE_BUNT_CAUGHT;
        return;
    }

    if (storedInningInfo.abResultTemporary == DETAILED_RESULT_BUNT_RUNNER_NOT_ADVANCED) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
        storedInningInfo.abResultTemporary = DETAILED_RESULT_BUNT_RUNNER_NOT_ADVANCED;
        return;
    }
    for (i = 1; i < 4; i++) {
        if (g_Runners[i].runnerStatus != RUNNER_STATUS_NONE &&
            g_Runners[i].currentBase == g_Runners[i].startingBase_baseAchieved &&
            g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_BUNT_RUNNER_NOT_ADVANCED;
            return;
        }
    }

    runnerAdvanced = FALSE;
    for (i = 1; i < 4; i++) {
        if ((g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD ||
             g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) &&
            g_Runners[i].currentBase != g_Runners[i].startingBase_baseAchieved) {
            runnerAdvanced = TRUE;
            break;
        }
    }
    if (runnerAdvanced) {
        storedInningInfo.abResultTemporary = DETAILED_RESULT_BUNT_RUNNER_ADVANCED;
    }
}

// .text:0x0009CD90 size:0xE8 mapped:0x806DBE24
void setBatterOutAtBatResult(void) {
    int i;

    if (storedInningInfo.abResultTemporary != DETAILED_RESULT_NONE) {
        return;
    }
    if (g_BallsStrikesOuts.howRunnerReachedBase == REACHED_BASE_FIELDERS_CHOICE_ERROR) {
        storedInningInfo.abResultFinal = DETAILED_RESULT_FIELDERS_CHOICE_ERROR;
        return;
    }
    if (g_Runners[0].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT || g_FieldingLogic.infieldFlyIndicator == INFIELD_FLY_CALLED) {
            if (g_Ball.Hit_VerticalAngle > 0xA0) {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_FLY_OUT;
            } else {
                storedInningInfo.abResultTemporary = DETAILED_RESULT_LINE_OUT;
            }
        } else {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_GROUND_OUT;
        }
    }
    for (i = 1; i < 4; i++) {
        if (g_Runners[i].forceOutCd == FORCE_OUT_TYPE_OUT_ON_FORCE) {
            storedInningInfo.abResultTemporary = DETAILED_RESULT_GROUND_OUT;
        }
    }
}
