#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/team_management/team_management_load.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/team_management_screens.h"
#include "game/math/vec_math.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/rel_loader.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "game/challenge/challenge_state.h"
#include "main/text/text.h"
#include "main/team_management/team_management.h"
#include "main/team_management/orderchange.h"
#include "main/challenge/unlocks.h"
#include "musyx/musyx.h"


// The scene's records are graphicsRelatedArray[firstHandle + k].
// Record `n` of a block of records starting at `base`.
#define RECORD_AT(base, n) ((UIRecord*)graphicsRelatedArray[(base) + ((MenuScene*)scene)->firstHandle + (n)].object)
// Record `n` of the row that starts at `rowStart` in a block of records starting at `base`.
#define GRID_RECORD(base, n, rowStart) ((UIRecord*)graphicsRelatedArray[(base) + ((MenuScene*)scene)->firstHandle + (n) + (rowStart)].object)

static inline s32 playerNumberFrame(s8 port) {
    BOOL vsCpu = g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0;

    if (vsCpu) {
        return (Static_Stats_Tables.playerNumberByPort[port] == -1) ? ((port != 0) ? 5 : 4)
                                                                   : Static_Stats_Tables.playerNumberByPort[port] + 4;
    }
    return Static_Stats_Tables.playerNumberByPort[port];
}

#if VERSION >= VERSION_JP // the demos have no helpers for this
static inline u8 isStarred(s32 team, s32 i) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return g_Challenge.charIsSuperstar[inMemRoster[team][i].stats.CharID];
    }
    return Static_Stats_Tables.charIsStarred[team][i];
}

static inline u8 isSecondTeamPanel(s8 team) {
    if (g_d_GameSettings.home_AwaySetting != 0) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE &&
            (int)g_Challenge.opponentCaptainCharID == CHAR_ID_BOWSERJR) {
            if (team != 0) {
                return TRUE;
            }
            return FALSE;
        }
        // Dead repeat of the test above: the game evaluates this compare twice.
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE &&
            (int)g_Challenge.opponentCaptainCharID == CHAR_ID_BOWSERJR) {
            if (team != 0) {
                return TRUE;
            }
            return TRUE;
        }
        if (team == 0) {
            return TRUE;
        }
        return FALSE;
    }
    if (team != 0) {
        return TRUE;
    }
    return FALSE;
}

// Challenge mode counterpart of teamManagementGraphics_fieldingAlignmentInfo:
// only the player's own team (0) is shown.
static inline void challengeFieldingAlignmentInfo(DrawingSceneStruct* scene) {
    s32 i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        s8 lineupSlot = lineUpInfoStruct[0][i].fieldingPosition;

        overrideUIPartTexture(scene, 0x10A + lineupSlot, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[0][i].stats.CharID);
        RECORD_AT(0xE6, i)->flags &= ~UI_FLAG_VISIBLE;

        if (isStarred(0, i)) {
            RECORD_AT(0x140, lineupSlot)->playMode = UI_PLAY_FORWARD;
            RECORD_AT(0x152, lineupSlot)->flags |= UI_FLAG_VISIBLE;
            RECORD_AT(0x152, lineupSlot)->frame = 0;
            RECORD_AT(0x152, lineupSlot)->playMode = UI_PLAY_FORWARD;
        } else {
            RECORD_AT(0x152, lineupSlot)->flags &= ~UI_FLAG_VISIBLE;
        }

        RECORD_AT(0x12E, i)->flags &= ~UI_FLAG_VISIBLE;
        RECORD_AT(0xF8, i)->elementIndex = Static_Stats_Tables.playerNumberByPort[0] + 0x1E;
    }
}
#else
// Shows the name panel of `team` at record `shown`, and hides the other one.
static inline void showTeamPanel(MenuScene* scene, s32 shown, s32 hidden, s8 team) {
    UI_RECORD(scene, hidden)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, hidden + 3)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, shown)->frame = UI_FRAME(Static_Stats_Tables.teamName[team] % 4);
    UI_RECORD(scene, shown + 3)->frame = UI_FRAME(Static_Stats_Tables.teamName[team] % 4);
}
#endif

#if VERSION >= VERSION_JP
void teamManagementGraphics_initialLoad(void) {
    DrawingSceneStruct* scene = currentDrawingItem;
    s8 playerWho;
    s32 i;
    s32 frame;

    g_TeamManagement.removeSceneRequested = FALSE;
    playerWho = g_TeamManagement.playerWhoPaused;

    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        addGraphicsElementToScene(scene, teamManagementUIRecords);
        frame = Static_Stats_Tables.playerNumberByPort[0];
        UI_RECORD((MenuScene*)scene, 16)->frame = UI_FRAME(frame);

        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            frame = (s8)(Static_Stats_Tables.playerNumberByPort[0] == 0) + 4;
            UI_RECORD((MenuScene*)scene, 17)->frame = UI_FRAME(frame);
        } else {
            frame = playerNumberFrame(1);
            UI_RECORD((MenuScene*)scene, 17)->frame = UI_FRAME(frame);
        }

        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                RECORD_AT(0x164, i)->flags &= ~UI_FLAG_VISIBLE;
            }
            UI_RECORD((MenuScene*)scene, TEAM_RECORD(0x1D2))->flags &= ~UI_FLAG_VISIBLE;
            teamManagementGraphics_battingOrderInfo((MenuScene*)scene);
            teamManagementGraphics_fieldingAlignmentInfo((MenuScene*)scene);
        } else {
            UI_RECORD((MenuScene*)scene, TEAM_RECORD(0x1D2))->flags &= ~UI_FLAG_VISIBLE;
            teamManagementGraphics_challengeInfo((MenuScene*)scene);

            challengeFieldingAlignmentInfo(scene);
        }

        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            UI_RECORD((MenuScene*)scene, 23)->flags &= ~UI_FLAG_VISIBLE;
        }
    } else {
        addGraphicsElementToScene(scene, teamManagementInGameUIRecords);

        if (isSecondTeamPanel(playerWho)) {
            UI_RECORD((MenuScene*)scene, 6)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD((MenuScene*)scene, 9)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD((MenuScene*)scene, 7)->frame = UI_FRAME(Static_Stats_Tables.teamName[playerWho] % 4);
            UI_RECORD((MenuScene*)scene, 10)->frame = UI_FRAME(Static_Stats_Tables.teamName[playerWho] % 4);
        } else {
            UI_RECORD((MenuScene*)scene, 7)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD((MenuScene*)scene, 10)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD((MenuScene*)scene, 6)->frame = UI_FRAME(Static_Stats_Tables.teamName[playerWho] % 4);
            UI_RECORD((MenuScene*)scene, 9)->frame = UI_FRAME(Static_Stats_Tables.teamName[playerWho] % 4);
        }

        UI_RECORD((MenuScene*)scene, 12)->frame = UI_FRAME(playerNumberFrame(playerWho));
        UI_RECORD((MenuScene*)scene, 2)->frame = UI_FRAME(20);
        UI_RECORD((MenuScene*)scene, 2)->playMode = UI_PLAY_STOP;
        UI_RECORD((MenuScene*)scene, 4)->frame = UI_FRAME(20);
        UI_RECORD((MenuScene*)scene, 5)->frame = UI_FRAME(24);
        UI_RECORD((MenuScene*)scene, 4)->playMode = UI_PLAY_STOP;
        UI_RECORD((MenuScene*)scene, 5)->playMode = UI_PLAY_STOP;
        UI_RECORD((MenuScene*)scene, 8)->frame = UI_FRAME(10);
        UI_RECORD((MenuScene*)scene, 8)->playMode = UI_PLAY_STOP;

        if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_BATTER_SWAP) {
            UI_RECORD((MenuScene*)scene, 80)->elementIndex = 0x28;
            UI_RECORD((MenuScene*)scene, 1)->elementIndex = 0x47;
            UI_RECORD((MenuScene*)scene, 1)->frame = UI_FRAME(20);
            UI_RECORD((MenuScene*)scene, 1)->playMode = UI_PLAY_STOP;
        }

        teamManagementGraphics_battingOrderScreen((MenuScene*)scene);
        teamManagementGraphics_fieldingAlignmentScreen((MenuScene*)scene);
    }

    currentDrawingItem->func = teamManagementGraphics_steadyState;
}
#else // the demos do all the work in this one function
void teamManagementGraphics_initialLoad(void) {
    DrawingSceneStruct* scene = currentDrawingItem;
    s8 playerWho;
    s32 position;
    s8 lineupSlot;
    u8 requiredFlags;
    s32 player;
    s32 a;
    s32 frame;
    s32 i;

    g_TeamManagement.removeSceneRequested = FALSE;
    playerWho = g_TeamManagement.playerWhoPaused;

    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME) {
        addGraphicsElementToScene(scene, teamManagementUIRecords);
        frame = Static_Stats_Tables.playerNumberByPort[0];
        UI_RECORD((MenuScene*)scene, 16)->frame = UI_FRAME(frame);

        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            frame = (s8)(Static_Stats_Tables.playerNumberByPort[0] == 0) + 4;
            UI_RECORD((MenuScene*)scene, 17)->frame = UI_FRAME(frame);
        } else {
            frame = playerNumberFrame(1);
            UI_RECORD((MenuScene*)scene, 17)->frame = UI_FRAME(frame);
        }

        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                RECORD_AT(0x164, i)->flags &= ~UI_FLAG_VISIBLE;
            }
            UI_RECORD((MenuScene*)scene, TEAM_RECORD(0x1D2))->flags &= ~UI_FLAG_VISIBLE;
            for (i = 0; i < TEAMS_PER_GAME; i++) {
                for (a = 0; a < PLAYERS_PER_TEAM; a++) {
                    overrideUIPartTexture(scene, 0x40 + a + i * PLAYERS_PER_TEAM, 1, 0x82, inMemRoster[i][a].stats.CharID);
                    GRID_RECORD(0x2E, a, i * PLAYERS_PER_TEAM)->frame = UI_FRAME(a);
                    GRID_RECORD(0xD0, a, i * PLAYERS_PER_TEAM)->frame = UI_FRAME(inMemRoster[i][a].stats.CharacterClass);
                    GRID_RECORD(0xAC, a, i * PLAYERS_PER_TEAM)->frame =
                        UI_FRAME(inMemRoster[i][a].stats.BattingStance + inMemRoster[i][a].stats.FieldingArm * 2);

                    if (Static_Stats_Tables.charIsStarred[i][a]) {
                        GRID_RECORD(0x76, a, i * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                        GRID_RECORD(0x76, a, i * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                        GRID_RECORD(0x88, a, i * PLAYERS_PER_TEAM)->flags |= UI_FLAG_VISIBLE;
                        GRID_RECORD(0x88, a, i * PLAYERS_PER_TEAM)->frame = 0;
                        GRID_RECORD(0x88, a, i * PLAYERS_PER_TEAM)->playMode = UI_PLAY_FORWARD;
                    } else {
                        GRID_RECORD(0x76, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                        GRID_RECORD(0x88, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    }

                    GRID_RECORD(0x64, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                }

                RECORD_AT(8, i)->frame = UI_FRAME(Static_Stats_Tables.teamName[i]);
                RECORD_AT(0xC, i)->frame = UI_FRAME(Static_Stats_Tables.teamName[i]);
            }
            for (i = 0; i < TEAMS_PER_GAME; i++) {
                for (a = 0; a < PLAYERS_PER_TEAM; a++) {
                    lineupSlot = lineUpInfoStruct[i][a].fieldingPosition;
                    overrideUIPartTexture(scene, 0x10A + lineupSlot + i * PLAYERS_PER_TEAM, 1, 0x82,
                                          inMemRoster[i][a].stats.CharID);
                    GRID_RECORD(0xE6, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    GRID_RECORD(0x152, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                    GRID_RECORD(0x12E, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;

                    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && i != 0) {
                        GRID_RECORD(0xF8, a, i * PLAYERS_PER_TEAM)->elementIndex = (s8)(Static_Stats_Tables.playerNumberByPort[0] == 0) + 0x1D;
                    } else {
                        GRID_RECORD(0xF8, a, i * PLAYERS_PER_TEAM)->elementIndex = Static_Stats_Tables.playerNumberByPort[i] + 0x1D;
                    }
                }
            }
        } else {
            UI_RECORD((MenuScene*)scene, TEAM_RECORD(0x1D2))->flags &= ~UI_FLAG_VISIBLE;
            for (i = 0; i < TEAMS_PER_GAME; i++) {
                for (a = 0; a < PLAYERS_PER_TEAM; a++) {
                    overrideUIPartTexture(scene, 0x40 + a + i * PLAYERS_PER_TEAM, 1, 0x82, inMemRoster[i][a].stats.CharID);
                    GRID_RECORD(0x2E, a, i * PLAYERS_PER_TEAM)->frame = UI_FRAME(a);
                    if (i == 0) {
                        RECORD_AT(0xD0, a)->frame = UI_FRAME(inMemRoster[0][a].stats.CharacterClass);
                        RECORD_AT(0xAC, a)->frame =
                            UI_FRAME(inMemRoster[0][a].stats.BattingStance + inMemRoster[0][a].stats.FieldingArm * 2);
                        RECORD_AT(0x88, a)->flags &= ~UI_FLAG_VISIBLE;
                        RECORD_AT(0x64, a)->flags &= ~UI_FLAG_VISIBLE;
                        if (superstarUnlocked[inMemRoster[i][a].stats.CharID]) {
                            RECORD_AT(0x76, a)->flags |= UI_FLAG_VISIBLE;
                            RECORD_AT(0x76, a)->playMode = UI_PLAY_FORWARD;
                            RECORD_AT(0x88, a)->flags |= UI_FLAG_VISIBLE;
                            RECORD_AT(0x88, a)->frame = 0;
                            RECORD_AT(0x88, a)->playMode = UI_PLAY_FORWARD;
                        }
                    } else {
                        s32 flag;

                        GRID_RECORD(0xD0, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                        GRID_RECORD(0xAC, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                        GRID_RECORD(0x88, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;
                        if (superstarUnlocked[inMemRoster[i][a].stats.CharID]) {
                            RECORD_AT(0x140, lineUpInfoStruct[0][a].fieldingPosition)->flags |= UI_FLAG_VISIBLE;
                            RECORD_AT(0x140, lineUpInfoStruct[0][a].fieldingPosition)->playMode = UI_PLAY_FORWARD;
                            RECORD_AT(0x152, lineUpInfoStruct[0][a].fieldingPosition)->flags |= UI_FLAG_VISIBLE;
                            RECORD_AT(0x152, lineUpInfoStruct[0][a].fieldingPosition)->frame = 0;
                            RECORD_AT(0x152, lineUpInfoStruct[0][a].fieldingPosition)->playMode = UI_PLAY_FORWARD;
                        }
                        GRID_RECORD(0x64, a, i * PLAYERS_PER_TEAM)->flags &= ~UI_FLAG_VISIBLE;

                        requiredFlags = g_Challenge.characters[inMemRoster[1][a].stats.CharID].scoutFlagPointer->flagsRequired[g_Challenge.difficulty][g_Challenge.captain];
                        for (flag = 0; flag < SCOUT_FLAGS_PER_CHARACTER; flag++) {
                            if (flag < requiredFlags) {
                                GRID_RECORD(0x16D, flag, a * SCOUT_FLAGS_PER_CHARACTER)->frame = 0;
                                GRID_RECORD(0x16D, flag, a * SCOUT_FLAGS_PER_CHARACTER)->playMode = UI_PLAY_STOP;
                            } else if (flag >= requiredFlags) {
                                GRID_RECORD(0x16D, flag, a * SCOUT_FLAGS_PER_CHARACTER)->flags &= ~UI_FLAG_VISIBLE;
                            }
                        }
                    }
                }
                RECORD_AT(8, i)->frame = UI_FRAME(Static_Stats_Tables.teamName[i]);
                RECORD_AT(0xC, i)->frame = UI_FRAME(Static_Stats_Tables.teamName[i]);
            }

            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                lineupSlot = lineUpInfoStruct[0][i].fieldingPosition;
                overrideUIPartTexture(scene, 0x10A + lineupSlot, 1, 0x82, inMemRoster[0][i].stats.CharID);
                RECORD_AT(0xE6, i)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0x152, i)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0x12E, i)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0xF8, i)->elementIndex = Static_Stats_Tables.playerNumberByPort[0] + 0x1D;
            }
        }

        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            UI_RECORD((MenuScene*)scene, 23)->flags &= ~UI_FLAG_VISIBLE;
        }
    } else {
        addGraphicsElementToScene(scene, teamManagementInGameUIRecords);

        if (g_d_GameSettings.home_AwaySetting != 0) {
            if (playerWho == 0) {
                showTeamPanel((MenuScene*)scene, 7, 6, playerWho);
            } else {
                showTeamPanel((MenuScene*)scene, 6, 7, playerWho);
            }
        } else if (playerWho != 0) {
            showTeamPanel((MenuScene*)scene, 7, 6, playerWho);
        } else {
            showTeamPanel((MenuScene*)scene, 6, 7, playerWho);
        }

        UI_RECORD((MenuScene*)scene, 12)->frame = UI_FRAME(playerNumberFrame(playerWho));
        UI_RECORD((MenuScene*)scene, 2)->frame = UI_FRAME(20);
        UI_RECORD((MenuScene*)scene, 2)->playMode = UI_PLAY_STOP;
        UI_RECORD((MenuScene*)scene, 4)->frame = UI_FRAME(20);
        UI_RECORD((MenuScene*)scene, 5)->frame = UI_FRAME(24);
        UI_RECORD((MenuScene*)scene, 4)->playMode = UI_PLAY_STOP;
        UI_RECORD((MenuScene*)scene, 5)->playMode = UI_PLAY_STOP;
        UI_RECORD((MenuScene*)scene, 8)->frame = UI_FRAME(10);
        UI_RECORD((MenuScene*)scene, 8)->playMode = UI_PLAY_STOP;

        if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_BATTER_SWAP) {
            UI_RECORD((MenuScene*)scene, 80)->elementIndex = 0x27;
            UI_RECORD((MenuScene*)scene, 1)->elementIndex = 0x46;
            UI_RECORD((MenuScene*)scene, 1)->frame = UI_FRAME(20);
            UI_RECORD((MenuScene*)scene, 1)->playMode = UI_PLAY_STOP;
        }

        for (a = 0; a < PLAYERS_PER_TEAM; a++) {
            RECORD_AT(0x5A, a)->frame = UI_FRAME(a);
            RECORD_AT(0x6C, a)->flags &= ~UI_FLAG_VISIBLE;
            RECORD_AT(0x7E, a)->flags &= ~UI_FLAG_VISIBLE;
            RECORD_AT(0xD0, a)->flags &= ~UI_FLAG_VISIBLE;
            RECORD_AT(0xE2, a)->flags &= ~UI_FLAG_VISIBLE;

            if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_BATTER_SWAP) {
                overrideUIPartTexture(scene, 0x63 + a, 1, 0x82, inMemRoster[playerWho][a].stats.CharID);
                RECORD_AT(0xAB, a)->frame = UI_FRAME(inMemRoster[playerWho][a].stats.CharacterClass);
                RECORD_AT(0x99, a)->frame =
                    UI_FRAME(inMemRoster[playerWho][a].stats.BattingStance + inMemRoster[playerWho][a].stats.FieldingArm * 2);
                RECORD_AT(0x136, a)->flags &= ~UI_FLAG_VISIBLE;
            } else if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_FIELDER_SWAP) {
                overrideUIPartTexture(scene, 0x63 + a, 1, 0x82, inMemRoster[playerWho][a].stats.CharID);
                RECORD_AT(0xAB, a)->frame = UI_FRAME(inMemRoster[playerWho][a].stats.CharacterClass);
                RECORD_AT(0x99, a)->frame =
                    UI_FRAME(inMemRoster[playerWho][a].stats.BattingStance + inMemRoster[playerWho][a].stats.FieldingArm * 2);
                RECORD_AT(0x136, a)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                s32 remainingFlags;
                s32 flag;

                overrideUIPartTexture(scene, 0x63 + a, 1, 0x82, inMemRoster[1][a].stats.CharID);
                requiredFlags = g_Challenge.characters[inMemRoster[1][a].stats.CharID].scoutFlagPointer->flagsRequired[g_Challenge.difficulty][g_Challenge.captain];
                remainingFlags = requiredFlags - g_Challenge.characters[inMemRoster[1][a].stats.CharID].scoutFlagsAchieved;
                for (flag = 0; flag < SCOUT_FLAGS_PER_CHARACTER; flag++) {
                    if (flag < requiredFlags && remainingFlags > flag) {
                        GRID_RECORD(0x13F, flag, a * SCOUT_FLAGS_PER_CHARACTER)->frame = 0;
                    } else if (flag < requiredFlags) {
                        GRID_RECORD(0x13F, flag, a * SCOUT_FLAGS_PER_CHARACTER)->playMode = UI_PLAY_FORWARD;
                        if (g_d_GameSettings.activeRel == ACTIVE_REL_GAME) {
                            sndFXStartEx(SFX_SCOUT_FLAG, 0x7F, SOUND_PAN_CENTER, 0);
                        } else {
                            sndFXStartEx(SFX_SCOUT_FLAG_MENU, 0x7F, SOUND_PAN_CENTER, 0);
                        }
                    } else if (flag >= requiredFlags) {
                        GRID_RECORD(0x13F, flag, a * SCOUT_FLAGS_PER_CHARACTER)->flags &= ~UI_FLAG_VISIBLE;
                    }
                }
                RECORD_AT(0xAB, a)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0x99, a)->flags &= ~UI_FLAG_VISIBLE;
            }

            if (Static_Stats_Tables.charIsStarred[playerWho][a]) {
                if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_BATTER_SWAP) {
                    RECORD_AT(0xE2, a)->flags |= UI_FLAG_VISIBLE;
                    RECORD_AT(0xE2, a)->playMode = UI_PLAY_FORWARD;
                    RECORD_AT(0xEB, a)->flags |= UI_FLAG_VISIBLE;
                    RECORD_AT(0xEB, a)->frame = 0;
                    RECORD_AT(0xEB, a)->playMode = UI_PLAY_FORWARD;
                } else {
                    RECORD_AT(0x7E, a)->flags |= UI_FLAG_VISIBLE;
                    RECORD_AT(0x7E, a)->playMode = UI_PLAY_FORWARD;
                    RECORD_AT(0x87, a)->flags |= UI_FLAG_VISIBLE;
                    RECORD_AT(0x87, a)->frame = 0;
                    RECORD_AT(0x87, a)->playMode = UI_PLAY_FORWARD;
                }
            } else if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_BATTER_SWAP) {
                RECORD_AT(0xE2, a)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0xEB, a)->flags &= ~UI_FLAG_VISIBLE;
            } else {
                RECORD_AT(0x7E, a)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0x87, a)->flags &= ~UI_FLAG_VISIBLE;
            }

            RECORD_AT(0x75, a)->flags &= ~UI_FLAG_VISIBLE;
        }
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            if (g_TeamManagement.teamMenuType[playerWho] == TEAM_MENU_TYPE_SCOUT_FLAGS) {
                continue;
            }

            position = lineUpInfoStruct[playerWho][player].fieldingPosition;
            overrideUIPartTexture(scene, 0x23 + position, 1, 0x82, inMemRoster[playerWho][player].stats.CharID);
            RECORD_AT(0x11, player)->flags &= ~UI_FLAG_VISIBLE;

            // BUG: reads the stars of team 0 for both teams, and hides marks of the batting order for the others.
            if (Static_Stats_Tables.charIsStarred[0][player]) {
                RECORD_AT(0x3E, position)->flags |= UI_FLAG_VISIBLE;
                RECORD_AT(0x3E, position)->playMode = UI_PLAY_FORWARD;
                RECORD_AT(0x47, position)->flags |= UI_FLAG_VISIBLE;
                RECORD_AT(0x47, position)->frame = 0;
                RECORD_AT(0x47, position)->playMode = UI_PLAY_FORWARD;
            } else {
                RECORD_AT(0x7E, player)->flags &= ~UI_FLAG_VISIBLE;
                RECORD_AT(0x87, player)->flags &= ~UI_FLAG_VISIBLE;
            }

            RECORD_AT(0x35, player)->flags &= ~UI_FLAG_VISIBLE;
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && playerWho != 0) {
                RECORD_AT(0x1A, player)->elementIndex = (s8)(Static_Stats_Tables.playerNumberByPort[0] == 0) + 0x1D;
            } else {
                RECORD_AT(0x1A, player)->elementIndex = Static_Stats_Tables.playerNumberByPort[playerWho] + 0x1D;
            }
        }
    }

    currentDrawingItem->func = teamManagementGraphics_steadyState;
}
#endif
