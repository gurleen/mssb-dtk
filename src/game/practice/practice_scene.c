#include "game/practice/practice_scene.h"
#include "game/challenge/star_mission_data.h"
#define REP_HEADER_DATA_FN getRepHeaderData_practiceScene
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "game/hud/hud_gauges.h"
#include "game/hud/hud_scoreboard.h"
#include "game/minigame/minigame_hud.h"
#include "game/hud/toyfield_score_update.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/match_scene.h"
#include "game/minigame/minigame_effects.h"
#include "game/pitching/pitcher.h"
#include "game/baserunning/runner.h"
#include "game/ball/ball_physics.h"
#include "game/fielding/fielder.h"
#include "game/sound/m_sound.h"
#include "main/text/text.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"
#include "main/effects/particle_effects.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "main/frontend/character_select.h"
#include "main/system/scene_task_list.h"
#include "game/match_setup/pause_menu.h"
#include "HugeAnimStruct.h"
#include "main/frontend/menu_header.h"
#include "game/practice/guided_practice.h"
#include "game/math/saturating_increment.h"
#include "game/hud/match_hud_state.h"
#include "main/frontend/menu_numbers.h"


/* PracticeSubMenuScene.state in practiceMenu_subMenu_update. */
typedef enum _PRACTICE_SUB_MENU_STATE {
    PRACTICE_SUB_MENU_STATE_START = 0,      // moves on at once
    PRACTICE_SUB_MENU_STATE_TITLE_WAIT = 1, // waits for the title record to reach frame 15
    PRACTICE_SUB_MENU_STATE_OPEN = 2,       // rows fade in and the cursor row lights up
    PRACTICE_SUB_MENU_STATE_CLOSING = 3,    // rows fade out and the title plays back
} PRACTICE_SUB_MENU_STATE;

/* PracticeGuidedMessageScene.state in practiceGuidedMessage_update. */
typedef enum _PRACTICE_GUIDED_MESSAGE_STATE {
    PRACTICE_GUIDED_MESSAGE_STATE_REVEAL = 0,  // starts the letter reveal of the message
    PRACTICE_GUIDED_MESSAGE_STATE_SHOWN = 1,   // waits until the guided message is no longer active
    PRACTICE_GUIDED_MESSAGE_STATE_HIDING = 2,  // waits for the panel to finish playing back
} PRACTICE_GUIDED_MESSAGE_STATE;

// Rows of practiceMenu_typeIcons_uiRecords (hud_scoreboard.c).
enum {
    REC_TYPE_TITLE = 0,           // the title of the chosen type; element: practiceMenu_typeTitleElements
    REC_TYPE_HIGHLIGHT = 1,       // 1 + i: the highlight of type i
    REC_TYPE_ICON = 6,            // 6 + i: the icon of type i
};

// Rows of practiceMenu_charSelect_uiRecords (hud_scoreboard.c).
enum {
    REC_CHAR_SELECT_HANDEDNESS = 5,     // frame: the batting hand icon
    REC_CHAR_SELECT_VARIANT = 7,        // shown when the character has variants and is not confirmed
    REC_CHAR_SELECT_SLOT = 8,           // 8 + i: shown while a character is picked
    REC_CHAR_SELECT_VARIANT_ICON = 12,  // frame: the variant icon
    REC_CHAR_SELECT_CHARACTER = 13,     // frame: the picked character
};

// Rows of practiceMenu_subMenu_uiRecords (hud_scoreboard.c).
enum {
    REC_SUB_MENU_TITLE = 0,       // the title; the state machine waits for it to reach frame 15
    REC_SUB_MENU_ROW = 2,         // 2 + i: row i
    REC_SUB_MENU_COMPLETED = 10,  // 10 + i: hidden unless the level is completed
    REC_SUB_MENU_TEXT = 14,       // 14 + i: the text of row i
};

// Rows of practiceInstruction_uiRecords (hud_scoreboard.c).
enum {
    REC_INSTRUCTION_PANEL = 0,          // the panel; plays forward to show the diagram and back to hide it
    REC_INSTRUCTION_LAKITU_TEXT = 9,    // the instruction text
    REC_INSTRUCTION_DIAGRAM_TEXT = 10,  // the diagram title text
    REC_INSTRUCTION_ADVANCE = 7,        // shown when the next step can be taken
    REC_INSTRUCTION_DIAGRAM = 8,        // element: practiceInstruction_diagramElements
    REC_INSTRUCTION_LEVEL = 13,         // the picture of the practice level
};

// Rows of practiceGoalHud_uiRecords (hud_scoreboard.c).
enum {
    REC_GOAL_PANEL = 0,           // the panel; element 0x3B for fielding and baserunning
    REC_GOAL_COUNTER = 1,         // the goal count, from goalProgress
    REC_GOAL_ROW = 2,             // 2 + i: row i of the goal
    REC_GOAL_TARGET = 14,         // 14 + i: the target number of row i
    REC_GOAL_TEXT = 18,           // 18 + i: the text of row i
};

// The row of practiceCompleteBanner_uiRecords (hud_scoreboard.c).
enum {
    REC_COMPLETE_BANNER = 0,
};

// Rows of practiceGuidedMessage_uiRecords (hud_scoreboard.c).
enum {
    REC_GUIDED_MESSAGE_PANEL = 0, // the panel; stops once it has opened
    REC_GUIDED_MESSAGE_TEXT = 4,  // the message text
};

/* Rows in the sub menu and the goal HUD. Each row has one text channel and one record set. */
#define PRACTICE_SCENE_TEXT_ROWS 4

#define PRACTICE_RECORD_RAW(scene, i) (*(UIRecord**)((u8*)graphicsRelatedArray + (((scene)->firstHandle + (i)) << 3)))

static inline BOOL hudRecordFinished(UIRecord* rec) {
    return rec->animResult == 2 ? TRUE : FALSE;
}

void animatePracticeScene(void) {
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_RETURN_TO_MENU || g_GameLogic.framesOfExitingToMenu != 0) {
        return;
    }
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
        g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
        practiceMenu_insertScenes();
        return;
    }
    if ((g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING || g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING ||
         g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) &&
        g_Practice.tutorialState == TUTORIAL_STATE_LOADING && g_Practice.practiceState == PRACTICE_STATE_7) {
        insertSceneTask(practiceInstruction_init, 2);
    }
    if (g_Practice.completionMenuActive != 0) {
        if (g_Practice.frames_onPauseScreen == 1) {
            insertSceneTask(pauseOptionList_init, 2);
        }
    } else if (g_Practice.pauseMenuActive != 0) {
        if (pauseControl.state == PRACTICE_PAUSE_STATE_APPEAR && g_Practice.frames_onPauseScreen2 == 1) {
            if (g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] == 0) {
                insertSceneTask(pauseSubPanel_init, 2);
            }
            insertSceneTask(pauseOptionList_init, 2);
        }
        if (pauseControl.state == PRACTICE_PAUSE_STATE_HELP && pauseControl.practiceHelpState == PRACTICE_HELP_STATE_START_APPEAR) {
            insertSceneTask(pausePageIndicator_init, 2);
        }
    }
    if (g_Practice.guidedMessageActive != 0 && g_Practice.guidedMessageSceneStarted == 0) {
        insertSceneTask(practiceGuidedMessage_init, 2);
        g_Practice.guidedMessageSceneStarted = 1;
    }
    manageEventStates();
    if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY || g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
        if (g_Practice.practiceLevel != PRACTICE_LEVEL_FREE_BATTING && g_Practice.practiceLevel != PRACTICE_LEVEL_FREE_PITCHING) {
            toyfield_hud_turns_diamondMap();
        }
    }
    practice_drawHud();
    if (g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_FIELDING || g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BAT_AND_RUNNING) {
        hud_ScoreUpdate_ToyFieldOffScreenPlayers();
    }
    practice_insertGoalHudScenes();
}

void practice_drawHud(void) {
    if (g_GameLogic.hudElementLoadingInd != 0 && g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] == 0 && g_Practice.instructionNumber < 0) {
        u8 level = g_Practice.practiceLevel;

        g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 1;
        g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] = 0;
        g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0xFF;
        if (level == PRACTICE_LEVEL_FREE_BATTING) {
            insertSceneTask(chargeGaugeHud_init, 2);
        } else if (level == PRACTICE_LEVEL_FREE_PITCHING) {
            insertSceneTask(pitchChargeGaugeHud_init, 2);
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
            insertSceneTask(init_BallStrikeOutHud, 2);
            insertSceneTask(draw_initStarGaugeHud, 2);
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING) {
            if (level == PITCHING_PRACTICE_LEVEL_CHARGE) {
                insertSceneTask(pitchChargeGaugeHud_init, 2);
            }
        } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING) {
            if (level == 1) {
                insertSceneTask(chargeGaugeHud_init, 2);
            }
        }
    }
    if (g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] != 0 && g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] < 0xFF) {
        if (g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] < 0xF0) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] += 0x10;
        } else {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN] = 0xFF;
        }
    }
    if (g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] != 0 && g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] < 0xFF) {
        if (g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] <= 0x10) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
            g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
        } else {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] -= 0x10;
        }
    } else if (g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] != 0) {
        if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT && g_GameLogic.gameStatus != GAME_STATUS_DEFAULT &&
            g_GameLogic.gameStatus != GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0xF0;
        }
        if (pauseControl.isPaused != 0) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0xF0;
        }
        if (g_Practice.pauseMenuActive != 0) {
            if (pauseControl.state == PRACTICE_PAUSE_STATE_PRACTICE_MENU || pauseControl.state == PRACTICE_PAUSE_STATE_CHARACTER_SELECT ||
                pauseControl.state == PRACTICE_PAUSE_STATE_NEXT_LEVEL) {
                g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
                g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
            }
        }
        if (g_Practice.completionMenuActive != 0) {
            if (pauseControl.state == PRACTICE_COMPLETION_STATE_RETRY || pauseControl.state == PRACTICE_COMPLETION_STATE_NEXT_LEVEL ||
                pauseControl.state == PRACTICE_COMPLETION_STATE_PRACTICE_MENU) {
                g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
                g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
            }
        }
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION) {
        g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
        g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
    }
}

void practiceMenu_insertScenes(void) {
    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
        if (g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] == 0 && g_GameLogic.framesOfExitingToMenu == 0) {
            insertSceneTask(minigameHudBannerInit, 2);
            insertSceneTask(initMenuHeaderScene, 2);
            menuNumber.screen = MENU_HEADER_PRACTICE_MENU;
            menuNumber.prevLabel = menuNumber.label;
            menuNumber.label = menuHeaderScreens[MENU_HEADER_PRACTICE_MENU].label;
        }
        if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_TYPE_SELECT) {
            if (g_Practice.practiceState == PRACTICE_STATE_2) {
                if (g_MatchHudState[MATCH_HUD_PRACTICE_TYPE_ICONS_SHOWN] == 0) {
                    insertSceneTask(practiceMenu_typeIcons_init, 2);
                }
                if (g_MatchHudState[MATCH_HUD_MENU_INFO_SHOWN] == 0) {
                    insertSceneTask(minigameHudSelectInfoInit, 2);
                }
                menuNumber.screen = MENU_HEADER_PRACTICE_MENU;
                menuNumber.prevLabel = menuNumber.label;
                menuNumber.label = menuHeaderScreens[MENU_HEADER_PRACTICE_MENU].label;
            }
            if (g_Practice.practiceState == PRACTICE_STATE_7 && g_Practice.framesSincePracticeMenuDefaultTransition == 1) {
                messageBox_open(0, 1, 1, TEXT_BANK_MENUS, TEXT_MENUS_QUIT_PROMPT);
                insertSceneTask(messageBox_init, 2);
            }
        }
        if ((g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_PITCHING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BATTING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FIELDING ||
             g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BASERUNNING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FREEPLAY) &&
            g_Practice.practiceState == PRACTICE_STATE_0) {
            if (g_MatchHudState[MATCH_HUD_PRACTICE_TYPE_ICONS_SHOWN] == 0) {
                insertSceneTask(practiceMenu_typeIcons_init, 2);
            }
            if (g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_SHOWN] == 0) {
                insertSceneTask(practiceMenu_subMenu_init, 2);
            }
            if (g_MatchHudState[MATCH_HUD_MENU_INFO_SHOWN] == 0) {
                insertSceneTask(minigameHudSelectInfoInit, 2);
            }
            menuNumber.screen = MENU_HEADER_PRACTICE_SUB_MENU;
            menuNumber.prevLabel = menuNumber.label;
            menuNumber.label = menuHeaderScreens[MENU_HEADER_PRACTICE_SUB_MENU].label;
        }
    }
    if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
        if (g_Practice.practiceState == PRACTICE_STATE_1 && g_GameLogic.framesInGameStatus_copy == 1) {
            if (g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_SHOWN] == 0) {
                g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_PRE_OPENED] = 1;
                insertSceneTask(practiceMenu_subMenu_init, 2);
            }
            insertSceneTask(charGrid_init, 2);
            insertSceneTask(practiceMenu_charSelect_init, 2);
            menuNumber.screen = MENU_HEADER_PRACTICE_CHARACTER_SELECT;
            menuNumber.prevLabel = menuNumber.label;
            menuNumber.label = menuHeaderScreens[MENU_HEADER_PRACTICE_CHARACTER_SELECT].label;
        }
        if (g_Practice.practiceState == PRACTICE_STATE_5) {
            charGrid_close(0);
        }
        if (g_Practice.practiceState == PRACTICE_STATE_4) {
            charGrid_close(1);
        }
    }
}

// The scene of practiceMenu_typeIcons_update. `phase` is the step of the type-title animation.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 phase;
} PracticeTypeIconsScene;

void practiceMenu_typeIcons_init(void) {
    PracticeTypeIconsScene* scene = (PracticeTypeIconsScene*)currentDrawingItem;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, practiceMenu_typeIcons_uiRecords);
    for (i = 0; i < PRACTICE_MENU_TYPE_COUNT; i++) {
        UI_RECORD_AT(scene, i, REC_TYPE_ICON)->frame = UI_FRAME(practiceMenu_typeIconFrames[practiceMenu_types[i]]);
    }
    scene->phase = 1;
    if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_PITCHING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BATTING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FIELDING ||
        g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BASERUNNING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FREEPLAY) {
        UI_RECORD(scene, REC_TYPE_TITLE)->elementIndex = practiceMenu_typeTitleElements[g_Practice.practiceTypeCursor];
        UI_RECORD(scene, REC_TYPE_TITLE)->frame = UI_FRAME(0x32);
        UI_RECORD(scene, REC_TYPE_TITLE)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD_AT(scene, REC_TYPE_HIGHLIGHT, g_Practice.practiceTypeCursor)->frame = UI_FRAME(0x69);
        UI_RECORD_AT(scene, 0xB, g_Practice.practiceTypeCursor)->frame = UI_FRAME(0x69);
        scene->phase = 5;
    }
    g_MatchHudState[MATCH_HUD_PRACTICE_TYPE_ICONS_SHOWN] = 1;
    currentDrawingItem->func = practiceMenu_typeIcons_update;
}

void practiceMenu_typeIcons_update(void) {
    PracticeTypeIconsScene* scene = (PracticeTypeIconsScene*)currentDrawingItem;
    int i;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && g_Practice.practiceMenuScreen != PRACTICE_MENU_SCREEN_CHARACTER_SELECT &&
        g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU) {
        if (scene->phase == 1) {
            UIRecord* record = UI_RECORD(scene, REC_TYPE_TITLE);

            if (UI_FRAME_NUMBER(record->frame) >= 0x19) {
                record->playMode = UI_PLAY_STOP;
                scene->phase = 2;
            }
        } else if (scene->phase == 2) {
            for (i = 0; i < PRACTICE_MENU_TYPE_COUNT; i++) {
                if (g_Practice.practiceTypeCursor == i) {
                    UIRecord* record = UI_RECORD_AT(scene, i, REC_TYPE_HIGHLIGHT);

                    if (UI_FRAME_NUMBER(record->frame) < 0x5A) {
                        record->playMode = UI_PLAY_FORWARD;
                        UI_RECORD_AT(scene, i, 0xB)->playMode = UI_PLAY_FORWARD;
                    } else {
                        record->frame = UI_FRAME(0xA);
                        UI_RECORD_AT(scene, i, 0xB)->frame = UI_FRAME(0xA);
                    }
                } else {
                    UIRecord* record = UI_RECORD_AT(scene, i, REC_TYPE_HIGHLIGHT);
                    u32 frame = UI_FRAME_NUMBER(record->frame);

                    if (frame > 0xA) {
                        record->frame = UI_FRAME(0xA);
                        UI_RECORD_AT(scene, i, REC_TYPE_HIGHLIGHT)->playMode = UI_PLAY_BACKWARD;
                        UI_RECORD_AT(scene, i, 0xB)->frame = UI_FRAME(0xA);
                        UI_RECORD_AT(scene, i, 0xB)->playMode = UI_PLAY_BACKWARD;
                    } else if (frame != 0) {
                        record->playMode = UI_PLAY_BACKWARD;
                        UI_RECORD_AT(scene, i, 0xB)->playMode = UI_PLAY_BACKWARD;
                    } else {
                        record->playMode = UI_PLAY_STOP;
                        UI_RECORD_AT(scene, i, 0xB)->playMode = UI_PLAY_STOP;
                    }
                }
            }
            if (g_Practice.practiceState == PRACTICE_STATE_5) {
                UI_RECORD(scene, REC_TYPE_TITLE)->playMode = UI_PLAY_FORWARD;
                UI_RECORD(scene, REC_TYPE_TITLE)->elementIndex = practiceMenu_typeTitleElements[g_Practice.practiceTypeCursor];
                UI_RECORD_AT(scene, REC_TYPE_HIGHLIGHT, g_Practice.practiceTypeCursor)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, REC_TYPE_HIGHLIGHT, g_Practice.practiceTypeCursor)->frame = UI_FRAME(0x5A);
                UI_RECORD_AT(scene, 0xB, g_Practice.practiceTypeCursor)->playMode = UI_PLAY_FORWARD;
                UI_RECORD_AT(scene, 0xB, g_Practice.practiceTypeCursor)->frame = UI_FRAME(0x5A);
                scene->phase = 3;
            }
        } else if (scene->phase == 3) {
            UIRecord* record = UI_RECORD(scene, REC_TYPE_TITLE);

            if (UI_FRAME_NUMBER(record->frame) >= 0x28) {
                record->playMode = UI_PLAY_STOP;
            }
            if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_PITCHING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BATTING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FIELDING ||
                g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BASERUNNING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FREEPLAY) {
                if (g_Practice.practiceState == PRACTICE_STATE_3) {
                    if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
                        UI_RECORD(scene, REC_TYPE_TITLE)->playMode = UI_PLAY_FORWARD;
                        scene->phase = 9;
                    }
                } else if (g_Practice.practiceState == PRACTICE_STATE_6) {
                    UI_RECORD(scene, REC_TYPE_TITLE)->playMode = UI_PLAY_BACKWARD;
                    UI_RECORD_AT(scene, REC_TYPE_HIGHLIGHT, g_Practice.practiceTypeCursor)->playMode = UI_PLAY_BACKWARD;
                    UI_RECORD_AT(scene, 0xB, g_Practice.practiceTypeCursor)->playMode = UI_PLAY_BACKWARD;
                    scene->phase = 4;
                }
            }
        } else if (scene->phase == 4) {
            UIRecord* record = UI_RECORD(scene, REC_TYPE_TITLE);
            int count = 0;

            if (UI_FRAME_NUMBER(record->frame) <= 0x19) {
                record->playMode = UI_PLAY_STOP;
                count = 1;
            }
            record = UI_RECORD_AT(scene, REC_TYPE_HIGHLIGHT, g_Practice.practiceTypeCursor);
            if (UI_FRAME_NUMBER(record->frame) <= 0x5A) {
                record->playMode = UI_PLAY_STOP;
                count++;
                UI_RECORD_AT(scene, 0xB, g_Practice.practiceTypeCursor)->playMode = UI_PLAY_STOP;
            }
            if (count >= 2) {
                scene->phase = 2;
            }
        } else if (scene->phase == 5) {
            UIRecord* record = UI_RECORD(scene, REC_TYPE_TITLE);

            if (UI_FRAME_NUMBER(record->frame) <= 0x28) {
                record->playMode = UI_PLAY_STOP;
                scene->phase = 3;
            }
        }
    } else {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
        g_MatchHudState[MATCH_HUD_PRACTICE_TYPE_ICONS_SHOWN] = 0;
    }
}

// The scene of practiceMenu_subMenu_update. `state` is a PRACTICE_SUB_MENU_STATE value.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 state;
    /*0x1A*/ u16 textAlpha; // 0 to 0xFF, written to the low byte of each row text's rgba
    /*0x1C*/ u16 textChannels[PRACTICE_SCENE_TEXT_ROWS];
} PracticeSubMenuScene;

void practiceMenu_subMenu_init(void) {
    PracticeSubMenuScene* scene = (PracticeSubMenuScene*)currentDrawingItem;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, practiceMenu_subMenu_uiRecords);
    scene->textChannels[0] = 0xFFFF;
    scene->textChannels[1] = 0xFFFF;
    scene->textChannels[2] = 0xFFFF;
    scene->textChannels[3] = 0xFFFF;
    i = 0;
    do {
        overrideUIPartTexture(scene, i + REC_SUB_MENU_ROW, 1, 0x77, i);
        overrideUIPartTexture(scene, i + REC_SUB_MENU_ROW, 2, 0x77, i + 4);
        if (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FREEPLAY || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
            UI_RECORD_AT(scene, REC_SUB_MENU_COMPLETED, i)->flags &= ~UI_FLAG_VISIBLE;
        } else if (g_Practice.levelCompleted[g_Practice.selectedPracticeType][i] == 0) {
            UI_RECORD_AT(scene, REC_SUB_MENU_COMPLETED, i)->flags &= ~UI_FLAG_VISIBLE;
        }
        scene->textChannels[i] = text_initializeNewChannel((UnkText988Arg*)scene, REC_SUB_MENU_TEXT + i, (u16)i, TEXT_BANK_PRACTICE, practiceMenu_subMenuTextIds[g_Practice.selectedPracticeType][i], 0);
        i++;
    } while (i < PRACTICE_SCENE_TEXT_ROWS);
    for (; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
        UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT(scene, 6, i)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT(scene, REC_SUB_MENU_TEXT, i)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT(scene, REC_SUB_MENU_COMPLETED, i)->flags &= ~UI_FLAG_VISIBLE;
    }
    scene->state = PRACTICE_SUB_MENU_STATE_START;
    if (g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_PRE_OPENED] != 0) {
        scene->state = PRACTICE_SUB_MENU_STATE_OPEN;
        UI_RECORD(scene, REC_SUB_MENU_TITLE)->frame = UI_FRAME(0xF);
    }
    g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_SHOWN] = 1;
    scene->textAlpha = 0;
    currentDrawingItem->func = practiceMenu_subMenu_update;
}

void practiceMenu_subMenu_update(void) {
    PracticeSubMenuScene* scene = (PracticeSubMenuScene*)currentDrawingItem;
    UIRecord* record;
    int i;

    if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_PRACTICE_MENU &&
        (g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_PITCHING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BATTING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FIELDING ||
         g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_BASERUNNING || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_FREEPLAY || g_Practice.practiceMenuScreen == PRACTICE_MENU_SCREEN_CHARACTER_SELECT)) {
        if (scene->state == PRACTICE_SUB_MENU_STATE_START) {
            scene->state = PRACTICE_SUB_MENU_STATE_TITLE_WAIT;
        } else if (scene->state == PRACTICE_SUB_MENU_STATE_TITLE_WAIT) {
            int frame = UI_FRAME_NUMBER(UI_RECORD(scene, REC_SUB_MENU_TITLE)->frame);

            if (frame >= 0xF) {
                scene->state = PRACTICE_SUB_MENU_STATE_OPEN;
            }
        } else if (scene->state == PRACTICE_SUB_MENU_STATE_OPEN) {
            scene->textAlpha += 0x20;
            if (scene->textAlpha > 0xFF) {
                scene->textAlpha = 0xFF;
            }
            for (i = 0; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
                if (g_Practice.subMenuCursor == i) {
                    if (g_Practice.practiceState == PRACTICE_STATE_3 || g_Practice.practiceState == PRACTICE_STATE_4) {
                        UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->playMode = UI_PLAY_FORWARD;
                        UI_RECORD_AT(scene, 6, i)->playMode = UI_PLAY_FORWARD;
                    } else {
                        int frame = UI_FRAME_NUMBER(UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->frame);

                        if (frame < 9) {
                            UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->playMode = UI_PLAY_FORWARD;
                        } else {
                            UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->playMode = UI_PLAY_STOP;
                        }
                        UI_RECORD_AT(scene, 6, i)->frame = UI_FRAME(1);
                        UI_RECORD_AT(scene, 6, i)->playMode = UI_PLAY_STOP;
                    }
                } else {
                    UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->frame = 0;
                    UI_RECORD_AT(scene, REC_SUB_MENU_ROW, i)->playMode = UI_PLAY_STOP;
                    UI_RECORD_AT(scene, 6, i)->frame = 0;
                    UI_RECORD_AT(scene, 6, i)->playMode = UI_PLAY_STOP;
                }
            }
            if (g_Practice.practiceMenuScreen != PRACTICE_MENU_SCREEN_CHARACTER_SELECT && g_Practice.practiceState == PRACTICE_STATE_6) {
                scene->state = PRACTICE_SUB_MENU_STATE_CLOSING;
            }
        } else if (scene->state == PRACTICE_SUB_MENU_STATE_CLOSING) {
            if (scene->textAlpha >= 0x20) {
                scene->textAlpha -= 0x20;
            } else {
                scene->textAlpha = 0;
            }
            UI_RECORD(scene, REC_SUB_MENU_TITLE)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
        }
        for (i = 0; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
            record = UI_RECORD_AT(scene, REC_SUB_MENU_TEXT, i);
            record->rgba = scene->textAlpha | (record->rgba & ~0xFF);
        }
    } else {
        g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_SHOWN] = 0;
        g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_PRE_OPENED] = 0;
        for (i = 0; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
            if (scene->textChannels[i] != 0xFFFF) {
                text_freeBlock(scene->textChannels[i]);
            }
        }
        detachSceneText(scene);
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

// The scene of practiceMenu_charSelect_update. `phase` is the step of the screen; `framesInPhase` counts frames in it.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 _18; // set to 0 at init, never read
    /*0x1A*/ u16 framesInPhase;
    /*0x1C*/ u16 _1C; // set to 0 at init, never read
    /*0x1E*/ u16 phase;
} PracticeCharSelectScene;

void practiceMenu_charSelect_init(void) {
    PracticeCharSelectScene* scene = (PracticeCharSelectScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, practiceMenu_charSelect_uiRecords);
    scene->_18 = 0;
    scene->framesInPhase = 0;
    scene->_1C = 0;
    currentDrawingItem->func = practiceMenu_charSelect_update;
}

void practiceMenu_charSelect_update(void) {
    // Kept gotos: a return at each place copies the removal calls.
    PracticeCharSelectScene* scene = (PracticeCharSelectScene*)currentDrawingItem;
    int i;

    SATURATING_INCREMENT_U16(scene->framesInPhase);
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_Practice.practiceMenuScreen != PRACTICE_MENU_SCREEN_CHARACTER_SELECT) {
        goto remove;
    }
    if (scene->phase == 0) {
        scene->phase = 1;
        scene->framesInPhase = 0;
    } else if (scene->phase == 1) {
        UIRecord* record = UI_RECORD(scene, 0);
        int done = 0;

        if ((int)UI_FRAME_NUMBER(record->frame) >= 0xE) {
            record->playMode = UI_PLAY_STOP;
            done |= 0x10;
            UI_RECORD(scene, 2)->playMode = UI_PLAY_STOP;
        }
        if (done == 0x10) {
            scene->phase = 2;
        }
    } else if (scene->phase == 2) {
        int charID = g_Minigame.selectSlots[g_Practice.playerPort].charID;

        UI_RECORD(scene, REC_CHAR_SELECT_HANDEDNESS)->frame =
            UI_FRAME(charSelect_handednessIconFrames[g_Minigame.battingHandedness[g_Practice.playerPort]]);
        if (characterStaticIndexes[charID].variantGroup != 0 && g_Minigame.selectSlots[g_Practice.playerPort].confirmedInd == 0
#if VERSION >= VERSION_JP // the demos have no bottom row here
            && g_Minigame.selectSlots[g_Practice.playerPort].onBottomControlInd == 0
#endif
        ) {
            UI_RECORD(scene, REC_CHAR_SELECT_VARIANT)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD(scene, REC_CHAR_SELECT_VARIANT)->flags &= ~UI_FLAG_VISIBLE;
        }
        if (g_Practice.practiceState == PRACTICE_STATE_4) {
            goto remove;
        }
        if (g_Practice.practiceState == PRACTICE_STATE_5) {
            scene->phase = 3;
            scene->framesInPhase = 0;
        }
    } else if (scene->phase == 3) {
        if (scene->framesInPhase == 1) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 2)->playMode = UI_PLAY_FORWARD;
        }
    }

    if (g_Minigame.selectSlotState[0] >= 0) {
        if (g_Minigame.selectSlots[0].charID != UI_FRAME_NUMBER(PRACTICE_RECORD_RAW(scene, REC_CHAR_SELECT_CHARACTER)->frame)) {
            for (i = 0; i < 2; i++) {
                UI_RECORD_AT(scene, REC_CHAR_SELECT_SLOT, i)->frame = 0;
            }
        }
        for (i = 0; i < 2; i++) {
            UI_RECORD_AT(scene, REC_CHAR_SELECT_SLOT, i)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, REC_CHAR_SELECT_SLOT, i)->playMode = UI_PLAY_FORWARD;
        }
        PRACTICE_RECORD_RAW(scene, REC_CHAR_SELECT_CHARACTER)->frame = UI_FRAME(g_Minigame.selectSlots[0].charID);
        PRACTICE_RECORD_RAW(scene, 0xB)->flags |= UI_FLAG_VISIBLE;
        PRACTICE_RECORD_RAW(scene, 0xB)->playMode = UI_PLAY_FORWARD;
        {
            CharStaticIndex* ci = &characterStaticIndexes[g_Minigame.selectSlots[0].charID];

            PRACTICE_RECORD_RAW(scene, REC_CHAR_SELECT_VARIANT_ICON)->frame =
                UI_FRAME(((u8 (*)[5])characterVariantIconFrames)[ci->variantGroup][ci->variantIndex]);
        }
    } else {
        for (i = 0; i < 2; i++) {
            UI_RECORD_AT(scene, REC_CHAR_SELECT_SLOT, i)->frame = 0;
            UI_RECORD_AT(scene, REC_CHAR_SELECT_SLOT, i)->flags &= ~UI_FLAG_VISIBLE;
        }
        PRACTICE_RECORD_RAW(scene, REC_CHAR_SELECT_CHARACTER)->frame = UI_FRAME(NUM_CHOOSABLE_CHARACTERS);
        PRACTICE_RECORD_RAW(scene, 0xB)->frame = 0;
        PRACTICE_RECORD_RAW(scene, 0xB)->flags &= ~UI_FLAG_VISIBLE;
    }
    return;

remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

void practice_insertInstructionScene(void) {
    if (g_Practice.tutorialState == TUTORIAL_STATE_LOADING && g_Practice.practiceState == PRACTICE_STATE_7) {
        insertSceneTask(practiceInstruction_init, 2);
    }
}

// The scene of practiceInstruction_update.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 _18; // set to 0 at init, never read
    /*0x1A*/ u16 _1A; // set to 0 at init, never read
    /*0x1C*/ u16 textsCreated; // 0 until the Lakitu and diagram texts are made, then 1
    /*0x1E*/ u16 _1E; // set to 0 at init, never read
    /*0x20*/ u16 _20; // set to 0 at init, never read
} PracticeInstructionScene;

void practiceInstruction_init(void) {
    PracticeInstructionScene* scene = (PracticeInstructionScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, practiceInstruction_uiRecords);
    UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM)->flags &= ~UI_FLAG_VISIBLE;
    overrideUIPartTexture(scene, REC_INSTRUCTION_LEVEL, 1, 0xE, g_Practice.practiceLevel);
    overrideUIPartTexture(scene, REC_INSTRUCTION_LEVEL, 2, 0xE, g_Practice.practiceLevel);
    g_Practice.laukituTextChannelIndex = -1;
    g_Practice.diagramTextChannelIndex = -1;
    scene->_18 = 0;
    scene->_1A = 0;
    scene->textsCreated = 0;
    scene->_1E = 0;
    scene->_20 = 0;
    currentDrawingItem->func = practiceInstruction_update;
}

void practiceInstruction_update(void) {
    PracticeInstructionScene* scene = (PracticeInstructionScene*)currentDrawingItem;
    BOOL panelOpen = FALSE;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && !(g_Practice.tutorialState == TUTORIAL_STATE_HANDING_OVER && g_Practice.practiceState == PRACTICE_STATE_3)) {
        if (scene->textsCreated == 0) {
            scene->textsCreated++;
            g_Practice.laukituTextChannelIndex = text_initializeNewChannel((UnkText988Arg*)scene, REC_INSTRUCTION_LAKITU_TEXT, 0, TEXT_BANK_PRACTICE, 0, 0);
            screenTextArray.blocks[g_Practice.laukituTextChannelIndex].justify = 0;
            screenTextArray.blocks[g_Practice.laukituTextChannelIndex].verticalAlign = 1;
            text_startLetterReveal(g_Practice.laukituTextChannelIndex, 2, 0);
            g_Practice.diagramTextChannelIndex = text_initializeNewChannel((UnkText988Arg*)scene, REC_INSTRUCTION_DIAGRAM_TEXT, 0, TEXT_BANK_PRACTICE, 0, 0);
            screenTextArray.blocks[g_Practice.diagramTextChannelIndex].justify = 1;
            screenTextArray.blocks[g_Practice.diagramTextChannelIndex].verticalAlign = 1;
        }
        if (g_Practice.instructionComplete_readyToAdvance != 0 || g_Practice.allInstructionsComplete != 0) {
            UI_RECORD(scene, REC_INSTRUCTION_ADVANCE)->flags |= UI_FLAG_VISIBLE;
        } else {
            UI_RECORD(scene, REC_INSTRUCTION_ADVANCE)->flags &= ~UI_FLAG_VISIBLE;
        }
        {
            UIRecord* record = UI_RECORD(scene, REC_INSTRUCTION_PANEL);
            int frame = UI_FRAME_NUMBER(record->frame);

            if (g_Practice.diagramPanelShown != 0) {
                if (frame <= 0xF) {
                    record->playMode = UI_PLAY_FORWARD;
                } else if (record->animResult == 2) {
                    panelOpen = TRUE;
                }
            } else if (frame > 0xF) {
                record->playMode = UI_PLAY_BACKWARD;
            } else if (frame < 0xF) {
                record->playMode = UI_PLAY_FORWARD;
            } else {
                record->playMode = UI_PLAY_STOP;
            }
        }
        if (g_Practice.diagramElement != 0 && panelOpen) {
            UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM)->elementIndex = practiceInstruction_diagramElements[g_Practice.diagramElement];
            UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, 4)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 5)->playMode = UI_PLAY_FORWARD;
            if (hudRecordFinished(UI_RECORD(scene, 4))) {
                UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM_TEXT)->rgba = (UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM_TEXT)->rgba & ~0xFF) | 0xFF;
            } else {
                UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM_TEXT)->rgba &= ~0xFF;
            }
        } else {
            UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD(scene, 4)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 5)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, REC_INSTRUCTION_DIAGRAM_TEXT)->rgba &= ~0xFF;
        }
        UI_RECORD(scene, 6)->frame = UI_FRAME(g_Practice.diagramFrame);
        if (g_Practice.lakituTextIndex >= 0) {
            g_Practice.lakituTextIndex_stored = g_Practice.lakituTextIndex;
            g_Practice.lakituTextIndex = -1;
            text_setPtrToWhereCharsAreStored(g_Practice.laukituTextChannelIndex, TEXT_BANK_PRACTICE, g_Practice.lakituTextIndex_stored);
        }
        if (g_Practice.diagramTitleTextIndex >= 0) {
            g_Practice.diagramTitleTextIndex_stored = g_Practice.diagramTitleTextIndex;
            g_Practice.diagramTitleTextIndex = -1;
            text_setPtrToWhereCharsAreStored(g_Practice.diagramTextChannelIndex, TEXT_BANK_PRACTICE, g_Practice.diagramTitleTextIndex_stored);
        }
        g_Practice.currentMessageDoneTyping = screenTextArray.blocks[g_Practice.laukituTextChannelIndex].doneTyping;
    } else {
        g_Practice.currentMessageDoneTyping = 1;
        if (g_Practice.laukituTextChannelIndex >= 0) {
            text_freeBlock(g_Practice.laukituTextChannelIndex);
        }
        if (g_Practice.diagramTextChannelIndex >= 0) {
            text_freeBlock(g_Practice.diagramTextChannelIndex);
        }
        if (g_Practice.laukituTextChannelIndex >= 0 || g_Practice.diagramTextChannelIndex >= 0) {
            detachSceneText(scene);
        }
        menuNumber.removeNow = 1;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

void practice_insertGoalHudScenes(void) {
    if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING || g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING) {
        if (g_Practice.tutorialState == TUTORIAL_STATE_PLAYER_CONTROL && g_Practice.completionMenuActive == 0) {
            if (g_MatchHudState[MATCH_HUD_PRACTICE_GOAL_SHOWN] == 0) {
                insertSceneTask(practiceGoalHud_init, 2);
                g_MatchHudState[MATCH_HUD_PRACTICE_GOAL_SHOWN] = 1;
            }
            if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING && g_Ball.totalFramesAtPlay == 1) {
                insertSceneTask(drawDiamondMiniMap_init, 2);
            }
            if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING) {
                if (g_Practice.frames_sincePracticeCompleted == 0x3C) {
                    insertSceneTask(practiceCompleteBanner_init, 2);
                }
            } else if (g_Practice.frames_sincePracticeCompleted == 1) {
                insertSceneTask(practiceCompleteBanner_init, 2);
            }
        }
    } else if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
        if (g_Practice.tutorialState == TUTORIAL_STATE_PLAYER_CONTROL && g_Practice.completionMenuActive == 0) {
            if (g_MatchHudState[MATCH_HUD_MINI_MAP_SHOWN] == 0) {
                insertSceneTask(practiceGoalHud_init, 2);
                insertSceneTask(drawDiamondMiniMap_init, 2);
            }
            if (g_Practice.frames_sincePracticeCompleted == 1) {
                insertSceneTask(practiceCompleteBanner_init, 2);
            }
        }
    }
}

// The scene of practiceGoalHud_init and practiceGoalHud_update.
typedef struct PracticeGoalHudScene {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u16 textsCreated; // 0 until the goal texts are made, then 1
    /*0x1A*/ u16 shownGoalProgress; // the goal count last drawn
    /*0x1C*/ u16 textChannels[PRACTICE_SCENE_TEXT_ROWS];
} PracticeGoalHudScene;

void practiceGoalHud_init(void) {
    PracticeGoalHudScene* scene = (PracticeGoalHudScene*)currentDrawingItem;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, practiceGoalHud_uiRecords);
    if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
        UI_RECORD(scene, REC_GOAL_PANEL)->elementIndex = 0x3B;
    }
    scene->shownGoalProgress = g_Practice.goalProgress;
    if (g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
        UI_RECORD(scene, REC_GOAL_COUNTER)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        practiceGoalHud_updateCounter(scene);
    }
    for (i = 0; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
        s16 value = practiceGoalHud_entries[g_Practice.selectedPracticeType][g_Practice.practiceLevel][i][0];

        if (value == 0) {
            UI_RECORD_AT(scene, REC_GOAL_ROW, i)->flags &= ~UI_FLAG_VISIBLE;
        } else {
            UI_RECORD_AT(scene, REC_GOAL_TARGET, i)->frame = UI_FRAME(value);
        }
    }
    scene->textsCreated = 0;
    currentDrawingItem->func = practiceGoalHud_update;
}

void practiceGoalHud_update(void) {
    PracticeGoalHudScene* scene = (PracticeGoalHudScene*)currentDrawingItem;
    int i;
    BOOL freed;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && (g_Practice.completionMenuActive == 0 || pauseControl.state != PRACTICE_COMPLETION_STATE_OPEN) &&
        (g_Practice.pauseMenuActive == 0 || (pauseControl.state != PRACTICE_PAUSE_STATE_PRACTICE_MENU && pauseControl.state != PRACTICE_PAUSE_STATE_NEXT_LEVEL))) {
        if (scene->textsCreated == 0) {
            for (i = 0; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
                s16* entry = practiceGoalHud_entries[g_Practice.selectedPracticeType][g_Practice.practiceLevel][i];

                if (entry[0] != 0) {
                    scene->textChannels[i] = text_initializeNewChannel((UnkText988Arg*)scene, REC_GOAL_TEXT + i, 0, TEXT_BANK_PRACTICE, entry[1], 0);
                    screenTextArray.blocks[scene->textChannels[i]].justify = 1;
                    screenTextArray.blocks[scene->textChannels[i]].verticalAlign = 1;
                }
            }
            scene->textsCreated++;
        }
        practiceGoalHud_updateCounter(scene);
    } else {
        freed = FALSE;
        for (i = 0; i < PRACTICE_SCENE_TEXT_ROWS; i++) {
            if (practiceGoalHud_entries[g_Practice.selectedPracticeType][g_Practice.practiceLevel][i][0] > 0) {
                text_freeBlock(scene->textChannels[i]);
                freed = TRUE;
            }
        }
        if (freed) {
            detachSceneText(scene);
        }
        g_MatchHudState[MATCH_HUD_PRACTICE_GOAL_SHOWN] = 0;
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
    }
}

void practiceGoalHud_updateCounter(PracticeGoalHudScene* scene) {
    int count = guidedPracticeThresholds[g_Practice.selectedPracticeType][g_Practice.practiceLevel];

    overrideUIPartTexture(scene, REC_GOAL_COUNTER, 3, 0x32, count);
    overrideUIPartTexture(scene, REC_GOAL_COUNTER, 4, 0x32, count);
    count = g_Practice.goalProgress;
    overrideUIPartTexture(scene, REC_GOAL_COUNTER, 1, 0x32, count);
    overrideUIPartTexture(scene, REC_GOAL_COUNTER, 2, 0x32, count);
    if (count != scene->shownGoalProgress) {
        UIRecord* record = UI_RECORD(scene, REC_GOAL_COUNTER);

        if (UI_FRAME_NUMBER(record->frame) <= 9) {
            record->frame = UI_FRAME(0xA);
            UI_RECORD(scene, REC_GOAL_COUNTER)->playMode = UI_PLAY_FORWARD;
        }
        record = UI_RECORD(scene, REC_GOAL_COUNTER);
        if (UI_FRAME_NUMBER(record->frame) >= 0x13) {
            record->frame = UI_FRAME(9);
            UI_RECORD(scene, REC_GOAL_COUNTER)->playMode = UI_PLAY_STOP;
            scene->shownGoalProgress = count;
        }
    }
}

// The scene of practiceCompleteBanner_update. It has no fields of its own.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
} PracticeCompleteBannerScene;

void practiceCompleteBanner_init(void) {
    addGraphicsElementToScene(currentDrawingItem, practiceCompleteBanner_uiRecords);
#if VERSION >= VERSION_JP // the demos play the sound with music off too
    if (audioFileDescriptors.enableMusic == TRUE)
#endif
    {
        playSoundEffect(SFX_PRACTICE_COMPLETE);
    }
    currentDrawingItem->func = practiceCompleteBanner_update;
}

void practiceCompleteBanner_update(void) {
    PracticeCompleteBannerScene* scene = (PracticeCompleteBannerScene*)currentDrawingItem;
    int limit;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0) {
        limit = 0x96;
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING) {
            limit = 0x5A;
        }
        if (g_Practice.frames_sincePracticeCompleted < limit - 0x14) {
            UIRecord* record = UI_RECORD(scene, REC_COMPLETE_BANNER);

            if (UI_FRAME_NUMBER(record->frame) >= 0x21) {
                record->playMode = UI_PLAY_STOP;
            }
        } else {
            UI_RECORD(scene, REC_COMPLETE_BANNER)->playMode = UI_PLAY_FORWARD;
        }
        if (g_Practice.completionMenuActive == 0 || pauseControl.state != PRACTICE_COMPLETION_STATE_OPEN) {
            return;
        }
    }
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

// The scene of practiceGuidedMessage_update.
typedef struct {
    /*0x00*/ u8 _00[0x14];
    /*0x14*/ u16 firstHandle;
    /*0x16*/ u16 handleCount;
    /*0x18*/ u8 _18[0x4];
    /*0x1C*/ u16 state; // PRACTICE_GUIDED_MESSAGE_STATE
    /*0x1E*/ u16 textChannel;
} PracticeGuidedMessageScene;

void practiceGuidedMessage_init(void) {
    PracticeGuidedMessageScene* scene = (PracticeGuidedMessageScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, practiceGuidedMessage_uiRecords);
    scene->state = PRACTICE_GUIDED_MESSAGE_STATE_REVEAL;
    scene->textChannel = 0;
    currentDrawingItem->func = practiceGuidedMessage_update;
}

void practiceGuidedMessage_update(void) {
    // Kept gotos: a return at each place copies the removal calls.
    PracticeGuidedMessageScene* scene = (PracticeGuidedMessageScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (scene->state == PRACTICE_GUIDED_MESSAGE_STATE_REVEAL) {
        scene->textChannel = text_initializeNewChannel((UnkText988Arg*)scene, REC_GUIDED_MESSAGE_TEXT, 0, TEXT_BANK_PRACTICE, 0, 0);
        screenTextArray.blocks[scene->textChannel].justify = 0;
        screenTextArray.blocks[scene->textChannel].verticalAlign = 1;
        text_startLetterReveal(scene->textChannel, 2, 0);
        scene->state++;
    } else if (scene->state == PRACTICE_GUIDED_MESSAGE_STATE_SHOWN) {
        UIRecord* record = UI_RECORD(scene, REC_GUIDED_MESSAGE_PANEL);

        if (UI_FRAME_NUMBER(record->frame) >= 0xF) {
            record->playMode = UI_PLAY_STOP;
        }
        if (g_Practice.guidedMessageActive == 0) {
            if (g_Practice.completionMenuActive != 0) {
                goto remove;
            }
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 2)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 2)->frame = UI_FRAME(9);
            scene->state++;
        }
    } else if (scene->state == PRACTICE_GUIDED_MESSAGE_STATE_HIDING) {
        if (UI_FRAME_NUMBER(UI_RECORD(scene, 1)->frame) == 0) {
            goto remove;
        }
    }

#if VERSION >= VERSION_JP // the demos leave this record as it is
    if (g_Practice.completionMenuActive != 0) {
        UI_RECORD(scene, 3)->flags &= ~UI_FLAG_VISIBLE;
    } else {
        UI_RECORD(scene, 3)->flags |= UI_FLAG_VISIBLE;
    }
#endif
    if (g_Practice.frames_onGuidedMessage == 1) {
        text_setPtrToWhereCharsAreStored(scene->textChannel, TEXT_BANK_PRACTICE, practiceGuidedMessage_textIds[g_Practice.guidedMessageSet][g_Practice.guidedMessageVariant][g_Practice.guidedMessageIndex]);
    }
    g_Practice.currentMessageDoneTyping = screenTextArray.blocks[scene->textChannel].doneTyping;
    return;

remove:
    text_freeBlock(scene->textChannel);
    detachSceneText(scene);
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
}

