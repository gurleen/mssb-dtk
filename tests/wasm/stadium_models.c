// Provide storage for the stadium loader and the callbacks it installs.
#include "../../src/game/stadium/sta_c5.c"

__typeof__(hugeAnimStruct) hugeAnimStruct;
__typeof__(g_d_GameSettings) g_d_GameSettings;
__typeof__(g_Ball) g_Ball;
__typeof__(g_Fielders) g_Fielders;
__typeof__(g_FieldingLogic) g_FieldingLogic;
__typeof__(g_GameLogic) g_GameLogic;
__typeof__(inningSetting) inningSetting;
__typeof__(stadiumObjectCollision) stadiumObjectCollision;
__typeof__(stadiumHazardSoundIDBases) stadiumHazardSoundIDBases;
__typeof__(stadiumHazardSoundMix) stadiumHazardSoundMix;
__typeof__(toyFieldHazardSoundMix) toyFieldHazardSoundMix;
__typeof__(screenBlurState) screenBlurState;
__typeof__(drawBufferIndex) drawBufferIndex;

_Static_assert(sizeof(StadiumObject) == 0xE8, "draw stride");
_Static_assert(sizeof(ActorObjectEntry) == 0x90, "model stride");

static void* files[54];
static u8 counters[10];

void** setup(int mode, int pitchers, int balls, int obstacles) {
    int i;

    g_d_GameSettings.GameModeSelected = mode;
    brokenBarrelActor = firstBarrelActor = lowerSurfaceObj = 0;
    firstKlaptrapObj = klaptrapCount = firstBarrelObj = 0;
    barrelObjCount = firstCannonObj = cannonCount = 0;
    stadiumObjectCollision.boundingBoxCount = 0;
    for (i = 0; i < 6; i++) {
        barrelPlacements[i].type = i < pitchers ? 0 : 6;
        barrelLauncherPlacements[i].type = i < balls ? 1 : 6;
        klaptrapPlacements[i].type = i < obstacles ? 2 : 6;
        klaptrapPlacements[i]._12 = 1;
    }
    // The loaders record these file handles without dereferencing them.
    for (i = 0; i < 54; i++) {
        files[i] = (void*)(0x100000 + i * 32);
    }
    return files;
}

u8* result(void) {
    counters[0] = brokenBarrelActor;
    counters[1] = firstBarrelActor;
    counters[2] = lowerSurfaceObj;
    counters[3] = firstKlaptrapObj;
    counters[4] = klaptrapCount;
    counters[5] = firstBarrelObj;
    counters[6] = barrelObjCount;
    counters[7] = firstCannonObj;
    counters[8] = cannonCount;
    counters[9] = stadiumObjectCollision.propCount;
    return counters;
}
