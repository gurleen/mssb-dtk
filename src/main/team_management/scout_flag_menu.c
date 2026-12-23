#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/team_management/scout_flag_menu.h"
#include "game/math/vec_math.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "game/challenge/challenge_state.h"
#include "main/text/text.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/team_management/orderchange.h"
#include "musyx/musyx.h"

static inline UIRecord* scoutRecord(MenuScene* scene, s32 slot) {
    return UI_RECORD(scene, slot);
}

static inline UIRecord* scoutGridRecord(MenuScene* scene, s32 col, s32 row, s32 slot) {
    return (UIRecord*)graphicsRelatedArray[scene->firstHandle + slot + col + row].object;
}

static inline UIRecord* scoutPlayerRecord(MenuScene* scene, s32 offset, s32 slot) {
    return UI_RECORD_AT(scene, slot, offset);
}

static inline void showScoutCaptain(MenuScene* scene, s32 slot) {
    scoutRecord(scene, slot)->flags |= UI_FLAG_VISIBLE;
    scoutRecord(scene, slot)->frame = UI_FRAME(Static_Stats_Tables.teamName[1] % 4);
}

static inline void scoutFlagMenuOpen(MenuScene* scene) {
    s32 player;
    s32 done;

    if (!g_TeamManagement.scoutFlagMenuStepStarted) {
        scoutRecord(scene, 0)->playMode = UI_PLAY_FORWARD;
        scoutRecord(scene, 1)->playMode = UI_PLAY_FORWARD;
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            scoutPlayerRecord(scene, player, 0x17)->playMode = UI_PLAY_FORWARD;
        }
        g_TeamManagement.scoutFlagMenuStepStarted = TRUE;
    }
    if (g_TeamManagement.scoutFlagMenuStepStarted) {
        done = 0;
        done += checkUIRecordReachedFrame(scene, 0, 10) != FALSE;
        if (done == 1) {
            g_TeamManagement.scoutFlagMenuStepStarted = FALSE;
            g_TeamManagement.scoutFlagMenuState = SCOUT_FLAG_MENU_STATE_SHOW_FLAGS;
        }
    }
}

static inline void scoutFlagMenuShowFlags(MenuScene* scene) {
    s32 player;
    s32 column;
    BOOL playedFlag;

    playedFlag = FALSE;
    if (!g_TeamManagement.scoutFlagMenuStepStarted) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            for (column = 0; column < g_TeamManagement.scoutFlagsAchieved[player]; column++) {
                playedFlag = TRUE;
                scoutGridRecord(scene, column, player * SCOUT_FLAGS_PER_CHARACTER, 32)->playMode = UI_PLAY_FORWARD;
            }
        }
        if ((u8)playedFlag != 0) {
            sndFXStartEx(SFX_SCOUT_FLAG, 0x7F, SOUND_PAN_CENTER, SND_STUDIO_DEFAULT);
        }
        g_TeamManagement.scoutFlagMenuStepStarted = TRUE;
    }
    if (g_TeamManagement.scoutFlagMenuStepStarted) {
        g_TeamManagement.scoutFlagMenuStepStarted = FALSE;
        g_TeamManagement.scoutFlagMenuState = SCOUT_FLAG_MENU_STATE_IDLE;
    }
}

static inline void scoutFlagMenuClose(MenuScene* scene) {
    s32 done;

    if (!g_TeamManagement.scoutFlagMenuStepStarted) {
        scoutRecord(scene, 0)->playMode = UI_PLAY_BACKWARD;
        g_TeamManagement.scoutFlagMenuStepStarted = TRUE;
    }
    if (g_TeamManagement.scoutFlagMenuStepStarted) {
        done = 0;
        done += stopUIRecordAtFrame(scene, 0, 0) != FALSE;
        if (done == 1) {
            g_TeamManagement.scoutFlagMenuRemoveRequested = TRUE;
            g_TeamManagement.scoutFlagMenuStepStarted = FALSE;
            g_TeamManagement.scoutFlagMenuState = SCOUT_FLAG_MENU_STATE_IDLE;
        }
    }
}

void scoutFlagMenu_update(void) {
    MenuScene* scene = (MenuScene*)currentDrawingItem;

    switch (g_TeamManagement.scoutFlagMenuState) {
    case SCOUT_FLAG_MENU_STATE_OPEN:
        scoutFlagMenuOpen(scene);
        break;
    case SCOUT_FLAG_MENU_STATE_SHOW_FLAGS:
        scoutFlagMenuShowFlags(scene);
        break;
    case SCOUT_FLAG_MENU_STATE_CLOSE:
        scoutFlagMenuClose(scene);
        break;
    }

    if (g_TeamManagement.scoutFlagMenuRemoveRequested) {
        g_TeamManagement.scoutFlagMenuRemoveRequested = FALSE;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

void scoutFlagMenu(void) {
    MenuScene* scene;
    s32 i;
    s32 j;

    addGraphicsElementToScene((DrawingSceneStruct*)(scene = (MenuScene*)currentDrawingItem), scoutFlagMenuUIRecords);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_TeamManagement.scoutFlagsRequired[i] =
            g_Challenge.characters[inMemRoster[1][i].stats.CharID].scoutFlagPointer->flagsRequired[g_Challenge.difficulty][g_Challenge.captain];
        g_TeamManagement.scoutFlagsAchieved[i] =
            g_Challenge.characters[inMemRoster[1][i].stats.CharID].scoutFlagsAchieved;

        for (j = 0; j < SCOUT_FLAGS_PER_CHARACTER; j++) {
            if (j < g_TeamManagement.scoutFlagsRequired[i] &&
                g_TeamManagement.scoutFlagsRequired[i] - g_TeamManagement.scoutFlagsAchieved[i] > j) {
                scoutGridRecord(scene, j, i * SCOUT_FLAGS_PER_CHARACTER, 32)->frame = 0;
            } else if (j >= g_TeamManagement.scoutFlagsRequired[i]) {
                scoutGridRecord(scene, j, i * SCOUT_FLAGS_PER_CHARACTER, 32)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
        scoutPlayerRecord(scene, i, 5)->frame = UI_FRAME(i);
        overrideUIPartTexture(scene, i + 0xE, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[1][i].stats.CharID);
    }

    scoutRecord(scene, 4)->frame = UI_FRAME(5);
#if VERSION >= VERSION_JP // the demos have no special case for Bowser Jr.
    if ((s32)g_Challenge.opponentCaptainCharID == CHAR_ID_BOWSERJR) {
        if (g_d_GameSettings.home_AwaySetting ^ 1) {
            showScoutCaptain(scene, 2);
        } else {
            showScoutCaptain(scene, 3);
        }
    } else
#endif
    if (g_d_GameSettings.home_AwaySetting) {
        showScoutCaptain(scene, 2);
    } else {
        showScoutCaptain(scene, 3);
    }
    currentDrawingItem->func = scoutFlagMenu_update;
}
