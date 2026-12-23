#include "main/effects/particle_effects.h"
#include "main/effects/dust.h"
#include "main/effects/ball_water.h"
#include "main/graphics/screen_size.h"
#include "main/system/sub.h"
#include "Dolphin/mtx.h"
#include <string.h>
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"
#include "main/graphics/shadow_blob.h"
#include "Dolphin/GX/GXTexture.h"
#include "Dolphin/GX/GXTev.h"
#include "Dolphin/GX/GXPixel.h"
#include <math.h>
#include "main/system/scene_task_list.h"
#include "main/graphics/screen_capture.h"
#include "main/model/character_lighting.h"
#include "game/animation/firework_point.h"
#include "game/stadium/stadium_hazards.h"
#include "main/graphics/camera_projection.h"
#include "main/model/model.h"
#include "main/model/stadium_lights.h"
#include "main/system/memory_stack.h"
#include "C3/geoPalette/DisplayObject.h"
#include "Dolphin/OS/OSError.h"
#include "main/system/merge_sort.h"
#include "game/math/vec_math.h"

// The counts here are ints. Passing them as the u32 of merge_sort.h gives different registers.
// Cast: mergeSort takes u32 count and size; the macro passes int.
#ifdef __MWERKS__
#define MERGE_SORT ((void (*)(void*, void*, int, int, SortCompareFn))mergeSort)
#else
#define MERGE_SORT mergeSort
#endif

/* Pools. The free lists link each entry to the next one, so the init loops stop one short. */
#define PARTICLE_GROUP_POOL_SIZE 16
#define PARTICLE_NODE_POOL_SIZE 0x1400
/* Cosine samples for a half turn: index 0..1024, divided by 1025 in initCosTable. */
#define PARTICLE_COS_COUNT 0x401
/* Angles: 2048 units in a full turn (randomDirectionInRange scales by 2048.0f / 360.0f). */
#define PARTICLE_ANGLE_TURN 0x800
#define PARTICLE_ANGLE_HALF_TURN 0x400
/* Points in a ribbon's direct ring, and in each link of its tail. */
#define PARTICLE_RIBBON_HEAD_POINTS 4
#define PARTICLE_RIBBON_LINK_POINTS 7
/* Bounce particles past this distance from the origin (on x or z) are removed. */
#define PARTICLE_BOUNCE_MAX_DISTANCE 300.0

static ParticleGroup particleGroups[PARTICLE_GROUP_POOL_SIZE];
static ParticleNode particleNodes[PARTICLE_NODE_POOL_SIZE];
static Vec particleQuad[4];
static Mtx particleView __attribute__((aligned(32)));
static Mtx particleInverse;
static Mtx particleRotation;
static u8 lbl_8017FD6C[0x20C]; /* Unidentified range after the 1025 cosine samples. */
static f32 particleCosine[PARTICLE_COS_COUNT];
static Vec particlePositions[18];
static u32 particleColors[18];
static f32 particleWidths[18];

f32 particleCos(s32 angle);
f32 particleSin(s32 angle);
void* sortParticleList(void* head, s32 count);
void spawnParticleBurst(Vec* pos, Vec* dir, void* params, s32 id);
s32 compareParticleZ(const f32* a, const f32* b);
u8 updateAndDrawWaterRipple(u8* group, u8* item);
u8 updateAndDrawSplashSpray(u8* group, u8* item);
BOOL drawFireball(u8* group);
BOOL updateAndDrawFlares(u8* group);
BOOL updateAndDrawFirework(u8* group);
BOOL updateAndDrawSparkParticles(u8* group);
BOOL updateAndDrawBouncingParticles(u8* group);

/* Head of the list of active groups: only the links of a ParticleGroup. */
struct {
    ParticleGroup* prev;
    ParticleGroup* next;
} activeParticleGroups;
void* particleGroupFreeList;
u32 lbl_803CBC7C;
E(u8, BOOL) particleResetPending;
ParticleNode* particleNodeFreeList;
// The scene task that lights the field after a firework. Its first 16 bytes are the task's own.
typedef struct FireworkLightTask {
    /* 0x00 */ u8 _00[0x14];
    /* 0x14 */ LightParams light;
    /* 0x1E */ u8 color[4]; // alpha: the overlay's alpha at the start
    /* 0x22 */ u8 blurRepeat;
    /* 0x23 */ u8 framesLeft;
    /* 0x24 */ u8 frames;
    /* 0x25 */ u8 _25; // set to 1; no reader found
} FireworkLightTask;

FireworkLightTask* fireworkLightTask;

s32 bounceDelayMask = 63;
f32 bounceSpread = 0.05f;
s32 burstSpeedVariance = 10;
f32 alignedBurstSpeedVariance = 10.0f;
s32 easeCosIterations = 1;
f32 ballTrailSpeedVariance = 10.0f;

typedef struct ParticleTextures {
    u16 count;
    u16 _02;
    TextureBody entries[1];
} ParticleTextures;

typedef struct DriftParticle {
    /* 0x00 */ struct DriftParticle* next;
    /* 0x04 */ union {
        Vec pos;
        f32 posAxis[3];
    };
    /* 0x10 */ union {
        Vec vel;
        f32 velAxis[3];
    };
    /* 0x1C */ union {
        Vec accel;
        f32 accelAxis[3];
    };
    /* 0x28 */ union {
        Vec force;
        f32 forceAxis[3];
    };
    /* 0x34 */ f32 mass;
    /* 0x38 */ f32 w;
    /* 0x3C */ f32 h;
    /* 0x40 */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x44 */ union {
        u32 drgba;
        s8 dcolor[4];
    };
    /* 0x48 */ s16 delay;
    /* 0x4A */ s16 remaining;
    /* 0x4C */ u8 _4C;
    /* 0x4D */ u8 tex;
    /* 0x4E */ u8 _4E;
    /* 0x4F */ u8 texCoords;
} DriftParticle;

typedef struct DriftEmitter {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ DriftParticle* particles;
    /* 0x10 */ u32 texture;
    /* 0x14 */ u8 _14[4];
    /* 0x18 */ Vec target;
    /* 0x24 */ Vec previousTarget;
    /* 0x30 */ s32 fadeAge;
} DriftEmitter;

typedef struct ArcEmitter {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ DriftParticle* particles;
    /* 0x10 */ u32 texture;
    /* 0x14 */ u8 _14[0x4];
    /* 0x18 */ Vec start;
    /* 0x24 */ Vec direction;
    /* 0x30 */ f32 speed;
    /* 0x34 */ s32 spawnFrames;
    /* 0x38 */ f32 bounce;
    /* 0x3C */ f32 ground;
    /* 0x40 */ u32 color;
    /* 0x44 */ f32 size;
} ArcEmitter;

// Particle of the burst, ring and ball trail effects
typedef struct BurstParticle {
    /* 0x00 */ struct BurstParticle* next;
    /* 0x04 */ Vec pos;
    /* 0x10 */ Vec vel;
    /* 0x1C */ f32 scale;
    /* 0x20 */ f32 initialScaleFactor;
    /* 0x24 */ f32 finalScaleFactor;
    /* 0x28 */ f32 velocityFactor;
    /* 0x2C */ s32 fadeOutFrames;
    /* 0x30 */ s32 peakAlpha;
    /* 0x34 */ f32 offset;
    /* 0x38 */ f32 cornerX;
    /* 0x3C */ f32 cornerY;
    /* 0x40 */ union {
        u32 color;
        u8 rgba[4];
    };
    /* 0x44 */ u8 offsetMode;
    /* 0x45 */ u8 _45[3];
    /* 0x48 */ s16 life;
    /* 0x4A */ s16 remaining;
    /* 0x4C */ u8 _4C;
    /* 0x4D */ u8 texIndex;
    /* 0x4E */ u8 _4E;
    /* 0x4F */ u8 additive;
} BurstParticle;

typedef struct SprayNode {
    /* 0x00 */ struct SprayNode* next;
    /* 0x04 */ Vec pos;
    /* 0x10 */ f32 growHA;
    /* 0x14 */ f32 growHB;
    /* 0x18 */ f32 growWA;
    /* 0x1C */ f32 growWB;
    /* 0x20 */ s16 fadeA;
    /* 0x22 */ s16 fadeB;
    /* 0x24 */ s16 switchAge;
    /* 0x26 */ s16 life;
    /* 0x28 */ u8 _28[0x38 - 0x28];
    /* 0x38 */ f32 w;
    /* 0x3C */ f32 h;
    /* 0x40 */ u8 color[4];
    /* 0x44 */ u8 _44[0x48 - 0x44];
    /* 0x48 */ s16 delay;
    /* 0x4A */ s16 remaining;
    /* 0x4C */ u8 _4C;
    /* 0x4D */ u8 tex;
    /* 0x4E */ u8 texCoord;
} SprayNode;

typedef struct SkidMarkNode {
    /* 0x00 */ struct SkidMarkNode* next;
    /* 0x04 */ Vec end;
    /* 0x10 */ Vec start;
    /* 0x1C */ f32 width;
    /* 0x20 */ s32 id; // actor * 2 + foot
    /* 0x24 */ s32 peakAlpha;
    /* 0x28 */ s32 life;
    /* 0x2C */ u8 _2C[0x40 - 0x2C];
    /* 0x40 */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x44 */ u8 _44[4];
    /* 0x48 */ s16 delay;
    /* 0x4A */ s16 remaining;
    /* 0x4C */ u8 kind;
    /* 0x4D */ u8 texIndex;
} SkidMarkNode;

typedef struct DaisyStarNode {
    /* 0x00 */ struct DaisyStarNode* next;
    /* 0x04 */ Vec targetOffset;
    /* 0x10 */ Vec radius;
    /* 0x1C */ f32 cornerX;
    /* 0x20 */ f32 cornerY;
    /* 0x24 */ f32 travelRadius;
    /* 0x28 */ f32 scatterRadius;
    /* 0x2C */ f32 spreadDistance;
    /* 0x30 */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x34 */ f32 swirlSpeed;
    /* 0x38 */ u16 texCorners; // one hex digit per corner, an index into particleQuadUVs
    /* 0x3A */ u16 delay;
    /* 0x3C */ u16 spreadLeft;
    /* 0x3E */ u16 closeInLeft;
    /* 0x40 */ u16 scatterLeft;
    /* 0x42 */ u16 spreadFrames;
    /* 0x44 */ u16 closeInFrames;
    /* 0x46 */ u16 scatterFrames;
    /* 0x48 */ u16 fadeFrames;
} DaisyStarNode;

typedef struct DaisyStarEmitter {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ DaisyStarNode* nodes;
    /* 0x10 */ u32 texture;
    /* 0x14 */ u8 _14[4];
    /* 0x18 */ Vec start;
    /* 0x24 */ Vec target;
    /* 0x30 */ Vec path; // target - start
    /* 0x3C */ s32 texIndex;
    /* 0x40 */ u16 framesLeft; // the target can move until this reaches 0
} DaisyStarEmitter;

typedef struct WaterRippleNode {
    /* 0x00 */ struct WaterRippleNode* next;
    /* 0x04 */ Vec pos;
    /* 0x10 */ f32 growA; // A until switchAge, B after it
    /* 0x14 */ f32 growB;
    /* 0x18 */ s16 fadeA;
    /* 0x1A */ s16 fadeB;
    /* 0x1C */ s16 switchAge;
    /* 0x1E */ s16 life;
    /* 0x20 */ u8 _20[0x38 - 0x20];
    /* 0x38 */ f32 w;
    /* 0x3C */ f32 h;
    /* 0x40 */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x44 */ u8 _44[4];
    /* 0x48 */ s16 delay;
    /* 0x4A */ s16 remaining;
    /* 0x4C */ u8 kind;
    /* 0x4D */ u8 tex;
    /* 0x4E */ u8 texCoord;
} WaterRippleNode;

typedef struct WaterSplashEmitter {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ WaterRippleNode* ripples;
    /* 0x10 */ u32 texture;
    /* 0x14 */ u8 _14[4];
    /* 0x18 */ SprayNode* spray;
    /* 0x1C */ u16 sprayCount;
} WaterSplashEmitter;

typedef struct RadialNode {
    /* 0x00 */ struct RadialNode* next;
    /* 0x04 */ Vec pos;
    /* 0x10 */ Vec vel;
    /* 0x1C */ Vec accel;
    /* 0x28 */ f32 startWidth;
    /* 0x2C */ f32 startLength;
    /* 0x30 */ f32 widthChange;
    /* 0x34 */ f32 lengthChange;
    /* 0x38 */ u8 _38[8];
    /* 0x40 */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x44 */ u8 startAlpha;
    /* 0x46 */ s16 life;
    /* 0x48 */ s16 delay;
    /* 0x4A */ s16 remaining;
    /* 0x4C */ u8 _4C;
    /* 0x4D */ u8 texIndex;
} RadialNode;

typedef struct RadialEmitter {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ RadialNode* nodes;
    /* 0x10 */ u32 texture;
    /* 0x14 */ u8 _14[4];
    /* 0x18 */ Vec center;
} RadialEmitter;

typedef struct RotatingNode {
    /* 0x00 */ struct RotatingNode* next;
    /* 0x04 */ Vec pos;
    /* 0x10 */ Vec vel;
    /* 0x1C */ Vec accel;
    /* 0x28 */ f32 angle; // turns
    /* 0x2C */ f32 spin;  // turns per frame
    /* 0x30 */ f32 size;
    /* 0x34 */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x38 */ s16 delay;
    /* 0x3A */ s16 remaining;
    /* 0x3C */ u8 texIndex;
    /* 0x3D */ s8 fadeInStep;
    /* 0x3E */ s8 fadeOutStep;
    /* 0x3F */ u8 fadeOutFrames;
    /* 0x40 */ u8 peakAlpha;
    /* 0x41 */ u8 additive;
    /* 0x42 */ u8 depthTest;
} RotatingNode;

typedef struct ChargeNode {
    /* 0x00 */ struct ChargeNode* next;
    /* 0x04 */ Vec pos;
    /* 0x10 */ f32 pull;
    /* 0x14 */ f32 pullStep;
    /* 0x18 */ f32 halfSize;
    /* 0x1C */ union {
        u32 rgba;
        u8 color[4];
    };
    /* 0x20 */ s16 remaining;
    /* 0x22 */ s16 life;
    /* 0x24 */ s16 delay;
    /* 0x26 */ s16 fadeInFrames;
    /* 0x28 */ s16 fadeOutFrames;
    /* 0x2A */ u8 peakAlpha;
} ChargeNode;

typedef struct ChargeEmitter {
    /* 0x00 */ u8 _00[0x0C];
    /* 0x0C */ ChargeNode* nodes;
    /* 0x10 */ u32 texture;
    /* 0x14 */ u8 _14[4];
    /* 0x18 */ Vec* target;
    /* 0x1C */ f32 alphaScale;
    /* 0x20 */ s16 texIndex;
} ChargeEmitter;

u16 particleWhiteTexture[4][4] __attribute__((aligned(32))) = {
    {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
    {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
    {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
    {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
};
u16 particleQuadTexCoords[] = {0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1};
FlareParams flareParams = {
    0, 6, 0, 1000000, 200, 20, {0, 10, 20, 0, 0, 20, 40, 1}, 200, 255, 64,
};

typedef struct FlareNode {
    /*0x00*/ struct FlareNode* next;
    /*0x04*/ Vec pos;
    /*0x10*/ f32 size;
    /*0x14*/ f32 endSize;
    /*0x18*/ s32 peakAlpha;
    /*0x1C*/ s32 initialLife;
    /*0x20*/ s32 halfLife;
    /*0x24*/ u8 _24[0x38 - 0x24];
    /*0x38*/ f32 sizeX;
    /*0x3C*/ f32 sizeY;
    /*0x40*/ union {
        u32 color;
        u8 rgba[4];
    };
    /*0x44*/ u8 _44[0x4A - 0x44];
    /*0x4A*/ s16 life;
    /*0x4C*/ u8 _4C;
    /*0x4D*/ u8 texIndex;
    /*0x4E*/ u8 uvIndex;
    /*0x4F*/ u8 subtract;
} FlareNode;

BOOL updateAndDrawFadingFlares(u8* group);
BOOL updateAndDrawBurstParticles(u8* group);
void initRotatingParticles(ParticleGroup* g, Vec* origin, Vec* dirIn, RotatingParticleParams* params);
void initBallTrailParticles(ParticleGroup* g, Vec* pos, Vec* dir, BallTrailParams* params);
BOOL updateAndDrawRotatingParticles(u8* group);
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXTransform.h"
#include "HugeAnimStruct.h"
#include "main/system/system_state.h"
#include "main/system/video_rate.h"
void initChargeParticles(ChargeEmitter* emitter, Vec* origin, Vec* target, ChargeParticleParams* params, f32 scale);
BOOL updateAndDrawChargeParticles(u8* group);
void initParticleBurst(ParticleGroup* g, Vec* pos, Vec* dir, ParticleBurstParams* params);
void initAlignedParticleBurst(ParticleGroup* g, Vec* pos, Vec* dir, Vec* vel, ParticleBurstParams* params);
BOOL updateAndDrawSkidMarks(u8* group);

/* The first word of a shape: the color of its header record. */
typedef struct FireworkHeader {
#ifndef LITTLE_ENDIAN_CPU
    u16 hasZ : 1;
    u16 count : 15;
#else
    u16 count : 15;
    u16 hasZ : 1;
#endif
} FireworkHeader;

typedef struct RibbonEmitter {
    /* 0x00 */ u8 _00[0x10];
    /* 0x10 */ ParticleTextures* file;
    /* 0x14 */ u8 _14[0x18 - 0x14];
    /* 0x18 */ f32 bounds[12];
    /* 0x48 */ ParticleBurstParams* sparkParams;
    /* 0x4C */ u8 spawnInterval;
    /* 0x4D */ u8 spawnTimer;
    /* 0x4E */ u8 batchCount;
    /* 0x4F */ u8 batch;
    /* 0x50 */ s32 boxCount;
    /* 0x54 */ u8 widthPercent;
    /* 0x55 */ u8 baseColor;
    /* 0x56 */ u8 colorScale;
} RibbonEmitter;

typedef struct RibbonLink {
    /* 0x00 */ struct RibbonLink* next;
    /* 0x04 */ struct RibbonLink* prev;
    /* 0x08 */ Vec pts[PARTICLE_RIBBON_LINK_POINTS];
} RibbonLink;

typedef struct RibbonParticle {
    /* 0x00 */ RibbonLink* next;
    /* 0x04 */ RibbonLink* tail;
    /* 0x08 */ Vec pts[PARTICLE_RIBBON_HEAD_POINTS];
    /* 0x38 */ f32 velocityScale;
    union {
        /* 0x3C */ u32 rgba;
        /* 0x3C */ u8 color[4];
    };
    /* 0x40 */ Vec vel;
    /* 0x4C */ f32 accelY;
    /* 0x50 */ s16 life;
    /* 0x52 */ s16 size;
    /* 0x54 */ u16 texIndex;
    /* 0x56 */ u8 fadeStep;
    /* 0x57 */ u8 links;
    /* 0x58 */ u8 head;
    /* 0x59 */ u8 linkHead;
    /* 0x5A */ u8 len;
    /* 0x5B */ u8 filled;
} RibbonParticle;

#define NIBBLES_TO_BYTES(c) \
    (((c) & 0xF) | (((c) & 0xF) << 4) | (((c) & 0xF0) << 4) | (((c) & 0xF0) << 8) | (((c) & 0xF00) << 8) | \
     (((c) & 0xF00) << 12) | (((c) & 0xF000) << 12) | (((c) & 0xF000) << 16))

typedef struct ParticleBox {
    Vec min;
    Vec max;
} ParticleBox;

typedef struct ParticleSortEntry {
    ParticleNode* node;
    f32 z;
} ParticleSortEntry;

static inline void* sortNodesByDepth(void* head, s32 count, Mtx m) {
    u32 n;
    ParticleSortEntry* buf;
    ParticleSortEntry* cursor;
    ParticleNode* node;
    s32 i;
    ParticleSortEntry* p;
    Vec tmp;

    i = 0;
    n = count;
    if ((s32)n != 0) {
        buf = _OSAllocFromHeap(0x20, (int)count * (2 * sizeof(ParticleSortEntry)));
        node = head;
        cursor = buf;
        while (node != NULL) {
            if (i >= count) {
                OSReport("zsort particle err.\n");
                break;
            }
            cursor->node = node;
            PSMTXMultVec(m, &node->pos, &tmp);
            cursor->z = tmp.z;
            cursor++;
            i++;
            node = node->next;
        }
        MERGE_SORT(buf, buf + count, count, sizeof(ParticleSortEntry), (SortCompareFn)compareParticleZ);
        head = buf->node;

        p = buf;
        while (--n != 0) {
            p->node->next = p[1].node;
            p++;
        }
        p->node->next = NULL;
        freeMemoryBlock(buf);
    }
    return head;
}

void setParticleQuadSize(f32 x, f32 y);

static inline ParticleGroup* findGroupAfter(ParticleGroup* g, u8 id) {
    if (g == NULL) {
        g = (ParticleGroup*)&activeParticleGroups;
    }
    while ((g = g->next) != NULL) {
        if (g->type == id) {
            break;
        }
    }
    return g;
}

static inline void initSparkNodes(ParticleGroup* g, ParticleSpawnParams* src) {
    ParticleNode* node;

    g->texture = src->texture;
    node = g->nodes;
    do {
        node->texIndex = src->texIndex;
        node->life = src->life;
        node->delay = 0;
        node->vel.x = src->vel.x * src->velScale;
        node->vel.y = src->vel.y * src->velScale;
        node->vel.z = src->vel.z * src->velScale;
        node->acc.x = src->acc.x * src->accScale;
        node->acc.y = src->acc.y * src->accScale;
        node->acc.z = src->acc.z * src->accScale;
        node->sizeX = node->sizeY = src->sizeStart;
        node->colorR = src->color[0];
        node->colorG = src->color[1];
        node->colorB = src->color[2];
        node->alpha = src->alphaStart;
        memcpy(&node->pos, &src->pos, sizeof(Vec));
        node->sizeStep = (src->sizeEnd - src->sizeStart) / (f32)src->life;
        node->alphaStep = (src->alphaEnd - src->alphaStart) / src->life;
    } while ((node = node->next) != NULL);
}

typedef struct MtxBlob {
    Mtx m;
} MtxBlob;

typedef struct ParticleUV {
    f32 u;
    f32 v;
} ParticleUV;

ParticleUV particleQuadUVs[] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};

static inline f32 easeCos(f32 t) {
    f32 fr = t - (f32)(s32)t;
    f32 whole = t - fr;
    s32 n;

    if (fr > 1.0f) {
        fr -= (f32)(s32)fr;
    }
    n = easeCosIterations;
    while (n--) {
        fr = (1.0f - particleCos((s32)(1024.0f * fr))) / 2.0f;
    }
    return whole + fr;
}

static inline void initSkidMarkNode(ParticleGroup* g, Vec* pos, s32 id, SkidMarkParams* params) {
    SkidMarkNode* node;
    s16 life;

    g->texture = (u32)params->texture;
    node = (SkidMarkNode*)g->nodes;
    node->end.x = pos->x;
    node->end.y = pos->y;
    node->end.z = pos->z;
    node->start.x = pos->x;
    node->start.y = pos->y;
    node->start.z = pos->z;
    node->width = (f32)params->width / 100000.0f;
    node->peakAlpha = params->peakAlpha;
    node->id = id;
    node->color[RGBA_CHANNEL(0)] = node->color[RGBA_CHANNEL(1)] = node->color[RGBA_CHANNEL(2)] = node->color[RGBA_CHANNEL(3)] = 0xFF;
    node->delay = 1;
    life = params->life;
    node->remaining = life;
    node->life = life;
    node->kind = 1;
    node->texIndex = params->texIndex;
}

static inline void initNodePool(void) {
    s32 i;

    memset(particleNodes, 0, sizeof(particleNodes));
    for (i = 0; i < PARTICLE_NODE_POOL_SIZE - 1; i++) {
        (particleNodes + i)->next = particleNodes + (i + 1);
    }
}

static inline void initGroupPool(void) {
    s32 i;

    memset(particleGroups, 0, sizeof(particleGroups));
    for (i = 0; i < PARTICLE_GROUP_POOL_SIZE - 1; i++) {
        (particleGroups + i)->next = particleGroups + (i + 1);
    }
    particleGroupFreeList = particleGroups;
}

static inline void initCosTable(void) {
    s32 i;

    for (i = 0; i < PARTICLE_COS_COUNT; i++) {
        particleCosine[i] = (f32)cos(3.141592654 * (double)i / 1025.0);
    }
}

static f32 particleRadiansPerDegree(void);

/* Forward declarations: definitions are in reverse address order (-inline deferred). */
void initParticleSystem(void);
void updateAndDrawParticles(void);
void resetParticleSystem(void);
void setParticleViewMtx(Mtx src);
void getParticleViewMtx(Mtx dest);
void getParticleRotationMtx(Mtx dest);
void setParticleQuadSize(f32 x, f32 y);
void setParticleXform(f32 scaleX, f32 scaleY, f32 rot);
void drawParticleQuad(void* particle, int texture);
void loadParticleTexture(void* file, int idx, int wrapS, int wrapT);
void* allocParticleEffect(void* update, int priority, int kind, int count, int requireAll, u8 type);
void* findParticleGroup(int arg0, u8 arg1);
void freeParticleEffect(void* effect);
BOOL particleGroupTypeExists(u8 id);
void freeParticleGroupsOfType(u8 arg0);
ParticleGroup* allocParticleNodes(void* buf, int count, int requireAll);
void freeParticleList(void* particles);
f32 particleSin(s32 angle);
f32 particleCos(s32 angle);
void randomDirectionInRange(Vec* in, Vec* out, f32 minElevation, f32 maxElevation, f32 minAzimuth, f32 maxAzimuth);
void spawnBouncingParticles(s32 count, u32 color, Vec* start, Vec* direction, f32 speed, u32 spawnFrames, f32 size, s32 texture);
BOOL updateAndDrawBouncingParticles(u8* group);
void spawnFlareBurstAtBone(u16 id, s32 player, s32 other, RadialParticleParams* params);
void spawnFadingFlare(Vec* pos);
void spawnFlareBurst(Vec* pos, RadialParticleParams* params);
s32 compareParticleZ(const f32* a, const f32* b);
void* sortParticleList(void* head, s32 count);
void spawnParticleRing(Vec* pos, ParticleBurstParams* params);
void initParticleRing(ParticleGroup* g, Vec* pos, ParticleBurstParams* params);
BOOL updateAndDrawBurstParticles(u8* group);
void spawnParticleBurst(Vec* pos, Vec* dir, void* params, s32 id);
void initParticleBurst(ParticleGroup* g, Vec* pos, Vec* dir, ParticleBurstParams* params);
void spawnAlignedParticleBurst(Vec* start, Vec* dir, Vec* vel, ParticleBurstParams* params, int id);
void initAlignedParticleBurst(ParticleGroup* g, Vec* pos, Vec* dir, Vec* vel, ParticleBurstParams* params);
BOOL drawFireball(u8* group);
void spawnFireball(Vec* start, Vec* dir, void* header);
void spawnSkidMark(Vec* pos, s32 id, SkidMarkParams* params);
BOOL extendSkidMark(Vec* src, s32 id);
BOOL updateAndDrawSkidMarks(u8* group);
BOOL updateAndDrawFlares(u8* group);
BOOL updateAndDrawFadingFlares(u8* group);
void setPeachStarEffectTarget(Vec* target);
BOOL updateAndDrawPeachStarEffect(u8* group);
void spawnDaisyStarEffect(Vec* from, Vec* to, DaisyStarParams* params);
void setDaisyStarEffectTarget(Vec* target);
BOOL updateAndDrawDaisyStarEffect(u8* group);
void initBallTrailParticles(ParticleGroup* g, Vec* pos, Vec* dir, BallTrailParams* params);
void spawnWaterSplash(Vec* pos, WaterSplashParams* params, u8 withSpray);
void initWaterSplash(WaterSplashEmitter* splash, WaterSplashParams* params, Vec* pos);
BOOL updateAndDrawWaterSplash(u8* group);
u8 updateAndDrawWaterRipple(u8* group, u8* item);
u8 updateAndDrawSplashSpray(u8* group, u8* item);
void spawnRadialParticles(Vec* pos, RadialParticleParams* params);
BOOL updateAndDrawRadialParticles(u8* group);
void initRotatingParticles(ParticleGroup* g, Vec* origin, Vec* dirIn, RotatingParticleParams* params);
void spawnRotatingParticles(Vec* pos, Vec* dirIn, RotatingParticleParams* params);
BOOL updateAndDrawRotatingParticles(u8* group);
void spawnFirework(Vec* from, Vec* to, FireworkParams* params, FireworkPoint* pattern, u32* colors, ParticleBurstParams* sparkParams, s32 flash);
void updateFireworkLight(void);
BOOL updateAndDrawFirework(u8* group);
void setParticleGroupAlpha(u8 id, f32 value);
void spawnChargeParticles(f32 scale, Vec* origin, Vec* target, ChargeParticleParams* params, u8 id);
void initChargeParticles(ChargeEmitter* emitter, Vec* origin, Vec* target, ChargeParticleParams* params, f32 scale);
BOOL updateAndDrawChargeParticles(u8* group);
void spawnSparkParticles(ParticleSpawnParams* src);
BOOL updateAndDrawSparkParticles(u8* group);

void initParticleSystem(void) {
    s32 i;

    memset(particleNodes, 0, sizeof(particleNodes));
    for (i = 0; i < PARTICLE_NODE_POOL_SIZE - 1; i++) {
        (particleNodes + i)->next = particleNodes + (i + 1);
    }
    particleNodeFreeList = particleNodes;
    particleResetPending = FALSE;
    activeParticleGroups.prev = NULL;
    activeParticleGroups.next = NULL;
    initGroupPool();
    initCosTable();
    lbl_803CBC7C = 0;
}

void updateAndDrawParticles(void) {
    ParticleGroup* g;
    ParticleGroup* found;
    BOOL result;
    GXTexObj texObj;

    if (particleResetPending != FALSE) {
        particleResetPending = FALSE;
        g = activeParticleGroups.next;
        while (g != NULL) {
            found = g;
            g = g->next;
            if (found->update != NULL) {
                if (found->prev != NULL) {
                    found->prev->next = found->next;
                }
                if (found->next != NULL) {
                    found->next->prev = found->prev;
                }
                found->update = NULL;
                freeParticleList(found->nodes);
                found->prev = NULL;
                found->next = particleGroupFreeList;
                particleGroupFreeList = found;
            }
        }
        activeParticleGroups.next = NULL;
        return;
    }

    if (activeParticleGroups.next == NULL) {
        return;
    }

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetCullMode(GX_CULL_NONE);
    GXInitTexObj(&texObj, particleWhiteTexture, 4, 4, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&texObj, GX_TEXMAP0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetProjection((void*)getDrawCamera(getCurrentDrawView()), GX_PERSPECTIVE);
    GXLoadPosMtxImm(particleView, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
#if VERSION >= VERSION_JP // the demos leave the fog of the scene on
    SetFogNone();
#endif

    g = activeParticleGroups.next;
    while (g != NULL) {
        if (g->update != NULL) {
            result = g->update((u8*)g);
            if (result != FALSE) {
                found = g;
            }
        }
        g = g->next;
        if (result != FALSE && found->update != NULL) {
            if (found->prev != NULL) {
                found->prev->next = found->next;
            }
            if (found->next != NULL) {
                found->next->prev = found->prev;
            }
            found->update = NULL;
            freeParticleList(found->nodes);
            found->prev = NULL;
            found->next = particleGroupFreeList;
            particleGroupFreeList = found;
        }
    }
}

void resetParticleSystem(void) {
#if VERSION >= VERSION_JP // the demos do not stop the drawing meanwhile
    particleResetPending = TRUE;
#endif
    initNodePool();
    particleNodeFreeList = particleNodes;
    particleResetPending = FALSE;
    activeParticleGroups.prev = NULL;
    activeParticleGroups.next = NULL;
    initGroupPool();
    initCosTable();
    lbl_803CBC7C = 0;
}

void setParticleViewMtx(Mtx src) {
    PSMTXCopy(src, particleView);
    makeBillboardRotation(src, particleInverse);
    PSMTXCopy(particleInverse, particleRotation);
    particleRotation[2][3] = 0.0f;
    particleRotation[1][3] = 0.0f;
    particleRotation[0][3] = 0.0f;
    setParticleQuadSize(1.0f, 1.0f);
}

void getParticleViewMtx(Mtx dest) {
    PSMTXCopy(particleView, dest);
}

void getParticleRotationMtx(Mtx dest) {
    PSMTXCopy(particleRotation, dest);
}

void setParticleQuadSize(f32 x, f32 y) {
    s32 i;

    particleQuad[0].x = 0.5f * -x;
    particleQuad[0].y = 0.5f * -y;
    particleQuad[0].z = 0.0f;
    particleQuad[1].x = 0.5f * x;
    particleQuad[1].y = 0.5f * -y;
    particleQuad[1].z = 0.0f;
    particleQuad[2].x = 0.5f * x;
    particleQuad[2].y = 0.5f * y;
    particleQuad[2].z = 0.0f;
    particleQuad[3].x = 0.5f * -x;
    particleQuad[3].y = 0.5f * y;
    particleQuad[3].z = 0.0f;
    for (i = 0; i < 4; i++) {
        PSMTXMultVec(particleRotation, &particleQuad[i], &particleQuad[i]);
    }
}

void setParticleXform(f32 scaleX, f32 scaleY, f32 rot) {
    Mtx xform;
    Mtx rotMtx;
    int i;

    particleQuad[0].x = 0.5f * -scaleX;
    particleQuad[0].y = 0.5f * -scaleY;
    particleQuad[0].z = 0.0f;
    particleQuad[1].x = 0.5f * scaleX;
    particleQuad[1].y = 0.5f * -scaleY;
    particleQuad[1].z = 0.0f;
    particleQuad[2].x = 0.5f * scaleX;
    particleQuad[2].y = 0.5f * scaleY;
    particleQuad[2].z = 0.0f;
    particleQuad[3].x = 0.5f * -scaleX;
    particleQuad[3].y = 0.5f * scaleY;
    particleQuad[3].z = 0.0f;
    PSMTXRotRad(rotMtx, 'z', MTXDegToRad(rot));
    PSMTXConcat(particleRotation, rotMtx, xform);
    for (i = 0; i < 4; i++) {
        PSMTXMultVec(xform, &particleQuad[i], &particleQuad[i]);
    }
}

void drawParticleQuad(void* particle, int texture) {
    FlareNode* item = particle;
    ParticleTextures* base = (ParticleTextures*)texture;
    s32 k;

    loadParticleTexture(base, item->texIndex, GX_CLAMP, GX_CLAMP);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (k = 0; k < 4; k++) {
        u16* uv;

        GXPosition3f32(item->pos.x + particleQuad[k].x, item->pos.y + particleQuad[k].y, item->pos.z + particleQuad[k].z);
        GXColor1u32(item->color);
        uv = &particleQuadTexCoords[(item->uvIndex + k) * 2];
        GXTexCoord2f32((f32)uv[0], (f32)uv[1]);
    }
}

void loadParticleTexture(void* file, int idx, int wrapS, int wrapT) {
    GXTexObj texObj;
    GXTlutObj tlutObj;
    TextureBody* tex;
    ParticleTextures* base = file;

    if (base == NULL) {
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        return;
    }
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
    tex = &base->entries[base->entries[idx].redirectIndex];
    if (tex->tlut != NULL) {
        GXInitTexObjCI(&texObj, tex->pixels, tex->width, tex->height, tex->gxFormat, wrapS, wrapT, GX_FALSE, GX_TLUT0);
        GXInitTlutObj(&tlutObj, tex->tlut, tex->tlutFormat, tex->tlutEntries);
        GXLoadTlut(&tlutObj, GX_TLUT0);
    } else {
        GXInitTexObj(&texObj, tex->pixels, tex->width, tex->height, tex->gxFormat, wrapS, wrapT, GX_FALSE);
    }
    GXInitTexObjLOD(&texObj, GX_LINEAR, GX_LINEAR, tex->minLOD, tex->maxLOD, tex->lodBias, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&texObj, GX_TEXMAP1);
}

void* allocParticleEffect(void* update, int priority, int kind, int count, int requireAll, u8 type) {
    ParticleGroup* g = allocParticleNodes(particleGroupFreeList, count, requireAll);
    ParticleGroup* prev;

    if (g == NULL) {
        return NULL;
    }
    prev = (ParticleGroup*)&activeParticleGroups;
    particleGroupFreeList = ((ParticleGroup*)particleGroupFreeList)->next;
    g->update = update;
    g->priority = priority;
    g->type = type;
    g->active = TRUE;
    g->kind = kind;
    g->next = NULL;
    g->prev = NULL;

    while (prev->next != NULL && prev->next->priority < g->priority) {
        prev = prev->next;
    }
    g->next = prev->next;
    if (g->next != NULL) {
        g->next->prev = g;
    }
    g->prev = prev;
    prev->next = g;
    return g;
}

void* findParticleGroup(int arg0, u8 arg1) {
    return findGroupAfter((ParticleGroup*)arg0, arg1);
}

void freeParticleEffect(void* effect) {
    ParticleGroup* g = effect;

    if (g->update == NULL) {
        return;
    }
    if (g->prev != NULL) {
        g->prev->next = g->next;
    }
    if (g->next != NULL) {
        g->next->prev = g->prev;
    }
    g->update = NULL;
    freeParticleList(g->nodes);
    g->prev = NULL;
    g->next = particleGroupFreeList;
    particleGroupFreeList = g;
}

BOOL particleGroupTypeExists(u8 id) {
    ParticleGroup* g = activeParticleGroups.next;

    while (g != NULL) {
        if (g->type == id) {
            return TRUE;
        }
        g = g->next;
    }
    return FALSE;
}

void freeParticleGroupsOfType(u8 arg0) {
    ParticleGroup* node = activeParticleGroups.next;
    ParticleGroup* found;

    while (node != NULL) {
        found = (node->type == arg0) ? node : NULL;
        node = node->next;
        if (found != NULL && found->update != NULL) {
            if (found->prev != NULL) {
                found->prev->next = found->next;
            }
            if (found->next != NULL) {
                found->next->prev = found->prev;
            }
            found->update = NULL;
            freeParticleList(found->nodes);
            found->prev = NULL;
            found->next = particleGroupFreeList;
            particleGroupFreeList = found;
        }
    }
}

ParticleGroup* allocParticleNodes(void* buf, int count, int requireAll) {
    s32 taken = 0;
    ParticleNode* cur = particleNodeFreeList;
    ParticleNode* last = NULL;

    if (buf != NULL) {
        while (cur != NULL && count != 0) {
            last = cur;
            cur = cur->next;
            taken++;
            count--;
        }
        if (requireAll != 0 && count != 0) {
            return NULL;
        }
        ((ParticleGroup*)buf)->count = taken;
        if (taken != 0) {
            ((ParticleGroup*)buf)->nodes = particleNodeFreeList;
            particleNodeFreeList = cur;
            if (last != NULL) {
                last->next = NULL;
            }
        } else {
            ((ParticleGroup*)buf)->nodes = NULL;
        }
    }
    return buf;
}

void freeParticleList(void* particles) {
    ParticleNode* tail = particles;

    while (tail != NULL && tail->next != NULL) {
        tail = tail->next;
    }
    if (tail != NULL) {
        tail->next = particleNodeFreeList;
        particleNodeFreeList = particles;
    }
}

void sortParticleGroupByDepth(ParticleGroup* group) {
    ParticleNode* node = group->nodes;
    ParticleNode* best;
    u32 count = 0;

    while (node != NULL && group->count > count) {
        ParticleNode* next = node->next;

        if (node->delay <= 0 && node->life != 0) {
            Vec tmp;
            Vec cand;
            f32 bestZ;
            ParticleNode* nodeNext;
            ParticleNode* bestNext;
            ParticleNode saved;

            PSMTXMultVec(particleView, &node->pos, &tmp);
            bestZ = tmp.z;
            best = NULL;
            for (; next != NULL; next = next->next) {
                if (next->delay <= 0 && next->life != 0) {
                    PSMTXMultVec(particleView, &next->pos, &cand);
                    if (bestZ > cand.z) {
                        best = next;
                        bestZ = cand.z;
                    }
                }
            }
            if (best != NULL) {
                nodeNext = node->next;
                bestNext = best->next;
                saved = *node;
                *node = *best;
                *best = saved;
                node->next = nodeNext;
                best->next = bestNext;
            }
        }
        node = node->next;
        count++;
    }
}

f32 particleSin(s32 angle) {
    s32 idx = angle + 0x600;

    if (idx < 0) {
        idx = -idx;
    }
    idx &= (PARTICLE_ANGLE_TURN - 1);
    if (idx >= PARTICLE_ANGLE_HALF_TURN + 1) {
        idx = PARTICLE_ANGLE_TURN - idx;
    }
    return particleCosine[idx];
}

f32 particleCos(s32 angle) {
    s32 idx;

    if (angle < 0) {
        angle = -angle;
    }
    idx = angle & (PARTICLE_ANGLE_TURN - 1);
    if (idx >= PARTICLE_ANGLE_HALF_TURN + 1) {
        idx = PARTICLE_ANGLE_TURN - idx;
    }
    return particleCosine[idx];
}

// Without the pragma MWCC inlines this into every spawner.
#pragma dont_inline on
void randomDirectionInRange(Vec* in, Vec* out, f32 minElevation, f32 maxElevation, f32 minAzimuth, f32 maxAzimuth) {
    Vec axis;
    Vec referenceAxis = {1.0f, 0.0f, 0.0f};
    Vec direction;
    Quaternion quat;
    Mtx rot;
    s32 elevation;
    s32 azimuth;

    if (in != NULL) {
        memcpy(&direction, in, sizeof(Vec));
        in = &direction;
    }

    elevation = (s32)(2048.0f * (minElevation / 360.0f) + 0.5f);
    elevation = (maxElevation != minElevation)
                    ? elevation + rand() % (s32)(2048.0f * ((maxElevation - minElevation) / 360.0f) + 0.5f)
                    : elevation;
    out->x = particleSin(elevation - 0x600);
    out->y = particleSin(elevation);

    azimuth = (s32)(2048.0f * (minAzimuth / 360.0f) + 0.5f);
    if (maxAzimuth != minAzimuth) {
        azimuth += rand() % (s32)(2048.0f * ((maxAzimuth - minAzimuth) / 360.0f) + 0.5f);
    }
    out->z = out->x * particleSin(azimuth);
    if ((s32)azimuth < 0) {
        azimuth = -azimuth;
    }
    azimuth &= (PARTICLE_ANGLE_TURN - 1);
    if (azimuth >= PARTICLE_ANGLE_HALF_TURN + 1) {
        azimuth = PARTICLE_ANGLE_TURN - azimuth;
    }
    out->x *= particleCosine[azimuth];

    if (in != NULL && PSVECMag(in)) {
        quat.w = (f32)acos(PSVECDotProduct(&referenceAxis, in));
        PSVECCrossProduct(&referenceAxis, in, &axis);
        if (PSVECMag(&axis)) {
            C_QUATRotAxisRad(&quat, &axis, quat.w);
            PSMTXQuat(rot, &quat);
            PSMTXMultVec(rot, out, out);
        } else {
            PSVECScale(out, PSVECMag(in), out);
        }
    }
}
#pragma dont_inline reset

void spawnBouncingParticles(s32 count, u32 color, Vec* start, Vec* direction, f32 speed, u32 spawnFrames, f32 size, s32 texture) {
    ArcEmitter* emitter;

    emitter = (ArcEmitter*)allocParticleEffect(updateAndDrawBouncingParticles, PARTICLE_PRIORITY_DEFAULT, 0, count, TRUE, PARTICLE_GROUP_TYPE_BOUNCE);
    if (emitter != NULL) {
        emitter->texture = texture;
        memcpy(&emitter->start, start, sizeof(Vec));
        memcpy(&emitter->direction, direction, sizeof(Vec));
        emitter->speed = speed;
        emitter->spawnFrames = spawnFrames;
        emitter->bounce = -0.4f;
        emitter->ground = -0.0001f;
        emitter->color = color;
        emitter->size = size;
    }
}

static inline void stepDrift(DriftParticle* p) {
    s32 i;
    s32 c;

    for (i = 0; i < 3; i++) {
        c = p->color[RGBA_CHANNEL(i)] + p->dcolor[RGBA_CHANNEL(i)];
        if (c < 0) {
            c = 0;
        } else if (c > 255) {
            c = 255;
        }
        p->color[RGBA_CHANNEL(i)] = c;
        p->accelAxis[i] = p->forceAxis[i] / p->mass;
        p->velAxis[i] += p->accelAxis[i];
        p->posAxis[i] += p->velAxis[i];
    }
    c = p->color[RGBA_CHANNEL(i)] + p->dcolor[RGBA_CHANNEL(i)];
    if (c < 0) {
        c = 0;
    } else if (c > 255) {
        c = 255;
    }
    p->color[RGBA_CHANNEL(i)] = c;
}

BOOL updateAndDrawBouncingParticles(u8* group) {
    ArcEmitter* emitter = (ArcEmitter*)group;
    s32 yaw;
    DriftParticle* p = emitter->particles;
    s32 alive = 0;
    s32 pitch;
    s32 index;
    s32 sineIndex;
    Quaternion q;
    Vec referenceAxis = {0.0f, -1.0f, 0.0f};
    Vec direction;
    Vec axis;
    Vec velocity;
    Mtx rotation;
    f32 halfSin;
    f32 angle;
    f32 sinPitch;
    f32 cosPitch;
    f32 speed;
    f32 spread;

    setParticleQuadSize(p->w, p->h);
    memcpy(&direction, &emitter->direction, sizeof(Vec));
    angle = acos(PSVECDotProduct(&referenceAxis, &direction));
    PSVECCrossProduct(&referenceAxis, &direction, &axis);
    angle *= 0.5f;
    halfSin = sin(angle);
    q.w = cos(angle);
    q.x = axis.x * halfSin;
    q.y = axis.y * halfSin;
    q.z = axis.z * halfSin;
    PSMTXQuat(rotation, &q);
    do {
        if (p->delay > 0) {
            p->delay -= (g_System.animationsFrozen == 0);
        } else if (p->remaining != 0) {
            if (g_System.animationsFrozen == 0) {
                p->force.z = 0.0f;
                p->force.x = 0.0f;
                p->force.y = 0.16344418f * p->mass;
                p->force.x += 0.001f * (-p->vel.x * p->mass);
                p->force.y += 0.001f * (-p->vel.y * p->mass);
                p->force.z += 0.001f * (-p->vel.z * p->mass);
                stepDrift(p);
                if (p->vel.y > 0.0f && p->pos.y >= emitter->ground) {
                    p->vel.y *= emitter->bounce;
                    p->remaining--;
                }
                if (fabs(p->pos.x) > PARTICLE_BOUNCE_MAX_DISTANCE || fabs(p->pos.z) > PARTICLE_BOUNCE_MAX_DISTANCE) {
                    p->remaining = 0;
                }
            }
            drawParticleQuad(p, emitter->texture);
        } else if (emitter->spawnFrames != 0) {
            spread = bounceSpread;
            pitch = 512.0f * (1.0f - spread) + 512.0f * spread * rand() / 32767.0f;
            index = pitch;
            if (index < 0) {
                index = -index;
            }
            index &= (PARTICLE_ANGLE_TURN - 1);
            if (index >= PARTICLE_ANGLE_HALF_TURN + 1) {
                index = PARTICLE_ANGLE_TURN - index;
            }
            cosPitch = particleCosine[index];
            sineIndex = pitch + 0x600;
            if (sineIndex < 0) {
                sineIndex = -sineIndex;
            }
            sineIndex &= (PARTICLE_ANGLE_TURN - 1);
            if (sineIndex >= PARTICLE_ANGLE_HALF_TURN + 1) {
                sineIndex = PARTICLE_ANGLE_TURN - sineIndex;
            }
            sinPitch = particleCosine[sineIndex];
            yaw = rand();
            speed = emitter->speed / EU_VALUE((f32)framesPerSecond, 60.0f) * ((rand() & 0xF) + 90) / 100.0f;
            speed /= 0.001f;
            p->mass = 0.001f;
            p->pos.x = emitter->start.x;
            p->pos.y = emitter->start.y;
            p->pos.z = emitter->start.z;
            index = yaw;
            if (index < 0) {
                index = -index;
            }
            index &= (PARTICLE_ANGLE_TURN - 1);
            if (index >= PARTICLE_ANGLE_HALF_TURN + 1) {
                index = PARTICLE_ANGLE_TURN - index;
            }
            velocity.x = speed * cosPitch * particleCosine[index];
            velocity.y = -speed * sinPitch;
            velocity.z = speed * cosPitch * particleSin(yaw);
            velocity.y += 0.16344418f;
            PSMTXMultVec(rotation, &velocity, &velocity);
            p->vel.x = velocity.x;
            p->vel.y = velocity.y;
            p->vel.z = velocity.z;
            p->w = emitter->size;
            p->h = emitter->size;
            p->rgba = emitter->color;
            p->drgba = 0;
            p->remaining = 2;
            p->delay = yaw & bounceDelayMask;
            p->tex = 0xFF;
        } else {
            continue;
        }
        alive++;
    } while ((p = p->next) != NULL);
    if (emitter->spawnFrames > 0) {
        emitter->spawnFrames--;
    }
    return alive == 0;
}

void spawnFlareBurstAtBone(u16 id, s32 player, s32 other, RadialParticleParams* params) {
    Vec pos;
    Vec v;
    u32 colors[32];
    FlareParams* flare;
    ParticleGroup* g;
    FlareNode* node;
    u32 i;

    if (player < 0 || player >= HUGE_ANIM_OBJECT_COUNT || hugeAnimStruct.objects[player] == NULL) {
        return;
    }
    getCharacterPartPosition(player, id, (struct _VecXYZ*)&pos);
    if (other >= 0 && other < HUGE_ANIM_OBJECT_COUNT && hugeAnimStruct.objects[other] != NULL) {
        getCharacterPartPosition(other, id, (struct _VecXYZ*)&v);
        PSVECSubtract(&v, &pos, &v);
        PSVECScale(&v, 0.5f, &v);
        PSVECAdd(&pos, &v, &pos);
    }

    v.x = particleView[0][3];
    v.y = particleView[1][3];
    v.z = particleView[2][3];
    colors[0] = (flareParams.red << 24) | (flareParams.green << 16) | (flareParams.blue << 8) | 0xFF;
    for (i = 1; i < ARRAY_COUNT(colors); i++) {
        colors[i] = colors[0];
    }
    flare = &flareParams;
    flare->texture = (u32)effectTexture;
    g = allocParticleEffect(updateAndDrawFlares, PARTICLE_PRIORITY_DEFAULT, 0, 1, TRUE, 6);
    if (g != NULL) {
        g->texture = flare->texture;
        node = (FlareNode*)g->nodes;
        node->pos.x = pos.x;
        node->pos.y = pos.y;
        node->pos.z = pos.z;
        node->color = 0xFFFFFF00;
        node->peakAlpha = flare->peakAlpha;
        node->initialLife = node->life = flare->life;
        node->halfLife = flare->life / 2;
        node->sizeX = node->sizeY = node->size = flare->size / 100000.0f;
        node->endSize = flare->endSize / 100000.0f;
        node->texIndex = flare->texIndex;
    }
    if (params != NULL) {
        spawnRadialParticles(&pos, params);
    }
}

void spawnFadingFlare(Vec* pos) {
    FlareParams cfg;
    ParticleGroup* g;
    FlareNode* node;
    f32 size;

    memcpy(&cfg, &flareParams, sizeof(cfg));
    cfg.texture = (u32)effectTexture;
    cfg.peakAlpha = 0xFF;
    cfg.size = 500000;
    cfg.endSize = 700000;
    cfg.life = 0x20;

    g = allocParticleEffect(updateAndDrawFadingFlares, PARTICLE_PRIORITY_DEFAULT, 0, 1, TRUE, PARTICLE_GROUP_TYPE_FADING_FLARE);
    if (g != NULL) {
        g->texture = cfg.texture;
        node = (FlareNode*)g->nodes;
        node->pos.x = pos->x;
        node->pos.y = pos->y;
        node->pos.z = pos->z;
        node->color = 0xFFFFFF00;
        node->rgba[RGBA_CHANNEL(3)] = (u8)cfg.peakAlpha;
        node->peakAlpha = cfg.peakAlpha;
        node->initialLife = node->life = cfg.life;
        node->halfLife = cfg.life / 2;
        size = (f32)cfg.size / 100000.0f;
        node->size = size;
        node->sizeY = size;
        node->sizeX = size;
        node->endSize = (f32)cfg.endSize / 100000.0f;
        node->texIndex = (u8)cfg.texIndex;
    }
}

void spawnFlareBurst(Vec* pos, RadialParticleParams* params) {
    FlareParams* cfg = &flareParams;
    ParticleGroup* g;
    FlareNode* node;
    f32 size;
    f32 div = 100000.0f;

    flareParams.texture = (u32)effectTexture;
    g = allocParticleEffect(updateAndDrawFlares, PARTICLE_PRIORITY_DEFAULT, 0, 1, TRUE, 6);
    if (g != NULL) {
        g->texture = cfg->texture;
        node = (FlareNode*)g->nodes;
        node->pos.x = pos->x;
        node->pos.y = pos->y;
        node->pos.z = pos->z;
        node->color = 0xFFFFFF00;
        node->peakAlpha = cfg->peakAlpha;
        node->initialLife = node->life = cfg->life;
        node->halfLife = cfg->life / 2;
        size = (f32)cfg->size / div;
        node->size = size;
        node->sizeY = size;
        node->sizeX = size;
        node->endSize = (f32)cfg->endSize / div;
        node->texIndex = cfg->texIndex;
    }

    spawnRadialParticles(pos, params);
}

s32 compareParticleZ(const f32* a, const f32* b) {
    const ParticleSortEntry* ea = (const ParticleSortEntry*)a;
    const ParticleSortEntry* eb = (const ParticleSortEntry*)b;

    if (ea->z > eb->z) {
        return 1;
    }
    if (ea->z < eb->z) {
        return -1;
    }
    return 0;
}

void* sortParticleList(void* head, s32 count) {
    int n = count;
    return sortNodesByDepth(head, n, particleView);
}

void spawnParticleRing(Vec* pos, ParticleBurstParams* params) {
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    found = findGroupAfter(NULL, PARTICLE_GROUP_TYPE_BURST);
    if (found != NULL) {
        g = allocParticleNodes(&tmp, params->count, TRUE);
        if (g != NULL) {
            initParticleRing(g, pos, params);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = g->nodes;
            found->count += g->count;
        }
    } else {
        g = allocParticleEffect(updateAndDrawBurstParticles, DEMO_VALUE(1, 0x11), 0, params->count, TRUE, PARTICLE_GROUP_TYPE_BURST);
        if (g != NULL) {
            g->zWrite = GX_FALSE;
            initParticleRing(g, pos, params);
        }
    }
}

void initParticleRing(ParticleGroup* g, Vec* pos, ParticleBurstParams* params) {
    BurstParticle* node = (BurstParticle*)g->nodes;
    s32 i;
    s32 index;
    s32 angle;
    f32 sine;
    f32 cosine;
    f32 vel;
    f32 theta;
    f32 scale;

    g->texture = (u32)params->texture;
    for (i = 0; i < g->count; i++) {
        angle = (i * PARTICLE_ANGLE_TURN * 10 / g->count + 5) / 10;
        index = __abs(angle + 0x600) & (PARTICLE_ANGLE_TURN - 1);
        if (index >= PARTICLE_ANGLE_HALF_TURN + 1) {
            index = PARTICLE_ANGLE_TURN - index;
        }
        sine = particleCosine[index];
        cosine = particleCos(angle);
        node->pos.x = pos->x;
        node->pos.y = pos->y;
        node->pos.z = pos->z;

        vel = (f32)params->speed / 100000.0f * (1.0f - 0.01f * burstSpeedVariance + 0.02 * burstSpeedVariance * (rand() % 256) / 256.0);
        node->vel.x = sine * vel;
        node->vel.y = 0.0f;
        node->vel.z = cosine * vel;
        node->offset = 0.0f;

        theta = (f32)params->tiltSpread / 100000.0f * 3.1415927f / 180.0f * (f32)(0x80 - rand() % 256) / 128.0f
                + (f32)params->tilt / 100000.0f * 3.1415927f / 180.0f;
        sine = sin(theta);
        cosine = cos(theta);
        scale = (f32)params->scale / 100000.0f;
        node->cornerX = scale * (sine - cosine);
        node->cornerY = scale * (cosine + sine);
        node->scale = 0.01f * (f32)(8 - rand() % 16) + (f32)params->scale / 100000.0f;
        node->initialScaleFactor = (f32)params->initialScaleFactor / 100000.0f;
        node->finalScaleFactor = (f32)params->finalScaleFactor / 100000.0f;
        node->fadeOutFrames = params->life - params->fadeInFrames;
        node->velocityFactor = (f32)params->velocityFactor / 100000.0f
                               * (1.0f - 0.01f * burstSpeedVariance + 0.02 * burstSpeedVariance * (rand() % 256) / 256.0);
        node->color = params->color;
        node->peakAlpha = params->peakAlpha;
        node->offset = (f32)params->offset / 100000.0f;
        node->offsetMode = params->offsetMode;
        node->life = node->remaining = params->life;
        node->_4C = 1;
        node->_4E = 0;
        node->texIndex = params->texIndex;
        node->additive = params->additive;
        node = node->next;
    }
}

static inline BurstParticle* sortBurstParticles(BurstParticle* head, int count) {
    s32 n;
    ParticleSortEntry* buf;
    ParticleSortEntry* cursor;
    BurstParticle* node;
    s32 i;
    ParticleSortEntry* p;
    Vec tmp;

    i = 0;
    n = count;
    if (count != 0) {
        buf = _OSAllocFromHeap(0x20, count * 2 * sizeof(ParticleSortEntry));
        node = head;
        cursor = buf;
        while (node != NULL) {
            if (i >= count) {
                OSReport("zsort particle err.\n");
                break;
            }
            cursor->node = (ParticleNode*)node;
            PSMTXMultVec(particleView, &node->pos, &tmp);
            cursor->z = tmp.z;
            cursor++;
            i++;
            node = node->next;
        }
        MERGE_SORT(buf, buf + count, count, sizeof(ParticleSortEntry), (SortCompareFn)compareParticleZ);
        head = (BurstParticle*)buf->node;

        p = buf;
        while (--n != 0) {
            ((BurstParticle*)p->node)->next = (BurstParticle*)p[1].node;
            p++;
        }
        ((BurstParticle*)p->node)->next = NULL;
        freeMemoryBlock(buf);
    }
    return head;
}

BOOL updateAndDrawBurstParticles(u8* group) {
    ParticleGroup* e = (ParticleGroup*)group;
    s32 alive = 0;
    s32 blend;
    BurstParticle** link;
    BurstParticle* dead;
    BurstParticle* tail;
    BurstParticle* p;
    s32 alpha;
    s32 i;
    f32 r;
    f32 ofs;
    Vec a;
    Vec b;

    GXLoadPosMtxImm(particleView, GX_PNMTX0);
    GXSetZMode(GX_TRUE, GX_LEQUAL, e->zWrite);
    blend = -1;
    {
        s32 count = e->count;
        p = sortBurstParticles((BurstParticle*)e->nodes, count);
    }
    e->nodes = (ParticleNode*)p;
    link = (BurstParticle**)&e->nodes;
    tail = NULL;
    dead = NULL;
    do {
        if (blend != p->additive) {
            blend = p->additive;
            if (p->additive != 0) {
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
            } else {
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            }
        }
        if (p->offsetMode == 0) {
            if (p->cornerX * p->cornerX > p->cornerY * p->cornerY) {
                r = p->scale * p->cornerX / 2.0f;
            } else {
                r = p->scale * p->cornerY / 2.0f;
            }
            ofs = r;
            if (r > 0.0f) {
                ofs = -r;
            }
            ofs *= p->offset;
            particleQuad[0].x = -p->scale * p->cornerX / 2.0f;
            particleQuad[0].y = ofs - p->scale * p->cornerY / 2.0f;
            particleQuad[0].z = 0.0f;
            particleQuad[1].x = -p->scale * p->cornerY / 2.0f;
            particleQuad[1].y = p->scale * p->cornerX / 2.0f + ofs;
            particleQuad[1].z = 0.0f;
            particleQuad[2].x = p->scale * p->cornerX / 2.0f;
            particleQuad[2].y = p->scale * p->cornerY / 2.0f + ofs;
            particleQuad[2].z = 0.0f;
            particleQuad[3].x = p->scale * p->cornerY / 2.0f;
            particleQuad[3].y = ofs - p->scale * p->cornerX / 2.0f;
            particleQuad[3].z = 0.0f;
        } else {
            a.x = p->cornerX / 2.0f;
            a.y = p->cornerY / 2.0f;
            a.z = 0.0f;
            b.x = p->cornerY / 2.0f;
            b.y = -p->cornerX / 2.0f;
            b.z = 0.0f;
            PSVECAdd(&a, &b, &b);
            PSVECNormalize(&b, &b);
            PSVECScale(&b, p->offset, &b);
            particleQuad[0].x = b.x - p->scale * p->cornerX / 2.0f;
            particleQuad[0].y = b.y - p->scale * p->cornerY / 2.0f;
            particleQuad[0].z = 0.0f;
            particleQuad[1].x = b.x - p->scale * p->cornerY / 2.0f;
            particleQuad[1].y = p->scale * p->cornerX / 2.0f + b.y;
            particleQuad[1].z = 0.0f;
            particleQuad[2].x = p->scale * p->cornerX / 2.0f + b.x;
            particleQuad[2].y = p->scale * p->cornerY / 2.0f + b.y;
            particleQuad[2].z = 0.0f;
            particleQuad[3].x = p->scale * p->cornerY / 2.0f + b.x;
            particleQuad[3].y = b.y - p->scale * p->cornerX / 2.0f;
            particleQuad[3].z = 0.0f;
        }
        if (p->fadeOutFrames <= p->remaining) {
            if (g_System.animationsFrozen == 0) {
                p->scale *= p->initialScaleFactor;
            }
            alpha = p->peakAlpha * (p->life - p->remaining) / (p->life - p->fadeOutFrames);
        } else {
            if (g_System.animationsFrozen == 0) {
                p->scale *= p->finalScaleFactor;
            }
            alpha = p->peakAlpha * p->remaining / p->fadeOutFrames;
        }
        for (i = 0; i < 4; i++) {
            PSMTXMultVec(particleRotation, &particleQuad[i], &particleQuad[i]);
        }
        drawParticleQuad(p, e->texture);
        if (alpha < 0) {
            p->remaining = 0;
        } else if (g_System.animationsFrozen == 0) {
            p->pos.x += p->vel.x;
            p->pos.y += p->vel.y;
            p->pos.z += p->vel.z;
            p->vel.x *= p->velocityFactor;
            p->vel.y *= p->velocityFactor;
            p->vel.z *= p->velocityFactor;
            p->rgba[RGBA_CHANNEL(3)] = alpha;
            p->remaining--;
        }
        if (p->remaining == 0) {
            *link = p->next;
            if (tail != NULL) {
                tail->next = p;
            } else {
                dead = p;
            }
            tail = p;
            p->next = NULL;
            e->count--;
        } else {
            link = &p->next;
            alive++;
        }
        p = *link;
    } while (p != NULL);
    if (dead != NULL) {
        freeParticleList(dead);
    }
    return alive == 0;
}

void spawnParticleBurst(Vec* position, Vec* direction, void* config, s32 id) {
    ParticleBurstParams* params = (ParticleBurstParams*)config;
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    if (params->count <= 0) {
        return;
    }

    found = findGroupAfter(NULL, id);
    if (found != NULL) {
        g = allocParticleNodes(&tmp, params->count, TRUE);
        if (g != NULL) {
            initParticleBurst(g, position, direction, params);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = g->nodes;
            found->count += g->count;
        }
    } else {
        g = allocParticleEffect(updateAndDrawBurstParticles, DEMO_VALUE(1, 0x11), 0, params->count, TRUE, id);
        if (g != NULL) {
            g->zWrite = GX_FALSE;
            initParticleBurst(g, position, direction, params);
        }
    }
}

void initParticleBurst(ParticleGroup* g, Vec* pos, Vec* dir, ParticleBurstParams* params) {
    BurstParticle* node = (BurstParticle*)g->nodes;
    Mtx rot;
    Mtx xform;
    Vec tmp;
    Vec axis;
    Vec referenceAxis = {0.0f, -1.0f, 0.0f};
    Vec cross;
    Quaternion quat;
    f32 mag;
    f32 s;
    f32 co;
    f32 angle;
    f32 theta;
    f32 scale;
    f32 speed;
    s32 i;

    g->texture = (u32)params->texture;
    PSVECNormalize(dir, &axis);
    PSVECCrossProduct(&referenceAxis, &axis, &cross);
    mag = PSVECMag(&cross);

    for (i = 0; i < g->count; i++) {
        if (i & 1) {
            angle = -angle;
        } else {
            if (mag == 0.0f) {
                PSMTXIdentity(xform);
            } else {
                f32 half;

                angle = (f32)params->pitchMin / 100000.0f * 6.2831855f / 360.0f;
                half = ((f32)params->pitchMax / 100000.0f * 6.2831855f / 360.0f - angle) / 2.0f;
                C_QUATRotAxisRad(&quat, &cross, -(half * (f32)(8 - rand() % 16) / 8.0f + (angle + half)));
                PSMTXQuat(xform, &quat);
            }
            angle = (f32)params->yawSpread / 100000.0f * 6.2831855f / 360.0f * (f32)(8 - rand() % 16) / 8.0f;
        }
        PSMTXRotRad(rot, 'Y', angle);
        PSMTXConcat(rot, xform, rot);
        PSMTXMultVec(rot, &axis, &tmp);

        node->pos.x = pos->x;
        node->pos.y = pos->y;
        node->pos.z = pos->z;
        speed = (f32)params->speed / 100000.0f * (1.0f - 0.01f * burstSpeedVariance + 0.02 * burstSpeedVariance * (rand() % 256) / 256.0);
        node->vel.x = tmp.x * speed;
        node->vel.y = tmp.y;
        node->vel.z = tmp.z * speed;
        node->offset = 0.0f;

        theta = (f32)params->tiltSpread / 100000.0f * 3.1415927f / 180.0f * (f32)(0x80 - rand() % 256) / 128.0f
               + (f32)params->tilt / 100000.0f * 3.1415927f / 180.0f;
        s = sin(theta);
        co = cos(theta);
        scale = (f32)params->scale / 100000.0f;
        node->cornerX = scale * (s - co);
        node->cornerY = scale * (co + s);
        node->scale = 0.01f * (f32)(8 - rand() % 16) + (f32)params->scale / 100000.0f;
        node->initialScaleFactor = (f32)params->initialScaleFactor / 100000.0f;
        node->finalScaleFactor = (f32)params->finalScaleFactor / 100000.0f;
        node->fadeOutFrames = params->life - params->fadeInFrames;
        node->velocityFactor = (f32)params->velocityFactor / 100000.0f * (1.0f - 0.01f * burstSpeedVariance + 0.02 * burstSpeedVariance * (rand() % 256) / 256.0);
        node->color = params->color;
        node->peakAlpha = params->peakAlpha;
        node->offset = (f32)params->offset / 100000.0f;
        node->offsetMode = params->offsetMode;
        node->life = node->remaining = params->life;
        node->_4C = 1;
        node->_4E = 0;
        node->texIndex = params->texIndex;
        node->additive = params->additive;
        node = node->next;
    }
}

void spawnAlignedParticleBurst(Vec* start, Vec* dir, Vec* vel, ParticleBurstParams* params, int id) {
    ParticleGroup* found = findGroupAfter(NULL, id);

    if (found != NULL) {
        ParticleGroup tmp;
        ParticleNode* tail;
        ParticleGroup* added = allocParticleNodes(&tmp, params->count, TRUE);

        if (added != NULL) {
            initAlignedParticleBurst(added, start, dir, vel, params);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = added->nodes;
            found->count += added->count;
        }
    } else {
        found = allocParticleEffect(updateAndDrawBurstParticles, DEMO_VALUE(1, 0x11), 0, params->count, TRUE, id);
        if (found != NULL) {
            found->zWrite = GX_FALSE;
            initAlignedParticleBurst(found, start, dir, vel, params);
        }
    }
}

void initAlignedParticleBurst(ParticleGroup* g, Vec* pos, Vec* dir, Vec* vel, ParticleBurstParams* params) {
    BurstParticle* node;
    Mtx rot;
    Mtx xform;
    Vec side;
    Vec axis;
    Vec cross;
    Vec referenceAxis = {0.0f, -1.0f, 0.0f};
    Quaternion quat;
    f32 mag;
    f32 spin;
    f32 half;
    f32 lo;
    f32 angle;
    f32 scale;
    f32 az;
    f32 sz;
    s32 i;

    g->texture = (u32)params->texture;
    PSVECNormalize(dir, &axis);
    PSVECCrossProduct(&referenceAxis, &axis, &cross);
    mag = PSVECMag(&cross);

    node = (BurstParticle*)g->nodes;
    for (i = 0; i < g->count; i++) {
        if (i & 1) {
            angle = -spin;
        } else {
            if (mag == 0.0f) {
                PSMTXIdentity(xform);
            } else {
                lo = (f32)params->pitchMin / 100000.0f * 6.2831855f / 360.0f;
                half = ((f32)params->pitchMax / 100000.0f * 6.2831855f / 360.0f - lo) / 2.0f;
                C_QUATRotAxisRad(&quat, &cross, -(half * (f32)(8 - rand() % 16) / 8.0f + (lo + half)));
                PSMTXQuat(xform, &quat);
            }
            angle = (f32)params->yawSpread / 100000.0f * 6.2831855f / 360.0f * (f32)(8 - rand() % 16) / 8.0f;
        }
        PSMTXRotRad(rot, 'Y', angle);
        PSMTXConcat(rot, xform, rot);
        PSMTXMultVec(rot, dir, &axis);

        node->pos.x = pos->x;
        node->pos.y = pos->y;
        node->pos.z = pos->z;
        node->vel.x = vel->x * params->speed;
        node->vel.y = vel->y * params->speed;
        node->vel.z = vel->z * params->speed;

        PSVECAdd(pos, &axis, &axis);
        PSMTXMultVec(particleView, pos, &side);
        PSMTXMultVec(particleView, &axis, &axis);
        sz = side.z;
        az = axis.z;
        if (sz != az) {
            if (az != 0.0f) {
                scale = sz / az;
                axis.z = sz;
                axis.x *= scale;
                axis.y *= scale;
            } else {
                scale = az / sz;
                side.z = az;
                side.x *= scale;
                side.y *= scale;
            }
        }
        PSVECSubtract(&side, &axis, &axis);
        if (PSVECMag(&axis)) {
            PSVECNormalize(&axis, &axis);
        } else {
            axis.x = 0.0f;
            axis.y = 1.0f;
            axis.z = 0.0f;
        }
        side.x = -axis.y;
        side.y = axis.x;
        side.z = axis.z;
        PSVECAdd(&axis, &side, &axis);

        spin = (f32)params->tiltSpread / 100000.0f * 6.2831855f / 360.0f * (f32)(8 - rand() % 16) / 8.0f;
        PSMTXRotRad(rot, 'Y', spin);
        PSMTXMultVec(rot, &axis, &axis);
        node->cornerX = axis.x;
        node->cornerY = axis.y;

        node->scale = 0.01f * (f32)(8 - rand() % 16) + (f32)params->scale / 100000.0f;
        node->initialScaleFactor = (f32)params->initialScaleFactor / 100000.0f;
        node->finalScaleFactor = (f32)params->finalScaleFactor / 100000.0f;
        node->fadeOutFrames = params->life - params->fadeInFrames;
        node->velocityFactor = (f32)params->velocityFactor / 100000.0f * (1.0f - 0.01f * alignedBurstSpeedVariance + 0.02 * alignedBurstSpeedVariance * (rand() % 256) / 256.0);
        node->color = params->color;
        node->peakAlpha = params->peakAlpha;
        node->offset = (f32)params->offset / 100000.0f;
        node->offsetMode = params->offsetMode;
        node->life = node->remaining = params->life;
        node->_4C = 1;
        node->_4E = 0;
        node->texIndex = params->texIndex;
        node->additive = params->additive;
        node = node->next;
    }
}

BOOL drawFireball(u8* group) {
    ParticleGroup* emitter = (ParticleGroup*)group;
    FlareNode* node = (FlareNode*)emitter->nodes;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    do {
        setParticleQuadSize(node->sizeX, node->sizeY);
        if (node->subtract != 0) {
            GXSetBlendMode(GX_BM_SUBTRACT, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
        } else {
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
        }
        drawParticleQuad(node, emitter->texture);
        node = node->next;
    } while (node != NULL);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    return TRUE;
}

void spawnFireball(Vec* start, Vec* dir, void* header) {
    ParticleGroup* g;
    FlareNode* node;
    FlareNode* next;
    FireballParams* params = header;
    Vec p;
    f32 first;
    f32 sum;
    f32 span;
    f32 step;
    f32 size;
    s32 i;

    first = (f32)params->length / 100000.0f;
    step = (f32)-params->center * first / (f32)(params->count - 1);
    sum = step + first;
    g = allocParticleEffect(drawFireball, PARTICLE_PRIORITY_DEFAULT, 0, params->count * 2, TRUE, PARTICLE_GROUP_TYPE_FIREBALL);
    if (g != NULL) {
        span = sum - step;
        g->texture = params->texture;
        node = (FlareNode*)g->nodes;
        i = 0;
        do {
            PSVECScale(dir, step + (f32)i * span / (f32)(params->count - 1), &p);
            PSVECAdd(start, &p, &p);
            node->pos.x = p.x;
            node->pos.y = p.y;
            node->pos.z = p.z;
            if (i >= params->count - params->tailCount) {
                size = (f32)params->tailSize / 100000.0f +
                       ((f32)params->size / 100000.0f - (f32)params->tailSize / 100000.0f) * (f32)(params->count - i - 1) / (f32)params->tailCount;
            } else {
                size = (f32)params->size / 100000.0f;
            }
            node->sizeX = node->sizeY = size;
            i++;
            node->color = (params->brightness << 24) | ((params->brightness << 8) | (params->brightness << 16)) | 0xFF;
            node->texIndex = params->texIndex;
            node->uvIndex = 0;
            node->subtract = 1;
            next = node->next;
            next->pos.x = p.x;
            next->pos.y = p.y;
            next->pos.z = p.z;
            next->sizeX = next->sizeY = size;
            next->color = (params->brightness << 24) | ((params->brightness << 8) | (params->brightness << 16)) | 0xFF;
            next->texIndex = params->glowTexIndex[i - 1];
            next->uvIndex = 0;
            next->subtract = 0;
            node = next->next;
        } while (node != NULL);
    }
}

void spawnSkidMark(Vec* pos, s32 id, SkidMarkParams* params) {
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    found = findGroupAfter(NULL, 6);
    if (found != NULL) {
        g = allocParticleNodes(&tmp, 1, TRUE);
        if (g != NULL) {
            initSkidMarkNode(g, pos, id, params);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = g->nodes;
            found->count += 1;
        }
    } else {
        g = allocParticleEffect(updateAndDrawSkidMarks, DEMO_VALUE(0, 0x10), 0, 1, TRUE, 6);
        if (g != NULL) {
            initSkidMarkNode(g, pos, id, params);
        }
    }
}

BOOL extendSkidMark(Vec* src, s32 id) {
    ParticleGroup* effect = findGroupAfter(NULL, 6);
    SkidMarkNode* node;

    if (effect != NULL && g_System.animationsFrozen == 0) {
        node = (SkidMarkNode*)effect->nodes;
        while (node != NULL) {
            if (node->id == id) {
                memcpy(&node->end, src, sizeof(Vec));
                node->remaining += 1;
                return TRUE;
            }
            node = node->next;
        }
    }
    return FALSE;
}

BOOL updateAndDrawSkidMarks(u8* group) {
    Vec dir;
    ParticleGroup* g = (ParticleGroup*)group;
    SkidMarkNode* node = (SkidMarkNode*)g->nodes;
    s32 alive = 0;
    SkidMarkNode* removedHead;
    SkidMarkNode* removedTail;
    SkidMarkNode** link = (SkidMarkNode**)&g->nodes;
    f32 zero;
    f32 mag;
    s32 prim;
    s32 a;

    removedTail = NULL;
    removedHead = NULL;
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
#if VERSION >= VERSION_JP // the demos keep the depth mode of the effect before
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
#endif
    zero = 0.0f;

    do {
        PSVECSubtract(&node->end, &node->start, &dir);
        loadParticleTexture((void*)g->texture, node->texIndex, GX_CLAMP, GX_CLAMP);
        mag = PSVECMag(&dir);
        if (mag != zero) {
            PSVECNormalize(&dir, &dir);
            PSVECScale(&dir, node->width / 2.0f, &dir);
            prim = GX_TRIANGLESTRIP;
        } else {
            dir.x = zero;
            dir.y = zero;
            dir.z = -(node->width) / 2.0f;
            prim = GX_QUADS;
        }
        a = node->peakAlpha * node->remaining / node->life;
        if (a > node->peakAlpha) {
            a = node->peakAlpha;
        }
        node->color[RGBA_CHANNEL(3)] = a;

        GXBegin(prim, GX_VTXFMT0, 8);
        GXPosition3f32(node->end.x + dir.x - dir.z, node->end.y, dir.x + (node->end.z + dir.z));
        GXColor1u32(node->rgba);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition3f32(dir.z + (node->end.x + dir.x), node->end.y, node->end.z + dir.z - dir.x);
        GXColor1u32(node->rgba);
        GXTexCoord2f32(1.0f, 0.0f);
        GXPosition3f32(node->end.x - dir.z, node->end.y, node->end.z + dir.x);
        GXColor1u32(node->rgba);
        GXTexCoord2f32(0.0f, 0.25f);
        GXPosition3f32(node->end.x + dir.z, node->end.y, node->end.z - dir.x);
        GXColor1u32(node->rgba);
        GXTexCoord2f32(1.0f, 0.25f);
        GXPosition3f32(node->start.x - dir.z, node->start.y, node->start.z + dir.x);
        GXColor1u32(node->rgba);
        GXTexCoord2f32(0.0f, 0.75f);
        GXPosition3f32(node->start.x + dir.z, node->start.y, node->start.z - dir.x);
        GXColor1u32(node->rgba);
        GXTexCoord2f32(1.0f, 0.75f);
        GXPosition3f32(node->start.x - dir.x - dir.z, node->start.y, dir.x + (node->start.z - dir.z));
        GXColor1u32(node->rgba);
        GXTexCoord2f32(0.0f, 1.0f);
        GXPosition3f32(dir.z + (node->start.x - dir.x), node->start.y, node->start.z - dir.z - dir.x);
        GXColor1u32(node->rgba);
        GXTexCoord2f32(1.0f, 1.0f);

        node->remaining -= (g_System.animationsFrozen == 0);
        if (node->remaining == 0) {
            *link = node->next;
            if (removedTail != NULL) {
                removedTail->next = node;
            } else {
                removedHead = node;
            }
            removedTail = node;
            node->next = NULL;
            g->count--;
        } else {
            link = &node->next;
            alive++;
        }
        node = *link;
    } while (node != NULL);

    if (removedHead != NULL) {
        freeParticleList(removedHead);
    }
    return alive == 0;
}

BOOL updateAndDrawFlares(u8* arg) {
    ParticleGroup* group = (ParticleGroup*)arg;
    FlareNode* node = (FlareNode*)group->nodes;
    s32 alive = 0;

    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    do {
        node->life -= (node->life > 0) & (g_System.animationsFrozen == 0);
        if (node->life > node->halfLife) {
            node->rgba[RGBA_CHANNEL(3)] = node->peakAlpha * (node->initialLife - node->life) / node->halfLife;
        } else {
            node->rgba[RGBA_CHANNEL(3)] = node->peakAlpha * node->life / node->halfLife;
        }
        node->sizeX = node->sizeY =
            node->size + ((node->endSize - node->size) * (f32)(node->initialLife - node->life)) / (f32)node->initialLife;
        setParticleQuadSize(node->sizeX, node->sizeY);
        drawParticleQuad(node, group->texture);
        alive += node->life > 0;
        node = node->next;
    } while (node != NULL);
    return alive == 0;
}

BOOL updateAndDrawFadingFlares(u8* arg) {
    ParticleGroup* group = (ParticleGroup*)arg;
    FlareNode* node = (FlareNode*)group->nodes;
    s32 alive = 0;

    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    do {
        if (g_System.animationsFrozen == 0) {
            node->life -= (node->life > 0) & (g_System.animationsFrozen == 0);
            node->rgba[RGBA_CHANNEL(3)] -= node->peakAlpha / node->initialLife;
            node->sizeX = node->sizeY =
                (node->endSize - node->size) * ((f32)(node->initialLife - node->life) / (f32)node->initialLife) + node->size;
        }
        setParticleQuadSize(node->sizeX, node->sizeY);
        drawParticleQuad(node, group->texture);
        alive += node->life > 0;
        node = node->next;
    } while (node != NULL);
    return alive == 0;
}

void spawnPeachStarEffect(Vec* start, Vec* end, DriftParams* params) {
    f32 speed;
    f32 sizeMin;
    f32 sizeRange;
    f32 minElevation;
    f32 maxElevation;
    f32 minAzimuth;
    f32 maxAzimuth;
    f32 angleBase;
    f32 angleRange;
    Vec d;
    DriftEmitter* e;
    DriftParticle* p;
    s32 a;
    f32 size;
    f32 w;
    f32 h;
    s32 i;
    s32 sign = 1;

    minElevation = params->elevation[0] / 100000.0f;
    maxElevation = params->elevation[1] / 100000.0f;
    minAzimuth = params->azimuth[0] / 100000.0f;
    maxAzimuth = params->azimuth[1] / 100000.0f;
    sizeMin = params->size[0] / 100000.0f;
    sizeRange = params->size[1] / 100000.0f - sizeMin;
    angleBase = 45.0f + params->angle[0] / 100000.0f;
    angleRange = (params->angle[1] - params->angle[0]) / 100000.0f;
    PSVECSubtract(end, start, &d);
    speed = params->speed / 100000.0f;
    e = allocParticleEffect(updateAndDrawPeachStarEffect, DEMO_VALUE(1, PARTICLE_PRIORITY_DEFAULT), 0, params->count, TRUE, PARTICLE_GROUP_TYPE_PEACH_STAR);
    if (e != NULL) {
        e->texture = params->texture;
        e->fadeAge = params->fadeAge;
        memcpy(&e->target, end, sizeof(Vec));
        memcpy(&e->previousTarget, end, sizeof(Vec));
        p = e->particles;
        do {
            p->delay = rand() % params->delay;
            p->remaining = params->frameCount - p->delay - rand() % params->lifeVar;
            p->pos.x = start->x;
            p->pos.y = start->y;
            p->pos.z = start->z;
            p->vel.x = d.x / (f32)(p->remaining - 1);
            p->vel.y = d.y / (f32)(p->remaining - 1);
            p->vel.z = d.z / (f32)(p->remaining - 1);
            randomDirectionInRange(NULL, &p->force, minElevation, maxElevation, minAzimuth, maxAzimuth);
            PSVECScale(&p->force, speed * (0.5f * (rand() % 256) + 0.75f), &p->force);
            p->force.x *= sign;
            sign = -sign;
            PSVECScale(&p->force, 0.5f * -p->remaining, &p->accel);
            PSVECAdd(&p->vel, &p->accel, &p->vel);
            p->mass = 1.0f;
            if (angleRange) {
                a = 2048.0f * (angleBase + angleRange * rand() / 32767.0f) / 360.0f + 0.5f;
                size = 1.4142135f * ((sizeMin + sizeRange * rand() / 32767.0f) / 2.0f);
                i = a;
                if (i < 0) {
                    i = -i;
                }
                i &= (PARTICLE_ANGLE_TURN - 1);
                if (i >= PARTICLE_ANGLE_HALF_TURN + 1) {
                    i = PARTICLE_ANGLE_TURN - i;
                }
                w = size * particleCosine[i];
                h = size * particleSin(a);
                p->w = w;
                p->h = h;
                p->texCoords = (rand() & 1) ? 0x1B : 0xE4;
            } else {
                p->h = p->w = (sizeMin + sizeRange * rand() / 32767.0f) / 2.0f;
                p->texCoords = 0xB1;
            }
            p->rgba = 0xFFFFFFFF;
            p->drgba = 0;
            p->tex = params->tex;
            p = p->next;
        } while (p != NULL);
    }
}

void setPeachStarEffectTarget(Vec* target) {
    DriftEmitter* effect = (DriftEmitter*)findGroupAfter(NULL, PARTICLE_GROUP_TYPE_PEACH_STAR);

    if (effect != NULL) {
        memcpy(&effect->previousTarget, &effect->target, sizeof(Vec));
        memcpy(&effect->target, target, sizeof(Vec));
    }
}

BOOL updateAndDrawPeachStarEffect(u8* group) {
    Vec eye;
    Mtx ident;
    ParticleUV* uvs = particleQuadUVs;
    ParticleUV* uv;
    SystemState* paused;
    DriftEmitter* emitter = (DriftEmitter*)group;
    DriftParticle* node;
    s32 alive = 0;

    node = emitter->particles;
    loadParticleTexture((void*)emitter->texture, node->tex, GX_CLAMP, GX_CLAMP);

    PSMTXIdentity(ident);
    GXLoadPosMtxImm(ident, GX_PNMTX0);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    paused = &g_System;
    do {
        if (node->remaining == 0) {
            continue;
        }
        alive++;
        if (node->delay != 0) {
            node->delay -= (paused->animationsFrozen == 0);
            continue;
        }
        PSMTXMultVec(particleView, &node->pos, &eye);
        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        GXPosition3f32(eye.x - node->w, eye.y - node->h, eye.z);
        GXColor1u32(node->rgba);
        uv = &uvs[node->texCoords & 3];
        GXTexCoord2f32(uv->u, uv->v);
        GXPosition3f32(eye.x + node->h, eye.y - node->w, eye.z);
        GXColor1u32(node->rgba);
        uv = &uvs[(node->texCoords >> 2) & 3];
        GXTexCoord2f32(uv->u, uv->v);
        GXPosition3f32(eye.x + node->w, eye.y + node->h, eye.z);
        GXColor1u32(node->rgba);
        uv = &uvs[(node->texCoords >> 4) & 3];
        GXTexCoord2f32(uv->u, uv->v);
        GXPosition3f32(eye.x - node->h, eye.y + node->w, eye.z);
        GXColor1u32(node->rgba);
        uv = &uvs[(node->texCoords >> 6) & 3];
        GXTexCoord2f32(uv->u, uv->v);
        if (paused->animationsFrozen != 0) {
            continue;
        }
        node->remaining -= 1;
        stepDrift(node);
        if (node->remaining <= emitter->fadeAge && (u8)node->dcolor[RGBA_CHANNEL(3)] == 0) {
            node->dcolor[RGBA_CHANNEL(3)] = -0x100 / node->remaining;
        }
    } while ((node = node->next) != NULL);

    GXLoadPosMtxImm(particleView, GX_PNMTX0);
    return alive == 0;
}

void spawnDaisyStarEffect(Vec* from, Vec* to, DaisyStarParams* params) {
    ParticleGroup* g;
    DaisyStarEmitter* gb;
    DaisyStarNode* node;
    Vec unit;
    s32 lo;
    s32 range;
    s32 lifeLo;
    s32 lifeRange;
    s32 delayLo;
    s32 delayRange;
    s32 angle;
    s32 v;
    f32 scaleLo;
    f32 scaleRange;
    f32 minElevation;
    f32 maxElevation;
    f32 minAzimuth;
    f32 maxAzimuth;
    f32 velLo;
    f32 velRange;
    f32 spinLo;
    f32 spinRange;
    f32 radLo;
    f32 radRange;
    f32 cLo;
    f32 cRange;
    f32 aLo;
    f32 aRange;
    f32 bLo;
    f32 bRange;
    f32 dLo;
    f32 dRange;
    f32 posLo;
    f32 posRange;
    f32 val;
    f32 width;
    f32 radius;
    f32 sn;
    s32 sign = 1;

    g = allocParticleEffect(updateAndDrawDaisyStarEffect, DEMO_VALUE(1, PARTICLE_PRIORITY_DEFAULT), 0, params->count, TRUE, PARTICLE_GROUP_TYPE_DAISY_STAR);
    if (g != NULL) {
        gb = (DaisyStarEmitter*)g;
        lo = (s32)((f32)params->frames * ((f32)params->travelTime[0] / 100000.0f));
        range = (s32)((f32)params->frames * ((f32)params->travelTime[1] / 100000.0f) - (f32)lo);
        scaleLo = (f32)params->spreadTime[0] / 100000.0f;
        scaleRange = (f32)(params->spreadTime[1] - params->spreadTime[0]) / 100000.0f;
        lifeLo = params->scatterFrames[0];
        lifeRange = params->scatterFrames[1] - lifeLo;
        delayLo = params->fadeFrames[0];
        delayRange = params->fadeFrames[1] - delayLo;
        minElevation = (f32)params->elevation[0] / 100000.0f;
        maxElevation = (f32)params->elevation[1] / 100000.0f;
        minAzimuth = (f32)params->azimuth[0] / 100000.0f;
        maxAzimuth = (f32)params->azimuth[1] / 100000.0f;
        spinLo = (f32)params->tilt[0] / 100000.0f;
        spinRange = (f32)(params->tilt[1] - params->tilt[0]) / 100000.0f;
        velLo = (f32)params->radius[0] / 100000.0f;
        velRange = (f32)(params->radius[1] - params->radius[0]) / 100000.0f;
        aLo = (f32)params->travelRadius[0] / 100000.0f;
        aRange = (f32)(params->travelRadius[1] - params->travelRadius[0]) / 100000.0f;
        bLo = (f32)params->scatterRadius[0] / 100000.0f;
        bRange = (f32)(params->scatterRadius[1] - params->scatterRadius[0]) / 100000.0f;
        radLo = (f32)params->size[0] / 100000.0f;
        radRange = (f32)(params->size[1] - params->size[0]) / 100000.0f;
        cLo = (f32)params->swirlSpeed[0] / 100000.0f;
        cRange = (f32)(params->swirlSpeed[1] - params->swirlSpeed[0]) / 100000.0f;
        dLo = (f32)params->spreadDistance[0] / 100000.0f;
        dRange = (f32)(params->spreadDistance[1] - params->spreadDistance[0]) / 100000.0f;
        posLo = (f32)params->targetOffset[0] / 100000.0f;
        posRange = (f32)(params->targetOffset[1] - params->targetOffset[0]) / 100000.0f;
        g->texture = params->texture;
        gb->texIndex = params->texIndex;
        gb->framesLeft = params->frames;
        gb->start.x = from->x;
        gb->start.y = from->y;
        gb->start.z = from->z;
        gb->target.x = to->x;
        gb->target.y = to->y;
        gb->target.z = to->z;
        PSVECSubtract(to, from, &gb->path);
        node = (DaisyStarNode*)g->nodes;
        do {
            node->delay = params->maxDelay * rand() / 0x7FFF;
            angle = lo + range * rand() / 0x7FFF;
            v = (s32)((f32)angle * (scaleLo + scaleRange * (f32)rand() / 32767.0f));
            node->spreadLeft = node->spreadFrames = v;
            node->closeInLeft = node->closeInFrames = angle - node->spreadFrames;
            node->scatterLeft = node->scatterFrames = lifeLo + lifeRange * rand() / 0x7FFF;
            node->radius.x = velLo + velRange * (f32)rand() / 32767.0f;
            node->radius.y = 0.0f;
            node->radius.z = 0.0f;
            randomDirectionInRange(&node->radius, &node->radius, minElevation, maxElevation, minAzimuth, maxAzimuth);
            node->radius.x = node->radius.x * (f32)sign;
            sign *= -1;
            PSVECNormalize(&node->radius, &unit);
            PSVECScale(&unit, posLo + posRange * (f32)rand() / 32767.0f, &node->targetOffset);
            node->travelRadius = aLo + aRange * (f32)rand() / 32767.0f;
            node->scatterRadius = (bLo + bRange * (f32)rand() / 32767.0f) - node->travelRadius;
            node->spreadDistance = dLo + dRange * (f32)rand() / 32767.0f;
            node->swirlSpeed = cLo + cRange * (f32)rand() / 32767.0f;
            val = spinLo + spinRange * (f32)rand() / 32767.0f;
            angle = (s32)(0.5f + 2048.0f * val / 360.0f);
            radius = 1.4142135f * ((radLo + radRange * (f32)rand() / 32767.0f) / 2.0f);
            width = radius * particleSin(angle - 0x600);
            sn = particleSin(angle);
            node->cornerX = width;
            node->cornerY = radius * sn;
            node->rgba = -1;
            node->texCorners = (rand() & 1) ? 0x123 : 0x321;
            node->fadeFrames = delayLo + delayRange * rand() / 0x7FFF;
        } while ((node = node->next) != NULL);
    }
}

void setDaisyStarEffectTarget(Vec* target) {
    DaisyStarEmitter* effect = (DaisyStarEmitter*)findGroupAfter(NULL, PARTICLE_GROUP_TYPE_DAISY_STAR);

    if (effect != NULL && effect->framesLeft != 0) {
        effect->target.x = target->x;
        effect->target.y = target->y;
        effect->target.z = target->z;
        PSVECSubtract(&effect->target, &effect->start, &effect->path);
    }
}

BOOL updateAndDrawDaisyStarEffect(u8* group) {
    Mtx ident;
    Mtx rot;
    DaisyStarEmitter* emitter = (DaisyStarEmitter*)group;
    DaisyStarNode* node;
    SystemState* paused;
    ParticleUV* uvs = particleQuadUVs;
    ParticleUV* uv;
    Vec v2;
    Vec delta;
    Vec v1;
    s32 alive = 0;
    s32 rem;
    u32 elapsed;
    s32 total;
    u16 middleDuration;
    u16 finalDuration;
    s32 angle;
    f32 s;
    f32 e;

    node = emitter->nodes;
    loadParticleTexture((void*)emitter->texture, emitter->texIndex, GX_CLAMP, GX_CLAMP);

    PSMTXIdentity(ident);
    GXLoadPosMtxImm(ident, GX_PNMTX0);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    paused = &g_System;
    if (paused->animationsFrozen == 0 && emitter->framesLeft != 0) {
        emitter->framesLeft -= 1;
    }

    do {
        if (node->scatterLeft == 0) {
            continue;
        }
        middleDuration = node->closeInFrames;
        finalDuration = node->scatterFrames;
        alive++;
        rem = node->spreadLeft + node->closeInLeft + node->scatterLeft;
        total = node->spreadFrames + middleDuration + finalDuration;
        elapsed = total - rem;
        if (node->delay != 0) {
            node->delay -= (paused->animationsFrozen == 0);
            continue;
        }
        if (node->spreadLeft != 0) {
            s = 1.0f - easeCos((f32)node->spreadLeft / (f32)node->spreadFrames);
            PSVECAdd(&emitter->path, &node->targetOffset, &v1);
            PSVECScale(&v1, node->spreadDistance * s, &v2);
            PSVECScale(&node->radius, node->travelRadius * s, &delta);
            node->spreadLeft -= (paused->animationsFrozen == 0);
        } else if (node->closeInLeft != 0) {
            e = easeCos((f32)node->closeInLeft / (f32)middleDuration);
            PSVECAdd(&emitter->path, &node->targetOffset, &v1);
            PSVECScale(&v1, 1.0 - e + node->spreadDistance * e, &v2);
            PSVECScale(&node->radius, node->travelRadius * e, &delta);
            node->closeInLeft -= (paused->animationsFrozen == 0);
        } else {
            e = easeCos((f32)node->scatterLeft / (f32)finalDuration);
            PSVECAdd(&emitter->path, &node->targetOffset, &v1);
            memcpy(&v2, &v1, sizeof(Vec));
            PSVECScale(&node->radius, node->scatterRadius * (1.0f - e), &delta);
            node->scatterLeft -= (paused->animationsFrozen == 0);
        }

        if ((u16)(total - elapsed) < node->fadeFrames) {
            node->color[RGBA_CHANNEL(3)] = (u16)(total - elapsed) * 0xFF / node->fadeFrames;
        }
        angle = (s32)(node->swirlSpeed * (f32)elapsed) & 0xFFFF;
        if (angle != 0) {
            PSMTXRotAxisRad(rot, &v1, 0.017453292f * (f32)(u16)angle);
            PSMTXMultVec(rot, &delta, &delta);
        }
        PSVECAdd(&emitter->start, &v2, &v2);
        PSVECAdd(&v2, &delta, &v2);
        PSMTXMultVec(particleView, &v2, &v2);

        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        GXPosition3f32(v2.x - node->cornerX, v2.y - node->cornerY, v2.z);
        GXColor1u32(node->rgba);
        uv = &uvs[(node->texCorners & 0xF)];
        GXTexCoord2f32(uv->u, uv->v);
        GXPosition3f32(v2.x + node->cornerY, v2.y - node->cornerX, v2.z);
        GXColor1u32(node->rgba);
        uv = &uvs[((node->texCorners >> 4) & 0xF)];
        GXTexCoord2f32(uv->u, uv->v);
        GXPosition3f32(v2.x + node->cornerX, v2.y + node->cornerY, v2.z);
        GXColor1u32(node->rgba);
        uv = &uvs[((node->texCorners >> 8) & 0xF)];
        GXTexCoord2f32(uv->u, uv->v);
        GXPosition3f32(v2.x - node->cornerY, v2.y + node->cornerX, v2.z);
        GXColor1u32(node->rgba);
        uv = &uvs[((node->texCorners >> 12) & 0xF)];
        GXTexCoord2f32(uv->u, uv->v);
    } while ((node = node->next) != NULL);

    GXLoadPosMtxImm(particleView, GX_PNMTX0);
    return alive == 0;
}

void spawnBallTrailParticles(Vec* pos, Vec* dir, u8* cfg) {
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    found = findGroupAfter(NULL, PARTICLE_GROUP_TYPE_BURST);
    if (found != NULL) {
        g = allocParticleNodes(&tmp, ((BallTrailParams*)cfg)->count, TRUE);
        if (g != NULL) {
            initBallTrailParticles(g, pos, dir, (BallTrailParams*)cfg);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = g->nodes;
            found->count += g->count;
        }
    } else {
        g = allocParticleEffect(updateAndDrawBurstParticles, DEMO_VALUE(1, 0x11), 0, ((BallTrailParams*)cfg)->count, TRUE, PARTICLE_GROUP_TYPE_BURST);
        if (g != NULL) {
            g->zWrite = GX_FALSE;
            initBallTrailParticles(g, pos, dir, (BallTrailParams*)cfg);
        }
    }
}

void initBallTrailParticles(ParticleGroup* g, Vec* pos, Vec* dir, BallTrailParams* params) {
    BurstParticle* node = (BurstParticle*)g->nodes;
    Mtx rot;
    Vec vs[2] = {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    f32 angle;
    f32 base;
    f32 range;
    f32 theta;
    f32 spin;
    f32 half;
    f32 s;
    f32 co;

    g->texture = params->texture;
    base = (f32)params->spreadSpeed[0] / 100000.0f;
    range = (f32)(params->spreadSpeed[1] - params->spreadSpeed[0]) / 100000.0f;
    PSVECNormalize(dir, &vs[1]);
    spin = (f32)acos(PSVECDotProduct(&vs[0], &vs[1]));
    PSVECCrossProduct(&vs[0], &vs[1], &vs[1]);
    PSMTXRotAxisRad(rot, &vs[1], spin);
    angle = 360.0f * (f32)rand() / (f32)params->count / 32767.0f;
    half = (f32)params->scale / 100000.0f;
    do {
        if (params->count == 1) {
            memcpy(&node->pos, pos, sizeof(Vec));
            memcpy(&node->vel, dir, sizeof(Vec));
            PSVECScale(&node->vel, (f32)params->speed / 100000.0f * (0.95f + 0.1f * (f32)rand() / 32767.0f),
                       &node->vel);
        } else {
            vs[1].x = 0.0f;
            vs[1].y = (f32)cos(angle);
            vs[1].z = (f32)sin(angle);
            angle += 360.0f / (f32)params->count;
            PSMTXMultVec(rot, &vs[1], &vs[1]);
            PSVECScale(&vs[1], (f32)params->ringRadius / 100000.0f, &vs[1]);
            PSVECAdd(pos, &vs[1], &node->pos);
            PSVECScale(&vs[1], base + range * (f32)rand() / 32767.0f, &node->vel);
            PSVECScale(dir, (f32)params->speed / 100000.0f * (0.95f + 0.1f * (f32)rand() / 32767.0f), &vs[1]);
            PSVECAdd(&node->vel, &vs[1], &node->vel);
        }
        theta = 3.1415927f * ((f32)params->tiltSpread / 100000.0f) / 180.0f * (f32)(0x3FFF - rand()) / 32767.0f;
        s = sin(theta);
        co = cos(theta);
        node->cornerX = half * (s - co);
        node->cornerY = half * (co + s);
        node->scale = 0.01f * (f32)(8 - rand() % 16) + (f32)params->scale / 100000.0f;
        node->initialScaleFactor = (f32)params->initialScaleFactor / 100000.0f;
        node->finalScaleFactor = (f32)params->finalScaleFactor / 100000.0f;
        node->fadeOutFrames = params->life - params->fadeInFrames;
        node->velocityFactor = (f32)params->velocityFactor / 100000.0f * (1.0f - 0.01f * ballTrailSpeedVariance + 0.02 * ballTrailSpeedVariance * (rand() % 256) / 256.0);
        node->color = params->color;
        node->peakAlpha = params->peakAlpha;
        node->offset = 0.0f;
        node->offsetMode = 0;
        node->life = node->remaining = params->life;
        node->_4C = 1;
        node->_4E = 0;
        node->texIndex = params->texIndex;
        node->additive = 0;
    } while ((node = node->next) != NULL);
}

void spawnWaterSplash(Vec* pos, WaterSplashParams* params, u8 withSpray) {
    ParticleGroup listA;
    ParticleGroup listB;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleGroup* second;
    WaterSplashEmitter* splash;
    ParticleNode* tail;

    if (g_d_GameSettings.matchUnloaded != 0) {
        return;
    }
    found = findGroupAfter(NULL, PARTICLE_GROUP_TYPE_WATER_SPLASH);
    if (found != NULL) {
        g = allocParticleNodes(&listA, params->rippleCount, TRUE);
        if (g != NULL) {
            splash = (WaterSplashEmitter*)g;
            if (withSpray && params->sprayCount != 0) {
                second = allocParticleNodes(&listB, params->sprayCount, TRUE);
                if (second == NULL) {
                    splash->spray = NULL;
                    splash->sprayCount = 0;
                } else {
                    splash->spray = (SprayNode*)second->nodes;
                    splash->sprayCount = second->count;
                }
            } else {
                splash->spray = NULL;
                splash->sprayCount = 0;
            }
            initWaterSplash(splash, params, pos);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = (ParticleNode*)splash->ripples;
            found->count += params->rippleCount;
            if (((WaterSplashEmitter*)found)->spray != NULL) {
                tail = (ParticleNode*)((WaterSplashEmitter*)found)->spray;
                while (tail->next != NULL) {
                    tail = tail->next;
                }
                tail->next = (ParticleNode*)splash->spray;
            } else {
                ((WaterSplashEmitter*)found)->spray = splash->spray;
            }
            ((WaterSplashEmitter*)found)->sprayCount += splash->sprayCount;
        }
    } else {
        g = allocParticleEffect(updateAndDrawWaterSplash, PARTICLE_PRIORITY_DEFAULT, 0, params->rippleCount, TRUE, PARTICLE_GROUP_TYPE_WATER_SPLASH);
        if (g != NULL) {
            splash = (WaterSplashEmitter*)g;
            g->texture = (u32)params->texture;
            if (withSpray) {
                second = allocParticleNodes(&listA, params->sprayCount, TRUE);
                if (second == NULL) {
                    return;
                }
                splash->spray = (SprayNode*)second->nodes;
                splash->sprayCount = params->sprayCount;
            } else {
                splash->spray = NULL;
                splash->sprayCount = 0;
            }
            initWaterSplash((WaterSplashEmitter*)g, params, pos);
        }
    }
}

void initWaterSplash(WaterSplashEmitter* splash, WaterSplashParams* params, Vec* pos) {
    WaterRippleNode* node;
    SprayNode* spray;
    s32 i;
    f32 w;
    f64 base1;

    i = 0;
    node = splash->ripples;
    base1 = -0.1;
    do {
        node->texCoord = 0;
        node->remaining = (s16)params->rippleLife;
        node->tex = (u8)params->rippleTexIndex;
        w = params->rippleSize[0];
        node->h = w;
        node->w = w;
        node->color[RGBA_CHANNEL(2)] = 0xFF;
        node->color[RGBA_CHANNEL(1)] = 0xFF;
        node->color[RGBA_CHANNEL(0)] = 0xFF;
        node->color[RGBA_CHANNEL(3)] = (u8)params->rippleAlpha[0];
        node->kind = 2;
        node->pos.x = pos->x;
        node->pos.y = base1 + -pos->y;
        node->pos.z = pos->z;
        node->switchAge = (s16)params->rippleSwitchAge;
        node->life = (s16)params->rippleLife;
        node->growA = (params->rippleSize[1] - params->rippleSize[0]) / (f32)node->switchAge;
        node->fadeA = (s16)((params->rippleAlpha[1] - params->rippleAlpha[0]) / node->switchAge);
        node->growB = (params->rippleSize[2] - params->rippleSize[1]) / (f32)(node->life - node->switchAge);
        node->fadeB = (s16)((params->rippleAlpha[2] - params->rippleAlpha[1]) / (node->life - node->switchAge));
        node->delay = 0;
    } while ((node = node->next) != NULL);

    {
    f32 radiansPerDegree = particleRadiansPerDegree();
    f64 base = -0.1;
    f32 k = 0.5f;

    spray = splash->spray;
    while (spray != NULL) {
        spray->texCoord = 0;
        spray->remaining = (s16)params->sprayLife;
        spray->tex = (u8)params->sprayTexIndex;
        spray->w = params->sprayWidth[0];
        spray->h = params->sprayHeight[0];
        spray->color[RGBA_CHANNEL(2)] = 0xFF;
        spray->color[RGBA_CHANNEL(1)] = 0xFF;
        spray->color[RGBA_CHANNEL(0)] = 0xFF;
        spray->color[RGBA_CHANNEL(3)] = (u8)params->sprayAlpha[0];
        spray->_4C = 1;
        spray->pos.x = params->sprayRadius * (f32)cos((radiansPerDegree * params->sprayStartAngle + (f32)i * (radiansPerDegree * (params->sprayArc / (f32)params->sprayCount)))) + pos->x;
        spray->pos.y = base + (-pos->y - spray->h * k);
        spray->pos.z = params->sprayRadius * (f32)sin((radiansPerDegree * params->sprayStartAngle + (f32)i * (radiansPerDegree * (params->sprayArc / (f32)params->sprayCount)))) + pos->z;
        spray->switchAge = (s16)params->spraySwitchAge;
        spray->life = (s16)params->sprayLife;
        spray->growHA = (params->sprayHeight[1] - params->sprayHeight[0]) / (f32)spray->switchAge;
        spray->growWA = (params->sprayWidth[1] - params->sprayWidth[0]) / (f32)spray->switchAge;
        spray->fadeA = (s16)((params->sprayAlpha[1] - params->sprayAlpha[0]) / spray->switchAge);
        spray->growHB = (params->sprayHeight[2] - params->sprayHeight[1]) / (f32)(spray->life - spray->switchAge);
        spray->growWB = (params->sprayWidth[2] - params->sprayWidth[1]) / (f32)(spray->life - spray->switchAge);
        spray->fadeB = (s16)((params->sprayAlpha[2] - params->sprayAlpha[1]) / (spray->life - spray->switchAge));
        spray->delay = i * 2;
        i++;
        spray = spray->next;
    }
    }
}

static f32 particleRadiansPerDegree(void) {
    return 0.017453292f;
}

BOOL updateAndDrawWaterSplash(u8* group) {
    u32 count;
    s32 alive = 0;
    WaterSplashEmitter* splash = (WaterSplashEmitter*)group;
    ParticleNode* node;
    ParticleNode** link;
    ParticleNode* removedTail;
    ParticleNode* removedHead;

    count = ((ParticleGroup*)group)->count;
    if (count != 0) {
        node = sortParticleList(splash->ripples, ((ParticleGroup*)group)->count);
        splash->ripples = (WaterRippleNode*)node;
        removedHead = removedTail = NULL;
        link = (ParticleNode**)&splash->ripples;
        do {
            if (node->life != 0) {
                if (node->delay <= 0) {
                    if (updateAndDrawWaterRipple(group, (u8*)node)) {
                        *link = node->next;
                        if (removedTail != NULL) {
                            removedTail->next = node;
                        } else {
                            removedHead = node;
                        }
                        removedTail = node;
                        node->next = NULL;
                        ((ParticleGroup*)group)->count -= 1;
                    } else {
                        link = &node->next;
                        alive++;
                    }
                } else {
                    node->delay -= 1;
                    link = &node->next;
                    alive++;
                }
            }
        } while ((node = *link) != NULL);

        if (removedHead != NULL) {
            node = removedHead;
            do {
                node->kind = 0;
                node->delay = 0;
                node = node->next;
            } while (node != NULL);
            freeParticleList(removedHead);
        }
    }

    count = splash->sprayCount;
    if (count != 0) {
        node = sortParticleList(splash->spray, splash->sprayCount);
        splash->spray = (SprayNode*)node;
        link = (ParticleNode**)&splash->spray;
        removedHead = removedTail = NULL;
        do {
            if (node->life != 0) {
                if (node->delay <= 0) {
                    if (updateAndDrawSplashSpray(group, (u8*)node)) {
                        *link = node->next;
                        if (removedTail != NULL) {
                            removedTail->next = node;
                        } else {
                            removedHead = node;
                        }
                        removedTail = node;
                        node->next = NULL;
                        splash->sprayCount -= 1;
                    } else {
                        link = &node->next;
                        alive++;
                    }
                } else {
                    node->delay -= 1;
                    link = &node->next;
                    alive++;
                }
            }
        } while ((node = *link) != NULL);

        if (removedHead != NULL) {
            node = removedHead;
            do {
                node->kind = 0;
                node->delay = 0;
                node = node->next;
            } while (node != NULL);
            freeParticleList(removedHead);
        }
    }
    return alive == 0;
}

u8 updateAndDrawWaterRipple(u8* group, u8* item) {
    Vec corners[4];
    WaterRippleNode* p = (WaterRippleNode*)item;
    s32 alpha;
    s32 k;

    corners[0].x = -p->w / 2;
    corners[0].z = p->h / 2;
    corners[1].x = p->w / 2;
    corners[1].z = p->h / 2;
    corners[2].x = p->w / 2;
    corners[2].z = -p->h / 2;
    corners[3].x = -p->w / 2;
    corners[3].z = -p->h / 2;
    corners[3].y = 0.0f;
    corners[2].y = 0.0f;
    corners[1].y = 0.0f;
    corners[0].y = 0.0f;

    loadParticleTexture((void*)((ParticleGroup*)group)->texture, p->tex, GX_CLAMP, GX_CLAMP);

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (k = 0; k < 4; k++) {
        u16* uv;

        GXPosition3f32(p->pos.x + corners[k].x, p->pos.y + corners[k].y, p->pos.z + corners[k].z);
        GXColor1u32(p->rgba);
        uv = &particleQuadTexCoords[(p->texCoord + k) * 2];
        GXTexCoord2f32((f32)uv[0], (f32)uv[1]);
    }

    alpha = p->color[RGBA_CHANNEL(3)];
    if (p->life - p->remaining < p->switchAge) {
        p->w += p->growA;
        p->h = p->w;
        alpha += p->fadeA;
    } else {
        p->w += p->growB;
        p->h = p->w;
        alpha += p->fadeB;
    }
    if (alpha < 0) {
        alpha = 0;
    }
    if (alpha > 0xFF) {
        alpha = 0xFF;
    }
    p->color[RGBA_CHANNEL(3)] = (u8)alpha;
    p->remaining -= 1;
    return p->remaining == 0;
}

u8 updateAndDrawSplashSpray(u8* group, u8* item) {
    ParticleGroup* emitter = (ParticleGroup*)group;
    SprayNode* p = (SprayNode*)item;
    s32 alpha;

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
    setParticleQuadSize(p->w, p->h);
    drawParticleQuad(p, emitter->texture);
    alpha = p->color[RGBA_CHANNEL(3)];
    if (p->life - p->remaining < p->switchAge) {
        p->w += p->growWA;
        p->h += p->growHA;
        alpha += p->fadeA;
        p->pos.y -= p->growHA / 2;
    } else {
        p->w += p->growWB;
        p->h += p->growHB;
        alpha += p->fadeB;
        p->pos.y -= p->growHB / 2;
    }
    if (alpha < 0) {
        alpha = 0;
    }
    if (alpha > 255) {
        alpha = 255;
    }
    p->color[RGBA_CHANNEL(3)] = alpha;
    p->remaining--;
    return p->remaining == 0;
}

void spawnRadialParticles(Vec* pos, RadialParticleParams* params) {
    f32 step;
    f32 elevation;
    ParticleGroup* g;
    RadialNode* node;
    s32 left;
    s32 life;
    s32 lifeRange;
    f32 speedLo;
    f32 speedRange;
    f32 boostLo;
    f32 boostRange;
    f32 aLo;
    f32 aRange;
    f32 cLo;
    f32 cRange;
    f32 bLo;
    f32 bRange;
    f32 dLo;
    f32 dRange;
    f32 azimuth;

    g = allocParticleEffect(updateAndDrawRadialParticles, PARTICLE_PRIORITY_DEFAULT, 0, params->count, TRUE, PARTICLE_GROUP_TYPE_RADIAL);
    if (g != NULL) {
        g->texture = (u32)params->texture;
        memcpy(&((RadialEmitter*)g)->center, pos, sizeof(Vec));
        speedLo = (f32)params->speed[0] / 100000.0f;
        speedRange = (f32)params->speed[1] / 100000.0f - speedLo;
        boostLo = (f32)params->accel[0] / 100000.0f;
        boostRange = (f32)params->accel[1] / 100000.0f - boostLo;
        aLo = (f32)params->startWidth[0] / 100000.0f;
        aRange = (f32)params->startWidth[1] / 100000.0f - aLo;
        cLo = (f32)params->endWidth[0] / 100000.0f;
        cRange = (f32)params->endWidth[1] / 100000.0f - cLo;
        bLo = (f32)params->startLength[0] / 100000.0f;
        bRange = (f32)params->startLength[1] / 100000.0f - bLo;
        dLo = (f32)params->endLength[0] / 100000.0f;
        dRange = (f32)params->endLength[1] / 100000.0f - dLo;
        left = params->undelayedCount;
        lifeRange = params->life[1] - params->life[0];
        step = 360.0f / (f32)(s32)(f32)sqrt((f64)params->undelayedCount);
        azimuth = -180.0f;
        elevation = azimuth;
        node = (RadialNode*)g->nodes;
        do {
            node->texIndex = params->texIndex;
            if (left-- != 0) {
                node->delay = 0;
            } else {
                node->delay = params->maxDelay * rand() / 0x7FFF;
            }
            node->life = node->remaining = params->life[0] + lifeRange * rand() / 0x7FFF;
            memcpy(&node->pos, pos, sizeof(Vec));
            randomDirectionInRange(NULL, &node->vel, elevation, elevation + step, azimuth, azimuth + step);
            elevation += step;
            if (elevation >= 180.0f) {
                azimuth += step;
                elevation -= 360.0f;
                if (azimuth >= 180.0f) {
                    azimuth -= 360.0f;
                }
            }
            PSVECScale(&node->vel, boostLo + boostRange * (f32)rand() / 32767.0f, &node->accel);
            PSVECScale(&node->vel, speedLo + speedRange * (f32)rand() / 32767.0f, &node->vel);
            node->startWidth = aLo + aRange * (f32)rand() / 32767.0f;
            node->startLength = bLo + bRange * (f32)rand() / 32767.0f;
            node->widthChange = (cLo + cRange * (f32)rand() / 32767.0f) - node->startWidth;
            node->lengthChange = (dLo + dRange * (f32)rand() / 32767.0f) - node->startLength;
            node->rgba = params->color;
            node->startAlpha = node->color[RGBA_CHANNEL(3)];
        } while ((node = node->next) != NULL);
    }
}

BOOL updateAndDrawRadialParticles(u8* group) {
    Mtx ident = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    Vec quad[4];
    struct {
        Vec proj;
        Vec perp;
    } axis;
    Vec eye;
    Vec p;
    RadialEmitter* emitter = (RadialEmitter*)group;
    RadialNode* node;
    s32 count;
    s32 elapsed;
    f32 scaleA;
    f32 scaleB;

    count = ((ParticleGroup*)group)->count;
    GXLoadPosMtxImm(ident, GX_PNMTX0);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    PSMTXMultVec(particleView, &emitter->center, &eye);
    node = emitter->nodes;
    loadParticleTexture((void*)emitter->texture, node->texIndex, GX_CLAMP, GX_CLAMP);

    while (node != NULL) {
        if (node->delay != 0) {
            node->delay -= 1;
        } else if (node->remaining != 0) {
            PSVECAdd(&node->vel, &node->accel, &node->vel);
            PSVECAdd(&node->pos, &node->vel, &node->pos);
            node->color[RGBA_CHANNEL(3)] = node->startAlpha * node->remaining / node->life;
            if (eye.z <= -1.0f) {
                PSMTXMultVec(particleView, &node->pos, &p);
                axis.proj.x = eye.x * p.z / eye.z;
                axis.proj.y = eye.y * p.z / eye.z;
                axis.proj.z = p.z;
                PSVECSubtract(&p, &axis.proj, &axis.proj);
                axis.perp.x = -axis.proj.y;
                axis.perp.y = axis.proj.x;
                axis.proj.z = 0.0f;
                axis.perp.z = 0.0f;
                elapsed = node->life - node->remaining;
                scaleA = node->startWidth + node->widthChange * (f32)elapsed / (f32)node->life;
                scaleB = node->startLength + node->lengthChange * (f32)elapsed / (f32)node->life;
                PSVECScale(&axis.proj, scaleB, &axis.proj);
                PSVECScale(&axis.perp, scaleA / 2.0f, &axis.perp);
                PSVECAdd(&p, &axis.perp, &quad[0]);
                PSVECSubtract(&p, &axis.perp, &quad[1]);
                PSVECSubtract(&quad[1], &axis.proj, &quad[2]);
                PSVECSubtract(&quad[0], &axis.proj, &quad[3]);
                GXBegin(GX_QUADS, GX_VTXFMT0, 4);
                GXPosition3f32(quad[0].x, quad[0].y, quad[0].z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(0.0f, 1.0f);
                GXPosition3f32(quad[1].x, quad[1].y, quad[1].z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(0.0f, 0.0f);
                GXPosition3f32(quad[2].x, quad[2].y, quad[2].z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(1.0f, 0.0f);
                GXPosition3f32(quad[3].x, quad[3].y, quad[3].z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(1.0f, 1.0f);
            }
            node->remaining -= 1;
        } else {
            count--;
        }
        node = node->next;
    }

    GXLoadPosMtxImm(particleView, GX_PNMTX0);
    return count == 0;
}

void initRotatingParticles(ParticleGroup* g, Vec* origin, Vec* dirIn, RotatingParticleParams* params) {
    f32 elevation;
    RotatingNode* node;
    s32 lifeRange;
    s32 fadeOutFrames;
    u8 peakAlpha;
    f32 sizeLo;
    f32 sizeRange;
    f32 heightLo;
    f32 heightRange;
    f32 rotLo;
    f32 rotRange;
    f32 gap;
    f32 elevationRange;
    f32 azimuthRange;
    f32 azimuth;
    f32 step;

    g->texture = (u32)params->texture;
    lifeRange = params->life[1] - params->life[0];
    sizeLo = (f32)params->speed[0] / 100000.0f;
    sizeRange = (f32)params->speed[1] / 100000.0f - sizeLo;
    heightLo = (f32)params->size[0] / 100000.0f;
    heightRange = (f32)params->size[1] / 100000.0f - heightLo;
    rotLo = (f32)params->spin[0] / 100000.0f / 360.0f;
    rotRange = (f32)params->spin[1] / 100000.0f / 360.0f - rotLo;
    gap = (f32)params->gravity / 100000.0f;
    node = (RotatingNode*)g->nodes;
    if (dirIn != NULL) {
        elevation = (f32)params->elevation[0] / 100000.0f;
        elevationRange = (f32)(params->elevation[1] - params->elevation[0]) / 100000.0f;
        azimuth = (f32)params->azimuth[0] / 100000.0f;
        azimuthRange = (f32)(params->azimuth[1] - params->azimuth[0]) / 100000.0f;
    } else {
        step = 360.0f / (f32)(s32)(f32)sqrt((f64)params->count);
        azimuth = -180.0f;
        elevation = azimuth;
        azimuthRange = step;
        elevationRange = step;
    }
    peakAlpha = (u8)params->color;
    if (params->fadeOutStep != 0) {
        fadeOutFrames = (peakAlpha + params->fadeOutStep - 1) / params->fadeOutStep;
    } else {
        fadeOutFrames = 0;
    }
    do {
        node->texIndex = params->texIndex;
        node->delay = 0;
        node->remaining = params->life[0] + lifeRange * rand() / 0x7FFF;
        node->size = heightLo + heightRange * (f32)rand() / 32767.0f;
        node->pos.x = origin->x;
        node->pos.y = origin->y - node->size / 2.0f;
        node->pos.z = origin->z;
        randomDirectionInRange(dirIn, &node->vel, elevation, elevation + elevationRange, azimuth, azimuth + azimuthRange);
        if (dirIn == NULL) {
            elevation += elevationRange;
            if (elevation >= 180.0f) {
                azimuth += azimuthRange;
                elevation -= 360.0f;
                if (azimuth >= 180.0f) {
                    azimuth -= 360.0f;
                }
            }
        } else {
            azimuth = -(azimuth + azimuthRange);
        }
        PSVECScale(&node->vel, sizeLo + sizeRange * (f32)rand() / 32767.0f, &node->vel);
        node->accel.z = node->accel.x = 0.0f;
        node->accel.y = gap;
        node->angle = node->spin = rotLo + rotRange * (f32)rand() / 32767.0f;
        node->rgba = params->color;
        node->peakAlpha = peakAlpha;
        node->fadeInStep = params->fadeInStep;
        node->fadeOutStep = params->fadeOutStep;
        node->fadeOutFrames = fadeOutFrames;
        node->additive = params->additive;
        node->depthTest = params->depthTest;
    } while ((node = node->next) != NULL);
}

void spawnRotatingParticles(Vec* pos, Vec* dirIn, RotatingParticleParams* params) {
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    found = findGroupAfter(NULL, PARTICLE_GROUP_TYPE_ROTATING);
    if (found != NULL) {
        g = allocParticleNodes(&tmp, params->count, TRUE);
        if (g != NULL) {
            initRotatingParticles(g, pos, dirIn, params);
            tail = found->nodes;
            while (tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = g->nodes;
            found->count += g->count;
        }
    } else {
        g = allocParticleEffect(updateAndDrawRotatingParticles, PARTICLE_PRIORITY_DEFAULT, 0, params->count, TRUE, PARTICLE_GROUP_TYPE_ROTATING);
        if (g != NULL) {
            initRotatingParticles(g, pos, dirIn, params);
        }
    }
}

BOOL updateAndDrawRotatingParticles(u8* group) {
    MtxBlob mtx;
    static const MtxBlob identity = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    ParticleGroup* g = (ParticleGroup*)group;
#if VERSION >= VERSION_JP // the demos keep finished particles until the whole group is done
    RotatingNode** link;
    RotatingNode* removedHead;
    RotatingNode* removedTail;
#endif
    u8* base;
    Vec pos;
    f32 angle;
    f32 hs;
    f32 hc;
    s32 a;
    s32 k;
    s32 n;
    s32 j;
    s32 idx;
    RotatingNode* node;
#if VERSION < VERSION_JP // the demos only count the finished particles and free them all with the group
    s32 finished = 0;
#endif
    s32 prevBlend;
    s32 prevZ;
    s32 prevTex;

    node = (RotatingNode*)g->nodes;
    prevBlend = -1;
    prevZ = -1;
    prevTex = -1;

    mtx = identity;
    GXLoadPosMtxImm(mtx.m, GX_PNMTX0);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);

#if VERSION >= VERSION_JP // the demos keep finished particles until the whole group is done
    link = (RotatingNode**)&g->nodes;
    removedTail = NULL;
    removedHead = NULL;
#endif
    do {
        if (node->delay != 0) {
            node->delay -= (g_System.animationsFrozen == 0);
        } else if (node->remaining > 0) {
            idx = node->texIndex;
            if (idx != prevTex) {
                prevTex = idx;
                base = (u8*)g->texture;
                loadParticleTexture((void*)base, idx, GX_CLAMP, GX_CLAMP);
            }
            if (node->additive != prevBlend) {
                prevBlend = node->additive;
                if (node->additive != 0) {
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
                } else {
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
                }
            }
            if (node->depthTest != prevZ) {
                prevZ = node->depthTest;
                if (node->depthTest != 0) {
                    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
                } else {
                    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
                }
            }

            if (g_System.animationsFrozen == 0) {
                PSVECAdd(&node->vel, &node->accel, &node->vel);
                PSVECAdd(&node->pos, &node->vel, &node->pos);
                if (node->pos.y >= -node->size) {
                    node->pos.y = -node->size;
                    node->vel.y = -0.5f * node->vel.y;
                }
                node->angle = node->angle + node->spin;
                if (node->angle > 2048.0f) {
                    node->angle = node->angle - 2048.0f;
                }
                if (node->remaining < node->fadeOutFrames) {
                    a = node->color[RGBA_CHANNEL(3)] - node->fadeOutStep;
                    /* clamp to zero, same as if (a < 0) a = 0 */
                    node->color[RGBA_CHANNEL(3)] = a & ~(a >> 31);
                } else if (node->fadeInStep != 0 && node->color[RGBA_CHANNEL(3)] < node->peakAlpha) {
                    a = node->color[RGBA_CHANNEL(3)] + node->fadeInStep;
                    if (a > node->peakAlpha) {
                        a = node->peakAlpha;
                    }
                    node->color[RGBA_CHANNEL(3)] = a;
                }
            }

            PSMTXMultVec(particleView, &node->pos, &pos);
            hc = node->size / 2.0f;
            angle = 2048.0f * node->angle;
            hs = hc * particleCos((s32)angle);
            hc = hc * particleSin((s32)angle);

            GXBegin(GX_QUADS, GX_VTXFMT0, 4);
            GXPosition3f32(pos.x + hs, pos.y + hc, pos.z);
            GXColor1u32(node->rgba);
            GXTexCoord2f32(0.0f, 0.0f);
            GXPosition3f32(pos.x + hc, pos.y - hs, pos.z);
            GXColor1u32(node->rgba);
            GXTexCoord2f32(0.0f, 1.0f);
            GXPosition3f32(pos.x - hs, pos.y - hc, pos.z);
            GXColor1u32(node->rgba);
            GXTexCoord2f32(1.0f, 1.0f);
            GXPosition3f32(pos.x - hc, pos.y + hs, pos.z);
            GXColor1u32(node->rgba);
            GXTexCoord2f32(1.0f, 0.0f);

            node->remaining -= (g_System.animationsFrozen == 0);
#if VERSION >= VERSION_JP // the demos keep finished particles until the whole group is done
        }
        if (node->remaining == 0) {
            *link = node->next;
            if (removedTail != NULL) {
                removedTail->next = node;
            } else {
                removedHead = node;
            }
            removedTail = node;
            node->next = NULL;
            g->count--;
            continue;
        }
        link = &node->next;
    } while ((node = *link) != NULL);

    if (removedHead != NULL) {
        freeParticleList(removedHead);
    }

#else
        } else {
            finished++;
        }
    } while ((node = node->next) != NULL);

#endif
    GXLoadPosMtxImm(particleView, GX_PNMTX0);
#if VERSION >= VERSION_JP // the demos count the finished particles
    return g->count == 0;
#else
    return finished == g->count;
#endif
}

static inline void pushRibbon(RibbonParticle* p, Vec* pos) {
    RibbonLink* link;

    p->head = (p->head + 1) % PARTICLE_RIBBON_HEAD_POINTS;
    if (p->links != 0) {
        link = p->tail;
        p->linkHead = (p->linkHead + 1) % PARTICLE_RIBBON_LINK_POINTS;
        while (link->prev != (RibbonLink*)p) {
            memcpy(&link->pts[p->linkHead], &link->prev->pts[p->linkHead], sizeof(Vec));
            link = link->prev;
        }
        memcpy(&link->pts[p->linkHead], &p->pts[p->head], sizeof(Vec));
    }
    memcpy(&p->pts[p->head], pos, sizeof(Vec));
    if (p->filled < p->len) {
        p->filled++;
    }
}

void spawnFirework(Vec* from, Vec* to, FireworkParams* params, FireworkPoint* pattern, u32* colors, ParticleBurstParams* sparkParams, s32 flash) {
    ParticleGroup* g;
    FireworkPoint* point;
    RibbonEmitter* emitter;
    RibbonParticle* node;
    RibbonLink* cur;
    FireworkLightTask* light;
    Mtx rot;
    Vec referenceAxis = {0.0f, 0.0f, -1.0f};
    Vec side;
    Vec axis;
    Vec dir;
    Vec start;
    Quaternion quat;
    f32 size;
    f32 drag;
    f32 gravity;
    f32 startSpeed;
    s32 nodesPerParticle;
    s32 channel;
    s32 i;
    s32 trailLength;

    nodesPerParticle = (params->trailLength + 2) / PARTICLE_RIBBON_LINK_POINTS + 1;
    if (nodesPerParticle < 1) {
        nodesPerParticle = 1;
    }
    g = allocParticleEffect(updateAndDrawFirework, DEMO_VALUE(2, 0x12), 0, ((FireworkHeader*)pattern)->count * nodesPerParticle, TRUE, PARTICLE_GROUP_TYPE_FIREWORK);
    if (g != NULL) {
        emitter = (RibbonEmitter*)g;
        PSVECSubtract(to, from, &dir);
        size = (f32)params->size / 100000.0f;
        drag = (f32)params->drag / 100000.0f;
        gravity = (f32)params->gravity / 100000.0f;
        PSVECNormalize(&dir, &dir);
        memcpy(&side, &dir, sizeof(Vec));
        side.y = 0.0f;
        if (PSVECMag(&side)) {
            PSVECNormalize(&side, &side);
            PSVECCrossProduct(&referenceAxis, &side, &axis);
            if (!PSVECMag(&axis) || axis.y > 0.0f) {
                axis.x = 0.0f;
                axis.y = 1.0f;
                axis.z = 0.0f;
            } else {
                axis.x = 0.0f;
                axis.y = -1.0f;
                axis.z = 0.0f;
            }
            C_QUATRotAxisRad(&quat, &axis, (f32)acos(PSVECDotProduct(&referenceAxis, &side)));
            PSMTXQuat(rot, &quat);
        } else {
            PSMTXRotRad(rot, 'x', 1.5707964f);
        }

        node = (RibbonParticle*)g->nodes;
        axis.x = 0.0f;
        axis.y = -1.0f;
        startSpeed = (f32)params->radius / 100000.0f / ((f32)params->radiusDivisor / 100000.0f);
        axis.z = 0.0f;
        point = pattern + 1;
        if (flash != 0) {
            if (fireworkLightTask != NULL) {
                light = fireworkLightTask;
            } else {
                light = (FireworkLightTask*)insertSceneTask(updateFireworkLight, 5);
                fireworkLightTask = light;
                light->light.height = 0xC8;
                light->light.pitch = 0x868;
                light->light.yaw = 0x592;
                light->_25 = 1;
            }
            if (colors != NULL) {
                *(u32*)light->color = BE32(colors[point->color]);
            } else {
                *(u32*)light->color = BE32(NIBBLES_TO_BYTES(point->color));
            }
            channel = light->color[0] + params->flashColorAdd;
            if (channel > 0xFF) {
                channel = 0xFF;
            }
            light->color[0] = channel;
            channel = light->color[1] + params->flashColorAdd;
            if (channel > 0xFF) {
                channel = 0xFF;
            }
            light->color[1] = channel;
            channel = light->color[2] + params->flashColorAdd;
            if (channel > 0xFF) {
                channel = 0xFF;
            }
            light->color[2] = channel;
            light->color[3] = params->flashAlpha;
            light->framesLeft = light->frames = params->flashFrames;
            light->blurRepeat = 1;
            setShadowMapSuppressed(1);
        }
        emitter->widthPercent = params->trailWidthPercent;
        g->texture = params->texture;
        emitter->sparkParams = sparkParams;
        emitter->spawnInterval = emitter->spawnTimer = params->spawnInterval;
        emitter->batchCount = params->batchCount;
        emitter->batch = 0;
        emitter->baseColor = params->sparkBaseColor;
        emitter->colorScale = params->sparkColorScale;
        drag = -drag;
        while (node != NULL) {
            side.x = ((f32)point->x - (f32)(s32)((pattern->x >> 1) & 0x7FFF)) / (f32)pattern->x;
            side.y = ((f32)point->y - (f32)(s32)((pattern->y >> 1) & 0x7FFF)) / (f32)pattern->y;
            if (((FireworkHeader*)pattern)->hasZ) {
                side.z = ((f32)point->z - (f32)(s32)((pattern->z >> 1) & 0x7FFF)) / (f32)pattern->z;
            } else {
                side.z = 0.0f;
            }
            PSMTXMultVec(rot, &side, &side);
            node->vel.x = -side.x * startSpeed;
            node->vel.y = -side.y * startSpeed;
            node->vel.z = -side.z * startSpeed;
            start.x = from->x;
            start.y = from->y;
            start.z = from->z;
            node->velocityScale = drag;
            node->accelY = gravity;
            node->size = (s16)(100.0f * size);
            if (colors != NULL) {
                node->rgba = colors[point->color];
            } else {
                node->rgba = NIBBLES_TO_BYTES(point->color);
            }
            node->color[RGBA_CHANNEL(3)] = params->startAlpha;
            node->fadeStep = params->fadeStep;
            node->life = (params->startAlpha + params->fadeStep - 1) / params->fadeStep;
            trailLength = params->trailLength;
            memset(node->pts, 0, sizeof(node->pts));
            node->len = trailLength;
            node->head = 0;
            node->filled = 0;
            cur = (RibbonLink*)node;
            node->links = (trailLength + 2) / PARTICLE_RIBBON_LINK_POINTS;
            node->linkHead = 0;
            i = node->links;
            while (i-- != 0) {
                cur->next->prev = cur;
                cur = cur->next;
                memset(cur->pts, 0, sizeof(cur->pts));
            }
            node->tail = cur;
            pushRibbon(node, &start);
            node->texIndex = params->texIndex;
            node = (RibbonParticle*)node->tail->next;
            point++;
        }
        emitter->boxCount = 2;
        emitter->bounds[0] = -92.5f;
        emitter->bounds[1] = -36.0f;
        emitter->bounds[2] = 53.0f;
        emitter->bounds[3] = -47.5f;
        emitter->bounds[4] = 0.0f;
        emitter->bounds[5] = 118.0f;
        emitter->bounds[6] = 29.0f;
        emitter->bounds[7] = -36.0f;
        emitter->bounds[8] = 66.0f;
        emitter->bounds[9] = 83.0f;
        emitter->bounds[10] = 0.0f;
        emitter->bounds[11] = 122.0f;
    }
}

void updateFireworkLight(void) {
    FireworkLightTask* light = (FireworkLightTask*)currentDrawingItem;
    UIBlurState* blur;

    if (--light->framesLeft == 0) {
        fireworkLightTask = NULL;
        unpackLightParams(inputParams[g_d_GameSettings.stadiumLightsRow].lights, sceneLights);
        removeCurrentDrawingItem();
    } else {
        light->light.r = light->color[0];
        light->light.g = light->color[1];
        light->light.b = light->color[2];
        unpackLightParams(&light->light, sceneLights);

        blur = &screenBlurState;
        blur->flags = UI_BLUR_TINT | UI_BLUR_CAPTURE_ONCE;
        blur->scale = 1.0f;
        blur->textureHeight = GAME_SCREEN_HEIGHT;
        blur->repeat = light->blurRepeat;
        blur->textMode = 1;
        blur->red = light->color[0];
        blur->green = light->color[1];
        blur->blue = light->color[2];
        blur->alpha = (light->color[3] * light->framesLeft) / light->frames;
    }
}

BOOL updateAndDrawFirework(u8* arg) {
    RibbonEmitter* e = (RibbonEmitter*)arg;
    Mtx identity = { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f } };
    f32 spriteHalfScale;
    s32 n;
    Vec pos;
    RibbonParticle* p;
    Vec eye;
    f64 absX;
    f64 absY;
    s32 alive;
    BOOL offsetX;
    RibbonLink* link;
    f32 halfWidth;
    Vec* pt;
    f32 trailSize;
    f32 halfSize;
    s32 alpha;
    f32 scaledWidth;
    u32* colors;
    s32 i;
    f32 spriteSize;
    f32* width;
    BOOL spawn;
    f32 trailHalfScale;
    s32 k;
    ParticleGroup* burstGroup;
    union {
        u32 rgba;
        u8 bytes[4];
    } color;

    alive = 0;
    i = 0;
    spawn = FALSE;
    p = (RibbonParticle*)((ParticleGroup*)arg)->nodes;
    if (((RibbonEmitter*)arg)->sparkParams != NULL) {
        if (e->spawnTimer-- == 0) {
            spawn = TRUE;
            e->spawnTimer = e->spawnInterval;
            e->batch = (e->batch + 1) % e->batchCount;
        }
    }
    GXSetCullMode(GX_CULL_NONE);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
    if (e->file != NULL) {
        loadParticleTexture(e->file, p->texIndex, GX_CLAMP, GX_CLAMP);
    }
    do {
        if (p->life > 0) {
            if (g_System.animationsFrozen == 0) {
                PSVECScale(&p->vel, p->velocityScale, &pos);
                PSVECAdd(&p->vel, &pos, &p->vel);
                p->vel.y += p->accelY;
            }
            PSMTXMultVec(particleView, &p->vel, &eye);
            eye.x -= particleView[0][3];
            eye.y -= particleView[1][3];
            eye.z -= particleView[2][3];
            absX = fabs(eye.x);
            absY = fabs(eye.y);
            offsetX = absX < absY;
            pt = particlePositions;
            colors = particleColors;
            width = particleWidths;
            trailHalfScale = 0.5f;
            trailSize = p->size / 100.0f;
            halfWidth = trailSize * trailHalfScale;
            scaledWidth = halfWidth * e->widthPercent;
            halfWidth = scaledWidth / 100.0f;
            color.rgba = p->rgba;
            n = p->filled;
            while (n-- != 0) {
                if (n < p->filled && n >= 0) {
                    if (n < PARTICLE_RIBBON_HEAD_POINTS) {
                        memcpy(&pos, &p->pts[(p->head - n + PARTICLE_RIBBON_HEAD_POINTS) % PARTICLE_RIBBON_HEAD_POINTS], sizeof(Vec));
                    } else {
                        k = n - PARTICLE_RIBBON_HEAD_POINTS;
                        link = p->next;
                        while (k >= PARTICLE_RIBBON_LINK_POINTS) {
                            link = link->next;
                            k -= PARTICLE_RIBBON_LINK_POINTS;
                        }
                        memcpy(&pos, &link->pts[(p->linkHead - k + PARTICLE_RIBBON_LINK_POINTS) % PARTICLE_RIBBON_LINK_POINTS], sizeof(Vec));
                    }
                }
                PSMTXMultVec(particleView, &pos, pt);
                pt++;
                color.bytes[RGBA_CHANNEL(3)] = p->color[RGBA_CHANNEL(3)] * (p->filled - 1 - n) / p->filled;
                *colors++ = color.rgba;
                *width++ = halfWidth * (p->filled - 1 - n) / p->filled;
            }
            PSVECAdd(&pos, &p->vel, &pos);
            PSMTXMultVec(particleView, &pos, &eye);
            pt = particlePositions;
            colors = particleColors;
            width = particleWidths;
            GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, (p->filled + 1) * 2);
            if (offsetX) {
                for (k = 0; k < p->filled; k++) {
                    GXPosition3f32(pt->x - *width, pt->y, pt->z);
                    GXColor1u32(*colors);
                    GXTexCoord2f32(0.0f, 0.5f);
                    GXPosition3f32(pt->x + *width, pt->y, pt->z);
                    GXColor1u32(*colors);
                    GXTexCoord2f32(1.0f, 0.5f);
                    pt++;
                    width++;
                    colors++;
                }
                GXPosition3f32(eye.x - halfWidth, eye.y, eye.z);
                GXColor1u32(p->rgba);
                GXTexCoord2f32(0.0f, 0.5f);
                GXPosition3f32(eye.x + halfWidth, eye.y, eye.z);
                GXColor1u32(p->rgba);
                GXTexCoord2f32(1.0f, 0.5f);
            } else {
                for (k = 0; k < p->filled; k++) {
                    GXPosition3f32(pt->x, pt->y - *width, pt->z);
                    GXColor1u32(*colors);
                    GXTexCoord2f32(0.0f, 0.5f);
                    GXPosition3f32(pt->x, pt->y + *width, pt->z);
                    GXColor1u32(*colors);
                    GXTexCoord2f32(1.0f, 0.5f);
                    pt++;
                    width++;
                    colors++;
                }
                GXPosition3f32(eye.x, eye.y - halfWidth, eye.z);
                GXColor1u32(p->rgba);
                GXTexCoord2f32(0.0f, 0.5f);
                GXPosition3f32(eye.x, eye.y + halfWidth, eye.z);
                GXColor1u32(p->rgba);
                GXTexCoord2f32(1.0f, 0.5f);
            }
            spriteHalfScale = 0.5f;
            spriteSize = p->size / 100.0f;
            halfSize = spriteSize * spriteHalfScale;
            GXBegin(GX_QUADS, GX_VTXFMT0, 4);
            GXPosition3f32(eye.x - halfSize, eye.y - halfSize, eye.z);
            GXColor1u32(p->rgba);
            GXTexCoord2f32(0.0f, 0.0f);
            GXPosition3f32(eye.x - halfSize, eye.y + halfSize, eye.z);
            GXColor1u32(p->rgba);
            GXTexCoord2f32(0.0f, 1.0f);
            GXPosition3f32(eye.x + halfSize, eye.y + halfSize, eye.z);
            GXColor1u32(p->rgba);
            GXTexCoord2f32(1.0f, 1.0f);
            GXPosition3f32(eye.x + halfSize, eye.y - halfSize, eye.z);
            GXColor1u32(p->rgba);
            GXTexCoord2f32(1.0f, 0.0f);
            if (spawn && e->batch == i % e->batchCount && g_System.animationsFrozen == 0) {
                PSVECScale(&p->vel, -1.0f, &eye);
                color.bytes[RGBA_CHANNEL(3)] = 0;
                color.bytes[RGBA_CHANNEL(0)] = e->baseColor + e->colorScale * p->color[RGBA_CHANNEL(0)] / 255;
                color.bytes[RGBA_CHANNEL(1)] = e->baseColor + e->colorScale * p->color[RGBA_CHANNEL(1)] / 255;
                color.bytes[RGBA_CHANNEL(2)] = e->baseColor + e->colorScale * p->color[RGBA_CHANNEL(2)] / 255;
                e->sparkParams->color = color.rgba;
                spawnParticleBurst(&pos, &eye, e->sparkParams, PARTICLE_GROUP_TYPE_BURST);
                burstGroup = findGroupAfter(NULL, PARTICLE_GROUP_TYPE_BURST);
                if (burstGroup != NULL) {
                    burstGroup->zWrite = GX_FALSE;
                }
            }
            if (g_System.animationsFrozen == 0) {
                for (k = 0; k < e->boxCount; k++) {
                    if (pos.x >= e->bounds[k * 6 + 0] && pos.y >= e->bounds[k * 6 + 1] && pos.z >= e->bounds[k * 6 + 2] &&
                        pos.x <= e->bounds[k * 6 + 3] && pos.y <= e->bounds[k * 6 + 4] && pos.z <= e->bounds[k * 6 + 5]) {
                        break;
                    }
                }
                if (k < e->boxCount) {
                    p->life = 0;
                } else {
                    pushRibbon(p, &pos);
                    alpha = p->color[RGBA_CHANNEL(3)] - p->fadeStep;
                    if (alpha < 0) {
                        alpha = 0;
                    }
                    p->color[RGBA_CHANNEL(3)] = alpha;
                    p->life--;
                }
            }
            alive++;
        }
        i++;
        p = (RibbonParticle*)p->tail->next;
    } while (p != NULL);
    GXLoadPosMtxImm(particleView, GX_PNMTX0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    return alive == 0;
}

void setParticleGroupAlpha(u8 id, f32 value) {
    void* group = NULL;

    while ((group = findGroupAfter(group, id)) != NULL) {
        ((ParticleGroup*)group)->alphaScale = value;
    }
}

void spawnChargeParticles(f32 scale, Vec* origin, Vec* target, ChargeParticleParams* params, u8 id) {
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    found = findGroupAfter(NULL, id);
    if (found != NULL) {
        g = allocParticleNodes(&tmp, params->count, TRUE);
        if (g != NULL) {
            initChargeParticles((ChargeEmitter*)g, origin, target, params, scale);
            tail = found->nodes;
            while (tail != NULL && tail->next != NULL) {
                tail = tail->next;
            }
            tail->next = g->nodes;
            found->count += g->count;
        }
    } else {
        g = allocParticleEffect(updateAndDrawChargeParticles, PARTICLE_PRIORITY_DEFAULT, 1, params->count, TRUE, id);
        if (g != NULL) {
            initChargeParticles((ChargeEmitter*)g, origin, target, params, scale);
        }
    }
}

void initChargeParticles(ChargeEmitter* emitter, Vec* origin, Vec* target, ChargeParticleParams* params, f32 scale) {
    f32 step;
    f32 elevation;
    ChargeNode* node;
    s32 lifeRange;
    s32 delayRange;
    f32 zVal;
    f32 xLo;
    f32 xRange;
    f32 yLo;
    f32 yRange;
    f32 azimuth;

    emitter->texture = params->texture;
    emitter->alphaScale = 1.0f;
    emitter->texIndex = params->texIndex;
    emitter->target = target;
    node = emitter->nodes;
    step = 360.0f / (f32)(s32)(f32)sqrt((f64)params->count);
    lifeRange = params->life[1] - params->life[0];
    delayRange = params->delay[1] - params->delay[0];
    azimuth = -180.0f;
    xLo = (f32)params->pull[0] / 100000.0f;
    xRange = (f32)params->pull[1] / 100000.0f - xLo;
    yLo = (f32)params->pullStep[0] / 100000.0f;
    yRange = (f32)params->pullStep[1] / 100000.0f - yLo;
    zVal = (f32)params->halfSize / 100000.0f;
    elevation = azimuth;
    do {
        randomDirectionInRange(NULL, &node->pos, elevation, elevation + step, azimuth, azimuth + step);
        elevation += step;
        if (elevation >= 180.0f) {
            azimuth += step;
            elevation -= 360.0f;
            if (azimuth >= 180.0f) {
                azimuth -= 360.0f;
            }
        }
        PSVECScale(&node->pos, scale, &node->pos);
        PSVECAdd(origin, &node->pos, &node->pos);
        node->pull = xLo + xRange * (f32)rand() / 32767.0f;
        node->pullStep = yLo + yRange * (f32)rand() / 32767.0f;
        node->halfSize = zVal;
        node->rgba = params->color;
        node->life = node->remaining = params->life[0] + lifeRange * rand() / 0x7FFF;
        node->delay = params->delay[0] + delayRange * rand() / 0x7FFF;
        node->peakAlpha = params->peakAlpha;
        node->fadeInFrames = params->fadeInFrames;
        node->fadeOutFrames = params->fadeOutFrames;
        node->rgba = params->color;
    } while ((node = node->next) != NULL);
}

BOOL updateAndDrawChargeParticles(u8* group) {
    Mtx ident = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    Vec eye;
    Vec tgt;
    ChargeEmitter* emitter = (ChargeEmitter*)group;
    ChargeNode* node;
    SystemState* paused;
    s32 dead = 0;
    s32 alpha;

    node = emitter->nodes;
    if (emitter->alphaScale > 0.0f) {
        GXLoadPosMtxImm(ident, GX_PNMTX0);
        GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
        loadParticleTexture((void*)emitter->texture, emitter->texIndex, GX_CLAMP, GX_CLAMP);

        tgt.x = (emitter->target)->x;
        tgt.y = (emitter->target)->y;
        tgt.z = (emitter->target)->z;
        paused = &g_System;
        do {
            if (node->delay > 0) {
                node->delay -= (paused->animationsFrozen == 0);
                continue;
            }
            if (node->remaining > 0) {
                if (paused->animationsFrozen == 0) {
                    node->pull = node->pull + node->pullStep;
                    PSVECSubtract(&node->pos, &tgt, &eye);
                    PSVECScale(&eye, node->pull, &eye);
                    PSVECAdd(&tgt, &eye, &node->pos);
                }
                PSMTXMultVec(particleView, &node->pos, &eye);
                if (node->remaining > node->life - node->fadeInFrames) {
                    alpha = node->peakAlpha * (node->life - node->remaining) / node->fadeInFrames;
                } else if (node->fadeOutFrames != 0) {
                    alpha = node->peakAlpha * node->remaining / node->fadeOutFrames;
                } else {
                    alpha = node->peakAlpha;
                }
                if (alpha > node->peakAlpha) {
                    alpha = node->peakAlpha;
                }
                node->color[RGBA_CHANNEL(3)] = (s32)((f32)alpha * emitter->alphaScale);
                GXBegin(GX_QUADS, GX_VTXFMT0, 4);
                GXPosition3f32(eye.x - node->halfSize, eye.y - node->halfSize, eye.z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(0.0f, 0.0f);
                GXPosition3f32(eye.x - node->halfSize, eye.y + node->halfSize, eye.z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(0.0f, 1.0f);
                GXPosition3f32(eye.x + node->halfSize, eye.y + node->halfSize, eye.z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(1.0f, 1.0f);
                GXPosition3f32(eye.x + node->halfSize, eye.y - node->halfSize, eye.z);
                GXColor1u32(node->rgba);
                GXTexCoord2f32(1.0f, 0.0f);
                node->remaining -= (paused->animationsFrozen == 0);
            } else {
                dead++;
            }
        } while ((node = node->next) != NULL);
        GXLoadPosMtxImm(particleView, GX_PNMTX0);
    }
    return dead == ((ParticleGroup*)group)->count || emitter->alphaScale == 0.0f;
}

void spawnSparkParticles(ParticleSpawnParams* src) {
    ParticleGroup tmp;
    ParticleGroup* found;
    ParticleGroup* g;
    ParticleNode* tail;

    if (src != NULL) {
        found = findGroupAfter(NULL, PARTICLE_GROUP_TYPE_SPARK);
        if (found != NULL) {
            g = allocParticleNodes(&tmp, src->count, TRUE);
            if (g != NULL) {
                initSparkNodes(g, src);
                tail = found->nodes;
                if (tail != NULL) {
                    while (tail->next != NULL) {
                        tail = tail->next;
                    }
                    tail->next = g->nodes;
                } else {
                    found->nodes = g->nodes;
                }
                found->count += g->count;
            }
        } else {
            g = allocParticleEffect(updateAndDrawSparkParticles, PARTICLE_PRIORITY_DEFAULT, 0, src->count, TRUE, PARTICLE_GROUP_TYPE_SPARK);
            if (g != NULL) {
                initSparkNodes(g, src);
            }
        }
    }
}

static inline ParticleNode* sortParticleNodes(ParticleNode* node, s32* remaining) {
    ParticleSortEntry* buf;
    Vec tmp;
    ParticleSortEntry* pos;
    ParticleSortEntry* cursor;
    s32 i;

    i = 0;
    if (*remaining != 0) {
        buf = _OSAllocFromHeap(0x20, *remaining * 2 * sizeof(ParticleSortEntry));
        cursor = buf;

        while (node != NULL) {
            if (i >= *remaining) {
                OSReport("zsort particle err.\n");
                break;
            }
            cursor->node = (ParticleNode*)node;
            PSMTXMultVec(particleView, &node->pos, &tmp);
            cursor->z = tmp.z;
            cursor++;
            i++;
            node = node->next;
        }
        MERGE_SORT(buf, buf + *remaining, *remaining, sizeof(ParticleSortEntry), (SortCompareFn)compareParticleZ);
        node = buf->node;

        pos = buf;
        while (--(*remaining) != 0) {
            pos->node->next = pos[1].node;
            pos++;
        }
        pos->node->next = NULL;
        freeMemoryBlock(buf);
    }

    return node;
}

BOOL updateAndDrawSparkParticles(u8* group) {
    ParticleGroup* e = (ParticleGroup*)group;
    ParticleNode* node;
    ParticleNode** link;
    s32 count;
    ParticleNode* removedHead;
    ParticleNode* removedTail;
    s32 alive;
    s32 c;

    count = e->count;
    alive = 0;
    node = sortParticleNodes(e->nodes, &count);
    e->nodes = node;
    link = &e->nodes;
    removedHead = removedTail = NULL;
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);

    do {
        if (node->life != 0) {
            setParticleQuadSize(node->sizeX, node->sizeY);
            drawParticleQuad(node, e->texture);

            node->sizeX = node->sizeX + node->sizeStep;
            node->sizeY = node->sizeX;
            c = node->alpha;
            c += node->alphaStep;
            if (c > 0xFF) {
                c = 0xFF;
            } else if (c < 0) {
                c = 0;
            }
            node->alpha = c;
            node->pos.x = node->pos.x + node->vel.x;
            node->pos.y = node->pos.y - node->vel.y;
            node->pos.z = node->pos.z + node->vel.z;
            node->vel.x = node->vel.x + node->acc.x;
            node->vel.y = node->vel.y + node->acc.y;
            node->vel.z = node->vel.z + node->acc.z;
            node->life -= 1;
            if (node->life == 0) {
                *link = node->next;
                if (removedTail != NULL) {
                    removedTail->next = node;
                } else {
                    removedHead = node;
                }
                removedTail = node;
                node->next = NULL;
                e->count -= 1;
            } else {
                link = &node->next;
                alive++;
            }
        }
    } while ((node = *link) != NULL);

    if (removedHead != NULL) {
        node = removedHead;
        do {
            node->kind = 0;
            node->delay = 0;
            node = node->next;
        } while (node != NULL);
        freeParticleList(removedHead);
    }
    return alive == 0;
}
