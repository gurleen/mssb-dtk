#ifndef __GAME_STADIUM_STA_C5_H_
#define __GAME_STADIUM_STA_C5_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "game/ball/collision_primitives.h"
#include "game/stadium/stadium_framework.h"
#include "main/model/actor_object.h"

// Types of DK Jungle object (byte 0x9D of a stadium object).
typedef enum _DK_OBJ_TYPE {
    DK_OBJ_BARREL = 0,
    DK_OBJ_CANNON = 1,
    DK_OBJ_KLAPTRAP = 2,
    DK_OBJ_UPPER_SURFACE = 3,
    DK_OBJ_LOWER_SURFACE = 4,
    DK_OBJ_BACKGROUND = 5,
} DK_OBJ_TYPE;

#define DK_OBJECT_COUNT 25
#define DK_PLACEMENT_END 6 // type of the entry after the last one in a placement table

typedef enum _DK_BARREL_STATE {
    DK_BARREL_LOADED = 0,
    DK_BARREL_ROLLING = 1,
    DK_BARREL_BREAKING = 2,
} DK_BARREL_STATE;

typedef enum _DK_CANNON_MODE {
    DK_CANNON_IDLE = 0,
    DK_CANNON_FIRE_ON_FALL = 1, // fires once the ball starts to fall
    DK_CANNON_FIRE_ON_PASS = 2, // fires once the ball is more than 52 from home plate
    DK_CANNON_RECOIL = 3,
} DK_CANNON_MODE;

typedef enum _DK_KLAPTRAP_STATE {
    DK_KLAPTRAP_TURNING = 0,
    DK_KLAPTRAP_WALKING = 1,
    DK_KLAPTRAP_CHASING = 2,
    DK_KLAPTRAP_ATTACHED = 3,
    DK_KLAPTRAP_LAUNCHED = 4,
    DK_KLAPTRAP_FLATTENED = 5,
    DK_KLAPTRAP_BLINKING_OUT = 6,
} DK_KLAPTRAP_STATE;

typedef struct _DKJungleKlaptrapData {
    /*0x00*/ Vec pos;
    /*0x0C*/ f32 rotY;
    /*0x10*/ E(u8, DK_OBJ_TYPE) type;
    /*0x11*/ u8 _11;
    /*0x12*/ u8 _12;
    /*0x13*/ u8 _13;
    /*0x14*/ u8 zone;
    /*0x15*/ u8 _15[3];
} DKJungleKlaptrapData; // size: 0x18

typedef struct _DKJungleKlaptrap {
    /*0x00*/ u8 ctrlType;
    /*0x01*/ u8 _01[0x73];
    /*0x74*/ ActorObjectEntry* model;
    /*0x78*/ u8 _78[0x90 - 0x78];
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91[8];
    /*0x99*/ u8 isReset;
    /*0x9A*/ u8 _9A[2];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, DK_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ Vec pos;
    /*0xAC*/ f32 yaw;
    /*0xB0*/ f32 pitch;
    /*0xB4*/ f32 turnAngle;
    /*0xB8*/ f32 hitAngle;
    /*0xBC*/ f32 velY;
    /*0xC0*/ u8 attachSlot;
    /*0xC1*/ s8 targetFielder;
    /*0xC2*/ u8 targetCharId;
    /*0xC3*/ s8 targetOwnerId;
    /*0xC4*/ s8 turnDir;
    /*0xC5*/ u8 zone;
    /*0xC6*/ u8 state;
    /*0xC7*/ u8 timer;
    /*0xC8*/ u8 awarded;
} DKJungleKlaptrap;

// Entry of the hugeAnimStruct object table at +0x2C50 that a klaptrap can be carried by.
typedef struct _DKJungleCarrier {
    /*0x000*/ u8 _000[0x44];
    /*0x044*/ f32 rotY;
    /*0x048*/ u8 _048[US_JP_DEMO(0x254, 0x254, 0x252) - 0x48]; // the demos have no CharacterModel.forcedAnimFrame
    /*0x254*/ s8 animIdx;
    /*0x255*/ s8 ownerId;
    /*0x256*/ u8 _256[4];
    /*0x25A*/ u8 fieldingArm;
    /*0x25B*/ u8 _25B[2];
    /*0x25D*/ u8 drawMode;
} DKJungleCarrier;

// Barrel object in stadiumObjectCollision.objects; shares its leading layout with DKJungleKlaptrap.
typedef struct _DKJungleBarrel {
    /*0x00*/ u8 ctrlType;
    /*0x01*/ u8 _01[0x73];
    /*0x74*/ ActorObjectEntry* model;
    /*0x78*/ u8 _78[0x90 - 0x78];
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91[8];
    /*0x99*/ u8 isReset;
    /*0x9A*/ u8 _9A[2];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, DK_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ Vec pos;
    /*0xAC*/ f32 launcherX;
    /*0xB0*/ f32 launcherZ;
    /*0xB4*/ f32 yaw;
    /*0xB8*/ f32 velY;
    /*0xBC*/ f32* cannonYaw;
    /*0xC0*/ u8 _C0;
    /*0xC1*/ u8 state;
    /*0xC2*/ u8 actorIndices[2];
    /*0xC4*/ u8 splashTimer;
    /*0xC5*/ u8 objectIndex;
} DKJungleBarrel;

typedef struct _DKJungleCannonEmitter {
    /*0x00*/ u8 _00[8];
    /*0x08*/ u32 update;
} DKJungleCannonEmitter;

// Cannon object in stadiumObjectCollision.objects; shares its leading layout with DKJungleBarrel.
typedef struct _DKJungleCannon {
    /*0x00*/ u8 ctrlType;
    /*0x01*/ u8 _01[0x7B];
    /*0x7C*/ void (*update)(struct _StadiumObject* obj);
    /*0x80*/ u8 _80[0x99 - 0x80];
    /*0x99*/ u8 isReset;
    /*0x9A*/ u8 _9A[2];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, DK_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ DKJungleBarrel* barrel;
    /*0xA4*/ DKJungleCannonEmitter* emitter;
    /*0xA8*/ Vec pos;
    /*0xB4*/ Vec vel;
    /*0xC0*/ f32 yaw;
    /*0xC4*/ u8 mode;
    /*0xC5*/ u8 objectIndex;
} DKJungleCannon;

typedef struct _DKJungleSmokeParticle {
    /*0x00*/ struct _DKJungleSmokeParticle* next;
    /*0x04*/ Vec pos;
    /*0x10*/ Vec vel;
    /*0x1C*/ f32 spinSpeed;
    /*0x20*/ f32 angle;
    /*0x24*/ f32 spinDir;
    /*0x28*/ f32 burstSize;
    /*0x2C*/ f32 finalSize;
    /*0x30*/ u8 _30[0x38 - 0x30];
    /*0x38*/ f32 width;
    /*0x3C*/ f32 height;
    /*0x40*/ u8 color[3];
    /*0x43*/ u8 alpha;
    /*0x44*/ u8 _44[4];
    /*0x48*/ s16 startDelay;
    /*0x4A*/ s16 framesLeft;
    /*0x4C*/ u8 _4C;
    /*0x4D*/ u8 _4D;
    /*0x4E*/ u8 _4E;
    /*0x4F*/ u8 index;
} DKJungleSmokeParticle; // size: 0x50

typedef struct _DKJungleSmokeEmitter {
    /*0x00*/ u8 _00[0x0C];
    /*0x0C*/ DKJungleSmokeParticle* particles;
    /*0x10*/ u32 texture;
} DKJungleSmokeEmitter;

typedef struct _DKJungleZoneCorner {
    /*0x00*/ f32 x;
    /*0x04*/ f32 z;
} DKJungleZoneCorner;

typedef struct _DKJungleBarrelLauncher {
    /*0x00*/ Vec pos;
    /*0x0C*/ f32 rotY;
    /*0x10*/ E(u8, DK_OBJ_TYPE) type;
    /*0x11*/ u8 _11[3];
} DKJungleBarrelLauncher; // size: 0x14

// One entry of the drawBufferIndex-indexed function table.
typedef struct _DKJungleDrawFuncEntry {
    /*0x00*/ u32 tag;
    /*0x04*/ void (*func)(void* node);
} DKJungleDrawFuncEntry; // size: 0x8

typedef struct _DKJungleDrawFuncTable {
    /*0x00*/ DKJungleDrawFuncEntry entries[2];
} DKJungleDrawFuncTable; // size: 0x10



void dkJungle_updateAmbientSound(void);
int dkJungle_getComponentSize(u8 flags);
void dkJungle_setupScreenTexGen(struct DODisplayObj* dispObj, Mtx view);
void dkJungle_updateDistortionSway(void);
void dkJungle_drawDistortionDispObj(struct DODisplayObj* dispObj, Mtx view);
void dkJungle_setupDistortionWarp(Vec* pos);
void dkJungle_updateNoiseTexture(void);
void dkJungle_initNoiseTexture(void);
#if VERSION >= VERSION_JP // the demos draw the distortion just before the lower water surface, not in a task of its own
void dkJungle_drawDistortion(void* node);
void dkJungle_distortionTask(void);
void dkJungle_disableZWrite(StadiumObject* obj);
#else
void dkJungle_drawDistortion(void);
void dkJungle_distortionTask(StadiumObject* obj);
#endif
// Takes void*: sta_c5.c passes entries that are not DrawCallbackNode, so graphic.h does not fit.
void addDrawCallback(s32 arg0, void* arg1);
void fn_3_EEFD0(void);
void dkKlaptrapOnHitByBall(int idx, int collisionType, void* hit);
void fn_3_EF218(void);
void dkKlaptrapSpawnSplash(DKJungleKlaptrap* obj);
void dkKlaptrapSetAnimBank(StadiumObject* obj, u8 idx);
void dkKlaptrapStartTurnHome(DKJungleKlaptrap* obj);
u8 isPosOutsideKlaptrapZone(Vec pos, u8 zone);
BOOL dkKlaptrapWouldLeaveZone(Vec pos, u8 zone);
void dkKlaptrapBlinkOut(DKJungleKlaptrap* obj);
void dkKlaptrapFlatten(DKJungleKlaptrap* obj);
void dkKlaptrapLaunchedUpdate(DKJungleKlaptrap* obj);
void dkKlaptrapFollowFielder(DKJungleKlaptrap* obj);
void dkKlaptrapAttachedTask(void);
void dkKlaptrapChaseUpdate(DKJungleKlaptrap* obj);
void dkKlaptrapRoamUpdate(DKJungleKlaptrap* obj);
void dkKlaptrapUpdate(StadiumObject* o);
void dkKlaptrapStopAnimation(StadiumObject* obj);
void dkKlaptrapMoveHome(DKJungleKlaptrap* obj);
void dkKlaptrapReset(DKJungleKlaptrap* obj);
void dkBarrelOnHitByBall(int idx, int collisionType, void* hit);
void dkBarrelBreakUpdate(DKJungleBarrel* obj);
void dkBarrelStartBreak(DKJungleBarrel* obj);
void dkBarrelUpdate(DKJungleBarrel* barrel);
void dkBarrelSpawnSplashes(DKJungleBarrel* barrel);
void dkBarrelKnockFielder(DKJungleBarrel* barrel, s8 fielderIdx);
s32 dkBarrel_collisionWithFielder(DKJungleBarrel* barrel);
void dkBarrelCheckKlaptrapHit_unused(DKJungleBarrel* barrel, DKJungleKlaptrap* klaptrap);
void dkBarrelAdvanceMotion(DKJungleBarrel* barrel);
void dkBarrelSetPath(DKJungleBarrel* barrel, f32 x, f32 z);
void dkBarrelLaunch(DKJungleBarrel* barrel, f32 x, f32 z);
u32 binomialCoefficient(u32 n, u32 k);
void initBinomialTable(void);
void fn_3_F3A04(StadiumObject* obj);
void dkBarrelSetTransform(DKJungleBarrel* obj, f32 x, f32 y, f32 z, f32 angle);
void dkBarrelMoveToLauncher(DKJungleBarrel* obj);
void dkBarrelReset(DKJungleBarrel* obj);
BOOL dkBarrelSmokeUpdate(DKJungleSmokeEmitter* emitter);
void dkBarrelSmokeInit(DKJungleSmokeEmitter* emitter);
void dkBarrelSpawnSmoke(void);
void dkCannonOnHitByBall(void);
void dkCannonPreDraw(StadiumObject* obj);
void dkJungleBarrelCannonCutsceneUpdate(StadiumObject* o);
void dkCannonRecoilUpdate(DKJungleCannon* cannon);
void dkCannonStartRecoil(DKJungleCannon* cannon);
void dkCannonRecoilUpdate_unused(DKJungleCannon* cannon);
void chooseBarrelLauncher_unused(void);
void dkCannonUpdateFiring(DKJungleCannon* cannon);
void dkJungleBarrelCannonUpdate(StadiumObject* o);
void dkCannonReset(DKJungleCannon* cannon);
int dkJungle_findObjectIndexById(u8 id);
int dkJungle_compareU32(const u32* a, const u32* b);
int dkJungle_compareF32(const f32* a, const f32* b);
void dkJungle_fadeObjectsInFrontOfBall(Mtx view);
struct _StadiumDrawOrder;
void dkJungle_sortObjects(Mtx view, struct _StadiumDrawOrder* order);
TriangleGroup* dkJungle_getHazardTriangles(int objIdx, Mtx mtx);
void dkJungle_buildSurfaceBoundingBox_unused(s32* box);
void dkJungle_buildKlaptrapBoundingBoxes(s32* box);
void dkJungle_buildCannonBoundingBoxes(s32* box);
void dkJungle_buildBarrelBoundingBox(s32* box);
void dkJungle_buildBoundingBoxes(void);
void dkJungle_requestCleanup(void);
void loadDKJungle(void** files);

#endif // !__GAME_STADIUM_STA_C5_H_
