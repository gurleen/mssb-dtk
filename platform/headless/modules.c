/* The game's REL modules (menus.rel, game.rel). Both are part of the program from the start. Linking one puts its
 * variables back to their first values, which is what loading it again does on the console. The game still loads the
 * REL file, because its size decides where later heap blocks go, but only the header is used. */
#include "platform.h"
#include "Dolphin/os.h"
#include "Dolphin/OS/OSModule.h"
#include "mssbTypes.h"

/* module_edge.c defines these. The build script links it before and after the objects of each module. */
#define DECLARE_MODULE(name) \
    extern u8 name##_dataStart[], name##_dataEnd[], name##_bssStart[], name##_bssEnd[]; \
    void name##_prolog(void); \
    void name##_epilog(void)
DECLARE_MODULE(menus);
DECLARE_MODULE(game);

#define MODULE(id, name) {id, name##_dataStart, name##_dataEnd, name##_bssStart, name##_bssEnd, name##_prolog, name##_epilog}

static struct Module {
    OSModuleID id;
    u8 *dataStart, *dataEnd, *bssStart, *bssEnd;
    void (*prolog)(void);
    void (*epilog)(void);
    u8* firstData; /* .data as it was before the module ran */
} modules[] = {MODULE(2, menus), MODULE(3, game)};

static void swapWords(void* data, u32 size) {
    for (u32* word = data; word < (u32*)((u8*)data + size); word++) {
        *word = BE32(*word);
    }
}

void platformPrepareModule(void* image) {
    OSModuleHeader* header = image;

    swapWords(&header->info, sizeof(header->info));
    swapWords(&header->bssSize, 4 * sizeof(u32));
}

static struct Module* findModule(OSModuleID id) {
    for (u32 i = 0; i < ARRAY_COUNT(modules); i++) {
        if (modules[i].id == id) {
            return &modules[i];
        }
    }
    platformPanic("Unknown module %d", id);
}

BOOL OSLink(OSModuleInfo* info, void* bss) {
    OSModuleHeader* header = (OSModuleHeader*)info;
    struct Module* module = findModule(info->id);
    u32 size = module->dataEnd - module->dataStart;

    if (module->firstData == NULL) {
        module->firstData = (u8*)(__builtin_wasm_memory_grow(0, (size + 0xFFFF) >> 16) << 16);
        __memcpy(module->firstData, module->dataStart, size);
    }
    __memcpy(module->dataStart, module->firstData, size);
    __builtin_memset(module->bssStart, 0, module->bssEnd - module->bssStart);
    __builtin_memset(bss, 0, header->bssSize);
    header->prolog = (u32)module->prolog;
    header->epilog = (u32)module->epilog;
    return TRUE;
}

BOOL OSUnlink(OSModuleInfo* info) { return TRUE; }
