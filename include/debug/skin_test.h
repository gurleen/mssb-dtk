#ifndef __DEBUG_SKIN_TEST_H_
#define __DEBUG_SKIN_TEST_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "Dolphin/GX/GXTypes.h"
#include "main/model/actor_object.h"
#include "main/system/scene_task_list.h"
#include "debug/debug_camera.h"
#include "debug/debug_model.h"
#include "C3/geoPalette.h"
#include "main/ui/ui_records.h"

struct DrawCallbackNode;

typedef struct Particle {
    /*0x00*/ struct Particle *next;
    /*0x04*/ Vec pos;
    /*0x10*/ Vec vel;
    /*0x1C*/ Vec rot;
    /*0x28*/ Vec rotVel;
    /*0x34*/ f32 unk34;
    /*0x38*/ f32 sizeX;
    /*0x3C*/ f32 sizeY;
    /*0x40*/ union {
        u32 word;
        u8 b[4];
    } col0;
    /*0x44*/ union {
        u32 word;
        u8 b[4];
    } col1;
    /*0x48*/ s16 life;
    /*0x4A*/ s16 index;
} Particle;

/* Speed, spin and size are in units of 1/100000. */
typedef struct SkinTestParticleParams {
    s32 count;
    s32 speed;
    s32 spin;
    s32 width;
    s32 height;
    s32 minColor; // lowest value of a random colour component
} SkinTestParticleParams;

typedef struct ParticleEffect {
    /*0x00*/ u8 pad00[0xC];
    /*0x0C*/ Particle *head;
    /*0x10*/ u8 pad10[4];
    /*0x14*/ u16 flags;
} ParticleEffect;

typedef struct ParticleSortEntry {
    Particle *particle;
    f32 depth;
} ParticleSortEntry;

/* What is drawn, by the mode names in gSkinTestModeNames. */
enum SKIN_BONES {
    SKIN_BONES_MIX,
    SKIN_BONES_BONE_ONLY,
    SKIN_BONES_MODEL_ONLY,
    SKIN_BONES_COUNT,
};

/* Rows of the test's menu. The colour rows need SKIN_ROW_OWN_DRAW to be on. */
enum SKIN_ROW {
    SKIN_ROW_MODEL,
    SKIN_ROW_BONE_MODE,
    SKIN_ROW_CONTROL, // the pad moves the camera or the model
    SKIN_ROW_TEXTURES,
    SKIN_ROW_FOG,
    SKIN_ROW_PARTICLES,
    SKIN_ROW_OWN_DRAW, // skinTest_drawActorTable in place of drawActorObjectTable
    SKIN_ROW_RED,
    SKIN_ROW_GREEN,
    SKIN_ROW_BLUE,
    SKIN_ROW_ALPHA,
    SKIN_ROW_COUNT,
};

/* What the pad moves. Same order as gSkinTestModeNames. */
enum SKIN_CONTROL {
    SKIN_CONTROL_CAMERA,
    SKIN_CONTROL_MODEL,
    SKIN_CONTROL_COUNT,
};

typedef struct SkinTestScene {
    /*0x00*/ void (*func)(void);
    /*0x04*/ u8 pad04[8];
    /*0x0C*/ DrawingSceneStruct *parent;
    /*0x10*/ s16 state;
    /*0x12*/ u8 pad12[2];
    /*0x14*/ u8 slot;
    /*0x15*/ E(u8, SKIN_ROW) cursor;
    /*0x16*/ E(u8, SKIN_BONES) boneMode;
    /*0x17*/ E(u8, SKIN_CONTROL) moveModel; // the pad moves the model, not the camera
    /*0x18*/ u8 showTextures;
} SkinTestScene;

typedef struct DbgView {
    /*0x00*/ u8 pad00[0x10];
    /*0x10*/ Mtx mtx;
    /*0x40*/ u8 visible[24];
    /*0x58*/ u8 pad58[0x40];
} DbgView;

int getGXCompTypeSize(u8 fmt);
void skinTest_drawParticle(Particle *p);
int compareParticleDepth(const void *a, const void *b);
Particle *sortParticlesByDepth(Particle *head, u32 count);
void skinTest_restoreDrawState(void);
void skinTest_setupParticleDraw(void);
int skinTest_updateParticles(ParticleEffect *effect);
void skinTest_setParticleVelocity(Particle *p, f32 angle);
void skinTest_respawnParticle(Particle *p);
void skinTest_initParticles(ParticleEffect *effect);
void skinTest_spawnParticles(void);
void fn_1_1994C(void);
void skinTest_drawDisplayObject(struct DODisplayObj *obj, Mtx cam);
void skinTest_drawActor(ActorObjectEntry *entry, Mtx cam);
void skinTest_drawActorTable(ActorObjectTable *table, Mtx cam);
void skinTest_drawTextures(void);
void skinTest_drawBones(struct DrawCallbackNode* node);
void skinTest_drawBoneMarker(Mtx obj, Mtx cam, u8 r, u8 g, u8 b, u8 a);
void skinTest_drawFloorGrid(struct DrawCallbackNode* node);
void skinTest_updateLights(void);
void skinTest_initLights(void);
void skinTest_moveModel(void);
void skinTest_updateCamera(void);
void skinTest_resetCamera(void);
void skinTest_handleInput(void);
void skinTest_update(void);
void skinTest_setupModels(void);
void skinTest_loadModels(void);
void skinTest_setActorLights(ActorObjectEntry *entry);
void fn_1_1D10C(void);
void skinTest_drawModels(void);
void skinTest_loadModelsTask(void);
void skinTest_initSlots(void);
void skinTest_init(void);

#endif // !__DEBUG_SKIN_TEST_H_
