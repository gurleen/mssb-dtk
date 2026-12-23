#include "Dolphin/gd/GDTexture.h"
#include "Dolphin/os.h"
#include "Dolphin/OS/OSCache.h"

// 0x800A1A70-0x800A2B5C: the Dolphin SDK GD (display-list) library as linked into
// the game: GDBase plus the BP-register writers used by graphics/sprt.c
// (docs/splits.md, 2026-11-21). The functions and data use the SDK names.

/* GX filter / wrap to hardware encoding, and the BP register ids of each texture map. */
DECL_SECT(".data") u8 GD2HWFiltConv[8] = {0, 4, 1, 5, 2, 6, 0, 0};
u8 GDTexMode0Ids[8] = {0x80, 0x81, 0x82, 0x83, 0xA0, 0xA1, 0xA2, 0xA3};
u8 GDTexMode1Ids[8] = {0x84, 0x85, 0x86, 0x87, 0xA4, 0xA5, 0xA6, 0xA7};
u8 GDTexImage0Ids[8] = {0x88, 0x89, 0x8A, 0x8B, 0xA8, 0xA9, 0xAA, 0xAB};
u8 GDTexImage3Ids[8] = {0x94, 0x95, 0x96, 0x97, 0xB4, 0xB5, 0xB6, 0xB7};
u8 GDTexTlutIds[8] = {0x98, 0x99, 0x9A, 0x9B, 0xB8, 0xB9, 0xBA, 0xBB};

GDOverflowCallback overflowcb;
GDCurrentDL* __GDCurrentDL;

#define SET_REG_FIELD(reg, size, shift, val) \
    ((reg) = ((u32)(reg) & ~(((1 << (size)) - 1) << (shift))) | ((u32)(val) << (shift)))

static inline void GDWriteBPCmd(u32 cmd) {
    __GDCheckOverflowed(1);
    __GDWriteU8(0x61);
    __GDCheckOverflowed(4);
    __GDWriteU32(cmd);
}

void GDInitGDLObj(GDCurrentDL* obj, u8* start, s32 len) {
    obj->begin = start;
    obj->pDisplayListData = start;
    obj->end = start + len;
    obj->length = len;
}

void GDPadCurr32(void) {
    u32 i = (u32)__GDCurrentDL->pDisplayListData & 31;

    if (i) {
        for (; i < 32; i++) {
            __GDWrite(0);
        }
    }
}

#pragma dont_inline on
void GDOverflowed(void) {
    if (overflowcb) {
        (*overflowcb)();
    }
}
#pragma dont_inline reset

void GDSetBlendMode(s32 type, u32 src, u32 dst, u32 op) {
    GDWriteBPCmd(0xFE00FFE3);
    GDWriteBPCmd(((type == 1 || type == 3) | ((type == 2) << 1) | (dst << 5) | (src << 8) | ((type == 3) << 11) | (op << 12)) | 0x41000000);
}

void GDSetAlphaCompare(u32 comp0, u8 ref0, u32 op, u32 comp1, u8 ref1) {
    GDWriteBPCmd((u32)ref0 << 0 | (u32)ref1 << 8 | (u32)comp0 << 16 | (u32)comp1 << 19 | (u32)op << 22 | (u32)0xF3 << 24);
}

void GDSetTexLookupMode(s32 id, u32 wrapS, u32 wrapT, u32 minFilt, u32 magFilt, f32 minLod, f32 maxLod, f32 lodBias,
                        u8 biasClamp, u8 edgeLod, u32 maxAniso) {
    GDWriteBPCmd((u32)wrapS << 0 | (u32)wrapT << 2 | (u32)(magFilt == GX_LINEAR) << 4 | (u32)GD2HWFiltConv[minFilt] << 5 |
                 (u32)!edgeLod << 8 | (u32)(u8)(s8)(lodBias * 32.0f) << 9 | (u32)maxAniso << 19 | (u32)biasClamp << 21 |
                 (u32)GDTexMode0Ids[id] << 24);
    GDWriteBPCmd((u32)(u8)(minLod * 16.0f) << 0 | (u32)(u8)(maxLod * 16.0f) << 8 | (u32)GDTexMode1Ids[id] << 24);
}

void GDSetTexImgAttr(s32 id, u16 width, u16 height, u32 format) {
    u32 reg = (GDTexImage0Ids[id] << 24) | ((format << 20) | ((width - 1) | ((height - 1) << 10)));

    GDWriteBPCmd(reg);
}

void GDSetTexImgPtr(s32 id, u32 imagePtr) {
    u32 reg = ((imagePtr - 0x80000000) >> 5) | (GDTexImage3Ids[id] << 24);

    GDWriteBPCmd(reg);
}

void GDSetTexTlut(s32 id, u32 tmemAddr, u32 format) {
    u32 reg = (GDTexTlutIds[id] << 24) | (((tmemAddr - 0x80000) >> 9) | (format << 10));

    GDWriteBPCmd(reg);
}

void GDSetTexCoordScale2(s32 coord, u16 sSize, u8 sBias, u8 sWrap, u16 tSize, u8 tBias, u8 tWrap) {
    GDWriteBPCmd(0xFE03FFFF);
    GDWriteBPCmd((u32)(sSize - 1) | (u32)sBias << 16 | (u32)sWrap << 17 | (u32)(0x30 + coord * 2) << 24);
    GDWriteBPCmd((u32)(tSize - 1) | (u32)tBias << 16 | (u32)tWrap << 17 | (u32)(0x31 + coord * 2) << 24);
}

void GDLoadTlut(u32 tlutPtr, u32 tmemAddr, u32 count) {
    GDWriteBPCmd(0xFEFFFF00);
    GDWriteBPCmd(0x0F000000);
    GDWriteBPCmd(0x64000000 | ((tlutPtr - 0x80000000) >> 5));
    GDWriteBPCmd(((tmemAddr - 0x80000) >> 9) | (count << 10) | 0x65000000);
    GDWriteBPCmd(0xFEFFFF00);
    GDWriteBPCmd(0x0F000000);
}
