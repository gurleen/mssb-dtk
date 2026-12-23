#include "main/file/dvdsys.h"
#include "Dolphin/ar.h"
#include "Dolphin/dvd.h"
#include "Dolphin/OS/OSThread.h"
#include "Dolphin/OS/OSCache.h"
#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "main/file/dvd_cancel_callback1.h"
#include "main/file/dvd_cancel_callback2.h"
#include "main/system/memory_stack.h"
#include "main/graphics/graphic_state.h"
#include "main/file/convert_path.h"
#include "main/file/dvd_init.h"
#include "Dolphin/os.h"

enum {
    DVD_ARQ_OWNER = 2000,
    DVD_STREAM_CHUNK = 0x4000,
    DVD_READ_CHUNK = 0x8000,
    DVD_BUFFER_SIZE = 0x20000
};

static DVDFileInfo loaderFileInfo;
static u8 readThreadStack[0x1000];
static u8 chunkThreadStack[0x1000];

// Common .bss owned by this TU (0x803C6CF8). It is the only common between
// disk_read.c's and graphic.c's, and debug_font.c (the other unit there)
// does not use it. The 4 bytes after it align g_Graphic to 8.
LoadState g_DiskLoader;

void ignoreDriveStatus(void);
void diskReadCallback(s32 result, DVDFileInfo* fileInfo);
void* diskChunkThread(void* param);
void diskStreamReadCallback(s32 result, DVDFileInfo* fileInfo);

static inline void cancelPendingRead(void) {
    DVDCBCallback callback;

    g_DiskLoader.loadStatus.flags[0] = DVD_READ_IDLE;
    g_DiskLoader.driveStatus = 0;
    if ((s32)g_DiskLoader.loadStatus.flags[1] != DISK_LOAD_NONE_RUNNING) {
        if (g_DiskLoader.loadType == DISK_LOAD_DECOMPRESS || g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
            callback = cancelReadCallback1;
        } else {
            callback = cancelReadCallback2;
        }
        DVDCancelAsync(&g_DiskLoader.fileInfo->cBlock, callback);
        ARQRemoveOwnerRequest(DVD_ARQ_OWNER);
    }
}

void* manageFileReadingProcess(void* arg) {
    s8 status;
    s32 chunk;

    while (TRUE) {
        OSSleepThread(&g_Graphic.retraceQueue);
        g_DiskLoader.driveStatus = DVDGetDriveStatus();
        g_DiskLoader.driveStatusHandlers[(s8)g_DiskLoader.driveStatus + 1]();
#if VERSION >= VERSION_JP // the demos have no read timeout
        if (g_DiskLoader.timeoutOn && g_DiskLoader.loadStatus.flags[0] == DVD_READ_ACTIVE && g_DiskLoader.timeout != 0) {
            switch (US_JP(g_DiskLoader.driveStatus, (s8)g_DiskLoader.driveStatus)) {
#if VERSION >= VERSION_US
            case DVD_STATE_END:
                g_DiskLoader.timeout--;
                break;
            default:
                g_DiskLoader.timeout = g_DiskLoader.timeoutReset;
                break;
#else
            case DVD_STATE_END:
            case DVD_STATE_BUSY:
                g_DiskLoader.timeout--;
                break;
#endif
            }
        }
#endif
        switch (g_DiskLoader.loadStatus.flags[0]) {
        case DVD_READ_IDLE:
            break;
        case DVD_READ_RETRY:
            status = DVDGetCommandBlockStatus(&g_DiskLoader.fileInfo->cBlock);
            if ((status == DVD_STATE_END) | (status == DVD_STATE_CANCELED)) {
                g_DiskLoader.readOffset = 0;
                g_DiskLoader.readPtr = g_DiskLoader.bufStart;
                g_DiskLoader.remaining = g_DiskLoader.readSize;
#if VERSION >= VERSION_JP // the demos have no read timeout
                if (g_DiskLoader.timeoutOn) {
                    g_DiskLoader.timeout = g_DiskLoader.timeoutReset;
                }
#endif
                DVDFastOpen(g_DiskLoader.entryNum, g_DiskLoader.fileInfo);
                if (g_DiskLoader.loadType == DISK_LOAD_DECOMPRESS) {
                    SetReadParameters(g_DiskLoader.instr, g_DiskLoader.pendingBlock, g_DiskLoader.bufEnd, 1);
                } else if (g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
                    SetReadParameters(g_DiskLoader.instr, g_DiskLoader.pendingBlock, g_DiskLoader.bufEnd, 2);
                    g_DiskLoader.aramAddr = g_DiskLoader.aramBase;
                }
                chunk = g_DiskLoader.remaining >= DVD_READ_CHUNK ? DVD_READ_CHUNK : g_DiskLoader.remaining;
                g_DiskLoader.chunk = chunk;
                if (g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
                    DCInvalidateRange(g_DiskLoader.readPtr, chunk);
                    ARQPostRequest(&g_DiskLoader.aramReq[g_DiskLoader.aramReqIndex], DVD_ARQ_OWNER, ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_LOW,
                                   g_DiskLoader.aramAddr, (u32)g_DiskLoader.readPtr, ALIGN_NEXT(g_DiskLoader.chunk, ARQ_DMA_ALIGNMENT),
                                   (ARQCallback)resumeDiskChunkThread);
                    g_DiskLoader.aramReqIndex = (g_DiskLoader.aramReqIndex + 1) % (s32)ARRAY_COUNT(g_DiskLoader.aramReq);
                    g_DiskLoader.aramAddr += ALIGN_NEXT(g_DiskLoader.chunk, ARQ_DMA_ALIGNMENT);
                } else {
                    DVDReadAsyncPrio(g_DiskLoader.fileInfo, g_DiskLoader.bufStart, g_DiskLoader.chunk, g_DiskLoader.diskOffset,
                                     diskReadCallback, 2);
                }
                g_DiskLoader.loadStatus.flags[0] = DVD_READ_ACTIVE;
            }
            break;
        case DVD_READ_ACTIVE:
            if (g_DiskLoader.loadType == DISK_LOAD_DECOMPRESS || g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
                if (!gDataDecompressorValues.ShouldWriteDataFlag) {
                    DCFlushRangeNoSync(g_DiskLoader.bufEnd, gDataDecompressorValues.CachedBytesToRead);
                    if (g_DiskLoader.pendingBlock != NULL) {
                        freeAlignedMemoryBlock(g_DiskLoader.pendingBlock);
                        g_DiskLoader.pendingBlock = NULL;
                    }
                    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
#if VERSION >= VERSION_JP // the demos have no read timeout
                } else if (gDataDecompressorValues.error != 0 || (g_DiskLoader.timeoutOn && g_DiskLoader.timeout == 0)) {
#else
                } else if (gDataDecompressorValues.error != 0) {
#endif
                    DVDCancel(&g_DiskLoader.fileInfo->cBlock);
                    OSCancelThread(&gDataDecompressorValues.t);
                    StartThreadForReadingFromDisk();
                    OSCancelThread(&g_DiskLoader.chunkThread);
                    OSCreateThread(&g_DiskLoader.chunkThread, diskChunkThread, NULL, chunkThreadStack + 0x1000,
                                   0x1000, DEMO_VALUE(14, 8), OS_THREAD_ATTR_DETACH);
                    OSResumeThread(&g_DiskLoader.chunkThread);
                    g_DiskLoader.loadStatus.flags[0] = DVD_READ_RETRY;
                    OSReport("\nDecode Error Retry : EntryNo%d %x Err:%d\n", g_DiskLoader.entryNum, g_DiskLoader.instr->diskLocation,
                             gDataDecompressorValues.error);
                }
            }
            break;
        case DVD_READ_DONE:
            g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
            if (g_DiskLoader.pendingBlock != NULL) {
                freeAlignedMemoryBlock(g_DiskLoader.pendingBlock);
                g_DiskLoader.pendingBlock = NULL;
            }
            break;
        case DVD_READ_STREAM:
            break;
        }
    }
}

void cancelDiskStream(void) {
    cancelPendingRead();
    g_DiskLoader.remaining = 0;
    g_DiskLoader.streamBytesReady = 0;
}

static inline void readNextChunk(void) {
    s32 avail;
    s32 len;

    if (g_DiskLoader.writePtr >= g_DiskLoader.readPtr) {
        avail = g_DiskLoader.bufEnd - g_DiskLoader.writePtr;
    } else {
        avail = g_DiskLoader.readPtr - g_DiskLoader.writePtr;
    }
    if (avail > g_DiskLoader.remaining) {
        avail = g_DiskLoader.remaining;
    }
    len = DVD_STREAM_CHUNK;
    if (avail < DVD_STREAM_CHUNK) {
        len = avail;
    }
    if (len != 0) {
        DVDReadAsyncPrio(g_DiskLoader.fileInfo, g_DiskLoader.writePtr, len, g_DiskLoader.diskOffset + g_DiskLoader.readOffset,
                         diskStreamReadCallback, 2);
    }
}

void consumeDiskStream(s32 consumed) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    g_DiskLoader.readPtr += consumed;
    if (g_DiskLoader.readPtr >= g_DiskLoader.bufEnd) {
        g_DiskLoader.readPtr -= g_DiskLoader.streamSize;
    }
    g_DiskLoader.streamBytesReady -= consumed;
    if (g_DiskLoader.streamFull) {
        g_DiskLoader.loadStatus.flags[0] = DVD_READ_STREAM;
        g_DiskLoader.streamFull = 0;
        readNextChunk();
    }
    OSRestoreInterrupts(enabled);
}

void startDiskStream(AssetLoadInstructions* instr, u8* buf, s32 size) {
    cancelPendingRead();
    g_DiskLoader.instr = instr;
    g_DiskLoader.readOffset = 0;
    g_DiskLoader.diskOffset = instr->diskLocation;
    g_DiskLoader.remaining = g_DiskLoader.readSize = ALIGN_NEXT(instr->compressedSize, ARQ_DMA_ALIGNMENT);
    g_DiskLoader.writePtr = buf;
    g_DiskLoader.readPtr = buf;
    g_DiskLoader.bufStart = buf;
    g_DiskLoader.streamBytesReady = 0;
    g_DiskLoader.streamFull = 0;
    g_DiskLoader.streamSize = size;
    g_DiskLoader.bufEnd = buf + size;
    while ((s32)g_DiskLoader.loadStatus.flags[1] != DISK_LOAD_NONE_RUNNING) {
    }
    DVDFastOpen(g_DiskLoader.entryNum, g_DiskLoader.fileInfo);
    g_DiskLoader.loadStatus.word = BE16(DVD_READ_STREAM << 8);
    readNextChunk();
}

void diskStreamReadCallback(s32 result, DVDFileInfo* fileInfo) {
    if (result > 0) {
        g_DiskLoader.streamBytesReady += result;
        g_DiskLoader.readOffset += result;
        g_DiskLoader.writePtr += result;
        g_DiskLoader.remaining -= result;
        if (g_DiskLoader.writePtr == g_DiskLoader.bufEnd) {
            g_DiskLoader.writePtr = g_DiskLoader.bufStart;
        }
        if (g_DiskLoader.streamBytesReady == g_DiskLoader.streamSize) {
            g_DiskLoader.streamFull = 1;
            g_DiskLoader.loadStatus.flags[0] = DVD_READ_IDLE;
        } else if (g_DiskLoader.readOffset == g_DiskLoader.readSize) {
            g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
        } else {
            readNextChunk();
        }
    } else if (result == DVD_RESULT_CANCELED) {
        g_DiskLoader.loadStatus.flags[0] = DVD_READ_IDLE;
        DVDClose(fileInfo);
    }
}

#if VERSION >= VERSION_JP // the demos can't load to ARAM without decompression
#define LOADS_ARAM_RAW() (g_DiskLoader.loadType == DISK_LOAD_ARAM_RAW)
#else
#define LOADS_ARAM_RAW() FALSE
#endif

void* ARAMTransfer(void* file, s32 destination, s32 mode, s32 aram) {
    void* result;
    s32 size;
    s32 chunk;

    cancelPendingRead();
    g_DiskLoader.compressionConstants = ((AssetLoadInstructions*)file)->compressionConstants;
    g_DiskLoader.readOffset = 0;
    g_DiskLoader.chunk = 0;
    g_DiskLoader.diskOffset = ((AssetLoadInstructions*)file)->diskLocation;
    g_DiskLoader.diskSize = ((AssetLoadInstructions*)file)->flagsAndSize;
    gDataDecompressorValues.compressedFlag = ((AssetLoadInstructions*)file)->compressionFlag;
    g_DiskLoader.instr = file;
    g_DiskLoader.loadType = mode;
    while ((s32)g_DiskLoader.loadStatus.flags[1] != DISK_LOAD_NONE_RUNNING) {
    }
    DVDFastOpen(g_DiskLoader.entryNum, g_DiskLoader.fileInfo);
    size = ALIGN_NEXT(((AssetLoadInstructions*)file)->compressedSize, ARQ_DMA_ALIGNMENT);
    if ((void*)destination == NULL) {
        if (g_DiskLoader.loadType == DISK_LOAD_DECOMPRESS || g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
            destination = (s32)_OSAllocFromHeap(0x20, ALIGN_NEXT(g_DiskLoader.diskSize & 0x0FFFFFFF, ARQ_DMA_ALIGNMENT));
        } else if (g_DiskLoader.loadType == DISK_LOAD_TO_ARAM) {
            OSPanic("dvdsys.c", US_JP_DEMO(554, 543, 540), "ARAM直接転送の場合は読込先アドレスが必須です。\n");
        } else {
            destination = (s32)_OSAllocFromHeap(0x20, size);
        }
    }
    if ((u32)aram == 0) {
        if (g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
            OSPanic("dvdsys.c", US_JP_DEMO(564, 553, 550), "ARAM->RAM転送の場合はARAMアドレスが必須です。\n");
        }
#if VERSION >= VERSION_JP // the demos cannot copy from ARAM without decompressing
        if (g_DiskLoader.loadType == DISK_LOAD_ARAM_RAW) {
            OSPanic("dvdsys.c", US_JP_DEMO(568, 557, 554), "ARAM->RAM転送の場合はARAMアドレスが必須です。\n");
        }
#endif
    }
    g_DiskLoader.readSize = size;
    g_DiskLoader.remaining = size;
    chunk = g_DiskLoader.remaining >= DVD_READ_CHUNK ? DVD_READ_CHUNK : g_DiskLoader.remaining;
    result = (void*)destination;
    g_DiskLoader.chunk = chunk;
    if (g_DiskLoader.loadType == DISK_LOAD_DECOMPRESS) {
        g_DiskLoader.bufEnd = (void*)destination;
        destination = (s32)(g_DiskLoader.pendingBlock = allocateAlignedMemoryBlock(0x20, DVD_BUFFER_SIZE));
        SetReadParameters(file, g_DiskLoader.pendingBlock, g_DiskLoader.bufEnd, 1);
    } else if (g_DiskLoader.loadType == DISK_LOAD_TO_ARAM) {
        OSInitSemaphore(&g_DiskLoader.aramSem, 3);
        g_DiskLoader.aramBase = (u32)destination;
        g_DiskLoader.aramAddr = (u32)destination;
        destination = (s32)(g_DiskLoader.pendingBlock = allocateAlignedMemoryBlock(0x20, DVD_BUFFER_SIZE));
        g_DiskLoader.aramBufEnd = (u8*)g_DiskLoader.pendingBlock + DVD_BUFFER_SIZE;
        g_DiskLoader.aramReqIndex = 0;
    } else if (g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
        g_DiskLoader.aramBase = aram;
        g_DiskLoader.aramAddr = aram;
        g_DiskLoader.bufEnd = (void*)destination;
        destination = (s32)(g_DiskLoader.pendingBlock = allocateAlignedMemoryBlock(0x20, DVD_BUFFER_SIZE));
        g_DiskLoader.aramReqIndex = 0;
        SetReadParameters(file, g_DiskLoader.pendingBlock, g_DiskLoader.bufEnd, 2);
#if VERSION >= VERSION_JP // the demos can't load to ARAM without decompression
    } else if (g_DiskLoader.loadType == DISK_LOAD_ARAM_RAW) {
        g_DiskLoader.aramBase = aram;
        g_DiskLoader.aramAddr = aram;
        g_DiskLoader.bufEnd = (void*)destination;
        g_DiskLoader.chunk = g_DiskLoader.remaining;
#endif
    }
    g_DiskLoader.bufStart = (void*)destination;
    g_DiskLoader.readPtr = (void*)destination;
    g_DiskLoader.loadStatus.word = BE16(DVD_READ_ACTIVE << 8);
    if (g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS || LOADS_ARAM_RAW()) {
        DCInvalidateRange(g_DiskLoader.readPtr, g_DiskLoader.chunk);
        ARQPostRequest(&g_DiskLoader.aramReq[g_DiskLoader.aramReqIndex], DVD_ARQ_OWNER, ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_LOW,
                       g_DiskLoader.aramAddr, (u32)g_DiskLoader.readPtr, ALIGN_NEXT(g_DiskLoader.chunk, ARQ_DMA_ALIGNMENT),
                       (ARQCallback)resumeDiskChunkThread);
        g_DiskLoader.aramReqIndex = (g_DiskLoader.aramReqIndex + 1) % (s32)ARRAY_COUNT(g_DiskLoader.aramReq);
        g_DiskLoader.aramAddr += ALIGN_NEXT(g_DiskLoader.chunk, ARQ_DMA_ALIGNMENT);
    } else {
        DVDReadAsyncPrio(g_DiskLoader.fileInfo, (void*)destination, g_DiskLoader.chunk, g_DiskLoader.diskOffset, diskReadCallback, 2);
    }
#if VERSION >= VERSION_JP // the demos have no read timeout
    if (g_DiskLoader.timeoutOn) {
#if VERSION >= VERSION_US
        u32 t = size * 180;
        g_DiskLoader.timeout = g_DiskLoader.timeoutReset = (t >> 21) < 180 ? 180 : t >> 22;
#else
        g_DiskLoader.timeout = g_DiskLoader.timeoutReset;
#endif
    }
#endif
    return result;
}

/* Opens the file whose entry number the caller has just stored in the loader
 * state; `path` is not read. */
BOOL openFileByEntryNum(char** path, DVDFileInfo* fileInfo) {
    return DVDFastOpen(g_DiskLoader.entryNum, fileInfo) != FALSE;
}

s32 ConvertPathToEntryNum(char** path) {
    return DVDConvertPathToEntrynum(*path);
}

void handleDVDCancelAndARQRemoval(void) {
    DVDCBCallback callback;

    g_DiskLoader.loadStatus.bytes[0] = 0;
    g_DiskLoader.driveStatus = 0;
    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        return;
    }
    if (g_DiskLoader.loadType == DISK_LOAD_DECOMPRESS || g_DiskLoader.loadType == DISK_LOAD_ARAM_DECOMPRESS) {
        callback = cancelReadCallback1;
    } else {
        callback = cancelReadCallback2;
    }
    DVDCancelAsync(&g_DiskLoader.fileInfo->cBlock, callback);
    ARQRemoveOwnerRequest(DVD_ARQ_OWNER);
}

void cancelReadCallback1(s32 result, DVDCommandBlock* block) {
    OSCancelThread(&gDataDecompressorValues.t);
    StartThreadForReadingFromDisk();
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    if (gDataDecompressorValues.pendingBlock != NULL) {
        freeAlignedMemoryBlock(gDataDecompressorValues.pendingBlock);
        gDataDecompressorValues.pendingBlock = NULL;
    }
    if (g_DiskLoader.pendingBlock != NULL) {
        freeAlignedMemoryBlock(g_DiskLoader.pendingBlock);
        g_DiskLoader.pendingBlock = NULL;
    }
}

void cancelReadCallback2(s32 result, DVDCommandBlock* block) {
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    if (g_DiskLoader.pendingBlock != NULL) {
        freeAlignedMemoryBlock(g_DiskLoader.pendingBlock);
        g_DiskLoader.pendingBlock = NULL;
    }
}

/* One handler per DVDGetDriveStatus() result, -1 through 11. */
DriveStatusHandler driveStatusHandlers[13] = {
    ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus,
    ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus, ignoreDriveStatus,
};

/* Not in the DOL: the linker stripped it. The target's .bss puts readThreadStack
 * before loaderFileInfo, and MWCC pools the statics in first-use order, so some
 * function between manageFileReadingProcess and initializeDVDSystem used
 * readThreadStack. Its real name and body are unknown; this leaf stand-in
 * references the stack and, calling nothing, adds no extab entry. */
static u8* readThreadStackTop(void) {
    return readThreadStack + sizeof(readThreadStack);
}

void initializeDVDSystem(void) {
    DVDInit();
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    gDataDecompressorValues.pendingBlock = NULL;
    g_DiskLoader.pendingBlock = NULL;
    g_DiskLoader.fileInfo = &loaderFileInfo;
    g_DiskLoader.driveStatusHandlers = driveStatusHandlers;
    OSCreateThread(&g_DiskLoader.readThread, manageFileReadingProcess, NULL,
                   readThreadStack + sizeof(readThreadStack), sizeof(readThreadStack), DEMO_VALUE(30, 14), OS_THREAD_ATTR_DETACH);
    OSResumeThread(&g_DiskLoader.readThread);
    OSCreateThread(&g_DiskLoader.chunkThread, diskChunkThread, NULL,
                   chunkThreadStack + sizeof(chunkThreadStack), sizeof(chunkThreadStack), DEMO_VALUE(14, 8), OS_THREAD_ATTR_DETACH);
    OSResumeThread(&g_DiskLoader.chunkThread);
#if VERSION >= VERSION_JP // the demos have no read timeout
    g_DiskLoader.timeoutOn = 0;
#endif
}

void* diskChunkThread(void* param) {
    while (TRUE) {
        s32 len;
        s32 offset;
        u8* dst;
        s32 chunk;
        u32 idx;

        OSSuspendThread(&g_DiskLoader.chunkThread);
        len = g_DiskLoader.chunk;
        g_DiskLoader.remaining = g_DiskLoader.remaining - len;
        dst = g_DiskLoader.readPtr;
        g_DiskLoader.readPtr = dst + len;
        offset = g_DiskLoader.readSize - g_DiskLoader.remaining;

        switch (g_DiskLoader.loadType) {
        case DISK_LOAD_DECOMPRESS:
        case DISK_LOAD_ARAM_DECOMPRESS:
            gDataDecompressorValues.segmentCount++;
            if (g_DiskLoader.readPtr == gDataDecompressorValues.DataReadTop) {
                g_DiskLoader.readPtr = g_DiskLoader.bufStart;
            }
            if (OSIsThreadSuspended(&gDataDecompressorValues.t) == TRUE) {
                OSResumeThread(&gDataDecompressorValues.t);
            }
            break;
        case DISK_LOAD_TO_ARAM:
            DCFlushRange(dst, (len + 0x1F) & ~0x1F);
            idx = g_DiskLoader.aramReqIndex;
            ARQPostRequest(&g_DiskLoader.aramReq[idx], DVD_ARQ_OWNER,
                           ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_LOW, (u32)dst, g_DiskLoader.aramAddr, (g_DiskLoader.chunk + 0x1F) & ~0x1F, aramWriteChunkCallback);
            if (g_DiskLoader.readPtr == g_DiskLoader.aramBufEnd) {
                g_DiskLoader.readPtr = g_DiskLoader.bufStart;
            }
            g_DiskLoader.aramReqIndex = (g_DiskLoader.aramReqIndex + 1) % 4;
            g_DiskLoader.aramAddr = g_DiskLoader.aramAddr + ((g_DiskLoader.chunk + 0x1F) & ~0x1F);
            break;
        }

        if (g_DiskLoader.remaining == 0) {
            if (g_DiskLoader.loadType == DISK_LOAD_RAW || LOADS_ARAM_RAW()) {
                g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
            }
            DVDClose(g_DiskLoader.fileInfo);
            continue;
        }

        chunk = g_DiskLoader.remaining >= DVD_READ_CHUNK ? DVD_READ_CHUNK : g_DiskLoader.remaining;

        switch (g_DiskLoader.loadType) {
        case DISK_LOAD_DECOMPRESS:
            OSWaitSemaphore(&gDataDecompressorValues.s[0]);
            /* fallthrough */
        case DISK_LOAD_RAW:
            g_DiskLoader.chunk = chunk;
            DVDReadAsyncPrio(g_DiskLoader.fileInfo, g_DiskLoader.readPtr, chunk, g_DiskLoader.diskOffset + offset, diskReadCallback, 2);
            break;
        case DISK_LOAD_TO_ARAM:
            OSWaitSemaphore(&g_DiskLoader.aramSem);
            g_DiskLoader.chunk = chunk;
            DVDReadAsyncPrio(g_DiskLoader.fileInfo, g_DiskLoader.readPtr, chunk, g_DiskLoader.diskOffset + offset, diskReadCallback, 2);
            break;
        case DISK_LOAD_ARAM_DECOMPRESS:
            OSWaitSemaphore(&gDataDecompressorValues.s[0]);
            g_DiskLoader.chunk = chunk;
            DCInvalidateRange(g_DiskLoader.readPtr, chunk);
            idx = g_DiskLoader.aramReqIndex;
            ARQPostRequest(&g_DiskLoader.aramReq[idx], DVD_ARQ_OWNER,
                           ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_LOW, g_DiskLoader.aramAddr, (u32)g_DiskLoader.readPtr, (g_DiskLoader.chunk + 0x1F) & ~0x1F, resumeDiskChunkThread);
            g_DiskLoader.aramReqIndex = (g_DiskLoader.aramReqIndex + 1) % 4;
            g_DiskLoader.aramAddr = g_DiskLoader.aramAddr + ((g_DiskLoader.chunk + 0x1F) & ~0x1F);
            break;
        }
    }
}

void diskReadCallback(s32 result, DVDFileInfo* fileInfo) {
    if (result == DVD_RESULT_CANCELED) {
        g_DiskLoader.remaining = 0;
        g_DiskLoader.chunk = 0;
    } else if (result != DVD_RESULT_FATAL_ERROR) {
        OSResumeThread(&g_DiskLoader.chunkThread);
    }
}

void ignoreDriveStatus(void) {
}
