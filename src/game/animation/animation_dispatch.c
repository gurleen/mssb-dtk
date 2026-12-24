#include "game/math/saturating_increment.h"
#include "game/animation/animation_dispatch.h"
#include "game/animation/character_anims.h"
#include "game/animation/animation_init.h"
#include "game/challenge/star_mission_data.h"
#include "game/math/vec_math.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/ball/foul_detection.h"
#include "game/sound/m_sound.h"
#include "game/stats/stat_lookups.h"
#include "game/match_setup/versus_screens.h"
#define REP_HEADER_DATA_FN getRepHeaderData_animationDispatch
#include "header_rep_data.h"
#include "HugeAnimStruct.h"
#include "game/animation/anim_object.h"
#include "game/camera/cutscene_state.h"
#include "game/frame_counts.h"
#include "main/system/video_rate.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/character_constants.h"
#include "game/math/game_math.h"
#include "game/replay/replay_state.h"
#include "main/effects/hand_foot_effects.h"
#include "main/model/model.h"
#include "C3/actor/actorAnim.h"

// The calls here use the s16 results of game_math.c as ints, without extending them again.
#ifdef __MWERKS__
#define ANGLE_FROM_COORDINATES ((int (*)(f32, f32))calculateAngleFromCoordinates)
#define ANGLE_DIFFERENCE ((int (*)(s16, s16))angleDifferenceNormalized)
#define SHORT_ANGLE ((int (*)(f32))radToShortAngle)
#else
#define ANGLE_FROM_COORDINATES calculateAngleFromCoordinates
#define ANGLE_DIFFERENCE       angleDifferenceNormalized
#define SHORT_ANGLE            radToShortAngle
#endif


// Reset block used by resetAnimTracks: four tracks, 0x90 bytes apart from +0x38.
typedef struct AnimTrack {
    /*0x00*/ s32 _00;
    /*0x04*/ u8 _04[0x0A - 0x04];
    /*0x0A*/ s16 _0A;
    /*0x0C*/ u8 _0C[0x54 - 0x0C];
    /*0x54*/ u8 _54;
    /*0x55*/ u8 _55;
    /*0x56*/ u8 _56;
    /*0x57*/ u8 _57;
    /*0x58*/ f32 _58;
    /*0x5C*/ f32 _5C;
    /*0x60*/ u8 _60[0x90 - 0x60];
} AnimTrack;

typedef struct AnimTrackBlock {
    /*0x00*/ u8 _00[0x38];
    /*0x38*/ AnimTrack tracks[4];
} AnimTrackBlock;


#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])
#define ANIM_POOL(i) ((AnimObject*)hugeAnimStruct.pool[i])
#define ANIM_TRACK_BLOCK ((AnimTrackBlock*)hugeAnimStruct.actorTables[0])

extern void applyRootBoneOffset(int idx, BOOL apply);


// g_PlayAnimState[2..5]: the result pose of each minigame player (or the one player's result).
typedef enum _PLAY_ANIM_RESULT {
    PLAY_ANIM_RESULT_WIN = 0,
    PLAY_ANIM_RESULT_LOSE = 1,
    PLAY_ANIM_RESULT_DRAW = 2,
} PLAY_ANIM_RESULT;


#define MINIGAME_SELECTED_ORDER (*(s8*)&g_Minigame.minigamePlayerSelectedOrder)
#define MINIGAME_SELECTED_SLOT() (g_Minigame.playerSlots.characterIndex[(s8)g_Minigame.minigamePlayerSelectedOrder])
#define MINIGAME_SLOT_OF(i) (((s8*)g_Minigame.minigameControlStruct[1].aIStrength)[(i)])

#if VERSION >= VERSION_EU
s16 batterFrameCounts[7][VIDEO_RATES] = {
    { 30, 24 }, // unlike the others, the first is scaled by more than 50 / 60
    { 90, 75 },
    { 5, 4 },
    { 600, 500 },
    { 12, 10 },
    { 8, 7 },
    { 6, 5 },
};
s16 fielderFrameCounts[14][VIDEO_RATES] = {
    { 60, 50 },
    { 6, 5 },
    { 1, 1 },
    { 15, 12 },
    { 45, 37 },
    { 60, 50 },
    { 15, 12 },
    { 120, 100 },
    { 15, 12 },
    { 30, 25 },
    { 15, 12 },
    { 120, 100 },
    { 15, 12 },
    { 45, 37 },
};
static u8 clamberCatchAnimFrames[VIDEO_RATES] ATTRIBUTE_ALIGN(4) = { 8, 7 };
static u8 slidingCatchThrowWindow[2][VIDEO_RATES] ATTRIBUTE_ALIGN(4) = { { 10, 8 }, { 30, 25 } };
#else
static u8 lbl_3_data_65F0[0x10] = {
    0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
    0x04, 0x14, 0x05, 0x05, 0x05, 0x0F, 0x0F, 0x00,
};
static u8 clamberCatchAnimFrames[VIDEO_RATES] ATTRIBUTE_ALIGN(4) = { 0x08 };
static u8 lbl_3_data_6604[0x2C] = {
    0x14, 0x14, 0x14, 0x3C,
    0x3C, 0x3C, 0x28, 0x28, 0x28, 0x28, 0x28, 0x28,
    0x28, 0x28, 0x28, 0x50, 0x14, 0x14, 0x14, 0x14,
    0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14,
    0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x00,
    0x05, 0x05, 0x05, 0x0F, 0x05, 0x05, 0x05, 0x00,
};
static u8 slidingCatchThrowWindow[2][VIDEO_RATES] = { { 0x0A }, { 0x1E } };
static s16 lbl_3_data_6634[8] = { 0x30, 0x32, 0x32, 0x50, 0x50, 0x19, 0x25, 0x25 };
#endif
// [0 centre, 1 and 2 the two sides][low, middle, high]
static s16 catchAnimations[3][3] = {
    { CHARACTER_ANIM_CATCH_CENTRE_LOW, CHARACTER_ANIM_CATCH_CENTRE_MIDDLE, CHARACTER_ANIM_CATCH_CENTRE_HIGH },
    { CHARACTER_ANIM_CATCH_SIDE_B_LOW, CHARACTER_ANIM_CATCH_SIDE_B_MIDDLE, CHARACTER_ANIM_CATCH_SIDE_B_HIGH },
    { CHARACTER_ANIM_CATCH_SIDE_A_LOW, CHARACTER_ANIM_CATCH_SIDE_A_MIDDLE, CHARACTER_ANIM_CATCH_SIDE_A_HIGH },
};
static u8 catchAnimHoldFrames[VIDEO_RATES] ATTRIBUTE_ALIGN(4) = { BOTH_RATES(0x14, 0x11) };
static s16 catchAnimContactFrames[2][VIDEO_RATES] = { { BOTH_RATES(0x05, 0x04) }, { BOTH_RATES(0x14, 0x11) } };

u16 mirroredBodyPartPairs[0xAE] = {
    0x0016, 0x0010, 0x0017, 0x0011, 0x0018, 0x0012, 0x0019, 0x0013,
    0x001A, 0x0014, 0x001B, 0x0015, 0x0020, 0x001C, 0x0021, 0x001D,
    0x0022, 0x001E, 0x0023, 0x001F, 0x0026, 0x0025, 0x0028, 0x0027,
    0x003D, 0x003C, 0xFFFF, 0x0000, 0x004A, 0x004B, 0xFFFF, 0x0000,
    0x002F, 0x0034, 0x0030, 0x0035, 0x0031, 0x0036, 0x0032, 0x0037,
    0x0033, 0x0038, 0xFFFF, 0x0000, 0x0041, 0x0047, 0x0042, 0x0048,
    0x0043, 0x0049, 0x0044, 0x004A, 0x0045, 0x004B, 0x0046, 0x004C,
    0xFFFF, 0x0000, 0x002F, 0x0034, 0xFFFF, 0x0000, 0x0000, 0x0001,
    0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009,
    0x000E, 0x000F, 0x000D, 0x000C, 0x000B, 0x000A, 0x0016, 0x0017,
    0x0018, 0x0019, 0x001A, 0x001B, 0x0010, 0x0011, 0x0012, 0x0013,
    0x0014, 0x0015, 0x0020, 0x0021, 0x0022, 0x0023, 0x001C, 0x001D,
    0x001E, 0x001F, 0x0024, 0x0026, 0x0025, 0x0028, 0x0027, 0x0029,
    0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F, 0x0030, 0x0031,
    0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039,
    0x003A, 0x003B, 0x003D, 0x003C, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0001, 0x0203, 0x0405, 0x0607,
    0x0809, 0x0A0B, 0x0C0D, 0x000E, 0x0F10, 0x1112, 0x1314, 0x1516,
    0x1700, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0100, 0x0000, 0x0000, 0x0100, 0x0000, 0x0101, 0x0101,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0001, 0x0000, 0x0000, 0x0101,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0101, 0x0000,
};

// .text:0x000674E0 size:0x2C
void resetPlayAnimationStates(void) {
    g_PlayAnimState[0] = 0;
    g_PitcherAnimState.state = PITCH_ANIM_STATE_NONE;
    g_PlayAnimState[1] = 0;
    g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_NONE;
}

// .text:0x0006714C size:0x394 mapped:0x806A61E0
static inline void resetRunnerAnimSlots(void) {
    int i;

    for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
        if (!g_d_GameSettings.minigamesEnabled || (i == 0 && g_Minigame.rosterID >= 0) ||
            g_Minigame.playerSlots.runnerPlayerIndex[i] >= 0) {
            g_RunnerAnimSlots[i]._10 = -1;
            g_RunnerAnimSlots[i]._18 = 0;
            g_RunnerAnimSlots[i]._19 = 0;
            g_RunnerAnimSlots[i]._16 = 0;
        }
    }
}

void resetAndRunAnimations(int arg) {
    int i;
    int k;
    int slotIdx;
    AnimSlot* slot;
    AnimObject* obj;

    resetCharacterAnimStates(arg);
    g_PitcherAnimState.timer = 0;
    g_BatterAnimState.reactionFramesLeft = 0;
    g_BatterAnimState.hitReactionPlayed = 0;
    g_BatterAnimState.idleFrames = 0;
    g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_NONE;
    g_BatterAnimState.swingAnimStarted = 0;
    g_ThrowAnimState[0].type = ANIM_THROW_TYPE_NONE;
    g_ThrowAnimState[1].type = ANIM_THROW_TYPE_NONE;
    g_ThrowAnimState[2].type = ANIM_THROW_TYPE_NONE;
    g_ThrowAnimState[3].type = ANIM_THROW_TYPE_NONE;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        slot = &g_FielderAnimSlots[i];
        slotIdx = i;
        if (g_d_GameSettings.minigamesEnabled) {
            for (slotIdx = 0; slotIdx < MINIGAME_PLAYER_COUNT; slotIdx++) {
                if ((s8)g_Minigame.minigameFielderIndex[slotIdx] == i) {
                    break;
                }
            }
            if (slotIdx >= MINIGAME_PLAYER_COUNT) {
                continue;
            }
        }
        obj = ANIM_OBJ(slotIdx);
        slot->_38 = 0;
        slot->_3A = 0;
        slot->rootMotionActive = 0;
        slot->throwState = THROW_ANIM_STATE_NONE;
        slot->tagAnimPlaying = 0;
        slot->catchAnimId = CHARACTER_ANIM_FIELD_STANCE;
        slot->_47 = 0;
        slot->pendingCatchAnimation = 0;
        slot->catchAnimPlaying = 0;
        slot->catchHoldFrames = 0;
        slot->state = FIELDER_ANIM_STATE_NONE;
        slot->speed = 0.0f;
        if (obj != NULL && (obj == NULL || obj->owner == 0)) {
            setFielderRootMotion(i, 0);
        }
    }

    if (hugeAnimStruct.pitchOnlyMode == 0) {
        resetRunnerAnimSlots();
    }

    resetBatterReaction();
    if (arg == 0) {
        g_PlayAnimState[0] = 1;
        pitcherAnimation();
        batterAnimations();
    }

    if (g_d_GameSettings.minigamesEnabled) {
        fielderAnimations();
    } else {
        fielderAnimations();
        runnerAnimations();
    }
}

// .text:0x00067130 size:0x1C mapped:0x806A61C4
void resetBatterReaction(void) {
    g_BatterAnimState.reaction = BATTER_REACTION_NONE;
    g_BatterAnimState.readyStanceActive = 0;
    g_BatterAnimState.readyFrames = 0;
}

static inline int getAnimationBoneIndex(const AnimObject* object) {
    return object != NULL ? object->partBones[4] : 0xFFFF;
}

static inline int findMinigameFielderSlot(int fielder) {
    int slot;

    for (slot = 0; slot < MINIGAME_PLAYER_COUNT; slot++) {
        if ((s8)g_Minigame.minigameFielderIndex[slot] == fielder) {
            break;
        }
    }
    return slot;
}

// .text:0x000668BC size:0x874 mapped:0x806A5950
void updateFielderAndBatterAnimState(void) {
    f32 time;
    s32 i;
    AnimObject* obj;
    s32 j;
    s32 idx;
    InMemFielder* fielder;
    AnimSlot* slot;
    AnimObject* batterObj;
    AnimObject* pitcherObj;
    s16 animId;

    if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION || g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE) {
        return;
    }

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        ANIM_POOL(i)->isHoldingBall = 0;
    }

    if (g_d_GameSettings.minigamesEnabled) {
        if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B && g_GameLogic.gameStatus <= GAME_STATUS_MINIGAME_READY) {
            return;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE) {
            return;
        }
    }

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        obj = ANIM_OBJ(i);
        if (ANIM_OBJ(i) != NULL && obj->displayState != 0) {
            time = 1.0f;
            idx = getAnimationBoneIndex(obj);

            if (idx != 0xFFFF) {
                time = ACTGetBoneAnimTimeLeft(getAnimObjectActor((CharacterModel*)obj)->actor, idx);
            }
            obj->framesLeft = time / obj->speed;
        }
    }

#if VERSION >= VERSION_JP // the demos do not keep the batter animation time for replays
    if (g_Stats.replayInd != 0 && g_Stats.playFrameCounter == 1) {
        if (ANIM_OBJ(ACTOR_SLOT_BATTER) != NULL && g_Stats.batterAnimFramesLeft != 0) {
            ANIM_OBJ(ACTOR_SLOT_BATTER)->framesLeft = g_Stats.batterAnimFramesLeft - 1;
            ANIM_OBJ(ACTOR_SLOT_BATTER)->forcedAnimFrame = g_Stats.batterAnimFramesLeft - 1;
        }
    }
#endif

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        slot = &g_FielderAnimSlots[i];
        idx = i;
        obj = ANIM_OBJ(i);
        VEC_COPY(&slot->prevPos, &slot->pos);
        fielder->keepAnimOrientationInd = FALSE;
        if (g_d_GameSettings.minigamesEnabled) {
            j = findMinigameFielderSlot(i);
            if (j >= MINIGAME_PLAYER_COUNT) {
                continue;
            }
            idx = g_Minigame.playerSlots.characterIndex[j];
            // BUG: j is the participant slot, but actors are indexed by character slot (idx).
            obj = ANIM_OBJ(j);
        }

        if (slot->catchHoldFrames != 0) {
            fielder->catchAnimLockInd = 1;
        } else {
            fielder->catchAnimLockInd = 0;
        }
        if (slot->catchAnimPlaying != 0 && fielder->catchAnimationFramesCountDown <= 1) {
            fielder->animatingActionInd = 1;
        } else {
            fielder->animatingActionInd = 0;
        }

        if (obj != NULL) {
            if (slot->rootMotionActive != 0) {
                getCharacterPartPosition(idx, 4, &slot->target);
                fielder->velocityX = slot->target.x - fielder->pos.x;
                fielder->velocityZ = slot->target.z - fielder->pos.z;
                fielder->currentVelocity = VEC_LENGTH_XZ((VecXZ*)&fielder->velocityX);
                fielder->pos.x = slot->target.x;
                fielder->pos.z = slot->target.z;
                fielder->movedByAnimInd = 1;
                stopRootMotionAtWall(i, obj);
            } else {
                fielder->movedByAnimInd = 0;
                if (fielder->currentVelocity > fielder->joggingSpeed) {
                    fielder->currentVelocity = fielder->joggingSpeed;
                }
            }
        }

        fielder->throwAnimState = slot->throwState;
        fielder->catchAnimKind = CATCH_ANIM_KIND_NONE;
        if (slot->catchAnimPlaying != 0 && slot->lastCatchAnimation != CATCH_ANIMATION_NONE) {
            switch (slot->lastCatchAnimation) {
                case CATCH_ANIMATION_STANDARD:
                case CATCH_ANIMATION_THROWN_BALL:
                    fielder->catchAnimKind = CATCH_ANIM_KIND_STANDARD;
                    break;
                case CATCH_ANIMATION_DIVE:
                    fielder->catchAnimKind = CATCH_ANIM_KIND_DIVE;
                    break;
            }
        }

        if (slot->tagAnimPlaying != 0) {
            fielder->tagAnimPlayingInd = 1;
            if (fielder->framesInTagAnim < S16_MAX - 1) {
                fielder->framesInTagAnim++;
            } else {
                fielder->framesInTagAnim = S16_MAX;
            }
        } else {
            fielder->tagAnimPlayingInd = 0;
            fielder->framesInTagAnim = 0;
        }

        if (obj != NULL && obj->animId == 0xF) {
            fielder->anim0FPlayingInd = 1;
        } else {
            fielder->anim0FPlayingInd = 0;
        }
#if VERSION < VERSION_EU
        slot->_3C = countHalfUnitStepsToGround(idx, 1);
        slot->_3E = countHalfUnitStepsToGround(idx, 0);
#endif
    }

    if (g_FieldingLogic.pitcher_inPitchingState != 0) {
        pitcherObj = ANIM_OBJ(FIELDING_POSITION_PITCHER);
        idx = FIELDING_POSITION_PITCHER;
        if (g_d_GameSettings.minigamesEnabled) {
            idx = MINIGAME_SELECTED_SLOT();
            pitcherObj = US_JP(ANIM_OBJ(idx), ANIM_POOL(idx));
        }
        getCharacterPartPosition(idx, 4, &g_FielderAnimSlots[FIELDING_POSITION_PITCHER].target);
        g_Pitcher.pitcherCoord.x = g_FielderAnimSlots[FIELDING_POSITION_PITCHER].target.x;
        g_Pitcher.pitcherCoord.z = g_FielderAnimSlots[FIELDING_POSITION_PITCHER].target.z;
        if (pitcherObj != NULL) {
            animId = pitcherObj->animId;
            if (animId == CHARACTER_ANIM_WINDUP || animId == CHARACTER_ANIM_WINDUP_CURVE || (animId == CHARACTER_ANIM_AFTER_PITCH && pitcherObj->framesLeft < 0x1E) ||
                (animId == CHARACTER_ANIM_AFTER_PITCH_CURVE && pitcherObj->framesLeft < 0x1E)) {
                g_Pitcher.pitchDeliveryAnimationPlaying = 1;
            } else {
                g_Pitcher.pitchDeliveryAnimationPlaying = 0;
            }
        } else {
            g_Pitcher.pitchDeliveryAnimationPlaying = 0;
        }
    }

    if (hugeAnimStruct.pitchOnlyMode == 0) {
        batterObj = ANIM_OBJ(ACTOR_SLOT_BATTER);
        if (g_d_GameSettings.minigamesEnabled) {
            batterObj = ANIM_POOL(g_Minigame.playerSlots.characterIndex[(s8)g_Minigame.rosterID]);
        }

        if (g_BatterAnimState.reaction == BATTER_REACTION_NONE) {
            if (batterObj != NULL && (batterObj->animId == CHARACTER_ANIM_BATTER_STANCE || batterObj->animId == CHARACTER_ANIM_BATTER_FIDGET)) {
                g_Batter.noSwingAnimationInd = 1;
            } else {
                g_Batter.noSwingAnimationInd = 0;
            }
        }

        if (batterObj != NULL) {
            if (batterObj->animId == CHARACTER_ANIM_WALK_UP) {
                g_Batter.beginningOfABAnimationOccuring = 1;
            } else {
                g_Batter.beginningOfABAnimationOccuring = 0;
            }

            if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                if (batterObj->animId == CHARACTER_ANIM_SLAP_SWING) {
                    g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_SLAP;
                    g_BatterAnimState.swingAnimFrames++;
                } else if (batterObj->animId == CHARACTER_ANIM_CHARGE_SWING) {
                    g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_CHARGE;
                    g_BatterAnimState.swingAnimFrames++;
                } else if (batterObj->animId == CHARACTER_ANIM_SLAP_FOLLOW_THROUGH) {
                    g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_SLAP_FOLLOW_THROUGH;
                    g_BatterAnimState.swingAnimFrames++;
                } else if (batterObj->animId == CHARACTER_ANIM_CHARGE_FOLLOW_THROUGH) {
                    g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_CHARGE_FOLLOW_THROUGH;
                    g_BatterAnimState.swingAnimFrames++;
                } else if (g_BatterAnimState.swingAnim != BATTER_SWING_ANIM_NONE) {
                    if (g_BatterAnimState.swingAnim == BATTER_SWING_ANIM_DONE) {
                        g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_NONE;
                    } else {
                        g_BatterAnimState.swingAnim = BATTER_SWING_ANIM_DONE;
                        g_BatterAnimState.swingAnimFrames = 0;
                    }
                }
            }

            if (batterObj->animId == CHARACTER_ANIM_STRUCK_OUT_SLAP || (u16)(batterObj->animId - CHARACTER_ANIM_STRUCK_OUT_LOOKING) <= 2 || batterObj->animId == CHARACTER_ANIM_HIT_BY_PITCH) {
                g_BatterAnimState.reactionFramesLeft = batterObj->framesLeft;
            }
        }
    }
}

// .text:0x000664FC size:0x3C0 mapped:0x806A5590
void matchAnimations(void) {
    s32 i;
    u8 status;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_FielderAnimSlots[i].targetValid = 0;
    }

    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_PAUSED || (u8)(status - GAME_STATUS_INNING_TRANSITION) <= 2 ||
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU ||
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_LOAD_PRACTICE_SCREEN ||
        (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.tutorialState == TUTORIAL_STATE_LOADING)) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
            g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU && g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
            minigameIdleAnimations();
        } else {
            for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
                AnimateCharacter(i, CHARACTER_ANIM_STAND, 1, 1, 0, 0, 0, 0);
            }
        }
        return;
    }

    if (status == GAME_STATUS_MVP_END_GAME) {
        if (g_GameLogic.gameStatusStep > 2) {
            minigameEndOfGameAnimations();
        }
        return;
    }
    if (g_pCutsceneState->activeInd != 0) {
        versusScreen_emptyLoop();
        return;
    }
    if (g_PlayAnimState[1] != 0) {
        resetAndRunAnimations(0);
        g_PlayAnimState[1] = 0;
        return;
    }
    if (g_GameLogic.playersJustReset != 0 && g_Ball.totalFramesAtPlay == 0) {
        resetAndRunAnimations(0);
        return;
    }
    g_PlayAnimState[0] = 0;
    pitcherAnimation();
    batterAnimations();
    fielderAnimations();
    runnerAnimations();
}

// .text:0x00066140 size:0x3BC mapped:0x806A51D4
void minigameAnimations(void) {
    s32 i;
    u8 status;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_FielderAnimSlots[i].targetValid = 0;
    }

    if (g_Minigame.endSequencePhase != END_SEQUENCE_PHASE_IDLE || g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU ||
        g_GameLogic.gameStatus == GAME_STATUS_0x26 || g_GameLogic.gameStatus == GAME_STATUS_0x27) {
        minigameEndOfGameAnimations();
        return;
    }

    status = g_GameLogic.gameStatus;
    if (status >= GAME_STATUS_0x1B && status <= GAME_STATUS_0x29) {
        minigameIdleAnimations();
        return;
    }

    if (((u8)(status - GAME_STATUS_INNING_TRANSITION) <= 4 || g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU ||
         g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_LOAD_PRACTICE_SCREEN ||
         g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) &&
        !(g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && status == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY)) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            AnimateCharacter(i, CHARACTER_ANIM_STAND, 1, 1, 0, 0, 0, 0);
        }
        return;
    }

    if (highLevelSimulationFlag[0] != 0) {
        return;
    }
    if (g_PlayAnimState[1] != 0) {
        resetAndRunAnimations(0);
        g_PlayAnimState[1] = 0;
        return;
    }
    if (g_GameLogic.playersJustReset != 0 && g_Ball.totalFramesAtPlay == 0) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            g_PlayAnimState[0] = 0;
        } else {
            resetAndRunAnimations(0);
            return;
        }
    } else {
        g_PlayAnimState[0] = 0;
    }
    pitcherAnimation();
    batterAnimations();
    fielderAnimations();
    runnerAnimations();
}

// .text:0x00065FE0 size:0x160 mapped:0x806A5074
void minigameIdleAnimations(void) {
    BOOL flag;
    AnimObject* obj;
    int i;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        int idx = i;

        flag = 0;
        obj = ANIM_OBJ(i);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            idx = ACTOR_SLOT_BATTER;
            obj = ANIM_OBJ(ACTOR_SLOT_BATTER);
        }
        if (obj != NULL) {
            if (g_Minigame.selectSlots[i].loadedHandedness == 0 || g_Minigame.selectSlots[i].loadedHandedness == 2) {
                flag = 1;
            }
            if (g_Minigame.selectSlots[i].loadedCharID < 0) {
                AnimateCharacter(idx, CHARACTER_ANIM_MENU_IDLE, 1, 1, 1, 0, flag, 0);
            } else if (g_Minigame.selectSlots[i].confirmedInd != 0) {
                if (obj->animId == CHARACTER_ANIM_MENU_IDLE) {
                    AnimateCharacter(idx, CHARACTER_ANIM_MENU_CONFIRM, 0, 1, 1, 0, flag, 0);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_MENU_HAPPY, 1, 1, 0, flag, -1);
                }
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_MENU_IDLE, 1, 1, 1, 0, flag, 0);
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
                break;
            }
        }
    }
}

// .text:0x000657E4 size:0x7FC mapped:0x806A4878
void minigameEndOfGameAnimations(void) {
    BOOL trigger = FALSE;
    BOOL flag;
    s32 k;
    s32 idx;
    E(s32, CHAR_ID) charId;
    s8 player;

    if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {
        if (g_d_GameSettings.minigamesEnabled && g_GameLogic.gameStatusStep == 1) {
            trigger = TRUE;
        }
        if (!g_d_GameSettings.minigamesEnabled && g_GameLogic.gameStatusStep == 3) {
            trigger = TRUE;
        }
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_GameLogic.gameStatusStep == 0) {
        trigger = TRUE;
    }

    if (trigger) {
        if (!g_d_GameSettings.minigamesEnabled) {
            // mvpKind is set in MVPCalculation (result_stats.c). Otherwise a win.
            if (StatsScreenScores.mvpKind == MVP_KIND_LOST) {
                g_PlayAnimState[2] = PLAY_ANIM_RESULT_LOSE;
            } else if (StatsScreenScores.mvpKind == MVP_KIND_TIE) {
                g_PlayAnimState[2] = PLAY_ANIM_RESULT_DRAW;
            } else {
                g_PlayAnimState[2] = PLAY_ANIM_RESULT_WIN;
            }
        } else if (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_Minigame.grandPrixFinalHumanCount == 1) {
            player = g_Minigame.soloPlayerSlot;
            flag = FALSE;

            for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
                if (g_Minigame.grandPrixRanks[k][0] == player && g_Minigame.grandPrixRanks[k][1] == 0) {
                    flag = TRUE;
                    break;
                }
            }
            // grandPrixRanks[k][1] is the place, 0 for first. All four at 0 is a tie for first, a draw.
            if (g_Minigame.grandPrixRanks[0][1] == 0 && g_Minigame.grandPrixRanks[1][1] == 0 && g_Minigame.grandPrixRanks[2][1] == 0 &&
                g_Minigame.grandPrixRanks[3][1] == 0) {
                g_PlayAnimState[2 + g_Minigame.soloPlayerSlot] = PLAY_ANIM_RESULT_DRAW;
            } else if (flag) {
                g_PlayAnimState[2 + g_Minigame.soloPlayerSlot] = PLAY_ANIM_RESULT_WIN;
            } else {
                g_PlayAnimState[2 + g_Minigame.soloPlayerSlot] = PLAY_ANIM_RESULT_LOSE;
            }
        } else if (g_Minigame.miniGameNumberOfParticipants == 1) {
            for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
                if (g_Minigame.playerSlots.characterIndex[k] >= 0) {
                    if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                        if (g_Minigame.newRecordInd != 0) {
                            g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_WIN;
                        } else {
                            g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_LOSE;
                        }
                    } else if (g_Minigame.winLossResult == 1) {
                        g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_WIN;
                    } else {
                        g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_LOSE;
                    }
                }
            }
        } else {
            for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
                if (g_Minigame.playerSlots.characterIndex[k] >= 0) {
                    // The tWonYet indicator is set when no player ranks first: a draw.
                    if (g_Minigame.challenge_minigame_haven_tWonYetIndicator != 0) {
                        g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_DRAW;
                    } else if (g_Minigame.playerSlots.rank[k] == 1) {
                        g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_WIN;
                    } else {
                        g_PlayAnimState[2 + k] = PLAY_ANIM_RESULT_LOSE;
                    }
                }
            }
        }
    }

    if ((!g_d_GameSettings.minigamesEnabled && g_GameLogic.gameStatusStep < 4) ||
        (g_d_GameSettings.minigamesEnabled && g_Minigame.endSequencePhase <= END_SEQUENCE_PHASE_SWITCHER_START)) {
        for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
            if (!g_d_GameSettings.minigamesEnabled) {
                idx = ACTOR_SLOT_BATTER;
            } else {
                if (g_Minigame.playerSlots.characterIndex[k] < 0) {
                    continue;
                }
                idx = g_Minigame.playerSlots.characterIndex[k];
            }
            if (!g_d_GameSettings.minigamesEnabled) {
                flag = TRUE;
            } else if (g_Minigame.selectSlots[k].loadedHandedness == 0 || g_Minigame.selectSlots[k].loadedHandedness == 2) {
                flag = TRUE;
            } else {
                flag = FALSE;
            }
            if (g_PlayAnimState[2 + k] == PLAY_ANIM_RESULT_WIN) {
                AnimateCharacter(idx, CHARACTER_ANIM_MENU_IDLE, 1, 1, 1, 0, flag, 0);
            } else if (g_PlayAnimState[2 + k] == PLAY_ANIM_RESULT_LOSE) {
                AnimateCharacter(idx, CHARACTER_ANIM_LOSE_WAIT, 1, 1, 1, 0, flag, 0);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_DRAW_WAIT, 1, 1, 1, 0, flag, 0);
            }
            if (!g_d_GameSettings.minigamesEnabled) {
                break;
            }
        }
    } else if ((!g_d_GameSettings.minigamesEnabled && g_GameLogic.gameStatusStep == 4 && g_GameLogic.framesInGameStatus_copy == 1) ||
               (g_d_GameSettings.minigamesEnabled && g_Minigame.endSequencePhase == END_SEQUENCE_PHASE_RESULTS_START) ||

               (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_GameLogic.gameStatusStep == 0)) {
        g_Minigame.endSequencePhase = END_SEQUENCE_PHASE_ANIMATIONS;
        for (k = 0; k < MINIGAME_PLAYER_COUNT; k++) {
            if (!g_d_GameSettings.minigamesEnabled) {
                idx = ACTOR_SLOT_BATTER;
            } else {
                if (g_Minigame.playerSlots.characterIndex[k] < 0) {
                    continue;
                }
                idx = g_Minigame.playerSlots.characterIndex[k];
            }
            if (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_Minigame.soloPlayerSlot >= 0 && g_Minigame.soloPlayerSlot != k) {
                continue;
            }
            if (!g_d_GameSettings.minigamesEnabled) {
                flag = TRUE;
                charId = StatsScreenScores.mvpCharID;
            } else if (g_Minigame.selectSlots[k].loadedHandedness == 0 || g_Minigame.selectSlots[k].loadedHandedness == 2) {
                flag = TRUE;
                charId = g_Minigame.playerSlots.charID[k];
            } else {
                flag = FALSE;
                charId = g_Minigame.playerSlots.charID[k];
            }
            if (g_PlayAnimState[2 + k] == PLAY_ANIM_RESULT_WIN) {
                AnimateCharacter(idx, CHARACTER_ANIM_WIN, 0, 1, 1, 0, flag, -1);
                QueueCharacterAnimation(idx, CHARACTER_ANIM_MENU_HAPPY, 1, 1, 0, flag, -1);
                playCharacterSound(charId, VOICE_NO_1);
            } else if (g_PlayAnimState[2 + k] == PLAY_ANIM_RESULT_LOSE) {
                AnimateCharacter(idx, CHARACTER_ANIM_LOSE, 0, 1, 1, 0, flag, -1);
                QueueCharacterAnimation(idx, CHARACTER_ANIM_LOSE_LOOP, 1, 1, 0, flag, -1);
                if (g_Minigame.miniGameNumberOfParticipants > 1) {
                    playCharacterSoundScaled(charId, VOICE_LOSE);
                } else {
                    playCharacterSound(charId, VOICE_LOSE);
                }
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_DRAW, 0, 1, 1, 0, flag, -1);
                QueueCharacterAnimation(idx, CHARACTER_ANIM_DRAW_LOOP, 1, 1, 0, flag, -1);
            }
            if (!g_d_GameSettings.minigamesEnabled) {
                break;
            }
        }
    }
}

// .text:0x00064BDC size:0xC08 mapped:0x806A3C70
void pitcherAnimation(void) {
    int idx = 0;
    int stage;
    AnimObject* obj;
    u8 flag = 0;
#if VERSION >= VERSION_JP // the demos don't put the pitcher on the ground
    VecSrcDst probe;
    CollisionStruct hit;
#endif
    u8 status;

    if (g_Pitcher.handedness != 0) {
        flag = 1;
    }

    if (g_d_GameSettings.minigamesEnabled) {
        if (MINIGAME_SELECTED_ORDER < 0) {
            return;
        }
        idx = g_Minigame.playerSlots.characterIndex[MINIGAME_SELECTED_ORDER];
    }

    obj = ANIM_OBJ(idx);
    if (obj != NULL) {
        if (obj->animId == CHARACTER_ANIM_PITCHER_STRUCK_OUT_BATTER && obj->frame == 1) {
            playCharacterSound(obj->charId, VOICE_STRUCK_OUT);
        } else if (obj->animId == CHARACTER_ANIM_PITCHER_WALKED_BATTER && obj->frame == 1) {
            playCharacterSound(obj->charId, VOICE_SWING_WIDE);
        }
    }

    status = g_GameLogic.gameStatus;
    if (!(status == GAME_STATUS_DEFAULT || (u8)(status - GAME_STATUS_AT_BAT) <= 1 || status == GAME_STATUS_STAR_CHANCE_VS ||
#if VERSION >= VERSION_JP // the demos end the pitcher's animation between Wall Ball turns
          (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && status == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) ||
#endif
          (status == GAME_STATUS_PAUSED && g_PlayAnimState[0] != 0))) {
        if (g_d_GameSettings.minigamesEnabled && status == GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING) {
            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 2, 1, 0, flag, -1);
            g_PitcherAnimState.state = PITCH_ANIM_STATE_STANCE;
        } else {
            g_PitcherAnimState.state = PITCH_ANIM_STATE_NONE;
        }
        return;
    }

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_PITCHING && g_Practice.instructionNumber < 0 &&
        g_Practice.completionMenuActive != 0) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING) {
        return;
    }
    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
        g_PitcherAnimState.state = PITCH_ANIM_STATE_NONE;
        return;
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
        if (g_Minigame.wallBallRotatePitchersInd != 0) {
            return;
        }
        idx = MINIGAME_SELECTED_ORDER;
    }

    if (g_PlayAnimState[0] != 0) {
        stage = 0;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE && !g_d_GameSettings.minigamesEnabled) {
            if (g_Pitcher.playStartOfGameAnimation != 0) {
                g_Pitcher.playStartOfGameAnimation = 0;
                stage = 1;
                if (getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, 0) < pitcherStaminaChangesAndPenalties[3]) {
                    stage = 2;
                }
            } else if (g_Pitcher.nPitchesThisAB == 0 && g_Pitcher.nPickoffAttempts == 0) {
                if (getAdjustedPitcherStamina(g_GameLogic.teamFielding, g_Pitcher.rosterID, 0) < pitcherStaminaChangesAndPenalties[3]) {
                    stage = 2;
                }
            }
        }
        if (stage == 2) {
            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_TIRED, 0, 1, 1, 0, flag, 0);
            QueueCharacterAnimation(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 0, flag, -1);
        } else if (stage == 1) {
            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_TAKES_MOUND, 0, 1, 1, 0, flag, 0);
            QueueCharacterAnimation(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 0, flag, -1);
        } else {
            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 1, 0, flag, 0);
            g_PitcherAnimState.state = PITCH_ANIM_STATE_STANCE;
        }
        return;
    }

    if (g_Pitcher.pitchTotalTimeCounter == 0) {
        if (g_PitcherAnimState.state != PITCH_ANIM_STATE_STANCE) {
            if (!(g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_PITCHING &&
                  g_Practice.instructionNumber < 0 && g_Practice.goalReachedInd != 0)) {
                if (obj->nextAnimId != CHARACTER_ANIM_AFTER_PITCH && obj->nextAnimId != CHARACTER_ANIM_AFTER_PITCH_CURVE) {
                    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL) {
                        if (g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
                            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 1, 0, flag, 0xC);
                        } else if (g_Minigame.miniGameTurnCounter == 0) {
                            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 1, 0, flag, 0xC);
                        } else {
                            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 2, 1, 0, flag, 0xC);
                        }
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 2, 1, 0, flag, 0xC);
                    }
                }
            }
        }
        g_PitcherAnimState.state = PITCH_ANIM_STATE_STANCE;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            return;
        }
        if ((u8)(g_d_GameSettings.GameModeSelected - GAME_TYPE_TOY_FIELD) <= 1) {
            return;
        }
        g_PitcherAnimState.timer = (g_PitcherAnimState.timer < S16_MAX - 1) ? (s16)(g_PitcherAnimState.timer + 1) : S16_MAX;
        if (g_PitcherAnimState.timer > 0x244 && g_Ball.StaticRandomInt1 % 0x78 == 0) {
            g_PitcherAnimState.timer = 0;
            AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_FIDGET, 0, 2, 1, 0, flag, -1);
            QueueCharacterAnimation(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 0, flag, 0xC);
        }
        return;
    }

    g_PitcherAnimState.timer = 0;
    if (g_Pitcher.pitchTotalTimeCounter == 1) {
        stage = 1;
        if (g_Pitcher.ChargePitchType >= CHARGE_PITCH_TYPE_CHARGING || g_Pitcher.TypeOfPitch != PITCH_TYPE_CURVE) {
            AnimateCharacter(idx, CHARACTER_ANIM_WINDUP, 0, 1, 1, 0, flag, -1);
            stage = 0;
            g_Pitcher.windupCountdownUntilBallReleased = g_Pitcher.chargePitchWindupFrames;
        } else {
            AnimateCharacter(idx, CHARACTER_ANIM_WINDUP_CURVE, 0, 1, 1, 0, flag, -1);
            g_Pitcher.windupCountdownUntilBallReleased = g_Pitcher.curvePitchWindupFrames;
        }
        if (obj->charId == CHAR_ID_WALUIGI || obj->charId == CHAR_ID_BRO_HAMMER) {
            stage = 0;
        }
        if (obj->charId == CHAR_ID_DIDDY || obj->charId == CHAR_ID_BOO || (u8)(obj->charId - CHAR_ID_KINGBOO) <= 1 ||
            characterStaticIndexes[obj->charId].requirementRow == 0x17) {
            QueueCharacterAnimation(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 0, flag, 0xC);
        } else {
            QueueCharacterAnimation(idx, stage + CHARACTER_ANIM_PITCH_HOLD, 1, 1, 0, flag, -1);
        }
        g_PitcherAnimState.state = PITCH_ANIM_STATE_WINDUP;
        return;
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
        if (g_Minigame.wallBall_finishPitcherAnimInd == 0) {
            return;
        }
        if (obj->animId == CHARACTER_ANIM_WINDUP) {
            AnimateCharacter(idx, CHARACTER_ANIM_AFTER_PITCH, 0, 1, 1, 0, flag, -1);
        } else {
            AnimateCharacter(idx, CHARACTER_ANIM_AFTER_PITCH_CURVE, 0, 1, 1, 0, flag, -1);
        }
        QueueCharacterAnimation(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 0, flag, 0xC);
        g_PitcherAnimState.state = PITCH_ANIM_STATE_AFTER_PITCH;
        g_Minigame.wallBall_finishPitcherAnimInd = 0;
        return;
    }

    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT && g_Ball.postPitchResultCounter > 1 &&
        g_PitcherAnimState.state != PITCH_ANIM_STATE_AFTER_PITCH) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && g_Minigame.soloMinigameDifficulty != MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            return;
        }
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_PITCHING && g_Practice.instructionNumber < 0 &&
            g_Practice.goalReachedInd != 0) {
            if (g_PitcherAnimState.state != PITCH_ANIM_STATE_STRUCK_OUT) {
                AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STRUCK_OUT_BATTER, 0, 2, 1, 0, flag, -1);
            }
            g_PitcherAnimState.state = PITCH_ANIM_STATE_STRUCK_OUT;
            return;
        }
        if (g_Pitcher.pitchCalledInd != 0) {
            u8 variant;

            if (obj->charId == CHAR_ID_DIDDY || obj->charId == CHAR_ID_BOO || (u8)(obj->charId - CHAR_ID_KINGBOO) <= 1 ||
                characterStaticIndexes[obj->charId].requirementRow == 0x17) {
                AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 2, 1, 0, flag, 0xC);
                g_PitcherAnimState.state = PITCH_ANIM_STATE_AFTER_PITCH;
                return;
            }
            if (obj->animId == CHARACTER_ANIM_WINDUP || obj->animId == CHARACTER_ANIM_WINDUP_CURVE) {
                variant = 2;
            } else {
                variant = 1;
            }
            if (obj->animId == CHARACTER_ANIM_WINDUP || obj->animId == CHARACTER_ANIM_PITCH_HOLD) {
                AnimateCharacter(idx, CHARACTER_ANIM_AFTER_PITCH, 0, variant, 1, 0, flag, 0xC);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_AFTER_PITCH_CURVE, 0, variant, 1, 0, flag, 0xC);
            }
            QueueCharacterAnimation(idx, CHARACTER_ANIM_PITCHER_STANCE, 1, 1, 0, flag, 0xC);
            g_PitcherAnimState.state = PITCH_ANIM_STATE_AFTER_PITCH;
        }
    } else if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_HIT) {
        u8 outcome = g_Pitcher.strikeOutOrWalk;

        if ((outcome == AT_BAT_END_STRIKEOUT && g_PitcherAnimState.state != PITCH_ANIM_STATE_STRUCK_OUT) ||
            ((outcome == AT_BAT_END_WALK || outcome == AT_BAT_END_HIT_BY_PITCH) && g_PitcherAnimState.state != PITCH_ANIM_STATE_WALKED_OR_HIT)) {
            if (obj->framesLeft == 0 || obj->animId == CHARACTER_ANIM_PITCH_HOLD || obj->animId == CHARACTER_ANIM_PITCH_HOLD_CURVE) {
                f32 z, x;

                if (outcome == AT_BAT_END_STRIKEOUT) {
#if VERSION >= VERSION_JP // the demos have no exception for the characters of row 0xB
                    if (characterStaticIndexes[obj->charId].requirementRow == 0xB) {
                        AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STRUCK_OUT_BATTER, 0, 1, 1, 0, flag, 0);
                    } else
#endif
                    {
                        AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_STRUCK_OUT_BATTER, 0, 1, 1, 0, flag, -1);
                    }
                    g_PitcherAnimState.state = PITCH_ANIM_STATE_STRUCK_OUT;
                } else {
                    AnimateCharacter(idx, CHARACTER_ANIM_PITCHER_WALKED_BATTER, 0, 1, 1, 0, flag, -1);
                    g_PitcherAnimState.state = PITCH_ANIM_STATE_WALKED_OR_HIT;
                }
                x = g_FielderAnimSlots[FIELDING_POSITION_PITCHER].target.x;
                z = g_FielderAnimSlots[FIELDING_POSITION_PITCHER].target.z;
                g_Pitcher.pitcher.x = x;
                g_Pitcher.pitcher.z = z;
                if (g_d_GameSettings.minigamesEnabled) {
                    g_Fielders[(s8)g_Minigame.minigameFielderIndex[(s8)g_Minigame.minigamePlayerSelectedOrder]].pos.x = x;
                    g_Fielders[(s8)g_Minigame.minigameFielderIndex[(s8)g_Minigame.minigamePlayerSelectedOrder]].pos.z = z;
                } else {
                    g_Fielders[FIELDING_POSITION_PITCHER].pos.x = x;
                    g_Fielders[FIELDING_POSITION_PITCHER].pos.z = z;
                }
#if VERSION >= VERSION_JP // the demos don't put the pitcher on the ground here
                probe.src.x = g_Fielders[FIELDING_POSITION_PITCHER].pos.x;
                probe.src.y = -1.0f;
                probe.src.z = g_Fielders[FIELDING_POSITION_PITCHER].pos.z;
                probe.dst.x = g_Fielders[FIELDING_POSITION_PITCHER].pos.x;
                probe.dst.y = 1.0f;
                probe.dst.z = g_Fielders[FIELDING_POSITION_PITCHER].pos.z;
#ifndef __MWERKS__
                hit.position.y = 0.0f; // read below even when nothing was hit; the original finds old stack data there
#endif
                checkCollision(&probe, &hit, 0, FALSE);
                g_Fielders[FIELDING_POSITION_PITCHER].actionYOffset = -hit.position.y;
                g_Fielders[FIELDING_POSITION_PITCHER].storedPosY = g_Fielders[FIELDING_POSITION_PITCHER].actionYOffset;
#endif
            }
        }
    }
}

// .text:0x00063AF8 size:0x10E4 mapped:0x806A2B8C
void batterAnimations(void) {
    AnimObject* obj;
    int idx = ACTOR_SLOT_BATTER;
    u8 hand = g_Batter.batterHand ^ 1;
    BOOL runnerForced;
    BOOL trigger;
    u8 status;
    int i;

    if (hugeAnimStruct.pitchOnlyMode != 0) {
        return;
    }
    if (g_d_GameSettings.minigamesEnabled) {
        if (g_Minigame.rosterID < 0) {
            return;
        }
        idx = g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID];
    }

    obj = ANIM_OBJ(idx);
    if (obj == NULL) {
        return;
    }

    if (obj->animId == 0x5D || (u16)(obj->animId - CHARACTER_ANIM_STRUCK_OUT_SLAP) <= 1 || obj->animId == CHARACTER_ANIM_STRUCK_OUT_CHARGE) {
        if (obj->frame == 1) {
            playCharacterSound(obj->charId, VOICE_DEAD_BALL);
        }
    }
    if (obj->animId == CHARACTER_ANIM_HOME_RUN_WATCH || obj->animId == CHARACTER_ANIM_WATCH_PICKOFF) {
        g_BatterAnimState.reaction = BATTER_REACTION_WATCHING;
    }

    if (g_BatterAnimState.reaction == BATTER_REACTION_NONE) {
        status = g_FieldingLogic.liveBallReason;
        if (!(status != PICKOFF_STEAL_CODE_PICKOFF && status != PICKOFF_STEAL_CODE_STEAL && status != PICKOFF_STEAL_CODE_UNUSED_3)) {
            if (g_BallsStrikesOuts.outs < OUTS_PER_HALF_INNING) {
                AnimateCharacter(idx, CHARACTER_ANIM_WATCH_PICKOFF, 1, 1, 1, 0, hand, 0xA);
            }
            goto done;
        }

        if (g_PlayAnimState[0] == 0) {
            if (g_Runners[0].batterStayInBattersBoxReason == BATTER_STAY_REASON_NONE) {
                goto done;
            }
            // WAIT_TO_RUN or later, so this includes a foul ball (BATTER_STAY_REASON_FOUL).
            if (g_Runners[0].batterStayInBattersBoxReason >= BATTER_STAY_REASON_WAIT_TO_RUN) {
                if (g_BatterAnimState.hitReactionPlayed == 0) {

                    if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FAIR) {
                        g_BatterAnimState.hitReactionPlayed = 1;
                    } else if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FAIR_BUNT) {
                        if (g_Ball.framesSinceHit >= BUNT_WATCH_FRAMES) {
                            g_BatterAnimState.hitReactionPlayed = 1;
                        }
                    } else if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FOUL_BUNT) {
                        AnimateCharacter(idx, CHARACTER_ANIM_WATCH_FOUL_BUNT, 0, 2, 1, 0, hand, -1);
                        g_BatterAnimState.hitReactionPlayed = 1;
                    } else if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FOUL) {
                        AnimateCharacter(idx, CHARACTER_ANIM_WATCH_FOUL, 0, 2, 1, 0, hand, -1);
                        g_BatterAnimState.hitReactionPlayed = 1;
                    } else if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_HOME_RUN) {
                        AnimateCharacter(idx, CHARACTER_ANIM_HOME_RUN_WATCH_START, 0, 2, 1, 8, hand, 0);
                        QueueCharacterAnimation(idx, CHARACTER_ANIM_HOME_RUN_WATCH, 1, 1, 0, hand, -1);
                        g_BatterAnimState.hitReactionPlayed = 1;
                    }
                }
                goto done;
            }
        }

        if (g_PlayAnimState[0] != 0) {
            trigger = FALSE;
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    if (g_Minigame.toyField_walkupAnimPendingInd != 0) {
                        g_Minigame.toyField_walkupAnimPendingInd = 0;
                        trigger = TRUE;
                    }
                } else if (g_Pitcher.nPitchesThisAB == 0 && g_Pitcher.nPickoffAttempts == 0 &&
                           g_GameLogic.playBatterWalkupAnimation == 1) {
                    trigger = TRUE;
                }
            }
            if (g_GameLogic.scoutFlag_VsScreenInd != 0) {
                trigger = FALSE;
            }
            if (trigger) {
                AnimateCharacter(idx, CHARACTER_ANIM_WALK_UP, 0, 1, 1, 0, hand, 0);
                QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, 0);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 2, 1, 0, hand, 0);
                g_BatterAnimState.hitReactionPlayed = 0;
                g_BatterAnimState.idleFrames = 0;
            }
            goto done;
        }

        if (g_Ball.totalFramesAtPlay == 3 || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
            if (g_Batter.swingInd == 0 && g_Batter.buntStatus == BUNT_STATUS_NONE) {
                AnimateCharacter(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 2, 1, 0, hand, 0xA);
                g_BatterAnimState.hitReactionPlayed = 0;
                g_BatterAnimState.idleFrames = 0;
            }
        }
        if (g_Pitcher.pitchTotalTimeCounter == 0) {
            if (g_Batter.swingInd != 0 || g_Batter.buntStatus != BUNT_STATUS_NONE) {
                g_BatterAnimState.idleFrames = 0;
            }
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE && g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
                SATURATING_INCREMENT(g_BatterAnimState.idleFrames);
                if (g_BatterAnimState.idleFrames > BATTER_FIDGET_FRAMES && g_Batter.chargeStatus == CHARGE_SWING_STAGE_NONE &&
                    g_Ball.StaticRandomInt1 % 0x78 == 0) {
                    g_BatterAnimState.idleFrames = 0;
                    AnimateCharacter(idx, CHARACTER_ANIM_BATTER_FIDGET, 0, 2, 1, 0, hand, -1);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, 0xF);
                }
            }
        }

        if (g_Batter.chargeStatus != CHARGE_SWING_STAGE_NONE && g_Batter.swingInd == 0) {
            if (g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_HIT) {
                if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_RELEASE) {
                    if (obj->animId != CHARACTER_ANIM_CHARGE_CANCEL && obj->animId != CHARACTER_ANIM_READY_CANCEL && obj->animId != CHARACTER_ANIM_BATTER_STANCE) {
                        if (obj->animId == CHARACTER_ANIM_CHARGE_HOLD) {
                            AnimateCharacter(idx, CHARACTER_ANIM_CHARGE_CANCEL, 1, 1, 1, 0, hand, 0x14);
                            QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, 0xC);
                        } else {
                            AnimateCharacter(idx, CHARACTER_ANIM_READY_CANCEL, 0, 1, 1, 0, hand, 0x14);
                            QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, 0xC);
                        }
                    }
                } else if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_CHARGEUP && g_Batter.chargeFrames == 1) {
                    if (obj->animId == CHARACTER_ANIM_BATTER_STANCE) {
                        AnimateCharacter(idx, CHARACTER_ANIM_CHARGE_START, 0, 3, 1, g_Batter.chargeFrames, hand, 0x14);
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_CHARGE_START, 0, 3, 1, g_Batter.chargeFrames, hand, 0);
                    }
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_CHARGE_HOLD, 1, 1, 0, hand, 0xC);
                }
            }
        } else if (g_BatterAnimState.readyStanceActive != 0) {
            if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT && g_Ball.postPitchResultCounter >= 3) {
                g_BatterAnimState.readyStanceActive = 0;
                if (obj->animId == CHARACTER_ANIM_CHARGE_HOLD) {
                    AnimateCharacter(idx, CHARACTER_ANIM_CHARGE_CANCEL, 0, 1, 1, 0, hand, 0x14);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, -1);
                } else {
                    AnimateCharacter(idx, CHARACTER_ANIM_READY_CANCEL, 0, 1, 1, 0, hand, 0x14);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, 0xC);
                }
            } else {
                g_BatterAnimState.readyFrames++;
            }
        } else if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_WINDUP && g_Batter.buntStatus == BUNT_STATUS_NONE &&
                   g_Batter.swingInd == 0 && g_Pitcher.windupCountdownUntilBallReleased <= LAST_CHARGE_START_FRAMES) {
            AnimateCharacter(idx, CHARACTER_ANIM_READY_START, 0, 3, 1, 0, hand, 0x14);
            QueueCharacterAnimation(idx, CHARACTER_ANIM_READY_HOLD, 1, 1, 0, hand, 0);
            g_BatterAnimState.readyStanceActive = 1;
            g_BatterAnimState.readyFrames = 0;
        }

        if (g_Batter.buntStatus != BUNT_STATUS_NONE) {
            g_BatterAnimState.readyStanceActive = 0;
            if (g_Pitcher.strikeOutOrWalk != AT_BAT_END_WALK) {
                if (g_Batter.missedBuntStatus == MISSED_BUNT_STATUS_JUST_MISSED) {
                    AnimateCharacter(idx, CHARACTER_ANIM_BUNT_MISSED, 0, 1, 1, 0, hand, -1);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 1, 0, hand, 0xA);
                } else if (g_Batter.buntStatus == BUNT_STATUS_STARTING) {
                    if (g_Pitcher.framesUntilUnhittable > 5 && g_Pitcher.framesUntilUnhittable < 0xF) {
                        AnimateCharacter(idx, CHARACTER_ANIM_BUNT_START, 0, 1, 1, 5, hand, -1);
                        goto tail;
                    }
                    AnimateCharacter(idx, CHARACTER_ANIM_BUNT_START, 0, 1, 1, 0, hand, -1);
                } else if (g_Batter.buntStatus == BUNT_STATUS_SHOWING) {
                    AnimateCharacter(idx, CHARACTER_ANIM_BUNT_HOLD, 0, 2, 1, 0, hand, -1);
                } else if (g_Batter.buntStatus == BUNT_STATUS_LATE && g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT &&
                           g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_HIT) {
                    AnimateCharacter(idx, CHARACTER_ANIM_BUNT_LOWER, 0, 1, 1, 0, hand, -1);
                } else if (g_Batter.buntStatus == BUNT_STATUS_LATE && g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT) {
                    AnimateCharacter(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 2, 1, 0, hand, 0xF);
                } else if (g_Batter.buntStatus == BUNT_STATUS_RETREATING || g_Batter.buntStatus == BUNT_STATUS_PULLED_BACK) {
                    if (obj->animId != CHARACTER_ANIM_BATTER_STANCE) {
                        AnimateCharacter(idx, CHARACTER_ANIM_BUNT_LOWER, 0, 1, 1, 0, hand, -1);
                    }
                }
            }
            if (obj->animId == CHARACTER_ANIM_BUNT_LOWER && obj->nextAnimId != CHARACTER_ANIM_BATTER_STANCE && obj->frame > 0 && g_Batter.buntStatus != BUNT_STATUS_STARTING &&
                g_BatterAnimState.readyStanceActive == 0) {
                AnimateCharacter(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 2, 1, 0, hand, 0xF);
            }
        } else if (g_Batter.swingInd != 0) {
            g_BatterAnimState.readyStanceActive = 0;
            if (g_Batter.framesSinceStartOfSwing == 1) {
                if (g_Batter.swungInHittableZoneInd != 0) {
                    g_BatterAnimState.swingAnimDelay = g_Pitcher.framesUntilBallReachesBatterZ - CHARGE_BLEND_LEAD_FRAMES;
                } else {
                    g_BatterAnimState.swingAnimDelay = 0;
                }
                g_BatterAnimState.swingAnimStarted = 0;
            }
            if (g_BatterAnimState.swingAnimDelay <= 0 && g_BatterAnimState.swingAnimStarted == 0) {
                if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_SLAP) {
                    AnimateCharacter(idx, CHARACTER_ANIM_SLAP_SWING, 0, 1, 1, -g_BatterAnimState.swingAnimDelay, hand, 2);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_SLAP_FOLLOW_THROUGH, 0, 1, 0, hand, 0);
                } else {
                    AnimateCharacter(idx, CHARACTER_ANIM_CHARGE_SWING, 0, 1, 1, -g_BatterAnimState.swingAnimDelay, hand, 2);
                    QueueCharacterAnimation(idx, CHARACTER_ANIM_CHARGE_FOLLOW_THROUGH, 0, 1, 0, hand, 0);
                }
                g_BatterAnimState.swingAnimStarted = 1;
            } else {
                g_BatterAnimState.swingAnimDelay--;
            }
            if (obj->animId == CHARACTER_ANIM_SLAP_FOLLOW_THROUGH || obj->animId == CHARACTER_ANIM_CHARGE_FOLLOW_THROUGH) {
                if (obj->nextAnimId != CHARACTER_ANIM_SLAP_RECOVER && obj->nextAnimId != CHARACTER_ANIM_CHARGE_RECOVER && obj->frame > 0) {
                    if (obj->animId == CHARACTER_ANIM_CHARGE_FOLLOW_THROUGH) {
                        AnimateCharacter(idx, CHARACTER_ANIM_CHARGE_RECOVER, 0, 2, 1, 0, hand, -1);
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_SLAP_RECOVER, 0, 2, 1, 0, hand, -1);
                    }
                }
            }
            if (obj->animId == CHARACTER_ANIM_SLAP_RECOVER || obj->animId == CHARACTER_ANIM_CHARGE_RECOVER) {
                if (obj->nextAnimId != CHARACTER_ANIM_BATTER_STANCE && obj->frame > 0 && g_BatterAnimState.readyStanceActive == 0) {
                    AnimateCharacter(idx, CHARACTER_ANIM_BATTER_STANCE, 1, 2, 1, 0, hand, 0xA);
                }
            }
        }

// Reached early after the late bunt start, which skips the two bunt checks above.
tail:
        runnerForced = FALSE;
        for (i = 1; i < HUGE_ANIM_RUNNER_COUNT; i++) {
            if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD && g_Runners[i].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                runnerForced = TRUE;
            }
        }

        if (g_Batter.hitByPitch != 0) {
            if (g_BatterAnimState.reaction == BATTER_REACTION_NONE || g_BatterAnimState.reaction == 5) {
                AnimateCharacter(idx, CHARACTER_ANIM_HIT_BY_PITCH, 0, 1, 1, 0, hand, -1);
                g_BatterAnimState.reaction = BATTER_REACTION_HIT_BY_PITCH;
                playCharacterSound(g_Batter.charID, VOICE_DEAD_BALL);
            }
        } else {
            trigger = FALSE;
            if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_HIT) {
                trigger = TRUE;
            } else if (g_BallsStrikesOuts.GameControls_StrikeBallBitVector >= 0x20 && g_Batter.missSwingOrBunt == DID_SWING_TYPE_SWING &&
                       (obj->animId == CHARACTER_ANIM_SLAP_SWING || obj->animId == CHARACTER_ANIM_CHARGE_SWING) && obj->framesLeft == 1 && g_Batter.contactMadeInd == 0) {
                trigger = TRUE;
            }

            if (g_Pitcher.strikeOutOrWalk == AT_BAT_END_WALK) {
                if (runnerForced) {
                    if (g_Ball.framesSinceHit > 0) {
                        AnimateCharacter(idx, CHARACTER_ANIM_BATTER_FIDGET, 0, 1, 1, 0, hand, -1);
                    }
                } else if (g_Batter.buntStatus == BUNT_STATUS_LATE) {
                    AnimateCharacter(idx, CHARACTER_ANIM_WALKED, 0, 1, 1, 0, hand, 0);
                } else {
                    AnimateCharacter(idx, CHARACTER_ANIM_WALKED, 0, 1, 1, 0, hand, 0);
                }
            } else if (trigger && g_BatterAnimState.reaction == BATTER_REACTION_NONE) {
                if (g_Batter.buntStatus == BUNT_STATUS_LATE) {
                    AnimateCharacter(idx, CHARACTER_ANIM_STRUCK_OUT_LOOKING, 0, 1, 1, 0, hand, -1);
                    g_BatterAnimState.reaction = BATTER_REACTION_DONE;
                } else if (obj->animId == CHARACTER_ANIM_SLAP_SWING || obj->animId == CHARACTER_ANIM_CHARGE_SWING) {
                    if (runnerForced && g_BallsStrikesOuts.storedOuts < 2) {
                        AnimateCharacter(idx, CHARACTER_ANIM_STRUCK_OUT_SLAP, 0, 2, 1, 0, hand, -1);
                        QueueCharacterAnimation(idx, CHARACTER_ANIM_BATTER_FIDGET, 1, 1, 0, hand, -1);
                    } else if (obj->animId == CHARACTER_ANIM_CHARGE_SWING) {
                        AnimateCharacter(idx, CHARACTER_ANIM_STRUCK_OUT_CHARGE, 0, 2, 1, 0, hand, -1);
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_STRUCK_OUT_SLAP, 0, 2, 1, 0, hand, -1);
                    }
                    g_BatterAnimState.reaction = BATTER_REACTION_DONE;
                } else if ((u16)(obj->animId - CHARACTER_ANIM_BATTER_STANCE) <= 1 || (u16)(obj->animId - CHARACTER_ANIM_CHARGE_HOLD) <= 3 || obj->animId == CHARACTER_ANIM_READY_CANCEL) {
                    AnimateCharacter(idx, CHARACTER_ANIM_STRUCK_OUT_LOOKING, 0, 1, 1, 0, hand, -1);
                    g_BatterAnimState.reaction = BATTER_REACTION_DONE;
                } else if (obj->animId == CHARACTER_ANIM_SLAP_RECOVER || obj->animId == CHARACTER_ANIM_CHARGE_RECOVER) {
                    AnimateCharacter(idx, CHARACTER_ANIM_STRUCK_OUT_LOOKING, 0, 2, 1, 0, hand, -1);
                    g_BatterAnimState.reaction = BATTER_REACTION_DONE;
                }
            }
        }
    }

// Without the jumps, everything after each of them would have to be nested in an else.
done:
    obj->_273 = 1;
}

// .text:0x00063A38 size:0xC0 mapped:0x806A2ACC
void runnerAnimations(void) {
    int i;

    for (i = 0; i < HUGE_ANIM_RUNNER_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        RunnerAnimSlot* slot = &g_RunnerAnimSlots[i];

        slot->prevState = slot->state;
        if (g_d_GameSettings.minigamesEnabled && (s8)g_Minigame.runnerPlayerIndexU8[i] < 0) {
            continue;
        }
        if (runner->runnerStatus == RUNNER_STATUS_NONE) {
            slot->state = RUNNER_ANIM_STATE_NONE;
        } else {
            slot->state = RUNNER_ANIM_STATE_ON_BASE;
            slot->speed = runner->groundVelocity[0];
            slot->direction = runner->runningDirectionCode;
            runnerAnimation_detailed(i);
            runnerAnimation_general(i);
        }
    }
}

// .text:0x00063874 size:0x1C4 mapped:0x806A2908
void runnerAnimation_detailed(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    RunnerAnimSlot* slot = &g_RunnerAnimSlots[runnerIdx];

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT && g_Minigame.ccs.runnerChompHitState[runnerIdx] == 1) {
        slot->state = RUNNER_ANIM_STATE_HIT_BY_CHOMP;
        return;
    }
    if (runner->batterStayInBattersBoxReason != BATTER_STAY_REASON_NONE) {
        slot->state = RUNNER_ANIM_STATE_IN_BATTERS_BOX;
    } else if (runner->actionCode != RUNNER_ACTION_NONE) {
        slot->state = RUNNER_ANIM_STATE_SLIDE_OR_BODY_CHECK;
    } else if (runner->overrun1BStage >= OVERRUN_STAGE_SLOWDOWN) {
        if (runner->overrun1BStage == OVERRUN_STAGE_SLOWDOWN) {
            slot->state = RUNNER_ANIM_STATE_OVERRUN_FIRST_SLOWING;
        } else {
            slot->state = RUNNER_ANIM_STATE_OVERRUN_FIRST_RETURNING;
        }
    } else if (runner->overrunBaseStage >= OVERRUN_STAGE_SLOWDOWN) {
        if (runner->overrunBaseStage == OVERRUN_STAGE_SLOWDOWN) {
            slot->state = RUNNER_ANIM_STATE_OVERRUN_BASE_SLOWING;
        } else {
            slot->state = RUNNER_ANIM_STATE_OVERRUN_BASE_RETURNING;
        }
    } else if (runner->runningToDugoutInd == 1) {
        slot->state = RUNNER_ANIM_STATE_RUN_TO_DUGOUT;
    } else if (runner->runningToDugoutInd != 0) {
        slot->state = RUNNER_ANIM_STATE_ENTER_DUGOUT;
    } else if (runner->leadOffStatus == LEADOFF_STATUS_LEADING_OFF) {
        slot->state = RUNNER_ANIM_STATE_LEADING_OFF;
    } else if (runner->leadOffStatus == LEADOFF_STATUS_AT_FULL_LEAD) {
        slot->state = RUNNER_ANIM_STATE_AT_FULL_LEAD;
    } else if (runner->turnaroundCode != TURNAROUND_CODE_NONE) {
        slot->state = RUNNER_ANIM_STATE_SKID;
    } else if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS || runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
        if (runner->turningAroundInd != 0 && runner->framesSinceLastDirectionChange < FRAMES(runnerAnimFrames[runner->charID][0])) {
            slot->state = RUNNER_ANIM_STATE_TURN_AROUND;
        } else {
            slot->state = RUNNER_ANIM_STATE_RUNNING;
        }
    } else if (runner->baseStandingOn >= 0) {
        slot->state = RUNNER_ANIM_STATE_ON_BASE;
    } else {
        slot->state = RUNNER_ANIM_STATE_OFF_BASE;
    }
}

// .text:0x000631AC size:0x6C8 mapped:0x806A2240
void runnerAnimation_general(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    RunnerAnimSlot* slot = &g_RunnerAnimSlots[runnerIdx];
    int idx = runnerIdx + ACTOR_SLOT_BATTER;
    AnimObject* obj = ANIM_OBJ(idx);
    s16 animId;
    BOOL flag;
    u8 cls;

    if (g_d_GameSettings.minigamesEnabled) {
        idx = g_Minigame.playerSlots.runnerPlayerIndex[runnerIdx];
        obj = ANIM_OBJ(idx);
    }
    if (obj != NULL) {
        animId = obj->animId;
    }

    switch (slot->state) {
        case RUNNER_ANIM_STATE_NONE:
            return;
        case RUNNER_ANIM_STATE_RUNNING:
            flag = FALSE;
            cls = characterStaticIndexes[runner->charID].requirementRow;
            if (cls == 0xE || cls == 0x14 || cls == 0x1A || cls == 0x1E) {
                flag = TRUE;
            }
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_FORWARDS && runner->framesToNextBase < 10 &&
                g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT && flag) {
                AnimateCharacter(idx, CHARACTER_ANIM_REACH_BASE, 0, 1, 0, FRAMES(runnerAnimFrames[runner->charID][2]) - 10, 0, -1);
            } else if (animId == CHARACTER_ANIM_TURN_AROUND) {
                AnimateCharacter(idx, CHARACTER_ANIM_BASERUN, 1, 2, 0, 0, 0, -1);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_BASERUN, 1, 1, 0, 0, 0, -1);
            }
            break;
        case RUNNER_ANIM_STATE_ON_BASE:
            if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
                AnimateCharacter(idx, CHARACTER_ANIM_OFF_BASE, 1, 1, 1, 0, 0, -1);
            } else if (characterStaticIndexes[runner->charID].requirementRow == 0xC) {
                AnimateCharacter(idx, CHARACTER_ANIM_OFF_BASE, 1, 1, 1, 0, 0, -1);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_ON_BASE, 1, 1, 1, 0, 0, -1);
            }
            break;
        case RUNNER_ANIM_STATE_OFF_BASE:
            AnimateCharacter(idx, CHARACTER_ANIM_OFF_BASE, 1, 1, 1, 0, 0, -1);
            break;
        case RUNNER_ANIM_STATE_SKID:
            if (runner->runningDirectionCode == RUNNER_MOVEMENT_BACKWARDS) {
                AnimateCharacter(idx, CHARACTER_ANIM_SKID, 0, 1, 0, 0x14, 1, -1);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_SKID, 0, 1, 0, 0x14, 0, -1);
            }
            break;
        case RUNNER_ANIM_STATE_TURN_AROUND:
            if (runner->runnerDirectionCode_stored == RUNNER_MOVEMENT_BACKWARDS) {
                AnimateCharacter(idx, CHARACTER_ANIM_TURN_AROUND, 0, 1, 0, 0, 1, 0);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_TURN_AROUND, 0, 1, 0, 0, 0, 0);
            }
            break;
        case RUNNER_ANIM_STATE_SLIDE_OR_BODY_CHECK:
            if (runner->actionStage == RUNNER_ACTION_STAGE_MOVING) {
                if (runner->actionFrames_countUp == 1) {
                    if (runner->actionCode == RUNNER_ACTION_BODY_CHECK_WON) {
                        AnimateCharacter(idx, CHARACTER_ANIM_BODY_CHECK, 0, 1, 1, FRAMES(runnerCharConsts.byChar[runner->charID].slideAnimFrames) - runner->actionFrames_countDown, 1, -1);
                    } else if (runner->actionCode == RUNNER_ACTION_BODY_CHECK_FAILED) {
                        AnimateCharacter(idx, CHARACTER_ANIM_BODY_CHECK, 0, 1, 1, FRAMES(runnerCharConsts.byChar[runner->charID].slideAnimFrames) - runner->actionFrames_countDown, 1, -1);
                    } else if (runner->actionInForwardDirectionInd != 0 && runner->nextBase != 0) {
                        AnimateCharacter(idx, CHARACTER_ANIM_SLIDE, 0, 1, 1, FRAMES(runnerCharConsts.byChar[runner->charID].slideAnimFrames) - runner->actionFrames_countDown, 1, -1);
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_SLIDE_HOME_OR_BACK, 0, 1, 1, FRAMES(runnerCharConsts.byChar[runner->charID].backOrHomeSlideAnimFrames) - runner->actionFrames_countDown, 0, -1);
                    }
#if VERSION >= VERSION_JP // the demos play the slide's sound in replays and scenes too
                    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                        playSoundEffect(SFX_RUNNER_SLIDE);
                    }
#else
                    playSoundEffect(SFX_RUNNER_SLIDE);
#endif
                }
            } else if (runner->actionStage == RUNNER_ACTION_STAGE_RECOVERING) {
                if (runner->actionFrames_countDown == 1) {
                    AnimateCharacter(idx, CHARACTER_ANIM_ON_BASE, 1, 1, DEMO_VALUE(0, 1), 0, 0, 0);
                }
            }
            break;
        case RUNNER_ANIM_STATE_OVERRUN_FIRST_SLOWING:
            AnimateCharacter(idx, CHARACTER_ANIM_BASERUN, 1, 1, 0, 0, 0, -1);
            break;
        case RUNNER_ANIM_STATE_OVERRUN_FIRST_RETURNING:
            AnimateCharacter(idx, CHARACTER_ANIM_RETURN_AFTER_OVERRUN, 1, 1, 0, 0, 0, -1);
            break;
        case RUNNER_ANIM_STATE_OVERRUN_BASE_SLOWING:
            AnimateCharacter(idx, CHARACTER_ANIM_SKID, 1, 1, 0, 0, 0, -1);
            break;
        case RUNNER_ANIM_STATE_OVERRUN_BASE_RETURNING:
            AnimateCharacter(idx, CHARACTER_ANIM_RETURN_AFTER_OVERRUN, 1, 1, 0, 0, 0, -1);
            break;
        case RUNNER_ANIM_STATE_RUN_TO_DUGOUT:
            AnimateCharacter(idx, CHARACTER_ANIM_BASERUN, 1, 1, 0, 0, 0, -1);
            break;
        case RUNNER_ANIM_STATE_ENTER_DUGOUT:
            if (runner->slideHomeFrames_CountDown == 0 && runner->velocity.x != 0.0f) {
                AnimateCharacter(idx, CHARACTER_ANIM_BASERUN, 1, 1, 0, 0, 0, -1);
            }
            break;
        case RUNNER_ANIM_STATE_LEADING_OFF:
            AnimateCharacter(idx, CHARACTER_ANIM_LEAD_OFF, 0, 1, 0, FRAMES(runnerAnimFrames[runner->charID][1]) - runner->leadOffTotalFrameCountDown, 0, -1);
            break;
        case RUNNER_ANIM_STATE_AT_FULL_LEAD:
            AnimateCharacter(idx, CHARACTER_ANIM_OFF_BASE, 1, 1, 1, 0, 0, 0);
            break;
        case RUNNER_ANIM_STATE_HIT_BY_CHOMP:
            if (animId != CHARACTER_ANIM_KNOCKED_DOWN) {
                playCharacterSound(runner->charID, VOICE_DEAD_BALL);
            }
            AnimateCharacter(idx, CHARACTER_ANIM_KNOCKED_DOWN, 0, 1, 1, 0, 0, 0x14);
            break;
    }
}

// .text:0x00062E70 size:0x33C mapped:0x806A1F04
void fielderAnimations(void) {
    int i;
    int j;
    InMemFielder* fielder;
    AnimSlot* slot;

    g_ThrowAnimState[0].fielder = g_Ball.fielderWBallIndex;
    if (g_ThrowAnimState[0].fielder >= 0 && g_Fielders[g_ThrowAnimState[0].fielder].isJump != 0) {
        g_ThrowAnimState[0].fielder = -1;
    }

    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_NONE) {
        setThrowAnimationType();
        handleRunnerActionsAndTagging();
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        fielder = &g_Fielders[i];
        slot = &g_FielderAnimSlots[i];
        slot->throwingHandedness = fielder->throwingHandedness;

        if (g_d_GameSettings.minigamesEnabled) {
            j = findMinigameFielderSlot(i);
            if (j >= MINIGAME_PLAYER_COUNT) {
                continue;
            }
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL &&
            (s8)fielder->minigamePlayerSlot == (s8)g_Minigame.minigamePlayerSelectedOrder && g_Minigame.wallBallRotatePitchersInd == 0) {
            continue;
        }

        if (i == FIELDING_POSITION_PITCHER) {
            if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
                continue;
            }
            if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_FieldingLogic.pitcher_inPitchingState != 0) {
                continue;
            }
            if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED || g_GameLogic.gameStatus == GAME_STATUS_STAR_CHANCE_VS) {
                continue;
            }
        }
        if (i == FIELDING_POSITION_CATCHER) {
            if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT ||
                g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
                catcherIdleAnimation();
                continue;
            }
        }

        slot->speed = fielder->currentVelocity;
        slot->underFlyBall = 0;
        latchCatchAnimation(i);
        shiftFielderAnimCounter(i);
        updateFielderAnimHints(i);
        fielderAnimations_setAnimation(i);
    }
}

// .text:0x00062E28 size:0x48 mapped:0x806A1EBC
void catcherIdleAnimation(void) {
    AnimateCharacter(FIELDING_POSITION_CATCHER, CHARACTER_ANIM_CATCHER_STANCE, 1, 1, 1, 0, g_Fielders[FIELDING_POSITION_CATCHER].throwingHandedness, 0);
}

// .text:0x00062E04 size:0x24 mapped:0x806A1E98
void shiftFielderAnimCounter(int fielderIdx) {
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];

    slot->_3A = slot->_38;
    slot->_38 = 0;
}

// .text:0x00062D44 size:0xC0 mapped:0x806A1DD8
void updateFielderAnimHints(int fielderIdx) {
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];

    slot->stanceHint = FIELDER_ANIM_HINT_NONE;
    if (fielder->stanceCode == STANCE_CODE_READY) {
        slot->stanceHint = FIELDER_ANIM_HINT_READY;
    } else if (fielder->stanceCode == STANCE_CODE_HOLDING_BALL) {
        slot->stanceHint = FIELDER_ANIM_HINT_HOLDING_BALL;
    }

    if (fielder->closingInOnCatchingFlyBall != 0 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR &&
        fielder->distToWhereFlyBallWillBeAtHalfFielderHeight < fielder->hitbox[0] &&
        g_Ball.framesUntilBallHitsGround < FLY_BALL_LANDING_FRAMES && g_Ball.maxYOfHit > 5.0f && g_FieldingLogic.fielderAtLandingSpotInd != 0) {
        slot->underFlyBall = 1;
    }
}

// .text:0x00062CA8 size:0x9C mapped:0x806A1D3C
void latchCatchAnimation(int fielderIdx) {
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    AnimObject* obj = ANIM_OBJ(fielderIdx);

    if (slot->pendingCatchAnimation == CATCH_ANIMATION_NONE) {
        slot->pendingCatchAnimation = fielder->catchAnimation;
        slot->countdown = fielder->catchAnimationFramesCountDown;
        if (fielder->catchAnimation == CATCH_ANIMATION_STANDARD || fielder->catchAnimation == CATCH_ANIMATION_THROWN_BALL) {
            slot->catchVerticalZone = fielder->catchVerticalZone;
        }
        if (slot->pendingCatchAnimation != CATCH_ANIMATION_NONE) {
            slot->lastCatchAnimation = slot->pendingCatchAnimation;
        }
    }
    if (obj != NULL && obj->animId == CHARACTER_ANIM_KNOCKED_DOWN) {
        slot->pendingCatchAnimation = 0;
        slot->catchAnimPlaying = 0;
    }
}

// .text:0x00062B50 size:0x158 mapped:0x806A1BE4
void setThrowAnimationType(void) {
    int target;
    s16 holder = g_Ball.fielderWBallIndex;

    if (holder < 0) {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_NONE;
        return;
    }
    target = (s16)g_FieldingLogic.locationThrownTo;
    if (target < 0) {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_NONE;
        return;
    }
    if (g_ThrowAnimState[0].type != ANIM_THROW_TYPE_NONE) {
        return;
    }

    g_FieldingLogic.throwWindupAnimationDoneInd = 0;
    VEC_COPY(&g_ThrowAnimState[0].pos, &g_Ball.throwDestination);

    if (g_FieldingLogic.liveBallReason == PICKOFF_STEAL_CODE_PICKOFF && holder == FIELDING_POSITION_PITCHER &&
        !(target != COVER_LOCATION_FIRST && target != COVER_LOCATION_SECOND && target != COVER_LOCATION_THIRD) && g_Pitcher.pickOffLoc != PICKOFF_TARGET_NO_THROW && g_Pitcher.pickOffLoc != PICKOFF_TARGET_NONE) {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_WILD;
        return;
    }

    if (g_FieldingLogic.throwSpeedType == THROW_SPEED_TYPE_LOB) {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_SHORT;
    } else if (g_FieldingLogic.throwSpeedType == THROW_SPEED_TYPE_FIXED_MID) {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_FIXED_MID_SPEED;
    } else if (g_FieldingLogic.throwSpeedType == THROW_SPEED_TYPE_NO_CHANGE) {
        if (holder == FIELDING_POSITION_SECOND_BASE) {
            g_ThrowAnimState[0].type = ANIM_THROW_TYPE_NO_CHANGE_SECOND;
        } else {
            g_ThrowAnimState[0].type = ANIM_THROW_TYPE_NO_CHANGE;
        }
    } else if (g_FieldingLogic.birdoFarThrowInd_forAnimation != 0) {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_FAR;
    } else {
        g_ThrowAnimState[0].type = ANIM_THROW_TYPE_NORMAL;
    }
}

// .text:0x00062904 size:0x24C mapped:0x806A1998
void handleRunnerActionsAndTagging(void) {
    int i;
    s16 fielderIdx;
    int state;
    AnimSlot* slot;
    InMemFielder* fielder;
    s16 diff;
    s16 angle;

    if (g_d_GameSettings.minigamesEnabled) {
        return;
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (g_Fielders[i].bodyCheckResult != BODY_CHECK_RESULT_NONE) {
            if (g_Fielders[i].bodyCheckResult != BODY_CHECK_RESULT_NONE) {
                if (g_FielderAnimSlots[i].state != FIELDER_ANIM_STATE_BODY_CHECK && g_FielderAnimSlots[i].state != FIELDER_ANIM_STATE_BODY_CHECK_KNOCKED_BACK) {
                    g_FielderAnimSlots[i].state = FIELDER_ANIM_STATE_BODY_CHECK;
                }
            }
            break;
        }
    }

    fielderIdx = g_Ball.fielderWBallIndex;
    if (fielderIdx < 0 || g_FieldingLogic.fielderTagType == FIELDER_TAG_NONE) {
        return;
    }

    fielder = &g_Fielders[fielderIdx];
    slot = &g_FielderAnimSlots[fielderIdx];
    if (g_FieldingLogic.tagOutFirstFrameInd != 0) {
        fielder->framesInTagAnim = 0;
    }
    g_ThrowAnimState[0].isTagOutFrame = g_FieldingLogic.tagOutFirstFrameInd;

    if (g_FieldingLogic.fielderTagType == FIELDER_TAG_BASE_ON_SLIDE) {
        state = FIELDER_ANIM_STATE_TAG_BASE_FRONT;
        if (g_FieldingLogic.runnerBeingTargettedForOut >= 0) {
            angle = (s16)ANGLE_FROM_COORDINATES(g_FieldingLogic.tagDirection.x - fielder->pos.x,
                                                  g_FieldingLogic.tagDirection.z - fielder->pos.z);
            diff = ANGLE_DIFFERENCE(angle, (s16)SHORT_ANGLE(fielder->desiredMovementDirection));
            if (diff < -0x280) {
                state = FIELDER_ANIM_STATE_TAG_BASE_SIDE_NEG;
            } else if (diff > 0x280) {
                state = FIELDER_ANIM_STATE_TAG_BASE_SIDE_POS;
            }
        }
        slot->state = state;
    } else if (g_FieldingLogic.fielderTagType == FIELDER_TAG_RUNNING) {
        slot->state = FIELDER_ANIM_STATE_TAG_RUNNING;
    } else if (g_FieldingLogic.fielderTagType == FIELDER_TAG_STANDING) {
        state = FIELDER_ANIM_STATE_TAG_STANDING;
        if (g_FieldingLogic.runnerBeingTargettedForOut >= 0) {
            InMemRunnerType* runner = &g_Runners[g_FieldingLogic.runnerBeingTargettedForOut];
            angle = (s16)ANGLE_FROM_COORDINATES(runner->position.x - fielder->pos.x, runner->position.z - fielder->pos.z);
            diff = ANGLE_DIFFERENCE(angle, (s16)SHORT_ANGLE(fielder->desiredMovementDirection));
            if (diff < -0x1C0) {
                state = FIELDER_ANIM_STATE_TAG_STANDING_SIDE_NEG;
            } else if (diff > 0x1C0) {
                state = FIELDER_ANIM_STATE_TAG_STANDING_SIDE_POS;
            }
        }
        slot->state = state;
    }
}

// .text:0x00061B64 size:0xDA0 mapped:0x806A0BF8
void fielderAnimations_setAnimation(int fielderIdx) {
    int idx = fielderIdx;
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    AnimThrowState* throwState = &g_ThrowAnimState[0];
    AnimObject* obj;
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    s16 animId;
    int anim;

    if (g_d_GameSettings.minigamesEnabled) {
        if (idx == FIELDING_POSITION_PITCHER) {
            idx = MINIGAME_SELECTED_SLOT();
        } else {
            idx = g_Minigame.playerSlots.characterIndex[fielder->minigamePlayerSlot];
        }
    }

    obj = ANIM_OBJ(idx);
    if (obj == NULL) {
        return;
    }

    animId = obj->animId;
#if VERSION >= VERSION_JP // the demos don't check that the fielder still has the ball
    if (g_ThrowAnimState[0].fielder == fielderIdx && g_Ball.fielderWBallIndex == fielderIdx) {
#else
    if (g_ThrowAnimState[0].fielder == fielderIdx) {
#endif
        obj->isHoldingBall = 1;
    }

    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_WALLBALL) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC) {
            u8 state = g_Minigame.pP_hitState[fielder->minigamePlayerSlot];
            if (state == 1) {
                if (animId != CHARACTER_ANIM_KNOCKED_DOWN) {
                    playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
                }
                AnimateCharacter(idx, CHARACTER_ANIM_KNOCKED_DOWN, 1, 1, 0, 0, 0, -1);
#if VERSION >= VERSION_JP // the demos don't end a throw animation when the fielder is hit, knocked out or on fire
                slot->throwState = THROW_ANIM_STATE_NONE;
#endif
                goto done;
            }
            if (state == 2) {
                AnimateCharacter(idx, CHARACTER_ANIM_FIELD_STANCE, 1, 1, 0, 0, 0, -1);
                goto done;
            }
            if (minigameFielderAnimCheck(fielderIdx)) {
                goto done;
            }
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH && g_Minigame.starDashStunType[fielder->minigamePlayerSlot] == 2) {
            if (animId != CHARACTER_ANIM_KNOCKED_DOWN && animId != CHARACTER_ANIM_GET_UP) {
                playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
                AnimateCharacter(idx, CHARACTER_ANIM_KNOCKED_DOWN, 0, 1, 0, 0, 0, -1);
                QueueCharacterAnimation(idx, CHARACTER_ANIM_GET_UP, 0, 0, 0, 0, 0);
            }
            goto done;
        }
        if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            if (fielder->knockoutStatus == KNOCKOUT_STATUS_SLIDING) {
                if (fielder->knockOutCountUp == 1) {
                    setFielderRootMotion(fielderIdx, 0);
                    if (animId != CHARACTER_ANIM_KNOCKED_DOWN) {
                        playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
                    }
                    AnimateCharacter(idx, CHARACTER_ANIM_KNOCKED_DOWN, 0, 1, 0, 0, slot->throwingHandedness, -1);
                }
            } else {
                if (fielder->knockOutCountUp == 1) {
                    AnimateCharacter(idx, CHARACTER_ANIM_GET_UP, 0, 1, 1, 0, slot->throwingHandedness, 0);
                    setFielderRootMotion(fielderIdx, 1);
                }
                if (fielder->knockOutCountDown == 1) {
                    AnimateCharacter(idx, CHARACTER_ANIM_FIELD_STANCE, 1, 1, 0, 0, slot->throwingHandedness, -1);
                    setFielderRootMotion(fielderIdx, 0);
                }
            }
#if VERSION >= VERSION_JP // the demos don't end the throw animation here
            slot->throwState = THROW_ANIM_STATE_NONE;
#endif
            goto done;
        }
        if (animationsForFielding(fielderIdx)) {
            if (!fielderThrowingAnimations(fielderIdx)) {
                fielderBodyCheckAnimation(fielderIdx);
            }
            goto done;
        }
        if (fielder->onFire != 0) {
#if VERSION >= VERSION_JP // the demos don't reset the root motion when a fielder catches fire
            if (fielder->onFireCountUp == 0) {
                setFielderRootMotion(fielderIdx, 0);
            }
#endif
            AnimateCharacter(idx, CHARACTER_ANIM_ON_FIRE, 1, 1, 0, 0, slot->throwingHandedness, 0);
            if (animId != CHARACTER_ANIM_ON_FIRE) {
                playCharacterSound(fielder->CharID, VOICE_FIRE_BALL);
            }
#if VERSION >= VERSION_JP // the demos don't end the throw animation here
            slot->throwState = THROW_ANIM_STATE_NONE;
#endif
            goto done;
        }
        if (throwState->fielder == fielderIdx) {
            if (fielderThrowingAnimations(fielderIdx) || fielderBodyCheckAnimation(fielderIdx)) {
                goto done;
            }
            if (fielder->clamberStatus >= CLAMBER_STATUS_LET_GO) {
                AnimateCharacter(idx, CHARACTER_ANIM_CLAMBER, 0, 1, 0, 0, slot->throwingHandedness, -1);
            } else if (slot->speed > 0.02f) {
                if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING && fielder->fielderVeloAdjustmentCode == FIELDER_VELO_ADJUST_RUN_OFF_FIELD) {
                    AnimateCharacter(idx, CHARACTER_ANIM_MOVE_SLOWLY, 1, 1, 0, 0, slot->throwingHandedness, -1);
                } else if (g_Ball.fielderWBallIndex == fielderIdx && fielder->distanceToMound < 30.0f) {
                    if (animId == CHARACTER_ANIM_RUN) {
                        AnimateCharacter(idx, CHARACTER_ANIM_RUN_WITH_BALL, 1, 2, 0, 0, slot->throwingHandedness, -1);
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_RUN_WITH_BALL, 1, 1, 0, 0, slot->throwingHandedness, -1);
                    }
                } else if (slot->speed > 0.1f) {
                    if (animId == CHARACTER_ANIM_RUN_WITH_BALL) {
                        AnimateCharacter(idx, CHARACTER_ANIM_RUN, 1, 2, 0, 0, slot->throwingHandedness, -1);
                    } else {
                        AnimateCharacter(idx, CHARACTER_ANIM_RUN, 1, 1, 0, 0, slot->throwingHandedness, -1);
                    }
                } else {
                    AnimateCharacter(idx, CHARACTER_ANIM_MOVE_SLOWLY, 1, 1, 0, 0, slot->throwingHandedness, -1);
                }
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_STAND_WITH_BALL, 1, 1, 1, 0, slot->throwingHandedness, -1);
            }
            goto done;
        }
        slot->tagAnimPlaying = 0;
        if (fielderThrowWindupDone(fielderIdx)) {
            goto done;
        }
    }

    if (fielder->bodyCheckResult != BODY_CHECK_RESULT_NONE && fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
        if (g_FieldingLogic.bodyCheckStageCountdown <= 1) {
            // BUG: takes a fielder index, but gets the mapped actor slot. They differ in minigames. The calls below repeat it.
            setFielderRootMotion(idx, 0);
#if VERSION >= VERSION_JP // the demos keep the tag animation's state after a body check
            slot->tagAnimPlaying = 0;
            slot->state = FIELDER_ANIM_STATE_NONE;
#endif
        }
    } else if (fielder->isJump != 0) {
        AnimateCharacter(idx, CHARACTER_ANIM_JUMP, 0, 1, 0, 0, slot->throwingHandedness, -1);
    } else if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE) {
        if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_HITTING_WALL) {
            AnimateCharacter(idx, CHARACTER_ANIM_JUMP, 0, 1, 0, 0, slot->throwingHandedness, -1);
        } else if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_AT_WALL) {
            AnimateCharacter(idx, CHARACTER_ANIM_WALL_DROP, 0, 1, 1, 0, slot->throwingHandedness, -1);
            obj->holdFrame = 1;
        } else if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_SLIDING_DOWN) {
            if (fielder->wallSplatStageCountDown == 1) {
                setFielderRootMotion(idx, 1);
            }
        } else if (fielder->wallSplatStatus == WALL_SPLAT_STATUS_ON_GROUND) {
            obj->holdFrame = 0;
            if (fielder->wallSplatStageCountDown == 1) {
                AnimateCharacter(idx, CHARACTER_ANIM_FIELD_STANCE, 1, 1, 0, 0, slot->throwingHandedness, -1);
                setFielderRootMotion(idx, 0);
            }
        }
    } else if (fielder->clamberStatus != CLAMBER_STATUS_NONE) {
        if (fielder->clamberStatus == CLAMBER_STATUS_CLIMBING) {
            AnimateCharacter(idx, CHARACTER_ANIM_JUMP, 0, 1, 0, 0, slot->throwingHandedness, -1);
        } else if (fielder->clamberStatus == CLAMBER_STATUS_ON_WALL) {
            if (fielder->clamberMoveDirection != CLAMBER_MOVE_DIRECTION_NONE) {
                int wjAnim = CHARACTER_ANIM_WALL_ACTION_A;

                if (fielder->clamberMoveDirection == CLAMBER_MOVE_DIRECTION_RIGHT) {
                    wjAnim = CHARACTER_ANIM_WALL_ACTION_B;
                } else if (fielder->clamberMoveDirection == CLAMBER_MOVE_DIRECTION_LEFT) {
                    wjAnim = CHARACTER_ANIM_WALL_ACTION_C;
                }
                if ((u16)(animId - CHARACTER_ANIM_WALL_ACTION_A) <= 1 || animId == CHARACTER_ANIM_WALL_ACTION_C) {
                    AnimateCharacter(idx, wjAnim, 1, 2, 1, 0, slot->throwingHandedness, -1);
                } else {
                    AnimateCharacter(idx, wjAnim, 1, 1, 1, 0, slot->throwingHandedness, -1);
                }
            } else if (animId == CHARACTER_ANIM_WALL_ACTION_A) {
                AnimateCharacter(idx, CHARACTER_ANIM_WALL_DROP, 1, 2, 1, 0, slot->throwingHandedness, -1);
            } else {
                AnimateCharacter(idx, CHARACTER_ANIM_WALL_DROP, 1, 1, 1, 0, slot->throwingHandedness, 0);
            }
        } else if (fielder->clamberStatus >= CLAMBER_STATUS_LET_GO) {
            AnimateCharacter(idx, CHARACTER_ANIM_CLAMBER, 0, 1, 0, 0, slot->throwingHandedness, -1);
        }
    } else if (slot->speed > 0.01f) {
        if (fielder->closingInOnCatchingFlyBall != 0) {
            s16 cur = SHORT_ANGLE(fielder->desiredMovementDirection);
            s16 diff = ANGLE_DIFFERENCE(cur, ANGLE_FROM_COORDINATES(fielder->velocityX, fielder->velocityZ));
            if (fielder->closingInOnCatchingFlyBall == 1) {
                anim = CHARACTER_ANIM_TRACK_FLY_BALL_FORWARD;
                if (diff < -0x600 || diff > 0x600) {
                    anim = CHARACTER_ANIM_TRACK_FLY_BALL_BACK;
                } else if (diff > 0x200) {
                    if (slot->throwingHandedness == 0) {
                        anim = CHARACTER_ANIM_TRACK_FLY_BALL_SIDE_A;
                    } else {
                        anim = CHARACTER_ANIM_TRACK_FLY_BALL_SIDE_B;
                    }
                } else if (diff < -0x200) {
                    if (slot->throwingHandedness == 0) {
                        anim = CHARACTER_ANIM_TRACK_FLY_BALL_SIDE_B;
                    } else {
                        anim = CHARACTER_ANIM_TRACK_FLY_BALL_SIDE_A;
                    }
                }
            }
            AnimateCharacter(idx, anim, 1, 1, 0, 0, slot->throwingHandedness, -1);
        } else if (fielder->wallActionAbility == WALL_ACTION_ABILITY_SPLAT && animId == CHARACTER_ANIM_WALL_DROP) {
            AnimateCharacter(idx, CHARACTER_ANIM_STAND, 1, 2, 1, 0, slot->throwingHandedness, -1);
            fielder->keepAnimOrientationInd = 1;
        } else if (slot->speed > 0.1f) {
            AnimateCharacter(idx, CHARACTER_ANIM_RUN, 1, 1, 0, 0, slot->throwingHandedness, -1);
        } else {
            AnimateCharacter(idx, CHARACTER_ANIM_MOVE_SLOWLY, 1, 1, 0, 0, slot->throwingHandedness, -1);
        }
    } else {
#if VERSION >= VERSION_JP // in the demos, Wall Ball's pitchers can switch to a fielder's stance
        int blendFrames;

        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && animId >= CHARACTER_ANIM_PITCHER_STANCE && animId < CHARACTER_ANIM_BATTER_STANCE) {
            return;
        }
#endif
        anim = CHARACTER_ANIM_STAND;
        if (slot->stanceHint == FIELDER_ANIM_HINT_READY) {
            anim = CHARACTER_ANIM_FIELD_STANCE;
        }
        if (animId == CHARACTER_ANIM_KNOCKED_DOWN || animId == CHARACTER_ANIM_GET_UP) {
            if (animId == CHARACTER_ANIM_GET_UP) {
                AnimateCharacter(idx, CHARACTER_ANIM_FIELD_STANCE, 1, 2, 1, 0, slot->throwingHandedness, -1);
            }
        } else if (slot->underFlyBall != 0) {
            AnimateCharacter(idx, CHARACTER_ANIM_WAIT_UNDER_FLY_BALL, 1, 1, 0, 0, slot->throwingHandedness, -1);
        } else if (fielder->wallActionAbility == WALL_ACTION_ABILITY_SPLAT && animId == CHARACTER_ANIM_WALL_DROP) {
            AnimateCharacter(idx, anim, 1, 2, 1, 0, slot->throwingHandedness, -1);
            fielder->keepAnimOrientationInd = 1;
        } else if (animId == 0xF) {
            AnimateCharacter(idx, anim, 1, 2, 1, 0, slot->throwingHandedness, -1);
        } else if (fielderIdx == FIELDING_POSITION_CATCHER && g_Ball.framesSinceHit < 0x78) {
            if (g_Ball.framesSinceHit >= 0x1E) {
                if (g_Ball.framesSinceHit == 0x1E) {
                    AnimateCharacter(idx, CHARACTER_ANIM_CATCHER_STAND_UP, 0, 1, 1, 0, slot->throwingHandedness, -1);
                }
            }
        } else if (animId == CHARACTER_ANIM_CATCHER_STAND_UP) {
            AnimateCharacter(idx, anim, 1, 2, 1, 0, slot->throwingHandedness, -1);
        } else {
#if VERSION >= VERSION_JP // the demos blend after a windup too
            blendFrames = -1;
            if (animId == CHARACTER_ANIM_WINDUP || animId == CHARACTER_ANIM_WINDUP_CURVE || animId == CHARACTER_ANIM_PITCH_HOLD || animId == CHARACTER_ANIM_PITCH_HOLD_CURVE) {
                blendFrames = 0;
            }
            AnimateCharacter(idx, anim, 1, 1, 1, 0, slot->throwingHandedness, blendFrames);
#else
            AnimateCharacter(idx, anim, 1, 1, 1, 0, slot->throwingHandedness, -1);
#endif
        }
    }

// The first matching case above chooses the animation and jumps here.
done:
    if (slot->rootMotionActive != 0) {
        obj->pos.x = slot->pos.x;
        obj->pos.z = slot->pos.z;
        slot->rootMotionActive = 1;
    } else {
        slot->rootMotionActive = 0;
    }
    if (fielder->wallActionAbility == WALL_ACTION_ABILITY_SPLAT && animId == CHARACTER_ANIM_WALL_DROP) {
        if (obj->framesLeft <= 1 || obj->startMode == 1) {
            setFielderRootMotion(idx, 0);
        }
    }
}

// .text:0x00061544 size:0x620 mapped:0x806A05D8
BOOL animationsForFielding(int fielderIdx) {
    int anim = -1;
    int idx = fielderIdx;
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    AnimObject* obj;
    int frames = 0;
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    u8 state;
    int cd;
    int lim;

    if (g_d_GameSettings.minigamesEnabled) {
        if (idx == FIELDING_POSITION_PITCHER) {
            idx = MINIGAME_SELECTED_SLOT();
        } else {
            idx = MINIGAME_SLOT_OF(idx);
        }
    }

    obj = ANIM_OBJ(idx);
    if (slot->throwState != THROW_ANIM_STATE_NONE) {
        return FALSE;
    }

    if (slot->catchAnimPlaying == 0) {
        if (fielder->onFire != 0) {
            return FALSE;
        }
        if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            return FALSE;
        }
        if (fielder->wallSplatStatus != WALL_SPLAT_STATUS_NONE) {
            return FALSE;
        }
        if (slot->pendingCatchAnimation != CATCH_ANIMATION_NONE) {
            slot->countdown--;
            state = slot->pendingCatchAnimation;
            if (state == CATCH_ANIMATION_STANDARD || state == CATCH_ANIMATION_THROWN_BALL) {
                cd = slot->countdown;
                lim = catchAnimContactFrames[0][VIDEO_RATE];
                if (cd <= lim) {
                    u8 side = fielder->catchCentreRightLeftOfBody;
                    if (side == 0) {
                        anim = catchAnimations[0][slot->catchVerticalZone];
                    } else if ((side == 1 && fielder->throwingHandedness == 0) ||
                               (side == 2 && fielder->throwingHandedness != 0)) {
                        anim = catchAnimations[1][slot->catchVerticalZone];
                    } else {
                        anim = catchAnimations[2][slot->catchVerticalZone];
                    }
                    frames = lim - cd;
                }
            } else if (state == CATCH_ANIMATION_RUNNING || state == CATCH_ANIMATION_THROW_TO_EMPTY_BASE) {
                int variant;
                if (fielder->actionAngleType == ACTION_ANGLE_TYPE_SIDE_NEG) {
                    if (slot->throwingHandedness != 0) {
                        variant = CHARACTER_ANIM_RUNNING_CATCH_SIDE_B;
                    } else {
                        variant = CHARACTER_ANIM_RUNNING_CATCH_SIDE_A;
                    }
                } else if (fielder->actionAngleType == ACTION_ANGLE_TYPE_SIDE_POS) {
                    if (slot->throwingHandedness != 0) {
                        variant = CHARACTER_ANIM_RUNNING_CATCH_SIDE_A;
                    } else {
                        variant = CHARACTER_ANIM_RUNNING_CATCH_SIDE_B;
                    }
                } else {
                    variant = CHARACTER_ANIM_RUNNING_CATCH;
                }
                AnimateCharacter(idx, variant, 1, 1, 0, 0, slot->throwingHandedness, -1);
                slot->catchAnimId = variant;
                slot->catchAnimPlaying = 1;
                return TRUE;
            } else if (state == CATCH_ANIMATION_DIVE) {
                cd = slot->countdown;
                lim = catchAnimContactFrames[1][VIDEO_RATE];
                if (cd <= lim) {
                    frames = lim - cd;
                    anim = CHARACTER_ANIM_SLIDING_CATCH;
                }
            } else if (state == CATCH_ANIMATION_WALL_JUMP) {
                AnimateCharacter(idx, CHARACTER_ANIM_JUMP, 0, 1, 0, WALL_JUMP_ANIM_LEAD_FRAMES(obj->charId) - fielder->wallJumpFramesTillTopOfWallContact,
                                 slot->throwingHandedness, -1);
                slot->catchAnimId = CHARACTER_ANIM_JUMP;
                slot->catchAnimPlaying = 1;
                return TRUE;
            } else if (state == CATCH_ANIMATION_CLAMBER) {
                cd = slot->countdown;
                anim = CHARACTER_ANIM_CLAMBER_CATCH;
                frames = clamberCatchAnimFrames[VIDEO_RATE] - cd;
            }

            if (anim >= 0 && frames >= 0) {
                AnimateCharacter(idx, anim, 0, 1, 0, frames, slot->throwingHandedness, -1);
                slot->catchAnimId = anim;
                slot->catchAnimPlaying = 1;
                slot->catchHoldFrames = catchAnimHoldFrames[VIDEO_RATE];
                return TRUE;
            }
        }
    } else {
        if (fielder->onFire == 0) {
            if (fielder->knockedBackByBallInd != 0) {
                obj->holdFrame = 1;
                if (g_d_GameSettings.minigamesEnabled) {
                    updateKnockbackDust(fielder->minigamePlayerSlot);
                } else {
                    updateKnockbackDust(fielderIdx);
                }
            }
            if (slot->catchHoldFrames != 0) {
                slot->catchHoldFrames--;
            }
            slot->countdown--;
            if (slot->catchAnimId == CHARACTER_ANIM_JUMP) {
                if (fielder->wallJumpFramesTillTopOfWallContact == 1) {
                    AnimateCharacter(idx, CHARACTER_ANIM_WALL_DROP, 0, 1, 0, 0, slot->throwingHandedness, 0);
                }
                if (fielder->wallJumpStatus != WALL_JUMP_STATUS_LANDED) {
                    return TRUE;
                }
            } else {
                if (slot->countdown == 1) {
                    u8 bobble = fielder->bobble;
                    if ((bobble != 1 || fielder->catchAnimation != CATCH_ANIMATION_STANDARD) && slot->pendingCatchAnimation != CATCH_ANIMATION_RUNNING && slot->pendingCatchAnimation != CATCH_ANIMATION_THROW_TO_EMPTY_BASE &&
                        obj->animId != CHARACTER_ANIM_CLAMBER_CATCH) {
                        if (bobble == BOBBLE_IN_AIR && slot->pendingCatchAnimation != CATCH_ANIMATION_DIVE) {
                            AnimateCharacter(idx, CHARACTER_ANIM_CATCH_BOBBLED, 0, 1, 1, 0, slot->throwingHandedness, 10);
                            setFielderRootMotion(fielderIdx, 1);
                        } else {
                            setFielderRootMotion(fielderIdx, 1);
                        }
                    }
                }
                if (obj->animId == CHARACTER_ANIM_SLIDING_CATCH) {
                    s16 t = g_Ball.timeSinceBallPickedUp;
                    if (t >= slidingCatchThrowWindow[0][VIDEO_RATE] && t <= slidingCatchThrowWindow[1][VIDEO_RATE] &&
                        !checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_MAGICAL_CATCH) &&
                        !checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_TONGUE_CATCH) &&
                        !checkFieldingStat(g_GameLogic.teamFielding, fielder->rosterLocation, FIELDING_ABILITY_SUCTION) &&
                        (g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME || g_FieldingLogic.humanSelectedPlaceToThrow >= COVER_LOCATION_HOME) &&
                        slot->rootMotionActive != 0) {
                        AnimateCharacter(idx, CHARACTER_ANIM_SLIDING_CATCH_THROW, 0, 1, 1, 0, slot->throwingHandedness, -1);
                        setFielderRootMotion(fielderIdx, 1);
                    }
                }
                if (slot->pendingCatchAnimation == CATCH_ANIMATION_RUNNING || slot->pendingCatchAnimation == CATCH_ANIMATION_THROW_TO_EMPTY_BASE) {
                    if (fielder->runningCatchCountDown == 0 && fielder->catchAnimation == CATCH_ANIMATION_NONE && fielder->hitKnockbackCountdown == 0) {
                        AnimateCharacter(idx, CHARACTER_ANIM_FIELD_STANCE, 0, 1, 1, 0, slot->throwingHandedness, -1);
                    } else {
                        return TRUE;
                    }
                } else if (obj->framesLeft > 1) {
                    goto playing;
                }
            }
        }
        slot->pendingCatchAnimation = 0;
        slot->catchAnimPlaying = 0;
        slot->_47 = 0;
        slot->catchAnimId = CHARACTER_ANIM_FIELD_STANCE;
        slot->catchHoldFrames = 0;
        setFielderRootMotion(fielderIdx, 0);
        return FALSE;
    // Returning TRUE at the jump instead changes the code.
    playing:
        return TRUE;
    }
    return FALSE;
}

#ifndef __MWERKS__
// BUG: another animation can replace the throw. Then the column is outside the row, and for some characters outside the table.
static u8 throwReleaseFrame(AnimObject* obj) {
    int offset = obj->charId * 5 + obj->animId - CHARACTER_ANIM_THROW;

    if (offset < 0) { // the end of FielderHitboxConsts, two bytes per number
        int at = sizeof(FielderHitboxConstsEntry) * (NUM_CHOOSABLE_CHARACTERS + 1) + offset;
        u16 value = ((u16*)FielderHitboxConsts)[at / 2];

        return at % 2 == 0 ? value >> 8 : value & 0xFF;
    }
    if (offset >= (int)sizeof(throwWindupReleaseFrames)) {
        return ((u8*)bodyCheckAnimFrames)[offset - sizeof(throwWindupReleaseFrames)];
    }
    return throwWindupReleaseFrames[offset];
}
#endif

// .text:0x00061228 size:0x31C mapped:0x806A02BC
BOOL fielderThrowingAnimations(int fielderIdx) {
    int idx = fielderIdx;
    AnimObject* obj;
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    AnimThrowState* throwState = g_ThrowAnimState;
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    g_FieldingLogic_s* fielding = &g_FieldingLogic;
    int anim = CHARACTER_ANIM_THROW;
    BOOL isWild = FALSE;
    s16 cur;

    if (g_d_GameSettings.minigamesEnabled) {
        if (idx == FIELDING_POSITION_PITCHER) {
            idx = MINIGAME_SELECTED_SLOT();
        } else {
            idx = MINIGAME_SLOT_OF(idx);
        }
    }

    obj = ANIM_OBJ(idx);
    if (obj == NULL) {
        return FALSE;
    }
    if (throwState->fielder != fielderIdx) {
        return FALSE;
    }

    if (slot->throwState != THROW_ANIM_STATE_NONE) {
        if (fielder->autoMovementFunctionIndex == AUTO_MOVEMENT_RUN_OFF_FIELD) {
            slot->throwState = THROW_ANIM_STATE_NONE;
            setFielderRootMotion(fielderIdx, 0);
            return FALSE;
        }
        if (obj->frame > 0 && obj->framesLeft <= 0) {
            slot->throwState = THROW_ANIM_STATE_NONE;
            setFielderRootMotion(fielderIdx, 0);
            return FALSE;
        }
#ifdef __MWERKS__
        if (obj->frame >= FRAMES(((u8 (*)[5])throwWindupReleaseFrames)[obj->charId][(u32)(obj->animId - CHARACTER_ANIM_THROW)])) {
#else
        if (obj->frame >= FRAMES(throwReleaseFrame(obj))) {
#endif
            fielding->throwWindupAnimationDoneInd = 1;
        }
        return TRUE;
    }

    if (fielder->throwWindUpFrames != 0) {
        return FALSE;
    }
    if (throwState->type != ANIM_THROW_TYPE_NONE) {
        switch (throwState->type) {
            case ANIM_THROW_TYPE_FAR:
                anim = CHARACTER_ANIM_THROW_FAR;
                break;
            case ANIM_THROW_TYPE_SHORT:
                anim = CHARACTER_ANIM_THROW_SHORT;
                break;
            case ANIM_THROW_TYPE_FIXED_MID_SPEED:
                anim = CHARACTER_ANIM_THROW;
                break;
            case ANIM_THROW_TYPE_NO_CHANGE_SECOND:
                anim = CHARACTER_ANIM_THROW;
                break;
            case ANIM_THROW_TYPE_NO_CHANGE:
                anim = CHARACTER_ANIM_THROW;
                break;
            case ANIM_THROW_TYPE_WILD:
                anim = CHARACTER_ANIM_THROW;
                isWild = TRUE;
                break;
        }

        if (isWild) {
            int adj;
            s16 diff;

            cur = (s16)SHORT_ANGLE(fielder->desiredMovementDirection);
            diff = ANGLE_DIFFERENCE(
                cur, (s16)ANGLE_FROM_COORDINATES(throwState->pos.x - fielder->pos.x, throwState->pos.z - fielder->pos.z));
            adj = -diff;
            if (diff < -0x600 || diff > 0x600) {
                if (diff < -0x600) {
                    adj = -0x800 - diff;
                } else {
                    adj = 0x800 - diff;
                }
            } else if (diff > 0x200) {
                adj = 0x400 - diff;
            } else if (diff < -0x200) {
                adj = -0x400 - diff;
            }
            fielder->desiredMovementDirection = shortAngleToRad_Capped(cur + adj);
        }

        AnimateCharacter(idx, anim, 0, 1, 1, 0, slot->throwingHandedness, -1);
        throwState->anim = anim;
        slot->throwState = THROW_ANIM_STATE_THROWING;
        if (isWild) {
            slot->throwState = THROW_ANIM_STATE_WILD_THROW;
        }
        slot->pendingCatchAnimation = 0;
        slot->catchAnimPlaying = 0;
        slot->_47 = 0;
        slot->catchAnimId = CHARACTER_ANIM_FIELD_STANCE;
        slot->catchHoldFrames = 0;
        setFielderRootMotion(fielderIdx, 1);
        return TRUE;
    }
    return FALSE;
}

// .text:0x00061148 size:0xE0 mapped:0x806A01DC
BOOL fielderThrowWindupDone(int fielderIdx) {
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    int idx = fielderIdx;
    AnimObject* obj;

    if (g_d_GameSettings.minigamesEnabled) {
        if (idx == FIELDING_POSITION_PITCHER) {
            idx = MINIGAME_SELECTED_SLOT();
        } else {
            idx = MINIGAME_SLOT_OF(idx);
        }
    }

    obj = ANIM_OBJ(idx);
    if (obj == NULL) {
        return FALSE;
    }
    if (slot->throwState != THROW_ANIM_STATE_NONE) {
        if (obj->framesLeft <= 0) {
            slot->throwState = THROW_ANIM_STATE_NONE;
            setFielderRootMotion(fielderIdx, 0);
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

// .text:0x00060E90 size:0x2B8 mapped:0x8069FF24
BOOL fielderBodyCheckAnimation(int fielderIdx) {
    int idx = fielderIdx;
    u8 state;
    AnimObject* obj;
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    s16 animId;

    if (g_d_GameSettings.minigamesEnabled) {
        if (idx == FIELDING_POSITION_PITCHER) {
            idx = MINIGAME_SELECTED_SLOT();
        } else {
            idx = MINIGAME_SLOT_OF(idx);
        }
    }

    obj = ANIM_OBJ(idx);
    state = slot->state;
    animId = obj->animId;
    if (state != FIELDER_ANIM_STATE_BODY_CHECK_KNOCKED_BACK && g_Ball.fielderWBallIndex != fielderIdx) {
        slot->tagAnimPlaying = 0;
        return FALSE;
    }
    if (state == FIELDER_ANIM_STATE_BODY_CHECK_KNOCKED_BACK) {
        return TRUE;
    }
    if (slot->tagAnimPlaying != 0 && g_ThrowAnimState[0].isTagOutFrame == 0) {
        if (state == FIELDER_ANIM_STATE_BODY_CHECK && fielder->bodyCheckStatus == BODY_CHECK_STATUS_FIELDER_KNOCKED_BACK) {
            if (animId != CHARACTER_ANIM_KNOCKED_DOWN) {
                playCharacterSound(fielder->CharID, VOICE_DEAD_BALL);
            }
            slot->state = FIELDER_ANIM_STATE_BODY_CHECK_KNOCKED_BACK;
            AnimateCharacter(idx, CHARACTER_ANIM_KNOCKED_DOWN, 0, 1, 0, 0, slot->throwingHandedness, 0);
            QueueCharacterAnimation(idx, CHARACTER_ANIM_GET_UP, 0, 1, 0, slot->throwingHandedness, 0);
            setFielderRootMotion(fielderIdx, 0);
            return TRUE;
        }
        if (obj->framesLeft <= 0) {
            slot->tagAnimPlaying = 0;
            slot->state = FIELDER_ANIM_STATE_NONE;
            setFielderRootMotion(fielderIdx, 0);
            return FALSE;
        }
        return TRUE;
    }
    if (state != FIELDER_ANIM_STATE_NONE && state != FIELDER_ANIM_STATE_TAG_RUNNING) {
        if (state == FIELDER_ANIM_STATE_BODY_CHECK) {
            if (FRAMES(bodyCheckAnimFrames[(s8)obj->charId][1]) - g_FieldingLogic.bodyCheckStageCountdown >= 0) {
                AnimateCharacter(idx, CHARACTER_ANIM_TAG_BODY_CHECKER, 0, 1, 1, FRAMES(bodyCheckAnimFrames[(s8)obj->charId][0]), slot->throwingHandedness, -1);
                slot->tagAnimPlaying = 1;
                goto started;
            }
        } else {
            AnimateCharacter(idx, CHARACTER_ANIM_TAG, 0, 1, 0, FRAMES(bodyCheckAnimFrames[(s8)obj->charId][0]), slot->throwingHandedness, -1);
            slot->tagAnimPlaying = 1;
        // Repeating these two lines at the jump instead changes the code.
        started:
            setFielderRootMotion(fielderIdx, 0);
            return TRUE;
        }
    }
    slot->tagAnimPlaying = 0;
    return FALSE;
}

// .text:0x00060D80 size:0x110 mapped:0x8069FE14
BOOL minigameFielderAnimCheck(int fielderIdx) {
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    int idx = MINIGAME_SLOT_OF(fielderIdx);
    AnimObject* obj = ANIM_OBJ(idx);
    s16 animId = obj->animId;
    s16 swingFrames = g_Minigame.pP_swingFrames[idx];

    if (swingFrames < 0) {
        if (animId == CHARACTER_ANIM_THROW || animId == CHARACTER_ANIM_THROW_SHORT) {
            AnimateCharacter(idx, CHARACTER_ANIM_FIELD_STANCE, 1, 3, 0, 0, slot->throwingHandedness, -1);
        }
        return FALSE;
    }
    if (swingFrames == 0) {
        if ((int)g_Minigame.pP_throwDirection[idx] == 3) {
            AnimateCharacter(idx, CHARACTER_ANIM_THROW_SHORT, 0, 3, 0, 0, slot->throwingHandedness, -1);
        } else {
            AnimateCharacter(idx, CHARACTER_ANIM_THROW, 0, 3, 0, 0, slot->throwingHandedness, -1);
        }
    }
    return TRUE;
}

// .text:0x00060A98 size:0x2E8 mapped:0x8069FB2C
void stopRootMotionAtWall(int fielderIdx, AnimObject* obj) {
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    int idx = fielderIdx;
    // BUG: read before the NULL check below
#ifdef __MWERKS__
    s16 animId = obj->animId;
#else // another compiler would drop the check
    s16 animId = obj != NULL ? obj->animId : 0;
#endif
    f32 nx, nz, dist, dx, dz, scale;

    if (obj != NULL) {
        if (fielder->distanceToBases[0] < 60.0f && !foul_checkIfFoul(fielder->pos.x, fielder->pos.z)) {
            return;
        }
        dx = fielder->pos.x - slot->pos.x;
        dz = fielder->pos.z - slot->pos.z;
        dist = dolsqrtf2(SQ(dx) + SQ(dz));
        if (dist <= 0.0f) {
            return;
        }
        nx = dx / dist;
        nz = dz / dist;
        if (animId == CHARACTER_ANIM_SLIDING_CATCH_THROW || animId == CHARACTER_ANIM_SLIDING_CATCH) {
            scale = 0.01f * (characterHeightsCm[fielder->CharID] + 30) * charSizeMultipliers[fielder->CharID][0];
            nx *= scale;
            nz *= scale;
        } else {
            scale = fielderCollisionRadius_ByWeight[fielder->Weight];
            nx *= scale;
            nz *= scale;
        }
        nx += fielder->pos.x;
        nz += fielder->pos.z;
        if (isCoordinateUncatchableTerrain(nx, nz)) {
            setFielderRootMotion(fielderIdx, 0);
            if (g_d_GameSettings.minigamesEnabled) {
                if (idx == FIELDING_POSITION_PITCHER) {
                    idx = MINIGAME_SELECTED_SLOT();
                } else {
                    idx = MINIGAME_SLOT_OF(idx);
                }
            }
            setCharacterRootMotion(idx, 0);
            fielder->pos.x = fielder->posXLastFrame;
            fielder->pos.z = fielder->posZLastFrame;
            fielder->movedByAnimInd = 0;
        }
    }
}

// .text:0x00060804 size:0x294 mapped:0x8069F898
void setFielderRootMotion(int fielderIdx, int reset) {
    AnimSlot* slot = &g_FielderAnimSlots[fielderIdx];
    InMemFielder* fielder = &g_Fielders[fielderIdx];
    AnimObject* obj;
    VecXYZ coords;
    int idx = fielderIdx;

    if (g_d_GameSettings.minigamesEnabled) {
        if (idx == FIELDING_POSITION_PITCHER) {
            idx = MINIGAME_SELECTED_SLOT();
        } else {
            idx = MINIGAME_SLOT_OF(idx);
        }
    }

    obj = ANIM_OBJ(idx);
    if (obj == NULL) {
        return;
    }

    if (reset == 0) {
        if (slot->rootMotionActive == 1) {
            slot->rootMotionActive = 0;
            getCharacterPartPosition(idx, 4, &slot->target);
            fielder->velocityX = slot->target.x - fielder->pos.x;
            fielder->velocityZ = slot->target.z - fielder->pos.z;
            fielder->currentVelocity = VEC_LENGTH_XZ((VecXZ*)&fielder->velocityX);
            fielder->pos.x = slot->target.x;
            fielder->pos.z = slot->target.z;
            slot->targetValid = 1;
        }
    } else if (slot->rootMotionActive == 0) {
        applyRootBoneOffset(idx, reset);
        if (slot->targetValid == 1) {
            slot->pos.x = slot->target.x;
            slot->pos.z = slot->target.z;
        } else {
            slot->pos.x = obj->pos.x;
            slot->pos.z = obj->pos.z;
        }
        slot->rootMotionActive = 1;
    } else {
        getCharacterPartPosition(idx, 4, &coords);
        slot->pos.x = obj->pos.x = coords.x;
        slot->pos.z = obj->pos.z = coords.z;
    }
}

// .text:0x00060768 size:0x9C mapped:0x8069F7FC
void resetAnimTracks(void) {
    int i;

    for (i = 0; i < 4; i++) {
        AnimTrack* track = &ANIM_TRACK_BLOCK->tracks[i];

        track->_00 = 0;
        track->_0A = 0;
        track->_58 = 0.0f;
        track->_54 = 1;
        track->_55 = 0;
        track->_56 = 0;
        track->_5C = 0.0f;
    }
}
