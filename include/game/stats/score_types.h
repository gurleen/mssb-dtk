#ifndef __GAME_STATS_SCORE_TYPES_H_
#define __GAME_STATS_SCORE_TYPES_H_

// The score of the match: GameScoresControlsStruct (g_Scores).

#include "mssbTypes.h"
#include "game/match_setup/inning_phase.h"

/* ==========================================================================
 *  Objects the symbol table names but nothing here typed until now.
 *  Layouts come from Ghidra's type export; both sizes cross-check exactly
 *  against config/GYQE01/game/symbols.txt, which is why they are here rather
 *  than living as raw addresses on the modding side.
 * ======================================================================== */

// symbols.txt: g_Scores .bss:0x000317C0 size 0xC8 -- matches this exactly.

typedef struct _GameScoresControlsStruct {
    /*0x000*/ s32 Inning;
    /*0x004*/ ScoreStruct scores[TEAMS_PER_GAME];
    /*0x050*/ ScoreStruct hits[TEAMS_PER_GAME];
    /*0x09C*/ s16 runsWaitingToBeAddedToScore;
    /*0x09E*/ s16 inningRunsAtStartOfPlay;
    /*0x0A0*/ s16 battingTeamScoreAtStartOfPlay;
    /*0x0A2*/ s16 battingTeamScoreAtStartOfPrevPlay;
    /*0x0A4*/ s16 winnerCd; // 0/1 = winning team, 2 = tie
    /*0x0A6*/ s16 scoreDifference;
    /*0x0A8*/ u8 stealSuccesses[TEAMS_PER_GAME];
    /*0x0AA*/ u8 inningLimit;
    /*0x0AB*/ u8 maxNumberOfExtraInnings;
    E(u8, INNING_PHASE) inningPhase; // evaluateInningCondition: 0-5, later in the game is higher
    /*0x0AD*/ u8 halfInning;
    /*0x0AE*/ u8 lastLeadChangeInning;
    /*0x0AF*/ s8 startingPitcher[TEAMS_PER_GAME];
    /*0x0B1*/ s8 lastPitcher[TEAMS_PER_GAME];
    /*0x0B3*/ s8 winPitcherCandidate[TEAMS_PER_GAME];
    /*0x0B5*/ s8 lossPitcherCandidate[TEAMS_PER_GAME];
    /*0x0B7*/ s8 savePitcherCandidate[TEAMS_PER_GAME];
    /*0x0B9*/ u8 starterLeadState[TEAMS_PER_GAME]; // 0 none, 1 lead taken with the starter in, 2 with a reliever in
    /*0x0BB*/ u8 pitchersUsed[TEAMS_PER_GAME];
    /*0x0BD*/ u8 pitchersUsedWhenLeadTaken[TEAMS_PER_GAME];
    u8 _BF[2];
    /*0x0C1*/ u8 runsScoredLastPlay;
    /*0x0C2*/ u8 runsScoredThisPlay;
    u8 sideRetiredBannerQueued;
    /*0x0C4*/ u8 fairBallCallQueued; // HUD event 4, once per play
    /*0x0C5*/ u8 gameEndBannerQueued;
    u8 atBatTransitionsThisInning;
    /*0x0C7*/ u8 mercyThreshold;
} GameScoresControlsStruct; // size: 0xC8

#endif // !__GAME_STATS_SCORE_TYPES_H_
