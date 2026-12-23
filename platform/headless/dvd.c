/* The disc, and the game's loader on top of it (in place of src/main/file/dvdsys.c and disk_read.c). A load is
 * finished when ARAMTransfer returns, so there is no reading thread, no decompressing thread and no callback. */
#include "platform.h"
#include "asset_swap.h"
#include "string.h"
#include "Dolphin/dvd.h"
#include "main/file/convert_path.h"
#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "main/file/dvd_init.h"
#include "main/file/dvdsys.h"
#include "main/system/memory_stack.h"

LoadState g_DiskLoader;
DataVars gDataDecompressorValues;

static DVDFileInfo loaderFileInfo;

/* ---- Files copied to ARAM ---- */

/* A file is swapped to host order after it is unpacked, so what lies in ARAM is still as on the disc. This remembers
 * where on the disc each part of ARAM came from. */
static struct AramFile {
    u32 address, size, diskOffset;
} aramFiles[16];

static void rememberAramFile(u32 address, u32 size, u32 diskOffset) {
    struct AramFile* free = NULL;

    for (struct AramFile* file = aramFiles; file < aramFiles + ARRAY_COUNT(aramFiles); file++) {
        if (address < file->address + file->size && file->address < address + size) {
            file->size = 0; /* overwritten */
        }
        if (file->size == 0) {
            free = file;
        }
    }
    if (free == NULL) {
        platformPanic("Too many files in ARAM");
    }
    *free = (struct AramFile){address, size, diskOffset};
}

static u32 aramDiskOffset(u32 address) {
    for (struct AramFile* file = aramFiles; file < aramFiles + ARRAY_COUNT(aramFiles); file++) {
        if (address - file->address < file->size) {
            return file->diskOffset + address - file->address;
        }
    }
    platformPanic("No file was loaded to ARAM address %x", address);
}

/* ---- The game's LZSS format ---- */

typedef struct BitReader {
    const u8* data;
    u32 buffer, left;
} BitReader;

/* Big-endian words, from the low bit up. A value that crosses into the next word has its high part first. */
static u32 readBits(BitReader* reader, u32 count) {
    u32 value = 0;

    if (reader->left < count) {
        count -= reader->left;
        value = reader->buffer << count;
        reader->buffer = BE32(*(const u32*)reader->data);
        reader->data += sizeof(u32);
        reader->left = 32;
    }
    value |= reader->buffer & ((1u << count) - 1);
    reader->buffer >>= count;
    reader->left -= count;
    return value;
}

static void decompress(const AssetLoadInstructions* file, const u8* source, u8* destination) {
    BitReader reader = {source};
    u8 *out = destination, *end = destination + file->originalDiskSize;

    while (out != end) {
        if (readBits(&reader, 1)) {
            *out++ = readBits(&reader, 8);
        } else {
            u32 distance = readBits(&reader, file->compressionConstants & 0xFF) + 1;
            u32 count = readBits(&reader, file->compressionConstants >> 8 & 0xFF) + 2;

            if (distance > out - destination || count > end - out) {
                platformPanic("Bad compressed data at %x", file->diskLocation);
            }
            for (; count != 0; count--, out++) {
                *out = out[-(s32)distance];
            }
        }
    }
}

/* ---- Loader ---- */

#define COMPRESSED_BUFFER_SIZE 0x800000

static void readDisc(void* destination, u32 offset, u32 size) {
    if (hostReadFile(g_DiskLoader.entryNum, offset, destination, size) != size) {
        platformPanic("Could not read %x bytes at %x of file %d", size, offset, g_DiskLoader.entryNum);
    }
}

void* ARAMTransfer(void* descriptor, s32 destination, s32 mode, s32 aram) {
    static u8 packed[COMPRESSED_BUFFER_SIZE] ATTRIBUTE_ALIGN(32);
    AssetLoadInstructions* file = descriptor;
    BOOL unpack = mode == DISK_LOAD_DECOMPRESS || mode == DISK_LOAD_ARAM_DECOMPRESS;
    BOOL fromAram = mode == DISK_LOAD_ARAM_DECOMPRESS || mode == DISK_LOAD_ARAM_RAW;
    u32 packedSize = ALIGN_NEXT(file->compressedSize, 32);
    u32 size = unpack ? file->originalDiskSize : packedSize;

    g_DiskLoader.instr = file;
    g_DiskLoader.loadType = mode;
    g_DiskLoader.compressionConstants = file->compressionConstants;
    g_DiskLoader.diskOffset = file->diskLocation;
    g_DiskLoader.diskSize = file->flagsAndSize;
    g_DiskLoader.readSize = packedSize;
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    gDataDecompressorValues.compressedFlag = file->compressionFlag;
    gDataDecompressorValues.CachedBytesToRead = file->originalDiskSize;

    if (mode == DISK_LOAD_TO_ARAM) {
        readDisc(aramPointer(destination, packedSize), file->diskLocation, packedSize);
        rememberAramFile(destination, packedSize, file->diskLocation);
        return (void*)destination;
    }
    if (destination == 0) {
        destination = (s32)_OSAllocFromHeap(0x20, ALIGN_NEXT(size, 32));
    }
    if (fromAram && aram == 0) {
        platformPanic("ARAMTransfer: a load from ARAM needs an ARAM address");
    }
    if (unpack && file->compressionFlag == 1) {
        void* source = packed;
        if (fromAram) {
            source = aramPointer(aram, packedSize);
        } else if (packedSize <= sizeof(packed)) {
            readDisc(packed, file->diskLocation, packedSize);
        } else {
            platformPanic("Compressed file of %x bytes", packedSize);
        }
        decompress(file, source, (u8*)destination);
    } else if (fromAram) {
        __memcpy((void*)destination, aramPointer(aram, size), size);
    } else {
        readDisc((void*)destination, file->diskLocation, size);
    }

    if (g_DiskLoader.entryNum == DISC_FILE_PROGRAMS) {
        platformPrepareModule((void*)destination);
    } else {
        assetToHost((void*)destination, size, fromAram ? aramDiskOffset(aram) : file->diskLocation, "ZZZZ.dat");
    }
    return (void*)destination;
}

void initializeDVDSystem(void) {
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    g_DiskLoader.fileInfo = &loaderFileInfo;
}

void StartThreadForReadingFromDisk(void) { }
s32 setDiskReadTimeout(u8 enable, s32 count) { return 0; }
void handleDVDCancelAndARQRemoval(void) { }

BOOL openFileByEntryNum(char** path, DVDFileInfo* fileInfo) { return DVDFastOpen(g_DiskLoader.entryNum, fileInfo); }
s32 ConvertPathToEntryNum(char** path) { return DVDConvertPathToEntrynum(*path); }

/* ---- Streaming into a ring buffer (movies) ---- */

static void fillStream(void) {
    while (g_DiskLoader.remaining != 0 && g_DiskLoader.streamBytesReady < g_DiskLoader.streamSize) {
        s32 size = g_DiskLoader.streamSize - g_DiskLoader.streamBytesReady;

        if (size > g_DiskLoader.bufEnd - g_DiskLoader.writePtr) {
            size = g_DiskLoader.bufEnd - g_DiskLoader.writePtr;
        }
        if (size > g_DiskLoader.remaining) {
            size = g_DiskLoader.remaining;
        }
        readDisc(g_DiskLoader.writePtr, g_DiskLoader.diskOffset + g_DiskLoader.readOffset, size);
        g_DiskLoader.streamBytesReady += size;
        g_DiskLoader.readOffset += size;
        g_DiskLoader.remaining -= size;
        g_DiskLoader.writePtr += size;
        if (g_DiskLoader.writePtr == g_DiskLoader.bufEnd) {
            g_DiskLoader.writePtr = g_DiskLoader.bufStart;
        }
    }
    g_DiskLoader.streamFull = g_DiskLoader.streamBytesReady == g_DiskLoader.streamSize;
    g_DiskLoader.loadStatus.word = g_DiskLoader.remaining == 0 ? DISK_LOAD_IDLE_WORD : BE16(DVD_READ_IDLE << 8);
}

void startDiskStream(AssetLoadInstructions* file, u8* buffer, s32 size) {
    g_DiskLoader.instr = file;
    g_DiskLoader.readOffset = 0;
    g_DiskLoader.diskOffset = file->diskLocation;
    g_DiskLoader.remaining = g_DiskLoader.readSize = ALIGN_NEXT(file->compressedSize, 32);
    g_DiskLoader.writePtr = g_DiskLoader.readPtr = g_DiskLoader.bufStart = buffer;
    g_DiskLoader.bufEnd = buffer + size;
    g_DiskLoader.streamSize = size;
    g_DiskLoader.streamBytesReady = 0;
    fillStream();
}

void consumeDiskStream(s32 consumed) {
    g_DiskLoader.readPtr += consumed;
    if (g_DiskLoader.readPtr >= g_DiskLoader.bufEnd) {
        g_DiskLoader.readPtr -= g_DiskLoader.streamSize;
    }
    g_DiskLoader.streamBytesReady -= consumed;
    fillStream();
}

void cancelDiskStream(void) {
    g_DiskLoader.remaining = 0;
    g_DiskLoader.streamBytesReady = 0;
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
}

/* ---- DVD library ---- */

/* The disc holds streamed music too. The game keeps a wrong entry number when it cannot open a song, so every other path
 * leads to a file that opens but cannot be read. */
s32 DVDConvertPathToEntrynum(char* path) {
    if (*path == '/') {
        path++;
    }
    return strcmp(path, "aaaa.dat") == 0 ? DISC_FILE_PROGRAMS : strcmp(path, "ZZZZ.dat") == 0 ? DISC_FILE_DATA : DISC_FILE_OTHER;
}

BOOL DVDFastOpen(s32 entry, DVDFileInfo* fileInfo) { return entry >= 0; }
BOOL DVDOpen(char* path, DVDFileInfo* fileInfo) { return DVDFastOpen(DVDConvertPathToEntrynum(path), fileInfo); }
BOOL DVDClose(DVDFileInfo* fileInfo) { return TRUE; }
s32 DVDReadPrio(DVDFileInfo* fileInfo, void* address, s32 size, s32 offset, s32 priority) { platformPanic("DVDReadPrio"); }
s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block) { return DVD_STATE_END; }
s32 DVDGetDriveStatus() { return DVD_STATE_END; }
BOOL DVDCheckDisk() { return TRUE; }
void DVDDumpWaitingQueue() { }

/* Streamed music: every command succeeds at once and nothing plays. */
static BOOL finish(DVDCommandBlock* block, DVDCBCallback callback) {
    if (callback != NULL) {
        callback(0, block);
    }
    return TRUE;
}

BOOL DVDPrepareStreamAsync(DVDFileInfo* fileInfo, u32 length, u32 offset, DVDCallback callback) {
    if (callback != NULL) {
        callback(0, fileInfo);
    }
    return TRUE;
}

BOOL DVDCancelStreamAsync(DVDCommandBlock* block, DVDCBCallback callback) { return finish(block, callback); }
BOOL DVDStopStreamAtEndAsync(DVDCommandBlock* block, DVDCBCallback callback) { return finish(block, callback); }
BOOL DVDGetStreamErrorStatusAsync(DVDCommandBlock* block, DVDCBCallback callback) { return finish(block, callback); }
BOOL DVDGetStreamPlayAddrAsync(DVDCommandBlock* block, DVDCBCallback callback) { return finish(block, callback); }
