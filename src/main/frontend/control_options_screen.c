#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/frontend/control_options_screen.h"
#include "main/sound/sound_ids.h"
#include "game/math/vec_math.h"
#include "main/system/input_types.h"
#include "main/system/rel_loader.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/frontend/game_settings_screen.h"
#include "main/frontend/game_settings_values.h"
#include "main/frontend/process_code_update.h"
#include "main/team_management/orderchange.h"
#include "musyx/musyx.h"
#include "main/frontend/menu_header.h"
#include "main/sound/sound_setup.h"
#include "main/frontend/game_set_up_step.h"
#include "main/frontend/menu_numbers.h"

/* Byte at offset off of gameSettings, whose fields past 0x33 are not yet named. */


/* Moves the port's cursor (gameSettings + 0x65) up or down the settings list, keeping the old row at + 0x69. */
static inline void moveOptionsCursor(controllerInputStruct *in, u8 idx) {
    s32 value;
    s32 limit;

    value = gameSettings.cursor[idx];
    gameSettings.prevCursor[idx] = gameSettings.cursor[idx];

    if (gameSettings.page == GAME_SETTINGS_PAGE_SETTINGS) {
        limit = GAME_SETTING_COUNT;
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
        limit = CONTROL_OPTION_COUNT;
    } else {
        limit = 2;
    }

    if (in->processedInput & INPUT_BUTTON_UP) {
        value--;
        if (value < 0) {
            if (gameSettings.page == GAME_SETTINGS_PAGE_SETTINGS) {
                value = GAME_SETTING_MERCY;
            } else {
                value = CONTROL_OPTION_DROP_SPOT;
            }
        }
        updateCharacterSelectProcessCode(idx, GAME_SETTINGS_PROCESS_CHANGE);
        playMenuInputSound(0x8);
    } else if (in->processedInput & INPUT_BUTTON_DOWN) {
        value++;
        if (value == limit) {
            value = 0;
        }
        updateCharacterSelectProcessCode(idx, GAME_SETTINGS_PROCESS_CHANGE);
        playMenuInputSound(0x4);
    }

    gameSettings.cursor[idx] = value;
}

void controlOptionsScreen(u8 port) {
    u8 found = FALSE;
    s8 idx;
    controllerInputStruct inputs;
    controllerInputStruct *in;

    if (g_d_GameSettings.PlayerPorts[port] == Static_Stats_Tables.playerNumberByPort[port]) {
        idx = port;
        found = TRUE;
    }

    if (!found) {
        return;
    }

    if (gameSetUpStep.currentCharacterSelectProcess[0] != 0 || gameSetUpStep.currentCharacterSelectProcess[1] != 0) {
        return;
    }

    in = &inputs;
    in->currentHeldInput = 0;
    in->newInput = 0;
    in->processedInput = 0;
    in->currentHeldInput = Static_Stats_Tables.controllerInputs[idx].currentHeldInput;
    in->newInput = Static_Stats_Tables.controllerInputs[idx].newInput;
    in->processedInput = Static_Stats_Tables.controllerInputs[idx].processedInput;

    if ((inputs.processedInput & INPUT_BUTTON_UP) || (inputs.processedInput & INPUT_BUTTON_DOWN)) {
        moveOptionsCursor(&inputs, idx);
    } else if (inputs.processedInput & INPUT_BUTTON_LEFT) {
        gameSettingsLeftRightPressed(0, (u8)idx);
    } else if (inputs.processedInput & INPUT_BUTTON_RIGHT) {
        gameSettingsLeftRightPressed(1, (u8)idx);
    } else if ((inputs.newInput & INPUT_TRIGGER_L) || (inputs.newInput & INPUT_BUTTON_B)) {
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME && gameSettings.page == GAME_SETTINGS_PAGE_CONTROLS) {
            gameSettings.page = GAME_SETTINGS_PAGE_SETTINGS;
            gameSettings.step = GAME_SETTINGS_STEP_SETTINGS_INPUT;

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                menuNumber.screen = MENU_HEADER_CHALLENGE_GAME_SETTINGS;
                menuNumber.prevLabel = menuNumber.label;
                menuNumber.label = menuHeaderScreens[MENU_HEADER_CHALLENGE_GAME_SETTINGS].label;
            } else {
                menuNumber.screen = MENU_HEADER_GAME_SETTINGS;
                menuNumber.prevLabel = menuNumber.label;
                menuNumber.label = menuHeaderScreens[MENU_HEADER_GAME_SETTINGS].label;
            }

            updateCharacterSelectProcessCode(0, GAME_SETTINGS_PROCESS_TO_SETTINGS);
            if (inputs.newInput & INPUT_BUTTON_B) {
                playMenuInputSound(0x200);
            }
#if VERSION >= VERSION_JP // the demos have no sound for the L trigger
            else {
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
#endif
        }
    }
}
