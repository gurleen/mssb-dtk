#include "main/graphics/texture_header.h"
#include "main/ui/ui_records.h"

void convertTextureHeader(void* tex) {
    TextureRecord* entry;
    int i;

    entry = tex;
    i = 0;
    while (i < ((TextureHeader*)tex)->count) {
        if (entry->pixels != NULL) {
            entry->pixels = (void*)((uptr)tex + (uptr)entry->pixels);
        }
        if (entry->tlut != NULL) {
            entry->tlut = (void*)((uptr)tex + (uptr)entry->tlut);
        }
        entry++;
        entry->index = i;
        i++;
    }
}
