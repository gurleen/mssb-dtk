#include "menus/options/options_screen.h"
#include "menus/system/menu_screen.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/character_select/css_work.h"
#include "menus/system/menu_utils.h"
#include "main/frontend/game_set_up_step.h"
#include "main/sound/menu_music.h"
#include "main/system/controller_init.h"
#include "menus/options/options_ui.h"
#include "menus/system/yd_step.h"
#include "menus/character_select/menu_cursors.h"

#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_menus_options_screen
#include "header_rep_data.h"
#include "menus/system/debug_menu_text.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "musyx/musyx.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/ui/scene_transition.h"
#include "main/system/scene_task_list.h"
#include "main/sound/sound_setup.h"
#include "main/frontend/process_code_update.h"
#include "C3/geoPalette/DisplayObject.h"
#include "main/system/system_state.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mcard/mcard_scene.h"

// The calls here use the u8 result as an int, without extending it again.
// Cast: getSavedOptionValue returns u8; this macro is typed as returning int.
#ifdef __MWERKS__
#define SAVED_OPTION ((int (*)(s32))getSavedOptionValue)
#else
#define SAVED_OPTION getSavedOptionValue
#endif

enum {
#if VERSION >= VERSION_US
    OPTIONS_SCREEN_ENTER = 0,
    OPTIONS_SCREEN_SETUP = 1,
    OPTIONS_SCREEN_WAIT_SETUP = 2,
    OPTIONS_SCREEN_INPUT = 3,
    OPTIONS_SCREEN_EXIT = 4,
    OPTIONS_SCREEN_SAVE = 5,
    OPTIONS_SCREEN_SAVE_WAIT = 6,
#else
    OPTIONS_SCREEN_SETUP = 0,
    OPTIONS_SCREEN_INPUT = 1,
    OPTIONS_SCREEN_EXIT = 2,
    OPTIONS_SCREEN_SAVE = 3,
    OPTIONS_SCREEN_SAVE_WAIT = 4,
#endif
};

DebugMenuText debugMenuText_optionsScreen = {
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

/* Unreferenced debug labels for the three options and their values. */
char optionsScreenLabels[8][0x20] = {
    "MUSIC", "SOUND", "VIBRATION", "MONAURAL", "STEREO", "SURROUND", "ON", "OFF",
};

OptionsState optionsWork;


static inline BOOL optionsDiffer(void) {
    BOOL changed = FALSE;

    if (audioFileDescriptors.enableMusic != SAVED_OPTION(OPTIONS_ITEM_MUSIC) || audioFileDescriptors.soundModeSetting != SAVED_OPTION(OPTIONS_ITEM_SOUND_MODE) ||
        g_System.rumbleOn != SAVED_OPTION(OPTIONS_ITEM_RUMBLE)) {
        changed = TRUE;
    }
    return changed;
}

// .text:0x00019D04 size:0x228 mapped:0x80658D98
void optionsScreen(void) {
    switch (optionsWork.screen) {
#if VERSION >= VERSION_US
    case OPTIONS_SCREEN_ENTER:
        if (sceneTransition.covered == 0) {
            break;
        }
        optionsWork.screen = OPTIONS_SCREEN_SETUP;
#endif
    case OPTIONS_SCREEN_SETUP:
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        menuCursors.options[0] = 0;
        menuCursors.options[1] = 0;
        options_openUI();
        updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_OPEN);
        optionsWork.prevCursor = 0;
        optionsWork.cursor = 0;
        optionsWork.editing = FALSE;
        options_loadCurrentSettings();
        optionsWork.musicWasOn = optionsWork.music != 0;
        optionsWork.screen = US_JP(OPTIONS_SCREEN_WAIT_SETUP, OPTIONS_SCREEN_INPUT);
        break;
#if VERSION >= VERSION_US
    case OPTIONS_SCREEN_WAIT_SETUP:
        if (gameSetUpStep.currentCharacterSelectProcess[0] == 0) {
            optionsWork.screen = OPTIONS_SCREEN_INPUT;
        }
        break;
#endif
    case OPTIONS_SCREEN_INPUT:
        options_handleInput(Static_Stats_Tables.playerNumberByPort[0]);
        break;
    case OPTIONS_SCREEN_SAVE:
        options_saveSettings();
        startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
        currentDrawingItem->state = 0;
        optionsWork.screen = OPTIONS_SCREEN_SAVE_WAIT;
        break;
    case OPTIONS_SCREEN_SAVE_WAIT: {
        s16 result = currentDrawingItem->state;

        if (result != 0) {
            switch (result) {
            case MCARD_RESULT_OK:
            case MCARD_RESULT_DECLINED:
                updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_CLOSE);
                optionsWork.screen = OPTIONS_SCREEN_EXIT;
#if VERSION < VERSION_JP // the demos close the overlay at once
                optionsWork.closeOverlay = TRUE;
#endif
                break;
            default:
                optionsWork.screen = OPTIONS_SCREEN_SAVE;
                break;
            }
        }
        break;
    }
    case OPTIONS_SCREEN_EXIT:
        if (gameSetUpStep.preventCursorMovement[0] == 0) {
#if VERSION >= VERSION_JP // the demos have closed it already
            optionsWork.closeOverlay = TRUE;
#endif
            optionsWork.screen = US_JP(OPTIONS_SCREEN_ENTER, OPTIONS_SCREEN_SETUP);
            menuNumber.removeNow = 1;
            changeScreenVariables(MENU_SCREEN_MAIN_MENU);
        }
        break;
    }
}

// .text:0x000197AC size:0x558 mapped:0x80658840
void options_handleInput(u8 port) {
    u8 changed = FALSE;
    controllerInputStruct input;

    if (Static_Stats_Tables.playerNumberByPort[port] == -1) {
        return;
    }
    memset(&input, 0, sizeof(input));
    input.currentHeldInput = Static_Stats_Tables.controllerInputs[port].currentHeldInput;
    input.newInput = Static_Stats_Tables.controllerInputs[port].newInput;
    input.processedInput = Static_Stats_Tables.controllerInputs[port].processedInput;

    if (input.newInput & INPUT_BUTTON_A) {
        if (optionsWork.editing != FALSE) {
            options_applySetting();
        } else {
            optionsWork.editing = TRUE;
        }
        updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_TOGGLE_EDIT);
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[MENU_SFX_CONFIRM - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
    } else if (input.newInput & INPUT_BUTTON_B) {
        if (optionsWork.editing != FALSE) {
            optionsWork.editing = FALSE;
            updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_TOGGLE_EDIT);
            options_revertSettings();
        } else if (cardCheck.cardDeclined != 0) {
            options_saveSettings();
#if VERSION < VERSION_JP // the demos remove the options overlay as soon as the screen starts to close
            optionsWork.closeOverlay = TRUE;
#endif
            updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_CLOSE);
            optionsWork.screen = OPTIONS_SCREEN_EXIT;
#if VERSION >= VERSION_US
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[MENU_SFX_CANCEL - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
#endif
            return;
        } else {
            if (optionsDiffer()) {
                optionsWork.screen = OPTIONS_SCREEN_SAVE;
            } else {
#if VERSION < VERSION_JP // the demos close the overlay at once
                optionsWork.closeOverlay = TRUE;
#endif
                updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_CLOSE);
                optionsWork.screen = OPTIONS_SCREEN_EXIT;
            }
        }
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[MENU_SFX_CANCEL - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
    } else if (input.processedInput & INPUT_BUTTON_UP) {
        if (optionsWork.editing == FALSE) {
            optionsWork.prevCursor = optionsWork.cursor;
            optionsWork.cursor--;
            if (optionsWork.cursor < 0) {
                optionsWork.cursor = OPTIONS_ITEM_RUMBLE;
            } else if (optionsWork.music == 0 && optionsWork.cursor == OPTIONS_ITEM_SOUND_MODE) {
                optionsWork.cursor--;
            }
            updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input.processedInput & INPUT_BUTTON_DOWN) {
        if (optionsWork.editing == FALSE) {
            optionsWork.prevCursor = optionsWork.cursor;
            optionsWork.cursor = optionsWork.cursor + 1;
            if (optionsWork.cursor == OPTIONS_ITEM_COUNT) {
                optionsWork.cursor = OPTIONS_ITEM_MUSIC;
            } else if (optionsWork.music == 0 && optionsWork.cursor == OPTIONS_ITEM_SOUND_MODE) {
                optionsWork.cursor = optionsWork.cursor + 1;
            }
            updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_MOVE);
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input.newInput & INPUT_BUTTON_LEFT) {
        if (optionsWork.editing != FALSE) {
            switch (optionsWork.cursor) {
            case OPTIONS_ITEM_MUSIC: {
                changed = optionsWork.music == 0;
                optionsWork.music = 1;
                optionsWork._0A = 0;
                break;
            }
            case OPTIONS_ITEM_SOUND_MODE: {
                s8 old = optionsWork.soundMode;
                optionsWork.prevSoundMode = old;
                if (old > 0) {
                    optionsWork.soundMode = old - 1;
                    changed = TRUE;
                }
                break;
            }
            case OPTIONS_ITEM_RUMBLE: {
                changed = optionsWork.rumble == 0;
                optionsWork.rumble = 1;
                break;
            }
            }
            if (changed) {
                updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    } else if (input.newInput & INPUT_BUTTON_RIGHT) {
        if (optionsWork.editing != FALSE) {
            switch (optionsWork.cursor) {
            case OPTIONS_ITEM_MUSIC: {
                u8 old = optionsWork.music;
                optionsWork.music = 0;
                if (optionsWork.music == 0) {
                    optionsWork._0A = 0;
                } else {
                    optionsWork._0A = 1;
                }
                if (old != optionsWork.music) {
                    changed = TRUE;
                }
                break;
            }
            case OPTIONS_ITEM_SOUND_MODE: {
                u8 old = optionsWork.soundMode;
                optionsWork.prevSoundMode = old;
                optionsWork.soundMode = optionsWork.soundMode + 1;
                // Past the end of the list, the mode stays on the last one (SURROUND) and does not wrap.
                if (optionsWork.soundMode == OPTIONS_SOUND_MODE_COUNT) {
                    optionsWork.soundMode = OPTIONS_SOUND_MODE_SURROUND;
                }
                if (old != optionsWork.soundMode) {
                    changed = TRUE;
                }
                break;
            }
            case OPTIONS_ITEM_RUMBLE: {
                u8 old = optionsWork.rumble;
                optionsWork.rumble = 0;
                if (old != optionsWork.rumble) {
                    changed = TRUE;
                }
                break;
            }
            }
            if (changed) {
                updateCharacterSelectProcessCode(0, OPTIONS_PROCESS_MOVE);
            }
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        }
    }
}

// .text:0x00019778 size:0x34 mapped:0x8065880C
void options_loadCurrentSettings(void) {
    optionsWork.music = audioFileDescriptors.enableMusic;
    optionsWork.rumble = g_System.rumbleOn;
    optionsWork.soundMode = audioFileDescriptors.soundMode;
}

// .text:0x000195DC size:0x19C mapped:0x80658670
void options_applySetting(void) {
    switch (optionsWork.cursor) {
    case OPTIONS_ITEM_MUSIC:
        if (optionsWork.music != 0 && audioFileDescriptors.enableMusic == 0) {
            resetMenuMusic();
            insertSceneTask(startMenuMusic, 0x1000);
        } else if (optionsWork.music == 0 && audioFileDescriptors.enableMusic != 0) {
            stopMenuMusic();
        }
        audioFileDescriptors.enableMusic = optionsWork.music;
        optionsWork.musicWasOn = optionsWork.music;
        break;
    case OPTIONS_ITEM_SOUND_MODE:
        if (optionsWork.soundMode != audioFileDescriptors.soundMode) {
            stopMenuMusic();
            if (optionsWork.soundMode == OPTIONS_SOUND_MODE_STEREO) {
                audioFileDescriptors.soundMode = OPTIONS_SOUND_MODE_STEREO;
            } else if (optionsWork.soundMode == OPTIONS_SOUND_MODE_MONO) {
                audioFileDescriptors.soundMode = OPTIONS_SOUND_MODE_MONO;
            } else {
                audioFileDescriptors.soundMode = OPTIONS_SOUND_MODE_SURROUND;
            }
            setSoundOutputMode(audioFileDescriptors.soundMode);
            insertSceneTask(startMenuMusic, 0x1000);
            audioFileDescriptors.soundMode = optionsWork.soundMode;
        }
        break;
    case OPTIONS_ITEM_RUMBLE:
        if (optionsWork.rumble != 0) {
            g_System.rumbleOn = 1;
            startRumble(0, 0x32, 1);
        } else {
            g_System.rumbleOn = 0;
        }
        break;
    }
    optionsWork.editing = FALSE;
}

// .text:0x000195D8 size:0x4 mapped:0x8065866C
void fn_2_195D8(void) {
}

// .text:0x00019554 size:0x84 mapped:0x806585E8
BOOL options_haveSettingsChanged(void) {
    s8 changed = FALSE;

    if (audioFileDescriptors.enableMusic != SAVED_OPTION(OPTIONS_ITEM_MUSIC) || audioFileDescriptors.soundModeSetting != SAVED_OPTION(OPTIONS_ITEM_SOUND_MODE) ||
        g_System.rumbleOn != SAVED_OPTION(OPTIONS_ITEM_RUMBLE)) {
        changed = TRUE;
    }
    return changed;
}

// .text:0x00019520 size:0x34 mapped:0x806585B4
void options_revertSettings(void) {
    optionsWork.music = audioFileDescriptors.enableMusic;
    optionsWork.rumble = g_System.rumbleOn;
    optionsWork.soundMode = audioFileDescriptors.soundMode;
}

// .text:0x000194E8 size:0x38 mapped:0x8065857C
void options_saveSettings(void) {
    saveSoundSettings();
    inningSetting._pad_23[2] = g_System.rumbleOn;
}

// .text:0x000194BC size:0x2C mapped:0x80658550
void options_setActorLight(ActorObjectEntry *entry) {
    if (entry->drawArgs[0] != 0) {
        setLITLightPtr((void *)entry->drawArgs[0]);
    }
}
