#ifndef __GAME_STADIUM_STA_C2_H_
#define __GAME_STADIUM_STA_C2_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "game/stadium/stadium_framework.h"
#include "main/model/morph_tracks.h"
#include "game/ball/ball_types.h"

struct _HazardParticle;
struct _HazardParticleGroup;

typedef struct _ChainChompPhysicsParams {
    /*0x00*/ f32 restLength;
    /*0x04*/ f32 restitution;
    /*0x08*/ f32 stiffness;
    /*0x0C*/ f32 damping;
    /*0x10*/ f32 groundFriction;
    /*0x14*/ f32 dragCoefficient;
    /*0x18*/ f32 timeStep; // in seconds
    /*0x1C*/ f32 timeStepSquared;
    /*0x20*/ s32 stepsPerFrame;
    /*0x24*/ f32 halfInverseTimeStep; // 1 / (2 * timeStep)
} ChainChompPhysicsParams;

typedef enum _PALACE_OBJ_TYPE {
    PALACE_OBJ_CHOMP = 0,
    PALACE_OBJ_ZZZ = 1,
    PALACE_OBJ_CHAIN_LINK = 2,
    PALACE_OBJ_NADO = 3,
    PALACE_OBJ_NADO_RING = 4,
    PALACE_OBJ_NADO_SAND = 5,
    PALACE_OBJ_UNUSED_HAZARD = 6,
    PALACE_OBJ_TREE = 7,
    PALACE_OBJ_SAND_STAR = 8, // 8 to 10, one per star
    PALACE_OBJ_DUST = 11,
    PALACE_OBJ_END = 13, // ends a placement table
    PALACE_OBJ_NONE = 0xFF,
} PALACE_OBJ_TYPE;

typedef struct _PalaceChompPlacement {
    /*0x00*/ Vec position;
    /*0x0C*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x0D*/ u8 _0D[3];
    /*0x10*/ Vec awakeRotation;
    /*0x1C*/ Vec sleepRotation;
    /*0x28*/ f32 _28[2];
    /*0x30*/ E(u8, BOOL) isRightSide;
    /*0x31*/ u8 _31[3];
} PalaceChompPlacement; // size: 0x34

typedef enum _PalaceChompState {
    PALACE_CHOMP_ASLEEP = 0,
    PALACE_CHOMP_AWAKE = 1,
    PALACE_CHOMP_WAKING = 2,
    PALACE_CHOMP_STALKING = 3,
    PALACE_CHOMP_ATTACKING = 4,
    PALACE_CHOMP_HOPPING_HOME = 5,
} PalaceChompState;

typedef struct _PalaceChompObj {
    /*0x00*/ u8 _00[0x74];
    /*0x74*/ ActorObjectEntry* model;
    /*0x78*/ u8 _78[0x8C - 0x78];
    /*0x8C*/ MorphEffect* effect;
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91[8];
    /*0x99*/ u8 flags; // CHOMP_FLAG_x
    /*0x9A*/ u8 _9A[2];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ Vec pos;
    /*0xAC*/ Vec velo;
    /*0xB8*/ Vec* homePos;
    /*0xBC*/ f32 targetYaw;
    /*0xC0*/ f32 yaw;
    /*0xC4*/ StadiumLink* links;
    /*0xC8*/ s16 attacksRemaining;
    /*0xCA*/ E(u8, PalaceChompState) state;
    /*0xCB*/ E(u8, PalaceChompState) priorState;
    /*0xCC*/ u8 _CC;
    /*0xCD*/ E(u8, BOOL) resetThisInning;
    /*0xCE*/ u8 _CE[0xE8 - 0xCE];
} PalaceChompObj; // size: 0xE8

#define CHOMP_FLAG_WAKE_TRIED 2 // a fielder came close during this play, awake or not
#define CHOMP_FLAG_4 4          // cleared when the chomp wakes; nothing sets it

typedef struct _PalaceTornadoPlacement {
    /*0x00*/ Vec restPos;
    /*0x0C*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x0D*/ u8 _0D;
    /*0x0E*/ u8 group;
    /*0x0F*/ u8 _0F;
    /*0x10*/ f32 restYaw;
    /*0x14*/ f32 _14[3];
    /*0x20*/ f32 releaseBaseForward; // release angles for spinDir 1, in degrees
    /*0x24*/ f32 releaseSpanForward;
    /*0x28*/ f32 releaseBaseBackward; // and for spinDir -1
    /*0x2C*/ f32 releaseSpanBackward;
    /*0x30*/ f32 spinSpeed; // degrees per frame
} PalaceTornadoPlacement; // size: 0x34

typedef enum _PALACE_NADO_STATE {
    PALACE_NADO_IDLE = 0,
    PALACE_NADO_SPINNING = 1, // the ball is passing through it
    PALACE_NADO_CARRYING = 2, // the ball circles it
    PALACE_NADO_SLOWING = 3,
} PALACE_NADO_STATE;

typedef struct _PalaceNadoObj {
    /*0x00*/ u8 _00[0x74];
    /*0x74*/ ActorObjectEntry* model;
    /*0x78*/ u8 _78[0x9C - 0x78];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ Vec pos;
    /*0xAC*/ Quaternion quat; // the model's own rotation, which the spin is added to
    /*0xBC*/ f32 spinSpeed;   // degrees per frame
    /*0xC0*/ f32 yaw;
    /*0xC4*/ f32 bobAngle; // radians
    /*0xC8*/ f32 restHeight;
    /*0xCC*/ f32 releaseAngle; // direction in which it throws the ball, in degrees
    /*0xD0*/ s8 spinDir;       // 1 or -1
    /*0xD1*/ E(u8, PALACE_NADO_STATE) state;
    /*0xD2*/ u8 objIndex; // in stadiumObjectCollision.objects
    /*0xD3*/ u8 _D3[0xE8 - 0xD3];
} PalaceNadoObj; // size: 0xE8

// The sandstorm model that jitters around the foot of a tornado.
typedef struct _PalaceNadoRingObj {
    /*0x00*/ u8 _00[0x90];
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91;
    /*0x92*/ u8 alpha;
    /*0x93*/ u8 _93[0xA0 - 0x93];
    /*0xA0*/ PalaceNadoObj* nado;
    /*0xA4*/ Vec basePos;
    /*0xB0*/ f32 offsetX;
    /*0xB4*/ u8 _B4[4];
    /*0xB8*/ f32 offsetZ;
    /*0xBC*/ f32 radius; // of the jitter; shrinks from 1 to 0 as the tornado stops
    /*0xC0*/ u8 objIndex;
} PalaceNadoRingObj;

// The second sandstorm model, which also emits sand particles.
typedef struct _PalaceNadoSandObj {
    /*0x00*/ u8 _00[0x90];
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91;
    /*0x92*/ u8 alpha;
    /*0x93*/ u8 _93[0xA0 - 0x93];
    /*0xA0*/ PalaceNadoObj* nado;
    /*0xA4*/ PalaceNadoRingObj* ring;
    /*0xA8*/ struct _HazardParticleGroup* particles;
    /*0xAC*/ u8 objIndex;
} PalaceNadoSandObj;

// One of the three Zs over a sleeping chomp.
typedef struct _PalaceZzzObj {
    /*0x00*/ u8 _00[0x74];
    /*0x74*/ ActorObjectEntry* model;
    /*0x78*/ u8 _78[0x90 - 0x78];
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91[0x9C - 0x91];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ f32 frame;
    /*0xA4*/ f32 speed;
    /*0xA8*/ u8* chompState;
    /*0xAC*/ u8 delay; // frames until it is shown
    /*0xAD*/ u8 _AD;
} PalaceZzzObj;

// A chain link model, drawn halfway between two points of the chain simulation.
typedef struct _PalaceChainLinkObj {
    /*0x00*/ u8 _00[0x9C];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ Vec pos;
    /*0xAC*/ StadiumLink* from;
    /*0xB0*/ StadiumLink* to;
    /*0xB4*/ u8 framesSinceSound;
} PalaceChainLinkObj;

typedef struct _PalaceStarObj {
    /*0x00*/ u8 _00[0x8C];
    /*0x8C*/ MorphEffect* morph; // NULL until the ball hits the star
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 _90b : 7;
    /*0x91*/ u8 _91;
    /*0x92*/ u8 alpha;
    /*0x93*/ u8 _93[0x9C - 0x93];
    /*0x9C*/ u8 index;
    /*0x9D*/ E(u8, PALACE_OBJ_TYPE) type;
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ struct _HazardParticleGroup* particles;
    /*0xA4*/ E(u8, BOOL) awarded;
} PalaceStarObj;

void ccsChompModel_setAnimForState(PalaceChompObj* obj);
void ccsChompModel_setEyeTexture(PalaceChompObj* obj);
void ccsChompModel_updateChain(PalaceChompObj* obj);
void ccsChompModel_update(PalaceChompObj* obj);
void ccsChompModel_layOutChain(PalaceChompObj* obj);
void ccsChompModel_resetZzz(void);
void ccsChompModel_initLinks(StadiumLink* links);
void ccsChompModel_initChain(void);
void ccsChompModel_reset(PalaceChompObj* obj);
void ccs_resetPalaceObjects(void);
void ccs_loadPalaceObjects(void** files, u32* ids);
void palaceHitMarker_stop(void);
E(u8, BOOL) palaceFlame_isOnScreen(Vec pos, f32 width, f32 height);
void worldToScreen(f32 x, f32 y, f32 z, s16* outX, s16* outY);
void setParticleQuadSize(f32 w, f32 h);
void palaceFlame_respawnParticle(struct _HazardParticle* p, struct _HazardParticleGroup* emitter);
void palaceFlame_updateParticle(struct _HazardParticle* p);
BOOL palaceFlame_update(struct _HazardParticleGroup* emitter);
void palaceFlame_init(struct _HazardParticleGroup* emitter, u8 flameIndex);
void palaceFlame_spawnAll(void);
void palaceHitMarker_update(void);
void palaceHitMarker_setScreenPos(Vec* p, int idx);
void palaceHitMarker_queueSlot8(void);
void fn_3_CED30(void);
void fn_3_CED34(void);
void palaceDust_preDraw(StadiumObject* obj);
void palaceDust_update(StadiumObject* obj);
void palaceSandStar_updateRingPuff(struct _HazardParticle* p, u32 arg);
void palaceSandStar_updateImpactPuff(struct _HazardParticle* p, u32 arg);
BOOL palaceSandStar_updateBurst(struct _HazardParticleGroup* effect);
void palaceSandStar_initBurst(PalaceStarObj* obj, Vec pos);
void palaceSandStar_ballHit(int idx, int collisionType, void* hit);
void palaceSandStar_preDraw(StadiumObject* obj);
void palaceSandStar_update(PalaceStarObj* obj);
void palaceTree_preDraw(StadiumObject* obj);
void palaceTree_update(StadiumObject* obj);
void palaceNadoSand_respawnParticle(struct _HazardParticle* p, struct _HazardParticleGroup* effect);
BOOL palaceNadoSand_updateParticles(struct _HazardParticleGroup* effect);
void palaceNadoSand_initParticles(PalaceNadoSandObj* obj);
void palaceNadoSand_preDraw(StadiumObject* obj);
void palaceNadoSand_update(StadiumObject* o);
void palaceNadoRing_preDraw(StadiumObject* obj);
void palaceNadoRing_update(StadiumObject* o);
void palaceHitMarker_queueSlot2(void);
void palaceNado_preDraw(StadiumObject* obj);
int fn_3_D052C(void);
void palaceNado_carryBall(PalaceNadoObj* obj);
f32 palaceNado_pickReleaseAngle(PalaceNadoObj* obj);
void palaceNado_update(StadiumObject* o);
void palaceNado_setPosition(PalaceNadoObj* obj, f32 x, f32 y, f32 z, f32 restYaw, f32 yaw);
void palaceNado_reset(PalaceNadoObj* obj);
void chainChomp_preDrawLink(StadiumObject* obj);
void chainChomp_updateLink(PalaceChainLinkObj* obj);
void chainChomp_orientLink(PalaceChainLinkObj* obj);
void chompZzz_faceCamera(StadiumObject* obj);
void chompZzz_update(PalaceZzzObj* obj);
void chomp_ballHit(int idx, int collisionType, void* hit);
void chomp_setEyeTexture(PalaceChompObj* obj);
void chainChomp_solveSpringForces(ChainChompPhysicsParams* params, StadiumLink* links, int count, Vec* force);
void chainChomp_simulateAndCollide(ChainChompPhysicsParams* params, StadiumLink* links, int count, Vec* force,
                                   PalaceChompObj* owner);
void chainChomp_updateChain(PalaceChompObj* obj);
struct _InMemBallType* chomp_getBallInSight(PalaceChompObj* obj);
BOOL chomp_isChainStretched(PalaceChompObj* obj);
void chomp_knockOutFielder(PalaceChompObj* obj, s8 fielderIdx);
s8 chomp_findTargetFielder(PalaceChompObj* obj);
Vec* chomp_findActorInRange(PalaceChompObj* obj);
void chomp_updateHoppingHome(PalaceChompObj* obj);
void chomp_updateAttacking(PalaceChompObj* obj);
void chomp_updateStalking(PalaceChompObj* obj);
void chomp_updateWaking(PalaceChompObj* obj);
void chomp_updateAwake(PalaceChompObj* obj);
void chomp_updateAsleep(PalaceChompObj* obj);
void chomp_update(StadiumObject* o);
void chainChomp_layOutChain(PalaceChompObj* obj);
void chomp_resetPosition(PalaceChompObj* obj);
void chomp_resetForInning(PalaceChompObj* obj);
void chainChomp_initLinks(StadiumLink* links);
void chainChomp_initChains(void);
int palace_findObjectIndexById(u8 id);
int palace_compareU32(const u32* a, const u32* b);
int palace_compareF32(const f32* a, const f32* b);
void palace_fadeObjectsInFrontOfBall(Mtx view);
struct _StadiumDrawOrder;
void palace_sortObjectsByDepth(Mtx view, struct _StadiumDrawOrder* order);
void palace_buildSingleBoundingBox(s32* idx);
void palace_buildSandStarBoundingBoxes(s32* idx);
void palace_buildUnusedHazardBoundingBoxes(s32* idx);
void palace_buildNadoBoundingBoxes(s32* idx);
void palace_buildChompBoundingBoxes(s32* idx);
void palace_buildBoundingBoxes(void);
void loadWarioPalace(void** files);

#endif // !__GAME_STADIUM_STA_C2_H_
