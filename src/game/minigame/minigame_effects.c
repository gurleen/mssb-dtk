#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_minigameEffects
#include "game/minigame/minigame_effects.h"
#include "game/hud/match_hud_state.h"
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/minigame/star_dash.h"
#include "game/minigame/piranha_panic.h"
#include "game/minigame/minigame_models.h"
#include "game/math/game_math.h"
#include "game/sound/m_sound.h"
#include "game/stadium/stadium_framework.h"
#include "game/stadium/sta_c2.h"
#include "game/minigame/minigame_hud.h"
#include "main/effects/dust.h"
#include "main/effects/particle_effects.h"
#include "main/model/model.h"
#include "main/graphics/camera_projection.h"
#include "main/graphics/sprt.h"
#include "C3/control.h"
#include "Dolphin/gx.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/mtx.h"
#include "Dolphin/mtxext.h"
#include "Dolphin/vec.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "stl/stdlib.h"
#include "stl/math.h"
#include "HugeAnimStruct.h"
#include "game/minigame/minigame_framework.h"
#include "game/minigame/minigame_tables.h"
#include "game/animation/scene_fx.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
#include "main/graphics/screen_size.h"

#define MG_PLAYER_COUNT 4
/* Spark group index of the star itself; 0..3 are the players. */
#define SD_STAR_SPARK_INDEX 4
/* Star dash sparks: 90 particles in 5 groups of 18 (kinds 1 to 5). */
#define SD_SPARKS_PER_GROUP 18
/* Points per MGTrailNode (pts[7]). */
#define MG_TRAIL_POINTS_PER_NODE 7
/* Barrel batter explosion: the first 3 particles are flashes, the rest are embers. */
#define BARREL_EXPLOSION_FLASH_COUNT 3
#define BARREL_EXPLOSION_EMBER_COUNT 40


static f32 chainChomp_trailOffsets[2] = {0.45f, -0.4f};

static ParticleBurstParams spitTrailBurstParams[3] = {
    { 0, 21, 2, 240000, 0, 0, 4, 2, 120000, 90000, 0, 155, 500000, 1000000, -500000, 500000, -256, 0, -28000, 1 },
    { 0, 7, 4, 78000, 60000, 50000, 12, 6, 109000, 101000, 0, 60, 4500000, 9500000, -1000000, 4500000, -256, 0, 0, 0 },
    { 0, 18, 0, 90000, 120000, 10000, 20, 10, 103000, 105999, 0, 60, 10000000, 18000000, 1000000, -1000000, 1010580480, 0, 0, 0 },
};

static MGFireballParams spitTrailFireballParams = {
    0, 20, 8, 0, 250000, 50000, 550000, 0, 0, { 12, 13, 14, 15, 16, 17, 18, 19 },
};

static s16 playerFireTexIndices[4][2] = { { 11, 10 }, { 15, 14 }, { 17, 16 }, { 13, 12 } };

static ParticleBurstParams fielderHitFireParams0 = { 0, 10, 3, 100000, 30000, 10000, 12, 8, 110000, 50000, 0, 60, 4500000, 20000000, 0, 2000000, -256, 0, 75000, 0 };

static ParticleBurstParams fielderHitFireParams1 = { 0, 10, 5, 18000, 20000, 60000, 12, 6, 109000, 101000, 0, 60, 4500000, 9400000, -1000000, 4500000, -256, 0, 75000, 0 };

static ParticleBurstParams fielderHitFireParams2 = { 0, 18, 1, 60000, 10000, 50000, 30, 8, 104000, 106000, 0, 90, 12800000, 10000000, 1000000, 6000000, 1010580480, 0, 75000, 0 };

static ParticleBurstParams* fielderHitFireParams[3] = { &fielderHitFireParams0, &fielderHitFireParams1, &fielderHitFireParams2 };

static u8 minigameFxPad[0xC] = { 0 };

static s32 fielderHitFireOffsets_ByChar[NUM_CHOOSABLE_CHARACTERS][3] = { { 0 } };

static u32 spitTrailPlayerColors[4] = { 0xFF0000FF, 65535, 0xFFFF00FF, 0x00FF00FF };

static f32 spitTrailNear = -0.4f;
static f32 spitTrailFar = 6.0f;

u16 minigameQuadTexCoords[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };

f32 starDash_fireBarTrailNear = -0.2f;

f32 starDash_fireBarTrailFar = 3.0f;

Vec bobOmbFuseSpark_offset = { 0.087f, -0.757f, 0.001f };

s32 bobOmbFuseSpark_params[7] = { 3, 32, 0, 35000, 0, 255, 32 };

// Kinds of a chain chomp item sparkle particle (MGParticle.kind). Other effects reuse kind values for other things.
// FLASH: a big burst that grows and fades in 16 frames. GLOW: a smaller, slower glow for 32 frames, placed after a flash ends.
typedef enum _CHAIN_CHOMP_SPARKLE_KIND {
    CHAIN_CHOMP_SPARKLE_FLASH = 1,
    CHAIN_CHOMP_SPARKLE_GLOW = 2,
    CHAIN_CHOMP_SPARKLE_FLY = 3
} CHAIN_CHOMP_SPARKLE_KIND;

// Kinds of a wall ball note burst particle (MGParticle.kind).
typedef enum _WALL_BALL_BURST_KIND {
    WALL_BALL_BURST_NOTE = 1,
    WALL_BALL_BURST_BOUNCE = 2
} WALL_BALL_BURST_KIND;

static s32 chainChomp_itemSparkleParams[4] = { 16, 0, 255, 28 };

static s32 chainChomp_itemSparkleLayer1Params[4] = { 0, 150000, 0, 16 };

static s32 chainChomp_itemSparkleLayer2Params[4] = { 0, 15000, 0, 32 };

static s32 chainChomp_itemSparkleFlyParams[4] = { 100000, 100000, 10000, 64 };

static f32 chainChomp_itemSparkleScoreCorners[8] = { -0.75f, 0.7f, 0.75f, 0.7f, -0.75f, -0.7f, 0.75f, -0.7f };

s32 wallBall_noteBlockBurstParams[22] = { 2, 32, 0, 50000, 0, 255, 32, 15, 9, 150, 40000, 70000, 30000, 80000, 4400, 50000, 12000, 15000, 0, 104719, 60, 29 };

s32 starDash_sparkParams[9] = { 2, 90, 200000, 100000, 0, 0, 255, 36, 30 };

u8 starDash_sparkBoneNodes[0x18] = { 4, 5, 6, 7, 8, 16, 17, 18, 19, 20, 22, 23, 24, 25, 26, 28, 29, 30, 31, 32, 33, 34, 35, 0 };

s32 starDash_dustParams[12] = { 2, 6, 40, 100000, 50000, 0, 255, 127, 0, 40000, 440, 31 };

s32 barrelBatter_explosionParams[20] = { 6, 5, 645, 5, 0, 600000, 800000, 0, 255, 0, 2, 0, 200000, 300000, 0, 255, 0, 20, 20, 32 };

Vec chainChomp_launchFlashOffset = { 3.7f, -9.3f, 0.0f };

s32 chainChomp_launchFlashParams[11] = { 7, 1, 8, 5, 0, 1000000, 1200000, 0, 255, 0, 33 };

s32 wallBall_wallHitPuffParams[15] = { 8, 5, 30, 5, 0, 250000, 400000, 255, 255, 255, 0, 80, 0, 100000, 34 };

s32 wallBall_wallHitDarkPuffParams[15] = { 8, 16, 30, 15, 250000, 375000, 500000, 0, 0, 0, 255, 127, 0, 100000, 34 };

f32 barrelBatter_machineSparkPath[9] = { 2.035f, -5.718f, 1.014f, 1.793f, -4.523f, 0.914f, 1.29f, -4.119f, 0.815f };

s32 barrelBatter_machineSparkParams[7] = { 3, 16, 100, 0, 30000, 0, 255 };

s32 barrelBatter_releaseRingParams[15] = { 8, 6, 60, 30000, 5, 0, 100000, 40000, 50000, 0, 220, 0, 30000, 15000, 36 };

s32 minigameWinnerStars_params[8] = { 100, 5000, 1200000, 15000, 15000, 0, 60, 37 };

s32 piranhaPanic_bombExplosionParams[25] = { 6, 30, 4, 5, 0, 250000, 350000, 0, 255, 0, 5, 20, 7, 2, 0, 250000, 350000, 0, 120, 0, 0,
    DEMO_VALUE(0x3F0043, 0x410045), DEMO_VALUE(0x4B0047, 0x4D0049), DEMO_VALUE(0x3D0000, 0x3F0000), 0 };

static u8 lbl_3_bss_B894[0x124];
static u8 lbl_3_bss_B890[4];
static Vec minigameWinnerStars_quadVerts[4];
static s8 minigameWinnerStars_slots[MG_PLAYER_COUNT];
static u8 lbl_3_bss_B858;
static MGTexRecord* minigameTrail_lastTex;
static MGTrailEffect* minigameTrail_effect;

/* MSL's fabs is an inline function rather than the bare __fabs intrinsic that stl/math.h maps it to;
 * the by-value parameter changes float register allocation, so this file uses the function form. */
static inline f64 mgFabs(f64 x) {
    return __fabs(x);
}

/* Start of each particle kind's 10-entry block in piranhaPanic_bombExplosionParams. */
enum {
    MG_BOMB_PARAMS_BURST = 0, /* kind 1 */
    MG_BOMB_PARAMS_RING = 10  /* kind 2 */
};

/* Kinds of a piranha panic bomb explosion particle (MGParticle.kind). */
enum {
    MG_BOMB_PARTICLE_BURST = 1,
    MG_BOMB_PARTICLE_RING = 2
};

static inline s32 mgBombParamsRow(MGParticle* p) {
    return p->kind == MG_BOMB_PARTICLE_BURST ? MG_BOMB_PARAMS_BURST : MG_BOMB_PARAMS_RING;
}

static inline void mgInitFollowParticle(MGFollowParticle* p) {
    Vec rot;

    rot.x = 57.29578f * p->rot->x;
    rot.y = 57.29578f * p->rot->y;
    rot.z = 57.29578f * p->rot->z;
    bobOmbFuseSpark_placeParticle((MGParticle*)p, p->pos, &rot);
}

static inline void mgInitHitParticle(MGParticle* p) {
    Vec rot;

    rot.x = 57.29578f * shortAngleToRad(g_Ball.matchFramesAndBallAngle.ballSpinAngle.yaw);
    rot.y = 57.29578f * shortAngleToRad(g_Ball.matchFramesAndBallAngle.ballSpinAngle.pitch);
    rot.z = 57.29578f * shortAngleToRad(g_Ball.matchFramesAndBallAngle.ballSpinAngle.roll);
    bobOmbFuseSpark_placeParticle(p, (Vec*)&g_Ball.ballPosition, &rot);
}

/* Entry `slot` of the texture-id table at the pointer stored in g_MatchHudState[table]: each id selects a
 * 0x20-byte texture record following the table header. */
#define MG_TEX_RECORD(table, slot) \
    ((u8*)*(u8**)&g_MatchHudState[table] + 4 + *(u16*)((u8*)*(u8**)&g_MatchHudState[table] + 0x20 + (slot)*0x20) * 0x20)


// .text:0x157DB8 size:0x70
// Spawns the trail effect that follows the chomp; it lives for `duration` frames.
void chainChomp_spawnTrailEffect(s32 duration) {
    MGEffect* effect = allocParticleEffect(chainChomp_updateTrailEffect, PARTICLE_PRIORITY_DEFAULT, 0, 1, TRUE, 0x16);

    if (effect != NULL) {
        effect->frame = 0;
        effect->duration = duration;
        effect->particles->texIndex = 0;
        *(u32*)&effect->particles->colorR = 0xFFFFFFFF; // RGBA white
    }
}

// .text:0x157AC4 size:0x2F4
int chainChomp_updateTrailEffect(MGEffect* effect) {
    MGParticle* p = effect->particles;
    Vec offset = { 2.775f, -6.975f, 0.0f };
    Mtx rot;
    f32 scale;

    PSMTXRotRad(rot, 'Y', shortAngleToRad(g_Minigame.ccs.chompYaw));
    PSMTXMultVec(rot, &offset, &offset);
    scale = chainChomp_trailScale(effect->frame);
    p->sizeY = scale;
    p->sizeX = scale;
    p->origin.x = g_Minigame.ccs.chompPos.x + offset.x + p->sizeX * chainChomp_trailOffsets[0];
    p->origin.y = g_Minigame.ccs.chompPos.y + offset.y + p->sizeY * chainChomp_trailOffsets[1];
    p->origin.z = g_Minigame.ccs.chompPos.z + offset.z;
    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(effect->particles, *(s32*)&g_MatchHudState[0x64]);
    if (g_System.animationsFrozen == 0) {
        effect->frame++;
    }
#if VERSION >= VERSION_JP // the demos don't end the effect when the minigame stops
    if (g_Minigame.minigameInactiveInd != 0) {
        return TRUE;
    }
#endif
    return effect->frame == effect->duration && g_GameLogic.gameStatus != GAME_STATUS_MVP_END_GAME;
}

// .text:0x15791C size:0x1A8
f32 chainChomp_trailScale(s32 frame) {
    s32 cycles = (frame + 0x30) / 0x78;
    s32 phase = (frame + 0x30) % 0x78;
    f32 c;
    f32 scale;

    if (phase >= 0x30) {
        c = cos(3.1415927f * (1.0f + ((f32)phase - 48.0f) / 72.0f));
    } else {
        c = cos(3.1415927f * ((f32)phase / 48.0f));
    }
    scale = c / 2.0f;
    scale += 0.5f;
    if (cycles != 0) {
        u8 status = g_GameLogic.gameStatus;

        if (status != GAME_STATUS_MVP_END_GAME && status != GAME_STATUS_MINIGAME_POST_MENU && status != GAME_STATUS_0x24 &&
            status != GAME_STATUS_0x26) {
            scale += 0.5f * ((f32)frame - 72.0f) / 120.0f;
        }
    }
    return 4.0f * scale;
}

// .text:0x1578F8 size:0x24
void chainChomp_stopTrailEffect(void) {
    freeParticleGroupsOfType(0x16);
}

// .text:0x15767C size:0x27C
BOOL piranhaPanic_updateSpitTrailEffect(MGTrailEffect* effect) {
    Vec target;
    Vec dir;
    Vec toTarget;
    PPProjectile* obj;
    Vec* point;
    s16* ids;
    u32 i;
    u8 done;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_PIRANHA_PANIC &&
        minigameTrail_effect->done == FALSE) {
        for (i = 0; i < PP_PROJECTILE_COUNT; i++) {
            obj = &g_Minigame.pP_projectiles[i];
            if (obj->state != 0) {
                target.x = obj->pos.x;
                target.y = -obj->pos.y;
                target.z = obj->pos.z;
                point = minigameTrail_getPoint(i);
                PSVECSubtract(point, &target, &dir);
                if (PSVECMag(&dir)) {
                    spitTrailBurstParams[0].texture = spitTrailBurstParams[1].texture =
                        spitTrailBurstParams[2].texture = *(void**)&g_MatchHudState[0x6C];
                    spitTrailFireballParams.texture = g_SceneEffects.texture;
                    if (obj->targetPlayer <= MINIGAME_PLAYER_COUNT - 1 && obj->targetPlayer >= 0) {
                        ids = playerFireTexIndices[obj->targetPlayer];
                        spitTrailBurstParams[0].texIndex = ids[0];
                        spitTrailBurstParams[1].texIndex = ids[1];
                        spawnFireball(&target, &dir, &spitTrailFireballParams);
                        if (g_System.animationsFrozen == 0) {
                            spawnParticleBurst(&target, &dir, &spitTrailBurstParams[1], 0x29);
                            spawnParticleBurst(&target, &dir, &spitTrailBurstParams[2], 0x29);
                            PSVECNormalize(&dir, &dir);
                            PSVECSubtract(&target, point, &toTarget);
                            spawnAlignedParticleBurst(&target, &dir, &toTarget, &spitTrailBurstParams[0], 0x29);
                        }
                    }
                }
            }
        }
        minigameTrail_lastTex = NULL;
    }
    done = minigameTrail_effect->done;
    if (done) {
        minigameTrail_effect = NULL;
    }
    return done;
}

// .text:0x1575F0 size:0x8C
Vec* minigameTrail_getPoint(u32 index) {
    MGTrailNode* node;

    if (minigameTrail_effect != NULL) {
        node = minigameTrail_effect->nodes;
        while (index >= MG_TRAIL_POINTS_PER_NODE) {
            node = node->next;
            index -= MG_TRAIL_POINTS_PER_NODE;
        }
        return &node->pts[index];
    }
    return NULL;
}

// .text:0x157588 size:0x68
void minigameTrail_alloc(int count) {
    minigameTrail_effect = allocParticleEffect(piranhaPanic_updateSpitTrailEffect, PARTICLE_PRIORITY_DEFAULT, 0, (count + MG_TRAIL_POINTS_PER_NODE - 1) / MG_TRAIL_POINTS_PER_NODE, TRUE, 0x28);
    minigameTrail_effect->done = FALSE;
}

// .text:0x157570 size:0x18
void minigameTrail_finish(void) {
    minigameTrail_effect->done = TRUE;
}

// .text:0x1573AC size:0x1C4
void piranhaPanic_emitFielderHitFire(AnimObject* actor) {
    Vec offset;
    Vec dir;
    Mtx mtx;
    Control ctrl;
    s32 texIndex;
    void* texture;

    offset.x = fielderHitFireOffsets_ByChar[actor->charId][0] / 100000.0f;
    offset.y = fielderHitFireOffsets_ByChar[actor->charId][1] / 100000.0f;
    offset.z = fielderHitFireOffsets_ByChar[actor->charId][2] / 100000.0f;
    getAnimationCollisionOffset(actor->actorSlot, 4, &offset);
    ctrl.type = 0;
    CTRLSetRotation(&ctrl, actor->rotation.x, actor->rotation.y, actor->rotation.z);
    CTRLBuildMatrix(&ctrl, mtx);
    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = 1.0f;
    PSMTXMultVec(mtx, &dir, &dir);
    texture = *(void**)&g_MatchHudState[0x6C];
    fielderHitFireParams[2]->texture = texture;
    fielderHitFireParams[1]->texture = texture;
    fielderHitFireParams[0]->texture = texture;
    texIndex = playerFireTexIndices[actor->objIndex][1];
    fielderHitFireParams[1]->texIndex = texIndex;
    fielderHitFireParams[0]->texIndex = texIndex;
    spawnParticleBurst(&offset, &dir, fielderHitFireParams[0], 0x29);
    spawnParticleBurst(&offset, &dir, fielderHitFireParams[1], 0x29);
    spawnParticleBurst(&offset, &dir, fielderHitFireParams[2], 0x29);
}

// .text:0x15730C size:0xA0
void minigameTrail_setPoint(u32 index, f32 x, f32 y, f32 z) {
    Vec* point = minigameTrail_getPoint(index);

    if (point == NULL) {
        return;
    }
    point->x = x;
    point->y = y;
    point->z = z;
}

// .text:0x156D04 size:0x608
void piranhaPanic_drawSpitTrail(u32 index, f32 x, f32 y, f32 z) {
    Vec quad[4];
    Mtx44 proj;
    Vec screen;
    Vec step;
    Vec trail;
    Vec dir;
    Vec* point;
    f32 inv;
    f32 angle;
    f32 sizeScale;
    f32 g;
    f32 h;
    f32 zoom;
    u32* color;
    s32 i;
    PPProjectile* projectile = &g_Minigame.pP_projectiles[index];

    color = &spitTrailPlayerColors[projectile->targetPlayer];
    zoom = getCameraByMode(0)->zoom;
    inv = 1.0f / zoom;
    selectSpriteRenderState(0xD);
    point = minigameTrail_getPoint(index);
    if (point != NULL) {
        C_MTXFrustum(proj, -FRUSTUM_HALF_HEIGHT * inv, FRUSTUM_HALF_HEIGHT * inv, 0.25f * inv, -0.25f * inv, 1.0f, 512.0f);
        GXSetProjection(proj, GX_PERSPECTIVE);
        PSMTXMultVec(getDrawCamera(0)->view, point, &screen);
        point->x = x;
        point->y = y;
        point->z = z;
        PSMTXMultVec(getDrawCamera(0)->view, point, &trail);
        PSVECSubtract(&screen, &trail, &screen);
        dir = screen;
        angle = (f64)(rand() % 15000) / 1000.0;
        angle = 0.017453292f * angle;
        angle *= (f32)(-(rand() % 2 * 2) + 1);
        screen.x = dir.x * cosf_kludge(angle) + dir.y * -sinf_kludge(angle);
        screen.y = dir.x * sinf_kludge(angle) + dir.y * cosf_kludge(angle);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
        GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
        sizeScale = (f32)((f64)(1000 + rand() % 500) / 1000.0);
        i = 7;
        do {
            switch (i) {
            case 0:
            case 4:
            case 7:
                PSVECScale(&screen, sizeScale * (spitTrailNear + (f32)i * (spitTrailFar - spitTrailNear) / 7.0f),
                           &step);
                PSVECAdd(&trail, &step, &step);
                if (i >= 4) {
                    g = (f32)(7 - i) / 4.0f + 1.0f;
                } else {
                    g = 2.0f;
                }
                h = sizeScale * (g / 2.0f);
                quad[0].x = step.x - h;
                quad[0].y = step.y - h;
                quad[0].z = step.z;
                quad[1].x = step.x - h;
                quad[1].y = step.y + h;
                quad[1].z = step.z;
                quad[2].x = step.x + h;
                quad[2].y = step.y + h;
                quad[2].z = step.z;
                quad[3].x = step.x + h;
                quad[3].y = step.y - h;
                quad[3].z = step.z;
                GXSetBlendMode(GX_BM_SUBTRACT, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
                if (lbl_3_bss_B858 != 0) {
                    minigameTrail_drawQuad(quad, -1, (MGTexRecord*)MG_TEX_RECORD(0x68, 0));
                }
                if (i >= 4) {
                    g = (f32)(7 - i) / 4.0f + 1.0f;
                } else {
                    g = 2.0f;
                }
                h = sizeScale * (g / 2.0f);
                quad[0].x = step.x - h;
                quad[0].y = step.y - h;
                quad[1].x = step.x - h;
                quad[1].y = step.y + h;
                quad[2].x = step.x + h;
                quad[2].y = step.y + h;
                quad[3].x = step.x + h;
                quad[3].y = step.y - h;
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
                minigameTrail_drawQuad(quad, *color, (MGTexRecord*)MG_TEX_RECORD(0x6C, i + 10));
                break;
            }
        } while (i-- != 0);
    }
}

// .text:0x156970 size:0x394
void minigameTrail_drawQuad(Vec* positions, u32 color, MGTexRecord* tex) {
    MGQuadVertex verts[4];
    Mtx identity;
    GXTexObj texObj;
    GXTlutObj tlutObj;
    int i;

    PSMTXIdentity(identity);
    for (i = 0; i < 4; i++) {
        memcpy(&verts[i].pos, &positions[i], sizeof(Vec));
        verts[i].color = color;
        memcpy(&verts[i].s, minigameQuadTexCoords[i], 4);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    if (minigameTrail_lastTex != tex) {
        if (tex->tlut != NULL) {
            GXInitTexObjCI(&texObj, tex->image, tex->width, tex->height, tex->format, GX_CLAMP, GX_CLAMP, GX_FALSE, 0);
            GXInitTlutObj(&tlutObj, tex->tlut, tex->tlutFormat, tex->tlutEntries);
            GXLoadTlut(&tlutObj, 0);
        } else {
            GXInitTexObj(&texObj, tex->image, tex->width, tex->height, tex->format, GX_CLAMP, GX_CLAMP, GX_FALSE);
        }
        GXInitTexObjLOD(&texObj, GX_LINEAR, GX_LINEAR, tex->minLod, tex->maxLod, tex->lodBias, GX_FALSE, GX_FALSE, GX_ANISO_1);
        GXLoadTexObj(&texObj, GX_TEXMAP0);
        minigameTrail_lastTex = tex;
    }
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(verts[i].pos.x, verts[i].pos.y, verts[i].pos.z);
        GXColor1u32(verts[i].color);
        GXTexCoord2f32(verts[i].s, verts[i].t);
    }
}

// .text:0x156548 size:0x428
void starDash_drawFireBarTrail(u32 index, f32 x, f32 y, f32 z) {
    Vec quad[4];
    Mtx44 proj;
    Vec screen;
    Vec step;
    Vec trail;
    Vec* point;
    f32 inv;
    f32 g;
    f32 h;
    s32 i;

    inv = 1.0f / getCameraByMode(0)->zoom;
    selectSpriteRenderState(0xD);
    point = minigameTrail_getPoint(index);
    if (point != NULL) {
        C_MTXFrustum(proj, -FRUSTUM_HALF_HEIGHT * inv, FRUSTUM_HALF_HEIGHT * inv, 0.25f * inv, -0.25f * inv, 1.0f, 512.0f);
        setCurrentSpriteProjection(proj, 0);
        PSMTXMultVec(getDrawCamera(0)->view, point, &screen);
        point->x = x;
        point->y = y;
        point->z = z;
        PSMTXMultVec(getDrawCamera(0)->view, point, &trail);
        PSVECSubtract(&screen, &trail, &screen);
        setTextRenderingMode(2);
        i = 7;
        do {
            switch (i) {
            case 0:
            case 4:
            case 7:
                PSVECScale(&screen, starDash_fireBarTrailNear + (f32)i * (starDash_fireBarTrailFar - starDash_fireBarTrailNear) / 7.0f, &step);
                PSVECAdd(&trail, &step, &step);
                if (i >= 4) {
                    g = 0.5f * (f32)(7 - i) / 4.0f + 0.5f;
                } else {
                    g = 1.0f;
                }
                h = g / 2.0f;
                quad[0].x = step.x - h;
                quad[0].y = step.y - h;
                quad[1].x = step.x - h;
                quad[1].y = step.y + h;
                quad[2].x = step.x + h;
                quad[2].y = step.y + h;
                quad[3].x = step.x + h;
                quad[3].y = step.y - h;
                quad[0].z = step.z;
                quad[1].z = step.z;
                quad[2].z = step.z;
                quad[3].z = step.z;
                setTextRenderingMode(3);
                drawTexturedSpriteQuad(quad, -1, (void*)MG_TEX_RECORD(0x68, 0));
                if (i >= 4) {
                    g = 0.5f * (f32)(7 - i) / 4.0f + 0.5f;
                } else {
                    g = 1.0f;
                }
                h = g / 2.0f;
                quad[0].x = step.x - h;
                quad[0].y = step.y - h;
                quad[1].x = step.x - h;
                quad[1].y = step.y + h;
                quad[2].x = step.x + h;
                quad[2].y = step.y + h;
                quad[3].x = step.x + h;
                quad[3].y = step.y - h;
                setTextRenderingMode(2);
                drawTexturedSpriteQuad(quad, -1, (void*)MG_TEX_RECORD(0x68, i + 1));
                break;
            }
        } while (i-- != 0);
    }
}

// .text:0x156218 size:0x330
void bobOmbFuseSpark_startAtPitch(void) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        bobOmbFuseSpark_spawnAtPitch();
    }
}

// .text:0x155F08 size:0x310
void bobOmbFuseSpark_spawnAtPitch(void) {
    MGEffect* effect = allocParticleEffect(bobOmbFuseSpark_updateAtPitch, PARTICLE_PRIORITY_DEFAULT, 0, bobOmbFuseSpark_params[1], TRUE, 0x1B);

    if (effect != NULL) {
        bobOmbFuseSpark_initAtPitch(effect);
    }
}

// .text:0x155C28 size:0x2E0
void bobOmbFuseSpark_initAtPitch(MGEffect* effect) {
    MGParticle* p = effect->particles;
    u32 i = 0;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    do {
        p->delay = (u8)i;
        i++;
        p->texIndex = bobOmbFuseSpark_params[0];
        p->_4E = 0;
        if (p->delay == 0) {
            mgInitHitParticle(p);
        }
        p = p->next;
    } while (p != NULL);
}

// .text:0x1559E4 size:0x244
void bobOmbFuseSpark_placeParticle(MGParticle* p, Vec* base, Vec* rot) {
    Control ctrl;
    Mtx mtx;
    Vec offset;
    Vec scale;

    p->life = bobOmbFuseSpark_params[6];
    ctrl.type = 0;
    CTRLSetRotation(&ctrl, rot->x, rot->y, rot->z);
    CTRLBuildMatrix(&ctrl, mtx);
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY) {
        scale = bobOmbFuseSpark_offset;
    } else {
        PSVECScale(&bobOmbFuseSpark_offset, 1.5f, &scale);
    }
    offset.x = scale.x + 1.5 * ((rand() % 40 - 20) / 100.0);
    offset.y = scale.y;
    offset.z = scale.z + 1.5 * ((rand() % 40 - 20) / 100.0);
    PSMTXMultVec(mtx, &offset, &offset);
    offset.x += base->x;
    offset.y -= mgFabs(base->y);
    offset.z += base->z;
    p->origin.x = offset.x;
    p->origin.y = offset.y;
    p->origin.z = offset.z;
    p->sizeY = p->sizeX = (f32)bobOmbFuseSpark_params[2];
    p->alpha = bobOmbFuseSpark_params[4];
}

// .text:0x1552AC size:0x738
int bobOmbFuseSpark_updateAtPitch(MGEffect* effect) {
    MGParticle* p;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
    do {
        if (p->delay != 0) {
            p->delay--;
            if (p->delay == 0) {
                mgInitHitParticle(p);
            }
        } else if (p->life != 0) {
            s32 alpha;

            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, effect->texture);
            if (bobOmbFuseSpark_params[6] / p->life < 2) {
                alpha = p->alpha;
                alpha += bobOmbFuseSpark_params[5] / (bobOmbFuseSpark_params[6] / 2);
                if (alpha > bobOmbFuseSpark_params[5]) {
                    alpha = bobOmbFuseSpark_params[5];
                }
                p->alpha = alpha;
                p->sizeX += ((f32)bobOmbFuseSpark_params[3] / 100000.0f) / (f32)(bobOmbFuseSpark_params[6] / 2);
                p->sizeY = p->sizeX;
            } else {
                alpha = p->alpha;
                alpha -= bobOmbFuseSpark_params[5] / (bobOmbFuseSpark_params[6] / 2);
                if (alpha < bobOmbFuseSpark_params[4]) {
                    alpha = bobOmbFuseSpark_params[4];
                }
                p->alpha = alpha;
                p->sizeX -= ((f32)bobOmbFuseSpark_params[3] / 100000.0f) / (f32)(bobOmbFuseSpark_params[6] / 2);
                p->sizeY = p->sizeX;
            }
            p->colorR = p->colorG = p->colorB = (u8)(255.0f * ((f32)p->alpha / 255.0f));
            p->life--;
        }
        if (p->life == 0 && p->delay <= 0) {
            mgInitHitParticle(p);
        }
        p = p->next;
    } while (p != NULL);
    return 0;
}

// .text:0x155288 size:0x24
void bobOmbFuseSpark_stopAtPitch(void) {
    freeParticleGroupsOfType(0x1B);
}

// .text:0x155264 size:0x24
void bobOmbFuseSpark_stopAtPitch2(void) {
    freeParticleGroupsOfType(0x1B);
}

// .text:0x15521C size:0x48
void bobOmbFuseSpark_spawnFollow(s16 id, Vec* pos, Vec* rot) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES || pos == NULL || rot == NULL) {
        return;
    }
    bobOmbFuseSpark_spawnFollowEffect(id, pos, rot);
}

// .text:0x154C7C size:0x5A0
void bobOmbFuseSpark_spawnFollowEffect(s16 id, Vec* pos, Vec* rot) {
    MGEffect* existing = findParticleGroup(0, 0x27);
    MGEffect* fresh;
    u8 scratch[0x60];

    if (existing != NULL) {
        fresh = (MGEffect*)allocParticleNodes(scratch, bobOmbFuseSpark_params[1], 1);
        if (fresh != NULL) {
            MGParticle* tail;

            bobOmbFuseSpark_initFollow(fresh, id, pos, rot);
            tail = existing->particles;
            if (tail != NULL) {
                while (tail->next != NULL) {
                    tail = tail->next;
                }
                tail->next = fresh->particles;
            } else {
                existing->particles = fresh->particles;
            }
            existing->count += fresh->count;
        }
    } else {
        fresh = allocParticleEffect(bobOmbFuseSpark_updateFollow, PARTICLE_PRIORITY_DEFAULT, 0, bobOmbFuseSpark_params[1], TRUE, 0x27);
        if (fresh != NULL) {
            bobOmbFuseSpark_initFollow(fresh, id, pos, rot);
        }
    }
}

// .text:0x1549F0 size:0x28C
void bobOmbFuseSpark_initFollow(MGEffect* effect, s16 id, Vec* pos, Vec* rot) {
    MGFollowParticle* p = (MGFollowParticle*)effect->particles;
    u32 i = 0;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    do {
        p->id = id;
        p->pos = pos;
        p->rot = rot;
        p->delay = (u8)i;
        i++;
        p->texIndex = bobOmbFuseSpark_params[0];
        p->_4E = 0;
        if (p->delay == 0) {
            bobOmbFuseSpark_placeParticle((MGParticle*)p, pos, rot);
        }
        p = (MGFollowParticle*)p->next;
    } while (p != NULL);
}

// .text:0x1542F4 size:0x6FC
int bobOmbFuseSpark_updateFollow(MGEffect* effect) {
    MGFollowParticle* p;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    if (effect->particles == NULL) {
        return 0;
    }
    p = (MGFollowParticle*)(effect->particles = sortParticleList(effect->particles, effect->count));
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
    do {
        if (p->delay != 0) {
            p->delay--;
            if (p->delay == 0) {
                mgInitFollowParticle(p);
            }
        } else if (p->life != 0) {
            s32 alpha;

            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, effect->texture);
            if (bobOmbFuseSpark_params[6] / p->life < 2) {
                alpha = p->alpha;
                alpha += bobOmbFuseSpark_params[5] / (bobOmbFuseSpark_params[6] / 2);
                if (alpha > bobOmbFuseSpark_params[5]) {
                    alpha = bobOmbFuseSpark_params[5];
                }
                p->alpha = alpha;
                p->sizeX += 3.0f * (((f32)bobOmbFuseSpark_params[3] / 100000.0f) / (f32)(bobOmbFuseSpark_params[6] / 2));
                p->sizeY = p->sizeX;
            } else {
                alpha = p->alpha;
                alpha -= bobOmbFuseSpark_params[5] / (bobOmbFuseSpark_params[6] / 2);
                if (alpha < bobOmbFuseSpark_params[4]) {
                    alpha = bobOmbFuseSpark_params[4];
                }
                p->alpha = alpha;
                p->sizeX -= 3.0f * (((f32)bobOmbFuseSpark_params[3] / 100000.0f) / (f32)(bobOmbFuseSpark_params[6] / 2));
                p->sizeY = p->sizeX;
            }
            p->colorR = p->colorG = p->colorB = (u8)(255.0f * ((f32)p->alpha / 255.0f));
            p->life--;
        }
        if (p->life == 0 && p->delay <= 0) {
            mgInitFollowParticle(p);
        }
        p = (MGFollowParticle*)p->next;
    } while (p != NULL);
    return 0;
}

// .text:0x154238 size:0xBC
void bobOmbFuseSpark_removeFollow(s16 id) {
    MGEffect* effect = findParticleGroup(0, 0x27);
    MGParticle* p;
    MGParticle** link;
    MGParticle* removedHead;
    MGParticle* removedTail;

    if (effect != NULL) {
        p = effect->particles;
        link = &effect->particles;
        removedTail = NULL;
        removedHead = NULL;
        do {
            if (((MGFollowParticle*)p)->id == id) {
                *link = p->next;
                if (removedTail != NULL) {
                    removedTail->next = p;
                } else {
                    removedHead = p;
                }
                p->next = NULL;
                removedTail = p;
                effect->count--;
            } else {
                link = &p->next;
            }
            p = *link;
        } while (p != NULL);
        if (removedHead != NULL) {
            freeParticleList(removedHead);
        }
    }
}

// .text:0x154214 size:0x24
void bobOmbFuseSpark_stopFollow(void) {
    freeParticleGroupsOfType(0x27);
}

// .text:0x1541C4 size:0x50
void chainChomp_spawnItemSparkle(u8 kind, u8 mode, Vec* pos) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT &&
        pos != NULL) {
        chainChomp_spawnItemSparkleEffect(kind, mode, pos);
    }
}

// .text:0x1540E4 size:0xE0
void chainChomp_spawnItemSparkleEffect(u8 kind, u8 mode, Vec* pos) {
    MGEffect* effect = findParticleGroup(0, 0x1C);
    MGParticle* p;
    if (effect != NULL) {
        chainChomp_initItemSparkleParticles(effect, kind, mode, pos);
    } else {
        effect = allocParticleEffect(chainChomp_updateItemSparkles, PARTICLE_PRIORITY_DEFAULT, 0, chainChomp_itemSparkleParams[0] * 15, TRUE, 0x1C);
        if (effect != NULL) {
            p = effect->particles;
            do {
                p->life = 0;
                p->kind = 0;
                p->item = 0xFF;
                p = p->next;
            } while (p != NULL);
            chainChomp_initItemSparkleParticles(effect, kind, mode, pos);
            memset(lbl_3_bss_B894, 0, 0xF);
        }
    }
}

// .text:0x153F8C size:0x158
void chainChomp_initItemSparkleParticles(MGEffect* effect, u8 kind, u8 mode, Vec* pos) {
    u8 notFirst;
    MGParticle* p = effect->particles;
    u32 i = 0;
    u8 index;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    do {
        if (p->life == 0) {
            index = i;
            notFirst = (index != 0);
            chainChomp_initItemSparkleParticle(p, pos, kind, mode, index);
            chainChomp_placeItemSparkleLayer(p, notFirst + 1);
            i++;
        }
        p = p->next;
    } while (p != NULL && (u8)i < chainChomp_itemSparkleParams[0]);
}

// .text:0x153E8C size:0x100
void chainChomp_initItemSparkleParticle(MGParticle* p, Vec* pos, u8 kind, u8 mode, u8 index) {
    f32 scale;

    p->delay = (index != 0) * chainChomp_itemSparkleLayer1Params[3] + index * chainChomp_itemSparkleParams[3] / chainChomp_itemSparkleParams[0];
    p->texIndex = (mode == 4);
    p->_4E = 0;
    p->item = kind;
    p->colorR = p->colorG = p->colorB = 0xFF;
    p->alpha = chainChomp_itemSparkleParams[1];
    p->itemPos.x = pos->x;
    if (p->texIndex != 0) {
        scale = mm_GetItemScale(2);
    } else {
        scale = mm_GetItemScale(0);
    }
    p->itemPos.y = -pos->y - 0.1435f * scale;
    p->itemPos.z = pos->z;
    p->addsPoints = 0;
    p->scoreCorner = 0;
}

static const Vec sFwdAxis = { 0.0f, 0.0f, -1.0f };

// .text:0x1536A8 size:0x7E4
void chainChomp_placeItemSparkleLayer(MGParticle* p, u8 kind) {
    switch (kind) {
    case CHAIN_CHOMP_SPARKLE_FLASH:
        chainChomp_initItemSparkleLayer1(p);
        break;
    case CHAIN_CHOMP_SPARKLE_GLOW:
        chainChomp_initItemSparkleLayer2(p);
        break;
    case CHAIN_CHOMP_SPARKLE_FLY:
        chainChomp_initItemSparkleFly(p);
        break;
    }
}

// .text:0x1534C0 size:0x1E8
void chainChomp_initItemSparkleLayer1(MGParticle* p) {
    chainChomp_placeItemSparkle(p, FALSE);
    p->sizeX = p->sizeY = (f32)chainChomp_itemSparkleLayer1Params[0];
    p->kind = CHAIN_CHOMP_SPARKLE_FLASH;
    p->life = chainChomp_itemSparkleLayer1Params[3];
    p->velX = p->velZ = 0.0f;
    p->velY = ((f32)chainChomp_itemSparkleLayer1Params[2] / 100000.0f);
}

// .text:0x1531A4 size:0x31C
void chainChomp_initItemSparkleLayer2(MGParticle* p) {
    chainChomp_placeItemSparkle(p, TRUE);
    p->sizeX = p->sizeY = (f32)chainChomp_itemSparkleLayer2Params[0];
    p->kind = CHAIN_CHOMP_SPARKLE_GLOW;
    p->life = chainChomp_itemSparkleLayer2Params[3];
    p->velX = p->velZ = 0.0f;
    p->velY = ((f32)chainChomp_itemSparkleLayer2Params[2] / 100000.0f);
}

// .text:0x152AB4 size:0x6F0
void chainChomp_flyItemSparklesToScore(u8 id, u8 flag) {
    MGEffect* effect;
    MGParticle* p;
    u32 count = 0;
    camera_803c639c_s* cam;
    Vec rotated;
    Vec dir;
    Vec view;
    Vec world;
    f32 angle;
    f32 k;
    f32 frameScale = FRAME_SCALE;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
        effect = findParticleGroup(0, 0x1C);
        if (effect != NULL) {
            p = effect->particles;
            do {
                if (p->item == id && p->life != 0) {
                    p->delay = 0;
                    p->item = 0xFF;
                    chainChomp_placeItemSparkle(p, TRUE);
                    cam = getDrawCamera(getCurrentDrawView());
                    world.x = p->origin.x;
                    world.y = p->origin.y;
                    world.z = p->origin.z;
                    PSMTXMultVec(cam->view, &world, &view);
                    rotated.z = 0.0f;
                    rotated.y = 0.0f;
                    rotated.x = 0.0f;
                    PSVECSubtract(&rotated, &cam->eye, &rotated);
                    p->eyeDistance = PSVECMag(&rotated);
                    PSMTX44MultVec(cam->proj, &view, &view);
                    view.z = -1.0f;
                    p->origin.x = view.x;
                    p->origin.y = view.y;
                    p->origin.z = view.z;
                    p->sizeX = p->sizeY = (f32)chainChomp_itemSparkleFlyParams[0] / 100000.0f;
                    world.x = world.y = p->sizeX;
                    world.z = p->eyeDistance;
                    PSMTX44MultVec(cam->proj, &world, &view);
                    p->sizeX = view.x * (p->texIndex != 0 ? 1.5 : 1.0);
                    p->sizeY = view.y * (p->texIndex != 0 ? 1.5 : 1.0);
                    p->kind = CHAIN_CHOMP_SPARKLE_FLY;
                    p->life = chainChomp_itemSparkleFlyParams[3];
                    angle = 0.017453292f * (f32)(90.0 * (2.0 * ((f32)rand() / 32767.0f - 0.5)));
                    dir.x = chainChomp_itemSparkleScoreCorners[flag * 2] - p->origin.x;
                    dir.y = chainChomp_itemSparkleScoreCorners[flag * 2 + 1] - p->origin.y;
                    dir.z = 0.0f;
                    if (PSVECMag(&dir) >= 1.0) {
                        k = 1.0f;
                    } else {
                        k = 1.0f / (PSVECMag(&dir) / 2.0f);
                    }
                    PSVECNormalize(&dir, &dir);
                    dir.x *= -1.0f;
                    dir.y *= -1.0f;
                    rotated.x = dir.x * cosf_kludge(angle) + -dir.y * sinf_kludge(angle);
                    rotated.y = dir.x * sinf_kludge(angle) + dir.y * cosf_kludge(angle);
                    rotated.z = 0.0f;
                    PSVECScale(&rotated, ((f32)chainChomp_itemSparkleFlyParams[2] / 100000.0f) * k, &rotated);
                    rotated.z = p->eyeDistance;
                    PSMTX44MultVec(cam->proj, &rotated, &rotated);
                    rotated.z = 0.0f;
                    p->velX = rotated.x;
                    p->velY = rotated.y;
                    p->velZ = rotated.z;
                    SCALE_VEC_TO_FRAME((Vec*)&p->velX, frameScale);
                    p->alpha = 0xFF;
                    p->scoreCorner = flag;
                    p->addsPoints = (count == 0);
                    count++;
                }
                p = p->next;
            } while (p != NULL);
        }
    }
}

// .text:0x152794 size:0x320
void chainChomp_initItemSparkleFly(MGParticle* p) {
    chainChomp_placeItemSparkle(p, TRUE);
    p->sizeX = p->sizeY = (f32)chainChomp_itemSparkleFlyParams[0];
    p->kind = CHAIN_CHOMP_SPARKLE_FLY;
    p->life = chainChomp_itemSparkleFlyParams[3];
    p->velX = p->velZ = 0.0f;
    p->velY = -((f32)chainChomp_itemSparkleFlyParams[2] / 100000.0f);
}

// .text:0x1524E8 size:0x2AC
void chainChomp_placeItemSparkle(MGParticle* p, u8 randomize) {
    camera_803c639c_s* cam = getDrawCamera(getCurrentDrawView());
    f32 scale;
    Mtx rotMtx;
    Vec v;
    Vec dir;
    Vec rotAxis;
    f32 angle;

    if (p->texIndex != 0) {
        scale = mm_GetItemScale(2);
    } else {
        scale = mm_GetItemScale(0);
    }
    {
        Vec axis = sFwdAxis;

        v.x = 0.0f;
        v.y = 0.0f;
        v.z = -0.354f * scale;
        if (randomize != 0) {
            v.x = v.x + scale * ((rand() % 50 - 25) / 100.0);
            v.y = v.y + scale * ((rand() % 50 - 25) / 100.0);
            v.z = v.z + scale * ((rand() % 50 - 25) / 100.0);
        }
        PSVECSubtract(&cam->eye, &p->itemPos, &dir);
        PSVECNormalize(&dir, &dir);
        angle = acos(PSVECDotProduct(&axis, &dir));
        PSVECCrossProduct(&axis, &dir, &rotAxis);
        if (PSVECMag(&rotAxis) == 0.0f) {
            rotAxis.x = 0.0f;
            rotAxis.y = -1.0f;
            rotAxis.z = 0.0f;
        }
        PSMTXRotAxisRad(rotMtx, &rotAxis, angle);
        PSMTXMultVec(rotMtx, &v, &v);
        p->origin.x = p->itemPos.x + v.x;
        p->origin.y = p->itemPos.y + v.y;
        p->origin.z = p->itemPos.z + v.z;
    }
}

// .text:0x151F2C size:0x5BC
int chainChomp_updateItemSparkles(MGEffect* effect) {
    MGParticle* p;
    f32 scale;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    if (p->kind != CHAIN_CHOMP_SPARKLE_FLY) {
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    } else {
        GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    }
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    do {
        if (p->delay <= 0 && p->life != 0) {
            if (p->texIndex != 0) {
                scale = mm_GetItemScale(2);
            } else {
                scale = mm_GetItemScale(0);
            }
            switch (p->kind) {
            case CHAIN_CHOMP_SPARKLE_FLASH:
                chainChomp_updateItemSparkleLayer1(effect, p);
                break;
            case CHAIN_CHOMP_SPARKLE_GLOW:
                chainChomp_updateItemSparkleLayer2(effect, p);
                break;
            case CHAIN_CHOMP_SPARKLE_FLY:
                chainChomp_updateItemSparkleFly(effect, p);
                break;
            }
        } else if (p->delay != 0) {
            p->delay--;
        }
        if (p->life == 0 && (p->kind == CHAIN_CHOMP_SPARKLE_FLASH || p->kind == CHAIN_CHOMP_SPARKLE_GLOW)) {
            chainChomp_placeItemSparkleLayer(p, CHAIN_CHOMP_SPARKLE_GLOW);
        }
        p = p->next;
    } while (p != NULL);
    return 0;
}

// .text:0x151D6C size:0x1C0
void chainChomp_updateItemSparkleLayer1(MGEffect* effect, MGParticle* p) {
    s32 duration;
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;
    f32 scale;

    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, effect->texture);
    if (p->texIndex != 0) {
        scale = mm_GetItemScale(2);
    } else {
        scale = mm_GetItemScale(0);
    }
    duration = chainChomp_itemSparkleLayer1Params[3];
    alpha = p->alpha;
    if (duration / p->life < 2) {
        alphaStep = chainChomp_itemSparkleParams[2] / (duration / 2);
        sizeStep = (f32)chainChomp_itemSparkleLayer1Params[1] * scale / 100000.0f / (f32)(duration / 2);
    } else {
        alphaStep = -chainChomp_itemSparkleParams[2] / (duration / 2);
        sizeStep = -((f32)chainChomp_itemSparkleLayer1Params[1] * scale / 100000.0f) / (f32)(duration / 2);
    }
    alpha = alpha + alphaStep;
    if (alpha < 0) {
        alpha = 0;
    } else if (alpha > 0xFF) {
        alpha = 0xFF;
    }
    p->alpha = alpha;
    p->sizeX += sizeStep;
    p->sizeY = p->sizeX;
    PSVECAdd(&p->origin, (Vec*)&p->velX, &p->origin);
    p->life--;
}

// .text:0x151BAC size:0x1C0
void chainChomp_updateItemSparkleLayer2(MGEffect* effect, MGParticle* p) {
    s32 duration;
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;
    f32 scale;

    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, effect->texture);
    if (p->texIndex != 0) {
        scale = mm_GetItemScale(2);
    } else {
        scale = mm_GetItemScale(0);
    }
    duration = chainChomp_itemSparkleLayer2Params[3];
    alpha = p->alpha;
    if (duration / p->life < 2) {
        alphaStep = chainChomp_itemSparkleParams[2] / (duration / 2);
        sizeStep = (f32)chainChomp_itemSparkleLayer2Params[1] * scale / 100000.0f / (f32)(duration / 2);
    } else {
        alphaStep = -chainChomp_itemSparkleParams[2] / (duration / 2);
        sizeStep = -((f32)chainChomp_itemSparkleLayer2Params[1] * scale / 100000.0f) / (f32)(duration / 2);
    }
    alpha = alpha + alphaStep;
    if (alpha < 0) {
        alpha = 0;
    } else if (alpha > 0xFF) {
        alpha = 0xFF;
    }
    p->alpha = alpha;
    p->sizeX += sizeStep;
    p->sizeY = p->sizeX;
    PSVECAdd(&p->origin, (Vec*)&p->velX, &p->origin);
    p->life--;
}

// .text:0x1519F8 size:0x1B4
void chainChomp_updateItemSparkleFly(MGEffect* effect, MGParticle* p) {
    Vec dir;
    Vec unit;
    Vec target;
    f32 dist;
    f32 frameScale = FRAME_SCALE;

    chainChomp_drawItemSparkleOnHud(p, effect);
    if (g_System.animationsFrozen == 0) {
        PSVECAdd(&p->origin, (Vec*)&p->velX, &p->origin);
        memcpy(&dir, &p->origin, sizeof(Vec));
        dir.x = chainChomp_itemSparkleScoreCorners[p->scoreCorner * 2] - dir.x;
        dir.y = chainChomp_itemSparkleScoreCorners[p->scoreCorner * 2 + 1] - dir.y;
        dir.z = 0.0f;
        PSVECNormalize(&dir, &unit);
        dist = PSVECMag(&dir);
        PSVECScale(&unit, SCALE_TO_FRAME(0.0015f * (1.0f / (dist * dist)), frameScale), &dir);
        PSVECAdd((Vec*)&p->velX, &dir, (Vec*)&p->velX);
        target.x = chainChomp_itemSparkleScoreCorners[p->scoreCorner * 2];
        target.y = chainChomp_itemSparkleScoreCorners[p->scoreCorner * 2 + 1];
        target.z = 0.0f;
        PSVECNormalize(&target, &target);
        if (PSVECDotProduct(&unit, &target) < 0.0f || !dist) {
            p->life = 0;
        }
        if (p->life == 0 && p->addsPoints != 0) {
            minigameHudCcsAddGemPoints(p->scoreCorner, p->texIndex == 1);
            p->addsPoints = 0;
        }
    }
}

// .text:0x1517D0 size:0x228
void chainChomp_drawItemSparkleOnHud(MGParticle* p, MGEffect* effect) {
    Mtx mtx;
    Mtx44 proj;
    f32 corner[4][3];
    f32 halfW = p->sizeX / 2.0f;
    f32 halfH = p->sizeY / 2.0f;
    f32 uv[4][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
    int i;

    corner[0][0] = -halfW;
    corner[0][1] = -halfH;
    corner[1][0] = halfW;
    corner[1][1] = -halfH;
    corner[2][0] = halfW;
    corner[2][1] = halfH;
    corner[3][0] = -halfW;
    corner[3][1] = halfH;
    corner[3][2] = 0.0f;
    corner[2][2] = 0.0f;
    corner[1][2] = 0.0f;
    corner[0][2] = 0.0f;
    PSMTXIdentity(mtx);
    PSMTX44Identity(proj);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(proj, GX_PERSPECTIVE);
    loadParticleTexture((void*)effect->texture, p->texIndex, 0, 0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(p->origin.x + corner[i][0], p->origin.y + corner[i][1], -1.0f);
        GXColor1u32(BE32(*(u32*)&p->colorR));
        GXTexCoord2f32(uv[p->_4E + i][0], uv[p->_4E + i][1]);
    }
    GXLoadPosMtxImm(getCameraByMode(0)->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(getCameraByMode(0)->proj, GX_PERSPECTIVE);
}

// .text:0x151798 size:0x38
void chainChomp_stopItemSparkles(void) {
    memset(lbl_3_bss_B894, 0, 0xF);
    freeParticleGroupsOfType(0x1C);
}

// .text:0x151760 size:0x38
void chainChomp_stopItemSparkles2(void) {
    memset(lbl_3_bss_B894, 0, 0xF);
    freeParticleGroupsOfType(0x1C);
}

// .text:0x151710 size:0x50
void wallBall_spawnNoteBlockBurst(MGWeatherCtx* ctx, Vec* pos) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL &&
        ctx != NULL) {
        wallBall_spawnNoteBlockBurstEffect(ctx, pos);
    }
}

// .text:0x151694 size:0x7C
void wallBall_spawnNoteBlockBurstEffect(MGWeatherCtx* ctx, Vec* pos) {
    MGWeatherEffect* effect =
        allocParticleEffect(wallBall_updateNoteBlockBurst, PARTICLE_PRIORITY_DEFAULT, 0, wallBall_noteBlockBurstParams[1] + wallBall_noteBlockBurstParams[9], TRUE, 0x1D);

    if (effect != NULL) {
        wallBall_initNoteBlockBurst(effect, ctx, pos);
    }
}

// .text:0x151204 size:0x490
void wallBall_initNoteBlockBurst(MGWeatherEffect* effect, MGWeatherCtx* ctx, Vec* pos) {
    MGParticle* p;
    u32 snowCount = 0;
    u32 rainCount = 0;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    effect->ctx = ctx;
    memcpy(&effect->pos, pos, sizeof(Vec));
    p = effect->particles;
    do {
        if (snowCount < wallBall_noteBlockBurstParams[1]) {
            p->delay = ++snowCount;
            p->texIndex = wallBall_noteBlockBurstParams[0];
            p->kind = WALL_BALL_BURST_NOTE;
            p->life = wallBall_noteBlockBurstParams[6];
            if (p->delay == 0) {
                wallBall_placeNoteParticle(effect, p);
            }
        } else {
            p->delay = rainCount++;
            p->texIndex = wallBall_noteBlockBurstParams[8];
            p->kind = WALL_BALL_BURST_BOUNCE;
            wallBall_placeBounceParticle(effect, p);
        }
        p->_4E = 0;
        p = p->next;
    } while (p != NULL);
}

// .text:0x151068 size:0x19C
void wallBall_placeNoteParticle(MGWeatherEffect* effect, MGParticle* p) {
    Mtx mtx;
    MGActor* actor;
    Vec pos;

    p->life = wallBall_noteBlockBurstParams[6];
    actor = effect->ctx->list->actors[wallBall_noteBlockBurstParams[7]];
    PSMTXIdentity(mtx);
    pos.x = actor->mtx[0][3];
    pos.y = actor->mtx[1][3];
    pos.z = actor->mtx[2][3];
    pos.x += (rand() % 100 - 50) / 100.0;
    pos.y += (rand() % 150 - 75) / 100.0;
    p->origin.x = pos.x;
    p->origin.y = pos.y;
    p->origin.z = pos.z;
    p->sizeY = p->sizeX = (f32)wallBall_noteBlockBurstParams[2];
    p->alpha = wallBall_noteBlockBurstParams[4];
}

// .text:0x150D84 size:0x2E4
void wallBall_placeBounceParticle(MGWeatherEffect* effect, MGParticle* p) {
    s32* range;
    f32 angle;
    f32 speed;

    p->life = wallBall_noteBlockBurstParams[20];
    p->origin.x = effect->pos.x;
    p->origin.y = -effect->pos.y;
    p->origin.z = effect->pos.z;
    range = &wallBall_noteBlockBurstParams[10];
    p->sizeX = p->sizeY = (range[0] + rand() % (range[1] - range[0])) / 100000.0f;
    range = &wallBall_noteBlockBurstParams[12];
    p->velY = (range[0] + rand() % (range[1] - range[0])) / 100000.0f;
    angle = (rand() % 36000) / 100.0;
    angle = 0.017453292f * angle;
    range = &wallBall_noteBlockBurstParams[16];
    speed = (range[0] + rand() % (range[1] - range[0])) / 100000.0f;
    p->velX = speed * cosf_kludge(angle);
    p->velZ = speed * sinf_kludge(angle);
    range = &wallBall_noteBlockBurstParams[18];
    p->bounceAngle = 57.29578f * ((range[0] + rand() % (range[1] - range[0])) / 100000.0f);
    p->bounceAngle *= (rand() % 2) * -2 + 1;
    p->colorR = p->colorG = p->colorB = p->alpha = 0xFF;
}

// .text:0x150940 size:0x444
BOOL wallBall_updateNoteBlockBurst(MGEffect* base) {
    MGWeatherEffect* effect = (MGWeatherEffect*)base;
    MGParticle* p;

    if (g_System.animationsFrozen != 0) {
        return FALSE;
    }
    if (effect->ctx->active == 0) {
        return FALSE;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    do {
        if (p->life != 0) {
            if (p->kind == WALL_BALL_BURST_NOTE) {
                wallBall_updateNoteParticle(effect, p);
            } else if (p->kind == WALL_BALL_BURST_BOUNCE) {
                wallBall_updateBounceParticle(effect, p);
            }
        }
        p = p->next;
    } while (p != NULL);
    return FALSE;
}

// .text:0x1504EC size:0x454
void wallBall_updateNoteParticle(MGWeatherEffect* effect, MGParticle* p) {
    s32 duration;
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;

    if (p->delay != 0) {
        p->delay--;
        if (p->delay == 0) {
            wallBall_placeNoteParticle(effect, p);
        }
        return;
    }
    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, effect->texture);
    duration = wallBall_noteBlockBurstParams[6];
    alpha = p->alpha;
    if (duration / p->life < 2) {
        sizeStep = (f32)wallBall_noteBlockBurstParams[3] / 100000.0f / (f32)(duration / 2);
        alphaStep = wallBall_noteBlockBurstParams[5] / (duration / 2);
    } else {
        sizeStep = -((f32)wallBall_noteBlockBurstParams[3] / 100000.0f) / (f32)(duration / 2);
        alphaStep = -wallBall_noteBlockBurstParams[5] / (duration / 2);
    }
    alpha = alpha + alphaStep;
    if (alpha > 0xFF) {
        alpha = 0xFF;
    } else if (alpha < 0) {
        alpha = 0;
    }
    p->alpha = alpha;
    p->sizeX += sizeStep;
    p->sizeY = p->sizeX;
    p->life--;
    if (p->life == 0) {
        wallBall_placeNoteParticle(effect, p);
    }
}

// .text:0x150120 size:0x3CC
void wallBall_updateBounceParticle(MGWeatherEffect* effect, MGParticle* p) {
    if (p->delay != 0) {
        p->delay--;
        return;
    }
    setParticleXform(p->sizeX, p->sizeY, p->bounceAngle);
    drawParticleQuad(p, effect->texture);
    p->origin.x += p->velX;
    p->origin.y -= p->velY;
    p->origin.z += p->velZ;
    if (p->origin.y > 0.0f) {
        p->origin.y = 0.0f;
        p->velY = -p->velY * ((f32)wallBall_noteBlockBurstParams[15] / 100000.0f);
    }
    if (--p->life == 0) {
        wallBall_placeBounceParticle(effect, p);
    }
}

// .text:0x1500C8 size:0x58
void wallBall_clearNoteBlockBurst(void) {
    MGEffect* effect = findParticleGroup(0, 0x1D);
    MGParticle* p;

    if (effect != NULL) {
        p = effect->particles;
        do {
            p->life = 0;
            p->delay = 0;
            p->kind = 0;
            p = p->next;
        } while (p != NULL);
    }
    freeParticleGroupsOfType(0x1D);
}

// .text:0x150070 size:0x58
void wallBall_clearNoteBlockBurst2(void) {
    MGEffect* effect = findParticleGroup(0, 0x1D);
    MGParticle* p;

    if (effect != NULL) {
        p = effect->particles;
        do {
            p->life = 0;
            p->delay = 0;
            p->kind = 0;
            p = p->next;
        } while (p != NULL);
    }
    freeParticleGroupsOfType(0x1D);
}

// .text:0x150010 size:0x60
void starDash_startSparks(s8 index) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        return;
    }
    if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_STAR_DASH) {
        return;
    }
    if (index > SD_STAR_SPARK_INDEX || index < 0) {
        return;
    }
    starDash_spawnSparksEffect(index);
}

// .text:0x14F930 size:0x6E0
void starDash_spawnSparksEffect(s8 index) {
    MGEffect* effect = findParticleGroup(0, 0x1E);
    if (effect != NULL) {
        starDash_setupSparks(effect, index);
    } else {
        effect = allocParticleEffect(starDash_updateSparks, PARTICLE_PRIORITY_DEFAULT, 0, starDash_sparkParams[1], TRUE, 0x1E);
        if (effect != NULL) {
            starDash_initSparksEffect(effect);
            starDash_setupSparks(effect, index);
        }
    }
}

// .text:0x14F8D0 size:0x60
void starDash_initSparksEffect(MGEffect* effect) {
    MGParticle* p;
    u32 i = 0;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    p = effect->particles;
    do {
        p->_4F = 0;
        p->texIndex = starDash_sparkParams[0];
        p->_4E = 0;
        p->kind = i / SD_SPARKS_PER_GROUP + 1;
        i++;
        p = p->next;
    } while (p != NULL);
}

// .text:0x14F5A4 size:0x32C
void starDash_setupSparks(MGEffect* effect, s8 index) {
    MGParticle* p = effect->particles;
    u32 i = 0;

    do {
        if (p->kind == index + 1) {
            p->life = starDash_sparkParams[7];
            p->alpha = starDash_sparkParams[5];
            p->sizeX = p->sizeY = (f32)starDash_sparkParams[2] / 100000.0f;
            p->delay = (s16)((f32)p->life / (f32)SD_SPARKS_PER_GROUP * (f32)i);
            if (p->delay == 0) {
                starDash_placeSparkParticle(p);
            }
            p->colorR = p->colorG = p->colorB = 0xFF;
            i++;
            p->eyeDistance = 0.0f;
        }
        p = p->next;
    } while (p != NULL);
}

// .text:0x14F544 size:0x60
void starDash_resetSparkParticle(MGParticle* p) {
    p->life = starDash_sparkParams[7];
    p->alpha = starDash_sparkParams[5];
    p->sizeX = p->sizeY = (f32)starDash_sparkParams[2] / 100000.0f;
}

// .text:0x14F3CC size:0x178
void starDash_randomizeSparkOrigin(MGParticle* p) {
    Vec v = { 0.0f, 0.0f, 0.0f };
    f32 yOffset;
    s16 rangeX;
    s16 rangeY;

    if (p->kind < 5) {
        yOffset = 1.25f;
    } else {
        yOffset = 0.5f;
    }
    rangeX = (p->kind < 5) ? 20000 : 10000;
    rangeY = (p->kind < 5) ? 20000 : 10000;
    v.x = v.x + (f32)(rand() % rangeX - rangeX / 2) / 10000.0f;
    v.y = v.y + (f32)(rand() % rangeY - rangeY / 2) / 10000.0f;
    p->origin.x = v.x;
    p->origin.y = v.y - yOffset;
    p->origin.z = v.z;
}

// .text:0x14ED24 size:0x6A8
int starDash_updateSparks(MGEffect* effect) {
    MGParticle* p;
    s32 duration;
    s32 alpha;
    f32 sizeStep;

    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    do {
        if (p->life != 0) {
            if (p->delay <= 0) {
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
                setParticleQuadSize(p->sizeX, p->sizeY);
                drawParticleQuad(p, effect->texture);
                duration = starDash_sparkParams[7];
                if (duration / p->life < 2) {
                    alpha = p->alpha;
                    alpha += starDash_sparkParams[6] / (duration / 2);
                    if (alpha > starDash_sparkParams[6]) {
                        alpha = starDash_sparkParams[6];
                    }
                    p->alpha = alpha;
                    sizeStep = (f32)(starDash_sparkParams[3] - starDash_sparkParams[2]) / 100000.0f / (f32)(starDash_sparkParams[7] / 2);
                    p->sizeX += sizeStep;
                    p->sizeY = p->sizeX;
                } else {
                    alpha = p->alpha;
                    alpha -= starDash_sparkParams[6] / (duration / 2);
                    if (alpha < starDash_sparkParams[5]) {
                        alpha = starDash_sparkParams[5];
                    }
                    p->alpha = alpha;
                    sizeStep = (f32)(starDash_sparkParams[4] - starDash_sparkParams[3]) / 100000.0f / (f32)(starDash_sparkParams[7] / 2);
                    p->sizeX += sizeStep;
                    p->sizeY = p->sizeX;
                }
                p->life--;
                if (p->life == 0) {
                    p->life = starDash_sparkParams[7];
                    p->alpha = starDash_sparkParams[5];
                    p->sizeX = p->sizeY = (f32)starDash_sparkParams[2] / 100000.0f;
                    starDash_placeSparkParticle(p);
                }
            } else {
                p->delay--;
                if (p->delay == 0) {
                    starDash_placeSparkParticle(p);
                }
            }
        }
        p = p->next;
    } while (p != NULL);
    return 0;
}

// .text:0x14EAF4 size:0x230
void starDash_placeSparkParticle(MGParticle* p) {
    Vec v = { 0.0f, 0.0f, 0.0f };

    if (p->kind == 5) {
        v.x = v.x + (f32)(rand() % 10000 - 5000) / 10000.0f;
        v.y = v.y + (f32)(rand() % 10000 - 5000) / 10000.0f;
        p->origin.x = v.x;
        p->origin.y = v.y - 0.5f;
        p->origin.z = v.z;
    } else {
        p->origin.z = 0.0f;
        p->origin.y = 0.0f;
        p->origin.x = 0.0f;
    }
    starDash_offsetSparkToBone(p);
}

// .text:0x14E9F0 size:0x104
void starDash_offsetSparkToBone(MGParticle* p) {
    Vec offset;
    u32 node;

    if (p->kind < 5) {
        node = starDash_sparkBoneNodes[(u32)rand() % 23];
        offset.z = 0.0f;
        offset.y = 0.0f;
        offset.x = 0.0f;
        if (!getAnimationCollisionOffset(p->kind - 1, node, &offset)) {
            memset(&offset, 0, sizeof(Vec));
            getAnimationCollisionOffset(p->kind - 1, 4, &offset);
        }
    } else {
        offset.x = g_Minigame.sD_starPos.x;
        offset.y = -g_Minigame.sD_starPos.y;
        offset.z = g_Minigame.sD_starPos.z;
    }
    p->origin.x += offset.x;
    p->origin.y += offset.y;
    p->origin.z += offset.z;
}

// .text:0x14E988 size:0x68
void starDash_stopSparks(int index) {
    MGEffect* effect = findParticleGroup(0, 0x1E);
    MGParticle* p;

    if (effect != NULL) {
        p = effect->particles;
        do {
            if (p->kind == (s8)index + 1) {
                p->life = 0;
            }
            p = p->next;
        } while (p != NULL);
    }
}

// .text:0x14E920 size:0x68
void starDash_stopSparks2(s8 index) {
    MGEffect* effect = findParticleGroup(0, 0x1E);
    MGParticle* p;

    if (effect != NULL) {
        p = effect->particles;
        do {
            if (p->kind == index + 1) {
                p->life = 0;
            }
            p = p->next;
        } while (p != NULL);
    }
}

static inline void starDash_stopPlayerSparks(void) {
    s8 index;
    u32 i;

    for (i = 0; i < MG_PLAYER_COUNT; i++) {
        index = i;
        starDash_stopSparks2(index);
    }
}

// .text:0x14E894 size:0x8C
void starDash_stopAllSparks(void) {
    starDash_stopPlayerSparks();
    freeParticleGroupsOfType(0x1E);
}

// .text:0x14E810 size:0x84
void starDash_stopAllSparks2(void) {
    u32 i;

    for (i = 0; i < MG_PLAYER_COUNT; i++) {
        starDash_stopSparks2(i);
    }
    freeParticleGroupsOfType(0x1E);
}

// .text:0x14E7C0 size:0x50
void starDash_spawnDust(Vec* pos) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH &&
        pos != NULL) {
        starDash_spawnDustEffect(pos);
    }
}

// .text:0x14E234 size:0x58C
void starDash_spawnDustEffect(Vec* pos) {
    MGEffect* existing = findParticleGroup(0, 0x1F);
    MGEffect* fresh;
    u8 scratch[0x60];

    if (existing != NULL) {
        fresh = (MGEffect*)allocParticleNodes(scratch, starDash_dustParams[1], 1);
        if (fresh != NULL) {
            MGParticle* tail;

            starDash_initDustParticles(fresh, pos);
            tail = existing->particles;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = fresh->particles;
            existing->count += fresh->count;
        }
    } else {
        fresh = allocParticleEffect(starDash_updateDust, PARTICLE_PRIORITY_DEFAULT, 0, starDash_dustParams[1], TRUE, 0x1F);
        if (fresh != NULL) {
            starDash_initDustParticles(fresh, pos);
        }
    }
}

// .text:0x14DF6C size:0x2C8
void starDash_initDustParticles(MGEffect* effect, Vec* pos) {
    MGParticle* p = effect->particles;
    f32 speed;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    do {
        p->texIndex = starDash_dustParams[0];
        p->_4E = 0;
        p->origin.x = pos->x + (f32)(rand() % 1000 - 500) / 1000.0f;
        p->origin.y = -(0.75f + pos->y);
        p->origin.z = pos->z + (f32)(rand() % 1000 - 500) / 1000.0f;
        p->velX = p->velZ = 0.0f;
        p->velY = (f32)starDash_dustParams[9] / 100000.0f;
        speed = p->velY;
        p->velY = p->velY + ((f32)(rand() % (s32)(1000.0f * (speed / 2.0f))) - 1000.0f * (speed / 4.0f)) / 1000.0f;
        p->colorR = p->colorG = p->colorB = 0xFF;
        p->alpha = starDash_dustParams[6];
        p->dustScale = (f32)(rand() % 1000 + 500) / 1000.0f;
        p->sizeX = p->sizeY = ((f32)starDash_dustParams[3] / 100000.0f) * p->dustScale;
        p->life = starDash_dustParams[2];
        p->delay = 0;
        p = p->next;
    } while (p != NULL);
}

// .text:0x14DD04 size:0x268
int starDash_updateDust(MGEffect* effect) {
    MGParticle* p;
    MGParticle** link;
    MGParticle* removedTail;
    u32 alive;
    s32 duration;
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;

    alive = 0;
    p = effect->particles = sortParticleList(effect->particles, effect->count);
    link = &effect->particles;
    removedTail = NULL;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    do {
        if (p->life != 0) {
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, effect->texture);
            p->origin.y = p->origin.y - p->velY;
            p->velY = p->velY - (f32)starDash_dustParams[10] / 100000.0f;
            duration = starDash_dustParams[2];
            alpha = p->alpha;
            if (duration / p->life < 2) {
                sizeStep = (f32)(starDash_dustParams[4] - starDash_dustParams[3]) / 100000.0f / (f32)(duration / 2) * p->dustScale;
                alphaStep = (starDash_dustParams[7] - starDash_dustParams[6]) / (duration / 2);
            } else {
                sizeStep = (f32)(starDash_dustParams[5] - starDash_dustParams[4]) / 100000.0f / (f32)(duration / 2) * p->dustScale;
                alphaStep = (starDash_dustParams[8] - starDash_dustParams[7]) / (duration / 2);
            }
            p->sizeX += sizeStep;
            p->sizeY = p->sizeX;
            alpha += alphaStep;
            if (alpha < 0) {
                alpha = 0;
            } else if (alpha > 0xFF) {
                alpha = 0xFF;
            }
            p->alpha = alpha;
            p->life--;
            if (p->life == 0) {
                *link = p->next;
                if (removedTail != NULL) {
                    removedTail->next = p;
                }
                removedTail = p;
                p->next = NULL;
                effect->count--;
            } else {
                link = &p->next;
                alive++;
            }
        }
        p = *link;
    } while (p != NULL);
    return alive == 0;
}

// .text:0x14DCE0 size:0x24
void starDash_stopDust(void) {
    freeParticleGroupsOfType(0x1F);
}

/* MGParticle.partKind of a barrel explosion particle. */
typedef enum _BARREL_EXPLOSION_PART {
    BARREL_EXPLOSION_NONE = 0, // the particle is free
    BARREL_EXPLOSION_FLASH = 1,
    BARREL_EXPLOSION_EMBER = 2
} BARREL_EXPLOSION_PART;

static inline void barrelBatter_setExplosionParticle(MGParticle* p, u8 barrel, s32 i) {
    if (i < BARREL_EXPLOSION_FLASH_COUNT) {
        p->partKind = BARREL_EXPLOSION_FLASH;
        p->barrel = barrel;
        p->bone = 0xFF;
        p->texIndex = barrelBatter_explosionParams[0];
        p->sizeX = p->sizeY = (f32)barrelBatter_explosionParams[4];
        p->alpha = barrelBatter_explosionParams[7];
        barrelBatter_placeExplosionFlash(p);
        p->life = barrelBatter_explosionParams[17];
        p->delay = 0;
    } else {
        p->partKind = BARREL_EXPLOSION_EMBER;
        p->barrel = barrel;
        p->bone = (i - BARREL_EXPLOSION_FLASH_COUNT) / 5;
        p->texIndex = barrelBatter_explosionParams[1];
        p->sizeX = p->sizeY = (f32)barrelBatter_explosionParams[11];
        p->alpha = barrelBatter_explosionParams[14];
        p->delay = (i - BARREL_EXPLOSION_FLASH_COUNT) % 5 * 4 + 1;
        p->life = barrelBatter_explosionParams[18];
    }
    p->colorR = p->colorG = p->colorB = 0xFF;
}

// .text:0x14DC80 size:0x60
void barrelBatter_spawnBarrelExplosion(s8 index) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES ||
        g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BARREL_BATTER || index >= BB_BARREL_COUNT || index < 0) {
        return;
    }
    barrelBatter_spawnBarrelExplosionEffect(index);
}

// .text:0x14D710 size:0x570
void barrelBatter_spawnBarrelExplosionEffect(s8 index) {
    MGEffect* effect = findParticleGroup(0, 0x20);

    if (effect != NULL) {
        barrelBatter_setupBarrelExplosion(effect, index);
    } else {
        effect = allocParticleEffect(barrelBatter_updateBarrelExplosion, DEMO_VALUE(0xFF, 0xF0), 0, barrelBatter_explosionParams[2], TRUE, 0x20);
        if (effect != NULL) {
            u8 barrel;
            s32 i;
            MGParticle* p;

            barrelBatter_initBarrelExplosion(effect);
            barrel = index;
            i = 0;
            p = effect->particles;
            do {
                if (p->partKind == BARREL_EXPLOSION_NONE && p->life == 0) {
                    barrelBatter_setExplosionParticle(p, barrel, i);
                    i++;
                }
                p = p->next;
            } while (p != NULL && i < BARREL_EXPLOSION_FLASH_COUNT + BARREL_EXPLOSION_EMBER_COUNT);
        }
    }
}

// .text:0x14D6D4 size:0x3C
void barrelBatter_initBarrelExplosion(MGEffect* effect) {
    MGParticle* p;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    p = effect->particles;
    do {
        p->bone = 0;
        p->barrel = 0;
        p->partKind = BARREL_EXPLOSION_NONE;
        p->life = 0;
        p->_4E = 0;
        p = p->next;
    } while (p != NULL);
}

// .text:0x14D44C size:0x288
void barrelBatter_setupBarrelExplosion(MGEffect* effect, s32 barrelIndex) {
    u8 barrel = barrelIndex;
    MGParticle* p;
    s32 i;

    i = 0;
    p = effect->particles;

    do {
        if (p->partKind == BARREL_EXPLOSION_NONE && p->life == 0) {
            barrelBatter_setExplosionParticle(p, barrel, i);
            i++;
        }
        p = p->next;
    } while (p != NULL && i < BARREL_EXPLOSION_FLASH_COUNT + BARREL_EXPLOSION_EMBER_COUNT);
}

// .text:0x14D318 size:0x134
void barrelBatter_placeExplosionFlash(MGParticle* p) {
    Vec* barrel = (Vec*)&g_Minigame.barrels[p->barrel];

    p->origin.x = barrel->x;
    p->origin.y = -(barrel->y + bB_barrelConsts[VIDEO_RATE][BB_BARREL_CONST_HEIGHT] / 2.0f);
    p->origin.z = barrel->z;
    p->origin.x = p->origin.x + (rand() % 100 - 50) / 100.0;
    p->origin.y = p->origin.y + (rand() % 100 - 50) / 100.0;
}

// .text:0x14D2C0 size:0x58
void barrelBatter_attachExplosionToBone(MGParticle* p) {
    MGActorList* list = *(MGActorList**)((u8*)hugeAnimStruct.actorTables[2] + (p->barrel + 0x10) * 0x90 + 0x34);
    MGActor* actor = list->actors[p->bone];

    p->origin.x = actor->mtx[0][3];
    p->origin.y = actor->mtx[1][3];
    p->origin.z = actor->mtx[2][3];
}

// .text:0x14CECC size:0x3F4
int barrelBatter_updateBarrelExplosion(MGEffect* effect) {
    MGParticle* p;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    do {
        if (p->partKind != BARREL_EXPLOSION_NONE && p->life != 0) {
            if (p->delay <= 0) {
                if (p->partKind == BARREL_EXPLOSION_FLASH) {
                    barrelBatter_updateExplosionFlash(effect, p);
                } else {
                    if (p->delay == 0) {
                        barrelBatter_attachExplosionToBone(p);
                    }
                    barrelBatter_updateExplosionEmber(effect, p);
                }
                p->life--;
                if (p->life == 0) {
                    p->partKind = BARREL_EXPLOSION_NONE;
                    p->barrel = 0xFF;
                    p->life = 0;
                    p->kind = 0;
                }
            }
            p->delay--;
        }
        p = p->next;
    } while (p != NULL);
    return 0;
}

// .text:0x14CD40 size:0x18C
void barrelBatter_updateExplosionFlash(MGEffect* effect, MGParticle* p) {
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;

    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, effect->texture);
    alpha = p->alpha;
    if (-p->delay < barrelBatter_explosionParams[3]) {
        sizeStep = (f32)barrelBatter_explosionParams[5] / 100000.0f / (f32)barrelBatter_explosionParams[3];
        alphaStep = barrelBatter_explosionParams[8] / barrelBatter_explosionParams[3];
    } else {
        sizeStep = (f32)(barrelBatter_explosionParams[6] - barrelBatter_explosionParams[5]) / 100000.0f / (f32)(barrelBatter_explosionParams[17] - barrelBatter_explosionParams[3]);
        alphaStep = (barrelBatter_explosionParams[9] - barrelBatter_explosionParams[8]) / (barrelBatter_explosionParams[17] - barrelBatter_explosionParams[3]);
    }
    alpha += alphaStep;
    if (alpha > 0xFF) {
        alpha = 0xFF;
    } else if (alpha < 0) {
        alpha = 0;
    }
    p->alpha = alpha;
    p->colorR = p->colorG = p->colorB = p->alpha;
    p->sizeX += sizeStep;
    p->sizeY = p->sizeX;
}

// .text:0x14CBB4 size:0x18C
void barrelBatter_updateExplosionEmber(MGEffect* effect, MGParticle* p) {
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;

    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    setParticleQuadSize(p->sizeX, p->sizeY);
    drawParticleQuad(p, effect->texture);
    alpha = p->alpha;
    if (-p->delay < barrelBatter_explosionParams[10]) {
        sizeStep = (f32)barrelBatter_explosionParams[12] / 100000.0f / (f32)barrelBatter_explosionParams[10];
        alphaStep = barrelBatter_explosionParams[15] / barrelBatter_explosionParams[10];
    } else {
        sizeStep = (f32)(barrelBatter_explosionParams[13] - barrelBatter_explosionParams[12]) / 100000.0f / (f32)(barrelBatter_explosionParams[18] - barrelBatter_explosionParams[10]);
        alphaStep = (barrelBatter_explosionParams[16] - barrelBatter_explosionParams[15]) / (barrelBatter_explosionParams[18] - barrelBatter_explosionParams[10]);
    }
    alpha += alphaStep;
    if (alpha > 0xFF) {
        alpha = 0xFF;
    } else if (alpha < 0) {
        alpha = 0;
    }
    p->alpha = alpha;
    p->colorR = p->colorG = p->colorB = p->alpha;
    p->sizeX += sizeStep;
    p->sizeY = p->sizeX;
}

// .text:0x14CB28 size:0x8C
void barrelBatter_releaseBarrelExplosion(s8 index) {
    if (index >= BB_BARREL_COUNT || index < 0) {
        return;
    }
    barrelBatter_clearBarrelExplosion(index);
}

// .text:0x14CAB4 size:0x74
void barrelBatter_clearBarrelExplosion(s8 index) {
    MGEffect* effect = findParticleGroup(0, 0x20);
    MGParticle* p;

    if (effect != NULL) {
        p = effect->particles;
        do {
            if (p->barrel == index) {
                p->partKind = BARREL_EXPLOSION_NONE;
                p->barrel = 0xFF;
                p->life = 0;
                p->kind = 0;
            }
            p = p->next;
        } while (p != NULL);
    }
}

// .text:0x14CA98 size:0x1C
void barrelBatter_clearExplosionParticle(MGParticle* p) {
    p->partKind = BARREL_EXPLOSION_NONE;
    p->barrel = 0xFF;
    p->life = 0;
    p->kind = 0;
}

// .text:0x14CA00 size:0x98
void barrelBatter_stopBarrelExplosions(void) {
    u32 i;

    for (i = 0; i < BB_BARREL_COUNT; i++) {
        barrelBatter_clearBarrelExplosion(i);
    }
    freeParticleGroupsOfType(0x20);
}

// .text:0x14C904 size:0xFC
void chainChomp_spawnLaunchFlash(void) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_CHAINCHOMP_SPRINT) {
        chainChomp_spawnLaunchFlashEffect();
    }
}

// .text:0x14C830 size:0xD4
void chainChomp_spawnLaunchFlashEffect(void) {
    MGEffect* effect = allocParticleEffect(chainChomp_updateLaunchFlash, PARTICLE_PRIORITY_DEFAULT, 0, chainChomp_launchFlashParams[1], TRUE, 0xA);

    if (effect != NULL) {
        chainChomp_initLaunchFlash(effect);
    }
}

// .text:0x14C79C size:0x94
void chainChomp_initLaunchFlash(MGEffect* effect) {
    MGParticle* p;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    p = effect->particles;
    p->texIndex = chainChomp_launchFlashParams[0];
    p->_4E = 0;
    p->life = chainChomp_launchFlashParams[2];
    p->sizeX = p->sizeY = (f32)chainChomp_launchFlashParams[4] / 100000.0f;
    p->alpha = chainChomp_launchFlashParams[7];
    p->colorR = p->colorG = p->colorB = 0xFF;
}

// .text:0x14C4C8 size:0x2D4
int chainChomp_updateLaunchFlash(MGEffect* effect) {
    MGParticle* p;
    s32 duration;
    s32 remaining;
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;

    if (g_System.animationsFrozen != 0) {
        return FALSE;
    }
    p = effect->particles;
    if (p->life != 0) {
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
        chainChomp_placeLaunchFlash(p);
        setParticleQuadSize(p->sizeX, p->sizeY);
        drawParticleQuad(p, effect->texture);
        duration = chainChomp_launchFlashParams[3];
        remaining = chainChomp_launchFlashParams[2] - duration;
        alpha = p->alpha;
        if (remaining < p->life) {
            sizeStep = (f32)(chainChomp_launchFlashParams[5] - chainChomp_launchFlashParams[4]) / 100000.0f / (f32)duration;
            alphaStep = (chainChomp_launchFlashParams[8] - chainChomp_launchFlashParams[7]) / duration;
        } else {
            sizeStep = (f32)(chainChomp_launchFlashParams[6] - chainChomp_launchFlashParams[5]) / 100000.0f / (f32)remaining;
            alphaStep = (chainChomp_launchFlashParams[9] - chainChomp_launchFlashParams[8]) / remaining;
        }
        alpha += alphaStep;
        if (alpha < 0) {
            alpha = 0;
        }
        if (alpha > 0xFF) {
            alpha = 0xFF;
        }
        p->sizeX += sizeStep;
        p->sizeY = p->sizeX;
        p->alpha = alpha;
        p->colorR = p->colorG = p->colorB = p->alpha;
        p->life--;
    } else {
        return TRUE;
    }
    return FALSE;
}

// .text:0x14C3BC size:0x10C
void chainChomp_placeLaunchFlash(MGParticle* p) {
    Vec offset;
    Mtx rot;

    PSVECScale(&chainChomp_launchFlashOffset, 0.75f, &offset);
    PSMTXRotRad(rot, 'Y', shortAngleToRad(g_Minigame.ccs.chompYaw));
    PSMTXMultVec(rot, &offset, &offset);
    p->origin.x = g_Minigame.ccs.chompPos.x + offset.x + (f32)chainChomp_launchFlashParams[5] / 100000.0f / 2.0f;
    p->origin.y = offset.y - ((f32)chainChomp_launchFlashParams[5] / 100000.0f / 2.0f + g_Minigame.ccs.chompPos.y);
    p->origin.z = g_Minigame.ccs.chompPos.z + offset.z;
}

// .text:0x14C398 size:0x24
void chainChomp_stopLaunchFlash(void) {
    freeParticleGroupsOfType(0x21);
}

// .text:0x14C348 size:0x50
void wallBall_spawnWallHitPuff(Vec* pos, u8 flag) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && pos != NULL) {
        wallBall_spawnWallHitPuffEffect(pos, flag);
    }
}

static inline void wallBall_setPuffAppearance(MGParticle* p, const s32* tbl) {
    p->texIndex = tbl[0];
    p->_4E = 0;
    p->life = tbl[2];
    p->sizeX = p->sizeY = (f32)tbl[4] / 100000.0f;
    p->alpha = tbl[10];
    p->colorR = tbl[7];
    p->colorG = tbl[8];
    p->colorB = tbl[9];
}

static inline void wallBall_setPuffPosition(MGParticle* p, Vec* pos, f32 speed, f32 angle) {
    p->origin.x = pos->x + speed * (f32)cos(angle);
    p->origin.y = pos->y - speed * (f32)sin(angle) - 1.0;
    p->origin.z = pos->z;
}

static inline void wallBall_initFreshPuff(MGEffect* fresh, Vec* pos, u8 flag) {
    s32* tbl;
    MGParticle* p;
    u32 count;
    f32 speed;
    f32 angle;

    fresh->texture = *(u32*)&g_MatchHudState[0x6C];
    count = 0;
    p = fresh->particles;
    if (flag != 0) {
        tbl = wallBall_wallHitDarkPuffParams;
    } else {
        tbl = wallBall_wallHitPuffParams;
    }
    do {
        if (p->life == 0) {
            f32 maxSpeed = 2.0f;

            wallBall_setPuffAppearance(p, tbl);
            speed = maxSpeed * (2.0 * ((f32)rand() / 32767.0f - 0.5));
            angle = 0.017453292f * (f32)(180.0 / tbl[1] * count);
            wallBall_setPuffPosition(p, pos, speed, angle);
            count++;
            p->darkPuff = flag;
        }
        p = p->next;
    } while (p != NULL && count < wallBall_wallHitPuffParams[1]);
}

// .text:0x14BECC size:0x47C
void wallBall_spawnWallHitPuffEffect(Vec* pos, u8 flag) {
    MGEffect* existing = findParticleGroup(0, 0x22);
    MGEffect* fresh;
    u8 scratch[0x60];

    if (existing != NULL) {
        MGParticle* tail;

        fresh = (MGEffect*)allocParticleNodes(scratch, wallBall_wallHitPuffParams[1], 1);
        wallBall_initWallHitPuff(fresh, pos, flag);
        tail = existing->particles;
        while (tail->next != NULL) {
            tail = tail->next;
        }
        tail->next = fresh->particles;
        existing->count += fresh->count;
    } else {
        fresh = allocParticleEffect(wallBall_updateWallHitPuff, PARTICLE_PRIORITY_DEFAULT, 0, wallBall_wallHitPuffParams[1], TRUE, 0x22);
        if (fresh != NULL) {
            wallBall_initFreshPuff(fresh, pos, flag);
        }
    }
}

// .text:0x14BCB0 size:0x21C
void wallBall_initWallHitPuff(MGEffect* effect, Vec* pos, u8 flag) {
    s32* tbl;
    MGParticle* p;
    u32 count = 0;
    f32 angle;
    f32 speed;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    p = effect->particles;
    if (flag != 0) {
        tbl = wallBall_wallHitDarkPuffParams;
    } else {
        tbl = wallBall_wallHitPuffParams;
    }
    do {
        if (p->life == 0) {
            f32 maxSpeed = 2.0f;

            wallBall_setPuffAppearance(p, tbl);
            speed = maxSpeed * (2.0 * ((f32)rand() / 32767.0f - 0.5));
            angle = 0.017453292f * (f32)(180.0 / tbl[1] * count);
            wallBall_setPuffPosition(p, pos, speed, angle);
            count++;
            p->darkPuff = flag;
        }
        p = p->next;
    } while (p != NULL && count < wallBall_wallHitPuffParams[1]);
}

// .text:0x14BA40 size:0x270
int wallBall_updateWallHitPuff(MGEffect* effect) {
    s32* tbl;
    MGParticle* p;
    MGParticle** link;
    MGParticle* removedHead;
    MGParticle* removedTail;
    s32 rampLength;
    u32 alive = 0;
    s32 duration;
    s32 alpha;
    s32 alphaStep;
    f32 sizeStep;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    p = effect->particles = sortParticleList(effect->particles, effect->count);
    link = &effect->particles;
    removedTail = NULL;
    removedHead = NULL;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    do {
        if (p->life != 0) {
            if (p->darkPuff == 0) {
                tbl = wallBall_wallHitPuffParams;
            } else {
                tbl = wallBall_wallHitDarkPuffParams;
            }
            duration = tbl[2];
            rampLength = tbl[3];
            setParticleQuadSize(p->sizeX, p->sizeY);
            drawParticleQuad(p, effect->texture);
            alpha = p->alpha;
            if (duration - p->life < rampLength) {
                sizeStep = (f32)((tbl[5] - tbl[4]) / rampLength) / 100000.0f;
                alphaStep = (tbl[11] - tbl[10]) / rampLength;
            } else {
                s32 remaining = duration - rampLength;

                sizeStep = (f32)((tbl[6] - tbl[5]) / remaining) / 100000.0f;
                alphaStep = (tbl[12] - tbl[11]) / remaining;
            }
            alpha += alphaStep;
            if (alpha > 0xFF) {
                alpha = 0xFF;
            }
            if (alpha < 0) {
                alpha = 0;
            }
            p->alpha = alpha;
            p->sizeX += sizeStep;
            p->sizeY = p->sizeX;
            p->life--;
            if (p->life == 0) {
                *link = p->next;
                if (removedTail != NULL) {
                    removedTail->next = p;
                } else {
                    removedHead = p;
                }
                removedTail = p;
                p->next = NULL;
                effect->count--;
            } else {
                link = &p->next;
                alive++;
            }
        }
        p = *link;
    } while (p != NULL);
    if (removedHead != NULL) {
        p = removedHead;
        do {
            p->kind = 0;
            p->delay = 0;
            p = p->next;
        } while (p != NULL);
        freeParticleList(removedHead);
    }
    return alive == 0;
}

// .text:0x14B9F0 size:0x50
void wallBall_stopWallHitPuff(void) {
    MGEffect* effect = findParticleGroup(0, 0x22);
    MGParticle* p;

    if (effect != NULL) {
        p = effect->particles;
        do {
            p->life = 0;
            p = p->next;
        } while (p != NULL);
    }
    freeParticleGroupsOfType(0x22);
}

// .text:0x14B9A0 size:0x50
void barrelBatter_spawnMachineSparks(s32 frames, Vec* start) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER &&
        start != NULL) {
        barrelBatter_spawnMachineSparksEffect(frames, start);
    }
}

// .text:0x14B92C size:0x74
void barrelBatter_spawnMachineSparksEffect(s32 frames, Vec* start) {
    MGPathEffect* effect = allocParticleEffect(barrelBatter_updateMachineSparks, PARTICLE_PRIORITY_DEFAULT, 0, barrelBatter_machineSparkParams[2], TRUE, 0x23);
    if (effect != NULL) {
        barrelBatter_initMachineSparks(effect, frames, start);
    }
}

// .text:0x14B53C size:0x3F0
void barrelBatter_initMachineSparks(MGPathEffect* effect, s32 frames, Vec* start) {
    MGParticle* p;
    Vec diff;
    f32 seg1;
    f32 seg2;
    s32 i = 0;

    effect->base = *start;
    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    effect->total = frames;
    effect->remaining = frames;
    PSVECSubtract((Vec*)barrelBatter_machineSparkPath, (Vec*)(barrelBatter_machineSparkPath + 3), &diff);
    seg1 = PSVECMag(&diff);
    PSVECSubtract((Vec*)(barrelBatter_machineSparkPath + 3), (Vec*)(barrelBatter_machineSparkPath + 6), &diff);
    seg2 = PSVECMag(&diff);
    effect->span = seg1 / ((seg2 + seg1) / (f32)(u32)frames);
    barrelBatter_updateMachineSparkPos(effect);
    p = effect->particles;
    do {
        p->texIndex = barrelBatter_machineSparkParams[0];
        p->_4E = 0;
        p->delay = (s16)((f32)i * ((f32)effect->total / (f32)barrelBatter_machineSparkParams[2]));
        p->colorR = p->colorG = p->colorB = 0xFF;
        p->life = barrelBatter_machineSparkParams[1];
        if (p->delay == 0) {
            barrelBatter_respawnMachineSpark(effect, p);
        }
        p = p->next;
        i++;
    } while (p != NULL);
}

// .text:0x14B3F4 size:0x148
void barrelBatter_updateMachineSparkPos(MGPathEffect* effect) {
    f32* from;
    f32* to;
    f32 t;
    f32 scale;

    if ((f32)(effect->total - effect->remaining) < effect->span) {
        from = barrelBatter_machineSparkPath;
        to = from + 3;
        t = (f32)(effect->total - effect->remaining) / effect->span;
    } else {
        from = barrelBatter_machineSparkPath + 3;
        to = barrelBatter_machineSparkPath + 6;
        t = (f32)(effect->total - effect->remaining) / ((f32)effect->total - effect->span);
    }
    scale = mm_GetPitchingMachineScale();
    effect->pos.x = scale * (from[0] * (1.0f - t) + to[0] * t) + effect->base.x;
    effect->pos.y = scale * (from[1] * (1.0f - t) + to[1] * t) + effect->base.y;
    effect->pos.z = scale * (from[2] * (1.0f - t) + to[2] * t) + effect->base.z;
}

// .text:0x14B248 size:0x1AC
void barrelBatter_respawnMachineSpark(MGPathEffect* effect, MGParticle* p) {
    f32 cosA;
    f32 angle;
    f32 radius;
    f32 dx;
    f32 dy;
    f32 dz = 0.0f;
    f32 sinA;

    p->sizeX = p->sizeY = (f32)barrelBatter_machineSparkParams[3] / 100000.0f;
    p->alpha = barrelBatter_machineSparkParams[5];
    angle = rand() % 360;
    angle = 0.017453292f * angle;
    radius = (f32)((u32)rand() % 200 / 1000.0);
    cosA = cosf_kludge(angle);
    sinA = sinf_kludge(angle);
    dx = radius * cosA;
    dy = radius * sinA;
    p->origin.x = effect->pos.x + dx;
    p->origin.y = effect->pos.y + dy;
    p->origin.z = effect->pos.z + dz;
    p->life = barrelBatter_machineSparkParams[1];
}

// .text:0x14AC40 size:0x608
int barrelBatter_updateMachineSparks(MGPathEffect* effect) {
    MGParticle* p;
    s32 alphaStep;
    s32 alpha;
    f32 sizeStep;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    if (g_System.animationsFrozen == 0) {
        barrelBatter_updateMachineSparkPos(effect);
        effect->remaining--;
    }
    sizeStep = 2.0f * ((f32)(barrelBatter_machineSparkParams[4] - barrelBatter_machineSparkParams[3]) / 100000.0f / (f32)barrelBatter_machineSparkParams[1]);
    alphaStep = (barrelBatter_machineSparkParams[6] - barrelBatter_machineSparkParams[5]) / barrelBatter_machineSparkParams[1] * 2;
    do {
        if (p->life != 0) {
            if (p->delay > 0) {
                p->delay--;
                if (p->delay == 0) {
                    barrelBatter_respawnMachineSpark(effect, p);
                }
            } else {
                setParticleQuadSize(p->sizeX, p->sizeY);
                drawParticleQuad(p, effect->texture);
                alpha = p->alpha;
                if (barrelBatter_machineSparkParams[1] / p->life < 2) {
                    sizeStep = mgFabs(sizeStep);
                    alphaStep = (s32)mgFabs((f64)alphaStep);
                } else {
                    sizeStep = -1.0 * mgFabs(sizeStep);
                    alphaStep = (s32)(-1.0 * mgFabs((f64)alphaStep));
                }
                alpha += alphaStep;
                if (alpha > 0xFF) {
                    alpha = 0xFF;
                }
                if (alpha < 0) {
                    alpha = 0;
                }
                p->sizeX += sizeStep;
                p->sizeY = p->sizeX;
                p->alpha = alpha;
                p->life--;
                if (p->life == 0) {
                    barrelBatter_respawnMachineSpark(effect, p);
                }
            }
        }
        p = p->next;
    } while (p != NULL);
    return effect->remaining == 0;
}

// .text:0x14AC1C size:0x24
void barrelBatter_stopMachineSparks(void) {
    freeParticleGroupsOfType(0x23);
}

// .text:0x14A90C size:0x310
void barrelBatter_spawnReleaseRing(Vec* pos) {
    MGEffect* effect;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER &&
        pos != NULL) {
        effect = allocParticleEffect(barrelBatter_updateReleaseRing, PARTICLE_PRIORITY_DEFAULT, 0, barrelBatter_releaseRingParams[1], TRUE, 0x24);
        if (effect != NULL) {
            barrelBatter_initReleaseRing(effect, pos);
        }
    }
}

// .text:0x14A62C size:0x2E0
void barrelBatter_spawnReleaseRingEffect(Vec* pos) {
    MGEffect* effect = allocParticleEffect(barrelBatter_updateReleaseRing, PARTICLE_PRIORITY_DEFAULT, 0, barrelBatter_releaseRingParams[1], TRUE, 0x24);

    if (effect != NULL) {
        barrelBatter_initReleaseRing(effect, pos);
    }
}

// .text:0x14A37C size:0x2B0
void barrelBatter_initReleaseRing(MGEffect* effect, Vec* pos) {
    MGParticle* p;
    u32 i = 0;
    f32 angle;

    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    p = effect->particles;
    do {
        p->texIndex = barrelBatter_releaseRingParams[0];
        p->_4E = 0;
        p->life = barrelBatter_releaseRingParams[2];
        p->delay = 0;
        p->origin.x = pos->x;
        p->origin.y = -pos->y;
        p->origin.z = pos->z;
        angle = (f32)(u32)(360 / barrelBatter_releaseRingParams[1] * i);
        angle = 0.017453292f * angle;
        p->origin.x = p->origin.x + (f32)barrelBatter_releaseRingParams[3] * cosf_kludge(angle) / 100000.0f;
        p->origin.y = p->origin.y + (f32)barrelBatter_releaseRingParams[3] * sinf_kludge(angle) / 100000.0f;
        p->sizeX = p->sizeY = (f32)barrelBatter_releaseRingParams[5] / 100000.0f;
        p->colorR = p->colorG = p->colorB = 0xFF;
        p->alpha = barrelBatter_releaseRingParams[9];
        p->velX = 0.0f;
        p->velY = (f32)(barrelBatter_releaseRingParams[12] - rand() % barrelBatter_releaseRingParams[13]);
        p->velY = p->velY / 100000.0f;
        p->velY = p->velY * (f32)(-(rand() % 2 * 2) + 1);
        p->velZ = (f32)(barrelBatter_releaseRingParams[6] - rand() % barrelBatter_releaseRingParams[7]);
        p->velZ = p->velZ / 100000.0f;
        i++;
        p = p->next;
    } while (p != NULL);
}

// .text:0x14A188 size:0x1F4
int barrelBatter_updateReleaseRing(MGEffect* effect) {
    MGParticle* p;
    s32 alpha;
    u32 alive = 0;
    s32 alphaStep;
    s32 remaining;
    f32 sizeStep;

    if (g_System.animationsFrozen != 0) {
        return 0;
    }
    sortParticleGroupByDepth((struct ParticleGroup*)effect);
    p = effect->particles;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    do {
        if (p->life != 0) {
            alpha = p->alpha;
            setParticleXform(p->sizeX, p->sizeY, p->velX);
            drawParticleQuad(p, effect->texture);
            if (barrelBatter_releaseRingParams[2] - p->life < barrelBatter_releaseRingParams[4]) {
                sizeStep = (p->velZ - (f32)barrelBatter_releaseRingParams[5] / 100000.0f) / (f32)barrelBatter_releaseRingParams[4];
                alphaStep = (barrelBatter_releaseRingParams[10] - barrelBatter_releaseRingParams[9]) / barrelBatter_releaseRingParams[4];
            } else {
                remaining = barrelBatter_releaseRingParams[2] - barrelBatter_releaseRingParams[4];
                sizeStep = ((f32)barrelBatter_releaseRingParams[8] / 100000.0f + p->velZ) / (f32)remaining;
                alphaStep = (barrelBatter_releaseRingParams[11] - barrelBatter_releaseRingParams[10]) / remaining;
            }
            alpha += alphaStep;
            if (alpha < 0) {
                alpha = 0;
            }
            if (alpha > 0xFF) {
                alpha = 0xFF;
            }
            p->alpha = alpha;
            p->sizeX += sizeStep;
            p->sizeY = p->sizeX;
            p->velX += p->velY;
            if (--p->life != 0) {
                alive++;
            }
        }
        p = p->next;
    } while (p != NULL);
    return alive == 0;
}

// .text:0x14A164 size:0x24
void barrelBatter_stopReleaseRing(void) {
    freeParticleGroupsOfType(0x24);
}

// .text:0x14A070 size:0xF4
void minigameWinnerStars_setWinners(s32* values, s32 count) {
    u32 i;

    minigameWinnerStars_slots[0] = -1;
    minigameWinnerStars_slots[1] = -1;
    minigameWinnerStars_slots[2] = -1;
    minigameWinnerStars_slots[3] = -1;
    if (count > MG_PLAYER_COUNT || count == 0 || values == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        minigameWinnerStars_slots[i] = values[i];
    }
}

// .text:0x149BA8 size:0x4C8
void minigameWinnerStars_spawn(void) {
    u32 i;
    s8 index;
    MGStarEffect* effect;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES && g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        minigameWinnerStars_params[5] = 930000;
    } else {
        minigameWinnerStars_params[5] = 750000;
    }
    for (i = 0; i < MG_PLAYER_COUNT; i++) {
        index = minigameWinnerStars_slots[i];
        if (index > -1) {
#if VERSION >= VERSION_EU
            minigameWinnerStars_spawnOne(index);
#else
            effect = allocParticleEffect(minigameWinnerStars_update, PARTICLE_PRIORITY_DEFAULT, 0, minigameWinnerStars_params[0], TRUE, 0x25);
            if (effect != NULL) {
                effect->index = index;
                minigameWinnerStars_initEffect(effect);
            }
#endif
        }
    }
}

// .text:0x14975C size:0x44C
void minigameWinnerStars_spawnOne(s8 index) {
    MGStarEffect* effect = allocParticleEffect(minigameWinnerStars_update, PARTICLE_PRIORITY_DEFAULT, 0, minigameWinnerStars_params[0], TRUE, 0x25);

    if (effect != NULL) {
        effect->index = index;
        minigameWinnerStars_initEffect(effect);
    }
}

// .text:0x149340 size:0x41C
void minigameWinnerStars_initEffect(MGStarEffect* effect) {
    MGParticle* p = effect->particles;
    u32 i = 0;

    do {
        p->life = i;
        p->sizeX = (f32)minigameWinnerStars_params[3] / 100000.0f;
        p->sizeY = (f32)minigameWinnerStars_params[4] / 100000.0f;
        minigameWinnerStars_resetParticle(effect, p);
        p->delay = (i % 5 * (minigameWinnerStars_params[0] / 5) + rand() % (minigameWinnerStars_params[0] / 5)) * 2;
        i++;
        p = p->next;
    } while (p != NULL);
}

// .text:0x148FD0 size:0x370
void minigameWinnerStars_resetParticle(MGStarEffect* effect, MGParticle* p) {
    u8 base = minigameWinnerStars_params[6];
    u8 span = 0xFF - minigameWinnerStars_params[6];
    f32* actor = (f32*)hugeAnimStruct.objects[effect->index];
    f32 angle;
    s32 range;
    f32 frameScale = FRAME_SCALE;

    p->origin.x = 0.0f;
    p->origin.y = -(minigameWinnerStars_params[5] / 100000.0f + actor[0x38 / 4]);
    p->origin.z = 0.0f;
    angle = scaleValue(15.0f, (minigameWinnerStars_params[0] / 2 - p->life) / (minigameWinnerStars_params[0] / 2.0f));
    minigameWinnerStars_getLaunchVelocity(p, angle);
    p->rot.x = p->rot.y = p->rot.z = 0.0f;
    range = 1000.0f * (SCALE_TO_FRAME(minigameWinnerStars_params[2], frameScale) / 100000.0f);
    p->spinX = (rand() % range) / 1000.0f;
    p->spinY = (rand() % range) / 1000.0f;
    p->spinZ = (rand() % range) / 1000.0f;
    p->alpha = p->backA = 0xFF;
    p->colorG = base + rand() % span;
    p->colorB = base + rand() % span;
    p->backR = base + rand() % span;
    p->backG = base + rand() % span;
    p->backB = base + rand() % span;
    p->kind = 0;
}

// .text:0x148EF0 size:0xE0
void minigameWinnerStars_getLaunchVelocity(MGParticle* p, f32 degrees) {
    f32 s;
    f32 c;
    f32 angle;
    f32 frameScale = FRAME_SCALE;

    angle = 0.017453292f * degrees;
    s = sinf_kludge(angle);
    c = cosf_kludge(angle);
    p->velX = s * (f32)minigameWinnerStars_params[1] / 100000.0f;
    p->velY = c * (f32)minigameWinnerStars_params[1] / 100000.0f;
    p->velZ = 0.0f;
    SCALE_VEC_TO_FRAME((Vec*)&p->velX, frameScale);
}

// .text:0x14841C size:0xAD4
int minigameWinnerStars_update(MGStarEffect* effect) {
    MGParticle* p = effect->particles;
    f32* actor = ((f32**)hugeAnimStruct.objects)[effect->index];

    minigameWinnerStars_beginDraw();
    do {
        if (p->delay <= 0) {
            minigameWinnerStars_setupMtx(effect, p);
            minigameWinnerStars_drawQuad(p);
            PSVECAdd((Vec*)&p->velX, &p->origin, &p->origin);
            PSVECAdd((Vec*)&p->spinX, (Vec*)&p->rot, (Vec*)&p->rot);
            if (minigameWinnerStars_rollTurn() != FALSE) {
                Vec ref = { 0.0f, 1.0f, 0.0f };
                Vec dir;
                f32 angle;
                f32 jitter;

                memcpy(&dir, &p->velX, sizeof(Vec));
                PSVECNormalize(&dir, &dir);
                angle = 57.29578f * (f32)acos(PSVECDotProduct(&ref, &dir));
                if (dir.x < 0.0f) {
                    angle *= -1.0f;
                }
                jitter = 20.0 * (2.0 * ((f32)rand() / 32767.0f - 0.5));
                if (mgFabs(angle + jitter) > 20.0) {
                    angle = 20.0 * (mgFabs(angle) / angle);
                } else {
                    angle += jitter;
                }
                minigameWinnerStars_getLaunchVelocity(p, angle);
                p->kind++;
            }
            if (-p->origin.y - p->sizeY < actor[0x38 / 4]) {
                minigameWinnerStars_resetParticle(effect, p);
            }
        } else {
            p->delay--;
        }
        p = p->next;
    } while (p != NULL);
    minigameWinnerStars_endDraw();
    return 0;
}

// .text:0x1483D4 size:0x48
E(u8, BOOL) minigameWinnerStars_rollTurn(void) {
    return rand() % 5 == 0;
}

// .text:0x148254 size:0x180
void minigameWinnerStars_setupMtx(MGStarEffect* effect, MGParticle* p) {
    f32 halfW = p->sizeX / 2.0f;
    f32 halfH = p->sizeY / 2.0f;
    f32* actor = (f32*)hugeAnimStruct.objects[effect->index];
    Vec* v = minigameWinnerStars_quadVerts;
    Mtx mtx;
    Vec pos;
    Control ctrl;

    v[1].x = halfW;
    v[0].x = -halfW;
    v[0].y = -halfH;
    v[1].y = -halfH;
    v[2].x = halfW;
    v[2].y = halfH;
    v[3].x = -halfW;
    v[3].y = halfH;
    PSMTXInverse(getCameraByMode(0)->view, mtx);
    mtx[0][1] = mtx[1][0] = mtx[1][2] = mtx[2][1] = 0.0f;
    mtx[1][1] = 1.0f;
    pos.x = p->origin.x;
    pos.y = p->origin.y;
    pos.z = p->origin.z;
    PSMTXMultVecSR(mtx, &pos, &pos);
    ctrl.type = 0;
    CTRLSetRotation(&ctrl, p->rot.x, p->rot.y, p->rot.z);
    CTRLSetTranslation(&ctrl, actor[0x34 / 4] + pos.x, -actor[0x38 / 4] + pos.y, actor[0x3C / 4] + pos.z);
    CTRLBuildMatrix(&ctrl, mtx);
    PSMTXConcat(getCameraByMode(0)->view, mtx, mtx);
    GXLoadPosMtxImm(mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}

// .text:0x1480E0 size:0x174
void minigameWinnerStars_drawQuad(MGParticle* p) {
    s32 i;

    GXSetCullMode(GX_CULL_BACK);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(minigameWinnerStars_quadVerts[i].x, minigameWinnerStars_quadVerts[i].y, minigameWinnerStars_quadVerts[i].z);
        GXColor1u32(BE32(*(u32*)&p->colorR));
    }
    GXSetCullMode(GX_CULL_FRONT);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(minigameWinnerStars_quadVerts[i].x, minigameWinnerStars_quadVerts[i].y, minigameWinnerStars_quadVerts[i].z);
        GXColor1u32(BE32(p->backColor));
    }
}

// .text:0x147F94 size:0x14C
void minigameWinnerStars_beginDraw(void) {
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
}

// .text:0x147E20 size:0x174
void minigameWinnerStars_endDraw(void) {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXLoadPosMtxImm(getCameraByMode(0)->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}

// .text:0x147DFC size:0x24
void minigameWinnerStars_stop(void) {
    freeParticleGroupsOfType(0x25);
}

// .text:0x147CFC size:0x100
void piranhaPanic_spawnBombExplosion(Vec* pos) {
    if (pos != NULL) {
        piranhaPanic_spawnBombExplosionEffect(pos);
    }
}

// .text:0x147C00 size:0xFC
void piranhaPanic_spawnBombExplosionEffect(Vec* pos) {
    MGEffect* existing = findParticleGroup(0, 0x26);
    MGEffect* fresh;
    u8 scratch[0x60];

    if (existing != NULL) {
        fresh = (MGEffect*)allocParticleNodes(scratch, piranhaPanic_bombExplosionParams[2] + piranhaPanic_bombExplosionParams[12], 1);
        if (fresh != NULL) {
            MGParticle* tail;

            piranhaPanic_initBombExplosion(fresh, pos);
            tail = existing->particles;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = fresh->particles;
            existing->count += fresh->count;
        }
    } else {
        fresh = allocParticleEffect(piranhaPanic_updateBombExplosion, PARTICLE_PRIORITY_DEFAULT, 0, piranhaPanic_bombExplosionParams[2] + piranhaPanic_bombExplosionParams[12], TRUE, 0x26);
        if (fresh != NULL) {
            piranhaPanic_initBombExplosion(fresh, pos);
        }
    }
}

// .text:0x147778 size:0x488
void piranhaPanic_initBombExplosion(MGEffect* effect, Vec* pos) {
    s16 delay;
    MGParticle* p;
    u32 i = 0;
    u8 burstCount = piranhaPanic_bombExplosionParams[2];
    u8 ringCount = piranhaPanic_bombExplosionParams[12];
    f64 angle;

    if (pos->y > 0.0f) {
        pos->y *= -1.0f;
    }
    delay = 0;
    effect->texture = *(u32*)&g_MatchHudState[0x6C];
    p = effect->particles;
    do {
        if (i < burstCount) {
            p->kind = MG_BOMB_PARTICLE_BURST;
            p->velX = (i == 0) ? 3.0f : 1.5f;
            p->life = piranhaPanic_bombExplosionParams[1];
            p->sizeX = p->sizeY = (f32)piranhaPanic_bombExplosionParams[4] / 100000.0f * p->velX;
            p->alpha = piranhaPanic_bombExplosionParams[7];
            memcpy(&p->origin, pos, sizeof(Vec));
            if (i != 0) {
                angle = 0.017453292f * (360.0 / (f64)burstCount) * (f64)(i - 1);
                p->origin.x += 1.5f * cosf_kludge(angle);
                p->origin.y += 1.5f * sinf_kludge(angle);
                p->origin.x += 0.5 * ((f32)rand() / 32767.0f - 1.0);
                p->origin.y += 0.5 * ((f32)rand() / 32767.0f - 1.0);
            }
            p->texIndex = piranhaPanic_bombExplosionParams[0];
            p->delay = delay;
        } else {
            p->kind = MG_BOMB_PARTICLE_RING;
            p->life = piranhaPanic_bombExplosionParams[11];
            p->sizeX = p->sizeY = (f32)piranhaPanic_bombExplosionParams[14] / 100000.0f;
            p->alpha = piranhaPanic_bombExplosionParams[17];
            memcpy(&p->origin, pos, sizeof(Vec));
            angle = 0.017453292f * (360.0 / (f64)ringCount) * (f64)(u8)(i - burstCount);
            p->origin.x += 2.5f * cosf_kludge(angle);
            p->origin.y += 2.5f * sinf_kludge(angle);
            p->origin.x += 0.2f * (2.0 * ((f32)rand() / 32767.0f - 0.5));
            p->origin.y += 0.2f * (-1.0f * ((f32)rand() / 32767.0f));
            p->texIndex = piranhaPanic_bombExplosionParams[10];
            p->delay = 5;
        }
        p->colorR = p->colorG = p->colorB = 0xFF;
        delay += 2;
        i++;
        p->_4E = 0;
        p = p->next;
    } while (p != NULL);
}

// .text:0x14737C size:0x3FC
int piranhaPanic_updateBombExplosion(MGEffect* effect) {
    s32 rampLength;
    s32 duration;
    MGParticle* p;
    MGParticle** link;
    MGParticle* removedTail;
    u32 alive = 0;
    s32 alpha;
    s32 alphaStep;
    s32 alphaFrom;
    f32 sizeStep;
    f32 scale;

    p = effect->particles = sortParticleList(effect->particles, effect->count);
    link = &effect->particles;
    removedTail = NULL;
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    do {
        if (p->life != 0) {
            if (p->delay <= 0) {
                if (p->kind == MG_BOMB_PARTICLE_BURST) {
                    rampLength = piranhaPanic_bombExplosionParams[3];
                } else {
                    rampLength = piranhaPanic_bombExplosionParams[13];
                }
                if (p->kind == MG_BOMB_PARTICLE_BURST) {
                    duration = piranhaPanic_bombExplosionParams[1];
                } else {
                    duration = piranhaPanic_bombExplosionParams[11];
                }
                if (p->kind == MG_BOMB_PARTICLE_BURST) {
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
                } else {
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
                }
                setParticleQuadSize(p->sizeX, p->sizeY);
                drawParticleQuad(p, effect->texture);
                alpha = p->alpha;
                if (p->kind == MG_BOMB_PARTICLE_BURST) {
                    scale = p->velX;
                } else {
                    scale = 1.0f;
                }
                if (rampLength > duration - p->life) {
                    sizeStep = ((f32)piranhaPanic_bombExplosionParams[5 + mgBombParamsRow(p)] / 100000.0f -
                                (f32)piranhaPanic_bombExplosionParams[4 + mgBombParamsRow(p)] / 100000.0f) /
                               (f32)rampLength * scale;
                    alphaFrom = piranhaPanic_bombExplosionParams[7 + mgBombParamsRow(p)];
                    alphaStep = (piranhaPanic_bombExplosionParams[8 + mgBombParamsRow(p)] - alphaFrom) / rampLength;
                } else {
                    sizeStep = ((f32)piranhaPanic_bombExplosionParams[6 + mgBombParamsRow(p)] / 100000.0f -
                                (f32)piranhaPanic_bombExplosionParams[5 + mgBombParamsRow(p)] / 100000.0f) /
                               (f32)(duration - rampLength) * scale;
                    alphaFrom = piranhaPanic_bombExplosionParams[8 + mgBombParamsRow(p)];
                    alphaStep = (piranhaPanic_bombExplosionParams[9 + mgBombParamsRow(p)] - alphaFrom) / (duration - rampLength);
                }
                alpha += alphaStep;
                if (alpha < 0) {
                    alpha = 0;
                } else if (alpha > 0xFF) {
                    alpha = 0xFF;
                }
                p->sizeY = p->sizeX += sizeStep;
                p->alpha = alpha;
                p->origin.y -= (p->kind == MG_BOMB_PARTICLE_BURST) ? 0.0f : 0.05f;
                p->life--;
                if (p->life == 0) {
                    *link = p->next;
                    if (removedTail != NULL) {
                        removedTail->next = p;
                    }
                    removedTail = p;
                    p->next = NULL;
                    effect->count--;
                } else {
                    link = &p->next;
                    alive++;
                }
            } else {
                p->delay--;
                link = &p->next;
                alive++;
            }
        }
        p = *link;
    } while (p != NULL);
    return alive == 0;
}

// .text:0x147358 size:0x24
void piranhaPanic_stopBombExplosion(void) {
    freeParticleGroupsOfType(0x26);
}
