#include "main/mcard/mcard.h"
#include "main/mcard/save.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/os.h"
#include "Dolphin/card.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "string.h"
#include "Dolphin/dvd.h"
#include "Dolphin/GX/GXTypes.h"
#include "charPipeline/texPalette.h"
#include "main/system/memory_stack.h"

/* A colour-indexed banner or icon palette: 256 entries of 2 bytes. */
#define MCARD_CLUT_BYTES (256 * 2)

/* Memory-card tasks are drawing-script nodes; the header matches
 * DrawingSceneStruct and the rest is the task's own scratch area. */
typedef struct McardTaskHeader {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ DrawingSceneStruct* prev;
    /* 0x08 */ DrawingSceneStruct* next;
    /* 0x0C */ DrawingSceneStruct* parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
} McardTaskHeader;

typedef struct McardTask {
    /* 0x00 */ McardTaskHeader hdr;
    /* 0x14 */ s32 step;
    /* 0x18 */ u8 chan;
    /* 0x19 */ u8 async;
} McardTask;

typedef struct McardFindTask {
    /* 0x00 */ McardTaskHeader hdr;
    /* 0x14 */ s32 step;
    /* 0x18 */ u8 chan;
    /* 0x19 */ u8 async;
    /* 0x1A */ u16 found;
    /* 0x1C */ char* fileName;
} McardFindTask;

typedef struct McardSpaceTask {
    /* 0x00 */ McardTaskHeader hdr;
    /* 0x14 */ s32 step;
    /* 0x18 */ u8 chan;
    /* 0x19 */ u8 async;
    /* 0x1A */ s16 blocksNeeded;
    /* 0x1C */ char* fileName;
    /* 0x20 */ u8 result;
} McardSpaceTask;

typedef struct McardLoadTask {
    /* 0x00 */ McardTaskHeader hdr;
    /* 0x14 */ CARDFileInfo fileInfo;
    /* 0x28 */ s32 step;
    /* 0x2C */ void* buffer;
    /* 0x30 */ s32 size;
    /* 0x34 */ char* fileName;
    /* 0x38 */ s32 fileNo;
    /* 0x3C */ u8 chan;
    /* 0x3D */ u8 async;
} McardLoadTask;

typedef struct McardSaveTask {
    /* 0x00 */ McardTaskHeader hdr;
    /* 0x14 */ CARDFileInfo fileInfo;
    /* 0x28 */ s32 step;
    /* 0x2C */ void* buffer;
    /* 0x30 */ s32 size;
    /* 0x34 */ s32 fileNo;
    /* 0x38 */ u8 chan;
    /* 0x39 */ u8 async;
    /* 0x3A */ u8 attr;
} McardSaveTask;

/* The first steps of every task that mounts the card. The enums below continue from 6. */
enum {
    MCARD_STEP_PROBE,
    MCARD_STEP_MOUNT,
    MCARD_STEP_WAIT_MOUNT,
    MCARD_STEP_CHECK,
    MCARD_STEP_WAIT_CHECK,
    MCARD_STEP_COMPARE_SERIAL,
};

/* Steps of mcardDeleteTask. */
enum {
    DELETE_START = 6,
    DELETE_WAIT,
    DELETE_UNMOUNT,
    DELETE_FAILED,
    DELETE_FINISH,
};

/* Steps of mcardDeleteFileTask. */
enum {
    DELETE_FILE_START,
    DELETE_FILE_WAIT,
    DELETE_FILE_DONE,
    DELETE_FILE_FAILED,
};

/* Steps of mcardFormatTask. */
enum {
    FORMAT_START = 6,
    FORMAT_WAIT,
    FORMAT_UNMOUNT,
    FORMAT_FAILED,
    FORMAT_FINISH,
};

/* Steps of mcardCheckFileTask. */
enum {
    CHECK_FILE_FIND = 6,
    CHECK_FILE_UNMOUNT,
    CHECK_FILE_FINISH,
};

/* Steps of mcardLoadTask. */
enum {
    LOAD_START = 6,
    LOAD_WAIT,
    LOAD_UNMOUNT,
    LOAD_FINISH,
};

/* Steps of mcardSaveTask. */
enum {
    SAVE_START = 6,
    SAVE_WAIT,
    SAVE_UNMOUNT,
    SAVE_FINISH,
};

/* Steps of mcardCheckSpaceTask. */
enum {
    CHECK_SPACE_FIND_FILE = 6,
    CHECK_SPACE_COUNT_FREE,
    CHECK_SPACE_UNMOUNT,
    CHECK_SPACE_FINISH,
};

/* Steps of mcardReadTask. */
enum {
    READ_OPEN,
    READ_START,
    READ_WAIT,
    READ_CHECK_CRC,
    READ_DONE,
};

/* Steps of mcardWriteTask. */
enum {
    WRITE_OPEN,
    WRITE_CREATE,
    WRITE_WAIT_CREATE,
    WRITE_START,
    WRITE_WAIT,
    WRITE_SET_STATUS,
    WRITE_WAIT_STATUS,
    WRITE_SET_ATTRIBUTES,
    WRITE_WAIT_ATTRIBUTES,
    WRITE_DONE,
    WRITE_FAILED,
};

/* A child task's end, written to its parent's state. The top tasks always write OK and leave
 * the result in mcardState.status. */
enum {
    MCARD_TASK_RUNNING,
    MCARD_TASK_OK,
    MCARD_TASK_FAILED,
};

/* What mcardProbe found. */
enum {
    MCARD_CHECK_BUSY,
    MCARD_CHECK_OK,
    MCARD_CHECK_FAILED,
};

/* What mcardFileExists found. */
enum {
    MCARD_FIND_FOUND,
    MCARD_FIND_MISSING,
    MCARD_FIND_ERROR,
};

/* McardSpaceTask.result. */
enum {
    SPACE_ENOUGH,
    SPACE_NO_FREE_FILES,
    SPACE_NO_SPACE,
};

typedef u32 (*McardCallbackFn)(void* buffer, s32 size, u32 arg);

/* The disc's "/opening.bnr" (BNR1). */
typedef struct OpeningBnr {
    /* 0x0000 */ u32 magic;
    /* 0x0004 */ u8 _0004[0x1C];
    /* 0x0020 */ u8 pixels[CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT * 2];
    /* 0x1820 */ char shortTitle[0x20];
    /* 0x1840 */ char shortMaker[0x20];
    /* 0x1860 */ char longTitle[0x40];
    /* 0x18A0 */ char longMaker[0x40];
    /* 0x18E0 */ char comment[0x80];
} OpeningBnr; // size 0x1960

// Common .bss owned by this TU (0x803C7838): mcard.c is the only unit between
// controller.c's commons and memory_stack.c's that uses it.
McardState mcardState;

extern u64 mcardSerialNo[2];
extern char mcardFileName[CARD_FILENAME_MAX];
extern u8 mcardComment[0x40];
extern CARDStat mcardStat;
extern u8 mcardWorkArea[CARD_WORKAREA_SIZE];
static void* mcardSaveImage;
static s32 mcardXferStart;
static void* mcardDataBuffer;
static u32 mcardRequestFlags;
static McardCallbackFn mcardCallback;
static u32 mcardCallbackArg;

static const u16 crcTable[256] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6,
    0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3BD, 0xC39C, 0xF3FF, 0xE3DE,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7, 0x44A4, 0x5485,
    0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4,
    0xB75B, 0xA77A, 0x9719, 0x8738, 0xF7DF, 0xE7FE, 0xD79D, 0xC7BC,
    0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xC9CC, 0xD9ED, 0xE98E, 0xF9AF, 0x8948, 0x9969, 0xA90A, 0xB92B,
    0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12,
    0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B, 0xAB1A,
    0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41,
    0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49,
    0x7E97, 0x6EB6, 0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70,
    0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78,
    0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C, 0xC12D, 0xF14E, 0xE16F,
    0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D,
    0x34E2, 0x24C3, 0x14A0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE75F, 0xF77E, 0xC71D, 0xD73C,
    0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18C0, 0x08E1, 0x3882, 0x28A3,
    0xCB7D, 0xDB5C, 0xEB3F, 0xFB1E, 0x8BF9, 0x9BD8, 0xABBB, 0xBB9A,
    0x4A75, 0x5A54, 0x6A37, 0x7A16, 0x0AF1, 0x1AD0, 0x2AB3, 0x3A92,
    0xFD2E, 0xED0F, 0xDD6C, 0xCD4D, 0xBDAA, 0xAD8B, 0x9DE8, 0x8DC9,
    0x7C26, 0x6C07, 0x5C64, 0x4C45, 0x3CA2, 0x2C83, 0x1CE0, 0x0CC1,
    0xEF1F, 0xFF3E, 0xCF5D, 0xDF7C, 0xAF9B, 0xBFBA, 0x8FD9, 0x9FF8,
    0x6E17, 0x7E36, 0x4E55, 0x5E74, 0x2E93, 0x3EB2, 0x0ED1, 0x1EF0,
};

void mcardDeleteTask(void);
void mcardDeleteFileTask(void);
void mcardFormatTask(void);
void mcardCheckFileTask(void);
void mcardLoadTask(void);
void mcardSaveTask(void);
void mcardCheckSpaceTask(void);
void mcardProbeTask(void);
void mcardReadTask(void);
void mcardWriteTask(void);
void mcardSetResult(s32 result);

static inline int mcardStatusKind(void) {
    if (mcardState.status == MCARD_STATUS_BUSY) {
        return MCARD_CHECK_BUSY;
    }
    if (mcardState.status != MCARD_STATUS_READY) {
        return MCARD_CHECK_FAILED;
    }
    return MCARD_CHECK_OK;
}

static inline McardChannel* mcardChannelAt(s32 offset) {
    return (McardChannel*)((u8*)mcardState.chan + offset);
}

static inline int mcardProbe(s32 chan) {
    mcardSetResult(CARDUnmount(chan));
    /* From here on chan holds the byte offset of the channel's entry. */
    mcardSetResult(mcardChannelAt(chan *= sizeof(McardChannel))->probeResult);
    if (mcardState.status == MCARD_STATUS_BUSY) {
        return MCARD_CHECK_BUSY;
    }
    if (mcardState.status != MCARD_STATUS_READY) {
        return MCARD_CHECK_FAILED;
    }
    mcardSetResult(mcardChannelAt(chan)->sectorSize == 0x2000 ? 0 : -0x81);
    return mcardStatusKind();
}

static inline s32 mcardReadSerialNo(u8 chan) {
    u64 serialNo = 0;
    s32 result = CARDGetSerialNo(chan, &serialNo);

    mcardState.chan[chan].serialNo = serialNo;
    return result;
}

static inline BOOL mcardMount(s32 chan, s32 async) {
    s32 result;

    if (async == TRUE) {
        result = CARDMountAsync(chan, (CARDMemoryCard*)mcardWorkArea, NULL, NULL);
        if (result == CARD_RESULT_BUSY) {
            return TRUE;
        }
    } else {
        result = CARDMount(chan, (CARDMemoryCard*)mcardWorkArea, NULL);
    }
    mcardSetResult(result);
    return FALSE;
}

static inline BOOL mcardCheck(s32 chan, s32 async) {
    s32 result;

    if (async == TRUE) {
        result = CARDCheckAsync(chan, NULL);
        if (result == CARD_RESULT_BUSY) {
            return TRUE;
        }
    } else {
        result = CARDCheck(chan);
    }
    mcardSetResult(result);
    return FALSE;
}

static inline BOOL mcardDoFormat(s32 chan, s32 async) {
    s32 result;

    if (async == TRUE) {
        result = CARDFormatAsync(chan, NULL);
        if (result == CARD_RESULT_BUSY) {
            return TRUE;
        }
    } else {
        result = CARDFormat(chan);
    }
    mcardSetResult(result);
    return FALSE;
}

static inline int mcardFileExists(s32 chan, char* fileName) {
    CARDFileInfo fileInfo;
    char name[CARD_FILENAME_MAX + 1];
    s32 result;
    int found;

    strncpy(name, fileName, CARD_FILENAME_MAX);
    name[CARD_FILENAME_MAX] = '\0';
    if (strlen(name) >= CARD_FILENAME_MAX) {
        OSPanic("mcard.c", DEMO_VALUE(0x1F6, 0x1FE), "MemoryCard FileName Error!!");
    }
    result = CARDOpen(chan, fileName, &fileInfo);
    switch (result) {
    case CARD_RESULT_READY:
        mcardState.status = MCARD_STATUS_FILE_EXISTS;
        found = MCARD_FIND_FOUND;
        CARDClose(&fileInfo);
        break;
    case CARD_RESULT_NOFILE:
        found = MCARD_FIND_MISSING;
        break;
    default:
        mcardSetResult(result);
        found = MCARD_FIND_ERROR;
        break;
    }
    return found;
}

static inline void mcardEndTask(s16 result) {
    currentDrawingItem->currentDrawingItem->state = result;
    removeCurrentDrawingItem();
}

static inline void mcardUpdateProgress(s32 chan, s32 size) {
    s32 transferred = CARDGetXferredBytes(chan) - mcardXferStart;

    mcardState.bytesTransferred = transferred;
    mcardState.progress = transferred * 100 / size;
    if (mcardState.progress > 100) {
        mcardState.progress = 100;
    }
}

static inline BOOL mcardSetAttributes(s32 chan, s32 fileNo, u8 attr, s32 async) {
    s32 result;

    if (async == TRUE) {
        result = CARDSetAttributesAsync(chan, fileNo, attr, NULL);
        if (result == CARD_RESULT_BUSY) {
            return TRUE;
        }
    } else {
        result = CARDSetAttributes(chan, fileNo, attr);
    }
    mcardSetResult(result);
    return FALSE;
}

void mcardDelete(u8 chan, u8 async, u64 serialNo) {
    McardTask* task;

    mcardState.operation = MCARD_JOB_DELETE;
    task = (McardTask*)insertSceneTask(mcardDeleteTask, 0xFF);
    memset(&task->step, 0, 0x2C);
    task->chan = chan;
    task->async = async;
    mcardSerialNo[chan] = serialNo;
    currentDrawingItem->state = 0;
}

void mcardDeleteTask(void) {
    McardTask* task = (McardTask*)currentDrawingItem;
    McardTask* child;

    switch (task->step) {
    case MCARD_STEP_PROBE:
        switch (mcardProbe(task->chan)) {
        case MCARD_CHECK_BUSY:
            break;
        case MCARD_CHECK_OK:
            task->step = MCARD_STEP_MOUNT;
            break;
        case MCARD_CHECK_FAILED:
            task->step = DELETE_FAILED;
            break;
        }
        break;
    case MCARD_STEP_MOUNT:
        if (!mcardMount(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_MOUNT;
        }
        break;
    case MCARD_STEP_WAIT_MOUNT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_CHECK;
            break;
        default:
            task->step = DELETE_FAILED;
            break;
        }
        break;
    case MCARD_STEP_CHECK:
        if (!mcardCheck(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_CHECK;
        }
        break;
    case MCARD_STEP_WAIT_CHECK:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        default:
            task->step = MCARD_STEP_COMPARE_SERIAL;
            break;
        }
        break;
    case MCARD_STEP_COMPARE_SERIAL:
        if (mcardState.status == MCARD_STATUS_READY) {
            if (mcardReadSerialNo(task->chan) != CARD_RESULT_BUSY) {
                if (mcardState.chan[task->chan].serialNo == mcardSerialNo[task->chan]) {
                    task->step = DELETE_START;
                } else {
                    mcardState.status = MCARD_STATUS_OTHER_CARD;
                    task->step = DELETE_FAILED;
                }
            }
        } else {
            task->step = DELETE_START;
        }
        break;
    case DELETE_START:
        child = (McardTask*)insertSceneTask(mcardDeleteFileTask, 0xFF);
        memset(&child->step, 0, 0x2C);
        currentDrawingItem->state = 0;
        task->step = DELETE_WAIT;
        break;
    case DELETE_WAIT:
        switch (task->hdr.state) {
        case MCARD_TASK_RUNNING:
            break;
        case MCARD_TASK_OK:
            task->step = DELETE_UNMOUNT;
            break;
        case MCARD_TASK_FAILED:
            task->step = DELETE_FAILED;
            break;
        }
        break;
    case DELETE_UNMOUNT:
        mcardSetResult(CARDUnmount(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = DELETE_FINISH;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = DELETE_FAILED;
            break;
        }
        break;
    case DELETE_FAILED:
        task->step = DELETE_FINISH;
        break;
    case DELETE_FINISH:
        task->hdr.parent->state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
        break;
    }
}

void mcardDeleteFileTask(void) {
    McardTask* task = (McardTask*)currentDrawingItem;
    char* fileName = mcardStat.fileName;
    McardTask* parent = (McardTask*)task->hdr.parent;
    s32 result;

    switch (task->step) {
    case DELETE_FILE_START:
        if (parent->async == TRUE) {
            result = CARDDeleteAsync(parent->chan, fileName, NULL);
            if (result < 0) {
                mcardSetResult(result);
                task->step = DELETE_FILE_FAILED;
            } else {
                task->step += 1;
            }
        } else {
            result = CARDDelete(parent->chan, fileName);
            if (result < 0) {
                mcardSetResult(result);
                task->step = DELETE_FILE_FAILED;
            } else {
                task->step += 2;
            }
        }
        break;
    case DELETE_FILE_WAIT:
        mcardSetResult(CARDGetResultCode(parent->chan));
        // BUG: tests this task's state, which is always 0, instead of mcardState.status, so an async
        // delete is reported as failed at once. The game only deletes synchronously.
        switch (currentDrawingItem->state) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step += 1;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = DELETE_FILE_FAILED;
            break;
        }
        break;
    case DELETE_FILE_DONE:
        parent->hdr.state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
        break;
    case DELETE_FILE_FAILED:
        parent->hdr.state = MCARD_TASK_FAILED;
        removeCurrentDrawingItem();
        break;
    }
}

void mcardFormat(u8 chan, u8 async, u64 serialNo) {
    McardTask* task;

    mcardState.operation = MCARD_JOB_FORMAT;
    task = (McardTask*)insertSceneTask(mcardFormatTask, 0xFF);
    memset(&task->step, 0, 0x2C);
    task->chan = chan;
    task->async = async;
    mcardSerialNo[chan] = serialNo;
    currentDrawingItem->state = 0;
}

void mcardFormatTask(void) {
    McardTask* task = (McardTask*)currentDrawingItem;

    switch (task->step) {
    case MCARD_STEP_PROBE:
        switch (mcardProbe(task->chan)) {
        case MCARD_CHECK_BUSY:
            break;
        case MCARD_CHECK_OK:
            task->step = MCARD_STEP_MOUNT;
            break;
        case MCARD_CHECK_FAILED:
            task->step = FORMAT_FAILED;
            break;
        }
        break;
    case MCARD_STEP_MOUNT:
        if (!mcardMount(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_MOUNT;
        }
        break;
    case MCARD_STEP_WAIT_MOUNT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_CHECK;
            break;
        default:
            task->step = FORMAT_FAILED;
            break;
        }
        break;
    case MCARD_STEP_CHECK:
        if (!mcardCheck(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_CHECK;
        }
        break;
    case MCARD_STEP_WAIT_CHECK:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        default:
            task->step = MCARD_STEP_COMPARE_SERIAL;
            break;
        }
        break;
    case MCARD_STEP_COMPARE_SERIAL:
        if (mcardState.status == MCARD_STATUS_READY) {
            if (mcardReadSerialNo(task->chan) != CARD_RESULT_BUSY) {
                if (mcardState.chan[task->chan].serialNo == mcardSerialNo[task->chan]) {
                    task->step = FORMAT_START;
                } else {
                    mcardState.status = MCARD_STATUS_OTHER_CARD;
                    task->step = FORMAT_FAILED;
                }
            }
        } else {
            task->step = FORMAT_START;
        }
        break;
    case FORMAT_START:
        if (!mcardDoFormat(task->chan, task->async)) {
            task->step = FORMAT_WAIT;
        }
        break;
    case FORMAT_WAIT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            mcardReadSerialNo(task->chan);
            task->step = FORMAT_UNMOUNT;
            break;
        case MCARD_STATUS_IO_ERROR:
            mcardState.status = MCARD_STATUS_FORMAT_IO_ERROR;
            task->step = FORMAT_FAILED;
            break;
        default:
            mcardState.status = MCARD_STATUS_FORMAT_FAILED;
            task->step = FORMAT_FAILED;
            break;
        }
        break;
    case FORMAT_UNMOUNT:
        mcardSetResult(CARDUnmount(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = FORMAT_FINISH;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = FORMAT_FAILED;
            break;
        }
        break;
    case FORMAT_FAILED:
        task->step = FORMAT_FINISH;
        break;
    case FORMAT_FINISH:
        task->hdr.parent->state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
        break;
    }
}

#if VERSION >= VERSION_US
void mcardCheckFile(u8 chan, u8 async, const char* fileName, u64 serialNo, u8 useSerialNo) {
#else
void mcardCheckFile(u8 chan, u8 async, const char* fileName, u64 serialNo) {
#endif
    char name[CARD_FILENAME_MAX + 1];
    McardFindTask* task;

    mcardState.operation = MCARD_JOB_CHECK_FILE;
    strncpy(name, fileName, CARD_FILENAME_MAX);
    name[CARD_FILENAME_MAX] = '\0';
    if (strlen(name) >= CARD_FILENAME_MAX) {
        OSPanic("mcard.c", US_JP_DEMO(0xA6A, 0xA69, 0x9CD), "MemoryCard FileName Error!!");
    }
    task = (McardFindTask*)insertSceneTask(mcardCheckFileTask, 0xFF);
    memset(&task->step, 0, 0x2C);
    task->chan = chan;
    task->async = async;
    task->fileName = mcardFileName;
    memcpy(task->fileName, fileName, CARD_FILENAME_MAX);
#if VERSION >= VERSION_US
    if (useSerialNo) {
#elif VERSION >= VERSION_JP // the demos always take the new number
    if (mcardSerialNo[chan] == 0) {
#else
    {
#endif
        mcardSerialNo[chan] = serialNo;
    }
    currentDrawingItem->state = 0;
}

void mcardCheckFileTask(void) {
    McardFindTask* task = (McardFindTask*)currentDrawingItem;

    switch (task->step) {
    case MCARD_STEP_PROBE:
        switch (mcardProbe(task->chan)) {
        case MCARD_CHECK_BUSY:
            break;
        case MCARD_CHECK_OK:
            task->step = MCARD_STEP_MOUNT;
            break;
        case MCARD_CHECK_FAILED:
            task->step = CHECK_FILE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_MOUNT:
        if (!mcardMount(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_MOUNT;
        }
        break;
    case MCARD_STEP_WAIT_MOUNT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_CHECK;
            break;
        default:
            task->step = CHECK_FILE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_CHECK:
        if (!mcardCheck(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_CHECK;
        }
        break;
    case MCARD_STEP_WAIT_CHECK:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_COMPARE_SERIAL;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = CHECK_FILE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_COMPARE_SERIAL:
        if (mcardState.status == MCARD_STATUS_READY) {
            if (mcardReadSerialNo(task->chan) != CARD_RESULT_BUSY) {
                if (mcardState.chan[task->chan].serialNo != 0) {
                    if (mcardSerialNo[task->chan] == 0) {
                        task->step = CHECK_FILE_FIND;
                    } else if (mcardState.chan[task->chan].serialNo == mcardSerialNo[task->chan]) {
                        task->step = CHECK_FILE_FIND;
                    } else {
                        mcardState.status = MCARD_STATUS_OTHER_CARD;
                        task->step = CHECK_FILE_FINISH;
                    }
                } else {
                    task->step = CHECK_FILE_FINISH;
                }
            }
        } else {
            task->step = CHECK_FILE_FINISH;
        }
        break;
    case CHECK_FILE_FIND:
        switch (mcardFileExists(task->chan, task->fileName)) {
        case MCARD_FIND_FOUND:
            task->found = 1;
            task->step = CHECK_FILE_UNMOUNT;
            break;
        case MCARD_FIND_MISSING:
            task->step = CHECK_FILE_UNMOUNT;
            break;
        case MCARD_FIND_ERROR:
            task->step = CHECK_FILE_FINISH;
            break;
        }
        break;
    case CHECK_FILE_UNMOUNT:
        mcardSetResult(CARDUnmount(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            if (task->found == 1) {
                mcardState.status = MCARD_STATUS_FILE_EXISTS;
            }
            task->step = CHECK_FILE_FINISH;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = CHECK_FILE_FINISH;
            break;
        }
        break;
    case CHECK_FILE_FINISH:
        task->hdr.parent->state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
        break;
    }
}

#if VERSION >= VERSION_JP // the demos pass the values one by one, without a callback and flags
void mcardLoad(McardRequest* req, u64 serialNo) {
    char name[CARD_FILENAME_MAX + 1];
    McardLoadTask* task;

    if (req->size % CARD_READ_SIZE != 0) {
        OSPanic("mcard.c", 0x970, "MemoryCard LoadSize Error!!");
    }
#if VERSION >= VERSION_EU
    mcardState.operation = MCARD_JOB_LOAD;
#endif
    strncpy(name, req->fileName, CARD_FILENAME_MAX);
    name[CARD_FILENAME_MAX] = '\0';
    if (strlen(name) >= CARD_FILENAME_MAX) {
        OSPanic("mcard.c", 0x979, "MemoryCard FileName Error!!");
    }
    task = (McardLoadTask*)insertSceneTask(mcardLoadTask, 0xFF);
    task->chan = req->chan;
    task->async = req->async;
    task->buffer = req->buffer;
    task->size = req->size;
    task->fileName = mcardFileName;
    memcpy(task->fileName, req->fileName, CARD_FILENAME_MAX);
    mcardSerialNo[req->chan] = serialNo;
    mcardCallback = req->callback;
    mcardCallbackArg = req->callbackArg;
    mcardRequestFlags = req->flags;
    currentDrawingItem->state = 0;
}
#else
void mcardLoad(u8 chan, u8 async, void* buffer, s32 size, const char* fileName, u64 serialNo) {
    char name[CARD_FILENAME_MAX + 1];
    McardLoadTask* task;

    if (size % CARD_READ_SIZE != 0) {
        OSPanic("mcard.c", 0x8D6, "MemoryCard LoadSize Error!!");
    }
    mcardState.operation = MCARD_JOB_LOAD;
    strncpy(name, fileName, CARD_FILENAME_MAX);
    name[CARD_FILENAME_MAX] = '\0';
    if (strlen(name) >= CARD_FILENAME_MAX) {
        OSPanic("mcard.c", 0x8DF, "MemoryCard FileName Error!!");
    }
    task = (McardLoadTask*)insertSceneTask(mcardLoadTask, 0xFF);
    memset(&task->fileInfo, 0, 0x2C);
    task->chan = chan;
    task->async = async;
    task->buffer = buffer;
    task->size = size;
    task->fileName = mcardFileName;
    memcpy(task->fileName, fileName, CARD_FILENAME_MAX);
    mcardSerialNo[chan] = serialNo;
    currentDrawingItem->state = 0;
}
#endif

void mcardLoadTask(void) {
    McardLoadTask* task = (McardLoadTask*)currentDrawingItem;
    McardTask* child;
#if VERSION >= VERSION_JP // the demos have no callback
    McardCallbackFn callback;
    u32 result;
#endif

    switch (task->step) {
    case MCARD_STEP_PROBE:
        switch (mcardProbe(task->chan)) {
        case MCARD_CHECK_BUSY:
            break;
        case MCARD_CHECK_OK:
            task->step = MCARD_STEP_MOUNT;
            break;
        case MCARD_CHECK_FAILED:
            task->step = LOAD_FINISH;
            break;
        }
        break;
    case MCARD_STEP_MOUNT:
        if (!mcardMount(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_MOUNT;
        }
        break;
    case MCARD_STEP_WAIT_MOUNT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_CHECK;
            break;
        default:
            task->step = LOAD_FINISH;
            break;
        }
        break;
    case MCARD_STEP_CHECK:
        if (!mcardCheck(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_CHECK;
        }
        break;
    case MCARD_STEP_WAIT_CHECK:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_COMPARE_SERIAL;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = LOAD_FINISH;
            break;
        }
        break;
    case MCARD_STEP_COMPARE_SERIAL:
        if (mcardState.status == MCARD_STATUS_READY) {
            if (mcardReadSerialNo(task->chan) != CARD_RESULT_BUSY) {
                if (mcardState.chan[task->chan].serialNo != 0) {
                    if (mcardState.chan[task->chan].serialNo == mcardSerialNo[task->chan]) {
                        task->step = LOAD_START;
                    } else {
                        mcardState.status = MCARD_STATUS_OTHER_CARD;
                        task->step = LOAD_FINISH;
                    }
                } else {
                    mcardState.status = MCARD_STATUS_OTHER_CARD;
                    task->step = LOAD_FINISH;
                }
            }
        } else {
            task->step = LOAD_FINISH;
        }
        break;
    case LOAD_START:
        child = (McardTask*)insertSceneTask(mcardReadTask, 0xFF);
        memset(&child->step, 0, 0x2C);
        task->step = LOAD_WAIT;
        currentDrawingItem->state = 0;
        break;
    case LOAD_WAIT:
        switch (task->hdr.state) {
        case MCARD_TASK_RUNNING:
            break;
        case MCARD_TASK_OK:
#if VERSION >= VERSION_JP // the demos have no callback
            callback = mcardCallback;
            if (callback != NULL && (result = callback(task->buffer, task->size, mcardCallbackArg)) != MCARD_STATUS_READY) {
                mcardState.status = result;
            } else {
                task->step = LOAD_UNMOUNT;
                break;
            }
#else
            task->step = LOAD_UNMOUNT;
            break;
#endif
        case MCARD_TASK_FAILED:
            task->step = LOAD_FINISH;
            break;
        }
        break;
    case LOAD_UNMOUNT:
        mcardSetResult(CARDUnmount(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = LOAD_FINISH;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = LOAD_FINISH;
            break;
        }
        break;
    case LOAD_FINISH:
        task->hdr.parent->state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
        break;
    }
}

#if VERSION >= VERSION_JP // the demos take the values one by one, below
void mcardSave(McardRequest* req, u64 serialNo) {
    McardSaveTask* task;
    u8 attr;

    if (req->size % CARD_READ_SIZE != 0) {
        OSPanic("mcard.c", 0x822, "MemoryCard SaveSize Error!!");
    }
    mcardState.operation = MCARD_JOB_SAVE;
    task = (McardSaveTask*)insertSceneTask(mcardSaveTask, 0xFF);
    task->chan = req->chan;
    task->async = req->async;
    task->buffer = req->buffer;
    task->size = req->size;
    attr = req->attr;
    if (attr == 0) {
        attr = CARD_ATTR_PUBLIC;
    }
    task->attr = attr;
    mcardSerialNo[task->chan] = serialNo;
    mcardCallback = req->callback;
    mcardCallbackArg = req->callbackArg;
    mcardRequestFlags = req->flags;
    currentDrawingItem->state = 0;
}
#else
void mcardSave(u8 chan, u8 async, void* buffer, s32 size, u8 attr, u64 serialNo) {
    McardSaveTask* task;

    if (size % CARD_READ_SIZE != 0) {
        OSPanic("mcard.c", 0x7E1, "MemoryCard SaveSize Error!!");
    }
    mcardState.operation = MCARD_JOB_SAVE;
    task = (McardSaveTask*)insertSceneTask(mcardSaveTask, 0xFF);
    memset(&task->fileInfo, 0, 0x2C);
    task->chan = chan;
    task->async = async;
    task->buffer = buffer;
    task->size = size;
    if (attr == 0) {
        attr = CARD_ATTR_PUBLIC;
    }
    task->attr = attr;
    mcardSerialNo[chan] = serialNo;
    currentDrawingItem->state = 0;
}
#endif

static BOOL mcardLoadOpeningBnr(OpeningBnr* bnr) {
    DVDFileInfo fileInfo;

    if (!DVDOpen("/opening.bnr", &fileInfo)) {
        return FALSE;
    }
    if (OSRoundUp32B(fileInfo.length) < sizeof(OpeningBnr)) {
        return FALSE;
    }
    if (DVDReadPrio(&fileInfo, bnr, sizeof(OpeningBnr), 0, 2) == 0) {
        return FALSE;
    }
    if (bnr->magic != 'BNR1') {
        return FALSE;
    }
    return TRUE;
}

#ifdef LITTLE_ENDIAN_CPU
// The icon and the banner are big-endian byte arrays in the program. Their colours stay so: the card wants them that way.
static void swapWords(void* data, u32 count) {
    u32* word = data;

    while (count-- != 0) {
        *word = BE32(*word);
        word++;
    }
}

static void swapTexPalette(TEXPalettePtr pal) {
    TEXDescriptorPtr descriptor;
    TEXHeaderPtr texture;
    CLUTHeaderPtr clut;
    u32 i, j;

    swapWords(pal, sizeof(*pal) / 4);
    descriptor = (TEXDescriptorPtr)((uptr)pal->descriptorArray + (uptr)pal);
    swapWords(descriptor, pal->numDescriptors * sizeof(*descriptor) / 4);
    for (i = 0; i < pal->numDescriptors; i++) {
        texture = (TEXHeaderPtr)((uptr)descriptor[i].textureHeader + (uptr)pal);
        texture->height = BE16(texture->height);
        texture->width = BE16(texture->width);
        swapWords(&texture->format, (OFFSET_OF(TEXHeader, edgeLODEnable) - OFFSET_OF(TEXHeader, format)) / 4);
        for (j = 0; j < i && descriptor[j].CLUTHeader != descriptor[i].CLUTHeader; j++) {
        }
        if (descriptor[i].CLUTHeader != NULL && j == i) { // the icons share one
            clut = (CLUTHeaderPtr)((uptr)descriptor[i].CLUTHeader + (uptr)pal);
            clut->numEntries = BE16(clut->numEntries);
            swapWords(&clut->format, 2);
        }
    }
}
#endif

static void UnpackTexPalette(TEXPalettePtr pal) {
    u16 i;

#ifdef LITTLE_ENDIAN_CPU
    swapTexPalette(pal);
#endif
    if (pal->versionNumber != 2142000) {
        OSPanic("mcard.c", DEMO_VALUE(0x520, 0x52F), "invalid version number for texture palette");
    }
    pal->descriptorArray = (TEXDescriptorPtr)((uptr)pal->descriptorArray + (uptr)pal);
    for (i = 0; i < pal->numDescriptors; i++) {
        if (pal->descriptorArray[i].textureHeader) {
            pal->descriptorArray[i].textureHeader =
                (TEXHeaderPtr)((uptr)pal->descriptorArray[i].textureHeader + (uptr)pal);
            if (!pal->descriptorArray[i].textureHeader->unpacked) {
                pal->descriptorArray[i].textureHeader->data =
                    (Ptr)((uptr)pal->descriptorArray[i].textureHeader->data + (uptr)pal);
                pal->descriptorArray[i].textureHeader->unpacked = TRUE;
            }
        }
        if (pal->descriptorArray[i].CLUTHeader) {
            pal->descriptorArray[i].CLUTHeader =
                (CLUTHeaderPtr)((uptr)pal->descriptorArray[i].CLUTHeader + (uptr)pal);
            if (!pal->descriptorArray[i].CLUTHeader->unpacked) {
                pal->descriptorArray[i].CLUTHeader->data =
                    (Ptr)((uptr)pal->descriptorArray[i].CLUTHeader->data + (uptr)pal);
                pal->descriptorArray[i].CLUTHeader->unpacked = TRUE;
            }
        }
    }
}

void mcardSaveTask(void) {
    McardSaveTask* task = (McardSaveTask*)currentDrawingItem;
    McardTask* child;
#if VERSION >= VERSION_JP // the demos have no callback
    McardCallbackFn callback;
    u32 result;
#endif

    switch (task->step) {
    case MCARD_STEP_PROBE:
        switch (mcardProbe(task->chan)) {
        case MCARD_CHECK_BUSY:
            break;
        case MCARD_CHECK_OK:
            task->step = MCARD_STEP_MOUNT;
            break;
        case MCARD_CHECK_FAILED:
            task->step = SAVE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_MOUNT:
        if (!mcardMount(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_MOUNT;
        }
        break;
    case MCARD_STEP_WAIT_MOUNT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_CHECK;
            break;
        default:
            task->step = SAVE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_CHECK:
        if (!mcardCheck(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_CHECK;
        }
        break;
    case MCARD_STEP_WAIT_CHECK:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_COMPARE_SERIAL;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = SAVE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_COMPARE_SERIAL:
        if (mcardState.status == MCARD_STATUS_READY) {
            if (mcardReadSerialNo(task->chan) != CARD_RESULT_BUSY) {
                if (mcardState.chan[task->chan].serialNo != 0) {
                    if (mcardState.chan[task->chan].serialNo == mcardSerialNo[task->chan]) {
                        task->step = SAVE_START;
                    } else {
                        mcardState.status = MCARD_STATUS_OTHER_CARD;
                        task->step = SAVE_FINISH;
                    }
                } else {
                    mcardState.status = MCARD_STATUS_OTHER_CARD;
                    task->step = SAVE_FINISH;
                }
            }
        } else {
            task->step = SAVE_FINISH;
        }
        break;
    case SAVE_START:
#if VERSION >= VERSION_JP // the demos have no callback
        callback = mcardCallback;
        if (callback != NULL && (result = callback(task->buffer, task->size, mcardCallbackArg)) != MCARD_STATUS_READY) {
            mcardState.status = result;
            task->step = SAVE_FINISH;
        } else
#endif
        {
            child = (McardTask*)insertSceneTask(mcardWriteTask, 0xFF);
            memset(&child->step, 0, 0x2C);
            task->step = SAVE_WAIT;
            currentDrawingItem->state = 0;
        }
        break;
    case SAVE_WAIT:
        switch (task->hdr.state) {
        case MCARD_TASK_RUNNING:
            break;
        case MCARD_TASK_OK:
            task->step = SAVE_UNMOUNT;
            break;
        case MCARD_TASK_FAILED:
            task->step = SAVE_FINISH;
            break;
        }
        break;
    case SAVE_UNMOUNT:
        mcardSetResult(CARDUnmount(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = SAVE_FINISH;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = SAVE_FINISH;
            break;
        }
        break;
    case SAVE_FINISH:
#if VERSION >= VERSION_JP // in the demos mcardWriteTask frees the image
        freeMemoryBlock(mcardSaveImage);
        mcardEndTask(MCARD_TASK_OK);
#else
        task->hdr.parent->state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
#endif
        break;
    }
}

void mcardCheckSpace(u8 chan, u8 async, s16 blocksNeeded, const char* fileName, u64 serialNo) {
    McardSpaceTask* task;

    mcardState.operation = MCARD_JOB_CHECK_SPACE;
    task = (McardSpaceTask*)insertSceneTask(mcardCheckSpaceTask, 0xFF);
    memset(&task->step, 0, 0x2C);
    task->chan = chan;
    task->async = async;
    task->blocksNeeded = blocksNeeded;
    task->fileName = mcardFileName;
    memcpy(task->fileName, fileName, CARD_FILENAME_MAX);
    mcardSerialNo[chan] = serialNo;
    currentDrawingItem->state = 0;
}

void mcardCheckSpaceTask(void) {
    McardSpaceTask* task = (McardSpaceTask*)currentDrawingItem;
    McardChannel* info;
    s32 result;
    u8 chan;

    switch (task->step) {
    case MCARD_STEP_PROBE:
        switch (mcardProbe(task->chan)) {
        case MCARD_CHECK_BUSY:
            break;
        case MCARD_CHECK_OK:
            task->step = MCARD_STEP_MOUNT;
            break;
        case MCARD_CHECK_FAILED:
            task->step = CHECK_SPACE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_MOUNT:
        if (!mcardMount(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_MOUNT;
        }
        break;
    case MCARD_STEP_WAIT_MOUNT:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_CHECK;
            break;
        default:
            task->step = CHECK_SPACE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_CHECK:
        if (!mcardCheck(task->chan, task->async)) {
            task->step = MCARD_STEP_WAIT_CHECK;
        }
        break;
    case MCARD_STEP_WAIT_CHECK:
        mcardSetResult(CARDGetResultCode(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = MCARD_STEP_COMPARE_SERIAL;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = CHECK_SPACE_FINISH;
            break;
        }
        break;
    case MCARD_STEP_COMPARE_SERIAL:
        if (mcardState.status == MCARD_STATUS_READY) {
            if (mcardReadSerialNo(task->chan) != CARD_RESULT_BUSY) {
                if (mcardState.chan[task->chan].serialNo != 0) {
                    if (mcardState.chan[task->chan].serialNo == mcardSerialNo[task->chan]) {
                        task->step = CHECK_SPACE_FIND_FILE;
                    } else {
                        mcardState.status = MCARD_STATUS_OTHER_CARD;
                        task->step = CHECK_SPACE_FINISH;
                    }
                } else {
                    mcardState.status = MCARD_STATUS_OTHER_CARD;
                    task->step = CHECK_SPACE_FINISH;
                }
            }
        } else {
            task->step = CHECK_SPACE_FINISH;
        }
        break;
    case CHECK_SPACE_FIND_FILE:
        switch (mcardFileExists(task->chan, task->fileName)) {
        case MCARD_FIND_FOUND:
            task->result = SPACE_ENOUGH;
            task->step = CHECK_SPACE_UNMOUNT;
            break;
        case MCARD_FIND_MISSING:
            task->step = CHECK_SPACE_COUNT_FREE;
            break;
        case MCARD_FIND_ERROR:
            task->step = CHECK_SPACE_FINISH;
            break;
        }
        break;
    case CHECK_SPACE_COUNT_FREE:
        chan = task->chan;
        result = CARDFreeBlocks(chan, &mcardState.chan[chan].freeBytes, &mcardState.chan[chan].freeFiles);
        if (result >= 0) {
            mcardState.chan[chan].freeBlocks = mcardState.chan[chan].freeBytes / mcardState.chan[chan].sectorSize;
            mcardState.chan[chan].userBlocks =
                ((mcardState.chan[chan].memSize << 20) / 8) / mcardState.chan[chan].sectorSize - CARD_NUM_SYSTEM_BLOCK;
        }
        mcardSetResult(result);
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            info = &mcardState.chan[task->chan];
            if (info->freeFiles == 0) {
                task->result = SPACE_NO_FREE_FILES;
            } else if (task->blocksNeeded > info->freeBlocks) {
                task->result = SPACE_NO_SPACE;
            } else {
                task->result = SPACE_ENOUGH;
            }
            task->step = CHECK_SPACE_UNMOUNT;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = CHECK_SPACE_FINISH;
            break;
        }
        break;
    case CHECK_SPACE_UNMOUNT:
        mcardSetResult(CARDUnmount(task->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            switch (task->result) {
            case SPACE_NO_FREE_FILES:
                mcardState.status = MCARD_STATUS_NO_FREE_FILES;
                break;
            case SPACE_NO_SPACE:
                mcardState.status = MCARD_STATUS_NO_SPACE;
                break;
            }
            task->step = CHECK_SPACE_FINISH;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = CHECK_SPACE_FINISH;
            break;
        }
        break;
    case CHECK_SPACE_FINISH:
        task->hdr.parent->state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
        break;
    }
}

#if VERSION >= VERSION_JP // the demos have no such function
u16 mcardCrc16(u8* data, s32 length) {
    u16 crc = 0xFFFF;

    while (--length >= 0) {
        crc = (crc << 8) ^ crcTable[(crc >> 8) ^ *data++];
    }
    return ~crc;
}
#endif

static inline u16 mcardChecksum(s32 length, u8* data) {
    u16 crc = 0xFFFF;

    while (--length >= 0) {
        crc = (crc << 8) ^ crcTable[(crc >> 8) ^ *data++];
    }
    return ~crc;
}

void mcardProbeTask(void) {
    int i;

    if (mcardState.operation == MCARD_JOB_STOP_PROBE) {
        removeCurrentDrawingItem();
    } else {
        for (i = 0; i < 2; i++) {
            mcardState.chan[i].probeResult =
                CARDProbeEx(i, &mcardState.chan[i].memSize, &mcardState.chan[i].sectorSize);
        }
    }
}

void mcardReadTask(void) {
    McardTask* task = (McardTask*)currentDrawingItem;
    CARDStat* stat = &mcardStat;
    McardLoadTask* parent = (McardLoadTask*)task->hdr.parent;
    s32 result;
    u8* buffer;

    switch (task->step) {
    case READ_OPEN:
        result = CARDOpen(parent->chan, parent->fileName, &parent->fileInfo);
        if (result == CARD_RESULT_READY) {
            parent->fileNo = parent->fileInfo.fileNo;
        } else {
            mcardSetResult(result);
            mcardEndTask(MCARD_TASK_FAILED);
            break;
        }
        result = CARDGetStatus(parent->chan, parent->fileNo, stat);
        if (result == CARD_RESULT_READY) {
            if (stat->iconAddr == 0xFFFFFFFF || stat->commentAddr == 0xFFFFFFFF) {
                mcardSetResult(CARD_RESULT_CANCELED);
                mcardState.status = MCARD_STATUS_BAD_DATA;
                mcardEndTask(MCARD_TASK_FAILED);
                break;
            }
        } else {
            mcardSetResult(result);
            mcardEndTask(MCARD_TASK_FAILED);
            break;
        }
        task->step++;
        break;
    case READ_START:
        mcardXferStart = CARDGetXferredBytes(parent->chan);
        if (parent->async == TRUE) {
            result = CARDReadAsync(&parent->fileInfo, parent->buffer, parent->size, stat->offsetData, NULL);
            if (result < 0) {
                mcardSetResult(result);
                CARDClose(&parent->fileInfo);
                mcardEndTask(MCARD_TASK_FAILED);
            } else {
                task->step++;
            }
        } else {
            result = CARDRead(&parent->fileInfo, parent->buffer, parent->size, stat->offsetData);
            CARDClose(&parent->fileInfo);
            if (result < 0) {
                mcardSetResult(result);
                mcardEndTask(MCARD_TASK_FAILED);
            } else {
                task->step += 2;
            }
        }
        break;
    case READ_WAIT:
        mcardUpdateProgress(parent->chan, parent->size);
        mcardSetResult(CARDGetResultCode(parent->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            CARDClose(&parent->fileInfo);
            task->step++;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            CARDClose(&parent->fileInfo);
            mcardEndTask(MCARD_TASK_FAILED);
            break;
        }
        break;
    case READ_CHECK_CRC:
#if VERSION >= VERSION_JP // the demos always check
        if (!(mcardRequestFlags & 1)) {
#else
        {
#endif
            buffer = parent->buffer;
            if (BE16(*(u16*)(buffer + 0x40)) != mcardChecksum(parent->size - 0x44, buffer + 0x44)) {
                SAVE_TO_HOST(buffer);
                mcardState.status = MCARD_STATUS_BAD_DATA;
                task->hdr.parent->state = MCARD_TASK_FAILED;
                removeCurrentDrawingItem();
                break;
            }
        }
        SAVE_TO_HOST(parent->buffer);
        task->step++;
#if VERSION < VERSION_JP // the demos end the task in the next frame
        break;
#endif
    case READ_DONE:
#if VERSION >= VERSION_JP // the demos leave the other task's state to the next frame
        mcardEndTask(MCARD_TASK_OK);
#else
        parent->hdr.state = MCARD_TASK_OK;
        removeCurrentDrawingItem();
#endif
        break;
    }
}

void mcardWriteTask(void) {
    McardTask* task = (McardTask*)currentDrawingItem;
    McardSaveTask* parent = (McardSaveTask*)task->hdr.parent;
    CARDStat* stat = &mcardStat;
    u8* buffer;
    char name[CARD_FILENAME_MAX + 1];
    s32 result;

#if VERSION >= VERSION_JP // the demos do not look for a card that was taken out
    if (mcardState.chan[parent->chan].probeResult == CARD_RESULT_NOCARD) {
        task->step = WRITE_FAILED;
    }
#endif
    switch (task->step) {
    case WRITE_OPEN:
        buffer = parent->buffer;
        memcpy(buffer, mcardComment, sizeof(mcardComment));
        SAVE_TO_CARD(buffer);
#if VERSION >= VERSION_JP // the demos always check
        if (!(mcardRequestFlags & 1)) {
#else
        {
#endif
            *(u16*)(buffer + 0x40) = BE16(mcardChecksum(parent->size - 0x44, (u8*)parent->buffer + 0x44));
        }
        memcpy(mcardDataBuffer, parent->buffer, parent->size);
        SAVE_TO_HOST(buffer);
        if (stat->commentAddr + parent->size > stat->length) {
            OSPanic("mcard.c", DEMO_VALUE(0x395, 0x3A4), "MemoryCard SizeOver Error!!");
        }
        strncpy(name, stat->fileName, CARD_FILENAME_MAX);
        name[CARD_FILENAME_MAX] = '\0';
        if (strlen(name) >= CARD_FILENAME_MAX) {
            OSPanic("mcard.c", DEMO_VALUE(0x39B, 0x3AA), "MemoryCard FileName Error!!");
        }
        result = CARDOpen(parent->chan, stat->fileName, &parent->fileInfo);
        switch (result) {
        case CARD_RESULT_NOFILE:
            task->step++;
            break;
        case CARD_RESULT_READY:
            task->step += 3;
            break;
        default:
            mcardSetResult(result);
            task->step = WRITE_FAILED;
            break;
        }
        break;
    case WRITE_CREATE:
        if (parent->async == TRUE) {
            result = CARDCreateAsync(parent->chan, stat->fileName, stat->length, &parent->fileInfo, NULL);
            if (result < 0) {
                mcardSetResult(result);
                CARDClose(&parent->fileInfo);
                task->step = WRITE_FAILED;
            } else {
                task->step++;
            }
        } else {
            result = CARDCreate(parent->chan, stat->fileName, stat->length, &parent->fileInfo);
            if (result < 0) {
                mcardSetResult(result);
                CARDClose(&parent->fileInfo);
                task->step = WRITE_FAILED;
            } else {
                task->step += 2;
            }
        }
        break;
    case WRITE_WAIT_CREATE:
        mcardSetResult(CARDGetResultCode(parent->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step++;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            CARDClose(&parent->fileInfo);
            task->step = WRITE_FAILED;
            break;
        }
        break;
    case WRITE_START:
        mcardXferStart = CARDGetXferredBytes(parent->chan);
        parent->fileNo = parent->fileInfo.fileNo;
        if (parent->async == TRUE) {
            result = CARDWriteAsync(&parent->fileInfo, mcardSaveImage, stat->length, 0, NULL);
            if (result < 0) {
                mcardSetResult(result);
                CARDClose(&parent->fileInfo);
                task->step = WRITE_FAILED;
            } else {
                task->step++;
            }
        } else {
            result = CARDWrite(&parent->fileInfo, mcardSaveImage, stat->length, 0);
            CARDClose(&parent->fileInfo);
            if (result < 0) {
                mcardSetResult(result);
                task->step = WRITE_FAILED;
            } else {
                task->step += 2;
            }
        }
        break;
    case WRITE_WAIT:
        mcardUpdateProgress(parent->chan, stat->length);
        mcardSetResult(CARDGetResultCode(parent->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            CARDClose(&parent->fileInfo);
            task->step++;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            CARDClose(&parent->fileInfo);
            task->step = WRITE_FAILED;
            break;
        }
        break;
    case WRITE_SET_STATUS:
        if (parent->async == TRUE) {
            result = CARDSetStatusAsync(parent->chan, parent->fileNo, stat, NULL);
            if (result < 0) {
                mcardSetResult(result);
                task->step = WRITE_FAILED;
            } else {
                task->step++;
            }
        } else {
            result = CARDSetStatus(parent->chan, parent->fileNo, stat);
            if (result < 0) {
                mcardSetResult(result);
                task->step = WRITE_FAILED;
            } else {
                task->step += 2;
            }
        }
        break;
    case WRITE_WAIT_STATUS:
        mcardSetResult(CARDGetResultCode(parent->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step++;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = WRITE_FAILED;
            break;
        }
        break;
    case WRITE_SET_ATTRIBUTES:
        if (!mcardSetAttributes(parent->chan, parent->fileNo, parent->attr, parent->async)) {
            task->step++;
        }
        break;
    case WRITE_WAIT_ATTRIBUTES:
        mcardSetResult(CARDGetResultCode(parent->chan));
        switch (mcardState.status) {
        case MCARD_STATUS_BUSY:
            break;
        case MCARD_STATUS_READY:
            task->step = WRITE_DONE;
            break;
        case MCARD_STATUS_OTHER_CARD:
        default:
            task->step = WRITE_FAILED;
            break;
        }
        break;
    case WRITE_DONE:
#if VERSION < VERSION_JP // the demos free the image here, not in the task that asked
        freeMemoryBlock(mcardSaveImage);
#endif
        mcardEndTask(MCARD_TASK_OK);
        break;
    case WRITE_FAILED:
#if VERSION < VERSION_JP // the demos free the image here, not in the task that asked
        freeMemoryBlock(mcardSaveImage);
#endif
        mcardEndTask(MCARD_TASK_FAILED);
        break;
    }
}

void mcardBuildHeader(const char* fileName, void* banner, s32 bannerSize, void* icon, s32 iconSize,
                        u32 iconSpeed, u32 animType, const char* title, const char* comment, s32 blocks) {
    u16 speed;
    TEXPalettePtr pal;
    int i;
    char* header;
    TEXDescriptorPtr desc;
    OpeningBnr* openingBnr = NULL;
    u8* dst;
    CARDStat* stat;
    s16 hasClut;

    memset(&mcardStat, 0, 0x6C);
    stat = &mcardStat;
    stat->length = blocks * 0x2000;
    mcardSaveImage = _OSAllocFromHeap(0x20, stat->length);
    memset(mcardSaveImage, 0, stat->length);
    strncpy(mcardStat.fileName, fileName, CARD_FILENAME_MAX);
    if ((banner == NULL && bannerSize == 0) || title == NULL) {
        openingBnr = _OSAllocFromHeap(0x20, sizeof(OpeningBnr));
        if (!mcardLoadOpeningBnr(openingBnr)) {
            OSPanic("mcard.c", DEMO_VALUE(0x2EC, 0x2F4), "\"opening.bnr\" is not found in the root directory.\n");
        }
    }
    header = (char*)mcardComment;
    memset(header, 0, 4);
    if (title == NULL) {
        strncpy(header, openingBnr->shortTitle, 0x1F);
    } else {
        strncpy(header, title, 0x1F);
    }
    memset(header + 0x20, 0, 4);
    strncpy(header + 0x20, comment, 0x1F);
    mcardStat.iconAddr = 0;
    dst = mcardSaveImage;
    if (banner == NULL) {
        if (bannerSize == 0) {
            mcardStat.bannerFormat = CARD_STAT_BANNER_RGB5A3;
            memcpy(dst, openingBnr->pixels, CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT * 2);
            mcardState.hasBanner = TRUE;
            dst += CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT * 2;
        }
    } else {
        pal = _OSAllocFromHeap(0x20, bannerSize);
        memcpy(pal, banner, bannerSize);
        UnpackTexPalette(pal);
        desc = TEXGet(pal, 0);
        switch (desc->textureHeader->format) {
        case GX_TF_RGB5A3:
            mcardStat.bannerFormat = CARD_STAT_BANNER_RGB5A3;
            memcpy(dst, desc->textureHeader->data, CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT * 2);
            dst += CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT * 2;
            break;
        case GX_TF_C8:
            mcardStat.bannerFormat = CARD_STAT_BANNER_C8;
            memcpy(dst, desc->textureHeader->data, CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT);
            memcpy(dst + CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT, desc->CLUTHeader->data, MCARD_CLUT_BYTES);
            dst += CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT + MCARD_CLUT_BYTES;
            break;
        default:
            OSPanic("mcard.c", DEMO_VALUE(0x326, 0x32E), "Unsupported banner texture format.");
            break;
        }
        freeMemoryBlock(pal);
        mcardState.hasBanner = TRUE;
    }
    if (icon != NULL) {
        hasClut = 0;
        pal = _OSAllocFromHeap(0x20, iconSize);
        memcpy(pal, icon, iconSize);
        UnpackTexPalette(pal);
        speed = iconSpeed & CARD_STAT_SPEED_MASK;
        stat = &mcardStat;
        for (i = 0; i < pal->numDescriptors && i < CARD_ICON_MAX; i++) {
            desc = TEXGet(pal, i);
            switch (desc->textureHeader->format) {
            case GX_TF_RGB5A3:
                CARDSetIconFormat(stat, i, CARD_STAT_ICON_RGB5A3);
                memcpy(dst, desc->textureHeader->data, CARD_ICON_WIDTH * CARD_ICON_HEIGHT * 2);
                dst += CARD_ICON_WIDTH * CARD_ICON_HEIGHT * 2;
                break;
            case GX_TF_C8:
                CARDSetIconFormat(stat, i, CARD_STAT_ICON_C8);
                memcpy(dst, desc->textureHeader->data, CARD_ICON_WIDTH * CARD_ICON_HEIGHT);
                hasClut = 1;
                dst += CARD_ICON_WIDTH * CARD_ICON_HEIGHT;
                break;
            default:
                OSPanic("mcard.c", DEMO_VALUE(0x349, 0x351), "Unsupported icon texture formant.");
                break;
            }
            CARDSetIconSpeed(stat, i, speed);
        }
        for (; i < CARD_ICON_MAX; i++) {
            CARDSetIconFormat(stat, i, CARD_STAT_ICON_NONE);
            CARDSetIconSpeed(stat, i, CARD_STAT_SPEED_END);
        }
        mcardState.iconCount = i;
        if (hasClut == 1) {
            memcpy(dst, desc->CLUTHeader->data, MCARD_CLUT_BYTES);
            dst += MCARD_CLUT_BYTES;
        }
        mcardStat.bannerFormat |= (u8)(animType & CARD_STAT_ANIM_MASK);
        freeMemoryBlock(pal);
    }
    if (openingBnr != NULL) {
        freeMemoryBlock(openingBnr);
    }
    mcardDataBuffer = dst;
    mcardStat.commentAddr = dst - (u8*)mcardSaveImage;
}

int mcardCalcBlocks(int bannerFormat, int iconSize, int dataSize) {
    int size;
    int blocks;

    switch (bannerFormat) {
    case MCARD_BANNER_NONE:
        bannerFormat = 0;
        break;
    case MCARD_BANNER_RGB:
        bannerFormat = CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT * 2;
        break;
    case MCARD_BANNER_CI:
        bannerFormat = CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT + MCARD_CLUT_BYTES;
        break;
    }
    size = bannerFormat + iconSize + dataSize;
    blocks = size / 0x2000;
    if (size % 0x2000 != 0) {
        blocks++;
    }
    return blocks;
}

void mcardStopProbe(void) {
    mcardState.operation = MCARD_JOB_STOP_PROBE;
}

void mcardStartProbe(void) {
    memset(&mcardState, 0, sizeof(McardState));
    mcardState.status = MCARD_STATUS_BUSY;
    mcardState.chan[0].probeResult = CARD_RESULT_BUSY;
    mcardState.chan[1].probeResult = CARD_RESULT_BUSY;
    insertSceneTask(mcardProbeTask, 0xF0);
}

void mcardInit(void) {
    CARDInit();
}

void mcardSetResult(s32 result) {
    mcardState.result = result;
    switch (result) {
    case CARD_RESULT_READY:
        mcardState.status = MCARD_STATUS_READY;
        break;
    case CARD_RESULT_BUSY:
        mcardState.status = MCARD_STATUS_BUSY;
        break;
    case CARD_RESULT_NOCARD:
        mcardState.status = MCARD_STATUS_NO_CARD;
        break;
    case CARD_RESULT_BROKEN:
        mcardState.status = MCARD_STATUS_BROKEN;
        break;
    case CARD_RESULT_ENCODING:
        mcardState.status = MCARD_STATUS_WRONG_ENCODING;
        break;
    case CARD_RESULT_IOERROR:
    case CARD_RESULT_FATAL_ERROR:
        mcardState.status = MCARD_STATUS_IO_ERROR;
        break;
    case CARD_RESULT_WRONGDEVICE:
        mcardState.status = MCARD_STATUS_WRONG_DEVICE;
        break;
    case CARD_RESULT_NOENT:
        mcardState.status = MCARD_STATUS_NO_FREE_FILES;
        break;
    case CARD_RESULT_INSSPACE:
        mcardState.status = MCARD_STATUS_NO_SPACE;
        break;
    case CARD_RESULT_EXIST:
        mcardState.status = MCARD_STATUS_FILE_EXISTS;
        break;
    case CARD_RESULT_NOPERM:
    case CARD_RESULT_LIMIT:
    case CARD_RESULT_CANCELED:
        if (mcardState.operation == MCARD_JOB_SAVE) {
            mcardState.status = MCARD_STATUS_SAVE_REFUSED;
        } else if (mcardState.operation == MCARD_JOB_LOAD) {
            mcardState.status = MCARD_STATUS_UNUSED_10;
        }
        break;
    case CARD_RESULT_NOFILE:
        if (mcardState.operation == MCARD_JOB_SAVE) {
            mcardState.status = MCARD_STATUS_SAVE_REFUSED;
        } else if (mcardState.operation == MCARD_JOB_LOAD) {
            mcardState.status = MCARD_STATUS_UNUSED_14;
        }
        break;
    case CARD_RESULT_NAMETOOLONG:
        OSPanic("mcard.c", DEMO_VALUE(0xE7, 0xEC), "CARD_RESULT_NAMETOOLONG           \n");
        break;
    case -0x81:
        mcardState.status = MCARD_STATUS_WRONG_SECTOR_SIZE;
        break;
    }
}

// Only mcard.c uses these. They are declared extern at the top and defined
// static here, after every user: -common on would make non-static ones
// common, and MWCC gives this reverse definition order only to objects
// defined after their users (statics defined at the top come out in
// first-use order). MWCC accepts the extern-then-static pair.
LATE_STATIC u8 mcardWorkArea[CARD_WORKAREA_SIZE] ATTRIBUTE_ALIGN(32);
LATE_STATIC CARDStat mcardStat;
LATE_STATIC u8 mcardComment[0x40];
LATE_STATIC char mcardFileName[CARD_FILENAME_MAX];
LATE_STATIC u64 mcardSerialNo[2];
