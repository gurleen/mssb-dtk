#include "main/graphics/graphic.h"
#include "main/graphics/graphic_state.h"
#include "Dolphin/os.h"
#include "Dolphin/gx.h"
#include "Dolphin/vi.h"
#include "main/system/memory_stack.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXMisc.h"

void graphicPreRetraceCallback(u32 retraceCount);
#define DRAW_THREAD_STACK_SIZE 0x2000
static u8 drawThreadStack[DRAW_THREAD_STACK_SIZE];

GraphicState g_Graphic;
GXColor copyClearColor = { 0x00, 0x00, 0x00, 0xFF };

#if VERSION >= VERSION_EU
#define DISP_COPY_Y_SCALE(mode) GXGetYScaleFactor((mode)->efbHeight, (mode)->xfbHeight)
#else
#define DISP_COPY_Y_SCALE(mode) ((f32)(mode)->xfbHeight / (f32)(mode)->efbHeight)
#endif

static void configureDisplayCopy(void) {
    GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GXSetDispCopySrc(0, 0, g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->efbHeight);
    GXSetDispCopyDst(g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->xfbHeight);
    GXSetDispCopyYScale(DISP_COPY_Y_SCALE(g_Graphic.renderMode));
    GXSetScissor(0, 0, g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->efbHeight);
    GXSetCopyFilter(g_Graphic.renderMode->aa, g_Graphic.renderMode->sample_pattern, GX_TRUE, g_Graphic.renderMode->vfilter);
}

#if VERSION >= VERSION_EU
// Never called. The original's float constants start with the one that turns an integer into a float, so a
// function that needs it was compiled here and left out of the final image. This is how the other releases
// set the scale.
static void setDisplayCopyYScaleByRatio(void) {
    GXSetDispCopyYScale((f32)g_Graphic.renderMode->xfbHeight / (f32)g_Graphic.renderMode->efbHeight);
}
#endif


// The code also reads the two flags as bits 1 and 0 of the word.
typedef struct DrawLink {
#ifndef LITTLE_ENDIAN_CPU
    u32 next : 30;
    u32 phase : 1;
    u32 skip : 1;
#else
    u32 skip : 1;
    u32 phase : 1;
    u32 next : 30;
#endif
} DrawLink;

void* drawThreadMain(void* arg) {
    GXRenderModeObj* rmode;
    DrawCallbackNode* node;
    u32 link;

    g_Graphic.drawPhase = 0;
    while (TRUE) {
        OSSleepThread(&g_Graphic.wakeQueue);
        GXSetCurrentGXThread();
        rmode = g_Graphic.renderMode;
        g_Graphic.drawing = TRUE;
        if (rmode->field_rendering) {
            GXSetViewportJitter(0.0f, 0.0f, rmode->fbWidth, rmode->efbHeight, 0.0f, 1.0f, VIGetNextField());
        } else {
            GXSetViewport(0.0f, 0.0f, rmode->fbWidth, rmode->efbHeight, 0.0f, 1.0f);
        }
        GXInvalidateVtxCache();
        node = (DrawCallbackNode*)g_Graphic.callbacks;
        while (TRUE) {
            link = node->link;
            if (link == 0) {
                break;
            }
            if (!(link & 1) && (link & 2) == g_Graphic.drawPhase && node->func != NULL) {
                node->func(node);
            }
            node = (DrawCallbackNode*)(link & ~3);
        }
        g_Graphic.drawing = FALSE;
        OSSignalSemaphore(&g_Graphic.doneSemaphore);
    }
}

void addDrawCallback(s32 slot, DrawCallbackNode* node) {
    DrawLink* links = (DrawLink*)g_Graphic.callbacks;

    ((DrawLink*)node)->next = links[slot].next;
    ((u32*)g_Graphic.callbacks)[slot] = (u32)node | 1;
}

void initDrawCallbackList(DrawCallbackNode* first, s32 count) {
    u32* link = (u32*)first;

    g_Graphic.callbacks = first;
    count--;
    do {
        *link = ((u32)link + 4) | 1;
        link++;
    } while (--count != 0);
    *link = 0;
}

void waitRetraceAndCopyDisp(void) {
    OSSleepThread(&g_Graphic.retraceQueue);
    GXSetColorUpdate(GX_TRUE);
    VIFlush();
    GXDrawDone();
    GXCopyDisp(g_Graphic.xfb, GX_TRUE);
}

void setNtsc480iMode(void) {
    GXAdjustForOverscan(&EU_VALUE(GXEurgb60Hz480IntDf, GXNtsc480Int), &g_Graphic.renderModeOverscan, 0, 16);
    g_Graphic.renderMode = &g_Graphic.renderModeOverscan;
    VIConfigure(&g_Graphic.renderModeOverscan);
    VIFlush();
    VIWaitForRetrace();
    VIWaitForRetrace();
    configureDisplayCopy();
}

void applyRenderMode(s32 overscan) {
    if (overscan) {
        setNtsc480iMode();
        return;
    }
    VIConfigure(g_Graphic.renderMode);
    VIFlush();
    VIWaitForRetrace();
    VIWaitForRetrace();
    configureDisplayCopy();
}

// The render mode for the console's video format.
static inline void setDefaultRenderMode(s32 overscan) {
    switch (VIGetTvFormat()) {
    case VI_NTSC:
        g_Graphic.renderMode = &GXNtsc480IntDf;
        break;
    case VI_PAL:
        g_Graphic.renderMode = &GXPal528IntDf;
        break;
    case VI_MPAL:
        g_Graphic.renderMode = &GXMpal480IntDf;
        break;
#if VERSION >= VERSION_EU
    case VI_EURGB60:
        setNtsc480iMode();
        return;
#endif
    default:
        OSPanic("graphic.c", EU_VALUE(103, 96), "sNp_InitRenderMode: invalid TV format\n");
        break;
    }
    GXAdjustForOverscan(g_Graphic.renderMode, &g_Graphic.renderModeOverscan, 0, overscan);
    g_Graphic.renderMode = &g_Graphic.renderModeOverscan;
}

void initRenderMode(GXRenderModeObj* rmode, u32 fifoSize, s32 overscan) {
    void* arenaLo;
    void* arenaHi;
    u32 xfbSize;
    u8* heapLo;

    g_Graphic.retraceInterval = 0;
    g_Graphic.retraceCountdown = 0;
    OSCreateThread(&g_Graphic.drawThread, drawThreadMain, NULL, drawThreadStack + DRAW_THREAD_STACK_SIZE, DRAW_THREAD_STACK_SIZE, DEMO_VALUE(15, 12),
                   OS_THREAD_ATTR_DETACH);
    OSInitThreadQueue(&g_Graphic.wakeQueue);
    OSInitSemaphore(&g_Graphic.doneSemaphore, 0);
    OSResumeThread(&g_Graphic.drawThread);
    OSInitThreadQueue(&g_Graphic.retraceQueue);
    VIInit();
    if (rmode != NULL) {
        g_Graphic.renderMode = rmode;
    } else {
        setDefaultRenderMode(overscan);
    }
    arenaLo = OSGetArenaLo();
    arenaHi = OSGetArenaHi();
    xfbSize = ((u16)(g_Graphic.renderMode->fbWidth + 15) & ~15) * g_Graphic.renderMode->xfbHeight * 2;
    g_Graphic.xfb = (void*)(((uptr)arenaLo + 0x1F) & ~0x1F);
    heapLo = (u8*)(((uptr)g_Graphic.xfb + xfbSize + 0x1F) & ~0x1F);
    g_Graphic.xfbEnd = heapLo;
    g_Graphic.fifo = GXInit(heapLo, fifoSize);
    heapLo += fifoSize;
    setMemoryStackRange((int)heapLo, (int)arenaHi);
    g_Graphic.stackStart = heapLo;
    g_Graphic.stackEnd = arenaHi;
    g_Graphic.stackSize = (((u8*)arenaHi - heapLo) + 0x1F) & ~0x1F;
    OSSetArenaLo(arenaHi);
    VIConfigure(g_Graphic.renderMode);
    VISetPreRetraceCallback(graphicPreRetraceCallback);
    if (g_Graphic.renderMode->aa) {
        GXSetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
    } else {
        GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    }
    GXSetDispCopySrc(0, 0, g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->efbHeight);
    GXSetDispCopyDst(g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->xfbHeight);
    GXSetDispCopyYScale((f32)g_Graphic.renderMode->xfbHeight / (f32)g_Graphic.renderMode->efbHeight);
    GXSetCopyFilter(g_Graphic.renderMode->aa, g_Graphic.renderMode->sample_pattern, GX_TRUE, g_Graphic.renderMode->vfilter);
    GXSetDispCopyGamma(GX_GM_1_0);
    GXCopyDisp(g_Graphic.xfb, GX_TRUE);
    VISetNextFrameBuffer(g_Graphic.xfb);
    VIFlush();
    VIWaitForRetrace();
    if (g_Graphic.renderMode->viTVmode & 1) {
        VIWaitForRetrace();
    }
    GXSetScissorBoxOffset(0, 0);
    GXSetScissor(0, 0, g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->efbHeight);
    GXSetViewport(0.0f, 0.0f, g_Graphic.renderMode->fbWidth, g_Graphic.renderMode->xfbHeight, 0.0f, 1.0f);
    GXSetCopyClear(copyClearColor, 0xFFFFFF);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    VISetBlack(FALSE);
}

void graphicPreRetraceCallback(u32 retraceCount) {
    if (!g_Graphic.drawing) {
        if (--g_Graphic.retraceCountdown < 0) {
            g_Graphic.retraceCountdown = g_Graphic.retraceInterval;
            OSWakeupThread(&g_Graphic.retraceQueue);
        }
    }
}
