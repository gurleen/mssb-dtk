#include "main/team_management/orderchange.h"
#include "main/challenge/unlocks.h"
#include "main/team_management/roster_copy.h"
#include "Dolphin/os.h"
#include "main/system/input_types.h"
#include "main/system/rel_loader.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "musyx/musyx.h"
#include "main/text/text.h"
#include "menus/system/yd_step.h"
#include "main/frontend/process_code_update.h"
#include "game/challenge/star_mission_data.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_management.h"
#include "static/menu_control.h"

u8 swapHighChemTeammates[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
u8 swapCharIsStarred[TEAMS_PER_GAME][PLAYERS_PER_TEAM];

// Returns the roster slot plus 1, which is how teamManagement_cursorPos counts.
s8 teamManagement_getCursorPosForPosition(u8 team, int position) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (position == lineUpInfoStruct[team][i].fieldingPosition) {
            return i + 1;
        }
    }
    OSPanic("orderchange.c", US_JP_DEMO(0xD69, 0xD62, 0xD0D), "//OZ 戻り値がありません\b");
    return 0;
}

void transferStatsToInMemRoster(u8 team) {
    int slot;
    s16 charID;
    u8 row;
    u8 col;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return;
    }

    slot = g_TeamManagement.teamManagement_cursorPos[team] - 1;
    if (superstarUnlocked[inMemRoster[team][slot].stats.CharID] == 0) {
        return;
    }

    Static_Stats_Tables.unk4720[team]++;
    if (Static_Stats_Tables.unk4720[team] == 2) {
        Static_Stats_Tables.unk4720[team] = 0;
    }

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        Static_Stats_Tables.charIsStarred[team][slot] ^= 1;
#if VERSION >= VERSION_JP // the demos do not keep the copy up to date here
        memcpy(swapCharIsStarred[team], Static_Stats_Tables.charIsStarred[team], sizeof(Static_Stats_Tables.charIsStarred[team]));
#endif
    } else {
        Static_Stats_Tables.charIsStarred[0][slot] = TRUE;
    }

    if (Static_Stats_Tables.charIsStarred[team][slot]) {
#if VERSION >= VERSION_JP
        inMemRoster[team][slot].stats.SlapContactSize += superstarStatBonus.SlapContactSize;
        inMemRoster[team][slot].stats.ChargeContactSize += superstarStatBonus.ChargeContactSize;
        inMemRoster[team][slot].stats.SlapHitPower += superstarStatBonus.SlapHitPower;
        inMemRoster[team][slot].stats.ChargeHitPower += superstarStatBonus.ChargeHitPower;
        inMemRoster[team][slot].stats.Speed += superstarStatBonus.Speed;
        inMemRoster[team][slot].stats.ThrowingArm += superstarStatBonus.ThrowingArm;
        inMemRoster[team][slot].stats.BuntingContactSize += superstarStatBonus.BuntingContactSize;
        inMemRoster[team][slot].stats.CurveBallSpeed += superstarStatBonus.CurveBallSpeed;
        inMemRoster[team][slot].stats.FastBallSpeed += superstarStatBonus.FastBallSpeed;
        inMemRoster[team][slot].stats.cursedBall += superstarStatBonus.cursedBall;
        inMemRoster[team][slot].stats.Curve += superstarStatBonus.Curve;
        inMemRoster[team][slot].stats.curveControl += superstarStatBonus.curveControl;
#else // the demos add 10 to both ball speeds and raise the other stats by a fifth
        inMemRoster[team][slot].stats.SlapContactSize = inMemRoster[team][slot].stats.SlapContactSize * 120 / 100;
        inMemRoster[team][slot].stats.ChargeContactSize = inMemRoster[team][slot].stats.ChargeContactSize * 120 / 100;
        inMemRoster[team][slot].stats.SlapHitPower = inMemRoster[team][slot].stats.SlapHitPower * 120 / 100;
        inMemRoster[team][slot].stats.ChargeHitPower = inMemRoster[team][slot].stats.ChargeHitPower * 120 / 100;
        inMemRoster[team][slot].stats.Speed = inMemRoster[team][slot].stats.Speed * 120 / 100;
        inMemRoster[team][slot].stats.ThrowingArm = inMemRoster[team][slot].stats.ThrowingArm * 120 / 100;
        inMemRoster[team][slot].stats.BuntingContactSize = inMemRoster[team][slot].stats.BuntingContactSize * 120 / 100;
        inMemRoster[team][slot].stats.CurveBallSpeed += 10;
        inMemRoster[team][slot].stats.FastBallSpeed += 10;
        inMemRoster[team][slot].stats.Curve = inMemRoster[team][slot].stats.Curve * 120 / 100;
        inMemRoster[team][slot].stats.curveControl = inMemRoster[team][slot].stats.curveControl * 120 / 100;
#endif

        inMemRoster[team][slot].stats.BattingStatBar += 2;
        if (inMemRoster[team][slot].stats.BattingStatBar > STAT_BAR_MAX) {
            inMemRoster[team][slot].stats.BattingStatBar = STAT_BAR_MAX;
        }
        inMemRoster[team][slot].stats.PitchingStatBar += 2;
        if (inMemRoster[team][slot].stats.PitchingStatBar > STAT_BAR_MAX) {
            inMemRoster[team][slot].stats.PitchingStatBar = STAT_BAR_MAX;
        }
        inMemRoster[team][slot].stats.RunningStatBar += 2;
        if (inMemRoster[team][slot].stats.RunningStatBar > STAT_BAR_MAX) {
            inMemRoster[team][slot].stats.RunningStatBar = STAT_BAR_MAX;
        }
        inMemRoster[team][slot].stats.FieldingStatBar += 2;
        if (inMemRoster[team][slot].stats.FieldingStatBar > STAT_BAR_MAX) {
            inMemRoster[team][slot].stats.FieldingStatBar = STAT_BAR_MAX;
        }
    } else {
        charID = inMemRoster[team][slot].stats.CharID;
        row = charID / CHAR_STATS_PER_ROW;
        col = charID % CHAR_STATS_PER_ROW;
        copyCharacterStats(&inMemRoster[team][slot], &Static_Stats_Tables.characterStats[row][col]);
    }
}

#define NEXT_MENU_RANDOM_SEED() (menuRandomSeed = menuRandomSeed * 0x5D588B65 + 1)

/* Random integer in the inclusive range between a and b, in either order. */
int randRangeInclusive(int a, int b) {
    int min;

    if (a == b) {
        return a;
    }
    if (a <= b) {
        min = a;
    } else {
        min = b;
        b = a;
    }
    a = NEXT_MENU_RANDOM_SEED() >> 16;
    a %= b - min + 1;
    a += min;
    return a;
}

#if VERSION < VERSION_JP // only the demos use it, to pick the stadium
u32 nextRandSeed(void) {
    return NEXT_MENU_RANDOM_SEED();
}
#endif

void playMenuInputSound(u16 input) {
    switch (input) {
    case INPUT_BUTTON_A:
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        break;
    case INPUT_BUTTON_B:
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        break;
    case INPUT_BUTTON_LEFT:
    case INPUT_BUTTON_RIGHT:
    case INPUT_BUTTON_DOWN:
    case INPUT_BUTTON_UP:
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        break;
    case INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT:
    case INPUT_TRIGGER_R:
    case INPUT_TRIGGER_L:
    case INPUT_BUTTON_X:
    case INPUT_BUTTON_Y:
        break;
    }
}

void changeMenuScreen(u16 screen) {
    menuControlVariables->previousScreen = menuControlVariables->currentScreen;
    menuControlVariables->previousState = menuControlVariables->currentState;
    menuControlVariables->currentScreen = screen;
    menuControlVariables->currentState = 0;
}

BOOL checkUIRecordReachedFrame(MenuScene* scene, int handle, int frame) {
    UIRecord* record = UI_RECORD(scene, handle);

    if ((s32)UI_FRAME_NUMBER(record->frame) >= frame) {
        record->playMode = UI_PLAY_STOP;
        return TRUE;
    }
    return FALSE;
}

BOOL stopUIRecordAtFrame(MenuScene* scene, int handle, int frame) {
    UIRecord* record = UI_RECORD(scene, handle);

    if ((s32)UI_FRAME_NUMBER(record->frame) == frame) {
        record->playMode = UI_PLAY_STOP;
        return TRUE;
    }
    return FALSE;
}

void challengeStarMenu(void) {
    controllerInputStruct input;
    u8 isVariant = FALSE;

    memset(&input, 0, sizeof(input));
    if (g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber != CHECK_STARS_SCENE_NONE) {
        return;
    }

    input.currentHeldInput = g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].currentHeldInput;
    input.newInput = g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].newInput;
    input.processedInput = g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].processedInput;
    if (g_Challenge.characters[g_TeamManagement.playerIndexNoVariants].variantClassification ==
        CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT) {
        isVariant = TRUE;
    }

    if (input.processedInput & INPUT_BUTTON_UP) {
        if (g_TeamManagement.checkStarsMenuCharViewOpen) {
            if (!isVariant) {
                g_TeamManagement.checkStarsMenuPrevStarIndex = g_TeamManagement.checkStarsMenuStarIndex;
                g_TeamManagement.checkStarsMenuStarIndex -= (s32)(g_TeamManagement.numberOfChallengeStarsForPlayer / 2U);
                if (g_TeamManagement.checkStarsMenuStarIndex < 0) {
                    g_TeamManagement.checkStarsMenuStarIndex += g_TeamManagement.numberOfChallengeStarsForPlayer;
                }
                if (g_TeamManagement.checkStarsMenuPrevStarIndex != g_TeamManagement.checkStarsMenuStarIndex) {
                    g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_MOVE_IN_STAR_LIST;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            }
        } else {
            g_TeamManagement.checkStarsMenuPrevCharIndex = g_TeamManagement.checkStarsMenuCharIndex;
            g_TeamManagement.checkStarsMenuCharIndex--;
            if (g_TeamManagement.checkStarsMenuCharIndex < 0) {
                g_TeamManagement.checkStarsMenuCharIndex = PLAYERS_PER_TEAM - 1;
            }
            if (g_TeamManagement.checkStarsMenuPrevCharIndex != g_TeamManagement.checkStarsMenuCharIndex) {
                g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_MOVE_IN_CHAR_LIST;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (input.processedInput & INPUT_BUTTON_DOWN) {
        if (g_TeamManagement.checkStarsMenuCharViewOpen) {
            if (!isVariant) {
                g_TeamManagement.checkStarsMenuPrevStarIndex = g_TeamManagement.checkStarsMenuStarIndex;
                g_TeamManagement.checkStarsMenuStarIndex += (s32)(g_TeamManagement.numberOfChallengeStarsForPlayer / 2U);
                if (g_TeamManagement.checkStarsMenuStarIndex >= g_TeamManagement.numberOfChallengeStarsForPlayer) {
                    g_TeamManagement.checkStarsMenuStarIndex =
                        g_TeamManagement.checkStarsMenuStarIndex - g_TeamManagement.numberOfChallengeStarsForPlayer;
                }
                if (g_TeamManagement.checkStarsMenuPrevStarIndex != g_TeamManagement.checkStarsMenuStarIndex) {
                    g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_MOVE_IN_STAR_LIST;
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
                }
            }
        } else {
            g_TeamManagement.checkStarsMenuPrevCharIndex = g_TeamManagement.checkStarsMenuCharIndex;
            g_TeamManagement.checkStarsMenuCharIndex++;
            if (g_TeamManagement.checkStarsMenuCharIndex == PLAYERS_PER_TEAM) {
                g_TeamManagement.checkStarsMenuCharIndex = 0;
            }
            if (g_TeamManagement.checkStarsMenuPrevCharIndex != g_TeamManagement.checkStarsMenuCharIndex) {
                g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_MOVE_IN_CHAR_LIST;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (input.processedInput & INPUT_BUTTON_LEFT) {
        if (g_TeamManagement.checkStarsMenuCharViewOpen) {
            if (!isVariant) {
                g_TeamManagement.checkStarsMenuPrevStarIndex = g_TeamManagement.checkStarsMenuStarIndex;
                g_TeamManagement.checkStarsMenuStarIndex--;
                if (g_TeamManagement.checkStarsMenuStarIndex < 0 &&
                    g_TeamManagement.checkStarsMenuStarIndex < (s32)(g_TeamManagement.numberOfChallengeStarsForPlayer / 2U)) {
                    g_TeamManagement.checkStarsMenuStarIndex = (s32)(g_TeamManagement.numberOfChallengeStarsForPlayer / 2U) - 1;
                } else if (g_TeamManagement.checkStarsMenuStarIndex < g_TeamManagement.numberOfChallengeStarsForPlayer / 2 &&
                           g_TeamManagement.checkStarsMenuStarIndex >= g_TeamManagement.numberOfChallengeStarsForPlayer / 2 - 1) {
                    g_TeamManagement.checkStarsMenuStarIndex = g_TeamManagement.numberOfChallengeStarsForPlayer - 1;
                }
            } else {
                g_TeamManagement.checkStarsMenuPrevStarIndex = g_TeamManagement.checkStarsMenuStarIndex;
                g_TeamManagement.checkStarsMenuStarIndex--;
                if (g_TeamManagement.checkStarsMenuStarIndex < 0) {
                    g_TeamManagement.checkStarsMenuStarIndex = g_TeamManagement.numberOfChallengeStarsForPlayer - 1;
                }
            }
            if (g_TeamManagement.checkStarsMenuPrevStarIndex != g_TeamManagement.checkStarsMenuStarIndex) {
                g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_MOVE_IN_STAR_LIST;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (input.processedInput & INPUT_BUTTON_RIGHT) {
        if (g_TeamManagement.checkStarsMenuCharViewOpen) {
            if (!isVariant) {
                g_TeamManagement.checkStarsMenuPrevStarIndex = g_TeamManagement.checkStarsMenuStarIndex;
                g_TeamManagement.checkStarsMenuStarIndex++;
                if (g_TeamManagement.checkStarsMenuStarIndex > g_TeamManagement.numberOfChallengeStarsForPlayer / 2 - 1 &&
                    g_TeamManagement.checkStarsMenuStarIndex <= g_TeamManagement.numberOfChallengeStarsForPlayer / 2) {
                    g_TeamManagement.checkStarsMenuStarIndex = 0;
                } else if (g_TeamManagement.checkStarsMenuStarIndex > g_TeamManagement.numberOfChallengeStarsForPlayer - 1 &&
                           g_TeamManagement.checkStarsMenuStarIndex >= g_TeamManagement.numberOfChallengeStarsForPlayer / 2) {
                    g_TeamManagement.checkStarsMenuStarIndex = g_TeamManagement.numberOfChallengeStarsForPlayer / 2;
                }
            } else {
                g_TeamManagement.checkStarsMenuPrevStarIndex = g_TeamManagement.checkStarsMenuStarIndex;
                g_TeamManagement.checkStarsMenuStarIndex++;
                if (g_TeamManagement.checkStarsMenuStarIndex == g_TeamManagement.numberOfChallengeStarsForPlayer) {
                    g_TeamManagement.checkStarsMenuStarIndex = 0;
                }
            }
            if (g_TeamManagement.checkStarsMenuPrevStarIndex != g_TeamManagement.checkStarsMenuStarIndex) {
                g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_MOVE_IN_STAR_LIST;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (input.newInput & INPUT_BUTTON_A) {
        if (!g_TeamManagement.checkStarsMenuCharViewOpen) {
            g_TeamManagement.checkStarsMenuCharViewOpen ^= 1;
            g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_LOAD_CHAR_VIEW;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    } else if (input.newInput & INPUT_BUTTON_B) {
        if (!g_TeamManagement.checkStarsMenuCharViewOpen) {
            g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_EXIT;
            g_TeamManagement.checkStarsMenuPrevStarIndex = 0;
            g_TeamManagement.checkStarsMenuStarIndex = 0;
            g_TeamManagement.checkStarsMenuPrevCharIndex = 0;
            g_TeamManagement.checkStarsMenuCharIndex = 0;
            g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_UNLOAD_MENU_2;
        } else {
            g_TeamManagement.checkStarsMenuCharViewOpen ^= 1;
            g_TeamManagement.checkStarsMenuPrevStarIndex = 0;
            g_TeamManagement.checkStarsMenuStarIndex = 0;
            g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_EXIT_CHAR_VIEW;
        }
        sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }
}

void starMenuCursor(void) {
    controllerInputStruct input;
    u8 isVariant = FALSE;
    u8 size;
    s8 variant;

    memset(&input, 0, sizeof(input));
    input.currentHeldInput = g_d_GameSettings.activeRel == ACTIVE_REL_GAME
                                 ? g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].currentHeldInput
                                 : Static_Stats_Tables.controllerInputs[0].currentHeldInput;
    input.newInput = g_d_GameSettings.activeRel == ACTIVE_REL_GAME
                         ? g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].newInput
                         : Static_Stats_Tables.controllerInputs[0].newInput;
    input.processedInput = g_d_GameSettings.activeRel == ACTIVE_REL_GAME
                               ? g_TeamManagement.playerInputs[Static_Stats_Tables.playerNumberByPort[0]].processedInput
                               : Static_Stats_Tables.controllerInputs[0].processedInput;

    variant = g_Challenge.characters[g_TeamManagement.playerIndexNoVariants].variantClassification;
    size = starMenuSizes[variant];
    if (variant == CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT) {
        isVariant = TRUE;
    }

    if (input.processedInput & INPUT_BUTTON_UP) {
        if (!isVariant) {
            g_TeamManagement.starMenuPrevCursorPos = g_TeamManagement.starMenuCursorPos;
            g_TeamManagement.starMenuCursorPos -= size / 2;
            if (g_TeamManagement.starMenuCursorPos < 0) {
                g_TeamManagement.starMenuCursorPos += size;
            }
            if (g_TeamManagement.starMenuPrevCursorPos != g_TeamManagement.starMenuCursorPos) {
                g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_CURSOR_MOVED;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (input.processedInput & INPUT_BUTTON_DOWN) {
        if (!isVariant) {
            g_TeamManagement.starMenuPrevCursorPos = g_TeamManagement.starMenuCursorPos;
            g_TeamManagement.starMenuCursorPos += size / 2;
            if (g_TeamManagement.starMenuCursorPos >= size) {
                g_TeamManagement.starMenuCursorPos = g_TeamManagement.starMenuCursorPos - size;
            }
            if (g_TeamManagement.starMenuPrevCursorPos != g_TeamManagement.starMenuCursorPos) {
                g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_CURSOR_MOVED;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            }
        }
    } else if (input.processedInput & INPUT_BUTTON_LEFT) {
        if (!isVariant) {
            g_TeamManagement.starMenuPrevCursorPos = g_TeamManagement.starMenuCursorPos;
            g_TeamManagement.starMenuCursorPos--;
            if (g_TeamManagement.starMenuCursorPos < 0 && g_TeamManagement.starMenuCursorPos < size / 2) {
                g_TeamManagement.starMenuCursorPos = size / 2 - 1;
            } else if (g_TeamManagement.starMenuCursorPos < size / 2 &&
                       g_TeamManagement.starMenuCursorPos >= size / 2 - 1) {
                g_TeamManagement.starMenuCursorPos = size - 1;
            }
        } else {
            g_TeamManagement.starMenuPrevCursorPos = g_TeamManagement.starMenuCursorPos;
            g_TeamManagement.starMenuCursorPos--;
            if (g_TeamManagement.starMenuCursorPos < 0) {
                g_TeamManagement.starMenuCursorPos = size - 1;
            }
        }
        if (g_TeamManagement.starMenuPrevCursorPos != g_TeamManagement.starMenuCursorPos) {
            g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_CURSOR_MOVED;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    } else if (input.processedInput & INPUT_BUTTON_RIGHT) {
        if (!isVariant) {
            g_TeamManagement.starMenuPrevCursorPos = g_TeamManagement.starMenuCursorPos;
            g_TeamManagement.starMenuCursorPos++;
            if (g_TeamManagement.starMenuCursorPos > size / 2 - 1 && g_TeamManagement.starMenuCursorPos <= size / 2) {
                g_TeamManagement.starMenuCursorPos = 0;
            } else if (g_TeamManagement.starMenuCursorPos > size - 1 &&
                       g_TeamManagement.starMenuCursorPos >= size / 2) {
                g_TeamManagement.starMenuCursorPos = size / 2;
            }
        } else {
            g_TeamManagement.starMenuPrevCursorPos = g_TeamManagement.starMenuCursorPos;
            g_TeamManagement.starMenuCursorPos++;
            if (g_TeamManagement.starMenuCursorPos == size) {
                g_TeamManagement.starMenuCursorPos = 0;
            }
        }
        if (g_TeamManagement.starMenuPrevCursorPos != g_TeamManagement.starMenuCursorPos) {
            g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_CURSOR_MOVED;
            sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
    } else if ((input.newInput & INPUT_BUTTON_A) || (input.newInput & INPUT_BUTTON_B)) {
        g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_CLOSE;
        if (input.newInput & INPUT_BUTTON_A) {
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        } else {
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[2], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
        g_TeamManagement.teamManagementProcessID = TEAM_MANAGEMENT_PROCESS_ON_SCREEN;
    }
}

void swapPosMenu_left_rightPress(u8 right, u8 team) {
    if (g_TeamManagement.teamManagement_cursorPos[team] == 0) {
        return;
    }
    if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME && g_TeamManagement.rosterView[team] != ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
        return;
    }
    if (g_TeamManagement.rosterView[team] != ROSTER_VIEW_DEFENSIVE_ALIGNMENT && g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        return;
    }

    g_TeamManagement.prevOnFieldingAlignmentScreen2[team] = g_TeamManagement.onFieldingAlignmentScreen2[team];
    if (!right) {
        if (g_TeamManagement.teamManagement_cursorPos[team] != 0 &&
            g_TeamManagement.rosterView[team] == ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
            g_TeamManagement.teamManagement_prevCursorPos[team] = g_TeamManagement.teamManagement_cursorPos[team];
            switch (lineUpInfoStruct[team][g_TeamManagement.teamManagement_cursorPos[team] - 1].fieldingPosition) {
            case FIELDING_POSITION_PITCHER:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_THIRD_BASE);
                break;
            case FIELDING_POSITION_CATCHER:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_THIRD_BASE);
                break;
            case FIELDING_POSITION_FIRST_BASE:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_SECOND_BASE);
                break;
            case FIELDING_POSITION_SECOND_BASE:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_SHORTSTOP);
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_LEFT_FIELD);
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CENTER_FIELD);
                break;
            case FIELDING_POSITION_THIRD_BASE:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_FIRST_BASE);
                break;
            case FIELDING_POSITION_SHORTSTOP:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_THIRD_BASE);
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_RIGHT_FIELD);
                break;
            }
            if (g_TeamManagement.teamManagement_prevCursorPos[team] != g_TeamManagement.teamManagement_cursorPos[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            }
        }
    } else if (g_TeamManagement.teamManagement_cursorPos[team] == 0) {
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            g_TeamManagement.onFieldingAlignmentScreen2[team]++;
            if (g_TeamManagement.rosterView[team] > ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
                g_TeamManagement.rosterView[team] = ROSTER_VIEW_DEFENSIVE_ALIGNMENT;
            }
            switch (g_TeamManagement.rosterView[team]) {
            case ROSTER_VIEW_BATTING_ORDER:
                g_TeamManagement.rosterView[team] = ROSTER_VIEW_BATTING_ORDER;
                break;
            case ROSTER_VIEW_DEFENSIVE_ALIGNMENT:
                g_TeamManagement.rosterView[team] = ROSTER_VIEW_DEFENSIVE_ALIGNMENT;
                break;
            }
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CHANGE_ROSTER_VIEW);
        } else {
            sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
            return;
        }
    } else if (g_TeamManagement.teamManagement_cursorPos[team] != 0 &&
               g_TeamManagement.rosterView[team] == ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
        g_TeamManagement.teamManagement_prevCursorPos[team] = g_TeamManagement.teamManagement_cursorPos[team];
        switch (lineUpInfoStruct[team][g_TeamManagement.teamManagement_cursorPos[team] - 1].fieldingPosition) {
        case FIELDING_POSITION_PITCHER:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_FIRST_BASE);
            break;
        case FIELDING_POSITION_CATCHER:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_FIRST_BASE);
            break;
        case FIELDING_POSITION_THIRD_BASE:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_SHORTSTOP);
            break;
        case FIELDING_POSITION_SHORTSTOP:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_SECOND_BASE);
            break;
        case FIELDING_POSITION_LEFT_FIELD:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CENTER_FIELD);
            break;
        case FIELDING_POSITION_CENTER_FIELD:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_RIGHT_FIELD);
            break;
        case FIELDING_POSITION_RIGHT_FIELD:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_LEFT_FIELD);
            break;
        case FIELDING_POSITION_FIRST_BASE:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_THIRD_BASE);
            break;
        case FIELDING_POSITION_SECOND_BASE:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_FIRST_BASE);
            break;
        }
        if (g_TeamManagement.teamManagement_prevCursorPos[team] != g_TeamManagement.teamManagement_cursorPos[team]) {
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
        }
    }

    if (!right) {
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    } else {
        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
    }
}

void swapPosMenu_up_downPress(u8 down, u8 team) {
    g_TeamManagement.teamManagement_prevCursorPos[team] = g_TeamManagement.teamManagement_cursorPos[team];
    if (!down) {
        if (g_TeamManagement.rosterView[team] == ROSTER_VIEW_BATTING_ORDER) {
            g_TeamManagement.teamManagement_cursorPos[team]--;
            if (g_TeamManagement.charSelectedToBeSwapped[team] != 0 && g_TeamManagement.teamManagement_cursorPos[team] < 1) {
                g_TeamManagement.teamManagement_cursorPos[team] = PLAYERS_PER_TEAM;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
                return;
            }
            if (g_TeamManagement.teamManagement_prevCursorPos[team] == 0) {
                g_TeamManagement.teamManagement_cursorPos[team] = PLAYERS_PER_TEAM;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_ENTER_ROSTER);
            } else if (g_TeamManagement.teamManagement_cursorPos[team] == 0) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
            } else {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            }
        } else if (g_TeamManagement.teamManagement_prevCursorPos[team] == 0) {
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CATCHER);
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_ENTER_ROSTER);
        } else {
            switch (lineUpInfoStruct[team][g_TeamManagement.teamManagement_cursorPos[team] - 1].fieldingPosition) {
            case FIELDING_POSITION_PITCHER:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_SHORTSTOP);
                break;
            case FIELDING_POSITION_CATCHER:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_PITCHER);
                break;
            case FIELDING_POSITION_FIRST_BASE:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_RIGHT_FIELD);
                break;
            case FIELDING_POSITION_SECOND_BASE:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CENTER_FIELD);
                break;
            case FIELDING_POSITION_THIRD_BASE:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_LEFT_FIELD);
                break;
            case FIELDING_POSITION_SHORTSTOP:
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CENTER_FIELD);
                break;
            case FIELDING_POSITION_LEFT_FIELD:
                if (g_TeamManagement.charSelectedToBeSwapped[team] != 0) {
                    g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_THIRD_BASE);
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
                } else {
                    g_TeamManagement.teamManagement_cursorPos[team] = 0;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
                }
                break;
            case FIELDING_POSITION_RIGHT_FIELD:
                if (g_TeamManagement.charSelectedToBeSwapped[team] != 0) {
                    g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_FIRST_BASE);
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
                } else {
                    g_TeamManagement.teamManagement_cursorPos[team] = 0;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
                }
                break;
            case FIELDING_POSITION_CENTER_FIELD:
                if (g_TeamManagement.charSelectedToBeSwapped[team] != 0) {
                    g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CATCHER);
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
                } else {
                    g_TeamManagement.teamManagement_cursorPos[team] = 0;
                    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
                }
                break;
            }
            if (g_TeamManagement.teamManagement_cursorPos[team] != 0 &&
                g_TeamManagement.teamManagement_prevCursorPos[team] != g_TeamManagement.teamManagement_cursorPos[team]) {
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            }
        }
    } else if (g_TeamManagement.rosterView[team] == ROSTER_VIEW_BATTING_ORDER) {
        g_TeamManagement.teamManagement_cursorPos[team]++;
        if (g_TeamManagement.charSelectedToBeSwapped[team] != 0 &&
            g_TeamManagement.teamManagement_cursorPos[team] == PLAYERS_PER_TEAM + 1) {
            g_TeamManagement.teamManagement_cursorPos[team] = 1;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            return;
        }
        if (g_TeamManagement.teamManagement_cursorPos[team] == PLAYERS_PER_TEAM + 1) {
            g_TeamManagement.teamManagement_cursorPos[team] = 0;
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
        } else if (g_TeamManagement.teamManagement_prevCursorPos[team] == 0) {
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_ENTER_ROSTER);
        } else {
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
        }
    } else if (g_TeamManagement.teamManagement_prevCursorPos[team] == 0) {
        g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CENTER_FIELD);
        updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_ENTER_ROSTER);
    } else {
        switch (lineUpInfoStruct[team][g_TeamManagement.teamManagement_cursorPos[team] - 1].fieldingPosition) {
        case FIELDING_POSITION_PITCHER:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CATCHER);
            break;
        case FIELDING_POSITION_FIRST_BASE:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CATCHER);
            break;
        case FIELDING_POSITION_THIRD_BASE:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CATCHER);
            break;
        case FIELDING_POSITION_SECOND_BASE:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_PITCHER);
            break;
        case FIELDING_POSITION_SHORTSTOP:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_PITCHER);
            break;
        case FIELDING_POSITION_CENTER_FIELD:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_SHORTSTOP);
            break;
        case FIELDING_POSITION_LEFT_FIELD:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_THIRD_BASE);
            break;
        case FIELDING_POSITION_RIGHT_FIELD:
            g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_FIRST_BASE);
            break;
        case FIELDING_POSITION_CATCHER:
            if (g_TeamManagement.charSelectedToBeSwapped[team] != 0) {
                g_TeamManagement.teamManagement_cursorPos[team] = teamManagement_getCursorPosForPosition(team, FIELDING_POSITION_CENTER_FIELD);
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
            } else {
                g_TeamManagement.teamManagement_cursorPos[team] = 0;
                updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM);
            }
            break;
        }
        if (g_TeamManagement.teamManagement_cursorPos[team] != 0 &&
            g_TeamManagement.teamManagement_prevCursorPos[team] != g_TeamManagement.teamManagement_cursorPos[team]) {
            updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_TM_CURSOR_MOVE);
        }
    }
}
