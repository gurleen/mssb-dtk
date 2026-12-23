#include "menus/challenge/challenge_windows.h"
#include "main/sound/sound_ids.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "menus/challenge/challenge_common.h"
#include "game/challenge/challenge_state.h"
#include "menus/challenge/challenge_work.h"
#include "main/text/text.h"
#include "main/file/disk_read.h"
#include "main/file/assets.h"
#include "menus/system/menu_work_buffer.h"
#include "main/frontend/mb_subfunc.h"
#include "main/sound/menu_sound.h"
#include "main/sound/sound_setup.h"
#include "musyx/musyx.h"


typedef enum ChallengeUseItemPhase {
    USE_ITEM_PHASE_START = 0,
    USE_ITEM_PHASE_SOUND = 1,
    USE_ITEM_PHASE_CLEAR = 2,
    USE_ITEM_PHASE_WAIT = 3,
    USE_ITEM_PHASE_FINISH = 4,
} ChallengeUseItemPhase;

typedef enum ChallengeNewStarsPhase {
    NEW_STARS_PHASE_CHECK = 0,
    NEW_STARS_PHASE_DELAY = 1,
    NEW_STARS_PHASE_SHOW = 2,
    NEW_STARS_PHASE_SHOW_WAIT = 3,
    NEW_STARS_PHASE_FINISH = 4,
} ChallengeNewStarsPhase;

typedef enum ChallengeEndingTextPhase {
    ENDING_TEXT_PHASE_SETUP = 0,
    ENDING_TEXT_PHASE_SCROLL,
#if VERSION >= VERSION_JP // the demos don't fade the music out
    ENDING_TEXT_PHASE_FADE_OUT,
    ENDING_TEXT_PHASE_CHANGE_SCENE,
#endif
    ENDING_TEXT_PHASE_WAIT_COVERED,
} ChallengeEndingTextPhase;

AssetLoadInstructions challengeDialogueTextFileDescriptor = { ASSET_TEXT_CHALLENGE_DIALOGUE };

#define CUR_NODE() ((ChallengeTask *)currentDrawingItem)
static inline u16 pressedButtons(void) {
    return g_PadInput[menuWork->activePort].trg;
}

static inline u16 repeatButtons(void) {
    return g_PadInput[menuWork->activePort].rep;
}

// .text:0x000397AC size:0x214 mapped:0x80678840
void challenge_textPromptTask(void) {
    ChallengeTask *cur = CUR_NODE();
    u16 input;

    switch (cur->phase) {
    case PROMPT_PHASE_SETUP:
        cur->timer = 30;
        menuWork->textPromptAnswer = 0;
        cur->phase = PROMPT_PHASE_OPEN_WAIT;
        break;
    case PROMPT_PHASE_OPEN_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = PROMPT_PHASE_INPUT;
        }
        break;
    case PROMPT_PHASE_INPUT:
        input = repeatButtons();
        if ((input & INPUT_BUTTON_LEFT) && menuWork->textPromptAnswer == 1) {
            menuWork->textPromptAnswer = 0;
        } else if ((input & INPUT_BUTTON_RIGHT) && menuWork->textPromptAnswer == 0) {
            menuWork->textPromptAnswer = 1;
        }
        input = pressedButtons();
        if (input & INPUT_BUTTON_A) {
            cur->phase = PROMPT_PHASE_CLOSE;
        } else if (input & INPUT_BUTTON_B) {
            if (menuWork->textPromptAnswer == 0) {
                menuWork->textPromptAnswer = 1;
            } else {
                cur->phase = PROMPT_PHASE_CLOSE;
            }
        }
        initializeTextParameters(TEXT_BANK_CHALLENGE, 0x2DF, 100, 200, 9, -1, 0);
        break;
    case PROMPT_PHASE_CLOSE:
        cur->timer = 16;
        cur->phase = PROMPT_PHASE_FINISH;
        break;
    case PROMPT_PHASE_FINISH:
        if (cur->timer-- == 0) {
            if (menuWork->textPromptAnswer == 0) {
                CUR_NODE()->parent->childResult = 1;
            } else {
                CUR_NODE()->parent->childResult = 2;
            }
            removeCurrentDrawingItem();
            cur->phase = PROMPT_PHASE_SETUP;
        }
        break;
    }
}

// .text:0x00039408 size:0x3A4 mapped:0x8067849C
void menuMessage_yesNoTask(void) {
    ChallengeTask *cur = CUR_NODE();
    u16 input;

    switch (cur->phase) {
    case PROMPT_PHASE_SETUP:
        switch (menuWork->yesNoKind) {
        case 0:
#if VERSION >= VERSION_US
            SHOW_GROUP(MAP_GROUP_YES_NO_0) = TRUE;
            break;
#endif
        case 1:
            SHOW_GROUP(MAP_GROUP_YES_NO_1) = TRUE;
            break;
        case 2:
            SHOW_GROUP(MAP_GROUP_YES_NO_2) = TRUE;
            break;
        }
        cur->timer = 10;
        cur->arg = 0;
        menuWork->yesNoAnswer = menuWork->yesNoFirstAnswer;
        cur->phase = PROMPT_PHASE_OPEN_WAIT;
        break;
    case PROMPT_PHASE_OPEN_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = PROMPT_PHASE_INPUT;
        }
        break;
    case PROMPT_PHASE_INPUT:
        input = repeatButtons();
        if ((input & INPUT_BUTTON_LEFT) && menuWork->yesNoAnswer == 1) {
            menuWork->yesNoAnswer = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        } else if ((input & INPUT_BUTTON_RIGHT) && menuWork->yesNoAnswer == 0) {
            menuWork->yesNoAnswer = 1;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
        input = pressedButtons();
        if (input & INPUT_BUTTON_A) {
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            cur->phase = PROMPT_PHASE_CLOSE;
        } else if (input & INPUT_BUTTON_B) {
            if (menuWork->yesNoAnswer == 0) {
                menuWork->yesNoAnswer = 1;
            } else {
                cur->arg = 1;
                cur->phase = PROMPT_PHASE_CLOSE;
            }
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        }
        break;
    case PROMPT_PHASE_CLOSE:
        switch (menuWork->yesNoKind) {
        case 0:
#if VERSION >= VERSION_US
            HIDE_GROUP(MAP_GROUP_YES_NO_0) = TRUE;
            break;
#endif
        case 1:
            HIDE_GROUP(MAP_GROUP_YES_NO_1) = TRUE;
            break;
        case 2:
            HIDE_GROUP(MAP_GROUP_YES_NO_2) = TRUE;
            break;
        }
        cur->timer = 10;
        cur->phase = PROMPT_PHASE_FINISH;
        break;
    case PROMPT_PHASE_FINISH:
        if (cur->timer-- == 0) {
            if (menuWork->yesNoAnswer == 0) {
                CUR_NODE()->parent->childResult = 1;
            } else if (cur->arg == 0) {
                CUR_NODE()->parent->childResult = 2;
            } else {
                CUR_NODE()->parent->childResult = 3;
            }
            removeCurrentDrawingItem();
            cur->phase = PROMPT_PHASE_SETUP;
        }
        break;
    }
}

// .text:0x000391B4 size:0x254 mapped:0x80678248
void challenge_textPrompt2Task(void) {
    ChallengeTask *cur = CUR_NODE();
    u16 input;

    switch (cur->phase) {
    case PROMPT_PHASE_SETUP:
        cur->timer = 30;
        menuWork->textPromptAnswer2 = 0;
        cur->phase = PROMPT_PHASE_OPEN_WAIT;
        break;
    case PROMPT_PHASE_OPEN_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = PROMPT_PHASE_INPUT;
        }
        break;
    case PROMPT_PHASE_INPUT:
        input = repeatButtons();
        if ((input & INPUT_BUTTON_LEFT) && menuWork->textPromptAnswer2 == 1) {
            menuWork->textPromptAnswer2 = 0;
        } else if ((input & INPUT_BUTTON_RIGHT) && menuWork->textPromptAnswer2 == 0) {
            menuWork->textPromptAnswer2 = 1;
        }
        input = pressedButtons();
        if (input & INPUT_BUTTON_A) {
            cur->phase = PROMPT_PHASE_CLOSE;
        } else if (input & INPUT_BUTTON_B) {
            if (menuWork->textPromptAnswer2 == 0) {
                menuWork->textPromptAnswer2 = 1;
            } else {
                cur->phase = PROMPT_PHASE_CLOSE;
            }
        }
        if (cur->arg == 0) {
            initializeTextParameters(TEXT_BANK_CHALLENGE, 0x2E0, 100, 200, 9, -1, 0);
        } else {
            initializeTextParameters(TEXT_BANK_CHALLENGE, challengeState->minigameOpponent + 0x2ED, 100, 200, 9, -1, 0);
        }
        break;
    case PROMPT_PHASE_CLOSE:
        cur->timer = 16;
        cur->phase = PROMPT_PHASE_FINISH;
        break;
    case PROMPT_PHASE_FINISH:
        if (cur->timer-- == 0) {
            if (menuWork->textPromptAnswer2 == 0) {
                CUR_NODE()->parent->childResult = 1;
            } else {
                CUR_NODE()->parent->childResult = 2;
            }
            removeCurrentDrawingItem();
            cur->phase = PROMPT_PHASE_SETUP;
        }
        break;
    }
}

// .text:0x00038F48 size:0x26C mapped:0x80677FDC
void challenge_showDifficultyUnlockedTask(void) {
    ChallengeTask *cur = CUR_NODE();
    BOOL activate;

    switch (cur->phase) {
    case DIALOG_PHASE_SETUP:
        activate = FALSE;
        if (!superstarFlagsPtr->clearedDifficulty[challengeState->difficulty] &&
            challengeState->difficulty < CHALLENGE_HARDEST_DIFFICULTY) {
            activate = TRUE;
        }
        challenge_recordDifficultyCleared();
        if (activate) {
            cur->timer = 18;
            SHOW_GROUP(ENDING_GROUP_DIFFICULTY_UNLOCKED) = TRUE;
            playChallengeSound(CHALLENGE_SOUND_UNLOCK);
            cur->phase = DIALOG_PHASE_OPEN_WAIT;
        } else {
            cur->phase = DIALOG_PHASE_FINISH;
        }
        break;
    case DIALOG_PHASE_OPEN_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = DIALOG_PHASE_INPUT;
        }
        break;
    case DIALOG_PHASE_INPUT:
        if (pressedButtons() & INPUT_BUTTON_A) {
            cur->timer = 18;
            HIDE_GROUP(ENDING_GROUP_DIFFICULTY_UNLOCKED) = TRUE;
            cur->phase = DIALOG_PHASE_CLOSE;
        }
        break;
    case DIALOG_PHASE_CLOSE:
        if (cur->timer-- == 0) {
            cur->phase = DIALOG_PHASE_FINISH;
        }
        break;
    case DIALOG_PHASE_FINISH:
        cur->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = DIALOG_PHASE_SETUP;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = DIALOG_PHASE_SETUP;
    }
}

// .text:0x00038EA8 size:0xA0 mapped:0x80677F3C
void challenge_recordDifficultyCleared(void) {
#if VERSION >= VERSION_JP // the demos keep no copy of the cleared difficulty
    challengeState->clearedDifficulty = challengeState->difficulty;
#endif
    superstarFlagsPtr->clearedDifficulty[challengeState->difficulty] = TRUE;
    if (challengeState->difficulty < CHALLENGE_HARDEST_DIFFICULTY) {
        if (!superstarFlagsPtr->clearedCaptain[challengeState->captain]) {
            superstarFlagsPtr->clearedCaptain[challengeState->captain] = TRUE;
        }
        challengeState->difficulty++;
        superstarFlagsPtr->clearsByCaptain[challengeState->captain]++;
    }
}

// .text:0x00038D44 size:0x164 mapped:0x80677DD8
void challenge_showNewStarsNoticeTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case NEW_STARS_PHASE_CHECK:
        if (challenge_findNewlyEarnedStars() == TRUE) {
            cur->timer = 1;
            cur->phase = NEW_STARS_PHASE_DELAY;
        } else {
            cur->phase = NEW_STARS_PHASE_FINISH;
        }
        break;
    case NEW_STARS_PHASE_DELAY:
        if (cur->timer-- == 0) {
            cur->phase = NEW_STARS_PHASE_SHOW;
        }
        break;
    case NEW_STARS_PHASE_SHOW:
        SHOW_GROUP(MAP_GROUP_NEW_STARS_NOTICE) = TRUE;
        cur->timer = 0x5A;
        cur->phase = NEW_STARS_PHASE_SHOW_WAIT;
        break;
    case NEW_STARS_PHASE_SHOW_WAIT:
        if (cur->timer-- == 0) {
            HIDE_GROUP(MAP_GROUP_NEW_STARS_NOTICE) = TRUE;
            cur->phase = NEW_STARS_PHASE_FINISH;
        }
        break;
    case NEW_STARS_PHASE_FINISH:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = NEW_STARS_PHASE_CHECK;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = NEW_STARS_PHASE_CHECK;
    }
}

// .text:0x00038C14 size:0x130 mapped:0x80677CA8
void challenge_shortDelayTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case 0:
        cur->timer = 0x14;
        cur->phase = 2;
        break;
    case 1:
        if (cur->timer-- == 0) {
            menuWork->_19782C = 1;
            cur->timer = 0x14;
            cur->phase = 2;
        }
        break;
    case 2:
        if (cur->timer-- == 0) {
            cur->timer = 0x14;
            cur->phase = 3;
        }
        break;
    case 3:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = 0;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = 0;
    }
}

// .text:0x00038A40 size:0x1D4 mapped:0x80677AD4
void menuMessage_openWindowsTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case TIMED_PHASE_START:
        challengeState->screenMode = CHALLENGE_SCREEN_MODE_MENU_OPEN;
        cur->timer = 0xF;
        if (menuWork->enableWindow[0] != 0) {
            SHOW_GROUP(MAP_GROUP_WINDOW_0) = TRUE;
            SHOW_GROUP(MAP_GROUP_WINDOW_0_ARROW) = TRUE;
            SHOW_GROUP(MAP_GROUP_WINDOW_0_PORTRAIT) = TRUE;
        }
        if (menuWork->enableWindow[1] != 0) {
            SHOW_GROUP(MAP_GROUP_WINDOW_1) = TRUE;
            SHOW_GROUP(MAP_GROUP_WINDOW_1_ARROW) = TRUE;
        }
        if (menuWork->windowSoundOff == 0) {
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_WINDOW);
        }
        menuWork->windowSoundOff = FALSE;
        cur->phase = TIMED_PHASE_WAIT;
        break;
    case TIMED_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
    }
}

// .text:0x00038824 size:0x21C mapped:0x806778B8
void menuMessage_showBubblesTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case TIMED_PHASE_START:
        cur->timer = 0xA;
        if (cur->bubbleStart[0] == 1) {
            cur->bubbleStart[0] = 0;
            switch (menuWork->bubbleKind[0]) {
            case MESSAGE_BUBBLE_ROUND:
                SHOW_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_0) = TRUE;
                break;
            case MESSAGE_BUBBLE_CLOUD:
                SHOW_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_1) = TRUE;
                break;
            case MESSAGE_BUBBLE_SPIKY:
            case MESSAGE_BUBBLE_SPIKY_BURST:
                SHOW_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_2) = TRUE;
                break;
            }
        }
        if (cur->bubbleStart[1] == 1) {
            cur->bubbleStart[1] = 0;
            switch (menuWork->bubbleKind[1]) {
            case MESSAGE_BUBBLE_ROUND:
                SHOW_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_0) = TRUE;
                break;
            case MESSAGE_BUBBLE_CLOUD:
                SHOW_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_1) = TRUE;
                break;
            case MESSAGE_BUBBLE_SPIKY:
            case MESSAGE_BUBBLE_SPIKY_BURST:
                SHOW_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_2) = TRUE;
                break;
            }
        }
        cur->phase = TIMED_PHASE_WAIT;
        break;
    case TIMED_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
    }
}

// .text:0x00038538 size:0x2EC mapped:0x806775CC
void menuMessage_closeWindowsTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case TIMED_PHASE_START:
        cur->timer = 30;
        if (menuWork->enableWindow[0] != 0) {
            HIDE_GROUP(MAP_GROUP_WINDOW_0) = TRUE;
            HIDE_GROUP(MAP_GROUP_WINDOW_0_ARROW) = TRUE;
            HIDE_GROUP(MAP_GROUP_WINDOW_0_PORTRAIT) = TRUE;
        }
        if (menuWork->bubbleShown[0] != 0) {
            switch (menuWork->bubbleKind[0]) {
            case MESSAGE_BUBBLE_ROUND:
                HIDE_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_0) = TRUE;
                break;
            case MESSAGE_BUBBLE_CLOUD:
                HIDE_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_1) = TRUE;
                break;
            case MESSAGE_BUBBLE_SPIKY:
            case MESSAGE_BUBBLE_SPIKY_BURST:
                HIDE_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_2) = TRUE;
                break;
            }
        }
        if (menuWork->enableWindow[1] != 0) {
            HIDE_GROUP(MAP_GROUP_WINDOW_1) = TRUE;
            HIDE_GROUP(MAP_GROUP_WINDOW_1_ARROW) = TRUE;
        }
        if (menuWork->bubbleShown[1] != 0) {
            switch (menuWork->bubbleKind[1]) {
            case MESSAGE_BUBBLE_ROUND:
                HIDE_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_0) = TRUE;
                break;
            case MESSAGE_BUBBLE_CLOUD:
                HIDE_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_1) = TRUE;
                break;
            case MESSAGE_BUBBLE_SPIKY:
            case MESSAGE_BUBBLE_SPIKY_BURST:
                HIDE_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_2) = TRUE;
                break;
            }
        }
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_WINDOW);
        cur->phase = TIMED_PHASE_WAIT;
        break;
    case TIMED_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        challengeState->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
        menuWork->bubbleShown[1] = 0;
        menuWork->bubbleShown[0] = 0;
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
    }
}

// .text:0x000382A0 size:0x298 mapped:0x80677334
void menuMessage_hideBubblesTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case TIMED_PHASE_START:
        cur->timer = 5;
        if (cur->arg == HIDE_BUBBLES_FIRST_WINDOW || cur->arg == HIDE_BUBBLES_BOTH_WINDOWS) {
            if (menuWork->bubbleShown[0] != 0) {
                switch (menuWork->bubbleKind[0]) {
                case MESSAGE_BUBBLE_ROUND:
                    HIDE_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_0) = TRUE;
                    break;
                case MESSAGE_BUBBLE_CLOUD:
                    HIDE_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_1) = TRUE;
                    break;
                case MESSAGE_BUBBLE_SPIKY:
                case MESSAGE_BUBBLE_SPIKY_BURST:
                    HIDE_GROUP(MAP_GROUP_WINDOW_0_BUBBLE_2) = TRUE;
                    break;
                }
            }
        }
        if (cur->arg == HIDE_BUBBLES_SECOND_WINDOW || cur->arg == HIDE_BUBBLES_BOTH_WINDOWS) {
            if (menuWork->bubbleShown[1] != 0) {
                switch (menuWork->bubbleKind[1]) {
                case MESSAGE_BUBBLE_ROUND:
                    HIDE_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_0) = TRUE;
                    break;
                case MESSAGE_BUBBLE_CLOUD:
                    HIDE_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_1) = TRUE;
                    break;
                case MESSAGE_BUBBLE_SPIKY:
                case MESSAGE_BUBBLE_SPIKY_BURST:
                    HIDE_GROUP(MAP_GROUP_WINDOW_1_BUBBLE_2) = TRUE;
                    break;
                }
            }
        }
        cur->phase = TIMED_PHASE_WAIT;
        break;
    case TIMED_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        if (cur->arg == HIDE_BUBBLES_FIRST_WINDOW || cur->arg == HIDE_BUBBLES_BOTH_WINDOWS) {
            menuWork->bubbleShown[0] = 0;
        }
        if (cur->arg == HIDE_BUBBLES_SECOND_WINDOW || cur->arg == HIDE_BUBBLES_BOTH_WINDOWS) {
            menuWork->bubbleShown[1] = 0;
        }
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
    }
}

// .text:0x000381A8 size:0xF8 mapped:0x8067723C
void menuMessage_hidePortraitTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case TIMED_PHASE_START:
        cur->timer = 0x15;
        HIDE_GROUP(MAP_GROUP_WINDOW_0_PORTRAIT) = TRUE;
        cur->phase = TIMED_PHASE_WAIT;
        break;
    case TIMED_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
    }
}

// .text:0x000380B0 size:0xF8 mapped:0x80677144
void menuMessage_showPortraitTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case TIMED_PHASE_START:
        cur->timer = 0x15;
        SHOW_GROUP(MAP_GROUP_WINDOW_0_PORTRAIT) = TRUE;
        cur->phase = TIMED_PHASE_WAIT;
        break;
    case TIMED_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = TIMED_PHASE_START;
    }
}

// .text:0x00037F04 size:0x1AC mapped:0x80676F98
void challenge_useUpShopItemTask(void) {
    ChallengeTask *cur = CUR_NODE();
    GameInitVariables *settings = &g_d_GameSettings;

    switch (cur->phase) {
    case USE_ITEM_PHASE_START:
        if (challengeState->currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
            cur->timer = 20;
            cur->phase = USE_ITEM_PHASE_SOUND;
        } else {
            cur->phase = USE_ITEM_PHASE_FINISH;
        }
        break;
    case USE_ITEM_PHASE_SOUND:
        if (cur->timer == 4) {
            playChallengeSound(CHALLENGE_SOUND_ITEM_USE);
        }
        if (cur->timer-- == 0) {
            cur->phase = USE_ITEM_PHASE_CLEAR;
        }
        break;
    case USE_ITEM_PHASE_CLEAR: {
        s8 idx = challengeState->currentShopItem;

        settings->challengeShopItemActive[idx] = FALSE;
        challengeState->previousShopItem = CHALLENGE_SHOP_ITEM_NONE;
        challengeState->currentShopItem = CHALLENGE_SHOP_ITEM_NONE;
        largeMenuTable->flags[MENU_REQUEST_DECREASE][MAP_GROUP_HUD_HELD_ITEM] = TRUE;
        cur->timer = 0x3C;
        cur->phase = USE_ITEM_PHASE_WAIT;
        break;
    }
    case USE_ITEM_PHASE_WAIT:
        if (cur->timer-- == 0) {
            cur->phase = USE_ITEM_PHASE_FINISH;
        }
        break;
    case USE_ITEM_PHASE_FINISH:
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = USE_ITEM_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = USE_ITEM_PHASE_START;
    }
}

// .text:0x00037D98 size:0x16C mapped:0x80676E2C
void challenge_endingTextTask(void) {
    ChallengeTask *cur = CUR_NODE();

    switch (cur->phase) {
    case ENDING_TEXT_PHASE_SETUP:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        cur->timer = US_JP_DEMO(0x26AE, 0x22BD, 0x19CA);
        cur->arg = 0;
        SHOW_GROUP(1) = TRUE;
        cur->phase = ENDING_TEXT_PHASE_SCROLL;
        break;
    case ENDING_TEXT_PHASE_SCROLL: {
        s16 old = cur->timer;

        cur->timer = old - 1;
        if (old == 0) {
#if VERSION >= VERSION_JP // the demos do not wait for a fade
            cur->phase = ENDING_TEXT_PHASE_FADE_OUT;
#else
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            cur->phase = ENDING_TEXT_PHASE_WAIT_COVERED;
#endif
        }
        cur->arg += 1;
        break;
    }
#if VERSION >= VERSION_JP // the demos do not wait for a fade
    case ENDING_TEXT_PHASE_FADE_OUT:
        if ((u8)fadeOutStream(0x1A4, 0) == 0) {
            cur->phase = ENDING_TEXT_PHASE_CHANGE_SCENE;
        }
        break;
    case ENDING_TEXT_PHASE_CHANGE_SCENE:
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        cur->phase = ENDING_TEXT_PHASE_WAIT_COVERED;
        break;
#endif
    case ENDING_TEXT_PHASE_WAIT_COVERED:
        if (sceneTransition.covered) {
            cur->parent->childResult = 1;
            removeCurrentDrawingItem();
            cur->phase = ENDING_TEXT_PHASE_SETUP;
        }
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        CUR_NODE()->parent->childResult = 1;
        removeCurrentDrawingItem();
        cur->phase = ENDING_TEXT_PHASE_SETUP;
    }
}
