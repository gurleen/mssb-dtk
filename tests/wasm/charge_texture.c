// Give the isolated charge routine its actor, two slots and one queued task.
#include "../../src/game/batting/charge_effects.c"

__typeof__(hugeAnimStruct) hugeAnimStruct;
__typeof__(g_SceneEffects) g_SceneEffects;
__typeof__(g_System) g_System;
__typeof__(currentDrawingItem) currentDrawingItem;
__typeof__(drawBufferIndex) drawBufferIndex;
static AnimObject actor;
static ChargeGlowNode trail;

u8* texture(void) { return chargeTexData; }
ChargeSlot* slots(void) { return chargeSlots; }
ChargeGlowNode* task(void) { return &trail; }

void setup(int id, int slot, int timer, int flagged, int mode) {
    g_System.animationsFrozen = mode == 1;
    hugeAnimStruct.objects[id] = mode == 2 ? NULL : &actor;
    chargeSlots[1 - slot].actorIndex = -1;
    chargeSlots[slot].actorIndex = mode == 3 ? -1 : id;
    chargeSlots[slot].burstTimer = timer;
    chargeSlots[slot].phase = -1.0f;
    g_SceneEffects.chargeGlowActive[slot] = flagged;
    chargeDrawItems[0] = chargeDrawItems[1] = NULL;
    actor.tevCallback = NULL;
}

int flags(int slot) {
    return g_SceneEffects.chargeGlowActive[slot] | ((actor.tevCallback == (void*)chargeTex_addTevStage) << 1);
}
