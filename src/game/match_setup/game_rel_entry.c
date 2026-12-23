#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "game/match_setup/game_rel_entry.h"
#include "Dolphin/stl.h"
#include "game/math/vec_math.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/main.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#define REP_HEADER_DATA_FN getRepHeaderData_gameRelEntry
#include "header_rep_data.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/shadow_map.h"
#include "game/animation/scene_effects.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/match_loading.h"
#include "main/file/assets.h"
#include "main/team_management/team_management.h"


MatchFileDescriptor rosterFileDescriptorGame = {ASSET_DATA_CHARACTER_STATS_AND_LINEUPS};

char unusedBallparkNames[12][22] = {
    "Yokohama Stadium    ",
    "Tokyo Dome          ",
    "Nagoya Dome         ",
    "Kousien Stadium     ",
    "Hirosima Stadium    ",
    "Jingu Stadium       ",
    "Green Stadium Kobe  ",
    "Osaka Dome          ",
    "Seibu Dome          ",
    "Fukuoka Dome        ",
    "Chiba Marine Stadium",
    "Sapporo Dome        ",
};

s32 uiPassSizes[0x2E] = {
    0x00001040, 0x00000000, 0x00000000, 0x00001880,
    0x00001C40, 0x000065A0, 0x00006B20, 0x00002E40,
    0x00000000, 0x00000FA0, 0x00000000, 0x00000000,
    0x00000000, 0x00000940, 0x00001000, 0x00000560,
    0x00000BE0, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000,
};

// Modes of debugStadiumPicker. Mode 2 has no body and stays a number.
typedef enum _DEBUG_PICKER_MODE {
    DEBUG_PICKER_MODE_CLOSED = 0,
    DEBUG_PICKER_MODE_MENU = 1,
    DEBUG_PICKER_MODE_STADIUM = 3,
    DEBUG_PICKER_MODE_START_EXHIBITION = 4,
} DEBUG_PICKER_MODE;

// Menu rows in DEBUG_PICKER_MODE_MENU.
typedef enum _DEBUG_PICKER_STEP {
    DEBUG_PICKER_STEP_EXHIBITION = 0,
    DEBUG_PICKER_STEP_PRACTICE = 1,
} DEBUG_PICKER_STEP;

// Steps of debugLoadRosters.
typedef enum _DEBUG_ROSTER_LOAD_STATE {
    DEBUG_ROSTER_LOAD_STATE_READ_FILE = 0,
    DEBUG_ROSTER_LOAD_STATE_WAIT_FOR_FILE = 1,
    DEBUG_ROSTER_LOAD_STATE_COPY_ROSTERS = 2,
    DEBUG_ROSTER_LOAD_STATE_BUILD_LINEUPS = 3,
} DEBUG_ROSTER_LOAD_STATE;

static struct {
    E(u8, DEBUG_ROSTER_LOAD_STATE) state;
    E(u8, DEBUG_PICKER_STEP) step;
    E(u8, P2_CPU_CODE) cursor;
    E(u8, DEBUG_PICKER_MODE) mode;
    u8 _04[4];
} g_debugStadiumPicker;
static void* rosterFile[3];
static u32 lbl_3_bss_0;


void _prolog(void) {
    insertSceneTask(initMatchSettingsAndStartLoad, 1);
    sceneFx_queueClearPaused();
#if VERSION < VERSION_JP // the demos only go back to the menus after a match that was quit; this clears the note of it
    setReturnToMenuAfterMatch(0);
#endif
    rebalanceUIPassSizes(uiPassSizes, &uiPassSizes[ARRAY_COUNT(uiPassSizes) / 2]);
    setSpriteLayerSizes(&uiPassSizes[ARRAY_COUNT(uiPassSizes) / 2]);
    resetEffectState();
}

void _epilog(void) {
    g_d_GameSettings.matchUnloaded = 0;
    setShadowCopyCallback(NULL);
    sceneFx_clearAnimEventHooks();
}

void debugStadiumPicker(void) {
    if (g_debugStadiumPicker.mode == DEBUG_PICKER_MODE_CLOSED) {
        E(u16, INPUT_BUTTON) buttons = ((u16*)&g_PadInput)[2];

        if ((buttons & INPUT_BUTTON_UP) && g_debugStadiumPicker.step != 0) {
            g_debugStadiumPicker.step--;
        }
        if ((buttons & INPUT_BUTTON_DOWN) && g_debugStadiumPicker.step < 1) {
            g_debugStadiumPicker.step++;
        }
        if (buttons & INPUT_BUTTON_A) {
            g_debugStadiumPicker.mode = DEBUG_PICKER_MODE_MENU;
        }
        return;
    }
    if (g_debugStadiumPicker.mode == DEBUG_PICKER_MODE_MENU && g_debugStadiumPicker.step == DEBUG_PICKER_STEP_EXHIBITION) {
        E(u16, INPUT_BUTTON) buttons = ((u16*)&g_PadInput)[2];

        if ((buttons & INPUT_BUTTON_UP) && g_debugStadiumPicker.cursor != P2_CPU_CODE_1_PLAYER_GAME) {
            g_debugStadiumPicker.cursor--;
        }
        if ((buttons & INPUT_BUTTON_DOWN) && g_debugStadiumPicker.cursor < P2_CPU_CODE_CPU_VS_1_PLAYER) {
            g_debugStadiumPicker.cursor++;
        }
        if (buttons & INPUT_BUTTON_A) {
            g_debugStadiumPicker.mode = DEBUG_PICKER_MODE_STADIUM;
        }
        if (buttons & INPUT_BUTTON_B) {
            g_debugStadiumPicker.mode = DEBUG_PICKER_MODE_CLOSED;
        }
        return;
    }
    if (g_debugStadiumPicker.mode == DEBUG_PICKER_MODE_MENU && g_debugStadiumPicker.step == DEBUG_PICKER_STEP_PRACTICE) {
        g_d_GameSettings.GameModeSelected = GAME_TYPE_PRACTICE;
        currentDrawingItem->func = debugLoadRosters;
        return;
    }
    if (g_debugStadiumPicker.mode == 2) {
        return;
    }
    if (g_debugStadiumPicker.mode == DEBUG_PICKER_MODE_STADIUM) {
        E(u16, INPUT_BUTTON) buttons = ((u16*)&g_PadInput)[2];

        if ((buttons & INPUT_BUTTON_LEFT) && g_d_GameSettings.StadiumID != STADIUM_ID_MARIO_STADIUM) {
            g_d_GameSettings.StadiumID--;
        }
        if ((buttons & INPUT_BUTTON_RIGHT) && g_d_GameSettings.StadiumID < 10) {
            g_d_GameSettings.StadiumID++;
        }
        if (buttons & INPUT_BUTTON_A) {
            g_debugStadiumPicker.mode = DEBUG_PICKER_MODE_START_EXHIBITION;
        }
        if (buttons & INPUT_BUTTON_B) {
            g_debugStadiumPicker.mode = DEBUG_PICKER_MODE_MENU;
        }
        return;
    }
    if (g_debugStadiumPicker.mode == DEBUG_PICKER_MODE_START_EXHIBITION) {
        g_d_GameSettings.GameModeSelected = GAME_TYPE_EXHIBITION_GAME;
        g_d_GameSettings.p2_CPU_match_code = g_debugStadiumPicker.cursor;
        currentDrawingItem->func = debugLoadRosters;
    }
}

void debugLoadRosters(void) {
    u8* lineup;
    int i;
    int slot;
    int team;
    int teams[TEAMS_PER_GAME];

    teams[0] = g_d_GameSettings.challengeCaptains[0];
    teams[1] = g_d_GameSettings.challengeCaptains[1];

    switch (g_debugStadiumPicker.state) {
    case DEBUG_ROSTER_LOAD_STATE_READ_FILE:
        rosterFile[0] = ARAMTransfer(&rosterFileDescriptorGame, 0, 1, 0);
        g_debugStadiumPicker.state++;
        break;
    case DEBUG_ROSTER_LOAD_STATE_WAIT_FOR_FILE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            g_debugStadiumPicker.state++;
        }
        break;
    case DEBUG_ROSTER_LOAD_STATE_COPY_ROSTERS:
        memcpy(&inMemRoster[0], (u8*)rosterFile[0] + teams[0] * sizeof(inMemRoster[0]), sizeof(inMemRoster[0]));
        memcpy(&inMemRoster[1], (u8*)rosterFile[0] + teams[1] * sizeof(inMemRoster[0]), sizeof(inMemRoster[0]));
        g_debugStadiumPicker.state++;
        break;
    case DEBUG_ROSTER_LOAD_STATE_BUILD_LINEUPS:
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            lineup = (u8*)rosterFile[0] + teams[team] * 0x48 + 0x4380;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                lineUpInfoStruct[team][i].rosterSlot = i;
                lineUpInfoStruct[team][i].battingOrder = 0xA;
                lineUpInfoStruct[team][i].fieldingPosition = 0xA;
                lineUpInfoStruct[team][i].inLineup = FALSE;
                for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                    if (lineup[slot] == i) {
                        break;
                    }
                }
                if (slot < PLAYERS_PER_TEAM) {
                    lineUpInfoStruct[team][i].battingOrder = slot;
                    lineUpInfoStruct[team][i].fieldingPosition = lineup[slot + PLAYERS_PER_TEAM];
                    lineUpInfoStruct[team][i].inLineup = TRUE;
                }
            }
        }
        g_debugStadiumPicker.state++;
        break;
    }
}
