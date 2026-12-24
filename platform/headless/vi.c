/* Video output and the clock. A retrace passes when the game waits for one, and nothing else moves time. */
#include "platform.h"
#include "Dolphin/os.h"
#include "Dolphin/vi.h"

#define TICKS_PER_RETRACE 675000 /* 1/60 s at 40.5 MHz */

static OSTime now = 0x0010000000000000;
static u32 retraceCount;
static VIRetraceCallback preRetrace, postRetrace;

OSTime OSGetTime() { return now; }
OSTick OSGetTick() { return (OSTick)now; }

void platformRetrace(void) {
    platformSkipOpening();
    now += TICKS_PER_RETRACE;
    retraceCount++;
    platformCardRetrace();
    if (preRetrace != NULL) {
        preRetrace(retraceCount);
    }
    if (postRetrace != NULL) {
        postRetrace(retraceCount);
    }
    platformReportProgress(retraceCount);
    hostRetrace(retraceCount);
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback) {
    VIRetraceCallback old = preRetrace;

    preRetrace = callback;
    return old;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback) {
    VIRetraceCallback old = postRetrace;

    postRetrace = callback;
    return old;
}

void VIWaitForRetrace(void) { platformRetrace(); }
u32 VIGetTvFormat(void) { return VI_NTSC; }
u32 VIGetDTVStatus(void) { return 0; }
u32 VIGetNextField(void) { return 0; }
void VIInit(void) { }
void VIFlush(void) { }
void VIConfigure(const struct _GXRenderModeObj* mode) { }
void VISetNextFrameBuffer(void* buffer) { }
void VISetBlack(BOOL black) { }
