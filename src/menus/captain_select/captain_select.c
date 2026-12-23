#define REP_HEADER_DATA_FN getRepHeaderData_menus_captain_select
#include "menus/captain_select/captain_select.h"
#include "main/challenge/unlocks.h"
#include "menus/captain_select/captain_model_load.h"
#include "menus/captain_select/debug_unlocks.h"
#include "menus/system/yd_step.h"
#include "menus/system/debug_menu_text.h"
#include "header_rep_data.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "menus/system/menu_screen.h"
#define SQRT2_LINKAGE static
#include "C3/light/light.h"
#include "main/graphics/camera_projection.h"
#include "main/model/model.h"
#include "Dolphin/mtx.h"
#include "Dolphin/gx.h"
#include "musyx/musyx.h"
#include "main/frontend/process_code_update.h"
#include "menus/character_select/character_select.h"
#include "menus/character_select/css_work.h"
#include "menus/captain_select/captain_state.h"
#include "menus/system/menu_utils.h"
#include "main/frontend/character_select.h"
#include "main/frontend/cursor_lock.h"
#include "main/frontend/game_set_up_step.h"
#include "main/frontend/mb_subfunc.h"
#include "main/graphics/look_at.h"
#include "main/sound/menu_sound.h"
#include "main/sound/sound_setup.h"
#include "main/system/main.h"
#include "main/team_management/team_management.h"
#include "menus/captain_select/teamselect.h"
#include "menus/main_menu/main_menu.h"
#include "static/menu_control.h"
#include "C3/control/frustum.h"

// menuCursors as an array of s32: with the MenuCursors struct, captainSelect_handleInputs gives other code.
extern int menuCursors[sizeof(MenuCursors) / sizeof(int)];
#define MENU_CURSOR_CAPTAIN US_JP(4, 5) /* [4], per captain slot */
#define HUGE_ANIM_OBJECT_T CharacterModel
#define HUGE_ANIM_RECORD_T HandItemSet
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/graphics/screen_size.h"

#define DPAD_MASK (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT | INPUT_BUTTON_DOWN | INPUT_BUTTON_UP)

u8 lbl_2_bss_10164[0x48];
CaptainSelectCamera captainSelectCamera;


/* Tentative: stadium_select.c's copy is the one that links. It comes first in
 * this object's symbol table, so captainSelectCamera keeps its own size. */
COMMON CssWork cssWork;


const s32 lbl_2_rodata_500 = -1;


DebugMenuText debugMenuText_captainSelect = {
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

u8 lbl_2_data_1CAC[0x28] = {
    2, 5, 4, 3, 8, 3, 4, 5, 2, 6,
    0, 1, 8, 6, 7, 1, 2, 0, 7, 4,
    4, 3, 1, 2, 5, 1, 2, 4, 6, 8,
    7, 6, 8, 5, 3, 3, 5, 7, 4, 6,
};

u32 MenuCommonTexFiles_captainSelect[0x100 / 4] = {
    ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS,
    ASSET_TEX_HELP_TEXT_PAGES,
    ASSET_TEX_OPTIONS_SCREEN_TEXT,
    ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS,
    ASSET_TEX_TEAM_NAME_LOGOS_MARIO,
    ASSET_TEX_TEAM_NAME_LOGOS_LUIGI,
    ASSET_TEX_TEAM_NAME_LOGOS_PEACH,
    ASSET_TEX_TEAM_NAME_LOGOS_DAISY,
    ASSET_TEX_TEAM_NAME_LOGOS_YOSHI,
    ASSET_TEX_TEAM_NAME_LOGOS_BIRDO,
    ASSET_TEX_TEAM_NAME_LOGOS_WARIO,
    ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI,
    ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG,
    ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG,
    ASSET_TEX_TEAM_NAME_LOGOS_BOWSER,
    ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR
};

u8 captainSelectLightFile[0x2C] = {
    0x00, 0xC8, 0x06, 0xEF, 0x0E, 0x87, 0xFF, 0xFF, 0xE4, 0x00, 0x00, 0xC8,
    0x05, 0x23, 0x02, 0x86, 0x96, 0x8C, 0x82, 0x00, 0x00, 0xC8, 0x04, 0x4A,
    0x0A, 0x44, 0x58, 0x58, 0x58, 0x00, 0x00, 0xC8, 0x01, 0x53, 0x06, 0x01,
    0x21, 0x42, 0x2D, 0x00, 0x64, 0x72, 0x6C, 0xFF
};

static Vec captainSelect_cameraEye = { 0.0f, 0.0f, -16.5f };
static Vec captainSelect_cameraTarget = { 0.0f, 0.0f, 0.0f };
static Vec captainSelect_cameraUp = { 0.0f, 1.0f, 0.0f };

// .text:0x00016724 size:0x14C mapped:0x806557B8
void captainSelect_setupCameraProjection(void) {
    Mtx44 frustum;

    captainSelectCamera.eye.x = captainSelectCameraStart[0];
    captainSelectCamera.eye.y = captainSelectCameraStart[1];
    captainSelectCamera.eye.z = captainSelectCameraStart[2];
    captainSelectCamera.target.x = 0.0f;
    captainSelectCamera.target.y = 0.0f;
    captainSelectCamera.target.z = 10.0f;

    C_MTXFrustum(frustum, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(frustum, GX_PERSPECTIVE);
    setCullFrustum(0, UI_VIEW_BOTTOM, UI_VIEW_TOP, -320.0f, 320.0f, -512.0f, -1.0f, 1280.0f);

    captainSelectCamera._54 = 0;
    captainSelectCamera.forwardSpeed = 0.0f;
    captainSelectCamera.pitch = 0;
    captainSelectCamera.yaw = 0;
}

// .text:0x000166CC size:0x58 mapped:0x80655760
void captainSelect_loadLights(void) {
#if VERSION >= VERSION_JP // the demos light the captains with the current stadium's settings
    E(u8, STADIUM_ID) savedStadium = g_d_GameSettings.StadiumID;
    g_d_GameSettings.StadiumID = STADIUM_ID_MARIO_STADIUM;
#endif
    setCustomLights((u8 (*)[10])captainSelectLightFile, 4);
    initLightsFromStadiumParams();
#if VERSION >= VERSION_JP // the demos did not change the stadium above
    g_d_GameSettings.StadiumID = savedStadium;
#endif
}

// .text:0x00016664 size:0x68 mapped:0x806556F8
void captainSelect_transformLights(void) {
    int i;
    for (i = 0; i < 4; i++) {
        LITXForm(hugeAnimStruct.lights[i], &lbl_2_bss_10164[0x14]);
    }
}

// .text:0x00016460 size:0x204 mapped:0x806554F4
void captainSelect_updateCamera(void) {
    Vec rot;
    Vec offset = { 0.0f, 0.0f, 100.0f };
    Mtx mtxX, mtxY, mtxConcat;
    float cosY, sinY;
    float rx, rz, dx, dz;
    camera_803c639c_s *cam;
    Vec *at;
    Vec *eye;

    rot.x = captainSelectCamera.pitch;
    rot.y = captainSelectCamera.yaw;
    rot.z = 0.0f;
    PSVECScale(&rot, 0.0000958738f, &rot);

    PSMTXRotRad(mtxX, 'X', rot.x);
    PSMTXRotRad(mtxY, 'Y', rot.y);
    sinY = mtxY[0][2];
    cosY = mtxY[0][0];
    PSMTXConcat(mtxY, mtxX, mtxConcat);
    at = &captainSelectCamera.target;
    PSMTXMultVec(mtxConcat, &offset, at);

    eye = &captainSelectCamera.eye;
    rx = captainSelectCamera.sideSpeed;
    rz = captainSelectCamera.forwardSpeed;
    dx = rz * sinY - rx * cosY;
    dz = rz * cosY + rx * sinY;
    captainSelectCamera.eye.x += dx;
    captainSelectCamera.eye.z += dz;
    at->x += captainSelectCamera.eye.x;
    captainSelectCamera.target.y += captainSelectCamera.eye.y;
    captainSelectCamera.target.z += captainSelectCamera.eye.z;

    initCameras();

    cam = getCameraByMode(0);
    cam->eye.x = captainSelect_cameraEye.x;
    cam->eye.y = captainSelect_cameraEye.y;
    cam->eye.z = captainSelect_cameraEye.z;
    cam->target.x = captainSelect_cameraTarget.x;
    cam->target.y = captainSelect_cameraTarget.y;
    cam->target.z = captainSelect_cameraTarget.z;

    updateCameraMatrices();

    makeLookAtMatrix(captainSelectCamera.viewMtx, eye, &captainSelect_cameraUp, at);
}

// .text:0x0001641C size:0x44 mapped:0x806554B0
void onlySetPort1ToActiveOnInitialCapSSLoad(void) {
    assignPlayerPorts();
    Static_Stats_Tables.portsActiveInMatch[0] = 0;
    Static_Stats_Tables.portsActiveInMatch[1] = -1;
    Static_Stats_Tables.portsActiveInMatch[2] = -1;
    Static_Stats_Tables.portsActiveInMatch[3] = -1;
    Static_Stats_Tables.player2Ind = 0;
}

// .text:0x00015E80 size:0x59C mapped:0x80654F14
void captainSelect_handleInputs(int port) {
    controllerInputStruct input;
    s32 prevVal, origVal, curVal, mappedID;
    s32 i;
    s32 captainCursor = Static_Stats_Tables.playerNumberByPort[(u8)port] + MENU_CURSOR_CAPTAIN;
    s32 slot = gameSetUpStep.portCaptainSlot[(u8)port];
    u8 p = (u8)port;

    if (capSelectState.initialModelsLoaded == 0 || capSelectState.modelLoadBusy != 0 ||
        gameSetUpStep.preventCursorMovement[p] != 0 ||
        g_TeamManagement.capSS_isRandomizingCursor[slot] != 0) {
        input.processedInput = 0;
        input.newInput = 0;
        input.currentHeldInput = 0;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE && challengeSelectState[CHALLENGE_SELECT_ANIM_PLAYING] == 1) {
        input.processedInput = 0;
        input.newInput = 0;
        input.currentHeldInput = 0;
    } else if (capSelectState.captainLocked[slot] != 0) {
        input.currentHeldInput = Static_Stats_Tables.controllerInputs[p].currentHeldInput & INPUT_BUTTON_B;
        input.newInput = Static_Stats_Tables.controllerInputs[p].newInput & INPUT_BUTTON_B;
        input.processedInput = Static_Stats_Tables.controllerInputs[p].processedInput & INPUT_BUTTON_B;
        goto callScreenInputs;
#if VERSION < VERSION_JP // with two players, the demos only read A and B
    } else if (g_MatchInfo.player2Ind2 != 0) {
        input.newInput = Static_Stats_Tables.controllerInputs[p].newInput & (INPUT_BUTTON_A | INPUT_BUTTON_B);
        input.processedInput = Static_Stats_Tables.controllerInputs[p].processedInput & (INPUT_BUTTON_A | INPUT_BUTTON_B);
#endif
    } else if (cssWork.zMenuOpen[slot] != 0) {
        u16 newI = Static_Stats_Tables.controllerInputs[p].newInput;
        if (newI & INPUT_BUTTON_RIGHT) {
            if (cssWork.zMenuPage[slot] == Z_MENU_PAGE_MAIN) {
                cssWork.zMenuPage[slot] = Z_MENU_PAGE_STAR_MOVES;
                cssWork.zMenuPageDrawn[slot] = 0;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
            input.currentHeldInput = 0;
            input.newInput = 0;
            input.processedInput = 0;
        } else if (newI & INPUT_BUTTON_LEFT) {
            if (cssWork.zMenuPage[slot] == Z_MENU_PAGE_STAR_MOVES) {
                cssWork.zMenuPage[slot] = Z_MENU_PAGE_MAIN;
                cssWork.zMenuPageDrawn[slot] = 0;
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
            input.currentHeldInput = 0;
            input.newInput = 0;
            input.processedInput = 0;
        } else {
            if (newI != 0 && !(newI & INPUT_BUTTON_UP) && !(newI & INPUT_BUTTON_DOWN)) {
                cssWork.zMenuOpen[slot] = 0;
#if VERSION >= VERSION_JP // the demos close the character details without a sound
                sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[MENU_SFX_CANCEL - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
#endif
            }
            input.currentHeldInput = 0;
            input.newInput = 0;
            input.processedInput = 0;
        }
    } else {
        input.currentHeldInput = Static_Stats_Tables.controllerInputs[p].currentHeldInput;
        input.newInput = Static_Stats_Tables.controllerInputs[p].newInput;
        input.processedInput = Static_Stats_Tables.controllerInputs[p].processedInput;
    }

    /* Retail clears both debug menus every frame, so neither debug branch runs.
     * The dead arm tested an input, not debugUnlockMenu; any button test gives
     * the same bytes, so START is a guess. */
    capSelectState.debugCameraMenu = FALSE;
    capSelectState.debugUnlockMenu = FALSE;

    if (capSelectState.debugCameraMenu != 0) {
        if (input.newInput & INPUT_BUTTON_START) {
            capSelectState.debugCameraMenu = FALSE;
        } else {
            captainSelect_debugMoveCamera(&input);
        }
        return;
    }
    if (capSelectState.debugUnlockMenu != 0) {
        debugUnlocks_update(&input);
        return;
    }

    if (menuControlVariables->previousScreen == MENU_SCREEN_CHARACTER_SELECT &&
        Static_Stats_Tables.captainSelectedID[(u8)port] != CHAR_ID_NONE &&
        g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        captainGrid_setSlotTeam(0, mapCaptainCursorPositionToCharID[menuCursors[MENU_CURSOR_CAPTAIN]], TRUE);
        for (i = 0; i < TEAMS_PER_GAME; i++) {
            s8 cIdx = Static_Stats_Tables.playerNumberByPort[i];
            switch (cIdx) {
            case 0:
                captainGrid_setCursors(0, menuCursors[MENU_CURSOR_CAPTAIN + i], -1, -1, -1);
                break;
            case 1:
                captainGrid_setCursors(0, -1, menuCursors[MENU_CURSOR_CAPTAIN + i], -1, -1);
                break;
            case 2:
                captainGrid_setCursors(0, -1, -1, menuCursors[MENU_CURSOR_CAPTAIN + i], -1);
                break;
            case 3:
                captainGrid_setCursors(0, -1, -1, -1, menuCursors[MENU_CURSOR_CAPTAIN + i]);
                break;
            }
        }
    }

    /* The original branches twice on the same test of newInput. */
    if (capSelectState.captainLocked[slot] != 0 && input.currentHeldInput == 0 &&
        input.newInput == 0 && input.newInput == 0) {
        goto callScreenInputs;
    }

    cursorPositions.cursor[p] = menuCursors[MENU_CURSOR_CAPTAIN + slot];
    {
        origVal = menuCursors[captainCursor];
        do {
            prevVal = menuCursors[captainCursor];
            captainSelect_handleCursor(slot, &input);
            curVal = menuCursors[captainCursor];
            mappedID = mapCaptainCursorPositionToCharID[curVal];
        } while (Static_Stats_Tables.charOnCharacterGridSelected[mappedID] != 0 && origVal != curVal && prevVal != curVal);
    }

    if (menuCursors[MENU_CURSOR_CAPTAIN + (u8)port] == menuCursors[MENU_CURSOR_CAPTAIN + ((u8)port ^ 1)]) {
        if (g_MatchInfo.player2Ind2 != 0) {
            menuCursors[captainCursor]++;
            if (menuCursors[captainCursor] >= NUM_CAPTAINS) {
                menuCursors[captainCursor] = 0;
            }
            return;
        }
    }

#if VERSION >= VERSION_JP // the demos ignore R while a direction is held
    if ((input.processedInput & DPAD_MASK) == 0 || (input.processedInput & INPUT_TRIGGER_R) != 0) {
#else
    if ((input.processedInput & DPAD_MASK) == 0) {
#endif
    callScreenInputs: // goto: repeating the call at each jump does not match
        captainSelectScreenInputs((u8)port, input.currentHeldInput, input.newInput, input.processedInput);
        return;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        if (input.processedInput & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
            captainSelect_loadChallengeCaptainRoster();
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CAP_CURSOR_MOVE);
            challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_CAPTAIN_CHANGE;
        }
        return;
    }
    if (input.newInput & INPUT_BUTTON_START) {
        return;
    }
    if (input.processedInput & DPAD_MASK) {
        updateCharacterSelectProcessCode(slot, CHAR_SELECT_PROCESS_CAP_CURSOR_MOVE);
    }
}

// .text:0x00015AFC size:0x384 mapped:0x80654B90
void captainSelectScreenInputs(int port, u16 currentHeldInput, u16 newInput, u16 processedInput) {
    if (Static_Stats_Tables.playerNumberByPort[port] == -1) {
        return;
    }

    if (g_TeamManagement.capSS_isRandomizingCursor[gameSetUpStep.portCaptainSlot[port]] != 0) {
        s8 capIdx;
        int charID;
        int val;
        int i;
        s8 tmpCapIdx[4];
        u8 idxVal = gameSetUpStep.portCaptainSlot[port];

        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && gameSetUpStep.portCaptainSlot[0] == 1) {
            tmpCapIdx[idxVal] = gameSetUpStep.portCaptainSlot[0];
        } else {
            tmpCapIdx[idxVal] = Static_Stats_Tables.playerNumberByPort[idxVal];
        }
        capIdx = tmpCapIdx[idxVal];

        if ((u32)charSelectStruct.raw[0x7F + capIdx] >> 31) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                val = captainSelect_processCursorMovement_getCharID(capIdx, currentHeldInput, newInput, processedInput);
                for (i = 0; i < NUM_CAPTAINS; i++) {
                    if (mapCaptainCursorPositionToCharID[i] == val) {
                        val = i;
                        break;
                    }
                }
#if VERSION >= VERSION_JP
                menuCursors[MENU_CURSOR_CAPTAIN + (u8)gameSetUpStep.portCaptainSlot[port]] = val;
#else // the demos also end the second team's panel step
                menuCursors[MENU_CURSOR_CAPTAIN + gameSetUpStep.portCaptainSlot[port]] = val;
                if (g_MatchInfo.player2Ind2 != 0 && gameSetUpStep.currentCharacterSelectProcess[1] != 0) {
                    makeCursorMovable(1);
                    gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][1] = SET_UP_STEP_DONE;
                }
#endif
                updateCharacterSelectProcessCode(gameSetUpStep.portCaptainSlot[port], CHAR_SELECT_PROCESS_CAP_CURSOR_MOVE);
            } else {
                u8 *table;
                charID = challengeCaptainSelect_returnsCharID(currentHeldInput, newInput, processedInput);
                table = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]];
                val = charID;
                for (i = 0; i < CHALLENGE_CAPTAIN_COUNT; i++) {
                    if (charID == *table) {
                        val = i;
                        break;
                    }
                    table++;
                }
                menuCursors[MENU_CURSOR_CAPTAIN] = val;
                captainSelect_loadChallengeCaptainRoster();
                challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_CAPTAIN_CHANGE;
            }
            g_TeamManagement.capSS_isRandomizingCursor[gameSetUpStep.portCaptainSlot[port]] = FALSE;
        }
        return;
    }

    if (g_TeamManagement.capSS_isRandomizingCursor[gameSetUpStep.portCaptainSlot[port]] != 0) {
        return;
    }

    if (newInput & INPUT_BUTTON_A) {
        if (!closeZMenu(gameSetUpStep.portCaptainSlot[port])) {
            captainSelect_APress(gameSetUpStep.portCaptainSlot[port]);
        }
        return;
    }
    if (newInput & INPUT_BUTTON_B) {
        if (!closeZMenu(gameSetUpStep.portCaptainSlot[port])) {
            captainSelect_BPress(gameSetUpStep.portCaptainSlot[port]);
        }
        return;
    }
    if (newInput & INPUT_TRIGGER_R) {
#if VERSION >= VERSION_JP // R doesn't pick a random captain in the demos
        if (!closeZMenu(gameSetUpStep.portCaptainSlot[port])) {
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                g_TeamManagement.capSS_isRandomizingCursor[gameSetUpStep.portCaptainSlot[port]] = TRUE;
            }
        }
#else
        if (closeZMenu(gameSetUpStep.portCaptainSlot[port])) {
            return;
        }
#endif
        return;
    }
    if (newInput & INPUT_TRIGGER_Z) {
        if (!closeZMenu(gameSetUpStep.portCaptainSlot[port])) {
#if VERSION >= VERSION_JP // Z doesn't open the character details in the demos
            if (capSelectState.captainLocked[gameSetUpStep.portCaptainSlot[port]] == 0) {
                cssWork.zMenuOpen[gameSetUpStep.portCaptainSlot[port]] = 1;
                cssWork.zMenuActive[gameSetUpStep.portCaptainSlot[port]] = 1;
                cssWork.zMenuPage[gameSetUpStep.portCaptainSlot[port]] = Z_MENU_PAGE_MAIN;
                sndFXStartEx(MENU_SFX_OPEN, MENU_FX_VOLUME(MENU_SFX_OPEN - MENU_SFX_CURSOR), SOUND_PAN_CENTER, 0);
            }
#else
            return;
#endif
        }
    }
}

// .text:0x00015A90 size:0x6C mapped:0x80654B24
void stepCursorLeftRight(s32 *value, u8 port, int max) {
    u16 input = Static_Stats_Tables.controllerInputs[port].processedInput;
    if (input & INPUT_BUTTON_LEFT) {
        (*value)--;
        if (*value < 0) {
            *value = max;
        }
    } else if (input & INPUT_BUTTON_RIGHT) {
        (*value)++;
        if (*value > max) {
            *value = 0;
        }
    }
}

// .text:0x0001560C size:0x484 mapped:0x806546A0
void captainSelect_APress(u8 port) {
    int val;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        if (capSelectState.modelLoadDelay[0] != 0 || capSelectState.modelLoadQueued[0] != 0) {
            return;
        }

        Static_Stats_Tables.captainSelectedID[0] =
            challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]][menuCursors[MENU_CURSOR_CAPTAIN]];
#if VERSION >= VERSION_JP // the demos don't lock the captain in Challenge mode, and play his voice right here
        capSelectState.captainLocked[0] = TRUE;
        capSelectState.playCaptainVoice[0] = TRUE;
#endif
        challengeCaptainGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[0], Static_Stats_Tables.captainSelectedID[0], TRUE);
        captainSelect_setModelAnim(0, CAP_MODEL_ANIM_SELECT);
#if VERSION < VERSION_JP // in the demos the voice plays at once
        playPlayerSelectedSound(Static_Stats_Tables.captainSelectedID[0]);
#endif
        menuControlVariables->currentState = CAPTAIN_SELECT_STATE_CAPTAINS_LOCKED;
        return;
    }

    if (capSelectState.modelLoadDelay[port] != 0 || capSelectState.modelLoadQueued[port] != 0) {
        return;
    }

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && hugeAnimStruct.objectPtrs[port]->drawMode == DRAW_MODE_HIDDEN && port != 0) {
        return;
    }

    captainSelect_setModelAnim(port, CAP_MODEL_ANIM_SELECT);
    if (capSelectState.captainLocked[port] != 0) {
        return;
    }

    Static_Stats_Tables.captainSelectedID[port] = mapCaptainCursorPositionToCharID[menuCursors[MENU_CURSOR_CAPTAIN + (u8)port]];

    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && port != 0) {
        if (Static_Stats_Tables.playerNumberByPort[0] == 0) {
            captainGrid_setSlotTeam(1, Static_Stats_Tables.captainSelectedID[port], TRUE);
        } else {
            captainGrid_setSlotTeam(0, Static_Stats_Tables.captainSelectedID[port], TRUE);
        }
    } else {
        captainGrid_setSlotTeam(Static_Stats_Tables.playerNumberByPort[port], Static_Stats_Tables.captainSelectedID[port], TRUE);
    }

#if VERSION < VERSION_JP // in the demos the voice plays at once
    playPlayerSelectedSound(Static_Stats_Tables.captainSelectedID[port]);
#endif
    capSelectState.captainLocked[port] = TRUE;
#if VERSION >= VERSION_JP // the demos have played it already
    capSelectState.playCaptainVoice[port] = TRUE;
#endif
    Static_Stats_Tables.charOnCharacterGridSelected[mapCaptainCursorPositionToCharID[menuCursors[MENU_CURSOR_CAPTAIN + (u8)port]]] = TRUE;

    if (port != 0) {
        return;
    }
    if (g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_1_PLAYER_GAME) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return;
    }

    {
        int captainIdx;

        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CAP_1P_CHOOSE_CPU);

        gameSetUpStep.portCaptainSlot[port] = 1;
        captainIdx = (Static_Stats_Tables.playerNumberByPort[0] == 0);
        charSelectStruct.markerVariant[captainIdx] = 1;

        if (menuCursors[MENU_CURSOR_CAPTAIN] == 0) {
#if VERSION >= VERSION_JP
            menuCursors[MENU_CURSOR_CAPTAIN + 1] = 1;
#else // the demos start the second cursor on Wario
            int i;

            for (i = 0; i < NUM_CAPTAINS; i++) {
                if (mapCaptainCursorPositionToCharID[i] == CHAR_ID_WARIO) {
                    menuCursors[MENU_CURSOR_CAPTAIN + 1] = i;
                }
            }
#endif
        } else {
            menuCursors[MENU_CURSOR_CAPTAIN + 1] = 0;
        }

        switch (captainIdx) {
        case 0:
            val = menuCursors[MENU_CURSOR_CAPTAIN + 1];
            captainGrid_setCursors(0, val, -1, -1, -1);
            break;
        case 1:
            val = menuCursors[MENU_CURSOR_CAPTAIN + 1];
            captainGrid_setCursors(0, -1, val, -1, -1);
            break;
        case 2:
            val = menuCursors[MENU_CURSOR_CAPTAIN + 1];
            captainGrid_setCursors(0, -1, -1, val, -1);
            break;
        case 3:
            val = menuCursors[MENU_CURSOR_CAPTAIN + 1];
            captainGrid_setCursors(0, -1, -1, -1, val);
            break;
        }
    }

    val = menuCursors[MENU_CURSOR_CAPTAIN + 1];
    cursorPositions.cursor[1] = val;
    captainSelect_requestModelLoadWhenCursorRests(val, -1, 1, TRUE);
}

// .text:0x000151BC size:0x450 mapped:0x80654250
void captainSelect_BPress(u8 port) {
    s32 i;

    if (capSelectState.captainLocked[port] != 0) {
        capSelectState.captainLocked[port] = FALSE;
#if VERSION >= VERSION_JP // the demos have no queued voice
        capSelectState.playCaptainVoice[port] = FALSE;
#endif
        Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[port]] = FALSE;
        captainGrid_setSlotTeam(port, Static_Stats_Tables.captainSelectedID[port], FALSE);
    } else if (port != 0) {
        if (g_TeamManagement.capSS_isRandomizingCursor[port] != 0) {
            g_TeamManagement.capSS_isRandomizingCursor[port] = FALSE;
        }
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
            captainSelect_setModelVisible((u8)port, FALSE);
            charSelectStruct.randomTimer[Static_Stats_Tables.playerNumberByPort[gameSetUpStep.portCaptainSlot[0]]] = -1;
            capSelectState.captainLocked[0] = FALSE;
#if VERSION >= VERSION_JP // the demos have no queued voice
            capSelectState.playCaptainVoice[0] = FALSE;
#endif
            gameSetUpStep.portCaptainSlot[0] = 0;
            Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[0]] = FALSE;
            captainGrid_setSlotTeam(0, Static_Stats_Tables.captainSelectedID[0], FALSE);
            Static_Stats_Tables.captainSelectedID[0] = CHAR_ID_NONE;
            Static_Stats_Tables.captainSelectedID[1] = CHAR_ID_NONE;
            updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CAP_CANCEL);
            captainSelect_setModelAnim(port ^ 1, CAP_MODEL_ANIM_DESELECT);
        } else {
            Static_Stats_Tables.portsActiveInMatch[Static_Stats_Tables.playerNumberByPort[1]] = 1;
            if (capSelectState.captainLocked[0] != 0) {
                gameSetUpStep.portCaptainSlot[1] = 1;
                gameSetUpStep.portCaptainSlot[0] = 1;
            } else {
                gameSetUpStep.portCaptainSlot[1] = 0;
                gameSetUpStep.portCaptainSlot[0] = 0;
            }
            g_MatchInfo.player2Ind2 = 0;
            charSelectStruct.randomTimer[Static_Stats_Tables.playerNumberByPort[gameSetUpStep.portCaptainSlot[port]]] = -1;
            if (menuControlVariables->previousScreen == MENU_SCREEN_CHARACTER_SELECT && capSelectState.captainLocked[0] == 0) {
                Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[0]] = FALSE;
                captainGrid_setSlotTeam(0, Static_Stats_Tables.captainSelectedID[0], FALSE);
                Static_Stats_Tables.captainSelectedID[0] = CHAR_ID_NONE;
                Static_Stats_Tables.captainSelectedID[1] = CHAR_ID_NONE;
            }
            capSelectState.captainLocked[port] = FALSE;
#if VERSION >= VERSION_JP // the demos have no queued voice
            capSelectState.playCaptainVoice[port] = FALSE;
#endif
            gameSetUpStep.portCaptainSlot[port] = 0;
            if (capSelectState.captainLocked[0] != 0) {
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CAP_CANCEL_P1_LOCKED);
            } else {
#if VERSION < VERSION_JP // the demos hide the captain's model here
                captainSelect_setModelVisible(port, FALSE);
#endif
                updateCharacterSelectProcessCode(port, CHAR_SELECT_PROCESS_CAP_CANCEL);
            }
        }
    } else {
        charSelectStruct.randomTimer[Static_Stats_Tables.playerNumberByPort[0]] = -1;
        if (Static_Stats_Tables.playerNumberByPort[1] != -1) {
            charSelectStruct.randomTimer[Static_Stats_Tables.playerNumberByPort[1]] = -1;
        }
        g_TeamManagement.capSS_isRandomizingCursor[1] = FALSE;
        g_TeamManagement.capSS_isRandomizingCursor[0] = FALSE;
        captainLoadFlags.leaving = 1;
        for (i = 0; i < capSelectState.modelSlotCount; i++) {
            captainSelect_setModelVisible(i, 0);
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
            challengeSelectState[CHALLENGE_SELECT_STATE_INDEX] = CHALLENGE_CAPTAIN_HIDE;
        } else {
            if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CAP_EXIT);
                updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CAP_EXIT);
            } else if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
                updateCharacterSelectProcessCode(0, CHAR_SELECT_PROCESS_CAP_EXIT);
                updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CAP_EXIT);
            }
            stadiumSelectFlags[2] = 20;
        }
        cssWork.zMenuOpen[1] = 0;
        cssWork.zMenuOpen[0] = 0;
        menuControlVariables->currentState = CAPTAIN_SELECT_STATE_CANCEL_WAIT;
    }
    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME) {
        captainSelect_setModelAnim(port, CAP_MODEL_ANIM_DESELECT);
    }
    cursorSndFx(INPUT_BUTTON_B);
}

// Frames the cursor must rest on one captain before its model is requested.
#define CAPTAIN_CURSOR_REST_FRAMES 15
// Waits until the cursor has stayed on one captain for CAPTAIN_CURSOR_REST_FRAMES frames, then asks for that captain's model.
// Returns TRUE when it is not waiting.
// .text:0x00015104 size:0xB8 mapped:0x80654198
BOOL captainSelect_requestModelLoadWhenCursorRests(int cursor, int previousCursor, u8 slot, int showModel) {
    if (previousCursor != cursor) {
        capSelectState.modelLoadDelay[slot] = 1;
    } else if (capSelectState.modelLoadDelay[slot] != 0) {
        if (++capSelectState.modelLoadDelay[slot] >= CAPTAIN_CURSOR_REST_FRAMES) {
            capSelectState.modelLoadRequested[slot] = TRUE;
            capSelectState.modelLoadDelay[slot] = 0;
            captainSelect_setShowModelOnLoad(slot, showModel);
        }
    }
    return capSelectState.modelLoadDelay[slot] == 0;
}

// .text:0x000150D0 size:0x34 mapped:0x80654164
void captainSelect_requestModelLoad(u8 idx) {
    if (capSelectState.modelLoadRequested[idx] == 0) {
        capSelectState.modelLoadRequested[idx] = TRUE;
        capSelectState.modelLoadDelay[idx] = 0;
    }
}

// .text:0x00014FB8 size:0x118 mapped:0x8065404C
void captainSelect_randomizeCaptainForSlot(int slot) {
    int chosen[2];
    int i;

    chosen[0] = captainIDOrderedOnCapSS[menuCursors[MENU_CURSOR_CAPTAIN]];
    chosen[1] = captainIDOrderedOnCapSS[menuCursors[MENU_CURSOR_CAPTAIN + 1]];
    do {
        chosen[slot] = randomRange(0, CHAR_ID_BOWSERJR); // every captain's CHAR_ID is at most this
        for (i = 0; i < NUM_CAPTAINS; i++) {
            if (captainIDOrderedOnCapSS[i] == chosen[slot]) {
                break;
            }
        }
    } while (i == NUM_CAPTAINS || chosen[0] == chosen[1]);
    {
        int *entry = &menuCursors[slot];
        entry[MENU_CURSOR_CAPTAIN] = i;
    }
}

// .text:0x00014CA0 size:0x318 mapped:0x80653D34
void captainSelect_handleCursor(u8 port, controllerInputStruct *input) {
    int captainIdx;
    int val;
    int charID;
    int i;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME && (u8)port != 0) {
            captainIdx = (Static_Stats_Tables.playerNumberByPort[0] == 0);
            charSelectStruct.markerVariant[captainIdx] = 1;
        } else {
            captainIdx = Static_Stats_Tables.playerNumberByPort[(u8)port];
            charSelectStruct.markerVariant[captainIdx] = 0;
        }

        switch (captainIdx) {
        case 0:
            val = menuCursors[MENU_CURSOR_CAPTAIN + (u8)port];
            captainGrid_setCursors(0, val, -1, -1, -1);
            break;
        case 1:
            val = menuCursors[MENU_CURSOR_CAPTAIN + (u8)port];
            captainGrid_setCursors(0, -1, val, -1, -1);
            break;
        case 2:
            val = menuCursors[MENU_CURSOR_CAPTAIN + (u8)port];
            captainGrid_setCursors(0, -1, -1, val, -1);
            break;
        case 3:
            val = menuCursors[MENU_CURSOR_CAPTAIN + (u8)port];
            captainGrid_setCursors(0, -1, -1, -1, val);
            break;
        }

        charID = captainSelect_processCursorMovement_getCharID(captainIdx, input->currentHeldInput, input->newInput, input->processedInput);

        val = charID;
        for (i = 0; i < NUM_CAPTAINS; i++) {
            if (mapCaptainCursorPositionToCharID[i] == charID) {
                val = i;
                break;
            }
        }
        menuCursors[MENU_CURSOR_CAPTAIN + (u8)port] = val;
    } else {
        u8 *table;
        charID = challengeCaptainSelect_returnsCharID(input->currentHeldInput, input->newInput, input->processedInput);
        table = challengeCaptainCharIDArray[superstarUnlocked[UNLOCK_CHALLENGE_BOWSER]];
        val = charID;
        for (i = 0; i < CHALLENGE_CAPTAIN_COUNT; i++) {
            if (charID == *table) {
                val = i;
                break;
            }
            table++;
        }
        menuCursors[MENU_CURSOR_CAPTAIN] = val;
    }
}

// .text:0x00014BB8 size:0xE8 mapped:0x80653C4C
void captainSelect_setModelAnim(u8 port, int state) {
    switch (state) {
    case CAP_MODEL_ANIM_SELECT:
        AnimateCharacter(port, 0x6A, 0, 1, 1, 0, 0, -1);
        QueueCharacterAnimation(port, 0x6B, 1, 1, 0, 0, -1);
        capSelectState.modelAnimSettled[port] = FALSE;
        break;
    case CAP_MODEL_ANIM_DESELECT:
        AnimateCharacter(port, 0x69, 1, 1, 1, 0, 0, -1);
        capSelectState.modelAnimSettled[port] = TRUE;
        break;
    }
}

// .text:0x00014790 size:0x428 mapped:0x80653824
void checkForNewPlayer(void) {
    s8 port = -1;
    s32 i;
    s32 prev;

    if (capSelectState.initialModelsLoaded == 0 || capSelectState.modelLoadBusy != 0 || g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return;
    }
    if (gameSetUpStep.stepFlags[TEAM_PANEL_STEP_ROW][1] == SET_UP_STEP_PLAYING) {
        return;
    }
    for (i = 1; i < PAD_MAX_CONTROLLERS; i++) {
        if (Static_Stats_Tables.portsActiveInMatch[i] != 0 && (g_PadInput[i].trg & INPUT_BUTTON_A)) {
            port = i;
            break;
        }
    }
    if (port != -1 && g_MatchInfo.player2Ind2 == 0) {
#if VERSION >= VERSION_JP // the demos keep the captain that was chosen for the CPU
        if (capSelectState.captainLocked[1] != 0) {
            capSelectState.captainLocked[1] = FALSE;
            capSelectState.playCaptainVoice[1] = FALSE;
            captainGrid_setSlotTeam(1, Static_Stats_Tables.captainSelectedID[1], FALSE);
            Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[1]] = FALSE;
            Static_Stats_Tables.captainSelectedID[1] = CHAR_ID_NONE;
        }
#endif
        Static_Stats_Tables.portsActiveInMatch[port] = 0;
        g_MatchInfo.player2Ind2 = TRUE;
        Static_Stats_Tables.playerNumberByPort[port] = Static_Stats_Tables.playerNumberByPort[1];
        Static_Stats_Tables.playerNumberByPort[1] = port;
        gameSetUpStep.portCaptainSlot[0] = 0;
        gameSetUpStep.portCaptainSlot[1] = 1;
        if (Static_Stats_Tables.charOnCharacterGridSelected[CHAR_ID_MARIO] != 0 || menuCursors[MENU_CURSOR_CAPTAIN] == 0) {
            cursorPositions.cursor[1] = 1;
        } else {
            cursorPositions.cursor[1] = 0;
        }
        charSelectStruct.markerVariant[Static_Stats_Tables.playerNumberByPort[1]] = 0;
        updateCharacterSelectProcessCode(1, CHAR_SELECT_PROCESS_CAP_LOAD);
        g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_2_PLAYER_GAME;
#if VERSION >= VERSION_JP
        g_TeamManagement.capSS_isRandomizingCursor[1] = FALSE;
        charSelectStruct.randomTimer[1] = -1;
        if (menuCursors[MENU_CURSOR_CAPTAIN] == 0) {
            menuCursors[MENU_CURSOR_CAPTAIN + 1] = 1;
        } else {
            menuCursors[MENU_CURSOR_CAPTAIN + 1] = 0;
        }
#else // the demos don't stop a random choice, and put the new cursor on Wario when the first player is pressing something
        if (Static_Stats_Tables.controllerInputs[0].currentHeldInput != 0 || Static_Stats_Tables.controllerInputs[0].newInput != 0 ||
            Static_Stats_Tables.controllerInputs[0].processedInput != 0) {
            if (menuCursors[MENU_CURSOR_CAPTAIN] != CHAR_ID_WARIO) {
                for (i = 0; i < NUM_CAPTAINS; i++) {
                    if (mapCaptainCursorPositionToCharID[i] == CHAR_ID_WARIO) {
                        menuCursors[MENU_CURSOR_CAPTAIN + 1] = i;
                    }
                }
            } else {
                menuCursors[MENU_CURSOR_CAPTAIN + 1] = mapCaptainCursorPositionToCharID[0];
            }
        } else if (menuCursors[MENU_CURSOR_CAPTAIN] == 0) {
            for (i = 0; i < NUM_CAPTAINS; i++) {
                if (mapCaptainCursorPositionToCharID[i] == CHAR_ID_WARIO) {
                    menuCursors[MENU_CURSOR_CAPTAIN + 1] = i;
                }
            }
        } else {
            menuCursors[MENU_CURSOR_CAPTAIN + 1] = 0;
        }
#endif
        charSelectStruct.markerVariant[Static_Stats_Tables.playerNumberByPort[1]] = 0;
        switch (Static_Stats_Tables.playerNumberByPort[1]) {
        case 0:
            captainGrid_setCursors(0, menuCursors[MENU_CURSOR_CAPTAIN + 1], -1, -1, -1);
            break;
        case 1:
            captainGrid_setCursors(0, -1, menuCursors[MENU_CURSOR_CAPTAIN + 1], -1, -1);
            break;
        case 2:
            captainGrid_setCursors(0, -1, -1, menuCursors[MENU_CURSOR_CAPTAIN + 1], -1);
            break;
        case 3:
            captainGrid_setCursors(0, -1, -1, -1, menuCursors[MENU_CURSOR_CAPTAIN + 1]);
            break;
        }
        prev = -1;
        while (!captainSelect_requestModelLoadWhenCursorRests(menuCursors[MENU_CURSOR_CAPTAIN + 1], prev, 1, 1)) {
            prev = menuCursors[MENU_CURSOR_CAPTAIN + 1];
        }
        Static_Stats_Tables.gameSettingsInitialized = 0;
        if (cssWork.zMenuOpen[1] != 0) {
            cssWork.zMenuOpen[1] = 0;
#if VERSION >= VERSION_JP // no sound in the demos
            sndFXStartEx(MENU_SFX_CANCEL, menuFxVolumes[MENU_SFX_CANCEL - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
#endif
        }
        Static_Stats_Tables.controllerInputs[1].currentHeldInput = Static_Stats_Tables.controllerInputs[1].newInput = Static_Stats_Tables.controllerInputs[1].processedInput = 0;
#if VERSION < VERSION_JP // the demos keep only A and B of the first player's input
        Static_Stats_Tables.controllerInputs[0].currentHeldInput &= INPUT_BUTTON_A | INPUT_BUTTON_B;
        Static_Stats_Tables.controllerInputs[0].newInput = Static_Stats_Tables.controllerInputs[0].currentHeldInput;
        Static_Stats_Tables.controllerInputs[0].processedInput = Static_Stats_Tables.controllerInputs[0].currentHeldInput;
#endif
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[MENU_SFX_CONFIRM - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
    }
}

static inline f32 stepValueDown(f32 v) {
    f32 t = 320.0f + v;
    t -= 0.1;
    return t - 320.0f;
}

static inline f32 stepValueUp(f32 v) {
    f32 t = 320.0f + v;
    t += 0.1;
    return t - 320.0f;
}

// .text:0x00014574 size:0x21C mapped:0x80653608
void captainSelect_debugMoveCamera(controllerInputStruct *input) {
    if (input->processedInput & INPUT_BUTTON_UP) {
        if (input->currentHeldInput & INPUT_BUTTON_B) {
            captainSelectCamera.eye.x += 0.1f;
        } else if (input->currentHeldInput & INPUT_BUTTON_A) {
            captainSelectCamera.eye.y += 1.0f;
        } else if (input->currentHeldInput & INPUT_BUTTON_X) {
            captainSelectCamera.eye.z += 0.1f;
        }
        return;
    }
    if (input->processedInput & INPUT_BUTTON_DOWN) {
        if (input->currentHeldInput & INPUT_BUTTON_B) {
            captainSelectCamera.eye.x -= 0.1f;
        } else if (input->currentHeldInput & INPUT_BUTTON_A) {
            captainSelectCamera.eye.y -= 0.1f;
        } else if (input->currentHeldInput & INPUT_BUTTON_X) {
            captainSelectCamera.eye.z -= 0.1f;
        }
        return;
    }
    if (input->processedInput & INPUT_BUTTON_LEFT) {
        if (input->currentHeldInput & INPUT_BUTTON_B) {
            captainModelScreenOffsets[0][0] = stepValueDown(captainModelScreenOffsets[0][0]);
        } else if (input->currentHeldInput & INPUT_BUTTON_A) {
            captainModelScreenOffsets[0][1] = stepValueDown(captainModelScreenOffsets[0][1]);
        }
        return;
    }
    if (input->processedInput & INPUT_BUTTON_RIGHT) {
        if (input->currentHeldInput & INPUT_BUTTON_B) {
            captainModelScreenOffsets[0][0] = stepValueUp(captainModelScreenOffsets[0][0]);
        } else if (input->currentHeldInput & INPUT_BUTTON_A) {
            captainModelScreenOffsets[0][1] = stepValueUp(captainModelScreenOffsets[0][1]);
        }
    }
}
