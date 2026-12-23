#ifndef __FILE_DVD_CANCEL_H_
#define __FILE_DVD_CANCEL_H_

#include "mssbTypes.h"
#include "Dolphin/dvd.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"

struct AssetLoadInstructions;

typedef void (*DriveStatusHandler)(void);

/* loadStatus.flags[0]: the read state. */
typedef enum _DVD_READ_STATE {
    DVD_READ_IDLE = 0,
    DVD_READ_RETRY = 1,
    DVD_READ_ACTIVE = 2,
    DVD_READ_DONE = 3,     // the last ARAM write finished: manageFileReadingProcess frees the block
    DVD_READ_STREAM = 4
} DVD_READ_STATE;

/* loadStatus.flags[1] (also bytes[1]) is this while no load is running. */
#define DISK_LOAD_NONE_RUNNING 1

/* loadStatus.word written whole: DVD_READ_IDLE in flags[0] (the high byte) and DISK_LOAD_NONE_RUNNING in flags[1]. */
#define DISK_LOAD_IDLE_WORD BE16((DVD_READ_IDLE << 8) | DISK_LOAD_NONE_RUNNING)

/* g_DiskLoader.loadType: how the load moves its data. */
typedef enum _DISK_LOAD_TYPE {
    DISK_LOAD_DECOMPRESS = 0,       // disc to RAM through the data decompressor
    DISK_LOAD_RAW = 1,              // disc to RAM, no decompression
    DISK_LOAD_TO_ARAM = 2,          // disc to ARAM, the destination is an ARAM address
    DISK_LOAD_ARAM_DECOMPRESS = 3,  // ARAM to RAM through the data decompressor
    DISK_LOAD_ARAM_RAW = 4          // ARAM to RAM, no decompression
} DISK_LOAD_TYPE;

/* Disk-loader state, one 0x728-byte common object (g_DiskLoader). movie.c
 * reads the fields at 0x708 and 0x710 directly; dtk used to label them as
 * separate objects. Only the fields in use are named. */
typedef struct {
    /* 0x000 */ OSThread readThread;
    /* 0x318 */ OSThread chunkThread;
    /* 0x630 */ OSSemaphore aramSem;
    /* 0x63C */ ARQRequest aramReq[4];
    /* 0x6BC */ u8* aramBufEnd;
    /* 0x6C0 */ u32 aramAddr;
    /* 0x6C4 */ u32 aramBase;
    /* 0x6C8 */ u8 aramReqIndex;
    /* 0x6CC */ DriveStatusHandler* driveStatusHandlers; // indexed by DVDGetDriveStatus() + 1
#if VERSION >= VERSION_JP // the demos have no read timeout
    /* 0x6D0 */ u32 timeoutReset;
    /* 0x6D4 */ u32 timeout;
    /* 0x6D8 */ u8 timeoutOn;
    /* 0x6D9 */ u8 _6D9[0x6DC - 0x6D9];
#endif
    /* 0x6DC */ DVDFileInfo* fileInfo;
    /* 0x6E0 */ u32 diskSize;
    /* 0x6E4 */ u32 diskOffset;
    /* 0x6E8 */ u32 readOffset;
    /* 0x6EC */ u32 readSize;
    /* 0x6F0 */ s32 remaining;
    /* 0x6F4 */ s32 chunk;
    /* 0x6F8 */ u8* bufStart;
    /* 0x6FC */ void* pendingBlock;
    /* 0x700 */ u8* bufEnd;
    /* 0x704 */ u8* writePtr;
    /* 0x708 */ u8* readPtr;
    /* 0x70C */ s32 streamSize;
    /* 0x710 */ s32 streamBytesReady; // bytes read from the disc and not yet consumed
    /* 0x714 */ union {
        volatile u16 word;
        volatile u8 flags[2]; // [0] a DVD_READ_STATE, [1] DISK_LOAD_NONE_RUNNING when no load is running
        volatile s8 bytes[2];
    } loadStatus;
    /* 0x716 */ u8 _716;
    /* 0x717 */ E(u8, DISK_LOAD_TYPE) loadType; // a DISK_LOAD_TYPE
    /* 0x718 */ s32 entryNum; // DVD entry number used by DVDFastOpen
    /* 0x71C */ struct AssetLoadInstructions* instr;
    /* 0x720 */ s16 compressionConstants;
    /* 0x722 */ u8 driveStatus;
    /* 0x723 */ u8 streamFull;   // the ring is full: reading waits for consumeDiskStream
} LoadState;

extern LoadState g_DiskLoader;

void handleDVDCancelAndARQRemoval(void);

#endif // !__FILE_DVD_CANCEL_H_
