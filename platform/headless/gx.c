/* GX without a GPU. The first part keeps the state the game reads back. Everything below it draws, and does nothing. */
#include "platform.h"
#include "Dolphin/gx.h"
#include "Dolphin/vi.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXMisc.h"
#include "Dolphin/GX/GXPerf.h"

/* Vertex data written by the inline functions of GXFifo.h lands here. */
volatile PPCWGPipe GXWGFifo;

#define VFILTER_DEFLICKER 8, 8, 10, 12, 10, 8, 8
#define VFILTER_SHARP     0, 0, 21, 22, 21, 0, 0
#define SAMPLE_PATTERN    { { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 } }

GXRenderModeObj GXNtsc480IntDf = { VI_TVMODE_NTSC_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, GX_FALSE, GX_FALSE, SAMPLE_PATTERN, { VFILTER_DEFLICKER } };
GXRenderModeObj GXNtsc480Int = { VI_TVMODE_NTSC_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF, GX_FALSE, GX_FALSE, SAMPLE_PATTERN, { VFILTER_SHARP } };
GXRenderModeObj GXMpal480IntDf = { VI_TVMODE_MPAL_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, GX_FALSE, GX_FALSE, SAMPLE_PATTERN, { VFILTER_DEFLICKER } };
GXRenderModeObj GXPal528IntDf = { VI_TVMODE_PAL_INT, 640, 528, 528, 40, 23, 640, 528, VI_XFBMODE_DF, GX_FALSE, GX_FALSE, SAMPLE_PATTERN, { VFILTER_DEFLICKER } };

/* The same numbers as libs/Dolphin/src/gx/GXFrameBuf.c. The game sizes its frame buffer from them. */
void GXAdjustForOverscan(GXRenderModeObj* in, GXRenderModeObj* out, u16 horiz, u16 vert) {
    int dx = (horiz & 0x7FFF) * 2, dy = (vert & 0x7FFF) * 2;
    u32 type = in->viTVmode & 3;

    if (in != out) {
        *out = *in;
    }
    out->fbWidth = in->fbWidth - dx;
    out->efbHeight = in->efbHeight - dy * in->efbHeight / (u32)in->xfbHeight;
    out->xfbHeight = in->xfbHeight - (in->xFBmode == VI_XFBMODE_SF && type == VI_INTERLACE ? dy / 2 : dy);
    out->viWidth = in->viWidth - dx;
    out->viHeight = in->viHeight - (type == VI_NON_INTERLACE ? dy * 2 : dy);
    out->viXOrigin = in->viXOrigin + horiz;
    out->viYOrigin = in->viYOrigin + vert;
}

static struct {
    f32 projection[7]; /* type (0 perspective, 1 orthographic), then the six values */
    f32 viewport[6];
    u32 scissorLeft, scissorTop, scissorRight, scissorBottom; /* 11-bit register values, 342 is the origin */
    GXCullMode cull;
    u8 lineWidth;
    GXTexOffset lineOffset;
    u16 drawSync;
    GXFifoObj fifo;
} state;

GXFifoObj* GXInit(void* base, u32 size) { return &state.fifo; }
OSThread* GXSetCurrentGXThread() { return OSGetCurrentThread(); }
OSThread* GXGetCurrentGXThread(void) { return OSGetCurrentThread(); }
void GXSetDrawSync(u16 token) { state.drawSync = token; }
u16 GXReadDrawSync() { return state.drawSync; }

void GXSetProjection(const Mtx44 m, GXProjectionType type) {
    int column = type == GX_ORTHOGRAPHIC ? 3 : 2;

    state.projection[0] = type != 0 ? 1.0f : 0.0f;
    state.projection[1] = m[0][0];
    state.projection[2] = m[0][column];
    state.projection[3] = m[1][1];
    state.projection[4] = m[1][column];
    state.projection[5] = m[2][2];
    state.projection[6] = m[2][3];
}

void GXSetProjectionv(const f32* p) {
    __memcpy(state.projection, p, sizeof(state.projection));
    state.projection[0] = p[0] == 0.0f ? 0.0f : 1.0f;
}

void GXGetProjectionv(f32* p) { __memcpy(p, state.projection, sizeof(state.projection)); }

void GXSetViewportJitter(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ, u32 field) {
    if (field == 0) {
        top -= 0.5f;
    }
    state.viewport[0] = left;
    state.viewport[1] = top;
    state.viewport[2] = width;
    state.viewport[3] = height;
    state.viewport[4] = nearZ;
    state.viewport[5] = farZ;
}

void GXSetViewport(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ) {
    GXSetViewportJitter(left, top, width, height, nearZ, farZ, 1);
}

void GXGetViewportv(f32* v) { __memcpy(v, state.viewport, sizeof(state.viewport)); }

void GXSetScissor(u32 left, u32 top, u32 width, u32 height) {
    state.scissorLeft = (left + 342) & 0x7FF;
    state.scissorTop = (top + 342) & 0x7FF;
    state.scissorRight = (left + 342 + width - 1) & 0x7FF;
    state.scissorBottom = (top + 342 + height - 1) & 0x7FF;
}

void GXGetScissor(u32* left, u32* top, u32* width, u32* height) {
    *left = state.scissorLeft - 342;
    *top = state.scissorTop - 342;
    *width = state.scissorRight - state.scissorLeft + 1;
    *height = state.scissorBottom - state.scissorTop + 1;
}

void GXSetCullMode(GXCullMode mode) { state.cull = mode; }
void GXGetCullMode(GXCullMode* mode) { *mode = state.cull; }

void GXSetLineWidth(u8 width, GXTexOffset offset) {
    state.lineWidth = width;
    state.lineOffset = offset;
}

void GXGetLineWidth(u8* width, GXTexOffset* offset) {
    *width = state.lineWidth;
    *offset = state.lineOffset;
}

/* Built without fused operations, like the SDK's GX library. */
void GXProject(f32 x, f32 y, f32 z, const Mtx m, const f32* pm, const f32* vp, f32* sx, f32* sy, f32* sz) {
    f32 ex = m[0][3] + ((m[0][2] * z) + ((m[0][0] * x) + (m[0][1] * y)));
    f32 ey = m[1][3] + ((m[1][2] * z) + ((m[1][0] * x) + (m[1][1] * y)));
    f32 ez = m[2][3] + ((m[2][2] * z) + ((m[2][0] * x) + (m[2][1] * y)));
    f32 xc, yc, zc, wc;

    if (pm[0] == 0.0f) {
        xc = (ex * pm[1]) + (ez * pm[2]);
        yc = (ey * pm[3]) + (ez * pm[4]);
        zc = pm[6] + (ez * pm[5]);
        wc = 1.0f / -ez;
    } else {
        xc = pm[2] + (ex * pm[1]);
        yc = pm[4] + (ey * pm[3]);
        zc = pm[6] + (ez * pm[5]);
        wc = 1.0f;
    }
    *sx = (vp[2] / 2.0f) + (vp[0] + (wc * (xc * vp[2] / 2.0f)));
    *sy = (vp[3] / 2.0f) + (vp[1] + (wc * (-yc * vp[3] / 2.0f)));
    *sz = vp[5] + (wc * (zc * (vp[5] - vp[4])));
}

/* A texture object is 32 bytes and only GX looks inside. */
typedef struct TextureObject {
    void* image;
    u16 width;
    u16 height;
    u32 format;
} TextureObject;

void GXInitTexObj(GXTexObj* obj, void* image, u16 width, u16 height, GXTexFmt format, GXTexWrapMode s, GXTexWrapMode t, GXBool mipmap) {
    TextureObject* texture = (TextureObject*)obj;

    texture->image = image;
    texture->width = width;
    texture->height = height;
    texture->format = format;
}

void GXInitTexObjCI(GXTexObj* obj, void* image, u16 width, u16 height, GXCITexFmt format, GXTexWrapMode s, GXTexWrapMode t, GXBool mipmap, u32 tlut) {
    GXInitTexObj(obj, image, width, height, (GXTexFmt)format, s, t, mipmap);
}

u32 GXGetTexObjWidth(GXTexObj* obj) { return ((TextureObject*)obj)->width; }
u32 GXGetTexObjHeight(GXTexObj* obj) { return ((TextureObject*)obj)->height; }

u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, GXBool mipmap, u8 maxLod) {
    u32 widthShift, heightShift, tileSize = 32, size = 0, i;

    switch (format) {
    case GX_TF_I4: case GX_TF_C4: case GX_TF_CMPR: case GX_CTF_R4: case GX_CTF_Z4:
        widthShift = heightShift = 3;
        break;
    case GX_TF_I8: case GX_TF_IA4: case GX_TF_C8: case GX_TF_Z8: case GX_CTF_RA4: case GX_CTF_R8:
    case GX_CTF_G8: case GX_CTF_B8: case GX_CTF_RG8: case GX_CTF_Z8M: case GX_CTF_Z8L:
        widthShift = 3;
        heightShift = 2;
        break;
    case GX_TF_RGBA8: case GX_TF_Z24X8:
        tileSize = 64;
        /* fall through */
    case GX_TF_IA8: case GX_TF_RGB565: case GX_TF_RGB5A3: case GX_TF_C14X2: case GX_TF_Z16:
    case GX_CTF_RA8: case GX_CTF_GB8: case 44: case GX_CTF_Z16L:
        widthShift = heightShift = 2;
        break;
    default:
        widthShift = heightShift = 0;
        break;
    }
    for (i = 0; i < (mipmap == GX_TRUE ? maxLod : 1); i++) {
        size += ((width + (1 << widthShift) - 1) >> widthShift) * ((height + (1 << heightShift) - 1) >> heightShift) * tileSize;
        if (width == 1 && height == 1) {
            break;
        }
        width = width > 1 ? width >> 1 : 1;
        height = height > 1 ? height >> 1 : 1;
    }
    return size;
}

/* ---- Drawing: nothing below has an effect ---- */

void GXBegin(GXPrimitive type, GXVtxFmt format, u16 numVertices) { }
void GXCallDisplayList(void* list, u32 numBytes) { }
void GXClearGPMetric() { }
void GXClearPixMetric() { }
void GXClearVCacheMetric() { }
void GXClearVtxDesc() { }
void GXCopyDisp(void* dest, GXBool doClear) { }
void GXCopyTex(void* dest, GXBool doClear) { }
void GXDrawDone() { }
void GXDrawSphere1(u8 subdivisions) { }
void GXFlush() { }
void GXInitLightAttn(GXLightObj* obj, f32 a0, f32 a1, f32 a2, f32 k0, f32 k1, f32 k2) { }
void GXInitLightColor(GXLightObj* obj, GXColor color) { }
void GXInitLightDir(GXLightObj* obj, f32 nX, f32 nY, f32 nZ) { }
void GXInitLightPos(GXLightObj* obj, f32 x, f32 y, f32 z) { }
void GXInitTexObjLOD(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter maxFilter, f32 minLOD, f32 maxLOD, f32 lodBias, GXBool doBiasClamp, GXBool doEdgeLOD, GXAnisotropy maxAniso) { }
void GXInitTlutObj(GXTlutObj* obj, void* table, GXTlutFmt format, u16 numEntries) { }
void GXInvalidateTexAll() { }
void GXInvalidateVtxCache() { }
void GXLoadLightObjImm(GXLightObj* obj, GXLightID light) { }
void GXLoadNrmMtxImm(Mtx mtx, u32 id) { }
void GXLoadPosMtxImm(Mtx mtx, u32 id) { }
void GXLoadTexMtxImm(const Mtx mtx, u32 id, GXTexMtxType type) { }
void GXLoadTexObj(GXTexObj* obj, GXTexMapID map) { }
void GXLoadTlut(GXTlutObj* obj, u32 tlutName) { }
void GXPixModeSync() { }
u32 GXReadGP0Metric() { return 0; }
u32 GXReadGP1Metric() { return 0; }
void GXReadGPMetric(u32* count0, u32* count1) { *count0 = *count1 = 0; }
void GXReadPixMetric(u32* topIn, u32* topOut, u32* bottomIn, u32* bottomOut, u32* clearIn, u32* copyClocks) { *topIn = *topOut = *bottomIn = *bottomOut = *clearIn = *copyClocks = 0; }
void GXReadVCacheMetric(u32* check, u32* miss, u32* stall) { *check = *miss = *stall = 0; }
void GXSetAlphaCompare(GXCompare comp0, u8 ref0, GXAlphaOp op, GXCompare comp1, u8 ref1) { }
void GXSetAlphaUpdate(GXBool enableUpdate) { }
void GXSetArray(GXAttr attr, void* basePtr, u8 stride) { }
void GXSetBlendMode(GXBlendMode type, GXBlendFactor srcFactor, GXBlendFactor destFactor, GXLogicOp op) { }
void GXSetChanAmbColor(GXChannelID channel, GXColor color) { }
void GXSetChanCtrl(GXChannelID channel, GXBool doEnable, GXColorSrc ambSrc, GXColorSrc matSrc, u32 mask, GXDiffuseFn diffFunc, GXAttnFn attnFunc) { }
void GXSetChanMatColor(GXChannelID channel, GXColor color) { }
void GXSetColorUpdate(GXBool enableUpdate) { }
void GXSetCopyClear(GXColor clearColor, u32 clearZ) { }
void GXSetCopyFilter(GXBool useAA, u8 samplePattern[12][2], GXBool doVertFilt, u8 vFilt[7]) { }
void GXSetCurrentMtx(u32 id) { }
void GXSetDispCopyDst(u16 width, u16 height) { }
void GXSetDispCopyGamma(GXGamma gamma) { }
void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height) { }
u32 GXSetDispCopyYScale(f32 vertScale) { return 0; }
void GXSetFog(GXFogType type, f32 startZ, f32 endZ, f32 nearZ, f32 farZ, GXColor color) { }
void GXSetGPMetric(GXPerf0 perf0, GXPerf1 perf1) { }
void GXSetIndTexCoordScale(GXIndTexStageID stage, GXIndTexScale sScale, GXIndTexScale tScale) { }
void GXSetIndTexMtx(GXIndTexMtxID mtx, const Mtx23 offsets, s8 scale) { }
void GXSetIndTexOrder(GXIndTexStageID stage, GXTexCoordID texCoord, GXTexMapID texMap) { }
void GXSetNumChans(u8 count) { }
void GXSetNumIndStages(u8 stageCount) { }
void GXSetNumTevStages(u8 count) { }
void GXSetNumTexGens(u8 count) { }
void GXSetPixelFmt(GXPixelFmt pixelFormat, GXZFmt16 zFormat) { }
void GXSetScissorBoxOffset(s32 x, s32 y) { }
void GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) { }
void GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool doClamp, GXTevRegID outReg) { }
void GXSetTevColor(GXTevRegID reg, GXColor color) { }
void GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) { }
void GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool doClamp, GXTevRegID outReg) { }
void GXSetTevDirect(GXTevStageID stage) { }
void GXSetTevIndWarp(GXTevStageID tevStage, GXIndTexStageID indStage, GXBool isSignedOffset, GXBool isReplaceMode, GXIndTexMtxID mtx) { }
void GXSetTevKColor(GXTevKColorID id, GXColor color) { }
void GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel sel) { }
void GXSetTevOp(GXTevStageID stage, GXTevMode mode) { }
void GXSetTevOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID color) { }
void GXSetTexCoordGen2(GXTexCoordID coord, GXTexGenType genType, GXTexGenSrc srcParam, u32 mtx, GXBool doNormalise, u32 postMtx) { }
void GXSetTexCoordScaleManually(GXTexCoordID coord, GXBool enable, u32 ss, u32 ts) { }
void GXSetTexCopyDst(u16 width, u16 height, GXTexFmt format, GXBool useMIPmap) { }
void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height) { }
void GXSetVCacheMetric(GXVCachePerf attr) { }
void GXSetVtxAttrFmt(GXVtxFmt format, GXAttr attr, GXCompCnt count, GXCompType type, u8 frac) { }
void GXSetVtxDesc(GXAttr attr, GXAttrType type) { }
void GXSetVtxDescv(GXVtxDescList* attrList) { }
void GXSetZCompLoc(GXBool isBeforeTex) { }
void GXSetZMode(GXBool enableCompare, GXCompare func, GXBool enableUpdate) { }
