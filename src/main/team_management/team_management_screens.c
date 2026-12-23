#define SQRT2_LINKAGE static
#include "main/team_management/team_management_screens.h"
#include "main/team_management/team_management_load.h"
#include "main/challenge/unlocks.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/input_types.h"
#include "main/system/rel_loader.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "main/text/text.h"
#include "main/ui/spani_default.h"
#include "game/challenge/challenge_state.h"
#include "game/challenge/star_mission_data.h"
#include "main/system/sub.h"
#include "musyx/musyx.h"
#include "main/sound/sound_setup.h"
#include "main/frontend/game_set_up_step.h"
#include "main/challenge/challenge_progress.h"
#include "main/team_management/z_menu.h"
#include "main/team_management/orderchange.h"
#include "main/frontend/process_code_update.h"
#include "main/frontend/cursor_lock.h"
#include "main/team_management/team_management.h"

/* Row of gameSetUpStep.stepFlags that the team management screens use (game_set_up_step.h). */
#define TEAM_MANAGEMENT_STEP_ROW 9
/* BattingStance + FieldingArm * 2 is 0-3, so the stance wraps after four combinations. */
#define BATTING_STANCE_COMBINATIONS 4

extern void teamManagement_showHighChemTeammates(MenuScene* scene, s32 port, s32 selection);

static inline UIRecord* TEAM_MANAGEMENT_RECORD(MenuScene* scene, s32 handle) {
    return UI_RECORD(scene, handle);
}

#define TEAM_MANAGEMENT_RECORD_C(scene, base, ...) ((UIRecord*)graphicsRelatedArray[(base) + (scene)->firstHandle + __VA_ARGS__].object)

/* A record of the star moves page that has one number in teamManagementUIRecords and another in
 * teamManagementInGameUIRecords. The finished game always uses the first one. */
#if VERSION >= VERSION_JP // the demos use the number of the table in use
#define STAR_MENU_RECORD(inGame, outside) (outside)
#else
#define STAR_MENU_RECORD(inGame, outside) \
    (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(inGame) : TEAM_RECORD(outside))
#endif

static inline BOOL isGraphicsElementDone(MenuScene* scene, s32 handle, s32 frame) {
    return stopUIRecordAtFrame(scene, handle, frame) != 0 ? TRUE : FALSE;
}

static inline void countElementDone(MenuScene* scene, int handle, int frame, s32* completeCount, s32* requiredCount) {
    (*requiredCount)++;
    *completeCount += stopUIRecordAtFrame(scene, handle, frame) != 0;
}

static inline void countElementDone_80042D68(MenuScene* scene, s32 handle, s32 frame, s32* completeCount, s32* requiredCount) {
    (*requiredCount)++;
    *completeCount += checkUIRecordReachedFrame(scene, handle, frame) != 0;
}

static inline BOOL isAnimStepStart(u8 step) {
    return step == SET_UP_STEP_START ? TRUE : FALSE;
}

static inline BOOL isAnimStepPlaying(u8 step) {
    return step == SET_UP_STEP_PLAYING ? TRUE : FALSE;
}

#if VERSION < VERSION_JP // cleared when the screen closes, never read
static s32 lbl_803C3B14;
static s32 lbl_803C3B10;
#endif

void zMenu_setAbilityIcons(MenuScene* scene, u8 port, u32 abilities) {
    s32 selected[2];
    s32 i;
    s32 count;

    // BUG: clears 2 bytes of the 8. With one ability, selected[1] is never set.
#ifdef __MWERKS__
    memset(selected, -1, 2);
#else
    memset(selected, -1, sizeof(selected));
#endif
    for (i = 0, count = 0; i < 14; i++) {
        if ((abilities & (1 << i)) != 0) {
            switch (i) {
            case 0:
                i++;
                break;
            case 1:
                selected[count++] = 1;
                break;
            case 2:
                selected[count++] = 2;
                break;
            case 3:
                selected[count++] = 3;
                break;
            case 4:
                selected[count++] = 4;
                break;
            case 5:
                selected[count++] = 5;
                break;
            case 6:
                selected[count++] = 6;
                break;
            case 7:
                selected[count++] = 7;
                break;
            case 8:
                selected[count++] = 8;
                break;
            case 9:
                selected[count++] = 9;
                break;
            case 10:
                selected[count++] = 10;
                break;
            case 11:
                selected[count++] = 11;
                break;
            case 12:
                selected[count++] = 12;
                break;
            default:
                selected[count++] = 13;
                break;
            }
        }
    }

    for (i = 0; i < TEAMS_PER_GAME; i++) {
        selected[i]--;
    }
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        if (selected[i] < 0) {
            selected[i] = 12;
        }
    }

    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        TEAM_MANAGEMENT_RECORD_C(scene, 0x1B4, port)->frame = UI_FRAME(selected[0]);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x1B6, port)->frame = UI_FRAME(selected[1]);
    } else {
        TEAM_MANAGEMENT_RECORD(scene, 0x125)->frame = UI_FRAME(selected[0]);
        TEAM_MANAGEMENT_RECORD(scene, 0x126)->frame = UI_FRAME(selected[1]);
    }
}

void starMissionMenu_moveCursor(MenuScene* scene) {
    if (g_TeamManagement.starMenuStepStarted == 0) {
        if (isStarMissionComplete(g_TeamManagement.playerIndexNoVariants, g_TeamManagement.starMenuCursorPos)) {
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->frame = 0;
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->flags |= UI_FLAG_VISIBLE;
#if VERSION >= VERSION_JP
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->frame = 0;
#else // BUG in the demos: the cursor is missing here
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x17D, 0x1E7))->frame = 0;
#endif
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), g_TeamManagement.starMenuCursorPos)->frame = UI_FRAME(1);
        } else {
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), g_TeamManagement.starMenuCursorPos)->frame = 0;
        }
        TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), g_TeamManagement.starMenuCursorPos)->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), g_TeamManagement.starMenuCursorPos)->playMode = UI_PLAY_FORWARD;
        if (isStarMissionComplete(g_TeamManagement.playerIndexNoVariants, g_TeamManagement.starMenuPrevCursorPos)) {
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuPrevCursorPos)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), g_TeamManagement.starMenuPrevCursorPos)->frame = 0;
        } else {
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), g_TeamManagement.starMenuPrevCursorPos)->frame = 0;
        }
        TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), g_TeamManagement.starMenuPrevCursorPos)->flags &= ~UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), g_TeamManagement.starMenuPrevCursorPos)->playMode = UI_PLAY_FORWARD;
        {
            s32 requirementRow = characterStaticIndexes[g_TeamManagement.playerIndexNoVariants].requirementRow;
            s32 textID;
            if ((s8)g_Challenge.characters[g_TeamManagement.playerIndexNoVariants]
                .inGameMissionTracker[g_TeamManagement.starMenuCursorPos].shownOnPauseMenu != 0) {
                textID = starMissionDisplayRules[requirementRow][g_TeamManagement.starMenuCursorPos].textID;
#if VERSION >= VERSION_JP // the demos want a harder difficulty than the rule says
            } else if (starMissionDisplayRules[requirementRow][g_TeamManagement.starMenuCursorPos].minScoutRow <= g_Challenge.difficulty) {
#else
            } else if (starMissionDisplayRules[requirementRow][g_TeamManagement.starMenuCursorPos].minScoutRow < g_Challenge.difficulty) {
#endif
                textID = TEXT_MENUS_STAR_MISSION_HIDDEN;
            } else {
                textID = TEXT_MENUS_STAR_MISSION_NEEDS_DIFFICULTY;
            }
            text_setPtrToWhereCharsAreStored(g_TeamManagement.textBlocks[2], TEXT_BANK_MENUS, textID);
        }
        g_TeamManagement.starMenuStepStarted = TRUE;
    }
    if (g_TeamManagement.starMenuStepStarted != 0) {
        g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_NONE;
        g_TeamManagement.starMenuStepStarted = FALSE;
    }
}

void starMissionMenu_open(MenuScene* scene) {
    s32 mission;
    u8 characterClass;
    u8 requirementRow;
    s32 rank;
    s32 missionCount;
    s32 textID;

    if (g_TeamManagement.starMenuStepStarted == 0) {
        g_TeamManagement.playerIndexNoVariants = characterStaticIndexes[g_TeamManagement.starMenuCharID].trackerIdx;
        rank = g_Challenge.characters[g_TeamManagement.playerIndexNoVariants].variantClassification;
        requirementRow = characterStaticIndexes[g_TeamManagement.starMenuCharID].requirementRow;
        characterClass = Static_Stats_Tables.characterStats[g_TeamManagement.starMenuCharID / CHAR_STATS_PER_ROW]
                                                          [g_TeamManagement.starMenuCharID % CHAR_STATS_PER_ROW].stats.CharacterClass;
        switch (rank) {
        case CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_CAPTAIN:
            rank = 3;
            missionCount = 10;
            break;
        case CHARACTER_VARIANT_CLASSIFICATION_SECONDARY_CAPTAIN:
            rank = 2;
            missionCount = 8;
            break;
        case CHARACTER_VARIANT_CLASSIFICATION_UNIQUE_NON_CAPTAIN:
            rank = 1;
            missionCount = 6;
            break;
        case CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT:
            rank = 0;
            missionCount = 4;
            break;
        }
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16e) : TEAM_RECORD(0x1D7)))->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16e) : TEAM_RECORD(0x1D7)))->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16a) : TEAM_RECORD(0x1D3)))->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16a) : TEAM_RECORD(0x1D3)))->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16b) : TEAM_RECORD(0x1D4)))->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16b) : TEAM_RECORD(0x1D4)))->frame =
            UI_FRAME(rank);
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16c) : TEAM_RECORD(0x1D5)))->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16c) : TEAM_RECORD(0x1D5)))->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16d) : TEAM_RECORD(0x1D6)))->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x171) : TEAM_RECORD(0x1DA)))->frame =
            UI_FRAME(characterClass);
        TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x172) : TEAM_RECORD(0x1DB)))->frame =
            UI_FRAME(g_TeamManagement.starMenuCharID);
        g_TeamManagement.textBlocks[0] = text_initializeNewChannel((UnkText988Arg*)scene,
            g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x19B) : TEAM_RECORD(0x205), 0, TEXT_BANK_MENUS, g_TeamManagement.playerIndexNoVariants + TEXT_MENUS_CHARACTER_NAME_BASE, 0);
        g_TeamManagement.textBlocks[1] = text_initializeNewChannel((UnkText988Arg*)scene,
            g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x19C) : TEAM_RECORD(0x206), 1, TEXT_BANK_MENUS,
            starRankTextIDs[requirementRow] + determineIfMissionDescriptionIsShown(g_TeamManagement.playerIndexNoVariants), 0);
        rank = determineIfMissionDescriptionIsShown(g_TeamManagement.playerIndexNoVariants);
        TEAM_MANAGEMENT_RECORD(scene, TEAM_RECORD(0x1DC))->frame = UI_FRAME(4 - rank);
        if ((s8)g_Challenge.characters[g_TeamManagement.playerIndexNoVariants]
                .inGameMissionTracker[g_TeamManagement.starMenuCursorPos].shownOnPauseMenu != 0) {
            textID = starMissionDisplayRules[requirementRow][g_TeamManagement.starMenuCursorPos].textID;
#if VERSION >= VERSION_JP // the demos want a harder difficulty than the rule says
        } else if (starMissionDisplayRules[requirementRow][g_TeamManagement.starMenuCursorPos].minScoutRow <= g_Challenge.difficulty) {
#else
        } else if (starMissionDisplayRules[requirementRow][g_TeamManagement.starMenuCursorPos].minScoutRow < g_Challenge.difficulty) {
#endif
            textID = TEXT_MENUS_STAR_MISSION_HIDDEN;
        } else {
            textID = TEXT_MENUS_STAR_MISSION_NEEDS_DIFFICULTY;
        }
        g_TeamManagement.textBlocks[2] = text_initializeNewChannel((UnkText988Arg*)scene,
            g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x19D) : TEAM_RECORD(0x207), 0, TEXT_BANK_MENUS, textID, 0);
        screenTextArray.blocks[g_TeamManagement.textBlocks[2]].justify = 1;
        for (mission = 0; mission < missionCount; mission++) {
            if (isStarMissionComplete(g_TeamManagement.playerIndexNoVariants, mission)) {
                TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x187, 0x1F1), mission)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x187, 0x1F1), mission)->playMode = UI_PLAY_FORWARD;
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x187, 0x1F1), mission)->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), mission)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), mission)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), mission)->frame = 0;
        }
        // The demos look the mission up by the character's own number, which is wrong for a colour variant.
        if (isStarMissionComplete(g_TeamManagement.DEMO_VALUE(starMenuCharID, playerIndexNoVariants), g_TeamManagement.starMenuCursorPos)) {
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), g_TeamManagement.starMenuCursorPos)->frame = UI_FRAME(1);
        } else {
            TEAM_MANAGEMENT_RECORD(scene, STAR_MENU_RECORD(0x170, 0x1D9))->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x17D, 0x1E7), g_TeamManagement.starMenuCursorPos)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x173) : TEAM_RECORD(0x1DD)), g_TeamManagement.starMenuCursorPos)->frame = 0;
        }
        TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), g_TeamManagement.starMenuCursorPos)->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD_C(scene, STAR_MENU_RECORD(0x191, 0x1FB), g_TeamManagement.starMenuCursorPos)->playMode = UI_PLAY_FORWARD;
        g_TeamManagement.starMenuStepStarted = TRUE;
    }
    if (g_TeamManagement.starMenuStepStarted != 0) {
        g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_NONE;
        g_TeamManagement.starMenuStepStarted = FALSE;
    }
}

static inline void releaseStarTextBlocks(void) {
    s32 i;

    for (i = 0; i < 3; i++) {
        text_freeBlock(g_TeamManagement.textBlocks[i]);
    }
}

void battingOrderProcessInputs(MenuScene* scene, s32 port) {
    s32 inputPort = port;
    u16 buttons;
    s32 selection;
    s32 completeCount;
    s32 requiredCount;

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        if (port != 0) {
            return;
        }
        if (g_TeamManagement.onePlayerEditingTeam != 0) {
            port = 1;
        } else {
            port = 0;
        }
    }
    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        buttons = Static_Stats_Tables.controllerInputs[inputPort].newInput;
    } else {
        buttons = g_TeamManagement.playerInputs[port].newInput;
    }
    switch (buttons) {
    case INPUT_BUTTON_X:
        if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER &&
        g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            if (g_TeamManagement.teamManagement_cursorPos[port] != 0) {
                s32 stance;
                selection = g_TeamManagement.teamManagement_cursorPos[port] - 1;
                stance = inMemRoster[port][selection].stats.BattingStance + inMemRoster[port][selection].stats.FieldingArm * 2;
                stance++;
                if (stance == BATTING_STANCE_COMBINATIONS) {
                    stance = 0;
                }
                inMemRoster[port][selection].stats.BattingStance = stance % 2;
                inMemRoster[port][selection].stats.FieldingArm = stance / 2;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xAC, selection + port * PLAYERS_PER_TEAM)->frame = UI_FRAME(stance);
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
#if VERSION < VERSION_JP // the demos play the denied sound while the cursor is on the confirm button
            } else {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
#endif
            }
            g_TeamManagement.stanceChangeRequested[port] = FALSE;
        }
        break;
    }
    if (g_TeamManagement.inProgress_superStarAPlayer[port] != 0) {
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            if (g_TeamManagement.teamManagement_cursorPos[port] != 0) {
                transferStatsToInMemRoster((u8)port);
                playMenuInputSound(INPUT_TRIGGER_L);
            } else {
                sndFXStartEx(MENU_SFX_DENIED, menuFxVolumes[3], SOUND_PAN_CENTER, 0);
            }
            if (g_TeamManagement.teamManagement_cursorPos[port] != 0 &&
                g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                s8 position;
                s32 teamOffset = port * PLAYERS_PER_TEAM;
                selection = g_TeamManagement.teamManagement_cursorPos[port] - 1;
                position = lineUpInfoStruct[port][selection].fieldingPosition;
#if VERSION >= VERSION_JP
                if (Static_Stats_Tables.charIsStarred[port][selection] != 0) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x76, selection + teamOffset)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x76, selection + teamOffset)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x140, position + teamOffset)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x140, position + teamOffset)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->playMode = UI_PLAY_FORWARD;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->playMode = UI_PLAY_STOP;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->playMode = UI_PLAY_STOP;
                }
#else // the demos only change the marks of the screen that is open, and play them backwards to take the star away
                if (Static_Stats_Tables.charIsStarred[port][selection] != 0) {
                    if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x76, selection + teamOffset)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x76, selection + teamOffset)->playMode = UI_PLAY_FORWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->frame = 0;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->playMode = UI_PLAY_FORWARD;
                    } else {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x140, position + teamOffset)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x140, position + teamOffset)->playMode = UI_PLAY_FORWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->frame = 0;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->playMode = UI_PLAY_FORWARD;
                    }
                } else {
                    if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x76, selection + teamOffset)->playMode = UI_PLAY_BACKWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, selection + teamOffset)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x140, position + teamOffset)->playMode = UI_PLAY_BACKWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, position + teamOffset)->playMode = UI_PLAY_BACKWARD;
                    }
                }
#endif
            }
        }
        g_TeamManagement.inProgress_superStarAPlayer[port] = FALSE;
    }
    if (g_TeamManagement.zMenuActive[port] != 0) {
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            if (g_TeamManagement.zMenuOpen[port] != 0) {
                switch (g_TeamManagement.zMenuPage[port]) {
                case Z_MENU_PAGE_MAIN:
                    zMenuLoadMainPage(scene, (u8)port);
                    break;
                case Z_MENU_PAGE_STAR_MOVES:
                    zMenuLoadStarMovesPage(scene, (u8)port);
                    break;
                }
            } else {
                if (g_TeamManagement.zMenuPage[port] == Z_MENU_PAGE_MAIN) {
                    if (UI_FRAME_NUMBER(TEAM_MANAGEMENT_RECORD_C(scene, 0x19A, port)->frame) > 5) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x19A, port)->frame = UI_FRAME(5);
                    }
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x19A, port)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x19C, port)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1AC, port)->playMode = UI_PLAY_BACKWARD;
                    completeCount = 0;
                    requiredCount = 0;
                    countElementDone(scene, port + 0x19A, 0, &completeCount, &requiredCount);
                    countElementDone(scene, port + 0x19C, 0, &completeCount, &requiredCount);
                    countElementDone(scene, port + 0x1AC, 0, &completeCount, &requiredCount);
                    if (completeCount == requiredCount) {
                        g_TeamManagement.zMenuActive[port] = FALSE;
                    }
                } else {
                    if (UI_FRAME_NUMBER(TEAM_MANAGEMENT_RECORD_C(scene, 0x19A, port)->frame) > 5) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x19A, port)->frame = UI_FRAME(5);
                    }
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x19A, port)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1C8, port)->playMode = UI_PLAY_BACKWARD;
#if VERSION >= VERSION_JP // the demos have one more record on this page
                    if (isGraphicsElementDone(scene, port + 0x1C8, 0) == TRUE) {
#else
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1CA, port)->playMode = UI_PLAY_BACKWARD;
                    completeCount = 0;
                    completeCount += stopUIRecordAtFrame(scene, port + 0x1C8, 0) != 0;
                    completeCount += stopUIRecordAtFrame(scene, port + 0x1CA, 0) != 0;
                    if (completeCount == 2) {
#endif
                        g_TeamManagement.zMenuActive[port] = FALSE;
                    }
                }
                g_TeamManagement.zMenuPageLoaded[port] = FALSE;
            }
        } else {
            if (g_TeamManagement.zMenuOpen[g_TeamManagement.playerWhoPaused] != 0) {
                switch (g_TeamManagement.zMenuPage[port]) {
                case Z_MENU_PAGE_MAIN:
                    zMenuLoadMainPageInGame(scene);
                    break;
                case Z_MENU_PAGE_STAR_MOVES:
                    zMenuLoadStarMovesPageInGame(scene);
                    break;
                }
            } else {
                if (g_TeamManagement.zMenuPage[port] == Z_MENU_PAGE_MAIN) {
                    if (UI_FRAME_NUMBER(TEAM_MANAGEMENT_RECORD(scene, 0x118)->frame) > 5) {
                        TEAM_MANAGEMENT_RECORD(scene, 0x118)->frame = UI_FRAME(5);
                    }
                    TEAM_MANAGEMENT_RECORD(scene, 0x118)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD(scene, 0x119)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD(scene, 0x121)->playMode = UI_PLAY_BACKWARD;
                    completeCount = 0;
                    requiredCount = 0;
                    countElementDone(scene, 0x118, 0, &completeCount, &requiredCount);
                    countElementDone(scene, 0x119, 0, &completeCount, &requiredCount);
                    countElementDone(scene, 0x121, 0, &completeCount, &requiredCount);
                    if (completeCount == requiredCount) {
                        g_TeamManagement.zMenuActive[port] = FALSE;
                    }
                } else {
                    if (UI_FRAME_NUMBER(TEAM_MANAGEMENT_RECORD(scene, 0x118)->frame) > 5) {
                        TEAM_MANAGEMENT_RECORD(scene, 0x118)->frame = UI_FRAME(5);
                    }
                    TEAM_MANAGEMENT_RECORD(scene, 0x118)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD(scene, 0x12F)->playMode = UI_PLAY_BACKWARD;
#if VERSION >= VERSION_JP // the demos have one more record to close
                    if (isGraphicsElementDone(scene, 0x12F, 0) == TRUE) {
#else
                    TEAM_MANAGEMENT_RECORD(scene, 0x130)->playMode = UI_PLAY_BACKWARD;
                    completeCount = 0;
                    completeCount += stopUIRecordAtFrame(scene, 0x12F, 0) != 0;
                    completeCount += stopUIRecordAtFrame(scene, 0x130, 0) != 0;
                    if (completeCount == 2) {
#endif
                        g_TeamManagement.zMenuActive[g_TeamManagement.playerWhoPaused] = FALSE;
                    }
                }
                g_TeamManagement.zMenuPageLoaded[g_TeamManagement.playerWhoPaused] = FALSE;
            }
        }
    }
    if (g_TeamManagement.starMenuOpen == 0) {
        return;
    }
    if (g_TeamManagement.starMenuActive != 0) {
        switch (g_TeamManagement.starMenuDrawStep) {
        case STAR_MENU_DRAW_STEP_OPEN:
            starMissionMenu_open(scene);
            break;
        case STAR_MENU_DRAW_STEP_CURSOR_MOVED:
            starMissionMenu_moveCursor(scene);
            break;
        case STAR_MENU_DRAW_STEP_CLOSE:
            if (g_TeamManagement.starMenuStepStarted == 0) {
                TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16E) : TEAM_RECORD(0x1D7)))->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16A) : TEAM_RECORD(0x1D3)))->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16C) : TEAM_RECORD(0x1D5)))->playMode = UI_PLAY_BACKWARD;
                g_TeamManagement.starMenuStepStarted = TRUE;
            }
            if (g_TeamManagement.starMenuStepStarted != 0) {
                completeCount = 0;
                requiredCount = 0;
                countElementDone(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16E) : TEAM_RECORD(0x1D7)), 0, &completeCount, &requiredCount);
                countElementDone(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16A) : TEAM_RECORD(0x1D3)), 0, &completeCount, &requiredCount);
                countElementDone(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16C) : TEAM_RECORD(0x1D5)), 0, &completeCount, &requiredCount);
                if (completeCount == requiredCount) {
                    TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16A) : TEAM_RECORD(0x1D3)))->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16B) : TEAM_RECORD(0x1D4)))->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16C) : TEAM_RECORD(0x1D5)))->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16E) : TEAM_RECORD(0x1D7)))->flags &= ~UI_FLAG_VISIBLE;
                    releaseStarTextBlocks();
                    detachSceneText(scene);
                    g_TeamManagement.starMenuActive = FALSE;
                    g_TeamManagement.starMenuDrawStep = STAR_MENU_DRAW_STEP_NONE;
                    g_TeamManagement.starMenuStepStarted = FALSE;
                }
            }
            break;
        }
    } else {
        completeCount = 0;
        requiredCount = 0;
        countElementDone(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16A) : TEAM_RECORD(0x1D3)), 0, &completeCount, &requiredCount);
        countElementDone(scene, (g_d_GameSettings.activeRel == ACTIVE_REL_GAME ? TEAM_INGAME_RECORD(0x16C) : TEAM_RECORD(0x1D5)), 0, &completeCount, &requiredCount);
        if (completeCount == requiredCount) {
            g_TeamManagement.starMenuStepStarted = FALSE;
            g_TeamManagement.starMenuOpen = FALSE;
        }
    }
}

#if VERSION >= VERSION_JP // in the demos these are part of team_management_load.c
void teamManagementGraphics_fieldingAlignmentScreen(MenuScene* scene) {
    s32 position;
    s32 player;
    s8 team = g_TeamManagement.playerWhoPaused;

    for (player = 0; player < PLAYERS_PER_TEAM; player++) {
        CharacterStats* stats;
        BOOL isSuperstar;

        if (g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_SCOUT_FLAGS) {
            continue;
        }

        position = lineUpInfoStruct[team][player].fieldingPosition;
        stats = &inMemRoster[team][player];
        overrideUIPartTexture(scene, 0x23 + position, 1, DEMO_VALUE(0x82, 0x83), stats->stats.CharID);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x11, player)->flags &= ~UI_FLAG_VISIBLE;

        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            isSuperstar = g_Challenge.charIsSuperstar[stats->stats.CharID];
        } else {
            isSuperstar = Static_Stats_Tables.charIsStarred[team][player];
        }

        if ((u8)isSuperstar != 0 && !(team == 1 && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE)) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, position)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->playMode = UI_PLAY_FORWARD;
        } else if (superstarUnlocked[stats->stats.CharID] != 0 &&
                   g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, position)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->playMode = UI_PLAY_STOP;
        } else {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, position)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x47, position)->flags &= ~UI_FLAG_VISIBLE;
        }

        TEAM_MANAGEMENT_RECORD_C(scene, 0x35, player)->flags &= ~UI_FLAG_VISIBLE;
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && team != 0) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, player)->elementIndex = 0x1E + (u8)((s8)Static_Stats_Tables.playerNumberByPort[0] == 0);
        } else {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, player)->elementIndex = 0x1E + (s8)Static_Stats_Tables.playerNumberByPort[team];
        }
    }
}

static inline s32 teamManagementRemainingScoutFlags(s8 requiredFlags, const ChallengeTrackingStruct* tracking) {
    s32 remaining = requiredFlags;

    remaining -= (s8)tracking->scoutFlagsAchieved;
    return remaining;
}

void teamManagementGraphics_battingOrderScreen(MenuScene* scene) {
    s8 requiredFlags;
    s32 player;
    s8 team = (s8)g_TeamManagement.playerWhoPaused;
    ChallengeTrackingStruct* tracking;
    s32 flag;
    s32 remainingFlags;

    for (player = 0; player < PLAYERS_PER_TEAM; player++) {
        BOOL isSuperstar;

        TEAM_MANAGEMENT_RECORD_C(scene, 0x5A, player)->frame = UI_FRAME(player);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, player)->flags &= ~UI_FLAG_VISIBLE;

        if (g_TeamManagement.teamMenuType[team] == TEAM_MENU_TYPE_FIELDER_SWAP) {
            overrideUIPartTexture(scene, 0x63 + player, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[team][player].stats.CharID);
            TEAM_MANAGEMENT_RECORD_C(scene, 0xAB, player)->frame =
                UI_FRAME(inMemRoster[team][player].stats.CharacterClass);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x99, player)->frame =
                UI_FRAME(inMemRoster[team][player].stats.BattingStance + inMemRoster[team][player].stats.FieldingArm * 2);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x134, player)->flags &= ~UI_FLAG_VISIBLE;
        } else {
            overrideUIPartTexture(scene, 0x63 + player, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[1][player].stats.CharID);
            tracking = &g_Challenge.characters[inMemRoster[1][player].stats.CharID];
            requiredFlags = (s8)tracking->scoutFlagPointer->flagsRequired[g_Challenge.difficulty][g_Challenge.captain];
            remainingFlags = teamManagementRemainingScoutFlags(requiredFlags, tracking);
            for (flag = 0; flag < SCOUT_FLAGS_PER_CHARACTER; flag++) {
                if (flag < requiredFlags && remainingFlags > flag) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x13D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->frame = 0;
                } else if (flag < requiredFlags) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x13D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->playMode = UI_PLAY_FORWARD;
                    if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                        sndFXStartEx(SFX_SCOUT_FLAG, 0x7F, SOUND_PAN_CENTER, 0);
                    } else {
                        sndFXStartEx(SFX_SCOUT_FLAG_MENU, 0x7F, SOUND_PAN_CENTER, 0);
                    }
                } else if (flag >= requiredFlags) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x13D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->flags &= ~UI_FLAG_VISIBLE;
                }
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0xAB, player)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x99, player)->flags &= ~UI_FLAG_VISIBLE;
        }

        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[team][player].stats.CharID];
        } else {
            isSuperstar = Static_Stats_Tables.charIsStarred[team][player];
        }

        if ((u8)isSuperstar != 0 && !(team == 1 && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE)) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->playMode = UI_PLAY_FORWARD;
        } else if (superstarUnlocked[inMemRoster[team][player].stats.CharID] != 0 &&
                   g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->playMode = UI_PLAY_STOP;
        } else {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->flags &= ~UI_FLAG_VISIBLE;
        }

        TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
    }
}
#endif

#if VERSION < VERSION_JP // the demos keep this apart from teamManagementCursorToConfirmAlt and hide the chemistry marks twice
void teamManagement_startCursorToConfirmInGame(MenuScene* scene, s32 port) {
    s8 previousSelection;
    s8 position;
    s32 player;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        switch (g_TeamManagement.rosterView[port]) {
        case ROSTER_VIEW_BATTING_ORDER:
            previousSelection = g_TeamManagement.teamManagement_prevCursorPos[port] - 1;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x63, previousSelection)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, previousSelection)->frame = UI_FRAME(10);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, previousSelection)->playMode = UI_PLAY_BACKWARD;
            for (player = 0; player < PLAYERS_PER_TEAM; player++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
            }
            break;
        case ROSTER_VIEW_DEFENSIVE_ALIGNMENT:
            position = lineUpInfoStruct[port][g_TeamManagement.teamManagement_prevCursorPos[port] - 1].fieldingPosition;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x23, position)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, position)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x11, position)->flags &= ~UI_FLAG_VISIBLE;
            for (player = 0; player < PLAYERS_PER_TEAM; player++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, player)->flags &= ~UI_FLAG_VISIBLE;
            }
            break;
        }
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, player)->flags &= ~UI_FLAG_VISIBLE;
        }
        TEAM_MANAGEMENT_RECORD(scene, 0xE)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0xE)->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
}
#endif

void teamManagement_startEnterRosterInGame(MenuScene* scene, s32 port) {
    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        s8 selection = g_TeamManagement.teamManagement_cursorPos[port];

        if (selection != 0) {
            s32 index = selection - 1;
            s8 lineupPosition = lineUpInfoStruct[port][index].fieldingPosition;
            s32 i;

            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, i)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, i)->flags &= ~UI_FLAG_VISIBLE;
            }

            if (g_TeamManagement.teamMenuType[port] == TEAM_MENU_TYPE_FIELDER_SWAP) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x23, lineupPosition)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, lineupPosition)->playMode = UI_PLAY_FORWARD;
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x63, index)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x51, index)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x51, index)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x51, index)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, index)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, index)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, index)->playMode = UI_PLAY_FORWARD;
            }

            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, index)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, index)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, index)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, index)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, index)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, index)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineupPosition)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineupPosition)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineupPosition)->playMode = UI_PLAY_FORWARD;
            teamManagement_showHighChemTeammates(scene, port, index);
            TEAM_MANAGEMENT_RECORD(scene, 0xE)->frame = 0;
            TEAM_MANAGEMENT_RECORD(scene, 0xE)->playMode = UI_PLAY_STOP;
        }

        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
}

#if VERSION >= VERSION_JP // in the demos these are part of team_management_load.c
void teamManagementGraphics_challengeInfo(MenuScene* scene) {
    s32 team;
    s32 player;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {

            overrideUIPartTexture(scene, 0x40 + player + team * PLAYERS_PER_TEAM, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[team][player].stats.CharID);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x2E, player + team * PLAYERS_PER_TEAM)->frame = UI_FRAME(player);
            if (team == 0) {
                BOOL isSuperstar;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xD0, player)->frame =
                    UI_FRAME(inMemRoster[0][player].stats.CharacterClass);
                TEAM_MANAGEMENT_RECORD_C(scene, 0xAC, player)->frame =
                    (inMemRoster[0][player].stats.FieldingArm * 2 + inMemRoster[0][player].stats.BattingStance) << 16;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, player)->flags &= ~UI_FLAG_VISIBLE;
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                    isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[team][player].stats.CharID];
                } else {
                    isSuperstar = Static_Stats_Tables.charIsStarred[team][player];
                }
                if ((u8)isSuperstar != 0 && team == 0) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x76, player)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player)->playMode = UI_PLAY_FORWARD;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player)->flags &= ~UI_FLAG_VISIBLE;
                }
            } else {
                s32 requiredFlags;
                s32 flag;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xD0, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xAC, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                requiredFlags = (s8)g_Challenge.characters[inMemRoster[1][player].stats.CharID].scoutFlagPointer->flagsRequired[g_Challenge.difficulty][g_Challenge.captain];
                for (flag = 0; flag < SCOUT_FLAGS_PER_CHARACTER; flag++) {
                    if (flag < requiredFlags) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x16D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->frame = 0;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x16D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->playMode = UI_PLAY_STOP;
                    } else if (flag >= requiredFlags) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x16D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->flags &= ~UI_FLAG_VISIBLE;
                    }
                }
            }
        }
        TEAM_MANAGEMENT_RECORD_C(scene, 8, team)->frame = UI_FRAME(Static_Stats_Tables.teamName[team]);
        TEAM_MANAGEMENT_RECORD_C(scene, 0xC, team)->frame = UI_FRAME(Static_Stats_Tables.teamName[team]);
    }
}

void teamManagementGraphics_fieldingAlignmentInfo(MenuScene* scene) {
    s32 team;
    s32 player;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            BOOL isSuperstar;

            overrideUIPartTexture(scene, 0x10A + lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[team][player].stats.CharID);
            TEAM_MANAGEMENT_RECORD_C(scene, 0xE6, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[team][player].stats.CharID];
            } else {
                isSuperstar = Static_Stats_Tables.charIsStarred[team][player];
            }

            if ((u8)isSuperstar != 0) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            } else if (superstarUnlocked[inMemRoster[team][player].stats.CharID] != 0) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineUpInfoStruct[team][player].fieldingPosition + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            }

            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && team != 0) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, player + team * PLAYERS_PER_TEAM)->elementIndex = 0x1E + (s8)((s8)Static_Stats_Tables.playerNumberByPort[0] == 0);
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, player + team * PLAYERS_PER_TEAM)->elementIndex = 0x1E + (s8)Static_Stats_Tables.playerNumberByPort[team];
            }
        }
    }
}

void teamManagementGraphics_battingOrderInfo(MenuScene* scene) {
    s32 team;
    s32 player;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            BOOL isSuperstar;

            overrideUIPartTexture(scene, 0x40 + player + team * PLAYERS_PER_TEAM, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[team][player].stats.CharID);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x2E, player + team * PLAYERS_PER_TEAM)->frame = UI_FRAME(player);
            TEAM_MANAGEMENT_RECORD_C(scene, 0xD0, player + team * PLAYERS_PER_TEAM)->frame =
                UI_FRAME(inMemRoster[team][player].stats.CharacterClass);
            TEAM_MANAGEMENT_RECORD_C(scene, 0xAC, player + team * PLAYERS_PER_TEAM)->frame =
                UI_FRAME(inMemRoster[team][player].stats.BattingStance + inMemRoster[team][player].stats.FieldingArm * 2);

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[team][player].stats.CharID];
            } else {
                isSuperstar = Static_Stats_Tables.charIsStarred[team][player];
            }

            if ((u8)isSuperstar != 0) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x76, player + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            } else if (superstarUnlocked[inMemRoster[team][player].stats.CharID] != 0) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x76, player + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            }

            TEAM_MANAGEMENT_RECORD_C(scene, 0x64, player + team * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
        }

        TEAM_MANAGEMENT_RECORD_C(scene, 8, team)->frame =
            UI_FRAME(Static_Stats_Tables.teamName[team]);
        TEAM_MANAGEMENT_RECORD_C(scene, 0xC, team)->frame =
            UI_FRAME(Static_Stats_Tables.teamName[team]);
    }
}
#endif

void teamManagement_startExit(MenuScene* scene, s32 port) {
    if (!isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        return;
    }

    if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
        TEAM_MANAGEMENT_RECORD(scene, US_JP(0, port))->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, US_JP(0, port))->playMode = UI_PLAY_BACKWARD;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        TEAM_MANAGEMENT_RECORD(scene, 0)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, 1)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
    } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        if (port != 0) {
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(20);
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_BACKWARD;
        } else {
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(30);
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
        }
    } else {
#if VERSION >= VERSION_US
        if (UI_FRAME_NUMBER((u32)TEAM_MANAGEMENT_RECORD(scene, port)->frame) == 0x1E) {
#else
        if (g_TeamManagement.waitingForOtherTeam[port] != 0) {
#endif
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(30);
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
        } else {
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(20);
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_BACKWARD;
        }
    }

    TEAM_MANAGEMENT_RECORD_C(scene, 0x16, port)->frame = UI_FRAME(10);
    TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_BACKWARD;
    TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = UI_FRAME(20);
    TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_FORWARD;
    makeCursorUnmovable(port);
    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
}

void teamManagement_showHighChemTeammates(MenuScene* scene, s32 port, s32 selection) {
    s32 chemistryIndex;

    for (chemistryIndex = 0; chemistryIndex < PLAYERS_PER_TEAM; chemistryIndex++) {
        s32 rosterIndex;
        CHAR_ID characterID = Static_Stats_Tables.highChemTeammates[port][selection][chemistryIndex];

#if VERSION < VERSION_JP // the demos stop at the first empty entry
        if (characterID == CHAR_ID_NONE) {
            break;
        }
#endif
        for (rosterIndex = 0; rosterIndex < PLAYERS_PER_TEAM; rosterIndex++) {
            CharacterStats* stats = &inMemRoster[port][rosterIndex];

            if (stats->stats.CharID != characterID) {
                continue;
            }

            if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
                if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x52, rosterIndex + (port * PLAYERS_PER_TEAM))->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x52, rosterIndex + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, rosterIndex + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, rosterIndex + (port * PLAYERS_PER_TEAM))->elementIndex = DEMO_VALUE(0x2A, 0x2B);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, rosterIndex + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->elementIndex = DEMO_VALUE(0x2A, 0x2B);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, rosterIndex)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, rosterIndex)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, rosterIndex)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x75, rosterIndex)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x75, rosterIndex)->elementIndex = DEMO_VALUE(0x2A, 0x2B);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x75, rosterIndex)->playMode = UI_PLAY_FORWARD;
                }
            } else {
                if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineUpInfoStruct[port][rosterIndex].fieldingPosition + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineUpInfoStruct[port][rosterIndex].fieldingPosition + (port * PLAYERS_PER_TEAM))->elementIndex = DEMO_VALUE(0x2A, 0x2B);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineUpInfoStruct[port][rosterIndex].fieldingPosition + (port * PLAYERS_PER_TEAM))->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineUpInfoStruct[port][rosterIndex].fieldingPosition + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->elementIndex = DEMO_VALUE(0x2A, 0x2B);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x35, lineUpInfoStruct[port][rosterIndex].fieldingPosition)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, rosterIndex)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, rosterIndex)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, rosterIndex)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x75, rosterIndex)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x75, rosterIndex)->elementIndex = DEMO_VALUE(0x2A, 0x2B);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x75, rosterIndex)->playMode = UI_PLAY_FORWARD;
                }
            }
        }
    }
}

static inline UIRecord* teamManagementPlayerRecord(MenuScene* scene, s32 offset, s32 base) {
    return UI_RECORD_AT(scene, base, offset);
}

void teamManagement_animateSwap(MenuScene* scene, s32 port) {
    u8 swapSelection;
    s32 selection;
    u32 stanceOrMode;
    s8 position;
    s8 swapPosition;
    s8 lineupPosition;
    s32 player;
    u8 isSuperstar;
    s32 arm;

    if (!isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        return;
    }
    swapSelection = g_TeamManagement.charSelectedToBeSwappedSlot[port];
    selection = g_TeamManagement.teamManagement_cursorPos[port] - 1;
    position = lineUpInfoStruct[port][selection].fieldingPosition;
    swapPosition = lineUpInfoStruct[port][swapSelection].fieldingPosition;

    if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
        if (selection != swapSelection) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, swapSelection + (port * PLAYERS_PER_TEAM))->frame = UI_FRAME(10);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, swapSelection + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_BACKWARD;
        }
        TEAM_MANAGEMENT_RECORD_C(scene, 0x40, swapSelection + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_BACKWARD;
        overrideUIPartTexture(scene, 0x40 + selection + (port * PLAYERS_PER_TEAM), 1, DEMO_VALUE(0x82, 0x83), inMemRoster[port][selection].stats.CharID);
        overrideUIPartTexture(scene, 0x40 + swapSelection + (port * PLAYERS_PER_TEAM), 1, DEMO_VALUE(0x82, 0x83), inMemRoster[port][swapSelection].stats.CharID);
        TEAM_MANAGEMENT_RECORD_C(scene, 0xD0, selection + (port * PLAYERS_PER_TEAM))->frame =
            UI_FRAME(inMemRoster[port][selection].stats.CharacterClass);
        TEAM_MANAGEMENT_RECORD_C(scene, 0xD0, swapSelection + (port * PLAYERS_PER_TEAM))->frame =
            UI_FRAME(inMemRoster[port][swapSelection].stats.CharacterClass);
        stanceOrMode = inMemRoster[port][selection].stats.BattingStance;
        arm = inMemRoster[port][selection].stats.FieldingArm;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xAC, selection + (port * PLAYERS_PER_TEAM))->frame =
            (stanceOrMode + (u8)arm * 2) << 16;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xAC, swapSelection + (port * PLAYERS_PER_TEAM))->frame =
            (inMemRoster[port][swapSelection].stats.BattingStance + inMemRoster[port][swapSelection].stats.FieldingArm * 2) << 16;
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
#if VERSION >= VERSION_JP
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[port][player].stats.CharID];
            } else {
                isSuperstar = Static_Stats_Tables.charIsStarred[port][player];
            }
            if (isSuperstar != 0) {
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x76 : 0x7E)->flags |= UI_FLAG_VISIBLE;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x76 : 0x7E)->playMode = UI_PLAY_FORWARD;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->flags |= UI_FLAG_VISIBLE;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->frame = UI_FRAME(15);
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->playMode = UI_PLAY_FORWARD;
            } else if (superstarUnlocked[inMemRoster[port][player].stats.CharID] != 0 &&
                g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x76 : 0x7E)->flags |= UI_FLAG_VISIBLE;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x76 : 0x7E)->playMode = UI_PLAY_FORWARD;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->flags |= UI_FLAG_VISIBLE;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->frame = 0;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->playMode = UI_PLAY_STOP;
            } else {
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x76 : 0x7E)->flags &= ~UI_FLAG_VISIBLE;
                teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->flags &= ~UI_FLAG_VISIBLE;
            }
#else // the demos only look at the star itself and hide both marks without it
            if (Static_Stats_Tables.charIsStarred[port][player] != 0) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x76, player + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x76, player + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + (port * PLAYERS_PER_TEAM))->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x76, player + (port * PLAYERS_PER_TEAM))->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x88, player + (port * PLAYERS_PER_TEAM))->flags &= ~UI_FLAG_VISIBLE;
            }
#endif
            if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, player + (port * PLAYERS_PER_TEAM))->flags &= ~UI_FLAG_VISIBLE;
            } else {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
        TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + (port * PLAYERS_PER_TEAM))->elementIndex = DEMO_VALUE(0x29, 0x2A);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
        teamManagement_showHighChemTeammates(scene, port, selection);
    } else {
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {

            overrideUIPartTexture(scene, 0x10A + swapPosition + (port * PLAYERS_PER_TEAM), 1, DEMO_VALUE(0x82, 0x83), inMemRoster[port][swapSelection].stats.CharID);
            overrideUIPartTexture(scene, 0x10A + position + (port * PLAYERS_PER_TEAM), 1, DEMO_VALUE(0x82, 0x83), inMemRoster[port][selection].stats.CharID);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, position + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, position + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, swapPosition + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, swapPosition + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
            for (player = 0; player < PLAYERS_PER_TEAM; player++) {
#if VERSION >= VERSION_JP
                stanceOrMode = g_d_GameSettings.GameModeSelected;
                lineupPosition = lineUpInfoStruct[port][player].fieldingPosition;
                if (stanceOrMode == GAME_TYPE_CHALLENGE) {
                    isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[port][player].stats.CharID];
                } else {
                    isSuperstar = Static_Stats_Tables.charIsStarred[port][player];
                }
                if (isSuperstar != 0) {
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x140 : 0x3E)->flags |= UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x140 : 0x3E)->playMode = UI_PLAY_FORWARD;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->flags |= UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->frame = UI_FRAME(15);
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->playMode = UI_PLAY_FORWARD;
                } else if (superstarUnlocked[inMemRoster[port][player].stats.CharID] != 0 &&
                    stanceOrMode != GAME_TYPE_CHALLENGE) {
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x140 : 0x3E)->flags |= UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x140 : 0x3E)->playMode = UI_PLAY_FORWARD;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->flags |= UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->frame = 0;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->playMode = UI_PLAY_STOP;
                } else {
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x140 : 0x3E)->flags &= ~UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, lineupPosition, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x152 : 0x47)->flags &= ~UI_FLAG_VISIBLE;
                }
#else // the demos only look at the star itself and hide both marks without it
                lineupPosition = lineUpInfoStruct[port][player].fieldingPosition;
                if (Static_Stats_Tables.charIsStarred[port][player] != 0) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineupPosition + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineupPosition + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + (port * PLAYERS_PER_TEAM))->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineupPosition + (port * PLAYERS_PER_TEAM))->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + (port * PLAYERS_PER_TEAM))->flags &= ~UI_FLAG_VISIBLE;
                }
#endif
                TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, player + (port * PLAYERS_PER_TEAM))->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, swapPosition + (port * PLAYERS_PER_TEAM))->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, swapPosition + (port * PLAYERS_PER_TEAM))->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, swapPosition + (port * PLAYERS_PER_TEAM))->playMode = UI_PLAY_FORWARD;
        } else {

            overrideUIPartTexture(scene, 0x23 + swapPosition, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[port][swapSelection].stats.CharID);
            overrideUIPartTexture(scene, 0x23 + position, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[port][selection].stats.CharID);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x23, position)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, position)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x23, swapPosition)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, swapPosition)->playMode = UI_PLAY_FORWARD;
            for (player = 0; player < PLAYERS_PER_TEAM; player++) {
#if VERSION >= VERSION_JP
                lineupPosition = lineUpInfoStruct[port][player].fieldingPosition;
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                    isSuperstar = g_Challenge.charIsSuperstar[inMemRoster[port][player].stats.CharID];
                } else {
                    isSuperstar = Static_Stats_Tables.charIsStarred[port][player];
                }
                if (isSuperstar != 0 && !(port == 1 && g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE)) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->frame = UI_FRAME(15);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->frame = UI_FRAME(15);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->playMode = UI_PLAY_FORWARD;
                } else if (superstarUnlocked[inMemRoster[port][player].stats.CharID] != 0 &&
                    g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->playMode = UI_PLAY_STOP;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x7E, player)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x87, player)->playMode = UI_PLAY_STOP;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->flags &= ~UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x76 : 0x7E)->flags &= ~UI_FLAG_VISIBLE;
                    teamManagementPlayerRecord(scene, player, g_d_GameSettings.activeRel != ACTIVE_REL_GAME ? port * PLAYERS_PER_TEAM + 0x88 : 0x87)->flags &= ~UI_FLAG_VISIBLE;
                }
#else // the demos only look at the star itself and hide both marks without it
                lineupPosition = lineUpInfoStruct[port][player].fieldingPosition;
                if (Static_Stats_Tables.charIsStarred[port][player] != 0) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->playMode = UI_PLAY_FORWARD;
                } else {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x3E, lineupPosition)->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x47, lineupPosition)->flags &= ~UI_FLAG_VISIBLE;
                }
#endif
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, player)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, swapSelection)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, swapSelection)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, swapSelection)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, swapPosition)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, swapPosition)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, swapPosition)->playMode = UI_PLAY_FORWARD;
        }
        teamManagement_showHighChemTeammates(scene, port, swapSelection);
        g_TeamManagement.teamManagement_cursorPos[port] = teamManagement_getCursorPosForPosition((u8)port, lineUpInfoStruct[port][swapSelection].fieldingPosition);
    }
    g_TeamManagement.charSelectedToBeSwappedSlot[port] = (u8)CHAR_ID_NONE;
    gameSetUpStep.currentCharacterSelectProcess[port] = 0;
    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
}

void teamManagement_animateCursorMove(MenuScene* scene, s32 port) {
    s8 selection;
    s8 previousSelection;
    s8 swapSelection;
    s8 position;
    s8 previousPosition;
    s8 swapPosition;
    s32 i;

    if (!isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        return;
    }
    selection = g_TeamManagement.teamManagement_cursorPos[port] - 1;
    previousSelection = g_TeamManagement.teamManagement_prevCursorPos[port] - 1;
    swapSelection = g_TeamManagement.charSelectedToBeSwappedSlot[port];

    if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0x40, selection + port * PLAYERS_PER_TEAM)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x40, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, selection + port * PLAYERS_PER_TEAM)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x52, selection + port * PLAYERS_PER_TEAM)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x52, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + port * PLAYERS_PER_TEAM)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            teamManagement_showHighChemTeammates(scene, port, selection);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x40, previousSelection + port * PLAYERS_PER_TEAM)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x40, previousSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, previousSelection + port * PLAYERS_PER_TEAM)->frame = UI_FRAME(10);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, previousSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
            if (swapSelection != CHAR_ID_NONE) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, swapSelection + port * PLAYERS_PER_TEAM)->frame = UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, swapSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, swapSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            }
        } else {
            position = lineUpInfoStruct[port][selection].fieldingPosition;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, i)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, i)->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0x63, selection)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x63, selection)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, selection)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, selection)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, selection)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, selection)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, selection)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, selection)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, selection)->playMode = UI_PLAY_FORWARD;
            teamManagement_showHighChemTeammates(scene, port, selection);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x63, previousSelection)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x63, previousSelection)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, previousSelection)->frame = UI_FRAME(10);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, previousSelection)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, position)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, position)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, position)->playMode = UI_PLAY_FORWARD;
            if (swapSelection != CHAR_ID_NONE) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x51, swapSelection)->frame = UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x51, swapSelection)->playMode = UI_PLAY_STOP;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x63, swapSelection)->playMode = UI_PLAY_FORWARD;
            }
        }
    } else {
        position = lineUpInfoStruct[port][selection].fieldingPosition;
        previousPosition = lineUpInfoStruct[port][previousSelection].fieldingPosition;
        swapPosition = lineUpInfoStruct[port][swapSelection].fieldingPosition;
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xE6, position + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, previousPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, previousPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xE6, previousPosition + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, position + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, position + port * PLAYERS_PER_TEAM)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            teamManagement_showHighChemTeammates(scene, port, selection);
            if (swapSelection != CHAR_ID_NONE) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, swapPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, swapPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            }
        } else {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x23, position)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, position)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x11, position)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x23, previousPosition)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, previousPosition)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x11, previousPosition)->flags &= ~UI_FLAG_VISIBLE;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, i)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, i)->flags &= ~UI_FLAG_VISIBLE;
            }
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, selection)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, selection)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x6C, selection)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, selection)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, selection)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x75, selection)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, position)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, position)->elementIndex = DEMO_VALUE(0x29, 0x2A);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x35, position)->playMode = UI_PLAY_FORWARD;
            if (swapSelection != CHAR_ID_NONE) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x23, swapPosition)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, swapPosition)->playMode = UI_PLAY_FORWARD;
            }
            teamManagement_showHighChemTeammates(scene, port, selection);
        }
    }
    makeCursorUnmovable(port);
    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
}

#if VERSION < VERSION_JP // the demos have it only in this file
static inline
#endif
void teamManagement_updateCursorMove(MenuScene* scene, s32 port) {
    s8 currentSelection = g_TeamManagement.teamManagement_cursorPos[port];
    s8 previousSelection = g_TeamManagement.teamManagement_prevCursorPos[port];

    if (currentSelection != previousSelection) {
        teamManagement_animateCursorMove(scene, port);
        if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    } else if (g_TeamManagement.charSelectedToBeSwapped[port] != 0) {
        if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
            u8 selection = g_TeamManagement.charSelectedToBeSwappedSlot[port];
            s8 position = lineUpInfoStruct[port][g_TeamManagement.charSelectedToBeSwappedSlot[port]].fieldingPosition;

            if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, selection + port * PLAYERS_PER_TEAM)->frame = UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, selection + port * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            } else if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
#if VERSION >= VERSION_JP // in the demos the field screen marks go on from the frame they are at
                TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, position + port * PLAYERS_PER_TEAM)->frame = 0;
#endif
                TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos let the marks go on from their frame
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, position + port * PLAYERS_PER_TEAM)->frame = 0;
#endif
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
            } else {
#if VERSION >= VERSION_JP // the demos let the marks go on from their frame
                TEAM_MANAGEMENT_RECORD_C(scene, 0x23, position)->frame = 0;
#endif
                TEAM_MANAGEMENT_RECORD_C(scene, 0x23, position)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos let the marks go on from their frame
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, position)->frame = 0;
#endif
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, position)->playMode = UI_PLAY_FORWARD;
            }
            gameSetUpStep.currentCharacterSelectProcess[port] = 0;
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    } else if (g_TeamManagement.charSelectedToBeSwapped[port] == 0) {
        teamManagement_animateSwap(scene, port);
    }
}

void teamManagement_startEnterRoster(MenuScene* scene, s32 port) {
#if VERSION >= VERSION_JP // the demos leave the old marks on
    s32 i;
#endif

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        s8 selection = g_TeamManagement.teamManagement_cursorPos[port];

        if (selection != 0) {
            s32 index = selection - 1;
            s8 lineupPosition = lineUpInfoStruct[port][index].fieldingPosition;
#if VERSION < VERSION_JP // read as in teamManagement_animateCursorMove, never used
            s8 previousSelection = g_TeamManagement.teamManagement_prevCursorPos[port] - 1;
            s8 previousPosition = lineUpInfoStruct[port][previousSelection].fieldingPosition;
            s8 swapSelection = g_TeamManagement.charSelectedToBeSwappedSlot[port];
#endif

#if VERSION >= VERSION_JP // the demos leave the old chemistry marks on
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
            }
#endif

            switch (g_TeamManagement.rosterView[port]) {
            case ROSTER_VIEW_BATTING_ORDER:
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, index + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, index + port * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, index + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x52, index + port * PLAYERS_PER_TEAM)->frame = 0;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x52, index + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, index + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, index + port * PLAYERS_PER_TEAM)->elementIndex = DEMO_VALUE(0x29, 0x2A);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x64, index + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                teamManagement_showHighChemTeammates(scene, port, index);
                break;
            case ROSTER_VIEW_DEFENSIVE_ALIGNMENT:
                TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, lineupPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, lineupPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineupPosition + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineupPosition + port * PLAYERS_PER_TEAM)->elementIndex = DEMO_VALUE(0x29, 0x2A);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, lineupPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                teamManagement_showHighChemTeammates(scene, port, index);
                break;
            }
        }

        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_BACKWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
}

void teamManagement_startRosterViewChange(MenuScene* scene, s32 port) {
    s8 selection;
    s8 selectedPosition;
    s8 swapSelection;
    s8 swapPosition;
#if VERSION < VERSION_JP // the demos set the star marks again here
    s8 lineupPosition;
#endif
    s32 i;

    if (!isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        return;
    }

    selection = (s8)(g_TeamManagement.teamManagement_cursorPos[port] - 1);
    selectedPosition = lineUpInfoStruct[port][selection].fieldingPosition;
    if (g_TeamManagement.charSelectedToBeSwappedSlot[port] != (u8)CHAR_ID_NONE) {
        swapSelection = g_TeamManagement.charSelectedToBeSwappedSlot[port];
        swapPosition = lineUpInfoStruct[port][swapSelection].fieldingPosition;
    }

    switch (g_TeamManagement.rosterView[port]) {
    case ROSTER_VIEW_BATTING_ORDER: {
            if (g_TeamManagement.prevRosterView[port] == ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->frame = UI_FRAME(20);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, port)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE2, port)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE4, port)->playMode = UI_PLAY_BACKWARD;
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, i + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, i + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x40, i + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x40, i + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
#if VERSION < VERSION_JP // the demos set the star marks again on every change of screen
                    if (Static_Stats_Tables.charIsStarred[port][i] != 0) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x76, i + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, i + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, i + port * PLAYERS_PER_TEAM)->frame = 0;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, i + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    } else {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x88, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    }
#endif
                }
                if (selection >= 0 && selection < PLAYERS_PER_TEAM) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, selection + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x52, selection + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x52, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + port * PLAYERS_PER_TEAM)->elementIndex = DEMO_VALUE(0x29, 0x2A);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    teamManagement_showHighChemTeammates(scene, port, selection);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x40, selection + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x40, selection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    if (g_TeamManagement.charSelectedToBeSwappedSlot[port] != (u8)CHAR_ID_NONE) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, swapSelection + port * PLAYERS_PER_TEAM)->frame =
                            UI_FRAME(10);
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, swapSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x40, swapSelection + port * PLAYERS_PER_TEAM)->frame = 0;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x40, swapSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    }
                }
            }
            break;
        }
    case ROSTER_VIEW_DEFENSIVE_ALIGNMENT: {
            if (g_TeamManagement.prevRosterView[port] != ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
                for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, i + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, i + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, i + port * PLAYERS_PER_TEAM)->frame = 0;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, i + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_STOP;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0xE6, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
#if VERSION < VERSION_JP // the demos set the star marks again here
                    lineupPosition = lineUpInfoStruct[port][i].fieldingPosition;
                    if (Static_Stats_Tables.charIsStarred[port][i] != 0) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineupPosition + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineupPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + port * PLAYERS_PER_TEAM)->frame = 0;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    } else {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x140, lineupPosition + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x152, lineupPosition + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    }
#elif VERSION >= VERSION_US
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
#endif
                }
                TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->frame = UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, port)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE2, port)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE4, port)->playMode = UI_PLAY_FORWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE2, port)->flags |= UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE4, port)->flags |= UI_FLAG_VISIBLE;
                if (selection >= 0 && selection < PLAYERS_PER_TEAM) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, selectedPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, selectedPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0xE6, selectedPosition + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
#if VERSION <= VERSION_JP
                    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, i + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    }
#endif
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, selectedPosition + port * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, selectedPosition + port * PLAYERS_PER_TEAM)->elementIndex = DEMO_VALUE(0x29, 0x2A);
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, selectedPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    teamManagement_showHighChemTeammates(scene, port, selection);
                    if (g_TeamManagement.charSelectedToBeSwappedSlot[port] != (u8)CHAR_ID_NONE) {
                        TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, swapPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                        TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, swapPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    }
                }
            }
            break;
        }
    }

    makeCursorUnmovable(port);
    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
}

void teamManagement_startReturnEntry(MenuScene* scene, s32 port) {
    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        TEAM_MANAGEMENT_RECORD(scene, port)->elementIndex = DEMO_VALUE(0x48, 0x49);
        TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(50);
        TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_BACKWARD;

        TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->elementIndex = DEMO_VALUE(0x51, 0x52);
        TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 4, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 4, port)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 6, port)->frame = UI_FRAME(14);
        TEAM_MANAGEMENT_RECORD_C(scene, 6, port)->playMode = UI_PLAY_FORWARD;

        TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->playMode = UI_PLAY_FORWARD;

        TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->playMode = UI_PLAY_FORWARD;

        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port == 0) {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = UI_FRAME(30);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_STOP;
        } else {
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_FORWARD;
        }

        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
}

void teamManagement_finishLoad(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;
    u8* steps = &gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0];

    if (!isAnimStepPlaying(steps[port])) {
        return;
    }

    completeCount = 0;
    requiredCount = 0;
    countElementDone(scene, port + 4, 0x14, &completeCount, &requiredCount);
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
            countElementDone(scene, port, 0x1E, &completeCount, &requiredCount);
            countElementDone(scene, port + 0xA, 0xA, &completeCount, &requiredCount);
            countElementDone(scene, port + 0x12, 0x14, &completeCount, &requiredCount);
            countElementDone(scene, port + 0x14, 0xA, &completeCount, &requiredCount);
        } else {
            countElementDone(scene, port, 0x14, &completeCount, &requiredCount);
            countElementDone(scene, port + 0xA, 0xA, &completeCount, &requiredCount);
            countElementDone(scene, port + 0x12, 0xA, &completeCount, &requiredCount);
            countElementDone(scene, port + 0x14, 0xA, &completeCount, &requiredCount);
        }
    } else {
        countElementDone(scene, port, 0x14, &completeCount, &requiredCount);
        countElementDone(scene, port + 0xA, 0xA, &completeCount, &requiredCount);
        countElementDone(scene, 0x12, 0xA, &completeCount, &requiredCount);
        countElementDone(scene, 0x14, 0xA, &completeCount, &requiredCount);
    }

    if (completeCount != requiredCount) {
        return;
    }

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        g_TeamManagement.entryAnimDone[port] = TRUE;
        if (g_TeamManagement.entryAnimDone[0] == 0 || g_TeamManagement.entryAnimDone[1] == 0) {
            return;
        }
        g_TeamManagement.entryAnimDone[1] = FALSE;
        g_TeamManagement.entryAnimDone[0] = FALSE;
        makeCursorMovable(0);
        makeCursorMovable(1);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0] = SET_UP_STEP_DONE;
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][1] = SET_UP_STEP_DONE;
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_TM_SHOW_SCOUT_FLAGS);
        }
    } else {
        makeCursorMovable(port);
        steps[port] = SET_UP_STEP_DONE;
    }
}

void teamManagement_startLoad(MenuScene* scene, s32 port) {
    if (!isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        return;
    }

    TEAM_MANAGEMENT_RECORD_C(scene, 4, port)->frame = 0;
    TEAM_MANAGEMENT_RECORD_C(scene, 4, port)->playMode = UI_PLAY_FORWARD;
    TEAM_MANAGEMENT_RECORD_C(scene, 6, port)->frame = UI_FRAME(14);
    TEAM_MANAGEMENT_RECORD_C(scene, 6, port)->playMode = UI_PLAY_FORWARD;
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = UI_FRAME(30);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_STOP;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->playMode = UI_PLAY_FORWARD;
        } else {
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 2, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_FORWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->frame = 0;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x14, port)->playMode = UI_PLAY_FORWARD;
        }
    } else {
        TEAM_MANAGEMENT_RECORD(scene, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->flags |= UI_FLAG_VISIBLE;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 0xA, port)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x12)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0x12)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x14)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0x14)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 2)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 3)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
        if (g_TeamManagement.scoutFlagHelpOpen == 0) {
            TEAM_MANAGEMENT_RECORD(scene, TEAM_RECORD(0x1D2))->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD(scene, TEAM_RECORD(0x1D2))->frame = US_JP(0x000A0000, 0x000F0000);
            TEAM_MANAGEMENT_RECORD(scene, TEAM_RECORD(0x1D2))->playMode = UI_PLAY_FORWARD;
        }
    }

    makeCursorUnmovable(port);
    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
}

static inline void teamManagementLoad(MenuScene* scene, s32 port) {
    teamManagement_startLoad(scene, port);
    teamManagement_finishLoad(scene, port);
}

static inline void teamManagementLoadAlt(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        TEAM_MANAGEMENT_RECORD(scene, 0)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
        if (g_TeamManagement.teamMenuType[port] != TEAM_MENU_TYPE_BATTER_SWAP) {
            TEAM_MANAGEMENT_RECORD(scene, 1)->frame = 0;
            TEAM_MANAGEMENT_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        }
        TEAM_MANAGEMENT_RECORD(scene, 3)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0xE)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0xE)->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        countElementDone(scene, 0, 0x14, &completeCount, &requiredCount);
        if (g_TeamManagement.teamMenuType[port] != TEAM_MENU_TYPE_BATTER_SWAP) {
            countElementDone(scene, 1, 0x14, &completeCount, &requiredCount);
        }
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagementStep39(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        countElementDone(scene, port + 0x14, 0xA, &completeCount, &requiredCount);
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port == 0) {
            countElementDone(scene, port, 0x1E, &completeCount, &requiredCount);
            countElementDone(scene, port + 0x12, 0x14, &completeCount, &requiredCount);
        } else {
            countElementDone(scene, port, 0x14, &completeCount, &requiredCount);
            countElementDone(scene, port + 0x12, 0xA, &completeCount, &requiredCount);
        }
        countElementDone(scene, port + 4, 0x14, &completeCount, &requiredCount);
        countElementDone(scene, port + 0xA, 0xA, &completeCount, &requiredCount);
        if (completeCount == requiredCount) {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                g_TeamManagement.entryAnimDone[port] = TRUE;
                if (g_TeamManagement.entryAnimDone[0] != 0 && g_TeamManagement.entryAnimDone[1] != 0) {
                    g_TeamManagement.entryAnimDone[1] = FALSE;
                    g_TeamManagement.entryAnimDone[0] = FALSE;
                    makeCursorMovable(0);
                    makeCursorMovable(1);
                    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0] = SET_UP_STEP_DONE;
                    gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][1] = SET_UP_STEP_DONE;
                }
            } else {
                makeCursorMovable(port);
                gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
            }
        }
    }
}

static inline void teamManagementReturnToCss(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(30);
                TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
            } else {
                TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(20);
                TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_BACKWARD;
            }
        } else {
            TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(20);
            TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_BACKWARD;
        }
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
                countElementDone(scene, port, 0x32, &completeCount, &requiredCount);
            } else {
                countElementDone(scene, port, 0, &completeCount, &requiredCount);
            }
        } else {
            countElementDone(scene, port, 0, &completeCount, &requiredCount);
        }
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagementChangeRosterView(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    teamManagement_startRosterViewChange(scene, port);
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        switch (g_TeamManagement.rosterView[port]) {
        case ROSTER_VIEW_BATTING_ORDER:
            if (g_TeamManagement.prevRosterView[port] == ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
                countElementDone(scene, port + 0x14, 0xA, &completeCount, &requiredCount);
            }
            break;
        case ROSTER_VIEW_DEFENSIVE_ALIGNMENT:
            if (g_TeamManagement.prevRosterView[port] != ROSTER_VIEW_DEFENSIVE_ALIGNMENT) {
                countElementDone(scene, port + 0x14, 0x14, &completeCount, &requiredCount);
            }
            break;
        }
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagementCursorEnterRoster(MenuScene* scene, s32 port) {
    teamManagement_startEnterRoster(scene, port);
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        makeCursorMovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
    }
}

static inline void teamManagementCursorEnterRosterAlt(MenuScene* scene, s32 port) {
    teamManagement_startEnterRosterInGame(scene, port);
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        makeCursorMovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
    }
}

static inline void teamManagementCursorToConfirm(MenuScene* scene, s32 port) {
    s8 previousSelection;
    s8 position;
    s32 player;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        if ((s8)g_TeamManagement.teamManagement_cursorPos[port] == 0) {
            previousSelection = g_TeamManagement.teamManagement_prevCursorPos[port] - 1;
            position = lineUpInfoStruct[port][previousSelection].fieldingPosition;
            switch (g_TeamManagement.rosterView[port]) {
            case ROSTER_VIEW_BATTING_ORDER:
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, previousSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, previousSelection + port * PLAYERS_PER_TEAM)->frame =
                    UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, previousSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                for (player = 0; player < PLAYERS_PER_TEAM; player++) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x64, player + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                }
                break;
            case ROSTER_VIEW_DEFENSIVE_ALIGNMENT:
                TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, position + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0xE6, position + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                for (player = 0; player < PLAYERS_PER_TEAM; player++) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x12E, player + port * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                }
                break;
            }
        }
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        makeCursorMovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
    }
}

static inline void teamManagementCursorToConfirmAlt(MenuScene* scene, s32 port) {
#if VERSION >= VERSION_JP // the demos have a function of their own for games
    s8 previousSelection;
    s8 position;
    s32 player;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        switch (g_TeamManagement.rosterView[port]) {
        case ROSTER_VIEW_BATTING_ORDER:
            previousSelection = g_TeamManagement.teamManagement_prevCursorPos[port] - 1;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x63, previousSelection)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, previousSelection)->frame = UI_FRAME(10);
            TEAM_MANAGEMENT_RECORD_C(scene, 0x51, previousSelection)->playMode = UI_PLAY_BACKWARD;
            for (player = 0; player < PLAYERS_PER_TEAM; player++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, player)->flags &= ~UI_FLAG_VISIBLE;
            }
            break;
        case ROSTER_VIEW_DEFENSIVE_ALIGNMENT:
            position = lineUpInfoStruct[port][g_TeamManagement.teamManagement_prevCursorPos[port] - 1].fieldingPosition;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x23, position)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, position)->playMode = UI_PLAY_BACKWARD;
            TEAM_MANAGEMENT_RECORD_C(scene, 0x11, position)->flags &= ~UI_FLAG_VISIBLE;
            for (player = 0; player < PLAYERS_PER_TEAM; player++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x35, player)->flags &= ~UI_FLAG_VISIBLE;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x75, player)->flags &= ~UI_FLAG_VISIBLE;
            }
            break;
        }
        TEAM_MANAGEMENT_RECORD(scene, 0xE)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0xE)->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
#else
    teamManagement_startCursorToConfirmInGame(scene, port);
#endif
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        makeCursorMovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
    }
}

static inline void teamManagement1PToCpuTeam(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        TEAM_MANAGEMENT_RECORD(scene, 0)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 1)->frame = UI_FRAME(30);
        TEAM_MANAGEMENT_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x18)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD(scene, 0x18)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x19)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0x19)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x12)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD(scene, 0x12)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x13)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, 0x13)->playMode = UI_PLAY_BACKWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        countElementDone(scene, 0, 0x1E, &completeCount, &requiredCount);
        countElementDone(scene, 1, 0x14, &completeCount, &requiredCount);
        countElementDone(scene, 0x12, 0x14, &completeCount, &requiredCount);
        countElementDone(scene, 0x13, 0xA, &completeCount, &requiredCount);
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagement1PToOwnTeam(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        TEAM_MANAGEMENT_RECORD(scene, 0)->frame = UI_FRAME(30);
        TEAM_MANAGEMENT_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD(scene, 1)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x18)->frame = 0;
        TEAM_MANAGEMENT_RECORD(scene, 0x18)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x19)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD(scene, 0x19)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x12)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, 0x12)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD(scene, 0x13)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD(scene, 0x13)->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        countElementDone(scene, 0, 0x14, &completeCount, &requiredCount);
        countElementDone(scene, 1, 0x1E, &completeCount, &requiredCount);
        countElementDone(scene, 0x12, 0xA, &completeCount, &requiredCount);
        countElementDone(scene, 0x13, 0x14, &completeCount, &requiredCount);
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagementWaitForOtherTeam(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = UI_FRAME(10);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_FORWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        countElementDone_80042D68(scene, port, 0x1E, &completeCount, &requiredCount);
        countElementDone_80042D68(scene, port + 0x12, 0x14, &completeCount, &requiredCount);
        if (completeCount == requiredCount) {
#if VERSION >= VERSION_JP // the demos leave the flag set
            g_TeamManagement.waitingForOtherTeam[port] = FALSE;
#endif
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
#if VERSION < VERSION_JP // the demos leave the screen here, for this team only
            if (g_TeamManagement.teamConfirmed[0] != 0 && g_TeamManagement.teamConfirmed[1] != 0) {
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_TM_EXIT);
            }
#endif
        }
    }
}

static inline void teamManagementCancelConfirm(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        TEAM_MANAGEMENT_RECORD(scene, port)->frame = UI_FRAME(30);
        TEAM_MANAGEMENT_RECORD(scene, port)->playMode = UI_PLAY_BACKWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->frame = 0;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x18, port)->playMode = UI_PLAY_FORWARD;
        TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->frame = UI_FRAME(20);
        TEAM_MANAGEMENT_RECORD_C(scene, 0x12, port)->playMode = UI_PLAY_BACKWARD;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        countElementDone(scene, port, 0x14, &completeCount, &requiredCount);
        countElementDone(scene, port + 0x12, 0xA, &completeCount, &requiredCount);
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagementExit(MenuScene* scene, s32 port) {
    s32 completeCount;
    s32 requiredCount;

    teamManagement_startExit(scene, port);
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        completeCount = 0;
        requiredCount = 0;
        if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
                countElementDone(scene, 0, 0, &completeCount, &requiredCount);
                countElementDone(scene, 1, 0, &completeCount, &requiredCount);
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                if (port != 0) {
                    countElementDone(scene, port, 0, &completeCount, &requiredCount);
                } else {
                    countElementDone(scene, port, 0x32, &completeCount, &requiredCount);
                }
#if VERSION >= VERSION_US
            } else if (UI_FRAME_NUMBER((u32)TEAM_MANAGEMENT_RECORD(scene, port)->frame) >= 0x1E) {
#else
            } else if (g_TeamManagement.waitingForOtherTeam[port] != 0) {
#endif
                countElementDone(scene, port, 0x32, &completeCount, &requiredCount);
            } else {
                countElementDone(scene, port, 0, &completeCount, &requiredCount);
            }
        }
        if (completeCount == requiredCount) {
            makeCursorMovable(port);
            gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
        }
    }
}

static inline void teamManagementCancelSwap(MenuScene* scene, s32 port) {
#if VERSION >= VERSION_JP // the demos also play back the marks of the character under the cursor
    s8 selection;
    s8 position;
#endif
    s8 previousSelection;
    s8 swapPosition;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
#if VERSION >= VERSION_JP // the demos also play back the marks of the character under the cursor
        selection = g_TeamManagement.teamManagement_cursorPos[port] - 1;
#endif
        previousSelection = g_TeamManagement.charSelectedToBeSwappedSlot[port];
        if (g_TeamManagement.rosterView[port] == ROSTER_VIEW_BATTING_ORDER) {
            if (previousSelection != CHAR_ID_NONE
#if VERSION >= VERSION_JP // the demos also play it back on the character the cursor is on
                && previousSelection != selection
#endif
            ) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, previousSelection + port * PLAYERS_PER_TEAM)->frame =
                    UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x1C, previousSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, previousSelection + port * PLAYERS_PER_TEAM)->frame =
                    UI_FRAME(10);
                TEAM_MANAGEMENT_RECORD_C(scene, 0x40, previousSelection + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
            }
        } else {
#if VERSION >= VERSION_JP // the demos also play back the marks of the character under the cursor
            position = lineUpInfoStruct[port][selection].fieldingPosition;
#endif
            swapPosition = lineUpInfoStruct[port][previousSelection].fieldingPosition;
            if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                if (previousSelection != CHAR_ID_NONE
#if VERSION >= VERSION_JP // the demos also play back the marks of the character under the cursor
                    && swapPosition != position
#endif
                ) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x10A, swapPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0xF8, swapPosition + port * PLAYERS_PER_TEAM)->playMode = UI_PLAY_BACKWARD;
                }
            } else {
                if (previousSelection != CHAR_ID_NONE
#if VERSION >= VERSION_JP // the demos also play back the marks of the character under the cursor
                    && swapPosition != position
#endif
                ) {
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x23, swapPosition)->playMode = UI_PLAY_BACKWARD;
                    TEAM_MANAGEMENT_RECORD_C(scene, 0x1A, swapPosition)->playMode = UI_PLAY_BACKWARD;
                }
            }
        }
        g_TeamManagement.charSelectedToBeSwappedSlot[port] = (u8)CHAR_ID_NONE;
        makeCursorUnmovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port])) {
        makeCursorMovable(port);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][port] = SET_UP_STEP_DONE;
    }
}

static inline void teamManagementShowScoutFlags(MenuScene* scene) {
    s32 flag;
    s32 player;
    BOOL playedFlag;
    s8 flags;

    playedFlag = FALSE;

    if (isAnimStepStart(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0])) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            flags = *(s8*)&g_Challenge.characters[inMemRoster[1][player].stats.CharID].scoutFlagsAchieved;
            for (flag = 0; flag < flags; flag++) {
                TEAM_MANAGEMENT_RECORD_C(scene, 0x16D, flag + player * SCOUT_FLAGS_PER_CHARACTER)->playMode = UI_PLAY_FORWARD;
                playedFlag = TRUE;
            }
        }
        if ((u8)playedFlag != 0) {
            if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                sndFXStartEx(SFX_SCOUT_FLAG, 0x7F, SOUND_PAN_CENTER, 0);
            } else {
                sndFXStartEx(SFX_SCOUT_FLAG_MENU, 0x7F, SOUND_PAN_CENTER, 0);
            }
        }
        makeCursorUnmovable(0);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0] = SET_UP_STEP_PLAYING;
    }
    if (isAnimStepPlaying(gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0])) {
        makeCursorMovable(0);
        gameSetUpStep.stepFlags[TEAM_MANAGEMENT_STEP_ROW][0] = SET_UP_STEP_DONE;
    }
}

void teamManagementGraphics_steadyState(void) {
    MenuScene* scene = (MenuScene*)currentDrawingItem;
    u8 port;
    s32 index;
    s32 player;

    for (index = 0; index < 2; index++) {
        port = gameSetUpStep.portCaptainSlot[index];

        switch (gameSetUpStep.currentCharacterSelectProcess[index]) {
        case CHAR_SELECT_PROCESS_TM_LOAD:
            if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                teamManagementLoad(scene, port);
            } else {
                teamManagementLoadAlt(scene, port);
            }
            break;
        case CHAR_SELECT_PROCESS_TM_START_RETURN_ENTRY:
            if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                break;
            }
            teamManagement_startReturnEntry(scene, port);
            teamManagementStep39(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_RETURN_TO_CSS:
            teamManagementReturnToCss(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_CHANGE_ROSTER_VIEW:
            if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                break;
            }
            teamManagementChangeRosterView(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_CURSOR_ENTER_ROSTER:
            if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                teamManagementCursorEnterRoster(scene, port);
            } else {
                teamManagementCursorEnterRosterAlt(scene, port);
            }
            break;
        case CHAR_SELECT_PROCESS_TM_CURSOR_TO_CONFIRM:
            if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
                teamManagementCursorToConfirm(scene, port);
            } else {
                teamManagementCursorToConfirmAlt(scene, port);
            }
            break;
        case CHAR_SELECT_PROCESS_TM_CURSOR_MOVE:
            teamManagement_updateCursorMove(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_1P_TO_CPU_TEAM:
            if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                break;
            }
            teamManagement1PToCpuTeam(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_1P_TO_OWN_TEAM:
            if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                break;
            }
            teamManagement1PToOwnTeam(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_WAIT_FOR_OTHER_TEAM:
            teamManagementWaitForOtherTeam(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_CANCEL_CONFIRM:
            teamManagementCancelConfirm(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_EXIT:
            teamManagementExit(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_CANCEL_SWAP:
            teamManagementCancelSwap(scene, port);
            break;
        case CHAR_SELECT_PROCESS_TM_SHOW_SCOUT_FLAGS:
            teamManagementShowScoutFlags(scene);
            break;
        case CHAR_SELECT_PROCESS_TM_SHOW_SCOUT_FLAG_PANEL:
            TEAM_MANAGEMENT_RECORD(scene, TEAM_RECORD(0x1D2))->flags |= UI_FLAG_VISIBLE;
            TEAM_MANAGEMENT_RECORD(scene, TEAM_RECORD(0x1D2))->playMode = UI_PLAY_FORWARD;
            gameSetUpStep.currentCharacterSelectProcess[0] = 0;
            break;
        }
        battingOrderProcessInputs(scene, port);
    }
    if (g_TeamManagement.removeSceneRequested != 0) {
        g_TeamManagement.removeSceneRequested = FALSE;
#if VERSION < VERSION_JP // the demos clear them, but nothing reads them
        lbl_803C3B10 = 0;
        lbl_803C3B14 = 0;
#endif
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}
