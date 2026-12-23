#include "game/stadium/stadium_star.h"
#define REP_HEADER_DATA_FN getRepHeaderData_stadiumStar
#include "header_rep_data.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/animation/scene_effects.h"
#include "game/animation/scene_fx.h"
#include "game/sound/m_sound.h"
#include "main/system/scene_task_list.h"

#define SCENE_FX_STADIUM_STAR 4 // bit in g_SceneEffects.flags

#define STADIUM_STAR_FRAMES 80
#define STADIUM_STAR_MAX_STARS 5

// .text:0x000CB7E8 size:0xC0 mapped:0x8070A87C
void stadiumStar_award(f32 x, f32 y, f32 z) {
    g_SceneEffects.starMarker.pos.x = x;
    g_SceneEffects.starMarker.pos.y = y;
    g_SceneEffects.starMarker.pos.z = z;
    g_SceneEffects.starMarker.rot.z = 0.0f;
    g_SceneEffects.starMarker.rot.y = 0.0f;
    g_SceneEffects.starMarker.rot.x = 0.0f;
    g_SceneEffects.starMarker.framesLeft = STADIUM_STAR_FRAMES;
    g_SceneEffects.starMarker.active = TRUE;
    g_SceneEffects.flags |= SCENE_FX_STADIUM_STAR;
    insertSceneTask(stadiumStar_update, (u16)(currentDrawingItem->priority + 1));
    playSoundEffect(SFX_STAR_EARNED);
    if (g_GameLogic.TeamStars[g_GameLogic.teamBatting] < STADIUM_STAR_MAX_STARS) {
        g_GameLogic.TeamStars[g_GameLogic.teamBatting]++;
#if VERSION < VERSION_JP // the demos don't count the stadium star as obtained if the team's stars are full
        g_GameLogic.stadiumStarObtained = TRUE;
#endif
    }
#if VERSION >= VERSION_JP // the demos note this only if the team had room for a star
    g_GameLogic.stadiumStarObtained = TRUE;
#endif
}

// .text:0x000CB7D4 size:0x14 mapped:0x8070A868
// Not called.
void stadiumStar_stop(void) {
    g_SceneEffects.starMarker.framesLeft = 0;
}

// .text:0x000CB738 size:0x9C mapped:0x8070A7CC
void stadiumStar_update(void) {
    SceneFx* fx = &g_SceneEffects;

    if (g_d_GameSettings.matchUnloaded != 0 || fx->paused || fx->starMarker.framesLeft-- == 0) {
        fx->starMarker.active = FALSE;
        removeCurrentDrawingItem();
    } else {
        stadiumStar_installDrawHooks();
        fx->starMarker.pos.y += -0.03125f;
        fx->starMarker.rot.y += 0.15707964f;
    }
}
