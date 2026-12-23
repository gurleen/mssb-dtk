#define REP_HEADER_DATA_FN getRepHeaderData_animationInit
#include "header_rep_data.h"
#include "game/animation/animation_init.h"
#include "game/animation/character_anims.h"
#include "game/animation/animation_dispatch.h"
#include "game/match_setup/versus_screens.h"
#include "game/math/game_math.h"
#include "Dolphin/stl.h"
#include "game/baserunning/runner_types.h"
#include "game/replay/replay_inputs.h"
#include "main/model/model.h"
#include "game/camera/cutscene_state.h"
#include "HugeAnimStruct.h"
#include "game/camera/camera_script.h"


#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])

// Bytes that mark a script in animSetupScripts. A script is a list of setup indexes, ended by END.
typedef enum _CUTSCENE_SCRIPT_TOKEN {
    CUTSCENE_SCRIPT_TOKEN_EXTRA_ROLL = 0xFD, // the byte after it gets RandomInt_Sim(2) added
    CUTSCENE_SCRIPT_TOKEN_END = 0xFE,
} CUTSCENE_SCRIPT_TOKEN;

// .text:0x000250FC size:0xE8
void initVsSituations(void) {
    s32 i;

    for (g_pCutsceneState->activeInd = (i = 0); i < VS_SITUATION_COUNT; i++) {
        vsSituations[i].usedThisGame = 0;
        vsSituations[i].usedThisInning = 0;
        vsSituations[i].captainsUsed = 0;
    }
    g_pCutsceneState->lastSituationRank = 0;
}

// .text:0x00024F24 size:0x1D8
void animSetup_startScript(int scriptIndex) {
    u8 *cursor = animSetupScripts[scriptIndex];
    s32 extraRoll = 0;
    s32 i;

    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        g_pCutsceneState->setupEntry[i] = -1;
    }
    g_pCutsceneState->activeInd = 1;
    g_pCutsceneState->frame = 0;
    g_pCutsceneState->skippedInd = 0;
    g_pCutsceneState->kind = scriptIndex;
    g_pCutsceneState->_25F = 1;
    g_pCutsceneState->_27D = 0;
    g_pCutsceneState->shakeCameraInd = 0;
#if VERSION >= VERSION_JP // the demos have no wait for the championship pose
    g_pCutsceneState->championshipPoseFrame = 0;
    g_pCutsceneState->skipAllowedInd = 1;
#endif

    g_pCutsceneState->endFrame = *cursor * 10;
    if (*++cursor == CUTSCENE_SCRIPT_TOKEN_EXTRA_ROLL) {
        extraRoll = 2;
        cursor++;
    }
    g_pCutsceneState->_25E = *cursor++;
    if (extraRoll != 0) {
        g_pCutsceneState->_25E += RandomInt_Sim(extraRoll);
    }
    for (;;) {
        u8 index = *cursor;
        if (index == CUTSCENE_SCRIPT_TOKEN_END) {
            break;
        }
        cursor++;
        g_pCutsceneState->setupEntry[animSetupScriptEntries[index].slot] = index;
    }
}

// .text:0x00024F20 size:0x4
void fn_3_24F20(void) {
}

// .text:0x00024EA0 size:0x80
void animSetup_clearSlots(void) {
    int i;

    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        g_pCutsceneState->setupEntry[i] = -1;
        memset(&g_pCutsceneState->walks[i], 0, sizeof(CutsceneWalk));
        g_pCutsceneState->visibleInd[i] = 0;
    }
}

// .text:0x00024DBC size:0xE4
void animSetup_resetState(int mode) {
    int i;

    for (i = 0; i < CUTSCENE_SLOT_COUNT; i++) {
        g_pCutsceneState->setupEntry[i] = -1;
        memset(&g_pCutsceneState->walks[i], 0, sizeof(CutsceneWalk));
        g_pCutsceneState->visibleInd[i] = 0;
    }
    resetAndRunAnimations(0);
    g_pCutsceneState->activeInd = 1;
    g_pCutsceneState->frame = 0;
#if VERSION >= VERSION_JP // the demos do not reset these
    g_pCutsceneState->skippedInd = 0;
#endif
    g_pCutsceneState->kind = mode;
    g_pCutsceneState->_25F = 1;
#if VERSION >= VERSION_JP // the demos do not reset these
    g_pCutsceneState->_27D = 0;
    g_pCutsceneState->shakeCameraInd = 0;
    g_pCutsceneState->championshipPoseFrame = 0;
    g_pCutsceneState->skipAllowedInd = 1;
#endif
}

// .text:0x00024ADC size:0x2E0
void animSetup_applyEntry(int setupIndex, int queueAnim) {
    AnimSetupEntry *entry;
    s32 slot;
    AnimObject *obj;
    InMemRunnerType *runner;
    f32 direction;
    s32 animFlag;

    entry = &animSetupEntries[setupIndex];
    slot = entry->slot;
    g_pCutsceneState->setupEntry[slot] = setupIndex;
    if (slot <= PLAYERS_PER_TEAM - 1) {
        obj = ANIM_OBJ(slot);
        if (entry->keepPosition == 0) {
            memcpy(&g_Fielders[slot], entry, 0xC);
            if (obj != NULL) {
                memcpy(&obj->pos, entry, 0xC);
            }
        }
        direction = entry->direction;
        g_pCutsceneState->walks[slot].angle = direction;
        g_Fielders[slot].desiredMovementDirection = direction;
        if (obj != NULL) {
            obj->rotation.y = entry->direction;
            obj->displayState = 1;
        }
#if VERSION >= VERSION_JP // the demos mirror the menu animations of left-handed fielders too
        if (entry->animId >= CHARACTER_ANIM_MENU_IDLE && entry->animId < CHARACTER_ANIM_COUNT) {
            animFlag = 0;
        } else {
            animFlag = g_Fielders[slot].throwingHandedness;
        }
#else
        animFlag = g_Fielders[slot].throwingHandedness;
#endif
        g_pCutsceneState->visibleInd[slot] = 1;
        g_pCutsceneState->setupAppliedInd[slot] = 1;
    } else if (slot <= HUGE_ANIM_OBJECT_COUNT - 1) {
        obj = ANIM_OBJ(slot);
        if (slot == ACTOR_SLOT_FIRST_RUNNER) {
            if (obj == NULL) {
                return;
            }
        } else if (slot == ACTOR_SLOT_FIRST_RUNNER + 1) {
            if (obj == NULL) {
                return;
            }
        } else if (slot == ACTOR_SLOT_FIRST_RUNNER + 2) {
            if (obj == NULL) {
                return;
            }
        }
        runner = &g_Runners[slot - ACTOR_SLOT_BATTER];
        if (entry->keepPosition == 0) {
            memcpy(runner, entry, 0xC);
            if (obj != NULL) {
                memcpy(&obj->pos, entry, 0xC);
            }
        }
        direction = entry->direction;
        g_pCutsceneState->walks[slot].angle = direction;
        runner->runningAngle = direction;
        if (obj != NULL) {
            obj->rotation.y = entry->direction;
            obj->displayState = 1;
        }
        g_pCutsceneState->visibleInd[slot] = 1;
        g_pCutsceneState->setupAppliedInd[slot] = 1;
        if (slot == ACTOR_SLOT_BATTER) {
            if (g_pCutsceneState->kind == CUTSCENE_KIND_STAR_CHANCE_VS || g_pCutsceneState->kind == CUTSCENE_KIND_1) {
                if (g_Batter.batterHand == BATTING_HAND_LEFT) {
                    animFlag = 0;
                } else {
                    animFlag = 1;
                }
            } else {
                animFlag = 0;
            }
        } else {
            animFlag = 0;
        }
    }

    if (queueAnim == 0) {
        AnimateCharacter(slot, entry->animId, entry->loop, entry->startMode, entry->keepRootMotion, entry->startFrame, animFlag, 0);
    } else {
        QueueCharacterAnimation(slot, entry->animId, entry->loop, entry->keepRootMotion, entry->startFrame, animFlag, 0);
    }
}

// .text:0x000249E8 size:0xF4
void animSetup_applyFielderEntry(int setupIndex) {
    AnimSetupEntry *entry;
    f32 direction;
    int i;
    int animFlag;
    u8 slot;

    entry = &((AnimSetupEntry*)animSetupFielderEntries)[setupIndex];
    slot = entry->slot;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (slot == g_Fielders[i].rosterLocSkippingCap) {
            g_pCutsceneState->setupEntry[i] = setupIndex;
            if (entry->keepPosition == 0) {
                memcpy(&g_Fielders[i], entry, 0xC);
            }
            direction = entry->direction;
            g_pCutsceneState->walks[i].angle = direction;
            g_Fielders[i].desiredMovementDirection = direction;
            animFlag = DEMO_VALUE(g_Fielders[i].throwingHandedness, 0); // the demos mirror left-handed fielders
            g_pCutsceneState->visibleInd[i] = 1;
            AnimateCharacter(i, entry->animId, entry->loop, entry->startMode, entry->keepRootMotion, entry->startFrame,
                             animFlag, 0);
        }
    }
}
