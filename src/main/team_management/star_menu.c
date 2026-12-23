#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/team_management/star_menu.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/team_management/check_stars_menu.h"
#include "main/system/scene_task_list.h"
#include "main/text/text.h"
#include "game/math/vec_math.h"
#include "main/team_management/roster_data.h"


void starMenu(void) {
    MenuScene* scene = (MenuScene*)currentDrawingItem;
    int i;

    addGraphicsElementToScene((DrawingSceneStruct*)scene, starMissionMenuUIRecords);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        UI_RECORD_AT(scene, 12, i)->frame = UI_FRAME(i);
        overrideUIPartTexture(scene, i + 21, 1, DEMO_VALUE(0x82, 0x83), inMemRoster[0][i].stats.CharID);
    }
    currentDrawingItem->func = challengeCheckStarsMenuLoading;
}
