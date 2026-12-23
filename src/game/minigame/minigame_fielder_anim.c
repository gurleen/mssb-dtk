#define REP_HEADER_DATA_FN getRepHeaderData_minigameFielderAnim
#include "game/minigame/minigame_fielder_anim.h"
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/animation/defence_animation.h"
#include "game/batting/star_hit_sprites.h"
#include "game/ball/ball_visuals.h"
#include "game/math/game_math.h"
#include "game/minigame/minigame_models.h"
#include "game/stadium/stadium_framework.h"
#include "main/graphics/shadow_map.h"
#include "main/graphics/shadow_blob.h"
#include "Dolphin/gx.h"
#include "Dolphin/rand.h"
#include "game/match_setup/pause_menu.h"
#include "HugeAnimStruct.h"
#include "main/model/model.h"
#include "main/system/video_rate.h"
#include "game/minigame/minigame_effects.h"
#include "game/minigame/minigame_winner_spotlight.h"
#include "game/match_setup/match_transitions.h"
#include "game/minigame/toy_field_hud.h"
#include "game/minigame/minigame_hud.h"
#include "game/minigame/minigame_framework.h"
#include "game/stats/result_stats.h"
#include "game/minigame/toy_field.h"
#include "game/minigame/minigame_tables.h"
#include "game/minigame/star_dash.h"
#include "game/animation/anim_object.h"
#include "game/replay/replay_state.h"
#include "main/effects/hand_foot_effects.h"

// One 0x28-byte record of the model table at hugeAnimStruct+0x2D94.
typedef struct MinigameModelRec {
    void *_00;
    VecXYZ pos;
    f32 rotX;
    f32 rotY;
    u8 _18[0x26 - 0x18];
    E(u8, BOOL) visible;
    u8 _27;
} MinigameModelRec;

#define ANIM_OBJ(i) ((AnimObject*)hugeAnimStruct.objects[i])
#define ANIM_MODELS ((MinigameModelRec*)hugeAnimStruct.actorEntries)


// .data:0x18D98, size 0x38.
f32 toyFieldCoinModelConsts[14] = {
    1.0f, 1.2f, 18.8f, 0.15f, 19.5f, 0.7f, 0.0f, 0.15f, 38.8f, 0.0f, -18.8f, 0.15f, 19.5f, -0.7f,
};

// .data:0x18DD0, size 0x4.
f32 toyFieldCoinSpinStep = 0.2f;

// .data:0x18DD4, size 0x30 -- {x, y, z} per fielder.
f32 charSelectFielderPositions[4][3] = {
    { -225.0f, -30.0f, 0.0f },
    { -75.0f, -30.0f, 0.0f },
    { 75.0f, -30.0f, 0.0f },
    { 225.0f, -30.0f, 0.0f },
};

// .data:0x18E04, size 0xC0 -- [participant count - 1][participant][x, y, z] offsets.
f32 resultsFielderOffsets[4][4][3] = {
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { -1.2f, 0.0f, 0.0f }, { 1.2f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { -2.4f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 2.4f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { -3.6f, 0.0f, 0.0f }, { -1.2f, 0.0f, 0.0f }, { 1.2f, 0.0f, 0.0f }, { 3.6f, 0.0f, 0.0f } },
};

// .data:0x18EC4, size 0xC.
f32 resultsFielderRowOffsets[3] = { -1.5f, 0.0f, 1.5f };

// .data:0x217D8, size 0x20 -- per-fielder {x, z} table.

// .text:0x000E19E8 size:0x278
void graphicsFunction_minigames(void) {
    int i;

    hugeAnimStruct.shadowMapOn = TRUE;
    if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE && g_GameLogic.gameStatusStep == MINIGAME_START_STEP_INTRO_BEGIN) {
        mm_LoadModels();
    }

    if (g_GameLogic.gameStatus == GAME_STATUS_0x1B) {
        return;
    }

    if (hugeAnimStruct.drawMode == HUGE_ANIM_DRAW_OFF) {

        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (ANIM_OBJ(i) != NULL) {
                ANIM_OBJ(i)->displayState = 0;
            }
        }
        hideBallModels17To20();
        AnimBlr();
    } else if ((u8)(g_GameLogic.gameStatus - GAME_STATUS_MINIGAME_SELECT) <= 2 || g_GameLogic.gameStatus == GAME_STATUS_0x1F) {
        if (g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT) {
            charSelectPlaceFielders();
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME || g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU ||
               g_GameLogic.gameStatus == GAME_STATUS_0x24 || g_GameLogic.gameStatus == GAME_STATUS_0x26 ||
               g_GameLogic.gameStatus == GAME_STATUS_0x27) {
#if VERSION >= VERSION_JP // the demos use the plain shadows for the results of every mode
        hugeAnimStruct.shadowMapOn = g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD;
#else
        hugeAnimStruct.shadowMapOn = FALSE;
#endif
        minigameUpdateResultsScene();
        mm_ResetModels();
    } else if (g_GameLogic.gameStatus == GAME_STATUS_LOAD_GAME) {
        return;
    } else if (g_GameLogic.gameStatus != GAME_STATUS_GAME_START_MOVIE) {
        ballAnimations();
        displayBallTrail();
        updateMinigameFielderAnimations();
        animateShadows_nonBall();
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            toyFieldUpdateCoinModels();
        } else {
            mm_UpdateModels();
        }
        updateAtBatEffects();
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        toyfield_drawHud();
    } else {
        minigameHudSpawnScenes();
    }
}

// .text:0x000E1964 size:0x84
void toyFieldInitCoinModels(void) {
    toyFieldSetCoinScaleAndSpin();
}

// .text:0x000E1478 size:0x4EC mapped:0x8072050C
void updateMinigameFielderAnimations(void) {
    E(u8, GAME_STATUS) status = g_GameLogic.gameStatus;
    int i;
    AnimSlot *animSlot;
    int j;

    if (status != GAME_STATUS_DEFAULT && status != GAME_STATUS_AT_BAT && status != GAME_STATUS_LIVE_BALL &&
        status != GAME_STATUS_TRANSITION && status != GAME_STATUS_INNING_TRANSITION &&
        status != GAME_STATUS_PAUSED && status != GAME_STATUS_HOW_TO_PLAY_SCREEN &&
        status != GAME_STATUS_TRANSITION_MINIGAME_TO_BATTING &&
        !(g_Minigame.GameMode_MiniGame == MINI_GAME_ID_WALLBALL && status == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY)) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (ANIM_OBJ(i) != NULL) {
                ANIM_OBJ(i)->displayState = 0;
            }
        }
        hideBallModels17To20();
        AnimBlr();
        return;
    }

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (ANIM_OBJ(i) != NULL) {
            ANIM_OBJ(i)->displayState = 0;
        }
    }

    for (j = 0; j < MINIGAME_PLAYER_COUNT; j++) {
        s8 ctrlByte = g_Minigame.playerSlots.characterIndex[j];
        int runnerIdx;
        AnimObject *obj;
        InMemFielder *fielder;
        AnimObject *runnerObj;
        InMemRunnerType *runner;
        int fielderIdx;
        s8 fielderSlot;
        E(u8, GAME_STATUS) curStatus;

        if (ctrlByte < 0) {
            continue;
        }

        if ((curStatus = g_GameLogic.gameStatus) == GAME_STATUS_INNING_TRANSITION) {
            AnimObject *idleObj = ANIM_OBJ(ctrlByte);

            if (idleObj != NULL) {
                idleObj->displayState = 0;
            }
            continue;
        }

        if (g_Minigame.playerSlots.batterInd[j] == 0) {
            /* "assigned fielder" path */
            fielderIdx = g_Minigame.minigameFielderIndex[j];
            if ((s8)fielderIdx < 0) {
                return;
            }
            fielderSlot = (s8)fielderIdx;

            obj = ANIM_OBJ(ctrlByte);
            if (obj == NULL) {
                continue;
            }

#if VERSION >= VERSION_JP // the demos show the fielder's actor at every moment, in the minigames too
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                switch (curStatus) {
                case GAME_STATUS_DEFAULT:
                case GAME_STATUS_AT_BAT:
                case GAME_STATUS_LIVE_BALL:
                case GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY:
                    obj = (struct AnimObject*)selectToyFieldActor((CharacterModel*)obj, TRUE);
                    break;
                case GAME_STATUS_PAUSED:
                case GAME_STATUS_0xC:
                case GAME_STATUS_HOW_TO_PLAY_SCREEN:
                    break;
                default:
                    obj = (struct AnimObject*)selectToyFieldActor((CharacterModel*)obj, FALSE);
                    break;
                }
            }
#else
            obj = (struct AnimObject*)selectToyFieldActor((CharacterModel*)obj, TRUE);
#endif

            obj->displayState = 1;
            obj->firstRunner = 0;
            animSlot = &g_FielderAnimSlots[fielderSlot];
            fielder = &g_Fielders[fielderSlot];
            if (animSlot->rootMotionActive == 0) {
                obj->pos.x = fielder->pos.x;
                obj->pos.y = -fielder->pos.y - fielder->actionYOffset;
                obj->pos.z = fielder->pos.z;
            }
            {
                f32 orientation = computeAdjustedFielderOrientation(fielderSlot);
                obj->rotation.y = orientation;
                obj->rotation.x = 0.0f;
                obj->rotation.z = 0.0f;
                animSlot->orientation = orientation;
            }
            obj->terrain = fielder->terrainUnderfoot;

            if (g_Fielders[j]._0263 != 0) {
                obj->displayState = 2;
            }
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
                if (fielder->onFire == 0 && g_Minigame.starDashStunType[j] == SD_STUN_RECOVERING &&
                    (g_d_GameSettings.FrameCountWhileNotAtMainMenu & 1) != 0) {
                    obj->displayState = 2;
                }
            }
        } else {
            /* "runner" path */

            if ((s8)g_Minigame.rosterID == j) {
                runnerIdx = 0;
            } else {
                runnerIdx = j;
                if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
                    g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
                    continue;
                }
            }

            runnerObj = ANIM_OBJ(ctrlByte);
            if (runnerObj == NULL) {
                continue;
            }
            runnerObj = (struct AnimObject*)selectToyFieldActor((CharacterModel*)runnerObj, FALSE);

            if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY) {
                u8 field33 = g_d_GameSettings.minigameID;
                if (field33 == 0) {
                    continue;
                }
                if ((u8)(field33 - 1) <= 1) {
                    continue;
                }
            }

            if ((s8)g_Minigame.rosterID == j) {
                runnerObj->firstRunner = 1;
            }

            runnerObj->displayState = 1;
            runner = &g_Runners[runnerIdx];
            runnerObj->pos.x = runner->position.x;
            runnerObj->pos.y = runner->position.y;
            runnerObj->pos.z = runner->position.z;
            runnerObj->rotation.x = 0.0f;
            runnerObj->rotation.y = runner->runningAngle;
            runnerObj->rotation.z = 0.0f;

            if (g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_CHAINCHOMP_SPRINT) {
                runnerObj->pos.x += ccs_resultsRunnerOffsets[j][0];
                runnerObj->pos.z += ccs_resultsRunnerOffsets[j][1];
                if (g_Minigame.ccs.runnerChompHitState[j] == 3 && (g_d_GameSettings.FrameCountWhileNotAtMainMenu & 1) != 0) {
                    runnerObj->displayState = 2;
                }
            }

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && runnerIdx == 0 &&
                g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH) {
                s8 charId = runnerObj->charId;
                if (charId == CHAR_ID_DRYBONES_GRAY || (u8)(charId - CHAR_ID_DRYBONES_GREEN) <= 1 || charId == CHAR_ID_DRYBONES_BLUE) {
                    runnerObj->displayState = 2;
                    if (takeDryBonesHitByPitch(TRUE)) {
                        dryBonesHitByPitch_start(runnerObj->charId);
                    }
                }
            }

            runnerObj->terrain = runner->runnerTerrainUnderfoot;
        }
    }
}

// .text:0x000E1370 size:0x108 mapped:0x80720404
void minigame_applySelectedHandedness(int mode) {
    AnimObject *obj;
    int i;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (mode == MINIGAME_APPLY_HANDEDNESS_MODE) {
            obj = ANIM_OBJ(i);

            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
                obj = ANIM_OBJ(9);
                if (i >= 1) {
                    return;
                }
            }
            if (obj != NULL) {
                obj->fieldingArm = g_Minigame.selectSlots[i].loadedHandedness / 2;
                obj->battingStance = g_Minigame.selectSlots[i].loadedHandedness % 2;
            }
        }
    }
}

// .text:0x000E12F8 size:0x78 mapped:0x8072038C
void hideMinigameFielders(void) {
    int i;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        if (ANIM_OBJ(i) != NULL) {
            ANIM_OBJ(i)->displayState = 0;
        }
    }
    hideBallModels17To20();
    AnimBlr();
}

// .text:0x000E11E0 size:0x118 mapped:0x80720274
void charSelectPlaceFielders(void) {
    int i;

    hugeAnimStruct._2D68 = -1;

    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        AnimObject *obj = ANIM_OBJ(i);
        s8 loadedChar;
        s8 charReady;
        s8 slotState;

        if (obj == NULL) {
            continue;
        }
        obj->displayState = 0;

        if (g_Minigame.charLoadPending[i] != 0) {
            continue;
        }
        loadedChar = g_Minigame.selectSlots[i].loadedCharID;
        if (loadedChar < 0) {
            continue;
        }
        charReady = g_Minigame.selectSlots[i].charReadyInd;
        if (charReady == 0) {
            continue;
        }
        slotState = g_Minigame.selectSlotState[i];
        if (slotState < 0) {
            continue;
        }

        if (!g_d_GameSettings.exhibitionMatchInd) {
            if (slotState >= 1) {
                continue;
            }
        } else if (g_Minigame.targetParticipantCount == 1 && g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD &&
                   g_Minigame.grandPrixInd == 0) {
            if (slotState >= 1) {
                continue;
            }
        }

        obj->displayState = 1;
        obj->pos.x = charSelectFielderPositions[i][0];
        obj->pos.y = -charSelectFielderPositions[i][1];
        obj->pos.z = charSelectFielderPositions[i][2];
        obj->rotation.x = 0.0f;
        obj->rotation.y = 0.0f;
        obj->rotation.z = 0.0f;
    }
}

// .text:0x000E07DC size:0xA04
void minigameUpdateResultsScene(void) {
    AnimObject* obj;
    Vec v;
    s32 values[4];
#if VERSION >= VERSION_JP // the demos show the winners without waiting
    BOOL showWinners = FALSE;
#endif
    BOOL canShow = TRUE;
    BOOL tWon = g_Minigame.challenge_minigame_haven_tWonYetIndicator;
    int i;
    int count;
    s32* out;
#if VERSION >= VERSION_JP // the same two variables, the other way round in the demos
    int best;
    int j;
#else
    int j;
    int best;
#endif
    int idx;
    int k;
    int participants;

#if VERSION >= VERSION_JP // the demos look for the status in the secondary mode, so they never hide the characters, and don't wait for the save
    if (g_d_GameSettings.minigamesEnabled != 0) {
        if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.gameStatusStep == MINIGAME_END_STEP_START) {
            showWinners = TRUE;
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {
        if (g_GameLogic.gameStatusStep < MINIGAME_END_STEP_AFTER_SAVE || (g_GameLogic.gameStatusStep == MINIGAME_END_STEP_AFTER_SAVE && g_GameLogic.framesInGameStatus_copy == 0)) {
            showWinners = TRUE;
        }
    }

    if (g_GameLogic.gameStatus == GAME_STATUS_TRANSITION_MINIGAME_POSTGAME || showWinners) {
#else
    if (g_GameLogic.secondaryGameMode == GAME_STATUS_TRANSITION_MINIGAME_POSTGAME) {
#endif
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            if (ANIM_OBJ(i) != NULL) {
                ANIM_OBJ(i)->displayState = 0;
            }
        }
        return;
    }

    if (g_GameLogic.gameStatus == GAME_STATUS_0x27) {
        tWon = TRUE;
        if (g_Minigame.grandPrixFinalHumanCount == 1) {
            tWon = FALSE;
            if (g_Minigame.grandPrixTotals[0] == g_Minigame.grandPrixTotals[1] && g_Minigame.grandPrixTotals[0] == g_Minigame.grandPrixTotals[2] &&
                g_Minigame.grandPrixTotals[0] == g_Minigame.grandPrixTotals[3]) {
                tWon = TRUE;
            }
        } else {
            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.playerSlots.rank[i] != 1) {
                    tWon = FALSE;
                    break;
                }
            }
        }
    }

#if VERSION >= VERSION_JP // the demos show the winners on the first frame in every mode
    showWinners = FALSE;
    if (g_d_GameSettings.minigamesEnabled != 0) {
        if ((g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.framesInGameStatus == 1) ||
            (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_GameLogic.framesInGameStatus == 1)) {
            showWinners = TRUE;
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.gameStatusStep == MINIGAME_END_STEP_AFTER_SAVE &&
               g_GameLogic.framesInGameStatus_copy == 1) {
        showWinners = TRUE;
    }

    if (showWinners) {
#else
    if ((g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.framesInGameStatus == 1) ||
        (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_GameLogic.framesInGameStatus == 1)) {
#endif
        count = 0;
        if (g_GameLogic.gameStatus == GAME_STATUS_0x27 || g_Minigame.grandPrixFinalInd != 0) {
            best = -1;

            for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                if (g_Minigame.grandPrixTotals[i] > best) {
                    best = g_Minigame.grandPrixTotals[i];
                }
            }
            if (g_Minigame.grandPrixFinalHumanCount == 1) {
                s8 me = g_Minigame.soloPlayerSlot;

                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (g_Minigame.grandPrixRanks[i][0] == me && g_Minigame.grandPrixRanks[i][1] == 0) {
                        values[0] = me;
                        count = 1;
                        break;
                    }
                }
            } else {
                out = values;

                for (j = 0; j < 4; j++) {
                    if (g_Minigame.grandPrixTotals[j] == best) {
                        *out++ = j;
                        count++;
                    }
                }
            }
        } else if (g_d_GameSettings.minigamesEnabled == 0) {
            values[0] = 9;
            count = 1;
            // MVP_KIND_LOST or later: this includes a tie (MVP_KIND_TIE).
            if (StatsScreenScores.mvpKind >= MVP_KIND_LOST) {
                canShow = FALSE;
            }
        } else if (g_Minigame.miniGameNumberOfParticipants > 1) {
            out = values;

            for (i = 0; i < g_Minigame.miniGameNumberOfParticipants; i++) {
                if (g_Minigame.playerSlots.rank[i] == 1) {
                    *out++ = g_Minigame.playerSlots.characterIndex[i];
                    count++;
                }
            }
#if VERSION >= VERSION_JP // the demos keep the last game's MVP
            StatsScreenScores.mvpKind = MVP_KIND_NONE;
#endif
        } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE) {
            if (g_Minigame.newRecordRank == 1 || g_Minigame.newRecordInd != 0) {
                count = 1;
                values[0] = g_Minigame.playerSlots.characterIndex[0];
            }
        } else {
            values[0] = g_Minigame.playerSlots.characterIndex[0];
            if (g_Minigame.winLossResult == MINIGAME_RESULT_WIN) {
#if VERSION >= VERSION_JP // the demos keep the last game's MVP
                StatsScreenScores.mvpKind = MVP_KIND_NONE;
#endif
                count = 1;
            }
        }

#if VERSION >= VERSION_JP // the demos light the winner in Toy Field too, and set no winners after a lost game
        if (tWon == FALSE || count == 1) {
            minigameWinnerStars_setWinners(values, count);
            if (canShow && g_d_GameSettings.minigamesEnabled != 0) {
#else
        if ((tWon == FALSE || count == 1) && canShow) {
            minigameWinnerStars_setWinners(values, count);
            {
#endif
                if (count == 1) {
                    values[1] = values[0];
                    count = 2;
                } else if (count == 2) {
                    values[2] = values[0];
                    values[3] = values[1];
                    count = 4;
                }
                minigameWinnerSpotlight_start(count, values);
            }
        }
    }

    if (tWon == FALSE) {
        // MVP_KIND_WON or earlier: this includes MVP_KIND_NONE, so there is no MVP.
        if ((g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME && g_GameLogic.framesInGameStatus == minigameResultsFrames[VIDEO_RATE][0] &&
             StatsScreenScores.mvpKind <= MVP_KIND_WON) ||

            (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_GameLogic.framesInGameStatus == minigameResultsFrames[VIDEO_RATE][0])) {
            BOOL ok = TRUE;

            if (g_GameLogic.gameStatus == GAME_STATUS_0x27 && g_Minigame.grandPrixFinalHumanCount == 1) {
                s8 me = g_Minigame.soloPlayerSlot;

                ok = FALSE;
                for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
                    if (g_Minigame.grandPrixRanks[i][0] == me && g_Minigame.grandPrixRanks[i][1] == 0) {
                        ok = TRUE;
                        break;
                    }
                }
            }
            if (ok) {
#if VERSION >= VERSION_JP // the demos show the spotlight in Toy Field too
                if (g_d_GameSettings.minigamesEnabled != 0)
#endif
                {
                    minigameWinnerSpotlight_show();
                }
                minigameWinnerStars_spawn();
            }
        }
    }

    if (g_d_GameSettings.minigamesEnabled == 0) {
        obj = (AnimObject*)hugeAnimStruct.pool[9];
        for (idx = 0; idx < 6; idx++) {
            if (g_d_GameSettings.StadiumID == mapping_minigame_Stadium[idx]) {
                break;
            }
        }
        obj->displayState = 1;
        rotate2DByAngle(resultsFielderMinigameOffsets[idx][3], resultsFielderMinigameOffsets[idx][0], resultsFielderMinigameOffsets[idx][2], &v.x, &v.z);
        v.y = resultsFielderMinigameOffsets[idx][1];
        obj->pos.x = v.x + resultsFielderOffsets[0][0][0];
        obj->pos.y = v.y + resultsFielderOffsets[0][0][1];
        obj->pos.z = v.z + resultsFielderOffsets[0][0][2];
        obj->pos.y = -obj->pos.y;
        obj->rotation.y = resultsFielderMinigameOffsets[idx][3];
        return;
    }

    k = 0;
    participants = g_Minigame.miniGameNumberOfParticipants;
    for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
        obj = ANIM_OBJ(i);

        if (obj == NULL) {
            continue;
        }
        obj->displayState = 0;
        if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_POST_MENU) {
            if (pauseControl.state == MINIGAME_PAUSE_STATE_EXIT) {
                continue;
            }
            if (g_GameLogic.framesOfExitingToMenu != 0) {
                continue;
            }
        }
        if (g_Minigame.playerSlots.characterIndex[k] != i) {
            continue;
        }
        if (g_Minigame.grandPrixFinalHumanCount == 1) {
            if (g_Minigame.playerSlots.characterIndex[i] != g_Minigame.soloPlayerSlot) {
                continue;
            }
            participants = 1;
        }
        obj->displayState = 1;
        rotate2DByAngle(resultsFielderMinigameOffsets[g_Minigame.GameMode_MiniGame][3], resultsFielderMinigameOffsets[g_Minigame.GameMode_MiniGame][0],
                                                resultsFielderMinigameOffsets[g_Minigame.GameMode_MiniGame][2], &v.x, &v.z);
        v.y = resultsFielderMinigameOffsets[g_Minigame.GameMode_MiniGame][1];
        obj->pos.x = v.x + resultsFielderOffsets[participants - 1][k][0];
        obj->pos.y = v.y + resultsFielderOffsets[participants - 1][k][1];
        obj->pos.z = v.z + resultsFielderOffsets[participants - 1][k][2];
        obj->pos.y = -obj->pos.y;
        obj->rotation.y = resultsFielderMinigameOffsets[g_Minigame.GameMode_MiniGame][3];
        if (g_GameLogic.gameStatus == GAME_STATUS_0x27 || g_Minigame.grandPrixFinalInd != 0) {
            if (g_Minigame.grandPrixFinalHumanCount <= 1) {
            } else if (g_Minigame.playerSlots.rank[i] == 1) {
                obj->pos.z += resultsFielderRowOffsets[0];
            } else {
                obj->pos.z += resultsFielderRowOffsets[2];
            }
        } else if (tWon != FALSE) {
            if (g_Minigame.playerSlots.charID[i] == CHAR_ID_PETEY) {
                obj->pos.z += resultsFielderRowOffsets[1];
            } else {
                obj->pos.z += resultsFielderRowOffsets[0];
            }
        } else if (g_Minigame.playerSlots.rankCopy[i] == 1) {
            obj->pos.z += resultsFielderRowOffsets[0];
        } else {
            obj->pos.z += resultsFielderRowOffsets[2];
        }
        k++;
    }
}

// .text:0x000E0758 size:0x84
void toyFieldSetCoinScaleAndSpin(void) {
    MinigameModelRec *rec;
    int i;

    for (i = 0; i < 30; i++) {
        rec = &ANIM_MODELS[i];

        applyUniformScaleToObject(toyFieldCoinModelConsts[0], i);
        rec->rotY = shortAngleToRad_Capped((s16)(rand() % SANG_MAX_ANGLE));
    }
}

// .text:0x000E0668 size:0xF0
void toyFieldUpdateCoinModels(void) {
    MinigameModelRec *rec;
    int i;

    for (i = 0; i < 30; i++) {
        rec = &ANIM_MODELS[i];

        if (g_Minigame.coinState[i] == 0) {
            rec->visible = FALSE;
        } else if (g_Minigame.coinFrameCounter[0] > toyField_coinLifetimeFrames[VIDEO_RATE][g_Minigame.toyField_coinLifetimeRow * 2 + 1] &&
                   (g_Minigame.coinFrameCounter[0] & 1) != 0) {
            rec->visible = FALSE;
        } else {
            rec->visible = TRUE;
            rec->pos.x = g_Minigame.coinPos[i].x;
            rec->pos.y = -g_Minigame.coinPos[i].y;
            rec->pos.z = g_Minigame.coinPos[i].z;
            rec->rotY = radianAngleReduction(rec->rotY + toyFieldCoinSpinStep);
        }
    }
}
