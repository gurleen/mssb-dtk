#include "main/graphics/sprt.h"
#include "Dolphin/gd/GDTexture.h"
#include "Dolphin/mtx.h"
#include "Dolphin/os.h"
#include "main/graphics/graphic.h"
#include "string.h"
#include "mem.h"

typedef struct SpriteBufEntry SpriteBufEntry;

struct SpriteBufEntry {
    /*0x00*/ s32 mode;
    /*0x04*/ void (*fn)(SpriteBufEntry* entry);
    /*0x08*/ GDCurrentDL* rec;
#if VERSION < VERSION_JP // the demos note here which layer is number 5; nothing reads it
    /*0x0C*/ u8 isLayer5;
#endif
};

typedef struct SpriteProjection {
    /*0x00*/ f32 type;
    /*0x04*/ f32 p[6];
} SpriteProjection; // size: 0x1C

typedef struct SpriteRenderState {
    /*0x00*/ Mtx mtx;
    /*0x30*/ SpriteProjection projection;
    /*0x4C*/ SpriteTexObj* tex[7];
    /*0x68*/ u16 lastUse[8];
    /*0x78*/ u32 zModeReg; // last GX z-mode BP register value written (register id 0x40 in the top byte)
    /*0x7C*/ u32 savedZModeReg;
    /*0x80*/ s32 lastPrimitive;
    /*0x84*/ u16 serial;
    /*0x86*/ u16 width;
    /*0x88*/ u16 height;
    /*0x8A*/ u8 renderingMode; // SPRITE_BLEND_x
    /*0x8B*/ u8 textured;
    /*0x8C*/ u8 disableAlphaTest;
    /*0x8D*/ u8 alphaMode;
} SpriteRenderState;

extern void drawSpriteLayer(SpriteBufEntry* entry);
extern s32 loadSpriteTexture(SpriteTexObj* tex, s32 id, u32 width, u32 height);
void setSpriteAlphaTestDisabled(u8 value);
void selectSpriteRenderState(s32 idx);
void setCurrentSpriteProjection(Mtx44 m, GXProjectionType type);
static void setSpriteProjection(SpriteProjection* proj, Mtx44 m, s32 type);

#define SPRITE_LAYER_COUNT 24
static GDCurrentDL spriteDisplayLists[2][SPRITE_LAYER_COUNT];
static SpriteRenderState previousSpriteStates[SPRITE_LAYER_COUNT];
static SpriteRenderState spriteStates[SPRITE_LAYER_COUNT];
static u8 lbl_802FEBB8[0x40];
static SpriteProjection spriteProjections[SPRITE_LAYER_COUNT];
static u32 spriteLayerDrawPhases[SPRITE_LAYER_COUNT];

/* The vertices drawColoredSpriteFan draws. Not static: this one is a common symbol (-common on). */
SpriteVertex spriteFanVertices[510];


/* ---- sdata / sbss / data / rodata owned by this unit ---- */

/* BP commands for the TEV texture order: texture map 0 is the white texture, map 1 the sprite's own. */
u8 spriteTevOrderWhite[8] = {GX_CMD_LOAD_BP_REG, GX_BP_REG_RAS1_TREF0, 0x3B, 0xF0, 0x40};
u8 spriteTevOrderTextured[8] = {GX_CMD_LOAD_BP_REG, GX_BP_REG_RAS1_TREF0, 0x3B, 0xF0, 0x41};
s32 spriteScissorWidth = 640;
s32 spriteScissorHeight = 480;
s32 spriteLayerCount = 1;
SpriteRenderState* currentSpriteRenderState = spriteStates;
SpriteRenderState* previousSpriteState = previousSpriteStates;
s32 spriteReallocGranularity = 1024;
SpriteProjection* currentSpriteProjection[2] = {spriteProjections, NULL};

GDCurrentDL* activeSpriteLists;
s32 spriteHalfBufferSize;
u32* spriteLayerSizes[2];
s32 currentSpriteLayer;
s32 spriteScissorY;
s32 spriteScissorX;
s32 spriteTexCoordShift;
s32 spriteBufferIndex;
GDCurrentDL* currentSpriteList;

SpriteBufEntry spriteLayerCallbacks[2][SPRITE_LAYER_COUNT] = {
    {{0, drawSpriteLayer, 0}},
    {{0, drawSpriteLayer, 0}},
};
u32 spriteWhiteTexture[8] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
s16 spriteQuadTexCoords[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };
Mtx44 spriteScreenOrtho = {
    { 0.003125f, 0.0f, 0.0f, -1.0f },
    { 0.0f, -0.004464286f, 0.0f, 1.0f },
    { 0.0f, 0.0f, -0.000000059604645f, -1.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
};
SpriteVertex spriteFullScreenQuad[4] = {
    { { 0.0f, 0.0f, -16777215.0f }, 0, 0, 0 },
    { { 0.0f, 448.0f, -16777215.0f }, 0, 0, 1 },
    { { 640.0f, 448.0f, -16777215.0f }, 0, 1, 1 },
    { { 640.0f, 0.0f, -16777215.0f }, 0, 1, 0 },
};

/* ---- helpers ---- */

/* The BP command that sets the z mode. */
#define Z_MODE_REG(compareEnable, func, updateEnable) \
    ((compareEnable) | ((func) << 1) | ((updateEnable) << 4) | (GX_BP_REG_ZMODE << 24))
#define Z_MODE_TEST_OFF Z_MODE_REG(GX_TRUE, GX_LESS, GX_TRUE)

static inline s32 spriteListSize(u32* sizes, s32 i, s32 size) {
    if (sizes != NULL) {
        return sizes[i];
    }
    return size;
}

static inline void spriteReserve(s32 size) {
    size -= currentSpriteList->end - currentSpriteList->pDisplayListData;
    if (size > 0) {
        if (AllocateSprite(currentSpriteLayer, size) > 0) {
            OSPanic("sprt.c", 415, "SPRITE BUFFER OVERFLOW\n");
        }
    }
}

/* DrawSprite tests the first vertex colour and the quad's corner positions, then carries on the same way whatever
 * the result. The colour check merges the state changes into the dirty flag on both paths; the corner check returns
 * the vertex count it was given on both paths. */
static inline void spriteCheckColor(s32* dirty, s32 changed, SpriteVertex* v) {
    if (v[0].color == 0) {
        *dirty |= changed;
    } else {
        *dirty |= changed;
    }
}

static inline s32 spriteCheckCorners(s32 count, SpriteVertex* v) {
    if ((v[0].pos.x == 0.0f && v[0].pos.y == 0.0f) || (v[1].pos.x == 0.0f && v[1].pos.y == 0.0f) ||
        (v[2].pos.x == 0.0f && v[2].pos.y == 0.0f) || v[3].pos.x == 0.0f) {
        return count;
    }
    return count;
}

/* ---- functions ---- */

void initSpriteSystem(u8* buf, s32 size, Mtx44 proj, s32 projType, s32 count, u32* handles, u32* sizes) {
    s32 n;
    s32 i;
    u8* front;
    u8* back;

    spriteLayerCount = count;
    spriteHalfBufferSize = size / 2;
    memcpy(spriteLayerDrawPhases, handles, count * sizeof(u32));
    size /= 2;
    front = buf;
    back = buf + size;
    size /= count;
    for (i = 0; i < count; i++) {
        n = spriteListSize(sizes, i, size);
        GDInitGDLObj(&spriteDisplayLists[0][i], front, n);
        GDInitGDLObj(&spriteDisplayLists[1][i], back, n);
        setSpriteProjection(&currentSpriteProjection[0][i], proj, projType);
        front += n;
        back += n;
    }
    activeSpriteLists = spriteDisplayLists[spriteBufferIndex];
    selectSpriteRenderState(spriteLayerCount);
    currentSpriteList->end = activeSpriteLists[0].begin + spriteHalfBufferSize;
    while (currentSpriteLayer != 0) {
        currentSpriteLayer--;
        currentSpriteList--;
        currentSpriteRenderState--;
        previousSpriteState--;
        currentSpriteProjection[0]--;
        memset(currentSpriteRenderState, 0, sizeof(SpriteRenderState));
        PSMTXIdentity(currentSpriteRenderState->mtx);
        memcpy(&currentSpriteRenderState->projection, currentSpriteProjection[0], sizeof(SpriteProjection));
        currentSpriteRenderState->renderingMode = SPRITE_BLEND_ALPHA;
        currentSpriteRenderState->lastPrimitive = -1;
        memcpy(previousSpriteState, currentSpriteRenderState, sizeof(SpriteRenderState));
    }
    spriteLayerSizes[1] = NULL;
    spriteLayerSizes[0] = NULL;
}

void setCurrentSpriteProjection(Mtx44 m, GXProjectionType type) {
    setSpriteProjection(&currentSpriteRenderState->projection, m, type);
}

void setSpriteTexCoordShift(s32 shift) {
    s16 one;

    if (shift >= 0 && shift <= 14) {
        one = 1 << shift;
        spriteTexCoordShift = shift;
        spriteQuadTexCoords[3][0] = one;
        spriteQuadTexCoords[2][1] = one;
        spriteQuadTexCoords[2][0] = one;
        spriteQuadTexCoords[1][1] = one;
    }
}

void flushSpriteLayers(void) {
    s32 i;
    u32 len;

    if (currentSpriteList != NULL) {
        currentSpriteList = activeSpriteLists;
        for (i = 0; i < spriteLayerCount; i++) {
            len = currentSpriteList->pDisplayListData - currentSpriteList->begin;
            if (len != 0) {
                while (len & 31) {
                    len++;
                    *currentSpriteList->pDisplayListData = 0;
                    currentSpriteList->pDisplayListData++;
                }
                DCStoreRangeNoSync(currentSpriteList->begin, len);
                spriteLayerCallbacks[spriteBufferIndex][i].rec = currentSpriteList;
                spriteLayerCallbacks[spriteBufferIndex][i].fn = drawSpriteLayer;
#if VERSION < VERSION_JP // the demos note which layer is number 5; nothing reads it
                spriteLayerCallbacks[spriteBufferIndex][i].isLayer5 = i == 5;
#endif
                addDrawCallback(spriteLayerDrawPhases[i], (void*)&spriteLayerCallbacks[spriteBufferIndex][i]);
            }
            currentSpriteList++;
        }
        spriteBufferIndex ^= 1;
        activeSpriteLists = spriteDisplayLists[spriteBufferIndex];
        selectSpriteRenderState(spriteLayerCount);
        currentSpriteList->end = activeSpriteLists[0].begin + spriteHalfBufferSize;
        while (currentSpriteLayer != 0) {
            currentSpriteLayer--;
            currentSpriteList--;
            currentSpriteRenderState--;
            previousSpriteState--;
            currentSpriteProjection[0]--;
            memset(currentSpriteRenderState, 0, sizeof(SpriteRenderState));
            PSMTXIdentity(currentSpriteRenderState->mtx);
            memcpy(&currentSpriteRenderState->projection, currentSpriteProjection[0], sizeof(SpriteProjection));
            currentSpriteRenderState->renderingMode = SPRITE_BLEND_ALPHA;
            currentSpriteRenderState->lastPrimitive = -1;
            memcpy(previousSpriteState, currentSpriteRenderState, sizeof(SpriteRenderState));
            if (spriteLayerSizes[spriteBufferIndex] != NULL) {
                currentSpriteList->length = spriteLayerSizes[spriteBufferIndex][currentSpriteLayer];
                currentSpriteList->begin = currentSpriteList->end - currentSpriteList->length;
                if (currentSpriteLayer != 0) {
                    currentSpriteList[-1].end = currentSpriteList->begin;
                }
            }
            currentSpriteList->pDisplayListData = currentSpriteList->begin;
        }
        spriteLayerSizes[spriteBufferIndex] = NULL;
    }
}

void selectSpriteRenderState(s32 idx) {
    currentSpriteLayer = idx;
    currentSpriteRenderState = &spriteStates[idx];
    previousSpriteState = &spriteStates[idx] + SPRITE_LAYER_COUNT; // previousSpriteStates, which follows in memory
    currentSpriteProjection[0] = &spriteProjections[idx];
    currentSpriteList = &activeSpriteLists[idx];
}

void drawSpriteLayer(SpriteBufEntry* layer) {
    GDCurrentDL* dl = layer->rec;
#if VERSION >= VERSION_US
    GXColor fogColor;
#endif
    GXTexObj texObj;
    Mtx identity;

    GXSetScissor(spriteScissorX, spriteScissorY, spriteScissorWidth, spriteScissorHeight);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetZCompLoc(GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetCullMode(GX_CULL_NONE);
#if VERSION >= VERSION_US
    /* GXSetFog sends only the high 24 bits to the BP fog color register. */
    fogColor.r = fogColor.g = fogColor.b = 0;
    GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fogColor);
#else
    SetFogNone();
#endif
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, spriteTexCoordShift);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXInitTexObj(&texObj, spriteWhiteTexture, 4, 4, GX_TF_RGB5A3, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&texObj, GX_TEXMAP0);
    GXLoadTexObj(&texObj, GX_TEXMAP1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetNumIndStages(0);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetProjectionv((f32*)currentSpriteProjection[0]);
    PSMTXIdentity(identity);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXCallDisplayList(dl->begin, dl->pDisplayListData - dl->begin);
}

void setSpriteScissor(s32 x, s32 y, s32 width, s32 height) {
    spriteScissorX = x;
    spriteScissorY = y;
    spriteScissorWidth = width;
    spriteScissorHeight = height;
}

void setSpriteZPreset(int mode) {
    if (mode == SPRITE_Z_PRESET_LESS) {
        u32 prev = currentSpriteRenderState->zModeReg;

        if (setSpriteZMode(GX_TRUE, GX_LESS, GX_TRUE)) {
            currentSpriteRenderState->savedZModeReg = prev;
        }
    } else if (mode != SPRITE_Z_PRESET_NO_TEST) {
        setSpriteZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    } else {
        setSpriteZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    }
}

BOOL setSpriteZMode(GXBool compareEnable, GXCompare func, GXBool updateEnable) {
    u32 reg = Z_MODE_REG(compareEnable, func, updateEnable);

    if (currentSpriteRenderState->zModeReg == reg) {
        return FALSE;
    }
    currentSpriteRenderState->zModeReg = reg;
    return TRUE;
}

void setTextRenderingMode(s32 mode) {
    currentSpriteRenderState->renderingMode = mode;
}

s32 loadSpriteTexture(SpriteTexObj* tex, s32 idArg, u32 width, u32 height) {
    u16 v;
    u32 map;
    u32 tmem;
    s32 dirty;
    u32 blocks;
    s32 wrapS;
    s32 wrapT;
    u16 bits;
    u32 id;

    id = idArg;
    map = id + 1;
    currentSpriteRenderState->lastUse[id] = currentSpriteRenderState->serial;
    dirty = FALSE;
    currentSpriteRenderState->serial++;
    if (currentSpriteRenderState->tex[id] != tex) {
        currentSpriteRenderState->tex[id] = tex;
        spriteReserve(((tex->tlut != 0) * 7 + 4) * 5);
        if (tex->tlut != 0) {
            blocks = 1;
            while (blocks * 16 < tex->tlutCount) {
                blocks *= 2;
            }
            tmem = (id << 13) + 0xC0000;
            GDLoadTlut(tex->tlut, tmem, blocks);
            GDSetTexTlut(map, tmem, tex->tlutFormat);
        }
        wrapS = tex->wrapS;
        if (wrapS != GX_CLAMP) {
            v = tex->width;
            bits = 0;
            while (v != 0) {
                bits += v & 1;
                v >>= 1;
            }
            if (bits > 1) {
                wrapS = GX_CLAMP;
            }
        }
        wrapT = tex->wrapT;
        if (wrapT != GX_CLAMP) {
            v = tex->height;
            bits = 0;
            while (v != 0) {
                bits += v & 1;
                v >>= 1;
            }
            if (bits > 1) {
                wrapT = GX_CLAMP;
            }
        }
        GDSetTexLookupMode(map, wrapS, wrapT, tex->minFilter, tex->magFilter, tex->minLod, tex->maxLod, tex->lodBias, 0, 0, 0);
        GDSetTexImgAttr(map, tex->width, tex->height, tex->format);
        GDSetTexImgPtr(map, tex->image);
        dirty = TRUE;
    }
    if (currentSpriteRenderState->width != width || currentSpriteRenderState->height != height) {
        currentSpriteRenderState->width = width;
        currentSpriteRenderState->height = height;
        spriteReserve(15);
        GDSetTexCoordScale2(id, width, 0, 0, height, 0, 0);
        dirty = TRUE;
    }
    return dirty;
}

/* Copies for the display list, which is big-endian like the lists in the game's files. */
#ifndef LITTLE_ENDIAN_CPU
#define COPY_SPRITE_WORDS(dest, src, size) memcpy(dest, src, size)
#define COPY_SPRITE_VERTICES(dest, src, size) memcpy(dest, src, size)
#else
static void copySpriteWords(u8* dest, const void* src, s32 size) {
    u32 word;

    for (; size >= (s32)sizeof(word); size -= sizeof(word)) {
        memcpy(&word, src, sizeof(word));
        word = BE32(word);
        memcpy(dest, &word, sizeof(word));
        dest += sizeof(word);
        src = (const u8*)src + sizeof(word);
    }
}

static void copySpriteVertices(u8* dest, const void* src, s32 size) {
    SpriteVertex vertex;

    for (; size > 0; size -= sizeof(vertex)) {
        memcpy(&vertex, src, sizeof(vertex));
        copySpriteWords((u8*)&vertex, &vertex, OFFSET_OF(SpriteVertex, s));
        vertex.s = BE16(vertex.s);
        vertex.t = BE16(vertex.t);
        memcpy(dest, &vertex, sizeof(vertex));
        dest += sizeof(vertex);
        src = (const u8*)src + sizeof(vertex);
    }
}
#define COPY_SPRITE_WORDS(dest, src, size) copySpriteWords(dest, src, size)
#define COPY_SPRITE_VERTICES(dest, src, size) copySpriteVertices(dest, src, size)
#endif

/* Writers for the current display list. The caller has reserved the space. */
static inline void writeSpriteWord(u32 value) {
    *(u32*)currentSpriteList->pDisplayListData = BE32(value);
    currentSpriteList->pDisplayListData += 4;
}

/* Header of a transform register load: `count` words from `reg` on follow. */
static inline void writeSpriteXFHeader(u16 count, u16 reg) {
    currentSpriteList->pDisplayListData[0] = GX_CMD_LOAD_XF_REG;
    *(u16*)(currentSpriteList->pDisplayListData + 1) = BE16(count - 1);
    *(u16*)(currentSpriteList->pDisplayListData + 3) = BE16(reg);
    currentSpriteList->pDisplayListData += 5;
}

/* A macro: as an inline function it does not match. */
#define WRITE_SPRITE_BP_REG(reg)                                      \
    currentSpriteList->pDisplayListData[0] = GX_CMD_LOAD_BP_REG;      \
    *(u32*)(currentSpriteList->pDisplayListData + 1) = BE32(reg);     \
    currentSpriteList->pDisplayListData += 5

static inline s32 updateSpriteProjection(void) {
    if (memcmp(&previousSpriteState->projection, &currentSpriteRenderState->projection, sizeof(SpriteProjection)) != 0) {
        memcpy(&previousSpriteState->projection, &currentSpriteRenderState->projection, sizeof(SpriteProjection));
        spriteReserve(5 + sizeof(SpriteProjection));
        writeSpriteXFHeader(7, GX_XF_REG_PROJECTIONA);
        writeSpriteWord(*(u32*)&currentSpriteRenderState->projection.p[0]);
        writeSpriteWord(*(u32*)&currentSpriteRenderState->projection.p[1]);
        writeSpriteWord(*(u32*)&currentSpriteRenderState->projection.p[2]);
        writeSpriteWord(*(u32*)&currentSpriteRenderState->projection.p[3]);
        writeSpriteWord(*(u32*)&currentSpriteRenderState->projection.p[4]);
        writeSpriteWord(*(u32*)&currentSpriteRenderState->projection.p[5]);
        writeSpriteWord(currentSpriteRenderState->projection.type);
        return 1;
    }
    return 0;
}

static inline s32 updateSpriteView(void) {
    if (memcmp(previousSpriteState->mtx, currentSpriteRenderState->mtx, sizeof(Mtx)) != 0) {
#if VERSION < VERSION_JP // the demos report a matrix change of layer 5
        if (currentSpriteLayer == 5) {
            OSReport("Set Cam Mtx for SP_PRI_0\n");
        }
#endif
        PSMTXCopy(currentSpriteRenderState->mtx, previousSpriteState->mtx);
        spriteReserve(5 + sizeof(Mtx));
        writeSpriteXFHeader(12, 0); // position matrix 0
        COPY_SPRITE_WORDS(currentSpriteList->pDisplayListData, currentSpriteRenderState->mtx, sizeof(Mtx));
        currentSpriteList->pDisplayListData += sizeof(Mtx);
        return 1;
    }
    return 0;
}

static inline s32 updateSpriteBlend(void) {
    if (previousSpriteState->renderingMode != currentSpriteRenderState->renderingMode) {
        previousSpriteState->renderingMode = currentSpriteRenderState->renderingMode;
        spriteReserve(10);
        __GDCurrentDL = currentSpriteList;
        switch (currentSpriteRenderState->renderingMode) {
        case SPRITE_BLEND_NONE:
            GDSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_CLEAR);
            break;
        case SPRITE_BLEND_ALPHA:
            GDSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        case SPRITE_BLEND_DST_ALPHA:
            GDSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_DSTALPHA, GX_LO_CLEAR);
            break;
        case SPRITE_BLEND_SUBTRACT:
            GDSetBlendMode(GX_BM_SUBTRACT, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            break;
        }
        return 1;
    }
    return 0;
}

/* SpriteRenderState.alphaMode: the alpha test is either the normal GREATER test or off.
 * SPRITE_ALPHA_TEST_ON (0): GDSetAlphaCompare(GX_GREATER, ...) and the render state's own z mode.
 * SPRITE_ALPHA_TEST_OFF (2): GDSetAlphaCompare(GX_ALWAYS, ...) and Z_MODE_TEST_OFF. Any value but ON counts as off,
 * so the value 2 is kept as it is. */
enum {
    SPRITE_ALPHA_TEST_ON = 0,
    SPRITE_ALPHA_TEST_OFF = 2,
};

static inline s32 updateSpriteAlphaCompare(void) {
    s32 mode = SPRITE_ALPHA_TEST_ON;

    if (currentSpriteRenderState->disableAlphaTest != 0) {
        mode = SPRITE_ALPHA_TEST_OFF;
    }
    if (previousSpriteState->alphaMode == mode) {
        return 0;
    }
    previousSpriteState->alphaMode = mode;
    if (mode != SPRITE_ALPHA_TEST_ON) {
        if (previousSpriteState->zModeReg != Z_MODE_TEST_OFF) {
            previousSpriteState->zModeReg = Z_MODE_TEST_OFF;
            spriteReserve(5);
            WRITE_SPRITE_BP_REG(Z_MODE_TEST_OFF);
        }
        spriteReserve(5);
        __GDCurrentDL = currentSpriteList;
        GDSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
        __GDCurrentDL = NULL;
    } else {
        if (previousSpriteState->zModeReg != currentSpriteRenderState->zModeReg) {
            previousSpriteState->zModeReg = currentSpriteRenderState->zModeReg;
            spriteReserve(5);
            WRITE_SPRITE_BP_REG(currentSpriteRenderState->zModeReg);
        }
        spriteReserve(5);
        __GDCurrentDL = currentSpriteList;
        GDSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
        __GDCurrentDL = NULL;
    }
    return 1;
}

static inline s32 updateSpriteZMode(void) {
    if (previousSpriteState->zModeReg != currentSpriteRenderState->zModeReg) {
        previousSpriteState->zModeReg = currentSpriteRenderState->zModeReg;
        spriteReserve(5);
        WRITE_SPRITE_BP_REG(previousSpriteState->zModeReg);
        return 1;
    }
    return 0;
}

void DrawSprite(u32 prim, void* verts, s32 count, void* tex, u32 width, u32 height) {
    s32 dirty;
    s32 changed;
    u8* cmd;
    u8* hdr;
    u8* newHdr;
    u16 n;
    s32 size;

    dirty = FALSE;
    if (tex != NULL) {
        __GDCurrentDL = currentSpriteList;
        dirty = loadSpriteTexture(tex, 0, width, height);
        __GDCurrentDL = NULL;
    }
    dirty |= updateSpriteProjection();
    dirty |= updateSpriteView();
    dirty |= updateSpriteBlend();
    changed = updateSpriteAlphaCompare();
    if (changed == 0) {
        changed = updateSpriteZMode();
    }
    spriteCheckColor(&dirty, changed, verts);
    count = spriteCheckCorners(count, verts);
    if ((currentSpriteRenderState->textured == 1) == !tex) {
        cmd = spriteTevOrderTextured;
        if (tex == NULL) {
            cmd = spriteTevOrderWhite;
        }
        spriteReserve(5);
        memcpy(currentSpriteList->pDisplayListData, cmd, 5);
        dirty = TRUE;
        currentSpriteList->pDisplayListData += 5;
        currentSpriteRenderState->textured = tex != NULL;
    }
    if (currentSpriteRenderState->lastPrimitive >= 0 && dirty == 0) {
        hdr = currentSpriteList->begin + currentSpriteRenderState->lastPrimitive;
        n = BE16(*(u16*)(hdr + 1));
        size = n * sizeof(SpriteVertex) + 3;
        if (hdr[0] == GX_QUADS && (s32)prim == GX_QUADS && currentSpriteList->pDisplayListData == hdr + size &&
            n < 0xFFFF - count) {
            size = count * sizeof(SpriteVertex);
            spriteReserve(size);
            newHdr = currentSpriteList->begin + currentSpriteRenderState->lastPrimitive;
            COPY_SPRITE_VERTICES(currentSpriteList->pDisplayListData, verts, size);
            currentSpriteList->pDisplayListData += size;
            *(u16*)(newHdr + 1) = BE16(BE16(*(u16*)(newHdr + 1)) + count);
            return;
        }
    }
    size = count * sizeof(SpriteVertex);
    currentSpriteRenderState->lastPrimitive = currentSpriteList->pDisplayListData - currentSpriteList->begin;
    spriteReserve(size + 3);
    currentSpriteList->pDisplayListData[0] = prim;
    *(u16*)(currentSpriteList->pDisplayListData + 1) = BE16(count);
    currentSpriteList->pDisplayListData += 3;
    COPY_SPRITE_VERTICES(currentSpriteList->pDisplayListData, verts, size);
    currentSpriteList->pDisplayListData += size;
}

void drawTexturedSpriteQuad(Vec* pos, u32 color, SpriteTexObj* tex) {
    SpriteVertex verts[4];
    s32 i;

    for (i = 0; i < 4; i++) {
        memcpy(&verts[i].pos, &pos[i], sizeof(Vec));
        verts[i].color = color;
        memcpy(&verts[i].s, spriteQuadTexCoords[i], sizeof(spriteQuadTexCoords[i]));
    }
    DrawSprite(GX_QUADS, verts, 4, tex, tex->width, tex->height);
}

void drawColoredSpriteFan(Vec* pos, u32* colors, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        memcpy(&spriteFanVertices[i].pos, &pos[i], sizeof(Vec));
        spriteFanVertices[i].color = colors[i];
        memcpy(&spriteFanVertices[i].s, spriteQuadTexCoords[0], sizeof(spriteQuadTexCoords[0]));
    }
    DrawSprite(GX_TRIANGLEFAN, spriteFanVertices, count, NULL, 0, 0);
}

void drawSpriteQuad(void* vtx) {
    DrawSprite(GX_QUADS, vtx, 4, NULL, 0, 0);
}

void DrawSprite_TexObj(void* vtx, void* texObj) {
    DrawSprite(GX_QUADS, vtx, 4, texObj, ((SpriteTexObj*)texObj)->width, ((SpriteTexObj*)texObj)->height);
}

void renderSprite(void* vtx, void* tex, u32 sMax, u32 tMax) {
    DrawSprite(GX_QUADS, vtx, 4, tex, sMax, tMax);
}

void drawSpriteFan(void* vtx, s32 count) {
    DrawSprite(GX_TRIANGLEFAN, vtx, count, NULL, 0, 0);
}

void DrawNullSprite(void* vtx, s32 count) {
    DrawSprite(GX_TRIANGLESTRIP, vtx, count, NULL, 0, 0);
}

/* Store a projection matrix in the form GXSetProjectionv reads.
 * This helper is inferred: the DOL holds only inlined copies, in clearSpriteLayerZ, setCurrentSpriteProjection and initSpriteSystem. Its place
 * between DrawSprite and clearSpriteLayerZ puts the int-to-float constant in the right slot of .sdata2. */
static void setSpriteProjection(SpriteProjection* proj, Mtx44 m, s32 type) {
    s32 col = (type == GX_ORTHOGRAPHIC) ? 3 : 2;

    proj->type = type;
    proj->p[0] = m[0][0];
    proj->p[1] = m[0][col];
    proj->p[2] = m[1][1];
    proj->p[3] = m[1][col];
    proj->p[4] = m[2][2];
    proj->p[5] = m[2][3];
}

void clearSpriteLayerZ(void) {
    SpriteProjection savedProjection;
    u8 savedMode;
    u32 savedZMode;
    s16 one;

    memcpy(&savedProjection, &previousSpriteState->projection, sizeof(SpriteProjection));
    savedZMode = previousSpriteState->zModeReg;
    savedMode = previousSpriteState->disableAlphaTest;
    one = 1 << spriteTexCoordShift;
    spriteFullScreenQuad[3].s = one;
    spriteFullScreenQuad[2].s = one;
    spriteFullScreenQuad[2].t = one;
    spriteFullScreenQuad[1].t = one;
    setCurrentSpriteProjection(spriteScreenOrtho, GX_ORTHOGRAPHIC);
    setSpriteAlphaTestDisabled(1);
    setSpriteZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    DrawSprite(GX_QUADS, spriteFullScreenQuad, 4, NULL, 0, 0);
    memcpy(&currentSpriteRenderState->projection, &savedProjection, sizeof(SpriteProjection));
    currentSpriteRenderState->disableAlphaTest = savedMode;
    currentSpriteRenderState->zModeReg = savedZMode;
}

void setSpriteAlphaTestDisabled(u8 value) {
    currentSpriteRenderState->disableAlphaTest = value;
}

/* Makes room for `size` more bytes in a layer's display list, taking free space from the lists before and after
 * it and moving those between. Returns the bytes it could not find. */
s32 AllocateSprite(s32 indexArg, s32 size) {
    s32 amount;
    s32 i;
    u8* src;
    u8* dst;
    s32 lo;
    s32 hi;
    s32 moved;
    s32 last;
    u8* flushStart;
    s32 index = indexArg;
    s32 avail;
    u8* flushEnd;
    s32 need;

    if (size <= 0) {
        return 0;
    }
    if (size < spriteReallocGranularity) {
        size = spriteReallocGranularity * ((spriteReallocGranularity - 1 + size) / spriteReallocGranularity);
    } else {
        size = (size + 31) / 32 * 32;
    }
    need = size;
    last = spriteLayerCount - 1;
    lo = index;
    hi = index;
    flushEnd = activeSpriteLists[0].begin;
    flushStart = activeSpriteLists[last].end;
    do {
        lo -= lo > 0;
        avail = activeSpriteLists[lo].length - ((activeSpriteLists[lo].pDisplayListData - activeSpriteLists[lo].begin + 31) & ~31);
        amount = (lo != index) * (need <= avail ? need : avail);
        if (amount != 0) {
            activeSpriteLists[lo].length -= amount;
            activeSpriteLists[lo].end -= amount;
            src = activeSpriteLists[lo + 1].begin;
            moved = 0;
            i = lo;
            do {
                i++;
                moved += activeSpriteLists[i].length;
                activeSpriteLists[i].begin -= amount;
                activeSpriteLists[i].end -= amount;
                activeSpriteLists[i].pDisplayListData -= amount;
            } while (i < index);
            if (moved != 0) {
                dst = src - amount;
                memmove(dst, src, moved);
                if (flushStart > dst) {
                    flushStart = dst;
                }
                if (flushEnd < src) {
                    flushEnd = src;
                }
            }
            need -= amount;
            activeSpriteLists[index].length += amount;
            activeSpriteLists[index].end += amount;
        }
        hi += hi < last;
        avail = activeSpriteLists[hi].length - ((activeSpriteLists[hi].pDisplayListData - activeSpriteLists[hi].begin + 31) & ~31);
        amount = (hi != index) * (need <= avail ? need : avail);
        if (amount != 0) {
            activeSpriteLists[hi].length -= amount;
            activeSpriteLists[hi].end -= amount;
            src = activeSpriteLists[index + 1].begin;
            moved = 0;
            for (i = index + 1; i <= hi; i++) {
                moved += activeSpriteLists[i].length;
                activeSpriteLists[i].begin += amount;
                activeSpriteLists[i].end += amount;
                activeSpriteLists[i].pDisplayListData += amount;
            }
            if (moved != 0) {
                dst = src + amount;
                memmove(dst, src, moved);
                if (flushEnd < dst) {
                    flushEnd = dst;
                }
                if (flushStart > src) {
                    flushStart = src;
                }
            }
            need -= amount;
            activeSpriteLists[index].length += amount;
            activeSpriteLists[index].end += amount;
        }
    } while (need > 0 && (lo != 0 || last - hi != 0));
    if (flushStart < flushEnd) {
        DCStoreRange(flushStart, flushEnd - flushStart);
    }
    if (need > 0) {
        return need;
    }
    return 0;
}

void setSpriteLayerMode(s32 index, s32 mode) {
    if (index >= 0 && index < spriteLayerCount) {
        spriteLayerCallbacks[1][index].mode = mode;
        spriteLayerCallbacks[0][index].mode = mode;
    }
}

void setSpriteLayerSizes(u32* sizes) {
    spriteLayerSizes[0] = sizes;
    spriteLayerSizes[1] = sizes;
}
