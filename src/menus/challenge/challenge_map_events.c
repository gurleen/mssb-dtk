#include "menus/challenge/challenge_map_events.h"
#include "main/system/scene_task_list.h"
#include "main/frontend/mb_subfunc.h"
#include "game/challenge/challenge_state.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "menus/challenge/challenge_screen.h"
#include "menus/options/options_ui.h"
#include "menus/system/menu_camera.h"
#include "menus/challenge/challenge_map_objects.h"
#include "menus/challenge/challenge_map_object_states.h"
#include "menus/challenge/challenge_common.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/challenge/challenge_map_models.h"
#include "menus/challenge/challenge_tables.h"
#include "menus/challenge/challenge_work.h"
#include "menus/system/menu_work_buffer.h"
#include "main/sound/menu_sound.h"


#define MAP_NODES (challengeState->mapNodes)
#define MAP_EVENT_FADE_FRAMES US_JP_DEMO(120, 120, 60) // the demos fade the music twice as fast

typedef enum ChallengeAnimPhase {
    ANIM_PHASE_START = 0,
    ANIM_PHASE_SET_STATE = 1,
    ANIM_PHASE_WAIT = 2,
    ANIM_PHASE_FINISH = 3,
} ChallengeAnimPhase;

typedef enum ChallengeCoinCountPhase {
    COIN_COUNT_SETUP = 0,
    COIN_COUNT_STEP = 1,
    COIN_COUNT_SLOW = 2,
    // 3 is not used: nothing sets it, and its case does nothing.
    COIN_COUNT_HOLD = 4,
    COIN_COUNT_END = 5,
} ChallengeCoinCountPhase;

typedef enum ChallengeBarrierPhase {
    BARRIER_PHASE_SHOW = 0,
    BARRIER_PHASE_BREAK = 1,
    BARRIER_PHASE_PARTICLES = 2,
    BARRIER_PHASE_FINISH = 3,
} ChallengeBarrierPhase;

typedef enum ChallengeOpenAreaPhase {
    OPEN_AREA_PHASE_START = 0,
    OPEN_AREA_PHASE_SHOW = 1,
    OPEN_AREA_PHASE_WAIT = 2,
    OPEN_AREA_PHASE_BARRIER = 3,
    OPEN_AREA_PHASE_FINISH = 4,
} ChallengeOpenAreaPhase;

typedef enum ChallengeFinalCutscenePhase {
    FINAL_CUTSCENE_START = 0,
    FINAL_CUTSCENE_FADE_OUT = 1,
    FINAL_CUTSCENE_HOLD_TARGET = 2,
    FINAL_CUTSCENE_SHOW_RECORD = 3,
    FINAL_CUTSCENE_WAIT_RECORD = 4,
    FINAL_CUTSCENE_PAUSE = 5,
    FINAL_CUTSCENE_PAUSE_WAIT = 6,
    FINAL_CUTSCENE_BREAK_BARRIER = 7,
    FINAL_CUTSCENE_BARRIER_PARTICLES = 8,
    FINAL_CUTSCENE_OBJECT_ANIM = 9,
    FINAL_CUTSCENE_WAIT_OBJECT = 10,
    FINAL_CUTSCENE_FADE_IN = 11,
    FINAL_CUTSCENE_CAMERA_PLAYER = 12,
    FINAL_CUTSCENE_HOLD_PLAYER = 13,
    FINAL_CUTSCENE_FINISH = 14,
} ChallengeFinalCutscenePhase;

typedef enum ChallengeAsBowserCutscenePhase {
    ASBOWSER_CUTSCENE_START = 0,
    ASBOWSER_CUTSCENE_FADE_OUT = 1,
    ASBOWSER_CUTSCENE_HOLD_TARGET = 2,
    ASBOWSER_CUTSCENE_SHOW_RECORD = 3,
    ASBOWSER_CUTSCENE_WAIT_RECORD = 4,
    ASBOWSER_CUTSCENE_PAUSE = 5,
    ASBOWSER_CUTSCENE_PAUSE_WAIT = 6,
    ASBOWSER_CUTSCENE_FADE_IN = 7,
    ASBOWSER_CUTSCENE_CAMERA_PLAYER = 12,
    ASBOWSER_CUTSCENE_HOLD_PLAYER = 13,
    ASBOWSER_CUTSCENE_FINISH = 14,
} ChallengeAsBowserCutscenePhase;

static inline void openNodeOfAreas(s32 index, u8 first, u8 second) {
    if ((MAP_NODES[index].area == first && MAP_NODES[index].state == CHALLENGE_NODE_STATE_LOCKED) ||
        (MAP_NODES[index].area == second && MAP_NODES[index].state == CHALLENGE_NODE_STATE_LOCKED)) {
        MAP_NODES[index].state = CHALLENGE_NODE_STATE_OPEN;
    }
}

// Tells the parent task that this one is done, then removes it.
static inline void finishTask(ChallengeTask *task) {
    currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
    removeCurrentDrawingItem();
    task->phase = 0;
}

static inline void breakBarrier(void) {
    challengeState->barrierStands = FALSE; // the barrier is no longer there
    mapObject_setState(MAP_OBJECT_BARRIER, MAP_OBJECT_STATE_HIDE);
    mapObject_placeOnMap(MAP_OBJECT_BROKEN_BARRIER);
    mapObject_setState(MAP_OBJECT_BROKEN_BARRIER, MAP_OBJECT_STATE_BARRIER_BREAK);
    challenge_spawnParticleBurst(0, &challengeMapObjectPlacements[MAP_OBJECT_BROKEN_BARRIER].pos);
    challengeState->barrierBreakPending = 0;
    MAP_NODES[CHALLENGE_MAP_NODE_BEHIND_BARRIER].isBlocked = 0; // opens the way behind the barrier
    playChallengeSound(CHALLENGE_SOUND_BARRIER_BREAK);
}

// .text:0x000405B4 size:0x1D8 mapped:0x8067F648
void mapEvent_raiseCaptainMarker(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case TIMED_PHASE_START:
        if (challenge_isMapCaptainUnrecruited(challengeState->currentNode) == FALSE) {
            task->timer = 180;
            MAP_NODES[challengeState->currentNode].state = CHALLENGE_NODE_STATE_BEATEN;
            menuWork->beatenCaptain = MAP_NODES[challengeState->currentNode].captain;
            mapObject_placeOnMap(menuWork->beatenCaptain + MAP_OBJECT_MARKER_FIRST);
            mapObject_placeOnMap(menuWork->beatenCaptain + MAP_OBJECT_MARKER_EXTRA_FIRST);
            mapObject_setState(menuWork->beatenCaptain + MAP_OBJECT_MARKER_FIRST, MAP_OBJECT_STATE_MARKER_APPEAR);
            largeMenuTable->flags[MENU_REQUEST_REFRESH][25] = TRUE;
            task->phase = TIMED_PHASE_WAIT;
        } else {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_WAIT:
        if (task->timer == 150) {
            playChallengeSound(CHALLENGE_SOUND_CAPTAIN_MARKER_RAISE);
        }
        if (task->timer-- == 0) {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        finishTask(task);
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0004041C size:0x198 mapped:0x8067F4B0
void mapEvent_markCaptainNode(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case TIMED_PHASE_START:
        if (challenge_isMapCaptainUnrecruited(challengeState->currentNode) == FALSE) {
            task->timer = 180;
            MAP_NODES[challengeState->currentNode].state = CHALLENGE_NODE_STATE_BEATEN;
            menuWork->beatenCaptain = MAP_NODES[challengeState->currentNode].captain;
            largeMenuTable->flags[MENU_REQUEST_REFRESH][25] = TRUE;
            playChallengeSound(CHALLENGE_SOUND_CAPTAIN_BEATEN);
            task->phase = TIMED_PHASE_WAIT;
        } else {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_WAIT:
        if (task->timer-- == 0) {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        MAP_NODES[challengeState->currentNode].state = CHALLENGE_NODE_STATE_DONE;
        finishTask(task);
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003FDE0 size:0x63C mapped:0x8067EE74
void mapEvent_openNextArea(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;
    E(s16, CHALLENGE_CAPTAIN) id;
    s32 i;

    switch (task->phase) {
    case OPEN_AREA_PHASE_START:
        task->timer = 70;
        id = challengeAreaOrder[challengeState->captain][challengeState->stage + 1];
        menuWork->nextArea = CHALLENGE_CAPTAIN_NONE;
        if (challengeAreaOrder[challengeState->captain][challengeState->stage] != CHALLENGE_CAPTAIN_BOWSER) {
            for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
                if (id == MAP_NODES[i].area && MAP_NODES[i].state == CHALLENGE_NODE_STATE_LOCKED) {
                    MAP_NODES[i].state = CHALLENGE_NODE_STATE_OPEN;
                    menuWork->nextArea = id;
                }
            }
        }
        if (menuWork->nextArea != CHALLENGE_CAPTAIN_NONE) {
            challengeState->areaOpen[menuWork->nextArea] = TRUE;
            switch (challengeState->captain) {
            case CHALLENGE_CAPTAIN_MARIO:
                if (menuWork->nextArea == CHALLENGE_CAPTAIN_DK) {
                    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
                        openNodeOfAreas(i, 6, 8);
                    }
                }
                break;
            case CHALLENGE_CAPTAIN_PEACH:
                if (menuWork->nextArea == CHALLENGE_CAPTAIN_DK) {
                    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
                        openNodeOfAreas(i, 6, 8);
                    }
                }
                break;
            case CHALLENGE_CAPTAIN_WARIO:
                if (menuWork->nextArea == CHALLENGE_CAPTAIN_PEACH) {
                    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
                        openNodeOfAreas(i, 6, 7);
                    }
                }
                break;
            case CHALLENGE_CAPTAIN_DK:
                break;
            }
            largeMenuTable->flags[MENU_REQUEST_RELOAD][15] = TRUE;
            playChallengeSound(CHALLENGE_SOUND_AREA_OPEN);
            task->phase = OPEN_AREA_PHASE_SHOW;
        } else {
            task->phase = OPEN_AREA_PHASE_FINISH;
        }
        break;
    case OPEN_AREA_PHASE_SHOW:
        if (task->timer-- == 0) {
            mapObject_setState(menuWork->nextArea + MAP_OBJECT_AREA_FIRST, MAP_OBJECT_STATE_AREA_OPEN);
            if (menuWork->nextArea == CHALLENGE_CAPTAIN_WARIO) {
                mapObject_setState(MAP_OBJECT_AREA_LAST, MAP_OBJECT_STATE_AREA_OPEN);
            }
            task->timer = 60;
            task->phase = OPEN_AREA_PHASE_WAIT;
        }
        break;
    case OPEN_AREA_PHASE_WAIT:
        if (task->timer-- == 0) {
            if (menuWork->nextArea == CHALLENGE_CAPTAIN_BOWSER) {
                largeMenuTable->flags[MENU_REQUEST_RELOAD][17] = TRUE;
                task->timer = 16;
                task->phase = OPEN_AREA_PHASE_BARRIER;
            } else {
                task->phase = OPEN_AREA_PHASE_FINISH;
            }
        }
        break;
    case OPEN_AREA_PHASE_BARRIER:
        if (task->timer-- == 0) {
            challengeState->barrierBreakPending = 1;
            task->phase = OPEN_AREA_PHASE_FINISH;
        }
        break;
    case OPEN_AREA_PHASE_FINISH:
        finishTask(task);
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003FA14 size:0x3CC mapped:0x8067EAA8
void mapEvent_countCoinsUp(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case COIN_COUNT_SETUP:
        menuWork->coinCounterDone = 0;
        menuWork->coinCounterTarget = challengeState->coins;
        menuWork->coinCounterShown = menuWork->coinCounterStart = challengeState->previousCoins;
        menuWork->coinCounterStep = 0;
        menuWork->coinCounterMidpoint = menuWork->coinCounterTarget / 2;
        task->phase = COIN_COUNT_STEP;
        break;
    case COIN_COUNT_STEP:
        menuWork->coinCounterStep *= 2;
        if (menuWork->coinCounterStep == 0) {
            menuWork->coinCounterStep++;
        }
        menuWork->coinCounterShown += menuWork->coinCounterStep;
        menuWork->coinCounterStep++;
        largeMenuTable->flags[MENU_REQUEST_REFRESH][MAP_GROUP_HUD_COINS] = TRUE;
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_COIN_COUNT);
        if (menuWork->coinCounterShown >= menuWork->coinCounterMidpoint || menuWork->coinCounterShown >= menuWork->coinCounterTarget) {
            if (menuWork->coinCounterShown >= menuWork->coinCounterTarget) {
                menuWork->coinCounterShown -= menuWork->coinCounterStep;
                if (menuWork->coinCounterShown < 1) {
                    menuWork->coinCounterShown = 1;
                }
            }
            task->phase = COIN_COUNT_SLOW;
        }
        if (g_PadInput[menuWork->activePort].trg & INPUT_BUTTON_A) {
            menuWork->coinCounterShown = menuWork->coinCounterTarget;
            task->phase = COIN_COUNT_HOLD;
        }
        break;
    case COIN_COUNT_SLOW:
        if (menuWork->coinCounterShown >= menuWork->coinCounterTarget) {
            menuWork->coinCounterShown = menuWork->coinCounterTarget;
            task->phase = COIN_COUNT_HOLD;
        } else {
            menuWork->coinCounterShown += (menuWork->coinCounterTarget - menuWork->coinCounterShown) / 20;
            menuWork->coinCounterShown++;
            largeMenuTable->flags[MENU_REQUEST_REFRESH][MAP_GROUP_HUD_COINS] = TRUE;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_COIN_COUNT);
            if (g_PadInput[menuWork->activePort].trg & INPUT_BUTTON_A) {
                menuWork->coinCounterShown = menuWork->coinCounterTarget;
                task->phase = COIN_COUNT_HOLD;
            }
        }
        break;
    case 3:
        break;
    case COIN_COUNT_HOLD:
        task->timer = 10;
        task->phase = COIN_COUNT_END;
        break;
    case COIN_COUNT_END:
        if (task->timer-- == 0) {
            menuWork->coinCounterDone = 1;
            menuWork->coinCounterRunning = 0;
            finishTask(task);
        }
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003F66C size:0x3A8 mapped:0x8067E700
void mapEvent_countCoinsDown(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case COIN_COUNT_SETUP:
        menuWork->coinCounterDone = 0;
        menuWork->coinCounterTarget = challengeState->coins;
        menuWork->coinCounterShown = menuWork->coinCounterStart = challengeState->previousCoins;
        menuWork->coinCounterStep = 0;
        menuWork->coinCounterMidpoint = menuWork->coinCounterTarget + (menuWork->coinCounterShown - menuWork->coinCounterTarget) / 2;
        task->phase = COIN_COUNT_STEP;
        break;
    case COIN_COUNT_STEP:
        menuWork->coinCounterStep *= 2;
        if (menuWork->coinCounterStep == 0) {
            menuWork->coinCounterStep++;
        }
        menuWork->coinCounterShown -= menuWork->coinCounterStep;
        menuWork->coinCounterStep++;
        largeMenuTable->flags[MENU_REQUEST_DECREASE][MAP_GROUP_HUD_COINS] = TRUE;
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_COIN_COUNT);
        if (menuWork->coinCounterShown <= menuWork->coinCounterTarget) {
            menuWork->coinCounterShown = menuWork->coinCounterTarget;
            task->phase = COIN_COUNT_HOLD;
        } else if (menuWork->coinCounterShown <= menuWork->coinCounterMidpoint) {
            menuWork->coinCounterShown = menuWork->coinCounterMidpoint;
            task->phase = COIN_COUNT_SLOW;
        }
        if (g_PadInput[menuWork->activePort].trg & INPUT_BUTTON_A) {
            menuWork->coinCounterShown = menuWork->coinCounterTarget;
            task->phase = COIN_COUNT_HOLD;
        }
        break;
    case COIN_COUNT_SLOW:
        menuWork->coinCounterShown += (menuWork->coinCounterTarget - menuWork->coinCounterShown) / 20;
        menuWork->coinCounterShown--;
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_COIN_COUNT);
        largeMenuTable->flags[MENU_REQUEST_DECREASE][MAP_GROUP_HUD_COINS] = TRUE;
        if (menuWork->coinCounterShown <= menuWork->coinCounterTarget) {
            menuWork->coinCounterShown = menuWork->coinCounterTarget;
            task->phase = COIN_COUNT_HOLD;
        } else if (g_PadInput[menuWork->activePort].trg & INPUT_BUTTON_A) {
            menuWork->coinCounterShown = menuWork->coinCounterTarget;
            task->phase = COIN_COUNT_HOLD;
        }
        break;
    case 3:
        break;
    case COIN_COUNT_HOLD:
        task->timer = 10;
        task->phase = COIN_COUNT_END;
        break;
    case COIN_COUNT_END:
        if (task->timer-- == 0) {
            menuWork->coinCounterDone = 1;
            menuWork->coinCounterRunning = 0;
            finishTask(task);
        }
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003F55C size:0x110 mapped:0x8067E5F0
// 0x4418 is the Bowser Jr. counter, 0 to 5. No script uses this event or the next one.
void mapEvent_playBowserJrCounterUpSound(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case TIMED_PHASE_START:
        task->timer = 40;
        if (challengeState->bowserJrCounter < CHALLENGE_BOWSER_JR_COUNTER_MAX) {
            playChallengeSound(CHALLENGE_SOUND_BOWSER_JR_COUNTER_UP);
            task->phase = TIMED_PHASE_WAIT;
        } else {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_WAIT:
        if (task->timer-- == 0) {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003F44C size:0x110 mapped:0x8067E4E0
void mapEvent_playBowserJrCounterDownSound(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case TIMED_PHASE_START:
        task->timer = 40;
        if (challengeState->bowserJrCounter != 0) {
            playChallengeSound(CHALLENGE_SOUND_BOWSER_JR_COUNTER_DOWN);
            task->phase = TIMED_PHASE_WAIT;
        } else {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_WAIT:
        if (task->timer-- == 0) {
            task->phase = TIMED_PHASE_FINISH;
        }
        break;
    case TIMED_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003F29C size:0x1B0 mapped:0x8067E330
void mapEvent_breakBarrier(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case BARRIER_PHASE_SHOW:
        largeMenuTable->flags[MENU_REQUEST_REFRESH][17] = TRUE;
        task->timer = 10;
        task->phase = BARRIER_PHASE_BREAK;
        break;
    case BARRIER_PHASE_BREAK:
        if (task->timer-- == 0) {
            breakBarrier();
            task->timer = 80;
            task->phase = BARRIER_PHASE_PARTICLES;
        }
        break;
    case BARRIER_PHASE_PARTICLES:
        if (task->timer == 70) {
            challenge_spawnParticleBurst(0, &challengeMapObjectPlacements[MAP_OBJECT_BROKEN_BARRIER].pos);
        }
        if (task->timer-- == 0) {
            task->phase = BARRIER_PHASE_FINISH;
        }
        break;
    case BARRIER_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003F188 size:0x114 mapped:0x8067E21C
void mapEvent_playerWinAnim(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_WIN);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
#if VERSION >= VERSION_JP // the demos hold the pose for the time set above, not until the animation ends
        if (mapModels_isActorAnimAtStart(MAP_ACTOR_PLAYER)) {
#else
        if (task->timer-- == 0) {
#endif
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003F004 size:0x184 mapped:0x8067E098
void mapEvent_playerLoseAnim(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = US_JP(80, 60);
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_LOSE);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
#if VERSION >= VERSION_US
        if ((challengeState->captain == CHALLENGE_CAPTAIN_DK && challengeState->opponentCaptain == CHALLENGE_CAPTAIN_PEACH &&
             challengeState->currentNode == CHALLENGE_MAP_NODE_PEACH_CAPTAIN) ||
            (challengeState->captain == CHALLENGE_CAPTAIN_DK && challengeState->opponentCaptain == CHALLENGE_CAPTAIN_BOWSER &&
             challengeState->currentNode == CHALLENGE_MAP_NODE_BOWSER_CAPTAIN)) {
            if (task->timer-- == 0) {
                task->phase = ANIM_PHASE_FINISH;
            }
        } else
#endif
#if VERSION >= VERSION_JP // the demos wait for a set time instead
        if (mapModels_isActorAnimAtStart(MAP_ACTOR_PLAYER) != 0) {
#else
        if (task->timer-- == 0) {
#endif
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003EEF0 size:0x114 mapped:0x8067DF84
void mapEvent_playerTieAnim(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            // The demos use the losing pose for a tie.
            mapActor_setState(MAP_ACTOR_PLAYER, DEMO_VALUE(MAP_ACTOR_STATE_LOSE, MAP_ACTOR_STATE_TIE));
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
#if VERSION >= VERSION_JP // the demos wait for a set time instead
        if (mapModels_isActorAnimAtStart(MAP_ACTOR_PLAYER)) {
#else
        if (task->timer-- == 0) {
#endif
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003EDD8 size:0x118 mapped:0x8067DE6C
void mapEvent_playerWinAnimTimed(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_WIN);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
        if (task->timer-- == 0) {
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003ECC0 size:0x118 mapped:0x8067DD54
void mapEvent_playerLoseAnimTimed(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_LOSE);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
        if (task->timer-- == 0) {
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003EBA8 size:0x118 mapped:0x8067DC3C
void mapEvent_playerLoseAnimTimed2(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_LOSE);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
        if (task->timer-- == 0) {
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003EA44 size:0x164 mapped:0x8067DAD8
void mapEvent_playerBeatsHostAnim(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = DEMO_VALUE(60, 360);
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_WIN);
            // opponentCaptain is a map host actor (MAP_ACTOR_HOST_FIRST to MAP_ACTOR_HOST_LAST) on the minigame path.
            mapActor_setState(challengeState->opponentCaptain, MAP_ACTOR_STATE_LOSE);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
#if VERSION >= VERSION_JP // the demos wait for a set time instead
        if (mapModels_isActorAnimAtStart(MAP_ACTOR_PLAYER)) {
#else
        if (task->timer-- == 0) {
#endif
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        if (challengeState->captain == CHALLENGE_CAPTAIN_BOWSER) {
            MAP_NODES[challengeState->currentNode].state = CHALLENGE_NODE_STATE_DONE;
        }
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003E918 size:0x12C mapped:0x8067D9AC
void mapEvent_playerTiesHostAnim(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_TIE);
            // opponentCaptain is a map host actor (MAP_ACTOR_HOST_FIRST to MAP_ACTOR_HOST_LAST) on the minigame path.
            mapActor_setState(challengeState->opponentCaptain, MAP_ACTOR_STATE_TIE);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
#if VERSION >= VERSION_JP // the demos wait for a set time instead
        if (mapModels_isActorAnimAtStart(MAP_ACTOR_PLAYER)) {
#else
        if (task->timer-- == 0) {
#endif
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

// .text:0x0003E7EC size:0x12C mapped:0x8067D880
void mapEvent_hostBeatsPlayerAnim(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ANIM_PHASE_START:
        task->timer = 1;
        task->phase = ANIM_PHASE_SET_STATE;
        break;
    case ANIM_PHASE_SET_STATE:
        if (task->timer-- == 0) {
            task->timer = 60;
            mapActor_setState(MAP_ACTOR_PLAYER, MAP_ACTOR_STATE_LOSE);
            // opponentCaptain is a map host actor (MAP_ACTOR_HOST_FIRST to MAP_ACTOR_HOST_LAST) on the minigame path.
            mapActor_setState(challengeState->opponentCaptain, MAP_ACTOR_STATE_WIN);
            task->phase = ANIM_PHASE_WAIT;
        }
        break;
    case ANIM_PHASE_WAIT:
#if VERSION >= VERSION_JP // the demos wait for a set time instead
        if (mapModels_isActorAnimAtStart(MAP_ACTOR_PLAYER)) {
#else
        if (task->timer-- == 0) {
#endif
            task->phase = ANIM_PHASE_FINISH;
        }
        break;
    case ANIM_PHASE_FINISH:
        finishTask(task);
        break;
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

static inline void setMapSceneCamera(s32 slot) {
    menuCamera_setPreset(11);
    menuCamera_setFollowSlot(slot);
    menuCamera_setEyeFollowsSlot(TRUE);
    menuCamera_setSpringPreset(1);
}

void mapEvent_openFinalAreaCutscene(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case FINAL_CUTSCENE_START:
        challenge_hideMapHud();
        task->timer = 30;
        if (challengeState->stage >= 4 && challengeState->castleOpenShown == 0 && challengeState->captain != CHALLENGE_CAPTAIN_BOWSER) {
            challengeState->castleOpenShown = 1;
            task->phase = FINAL_CUTSCENE_FADE_OUT;
        } else {
            task->phase = FINAL_CUTSCENE_FINISH;
        }
        break;
    case FINAL_CUTSCENE_FADE_OUT:
        if ((u8)fadeOutStream(MAP_EVENT_FADE_FRAMES, 0) == FALSE) {
            challengeState->screenMode = CHALLENGE_SCREEN_MODE_NO_ACTORS;
            setMapSceneCamera(MAP_ACTOR_CAMERA_TARGET_LAST);
            task->timer = 60;
            task->phase = FINAL_CUTSCENE_HOLD_TARGET;
            mapObject_setAnimStop(MAP_OBJECT_24, MAP_OBJECT_ANIM_STOP_AT_START);
        }
        break;
    case FINAL_CUTSCENE_HOLD_TARGET:
        if (task->timer-- == 0) {
            task->phase = FINAL_CUTSCENE_SHOW_RECORD;
        }
        break;
    case FINAL_CUTSCENE_SHOW_RECORD:
        largeMenuTable->flags[MENU_REQUEST_SHOW][US_JP(47, 46)] = TRUE;
        task->timer = 200;
        task->phase = FINAL_CUTSCENE_WAIT_RECORD;
        break;
    case FINAL_CUTSCENE_WAIT_RECORD:
        if (task->timer-- == 0) {
            task->phase = FINAL_CUTSCENE_PAUSE;
        }
        break;
    case FINAL_CUTSCENE_PAUSE:
        task->timer = 8;
        task->phase = FINAL_CUTSCENE_PAUSE_WAIT;
        break;
    case FINAL_CUTSCENE_PAUSE_WAIT:
        if (task->timer-- == 0) {
            task->phase = FINAL_CUTSCENE_BREAK_BARRIER;
        }
        break;
    case FINAL_CUTSCENE_BREAK_BARRIER:
        breakBarrier();
        task->timer = 80;
        task->phase = FINAL_CUTSCENE_BARRIER_PARTICLES;
        break;
    case FINAL_CUTSCENE_BARRIER_PARTICLES:
        if (task->timer == 70) {
            challenge_spawnParticleBurst(0, &challengeMapObjectPlacements[MAP_OBJECT_BROKEN_BARRIER].pos);
        }
        if (task->timer-- == 0) {
            task->phase = FINAL_CUTSCENE_OBJECT_ANIM;
        }
        break;
    case FINAL_CUTSCENE_OBJECT_ANIM:
        mapObject_setState(MAP_OBJECT_24, MAP_OBJECT_STATE_ANIM_AND_FADE_OUT);
        task->timer = 200;
        task->phase = FINAL_CUTSCENE_WAIT_OBJECT;
        break;
    case FINAL_CUTSCENE_WAIT_OBJECT:
        if (task->timer-- == 0) {
            task->phase = FINAL_CUTSCENE_FADE_IN;
        }
        break;
    case FINAL_CUTSCENE_FADE_IN:
        if ((u8)fadeInStream(MAP_EVENT_FADE_FRAMES, 127) == FALSE) {
            task->phase = FINAL_CUTSCENE_CAMERA_PLAYER;
        }
        break;
    case FINAL_CUTSCENE_CAMERA_PLAYER:
        setMapSceneCamera(MAP_ACTOR_PLAYER);
        task->timer = 60;
        task->phase = FINAL_CUTSCENE_HOLD_PLAYER;
        break;
    case FINAL_CUTSCENE_HOLD_PLAYER:
        if (task->timer-- == 0) {
            challengeState->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
            task->phase = FINAL_CUTSCENE_FINISH;
        }
        break;
    case FINAL_CUTSCENE_FINISH:
        challenge_showMapHud();
        finishTask(task);
        break;
    }
    task->arg++;
    if (task->arg == 166) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_1);
    } else if (task->arg == 246) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_2);
    } else if (task->arg == 326) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_4);
    } else if (task->arg == 336) {
    } else if (task->arg == 516) {
    } else if (task->arg == 316) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_3);
    }
    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}

void mapEvent_finalAreaCutsceneAsBowser(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;

    switch (task->phase) {
    case ASBOWSER_CUTSCENE_START:
        challenge_hideMapHud();
        task->timer = 30;
        if (challengeState->stage >= 5 && challengeState->finalMatchOpenShown == 0 &&
            challengeState->captain == CHALLENGE_CAPTAIN_BOWSER) {
            challengeState->finalMatchOpenShown = 1;
            task->phase = ASBOWSER_CUTSCENE_FADE_OUT;
        } else {
            task->phase = ASBOWSER_CUTSCENE_FINISH;
        }
        break;
    case ASBOWSER_CUTSCENE_FADE_OUT:
        if ((u8)fadeOutStream(MAP_EVENT_FADE_FRAMES, 0) == FALSE) {
            challengeState->screenMode = CHALLENGE_SCREEN_MODE_NO_ACTORS;
            setMapSceneCamera(MAP_ACTOR_CAMERA_TARGET_LAST);
            task->timer = 60;
            task->phase = ASBOWSER_CUTSCENE_HOLD_TARGET;
        }
        break;
    case ASBOWSER_CUTSCENE_HOLD_TARGET:
        if (task->timer-- == 0) {
            task->phase = ASBOWSER_CUTSCENE_SHOW_RECORD;
        }
        break;
    case ASBOWSER_CUTSCENE_SHOW_RECORD:
        largeMenuTable->flags[MENU_REQUEST_SHOW][US_JP(47, 46)] = TRUE;
        task->timer = 200;
        task->phase = ASBOWSER_CUTSCENE_WAIT_RECORD;
        break;
    case ASBOWSER_CUTSCENE_WAIT_RECORD:
        if (task->timer-- == 0) {
            task->phase = ASBOWSER_CUTSCENE_PAUSE;
        }
        break;
    case ASBOWSER_CUTSCENE_PAUSE:
        task->timer = 188;
        task->phase = ASBOWSER_CUTSCENE_PAUSE_WAIT;
        break;
    case ASBOWSER_CUTSCENE_PAUSE_WAIT:
        if (task->timer-- == 0) {
            task->phase = ASBOWSER_CUTSCENE_FADE_IN;
        }
        break;
    case ASBOWSER_CUTSCENE_FADE_IN:
        if ((u8)fadeInStream(MAP_EVENT_FADE_FRAMES, 127) == FALSE) {
            task->phase = ASBOWSER_CUTSCENE_CAMERA_PLAYER;
        }
        break;
    /* 8 to 11: this function never sets these phases, and nothing here
     * leaves them. The task waits until skipEvent ends it. */
    case 8:
    case 9:
    case 10:
    case 11:
        break;
    case ASBOWSER_CUTSCENE_CAMERA_PLAYER:
        setMapSceneCamera(MAP_ACTOR_PLAYER);
        task->timer = 60;
        task->phase = ASBOWSER_CUTSCENE_HOLD_PLAYER;
        break;
    case ASBOWSER_CUTSCENE_HOLD_PLAYER:
        if (task->timer-- == 0) {
            challengeState->screenMode = CHALLENGE_SCREEN_MODE_NORMAL;
            task->phase = ASBOWSER_CUTSCENE_FINISH;
        }
        break;
    case ASBOWSER_CUTSCENE_FINISH:
        challenge_showMapHud();
        finishTask(task);
        break;
    }

    task->arg++;
    if (task->arg == 166) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_1);
    } else if (task->arg == 246) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_2);
    } else if (task->arg == 326) {
        /* Empty in the original game; these frames were left without a cue. */
    } else if (task->arg == 266) {
    } else if (task->arg == 366) {
    } else if (task->arg == 316) {
        menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_FINAL_AREA_3);
    }

    if (menuWork->skipEvent == TRUE) {
        finishTask(task);
    }
}
