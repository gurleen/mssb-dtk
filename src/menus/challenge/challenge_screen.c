#include "menus/challenge/challenge_screen.h"
#include "main/sound/jukebox.h"
#include "menus/challenge/challenge_work.h"
#include "menus/challenge/challenge_tables.h"
#include "main/challenge/unlocks.h"
#include "static/menu_control.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/text/text.h"
#include "Dolphin/GX/GXFrameBuffer.h"
#include "Dolphin/pad.h"
#include "game/challenge/challenge_state.h"
#include "game/challenge/star_mission_data.h"
#include "main/sound/sound_setup.h"
#include "main/system/scene_task_list.h"
#include "menus/challenge/challenge_message.h"
#include "menus/challenge/challenge_script.h"
#include "menus/challenge/challenge_common.h"
#include "menus/dictionary/dictionary.h"
#include "menus/challenge/challenge_map_actors.h"
#include "menus/challenge/challenge_map_models.h"
#include "HugeAnimStruct.h"
#include "game/match_setup/match_loading.h"
#include "main/ui/scene_transition.h"
#include "main/file/assets.h"
#include "main/file/dvd_cancel.h"
#include "menus/system/menu_work_buffer.h"
#include "main/challenge/challenge_progress.h"
#include "main/effects/frame_effect_hooks.h"
#include "main/effects/hand_foot_effects.h"
#include "main/file/dvdsys.h"
#include "main/frontend/mb_subfunc.h"
#include "main/graphics/texture_header.h"
#include "main/model/model.h"
#include "main/sound/menu_sound.h"
#include "main/system/memory_stack.h"
#include "menus/challenge/challenge_board.h"
#include "menus/challenge/challenge_movie.h"
#include "menus/challenge/challenge_save_select_ui.h"
#include "menus/challenge/challenge_windows.h"
#include "Dolphin/stl.h"


MatchFileDescriptor teamStarModelFileDescriptorMenus[1] = {
    { ASSET_PROP_TEAM_STAR },
};
TeamStarTexture *challengeTeamStarModel = &teamStarTexture;
GXColor lbl_2_data_4BA4 = { 0x11, 0x77, 0x55, 0x00 };
u8 challengeModeCopyClearColor[0xC] = {
    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x02, 0x01, 0x00, 0x00,
};


#define DRAW_STATE(node) (*(s8 *)&(node)->unk_28)
#define SCENE_STATE (menuControlPtr->sceneState)

#define DEBUG_PAD (g_PadInput[menuWork->activePort])
#define CHALLENGE challengeState
#define CHALLENGE_BYTES ((u8 *)CHALLENGE)
#define SCOUT_COUNT(character) (*(s8 *)&(character)->scoutFlagsAchieved)
#define SCOUT_REQUIRED(character) ((character)->scoutFlagPointer->flagsRequired[CHALLENGE->difficulty][CHALLENGE->captain])

typedef enum ChallengeDebugScoutPhase {
    DEBUG_SCOUT_PHASE_SETUP = 0,
    DEBUG_SCOUT_PHASE_EDIT = 1,
    DEBUG_SCOUT_PHASE_CLOSE = 2,
} ChallengeDebugScoutPhase;

typedef enum ChallengeDebugMissionsState {
    DEBUG_MISSIONS_STATE_SETUP = 0,
    DEBUG_MISSIONS_STATE_CHARACTERS = 1,
    DEBUG_MISSIONS_STATE_MISSIONS = 2,
    DEBUG_MISSIONS_STATE_CLOSE = 3,
} ChallengeDebugMissionsState;

typedef enum ChallengeLoadMapFilesStep {
    LOAD_MAP_FILES_START,
    LOAD_MAP_FILES_WAIT_TEXT,
    LOAD_MAP_FILES_TEXTURES,
    LOAD_MAP_FILES_MENU_BARS,
    LOAD_MAP_FILES_FINISH,
} ChallengeLoadMapFilesStep;

typedef enum ChallengeLoadScreenFilesStep {
    LOAD_SCREEN_FILES_START,
    LOAD_SCREEN_FILES_WAIT_TEXT,
    LOAD_SCREEN_FILES_TEXTURES,
    LOAD_SCREEN_FILES_MENU_BARS,
    LOAD_SCREEN_FILES_STADIUM_PREVIEWS,
    LOAD_SCREEN_FILES_CAPTAIN_FILES,
    LOAD_SCREEN_FILES_FINISH,
} ChallengeLoadScreenFilesStep;

typedef enum ChallengeLoadFontStep {
    LOAD_FONT_START = 0,
    // 1 only moves on to the finish step, so it stays a number.
    LOAD_FONT_FINISH = 6,
} ChallengeLoadFontStep;

typedef enum ChallengeLoadMapModelsStep {
    LOAD_MAP_MODELS_START,
    LOAD_MAP_MODELS_WAIT_ACTORS,
    LOAD_MAP_MODELS_LOAD_MAP,
    LOAD_MAP_MODELS_WAIT_MAP,
    // 4 to 11 are never set in this task, so they stay numbers.
    LOAD_MAP_MODELS_FINISH = 12,
} ChallengeLoadMapModelsStep;

typedef enum ChallengeLoadTeamStarStep {
    TEAM_STAR_LOAD_START,
    TEAM_STAR_WAIT_LOAD,
    TEAM_STAR_CONVERT,
    TEAM_STAR_FINISH,
} ChallengeLoadTeamStarStep;

static inline ChallengeMapNode *challengeMapNode(s32 index) {
    // Without the cast the compiler adds the node array's offset separately.
    return &((ChallengeMapNode *)CHALLENGE->mapNodes)[index];
}

// .text:0x0001CF94 size:0x4AC mapped:0x8065C028
void challengeDebug_editScoutFlagsTask(void) {
    ChallengeTask *node = (ChallengeTask *)currentDrawingItem;
    ChallengeTrackingStruct *character;
    s32 j;
    s32 i;

    switch (node->phase) {
    case DEBUG_SCOUT_PHASE_SETUP:
        menuWork->debugCharacterRow = 0;
        menuWork->debugCharacterScroll = 0;
        menuWork->debugCharacterCount = NUM_CHOOSABLE_CHARACTERS;
        node->phase = DEBUG_SCOUT_PHASE_EDIT;
        break;
    case DEBUG_SCOUT_PHASE_EDIT:
        if (DEBUG_PAD.rep == INPUT_BUTTON_UP || DEBUG_PAD.rep == INPUT_BUTTON_DOWN) {
            menuList_moveCursor(&menuWork->debugCharacterRow, &menuWork->debugCharacterScroll, menuWork->debugCharacterCount, 10, 9);
        }
        menuWork->debugCharacter = menuWork->debugCharacterRow + menuWork->debugCharacterScroll;
        character = &CHALLENGE->characters[menuWork->debugCharacter];
        if (DEBUG_PAD.rep & INPUT_BUTTON_LEFT) {
            if (SCOUT_COUNT(character) > 0 && SCOUT_COUNT(character) != SCOUT_REQUIRED(character)) {
                SCOUT_COUNT(character)--;
            }
        } else if (DEBUG_PAD.rep & INPUT_BUTTON_RIGHT) {
            if (SCOUT_COUNT(character) < SCOUT_REQUIRED(character)) {
                SCOUT_COUNT(character)++;
            }
        }
        if (DEBUG_PAD.trg & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            node->timer = 16;
            node->phase = DEBUG_SCOUT_PHASE_CLOSE;
        }
        if (DEBUG_PAD.trg & INPUT_TRIGGER_L) {
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                character = &CHALLENGE->characters[i];
                for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
                    if (SCOUT_REQUIRED(character) != 0) {
                        SCOUT_COUNT(character) = 0;
                    }
                }
                CHALLENGE->recruitedChar[i] = FALSE;
                character->recruitmentStatus = CHALLENGE_RECRUITMENT_CD_NOT_RECRUITED;
            }
        } else if (DEBUG_PAD.trg & INPUT_TRIGGER_R) {
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                character = &CHALLENGE->characters[i];
                for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
                    if (SCOUT_REQUIRED(character) != 0) {
                        SCOUT_COUNT(character) = SCOUT_REQUIRED(character);
                    }
                }
            }
        }
        break;
    case DEBUG_SCOUT_PHASE_CLOSE:
        node->parent->childResult = 1;
        removeCurrentDrawingItem();
        node->phase = DEBUG_SCOUT_PHASE_SETUP;
        break;
    }
}

// .text:0x0001C860 size:0x734 mapped:0x8065B8F4
void challengeDebug_editStarMissionsTask(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    ChallengeTrackingStruct *character;
    CharStaticIndex *entry;
    E(s16, STAR_MISSION_TYPE) mission;
    s32 j;
    s32 i;
    int completed;
    int available;
    u8 row;
    E(u8, BOOL) hasMissions;

    switch (DRAW_STATE(node)) {
    case DEBUG_MISSIONS_STATE_SETUP:
        menuWork->debugCharacterRow = 0;
        menuWork->debugCharacterScroll = 0;
        menuWork->debugMissionRow = 0;
        menuWork->debugMissionScroll = 0;
        menuWork->debugCharacterCount = NUM_CHOOSABLE_CHARACTERS;
        menuWork->debugMissionCount = STAR_MISSIONS_PER_CHARACTER;
        DRAW_STATE(node) = DEBUG_MISSIONS_STATE_CHARACTERS;
        break;
    case DEBUG_MISSIONS_STATE_CHARACTERS:
        if (DEBUG_PAD.rep == INPUT_BUTTON_UP || DEBUG_PAD.rep == INPUT_BUTTON_DOWN) {
            menuList_moveCursor(&menuWork->debugCharacterRow, &menuWork->debugCharacterScroll, menuWork->debugCharacterCount, 10, 9);
        }
        menuWork->debugCharacter = menuWork->debugCharacterRow + menuWork->debugCharacterScroll;
        if (DEBUG_PAD.trg & INPUT_BUTTON_A) {
            DRAW_STATE(node) = DEBUG_MISSIONS_STATE_MISSIONS;
        } else if (DEBUG_PAD.trg & INPUT_BUTTON_B) {
            DRAW_STATE(node) = DEBUG_MISSIONS_STATE_CLOSE;
        }
        if (DEBUG_PAD.trg & INPUT_TRIGGER_L) {
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                character = &CHALLENGE->characters[i];
                if (characterStaticIndexes[i].hasOwnStarMissions == TRUE) {
                    for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
                        if (starMissionRequirementsTable[characterStaticIndexes[i].requirementRow][j].type !=
                            STAR_MISSION_TYPE_NONE) {
                            character->inGameMissionTracker[j].starMissionStatus = STAR_MISSION_TRACKING_NOT_COMPLETED;
                        }
                    }
                }
            }
        } else if (DEBUG_PAD.trg & INPUT_TRIGGER_R) {
            for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                character = &CHALLENGE->characters[i];
                if (characterStaticIndexes[i].hasOwnStarMissions == TRUE) {
                    for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
                        if (starMissionRequirementsTable[characterStaticIndexes[i].requirementRow][j].type !=
                            STAR_MISSION_TYPE_NONE) {
                            character->inGameMissionTracker[j].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                    }
                }
            }
        }
        break;
    case DEBUG_MISSIONS_STATE_MISSIONS:
        if (DEBUG_PAD.rep == INPUT_BUTTON_UP || DEBUG_PAD.rep == INPUT_BUTTON_DOWN) {
            menuList_moveCursor(&menuWork->debugMissionRow, &menuWork->debugMissionScroll, menuWork->debugMissionCount, 10, 9);
        }
        menuWork->debugMission = menuWork->debugMissionRow + menuWork->debugMissionScroll;
        completed = countStarMissionsCompleted(menuWork->debugCharacter);
        available = countCharacterStarMissions(menuWork->debugCharacter);
        character = &CHALLENGE->characters[menuWork->debugCharacter];
        if ((DEBUG_PAD.trg & (INPUT_BUTTON_A | INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) &&
            completed != available && characterStaticIndexes[menuWork->debugCharacter].hasOwnStarMissions == TRUE) {
            hasMissions = characterStaticIndexes[menuWork->debugCharacter].hasOwnStarMissions;
            entry = &characterStaticIndexes[menuWork->debugCharacter];
            mission = starMissionRequirementsTable[entry->requirementRow][menuWork->debugMission].type;
            if ((s32)hasMissions == TRUE && mission != STAR_MISSION_TYPE_NONE) {
                if (STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[menuWork->debugMission].starMissionStatus)) {
                    character->inGameMissionTracker[menuWork->debugMission].starMissionStatus =
                        STAR_MISSION_TRACKING_NOT_COMPLETED;
                } else {
                    character->inGameMissionTracker[menuWork->debugMission].starMissionStatus =
                        STAR_MISSION_TRACKING_COMPLETED_SAVED;
                }
                countStarMissionsCompleted(menuWork->debugCharacter);
            }
        } else if (DEBUG_PAD.trg & INPUT_BUTTON_B) {
            DRAW_STATE(node) = DEBUG_MISSIONS_STATE_CHARACTERS;
        }
        if (DEBUG_PAD.trg & INPUT_TRIGGER_L) {
            for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
                row = characterStaticIndexes[menuWork->debugCharacter].requirementRow;
                if (characterStaticIndexes[menuWork->debugCharacter].hasOwnStarMissions == TRUE &&
                    starMissionRequirementsTable[row][j].type != STAR_MISSION_TYPE_NONE) {
                    character->inGameMissionTracker[j].starMissionStatus = STAR_MISSION_TRACKING_NOT_COMPLETED;
                }
            }
        } else if (DEBUG_PAD.trg & INPUT_TRIGGER_R) {
            for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++) {
                row = characterStaticIndexes[menuWork->debugCharacter].requirementRow;
                if (characterStaticIndexes[menuWork->debugCharacter].hasOwnStarMissions == TRUE &&
                    starMissionRequirementsTable[row][j].type != STAR_MISSION_TYPE_NONE) {
                    character->inGameMissionTracker[j].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_SAVED;
                }
            }
        }
        break;
    case DEBUG_MISSIONS_STATE_CLOSE:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        DRAW_STATE((removeCurrentDrawingItem(), node)) = DEBUG_MISSIONS_STATE_SETUP;
        break;
    }
}

// .text:0x0001C714 size:0x14C mapped:0x8065B7A8
void challenge_markCaptainAreaBeaten(s32 idx) {
    ChallengeState *challenge;
    ChallengeMapNode *record;
    s32 i;
    u32 mask;

    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
        record = challengeMapNode(i);
        if (idx == record->area && (record->state == CHALLENGE_NODE_STATE_LOCKED || record->state == CHALLENGE_NODE_STATE_OPEN)) {
            if (record->eventKind == CHALLENGE_NODE_CAPTAIN && CHALLENGE->captain != idx) {
                if (CHALLENGE->captain == CHALLENGE_CAPTAIN_BOWSER) {
                    record->state = CHALLENGE_NODE_STATE_DONE;
                } else {
                    record->state = CHALLENGE_NODE_STATE_OPEN;
                }
            } else {
                record->state = CHALLENGE_NODE_STATE_OPEN;
            }
            record = challengeMapNode(i);
            if (record->eventKind == CHALLENGE_NODE_EMPTY) {
                record->state = CHALLENGE_NODE_STATE_OPEN;
            }
        }
        record = challengeMapNode(i);
        if (record->area == 6 || record->area == 7 || record->area == 8) {
            record->state = CHALLENGE_NODE_STATE_OPEN;
            CHALLENGE->areaOpen[6] = TRUE;
            CHALLENGE->areaOpen[7] = TRUE;
            CHALLENGE->areaOpen[8] = TRUE;
        }
    }
    CHALLENGE->areaOpen[idx] = TRUE;
    challenge = CHALLENGE;
    if (CHALLENGE->captain == idx) {
        return;
    }
    mask = 1U << idx;
    if (challenge->captainsBeatenBits & mask) {
        return;
    }
    challenge->stage++;
    challenge = CHALLENGE;
    challenge->captainsBeatenBits |= mask;
}

// .text:0x0001C5C8 size:0x14C mapped:0x8065B65C
void challenge_setCaptainBeaten(s32 idx) {
    ChallengeState *challenge;
    ChallengeMapNode *record;
    s32 i;
    u32 mask;

    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
        record = challengeMapNode(i);
        if (idx == record->area && (record->state == CHALLENGE_NODE_STATE_LOCKED || record->state == CHALLENGE_NODE_STATE_OPEN)) {
            if (record->eventKind == CHALLENGE_NODE_CAPTAIN && CHALLENGE->captain != idx) {
                if (CHALLENGE->captain == CHALLENGE_CAPTAIN_BOWSER) {
                    record->state = CHALLENGE_NODE_STATE_DONE;
                } else {
                    record->state = CHALLENGE_NODE_STATE_BEATEN;
                }
            } else {
                record->state = CHALLENGE_NODE_STATE_OPEN;
            }
            record = challengeMapNode(i);
            if (record->eventKind == CHALLENGE_NODE_EMPTY) {
                record->state = CHALLENGE_NODE_STATE_OPEN;
            }
        }
        record = challengeMapNode(i);
        if (record->area == 6 || record->area == 7 || record->area == 8) {
            record->state = CHALLENGE_NODE_STATE_OPEN;
            CHALLENGE->areaOpen[6] = TRUE;
            CHALLENGE->areaOpen[7] = TRUE;
            CHALLENGE->areaOpen[8] = TRUE;
        }
    }
    CHALLENGE->areaOpen[idx] = TRUE;
    challenge = CHALLENGE;
    if (CHALLENGE->captain == idx) {
        return;
    }
    mask = 1U << idx;
    if (challenge->captainsBeatenBits & mask) {
        return;
    }
    challenge->stage++;
    challenge = CHALLENGE;
    challenge->captainsBeatenBits |= mask;
}

// .text:0x0001C504 size:0xC4 mapped:0x8065B598
void challenge_markMinigameAreaBeaten(s32 idx) {
    s32 i;

    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
        if (idx == challengeMapNode(i)->area &&
            (challengeMapNode(i)->state == CHALLENGE_NODE_STATE_LOCKED || challengeMapNode(i)->state == CHALLENGE_NODE_STATE_OPEN)) {
            if (CHALLENGE->captain == CHALLENGE_CAPTAIN_BOWSER) {
                if (challengeMapNode(i)->eventKind == CHALLENGE_NODE_MINIGAME) {
                    challengeMapNode(i)->state = CHALLENGE_NODE_STATE_DONE;
                } else {
                    challengeMapNode(i)->state = CHALLENGE_NODE_STATE_OPEN;
                }
            } else {
                challengeMapNode(i)->state = CHALLENGE_NODE_STATE_OPEN;
            }
        }
    }
    CHALLENGE->areaOpen[idx] = TRUE;
    if (!(CHALLENGE->minigameOpponentsBeatenBits & (1U << idx))) {
        CHALLENGE->minigameOpponentsBeatenCount++;
        CHALLENGE->minigameOpponentsBeatenBits |= 1U << idx;
    }
}

// .text:0x0001C490 size:0x74 mapped:0x8065B524
void challenge_hideMapHud(void) {
    HIDE_GROUP(MAP_GROUP_HUD_PORTRAIT) = 1;
    HIDE_GROUP(MAP_GROUP_HUD_44) = 1;
    HIDE_GROUP(MAP_GROUP_HUD_COINS) = 1;
    HIDE_GROUP(MAP_GROUP_HUD_HELD_ITEM) = 1;
    SHOW_GROUP(MAP_GROUP_HUD_PORTRAIT) = 0;
    SHOW_GROUP(MAP_GROUP_HUD_44) = 0;
    SHOW_GROUP(MAP_GROUP_HUD_COINS) = 0;
    SHOW_GROUP(MAP_GROUP_HUD_HELD_ITEM) = 0;
}

// .text:0x0001C41C size:0x74 mapped:0x8065B4B0
void challenge_showMapHud(void) {
    SHOW_GROUP(MAP_GROUP_HUD_PORTRAIT) = 1;
    SHOW_GROUP(MAP_GROUP_HUD_44) = 1;
    SHOW_GROUP(MAP_GROUP_HUD_COINS) = 1;
    SHOW_GROUP(MAP_GROUP_HUD_HELD_ITEM) = 1;
    HIDE_GROUP(MAP_GROUP_HUD_PORTRAIT) = 0;
    HIDE_GROUP(MAP_GROUP_HUD_44) = 0;
    HIDE_GROUP(MAP_GROUP_HUD_COINS) = 0;
    HIDE_GROUP(MAP_GROUP_HUD_HELD_ITEM) = 0;
}

// .text:0x0001C3A8 size:0x74 mapped:0x8065B43C
void challenge_updateCallLakituPromptGroup(void) {
    if ((s32)menuWork->mapHudShown == 1) {
        SHOW_GROUP(MAP_GROUP_CALL_LAKITU_PROMPT) = 1;
        HIDE_GROUP(MAP_GROUP_CALL_LAKITU_PROMPT) = 0;
    } else {
        HIDE_GROUP(MAP_GROUP_CALL_LAKITU_PROMPT) = 1;
        SHOW_GROUP(MAP_GROUP_CALL_LAKITU_PROMPT) = 0;
    }
}

// .text:0x0001C33C size:0x6C mapped:0x8065B3D0
void challenge_assertStateValid(void) {
    ChallengeState *p = CHALLENGE;
    s16 v;

    if (p->captain >= CHALLENGE_CAPTAIN_COUNT) {
        while (TRUE) {}
    }
    if (p->difficulty >= CHALLENGE_DIFFICULTY_COUNT) {
        while (TRUE) {}
    }
    v = p->coins;
    if (v < 0 || v > CHALLENGE_MAX_COINS) {
        while (TRUE) {}
    }
    if (menuControlPtr->sceneMode != CHALLENGE_SCENE_MINIGAME) {
        return;
    }
    if (p->minigameOpponent >= CHALLENGE_MINIGAME_OPPONENT_COUNT) {
        while (TRUE) {}
    }
}

// .text:0x0001C244 size:0xF8 mapped:0x8065B2D8
typedef struct TextScanEntry {
    void *ptr;
    u8 _04[0x0A];
    s16 index;
    u8 _10[0x08];
} TextScanEntry;

void challenge_scanUpperMenuGroups(void) {
    TextScanEntry (*banks)[864] = (TextScanEntry (*)[864])largeMenuTable;
    s32 bank;
    s32 slot;

    for (bank = 0; bank < 70; bank++) {
        for (slot = 0; slot < 864; slot++) {
            if (bank >= 35 && slot >= 100 && banks[bank][slot].ptr != NULL) {
                return;
            }
        }
    }
}

// .text:0x0001C21C size:0x28 mapped:0x8065B2B0
void fn_2_1C21C(void) {
    u8 buf[0x18];

    mapActor_getPos(MAP_ACTOR_PLAYER, buf);
}

// .text:0x0001C0D4 size:0x148 mapped:0x8065B168
void challenge_initWork(void) {
    Static_MSSB_Data *stats = &Static_Stats_Tables;
    s32 i;

    menuControlPtr->_34 = 1;
    memset(&menuWorkBuffer, 0, sizeof(menuWorkBuffer));
    for (i = 0; i < (s32)ARRAY_COUNT(menuWork->actorAnims); i++) {
        menuWork->actorAnims[i] = -1;
    }
    menuTables_reset();
    CHALLENGE->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
    menuWork->_1976D6 = 0;
    menuWork->_197833 = 0;
    largeMenuTable->closeRequested = 0;
    menuWork->_197838 = 0;
    menuWork->_197835 = 0;
    g_d_GameSettings.StadiumID = STADIUM_ID_MARIO_STADIUM;
    menuWork->activePort = stats->playerNumberByPort[0];
    menuWork->cameraUnbounded = 0;
}

// .text:0x0001BFD0 size:0x104 mapped:0x8065B064
void challenge_unloadScreenFiles(void) {
    stopMenuStream(0xA);
    menuWork->slotTaskExit = 1;
    menuWork->mapTaskExit = 1;
    menuWork->_1976D6 = 0;
    CHALLENGE->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
    if (menuWork->skipHeapRestore == 0) {
        restoreMenuHeapMarks();
    }
    resetGameStadiumStateOnExit();
    popAllButCommonSoundGroup();
    freeMemoryBlock(audioFileDescriptors.files[0x26]);
    if (CHALLENGE->isEndingScene != 0) {
        freeChallengeCaptainFiles();
        freeStadiumPreviews();
        freeMenuBars();
    } else {
        freeMenuBars();
    }
    freeChallengeMapTextures();
    if (screenTextArray.textBanks[TEXT_BANK_CHALLENGE] != NULL) {
        freeMemoryBlock(screenTextArray.textBanks[TEXT_BANK_CHALLENGE]);
        screenTextArray.textBanks[TEXT_BANK_CHALLENGE] = NULL;
    }
    menuControlPtr->_34 = 0;
}

// .text:0x0001BF50 size:0x80 mapped:0x8065AFE4
void challenge_unloadEndingFiles(void) {
    stopMenuStream(DEMO_VALUE(0xA, 0xD));
    menuWork->slotTaskExit = 1;
    menuWork->mapTaskExit = 1;
    menuWork->_1976D6 = 0;
    CHALLENGE->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
    freeMenuFont();
    menuControlPtr->_34 = 0;
}

static inline BOOL shouldChangeChallengeScene(void) {
    BOOL change = FALSE;

    if (menuControlPtr->sceneMode == CHALLENGE_SCENE_MATCH) {
        challenge_applyCaptainMatchResult();
        if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
            if (CHALLENGE->captain == CHALLENGE_CAPTAIN_BOWSER) {
                if (challenge_isBowserCampaignComplete() != 0) {
                    change = TRUE;
                }
            } else if (CHALLENGE->captainsBeatenBits & (1 << CHALLENGE_CAPTAIN_BOWSER)) {
                change = TRUE;
            }
        }
    }
    return change != FALSE;
}

// menuControlPtr->sceneState of challengeModeScreen, until challenge_boardMain takes over with its own states.
enum {
    SCREEN_INIT = 0,
    SCREEN_WAIT_CHILD = 1, // nothing here goes to it
    SCREEN_STEP_2 = 2, // these two do nothing
    SCREEN_STEP_3 = 3,
    SCREEN_CHECK_ENDING = 4, // a won last match goes to the ending: movie and credits first on the hardest difficulty
    SCREEN_ENDING_MOVIE = 5,
    SCREEN_WAIT_ENDING_MOVIE = 6,
    SCREEN_START_CREDITS = 7,
    SCREEN_CREDITS = 8,
    SCREEN_WAIT_CREDITS = 9,
    SCREEN_UNLOAD_CREDITS = 10,
    SCREEN_WAIT_UNLOAD_CREDITS = 11,
    SCREEN_LOAD_FILES = 12,
    SCREEN_WAIT_LOAD_FILES = 13,
    SCREEN_LOAD_SOUNDS = 14,
    SCREEN_WAIT_LOAD_SOUNDS = 15,
    SCREEN_START_MODE = 18,
    SCREEN_WAIT_OPENING = 19,
    SCREEN_LOAD_MAP_MODELS = 20, // nothing here goes to it: challenge_boardMain loads the models
    SCREEN_WAIT_LOAD_MAP_MODELS = 21,
    SCREEN_LOAD_STAR_MODEL = 22,
    SCREEN_GO_TO_BOARD = 23,
};

// .text:0x0001B7B4 size:0x79C mapped:0x8065A848
void challengeModeScreen(void) {
    Static_MSSB_Data *stats;
    GameInitVariables *settings;
    DrawingSceneStruct *node;
    DrawingSceneStruct *fresh;

    node = currentDrawingItem;
    settings = &g_d_GameSettings;
    stats = &Static_Stats_Tables;
    menuWork = &menuWorkBuffer;
    challengeState = &g_Challenge;
    mapActorsPtr = g_Challenge.mapActors;
    superstarFlagsPtr = (UnlockFlags *)superstarUnlocked;
    menuControlPtr = &g_MenuControl;
    largeMenuTable = &menuWorkBuffer.large;
    smallMenuTable = &menuWorkBuffer.small;
    hugeAnimStructPtr = &hugeAnimStruct;
    switch (SCENE_STATE) {
    case SCREEN_INIT:
        fn_8006C488();
        resetGameStadiumStateOnExit();
        challenge_initWork();
        setTextSkipPorts(0, -1, -1, -1);
        SCENE_STATE = SCREEN_STEP_2;
        break;
    case SCREEN_WAIT_CHILD:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_STEP_2;
        }
        break;
    case SCREEN_STEP_2:
        SCENE_STATE = SCREEN_STEP_3;
        break;
    case SCREEN_STEP_3:
        SCENE_STATE = SCREEN_CHECK_ENDING;
        break;
    case SCREEN_CHECK_ENDING:
        CHALLENGE->isEndingScene = shouldChangeChallengeScene();
        if (CHALLENGE->isEndingScene == 0) {
            SCENE_STATE = SCREEN_LOAD_FILES;
        } else {
            GXSetCopyClear(*(GXColor *)challengeModeCopyClearColor, 0xFFFFFF);
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
            if (CHALLENGE->difficulty >= CHALLENGE_HARDEST_DIFFICULTY) {
                if (loadMenuFont() == TRUE) {
                    SCENE_STATE = SCREEN_ENDING_MOVIE;
                }
            } else {
                SCENE_STATE = SCREEN_LOAD_FILES;
            }
        }
        break;
    case SCREEN_ENDING_MOVIE:
        fresh = insertSceneTask(challenge_playMovie3Task, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        SCENE_STATE = SCREEN_WAIT_ENDING_MOVIE;
        break;
    case SCREEN_WAIT_ENDING_MOVIE:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_START_CREDITS;
        }
        break;
    case SCREEN_START_CREDITS:
        largeMenuTable->closeRequested = 0;
        smallMenuTable->closeRequested = 0;
        menuTables_reset();
        challengeCredits_startUI();
        SCENE_STATE = SCREEN_CREDITS;
        break;
    case SCREEN_CREDITS:
#if VERSION >= VERSION_JP // the demos have no music here
        playStream(13);
#endif
        fresh = insertSceneTask(challenge_endingTextTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        SCENE_STATE = SCREEN_WAIT_CREDITS;
        break;
    case SCREEN_WAIT_CREDITS:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_UNLOAD_CREDITS;
        }
        break;
    case SCREEN_UNLOAD_CREDITS:
        fresh = insertSceneTask(challenge_unloadEndingTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        SCENE_STATE = SCREEN_WAIT_UNLOAD_CREDITS;
        break;
    case SCREEN_WAIT_UNLOAD_CREDITS:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_LOAD_FILES;
        }
        break;
    case SCREEN_LOAD_FILES:
        if (CHALLENGE->isEndingScene == 0) {
            fresh = insertSceneTask(challenge_loadMapFilesTask, 2);
            DRAW_STATE(fresh) = 0;
            node->state = 0;
            SCENE_STATE = SCREEN_WAIT_LOAD_FILES;
        } else {
            fresh = insertSceneTask(challenge_loadScreenFilesTask, 2);
            DRAW_STATE(fresh) = 0;
            node->state = 0;
            SCENE_STATE = SCREEN_WAIT_LOAD_FILES;
        }
        break;
    case SCREEN_WAIT_LOAD_FILES:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_LOAD_SOUNDS;
        }
        break;
    case SCREEN_LOAD_SOUNDS:
        startAudioFileLoaderTask(0x26, pushChallengeSoundGroup);
        node->state = 0;
        SCENE_STATE = SCREEN_WAIT_LOAD_SOUNDS;
        break;
    case SCREEN_WAIT_LOAD_SOUNDS:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_START_MODE;
        }
        break;
    case SCREEN_START_MODE:
        switch (menuControlPtr->sceneMode) {
        case CHALLENGE_SCENE_NEW:
            CHALLENGE->captain = challenge_captainFromCharID(stats->captainSelectedID[0]);
            CHALLENGE->captainCharID = challengeCaptainCharIDs[CHALLENGE->captain];
            if (CHALLENGE->fileCleared == 0) {
                CHALLENGE->_1605 = 0;
                challenge_initNewGame();
                challenge_initShownMissions();
            } else {
                challenge_initNewGameKeepItems();
                challenge_restoreCarryOver();
                challenge_linkScoutFlagTables();
                challenge_initShownMissions();
                challenge_resetRecruits();
                challenge_updateSuperstars();
            }
            fresh = insertSceneTask(challenge_openingTask, 2);
            DRAW_STATE(fresh) = 0;
            node->state = 0;
            SCENE_STATE = SCREEN_WAIT_OPENING;
            break;
        case CHALLENGE_SCENE_CONTINUE:
            challenge_linkScoutFlagTables();
            SCENE_STATE = SCREEN_GO_TO_BOARD;
            break;
        case 2:
        case CHALLENGE_SCENE_MATCH:
        case CHALLENGE_SCENE_BOWSERJR:
        case CHALLENGE_SCENE_MINIGAME:
        case CHALLENGE_SCENE_TOY_FIELD:
        case 7:
            CHALLENGE->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
            SCENE_STATE = SCREEN_GO_TO_BOARD;
            break;
        case CHALLENGE_SCENE_SAVE:
            CHALLENGE->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
            SCENE_STATE = SCREEN_GO_TO_BOARD;
            break;
        }
        break;
    case SCREEN_WAIT_OPENING:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_GO_TO_BOARD;
        }
        break;
    case SCREEN_LOAD_MAP_MODELS:
        menuWork->actorCount = MAP_ACTOR_HOST_LAST + 1; // the player, Bowser Jr. and the five hosts
        fresh = insertSceneTask(challenge_loadMapModelsTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        SCENE_STATE = SCREEN_WAIT_LOAD_MAP_MODELS;
        break;
    case SCREEN_WAIT_LOAD_MAP_MODELS:
        if (node->state == SCENE_STATE_DONE) {
            SCENE_STATE = SCREEN_LOAD_STAR_MODEL;
        }
        break;
    case SCREEN_LOAD_STAR_MODEL:
        fresh = insertSceneTask(challenge_loadTeamStarModelTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        SCENE_STATE = SCREEN_GO_TO_BOARD;
        break;
    case SCREEN_GO_TO_BOARD:
        if (node->state == SCENE_STATE_DONE) {
            node->state = 0;
            currentDrawingItem->func = challenge_boardMain;
            SCENE_STATE = 0; // BOARD_INIT
        }
        break;
    }
    settings->FrameCountWhileNotAtMainMenu++;
    menuWork->challengeFrames++;
}

// .text:0x0001B6CC size:0xE8 mapped:0x8065A760
void challenge_loadMapFilesTask(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    DrawingSceneStruct *fresh;

    switch (DRAW_STATE(node)) {
    case LOAD_MAP_FILES_START:
        fresh = insertSceneTask(challenge_loadDialogueTextTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        DRAW_STATE(node) = LOAD_MAP_FILES_WAIT_TEXT;
        break;
    case LOAD_MAP_FILES_WAIT_TEXT:
        if (node->state == SCENE_STATE_DONE) {
            DRAW_STATE(node) = LOAD_MAP_FILES_TEXTURES;
        }
        break;
    case LOAD_MAP_FILES_TEXTURES:
        if (loadChallengeMapTextures() == TRUE) {
            DRAW_STATE(node) = LOAD_MAP_FILES_MENU_BARS;
        }
        break;
    case LOAD_MAP_FILES_MENU_BARS:
        if (loadMenuBars() == TRUE) {
            DRAW_STATE(node) = LOAD_MAP_FILES_FINISH;
        }
        break;
    case LOAD_MAP_FILES_FINISH:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        DRAW_STATE(node) = LOAD_MAP_FILES_START;
        break;
    }
}

// .text:0x0001B5C0 size:0x10C mapped:0x8065A654
void challenge_loadScreenFilesTask(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    DrawingSceneStruct *fresh;

    switch (DRAW_STATE(node)) {
    case LOAD_SCREEN_FILES_START:
        fresh = insertSceneTask(challenge_loadDialogueTextTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        DRAW_STATE(node) = LOAD_SCREEN_FILES_WAIT_TEXT;
        break;
    case LOAD_SCREEN_FILES_WAIT_TEXT:
        if (node->state == SCENE_STATE_DONE) {
            DRAW_STATE(node) = LOAD_SCREEN_FILES_TEXTURES;
        }
        break;
    case LOAD_SCREEN_FILES_TEXTURES:
        if (loadChallengeMapTextures() == 1) {
            DRAW_STATE(node) = LOAD_SCREEN_FILES_MENU_BARS;
        }
        break;
    case LOAD_SCREEN_FILES_MENU_BARS:
        if (loadMenuBars() == 1) {
            DRAW_STATE(node) = LOAD_SCREEN_FILES_STADIUM_PREVIEWS;
        }
        break;
    case LOAD_SCREEN_FILES_STADIUM_PREVIEWS:
        if (loadStadiumPreviews() == 1) {
            DRAW_STATE(node) = LOAD_SCREEN_FILES_CAPTAIN_FILES;
        }
        break;
    case LOAD_SCREEN_FILES_CAPTAIN_FILES:
        if (loadChallengeCaptainFiles() == 1) {
            DRAW_STATE(node) = LOAD_SCREEN_FILES_FINISH;
        }
        break;
    case LOAD_SCREEN_FILES_FINISH:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        DRAW_STATE(node) = LOAD_SCREEN_FILES_START;
        break;
    }
}

// .text:0x0001B52C size:0x94 mapped:0x8065A5C0
void challenge_loadFontTask(void) {
    DrawingSceneStruct *node = currentDrawingItem;

    switch (DRAW_STATE(node)) {
    case LOAD_FONT_START:
        if (loadMenuFont() == TRUE) {
            DRAW_STATE(node) = 1;
        }
        break;
    case 1:
        DRAW_STATE(node) = LOAD_FONT_FINISH;
        break;
    case LOAD_FONT_FINISH:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        DRAW_STATE(node) = LOAD_FONT_START;
        break;
    }
}

// .text:0x0001B314 size:0x218 mapped:0x8065A3A8
void challenge_loadMapModelsTask(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    DrawingSceneStruct *fresh;
    s32 i;

    switch (DRAW_STATE(node)) {
    case LOAD_MAP_MODELS_START:
        menuWork->actorCount = MAP_ACTOR_HOST_LAST + 1; // the player, Bowser Jr. and the five hosts
        fresh = insertSceneTask(mapModels_loadActorsTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        DRAW_STATE(node) = LOAD_MAP_MODELS_WAIT_ACTORS;
        break;
    case LOAD_MAP_MODELS_WAIT_ACTORS:
        if (node->state == SCENE_STATE_DONE) {
            DRAW_STATE(node) = LOAD_MAP_MODELS_LOAD_MAP;
        }
        break;
    case LOAD_MAP_MODELS_LOAD_MAP:
        fresh = insertSceneTask(mapModels_loadMapTask, 2);
        DRAW_STATE(fresh) = 0;
        node->state = 0;
        DRAW_STATE(node) = LOAD_MAP_MODELS_WAIT_MAP;
        break;
    case LOAD_MAP_MODELS_WAIT_MAP:
        if (node->state == SCENE_STATE_DONE) {
            DRAW_STATE(node) = LOAD_MAP_MODELS_FINISH;
        }
        break;
    case 4:
        for (i = 0; i < menuWork->actorCount; i++) {
            mapModels_setActorVisible(i, 1);
            mapActor_setAnim(i, 1);
        }
        DRAW_STATE(node) = 5;
        break;
    case 5:
        updateMenuSceneActors();
        DRAW_STATE(node) = 6;
        break;
    case 6:
        for (i = 0; i < menuWork->actorCount; i++) {
            mapModels_setActorVisible(i, 0);
        }
        updateMenuSceneActors();
        DRAW_STATE(node) = 7;
        break;
    case 7:
        updateMenuSceneActors();
        DRAW_STATE(node) = 8;
        break;
    case 8:
        DRAW_STATE(node) = 9;
        break;
    case 9:
        mapModels_drawObjects();
        DRAW_STATE(node) = 10;
        break;
    case 10:
        for (i = 0; i < 0x1D; i++) {
            fn_2_8ACB0(i, 0);
        }
        mapModels_drawObjects();
        DRAW_STATE(node) = 11;
        break;
    case 11:
        mapModels_drawObjects();
        DRAW_STATE(node) = LOAD_MAP_MODELS_FINISH;
        break;
    case LOAD_MAP_MODELS_FINISH:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        DRAW_STATE(node) = LOAD_MAP_MODELS_START;
        break;
    }
}

// .text:0x0001B1BC size:0x158 mapped:0x8065A250
void challenge_loadTeamStarModelTask(void) {
    DrawingSceneStruct *node = currentDrawingItem;
    u32 *file;
    void *texture;
    s32 i;

    switch (DRAW_STATE(node)) {
    case TEAM_STAR_LOAD_START:
        challengeTeamStarModel = &teamStarTexture;
        challengeTeamStarModel->file = ARAMTransfer(teamStarModelFileDescriptorMenus, 0, 0, 0);
        DRAW_STATE(node) = TEAM_STAR_WAIT_LOAD;
        break;
    case TEAM_STAR_WAIT_LOAD:
        if ((s32)g_DiskLoader.loadStatus.flags[1] == DISK_LOAD_NONE_RUNNING) {
            DRAW_STATE(node) = TEAM_STAR_CONVERT;
        }
        break;
    case TEAM_STAR_CONVERT:
        file = challengeTeamStarModel->file;
        i = 0;
        texture = (u8 *)file + file[i++];
        while (i-- != 0) {
            file[i] += (u32)file;
        }
        convertTextureHeader(texture);
        challengeTeamStarModel->texture = (void *)challengeTeamStarModel->file[0];
        setEffectTexture(challengeTeamStarModel->texture);
        DRAW_STATE(node) = TEAM_STAR_FINISH;
        break;
    case TEAM_STAR_FINISH:
        node->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
        DRAW_STATE(node) = TEAM_STAR_LOAD_START;
        break;
    }
}
