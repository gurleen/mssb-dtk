#include "C3/skinning/SKNControl.h"
#include "C3/actor.h"
#include "C3/skinning.h"
#include "string.h"

sAccBuffers SKAccBuffers[2];
void* SKBuffers[4];

void SKNLoadFile(void* sknFile, void* pal) {
    sHdr* hdr = sknFile;
    SK1List* sk1;
    SK2List* sk2;
    SKAccList* acc;
    u32 i;

    if (hdr->sk1ListArray) {
        hdr->sk1ListArray = (SK1List*)((uptr)hdr->sk1ListArray + (uptr)hdr);
    }
    if (hdr->sk2ListArray) {
        hdr->sk2ListArray = (SK2List*)((uptr)hdr->sk2ListArray + (uptr)hdr);
    }
    if (hdr->skAccListArray) {
        hdr->skAccListArray = (SKAccList*)((uptr)hdr->skAccListArray + (uptr)hdr);
    }
    if (hdr->flushIndices) {
        hdr->flushIndices = (void*)((uptr)hdr->flushIndices + (uptr)hdr);
    }
    for (i = 0; i < hdr->numSk1List; i++) {
        sk1 = &hdr->sk1ListArray[i];
        sk1->vertSrc = (void*)((uptr)sk1->vertSrc + (uptr)hdr);
    }
    for (i = 0; i < hdr->numSk2List; i++) {
        sk2 = &hdr->sk2ListArray[i];
        sk2->vertSrc = (void*)((uptr)sk2->vertSrc + (uptr)hdr);
        sk2->weights = (void*)((uptr)sk2->weights + (uptr)hdr);
    }
    for (i = 0; i < hdr->numSkAccList; i++) {
        acc = &hdr->skAccListArray[i];
        acc->vertSrc = (void*)((uptr)acc->vertSrc + (uptr)hdr);
        acc->weights = (void*)((uptr)acc->weights + (uptr)hdr);
        acc->vertIndices = (void*)((uptr)acc->vertIndices + (uptr)hdr);
    }
    SKNInit();
}

#ifdef __MWERKS__ // clang-format off
asm void SKNFlushByIndex1(register u16* indices, register u32 count, register void* base) {
    nofralloc
    mtctr count
    subi indices, indices, 2
loop:
    lhzu r6, 2(indices)
    mulli r7, r6, 0x18
    dcbf r7, base
    bdnz loop
    blr
}

asm void SKNFlushByIndex2(register u16* indices, register u32 count, register void* base) {
    nofralloc
    mtctr count
    subi indices, indices, 2
loop:
    lhzu r6, 2(indices)
    add r7, r6, r6
    add r6, r7, r6
    add r6, r6, r6
    add r6, r6, r6
    dcbf r6, base
    bdnz loop
    blr
}

asm void SKNBzero32B(register void* base, register u32 size) {
    nofralloc
    li r0, 0
    srwi size, size, 5
    mtctr size
loop:
    dcbz r0, base
    addi base, base, 0x20
    bdnz loop
    blr
}
#else
void SKNFlushByIndex1(u16* indices, u32 count, void* base) {
    for (; count != 0; count--) {
        DCFlushRange((u8*)base + *indices++ * 0x18, 0x18);
    }
}

void SKNFlushByIndex2(u16* indices, u32 count, void* base) {
    for (; count != 0; count--) {
        DCFlushRange((u8*)base + *indices++ * 0xC, 0xC);
    }
}

void SKNBzero32B(void* base, u32 size) {
    memset(base, 0, size & ~0x1F);
}

// Stands in for the locked cache.
static u8 lockedCache[0x4000] __attribute__((aligned(32)));
#undef LC_BASE
#define LC_BASE lockedCache
#endif // clang-format on

enum { SKN_STRIDE_S16 = 6 * sizeof(s16), SKN_STRIDE_F32 = 6 * sizeof(f32) };

static sAccBuffers* GetAccBuffer(u8 buffer) {
    return &SKAccBuffers[buffer];
}

static inline void SKNLCAccTouchDataS16(u8 buffer, s16* src, u16* indices, u8* weights, u32 count) {
    u32 size = ((count * SKN_STRIDE_S16) + 0x1F) >> 5;

    LCLoadBlocks(GetAccBuffer(buffer)->src, src, size);
    size = ((count * 2) + 0x1F) >> 5;
    LCLoadBlocks(GetAccBuffer(buffer)->indices, indices, size);
    LCLoadBlocks(GetAccBuffer(buffer)->weights, weights, (count + 31) >> 5);
}

static inline void Skin1S16(SK1List* entry, void* vtx, u8 buffer, u32 size) {
    s16* vertices = (s16*)(entry->vertSrcOffset + (uptr)SKBuffers[buffer]);

    SKN1Vecs16Norms16GQR6(entry->m, vertices, vertices, entry->count);
    LCStoreData((void*)((uptr)entry->vertDst + (uptr)vtx), SKBuffers[buffer], size);
}

static inline void Skin2S16(SK2List* entry, void* vtx, u8 buffer, u32 size) {
    s16* vertices = (s16*)(entry->vertSrcOffset + (uptr)SKBuffers[buffer]);

    SKN2Vecs16Norms16NoTouchGQR6(entry->m0, entry->m1, SKBuffers[buffer + 1], vertices, vertices, entry->count);
    LCStoreBlocks((void*)((uptr)entry->vertDst + (uptr)vtx), SKBuffers[buffer], size);
}

static inline void LoadNextSK2(sHdr* hdr, u32 i, u16* sizes, u32 stride, u8 nextBuffer) {
    u32 blocks;
    blocks = (hdr->sk2ListArray[i + 1].count * stride + hdr->sk2ListArray[i + 1].vertSrcOffset + 31u) >> 5;
    LCLoadBlocks(SKBuffers[nextBuffer], hdr->sk2ListArray[i + 1].vertSrc, blocks);
    sizes[(i + 1) & 1] = blocks;
    SKNLC2TouchData(nextBuffer + 1, hdr->sk2ListArray[i + 1].weights, hdr->sk2ListArray[i + 1].count * 2);
}

static inline void Skin1F32(SK1List* entry, void* vtx, u8 buffer, u32 size) {
    s16* vertices = (s16*)(entry->vertSrcOffset + (uptr)SKBuffers[buffer]);

    SKN1Vecs16Norms16(entry->m, vertices, vertices, entry->count);
    LCStoreData((void*)((uptr)entry->vertDst + (uptr)vtx), SKBuffers[buffer], size);
}

static inline void Skin2F32(SK2List* entry, void* vtx, u8 buffer, u32 size) {
    s16* vertices = (s16*)(entry->vertSrcOffset + (uptr)SKBuffers[buffer]);

    SKN2Vecs16Norms16NoTouch(entry->m0, entry->m1, SKBuffers[buffer + 1], vertices, vertices, entry->count);
    LCStoreBlocks((void*)((uptr)entry->vertDst + (uptr)vtx), SKBuffers[buffer], size);
}

void SKNInit(void) {
    if (!(PPCMfhid2() & 0x10000000)) {
        DCInvalidateRange((void*)LC_BASE, 0x4000);
        LCEnable();
    }

    SKBuffers[0] = (void*)LC_BASE;
    SKBuffers[1] = (void*)(LC_BASE + 0x1000);
    SKBuffers[2] = (void*)(LC_BASE + 0x2000);
    SKBuffers[3] = (void*)(LC_BASE + 0x3000);

    SKAccBuffers[0].src = (s16*)LC_BASE;
    SKAccBuffers[0].indices = (u16*)(LC_BASE + 0x1000);
    SKAccBuffers[0].weights = (u8*)(LC_BASE + 0x1800);
    SKAccBuffers[1].src = (s16*)(LC_BASE + 0x2000);
    SKAccBuffers[1].indices = (u16*)(LC_BASE + 0x3000);
    SKAccBuffers[1].weights = (u8*)(LC_BASE + 0x3800);

    GQRSetup5(8, 4, 8, 4);
}

void SKNItS16(sBone** bones, sHdr* hdr, void* vtx) {
    u16 sizes[2];
    SK1List* sk1;
    SKAccList* acc;
    u32 i;
    SK2List* sk2;

    GQRSetup6(hdr->posNrmShift, 7, hdr->posNrmShift, 7);

    if (hdr->numSk1List != 0) {
        u32 firstBytes = hdr->sk1ListArray[0].vertSrcOffset + hdr->sk1ListArray[0].count * SKN_STRIDE_S16;
        LCLoadData(SKBuffers[0], hdr->sk1ListArray[0].vertSrc, firstBytes);
        sizes[0] = firstBytes;
        for (i = 0; i < hdr->numSk1List - 1; i++) {
            u32 nextBytes = hdr->sk1ListArray[i + 1].vertSrcOffset + hdr->sk1ListArray[i + 1].count * SKN_STRIDE_S16;
            LCLoadData(SKBuffers[((i + 1) & 1) * 2], hdr->sk1ListArray[i + 1].vertSrc, nextBytes);
            sizes[(i + 1) & 1] = nextBytes;
            sk1 = &hdr->sk1ListArray[i];
            PSMTXReorder(bones[sk1->boneIndex]->skinMtx, (f32 (*)[3])sk1->m);
            LCQueueWait(1);
            Skin1S16(sk1, vtx, (i & 1) * 2, sizes[i & 1]);
        }
        sk1 = &hdr->sk1ListArray[i];
        PSMTXReorder(bones[sk1->boneIndex]->skinMtx, (f32 (*)[3])sk1->m);
        Skin1S16(sk1, vtx, (i & 1) * 2, sizes[i & 1]);
    }

    if (hdr->numSk2List != 0) {
        u32 firstBytes = hdr->sk2ListArray[0].vertSrcOffset + hdr->sk2ListArray[0].count * SKN_STRIDE_S16;
        sizes[0] = SKNLC2TouchData(0, hdr->sk2ListArray[0].vertSrc, firstBytes);
        SKNLC2TouchData(1, hdr->sk2ListArray[0].weights, hdr->sk2ListArray[0].count * 2);
        for (i = 0; i < hdr->numSk2List - 1; i++) {
            sk2 = &hdr->sk2ListArray[i];
            LoadNextSK2(hdr, i, sizes, SKN_STRIDE_S16, ((i + 1) & 1) * 2);
            PSMTXReorder(bones[sk2->bone0Index]->skinMtx, (f32 (*)[3])sk2->m0);
            PSMTXReorder(bones[sk2->bone1Index]->skinMtx, (f32 (*)[3])sk2->m1);
            LCQueueWait(2);
            Skin2S16(sk2, vtx, (i & 1) * 2, sizes[i & 1]);
        }
        sk2 = &hdr->sk2ListArray[i];
        PSMTXReorder(bones[sk2->bone0Index]->skinMtx, (f32 (*)[3])sk2->m0);
        PSMTXReorder(bones[sk2->bone1Index]->skinMtx, (f32 (*)[3])sk2->m1);
        LCQueueWait(0);
        Skin2S16(sk2, vtx, (i & 1) * 2, sizes[i & 1]);
    }

    if (hdr->numSkAccList != 0) {
        if (hdr->skBzeroSize != 0) {
            SKNBzero32B((void*)((uptr)hdr->skBzeroBase + (uptr)vtx), (hdr->skBzeroSize + 0x1F) & 0x07FFFFFF);
        }
        SKNLCAccTouchDataS16(0, hdr->skAccListArray[0].vertSrc, hdr->skAccListArray[0].vertIndices,
                             hdr->skAccListArray[0].weights, hdr->skAccListArray[0].count);
        LCQueueWait(0);
        for (i = 0; i < hdr->numSkAccList - 1; i++) {
            SKNLCAccTouchDataS16((i + 1) & 1, hdr->skAccListArray[i + 1].vertSrc, hdr->skAccListArray[i + 1].vertIndices,
                                 hdr->skAccListArray[i + 1].weights, hdr->skAccListArray[i + 1].count);
            acc = &hdr->skAccListArray[i];
            PSMTXReorder(bones[acc->boneIndex]->skinMtx, (f32 (*)[3])acc->m);
            SKNAccVecs16Norms16Iu162(acc->m, acc->count, SKAccBuffers[i & 1].src, (s16*)((uptr)acc->vertDst + (uptr)vtx),
                                     SKAccBuffers[i & 1].indices, SKAccBuffers[i & 1].weights);
        }
        acc = &hdr->skAccListArray[i];
        PSMTXReorder(bones[acc->boneIndex]->skinMtx, (f32 (*)[3])acc->m);
        SKNAccVecs16Norms16Iu162(acc->m, acc->count, SKAccBuffers[i & 1].src, (s16*)((uptr)acc->vertDst + (uptr)vtx),
                                 SKAccBuffers[i & 1].indices, SKAccBuffers[i & 1].weights);
        DCStoreRange((void*)((uptr)hdr->skBzeroBase + (uptr)vtx), (hdr->skBzeroSize + 0x1F) & 0x07FFFFFF);
        if (hdr->flushCount != 0) {
            SKNFlushByIndex2(hdr->flushIndices, hdr->flushCount, (void*)((uptr)hdr->skAccListArray->vertDst + (uptr)vtx));
        }
    }
}

void SKNIt(sBone** bones, sHdr* hdr, void* vtx) {
    u16 sizes[2];
    SK1List* sk1;
    SKAccList* acc;
    u32 i;
    SK2List* sk2;

    GQRSetup7(hdr->posNrmShift, 0, hdr->posNrmShift, 0);

    if (hdr->numSk1List != 0) {
        u32 firstBytes = hdr->sk1ListArray[0].vertSrcOffset + hdr->sk1ListArray[0].count * SKN_STRIDE_F32;
        LCLoadData(SKBuffers[0], hdr->sk1ListArray[0].vertSrc, firstBytes);
        sizes[0] = firstBytes;
        for (i = 0; i < hdr->numSk1List - 1; i++) {
            u32 nextBytes = hdr->sk1ListArray[i + 1].vertSrcOffset + hdr->sk1ListArray[i + 1].count * SKN_STRIDE_F32;
            LCLoadData(SKBuffers[((i + 1) & 1) * 2], hdr->sk1ListArray[i + 1].vertSrc, nextBytes);
            sizes[(i + 1) & 1] = nextBytes;
            sk1 = &hdr->sk1ListArray[i];
            PSMTXReorder(bones[sk1->boneIndex]->skinMtx, (f32 (*)[3])sk1->m);
            LCQueueWait(1);
            Skin1F32(sk1, vtx, (i & 1) * 2, sizes[i & 1]);
        }
        sk1 = &hdr->sk1ListArray[i];
        PSMTXReorder(bones[sk1->boneIndex]->skinMtx, (f32 (*)[3])sk1->m);
        Skin1F32(sk1, vtx, (i & 1) * 2, sizes[i & 1]);
    }

    if (hdr->numSk2List != 0) {
        u32 firstBytes = hdr->sk2ListArray[0].vertSrcOffset + hdr->sk2ListArray[0].count * SKN_STRIDE_F32;
        sizes[0] = SKNLC2TouchData(0, hdr->sk2ListArray[0].vertSrc, firstBytes);
        SKNLC2TouchData(1, hdr->sk2ListArray[0].weights, hdr->sk2ListArray[0].count * 2);
        for (i = 0; i < hdr->numSk2List - 1; i++) {
            sk2 = &hdr->sk2ListArray[i];
            LoadNextSK2(hdr, i, sizes, SKN_STRIDE_F32, ((i + 1) & 1) * 2);
            PSMTXReorder(bones[sk2->bone0Index]->skinMtx, (f32 (*)[3])sk2->m0);
            PSMTXReorder(bones[sk2->bone1Index]->skinMtx, (f32 (*)[3])sk2->m1);
            LCQueueWait(2);
            Skin2F32(sk2, vtx, (i & 1) * 2, sizes[i & 1]);
        }
        sk2 = &hdr->sk2ListArray[i];
        PSMTXReorder(bones[sk2->bone0Index]->skinMtx, (f32 (*)[3])sk2->m0);
        PSMTXReorder(bones[sk2->bone1Index]->skinMtx, (f32 (*)[3])sk2->m1);
        LCQueueWait(0);
        Skin2F32(sk2, vtx, (i & 1) * 2, sizes[i & 1]);
    }

    if (hdr->numSkAccList != 0) {
        if (hdr->skBzeroSize != 0) {
            SKNBzero32B((void*)((uptr)hdr->skBzeroBase + (uptr)vtx), (hdr->skBzeroSize + 0x1F) & 0x07FFFFFF);
        }
        SKNLCAccTouchData(0, hdr->skAccListArray[0].vertSrc, hdr->skAccListArray[0].vertIndices,
                          hdr->skAccListArray[0].weights, hdr->skAccListArray[0].count);
        LCQueueWait(0);
        for (i = 0; i < hdr->numSkAccList - 1; i++) {
            SKNLCAccTouchData((i + 1) & 1, hdr->skAccListArray[i + 1].vertSrc, hdr->skAccListArray[i + 1].vertIndices,
                              hdr->skAccListArray[i + 1].weights, hdr->skAccListArray[i + 1].count);
            acc = &hdr->skAccListArray[i];
            PSMTXReorder(bones[acc->boneIndex]->skinMtx, (f32 (*)[3])acc->m);
            SKNAccVecs16Norms16Iu161(acc->m, acc->count, SKAccBuffers[i & 1].src, (s16*)((uptr)acc->vertDst + (uptr)vtx),
                                     SKAccBuffers[i & 1].indices, SKAccBuffers[i & 1].weights);
        }
        acc = &hdr->skAccListArray[i];
        PSMTXReorder(bones[acc->boneIndex]->skinMtx, (f32 (*)[3])acc->m);
        SKNAccVecs16Norms16Iu161(acc->m, acc->count, SKAccBuffers[i & 1].src, (s16*)((uptr)acc->vertDst + (uptr)vtx),
                                 SKAccBuffers[i & 1].indices, SKAccBuffers[i & 1].weights);
        DCStoreRange((void*)((uptr)hdr->skBzeroBase + (uptr)vtx), (hdr->skBzeroSize + 0x1F) & 0x07FFFFFF);
        if (hdr->flushCount != 0) {
            SKNFlushByIndex1(hdr->flushIndices, hdr->flushCount, (void*)((uptr)hdr->skAccListArray->vertDst + (uptr)vtx));
        }
    }
}
