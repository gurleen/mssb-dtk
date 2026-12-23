#ifndef __GAME_STADIUM_STADIUM_FRAMEWORK_H_
#define __GAME_STADIUM_STADIUM_FRAMEWORK_H_

#include "mssbTypes.h"
#include "Dolphin/vec.h"
#include "game/ball/collision_primitives.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "C3/geoPalette/DisplayObject.h"
#include "C3/control.h"
#include "C3/actor.h"
#include "main/model/actor_object.h"
#include "main/model/morph_tracks.h"
#include "game/math/vectors.h"
#include "main/ui/ui_records.h"

// StadiumModel is an ActorObjectEntry, and StadiumModelNode is an Actor or one of its sBones. The
// stadium files use the real types. These two stay for the declarations below and in shadow_map.h,
// which src/main, src/debug and charge_effects.c share.
typedef struct _StadiumModelNode {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ struct DODisplayObj* dispObj;
    /*0x18*/ u8 _18[0x64 - 0x18];
    /*0x64*/ MtxPtr skinMtxArray;
    /*0x68*/ MtxPtr skinInvTransposeMtxArray;
    /*0x6C*/ u8 _6C[0x74 - 0x6C];
    /*0x74*/ struct _StadiumModelNode* firstChild;
    /*0x78*/ u8 _78[4];
    /*0x7C*/ void* skinData;
    /*0x80*/ u8 _80[0x98 - 0x80];
    /*0x98*/ u8 drawFlags;
    /*0x99*/ u8 _99[0xEC - 0x99];
    /*0xEC*/ MtxPtr worldMtx;
    /*0xF0*/ u8 _F0[0x100 - 0xF0];
    /*0x100*/ struct _StadiumModelNode* nextSibling;
} StadiumModelNode;

typedef struct _StadiumVertex {
    /*0x00*/ Vec pos;
    /*0x0C*/ u8 _0C[4];
} StadiumVertex; // size: 0x10

typedef struct _StadiumVertexGroup {
    /*0x00*/ u8 _00;
    /*0x01*/ u8 isTriangleStrip;
    /*0x02*/ u16 vertexCount;
    /*0x04*/ StadiumVertex vertices[1];
} StadiumVertexGroup;

typedef struct _StadiumMeshData {
    /*0x00*/ u8 _00[8];
    /*0x08*/ StadiumVertexGroup* groups;
} StadiumMeshData;

typedef struct _StadiumModel {
    /*0x00*/ StadiumModelNode* root;
    /*0x04*/ u8 _04[0x64 - 0x04];
    /*0x64*/ u16 _64;
    /*0x66*/ u16 _66;
} StadiumModel;


// What processStadiumFileObjects does with each entry of a stadium's prop file.
typedef enum _STADIUM_FILE_TYPE {
    STADIUM_FILE_OTHER = 0,
    STADIUM_FILE_TEXTURES = 1,
    STADIUM_FILE_MODEL = 2, // layout and geometry
    STADIUM_FILE_MODEL_SKIN = 3,
    STADIUM_FILE_MODEL_ANIM = 4,
    STADIUM_FILE_MODEL_ANIM_SKIN = 5,
    STADIUM_FILE_COLLISION = 6,
    STADIUM_FILE_ANIM = 7,
    STADIUM_FILE_MORPH = 8,        // for relocateMorphFile and bindMorphTracksToActor
    STADIUM_FILE_MORPH_TRACKS = 9, // the header of an MorphEffect
} STADIUM_FILE_TYPE;

typedef struct _StadiumDrawOrder {
    /*0x00*/ f32 depth;
    /*0x04*/ s32 index;
} StadiumDrawOrder; // size: 0x8

typedef struct _StadiumLightBlock {
    /*0x00*/ u8 _00[0x58];
    /*0x58*/ Vec dir;
    /*0x64*/ u8 _64[0xC0 - 0x64];
} StadiumLightBlock; // size: 0xC0

typedef struct _StadiumLink {
    /*0x00*/ f32 weight;
    /*0x04*/ f32 mobility;
    /*0x08*/ f32 radius;
    /*0x0C*/ Vec pos;
    /*0x18*/ Vec prevPos;
    /*0x24*/ Vec vel;
    /*0x30*/ Vec accel;
    /*0x3C*/ u32 pinned;
} StadiumLink; // size: 0x40

// Bits of StadiumObject.nodeDrawFlags. Its model's Actor takes them as drawFlags.
#define STADIUM_DRAW_ON_SCREEN ACT_DRAW_ON_SCREEN
#define STADIUM_DRAW_SHADOW_VISIBLE ACT_DRAW_SHADOW_VISIBLE
#define STADIUM_DRAW_CASTS_SHADOW ACT_DRAW_CASTS_SHADOW

typedef struct _StadiumObject {
    /*0x00*/ u8 _00[0x44];
    /*0x44*/ Mtx worldMtx;
    /*0x74*/ ActorObjectEntry* model;
    /*0x78*/ TriangleGroup* triangles;
    /*0x7C*/ void (*update)(struct _StadiumObject* obj);
    /*0x80*/ void (*onHit)(int objIdx, int collisionType, void* hit);
    /*0x84*/ void (*preDraw)(struct _StadiumObject* obj);
    /*0x88*/ void (*postDraw)(struct _StadiumObject* obj);
    /*0x8C*/ MorphEffect* effect;
    /*0x90*/ u8 isVisible : 1;
    /*0x90*/ u8 hasCollision : 1;
    /*0x90*/ u8 fadeByDepth : 1;
    /*0x90*/ u8 customZMode : 1;
    /*0x90*/ u8 zCompare : 1;
    /*0x90*/ u8 zAlways : 1;
    /*0x90*/ u8 zUpdate : 1;
    /*0x90*/ u8 _90b7 : 1;
    /*0x91*/ u8 _91;
    /*0x92*/ u8 alpha;
    /*0x93*/ u8 nodeDrawFlags;
    /*0x94*/ u16 facesCamera; // turned to the camera every frame, or only the bone below
    /*0x96*/ s16 cameraBone;  // -1 turns the whole object
    /*0x98*/ u8 drawPass;
    /*0x99*/ u8 _99;
    /*0x9A*/ u8 shadowEnabled;
    /*0x9B*/ u8 _9B;
    /*0x9C*/ u8 index; // in its placement table
    /*0x9D*/ u8 type;  // the stadium's own ..._OBJ_TYPE
    /*0x9E*/ u8 _9E[2];
    /*0xA0*/ u8 _A0[0xE8 - 0xA0]; // laid out by each stadium, see the ...Obj structs in the sta_cN files
} StadiumObject; // size: 0xE8

// One spectator of a crowd. The seat tables give the values each one starts with.
typedef struct _StadiumCrowdSeat {
    /*0x00*/ u8 type;  // which picture
    /*0x01*/ u8 frame; // index into frameSequence
    /*0x02*/ u8 phase; // ticks left before the next frame
} StadiumCrowdSeat;

// Crowd animation blocks, carved out of the tail of savedObjects by the
// stadium loaders that have a crowd (see loadPeachGarden).
typedef struct _StadiumCrowdAnim {
    /*0x00*/ void* srcTexture;
    /*0x04*/ void* dstTexture;
    /*0x08*/ const void* frameTiles;
    /*0x0C*/ const void* frameSequence;
    /*0x10*/ StadiumCrowdSeat* fans;
    /*0x14*/ u16 fanCount;
    /*0x16*/ u16 ticksPerFrame;
    /*0x18*/ u16 framesPerLoop;
    /*0x1A*/ u8 _1A[2];
} StadiumCrowdAnim; // size: 0x1C

typedef struct _StadiumCrowdTextureSwap {
    /*0x00*/ u8 pattern[0x18];
    /*0x18*/ void* textureRecords;
    /*0x1C*/ f32 cosAngle;
    /*0x20*/ u8 rowCount;
} StadiumCrowdTextureSwap;

// Scene lights per stadium: the lights stadium setup fills and the ones each object is lit by.
#define STADIUM_LIGHT_COUNT 4

typedef struct _StadiumObjectCollision {
    /*0x00*/ StadiumObject* objects;
    /*0x04*/ StadiumObject* savedObjects;
    /*0x08*/ StadiumCrowdAnim* crowd;
    /*0x0C*/ StadiumCrowdAnim* crowdAlt;
    /*0x10*/ StadiumCrowdTextureSwap* crowdTextureSwap;
    /*0x14*/ StadiumDrawOrder* drawOrder;
    /*0x18*/ void (*preUpdateFunc)(void);
    /*0x1C*/ void (*updateFunc)(void);
    /*0x20*/ StadiumLightBlock* lights[STADIUM_LIGHT_COUNT];
    /*0x30*/ s32 objectCount;
    /*0x34*/ void* fileEntryIndices;
    /*0x38*/ void* stadiumData;
    /*0x3C*/ s32* boxObjectCounts;
    /*0x40*/ u16* boxObjectStarts;
    /*0x44*/ s32* boxObjectIndices;
    /*0x48*/ VecSrcDst* hazardBoxes;
    /*0x4C*/ Vec hitBallPos;
    /*0x58*/ Vec hitBallVel;
    /*0x64*/ s16 boundingBoxCount;
    /*0x66*/ s16 rngState;
    /*0x68*/ s16 savedRngState;
    /*0x6A*/ E(u8, BOOL) objectsLoading; // from loadStadiumObjects until setupStadiumWhenPropsLoaded has run
    /*0x6B*/ u8 hazardHitActive;
    /*0x6C*/ u8 gameStatusIsLiveBall;
    /*0x6D*/ u8 propCount;
    /*0x6E*/ u8 _6E[2];
} StadiumObjectCollision; // size: 0x70

extern StadiumObjectCollision stadiumObjectCollision;
extern u8 indirectTevStages[];
extern u16 stadiumHazardSoundIDBases[16];
// Bytes per stadium in stadiumHazardSoundMix: 15 {volume, reverb} pairs.
#define HAZARD_SOUND_MIX_PER_STADIUM 0x1E

extern u8 stadiumHazardSoundMix[]; // [(NUM_STADIUMS - 1) * HAZARD_SOUND_MIX_PER_STADIUM], {volume, reverb} per sound, 15 sounds per stadium
extern u8 toyFieldHazardSoundMix[0x3C];             // the same pairs for Toy Field
extern u8 crowdFrameSequence[];
extern u8 crowdAltFrameSequence[];
extern u8 crowdFrameTiles[];
extern u8 crowdAltFrameTiles[];
extern StadiumCrowdSeat gardenCrowdSeats[32];
extern StadiumCrowdSeat gardenCrowdAltSeats[16];
extern void (*stadiumLoadFuncs[])(void**); // [NUM_STADIUMS]

void setCrowdTextureSwapFunc(int arg);
void clearExtraShadowCallback(void);
void setExtraShadowCallback(void (*func)(void));
void queueStadiumObjectDraw(void (*func)(Mtx view, int flag, u32 pass));
void makeBillboardMtx(Mtx a, Mtx b, Mtx out);
void billboardModelBone(StadiumModel* model, Mtx m, u16 idx);
void clearCameraShakeCallback(void);
extern f32 randomSoundAngles[5];

int playStadiumSoundAtRandomAngle(int soundId, int arg);
void setTextureAlphaShadowTev(void);
void drawShadowedObjectModel(StadiumModel* model, Mtx m);
s32 getShadowedObject(void);
void setShadowedObject(s32 value);
void drawStadiumObjectShadows(void);
void storeBoundingBoxCoordinates(Vec* outMin, Vec* outMax);
void transformVectorsUpdateBoundingBox(Mtx m, StadiumMeshData* mesh);
void initBoundingBoxLimits(void);
s32 getHazardBoxObjects(s32 box, void** outObjects);
void getHazardBoundingBox(int box, Vec* outMin, Vec* outMax);
s32 stadium_compareDrawDepth(const f32* a, const f32* b);
void stadium_sortObjectsByDepth(Mtx view, StadiumDrawOrder* order);
void drawStadiumObjectModels(Mtx view, int flag, u32 pass);
#if VERSION >= VERSION_EU
u8 isBoxShadowVisible(s32 slot, Vec* box, Mtx worldMtx, Mtx view);
u8 getStadiumObjectVisibility(StadiumObject* obj, Mtx camera);
#endif
void prepareStadiumObjectDraw(Mtx view);
void restoreStadiumObjectsAfterReplay(void);
void loadStadiumObjectsForReplay(void);
void saveStadiumObjectsForReplay(void);
void callStadiumObjectHitFunc(int stadiumId, int objIdx, int collisionType, void* hit);
TriangleGroup* getStadiumHazardTriangles(int stadiumId, int objIdx, Mtx mtx);
void updateGameStatusFlag(void);
void fn_3_B93C4(void);
void fn_3_B93C8(int arg);
void updateStadiumObjects(void);
void fn_3_B950C(void);
void markIndirectTevStage(s32 stage);
void releaseIndirectTexBuffer(void);
void* acquireIndirectTexBuffer(int width, int height, GXTexObj* texture);
void cleanupStadium(void);
void setStadiumCleanupFunc(void (*func)(void));
void actorSetAnimBank(ActorObjectEntry* act, u32 animBankId);
void allocStadiumBoneAnimPipes(ActorObjectEntry* model);
void setupStadiumWhenPropsLoaded(void);
BOOL loadStadiumObjects(int stadiumId);
void processStadiumFileObjects(u8* types, int count, u8* file, u32* entryIndices);
void setupStadium(int stadiumType, void* stadiumData);

// Shared by every stadium unit; declared here once rather than duplicated in
// each per-stadium header.
s16 rng(s16 max);
void drawParticleQuad(void* particle, int arg);

struct _VecXYZ;
f32 vecDotProduct(struct _VecXYZ* a, struct _VecXYZ* b);

extern UIRecordDescriptor bowserCastleRecords[9];
extern UIRecordDescriptor warioPalaceRecords[11];
extern UIRecordDescriptor peachGardenRecords[7];
extern StadiumCrowdSeat marioCrowdSeats[32];
extern StadiumCrowdSeat marioCrowdAltSeats[16];
void CrossProduct(VecXYZ* out, VecXYZ* a, VecXYZ* b);

#endif // !__GAME_STADIUM_STADIUM_FRAMEWORK_H_
