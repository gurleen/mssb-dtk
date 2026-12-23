// 0x800A94C4-0x800A983C: controller reading and rumble, with its .data object
// (docs/splits.md, 2026-12-04 round 3; recalibrateControllers placed by default rule,
// 2026-12-10).
#include "mssbTypes.h"
#include "Dolphin/pad.h"
#include "main/system/controller_init.h"
#include "main/system/controller.h"

/* PadInput.rumbleState. The enum is declared here, in controller.c. */
typedef enum _RUMBLE_STATE {
    RUMBLE_STATE_IDLE = 0,
    RUMBLE_STATE_START_REQUESTED = 1,
    RUMBLE_STATE_RUNNING = 2
} RUMBLE_STATE;

PadSettings g_PadSettings = { 0, 12, 2, 0, 32, -50, 50 };
PadInput g_PadInput[PAD_MAX_CONTROLLERS];

void recalibrateControllers(void) {
    PadInput* port = g_PadInput;
    u32 mask = 0;
    s32 chan = 0;

    do {
        if (port->err == PAD_ERR_NONE) {
            mask |= PAD_CHAN0_BIT >> chan;
        }
        port++;
    } while (++chan < PAD_MAX_CONTROLLERS);
    PADRecalibrate(mask);
}

void readControllers(void) {
    u32 bits;
    u16 prev;
    PadSettings* cfg;
    u32 chan;
    PadInput* port;
    PADStatus* in;
    PADStatus status[PAD_MAX_CONTROLLERS];

    g_PadSettings.padBits = PADRead(status);
    PADClamp(status);
    in = status;
    port = g_PadInput;
    cfg = &g_PadSettings;
    for (chan = 0; chan < PAD_MAX_CONTROLLERS; chan++, port++, in++) {
        port->err = in->err;
        if (port->err == PAD_ERR_NO_CONTROLLER) {
            PADReset(PAD_CHAN0_BIT >> chan);
        }
        if (port->rumbleState == RUMBLE_STATE_START_REQUESTED) {
            port->rumbleState = RUMBLE_STATE_IDLE;
            if (port->rumbleStop == 0) {
                PADControlMotor(chan, PAD_MOTOR_STOP_HARD);
            } else {
                PADControlMotor(chan, PAD_MOTOR_RUMBLE);
                port->rumbleState = RUMBLE_STATE_RUNNING;
            }
        } else if (port->rumbleState == RUMBLE_STATE_RUNNING) {
            if (--port->rumbleTimer == 0) {
                port->rumbleState = RUMBLE_STATE_IDLE;
                PADControlMotor(chan, port->rumbleStop & ~PAD_MOTOR_RUMBLE);
            }
        }
        __memcpy(&port->triggerL, &in->triggerLeft, 4);
        __memcpy(&port->stickX, &in->stickX, 4);

        /* The main stick uses the high half of the mask and the C stick uses the low half. */
        bits = 0;
        bits |= (port->stickY < cfg->stickMin) << 18;
        bits |= (port->stickY > cfg->stickMax) << 19;
        bits |= (port->stickX < cfg->stickMin) << 16;
        bits |= (port->stickX > cfg->stickMax) << 17;
        bits |= (port->substickY < cfg->stickMin) << 2;
        bits |= (port->substickY > cfg->stickMax) << 3;
        bits |= port->substickX < cfg->stickMin;
        bits |= (port->substickX > cfg->stickMax) << 1;
        port->stickButtons = bits;
        prev = port->prev;
#ifdef __MWERKS__
        bits >>= cfg->stickShift;
#else // PowerPC gives 0 for the first value, 32
        bits = cfg->stickShift < 32 ? bits >> cfg->stickShift : 0;
#endif
        port->hold = in->button | bits;
        port->prev = port->hold;
        port->trg = port->hold & ~prev;
        port->rep = port->trg;
        if (port->prev == prev) {
            if (port->repeatDelay < 0) {
                if (--port->repeatTimer <= 0) {
                    port->rep = port->prev;
                    port->repeatTimer = cfg->repeatRate;
                }
            } else if (--port->repeatDelay < 0) {
                port->rep = port->prev;
                port->repeatTimer = cfg->repeatRate;
            }
        } else {
            port->repeatDelay = cfg->repeatDelay;
        }
    }
}

void setStickDeadZone(s32 shift, s32 threshold) {
    g_PadSettings.stickShift = shift;
    g_PadSettings.stickMin = -threshold;
    g_PadSettings.stickMax = threshold;
}

void startRumble(s32 chan, u32 frames, u32 stop) {
    PadInput* port = &g_PadInput[chan];

    if (g_PadSettings.rumbleDisable & (1 << chan)) {
        return;
    }
    port->rumbleTimer = frames;
    port->rumbleStop = 0;
    if (frames != 0) {
        port->rumbleStop = stop;
    }
    port->rumbleState = RUMBLE_STATE_START_REQUESTED;
}
