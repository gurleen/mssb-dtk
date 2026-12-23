#include "menus/system/menu_utils.h"
#include "main/text/text.h"
#include "main/team_management/character_tables.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_menu_utils
#include "header_rep_data.h"


// .text:0x00001554 size:0x24 mapped:0x806405E8
u32 menuRandomNext(void) {
    return (menuRandomSeed = menuRandomSeed * 0x5D588B65 + 1);
}

static inline s32 nextMenuRandom(void) {
    menuRandomSeed = menuRandomSeed * 0x5D588B65 + 1;
    return menuRandomSeed >> 16;
}

// .text:0x000014F8 size:0x5C mapped:0x8064058C
// Both ends are included.
int randomRange(int a, int b) {
    int min;
    int value;
    int count;

    if (a == b) {
        return a;
    }
    if (a <= b) {
        min = a;
    } else {
        min = b;
        b = a;
    }
    value = nextMenuRandom();
    count = b - min + 1;
    value %= count;
    value += min;
    return value;
}

// Widths of the large font, as text.c draws them: a cell is 22 (FONT_SIZE_LARGE) and a half space is 11.
#define GLYPH_CELL_WIDTH 0x16
#define GLYPH_HALF_SPACE_WIDTH 0xB

// .text:0x0000148C size:0x6C mapped:0x80640520
int glyphStringWidth(u16 *s) {
    int width = 0;
    u16 c;

    while (1) {
        c = *s++;
        if (c & TEXT_CONTROL_FLAG) {
            switch (c & TEXT_CONTROL_MASK) {
            case TEXT_CODE_END:
                goto done; // a return here adds a branch
            case TEXT_CODE_HALF_SPACE:
                width += GLYPH_HALF_SPACE_WIDTH;
                break;
            case TEXT_CODE_SPACE:
                width += GLYPH_CELL_WIDTH;
                break;
            }
        } else if (c & TEXT_GLYPH_DIRECT_FLAG) {
            width += GLYPH_CELL_WIDTH;
        } else {
            width += 0xB;
        }
    }

done:
    return width;
}

// .text:0x0000145C size:0x30 mapped:0x806404F0
int glyphStringEquals(u16 *a, u16 *b) {
    u16 ca;
    u16 cb;

    do {
        ca = *a++;
        cb = *b++;
        if (ca != cb) {
            return 0;
        }
    } while (ca != (TEXT_CONTROL_FLAG | TEXT_CODE_END));

    return 1;
}

// .text:0x00001354 size:0x108 mapped:0x806403E8
void insertionSortByKey(SortRecord *arr, int n, BOOL descending) {
    u32 i;
    u32 j;

    if (n < 2) {
        return;
    }

    if (descending == FALSE) {
        for (i = 0; i < n; i++) {
            j = i;
            while (j >= 1 && arr[j - 1].key > arr[j].key) {
                SortRecord tmp = arr[j - 1];
                arr[j - 1] = arr[j];
                arr[j] = tmp;
                j--;
            }
        }
    } else {
        for (i = 0; i < n; i++) {
            j = i;
            while (j >= 1 && arr[j - 1].key < arr[j].key) {
                SortRecord tmp = arr[j - 1];
                arr[j - 1] = arr[j];
                arr[j] = tmp;
                j--;
            }
        }
    }
}

// .text:0x00001328 size:0x2C mapped:0x806403BC
void addSaturateS32(u32 *p, u16 v) {
    if (*p + v > S32_MAX) {
        *p = S32_MAX;
    } else {
        *p = *p + v;
    }
}

// .text:0x000012F8 size:0x30 mapped:0x8064038C
void addSaturateU16(u16 *p, int v) {
    if (*p + (u16)v > U16_MAX) {
        *p = U16_MAX;
    } else {
        *p = *p + v;
    }
}

// .text:0x000012CC size:0x2C mapped:0x80640360
void addSaturateU8(u8 *p, int v) {
    if (*p + (u16)v > U8_MAX) {
        *p = U8_MAX;
    } else {
        *p = *p + v;
    }
}

// .text:0x000012A0 size:0x2C mapped:0x80640334
void addSaturateS16(s16 *p, int v) {
    if (*p < S16_MAX - (s16)v) {
        *p = *p + v;
    } else {
        *p = S16_MAX;
    }
}

// .text:0x00001258 size:0x48 mapped:0x806402EC
u32 readValueBySize(u8 *p, int off, int type) {
    u32 val = 0;

    switch (type) {
    case 1:
        val = *(u8 *)(off + (uptr)p);
        break;
    case 2:
        val = *(u16 *)(p + off);
        break;
    case 4:
        val = *(u32 *)(p + off);
        break;
    }

    return val;
}

// .text:0x00001254 size:0x4 mapped:0x806402E8
void fn_2_1254(void) {
    return;
}
