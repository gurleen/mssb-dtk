#include "game/ball/ball_visuals.h"
#include "game/challenge/star_mission_data.h"

/* ball_visuals.c never calls dolsqrtf2(), so keep it internal. With the
 * header's default `extern` linkage MWCC materialises the unused out-of-line
 * copy's _half/_three local statics in this TU's .rodata, pushing every
 * constant-pool entry past the offsets the linked module actually has. */
#define REP_HEADER_DATA_FN getRepHeaderData_ballVisuals
#include "header_rep_data.h"
#include "game/ball/ball_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "main/system/sub.h"
#include "main/system/scene_task_list.h"
#include "main/ui/ui_records.h"
#include "main/graphics/camera_projection.h"
#include "stl/math.h"
#include "game/math/game_math.h"
#include "game/ball/collision_primitives.h"
#include "game/stadium/stadium_framework.h"
#include "game/match_setup/pause_menu.h"
#include "HugeAnimStruct.h"
#include "game/animation/actor_transform.h"
#include "main/model/model.h"
#include "game/animation/scene_effects.h"
#include "game/hud/match_hud_state.h"
#include "main/system/system_state.h"
#include "game/animation/scene_fx.h"
#include "main/graphics/graphic.h"
#include "main/team_management/character_tables.h"
#include "main/system/main.h"


// One entry of the ball trail table, indexed by trail type. `texture` holds a
// record index into the game texture container until ballTrail_initTextures resolves it.
typedef struct TrailDef {
    /*0x0*/ TextureRecord* texture;
    /*0x4*/ f32 width;
    /*0x8*/ f32 widthRatio;
    /*0xC*/ s32 length;
} TrailDef;

// One indexed GX mesh: display list plus the vertex arrays it indexes.
typedef struct TrailMesh {
    /*0x00*/ void* displayList;
    /*0x04*/ u32 displayListSize;
    /*0x08*/ Vec* positions;
    /*0x0C*/ void* texCoords;
    /*0x10*/ u32* colors;
} TrailMesh;

typedef struct TrailDrawRecord {
    /*0x0*/ u32 _0;
    /*0x4*/ void (*draw)(void*);
    /*0x8*/ TrailMesh* meshes[2];
} TrailDrawRecord;

typedef struct TrailDrawNode {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ Vec* direction;
    /*0x18*/ Vec directionStorage;
} TrailDrawNode;

#define BOMB_MODELS ((BallModel*)hugeAnimStruct.actorEntries)

void ballTrail_draw(void* arg);
s32 ballTrail_buildRibbon(VecRing* list, s32 capacity, Vec* positions, u32* colors, u32 color, f32 width,
               Vec* capPositions, u32* capColors, Vec* direction);

// Indexes into BALL_MODELS for the ball, its shadow, markers and guides. The star ball models come
// from starBallOffsets. Model 0 is the ball itself. Models 4 and 7 to 13 are not named here.
// Models 17 to 20 are only hidden here.
typedef enum _BALL_SLOT {
    BALL_SLOT_SHADOW = 1,
    BALL_SLOT_LANDING_MARKER = 2,
    BALL_SLOT_LANDING_MARKER_FIELDER = 3, // a fielder is at the landing spot
    BALL_SLOT_BATTING_GUIDE = 5,
    BALL_SLOT_BATTING_GUIDE_TRIMMED = 6,
    BALL_SLOT_GARLIC = 14, // Wario or Waluigi garlic in the air
    BALL_SLOT_WARIO_GARLIC_LANDING_BURST = 15, // set only while the ball is about to land
    BALL_SLOT_WALUIGI_GARLIC_LANDING_BURST = 16,
} BALL_SLOT;

// The ball trail: the number of styles, and the most points one trail keeps.
#define BALL_TRAIL_STYLE_COUNT 12
#define BALL_TRAIL_MAX_POINTS 60

static u8 starBallOffsets[16] = { 0x00, 0x00, 0x00, 0x0C, 0x0D, 0x07, 0x07, 0x0A, 0x0B, 0x08, 0x09 };
static f32 ballShadowScales[2] = { 2.5f, 5.0f };
static f32 bombScales[2] = { 0.6f, 0.6f };
static f32 landingMarkerScaleRange[2] = { 0.3f, 1.0f };
static f32 battingGuideOffset[2] = { -0.1f, 1.0f };
static u16 ballTrailTexCoords[8][2] ATTRIBUTE_ALIGN(32) = {
    { 0x0000, 0x4000 }, { 0x4000, 0x4000 }, { 0x0000, 0x2000 }, { 0x4000, 0x2000 },
    { 0x0000, 0x1000 }, { 0x4000, 0x1000 }, { 0x0000, 0x0800 }, { 0x4000, 0x0800 },
};
static TrailDef ballTrailStyles[BALL_TRAIL_STYLE_COUNT] = {
    { (TextureRecord*)0x00, 0.1f, 0.1f, 60 },  { (TextureRecord*)0x0A, 0.2f, 0.2f, 30 },
    { (TextureRecord*)0x0B, 0.4f, 0.4f, 60 },  { (TextureRecord*)0x0A, 0.3f, 0.3f, 50 },
    { (TextureRecord*)0x0B, 0.5f, 0.5f, 100 }, { (TextureRecord*)0x0B, 1.0f, 1.0f, 100 },
    { (TextureRecord*)0x17, 0.4f, 0.4f, 100 }, { (TextureRecord*)0x17, 1.0f, 1.0f, 100 },
    { (TextureRecord*)0x1E, 0.3f, 0.3f, 50 },  { (TextureRecord*)0x1F, 0.3f, 0.3f, 50 },
    { (TextureRecord*)0x21, 0.4f, 0.4f, 60 },  { (TextureRecord*)0x21, 0.4f, 0.4f, 60 },
};
static u8 starTrailTextureByCharID[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x03, 0x03, 0x03, 0x03, 0x00, 0x05, 0x00,
    0x00, 0x03, 0x06, 0x03, 0x00, 0x01, 0x00, 0x02, 0x01, 0x00, 0x03, 0x03, 0x06, 0x01, 0x02, 0x03,
    0x04, 0x01, 0x00, 0x03, 0x02, 0x05, 0x00, 0x06, 0x06, 0x06, 0x00, 0x03, 0x01, 0x02, 0x03, 0x06,
    0x05, 0x03, 0x00, 0x01, 0x00, 0x01,
};
CHECK_ROWS(starTrailTextureByCharID, NUM_CHOOSABLE_CHARACTERS);
static u8 ballTrailCapDisplayList[32] ATTRIBUTE_ALIGN(32) = {
    GX_QUADS, 0x00, 0x08,
    0x00, 0x00, 0x00,
    0x01, 0x00, 0x01,
    0x03, 0x00, 0x03,
    0x02, 0x00, 0x02,
    0x02, 0x01, 0x02,
    0x03, 0x01, 0x03,
    0x05, 0x02, 0x01,
    0x04, 0x02, 0x00,
};
static TrailDrawRecord ballTrailDrawRecords[2] = {
    { 0, ballTrail_draw },
    { 0, ballTrail_draw },
};

static u8 lbl_3_bss_16AC[0x7C]; // Unreferenced end of the local trail storage.
static f32 ballTrailAlpha;
static f32 ballTrailFadeStep;
static s32 ballTrailType;
static s32 lbl_3_bss_169C;
static TrailMesh ballTrailMeshes[2][2];
static VecRing ballTrailPositions;
static Vec ballTrailPositionStorage[BALL_TRAIL_MAX_POINTS] ATTRIBUTE_ALIGN(32);
static u8 ballTrailStrip[0x180] ATTRIBUTE_ALIGN(32);
static u8 ballTrailStripReversed[0x180] ATTRIBUTE_ALIGN(32);
static Vec ballTrailRibbonPositions[2][120] ATTRIBUTE_ALIGN(32);
static u32 ballTrailRibbonColors[2][64] ATTRIBUTE_ALIGN(32);
static Vec ballTrailCapPositions[2][8] ATTRIBUTE_ALIGN(32);
static u32 ballTrailCapColors[2][8] ATTRIBUTE_ALIGN(32);
static s32 ballTrailFramesUntilFade;
static s32 ballTrailFadeFramesLeft;
static TextureBody* ballTrailTexture;
static s32 lbl_3_bss_200;

static inline void stopBallTrail(void) {
    g_MatchHudState[MATCH_HUD_BALL_TRAIL_ACTIVE] = 0;
    ballTrailAlpha = 0.0f;
}

#define BALL_SPIN g_Ball.matchFramesAndBallAngle.ballSpinAngle

// .text:0x0006A25C size:0x48
void hideBallModels17To20(void) {
    if (BALL_MODELS != NULL) {
        BALL_MODELS[17].visible = FALSE;
        BALL_MODELS[18].visible = FALSE;
        BALL_MODELS[19].visible = FALSE;
        BALL_MODELS[20].visible = FALSE;
    }
    g_MatchHudState[MATCH_HUD_BYTE(0xD4)] = 0;
}

// .text:0x0006A258 size:0x4
void fn_3_6A258(void) {
}

// .text:0x0006A254 size:0x4
void fn_3_6A254(void) {
}

// .text:0x0006A250 size:0x4
void AnimBlr(void) {
}

// .text:0x0006A160 size:0xF0
void spawnContactWordSprite(void) {
    int type;

    if (g_Ball.framesSinceHit == 0 && (g_SceneEffects.flags & SCENE_FX_CONTACT_WORD) == 0) {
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

// .text:0x000697CC size:0x994 mapped:0x806A8860
void ballAnimations(void) {
    BallModel* model;
    BallModel* garlicModel;
    s32 garlicIndex;
    s32 garlicScaleCode;
    s32 scene;
    s32 show;
    BOOL isWaluigi;
    s32 index;
    f32 scale;
    Vec avg;

    garlicModel = NULL;
    BALL_MODELS[0].visible = FALSE;
    BALL_MODELS[7].visible = FALSE;
    BALL_MODELS[8].visible = FALSE;
    BALL_MODELS[9].visible = FALSE;
    BALL_MODELS[10].visible = FALSE;
    BALL_MODELS[11].visible = FALSE;
    BALL_MODELS[12].visible = FALSE;
    BALL_MODELS[13].visible = FALSE;
    BALL_MODELS[14].visible = FALSE;
    BALL_MODELS[15].visible = FALSE;
    BALL_MODELS[16].visible = FALSE;
    BALL_MODELS[BALL_SLOT_SHADOW].visible = FALSE;
    BALL_MODELS[BALL_SLOT_LANDING_MARKER].visible = FALSE;
    BALL_MODELS[BALL_SLOT_LANDING_MARKER_FIELDER].visible = FALSE;
    g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_NONE;
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT ||
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PIRANHA_PANIC ||
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_STAR_DASH) {
        return;
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER && g_Minigame.barrelBatter_scoreCalculatedInd) {
        return;
    }
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING) {
        return;
    }

    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO) ||
        (!g_Ball.warioWaluGarlicIsActive && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL &&
         g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WARIO)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_WARIO;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WALUIGI) ||
        (!g_Ball.warioWaluGarlicIsActive && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL &&
         g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_WALUIGI)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_WALUIGI;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DK) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DK)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_DK;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DIDDY) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DIDDY)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_DIDDY;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSER) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BOWSER)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_BOWSER;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BOWSERJR) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BOWSERJR)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_BOWSERJR;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_YOSHI)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_YOSHI;
    }
    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BIRDO)) {
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_BIRDO;
    }

    model = &BALL_MODELS[starBallOffsets[g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE]]];
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        if (g_Minigame.bOD_KingBombInd) {
            model = &BOMB_MODELS[1];
        } else {
            model = &BOMB_MODELS[0];
        }
        BOMB_MODELS[0].visible = FALSE;
        BOMB_MODELS[1].visible = FALSE;
    }
    ballSpinSetting();
    model->pos.x = g_Ball.ballPosition.x;
    model->pos.y = -g_Ball.ballPosition.y;
    model->pos.z = g_Ball.ballPosition.z;
    model->rot.x = shortAngleToRad_Capped(BALL_SPIN.yaw);
    model->rot.y = shortAngleToRad_Capped(BALL_SPIN.pitch);
    model->rot.z = shortAngleToRad_Capped(BALL_SPIN.roll);
    if (g_Ball.warioWaluGarlicIsActive) {
        index = BALL_SLOT_GARLIC;
        isWaluigi = g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_WARIO;
        if (g_Ball.framesUntilBallHitsGround <= g_SceneEffects.garlicLandingBurstFrames[isWaluigi != FALSE]) {
            index = isWaluigi + BALL_SLOT_WARIO_GARLIC_LANDING_BURST;
        }
        garlicIndex = index;
        garlicModel = &BALL_MODELS[index];
        garlicModel->pos.x = g_Ball.warioStarHitCoords[2].x;
        garlicModel->pos.y = -g_Ball.warioStarHitCoords[2].y;
        garlicModel->pos.z = g_Ball.warioStarHitCoords[2].z;
        garlicModel->visible = TRUE;
        garlicModel->rot.x = model->rot.x;
        garlicModel->rot.y = model->rot.y;
        garlicModel->rot.z = model->rot.z;
    } else if (g_Pitcher.warioWaluStarAnimationStage == WARIO_WALUIGI_PITCH_STAGE_SWERVING && (g_Pitcher.pitchTotalTimeCounter & 1)) {
        model->pos.x = (g_Pitcher.ballCurrentPosition.x + g_Pitcher.pitchX_parabolicAdjustment) -
                       g_Pitcher.starPitchPositionAdjustment.x;
    }
    if (g_Ball.fielderActionOccuring) {
        model->pos.x = g_Ball.fielderActionCatchCoords.x;
        model->pos.y = -g_Ball.fielderActionCatchCoords.y;
        model->pos.z = g_Ball.fielderActionCatchCoords.z;
    }
    if (g_Ball.hitNoteBlockInd) {
        model->pos.x = stadiumObjectCollision.hitBallPos.x;
        model->pos.y = stadiumObjectCollision.hitBallPos.y;
        model->pos.z = stadiumObjectCollision.hitBallPos.z;
    }

    show = 0;
    if (g_Ball.ballState != BALL_STATE_HELD) {
        show = 1;
    } else if (g_Ball.fielderWBallIndex >= 0 &&
               characterStaticIndexes[g_Fielders[g_Ball.fielderWBallIndex].CharID].trackerIdx == CHAR_ID_MAGIKOOPA_BLUE) {
        show = 2;
        avg.x = g_Ball.offsetWhilePickedUpHistory[1].x;
        avg.y = g_Ball.offsetWhilePickedUpHistory[1].y;
        avg.z = g_Ball.offsetWhilePickedUpHistory[1].z;
        avg.x += g_Ball.offsetWhilePickedUpHistory[2].x;
        avg.y += g_Ball.offsetWhilePickedUpHistory[2].y;
        avg.z += g_Ball.offsetWhilePickedUpHistory[2].z;
        avg.x += g_Ball.offsetWhilePickedUpHistory[3].x;
        avg.y += g_Ball.offsetWhilePickedUpHistory[3].y;
        avg.z += g_Ball.offsetWhilePickedUpHistory[3].z;
        avg.x /= 3.0f;
        avg.y /= 3.0f;
        avg.z /= 3.0f;
        model->pos.x = g_Ball.ballPosition.x + avg.x;
        model->pos.y = g_Ball.ballPosition.y + avg.y;
        model->pos.z = g_Ball.ballPosition.z + avg.z;
        model->pos.y = -model->pos.y;
    }

    if ((g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && g_Ball.pitchHangtimeCounter >= 0) ||
        (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && show != 0)) {
        if ((g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT ||
             g_Pitcher.currentStateFrameCounter < 1 || g_FieldingLogic.liveBallReason) &&
            (g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_NO_CONTACT ||
             g_FieldingLogic.liveBallReason ||
             g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) &&
            ((g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_HIT &&
              g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_POST_HIT) ||
             // the demos show the ball for longer after a hit
             g_Pitcher.currentStateFrameCounter < DEMO_VALUE(10, 1) || g_FieldingLogic.liveBallReason) &&
            g_Ball.wallHitCount < 2 && !g_Batter.hitByPitch && !g_Pitcher.peachDaisyStarAnimationOn &&
            !g_Batter.invisibleBallForPeachStarHit &&
            (g_d_GameSettings.StadiumID != STADIUM_ID_YOHSI_PARK || !g_Ball.pauseBallMovementWhenInPlant) &&
            (!(g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT ||
               g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_HIT ||
               g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_POST_HIT) ||
             g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BOBOMB_DERBY)) {
            model->visible = TRUE;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            if (g_Minigame.TF_ballDespawnedInd) {
                model->visible = FALSE;
            } else if (g_Minigame.TF_framesSinceHittingPanel > 0 && g_Minigame.TF_framesSinceHittingPanel % 3 == 0) {
                model->visible = FALSE;
            }
        }
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY && g_Minigame.bOD_hrFireworksLaunchedInd) {
            model->visible = FALSE;
            stopBallTrail();
        }
    }

    scene = 0;
    if (g_GameLogic.sceneID == SCENE_ID_LIVE_BALL) {
        scene = 1;
    }
    if (g_Stats.replayInd) {
        scene = 2;
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        applyUniformScaleToObject(bombScales[g_Minigame.bOD_KingBombInd], 0);
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        scale = toyFieldBallScales[scene];
        baseballCTRLSetScale(scale, scale, scale, starBallOffsets[g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE]]);
    } else {
        scale = ballScaleFactors[g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE]][scene];
        baseballCTRLSetScale(scale, scale, scale, starBallOffsets[g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE]]);
    }
    if (garlicModel != NULL) {
        switch (garlicIndex) {
        case BALL_SLOT_GARLIC:
            garlicScaleCode = CAPTAIN_STAR_TYPE_NONE;
            break;
        case BALL_SLOT_WARIO_GARLIC_LANDING_BURST:
            garlicScaleCode = CAPTAIN_STAR_TYPE_WARIO;
            break;
        case BALL_SLOT_WALUIGI_GARLIC_LANDING_BURST:
            garlicScaleCode = CAPTAIN_STAR_TYPE_WALUIGI;
            break;
        }
        scale = ballScaleFactors[garlicScaleCode][scene];
        baseballCTRLSetScale(scale, scale, scale, garlicIndex);
        garlicModel->visible = model->visible;
    }
    ballShadow_update(model->visible);
    ballVisuals_updateLandingMarker();
    battingGuide_update();
    ballTrail_recordAndQueueDraw();
}

// .text:0x000695F8 size:0x1D4 mapped:0x806A868C
void ballShadow_update(BOOL visible) {
    BallModel* models = BALL_MODELS;
    s32 type;

    models[BALL_SLOT_SHADOW].visible = FALSE;
    models[BALL_SLOT_SHADOW].pos.x = g_Ball.ballPosition.x;
    models[BALL_SLOT_SHADOW].pos.y = -g_Ball.physicsSubstruct.twoFrameLookback[1] - 0.04f;
    models[BALL_SLOT_SHADOW].pos.z = g_Ball.ballPosition.z;
    if (g_Ball.warioWaluGarlicIsActive) {
        if (g_Ball.framesSinceHit & 1) {
            models[BALL_SLOT_SHADOW].pos.x = g_Ball.warioStarHitCoords[2].x;
            models[BALL_SLOT_SHADOW].pos.z = g_Ball.warioStarHitCoords[2].z;
        }
    } else if (g_Pitcher.warioWaluStarAnimationStage == WARIO_WALUIGI_PITCH_STAGE_SWERVING && (g_Pitcher.pitchTotalTimeCounter & 1)) {
        models[BALL_SLOT_SHADOW].pos.x = (g_Pitcher.ballCurrentPosition.x + g_Pitcher.pitchX_parabolicAdjustment) -
                          g_Pitcher.starPitchPositionAdjustment.x;
    }
    if (g_Ball.fielderActionOccuring) {
        models[BALL_SLOT_SHADOW].pos.x = g_Ball.fielderActionCatchCoords.x;
        models[BALL_SLOT_SHADOW].pos.y = -g_Ball.fielderActionCatchCoords.y;
        models[BALL_SLOT_SHADOW].pos.z = g_Ball.fielderActionCatchCoords.z;
    }
    if (g_Ball.hitNoteBlockInd) {
        models[BALL_SLOT_SHADOW].pos.x = stadiumObjectCollision.hitBallPos.x;
        models[BALL_SLOT_SHADOW].pos.z = stadiumObjectCollision.hitBallPos.z;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        baseballCTRLSetScale(ballShadowScales[1], 1.0f, ballShadowScales[1], 1);
    } else {
        baseballCTRLSetScale(ballShadowScales[0], 1.0f, ballShadowScales[0], 1);
    }
    if (visible) {
        type = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;
        if (type == BALL_COLLISION_TYPE_GRASS || type == BALL_COLLISION_TYPE_DIRT ||
            type == BALL_COLLISION_TYPE_ROUGH_TERRAIN || type == BALL_COLLISION_TYPE_WATER ||
            (type >= TOY_FIELD_PAD_KIND_FIRST && type < TOY_FIELD_PAD_KIND_END)) {
            models[BALL_SLOT_SHADOW].visible = TRUE;
        }
    }
}

// .text:0x000692E0 size:0x318 mapped:0x806A8374
void ballVisuals_updateLandingMarker(void) {
    VecSrcDst ray;
    CollisionStruct hit;
    BallModel* model;
    s32 index;
    u32 type;
    f32 height;
    f32 rot;

    BALL_MODELS[BALL_SLOT_LANDING_MARKER].visible = FALSE;
    BALL_MODELS[BALL_SLOT_LANDING_MARKER_FIELDER].visible = FALSE;
    if (g_Stats.replayInd) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        return;
    }
    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_NONE) {
        return;
    }
#if VERSION >= VERSION_JP // the demos have no wait after a plant lets go of the ball
    if (g_Ball.pauseBallMovementWhenInPlant || g_Ball.frameCountdownAfterLeavingPlant) {
#else
    if (g_Ball.pauseBallMovementWhenInPlant) {
#endif
        return;
    }
    if (g_Ball.deadBallReason) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE &&
        !TEAM_CONTROL_OPTIONS(g_GameLogic.teamFielding).dropSpot) {
        return;
    }
    if (g_GameLogic.sceneID != SCENE_ID_LIVE_BALL) {
        return;
    }
    if (g_FieldingLogic.liveBallReason) {
        return;
    }
    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        return;
    }
    if (g_Ball.maxYOfHit < 2.0f) {
        return;
    }
#if VERSION >= VERSION_JP // the demos hide the marker while the ball itself is invisible
    if (g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_PEACH || g_Ball.currentStarSwing2 == CAPTAIN_STAR_TYPE_DAISY) {
#else
    if (g_Batter.invisibleBallForPeachStarHit) {
#endif
        return;
    }
    if (g_Ball.warioWaluGarlicIsActive) {
        return;
    }

    if (g_FieldingLogic.fielderAtLandingSpotInd) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
            (g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING || g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING)) {
            index = BALL_SLOT_LANDING_MARKER;
        } else {
            index = BALL_SLOT_LANDING_MARKER_FIELDER;
        }
    } else {
        index = BALL_SLOT_LANDING_MARKER;
    }
    model = &BALL_MODELS[index];
    model->visible = TRUE;
    ray.src.x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
    ray.src.y = -1.0f;
    ray.src.z = g_Ball.physicsSubstruct.hitLandingSpotDistFromHome;
    ray.dst.x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
    ray.dst.y = 1.0f;
    ray.dst.z = g_Ball.physicsSubstruct.hitLandingSpotDistFromHome;
    type = checkCollision(&ray, &hit, 0, FALSE);
    if (type == BALL_COLLISION_TYPE_GRASS || type == BALL_COLLISION_TYPE_DIRT ||
        type == BALL_COLLISION_TYPE_ROUGH_TERRAIN || type == BALL_COLLISION_TYPE_WATER || type == 50) {
        model->pos.y = hit.position.y - 0.06f;
    } else {
        model->pos.y = -0.06f;
    }
    model->pos.x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
    model->pos.z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
    rot = model->rot.y;
    height = 30.0f - g_Ball.ballPosition.y;
    if (height < 1.0f) {
        height = 1.0f;
    }
    height *= 0.003f;
    model->rot.y = radianAngleReduction(rot + height);
    height = LinearInterpolateToNewRange(g_Ball.framesUntilBallHitsGround, 0.0f, 120.0f, landingMarkerScaleRange[0],
                                         landingMarkerScaleRange[1]);
    baseballCTRLSetScale(height, height, height, index);
}

// .text:0x00069184 size:0x15C mapped:0x806A8218
void battingGuide_update(void) {
    BallModel* model;

    if (g_Batter.trimmedBat == 1) {
        model = &BALL_MODELS[BALL_SLOT_BATTING_GUIDE_TRIMMED];
    } else {
        model = &BALL_MODELS[BALL_SLOT_BATTING_GUIDE];
    }
    model->visible = FALSE;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
            return;
        }
        if (g_Practice.practiceLevel != PRACTICE_LEVEL_FREE_BATTING && g_Practice.selectedPracticeType != PRACTICE_TYPE_BATTING) {
            return;
        }
    } else if (!g_Batter.easyBatting) {
        return;
    }
    if (g_Stats.replayInd) {
        return;
    }
    if (g_GameLogic.gameStatus != GAME_STATUS_DEFAULT && g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
        return;
    }
    if (g_GameLogic.sceneID != SCENE_ID_AT_BAT) {
        return;
    }
    model->visible = TRUE;
    if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
        model->pos.x = -g_Batter.boxPosition.x;
        model->rot.y = 3.1415927f;
    } else {
        model->pos.x = g_Batter.boxPosition.x;
        model->rot.y = 0.0f;
    }
    model->pos.z = g_Batter.boxPosition.z + battingGuideOffset[1];
    model->pos.y = battingGuideOffset[0];
}

// .text:0x0006916C size:0x18 mapped:0x806A8200
void ballVisuals_resetStarTypeAndTrail(void) {
    g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] = CAPTAIN_STAR_TYPE_NONE;
    g_MatchHudState[MATCH_HUD_BALL_TRAIL_ACTIVE] = 0;
}

// .text:0x000690FC size:0x70 mapped:0x806A8190
void hideBallModels(void) {
    BALL_MODELS[0].visible = FALSE;
    BALL_MODELS[BALL_SLOT_SHADOW].visible = FALSE;
    BALL_MODELS[BALL_SLOT_LANDING_MARKER].visible = FALSE;
    BALL_MODELS[BALL_SLOT_LANDING_MARKER_FIELDER].visible = FALSE;
    BALL_MODELS[BALL_SLOT_BATTING_GUIDE].visible = FALSE;
    BALL_MODELS[BALL_SLOT_BATTING_GUIDE_TRIMMED].visible = FALSE;
    BALL_MODELS[7].visible = FALSE;
    BALL_MODELS[8].visible = FALSE;
    BALL_MODELS[9].visible = FALSE;
    BALL_MODELS[10].visible = FALSE;
    BALL_MODELS[12].visible = FALSE;
    BALL_MODELS[13].visible = FALSE;
}

// .text:0x00068BB4 size:0x548 mapped:0x806A7C48
void ballSpinSetting(void) {
    if (g_System.animationsFrozen == 0 || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BOWSER ||
        g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BOWSERJR) {
        if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_IN_AIR) {
                    BALL_SPIN.yaw += 50;
                } else {
                    BALL_SPIN.yaw = 0;
                }
                BALL_SPIN.pitch = 0;
                BALL_SPIN.roll = 0;
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_YOSHI || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BIRDO) {
                BALL_SPIN.yaw += 300;
                BALL_SPIN.pitch += 100;
                BALL_SPIN.roll = 0;
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BOWSER || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BOWSERJR) {
                if (g_Pitcher.bulletPitchStageCode == BULLET_PITCH_STAGE_LOOPING) {
                    BALL_SPIN.yaw = radToShortAngle(3.1415927f + (6.2831855f - g_Pitcher.bulletPitchLoopAngleRadians));
                } else {
                    BALL_SPIN.yaw = 0;
                }
                BALL_SPIN.pitch = 0;
                BALL_SPIN.roll = 0;
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_DK || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_DIDDY) {
                BALL_SPIN.yaw = 0;
                BALL_SPIN.roll = 0;
                if (g_Pitcher.handedness) {
                    BALL_SPIN.pitch += 200;
                } else {
                    BALL_SPIN.pitch -= 200;
                }
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_PEACH || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_DAISY) {
                BALL_SPIN.yaw = 0;
                BALL_SPIN.pitch = 0;
                BALL_SPIN.roll = 0;
            } else {
                BALL_SPIN.yaw -= 600;
                BALL_SPIN.pitch = 0;
                BALL_SPIN.roll = 0;
            }
        } else if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
                if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                    BALL_SPIN.yaw += (s16)(400.0f * g_Ball.ballVelocity);
                } else {
                    BALL_SPIN.yaw -= (s16)(400.0f * g_Ball.ballVelocity);
                }
                BALL_SPIN.pitch = 0;
                BALL_SPIN.roll = 0;
            } else if (g_Ball.fielderWBallIndex >= 0) {
                BALL_SPIN.roll = 0;
                BALL_SPIN.pitch = 0;
                BALL_SPIN.yaw = 0;
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_YOSHI || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BIRDO) {
                BALL_SPIN.pitch = -(g_Ball.ballTravelAngle - ANGLE4K(90));
                BALL_SPIN.roll = 0;
                BALL_SPIN.yaw += (s16)(200.0f * g_Ball.ballVelocity);
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BOWSER || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_BOWSERJR) {
                BALL_SPIN.pitch = normalizeAngle(ANGLE4K(270) - g_Ball.Hit_HorizontalAngle);
                BALL_SPIN.yaw = 0;
                BALL_SPIN.roll = 0;
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_DK || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_DIDDY) {
                BALL_SPIN.yaw = 0;
                BALL_SPIN.roll = 0;
                if (g_Batter.batterHand != BATTING_HAND_RIGHT) {
                    BALL_SPIN.pitch -= 200;
                } else {
                    BALL_SPIN.pitch += 200;
                }
            } else if (g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_PEACH || g_MatchHudState[MATCH_HUD_BALL_STAR_TYPE] == CAPTAIN_STAR_TYPE_DAISY) {
                BALL_SPIN.yaw = 0;
                BALL_SPIN.pitch = 0;
                BALL_SPIN.roll = 0;
            } else {
                BALL_SPIN.roll = 0;
                BALL_SPIN.pitch = ANGLE4K(180) - g_Ball.ballTravelAngle;
                if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
                    BALL_SPIN.yaw += (s16)(400.0f * g_Ball.ballVelocity);
                } else if (g_Ball.ballState == BALL_STATE_THROWN && !g_Ball.thrownBallHasHitGround) {
                    BALL_SPIN.yaw += (s16)(800.0f * g_Ball.ballVelocity);
                } else {
                    BALL_SPIN.yaw -= (s16)(400.0f * g_Ball.ballVelocity);
                }
            }
        } else {
            BALL_SPIN.roll = 0;
            BALL_SPIN.pitch = 0;
            BALL_SPIN.yaw = 0;
        }
        BALL_SPIN.yaw = normalizeAngle(BALL_SPIN.yaw);
        BALL_SPIN.pitch = normalizeAngle(BALL_SPIN.pitch);
        BALL_SPIN.roll = normalizeAngle(BALL_SPIN.roll);
    }
}

// .text:0x000685F0 size:0x5C4 mapped:0x806A7684
void displayBallTrail(void) {
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT ||
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC ||
        g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
            stopBallTrail();
            return;
        }
        if (g_Practice.tutorialState == TUTORIAL_STATE_HANDING_OVER) {
            stopBallTrail();
            return;
        }
        if (g_Practice.pauseMenuActive != 0 &&
            (pauseControl.state == PRACTICE_PAUSE_STATE_PRACTICE_MENU || pauseControl.state == PRACTICE_PAUSE_STATE_CHARACTER_SELECT ||
             pauseControl.state == PRACTICE_PAUSE_STATE_NEXT_LEVEL)) {
            stopBallTrail();
            return;
        }
    }

    if (g_Ball.pitchHangtimeCounter == 1) {
        if (g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
            if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DK || g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_DIDDY) {
                setupBallTrailEffect(5, 45);
            } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_YOSHI ||
                       g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_BIRDO) {
                setupBallTrailEffect(6, 120);
            } else {
                stopBallTrail();
            }
        } else if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_NONE && g_Pitcher.ballHaloTrainInd_unused) {
            setupBallTrailEffect(10, 45);
        } else if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT) {
            setupBallTrailEffect(2, 45);
        } else if (g_Pitcher.ChargePitchType != CHARGE_PITCH_TYPE_NONE) {
            setupBallTrailEffect(1, 45);
        } else {
            setupBallTrailEffect(1, 45);
        }
    } else if (g_Ball.pitchHangtimeCounter >= 1 && g_Ball.framesSinceHit <= 0) {
        if (g_MatchHudState[MATCH_HUD_BALL_TRAIL_ACTIVE] && g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_NO_CONTACT) {
            stopBallTrail();
        }
    } else if (g_Ball.framesSinceHit == 1) {
        stopBallTrail();
    } else if (g_Ball.framesSinceHit == 2) {
        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
            if (g_Ball.bODQualifyingHitInd) {
                setupBallTrailEffect(3, 180);
            } else {
                stopBallTrail();
            }
        } else if (g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_NONE) {
            if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DK || g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_DIDDY) {
                setupBallTrailEffect(5, 90);
            } else if (g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_YOSHI ||
                       g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_BIRDO) {
                setupBallTrailEffect(7, 180);
            } else {
                stopBallTrail();
            }
        } else if (g_Batter.captainStarSwingActivated == CAPTAIN_STAR_TYPE_NONE &&
                   g_Batter.didNonCaptainStarSwingConnect) {
            setupBallTrailEffect(11, 90);
        } else if (g_Ball.inAirOrBefore2ndBounceOrLowBallEnergy) {
            setupBallTrailEffect(4, 90);
        } else {
            setupBallTrailEffect(3, 90);
        }
    } else if (g_Ball.framesSinceHit > 0) {
        if (g_MatchHudState[MATCH_HUD_BALL_TRAIL_ACTIVE]) {
            if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
                stopBallTrail();
            }
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
                if (g_Minigame.barrelBatter_scoreCalculatedInd) {
                    stopBallTrail();
                }
            } else if (g_Ball.timeSinceBallPickedUp == 0) {
                stopBallTrail();
            } else if (g_Ball.numFieldersWhoHandledBallDuringPlay == 1 && g_Ball.numberOfThrowsDuringPlay == 0) {
                stopBallTrail();
            } else if (0.0f == g_Ball.ballVelocity) {
                stopBallTrail();
            }
        }
        if (g_Ball.framesSinceThrowStarted == 1) {
            if (g_FieldingLogic.IsChemistryThrow) {
                displayChem_antiChemGraphics(g_Ball.fielderBeingThrownTo, FALSE);
                displayChem_antiChemGraphics(g_Ball.throwingFielder, FALSE);
                setupBallTrailEffect(8, 90);
            } else if (g_Ball.IsAntichemistryThrow) {
                displayChem_antiChemGraphics(g_Ball.fielderBeingThrownTo, TRUE);
                displayChem_antiChemGraphics(g_Ball.throwingFielder, TRUE);
                setupBallTrailEffect(9, 90);
            } else if (g_FieldingLogic.laserThrowInFlight) {
                setupBallTrailEffect(2, 90);
            } else if (g_FieldingLogic.smashThrowInd || g_FieldingLogic.throwSpeedType == THROW_SPEED_TYPE_BOOST_2) {
                setupBallTrailEffect(1, 90);
            }
        }
    }
}

// .text:0x00067EF0 size:0x700 mapped:0x806A6F84
s32 ballTrail_buildRibbon(VecRing* list, s32 capacity, Vec* positions, u32* colors, u32 color, f32 width,
               Vec* capPositions, u32* capColors, Vec* direction) {
    Mtx m;
    // [0..1]: the two most recent trail points (view space); [2..3]: the current segment's
    // endpoints projected to a common depth.
    Vec pts[4];
    Vec normals[2];
    s32 cur;
    s32 n;
    s32 visible;
    s32 i;
    s32 sign;
    f32 angle;
    u8 alpha = color & 0xFF;
    u8 firstAlpha;
    s32 fade;
    f32 oldNormalX;

    colors[0] = color;
    PSMTXCopy(getDrawCamera(0)->view, m);
    cur = 1;
    n = 0;
    vecRingPeekHead(list, &pts[0]);
    PSMTXMultVec(m, &pts[0], &pts[0]);
    while (vecRingPrev(list, &pts[cur])) {
        PSMTXMultVec(m, &pts[cur], &pts[cur]);
        if (pts[cur].z == pts[!cur].z) {
            memcpy(&pts[2], &pts[!cur], sizeof(Vec));
            memcpy(&pts[3], &pts[cur], sizeof(Vec));
        } else if (pts[!cur].z != 0.0f) {
            pts[2].x = pts[!cur].x * pts[cur].z / pts[!cur].z;
            pts[2].y = pts[!cur].y * pts[cur].z / pts[!cur].z;
            pts[2].z = pts[!cur].z;
            memcpy(&pts[3], &pts[cur], sizeof(Vec));
        } else {
            memcpy(&pts[2], &pts[!cur], sizeof(Vec));
            pts[3].x = pts[cur].x * pts[!cur].z / pts[cur].z;
            pts[3].y = pts[cur].y * pts[!cur].z / pts[cur].z;
            pts[3].z = pts[cur].z;
        }
        PSVECSubtract(&pts[2], &pts[3], &normals[0]);
        normals[0].z = 0.0f;
        if (PSVECMag(&normals[0])) {
            PSVECNormalize(&normals[0], &normals[1]);
            memcpy(&positions[n * 2], &pts[!cur], sizeof(Vec));
            PSVECScale(&normals[1], width, &positions[n * 2 + 1]);
            cur ^= 1;
            n++;
        }
    }
    memcpy(&positions[n * 2], &pts[!cur], sizeof(Vec));
    memcpy(&positions[n * 2 + 1], &pts[!cur], sizeof(Vec));
    colors[n] = 0xFFFFFF00;
    visible = n * alpha / 255;

    PSVECNormalize(&positions[1], &normals[0]);
    PSVECSubtract(&positions[0], &positions[2], &pts[0]);
    if (PSVECMag(&pts[0])) {
        PSVECNormalize(&pts[0], &pts[0]);
    }
    angle = acos(PSVECDotProduct(&pts[0], &normals[0]));
    normals[0].z = -normals[0].y;
    normals[0].y = normals[0].x;
    normals[0].x = normals[0].z;
    normals[0].z = 0.0f;

    color &= 0xFFFFFF00;
    for (i = 0; i < visible; i++) {
        memcpy(&pts[0], &positions[i * 2], sizeof(Vec));
        if (direction != NULL) {
            PSVECScale(direction, width * (visible - i) / visible, &normals[1]);
        } else {
            PSVECScale(&positions[i * 2 + 1], (f32)(visible - i) / visible, &normals[1]);
            normals[1].z = -normals[1].y;
            normals[1].y = normals[1].x;
            normals[1].x = normals[1].z;
            normals[1].z = 0.0f;
        }
        PSVECAdd(&pts[0], &normals[1], &positions[i * 2]);
        PSVECSubtract(&pts[0], &normals[1], &positions[i * 2 + 1]);
        colors[i] = color | (u8)(alpha * (visible - i) / visible);
    }

    if (positions[0].z >= positions[(visible - 1) * 2].z) {
        sign = -1;
    } else {
        sign = 1;
    }
    PSMTXRotAxisRad(m, &normals[0], angle * -sign);
    for (i = 0; i < 2; i++) {
        if (direction != NULL) {
            PSVECScale(direction, width, &normals[0]);
            oldNormalX = normals[0].x;
            normals[0].x = -normals[0].y;
            normals[0].y = oldNormalX;
        } else {
            PSVECSubtract(&positions[i], &positions[i + 2], &normals[0]);
            if (PSVECMag(&normals[0])) {
                PSVECNormalize(&normals[0], &normals[0]);
            } else {
                normals[0].y = 0.0f;
                normals[0].z = 0.0f;
                normals[0].x = 1.0f;
            }
            PSVECScale(&normals[0], width, &normals[0]);
        }
        PSMTXMultVec(m, &normals[0], &normals[0]);
        PSVECAdd(&positions[i], &normals[0], &capPositions[i]);
        memcpy(&capPositions[i + 2], &positions[i], sizeof(Vec));
        PSVECSubtract(&positions[i], &normals[0], &capPositions[i + 4]);
    }

    capColors[0] = colors[0];
    capColors[1] = colors[0];
    capColors[2] = colors[0];
    if (angle > 1.5707964f) {
        angle = 3.1415927f - angle;
    }
    angle /= 1.5707964f;
    firstAlpha = colors[0];
    capColors[1] &= 0xFFFFFF00;
    capColors[2] &= 0xFFFFFF00;
    fade = firstAlpha * angle;
    colors[0] &= 0xFFFFFF00;
    capColors[1] |= (u8)fade;
    capColors[2] |= (u8)fade;
    firstAlpha = firstAlpha - fade;
    colors[0] |= firstAlpha;
    memset(&positions[visible * 2], 0, (capacity - visible) * (2 * sizeof(Vec)));
    memset(&colors[visible], 0, (capacity - visible) * sizeof(u32));
    DCStoreRangeNoSync(positions, capacity * 2 * sizeof(Vec));
    DCStoreRangeNoSync(colors, capacity * sizeof(u32));
    DCStoreRangeNoSync(capPositions, 6 * sizeof(Vec));
    DCStoreRangeNoSync(capColors, 6 * sizeof(u32));
    return sign;
}

// .text:0x00067C34 size:0x2BC mapped:0x806A6CC8
void ballTrail_draw(void* arg) {
    TrailDrawRecord* rec = arg;
    Mtx mtx = {
        { 1.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f },
    };
    int i;

    setScissorAndProjection(0);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_INDEX8);
    GXSetVtxDesc(GX_VA_CLR0, GX_INDEX8);
    GXSetVtxDesc(GX_VA_TEX0, GX_INDEX8);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 14);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEXCOORD0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumIndStages(0);
    GXSetTevDirect(GX_TEVSTAGE0);
    if (ballTrailTexture != NULL) {
        ballTrailTexture->wrapT = 0;
        SetDisplayStateTexture(ballTrailTexture, 0, 0);
    }
    if (ballTrailTexture != NULL) {
        GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    } else {
        GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    }
    GXSetZCompLoc(GX_FALSE);
    GXInvalidateVtxCache();
    for (i = 0; i < 2; i++) {
        GXSetArray(GX_VA_POS, rec->meshes[i]->positions, sizeof(Vec));
        GXSetArray(GX_VA_CLR0, rec->meshes[i]->colors, sizeof(u32));
        GXSetArray(GX_VA_TEX0, rec->meshes[i]->texCoords, sizeof(ballTrailTexCoords[0]));
        GXCallDisplayList(rec->meshes[i]->displayList, rec->meshes[i]->displayListSize);
    }
}

// .text:0x00067A48 size:0x1EC mapped:0x806A6ADC
void ballTrail_recordAndQueueDraw(void) {
    Vec cur;
    Vec last;
    BOOL push;
    TrailDrawNode* node;

    if (ballTrailAlpha > 0.0f) {
        if (g_System.animationsFrozen == 0) {
            push = TRUE;
            if (g_Ball.fielderActionOccuring) {
                cur.x = g_Ball.fielderActionCatchCoords.x;
                cur.y = -g_Ball.fielderActionCatchCoords.y;
                cur.z = g_Ball.fielderActionCatchCoords.z;
            } else {
                cur.x = g_Ball.ballPosition.x;
                cur.y = -g_Ball.ballPosition.y;
                cur.z = g_Ball.ballPosition.z;
            }
            if (ballTrailPositions.count != 0) {
                vecRingPeekTail(&ballTrailPositions, &last);
                if (memcmp(&cur, &last, sizeof(Vec)) == 0) {
                    push = FALSE;
                }
            }
            if (push) {
                vecRingPush(&ballTrailPositions, &cur);
            }
        }
        if (ballTrailPositions.count >= 2) {
            node = (TrailDrawNode*)insertSceneTask(ballTrail_update, 1000);
            if (ballTrailType == 6 || ballTrailType == 7) {
                node->direction = &node->directionStorage;
                node->directionStorage.x = 1.0f;
                node->directionStorage.y = 0.0f;
                node->directionStorage.z = 0.0f;
            } else {
                node->direction = NULL;
            }
            addDrawCallback(0, (void*)&ballTrailDrawRecords[drawBufferIndex]);
            if (g_System.animationsFrozen == 0) {
                if (ballTrailFramesUntilFade != 0) {
                    ballTrailFramesUntilFade -= ballTrailFramesUntilFade > 0;
                } else if (--ballTrailFadeFramesLeft != 0) {
                    ballTrailAlpha -= ballTrailFadeStep;
                } else {
                    ballTrailAlpha = 0.0f;
                }
            }
        }
    }
}

// .text:0x000678B8 size:0x190 mapped:0x806A694C
void ballTrail_update(void) {
    s32 idx = drawBufferIndex;
    s32 dir;

    dir = (ballTrail_buildRibbon(&ballTrailPositions, BALL_TRAIL_MAX_POINTS, ballTrailRibbonPositions[idx], ballTrailRibbonColors[idx],
                      (u32)ballTrailAlpha | 0xFFFFFF00, ballTrailStyles[ballTrailType].width,
                      ballTrailCapPositions[idx], ballTrailCapColors[idx], ((TrailDrawNode*)currentDrawingItem)->direction) +
           1) >> 1;
    ballTrailMeshes[drawBufferIndex][0].positions = ballTrailRibbonPositions[drawBufferIndex];
    ballTrailMeshes[drawBufferIndex][0].texCoords = ballTrailTexCoords;
    ballTrailMeshes[drawBufferIndex][0].colors = ballTrailRibbonColors[drawBufferIndex];
    ballTrailMeshes[drawBufferIndex][1].positions = ballTrailCapPositions[drawBufferIndex];
    ballTrailMeshes[drawBufferIndex][1].texCoords = ballTrailTexCoords;
    ballTrailMeshes[drawBufferIndex][1].colors = ballTrailCapColors[drawBufferIndex];
    ballTrailMeshes[drawBufferIndex][1].displayListSize = sizeof(ballTrailCapDisplayList);
    ballTrailMeshes[drawBufferIndex][1].displayList = ballTrailCapDisplayList;
    if (dir) {
        ballTrailMeshes[drawBufferIndex][0].displayListSize = sizeof(ballTrailStripReversed);
        ballTrailDrawRecords[drawBufferIndex].meshes[0] = &ballTrailMeshes[drawBufferIndex][1];
        ballTrailMeshes[drawBufferIndex][0].displayList = ballTrailStripReversed;
        ballTrailDrawRecords[drawBufferIndex].meshes[1] = &ballTrailMeshes[drawBufferIndex][0];
    } else {
        ballTrailMeshes[drawBufferIndex][0].displayListSize = sizeof(ballTrailStrip);
        ballTrailMeshes[drawBufferIndex][0].displayList = ballTrailStrip;
        ballTrailDrawRecords[drawBufferIndex].meshes[0] = &ballTrailMeshes[drawBufferIndex][0];
        ballTrailDrawRecords[drawBufferIndex].meshes[1] = &ballTrailMeshes[drawBufferIndex][1];
    }
    removeCurrentDrawingItem();
}

static inline void buildTrailStrip(void) {
    u8* dl;
    u8* start;
    int i;

    ballTrailStrip[0] = GX_TRIANGLESTRIP;
    start = dl = ballTrailStrip;
    dl[1] = 0;
    dl[2] = 120;
    dl[3] = 0;
    dl[4] = 0;
    dl[5] = 2;
    dl[6] = 1;
    dl[7] = 0;
    dl[8] = 3;
    dl += 9;

    i = 1;
    do {
        *dl++ = i * 2;
        *dl++ = i;
        *dl++ = 6 - (i & 1) * 2;
        *dl++ = i * 2 + 1;
        *dl++ = i;
        *dl++ = 7 - (i & 1) * 2;
    } while (++i < BALL_TRAIL_MAX_POINTS);
    DCStoreRangeNoSync(start, dl - start);
}

// .text:0x00067620 size:0x298 mapped:0x806A66B4
void setupBallTrailEffect(int type, u16 duration) {
    u8* dst;
    u8* src;
    int i;

    ballTrailType = type;
    if (type == 10) {
        ballTrailStyles[type].texture =
            &((TextureHeader*)g_SceneEffects.texture)->records[starTrailTextureByCharID[g_Pitcher.charID] + 0x21];
    } else if (type == 11) {
        ballTrailStyles[type].texture =
            &((TextureHeader*)g_SceneEffects.texture)->records[starTrailTextureByCharID[g_Batter.charID] + 0x21];
    }
    ballTrailAlpha = 255.0f;
    if (duration == 0) {
        ballTrailFramesUntilFade = -1;
        ballTrailFadeStep = 0.0f;
    } else if (ballTrailStyles[type].texture != NULL) {
        ballTrailFramesUntilFade = duration - 8;
        ballTrailFadeFramesLeft = 8;
        ballTrailFadeStep = 31.875f;
    } else {
        ballTrailFramesUntilFade = 0;
        ballTrailFadeFramesLeft = duration;
        ballTrailFadeStep = 255.0f / ballTrailFadeFramesLeft;
    }
    ballTrailTexture = (TextureBody*)ballTrailStyles[type].texture;
    vecRingInit(&ballTrailPositions, ballTrailPositionStorage, ballTrailStyles[type].length);

    buildTrailStrip();
    src = ballTrailStrip;
    memcpy(ballTrailStripReversed, src, 3);
    dst = ballTrailStripReversed;
    src += 3;
    dst += 0x16B;
    i = 120;
    while (i-- != 0) {
        dst -= 3;
        memcpy(dst, src, 3);
        src += 3;
    }
    DCStoreRangeNoSync(ballTrailStripReversed, 0x16B);
    g_MatchHudState[MATCH_HUD_BALL_TRAIL_ACTIVE] = 1;
}

// .text:0x000675B8 size:0x68 mapped:0x806A664C
void ballTrail_startFade(u16 frames) {
    if (frames == 0) {
        stopBallTrail();
    } else {
        ballTrailFadeStep = ballTrailAlpha / frames;
        ballTrailFramesUntilFade = frames;
    }
}

// .text:0x0006750C size:0xAC mapped:0x806A65A0
void ballTrail_initTextures(TextureHeader* textures) {
    int i;

    for (i = 1; i < BALL_TRAIL_STYLE_COUNT; i++) {
        ballTrailStyles[i].texture = &textures->records[(s32)ballTrailStyles[i].texture];
        if (0.0f == ballTrailStyles[i].widthRatio) {
            ballTrailStyles[i].widthRatio = 1.0f;
        } else {
            ballTrailStyles[i].widthRatio = ballTrailStyles[i].widthRatio / ballTrailStyles[i].width;
        }
        ballTrailStyles[i].length = ballTrailStyles[i].length * 60 / 100;
        if (ballTrailStyles[i].length < 2) {
            ballTrailStyles[i].length = 2;
        }
    }
    lbl_3_bss_169C = 0;
}
