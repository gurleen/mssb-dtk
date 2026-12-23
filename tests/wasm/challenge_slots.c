// Build the model lists and timers with the WebAssembly compiler's struct layout.
#include "../../src/debug/character_viewer.c"

__typeof__(hugeAnimStruct) hugeAnimStruct;
static struct {
    ActorObjectTable table;
    ActorObjectEntry more[2]; // entries 1 and 2
} model, destination;
static Actor lists[4];
static sBone nodes[3][3];
static sBone* links[3][3];
static MorphTrackState timers[2];

Actor* listAddress(int index) {
    return &lists[index];
}

MorphTrackState* timerAddress(int index) {
    return &timers[index];
}

void setup(int character, int hand, int mode, int first, int second, int masks, int cancel) {
    CharacterModel* actor = &hugeAnimStruct.poolObjects[0];
    gStopCharacterTask = cancel;
    gCharViewSlot = 0;
    gLeftHanded = hand;
    gCharViewScene.characters[0] = character;
    gMotionSelection[0].category = mode;
    gHandTracks[1] = first ? &timers[0] : NULL;
    gHandTracks[2] = second ? &timers[1] : NULL;
    hugeAnimStruct.actorTables[0] = &destination.table;
    destination.table.entries[0].actor = &lists[3];
    gHandModels = &model.table;
    actor->fieldingArm = 0xFF;
    for (int i = 0; i < 120; i++) {
        actor->partBones[i] = 0x1200 + 3 * i;
    }
    for (int i = 0; i < 3; i++) {
        model.table.entries[i].actor = &lists[i];
        lists[i].totalBones = 3;
        lists[i].boneArray = links[i];
        for (int j = 0; j < 3; j++) {
            links[i][j] = &nodes[i][j];
            nodes[i][j].dispObj = masks & (1 << (3 * i + j)) ? (void*)actor : NULL;
        }
    }
}

int side(void) {
    return hugeAnimStruct.poolObjects[0].fieldingArm;
}

int cancelled(void) {
    return gStopCharacterTask;
}
