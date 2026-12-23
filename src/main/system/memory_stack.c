#include "main/system/memory_stack.h"

#define HEADER(block) ((MemoryStackHeader*)(block) - 1)
#define ROUND_UP4(n) (((n) + 3) & ~3)

MemoryStack g_MemoryStack;

void freeAlignedMemoryBlock(void* block) {
    g_MemoryStack.hi = HEADER(block)->prevEnd;
    g_MemoryStack.freeSize = g_MemoryStack.hi - g_MemoryStack.lo;
}

void* allocateAlignedMemoryBlock(int alignment, int size) {
    u8* hi = g_MemoryStack.hi;
    u8* block = (u8*)((uptr)(hi - ROUND_UP4(size)) & -alignment);
    u8* newHi = block - sizeof(MemoryStackHeader);
    s32 freeSize = newHi - g_MemoryStack.lo;
    MemoryStackHeader* header = HEADER(block);

    header->prevEnd = hi;
    header->size = hi - newHi;
    g_MemoryStack.freeSize = freeSize;
    g_MemoryStack.hi = newHi;
    return block;
}

void resizeMemoryBlock(void* block, int size) {
    u8* prev = HEADER(block)->prevEnd;
    s32 blockSize;

    size = ROUND_UP4(size);
    blockSize = (u8*)block - prev;
    size += blockSize;
    blockSize = size;
    g_MemoryStack.lo = prev + blockSize;
    g_MemoryStack.freeSize = g_MemoryStack.hi - g_MemoryStack.lo;
    HEADER(block)->size = blockSize;
}

void freeMemoryBlock(void* block) {
    g_MemoryStack.lo = HEADER(block)->prevEnd;
    g_MemoryStack.freeSize = g_MemoryStack.hi - g_MemoryStack.lo;
}

void* _OSAllocFromHeap(s32 alignment, s32 size) {
    uptr rounded;
    u8* lo;
    u8* block;
    s32 used;
    s32 freeSize;
    MemoryStackHeader* header;

    rounded = ROUND_UP4(size);
    lo = g_MemoryStack.lo;
    block = (u8*)(-alignment & ((uptr)lo + alignment + (sizeof(MemoryStackHeader) - 1)));
    used = block - lo;
    used += rounded;
    rounded += (uptr)block;
    freeSize = g_MemoryStack.hi - (u8*)rounded;
    header = HEADER(block);
    header->prevEnd = lo;
    header->size = used;
    g_MemoryStack.freeSize = freeSize;
    g_MemoryStack.lo = (u8*)rounded;
    return block;
}

void setMemoryStackHi(void* hi) {
    g_MemoryStack.hi = hi;
    g_MemoryStack.freeSize = g_MemoryStack.hi - g_MemoryStack.lo;
}

void setMemoryStackLo(void* lo) {
    g_MemoryStack.lo = lo;
    g_MemoryStack.freeSize = g_MemoryStack.hi - g_MemoryStack.lo;
}

void setMemoryStackRange(int lo, int hi) {
    g_MemoryStack.lo = (u8*)lo;
    g_MemoryStack.hi = (u8*)hi;
    g_MemoryStack.freeSize = hi - lo;
}
