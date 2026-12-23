#include "game/animation/defence_animation.h"
#include "game/hud/match_hud_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_defenceAnimation
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "main/team_management/character_tables.h"

#include "game/math/game_math.h"
#include "HugeAnimStruct.h"
#include "game/animation/animation_init.h"
#include "game/camera/cutscene_state.h"
#include "game/animation/anim_object.h"
#include "game/match_setup/character_constants.h"
#include "game/replay/replay_state.h"


#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])
extern const f32 lbl_3_rodata_1030;
extern const f32 lbl_3_rodata_1034;


// .text:0x0006B144 size:0x384 mapped:0x806AA1D8
void animateDefence(void) {
    E(u8, GAME_STATUS) status = g_GameLogic.gameStatus;
    int i;
    AnimObject* model;
    InMemFielder* fielder;
    AnimSlot* anim;
    f32 orientation;

    if (status != GAME_STATUS_DEFAULT &&
        status != GAME_STATUS_AT_BAT &&
        status != GAME_STATUS_LIVE_BALL &&
        status != GAME_STATUS_TRANSITION &&
        status != GAME_STATUS_INNING_TRANSITION &&
        status != GAME_STATUS_STAR_CHANCE_VS &&
        status != GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING &&
        (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD || status != GAME_STATUS_PAUSED)) {
        int j;

        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            model = ANIM_OBJ(j);
            if (model != 0) {
                model->displayState = 0;
            }
        }
        return;
    }

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        model = ANIM_OBJ(i);
        fielder = &g_Fielders[i];
        anim = &g_FielderAnimSlots[i];
        if (model == 0) {
            continue;
        }
        model->displayState = 0;
        model->terrain = fielder->terrainUnderfoot;
        if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
            continue;
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            E(u8, SECONDARY_GAME_MODE) mode = g_GameLogic.secondaryGameMode;
            if (mode == SECONDARY_GAME_MODE_PRACTICE_BASERUNNING || g_Practice.practiceLevel == PRACTICE_LEVEL_FREE_BATTING) {
                continue;
            }
            if ((mode == SECONDARY_GAME_MODE_PRACTICE_PITCHING ||
                 mode == SECONDARY_GAME_MODE_PRACTICE_BATTING) && i > FIELDING_POSITION_PITCHER) {
                continue;
            }
        }
        model->displayState = 1;
        if (anim->rootMotionActive == FALSE) {
            model->pos.x = fielder->pos.x;
            model->pos.y = -fielder->pos.y - fielder->actionYOffset;
            model->pos.z = fielder->pos.z;
        }
        orientation = computeAdjustedFielderOrientation(i);
        if (fielder->keepAnimOrientationInd != FALSE) {
            orientation = anim->orientation;
        }
        model->rotation.y = orientation;
        model->rotation.x = lbl_3_rodata_1034;
        model->rotation.z = lbl_3_rodata_1034;
        anim->orientation = orientation;
        if (fielder->_0263 != FALSE) {
            model->displayState = 2;
        }
        if (g_Stats.replayInd != FALSE) {
            model->displayState = g_pCutsceneState->visibleInd[i];
        } else if (i == FIELDING_POSITION_CATCHER) {
            if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT ||
                g_GameLogic.gameStatus == GAME_STATUS_DEFAULT ||
                g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY ||
                g_GameLogic.gameStatus == GAME_STATUS_STAR_CHANCE_VS ||
                g_GameLogic.sceneID == SCENE_ID_AT_BAT) {
                model->displayState = 2;
            }
            if (g_GameLogic.sceneID == SCENE_ID_REPLAY_AT_BAT) {
                model->displayState = 1;
            }
        } else if (fielderHiddenAtBat[i] != 0) {
            if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT ||
                g_GameLogic.gameStatus == GAME_STATUS_DEFAULT ||
                g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY ||
                g_GameLogic.gameStatus == GAME_STATUS_STAR_CHANCE_VS ||
                g_GameLogic.sceneID == SCENE_ID_AT_BAT) {
                model->displayState = 2;
            }
            if (g_GameLogic.sceneID == SCENE_ID_REPLAY_AT_BAT) {
                model->displayState = 1;
            }
        }
        if (fielder->clamberStatus == CLAMBER_STATUS_CLIMBING ||
            (u8)(fielder->clamberStatus - CLAMBER_STATUS_ON_WALL) <= 3 || fielder->clamberStatus == CLAMBER_STATUS_JUMP_OFF_FALLING) {
            model->displayState = 3;
        }
    }
}

// .text:0x0006AF9C size:0x1A8 mapped:0x806AA030
f32 computeAdjustedFielderOrientation(int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    AnimSlot* anim = &g_FielderAnimSlots[fielderIndex];
    f32 angle = radianAngleReduction(-fielder->desiredMovementDirection - lbl_3_rodata_1030);
    s16 targetAngle;
    s16 currentAngle;
    int difference;

    if (fielder->wallActionFacingAngleInd != FALSE) {
        return angle;
    }

    targetAngle = (s16)radToShortAngle(angle);
    currentAngle = (s16)radToShortAngle(anim->orientation);
    difference = angleDifferenceNormalized(currentAngle, targetAngle);
    if (difference > SANG_ANG_180) {
        difference -= SANG_MAX_ANGLE;
    } else if (difference <= -SANG_ANG_180) {
        difference += SANG_MAX_ANGLE;
    }

    if (difference > 0x600) {
        if (fielder->throwingHandedness == FALSE) {
            currentAngle -= 0x280;
        } else {
            currentAngle += 0x280;
        }
    } else if (difference < -0x600) {
        if (fielder->throwingHandedness == FALSE) {
            currentAngle -= 0x280;
        } else {
            currentAngle += 0x280;
        }
    } else if (difference > 0x200) {
        currentAngle -= 0x180;
    } else if (difference < -0x200) {
        currentAngle += 0x180;
    } else if (difference > 0x180) {
        currentAngle -= 0x100;
    } else if (difference < -0x180) {
        currentAngle += 0x100;
    } else if (difference > 0xC0) {
        currentAngle -= 0x80;
    } else if (difference < -0xC0) {
        currentAngle += 0x80;
    } else if (difference > 0x60) {
        currentAngle -= 0x40;
    } else if (difference < -0x60) {
        currentAngle += 0x40;
    } else {
        return angle;
    }
    return shortAngleToRad((s16)currentAngle);
}

// .text:0x0006AEE0 size:0xBC
void hideAllFielderModels(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        AnimObject* model = ANIM_OBJ(i);
        if (model != 0) {
            model->displayState = 0;
        }
    }
}

// .text:0x0006AEC0 size:0x20
void fn_3_6AEC0(void) {
    g_MatchHudState[MATCH_HUD_BYTE(0xC8)] = FALSE;
    g_MatchHudState[MATCH_HUD_BYTE(0xC9)] = FALSE;
    g_MatchHudState[MATCH_HUD_BYTE(0xCA)] = FALSE;
    g_MatchHudState[MATCH_HUD_BYTE(0xD4)] = FALSE;
}

const f32 lbl_3_rodata_1030 = 1.5707964f;
const f32 lbl_3_rodata_1034 = 0.0f;
