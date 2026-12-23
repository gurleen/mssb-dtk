#include "main/mcard/mcard_scene.h"
#include "main/challenge/unlocks.h"
#include "main/mcard/mcard_message_box.h"
#include "main/system/scene_task_list.h"
#include "main/mcard/mcard.h"
#include "main/sound/sound_setup.h"
#include "main/mcard/save.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"
#include "Dolphin/card.h"
#include "string.h"
#include "main/text/text.h"
#include "main/system/system_state.h"
#include "main/file/aram_stack.h"
#include "main/team_management/team_state.h"
#include "menus/options/options_screen.h"

/* Frames a result message stays up before the task goes on (setMemoryCardTimer). */
#define MCARD_WAIT_MESSAGE 50
/* Only unused_loadSaveTask waits this long after an error. */
#define MCARD_WAIT_UNUSED_ERROR 70
#define MCARD_WAIT_LOADING 180

/* Scene node used by the memory-card drawing script (currentDrawingItem). */
typedef struct SceneNode {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ struct SceneNode* prev;
    /* 0x08 */ struct SceneNode* next;
    /* 0x0C */ struct SceneNode* parent;
    /* 0x10 */ s16 state;      // a child's MCARD_RESULT; 0 while it runs
    /* 0x12 */ u16 priority;
    /* 0x14 */ u8 step;
    /* 0x15 */ u8 slot;
    /* 0x16 */ u8 port;
    /* 0x17 */ u8 chan;
    /* 0x18 */ u8 async;
    /* 0x19 */ u8 _19;
    /* 0x1A */ E(u8, MCARD_OPERATION) operation;
    /* 0x1B */ u8 blockMask;
    /* 0x1C */ E(u8, MCARD_RESULT) result;
    /* 0x1D */ u8 cardRemoved;
    /* 0x1E */ u8 cardInserted;
    /* 0x1F */ u8 _1F;
    /* 0x20 */ u8 challengeSlot;
    /* 0x21 */ E(u8, MCARD_DIALOG) dialogKind;
} SceneNode;

/* saveBackupBusy: what the save backup in ARAM is doing. The ARQ callback clears it to NONE. */
enum {
    SAVE_BACKUP_BUSY_NONE,
    SAVE_BACKUP_BUSY_BACKUP,  // copying the save image from MRAM to ARAM
    SAVE_BACKUP_BUSY_RESTORE, // copying it back from ARAM to MRAM
};

/* Steps of the tasks below. No code enters a step named UNUSED from outside it. */

/* Steps of unused_loadSaveTask. */
enum {
    LOAD_SAVE_START,
    LOAD_SAVE_CHECK_CARD,
    LOAD_SAVE_WAIT_CHECK,
    LOAD_SAVE_SHOW_NO_CARD,
    LOAD_SAVE_WAIT_NO_CARD,
    LOAD_SAVE_SHOW_LOADING,
    LOAD_SAVE_START_READ,
    LOAD_SAVE_WAIT_READ,
    LOAD_SAVE_WAIT_MESSAGE,
    LOAD_SAVE_CHECK_REINSERTED,
    LOAD_SAVE_UNUSED_10,
    LOAD_SAVE_UNUSED_11,
    LOAD_SAVE_DONE,
    LOAD_SAVE_STOP_PROBE,
    LOAD_SAVE_FINISH,
};

/* Steps of writeSaveTask. */
enum {
    WRITE_SAVE_START,
    WRITE_SAVE_CHECK_SPACE,
    WRITE_SAVE_WAIT_CHECK_SPACE,
    WRITE_SAVE_NO_SPACE_ANSWER,
    WRITE_SAVE_WAIT_RESET, // no case: the console menu request ends the game
    WRITE_SAVE_SHOW_SAVING,
    WRITE_SAVE_START_SAVE,
    WRITE_SAVE_WAIT_SAVE,
    WRITE_SAVE_SHOW_SAVED,
    WRITE_SAVE_WAIT_SAVED,
    WRITE_SAVE_FAILED,
    WRITE_SAVE_FAILED_ANSWER, // 11: answer after CREATE_FILE_FAILED; only the Japanese branch uses it
#if VERSION >= VERSION_JP // the demos handle an IO error like any other failure
    WRITE_SAVE_IO_ERROR,
    WRITE_SAVE_IO_ERROR_ANSWER, // 13: answer after CREATE_FILE_IO_ERROR; only the Japanese branch uses it
#endif
    WRITE_SAVE_SHOW_OTHER_CARD,
    WRITE_SAVE_WAIT_OTHER_CARD,
    WRITE_SAVE_FINISH,
};

/* Steps of mcardFormatScene. */
enum {
    FORMAT_SHOW_FORMATTING,
    FORMAT_START,
    FORMAT_WAIT,
    FORMAT_SHOW_FAILED,
    FORMAT_SHOW_IO_ERROR,
    FORMAT_ERROR_ANSWER,
    FORMAT_FINISH,
};

/* Steps of memoryCardTask. */
#if VERSION >= VERSION_JP
enum {
    CARD_TASK_START,
    CARD_TASK_SHOW_INTRO,
    CARD_TASK_INTRO_ANSWER,
    CARD_TASK_UNUSED_3,
    CARD_TASK_UNUSED_4,
    CARD_TASK_SHOW_FAILED,
    CARD_TASK_FAILED_ANSWER,
#if VERSION >= VERSION_US
    CARD_TASK_RETRY_ANSWER,
#endif
    CARD_TASK_CHECK_CARD,
    CARD_TASK_WAIT_CHECK_CARD,
    CARD_TASK_CHECK_SPACE,
    CARD_TASK_WAIT_CHECK_SPACE,
    CARD_TASK_SHOW_NO_CARD,
    CARD_TASK_NO_CARD_ANSWER,
    CARD_TASK_UNUSED_14,
    CARD_TASK_UNUSED_15,
    CARD_TASK_CREATE_SAVE,
    CARD_TASK_WAIT_CREATE_SAVE,
    CARD_TASK_SHOW_NO_SAVE_FILE,
    CARD_TASK_NO_SAVE_FILE_ANSWER,
#if VERSION <= VERSION_JP
    CARD_TASK_JP_UNUSED_19,
#endif
    CARD_TASK_BACK_UP_IMAGE,
    CARD_TASK_START_SAVE,
    CARD_TASK_WAIT_SAVE,
    CARD_TASK_RESTORE_IMAGE,
    CARD_TASK_WAIT_RESTORE_IMAGE,
    CARD_TASK_REPORT_SAVE,
    CARD_TASK_SAVE_FAILED_ANSWER,
    CARD_TASK_START_READ,
    CARD_TASK_WAIT_READ,
    CARD_TASK_READ_DONE,
    CARD_TASK_UNUSED_30,
    CARD_TASK_SHOW_SAVING,
    CARD_TASK_BACK_UP_BEFORE_UPDATE,
    CARD_TASK_START_UPDATE,
    CARD_TASK_WAIT_UPDATE,
    CARD_TASK_RESTORE_AFTER_UPDATE,
    CARD_TASK_REPORT_UPDATE,
    CARD_TASK_SHOW_ERROR,
    CARD_TASK_ERROR_ANSWER,
    CARD_TASK_SHOW_NO_SPACE,
    CARD_TASK_NO_SPACE_ANSWER,
    CARD_TASK_VALIDATE_SAVE,
    CARD_TASK_INVALID_SAVE_ANSWER,
#if VERSION <= VERSION_JP
    CARD_TASK_JP_UNUSED_43,
    CARD_TASK_JP_UNUSED_44,
#endif
    CARD_TASK_SHOW_DONE,
    CARD_TASK_WAIT_DONE,
    CARD_TASK_STOP_PROBE,
    CARD_TASK_FINISH,
};
#else // the demos ask before they create a file and keep no copy of the save image
enum {
    CARD_TASK_START,
    CARD_TASK_SHOW_INTRO,
    CARD_TASK_INTRO_ANSWER,
    CARD_TASK_UNUSED_3,
    CARD_TASK_UNUSED_4,
    CARD_TASK_SHOW_FAILED,
    CARD_TASK_FAILED_ANSWER,
    CARD_TASK_CHECK_CARD,
    CARD_TASK_WAIT_CHECK_CARD,
    CARD_TASK_CHECK_SPACE,
    CARD_TASK_WAIT_CHECK_SPACE,
    CARD_TASK_SHOW_NO_CARD,
    CARD_TASK_NO_CARD_ANSWER,
    CARD_TASK_ASK_CREATE,
    CARD_TASK_CREATE_ANSWER,
    CARD_TASK_CREATE_SAVE,
    CARD_TASK_WAIT_CREATE_SAVE,
    CARD_TASK_START_READ,
    CARD_TASK_WAIT_READ,
    CARD_TASK_READ_DONE,
    CARD_TASK_UNUSED_20,
    CARD_TASK_SHOW_SAVING,
    CARD_TASK_START_UPDATE,
    CARD_TASK_WAIT_UPDATE,
    CARD_TASK_SHOW_ERROR,
    CARD_TASK_ERROR_ANSWER,
    CARD_TASK_VALIDATE_SAVE,
    CARD_TASK_SHOW_DONE,
    CARD_TASK_WAIT_DONE,
    CARD_TASK_STOP_PROBE,
    CARD_TASK_FINISH,
};
#endif

/* Steps of unused_loadSaveSlotTask. */
enum {
    LOAD_SLOT_START,
    LOAD_SLOT_BEGIN,
    LOAD_SLOT_UNUSED_2,
    LOAD_SLOT_CHECK_CARD = 4,
    LOAD_SLOT_WAIT_CHECK,
    LOAD_SLOT_SHOW_NO_CARD,
    LOAD_SLOT_WAIT_NO_CARD,
    LOAD_SLOT_SHOW_LOADING,
    LOAD_SLOT_START_READ,
    LOAD_SLOT_WAIT_READ,
    LOAD_SLOT_UNUSED_11,
    LOAD_SLOT_SHOW_ERROR,
    LOAD_SLOT_ERROR_ANSWER,
    LOAD_SLOT_BAD_DATA_ANSWER,
    LOAD_SLOT_EMPTY_SLOT,
    LOAD_SLOT_WAIT_EMPTY_SLOT,
    LOAD_SLOT_DONE,
    LOAD_SLOT_STOP_PROBE,
    LOAD_SLOT_FINISH,
};

/* Steps of memoryCardCheckTask. */
enum {
    STARTUP_CHECK_START,
    STARTUP_CHECK_CHECK_CARD,
    STARTUP_CHECK_WAIT_CHECK_CARD,
    STARTUP_CHECK_ASK_WITHOUT_SAVE,
    STARTUP_CHECK_WITHOUT_SAVE_ANSWER,
    STARTUP_CHECK_SHOW_NO_CARD,
    STARTUP_CHECK_NO_CARD_ANSWER,
    STARTUP_CHECK_CHECK_SPACE,
    STARTUP_CHECK_WAIT_CHECK_SPACE,
    STARTUP_CHECK_NO_SPACE_ANSWER,
    STARTUP_CHECK_WAIT_RESET,
    STARTUP_CHECK_ASK_CREATE,
    STARTUP_CHECK_CREATE_ANSWER,
    STARTUP_CHECK_CREATE_SAVE,
    STARTUP_CHECK_WAIT_CREATE_SAVE,
#if VERSION >= VERSION_US
    STARTUP_CHECK_CREATE_FAILED_ANSWER,
#endif
    STARTUP_CHECK_SHOW_LOADING,
    STARTUP_CHECK_START_READ,
    STARTUP_CHECK_WAIT_READ,
    STARTUP_CHECK_UNUSED_19,
#if VERSION <= VERSION_JP
    STARTUP_CHECK_SHOW_READ_FAILED,
#endif
    STARTUP_CHECK_ASK_DELETE,
    STARTUP_CHECK_DELETE_ANSWER,
    STARTUP_CHECK_SHOW_DELETING,
    STARTUP_CHECK_WAIT_DELETING, // passes at once: a waiting message leaves the last answer (yes) in place
    STARTUP_CHECK_START_DELETE,
    STARTUP_CHECK_WAIT_DELETE,
#if VERSION >= VERSION_JP // the demos lack these
    STARTUP_CHECK_UNUSED_26,
    STARTUP_CHECK_UNUSED_27,
    STARTUP_CHECK_UNUSED_28,
    STARTUP_CHECK_UNUSED_29,
    STARTUP_CHECK_UNUSED_30,
    STARTUP_CHECK_UNUSED_31,
#endif
    STARTUP_CHECK_READ_FAILED_ANSWER,
    STARTUP_CHECK_STOP_PROBE,
    STARTUP_CHECK_FINISH,
};

/* Steps of checkCardTask. */
enum {
    CHECK_CARD_SHOW_CHECKING,
    CHECK_CARD_WAIT_CHECKING,
    CHECK_CARD_CHECK_REMOVED,
    CHECK_CARD_CARD_REMOVED,
    CHECK_CARD_REPORT_REMOVED,
    CHECK_CARD_CHECK_FILE,
    CHECK_CARD_WAIT_CHECK_FILE,
    CHECK_CARD_SHOW_ERROR,
    CHECK_CARD_ERROR_ANSWER,
    CHECK_CARD_ASK_FORMAT_ENCODING,
    CHECK_CARD_ASK_FORMAT_BROKEN,
    CHECK_CARD_FORMAT_ANSWER,
    CHECK_CARD_START_FORMAT,
    CHECK_CARD_WAIT_FORMAT,
    CHECK_CARD_FINISH,
};

/* Steps of readSaveTask. */
enum {
    READ_SAVE_START_LOAD,
    READ_SAVE_WAIT_LOAD,
    READ_SAVE_FINISH,
};


extern u64 cardSerials[4];
#if VERSION >= VERSION_JP // the demos keep no copy of the save image in ARAM
extern ARQRequest saveBackupRequest;
#endif
u16 unused_cardTaskMessageIds[4] = {'$', '$', '$', 0};
#if VERSION >= VERSION_JP // the demos keep no copy of the save image in ARAM
u32 saveBackupAram;
s32 saveBackupBusy;
#endif
const char saveFileName[] = "MarioBaseball";

#if VERSION <= VERSION_JP
static const char sCardTitle[] = {
#include "card/sCardTitle.inc"
};

static const char sCardComment[] = {
#include "card/sCardComment.inc"
};
#endif

#if VERSION >= VERSION_US
static u8 lbl_800F7B00[0x40] = {
#include "card/lbl_800F7B00.inc"
};
#endif

static u8 sCardIcon[SAVE_ICON_BYTES] = {
#include "card/sCardIcon.inc"
};

static u8 sCardBanner[SAVE_BANNER_BYTES] = {
#include "card/sCardBanner.inc"
};

#if VERSION >= VERSION_US
static char sCardComment[EU_VALUE(0x60, 0x40)] = {
#include "card/sCardComment.inc"
};

static char sCardTitle[EU_VALUE(0x60, 0x40)] = {
#include "card/sCardTitle.inc"
};
#endif

void unused_loadSaveSlotTask(void);
void memoryCardCheckTask(void);
void checkCardTask(void);
void readSaveTask(void);

#if VERSION >= VERSION_JP // the demos keep no copy of the save image in ARAM
void clearSaveBackupBusy(u32 task) {
    saveBackupBusy = SAVE_BACKUP_BUSY_NONE;
}
#endif

u8 getSavedOptionValue(s32 which) {
    u8 value = 0;

    switch (which) {
    case OPTIONS_ITEM_MUSIC:
        value = g_SaveImage.options.enableMusic;
        break;
    case OPTIONS_ITEM_SOUND_MODE:
        value = g_SaveImage.options.soundMode;
        break;
    case OPTIONS_ITEM_RUMBLE:
        value = g_SaveImage.options.rumble;
        break;
    }
    return value;
}

static inline s32 cardResultCode(s32 result) {
    switch (result) {
    case CARD_RESULT_READY:
        return MCARD_STATUS_READY;
    case CARD_RESULT_BUSY:
        return MCARD_STATUS_BUSY;
    case CARD_RESULT_NOCARD:
        return MCARD_STATUS_NO_CARD;
    case CARD_RESULT_WRONGDEVICE:
        return MCARD_STATUS_WRONG_DEVICE;
    default:
        return -1;
    }
}

static inline s32 saveBlockMask(u32 flags, s32 block) {
    s32 mask = 0;

    if ((flags & SAVE_BLOCK_ALL) == SAVE_BLOCK_ALL) {
        mask = SAVE_BLOCK_MASK_ALL;
    } else if (flags & SAVE_BLOCK_CHALLENGE) {
        if (block == SAVE_SLOT_ALL) {
            // With every slot asked for, this sets only the options bit and slot 0's.
            mask |= 3;
        } else {
            mask = 1 << (block + 1); // bit n is Challenge slot n - 1
        }
    }
    return mask;
}

static inline void rememberCardSerial(u8 chan) {
    McardChannel* card = &mcardState.chan[chan];
    u64* slot = &cardSerials[chan];

    *slot = card->serialNo;
}

static inline void clearCardSerial(u8 chan) {
    u64* slot = &cardSerials[chan];

    *slot = 0;
}

static inline void startCardCheck(u8 slot, u8 port, u8 chan, u8 operation, u8 blockMask, u8 dialogKind) {
    SceneNode* child;

    child = (SceneNode*)insertSceneTask(checkCardTask, 0x8000);
    child->step = 0;
    child->slot = slot;
    child->port = port;
    child->chan = chan;
    child->async = 1;
    child->operation = operation;
    child->blockMask = blockMask;
    child->cardRemoved = 0;
    child->dialogKind = dialogKind;
    ((SceneNode*)currentDrawingItem)->state = 0;
}

#if VERSION >= VERSION_JP // the demos lack this one
void unused_loadSaveTask(void) {
    SceneNode* task = (SceneNode*)currentDrawingItem;
    SceneNode* child;
    SceneNode* parent;

    switch (cardResultCode(mcardState.chan[task->chan].probeResult)) {
    case MCARD_STATUS_WRONG_DEVICE:
    case MCARD_STATUS_READY:
        task->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        task->cardRemoved = 1;
        break;
    }
    switch (task->step) {
    case LOAD_SAVE_START:
        mcardStartProbe();
        task->step = LOAD_SAVE_CHECK_CARD;
        return;
    case LOAD_SAVE_CHECK_CARD:
        task->cardRemoved = 0;
        startCardCheck(task->slot, task->port, task->chan, task->operation, task->blockMask, task->dialogKind);
        task->step++;
        return;
    case LOAD_SAVE_WAIT_CHECK:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->cardRemoved = 0;
            switch (((SceneNode*)currentDrawingItem)->state) {
            case MCARD_RESULT_OK:
                rememberCardSerial(task->chan);
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SAVE_DATA, 0, 0);
                task->step = LOAD_SAVE_WAIT_MESSAGE;
                return;
            case MCARD_RESULT_SAVE_FOUND:
                rememberCardSerial(task->chan);
                task->step = LOAD_SAVE_SHOW_LOADING;
                return;
            case MCARD_RESULT_NOT_FIXED:
                task->step = LOAD_SAVE_STOP_PROBE;
                task->result = MCARD_RESULT_GAVE_UP;
                clearCardSerial(task->chan);
                return;
            case MCARD_RESULT_RETRY:
                task->step = LOAD_SAVE_STOP_PROBE;
                task->result = MCARD_RESULT_GAVE_UP;
                rememberCardSerial(task->chan);
                return;
            case MCARD_RESULT_CARD_REMOVED:
                clearCardSerial(task->chan);
                task->step = LOAD_SAVE_SHOW_NO_CARD;
                return;
            }
        }
        break;
    case LOAD_SAVE_SHOW_NO_CARD:
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
        setMemoryCardTimer(MCARD_WAIT_UNUSED_ERROR);
        task->cardRemoved = 0;
        task->cardInserted = 0;
        clearCardSerial(task->chan);
        task->step++;
        return;
    case LOAD_SAVE_WAIT_NO_CARD:
        if (task->cardInserted) {
            if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = LOAD_SAVE_STOP_PROBE;
                task->result = MCARD_RESULT_FAILED;
                return;
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = LOAD_SAVE_STOP_PROBE;
            task->result = MCARD_RESULT_FAILED;
            return;
        }
        break;
    case LOAD_SAVE_SHOW_LOADING:
        if (task->cardRemoved) {
            task->step = LOAD_SAVE_SHOW_NO_CARD;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_STARTUP_LOADING, 0, 0);
        setMemoryCardTimer(MCARD_WAIT_LOADING);
        task->step++;
        return;
    case LOAD_SAVE_START_READ:
        if ((u16)tickMemoryCardTimer() == 0) {
            child = (SceneNode*)insertSceneTask(readSaveTask, 0x8000);
            child->step = 0;
            child->slot = task->slot;
            child->port = task->port;
            child->chan = task->chan;
            child->async = task->async;
            child->operation = task->operation;
            child->cardRemoved = 0;
            child->challengeSlot = task->challengeSlot;
            child->blockMask = task->blockMask;
            ((SceneNode*)currentDrawingItem)->state = 0;
            task->step++;
            return;
        }
        break;
    case LOAD_SAVE_WAIT_READ:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_RESULT_OK:
            applyLoadedSaveData(task->blockMask, task->challengeSlot);
            task->result = MCARD_RESULT_OK;
            task->step = LOAD_SAVE_DONE;
            return;
        case MCARD_RESULT_CARD_REMOVED:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOAD_FAILED, 0, 0);
            setMemoryCardTimer(MCARD_WAIT_UNUSED_ERROR);
            task->cardRemoved = 1;
            task->step = LOAD_SAVE_WAIT_MESSAGE;
            clearCardSerial(task->chan);
            return;
        case MCARD_RESULT_FAILED:
        case MCARD_RESULT_OTHER_CARD:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOAD_FAILED, 0, 0);
            setMemoryCardTimer(MCARD_WAIT_UNUSED_ERROR);
            task->step = LOAD_SAVE_WAIT_MESSAGE;
            clearCardSerial(task->chan);
            return;
        case MCARD_RESULT_BAD_DATA:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_BAD_DATA, 0, 0);
            setMemoryCardTimer(MCARD_WAIT_UNUSED_ERROR);
            task->step = LOAD_SAVE_WAIT_MESSAGE;
            return;
        }
        break;
    case LOAD_SAVE_WAIT_MESSAGE:
        if ((u16)tickMemoryCardTimer() == 0) {
            task->cardInserted = 0;
            task->step++;
            return;
        }
        break;
    case LOAD_SAVE_CHECK_REINSERTED:
        if (task->cardRemoved) {
            if (task->cardInserted) {
                if (((SceneNode*)currentDrawingItem)->state != 0) {
                    task->step = LOAD_SAVE_CHECK_CARD;
                    clearCardSerial(task->chan);
                    return;
                }
            } else if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = LOAD_SAVE_STOP_PROBE;
                task->result = MCARD_RESULT_GAVE_UP;
                return;
            }
        } else {
            task->step = LOAD_SAVE_STOP_PROBE;
            task->result = MCARD_RESULT_GAVE_UP;
            return;
        }
        break;
    case LOAD_SAVE_UNUSED_10:
        task->cardInserted = 0;
        task->step = LOAD_SAVE_UNUSED_11;
    case LOAD_SAVE_UNUSED_11:
        if (task->cardRemoved) {
            if (task->cardInserted) {
                if (((SceneNode*)currentDrawingItem)->state != 0) {
                    task->step = LOAD_SAVE_STOP_PROBE;
                    return;
                }
            } else if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = LOAD_SAVE_STOP_PROBE;
                return;
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = LOAD_SAVE_STOP_PROBE;
            return;
        }
        break;
    case LOAD_SAVE_DONE:
        task->step = LOAD_SAVE_STOP_PROBE;
        return;
    case LOAD_SAVE_STOP_PROBE:
        mcardStopProbe();
        task->step++;
        return;
    case LOAD_SAVE_FINISH:
        parent = ((SceneNode*)currentDrawingItem)->parent;
        parent->state = task->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}
#endif

void writeSaveTask(void) {
    SceneNode* task = (SceneNode*)currentDrawingItem;
#if VERSION >= VERSION_JP // the demos pass the values one by one
    McardRequest req;
#endif
    OSCalendarTime time;
    u64* serial;
    SceneNode* parent;

    switch (cardResultCode(mcardState.chan[task->chan].probeResult)) {
#if VERSION >= VERSION_US
    case MCARD_STATUS_WRONG_DEVICE:
#endif
    case MCARD_STATUS_READY:
        task->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        task->cardRemoved = 1;
        break;
    }
    switch (task->step) {
    case WRITE_SAVE_START:
        task->cardInserted = 0;
        task->cardRemoved = 0;
        task->step = WRITE_SAVE_CHECK_SPACE;
    case WRITE_SAVE_CHECK_SPACE:
        mcardCheckSpace(task->chan, task->async, (s16)saveFileBlocks, saveFileName, cardSerials[task->chan]);
        task->step++;
        return;
    case WRITE_SAVE_WAIT_CHECK_SPACE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            if (task->cardRemoved) {
                task->step = WRITE_SAVE_FAILED;
                return;
            }
            switch (mcardState.status) {
            // BUG: these two messages are swapped. memoryCardCheckTask shows them the other way round.
            case MCARD_STATUS_NO_FREE_FILES:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SPACE_QUIT, 0, 0);
                task->step++;
                return;
            case MCARD_STATUS_NO_SPACE:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_FREE_FILES_QUIT, 0, 0);
                task->step++;
                return;
            case MCARD_STATUS_OTHER_CARD:
                task->step = WRITE_SAVE_SHOW_OTHER_CARD;
                return;
            case MCARD_STATUS_READY:
                task->step = WRITE_SAVE_SHOW_SAVING;
                return;
#if VERSION >= VERSION_JP // the demos handle an IO error like any other failure
            case MCARD_STATUS_IO_ERROR:
            case MCARD_STATUS_FORMAT_IO_ERROR:
                task->step = WRITE_SAVE_IO_ERROR;
                return;
#endif
            default:
                task->step = WRITE_SAVE_FAILED;
                return;
            }
        }
        break;
    case WRITE_SAVE_NO_SPACE_ANSWER:
        if (task->cardRemoved) {
            if (cardCheck.result) {
                task->step = WRITE_SAVE_FINISH;
                task->result = MCARD_RESULT_CARD_REMOVED;
                return;
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_YES:
                g_System.consoleMenuRequested = 1;
                task->step = WRITE_SAVE_WAIT_RESET;
                return;
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                task->step = WRITE_SAVE_FINISH;
                task->result = MCARD_RESULT_FAILED;
                return;
            }
        }
        break;
    case WRITE_SAVE_SHOW_SAVING:
        if (task->cardRemoved) {
            task->step = WRITE_SAVE_FAILED;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CREATING_FILE, 0, 0);
        setMemoryCardTimer(MCARD_WAIT_MESSAGE);
        task->step++;
        return;
    case WRITE_SAVE_START_SAVE:
        if ((u16)tickMemoryCardTimer() == 0) {
            OSTicksToCalendarTime(OSGetTime(), &time);
            mcardBuildHeader(saveFileName, sCardBanner, saveBannerSize, sCardIcon, saveIconSize, CARD_STAT_SPEED_SLOW, CARD_STAT_ANIM_LOOP,
                               EU_US_JP(&sCardTitle[64], &sCardTitle[32], sCardTitle), EU_US_JP(&sCardComment[64], &sCardComment[32], sCardComment), saveFileBlocks);
#if VERSION >= VERSION_JP // the demos pass the values one by one
            req.fileName = NULL;
            req.buffer = &g_SaveImage;
            req.size = sizeof(g_SaveImage);
            req.chan = task->chan;
            req.async = task->async;
            req.attr = CARD_ATTR_PUBLIC;
            req.callback = stampSaveDataCrc;
            req.callbackArg = saveBlockMask(task->blockMask, task->challengeSlot);
            req.flags = 1;
            serial = &cardSerials[task->chan];
            mcardSave(&req, *serial);
#else
            serial = &cardSerials[task->chan];
            mcardSave(task->chan, task->async, &g_SaveImage, sizeof(g_SaveImage), CARD_ATTR_PUBLIC, *serial);
#endif
            task->step++;
            return;
        }
        break;
    case WRITE_SAVE_WAIT_SAVE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            switch (mcardState.status) {
            case MCARD_STATUS_READY:
                if (task->operation == MCARD_OPERATION_STARTUP) {
                    task->step = WRITE_SAVE_FINISH;
                    task->result = MCARD_RESULT_OK;
                    return;
                }
                task->step = WRITE_SAVE_SHOW_SAVED;
                return;
            case MCARD_STATUS_OTHER_CARD:
                task->step = WRITE_SAVE_SHOW_OTHER_CARD;
                return;
#if VERSION >= VERSION_JP // the demos handle an IO error like any other failure
            case MCARD_STATUS_IO_ERROR:
            case MCARD_STATUS_FORMAT_IO_ERROR:
                task->step = WRITE_SAVE_IO_ERROR;
                return;
#endif
            case MCARD_STATUS_NO_CARD:
            default:
                task->step = WRITE_SAVE_FAILED;
                return;
            }
        }
        break;
    case WRITE_SAVE_SHOW_SAVED:
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVED, 0, 0);
        task->step++;
        return;
    case WRITE_SAVE_WAIT_SAVED:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_OK;
            return;
        }
        break;
#if VERSION >= VERSION_US
    case WRITE_SAVE_FAILED:
        task->step = WRITE_SAVE_FINISH;
        task->result = MCARD_RESULT_FAILED;
        return;
    case WRITE_SAVE_IO_ERROR:
        task->step = WRITE_SAVE_FINISH;
        task->result = MCARD_RESULT_IO_ERROR;
        return;
#else
    case WRITE_SAVE_FAILED:
#if VERSION >= VERSION_JP // the demos always show the message
        if (task->operation) {
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_FAILED;
            return;
        }
#endif
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CREATE_FILE_FAILED, 0, 0);
        task->cardInserted = 0;
        task->step++;
        return;
    case WRITE_SAVE_FAILED_ANSWER:
#if VERSION >= VERSION_JP
        if (task->cardRemoved) {
            if (task->cardInserted) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    task->step = WRITE_SAVE_FINISH;
                    task->result = MCARD_RESULT_FAILED;
                    return;
                }
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    task->step = WRITE_SAVE_FINISH;
                    task->result = MCARD_RESULT_FAILED;
                    return;
                }
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                task->step = WRITE_SAVE_FINISH;
                task->result = MCARD_RESULT_FAILED;
                return;
            }
        }
#else // the demos also wait for the message to close, and need no answer while the card is in
        if (task->cardRemoved) {
            if (task->cardInserted) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    if (((SceneNode*)currentDrawingItem)->state != 0) {
                        task->step = WRITE_SAVE_FINISH;
                        task->result = MCARD_RESULT_FAILED;
                        return;
                    }
                    break;
                }
            } else if (((SceneNode*)currentDrawingItem)->state != 0) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    task->step = WRITE_SAVE_FINISH;
                    task->result = MCARD_RESULT_FAILED;
                    return;
                }
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_FAILED;
            return;
        }
#endif
        break;
#if VERSION >= VERSION_JP // the demos handle an IO error like any other failure
    case WRITE_SAVE_IO_ERROR:
        if (task->operation) {
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_IO_ERROR;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CREATE_FILE_IO_ERROR, 0, 0);
        task->cardInserted = 0;
        task->step++;
        return;
    case WRITE_SAVE_IO_ERROR_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_FAILED;
            return;
        }
        break;
#endif
#endif
    case WRITE_SAVE_SHOW_OTHER_CARD:
        if (task->cardRemoved) {
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_CARD_REMOVED;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_OTHER_CARD, 0, 0);
        task->step++;
        return;
    case WRITE_SAVE_WAIT_OTHER_CARD:
        if (task->cardRemoved) {
            if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = WRITE_SAVE_FINISH;
                task->result = MCARD_RESULT_CARD_REMOVED;
                return;
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = WRITE_SAVE_FINISH;
            task->result = MCARD_RESULT_OTHER_CARD;
            return;
        }
        break;
    case WRITE_SAVE_FINISH:
        parent = ((SceneNode*)currentDrawingItem)->parent;
        parent->state = task->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}

void mcardFormatScene(void) {
    SceneNode* node = (SceneNode*)currentDrawingItem;
    s32 probe;
    s32 status;

    probe = mcardState.chan[node->chan].probeResult;
    switch (probe) {
    case CARD_RESULT_READY:
        status = MCARD_STATUS_READY;
        break;
    case CARD_RESULT_BUSY:
        status = MCARD_STATUS_BUSY;
        break;
    case CARD_RESULT_NOCARD:
        status = MCARD_STATUS_NO_CARD;
        break;
    case CARD_RESULT_WRONGDEVICE:
        status = MCARD_STATUS_WRONG_DEVICE;
        break;
    default:
        status = -1;
        break;
    }
    switch (status) {
#if VERSION >= VERSION_US
    case MCARD_STATUS_WRONG_DEVICE:
#endif
    case MCARD_STATUS_READY:
        node->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        node->cardRemoved = 1;
        break;
    }

    switch (node->step) {
    case FORMAT_SHOW_FORMATTING:
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_FORMATTING, 0, 0);
        node->cardRemoved = 0;
        setMemoryCardTimer(MCARD_WAIT_MESSAGE);
        node->step++;
        break;
    case FORMAT_START:
        if ((u16)tickMemoryCardTimer() != 0) {
            break;
        }
        if (node->cardRemoved) {
            node->cardInserted = 0;
            node->result = MCARD_RESULT_CARD_REMOVED;
            node->step = FORMAT_SHOW_FAILED;
        } else {
            mcardFormat(node->chan, node->async, cardSerials[node->chan]);
            node->step = FORMAT_WAIT;
        }
        break;
    case FORMAT_WAIT:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            if (mcardState.status == MCARD_STATUS_READY) {
                ((SceneNode*)currentDrawingItem)->parent->state = MCARD_RESULT_OK;
                text_freeAllBlocks();
                removeCurrentDrawingItem();
            } else {
                node->step = FORMAT_SHOW_FAILED;
                if (node->cardRemoved) {
                    node->result = MCARD_RESULT_CARD_REMOVED;
                } else {
                    switch (mcardState.status) {
                    case MCARD_STATUS_FORMAT_IO_ERROR:
                        node->result = MCARD_RESULT_IO_ERROR;
                        node->step = FORMAT_SHOW_IO_ERROR;
                        break;
                    case MCARD_STATUS_OTHER_CARD:
                        node->result = MCARD_RESULT_OTHER_CARD;
                        break;
                    case MCARD_STATUS_NO_CARD:
                        node->result = MCARD_RESULT_CARD_REMOVED;
                        break;
                    default:
                        node->result = MCARD_RESULT_FAILED;
                        break;
                    }
                }
            }
            node->cardInserted = 0;
        }
        break;
    case FORMAT_SHOW_FAILED:
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_FORMAT_FAILED, 0, 0);
        node->step = FORMAT_ERROR_ANSWER;
        break;
    case FORMAT_SHOW_IO_ERROR:
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_FORMAT_IO_ERROR, 0, 0);
        node->step = FORMAT_ERROR_ANSWER;
        break;
#if VERSION >= VERSION_US
    case FORMAT_ERROR_ANSWER:
        if (node->cardRemoved) {
            if (node->cardInserted) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    node->result = MCARD_RESULT_RETRY;
                    node->step = FORMAT_FINISH;
                    break;
                case MCARD_ANSWER_UNUSED_3:
                case MCARD_ANSWER_NO:
                    node->result = MCARD_RESULT_FAILED;
                    node->step = FORMAT_FINISH;
                    break;
                }
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    node->result = MCARD_RESULT_RETRY;
                    node->step = FORMAT_FINISH;
                    break;
                case MCARD_ANSWER_UNUSED_3:
                case MCARD_ANSWER_NO:
                    node->result = MCARD_RESULT_FAILED;
                    node->step = FORMAT_FINISH;
                    break;
                }
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
#if VERSION < VERSION_EU
                node->result = MCARD_RESULT_RETRY;
                node->step = FORMAT_FINISH;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
#endif
                node->result = MCARD_RESULT_FAILED;
                node->step = FORMAT_FINISH;
                break;
            }
        }
        break;
#else
    case FORMAT_ERROR_ANSWER:
        if (node->cardRemoved) {
            if (node->cardInserted) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    node->result = MCARD_RESULT_CARD_REMOVED;
                    node->step = FORMAT_FINISH;
                    break;
                }
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    node->result = MCARD_RESULT_FAILED;
                    node->step = FORMAT_FINISH;
                    break;
                }
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->result = MCARD_RESULT_FAILED;
                node->step = FORMAT_FINISH;
                break;
            }
        }
        break;
#endif
    case FORMAT_FINISH:
        ((SceneNode*)currentDrawingItem)->parent->state = node->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}

void startMemoryCardTask(u8 slot, u8 port, u8 chan, u8 async, u8 unk19, u8 operation, u8 blockMask, u8 challengeSlot,
                         u8 dialogKind) {
    SceneNode* item = (SceneNode*)insertSceneTask(memoryCardTask, 0x8000);

    item->step = 0;
    item->slot = slot;
    item->port = port;
    item->chan = chan;
    item->async = async;
    item->_19 = unk19;
    item->operation = operation;
    item->blockMask = blockMask;
    item->cardRemoved = 0;
    item->challengeSlot = challengeSlot;
    item->dialogKind = dialogKind;
    cardSerials[chan] = 0;
    item->_1F = 2;
    ((SceneNode*)currentDrawingItem)->state = 0;
}

static inline void startCardSave(u8 slot, u8 port, u8 chan, u8 operation, u8 blockMask) {
    SceneNode* child;

    child = (SceneNode*)insertSceneTask(writeSaveTask, 0x8000);
    child->step = 0;
    child->slot = slot;
    child->port = port;
    child->chan = chan;
    child->async = 1;
    child->operation = operation;
    child->blockMask = blockMask;
    child->cardRemoved = 0;
    ((SceneNode*)currentDrawingItem)->state = 0;
}

static inline void fillSaveHeader(SaveImage* save) {
    save->options.soundMode = audioFileDescriptors.soundModeSetting;
    save->options.enableMusic = audioFileDescriptors.enableMusic;
    save->options.rumble = g_System.rumbleOn;
    memcpy(save->options.superstarUnlocked, superstarUnlocked, sizeof(save->options.superstarUnlocked));
    memcpy(save->options.minigameRecords, g_MinigameRecords, sizeof(save->options.minigameRecords));
    save->options.minigameUnlockLevel = g_d_GameSettings.minigameUnlockLevel;
    memcpy(save->options.minigameUnlockedDifficulty, g_d_GameSettings.minigameUnlockedDifficulty, sizeof(save->options.minigameUnlockedDifficulty));
    memcpy(save->options.characterUnlocked, g_d_GameSettings.characterUnlocked, sizeof(save->options.characterUnlocked));
    save->options.loadingTipsShown = g_d_GameSettings.loadingTipsShown;
}

#if VERSION >= VERSION_JP
static inline void resetSaveImage(SaveImage* save) {
    s32 i;

    memset(&g_SaveImage, 0, sizeof(SaveImage) - sizeof(g_SaveImage.padding));
    memset(g_SaveImage.padding, 0xEE, sizeof(g_SaveImage.padding));
    fillSaveHeader(save);
    g_SaveImage.header.size = sizeof(SaveBlockHeader) + sizeof(SaveOptions);
    i = SAVE_CHALLENGE_SLOTS - 1;
    do {
        g_SaveImage.challenge[i].header.size = sizeof(SaveChallengeSlot);
    } while (i-- != 0);
}

static inline void initializeSaveFile(void) {
    SaveImage* const save = &g_SaveImage;

    resetSaveImage(save);
}

static inline void copySaveBlocks(u8 mask, u8 slot, SaveImage* save, u8* challengeSlotUsed) {
    SaveChallengeSlot* block = g_SaveImage.challenge;
    s32 i;

    fillSaveHeader(save);
    memcpy(g_SaveImage.options.wasMvp, g_SaveMirror.wasMvp, sizeof(g_SaveMirror.wasMvp));
    memcpy(g_SaveImage.options.practiceLevelCompleted, g_SaveMirror.practiceLevelCompleted, sizeof(g_SaveMirror.practiceLevelCompleted));
    g_SaveImage.header.size = sizeof(SaveBlockHeader) + sizeof(SaveOptions);
    for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
        if ((mask & SAVE_BLOCK_CHALLENGE) && i == slot) {
            memcpy(&g_SaveMirror.challenge[i], &g_Challenge, sizeof(g_Challenge));
            g_SaveMirror.challengeSlotUsed[slot] = 1;
            challengeSlotUsed[slot] = 1;
        }
        memcpy(&block[i].state, &g_SaveMirror.challenge[i], sizeof(block[i].state));
        block[i].header.size = sizeof(SaveChallengeSlot);
    }
#if VERSION <= VERSION_JP
    if (slot == SAVE_SLOT_ALL)
#endif
    {
        memcpy(challengeSlotUsed, g_SaveMirror.challengeSlotUsed, sizeof(g_SaveMirror.challengeSlotUsed));
    }
}

static inline void storeSaveSlots(u8 mask, u8 slot) {
    SaveImage* const save = &g_SaveImage;
    u8* challengeSlotUsed = g_SaveImage.options.challengeSlotUsed;

    copySaveBlocks(mask, slot, save, challengeSlotUsed);
}

static inline void createSave(SceneNode* task) {
    SaveImage* const save = &g_SaveImage;
    u8 slot;
    u8 mask;
    u8* challengeSlotUsed;

    initializeSaveFile();
#if VERSION >= VERSION_US
    g_System.resetAllowed = 0;
#endif
    slot = task->challengeSlot;
    mask = task->blockMask;
    challengeSlotUsed = g_SaveImage.options.challengeSlotUsed;
    copySaveBlocks(mask, slot, save, challengeSlotUsed);
}

static inline void clearSaveBlock(u8 slot) {
    memset(&g_SaveMirror.challenge[slot], 0, sizeof(g_SaveMirror.challenge[slot]));
    memcpy(&g_SaveImage.challenge[slot].state, &g_SaveMirror.challenge[slot],
           sizeof(g_SaveImage.challenge[slot].state));
    g_SaveMirror.challengeSlotUsed[slot] = 0;
    g_SaveImage.options.challengeSlotUsed[slot] = 0;
    g_SaveImage.challenge[slot].header.size = sizeof(SaveChallengeSlot);
    g_SaveImage.header.size = sizeof(SaveBlockHeader) + sizeof(SaveOptions);
}

#if VERSION >= VERSION_US
static inline void askCardRetry(SceneNode* task) {
    switch (cardCheck.result) {
    case MCARD_ANSWER_A_BUTTON:
    case MCARD_ANSWER_YES:
        task->step = CARD_TASK_CHECK_CARD;
        return;
    case MCARD_ANSWER_UNUSED_3:
    case MCARD_ANSWER_NO:
        task->step = CARD_TASK_STOP_PROBE;
        if (cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
            task->result = MCARD_RESULT_OK;
            return;
        }
        if (task->operation == MCARD_OPERATION_SAVE_OPTIONS || cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
            task->result = MCARD_RESULT_DECLINED;
            return;
        }
        task->result = MCARD_RESULT_GAVE_UP;
        return;
    }
}

static inline void retryOrQuit(SceneNode* task) {
    if (task->cardRemoved) {
        if (task->cardInserted) {
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_INTRO;
            return;
        }
        askCardRetry(task);
    } else {
        askCardRetry(task);
    }
}
#endif

void memoryCardTask(void) {
    SceneNode* task = (SceneNode*)currentDrawingItem;
    McardRequest req;
    OSCalendarTime time;
    SceneNode* child;
    SceneNode* parent;
    u64* slot;
    s32 msg;
#if VERSION <= VERSION_JP
    SaveImage* save;
#endif

    switch (cardResultCode(mcardState.chan[task->chan].probeResult)) {
#if VERSION >= VERSION_US
    case MCARD_STATUS_WRONG_DEVICE:
#endif
    case MCARD_STATUS_READY:
        task->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        task->cardRemoved = 1;
        break;
    }
    switch (task->step) {
    case CARD_TASK_START:
        if (cardCheck.cardDeclined) {
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_DECLINED;
            return;
        }
        mcardStartProbe();
#if VERSION >= VERSION_US
        g_System.resetAllowed = 1;
#endif
        task->step = CARD_TASK_SHOW_INTRO;
        return;
    case CARD_TASK_SHOW_INTRO:
        if (task->operation == MCARD_OPERATION_SAVE_CHALLENGE) {
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE || cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_ASK_SAVE, 0, 0);
            }
            task->step++;
            return;
        }
        task->step = CARD_TASK_CHECK_CARD;
        clearCardSerial(task->chan);
        return;
    case CARD_TASK_INTRO_ANSWER:
        if (task->operation == MCARD_OPERATION_SAVE_CHALLENGE) {
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE || cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_YES:
                    task->step = CARD_TASK_CHECK_CARD;
                    clearCardSerial(task->chan);
                    return;
#if VERSION >= VERSION_US
                case MCARD_ANSWER_UNUSED_3:
                case MCARD_ANSWER_NO:
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
#else
                case MCARD_ANSWER_UNUSED_3:
                    if (task->_19 & 1) {
                        task->step = CARD_TASK_UNUSED_3;
                        return;
                    }
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
                case MCARD_ANSWER_NO:
                    if (task->_19 & 2) {
                        task->step = CARD_TASK_UNUSED_3;
                        return;
                    }
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
#endif
                }
            } else {
                task->step = CARD_TASK_CHECK_CARD;
                clearCardSerial(task->chan);
                return;
            }
        }
        break;
    case CARD_TASK_UNUSED_3:
        mcardShowMessage(&cardCheck, task->slot, (u8)unused_cardTaskMessageIds[task->_1F + 3], 1, 0);
        task->step++;
        return;
    case CARD_TASK_UNUSED_4:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_DECLINED;
            return;
        case MCARD_ANSWER_UNUSED_3:
#if VERSION <= VERSION_JP
            task->step = CARD_TASK_SHOW_INTRO;
            return;
#endif
        case MCARD_ANSWER_NO:
            task->step = CARD_TASK_SHOW_INTRO;
            return;
        }
        break;
    case CARD_TASK_SHOW_FAILED:
        msg = MCARD_MESSAGE_CHECKING_CARD;
#if VERSION >= VERSION_US
        g_System.resetAllowed = 1;
#endif
        if (task->operation == MCARD_OPERATION_SAVE_OPTIONS && task->dialogKind != MCARD_DIALOG_OPTIONS) {
            msg = MCARD_MESSAGE_ASK_KEEP_OPTIONS_UNSAVED;
        } else if (cardCheck.menuContext != MCARD_CONTEXT_SAVE) {
            switch (task->dialogKind) {
            case MCARD_DIALOG_SAVE:
                msg = MCARD_MESSAGE_ASK_SKIP_SAVE;
                break;
            case MCARD_DIALOG_UNUSED_1:
                msg = MCARD_MESSAGE_LOAD_FAILED;
                break;
            case MCARD_DIALOG_COPY:
                msg = MCARD_MESSAGE_COPY_FAILED;
                break;
            case MCARD_DIALOG_DELETE:
                msg = MCARD_MESSAGE_DELETE_FAILED;
                break;
            case MCARD_DIALOG_OPTIONS:
                msg = US_JP(MCARD_MESSAGE_ASK_KEEP_OPTIONS_UNSAVED, MCARD_MESSAGE_ASK_CONTINUE_UNSAVED);
                break;
            }
        }
        mcardShowMessage(&cardCheck, task->slot, msg, 1, 0);
#if VERSION >= VERSION_US
        if (task->dialogKind == MCARD_DIALOG_COPY || task->dialogKind == MCARD_DIALOG_DELETE) {
            task->step = CARD_TASK_RETRY_ANSWER;
            return;
        }
#endif
        task->step++;
        return;
    case CARD_TASK_FAILED_ANSWER:
        if (cardCheck.menuContext == MCARD_CONTEXT_SAVE) {
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_OK;
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_STOP_PROBE;
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                task->result = MCARD_RESULT_OK;
                return;
            }
            task->result = MCARD_RESULT_DECLINED;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
#if VERSION <= VERSION_JP
            if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                task->step = CARD_TASK_STOP_PROBE;
                task->result = MCARD_RESULT_RETRY;
                return;
            }
            task->step = CARD_TASK_SHOW_INTRO;
#else
            if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                task->step = CARD_TASK_STOP_PROBE;
            } else {
                task->step = CARD_TASK_SHOW_INTRO;
            }
#endif
            task->result = MCARD_RESULT_RETRY;
            return;
        }
        break;
#if VERSION >= VERSION_US
    case CARD_TASK_RETRY_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_CHECK_CARD;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                task->step = CARD_TASK_STOP_PROBE;
            } else {
                task->step = CARD_TASK_SHOW_INTRO;
            }
            task->result = MCARD_RESULT_RETRY;
            return;
        }
        break;
#endif
    case CARD_TASK_CHECK_CARD:
        startCardCheck(task->slot, task->port, task->chan, task->operation, task->blockMask, task->dialogKind);
        task->step++;
        return;
    case CARD_TASK_WAIT_CHECK_CARD:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->cardRemoved = 0;
            switch (((SceneNode*)currentDrawingItem)->state) {
            case MCARD_RESULT_OK:
                rememberCardSerial(task->chan);
                task->step = CARD_TASK_CHECK_SPACE;
                return;
            case MCARD_RESULT_SAVE_FOUND:
                rememberCardSerial(task->chan);
                if (task->dialogKind == MCARD_DIALOG_COPY) {
                    task->step = CARD_TASK_VALIDATE_SAVE;
                    return;
                }
                task->step = CARD_TASK_START_READ;
                return;
            case MCARD_RESULT_NOT_FIXED:
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            case MCARD_RESULT_OTHER_CARD:
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            case MCARD_RESULT_RETRY:
                if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_RETRY;
                    return;
                }
                if (cardCheck.menuContext == MCARD_CONTEXT_DELETE || cardCheck.menuContext == MCARD_CONTEXT_COPY) {
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
                }
                task->step = CARD_TASK_SHOW_INTRO;
                return;
            case MCARD_RESULT_FORMATTED:
                rememberCardSerial(task->chan);
                task->step = CARD_TASK_CREATE_SAVE;
                return;
            case MCARD_RESULT_CARD_REMOVED:
                clearCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
#if VERSION >= VERSION_US
            case MCARD_RESULT_DECLINED:
                task->step = CARD_TASK_STOP_PROBE;
                if (task->operation == MCARD_OPERATION_SAVE_OPTIONS || cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                    task->result = MCARD_RESULT_DECLINED;
                    return;
                }
                task->result = MCARD_RESULT_GAVE_UP;
                return;
#endif
            }
        }
        break;
    case CARD_TASK_CHECK_SPACE:
        mcardCheckSpace(task->chan, task->async, (s16)saveFileBlocks, saveFileName, cardSerials[task->chan]);
        task->step++;
        return;
    case CARD_TASK_WAIT_CHECK_SPACE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            switch (mcardState.status) {
            case MCARD_STATUS_NO_CARD:
#if VERSION >= VERSION_US
                clearCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_NO_CARD;
#else
                task->step = CARD_TASK_SHOW_NO_CARD;
                clearCardSerial(task->chan);
#endif
                break;
            case MCARD_STATUS_NO_FREE_FILES:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_FREE_FILES, 0, 0);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
            case MCARD_STATUS_NO_SPACE:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SPACE, 0, 0);
                task->step = CARD_TASK_SHOW_NO_SPACE;
                break;
            case MCARD_STATUS_OTHER_CARD:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_OTHER_CARD, 0, 0);
                rememberCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
            case MCARD_STATUS_UNUSED_14:
#if VERSION <= VERSION_JP
                task->step = CARD_TASK_SHOW_NO_SAVE_FILE;
                break;
#endif
            case MCARD_STATUS_READY:
                task->step = CARD_TASK_SHOW_NO_SAVE_FILE;
                break;
            case MCARD_STATUS_BROKEN:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_BROKEN, 0, 0);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
            case MCARD_STATUS_FILE_EXISTS:
                task->step = CARD_TASK_START_READ;
                break;
            default:
#if VERSION >= VERSION_US
                switch (task->dialogKind) {
                case MCARD_DIALOG_COPY:
                    msg = MCARD_MESSAGE_COPY_FAILED;
                    break;
                case MCARD_DIALOG_DELETE:
                    msg = MCARD_MESSAGE_DELETE_FAILED;
                    break;
                default:
                    msg = MCARD_MESSAGE_SAVE_FAILED;
                    break;
                }
                mcardShowMessage(&cardCheck, task->slot, msg, 0, 0);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
#else
                task->step = CARD_TASK_CHECK_CARD;
                break;
#endif
            }
            task->cardInserted = 0;
            return;
        }
        break;
    case CARD_TASK_SHOW_NO_CARD:
#if VERSION >= VERSION_US
        g_System.resetAllowed = 1;
#endif
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
        task->cardRemoved = 0;
        task->cardInserted = 0;
        clearCardSerial(task->chan);
        task->step++;
        return;
#if VERSION >= VERSION_US
    case CARD_TASK_NO_CARD_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_CHECK_CARD;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            if (task->operation == MCARD_OPERATION_SAVE_OPTIONS || cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                task->result = MCARD_RESULT_DECLINED;
            } else {
                task->result = MCARD_RESULT_GAVE_UP;
            }
            task->step = CARD_TASK_STOP_PROBE;
            return;
        }
        break;
#else
    case CARD_TASK_NO_CARD_ANSWER:
        if (task->cardInserted) {
            if (task->dialogKind == MCARD_DIALOG_COPY || task->dialogKind == MCARD_DIALOG_DELETE) {
                cardCheck.closeRequested = 1;
                task->result = MCARD_RESULT_DECLINED;
                task->step = CARD_TASK_STOP_PROBE;
                return;
            }
            if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                cardCheck.closeRequested = 1;
                task->result = MCARD_RESULT_RETRY;
                task->step = CARD_TASK_STOP_PROBE;
                return;
            }
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_INTRO;
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_SHOW_FAILED;
            return;
        }
        break;
#endif
    case CARD_TASK_UNUSED_14:
        if (task->cardRemoved) {
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        task->step = CARD_TASK_CREATE_SAVE;
        return;
    case CARD_TASK_UNUSED_15:
        if (task->cardRemoved) {
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_CREATE_SAVE;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            task->step = CARD_TASK_SHOW_FAILED;
            return;
        }
        break;
    case CARD_TASK_CREATE_SAVE:
        createSave(task);
        startCardSave(task->slot, task->port, task->chan, task->operation, task->blockMask);
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVING, 0, 0);
        task->step++;
        return;
    case CARD_TASK_WAIT_CREATE_SAVE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            cardCheck.closeRequested = 1;
            task->cardRemoved = 0;
            switch (((SceneNode*)currentDrawingItem)->state) {
            case MCARD_RESULT_OK:
                task->step = CARD_TASK_STOP_PROBE;
                task->result = MCARD_RESULT_OK;
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVED, 0, 0);
                return;
            case MCARD_RESULT_OTHER_CARD:
                task->result = MCARD_RESULT_OTHER_CARD;
                task->step = CARD_TASK_STOP_PROBE;
                return;
            case MCARD_RESULT_FAILED:
            case MCARD_RESULT_UNUSED_3:
#if VERSION >= VERSION_US
                clearCardSerial(task->chan);
                mcardShowMessage(&cardCheck, task->port, MCARD_MESSAGE_CREATE_FILE_FAILED, 0, 0);
                task->step = CARD_TASK_RETRY_ANSWER;
#else
                mcardShowMessage(&cardCheck, task->port, MCARD_MESSAGE_CREATE_FILE_FAILED, 0, 0);
                clearCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_FAILED;
#endif
                return;
            case MCARD_RESULT_CARD_REMOVED:
                clearCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
        }
        break;
    case CARD_TASK_SHOW_NO_SAVE_FILE:
        if (task->cardRemoved) {
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SAVE_FILE, 0, 0);
        task->step++;
        return;
    case CARD_TASK_NO_SAVE_FILE_ANSWER:
        if (task->cardRemoved) {
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_BACK_UP_IMAGE;
            return;
        }
        break;
#if VERSION <= VERSION_JP
    case CARD_TASK_JP_UNUSED_19:
        task->step++;
        return;
#endif
    case CARD_TASK_BACK_UP_IMAGE:
        saveBackupBusy = SAVE_BACKUP_BUSY_BACKUP;
        saveBackupAram = allocAramLow(sizeof(g_SaveImage));
        DCFlushRange(&g_SaveImage, sizeof(g_SaveImage));
        ARQPostRequest(&saveBackupRequest, 0x4000, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_LOW,
                       (u32)&g_SaveImage, saveBackupAram, sizeof(g_SaveImage), clearSaveBackupBusy);
        task->step++;
    case CARD_TASK_START_SAVE:
        if (saveBackupBusy == 0) {
            if (task->cardRemoved) {
                cardCheck.closeRequested = 1;
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
            if (task->dialogKind == MCARD_DIALOG_DELETE) {
                clearSaveBlock(task->challengeSlot);
            } else {
                storeSaveSlots(task->blockMask, task->challengeSlot);
            }
#if VERSION >= VERSION_US
            g_System.resetAllowed = 0;
#endif
            startCardSave(task->slot, task->port, task->chan, task->operation, task->blockMask);
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CREATING_FILE, 0, 0);
            task->step++;
            return;
        }
        break;
    case CARD_TASK_WAIT_SAVE:
        if (((SceneNode*)currentDrawingItem)->state == 0) {
            break;
        }
        if (mcardState.status == MCARD_STATUS_READY) {
            task->step = CARD_TASK_WAIT_RESTORE_IMAGE;
        } else {
            task->step = CARD_TASK_RESTORE_IMAGE;
        }
    case CARD_TASK_RESTORE_IMAGE:
        if (task->step == CARD_TASK_RESTORE_IMAGE) {
            saveBackupBusy = SAVE_BACKUP_BUSY_RESTORE;
            DCInvalidateRange(&g_SaveImage, sizeof(g_SaveImage));
            ARQPostRequest(&saveBackupRequest, 0x4000, ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_LOW,
                           saveBackupAram, (u32)&g_SaveImage, sizeof(g_SaveImage), clearSaveBackupBusy);
            task->step = CARD_TASK_WAIT_RESTORE_IMAGE;
        }
    case CARD_TASK_WAIT_RESTORE_IMAGE:
        if (saveBackupBusy != 0) {
            break;
        }
        if (mcardState.status != MCARD_STATUS_READY) {
            applyLoadedSaveData(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
        }
        if (saveBackupAram != 0) {
            freeAramLow();
            saveBackupAram = 0;
        }
        task->step = CARD_TASK_REPORT_SAVE;
    case CARD_TASK_REPORT_SAVE:
        task->cardRemoved = 0;
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_RESULT_OK:
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_DONE;
            task->result = MCARD_RESULT_OK;
            return;
        case MCARD_RESULT_IO_ERROR:
            mcardShowMessage(&cardCheck, US_JP(task->slot, task->port), MCARD_MESSAGE_CREATE_FILE_IO_ERROR, 0, 0);
            task->step = CARD_TASK_SAVE_FAILED_ANSWER;
            return;
        case MCARD_RESULT_CARD_REMOVED:
        default:
            mcardShowMessage(&cardCheck, US_JP(task->slot, task->port), MCARD_MESSAGE_CREATE_FILE_FAILED, 0, 0);
            clearCardSerial(task->chan);
            task->step = CARD_TASK_SAVE_FAILED_ANSWER;
            return;
        }
        break;
#if VERSION >= VERSION_US
    case CARD_TASK_SAVE_FAILED_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_CHECK_CARD;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            if (task->operation == MCARD_OPERATION_STARTUP) {
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            }
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                task->result = MCARD_RESULT_OK;
                task->step = CARD_TASK_STOP_PROBE;
                return;
            }
            if (task->operation == MCARD_OPERATION_SAVE_OPTIONS || cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                task->result = MCARD_RESULT_DECLINED;
            } else {
                task->result = MCARD_RESULT_GAVE_UP;
            }
            task->step = CARD_TASK_STOP_PROBE;
            return;
        }
        break;
#else
    case CARD_TASK_SAVE_FAILED_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_SHOW_FAILED;
            return;
        }
        break;
#endif
    case CARD_TASK_START_READ:
        child = (SceneNode*)insertSceneTask(readSaveTask, 0x8000);
        child->step = 0;
        child->slot = task->slot;
        child->port = task->port;
        child->chan = task->chan;
        child->async = task->async;
        child->operation = task->operation;
        child->cardRemoved = 0;
        child->challengeSlot = task->challengeSlot;
        child->blockMask = task->blockMask;
        ((SceneNode*)currentDrawingItem)->state = 0;
        task->step++;
    case CARD_TASK_WAIT_READ:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_RESULT_OK:
            if (task->blockMask & SAVE_BLOCK_CHALLENGE) {
                if (g_SaveImage.options.challengeSlotUsed[task->challengeSlot] != 0) {
                    task->step = CARD_TASK_READ_DONE;
                    return;
                }
                task->step = CARD_TASK_SHOW_SAVING;
                return;
            }
            task->step = CARD_TASK_SHOW_SAVING;
            return;
        case MCARD_RESULT_CARD_REMOVED:
            if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_FAILED, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            clearCardSerial(task->chan);
            return;
        case MCARD_RESULT_OTHER_CARD:
            rememberCardSerial(task->chan);
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_OTHER_CARD, 0, 0);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_RESULT_FAILED:
            if (task->dialogKind == MCARD_DIALOG_COPY) {
                cardCheck.result = MCARD_ANSWER_YES;
            } else if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_FAILED, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_RESULT_BAD_DATA:
            task->step = CARD_TASK_READ_DONE;
            return;
        }
        break;
    case CARD_TASK_READ_DONE:
        if (task->operation != MCARD_OPERATION_SAVE_OPTIONS) {
            if (task->cardRemoved) {
                cardCheck.closeRequested = 1;
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
            task->step = CARD_TASK_SHOW_SAVING;
            return;
        }
        task->step = CARD_TASK_SHOW_SAVING;
        return;
    case CARD_TASK_UNUSED_30:
        if (task->cardRemoved) {
            if (cardCheck.result != 0) {
                cardCheck.closeRequested = 1;
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_YES:
                task->step = CARD_TASK_SHOW_SAVING;
                return;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                task->step = CARD_TASK_STOP_PROBE;
                task->result = MCARD_RESULT_RETRY;
                return;
            }
        }
        break;
    case CARD_TASK_SHOW_SAVING:
#if VERSION >= VERSION_US
        g_System.resetAllowed = 0;
#endif
        if (task->cardRemoved) {
            if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_FAILED, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            clearCardSerial(task->chan);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        }
        switch (task->dialogKind) {
        case MCARD_DIALOG_DELETE:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETING, 0, 0);
            break;
        case MCARD_DIALOG_COPY:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPYING, 0, 0);
            break;
        default:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVING, 0, 0);
            break;
        }
        if (task->operation == MCARD_OPERATION_SAVE_OPTIONS) {
            storeSaveSlots(task->blockMask, task->challengeSlot);
        } else {
            storeSaveSlots(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
        }
        setMemoryCardTimer(MCARD_WAIT_MESSAGE);
        task->step++;
        return;
    case CARD_TASK_BACK_UP_BEFORE_UPDATE:
        saveBackupBusy = SAVE_BACKUP_BUSY_BACKUP;
        saveBackupAram = allocAramLow(sizeof(g_SaveImage));
        DCFlushRange(&g_SaveImage, sizeof(g_SaveImage));
        ARQPostRequest(&saveBackupRequest, 0x4000, ARQ_TYPE_MRAM_TO_ARAM, ARQ_PRIORITY_LOW,
                       (u32)&g_SaveImage, saveBackupAram, sizeof(g_SaveImage), clearSaveBackupBusy);
        task->step++;
    case CARD_TASK_START_UPDATE:
        if (saveBackupBusy == 0 && (u16)tickMemoryCardTimer() == 0) {
            if (task->cardRemoved) {
                cardCheck.closeRequested = 1;
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
            if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                storeSaveSlots(task->blockMask, task->challengeSlot);
            } else {
                clearSaveBlock(task->challengeSlot);
            }
            OSTicksToCalendarTime(OSGetTime(), &time);
            mcardBuildHeader(saveFileName, sCardBanner, saveBannerSize, sCardIcon, saveIconSize, CARD_STAT_SPEED_SLOW, CARD_STAT_ANIM_LOOP,
                               EU_US_JP(&sCardTitle[64], &sCardTitle[32], sCardTitle), EU_US_JP(&sCardComment[64], &sCardComment[32], sCardComment), saveFileBlocks);
            req.fileName = NULL;
            req.buffer = &g_SaveImage;
            req.size = sizeof(g_SaveImage);
            req.chan = task->chan;
            req.async = task->async;
            req.attr = CARD_ATTR_PUBLIC;
            req.callback = stampSaveDataCrc;
            req.callbackArg = saveBlockMask(task->blockMask, task->challengeSlot);
            req.flags = 1;
            slot = &cardSerials[task->chan];
            mcardSave(&req, *slot);
            task->step++;
            return;
        }
        break;
    case CARD_TASK_WAIT_UPDATE:
        if (((SceneNode*)currentDrawingItem)->state == 0) {
            break;
        }
        if (mcardState.status == MCARD_STATUS_READY) {
            task->step = CARD_TASK_REPORT_UPDATE;
        } else {
            task->step = CARD_TASK_RESTORE_AFTER_UPDATE;
        }
    case CARD_TASK_RESTORE_AFTER_UPDATE:
        if (task->step == CARD_TASK_RESTORE_AFTER_UPDATE) {
            saveBackupBusy = SAVE_BACKUP_BUSY_RESTORE;
            DCInvalidateRange(&g_SaveImage, sizeof(g_SaveImage));
            ARQPostRequest(&saveBackupRequest, 0x4000, ARQ_TYPE_ARAM_TO_MRAM, ARQ_PRIORITY_LOW,
                           saveBackupAram, (u32)&g_SaveImage, sizeof(g_SaveImage), clearSaveBackupBusy);
            task->step = CARD_TASK_REPORT_UPDATE;
        }
    case CARD_TASK_REPORT_UPDATE:
        if (saveBackupBusy != 0) {
            break;
        }
        if (mcardState.status != MCARD_STATUS_READY) {
            applyLoadedSaveData(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
        }
        if (saveBackupAram != 0) {
            freeAramLow();
            saveBackupAram = 0;
        }
#if VERSION <= VERSION_JP
        save = &g_SaveImage;
#endif
        storeSaveSlots(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
        switch (mcardState.status) {
        case MCARD_STATUS_READY:
            task->result = MCARD_RESULT_OK;
            task->step = CARD_TASK_SHOW_DONE;
            return;
#if VERSION >= VERSION_US
        case MCARD_STATUS_NO_CARD:
            clearCardSerial(task->chan);
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        case MCARD_STATUS_FORMAT_FAILED:
        case MCARD_STATUS_OTHER_CARD:
            rememberCardSerial(task->chan);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_STATUS_IO_ERROR:
        case MCARD_STATUS_FORMAT_IO_ERROR:
            if (task->dialogKind == MCARD_DIALOG_COPY) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPY_IO_ERROR, 0, 0);
            } else if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_IO_ERROR, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_IO_ERROR, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        default:
            if (task->dialogKind == MCARD_DIALOG_COPY) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPY_FAILED, 0, 0);
            } else if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_FAILED, 0, 0);
            }
            task->step = CARD_TASK_SHOW_ERROR;
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            return;
#else
        case MCARD_STATUS_NO_CARD:
            if (task->dialogKind == MCARD_DIALOG_COPY) {
                cardCheck.result = MCARD_ANSWER_YES;
            } else if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_FAILED, 0, 0);
            }
            clearCardSerial(task->chan);
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_STATUS_OTHER_CARD:
            rememberCardSerial(task->chan);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_STATUS_WRONG_DEVICE:
            resetSaveImage(save);
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_BAD_DATA, 0, 0);
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_STATUS_IO_ERROR:
        case MCARD_STATUS_FORMAT_IO_ERROR:
        default:
            if (task->dialogKind == MCARD_DIALOG_COPY) {
                cardCheck.result = MCARD_ANSWER_YES;
            } else if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETE_FAILED, 0, 0);
            }
            task->step = CARD_TASK_SHOW_ERROR;
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            return;
#endif
        }
        break;
    case CARD_TASK_SHOW_ERROR:
        task->cardInserted = 0;
        task->step++;
    case CARD_TASK_ERROR_ANSWER:
#if VERSION >= VERSION_US
        g_System.resetAllowed = 1;
#endif
        if ((u16)tickMemoryCardTimer() == 0) {
#if VERSION >= VERSION_US
            retryOrQuit(task);
#else
            if (task->cardRemoved) {
                if (task->cardInserted) {
                    cardCheck.closeRequested = 1;
                    task->step = CARD_TASK_SHOW_INTRO;
                    return;
                }
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    if (cardCheck.menuContext != MCARD_CONTEXT_SAVE && cardCheck.menuContext != MCARD_CONTEXT_DELETE) {
                        task->step = CARD_TASK_SHOW_FAILED;
                        task->result = MCARD_RESULT_NOT_FIXED;
                        return;
                    }
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_CARD_REMOVED;
                    return;
                }
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    if (cardCheck.menuContext != MCARD_CONTEXT_SAVE && cardCheck.menuContext != MCARD_CONTEXT_DELETE) {
                        task->step = CARD_TASK_SHOW_FAILED;
                        task->result = MCARD_RESULT_NOT_FIXED;
                        return;
                    }
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_RETRY;
                    return;
                }
            }
#endif
        }
        break;
    case CARD_TASK_SHOW_NO_SPACE:
        task->cardInserted = 0;
        task->step++;
    case CARD_TASK_NO_SPACE_ANSWER:
#if VERSION >= VERSION_US
        retryOrQuit(task);
#else
        if (task->cardRemoved) {
            if (task->cardInserted) {
                cardCheck.closeRequested = 1;
                task->step = CARD_TASK_SHOW_INTRO;
                return;
            }
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                task->step = CARD_TASK_SHOW_FAILED;
                task->result = MCARD_RESULT_NOT_FIXED;
                return;
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                task->step = CARD_TASK_SHOW_FAILED;
                task->result = MCARD_RESULT_NOT_FIXED;
                return;
            }
        }
#endif
        break;
    case CARD_TASK_VALIDATE_SAVE:
        if ((u8)validateChallengeSave() != 0) {
            task->step = CARD_TASK_START_READ;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPY_SOURCE_INVALID, 0, 0);
        task->step = CARD_TASK_INVALID_SAVE_ANSWER;
        return;
    case CARD_TASK_INVALID_SAVE_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_SHOW_FAILED;
            return;
        }
        break;
#if VERSION <= VERSION_JP
    case CARD_TASK_JP_UNUSED_43:
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_ASK_KEEP_OPTIONS_UNSAVED, 1, 0);
        task->step = CARD_TASK_JP_UNUSED_44;
        return;
    case CARD_TASK_JP_UNUSED_44:
        if (task->cardInserted) {
            if (task->cardRemoved) {
                cardCheck.closeRequested = 1;
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                task->step = CARD_TASK_SHOW_INTRO;
                return;
            }
        } else {
            cardCheck.closeRequested = 1;
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        break;
#endif
    case CARD_TASK_SHOW_DONE:
        switch (task->dialogKind) {
        case MCARD_DIALOG_DELETE:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETED, 0, 0);
            break;
        case MCARD_DIALOG_COPY:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPIED, 0, 0);
            break;
        case MCARD_DIALOG_STARTUP:
            cardCheck.result = MCARD_ANSWER_YES;
            break;
        case MCARD_DIALOG_OPTIONS:
        default:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVED, 0, 0);
            break;
        }
        setMemoryCardTimer(MCARD_WAIT_MESSAGE);
#if VERSION >= VERSION_US
        g_System.resetAllowed = 1;
#endif
        task->step++;
        return;
    case CARD_TASK_WAIT_DONE:
        if ((u16)tickMemoryCardTimer() == 0 && cardCheck.result != 0) {
            task->step++;
            return;
        }
        break;
    case CARD_TASK_STOP_PROBE:
        mcardStopProbe();
        task->step++;
        return;
    case CARD_TASK_FINISH:
#if VERSION >= VERSION_US
        g_System.resetAllowed = 1;
#endif
        if (cardCheck.boxDone) {
            if (cardCheck.waitingMessageShown) {
                cardCheck.closeWaitingMessage = 1;
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CLOSE_WAITING, 0, 0);
            }
            parent = ((SceneNode*)currentDrawingItem)->parent;
            parent->state = task->result;
            text_freeAllBlocks();
            removeCurrentDrawingItem();
        }
        break;
    }
}
#else // the demos' save has no block headers, and their task has other steps
static inline void resetSaveImage(SaveImage* save) {
    SaveOptions* options = &save->options;

    memset(&g_SaveImage, 0, OFFSET_OF(SaveImage, padding));
    memset(g_SaveImage.padding, 0xEE, sizeof(g_SaveImage.padding));
    options->soundMode = audioFileDescriptors.soundModeSetting;
    options->enableMusic = audioFileDescriptors.enableMusic;
    options->rumble = g_System._1E; // BUG: not rumbleOn
    memcpy(options->superstarUnlocked, superstarUnlocked, sizeof(options->superstarUnlocked));
    memcpy(options->minigameRecords, g_MinigameRecords, sizeof(options->minigameRecords));
    options->minigameUnlockLevel = g_d_GameSettings.minigameUnlockLevel;
    memcpy(options->minigameUnlockedDifficulty, g_d_GameSettings.minigameUnlockedDifficulty, sizeof(options->minigameUnlockedDifficulty));
    memcpy(options->characterUnlocked, g_d_GameSettings.characterUnlocked, sizeof(options->characterUnlocked));
    options->loadingTipsShown = g_d_GameSettings.loadingTipsShown;
    g_SaveImage.dataBytes = OFFSET_OF(SaveImage, padding);
}

static inline void initializeSaveFile(void) {
    SaveImage* const save = &g_SaveImage;

    resetSaveImage(save);
}

static inline void storeSaveOptions(SaveImage* save) {
    SaveOptions* options = &save->options;

    options->soundMode = audioFileDescriptors.soundModeSetting;
    options->enableMusic = audioFileDescriptors.enableMusic;
    options->rumble = g_System.rumbleOn;
    memcpy(options->superstarUnlocked, superstarUnlocked, sizeof(options->superstarUnlocked));
    memcpy(options->minigameRecords, g_MinigameRecords, sizeof(options->minigameRecords));
    options->minigameUnlockLevel = g_d_GameSettings.minigameUnlockLevel;
    memcpy(options->minigameUnlockedDifficulty, g_d_GameSettings.minigameUnlockedDifficulty, sizeof(options->minigameUnlockedDifficulty));
    memcpy(options->characterUnlocked, g_d_GameSettings.characterUnlocked, sizeof(options->characterUnlocked));
    options->loadingTipsShown = g_d_GameSettings.loadingTipsShown;
}

// Copies only the blocks in mask, and keeps the save select's copy of the Challenge slots current.
static inline void storeSaveSlots(SaveImage* save, u8 mask, u8 slot) {
    g_SaveImage.systemByte1E = g_System._1E;
    if (mask & SAVE_BLOCK_OPTIONS) {
        storeSaveOptions(save);
    }
    if (mask & SAVE_BLOCK_CHALLENGE) {
        memcpy(&g_SaveMirror.challenge[slot], &g_Challenge, sizeof(g_Challenge));
        memcpy(&g_SaveImage.challenge[slot].state, &g_SaveMirror.challenge[slot], sizeof(g_SaveImage.challenge[slot].state));
        g_SaveMirror.challengeSlotUsed[slot] = 1;
        memcpy(g_SaveImage.options.challengeSlotUsed, g_SaveMirror.challengeSlotUsed, 4);
        // BUG: the size of the whole mirror, so this also writes over the fields after saveSlots.
        memcpy(g_TeamManagement.saveSlots, g_SaveImage.challenge, sizeof(g_SaveMirror));
        memcpy(g_TeamManagement.saveSlotUsed, g_SaveImage.options.challengeSlotUsed, sizeof(g_TeamManagement.saveSlotUsed));
    }
    if (mask & 4) {
        memcpy(g_SaveImage.options.wasMvp, g_SaveMirror.wasMvp, sizeof(g_SaveMirror.wasMvp));
        memcpy(g_SaveImage.options.practiceLevelCompleted, g_SaveMirror.practiceLevelCompleted, sizeof(g_SaveMirror.practiceLevelCompleted));
    }
    g_SaveImage.dataBytes = OFFSET_OF(SaveImage, padding);
}

static inline void clearSaveBlock(u8 slot, u8 mask) {
    memset(&g_SaveMirror.challenge[slot], 0, sizeof(g_SaveMirror.challenge[slot]));
    memcpy(&g_SaveImage.challenge[slot].state, &g_SaveMirror.challenge[slot], sizeof(g_SaveImage.challenge[slot].state));
    g_SaveMirror.challengeSlotUsed[slot] = 0;
    memcpy(g_SaveImage.options.challengeSlotUsed, g_SaveMirror.challengeSlotUsed, 4);
    if (!(mask & 8)) {
        memcpy(&g_TeamManagement.saveSlots[slot], &g_SaveImage.challenge[slot].state, sizeof(g_TeamManagement.saveSlots[slot]));
        memcpy(&g_TeamManagement.saveSlotUsed[slot], &g_SaveImage.options.challengeSlotUsed[slot], sizeof(g_TeamManagement.saveSlotUsed));
    }
    g_SaveImage.dataBytes = OFFSET_OF(SaveImage, padding);
}

void memoryCardTask(void) {
    SceneNode* task = (SceneNode*)currentDrawingItem;
    OSCalendarTime time;
    SceneNode* child;
    SceneNode* parent;
    u64* slot;
    s32 msg;

    switch (cardResultCode(mcardState.chan[task->chan].probeResult)) {
    case MCARD_STATUS_READY:
        task->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        task->cardRemoved = 1;
        break;
    }
    switch (task->step) {
    case CARD_TASK_START:
        if (cardCheck.cardDeclined) {
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_DECLINED;
            return;
        }
        mcardStartProbe();
        g_System.resetAllowed = 0;
        task->step = CARD_TASK_SHOW_INTRO;
        return;
    case CARD_TASK_SHOW_INTRO:
        if (task->operation == MCARD_OPERATION_SAVE_CHALLENGE) {
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE || cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_ASK_SAVE, 0, 0);
            }
            task->step++;
            return;
        }
        task->step = CARD_TASK_CHECK_CARD;
        clearCardSerial(task->chan);
        return;
    case CARD_TASK_INTRO_ANSWER:
        if (task->operation == MCARD_OPERATION_SAVE_CHALLENGE) {
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE || cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_YES:
                    task->step = CARD_TASK_CHECK_CARD;
                    clearCardSerial(task->chan);
                    return;
                case MCARD_ANSWER_UNUSED_3:
                    if (task->_19 & 1) {
                        task->step = CARD_TASK_UNUSED_3;
                        return;
                    }
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
                case MCARD_ANSWER_NO:
                    if (task->_19 & 2) {
                        task->step = CARD_TASK_UNUSED_3;
                        return;
                    }
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
                }
            } else {
                task->step = CARD_TASK_CHECK_CARD;
                clearCardSerial(task->chan);
                return;
            }
        }
        break;
    case CARD_TASK_UNUSED_3:
        mcardShowMessage(&cardCheck, task->slot, (u8)unused_cardTaskMessageIds[task->_1F + 3], 1, 0);
        task->step++;
        return;
    case CARD_TASK_UNUSED_4:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_DECLINED;
            return;
        case MCARD_ANSWER_UNUSED_3:
            task->step = CARD_TASK_SHOW_INTRO;
            return;
        case MCARD_ANSWER_NO:
            task->step = CARD_TASK_SHOW_INTRO;
            return;
        }
        break;
    case CARD_TASK_SHOW_FAILED:
        if (task->operation == MCARD_OPERATION_SAVE_OPTIONS) {
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_ASK_KEEP_OPTIONS_UNSAVED, 1, 0);
        } else if (cardCheck.menuContext != MCARD_CONTEXT_SAVE) {
            switch (task->dialogKind) {
            case MCARD_DIALOG_SAVE:
                msg = MCARD_MESSAGE_ASK_SKIP_SAVE;
                break;
            case MCARD_DIALOG_UNUSED_1:
                msg = MCARD_MESSAGE_LOAD_FAILED;
                break;
            case MCARD_DIALOG_COPY:
                msg = MCARD_MESSAGE_COPY_FAILED;
                break;
            case MCARD_DIALOG_DELETE:
                msg = MCARD_MESSAGE_DELETE_FAILED;
                break;
            case MCARD_DIALOG_OPTIONS:
                msg = MCARD_MESSAGE_ASK_CONTINUE_UNSAVED;
                break;
            }
            mcardShowMessage(&cardCheck, task->slot, msg, 1, 0);
        }
        task->step++;
        return;
    case CARD_TASK_FAILED_ANSWER:
        if (cardCheck.menuContext == MCARD_CONTEXT_SAVE) {
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_OK;
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_STOP_PROBE;
            if (cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
                task->result = MCARD_RESULT_OK;
                return;
            }
            task->result = MCARD_RESULT_DECLINED;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                task->step = CARD_TASK_STOP_PROBE;
                task->result = MCARD_RESULT_RETRY;
                return;
            }
            task->step = CARD_TASK_SHOW_INTRO;
            task->result = MCARD_RESULT_RETRY;
            return;
        }
        break;
    case CARD_TASK_CHECK_CARD:
        g_System.resetAllowed = 0;
        startCardCheck(task->slot, task->port, task->chan, task->operation, task->blockMask, task->dialogKind);
        task->step++;
        return;
    case CARD_TASK_WAIT_CHECK_CARD:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->cardRemoved = 0;
            switch (((SceneNode*)currentDrawingItem)->state) {
            case MCARD_RESULT_OK:
                rememberCardSerial(task->chan);
                task->step = CARD_TASK_CHECK_SPACE;
                return;
            case MCARD_RESULT_SAVE_FOUND:
                rememberCardSerial(task->chan);
                if (task->dialogKind == MCARD_DIALOG_COPY) {
                    task->step = CARD_TASK_VALIDATE_SAVE;
                    return;
                }
                task->step = CARD_TASK_START_READ;
                return;
            case MCARD_RESULT_NOT_FIXED:
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            case MCARD_RESULT_OTHER_CARD:
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            case MCARD_RESULT_RETRY:
                if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_RETRY;
                    return;
                }
                if (cardCheck.menuContext == MCARD_CONTEXT_DELETE || cardCheck.menuContext == MCARD_CONTEXT_COPY) {
                    task->step = CARD_TASK_STOP_PROBE;
                    task->result = MCARD_RESULT_DECLINED;
                    return;
                }
                task->step = CARD_TASK_SHOW_INTRO;
                return;
            case MCARD_RESULT_FORMATTED:
                rememberCardSerial(task->chan);
                task->step = CARD_TASK_CREATE_SAVE;
                return;
            case MCARD_RESULT_CARD_REMOVED:
                clearCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
        }
        break;
    case CARD_TASK_CHECK_SPACE:
        mcardCheckSpace(task->chan, task->async, (s16)saveFileBlocks, saveFileName, cardSerials[task->chan]);
        task->step++;
        return;
    case CARD_TASK_WAIT_CHECK_SPACE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            switch (mcardState.status) {
            case MCARD_STATUS_NO_CARD:
                task->step = CARD_TASK_SHOW_NO_CARD;
                clearCardSerial(task->chan);
                break;
            // BUG: these two messages are swapped, as in writeSaveTask.
            case MCARD_STATUS_NO_FREE_FILES:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SPACE_QUIT, 0, 0);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
            case MCARD_STATUS_NO_SPACE:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_FREE_FILES_QUIT, 0, 0);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
            case MCARD_STATUS_OTHER_CARD:
                rememberCardSerial(task->chan);
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_OTHER_CARD, 0, 0);
                task->step = CARD_TASK_SHOW_ERROR;
                break;
            case MCARD_STATUS_READY:
                task->step = CARD_TASK_ASK_CREATE;
                break;
            case MCARD_STATUS_FILE_EXISTS:
                task->step = CARD_TASK_START_READ;
                break;
            default:
                task->step = CARD_TASK_CHECK_CARD;
                break;
            }
            task->cardInserted = 0;
            g_System.resetAllowed = 1;
            return;
        }
        break;
    case CARD_TASK_SHOW_NO_CARD:
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
        task->cardRemoved = 0;
        task->cardInserted = 0;
        clearCardSerial(task->chan);
        task->step++;
        return;
    case CARD_TASK_NO_CARD_ANSWER:
        if (task->cardInserted) {
            if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = CARD_TASK_SHOW_INTRO;
                return;
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE && task->operation != MCARD_OPERATION_UNUSED_2) {
                task->step = CARD_TASK_SHOW_FAILED;
                return;
            }
            task->step = CARD_TASK_STOP_PROBE;
            task->result = MCARD_RESULT_DECLINED;
            return;
        }
        break;
    case CARD_TASK_ASK_CREATE:
        g_System.resetAllowed = 1;
        if (task->cardRemoved) {
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        if (task->operation == MCARD_OPERATION_SAVE_CHALLENGE) {
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_ASK_CREATE_FILE, 0, 0);
            task->step++;
            return;
        }
        task->step = CARD_TASK_CREATE_SAVE;
        return;
    case CARD_TASK_CREATE_ANSWER:
        if (task->cardRemoved) {
            task->step = CARD_TASK_SHOW_NO_CARD;
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = CARD_TASK_CREATE_SAVE;
            g_System.resetAllowed = 0;
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CHECKING_CARD, 0, 0);
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            task->step = CARD_TASK_SHOW_FAILED;
            return;
        }
        break;
    case CARD_TASK_CREATE_SAVE:
        if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE || (u16)tickMemoryCardTimer() == 0) {
            SaveImage* const save = &g_SaveImage;

            resetSaveImage(save);
            storeSaveSlots(save, task->blockMask, task->challengeSlot);
            startCardSave(task->slot, task->port, task->chan, task->operation, task->blockMask);
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVING, 0, 0);
            setMemoryCardTimer(70);
            task->step++;
            return;
        }
        break;
    case CARD_TASK_WAIT_CREATE_SAVE:
        // BUG: looks at the state only while the timer runs, so a save that takes longer is never noticed.
        if ((u16)tickMemoryCardTimer() != 0 && ((SceneNode*)currentDrawingItem)->state != 0) {
            task->cardRemoved = 0;
            switch (((SceneNode*)currentDrawingItem)->state) {
            case MCARD_RESULT_OK:
                task->step = CARD_TASK_STOP_PROBE;
                task->result = MCARD_RESULT_OK;
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVED, 0, 0);
                return;
            case MCARD_RESULT_OTHER_CARD:
                task->result = MCARD_RESULT_OTHER_CARD;
                return;
            case MCARD_RESULT_FAILED:
            case MCARD_RESULT_UNUSED_3:
                task->step = CARD_TASK_SHOW_FAILED;
                if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE) {
                    mcardShowMessage(&cardCheck, task->port, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
                }
                clearCardSerial(task->chan);
                return;
            case MCARD_RESULT_CARD_REMOVED:
                clearCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
        }
        break;
    case CARD_TASK_START_READ:
        child = (SceneNode*)insertSceneTask(readSaveTask, 0x8000);
        child->step = 0;
        child->slot = task->slot;
        child->port = task->port;
        child->chan = task->chan;
        child->async = task->async;
        child->operation = task->operation;
        child->cardRemoved = 0;
        child->challengeSlot = task->challengeSlot;
        ((SceneNode*)currentDrawingItem)->state = 0;
        task->step++;
    case CARD_TASK_WAIT_READ:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_RESULT_OK:
            if (task->blockMask & SAVE_BLOCK_CHALLENGE) {
                if (g_SaveImage.options.challengeSlotUsed[task->challengeSlot] != 0) {
                    task->step = CARD_TASK_READ_DONE;
                    return;
                }
                task->step = CARD_TASK_SHOW_SAVING;
                return;
            }
            task->step = CARD_TASK_SHOW_SAVING;
            return;
        case MCARD_RESULT_CARD_REMOVED:
            if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE && task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            clearCardSerial(task->chan);
            return;
        case MCARD_RESULT_OTHER_CARD:
            rememberCardSerial(task->chan);
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_OTHER_CARD, 0, 0);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_RESULT_FAILED:
            if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE && task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        case MCARD_RESULT_BAD_DATA:
            task->step = CARD_TASK_READ_DONE;
            return;
        }
        break;
    case CARD_TASK_READ_DONE:
        g_System.resetAllowed = 1;
        if (task->operation != MCARD_OPERATION_SAVE_OPTIONS) {
            if (task->cardRemoved) {
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
            task->step = CARD_TASK_SHOW_SAVING;
            return;
        }
        task->step = CARD_TASK_SHOW_SAVING;
        return;
    case CARD_TASK_UNUSED_20:
        if (task->cardRemoved) {
            if (cardCheck.result != 0) {
                task->step = CARD_TASK_SHOW_NO_CARD;
                return;
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_YES:
                task->step = CARD_TASK_SHOW_SAVING;
                return;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                task->step = CARD_TASK_STOP_PROBE;
                task->result = MCARD_RESULT_RETRY;
                return;
            }
        }
        break;
    case CARD_TASK_SHOW_SAVING:
        g_System.resetAllowed = 0;
        if (task->cardRemoved) {
            if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE && task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
            }
            setMemoryCardTimer(MCARD_WAIT_MESSAGE);
            clearCardSerial(task->chan);
            task->step = CARD_TASK_SHOW_ERROR;
            return;
        }
        switch (task->dialogKind) {
        case MCARD_DIALOG_DELETE:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETING, 0, 0);
            break;
        case MCARD_DIALOG_COPY:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPYING, 0, 0);
            break;
        default:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVING, 0, 0);
            break;
        }
        setMemoryCardTimer(MCARD_WAIT_MESSAGE);
        task->step++;
        return;
    case CARD_TASK_START_UPDATE:
        if ((u16)tickMemoryCardTimer() == 0) {
            if (task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                storeSaveSlots(&g_SaveImage, task->blockMask, task->challengeSlot);
            } else {
                clearSaveBlock(task->challengeSlot, task->blockMask);
            }
            OSTicksToCalendarTime(OSGetTime(), &time);
            mcardBuildHeader(saveFileName, sCardBanner, saveBannerSize, sCardIcon, saveIconSize, CARD_STAT_SPEED_SLOW, CARD_STAT_ANIM_LOOP,
                               sCardTitle, sCardComment, saveFileBlocks);
            slot = &cardSerials[task->chan];
            mcardSave(task->chan, task->async, &g_SaveImage, sizeof(g_SaveImage), CARD_ATTR_PUBLIC, *slot);
            task->step++;
            return;
        }
        break;
    case CARD_TASK_WAIT_UPDATE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            switch (mcardState.status) {
            case MCARD_STATUS_READY:
                task->result = MCARD_RESULT_OK;
                task->step = CARD_TASK_SHOW_DONE;
                return;
            case MCARD_STATUS_NO_CARD:
                if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE && task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                    mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
                }
                clearCardSerial(task->chan);
                setMemoryCardTimer(MCARD_WAIT_MESSAGE);
                task->step = CARD_TASK_SHOW_ERROR;
                return;
            case MCARD_STATUS_OTHER_CARD:
                rememberCardSerial(task->chan);
                task->step = CARD_TASK_SHOW_ERROR;
                return;
            case MCARD_STATUS_WRONG_DEVICE:
                initializeSaveFile();
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_BAD_DATA, 0, 0);
                setMemoryCardTimer(MCARD_WAIT_MESSAGE);
                task->step = CARD_TASK_SHOW_ERROR;
                return;
            case MCARD_STATUS_IO_ERROR:
            case MCARD_STATUS_FORMAT_IO_ERROR:
            default:
                if (task->operation != MCARD_OPERATION_SAVE_CHALLENGE && task->operation != MCARD_OPERATION_DELETE_CHALLENGE) {
                    mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVE_FAILED, 0, 0);
                }
                task->step = CARD_TASK_SHOW_ERROR;
                setMemoryCardTimer(MCARD_WAIT_MESSAGE);
                return;
            }
        }
        break;
    case CARD_TASK_SHOW_ERROR:
        task->cardInserted = 0;
        task->step++;
    case CARD_TASK_ERROR_ANSWER:
        g_System.resetAllowed = 1;
        if ((u16)tickMemoryCardTimer() == 0) {
            if (task->cardRemoved) {
                if (task->cardInserted) {
                    switch (cardCheck.result) {
                    case MCARD_ANSWER_A_BUTTON:
                    case MCARD_ANSWER_YES:
                        task->step = CARD_TASK_SHOW_FAILED;
                        return;
                    }
                } else {
                    switch (cardCheck.result) {
                    case MCARD_ANSWER_A_BUTTON:
                    case MCARD_ANSWER_YES:
                        task->step = CARD_TASK_SHOW_FAILED;
                        return;
                    }
                }
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    if (task->operation == MCARD_OPERATION_SAVE_CHALLENGE) {
                        task->step = CARD_TASK_STOP_PROBE;
                        task->result = MCARD_RESULT_RETRY;
                        return;
                    }
                    if (task->operation == MCARD_OPERATION_SAVE_OPTIONS) {
                        task->step = CARD_TASK_SHOW_FAILED;
                        task->result = MCARD_RESULT_RETRY;
                        return;
                    }
                    break;
                }
            }
        }
        break;
    case CARD_TASK_VALIDATE_SAVE:
        if ((u8)validateChallengeSave() != 0) {
            task->step = CARD_TASK_START_READ;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPY_SOURCE_INVALID, 0, 0);
        task->step = CARD_TASK_SHOW_FAILED;
        return;
    case CARD_TASK_SHOW_DONE:
        switch (task->dialogKind) {
        case MCARD_DIALOG_DELETE:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_DELETED, 0, 0);
            break;
        case MCARD_DIALOG_COPY:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_COPIED, 0, 0);
            break;
        default:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_SAVED, 0, 0);
            break;
        }
        setMemoryCardTimer(MCARD_WAIT_MESSAGE);
        g_System.resetAllowed = 1;
        task->step++;
        return;
    case CARD_TASK_WAIT_DONE:
        if ((u16)tickMemoryCardTimer() == 0 && ((SceneNode*)currentDrawingItem)->state != 0) {
            task->step++;
            return;
        }
        break;
    case CARD_TASK_STOP_PROBE:
        mcardStopProbe();
        task->step++;
        return;
    case CARD_TASK_FINISH:
        g_System.resetAllowed = 1;
        if (cardCheck.boxDone) {
            if (cardCheck.waitingMessageShown) {
                cardCheck.closeWaitingMessage = 1;
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CLOSE_WAITING, 0, 0);
            }
            parent = ((SceneNode*)currentDrawingItem)->parent;
            parent->state = task->result;
            text_freeAllBlocks();
            removeCurrentDrawingItem();
        }
        break;
    }
}
#endif

#if VERSION < VERSION_JP // nothing calls this
void unused_startLoadSaveSlotTask(u8 slot, u8 port, u8 chan, u8 async, u8 blockMask, u8 challengeSlot, u8 dialogKind) {
    SceneNode* item = (SceneNode*)insertSceneTask(unused_loadSaveSlotTask, 0x8000);

    item->step = 0;
    item->slot = slot;
    item->port = port;
    item->chan = chan;
    item->async = async;
    item->operation = MCARD_OPERATION_UNUSED_2;
    item->blockMask = blockMask;
    item->cardRemoved = 0;
    item->challengeSlot = challengeSlot;
    item->dialogKind = dialogKind;
    ((SceneNode*)currentDrawingItem)->state = 0;
}
#endif

void unused_loadSaveSlotTask(void) {
    SceneNode* task = (SceneNode*)currentDrawingItem;
    SceneNode* child;
    SceneNode* parent;

    switch (cardResultCode(mcardState.chan[task->chan].probeResult)) {
#if VERSION >= VERSION_JP // the demos do not count another device in the slot as a card here
    case MCARD_STATUS_WRONG_DEVICE:
#endif
    case MCARD_STATUS_READY:
        task->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        task->cardRemoved = 1;
        break;
    }
    switch (task->step) {
    case LOAD_SLOT_START:
        if (cardCheck.cardDeclined) {
            task->step = LOAD_SLOT_STOP_PROBE;
            task->result = MCARD_RESULT_DECLINED;
            return;
        }
        mcardStartProbe();
#if VERSION < VERSION_JP // the demos lock the reset while the card is in use
        g_System.resetAllowed = 0;
#endif
        task->step = LOAD_SLOT_BEGIN;
        return;
    case LOAD_SLOT_BEGIN:
        task->step = LOAD_SLOT_CHECK_CARD;
        return;
    case LOAD_SLOT_UNUSED_2:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            clearCardSerial(task->chan);
            task->step = LOAD_SLOT_CHECK_CARD;
            return;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            task->step = LOAD_SLOT_STOP_PROBE;
            task->result = MCARD_RESULT_GAVE_UP;
            return;
        }
        break;
    case LOAD_SLOT_CHECK_CARD:
        task->cardRemoved = 0;
        startCardCheck(task->slot, task->port, task->chan, task->operation, task->blockMask, task->dialogKind);
        task->step++;
        return;
    case LOAD_SLOT_WAIT_CHECK:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->cardRemoved = 0;
            switch (((SceneNode*)currentDrawingItem)->state) {
            case MCARD_RESULT_OK:
                rememberCardSerial(task->chan);
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SAVE_DATA, 0, 0);
                task->step = LOAD_SLOT_SHOW_ERROR;
                return;
            case MCARD_RESULT_SAVE_FOUND:
                rememberCardSerial(task->chan);
                task->step = LOAD_SLOT_SHOW_LOADING;
                return;
            case MCARD_RESULT_NOT_FIXED:
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOAD_FAILED, 0, 0);
                task->step = LOAD_SLOT_SHOW_ERROR;
                task->result = MCARD_RESULT_GAVE_UP;
                clearCardSerial(task->chan);
                return;
            case MCARD_RESULT_RETRY:
                task->step = LOAD_SLOT_STOP_PROBE;
                task->result = MCARD_RESULT_GAVE_UP;
                rememberCardSerial(task->chan);
                return;
            case MCARD_RESULT_OTHER_CARD:
                task->step = LOAD_SLOT_STOP_PROBE;
                task->result = MCARD_RESULT_GAVE_UP;
                return;
            case MCARD_RESULT_CARD_REMOVED:
                clearCardSerial(task->chan);
                task->step = LOAD_SLOT_SHOW_NO_CARD;
                return;
            }
        }
        break;
    case LOAD_SLOT_SHOW_NO_CARD:
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
        task->cardRemoved = 0;
        task->cardInserted = 0;
        clearCardSerial(task->chan);
        task->step++;
        return;
    case LOAD_SLOT_WAIT_NO_CARD:
        if (task->cardInserted) {
            if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = LOAD_SLOT_BEGIN;
                return;
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = LOAD_SLOT_STOP_PROBE;
            task->result = MCARD_RESULT_GAVE_UP;
            return;
        }
        break;
    case LOAD_SLOT_SHOW_LOADING:
        if (task->cardRemoved) {
            task->step = LOAD_SLOT_SHOW_NO_CARD;
            return;
        }
        mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOADING, 0, 0);
        setMemoryCardTimer(MCARD_WAIT_LOADING);
        task->step++;
        return;
    case LOAD_SLOT_START_READ:
        if ((u16)tickMemoryCardTimer() == 0) {
            child = (SceneNode*)insertSceneTask(readSaveTask, 0x8000);
            child->step = 0;
            child->slot = task->slot;
            child->port = task->port;
            child->chan = task->chan;
            child->async = task->async;
            child->operation = task->operation;
            child->cardRemoved = 0;
            child->challengeSlot = task->challengeSlot;
#if VERSION >= VERSION_JP // the demos always read the whole save
            child->blockMask = task->blockMask;
#endif
            ((SceneNode*)currentDrawingItem)->state = 0;
            task->step++;
            return;
        }
        break;
    case LOAD_SLOT_WAIT_READ:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_RESULT_OK:
            if ((task->blockMask & SAVE_BLOCK_CHALLENGE) && g_SaveImage.options.challengeSlotUsed[task->challengeSlot] == 0) {
                mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_NO_SAVE_DATA, 0, 0);
                task->step = LOAD_SLOT_EMPTY_SLOT;
                task->result = MCARD_RESULT_GAVE_UP;
                return;
            }
            applyLoadedSaveData(task->blockMask, task->challengeSlot);
            task->result = MCARD_RESULT_OK;
            task->step = LOAD_SLOT_DONE;
            return;
        case MCARD_RESULT_CARD_REMOVED:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOAD_FAILED, 0, 0);
            task->cardRemoved = 1;
            task->step = LOAD_SLOT_SHOW_ERROR;
            clearCardSerial(task->chan);
            return;
        case MCARD_RESULT_OTHER_CARD:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_OTHER_CARD, 0, 0);
            rememberCardSerial(task->chan);
            task->step = LOAD_SLOT_SHOW_ERROR;
            return;
        case MCARD_RESULT_FAILED:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOAD_FAILED, 0, 0);
            task->step = LOAD_SLOT_SHOW_ERROR;
            clearCardSerial(task->chan);
            return;
        case MCARD_RESULT_BAD_DATA:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_BAD_DATA, 0, 0);
            task->step = LOAD_SLOT_BAD_DATA_ANSWER;
            return;
        }
        break;
    case LOAD_SLOT_UNUSED_11:
#if VERSION >= VERSION_JP
        if (task->cardRemoved) {
            cardCheck.closeRequested = 1;
            task->step = LOAD_SLOT_SHOW_NO_CARD;
            clearCardSerial(task->chan);
            return;
        }
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            task->step = LOAD_SLOT_BEGIN;
            task->step = LOAD_SLOT_BEGIN;
            return;
        }
#else // the demos wait for the message to close, and for a card if it was taken out
        g_System.resetAllowed = 1;
        if (task->cardRemoved) {
            if (task->cardInserted) {
                if (((SceneNode*)currentDrawingItem)->state != 0) {
                    task->step = LOAD_SLOT_SHOW_NO_CARD;
                    clearCardSerial(task->chan);
                    return;
                }
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = LOAD_SLOT_BEGIN;
            return;
        }
#endif
        break;
    case LOAD_SLOT_SHOW_ERROR:
        task->cardInserted = 0;
        task->step++;
        return;
    case LOAD_SLOT_ERROR_ANSWER:
        if (task->cardRemoved) {
            if (task->cardInserted) {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    task->step = LOAD_SLOT_BEGIN;
                    clearCardSerial(task->chan);
                    return;
                }
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    task->step = LOAD_SLOT_STOP_PROBE;
                    task->result = MCARD_RESULT_GAVE_UP;
                    return;
                }
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                task->step = LOAD_SLOT_STOP_PROBE;
                task->result = MCARD_RESULT_GAVE_UP;
                return;
            }
        }
        break;
    case LOAD_SLOT_BAD_DATA_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_LOAD_FAILED, 0, 0);
            task->step = LOAD_SLOT_SHOW_ERROR;
            return;
        }
        break;
    case LOAD_SLOT_EMPTY_SLOT:
        task->cardInserted = 0;
        task->step = LOAD_SLOT_WAIT_EMPTY_SLOT;
    case LOAD_SLOT_WAIT_EMPTY_SLOT:
        if (task->cardRemoved) {
            if (task->cardInserted) {
                if (((SceneNode*)currentDrawingItem)->state != 0) {
                    task->step = LOAD_SLOT_BEGIN;
                    return;
                }
            } else if (((SceneNode*)currentDrawingItem)->state != 0) {
                task->step = LOAD_SLOT_STOP_PROBE;
                return;
            }
        } else if (((SceneNode*)currentDrawingItem)->state != 0) {
            task->step = LOAD_SLOT_STOP_PROBE;
            return;
        }
        break;
    case LOAD_SLOT_DONE:
        if ((u16)tickMemoryCardTimer() == 0) {
            task->step = LOAD_SLOT_STOP_PROBE;
            return;
        }
        break;
    case LOAD_SLOT_STOP_PROBE:
        mcardStopProbe();
        task->step++;
        return;
    case LOAD_SLOT_FINISH:
#if VERSION < VERSION_JP // the demos allow a reset again
        g_System.resetAllowed = 1;
#endif
        if (cardCheck.waitingMessageShown) {
            cardCheck.closeWaitingMessage = 1;
            mcardShowMessage(&cardCheck, task->slot, MCARD_MESSAGE_CLOSE_WAITING, 0, 0);
        }
        parent = ((SceneNode*)currentDrawingItem)->parent;
        parent->state = task->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}

void startMemoryCardCheck(void) {
    SceneNode* item = (SceneNode*)insertSceneTask(memoryCardCheckTask, 0x8000);

    item->step = 0;
    item->slot = 0;
    item->port = 0;
    item->chan = 0;
    item->async = 0;
    item->operation = MCARD_OPERATION_STARTUP;
    item->blockMask = SAVE_BLOCK_ALL;
    item->cardRemoved = 0;
    item->dialogKind = MCARD_DIALOG_SAVE;
    ((SceneNode*)currentDrawingItem)->state = 0;
#if VERSION < VERSION_JP // the demos ask again at every check
    cardCheck.cardDeclined = 0;
#endif
    cardSerials[1] = 0;
    cardSerials[0] = 0;
}

static inline u8 isSlotFlagValid(u8 flag) {
    BOOL known = FALSE;

    if (flag == 0 || flag == 1) {
        known = TRUE;
    }
    return known != FALSE;
}

static inline u8 isSaveImageValid(void) {
    SaveImage* save = &g_SaveImage;
    SaveChallengeSlot* block = save->challenge;
    s32 slot;
    s32 i;
    s32 j;

    for (slot = 0; slot < SAVE_CHALLENGE_SLOTS; slot++) {
        if ((isSlotFlagValid(g_SaveImage.options.challengeSlotUsed[slot]) & 1) == 0) {
            return 0;
        }
        if ((block[slot].state.fileCleared != 0 && block[slot].state.inProgress == 0) || block[slot].state.inProgress != 0) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                    if (block[slot].state.savedLineup[i].charID == block[slot].state.savedLineup[j].charID &&
                        i != j) {
                        return 0;
                    }
                }
            }
            if (block[slot].state.difficulty >= SAVE_CHALLENGE_DIFFICULTIES) {
                return 0;
            }
            if (block[slot].state.coins < 0 || block[slot].state.coins > SAVE_MAX_COINS) {
                return 0;
            }
        }
    }
    return 1;
}

void memoryCardCheckTask(void) {
    SceneNode* node = (SceneNode*)currentDrawingItem;
    SceneNode* newNode;
    s32 status;

    switch (mcardState.chan[node->chan].probeResult) {
    case CARD_RESULT_READY:
        status = MCARD_STATUS_READY;
        break;
    case CARD_RESULT_BUSY:
        status = MCARD_STATUS_BUSY;
        break;
    case CARD_RESULT_NOCARD:
        status = MCARD_STATUS_NO_CARD;
        break;
    case CARD_RESULT_WRONGDEVICE:
        status = MCARD_STATUS_WRONG_DEVICE;
        break;
    default:
        status = -1;
        break;
    }
    switch (status) {
#if VERSION >= VERSION_US
    case MCARD_STATUS_WRONG_DEVICE:
#endif
    case MCARD_STATUS_READY:
        node->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        node->cardRemoved = 1;
        break;
    }

    switch (node->step) {
    case STARTUP_CHECK_START:
#if VERSION >= VERSION_JP
        if (cardCheck.cardDeclined != 0) {
            node->step = STARTUP_CHECK_FINISH;
            node->result = MCARD_RESULT_DECLINED;
        } else if (cardCheck.startupCheckDone != 0) {
            node->step = STARTUP_CHECK_FINISH;
            node->result = MCARD_RESULT_OK;
        } else {
            mcardStartProbe();
#if VERSION >= VERSION_US
            g_System.resetAllowed = 1;
#endif
            node->step = STARTUP_CHECK_CHECK_CARD;
        }
#else // the demos always check
        mcardStartProbe();
        g_System.resetAllowed = 0;
        node->step = STARTUP_CHECK_CHECK_CARD;
#endif
        break;

    case STARTUP_CHECK_CHECK_CARD:
        node->cardRemoved = 0;
        startCardCheck(node->slot, node->port, node->chan, node->operation, node->blockMask, node->dialogKind);
        node->step++;
        break;

    case STARTUP_CHECK_WAIT_CHECK_CARD:
        if (currentDrawingItem->state != 0) {
            node->cardRemoved = 0;
            switch (currentDrawingItem->state) {
            case MCARD_RESULT_OK:
                cardSerials[node->chan] = mcardState.chan[node->chan].serialNo;
                node->step = STARTUP_CHECK_ASK_CREATE;
                break;
            case MCARD_RESULT_SAVE_FOUND:
                cardSerials[node->chan] = mcardState.chan[node->chan].serialNo;
                node->step = STARTUP_CHECK_SHOW_LOADING;
                break;
            case MCARD_RESULT_NOT_FIXED:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            case MCARD_RESULT_RETRY:
                cardSerials[node->chan] = 0;
                node->step = STARTUP_CHECK_CHECK_CARD;
                break;
            case MCARD_RESULT_FORMATTED:
                cardSerials[node->chan] = mcardState.chan[node->chan].serialNo;
                node->step = STARTUP_CHECK_ASK_CREATE;
                break;
            case MCARD_RESULT_OTHER_CARD:
                cardSerials[node->chan] = 0;
                node->step = STARTUP_CHECK_CHECK_CARD;
                break;
            case MCARD_RESULT_CARD_REMOVED:
#if VERSION >= VERSION_US
                cardCheck.boxDone = 1;
#endif
                node->step = STARTUP_CHECK_SHOW_NO_CARD;
                break;
            }
        }
        break;

    case STARTUP_CHECK_ASK_WITHOUT_SAVE:
        cardSerials[node->chan] = 0;
        node->result = MCARD_RESULT_NOT_FIXED;
        node->step++;
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_ASK_WITHOUT_SAVE, 0, 0);
        break;

    case STARTUP_CHECK_WITHOUT_SAVE_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            cardCheck.cardDeclined = 1;
            node->step = STARTUP_CHECK_STOP_PROBE;
            node->result = MCARD_RESULT_DECLINED;
            break;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            node->step = STARTUP_CHECK_CHECK_CARD;
            break;
        }
        break;

#if VERSION >= VERSION_US
    case STARTUP_CHECK_SHOW_NO_CARD:
        if (cardCheck.boxDone != 0) {
            cardSerials[node->chan] = 0;
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
            node->cardRemoved = 0;
            node->cardInserted = 0;
            node->step++;
        }
        break;

    case STARTUP_CHECK_NO_CARD_ANSWER:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
            node->step = STARTUP_CHECK_CHECK_CARD;
            cardSerials[node->chan] = 0;
            break;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
            break;
        }
        break;

    case STARTUP_CHECK_CHECK_SPACE:
        if ((tickMemoryCardTimer() & 0xFFFF) == 0) {
            mcardCheckSpace(node->chan, node->async, (s16)saveFileBlocks, saveFileName,
                            cardSerials[node->chan]);
            node->step++;
        }
        break;

#else
    case STARTUP_CHECK_SHOW_NO_CARD:
        cardSerials[node->chan] = 0;
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
        node->cardRemoved = 0;
        node->cardInserted = 0;
        node->step++;
        break;

    case STARTUP_CHECK_NO_CARD_ANSWER:
#if VERSION >= VERSION_JP
        if (node->cardInserted != 0) {
            if (node->cardRemoved != 0) {
                cardCheck.closeRequested = 1;
                node->step = STARTUP_CHECK_CHECK_CARD;
            } else {
                switch (cardCheck.result) {
                case MCARD_ANSWER_A_BUTTON:
                case MCARD_ANSWER_YES:
                    node->step = STARTUP_CHECK_CHECK_CARD;
                    cardSerials[node->chan] = 0;
                    break;
                }
            }
        } else if (node->cardRemoved != 0) {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
        } else {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_CHECK_CARD;
        }
#else // the demos leave the message open until it is answered
        if (node->cardInserted != 0) {
            if (cardCheck.result != 0) {
                node->step = STARTUP_CHECK_CHECK_CARD;
                cardSerials[node->chan] = 0;
            }
        } else if (cardCheck.result != 0) {
            node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
        }
#endif
        break;

    case STARTUP_CHECK_CHECK_SPACE:
        mcardCheckSpace(node->chan, node->async, (s16)saveFileBlocks, saveFileName, cardSerials[node->chan]);
        node->step++;
        break;

#endif
    case STARTUP_CHECK_WAIT_CHECK_SPACE:
        if (currentDrawingItem->state != 0) {
            switch (mcardState.status) {
            case MCARD_STATUS_NO_CARD:
            case MCARD_STATUS_FILE_EXISTS:
            case MCARD_STATUS_OTHER_CARD:
                node->step = STARTUP_CHECK_SHOW_NO_CARD;
                break;
            case MCARD_STATUS_NO_FREE_FILES:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_NO_FREE_FILES_QUIT, 0, 0);
                node->step = STARTUP_CHECK_NO_SPACE_ANSWER;
                break;
            case MCARD_STATUS_NO_SPACE:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_NO_SPACE_QUIT, 0, 0);
                node->step = STARTUP_CHECK_NO_SPACE_ANSWER;
                break;
            case MCARD_STATUS_READY:
                node->step = STARTUP_CHECK_CREATE_SAVE;
                break;
            default:
                node->step = STARTUP_CHECK_CHECK_CARD;
                cardSerials[node->chan] = 0;
                break;
            }
        }
        break;

    case STARTUP_CHECK_NO_SPACE_ANSWER:
#if VERSION >= VERSION_JP
        if (node->cardRemoved != 0) {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
#else // the demos wait for the message to close
        if (node->cardRemoved != 0) {
            if (currentDrawingItem->state != 0) {
                node->step = STARTUP_CHECK_SHOW_NO_CARD;
            }
        } else if (currentDrawingItem->state != 0) {
#endif
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                g_System.consoleMenuRequested = 1;
                node->step = STARTUP_CHECK_WAIT_RESET;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
        }
        break;

    case STARTUP_CHECK_WAIT_RESET:
        break;

    case STARTUP_CHECK_ASK_CREATE:
        if (node->cardRemoved != 0) {
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            node->step++;
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_ASK_CREATE_FILE, 0, 0);
        }
        break;

    case STARTUP_CHECK_CREATE_ANSWER:
        if (node->cardRemoved != 0) {
            cardCheck.unk09 = 1;
            if (currentDrawingItem->state != 0) {
#if VERSION >= VERSION_JP // the demos don't close the message themselves
                cardCheck.closeRequested = 1;
#endif
                cardCheck.unk09 = 0;
                node->step = STARTUP_CHECK_SHOW_NO_CARD;
            }
#if VERSION >= VERSION_JP
        } else if (node->cardInserted != 0) {
#else // the demos do not look for a card here
        } else {
#endif
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
#if VERSION >= VERSION_JP // the demos show no message here
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_CHECKING_CARD, 0, 0);
#endif
                node->step = STARTUP_CHECK_CHECK_SPACE;
                setMemoryCardTimer(0x32);
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
#if VERSION >= VERSION_JP // the demos do not look for a card here
        } else {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
#endif
        }
        break;

    case STARTUP_CHECK_CREATE_SAVE:
        if ((tickMemoryCardTimer() & 0xFFFF) == 0) {
#if VERSION >= VERSION_US
            g_System.resetAllowed = 0;
#endif
            initializeSaveFile();
            startCardSave(node->slot, node->port, node->chan, node->operation, node->blockMask);
            node->step++;
        }
        break;

    case STARTUP_CHECK_WAIT_CREATE_SAVE:
        if (currentDrawingItem->state != 0) {
            node->cardRemoved = 0;
            switch (currentDrawingItem->state) {
            case MCARD_RESULT_OK:
                node->step = STARTUP_CHECK_STOP_PROBE;
                node->result = MCARD_RESULT_OK;
                break;
#if VERSION >= VERSION_US
            case MCARD_RESULT_OTHER_CARD:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            case MCARD_RESULT_IO_ERROR:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_CREATE_FILE_IO_ERROR, 0, 0);
                node->step = STARTUP_CHECK_CREATE_FAILED_ANSWER;
                break;
            case MCARD_RESULT_FAILED:
            case MCARD_RESULT_UNUSED_3:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_CREATE_FILE_FAILED, 0, 0);
                node->step = STARTUP_CHECK_CREATE_FAILED_ANSWER;
                break;
#else
            case MCARD_RESULT_OTHER_CARD:
            case MCARD_RESULT_FAILED:
            case MCARD_RESULT_UNUSED_3:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
#endif
            case MCARD_RESULT_CARD_REMOVED:
                node->step = STARTUP_CHECK_SHOW_NO_CARD;
                break;
            }
#if VERSION >= VERSION_US
            g_System.resetAllowed = 1;
#endif
        }
        break;

#if VERSION >= VERSION_US
    case STARTUP_CHECK_CREATE_FAILED_ANSWER:
        if (node->cardRemoved != 0) {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = STARTUP_CHECK_CHECK_CARD;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
        }
        break;

#endif
    case STARTUP_CHECK_SHOW_LOADING:
        if (node->cardRemoved != 0) {
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            mcardShowMessage(&cardCheck, node->slot, (u8)((node->operation == MCARD_OPERATION_STARTUP) ? MCARD_MESSAGE_STARTUP_LOADING : MCARD_MESSAGE_LOADING), 0, 0);
            setMemoryCardTimer(0xB4);
            node->step++;
        }
        break;

    case STARTUP_CHECK_START_READ:
        if ((tickMemoryCardTimer() & 0xFFFF) == 0) {
            newNode = (SceneNode*)insertSceneTask(readSaveTask, 0x8000);
            newNode->step = 0;
            newNode->slot = node->slot;
            newNode->port = node->port;
            newNode->chan = node->chan;
            newNode->async = node->async;
            newNode->operation = node->operation;
            newNode->cardRemoved = 0;
            newNode->challengeSlot = node->challengeSlot;
#if VERSION >= VERSION_JP // the demos always read the whole save
            newNode->blockMask = node->blockMask;
#endif
            currentDrawingItem->state = 0;
            node->step++;
        }
        break;

    case STARTUP_CHECK_WAIT_READ:
        switch (currentDrawingItem->state) {
#if VERSION >= VERSION_US
        case MCARD_RESULT_OK:
            if (!isSaveImageValid()) {
                node->step = STARTUP_CHECK_ASK_DELETE;
            } else {
                applyLoadedSaveData(node->blockMask, SAVE_SLOT_ALL);
                node->step = STARTUP_CHECK_STOP_PROBE;
                node->result = MCARD_RESULT_OK;
            }
            break;
        case MCARD_RESULT_FAILED:
        case MCARD_RESULT_BAD_DATA:
            node->step = STARTUP_CHECK_ASK_DELETE;
            break;
        case MCARD_RESULT_IO_ERROR:
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_STARTUP_LOAD_FAILED, 0, 0);
            node->step = STARTUP_CHECK_READ_FAILED_ANSWER;
            break;
        case MCARD_RESULT_CARD_REMOVED:
            cardSerials[node->chan] = 0;
        case MCARD_RESULT_OTHER_CARD:
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_STARTUP_LOAD_FAILED, 0, 0);
            node->step = STARTUP_CHECK_READ_FAILED_ANSWER;
            break;
#else
        case MCARD_RESULT_OK:
            applyLoadedSaveData(node->blockMask, SAVE_SLOT_ALL);
            node->step = STARTUP_CHECK_STOP_PROBE;
            node->result = MCARD_RESULT_OK;
            break;
        case MCARD_RESULT_CARD_REMOVED:
            cardSerials[node->chan] = 0;
        case MCARD_RESULT_OTHER_CARD:
            node->step = STARTUP_CHECK_SHOW_READ_FAILED;
            break;
        case MCARD_RESULT_FAILED:
        case MCARD_RESULT_BAD_DATA:
            node->step = STARTUP_CHECK_ASK_DELETE;
            break;
#endif
        }
        node->cardInserted = 0;
        break;

    case STARTUP_CHECK_UNUSED_19:
        if (node->cardRemoved != 0) {
            if (currentDrawingItem->state != 0) {
                node->step = STARTUP_CHECK_CHECK_CARD;
                cardSerials[node->chan] = 0;
            }
        } else {
            if (currentDrawingItem->state != 0) {
                node->step = STARTUP_CHECK_CHECK_CARD;
                cardSerials[node->chan] = 0;
            }
        }
        break;

    case STARTUP_CHECK_ASK_DELETE:
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_ASK_DELETE_BAD_FILE, 0, 0);
        node->step = STARTUP_CHECK_DELETE_ANSWER;
    case STARTUP_CHECK_DELETE_ANSWER:
        if (node->cardRemoved != 0) {
#if VERSION >= VERSION_JP // the demos don't close the message themselves
            cardCheck.closeRequested = 1;
#endif
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = STARTUP_CHECK_SHOW_DELETING;
#if VERSION < VERSION_JP // the demos do not react to "no"
                setMemoryCardTimer(0x32);
                break;
#else
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
#endif
            }
        }
        break;

    case STARTUP_CHECK_SHOW_DELETING:
        if (cardCheck.boxDone != 0) {
            if (node->cardRemoved != 0) {
                node->step = STARTUP_CHECK_SHOW_NO_CARD;
            } else {
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_DELETING_BAD_FILE, 0, 0);
                node->step = STARTUP_CHECK_WAIT_DELETING;
            }
        }
        break;

    case STARTUP_CHECK_WAIT_DELETING:
        if (node->cardRemoved != 0) {
#if VERSION >= VERSION_JP // the demos don't close the message themselves
            cardCheck.closeRequested = 1;
#endif
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = STARTUP_CHECK_START_DELETE;
                setMemoryCardTimer(0x32);
                break;
            }
        }
        break;

    case STARTUP_CHECK_START_DELETE:
        if (node->cardRemoved != 0) {
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            mcardDelete(node->chan, node->async, cardSerials[node->chan]);
            node->step = STARTUP_CHECK_WAIT_DELETE;
        }
        break;

    case STARTUP_CHECK_WAIT_DELETE:
        if (currentDrawingItem->state != 0 && cardCheck.boxDone != 0) {
            node->step = STARTUP_CHECK_CREATE_SAVE;
        }
        break;

#if VERSION <= VERSION_JP
    case STARTUP_CHECK_SHOW_READ_FAILED:
        mcardShowMessage(&cardCheck, node->slot, (u8)((node->operation == MCARD_OPERATION_STARTUP) ? MCARD_MESSAGE_STARTUP_LOAD_FAILED : MCARD_MESSAGE_NO_SAVE_DATA), 0, 0);
        node->step = STARTUP_CHECK_READ_FAILED_ANSWER;
        break;

#endif
#if VERSION >= VERSION_JP // the demos lack these steps
    case STARTUP_CHECK_UNUSED_26:
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_UNUSED_57, 0, 0);
        node->step = STARTUP_CHECK_UNUSED_27;
        break;

    case STARTUP_CHECK_UNUSED_27:
        if (node->cardRemoved != 0) {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_UNUSED_58, 0, 0);
                setMemoryCardTimer(0x64);
                node->step = STARTUP_CHECK_UNUSED_28;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
        }
        break;

    case STARTUP_CHECK_UNUSED_28:
        if ((tickMemoryCardTimer() & 0xFFFF) == 0) {
            newNode = (SceneNode*)insertSceneTask(memoryCardTask, 0x8000);
            newNode->step = 0;
            newNode->slot = 0;
            newNode->port = 0;
            newNode->chan = 0;
            newNode->async = 0;
            newNode->_19 = 1;
            newNode->operation = MCARD_OPERATION_SAVE_CHALLENGE;
            newNode->blockMask = SAVE_BLOCK_ALL;
            newNode->cardRemoved = 0;
            newNode->challengeSlot = SAVE_SLOT_ALL;
            newNode->dialogKind = MCARD_DIALOG_STARTUP;
            cardSerials[0] = 0;
            newNode->_1F = 2;
            currentDrawingItem->state = 0;
            node->step = STARTUP_CHECK_UNUSED_29;
        }
        break;

    case STARTUP_CHECK_UNUSED_29:
        if (currentDrawingItem->state != 0) {
            switch (currentDrawingItem->state) {
            case MCARD_RESULT_OK:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_UNUSED_59, 0, 0);
                node->step = STARTUP_CHECK_UNUSED_30;
                break;
            default:
                mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_UNUSED_60, 0, 0);
                node->step = STARTUP_CHECK_UNUSED_31;
                break;
            }
        }
        break;

    case STARTUP_CHECK_UNUSED_30:
        if (node->cardRemoved != 0) {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->result = MCARD_RESULT_OK;
                node->step = STARTUP_CHECK_FINISH;
                break;
            }
        }
        break;

    case STARTUP_CHECK_UNUSED_31:
        if (node->cardRemoved != 0) {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
        }
        break;

#endif
#if VERSION >= VERSION_US
    case STARTUP_CHECK_READ_FAILED_ANSWER:
        if (node->cardRemoved != 0) {
            cardCheck.closeRequested = 1;
            node->step = STARTUP_CHECK_SHOW_NO_CARD;
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = STARTUP_CHECK_CHECK_CARD;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                break;
            }
        }
        break;

#else
    case STARTUP_CHECK_READ_FAILED_ANSWER:
        if (cardCheck.boxDone != 0) {
            if (node->cardRemoved != 0) {
                if (node->cardInserted != 0) {
                    if (currentDrawingItem->state != 0) {
                        node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                    }
                } else {
                    if (currentDrawingItem->state != 0) {
                        node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                    }
                }
            } else {
                if (currentDrawingItem->state != 0) {
                    node->step = STARTUP_CHECK_ASK_WITHOUT_SAVE;
                }
            }
        }
        break;

#endif
    case STARTUP_CHECK_STOP_PROBE:
        mcardClaimMessageBox(&cardCheck);
        mcardStopProbe();
        node->step++;
        break;

    case STARTUP_CHECK_FINISH:
#if VERSION < VERSION_JP // the demos allow a reset again
        g_System.resetAllowed = 1;
#endif
        if (cardCheck.waitingMessageShown != 0) {
            cardCheck.closeWaitingMessage = 1;
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_CLOSE_WAITING, 0, 0);
        }
        ((SceneNode*)currentDrawingItem)->parent->state = node->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}

void checkCardTask(void) {
    SceneNode* node = (SceneNode*)currentDrawingItem;
    SceneNode* newNode;
    s32 probe;
    s32 status;
    u8 msg = MCARD_MESSAGE_CHECKING_CARD;
    u8 savedSlot;
    u8 saved16;
    u8 savedChan;
    u8 saved18;
    u8 saved1A;

    probe = mcardState.chan[node->chan].probeResult;
    switch (probe) {
    case CARD_RESULT_READY:
        status = MCARD_STATUS_READY;
        break;
    case CARD_RESULT_BUSY:
        status = MCARD_STATUS_BUSY;
        break;
    case CARD_RESULT_NOCARD:
        status = MCARD_STATUS_NO_CARD;
        break;
    case CARD_RESULT_WRONGDEVICE:
        status = MCARD_STATUS_WRONG_DEVICE;
        break;
    default:
        status = -1;
        break;
    }
    switch (status) {
#if VERSION >= VERSION_US
    case MCARD_STATUS_WRONG_DEVICE:
#endif
    case MCARD_STATUS_READY:
        node->cardInserted = 1;
        break;
    case MCARD_STATUS_NO_CARD:
        node->cardRemoved = 1;
        break;
    }

    switch (node->step) {
    case CHECK_CARD_SHOW_CHECKING:
        node->cardRemoved = 0;
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_CHECKING_CARD, 0, 0);
        setMemoryCardTimer(0x64);
        node->step++;
        break;
    case CHECK_CARD_WAIT_CHECKING:
        if ((u16)tickMemoryCardTimer() == 0) {
            node->step++;
        }
        break;
    case CHECK_CARD_CHECK_REMOVED:
        if (node->cardRemoved) {
            node->step = CHECK_CARD_CARD_REMOVED;
        } else {
            node->step = CHECK_CARD_CHECK_FILE;
        }
        break;
    case CHECK_CARD_CARD_REMOVED:
#if VERSION < VERSION_JP // the demos show the message here, not in the task that asked for the check
        g_System.resetAllowed = 1;
        mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_NO_CARD, 0, 0);
#endif
        node->cardRemoved = 0;
        node->cardInserted = 0;
        node->step++;
        break;
    case CHECK_CARD_REPORT_REMOVED:
        if (node->cardInserted) {
#if VERSION < VERSION_JP // the demos close the message that they showed
            cardCheck.closeRequested = 1;
#endif
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_RETRY;
#if VERSION >= VERSION_JP // the demos wait for the player to close the message
        } else {
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_CARD_REMOVED;
        }
#else
        } else if (cardCheck.boxDone) {
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_NOT_FIXED;
        }
#endif
        break;
    case CHECK_CARD_CHECK_FILE:
        node->cardRemoved = 0;
#if VERSION >= VERSION_US
        mcardCheckFile(node->chan, node->async, saveFileName, cardSerials[node->chan], node->operation ? FALSE : TRUE);
#else
        mcardCheckFile(node->chan, node->async, saveFileName, cardSerials[node->chan]);
#endif
        node->step++;
        break;
    case CHECK_CARD_WAIT_CHECK_FILE:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            if (node->cardRemoved) {
                node->step = CHECK_CARD_CARD_REMOVED;
            } else {
                switch (mcardState.status) {
                case MCARD_STATUS_NO_CARD:
                    node->step = CHECK_CARD_CARD_REMOVED;
                    break;
                case MCARD_STATUS_OTHER_CARD:
                    node->step = CHECK_CARD_SHOW_ERROR;
                    break;
                case MCARD_STATUS_BROKEN:
                    if (node->operation != MCARD_OPERATION_STARTUP) {
                        node->step = CHECK_CARD_SHOW_ERROR;
                    } else {
                        node->step = CHECK_CARD_ASK_FORMAT_BROKEN;
                    }
                    break;
                case MCARD_STATUS_WRONG_ENCODING:
                    if (node->operation != MCARD_OPERATION_STARTUP) {
                        node->step = CHECK_CARD_SHOW_ERROR;
                    } else {
                        node->step = CHECK_CARD_ASK_FORMAT_ENCODING;
                    }
                    break;
                case MCARD_STATUS_IO_ERROR:
                case MCARD_STATUS_WRONG_DEVICE:
                case MCARD_STATUS_WRONG_SECTOR_SIZE:
                    node->step = CHECK_CARD_SHOW_ERROR;
                    break;
                case MCARD_STATUS_FILE_EXISTS:
                    node->step = CHECK_CARD_FINISH;
                    node->result = MCARD_RESULT_SAVE_FOUND;
                    break;
                case MCARD_STATUS_READY:
                    node->step = CHECK_CARD_FINISH;
                    node->result = MCARD_RESULT_OK;
                    break;
                }
            }
        }
        break;
    case CHECK_CARD_SHOW_ERROR:
        switch (mcardState.status) {
        case MCARD_STATUS_BROKEN:
#if VERSION >= VERSION_US
            msg = (u8)(node->operation == MCARD_OPERATION_STARTUP ? MCARD_MESSAGE_ASK_FORMAT_BROKEN : MCARD_MESSAGE_BROKEN);
#else
            if (node->operation == MCARD_OPERATION_STARTUP) {
                msg = MCARD_MESSAGE_ASK_FORMAT_BROKEN;
            } else {
                msg = MCARD_MESSAGE_BROKEN;
            }
#endif
            break;
        case MCARD_STATUS_WRONG_ENCODING:
#if VERSION >= VERSION_US
            msg = (u8)(node->operation == MCARD_OPERATION_STARTUP ? MCARD_MESSAGE_ASK_FORMAT_ENCODING : MCARD_MESSAGE_WRONG_ENCODING);
#else
            if (node->operation == MCARD_OPERATION_STARTUP) {
                msg = MCARD_MESSAGE_ASK_FORMAT_ENCODING;
            } else {
                msg = MCARD_MESSAGE_WRONG_ENCODING;
            }
#endif
            break;
        case MCARD_STATUS_IO_ERROR:
            msg = MCARD_MESSAGE_IO_ERROR;
            break;
        case MCARD_STATUS_WRONG_DEVICE:
            msg = MCARD_MESSAGE_WRONG_DEVICE;
            break;
        case MCARD_STATUS_WRONG_SECTOR_SIZE:
            msg = MCARD_MESSAGE_WRONG_SECTOR_SIZE;
            break;
        case MCARD_STATUS_OTHER_CARD:
            if (node->dialogKind == MCARD_DIALOG_DELETE) {
                msg = MCARD_MESSAGE_DELETE_OTHER_CARD;
            } else if (node->dialogKind == MCARD_DIALOG_COPY) {
                msg = MCARD_MESSAGE_COPY_OTHER_CARD;
            } else if (node->operation == MCARD_OPERATION_UNUSED_2) {
                msg = MCARD_MESSAGE_LOAD_OTHER_CARD;
            } else {
                msg = MCARD_MESSAGE_OTHER_CARD;
            }
            break;
        }
        mcardShowMessage(&cardCheck, node->slot, msg, 0, 0);
        setMemoryCardTimer(0x64);
        node->step++;
        break;
    case CHECK_CARD_ERROR_ANSWER:
        if ((u16)tickMemoryCardTimer() != 0) {
            break;
        }
        if (node->cardRemoved) {
#if VERSION >= VERSION_JP
            cardCheck.closeRequested = 1;
            node->step = CHECK_CARD_CARD_REMOVED;
#else // the demos wait for the message to close
            if (((SceneNode*)currentDrawingItem)->state != 0) {
                node->step = CHECK_CARD_CARD_REMOVED;
            }
#endif
#if VERSION >= VERSION_US
        } else if (cardCheck.msgId == MCARD_MESSAGE_ASK_FORMAT_ENCODING || cardCheck.msgId == MCARD_MESSAGE_ASK_FORMAT_BROKEN) {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = CHECK_CARD_START_FORMAT;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = CHECK_CARD_FINISH;
                node->result = MCARD_RESULT_NOT_FIXED;
                break;
            }
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = CHECK_CARD_SHOW_CHECKING;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = CHECK_CARD_FINISH;
                if (node->operation == MCARD_OPERATION_STARTUP) {
                    node->result = MCARD_RESULT_NOT_FIXED;
                } else {
                    node->result = MCARD_RESULT_DECLINED;
                }
                break;
            }
        }
        break;
#else
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
#if VERSION < VERSION_JP // the demos wait for the message to close
                if (((SceneNode*)currentDrawingItem)->state == 0) {
                    break;
                }
#endif
                if (mcardState.status == MCARD_STATUS_OTHER_CARD) {
                    node->result = MCARD_RESULT_OTHER_CARD;
                } else {
                    node->result = MCARD_RESULT_NOT_FIXED;
                }
                node->step = CHECK_CARD_FINISH;
                break;
            }
        }
        break;
#endif
    case CHECK_CARD_ASK_FORMAT_ENCODING:
        if (node->cardRemoved) {
            node->step = CHECK_CARD_CARD_REMOVED;
        } else {
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_ASK_FORMAT_ENCODING, 1, 0);
            node->step = CHECK_CARD_FORMAT_ANSWER;
        }
        break;
    case CHECK_CARD_ASK_FORMAT_BROKEN:
        if (node->cardRemoved) {
            node->step = CHECK_CARD_CARD_REMOVED;
        } else {
            mcardShowMessage(&cardCheck, node->slot, MCARD_MESSAGE_ASK_FORMAT_BROKEN, 1, 0);
            node->step = CHECK_CARD_FORMAT_ANSWER;
        }
        break;
    case CHECK_CARD_FORMAT_ANSWER:
        if (node->cardRemoved) {
#if VERSION >= VERSION_JP
            cardCheck.closeRequested = 1;
            node->step = CHECK_CARD_CARD_REMOVED;
#else // the demos wait for an answer
            if (cardCheck.result != 0) {
                node->step = CHECK_CARD_CARD_REMOVED;
            }
#endif
        } else {
            switch (cardCheck.result) {
            case MCARD_ANSWER_A_BUTTON:
            case MCARD_ANSWER_YES:
                node->step = CHECK_CARD_START_FORMAT;
                break;
            case MCARD_ANSWER_UNUSED_3:
            case MCARD_ANSWER_NO:
                node->step = CHECK_CARD_FINISH;
                node->result = MCARD_RESULT_NOT_FIXED;
                break;
            }
        }
        break;
    case CHECK_CARD_START_FORMAT:
        saved1A = node->operation;
        saved18 = node->async;
        savedChan = node->chan;
        saved16 = node->port;
        savedSlot = node->slot;
        newNode = (SceneNode*)insertSceneTask(mcardFormatScene, 0x8000);
        newNode->step = 0;
        newNode->slot = savedSlot;
        newNode->port = saved16;
        newNode->chan = savedChan;
        newNode->async = saved18;
        newNode->operation = saved1A;
        newNode->cardRemoved = 0;
        ((SceneNode*)currentDrawingItem)->state = 0;
        node->step++;
        break;
    case CHECK_CARD_WAIT_FORMAT:
        switch (((SceneNode*)currentDrawingItem)->state) {
        case MCARD_RESULT_OK:
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_FORMATTED;
            break;
        case MCARD_RESULT_FAILED:
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_NOT_FIXED;
            break;
        case MCARD_RESULT_OTHER_CARD:
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_RETRY;
            break;
        case MCARD_RESULT_IO_ERROR:
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_NOT_FIXED;
            break;
        case MCARD_RESULT_CARD_REMOVED:
            node->step = CHECK_CARD_FINISH;
            node->result = MCARD_RESULT_NOT_FIXED;
            break;
#if VERSION >= VERSION_US
        case MCARD_RESULT_RETRY:
            node->step = CHECK_CARD_SHOW_CHECKING;
            node->result = MCARD_RESULT_RETRY;
            break;
#endif
        }
        break;
    case CHECK_CARD_FINISH:
        ((SceneNode*)currentDrawingItem)->parent->state = node->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}

#if VERSION >= VERSION_JP // the demos' save has no block headers
static inline u32 saveSizeErrors(SaveImage* save, u32 flags, s32 block) {
    s32 mask = saveBlockMask(flags, block);
    u32 bad = 0;
    s32 i;

    for (i = 0; i < 1 + SAVE_CHALLENGE_SLOTS; i++) {
        if (mask & (1 << i)) {
            if (i == 0) {
                if (save->header.size != sizeof(SaveBlockHeader) + sizeof(SaveOptions)) {
                    bad |= 1 << i;
                }
            } else if (((SaveBlockHeader*)&save->challenge[i - 1])->size !=
                       sizeof(SaveChallengeSlot)) {
                bad |= 1 << i;
            }
        }
    }
    return bad;
}
#endif

void readSaveTask(void) {
    SceneNode* task = (SceneNode*)currentDrawingItem;
#if VERSION >= VERSION_JP // the demos pass the values one by one
    McardRequest req;
#endif
    u64* slot;
    SceneNode* parent;

    switch (cardResultCode(mcardState.chan[task->chan].probeResult)) {
    case MCARD_STATUS_NO_CARD:
#if VERSION >= VERSION_US
    case MCARD_STATUS_WRONG_DEVICE:
#endif
        task->cardRemoved = 1;
        break;
    }
    switch (task->step) {
    case READ_SAVE_START_LOAD:
        task->cardRemoved = 0;
#if VERSION >= VERSION_JP // the demos pass the values one by one
        req.chan = task->chan;
        req.async = task->async;
        req.buffer = &g_SaveImage;
        req.size = sizeof(g_SaveImage);
        req.fileName = saveFileName;
        req.attr = 0;
        req.callback = checkSaveDataCrc;
        req.callbackArg = saveBlockMask(task->blockMask, task->challengeSlot);
        req.flags = 1;
        slot = &cardSerials[task->chan];
        mcardLoad(&req, *slot);
#else
        slot = &cardSerials[task->chan];
        mcardLoad(task->chan, task->async, &g_SaveImage, sizeof(g_SaveImage), saveFileName, *slot);
#endif
        task->step++;
        return;
    case READ_SAVE_WAIT_LOAD:
        if (((SceneNode*)currentDrawingItem)->state != 0) {
            if (task->cardRemoved) {
                task->result = MCARD_RESULT_CARD_REMOVED;
            } else {
                switch (mcardState.status) {
                case MCARD_STATUS_READY:
#if VERSION >= VERSION_JP
                    if (saveSizeErrors(&g_SaveImage, task->blockMask, task->challengeSlot) == 0) {
#else // the demos check only the noted size
                    if (g_SaveImage.dataBytes == OFFSET_OF(SaveImage, padding)) {
#endif
                        task->result = MCARD_RESULT_OK;
                    } else {
                        task->result = MCARD_RESULT_BAD_DATA;
                    }
                    break;
                case MCARD_STATUS_NO_CARD:
                    task->result = MCARD_RESULT_CARD_REMOVED;
                    break;
                case MCARD_STATUS_OTHER_CARD:
                    task->result = MCARD_RESULT_OTHER_CARD;
                    break;
                case MCARD_STATUS_BAD_DATA:
                    task->result = MCARD_RESULT_BAD_DATA;
                    break;
#if VERSION >= VERSION_US
                case MCARD_STATUS_IO_ERROR:
                    task->result = MCARD_RESULT_IO_ERROR;
                    break;
#else
                case MCARD_STATUS_IO_ERROR:
#endif
                default:
                    task->result = MCARD_RESULT_FAILED;
                    break;
                }
            }
            task->step = READ_SAVE_FINISH;
        }
        return;
    case READ_SAVE_FINISH:
        parent = ((SceneNode*)currentDrawingItem)->parent;
        parent->state = task->result;
        text_freeAllBlocks();
        removeCurrentDrawingItem();
        break;
    }
}

SaveImage g_SaveImage;
u64 cardSerials[4];
#if VERSION >= VERSION_JP // the demos keep no copy of the save image in ARAM
ARQRequest saveBackupRequest;
#endif
