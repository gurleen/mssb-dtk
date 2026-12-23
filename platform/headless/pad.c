/* Controllers. The host plays them from a script. Without one, all four ports are empty. */
#include "platform.h"
#include "Dolphin/pad.h"
#include "Dolphin/si.h"

BOOL PADInit(void) { return TRUE; }
BOOL PADReset(u32 mask) { return TRUE; }
BOOL PADRecalibrate(u32 mask) { return TRUE; }
void PADControlMotor(s32 port, u32 command) { }
void SISetSamplingRate(u32 msec) { }

u32 PADRead(PADStatus* status) {
    __builtin_memset(status, 0, sizeof(PADStatus) * PAD_CHANMAX);
    for (int i = 0; i < PAD_CHANMAX; i++) {
        status[i].err = PAD_ERR_NO_CONTROLLER;
    }
    return hostReadPads(status);
}
