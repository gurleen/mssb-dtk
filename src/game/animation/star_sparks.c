#include "game/animation/star_sparks.h"
#include "game/animation/character_anims.h"
#include "main/effects/dust.h"
#define REP_HEADER_DATA_FN getRepHeaderData_starSparks
#include "header_rep_data.h"
#include "game/ball/ball_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/model/model.h"
#include "main/graphics/camera_projection.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/mtx.h"
#include "Dolphin/rand.h"
#include "Dolphin/stl.h"
#include "stl/math.h"
#include "HugeAnimStruct.h"
#include "game/animation/scene_fx.h"
#include "game/ball/ball_visuals.h"
#include "main/effects/particle_effects.h"

// Spark template, copied into a local record before every spawn.
static ParticleSpawnParams starSparkTemplate = {
    0, 0x20, 1, 36, { 0.0f, 0.0f, 0.0f }, 0.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f, 0.25f, 0xFF, 0,
    { 0.0f, 0.0f, 0.0f }, { 0xFF, 0xFF, 0xFF }, 0,
};
// Bone node ids picked at random for the star-spark collision offset (23 entries + pad byte).
#define STAR_SPARK_BODY_PART_COUNT 23
// Default bone node for a star spark: used when the picked body part has no collision offset, and as the fixed anchor of the ring. It is also starSparkBodyParts[0].
#define STAR_SPARK_DEFAULT_BONE_NODE 4
static u8 starSparkBodyParts[0x18] = {
    0x04, 0x05, 0x06, 0x07, 0x08, 0x10, 0x11, 0x12, 0x13, 0x14, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x00,
};

typedef struct _MagiDrawItem {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ AnimObject* obj;
    /*0x18*/ s16 frame;
    /*0x1A*/ u8 _1A;
    /*0x1B*/ E(u8, BOOL) started;
} MagiDrawItem;

static struct {
    s8 count;
    u8 _pad[0x1F];
} starSparkSpawnCounter;

typedef struct _FieldingDrawItem {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ AnimObject* obj;
    /*0x18*/ s16 frame;
    /*0x1A*/ s8 kind;
    /*0x1B*/ E(u8, BOOL) started;
} FieldingDrawItem;


static inline void fieldingSpawnSpark(FieldingDrawItem *item) {
    ParticleSpawnParams spark;
    s8 node;
    AnimObject *obj;
    Vec offset;

    node = (s8)starSparkBodyParts[(u32)rand() % STAR_SPARK_BODY_PART_COUNT];
    obj = item->obj;
    memset(&offset, 0, sizeof(offset));
    memcpy(&spark, &starSparkTemplate, sizeof(spark));
    spark.texture = (u32)effectTexture;
    if (!getAnimationCollisionOffset(obj->objIndex, node, &offset)) {
        memset(&offset, 0, EU_VALUE(0, sizeof(offset))); // clears nothing in the European release
        getAnimationCollisionOffset(obj->objIndex, STAR_SPARK_DEFAULT_BONE_NODE, &offset);
    }
    memcpy(&spark.pos, &offset, sizeof(offset));
    spark.color[0] = (u8)(rand() % 256);
    spark.color[1] = (u8)(rand() % 256);
    spark.color[2] = (u8)(rand() % 256);
    spawnSparkParticles(&spark);
    item->started = TRUE;
}

// .text:0x001682AC size:0x168
void starSparks_startForFieldingAbility(void *anim, s8 kind) {
    DrawingSceneStruct *item = NULL;

    if (anim == NULL) {
        return;
    }
    switch (kind) {
    case FIELDING_ABILITY_WALL_JUMP:
        item = insertSceneTask(starSparks_updateWallJump, 0xFFFA);
        break;
    case FIELDING_ABILITY_WALL_CLAMBER:
        item = insertSceneTask(starSparks_updateWallClamber, 0xFFFA);
        break;
    case FIELDING_ABILITY_LASER:
        item = insertSceneTask(starSparks_updateLaserThrow, 0xFFFA);
        break;
    case FIELDING_ABILITY_SLIDING_CATCH:
        item = insertSceneTask(starSparks_updateSlidingCatch, 0xFFFA);
        break;
    case FIELDING_ABILITY_SUPER_CATCH:
        item = insertSceneTask(starSparks_updateSuperCatch, 0xFFFA);
        break;
    case FIELDING_ABILITY_TONGUE_CATCH:
        item = insertSceneTask(starSparks_updateTongueCatch, 0xFFFA);
        break;
    case FIELDING_ABILITY_SUPER_JUMP:
        item = insertSceneTask(starSparks_updateSuperJump, 0xFFFA);
        break;
    case FIELDING_ABILITY_BODY_CHECK:
        item = insertSceneTask(starSparks_spawnBodyCheckRing, 0xFFFA);
        break;
    case FIELDING_ABILITY_BALL_DASH:
        item = insertSceneTask(starSparks_updateBallDash, 0xFFFA);
        break;
    case FIELDING_ABILITY_MAGICAL_CATCH:
        item = insertSceneTask(starSparks_updateMagicalCatch, 0xFFFA);
        break;
    }
    if (item != NULL) {
        FieldingDrawItem *drawItem = (FieldingDrawItem *)item;

        drawItem->obj = anim;
        drawItem->frame = 0;
        drawItem->kind = kind;
        drawItem->started = FALSE;
    }
}

// .text:0x001680D4 size:0x1D8
void starSparks_updateWallJump(void) {
    FieldingDrawItem *item = (FieldingDrawItem *)currentDrawingItem;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else if (item->obj->animId == CHARACTER_ANIM_JUMP || (u16)(item->obj->animId - CHARACTER_ANIM_WALL_DROP) <= 3 ||
               item->obj->animId == CHARACTER_ANIM_WALL_ACTION_C) {
        fieldingSpawnSpark(item);
    } else if (item->started) {
        removeCurrentDrawingItem();
    }
}

// .text:0x00167F14 size:0x1C0
void starSparks_updateWallClamber(void) {
    FieldingDrawItem *item = (FieldingDrawItem *)currentDrawingItem;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else if (item->obj->animId == CHARACTER_ANIM_JUMP) {
        fieldingSpawnSpark(item);
    } else if (item->started) {
        removeCurrentDrawingItem();
    }
}

// .text:0x00167D4C size:0x1C8
void starSparks_updateSlidingCatch(void) {
    FieldingDrawItem *item = (FieldingDrawItem *)currentDrawingItem;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else if (item->obj->animId == CHARACTER_ANIM_SLIDING_CATCH || item->obj->animId == CHARACTER_ANIM_SLIDING_CATCH_THROW) {
        fieldingSpawnSpark(item);
    } else if (item->started) {
        removeCurrentDrawingItem();
    }
}

// .text:0x00167CC4 size:0x88
void starSparks_updateLaserThrow(void) {
    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else if (g_Ball.ballState == BALL_STATE_THROWN) {
        starSparks_spawnAtBall();
    } else {
        removeCurrentDrawingItem();
    }
}

// .text:0x001678A8 size:0x41C mapped:0x807A693C
void starSparks_updateSuperCatch(void) {
    MagiDrawItem* item = (MagiDrawItem*)currentDrawingItem;
    int i;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else {
        s16 animId = item->obj->animId;
        if ((animId >= CHARACTER_ANIM_TRACK_FLY_BALL_FORWARD && animId <= CHARACTER_ANIM_RUNNING_CATCH_SIDE_B) || (animId >= CHARACTER_ANIM_CATCH_CENTRE_HIGH && animId <= CHARACTER_ANIM_SLIDING_CATCH)) {
            ParticleSpawnParams p;
            Vec offset = { 0.0f, 0.0f, 0.0f };
            Vec v;
            f32 angle;
            f32 scale;

            memcpy(&p, &starSparkTemplate, sizeof(p));
            for (i = 0; i < 1; i++) {
                p.texture = (u32)effectTexture;
                p.sizeEnd = p.sizeStart;
                angle = 0.0f;
                angle += 45.0 * (2.0 * (rand() / 32767.0f - 0.5));
                angle -= 57.29578f * item->obj->rotation.y;
                angle = 0.017453292f * angle;
                v.x = -sinf_kludge(angle);
                v.y = 1.0f;
                v.z = cosf_kludge(angle);
                scale = 0.1f + 0.03f * (2.0 * (rand() / 32767.0f - 0.5));
                v.x *= scale;
                v.z *= scale;
                scale = 0.1f + 0.03f * (2.0 * (rand() / 32767.0f - 0.5));
                v.y *= scale;
                memcpy(&p.vel, &v, sizeof(Vec));
                p.velScale = 1.0f;
                p.acc.z = 0.0f;
                p.acc.x = 0.0f;
                p.acc.y = 1.0f;
                p.accScale = -0.0044f;
                getAnimationCollisionOffset(item->obj->objIndex, (s8)starSparkBodyParts[rand() % (sizeof(starSparkBodyParts) - 1)], &offset);
                memcpy(&p.pos, &offset, sizeof(Vec));
                memset(&offset, 0, sizeof(Vec));
                p.color[0] = rand() % 256;
                p.color[1] = rand() % 256;
                p.color[2] = rand() % 256;
                spawnSparkParticles(&p);
            }
            item->started = TRUE;
        } else if (item->started != FALSE) {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x001674D0 size:0x3D8 mapped:0x807A6564
void starSparks_updateTongueCatch(void) {
    MagiDrawItem* item = (MagiDrawItem*)currentDrawingItem;
    u32 i;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else {
        s16 animId = item->obj->animId;
        if (animId == CHARACTER_ANIM_SLIDING_CATCH || animId == CHARACTER_ANIM_SLIDING_CATCH_THROW) {
            if (g_Ball.ballState == BALL_STATE_HIT) {
                ParticleSpawnParams p;
                Mtx mtx;
                Vec offset = { 0.0f, 0.0f, 0.0f };
                Vec vel;
                Vec tmp;
                getAnimationCollisionOffset(item->obj->objIndex, 0x2F, &offset);
                vel.x = -1.0f * -sinf_kludge(-item->obj->rotation.y);
                vel.z = -1.0f * cosf_kludge(-item->obj->rotation.y);
                vel.y = -g_Ball.ballPosition.y - offset.y;
                vel.x = 5.0f * vel.x * ((f32)item->frame / 10.0f);
                vel.z = 5.0f * vel.z * ((f32)item->frame / 10.0f);
                vel.y = vel.y * ((f32)item->frame / 10.0f);
                PSVECAdd(&vel, &offset, &vel);
                memcpy(&p, &starSparkTemplate, sizeof(p));
                p.texture = (u32)effectTexture;
                PSMTXInverse(getCameraByMode(0)->view, mtx);
                for (i = 0; i < 5; i++) {
                    tmp.x = 0.5f * (2.0f * (rand() / 32767.0f - 0.5f));
                    tmp.y = 0.5f * (2.0f * (rand() / 32767.0f - 0.5f));
                    tmp.z = 0.0f;
                    PSMTXMultVecSR(mtx, &tmp, &tmp);
                    PSVECAdd(&tmp, &vel, &tmp);
                    memcpy(&p.pos, &tmp, sizeof(Vec));
                    p.color[0] = rand() % 256;
                    p.color[1] = rand() % 256;
                    p.color[2] = rand() % 256;
                    spawnSparkParticles(&p);
                }
            } else {
                removeCurrentDrawingItem();
            }
            item->started = TRUE;
            item->frame++;
        } else if (item->started != FALSE) {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x00167178 size:0x358 mapped:0x807A620C
void starSparks_spawnBodyCheckRing(void) {
    MagiDrawItem* item = (MagiDrawItem*)currentDrawingItem;
    ParticleSpawnParams p;
    Mtx mtx;
    Vec offset = { 0.0f, 0.0f, 0.0f };
    Vec dir;
    u32 i;
    f32 angle;
    f32 speed;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else {
        getAnimationCollisionOffset(item->obj->objIndex, STAR_SPARK_DEFAULT_BONE_NODE, &offset);
        PSMTXInverse(getCameraByMode(0)->view, mtx);
        memcpy(&p, &starSparkTemplate, sizeof(p));
        memcpy(&p.pos, &offset, sizeof(Vec));
        p.texture = (u32)effectTexture;
        p.sizeEnd = p.sizeStart;
        for (i = 0; i < 20; i++) {
            angle = 18.0 * i;
            angle += 9.0 * (2.0 * (rand() / 32767.0f - 0.5));
            angle = 0.017453292f * angle;
            dir.x = cosf_kludge(angle);
            dir.y = sinf_kludge(angle);
            dir.z = 0.0f;
            PSMTXMultVecSR(mtx, &dir, &dir);
            speed = 0.03f * (2.0 * (rand() / 32767.0f - 0.5)) + 0.1f;
            memcpy(&p.vel, &dir, sizeof(Vec));
            p.velScale = speed;
            p.color[0] = rand() % 256;
            p.color[1] = rand() % 256;
            p.color[2] = rand() % 256;
            spawnSparkParticles(&p);
        }
        removeCurrentDrawingItem();
    }
}

// .text:0x00166FCC size:0x1AC mapped:0x807A6060
void starSparks_updateSuperJump(void) {
    MagiDrawItem* item = (MagiDrawItem*)currentDrawingItem;
    s16 animId;
    s8 node;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else {
        animId = item->obj->animId;
        if (animId == CHARACTER_ANIM_JUMP || animId == CHARACTER_ANIM_CLAMBER) {
            node = starSparkBodyParts[(u32)rand() % STAR_SPARK_BODY_PART_COUNT];
            starSparks_spawnAtBone(item->obj, node);
        } else {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x00166E04 size:0x1C8 mapped:0x807A5E98
void starSparks_updateBallDash(void) {
    MagiDrawItem* item = (MagiDrawItem*)currentDrawingItem;
    s16 animId;
    s8 node;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else {
        animId = item->obj->animId;
        if (animId == CHARACTER_ANIM_RUN_WITH_BALL || (g_Ball.ballState == BALL_STATE_HELD && (animId == CHARACTER_ANIM_RUN || animId == CHARACTER_ANIM_MOVE_SLOWLY))) {
            node = starSparkBodyParts[(u32)rand() % STAR_SPARK_BODY_PART_COUNT];
            starSparks_spawnAtBone(item->obj, node);
        } else {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x00166D40 size:0xC4 mapped:0x807A5DD4
void starSparks_updateMagicalCatch(void) {
    MagiDrawItem* item = (MagiDrawItem*)currentDrawingItem;
    s16 animId;
    s8 node;

    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        removeCurrentDrawingItem();
    } else {
        animId = item->obj->animId;
        if ((animId == CHARACTER_ANIM_SLIDING_CATCH || animId == CHARACTER_ANIM_SLIDING_CATCH_THROW) && g_Ball.ballState == BALL_STATE_HIT) {
            starSparks_spawnAtBall();
            item->started = TRUE;
        } else if (item->started != FALSE) {
            removeCurrentDrawingItem();
        }
    }
}

// .text:0x00166C30 size:0x110 mapped:0x807A5CC4
void starSparks_spawnAtBone(AnimObject* obj, s8 node) {
    ParticleSpawnParams p;
    Vec offset;

    memset(&offset, 0, sizeof(Vec));
    memcpy(&p, &starSparkTemplate, sizeof(p));
    p.texture = (u32)effectTexture;
    if (!getAnimationCollisionOffset(obj->objIndex, node, &offset)) {
        memset(&offset, 0, EU_VALUE(0, sizeof(Vec))); // clears nothing in the European release
        getAnimationCollisionOffset(obj->objIndex, STAR_SPARK_DEFAULT_BONE_NODE, &offset);
    }
    memcpy(&p.pos, &offset, sizeof(Vec));
    p.color[0] = rand() % 256;
    p.color[1] = rand() % 256;
    p.color[2] = rand() % 256;
    spawnSparkParticles(&p);
}

// .text:0x0016699C size:0x294 mapped:0x807A5A30
void starSparks_spawnAtBall(void) {
    ParticleSpawnParams p;
    Mtx mtx;
    Vec offset;
#if VERSION >= VERSION_US
    Vec tmp;
    BallModel* model;
#else
    BallModel* model = &BALL_MODELS[0];
#endif

    memset(&offset, 0, sizeof(Vec));
    memcpy(&p, &starSparkTemplate, sizeof(p));
    p.texture = (u32)effectTexture;
    offset.x = 2.0f * (((f32)rand() / 32767.0f) - 0.5f);
    offset.y = 0.5f * (2.0f * (((f32)rand() / 32767.0f) - 0.5f));
    PSMTXInverse(getCameraByMode(0)->view, mtx);
    PSMTXMultVecSR(mtx, &offset, &offset);
#if VERSION >= VERSION_US
    switch (g_Ball.currentStarSwing) {
    case CAPTAIN_STAR_TYPE_DK:
        model = &BALL_MODELS[7];
        break;
    case CAPTAIN_STAR_TYPE_DIDDY:
        model = &BALL_MODELS[7];
        break;
    case CAPTAIN_STAR_TYPE_BOWSER:
        model = &BALL_MODELS[10];
        break;
    case CAPTAIN_STAR_TYPE_BOWSERJR:
        model = &BALL_MODELS[11];
        break;
    case CAPTAIN_STAR_TYPE_YOSHI:
        model = &BALL_MODELS[8];
        break;
    case CAPTAIN_STAR_TYPE_BIRDO:
        model = &BALL_MODELS[9];
        break;
    default:
        model = &BALL_MODELS[0];
        break;
    }
    memcpy(&tmp, &model->pos, sizeof(Vec));
    offset.x += tmp.x;
    offset.y += tmp.y;
    offset.z += tmp.z;
#else
    offset.x += model->pos.x;
    offset.y += model->pos.y;
    offset.z += model->pos.z;
#endif
    memcpy(&p.pos, &offset, sizeof(Vec));
    p.color[0] = rand() % 256;
    p.color[1] = rand() % 256;
    p.color[2] = rand() % 256;
    spawnSparkParticles(&p);
}

// .text:0x0016696C size:0x30 mapped:0x807A5A00
void starSparks_startMagikoopaBall(void) {
    insertSceneTask(starSparks_updateMagikoopaBall, 0xFFFA);
}

// .text:0x0016689C size:0xD0 mapped:0x807A5930
void starSparks_updateMagikoopaBall(void) {
    if (g_d_GameSettings.matchUnloaded != 0 || g_SceneEffects.paused != 0) {
        removeCurrentDrawingItem();
    } else if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL || g_GameLogic.framesOfExitingToMenu != 0 ||
               g_Ball.fielderWBallIndex < 0) {
        removeCurrentDrawingItem();
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_Minigame.TF_ballDespawnedInd != 0) {
        removeCurrentDrawingItem();
    } else if (g_Ball.ballState != BALL_STATE_HELD) {
        removeCurrentDrawingItem();
    } else {
        starSparks_spawnAtBall();
    }
}

// .text:0x001666B0 size:0x1EC mapped:0x807A5744
void starSparks_spawnAtPos(Vec* pos) {
    ParticleSpawnParams p;
    Vec v;

    if (++starSparkSpawnCounter.count >= 5) {
        memset(&p, 0, sizeof(p));
        memcpy(&p, &starSparkTemplate, sizeof(p));
        memcpy(&v, pos, sizeof(Vec));
        p.sizeEnd = 0.2f * p.sizeStart;
        if (v.y > 0.0f) {
            v.y *= -1.0f;
        }
        starSparkSpawnCounter.count = 0;
        p.texture = (u32)effectTexture;
        v.x += 5.0f * ((f32)rand() / 32767.0f - 0.5f);
        v.y -= 3.0f * ((f32)rand() / 32767.0f);
        v.z -= 0.45f;
        memcpy(&p.pos, &v, sizeof(Vec));
        p.color[0] = rand() % 256;
        p.color[1] = rand() % 256;
        p.color[2] = rand() % 256;
        spawnSparkParticles(&p);
    }
}
