#include "main/mcard/mcard_message_box.h"
#include "main/sound/sound_ids.h"
#include "main/system/scene_task_list.h"
#include "main/frontend/character_select.h"
#include "menus/system/menu_boot.h"
#include "musyx/musyx.h"
#include "game/math/vec_math.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/system/system_state.h"
#include "main/sound/sound_setup.h"
#include "main/mcard/save.h"
#include "main/text/text.h"

// 0x8004A328-0x8004ABD8: the memory-card message box, with its .data table
// (docs/splits.md, 2026-12-04 round 3).

/* Frames a box waits before it opens or closes: a short wait, and a longer one after a forced close. */
#define MCARD_BOX_SHORT_DELAY 15
#define MCARD_BOX_LONG_DELAY 100
/* The style of a waiting message, a box with no buttons that stays until it is closed. */
#define MESSAGE_BOX_STYLE_WAITING US_JP(10, 9)

/* Which task runs the box. */
typedef enum _MESSAGE_BOX_TYPE {
    MESSAGE_BOX_TYPE_BUTTON,
    MESSAGE_BOX_TYPE_YES_NO,
#if VERSION >= VERSION_EU
    MESSAGE_BOX_TYPE_VIDEO_RATE, // yes or no with other artwork, and the caller picks where the cursor starts
#endif
    MESSAGE_BOX_TYPE_OK,
    MESSAGE_BOX_TYPE_WAITING,
} MESSAGE_BOX_TYPE;

/* One message: its text, the kind of box (selects the task) and how it is drawn. */
typedef struct MessageBoxEntry {
    /* 0x00 */ u16 textId;
    /* 0x02 */ E(u8, MESSAGE_BOX_TYPE) type;
    /* 0x03 */ u8 style;
#if VERSION >= VERSION_JP // the demos have no choice of the first answer
    /* 0x04 */ u8 initialCursor;
    /* 0x05 */ u8 altChoiceElement;
#endif
} MessageBoxEntry; // size 0x6, 0x4 in the demos

#if VERSION >= VERSION_JP
#define INITIAL_CURSOR(source) (source).initialCursor
#else // the demos have no choice of the first answer: it is always the first
#define INITIAL_CURSOR(source) 0
#endif

/* The box tasks are drawing-script nodes; the header matches DrawingSceneStruct. */
typedef struct MessageBoxTask {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ DrawingSceneStruct* prev;
    /* 0x08 */ DrawingSceneStruct* next;
    /* 0x0C */ DrawingSceneStruct* parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
    /* 0x14 */ MessageBoxOwner* owner;
    /* 0x18 */ u8 step;
    /* 0x19 */ u8 timer;
    /* 0x1A */ u8 result;
    /* 0x1B */ u8 noTimeout; // only the demos read it: 0 lets a waiting message close when the card timer runs out
#if VERSION >= VERSION_EU
    /* 0x1C */ u8 isVideoRate;
#endif
} MessageBoxTask;

/* Steps of mcardMessageBox_okTask. */
enum {
    OK_BOX_RESET,
    OK_BOX_OPEN,
    OK_BOX_UNUSED_2,
    OK_BOX_WAIT_INPUT,
    OK_BOX_UNUSED_4,
    OK_BOX_FINISH,
};

/* Steps of mcardMessageBox_yesNoTask. */
enum {
    YES_NO_BOX_RESET,
    YES_NO_BOX_OPEN,
    YES_NO_BOX_WAIT_INPUT,
    YES_NO_BOX_FORCED_CLOSE,
    YES_NO_BOX_START_DELAY,
    YES_NO_BOX_FINISH,
};

/* Steps of mcardMessageBox_buttonTask. */
enum {
    BUTTON_BOX_RESET,
    BUTTON_BOX_OPEN,
    BUTTON_BOX_DELAY,
    BUTTON_BOX_WAIT_INPUT,
    BUTTON_BOX_START_CLOSE_DELAY,
    BUTTON_BOX_FINISH,
};


void mcardMessageBox_okTask(void);
void mcardMessageBox_yesNoTask(void);
void mcardMessageBox_buttonTask(void);

#if VERSION >= VERSION_US
MessageBoxEntry mcardMessageBoxEntries[78] = {
    { 168, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 169, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 170, MESSAGE_BOX_TYPE_YES_NO, 4, 1, 0 },
    { 171, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 172, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 173, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 0 },
    { 174, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 0 },
    { 175, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 176, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 177, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 178, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 179, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 180, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 181, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 182, MESSAGE_BOX_TYPE_YES_NO, 6, 0, 0 },
    { 183, MESSAGE_BOX_TYPE_YES_NO, 6, 0, 0 },
    { 184, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 185, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 186, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 187, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 188, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 189, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 190, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 191, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 192, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 193, MESSAGE_BOX_TYPE_YES_NO, 2, 0, 0 },
    { 194, MESSAGE_BOX_TYPE_YES_NO, 2, 0, 0 },
    { 195, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 196, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 197, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 198, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 199, MESSAGE_BOX_TYPE_YES_NO, 0, 0, 0 },
    { 200, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 201, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 202, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 203, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 204, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 205, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 206, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 207, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 208, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 209, MESSAGE_BOX_TYPE_YES_NO, 4, 1, 0 },
    { 210, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 211, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 212, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 213, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 214, MESSAGE_BOX_TYPE_YES_NO, 4, 1, 0 },
    { 215, MESSAGE_BOX_TYPE_YES_NO, 4, 1, 0 },
    { 216, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 217, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 1 },
    { 218, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 219, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 220, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 221, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 222, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 223, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 224, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 225, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
    { 226, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
    { 227, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 228, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 229, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 230, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 231, MESSAGE_BOX_TYPE_YES_NO, 6, 0, 1 },
    { 232, MESSAGE_BOX_TYPE_YES_NO, 6, 0, 1 },
    { 233, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 234, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 235, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 236, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 237, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 238, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 239, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 240, MESSAGE_BOX_TYPE_YES_NO, 5, 0, 1 },
    { 0, MESSAGE_BOX_TYPE_YES_NO, 4, 0, 0 },
#if VERSION >= VERSION_EU
    { 449, MESSAGE_BOX_TYPE_VIDEO_RATE, 6, 0, 0 },
    { 451, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 450, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
#else
    { 446, MESSAGE_BOX_TYPE_YES_NO, 2, 0, 0 },
    { 447, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
    { 448, MESSAGE_BOX_TYPE_OK, 7, 0, 0 },
#endif
    { 168, MESSAGE_BOX_TYPE_WAITING, 10, 0, 0 },
};
#elif VERSION < VERSION_JP // the demos have no messages 57 to 64
MessageBoxEntry mcardMessageBoxEntries[62] = {
    { 166, 3, 9 },
    { 167, 2, 7 },
    { 168, 1, 2 },
    { 169, 2, 7 },
    { 170, 2, 7 },
    { 171, 1, 6 },
    { 172, 1, 5 },
    { 173, 2, 7 },
    { 174, 3, 9 },
    { 175, 2, 7 },
    { 176, 2, 7 },
    { 177, 1, 4 },
    { 178, 3, 9 },
    { 179, 2, 7 },
    { 180, 1, 5 },
    { 181, 1, 5 },
    { 182, 3, 9 },
    { 183, 2, 7 },
    { 184, 1, 4 },
    { 185, 3, 7 },
    { 186, 2, 7 },
    { 187, 2, 7 },
    { 188, 3, 9 },
    { 189, 2, 7 },
    { 190, 2, 7 },
    { 191, 1, 2 },
    { 192, 1, 2 },
    { 193, 1, 0 },
    { 194, 1, 0 },
    { 195, 1, 4 },
    { 196, 1, 4 },
    { 197, 1, 0 },
    { 198, 2, 7 },
    { 199, 2, 7 },
    { 200, 3, 9 },
    { 201, 1, 4 },
    { 202, 1, 4 },
    { 203, 2, 7 },
    { 204, 1, 4 },
    { 205, 2, 7 },
    { 206, 3, 9 },
    { 207, 1, 4 },
    { 208, 2, 7 },
    { 209, 2, 7 },
    { 210, 3, 9 },
    { 211, 2, 7 },
    { 212, 1, 2 },
    { 213, 1, 2 },
    { 214, 2, 7 },
    { 215, 3, 7 },
    { 216, 3, 9 },
    { 217, 2, 7 },
    { 218, 1, 4 },
    { 219, 1, 4 },
    { 220, 2, 7 },
    { 221, 2, 7 },
    { 222, 2, 7 },
    { 0, 1, 4 },
    { LANG_US_JP(419, 413), 1, 2 },
    { LANG_US_JP(420, 414), 2, 7 },
    { LANG_US_JP(421, 415), 2, 7 },
    { 166, 3, 9 },
};
#else
MessageBoxEntry mcardMessageBoxEntries[70] = {
    { 166, 3, 9, 0, 0 },
    { 167, 2, 7, 0, 0 },
    { 168, 1, 2, 1, 0 },
    { 169, 2, 7, 0, 0 },
    { 170, 2, 7, 0, 0 },
    { 171, 1, 6, 0, 0 },
    { 172, 1, 5, 0, 0 },
    { 173, 2, 7, 0, 0 },
    { 174, 3, 9, 0, 0 },
    { 175, 2, 7, 0, 0 },
    { 176, 2, 7, 0, 0 },
    { 177, 1, 4, 0, 0 },
    { 178, 3, 9, 0, 0 },
    { 179, 2, 7, 0, 0 },
    { 180, 1, 5, 0, 0 },
    { 181, 1, 5, 0, 0 },
    { 182, 3, 9, 0, 0 },
    { 183, 2, 7, 0, 0 },
    { 184, 1, 4, 0, 0 },
    { 185, 2, 7, 0, 0 },
    { 186, 2, 7, 0, 0 },
    { 187, 2, 7, 0, 0 },
    { 188, 3, 9, 0, 0 },
    { 189, 2, 7, 0, 0 },
    { 190, 2, 7, 0, 0 },
    { 191, 1, 2, 0, 0 },
    { 192, 1, 2, 0, 0 },
    { 193, 1, 0, 0, 0 },
    { 194, 1, 0, 0, 0 },
    { 195, 1, 4, 0, 0 },
    { 196, 1, 4, 0, 0 },
    { 197, 1, 0, 0, 0 },
    { 198, 2, 7, 0, 0 },
    { 199, 2, 7, 0, 0 },
    { 200, 3, 9, 0, 0 },
    { 201, 1, 4, 0, 0 },
    { 202, 1, 4, 0, 0 },
    { 203, 2, 7, 0, 0 },
    { 204, 1, 4, 0, 0 },
    { 205, 1, 4, 0, 0 },
    { 206, 3, 9, 0, 0 },
    { 207, 1, 4, 1, 0 },
    { 208, 2, 7, 0, 0 },
    { 209, 2, 7, 0, 0 },
    { 210, 3, 9, 0, 0 },
    { 211, 2, 7, 0, 0 },
    { 212, 1, 2, 1, 0 },
    { 213, 1, 2, 1, 0 },
    { 214, 2, 7, 0, 0 },
    { 215, 3, 7, 0, 0 },
    { 216, 3, 9, 0, 0 },
    { 217, 2, 7, 0, 0 },
    { 218, 1, 4, 0, 0 },
    { 219, 1, 4, 0, 0 },
    { 220, 2, 7, 0, 0 },
    { 221, 2, 7, 0, 0 },
    { 222, 2, 7, 0, 0 },
    { 223, 1, 4, 0, 0 },
    { 224, 3, 9, 0, 0 },
    { 225, 2, 7, 0, 0 },
    { 226, 2, 7, 0, 0 },
    { 227, 2, 7, 0, 0 },
    { 228, 2, 7, 0, 0 },
    { 229, 2, 7, 0, 0 },
    { 230, 2, 7, 0, 0 },
    { 0, 1, 4, 0, 0 },
    { 431, 1, 2, 0, 0 },
    { 432, 2, 7, 0, 0 },
    { 433, 2, 7, 0, 0 },
    { 166, 3, 9, 0, 0 },
};
#endif

BOOL mcardClaimMessageBox(MessageBoxOwner* owner) {
    if (owner->boxState != MCARD_BOX_STATE_FREE) {
        return FALSE;
    }
    owner->boxState = MCARD_BOX_STATE_CLAIMED;
    return TRUE;
}

BOOL mcardShowMessage(MessageBoxOwner* owner, u8 cardSlot, u8 msgId, s8 cursor, u8 textBank) {
    MessageBoxTask* task = NULL;

    owner->msgId = msgId;
    owner->cardSlot = cardSlot;
    owner->callerCursor = cursor;
    owner->boxState = MCARD_BOX_STATE_OPEN;
    if (mcardMessageBoxEntries[msgId].style == MESSAGE_BOX_STYLE_WAITING) {
#if VERSION == VERSION_JP // only the Japanese release does this
        g_System.resetAllowed = 0;
#endif
        if (cardCheck.waitingMessageShown != 0) {
            if (cardCheck.closeWaitingMessage != 0) {
                messageBox_forceClosed();
                cardCheck.closeWaitingMessage = 0;
                cardCheck.waitingMessageShown = 0;
            } else if (cardCheck.waitingMessageTextId != mcardMessageBoxEntries[msgId].textId) {
                cardCheck.waitingMessageTextId = mcardMessageBoxEntries[msgId].textId;
                messageBox_setText(0, mcardMessageBoxEntries[msgId].textId);
            }
        } else {
            messageBox_open(mcardMessageBoxEntries[msgId].style, 1, INITIAL_CURSOR(mcardMessageBoxEntries[msgId]), textBank, mcardMessageBoxEntries[msgId].textId);
#if VERSION >= VERSION_US
            if (mcardMessageBoxEntries[msgId].altChoiceElement != 0) {
                messageBox.altChoiceElement = 1;
            }
#endif
            insertSceneTask(messageBox_init, 0x3000);
            cardCheck.closeWaitingMessage = 0;
            cardCheck.waitingMessageShown = 1;
            cardCheck.waitingMessageTextId = mcardMessageBoxEntries[msgId].textId;
        }
    } else {
        if (cardCheck.waitingMessageShown != 0) {
            messageBox_forceClosed();
            cardCheck.waitingMessageShown = 0;
            cardCheck.closeWaitingMessage = 0;
        }
        cardCheck.style = mcardMessageBoxEntries[msgId].style;
        cardCheck.textId = mcardMessageBoxEntries[msgId].textId;
#if VERSION >= VERSION_JP // the demos have no choice of the first answer
        cardCheck.initialCursor = mcardMessageBoxEntries[msgId].initialCursor;
#endif
#if VERSION >= VERSION_US
        cardCheck.altChoiceElement = mcardMessageBoxEntries[msgId].altChoiceElement;
#endif
        cardCheck.textBank = textBank;
        cardCheck.result = MCARD_ANSWER_NONE;
        switch (mcardMessageBoxEntries[msgId].type) {
        case MESSAGE_BOX_TYPE_BUTTON:
            task = (MessageBoxTask*)insertSceneTask(mcardMessageBox_buttonTask, 0x8000);
            task->noTimeout = 1;
            break;
#if VERSION >= VERSION_EU
        case MESSAGE_BOX_TYPE_VIDEO_RATE:
            cardCheck.initialCursor = cursor != 0;
#endif
        case MESSAGE_BOX_TYPE_YES_NO:
            task = (MessageBoxTask*)insertSceneTask(mcardMessageBox_yesNoTask, 0x8000);
            task->noTimeout = 1;
#if VERSION >= VERSION_EU
            task->isVideoRate = mcardMessageBoxEntries[msgId].type == MESSAGE_BOX_TYPE_VIDEO_RATE;
#endif
            break;
        case MESSAGE_BOX_TYPE_OK:
            task = (MessageBoxTask*)insertSceneTask(mcardMessageBox_okTask, 0x8000);
            task->noTimeout = 1;
            break;
        case MESSAGE_BOX_TYPE_WAITING:
            task = (MessageBoxTask*)insertSceneTask(mcardMessageBox_yesNoTask, 1);
            task->noTimeout = 0;
            break;
        }
    }
    if (task != NULL) {
        task->owner = owner;
        task->step = 0;
        task->owner->unk04 = 0;
    }
    return TRUE;
}

void mcardMessageBox_okTask(void) {
    MessageBoxTask* task = (MessageBoxTask*)currentDrawingItem;
    u16 input;

    input = g_PadInput[task->owner->port].trg & INPUT_BUTTON_A;
    menuControlVariables->latchedPortsRead |= 1 << task->owner->port;
    switch (task->step) {
    case OK_BOX_RESET:
        cardCheck.boxDone = 0;
        cardCheck.result = MCARD_ANSWER_NONE;
        cardCheck.closeRequested = 0;
        task->step++;
        break;
    case OK_BOX_OPEN:
        messageBox_open(cardCheck.style, 1, INITIAL_CURSOR(cardCheck), cardCheck.textBank, cardCheck.textId);
#if VERSION >= VERSION_US
        if (cardCheck.altChoiceElement != 0) {
            messageBox.altChoiceElement = 1;
        }
#endif
        insertSceneTask(messageBox_init, 0x3000);
        task->step = OK_BOX_WAIT_INPUT;
        break;
    case OK_BOX_UNUSED_2:
        task->step = OK_BOX_WAIT_INPUT;
        task->result = MCARD_ANSWER_NONE;
        break;
    case OK_BOX_WAIT_INPUT:
        if (cardCheck.closeRequested != 0) {
            messageBox_forceClosed();
            cardCheck.closeRequested = 0;
            task->result = DEMO_VALUE(MCARD_ANSWER_YES, MCARD_ANSWER_NONE);
            task->step = OK_BOX_FINISH;
#if VERSION >= VERSION_JP // the demos still handle the input of this frame
            break;
#endif
        }
        switch (messageBox_handleInput(input)) {
        case MESSAGE_BOX_INPUT_NONE:
            task->result = MCARD_ANSWER_NONE;
            break;
        case MESSAGE_BOX_INPUT_PICK_FIRST:
            messageBox_close();
            break;
        case MESSAGE_BOX_INPUT_CLOSED_FIRST:
            task->result = MCARD_ANSWER_YES;
            task->step = OK_BOX_FINISH;
            break;
        case MESSAGE_BOX_INPUT_PICK_SECOND:
            messageBox_close();
            break;
        case MESSAGE_BOX_INPUT_CLOSED_SECOND:
            task->result = MCARD_ANSWER_YES;
            task->step = OK_BOX_FINISH;
            break;
        }
        break;
    case OK_BOX_UNUSED_4:
        task->timer = MCARD_BOX_SHORT_DELAY;
        task->step++;
        break;
    case OK_BOX_FINISH:
        cardCheck.boxDone = 1;
        cardCheck.result = task->result;
        removeCurrentDrawingItem();
        task->noTimeout = 0;
        task->step = OK_BOX_RESET;
        break;
    }
}

void mcardMessageBox_yesNoTask(void) {
    MessageBoxTask* task = (MessageBoxTask*)currentDrawingItem;
    u16 input;

    input = g_PadInput[task->owner->port].trg;
    menuControlVariables->latchedPortsRead |= 1 << task->owner->port;
    switch (task->step) {
    case YES_NO_BOX_RESET:
        cardCheck.boxDone = 0;
        cardCheck.result = MCARD_ANSWER_NONE;
#if VERSION >= VERSION_JP // the demos can't be asked to close this box
        cardCheck.closeRequested = 0;
#endif
        task->step++;
        break;
    case YES_NO_BOX_OPEN:
        messageBox_open(cardCheck.style, 1, INITIAL_CURSOR(cardCheck), cardCheck.textBank, cardCheck.textId);
#if VERSION >= VERSION_EU
        if (task->isVideoRate) {
            messageBox.altChoiceElement = 2;
        }
#endif
#if VERSION >= VERSION_US
        if (cardCheck.altChoiceElement != 0) {
            messageBox.altChoiceElement = 1;
        }
#endif
        insertSceneTask(messageBox_init, 0x3000);
        task->step++;
        break;
    case YES_NO_BOX_WAIT_INPUT:
#if VERSION >= VERSION_JP // in the demos this box can't be asked to close
        if (cardCheck.closeRequested != 0) {
            messageBox_forceClosed();
            cardCheck.closeRequested = 0;
            task->result = MCARD_ANSWER_NONE;
            task->step = YES_NO_BOX_FORCED_CLOSE;
            break;
        }
#else
        screenTextArray.blocks[0].verticalAlign = TEXT_ALIGN_MIDDLE;
#endif
        switch (messageBox_handleInput(input)) {
        case MESSAGE_BOX_INPUT_NONE:
#if VERSION < VERSION_JP // a waiting message closes itself when the card timer runs out
            if (task->noTimeout == 0 && !getMemoryCardTimer()) {
                cardCheck.result = MCARD_ANSWER_YES;
                messageBox_forceClosed();
            }
#endif
            task->result = MCARD_ANSWER_NONE;
            break;
        case MESSAGE_BOX_INPUT_PICK_FIRST:
            messageBox_close();
            break;
        case MESSAGE_BOX_INPUT_CLOSED_FIRST:
            task->result = MCARD_ANSWER_YES;
            task->step = YES_NO_BOX_FINISH;
            break;
        case MESSAGE_BOX_INPUT_PICK_SECOND:
            messageBox_close();
            break;
        case MESSAGE_BOX_INPUT_CLOSED_SECOND:
            task->result = MCARD_ANSWER_NO;
            task->step = YES_NO_BOX_FINISH;
            break;
        }
        break;
    case YES_NO_BOX_FORCED_CLOSE:
        task->step = YES_NO_BOX_START_DELAY;
        break;
    case YES_NO_BOX_START_DELAY:
        task->timer = MCARD_BOX_LONG_DELAY;
        task->step++;
        break;
    case YES_NO_BOX_FINISH:
        cardCheck.boxDone = 1;
        cardCheck.result = task->result;
        removeCurrentDrawingItem();
        task->noTimeout = 0;
        task->step = YES_NO_BOX_RESET;
        break;
    }
}

void mcardMessageBox_buttonTask(void) {
    MessageBoxTask* task = (MessageBoxTask*)currentDrawingItem;
    u16 input;

    input = g_PadInput[task->owner->port].trg;
    menuControlVariables->latchedPortsRead |= 1 << task->owner->port;
    switch (task->step) {
    case BUTTON_BOX_RESET:
        task->timer = MCARD_BOX_SHORT_DELAY;
        task->step++;
        break;
    case BUTTON_BOX_OPEN:
        messageBox_open(cardCheck.style, 1, INITIAL_CURSOR(cardCheck), cardCheck.textBank, cardCheck.textId);
#if VERSION >= VERSION_US
        if (cardCheck.altChoiceElement != 0) {
            messageBox.altChoiceElement = 1;
        }
#endif
        insertSceneTask(messageBox_init, 0x3000);
        task->step++;
        break;
    case BUTTON_BOX_DELAY:
        if (task->timer != 0) {
            task->timer--;
        } else {
            task->result = MCARD_ANSWER_NONE;
            task->step = BUTTON_BOX_WAIT_INPUT;
        }
        break;
    case BUTTON_BOX_WAIT_INPUT:
        if (input & INPUT_BUTTON_A) {
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            task->step++;
            task->result = MCARD_ANSWER_A_BUTTON;
        } else if (input & INPUT_BUTTON_B) {
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            task->step++;
            task->result = MCARD_ANSWER_NO;
        }
        break;
    case BUTTON_BOX_START_CLOSE_DELAY:
        task->timer = MCARD_BOX_SHORT_DELAY;
        task->step++;
        break;
    case BUTTON_BOX_FINISH:
        if (task->timer != 0) {
            task->timer--;
        } else {
            currentDrawingItem->currentDrawingItem->state = task->result;
            removeCurrentDrawingItem();
        }
        break;
    }
}
