#include "game/practice/practice_menu.h"
#define REP_HEADER_DATA_FN getRepHeaderData_practiceMenu
#include "header_rep_data.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "game/practice/guided_practice.h"
#include "game/practice/batting_practice.h"
#include "game/practice/fielding_practice.h"
#include "game/practice/practice_scene.h"
#include "game/match_setup/roster_init.h"
#include "game/match_setup/pause_menu.h"
#include "game/sound/m_sound.h"
#include "stl/stdlib.h"
#include "Dolphin/stl.h"
#include "musyx/musyx.h"
#include "main/ui/scene_transition.h"
#include "main/model/model.h"
#include "main/system/scene_task_list.h"
#include "main/sound/menu_music.h"
#include "main/text/text.h"
#include "HugeAnimStruct.h"
#include "main/frontend/character_select.h"
#include "game/minigame/minigame_framework.h"
#include "main/sound/menu_sound.h"
#include "game/match_setup/match_end.h"
#include "game/math/saturating_increment.h"
#include "game/hud/match_hud_state.h"
#include "main/system/system_state.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"


#define CHAR_STATS(charID) (((CharacterStats*)&Static_Stats_Tables)[(charID)])
#define PLAYER_KEY(charID) (CHAR_STATS(charID).stats.FieldingArm * 2 + CHAR_STATS(charID).stats.BattingStance)

// .text:0x000B5D78 size:0x104
void practiceMenu(void) {
    if (g_Practice.returnToPracticeMenuState != 0) {
        switch (g_Practice.returnToPracticeMenuState) {
        case RETURN_TO_MENU_MUSIC_STATE_FADE_START:
            setStadiumSoundReverb(-1);
            g_Practice.returnToPracticeMenuState = RETURN_TO_MENU_MUSIC_STATE_FADING;
            sound_crowd_EffectsStruct.characterBankLoadStep = 0;
            sound_crowd_EffectsStruct.musicFadeState = 1;
            sound_crowd_EffectsStruct.musicFadeFrames = 1;
            /* fallthrough */
        case RETURN_TO_MENU_MUSIC_STATE_FADING:
            g_Practice.returnToPracticeMenuState = RETURN_TO_MENU_MUSIC_STATE_START_MENU_MUSIC;
            break;
        default:
            insertSceneTask(startMenuMusic, 1);
            g_Practice.returnToPracticeMenuState = 0;
            break;
        }
    } else {
        SATURATING_INCREMENT_U16(g_Practice.practiceMenu_framesOnCurrMenuScreen);
        switch (g_Practice.practiceMenuScreen) {
        case PRACTICE_MENU_SCREEN_TYPE_SELECT:
            practice_mainMenu_stateHandling();
            break;
        case PRACTICE_MENU_SCREEN_PITCHING:
        case PRACTICE_MENU_SCREEN_BATTING:
        case PRACTICE_MENU_SCREEN_FIELDING:
        case PRACTICE_MENU_SCREEN_BASERUNNING:
        case PRACTICE_MENU_SCREEN_FREEPLAY:
            practice_subMenu_stateHandling();
            break;
        case PRACTICE_MENU_SCREEN_CHARACTER_SELECT:
            practiceMenu_characterSelectStateHandling();
            break;
        }
    }
}

// .text:0x000B5D4C size:0x2C
void practiceMenu_setScreen(int screen) {
    g_Practice.practiceMenuScreen = screen;
    g_Practice.practiceState = PRACTICE_STATE_0;
    pauseControl.state = PRACTICE_PAUSE_STATE_OPEN;
    g_Practice.practiceMenu_framesOnCurrMenuScreen = 0;
    g_Practice.framesInCurrTransitionState = 0;
}

// .text:0x000B5CB4 size:0x98
void unused_practiceMenu_updateMusic(void) {
    switch (g_Practice.returnToPracticeMenuState) {
    case RETURN_TO_MENU_MUSIC_STATE_FADE_START:
        setStadiumSoundReverb(-1);
        g_Practice.returnToPracticeMenuState = RETURN_TO_MENU_MUSIC_STATE_FADING;
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        sound_crowd_EffectsStruct.musicFadeState = 1;
        sound_crowd_EffectsStruct.musicFadeFrames = 1;
        /* fallthrough */
    case RETURN_TO_MENU_MUSIC_STATE_FADING:
        g_Practice.returnToPracticeMenuState = RETURN_TO_MENU_MUSIC_STATE_START_MENU_MUSIC;
        break;
    default:
        insertSceneTask(startMenuMusic, 1);
        g_Practice.returnToPracticeMenuState = 0;
        break;
    }
}

// .text:0x000B5818 size:0x49C
void practice_mainMenu_stateHandling(void) {
    switch (g_Practice.practiceState) {
    case PRACTICE_STATE_0:
        g_Practice.subMenuCursor = 0;
        g_Practice.framesSincePracticeMenuDefaultTransition = 0;
        practice_loadCharacterData();
        if (g_Practice.showMenuIntro != 0) {
            updatePracticeTransitionState(PRACTICE_STATE_1);
        } else {
            updatePracticeTransitionState(PRACTICE_STATE_2);
        }
        g_Practice.showMenuIntro = FALSE;
        break;
    case PRACTICE_STATE_1:
        if (hugeAnimStruct.lineupLoadStep >= 10) {
            updatePracticeTransitionState(PRACTICE_STATE_2);
        }
        break;
    case PRACTICE_STATE_2:
        changeScene(SCENE_TRANSITION_RANDOM_IN, 6);
        updatePracticeTransitionState(PRACTICE_STATE_3);
        break;
    case PRACTICE_STATE_3:
        if (g_Practice.framesSincePracticeMenuDefaultTransition > 30) {
            updatePracticeTransitionState(PRACTICE_STATE_4);
        }
        break;
    case PRACTICE_STATE_4:
        practice_mainMenu_handleInput();
        g_Practice.framesSincePracticeMenuDefaultTransition = 0;
        break;
    case PRACTICE_STATE_5:
        if (g_Practice.menuGraphicsLoaded != 0) {
            updatePracticeTransitionState(PRACTICE_STATE_6);
        }
        break;
    case PRACTICE_STATE_6:
        if (g_MatchHudState[MATCH_HUD_MENU_CURSOR_MOVING] != 0) {
            break;
        }
        switch (g_Practice.selectedPracticeType) {
        case PRACTICE_TYPE_PITCHING:
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_PITCHING);
            break;
        case PRACTICE_TYPE_BATTING:
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_BATTING);
            break;
        case PRACTICE_TYPE_FIELDING:
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_FIELDING);
            break;
        case PRACTICE_TYPE_BASERUNNING:
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_BASERUNNING);
            break;
        case PRACTICE_TYPE_FREEPLAY:
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_FREEPLAY);
            break;
        }
        break;
    case PRACTICE_STATE_7: {
        int result = exitMenu_main(g_Controls[g_System.titlePort].newButtonInput);

        switch (result) {
        case EXIT_MENU_RESULT_QUIT:
            if (g_Practice.progressNeedsSave != 0) {
                messageBox_forceClosed();
                endGame_resetSaveStage();
            } else {
                changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
            }
            updatePracticeTransitionState(PRACTICE_STATE_8);
            break;
        case EXIT_MENU_RESULT_CANCEL:
            updatePracticeTransitionState(PRACTICE_STATE_4);
            break;
        }
        break;
    }
    case PRACTICE_STATE_8:
        if (g_Practice.menuGraphicsLoaded == 0) {
            break;
        }
        if (g_Practice.progressNeedsSave != 0) {
            if (endGame_memoryCardSaveStep(3) != 0) {
                changeScene(SCENE_TRANSITION_RANDOM_OUT, 6);
                g_Practice.progressNeedsSave = FALSE;
            }
        } else if (sceneTransition.covered != 0) {
            stopMenuMusic();
            messageBox_forceClosed();
            switchSecondaryGameMode(SECONDARY_GAME_MODE_RETURN_TO_MENU);
#if VERSION >= VERSION_JP // the demos don't stop drawing the characters here
            hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF;
#endif
        }
        break;
    default:
        break;
    }

    if (g_Practice.menuGraphicsLoaded == 0) {
        if (loadLineupCharacters(g_GameLogic.teamFielding)) {
            g_Practice.menuGraphicsLoaded = TRUE;
        }
    }
}

// .text:0x000B5694 size:0x184
void practice_mainMenu_handleInput(void) {
    InputStruct* input = &g_Controls[g_Practice.playerPort];

    if (g_MatchHudState[MATCH_HUD_MENU_CURSOR_MOVING] == 0) {
        if (input->newButtonInput & INPUT_BUTTON_A) {
            updatePracticeTransitionState(PRACTICE_STATE_5);
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else if (input->newButtonInput & INPUT_BUTTON_B) {
            exitMenu_resetFrame();
            updatePracticeTransitionState(PRACTICE_STATE_7);
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else if (input->repeatButtonInput & INPUT_BUTTON_LEFT) {
            if (g_Practice.practiceTypeCursor != PRACTICE_TYPE_PITCHING) {
                g_Practice.practiceTypeCursor--;
            } else {
                g_Practice.practiceTypeCursor = PRACTICE_TYPE_FREEPLAY;
            }
            g_MatchHudState[MATCH_HUD_MENU_CURSOR_DIRECTION] = 1;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else if (input->repeatButtonInput & INPUT_BUTTON_RIGHT) {
            if (++g_Practice.practiceTypeCursor >= PRACTICE_MENU_TYPE_COUNT) {
                g_Practice.practiceTypeCursor = PRACTICE_TYPE_PITCHING;
            }
            g_MatchHudState[MATCH_HUD_MENU_CURSOR_DIRECTION] = 2;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    }
    g_Practice.selectedPracticeType = practiceMenu_types[g_Practice.practiceTypeCursor];
    *(s8*)&g_MatchHudState[MATCH_HUD_MENU_CURSOR] = g_Practice.practiceTypeCursor;
}

// .text:0x000B51E4 size:0x4B0
void practice_subMenu_stateHandling(void) {
    switch (g_Practice.practiceState) {
    case PRACTICE_STATE_0:
        g_Practice.subMenuGraphicsLoaded = FALSE;
        hugeAnimStruct.loadState = FALSE;
        hugeAnimStruct.lineupLoadStep = FALSE;
        hugeAnimStruct.endOfGameLineup = FALSE;
        practice_loadCharacterData();
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING) {
            practice_loadCharacter(0, 0, CHAR_ID_MARIO, -1);
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING) {
            practice_loadCharacter(0, 0, CHAR_ID_LUIGI, -1);
            practice_loadCharacter(1, 0, CHAR_ID_MARIO, -1);
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING) {
            practice_loadCharacter(0, 0, CHAR_ID_MARIO, -1);
            practice_loadCharacter(1, 0, CHAR_ID_LUIGI, -1);
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            practice_loadCharacter(1, 0, practiceMenu_baserunningPreviewChars[1], -1);
            practice_loadCharacter(1, 1, practiceMenu_baserunningPreviewChars[2], -1);
            practice_loadCharacter(1, 2, practiceMenu_baserunningPreviewChars[3], -1);
        }
        g_Practice.framesSincePracticeMenuDefaultTransition = 0;
        updatePracticeTransitionState(PRACTICE_STATE_1);
        break;
    case PRACTICE_STATE_1:
        if (g_Practice.menuGraphicsLoaded != 0 && g_Practice.framesSincePracticeMenuDefaultTransition > 30) {
            updatePracticeTransitionState(PRACTICE_STATE_2);
        }
        break;
    case PRACTICE_STATE_2:
        practice_subMenu_handleInput();
        break;
    case PRACTICE_STATE_3:
        g_Practice.framesSincePracticeMenuDefaultTransition = 0;
        updatePracticeTransitionState(PRACTICE_STATE_4);
        break;
    case PRACTICE_STATE_4:
        if (g_Practice.subMenuGraphicsLoaded == 0) {
            g_Practice.framesSincePracticeMenuDefaultTransition = 0;
            break;
        }
        if (g_Practice.framesSincePracticeMenuDefaultTransition < 30) {
            break;
        }
        if (g_Practice.framesSincePracticeMenuDefaultTransition == 30) {
            if (g_Practice.selectedPracticeType != PRACTICE_TYPE_FREEPLAY) {
                changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            }
            break;
        }
        if (sceneTransition.covered == 0 && g_Practice.selectedPracticeType != PRACTICE_TYPE_FREEPLAY) {
            break;
        }
        switch (g_Practice.selectedPracticeType) {
        case PRACTICE_TYPE_PITCHING:
            switchSecondaryGameMode(SECONDARY_GAME_MODE_PRACTICE_PITCHING);
            break;
        case PRACTICE_TYPE_BATTING:
            switchSecondaryGameMode(SECONDARY_GAME_MODE_PRACTICE_BATTING);
            break;
        case PRACTICE_TYPE_FIELDING:
            switchSecondaryGameMode(SECONDARY_GAME_MODE_PRACTICE_FIELDING);
            break;
        case PRACTICE_TYPE_BASERUNNING:
            switchSecondaryGameMode(SECONDARY_GAME_MODE_PRACTICE_BASERUNNING);
            break;
        case PRACTICE_TYPE_FREEPLAY:
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_CHARACTER_SELECT);
            break;
        }
        if (g_Practice.selectedPracticeType != PRACTICE_TYPE_FREEPLAY) {
            stopMenuMusic();
        }
        setTutorialState(TUTORIAL_STATE_LOADING);
        break;
    case PRACTICE_STATE_5:
        if (g_Practice.subMenuGraphicsLoaded != 0) {
            updatePracticeTransitionState(PRACTICE_STATE_6);
        }
        break;
    case PRACTICE_STATE_6:
        g_Practice.framesSincePracticeMenuDefaultTransition = 0;
        updatePracticeTransitionState(PRACTICE_STATE_7);
        break;
    case PRACTICE_STATE_7:
        if (g_Practice.framesSincePracticeMenuDefaultTransition >= 15) {
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_TYPE_SELECT);
        }
        break;
    default:
        break;
    }

    if (g_Practice.menuGraphicsLoaded == 0) {
        if (loadLineupCharacters(g_GameLogic.teamFielding)) {
            g_Practice.menuGraphicsLoaded = TRUE;
        }
    } else if (g_Practice.subMenuGraphicsLoaded == 0) {
        if (loadLineupCharacters(g_GameLogic.teamFielding)) {
            g_Practice.subMenuGraphicsLoaded = TRUE;
        }
    }
}

// .text:0x000B5090 size:0x154
void practice_subMenu_handleInput(void) {
    InputStruct* input = &g_Controls[g_Practice.playerPort];
    int count = practice_subMenus[g_Practice.selectedPracticeType].count;

    if (input->newButtonInput & INPUT_BUTTON_A) {
        g_Practice.practiceLevel = practice_subMenus[g_Practice.selectedPracticeType].levels[g_Practice.subMenuCursor];
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        updatePracticeTransitionState(PRACTICE_STATE_3);
    } else if (input->newButtonInput & INPUT_BUTTON_B) {
        updatePracticeTransitionState(PRACTICE_STATE_5);
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (input->repeatButtonInput & INPUT_BUTTON_UP) {
        if (g_Practice.subMenuCursor != 0) {
            g_Practice.subMenuCursor--;
        } else {
            g_Practice.subMenuCursor = count - 1;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else if (input->repeatButtonInput & INPUT_BUTTON_DOWN) {
        g_Practice.subMenuCursor++;
        if (g_Practice.subMenuCursor >= count) {
            g_Practice.subMenuCursor = 0;
        }
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }
}

// .text:0x000B4C40 size:0x450
void practiceMenu_characterSelectStateHandling(void) {
    if (g_GameLogic.gameStatusStep <= 2) {
        int slot;

        for (slot = 0; slot < MINIGAME_PLAYER_COUNT; slot++) {
            g_Minigame.selectSlots[slot].charReadyPrevInd = g_Minigame.selectSlots[slot].charReadyInd;
            g_Minigame.selectSlots[slot].charReadyInd = TRUE;
        }
    }

    switch (g_Practice.practiceState) {
    case PRACTICE_STATE_0: {
        int slots[MINIGAME_PLAYER_COUNT];
        int i;

        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            slots[i] = FALSE;
        }
        slots[g_Practice.playerPort] = TRUE;
        charGrid_initValues(slots[0], slots[1], slots[2], slots[3], TRUE, TRUE);
        charGrid_setCursors(0, 0, 0, 0, 0, 0);
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            CharacterStats* player;

            g_Minigame.selectSlots[i].loadedCharID = CHAR_ID_NONE;
            g_Minigame.selectSlots[i].confirmedInd = 0;
            g_Minigame.charChangeFrames[i] = FRAMES(20);
            player = &CHAR_STATS(g_Minigame.selectSlots[i].charID);
            g_Minigame.battingHandedness[i] = player->stats.BattingStance + player->stats.FieldingArm * 2;
        }
        hugeAnimStruct.loadState = FALSE;
        hugeAnimStruct.drawMode = HUGE_ANIM_DRAW_OFF_CENTER;
        g_Minigame.charLoadSlot = -1;

        g_GameLogic.framesInGameStatus_copy = 0;
        g_Practice.characterLoadStarted = FALSE;
        g_Practice.practiceState++;
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            g_Minigame.charLoadPending[i] = TRUE;
        }
        break;
    }
    case PRACTICE_STATE_1: {
        changeScene(SCENE_TRANSITION_FADE_IN, 6);
        if (g_GameLogic.framesInGameStatus_copy == 1) {
            InputStruct* input = &g_Controls[g_Practice.playerPort];
            int sel = charGrid_moveCursor(g_Practice.playerPort, input->buttonInput, input->newButtonInput, input->repeatButtonInput, 0);

            g_Minigame.selectSlots[g_Practice.playerPort].charID = sel;
            g_Minigame.battingHandedness[g_Practice.playerPort] = PLAYER_KEY(g_Minigame.selectSlots[g_Practice.playerPort].charID);
        }
        if (g_GameLogic.framesInGameStatus_copy > FRAMES(30)) {
            g_Minigame.charSelectState = 0;
            g_Practice.practiceState++;
        }
        break;
    }
    case PRACTICE_STATE_2:
        practiceMenu_updateCharacterSelect();
        practice_loadCharacter(0, 0, g_Minigame.selectSlots[g_Practice.playerPort].charID, g_Minigame.battingHandedness[g_Practice.playerPort]);
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        break;
    case PRACTICE_STATE_3:
        if (!practice_loadCharacterVoices()) {
            break;
        }
        if (g_GameLogic.framesInGameStatus_copy >= FRAMES(90)) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
        }
        if (sceneTransition.covered != 0) {
            g_Practice.practiceState++;
        }
        break;
    case PRACTICE_STATE_4:
        if (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING) {
            switchSecondaryGameMode(SECONDARY_GAME_MODE_PRACTICE_BATTING);
        } else if (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_PITCHING) {
            switchSecondaryGameMode(SECONDARY_GAME_MODE_PRACTICE_PITCHING);
        } else if (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BAT_AND_RUNNING) {
            switchSecondaryGameMode(SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING);
        } else {
            switchSecondaryGameMode(SECONDARY_GAME_MODE_FREE_FIELDING);
        }
        stopMenuMusic();
        setTutorialState(TUTORIAL_STATE_LOADING);
        break;
    case PRACTICE_STATE_5:
        g_GameLogic.framesInGameStatus_copy = 0;
        g_Practice.practiceState++;
        break;
    case PRACTICE_STATE_6:
        if (g_GameLogic.framesInGameStatus_copy >= 15) {
            practiceMenu_setScreen(PRACTICE_MENU_SCREEN_FREEPLAY);
        }
        break;
    }

    if (g_Practice.practiceState >= 2) {
        minigameCharLoadQueueUpdate();
    }
}

// .text:0x000B49D4 size:0x26C
void practiceMenu_updateCharacterSelect(void) {
#if VERSION < VERSION_JP // the demos always read the cursor buttons of the player's own pad
    InputStruct* cursorInput = &g_Controls[g_Practice.playerPort];
#endif
    int i;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        InputStruct* input;

        if (i != g_Practice.playerPort) {
            continue;
        }
        SATURATING_INCREMENT_U16(g_Minigame.charChangeFrames[i]);
        input = &g_Controls[i];

        if ((input->newButtonInput & INPUT_BUTTON_A) && g_Minigame.selectSlots[i].charID >= 0 &&
            g_Minigame.selectSlots[i].onBottomControlInd == 0) {
            if (charSelectStruct.randomTimer[i] < 0 && g_Minigame.selectSlots[i].charID == g_Minigame.selectSlots[i].loadedCharID &&
                g_Minigame.selectSlots[i].loadedHandedness == g_Minigame.selectSlots[i].wantedHandedness &&
                g_Minigame.selectSlots[i].charReadyInd != 0 && g_Minigame.selectSlots[i].charReadyPrevInd != 0) {
                g_Minigame.selectSlots[i].confirmedInd = TRUE;
                charGrid_setSlotTeam(i, g_Minigame.selectSlots[i].charID, TRUE);
                playPlayerSelectedSound(g_Minigame.selectSlots[i].charID);
                g_GameLogic.framesInGameStatus_copy = 0;
                g_Practice.practiceState = PRACTICE_STATE_3;
            }
        } else if (input->newButtonInput & INPUT_BUTTON_B) {
            g_GameLogic.framesInGameStatus_copy = 0;
            g_Practice.practiceState = PRACTICE_STATE_5;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            break;
        } else {
            int prevChar = g_Minigame.selectSlots[i].charID;
#if VERSION >= VERSION_JP // the demos read the buttons from the player's own pad
            int sel = charGrid_moveCursor(i, input->buttonInput, input->newButtonInput, input->repeatButtonInput, 0);
#else
            int sel = charGrid_moveCursor(i, cursorInput->buttonInput, cursorInput->newButtonInput, cursorInput->repeatButtonInput, 0);
#endif

#if VERSION >= VERSION_JP // the demos have no row of controls below the characters
            if (sel >= 0)
#endif
            {
                g_Minigame.selectSlots[i].charID = sel;
                if (prevChar != g_Minigame.selectSlots[i].charID) {
                    g_Minigame.charChangeFrames[i] = 0;
                    g_Minigame.battingHandedness[i] = PLAYER_KEY(g_Minigame.selectSlots[i].charID);
                }
#if VERSION >= VERSION_JP // the demos have no row of controls below the characters
                g_Minigame.selectSlots[i].onBottomControlInd = FALSE;
            } else {
                g_Minigame.selectSlots[i].charID = getCursorCharacter(i);
                g_Minigame.selectSlots[i].onBottomControlInd = TRUE;
                g_Minigame.selectSlots[i].charReadyInd = FALSE;
#endif
            }
        }

        if (input->newButtonInput & INPUT_BUTTON_X) {
            g_Minigame.battingHandedness[i] = g_Minigame.battingHandedness[i] + 1;
            if (g_Minigame.battingHandedness[i] > 3) {
                g_Minigame.battingHandedness[i] = 0;
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    }
}

