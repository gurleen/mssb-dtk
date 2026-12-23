#include "menus/challenge/challenge_shop.h"
#include "main/sound/jukebox.h"
#include "main/sound/sound_ids.h"
#include "main/system/scene_task_list.h"
#include "menus/challenge/challenge_work.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/challenge/challenge_tables.h"
#include "main/challenge/challenge_progress.h"
#include "main/frontend/mb_subfunc.h"
#include "main/sound/menu_sound.h"
#include "main/sound/sound_setup.h"
#include "menus/challenge/challenge_board.h"
#include "menus/challenge/challenge_common.h"
#include "menus/challenge/challenge_map_events.h"
#include "menus/challenge/challenge_save_select.h"
#include "menus/challenge/challenge_script.h"
#include "menus/challenge/challenge_windows.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/options/options_ui.h"
#include "menus/system/menu_camera.h"
#include "musyx/musyx.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_text_3C03C
#include "header_rep_data.h"

typedef enum ChallengeNoticePhase {
    NOTICE_PHASE_SHOW,
    NOTICE_PHASE_TIMER,
    NOTICE_PHASE_WAIT_PRESS,
    NOTICE_PHASE_FINISH,
} ChallengeNoticePhase;

typedef enum ChallengePanPhase {
    PAN_PHASE_START,
    PAN_PHASE_MOVE,
    PAN_PHASE_HOLD,
    PAN_PHASE_FINISH,
} ChallengePanPhase;

typedef enum ChallengeShopPhase {
    SHOP_PHASE_OPEN,
    SHOP_PHASE_SHOW_SLOT,
    SHOP_PHASE_BROWSE,
    SHOP_PHASE_AFTER_MOVE,
    SHOP_PHASE_PURCHASE_WAIT,
    SHOP_PHASE_PAY,
    SHOP_PHASE_AFTER_PAY,
    SHOP_PHASE_ASK_CONFIRM,
    SHOP_PHASE_CONFIRM_WAIT,
    SHOP_PHASE_GOODBYE,
    SHOP_PHASE_CLOSE_WINDOWS,
    SHOP_PHASE_NEW_STAR_ITEMS,
    SHOP_PHASE_FINISH,
} ChallengeShopPhase;

typedef enum ChallengeStarItemPhase {
    STAR_ITEM_PHASE_SETUP,
    STAR_ITEM_PHASE_DELAY,
    STAR_ITEM_PHASE_SHOW,
    STAR_ITEM_PHASE_SHOW_TIMER,
    STAR_ITEM_PHASE_WAIT_PRESS,
    STAR_ITEM_PHASE_NEXT,
    // 6 is not used here: nothing in this task sets it, and its case does nothing.
    STAR_ITEM_PHASE_FINISH = 7,
} ChallengeStarItemPhase;

typedef enum ChallengeWaitAPhase {
    WAIT_AB_PHASE_START,
    WAIT_AB_PHASE_DELAY,
    WAIT_AB_PHASE_PRESS,
    WAIT_AB_PHASE_FINISH,
} ChallengeWaitAPhase;

typedef enum ChallengeEndingTeamPhase {
    ENDING_TEAM_PHASE_SETUP,
    ENDING_TEAM_PHASE_SHOW_TEAM,
    ENDING_TEAM_PHASE_SHOW_OVERLAY,
    ENDING_TEAM_PHASE_OVERLAY_HOLD, // the captain's voice plays during this step
    // 4 and 5 are waits between the voice and the finish. Their jobs are not clear, so they stay numbers.
    ENDING_TEAM_PHASE_FINISH = 6,
} ChallengeEndingTeamPhase;

typedef enum ChallengeNewSuperstarPhase {
    NEW_SUPERSTAR_PHASE_SETUP,
    NEW_SUPERSTAR_PHASE_DELAY,
    NEW_SUPERSTAR_PHASE_SHOW,
    NEW_SUPERSTAR_PHASE_SHOW_TIMER,
    NEW_SUPERSTAR_PHASE_WAIT_PRESS,
    NEW_SUPERSTAR_PHASE_NEXT,
    NEW_SUPERSTAR_PHASE_FINISH,
} ChallengeNewSuperstarPhase;

typedef enum ChallengeMeetOpponentPhase {
    MEET_OPPONENT_PHASE_SETUP,
    MEET_OPPONENT_PHASE_CHECK_MET,
    MEET_OPPONENT_PHASE_GREET_WAIT,
    MEET_OPPONENT_PHASE_FINISH,
} ChallengeMeetOpponentPhase;


static inline u16 pressedButtons(void) {
    return g_PadInput[menuWork->activePort].trg;
}

static inline void endIfSkipped(ChallengeTask *item) {
    if (menuWork->skipEvent == 1) {
        ((ChallengeTask *)currentDrawingItem)->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = 0;
    }
}

static inline void setNextAreaIfOpen(s16 area, s32 node) {
    ChallengeMapNode *nodes = challengeState->mapNodes;

    if (area == nodes[node].area && nodes[node].state == CHALLENGE_NODE_STATE_LOCKED) {
        menuWork->nextArea = area;
    }
}

#define CHALLENGE_FLAG(k) (challengeState->itemOwned[k])

#define CHALLENGE_FLAGS_ALL_SET() \
    (CHALLENGE_FLAG(0) && CHALLENGE_FLAG(1) && CHALLENGE_FLAG(2) && CHALLENGE_FLAG(3) && \
           CHALLENGE_FLAG(4) && CHALLENGE_FLAG(5) && CHALLENGE_FLAG(6) && CHALLENGE_FLAG(7) && \
           CHALLENGE_FLAG(8) && CHALLENGE_FLAG(9) && CHALLENGE_FLAG(10) && CHALLENGE_FLAG(11) && \
           CHALLENGE_FLAG(12) && CHALLENGE_FLAG(13) && CHALLENGE_FLAG(14) && CHALLENGE_FLAG(15) && \
           CHALLENGE_FLAG(16) && CHALLENGE_FLAG(17) && CHALLENGE_FLAG(18))

static inline void setIfNotRecruited(s32 index, s32 charID) {
    if (challenge_isCharRecruited(charID) == 0) {
        menuWork->shopSlots[index] = SHOP_SLOT_LOCKED;
    }
}

static inline void showSlotMessage(void) {
    s16 slot = menuWork->shopSelected;

    if (menuWork->shopSlots[slot] == SHOP_SLOT_LOCKED) {
        menuMessage_setScript(0x26C, 0);
    } else {
        menuMessage_setScript(slot + 0x26D, 0);
    }
}

static inline u16 repeatButtons(void) {
    return g_PadInput[menuWork->activePort].rep;
}

void challenge_waitForAOrBTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case WAIT_AB_PHASE_START:
        item->timer = 0x14;
        item->phase = WAIT_AB_PHASE_DELAY;
        break;
    case WAIT_AB_PHASE_DELAY:
        if (item->timer-- == 0) {
            item->phase = WAIT_AB_PHASE_PRESS;
        }
        break;
    case WAIT_AB_PHASE_PRESS:
        if (pressedButtons() & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            item->timer = 0x32;
            item->phase = WAIT_AB_PHASE_FINISH;
        }
        break;
    case WAIT_AB_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = WAIT_AB_PHASE_START;
        break;
    }

    endIfSkipped(item);
}

void challenge_showFirstClearNoticeTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case NOTICE_PHASE_SHOW:
        SHOW_GROUP(ENDING_GROUP_FIRST_CLEAR_NOTICE) = 1;
        item->timer = 0x10;
        playChallengeSound(CHALLENGE_SOUND_UNLOCK);
        item->phase = NOTICE_PHASE_TIMER;
        break;
    case NOTICE_PHASE_TIMER:
        if (item->timer-- == 0) {
            item->phase = NOTICE_PHASE_WAIT_PRESS;
        }
        break;
    case NOTICE_PHASE_WAIT_PRESS:
        if (pressedButtons() & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            HIDE_GROUP(ENDING_GROUP_FIRST_CLEAR_NOTICE) = 1;
            item->timer = 0x10;
            item->phase = NOTICE_PHASE_FINISH;
        }
        break;
    case NOTICE_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = NOTICE_PHASE_SHOW;
        break;
    }

    endIfSkipped(item);
}

void challenge_showHardestClearNoticeTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case NOTICE_PHASE_SHOW:
        SHOW_GROUP(ENDING_GROUP_HARDEST_CLEAR_NOTICE) = 1;
        item->timer = 0x10;
        playChallengeSound(CHALLENGE_SOUND_UNLOCK);
        item->phase = NOTICE_PHASE_TIMER;
        break;
    case NOTICE_PHASE_TIMER:
        if (item->timer-- == 0) {
            item->phase = NOTICE_PHASE_WAIT_PRESS;
        }
        break;
    case NOTICE_PHASE_WAIT_PRESS:
        if (pressedButtons() & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            HIDE_GROUP(ENDING_GROUP_HARDEST_CLEAR_NOTICE) = 1;
            item->timer = 0x10;
            item->phase = NOTICE_PHASE_FINISH;
        }
        break;
    case NOTICE_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = NOTICE_PHASE_SHOW;
        break;
    }

    endIfSkipped(item);
}

void challenge_showCaptainUnlockedTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    u8 *settings = (u8 *)&g_d_GameSettings;
    s8 phase = item->phase;

    switch (phase) {
    case NOTICE_PHASE_SHOW: {
        u8 *flag = settings + challengeCaptainUnlockIndex[challengeState->captain];

        if (*(flag += OFFSET_OF(GameInitVariables, characterUnlocked)) == 0) {
            *flag = 1;
            SHOW_GROUP(ENDING_GROUP_CAPTAIN_UNLOCKED) = 1;
            item->timer = 0x10;
            playChallengeSound(CHALLENGE_SOUND_UNLOCK);
            item->phase = NOTICE_PHASE_TIMER;
        } else {
            item->phase = NOTICE_PHASE_FINISH;
        }
        break;
    }
    case NOTICE_PHASE_TIMER:
        if (item->timer-- == 0) {
            item->phase = NOTICE_PHASE_WAIT_PRESS;
        }
        break;
    case NOTICE_PHASE_WAIT_PRESS:
        if (pressedButtons() & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            HIDE_GROUP(ENDING_GROUP_CAPTAIN_UNLOCKED) = 1;
            item->timer = 0x10;
            item->phase = NOTICE_PHASE_FINISH;
        }
        break;
    case NOTICE_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = NOTICE_PHASE_SHOW;
        break;
    }

    endIfSkipped(item);
}

void challenge_showEndingTeamTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case ENDING_TEAM_PHASE_SETUP:
        challenge_buildEndingTeamLists();
        SHOW_GROUP(ENDING_GROUP_TEAM) = 1;
        item->timer = 0x12C;
        item->phase = ENDING_TEAM_PHASE_SHOW_TEAM;
        break;
    case ENDING_TEAM_PHASE_SHOW_TEAM:
        if (item->timer == 0x118) {
            playChallengeSound(CHALLENGE_SOUND_ENDING_TEAM);
        }
        if (item->timer-- == 0) {
            item->timer = DEMO_VALUE(0xF0, 0x64);
            item->phase = ENDING_TEAM_PHASE_SHOW_OVERLAY;
        }
        break;
    case ENDING_TEAM_PHASE_SHOW_OVERLAY:
        if (item->timer-- == 0) {
            largeMenuTable->flags[MENU_REQUEST_REFRESH][ENDING_GROUP_TEAM] = 1;
            smallMenuTable->flags[MENU_REQUEST_SHOW][1] = 1;
            item->timer = challengeEndingOverlayCloseFrames[challengeState->difficulty][challengeState->captain];
            item->phase = ENDING_TEAM_PHASE_OVERLAY_HOLD;
        }
        break;
    case ENDING_TEAM_PHASE_OVERLAY_HOLD:
        if (item->timer == 0x32) {
            playChallengeSound(challengeCaptainWinVoices[challengeState->captain]);
        }
        if (item->timer == 0x32) {
            playStream(0xC);
        }
        if (item->timer-- == 0) {
            item->timer = DEMO_VALUE(0x168, 0xB4);
            item->phase = 4;
        }
        break;
    case 4:
        if (item->timer-- == 0) {
            item->timer = 0x32;
            item->phase = 5;
        }
        break;
    case 5:
        if (item->timer-- == 0) {
            item->phase = ENDING_TEAM_PHASE_FINISH;
        }
        break;
    case ENDING_TEAM_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = ENDING_TEAM_PHASE_SETUP;
        break;
    }

    endIfSkipped(item);
}

void challenge_showNewSuperstarsTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case NEW_SUPERSTAR_PHASE_SETUP:
        challenge_listNewSuperstars();
        menuWork->newSuperstarSelected = 0;
        item->timer = 1;
        if (menuWork->newSuperstarCount == 0) {
            item->phase = NEW_SUPERSTAR_PHASE_FINISH;
        } else {
            item->phase = NEW_SUPERSTAR_PHASE_DELAY;
        }
        break;
    case NEW_SUPERSTAR_PHASE_DELAY:
        if (item->timer-- == 0) {
            item->phase = NEW_SUPERSTAR_PHASE_SHOW;
        }
        break;
    case NEW_SUPERSTAR_PHASE_SHOW:
        if (challengeState->isEndingScene != 0) {
            SHOW_GROUP(ENDING_GROUP_NEW_SUPERSTAR) = 1;
        } else {
            SHOW_GROUP(MAP_GROUP_NEW_SUPERSTAR) = 1;
        }
        item->timer = 0xC;
        playChallengeSound(CHALLENGE_SOUND_UNLOCK);
        item->phase = NEW_SUPERSTAR_PHASE_SHOW_TIMER;
        break;
    case NEW_SUPERSTAR_PHASE_SHOW_TIMER:
        if (item->timer-- == 0) {
            item->phase = NEW_SUPERSTAR_PHASE_WAIT_PRESS;
        }
        break;
    case NEW_SUPERSTAR_PHASE_WAIT_PRESS:
        if (pressedButtons() & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            if (challengeState->isEndingScene != 0) {
                HIDE_GROUP(ENDING_GROUP_NEW_SUPERSTAR) = 1;
            } else {
                HIDE_GROUP(MAP_GROUP_NEW_SUPERSTAR) = 1;
            }
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->timer = 0xC;
            item->phase = NEW_SUPERSTAR_PHASE_NEXT;
        }
        break;
    case NEW_SUPERSTAR_PHASE_NEXT:
        menuWork->newSuperstarSelected++;
        if (menuWork->newSuperstarCount <= menuWork->newSuperstarSelected) {
            item->phase = NEW_SUPERSTAR_PHASE_FINISH;
        } else {
            item->phase = NEW_SUPERSTAR_PHASE_SHOW;
        }
        break;
    case NEW_SUPERSTAR_PHASE_FINISH:
        challenge_applyNewSuperstars();
        ((ChallengeTask *)currentDrawingItem)->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = NEW_SUPERSTAR_PHASE_SETUP;
        break;
    }

    endIfSkipped(item);
}

void challengeShop_task(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case SHOP_PHASE_OPEN:
        challenge_backupOwnedItems();
        challenge_backupStarMissions();
        challengeShop_updateSlots();
        menuWork->shopSelected = CHALLENGE_SHOP_ITEM_NICE_BAT;
        menuWork->shopScroll = 0;
        menuWork->shopCursorRow = 0;
        menuWork->shopItemCount = CHALLENGE_SHOP_ITEM_COUNT;
        item->timer = 0x12;
        SHOW_GROUP(MAP_GROUP_SHOP) = 1;
        item->phase = SHOP_PHASE_SHOW_SLOT;
        break;
    case SHOP_PHASE_SHOW_SLOT:
        if (item->timer-- == 0) {
            showSlotMessage();
            item->phase = SHOP_PHASE_BROWSE;
        }
        break;
    case SHOP_PHASE_BROWSE:
        if (repeatButtons() == INPUT_BUTTON_UP || repeatButtons() == INPUT_BUTTON_DOWN) {
            largeMenuTable->flags[MENU_REQUEST_REFRESH][MAP_GROUP_SHOP] = 1;
            menuList_moveCursor(&menuWork->shopCursorRow, &menuWork->shopScroll, menuWork->shopItemCount, 6, 9);
            menuWork->shopSelected = menuWork->shopCursorRow + menuWork->shopScroll;
            showSlotMessage();
            item->phase = SHOP_PHASE_AFTER_MOVE;
        } else {
            u16 buttons;

            menuWork->shopSelected = menuWork->shopCursorRow + menuWork->shopScroll;
            buttons = pressedButtons();
            if (buttons & INPUT_BUTTON_A) {
                s16 slot = menuWork->shopSelected;

                if (menuWork->shopSlots[slot] == SHOP_SLOT_LOCKED) {
                    menuMessage_setScript(0x267, 0);
                    sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                } else if (menuWork->shopSlots[slot] == SHOP_SLOT_PURCHASED) {
                    menuMessage_setScript(0x269, 0);
                    sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                } else if (menuWork->shopSlots[slot] == SHOP_SLOT_AVAILABLE &&
                           challengeShopItemPrices[slot][challengeState->difficulty] >
                               challengeState->coins) {
                    menuMessage_setScript(0x268, 0);
                    sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
#if VERSION >= VERSION_JP // the demos let the player buy the item he already holds
                } else if (challengeState->currentShopItem == slot && challengeShopItemIsEquippable[slot] == 1) {
                    menuMessage_setScript(0x269, 0);
                    sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
#endif
                } else {
                    item->phase = SHOP_PHASE_ASK_CONFIRM;
                }
            } else if (buttons & INPUT_BUTTON_B) {
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
                HIDE_GROUP(MAP_GROUP_SHOP) = 1;
                item->phase = SHOP_PHASE_GOODBYE;
            }
        }
        break;
    case SHOP_PHASE_ASK_CONFIRM:
        if (challengeState->currentShopItem == CHALLENGE_SHOP_ITEM_NONE || challengeShopItemIsEquippable[menuWork->shopSelected] == 0) {
            menuMessage_start(0x264);
        } else {
            menuMessage_start(0x265);
        }
        item->childResult = 0;
        item->phase = SHOP_PHASE_CONFIRM_WAIT;
        break;
    case SHOP_PHASE_CONFIRM_WAIT:
        if (item->childResult == 1 && menuWork->choice == 0) {
            largeMenuTable->flags[MENU_REQUEST_RELOAD][MAP_GROUP_SHOP] = 1;
            menuMessage_setScript(0x26A, 0);
            if (challengeShopItemIsEquippable[menuWork->shopSelected] == 1) {
                largeMenuTable->flags[MENU_REQUEST_RELOAD][MAP_GROUP_HUD_HELD_ITEM] = 1;
                challengeState->itemEquipped = 1;
                challengeState->currentShopItem = menuWork->shopSelected;
            }
            challengeState->itemOwned[menuWork->shopSelected] = 1;
            challengeShop_updateSlots();
            if (menuWork->shopSelected == CHALLENGE_SHOP_ITEM_SECRET_MAP) {
                menuWork->secretMapBought = 1;
            }
            menuWork->boughtShopItem = 1;
            menuWork->lastBoughtItem = menuWork->shopSelected;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_SHOP_BUY);
            item->timer = 0x10;
            item->phase = SHOP_PHASE_PURCHASE_WAIT;
        } else if (item->childResult == 1 && menuWork->choice == 1) {
            showSlotMessage();
            item->phase = SHOP_PHASE_BROWSE;
        }
        break;
    case SHOP_PHASE_AFTER_MOVE:
        item->phase = SHOP_PHASE_BROWSE;
        break;
    case SHOP_PHASE_PURCHASE_WAIT:
        if (item->timer-- == 0) {
            item->phase = SHOP_PHASE_PAY;
        }
        break;
    case SHOP_PHASE_PAY:
        challenge_addCoins(-challengeShopItemPrices[menuWork->shopSelected][challengeState->difficulty]);
        if (challengeState->previousCoins > 0) {
            ChallengeTask *node = (ChallengeTask *)insertSceneTask(mapEvent_countCoinsDown, 2);

            node->phase = 0;
            item->childResult = 0;
        } else {
            item->childResult = 1;
        }
        item->phase = SHOP_PHASE_AFTER_PAY;
        break;
    case SHOP_PHASE_AFTER_PAY:
        if (item->childResult == 1) {
            if (challengeShopItemIsEquippable[menuWork->shopSelected] == 1) {
                challengeState->previousShopItem = challengeState->currentShopItem;
            }
            item->phase = SHOP_PHASE_BROWSE;
        }
        break;
    case SHOP_PHASE_GOODBYE:
        challenge_checkStarItemMissions();
        challenge_checkShopPurchaseMissions();
        challenge_showMissionsByStarCount();
        menuMessage_start(0x26B);
        item->childResult = 0;
        item->phase = SHOP_PHASE_CLOSE_WINDOWS;
        break;
    case SHOP_PHASE_CLOSE_WINDOWS:
        if (item->childResult == 1) {
            ChallengeTask *node;

            HIDE_GROUP(MAP_GROUP_WINDOW_0) = 1;
            HIDE_GROUP(MAP_GROUP_WINDOW_0_ARROW) = 1;
            HIDE_GROUP(MAP_GROUP_WINDOW_0_PORTRAIT) = 1;
            menuWork->bubbleKind[0] = MESSAGE_BUBBLE_ROUND;
            menuWork->windowVisible[0] = 0;
            HIDE_GROUP(MAP_GROUP_CHOICES) = 1;
            HIDE_GROUP(MAP_GROUP_WINDOW_0_TEXT) = 1;
            HIDE_GROUP(MAP_GROUP_WINDOW_1_TEXT) = 1;
            node = (ChallengeTask *)insertSceneTask(menuMessage_closeWindowsTask, 2);
            node->phase = 0;
            item->childResult = 0;
            item->phase = SHOP_PHASE_NEW_STAR_ITEMS;
        }
        break;
    case SHOP_PHASE_NEW_STAR_ITEMS:
        if (item->childResult == 1) {
            ChallengeTask *node = (ChallengeTask *)insertSceneTask(challengeShop_showNewStarItemsTask, 2);

            node->phase = 0;
            item->childResult = 0;
            item->phase = SHOP_PHASE_FINISH;
        }
        break;
    case SHOP_PHASE_FINISH:
        if (item->childResult == 1) {
            item->parent->childResult = 1;
            removeCurrentDrawingItem();
            item->phase = SHOP_PHASE_OPEN;
        }
        break;
    }

    endIfSkipped(item);
}

void challengeShop_updateSlots(void) {
    s32 i;

    for (i = 0; i < CHALLENGE_SHOP_ITEM_COUNT; i++) {
        menuWork->shopSlots[i] = SHOP_SLOT_AVAILABLE;
    }

    challenge_countRecruitedCharacters();

    for (i = 0; i < CHALLENGE_SHOP_ITEM_COUNT; i++) {
        if (challengeShopItemIsEquippable[i] == 1) {
            if (i == CHALLENGE_SHOP_ITEM_BUDDY_EMBLEM && challengeState->bowserJrWins == 0) {
                menuWork->shopSlots[i] = SHOP_SLOT_LOCKED;
            } else if (i == CHALLENGE_SHOP_ITEM_SUPERSTAR && !CHALLENGE_FLAGS_ALL_SET()) {
                menuWork->shopSlots[i] = SHOP_SLOT_LOCKED;
            }
        } else if (challengeShopItemIsEquippable[i] == 0 && challengeState->itemOwned[i] == 1) {
            menuWork->shopSlots[i] = SHOP_SLOT_PURCHASED;
        } else if (challengeShopItemIsEquippable[i] == 0 && challengeState->itemOwned[i] == 0) {
            switch (i) {
            case CHALLENGE_SHOP_ITEM_RED_FIREBALL:
                setIfNotRecruited(i, CHAR_ID_MARIO);
                break;
            case CHALLENGE_SHOP_ITEM_LOVELY_HEART:
                setIfNotRecruited(i, CHAR_ID_PEACH);
                break;
            case CHALLENGE_SHOP_ITEM_GNARLY_GARLIC:
                setIfNotRecruited(i, CHAR_ID_WARIO);
                break;
            case CHALLENGE_SHOP_ITEM_EGG:
                setIfNotRecruited(i, CHAR_ID_YOSHI);
                break;
            case CHALLENGE_SHOP_ITEM_KING_BANANA:
                setIfNotRecruited(i, CHAR_ID_DK);
                break;
            case CHALLENGE_SHOP_ITEM_BULLET_BILL:
                setIfNotRecruited(i, CHAR_ID_BOWSER);
                break;
            case CHALLENGE_SHOP_ITEM_GREEN_FIREBALL:
                setIfNotRecruited(i, CHAR_ID_LUIGI);
                break;
            case CHALLENGE_SHOP_ITEM_PRETTY_FLOWERS:
                setIfNotRecruited(i, CHAR_ID_DAISY);
                break;
            case CHALLENGE_SHOP_ITEM_WHISKERED_EGGPLANT:
                setIfNotRecruited(i, CHAR_ID_WALUIGI);
                break;
            case CHALLENGE_SHOP_ITEM_PINK_EGG:
                setIfNotRecruited(i, CHAR_ID_BIRDO);
                break;
            case CHALLENGE_SHOP_ITEM_CHIMP_BANANA:
                setIfNotRecruited(i, CHAR_ID_DIDDY);
                break;
            case CHALLENGE_SHOP_ITEM_JR_MASK:
                setIfNotRecruited(i, CHAR_ID_BOWSERJR);
                break;
            case CHALLENGE_SHOP_ITEM_SECRET_MAP:
                if (challengeState->minigameOpponentsBeatenBits != CHALLENGE_ALL_MINIGAME_OPPONENTS) {
                    menuWork->shopSlots[i] = SHOP_SLOT_LOCKED;
                }
                break;
            }
        }
    }
}

void challengeShop_showNewStarItemsTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case STAR_ITEM_PHASE_SETUP:
        menuWork->newStarItemIndex = 0;
        challenge_listNewStarItems();
        if (menuWork->newStarItemCount > 0) {
            item->timer = 1;
            item->phase = STAR_ITEM_PHASE_DELAY;
        } else {
            item->phase = STAR_ITEM_PHASE_FINISH;
        }
        break;
    case STAR_ITEM_PHASE_DELAY:
        if (item->timer-- == 0) {
            item->phase = STAR_ITEM_PHASE_SHOW;
        }
        break;
    case STAR_ITEM_PHASE_SHOW:
        SHOW_GROUP(MAP_GROUP_NEW_STAR_ITEM) = 1;
        playChallengeSound(CHALLENGE_SOUND_UNLOCK);
        item->timer = 0xA;
        item->phase = STAR_ITEM_PHASE_SHOW_TIMER;
        break;
    case STAR_ITEM_PHASE_SHOW_TIMER:
        if (item->timer-- == 0) {
            item->phase = STAR_ITEM_PHASE_WAIT_PRESS;
        }
        break;
    case STAR_ITEM_PHASE_WAIT_PRESS: {
        u16 buttons = pressedButtons();

        if (buttons & INPUT_BUTTON_A) {
            HIDE_GROUP(MAP_GROUP_NEW_STAR_ITEM) = 1;
            item->timer = 0xA;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            item->phase = STAR_ITEM_PHASE_NEXT;
        } else if (buttons & INPUT_BUTTON_B) {
            HIDE_GROUP(MAP_GROUP_NEW_STAR_ITEM) = 1;
            item->timer = 0xA;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
            item->phase = STAR_ITEM_PHASE_NEXT;
        }
        break;
    }
    case STAR_ITEM_PHASE_NEXT:
        if (item->timer-- == 0) {
            menuWork->newStarItemIndex++;
            if (menuWork->newStarItemIndex == menuWork->newStarItemCount) {
                item->phase = STAR_ITEM_PHASE_FINISH;
            } else {
                item->phase = STAR_ITEM_PHASE_SHOW;
            }
        }
        break;
    case 6:
        break;
    case STAR_ITEM_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = STAR_ITEM_PHASE_SETUP;
        break;
    }

    endIfSkipped(item);
}

void challenge_meetMinigameOpponentTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case MEET_OPPONENT_PHASE_SETUP:
        item->timer = 1;
        item->phase = MEET_OPPONENT_PHASE_CHECK_MET;
        break;
    case MEET_OPPONENT_PHASE_CHECK_MET:
        if (item->timer-- == 0) {
            ChallengeState *challenge = challengeState;
            s32 opponent = challenge->minigameOpponent;

            if (challenge->minigameOpponentMet[opponent] == 0) {
                challenge->minigameOpponentMet[opponent] = 1;
                item->timer = 0x3C;
                mapActor_setState(challengeState->opponentCaptain, MAP_ACTOR_STATE_GREET_PLAYER);
                item->phase = MEET_OPPONENT_PHASE_GREET_WAIT;
            } else {
                item->phase = MEET_OPPONENT_PHASE_FINISH;
            }
        }
        break;
    case MEET_OPPONENT_PHASE_GREET_WAIT:
        if (item->timer-- == 0) {
            item->phase = MEET_OPPONENT_PHASE_FINISH;
        }
        break;
    case MEET_OPPONENT_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = MEET_OPPONENT_PHASE_SETUP;
        break;
    }

    endIfSkipped(item);
}

void challenge_panToNextAreaTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case PAN_PHASE_START:
        item->timer = 1;
        item->phase = PAN_PHASE_MOVE;
        break;
    case PAN_PHASE_MOVE:
        if (item->timer-- == 0) {
            s16 area = challengeAreaOrder[challengeState->captain][challengeState->stage + 1];
            s32 k;

            menuWork->nextArea = CHALLENGE_CAPTAIN_NONE;
            if (challengeAreaOrder[challengeState->captain][challengeState->stage] != CHALLENGE_CAPTAIN_BOWSER) {
                for (k = 0; k < CHALLENGE_MAP_NODE_COUNT; k++) {
                    setNextAreaIfOpen(area, k);
                }
            }

            if (menuWork->nextArea != CHALLENGE_CAPTAIN_NONE) {
                menuCamera_setPreset(0xB);
                menuCamera_setFollowSlot(menuWork->nextArea + MAP_ACTOR_CAMERA_TARGET_FIRST);
                menuCamera_setEyeFollowsSlot(1);
                menuCamera_setSpringPreset(1);
                item->timer = 0x3C;
                item->phase = PAN_PHASE_HOLD;
            } else {
                item->phase = PAN_PHASE_FINISH;
            }
        }
        break;
    case PAN_PHASE_HOLD:
        if (item->timer-- == 0) {
            item->phase = PAN_PHASE_FINISH;
        }
        break;
    case PAN_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = PAN_PHASE_START;
        break;
    }

    endIfSkipped(item);
}

void challenge_panToPlayerTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    s8 phase = item->phase;

    switch (phase) {
    case PAN_PHASE_START:
        item->timer = 1;
        item->phase = PAN_PHASE_MOVE;
        break;
    case PAN_PHASE_MOVE:
        if (item->timer-- == 0) {
            menuCamera_setPreset(0xB);
            menuCamera_setFollowSlot(MAP_ACTOR_PLAYER);
            menuCamera_setEyeFollowsSlot(1);
            menuCamera_setSpringPreset(1);
            item->timer = 0x14;
            item->phase = PAN_PHASE_HOLD;
        }
        break;
    case PAN_PHASE_HOLD:
        if (item->timer-- == 0) {
            item->phase = PAN_PHASE_FINISH;
        }
        break;
    case PAN_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = PAN_PHASE_START;
        break;
    }

    endIfSkipped(item);
}
