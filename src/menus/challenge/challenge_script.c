#include "menus/challenge/challenge_script.h"
#include "main/text/text.h"
#include "game/match_setup/match_loading.h"
#include "main/graphics/graphic.h"
#include "Dolphin/vec.h"
#include "main/system/scene_task_list.h"
#include "game/challenge/star_mission_data.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/challenge/challenge_progress.h"
#include "menus/challenge/challenge_player_growth.h"
#include "menus/challenge/challenge_shop.h"
#include "menus/challenge/challenge_map_events.h"
#include "menus/challenge/challenge_windows.h"
#include "menus/challenge/challenge_common.h"
#include "menus/challenge/challenge_save_select.h"
#include "menus/challenge/challenge_work.h"
#include "HugeAnimStruct.h"
#include "menus/challenge/challenge_tables.h"
#include "main/file/dvd_cancel.h"
#include "main/frontend/menu_header.h"
#include "menus/system/menu_work_buffer.h"
#include "main/file/dvdsys.h"
#include "main/model/model.h"
#include "main/sound/menu_sound.h"
#include "menus/challenge/challenge_board.h"
#include "menus/challenge/challenge_map_warp.h"
#include "menus/challenge/challenge_screen.h"
#include "menus/character_select/character_select_overlay.h"
#include "Dolphin/stl.h"

typedef enum ChallengeScriptTaskPhase {
    SCRIPT_TASK_SETUP = 0,
    SCRIPT_TASK_RUN = 1,
    SCRIPT_TASK_FINISH = 2,
} ChallengeScriptTaskPhase;

s32 challengeScript0[44] = {
    CS_BEGIN,
    CS_PLAY_ANIM(1),
    CS_WAIT_ANIM,
    CS_PLAY_ANIM(2),
    CS_WAIT_ANIM_FRAME(100),
    CS_SHOW_TEXT_4(US_JP(926, 930)),
    CS_WAIT_ANIM_FRAME(330),
    CS_HIDE_TEXT_4,
    CS_WAIT_ANIM_FRAME(700),
    CS_SHOW_TEXT_4(US_JP(927, 931)),
    CS_WAIT_ANIM,
    CS_HIDE_TEXT_4,
    CS_SHOW_GROUP_3,
    CS_WAIT(80),
    CS_SHOW_TEXT_5(US_JP(928, 932)),
    CS_WAIT(80),
    CS_HIDE_TEXT_5,
    CS_WAIT(1),
    CS_SHOW_TEXT_5(US_JP(929, 933)),
    CS_WAIT(80),
    CS_HIDE_TEXT_5,
    CS_WAIT(1),
    CS_SHOW_TEXT_5(US_JP(930, 934)),
    CS_WAIT(120),
    CS_HIDE_TEXT_5,
    CS_WAIT(1),
    CS_END,
};

s32 challengeScript1[48] = {
    CS_BEGIN,
    CS_PLAY_ANIM(1),
    CS_WAIT_ANIM,
    CS_PLAY_ANIM(2),
    CS_WAIT_ANIM_FRAME(100),
    CS_SHOW_TEXT_4(US_JP(936, 940)),
    CS_WAIT_ANIM_FRAME(330),
    CS_HIDE_TEXT_4,
    CS_WAIT_ANIM_FRAME(700),
    CS_WAIT(80),
    CS_SHOW_TEXT_4(US_JP(937, 941)),
    CS_WAIT(80),
    CS_WAIT_ANIM,
    CS_HIDE_TEXT_4,
    CS_SHOW_GROUP_3,
    CS_WAIT(80),
    CS_SHOW_TEXT_5(US_JP(938, 942)),
    CS_WAIT(60),
    CS_HIDE_TEXT_5,
    CS_WAIT(1),
    CS_SHOW_TEXT_5(US_JP(939, 943)),
    CS_WAIT(60),
    CS_HIDE_TEXT_5,
    CS_WAIT(1),
    CS_SHOW_TEXT_5(US_JP(940, 944)),
    CS_WAIT(60),
    CS_HIDE_TEXT_5,
    CS_WAIT(1),
    CS_END,
};

s32 challengeScript2[4] = {
    CS_BEGIN,
    CS_MESSAGE_27,
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript3[4] = {
    CS_BEGIN,
    CS_MESSAGE_30,
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript4[2] = {
    CS_BEGIN,
    CS_END,
};

s32 challengeScript5[18] = {
    CS_BEGIN,
    CS_START_RAISE_CAPTAIN_MARKER,
    CS_WAIT_RAISE_CAPTAIN_MARKER,
    CS_MESSAGE_28,
    CS_WAIT_MESSAGE,
    CS_START_PLAYER_WIN,
    CS_WAIT_PLAYER_WIN,
    CS_START_FINAL_AREA_CUTSCENE,
    CS_WAIT_FINAL_AREA_CUTSCENE,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_74,
    CS_END,
};

s32 challengeScript6[18] = {
    CS_BEGIN,
    CS_START_RAISE_CAPTAIN_MARKER,
    CS_WAIT_RAISE_CAPTAIN_MARKER,
    CS_MESSAGE_28,
    CS_WAIT_MESSAGE,
    CS_START_PLAYER_WIN,
    CS_WAIT_PLAYER_WIN,
    CS_START_FINAL_AREA_CUTSCENE_BOWSER,
    CS_WAIT_FINAL_AREA_CUTSCENE_BOWSER,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_74,
    CS_END,
};

s32 challengeScript7[14] = {
    CS_BEGIN,
    CS_MESSAGE_29,
    CS_WAIT_MESSAGE,
    CS_START_PLAYER_LOSE,
    CS_WAIT_PLAYER_LOSE,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_74,
    CS_END,
};

s32 challengeScript8[14] = {
    CS_BEGIN,
    CS_MESSAGE_72,
    CS_WAIT_MESSAGE,
    CS_START_PLAYER_TIE,
    CS_WAIT_PLAYER_TIE,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_74,
    CS_END,
};

s32 challengeScript9[17] = {
    CS_BEGIN,
    CS_MESSAGE_31,
    CS_WAIT_MESSAGE,
    CS_START_BOWSERJR_RUN_AWAY,
    CS_WAIT_BOWSERJR_RUN_AWAY,
    CS_WAIT_COUNTER,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_START_PLAYER_WALK,
    CS_WAIT_PLAYER_WALK,
    CS_75,
    CS_END,
};

s32 challengeScript10[16] = {
    CS_BEGIN,
    CS_MESSAGE_32,
    CS_WAIT_MESSAGE,
    CS_START_BOWSERJR_RUN_AWAY,
    CS_WAIT_BOWSERJR_RUN_AWAY,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_START_PLAYER_WALK,
    CS_WAIT_PLAYER_WALK,
    CS_75,
    CS_END,
};

s32 challengeScript11[16] = {
    CS_BEGIN,
    CS_MESSAGE_73,
    CS_WAIT_MESSAGE,
    CS_START_BOWSERJR_RUN_AWAY,
    CS_WAIT_BOWSERJR_RUN_AWAY,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_START_USE_UP_ITEM,
    CS_WAIT_USE_UP_ITEM,
    CS_START_PLAYER_WALK,
    CS_WAIT_PLAYER_WALK,
    CS_75,
    CS_END,
};

s32 challengeScript12[14] = {
    CS_BEGIN,
    CS_START_PLAYER_BEATS_HOST,
    CS_WAIT_PLAYER_BEATS_HOST,
    CS_START_COIN_RESULTS,
    CS_WAIT_COIN_RESULTS,
    CS_START_COUNT_COINS_UP,
    CS_WAIT_COUNT_COINS_UP,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_76,
    CS_END,
};

s32 challengeScript13[14] = {
    CS_BEGIN,
    CS_START_HOST_BEATS_PLAYER,
    CS_WAIT_HOST_BEATS_PLAYER,
    CS_START_COIN_RESULTS,
    CS_WAIT_COIN_RESULTS,
    CS_START_COUNT_COINS_DOWN,
    CS_WAIT_COUNT_COINS_DOWN,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_76,
    CS_END,
};

s32 challengeScript14[12] = {
    CS_BEGIN,
    CS_START_PLAYER_TIES_HOST,
    CS_WAIT_PLAYER_TIES_HOST,
    CS_START_COIN_RESULTS,
    CS_WAIT_COIN_RESULTS,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_76,
    CS_END,
};

s32 challengeScript15[14] = {
    CS_BEGIN,
    CS_START_PLAYER_WIN,
    CS_WAIT_PLAYER_WIN,
    CS_START_COIN_RESULTS,
    CS_WAIT_COIN_RESULTS,
    CS_START_COUNT_COINS_UP,
    CS_WAIT_COUNT_COINS_UP,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_77,
    CS_END,
};

s32 challengeScript16[14] = {
    CS_BEGIN,
    CS_START_PLAYER_LOSE,
    CS_WAIT_PLAYER_LOSE,
    CS_START_COIN_RESULTS,
    CS_WAIT_COIN_RESULTS,
    CS_START_COUNT_COINS_DOWN,
    CS_WAIT_COUNT_COINS_DOWN,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_77,
    CS_END,
};

s32 challengeScript17[14] = {
    CS_BEGIN,
    CS_START_PLAYER_TIE,
    CS_WAIT_PLAYER_TIE,
    CS_START_COIN_RESULTS,
    CS_WAIT_COIN_RESULTS,
    CS_START_COUNT_COINS_DOWN,
    CS_WAIT_COUNT_COINS_DOWN,
    CS_CHECK_COIN_MISSIONS,
    CS_START_POST_GAME_GROWTH,
    CS_WAIT_POST_GAME_GROWTH,
    CS_START_NEW_SUPERSTARS,
    CS_WAIT_NEW_SUPERSTARS,
    CS_77,
    CS_END,
};

s32 challengeScript18[5] = {
    CS_BEGIN,
    CS_MESSAGE(563),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript19[5] = {
    CS_BEGIN,
    CS_MESSAGE(576),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript20[5] = {
    CS_BEGIN,
    CS_MESSAGE(577),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript21[5] = {
    CS_BEGIN,
    CS_MESSAGE(578),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript22[5] = {
    CS_BEGIN,
    CS_MESSAGE(579),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript23[5] = {
    CS_BEGIN,
    CS_MESSAGE(580),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript24[5] = {
    CS_BEGIN,
    CS_MESSAGE(581),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript25[5] = {
    CS_BEGIN,
    CS_MESSAGE(582),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript26[5] = {
    CS_BEGIN,
    CS_MESSAGE(583),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript27[5] = {
    CS_BEGIN,
    CS_MESSAGE(584),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript28[5] = {
    CS_BEGIN,
    CS_MESSAGE(585),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript29[5] = {
    CS_BEGIN,
    CS_MESSAGE(586),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript30[5] = {
    CS_BEGIN,
    CS_MESSAGE(587),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript31[5] = {
    CS_BEGIN,
    CS_MESSAGE(588),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript32[5] = {
    CS_BEGIN,
    CS_MESSAGE(589),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript33[5] = {
    CS_BEGIN,
    CS_MESSAGE(590),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript34[5] = {
    CS_BEGIN,
    CS_MESSAGE(591),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript35[5] = {
    CS_BEGIN,
    CS_MESSAGE(592),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript36[5] = {
    CS_BEGIN,
    CS_MESSAGE(593),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript37[5] = {
    CS_BEGIN,
    CS_MESSAGE(594),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript38[5] = {
    CS_BEGIN,
    CS_MESSAGE(595),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript39[5] = {
    CS_BEGIN,
    CS_MESSAGE(596),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript40[5] = {
    CS_BEGIN,
    CS_MESSAGE(597),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript41[5] = {
    CS_BEGIN,
    CS_MESSAGE(598),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript42[5] = {
    CS_BEGIN,
    CS_MESSAGE(599),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript43[5] = {
    CS_BEGIN,
    CS_MESSAGE(600),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript44[5] = {
    CS_BEGIN,
    CS_MESSAGE(605),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript45[5] = {
    CS_BEGIN,
    CS_MESSAGE(607),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript46[5] = {
    CS_BEGIN,
    CS_MESSAGE(608),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript47[4] = {
    CS_BEGIN,
    CS_START_BREAK_BARRIER,
    CS_WAIT_BREAK_BARRIER,
    CS_END,
};

s32 challengeScript48[5] = {
    CS_BEGIN,
    CS_MESSAGE(609),
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript49[4] = {
    CS_BEGIN,
    CS_START_SHOP,
    CS_WAIT_SHOP,
    CS_END,
};

s32 challengeScript50[2] = {
    CS_BEGIN,
    CS_END,
};

s32 challengeScript51[4] = {
    CS_BEGIN,
    CS_MESSAGE_84,
    CS_WAIT_MESSAGE,
    CS_END,
};

s32 challengeScript52[4] = {
    CS_BEGIN,
    CS_START_WARP,
    CS_WAIT_WARP,
    CS_END,
};

s32 challengeScript53[4] = {
    CS_BEGIN,
    CS_START_WARP_2,
    CS_WAIT_WARP_2,
    CS_END,
};

s32 challengeScript54[4] = {
    CS_BEGIN,
    CS_START_SECRET_MAP,
    CS_WAIT_SECRET_MAP,
    CS_END,
};

s32 *challengeScriptTable[55] = {
    challengeScript0, challengeScript1, challengeScript2, challengeScript3,
    challengeScript4, challengeScript5, challengeScript6, challengeScript7,
    challengeScript8, challengeScript9, challengeScript10, challengeScript11,
    challengeScript12, challengeScript13, challengeScript14, challengeScript15,
    challengeScript16, challengeScript17, challengeScript18, challengeScript19,
    challengeScript20, challengeScript21, challengeScript22, challengeScript23,
    challengeScript24, challengeScript25, challengeScript26, challengeScript27,
    challengeScript28, challengeScript29, challengeScript30, challengeScript31,
    challengeScript32, challengeScript33, challengeScript34, challengeScript35,
    challengeScript36, challengeScript37, challengeScript38, challengeScript39,
    challengeScript40, challengeScript41, challengeScript42, challengeScript43,
    challengeScript44, challengeScript45, challengeScript46, challengeScript47,
    challengeScript48, challengeScript49, challengeScript50, challengeScript51,
    challengeScript52, challengeScript53, challengeScript54,
};

s32 *challengeScriptAltTable[] = {challengeScript1};
s32 challengeScriptBuffer[0x1000];


#define SCRIPT() (menuWork->eventPc)

static inline void advanceScript(s32 words) {
    SCRIPT() += words;
}

static inline void startScriptChild(ChallengeTask *item, void (*callback)(void)) {
    ChallengeTask *child = (ChallengeTask *)insertSceneTask(callback, 2);
    child->phase = 0;
    item->childResult = FALSE;
}

static inline void waitForScriptChild(ChallengeTask *item) {
    if (item->childResult == TRUE) {
        advanceScript(1);
    }
}

static inline void startScriptDialogue(ChallengeTask *item, s16 line, s32 words) {
    menuMessage_start(line);
    item->childResult = FALSE;
    advanceScript(words);
}

// .text:0x00042638 size:0xD0 mapped:0x806816CC
void challenge_backupOwnedItems(void) {
    s32 i;

    for (i = 0; i < (int)ARRAY_COUNT(menuWork->previousItemOwned); i++) {
        menuWork->previousItemOwned[i] = challengeState->itemOwned[i];
    }
}

// .text:0x00042490 size:0x1A8 mapped:0x80681524
void challenge_listNewStarItems(void) {
    s32 i;
    s32 count;

    for (i = 0; i < (int)ARRAY_COUNT(menuWork->previousItemOwned); i++) {
        menuWork->newStarItems[i] = 0;
    }
    count = 0;
    for (i = 0; i < (int)ARRAY_COUNT(menuWork->previousItemOwned); i++) {
        if (menuWork->previousItemOwned[i] == FALSE &&
            challengeState->itemOwned[i] == TRUE && challengeShopItemIsStarItem[i] == TRUE) {
            menuWork->newStarItems[count++] = i;
        }
    }
    menuWork->newStarItemCount = count;
}

// .text:0x00042474 size:0x1C mapped:0x80681508
void challengeScript_resetEventTimer(void) {
    menuWork->eventTimer = 0x78;
}

// .text:0x00042388 size:0xEC mapped:0x8068141C
void challengeScript_runTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case SCRIPT_TASK_SETUP:
        menuWork->eventTimer = 0x78;
        item->phase = SCRIPT_TASK_RUN;
        break;
    case SCRIPT_TASK_RUN:
        if (challengeScript_step() != FALSE) {
            item->phase = SCRIPT_TASK_FINISH;
        }
        break;
    case SCRIPT_TASK_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = SCRIPT_TASK_SETUP;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        ((ChallengeTask *)currentDrawingItem)->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = SCRIPT_TASK_SETUP;
    }
}

// .text:0x000422FC size:0x8C mapped:0x80681390
void challengeScript_load(s32 index) {
    menuWork->eventFinished = FALSE;
    menuWork->eventDelay = 0;
    menuWork->_197690 = 0;
    memcpy(challengeScriptBuffer, challengeScriptTable[index], sizeof(challengeScriptBuffer));
    SCRIPT() = challengeScriptBuffer;
}

// .text:0x00042270 size:0x8C mapped:0x80681304
void challengeScript_loadAlt(s32 index) {
    menuWork->eventFinished = FALSE;
    menuWork->eventDelay = 0;
    menuWork->_197690 = 0;
    memcpy(challengeScriptBuffer, challengeScriptAltTable[index], sizeof(challengeScriptBuffer));
    SCRIPT() = challengeScriptBuffer;
}

// .text:0x00040CB8 size:0x15B8 mapped:0x8067FD4C
s32 challengeScript_step(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;
    ChallengeTask *child;
    s32 line;

    if (menuWork->eventDelay != 0) {
        menuWork->eventDelay--;
        return FALSE;
    }
    for (;;) {
        switch (*SCRIPT()) {
        case CS_OP_BEGIN:
            menuWork->eventFinished = FALSE;
            advanceScript(1);
            continue;
        case CS_OP_END:
            menuWork->eventFinished = TRUE;
            return TRUE;
        case CS_OP_WAIT:
            menuWork->eventDelay = SCRIPT()[1];
            advanceScript(2);
            break;
        case CS_OP_MESSAGE:
            startScriptDialogue(item, SCRIPT()[1], 2);
            continue;
        case CS_OP_MESSAGE_27:
            if (challengeState->finalBowserMatch == 0) {
                E(int, CHALLENGE_CAPTAIN) opponent = challengeState->opponentCaptain;
                if (!(challengeState->captainsMetBits & (1 << opponent))) {
                    line = opponent + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 75;
                } else if (!(challengeState->captainsBeatenBits & (1 << opponent))) {
                    line = opponent + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 147;
                } else if (challengeState->captainLastResult[opponent] == 0) {
                    line = opponent + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 3;
                } else {
                    line = opponent + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 147;
                }
            } else if (challengeState->finalBowserMatchPlayed == 0) {
                line = 556;
            } else {
                line = 557;
            }
            startScriptDialogue(item, line, 1);
            continue;
        case CS_OP_MESSAGE_28:
            if (challenge_isMapCaptainUnrecruited(challengeState->currentNode) == TRUE) {
                line = challengeState->opponentCaptain + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 292;
            } else {
                line = challengeState->opponentCaptain + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 328;
            }
            startScriptDialogue(item, line, 1);
            continue;
        case CS_OP_MESSAGE_72:
            if (challengeState->finalBowserMatch == 0) {
                line = challengeState->opponentCaptain + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 400;
            } else {
                line = 562;
            }
            startScriptDialogue(item, line, 1);
            continue;
        case CS_OP_MESSAGE_29:
            if (challengeState->finalBowserMatch == 0) {
                line = challengeState->opponentCaptain + challengeState->captain * CHALLENGE_CAPTAIN_COUNT + 364;
            } else {
                line = 561;
            }
            startScriptDialogue(item, line, 1);
            continue;
        case CS_OP_MESSAGE_30:
            if (challengeState->bowserJrLastResult == 0) {
                line = challengeState->captain + challengeState->bowserJrWins * CHALLENGE_CAPTAIN_COUNT +436;
            } else {
                line = challengeState->captain + challengeState->bowserJrLosses * CHALLENGE_CAPTAIN_COUNT +460;
            }
            startScriptDialogue(item, line, 1);
            continue;
        case CS_OP_MESSAGE_31:
            startScriptDialogue(item, (challengeState->captain + challengeState->bowserJrWins * CHALLENGE_CAPTAIN_COUNT +484), 1);
            continue;
        case CS_OP_MESSAGE_32:
            startScriptDialogue(item, (challengeState->captain + challengeState->bowserJrLosses * CHALLENGE_CAPTAIN_COUNT +508), 1);
            continue;
        case CS_OP_MESSAGE_73:
            startScriptDialogue(item, (challengeState->captain + challengeState->bowserJrDraws * CHALLENGE_CAPTAIN_COUNT +532), 1);
            continue;
        case CS_OP_WAIT_MESSAGE:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_WALK_BACK:
            menuWork->isWalkingBack = 1;
            if (menuControlPtr->sceneMode == CHALLENGE_SCENE_BOWSERJR) {
                mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_WALK_BACK);
                challengeState->targetNode = challengeState->previousNode;
            } else {
                mapActor_setResult(MAP_ACTOR_PLAYER, 1);
            }
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_WALK_BACK:
            if (mapActor_takeResult(MAP_ACTOR_PLAYER) == TRUE) {
                advanceScript(1);
            }
            break;
        case CS_OP_START_RAISE_CAPTAIN_MARKER:
            startScriptChild(item, mapEvent_raiseCaptainMarker);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_RAISE_CAPTAIN_MARKER:
            waitForScriptChild(item);
            break;
        case CS_OP_START_MARK_CAPTAIN_NODE:
            startScriptChild(item, mapEvent_markCaptainNode);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_MARK_CAPTAIN_NODE:
            waitForScriptChild(item);
            break;
        case CS_OP_NOP:
            advanceScript(1);
            continue;
        case CS_OP_YIELD:
            advanceScript(1);
            break;
        case CS_OP_NOP_13:
            advanceScript(1);
            continue;
        case CS_OP_YIELD_14:
            advanceScript(1);
            break;
        case CS_OP_START_COUNT_COINS_UP:
            if (challengeState->previousCoins < CHALLENGE_MAX_COINS) {
                startScriptChild(item, mapEvent_countCoinsUp);
            } else {
                menuWork->coinCounterDone = TRUE;
                item->childResult = TRUE;
            }
            advanceScript(1);
            continue;
        case CS_OP_WAIT_COUNT_COINS_UP:
            waitForScriptChild(item);
            break;
        case CS_OP_START_COUNT_COINS_DOWN:
            if (challengeState->previousCoins > 0) {
                startScriptChild(item, mapEvent_countCoinsDown);
            } else {
                menuWork->coinCounterDone = TRUE;
                item->childResult = TRUE;
            }
            advanceScript(1);
            continue;
        case CS_OP_WAIT_COUNT_COINS_DOWN:
            waitForScriptChild(item);
            break;
        case CS_OP_START_BOWSERJR_COUNTER_UP:
            startScriptChild(item, mapEvent_playBowserJrCounterUpSound);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_BOWSERJR_COUNTER_UP:
            waitForScriptChild(item);
            break;
        case CS_OP_START_BOWSERJR_COUNTER_DOWN:
            startScriptChild(item, mapEvent_playBowserJrCounterDownSound);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_BOWSERJR_COUNTER_DOWN:
            waitForScriptChild(item);
            break;
        case CS_OP_START_OPEN_NEXT_AREA:
            startScriptChild(item, mapEvent_openNextArea);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_OPEN_NEXT_AREA:
            waitForScriptChild(item);
            break;
        case CS_OP_START_BOWSERJR_RUN_AWAY:
            mapActor_setState(MAP_ACTOR_BOWSER_JR, MAP_ACTOR_STATE_RUN_AWAY);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_BOWSERJR_RUN_AWAY:
            if (mapActor_takeResult(MAP_ACTOR_BOWSER_JR) == 1) {
                advanceScript(1);
            }
            break;
        case CS_OP_WAIT_COUNTER:
            if (menuWork->coinCounterDone == TRUE) {
                menuWork->coinCounterDone = FALSE;
                advanceScript(1);
            }
            break;
        case CS_OP_START_PLAYER_WALK:
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_WALK_TO_NODE);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_WALK:
            if (mapActor_takeResult(MAP_ACTOR_PLAYER) == TRUE) {
                advanceScript(1);
            }
            break;
        case CS_OP_OPEN_WINDOWS:
            startScriptChild(item, menuMessage_openWindowsTask);
            menuWork->eventSavedOpcode = *SCRIPT();
            *SCRIPT() = CS_OP_WAIT_OPEN_WINDOWS;
            continue;
        case CS_OP_WAIT_OPEN_WINDOWS:
            if (item->childResult == TRUE) {
                *SCRIPT() = menuWork->eventSavedOpcode;
                advanceScript(1);
            }
            break;
        case CS_OP_CLOSE_WINDOWS:
            menuWork->_197844 = 2;
            HIDE_GROUP(MAP_GROUP_WINDOW_0_TEXT) = 1;
            HIDE_GROUP(MAP_GROUP_WINDOW_1_TEXT) = 1;
            startScriptChild(item, menuMessage_closeWindowsTask);
            menuWork->eventSavedOpcode = *SCRIPT();
            *SCRIPT() = CS_OP_WAIT_CLOSE_WINDOWS;
            continue;
        case CS_OP_WAIT_CLOSE_WINDOWS:
            if (item->childResult == TRUE) {
                *SCRIPT() = menuWork->eventSavedOpcode;
                advanceScript(1);
            }
            break;
        case CS_OP_START_BREAK_BARRIER:
            startScriptChild(item, mapEvent_breakBarrier);
            menuWork->eventSavedOpcode = *SCRIPT();
            advanceScript(1);
            continue;
        case CS_OP_WAIT_BREAK_BARRIER:
            if (item->childResult == TRUE) {
                *SCRIPT() = menuWork->eventSavedOpcode;
                advanceScript(1);
            }
            break;
        case CS_OP_START_PLAYER_BEATS_HOST:
            startScriptChild(item, mapEvent_playerBeatsHostAnim);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_BEATS_HOST:
            waitForScriptChild(item);
            break;
        case CS_OP_START_HOST_BEATS_PLAYER:
            startScriptChild(item, mapEvent_hostBeatsPlayerAnim);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_HOST_BEATS_PLAYER:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_TIES_HOST:
            startScriptChild(item, mapEvent_playerTiesHostAnim);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_TIES_HOST:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_WIN:
            startScriptChild(item, mapEvent_playerWinAnim);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_WIN:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_LOSE:
            startScriptChild(item, mapEvent_playerLoseAnim);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_LOSE:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_TIE:
            startScriptChild(item, mapEvent_playerTieAnim);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_TIE:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_WIN_TIMED:
            startScriptChild(item, mapEvent_playerWinAnimTimed);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_WIN_TIMED:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_LOSE_TIMED:
            startScriptChild(item, mapEvent_playerLoseAnimTimed);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_LOSE_TIMED:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PLAYER_LOSE_TIMED_2:
            startScriptChild(item, mapEvent_playerLoseAnimTimed2);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PLAYER_LOSE_TIMED_2:
            waitForScriptChild(item);
            break;
        case CS_OP_START_BOWSERJR_APPEAR:
            startScriptChild(item, mapEvent_bowserJrAppear);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_BOWSERJR_APPEAR:
            waitForScriptChild(item);
            break;
        case CS_OP_SHOW_TEXT_4:
            menuWork->captionText = SCRIPT()[1];
            SHOW_GROUP(OPENING_GROUP_TEXT_0) = 1;
            advanceScript(2);
            continue;
        case CS_OP_SHOW_TEXT_5:
            menuWork->captionText = SCRIPT()[1];
            SHOW_GROUP(OPENING_GROUP_TEXT_1) = 1;
            advanceScript(2);
            continue;
        case CS_OP_HIDE_TEXT_4:
            HIDE_GROUP(OPENING_GROUP_TEXT_0) = 1;
            advanceScript(1);
            continue;
        case CS_OP_HIDE_TEXT_5:
            HIDE_GROUP(OPENING_GROUP_TEXT_1) = 1;
            advanceScript(1);
            continue;
        case CS_OP_PLAY_ANIM:
            menuWork->groupAnimDone = 0;
            menuWork->groupAnim = SCRIPT()[1];
            SHOW_GROUP(OPENING_GROUP_ANIM) = 1;
            item->childResult = FALSE;
            advanceScript(2);
            continue;
        case CS_OP_WAIT_ANIM:
            if (menuWork->groupAnimDone == 1) {
                advanceScript(1);
            }
            break;
        case CS_OP_WAIT_ANIM_FRAME:
            if (menuWork->groupAnimFrame == SCRIPT()[1]) {
                advanceScript(2);
            }
            break;
        case CS_OP_SHOW_GROUP_3:
            SHOW_GROUP(3) = 1;
            item->childResult = FALSE;
            advanceScript(1);
            continue;
        case CS_OP_START_COIN_RESULTS:
            startScriptChild(item, challenge_showCoinResultsTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_COIN_RESULTS:
            waitForScriptChild(item);
            break;
        case CS_OP_74:
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_STAND);
            advanceScript(1);
            continue;
        case CS_OP_75:
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_STAND);
            advanceScript(1);
            continue;
        case CS_OP_76:
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_STAND);
            mapActor_setState(challengeState->opponentCaptain, MAP_ACTOR_STATE_PATROL);
            advanceScript(1);
            continue;
        case CS_OP_77:
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_STAND);
            advanceScript(1);
            continue;
        case CS_OP_START_MEET_OPPONENT:
            startScriptChild(item, challenge_meetMinigameOpponentTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_MEET_OPPONENT:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PAN_TO_NEXT_AREA:
            startScriptChild(item, challenge_panToNextAreaTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PAN_TO_NEXT_AREA:
            waitForScriptChild(item);
            break;
        case CS_OP_START_PAN_TO_PLAYER:
            startScriptChild(item, challenge_panToPlayerTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_PAN_TO_PLAYER:
            waitForScriptChild(item);
            break;
        case CS_OP_MESSAGE_84:
            startScriptDialogue(item,  (challengeState->captain + 0x23A), 1);
            continue;
        case CS_OP_START_FINAL_AREA_CUTSCENE:
            child = (ChallengeTask *)insertSceneTask(mapEvent_openFinalAreaCutscene, 2);
            child->phase = 0;
            child->arg = 0;
            item->childResult = FALSE;
            advanceScript(1);
            continue;
        case CS_OP_WAIT_FINAL_AREA_CUTSCENE:
            waitForScriptChild(item);
            break;
        case CS_OP_START_FINAL_AREA_CUTSCENE_BOWSER:
            child = (ChallengeTask *)insertSceneTask(mapEvent_finalAreaCutsceneAsBowser, 2);
            child->phase = 0;
            child->arg = 0;
            item->childResult = FALSE;
            advanceScript(1);
            continue;
        case CS_OP_WAIT_FINAL_AREA_CUTSCENE_BOWSER:
            waitForScriptChild(item);
            break;
        case CS_OP_START_NEW_SUPERSTARS:
            startScriptChild(item, challenge_showNewSuperstarsTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_NEW_SUPERSTARS:
            waitForScriptChild(item);
            break;
        case CS_OP_START_BUTTON_PAUSE:
            startScriptChild(item, challenge_waitForAOrBTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_BUTTON_PAUSE:
            waitForScriptChild(item);
            break;
        case CS_OP_START_SHOP:
            startScriptChild(item, challengeShop_task);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_SHOP:
            waitForScriptChild(item);
            break;
        case CS_OP_START_WARP:
            startScriptChild(item, challengeMap_warpTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_WARP:
            waitForScriptChild(item);
            break;
        case CS_OP_START_WARP_2:
            startScriptChild(item, challengeMap_warpTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_WARP_2:
            waitForScriptChild(item);
            break;
        case CS_OP_START_SECRET_MAP:
            startScriptChild(item, challenge_openSecretMapTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_SECRET_MAP:
            waitForScriptChild(item);
            break;
        case CS_OP_START_POST_GAME_GROWTH:
            startScriptChild(item, challenge_showPostGameGrowthTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_POST_GAME_GROWTH:
            waitForScriptChild(item);
            break;
        case CS_OP_CHECK_COIN_MISSIONS:
            challenge_checkCoinMissions();
            challenge_showMinigameAndCoinMissions();
            challenge_showMissionsByStarCount();
            advanceScript(1);
            continue;
        case CS_OP_START_USE_UP_ITEM:
            startScriptChild(item, challenge_useUpShopItemTask);
            advanceScript(1);
            continue;
        case CS_OP_WAIT_USE_UP_ITEM:
            waitForScriptChild(item);
            break;
        }
        return FALSE;
    }
}

typedef enum UnloadScreenPhase {
    UNLOAD_SCREEN_PHASE_START = 0,
    UNLOAD_SCREEN_PHASE_CLOSE_MENUS = 1,
    UNLOAD_SCREEN_PHASE_CLOSE_DELAY = 2,
    UNLOAD_SCREEN_PHASE_UNLOAD_FILES = 3,
    UNLOAD_SCREEN_PHASE_REMOVE_NUMBER = 4,
    UNLOAD_SCREEN_PHASE_FINISH = 5,
} UnloadScreenPhase;

typedef enum UnloadEndingPhase {
    UNLOAD_ENDING_PHASE_START = 0,
    UNLOAD_ENDING_PHASE_CLOSE_MENUS = 1,
    UNLOAD_ENDING_PHASE_UNLOAD_FILES = 2,
    UNLOAD_ENDING_PHASE_FINISH = 3,
} UnloadEndingPhase;

typedef enum LoadDialogueTextPhase {
    LOAD_DIALOGUE_TEXT_PHASE_START = 0,
    LOAD_DIALOGUE_TEXT_PHASE_WAIT_LOAD = 1,
    LOAD_DIALOGUE_TEXT_PHASE_FINISH = 2,
} LoadDialogueTextPhase;

typedef enum BowserJrAppearPhase {
    BOWSER_JR_APPEAR_PHASE_START = 0,
    BOWSER_JR_APPEAR_PHASE_WAIT = 1,
    BOWSER_JR_APPEAR_PHASE_FINISH = 2,
} BowserJrAppearPhase;

typedef enum WaitForAPhase {
    WAIT_FOR_A_PHASE_START = 0,
    WAIT_FOR_A_PHASE_WAIT_PRESS = 1,
    WAIT_FOR_A_PHASE_FINISH = 2,
} WaitForAPhase;

// .text:0x00040B90 size:0x128 mapped:0x8067FC24
void challenge_unloadScreenTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case UNLOAD_SCREEN_PHASE_START:
        menuWork->mapModelsLoaded = 0;
        item->phase = UNLOAD_SCREEN_PHASE_CLOSE_MENUS;
        break;
    case UNLOAD_SCREEN_PHASE_CLOSE_MENUS:
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        challengeMap_clearActorShownFlags();
        largeMenuTable->closeRequested = 1;
        smallMenuTable->closeRequested = 1;
        item->phase = UNLOAD_SCREEN_PHASE_CLOSE_DELAY;
        break;
    case UNLOAD_SCREEN_PHASE_CLOSE_DELAY:
        item->phase = UNLOAD_SCREEN_PHASE_UNLOAD_FILES;
        break;
    case UNLOAD_SCREEN_PHASE_UNLOAD_FILES:
        challenge_unloadScreenFiles();
        item->phase = UNLOAD_SCREEN_PHASE_REMOVE_NUMBER;
        break;
    case UNLOAD_SCREEN_PHASE_REMOVE_NUMBER:
        menuNumber.removeNow = 1;
        item->phase = UNLOAD_SCREEN_PHASE_FINISH;
        break;
    case UNLOAD_SCREEN_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = UNLOAD_SCREEN_PHASE_START;
        break;
    }
}

// .text:0x00040A9C size:0xF4 mapped:0x8067FB30
void challenge_unloadEndingTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case UNLOAD_ENDING_PHASE_START:
        menuWork->mapModelsLoaded = 0;
        item->phase = UNLOAD_ENDING_PHASE_CLOSE_MENUS;
        break;
    case UNLOAD_ENDING_PHASE_CLOSE_MENUS:
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
        challengeMap_clearActorShownFlags();
        largeMenuTable->closeRequested = 1;
        smallMenuTable->closeRequested = 1;
        item->phase = UNLOAD_ENDING_PHASE_UNLOAD_FILES;
        break;
    case UNLOAD_ENDING_PHASE_UNLOAD_FILES:
        challenge_unloadEndingFiles();
        item->phase = UNLOAD_ENDING_PHASE_FINISH;
        break;
    case UNLOAD_ENDING_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = UNLOAD_ENDING_PHASE_START;
        break;
    }
}

// .text:0x000409CC size:0xD0 mapped:0x8067FA60
void challenge_loadDialogueTextTask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case LOAD_DIALOGUE_TEXT_PHASE_START:
        screenTextArray.textBanks[TEXT_BANK_CHALLENGE] =
            (TextBank *)ARAMTransfer(&challengeDialogueTextFileDescriptor, 0, 1, 0);
        item->phase = LOAD_DIALOGUE_TEXT_PHASE_WAIT_LOAD;
        break;
    case LOAD_DIALOGUE_TEXT_PHASE_WAIT_LOAD:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            relocateTextBank(screenTextArray.textBanks[TEXT_BANK_CHALLENGE]);
            item->phase = LOAD_DIALOGUE_TEXT_PHASE_FINISH;
        }
        break;
    case LOAD_DIALOGUE_TEXT_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = LOAD_DIALOGUE_TEXT_PHASE_START;
        break;
    }
}

// Script opcodes 61 and 62, which no script uses.
// .text:0x000408BC size:0x110 mapped:0x8067F950
void mapEvent_bowserJrAppear(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case BOWSER_JR_APPEAR_PHASE_START:
        item->timer = 0x3C;
        menuWork->_19782C = 1;
        mapActor_setState(MAP_ACTOR_BOWSER_JR, MAP_ACTOR_STATE_APPEAR_BY_PLAYER);
        playChallengeSound(CHALLENGE_SOUND_BOWSER_JR_APPEAR);
        item->phase = BOWSER_JR_APPEAR_PHASE_WAIT;
        break;
    case BOWSER_JR_APPEAR_PHASE_WAIT:
        if (item->timer-- == 0) {
            item->phase = BOWSER_JR_APPEAR_PHASE_FINISH;
        }
        break;
    case BOWSER_JR_APPEAR_PHASE_FINISH:
        item->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = BOWSER_JR_APPEAR_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        ((ChallengeTask *)currentDrawingItem)->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = BOWSER_JR_APPEAR_PHASE_START;
    }
}

// .text:0x0004078C size:0x130 mapped:0x8067F820
void challenge_waitForATask(void) {
    ChallengeTask *item = (ChallengeTask *)currentDrawingItem;

    switch (item->phase) {
    case WAIT_FOR_A_PHASE_START:
        menuWork->aPressed = FALSE;
        item->phase = WAIT_FOR_A_PHASE_WAIT_PRESS;
        break;
    case WAIT_FOR_A_PHASE_WAIT_PRESS:
        if (g_PadInput[menuWork->activePort].trg & INPUT_BUTTON_A) {
            item->phase = WAIT_FOR_A_PHASE_FINISH;
        }
        break;
    case WAIT_FOR_A_PHASE_FINISH:
        menuWork->aPressed = TRUE;
        ((ChallengeTask *)currentDrawingItem)->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = WAIT_FOR_A_PHASE_START;
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        ((ChallengeTask *)currentDrawingItem)->parent->childResult = 1;
        removeCurrentDrawingItem();
        item->phase = WAIT_FOR_A_PHASE_START;
    }
}
