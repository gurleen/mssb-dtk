#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_kinoko
#include "game/minigame/kinoko.h"
#include "header_rep_data.h"
#include "game/minigame/minigame_types.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "musyx/musyx.h"
#include "main/system/sub.h"
#include "main/model/model.h"
#include "main/graphics/camera_projection.h"
#include "main/system/scene_task_list.h"
#include "game/stadium/sta_c5.h"
#include "main/system/system_state.h"
#include "game/stadium/stadium_framework.h"
#include "game/sound/m_sound.h"
#include "main/system/main.h"

// Powerup visual effects shared by Star Dash and Chain Chomp Sprint ("kinoko" =
// mushroom): a pulsing glow texture applied to the powerup holder's model, and the
// ribbon trail drawn behind the holder (g_Minigame.playerIDWithPowerup[0]).
//
// The ribbon effect: six ribbons trail from a character's bones (both hands,
// torso, head and both feet), each a history of 25 points that fades out.

#define RIBBON_COUNT 6
#define RIBBON_POINTS 25
#define RIBBON_QUADS 149
#define RIBBON_COLORS 6
#define RIBBON_FRAMES_PER_COLOR_STEP 5
#define RIBBON_HALF_WIDTH 0.15f
#define RIBBON_ALPHA_STEP 8 // alpha lost per point down the history
#define PULSE_TEX_DIM 4

typedef struct _RibbonPoint {
    /*0x00*/ Vec pos;
    /*0x0C*/ Vec edgeA;
    /*0x18*/ Vec edgeB;
    /*0x24*/ u8 color[4];
    /*0x28*/ u8 colorFrom;
    /*0x29*/ u8 colorTo;
    /*0x2A*/ E(u8, BOOL) active;
    /*0x2B*/ u8 _2B;
} RibbonPoint; // size: 0x2C

typedef struct _Ribbon {
    /*0x000*/ RibbonPoint points[RIBBON_POINTS];
} Ribbon; // size: 0x44C

typedef struct _RibbonState {
    /*0x0000*/ union {
        Ribbon ribbons[RIBBON_COUNT];
        RibbonPoint history[RIBBON_COUNT * RIBBON_POINTS];
    };
    /*0x19C8*/ u8 _19C8[0x19D4 - 0x19C8];
    /*0x19D4*/ s32 frame;
    /*0x19D8*/ u8 _19D8[4];
    /*0x19DC*/ s8 playerSlot;
    /*0x19DD*/ E(u8, BOOL) enabled;
    /*0x19DE*/ u8 _19DE[2];
} RibbonState; // size: 0x19E0

typedef struct _RibbonVertex {
    /*0x00*/ Vec* pos;
    /*0x04*/ u8* color;
} RibbonVertex;

// One screen-sorted quad joining two consecutive points of a ribbon.
typedef struct _RibbonQuad {
    /*0x00*/ RibbonVertex vertices[4];
    /*0x20*/ Vec center;
    /*0x2C*/ E(u8, BOOL) active;
} RibbonQuad; // size: 0x30

typedef struct _RibbonDepth {
    /*0x00*/ f32 z;
    /*0x04*/ u32 index;
} RibbonDepth;

// Bone ids for getAnimationCollisionOffset.
typedef enum _RIBBON_BONE {
    RIBBON_BONE_TORSO = 4,
    RIBBON_BONE_HEAD_ALT = 5,
    RIBBON_BONE_HEAD = 7,
    RIBBON_BONE_FOOT_L = 0x12,
    RIBBON_BONE_FOOT_L_ALT = 0x13,
    RIBBON_BONE_FOOT_R = 0x18,
    RIBBON_BONE_FOOT_R_ALT = 0x19,
    RIBBON_BONE_HAND_L = 0x1C,
    RIBBON_BONE_HAND_L_ALT = 0x1E,
    RIBBON_BONE_HAND_R = 0x20,
    RIBBON_BONE_HAND_R_ALT = 0x22,
} RIBBON_BONE;


#define RIBBON_STATE ribbonState

typedef struct _RibbonDrawEntry {
    /*0x00*/ u32 _00;
    /*0x04*/ void (*draw)(void* node);
} RibbonDrawEntry;

static RibbonState ribbonState = {0};
static u8 ribbonColors[RIBBON_COLORS][4] = {
    {0xFF, 0x00, 0x00, 0xC8}, {0xFF, 0xFF, 0x00, 0xC8}, {0x00, 0xFF, 0x00, 0xC8},
    {0x00, 0xFF, 0xFF, 0xC8}, {0x00, 0x00, 0xFF, 0xC8}, {0xFF, 0x00, 0xFF, 0xC8},
};
static RibbonDrawEntry ribbonDraw[2] = {
    {0, kinoko_drawRibbons},
    {0, kinoko_drawRibbons},
};
static s8 pulseStep = -1;

static u8 lbl_3_bss_D6D0[0x10];
static RibbonQuad ribbonQuads[RIBBON_QUADS];
static u8 texA[PULSE_TEX_DIM * PULSE_TEX_DIM * 4] ATTRIBUTE_ALIGN(32);
static u8 texB[PULSE_TEX_DIM * PULSE_TEX_DIM * 4] ATTRIBUTE_ALIGN(32);
static GXTexObj texObjA;
static GXTexObj texObjB;
static u32 pulseFrame;
static GXTexObj* curTexObj;
static u8* curTex;

// .text:0x0016C410 size:0x138
void playPeachGardenDustSound(u8 alt) {
    u32 stadiumID;
    int mode;
    u8 vol;
    u8 ctrlValue;
    SND_VOICEID voice;

    if (alt) {
        if (g_d_GameSettings.StadiumID == STADIUM_ID_PEACH_GARDEN) {
            mode = PEACH_SOUND_FIELDER_DUST;
        } else {
            mode = 14;
        }
    } else {
        if (g_d_GameSettings.StadiumID == STADIUM_ID_PEACH_GARDEN) {
            mode = PEACH_SOUND_BALL_DUST;
        } else {
            mode = 13;
        }
    }
    stadiumID = g_d_GameSettings.StadiumID;
    if (stadiumID == STADIUM_ID_PEACH_GARDEN) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            vol = toyFieldHazardSoundMix[mode * 2];
        } else {
            vol = stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + mode * 2];
        }
        voice = sndFXStartEx(stadiumHazardSoundIDBases[stadiumID] + mode, vol, SOUND_PAN_CENTER, 0);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            ctrlValue = toyFieldHazardSoundMix[mode * 2 + 1];
        } else {
            ctrlValue = stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + mode * 2 + 1];
        }
        sndFXCtrl(voice, SND_MIDICTRL_REVERB, ctrlValue);
    }
}

// .text:0x0016C394 size:0x7C mapped:0x807AB428
void kinoko_startRibbon(s8 playerSlot) {
    memset(&RIBBON_STATE, 0, sizeof(RibbonState));
    memset(ribbonQuads, 0, sizeof(ribbonQuads));
    RIBBON_STATE.playerSlot = playerSlot;
    RIBBON_STATE.enabled = TRUE;
    RIBBON_STATE.frame = 1;
    kinoko_initRibbonHistory();
    insertSceneTask(kinoko_updateRibbons, 0);
}

// .text:0x0016B884 size:0xB10 mapped:0x807AA918
void kinoko_initRibbonHistory(void) {
    u32 i;
    u8 alpha;
    int c;

    c = 0;
    RIBBON_STATE.ribbons[0].points[0].colorFrom = c++;
    RIBBON_STATE.ribbons[0].points[0].colorTo = c;
    kinoko_setRibbonHead(&RIBBON_STATE.ribbons[0].points[0], RIBBON_BONE_HAND_L, 0);
    RIBBON_STATE.ribbons[1].points[0].colorFrom = c++;
    RIBBON_STATE.ribbons[1].points[0].colorTo = c;
    kinoko_setRibbonHead(&RIBBON_STATE.ribbons[1].points[0], RIBBON_BONE_HAND_R, 0);
    RIBBON_STATE.ribbons[2].points[0].colorFrom = c++;
    RIBBON_STATE.ribbons[2].points[0].colorTo = c;
    kinoko_setRibbonHead(&RIBBON_STATE.ribbons[2].points[0], RIBBON_BONE_TORSO, 0);
    RIBBON_STATE.ribbons[3].points[0].colorFrom = c++;
    RIBBON_STATE.ribbons[3].points[0].colorTo = c;
    kinoko_setRibbonHead(&RIBBON_STATE.ribbons[3].points[0], RIBBON_BONE_HEAD, 0);
    RIBBON_STATE.ribbons[4].points[0].colorFrom = c++;
    RIBBON_STATE.ribbons[4].points[0].colorTo = c;
    kinoko_setRibbonHead(&RIBBON_STATE.ribbons[4].points[0], RIBBON_BONE_FOOT_L, 0);
    RIBBON_STATE.ribbons[5].points[0].colorFrom = c++;
    RIBBON_STATE.ribbons[5].points[0].colorTo = 0;
    kinoko_setRibbonHead(&RIBBON_STATE.ribbons[5].points[0], RIBBON_BONE_FOOT_R, 0);
    for (i = 1; i < RIBBON_POINTS; i++) {
        alpha = (RIBBON_POINTS - 1 - i) * RIBBON_ALPHA_STEP;
        memcpy(&RIBBON_STATE.ribbons[0].points[i], &RIBBON_STATE.ribbons[0].points[i - 1], sizeof(RibbonPoint));
        RIBBON_STATE.ribbons[0].points[i].color[3] = alpha;
        memcpy(&RIBBON_STATE.ribbons[1].points[i], &RIBBON_STATE.ribbons[1].points[i - 1], sizeof(RibbonPoint));
        RIBBON_STATE.ribbons[1].points[i].color[3] = alpha;
        memcpy(&RIBBON_STATE.ribbons[2].points[i], &RIBBON_STATE.ribbons[2].points[i - 1], sizeof(RibbonPoint));
        RIBBON_STATE.ribbons[2].points[i].color[3] = alpha;
        memcpy(&RIBBON_STATE.ribbons[3].points[i], &RIBBON_STATE.ribbons[3].points[i - 1], sizeof(RibbonPoint));
        RIBBON_STATE.ribbons[3].points[i].color[3] = alpha;
        memcpy(&RIBBON_STATE.ribbons[4].points[i], &RIBBON_STATE.ribbons[4].points[i - 1], sizeof(RibbonPoint));
        RIBBON_STATE.ribbons[4].points[i].color[3] = alpha;
        memcpy(&RIBBON_STATE.ribbons[5].points[i], &RIBBON_STATE.ribbons[5].points[i - 1], sizeof(RibbonPoint));
        RIBBON_STATE.ribbons[5].points[i].color[3] = alpha;
    }
}

// .text:0x0016B5B4 size:0x2D0 mapped:0x807AA648
void kinoko_setRibbonHead(RibbonPoint* p, s8 bone, int frame) {
    f32 t = (f32)frame / RIBBON_FRAMES_PER_COLOR_STEP;

    p->color[0] = (1.0 - t) * ribbonColors[p->colorFrom][0] + t * ribbonColors[p->colorTo][0];
    p->color[1] = (1.0 - t) * ribbonColors[p->colorFrom][1] + t * ribbonColors[p->colorTo][1];
    p->color[2] = (1.0 - t) * ribbonColors[p->colorFrom][2] + t * ribbonColors[p->colorTo][2];
    p->color[3] = (1.0 - t) * ribbonColors[p->colorFrom][3] + t * ribbonColors[p->colorTo][3];
    p->active = TRUE;
    kinoko_getBonePos(&p->pos, bone);
}

// .text:0x0016B488 size:0x12C mapped:0x807AA51C
void kinoko_getBonePos(Vec* pos, s8 bone) {
    if (pos == NULL) {
        OSPanic("kinoko.c", US_JP(0x11C, 0x11D), US_JP("Ribbon Effect Pos Data None\n", "data none\n"));
    }
    memset(pos, 0, sizeof(Vec));
    if (!getAnimationCollisionOffset(RIBBON_STATE.playerSlot, bone, pos)) {
        switch ((s32)bone) {
        case RIBBON_BONE_HAND_L:
            getAnimationCollisionOffset(RIBBON_STATE.playerSlot, RIBBON_BONE_HAND_L_ALT, pos);
            break;
        case RIBBON_BONE_HAND_R:
            getAnimationCollisionOffset(RIBBON_STATE.playerSlot, RIBBON_BONE_HAND_R_ALT, pos);
            break;
        case RIBBON_BONE_HEAD:
            getAnimationCollisionOffset(RIBBON_STATE.playerSlot, RIBBON_BONE_HEAD_ALT, pos);
            break;
        case RIBBON_BONE_FOOT_L:
            getAnimationCollisionOffset(RIBBON_STATE.playerSlot, RIBBON_BONE_FOOT_L_ALT, pos);
            break;
        case RIBBON_BONE_FOOT_R:
            getAnimationCollisionOffset(RIBBON_STATE.playerSlot, RIBBON_BONE_FOOT_R_ALT, pos);
            break;
        }
    }
}

// .text:0x0016A07C size:0x140C mapped:0x807A9110
void kinoko_updateRibbons(void) {
    u32 i;
    RibbonPoint* dst;
    RibbonPoint* src;
    u32 count;
    u8 alpha;

#if VERSION >= VERSION_JP // the demos keep the ribbons when the minigame stops
    if (g_d_GameSettings.matchUnloaded != 0 || g_Minigame.minigameInactiveInd != 0) {
#else
    if (g_d_GameSettings.matchUnloaded != 0) {
#endif
        removeCurrentDrawingItem();
        memset(&RIBBON_STATE, 0, sizeof(RibbonState));
        return;
    }
    if ((s8)g_Minigame.playerIDWithPowerup[0] == -1 || !RIBBON_STATE.enabled) {
        removeCurrentDrawingItem();
        memset(&RIBBON_STATE, 0, sizeof(RibbonState));
        return;
    }
    if (!g_System.animationsFrozen) {
        RIBBON_STATE.frame++;
        dst = &RIBBON_STATE.history[RIBBON_POINTS - 1];
        for (i = RIBBON_POINTS - 1; i != 0; i--, dst--) {
            alpha = (RIBBON_POINTS - 1 - i) * RIBBON_ALPHA_STEP;
            src = &RIBBON_STATE.history[i - 1];
            memcpy(&dst[0], &src[0], sizeof(RibbonPoint));
            dst[0].color[3] = alpha;
            memcpy(&dst[RIBBON_POINTS], &src[RIBBON_POINTS], sizeof(RibbonPoint));
            dst[RIBBON_POINTS].color[3] = alpha;
            memcpy(&dst[2 * RIBBON_POINTS], &src[2 * RIBBON_POINTS], sizeof(RibbonPoint));
            dst[2 * RIBBON_POINTS].color[3] = alpha;
            memcpy(&dst[3 * RIBBON_POINTS], &src[3 * RIBBON_POINTS], sizeof(RibbonPoint));
            dst[3 * RIBBON_POINTS].color[3] = alpha;
            memcpy(&dst[4 * RIBBON_POINTS], &src[4 * RIBBON_POINTS], sizeof(RibbonPoint));
            dst[4 * RIBBON_POINTS].color[3] = alpha;
            memcpy(&dst[5 * RIBBON_POINTS], &src[5 * RIBBON_POINTS], sizeof(RibbonPoint));
            dst[5 * RIBBON_POINTS].color[3] = alpha;
        }
        if (RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP == 0) {
            RIBBON_STATE.ribbons[0].points[0].colorFrom++;
            if (RIBBON_STATE.ribbons[0].points[0].colorFrom >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[0].points[0].colorFrom -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[0].points[0].colorTo++;
            if (RIBBON_STATE.ribbons[0].points[0].colorTo >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[0].points[0].colorTo -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[1].points[0].colorFrom++;
            if (RIBBON_STATE.ribbons[1].points[0].colorFrom >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[1].points[0].colorFrom -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[1].points[0].colorTo++;
            if (RIBBON_STATE.ribbons[1].points[0].colorTo >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[1].points[0].colorTo -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[2].points[0].colorFrom++;
            if (RIBBON_STATE.ribbons[2].points[0].colorFrom >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[2].points[0].colorFrom -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[2].points[0].colorTo++;
            if (RIBBON_STATE.ribbons[2].points[0].colorTo >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[2].points[0].colorTo -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[3].points[0].colorFrom++;
            if (RIBBON_STATE.ribbons[3].points[0].colorFrom >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[3].points[0].colorFrom -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[3].points[0].colorTo++;
            if (RIBBON_STATE.ribbons[3].points[0].colorTo >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[3].points[0].colorTo -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[4].points[0].colorFrom++;
            if (RIBBON_STATE.ribbons[4].points[0].colorFrom >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[4].points[0].colorFrom -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[4].points[0].colorTo++;
            if (RIBBON_STATE.ribbons[4].points[0].colorTo >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[4].points[0].colorTo -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[5].points[0].colorFrom++;
            if (RIBBON_STATE.ribbons[5].points[0].colorFrom >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[5].points[0].colorFrom -= RIBBON_COLORS;
            }
            RIBBON_STATE.ribbons[5].points[0].colorTo++;
            if (RIBBON_STATE.ribbons[5].points[0].colorTo >= RIBBON_COLORS) {
                RIBBON_STATE.ribbons[5].points[0].colorTo -= RIBBON_COLORS;
            }
        }
        kinoko_setRibbonHead(&RIBBON_STATE.ribbons[0].points[0], RIBBON_BONE_HAND_L, RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP);
        kinoko_setRibbonHead(&RIBBON_STATE.ribbons[1].points[0], RIBBON_BONE_HAND_R, RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP);
        kinoko_setRibbonHead(&RIBBON_STATE.ribbons[2].points[0], RIBBON_BONE_TORSO, RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP);
        kinoko_setRibbonHead(&RIBBON_STATE.ribbons[3].points[0], RIBBON_BONE_HEAD, RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP);
        kinoko_setRibbonHead(&RIBBON_STATE.ribbons[4].points[0], RIBBON_BONE_FOOT_L, RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP);
        kinoko_setRibbonHead(&RIBBON_STATE.ribbons[5].points[0], RIBBON_BONE_FOOT_R, RIBBON_STATE.frame % RIBBON_FRAMES_PER_COLOR_STEP);
    }
    kinoko_buildRibbonEdges(RIBBON_STATE.ribbons[0].points);
    kinoko_buildRibbonEdges(RIBBON_STATE.ribbons[1].points);
    kinoko_buildRibbonEdges(RIBBON_STATE.ribbons[2].points);
    kinoko_buildRibbonEdges(RIBBON_STATE.ribbons[3].points);
    kinoko_buildRibbonEdges(RIBBON_STATE.ribbons[4].points);
    kinoko_buildRibbonEdges(RIBBON_STATE.ribbons[5].points);
    count = 0;
    memset(ribbonQuads, 0, sizeof(ribbonQuads));
    kinoko_queueRibbonQuads(&RIBBON_STATE.ribbons[0], &count);
    kinoko_queueRibbonQuads(&RIBBON_STATE.ribbons[1], &count);
    kinoko_queueRibbonQuads(&RIBBON_STATE.ribbons[2], &count);
    kinoko_queueRibbonQuads(&RIBBON_STATE.ribbons[3], &count);
    kinoko_queueRibbonQuads(&RIBBON_STATE.ribbons[4], &count);
    kinoko_queueRibbonQuads(&RIBBON_STATE.ribbons[5], &count);
    addDrawCallback(1, &ribbonDraw[drawBufferIndex]);
}

// .text:0x00169E70 size:0x20C mapped:0x807A8F04
void kinoko_buildRibbonEdges(RibbonPoint* points) {
    camera_803c639c_s* cam = getCameraByMode(0);
    RibbonPoint* p = points;
    Vec forward;
    Vec prevPos;
    Vec nextPos;
    Vec along;
    Vec side;
    u32 i;

    for (i = 0; i < RIBBON_POINTS; i++, p++) {
        if (p->active) {
            forward.x = cam->view[2][0];
            forward.y = cam->view[2][1];
            forward.z = cam->view[2][2];
            if (!PSVECMag(&forward)) {
                forward.x = 0.0f;
                forward.y = 0.0f;
                forward.z = 1.0f;
            } else {
                PSVECNormalize(&forward, &forward);
            }
            if (i == 0) {
                memcpy(&prevPos, p, sizeof(Vec));
            } else {
                memcpy(&prevPos, EU_VALUE(p, &points[i - 1]), sizeof(Vec));
            }
            if (i == RIBBON_POINTS - 1) {
                memcpy(&nextPos, p, sizeof(Vec));
            } else {
                memcpy(&nextPos, &points[i + 1], sizeof(Vec));
            }
            PSVECSubtract(&prevPos, &nextPos, &along);
            if (!PSVECMag(&along)) {
                along.z = 0.0f;
                along.y = 0.0f;
                along.x = 1.0f;
            }
            PSVECNormalize(&along, &along);
            PSVECCrossProduct(&along, &forward, &side);
            if (!PSVECMag(&side)) {
                side.z = 0.0f;
#if VERSION >= VERSION_JP // the demos point it down
                side.y = 0.0f;
                side.x = -1.0f;
#else
                side.x = 0.0f;
                side.y = -1.0f;
#endif
            }
            PSVECNormalize(&side, &side);
            PSVECScale(&side, -RIBBON_HALF_WIDTH, &p->edgeA);
            PSVECScale(&side, RIBBON_HALF_WIDTH, &p->edgeB);
            PSVECAdd(&p->edgeA, &p->pos, &p->edgeA);
            PSVECAdd(&p->edgeB, &p->pos, &p->edgeB);
        }
    }
}

// .text:0x00169D00 size:0x170 mapped:0x807A8D94
void kinoko_queueRibbonQuads(Ribbon* ribbon, u32* count) {
    u32 i;
    u32 prev;

    for (i = RIBBON_POINTS - 1; i != 0 && *count < RIBBON_QUADS; i--) {
        if (ribbon->points[i].active) {
            prev = i - 1;
            PSVECAdd(&ribbon->points[i].pos, &ribbon->points[prev].pos, &ribbonQuads[*count].center);
            PSVECScale(&ribbonQuads[*count].center, 0.5f, &ribbonQuads[*count].center);
            ribbonQuads[*count].vertices[0].pos = &ribbon->points[prev].edgeA;
            ribbonQuads[*count].vertices[0].color = ribbon->points[prev].color;
            ribbonQuads[*count].vertices[1].pos = &ribbon->points[prev].edgeB;
            ribbonQuads[*count].vertices[1].color = ribbon->points[prev].color;
            ribbonQuads[*count].vertices[2].pos = &ribbon->points[i].edgeB;
            ribbonQuads[*count].vertices[2].color = ribbon->points[i].color;
            ribbonQuads[*count].vertices[3].pos = &ribbon->points[i].edgeA;
            ribbonQuads[*count].vertices[3].color = ribbon->points[i].color;
            ribbonQuads[*count].active = TRUE;
            (*count)++;
        }
    }
}

// .text:0x00169984 size:0x37C mapped:0x807A8A18
void kinoko_drawRibbons(void* node) {
#if VERSION >= VERSION_US
    RibbonDepth tmp;
#else
    s32 tmp;
#endif
    Mtx view;
    Vec center;
    RibbonDepth order[RIBBON_QUADS];
    u32 front;
    u32 back;
    u32 i;
    u32 j;
    RibbonQuad* quad;
    int k;

    PSMTXCopy(getCameraByMode(getCurrentDrawView())->view, view);
    front = 0;
    back = RIBBON_QUADS - 1;
    for (i = 0; i < RIBBON_QUADS; i++) {
        if (!ribbonQuads[i].active) {
            order[back].index = i;
            order[back].z = -1.0f;
            back--;
        } else {
            PSMTXMultVec(view, &ribbonQuads[i].center, &center);
            order[front].z = center.z;
            order[front].index = i;
            front++;
        }
    }
    for (j = 0; j < RIBBON_QUADS - 1; j++) {
        for (i = j + 1; i < RIBBON_QUADS; i++) {
            if (order[j].z > order[i].z) {
#if VERSION >= VERSION_US
                memcpy(&tmp, &order[j], sizeof(RibbonDepth));
                memcpy(&order[j], &order[i], sizeof(RibbonDepth));
                memcpy(&order[i], &tmp, sizeof(RibbonDepth));
#else
                tmp = order[j].index;
                order[j].index = order[i].index;
                order[i].index = tmp;
#endif
            }
        }
    }
    kinoko_setupRibbonGX();
    for (i = 0; i < RIBBON_QUADS; i++) {
        quad = &ribbonQuads[order[i].index];
        if (quad->active) {
            GXBegin(GX_QUADS, GX_VTXFMT0, 4);
            for (k = 0; k < 4; k++) {
                GXPosition3f32(quad->vertices[k].pos->x, quad->vertices[k].pos->y, quad->vertices[k].pos->z);
                GXColor1u32(BE32(*(u32*)quad->vertices[k].color));
            }
            GXEnd();
        }
    }
}

// .text:0x00169804 size:0x180 mapped:0x807A8898
void kinoko_setupRibbonGX(void) {
    GXSetZMode(GX_ENABLE, GX_LEQUAL, GX_DISABLE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXSetCullMode(GX_CULL_BACK);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_CLR_RGBA, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_DISABLE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_DISABLE, GX_TEVPREV);
    GXLoadPosMtxImm(getCameraByMode(getCurrentDrawView())->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(getCameraByMode(getCurrentDrawView())->proj, GX_PERSPECTIVE);
}

// .text:0x00169600 size:0x204 mapped:0x807A8694
void kinoko_initPulseTextures(void) {
    u32 offset;
    u32 x;
    u32 y;
    u32 i;
    u32 j;

    for (i = 0; i < PULSE_TEX_DIM; i++) {
        for (j = 0; j < PULSE_TEX_DIM; j++) {
            offset = getTiledTexelOffset(j, i, PULSE_TEX_DIM, PULSE_TEX_DIM);
            if (offset < 32) {
                texA[offset + 2] = 0xFF;
                texA[offset] = 0xFF;
                texA[offset + 3] = 0x9B;
                texA[offset + 1] = 0x9B;
            } else {
                texA[offset + 2] = 0;
                texA[offset] = 0;
                texA[offset + 3] = 0xFF;
                texA[offset + 1] = 0xFF;
            }
        }
    }
    for (y = 0; y < PULSE_TEX_DIM; y++) {
        for (x = 0; x < PULSE_TEX_DIM; x++) {
            offset = getTiledTexelOffset(x, y, PULSE_TEX_DIM, PULSE_TEX_DIM);
            if (offset < 32) {
                texB[offset + 2] = 0xFF;
                texB[offset] = 0xFF;
                texB[offset + 3] = 0;
                texB[offset + 1] = 0;
            } else {
                texB[offset + 2] = 0x9B;
                texB[offset] = 0x9B;
                texB[offset + 3] = 0xFF;
                texB[offset + 1] = 0xFF;
            }
        }
    }
    GXInitTexObj(&texObjA, texA, PULSE_TEX_DIM, PULSE_TEX_DIM, GX_TF_RGBA8, GX_REPEAT, GX_REPEAT, GX_DISABLE);
    GXInitTexObjLOD(&texObjA, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_DISABLE, GX_DISABLE, GX_ANISO_1);
    GXInitTexObj(&texObjB, texB, PULSE_TEX_DIM, PULSE_TEX_DIM, GX_TF_RGBA8, GX_REPEAT, GX_REPEAT, GX_DISABLE);
    GXInitTexObjLOD(&texObjB, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_DISABLE, GX_DISABLE, GX_ANISO_1);
    pulseStep = -1;
    pulseFrame = 0;
}

// .text:0x001695A4 size:0x5C mapped:0x807A8638
void kinoko_startPulseGlow(s8 playerSlot, u8 alt) {
    if (!alt) {
        curTex = texA;
        curTexObj = &texObjA;
    } else {
        curTex = texB;
        curTexObj = &texObjB;
    }
    setActorTevCallback(playerSlot, (u32)kinoko_pulseTevCallback);
}

// .text:0x001695A0 size:0x4 mapped:0x807A8634
void fn_3_1695A0(void) {
    return;
}

// .text:0x0016943C size:0x164 mapped:0x807A84D0
void kinoko_updatePulseTexture(void) {
    int value;
    int i;

    pulseFrame += !g_System.animationsFrozen;
    if ((pulseFrame & 1) == 0) {
        value = curTex[getTiledTexelOffset(0, 0, PULSE_TEX_DIM, PULSE_TEX_DIM)];
        value += pulseStep * 2;
        if (value > 255) {
            value = 255;
        } else if (value < 0) {
            value = 0;
        }
        for (i = 0; i < 32; i += 2) {
            curTex[i] = value;
        }
        DCFlushRange(curTex, 4);
        if (value + pulseStep * 2 > 255 || value + pulseStep * 2 < 0) {
            pulseStep *= -1;
        }
    }
}

// .text:0x0016917C size:0x2C0 mapped:0x807A8210
void kinoko_pulseTevCallback(void* model, GXTevStageID* stage, GXTexCoordID* coord, GXTexMapID* map, s8* nStages, s8* nCoords, Mtx camera) {
    kinoko_updatePulseTexture();
    GXLoadTexObj(curTexObj, *map);
    GXSetTexCoordGen2(*coord, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_DISABLE, GX_PTIDENTITY);
    GXSetTevOrder(*stage, *coord, *map, GX_COLOR_NULL);
    if (curTex == texA) {
        GXSetTevColorIn(*stage, GX_CC_CPREV, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO);
        GXSetTevColorOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
        GXSetTevAlphaIn(*stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
    } else {
        GXSetTevColorIn(*stage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_TEXA, GX_CC_CPREV);
        GXSetTevColorOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
        GXSetTevAlphaIn(*stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(*stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE, GX_TEVPREV);
    }
    (*stage)++;
    (*coord)++;
    (*map)++;
    (*nStages)++;
    (*nCoords)++;
}
