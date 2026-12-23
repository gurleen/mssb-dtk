#include "main/graphics/shadow_blob.h"
#include "main/system/sub.h"
#include "Dolphin/mtx.h"
#include "string.h"
#include "main/graphics/screen_capture.h"
#include "main/graphics/shadow_map.h"
#include "main/graphics/graphic.h"
#include "C3/geoPalette/geoPalette.h"

// 0x8003A37C-0x8003AE64: one translation unit by its .sbss/.sdata/.data order
// (docs/splits.md, 2026-11-21): the shadow-texture capture/overlay pass
// (appendShadowCaptureStage/captureShadowTexture/queueShadowBlob/getShadowGreyLevel/setShadowGreyLevel) and the display-object
// state setup (getShadowMapSuppressed onwards).

LATE_STATIC TexSlotTable g_ShadowBlobTable;

u8 shadowBlobColor[3] = {0, 0, 0};
f32 shadowBlobYOffset = -0.001f;

u8 shadowGreyLevel;
s32 shadowMapSuppressed;
u8 lbl_803CBCAC;
void (*flatDrawStateCallback)(void);

u16 stadiumRampPalette[16] = {
    0x0000, 0x11FF, 0x22FF, 0x33FF, 0x44FF, 0x55FF, 0xFFFF, 0xFFFF,
    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
};


// 0x800F7AE0: the 640x480 RGB565 texture the shadow pass copies the frame into.
TextureBody shadowCaptureTexture = {
    NULL, NULL, 0x1E0, 0x280, GX_CLAMP, GX_CLAMP, GX_LINEAR, GX_LINEAR, 0.0f, 0, 0, 0, GX_TF_RGB565,
};

// Appends the capture texture as one more TEV stage of the shadow display list.
void appendShadowCaptureStage(Mtx texMtx, int* tevStage, int* texCoord, int* texMap, u8* texGens, u8* mtxIndex) {
    shadowCaptureTexture.pixels = GetUITexture();
    SetDisplayStateTexture(&shadowCaptureTexture, *texMap, 0);
    GXSetTevOrder(*tevStage, *texCoord, *texMap, GX_COLOR0A0);
    GXSetTevColorIn(*tevStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_TEXA, GX_CC_CPREV);
    GXSetTevColorOp(*tevStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(*tevStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(*tevStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTexCoordGen2(*texCoord, GX_TG_MTX3X4, GX_TG_POS, GX_TEXMTX0 + *mtxIndex * 3, GX_FALSE,
                      GX_PTIDENTITY);
    GXLoadTexMtxImm(texMtx, GX_TEXMTX0 + *mtxIndex * 3, GX_MTX3x4);
    (*texGens)++;
    (*mtxIndex)++;
    (*tevStage)++;
    (*texCoord)++;
    (*texMap)++;
}

// Copies the frame into the shadow texture and registers appendShadowCaptureStage as the shadow overlay.
void captureShadowTexture(void) {
    if (GetDrawShadows()) {
        GXSetTexCopySrc(0, 0, GAME_SCREEN_WIDTH, 448);
        GXSetTexCopyDst(GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT, GX_TF_RGB565, GX_FALSE);
        GXCopyTex(GetUITexture(), GX_TRUE);
        GXPixModeSync();
        resetShadowBounds();
        DOSetShadowStageCallback((DOShadowStageCallback)appendShadowCaptureStage);
    }
}

s32 getShadowMapSuppressed(void) {
    return shadowMapSuppressed;
}

void setShadowMapSuppressed(s32 value) {
    shadowMapSuppressed = value;
}

void setFlatDrawStateCallback(void (*func)(void)) {
    flatDrawStateCallback = func;
}

// Queues one shadow blob at `pos` stretched along `dir`, drawn with texture `idx`'s scale.
void queueShadowBlob(int idx, Vec* pos, Vec* dir, int flag) {
    int head = g_ShadowBlobTable.head;
    f32 z;

    if (g_ShadowBlobTable.enabled != 0) {
        g_ShadowBlobTable.slots[head].index = idx;
        g_ShadowBlobTable.slots[head].pos = *pos;
        PSVECNormalize(dir, &g_ShadowBlobTable.slots[head].dir);
        PSVECScale(&g_ShadowBlobTable.slots[head].dir, g_ShadowBlobTable.texScale[idx][0], &g_ShadowBlobTable.slots[head].side);
        z = -g_ShadowBlobTable.slots[head].side.z;
        g_ShadowBlobTable.slots[head].side.z = g_ShadowBlobTable.slots[head].side.x;
        g_ShadowBlobTable.slots[head].side.x = z;
        PSVECScale(&g_ShadowBlobTable.slots[head].dir, g_ShadowBlobTable.texScale[idx][1], &g_ShadowBlobTable.slots[head].dir);
        g_ShadowBlobTable.slots[head].dir.y = shadowBlobYOffset;
        g_ShadowBlobTable.slots[head].alpha = 0xFF;
        g_ShadowBlobTable.slots[head].flag = flag;
        head = (head + 1) % SHADOW_SLOT_COUNT;
        g_ShadowBlobTable.head = head;
        g_ShadowBlobTable.tail = (g_ShadowBlobTable.tail + ((u16)head == g_ShadowBlobTable.tail)) % SHADOW_SLOT_COUNT;
    }
}

GXTexObj stadiumRampTexObj;
GXTlutObj stadiumRampTlutObj;

void setShadowBlobTexScale(int slot, f32 scaleS, f32 scaleT) {
    g_ShadowBlobTable.texScale[slot][0] = scaleS / 2;
    g_ShadowBlobTable.texScale[slot][1] = scaleT / 2;
}

void setShadowBlobTexture(int slot, TextureBody* texture, f32 scaleS, f32 scaleT) {
    if (texture->tlut != NULL) {
        g_ShadowBlobTable.texKind[slot] = TEX_KIND_COLOR_INDEXED;
        GXInitTexObjCI(&g_ShadowBlobTable.texObj[slot], texture->pixels, texture->width, texture->height,
                       texture->gxFormat, texture->wrapS, texture->wrapT, GX_FALSE, slot);
        GXInitTlutObj(&g_ShadowBlobTable.tlutObj[slot], texture->tlut, texture->tlutFormat, texture->tlutEntries);
    } else {
        g_ShadowBlobTable.texKind[slot] = TEX_KIND_DIRECT;
        GXInitTexObj(&g_ShadowBlobTable.texObj[slot], texture->pixels, texture->width, texture->height,
                     texture->gxFormat, texture->wrapS, texture->wrapT, GX_FALSE);
    }
    GXInitTexObjLOD(&g_ShadowBlobTable.texObj[slot], texture->minFilter, texture->magFilter, texture->minLOD,
                    texture->maxLOD, texture->lodBias, GX_FALSE, GX_FALSE, GX_ANISO_1);
    setShadowBlobTexScale(slot, scaleS, scaleT);
}

void setShadowBlobColor(u8 r, u8 g, u8 b) {
    shadowBlobColor[0] = r;
    shadowBlobColor[1] = g;
    shadowBlobColor[2] = b;
}

void resetShadowBlobs(u8 enabled) {
    g_ShadowBlobTable.enabled = enabled;
    g_ShadowBlobTable.head = 0;
    g_ShadowBlobTable.tail = 0;
    memset(g_ShadowBlobTable.texKind, 0, sizeof(g_ShadowBlobTable.texKind));
}

static inline u8 getCompSize(u8 compType) {
    switch (compType) {
    case GX_U8:
    case GX_S8:
        return 1;
    case GX_U16:
    case GX_S16:
        return 2;
    case GX_F32:
        return 4;
    default:
        return 0;
    }
}

void drawDisplayObjectFlat(struct DODisplayObj* dispObj, MtxPtr camera, int flag) {
    Mtx mv;
    GXVtxDescList vcd[GX_VA_MAX_ATTR + 1];
    DisplayStateList* state;
    GXAttr attr;
    int i;
    int j;
    u32 shift;
    u32 type;

    PSMTXConcat(camera, dispObj->worldMatrix, mv);
    GXLoadPosMtxImm(mv, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);

    GXSetArray(GX_VA_POS, dispObj->positionData->positionArray,
               dispObj->positionData->compCount * getCompSize(dispObj->positionData->quantizeInfo >> 4));
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, dispObj->positionData->quantizeInfo >> 4,
                    dispObj->positionData->quantizeInfo & 0xF);

    if (dispObj->textureData != NULL) {
        for (i = 0; i < dispObj->numTextureChannels; i++) {
            GXSetArray(attr = GX_VA_TEX0 + i, dispObj->textureData[i].textureCoordArray,
                       dispObj->textureData[i].compCount * getCompSize(dispObj->textureData[i].quantizeInfo >> 4));
            GXSetVtxAttrFmt(GX_VTXFMT0, attr, GX_TEX_ST, dispObj->textureData[i].quantizeInfo >> 4,
                            dispObj->textureData[i].quantizeInfo & 0xF);
            GXSetTexCoordGen2(GX_TEXCOORD0 + i, GX_TG_MTX2X4, GX_TG_TEX0 + i, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        }
        GXSetNumTexGens(dispObj->numTextureChannels);
    } else {
        GXSetNumTexGens(0);
    }

    state = dispObj->displayData->displayStateList;
    for (j = 0; j < dispObj->displayData->numStateEntries; j++) {
        switch (state->id) {
        case DISPLAY_STATE_KIND_TEXTURE: {
            TEXPalettePtr pal = dispObj->textureData[(state->setting >> 13) & 7].texturePalette;
            u16 index = *(u16*)((u8*)pal + (state->setting & 0x1FFF) * 0x20 + 0x20);
            SetDisplayStateTexture((TextureBody*)((u8*)pal + index * 0x20 + 4), (state->setting >> 13) & 7,
                                   (state->setting >> 13) & 7);
            break;
        }
        case DISPLAY_STATE_KIND_VTX_DESC:
            GXClearVtxDesc();
            i = 0;
            type = state->setting & 3;
            if (type != 0) {
                vcd[0].mType = type;
                i = 1;
                vcd[0].mAttr = GX_VA_PNMTXIDX;
            }
            for (attr = GX_VA_POS, shift = 2; attr <= GX_VA_TEX7; attr++, shift += 2) {
                type = (state->setting >> shift) & 3;
                if (type != 0) {
                    vcd[i].mAttr = attr;
                    vcd[i].mType = type;
                    i++;
                }
            }
            type = (state->setting >> 26) & 3;
            if (type != 0) {
                vcd[i].mAttr = attr;
                vcd[i].mType = type;
                i++;
            }
            vcd[i].mAttr = GX_VA_NULL;
            GXSetVtxDescv(vcd);
            break;
        case DISPLAY_STATE_KIND_CALLBACK:
            if (flatDrawStateCallback != NULL) {
                flatDrawStateCallback();
            }
            break;
        case DISPLAY_STATE_KIND_SKIN_MTX:
            break;
        }
        if (state->primitiveList != NULL) {
            GXCallDisplayList(state->primitiveList, state->listSize);
        }
        state++;
    }
}

void setupFlatShadowTev(void) {
    GXColor color;

    color.r = color.g = color.b = shadowGreyLevel;
    color.a = 0xFF;
    GXSetChanMatColor(GX_COLOR0A0, color);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

void initStadiumRampTexObj(TextureRecord* texture) {
    GXInitTexObjCI(&stadiumRampTexObj, texture->pixels, texture->width, texture->height, GX_TF_C4, texture->wrapS,
                   texture->wrapT, GX_FALSE, 0);
    GXInitTlutObj(&stadiumRampTlutObj, stadiumRampPalette, GX_TL_IA8, 16);
    GXInitTexObjLOD(&stadiumRampTexObj, texture->minFilter, texture->magFilter, texture->minLOD, texture->maxLOD,
                    texture->lodBias, GX_FALSE, GX_FALSE, GX_ANISO_1);
    lbl_803CBCAC = TRUE;
}

u8 getShadowGreyLevel(void) {
    return shadowGreyLevel;
}

void setShadowGreyLevel(u8 value) {
    shadowGreyLevel = value;
}
