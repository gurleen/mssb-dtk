#include "game/match_setup/match_scene.h"
#include "game/match_setup/match_loading.h"
#include "game/challenge/scout_state.h"
#include "game/match_setup/pause_menu.h"
#include "game/practice/guided_practice.h"
#include "game/hud/hud_gauges.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_flow.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "game/sound/m_sound.h"
#include "game/hud/match_hud_state.h"
#include "game/minigame/toy_field_hud.h"
#include "main/frontend/character_select.h"
#include "main/team_management/create_team_management_ingame.h"
#include "main/ui/spani_default.h"
#define REP_HEADER_DATA_FN getRepHeaderData_matchScene
#include "header_rep_data.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/toyfield_score_update.h"
#include "game/stats/run_scoring.h"
#include "game/stats/stat_book.h"
#include "main/text/text.h"
#include "musyx/musyx.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "main/ui/ui_records.h"
#include "main/frontend/end_demo.h"
#include "main/system/scene_task_list.h"
#include "main/frontend/menu_header.h"
#include "main/frontend/menu_numbers.h"

// Drawing-script node of a pause-menu screen.
typedef struct PauseMenuScene {
    /* 0x00 */ u8 _00[0x14];
    /* 0x14 */ u16 firstHandle;
    /* 0x16 */ u16 handleCount;
    /* 0x18 */ u16 counter;
    /* 0x1A */ u16 _1A;
    /* 0x1C */ u16 state;
    /* 0x1E */ u16 rows;
    /* 0x20 */ u16 alpha;
} PauseMenuScene;


#define SET_MENU(id)                                              \
    menuNumber.screen = (id);                                         \
    menuNumber.prevLabel = menuNumber.label;                                \
    menuNumber.label = menuHeaderScreens[(id)].label

// scene->state of pauseSubPanel_update
typedef enum _PAUSE_SUB_PANEL_STATE {
    PAUSE_SUB_PANEL_STATE_START = 0,   // moves to SHOWN on its first frame
    PAUSE_SUB_PANEL_STATE_SHOWN = 1,   // waits for the pause state to change, then moves to HIDING or removes itself
    PAUSE_SUB_PANEL_STATE_HIDING = 2,  // plays backward, then removes itself
} PAUSE_SUB_PANEL_STATE;

// scene->state of pauseOptionList_update
typedef enum _PAUSE_OPTION_LIST_STATE {
    PAUSE_OPTION_LIST_STATE_START = 0,    // moves to OPENING on its first frame
    PAUSE_OPTION_LIST_STATE_OPENING = 1,  // waits for the option rows to finish appearing
    PAUSE_OPTION_LIST_STATE_OPEN = 2,     // rows follow the cursor, waits for an exit
    PAUSE_OPTION_LIST_STATE_CLOSING = 3,  // rows go backward, then removes itself
} PAUSE_OPTION_LIST_STATE;

// scene->state of pausePageIndicator_update
typedef enum _PAGE_INDICATOR_STATE {
    PAGE_INDICATOR_STATE_START = 0,        // sets the dot frame for the page and starts the fade
    PAGE_INDICATOR_STATE_ANIMATING = 1,    // waits for the fade to reach its frame
    PAGE_INDICATOR_STATE_SHOWN = 2,        // waits for the help page to change or leave
    PAGE_INDICATOR_STATE_PAGE_CHANGE = 3,  // never set anywhere, so the check that tests it never matches
    PAGE_INDICATOR_STATE_LEAVING = 4,      // fades out, then removes itself
} PAGE_INDICATOR_STATE;

// gameStatusStep values animateMatchScene reacts to. Each HUD scene starts or ends on one of them.
typedef enum _MATCH_HUD_STEP {
    MATCH_HUD_STEP_START = 0,            // game start movie, inning transition, end of game: the HUD scene starts
    MATCH_HUD_STEP_HOMERUN_TICKER = 1,   // home run end: the score ticker starts
    MATCH_HUD_STEP_CHAMPIONSHIP = DEMO_VALUE(1, 2),     // championship: the championship HUD starts
    MATCH_HUD_STEP_SCOREBOARD_REMOVE = 9, // inning transition: the scoreboard is removed
} MATCH_HUD_STEP;

// .text:0x00099064 size:0x344 mapped:0x806D80F8
void animatePauseMenu(void) {
    PauseControl* pc = &pauseControl;
    u8 screen;
    u8 state;

    screen = pc->screen;
    if (screen == PAUSE_SCREEN_FIELDING_MENU || screen == PAUSE_SCREEN_BATTING_MENU) {
        state = pauseControl.state;
        if (state == PAUSE_MENU_STATE_OPEN) {
            if (g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] == 0) {
                insertSceneTask(pauseSubPanel_init, 2);
            }
            insertSceneTask(pauseOptionList_init, 2);
        }
    }
    screen = pc->screen;
    if (screen == PAUSE_SCREEN_FIELDER_SWAP || screen == PAUSE_SCREEN_BATTER_SWAP || screen == PAUSE_SCREEN_BATTING_SCOUT_FLAGS || (u8)(screen - PAUSE_SCREEN_FIELDING_SCOUT_FLAGS) <= 1 || screen == PAUSE_SCREEN_BATTING_STAR_MISSIONS) {
        pauseMenu_openTeamManagement();
    }
    screen = pc->screen;
    if (screen == PAUSE_SCREEN_FIELDING_HOW_TO_PLAY || screen == PAUSE_SCREEN_BATTING_HOW_TO_PLAY) {
        state = pauseControl.state;
        if (state == PAUSE_HELP_STATE_START_APPEAR) {
            insertSceneTask(pausePageIndicator_init, 2);
        }
    }
    screen = pc->screen;
    if (screen == PAUSE_SCREEN_BATTING_CONTROLS || screen == PAUSE_SCREEN_FIELDING_CONTROLS) {
        state = pauseControl.state;
        if (state == PAUSE_CONTROLS_STATE_START_APPEAR) {
            insertSceneTask(initMenuHeaderScene, 0);
#if VERSION >= VERSION_JP // the demos have no header of its own for Challenge mode
            if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
                SET_MENU(MENU_HEADER_PAUSE_CONTROLS);
            } else {
                SET_MENU(MENU_HEADER_CHALLENGE_PAUSE_CONTROLS);
            }
#else
            SET_MENU(MENU_HEADER_PAUSE_CONTROLS);
#endif
            insertSceneTask(pauseMenu_ControlsMenu, 2);
        }
    }
}

// .text:0x00098EA8 size:0x1BC mapped:0x806D7F3C
void pauseMenu_openTeamManagement(void) {
    PauseControl* pc = &pauseControl;

    if (pc->state == PAUSE_LINEUP_STATE_START_APPEAR) {
        insertSceneTask(initMenuHeaderScene, 2);
        memset(&menuNumber, 0, sizeof(menuNumber));
        switch (g_TeamManagement.teamMenuType[pauseControl.port]) {
        case TEAM_MENU_TYPE_FIELDER_SWAP:
#if VERSION >= VERSION_JP // the demos have no header of its own for Challenge mode
            SET_MENU(g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE ? MENU_HEADER_CHALLENGE_FIELDER_SWAP : MENU_HEADER_FIELDER_SWAP);
#else
            SET_MENU(MENU_HEADER_FIELDER_SWAP);
#endif
            break;
        case TEAM_MENU_TYPE_BATTER_SWAP:
            SET_MENU(MENU_HEADER_BATTER_SWAP);
            break;
        case TEAM_MENU_TYPE_SCOUT_FLAGS:
            SET_MENU(MENU_HEADER_SCOUT_FLAGS);
            break;
        case TEAM_MENU_TYPE_STAR_MISSIONS:
            SET_MENU(MENU_HEADER_STAR_MISSIONS);
            break;
        }
        createTeamManagementScreen_inGame(0, g_GameLogic.teamPort[pauseControl.port], pauseControl.port);
    }
    if (pc->state == PAUSE_LINEUP_STATE_START_LEAVE) {
#if VERSION >= VERSION_JP // the demos play the header's close animation
        menuNumber.removeNow = 1;
#else
        menuNumber.closeRequest = 1;
#endif
    }
}

// .text:0x00098DE0 size:0xC8 mapped:0x806D7E74
void pauseSubPanel_init(void) {
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, pauseSubPanelRecords);
    if (g_d_GameSettings.minigamesEnabled) {
        UI_RECORD(scene, REC_PAUSE_SUB_PANEL)->layer = 5;
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        UI_RECORD(scene, REC_PAUSE_SUB_PANEL)->layer = 6;
    }
    g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] = 1;
    scene->state = PAUSE_SUB_PANEL_STATE_START;
    currentDrawingItem->func = pauseSubPanel_update;
}

// .text:0x00098C20 size:0x1C0 mapped:0x806D7CB4
void pauseSubPanel_update(void) {
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (scene->state == PAUSE_SUB_PANEL_STATE_START) {
        scene->state = PAUSE_SUB_PANEL_STATE_SHOWN;
    } else if (scene->state == PAUSE_SUB_PANEL_STATE_SHOWN) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (g_Practice.pauseMenuActive != 0) {
                if (pauseControl.state == PRACTICE_PAUSE_STATE_START_RESUME) {
                    scene->state = PAUSE_SUB_PANEL_STATE_HIDING;
                }
            } else {
                goto remove;
            }
        } else if (g_d_GameSettings.minigamesEnabled) {
            if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED && pauseControl.state == MINIGAME_PAUSE_STATE_RESUME) {
                scene->state = PAUSE_SUB_PANEL_STATE_HIDING;
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
                if (pauseControl.state == MINIGAME_PAUSE_STATE_RESUME) {
                    scene->state = PAUSE_SUB_PANEL_STATE_HIDING;
                }
                if (pauseControl.state == MINIGAME_PAUSE_STATE_EXIT || pauseControl.state == MINIGAME_PAUSE_STATE_RETRY) {
                    goto remove;
                }
                return;
            }
        } else {
            if (pauseControl.screen == PAUSE_SCREEN_FIELDING_MENU || pauseControl.screen == PAUSE_SCREEN_BATTING_MENU) {
                if (pauseControl.state == PAUSE_MENU_STATE_RESUME) {
                    goto remove;
                }
            }
            if (pauseControl.optionListExit == OPTION_LIST_EXIT_NOW) {
                goto remove;
            }
        }
    } else if (scene->state == PAUSE_SUB_PANEL_STATE_HIDING) {
        UI_RECORD(scene, REC_PAUSE_SUB_PANEL)->playMode = UI_PLAY_BACKWARD;
        if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_PAUSE_SUB_PANEL)->frame) == 0) {
            goto remove;
        }
    }
    return;
// The exits above share this block. Moving the checks into an inline helper changes the code.
remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] = 0;
}

// .text:0x0009894C size:0x2D4 mapped:0x806D79E0
void pauseOptionList_init(void) {
    const PauseOptionLayout* layout;
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;
    int i;
    int rows;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, pauseOptionListRecords);
    if ((!g_d_GameSettings.minigamesEnabled && g_GameLogic.gameStatus == GAME_STATUS_PAUSED) ||
        (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.gameStatus == GAME_STATUS_PAUSED) ||
        (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES && g_Minigame.pauseInd != 0)) {
        UI_RECORD(scene, 0)->flags &= ~UI_FLAG_VISIBLE;
    }
    rows = pauseOptionSets[pauseControl.optionSet].rows;
    layout = &pauseOptionLayouts[rows - 2];
    UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->elementIndex = layout->panelElement;
    UI_RECORD(scene, REC_PAUSE_OPTION_LABEL)->elementIndex = layout->labelElement;
    UI_RECORD(scene, REC_PAUSE_OPTION_LABEL)->frame = UI_FRAME(pauseOptionSets[pauseControl.optionSet].labelFrame);
    for (i = 0; i < rows; i++) {
        const PauseOptionLayout* row = &pauseOptionLayouts[rows - 2];
        int icon;

        UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, i)->anchorSub = row->anchors[i];
        UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, i)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, i)->playMode = UI_PLAY_FORWARD;
        icon = pauseOptionSets[pauseControl.optionSet].icons[i];
        if (g_d_GameSettings.exhibitionMatchInd == 0 && icon == 3) {
            icon = 0x12;
        }
        overrideUIPartTexture(scene, i + REC_PAUSE_OPTION_ROWS, 1, US_JP_DEMO(0xCF, 0xCE, 0xCD), icon);
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.pauseMenuActive != 0) {
            UI_RECORD(scene, 0)->flags &= ~UI_FLAG_VISIBLE;
        } else if (g_Practice.completionMenuActive != 0) {
            UI_RECORD(scene, 0)->layer = 5;
        }
    }
    pauseControl.optionListExit = OPTION_LIST_EXIT_NONE;
    scene->state = PAUSE_OPTION_LIST_STATE_START;
    scene->rows = rows;
    scene->alpha = 0xFF;
    scene->counter = 0;
    g_MatchHudState[MATCH_HUD_PAUSE_OPTIONS_OPEN] = 1;
    currentDrawingItem->func = pauseOptionList_update;
}

// .text:0x00098434 size:0x518 mapped:0x806D74C8
void pauseOptionList_update(void) {
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;
    UIRecord* rec;
    s32 dir = 0;
    s32 i;
    s32 j;
    s32 frame;

    if (scene->counter < 0xFFFE) {
        scene->counter++;
    } else {
        scene->counter = 0xFFFF;
    }
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        goto remove;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        if (pauseControl.state == MINIGAME_PAUSE_STATE_QUIT_PROMPT) {
            dir = 1;
        } else if (pauseControl.state == MINIGAME_PAUSE_STATE_QUIT) {
            dir = 2;
        }
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        if (pauseControl.state == TOY_FIELD_PAUSE_STATE_QUIT_PROMPT) {
            dir = 1;
        } else if (pauseControl.state == TOY_FIELD_PAUSE_STATE_QUIT) {
            dir = 2;
        }
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (pauseControl.state == PRACTICE_PAUSE_STATE_QUIT_PROMPT) {
            dir = 1;
        } else if (pauseControl.state == PRACTICE_PAUSE_STATE_QUIT) {
            dir = 2;
        }
    } else {
        if (pauseControl.state == PAUSE_MENU_STATE_QUIT_PROMPT) {
            dir = 1;
        } else if (pauseControl.state == PAUSE_MENU_STATE_QUIT) {
            dir = 2;
        }
    }
    if (dir != 0) {
        scene->alpha -= 0x10;
        if (scene->alpha <= 0x80) {
            scene->alpha = 0x80;
        }
        UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->rgba = (UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->rgba & ~0xFF) | scene->alpha;
    } else {
        scene->alpha += 0x10;
        if (scene->alpha >= 0xFF) {
            scene->alpha = 0xFF;
        }
        UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->rgba = (UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->rgba & ~0xFF) | scene->alpha;
    }
    if (scene->state == PAUSE_OPTION_LIST_STATE_START) {
        scene->state++;
    } else if (scene->state == PAUSE_OPTION_LIST_STATE_OPENING) {
        for (i = 0; i < scene->rows; i++) {
            rec = UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, i);
            frame = UI_FRAME_NUMBER(rec->frame);
            if (frame >= 3) {
                rec->playMode = UI_PLAY_STOP;
            }
        }
        frame = UI_FRAME_NUMBER(UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->frame);
        if (frame >= pauseOptionLayouts[scene->rows - 2].readyFrame) {
            scene->state = PAUSE_OPTION_LIST_STATE_OPEN;
        }
    } else if (scene->state == PAUSE_OPTION_LIST_STATE_OPEN) {
        for (j = 0; j < scene->rows; j++) {
            if (j == pauseControl.cursor) {
                rec = UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, j);
                frame = UI_FRAME_NUMBER(rec->frame);
                if (frame >= 8) {
                    rec->playMode = UI_PLAY_STOP;
                } else {
                    rec->playMode = UI_PLAY_FORWARD;
                }
            } else {
                rec = UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, j);
                frame = UI_FRAME_NUMBER(rec->frame);
                if (frame <= 3) {
                    rec->playMode = UI_PLAY_STOP;
                } else {
                    rec->playMode = UI_PLAY_BACKWARD;
                }
            }
        }
        if (pauseControl.optionListExit == OPTION_LIST_EXIT_NOW) {
            goto remove;
        }
        if (pauseControl.optionListExit != OPTION_LIST_EXIT_NONE) {
            scene->state = PAUSE_OPTION_LIST_STATE_CLOSING;
        }
    } else if (scene->state == PAUSE_OPTION_LIST_STATE_CLOSING) {
        frame = UI_FRAME_NUMBER(UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->frame);

        for (i = 0; i < scene->rows; i++) {
            if (frame <= pauseOptionExitFrames[scene->rows - 2][i]) {
                if (i == pauseControl.cursor) {
                    UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, i)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD_AT(scene, REC_PAUSE_OPTION_ROWS, i)->playMode = UI_PLAY_BACKWARD;
                }
            }
        }
        UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->playMode = UI_PLAY_BACKWARD;
        UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
        frame = UI_FRAME_NUMBER(UI_RECORD(scene, REC_PAUSE_OPTION_PANEL)->frame);
        if (frame <= 0) {
            goto remove;
        }
    }
    if (dir == 1 && pauseControl.stateFrames == 1) {
        if (g_d_GameSettings.exhibitionMatchInd == 0) {
            messageBox_open(1, 0, 1, TEXT_BANK_MENUS, TEXT_MENUS_QUIT_PROMPT_NOT_EXHIBITION);
        } else {
            messageBox_open(1, 0, 1, TEXT_BANK_MENUS, TEXT_MENUS_QUIT_PROMPT);
        }
        insertSceneTask(messageBox_init, 2);
    }
    return;
// The exits above share this block. Moving the checks into an inline helper changes the code.
remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    pauseControl.optionListExit = OPTION_LIST_EXIT_DONE;
    g_MatchHudState[MATCH_HUD_PAUSE_OPTIONS_OPEN] = 0;
}

// .text:0x000983B8 size:0x7C mapped:0x806D744C
void pausePageIndicator_init(void) {
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, pausePageIndicatorRecords);
    g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 0;
    scene->state = PAGE_INDICATOR_STATE_START;
    scene->rows = pauseControl.helpPage;
    scene->alpha = 0;
    currentDrawingItem->func = pausePageIndicator_update;
}

// .text:0x00098028 size:0x390 mapped:0x806D70BC
void pausePageIndicator_update(void) {
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;
    UIRecord* rec;
    u8 state;
    int x = 0;
    int done;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || (state = pauseControl.state) == PAUSE_HELP_STATE_DONE) {
        goto remove;
    }
#if VERSION >= VERSION_JP // the demos don't make an exception for Practice
    if (inningSetting.starSkillsSetting == 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
#else
    if (inningSetting.starSkillsSetting == 0) {
#endif
        x = 1;
    }
    if (scene->state == PAGE_INDICATOR_STATE_START) {
        UI_RECORD(scene, REC_PAUSE_PAGE_DOTS)->frame = UI_FRAME(pausePageIndicatorFrames[x][scene->rows]);
        if (scene->alpha == 0) {
            UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->frame = 0;
            UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->playMode = UI_PLAY_FORWARD;
        } else {
            UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->frame = UI_FRAME(15);
            UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->playMode = UI_PLAY_BACKWARD;
        }
        g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 1;
        scene->state++;
    } else if (scene->state == PAGE_INDICATOR_STATE_ANIMATING) {
        if (scene->alpha == 0) {
            rec = UI_RECORD(scene, REC_PAUSE_PAGE_FADE);
            if (UI_FRAME_NUMBER(rec->frame) >= 8) {
                rec->playMode = UI_PLAY_STOP;
                scene->state++;
            }
        } else {
            rec = UI_RECORD(scene, REC_PAUSE_PAGE_FADE);
            if (UI_FRAME_NUMBER(rec->frame) <= 8) {
                rec->playMode = UI_PLAY_STOP;
                scene->state++;
            }
        }
        g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 1;
    } else if (scene->state == PAGE_INDICATOR_STATE_SHOWN) {
        g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 0;
        if ((g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && pauseControl.practiceHelpState == PRACTICE_HELP_STATE_START_LEAVE) ||
            (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE && state == PAUSE_HELP_STATE_LEAVE)) {
            UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->playMode = UI_PLAY_FORWARD;
            scene->alpha = 0;
            scene->state = PAGE_INDICATOR_STATE_LEAVING;
        } else if (pauseControl.helpPage != scene->rows) {
            scene->rows = pauseControl.helpPage;
            UI_RECORD(scene, REC_PAUSE_PAGE_DOTS)->frame = UI_FRAME(pausePageIndicatorFrames[x][scene->rows]);
        }
    } else {
        g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 1;
        done = 0;
        if (scene->alpha == 0) {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->frame) >= 0xF) {
                done = 1;
            }
        } else {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->frame) == 0) {
                done = 1;
            }
        }
        if (done) {
            scene->rows = pauseControl.helpPage;
            UI_RECORD(scene, REC_PAUSE_PAGE_FADE)->playMode = UI_PLAY_STOP;
            if (scene->state == PAGE_INDICATOR_STATE_PAGE_CHANGE) {
                scene->state = PAGE_INDICATOR_STATE_START;
            } else {
                goto remove;
            }
        }
    }
    return;
// The exits above share this block. Moving the checks into an inline helper changes the code.
remove:
    removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
    removeCurrentDrawingItem();
    g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 0;
}

// .text:0x00097CEC size:0x33C mapped:0x806D6D80
void pauseMenu_ControlsMenu(void) {
    int i;
    u32 team;
    int base;
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, pauseControlsMenuRecords);
    for (i = 0; i < 2; i++) {
        if (g_GameLogic.teamIsCPU[i]) {
            team = g_GameLogic.teamPort[i] + 4;
        } else {
            team = g_GameLogic.teamPort[i];
        }
        if (i == 0) {
            overrideUIPartTexture(scene, REC_PAUSE_CONTROLS_PORT_TEAM_0, 1, DEMO_VALUE(0x45, 0x46), team);
        } else {
            overrideUIPartTexture(scene, REC_PAUSE_CONTROLS_PORT_TEAM_1, 1, DEMO_VALUE(0x45, 0x46), team);
        }
    }
    for (i = 0; i < 4; i++) {
        overrideUIPartTexture(scene, i + REC_PAUSE_CONTROLS_OPTION_TEAM_0, 1, EU_VALUE(0x11B, US_JP_DEMO(0x11A, 0x116, 0x115)), i);
        overrideUIPartTexture(scene, i + REC_PAUSE_CONTROLS_OPTION_TEAM_1, 1, EU_VALUE(0x11B, US_JP_DEMO(0x11A, 0x116, 0x115)), i);
    }
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            base = REC_PAUSE_CONTROLS_TOGGLE_TEAM_0;
        } else {
            base = REC_PAUSE_CONTROLS_TOGGLE_TEAM_1;
        }
        overrideUIPartTexture(scene, base, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[0]);
        overrideUIPartTexture(scene, base, 2, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[1]);
        if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].easyBatting) {
            UI_RECORD(scene, base)->frame = UI_FRAME(10);
        }
        overrideUIPartTexture(scene, base + 1, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[2]);
        overrideUIPartTexture(scene, base + 1, 2, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[3]);
        if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoFielding) {
            UI_RECORD(scene, base + 1)->frame = UI_FRAME(10);
        }
        overrideUIPartTexture(scene, base + 2, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[4]);
        overrideUIPartTexture(scene, base + 2, 2, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[5]);
        if (inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoRunning) {
            UI_RECORD(scene, base + 2)->frame = UI_FRAME(10);
        }
        overrideUIPartTexture(scene, base + 3, 1, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[7]);
        overrideUIPartTexture(scene, base + 3, 2, EU_VALUE(0x117, US_JP_DEMO(0x116, 0x112, 0x111)), controlOptionLabelFrames[6]);
        if (!inningSetting.controlOptions[g_GameLogic.teamPort[i]].dropSpot) {
            UI_RECORD(scene, base + 3)->frame = UI_FRAME(10);
        }
    }
    UI_RECORD(scene, REC_PAUSE_CONTROLS_CAPTAIN_TEAM_0)->frame = UI_FRAME(Static_Stats_Tables.captainSelectedID[0]);
    UI_RECORD(scene, REC_PAUSE_CONTROLS_CAPTAIN_TEAM_1)->frame = UI_FRAME(Static_Stats_Tables.captainSelectedID[1]);
    scene->counter = 0;
    currentDrawingItem->func = pauseControlsMenu_update;
}

// .text:0x000978DC size:0x410 mapped:0x806D6970
void pauseControlsMenu_update(void) {
    PauseMenuScene* scene = (PauseMenuScene*)currentDrawingItem;
    int row;
    int j;
    int i;
    int b;
    int c;
    int a;
    int on;

    u8 state;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && (state = pauseControl.state) != PAUSE_CONTROLS_STATE_DONE) {
        if (pauseControl.state == PAUSE_CONTROLS_STATE_START_LEAVE) {
            UI_RECORD(scene, 0)->playMode = UI_PLAY_BACKWARD;
            UI_RECORD(scene, 2)->playMode = UI_PLAY_BACKWARD;
#if VERSION >= VERSION_JP // the demos remove the header when the menu has closed
            menuNumber.removeNow = 1;
#endif
            scene->counter = 9;
        }
        if (scene->counter == 9) {
            return;
        }
        if (pauseControl.controlOptionRow[pauseControl.port] == CONTROL_OPTION_ROW_NONE) {
            UI_RECORD(scene, 1)->playMode = UI_PLAY_FORWARD;
        } else {
            if (UI_FRAME_NUMBER(UI_RECORD(scene, 1)->frame) > 10) {
                UI_RECORD(scene, 1)->frame = UI_FRAME(10);
            }
            UI_RECORD(scene, 1)->playMode = UI_PLAY_BACKWARD;
        }
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 4; j++) {
                row = j + REC_PAUSE_CONTROLS_OPTION_TEAM_1;
                if (i == 0) {
                    row = j + REC_PAUSE_CONTROLS_OPTION_TEAM_0;
                }
                if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_EASY_BATTING + j) {
                    UI_RECORD(scene, row)->playMode = UI_PLAY_FORWARD;
                } else {
                    if (UI_FRAME_NUMBER(UI_RECORD(scene, row)->frame) > 10) {
                        UI_RECORD(scene, row)->frame = UI_FRAME(10);
                    }
                    UI_RECORD(scene, row)->playMode = UI_PLAY_BACKWARD;
                }
                c = j + REC_PAUSE_CONTROLS_TOGGLE_TEAM_1;
                if (i == 0) {
                    c = j + REC_PAUSE_CONTROLS_TOGGLE_TEAM_0;
                }
                if (j == 0) {
                    on = inningSetting.controlOptions[g_GameLogic.teamPort[i]].easyBatting;
                } else if (j == 1) {
                    on = inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoFielding;
                } else if (j == 2) {
                    on = inningSetting.controlOptions[g_GameLogic.teamPort[i]].autoRunning;
                } else {
                    on = inningSetting.controlOptions[g_GameLogic.teamPort[i]].dropSpot ^ 1;
                }
                if (on) {
                    UI_RECORD(scene, c)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD(scene, c)->playMode = UI_PLAY_BACKWARD;
                }
                if (i == 0) {
                    if (on) {
                        a = j + 0x11;
                        c = j + 0x15;
                    } else {
                        a = j + 0x15;
                        c = j + 0x11;
                    }
                    b = j + 0xD;
                } else {
                    if (on) {
                        a = j + 0x29;
                        c = j + 0x2D;
                    } else {
                        a = j + 0x2D;
                        c = j + 0x29;
                    }
                    b = j + 0x25;
                }
                if (pauseControl.controlOptionRow[i] == CONTROL_OPTION_ROW_EASY_BATTING + j) {
                    UI_RECORD(scene, a)->flags |= UI_FLAG_VISIBLE;
                    UI_RECORD(scene, b)->playMode = UI_PLAY_FORWARD;
                } else {
                    UI_RECORD(scene, a)->flags &= ~UI_FLAG_VISIBLE;
                    UI_RECORD(scene, b)->playMode = UI_PLAY_BACKWARD;
                }
                UI_RECORD(scene, c)->flags &= ~UI_FLAG_VISIBLE;
            }
        }
    } else {
        removeGraphicsElementFromScene((DrawingSceneStruct*)scene);
        removeCurrentDrawingItem();
#if VERSION < VERSION_JP // the demos remove the header when the menu has closed
        menuNumber.removeNow = 1;
#endif
    }
}

// .text:0x00097800 size:0xDC mapped:0x806D6894
void initMatchHud(void) {
    g_MatchHudState[MATCH_HUD_REMOVE_ALL] = 0;
    g_MatchHudState[MATCH_HUD_AT_BAT_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_LIVE_BALL_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_STAR_GAUGE_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_SCORE_POPUP] = 0;
    g_MatchHudState[MATCH_HUD_RUN_SCORED] = 0;
    g_MatchHudState[MATCH_HUD_END_FILES_LOADED] = 0;
    g_MatchHudState[MATCH_HUD_SPLIT_SCREEN] = 0;
    g_MatchHudState[MATCH_HUD_VS_MATCHUP] = 0;
    g_MatchHudState[MATCH_HUD_REPLAY_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] = 0;
    g_MatchHudState[MATCH_HUD_REPLAY_PENDING_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_MINI_MAP_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_TOY_FIELD_SCORE_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_TURN_HUD_PENDING] = 0;
    g_MatchHudState[MATCH_HUD_MENU_BANNER_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_CHAR_SELECT_HUD] = 0;
    g_MatchHudState[MATCH_HUD_MENU_INFO_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_PRACTICE_TYPE_ICONS_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_PRACTICE_SUB_MENU_PRE_OPENED] = 0;
    g_MatchHudState[MATCH_HUD_PRACTICE_GOAL_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_PAUSE_SUB_PANEL_OPEN] = 0;
    g_MatchHudState[MATCH_HUD_PAUSE_OPTIONS_OPEN] = 0;
    g_MatchHudState[MATCH_HUD_PAGE_INDICATOR_BUSY] = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xC4)] = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xBE)] = 0;
    g_MatchHudState[MATCH_HUD_BYTE(0xBF)] = 0;
    g_MatchHudState[MATCH_HUD_SCOUT_MISSION] = 0;
    g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 0;
#if VERSION >= VERSION_JP // not in the demos
    g_MatchHudState[MATCH_HUD_SCOUT_COUNTDOWN_SHOWN] = 0;
    g_MatchHudState[MATCH_HUD_HOME_RUN_TICKER_SHOWN] = 0;
#endif
    if (g_d_GameSettings.minigamesEnabled == 0) {
        insertSceneTask(offscreenFielderIndicator_init, 2);
    }
    insertSceneTask(ballLandingMarker_init, 2);
}

// .text:0x000973EC size:0x414 mapped:0x806D6480
void animateMatchScene(void) {
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0) {
        if (g_Stats.replayInd != 0) {
            g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] = 0;
        } else {
            manageEventStates();
            if (g_MatchHudState[MATCH_HUD_MINI_MAP_SHOWN] == 0 && g_GameLogic.hudElementLoadingInd != 0) {
                insertSceneTask(drawDiamondMiniMap_init, 2);
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    insertSceneTask(toyFieldHud_turnCounterInit, 2);
                }
            }
            matchHudDrawingControl();
            hud_ScoreUpdate_ToyFieldOffScreenPlayers();
            if (g_MatchHudState[MATCH_HUD_SCOUT_RESULT] == 1) {
                g_MatchHudState[MATCH_HUD_SCOUT_RESULT] = 2;
                insertSceneTask(scoutMissionCountdown_init, 2);
                if (scoutState.scoutResult == SCOUT_RESULT_SUCCEEDED) {
                    insertSceneTask(scoutMissionProgress_init, 2);
                }
            }
            if (g_d_GameSettings.exhibitionMatchInd == 0 && g_GameLogic.gameStatus == GAME_STATUS_AT_BAT &&
                g_MatchHudState[MATCH_HUD_SCOUT_MISSION] == 1 && g_HudEventQueue.currentEvent == HUD_BANNER_NONE) {
                insertSceneTask(scoutMissionStart_init, 2);
                insertSceneTask(scoutMissionProgress_init, 2);
                g_MatchHudState[MATCH_HUD_SCOUT_MISSION] = 2;
            }
            if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE) {
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_START) {
                    insertSceneTask(teamLogosHud_init, 2);
                }
            } else if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_START) {
                    insertSceneTask(manageScoreboardGraphic, 2);
                    insertSceneTask(upcomingBattersHud_init, 2);
                    g_MatchHudState[MATCH_HUD_SCOREBOARD_INNING] = g_Scores.Inning;
                    g_MatchHudState[MATCH_HUD_SCOREBOARD_HALF_INNING] = g_Scores.halfInning;
                }
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_SCOREBOARD_REMOVE) {
                    g_MatchHudState[MATCH_HUD_SCOREBOARD_REMOVE] = 1;
                }
            } else if (g_GameLogic.gameStatus == GAME_STATUS_END_OF_GAME) {
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_START) {
                    insertSceneTask(endOfGameHud_init, 2);
                }
            } else if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
                animatePauseMenu();
            } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {
                animateMVP_GameEnd();
            } else if (g_GameLogic.gameStatus == GAME_STATUS_STAR_CHANCE_VS) {
                if (g_MatchHudState[MATCH_HUD_SPLIT_SCREEN] != 0) {
                    if (g_d_GameSettings.exhibitionMatchInd == 0) {
                        insertSceneTask(scoutMissionIntro_init, 2);
                        insertSceneTask(scoutMissionProgress_init, 2);
                    } else {
                        insertSceneTask(starChanceVsHud_init, 2);
                    }
                    playSoundEffect(SFX_STAR_CHANCE_VS);
                    g_MatchHudState[MATCH_HUD_SPLIT_SCREEN] = 0;
                }
            } else if (g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP) {
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_CHAMPIONSHIP) {
                    insertSceneTask(championshipHud_init, 2);
                }
            } else if (g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END) {
#if VERSION >= VERSION_JP // the demos do not record that the ticker is open
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_HOMERUN_TICKER && g_MatchHudState[MATCH_HUD_HOME_RUN_TICKER_SHOWN] == 0) {
                    insertSceneTask(homeRunScoreTicker_init, 2);
                    g_MatchHudState[MATCH_HUD_HOME_RUN_TICKER_SHOWN] = 1;
#else
                if (g_GameLogic.gameStatusStep == MATCH_HUD_STEP_HOMERUN_TICKER) {
                    insertSceneTask(homeRunScoreTicker_init, 2);
#endif
                }
            }
            if (g_Stats.replayInd == 0 && g_Stats.replayPending != REPLAY_PENDING_NONE && g_MatchHudState[MATCH_HUD_REPLAY_PENDING_SHOWN] == 0 &&
                g_GameLogic.playOver == 0 && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                insertSceneTask(replayPendingHud_init, 2);
                g_MatchHudState[MATCH_HUD_REPLAY_PENDING_SHOWN] = 1;
            }
        }
        if (g_MatchHudState[MATCH_HUD_REPLAY_SHOWN] == 0 && g_MatchHudState[MATCH_HUD_REPLAY_REQUESTED] != 0) {
            insertSceneTask(replayHud_init, 2);
        }
        g_MatchHudState[MATCH_HUD_RUN_SCORED] = 0;
    }
}

// .text:0x000972C8 size:0x124 mapped:0x806D635C
void unregisterMatchHudObjects(void) {
    g_MatchHudState[MATCH_HUD_REMOVE_ALL] = 1;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO) {
        endDemo();
        unregisterUIContainer(0x16);
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME ||
        g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE ||
        g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO) {
        unregisterUIContainer(MATCH_UI_TAG_LOGO_TEAM_1);
        unregisterUIContainer(MATCH_UI_TAG_LOGO_TEAM_0);
    }
    unregisterUIContainer(MATCH_UI_TAG_TEXT);
    unregisterUIContainer(5);
    unregisterUIContainer(4);
    if (g_d_GameSettings.minigamesEnabled) {
        unregisterUIContainer(0x14);
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            unregisterUIContainer(0xE);
        }
        unregisterUIContainer(3);
        unregisterUIContainer(9);
        unregisterUIContainer(0xD);
        unregisterUIContainer(0x11);
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        unregisterUIContainer(0xB);
        unregisterUIContainer(9);
    }
    if (g_MatchHudState[MATCH_HUD_END_FILES_LOADED] != 0) {
        unregisterUIContainer(MATCH_UI_TAG_STAT_BOOK);
    }
}

// .text:0x000972A0 size:0x28 mapped:0x806D6334
void setHudRecordSlotState(DrawingSceneStruct* node, int slot, int handle, int state) {
    setUIPartTextureFromElement(node, slot, handle, 0x28, state);
}

// .text:0x00097144 size:0x15C mapped:0x806D61D8
void manageEventStates(void) {
    BOOL started = FALSE;
    u8 status = g_GameLogic.gameStatus;

    if (status == GAME_STATUS_INNING_TRANSITION ||
        (u8)(status - GAME_STATUS_HOMERUN_END) <= GAME_STATUS_CHAMPIONSHIP - GAME_STATUS_HOMERUN_END ||
        status == GAME_STATUS_0x18) {
        g_HudEventQueue.queue[0] = 0;
        g_HudEventQueue.queue[1] = 0;
        g_HudEventQueue.queue[2] = 0;
        g_HudEventQueue.queue[3] = 0;
        g_HudEventQueue.queue[4] = 0;
    } else {
        if (g_HudEventQueue.currentEvent == HUD_BANNER_NONE) {
            u8 next = g_HudEventQueue.queue[0];

            if (next != 0) {
                if (g_Stats.replayInd == 0) {
                    started = TRUE;
                    g_HudEventQueue.currentEvent = next;
                    g_HudEventQueue.queue[0] = g_HudEventQueue.queue[1];
                    g_HudEventQueue.queue[1] = g_HudEventQueue.queue[2];
                    g_HudEventQueue.queue[2] = g_HudEventQueue.queue[3];
                    g_HudEventQueue.queue[3] = g_HudEventQueue.queue[4];
                    g_HudEventQueue.queue[4] = 0;
                    g_HudEventQueue.framesInCurrentEvent = 0;
                }
                sndFXKeyOff(sound_crowd_EffectsStruct.batterChargeVoice);
            }
        } else {
            g_HudEventQueue.framesInCurrentEvent++;
            if (g_HudEventQueue.queue[0] != 0 && g_HudEventQueue.framesInCurrentEvent < 60) {
                g_HudEventQueue.framesInCurrentEvent = 60;
            }
        }
        if (hudEventTimings[g_HudEventQueue.currentEvent].elementIndex >= 0 && started) {
            insertSceneTask(inGameEventBanner_init, 2);
        }
    }
}
