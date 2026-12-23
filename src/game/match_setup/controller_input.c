#include "game/match_setup/controller_input.h"
#define REP_HEADER_DATA_FN getRepHeaderData_controllerInput
#include "header_rep_data.h"
#include "game/math/vec_math.h"
#include "game/baserunning/runner.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "game/math/game_math.h"
#include "main/system/controller_init.h"


// Stick distance under STICK_DEAD_ZONE is ignored. Above it, the distance is scaled to 0..STICK_FULL_MAGNITUDE over STICK_MAX_RANGE.
#define STICK_DEAD_ZONE 16.0f
#define STICK_MAX_RANGE 56.0f
#define STICK_FULL_MAGNITUDE 0x40
// A trigger at or past this distance counts as pressed.
#define TRIGGER_PRESS_DISTANCE 120.0f

// .text:0x0006D4A0 size:0xC4 mapped:0x806AC534
void resetInputTrackers(void) {
    int i;
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        g_Controls[i].controlStickAngle = 0;
        g_Controls[i].controlStickMagnitude = 0;
        g_Controls[i].buttonInput = 0;
        g_Controls[i].newButtonInput = 0;
        g_Controls[i].repeatButtonInput = 0;
        g_Controls[i].right_left = 0;
        g_Controls[i].up_down = 0;
        g_Controls[i].rightTriggerDistance = 0;
        g_Controls[i].leftTriggerDistance = 0;
    }
    setStickDeadZone(0x10, 0x1e);
}

// .text:0x0006D304 size:0x19C mapped:0x806AC398
void UpdateControllerInputs(void) {
    int i;
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        InputStruct* c = &g_Controls[i];
        PadInput* src = &g_PadInput[i];
        E(u16, INPUT_BUTTON) prev;
        c->_0E = 0;
        prev = c->buttonInput;
        c->buttonInput = src->hold;
        c->newButtonInput = src->trg;
        c->repeatButtonInput = src->rep;
        c->right_left = src->stickX;
        c->up_down = src->stickY;
        c->leftTriggerDistance = src->triggerL;
        c->rightTriggerDistance = src->triggerR;
        if ((c->newButtonInput & INPUT_TRIGGER_L) && (prev & INPUT_TRIGGER_L)) {
            c->newButtonInput &= (u16)~INPUT_TRIGGER_L;
        }
        if (c->leftTriggerDistance >= TRIGGER_PRESS_DISTANCE) {
            if (!(prev & INPUT_TRIGGER_L)) {
                c->newButtonInput |= INPUT_TRIGGER_L;
            }
            c->buttonInput |= INPUT_TRIGGER_L;
        }
        if ((c->newButtonInput & INPUT_TRIGGER_R) && (prev & INPUT_TRIGGER_R)) {
            c->newButtonInput &= (u16)~INPUT_TRIGGER_R;
        }
        if (c->rightTriggerDistance >= TRIGGER_PRESS_DISTANCE) {
            if (!(prev & INPUT_TRIGGER_R)) {
                c->newButtonInput |= INPUT_TRIGGER_R;
            }
            c->buttonInput |= INPUT_TRIGGER_R;
        }
        InterpretControllerInputsIntoMagnitude(i);
    }
}

// .text:0x0006CD88 size:0x57C mapped:0x806ABE1C
void InterpretControllerInputsIntoMagnitude(int port) {
    s16 angle = -1;
    int magnitude;
    f32 z;
    f32 x;
    f32 mag;
    z = g_Controls[port].right_left;
    x = g_Controls[port].up_down;
    mag = dolsqrtf2(z * z + x * x) - STICK_DEAD_ZONE;
    if (mag <= 0.0f) {
        E(u16, INPUT_BUTTON) in = g_Controls[port].buttonInput;
        if ((in & INPUT_BUTTON_UP) && (in & INPUT_BUTTON_RIGHT)) {
            g_Controls[port].controlStickAngle = (SANG_ANG_90 / 2);
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if ((in & INPUT_BUTTON_UP) && (in & INPUT_BUTTON_LEFT)) {
            g_Controls[port].controlStickAngle = (SANG_ANG_90 + SANG_ANG_90 / 2);
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if ((in & INPUT_BUTTON_DOWN) && (in & INPUT_BUTTON_RIGHT)) {
            g_Controls[port].controlStickAngle = (SANG_ANG_270 + SANG_ANG_90 / 2);
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if ((in & INPUT_BUTTON_DOWN) && (in & INPUT_BUTTON_LEFT)) {
            g_Controls[port].controlStickAngle = (SANG_ANG_180 + SANG_ANG_90 / 2);
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if (in & INPUT_BUTTON_UP) {
            g_Controls[port].controlStickAngle = SANG_ANG_90;
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if (in & INPUT_BUTTON_RIGHT) {
            g_Controls[port].controlStickAngle = 0;
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if (in & INPUT_BUTTON_DOWN) {
            g_Controls[port].controlStickAngle = SANG_ANG_270;
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else if (in & INPUT_BUTTON_LEFT) {
            g_Controls[port].controlStickAngle = SANG_ANG_180;
            g_Controls[port].controlStickMagnitude = STICK_FULL_MAGNITUDE;
        } else {
            g_Controls[port].controlStickAngle = -1;
            g_Controls[port].controlStickMagnitude = 0;
        }
    } else {
        if (mag > STICK_MAX_RANGE) {
            mag = STICK_MAX_RANGE;
        }
        magnitude = (s16)(STICK_FULL_MAGNITUDE * mag / STICK_MAX_RANGE);
        if (magnitude != 0) {
            int r;
            f32 k;
            f32 scale = 0.27208483f;
            angle = radToShortAngle(atan2(x, z));
            r = angle % SANG_ANG_90;
            if (r > SANG_ANG_90 / 2) {
                r = SANG_ANG_90 - r;
            }
            k = ((f32)r / 512.0f) * scale;
            z += z * k;
            x += x * k;
            g_Controls[port].right_left = z;
            g_Controls[port].up_down = x;
            mag = dolsqrtf2(z * z + x * x) - STICK_DEAD_ZONE;
            if (mag > STICK_MAX_RANGE) {
                mag = STICK_MAX_RANGE;
            }
            magnitude = (s16)(STICK_FULL_MAGNITUDE * mag / STICK_MAX_RANGE);
        }
        g_Controls[port].controlStickAngle = angle;
        g_Controls[port].controlStickMagnitude = magnitude;
    }
}
