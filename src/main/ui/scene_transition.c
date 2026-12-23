#include "main/ui/scene_transition.h"
#include "main/system/scene_task_list.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/system/memory_stack.h"
#include "main/graphics/texture_header.h"
#include "main/file/dvdsys.h"
#include "game/match_setup/match_loading.h"
#include "main/text/text.h"
#include "main/team_management/character_tables.h"
#include "main/file/dvd_cancel.h"
#include "main/file/assets.h"
#include "main/ui/transition_portrait_draw.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"
#include "musyx/musyx.h"

// 0x80020278-0x80021188: one translation unit by its .sdata and .data order
// (docs/splits.md, 2026-11-21).

SceneChangeState sceneTransition;

// The loading tip textures are the last 17 entries of CommonUIFiles_main (see match_transition.c).
#define LOADING_TIP_TEXTURE_BASE 0x2D
// textureFileLast when no tip has been shown.
#define TEXTURE_FILE_NONE 0xFF

MatchFileDescriptor CommonUIFiles_main[62] = {
    { ASSET_TEX_IN_GAME_HUD_TEXT_COUNTS_TEAM_NAMES_RESULTS },
    { ASSET_TEX_HUD_FRAMES },
    { ASSET_TEX_CONTROLS_SCREEN },
    { ASSET_TEX_RESULTS_AND_RANKING_SCREENS },
    { ASSET_TEX_PLAY_CALL_TEXT_DOUBLE_LIGHTNING },
    { ASSET_TEX_MENU_BARS_AND_CURSORS },
    { ASSET_TEX_HELP_SCREENS_BATTING_MARIO },
    { ASSET_TEX_HELP_SCREENS_PITCHING_BOWSER },
    { ASSET_TEX_HELP_SCREENS_3 },
    { ASSET_TEX_HELP_SCREENS_4 },
    { ASSET_TEX_HELP_SCREENS_5 },
    { ASSET_TEX_HELP_SCREENS_6 },
    { ASSET_TEX_HELP_SCREENS_7 },
    { ASSET_TEX_HELP_SCREENS_8 },
    { ASSET_TEX_PRACTICE_ICONS_BALL_BAT_GOOD_JOB },
    { ASSET_TEX_TEXT_GLYPH_SHEETS },
    { ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS },
    { ASSET_TEX_TEAM_NAME_LOGOS_MARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_LUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_PEACH },
    { ASSET_TEX_TEAM_NAME_LOGOS_DAISY },
    { ASSET_TEX_TEAM_NAME_LOGOS_YOSHI },
    { ASSET_TEX_TEAM_NAME_LOGOS_BIRDO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR },
    { ASSET_TEX_HELP_TEXT_PAGES },
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
    { ASSET_TEX_RECORDS_BOOK },
    { ASSET_STADIUM_PREVIEWS },
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
    { ASSET_TEX_TITLE_SCREEN_LOGO_AND_ARTWORK },
    { ASSET_TEX_TITLE_SCREEN_MARIO_AND_DK_ARTWORK },
    { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP },
    { ASSET_TEX_CHARACTER_PORTRAITS_DOTTED },
    { ASSET_TEX_BLANK_TEXTURE_1 },
    { ASSET_TEX_BLANK_TEXTURE_2 },
    { ASSET_TEX_BLANK_TEXTURE_3 },
    { ASSET_TEX_BLANK_TEXTURE_4 },
    { ASSET_TEX_BLANK_TEXTURE_5 },
    { ASSET_TEX_BLANK_TEXTURE_6 },
    { ASSET_TEX_BLANK_TEXTURE_7 },
    { ASSET_TEX_LOADING_TIP_WELCOME_TO_MARIO_SUPERSTAR_BASEBALL },
    { ASSET_TEX_LOADING_TIP_WHAT_S_A_STAR_CHANCE },
    { ASSET_TEX_LOADING_TIP_STAR_CHANCE },
    { ASSET_TEX_LOADING_TIP_WHAT_S_CHEMISTRY },
    { ASSET_TEX_LOADING_TIP_WATCH_YOUR_STAMINA },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_BLOCKS },
    { ASSET_TEX_LOADING_TIP_WATCH_OUT_FOR_BARRELS },
    { ASSET_TEX_LOADING_TIP_CAREFUL_WHEN_YOU_CROSS_THE_RIVER },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_A_KLAPTRAP },
    { ASSET_TEX_LOADING_TIP_STAY_AWAY_FROM_CHAIN_CHOMPS },
    { ASSET_TEX_LOADING_TIP_FORECAST_SANDSTORMS },
    { ASSET_TEX_LOADING_TIP_TEAM_STARS_ARE_HIDDEN_IN_THE_SAND },
    { ASSET_TEX_LOADING_TIP_PIRANHA_PLANT_INFESTATION },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_STAR_PIRANHA_PLANT },
    { ASSET_TEX_LOADING_TIP_THWOMPS_CAN_BE_A_PAIN },
    { ASSET_TEX_LOADING_TIP_DON_T_GET_BURNT },
    { ASSET_TEX_LOADING_TIP_AIM_FOR_THE_STAR_PANEL },
};

// Rows of transitionRecordDescs.
enum {
    REC_TRANSITION_FADE = 0,              // the full-screen plate; its alpha is the fade
    REC_TRANSITION_RANDOM = 1,            // the wipe; element is picked from randomTransitionElements
    REC_TRANSITION_PORTRAIT = 2,          // the character portrait wipe; parts 2 to 13
    REC_TRANSITION_LOADING_BACKDROP = 3,  // shown in the loading states
    REC_TRANSITION_CAPTION = 4,           // the loading caption text
};

UIRecordDescriptor transitionRecordDescs[6] = {
    { 0, 0x14, { 0.0f, 0.0f }, 0x00000000, UI_DESC_STOPPED, 1, UI_NO_PARENT, 0, 0.0f, FALSE, 1, 0 },  // REC_TRANSITION_FADE
    UI_DESC(0x15, UI_DESC_PLAYING, 1, UI_NO_PARENT, 0, 0),  // REC_TRANSITION_RANDOM
    UI_DESC(0x10, UI_DESC_PLAYING, 1, UI_NO_PARENT, 0, 0),  // REC_TRANSITION_PORTRAIT
    UI_DESC(0xD, UI_DESC_PLAYING, 1, UI_NO_PARENT, 0, 0),  // REC_TRANSITION_LOADING_BACKDROP
    { UI_DESC_TEXT, 0xE, { 0.0f, 0.0f }, 0xFFFFFFFF, 0, 1, UI_NO_PARENT, 0, 0.0f, 0, 1, 0 },  // REC_TRANSITION_CAPTION
    { UI_DESC_END },
};

// Rows of transitionOverlayRecordDescs.
enum {
    REC_OVERLAY_PLAY = 0,       // plays forward to run the overlay; the task ends when it finishes
};

UIRecordDescriptor transitionOverlayRecordDescs[2] = {
    UI_DESC(0x1, UI_DESC_STOPPED, 1, UI_NO_PARENT, 13, 0),  // REC_OVERLAY_PLAY
    { UI_DESC_END },
};

u32 portraitFrameByCaptain[6] = {0, 1, 2, 3, 4, 5};

u16 randomTransitionElements[2] = {0x15, 0x09};
DECL_SECT(".sdata") u8 stadiumUIFileIndex[12] = {0, 1, 2, 3, 4, 5, 6};

void startTransitionOverlayTask(void);

BOOL loadSceneTransitionTexture(s32 file) {
    MatchFileDescriptor* desc;

    if (sceneTransition.textureStage == 0) {
        desc = &CommonUIFiles_main[file + LOADING_TIP_TEXTURE_BASE];
        sceneTransition.texture = allocateAlignedMemoryBlock(0x20, desc->flagsAndSize & 0x0FFFFFFF);
        ARAMTransfer(desc, (s32)sceneTransition.texture, 1, 0);
        sceneTransition.textureFile = file;
        sceneTransition.textureAlpha = 0;
        sceneTransition.textureStage++;
    } else if (sceneTransition.textureStage == 1) {
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            return FALSE;
        }
        convertTextureHeader(sceneTransition.texture);
        sceneTransition.image = &((TextureHeader*)sceneTransition.texture)->records[*(u16*)((u8*)sceneTransition.texture + 0x20)];
        sceneTransition.textureStage = 2;
        return TRUE;
    }
    return FALSE;
}

BOOL loadStadiumUIFile(void) {
    return loadUIContainer(&CommonUIFiles_main[stadiumUIFileIndex[g_d_GameSettings.StadiumID] + 0x26], 0xD) != 0;
}

void changeSceneWithPortrait(E(u8, SCENE_TRANSITION) request, s8 charID) {
    if (charID >= 0) {
        sceneTransition.transitionPortraitCharID = charID;
    }
    if (request == SCENE_TRANSITION_OVERLAY_PLAY) {
        sceneTransition.state = SCENE_TRANSITION_OVERLAY_PLAY;
        sceneTransition.requestDuration = 1;
        insertSceneTask(startTransitionOverlayTask, 2);
        return;
    }
    if (request == SCENE_TRANSITION_FADE_IN || request == SCENE_TRANSITION_RANDOM_IN || request == SCENE_TRANSITION_LOADING_IN) {
        u8 current = sceneTransition.state;

        if (current >= SCENE_TRANSITION_RANDOM_OUT && current <= SCENE_TRANSITION_RANDOM_IN) {
            request = SCENE_TRANSITION_RANDOM_IN;
        } else if (current >= SCENE_TRANSITION_PORTRAIT_IN && current <= SCENE_TRANSITION_PORTRAIT_OUT) {
            request = SCENE_TRANSITION_PORTRAIT_IN;
        } else if (current >= SCENE_TRANSITION_LOADING_IN && current <= SCENE_TRANSITION_LOADING_OUT) {
            request = SCENE_TRANSITION_LOADING_IN;
        } else {
            request = SCENE_TRANSITION_FADE_IN;
        }
    }
    sceneTransition.request = request;
    sceneTransition.requestDuration = 1;
}

void changeScene(E(u8, SCENE_TRANSITION) request, u16 duration) {
    if (request == SCENE_TRANSITION_OVERLAY_PLAY) {
        sceneTransition.requestDuration = duration;
        sceneTransition.state = SCENE_TRANSITION_OVERLAY_PLAY;
        insertSceneTask(startTransitionOverlayTask, 2);
        return;
    }
    if (request == SCENE_TRANSITION_FADE_IN || request == SCENE_TRANSITION_RANDOM_IN || request == SCENE_TRANSITION_LOADING_IN) {
        u8 current = sceneTransition.state;

        if (current >= SCENE_TRANSITION_RANDOM_OUT && current <= SCENE_TRANSITION_RANDOM_IN) {
            request = SCENE_TRANSITION_RANDOM_IN;
        } else if (current >= SCENE_TRANSITION_PORTRAIT_IN && current <= SCENE_TRANSITION_PORTRAIT_OUT) {
            request = SCENE_TRANSITION_PORTRAIT_IN;
        } else if (current >= SCENE_TRANSITION_LOADING_IN && current <= SCENE_TRANSITION_LOADING_OUT) {
            request = SCENE_TRANSITION_LOADING_IN;
        } else {
            request = SCENE_TRANSITION_FADE_IN;
        }
    }
    sceneTransition.request = request;
    sceneTransition.requestDuration = duration;
}

void transitionOverlayTask(void) {
    SceneTransitionTask* task = (SceneTransitionTask*)currentDrawingItem;

    if (sceneTransition.state == SCENE_TRANSITION_OVERLAY_PLAY && UI_RECORD(task, REC_OVERLAY_PLAY)->animResult == UI_ANIM_ENDED) {
        sceneTransition.done = TRUE;
        sceneTransition.state = SCENE_TRANSITION_NONE;
    } else {
        sceneTransition.done = FALSE;
        return;
    }
    sceneTransition.overlayActive = FALSE;
    removeGraphicsElementFromScene((DrawingSceneStruct*)task);
    removeCurrentDrawingItem();
}

void startTransitionOverlayTask(void) {
    SceneTransitionTask* task = (SceneTransitionTask*)currentDrawingItem;

    if (sceneTransition.overlayActive != 0) {
        removeCurrentDrawingItem();
    } else {
        addGraphicsElementToScene((DrawingSceneStruct*)task, transitionOverlayRecordDescs);
        if (sceneTransition.state == SCENE_TRANSITION_OVERLAY_PLAY) {
            UI_RECORD(task, REC_OVERLAY_PLAY)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(task, REC_OVERLAY_PLAY)->frame = 0;
        }
        UI_RECORD(task, REC_OVERLAY_PLAY)->flags |= UI_FLAG_VISIBLE;
        sceneTransition.overlayActive = TRUE;
        currentDrawingItem->func = transitionOverlayTask;
    }
}

void updateSceneTransition(void) {
    SceneTransitionTask* task = (SceneTransitionTask*)currentDrawingItem;
    u8 prev = sceneTransition.state;
    s32 i;

    sceneTransition.covered = FALSE;
    if (prev == SCENE_TRANSITION_NONE) {
        if (sceneTransition.request == SCENE_TRANSITION_FADE_OUT) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_FADE_HOLD;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_FADE_OUT;
                task->frame = 0;
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_RANDOM_OUT) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_RANDOM_HOLD;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_RANDOM_OUT;
                task->frame = 0;
                UI_RECORD(task, REC_TRANSITION_RANDOM)->elementIndex = randomTransitionElements[rand() % 2];
                UI_RECORD(task, REC_TRANSITION_RANDOM)->frame = 0;
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_OVERLAY_PLAY) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_OVERLAY_SKIPPED;
            } else {
                sceneTransition.state = SCENE_TRANSITION_OVERLAY_PLAY;
                sceneTransition.duration = sceneTransition.requestDuration;
                task->frame = 0;
                insertSceneTask(startTransitionOverlayTask, 2);
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_OVERLAY_SHOW) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_OVERLAY_SKIPPED;
            } else {
                sceneTransition.state = SCENE_TRANSITION_OVERLAY_SHOW;
                insertSceneTask(startTransitionOverlayTask, 2);
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_PORTRAIT_IN) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_PORTRAIT_HOLD;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_PORTRAIT_IN;
                task->frame = 0;
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_PORTRAIT_OUT) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_PORTRAIT_HOLD;
            } else {
                sceneTransition.state = SCENE_TRANSITION_PORTRAIT_OUT;
                UI_RECORD(task, REC_TRANSITION_PORTRAIT)->frame = 0;
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_LOADING_IN) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_LOADING_HOLD;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_LOADING_IN;
                task->frame = 0;
            }
        } else if (sceneTransition.request == SCENE_TRANSITION_LOADING_OUT) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_LOADING_HOLD;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_LOADING_OUT;
            }
            task->captionBlock = text_initializeNewChannel((MenuScene*)task, REC_TRANSITION_CAPTION, 0, TEXT_BANK_MENUS, TEXT_MENUS_LOADING_CAPTION_BASE, 0);
            UI_RECORD(task, REC_TRANSITION_CAPTION)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(task, REC_TRANSITION_CAPTION)->rgba &= ~0xFF;
            screenTextArray.blocks[task->captionBlock].justify = TEXT_JUSTIFY_CENTER;
            screenTextArray.blocks[task->captionBlock].verticalAlign = TEXT_ALIGN_MIDDLE;
        }
    }

    switch (sceneTransition.state) {
    case SCENE_TRANSITION_FADE_OUT:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.state = SCENE_TRANSITION_FADE_HOLD;
            sceneTransition.fade = 0xFF;
        } else {
            sceneTransition.fade = task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    case SCENE_TRANSITION_FADE_HOLD:
        sceneTransition.fade = 0xFF;
        if (sceneTransition.request == SCENE_TRANSITION_FADE_IN) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_NONE;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_FADE_IN;
                task->frame = 0;
            }
        }
        sceneTransition.covered = TRUE;
        break;
    case SCENE_TRANSITION_FADE_IN:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.done = TRUE;
            sceneTransition.state = SCENE_TRANSITION_NONE;
        } else {
            sceneTransition.fade = 0xFF - task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    case SCENE_TRANSITION_RANDOM_OUT:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.state = SCENE_TRANSITION_RANDOM_HOLD;
        } else {
            sceneTransition.fade = task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    case SCENE_TRANSITION_RANDOM_HOLD:
        sceneTransition.fade = 0xFF;
        if (sceneTransition.request == SCENE_TRANSITION_RANDOM_IN) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_NONE;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_RANDOM_IN;
                task->frame = 0;
            }
        }
        sceneTransition.covered = TRUE;
        break;
    case SCENE_TRANSITION_RANDOM_IN:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.done = TRUE;
            sceneTransition.state = SCENE_TRANSITION_NONE;
        } else {
            sceneTransition.fade = 0xFF - task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    case SCENE_TRANSITION_PORTRAIT_OUT:
        UI_RECORD(task, REC_TRANSITION_PORTRAIT)->playMode = UI_PLAY_FORWARD;
        sceneTransition.state = SCENE_TRANSITION_PORTRAIT_HOLD;
        break;
    case SCENE_TRANSITION_PORTRAIT_HOLD:
        sceneTransition.fade = 0xFF;
        if (sceneTransition.request == SCENE_TRANSITION_PORTRAIT_IN) {
            sceneTransition.state = SCENE_TRANSITION_PORTRAIT_IN;
            sceneTransition.duration = 6;
            task->frame = 0;
        }
        if (UI_FRAME_NUMBER(UI_RECORD(task, REC_TRANSITION_PORTRAIT)->frame) >= 10) {
            sceneTransition.covered = TRUE;
        }
        break;
    case SCENE_TRANSITION_PORTRAIT_IN:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.done = TRUE;
            sceneTransition.state = SCENE_TRANSITION_NONE;
        } else {
            sceneTransition.fade = 0xFF - task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    case SCENE_TRANSITION_LOADING_OUT:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.state = SCENE_TRANSITION_LOADING_HOLD;
        } else {
            sceneTransition.fade = task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    case SCENE_TRANSITION_LOADING_HOLD:
        sceneTransition.fade = 0xFF;
        if (sceneTransition.request == SCENE_TRANSITION_LOADING_IN) {
            if (sceneTransition.requestDuration == 0) {
                sceneTransition.state = SCENE_TRANSITION_NONE;
            } else {
                sceneTransition.duration = sceneTransition.requestDuration;
                sceneTransition.state = SCENE_TRANSITION_LOADING_IN;
                task->frame = 0;
            }
        }
        sceneTransition.covered = TRUE;
        break;
    case SCENE_TRANSITION_LOADING_IN:
        task->frame++;
        if (sceneTransition.duration <= task->frame) {
            sceneTransition.done = TRUE;
            sceneTransition.state = SCENE_TRANSITION_NONE;
            sceneTransition.textureStage = 0;
            text_freeBlock(task->captionBlock);
            detachSceneText((DrawingSceneStruct*)task);
        } else {
            sceneTransition.fade = 0xFF - task->frame * 0xFF / sceneTransition.duration;
        }
        break;
    }

    if (sceneTransition.state >= SCENE_TRANSITION_FADE_IN && sceneTransition.state <= SCENE_TRANSITION_FADE_OUT) {
        sceneTransition.done = FALSE;
        UI_RECORD(task, REC_TRANSITION_FADE)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(task, REC_TRANSITION_FADE)->rgba = (UI_RECORD(task, REC_TRANSITION_FADE)->rgba & ~0xFF) | sceneTransition.fade;
    } else {
        UI_RECORD(task, REC_TRANSITION_FADE)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (sceneTransition.state >= SCENE_TRANSITION_RANDOM_OUT && sceneTransition.state <= SCENE_TRANSITION_RANDOM_IN) {
        sceneTransition.done = FALSE;
        UI_RECORD(task, REC_TRANSITION_RANDOM)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(task, REC_TRANSITION_RANDOM)->rgba = (UI_RECORD(task, REC_TRANSITION_RANDOM)->rgba & ~0xFF) | sceneTransition.fade;
    } else {
        UI_RECORD(task, REC_TRANSITION_RANDOM)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (sceneTransition.state >= SCENE_TRANSITION_PORTRAIT_IN && sceneTransition.state <= SCENE_TRANSITION_PORTRAIT_OUT) {
        sceneTransition.done = FALSE;
        UI_RECORD(task, REC_TRANSITION_PORTRAIT)->flags |= UI_FLAG_VISIBLE;
        for (i = 2; i <= 13; i++) {
            setUIPartTextureFromElement((DrawingSceneStruct*)task, REC_TRANSITION_PORTRAIT, i, 0x13, portraitFrameByCaptain[*(u8*)&sceneTransition.transitionPortraitCharID]);
        }
    } else {
        UI_RECORD(task, REC_TRANSITION_PORTRAIT)->flags &= ~UI_FLAG_VISIBLE;
    }
    if (sceneTransition.state >= SCENE_TRANSITION_LOADING_IN && sceneTransition.state <= SCENE_TRANSITION_LOADING_OUT) {
        sceneTransition.done = FALSE;
        UI_RECORD(task, REC_TRANSITION_LOADING_BACKDROP)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD(task, REC_TRANSITION_LOADING_BACKDROP)->rgba = (UI_RECORD(task, REC_TRANSITION_LOADING_BACKDROP)->rgba & ~0xFF) | sceneTransition.fade;
        drawLoadingTipTexture(task);
    } else {
        UI_RECORD(task, REC_TRANSITION_LOADING_BACKDROP)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD(task, REC_TRANSITION_CAPTION)->flags &= ~UI_FLAG_VISIBLE;
    }

    if (sceneTransition.request == SCENE_TRANSITION_FADE_IN) {
        if (sceneTransition.state == SCENE_TRANSITION_FADE_OUT || prev == SCENE_TRANSITION_FADE_OUT) {
            return;
        }
    } else if (sceneTransition.request == SCENE_TRANSITION_FADE_OUT) {
        if (sceneTransition.state == SCENE_TRANSITION_FADE_IN || prev == SCENE_TRANSITION_FADE_IN) {
            return;
        }
    }
    sceneTransition.request = SCENE_TRANSITION_NONE;
}

void initSceneTransition(void) {
    SceneTransitionTask* task = (SceneTransitionTask*)currentDrawingItem;

    addGraphicsElementToScene((DrawingSceneStruct*)task, transitionRecordDescs);
    UI_RECORD(task, REC_TRANSITION_FADE)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(task, REC_TRANSITION_RANDOM)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(task, REC_TRANSITION_PORTRAIT)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(task, REC_TRANSITION_LOADING_BACKDROP)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(task, REC_TRANSITION_CAPTION)->flags &= ~UI_FLAG_VISIBLE;
    sceneTransition.fade = 0;
    sceneTransition.state = SCENE_TRANSITION_NONE;
    sceneTransition.request = SCENE_TRANSITION_NONE;
    sceneTransition.covered = FALSE;
    sceneTransition.done = FALSE;
    sceneTransition.overlayActive = FALSE;
    sceneTransition._17 = 0;
    sceneTransition.texture = NULL;
    sceneTransition.textureStage = 0;
    sceneTransition.textureAlpha = 0;
    sceneTransition.textureFileLast = TEXTURE_FILE_NONE;
    task->captionBlock = 0;
    task->_1E = 0;
    task->frame = 0;
    task->_1A = 0;
    currentDrawingItem->func = updateSceneTransition;
}

// Restores full master volume. The callback argument is unused.
s32 restoreMasterVolume(void (*callback)(void)) {
    sndMasterVolume(0x7F, 1, TRUE, TRUE);
    return 0;
}

// Mutes the master volume. The callback argument is unused.
s32 muteMasterVolume(void (*callback)(void)) {
    sndMasterVolume(0, 1, TRUE, TRUE);
    return 0;
}
