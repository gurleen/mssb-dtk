#include "main/system/sub.h"
#include "main/model/character_model.h"
#include "game/challenge/star_mission_data.h"
#include "main/system/memory_stack.h"
#include "main/graphics/camera_projection.h"
#include "main/team_management/roster_data.h"
#include "Dolphin/os.h"
#include "Dolphin/mtxext.h"
#include "string.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/GX/GXFifo.h"


u16 nullTexImage[16] ATTRIBUTE_ALIGN(32) = {
    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
};

TextureBody nullTex = {
    nullTexImage, NULL, 4, 4, GX_CLAMP, GX_CLAMP, GX_LINEAR, GX_LINEAR, 0.0f, 0, 0, 0, GX_TF_RGB5A3, 0, 0, 0, 0, 0,
};

BOOL vecRingPeekTail(VecRing* ring, Vec* out) {
    if (ring->count != 0) {
        ring->cursor = ring->tail;
        *out = ring->buffer[ring->cursor];
        return TRUE;
    }
    return FALSE;
}

BOOL vecRingPrev(VecRing* ring, Vec* out) {
    if (ring->cursor == ring->tail) {
        return FALSE;
    }
    ring->cursor = (ring->cursor + ring->capacity - 1) % ring->capacity;
    *out = ring->buffer[ring->cursor];
    return TRUE;
}

BOOL vecRingPeekHead(VecRing* ring, Vec* out) {
    if (ring->count != 0) {
        ring->cursor = ring->head;
        *out = ring->buffer[ring->cursor];
        return TRUE;
    }
    return FALSE;
}

void vecRingPush(VecRing* ring, Vec* point) {
    ring->head = (ring->head + ring->advance) % ring->capacity;
    if (ring->tail == ring->head) {
        ring->tail = (ring->tail + ring->advance) % ring->capacity;
    }
    ring->advance = 1;
    ring->buffer[ring->head] = *point;
    ring->count += ring->count < ring->capacity;
}

void vecRingInit(VecRing* ring, Vec* buffer, s32 capacity) {
    ring->buffer = buffer;
    ring->capacity = capacity;
    ring->count = 0;
    ring->head = 0;
    ring->tail = 0;
    ring->advance = 0;
}

/* Copies a width x height texel rectangle between two textures of the same
 * format, a row of 32-byte GX tiles at a time (C4 and CMPR tiles are 8x8
 * texels, C8 tiles 8x4). Returns nonzero if the formats differ or the format
 * is not handled. */
int copyTextureRect(TextureBody* src, TextureBody* dst, int srcX, int srcY, s32 width, s32 height, int dstX, int dstY) {
    int srcTilesW;
    int dstTilesW;
    int cols;
    u8* from;
    u8* to;

    if (src->gxFormat != dst->gxFormat) {
        return 1;
    }
    if (src->tlut != NULL) {
        switch (src->gxFormat) {
        case GX_TF_C4:
            srcTilesW = (src->width + 7) / 8;
            dstTilesW = (dst->width + 7) / 8;
            cols = (width + 7) / 8 + ((srcX & 7) != 0);
            srcX /= 8;
            height = (height + 7) / 8 + ((srcY & 7) != 0);
            srcY /= 8;
            dstX /= 8;
            dstY /= 8;
            break;
        case GX_TF_C8:
            srcTilesW = (src->width + 7) / 8;
            dstTilesW = (dst->width + 7) / 8;
            cols = (width + 7) / 8 + ((srcX & 7) != 0);
            srcX /= 8;
            height = (height + 3) / 4 + ((srcY & 3) != 0);
            srcY /= 4;
            dstX /= 8;
            dstY /= 4;
            break;
        case GX_TF_C14X2:
            return 1;
        }
    } else {
        switch (src->gxFormat) {
        case GX_TF_CMPR:
            srcTilesW = (src->width + 7) / 8;
            dstTilesW = (dst->width + 7) / 8;
            cols = (width + 7) / 8 + ((srcX & 7) != 0);
            srcX /= 8;
            height = (height + 7) / 8 + ((srcY & 7) != 0);
            srcY /= 8;
            dstX /= 8;
            dstY /= 8;
            break;
        default:
            return 1;
        }
    }
    from = (u8*)src->pixels + (srcX + srcTilesW * srcY) * 32;
    to = (u8*)dst->pixels + (dstX + dstTilesW * dstY) * 32;
    while (height != 0) {
        memcpy(to, from, cols * 32);
        from += srcTilesW * 32;
        to += dstTilesW * 32;
        height--;
    }
    return 0;
}

void gOz_GXSetTexture(GXTevMode mode, int texCoordFrac, BOOL useNormals) {
    if (OSGetCurrentThread() != GXGetCurrentGXThread()) {
        OSPanic("sub.c", EU_US_JP(675, 674, 673), "gOz_GXSetTexture was called in thread that is not current GX thread.\n");
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    if (useNormals) {
        GXSetVtxDesc(GX_VA_NRM, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_NBT, GX_F32, 0);
    }
    switch (mode) {
    case GX_MODULATE:
    case GX_PASSCLR:
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        if (mode == GX_PASSCLR) {
            break;
        }
    case GX_REPLACE:
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        if (texCoordFrac < 0) {
            GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        } else {
            GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, (u8)texCoordFrac);
        }
        break;
    }
    GXSetTevOrder(GX_TEVSTAGE0, mode == GX_PASSCLR ? GX_TEXCOORD_NULL : GX_TEXCOORD0,
                  mode == GX_PASSCLR ? GX_TEXMAP_NULL : GX_TEXMAP0, mode == GX_REPLACE ? GX_COLOR_NULL : GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumChans(mode != GX_REPLACE);
    GXSetNumTexGens(mode != GX_PASSCLR);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, mode);
}

void getProjectionVector(Mtx44 mtx, f32* projection, GXProjectionType type) {
    int col = type == GX_PERSPECTIVE ? 2 : 3;

    projection[0] = type;
    projection[1] = mtx[0][0];
    projection[2] = mtx[0][col];
    projection[3] = mtx[1][1];
    projection[4] = mtx[1][col];
    projection[5] = mtx[2][2];
    projection[6] = mtx[2][3];
}

void SetDisplayStateTexture(TextureBody* tex, int texMap, int tlutName) {
    GXTlutObj tlutObj;
    GXTexObj texObj;
    GXTexWrapMode wrapS;
    GXTexWrapMode wrapT;
    u32 bits;
    u16 dim;

    if (OSGetCurrentThread() != GXGetCurrentGXThread()) {
        OSPanic("sub.c", EU_US_JP(575, 574, 573), "gOz_GXSetTexture was called in thread that is not current GX thread.\n");
    }
    if (tex == NULL) {
        tex = &nullTex;
    }

    wrapS = tex->wrapS;
    if (wrapS != GX_CLAMP) {
        dim = tex->width;
        bits = 0;
        while (dim != 0) {
            bits += dim & 1;
            dim >>= 1;
        }
        if (bits > 1) {
            wrapS = GX_CLAMP;
        }
    }
    wrapT = tex->wrapT;
    if (wrapT != GX_CLAMP) {
        dim = tex->height;
        bits = 0;
        while (dim != 0) {
            bits += dim & 1;
            dim >>= 1;
        }
        if (bits > 1) {
            wrapT = GX_CLAMP;
        }
    }

    if (tex->tlut != NULL) {
        GXInitTexObjCI(&texObj, tex->pixels, tex->width, tex->height, tex->gxFormat, wrapS, wrapT,
                       tex->minLOD != tex->maxLOD, tlutName);
        GXInitTlutObj(&tlutObj, tex->tlut, tex->tlutFormat, tex->tlutEntries);
        GXLoadTlut(&tlutObj, tlutName);
    } else {
        GXInitTexObj(&texObj, tex->pixels, tex->width, tex->height, tex->gxFormat, wrapS, wrapT,
                     tex->minLOD != tex->maxLOD);
    }
    GXInitTexObjLOD(&texObj, tex->minFilter, tex->magFilter, tex->minLOD, tex->maxLOD, tex->lodBias, GX_FALSE,
                    GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&texObj, texMap);
}

void projectPointsToScreen(camera_803c639c_s* camera, Mtx view, Vec* src, f32* dst, int count, int flipY) {
    Mtx44 m;
    Vec out;

    PSMTX44Identity(m);
    PSMTXCopy(view, m);
    PSMTX44Concat(camera->proj, m, m);
    while (count-- != 0) {
        PSMTX44MultVec(m, src, &out);
        src++;
        dst[0] = 0.5f * out.x + 0.5f;
        dst[1] = 0.5f * out.y * -flipY + 0.5f;
        dst += 2;
    }
}

void insertionSort(int (*compare)(const void*, const void*), void* src, void* dst, int size, int count) {
    int mid;
    int hi;
    int lo;
    int cmp;
    int offset;
    int move;
    int total;
    int i;
    int n;
    u8* buf;

    total = size * count;
    buf = allocateAlignedMemoryBlock(32, total);
    i = 0;
    n = count;
    while (n-- != 0) {
        lo = 0;
        hi = i;
        while (lo != hi) {
            mid = lo + (hi - lo) / 2;
            cmp = compare(src, buf + mid * size);
            if (cmp == 0) {
                lo = mid;
                break;
            }
            if (cmp < 0) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }
        offset = lo * size;
        move = i - lo;
        if (move != 0) {
            memmove(buf + offset + size, buf + offset, move * size);
        }
        memcpy(buf + offset, src, size);
        src = (u8*)src + size;
        i++;
    }
    memcpy(dst, buf, total);
    freeAlignedMemoryBlock(buf);
}

int getTiledTexelOffset(int x, int y, int width, int bytesPerPixel) {
    int fineY;
    int fineX;
    int rowBase;

    fineY = y % 4;
    y /= 4;
    rowBase = width * (y * 4);
    fineX = x % 4;
    x /= 4;
    return bytesPerPixel * (fineY * 4 + (rowBase + x * 16) + fineX);
}

BOOL isStarMissionComplete(int charID, int mission) {
    u8 row = characterStaticIndexes[charID].requirementRow;
    s8 status = g_Challenge.characters[charID].inGameMissionTracker[mission].starMissionStatus;
    s16 flags;

    if (status == STAR_MISSION_TRACKING_COMPLETED_SAVED) {
        return TRUE;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE &&
        status == STAR_MISSION_TRACKING_COMPLETED_CONDITIONALLY) {
        flags = starMissionRequirementsTable[row][mission].flags;
        if (flags & STAR_MISSION_FLAG_REQUIRES_WIN) {
            return FALSE;
        }
        if (flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_1) {
            if (g_d_GameSettings.challengeDifficulty < 1) {
                return FALSE;
            }
        } else if (flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_2) {
            if (g_d_GameSettings.challengeDifficulty < 2) {
                return FALSE;
            }
        } else if (flags & STAR_MISSION_FLAG_MIN_DIFFICULTY_3) {
            if (g_d_GameSettings.challengeDifficulty < 3) {
                return FALSE;
            }
        }
        if (flags & STAR_MISSION_FLAG_BOWSER_UNLOCK) {
            if (g_Challenge.finalBowserMatch == 0 && g_Challenge.finalBowserMatchPlayed == 0 &&
                Static_Stats_Tables.captainSelectedID[1] != CHAR_ID_BOWSER) {
                return FALSE;
            }
        }
        return TRUE;
    }
    return FALSE;
}

u32 multBottomBits_asFloat(u32 value, u32 scale) {
    int v;
    f32 fs;

    v = (u8)value;
    fs = (int)(u8)scale;
    fs /= 255.0f;
    value &= ~0xFF;
    value |= (int)(v * fs);
    return value;
}

// Scales each of color's four bytes by scale / 255.
u32 byteWiseMultiply(u32 scale, u32 color) {
    int s = (u8)scale;
    f32 scaled;
    int channel;
    u32 result;

    channel = color & 0xFF;
    scaled = channel / 255.0f;
    scaled = s * scaled;
    channel = scaled;
    result = channel;

    channel = (color >> 8) & 0xFF;
    scaled = channel / 255.0f;
    scaled = s * scaled;
    channel = scaled;
    result |= channel << 8;

    channel = (color >> 16) & 0xFF;
    scaled = channel / 255.0f;
    scaled = s * scaled;
    channel = scaled;
    result |= channel << 16;

    channel = color >> 24;
    channel = s * (channel / 255.0f);
    result |= channel << 24;
    return result;
}

int LERPToNewRange_Float(int value, int inMin, int inMax, int outMin, int outMax) {
    f32 t;
    f32 span;
    f32 range = inMax - inMin;

    if (range == 0.0f) {
        t = 1.0f;
    } else {
        t = (f32)(value - inMin) / range;
        t = t > 1.0f ? 1.0f : t < 0.0f ? 0.0f : t;
    }
    span = outMax - outMin;
    return outMin + (int)(span * t);
}

f32 LinearInterpolateToNewRange(f32 value, f32 prevMin, f32 prevMax, f32 nextMin, f32 nextMax) {
    f32 t;
    f32 span;
    f32 range = prevMax - prevMin;

    if (range == 0.0f) {
        t = 1.0f;
    } else {
        t = (value - prevMin) / range;
        t = t > 1.0f ? 1.0f : t < 0.0f ? 0.0f : t;
    }
    span = nextMax - nextMin;
    return span * t + nextMin;
}

BOOL isCharacterUnlocked(int charID) {
    int i;

    for (i = 0; i < 6; i++) {
        if (unlockableCharacter_noDupeNoGapCharID[i] == characterStaticIndexes[charID].requirementRow) {
            if (!g_d_GameSettings.characterUnlocked[i]) {
                return FALSE;
            }
            break;
        }
    }
    return TRUE;
}

// Which morph target of the hand model `arm` a fielder shows, or -1 to keep the animation's own.
// `obj` is a character's model object: _252 charId, _254 its index (fielders are below 9), _25A fieldingArm.
int getHandMorphTarget(CharacterModel* obj, int arm) {
    if (!obj->isHoldingBall) {
        return -1;
    }
    if (obj->objIndex >= 9) {
        return -1;
    }
    if (obj->fieldingArm != arm) {
        switch (obj->charId) {
        case CHAR_ID_PETEY:
        case CHAR_ID_GOOMBA:
        case CHAR_ID_PARAGOOMBA:
            return -1;
        case CHAR_ID_BOO:
        case CHAR_ID_SHYGUY_RED:
        case CHAR_ID_KINGBOO:
        case CHAR_ID_SHYGUY_BLUE:
        case CHAR_ID_SHYGUY_YELLOW:
        case CHAR_ID_SHYGUY_GREEN:
        case CHAR_ID_SHYGUY_BLACK:
            return 2;
        }
        return 2;
    }
    switch (obj->charId) {
    case CHAR_ID_MONTY:
    case CHAR_ID_PETEY:
    case CHAR_ID_GOOMBA:
    case CHAR_ID_PARAGOOMBA:
        return -1;
    case CHAR_ID_BOO:
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_KINGBOO:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_SHYGUY_BLACK:
        return 0;
    }
    return 1;
}
