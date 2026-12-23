#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/team_management/check_stars_move.h"
#include "game/math/vec_math.h"
#include "main/team_management/team_state.h"
#include "game/challenge/challenge_state.h"
#include "game/challenge/star_mission_data.h"
#include "main/text/text.h"
#include "main/ui/ui_records.h"
#include "main/system/sub.h"
#include "main/team_management/star_menu.h"

void checkStarsMenu_moveInStarList(MenuScene* scene) {
    u8 requirementRow;
    u16 textID;

    if (g_TeamManagement.challengeCheckStarsMenuLoadingInd == 0) {
        requirementRow = characterStaticIndexes[g_TeamManagement.playerIndexNoVariants].requirementRow;

        if (isStarMissionComplete(g_TeamManagement.playerIndexNoVariants, g_TeamManagement.checkStarsMenuStarIndex)) {
            UI_RECORD(scene, REC_STAR_DETAIL_COMPLETE)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(scene, REC_STAR_DETAIL_COMPLETE)->frame = 0;
            UI_RECORD(scene, REC_STAR_DETAIL_COMPLETE)->playMode = UI_PLAY_FORWARD;

            UI_RECORD_AT(scene, REC_STAR_CURSOR_DONE, g_TeamManagement.checkStarsMenuStarIndex)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, REC_STAR_CURSOR_DONE, g_TeamManagement.checkStarsMenuStarIndex)->frame = 0;
            UI_RECORD_AT(scene, REC_STAR_CURSOR_DONE, g_TeamManagement.checkStarsMenuStarIndex)->playMode = UI_PLAY_FORWARD;

            UI_RECORD_AT(scene, REC_STAR_CURSOR, g_TeamManagement.checkStarsMenuStarIndex)->frame = UI_FRAME(1);
        } else {
            UI_RECORD(scene, REC_STAR_DETAIL_COMPLETE)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, REC_STAR_CURSOR_DONE, g_TeamManagement.checkStarsMenuStarIndex)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, REC_STAR_CURSOR, g_TeamManagement.checkStarsMenuStarIndex)->frame = 0;
        }

        UI_RECORD_AT(scene, REC_STAR_CURSOR, g_TeamManagement.checkStarsMenuStarIndex)->flags |= UI_FLAG_VISIBLE;
        UI_RECORD_AT(scene, REC_STAR_CURSOR, g_TeamManagement.checkStarsMenuStarIndex)->playMode = UI_PLAY_FORWARD;

        if (isStarMissionComplete(g_TeamManagement.playerIndexNoVariants, g_TeamManagement.checkStarsMenuPrevStarIndex)) {
            UI_RECORD_AT(scene, REC_STAR_CURSOR_DONE, g_TeamManagement.checkStarsMenuPrevStarIndex)->flags &= ~UI_FLAG_VISIBLE;
            UI_RECORD_AT(scene, REC_STAR_ICON, g_TeamManagement.checkStarsMenuPrevStarIndex)->frame = 0;
        } else {
            UI_RECORD_AT(scene, REC_STAR_ICON, g_TeamManagement.checkStarsMenuPrevStarIndex)->frame = 0;
        }

        UI_RECORD_AT(scene, REC_STAR_CURSOR, g_TeamManagement.checkStarsMenuPrevStarIndex)->flags &= ~UI_FLAG_VISIBLE;
        UI_RECORD_AT(scene, REC_STAR_CURSOR, g_TeamManagement.checkStarsMenuPrevStarIndex)->playMode = UI_PLAY_FORWARD;

        if ((s8)g_Challenge.characters[g_TeamManagement.playerIndexNoVariants].inGameMissionTracker[g_TeamManagement.checkStarsMenuStarIndex].shownOnPauseMenu != 0) {
            textID = starMissionDisplayRules[requirementRow][g_TeamManagement.checkStarsMenuStarIndex].textID;
        } else if (isStarMissionComplete(g_TeamManagement.playerIndexNoVariants, g_TeamManagement.checkStarsMenuStarIndex)) {
            textID = starMissionDisplayRules[requirementRow][g_TeamManagement.checkStarsMenuStarIndex].textID;
        } else {
#if VERSION >= VERSION_JP // the demos want a higher difficulty than the mission's own
            if (starMissionDisplayRules[requirementRow][g_TeamManagement.checkStarsMenuStarIndex].minScoutRow <= g_Challenge.difficulty) {
#else
            if (starMissionDisplayRules[requirementRow][g_TeamManagement.checkStarsMenuStarIndex].minScoutRow < g_Challenge.difficulty) {
#endif
                textID = TEXT_MENUS_STAR_MISSION_HIDDEN;
            } else {
                textID = TEXT_MENUS_STAR_MISSION_NEEDS_DIFFICULTY;
            }
        }

        text_setPtrToWhereCharsAreStored(g_TeamManagement.textBlocks[2], TEXT_BANK_MENUS, textID);
        g_TeamManagement.challengeCheckStarsMenuLoadingInd = 1;
    }

    if (g_TeamManagement.challengeCheckStarsMenuLoadingInd != 0) {
        g_TeamManagement.challengeCheckStarsMenuLoadingInd = 0;
        g_TeamManagement.challengeCheckStarsMenuSceneLoadingNumber = CHECK_STARS_SCENE_NONE;
    }
}
