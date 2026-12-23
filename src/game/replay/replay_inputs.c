#include "game/replay/replay_inputs.h"
#include "main/graphics/camera_projection.h"
#include "game/hud/runner_items.h"
#include "game/hud/match_hud_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_replayInputs
#include "header_rep_data.h"
#include "game/replay/replay_state.h"
#include "game/stats/stat_tracking.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/ai_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/score_types.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "game/camera/camera.h"
#include "game/camera/camera_script.h"
#include "game/camera/cutscene_state.h"
#include "game/match_setup/scene_skip.h"
#include "game/match_setup/inning_phase.h"
#include "game/match_setup/match_flow.h"
#include "game/animation/scene_effects.h"
#include "game/sound/m_sound.h"
#include "main/sound/jukebox.h"
#include "main/team_management/character_tables.h"
#include "game/ball/ball_visuals.h"
#include "game/stadium/stadium_framework.h"
#include "main/ui/scene_transition.h"
#include "Dolphin/stl.h"
#include "musyx/musyx.h"
#include "main/model/model.h"


// Common .bss owned by this TU (0x13748-0x31ACC). MWCC emits common symbols in
// reverse definition order, so they are defined last-to-first here. mwld
// inflates the first one (g_ReplayCopies) to the size of the whole group
// (0x114BC); its real size is 0x45F4.
SimulationControl g_SimulationControl;
AIStruct g_AiLogic;
GameControlsStruct g_GameLogic;
inMemBallsStrikesOuts g_BallsStrikesOuts;
GameScoresControlsStruct g_Scores;
g_FieldingLogic_s g_FieldingLogic;
g_RunningLogic_s g_RunningLogic;
InMemBallType g_Ball;
InMemPitcherType g_Pitcher;
InMemBatterType g_Batter;
InMemFielder g_Fielders[NUM_FIELDERS];
InMemRunnerType g_Runners[4];
g_Stats_s g_Stats;
ReplayFrame g_ReplayLogic[REPLAY_MAX_FRAMES];
PlaySnapshot g_ReplayCopies;

static u32 replayVoiceIds[6]; // only the first is read, and nothing sets it


// Puts the state from the start of the play back and replays the recorded inputs on it.
// .text:0x0007C9D8 size:0x4B8 mapped:0x806BBA6C
void replay_start(int alreadyReplayingInd) {
    int i;

    if (alreadyReplayingInd == 0) {
        replay_saveLiveState();
    }
    memcpy(&g_GameLogic, PLAY_START(gameLogic), sizeof(g_GameLogic));
    memcpy(&g_BallsStrikesOuts, PLAY_START(ballsStrikesOuts), sizeof(g_BallsStrikesOuts));
    memcpy(&g_Scores, PLAY_START(scores), sizeof(g_Scores));
    memcpy(&g_Ball, PLAY_START(ball), sizeof(g_Ball));
    memcpy(&g_Pitcher, PLAY_START(pitcher), sizeof(g_Pitcher));
    memcpy(&g_Batter, PLAY_START(batter), sizeof(g_Batter));
    memcpy(&g_AiLogic, PLAY_START(aiLogic), sizeof(g_AiLogic));
    memcpy(&g_FieldingLogic, PLAY_START(fieldingLogic), sizeof(g_FieldingLogic));
    memcpy(&g_RunningLogic, PLAY_START(runningLogic), sizeof(g_RunningLogic));
    memcpy(g_Fielders, PLAY_START(fielders), sizeof(g_Fielders));
    memcpy(g_Runners, PLAY_START(runners), sizeof(g_Runners));
    memcpy(BatterStats_P1_P2, PLAY_START(batterStats), sizeof(BatterStats_P1_P2));
    memcpy(PitcherStats_P1_P2, PLAY_START(pitcherStats), sizeof(PitcherStats_P1_P2));
    memcpy(g_PlayAnimState, PLAY_START(g_PlayAnimState), 6);
    memcpy(&g_PitcherAnimState, PLAY_START(g_PitcherAnimState), 4);
    memcpy(&g_BatterAnimState, PLAY_START(batterAnim), 0xE);
    memcpy(g_ThrowAnimState, PLAY_START(throwAnim), 0x14);
    memcpy(g_FielderAnimSlots, PLAY_START(fielderAnimSlots), 0x2F4);
    memcpy(g_RunnerAnimSlots, PLAY_START(runnerAnimSlots), 0x80);
    g_Stats.replayInd = 1;
    g_Stats.playFrameCounter = 0;
    useReplayInputs();
    camera_resetForAtBat();
    stopCrowdReactionSounds();
#if VERSION >= VERSION_JP // the demos don't clear this HUD byte here
    g_MatchHudState[MATCH_HUD_BYTE(0xC8)] = 0;
#endif
    restoreAnimationStructures();
    loadStadiumObjectsForReplay();
    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        cutscene_setActorDisplayState(i, 1);
    }
#if VERSION >= VERSION_JP // the demos do not note that the sound of this pitch has played
    sound_crowd_EffectsStruct.pitchSoundPlayed = 0;
#endif
}

// .text:0x0007C7AC size:0x22C mapped:0x806BB840
void replay_saveLiveState(void) {
    memcpy(&g_ReplayCopies.gameLogic, &g_GameLogic, sizeof(g_GameLogic));
    memcpy(&g_ReplayCopies.ballsStrikesOuts, &g_BallsStrikesOuts, sizeof(g_BallsStrikesOuts));
    memcpy(&g_ReplayCopies.scores, &g_Scores, sizeof(g_Scores));
    memcpy(&g_ReplayCopies.ball, &g_Ball, sizeof(g_Ball));
    memcpy(&g_ReplayCopies.pitcher, &g_Pitcher, sizeof(g_Pitcher));
    memcpy(&g_ReplayCopies.batter, &g_Batter, sizeof(g_Batter));
    memcpy(&g_ReplayCopies.aiLogic, &g_AiLogic, sizeof(g_AiLogic));
    memcpy(&g_ReplayCopies.fieldingLogic, &g_FieldingLogic, sizeof(g_FieldingLogic));
    memcpy(&g_ReplayCopies.runningLogic, &g_RunningLogic, sizeof(g_RunningLogic));
    memcpy(g_ReplayCopies.fielders, g_Fielders, sizeof(g_Fielders));
    memcpy(g_ReplayCopies.runners, g_Runners, sizeof(g_Runners));
    memcpy(g_ReplayCopies.batterStats, BatterStats_P1_P2, sizeof(BatterStats_P1_P2));
    memcpy(g_ReplayCopies.pitcherStats, PitcherStats_P1_P2, sizeof(PitcherStats_P1_P2));
    memcpy(g_ReplayCopies.g_PlayAnimState, g_PlayAnimState, 6);
    memcpy(g_ReplayCopies.g_PitcherAnimState, &g_PitcherAnimState, 4);
    memcpy(g_ReplayCopies.batterAnim, &g_BatterAnimState, 0xE);
    memcpy(g_ReplayCopies.throwAnim, g_ThrowAnimState, 0x14);
    memcpy(g_ReplayCopies.fielderAnimSlots, g_FielderAnimSlots, 0x2F4);
    memcpy(g_ReplayCopies.runnerAnimSlots, g_RunnerAnimSlots, 0x80);
}

// Must stay a real call: replay_start would otherwise inline it.
#pragma dont_inline on
// .text:0x0007C4E4 size:0x2C8 mapped:0x806BB578
void useReplayInputs(void) {
    int i;

    if (g_Stats.playFrameCounter >= g_Stats.recordedFrames) {
        replaceGameStructs_postReplay(1);
        return;
    }
#if VERSION >= VERSION_JP // the demos leave the fade out after a hit with runs batted in as well
    if (g_Stats.playFrameCounter + REPLAY_FADE_OUT_LEAD_FRAMES == g_Stats.recordedFrames && g_Stats.replayReason != REPLAY_REASON_HOME_RUN && g_Stats.replayReason != REPLAY_REASON_LONG_HOME_RUN) {
#else
    if (g_Stats.playFrameCounter + REPLAY_FADE_OUT_LEAD_FRAMES == g_Stats.recordedFrames && g_Stats.replayReason != REPLAY_REASON_HOME_RUN && g_Stats.replayReason != REPLAY_REASON_LONG_HOME_RUN && g_Stats.replayReason != REPLAY_REASON_RBI_HIT_BATTER_SAFE) {
#endif
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
    for (i = 0; i < 2; i++) {
        g_Controls[g_Stats.replayPort[i]].buttonInput = g_ReplayLogic[g_Stats.playFrameCounter].pad[i].buttonInput;
        g_Controls[g_Stats.replayPort[i]].newButtonInput = g_ReplayLogic[g_Stats.playFrameCounter].pad[i].newButtonInput;
        g_Controls[g_Stats.replayPort[i]].right_left = g_ReplayLogic[g_Stats.playFrameCounter].pad[i].right_left;
        g_Controls[g_Stats.replayPort[i]].up_down = g_ReplayLogic[g_Stats.playFrameCounter].pad[i].up_down;
        g_Controls[g_Stats.replayPort[i]].controlStickAngle = g_ReplayLogic[g_Stats.playFrameCounter].pad[i].controlStickAngle;
        {
            f32 magnitude = dolsqrtf2((f32)g_Controls[g_Stats.replayPort[i]].right_left * (f32)g_Controls[g_Stats.replayPort[i]].right_left +
                                (f32)g_Controls[g_Stats.replayPort[i]].up_down * (f32)g_Controls[g_Stats.replayPort[i]].up_down);
            magnitude -= 16.0f;
            if (magnitude > 56.0f) {
                magnitude = 56.0f;
            }
            g_Controls[g_Stats.replayPort[i]].controlStickMagnitude = 64.0f * magnitude / 56.0f;
        }
    }
    g_Stats.playFrameCounter++;
}

#pragma dont_inline reset
// .text:0x0007C1FC size:0x2E8 mapped:0x806BB290
void replaceGameStructs_postReplay(int resetCameraInd) {
    g_Stats_s* stats = &g_Stats;

    stats->replayInd = 0;
    stats->replayPending = REPLAY_PENDING_NONE;
    memcpy(&g_GameLogic, &g_ReplayCopies.gameLogic, sizeof(g_GameLogic));
    memcpy(&g_BallsStrikesOuts, &g_ReplayCopies.ballsStrikesOuts, sizeof(g_BallsStrikesOuts));
    memcpy(&g_Scores, &g_ReplayCopies.scores, sizeof(g_Scores));
    memcpy(&g_Ball, &g_ReplayCopies.ball, sizeof(g_Ball));
    memcpy(&g_Pitcher, &g_ReplayCopies.pitcher, sizeof(g_Pitcher));
    memcpy(&g_Batter, &g_ReplayCopies.batter, sizeof(g_Batter));
    memcpy(&g_AiLogic, &g_ReplayCopies.aiLogic, sizeof(g_AiLogic));
    memcpy(&g_FieldingLogic, &g_ReplayCopies.fieldingLogic, sizeof(g_FieldingLogic));
    memcpy(&g_RunningLogic, &g_ReplayCopies.runningLogic, sizeof(g_RunningLogic));
    memcpy(g_Fielders, g_ReplayCopies.fielders, sizeof(g_Fielders));
    memcpy(g_Runners, g_ReplayCopies.runners, sizeof(g_Runners));
    memcpy(BatterStats_P1_P2, g_ReplayCopies.batterStats, sizeof(BatterStats_P1_P2));
    memcpy(PitcherStats_P1_P2, g_ReplayCopies.pitcherStats, sizeof(PitcherStats_P1_P2));
    memcpy(g_PlayAnimState, g_ReplayCopies.g_PlayAnimState, 6);
    memcpy(&g_PitcherAnimState, g_ReplayCopies.g_PitcherAnimState, 4);
    memcpy(&g_BatterAnimState, g_ReplayCopies.batterAnim, 0xE);
    memcpy(g_ThrowAnimState, g_ReplayCopies.throwAnim, 0x14);
    memcpy(g_FielderAnimSlots, g_ReplayCopies.fielderAnimSlots, 0x2F4);
    memcpy(g_RunnerAnimSlots, g_ReplayCopies.runnerAnimSlots, 0x80);
#if VERSION >= VERSION_JP // the demos reset the camera after a home run too
    if (g_Stats.replayReason != REPLAY_REASON_HOME_RUN && stats->replayReason != REPLAY_REASON_LONG_HOME_RUN)
#endif
    {
        camScript_stop();
        if (resetCameraInd != 0) {
            camScript_releaseFov();
            camera_resetForAtBat();
        }
    }
    setScissorMode(1);
#if VERSION >= VERSION_JP // the demos queue the stadium's music at once, silent, and leave the ball's trail
    sound_crowd_EffectsStruct.musicFadeState = 1;
    sound_crowd_EffectsStruct.musicFadeFrames = 1;
    stopStreamedMusic();
    sound_crowd_EffectsStruct.stadiumMusicResumeFrames = 2;
    ballTrail_startFade(0);
#else
    sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_STADIUM;
    queueSceneMusic(-1);
    jukeboxNext();
    jukeboxSetVolume(0, 0);
#endif
    pauseAnimations();
    spawnStadiumAmbientParticles();
    restoreStadiumObjectsAfterReplay();
    if (replayVoiceIds[0] != 0) {
        sndFXKeyOff(replayVoiceIds[0]);
    }
}

// .text:0x0007C194 size:0x68 mapped:0x806BB228
BOOL checkReplaySkipButton(void) {
    if ((s32)g_Stats.playFrameCounter < FRAMES(REPLAY_SKIP_FIRST_FRAME)) {
        return FALSE;
    }
    if (g_Stats.playFrameCounter > g_Stats.recordedFrames - REPLAY_SKIP_LAST_FRAMES) {
        return FALSE;
    }
    return checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_A | INPUT_BUTTON_START) != 0;
}

// .text:0x0007C190 size:0x4 mapped:0x806BB224
void fn_3_7C190(void) {
#if VERSION == VERSION_JP_DEMO // only the Japanese demo has this: Start during a hit asks for a replay of the play
    GameInitVariables* settings = &g_d_GameSettings;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_NONE && g_Stats.unused_playEndHandledInd == 0 && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL &&
        g_Ball.ballInitialHitDoneInd != 0 && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL) {
        if (g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN && g_FieldingLogic.liveBallReason == 0 &&
            (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_LANDED || g_Ball.deadBallReason == DEAD_BALL_REASON_FOUL_BALL) &&
            g_Ball.ballInitialHitDoneInd != 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_FOUL_BALL) {
            // A foul ball counts only if it was hit forward and last seen at most 4 m outside the foul lines.
            if (g_Ball.Hit_HorizontalAngle > ANGLE4K(45) && g_Ball.Hit_HorizontalAngle < ANGLE4K(135)) {
                if (g_Ball.deadballLastLoc.x > 0.0f) {
                    if (g_Ball.deadballLastLoc.z < g_Ball.deadballLastLoc.x - 4.0f) {
                        return;
                    }
                } else {
                    if (g_Ball.deadballLastLoc.z < -g_Ball.deadballLastLoc.x - 4.0f) {
                        return;
                    }
                }
            } else {
                return;
            }
        }
        if (checkForButtonPressToSkip(SKIP_INPUT_PRESSED, INPUT_BUTTON_START) && settings->GameModeSelected != GAME_TYPE_DEMO) {
            g_Stats.replayPending = REPLAY_PENDING_REQUESTED;
            if (g_Stats.replayReason == REPLAY_REASON_NONE) {
                g_Stats.replayReason = REPLAY_REASON_12;
            }
        }
    }
#endif
}

// Picks the reason for a big catch or force out, or keeps the one already found.
static inline void replaySetBigOutReason(s32* reason) {
    if (g_pCamera->scripts[0].bigPlayFielderFrame > 0 &&
        (storedInningInfo.abResultTemporary == DETAILED_RESULT_FLY_OUT || storedInningInfo.abResultTemporary == DETAILED_RESULT_LINE_OUT ||
         storedInningInfo.abResultTemporary == DETAILED_RESULT_FLY_OUT_DOUBLE_PLAY)) {
        *reason = REPLAY_REASON_BIG_CATCH;
    } else if (g_pCamera->scripts[0].bigPlayFielderFrame > 0 && storedInningInfo.abResultTemporary >= DETAILED_RESULT_FORCE_OUT_AT_OTHER_BASE &&
               storedInningInfo.abResultTemporary <= DETAILED_RESULT_UNUSED_1B) {
        *reason = REPLAY_REASON_BIG_FORCE_OUT;
    }
}

// .text:0x0007BC20 size:0x570 mapped:0x806BACB4
void determineIfReplayShouldPlay(void) {
    s32 reason = REPLAY_REASON_NONE;
    int originalReason = 0;
    InMemBallType* ball = &g_Ball;
    inMemBallsStrikesOuts* ballsStrikesOuts = &g_BallsStrikesOuts;
    int result;
    int lead;
    int runnersOn;
    int runnersInScoringPosition;

    if (g_GameLogic.freeFieldingPracticeInd != 0) {
        return;
    }
    if (ball->deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
        reason = REPLAY_REASON_HOME_RUN;
        if (storedInningInfo.walkOffInning != 0) {
            reason = REPLAY_REASON_WALK_OFF_HOME_RUN;
        }
        if (g_Ball.homeRunClassification == HOME_RUN_CLASSIFICATION_LONG_HOME_RUN) {
            reason = REPLAY_REASON_LONG_HOME_RUN;
        }
    } else if (g_Scores.runsScoredThisPlay != 0) {
        result = storedInningInfo.abResultTemporary;
        if (result >= DETAILED_RESULT_RBI_TRIPLE && result <= DETAILED_RESULT_RBI_HIT_BASE_PENDING) {
            reason = REPLAY_REASON_RBI_HIT;
            if (reason == REPLAY_REASON_RBI_HIT) {
                InMemRunnerType* runner = &g_Runners[0];
                if (ballsStrikesOuts->outs != OUTS_PER_HALF_INNING && runner->runnerStatus != RUNNER_STATUS_OUT_DURING_PLAY &&
                    runner->runnerStatus != RUNNER_STATUS_SCORED_DURING_PLAY) {
                    reason = REPLAY_REASON_RBI_HIT_BATTER_SAFE;
                }
            }
            if (ball->fielderWithBallIndexStored2 != FIELDING_POSITION_LEFT_FIELD && ball->fielderWithBallIndexStored2 != FIELDING_POSITION_CENTER_FIELD &&
                ball->fielderWithBallIndexStored2 != FIELDING_POSITION_RIGHT_FIELD) {
                originalReason = reason;
                reason = REPLAY_REASON_OTHER;
            }
            if (g_pCamera->scripts[0].deadBallReason == DEAD_BALL_REASON_GROUND_RULE_DOUBLE) {
                originalReason = reason;
                reason = REPLAY_REASON_OTHER;
            }
        }
        if (result == DETAILED_RESULT_SAC_FLY) {
            if (g_Scores.scoreDifference <= 1) {
                reason = REPLAY_REASON_SAC_FLY;
            } else if (g_Scores.scoreDifference <= 1 && g_Scores.inningPhase >= INNING_PHASE_LATE) { // BUG: never true, the test above has the same bound
                reason = REPLAY_REASON_SAC_FLY;
            }
            if (storedInningInfo.walkOffInning != 0) {
                reason = REPLAY_REASON_WALK_OFF_SAC_FLY;
            }
        }
        lead = g_Scores.scores[g_GameLogic.battingTeamIsHome].total -
                 g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total;
        if (lead > 4 || lead < -4) {
            reason = REPLAY_REASON_NONE;
        }
    } else {
#if VERSION >= VERSION_JP // the demos want exactly two outs, which comes to the same
        inMemCamera* cam = g_pCamera;
        BOOL gameEnding = g_GameLogic.EventTriggers_EndOfGame;

        if (cam->scripts[0].outsBeforePlay >= 2) {
            if (gameEnding) {
#else
        if (g_pCamera->scripts[0].outsBeforePlay == 2) {
            if (g_GameLogic.EventTriggers_EndOfGame) {
#endif
                replaySetBigOutReason(&reason);
            } else {
                runnersOn = 0;
                if (g_Runners[1].rosterID != -1) {
                    runnersOn = 1;
                }
                if (g_Runners[2].rosterID != -1) {
                    runnersOn++;
                }
                if (g_Runners[3].rosterID != -1) {
                    runnersOn++;
                }
                if (g_Scores.scoreDifference <= 4 && runnersOn == 3) {
                    replaySetBigOutReason(&reason);
                }
                runnersInScoringPosition = 0;
                if (g_Runners[2].rosterID != -1) {
                    runnersInScoringPosition = 1;
                }
                if (g_Runners[3].rosterID != -1) {
                    runnersInScoringPosition++;
                }
                if (g_Scores.scoreDifference <= runnersInScoringPosition && runnersInScoringPosition > 0) {
                    replaySetBigOutReason(&reason);
                }
            }
        }
        result = storedInningInfo.abResultTemporary;
#if VERSION >= VERSION_JP // the same test in both
        if (result >= DETAILED_RESULT_STRIKEOUT_SWINGING && result <= DETAILED_RESULT_STRIKEOUT_MISSED_BUNT && cam->scripts[0].outsBeforePlay == 2) {
#else
        if (result >= DETAILED_RESULT_STRIKEOUT_SWINGING && result <= DETAILED_RESULT_STRIKEOUT_MISSED_BUNT && g_pCamera->scripts[0].outsBeforePlay == 2) {
#endif
            if (g_GameLogic.EventTriggers_EndOfGame) {
                reason = REPLAY_REASON_STRIKEOUT;
            } else {
                runnersOn = 0;
                if (g_Runners[1].rosterID != -1) {
                    runnersOn = 1;
                }
                if (g_Runners[2].rosterID != -1) {
                    runnersOn++;
                }
                if (g_Runners[3].rosterID != -1) {
                    runnersOn++;
                }
                if (g_Scores.scoreDifference <= 4 && runnersOn == 3) {
                    reason = REPLAY_REASON_STRIKEOUT;
                }
                runnersInScoringPosition = 0;
                if (g_Runners[2].rosterID != -1) {
                    runnersInScoringPosition = 1;
                }
                if (g_Runners[3].rosterID != -1) {
                    runnersInScoringPosition++;
                }
                if (g_Scores.scoreDifference <= runnersInScoringPosition && runnersInScoringPosition > 0) {
                    reason = REPLAY_REASON_STRIKEOUT;
                }
            }
        }
    }

    if (reason == REPLAY_REASON_NONE) {
        return;
    }
    switch (reason) {
    case REPLAY_REASON_HOME_RUN:
    case REPLAY_REASON_WALK_OFF_HOME_RUN:
        g_Stats.replayReason = REPLAY_REASON_HOME_RUN;
        break;
    case REPLAY_REASON_LONG_HOME_RUN:
        g_Stats.replayReason = REPLAY_REASON_LONG_HOME_RUN;
        break;
    case REPLAY_REASON_RBI_HIT:
    case REPLAY_REASON_10:
        g_Stats.replayReason = REPLAY_REASON_RBI_HIT;
        break;
    case REPLAY_REASON_RBI_HIT_BATTER_SAFE:
        g_Stats.replayReason = REPLAY_REASON_RBI_HIT_BATTER_SAFE;
        break;
    case REPLAY_REASON_SAC_FLY:
        g_Stats.replayReason = REPLAY_REASON_SAC_FLY;
        break;
    case REPLAY_REASON_STRIKEOUT:
        g_Stats.replayReason = REPLAY_REASON_STRIKEOUT;
        break;
    case REPLAY_REASON_BIG_CATCH:
        g_Stats.replayReason = REPLAY_REASON_BIG_CATCH;
        break;
    case REPLAY_REASON_BIG_FORCE_OUT:
        g_Stats.replayReason = REPLAY_REASON_OTHER;
        g_Stats.replayArg = 0;
        break;
    case REPLAY_REASON_WALK_OFF_SAC_FLY:
        g_Stats.replayReason = REPLAY_REASON_WALK_OFF_SAC_FLY;
        break;
    default:
        g_Stats.replayReason = REPLAY_REASON_OTHER;
        g_Stats.replayArg = originalReason;
        break;
    }
    g_Stats.replayPending = REPLAY_PENDING_REQUESTED;
}
