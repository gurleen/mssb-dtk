#include "game/batting/batter.h"
#include "HugeAnimStruct.h"
#include "main/system/system_state.h"

/* batter.c never calls dolsqrtf2(), so keep it internal. With the header's
 * default `extern` linkage MWCC materialises the unused out-of-line copy's
 * _half/_three local statics as weak symbols at the very head of this TU's
 * .rodata, pushing every constant-pool entry 16 bytes past the offsets the
 * linked module actually has (the original link dropped those duplicate weak
 * symbols). getRepHeaderData()'s local static in header_rep_data.h still
 * provides the weak-first-.rodata-object property MWCC's constant-pool
 * addressing depends on, so codegen is unaffected. */
#include "game/math/vec_math.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/at_bat_results.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/fielding/fielder_types.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/scene_skip.h"
#include "game/match_setup/star_power_costs.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/stat_lookups.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/minigame/minigame_framework.h"
#include "game/match_setup/match_flow.h"
#include "game/sound/m_sound.h"
#define REP_HEADER_DATA_FN getRepHeaderData_batter
#include "header_rep_data.h"

#include "game/math/game_math.h"
#include "game/ball/ball_physics.h"
#include "game/match_setup/roster_init.h"
#include "game/batting/batter_ai.h"
#include "game/batting/charge_effects.h"
#include "game/minigame/minigame_tables.h"
#include "game/baserunning/runner.h"
#include "musyx/musyx.h"
#include "main/system/video_rate.h"
#include "main/system/sub.h"
#include "main/model/model.h"


/* MWCC emits .bss statics in reverse declaration order: 0x30, 0x34, 0x38. */
static u8 lbl_3_bss_38[8]; /* never referenced */
static int lbl_3_bss_34;
static int lbl_3_bss_30;   /* never referenced */

// framesBuntHeld counts up through the stages of a bunt; showing the bunt and drawing the bat back
// each start from a fixed count.
#define FRAME_COUNT_HOLD_FOR_BUNT FRAMES(8)
#define FRAME_COUNT_BUNT_ACTIVE 100
#define FRAME_COUNT_BEGIN_RETREATING 300
#define FRAME_COUNT_BUNT_RETREAT (FRAME_COUNT_BEGIN_RETREATING + FRAMES(30))
#define FRAME_COUNT_BUNT_PULL_BACK (FRAME_COUNT_BEGIN_RETREATING + FRAMES(12))

// The batting team's controller, or the input of a tutorial script or a minigame player.
static inline InputStruct* selectBattingInput(void) {
    InputStruct* inputs = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];

    if (ACTIVE_TUTORIAL()) {
        inputs = &g_Practice.inputs[g_GameLogic.teamBatting];
    } else if (minigame_checkIfAIInputIs_Algorithmic_Or_ControllerBased(
                   g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID])) {
        inputs = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    } else if (g_d_GameSettings.minigamesEnabled) {
        inputs = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    }
    return inputs;
}

inline f32 inv_lerp(f32 low, f32 high, f32 value)
{
    value = (value - low) / (high - low);
    return value;
}

inline f32 inv_lerp2(f32 low, f32 high, f32 value)
{
    value -= low;
    return value / (high - low);
}

inline f32 flipped_inv_lerp(f32 low, f32 high, f32 value)
{
    value = 1.0f - inv_lerp2(low, high, value);
    return value;
}

// UNUSED .text:0x000108F8 size:0x188 mapped:0x8064f98c
static void calculateBuntVerticalAngle_unused(void);

// calculateHitVariables() uses this copy and calculateBuntVerticalAngle_unused() is a second one that
// nothing calls. The two compile differently in the original, so they were two functions there; the
// order of the declarations is part of that difference.
static inline void calculateBuntVerticalAngle(void) {
    int variant, highAtSize0, lowAtSize0, lowAtSize100, highAtSize100, lowerAngle, upperAngle, contactType;
    variant = 0;
    if (g_Ball.StaticRandomInt1 % 2) {
        variant = 1;
    }

    contactType = g_Batter.contactType;
    lowAtSize0 = buntVerticalAngles[contactType][0][variant][0];
    highAtSize0 = buntVerticalAngles[contactType][0][variant][1];
    lowAtSize100 = buntVerticalAngles[contactType][1][variant][0];
    highAtSize100 = buntVerticalAngles[contactType][1][variant][1];

    lowerAngle = lowAtSize0 + ((g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP] * (lowAtSize100 - lowAtSize0)) / 100);
    upperAngle = highAtSize0 + ((g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP] * (highAtSize100 - highAtSize0)) / 100);
    
    g_Ball.Hit_VerticalAngle = lowerAngle + (g_Ball.StaticRandomInt1 % (upperAngle - lowerAngle));

    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_VerticalAngle = g_Practice.practice_hitVerticalAngle;
    }

    if (g_Ball.Hit_VerticalAngle > SANG_ANG_90) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_180 - g_Ball.Hit_VerticalAngle;
        g_Ball.Hit_HorizontalAngle = normalizeAngle(SANG_ANG_180 + g_Ball.Hit_HorizontalAngle);
    } else if (g_Ball.Hit_VerticalAngle < -SANG_ANG_90) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_360 + g_Ball.Hit_VerticalAngle;
        g_Ball.Hit_HorizontalAngle = normalizeAngle(SANG_ANG_180 + g_Ball.Hit_HorizontalAngle);
    } else if (g_Ball.Hit_VerticalAngle < 0) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_360 + g_Ball.Hit_VerticalAngle;
    }
}

// .text:0x00014858 size:0x35C mapped:0x806538ec
void atBat_batter(void) {
    if (minigame_checkIfAIInputIs_Algorithmic_Or_ControllerBased(
            g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID])) {
        g_Batter.aiControlledInd = false;
    }

    if (g_GameLogic.frameCountdownAtBeginningOfAtBatLockout == 0 && g_Batter.beginningOfABAnimationOccuring == 0) {
        BOOL isCharged;

        g_Batter.isBallInHittableZone = isCharged = FALSE;
        g_Batter.predictedPitchXWhenBallReachesBatter =
            g_Pitcher.pitchRelease.x + ((g_Pitcher.ballCurrentPosition.x - g_Pitcher.pitchRelease.x) *
                                        (g_Batter.batPosition.z - g_Pitcher.pitchRelease.z)) /
                                           (g_Pitcher.ballCurrentPosition.z - g_Pitcher.pitchRelease.z);
        if (g_Batter.chargeStatus != CHARGE_SWING_STAGE_NONE) {
            isCharged = TRUE;
        }
        if (g_Pitcher.pitchTotalTimeCounter > 0 && g_Pitcher.framesUntilBallReachesBatterZ < FRAME_COUNT_HIT_WINDOW) {
            if (hittableFrameInd[VIDEO_RATE][isCharged][g_Pitcher.framesUntilBallReachesBatterZ + 1]) {
                g_Batter.isBallInHittableZone = BALL_HITTABLE_HITTABLE;
            } else if (g_Pitcher.framesUntilBallReachesBatterZ < swingTimingFrames[VIDEO_RATE][0][1]) {
                g_Batter.isBallInHittableZone = BALL_HITTABLE_UNHITTABLE;
            }
        }
        if (g_Batter.aiControlledInd) {
            batterAIControlled();
        } else {
            batterHumanControlled();
        }
        batterUpdateChargeAndSwing();
        g_Runners[0].position.x = g_Batter.batterPos.x;
        g_Runners[0].position.z = g_Batter.batterPos.z;
    }
}

// .text:0x0001482C size:0x2C mapped:0x806538c0
void initializeInMemBatter(void) {
    g_Batter.hitGeneralType = BAT_CONTACT_TYPE_SLAP;
    g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP] = 100;
    g_Batter.contactSize_raw[BAT_CONTACT_TYPE_CHARGE] = 100;
    g_Batter.hitPower_raw[BAT_CONTACT_TYPE_SLAP] = 100;
    g_Batter.hitPower_raw[BAT_CONTACT_TYPE_CHARGE] = 100;
    g_Batter.batterHand = BATTING_HAND_RIGHT;
}

// .text:0x000146C4 size:0x168 mapped:0x80653758
void setBatterContactConstants(void) {
    setInMemBatterConstants(g_GameLogic.battingOrderAndPositionMapping
                                [g_GameLogic.battingTeamIsHome]
                                [g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome]][0]);
    g_Batter.hitGeneralType = BAT_CONTACT_TYPE_SLAP;
    g_Batter.boxPosition.x = initialBoxPosition.x;
    g_Batter.boxPosition.y = initialBoxPosition.y;
    g_Batter.boxPosition.z = initialBoxPosition.z;

    {
        BatterReachStruct* hitbox = &BatterHitbox[g_Batter.charID];
        g_Batter._8C = 0;
        g_Batter.swingInd = 0;
        g_Batter.unused_checkSwingInd = 0;
        g_Batter._9C = 0;
        g_Batter.framesSinceStartOfSwing = 0;
        g_Batter.batterIsBeingCentredInd = 0;
        g_Batter.boxPosition.x = initialBoxPosition.x;
        g_Batter.boxPosition.y = initialBoxPosition.y;
        g_Batter.boxPosition.z = initialBoxPosition.z;
        g_Batter.boxPosition.y = hitbox->PitchingHeight * charSizeMultipliers[g_Batter.charID][0];

        // Keep the spot inside the part of the box this character can reach.
        if (g_Batter.boxPosition.x < hitbox->HorizontalRangeNear) {
            g_Batter.boxPosition.x = hitbox->HorizontalRangeNear;
        }
        if (g_Batter.boxPosition.x > hitbox->HorizontalRangeFar) {
            g_Batter.boxPosition.x = hitbox->HorizontalRangeFar;
        }
        if (g_Batter.boxPosition.z < hitbox->VerticalRangeFront) {
            g_Batter.boxPosition.z = hitbox->VerticalRangeFront;
        }
        if (g_Batter.boxPosition.z > hitbox->VerticalRangeBack) {
            g_Batter.boxPosition.z = hitbox->VerticalRangeBack;
        }

        g_Batter.batterPos.x = g_Batter.boxPosition.x + hitbox->batOffsetFromBatterX;
        g_Batter.batterPos.z = g_Batter.boxPosition.z + hitbox->batOffsetFromBatterZ;

        if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
            g_Batter.batterPos.x = -g_Batter.batterPos.x;
        }

        g_GameLogic.frameCountdownAtBeginningOfAtBatLockout = 0;
    }
}

// .text:0x00014454 size:0x270 mapped:0x806534e8
void setDefaultInMemBatter(void) {
    int i;
    g_Batter.frameSwung = -1;
    g_Batter.framesBuntHeld = 0;
    g_Batter.isBunting = false;
    g_Batter.buntStatus = BUNT_STATUS_NONE;
    g_Batter.missedBuntStatus = MISSED_BUNT_STATUS_NONE;
    g_Batter.contactMadeInd = 0;
    g_Batter.hitByPitch = 0;
    g_Batter.predictedHitOutcome = PREDICTED_HIT_OUTCOME_NONE;
    g_Batter.deadCenterContactInd = 0;
    g_Batter._98 = 0;
    g_Batter.missSwingOrBunt = DID_SWING_TYPE_NONE;
    g_Batter._9C = 0;
    g_Batter.chargeUp = 0.0f;
    g_Batter.chargeDown = 0.0f;
    g_Batter.frameFullyCharged = FRAMES(ChargePowerConstants[g_Batter.charID][0]);
    g_Batter.frameChargeDownBegins = FRAMES(ChargePowerConstants[g_Batter.charID][1]);
    g_Batter.chargeFrames = 0;
    g_Batter._76 = 0;
    g_Batter.chargeStatus = CHARGE_SWING_STAGE_NONE;
    g_Batter.countUpUntilChargeEnables = 0;
    g_Batter.isFullyCharged = false;
    g_Batter.didNonCaptainStarSwingConnect = false;
    g_Batter.isStarSwing = false;
    g_Batter.captainStarSwingActivated = CAPTAIN_STAR_TYPE_NONE;
    g_Batter.lightFireballStunID = 0;
    g_Batter.starSwing_starsHaveBeenSpent = 0;
    g_Batter.moonShotInd = false;
    g_Batter.invisibleBallForPeachStarHit = 0;
    g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_NONE;
    g_Batter.hitType = HIT_TYPE_SLAP_NONE;
    g_Batter.isBallInHittableZone = BALL_HITTABLE_NONE;
    g_Batter.swungInHittableZoneInd = 0;
    g_Batter.nonCaptainStarSwingActivated = 0;
    g_Batter.frameDelay[BAT_CONTACT_TYPE_SLAP] = swingRecoveryFrames[VIDEO_RATE][0];
    g_Batter.frameDelay[BAT_CONTACT_TYPE_CHARGE] = swingRecoveryFrames[VIDEO_RATE][1];

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        g_Batter.frameDelay[BAT_CONTACT_TYPE_SLAP] = swingRecoveryFrames[VIDEO_RATE][2];
        g_Batter.frameDelay[BAT_CONTACT_TYPE_CHARGE] = swingRecoveryFrames[VIDEO_RATE][3];
    }

    g_Batter.batPosition.x = g_Batter.boxPosition.x - batPositionOffsets[2];
    g_Batter.batPosition.y = g_Batter.boxPosition.y;
    g_Batter.batPosition.z = g_Batter.boxPosition.z;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        g_Batter.aiControlledInd = g_Practice.batterAIInd;
    } else if (g_d_GameSettings.minigamesEnabled) {
        g_Batter.aiControlledInd = g_Minigame.playerSlots.aiControlledInd[g_Minigame.rosterID];
    } else {
        g_Batter.aiControlledInd = g_GameLogic.batterAIInd[g_GameLogic.battingTeamIsHome];
    }
    if (g_Batter.aiControlledInd != 0) {
        g_Batter.easyBatting = false;
    }

    for (i = 0; i < 2; i++) {
        int contactSize = g_Batter.contactSize_raw[i];
        int power = g_Batter.hitPower_raw[i];

        if (power > 100) {
            power = 100;
        }
        if (power <= 1) {
            power = 1;
        }
        if (contactSize > 100) {
            contactSize = 100;
        }
        if (contactSize <= 1) {
            contactSize = 1;
        }

        g_Batter.contactSize_capped[i] = contactSize;
        g_Batter.hitPower_capped[i] = power;
    }

    if (g_GameLogic.playersResetPending != 0) {
        g_Batter.swingInd = 0;
        g_Batter.framesSinceStartOfSwing = 0;
    }

    sound_crowd_EffectsStruct.hitSoundPending = 0;
}

// .text:0x00014388 size:0xCC mapped:0x8065341c
// Returns TRUE once the batter's model and batting animations are ready.
int loadBatterActor(void) {
    int rosterID = g_GameLogic.battingOrderAndPositionMapping
                       [g_GameLogic.battingTeamIsHome]
                       [g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome]][0];
    int charID;
    int actorIndex = ACTOR_SLOT_BATTER;

    if (g_d_GameSettings.minigamesEnabled) {
        actorIndex = g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID];
        charID = inMemRoster[0][actorIndex].stats.CharID;
    } else {
        charID = inMemRoster[g_GameLogic.teamBatting][rosterID].stats.CharID;
    }
    if (loadAndAnimateCharacter(charID, actorIndex) == 0) {
        return FALSE;
    } else {
        return TRUE;
    }
}

// .text:0x000142BC size:0xCC mapped:0x80653350
void updateBallHittableZoneStatus(void) {
    BOOL isCharged;
    g_Batter.predictedPitchXWhenBallReachesBatter =
        g_Pitcher.pitchRelease.x + ((g_Pitcher.ballCurrentPosition.x - g_Pitcher.pitchRelease.x) *
                                    (g_Batter.batPosition.z - g_Pitcher.pitchRelease.z)) /
                                       (g_Pitcher.ballCurrentPosition.z - g_Pitcher.pitchRelease.z);
    isCharged = g_Batter.isBallInHittableZone = BALL_HITTABLE_IN_AIR;
    if (g_Batter.chargeStatus != CHARGE_SWING_STAGE_NONE) {
        isCharged = true;
    }
    if (g_Pitcher.pitchTotalTimeCounter > 0 && g_Pitcher.framesUntilBallReachesBatterZ < FRAME_COUNT_HIT_WINDOW) {
        if (hittableFrameInd[VIDEO_RATE][isCharged][g_Pitcher.framesUntilBallReachesBatterZ + 1]) {
            g_Batter.isBallInHittableZone = BALL_HITTABLE_HITTABLE;
        } else if (g_Pitcher.framesUntilBallReachesBatterZ < swingTimingFrames[VIDEO_RATE][0][1]) {
            g_Batter.isBallInHittableZone = BALL_HITTABLE_UNHITTABLE;
        }
    }
}

// .text:0x00013D94 size:0x528 mapped:0x80652e28
void batterHumanControlled(void) {
    InputStruct* inputs;
    BOOL startSwing = FALSE;
    BOOL scriptedSwingNow = FALSE;
    BOOL scriptedStarSwing = FALSE;
    inputs = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];
    if (ACTIVE_TUTORIAL()) {
        inputs = &g_Practice.inputs[g_GameLogic.teamBatting];
        if (g_Practice.scriptedSwingMode != 0 && g_Pitcher.framesUntilBallReachesBatterZ == swingTimingFrames[VIDEO_RATE][0][1]) {
            scriptedSwingNow = TRUE;
        }
    } else if (minigame_checkIfAIInputIs_Algorithmic_Or_ControllerBased(
                   g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID])) {
        inputs = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    } else if (g_d_GameSettings.minigamesEnabled) {
        inputs = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    }

    if (g_GameLogic.frameCountdownAtBeginningOfAtBatLockout == 0 &&
        (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE || g_Practice.instructionNumber >= 0 ||
         g_Practice.frames_sinceMovedToFromMenu >= 60)) {
        batterInBoxMovement();
        if (!g_Batter.swingInd && !g_Batter.isBunting && g_Pitcher.strikeZoneProcessNumber == 0 &&
            ((g_Ball.pitchHangtimeCounter <= 0 || g_Batter.countUpUntilChargeEnables != 0) &&
             g_Batter.buntStatus == BUNT_STATUS_NONE)) {

            // A tutorial script that charges a swing goes through the same steps as the A button:
            // held until the swing frame, then let go.
            if (ACTIVE_TUTORIAL() && g_Practice.scriptedSwingMode != 0) {
                if (g_Practice.scriptedSwingMode == SCRIPTED_SWING_MODE_CHARGED) {
                    if (scriptedSwingNow) {
                        g_Practice.scriptedSwingMode = 0;
                        goto buttonReleased; // needed to match
                    } else {
                        goto buttonHeld; // needed to match
                    }
                }
            } else if ((inputs->buttonInput & INPUT_BUTTON_A)) {
            buttonHeld:
                g_Batter.countUpUntilChargeEnables++;
                if (g_Batter.countUpUntilChargeEnables >= g_hitShorts[VIDEO_RATE].framesUntilChargeIsEnabled) {
                    if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_NONE) {
                        g_Batter.chargeStatus = CHARGE_SWING_STAGE_CHARGEUP;
                    }
                    g_Batter.countUpUntilChargeEnables = g_hitShorts[VIDEO_RATE].framesUntilChargeIsEnabled;
                }
            } else {
            buttonReleased:
                if (g_Batter.countUpUntilChargeEnables) {
                    startSwing = TRUE;
                    g_Batter.countUpUntilChargeEnables = 0;
                } else {
                    g_Batter.chargeStatus = CHARGE_SWING_STAGE_NONE;
                }
            }
        }

        if (!g_Batter.swingInd && g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT &&
            g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_HIT &&
            g_Batter._9C == 0) {
            if (g_Batter.buntStatus == BUNT_STATUS_NONE) {
                if (ACTIVE_TUTORIAL() && g_Practice.scriptedSwingMode != 0 && scriptedSwingNow) {
                    startSwing = TRUE;
                    if (g_Practice.scriptedSwingMode == SCRIPTED_SWING_MODE_STAR) {
                        scriptedStarSwing = TRUE;
                    }
                    g_Practice.scriptedSwingMode = 0;
                }
                if (inputs->newButtonInput & INPUT_BUTTON_A) {
                    if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_NONE && g_Batter.countUpUntilChargeEnables == 0) {
                        startSwing = TRUE;
                    }
                } else if (!(inputs->buttonInput & INPUT_BUTTON_A)) {
                    if (g_Batter.chargeStatus) {
                        startSwing = TRUE;
                    }
                }
                if (startSwing) {
                    g_Batter.swingInd = 1;
                    g_Batter.framesSinceStartOfSwing = 0;
#if VERSION >= VERSION_JP // the demos don't clear this at the start of a swing
                    g_Batter.isStarSwing = FALSE;
#endif
                    if (!g_d_GameSettings.minigamesEnabled) {
                        if (inputs->buttonInput & INPUT_TRIGGER_R || (ACTIVE_TUTORIAL() && scriptedStarSwing)) {
                            if (inningSetting.starSkillsSetting || g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
                                g_Batter.isStarSwing = TRUE;
                                g_Batter.chargeUp = 0.0f;
                                g_Batter.chargeDown = 0.0f;
                            }
                        }
                    }
                    if (g_Batter.chargeStatus) {
                        g_Batter.hitGeneralType = BAT_CONTACT_TYPE_CHARGE;
                        if (!(g_Batter.chargeUp >= BATTER_MAX_CHARGE)) {
                            sndFXKeyOff(sound_crowd_EffectsStruct.batterChargeVoice);
                        }
                    } else {
                        g_Batter.hitGeneralType = BAT_CONTACT_TYPE_SLAP;
                    }
                }
            }

            if (!g_Batter.swingInd && g_Batter.chargeStatus == CHARGE_SWING_STAGE_NONE &&
                g_Batter.buntStatus != BUNT_STATUS_STRIKE && g_Batter.buntStatus != BUNT_STATUS_UNUSED_6) {
                BOOL buntHeld = FALSE;
                if (inputs->buttonInput & INPUT_BUTTON_B) {
                    buntHeld = TRUE;
                }
                if (buntHeld) {
                    g_Batter.isBunting = TRUE;
                    if (g_Batter.buntStatus == BUNT_STATUS_NONE) {
                        g_Batter.buntStatus = BUNT_STATUS_STARTING;
                        g_Batter.framesBuntHeld = 0;
                        g_Batter.chargeStatus = CHARGE_SWING_STAGE_NONE;
                    }
                } else {
                    g_Batter.isBunting = FALSE;
                    g_Batter.hitGeneralType = g_Batter._8C;
                }
            }
        }
    }
}

// .text:0x000139A0 size:0x3F4 mapped:0x80652a34
void batterInBoxMovement(void) {
    InputStruct* inputs = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];
    BatterReachStruct* hitbox = &BatterHitbox[g_Batter.charID];
    f32 moveSpeedMult = g_hitFloats[VIDEO_RATE].regularBoxSpeedMult;
    f32 newSpeed;
    
    s8 left_right, up_down;
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        return;
    }
     
    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_HIT) {
        g_Batter.batterIsBeingCentredInd = FALSE;
        return;
    }

    if (g_Batter.swingInd && g_Batter.hitGeneralType == BAT_CONTACT_TYPE_CHARGE) {
        g_Batter.batterIsBeingCentredInd = FALSE;
        return;
    }

    if (ACTIVE_TUTORIAL()) {
        inputs = &g_Practice.inputs[g_GameLogic.teamBatting];
    } else if (minigame_checkIfAIInputIs_Algorithmic_Or_ControllerBased(
                   g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID])) {
        inputs = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    } else if (g_d_GameSettings.minigamesEnabled) {
        inputs = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    }

    if (g_Batter.framesSinceStartOfSwing > 0) {
        g_Batter.batterIsBeingCentredInd = FALSE;
        moveSpeedMult = 0.0f;
    } else if (inputs->buttonInput & INPUT_TRIGGER_L) {
        g_Batter.batterIsBeingCentredInd = TRUE;
    }

    left_right = inputs->right_left;
    up_down = inputs->up_down;
    if (g_Batter.batterIsBeingCentredInd) {
        newSpeed = hitbox->BoxMoveSpeed * g_hitFloats[VIDEO_RATE].centeringBoxSpeedMult;
        if (g_Batter.boxPosition.x < -newSpeed) {
            g_Batter.boxPosition.x += newSpeed;
        } else if (g_Batter.boxPosition.x > newSpeed) {
            g_Batter.boxPosition.x -= newSpeed;
        } else {
            g_Batter.batterIsBeingCentredInd = FALSE;
            g_Batter.boxPosition.x = 0.0f;
        }
    } else {
        if (inputs->buttonInput & INPUT_BUTTON_LEFT) {
            newSpeed = -hitbox->BoxMoveSpeed;
        } else if (inputs->buttonInput & INPUT_BUTTON_RIGHT) {
            newSpeed = hitbox->BoxMoveSpeed;
        } else {
            newSpeed = hitbox->BoxMoveSpeed * (left_right / 72.0f);
        }
        if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
            newSpeed = -newSpeed;
        }

        newSpeed *= moveSpeedMult;
        g_Batter.boxPosition.x += newSpeed;

        if (g_Batter.boxPosition.x < hitbox->HorizontalRangeNear) {
            g_Batter.boxPosition.x = hitbox->HorizontalRangeNear;
        }
        if (g_Batter.boxPosition.x > hitbox->HorizontalRangeFar) {
            g_Batter.boxPosition.x = hitbox->HorizontalRangeFar;
        }

        if (inputs->buttonInput & INPUT_BUTTON_UP) {
            newSpeed = hitbox->BoxMoveSpeed;
        } else if (inputs->buttonInput & INPUT_BUTTON_DOWN) {
            newSpeed = -hitbox->BoxMoveSpeed;
        } else {
            newSpeed = hitbox->BoxMoveSpeed * (up_down / 72.0f);
        }

        newSpeed *= moveSpeedMult;
        g_Batter.boxPosition.z += newSpeed;

        if (g_Batter.boxPosition.z < hitbox->VerticalRangeFront) {
            g_Batter.boxPosition.z = hitbox->VerticalRangeFront;
        }
        if (g_Batter.boxPosition.z > hitbox->VerticalRangeBack) {
            g_Batter.boxPosition.z = hitbox->VerticalRangeBack;
        }
    }
    
    g_Batter.batterPos.x = g_Batter.boxPosition.x + hitbox->batOffsetFromBatterX;
    g_Batter.batterPos.z = g_Batter.boxPosition.z + hitbox->batOffsetFromBatterZ;
    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        g_Batter.batterPos.x = -g_Batter.batterPos.x;
    }
}

inline void batterSetChargeDown() {
    int framesOfChargeDown = (g_Batter.chargeFrames - g_Batter.frameChargeDownBegins);
    if (framesOfChargeDown > g_hitShorts[VIDEO_RATE].frameChargeDownEnds) {
        g_Batter.chargeDown = 0.f;
    } else {
        int chargeDownLength = g_hitShorts[VIDEO_RATE].frameChargeDownEnds - g_Batter.frameChargeDownBegins;

        g_Batter.chargeDown = 1.f - (f32)framesOfChargeDown / (f32)(chargeDownLength);
        if (g_Batter.chargeDown < 0.f) {
            g_Batter.chargeDown = 0.f;
        }
    }
}

// .text:0x0001379C size:0x204 mapped:0x80652830
// Called every frame by atBat_batter: advances the charge, sets the bat position,
// then runs ifBunt or ifSwing.
void batterUpdateChargeAndSwing(void) {
    f32* p = batPositionOffsets;

    if (g_Batter.chargeStatus != CHARGE_SWING_STAGE_NONE) {
        if (g_Batter.swingInd) {
            g_Batter.chargeStatus = CHARGE_SWING_STAGE_SWING;
        } else {
            if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_CHARGEUP) {

                g_Batter.chargeFrames++;
                g_Batter.chargeDown = 0.f;
                if (g_Batter.chargeFrames >= g_Batter.frameFullyCharged) {
                    if (g_Batter.chargeFrames <= g_Batter.frameChargeDownBegins) {
                        g_Batter.chargeDown = 1.f;
                    } else {
                        batterSetChargeDown();
                    }
                    g_Batter.isFullyCharged = true;
                }

                if (g_Pitcher.pitcherActionState >= PITCHER_ACTION_STATE_NO_CONTACT) {
                    g_Batter.chargeStatus = CHARGE_SWING_STAGE_RELEASE;
                }
            }
            g_Batter.chargeUp = (f32)g_Batter.chargeFrames / (f32)g_Batter.frameFullyCharged;
            if (g_Batter.chargeUp > 1.f) {
                g_Batter.chargeUp = 1.f;
            }
        }
    }
    if (g_Batter.missedBuntStatus == MISSED_BUNT_STATUS_JUST_MISSED) {
        g_Batter.missedBuntStatus = MISSED_BUNT_STATUS_MISSED;
    }

    g_Batter.batPosition.x = g_Batter.boxPosition.x - p[2];
    g_Batter.batPosition.y = g_Batter.boxPosition.y;
    g_Batter.batPosition.z = g_Batter.boxPosition.z;
    if (g_Batter.buntStatus) {
        ifBunt();
    } else {
        ifSwing();
    }
}

// UNUSED .text:0x00013614 size:0x188 mapped:0x806526a8
static void updateBatterChargeStatus(void) {
    if (g_Batter.swingInd) {
        g_Batter.chargeStatus = CHARGE_SWING_STAGE_SWING;
    } else {
        if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_CHARGEUP) {
            g_Batter.chargeFrames++;
            g_Batter.chargeDown = 0.f;
            if (g_Batter.chargeFrames >= g_Batter.frameFullyCharged) {
                if (g_Batter.chargeFrames <= g_Batter.frameChargeDownBegins) {
                    g_Batter.chargeDown = 1.f;
                } else {
                    int diff = g_Batter.chargeFrames - g_Batter.frameChargeDownBegins;
                    if (diff > g_hitShorts[VIDEO_RATE].frameChargeDownEnds) {
                        g_Batter.chargeDown = 0.f;
                    } else {
                        g_Batter.chargeDown =
                            1.f - (f32)(diff) / (f32)(g_hitShorts[VIDEO_RATE].frameChargeDownEnds - g_Batter.frameChargeDownBegins);
                        if (g_Batter.chargeDown < 0.f) {
                            g_Batter.chargeDown = 0.f;
                        }
                    }
                }
                g_Batter.isFullyCharged = true;
            }
            if (g_Pitcher.pitcherActionState >= PITCHER_ACTION_STATE_NO_CONTACT) {
                g_Batter.chargeStatus = CHARGE_SWING_STAGE_RELEASE;
            }
        }

        g_Batter.chargeUp = (f32)g_Batter.chargeFrames / (f32)g_Batter.frameFullyCharged;

        if (g_Batter.chargeUp > 1.f) {
            g_Batter.chargeUp = 1.f;
        }
    }
}

// .text:0x0001325C size:0x3B8 mapped:0x806522f0
void ifSwing(void) {
    if (g_Batter.swingInd) {
        if (g_Batter.framesSinceStartOfSwing == 0) {
            if (g_Batter.isBallInHittableZone == BALL_HITTABLE_HITTABLE) {
                g_Batter.swungInHittableZoneInd = TRUE;
            } else {
                g_Batter.swungInHittableZoneInd = FALSE;
            }
        }

        if (g_Batter.frameSwung < 0) {
            g_Batter.frameSwung = g_Ball.pitchHangtimeCounter;
        }

        g_Batter.framesSinceStartOfSwing++;
        g_Batter.Stored_Frame_SwingContact_SinceMiss = g_Batter.framesSinceStartOfSwing;
        sndFXKeyOff(sound_crowd_EffectsStruct.batterChargeVoice);
        if (g_Batter.framesSinceStartOfSwing == swingTimingFrames[VIDEO_RATE][g_Batter.hitGeneralType][1]) {
            if (g_Batter.hitGeneralType) {
                playSoundEffect(SFX_SWING_CHARGE); // charge swing
            } else {
                playSoundEffect(SFX_SWING_SLAP); // slap swing
            }
        }

        if (g_Batter.framesSinceStartOfSwing >= g_Batter.frameDelay[g_Batter.hitGeneralType ? 1 : 0] &&
            g_Batter.noSwingAnimationInd) {
            g_Batter.swingInd = 0;
            g_Batter.unused_checkSwingInd = 0;
            g_Batter.framesSinceStartOfSwing = 0;
            g_Batter.chargeFrames = 0;
            g_Batter.chargeStatus = CHARGE_SWING_STAGE_NONE;
            g_Batter.isFullyCharged = FALSE;
            if (g_Batter.captainStarSwingActivated) {
                sndFXKeyOff(lbl_3_bss_34);
            }
        } else {
            if (g_Batter.contactMadeInd == 0 && g_Batter.framesSinceStartOfSwing < FRAME_COUNT_HIT_WINDOW) {
                calculateIfHitBall();
            }

            if (g_Batter.contactMadeInd) {
                calculateHitVariables();
                if (g_Batter.moonShotInd) {
                    g_GameLogic.PauseSimulationFrameCount = g_hitShorts[VIDEO_RATE].moonshotGamePause;
                } else if (g_Batter.captainStarSwingActivated) {
                    g_GameLogic.PauseSimulationFrameCount = g_hitShorts[VIDEO_RATE].captainStarHitGamePause;
                } else {
                    g_GameLogic.PauseSimulationFrameCount = g_hitShorts[VIDEO_RATE].regularHitGamePause;
                }

                if (g_GameLogic.PauseSimulationFrameCount) {
                    g_System.animationsFrozen = TRUE;
                }

                starSwingSpendStars();
                if (g_Minigame.GameMode_MiniGame == SECONDARY_GAME_MODE_TOY_FIELD) {
                    if (g_Ball.bODQualifyingHitInd) {
                        rumblePlayer(g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID], 2);
                    }
                } else if (g_Minigame.GameMode_MiniGame != SECONDARY_GAME_MODE_BOBOMB_DERBY &&
                           !g_Batter.aiControlledInd && !g_Batter.captainStarSwingActivated && !g_Batter.moonShotInd &&
                           (((g_Batter.isFullyCharged && g_Batter.contactType == HIT_CONTACT_TYPE_PERFECT)) ||
                            (g_Pitcher.starPitchType && !g_Batter.chargeStatus))) {
                    if (g_d_GameSettings.minigamesEnabled) {
                        rumblePlayer(g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID], 2);
                    } else {
                        rumblePlayer(TEAM_RUMBLE_PLAYER(g_GameLogic.teamBatting), 2);
                    }
                }
            }

            if (g_Ball.pitchHangtimeCounter > 0) {
                if (g_Batter.framesSinceStartOfSwing >= swingTimingFrames[VIDEO_RATE][0][1] && g_Batter.unused_checkSwingInd == 0) {
                    g_Batter.missSwingOrBunt = DID_SWING_TYPE_SWING;
                    g_Pitcher.strikeInd = 1;
                }
                if (g_Batter.framesSinceStartOfSwing >= swingTimingFrames[VIDEO_RATE][0][3]) {
                    starSwingSpendStars();
                }
            }
        }
    }
}

// .text:0x00013008 size:0x254 mapped:0x80651e70
void starSwingSpendStars(void) {
    VecXYZ effectPos;
    u8* pStars;
    u8 miniGamesEnabled = g_d_GameSettings.minigamesEnabled;
    int actorIndex;

    if (!miniGamesEnabled && g_Batter.isStarSwing && !g_Batter.starSwing_starsHaveBeenSpent) {
        pStars = &g_GameLogic.TeamStars[g_GameLogic.teamBatting];
        if (*pStars) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE ||
                g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
                if (g_Batter.moonShotInd) {
                    *pStars -= starPowerCosts.moonShotCost;
                } else if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting] == g_Batter.rosterID &&
                           g_Batter.captainStarSwingActivated) {
                    if (*pStars >= starPowerCosts.captainStarCost) {
                        *pStars -= starPowerCosts.captainStarCost;
                    } else {
                        return;
                    }
                } else if (g_Batter.captainStarSwingActivated) {
                    if (*pStars >= starPowerCosts.nonCaptain_CaptainStarCost) {
                        *pStars -= starPowerCosts.nonCaptain_CaptainStarCost;
                    } else {
                        return;
                    }
                } else if (g_Batter.noncaptainStarSwing) {
                    if (*pStars >= starPowerCosts.regularStarCost) {
                        *pStars -= starPowerCosts.regularStarCost;
                    } else {
                        return;
                    }
                }
            }
            g_Batter.starSwing_starsHaveBeenSpent = TRUE;
            if (!miniGamesEnabled && g_Batter.aiControlledInd == 0) {
                rumblePlayer(TEAM_RUMBLE_PLAYER(g_GameLogic.teamBatting), 2);
            }

            if (g_Batter.aiControlledInd) {
                g_AiLogic.nStarSwingsThisAB++;
                g_AiLogic.aiUsedStarSwingInd[g_GameLogic.battingTeamIsHome] = 1;
                g_AiLogic.batterAIABStrat = -1;
            }

            actorIndex = ACTOR_SLOT_BATTER;
            if (g_d_GameSettings.minigamesEnabled) {
                actorIndex = g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID];
            }
            getCharacterPartPosition(actorIndex, 26, &effectPos);
            queueStarHitEffect(g_Batter.captainStarHitPitch, effectPos.x, effectPos.y, effectPos.z);
        }
    }
}

// .text:0x00012DDC size:0x22C mapped:0x80651e70
void ifBunt(void) {
    if (g_Batter.framesBuntHeld < S16_MAX - 1) {
        g_Batter.framesBuntHeld++;
    } else {
        g_Batter.framesBuntHeld = S16_MAX;
    }

    if (g_Batter.chargeStatus != CHARGE_SWING_STAGE_NONE) {
        g_Batter.buntStatus = BUNT_STATUS_NONE;
        return;
    } else if (g_Batter.buntStatus == BUNT_STATUS_STARTING) {
        if (g_Batter.framesBuntHeld >= FRAME_COUNT_HOLD_FOR_BUNT) {
            if ((g_Pitcher.framesUntilUnhittable < 3) && (g_Ball.pitchHangtimeCounter > 0)) {
                g_Batter.buntStatus = BUNT_STATUS_RETREATING;
                g_Batter.framesBuntHeld = FRAME_COUNT_BEGIN_RETREATING;
            } else {
                g_Batter.buntStatus = BUNT_STATUS_SHOWING;
            }
        } else {
            // Let go before the bat was out.
            if (!g_Batter.isBunting) {
                g_Batter.buntStatus = BUNT_STATUS_RETREATING;
                g_Batter.framesBuntHeld = FRAME_COUNT_BEGIN_RETREATING;
            }
        }
    } else if (g_Batter.buntStatus == BUNT_STATUS_SHOWING) {
        g_Batter.framesBuntHeld = FRAME_COUNT_BUNT_ACTIVE;
        if (!g_Batter.isBunting) {
            if (g_Ball.pitchHangtimeCounter > 0) {
                if (g_Pitcher.framesUntilUnhittable > 15) {
                    g_Batter.buntStatus = BUNT_STATUS_PULLED_BACK;
                    g_Batter.framesBuntHeld = FRAME_COUNT_BEGIN_RETREATING;
                } else {
                    g_Batter.buntStatus = BUNT_STATUS_LATE;
                }
            } else {
                g_Batter.buntStatus = BUNT_STATUS_RETREATING;
                g_Batter.framesBuntHeld = FRAME_COUNT_BEGIN_RETREATING;
            }
        } else {
            calculateIfHitBall();
            if (g_Batter.contactMadeInd) {
                g_Batter.contactMadeInd = true;
                g_Pitcher.strikeInd = true;
                g_Batter.hitGeneralType = g_Batter.buntStatus = BUNT_STATUS_STRIKE;
                calculateHitVariables();
            } else if (g_Batter.batPosition.z > g_Ball.ballPosition.z && g_Ball.pitchHangtimeCounter > 1) {
                g_Batter.missedBuntStatus = MISSED_BUNT_STATUS_JUST_MISSED;
                g_Batter.buntStatus = BUNT_STATUS_STRIKE;
                g_Pitcher.strikeInd = true;
                g_Batter.missSwingOrBunt = DID_SWING_TYPE_BUNT;
            }
        }
    } else if (g_Batter.buntStatus == BUNT_STATUS_RETREATING) {
        if (g_Batter.framesBuntHeld > FRAME_COUNT_BUNT_RETREAT) {
            g_Batter.buntStatus = BUNT_STATUS_NONE;
        }
    } else if (g_Batter.buntStatus == BUNT_STATUS_PULLED_BACK) {
        if (g_Batter.framesBuntHeld > FRAME_COUNT_BUNT_PULL_BACK) {
            g_Batter.buntStatus = BUNT_STATUS_NONE;
        }
    }
}

// .text:0x00012CB4 size:0x128 mapped:0x80651d48
// Checks whether the bat meets the ball this frame: the ball has to cross the batter's z between the
// last frame and this one, on a hittable frame of the swing, within reach of the bat.
#pragma dont_inline on // the compiler would inline this into its callers
void calculateIfHitBall(void) {
    f32 batterZ;
    f32 ballX; // where the ball crosses the batter's z
    // The pitch hit the batter or got to the catcher.
    if (g_Pitcher.pitchDidntResultInLiveBallInd) {
        return;
    }

    if (g_Batter.isBunting) {
        batterZ = g_Batter.boxPosition.z;
    }
    else if (!hittableFrameInd[VIDEO_RATE][g_Batter.hitGeneralType != BAT_CONTACT_TYPE_SLAP][g_Batter.framesSinceStartOfSwing]) {
        return;
    } else {
        batterZ = g_Batter.boxPosition.z;
    }

    if (batterZ >= g_Ball.pastCoordinates[0].z || batterZ < g_Ball.ballPosition.z) {
        return;
    }

    {
        // BUG: this should interpolate x between the ball's position now and three frames ago, but the
        // fraction is measured from now and applied from the old position. The ball has only just
        // crossed, so the result is close to where it was three frames ago. Checked in the running game.
        f32 dX;
        f32 dZ;
        dZ = g_Ball.ballPosition.z - g_Ball.pastCoordinates[2].z;
        dZ = (g_Ball.ballPosition.z - batterZ) / dZ;
        dX = g_Ball.ballPosition.x - g_Ball.pastCoordinates[2].x;
        dX *= dZ;
        ballX = dX + g_Ball.pastCoordinates[2].x;
    }

    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        ballX = -ballX;
    }

    if (ballX - g_Batter.boxPosition.x < batContactRange[g_Batter.trimmedBat].near ||
        ballX - g_Batter.boxPosition.x > batContactRange[g_Batter.trimmedBat].far) {
        return;
    }

    g_Batter.hitContactPos.x = ballX;
    g_Batter.hitContactPos.z = batterZ;
    g_Batter.hitContactPos.y = g_Batter.batPosition.y;
    g_Batter.contactMadeInd = true;
}
#pragma dont_inline off

// .text:0x00012554 size:0x760 mapped:0x806515e8
void calculateHitVariables(void) {
    if (g_Batter.isStarSwing) {
        if (g_Batter.isBunting) {
            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_BUNT;
            g_Batter.moonShotInd = FALSE;
        } else if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] != 0) {
            if (g_Batter.isFullyCharged && g_Batter.contactMadeInd &&
                g_GameLogic.TeamStars[g_GameLogic.teamBatting] >= starPowerCosts.moonShotCost) {
                g_Batter.hitGeneralType = BAT_CONTACT_TYPE_STAR;
                g_Batter.moonShotInd = TRUE;
            } else if (!g_Batter.captainStarHitPitch) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] >= starPowerCosts.regularStarCost &&
                    g_Batter.noncaptainStarSwing) {
                    g_Batter.nonCaptainStarSwingActivated = g_Batter.noncaptainStarSwing;
                    switch (g_Batter.nonCaptainStarSwingActivated) {
                        case REGULAR_STAR_SWING_POPFLY:
                            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_CHARGE;
                            g_Batter.didNonCaptainStarSwingConnect = TRUE;
                            g_Batter.chargeUp = BATTER_MAX_CHARGE;
                            break;
                        case REGULAR_STAR_SWING_GROUNDER:
                            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_CHARGE;
                            g_Batter.didNonCaptainStarSwingConnect = TRUE;
                            g_Batter.chargeUp = BATTER_MAX_CHARGE;
                            break;
                        case REGULAR_STAR_SWING_LINEDRIVE:
                            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_SLAP;
                            break;
                    }
                } else {
                    g_Batter.isStarSwing = FALSE;
                }
            } else if (g_GameLogic.Team_CaptainRosterLoc[g_GameLogic.teamBatting] != g_Batter.rosterID) {
                if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] >= starPowerCosts.nonCaptain_CaptainStarCost) {
                    g_Batter.hitGeneralType = BAT_CONTACT_TYPE_STAR;
                } else{
                    g_Batter.isStarSwing = FALSE;
                }
            } else {
                if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] >= starPowerCosts.captainStarCost) {
                    g_Batter.hitGeneralType = BAT_CONTACT_TYPE_STAR;
                } else {
                    g_Batter.isStarSwing = FALSE;
                }
            }
            if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_STAR || g_Batter.didNonCaptainStarSwingConnect) {
                playSoundEffect(SFX_STAR_ACTIVATE); // star swing
                g_Batter.captainStarSwingActivated = g_Batter.captainStarHitPitch;
                g_Batter.lightFireballStunID = 0;
            }
        }
    }
    calculateContactAndHitType();
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING) {
        if (g_Practice.baserunningPracticeBuntInd) {
            playSoundEffect(SFX_BUNT); // bunt
            g_Ball.buntInd = TRUE;
        } else {
            playSoundEffect(SFX_BAT_CONTACT); // hit
            g_Ball.buntInd = FALSE;
        }
        g_Batter.captainStarSwingActivated = CAPTAIN_STAR_TYPE_NONE;
    } else if (g_Batter.isBunting) {
        calculateBuntHorizontalAngle();
        calculateBuntVerticalAngle();
        calculateBuntHorizontalPower();
        g_Ball.buntInd = TRUE;
        g_Batter.captainStarSwingActivated = CAPTAIN_STAR_TYPE_NONE;
        sound_crowd_EffectsStruct.hitSoundPending = 1;
    } else {
        calculateBallHorizontalAngleHit();
        calculateVerticalAngle();
        calculateHorizontalPower();
        if (g_Batter.unused_checkSwingInd) {
            g_Ball.Hit_HorizontalPower /= 2;
        } else if (!g_Batter.captainStarSwingActivated && g_Batter.contactType >= HIT_CONTACT_TYPE_RIGHT_NICE &&
                   g_Batter.contactType <= HIT_CONTACT_TYPE_LEFT_NICE && g_Batter.chargeUp >= BATTER_MAX_CHARGE) {
            g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = TRUE;
            g_Ball.ballEnergy = g_Ball.Hit_HorizontalPower;
            g_Ball.hardHitIndicator = TRUE;
        }
        sound_crowd_EffectsStruct.hitSoundPending = 1;
    }
    calculateBallVelocityAcceleration();

    if (g_Batter.captainStarSwingActivated) {
        g_Ball.currentStarSwing = g_Batter.captainStarSwingActivated;
        g_Ball.currentStarSwing2 = g_Batter.captainStarSwingActivated;
        g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = FALSE;
        if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DK ||
            g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DIDDY) {
            g_Ball.matchFramesAndBallAngle.bananaHitStartFrame =
                g_Ball.hangtimeOfHit * g_hitFloats[VIDEO_RATE].DKStarHangtimePercentStart;
            g_Ball.matchFramesAndBallAngle.bananaHitEndFrame =
                g_Ball.hangtimeOfHit * g_hitFloats[VIDEO_RATE].DKStarHangtimePercentEnd;
            g_Ball.directionOfBananaHit = g_Batter.batterHand;
        } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WARIO ||
                   g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WALUIGI) {
            g_Ball.warioWaluStarHitDirection = RandomInt_Game(2);
            g_Ball.unused_garlicHitRelated.x = 0.0f;
            g_Ball.matchFramesAndBallAngle.garlicHitFramesUntilHitGroundForSplit =
                g_hitShorts[VIDEO_RATE].framesBeforeGroundWhenGarlicSplits;
        } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BOWSER ||
                   g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BOWSERJR) {
            g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = TRUE;
            g_Ball.hardHitIndicator = TRUE;
            g_Ball.ballEnergy = g_Ball.Hit_HorizontalPower * g_hitFloats[VIDEO_RATE].bulletStarEnergyMultiplier;
#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
        } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_PEACH ||
                   g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DAISY) {
            g_Ball.autoFielderAvoidDropSpotForPeachesStarHit = TRUE;
#endif
        }
    }

    switchFromAtBatToLiveBall();
    g_Ball.ballPosition.x = g_Batter.batterHand == BATTING_HAND_RIGHT ? g_Batter.hitContactPos.x : -g_Batter.hitContactPos.x;
    g_Ball.ballPosition.y = g_Batter.hitContactPos.y;
    g_Ball.ballPosition.z = g_Batter.hitContactPos.z;    

    setLiveBallVariablesAfterContact();
    running_cancelLeadoffs();
    running_initRunnersOnContact();
}

// UNUSED .text:0x000124DC size:0x78 mapped:0x80650f64
static void applyNonCaptainStarSwing_unused(void) {
    g_Batter.nonCaptainStarSwingActivated = g_Batter.noncaptainStarSwing;
    switch (g_Batter.noncaptainStarSwing) {
        case REGULAR_STAR_SWING_POPFLY:
            g_Batter.chargeUp = BATTER_MAX_CHARGE;
            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_CHARGE;
            g_Batter.didNonCaptainStarSwingConnect = true;
            break;
        case REGULAR_STAR_SWING_GROUNDER:
            g_Batter.chargeUp = BATTER_MAX_CHARGE;
            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_CHARGE;
            g_Batter.didNonCaptainStarSwingConnect = true;
            break;
        case REGULAR_STAR_SWING_LINEDRIVE:
            g_Batter.hitGeneralType = BAT_CONTACT_TYPE_SLAP;
            break;
    }
}

// .text:0x00011ED0 size:0x60C mapped:0x80650f64
void calculateContactAndHitType(void) {
    f32 contactSize;
    f32 chargeUp;
    f32 thresholds[2][4]; // [0] for a contact size of 0, [1] for 100

    f32 diff;
    f32 contactQualityAbsolute;
    int i, j;
    
    contactSize = g_Batter.contactSize_capped[BAT_CONTACT_TYPE_SLAP];
    chargeUp = g_Batter.chargeUp;
    if (g_Batter.captainStarSwingActivated) {
        contactSize = 100.0f;
        chargeUp = 0.0f;
    }

    if (g_Batter.isBunting) {
        contactSize = g_Batter.buntingContactSize;
    } else if (chargeUp > 0.0f) {
        contactSize = g_Batter.contactSize_capped[BAT_CONTACT_TYPE_CHARGE];
    } else if (g_Batter.chemLinksOnBase != 0) {
        contactSize *= chemistryMultipliers.chemMult[g_Batter.chemLinksOnBase - 1];
    }
    
    for (j = 0; j < ARRAY_SIZE(thresholds); j++) {
        for (i = 0; i < ARRAY_SIZE(*thresholds); i++) {
            thresholds[j][i] = ballContactArray[g_Batter.trimmedBat][g_Batter.hitGeneralType][g_Batter.easyBatting][j][i];
        }
    }

    diff = g_Batter.hitContactPos.x - g_Batter.boxPosition.x;
    
    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        diff = -diff;
    }
    if (diff < 0.0f) {
        contactQualityAbsolute =
            -((diff / BatterHitbox[g_Batter.charID].HorizontalRangeNear) * 100.0f) + 100.0f;
    } else {
        contactQualityAbsolute =
            ((diff / BatterHitbox[g_Batter.charID].HorizontalRangeFar) * 100.0f) + 100.0f;
    }
    
    if (contactQualityAbsolute < 0.0f) {
        contactQualityAbsolute = 0.0f;
    }
    if (contactQualityAbsolute > 200.0f) {
        contactQualityAbsolute = 200.0f;
    }
    g_Batter.contactQualityAbsolute = contactQualityAbsolute;
    for (i = 0; i < ARRAY_SIZE(g_Batter.contactTypeThresholds); i++) {
        diff = thresholds[1][i] - thresholds[0][i];
        g_Batter.contactTypeThresholds[i] = thresholds[0][i] + (contactSize / 100.f) * diff;
    }
    for (i = 0; i < ARRAY_SIZE(g_Batter.contactTypeThresholds); i++) {
        if (g_Batter.contactTypeThresholds[i] > g_Batter.contactQualityAbsolute) {
            break;
        }
    }
    g_Batter.contactType = i;
    
    switch (g_Batter.contactType) {
        case HIT_CONTACT_TYPE_RIGHT_SOUR: {
            g_Batter.contactQuality = g_Batter.contactQualityAbsolute / g_Batter.contactTypeThresholds[0];
        } break;
        case HIT_CONTACT_TYPE_RIGHT_NICE: {
            g_Batter.contactQuality = inv_lerp(g_Batter.contactTypeThresholds[0], g_Batter.contactTypeThresholds[1],
                                               g_Batter.contactQualityAbsolute);
        } break;
        case HIT_CONTACT_TYPE_PERFECT: {
            if (g_Batter.contactQualityAbsolute < 100.0f) {
                g_Batter.contactQuality = inv_lerp(g_Batter.contactTypeThresholds[1], g_Batter.contactTypeThresholds[2],
                                                   g_Batter.contactQualityAbsolute);
            } else {
                g_Batter.contactQuality = flipped_inv_lerp(g_Batter.contactTypeThresholds[1], g_Batter.contactTypeThresholds[2],
                                                    g_Batter.contactQualityAbsolute);
            }
            if (ContactPerfectThresholds[g_Batter.hitGeneralType][0] <= g_Batter.contactQualityAbsolute &&
                ContactPerfectThresholds[g_Batter.hitGeneralType][1] >= g_Batter.contactQualityAbsolute) {
                g_Batter.deadCenterContactInd = TRUE;
            }
        } break;
        case HIT_CONTACT_TYPE_LEFT_NICE: {
            g_Batter.contactQuality = flipped_inv_lerp(g_Batter.contactTypeThresholds[2], g_Batter.contactTypeThresholds[3],
                                                g_Batter.contactQualityAbsolute);
        } break;
        default: { // HIT_CONTACT_TYPE_LEFT_SOUR
            g_Batter.contactQuality =
                flipped_inv_lerp(g_Batter.contactTypeThresholds[3], 200.0f, g_Batter.contactQualityAbsolute);
        } break;
    }

    if (g_Batter.moonShotInd) {
        if (g_Batter.contactType != HIT_CONTACT_TYPE_PERFECT) {
            g_Batter.moonShotInd = FALSE;
        } else {
            g_Batter.captainStarSwingActivated = FALSE;
        }
    }

    if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_SLAP || g_Batter.hitGeneralType == BAT_CONTACT_TYPE_CHARGE) {
        int contactHitType = HIT_TYPE_SLAP_SOUR;
        if (g_Batter.contactType == HIT_CONTACT_TYPE_PERFECT) {
            contactHitType = HIT_TYPE_SLAP_PERFECT;
        } else if (g_Batter.contactType == HIT_CONTACT_TYPE_RIGHT_NICE ||
                   g_Batter.contactType == HIT_CONTACT_TYPE_LEFT_NICE) {
            contactHitType = HIT_TYPE_SLAP_NICE;
        }

        // BUG: always overwritten just below, so the star pitch row of hitTrajOptions is never used.
        if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
            g_Batter.hitType = HIT_TYPE_STAR_PITCH;
        }

        if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT) {
            if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_SLAP) {
                g_Batter.hitType = contactHitType + HIT_TYPE_PERFECT_PITCH;
            } else {
                g_Batter.hitType = contactHitType + HIT_TYPE_PERFECT_PITCH_CHARGE;
            }
        } else if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CURVE) {
            if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_SLAP) {
                g_Batter.hitType = contactHitType + HIT_TYPE_SLAP;
            } else {
                g_Batter.hitType = contactHitType + HIT_TYPE_CHARGE;
            }
        } else {
            if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_SLAP) {
                g_Batter.hitType = contactHitType + HIT_TYPE_CHANGE_UP;
            } else {
                g_Batter.hitType = contactHitType + HIT_TYPE_CHANGE_UP_CHARGE;
            }
        }
    }
}

// Up or down on the stick or D-pad at contact
typedef enum _STICK_UP_DOWN_INPUT {
    STICK_UP_DOWN_INPUT_NONE,
    STICK_UP_DOWN_INPUT_UP,
    STICK_UP_DOWN_INPUT_DOWN,
} STICK_UP_DOWN_INPUT;

// The five launch angle zones of a hit, the order of trajZones and of the vertical angle tables
typedef enum _TRAJ_ZONE {
    TRAJ_ZONE_BOTTOM,
    TRAJ_ZONE_LOW,
    TRAJ_ZONE_MID,
    TRAJ_ZONE_HIGH,
    TRAJ_ZONE_TOP,
    TRAJ_ZONE_COUNT,
} TRAJ_ZONE;

// Rows of hitTrajOverrideVertAngleRanges, plus one. Both rows hold the same angles, 44 to 48 degrees.
enum {
    TRAJ_OVERRIDE_NONE,
    TRAJ_OVERRIDE_HIGH_FLY_A,
    TRAJ_OVERRIDE_HIGH_FLY_B,
};


// .text:0x00011B9C size:0x334 mapped:0x80650c30
void calculateBallHorizontalAngleHit(void) {
    int angleRangeLower, angleRangeUpper, angleRange, horizAngle;
    BOOL isCharge = TRUE;
    InputStruct* inputs = selectBattingInput();

    if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_SLAP) {
        isCharge = FALSE;
    }

    if (!g_Batter.aiControlledInd) {
        if (inputs->buttonInput & INPUT_BUTTON_RIGHT) {
            if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
                g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_AWAY;
            } else {
                g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_TOWARDS;
            }
        } else if (inputs->buttonInput & INPUT_BUTTON_LEFT) {
            if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
                g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_TOWARDS;
            } else {
                g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_AWAY;
            }
        }
    } else if (g_AiLogic.batterAILeftRightInput == AI_SIDEWAYS_INPUT_TOWARDS) {
        g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_TOWARDS;
    } else if (g_AiLogic.batterAILeftRightInput == AI_SIDEWAYS_INPUT_AWAY) {
        g_Batter.inputDirection = STICK_SIDEWAYS_INPUT_AWAY;
    }

    angleRangeLower = BattingAngleRanges[VIDEO_RATE][g_Batter.inputDirection][isCharge][g_Batter.framesSinceStartOfSwing][0];
    angleRangeUpper = BattingAngleRanges[VIDEO_RATE][g_Batter.inputDirection][isCharge][g_Batter.framesSinceStartOfSwing][1];

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        angleRangeLower = ToyFieldBattingAngleRanges[VIDEO_RATE][g_Batter.inputDirection][isCharge][g_Batter.framesSinceStartOfSwing][0];
        angleRangeUpper = ToyFieldBattingAngleRanges[VIDEO_RATE][g_Batter.inputDirection][isCharge][g_Batter.framesSinceStartOfSwing][1];
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        angleRangeLower = BarrelBatterBattingAngleRanges[VIDEO_RATE][g_Batter.inputDirection][isCharge][g_Batter.framesSinceStartOfSwing][0];
        angleRangeUpper = BarrelBatterBattingAngleRanges[VIDEO_RATE][g_Batter.inputDirection][isCharge][g_Batter.framesSinceStartOfSwing][1];
    }
    
    angleRange = angleRangeUpper - angleRangeLower;

    if (angleRange < 0) {
        horizAngle = angleRangeLower + (g_Ball.StaticRandomInt1 % -angleRange);
    } else if (angleRange > 0) {
        horizAngle = angleRangeLower + (g_Ball.StaticRandomInt1 % angleRange);
    } else {
        horizAngle = angleRangeLower;
    }

    horizAngle += SANG_ANG_90; // the table measures from straight up the middle

    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        if (horizAngle <= SANG_ANG_180) {
            horizAngle = SANG_ANG_180 - horizAngle;
        } else {
            horizAngle = (SANG_ANG_360 + SANG_ANG_180) - horizAngle;
        }
    }

    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_HorizontalAngle = g_Practice.practice_hitHorizontalAngle;
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE ||
               g_Practice.selectedPracticeType != PRACTICE_TYPE_FIELDING) {
        g_Ball.Hit_HorizontalAngle = normalizeAngle(horizAngle);
    }
}

// .text:0x00011468 size:0x734 mapped:0x806504fc
void calculateVerticalAngle(void) {
    InputStruct* inputs = &g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]];
    int swingType = g_Batter.hitGeneralType;
    int trajOverrideCode = TRAJ_OVERRIDE_NONE;
    int stick = STICK_UP_DOWN_INPUT_NONE;
    int launchAngle;
    int lowerAngle, upperAngle;

    if (ACTIVE_TUTORIAL()) {
        inputs = &g_Practice.inputs[g_GameLogic.teamBatting];
    } else if (minigame_checkIfAIInputIs_Algorithmic_Or_ControllerBased(
                   g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID])) {
        inputs = &g_Minigame.aiInputs[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    } else if (g_d_GameSettings.minigamesEnabled) {
        inputs = &g_Controls[g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID]];
    }

    if (g_Batter.captainStarSwingActivated) {
        lowerAngle =
            CaptainStarSwingBattingVerticalAngleRanges[g_Batter.captainStarSwingActivated - 1][g_Batter.contactType][0];
        upperAngle =
            CaptainStarSwingBattingVerticalAngleRanges[g_Batter.captainStarSwingActivated - 1][g_Batter.contactType][1];
    } else if (g_Batter.moonShotInd) {
        lowerAngle = HitVertTrajRanges[BAT_CONTACT_TYPE_CHARGE][g_Batter.contactType][TRAJ_ZONE_MID][0];
        upperAngle = HitVertTrajRanges[BAT_CONTACT_TYPE_CHARGE][g_Batter.contactType][TRAJ_ZONE_MID][1];
    } else if (g_Batter.nonCaptainStarSwingActivated) {
        lowerAngle = NonCaptainStarSwingBattingVerticalAngleRanges[g_Batter.nonCaptainStarSwingActivated - 1]
                                                                  [g_Batter.contactType][0];
        upperAngle = NonCaptainStarSwingBattingVerticalAngleRanges[g_Batter.nonCaptainStarSwingActivated - 1]
                                                                   [g_Batter.contactType][1];
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        int ang = 0;
        if (inputs->buttonInput & INPUT_BUTTON_UP) {
            ang = 2;
        } else if (inputs->buttonInput & INPUT_BUTTON_DOWN) {
            ang = 1;
        }
        if (g_Batter.contactType >= HIT_CONTACT_TYPE_RIGHT_NICE && g_Batter.contactType <= HIT_CONTACT_TYPE_LEFT_NICE) {
            launchAngle = bB_launchAngles[0][ang];
        } else {
            launchAngle = bB_launchAngles[1][ang];
        }
        goto haveLaunchAngle; // Fixed angles, so nothing to pick from a range. Needed to match.
    } else {
        u8 zoneWeights[TRAJ_ZONE_COUNT];
        int hudPopup;
        int forceHighFlags;
        int zoneFlags;
        u8 highLow;
        if (g_Batter.aiControlledInd == 0) {
            if (inputs->buttonInput & INPUT_BUTTON_UP) {
                stick = STICK_UP_DOWN_INPUT_UP;
            } else if (inputs->buttonInput & INPUT_BUTTON_DOWN) {
                stick = STICK_UP_DOWN_INPUT_DOWN;
            }
        } else {
            if (g_AiLogic.batterAIUpDownInput == AI_UP_DOWN_INPUT_DOWN) {
                stick = STICK_UP_DOWN_INPUT_DOWN;
            } else if (g_AiLogic.batterAIUpDownInput == AI_UP_DOWN_INPUT_UP) {
                stick = STICK_UP_DOWN_INPUT_UP;
            }
        }
        highLow = g_Batter.trajectoryHighLow;
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            trajZones* t = &bODTrajProbabilities[g_Batter.contactType];
            zoneWeights[TRAJ_ZONE_BOTTOM] = t->bottom;
            zoneWeights[TRAJ_ZONE_LOW] = t->low;
            zoneWeights[TRAJ_ZONE_MID] = t->mid;
            zoneWeights[TRAJ_ZONE_HIGH] = t->high;
            zoneWeights[TRAJ_ZONE_TOP] = t->top;
        } else {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                trajZones* t =
                    &ToyFieldBattingVerticalAngleRangeProbabilities[highLow][swingType][g_Batter.easyBatting][g_Batter.contactType];
                zoneWeights[TRAJ_ZONE_BOTTOM] = t->bottom;
                zoneWeights[TRAJ_ZONE_LOW] = t->low;
                zoneWeights[TRAJ_ZONE_MID] = t->mid;
                zoneWeights[TRAJ_ZONE_HIGH] = t->high;
                zoneWeights[TRAJ_ZONE_TOP] = t->top;
            } else {
                trajZones* t =
                    &BattingVerticalAngleRangeProbabilities[highLow][swingType][g_Batter.easyBatting][g_Batter.contactType];
                zoneWeights[TRAJ_ZONE_BOTTOM] = t->bottom;
                zoneWeights[TRAJ_ZONE_LOW] = t->low;
                zoneWeights[TRAJ_ZONE_MID] = t->mid;
                zoneWeights[TRAJ_ZONE_HIGH] = t->high;
                zoneWeights[TRAJ_ZONE_TOP] = t->top;
            }
            forceHighFlags = hitTrajOptions[g_Batter.hitType].options[HIT_OPTION_TRAJECTORY_FLAGS - g_Batter.easyBatting];
            zoneFlags = hitTrajOptions[g_Batter.hitType].options[HIT_OPTION_TRAJECTORY_FLAGS - g_Batter.easyBatting];
            hudPopup = hitTrajOptions[g_Batter.hitType].hudPopup;

            // The top and bottom digits of the flags can force a high fly. A 2 there is cancelled by holding
            // down, a 3 by holding up. The table only uses 1, which can't be cancelled, in one row: a sour
            // slap hit off a change-up without easy batting.
            if (forceHighFlags & 0x0F000000) {
                trajOverrideCode = TRAJ_OVERRIDE_HIGH_FLY_A;
                if ((forceHighFlags & 0x0F000000) == 0x02000000) {
                    if (stick == STICK_UP_DOWN_INPUT_DOWN) {
                        trajOverrideCode = TRAJ_OVERRIDE_NONE;
                        hudPopup = 2;
                    }
                } else if (((forceHighFlags & 0x0F000000) == 0x03000000) && (stick == STICK_UP_DOWN_INPUT_UP)) {
                    trajOverrideCode = TRAJ_OVERRIDE_NONE;
                    hudPopup = 2;
                }
            } else if (zoneFlags & 0xF) {
                trajOverrideCode = TRAJ_OVERRIDE_HIGH_FLY_B;
                if ((zoneFlags & 0xF) == 2) {
                    if (stick == STICK_UP_DOWN_INPUT_DOWN) {
                        trajOverrideCode = TRAJ_OVERRIDE_NONE;
                        hudPopup = 2;
                    }
                } else if ((zoneFlags & 0xF) == 3 && (stick == STICK_UP_DOWN_INPUT_UP)) {
                    trajOverrideCode = TRAJ_OVERRIDE_NONE;
                    hudPopup = 2;
                }
            }

            if (hudPopup == 1) {
                g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_HIT_CONTACT;
            } else if (hudPopup == 2) {
                g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_HIT_CONTACT_ALT;
            }

            if (trajOverrideCode == TRAJ_OVERRIDE_NONE) {
                int i;
                // The five digits between them say which zones are allowed.
                // BUG: the mask moves one bit per zone instead of one digit, so a cleared digit doesn't
                // remove its zone.
                for (i = 0; i < TRAJ_ZONE_COUNT; i++) {
                    if (!(zoneFlags & (0xF << (6 - (i + 1))))) {
                        zoneWeights[i] = 0;
                    }
                }

                // Holding down lifts the ball, holding up keeps it on the ground.
                if (stick == STICK_UP_DOWN_INPUT_DOWN) {
                    zoneWeights[TRAJ_ZONE_TOP] += zoneWeights[TRAJ_ZONE_BOTTOM];
                    zoneWeights[TRAJ_ZONE_BOTTOM] = 0;
                } else if (stick == STICK_UP_DOWN_INPUT_UP) {
                    zoneWeights[TRAJ_ZONE_BOTTOM] += zoneWeights[TRAJ_ZONE_HIGH] + zoneWeights[TRAJ_ZONE_TOP];
                    zoneWeights[TRAJ_ZONE_HIGH] = 0;
                    zoneWeights[TRAJ_ZONE_TOP] = 0;
                }
            }
        }

        if (trajOverrideCode) {
            lowerAngle = hitTrajOverrideVertAngleRanges[trajOverrideCode - 1][0];
            upperAngle = hitTrajOverrideVertAngleRanges[trajOverrideCode - 1][1];
        } else {
            int zone = RandomIndexFromWeights(zoneWeights, TRAJ_ZONE_COUNT);
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                lowerAngle = toyFieldHitVertTraj[swingType][g_Batter.contactType][zone][0];
                upperAngle = toyFieldHitVertTraj[swingType][g_Batter.contactType][zone][1];
            } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                lowerAngle = bODHitVertTraj[g_Batter.contactType][zone][0];
                upperAngle = bODHitVertTraj[g_Batter.contactType][zone][1];
            } else {
                lowerAngle = HitVertTrajRanges[swingType][g_Batter.contactType][zone][0];
                upperAngle = HitVertTrajRanges[swingType][g_Batter.contactType][zone][1];
            }
        }
    }

    launchAngle = lowerAngle + g_Ball.StaticRandomInt1 % (upperAngle - lowerAngle);
    
haveLaunchAngle:
    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_VerticalAngle = g_Practice.practice_hitVerticalAngle;
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE ||
               g_Practice.selectedPracticeType != PRACTICE_TYPE_FIELDING) {
        g_Ball.Hit_VerticalAngle = launchAngle;
    }
    if (g_Ball.Hit_VerticalAngle > SANG_ANG_90) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_180 - g_Ball.Hit_VerticalAngle;
        g_Ball.Hit_HorizontalAngle = normalizeAngle(g_Ball.Hit_HorizontalAngle + SANG_ANG_180);
    } else if (g_Ball.Hit_VerticalAngle < -SANG_ANG_90) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_360 + g_Ball.Hit_VerticalAngle;
        g_Ball.Hit_HorizontalAngle = normalizeAngle(g_Ball.Hit_HorizontalAngle + SANG_ANG_180);
    } else if (g_Ball.Hit_VerticalAngle < 0) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_360 + g_Ball.Hit_VerticalAngle;
    }
}

// Contact kinds for the cursed ball power multipliers (cursedBallHitPowerMults).
typedef enum _CONTACT_KIND {
    CONTACT_KIND_PERFECT,
    CONTACT_KIND_NICE,
    CONTACT_KIND_SOUR,
} CONTACT_KIND;

// .text:0x00010D00 size:0x768 mapped:0x8064fd94
void calculateHorizontalPower(void) {
    f32 charged = g_Batter.chargeUp;
    HitPowerRange* contactArray = &BallHitArray[g_Batter.hitGeneralType][g_Batter.contactType];
    f32 lower, upper, calcedDistance, power;
    if (g_Batter.captainStarSwingActivated) {
        contactArray = &CaptainStarSwingExitVelocityArray[g_Batter.captainStarSwingActivated - 1][g_Batter.contactType];
        charged = 0.0f;
    } else if (g_Batter.nonCaptainStarSwingActivated) {
        contactArray = &StarSwingExitVelocityArray[g_Batter.nonCaptainStarSwingActivated - 1][g_Batter.contactType];
        charged = 0.0f;
    }
    if (g_Batter.didNonCaptainStarSwingConnect) {
        g_Batter.chargeDown = 1.0f;
    }

    if (g_Batter.moonShotInd) {
        contactArray = &BallHitArray[BAT_CONTACT_TYPE_CHARGE][g_Batter.contactType];
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        contactArray = &ToyFieldExitVelocityContactArray[g_Batter.hitGeneralType][g_Batter.contactType];
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        contactArray = &BobOmbDerbyExitVelocityContactArray[g_Batter.hitGeneralType][g_Batter.contactType];
    } else if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
        contactArray = &BarrelBatterExitVelocityContactArray[g_Batter.hitGeneralType][g_Batter.contactType];
    }

    lower = contactArray->powerLower;
    upper = contactArray->powerUpper;
    calcedDistance = lower + (upper - lower) * g_Batter.contactQuality;

    if (g_Batter.captainStarSwingActivated) {
        power = 100.0f;
    } else if (charged > 0.0f) {
        // Charging past the peak brings the power back down towards the slap power.
        f32 powerRange;
        f32 lostPower;

        power = g_Batter.hitPower_capped[BAT_CONTACT_TYPE_CHARGE];
        powerRange = (g_Batter.hitPower_capped[BAT_CONTACT_TYPE_CHARGE] - g_Batter.hitPower_capped[BAT_CONTACT_TYPE_SLAP]);
        lostPower = powerRange * g_hitFloats[VIDEO_RATE].overChargeLerpBtwnSlapAndChargePower;
        lostPower = lostPower * (1.0f - g_Batter.chargeDown);
        power -= lostPower;
    } else {
        power = (f32)g_Batter.hitPower_capped[BAT_CONTACT_TYPE_SLAP];
    }

    if (g_Batter.captainStarSwingActivated == CAPTAIN_STAR_TYPE_NONE &&
        g_Batter.nonCaptainStarSwingActivated == REGULAR_STAR_SWING_NONE) {
        int contactKind = CONTACT_KIND_SOUR;
        if (g_Batter.contactType == HIT_CONTACT_TYPE_RIGHT_NICE || g_Batter.contactType == HIT_CONTACT_TYPE_LEFT_NICE) {
            contactKind = CONTACT_KIND_NICE;
        } else if (g_Batter.contactType == HIT_CONTACT_TYPE_PERFECT) {
            contactKind = CONTACT_KIND_PERFECT;
        }
        power *= LinearInterpolateToNewRange(g_Pitcher.calced_cursedBall, 0.0f, 100.0f,
                                             cursedBallHitPowerMults[contactKind][0], cursedBallHitPowerMults[contactKind][1]);
    }

    if (g_Batter.chemLinksOnBase != 0 && charged > 0.0f) {
        power *= chemistryMultipliers.chemBattingMult[g_Batter.chemLinksOnBase - 1];
    }

    if (g_Batter.hitType >= 0) {
        power = power * (s32)hitTrajOptions[g_Batter.hitType].options[HIT_OPTION_POWER_PERCENT - g_Batter.easyBatting] / 100.0f;
    }

    power = calcedDistance * (power / 100.0f * (hitPowerStatMultRange[1] - hitPowerStatMultRange[0]) + hitPowerStatMultRange[0]);

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        if (g_Batter.contactType == HIT_CONTACT_TYPE_PERFECT && g_Batter.isFullyCharged) {
            g_Ball.Hit_VerticalAngle = bODHitVertTraj[g_Batter.contactType][4][0] +
                                       g_Ball.StaticRandomInt1 % (bODHitVertTraj[g_Batter.contactType][4][1] -
                                                                  bODHitVertTraj[g_Batter.contactType][4][0]);

            g_Ball.bODQualifyingHitInd = 1;
            g_Minigame.bODAngleIndexBasedOnHitPower = 0;
            power *= bOD_ballConsts.perfectHitPowerMult;

            for (; g_Minigame.bODAngleIndexBasedOnHitPower < 5; g_Minigame.bODAngleIndexBasedOnHitPower++) {
                if (power < bODPowerThresholdsForVertAngles[g_Minigame.bODAngleIndexBasedOnHitPower]) {
                    break;
                }
            }
            g_Ball.Hit_VerticalAngle =
                RandomInt_Game_Range(bOD_hitVertAngleRanges[g_Minigame.bODAngleIndexBasedOnHitPower + 1][0],
                                     bOD_hitVertAngleRanges[g_Minigame.bODAngleIndexBasedOnHitPower + 1][1]);
            g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_HIT_CONTACT;
        } else {
            g_Ball.Hit_VerticalAngle = RandomInt_Game_Range(bOD_hitVertAngleRanges[0][0], bOD_hitVertAngleRanges[0][1]);
#if VERSION >= VERSION_US
            power *= 0.7f;
#endif
        }
    }

    g_Ball.hittingAddedGravityFactor = contactArray->addedGravity * 1e-5f;

    if (g_Batter.captainStarSwingActivated == CAPTAIN_STAR_TYPE_NONE) {
        // Scale by the batter's push/pull power at this angle. ballAngle runs from the foul line on
        // the batter's opposite side (0) to the one on his pull side (0x400).
        int horizAngle = g_Ball.Hit_HorizontalAngle;
        int ballAngle;
        int zone;
        if (horizAngle < ANGLE4K(45)) {
            ballAngle = 0;
        } else if (horizAngle > ANGLE4K(135)) {
            ballAngle = ANGLE4K(90);
        } else {
            ballAngle = horizAngle - ANGLE4K(45);
        }

        if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
            ballAngle = ANGLE4K(90) - ballAngle;
        }

        if (ballAngle < 0x100) {
            zone = 0;
        } else if (ballAngle < ANGLE4K(45)) {
            zone = 1;
            ballAngle -= 0x100;
        } else if (ballAngle < 0x300) {
            zone = 2;
            ballAngle -= ANGLE4K(45);
        } else {
            zone = 3;
            ballAngle -= 0x300;
        }
        power *= LinearInterpolateToNewRange(ballAngle / (f32)0x100, 0.0f, 1.0f,
                                             horizTrajPowerMultipliers[g_Batter.trajectoryPushPull][zone],
                                             horizTrajPowerMultipliers[g_Batter.trajectoryPushPull][zone + 1]);
    }

    if (g_Batter.moonShotInd) {
        power *= g_hitFloats[VIDEO_RATE].moonshotMult;
    }

    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_HorizontalPower = g_Practice.practice_hitHorizontalPower;
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE ||
               g_Practice.selectedPracticeType != PRACTICE_TYPE_FIELDING) {
        g_Ball.Hit_HorizontalPower = power;
    }
}

// .text:0x00010A80 size:0x280 mapped:0x8064fb14
void calculateBuntHorizontalAngle(void) {
    InputStruct* inputs;
    BOOL pullInd = FALSE;
    int horizAngle, lowAtSize0, highAtSize0, lowAtSize100, highAtSize100, lowerAngle, upperAngle, contactSize;
    u8 contactType;

    inputs = selectBattingInput();

    contactType = g_Batter.contactType;
    lowAtSize0 = buntHorizontalAngles0OnRight[contactType][0][0];
    highAtSize0 = buntHorizontalAngles0OnRight[contactType][0][1];
    lowAtSize100 = buntHorizontalAngles0OnRight[contactType][1][0];
    highAtSize100 = buntHorizontalAngles0OnRight[contactType][1][1];
    contactSize = g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP];

    upperAngle = highAtSize0 + (((highAtSize100 - highAtSize0) * contactSize) / 100);
    lowerAngle = lowAtSize0 + (((lowAtSize100 - lowAtSize0) * contactSize) / 100);

    horizAngle = lowerAngle + (g_Ball.StaticRandomInt1 % (upperAngle - lowerAngle));

    if (contactType >= HIT_CONTACT_TYPE_RIGHT_NICE && contactType <= HIT_CONTACT_TYPE_LEFT_NICE) {
        if (inputs->buttonInput & INPUT_BUTTON_LEFT) {
            if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
                pullInd = TRUE;
            }
        } else if (inputs->buttonInput & INPUT_BUTTON_RIGHT) {
            if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                pullInd = TRUE;
            }
        } else {
            pullInd = g_Ball.StaticRandomInt2 % 2;
        }
    } else if (contactType == HIT_CONTACT_TYPE_RIGHT_SOUR) {
        pullInd = TRUE;
    }

    if ((g_Batter.batterHand == BATTING_HAND_RIGHT && pullInd) ||
        (g_Batter.batterHand != BATTING_HAND_RIGHT && !pullInd)) {
        if (horizAngle <= SANG_ANG_180) {
            horizAngle = SANG_ANG_180 - horizAngle;
        } else {
            horizAngle = (SANG_ANG_360 + SANG_ANG_180) - horizAngle;
        }
    }

    g_Ball.Hit_HorizontalAngle = normalizeAngle(horizAngle);
    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_HorizontalAngle = g_Practice.practice_hitHorizontalAngle;
    }
}

// UNUSED .text:0x000108F8 size:0x188 mapped:0x8064f98c
// Never called. See the note on calculateBuntVerticalAngle().
static void calculateBuntVerticalAngle_unused(void) {
    int variant, lowAtSize0, highAtSize0, lowAtSize100, highAtSize100, lowerAngle, upperAngle, contactType;
    variant = 0;
    if (g_Ball.StaticRandomInt1 % 2) {
        variant = 1;
    }

    contactType = g_Batter.contactType;
    lowAtSize0 = buntVerticalAngles[contactType][0][variant][0];
    highAtSize0 = buntVerticalAngles[contactType][0][variant][1];
    lowAtSize100 = buntVerticalAngles[contactType][1][variant][0];
    highAtSize100 = buntVerticalAngles[contactType][1][variant][1];

    lowerAngle = lowAtSize0 + ((g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP] * (lowAtSize100 - lowAtSize0)) / 100);
    upperAngle = highAtSize0 + ((g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP] * (highAtSize100 - highAtSize0)) / 100);
    
    g_Ball.Hit_VerticalAngle = lowerAngle + (g_Ball.StaticRandomInt1 % (upperAngle - lowerAngle));

    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_VerticalAngle = g_Practice.practice_hitVerticalAngle;
    }

    if (g_Ball.Hit_VerticalAngle > SANG_ANG_90) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_180 - g_Ball.Hit_VerticalAngle;
        g_Ball.Hit_HorizontalAngle = normalizeAngle(SANG_ANG_180 + g_Ball.Hit_HorizontalAngle);
    } else if (g_Ball.Hit_VerticalAngle < -SANG_ANG_90) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_360 + g_Ball.Hit_VerticalAngle;
        g_Ball.Hit_HorizontalAngle = normalizeAngle(SANG_ANG_180 + g_Ball.Hit_HorizontalAngle);
    } else if (g_Ball.Hit_VerticalAngle < 0) {
        g_Ball.Hit_VerticalAngle = SANG_ANG_360 + g_Ball.Hit_VerticalAngle;
    }
}

// .text:0x0001087C size:0x7C mapped:0x8064f910
void calculateBuntHorizontalPower(void) {
    s32 minPower = buntPower[g_Batter.contactType][0];
    s32 maxPower = buntPower[g_Batter.contactType][1];

    s32 diff = maxPower - minPower;

    s32 power = g_Ball.StaticRandomInt1 % diff;
    power += minPower;
    g_Ball.Hit_HorizontalPower = power;

    if (ACTIVE_TUTORIAL()) {
        g_Ball.Hit_HorizontalPower = g_Practice.practice_hitHorizontalPower;
    }
}

// .text:0x00010470 size:0x40C mapped:0x8064f504
void calculateBallVelocityAcceleration(void) {
    f32 sinVert, power, cosHoriz, sinHoriz, horizPower, x, z, horizAngle, vertAngle;

    power = g_Ball.Hit_HorizontalPower / 2.f;
    horizAngle = shortAngleToRad_Capped(g_Ball.Hit_HorizontalAngle);
    vertAngle = shortAngleToRad_Capped(g_Ball.Hit_VerticalAngle);
    sinVert = SINF(vertAngle);
    horizPower = COSF(vertAngle) * power;
    cosHoriz = COSF(horizAngle);
    sinHoriz = SINF(horizAngle);

    x = cosHoriz * horizPower;
    z = sinHoriz * horizPower;

    g_Ball.physicsSubstruct.velocity.x = (x) / 100.f;
    g_Ball.physicsSubstruct.velocity.y = (power * sinVert) / 100.f;
    g_Ball.physicsSubstruct.velocity.z = (z) / 100.f;
#if VERSION >= VERSION_EU
    g_Ball.physicsSubstruct.velocity.x *= g_hitFloats[VIDEO_RATE].hitVelocityMult;
    g_Ball.physicsSubstruct.velocity.y *= g_hitFloats[VIDEO_RATE].hitVelocityMult;
    g_Ball.physicsSubstruct.velocity.z *= g_hitFloats[VIDEO_RATE].hitVelocityMult;
#endif

    g_Ball.physicsSubstruct.acceleration.x = 0.f;
    g_Ball.physicsSubstruct.acceleration.y = g_Ball.hittingAddedGravityFactor;
    g_Ball.physicsSubstruct.acceleration.z = 0.f;

    if (!g_Batter.isBunting && (g_Ball.Hit_HorizontalAngle <= 0x900 || g_Ball.Hit_HorizontalAngle >= 0xf00) &&
        g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_DK && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_DIDDY) {

        f32 contactQual, v1, v2;
        int hit_vert, hit_hor;

        BOOL hasSuperCurve =
            checkFieldingStat(g_GameLogic.teamBatting, g_Batter.rosterID, FIELDING_ABILITY_SUPER_CURVE);
        if (g_Batter.nonCaptainStarSwingActivated == REGULAR_STAR_SWING_LINEDRIVE) {
            hasSuperCurve = true;
        }

        power = 1.f;
        contactQual = g_Batter.contactQualityAbsolute;
        if (contactQual > 100.f) {
            contactQual = 200.f - contactQual;
        }
        contactQual *= 0.01f;

        contactQual = (1.0f - contactQual) * s_ballCurveData[hasSuperCurve].x;
        power -= contactQual;

        hit_vert = g_Ball.Hit_VerticalAngle;
        if (hit_vert > 0x180 && hit_vert <= ANGLE4K(90)) {
            int overAngle = hit_vert - 0x180;
            contactQual = overAngle;
            if (overAngle > (f32)ANGLE4K(45)) {
                contactQual = (f32)ANGLE4K(45);
            }

            contactQual *= (2.f / (f32)SANG_ANG_90); // 45 degrees
            power *= (1.f - contactQual);
        }

        hit_hor = g_Ball.Hit_HorizontalAngle;

        if (hit_hor > ANGLE4K(270) || hit_hor < 0x100) {
            hit_hor = 0x100;
        } else if (hit_hor > 0x700) {
            hit_hor = 0x700;
        }

        if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
            hit_hor = SANG_ANG_180 - hit_hor;
        }

        if (hit_hor < 0x460) {
            contactQual = (0x460 - hit_hor) / 864.f;
        } else {
            contactQual = (0x460 - hit_hor) / 672.f;
        }

        power *= contactQual;

        if (power < 0.f) {
            x = -sinHoriz;
            z = cosHoriz;
            power = -power;
        } else if (contactQual > 0.f) {
            x = sinHoriz;
            z = -cosHoriz;
        }

        g_Ball.physicsSubstruct.acceleration.x = x * power * s_ballCurveData[hasSuperCurve].y;
        g_Ball.physicsSubstruct.acceleration.z = z * power * s_ballCurveData[hasSuperCurve].z;

        if (g_Ball.physicsSubstruct.acceleration.z > 0.f) {
            g_Ball.physicsSubstruct.acceleration.z = -g_Ball.physicsSubstruct.acceleration.z;
        }

        if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
            g_Ball.physicsSubstruct.acceleration.x = -g_Ball.physicsSubstruct.acceleration.x;
        }
    }
    estimateAndSetFutureCoords(FUTURE_COORDS_MODE_PREDICTED_SWING);
}

// UNUSED .text:0x000102C8 size:0x1A8 mapped:0x8064f35c
static void starHitSetting_unused(void) {
    E(u8, CAPTAIN_STAR_TYPE) starType = (s8)g_Batter.captainStarSwingActivated;
    g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = false;
    g_Ball.currentStarSwing2 = g_Ball.currentStarSwing = starType;
    if (starType == CAPTAIN_STAR_TYPE_DK || starType == CAPTAIN_STAR_TYPE_DIDDY) {
        g_Ball.matchFramesAndBallAngle.bananaHitStartFrame =
            g_Ball.hangtimeOfHit * g_hitFloats[VIDEO_RATE].DKStarHangtimePercentStart;
        g_Ball.matchFramesAndBallAngle.bananaHitEndFrame = g_Ball.hangtimeOfHit * g_hitFloats[VIDEO_RATE].DKStarHangtimePercentEnd;
        g_Ball.directionOfBananaHit = g_Batter.batterHand;
    }

    else if (starType == CAPTAIN_STAR_TYPE_WARIO || starType == CAPTAIN_STAR_TYPE_WALUIGI) {
        g_Ball.warioWaluStarHitDirection = RandomInt_Game(2);
        g_Ball.unused_garlicHitRelated.x = 0.f;
        g_Ball.matchFramesAndBallAngle.garlicHitFramesUntilHitGroundForSplit =
            g_hitShorts[VIDEO_RATE].framesBeforeGroundWhenGarlicSplits;
    }

    else if (starType == CAPTAIN_STAR_TYPE_BOWSER || starType == CAPTAIN_STAR_TYPE_BOWSERJR) {
        g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy = true;
        g_Ball.hardHitIndicator = true;
        g_Ball.ballEnergy = g_Ball.Hit_HorizontalPower * g_hitFloats[VIDEO_RATE].bulletStarEnergyMultiplier;

    }

#if VERSION >= VERSION_JP // in the demos fielders ignore the Peach and Daisy fake spot
    else if (starType == CAPTAIN_STAR_TYPE_PEACH || starType == CAPTAIN_STAR_TYPE_DAISY) {
        g_Ball.autoFielderAvoidDropSpotForPeachesStarHit = true;
    }
#endif
}
