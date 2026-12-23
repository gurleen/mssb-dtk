#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "Dolphin/os.h"

DataVars gDataDecompressorValues;

#define LZSS_FLAG_SIZE 1
#define LZSS_BYTE_SIZE 8
#define LZSS_MINIMUM_REPETITION_SIZE 2

/*================================================================================*/

#define STRUCT_OFFSET(structName, memberField) \
    (size_t)(&((structName *)NULL)->memberField)

/*================================================================================*/

void SetReadParameters(AssetLoadInstructions *instructions, void *pCompressedData, void *pOutData, BOOL readInSegments)
{
    uint segmentSize;

    gDataDecompressorValues.RepetitionSize = instructions->compressionConstants >> 8;
    gDataDecompressorValues.LookBackSize = instructions->compressionConstants & 0xff;
    gDataDecompressorValues.CachedBytesToRead = gDataDecompressorValues.BytesToRead = instructions->originalDiskSize;

    if (!readInSegments)
    {
        segmentSize = ALIGN_NEXT(instructions->compressedSize, 32);
        gDataDecompressorValues.segmentCount = -1;
    }
    else
    {
        segmentSize = 0x20000;
        gDataDecompressorValues.segmentCount = 0;
    }

    // Set the top of the and bottom of the write to the same output
    gDataDecompressorValues.DataWriteBottom = pOutData;
    gDataDecompressorValues.DataWriteTop =  pOutData;
    gDataDecompressorValues.DataReadBottom = gDataDecompressorValues.CachedDataReadBottom = pCompressedData;

    gDataDecompressorValues.DataReadTop = (u8 *)pCompressedData + segmentSize;
    gDataDecompressorValues.error = 0;
    gDataDecompressorValues.ReadOffset = 0;
    gDataDecompressorValues.BitsInBuffer = 0;
    gDataDecompressorValues.bitBuffer = 0;
    gDataDecompressorValues.compressedFlag = instructions->compressionFlag;
    gDataDecompressorValues.ShouldWriteDataFlag = TRUE;
    OSResumeThread(&gDataDecompressorValues.t);
    return;
}

/*================================================================================*/

static u8 decompressThreadStack[0x1000];

void StartThreadForReadingFromDisk()
{
    OSCreateThread(&gDataDecompressorValues.t, ReadDataFromDisk, NULL, decompressThreadStack + sizeof(decompressThreadStack), sizeof(decompressThreadStack), 0x1f, 1);
    OSResumeThread(&gDataDecompressorValues.t);
}

/*================================================================================*/

void *ReadDataFromDisk(void *)
{
#if VERSION >= VERSION_JP // the demos do it for every file, below
    OSInitSemaphore(gDataDecompressorValues.s, 3);
#endif
    while (1)
    {
        gDataDecompressorValues.ShouldWriteDataFlag = FALSE;
#if VERSION < VERSION_JP // the demos set the semaphore up again for every file
        OSInitSemaphore(gDataDecompressorValues.s, 3);
#endif
        OSSuspendThread(&gDataDecompressorValues.t);

        switch (gDataDecompressorValues.compressedFlag - 1)
        {
        case 0:
            DecompressDiskData();
            break;
        }
    }
}

/*================================================================================*/

// Decompresses the game's LZSS stream until BytesToRead reaches 0. A copy that starts before the output buffer,
// or runs past the original size, sets `error` instead.
void DecompressDiskData(void)
{
    register DataVars *v;
    register s32 bytesLeft;
    register u8 *dst; // also the start of the output buffer in the bounds check
    register u8 *src; // also the literal's address and the old BytesToRead
    register u32 repetition;
    register u32 lookBack; // how far back a copy starts, at least 1
    u32 byte;
    u8 *start;  // where the copy starts

#ifdef __MWERKS__
    asm {
        lis v, gDataDecompressorValues@ha
        addi v, v, gDataDecompressorValues@l
    }
#else
    v = &gDataDecompressorValues;
#endif
    while (1)
    {
        // returns 0 or 1
        if (ReadBits(LZSS_FLAG_SIZE))
        {
            // a literal byte
            byte = ReadBits(LZSS_BYTE_SIZE);
            src = v->DataWriteTop;
            v->DataWriteTop = src + 1;
            *src = byte;
            v->BytesToRead--;
        }
        else
        {
            // a copy of earlier output
            lookBack = ReadBits(v->LookBackSize) + 1;
            repetition = ReadBits(v->RepetitionSize) + LZSS_MINIMUM_REPETITION_SIZE;
#ifdef __MWERKS__
            src = (u8 *)v->BytesToRead;
            asm { subf bytesLeft, repetition, src } // bytesLeft = src - repetition
#else
            bytesLeft = v->BytesToRead - repetition;
#endif
            v->BytesToRead = bytesLeft;
            start = v->DataWriteTop - lookBack;
            dst = v->DataWriteBottom;
            if (bytesLeft < 0 | start < dst)
            {
                break;
            }
            // byte by byte, so a copy can repeat its own output
#ifdef __MWERKS__
            asm {
                mr r27, lookBack
                mtctr repetition
            }
            dst = v->DataWriteTop;
        loop:
            asm { subf src, r27, dst } // src = dst - lookBack
            *dst++ = *src;
            asm { bdnz loop } // repeat `repetition` times
#else
            dst = v->DataWriteTop;
            do
            {
                *dst = *(dst - lookBack);
                dst++;
            } while (--repetition);
#endif
            v->DataWriteTop = dst;
        }
        if (v->BytesToRead == 0)
        {
            return;
        }
    }
    v->error = 1;
}

/*================================================================================*/

u32 ReadBits(u32 bits)
{
    int interrupts;
#if VERSION >= VERSION_US
    u8 bitsForNextBuffer;
#else
    int *offset;
#endif
    u32 bitsNeededToRead;
    u32 toReturn;

    if (gDataDecompressorValues.BitsInBuffer >= bits)
    {
        // we have enough bits in the buffer, just cycle them out
        gDataDecompressorValues.BitsInBuffer -= bits;
        // push out the top bits, and then move back to just hold the bottom bits, worse than a mask? maybe faster for cpu
        toReturn = gDataDecompressorValues.bitBuffer << (32 - bits) >> (32 - bits);
        gDataDecompressorValues.bitBuffer >>= bits;
    }
    else
    {
        // not enough bits, figure out how many we need
        bitsNeededToRead = bits - gDataDecompressorValues.BitsInBuffer;
        // the bits left in our buffer will be the top bits of our value
        toReturn = gDataDecompressorValues.bitBuffer << bitsNeededToRead;

        // make sure we have valid data?
        while (!gDataDecompressorValues.ReadOffset && !gDataDecompressorValues.segmentCount)
        {
            // nop
        }

#if VERSION >= VERSION_US
        // read a new u32 into our buffer
        gDataDecompressorValues.bitBuffer = BE32(*(u32 *)&gDataDecompressorValues.DataReadBottom[gDataDecompressorValues.ReadOffset]);
        // how many bits our next buffer will hold after we remove the rest of the current data
        bitsForNextBuffer = 32 - bitsNeededToRead;
        // push out most of the new bits, and be left with bottom bits of the buffer
        // `or` it into the result
        toReturn |= (gDataDecompressorValues.bitBuffer << bitsForNextBuffer) >> bitsForNextBuffer;

        // update the bit variables
        gDataDecompressorValues.BitsInBuffer = bitsForNextBuffer;
        // cycle out the used bits
        gDataDecompressorValues.bitBuffer >>= bitsNeededToRead;
        // update the read offset
        gDataDecompressorValues.ReadOffset += sizeof(u32);
#else
        // the same with ReadOffset not volatile, and BitsInBuffer used where the USA release has bitsForNextBuffer
        offset = &gDataDecompressorValues.ReadOffset;
        gDataDecompressorValues.bitBuffer = BE32(*(u32 *)&gDataDecompressorValues.DataReadBottom[*offset]);
        *offset += sizeof(u32);
        gDataDecompressorValues.BitsInBuffer = 32 - bitsNeededToRead;
        toReturn |= (gDataDecompressorValues.bitBuffer << gDataDecompressorValues.BitsInBuffer) >> gDataDecompressorValues.BitsInBuffer;
        gDataDecompressorValues.bitBuffer >>= bitsNeededToRead;
#endif

        // if we've read a full 32Kb
        if (gDataDecompressorValues.ReadOffset == 0x8000)
        {
            // update the read offset by moving the bottom pointer
            gDataDecompressorValues.ReadOffset = 0;
            gDataDecompressorValues.DataReadBottom += 0x8000;
            // If we've read too far, reset the pointer to the bottom of the array
            if (gDataDecompressorValues.DataReadBottom == gDataDecompressorValues.DataReadTop)
            {
                gDataDecompressorValues.DataReadBottom = gDataDecompressorValues.CachedDataReadBottom;
            }
            // signal a thread to update the cache of data to read
            interrupts = OSDisableInterrupts();
            gDataDecompressorValues.segmentCount--;
            OSSignalSemaphore((OSSemaphore*)&gDataDecompressorValues.s);
            OSRestoreInterrupts(interrupts);
        }
    }
    return toReturn;
}

/*================================================================================*/

#if VERSION >= VERSION_JP // the demos have no read timeout
s32 setDiskReadTimeout(u8 enable, s32 count)
{
    s32 prev;

    g_DiskLoader.timeoutOn = enable;
    prev = g_DiskLoader.timeoutReset;
    if (enable)
    {
        g_DiskLoader.timeoutReset = count;
    }
    return prev;
}
#endif

void aramWriteChunkCallback(u32 request)
{
    if (g_DiskLoader.remaining == 0)
    {
        g_DiskLoader.loadStatus.flags[0] = DVD_READ_DONE;
    }
    else
    {
        OSSignalSemaphore(&g_DiskLoader.aramSem);
    }
}

void resumeDiskChunkThread(u32 request)
{
    OSResumeThread(&g_DiskLoader.chunkThread);
}
