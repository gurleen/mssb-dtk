/* Byte order of the save on the memory card. docs/asset_formats.md describes it. mcard.c and save_data.c call these around
 * the checksums and the copies, through SAVE_TO_CARD and SAVE_TO_HOST in main/mcard/save.h. */
#include "types.h"

#ifdef LITTLE_ENDIAN_CPU

#define g_MinigameRecords minigameRecordBytes /* save.h has it as bytes */
#include "main/mcard/save.h"
#undef g_MinigameRecords
#include "game/minigame/minigame_framework.h"

static void halves(void* data, u32 count) {
    for (u16* half = data; count != 0; count--, half++) {
        *half = BE16(*half);
    }
}

static void words(void* data, u32 count) {
    for (u32* word = data; count != 0; count--, word++) {
        *word = BE32(*word);
    }
}

/* The numbers from one member up to another, which is not included. */
#define SPAN(type, first, last) (OFFSET_OF(type, last) - OFFSET_OF(type, first))
#define WORDS(object, type, first, last) words(&(object)->first, SPAN(type, first, last) / 4)
#define HALVES(object, type, first, last) halves(&(object)->first, SPAN(type, first, last) / 2)

/* The save has pointers in it. A console puts back only half of those to scoutFlagTables after it loads a save, so each one has to
 * be the console's address, which never changes in this version of the game. The functions are set again before each call. Theirs are
 * only NULL or not: any address does for the card, and a console's stays as it is in memory. */
#define CONSOLE_ADDRESS 0x80000000u /* the first */
#define CONSOLE_SCOUT_FLAG_TABLES 0x801094E4u /* GYQE01 */
#define SCOUT_FLAG_TABLES_SIZE ((NUM_CHOOSABLE_CHARACTERS + 1) * sizeof(ScoutFlagTable))

static void pointerToCard(void* place) {
    u32 value = *(u32*)place;
    u32 table = value - (u32)scoutFlagTables;

    if (table < SCOUT_FLAG_TABLES_SIZE) {
        value = CONSOLE_SCOUT_FLAG_TABLES + table;
    } else if (value != 0 && value < CONSOLE_ADDRESS) {
        value = CONSOLE_ADDRESS;
    }
    *(u32*)place = BE32(value);
}

static void pointerToHost(void* place) {
    u32 value = BE32(*(u32*)place);
    u32 table = value - CONSOLE_SCOUT_FLAG_TABLES;

    if (table < SCOUT_FLAG_TABLES_SIZE) {
        value = (u32)scoutFlagTables + table;
    }
    *(u32*)place = value;
}

static void swapChallenge(ChallengeState* state, void (*pointer)(void* place)) {
    for (int i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        pointer(&state->characters[i].scoutFlagPointer);
        pointer(&state->carriedCharacters[i].scoutFlagPointer);
    }
    for (int i = 0; i < CHALLENGE_MAP_ACTOR_COUNT; i++) {
        MapActor* actor = &state->mapActors[i];

        WORDS(actor, MapActor, pos, _58);
        WORDS(actor, MapActor, startX, step);
        HALVES(actor, MapActor, step, speedStat);
        pointer(&actor->handler);
    }
    for (int i = 0; i < CHALLENGE_MAP_OBJECT_COUNT; i++) {
        MapObject* object = &state->mapObjects[i];

        WORDS(object, MapObject, pos, _48);
        WORDS(object, MapObject, index, step);
        HALVES(object, MapObject, step, _96);
        halves(&object->timerFrames, 1);
        halves(&object->fadeStatus, 1);
        halves(&object->drawStep, 1);
        pointer(&object->handler);
    }
    for (int i = 0; i < PLAYERS_PER_TEAM; i++) {
        halves(&state->savedLineup[i].charID, 1);
    }
    for (int i = 0; i < ARRAY_COUNT(state->mapNodes); i++) {
        halves(&state->mapNodes[i].index, 1);
    }
    words(&state->gamesPlayed, 1);
    HALVES(state, ChallengeState, coins, itemOwned);
}

static void swapSave(SaveImage* save, void (*pointer)(void* place)) {
    MinigameRecords* records = (MinigameRecords*)save->options.minigameRecords;

    halves(&save->header, 2);
    for (int i = 0; i < ARRAY_COUNT(records->scores); i++) {
        for (int j = 0; j < ARRAY_COUNT(records->scores[0]); j++) {
            words(&records->scores[i][j].score, 1);
            halves(&records->scores[i][j].count, 2);
        }
    }
    for (int i = 0; i < ARRAY_COUNT(records->grandPrixBest); i++) {
        halves(records->grandPrixBest[i].vals, ARRAY_COUNT(records->grandPrixBest[i].vals));
    }
    words(&save->options.loadingTipsShown, 1);
    for (int i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
        halves(&save->challenge[i].header, 2);
        swapChallenge(&save->challenge[i].state, pointer);
    }
    /* The checksum at 0x40 is in the bytes of _000, and mcard.c stores it big-endian. */
}

void saveToCard(SaveImage* save) {
    swapSave(save, pointerToCard);
}

void saveToHost(SaveImage* save) {
    swapSave(save, pointerToHost);
}

#endif
