#define REP_HEADER_DATA_FN getRepHeaderData_practiceModelLoad
#include "game/practice/practice_model_load.h"
#include "header_rep_data.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "main/model/morph_tracks.h"
#include "main/model/actor_object.h"
#include "Dolphin/stl.h"
#include "game/match_setup/match_loading.h"
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/graphics/texture_header.h"
#include "main/movie/movie.h"
#include "C3/geoPalette/geoPalette.h"
#include "game/hud/match_hud_state.h"
#include "game/minigame/minigame_models.h"

// Practice-mode model load. The practice loading flow in match_loading.c
// (loadPracticeFiles, installed by match_main only for GAME_TYPE_PRACTICE) polls
// practiceModel_loadStep until it returns TRUE: it ARAM-loads one packed file
// (actor layout, geometry, texture and an animation), and practiceModel_setup
// unpacks it into a one-actor hugeAnimStruct model table. Which model this is
// has not been identified; the names are inferred from the caller.

// The start of g_MatchHudState as this file uses it.
typedef struct {
    /*0x00*/ void* morphFile;
    /*0x04*/ MorphEffect effect;
    /*0x60*/ u8 _60[MATCH_HUD_BYTE(0xD8) - 0x60];
    /*0xD8*/ u8 loadStep;
} PracticeModelEffect;
#define PRACTICE_HUD (*(PracticeModelEffect*)g_MatchHudState)

// ARAM file descriptors; only [1] (the packed model file) is loaded.
static MatchFileDescriptor practiceModelFiles[2] = {
    { ASSET_TEXT_PRACTICE },
    { ASSET_PROP_PITCHING_MACHINE },
};

// g_MatchHudState.loadStep while the practice models load. Any other value means the load is done.
typedef enum _PRACTICE_MODEL_LOAD_STEP {
    PRACTICE_MODEL_LOAD_STEP_START_TRANSFER, // start the model archive transfer
    PRACTICE_MODEL_LOAD_STEP_WAIT_TRANSFER,  // wait for the transfer to finish
    PRACTICE_MODEL_LOAD_STEP_SETUP,          // set up the models
} PRACTICE_MODEL_LOAD_STEP;

// .text:0x001665E4 size:0xCC
int practiceModel_loadStep(void) {
    switch (PRACTICE_HUD.loadStep) {
    case PRACTICE_MODEL_LOAD_STEP_START_TRANSFER:
        hugeAnimStruct.archive = ARAMTransfer(&practiceModelFiles[1], 0, 0, 0);
        PRACTICE_HUD.loadStep++;
        break;
    case PRACTICE_MODEL_LOAD_STEP_WAIT_TRANSFER:
        if (g_DiskLoader.loadStatus.bytes[1] == TRUE) {
            PRACTICE_HUD.loadStep++;
        }
        break;
    case PRACTICE_MODEL_LOAD_STEP_SETUP:
        practiceModel_setup();
        PRACTICE_HUD.loadStep++;
        break;
    default:
        return TRUE;
    }
    return FALSE;
}

// .text:0x00166448 size:0x19C mapped:0x807A54DC
void practiceModel_setup(void) {
    PracticeModelEffect* effect = &PRACTICE_HUD;
    u32* offsets;
    u32* packed = hugeAnimStruct.archive;
    void* layout;
    void* geometry;
    void* texture;
    s32 i;
    s32 j;
    s32 part;

    i = 0;
    for (j = 0; j < 1; j++) {
        for (part = 0; part < 3; part++) {
            ((void**)&hugeAnimStruct.sources[j])[part] = (u8*)packed + packed[i++];
        }
    }
    offsets = &packed[i];
    effect->morphFile = (u8*)packed + offsets[0];
    effect->effect.header = (void*)((u8*)packed + offsets[1]);
    layout = hugeAnimStruct.sources[0].layout;
    geometry = hugeAnimStruct.sources[0].geometry;
    texture = hugeAnimStruct.sources[0].texture;
    LoadActorLayout(layout);
    convertGeometryAndSknHeader(geometry, NULL);
    haveActLayoutPointToGeoHeader(layout, geometry);
    convertTextureHeader(texture);
    UpdateTexturePalettePointers(geometry, texture);

    for (j = 0; j < 1; j++) {
        relocateMorphFile(effect->morphFile);
        bindMorphFile(effect->morphFile, (void*)&effect->effect);
        selectMorphTrack((void*)&effect->effect, 0, 0);
        if (j == 0) {
            effect->effect.ctl.loopsLeft = 1;
        }
    }

    hugeAnimStruct.actorCount = 1;
    hugeAnimStruct.actorEntries = _OSAllocFromHeap(0x20, hugeAnimStruct.actorCount * 0x28);
    memset(hugeAnimStruct.actorEntries, 0, hugeAnimStruct.actorCount * 0x28);
    hugeAnimStruct.actorTables[2] = ActorObjectInitTable(hugeAnimStruct.actorCount);
    mm_LoadModelAsset(0, 0, 1, 0, 0);
    PRACTICE_HUD.effect.ctl.speed = ANIMATION_STEP;
    bindMorphTracksToActor(PRACTICE_HUD.morphFile, hugeAnimStruct.actorTables[2]->entries);
}
