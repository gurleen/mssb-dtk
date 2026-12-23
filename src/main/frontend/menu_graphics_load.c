#include "mssbTypes.h"
#include "main/team_management/scout_flag_menu.h"

// 0x8006CEBC-0x8006D024: menu-graphics load/unload pair. Kept out of
// challenge_progress.c on evidence (docs/splits.md: scoutFlagHelp_open is installed by
// SetMenuNumber and reads scoutFlagHelpUIRecords from the menu .data block, so it is menu
// glue, not Challenge logic), and the next unit is the Dolphin SDK, so the pair
// gets its own unit until its real neighbours are known.

#include "main/team_management/team_state.h"
#include "main/text/text.h"
#include "main/system/scene_task_list.h"
#include "main/ui/ui_records.h"
#include "main/ui/spani_default.h"
#include "main/file/assets.h"
#include "game/match_setup/match_loading.h"
#include "main/graphics/graphic.h"
#include "main/system/video_rate.h"
#include "main/file/character_files.h"


void scoutFlagHelp_update(void) {
    DrawingSceneStruct* scene = currentDrawingItem;
    s32 i;

    if (g_TeamManagement.scoutFlagHelpCloseRequested) {
        g_TeamManagement.scoutFlagHelpCloseRequested = FALSE;
        for (i = 0; i < 4; i++) {
            text_freeBlock(g_TeamManagement.scoutFlagHelpTextBlocks[i]);
        }
        detachSceneText(scene);
        removeGraphicsElementFromScene(scene);
        removeCurrentDrawingItem();
    }
    if (!g_TeamManagement.scoutFlagHelpInitialized) {
        g_TeamManagement.scoutFlagHelpInitialized = TRUE;
        g_TeamManagement.unkCF6A = TRUE;
    }
}

void scoutFlagHelp_open(void) {
    MenuScene* scene = (MenuScene*)currentDrawingItem;
    s32 i;

    g_TeamManagement.scoutFlagHelpCloseRequested = FALSE;
    addGraphicsElementToScene((DrawingSceneStruct*)scene, scoutFlagHelpUIRecords);
    for (i = 0; i < 4; i++) {
        g_TeamManagement.scoutFlagHelpTextBlocks[i] = text_initializeNewChannel((UnkText988Arg*)scene, i + 2, 0, TEXT_BANK_MENUS, i + TEXT_MENUS_SCOUT_FLAG_HELP, 0);
        screenTextArray.blocks[g_TeamManagement.scoutFlagHelpTextBlocks[i]].justify = 1;
    }
    currentDrawingItem->func = scoutFlagHelp_update;
}

#if VERSION >= VERSION_EU
// The rest of this file is the 50 and 60 Hz modes.

typedef struct VideoRateAnimFiles {
    /* 0x00 */ MatchFileDescriptor wario[2];  // pitching, cutscene
    /* 0x20 */ MatchFileDescriptor yoshi;     // fielding
    /* 0x30 */ MatchFileDescriptor koopa[3];  // batting, running, fielding
    /* 0x60 */ MatchFileDescriptor paratroopa[2]; // pitching, batting
    /* 0x80 */ MatchFileDescriptor noki;      // batting
    /* 0x90 */ MatchFileDescriptor petey;     // running
} VideoRateAnimFiles;

#define ANIM_STEP_60HZ 0.5f // an animation frame lasts two video frames at 60 Hz


s32 videoIs50Hz;
u8 videoRateChosen;
s32 framesPerSecond = 50;

// For each frame of a 5-frame step at 50 Hz, the frames of the 6-frame step at 60 Hz that it stands for.
s32 matchingAnimationFrames[5][6] = {
    { 1, 0, 0, 0, 0, 0 },
    { 0, 1, 0, 0, 0, 0 },
    { 0, 0, 1, 1, 0, 0 },
    { 0, 0, 0, 0, 1, 0 },
    { 0, 0, 0, 0, 0, 1 },
};

// The character animations that have a version for each rate.
VideoRateAnimFiles animFiles50Hz = {
    { { ASSET_CHAR_WARIO_ANIM_PITCHING_50HZ }, { ASSET_CHAR_WARIO_ANIM_CUTSCENE_50HZ } },
    { ASSET_CHAR_YOSHI_ANIM_FIELDING_50HZ },
    {
        { ASSET_CHAR_KOOPA_TROOPA_GREEN_ANIM_BATTING_50HZ },
        { ASSET_CHAR_KOOPA_TROOPA_GREEN_ANIM_RUNNING_50HZ },
        { ASSET_CHAR_KOOPA_TROOPA_GREEN_ANIM_FIELDING_50HZ },
    },
    { { ASSET_CHAR_PARATROOPA_RED_ANIM_PITCHING_50HZ }, { ASSET_CHAR_PARATROOPA_RED_ANIM_BATTING_50HZ } },
    { ASSET_CHAR_NOKI_BLUE_ANIM_BATTING_50HZ },
    { ASSET_CHAR_PETEY_PIRANHA_ANIM_RUNNING_50HZ },
};

VideoRateAnimFiles animFiles60Hz = {
    { { ASSET_CHAR_WARIO_ANIM_PITCHING }, { ASSET_CHAR_WARIO_ANIM_CUTSCENE } },
    { ASSET_CHAR_YOSHI_ANIM_FIELDING },
    {
        { ASSET_CHAR_KOOPA_TROOPA_GREEN_ANIM_BATTING },
        { ASSET_CHAR_KOOPA_TROOPA_GREEN_ANIM_RUNNING },
        { ASSET_CHAR_KOOPA_TROOPA_GREEN_ANIM_FIELDING },
    },
    { { ASSET_CHAR_PARATROOPA_RED_ANIM_PITCHING }, { ASSET_CHAR_PARATROOPA_RED_ANIM_BATTING } },
    { ASSET_CHAR_NOKI_BLUE_ANIM_BATTING },
    { ASSET_CHAR_PETEY_PIRANHA_ANIM_RUNNING },
};

s32 isVideoRateChosen(void) {
    return videoRateChosen;
}

void setVideoRateChosen(s32 chosen) {
    videoRateChosen = chosen != 0;
}

// Whether an animation at `frame` has reached frame `frameAt60Hz` of a 60 Hz one.
BOOL isAnimationFrame(f32 frame, f32 frameAt60Hz) {
    if (videoIs50Hz != 1) {
        return frame == frameAt60Hz;
    } else {
        s32 step = frame / animationFrameStep;
        s32 step60 = frameAt60Hz / ANIM_STEP_60HZ;

        if (step60 / 6 == step / 5) {
            step60 %= 6;
            step %= 5;
            return matchingAnimationFrames[step][step60];
        }
        return FALSE;
    }
}

static inline void applyVideoRate(s32 is50Hz) {
    VideoRateAnimFiles* files;
    BOOL use50Hz;

    videoIs50Hz = is50Hz;
    framesPerSecond = is50Hz == 0 ? 60 : 50;
    animationFrameStep = is50Hz == 0 ? ANIM_STEP_60HZ : 0.6f;
    use50Hz = is50Hz == 1;
    files = use50Hz ? &animFiles50Hz : &animFiles60Hz;
    CharacterFiles[195] = files->wario[0];
    CharacterFiles[197] = files->wario[1];
    CharacterFiles[118] = files->yoshi;
    CharacterFiles[230] = files->koopa[0];
    CharacterFiles[231] = files->koopa[1];
    CharacterFiles[232] = files->koopa[2];
    CharacterFiles[800] = CharacterFiles[230];
    CharacterFiles[801] = CharacterFiles[231];
    CharacterFiles[802] = CharacterFiles[232];
    CharacterFiles[385] = files->paratroopa[0];
    CharacterFiles[382] = files->paratroopa[1];
    CharacterFiles[822] = CharacterFiles[385];
    CharacterFiles[819] = CharacterFiles[382];
    CharacterFiles[458] = files->noki;
    CharacterFiles[477] = CharacterFiles[458];
    CharacterFiles[496] = CharacterFiles[458];
    CharacterFiles[725] = files->petey;
    setVideoRate(use50Hz);
}

// Changes the rate while the game runs, and saves the choice in the console.
void changeVideoRate(s32 is50Hz) {
    if (!is50Hz) {
        setNtsc480iMode();
    }
    applyVideoRate(is50Hz);
    OSSetEuRgb60Mode(!is50Hz);
}

void initVideoRate(s32 is50Hz) {
    applyVideoRate(is50Hz);
}
#endif
