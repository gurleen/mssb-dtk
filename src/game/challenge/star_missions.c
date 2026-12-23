#define REP_HEADER_DATA_FN getRepHeaderData_starMissions
#include "game/challenge/star_missions.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "game/stats/at_bat_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/challenge/star_mission_data.h"
#include "game/challenge/scout_state.h"
#include "Dolphin/rand.h"
#include "game/minigame/minigame_models.h"
#include "header_rep_data.h"
#include "HugeAnimStruct.h"
#include "game/ball/ball_visuals.h"
#include "game/hud/match_hud_state.h"
#include "game/stats/result_stats.h"
#include "menus/challenge/challenge_tables.h"

ScoutState scoutState;


#define ACTOR_ENTRIES ((BallModel*)hugeAnimStruct.actorEntries)


// The macro stays where the inline getScoutFlagMax changes registers.
#define SCOUT_FLAG_MAX(t, difficulty_, captain_) ((t)->scoutFlagPointer->flagsRequired[difficulty_][captain_])

// How many scout flags the character needs, for this difficulty and captain.
static inline s8 getScoutFlagMax(ChallengeTrackingStruct* t, u8 difficulty, u8 captain) {
    return t->scoutFlagPointer->flagsRequired[difficulty][captain];
}

#define MISSION_STATUS(tracker, i) g_Challenge.characters[tracker].inGameMissionTracker[i].starMissionStatus
#define MISSION_REQS(ci) (starMissionRequirementsTable[(ci)->requirementRow])

#define MISSION_ADVANCE(tracker, req, i)                                                          \
    MISSION_STATUS(tracker, i)++;                                                                 \
    if (MISSION_STATUS(tracker, i) >= (req)[i].target) {                                          \
        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;               \
    }

static inline void fillRosterCharIDs(s16* ids) {
    s32 i;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        ids[i] = inMemRoster[1][i].stats.CharID;
    }
}

// .text:0x001663AC size:0x9C mapped:0x807A5440
void practice_updatePropModels(void) {
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU || g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_LOAD_PRACTICE_SCREEN) {
        if (hugeAnimStruct.actorCount != 0) {
            BallModel* entry;
            int i;
            for (i = 0; i < hugeAnimStruct.actorCount; i++) {
                entry = &ACTOR_ENTRIES[i];
                if (entry != NULL) {
                    entry->visible = 0;
                }
            }
        }
    } else if (g_Practice.practiceLevel == 4) {
        mm_UpdatePitchingMachine();
    }
}

// .text:0x00165D24 size:0x688 mapped:0x807A4DB8
BOOL decideScoutFlagMission(void) {
    int idx = 0;
    GameControlsStruct* logic = &g_GameLogic;
    ChallengeState* cs = &g_Challenge;
    InMemBatterType* batter = &g_Batter;
    ScoutState* scout = &scoutState;
    InMemRunnerType* runners = g_Runners;
    InMemPitcherType* pitcher = &g_Pitcher;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;

    scout->scoutResult = SCOUT_RESULT_PENDING;
    scout->scoutCountdown = 0;
    if (scout->scoutFlag != 0) {
        if (scout->scoutFlag == 2) {
            scout->scoutMissionID = SCOUT_MISSION_NONE;
            scout->scoutFlag = 0;
            return FALSE;
        }
        switch (scout->scoutMissionID) {
        case SCOUT_MISSION_RETIRE_FLAGGED_BATTER:
        case SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER:
        case SCOUT_MISSION_SCORE_IN_CAPTAIN_DUEL:
        case SCOUT_MISSION_TAKE_THE_LEAD:
        case SCOUT_MISSION_HOLD_SCORELESS_INNING:
            break;
        case SCOUT_MISSION_RETIRE_SIDE_IN_ORDER:
            if (storedInningInfo.nBattersThisInning2 >= 4 ||
                g_Scores.scores[logic->battingTeamIsHome].byInning[g_Scores.Inning - 1] != 0) {
                scout->scoutMissionID = SCOUT_MISSION_NONE;
                scout->scoutFlag = 0;
            }
            break;
        case SCOUT_MISSION_SAC_FLY:
        case SCOUT_MISSION_SQUEEZE_BUNT:
            if (scout->targetRosterID != runners[3].rosterID || g_BallsStrikesOuts.outs == 2) {
                scout->scoutMissionID = SCOUT_MISSION_NONE;
                scout->scoutFlag = 0;
            }
            break;
        case SCOUT_MISSION_STEAL_SECOND_BASE:
            if (scout->targetRosterID != runners[1].rosterID) {
                scout->scoutMissionID = SCOUT_MISSION_NONE;
                scout->scoutFlag = 0;
            }
            break;
        }
        return FALSE;
    }

    scout->scoutMissionID = SCOUT_MISSION_NONE;
    sound_crowd_EffectsStruct.scoutMissionMusicState = 0;
    if (g_d_GameSettings.bJMatchInd == 1) {
        if (shouldScoutMissionBeEnabled(SCOUT_MISSION_WIN_BOWSER_JR_GAME)) {
            scout->scoutMissionID = SCOUT_MISSION_WIN_BOWSER_JR_GAME;
        }
    } else if (logic->teamBatting == g_d_GameSettings.humanTeamNumber) {
        if (g_RunningLogic.nOffensivePlayersOnField >= 2) {
            if (batter->rosterID == g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting] &&
                pitcher->rosterID == g_GameLogic.Team_CaptainRosterLoc[logic->teamFielding]) {
                if (shouldScoutMissionBeEnabled(SCOUT_MISSION_SCORE_IN_CAPTAIN_DUEL)) {
                    scout->scoutMissionID = SCOUT_MISSION_SCORE_IN_CAPTAIN_DUEL;
                }
                goto chosen;
            }
            if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total <
                    g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total &&
                g_Scores.scoreDifference <= 3) {
                if (shouldScoutMissionBeEnabled(SCOUT_MISSION_TAKE_THE_LEAD)) {
                    scout->scoutMissionID = SCOUT_MISSION_TAKE_THE_LEAD;
                }
                goto chosen;
            }
        }
        if ((g_RunningLogic.runnersOnFieldMask & RUNNER_BIT_ON_THIRD) && g_BallsStrikesOuts.outs <= 1) {
            if (g_Batter.characterClass == CHARACTER_CLASS_BALANCED || g_Batter.characterClass == CHARACTER_CLASS_POWER) {
                if (shouldScoutMissionBeEnabled(SCOUT_MISSION_SAC_FLY)) {
                    scout->scoutMissionID = SCOUT_MISSION_SAC_FLY;
                }
                goto chosen;
            }
            if (g_Batter.characterClass == CHARACTER_CLASS_SPEED || g_Batter.characterClass == CHARACTER_CLASS_TECHNIQUE) {
                if (shouldScoutMissionBeEnabled(SCOUT_MISSION_SQUEEZE_BUNT)) {
                    scout->scoutMissionID = SCOUT_MISSION_SQUEEZE_BUNT;
                }
                goto chosen;
            }
        }
        if (g_RunningLogic.runnersOnFieldMask == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST) &&
            inMemRoster[g_GameLogic.teamBatting][runners[1].rosterID].stats.CharacterClass == CHARACTER_CLASS_SPEED) {
            if (shouldScoutMissionBeEnabled(SCOUT_MISSION_STEAL_SECOND_BASE)) {
                scout->scoutMissionID = SCOUT_MISSION_STEAL_SECOND_BASE;
            }
        } else {
            idx = pitcher->charIDForScoutFlagMission;
            if (idx != -1) {
                ChallengeTrackingStruct* t = &cs->characters[idx];
                s8 max = getScoutFlagMax(t, difficulty, captain);
                if (max != 0 && (s8)t->scoutFlagsAchieved < max) {
                    if (shouldScoutMissionBeEnabled(SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER)) {
                        scout->scoutMissionID = SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER;
                    }
                }
            }
        }
    } else if ((logic->teamBatting == g_d_GameSettings.humanTeamNumber) ^ 1) {
        if (g_RunningLogic.nOffensivePlayersOnField >= 3 && g_Scores.scores[g_Scores.halfInning].byInning[g_Scores.Inning - 1] == 0) {
            if (shouldScoutMissionBeEnabled(SCOUT_MISSION_HOLD_SCORELESS_INNING)) {
                scout->scoutMissionID = SCOUT_MISSION_HOLD_SCORELESS_INNING;
            }
        } else if ((g_RunningLogic.runnersOnFieldMask & RUNNER_BIT_ON_FIRST) && g_BallsStrikesOuts.outs <= 1) {
            if (shouldScoutMissionBeEnabled(SCOUT_MISSION_TURN_DOUBLE_PLAY)) {
                scout->scoutMissionID = SCOUT_MISSION_TURN_DOUBLE_PLAY;
            }
        } else if (g_Batter.rosterID == g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting]) {
            if (shouldScoutMissionBeEnabled(SCOUT_MISSION_STRIKE_OUT_CAPTAIN)) {
                scout->scoutMissionID = SCOUT_MISSION_STRIKE_OUT_CAPTAIN;
            }
        } else if (g_Scores.atBatTransitionsThisInning == 1) {
            if (shouldScoutMissionBeEnabled(SCOUT_MISSION_RETIRE_SIDE_IN_ORDER)) {
                scout->scoutMissionID = SCOUT_MISSION_RETIRE_SIDE_IN_ORDER;
            }
        } else {
            idx = batter->charIDForScoutFlagMission;
            if (idx != -1) {
                ChallengeTrackingStruct* t = &cs->characters[idx];
                s8 max = getScoutFlagMax(t, difficulty, captain);
                if (max != 0 && (s8)t->scoutFlagsAchieved < max) {
                    if (shouldScoutMissionBeEnabled(SCOUT_MISSION_RETIRE_FLAGGED_BATTER)) {
                        scout->scoutMissionID = SCOUT_MISSION_RETIRE_FLAGGED_BATTER;
                    }
                }
            }
        }
    }

// One if/else chain in place of the jumps repeats the outer checks and changes the code.
chosen:
    switch (scout->scoutMissionID) {
    case SCOUT_MISSION_SAC_FLY:
        scout->targetRosterID = runners[3].rosterID;
        break;
    case SCOUT_MISSION_SQUEEZE_BUNT:
        scout->targetRosterID = runners[3].rosterID;
        break;
    case SCOUT_MISSION_STEAL_SECOND_BASE:
        scout->targetRosterID = runners[1].rosterID;
        break;
    }

    if (scout->scoutMissionID != SCOUT_MISSION_NONE) {
        clearScoutState();
        if (scout->scoutMissionID == SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER || scout->scoutMissionID == SCOUT_MISSION_RETIRE_FLAGGED_BATTER) {
            assignScoutFlagRewardToTarget();
        } else {
            assignScoutFlagRewardRandom();
        }
        cs->scoutTargetTrackerIdx = idx;
        cs->scoutMissionPending = 1;
        g_MatchHudState[MATCH_HUD_SCOUT_MISSION] = 1;
        g_GameLogic.starChanceState = STAR_CHANCE_STATE_NONE;
        g_MatchHudState[MATCH_HUD_STAR_CHANCE] = HUD_OPEN_STATE_CLOSED;
        resetScoutChanceTier();
        return TRUE;
    }
    return FALSE;
}

// .text:0x001659A0 size:0x384 mapped:0x807A4A34
BOOL shouldScoutMissionBeEnabled(E(int, SCOUT_MISSION) mission) {
    ChallengeState* cs = &g_Challenge;
    ScoutState* scout = &scoutState;
    u8 difficulty = cs->difficulty;
    E(u8, SCOUT_MISSION) kind = scout->scoutMissionID;
    BOOL enabled;
    int roll;
    int chance;

    if (kind == SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER || kind == SCOUT_MISSION_RETIRE_FLAGGED_BATTER) {
        enabled = isScoutTargetFlagAvailable();
    } else {
        enabled = anyScoutFlagIncomplete();
    }
    if (!enabled) {
        return FALSE;
    }
    roll = rand() % 100;
    if (scout->chanceTier == 0) {
        chance = scoutMissionTable[mission].chanceA[difficulty];
    } else {
        chance = scoutMissionTable[mission].chanceB[difficulty];
    }
    if (roll <= chance) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x0016598C size:0x14 mapped:0x807A4A20
void resetScoutChanceTier(void) {
    scoutState.chanceTier = 0;
}

// .text:0x00165978 size:0x14 mapped:0x807A4A0C
void resetScoutChanceTier_duplicate(void) {
    scoutState.chanceTier = 0;
}

// .text:0x001658F0 size:0x88 mapped:0x807A4984
void clearScoutState(void) {
    ScoutState* scout = &scoutState;
    s32 i;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        scout->entries[i].max = 0;
        scout->entries[i].achieved = 0;
        scout->entries[i].amount = 0;
        scout->entries[i].active = 0;
        scout->entries[i].trackerIdx = 0;
        scout->pairs[i].cur = 0;
        scout->pairs[i].max = 0;
    }
}

// .text:0x00164A74 size:0xE7C mapped:0x807A3B08
void scoutFlag_checkMissionSuccess(void) {
    ChallengeState* cs = &g_Challenge;
    ScoutState* scout = &scoutState;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    StoredInningInfo* inning = &storedInningInfo;
    InMemRunnerType* runners = g_Runners;
    int cnt = 0;
    int flag = 0;
    int baseReward = scoutMissionTable[scout->scoutMissionID].reward[0];

    scout->scoutResult = SCOUT_RESULT_FAILED;
    scout->baseReward = baseReward;
    switch (scout->scoutMissionID) {
    case SCOUT_MISSION_NONE:
        break;
    case SCOUT_MISSION_RETIRE_FLAGGED_BATTER:
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
#if VERSION >= VERSION_JP // after a steal or pickoff the mission always goes on in the demos, also when it can no longer succeed
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                scout->scoutFlag = 0;
            } else
#endif
            {
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
        } else if ((g_BallsStrikesOuts.outs > g_BallsStrikesOuts.storedOuts
#if VERSION >= VERSION_JP // in the demos any out counts, not only the batter's
                    && inning->batterResultBase == 0
#endif
                    ) ||
                   g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
            if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT ||
                storedInningInfo.playResultCode == PLAY_RESULT_CODE_FOUL_BUNT_TWO_STRIKES) {
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
                cnt = 1;
            } else {
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
                cnt = 0;
            }
        }
        break;
    case SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER:
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
#if VERSION >= VERSION_JP // after a steal or pickoff the mission always goes on in the demos, also when it can no longer succeed
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutFlag = 0;
            } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                scout->scoutFlag = 0;
            } else
#endif
            {
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
        } else if (g_BallsStrikesOuts.howRunnerReachedBase == REACHED_BASE_ON_HIT || inning->batterResultBase >= 1) {
#if VERSION >= VERSION_US
            if (storedInningInfo.playResultCode == PLAY_RESULT_CODE_NONE && storedInningInfo.runnersTargetedWhileBatterForceable <= 0) {
#elif VERSION >= VERSION_JP
            if (storedInningInfo.runnersTargetedWhileBatterForceable <= 0) {
#else // the demos do not check for a fielder's choice
            {
#endif
                if (inning->tentativeBatterBase == 1) {
                    if (inning->rbisWaitingToBeAddedToScore == 1) {
                        cnt = 1;
                    } else if (inning->rbisWaitingToBeAddedToScore >= 2) {
                        cnt = 2;
                    } else {
                        cnt = 0;
                    }
                } else if (inning->tentativeBatterBase == 2) {
                    cnt = 1;
                } else if (inning->tentativeBatterBase >= 3) {
                    cnt = 2;
                }
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            }
        }
        break;
    case SCOUT_MISSION_SCORE_IN_CAPTAIN_DUEL:
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total > g_Scores.battingTeamScoreAtStartOfPlay ||
            g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN
#if VERSION >= VERSION_JP // the demos do not count a run that is walked in
            || ((g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) &&
                g_RunningLogic.nOffensivePlayersAtStartOfPlay >= 4)
#endif
        ) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING ||
                   (g_BallsStrikesOuts.outs == 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT
#if VERSION >= VERSION_JP // the demos also do this after a steal or pickoff
                    && g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE
#endif
                    )) {
            scout->scoutFlag = 0;
        } else {
            scout->scoutFlag = 1;
            scout->scoutResult = SCOUT_RESULT_PENDING;
        }
        break;
    case SCOUT_MISSION_TAKE_THE_LEAD: {
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total > g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total
#if VERSION >= VERSION_JP // the demos only look at the score as it stands
            || (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && g_Scores.battingTeamScoreAtStartOfPlay + g_RunningLogic.nOffensivePlayersAtStartOfPlay > g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) ||
            ((g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) &&
             g_RunningLogic.nOffensivePlayersAtStartOfPlay >= 4 && g_Scores.battingTeamScoreAtStartOfPlay == g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total)
#endif
        ) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING || (g_BallsStrikesOuts.outs == 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT)) {
            scout->scoutFlag = 0;
        } else {
            scout->scoutFlag = 1;
            scout->scoutResult = SCOUT_RESULT_PENDING;
        }
        break;
    }
    case SCOUT_MISSION_HOLD_SCORELESS_INNING: {
        u8 deadBallReason = g_Ball.deadBallReason;
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total > g_Scores.battingTeamScoreAtStartOfPlay ||
            deadBallReason == DEAD_BALL_REASON_HOME_RUN ||
            (g_RunningLogic.runnersAtStartOfPlayMask == (RUNNER_BIT_BATTER | RUNNER_BIT_ON_FIRST | RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD) && (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH))) {
            scout->scoutFlag = 0;
        } else if ((g_BallsStrikesOuts.outs >= 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT &&
                    g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) ||
                   g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else {
            scout->scoutFlag = 1;
            scout->scoutResult = SCOUT_RESULT_PENDING;
        }
        break;
    }
    case SCOUT_MISSION_TURN_DOUBLE_PLAY:
        if (g_BallsStrikesOuts.outs >= g_BallsStrikesOuts.storedOuts + 2) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
            scout->scoutFlag = 1;
            scout->scoutResult = SCOUT_RESULT_PENDING;
        } else {
            scout->scoutFlag = 0;
        }
        break;
    case SCOUT_MISSION_STRIKE_OUT_CAPTAIN:
        if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
#if VERSION >= VERSION_JP // after a steal or pickoff the mission always goes on in the demos, also when it can no longer succeed
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutFlag = 0;
            } else
#endif
            {
                scout->scoutFlag = 1;
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
        }
        break;
    case SCOUT_MISSION_RETIRE_SIDE_IN_ORDER: {
        int threw;
        if (inning->nBattersThisInning2 == 3) {
            if ((g_BallsStrikesOuts.outs >= 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT &&
                 g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) ||
                g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
                scout->scoutFlag = 0;
                break;
            }
        }
        threw = 0;
        // runnersAtStartOfPlayMask is the runners on base when the play started (RUNNER_BIT_ON_* bits).
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
            if (g_RunningLogic.runnersAtStartOfPlayMask & (RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD)) {
                threw = 1;
            }
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_BALL_DEAD) {
            if (g_RunningLogic.runnersAtStartOfPlayMask & (RUNNER_BIT_ON_SECOND | RUNNER_BIT_ON_THIRD)) {
                threw = 1;
            } else {
                if (g_Runners[1].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[1].baseReachedAtTimeOfThrow >= 2) {
                    threw = 1;
                }
                if (g_Runners[0].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[0].baseReachedAtTimeOfThrow >= 2) {
                    threw = 1;
                }
            }
        }
        if (inning->nBattersThisInning2 == 3 && g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_NONE) {
            scout->scoutFlag = 0;
        } else if (g_Scores.battingTeamScoreAtStartOfPlay < g_Scores.scores[g_GameLogic.battingTeamIsHome].total) {
            scout->scoutFlag = 0;
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN || threw != 0) {
            scout->scoutFlag = 0;
        } else {
            scout->scoutFlag = 1;
            scout->scoutResult = SCOUT_RESULT_PENDING;
        }
        break;
    }
    case SCOUT_MISSION_SAC_FLY:
        if (inning->playResultCode == PLAY_RESULT_CODE_SAC_FLY_SCORED) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
#if VERSION >= VERSION_JP // after a steal or pickoff the mission always goes on in the demos, also when it can no longer succeed
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutFlag = 0;
            } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                scout->scoutFlag = 0;
            } else
#endif
            {
                scout->scoutFlag = 1;
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
        } else {
            scout->scoutFlag = 0;
        }
        break;
    case SCOUT_MISSION_SQUEEZE_BUNT:
        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total > g_Scores.battingTeamScoreAtStartOfPlay) {
            if (runners[3].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                if (g_Ball.buntInd != 0) {
                    flag = 1;
                }
            }
        }
        if (flag != 0) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
#if VERSION >= VERSION_JP // after a steal or pickoff the mission always goes on in the demos, also when it can no longer succeed
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutFlag = 0;
            } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                scout->scoutFlag = 0;
            } else if (runners[3].runnerStatus != RUNNER_STATUS_ON_FIELD) {
                scout->scoutFlag = 0;
            } else
#endif
            {
                scout->scoutFlag = 1;
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
        } else {
            scout->scoutFlag = 0;
        }
        break;
    case SCOUT_MISSION_STEAL_SECOND_BASE: {
        u8 runnerStatus;
        u8 fl = g_FieldingLogic.liveBallReason;
#if VERSION >= VERSION_JP // in the demos a steal during a pickoff does not count
        if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF ||
            g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_STEAL) {
#else
        if (fl == PICKOFF_STEAL_CODE_STEAL) {
#endif
            runnerStatus = runners[1].runnerStatus;
            if (runnerStatus == RUNNER_STATUS_ON_FIELD || runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                if (runners[1].currentBase > 1) {
                    flag = 1;
                }
            }
            if (runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                flag = 2;
            }
        }
        if (flag == 2) {
            scout->scoutResult = SCOUT_RESULT_FAILED;
            scout->scoutFlag = 0;
        } else if (flag != 0) {
            scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            scout->scoutFlag = 0;
        } else if (fl != PICKOFF_STEAL_CODE_NONE) {
#if VERSION >= VERSION_JP // after a steal or pickoff the mission always goes on in the demos, also when it can no longer succeed
            if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
                scout->scoutFlag = 0;
            } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                scout->scoutFlag = 0;
            } else
#endif
            {
                scout->scoutFlag = 1;
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
        } else {
            scout->scoutFlag = 0;
        }
        break;
    }
    case SCOUT_MISSION_WIN_BOWSER_JR_GAME:
        if (g_GameLogic.EventTriggers_EndOfGame != 0) {
            if ((g_GameLogic.homeTeamInd ^ (g_Scores.winnerCd == g_d_GameSettings.humanTeamNumber)) != 0
#if VERSION >= VERSION_JP // the demos do not check for a tie
                && g_Scores.winnerCd != WINNER_CD_TIE
#endif
            ) {
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            } else {
                scout->scoutResult = SCOUT_RESULT_FAILED;
            }
            scout->scoutFlag = 0;
#if VERSION >= VERSION_JP // the demos only look ahead to a home run that ends the game
        } else if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0) {
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN &&
                g_Scores.battingTeamScoreAtStartOfPlay + g_RunningLogic.nOffensivePlayersAtStartOfPlay >
                    g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
                if (g_GameLogic.teamBatting == g_d_GameSettings.humanTeamNumber) {
                    scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
                }
                scout->scoutFlag = 0;
            } else if (g_BallsStrikesOuts.outs >= 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                if ((g_Scores.scores[1].total > g_Scores.scores[0].total &&
                     scoutState.humanTeam == g_GameLogic.teamBatting) ||
                    (g_Scores.scores[1].total < g_Scores.scores[0].total &&
                     scoutState.humanTeam == g_GameLogic.teamFielding)) {
                    scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
                }
                scout->scoutFlag = 0;
            } else if (g_RunningLogic.nOffensivePlayersOnField == 4 &&
                       (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH)) {
                if (g_Scores.scores[1].total == g_Scores.scores[0].total) {
                    if (g_GameLogic.teamBatting == g_d_GameSettings.humanTeamNumber) {
                        scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
                    }
                    scout->scoutFlag = 0;
                } else {
                    scout->scoutFlag = 1;
                    scout->scoutResult = SCOUT_RESULT_PENDING;
                }
            } else {
                scout->scoutFlag = 1;
                scout->scoutResult = SCOUT_RESULT_PENDING;
            }
#else
        } else if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && g_Scores.Inning >= g_Scores.inningLimit &&
                   g_Scores.halfInning != 0 &&
                   g_Scores.battingTeamScoreAtStartOfPlay + g_RunningLogic.nOffensivePlayersAtStartOfPlay >
                       g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
            if (g_GameLogic.teamBatting == g_d_GameSettings.humanTeamNumber) {
                scout->scoutResult = SCOUT_RESULT_SUCCEEDED;
            }
#endif
        } else {
            scout->scoutFlag = 1;
            scout->scoutResult = SCOUT_RESULT_PENDING;
        }
        break;
    }

    if (scout->scoutResult == SCOUT_RESULT_SUCCEEDED) {
        if (scout->scoutMissionID == SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER || scout->scoutMissionID == SCOUT_MISSION_RETIRE_FLAGGED_BATTER) {
            ChallengeTrackingStruct* t = &cs->characters[cs->scoutTargetTrackerIdx];
            int reward = scoutMissionTable[scout->scoutMissionID].reward[cnt];
            int i;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (scout->entries[i].active == 1) {
                    scout->entries[i].amount = reward;
                }
            }
            t->scoutFlagsAchieved += reward;
            if ((s8)t->scoutFlagsAchieved > getScoutFlagMax(t, difficulty, captain)) {
                t->scoutFlagsAchieved = getScoutFlagMax(t, difficulty, captain);
            }
        } else {
            applyScoutFlagRewards();
        }
    }
}

// .text:0x00164664 size:0x410 mapped:0x807A36F8
void awardScoutFlagsSequential(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ScoutMission* missions = scoutMissionTable;
    ChallengeState* cs = &g_Challenge;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    int k;
    int amount;
    BOOL enabled;

    amount = missions[scoutState.scoutMissionID].reward[0];
    fillRosterCharIDs(ids);
    k = 0;
    enabled = anyScoutFlagIncomplete();
    if (amount > 0 && enabled) {
        while (amount > 0) {
            if (ids[k] != -1) {
                ChallengeTrackingStruct* t = &cs->characters[ids[k]];
                s8 max = SCOUT_FLAG_MAX(t, difficulty, captain);
                if (max != 0 && (s8)t->scoutFlagsAchieved < max) {
                    t->scoutFlagsAchieved++;
                    amount--;
                }
            }
            k = (k + 1) % PLAYERS_PER_TEAM;
            if (!anyScoutFlagIncomplete()) {
                break;
            }
        }
    }
}

// .text:0x00164554 size:0x110 mapped:0x807A35E8
void applyScoutFlagRewards(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ChallengeState* cs = &g_Challenge;
    ScoutState* scout = &scoutState;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    int i;

    fillRosterCharIDs(ids);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ids[i] != -1 && scout->entries[i].active == 1) {
            ChallengeTrackingStruct* t = &cs->characters[ids[i]];
            if (SCOUT_FLAG_MAX(t, difficulty, captain) != 0) {
                t->scoutFlagsAchieved += scout->entries[i].amount;
                if ((s8)t->scoutFlagsAchieved > SCOUT_FLAG_MAX(t, difficulty, captain)) {
                    t->scoutFlagsAchieved = SCOUT_FLAG_MAX(t, difficulty, captain);
                }
            }
        }
    }
}

// .text:0x0016440C size:0x148 mapped:0x807A34A0
void assignScoutFlagRewardToTarget(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ScoutState* scout = &scoutState;
    ScoutMission* missions = scoutMissionTable;
    ChallengeState* cs = &g_Challenge;
    InMemBatterType* batter = &g_Batter;
    InMemPitcherType* pitcher = &g_Pitcher;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    int amount;
    int cid;
    s32 i;
    s8 max;
    ChallengeTrackingStruct* t;

    amount = missions[scout->scoutMissionID].reward[0];
    fillRosterCharIDs(ids);
    if (scout->scoutMissionID == SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER) {
        cid = pitcher->charID;
    } else if (scout->scoutMissionID == SCOUT_MISSION_RETIRE_FLAGGED_BATTER) {
        cid = batter->charID;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cid == ids[i]) {
            t = &cs->characters[ids[i]];
            max = SCOUT_FLAG_MAX(t, difficulty, captain);
            if (max != 0) {
                scout->entries[i].max = max;
                scout->entries[i].achieved = t->scoutFlagsAchieved;
                scout->entries[i].amount = amount;
                amount = 0;
                scout->entries[i].active = 1;
                scout->entries[i].trackerIdx = ids[i];
            }
        }
    }
}

// .text:0x00163E94 size:0x578 mapped:0x807A2F28
void assignScoutFlagRewardRandom(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ScoutMission* missions = scoutMissionTable;
    ChallengeState* cs = &g_Challenge;
    ScoutState* scout = &scoutState;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    int k;
    int amount;
    BOOL enabled;

    amount = missions[scout->scoutMissionID].reward[0];
    fillRosterCharIDs(ids);
    snapshotScoutFlagProgress();
    k = rand() % PLAYERS_PER_TEAM;
    enabled = anyScoutFlagIncomplete();
    if (amount > 0 && enabled) {
        while (amount > 0) {
            if (ids[k] != -1) {
                ScoutPair* pair = &scout->pairs[k];
                ChallengeTrackingStruct* t = &cs->characters[ids[k]];
                if (pair->max != 0 && pair->cur < pair->max) {
                    scout->entries[k].max = getScoutFlagMax(t, difficulty, captain);
                    scout->entries[k].achieved = t->scoutFlagsAchieved;
                    scout->entries[k].amount++;
                    scout->entries[k].active = 1;
                    scout->entries[k].trackerIdx = ids[k];
                    amount--;
                    pair->cur++;
                }
            }
            k = (k + 1) % PLAYERS_PER_TEAM;
            if (!anyScoutPairIncomplete()) {
                break;
            }
        }
    }
}

// .text:0x00163D34 size:0x160 mapped:0x807A2DC8
void snapshotScoutFlagProgress(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ChallengeState* cs = &g_Challenge;
    ScoutState* scout = &scoutState;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    s32 i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        ids[i] = inMemRoster[1][i].stats.CharID;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ids[i] != -1) {
            ChallengeTrackingStruct* t = &cs->characters[ids[i]];
            if (getScoutFlagMax(t, difficulty, captain) != 0) {
                scout->pairs[i].cur = t->scoutFlagsAchieved;
                scout->pairs[i].max = getScoutFlagMax(t, difficulty, captain);
            }
        }
    }
}

// .text:0x00163BD4 size:0x160 mapped:0x807A2C68
BOOL anyScoutFlagIncomplete(void) {
    ChallengeState* cs = &g_Challenge;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    s16 ids[PLAYERS_PER_TEAM];
    s32 i;
    ChallengeTrackingStruct* t;
    BOOL found;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        ids[i] = inMemRoster[1][i].stats.CharID;
    }
    found = FALSE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ids[i] != -1) {
            t = &cs->characters[ids[i]];
            if (getScoutFlagMax(t, difficulty, captain) != 0 &&
                (s8)t->scoutFlagsAchieved < getScoutFlagMax(t, difficulty, captain)) {
                found = TRUE;
            }
        }
    }
    return found;
}

// .text:0x00163A7C size:0x158 mapped:0x807A2B10
BOOL isScoutTargetFlagAvailable(void) {
    ChallengeState* cs = &g_Challenge;
    ScoutState* scout = &scoutState;
    u8 captain = cs->captain;
    u8 difficulty = cs->difficulty;
    InMemBatterType* batter = &g_Batter;
    InMemPitcherType* pitcher = &g_Pitcher;
    s16 ids[PLAYERS_PER_TEAM];
    s32 i;
    BOOL found;
    s32 cid;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        ids[i] = inMemRoster[1][i].stats.CharID;
    }
    if (scout->scoutMissionID == SCOUT_MISSION_REACH_BASE_VS_FLAGGED_PITCHER) {
        cid = pitcher->charID;
    } else if (scout->scoutMissionID == SCOUT_MISSION_RETIRE_FLAGGED_BATTER) {
        cid = batter->charID;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cid == ids[i] && getScoutFlagMax(&cs->characters[ids[i]], difficulty, captain) != 0) {
            found = TRUE;
        }
    }
    return found;
}

// .text:0x00163948 size:0x134 mapped:0x807A29DC
BOOL anyScoutPairIncomplete(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ScoutState* scout = &scoutState;
    BOOL found;
    s32 i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        ids[i] = inMemRoster[1][i].stats.CharID;
    }
    found = FALSE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ids[i] != -1) {
            ScoutPair* pair = &scout->pairs[i];
            if (pair->max != 0 && pair->cur < pair->max) {
                found = TRUE;
            }
        }
    }
    return found;
}

// .text:0x001637EC size:0x15C mapped:0x807A2880
void recruitWholeTeamAfterMercy(void) {
    s16 ids[PLAYERS_PER_TEAM];
    ChallengeState* cs = &g_Challenge;
    u8 difficulty;
    u8 captain;
    s8 max;
    int i;
    ChallengeTrackingStruct* t;

    captain = cs->captain;
    difficulty = cs->difficulty;

    fillRosterCharIDs(ids);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ids[i] != -1) {
            t = &cs->characters[ids[i]];
            max = SCOUT_FLAG_MAX(t, difficulty, captain);
            if (max != 0 && (s8)t->scoutFlagsAchieved < max) {
                t->scoutFlagsAchieved = max;
            }
        }
    }
}

#if VERSION < VERSION_JP // only the demos have these two tasks. Nothing starts them. Each waits ten seconds and ends
typedef struct DemoWaitTask {
    /*0x00*/ u8 _00[0x18]; // the task's own fields, DrawingSceneStruct
    /*0x18*/ s16 framesLeft;
    /*0x1A*/ u8 _1A[8];
    /*0x22*/ s16 state;
} DemoWaitTask;

// Goes through all characters and does nothing. What it was for is unknown.
static inline void visitCharacters(void) {
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
    }
}

void fn_3_160A1C(void) {
    DemoWaitTask* task = (DemoWaitTask*)currentDrawingItem;
    s16 charIDs[PLAYERS_PER_TEAM];

    switch (task->state) {
    case 0:
        task->state = 1;
        task->framesLeft = 600;
        break;
    case 1:
        if (task->framesLeft-- == 0) {
            task->state = 2;
        }
        fillRosterCharIDs(charIDs); // and nothing uses them
        break;
    case 2:
        removeCurrentDrawingItem();
        task->state = 0;
        break;
    }
}

void fn_3_160964(void) {
    DemoWaitTask* task = (DemoWaitTask*)currentDrawingItem;

    switch (task->state) {
    case 0:
        task->state = 1;
        task->framesLeft = 600;
        break;
    case 1:
        if (task->framesLeft-- == 0) {
            task->state = 2;
        }
        visitCharacters();
        break;
    case 2:
        removeCurrentDrawingItem();
        task->state = 0;
        break;
    }
}
#endif

// .text:0x00162D54 size:0xA98 mapped:0x807A1DE8
void starMissionsWholeGame(void) {
    s32 i;
    s32 p;
    s32 slot = scoutState.humanTeam ^ g_GameLogic.homeTeamInd;
    s32 tracker;
    s32 starter;
    s32 type;
    s16 flags;
    StarMissionRequirement* req;

    if (g_d_GameSettings.bJMatchInd != 1) {
        if (storedInningInfo.pitchersUsed[slot] == 1) {
            starter = StatsScreenScores.pitcherLog[scoutState.humanTeam][0].pitcher;
            tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][starter].stats.CharID].trackerIdx;
            req = MISSION_REQS(&characterStaticIndexes[tracker]);
            for (p = 0; p < STAR_MISSIONS_PER_CHARACTER; p++) {
                if (MISSION_STATUS(tracker, p) >= 0) {
                    type = req[p].type;
                    if (type == STAR_MISSION_TYPE_NO_HITTER) {
                        if (storedInningInfo.noHitterTracker[slot] == NO_HITTER_STATE_PERFECT) {
                            MISSION_STATUS(tracker, p) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                        }
                    } else if (type == STAR_MISSION_TYPE_SHUTOUT || type == STAR_MISSION_TYPE_SHUTOUT_AGAINST_CAPTAIN) {
                        if (PitcherStats_P1_P2[scoutState.humanTeam][starter].shutouts != 0) {
                            if (type == STAR_MISSION_TYPE_SHUTOUT_AGAINST_CAPTAIN) {
                                if (req[p].target ==
                                    characterStaticIndexes[Static_Stats_Tables.captainSelectedID[1]].requirementRow) {
                                    MISSION_STATUS(tracker, p) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                                }
                            } else {
                                MISSION_STATUS(tracker, p) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                            }
                        }
                    } else if (type == STAR_MISSION_TYPE_COMPLETE_GAME) {
                        MISSION_STATUS(tracker, p) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                    }
                }
            }
        }

        for (p = 0; p < PLAYERS_PER_TEAM; p++) {
            tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][p].stats.CharID].trackerIdx;
            req = MISSION_REQS(&characterStaticIndexes[tracker]);
            for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
                if (MISSION_STATUS(tracker, i) >= 0) {
                    if (req[i].type == STAR_MISSION_TYPE_BATTING_AVERAGE &&
                        BatterStats_P1_P2[scoutState.humanTeam][p].AtBats != 0) {
                        if ((BatterStats_P1_P2[scoutState.humanTeam][p].Hits * 10) /
                            BatterStats_P1_P2[scoutState.humanTeam][p].AtBats >= req[i].target) {
                            MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                        }
                    }
                    if (req[i].type == STAR_MISSION_TYPE_NO_STRIKEOUTS &&
                        BatterStats_P1_P2[scoutState.humanTeam][p].Strikeouts == 0) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                    }
#if VERSION < VERSION_JP // the demos check the home run with a teammate here, not at each home run
                    // BUG: looks up the player with the number of the mission, not every player of the team.
                    if (req[i].type == STAR_MISSION_TYPE_HOME_RUN_WITH_TEAMMATE &&
                        BatterStats_P1_P2[scoutState.humanTeam][p].HomeRuns != 0) {
                        s32 j;
                        StarMissionRequirement* mreq = &req[i];

                        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                            if (mreq->target ==
                                    characterStaticIndexes[inMemRoster[scoutState.humanTeam][i].stats.CharID]
                                        .requirementRow &&
                                BatterStats_P1_P2[scoutState.humanTeam][i].HomeRuns != 0) {
                                MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                                break;
                            }
                        }
                    }
#endif
                }
            }
        }

        if (g_Scores.winnerCd == slot) {
            u8 row = characterStaticIndexes[StatsScreenScores.mvpCharID].requirementRow;
            s32 mvp = characterStaticIndexes[StatsScreenScores.mvpCharID].trackerIdx;

            for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
                if (MISSION_STATUS(mvp, i) >= 0 && starMissionRequirementsTable[row][i].type == STAR_MISSION_TYPE_WIN_AS_MVP) {
                    MISSION_STATUS(mvp, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
#if VERSION < VERSION_JP // the demos stop at the first one
                    break;
#endif
                }
            }
            for (p = 0; p < PLAYERS_PER_TEAM; p++) {
                tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][p].stats.CharID].trackerIdx;
                req = MISSION_REQS(&characterStaticIndexes[tracker]);
                for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
                    if (MISSION_STATUS(tracker, i) >= 0 && req[i].type == STAR_MISSION_TYPE_WIN_AT_STADIUM &&
                        g_d_GameSettings.StadiumID == req[i].target) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                    }
                }
            }
        } else {
            for (p = 0; p < PLAYERS_PER_TEAM; p++) {
                tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][p].stats.CharID].trackerIdx;
                req = MISSION_REQS(&characterStaticIndexes[tracker]);
                for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
                    if (MISSION_STATUS(tracker, i) == STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY &&
                        (req[i].flags & STAR_MISSION_FLAG_REQUIRES_WIN)) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                    }
                }
            }
        }
    }

    for (p = 0; p < PLAYERS_PER_TEAM; p++) {
        tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][p].stats.CharID].trackerIdx;
        req = MISSION_REQS(&characterStaticIndexes[tracker]);
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) == STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY) {
                flags = req[i].flags;
                if (flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_1) {
                    if (g_d_GameSettings.challengeDifficulty < 1) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                    }
                } else if (flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_2) {
                    if (g_d_GameSettings.challengeDifficulty < 2) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                    }
                } else if (flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_3) {
                    if (g_d_GameSettings.challengeDifficulty < 3) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                    }
                }
            }
        }
    }

    for (p = 0; p < PLAYERS_PER_TEAM; p++) {
        tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][p].stats.CharID].trackerIdx;
        req = MISSION_REQS(&characterStaticIndexes[tracker]);
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) == STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY) {
#if VERSION >= VERSION_JP // the demos ask whether this is Bowser's last match, not for the place on the map
                if ((req[i].flags & STAR_MISSION_FLAG_BOWSER_UNLOCK) && Static_Stats_Tables.captainSelectedID[1] != CHAR_ID_BOWSER &&
                    g_Challenge.currentNode != CHALLENGE_MAP_NODE_BOWSER_CAPTAIN) {
#else
                if ((req[i].flags & STAR_MISSION_FLAG_BOWSER_UNLOCK) && g_Challenge.finalBowserMatch == 0 &&
                    g_Challenge.finalBowserMatchPlayed == 0 && Static_Stats_Tables.captainSelectedID[1] != CHAR_ID_BOWSER) {
#endif
                    MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                }
            }
        }
    }

    for (p = 0; p < NUM_CHOOSABLE_CHARACTERS; p++) {
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(p, i) <= -1) {
                MISSION_STATUS(p, i) = STAR_MISSION_TRACKING_COMPLETED_SAVED;
            } else {
                MISSION_STATUS(p, i) = STAR_MISSION_TRACKING_NOT_COMPLETED;
            }
        }
    }
}

// .text:0x0016230C size:0xA48 mapped:0x807A13A0
void starMissionsOffensive_StarChange_DoublePlay(int result, int rbis) {
    ScoutState* scout = &scoutState;
    s32 i;
    s32 f;
    s32 k;
    s32 j;
    s32 tracker;
    s32 flags;
#if VERSION >= VERSION_JP // the demos do without them
    s32 count;
    s32 team;
#endif
    StarMissionRequirement* mreq;
    StarMissionRequirement* req;
    BOOL done;

    if (scout->humanTeam == g_GameLogic.teamFielding) {
        tracker = characterStaticIndexes[g_Pitcher.charID].trackerIdx;
        req = MISSION_REQS(&characterStaticIndexes[g_Pitcher.charID]);
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                mreq = &req[i];
                done = FALSE;
                if (mreq->type == STAR_MISSION_TYPE_STAR_CHANCES) {
                    if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_WON_BY_FIELDING_TEAM
#if VERSION < VERSION_JP // the demos count a stadium star for the fielding team, not for the batting team
                        || g_GameLogic.stadiumStarObtained != 0
#endif
                    ) {
                        MISSION_ADVANCE(tracker, req, i);
                    }
                } else {
                    for (k = STAR_MISSION_TYPE_STRIKE_OUT_BATTER; k <= STAR_MISSION_TYPE_CHARGE_PITCHES; k++) {
                        if (mreq->type == k) {
                            switch (k) {
                            case STAR_MISSION_TYPE_STRIKE_OUT_BATTER:
                                if (result == AT_BAT_RESULT_STRIKEOUT && mreq->target ==
                                    characterStaticIndexes[g_Batter.charID].requirementRow) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_HIT_BATTER_WITH_PITCH:
                                if (result == AT_BAT_RESULT_HIT_BY_PITCH && mreq->target ==
                                    characterStaticIndexes[g_Batter.charID].requirementRow) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_STRIKEOUTS:
                                if (result == AT_BAT_RESULT_STRIKEOUT) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            }
                            if (done) {
                                MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                            }
                        }
                    }
                }
            }
        }

        for (f = 0; f < PLAYERS_PER_TEAM; f++) {
            tracker = characterStaticIndexes[g_Fielders[f].CharID].trackerIdx;
            req = MISSION_REQS(&characterStaticIndexes[g_Fielders[f].CharID]);
            for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
                if (MISSION_STATUS(tracker, i) >= 0 && req[i].type == STAR_MISSION_TYPE_DOUBLE_PLAY_WITH &&
#if VERSION >= VERSION_JP // the demos go by the result of the play, not by the number of outs
                    g_BallsStrikesOuts.storedOuts + 2 <= g_BallsStrikesOuts.outs) {
#else
                    (storedInningInfo.abResultTemporary == DETAILED_RESULT_GROUND_BALL_TRIPLE_PLAY ||
                     storedInningInfo.abResultTemporary == DETAILED_RESULT_TRIPLE_PLAY ||
                     storedInningInfo.abResultTemporary == DETAILED_RESULT_GROUND_BALL_DOUBLE_PLAY ||
                     storedInningInfo.abResultTemporary == DETAILED_RESULT_DOUBLE_PLAY ||
                     storedInningInfo.abResultTemporary == DETAILED_RESULT_FLY_OUT_DOUBLE_PLAY || storedInningInfo.abResultTemporary == DETAILED_RESULT_UNUSED_1B)) {
#endif
                    mreq = &req[i];
                    for (j = 0, flags = 0; j < DEMO_VALUE(3, 5); j++) {
                        s8 who = storedInningInfo.catches[j].fielderIndex;
                        if (who >= 0) {
                            if (who == f) {
                                flags |= 1;
                            } else if (mreq->target ==
                                       characterStaticIndexes[g_Fielders[who].CharID].requirementRow) {
                                flags |= 0x10;
                            }
                            if (j == 1 && storedInningInfo.catches[j].outsDuringPossession == 2) {
                                break;
                            }
                        }
                    }
                    if (flags == 0x11) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                    }
                }
            }
        }
    }

    if (scout->humanTeam == g_GameLogic.teamBatting) {
        tracker = characterStaticIndexes[g_Batter.charID].trackerIdx;
        req = MISSION_REQS(&characterStaticIndexes[g_Batter.charID]);
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                mreq = &req[i];
                done = FALSE;
                if (mreq->type == STAR_MISSION_TYPE_STAR_CHANCES) {
                    if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_WON_BY_BATTING_TEAM
#if VERSION >= VERSION_JP // the demos count a stadium star for the fielding team, not for the batting team
                        || g_GameLogic.stadiumStarObtained != 0
#endif
                    ) {
                        MISSION_ADVANCE(tracker, req, i);
                    }
                } else {
#if VERSION >= VERSION_JP // the demos check the home run with a teammate after the game
                    team = scout->humanTeam;
#endif
                    for (k = STAR_MISSION_TYPE_HOME_RUN_IN_INNING; k <= STAR_MISSION_TYPE_FIELD_BALLS; k++) {
                        if (mreq->type == k) {
                            switch (k) {
                            case STAR_MISSION_TYPE_HOME_RUN_IN_INNING:
                                if (result == AT_BAT_RESULT_HOME_RUN && g_Scores.Inning == mreq->target) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_HOME_RUN_WITH_RBIS:
                                if (result == AT_BAT_RESULT_HOME_RUN && rbis >= mreq->target) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_HIT_AT_LEAST_BASES:
                                if (result >= AT_BAT_RESULT_SINGLE - 1 + mreq->target && result <= AT_BAT_RESULT_HOME_RUN) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_HIT_OFF_PITCHER:
                                if (result >= AT_BAT_RESULT_SINGLE && result <= AT_BAT_RESULT_HOME_RUN &&
                                    g_Pitcher.charID == mreq->target) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_HOME_RUN_OFF_PITCHER:
                                if (result == AT_BAT_RESULT_HOME_RUN && mreq->target ==
                                    characterStaticIndexes[g_Pitcher.charID].requirementRow) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_RBI_OFF_PITCHER:
                                if (rbis != 0 && mreq->target ==
                                    characterStaticIndexes[g_Pitcher.charID].requirementRow) {
                                    done = TRUE;
                                }
                                break;
                            case STAR_MISSION_TYPE_HITS:
                                if (result >= AT_BAT_RESULT_SINGLE && result <= AT_BAT_RESULT_HOME_RUN) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            case STAR_MISSION_TYPE_BUNTS:
                            case STAR_MISSION_TYPE_BUNT_FORCES_IN_RUN:
                                if (result == AT_BAT_RESULT_BUNT) {
                                    if (k == STAR_MISSION_TYPE_BUNT_FORCES_IN_RUN) {
                                        if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total >
                                                g_Scores.battingTeamScoreAtStartOfPlay &&
                                            g_Runners[3].runnerStatus != RUNNER_STATUS_NONE &&
                                            g_Runners[3].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                                            MISSION_STATUS(tracker, i)++;
                                            if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                                done = TRUE;
                                            }
                                        }
                                    } else {
                                        MISSION_STATUS(tracker, i)++;
                                        if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                            done = TRUE;
                                        }
                                    }
                                }
                                break;
                            case STAR_MISSION_TYPE_RBIS:
                                if (rbis != 0) {
                                    MISSION_STATUS(tracker, i) += rbis;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            case STAR_MISSION_TYPE_HOME_RUNS:
                                if (result == AT_BAT_RESULT_HOME_RUN) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
#if VERSION >= VERSION_JP // the demos check this one after the game
                            case STAR_MISSION_TYPE_HOME_RUN_WITH_TEAMMATE:
                                if (result == AT_BAT_RESULT_HOME_RUN) {
                                    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                                        if (mreq->target ==
                                                characterStaticIndexes[inMemRoster[team][j].stats.CharID]
                                                    .requirementRow &&
                                            BatterStats_P1_P2[team][j].HomeRuns != 0) {
                                            MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                                            break;
                                        }
                                    }
                                }
                                break;
#endif
                            case STAR_MISSION_TYPE_STAR_SWING_RBIS:
                                if (g_Ball.currentStarSwing2 != 0 && rbis != 0) {
                                    MISSION_STATUS(tracker, i) += rbis;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            case STAR_MISSION_TYPE_CHARGE_HITS:
                                if (result >= AT_BAT_RESULT_SINGLE && result <= AT_BAT_RESULT_HOME_RUN &&
                                    g_Batter.hitGeneralType == BAT_CONTACT_TYPE_CHARGE
#if VERSION >= VERSION_JP // the demos count any charge, and star swings too
                                    && g_Batter.chargeUp >= 1.0f &&
                                    g_Batter.nonCaptainStarSwingActivated == REGULAR_STAR_SWING_NONE
#endif
                                ) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            case STAR_MISSION_TYPE_HOME_RUN_WITH_DIDDY_AND_DIXIE_ON_BASE:
                                if (result == AT_BAT_RESULT_HOME_RUN) {
#if VERSION >= VERSION_JP // in the demos one of the two is enough
                                    count = 0;
#endif
                                    for (j = 1; j < NUM_BASES; j++) {
                                        if (g_Runners[j].runnerStatus != RUNNER_STATUS_NONE &&
                                            (g_Runners[j].charID == CHAR_ID_DIDDY ||
                                             g_Runners[j].charID == CHAR_ID_DIXIE)) {
#if VERSION >= VERSION_JP // in the demos one of the two is enough
                                            count++;
#else
                                            done = TRUE;
                                            break;
#endif
                                        }
                                    }
#if VERSION >= VERSION_JP // in the demos one of the two is enough
                                    if (count == 2) {
                                        done = TRUE;
                                    }
#endif
                                }
                                break;
                            case STAR_MISSION_TYPE_BUNT_HITS:
                                if (result >= AT_BAT_RESULT_SINGLE && result <= AT_BAT_RESULT_HOME_RUN &&
                                    g_Batter.hitGeneralType == BAT_CONTACT_TYPE_BUNT) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            }
                            if (done) {
                                MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                            }
                        }
                    }
                }
            }
        }

#if VERSION >= VERSION_JP // the demos check this one after the game
        if (result == AT_BAT_RESULT_HOME_RUN) {
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                tracker = characterStaticIndexes[inMemRoster[scoutState.humanTeam][j].stats.CharID].trackerIdx;
                req = MISSION_REQS(&characterStaticIndexes[inMemRoster[scoutState.humanTeam][j].stats.CharID]);
                for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
                    if (MISSION_STATUS(tracker, i) >= 0 && req[i].type == STAR_MISSION_TYPE_HOME_RUN_WITH_TEAMMATE &&
                        req[i].target == characterStaticIndexes[g_Batter.charID].requirementRow &&
                        BatterStats_P1_P2[scoutState.humanTeam][j].HomeRuns != 0) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                    }
                }
            }
        }
#endif
    }
}

// .text:0x00162080 size:0x28C mapped:0x807A1114
void challenge_postPitchStarMissionTracking(void) {
    ScoutState* scout = &scoutState;
    int i;
    int k;
    int tracker;
    StarMissionRequirement* mreq;
    StarMissionRequirement* req;
    BOOL done;

    if (scout->humanTeam == g_GameLogic.teamFielding) {
        tracker = characterStaticIndexes[g_Pitcher.charID].trackerIdx;
        req = MISSION_REQS(&characterStaticIndexes[g_Pitcher.charID]);
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                mreq = &req[i];
                done = FALSE;
                if (mreq->type == STAR_MISSION_TYPE_STAR_PITCH_AND_STAR_SWING) {
                    if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
                        MISSION_STATUS(tracker, i) |= 1;
                        if (MISSION_STATUS(tracker, i) == 0x11) {
                            MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                        }
                    }
                } else {
                    for (k = STAR_MISSION_TYPE_STRIKE_OUT_BATTER; k <= STAR_MISSION_TYPE_CHARGE_PITCHES; k++) {
                        if (mreq->type == k) {
                            switch (k) {
                            case STAR_MISSION_TYPE_STAR_PITCHES:
                                if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            case STAR_MISSION_TYPE_CHARGE_PITCHES:
                                if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT) {
                                    MISSION_STATUS(tracker, i)++;
                                    if (MISSION_STATUS(tracker, i) >= mreq->target) {
                                        done = TRUE;
                                    }
                                }
                                break;
                            }
                            if (done) {
                                MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                            }
                        }
                    }
                }
            }
        }
    }

    if (scout->humanTeam == g_GameLogic.teamBatting) {
        tracker = characterStaticIndexes[g_Batter.charID].trackerIdx;
        req = MISSION_REQS(&characterStaticIndexes[g_Batter.charID]);
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                if (req[i].type == STAR_MISSION_TYPE_STAR_PITCH_AND_STAR_SWING && g_Ball.currentStarSwing2 != 0) {
                    MISSION_STATUS(tracker, i) |= 0x10;
                    if (MISSION_STATUS(tracker, i) == 0x11) {
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                    }
                }
#if VERSION >= VERSION_JP // the demos count star chances only at the end of the at-bat
                if (req[i].type == STAR_MISSION_TYPE_STAR_CHANCES) {
                    if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_WON_BY_BATTING_TEAM || g_GameLogic.stadiumStarObtained != 0) {
                        MISSION_STATUS(tracker, i)++;
                        if (MISSION_STATUS(tracker, i) >= req[i].target) {
                            MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
                        }
                    }
                }
#endif
            }
        }
    }
}

// .text:0x00161588 size:0xAF8 mapped:0x807A061C
void starMissionsQuantityBased(E(int, STAR_MISSION_EVENT) missionType, int rosterLocation) {
    s32 i;
    s16 charID = inMemRoster[scoutState.humanTeam][rosterLocation].stats.CharID;
    s32 row;
    s32 tracker = characterStaticIndexes[charID].trackerIdx;
    row = characterStaticIndexes[charID].requirementRow;

#if VERSION >= VERSION_JP // the demos stop at the first mission that is completed
#define QUANTITY_ADVANCE(tracker, req, i) MISSION_ADVANCE(tracker, req, i)
#else
#define QUANTITY_ADVANCE(tracker, req, i)                                                         \
    MISSION_STATUS(tracker, i)++;                                                                 \
    if (MISSION_STATUS(tracker, i) >= (req)[i].target) {                                          \
        goto completed;                                                                           \
    }
#endif

#define QUANTITY_SIMPLE(reqType)                                                    \
    for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {                             \
        if (MISSION_STATUS(tracker, i) >= 0) {                                      \
            switch (starMissionRequirementsTable[row][i].type) {                    \
            case (reqType):                                                         \
                QUANTITY_ADVANCE(tracker, starMissionRequirementsTable[row], i);     \
                break;                                                              \
            }                                                                       \
        }                                                                           \
    }

    switch (missionType) {
    case STAR_MISSION_EVENT_NOTE_BLOCK_HIT:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_NOTE_BLOCK_HITS)
        break;
    case STAR_MISSION_EVENT_BALL_FIELDED:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_FIELD_BALLS)
        break;
#if VERSION >= VERSION_JP // the demos do not count catches made with a dive
    case STAR_MISSION_EVENT_ACTION_CATCH:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_UNK_37)
        break;
#endif
    case STAR_MISSION_EVENT_BIG_PLAY:
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                switch (starMissionRequirementsTable[row][i].type) {
                case STAR_MISSION_TYPE_BIG_PLAYS:
                    QUANTITY_ADVANCE(tracker, starMissionRequirementsTable[row], i);
                    break;
                case STAR_MISSION_TYPE_BIG_PLAY_CATCHES:
                    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                        QUANTITY_ADVANCE(tracker, starMissionRequirementsTable[row], i);
                    }
                    break;
                case STAR_MISSION_TYPE_UNK_35:
                    break;
                case STAR_MISSION_TYPE_UNK_36:
                    if (g_Ball.currentStarSwing == 5 || g_Ball.currentStarSwing == 6) {
                        QUANTITY_ADVANCE(tracker, starMissionRequirementsTable[row], i);
                    }
                    break;
                }
            }
        }
        break;
    case STAR_MISSION_EVENT_CATCH_ANIM_6:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_UNK_35)
        break;
    case STAR_MISSION_EVENT_CATCH_ANIM_5:
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                switch (starMissionRequirementsTable[row][i].type) {
                case STAR_MISSION_TYPE_UNK_38:
                    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                        QUANTITY_ADVANCE(tracker, starMissionRequirementsTable[row], i);
                    }
                    break;
                }
            }
        }
        break;
    case STAR_MISSION_EVENT_TAG:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_UNK_39)
        break;
    case STAR_MISSION_EVENT_CHEMISTRY_THROW:
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                switch (starMissionRequirementsTable[row][i].type) {
                case STAR_MISSION_TYPE_CHEMISTRY_THROW_TO:
                    if (starMissionRequirementsTable[row][i].target ==
                        characterStaticIndexes[g_Fielders[g_Ball.fielderBeingThrownTo].CharID].requirementRow) {
#if VERSION >= VERSION_JP // the demos stop at the first mission that is completed
                        MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
#else
                        goto completed;
#endif
                    }
                    break;
                }
            }
        }
        break;
    case STAR_MISSION_EVENT_LASER_THROW_OUT:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_LASER_THROW_OUTS)
        break;
    case STAR_MISSION_EVENT_HANDLED_BALL_NO_THROW:
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {
            if (MISSION_STATUS(tracker, i) >= 0) {
                switch (starMissionRequirementsTable[row][i].type) {
                case STAR_MISSION_TYPE_UNK_42:
                    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_CAUGHT) {
                        QUANTITY_ADVANCE(tracker, starMissionRequirementsTable[row], i);
                    }
                    break;
                }
            }
        }
        break;
    case STAR_MISSION_EVENT_STOLEN_BASE:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_STOLEN_BASES)
        break;
    case STAR_MISSION_EVENT_RUN_SCORED:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_RUNS_SCORED)
        break;
    case STAR_MISSION_EVENT_BODY_CHECK:
        QUANTITY_SIMPLE(STAR_MISSION_TYPE_BODY_CHECKS)
        break;
    }
#if VERSION < VERSION_JP // the demos stop at the first mission completed, see QUANTITY_ADVANCE
    return;

completed:
    MISSION_STATUS(tracker, i) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
#endif
#undef QUANTITY_SIMPLE
#undef QUANTITY_ADVANCE
}

static inline void checkMinigameFlags(StarMissionRequirement* r, u8 mode, int* k, int* anyModeFlag, int* modeMatches) {
    for (*k = 0; *k < 7; (*k)++) {
        if (r->flags & STAR_MISSION_FLAG_MINI_GAME(*k)) {
            *anyModeFlag = TRUE;
            if (mode == *k) {
                *modeMatches = TRUE;
            }
        }
    }
}

// .text:0x00161078 size:0x510
void starMissionsMinigamesTotalPoints(void) {
    u8 difficulty;
    u8 charID;
    u8 requirementRow;
    u8 trackerIdx;
    int matches;
    int player;
    int ahead;
    StarMissionRequirement* req;
    u8 mode;
    int j;
    int i;
    s32 slot;

    difficulty = g_d_GameSettings.challengeDifficulty;
    slot = g_d_GameSettings.humanMinigameSlot;
    charID = g_Minigame.playerSlots.charID[slot];
    trackerIdx = characterStaticIndexes[charID].trackerIdx;
    requirementRow = characterStaticIndexes[charID].requirementRow;
    req = starMissionRequirementsTable[requirementRow];
    mode = g_Minigame.GameMode_MiniGame;

    for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
        StarMissionRequirement* r = &req[j];
        s8 status = MISSION_STATUS(trackerIdx, j);

#if VERSION >= VERSION_JP // the demos check a mission that is saved as completed again
        if (status == STAR_MISSION_TRACKING_COMPLETED_SAVED) {
            continue;
        }
        if (status == STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY) {
#else
        if (status < 0) {
#endif
            if (r->flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_1) {
                if (difficulty < 1) {
                    MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                }
            } else if (r->flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_2) {
                if (difficulty < 2) {
                    MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                }
            } else if (r->flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_3) {
                if (difficulty < 3) {
                    MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                }
            }
            if (r->flags & STAR_MISSION_FLAG_REQUIRES_WIN) {
                if (g_Minigame.playerSlots.rank[slot] != 1) {
                    MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_NOT_COMPLETED;
                }
            }
            continue;
        }

        if (r->flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_1) {
            if (difficulty < 1) {
                continue;
            }
        } else if (r->flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_2) {
            if (difficulty < 2) {
                continue;
            }
        } else if (r->flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_3) {
            if (difficulty < 3) {
                continue;
            }
        }
        if ((r->flags & STAR_MISSION_FLAG_REQUIRES_WIN) && g_Minigame.playerSlots.rank[slot] != 1) {
            continue;
        }
        player = FALSE;
        ahead = FALSE;
        checkMinigameFlags(r, mode, &matches, &player, &ahead);
        if (player && !ahead) {
            continue;
        }

        switch (r->type) {
        case STAR_MISSION_TYPE_MINIGAME_RANK:
            if (g_Minigame.playerSlots.rank[slot] <= r->target) {
                MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
            }
            break;
        case STAR_MISSION_TYPE_MINIGAME_POINTS: {
            int target = r->target;

            if (mode == MINI_GAME_ID_BOBOMB_DERBY || mode == MINI_GAME_ID_BARREL_BATTER) {
                target *= 100;
            } else if (mode == MINI_GAME_ID_NONE || mode == MINI_GAME_ID_WALLBALL) {
                target *= 10;
            }
            if (g_Minigame.miniGameCurrentPoints[slot] >= target) {
                MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
            }
            break;
        }
        case STAR_MISSION_TYPE_MINIGAME_BEAT_CHARACTER:
#if VERSION >= VERSION_JP // the demos only look at the first player with this character
            ahead = 0;
            matches = 0;
            for (player = 0; player < MINIGAME_PLAYER_COUNT; player++) {
                if (g_Minigame.playerSlots.characterIndex[player] >= 0 && player != slot) {
                    if (characterStaticIndexes[g_Minigame.playerSlots.charID[player]].requirementRow == r->target) {
                        matches++;
                        if (g_Minigame.playerSlots.rank[slot] < g_Minigame.playerSlots.rank[player]) {
                            ahead++;
                        }
                    }
                }
            }
            if (matches != 0 && ahead == matches && g_Minigame.playerSlots.rank[slot] == 1) {
                MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
            }
#else
            for (player = 0; player < MINIGAME_PLAYER_COUNT; player++) {
                if (g_Minigame.playerSlots.characterIndex[player] >= 0 && player != slot &&
                    r->target == characterStaticIndexes[g_Minigame.playerSlots.charID[player]].requirementRow) {
                    break;
                }
            }
            if (player < MINIGAME_PLAYER_COUNT && g_Minigame.playerSlots.rank[slot] < g_Minigame.playerSlots.rank[player] &&
                g_Minigame.playerSlots.rank[slot] == 1) {
                MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
            }
#endif
            break;
        case STAR_MISSION_TYPE_UNK_54:
            if (mode == MINI_GAME_ID_PIRANHA_PANIC && g_Minigame.pP_timesHit[slot] <= r->target) {
                MISSION_STATUS(trackerIdx, j) = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
            }
            break;
        }
    }

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
            if (MISSION_STATUS(i, j) <= -1) {
                MISSION_STATUS(i, j) = STAR_MISSION_TRACKING_COMPLETED_SAVED;
            } else {
                MISSION_STATUS(i, j) = STAR_MISSION_TRACKING_NOT_COMPLETED;
            }
        }
    }
}

// .text:0x001608F0 size:0x788
void starMissionsMinigamesSpecialAction(E(int, STAR_MISSION_MINIGAME_EVENT) missionType, int points, int barrelsHit) {
    BOOL found = FALSE;
    u8 charID = g_Minigame.playerSlots.charID[g_d_GameSettings.humanMinigameSlot];
    u8 requirementRow;
    u8 trackerIdx;
    int i;

    trackerIdx = characterStaticIndexes[charID].trackerIdx;
    requirementRow = characterStaticIndexes[charID].requirementRow;

#define SPECIAL_LOOP_BEGIN(TYPE)                                                             \
    {                                                                                        \
        ChallengeTrackingStruct* ct = &g_Challenge.characters[trackerIdx];             \
        StarMissionRequirement* req = starMissionRequirementsTable[requirementRow];          \
        for (i = 0; i < STAR_MISSIONS_PER_CHARACTER; i++) {                                                           \
            if (ct->inGameMissionTracker[i].starMissionStatus >= STAR_MISSION_TRACKING_NOT_COMPLETED) {                        \
                switch (req[i].type) {                                                       \
                case TYPE:
#define SPECIAL_LOOP_END                                                                     \
                    break;                                                                   \
                }                                                                            \
            }                                                                                \
        }                                                                                    \
    }

#define SPECIAL_ADVANCE                                                                      \
    ct->inGameMissionTracker[i].starMissionStatus++;                                         \
    if (ct->inGameMissionTracker[i].starMissionStatus >= req[i].target) {                    \
        found = TRUE;                                                                        \
        goto missionFound;                                                                   \
    }

    switch (missionType) {
    case STAR_MISSION_MINIGAME_EVENT_BOBOMB_DERBY_HIT:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_50)
            if (points >= req[i].target) {
                found = TRUE;
                goto missionFound;
            }
        SPECIAL_LOOP_END
        break;
    case STAR_MISSION_MINIGAME_EVENT_WALL_BALL_NOTE_BLOCKS:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_51)
            if (barrelsHit != 0) {
                SPECIAL_ADVANCE
            } else {
                ct->inGameMissionTracker[i].starMissionStatus = STAR_MISSION_TRACKING_NOT_COMPLETED;
            }
        SPECIAL_LOOP_END
        break;
    case STAR_MISSION_MINIGAME_EVENT_BARREL_BATTER_BARRELS:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_52)
            if (barrelsHit >= 15) {
                SPECIAL_ADVANCE
            }
        SPECIAL_LOOP_END
        break;
    case STAR_MISSION_MINIGAME_EVENT_CHAIN_CHOMP_SPRINT:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_53)
            if (points == 2) {
                SPECIAL_ADVANCE
            }
        SPECIAL_LOOP_END
        break;
    case STAR_MISSION_MINIGAME_EVENT_PIRANHA_PANIC:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_55)
            if (points == 4) {
                SPECIAL_ADVANCE
            }
        SPECIAL_LOOP_END
        break;
    case STAR_MISSION_MINIGAME_EVENT_UNKNOWN_6:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_56)
            SPECIAL_ADVANCE
        SPECIAL_LOOP_END
        break;
    case STAR_MISSION_MINIGAME_EVENT_TOY_FIELD:
        SPECIAL_LOOP_BEGIN(STAR_MISSION_TYPE_UNK_57)
            if (points == req[i].target) {
                found = TRUE;
                goto missionFound;
            }
        SPECIAL_LOOP_END
        break;
    }

// Writing the result and returning at each jump changes the code.
missionFound:
    if (found) {
        g_Challenge.characters[trackerIdx].inGameMissionTracker[i].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY;
    }
}
