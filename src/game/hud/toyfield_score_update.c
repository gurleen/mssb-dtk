#include "game/hud/toyfield_score_update.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/hud/outs_indicator.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/match_hud_state.h"
#include "main/system/scene_task_list.h"
#include "game/minigame/toy_field_hud.h"
#define REP_HEADER_DATA_FN getRepHeaderData_toyfieldScoreUpdate
#include "header_rep_data.h"


// .text:0x0009143C size:0xE4 mapped:0x806D04D0
void hud_ScoreUpdate_ToyFieldOffScreenPlayers(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_MatchHudState[MATCH_HUD_LIVE_BALL_SHOWN] == 0) {
        g_MatchHudState[MATCH_HUD_LIVE_BALL_SHOWN] = 1;
        if (g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD) {
            insertSceneTask(outsIndicator_init, 2);
        }
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            insertSceneTask(toyFieldHud_offScreenCharactersInit, 2);
        }
    }
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE && g_MatchHudState[MATCH_HUD_RUN_SCORED] != 0) {
        if (g_MatchHudState[MATCH_HUD_SCORE_POPUP] == 0) {
            insertSceneTask(graphics_ShowScoreUpdateOnRBI_initial, 2);
        } else {
            g_MatchHudState[MATCH_HUD_SCORE_POPUP] = 2;
        }
    }
}
