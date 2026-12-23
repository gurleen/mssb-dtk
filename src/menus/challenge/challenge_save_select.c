#define REP_HEADER_DATA_FN getRepHeaderData_menus_challenge_save_select
#include "menus/challenge/challenge_save_select.h"
#include "header_rep_data.h"
#include "main/sound/sound_ids.h"
#include "main/frontend/game_set_up_step.h"
#include "main/mcard/mcard_message_box.h"
#include "main/challenge/unlocks.h"
#include "static/menu_control.h"
#include "Dolphin/pad.h"
#include "main/text/text.h"
#include "game/character_stats.h"
#include "game/challenge/challenge_state.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "main/sound/sound_setup.h"
#include "main/sound/menu_music.h"
#include "main/system/memory_stack.h"
#include "main/team_management/orderchange.h"
#include "menus/system/debug_menu_text.h"
#include "game/match_setup/match_loading.h"
#include "menus/system/menu_screen.h"
#include "main/file/assets.h"
#include "menus/character_select/css_work.h"
#include "main/mcard/save.h"
#include "main/team_management/team_state.h"
#include "main/mcard/mcard_scene.h"
#include "menus/challenge/challenge_work.h"
#include "menus/system/menu_work_buffer.h"
#include "main/frontend/character_select.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/menu_header.h"
#include "main/team_management/team_management.h"
#include "main/ui/spani_default.h"
#include "menus/challenge/challenge_common.h"
#include "menus/challenge/challenge_save_select_ui.h"
#include "menus/character_select/team_select_ui.h"
#include "Dolphin/stl.h"
#include "menus/character_select/menu_cursors.h"

// Frames the save screen stays open after a save succeeds.
#define SAVE_SELECT_SAVED_CLOSE_FRAMES 100

DebugMenuText debugMenuText_saveSelect = {
    { "BAT FIRST", "BAT LAST" },
    "FL",
    "PC",
    { "RR", "RL", "LR", "LL" },
    { "OFF", "ON" },
    { "SELECT DEBUG MENU", "HIDE CHARA SET", "STAR PLAYER SET", "KOOPA STA FLAG SET", "CHALLE LEVEL FREE SET" },
    { "1P >", "COM1>", "2P >", "COM2>", "3P >", "COM3>", "4P >", "COM4>" },
    { 0x0000FF0F, 0x0000880F, 0x00000FFF, 0x0000088F, 0x0000F0FF, 0x0000808F, 0x0000F00F, 0x0000800F },
    { 0, 4, 10, 6, 2, 9, 1, 5, 11, 17, 3, 19 },
    { 0, 2, 6, 8, 4, 10, 1, 3, 7, 5, 9, 11 },
    { 0, 0, 6, 2, 8, 4, 10, 5, 11, 3, 9, 1, 7, 0, 0, 0 },
};

u8 lbl_2_data_1F79C[0x28] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6, 0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8, 7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

char fileOptionNames_saveSelect[6][0x20] = {
    "FIRST", "CONTINUE", "STRONG FIRST", "COPY", "DELETE", "CANCEL",
};

MatchFileDescriptor challengeMapTexturesFileDescriptor[1] = {
    { ASSET_TEX_CHALLENGE_MODE_MAP_AND_SPEECH_BUBBLES },
};
MatchFileDescriptor skyPanoramaFileDescriptorChallengeMap[1] = {
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
};

static s16 saveSelectState;
SaveSelectWork saveSelectWork;
MessageBoxOwner saveSelectMessageBox;

extern void saveSelect_initFileMenu(void);
extern void saveSelect_chooseFileOption(void);
extern void saveSelect_updateDelete(void);
extern void saveSelect_loadSavedTeam(void);
#if VERSION < VERSION_JP // the demos read the file from the card again. The later versions don't use this function
extern void unused_startLoadSaveSlotTask(u8 slot, u8 port, u8 chan, u8 async, u8 blockMask, u8 challengeSlot, u8 dialogKind);
#endif


static inline void copyCharacterStats(CharacterStats* dst, CharacterStats* src) {
    memcpy(dst, src, 0x1E);
    dst->stats.CharID = src->stats.CharID;
    dst->stats.FieldingArm = src->stats.FieldingArm;
    dst->stats.BattingStance = src->stats.BattingStance;
    memcpy(&dst->stats.SlapContactSize, &src->stats.SlapContactSize, 2);
    memcpy(&dst->stats.SlapHitPower, &src->stats.SlapHitPower, 2);
    dst->stats.BuntingContactSize = src->stats.BuntingContactSize;
    dst->stats.HitTrajectoryPushPull = src->stats.HitTrajectoryPushPull;
    dst->stats.HitTrajectoryHighLow = src->stats.HitTrajectoryHighLow;
    dst->stats.Speed = src->stats.Speed;
    dst->stats.ThrowingArm = src->stats.ThrowingArm;
    dst->stats.CharacterClass = src->stats.CharacterClass;
    dst->stats.Weight = src->stats.Weight;
    dst->stats.Captain = src->stats.Captain;
    dst->stats.CaptainStarHitPitch = src->stats.CaptainStarHitPitch;
    memcpy(&dst->stats.NonCaptainStarSwing, &src->stats.NonCaptainStarSwing, 2);
    dst->stats.FieldingStats = src->stats.FieldingStats;
    memcpy(&dst->stats.BattingStatBar, &src->stats.BattingStatBar, 4);
    memcpy(&dst->chemistry, &src->chemistry, sizeof(ChemistryTable));
    dst->BytesAfterChemistry[0] = src->BytesAfterChemistry[0];
    dst->UnusedShorts[0] = src->UnusedShorts[0];
    dst->UnusedShorts[1] = src->UnusedShorts[1];
    dst->UnusedShorts[2] = src->UnusedShorts[2];
    dst->UnusedShorts[3] = src->UnusedShorts[3];
    dst->UnusedShorts[4] = src->UnusedShorts[4];
    dst->UnusedShorts[5] = src->UnusedShorts[5];
    dst->UnusedShorts[6] = src->UnusedShorts[6];
    dst->UnusedShorts[7] = src->UnusedShorts[7];
    dst->UnusedShorts[8] = src->UnusedShorts[8];
    dst->UnusedShorts[9] = src->UnusedShorts[9];
    dst->UnusedShorts[10] = src->UnusedShorts[10];
    dst->UnusedShorts[11] = src->UnusedShorts[11];
    dst->UnusedShorts[12] = src->UnusedShorts[12];
    dst->UnusedShorts[13] = src->UnusedShorts[13];
    dst->UnusedShorts[14] = src->UnusedShorts[14];
    dst->UnusedShorts[15] = src->UnusedShorts[15];
    dst->UnusedShorts[16] = src->UnusedShorts[16];
    dst->UnusedShorts[17] = src->UnusedShorts[17];
    dst->UnusedShorts[18] = src->UnusedShorts[18];
    dst->UnusedShorts[19] = src->UnusedShorts[19];
    dst->UnusedShorts[20] = src->UnusedShorts[20];
}

static inline void saveSelect_startSave(s32 slot, s32 dialog) {
    startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_CHALLENGE, 2, slot, dialog);
    currentDrawingItem->state = 0;
    saveSelectState = SAVE_SELECT_SAVING;
}

static inline void saveSelect_setScene(s32 mode) {
    g_MenuControl.sceneMode = mode;
    g_MenuControl.sceneState = 0;
}

static inline void saveSelect_finish(void) {
    saveSelectWork.loadState = 0;
    menuCursors.challengeSaveFile = 0;
    saveSelectState = SAVE_SELECT_INIT;
    cardCheck.menuContext = MCARD_CONTEXT_NONE;
    removeCurrentDrawingItem();
}

// saveSelectWork.loadState
enum {
    SAVE_SELECT_LOAD_MAP = 0,
    SAVE_SELECT_LOAD_SKY = 1, // only when coming back from Challenge mode
    SAVE_SELECT_START = 2,
    SAVE_SELECT_RUN = 3,
};

// .text:0x00053408 size:0x1A8 mapped:0x8069249C
void challengeSaveSelectScreen(void) {
    switch (saveSelectWork.loadState) {
    case SAVE_SELECT_LOAD_MAP:
        if (loadUIContainer(challengeMapTexturesFileDescriptor, 8) != 0) {
            saveSelectWork.shownFile = 0;
            if (menuControlVariables->previousScreen == MENU_SCREEN_CHALLENGE) {
                saveSelectWork.loadState = SAVE_SELECT_LOAD_SKY;
                Static_Stats_Tables.saveSelectMode = 1;
            } else {
                saveSelectWork.loadState = SAVE_SELECT_START;
            }
#if VERSION >= VERSION_JP // the demos open the screen even if playing without a card
            if (g_MenuControl.sceneMode == CHALLENGE_SCENE_SAVE_AFTER_ENDING && cardCheck.cardDeclined != 0) {
                changeScene(SCENE_TRANSITION_RANDOM_IN, MENU_SCENE_DURATION);
                changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
                freeUIContainer(8);
                g_MenuControl.sceneMode = CHALLENGE_SCENE_SAVE_AND_QUIT;
                g_MenuControl.sceneState = 0;
                changeMenuScreen(MENU_SCREEN_MAIN_MENU);
                saveSelectWork.loadState = SAVE_SELECT_LOAD_MAP;
                menuCursors.challengeSaveFile = 0;
                saveSelectState = 0;
                cardCheck.menuContext = 0;
            }
#endif
        }
        break;
    case SAVE_SELECT_LOAD_SKY:
        if (loadUIContainer(skyPanoramaFileDescriptorChallengeMap, 6) != 0) {
            saveSelectWork.loadState = SAVE_SELECT_START;
        }
        break;
    case SAVE_SELECT_START:
        insertSceneTask(saveSelect_update, 0x2000);
        Static_Stats_Tables._472B = g_d_GameSettings.activeRel;
        saveSelectWork.loadState++;
        break;
    case SAVE_SELECT_RUN:
        break;
    }
}

void saveSelect_update(void) {
    s32 v;
    s32 c;

    switch (*(u16 *)&saveSelectState) {
    case SAVE_SELECT_INIT:
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        saveSelectWork.copySource = -1;
        saveSelectWork.closeScene = FALSE;
        menuCursors.challengeFileAction = FILE_OPTION_FIRST;
        menuCursors.challengeSaveFile = 0;
        saveSelectState = SAVE_SELECT_OPEN;
        break;
    case SAVE_SELECT_OPEN:
        saveSelect_insertSceneTasks();
        g_MatchInfo.menuBackgroundChangeRequested = 1;
        g_MatchInfo.prevMenuBackground = g_MatchInfo.menuBackground;
        g_MatchInfo.menuBackground = 0;
        saveSelectWork.anim = SAVE_SELECT_ANIM_OPEN;
        if (Static_Stats_Tables.saveSelectMode == SAVE_SELECT_MODE_SAVE) {
            if (cardCheck.cardDeclined != 0) {
                saveSelectState = SAVE_SELECT_CLOSE_DELAY;
                break;
            }
            saveSelectState = SAVE_SELECT_ASK_SAVE;
        } else {
            saveSelectState = SAVE_SELECT_CHOOSE_FILE;
        }
#if VERSION >= VERSION_JP // the demos leave the cursor where it was
        menuCursors.challengeFileAction = superstarUnlocked[UNLOCK_CHALLENGE_FILE];
#endif
        break;
    case SAVE_SELECT_ASK_SAVE:
        v = g_MenuControl.sceneMode;
        if (v == CHALLENGE_SCENE_SAVE || v == CHALLENGE_SCENE_SAVE_AND_QUIT) {
            if (v == CHALLENGE_SCENE_SAVE_AND_QUIT) {
                cardCheck.menuContext = MCARD_CONTEXT_SAVE_AND_QUIT;
            } else {
                cardCheck.menuContext = MCARD_CONTEXT_SAVE;
            }
            saveSelect_startSave(superstarUnlocked[UNLOCK_CHALLENGE_FILE], MCARD_DIALOG_SAVE);
        } else {
            mcardShowMessage(&cardCheck, 0, 0x34, 0, 0);
            cardCheck.menuContext = MCARD_CONTEXT_AFTER_ENDING;
            saveSelectState = SAVE_SELECT_WAIT_ASK_SAVE;
        }
        break;
    case SAVE_SELECT_WAIT_ASK_SAVE:
        switch (cardCheck.result) {
        case MCARD_ANSWER_YES:
            v = g_MenuControl.sceneMode;
            if (v == CHALLENGE_SCENE_SAVE_AND_QUIT) {
                g_MatchInfo._39[0] = 1;
            } else if (v == CHALLENGE_SCENE_SAVE_AFTER_ENDING) {
                g_Challenge.coins = 0;
            }
            saveSelect_startSave(superstarUnlocked[UNLOCK_CHALLENGE_FILE], MCARD_DIALOG_SAVE);
            break;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            if (g_MenuControl.sceneMode == CHALLENGE_SCENE_SAVE_AFTER_ENDING) {
                mcardShowMessage(&cardCheck, 0, 0x35, 0, 0);
                saveSelectState = SAVE_SELECT_WAIT_ASK_QUIT;
            } else {
                saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
                saveSelectWork.copySource = -1;
                saveSelectState = SAVE_SELECT_CLOSE_TO_GO_BACK;
            }
            break;
        }
        break;
    case SAVE_SELECT_WAIT_ASK_QUIT:
        switch (cardCheck.result) {
        case MCARD_ANSWER_YES:
            saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
            saveSelectWork.copySource = -1;
            saveSelectState = SAVE_SELECT_CLOSE;
            break;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            saveSelectState = SAVE_SELECT_ASK_SAVE;
            break;
        }
        break;
    case SAVE_SELECT_CHOOSE_FILE:
        if (
#if VERSION >= VERSION_JP // the demos don't wait for the opening animation
            saveSelectWork.anim != SAVE_SELECT_ANIM_OPEN &&
#endif
            saveSelectWork.menuAnimRunning == 0 && saveSelectWork.animRunning == 0) {
            saveSelect_chooseFile();
        }
        break;
    case SAVE_SELECT_FILE_MENU:
        saveSelect_updateFileMenu();
        break;
    case SAVE_SELECT_CONFIRM_START:
        saveSelectState = SAVE_SELECT_CONFIRM;
        break;
    case SAVE_SELECT_CONFIRM:
        switch (messageBox_handleInput(Static_Stats_Tables.controllerInputs[0].newInput)) {
        case MESSAGE_BOX_NO_INPUT:
            break;
        case MESSAGE_BOX_CONFIRMED:
            messageBox_close();
            break;
        case MESSAGE_BOX_CLOSED_YES:
            if (saveSelectWork.copySource != -1) {
                startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_CHALLENGE, 2, Static_Stats_Tables.selectedChallengeFile, MCARD_DIALOG_COPY);
            } else {
                startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_CHALLENGE, 2, Static_Stats_Tables.selectedChallengeFile, MCARD_DIALOG_SAVE);
            }
            currentDrawingItem->state = 0;
            saveSelectState = SAVE_SELECT_SAVING;
            break;
        case MESSAGE_BOX_DECLINED:
            messageBox_close();
            break;
        case MESSAGE_BOX_CLOSED_NO:
            saveSelectWork.anim = SAVE_SELECT_ANIM_COPY_CANCEL;
            saveSelectWork.endedCopySource = saveSelectWork.copySource;
            saveSelectWork.copySource = -1;
            saveSelectState = SAVE_SELECT_CHOOSE_FILE;
            break;
        }
        break;
    case SAVE_SELECT_SAVING: {
        s16 choice = currentDrawingItem->state;
        if (choice == 0) {
            break;
        }
        if (Static_Stats_Tables.saveSelectMode == SAVE_SELECT_MODE_SAVE) {
            switch (choice) {
            case MCARD_RESULT_OK:
                if (saveSelectWork.copySource != -1) {
                    saveSelectWork.anim = SAVE_SELECT_ANIM_COPY_CANCEL;
                    saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    saveSelectWork.endedCopySource = saveSelectWork.copySource;
                    saveSelectWork.copySource = -1;
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                } else {
                    saveSelectWork.anim = SAVE_SELECT_ANIM_SAVED;
                    saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    saveSelectWork.closeDelay = SAVE_SELECT_SAVED_CLOSE_FRAMES;
                    saveSelectState = SAVE_SELECT_CLOSE_DELAY;
                }
                break;
            case MCARD_RESULT_DECLINED:
                if (saveSelectWork.copySource != -1) {
                    saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                } else {
                    v = g_MenuControl.sceneMode;
                    if (v == CHALLENGE_SCENE_SAVE_AND_QUIT) {
                        mcardShowMessage(&cardCheck, 0, 0x24, 0, 0);
#if VERSION >= VERSION_JP // the demos also ask again after the ending
                    } else if (v == CHALLENGE_SCENE_SAVE_AFTER_ENDING) {
                        saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
                        saveSelectState = SAVE_SELECT_CLOSE_DELAY;
                        break;
#endif
                    } else {
                        mcardShowMessage(&cardCheck, 0, 0x1C, 0, 0);
                    }
                    saveSelectState = SAVE_SELECT_WAIT_SAVE_FAILED;
                }
                break;
#if VERSION < VERSION_JP // the demos only look at what was saved for this one result
            case MCARD_RESULT_RETRY:
#else
            default:
#endif
                if (cardCheck.menuContext == MCARD_CONTEXT_AFTER_ENDING) {
                    saveSelectState = SAVE_SELECT_ASK_SAVE;
                } else if (cardCheck.menuContext == MCARD_CONTEXT_DELETE) {
                    saveSelectWork.closeFileMenu = TRUE;
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
#if VERSION >= VERSION_US
                } else if (cardCheck.menuContext == MCARD_CONTEXT_SAVE || cardCheck.menuContext == MCARD_CONTEXT_SAVE_AND_QUIT) {
#elif VERSION >= VERSION_JP
                } else if (cardCheck.menuContext == MCARD_CONTEXT_SAVE) {
#endif
#if VERSION >= VERSION_JP // the demos have no animation after saving
                    saveSelectWork.anim = SAVE_SELECT_ANIM_SAVED;
                    saveSelectWork.closeDelay = SAVE_SELECT_SAVED_CLOSE_FRAMES;
                    saveSelectState = SAVE_SELECT_CLOSE_DELAY;
#endif
                } else {
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                }
                saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                break;
#if VERSION < VERSION_JP // the demos only close the menu for other results
            default:
                saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                break;
#endif
            }
        } else {
            switch (choice) {
            case MCARD_RESULT_OK:
                if (saveSelectWork.copySource != -1) {
                    if (saveSelectWork.selectedOption == FILE_OPTION_DELETE) {
                        saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                        saveSelectWork.closeFileMenu = TRUE;
                    } else {
                        saveSelectWork.anim = SAVE_SELECT_ANIM_COPIED;
                        saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    }
                    saveSelectWork.endedCopySource = saveSelectWork.copySource;
                    saveSelectWork.copySource = -1;
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                } else if (saveSelectWork.exitKind == SAVE_SELECT_EXIT_CONTINUE) {
                    saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
                    saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    menuNumber.removeNow = 1;
                    saveSelectWork.closeFileMenu = TRUE;
                    saveSelectState = SAVE_SELECT_CLOSE;
                } else {
                    saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
                    saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    saveSelectWork.closeFileMenu = TRUE;
                    saveSelectState = SAVE_SELECT_CLOSE;
                    saveSelectWork.fileMenuState = FILE_MENU_INIT;
                }
                break;
            default:
                saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                if (saveSelectWork.copySource != -1) {
                    saveSelectWork.anim = SAVE_SELECT_ANIM_COPY_CANCEL;
                    saveSelectWork.endedCopySource = saveSelectWork.copySource;
                    saveSelectWork.copySource = -1;
                }
                saveSelectWork.closeFileMenu = TRUE;
                saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                break;
            }
        }
        break;
    }
#if VERSION >= VERSION_JP // the demos close and leave in one step
    case SAVE_SELECT_CLOSE:
        if (saveSelectWork.animRunning != 1 && sceneTransition.covered != 0) {
            saveSelectState = SAVE_SELECT_LEAVE;
        }
        break;
#endif
    case SAVE_SELECT_LEAVE:
#if VERSION < VERSION_JP // the demos fade out here, not in saveSelect_animateClose
        if (gameSetUpStep.preventCursorMovement[0] != 0) {
            break;
        }
#endif
        if (Static_Stats_Tables.saveSelectMode == SAVE_SELECT_MODE_START) {
            freeUIContainer(8);
#if VERSION < VERSION_JP // the demos fade out here
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
#endif
            switch ((s32)saveSelectWork.exitKind) {
            case SAVE_SELECT_EXIT_NEW_GAME:
                changeMenuScreen(MENU_SCREEN_STADIUM_SELECT);
                break;
            case SAVE_SELECT_EXIT_CONTINUE:
                stopMenuMusic();
                freeUIContainer(0xF);
                freeUIContainer(0x12);
                freeUIContainer(9);
                freeUIContainer(6);
                setMemoryStackRange((u32)Static_Stats_Tables.menuStackLo, (u32)Static_Stats_Tables.menuStackHi);
                popAllButCommonSoundGroup();
                freeMemoryBlock(audioFileDescriptors.files[0x25]);
                changeMenuScreen(MENU_SCREEN_CHALLENGE);
                break;
            case 2:
                break;
            }
            saveSelectWork.exitKind = SAVE_SELECT_EXIT_NEW_GAME;
            saveSelect_setScene(CHALLENGE_SCENE_CONTINUE);
        } else {
            freeUIContainer(6);
            freeUIContainer(8);
            if (g_MenuControl.sceneMode == CHALLENGE_SCENE_SAVE) {
                changeMenuScreen(MENU_SCREEN_CHALLENGE);
            } else {
                changeMenuScreen(MENU_SCREEN_MAIN_MENU);
            }
#if VERSION < VERSION_JP // the demos fade out here
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
#endif
            menuNumber.removeNow = 1;
        }
        saveSelect_finish();
        break;
#if VERSION >= VERSION_JP // the demos close and leave in one step
    case SAVE_SELECT_CLOSE_TO_GO_BACK:
        if (saveSelectWork.animRunning != 1 && sceneTransition.covered != 0) {
            saveSelectState = SAVE_SELECT_GO_BACK;
        }
        break;
#endif
    case SAVE_SELECT_GO_BACK:
#if VERSION < VERSION_JP // the demos wait for the cursor lock
        if (gameSetUpStep.preventCursorMovement[0] != 0) {
            break;
        }
#endif
        menuNumber.removeNow = 1;
        Static_Stats_Tables.removeMenuBackground = 1;
        if (Static_Stats_Tables.saveSelectMode == SAVE_SELECT_MODE_START) {
            freeUIContainer(8);
            changeMenuScreen(MENU_SCREEN_MAIN_MENU);
            saveSelect_setScene(CHALLENGE_SCENE_CONTINUE);
        } else {
            freeUIContainer(6);
            freeUIContainer(8);
#if VERSION < VERSION_JP // the demos fade out here
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
#endif
            if (g_MenuControl.sceneMode != CHALLENGE_SCENE_SAVE_AFTER_ENDING) {
                saveSelect_setScene(CHALLENGE_SCENE_SAVE);
                changeMenuScreen(MENU_SCREEN_CHALLENGE);
            } else {
                saveSelect_setScene(CHALLENGE_SCENE_SAVE_AND_QUIT);
                changeMenuScreen(MENU_SCREEN_MAIN_MENU);
            }
        }
        saveSelect_finish();
        break;
    case SAVE_SELECT_WAIT_MESSAGE:
        if (cardCheck.result != MCARD_ANSWER_NONE) {
            switch (cardCheck.result) {
            case MCARD_ANSWER_YES:
            case MCARD_ANSWER_UNUSED_3:
                saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                break;
            }
        }
        break;
    case SAVE_SELECT_CLOSE_DELAY:
#if VERSION < VERSION_JP // the demos wait for the cursor lock, not the animation
        if (gameSetUpStep.preventCursorMovement[0] == 0) {
#else
        if (saveSelectWork.animRunning != 1) {
#endif
            if (saveSelectWork.closeDelay > 0) {
                saveSelectWork.closeDelay = saveSelectWork.closeDelay - 1;
            } else {
                saveSelectWork.closeDelay = 0;
                saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
                saveSelectState = SAVE_SELECT_CLOSE;
            }
        }
        break;
    case SAVE_SELECT_WAIT_STRONG_FIRST:
        switch (cardCheck.result) {
        case MCARD_ANSWER_A_BUTTON:
        case MCARD_ANSWER_YES:
#if VERSION < VERSION_JP // the demos read the file from the card again
            unused_startLoadSaveSlotTask(0, 0, 0, 0, 2, Static_Stats_Tables.selectedChallengeFile, 0);
            saveSelectState = SAVE_SELECT_SAVING;
#else
            applyLoadedSaveData(2, Static_Stats_Tables.selectedChallengeFile);
            saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
            saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
            saveSelectWork.closeFileMenu = TRUE;
            saveSelectState = SAVE_SELECT_CLOSE;
#endif
            break;
        }
        break;
    case SAVE_SELECT_WAIT_SAVE_FAILED:
        switch (cardCheck.result) {
        case MCARD_ANSWER_YES:
            saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
            saveSelectState = SAVE_SELECT_CLOSE_DELAY;
            break;
        case MCARD_ANSWER_UNUSED_3:
        case MCARD_ANSWER_NO:
            saveSelect_startSave(superstarUnlocked[UNLOCK_CHALLENGE_FILE], MCARD_DIALOG_SAVE);
            break;
        }
        break;
    }
}

void fn_2_5268C(void) {
    return;
}

void saveSelect_start(u32 priority) {
    insertSceneTask(saveSelect_update, priority);
    Static_Stats_Tables._472B = g_d_GameSettings.activeRel;
}

void saveSelect_chooseFile(void) {
    u16 buf[3];
    s32 idx = menuCursors.challengeSaveFile;

    memset(buf, 0, 6);
    buf[0] = Static_Stats_Tables.controllerInputs[0].currentHeldInput;
    buf[1] = Static_Stats_Tables.controllerInputs[0].newInput;
    buf[2] = Static_Stats_Tables.controllerInputs[0].processedInput;

    if (buf[1] & PAD_BUTTON_UP) {
        if (--idx < 0) {
            idx = DEMO_VALUE(0, SAVE_CHALLENGE_SLOTS - 1); // the demos stop at the ends of the list
        }
        if (saveSelectWork.copySource != -1 && idx == Static_Stats_Tables.selectedChallengeFile) {
            if (--idx < 0) {
                idx = SAVE_CHALLENGE_SLOTS - 1;
            }
        }
        saveSelectWork.anim = SAVE_SELECT_ANIM_CURSOR;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (buf[1] & PAD_BUTTON_DOWN) {
        if (++idx == SAVE_CHALLENGE_SLOTS) {
            idx = DEMO_VALUE(SAVE_CHALLENGE_SLOTS - 1, 0);
        }
        if (saveSelectWork.copySource != -1 && idx == Static_Stats_Tables.selectedChallengeFile) {
            if (++idx == SAVE_CHALLENGE_SLOTS) {
                idx = 0;
            }
        }
        saveSelectWork.anim = SAVE_SELECT_ANIM_CURSOR;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (buf[1] & PAD_BUTTON_A) {
        u8 mode = Static_Stats_Tables.saveSelectMode;

        Static_Stats_Tables.selectedChallengeFile = idx;
        superstarUnlocked[UNLOCK_CHALLENGE_FILE] = idx;
        if (mode == SAVE_SELECT_MODE_START && saveSelectWork.copySource == -1) {
            saveSelectWork.fileMenuState = FILE_MENU_INIT;
            menuCursors.challengeFileAction = FILE_OPTION_FIRST;
            saveSelectState = SAVE_SELECT_FILE_MENU;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        } else if (mode == SAVE_SELECT_MODE_SAVE || saveSelectWork.copySource != -1) {
            if (saveSelectWork.copySource != -1) {
                if (SAVE_SELECT_SLOT_USED[idx] != 0) {
                    mcardShowMessage(&saveSelectMessageBox, 0, 0x29, 0, 0);
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                    saveSelectState = SAVE_SELECT_CONFIRM_START;
                } else {
                    startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_CHALLENGE, 2, (u8)idx, MCARD_DIALOG_COPY);
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                    currentDrawingItem->state = 0;
                    saveSelectState = SAVE_SELECT_SAVING;
                }
            } else {
                mcardShowMessage(&saveSelectMessageBox, 0, 0x1B, 0, 0);
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                saveSelectState = SAVE_SELECT_CONFIRM_START;
            }
        }
    } else if (buf[1] & PAD_BUTTON_B) {
        if (saveSelectWork.copySource != -1) {
            saveSelectWork.endedCopySource = saveSelectWork.copySource;
            saveSelectWork.copySource = -1;
            saveSelectState = SAVE_SELECT_FILE_MENU;
            saveSelectWork.anim = SAVE_SELECT_ANIM_COPY_CANCEL;
            cardCheck.menuContext = MCARD_CONTEXT_NONE;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        } else {
            saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
            saveSelectWork.copySource = -1;
            saveSelectState = SAVE_SELECT_CLOSE_TO_GO_BACK;
        }
    }
    menuCursors.challengeSaveFile = idx;
}

void saveSelect_insertSceneTasks(void) {
    s32 screen;

    if (menuControlVariables->previousScreen == MENU_SCREEN_MAIN_MENU || menuControlVariables->previousScreen == MENU_SCREEN_CHALLENGE) {
        insertSceneTask(initMenuHeaderScene, 0);
        insertSceneTask(menuBackground_initTask, 0x3000);
    }
    if (Static_Stats_Tables.saveSelectMode == SAVE_SELECT_MODE_START) {
        screen = DEMO_VALUE(0xA, 0xB);
    } else {
        menuNumber.challengeDifficulty = Static_Stats_Tables.challengeDifficulty;
        screen = DEMO_VALUE(0xF, 0x10);
    }
    menuNumber.screen = screen;
    menuNumber.prevLabel = menuNumber.label;
    menuNumber.label = menuHeaderScreens[screen].label;
    insertSceneTask(saveSelect_initFileScene, 0x3000);
}

void saveSelect_updateFileMenu(void) {
    switch (saveSelectWork.fileMenuState) {
    case FILE_MENU_INIT:
        saveSelect_initFileMenu();
        insertSceneTask(saveSelect_initFileMenuScene, 0x3000);
        saveSelectWork.menuAnim = FILE_MENU_ANIM_OPEN;
        saveSelectWork.fileMenuState = FILE_MENU_CHOOSE;
        break;
    case FILE_MENU_CHOOSE:
        if (saveSelectWork.menuAnim != FILE_MENU_ANIM_OPEN) {
            saveSelect_chooseFileOption();
        }
        break;
    case FILE_MENU_LEAVE:
        saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
#if VERSION < VERSION_JP // same as below, set earlier
        saveSelectState = SAVE_SELECT_CLOSE;
#endif
        saveSelectWork.closeFileMenu = TRUE;
        saveSelectWork.fileMenuState = FILE_MENU_INIT;
#if VERSION >= VERSION_JP // the demos have set it already
        saveSelectState = SAVE_SELECT_CLOSE;
#endif
        break;
    case FILE_MENU_BACK:
        saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
        saveSelectState = SAVE_SELECT_CHOOSE_FILE;
        saveSelectWork.closeFileMenu = TRUE;
        saveSelectWork.fileMenuState = FILE_MENU_INIT;
        break;
    case FILE_MENU_DELETE:
        saveSelect_updateDelete();
        break;
    }
}

void saveSelect_chooseFileOption(void) {
    u16 buf[3];
    s32 state = menuCursors.challengeFileAction;
    s32 idx = menuCursors.challengeSaveFile;

    memset(buf, 0, 6);
    buf[0] = Static_Stats_Tables.controllerInputs[0].currentHeldInput;
    buf[1] = Static_Stats_Tables.controllerInputs[0].newInput;
    buf[2] = Static_Stats_Tables.controllerInputs[0].processedInput;
    if (saveSelectWork.menuAnimRunning != 0) {
        buf[2] = 0;
        buf[1] = 0;
        buf[0] = 0;
    }

    if (buf[1] & PAD_BUTTON_A) {
        switch (state) {
        case FILE_OPTION_FIRST:
            saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
            // Everything kept from an earlier campaign, from carriedCharacters through fileCleared.
            memset(g_SaveMirror.challenge[Static_Stats_Tables.selectedChallengeFile].carriedCharacters, 0, 0xB10);
            memcpy(&g_Challenge, &g_SaveMirror.challenge[Static_Stats_Tables.selectedChallengeFile], sizeof(ChallengeState));
            superstarUnlocked[UNLOCK_CHALLENGE_FILE] = idx;
            saveSelectWork.exitKind = SAVE_SELECT_EXIT_NEW_GAME;
            saveSelectWork.fileMenuState = FILE_MENU_LEAVE;
            break;
        case FILE_OPTION_CONTINUE:
#if VERSION < VERSION_JP // the demos read the file from the card again
            unused_startLoadSaveSlotTask(0, 0, 0, 0, 2, Static_Stats_Tables.selectedChallengeFile, 0);
#else
            applyLoadedSaveData(2, Static_Stats_Tables.selectedChallengeFile);
            saveSelectWork.anim = SAVE_SELECT_ANIM_CLOSE;
            saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
            menuNumber.removeNow = 1;
            saveSelect_loadSavedTeam();
#endif
            superstarUnlocked[UNLOCK_CHALLENGE_FILE] = idx;
            saveSelectWork.exitKind = SAVE_SELECT_EXIT_CONTINUE;
#if VERSION < VERSION_JP // the demos read the file from the card first
            saveSelectState = SAVE_SELECT_SAVING;
#else
            saveSelectWork.closeFileMenu = TRUE;
            saveSelectState = SAVE_SELECT_CLOSE;
#endif
            break;
        case FILE_OPTION_STRONG_FIRST:
            if (SAVE_SELECT_SLOTS[Static_Stats_Tables.selectedChallengeFile].inProgress != 0) {
                mcardShowMessage(&cardCheck, 0, 0x38, 0, 0);
            } else {
                mcardShowMessage(&cardCheck, 0, 0x37, 0, 0);
            }
            superstarUnlocked[UNLOCK_CHALLENGE_FILE] = idx;
            saveSelectWork.exitKind = SAVE_SELECT_EXIT_NEW_GAME;
            saveSelectState = SAVE_SELECT_WAIT_STRONG_FIRST;
            break;
        case FILE_OPTION_COPY: {
            saveSelectWork.copySource = Static_Stats_Tables.selectedChallengeFile;
            saveSelectWork.selectedOption = FILE_OPTION_COPY;
            memcpy(&g_Challenge, &g_SaveMirror.challenge[saveSelectWork.copySource], sizeof(ChallengeState));
            cardCheck.menuContext = MCARD_CONTEXT_COPY;
            if (++menuCursors.challengeSaveFile == SAVE_CHALLENGE_SLOTS) {
                menuCursors.challengeSaveFile = 0;
            }
            saveSelectWork.shownFile = menuCursors.challengeSaveFile;
            saveSelectWork.anim = SAVE_SELECT_ANIM_COPY_START;
            saveSelectWork.fileMenuState = FILE_MENU_BACK;
            break;
        }
        case FILE_OPTION_DELETE:
            saveSelectWork.copySource = Static_Stats_Tables.selectedChallengeFile;
            saveSelectWork.selectedOption = FILE_OPTION_DELETE;
            saveSelectWork.fileMenuState = FILE_MENU_DELETE;
            break;
        case FILE_OPTION_CANCEL:
            saveSelectWork.fileMenuState = FILE_MENU_BACK;
            break;
        }
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
    } else if (buf[1] & PAD_BUTTON_B) {
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        saveSelectWork.fileMenuState = FILE_MENU_BACK;
    } else if (buf[2] & PAD_BUTTON_UP) {
        saveSelectWork.previousOption = state;
        do {
            if (--state < 0) {
                state = NUM_FILE_OPTIONS - 1;
            }
        } while (saveSelectWork.optionEnabled[state] == 0);
        saveSelectWork.menuAnim = FILE_MENU_ANIM_CURSOR;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else if (buf[2] & PAD_BUTTON_DOWN) {
        saveSelectWork.previousOption = state;
        do {
            if (++state == NUM_FILE_OPTIONS) {
                state = 0;
            }
        } while (saveSelectWork.optionEnabled[state] == 0);
        saveSelectWork.menuAnim = FILE_MENU_ANIM_CURSOR;
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    }
    menuCursors.challengeFileAction = state;
}

void saveSelect_updateDelete(void) {
    switch (saveSelectWork.deleteState) {
    case SAVE_DELETE_SHOW_MESSAGE:
        if (saveSelectWork.deleteConfirmCount == 0) {
            mcardShowMessage(&saveSelectMessageBox, 0, 0x2E, 0, 0);
        } else {
            mcardShowMessage(&saveSelectMessageBox, 0, 0x2F, 0, 0);
        }
        saveSelectWork.deleteState = SAVE_DELETE_WAIT_MESSAGE;
        break;
    case SAVE_DELETE_WAIT_MESSAGE:
        saveSelectWork.deleteState = SAVE_DELETE_HANDLE_INPUT;
        break;
    case SAVE_DELETE_HANDLE_INPUT:
        switch (messageBox_handleInput(Static_Stats_Tables.controllerInputs[0].newInput)) {
        case MESSAGE_BOX_NO_INPUT:
            break;
        case MESSAGE_BOX_CONFIRMED:
            messageBox_close();
            break;
        case MESSAGE_BOX_CLOSED_YES:
            if (++saveSelectWork.deleteConfirmCount == 2) {
                fn_2_460EC(Static_Stats_Tables.selectedChallengeFile);
                startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_DELETE_CHALLENGE, 3, Static_Stats_Tables.selectedChallengeFile, MCARD_DIALOG_DELETE);
                cardCheck.menuContext = MCARD_CONTEXT_DELETE;
                currentDrawingItem->state = 0;
                saveSelectWork.deleteConfirmCount = 0;
                saveSelectWork.deleteState = SAVE_DELETE_WAIT_CARD;
            } else {
                saveSelectWork.deleteState = SAVE_DELETE_SHOW_MESSAGE;
            }
            break;
        case MESSAGE_BOX_DECLINED:
            messageBox_close();
            break;
        case MESSAGE_BOX_CLOSED_NO:
            saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
            saveSelectWork.closeFileMenu = TRUE;
            saveSelectWork.copySource = -1;
            saveSelectWork.deleteState = SAVE_DELETE_SHOW_MESSAGE;
            saveSelectWork.deleteConfirmCount = 0;
            saveSelectState = SAVE_SELECT_CHOOSE_FILE;
            break;
        }
        break;
    case SAVE_DELETE_WAIT_CARD:
#if VERSION < VERSION_JP // the demos show the file as deleted only when the card reports it or was turned down
        {
            s16 result = currentDrawingItem->state;

            if (result != 0) {
                switch (result) {
                case MCARD_RESULT_OK:
                case MCARD_RESULT_DECLINED:
                    saveSelectWork.anim = SAVE_SELECT_ANIM_DELETED;
                    saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
                    saveSelectWork.closeFileMenu = TRUE;
                    saveSelectWork.copySource = -1;
                    saveSelectWork.deleteState = SAVE_DELETE_SHOW_MESSAGE;
                    saveSelectWork.deleteConfirmCount = 0;
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                    break;
                case MCARD_RESULT_RETRY:
                    saveSelectState = SAVE_SELECT_CHOOSE_FILE;
                    break;
                }
            }
        }
#else
        if (currentDrawingItem->state != 0) {
            saveSelectWork.anim = SAVE_SELECT_ANIM_DELETED;
            saveSelectWork.menuAnim = FILE_MENU_ANIM_CLOSE;
            saveSelectWork.closeFileMenu = TRUE;
            saveSelectWork.copySource = -1;
            saveSelectWork.deleteState = SAVE_DELETE_SHOW_MESSAGE;
            saveSelectWork.deleteConfirmCount = 0;
            saveSelectState = SAVE_SELECT_CHOOSE_FILE;
        }
#endif
        break;
    }
}

void saveSelect_insertFileMenuTask(void) {
    insertSceneTask(saveSelect_initFileMenuScene, 0x3000);
}

void saveSelect_initFileMenu(void) {
    if (SAVE_SELECT_SLOTS[superstarUnlocked[UNLOCK_CHALLENGE_FILE]].fileCleared != 0) {
        if (SAVE_SELECT_SLOTS[Static_Stats_Tables.selectedChallengeFile].inProgress != 0) {
            menuCursors.challengeFileAction = FILE_OPTION_CONTINUE;
            saveSelectWork.menuKind = FILE_MENU_CLEARED_IN_PROGRESS;
            saveSelectWork.optionEnabled[FILE_OPTION_FIRST] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_CONTINUE] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_STRONG_FIRST] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_COPY] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_DELETE] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_CANCEL] = 1;
        } else {
            menuCursors.challengeFileAction = FILE_OPTION_STRONG_FIRST;
            saveSelectWork.menuKind = FILE_MENU_CLEARED;
            saveSelectWork.optionEnabled[FILE_OPTION_FIRST] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_CONTINUE] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_STRONG_FIRST] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_COPY] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_DELETE] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_CANCEL] = 1;
        }
    } else {
        if (SAVE_SELECT_SLOTS[Static_Stats_Tables.selectedChallengeFile].inProgress != 0) {
            menuCursors.challengeFileAction = FILE_OPTION_CONTINUE;
            saveSelectWork.menuKind = FILE_MENU_IN_PROGRESS;
            saveSelectWork.optionEnabled[FILE_OPTION_FIRST] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_CONTINUE] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_STRONG_FIRST] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_COPY] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_DELETE] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_CANCEL] = 1;
        } else {
            menuCursors.challengeFileAction = FILE_OPTION_FIRST;
            saveSelectWork.menuKind = FILE_MENU_EMPTY_FILE;
            saveSelectWork.optionEnabled[FILE_OPTION_FIRST] = 1;
            saveSelectWork.optionEnabled[FILE_OPTION_CONTINUE] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_STRONG_FIRST] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_COPY] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_DELETE] = 0;
            saveSelectWork.optionEnabled[FILE_OPTION_CANCEL] = 1;
        }
    }
}

#if VERSION >= VERSION_JP // the demos load the save from the card again in place of this
void saveSelect_loadSavedTeam(void) {
    CharacterStats *src;
    s32 i;
    CharacterStats *dst;
    E(s8, CHAR_ID) charID;

    Static_Stats_Tables.captainSelectedID[0] = g_Challenge.captainCharID;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        cursorPositions.roster.rosterCharID[0][i] = g_Challenge.savedLineup[i].charID;
        charID = cursorPositions.roster.rosterCharID[0][i];
        src = &Static_Stats_Tables.characterStats[charID / CHAR_STATS_PER_ROW][charID % CHAR_STATS_PER_ROW];
        dst = &inMemRoster[0][i];
        copyCharacterStats(dst, src);
        lineUpInfoStruct[0][i].battingOrder = i;
        lineUpInfoStruct[0][i].rosterSlot = i;
        cursorPositions.roster.positionSwapMapping[0][i] = g_Challenge.savedLineup[i].fieldingPosition;
        lineUpInfoStruct[0][i].fieldingPosition = g_Challenge.savedLineup[i].fieldingPosition;
    }
    teamLogoDetermination(0);
}
#endif
