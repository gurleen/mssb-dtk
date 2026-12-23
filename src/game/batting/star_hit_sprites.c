#include "game/batting/star_hit_sprites.h"
#define REP_HEADER_DATA_FN getRepHeaderData_star_hit_sprites
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "main/team_management/character_tables.h"
#include "game/animation/scene_effects.h"
#include "game/animation/scene_fx.h"
#include "game/ball/ball_visuals.h"
#include "game/camera/camera.h"
#include "game/batting/charge_effects.h"
#include "game/math/game_math.h"
#include "game/pitching/perfect_pitch_gfx.h"
#include "HugeAnimStruct.h"
#include "game/animation/animation_dispatch.h"
#include "game/baserunning/runner.h"
#include "game/hud/match_hud_state.h"
#include "game/replay/replay_state.h"
#include "main/model/model.h"

// The four Dry Bones have a second model that replaces the character when a pitch hits them. It is
// entry charId - CHAR_ID_DRYBONES_GRAY + FIRST_DRY_BONES_MODEL of both model tables.
#define FIRST_DRY_BONES_MODEL 17

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

// Which captain star swing or star pitch effect is playing.
typedef enum _CAPTAIN_STAR_EFFECT {
    /* 0 */ CAPTAIN_STAR_EFFECT_NONE,
    /* 1 */ CAPTAIN_STAR_EFFECT_FIREBALL, // Mario, Luigi
    /* 2 */ CAPTAIN_STAR_EFFECT_PRINCESS, // Peach, Daisy
    /* 3 */ CAPTAIN_STAR_EFFECT_EGG,      // Yoshi, Birdo
    /* 4 */ CAPTAIN_STAR_EFFECT_BULLET,   // Bowser, Bowser Jr.
    /* 5 */ CAPTAIN_STAR_EFFECT_GARLIC,   // Wario, Waluigi
} CAPTAIN_STAR_EFFECT;

// AT_BAT_EFFECTS.pitcherChargePhase
typedef enum _PITCHER_CHARGE_PHASE {
    PITCHER_CHARGE_PHASE_NOT_STARTED,
    PITCHER_CHARGE_PHASE_PLAYING,
    PITCHER_CHARGE_PHASE_OVER,
} PITCHER_CHARGE_PHASE;

typedef struct _AtBatEffectState {
    /*0x00*/ u8 _00[MATCH_HUD_BYTE(0xC8)];
    /*0xC8*/ u8 pitcherChargePhase; // 0 not started, 1 playing, 2 over for this pitch
    /*0xC9*/ E(u8, BOOL) batterChargeActive;
    /*0xCA*/ E(u8, CAPTAIN_STAR_EFFECT) captainStarEffect;
    /*0xCB*/ u8 _CB[MATCH_HUD_BYTE(0xD4) - MATCH_HUD_BYTE(0xCB)];
    /*0xD4*/ E(u8, BOOL) dryBonesHitByPitchActive;
    /*0xD5*/ u8 _D5[MATCH_HUD_STATE_SIZE - MATCH_HUD_BYTE(0xD5)];
} AtBatEffectState;

typedef struct _CameraAngleState {
    /*0x0*/ u8 _0[4];
    /*0x4*/ f32 cameraYaw;
} CameraAngleState;

// The start of the block that runner.c defines as bytes.
#define CAMERA_ANGLE (*(CameraAngleState*)g_CameraYawWhenUpdated)
#define AT_BAT_EFFECTS (*(AtBatEffectState*)g_MatchHudState)


// .text:0x0006AB58 size:0x368 mapped:0x806A9BEC
void updateAtBatEffects(void) {
    VecXYZ* eye = &g_Camera.eye;
    VecXYZ* target = &g_Camera.target;
    int type;

    CAMERA_ANGLE.cameraYaw = game_atan2(target->z - eye->z, target->x - eye->x);
    updateBatterSwingTrailEffect();
    updateBatterChargeEffect();
    updatePitcherChargeEffect();
    animateStarHits_Pitches();
    dryBonesHitByPitch_update();
    if (g_Ball.framesSinceHit == 0 && (g_SceneEffects.flags & 3) == 0) {
        if (g_Batter.captainStarSwingActivated != CAPTAIN_STAR_TYPE_NONE || g_Batter.didNonCaptainStarSwingConnect != 0) {
            type = CONTACT_WORD_STAR;
        } else if (g_Batter.hitGeneralType == BAT_CONTACT_TYPE_BUNT) {
            type = CONTACT_WORD_BUNT;
        } else if (g_Batter.deadCenterContactInd != 0) {
            type = CONTACT_WORD_DEAD_CENTER;
        } else if (g_Batter.contactType == HIT_CONTACT_TYPE_PERFECT) {
            type = CONTACT_WORD_PERFECT;
        } else {
            type = CONTACT_WORD_SOUR_OR_NICE;
        }
        if (g_Batter.batterHand == BATTING_HAND_RIGHT) {
            setContactWordSprite(type, g_Batter.hitContactPos.x, -g_Batter.hitContactPos.y, g_Batter.hitContactPos.z);
        } else {
            setContactWordSprite(type, -g_Batter.hitContactPos.x, -g_Batter.hitContactPos.y, g_Batter.hitContactPos.z);
        }
    }
}

// .text:0x0006AB30 size:0x28 mapped:0x806A9BC4
void stopAllEffects(void) {
    pauseAnimations();
    perfectPitchTrail_stopAll();
    clearAllActorTevCallbacks();
}

// .text:0x0006AA98 size:0x98 mapped:0x806A9B2C
void updateBatterSwingTrailEffect(void) {
    u8 swingAnim;

    if (g_Batter.charID == CHAR_ID_DK || g_Batter.charID == CHAR_ID_DIDDY || g_Batter.charID == CHAR_ID_YOSHI) {
        return;
    }
    swingAnim = g_BatterAnimState.swingAnim;
    if (swingAnim != BATTER_SWING_ANIM_NONE) {
        if (swingAnim == BATTER_SWING_ANIM_SLAP_FOLLOW_THROUGH || swingAnim == BATTER_SWING_ANIM_CHARGE_FOLLOW_THROUGH) {
            batterSwingTrail_fadeOut();
        } else if (swingAnim == BATTER_SWING_ANIM_DONE) {
            batterSwingTrail_stop();
        } else if (g_BatterAnimState.swingAnimFrames == 2 && swingAnim == BATTER_SWING_ANIM_CHARGE) {
            batterSwingTrail_start();
        }
    }
}

// .text:0x0006A9B0 size:0xE8 mapped:0x806A9A44
void updateBatterChargeEffect(void) {
    int actor;

    if (g_d_GameSettings.minigamesEnabled != FALSE) {
        actor = g_Minigame.playerSlots.characterIndex[g_Minigame.rosterID];
    } else {
        actor = ACTOR_SLOT_BATTER;
    }
    if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_CHARGEUP) {
        if (g_Batter.chargeFrames == 1) {
            chargeEffect_start(actor);
            AT_BAT_EFFECTS.batterChargeActive = TRUE;
        } else {
            f32 charge = 100.0f * g_Batter.chargeUp;
            f32 release = 100.0f * g_Batter.chargeDown;
            applyChargeAnimationEffect(actor, charge, release, charge >= 100.0f);
        }
    } else if (AT_BAT_EFFECTS.batterChargeActive != FALSE) {
        chargeEffect_end(actor, TRUE);
        AT_BAT_EFFECTS.batterChargeActive = FALSE;
    }
}

// .text:0x0006A83C size:0x174 mapped:0x806A98D0
void updatePitcherChargeEffect(void) {
    int actor = 0;
    s16 timer = g_Pitcher.pitchTotalTimeCounter;
    VecXYZ coords;
    u8 phase;
    int handPart; // body part for getCharacterPartPosition

    if (timer <= 0) {
        AT_BAT_EFFECTS.pitcherChargePhase = PITCHER_CHARGE_PHASE_NOT_STARTED;
        return;
    }
    phase = AT_BAT_EFFECTS.pitcherChargePhase;
    if (phase >= PITCHER_CHARGE_PHASE_OVER) {
        return;
    }
    if (g_d_GameSettings.minigamesEnabled != FALSE) {
        actor = g_Minigame.playerSlots.characterIndex[(s8)g_Minigame.minigamePlayerSelectedOrder];
    }
    if (timer < 0) {
        return;
    }
    if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CURVE && g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_NONE) {
        return;
    }
    if (phase == PITCHER_CHARGE_PHASE_NOT_STARTED) {
        pitcherCharge_start(actor, g_Pitcher.starPitchType);
        AT_BAT_EFFECTS.pitcherChargePhase = PITCHER_CHARGE_PHASE_PLAYING;
    }
    if (AT_BAT_EFFECTS.pitcherChargePhase != PITCHER_CHARGE_PHASE_PLAYING) {
        return;
    }
    if (g_Ball.pitchHangtimeCounter == 1 || g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
        pitcherCharge_end(actor, TRUE);
        AT_BAT_EFFECTS.pitcherChargePhase = PITCHER_CHARGE_PHASE_OVER;
    } else {
        handPart = 0x1A;
        if (g_Pitcher.handedness != 0) {
            handPart = 0x14;
        }
        getCharacterPartPosition(actor, handPart, &coords);
        pitcherCharge_update(actor, g_Pitcher.windupCountdownUntilBallReleased, g_Pitcher.pitchChargeUpAnimationProportion);
    }
}

// .text:0x0006A414 size:0x428 mapped:0x806A94A8
void animateStarHits_Pitches(void) {
    if (g_Pitcher.pitchTotalTimeCounter <= 0) {
#if VERSION >= VERSION_US
        if (AT_BAT_EFFECTS.captainStarEffect != CAPTAIN_STAR_EFFECT_NONE) {
            captainStarEffect_stop();
            AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_NONE;
        }
        return;
#else
        return;
#endif
    }
    if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE || g_Pitcher.nonCaptainStarPitchTriggeredType != 0) {
        queueStarPitchEffect(0, g_Pitcher.starPitchType, g_Pitcher.windupCountdownUntilBallReleased);
    }
    if (g_Ball.pitchHangtimeCounter == 1) {
        captainStarEffect_start(FALSE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z);
        switch (g_Pitcher.starPitchType) {
            case CAPTAIN_STAR_TYPE_MARIO:
            case CAPTAIN_STAR_TYPE_LUIGI:
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_FIREBALL;
                break;
            case CAPTAIN_STAR_TYPE_PEACH:
            case CAPTAIN_STAR_TYPE_DAISY:
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_PRINCESS;
                break;
            case CAPTAIN_STAR_TYPE_YOSHI:
            case CAPTAIN_STAR_TYPE_BIRDO:
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_EGG;
                break;
            case CAPTAIN_STAR_TYPE_BOWSER:
            case CAPTAIN_STAR_TYPE_BOWSERJR:
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_BULLET;
                break;
        }
        return;
    }
    if (AT_BAT_EFFECTS.captainStarEffect == CAPTAIN_STAR_EFFECT_FIREBALL) {
        captainStarEffect_update(g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z, g_Ball.framesSinceHit >= 1);
        if ((g_Ball.framesSinceHit >= 0 || g_Ball.postPitchResultCounter >= 0 || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT)
            && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_MARIO && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_LUIGI) {
            captainStarEffect_stop();
            AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_NONE;
            return;
        }
    }
    if (AT_BAT_EFFECTS.captainStarEffect == CAPTAIN_STAR_EFFECT_EGG) {
        captainStarEffect_update(g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z, g_Ball.framesSinceHit >= 1);
        if ((g_Ball.framesSinceHit >= 0 || g_Ball.postPitchResultCounter >= 0 || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT)
            && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_YOSHI && g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_BIRDO) {
            captainStarEffect_stop();
            AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_NONE;
            return;
        }
    }
#if VERSION < VERSION_JP // the demos don't start the effect of a star hit while the star pitch's effect is still on
    if (AT_BAT_EFFECTS.captainStarEffect != CAPTAIN_STAR_EFFECT_NONE) {
        captainStarEffect_update(g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z, g_Ball.framesSinceHit >= 1);
        if ((g_Ball.framesSinceHit >= 0 || g_Ball.postPitchResultCounter >= 0 || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT)
            && g_Ball.currentStarSwing == 0) {
            captainStarEffect_stop();
            AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_NONE;
        }
    } else
#endif
    if (g_Ball.framesSinceHit == 1) {
        switch (g_Ball.currentStarSwing) {
            case CAPTAIN_STAR_TYPE_MARIO:
            case CAPTAIN_STAR_TYPE_LUIGI:
                captainStarEffect_start(TRUE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z);
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_FIREBALL;
                break;
            case CAPTAIN_STAR_TYPE_PEACH:
            case CAPTAIN_STAR_TYPE_DAISY:
                captainStarEffect_start(TRUE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z);
                break;
            case CAPTAIN_STAR_TYPE_YOSHI:
            case CAPTAIN_STAR_TYPE_BIRDO:
                captainStarEffect_start(TRUE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z);
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_EGG;
                break;
            case CAPTAIN_STAR_TYPE_BOWSER:
            case CAPTAIN_STAR_TYPE_BOWSERJR:
                captainStarEffect_start(TRUE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z);
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_BULLET;
                break;
            case CAPTAIN_STAR_TYPE_WARIO:
            case CAPTAIN_STAR_TYPE_WALUIGI:
                captainStarEffect_start(TRUE, g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z);
                AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_GARLIC;
                break;
        }
    }
#if VERSION >= VERSION_JP // the demos do this before they start the effect of a star hit
    if (AT_BAT_EFFECTS.captainStarEffect != CAPTAIN_STAR_EFFECT_NONE) {
        captainStarEffect_update(g_Ball.ballPosition.x, -g_Ball.ballPosition.y, g_Ball.ballPosition.z, g_Ball.framesSinceHit >= 1);
        if ((g_Ball.framesSinceHit >= 0 || g_Ball.postPitchResultCounter >= 0 || g_GameLogic.gameStatus == GAME_STATUS_DEFAULT)
            && g_Ball.currentStarSwing == 0) {
            captainStarEffect_stop();
            AT_BAT_EFFECTS.captainStarEffect = CAPTAIN_STAR_EFFECT_NONE;
        }
    }
#endif
}

// .text:0x0006A400 size:0x14 mapped:0x806A9494
void dryBonesHitByPitch_stop(void) {
    AT_BAT_EFFECTS.dryBonesHitByPitchActive = FALSE;
}

// .text:0x0006A300 size:0x100 mapped:0x806A9394
void dryBonesHitByPitch_update(void) {
    AnimObject* actor;
    BallModel* model;

    if (AT_BAT_EFFECTS.dryBonesHitByPitchActive == FALSE) {
        return;
    }
    actor = ANIM_OBJ(ACTOR_SLOT_BATTER);
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        actor = ANIM_OBJ((s8)g_Minigame.rosterID);
    }
    if (actor->charId == CHAR_ID_DRYBONES_GRAY) {
        model = &BALL_MODELS[FIRST_DRY_BONES_MODEL + 0];
    } else if (actor->charId == CHAR_ID_DRYBONES_GREEN) {
        model = &BALL_MODELS[FIRST_DRY_BONES_MODEL + 1];
    } else if (actor->charId == CHAR_ID_DRYBONES_RED) {
        model = &BALL_MODELS[FIRST_DRY_BONES_MODEL + 2];
    } else {
        model = &BALL_MODELS[FIRST_DRY_BONES_MODEL + 3];
    }
    model->visible = TRUE;
    model->pos.x = actor->pos.x;
    model->pos.y = -actor->pos.y;
    model->pos.z = actor->pos.z;
    model->rot.x = actor->rotation.x;
    model->rot.y = -actor->rotation.y;
    model->rot.z = actor->rotation.z;
}

// .text:0x0006A2A4 size:0x5C mapped:0x806A9338
// Plays the animation of a Dry Bones hit by a pitch from its first frame.
void dryBonesHitByPitch_start(E(s8, CHAR_ID) charId) {
    ActorObjectEntry* model =
        &hugeAnimStruct.actorTables[1]->entries[charId - (CHAR_ID_DRYBONES_GRAY - FIRST_DRY_BONES_MODEL)];

    AT_BAT_EFFECTS.dryBonesHitByPitchActive = TRUE;
    model->loopAnim = 2;
    model->frame = 0.0f;
    model->framePending = TRUE;
    model->speed = 1.0f;
    model->speedPending = TRUE;
}
