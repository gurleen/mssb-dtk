// Expose the emitter's bit fields using each target's native layout.
#include "../../src/game/minigame/minigame_effects.c"

static MGEffect effect;
static MGParticle pool[11];

_Static_assert(sizeof(MGParticle) == 0x54, "particle stride");

MGEffect* setup(int count) {
    effect.particles = pool;
    effect.texture = (u32)&effect;
    effect._14 = 0xA;
    effect.count = count;
    return &effect;
}

u32 countWord(void) {
    return (effect._14 << 12) | effect.count;
}
