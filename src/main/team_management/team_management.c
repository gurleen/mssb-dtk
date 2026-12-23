#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/team_management/team_management.h"
#include "main/challenge/unlocks.h"
#include "game/math/vec_math.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/rel_loader.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "game/challenge/challenge_state.h"
#include "menus/system/yd_step.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/set_menu_number.h"
#include "main/frontend/process_code_update.h"

#include "main/team_management/orderchange.h"
#include "main/team_management/roster_copy.h"
#include "Dolphin/pad.h"
#include "Dolphin/stl.h"
#include "musyx/musyx.h"
#include "menus/system/menu_screen.h"
#include "main/mcard/mcard_message_box.h"
#include "main/frontend/menu_header.h"
#include "main/frontend/game_set_up_step.h"
#include "main/sound/sound_setup.h"
#include "main/frontend/menu_numbers.h"


/* .sbss is laid out in reverse declaration order. The first two are read only
 * by menus.rel; docs/splits.md, "Fifth pass", says why they are here. */
u8 startupCardCheckDone;
u8 stadiumSelectFlags[8];
LineUpInfo swapLineUpInfo[TEAMS_PER_GAME];
u8 swapRosterSlot[4];
u8 startMatchConfirmStep;
u8 unused_swapStarted;
/* Commons. Other files own the last three, but mwld counts them in the first
 * one's slot: 0x140 + 0x3C + 0x48 + 0xB40 + 0x5C = 0xD60 (docs/splits.md,
 * "Fifth pass"). */
CharacterStats swapCharacterStats[TEAMS_PER_GAME];
MatchInfo_s g_MatchInfo;
COMMON LineUpInfo lineUpInfoStruct[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
COMMON CharacterStats inMemRoster[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
COMMON MessageBoxOwner cardCheck;

// The linker lays out a file's commons in first-use order, and swapCharacterStats
// comes first. This unreferenced leaf uses it before any function uses
// inMemRoster; mwld dead-strips it.
static CharacterStats* teamManagement_firstCommon(void) { return swapCharacterStats; }


u8 teamManagement_pickOrSwapCharacter(u8 charSelected, u8 team);

static inline void teamManagement_setRosterView(u8 team, u8 view) {
    g_TeamManagement.prevRosterView[team] = g_TeamManagement.rosterView[team];
    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        if (view == ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
            g_TeamManagement.onFieldingAlignmentScreen2[team]++;
            if ((s8)g_TeamManagement.onFieldingAlignmentScreen2[team] > 1) {
                g_TeamManagement.onFieldingAlignmentScreen2[team] = 1;
            }
        } else {
            g_TeamManagement.onFieldingAlignmentScreen2[team]--;
            if ((s8)g_TeamManagement.onFieldingAlignmentScreen2[team] < 0) {
                g_TeamManagement.onFieldingAlignmentScreen2[team] = 0;
            }
        }
        if (g_TeamManagement.rosterView[team] != view) {
            g_TeamManagement.rosterView[team] = view;
        }
        updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CHANGE_ROSTER_VIEW);
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
    } else {
        sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
    }
}

static inline void closeZMenu(s32 team) {
    g_TeamManagement.zMenuOpen[team] = 0;
#if VERSION >= VERSION_JP // the demos close the Z menu without a sound
    sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
#endif
}

void teamManagement_takeInputs(s32 playerIndex) {
    s32 team UNSET(0); // not set outside a game when the CPU plays team 0
    s32 i;
    s8 slot;
    controllerInputStruct input;

    if (gameSetUpStep.preventCursorMovement[0] != 0 || gameSetUpStep.preventCursorMovement[1] != 0) {
        return;
    }

    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
            // in a 2P game the index is the team
            if (playerIndex > TEAMS_PER_GAME - 1) {
                return;
            }
            team = playerIndex;
        } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            if (playerIndex != 0) {
                return;
            }
            if (g_TeamManagement.onePlayerEditingTeam == 0) {
                team = 0;
            } else {
                team = 1;
            }
        }
    } else {
        team = playerIndex;
    }

    memset(&input, 0, sizeof(input));
    input.currentHeldInput = g_TeamManagement.teamThatPaused == -1
                                 ? Static_Stats_Tables.controllerInputs[playerIndex].currentHeldInput
                                 : g_TeamManagement.playerInputs[playerIndex].currentHeldInput;
    input.newInput = g_TeamManagement.teamThatPaused == -1 ? Static_Stats_Tables.controllerInputs[playerIndex].newInput
                                                          : g_TeamManagement.playerInputs[playerIndex].newInput;
    input.processedInput = g_TeamManagement.teamThatPaused == -1
                               ? Static_Stats_Tables.controllerInputs[playerIndex].processedInput
                               : g_TeamManagement.playerInputs[playerIndex].processedInput;
#if VERSION >= VERSION_US
    if (g_TeamManagement.teamConfirmed[team] != 0) {
        input.currentHeldInput &= PAD_BUTTON_B;
        input.newInput &= PAD_BUTTON_B;
        input.processedInput &= PAD_BUTTON_B;
    }
#endif

    if (input.newInput & PAD_TRIGGER_Z) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
        if (g_TeamManagement.teamManagement_cursorPos[team] != 0) {
            g_TeamManagement.zMenuOpen[team] = 1;
            g_TeamManagement.zMenuActive[team] = 1;
            g_TeamManagement.zMenuPage[team] = Z_MENU_PAGE_MAIN;
            sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
        }
        return;
    }

    if (input.processedInput & PAD_BUTTON_UP) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_TeamManagement.teamConfirmed[team] != 0) {
            return;
        }
        swapPosMenu_up_downPress(0, team);
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        return;
    }

    if (input.processedInput & PAD_BUTTON_DOWN) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_TeamManagement.teamConfirmed[team] != 0) {
            return;
        }
        swapPosMenu_up_downPress(1, team);
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
        return;
    }

    if (input.processedInput & PAD_BUTTON_LEFT) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            if (g_TeamManagement.zMenuPage[team] != Z_MENU_PAGE_STAR_MOVES) {
                return;
            }
            g_TeamManagement.zMenuPage[team] = Z_MENU_PAGE_MAIN;
            g_TeamManagement.zMenuPageLoaded[team] = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_TeamManagement.teamConfirmed[team] != 0) {
            return;
        }
        swapPosMenu_left_rightPress(0, team);
        return;
    }

    if (input.processedInput & PAD_BUTTON_RIGHT) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            if (g_TeamManagement.zMenuPage[team] != Z_MENU_PAGE_MAIN) {
                return;
            }
            g_TeamManagement.zMenuPage[team] = Z_MENU_PAGE_STAR_MOVES;
            g_TeamManagement.zMenuPageLoaded[team] = 0;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_TeamManagement.teamConfirmed[team] != 0) {
            return;
        }
        swapPosMenu_left_rightPress(1, team);
        return;
    }

    if (input.newInput & PAD_TRIGGER_R) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
        if (g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_BATTER_SWAP) {
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
            return;
        }
#if VERSION >= VERSION_JP // the demos play the page change even if the page is already open
        if (g_TeamManagement.rosterView[team] == ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
            return;
        }
#endif
        teamManagement_setRosterView(team, ROSTER_VIEW_DEFENSIVE_ALIGNMENT);
        return;
    }

#if VERSION >= VERSION_US
    if (input.newInput & PAD_TRIGGER_L) {
#else
    if ((g_TeamManagement.teamThatPaused == -1
             ? Static_Stats_Tables.controllerInputs[playerIndex].newInput
             : g_TeamManagement.playerInputs[playerIndex].newInput) & PAD_TRIGGER_L) {
#endif
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
        if (g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_BATTER_SWAP) {
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
            return;
        }
#if VERSION >= VERSION_JP // as above
        if (g_TeamManagement.rosterView[team] == ROSTER_VIEW_BATTING_ORDER) {
            return;
        }
#endif
        teamManagement_setRosterView(team, ROSTER_VIEW_BATTING_ORDER);
        return;
    }

    if (input.newInput & PAD_BUTTON_X) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
#if VERSION >= VERSION_JP // the demos also ask for the change when the cursor is on the confirm button
        if (g_TeamManagement.teamManagement_cursorPos[team] == 0) {
            return;
        }
#endif
        if (g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_BATTER_SWAP) {
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            return;
        }
        if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
            return;
        }
        if (g_TeamManagement.teamConfirmed[team] != 0) {
            return;
        }
        g_TeamManagement.stanceChangeRequested[team] = 1;
        return;
    }

    if (input.newInput & PAD_BUTTON_Y) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
#if VERSION >= VERSION_JP
        slot = g_TeamManagement.teamManagement_cursorPos[team];
        if (slot != 0 && g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
#else // the demos only refuse this during a Challenge game, and only on two of the menus
        slot = g_TeamManagement.teamManagement_cursorPos[team];
        if (slot != 0) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_d_GameSettings.activeRel == ACTIVE_REL_GAME &&
                (g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_BATTER_SWAP ||
                 g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_FIELDER_SWAP)) {
                return;
            }
#endif
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                if (g_TeamManagement.starMenuOpen == 0) {
                    g_TeamManagement.starMenuCharID =
                        inMemRoster[0][g_TeamManagement.teamManagement_cursorPos[0] - 1].stats.CharID;
                    g_TeamManagement.starMenuOpen = 1;
                    g_TeamManagement.starMenuActive = 1;
                    g_TeamManagement.starMenuPrevCursorPos = 0;
                    g_TeamManagement.starMenuCursorPos = 0;
                    g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_OPEN;
                    g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_STAR_MENU_UNUSED;
#if VERSION >= VERSION_JP // the demos open it without a sound
                    sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
#endif
                }
#if VERSION >= VERSION_JP
            } else if (superstarUnlocked[inMemRoster[team][slot - 1].stats.CharID] != 0 &&
                       g_TeamManagement.inProgress_superStarAPlayer[team] == 0) {
#else // the demos do not check here that the character has a superstar version
            } else if (g_TeamManagement.inProgress_superStarAPlayer[team] == 0) {
#endif
                g_TeamManagement.inProgress_superStarAPlayer[team] = 1;
                sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(8), SOUND_PAN_CENTER, 0);
            }
        }
        return;
    }

    if (input.newInput & PAD_BUTTON_A) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
        if (g_TeamManagement.teamConfirmed[team] != 0) {
            return;
        }
        if (gameSetUpStep.preventCursorMovement[0] != 0 || gameSetUpStep.preventCursorMovement[1] != 0) {
            return;
        }
        if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
            if (g_TeamManagement.teamManagement_cursorPos[team] != 0 && g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_BATTER_SWAP) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                return;
            }
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0 &&
            superstarUnlocked[UNLOCK_CHALLENGE_DIFFICULTY_CLEARED] == 0) {
            g_TeamManagement.scoutFlagHelpOpen = 0;
            g_TeamManagement.scoutFlagHelpCloseRequested = 1;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_SHOW_SCOUT_FLAG_PANEL);
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            return;
        }

        if (g_TeamManagement.teamManagement_cursorPos[team] == 0) {
            if (g_TeamManagement.teamConfirmed[0] != 0 && g_TeamManagement.teamConfirmed[1] != 0) {
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1;
            }
            if (g_TeamManagement.teamManagement_cursorPos[team] != 0) {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
                return;
            }
            if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_EXIT);
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1;
            } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_EXIT);
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1;
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g_TeamManagement.teamConfirmed[0] == 0) {
                if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                    g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2;
                    updateCharacterSelectProcessCode(team, 0x33);
                } else {
                    g_TeamManagement.editingCpuTeam = 1;
                    g_TeamManagement.charSelectedToBeSwapped[team] = 0;
                    g_TeamManagement.onePlayerEditingTeam = 1;
                    g_TeamManagement.teamConfirmed[0] = 1;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_1P_TO_CPU_TEAM);
                }
                g_TeamManagement.teamConfirmed[0] = 1;
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g_TeamManagement.teamConfirmed[1] == 0) {
                g_TeamManagement.teamConfirmed[1] = 1;
                if (g_TeamManagement.teamConfirmed[0] != 0 && g_TeamManagement.teamConfirmed[1] != 0) {
                    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_EXIT);
                    updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_TM_EXIT);
                    g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1;
                }
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
                g_TeamManagement.teamConfirmed[team] = 1;
                if (g_TeamManagement.teamConfirmed[0] != 0 && g_TeamManagement.teamConfirmed[1] != 0) {
#if VERSION >= VERSION_JP
                    if (g_TeamManagement.waitingForOtherTeam[team ^ 1] != 0) {
                        g_TeamManagement.teamConfirmed[team] = 0;
                        return;
                    }
                    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_EXIT);
                    updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_TM_EXIT);
#else // the demos start the match at once and only let the last team play its exit animation
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_EXIT);
#endif
                    g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1;
                } else {
                    g_TeamManagement.waitingForOtherTeam[team] = 1;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_WAIT_FOR_OTHER_TEAM);
                }
            }
        } else if (g_TeamManagement.charSelectedToBeSwapped[team] == 0) {
            g_TeamManagement.teamManagement_prevCursorPos[team] = g_TeamManagement.teamManagement_cursorPos[team];
            g_TeamManagement.charSelectedToBeSwappedSlot[team] =
                teamManagement_pickOrSwapCharacter(g_TeamManagement.charSelectedToBeSwapped[team], team);
            g_TeamManagement.charSelectedToBeSwapped[team] = 1;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            unused_swapStarted = 1;
        } else {
            g_TeamManagement.teamManagement_prevCursorPos[team] = g_TeamManagement.teamManagement_cursorPos[team];
            g_TeamManagement.charSelectedToBeSwappedSlot[team] =
                teamManagement_pickOrSwapCharacter(g_TeamManagement.charSelectedToBeSwapped[team], team);
            g_TeamManagement.charSelectedToBeSwapped[team] = 0;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            g_TeamManagement.swapCompleted[team] = 1;
        }
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        return;
    }

    if (input.newInput & PAD_BUTTON_B) {
        if (g_TeamManagement.zMenuOpen[team] != 0) {
            closeZMenu(team);
            return;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_TeamManagement.scoutFlagHelpOpen != 0) {
            g_TeamManagement.scoutFlagHelpOpen = 0;
            g_TeamManagement.scoutFlagHelpCloseRequested = 1;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_SHOW_SCOUT_FLAG_PANEL);
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
            return;
        }
        if (g_TeamManagement.charSelectedToBeSwapped[team] != 0) {
            g_TeamManagement.teamConfirmed[team] = 0;
            g_TeamManagement.charSelectedToBeSwapped[team] = 0;
            if (g_TeamManagement.teamManagement_cursorPos[team] != g_TeamManagement.teamManagement_prevCursorPos[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CANCEL_SWAP);
            } else {
                g_TeamManagement.charSelectedToBeSwappedSlot[team] = (u8)CHAR_ID_NONE;
            }
        } else if (g_TeamManagement.teamManagement_cursorPos[team] == 0) {
            if (g_TeamManagement.charSelectedToBeSwapped[team] != 0) {
                g_TeamManagement.charSelectedToBeSwapped[team] = 0;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            } else if (g_TeamManagement.teamManagement_cursorPos[team] != 0) {
                g_TeamManagement.prevOnFieldingAlignmentScreen2[team] = g_TeamManagement.onFieldingAlignmentScreen2[team];
                g_TeamManagement.teamManagement_cursorPos[team] = 0;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CHANGE_ROSTER_VIEW);
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g_TeamManagement.onePlayerEditingTeam != 0) {
                g_TeamManagement.teamConfirmed[0] = 0;
                g_TeamManagement.onFieldingAlignmentScreen2[g_TeamManagement.onePlayerEditingTeam] = 0;
                g_TeamManagement.teamManagement_cursorPos[g_TeamManagement.onePlayerEditingTeam] = 0;
                g_TeamManagement.onePlayerEditingTeam = 0;
                g_TeamManagement.editingCpuTeam = 0;
                g_TeamManagement.onFieldingAlignmentScreen2[g_TeamManagement.onePlayerEditingTeam] = 0;
                g_TeamManagement.teamManagement_cursorPos[g_TeamManagement.onePlayerEditingTeam] = 0;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_1P_TO_OWN_TEAM);
            } else if (g_TeamManagement.teamConfirmed[team] != 0) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CANCEL_CONFIRM);
                g_TeamManagement.teamConfirmed[team] = 0;
                g_TeamManagement.waitingForOtherTeam[team] = 0;
            } else {
                for (i = 0; i < TEAMS_PER_GAME; i++) {
                    g_TeamManagement.onFieldingAlignmentScreen2[i] = 0;
                    g_TeamManagement.teamManagement_cursorPos[i] = 0;
                }
                g_TeamManagement.onePlayerEditingTeam = 0;
                if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                    updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_RETURN_TO_CSS);
                    updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_TM_RETURN_TO_CSS);
                    g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_1;
                } else {
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_EXIT);
                    g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1;
                }
            }
        } else {
            if (g_TeamManagement.teamManagement_cursorPos[team] != 0) {
                g_TeamManagement.teamManagement_prevCursorPos[team] = g_TeamManagement.teamManagement_cursorPos[team];
                g_TeamManagement.teamManagement_cursorPos[team] = 0;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
            } else if (g_TeamManagement.editingCpuTeam != 0) {
                g_TeamManagement.editingCpuTeam = 0;
                g_TeamManagement.teamManagement_cursorPos[team] = 0;
                g_TeamManagement.teamConfirmed[team] = 0;
            } else if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2;
                updateCharacterSelectProcessCode(0, 0x33);
            } else {
                g_TeamManagement.teamConfirmed[team] = 0;
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_1;
                updateCharacterSelectProcessCode(team, 0x33);
            }
        }
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, 0);
        return;
    }
}


// BUG: the demos copy only 4 of the 9 bytes.
#define HIGH_CHEM_COPY_SIZE DEMO_VALUE(4, PLAYERS_PER_TEAM)

// First press (charSelected 0): copies the character under the cursor. Second press: swaps it
// with the one under the cursor. Returns the roster slot of the first one.
u8 teamManagement_pickOrSwapCharacter(u8 charSelected, u8 team) {
    s32 i;
    u8 old;

    if (charSelected == 0) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (i == g_TeamManagement.teamManagement_cursorPos[team] - 1) {
                swapRosterSlot[team] = i;
                copyCharacterStats(&swapCharacterStats[team], &inMemRoster[team][swapRosterSlot[team]]);
                swapLineUpInfo[team].fieldingPosition = lineUpInfoStruct[team][swapRosterSlot[team]].fieldingPosition;
                memcpy(swapHighChemTeammates[team], Static_Stats_Tables.highChemTeammates[team][swapRosterSlot[team]], PLAYERS_PER_TEAM);
                memcpy(swapCharIsStarred[team], Static_Stats_Tables.charIsStarred[team], PLAYERS_PER_TEAM);
            }
        }
    } else {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (i == g_TeamManagement.teamManagement_cursorPos[team] - 1) {
                if (g_TeamManagement.rosterView[team] == ROSTER_VIEW_BATTING_ORDER) {
                    copyCharacterStats(&inMemRoster[team][swapRosterSlot[team]], &inMemRoster[team][i]);
                    lineUpInfoStruct[team][swapRosterSlot[team]].fieldingPosition = lineUpInfoStruct[team][i].fieldingPosition;
                    memcpy(Static_Stats_Tables.highChemTeammates[team][swapRosterSlot[team]],
                           Static_Stats_Tables.highChemTeammates[team][i], HIGH_CHEM_COPY_SIZE);
                    copyCharacterStats(&inMemRoster[team][i], &swapCharacterStats[team]);
                    lineUpInfoStruct[team][i].fieldingPosition = swapLineUpInfo[team].fieldingPosition;
                    old = swapHighChemTeammates[team][i];
                    swapHighChemTeammates[team][i] = swapHighChemTeammates[team][swapRosterSlot[team]];
                    swapHighChemTeammates[team][swapRosterSlot[team]] = old;
                    memcpy(Static_Stats_Tables.highChemTeammates[team][i], swapHighChemTeammates[team], HIGH_CHEM_COPY_SIZE);
                    old = swapCharIsStarred[team][i];
                    swapCharIsStarred[team][i] = swapCharIsStarred[team][swapRosterSlot[team]];
                    swapCharIsStarred[team][swapRosterSlot[team]] = old;
                    memcpy(Static_Stats_Tables.charIsStarred[team], swapCharIsStarred[team], PLAYERS_PER_TEAM);
                    g_TeamManagement.swapSlots[team][0] = swapRosterSlot[team];
                    g_TeamManagement.swapSlots[team][1] = i;
                } else {
                    g_TeamManagement.swapSlots[team][0] = swapRosterSlot[team];
                    lineUpInfoStruct[team][swapRosterSlot[team]].fieldingPosition = lineUpInfoStruct[team][i].fieldingPosition;
                    g_TeamManagement.swapSlots[team][1] = i;
                    lineUpInfoStruct[team][i].fieldingPosition = swapLineUpInfo[team].fieldingPosition;
                }
            }
        }
    }
    return swapRosterSlot[team];
}

void initTeamManagementScreen(void) {
    s32 i;
    E(u8, TEAM_MENU_TYPE) menuType;

    Static_Stats_Tables.unk4720[0] = 0;
    Static_Stats_Tables.unk4720[1] = 0;
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        g_TeamManagement.rosterView[i] =
            g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? ROSTER_VIEW_DEFENSIVE_ALIGNMENT : ROSTER_VIEW_BATTING_ORDER;
    }

    g_TeamManagement.charSelectedToBeSwappedSlot[0] = g_TeamManagement.charSelectedToBeSwappedSlot[1] = (u8)CHAR_ID_NONE;
    g_TeamManagement.charSelectedToBeSwapped[0] = g_TeamManagement.charSelectedToBeSwapped[1] = 0;
    g_TeamManagement.unkCF41 = g_TeamManagement.editingCpuTeam = 0;
    g_TeamManagement.onePlayerEditingTeam = 0;
    g_TeamManagement.teamManagement_cursorPos[0] = g_TeamManagement.teamManagement_cursorPos[1] =
        g_TeamManagement.teamManagement_prevCursorPos[0] = g_TeamManagement.teamManagement_prevCursorPos[1] = 0;
    g_TeamManagement.onFieldingAlignmentScreen2[0] = g_TeamManagement.onFieldingAlignmentScreen2[1] =
        g_TeamManagement.prevOnFieldingAlignmentScreen2[0] = g_TeamManagement.prevOnFieldingAlignmentScreen2[1] = 0;
    g_TeamManagement.rosterView[0] = g_TeamManagement.rosterView[1] =
        g_TeamManagement.prevRosterView[0] = g_TeamManagement.prevRosterView[1] = ROSTER_VIEW_BATTING_ORDER;
    g_TeamManagement.teamConfirmed[0] = g_TeamManagement.teamConfirmed[1] = 0;
    g_TeamManagement.swapCompleted[0] = g_TeamManagement.swapCompleted[1] = 0;
    g_TeamManagement.stanceChangeRequested[0] = g_TeamManagement.stanceChangeRequested[1] = 0;

    Static_Stats_Tables._4705[0] = 1;
    gameSetUpStep.portCaptainSlot[0] = 0;
    gameSetUpStep.portCaptainSlot[1] = 1;

    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE && menuControlVariables->previousScreen == MENU_SCREEN_CHARACTER_SELECT) {
            assignBattingOrder(0);
            assignBattingOrder(1);
        } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_Challenge.resumeSavedTeams == 0) {
            fillChallengeOpponentRoster();
            assignFieldingPositions(1);
#if VERSION < VERSION_JP // the demos also set the player's batting order again after resuming
            if (g_TeamManagement.challengeLoadingNormalMatchInd != 0) {
                assignBattingOrder(0);
            }
#endif
            assignBattingOrder(1);
        }

        g_TeamManagement.teamMenuType[1] = TEAM_MENU_TYPE_FIELDER_SWAP;
        g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] = TEAM_MENU_TYPE_FIELDER_SWAP;
        g_MatchInfo.menuBackgroundChangeRequested = 1;
        g_MatchInfo.prevMenuBackground = g_MatchInfo.menuBackground;
        g_MatchInfo.menuBackground = 1;
    } else if (g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] == TEAM_MENU_TYPE_FIELDER_SWAP) {
        g_TeamManagement.rosterView[0] = g_TeamManagement.rosterView[1] = ROSTER_VIEW_DEFENSIVE_ALIGNMENT;
    } else {
        g_TeamManagement.rosterView[0] = g_TeamManagement.rosterView[1] = ROSTER_VIEW_BATTING_ORDER;
    }
    SetMenuNumber();

    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME && menuControlVariables->previousScreen != MENU_SCREEN_CHARACTER_SELECT &&
        g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        g_TeamManagement.onePlayerEditingTeam = 1;
        g_TeamManagement.teamConfirmed[0] = 1;
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_START_RETURN_ENTRY);
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_TM_START_RETURN_ENTRY);
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_LOAD;
        return;
    }

    menuType = g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused];

    if (menuType != TEAM_MENU_TYPE_SCOUT_FLAGS && menuType != TEAM_MENU_TYPE_STAR_MISSIONS) {
        updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_LOAD);
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_TM_LOAD);
        } else if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
            updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_TM_LOAD);
        }
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_LOAD;
    } else if (menuType == TEAM_MENU_TYPE_SCOUT_FLAGS) {
        g_TeamManagement.scoutFlagMenuState = SCOUT_FLAG_MENU_STATE_OPEN;
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_SCOUT_FLAGS_MENU;
    } else {
        g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_LOAD;
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_CHALLENGE_STARS_MENU;
    }
}

#include "main/frontend/character_select.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "main/system/scene_task_list.h"
#include "main/sound/menu_music.h"

extern void teamManagement_takeInputs(s32 player);

// startMatchConfirmStep
enum {
    START_MATCH_CONFIRM_OPEN_BOX = 0,
    START_MATCH_CONFIRM_WAIT_INPUT = 1,
};

void updateTeamManagementProcess(void) {
    s32 i;

    switch (g_TeamManagement.teamManagementProcessID) {
    case TEAM_MANAGEMENT_PROCESS_INITIALIZE:
        initTeamManagementScreen();
        break;

    case TEAM_MANAGEMENT_PROCESS_LOAD:
        g_TeamManagement.teamManagement_cursorPos[1] = 0;
        g_TeamManagement.teamManagement_cursorPos[0] = 0;
        g_TeamManagement.onFieldingAlignmentScreen2[1] = 0;
        g_TeamManagement.onFieldingAlignmentScreen2[0] = 0;
        g_TeamManagement.teamManagementProcessID++;
        break;

    case TEAM_MANAGEMENT_PROCESS_ON_SCREEN:
        i = 0;
        do {
            teamManagement_takeInputs(i);
            i++;
        } while (i < TEAMS_PER_GAME);
        break;

    case TEAM_MANAGEMENT_PROCESS_STAR_MENU_UNUSED:
        starMenuCursor();
        break;

    case TEAM_MANAGEMENT_PROCESS_SCOUT_FLAGS_MENU: {
        controllerInputStruct input;

        memset(&input, 0, sizeof(input));
        if (gameSetUpStep.currentCharacterSelectProcess[0] != 0) {
            break;
        }
        input.currentHeldInput = g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].currentHeldInput;
        input.newInput = g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].newInput;
        input.processedInput = g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].processedInput;
        if (input.newInput & PAD_BUTTON_B) {
            g_TeamManagement.scoutFlagMenuState = SCOUT_FLAG_MENU_STATE_CLOSE;
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2;
        }
        break;
    }

    case TEAM_MANAGEMENT_PROCESS_CHALLENGE_STARS_MENU:
        challengeStarMenu();
        break;

    case TEAM_MANAGEMENT_PROCESS_CONFIRM_START_MATCH:
        switch (startMatchConfirmStep) {
        case START_MATCH_CONFIRM_OPEN_BOX:
            insertSceneTask(messageBox_init, 0x3000);
            startMatchConfirmStep++;
            break;

        case START_MATCH_CONFIRM_WAIT_INPUT:
            switch (messageBox_handleInput(Static_Stats_Tables.controllerInputs[Static_Stats_Tables.playerNumberByPort[mbSubfuncWork.startMatchConfirmPort]].newInput)) {
            case MESSAGE_BOX_INPUT_NONE:
                break;

            case MESSAGE_BOX_INPUT_PICK_FIRST:
                messageBox_close();
                break;

            case MESSAGE_BOX_INPUT_CLOSED_FIRST:
                assignBattingOrder(0);
                assignBattingOrder(1);
                selectRandomStadium();
                menuNumber.removeNow = 1;
                changeScene(SCENE_TRANSITION_TO_MATCH, 6);
                mbSubfuncWork.startMatchConfirmPort = 0;
                startMatchConfirmStep = START_MATCH_CONFIRM_OPEN_BOX;
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2;
                break;

            case MESSAGE_BOX_INPUT_PICK_SECOND:
                messageBox_close();
                break;

            case MESSAGE_BOX_INPUT_CLOSED_SECOND:
                mbSubfuncWork.startMatchConfirmPort = 0;
                startMatchConfirmStep = START_MATCH_CONFIRM_OPEN_BOX;
                g_TeamManagement.loadMatchRelInd = 0;
                g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_ON_SCREEN;
                break;
            }
            break;
        }
        break;

    case TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2: {
        if (g_TeamManagement.loadMatchRelInd != 0) {
            Static_Stats_Tables._48AD = 1;
            gameSetUpStep.screen = SET_UP_SCREEN_NONE;
            memset(&gameSetUpStep.stepFlags[0][0], 0, 6);
            g_TeamManagement.waitingForOtherTeam[1] = 0;
            g_TeamManagement.waitingForOtherTeam[0] = 0;
            g_TeamManagement.teamConfirmed[1] = 0;
            g_TeamManagement.teamConfirmed[0] = 0;
            stopMenuMusic();
            popAllButCommonSoundGroup();
            unregisterUIContainer(0xF);
            unregisterUIContainer(0x12);
            unregisterUIContainer(0x9);
            unregisterUIContainer(0x6);
            Static_Stats_Tables.removeMenuBackground = 1;
            Static_Stats_Tables.removeTeamPanels = 1;
            g_TeamManagement.loadMatchRelInd = 0;
            menuControlVariables->previousScreen = menuControlVariables->currentScreen;
            menuControlVariables->previousState = menuControlVariables->currentState;
            menuControlVariables->currentScreen = MENU_SCREEN_EXIT;
            menuControlVariables->currentState = 0;
        } else {
            if (menuNumber.closing != 0) {
                break;
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                if (g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] != TEAM_MENU_TYPE_SCOUT_FLAGS &&
                    g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] != TEAM_MENU_TYPE_STAR_MISSIONS) {
                    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                        g_Challenge.savedLineup[i].charID = inMemRoster[0][i].stats.CharID;
                        g_Challenge.savedLineup[i].battingOrder = lineUpInfoStruct[0][i].battingOrder;
                        g_Challenge.savedLineup[i].signedFieldingPosition = lineUpInfoStruct[0][i].fieldingPosition;
#if VERSION >= VERSION_JP // the demos do not save changed batting and throwing hands
                        g_Challenge.savedLineup[i].handedness =
                            inMemRoster[0][i].stats.BattingStance + (inMemRoster[0][i].stats.FieldingArm << 1);
#endif
                    }
                    g_TeamManagement.challengeLoadingNormalMatchInd = 0;
                }
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && g_d_GameSettings.activeRel == ACTIVE_REL_GAME &&
                g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] == TEAM_MENU_TYPE_SCOUT_FLAGS &&
                g_TeamManagement.scoutFlagMenuState != 0) {
                break;
            }

            g_TeamManagement.editingCpuTeam = 0;
            g_TeamManagement.charSelectedToBeSwapped[1] = 0;
            g_TeamManagement.charSelectedToBeSwapped[0] = 0;
            g_TeamManagement.waitingForOtherTeam[1] = 0;
            g_TeamManagement.waitingForOtherTeam[0] = 0;
            g_TeamManagement.teamConfirmed[1] = 0;
            g_TeamManagement.teamConfirmed[0] = 0;
            setCaptainLocInRoster();

            if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                menuControlVariables->previousScreen = menuControlVariables->currentScreen;
                menuControlVariables->previousState = menuControlVariables->currentState;
                menuControlVariables->currentScreen = MENU_SCREEN_GAME_SETTINGS;
                menuControlVariables->currentState = 0;
            } else if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                if (g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] != TEAM_MENU_TYPE_SCOUT_FLAGS && g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] != TEAM_MENU_TYPE_STAR_MISSIONS) {
                    if (gameSetUpStep.preventCursorMovement[0] != 0) {
                        break;
                    }
                    if (gameSetUpStep.preventCursorMovement[1] != 0) {
                        break;
                    }
                }
                g_TeamManagement.onMainPauseMenu = 1;
                g_TeamManagement.editingCpuTeam = 0;
#if VERSION < VERSION_JP // the demos close the menu header here
                menuNumber.closeRequest = 1;
#endif
            } else {
                menuControlVariables->previousScreen = menuControlVariables->currentScreen;
                menuControlVariables->previousState = menuControlVariables->currentState;
                menuControlVariables->currentScreen = MENU_SCREEN_STADIUM_SELECT;
                menuControlVariables->currentState = 0;
            }
        }

        if (g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] != TEAM_MENU_TYPE_SCOUT_FLAGS &&
            g_TeamManagement.teamMenuType[g_TeamManagement.playerWhoPaused] != TEAM_MENU_TYPE_STAR_MISSIONS) {
            g_TeamManagement.removeSceneRequested = 1;
        }
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_INITIALIZE;
        removeCurrentDrawingItem();
        break;
    }

    case TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_1:
        if (gameSetUpStep.preventCursorMovement[0] != 0) {
            break;
        }
        if (gameSetUpStep.preventCursorMovement[1] != 0) {
            break;
        }
        memset(Static_Stats_Tables.charIsStarred, 0, TEAMS_PER_GAME * PLAYERS_PER_TEAM);
        g_TeamManagement.teamConfirmed[1] = 0;
        g_TeamManagement.teamConfirmed[0] = 0;
        g_TeamManagement.removeSceneRequested = 1;
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_2;
        break;

    case TEAM_MANAGEMENT_PROCESS_RETURN_TO_CSS_2:
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_INITIALIZE;
        g_TeamManagement.zMenuOpen[1] = 0;
        g_TeamManagement.zMenuOpen[0] = 0;
        g_TeamManagement.waitingForOtherTeam[1] = 0;
        g_TeamManagement.waitingForOtherTeam[0] = 0;
        g_TeamManagement.teamConfirmed[1] = 0;
        g_TeamManagement.teamConfirmed[0] = 0;
        g_MatchInfo.menuBackgroundChangeRequested = 1;
        g_MatchInfo.prevMenuBackground = g_MatchInfo.menuBackground;
        g_MatchInfo.menuBackground = 0;
        menuControlVariables->previousScreen = menuControlVariables->currentScreen;
        menuControlVariables->previousState = menuControlVariables->currentState;
        menuControlVariables->currentScreen = MENU_SCREEN_CHARACTER_SELECT;
        menuControlVariables->currentState = 0;
        removeCurrentDrawingItem();
        break;

    case TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_1:
        if (gameSetUpStep.preventCursorMovement[0] == 0 && gameSetUpStep.preventCursorMovement[1] == 0) {
            g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2;
        }
        break;

    default:
        break;
    }
}

