#ifndef __MCARD_MCARD_MESSAGE_BOX_H_
#define __MCARD_MCARD_MESSAGE_BOX_H_

#include "mssbTypes.h"

/* How a message box was answered. */
typedef enum _MCARD_ANSWER {
    MCARD_ANSWER_NONE,      // still open, or closed by closeRequested
    MCARD_ANSWER_A_BUTTON,  // the box without choices
    MCARD_ANSWER_YES,       // also the answer of an OK box
    MCARD_ANSWER_UNUSED_3,  // mcard_scene.c treats it like NO, challenge_save_select.c groups it with YES; nothing stores it
    MCARD_ANSWER_NO,
} MCARD_ANSWER;

/* Index into mcardMessageBoxEntries. Named from where the code shows them; the ids left out are
 * not shown by any code. */
typedef enum _MCARD_MESSAGE {
    MCARD_MESSAGE_CHECKING_CARD,
    MCARD_MESSAGE_NO_CARD,
    MCARD_MESSAGE_ASK_WITHOUT_SAVE, // startup
    MCARD_MESSAGE_ASK_FORMAT_ENCODING = 5, // the card has the other region's text encoding
    MCARD_MESSAGE_ASK_FORMAT_BROKEN,
    MCARD_MESSAGE_FORMATTING = 8,
    MCARD_MESSAGE_FORMAT_IO_ERROR,
    MCARD_MESSAGE_FORMAT_FAILED,
    MCARD_MESSAGE_ASK_CREATE_FILE,
    MCARD_MESSAGE_CREATING_FILE,
    MCARD_MESSAGE_NO_SPACE_QUIT = 14, // yes opens the console's memory card menu
    MCARD_MESSAGE_NO_FREE_FILES_QUIT,
    MCARD_MESSAGE_STARTUP_LOADING,
    MCARD_MESSAGE_STARTUP_LOAD_FAILED,
    MCARD_MESSAGE_ASK_KEEP_OPTIONS_UNSAVED,
    MCARD_MESSAGE_OTHER_CARD,
    MCARD_MESSAGE_WRONG_ENCODING,
    MCARD_MESSAGE_BROKEN,
    MCARD_MESSAGE_SAVING,
    MCARD_MESSAGE_SAVE_FAILED,
    MCARD_MESSAGE_SAVED,
    MCARD_MESSAGE_ASK_SAVE = 27,
    MCARD_MESSAGE_ASK_CONTINUE_UNSAVED, // Challenge menu
    MCARD_MESSAGE_ASK_SKIP_SAVE,
    MCARD_MESSAGE_NO_SAVE_DATA, // no save file, or an empty Challenge slot
    MCARD_MESSAGE_LOAD_OTHER_CARD = 32, // MCARD_OPERATION_UNUSED_2
    MCARD_MESSAGE_LOAD_FAILED,
    MCARD_MESSAGE_LOADING,
    MCARD_MESSAGE_ASK_QUIT_UNSAVED = 36, // Challenge menu
    MCARD_MESSAGE_BAD_DATA,
    MCARD_MESSAGE_ASK_DELETE_BAD_FILE = 39,
    MCARD_MESSAGE_DELETING_BAD_FILE,
    MCARD_MESSAGE_ASK_OVERWRITE_SLOT, // copy
    MCARD_MESSAGE_COPY_OTHER_CARD,
    MCARD_MESSAGE_COPY_FAILED,
    MCARD_MESSAGE_COPYING,
    MCARD_MESSAGE_COPIED,
    MCARD_MESSAGE_ASK_DELETE_SLOT,
    MCARD_MESSAGE_CONFIRM_DELETE_SLOT,
    MCARD_MESSAGE_DELETE_FAILED,
    MCARD_MESSAGE_DELETE_OTHER_CARD,
    MCARD_MESSAGE_DELETING,
    MCARD_MESSAGE_DELETED,
    MCARD_MESSAGE_ASK_SAVE_AFTER_ENDING, // Challenge menu
    MCARD_MESSAGE_ASK_QUIT_AFTER_ENDING,
    MCARD_MESSAGE_COPY_SOURCE_INVALID,
    MCARD_MESSAGE_STRONG_FIRST_EMPTY, // starting over from a cleared Challenge slot
    MCARD_MESSAGE_STRONG_FIRST_IN_PROGRESS,
    MCARD_MESSAGE_UNUSED_57, // 57 to 60 are for the unused steps of memoryCardCheckTask
    MCARD_MESSAGE_UNUSED_58,
    MCARD_MESSAGE_UNUSED_59,
    MCARD_MESSAGE_UNUSED_60,
    MCARD_MESSAGE_NO_SAVE_FILE = 62, // a file is created next
    MCARD_MESSAGE_NO_SPACE,
    MCARD_MESSAGE_NO_FREE_FILES,
    MCARD_MESSAGE_WRONG_DEVICE = US_JP(65, 3),
    MCARD_MESSAGE_IO_ERROR = US_JP(66, 4),
    MCARD_MESSAGE_WRONG_SECTOR_SIZE = US_JP(67, 7),
    MCARD_MESSAGE_CREATE_FILE_FAILED = US_JP(68, 13),
    MCARD_MESSAGE_CREATE_FILE_IO_ERROR = US_JP(69, 61),
#if VERSION >= VERSION_US
    MCARD_MESSAGE_SAVE_IO_ERROR = 70,
    MCARD_MESSAGE_COPY_IO_ERROR,
    MCARD_MESSAGE_DELETE_IO_ERROR,
    MCARD_MESSAGE_ASK_PROGRESSIVE = 74,
    MCARD_MESSAGE_PROGRESSIVE_ON,
    MCARD_MESSAGE_PROGRESSIVE_OFF,
#endif
    MCARD_MESSAGE_CLOSE_WAITING = US_JP_DEMO(77, 69, 61), // same text as 0, used to close the waiting message
} MCARD_MESSAGE;

/* MessageBoxOwner.menuContext: what the Challenge save menu is doing. It decides whether
 * memoryCardTask asks first (SAVE, SAVE_AND_QUIT) and which MCARD_RESULT a "no" ends with. */
typedef enum _MCARD_CONTEXT {
    MCARD_CONTEXT_NONE,          // also the options screen and saves the player picks a file for
    MCARD_CONTEXT_SAVE,          // save, then go back to the Challenge map
    MCARD_CONTEXT_AFTER_ENDING,  // the menu has already asked with message 52
    MCARD_CONTEXT_SAVE_AND_QUIT,
    MCARD_CONTEXT_DELETE,
    MCARD_CONTEXT_COPY,
} MCARD_CONTEXT;

/* MessageBoxOwner.boxState. mcardClaimMessageBox claims a free owner, so no box can open on it until a message is shown. */
typedef enum _MCARD_BOX_STATE {
    MCARD_BOX_STATE_FREE,
    MCARD_BOX_STATE_OPEN,    // set by mcardShowMessage; no code path sets the owner back to FREE
    MCARD_BOX_STATE_CLAIMED,
} MCARD_BOX_STATE;

/* The object a message box is opened for (cardCheck, or a menu's own copy);
 * only the fields this unit touches are named. */
typedef struct MessageBoxOwner {
    /* 0x00 */ E(u8, BOOL) startupCheckDone; // the title screen has checked the card
    /* 0x01 */ u8 _01[2];
    /* 0x03 */ u8 port;         // controller port that answers the box
    /* 0x04 */ u8 unk04;
    /* 0x05 */ u8 _05[4];
    /* 0x09 */ u8 unk09;
    /* 0x0A */ u8 _0A[0x3E - 0x0A];
    /* 0x3E */ E(u8, MCARD_BOX_STATE) boxState;
    /* 0x3F */ E(u8, MCARD_MESSAGE) msgId;
    /* 0x40 */ u8 cardSlot;
    /* 0x41 */ u8 callerCursor;
    /* 0x42 */ u8 _42[2];
    /* 0x44 */ u8 boxDone;
    /* 0x45 */ E(u8, MCARD_ANSWER) result;
    /* 0x46 */ u8 closeRequested;
    /* 0x47 */ u8 cardDeclined;
    /* 0x48 */ u8 closeWaitingMessage;
    /* 0x49 */ u8 waitingMessageShown;        // a style-10 message is on screen
    /* 0x4A */ u16 waitingMessageTextId;       // its text id
    /* 0x4C */ u8 style;        // copy of the open entry for the box task
    /* 0x4D */ u8 textBank;
#if VERSION >= VERSION_JP // the demos have no choice of the first answer
    /* 0x4E */ u8 initialCursor;
    /* 0x4F */ u8 altChoiceElement;
#endif
    /* 0x50 */ u16 textId;
    /* 0x52 */ E(u8, MCARD_CONTEXT) menuContext;
    /* 0x53 */ u8 _53;
#if VERSION >= VERSION_JP // the demos do not note bad blocks here
    /* 0x54 */ u32 badBlocks;   // bit 0 for options, bits 1 to 3 for Challenge slots
#endif
#if VERSION >= VERSION_US
    /* 0x58 */ u8 _58[4];
#endif
} MessageBoxOwner; // size 0x5C, 0x58 in JP, 0x54 in the demos

extern MessageBoxOwner cardCheck;

BOOL mcardClaimMessageBox(MessageBoxOwner* owner);
BOOL mcardShowMessage(MessageBoxOwner* owner, u8 cardSlot, u8 msgId, s8 cursor, u8 textBank);

#endif // !__MCARD_MCARD_MESSAGE_BOX_H_
