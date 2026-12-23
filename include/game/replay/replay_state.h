#ifndef __GAME_REPLAY_REPLAY_STATE_H_
#define __GAME_REPLAY_REPLAY_STATE_H_

#include "mssbTypes.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/ai_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/score_types.h"
#include "main/team_management/roster_data.h"
#include "game/animation/anim_object.h"
#include "game/animation/animation_dispatch.h"

#define REPLAY_MAX_FRAMES 0x4B0
// A replay can be skipped from this play frame on, and not in the last REPLAY_SKIP_LAST_FRAMES frames.
#define REPLAY_SKIP_FIRST_FRAME 0x5A
#define REPLAY_SKIP_LAST_FRAMES 0x3C
// The replay fades out this many frames before its last recorded frame (the fade itself is 6 frames)
#define REPLAY_FADE_OUT_LEAD_FRAMES 7

// One controller's state for a single recorded frame.
typedef struct _ReplayPadFrame {
    /*0x0*/ sAng controlStickAngle;
    /*0x2*/ u16 buttonInput;
    /*0x4*/ u16 newButtonInput;
    /*0x6*/ s8 right_left;
    /*0x7*/ s8 up_down;
} ReplayPadFrame; // size: 0x8

typedef struct _ReplayFrame {
    /*0x0*/ ReplayPadFrame pad[2];
} ReplayFrame; // size: 0x10

// Everything a play changes, copied aside so that it can be replayed: g_Stats holds the state at the start of the
// play (at 0x44), g_ReplayCopies the live state while a replay runs.
typedef struct PlaySnapshot {
    /*0x0000*/ GameControlsStruct gameLogic;
    /*0x0158*/ inMemBallsStrikesOuts ballsStrikesOuts;
    /*0x017C*/ GameScoresControlsStruct scores;
    /*0x0244*/ InMemBallType ball;
    /*0x1E3C*/ InMemPitcherType pitcher;
    /*0x1FB4*/ InMemBatterType batter;
    /*0x2064*/ AIStruct aiLogic;
    /*0x2120*/ g_FieldingLogic_s fieldingLogic;
    /*0x2270*/ g_RunningLogic_s runningLogic;
    /*0x2290*/ InMemFielder fielders[PLAYERS_PER_TEAM];
    /*0x3838*/ InMemRunnerType runners[4];
    /*0x3D88*/ u8 g_PlayAnimState[6];
    /*0x3D8E*/ u8 g_PitcherAnimState[4];
    /*0x3D92*/ u8 batterAnim[0xE];
    /*0x3DA0*/ u8 throwAnim[0x14];
    /*0x3DB4*/ u8 fielderAnimSlots[0x2F4];
    /*0x40A8*/ u8 runnerAnimSlots[0x80];
    /*0x4128*/ StatisticsBatter batterStats[2][PLAYERS_PER_TEAM];
    /*0x43D4*/ StatisticsPitcher pitcherStats[2][PLAYERS_PER_TEAM];
    /*0x45F0*/ u8 _45F0[4]; // not copied
} PlaySnapshot; // size: 0x45F4

// The offset has to be one constant: with a pointer to the snapshot the compiler keeps the pointer in a register.
#define PLAY_START(field) ((u8*)&g_Stats + (DEMO_VALUE(0x40, 0x44) + (uptr)&((PlaySnapshot*)0)->field))

extern ReplayFrame g_ReplayLogic[REPLAY_MAX_FRAMES];

// Animation state of the current play. The types are in animation_dispatch.h and anim_object.h.
// [0]: the characters are being put back in their starting poses. [1]: a game file asks for that.
// [2..5]: the result pose of each minigame player (or the one player's result).
extern u8 g_PlayAnimState[8];
extern PitchAnimState g_PitcherAnimState;
extern PlayTracking g_BatterAnimState;
extern RunnerAnimSlot g_RunnerAnimSlots[4]; // [HUGE_ANIM_RUNNER_COUNT]
extern AnimSlot g_FielderAnimSlots[PLAYERS_PER_TEAM];
extern AnimThrowState g_ThrowAnimState[4];

void recordPlayStatsForReplay(void);
void initializeReplayState(void);
void recordReplayInputs_init(void);
void recordReplayInputs(void);
void replay_update(void);
void initializeReplayVariables(void);

#endif // !__GAME_REPLAY_REPLAY_STATE_H_
