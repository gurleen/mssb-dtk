#include "game/match_setup/match_transitions.h"
#include "game/challenge/star_mission_data.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/hud/match_hud_state.h"
#include "HugeAnimStruct.h"
#include "game/animation/anim_object.h"
#include "main/model/actor_object.h"
#include "game/practice/guided_practice.h"
#include "main/model/model.h"
#include "main/graphics/shadow_map.h"


// .text:0x0006BD6C size:0x138
BOOL loadFieldingTeamGraphics(void) {
#if VERSION >= VERSION_JP // the demos don't change the Magikoopas' arms for the end of the game
    int slot;
    int team;
#endif

    if (g_MatchHudState[MATCH_HUD_FIELDERS_LOAD_STEP] == 0) {
        releaseFielderObjects();
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        hugeAnimStruct.lineupLoadStep = 0;
        hugeAnimStruct.endOfGameLineup = 0;

        g_MatchHudState[MATCH_HUD_FIELDERS_LOAD_STEP] = 1;
        if (g_GameLogic.gameStatus == GAME_STATUS_END_OF_GAME) {
            hugeAnimStruct.endOfGameLineup = 1;
#if VERSION >= VERSION_JP // the demos don't change the Magikoopas' arms for the end of the game
            for (team = 0; team < TEAMS_PER_GAME; team++) {
                for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                    StatTable* stats = &inMemRoster[team][slot].stats;
                    // The four Magikoopa colors share requirement row 25.
                    if (characterStaticIndexes[stats->CharID].requirementRow == 25) {
                        stats->FieldingArm = 0;
                        stats->BattingStance = 1;
                    }
                }
            }
#endif
        }
    }
    return loadLineupCharacters(g_GameLogic.teamFielding) ? TRUE : FALSE;
}

// .text:0x0006BA64 size:0x308
BOOL loadRunnerActors(void) {
    E(u8, GAME_TYPE) mode;
    int next;
    int cur;

    if (g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] == 0) {
        hugeAnimStruct.runnerLoadIndex = 0;
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 1;
    }

    do {
        int runner = NUM_BASES - 1 - hugeAnimStruct.runnerLoadIndex;
        if (g_Runners[runner].rosterID >= 0) {
            if (loadRunnerActor(g_GameLogic.teamBatting, g_Runners[runner].rosterID, runner + ACTOR_SLOT_BATTER) == 0) {
                return FALSE;
            }
        }
        hugeAnimStruct.runnerLoadIndex++;
    } while ((u8)hugeAnimStruct.runnerLoadIndex < NUM_BASES);

    mode = g_d_GameSettings.GameModeSelected;

    if (mode == GAME_TYPE_EXHIBITION_GAME || mode == GAME_TYPE_DEMO || mode == GAME_TYPE_CHALLENGE || (mode == GAME_TYPE_PRACTICE && g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_FIELDING)) {
        MATCH_HUD_S16(MATCH_HUD_LOAD_BATTER_CHAR) = g_Runners[0].charID;
    } else if (mode == GAME_TYPE_PRACTICE && g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        MATCH_HUD_S16(MATCH_HUD_LOAD_BATTER_CHAR) = practiceLineupCharIDs[g_Practice.rosterID];
    }

    if (mode == GAME_TYPE_EXHIBITION_GAME || mode == GAME_TYPE_DEMO || mode == GAME_TYPE_CHALLENGE || (mode == GAME_TYPE_PRACTICE && g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_FIELDING)) {
        cur = g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome];
        next = cur + 1;
        if (next > PLAYERS_PER_TEAM) {
            next = 1;
        }
        MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR) = inMemRoster[g_GameLogic.teamBatting][g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][next][0]].stats.CharID;
    } else if (mode == GAME_TYPE_PRACTICE && g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING) {
        cur = g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome];
        MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR) = inMemRoster[g_GameLogic.teamBatting][g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][cur][0]].stats.CharID;
    }

    if (mode == GAME_TYPE_EXHIBITION_GAME || mode == GAME_TYPE_CHALLENGE || mode == GAME_TYPE_DEMO) {
        cur = g_GameLogic.currentBatterPerTeam[g_GameLogic.battingTeamIsHome];
        next = cur + 1;
        if (next > PLAYERS_PER_TEAM) {
            next = 1;
        }
        MATCH_HUD_S16(MATCH_HUD_LOAD_NEXT_BATTER_CHAR_2) = inMemRoster[g_GameLogic.teamBatting][g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.battingTeamIsHome][next][0]].stats.CharID;
    }
    return TRUE;
}

// .text:0x0006B870 size:0x1F4
void releaseRunnerActors(void) {
    int i;

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING) {
        for (i = 0; i < NUM_BASES; i++) {
#if VERSION >= VERSION_JP // the demos don't keep the batter in Practice
            if (!(g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
                  g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING && i == 0)) {
                releaseAnimObject(ACTOR_SLOT_BATTER + i);
            }
#else
            releaseAnimObject(ACTOR_SLOT_BATTER + i);
#endif
        }
    } else if (g_GameLogic.gameStatus == GAME_STATUS_0xA) {
#if VERSION >= VERSION_JP // the demos keep all runners in this state
        for (i = 1; i < NUM_BASES; i++) {
            if (g_RunningLogic.runnerTransferIndex[i] == -1) {
                releaseAnimObject(ACTOR_SLOT_BATTER + i);
            }
        }
#else
        return;
#endif
    } else {
        for (i = 1; i < NUM_BASES; i++) {
            if (g_RunningLogic.runnerTransferIndex[i] == -1) {
                releaseAnimObject(ACTOR_SLOT_BATTER + i);
            }
        }
#if VERSION >= VERSION_JP // the demos have no exception for free batting and running in Practice
        if (!(g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
              g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING)) {
            releaseAnimObject(ACTOR_SLOT_BATTER);
        }
#else
        releaseAnimObject(ACTOR_SLOT_BATTER);
#endif
    }

    for (i = ACTOR_SLOT_BATTER; i < HUGE_ANIM_OBJECT_COUNT; i++) {
#if VERSION >= VERSION_JP // the demos have no exception for free batting and running in Practice
        if (!(g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
              g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_FREE_BAT_AND_RUNNING && i == ACTOR_SLOT_BATTER)) {
            hugeAnimStruct.objects[i] = NULL;
        }
#else
        hugeAnimStruct.objects[i] = NULL;
#endif
    }
}

// .text:0x0006B674 size:0x1FC
void animateShadows_nonBall(void) {
    AnimObject* obj;
    int i;
    BOOL shadowOn;
    ActorObjectEntry* entry;
    Actor* actor;

    if (g_d_GameSettings.minigamesEnabled == 0 || g_Minigame.GameMode_MiniGame == MINI_GAME_ID_NONE) {
        if (g_GameLogic.sceneID == SCENE_ID_AT_BAT) {
            setShadowDrawFlags(2);
        } else {
            setShadowDrawFlags(1);
        }
    } else {
        switch (g_Minigame.GameMode_MiniGame) {
        case MINI_GAME_ID_BOBOMB_DERBY:
        case MINI_GAME_ID_BARREL_BATTER:
            setShadowDrawFlags(2);
            break;
        case MINI_GAME_ID_WALLBALL:
        case MINI_GAME_ID_CHAINCHOMP_SPRINT:
        case MINI_GAME_ID_PIRANHA_PANIC:
        case MINI_GAME_ID_STAR_DASH:
            setShadowDrawFlags(1);
            break;
        }
    }

    for (i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++) {
        obj = hugeAnimStruct.objects[i];
        if (obj == NULL) {
            continue;
        }
        entry = getAnimObjectActor((CharacterModel*)obj);
        if (entry->actor == NULL) {
            continue;
        }

        shadowOn = TRUE;
        if (g_d_GameSettings.minigamesEnabled != 0) {
            if (g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_SELECT || g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_LOAD ||
                g_GameLogic.gameStatus == GAME_STATUS_TOY_STADIUM_CHARACTER_SELECT || g_GameLogic.gameStatus == GAME_STATUS_0x1F) {
                if (g_GameLogic.gameStatus == GAME_STATUS_0x1F) {
                    shadowOn = FALSE;
                }
            }
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && g_GameLogic.sceneID == SCENE_ID_AT_BAT &&
                (s8)g_Minigame.minigameFielderIndex[i] >= 1) {
                shadowOn = FALSE;
            }
        } else {
            if (g_GameLogic.secondaryGameMode != SECONDARY_GAME_MODE_PRACTICE_BASERUNNING && g_Stats.replayInd == 0 && i != 0 && i != ACTOR_SLOT_BATTER &&
                g_GameLogic.sceneID == SCENE_ID_AT_BAT) {
                shadowOn = FALSE;
            }
        }
        if (obj->displayState == 2) {
            shadowOn = FALSE;
        }

        actor = getAnimObjectActor((CharacterModel*)obj)->actor;
        if (shadowOn) {
            actor->drawFlags |= ACT_DRAW_CASTS_SHADOW;
        } else {
            actor->drawFlags &= (u8)~ACT_DRAW_CASTS_SHADOW;
        }
    }
}

// .text:0x0006B5D8 size:0x9C
BOOL loadMVPCharacter(void) {
    switch (g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP]) {
    case 0:
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        sound_crowd_EffectsStruct.characterBankLoadStep = 0;
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP]++;
        break;
    case 1:
#if VERSION >= VERSION_JP // the demos always use the lineup's first entry
        if (loadSingleCharacter(StatsScreenScores.mvpCharID, 9, 0, 0) != 0) {
#else
        if (loadSingleCharacter(StatsScreenScores.mvpCharID, 9, 0) != 0) {
#endif
            return TRUE;
        }
        break;
    }
    return FALSE;
}

#if VERSION >= VERSION_JP // the demos don't load the captain for the championship screen
// .text:0x0006B4C8 size:0x110
BOOL championshipScreen_loadCaptain(void) {
    int i;

    if (g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] == 0) {
        releaseRunnerObjects();
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        g_MatchHudState[MATCH_HUD_ACTOR_LOAD_STEP] = 1;
    }

    if (loadSingleCharacter(Static_Stats_Tables.captainSelectedID[g_d_GameSettings.humanTeamNumber], 12, 1,
                    Static_Stats_Tables.capLocationInOrder[g_d_GameSettings.humanTeamNumber]) != 0) {
        for (i = 0; i < 9; i++) {
            AnimObject* obj = hugeAnimStruct.objects[i];
            if (obj->charId == Static_Stats_Tables.captainSelectedID[g_d_GameSettings.humanTeamNumber]) {
                hugeAnimStruct.objects[i] = hugeAnimStruct.pool[12];
                hugeAnimStruct.objects[12] = NULL;
                break;
            }
        }
        return TRUE;
    }
    return FALSE;
}
#endif
