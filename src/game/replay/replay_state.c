#include "game/replay/replay_state.h"
#include "game/animation/anim_object.h"
#include "game/replay/replay_inputs.h"
#include "game/match_setup/scene_skip.h"
#include "game/stats/stat_tracking.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/camera/camera.h"
#include "game/stadium/stadium_framework.h"
#include "main/model/model.h"
#include "main/ui/scene_transition.h"
#include "Dolphin/stl.h"
#include "HugeAnimStruct.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_flow.h"
#include "game/animation/animation_dispatch.h"


// Common .bss owned by this TU (0x31ACC-0x3223C), defined last-to-first since
// MWCC emits common symbols in reverse order. mwld inflates the first one
// (g_ThrowAnimState) to the whole group's size (0x3E0). 0x50 is what links:
// with 0x58 (0x3E0 minus the others) mwld sized the group 8 bytes too big.
u8 g_PlayAnimState[8];
PitchAnimState g_PitcherAnimState;
PlayTracking g_BatterAnimState;
RunnerAnimSlot g_RunnerAnimSlots[HUGE_ANIM_RUNNER_COUNT];
AnimSlot g_FielderAnimSlots[PLAYERS_PER_TEAM];
AnimThrowState g_ThrowAnimState[4];

#define BATTER_ANIM_OBJ ((AnimObject*)hugeAnimStruct.objects[ACTOR_SLOT_BATTER])


// .text:0x0007D780 size:0x1C mapped:0x806BC814
void initializeReplayVariables(void) {
    g_Stats.replayInd = 0;
    g_Stats.atBatPitchThrown = 0;
    g_Stats.snapshotState = 0;
}

// .text:0x0007D458 size:0x328 mapped:0x806BC4EC
void replay_update(void) {
    GameInitVariables* settings = &g_d_GameSettings;
    g_Stats_s* stats = &g_Stats;

    if (stats->replayInd != 0) {
        if (stats->playFrameCounter == 9) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
        }
        if (stats->playFrameCounter + 1 >= stats->recordedFrames && stats->always0_loopReplayInd != 0) {
            stats->always0_loopReplayInd = 2;
            stats->replayPending = 0xFF; // set only while replay_start runs; nothing tests it
            replay_start(0);
            stats->replayPending = REPLAY_PENDING_PLAYING;
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            return;
        }
        if (stats->replayPending == REPLAY_PENDING_SKIP_FADE_OUT) {
            if (sceneTransition.covered != FALSE) {
                stats->replayPending = REPLAY_PENDING_NONE;
                replaceGameStructs_postReplay(1);
            }
        } else if (stats->replayPending == REPLAY_PENDING_END_FADE_OUT) {
            stats->playFrameCounter = stats->recordedFrames - REPLAY_FADE_OUT_LEAD_FRAMES;
            stats->replayPending = REPLAY_PENDING_NONE;
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        } else {
            BOOL skip;
            if ((s32)g_Stats.playFrameCounter < FRAMES(REPLAY_SKIP_FIRST_FRAME)) {
                skip = FALSE;
            } else if (g_Stats.playFrameCounter > g_Stats.recordedFrames - REPLAY_SKIP_LAST_FRAMES) {
                skip = FALSE;
            } else if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START) != 0) {
                skip = TRUE;
            } else {
                skip = FALSE;
            }
            if (skip && settings->GameModeSelected != GAME_TYPE_DEMO) {
                stats->replayPending = REPLAY_PENDING_SKIP_FADE_OUT;
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }
        }
        useReplayInputs();
        if (stats->replayInd == 0) {
            if (stats->replayReason == REPLAY_REASON_HOME_RUN || stats->replayReason == REPLAY_REASON_LONG_HOME_RUN) {
                SetGameStatus(GAME_STATUS_HOMERUN_END);
            } else if (stats->replayReason == REPLAY_REASON_RBI_HIT_BATTER_SAFE || (stats->replayReason == REPLAY_REASON_OTHER && stats->replayArg == REPLAY_REASON_RBI_HIT_BATTER_SAFE)) {
                SetGameStatus(GAME_STATUS_BATTER_CELEBRATION);
            }
        }
    } else if (stats->atBatPitchThrown != 0) {
        recordReplayInputs();
        fn_3_7C190();
    } else if (stats->replayPending == REPLAY_PENDING_QUEUED) {
        replay_start(0);
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        stats->replayPending = REPLAY_PENDING_PLAYING;
        camera_requestReplay();
    } else if (stats->snapshotState == 1) {
        initializeReplayState();
        stats->snapshotState = 2;
    }
    if (g_pCamera->scripts[0].replayQueuedInd != 0) {
        camera_setReplayQueued(0);
        camera_requestReplay();
        if (stats->replayReason != REPLAY_REASON_12 && stats->replayReason != REPLAY_REASON_OTHER) {
            camera_updateRequestedReplay();
        }
    }
}

// .text:0x0007D39C size:0xBC mapped:0x806BC430
void recordReplayInputs(void) {
    ReplayFrame* frame;
    int i;

    if (g_Stats.playFrameCounter >= REPLAY_MAX_FRAMES) {
        g_Stats.recordedFrames = REPLAY_MAX_FRAMES - 1;
        return;
    }
    frame = &g_ReplayLogic[g_Stats.playFrameCounter];
    for (i = 0; i < 2; i++) {
        frame->pad[i].controlStickAngle = g_Controls[g_Stats.replayPort[i]].controlStickAngle;
        frame->pad[i].buttonInput = g_Controls[g_Stats.replayPort[i]].buttonInput & (u16)~INPUT_BUTTON_START;
        frame->pad[i].newButtonInput = g_Controls[g_Stats.replayPort[i]].newButtonInput & (u16)~INPUT_BUTTON_START;
        frame->pad[i].right_left = g_Controls[g_Stats.replayPort[i]].right_left;
        frame->pad[i].up_down = g_Controls[g_Stats.replayPort[i]].up_down;
    }
    g_Stats.playFrameCounter++;
}

// .text:0x0007D2E0 size:0xBC mapped:0x806BC374
void recordReplayInputs_init(void) {
    ReplayFrame* frame;
    int i;

    if (g_Stats.playFrameCounter >= REPLAY_MAX_FRAMES) {
        g_Stats.recordedFrames = REPLAY_MAX_FRAMES - 1;
        return;
    }
    frame = &g_ReplayLogic[g_Stats.playFrameCounter];
    for (i = 0; i < 2; i++) {
        frame->pad[i].controlStickAngle = g_Controls[g_Stats.replayPort[i]].controlStickAngle;
        frame->pad[i].buttonInput = g_Controls[g_Stats.replayPort[i]].buttonInput & (u16)~INPUT_BUTTON_START;
        frame->pad[i].newButtonInput = g_Controls[g_Stats.replayPort[i]].newButtonInput & (u16)~INPUT_BUTTON_START;
        frame->pad[i].right_left = g_Controls[g_Stats.replayPort[i]].right_left;
        frame->pad[i].up_down = g_Controls[g_Stats.replayPort[i]].up_down;
    }
    g_Stats.playFrameCounter++;
}

// .text:0x0007CF88 size:0x358 mapped:0x806BC01C
void initializeReplayState(void) {
    memcpy(PLAY_START(gameLogic), &g_GameLogic, sizeof(g_GameLogic));
    memcpy(PLAY_START(ballsStrikesOuts), &g_BallsStrikesOuts, sizeof(g_BallsStrikesOuts));
    memcpy(PLAY_START(scores), &g_Scores, sizeof(g_Scores));
    memcpy(PLAY_START(ball), &g_Ball, sizeof(g_Ball));
    memcpy(PLAY_START(pitcher), &g_Pitcher, sizeof(g_Pitcher));
    memcpy(PLAY_START(batter), &g_Batter, sizeof(g_Batter));
    memcpy(PLAY_START(aiLogic), &g_AiLogic, sizeof(g_AiLogic));
    memcpy(PLAY_START(fieldingLogic), &g_FieldingLogic, sizeof(g_FieldingLogic));
    memcpy(PLAY_START(runningLogic), &g_RunningLogic, sizeof(g_RunningLogic));
    memcpy(PLAY_START(fielders), g_Fielders, sizeof(g_Fielders));
    memcpy(PLAY_START(runners), g_Runners, sizeof(g_Runners));
    memcpy(PLAY_START(batterStats), BatterStats_P1_P2, sizeof(BatterStats_P1_P2));
    memcpy(PLAY_START(pitcherStats), PitcherStats_P1_P2, sizeof(PitcherStats_P1_P2));
    memcpy(PLAY_START(g_PlayAnimState), g_PlayAnimState, 6);
    memcpy(PLAY_START(g_PitcherAnimState), &g_PitcherAnimState, 4);
    memcpy(PLAY_START(batterAnim), &g_BatterAnimState, 0xE);
    memcpy(PLAY_START(throwAnim), g_ThrowAnimState, 0x14);
    memcpy(PLAY_START(fielderAnimSlots), g_FielderAnimSlots, 0x2F4);
    memcpy(PLAY_START(runnerAnimSlots), g_RunnerAnimSlots, 0x80);
    g_Stats.playFrameCounter = 0;
    g_Stats.atBatPitchThrown = 1;
    g_Stats.replayPending = REPLAY_PENDING_NONE;

    g_Stats.unused_playEndHandledInd = 0;
    g_Stats.replayReason = REPLAY_REASON_NONE;
    g_Stats.replayArg = 0;
    g_Stats.replayScenesEnabled = 1;
    g_Stats.always0_loopReplayInd = 0;
    g_Stats.prevAtBatResult = 0;
    g_Stats.replayPort[0] = g_GameLogic.teamPort[0];
    g_Stats.replayPort[1] = g_GameLogic.teamPort[1];
    recordReplayInputs_init();
    copyAnimationStructures();
    if (BATTER_ANIM_OBJ != NULL) {
#if VERSION >= VERSION_JP // the demos do not keep the batter animation time for replays
        g_Stats.batterAnimFramesLeft = BATTER_ANIM_OBJ->framesLeft;
#endif
    }
    saveStadiumObjectsForReplay();
    camera_resetPlayMarks();
}

// .text:0x0007CE90 size:0xF8 mapped:0x806BBF24
void recordPlayStatsForReplay(void) {
    if (g_Stats.atBatPitchThrown == 0) {
        return;
    }
    g_Stats.atBatPitchThrown = 0;
    g_Stats.recordedFrames = g_Stats.playFrameCounter;
    g_Stats.battingTeamScore = g_Scores.scores[g_GameLogic.battingTeamIsHome].total;
    g_Stats.battingTeamScoreAtStartOfPlay = g_Scores.battingTeamScoreAtStartOfPlay;
    g_Stats.runsScoredThisPlay = g_Scores.runsScoredThisPlay;
    g_Stats.fieldingTeamScore = g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        g_Stats.runsScoredThisPlay = g_RunningLogic.nOffensivePlayersAtStartOfPlay;
        g_Stats.battingTeamScore = g_Scores.battingTeamScoreAtStartOfPlay + g_RunningLogic.nOffensivePlayersAtStartOfPlay;
    }
    g_Stats.hitVerticalAngle = g_Ball.Hit_VerticalAngle;
    g_Stats.hitHorizontalAngle = g_Ball.Hit_HorizontalAngle;
    g_Stats.hitHorizontalPower = g_Ball.Hit_HorizontalPower;
    g_Stats.landingSpotLocation.x = g_Ball.landingSpotLocation.x;
    g_Stats.landingSpotLocation.z = g_Ball.landingSpotLocation.z;
    g_Stats.ballPickedUpCaught.x = g_Ball.ballPickedUpCaught.x;
    g_Stats.ballPickedUpCaught.z = g_Ball.ballPickedUpCaught.z;
    g_Stats.deadballLastLoc.x = g_Ball.deadballLastLoc.x;
    g_Stats.deadballLastLoc.y = g_Ball.deadballLastLoc.y;
    g_Stats.deadballLastLoc.z = g_Ball.deadballLastLoc.z;
}
