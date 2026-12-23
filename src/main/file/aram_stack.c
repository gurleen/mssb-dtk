#include "main/file/aram_stack.h"
#include "string.h"

#define ARAM_START 0x00804000
#define ARAM_END   0x01000000

/* A two-ended allocator for audio RAM: blocks are pushed from the low end or
 * the high end and freed in the reverse order. Entry 0 of each side marks the
 * end of the range. */
AramStack aramStack;

void freeAramHigh(void)
{
    if (aramStack.highCount != 0)
    {
        aramStack.freeBytes += aramStack.high[aramStack.highCount].size;
        aramStack.high[aramStack.highCount--].size = aramStack.high[aramStack.highCount].addr = 0;
    }
}

u32 allocAramHigh(u32 size)
{
    u32 addr;
    u32 base;

    size = ALIGN_NEXT(size, 32);
    base = aramStack.high[aramStack.highCount].addr;
    aramStack.highCount++;

    addr = aramStack.high[aramStack.highCount].addr = base - size;
    aramStack.high[aramStack.highCount].size = size;

    aramStack.freeBytes = addr - (aramStack.low[aramStack.lowCount].addr + aramStack.low[aramStack.lowCount].size);

    return aramStack.high[aramStack.highCount].addr;
}

void freeAramLow(void)
{
    if (aramStack.lowCount != 0)
    {
        aramStack.freeBytes += aramStack.low[aramStack.lowCount].size;

        aramStack.low[aramStack.lowCount--].size = aramStack.low[aramStack.lowCount].addr = 0;
    }
}

u32 allocAramLow(u32 size)
{
    u32 addr;
    u32 base;

    size = ALIGN_NEXT(size, 32);
    base = aramStack.low[aramStack.lowCount].addr;
    addr = base + aramStack.low[aramStack.lowCount++].size;

    aramStack.low[aramStack.lowCount].addr = addr;
    aramStack.low[aramStack.lowCount].size = size;

    aramStack.freeBytes = aramStack.high[aramStack.highCount].addr - (addr + size);

    return aramStack.low[aramStack.lowCount].addr;
}

void initAramStack()
{
    memset(&aramStack, 0, sizeof(aramStack));
    aramStack.low[0].addr = ARAM_START;
    aramStack.high[0].addr = ARAM_END;
    aramStack.freeBytes = ARAM_END - ARAM_START;
}
