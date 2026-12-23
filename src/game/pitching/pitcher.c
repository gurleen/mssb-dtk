/* dolsqrtf2() is only ever inlined in this file. With the header's default
 * `extern` linkage MWCC also materialises its out-of-line copy's _half/_three
 * local statics at the head of this TU's .rodata, shifting every
 * constant-pool entry 16 bytes past the offsets the linked module has. */
#define SQRT2_LINKAGE static
#include "game/pitching/pitcher.h"
#include "game/challenge/scout_state.h"
#include "game/challenge/star_mission_data.h"
#include "game/replay/replay_inputs.h"
#include "game/math/vec_math.h"
#include "game/ball/ball_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/scene_skip.h"
#include "game/match_setup/star_power_costs.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/stats/stat_lookups.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/pitching/ai_pitch_type.h"
#include "game/baserunning/runner.h"
#include "game/ball/ball_physics.h"
#include "game/math/game_math.h"
#define REP_HEADER_DATA_FN getRepHeaderData_pitcher
#include "header_rep_data.h"
#include "game/sound/m_sound.h"
#include "game/minigame/minigame_effects.h"
#include "game/minigame/bobomb_derby.h"
#include "main/ui/scene_transition.h"
#include "game/batting/batter_ai.h"
#include "game/pitching/perfect_pitch_gfx.h"
#include "game/pitching/pitcher_ai.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/roster_init.h"
#include "game/stats/stat_tracking.h"
#include "musyx/musyx.h"
#include "main/model/model.h"
#include "main/system/sub.h"
#include "HugeAnimStruct.h"
#include "game/minigame/minigame_framework.h"
#include "game/pitching/pitcher_stamina.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/match_main.h"
#include "game/practice/free_fielding_practice.h"
#include "game/replay/replay_state.h"
#include "game/challenge/star_missions.h"
#include "game/math/saturating_increment.h"
#include "game/hud/match_hud_state.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "game/minigame/minigame_tables.h"
#include "game/data_only/gameplay_tables.h"
#include "game/animation/animation_dispatch.h"
#include "game/match_setup/match_loading.h"

// Frames from the start of the windup until the ball leaves the hand.
typedef struct PitcherWindupFrames {
    /* 0x0 */ s16 regular;
    /* 0x2 */ s16 charge;
    /* 0x4 */ s16 curve;
} PitcherWindupFrames; // size: 0x6

PitcherWindupFrames pitcherWindupFrames[VIDEO_RATES] = {
    { 1, 100, 60 },
#if VERSION >= VERSION_EU // 50 Hz
    { 1, 83, 50 },
#endif
};

/* minigamePlayerSelectedOrder is -1 when no player is selected. This file
 * reads it through a signed-byte lvalue; a plain (s8) cast of the u8 field
 * compiles to different code. */
#define MINIGAME_SELECTED_ORDER (*(s8*)&g_Minigame.minigamePlayerSelectedOrder)

static u32 lbl_3_bss_172C[7];



static u32 pad_05_00001728_bss;

static const f32 maxPitchCharge = 1.0f;


// Frames from the last out to the scene change, by how the at-bat ended.
#define AT_BAT_END_TRANSITION_FRAMES FRAMES(120)
#define GAME_OVER_EXTRA_FRAMES FRAMES(75)
#define HIT_BY_PITCH_TRANSITION_FRAMES FRAMES(90)
// Parabola coefficients are stored times 10000.
#define PARABOLA_COEF_SCALE 10000.0f

static inline void advanceForcedRunners(void) {
    int i;
    int seenOther = 0;
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
        for (i = 1; i < 4; i++) {
            InMemRunnerType* r = &g_Runners[i];
            if (r->runnerStatus == RUNNER_STATUS_ON_FIELD ||
                r->runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
                if (seenOther == 0) {
                    r->currentBase = i;
                    running_advanceRunnerBases(i, 1);
                } else {
                    r->currentBase = r->startingBase_baseAchieved;
                    r->nextBase = (r->currentBase + 1) & 3;
                }
            } else {
                seenOther = 1;
            }
        }
    } else {
        for (i = 1; i < 4; i++) {
            InMemRunnerType* r = &g_Runners[i];
            if (r->runnerStatus != RUNNER_STATUS_ON_FIELD &&
                r->runnerStatus != RUNNER_STATUS_WALK_WHILE_STEALING) {
                break;
            }
            if (i == r->currentBase) {
                running_advanceRunnerBases(i, 1);
            }
        }
    }
    g_Runners[0].currentBase = 1;
    g_Runners[0].nextBase = 2;
}

static inline void updatePitchYParabola(void) {
    f32 t;
    int frames;
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
        if (g_Pitcher.eggBallBounceNumber == 0) {
            t = (f32)g_Ball.pitchHangtimeCounter - (f32)g_Pitcher.frameWhenUnhittable / 2.0f;
            g_Pitcher.pitchY_parabolicAdjustment =
                g_Pitcher.verticalOffsetParabolaMidpoint -
                t * (g_Pitcher.verticalGlobalParabolicVelo * t) / PARABOLA_COEF_SCALE;
        } else if (g_Pitcher.eggBallBounceNumber == 1 || g_Pitcher.eggBallBounceNumber == 2) {
            if (g_Pitcher.framesSinceFirstEggBounce == 1) {
                if (g_Pitcher.eggBallBounceNumber == 1) {
                    frames = estimateXAndFrameAtBatterZ(&t, g_Pitcher.eggBallBounceZLoc, 0);
                    g_Pitcher.ballBouncePeakZ = (s16)((f32)frames / 2.0f);
                    g_Pitcher.verticalGlobalParabolicVelo =
                        (f32)LERPToNewRange_Float(g_Pitcher.pitchSpeed, yoshiBirdoStarPitchRanges[4], yoshiBirdoStarPitchRanges[5],
                                                  yoshiBirdoStarPitchRanges[6], yoshiBirdoStarPitchRanges[7]);
                    t = (f32)g_Pitcher.ballBouncePeakZ;
                    g_Pitcher.verticalOffsetParabolaMidpoint =
                        t * (g_Pitcher.verticalGlobalParabolicVelo * t) / PARABOLA_COEF_SCALE;
                } else {
                    g_Pitcher.verticalOffsetParabolaMidpoint = 0.3f + strikeZone[4];
                    t = (f32)g_Pitcher.framesUntilBallReachesBatterZ;
                    g_Pitcher.ballBouncePeakZ = g_Pitcher.framesUntilBallReachesBatterZ;
                    g_Pitcher.verticalGlobalParabolicVelo =
                        PARABOLA_COEF_SCALE * g_Pitcher.verticalOffsetParabolaMidpoint / (t * t);
                }
            }
            t = (f32)g_Pitcher.framesSinceFirstEggBounce - (f32)g_Pitcher.ballBouncePeakZ;
            g_Pitcher.pitchY_parabolicAdjustment =
                g_Pitcher.verticalOffsetParabolaMidpoint -
                t * (g_Pitcher.verticalGlobalParabolicVelo * t) / PARABOLA_COEF_SCALE;
        } else {
            g_Pitcher.pitchY_parabolicAdjustment = 0.0f;
        }
    } else if (g_Pitcher.cancelParabolicAdjustmentInd != 0) {
        g_Pitcher.pitchY_parabolicAdjustment = 0.0f;
    } else {
        t = (f32)g_Ball.pitchHangtimeCounter - (f32)g_Pitcher.frameWhenUnhittable / 2.0f;
        g_Pitcher.pitchY_parabolicAdjustment =
            g_Pitcher.verticalOffsetParabolaMidpoint -
            t * (g_Pitcher.verticalGlobalParabolicVelo * t) / PARABOLA_COEF_SCALE;
    }
}

// .text:0x00075560 size:0x45C mapped:0x806B45F4
void atBat_Pitcher(void) {
    if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) != 0) {
        g_Pitcher.AIInd = 0;
    }
    SATURATING_INCREMENT(g_Pitcher.currentStateFrameCounter);
    updatePastHitBallCoords();
    switch (g_Pitcher.pitcherActionState) {
    case PITCHER_ACTION_STATE_TRANSITION:
        resetPitcherToPrePitch();
        break;
    case PITCHER_ACTION_STATE_PRE_PITCH:
        waitingForPitch();
        break;
    case PITCHER_ACTION_STATE_WINDUP:
        pitchingWindUpFunction();
        break;
    case PITCHER_ACTION_STATE_IN_AIR:
        pitch_updateInFlight();
        break;
    case PITCHER_ACTION_STATE_NO_CONTACT:
        pitch_updateAfterPassingBatter();
        break;
    case PITCHER_ACTION_STATE_HIT:
        endAtBatNonHit();
        break;
    case PITCHER_ACTION_STATE_POST_HIT:
        resetCounter();
        break;
    case PITCHER_ACTION_STATE_HIT_BY_PITCH:
        pitch_updateAfterHitByPitch();
        break;
    }
}

// .text:0x000754B8 size:0xA8 mapped:0x806B454C
void setPitchingConstants(void) {
    g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_TRANSITION;
    g_Pitcher.currentStateFrameCounter = 0;
    g_Pitcher.pitchSpeedScaler = pitchSpeedScaler[VIDEO_RATE][PITCH_SPEED_SCALER_DIVISOR];
    g_Pitcher.decelerationFactor = pitchSpeedScaler[VIDEO_RATE][PITCH_SPEED_SCALER_DECELERATION];
    g_Pitcher.centerOfStrikeZone.x = 0.5f * (strikeZone[0] + strikeZone[1]);
    g_Pitcher.centerOfStrikeZone.z = 0.5f * (strikeZone[2] + strikeZone[3]);
    g_Pitcher.strikeZoneLeft = strikeZone[0];
    g_Pitcher.strikeZoneRight = strikeZone[1];
    g_Pitcher.strikeCheckZ[STRIKE_CHECK_ENTRY] = strikeZone[2];
    g_Pitcher.strikeCheckZ[STRIKE_CHECK_EXIT] = strikeZone[3];
    g_Pitcher.pitcher.x = pitcherMoundStartPos[0];
    g_Pitcher.pitcher.z = pitcherMoundStartPos[1];
    g_Pitcher.windupCountdownUntilBallReleased = 100;
    g_Pitcher.chargePitchWindupFrames = 100;
    g_Pitcher.curvePitchWindupFrames = 100;
    g_Pitcher.playStartOfGameAnimation = 1;
}

// .text:0x00075434 size:0x84 mapped:0x806B44C8
void resetInMemPitcher(void) {
    setPitcherStatsToInMemPitcher(g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]);
    g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_TRANSITION;
    g_Pitcher.currentStateFrameCounter = 0;
    g_Pitcher.nPitchesThisAB = 0;
    g_Pitcher.nPickoffAttempts = 0;
    g_Pitcher.pitcher.x = pitcherMoundStartPos[0];
    g_Pitcher.pitcher.z = pitcherMoundStartPos[1];
    g_Pitcher.pitchDeliveryAnimationPlaying = 0;
    if (g_Scores.Inning == 1) {
        g_Pitcher.playStartOfGameAnimation = 1;
    }
}

// .text:0x000753E8 size:0x4C mapped:0x806B447C
void resetPitcherValuesBetweenBatters(int flag) {
    g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_TRANSITION;
    g_Pitcher.currentStateFrameCounter = 0;
    if (flag == 0) {
        g_Pitcher.nPitchesThisAB = 0;
        g_Pitcher.nPickoffAttempts = 0;
    }
    g_Pitcher.pitcher.x = pitcherMoundStartPos[0];
    g_Pitcher.pitcher.z = pitcherMoundStartPos[1];
    g_Pitcher.pitchDeliveryAnimationPlaying = 0;
}

// .text:0x000751B4 size:0x234 mapped:0x806B4248
void setDefaultInMemPitcher(void) {
    PitcherWindupFrames* windupFrames;
    g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_TRANSITION;
    g_Pitcher.currentStateFrameCounter = 0;
    g_Ball.fielderWBallIndex = FIELDING_POSITION_PITCHER;
    g_Pitcher.pitchSpeedScaler = pitchSpeedScaler[VIDEO_RATE][PITCH_SPEED_SCALER_DIVISOR];
    g_Pitcher.decelerationFactor = pitchSpeedScaler[VIDEO_RATE][PITCH_SPEED_SCALER_DECELERATION];
    g_Pitcher.centerOfStrikeZone.x = 0.5f * (strikeZone[0] + strikeZone[1]);
    g_Pitcher.centerOfStrikeZone.z = 0.5f * (strikeZone[2] + strikeZone[3]);
    g_Pitcher.strikeZoneLeft = strikeZone[0];
    g_Pitcher.strikeZoneRight = strikeZone[1];
    g_Pitcher.strikeCheckZ[STRIKE_CHECK_ENTRY] = strikeZone[2];
    g_Pitcher.strikeCheckZ[STRIKE_CHECK_EXIT] = strikeZone[3];
    g_Pitcher.ballCurrentPosition.x = fieldingStartingCoords_regular[0].x;
    g_Pitcher.ballCurrentPosition.y = 1.0f;
    g_Pitcher.ballCurrentPosition.z = fieldingStartingCoords_regular[0].z;
    g_Pitcher.ballVelocity.x = 0.0f;
    g_Pitcher.ballVelocity.y = 0.0f;
    g_Pitcher.ballVelocity.z = 0.0f;
    g_Pitcher.pitchTarget.x = g_Pitcher.centerOfStrikeZone.x;
    g_Pitcher.pitchTarget.y = strikeZone[4];
    g_Pitcher.pitchTarget.z = g_Pitcher.centerOfStrikeZone.z;
    g_Pitcher.pitchTotalTimeCounter = 0;
    g_Pitcher.strikeZoneProcessNumber = 0;
    g_Pitcher.frameBallCanStartBeingControlled = 0;
    g_Pitcher.pitchInAirInd = 0;
    g_Pitcher.calledStrikeInd = 0;
    g_Pitcher.strikeInd = 0;
    g_Pitcher.pitchCalledInd = 0;
    g_Pitcher.pickOffLoc = PICKOFF_TARGET_NONE;
    g_Pitcher.pitchDidntResultInLiveBallInd = 0;
    g_Pitcher.strikeOutOrWalk = AT_BAT_END_NONE;
    g_Pitcher.framesUntilPitchGetsToBatter = -1;
    g_Pitcher.pitchChargeUp = 0.0f;
    g_Pitcher.pitchChargeUpAnimationProportion = 0.0f;
    g_Pitcher.pitchChargeFrames = 0;
    g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_NONE;
    g_Pitcher.framesAHeldForChargePitches = 0;
    g_Pitcher.TypeOfPitch = PITCH_TYPE_CURVE;
    g_Pitcher.ballHaloTrainInd_unused = 0;
    g_Pitcher.overChargeInd = 0;
    g_Pitcher.starPitchInd = 0;
    g_Pitcher.starPitchType = 0;
    g_Pitcher.warioWaluStarAnimationStage = WARIO_WALUIGI_PITCH_STAGE_NONE;
    g_Pitcher.warioWaluStarHasPlayedSound = 0;
    g_Pitcher.peachDaisyStarAnimationOn = 0;
    g_Pitcher.peachDaisyAnimationHappened = 0;
    g_Pitcher.anyCurveInput = 0;
    g_Pitcher.bulletPitchFrameCounter = 0;
    g_Pitcher.bulletPitchStageCode = BULLET_PITCH_STAGE_BEFORE_LOOP;
    g_Pitcher.eggBallBounceNumber = 0;
    g_Pitcher.framesSinceFirstEggBounce = 0;
    g_Pitcher.pitcherOffCenter = 0;
    g_Pitcher.nonCaptainStarPitchTriggeredType = 0;
    g_Pitcher.walkedInRunInd = 0;
#if VERSION >= VERSION_JP // the demos don't clear this unused flag
    g_Pitcher.unused_pitcherIsFielder = 0;
#endif
    windupFrames = &pitcherWindupFrames[VIDEO_RATE];
    // The regular value is overwritten a few lines down by the charge value.
    g_Pitcher.windupCountdownUntilBallReleased = windupFrames->regular;
    g_Pitcher.starPitchPositionAdjustment.x = 0.0f;
    g_Pitcher.starPitchPositionAdjustment.y = 0.0f;
    g_Pitcher.starPitchPositionAdjustment.z = 0.0f;
    g_Pitcher.chargePitchWindupFrames = windupFrames->charge;
    g_Pitcher.curvePitchWindupFrames = windupFrames->curve;
    // Overwrites the regular value set above.
    g_Pitcher.windupCountdownUntilBallReleased = g_Pitcher.chargePitchWindupFrames;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        g_Pitcher.AIInd = g_Practice.pitcherAIInd;
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
               g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        g_Pitcher.AIInd = 1;
    } else if (g_d_GameSettings.minigamesEnabled) {
        g_Pitcher.AIInd =
            g_Minigame.playerSlots.aiControlledInd[MINIGAME_SELECTED_ORDER];
    } else {
        g_Pitcher.AIInd = g_GameLogic.pitcherAIInd[g_GameLogic.fieldingTeamIsHome];
    }
#if VERSION >= VERSION_JP // the demos do not note that the sound of this pitch has played
    sound_crowd_EffectsStruct.pitchSoundPlayed = 0;
#endif
}

// .text:0x000750DC size:0xD8 mapped:0x806B4170
BOOL loadPitcherActor(void) {
    int charID = inMemRoster[g_GameLogic.teamFielding]
                            [g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0]]
                                .stats.CharID;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.selectedPracticeType != PRACTICE_TYPE_FREEPLAY) {
        charID = g_Pitcher.charID;
    }
    if (g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] == 0) {
        highLevelSimulationFlag[1] = 0;
        g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] = 1;
    }
    if (g_MatchHudState[MATCH_HUD_PITCHER_LOAD_STEP] == 1 && loadCharacterAnimation(charID) != 0) {
        return 1;
    }
    return 0;
}

// .text:0x000750C4 size:0x18 mapped:0x806B4158
void pitcherAITransitionFromPrePitchToWindup(u8 state) {
    g_Pitcher.pitcherActionState = state;
    g_Pitcher.currentStateFrameCounter = 0;
}

// .text:0x00075090 size:0x34 mapped:0x806B4124
void resetPitcherToPrePitch(void) {
    g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_PRE_PITCH;
    g_Pitcher.currentStateFrameCounter = 0;
    g_Ball.ballPosition.x = g_Pitcher.ballCurrentPosition.x;
    g_Ball.ballPosition.y = g_Pitcher.ballCurrentPosition.y;
    g_Ball.ballPosition.z = g_Pitcher.ballCurrentPosition.z;
}

// .text:0x00074D0C size:0x384 mapped:0x806B3DA0
void waitingForPitch(void) {
    InputStruct* controls;
    controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    g_Ball.ballPosition.x = g_Pitcher.ballCurrentPosition.x;
    g_Ball.ballPosition.y = g_Pitcher.ballCurrentPosition.y;
    g_Ball.ballPosition.z = g_Pitcher.ballCurrentPosition.z;
    if (g_GameLogic.frameCountdownAtBeginningOfAtBatLockout != 0) {
        g_Pitcher.currentStateFrameCounter = 0;
        return;
    }
    if (g_Batter.beginningOfABAnimationOccuring != 0) {
        g_Pitcher.currentStateFrameCounter = 0;
        return;
    }
    if (g_HudEventQueue.currentEvent == HUD_BANNER_GAME_START) {
        g_Pitcher.currentStateFrameCounter = 0;
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_Minigame.toyfield_waitFor_CoinsX2_AnimationToEnd != 0) {
        g_Pitcher.currentStateFrameCounter = 0;
        return;
    }
    if (hugeAnimStruct.loadSlots[0].state != 0) {
        return;
    }
    if (hugeAnimStruct.loadSlots[1].state != 0) {
        return;
    }
    if (hugeAnimStruct.loadSlots[2].state != 0) {
        return;
    }
    if (!g_d_GameSettings.exhibitionMatchInd && g_MatchHudState[MATCH_HUD_SCOUT_MISSION] != 0) {
        return;
    }
    if (g_Pitcher.pitchDeliveryAnimationPlaying != 0) {
        g_Pitcher.currentStateFrameCounter = 0;
        return;
    }
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_FIELDING && g_Practice.hitVariablesSetIndicator == 0) {
        return;
    }
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING && g_Practice.always0_pitcherMayWindUpInd == 0) {
        return;
    }
    if (g_d_GameSettings.minigamesEnabled) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            bOD_bB_Pitcher_waitingForPitch();
            return;
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            bOD_bB_Pitcher_waitingForPitch();
            return;
        }
        controls = &g_Controls[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
        if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) != 0) {
            controls = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
        }
        if (g_Pitcher.AIInd != 0) {
            pitcherAI_prePitchSetConstants();
            return;
        }
    } else {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING) {
            practice_startPitchAfter90Frames();
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
            controls = &g_Practice.inputs[g_GameLogic.teamFielding];
        }
        if (waitingForPitch_checkForPickoffs() != 0) {
            return;
        }
        if (g_Pitcher.AIInd != 0) {
            pitcherAI_prePitchSetConstants();
            return;
        }
    }
    pitcherMovementOnMound();
    if (controls->newButtonInput & INPUT_BUTTON_A) {
        if (!g_d_GameSettings.minigamesEnabled && (controls->buttonInput & INPUT_TRIGGER_R)) {
            g_Pitcher.starPitchInd = 1;
        }
        if (g_Pitcher.starPitchInd == 0 && (controls->buttonInput & INPUT_BUTTON_DOWN)) {
            g_Pitcher.TypeOfPitch = PITCH_TYPE_CHANGE_UP;
        } else {
            g_Pitcher.framesAHeldForChargePitches = 1;
        }
        g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_WINDUP;
        g_Pitcher.currentStateFrameCounter = 0;
        g_Stats.snapshotState = 1;
    }
}

// .text:0x00074AC4 size:0x248 mapped:0x806B3B58
void pitcherMovementOnMound(void) {
    InputStruct* controls;
    f32 movement;
    controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    movement = 0.0f;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
        controls = &g_Practice.inputs[g_GameLogic.teamFielding];
    } else if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) !=
               0) {
        controls = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
    } else if (g_d_GameSettings.minigamesEnabled) {
        controls = &g_Controls[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
    }
    if (controls->buttonInput & INPUT_TRIGGER_L) {
        g_Pitcher.pitcherOffCenter = 1;
    }
    if (g_Pitcher.pitcherOffCenter != 0) {
        if (g_Pitcher.pitcher.x >= -pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_OFF_CENTER_STEP] && g_Pitcher.pitcher.x <= pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_OFF_CENTER_STEP]) {
            g_Pitcher.pitcherOffCenter = 0;
            g_Pitcher.pitcher.x = 0.0f;
        } else if (g_Pitcher.pitcher.x < 0.0f) {
            g_Pitcher.pitcher.x += pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_OFF_CENTER_STEP];
        } else {
            g_Pitcher.pitcher.x -= pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_OFF_CENTER_STEP];
        }
    } else {
        if (controls->buttonInput & INPUT_BUTTON_LEFT) {
            movement = -pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_STEP];
        } else if (controls->buttonInput & INPUT_BUTTON_RIGHT) {
            movement = pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_STEP];
        }
        g_Pitcher.pitcher.x = g_Pitcher.pitcher.x + movement;
        if (g_Pitcher.pitcher.x < pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MIN_X]) {
            g_Pitcher.pitcher.x = pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MIN_X];
        }
        if (g_Pitcher.pitcher.x > pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MAX_X]) {
            g_Pitcher.pitcher.x = pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MAX_X];
        }
    }
}

// .text:0x00074128 size:0x99C mapped:0x806B31BC
void pitchingWindUpFunction(void) {
    InputStruct* controls;
    controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
        controls = &g_Practice.inputs[g_GameLogic.teamFielding];
    } else if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) != 0) {
        controls = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
    } else if (g_d_GameSettings.minigamesEnabled) {
        if (MINIGAME_SELECTED_ORDER >= 0) {
            controls = &g_Controls[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
        }
    }
    if (g_Pitcher.framesAHeldForChargePitches != 0) {
        g_Pitcher.framesAHeldForChargePitches = g_Pitcher.framesAHeldForChargePitches + 1;
        if ((g_Pitcher.AIInd == 0 && !(controls->buttonInput & INPUT_BUTTON_A)) ||
            (g_Pitcher.AIInd == 1 && g_AiLogic.aIPitchType == AI_PITCH_TYPE_NONE)) {
            g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_NONE;
        } else {
            g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_CHARGING;
        }
        if (g_Pitcher.framesAHeldForChargePitches >= chargePitchFrames[VIDEO_RATE][CHARGE_PITCH_FRAMES_HOLD_TO_START]) {
            g_Pitcher.framesAHeldForChargePitches = 0;
        } else {
            return;
        }
    }
    SATURATING_INCREMENT(g_Pitcher.pitchTotalTimeCounter);
    if (g_Pitcher.pitchTotalTimeCounter == 1) {
        if (g_Pitcher.starPitchInd != 0 && !g_d_GameSettings.minigamesEnabled &&
            g_GameLogic.TeamStars[g_GameLogic.teamFielding] != 0 &&
            getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, 0) >= pitcherStaminaChangesAndPenalties[4] &&
            (inningSetting.starSkillsSetting != 0 || g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE)) {
            if (g_Pitcher.captainStarPitch == CAPTAIN_STAR_TYPE_NONE) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamFielding] >= starPowerCosts.regularStarCost &&
                    g_Pitcher.nonCaptainStarPitch != 0) {
                    setNonCaptainStarPitchTypeCode();
                } else {
                    g_Pitcher.starPitchInd = 0;
                }
            } else if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding] != g_Pitcher.rosterID &&
                       g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamFielding] >= starPowerCosts.nonCaptain_CaptainStarCost) {
                    g_Pitcher.starPitchType = g_Pitcher.captainStarPitch;
                } else {
                    g_Pitcher.starPitchInd = 0;
                }
            } else {
                if (g_GameLogic.TeamStars[g_GameLogic.teamFielding] >= starPowerCosts.captainStarCost) {
                    g_Pitcher.starPitchType = g_Pitcher.captainStarPitch;
                } else {
                    g_Pitcher.starPitchInd = 0;
                }
            }
        }
        initPitchStartCurve();
        g_Pitcher.pitchChargeFrames = 0;
        g_Pitcher.pitchChargeUp = 0.0f;
        g_Pitcher.pitchChargeUpAnimationProportion = 0.0f;
    }
    if (g_Pitcher.AIInd != 0) {
        if (g_AiLogic.aIPitchType == AI_PITCH_TYPE_CHARGE || g_AiLogic.aIPitchType == AI_PITCH_TYPE_CHANGE_UP) {
            if (g_AiLogic.aIPitchType != AI_PITCH_TYPE_CHANGE_UP) {
                if (g_AiLogic.aIPerfectCharge != 0) {
                    g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_PERFECT;
                } else {
                    g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_SLIDER;
                }
            }
            g_Pitcher.pitchChargeUp = 1.0f;
            g_Pitcher.pitchChargeFrames++;
            g_Pitcher.pitchChargeUpAnimationProportion = 1.0f - (f32)(g_Pitcher.windupCountdownUntilBallReleased - 1) /
                                                                                 (f32)g_Pitcher.chargePitchWindupFrames;
            if (g_Pitcher.pitchChargeUpAnimationProportion > 1.0f) {
                g_Pitcher.pitchChargeUpAnimationProportion = 1.0f;
            }
        } else if (g_Pitcher.starPitchInd != 0) {
            g_Pitcher.pitchChargeFrames++;
        }
    } else {
        if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_CHARGING || g_Pitcher.starPitchInd != 0 || g_Pitcher.ballHaloTrainInd_unused != 0) {
            if ((g_Pitcher.AIInd == 0 && (controls->buttonInput & INPUT_BUTTON_A)) ||
                (g_Pitcher.AIInd == 1 && g_AiLogic.aIPitchType == AI_PITCH_TYPE_CHARGE) || g_Pitcher.starPitchInd != 0 ||
                g_Pitcher.ballHaloTrainInd_unused != 0) {
                g_Pitcher.pitchChargeFrames++;
            } else {
                g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_SLIDER;
                if (g_Pitcher.windupCountdownUntilBallReleased < chargePitchFrames[VIDEO_RATE][CHARGE_PITCH_FRAMES_PERFECT_WINDOW]) {
                    g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_PERFECT;
                    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
                        playSoundEffect(SFX_CHARGE_RELEASE_PERFECT);
                    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
                               (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_PITCHING ||
                                (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING && g_Practice.practiceLevel == 1))) {
                        playSoundEffect(SFX_CHARGE_RELEASE_PERFECT);
                    }
                } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
                    playSoundEffect(SFX_CHARGE_RELEASE_NORMAL);
                } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
                           (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_PITCHING ||
                            (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING && g_Practice.practiceLevel == 1))) {
                    playSoundEffect(SFX_CHARGE_RELEASE_NORMAL);
                }
            }
            if (g_Pitcher.ChargePitchType != CHARGE_PITCH_TYPE_NONE) {
                g_Pitcher.pitchChargeUp = 1.0f - (f32)(g_Pitcher.windupCountdownUntilBallReleased - 1) /
                                                                  (f32)g_Pitcher.chargePitchWindupFrames;
                if (g_Pitcher.pitchChargeUp > 1.0f) {
                    g_Pitcher.pitchChargeUp = 1.0f;
                }
            } else {
                g_Pitcher.pitchChargeUp = 0.0f;
            }
            g_Pitcher.pitchChargeUpAnimationProportion = g_Pitcher.pitchChargeUp;
        } else if (g_Pitcher.ChargePitchType != CHARGE_PITCH_TYPE_NONE || g_Pitcher.TypeOfPitch == PITCH_TYPE_CHANGE_UP) {
            g_Pitcher.pitchChargeUpAnimationProportion = 1.0f - (f32)(g_Pitcher.windupCountdownUntilBallReleased - 1) /
                                                                                 (f32)g_Pitcher.chargePitchWindupFrames;
            if (g_Pitcher.pitchChargeUpAnimationProportion > 1.0f) {
                g_Pitcher.pitchChargeUpAnimationProportion = 1.0f;
            }
        }
    }
    g_Pitcher.windupCountdownUntilBallReleased = g_Pitcher.windupCountdownUntilBallReleased - 1;
    if (g_Pitcher.windupCountdownUntilBallReleased <= 0) {
        if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_CHARGING) {
            g_Pitcher.pitchChargeUp = RandomF32_Game_Range(pitchTypeFactors[11], pitchTypeFactors[12]);
            g_Pitcher.overChargeInd = 1;
        }
        pitchBeingReleased();
        if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT) {
            g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_PERFECT_PITCH;
            perfectPitchTrail_start();
        }
        if (g_Pitcher.specialPitchTypeCode != 1 && g_Pitcher.specialPitchTypeCode != 2 && g_Pitcher.specialPitchTypeCode != 3 &&
            g_Pitcher.nonCaptainStarPitchTriggeredType == 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
            g_GameLogic.PauseSimulationFrameCount = pitchReleaseFreezeFrames[VIDEO_RATE][1];
        } else {
            g_GameLogic.PauseSimulationFrameCount = pitchReleaseFreezeFrames[VIDEO_RATE][0];
        }
        if (g_GameLogic.PauseSimulationFrameCount != 0) {
            g_System.animationsFrozen = 1;
        }
        g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_IN_AIR;
        g_Pitcher.currentStateFrameCounter = 0;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY &&
            g_Minigame.bOD_KingBombInd == 0) {
            bobOmbFuseSpark_startAtPitch();
        }
    }
    g_Ball.ballPosition.x = g_Pitcher.ballCurrentPosition.x;
    g_Ball.ballPosition.y = g_Pitcher.ballCurrentPosition.y;
    g_Ball.ballPosition.z = g_Pitcher.ballCurrentPosition.z;
}

// .text:0x000740D0 size:0x58 mapped:0x806B3164
void setNonCaptainStarPitchTypeCode(void) {
    u8 type = g_Pitcher.nonCaptainStarPitch;
    g_Pitcher.nonCaptainStarPitchTriggeredType = type;
    switch (type) {
    case 1:
        g_Pitcher.specialPitchTypeCode = 0x10;
        break;
    case 2:
        g_Pitcher.specialPitchTypeCode = 0x11;
        break;
    case 3:
        g_Pitcher.specialPitchTypeCode = 0x12;
        break;
    }
}

// .text:0x00073FAC size:0x124 mapped:0x806B3040
void initPitchStartCurve(void) {
    g_Pitcher.pitchTarget.y = g_Batter.boxPosition.y;
    g_Pitcher.pitchTarget.x =
        LinearInterpolateToNewRange(g_Pitcher.pitcher.x, pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MIN_X], pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MAX_X], pitchTargetXRange[0], pitchTargetXRange[1]);
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
        g_Pitcher.pitchTarget.x = 0.0f;
    } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
        g_Pitcher.pitchTarget.x = RandomF32_Game_Range(-eggConstants[3], eggConstants[3]);
        g_Pitcher.pitchTarget.y = eggConstants[0];
        g_Pitcher.pitchTarget.z = RandomF32_Game_Range(eggConstants[1], eggConstants[2]);
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        f32 m = bOD_bB_maxMovement[g_Minigame.soloMinigameDifficulty];
        g_Pitcher.pitchTarget.x = RandomF32_Game_Range(-m, m);
    }
}

// .text:0x00073F2C size:0x80 mapped:0x806B2FC0
void pitch_updateInFlight(void) {
    SATURATING_INCREMENT(g_Pitcher.pitchTotalTimeCounter);
    SATURATING_INCREMENT(g_Ball.pitchHangtimeCounter);
    g_Pitcher.warioWaluStarAnimationStage = WARIO_WALUIGI_PITCH_STAGE_NONE;
    pitchInAirFunction();
}

// .text:0x00073DE8 size:0x144 mapped:0x806B2E7C
void pitch_updateAfterPassingBatter(void) {
    SATURATING_INCREMENT(g_Pitcher.pitchTotalTimeCounter);
    SATURATING_INCREMENT(g_Ball.postPitchResultCounter);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES &&
        (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
         g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL ||
         g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER)) {
        g_Pitcher.pitchCalledInd = 1;
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            bobOmbFuseSpark_stopAtPitch();
        }
    } else if (g_Pitcher.pitchCalledInd == 0) {
        pitchCall();
        return;
    }
    if (runnerStealing_TransitionToLiveViewIndicator() == 0) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE || g_Practice.goalReachedInd == 0) {
            if (g_Pitcher.currentStateFrameCounter > FRAMES(75)) {
                g_GameLogic.playBatterWalkupAnimation = 0;
                SetGameStatus(GAME_STATUS_DEFAULT);
            }
        }
        recordPlayStatsForReplay();
    }
}

// .text:0x000738A8 size:0x540 mapped:0x806B293C
void endAtBatNonHit(void) {
    int transitionFrames = AT_BAT_END_TRANSITION_FRAMES;

    SATURATING_INCREMENT(g_Pitcher.pitchTotalTimeCounter);
    SATURATING_INCREMENT(g_Pitcher.framesSinceAtBatEnded);
    if (g_d_GameSettings.minigamesEnabled) {
        return;
    }
    if (g_GameLogic.gameOverInd != 0) {
        transitionFrames += GAME_OVER_EXTRA_FRAMES;
    } else if (g_Batter.hitByPitch != 0) {
        transitionFrames = HIT_BY_PITCH_TRANSITION_FRAMES;
    } else {
        SATURATING_INCREMENT(g_Ball.postPitchResultCounter);
        if (runnerStealing_TransitionToLiveViewIndicator() != 0) {
            return;
        }
    }
    if (g_Pitcher.framesSinceAtBatEnded == 1) {
        if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutMissionID != SCOUT_MISSION_NONE && g_Stats.replayInd == 0) {
            scoutFlag_checkMissionSuccess();
            scoutState.scoutCountdown = 0xB4;
        }
        if ((g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) && g_RunningLogic.nOffensivePlayersOnField == 4) {
            if (g_Scores.halfInning != 0) {
                if (g_Scores.Inning >= g_Scores.inningLimit && g_Scores.scores[0].total == g_Scores.scores[1].total) {
                    QueueTextToDisplay(HUD_BANNER_GAME_END, 0);
                    g_GameLogic.gameOverInd = 1;
                } else if (g_Scores.mercyThreshold != 0) {
                    int lead = g_Scores.scores[g_GameLogic.battingTeamIsHome].total -
                               g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total + 1;
                    if (lead >= g_Scores.mercyThreshold) {
                        QueueTextToDisplay(HUD_BANNER_MERCY_END, 0);
                        g_GameLogic.gameOverInd = 1;
                    }
                }
            }
            g_Pitcher.walkedInRunInd = 1;
        }
    }
    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutMissionID != SCOUT_MISSION_NONE && g_Stats.replayInd == 0 &&
        scoutState.scoutFlag == 0) {
        scoutState.scoutCountdown = scoutState.scoutCountdown - 1;
        if (scoutState.scoutCountdown == 0x78) {
            g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 1;
        }
        transitionFrames = 120; // not scaled to the video rate
    }
    if (g_Pitcher.framesSinceAtBatEnded == 1) {
#if VERSION >= VERSION_JP // the demos don't limit the length of the fade
        if (transitionFrames > AT_BAT_END_TRANSITION_FRAMES) {
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = AT_BAT_END_TRANSITION_FRAMES - 1;
        } else
#endif
        {
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = transitionFrames - 1;
        }
    }
    if (g_Pitcher.framesSinceAtBatEnded == transitionFrames - 0xB) {
        if (g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] == 0) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
    } else if (g_Pitcher.framesSinceAtBatEnded == transitionFrames - FRAMES(30) - 1) {
        if (g_BatterAnimState.reactionFramesLeft > FRAMES(30) - 1) {
            g_Pitcher.framesSinceAtBatEnded -= 1;
        } else {
            determineIfReplayShouldPlay();
            if (g_Stats.replayPending != REPLAY_PENDING_NONE) {
                g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] = 1;
            }
        }
    } else if (g_Pitcher.framesSinceAtBatEnded >= transitionFrames) {
        g_GameLogic.hudHiddenBetweenPlays = 1;
        g_Ball.postPitchResultCounter = -1;
        g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_POST_HIT;
        g_Pitcher.currentStateFrameCounter = 0;
        if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
            recordBatterOut();
        } else if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK || g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
            advanceForcedRunners();
        }
#if VERSION >= VERSION_JP // the demos don't stop the streamed music before a replay
        if (g_Stats.replayPending != REPLAY_PENDING_NONE) {
            stopStreamedMusic();
        }
#endif
    }
}

// .text:0x00073850 size:0x58 mapped:0x806B28E4
void recordBatterOut(void) {
    int i;
    g_BallsStrikesOuts.outs++;
    for (i = 0; i < 3; i++) {
        if (g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[i] == -1) {
            g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[i] = 0;
            return;
        }
    }
}

// .text:0x0007372C size:0x124 mapped:0x806B27C0
void advanceForcedRunnersOnHitByPitch(void) {
    int i;
    int seenOther = 0;
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
        for (i = 1; i < 4; i++) {
            InMemRunnerType* r = &g_Runners[i];
            if (r->runnerStatus == RUNNER_STATUS_ON_FIELD ||
                r->runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
                if (seenOther == 0) {
                    r->currentBase = i;
                    running_advanceRunnerBases(i, 1);
                } else {
                    r->currentBase = r->startingBase_baseAchieved;
                    r->nextBase = (r->currentBase + 1) & 3;
                }
            } else {
                seenOther = 1;
            }
        }
    } else {
        for (i = 1; i < 4; i++) {
            InMemRunnerType* r = &g_Runners[i];
            if (r->runnerStatus != RUNNER_STATUS_ON_FIELD &&
                r->runnerStatus != RUNNER_STATUS_WALK_WHILE_STEALING) {
                break;
            }
            if (i == r->currentBase) {
                running_advanceRunnerBases(i, 1);
            }
        }
    }
    g_Runners[0].currentBase = 1;
    g_Runners[0].nextBase = 2;
}

// .text:0x00073718 size:0x14 mapped:0x806B27AC
void resetCounter(void) {
    g_Ball.postPitchResultCounter = -1;
}

// .text:0x000736CC size:0x4C mapped:0x806B2760
void resetBatterCount(void) {
    int i;
    for (i = 0; i < 3; i++) {
        if (g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[i] == -1) {
            g_BallsStrikesOuts.runnerIndexForEachOutThisPitch[i] = 0;
            return;
        }
    }
}

// .text:0x000735A8 size:0x124 mapped:0x806B263C
void handleHPBORRunnerAdvance(void) {
    int i;
    int seenOther = 0;
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
        for (i = 1; i < 4; i++) {
            InMemRunnerType* r = &g_Runners[i];
            if (r->runnerStatus == RUNNER_STATUS_ON_FIELD ||
                r->runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
                if (seenOther == 0) {
                    r->currentBase = i;
                    running_advanceRunnerBases(i, 1);
                } else {
                    r->currentBase = r->startingBase_baseAchieved;
                    r->nextBase = (r->currentBase + 1) & 3;
                }
            } else {
                seenOther = 1;
            }
        }
    } else {
        for (i = 1; i < 4; i++) {
            InMemRunnerType* r = &g_Runners[i];
            if (r->runnerStatus != RUNNER_STATUS_ON_FIELD &&
                r->runnerStatus != RUNNER_STATUS_WALK_WHILE_STEALING) {
                break;
            }
            if (i == r->currentBase) {
                running_advanceRunnerBases(i, 1);
            }
        }
    }
    g_Runners[0].currentBase = 1;
    g_Runners[0].nextBase = 2;
}

// .text:0x0007310C size:0x49C mapped:0x806B21A0
void pitchBeingReleased(void) {
    int character;
    VecXYZ ballCoords;
    if (g_Pitcher.starPitchInd != 0) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE || g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_FIELDING) {
            if (g_Pitcher.nonCaptainStarPitchTriggeredType != 0) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamFielding] >= starPowerCosts.regularStarCost) {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] -= starPowerCosts.regularStarCost;
                } else {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] = 0;
                }
            } else if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamFielding] != g_Pitcher.rosterID &&
                       g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamFielding] >= starPowerCosts.nonCaptain_CaptainStarCost) {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] -= starPowerCosts.nonCaptain_CaptainStarCost;
                } else {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] = 0;
                }
            } else {
                if (g_GameLogic.TeamStars[g_GameLogic.teamFielding] >= starPowerCosts.captainStarCost) {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] -= starPowerCosts.captainStarCost;
                } else {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] = 0;
                }
            }
        }
        g_AiLogic.nStarPitchesThrownThisAB++;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        if (g_Minigame.miniGameTurnCounter < 0xFE) {
            g_Minigame.miniGameTurnCounter++;
        } else {
            g_Minigame.miniGameTurnCounter = 0xFF;
        }
        if (g_Minigame.bB_pitchesRemainingInTurn != 0) {
            g_Minigame.bB_pitchesRemainingInTurn--;
        }
    }
    character = 0;
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER ||
        (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING)) {
        ballCoords.x = bOD_bB_pitchBallPos.x;
        ballCoords.y = bOD_bB_pitchBallPos.y;
        ballCoords.z = bOD_bB_pitchBallPos.z;
        ballCoords.y = -ballCoords.y;
    } else {
        if (g_d_GameSettings.minigamesEnabled) {
            character = g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER];
        }
        if (g_Pitcher.charID == CHAR_ID_PETEY) {
            getCharacterPartPosition(character, 9, &ballCoords);
        } else if (g_Pitcher.handedness == 0) {
            getCharacterPartPosition(character, 0x19, &ballCoords);
        } else {
            getCharacterPartPosition(character, 0x13, &ballCoords);
        }
    }
    g_Pitcher.pitchRelease.x = g_Pitcher.ballCurrentPosition.x = ballCoords.x;
    g_Pitcher.pitchRelease.y = g_Pitcher.ballCurrentPosition.y = -ballCoords.y;
    g_Pitcher.pitchRelease.z = g_Pitcher.ballCurrentPosition.z = ballCoords.z;
    if (g_Pitcher.nonCaptainStarPitchTriggeredType != 0) {
        g_Pitcher.TypeOfPitch = PITCH_TYPE_CURVE;
    } else if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
        g_Pitcher.specialPitchTypeCode = g_Pitcher.starPitchType + 3;
        g_Pitcher.TypeOfPitch = pitchTypeByCaptainStarPitch[g_Pitcher.specialPitchTypeCode - 4];
    } else if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CHANGE_UP) {
        g_Pitcher.specialPitchTypeCode = 3;
    } else {
        g_Pitcher.specialPitchTypeCode = 1;
        if (g_Pitcher.ChargePitchType >= CHARGE_PITCH_TYPE_CHARGING) {
            g_Pitcher.TypeOfPitch = PITCH_TYPE_CHARGE;
        } else {
            g_Pitcher.TypeOfPitch = PITCH_TYPE_CURVE;
        }
    }
    adjustPitchCurveSpeedCursedBall();
    pitchSetPhysicsConstants();
    g_Ball.framesSinceHit = -1;
    g_Ball.pitchHangtimeCounter = 0;
    g_Ball.postPitchResultCounter = -1;
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_IN_AIR;
    g_Ball.ballState = BALL_STATE_HIT;
    g_Pitcher.pitchCurveAccelX = 0.0f;
    g_Pitcher.pitchCurveAccelY = 0.0f;
    g_Pitcher.pitchCurveAccelRampX = 0.0f;
    g_Pitcher.pitchCurveAccelRampY = 0.0f;
    g_Pitcher.cancelParabolicAdjustmentInd = 0;
    g_Pitcher.strikeZoneProcessNumber = 0;
    g_Pitcher.nPickoffAttempts = 0;
    g_Pitcher._10C[1] = 0.0f;
    g_Pitcher._10C[2] = 0.0f;
    g_Minigame._1911 = 0;
    sndFXKeyOff(lbl_3_bss_172C[0]);
    batterAISwingEarlyOrLate();
    if (g_Pitcher.nPitchesThisAB < 0xFE) {
        g_Pitcher.nPitchesThisAB++;
    } else {
        g_Pitcher.nPitchesThisAB = 0xFF;
    }
    pitchInAirFunction();
    incrementPitchCount();
    if (g_Pitcher.AIInd == 0 && (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT || g_Pitcher.nonCaptainStarPitchTriggeredType != 0 ||
                                 g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE)) {
        if (g_d_GameSettings.minigamesEnabled) {
            rumblePlayer(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER], 2);
        } else {
            rumblePlayer(TEAM_RUMBLE_PLAYER(g_GameLogic.teamFielding), 2);
        }
    }
}

// .text:0x00072CA8 size:0x464 mapped:0x806B1D3C
void adjustPitchCurveSpeedCursedBall(void) {
    f32 cursedBall = g_Pitcher.cursedBallStat;
    f32 curveControl = g_Pitcher.curveControlStat;
    f32 curve = g_Pitcher.curveStat;
    f32 speedLoss;

    if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
        g_Pitcher.pitchSpeed = pitchConstantsArray[VIDEO_RATE][g_Pitcher.specialPitchTypeCode][0];
        g_Pitcher.calced_cursedBall = 100;
        g_Pitcher.calced_curveControl = 100;
        g_Pitcher.calced_curve = 100;
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
            g_Pitcher.pitchSpeed = RandomInt_Game_Range(yoshiBirdoStarPitchRanges[0], yoshiBirdoStarPitchRanges[1]);
        }
    } else {
        if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT || g_Pitcher.nonCaptainStarPitchTriggeredType == 2) {
            g_Pitcher.pitchSpeed = (f32)g_Pitcher.fastBallSpeed * pitchTypeFactors[10];
        } else if (g_Pitcher.ChargePitchType != CHARGE_PITCH_TYPE_NONE) {
            if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_CHARGING) {
                g_Pitcher.ChargePitchType = CHARGE_PITCH_TYPE_SLIDER;
            }
            speedLoss = pitchTypeFactors[9] * ((f32)g_Pitcher.fastBallSpeed - (f32)g_Pitcher.curveBallSpeed);
            speedLoss *= maxPitchCharge - g_Pitcher.pitchChargeUp;
            g_Pitcher.pitchSpeed = g_Pitcher.fastBallSpeed - (int)speedLoss;
        } else {
            if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CHANGE_UP) {
                g_Pitcher.pitchSpeed = g_Pitcher.curveBallSpeed;
            } else {
                g_Pitcher.pitchSpeed = g_Pitcher.curveBallSpeed;
            }
        }
        if (g_Pitcher.ChargePitchType >= CHARGE_PITCH_TYPE_SLIDER || g_Pitcher.TypeOfPitch == PITCH_TYPE_CHANGE_UP || g_Pitcher.nonCaptainStarPitchTriggeredType == 2 ||
            g_Pitcher.nonCaptainStarPitchTriggeredType == 3) {
            cursedBall = cursedBall * pitchTypeFactors[8];
            curveControl = curveControl * pitchTypeFactors[5];
            curve = curve * pitchTypeFactors[2];
        }
        if (g_Pitcher.nonCaptainStarPitchTriggeredType == 0 &&
            getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, 0) < pitcherStaminaChangesAndPenalties[3]) {
            if (g_Pitcher.ChargePitchType != CHARGE_PITCH_TYPE_NONE) {
                g_Pitcher.pitchSpeed = (f32)g_Pitcher.pitchSpeed * -(0.01f * (f32)pitcherStaminaChangesAndPenalties[6] - 1.0f);
            } else if (g_Pitcher.TypeOfPitch != PITCH_TYPE_CHANGE_UP) {
                curve = curve * -(0.01f * (f32)pitcherStaminaChangesAndPenalties[5] - 1.0f);
            }
            curveControl = curveControl * -(0.01f * (f32)pitcherStaminaChangesAndPenalties[7] - 1.0f);
            cursedBall = cursedBall * -(0.01f * (f32)pitcherStaminaChangesAndPenalties[8] - 1.0f);
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
            g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
            g_Pitcher.pitchSpeed = g_Minigame.minigamePitchSpeedAdjustment;
        }
        g_Pitcher.calced_cursedBall = cursedBall;
        g_Pitcher.calced_curveControl = curveControl;
        g_Pitcher.calced_curve = curve;
    }
}

// Steps the pitch frame by frame until it passes the target. veloZ is slowed in place.
static inline void findFrameWhenUnhittable(f32 ballZ, f32* veloZ) {
    int frame;
    for (frame = 1; frame < 0xFFFF; frame++) {
        f32 newVelo;
        if (ballZ <= g_Pitcher.moundZ && g_Pitcher.pitchInAirInd == 0) {
            g_Pitcher.pitchInAirInd = frame;
        }
        if (ballZ <= g_Pitcher.pitchZ_whenAirResistanceStarts) {
            if (g_Pitcher.frameBallCanStartBeingControlled == 0) {
                g_Pitcher.frameBallCanStartBeingControlled = frame;
            }
            newVelo = *veloZ - *veloZ * g_Pitcher.airResistance_veloAdj;
            if (newVelo < -0.05f) {
                *veloZ = newVelo;
            }
        }
        *veloZ = *veloZ * g_Pitcher.decelerationFactor;
        ballZ = ballZ + *veloZ;
        if (ballZ <= g_Pitcher.pitchTarget.z) {
            g_Pitcher.frameWhenUnhittable = frame;
            break;
        }
    }
}

// .text:0x00072768 size:0x540 mapped:0x806B17FC
void pitchSetPhysicsConstants(void) {
    InputStruct* controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    s16* pc;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 veloZ;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
        controls = &g_Practice.inputs[g_GameLogic.teamFielding];
    } else if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) != 0) {
        controls = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
    } else if (g_d_GameSettings.minigamesEnabled && MINIGAME_SELECTED_ORDER >= 0) {
        controls = &g_Controls[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
    }
    pc = pitchConstantsArray[VIDEO_RATE][g_Pitcher.specialPitchTypeCode];
    dx = g_Pitcher.pitchTarget.x - g_Pitcher.ballCurrentPosition.x;
    dy = g_Pitcher.pitchTarget.y - g_Pitcher.ballCurrentPosition.y;
    dz = g_Pitcher.ballCurrentPosition.z - g_Pitcher.pitchTarget.z;
    g_Pitcher.ballVelocity.z = -(g_Pitcher.pitchSpeed / g_Pitcher.pitchSpeedScaler);
    g_Pitcher.ballVelocity.x = -(dx * g_Pitcher.ballVelocity.z / dz);
    g_Pitcher.ballVelocity.y = -(dy * g_Pitcher.ballVelocity.z / dz);
    g_Pitcher.moundZ = 18.44f;
    g_Pitcher.pitchZ_whenAirResistanceStarts = g_Pitcher.moundZ * (100 - pc[4]) / 100.0f;
    g_Pitcher.airResistance_veloAdj = 0.001f * pc[3];
    veloZ = g_Pitcher.ballVelocity.z;
    findFrameWhenUnhittable(g_Pitcher.ballCurrentPosition.z, &veloZ);
    g_Pitcher.verticalGlobalParabolicVelo = (f32)pc[5];
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
        g_Pitcher.verticalGlobalParabolicVelo = (f32)RandomInt_Game_Range(yoshiBirdoStarPitchRanges[2], yoshiBirdoStarPitchRanges[3]);
    }
    g_Pitcher.verticalOffsetParabolaMidpoint =
        ((f32)g_Pitcher.frameWhenUnhittable / 2.0f) *
        (g_Pitcher.verticalGlobalParabolicVelo * ((f32)g_Pitcher.frameWhenUnhittable / 2.0f)) / PARABOLA_COEF_SCALE;
    g_Pitcher.horizontalGlobalParabolicVelo = (f32)pc[6];
    if (g_Pitcher.handedness != 0) {
        g_Pitcher.horizontalGlobalParabolicVelo = -g_Pitcher.horizontalGlobalParabolicVelo;
    }
    g_Pitcher.horizontalOffsetParabolaMidpoint =
        ((f32)g_Pitcher.frameWhenUnhittable / 2.0f) *
        (g_Pitcher.horizontalGlobalParabolicVelo * ((f32)g_Pitcher.frameWhenUnhittable / 2.0f)) / PARABOLA_COEF_SCALE;
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
        if (g_Pitcher.AIInd != 0) {
            g_Pitcher.warioWaluStarPitchRightLeft = RandomInt_Game(2);
        } else if (controls->buttonInput & INPUT_BUTTON_RIGHT) {
            g_Pitcher.warioWaluStarPitchRightLeft = 0;
        } else if (controls->buttonInput & INPUT_BUTTON_LEFT) {
            g_Pitcher.warioWaluStarPitchRightLeft = 1;
        } else {
            g_Pitcher.warioWaluStarPitchRightLeft = RandomInt_Game(2);
        }
    }
    if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSER || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSERJR) {
        int bi = (g_Pitcher.starPitchType - CAPTAIN_STAR_TYPE_BOWSER) * 5;
        g_Pitcher.bulletPitchLoopFrames = RandomInt_Game_Range(bulletBallConstants[VIDEO_RATE][bi], bulletBallConstants[VIDEO_RATE][bi + 1]);
        g_Pitcher.bulletPitchLoopStartingFrame = RandomInt_Game_Range(bulletBallConstants[VIDEO_RATE][bi + 2], bulletBallConstants[VIDEO_RATE][bi + 3]);
        g_Pitcher.frameWhenUnhittable = g_Pitcher.frameWhenUnhittable + g_Pitcher.bulletPitchLoopFrames;
    }
}

// .text:0x00071248 size:0x1520 mapped:0x806B02DC
void pitchInAirFunction(void) {
    f32 ground;
    f32 amp;
    f32 sinVal;
    f32 prop;
    f32 d;
    f32 bounceZ;
    f32 bounceX;
    VecSrcDst probe;
    CollisionStruct hit;
    u32 collType;
    int stadium;
    int idx;

    if (g_Pitcher.eggBallBounceNumber != 0) {
        g_Pitcher.framesSinceFirstEggBounce = g_Pitcher.framesSinceFirstEggBounce + 1;
    }
    g_Pitcher.ballLastPosition.x = g_Pitcher.ballCurrentPosition.x;
    g_Pitcher.ballLastPosition.y = g_Pitcher.ballCurrentPosition.y;
    g_Pitcher.ballLastPosition.z = g_Pitcher.ballCurrentPosition.z;
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && g_Minigame.ballStoppedBreakingWallsInd) {
        g_Pitcher.ballVelocity.y = g_Pitcher.ballVelocity.y - g_Ball.physicsSubstruct.gravity;
        g_Pitcher.ballCurrentPosition.x = g_Pitcher.ballCurrentPosition.x + g_Pitcher.ballVelocity.x;
        g_Pitcher.ballCurrentPosition.z = g_Pitcher.ballCurrentPosition.z + g_Pitcher.ballVelocity.z;
        g_Pitcher.ballCurrentPosition.y = g_Pitcher.ballCurrentPosition.y + g_Pitcher.ballVelocity.y;
        if (g_Ball.ballPosition.y < g_Ball.groundYForBounces) {
            g_Pitcher.ballCurrentPosition.y = g_Ball.groundYForBounces;
            stadium = g_d_GameSettings.StadiumID;
            g_Pitcher.ballVelocity.x = g_Pitcher.ballVelocity.x * ballBounceConstants[VIDEO_RATE][stadium].rollingSpeedKept;
            g_Pitcher.ballVelocity.z = g_Pitcher.ballVelocity.z * ballBounceConstants[VIDEO_RATE][stadium].rollingSpeedKept;
            g_Pitcher.ballVelocity.y = g_Pitcher.ballVelocity.y * -ballBounceConstants[VIDEO_RATE][stadium].yOtherBouncesSpeedKept;
        }
        g_Ball.ballPosition.x = g_Pitcher.ballCurrentPosition.x;
        g_Ball.ballPosition.y = g_Pitcher.ballCurrentPosition.y;
        g_Ball.ballPosition.z = g_Pitcher.ballCurrentPosition.z;
    } else {
        do {
            if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSER || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSERJR) {
                if (g_Ball.pitchHangtimeCounter >= g_Pitcher.bulletPitchLoopStartingFrame &&
                    g_Pitcher.bulletPitchStageCode == BULLET_PITCH_STAGE_BEFORE_LOOP) {
                    g_Pitcher.bulletPitchStageCode = BULLET_PITCH_STAGE_LOOPING;
                }
                if (g_Pitcher.bulletPitchStageCode == BULLET_PITCH_STAGE_LOOPING) {
                    bulletPitch_updateLoop();
                    break;
                }
            }
            if (g_Pitcher.ballCurrentPosition.z <= g_Pitcher.pitchZ_whenAirResistanceStarts) {
                d = g_Pitcher.ballVelocity.z - g_Pitcher.ballVelocity.z * g_Pitcher.airResistance_veloAdj;
                if (d < -0.05f) {
                    g_Pitcher.ballVelocity.z = d;
                    g_Pitcher.ballVelocity.x -= g_Pitcher.ballVelocity.x * g_Pitcher.airResistance_veloAdj;
                    g_Pitcher.ballVelocity.y -= g_Pitcher.ballVelocity.y * g_Pitcher.airResistance_veloAdj;
                }
            }
            pitchCurve();
            g_Pitcher.ballVelocity.x = g_Pitcher.ballVelocity.x * g_Pitcher.decelerationFactor;
            g_Pitcher.ballVelocity.y = g_Pitcher.ballVelocity.y * g_Pitcher.decelerationFactor;
            g_Pitcher.ballVelocity.z = g_Pitcher.ballVelocity.z * g_Pitcher.decelerationFactor;
            updatePitchYParabola();
            updatePitchXParabola();
            g_Pitcher.ballVelocity.x = g_Pitcher.ballVelocity.x + g_Pitcher.pitchCurveAccelX;
            g_Pitcher.ballCurrentPosition.x = g_Pitcher.ballCurrentPosition.x + g_Pitcher.ballVelocity.x;
            g_Pitcher.ballCurrentPosition.y = g_Pitcher.ballCurrentPosition.y + g_Pitcher.ballVelocity.y;
            g_Pitcher.ballCurrentPosition.z = g_Pitcher.ballCurrentPosition.z + g_Pitcher.ballVelocity.z;
        } while (0);
        g_Ball.ballPosition.x = g_Pitcher.ballCurrentPosition.x + g_Pitcher.pitchX_parabolicAdjustment;
        g_Ball.ballPosition.y = g_Pitcher.ballCurrentPosition.y + g_Pitcher.pitchY_parabolicAdjustment;
        g_Ball.ballPosition.z = g_Pitcher.ballCurrentPosition.z;
        if ((g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSER || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSERJR) && g_Pitcher.bulletPitchStageCode == BULLET_PITCH_STAGE_LOOPING) {
            g_Ball.ballPosition.x += g_Pitcher.starPitchPositionAdjustment.x;
            g_Ball.ballPosition.y += g_Pitcher.starPitchPositionAdjustment.y;
            g_Ball.ballPosition.z += g_Pitcher.starPitchPositionAdjustment.z;
        }
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO) {
            d = warioStarPitchOffsetAndDistances[1] - g_Ball.ballPosition.z;
            if (d >= 0.0f) {
                d = d / warioStarPitchOffsetAndDistances[1];
                g_Pitcher.starPitchPositionAdjustment.x = warioStarPitchOffsetAndDistances[0] * d;
                if (g_Pitcher.warioWaluStarPitchRightLeft != 0) {
                    g_Pitcher.starPitchPositionAdjustment.x = -g_Pitcher.starPitchPositionAdjustment.x;
                }
                g_Ball.ballPosition.x += g_Pitcher.starPitchPositionAdjustment.x;
                if (g_Pitcher.warioWaluStarHasPlayedSound == 0) {
                    playSoundEffect(SFX_STAR_PITCH_SWERVE);
                }
                g_Pitcher.warioWaluStarAnimationStage = WARIO_WALUIGI_PITCH_STAGE_SWERVING;
                if (g_Ball.ballPosition.z < warioStarPitchOffsetAndDistances[2]) {
                    g_Pitcher.warioWaluStarAnimationStage = WARIO_WALUIGI_PITCH_STAGE_LATE_SWERVE;
                }
                g_Pitcher.warioWaluStarHasPlayedSound = g_Pitcher.warioWaluStarHasPlayedSound + 1;
            }
        } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) {
            d = waluigiStarPitchOffsetAndDistances[1] - g_Ball.ballPosition.z;
            if (d >= 0.0f) {
                d = d / waluigiStarPitchOffsetAndDistances[1];
                amp = waluigiStarPitchOffsetAndDistances[0] * d;
                if (d > 1.0f) {
                    d = 1.0f;
                }
                sinVal = SINF(4.712389f * d);
                g_Pitcher.starPitchPositionAdjustment.x = 2.0f * amp * -sinVal + -amp;
                if (g_Pitcher.warioWaluStarPitchRightLeft != 0) {
                    g_Pitcher.starPitchPositionAdjustment.x = -g_Pitcher.starPitchPositionAdjustment.x;
                }
                g_Ball.ballPosition.x += g_Pitcher.starPitchPositionAdjustment.x;
                if (g_Pitcher.warioWaluStarHasPlayedSound == 0) {
                    playSoundEffect(SFX_STAR_PITCH_SWERVE);
                }
                g_Pitcher.warioWaluStarAnimationStage = WARIO_WALUIGI_PITCH_STAGE_SWERVING;
                if (g_Ball.ballPosition.z < waluigiStarPitchOffsetAndDistances[2]) {
                    g_Pitcher.warioWaluStarAnimationStage = WARIO_WALUIGI_PITCH_STAGE_LATE_SWERVE;
                }
                g_Pitcher.warioWaluStarHasPlayedSound = g_Pitcher.warioWaluStarHasPlayedSound + 1;
            }
        }
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_PEACH || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DAISY) {
            idx = g_Pitcher.starPitchType - CAPTAIN_STAR_TYPE_PEACH;
            prop = (f32)g_Ball.pitchHangtimeCounter / (f32)g_Pitcher.frameWhenUnhittable;
            if (prop >= pitchSpeedScaler[VIDEO_RATE][PITCH_SPEED_SCALER_EFFECT_FROM + idx] && prop <= pitchSpeedScaler[VIDEO_RATE][PITCH_SPEED_SCALER_EFFECT_TO + idx]) {
                g_Pitcher.peachDaisyAnimationHappened = 1;
                g_Pitcher.peachDaisyStarAnimationOn = g_Pitcher.peachDaisyStarAnimationOn + 1;
            } else {
                g_Pitcher.peachDaisyStarAnimationOn = 0;
            }
        }
        ground = g_Ball.groundYForBounces;
        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
            ground = eggConstants[0];
        }
        if (g_Ball.ballPosition.y < ground) {
            if ((g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) &&
                (g_Pitcher.eggBallBounceNumber == 0 || g_Pitcher.eggBallBounceNumber == 1)) {
                eggPitch_setNextBounce();
            } else {
                g_Pitcher.eggBallBounceNumber = g_Pitcher.eggBallBounceNumber + 1;
                g_Pitcher.cancelParabolicAdjustmentInd = 1;
                g_Ball.ballPosition.y = ground;
                g_Pitcher.ballCurrentPosition.y = ground;
                g_Pitcher.ballVelocity.y = -(g_Ball.ballPosition.y - g_Ball.pastCoordinates[0].y);
                g_Pitcher.ballVelocity.y = g_Pitcher.ballVelocity.y * pitchInDirtBounceFactors[1];
                d = dolsqrtf2(g_Pitcher.ballVelocity.x * g_Pitcher.ballVelocity.x +
                              g_Pitcher.ballVelocity.z * g_Pitcher.ballVelocity.z);
                if (d < 0.01f) {
                    d = 0.01f;
                }
                bounceZ = g_Pitcher.ballVelocity.z / d;
                bounceX = g_Pitcher.ballVelocity.x / d;
                g_Pitcher.ballVelocity.x = 0.15f * bounceX;
                g_Pitcher.ballVelocity.z = 0.15f * bounceZ;
                g_Pitcher.pitchCurveAccelX = 0.0f;
                g_Pitcher.pitchCurveAccelY = 0.0f;
                playSoundEffect(SFX_BALL_BOUNCE);
            }
        }
        {
            const f32* batterZ = &g_Batter.batPosition.z;

            g_Pitcher.framesUntilBallReachesBatterZ =
                estimateXAndFrameAtBatterZ(&g_Pitcher.pitchXAtBatterNoCurve, *batterZ, FALSE);
            estimateXAndFrameAtBatterZ(&g_Pitcher.pitchXAtBatterWithCurve, *batterZ, TRUE);
        }
        if (g_Pitcher.framesUntilPitchGetsToBatter < 0) {
            g_Pitcher.framesUntilPitchGetsToBatter = g_Pitcher.framesUntilBallReachesBatterZ + g_Ball.pitchHangtimeCounter;
        }
        pitch_checkHitByPitch();
        if (g_Pitcher.strikeZoneProcessNumber == STRIKE_CHECK_ENTRY &&
            g_Ball.ballPosition.z < g_Pitcher.strikeCheckZ[STRIKE_CHECK_ENTRY]) {
            checkPitchAtStrikePlane(STRIKE_CHECK_ENTRY);
            g_Pitcher.strikeZoneProcessNumber = STRIKE_CHECK_EXIT;
        }
        if (g_Pitcher.strikeZoneProcessNumber <= STRIKE_CHECK_EXIT &&
            g_Ball.ballPosition.z < g_Pitcher.strikeCheckZ[STRIKE_CHECK_EXIT]) {
            if (g_Pitcher.calledStrikeInd == 0) {
                checkPitchAtStrikePlane(STRIKE_CHECK_EXIT);
            }
            g_Pitcher.strikeZoneProcessNumber = STRIKE_CHECK_PLANE_COUNT;
        }
        if (g_Ball.ballPosition.z >= g_Pitcher.centerOfStrikeZone.z) {
            g_Pitcher.framesUntilUnhittable = g_Pitcher.frameWhenUnhittable - g_Ball.pitchHangtimeCounter;
        }
        if (g_Ball.ballPosition.z < -3.0f) {
            g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_NO_CONTACT;
            g_Pitcher.currentStateFrameCounter = 0;
            g_Pitcher.pitchDidntResultInLiveBallInd = 1;
            if (g_Pitcher.pitchSpeed >= 0x91) {
                playSoundEffect(SFX_PITCH_MISS_FAST);
            } else {
                playSoundEffect(SFX_PITCH_MISS_SLOW);
            }
        }
        {
            f32 relX;
            f32 deltaY;
            f32 deltaZ;
            f32 deltaX;
            f32 deltaPlateZ;

            deltaX = g_Pitcher.ballCurrentPosition.x - g_Pitcher.pitchRelease.x;
            deltaZ = g_Pitcher.ballCurrentPosition.z - g_Pitcher.pitchRelease.z;
            deltaY = g_Pitcher.ballCurrentPosition.y - g_Pitcher.pitchRelease.y;
            relX = g_Pitcher.pitchRelease.x;
            g_Pitcher.frontOfPlateZ2 = g_Pitcher.pitchTarget.z;
            deltaPlateZ = g_Pitcher.pitchTarget.z - g_Pitcher.pitchRelease.z;
            // Both projections use the release X coordinate as the base.
            g_Pitcher.pitchLinearInterpolateX = relX + (deltaX * deltaPlateZ) / deltaZ;
            g_Pitcher.pitchLinearInterpolateY = relX + (deltaY * deltaPlateZ) / deltaZ;
        }
        if (g_Batter.hitByPitch != 0) {
            handleHitByPitch();
            g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_HIT_BY_PITCH;
            g_Pitcher.currentStateFrameCounter = 0;
            g_Pitcher.pitchDidntResultInLiveBallInd = 1;
        }
    }
    probe.src.x = g_Ball.ballPosition.x;
    probe.src.y = -g_Ball.ballPosition.y;
    probe.src.z = g_Ball.ballPosition.z;
    probe.dst.x = g_Ball.ballPosition.x;
    probe.dst.y = 10.0f;
    probe.dst.z = g_Ball.ballPosition.z;
#ifndef __MWERKS__
    hit.position.y = 0.0f; // read below even when nothing was hit; the original finds old stack data there
#endif
    collType = checkCollision(&probe, &hit, 0, FALSE);
    g_Ball.prevCollisionCode = g_Ball.collisionCode;
    g_Ball.physicsSubstruct.twoFrameLookback[1] = -hit.position.y;
    if (collType != BALL_COLLISION_TYPE_NONE) {
        g_Ball.collisionCode = collType;
    }
}

// .text:0x00070EF4 size:0x354 mapped:0x806AFF88
void pitchCurve(void) {
    f32 curve;
    f32 frames;
    s16* pc;
    InputStruct* controls;
    int dir = 0;
    controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    pc = pitchConstantsArray[VIDEO_RATE][g_Pitcher.specialPitchTypeCode];
    g_Pitcher.pitchCurveAccelX = 0.0f;
    g_Pitcher.pitchCurveAccelY = 0.0f;
    if (g_Pitcher.cancelParabolicAdjustmentInd == 0 && g_Pitcher.calced_curve != 0) {
        curve = LinearInterpolateToNewRange((f32)g_Pitcher.calced_curve, 1.0f, 100.0f,
                                            (f32)pc[1],
                                            (f32)pc[2]);
        curve = 0.00005f * curve;
        if (g_Pitcher.AIInd != 0) {
            dir = aiPitchCurveDirection(curve);
        } else {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
                controls = &g_Practice.inputs[g_GameLogic.teamFielding];
            } else if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) !=
                       0) {
                controls = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
            } else if (g_d_GameSettings.minigamesEnabled) {
                controls = &g_Controls[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
            }
            if (controls->buttonInput & INPUT_BUTTON_LEFT) {
                dir = -1;
            } else if (controls->buttonInput & INPUT_BUTTON_RIGHT) {
                dir = 1;
            }
        }
        frames = LinearInterpolateToNewRange((f32)g_Pitcher.calced_curveControl, 1.0f, 100.0f,
                                             curveControlFrames_CursedBallMult[VIDEO_RATE][0], curveControlFrames_CursedBallMult[VIDEO_RATE][1]);
        if (frames < 1.0f) {
            frames = 1.0f;
        }
        if (dir == 0) {
            f32 step = curve / frames;
            if (g_Pitcher.pitchCurveAccelRampX < 0.0f) {
                g_Pitcher.pitchCurveAccelRampX += step;
                if (g_Pitcher.pitchCurveAccelRampX > 0.0f) {
                    g_Pitcher.pitchCurveAccelRampX = 0.0f;
                }
            } else {
                g_Pitcher.pitchCurveAccelRampX -= step;
                if (g_Pitcher.pitchCurveAccelRampX < 0.0f) {
                    g_Pitcher.pitchCurveAccelRampX = 0.0f;
                }
            }
        } else {
            g_Pitcher.pitchCurveAccelRampX += curve * (f32)dir / frames;
            if (dir < 0) {
                if (g_Pitcher.pitchCurveAccelRampX < -curve) {
                    g_Pitcher.pitchCurveAccelRampX = -curve;
                }
            } else if (g_Pitcher.pitchCurveAccelRampX > curve) {
                g_Pitcher.pitchCurveAccelRampX = curve;
            }
        }
        g_Pitcher.pitchCurveAccelX = g_Pitcher.pitchCurveAccelRampX;
        if (dir != 0) {
            g_Pitcher.anyCurveInput = 1;
        }
    }
}

// .text:0x00070B94 size:0x360 mapped:0x806AFC28
void pitch_updateYParabola(void) {
    updatePitchYParabola();
}

// .text:0x00070AEC size:0xA8 mapped:0x806AFB80
void updatePitchXParabola(void) {
    if (g_Pitcher.cancelParabolicAdjustmentInd != 0) {
        g_Pitcher.pitchX_parabolicAdjustment = 0.0f;
    } else {
        f32 t = g_Ball.pitchHangtimeCounter - g_Pitcher.frameWhenUnhittable / 2.0f;
        g_Pitcher.pitchX_parabolicAdjustment =
            g_Pitcher.horizontalOffsetParabolaMidpoint - t * (g_Pitcher.horizontalGlobalParabolicVelo * t) / PARABOLA_COEF_SCALE;
    }
}

// .text:0x000709B4 size:0x138 mapped:0x806AFA48
void bulletPitch_updateLoop(void) {
    f32 sinA;
    f32 cosA;
    f32 angle;
    f32 loopRadius;
    g_Pitcher.bulletPitchFrameCounter++;
    if (g_Pitcher.bulletPitchFrameCounter >= g_Pitcher.bulletPitchLoopFrames) {
        g_Pitcher.bulletPitchStageCode = BULLET_PITCH_STAGE_LOOP_DONE;
    } else {
        angle = (f32)g_Pitcher.bulletPitchFrameCounter / (f32)g_Pitcher.bulletPitchLoopFrames;
        angle *= 6.2831855f;
        angle += 3.1415927f;
        getComponentsFromRad(angle, &sinA, &cosA);
        loopRadius = 0.01f * (f32)bulletBallConstants[VIDEO_RATE][g_Pitcher.starPitchType * 5 - 0x1F];
        g_Pitcher.starPitchPositionAdjustment.y = sinA * loopRadius + loopRadius;
        g_Pitcher.starPitchPositionAdjustment.z = cosA * loopRadius;
        g_Pitcher.starPitchPositionAdjustment.x = 0.0f;
        g_Pitcher.bulletPitchLoopAngleRadians = angle;
    }
}

// .text:0x00070838 size:0x17C mapped:0x806AF8CC
void eggPitch_setNextBounce(void) {
    f32 dz;
    f32 dy;
    f32 dx;
    if (g_Pitcher.eggBallBounceNumber == 0) {
        g_Pitcher.pitchTarget.x = RandomF32_Game_Range(-eggConstants[6], eggConstants[6]);
        g_Pitcher.pitchTarget.y = eggConstants[0];
        g_Pitcher.eggBallBounceZLoc = RandomF32_Game_Range(eggConstants[4], eggConstants[5]);
        g_Pitcher.pitchTarget.z = 0.5f * (g_Pitcher.eggBallBounceZLoc + g_Pitcher.pitchTarget.z);
    } else {
        g_Pitcher.pitchTarget.x = RandomF32_Game_Range(-eggConstants[7], eggConstants[7]);
        g_Pitcher.pitchTarget.y = eggConstants[0];
        g_Pitcher.pitchTarget.z = g_Pitcher.centerOfStrikeZone.z;
    }
    g_Pitcher.pitchSpeed = RandomInt_Game_Range(yoshiBirdoStarPitchRanges[4], yoshiBirdoStarPitchRanges[5]);
    g_Pitcher.eggBallBounceNumber++;
    dx = g_Pitcher.pitchTarget.x - g_Pitcher.ballCurrentPosition.x;
    dy = g_Pitcher.pitchTarget.y - g_Pitcher.ballCurrentPosition.y;
    dz = g_Pitcher.ballCurrentPosition.z - g_Pitcher.pitchTarget.z;
    g_Pitcher.ballVelocity.z = -((f32)g_Pitcher.pitchSpeed / g_Pitcher.pitchSpeedScaler);
    g_Pitcher.framesSinceFirstEggBounce = 0;
    g_Pitcher.ballVelocity.x = -(dx * g_Pitcher.ballVelocity.z / dz);
    g_Pitcher.ballVelocity.y = -(dy * g_Pitcher.ballVelocity.z / dz);
}

// .text:0x00070768 size:0xD0 mapped:0x806AF7FC
int estimateXAndFrameAtBatterZ(f32* outX, f32 z, BOOL applyCurve) {
    int frames = 0;
    f32 posZ = g_Pitcher.ballCurrentPosition.z;
    f32 posX = g_Pitcher.ballCurrentPosition.x;
    f32 velX = g_Pitcher.ballVelocity.x;
    f32 velY = g_Pitcher.ballVelocity.y;
    f32 velZ = g_Pitcher.ballVelocity.z;
    f32 curve = g_Pitcher.pitchCurveAccelX;
    f32 prevX;
    f32 prevZ;
    f32 resistanceZ;
    f32 resistance;
    f32 deceleration;
    f32 newVelZ;
    f32 fraction;
    f32 offsetX;

    if (posZ < z) {
        return 0;
    }
    resistanceZ = g_Pitcher.pitchZ_whenAirResistanceStarts;
    resistance = g_Pitcher.airResistance_veloAdj;
    deceleration = g_Pitcher.decelerationFactor;
    for (;;) {
        prevX = posX;
        prevZ = posZ;
        frames++;
        if (posZ <= resistanceZ) {
            newVelZ = velZ - velZ * resistance;
            if (newVelZ < -0.05f) {
                velZ = newVelZ;
                velX = velX - velX * resistance;
                velY = velY - velY * resistance;
            }
        }
        velX *= deceleration;
        velZ *= deceleration;
        velY *= deceleration;
        posX += velX;
        posZ += velZ;
        if (applyCurve) {
            posX += curve;
        }
        if (posZ < z) {
            break;
        }
    }
    fraction = posZ - prevZ;
    fraction = 1.0f - (posZ - z) / fraction;
    // Include the last curve step in the horizontal displacement.
    velX = posX - prevX;
    offsetX = velX * fraction;
    *outX = prevX + offsetX;
    return frames;
}

// .text:0x000706B8 size:0xB0 mapped:0x806AF74C
void checkPitchAtStrikePlane(int plane) {
    f32 t;

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
        return;
    }
    t = (g_Pitcher.strikeCheckZ[plane] - g_Pitcher.ballCurrentPosition.z) /
        (g_Pitcher.ballLastPosition.z - g_Pitcher.ballCurrentPosition.z);
    g_Pitcher.estimatedEndingPos.x =
        t * (g_Pitcher.ballLastPosition.x - g_Pitcher.ballCurrentPosition.x) + g_Pitcher.ballCurrentPosition.x;
    g_Pitcher.estimatedEndingPos.z =
        t * (g_Pitcher.ballLastPosition.y - g_Pitcher.ballCurrentPosition.y) + g_Pitcher.ballCurrentPosition.y;
    if (isPitchXInStrikeZone(g_Pitcher.estimatedEndingPos.x)) {
        g_Pitcher.calledStrikeInd = TRUE;
        g_Pitcher.strikeInd = TRUE;
    }
}

// .text:0x00070680 size:0x38 mapped:0x806AF714
BOOL isPitchXInStrikeZone(f32 x) {
    if (x >= g_Pitcher.strikeZoneLeft && x <= g_Pitcher.strikeZoneRight) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000703EC size:0x294 mapped:0x806AF480
void pitchCall(void) {
    if (g_Batter.framesSinceStartOfSwing > 0 && g_Batter.framesSinceStartOfSwing < swingTimingFrames[VIDEO_RATE][0][1] && g_Batter.unused_checkSwingInd == 0) {
        return;
    }
    g_Pitcher.pitchCalledInd = 1;
    if (g_Pitcher.strikeInd) {
        g_BallsStrikesOuts.strikes++;
        if (g_BallsStrikesOuts.strikes >= STRIKES_PER_OUT) {
            g_Pitcher.strikeOutOrWalk = AT_BAT_END_STRIKEOUT;
            g_Pitcher.framesSinceAtBatEnded = 0;
            g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_HIT;
            g_Pitcher.currentStateFrameCounter = 0;
            QueueTextToDisplay(HUD_BANNER_STRIKEOUT, 0);
            if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_ACTIVE) {
                if ((g_Scores.Inning < g_Scores.inningLimit || g_Scores.halfInning == 0 || g_BallsStrikesOuts.outs < 2 ||
                     g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total <=
                         g_Scores.scores[g_GameLogic.battingTeamIsHome].total) &&
                    (g_Scores.Inning < g_Scores.maxNumberOfExtraInnings || g_Scores.halfInning == 0 || g_BallsStrikesOuts.outs < 2) &&
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding] < MAX_TEAM_STARS) {
                    g_GameLogic.TeamStars[g_GameLogic.teamFielding]++;
                    if (g_Stats.replayInd == 0) {
                        playSoundEffect(SFX_STAR_EARNED);
                    }
                }
                g_GameLogic.starChanceState = STAR_CHANCE_STATE_WON_BY_FIELDING_TEAM;
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                g_Minigame.toyField_turnPlayer = MINIGAME_SELECTED_ORDER;
            }
        } else {
            QueueTextToDisplay(HUD_BANNER_STRIKE, 0);
        }
    } else {
        g_BallsStrikesOuts.balls++;
        if (g_BallsStrikesOuts.balls >= BALLS_PER_WALK) {
            g_Pitcher.strikeOutOrWalk = AT_BAT_END_WALK;
            g_Pitcher.framesSinceAtBatEnded = 0;
            g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_HIT;
            g_Pitcher.currentStateFrameCounter = 0;
            QueueTextToDisplay(HUD_BANNER_WALK, 0);
            if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_ACTIVE) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] < MAX_TEAM_STARS) {
                    g_GameLogic.TeamStars[g_GameLogic.teamBatting]++;
                    if (g_Stats.replayInd == 0) {
                        playSoundEffect(SFX_STAR_EARNED);
                    }
                }
                g_GameLogic.starChanceState = STAR_CHANCE_STATE_WON_BY_BATTING_TEAM;
            }
        } else {
            QueueTextToDisplay(HUD_BANNER_BALL, 0);
        }
    }
    postPitchStatUpdating(0);
    trackLastPitchInfo();
}

// .text:0x00070280 size:0x16C mapped:0x806AF314
void pitch_checkHitByPitch(void) {
    BOOL hit = 0;
    int idx;
    int dx;
    int dz;
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_PITCHING && g_Practice.pitchingPracticeBatterEnabled == 0) {
        return;
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
        return;
    }
    if (g_Batter.framesSinceStartOfSwing > 0) {
        return;
    }
    if (g_Pitcher.calledStrikeInd != 0) {
        return;
    }
    dx = (int)(100.0f * (g_Pitcher.ballCurrentPosition.x - g_Batter.batterPos.x));
    dz = (int)(100.0f * (g_Pitcher.ballCurrentPosition.z - g_Batter.batterPos.z));
    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        dx = -dx;
    }
    idx = characterStaticIndexes[g_Batter.charID].requirementRow * 3;
    if (dz <= hitByPitchHitboxes[idx] && (f32)dz >= 0.0f && dx <= hitByPitchHitboxes[idx + 1] &&
        dx >= -hitByPitchHitboxes[idx + 2]) {
        hit = 1;
    }
    if (hit) {
        g_Batter.hitByPitch = 1;
    }
}

// .text:0x0006FFC4 size:0x2BC mapped:0x806AF058
void handleHitByPitch(void) {
    setHitByPitchDeflection();
    g_Pitcher.strikeOutOrWalk = AT_BAT_END_HIT_BY_PITCH;
    g_Pitcher.pitchCalledInd = 1;
    g_Pitcher.framesSinceAtBatEnded = 0;
    playSoundEffect(SFX_HIT_BY_PITCH);
    if (g_Batter.aiControlledInd == 0) {
        if (g_d_GameSettings.minigamesEnabled) {
            rumblePlayer(g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID], 2);
        } else {
            rumblePlayer(TEAM_RUMBLE_PLAYER(g_GameLogic.teamBatting), 2);
        }
    }
    postPitchStatUpdating(0);
}

// .text:0x0006FDA0 size:0x224 mapped:0x806AEE34
void setHitByPitchDeflection(void) {
    f32 dirX;
    f32 dirZ;
    f32 speed;
    f32 scale;
    int jitter;
    int angle;
    jitter = g_Ball.StaticRandomInt1 % 0x101 - 0x80;
    angle = calculateAngleFromCoordinates(g_Pitcher.ballVelocity.x, -g_Pitcher.ballVelocity.z);
    getComponentsFromSAng(angle + jitter, &dirX, &dirZ);
    scale = 0.01f * (f32)(g_Ball.StaticRandomInt2 % 10);
    speed = dolsqrtf2(g_Pitcher.ballVelocity.x * g_Pitcher.ballVelocity.x +
                      g_Pitcher.ballVelocity.z * g_Pitcher.ballVelocity.z);
    g_Ball.physicsSubstruct.velocity.x = (0.1f + scale) * (dirX * speed);
    g_Ball.physicsSubstruct.velocity.z = (0.1f + scale) * (dirZ * speed);
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
}

// .text:0x0006FB98 size:0x208 mapped:0x806AEC2C
void pitch_updateAfterHitByPitch(void) {
    pitch_moveDeflectedBall();
    if (g_Pitcher.currentStateFrameCounter == FRAMES(10)) {
        QueueTextToDisplay(HUD_BANNER_HIT_BY_PITCH, 0);
        g_Pitcher.pitcherActionState = PITCHER_ACTION_STATE_HIT;
        g_Pitcher.currentStateFrameCounter = 0;
        if (g_GameLogic.starChanceState == STAR_CHANCE_STATE_ACTIVE) {
            if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] < MAX_TEAM_STARS) {
                g_GameLogic.TeamStars[g_GameLogic.teamBatting]++;
                if (g_Stats.replayInd == 0) {
                    playSoundEffect(SFX_STAR_EARNED);
                }
            }
            g_GameLogic.starChanceState = STAR_CHANCE_STATE_WON_BY_BATTING_TEAM;
        }
    }
}

// .text:0x0006FA28 size:0x170 mapped:0x806AEABC
void pitch_moveDeflectedBall(void) {
    int stadium;
    SATURATING_INCREMENT(g_Ball.pitchHangtimeCounter);
    SATURATING_INCREMENT(g_Pitcher.pitchTotalTimeCounter);
    g_Ball.pastCoordinates[0].x = g_Ball.ballPosition.x;
    g_Ball.pastCoordinates[0].y = g_Ball.ballPosition.y;
    g_Ball.pastCoordinates[0].z = g_Ball.ballPosition.z;
    g_Ball.physicsSubstruct.velocity.y -= g_Ball.physicsSubstruct.gravity;
    adjustVeloByAirResistance();
    g_Ball.ballPosition.x += g_Ball.physicsSubstruct.velocity.x;
    g_Ball.ballPosition.y += g_Ball.physicsSubstruct.velocity.y;
    g_Ball.ballPosition.z += g_Ball.physicsSubstruct.velocity.z;
    if (g_Ball.ballPosition.y < g_Ball.groundYForBounces) {
        stadium = g_d_GameSettings.StadiumID;
        g_Ball.physicsSubstruct.velocity.y =
            g_Ball.physicsSubstruct.velocity.y *
            (ballBounceConstants[VIDEO_RATE][stadium].yOtherBouncesSpeedKept - g_Ball.physicsSubstruct.velocity.y / 2.0f);
        g_Ball.physicsSubstruct.velocity.y = -g_Ball.physicsSubstruct.velocity.y;
        if (g_Ball.physicsSubstruct.velocity.y < 0.01f) {
            g_Ball.physicsSubstruct.velocity.x *= ballBounceConstants[VIDEO_RATE][stadium].rollingSpeedKept;
            g_Ball.physicsSubstruct.velocity.z *= ballBounceConstants[VIDEO_RATE][stadium].rollingSpeedKept;
        } else {
            g_Ball.physicsSubstruct.velocity.x *= ballBounceConstants[VIDEO_RATE][stadium].xOtherBouncesSpeedKept;
            g_Ball.physicsSubstruct.velocity.z *= ballBounceConstants[VIDEO_RATE][stadium].xOtherBouncesSpeedKept;
        }
        g_Ball.ballPosition.y = g_Ball.groundYForBounces;
    }
}

// .text:0x0006F748 size:0x2E0 mapped:0x806AE7DC
BOOL waitingForPitch_checkForPickoffs(void) {
    InputStruct* controls = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]];
    do {
        if (g_Pitcher.AIInd != 0) {
            if (aIPickoff() == 0) {
                return 0;
            }
        } else {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.instructionNumber >= 0) {
                controls = &g_Practice.inputs[g_GameLogic.teamFielding];
            } else if (AI_getPort(g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]) !=
                       0) {
                controls = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
            } else if (g_d_GameSettings.minigamesEnabled && MINIGAME_SELECTED_ORDER >= 0) {
                controls = &g_Controls[g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER]];
            }
            if (g_GameLogic.framesInGameStatus < 90) {
                return 0;
            }
            if (g_RunningLogic.nOffensivePlayersOnField <= 1) {
                return 0;
            }
            if (startLiveBallIfRunnerLeavesEarly()) {
                if (g_Pitcher.nPickoffAttempts < 0xFE) {
                    g_Pitcher.nPickoffAttempts++;
                } else {
                    g_Pitcher.nPickoffAttempts = 0xFF;
                }
                return 1;
            }
            if (!(controls->newButtonInput & INPUT_BUTTON_B)) {
                break;
            }
            g_Pitcher.pickOffLoc = PICKOFF_TARGET_NO_THROW;
            if (controls->buttonInput & INPUT_BUTTON_LEFT) {
                if (g_Runners[3].runnerStatus != RUNNER_STATUS_NONE) {
                    g_Pitcher.pickOffLoc = BASE_THIRD;
                }
            } else if (controls->buttonInput & INPUT_BUTTON_UP) {
                if (g_Runners[2].runnerStatus != RUNNER_STATUS_NONE) {
                    g_Pitcher.pickOffLoc = BASE_SECOND;
                }
            } else if (controls->buttonInput & INPUT_BUTTON_RIGHT) {
                if (g_Runners[1].runnerStatus != RUNNER_STATUS_NONE) {
                    g_Pitcher.pickOffLoc = BASE_FIRST;
                }
            }
        }
        transitionToLiveBallWithoutContact(0);
        if (g_Pitcher.nPickoffAttempts < 0xFE) {
            g_Pitcher.nPickoffAttempts++;
        } else {
            g_Pitcher.nPickoffAttempts = 0xFF;
        }
        return 1;
    } while (0);
    return 0;
}

// .text:0x0006F6CC size:0x7C mapped:0x806AE760
BOOL startLiveBallIfRunnerLeavesEarly(void) {
    int i;
    for (i = 1; i < 4; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD &&
            g_Runners[i].percentTowardsNextBase > 0.5f) {
            g_Pitcher.pickOffLoc = PICKOFF_TARGET_NO_THROW;
            transitionToLiveBallWithoutContact(0);
            return 1;
        }
    }
    return 0;
}

// .text:0x0006F4E8 size:0x1E4 mapped:0x806AE57C
BOOL runnerStealing_TransitionToLiveViewIndicator(void) {
    int i;
    BOOL forcedAdvance = FALSE;

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        return FALSE;
    }
    if (g_BallsStrikesOuts.outs >= 2 && g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
        return FALSE;
    }
    if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK) {
        if (g_RunningLogic.nOffensivePlayersAtStartOfPlay == 4) {
            return FALSE;
        }
        for (i = 1; i < 4; i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD ||
                g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY) {
                if (g_Runners[i].steal_forcedBaseToGoToOnWalk == STEAL_FORCED_BASE_UNFORCED) {
                    forcedAdvance = TRUE;
                }
            }
        }
        if (!forcedAdvance) {
            return FALSE;
        }
    }
    for (i = 1; i < 4; i++) {
        if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[i].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
            g_Pitcher.pickOffLoc = PICKOFF_TARGET_STEAL;
            transitionToLiveBallWithoutContact(1);
            if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_STRIKEOUT) {
                recordBatterOut();
            }
            return TRUE;
        }
    }
    return FALSE;
}
