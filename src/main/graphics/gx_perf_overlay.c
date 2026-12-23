#include "mssbTypes.h"
#include "string.h"
#include "Dolphin/gx.h"

// 0x80048C14-0x80048EB8: one translation unit by its .data/.sdata/.sbss/.bss
// (docs/splits.md, 2026-11-21): the GX performance-counter overlay. It selects one
// GXPerf0 and one GXPerf1 counter, reads the GP/vertex-cache/pixel metrics once per frame and
// keeps their running minimum and maximum.

#define GX_PERF0_COUNT 35
#define GX_PERF1_COUNT 23
#define METRIC_COUNT 11
#define METRIC_RESET_FRAMES 300

typedef struct GXMetricStats {
    /* 0x00 */ u32 cur[METRIC_COUNT];
    /* 0x2C */ u32 min[METRIC_COUNT];
    /* 0x58 */ u32 max[METRIC_COUNT];
    /* 0x84 */ u32 _84;
} GXMetricStats; // size 0x88

GXPerf0 gxPerf0Counters[GX_PERF0_COUNT] = {
    GX_PERF0_CLIP_VTX,
    GX_PERF0_CLIP_CLKS,
    GX_PERF0_XF_WAIT_IN,
    GX_PERF0_XF_WAIT_OUT,
    GX_PERF0_XF_XFRM_CLKS,
    GX_PERF0_XF_LIT_CLKS,
    GX_PERF0_XF_BOT_CLKS,
    GX_PERF0_XF_REGLD_CLKS,
    GX_PERF0_XF_REGRD_CLKS,
    GX_PERF0_CLIP_RATIO,
    GX_PERF0_TRIANGLES,
    GX_PERF0_TRIANGLES_CULLED,
    GX_PERF0_TRIANGLES_PASSED,
    GX_PERF0_TRIANGLES_SCISSORED,
    GX_PERF0_TRIANGLES_0TEX,
    GX_PERF0_TRIANGLES_1TEX,
    GX_PERF0_TRIANGLES_2TEX,
    GX_PERF0_TRIANGLES_3TEX,
    GX_PERF0_TRIANGLES_4TEX,
    GX_PERF0_TRIANGLES_5TEX,
    GX_PERF0_TRIANGLES_6TEX,
    GX_PERF0_TRIANGLES_7TEX,
    GX_PERF0_TRIANGLES_8TEX,
    GX_PERF0_TRIANGLES_0CLR,
    GX_PERF0_TRIANGLES_1CLR,
    GX_PERF0_TRIANGLES_2CLR,
    GX_PERF0_QUAD_0CVG,
    GX_PERF0_QUAD_NON0CVG,
    GX_PERF0_QUAD_1CVG,
    GX_PERF0_QUAD_2CVG,
    GX_PERF0_QUAD_3CVG,
    GX_PERF0_QUAD_4CVG,
    GX_PERF0_AVG_QUAD_CNT,
    GX_PERF0_CLOCKS,
    GX_PERF0_NONE,
};

GXPerf1 gxPerf1Counters[GX_PERF1_COUNT] = {
    GX_PERF1_TEXELS,
    GX_PERF1_TX_IDLE,
    GX_PERF1_TX_REGS,
    GX_PERF1_TX_MEMSTALL,
    GX_PERF1_TC_CHECK1_2,
    GX_PERF1_TC_CHECK3_4,
    GX_PERF1_TC_CHECK5_6,
    GX_PERF1_TC_CHECK7_8,
    GX_PERF1_TC_MISS,
    GX_PERF1_VC_ELEMQ_FULL,
    GX_PERF1_VC_MISSQ_FULL,
    GX_PERF1_VC_MEMREQ_FULL,
    GX_PERF1_VC_STATUS7,
    GX_PERF1_VC_MISSREP_FULL,
    GX_PERF1_VC_STREAMBUF_LOW,
    GX_PERF1_VC_ALL_STALLS,
    GX_PERF1_VERTICES,
    GX_PERF1_FIFO_REQ,
    GX_PERF1_CALL_REQ,
    GX_PERF1_VC_MISS_REQ,
    GX_PERF1_CP_ALL_REQ,
    GX_PERF1_CLOCKS,
    GX_PERF1_NONE,
};

GXMetricStats g_GXMetricStats;
s32 gxPerfResetTimer = 1;
DECL_SECT(".sdata") s32 gxPerfSelected[3] = { 0, 0, 0 };
volatile u32 gxPerfOverlayEnabled;

void setGXPerfOverlayEnabled(s32 enable) {
    gxPerfOverlayEnabled = enable;
}

void drawGXPerfOverlay(void) {
    if (gxPerfOverlayEnabled == 0) {
        return;
    }
}

void readGXPerfMetrics(void) {
    int i;

    if (gxPerfOverlayEnabled != 0) {
        GXSetDrawSync(0xABCD);
        while (GXReadDrawSync() != 0xABCD) {
        }
        GXReadGPMetric(&g_GXMetricStats.cur[0], &g_GXMetricStats.cur[1]);
        GXReadVCacheMetric(&g_GXMetricStats.cur[2], &g_GXMetricStats.cur[3], &g_GXMetricStats.cur[4]);
        GXReadPixMetric(&g_GXMetricStats.cur[5], &g_GXMetricStats.cur[6], &g_GXMetricStats.cur[7],
                        &g_GXMetricStats.cur[8], &g_GXMetricStats.cur[9], &g_GXMetricStats.cur[10]);
        if (--gxPerfResetTimer == 0) {
            memset(g_GXMetricStats.max, 0, sizeof(g_GXMetricStats.max));
            memset(g_GXMetricStats.min, 0xFF, sizeof(g_GXMetricStats.min));
            gxPerfResetTimer = METRIC_RESET_FRAMES;
        }
        i = METRIC_COUNT;
        while (i-- != 0) {
            if (g_GXMetricStats.min[i] > g_GXMetricStats.cur[i]) {
                g_GXMetricStats.min[i] = g_GXMetricStats.cur[i];
            }
            if (g_GXMetricStats.max[i] < g_GXMetricStats.cur[i]) {
                g_GXMetricStats.max[i] = g_GXMetricStats.cur[i];
            }
        }
    }
}

void selectGXPerfCounters(void) {
    if (gxPerfOverlayEnabled != 0) {
        GXSetGPMetric(gxPerf0Counters[gxPerfSelected[0]], gxPerf1Counters[gxPerfSelected[1]]);
        GXClearGPMetric();
        if (gxPerf0Counters[gxPerfSelected[0]] == GX_PERF0_CLOCKS) {
            GXReadGP0Metric();
        }
        if (gxPerf1Counters[gxPerfSelected[1]] == GX_PERF1_CLOCKS) {
            GXReadGP1Metric();
        }
        GXSetVCacheMetric(GX_VC_ALL);
        GXClearVCacheMetric();
        GXClearPixMetric();
    }
}

s32 setGXPerfCounter(s32 which, s32 value) {
    s32 count = (which != 0) ? GX_PERF1_COUNT : GX_PERF0_COUNT;

    if (value >= count) {
        value = 0;
    } else if (value < 0) {
        value = count - 1;
    }
    if (value != gxPerfSelected[which]) {
        gxPerfSelected[which] = value;
        memset(g_GXMetricStats.max, 0, sizeof(g_GXMetricStats.max));
        memset(g_GXMetricStats.min, 0xFF, sizeof(g_GXMetricStats.min));
        gxPerfResetTimer = METRIC_RESET_FRAMES;
    }
    return value;
}

s32 getGXPerfCounter(s32 which) {
    return gxPerfSelected[which];
}
