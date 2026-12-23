#include "game/stadium/stadium_framework.h"
#include "game/stadium/stadium_hazards.h"
#include "main/system/merge_sort.h"
#define REP_HEADER_DATA_FN getRepHeaderData_stadiumFramework
#include "header_rep_data.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/vectors.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "Dolphin/gx.h"
#include "Dolphin/stl.h"
#include "main/system/memory_stack.h"
#include "stl/math.h"
#include "Dolphin/rand.h"
#include "game/sound/m_sound.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/system/scene_task_list.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "main/model/model.h"
#include "main/model/stadium_lights.h"
#include "main/effects/particle_effects.h"
#include "C3/light/light.h"
#include "main/model/actor_draw_table.h"
#include "main/graphics/shadow_blob.h"
#include "main/graphics/shadow_map.h"
#include "C3/skinning/SKNAsm.h"
#include "main/graphics/texture_header.h"
#include "Dolphin/OS/OSCache.h"
#include "C3/anim.h"
#include "C3/skinning.h"
#include "C3/anim/animBank.h"
#include "C3/geoPalette/geoPalette.h"
#include "main/graphics/camera_projection.h"
#include "C3/geoPalette/DisplayObject.h"
#include "C3/control/frustum.h"
#include "main/model/actor_object.h"
#include "game/stadium/sta_c0.h"
#include "game/stadium/sta_c4.h"
#include "game/stadium/sta_c1.h"
#include "game/stadium/sta_c3.h"
#include "game/stadium/sta_c5.h"
#include "game/stadium/sta_c6.h"
#include "game/stadium/sta_c2.h"
#include "main/ui/ui_records.h"
#include "HugeAnimStruct.h"
#include "main/file/assets.h"
#include "main/effects/ball_water.h"
#include "game/stadium/stadium_scoreboard_digits.h"

typedef struct _StadiumBounds {
    Vec min;
    Vec max;
    f32 unused[6];
} StadiumBounds;

void (*stadiumLoadFuncs[])(void**) = {
    loadMarioStadium,
    loadBowserCastle,
    loadWarioPalace,
    loadYoshiPark,
    loadPeachGarden,
    loadDKJungle,
    loadToyField,
};
CHECK_ROWS(stadiumLoadFuncs, NUM_STADIUMS);

u32 StadiumPropFiles[][4] = {
    {ASSET_STADIUM_PROPS_MARIO_STADIUM},
    {ASSET_STADIUM_PROPS_BOWSERS_CASTLE},
    {ASSET_STADIUM_PROPS_WARIO_PALACE},
    {ASSET_STADIUM_PROPS_YOSHI_PARK},
    {ASSET_STADIUM_PROPS_PEACH_GARDEN},
    {ASSET_STADIUM_PROPS_DK_JUNGLE},
    {ASSET_STADIUM_PROPS_TOY_FIELD},
};
CHECK_ROWS(StadiumPropFiles, NUM_STADIUMS);

UIRecordDescriptor lbl_3_data_10B3C[7] = {
    { 0, 0x0012, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0011, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0015, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0013, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0014, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    {UI_DESC_END},
};

UIRecordDescriptor bowserCastleRecords[9] = {
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    {UI_DESC_END},
};

UIRecordDescriptor warioPalaceRecords[11] = {
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    {UI_DESC_END},
};

UIRecordDescriptor peachGardenRecords[7] = {
    { 0, 0x0012, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0011, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0015, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0016, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0013, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    { 0, 0x0014, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 10, UI_NO_PARENT, 5, 0.055f, FALSE, 0, 0 },
    {UI_DESC_END},
};

u8 crowdFrameSequence[0x8] = {
    0x00, 0x01, 0x02, 0x03, 0x02, 0x01, 0x00, 0x00,
};

u8 crowdAltFrameSequence[0x4] = {
    0x00, 0x01, 0x00, 0x00,
};

u8 crowdFrameTiles[0x80] = {
    0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x01, 0x00, 0x01, 0x01, 0x01, 0x02, 0x01, 0x03,
    0x02, 0x00, 0x02, 0x01, 0x02, 0x02, 0x02, 0x03, 0x03, 0x00, 0x03, 0x01, 0x03, 0x02, 0x03, 0x03,
    0x04, 0x00, 0x04, 0x01, 0x04, 0x02, 0x04, 0x03, 0x05, 0x00, 0x05, 0x01, 0x05, 0x02, 0x05, 0x03,
    0x06, 0x00, 0x06, 0x01, 0x06, 0x02, 0x06, 0x03, 0x07, 0x00, 0x07, 0x01, 0x07, 0x02, 0x07, 0x03,
    0x00, 0x04, 0x00, 0x05, 0x00, 0x06, 0x00, 0x07, 0x01, 0x04, 0x01, 0x05, 0x01, 0x06, 0x01, 0x07,
    0x02, 0x04, 0x02, 0x05, 0x02, 0x06, 0x02, 0x07, 0x03, 0x04, 0x03, 0x05, 0x03, 0x06, 0x03, 0x07,
    0x04, 0x04, 0x04, 0x05, 0x04, 0x06, 0x04, 0x07, 0x05, 0x04, 0x05, 0x05, 0x05, 0x06, 0x05, 0x07,
    0x06, 0x04, 0x06, 0x05, 0x06, 0x06, 0x06, 0x07, 0x07, 0x04, 0x07, 0x05, 0x07, 0x06, 0x07, 0x07,
};

u8 crowdAltFrameTiles[0x40] = {
    0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x01, 0x01, 0x02, 0x00, 0x02, 0x01, 0x03, 0x00, 0x03, 0x01,
    0x04, 0x00, 0x04, 0x01, 0x05, 0x00, 0x05, 0x01, 0x06, 0x00, 0x06, 0x01, 0x07, 0x00, 0x07, 0x01,
    0x00, 0x02, 0x00, 0x03, 0x01, 0x02, 0x01, 0x03, 0x02, 0x02, 0x02, 0x03, 0x03, 0x02, 0x03, 0x03,
    0x04, 0x02, 0x04, 0x03, 0x05, 0x02, 0x05, 0x03, 0x06, 0x02, 0x06, 0x03, 0x07, 0x02, 0x07, 0x03,
};

StadiumCrowdSeat marioCrowdSeats[32] = {
    {0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00},
    {0x02, 0x00, 0x00},
    {0x03, 0x00, 0x00},
    {0x04, 0x00, 0x00},
    {0x05, 0x00, 0x00},
    {0x06, 0x00, 0x00},
    {0x07, 0x00, 0x00},
    {0x08, 0x01, 0x01},
    {0x09, 0x01, 0x01},
    {0x0A, 0x00, 0x00},
    {0x0B, 0x00, 0x00},
    {0x0C, 0x01, 0x01},
    {0x0D, 0x01, 0x01},
    {0x0E, 0x00, 0x00},
    {0x0F, 0x00, 0x00},
    {0x04, 0x00, 0x00},
    {0x05, 0x00, 0x00},
    {0x06, 0x00, 0x00},
    {0x07, 0x00, 0x00},
    {0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00},
    {0x02, 0x00, 0x00},
    {0x03, 0x00, 0x00},
    {0x0A, 0x00, 0x00},
    {0x0B, 0x00, 0x00},
    {0x0C, 0x03, 0x04},
    {0x0D, 0x03, 0x04},
    {0x0E, 0x00, 0x00},
    {0x0F, 0x00, 0x00},
    {0x08, 0x03, 0x04},
    {0x09, 0x03, 0x04},
};

StadiumCrowdSeat gardenCrowdSeats[32] = {
    {0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00},
    {0x02, 0x00, 0x00},
    {0x03, 0x00, 0x00},
    {0x04, 0x00, 0x00},
    {0x05, 0x00, 0x00},
    {0x06, 0x00, 0x00},
    {0x07, 0x00, 0x00},
    {0x08, 0x01, 0x01},
    {0x09, 0x01, 0x01},
    {0x0A, 0x00, 0x00},
    {0x0B, 0x00, 0x00},
    {0x0C, 0x01, 0x01},
    {0x0D, 0x01, 0x01},
    {0x0E, 0x00, 0x00},
    {0x0F, 0x00, 0x00},
    {0x04, 0x00, 0x00},
    {0x05, 0x00, 0x00},
    {0x06, 0x00, 0x00},
    {0x07, 0x00, 0x00},
    {0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00},
    {0x02, 0x00, 0x00},
    {0x03, 0x00, 0x00},
    {0x0A, 0x00, 0x00},
    {0x0B, 0x00, 0x00},
    {0x0C, 0x03, 0x04},
    {0x0D, 0x03, 0x04},
    {0x0E, 0x00, 0x00},
    {0x0F, 0x00, 0x00},
    {0x08, 0x03, 0x04},
    {0x09, 0x03, 0x04},
};

StadiumCrowdSeat marioCrowdAltSeats[16] = {
    {0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00},
    {0x02, 0x00, 0x00},
    {0x03, 0x00, 0x00},
    {0x04, 0x00, 0x00},
    {0x05, 0x00, 0x00},
    {0x06, 0x00, 0x00},
    {0x07, 0x00, 0x00},
    {0x08, 0x01, 0x01},
    {0x09, 0x01, 0x01},
    {0x0A, 0x00, 0x00},
    {0x0B, 0x00, 0x00},
    {0x0C, 0x01, 0x01},
    {0x0D, 0x01, 0x01},
    {0x0E, 0x00, 0x00},
    {0x0F, 0x00, 0x00},
};

StadiumCrowdSeat gardenCrowdAltSeats[16] = {
    {0x00, 0x00, 0x00},
    {0x01, 0x00, 0x00},
    {0x02, 0x00, 0x00},
    {0x03, 0x00, 0x00},
    {0x04, 0x00, 0x00},
    {0x05, 0x00, 0x00},
    {0x06, 0x00, 0x00},
    {0x07, 0x00, 0x00},
    {0x08, 0x01, 0x01},
    {0x09, 0x01, 0x01},
    {0x0A, 0x00, 0x00},
    {0x0B, 0x00, 0x00},
    {0x0C, 0x01, 0x01},
    {0x0D, 0x01, 0x01},
    {0x0E, 0x00, 0x00},
    {0x0F, 0x00, 0x00},
};

#define INDIRECT_TEV_STAGE_COUNT 16
u8 indirectTevStages[INDIRECT_TEV_STAGE_COUNT] = {0};

f32 randomSoundAngles[5] = {18.0f, 90.0f, 162.0f, 234.0f, 306.0f};

#define STADIUM_ACTOR_TABLE hugeAnimStruct.actorTables[3]

static void (*stadiumCleanupFunc[4])(void);
StadiumObjectCollision stadiumObjectCollision;
static u8 indirectTexBuffer[0x8000] ATTRIBUTE_ALIGN(32);
static StadiumBounds meshBounds;
static s32 shadowedObject;
static f32 farObjectFade;
static StadiumObject* stadiumObjBackup;
static u8 indirectTexBufferInUse;
static u8 stadiumCleanedUp;
static u8 lbl_3_bss_1900; /* never referenced, but present in the original .bss layout */

// .text:0x000B9FB8 size:0x198 mapped:0x806F904C
void setupStadium(int stadiumType, void* stadiumData) {
    StadiumLightInput input;
    void* light;
    GXColor color;
    int i;

    clearStadiumDrawHooks();
    memset(&stadiumObjectCollision, 0, sizeof(stadiumObjectCollision));
    setCrowdTextureSwapFunc(0);
    if (stadiumData != NULL) {
        for (i = 0; i < STADIUM_LIGHT_COUNT; i++) {
            unpackLightParams(&inputParams[g_d_GameSettings.stadiumLightsRow].lights[i], &input);
            LITAlloc(&light);
            LITInitAttn(light, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
            LITInitPos(light, input.pos.x, input.pos.y, input.pos.z);
            color = input.color;
            LITInitColor(light, color);
            stadiumObjectCollision.lights[i] = light;
        }
        stadiumObjectCollision.stadiumData = stadiumData;
        stadiumObjectCollision.crowd = NULL;
        stadiumObjectCollision.crowdAlt = NULL;
        stadiumLoadFuncs[stadiumType]((void**)stadiumData);
        stadiumObjectCollision.drawOrder = _OSAllocFromHeap(4, stadiumObjectCollision.objectCount * sizeof(StadiumDrawOrder));
        setExtraShadowCallback(drawStadiumObjectShadows);
#if VERSION >= VERSION_EU
        for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
            if (stadiumObjectCollision.objects[i].shadowEnabled) {
                stadiumObjectCollision.objects[i].nodeDrawFlags |= STADIUM_DRAW_CASTS_SHADOW;
            }
        }
#endif
        stadiumObjectCollision.rngState = rand();
        hugeAnimStruct.stadiumLoaded = 1;
        stadiumCleanedUp = 0;
    }
}

// .text:0x000B9D68 size:0x250 mapped:0x806F8DFC
void processStadiumFileObjects(u8* types, int count, u8* file, u32* entryIndices) {
    void* textures = NULL;
    void* skin = NULL;
    int entry = 0;
    int i = 0;

    do {
        if (entryIndices != NULL) {
            entryIndices[i] = entry;
        }
        switch (types[i]) {
        case STADIUM_FILE_TEXTURES:
            textures = file + ((u32*)file)[entry++];
            convertTextureHeader(textures);
            break;
        case STADIUM_FILE_MODEL:
        case STADIUM_FILE_MODEL_SKIN:
        case STADIUM_FILE_MODEL_ANIM:
        case STADIUM_FILE_MODEL_ANIM_SKIN: {
            u8* layout = file + ((u32*)file)[entry++];
            u8* geometry = file + ((u32*)file)[entry++];
            if ((u8)(types[i] - STADIUM_FILE_MODEL) > 1) {
                ANIMGet((ANIMBank *)(file + ((u32*)file)[entry++]));
            }
            if (types[i] == STADIUM_FILE_MODEL_SKIN || types[i] == STADIUM_FILE_MODEL_ANIM_SKIN) {
                skin = file + ((u32*)file)[entry++];
            }
            LoadActorLayout(layout);
            convertGeometryAndSknHeader(geometry, skin);
            skin = NULL;
            UpdateTexturePalettePointers((DODisplayDataPtr)geometry, textures);
            haveActLayoutPointToGeoHeader(layout, geometry);
            break;
        }
        case STADIUM_FILE_COLLISION: {
            u8* hdr = file + ((u32*)file)[entry++];
            int n = *(u16*)hdr;
            u32* pointer = (u32*)(hdr + 4);
            for (; n >= 0; n--) {
                *pointer++ += (u32)hdr;
            }
            break;
        }
        case STADIUM_FILE_ANIM:
            ANIMGet((ANIMBank *)(file + ((u32*)file)[entry++]));
            break;
        case STADIUM_FILE_MORPH:
        case STADIUM_FILE_MORPH_TRACKS:
        default:
            entry++;
            break;
        }
        i++;
    } while (--count != 0);
    while (entry-- != 0) {
        ((u32*)file)[entry] += (u32)file;
    }
}

// .text:0x000B9BB4 size:0x1B4 mapped:0x806F8C48
BOOL loadStadiumObjects(int stadiumId) {
    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        switch (stadiumId) {
        case STADIUM_ID_MARIO_STADIUM:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_MARIO_STADIUM], 0, 0, 0);
            break;
        case STADIUM_ID_BOWSERS_CASTLE:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_BOWSERS_CASTLE], 0, 0, 0);
            break;
        case STADIUM_ID_WARIO_PALACE:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_WARIO_PALACE], 0, 0, 0);
            break;
        case STADIUM_ID_YOHSI_PARK:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_YOHSI_PARK], 0, 0, 0);
            break;
        case STADIUM_ID_PEACH_GARDEN:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_PEACH_GARDEN], 0, 0, 0);
            break;
        case STADIUM_ID_DK_JUNGLE:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_DK_JUNGLE], 0, 0, 0);
            break;
        case STADIUM_ID_TOY_FIELD:
            hugeAnimStruct.stadiumObjectLoading = ARAMTransfer(StadiumPropFiles[STADIUM_ID_TOY_FIELD], 0, 0, 0);
            break;
        default:
            return -1;
        }
        insertSceneTask(setupStadiumWhenPropsLoaded, 0);
        stadiumObjectCollision.objectsLoading = TRUE;
        return TRUE;
    }
    return FALSE;
}

// .text:0x000B99E4 size:0x1D0 mapped:0x806F8A78
void setupStadiumWhenPropsLoaded(void) {
    if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
        stadiumObjectCollision.objectsLoading = 0;
        setupStadium(g_d_GameSettings.StadiumID, hugeAnimStruct.stadiumObjectLoading);
        removeCurrentDrawingItem();
    }
}

// .text:0x000B98E8 size:0xFC mapped:0x806F897C
void allocStadiumBoneAnimPipes(ActorObjectEntry* model) {
    u32 i;

    for (i = 0; i < model->actor->totalBones; i++) {
        sBone* bone = model->actor->boneArray[i];
        bone->animPipe = _OSAllocFromHeap(0x20, sizeof(struct ANIMPipe));
        bone->animPipe->time = 0.0f;
        bone->animPipe->unk04 = 0.0f;
        bone->animPipe->speed = 1.0f;
        bone->animPipe->currentTrack = NULL;
        bone->animPipe->control = NULL;
        bone->animPipe->replaceHierarchyCtrl = FALSE;
        bone->animPipe->playForward = 1;
        bone->animPipe->loop = 1;
        bone->animPipe->cachedFrame = 0;
    }
}

// .text:0x000B97DC size:0x10C mapped:0x806F8870
void actorSetAnimBank(ActorObjectEntry* act, u32 animBankId) {
    if (act == NULL || animBankId == 0) {
        return;
    }
    act->anim = (void*)animBankId;
    act->seqNum = 0;
    act->frame = 0.0f;
    act->animPending = TRUE;
    act->framePending = animBankId != 0;
    act->speedPending = animBankId != 0;
    act->blendTime = 0.0f;
    act->loopAnim = 3;
    act->frame = 0.0f;
    act->framePending = TRUE;
    act->speed = 1.0f;
    act->speedPending = TRUE;
    act->mirrorBones = 0;
    act->animPending = TRUE;
    if (act->animPending) {
        ACTSetAnimation(act->actor, act->anim, NULL, act->seqNum, 0.0f, act->blendTime);
        ACTSetPlayForward(act->actor, TRUE);
    }
    if (act->framePending) {
        setActorAnimFrame(act->actor, act->frame);
    }
    if (act->speedPending) {
        ACTSetSpeed(act->actor, act->speed);
    }
    if (act->loopAnim & 1) {
        ACTSetLoop(act->actor, act->loopAnim & 1);
    }
}

// .text:0x000B97C8 size:0x14 mapped:0x806F885C
void setStadiumCleanupFunc(void (*func)(void)) {
    if (func != NULL) {
        stadiumCleanupFunc[0] = func;
    }
}

// .text:0x000B95EC size:0x1DC mapped:0x806F8680
void cleanupStadium(void) {
    u8 n;

    resetParticleSystem();
    updateAndDrawParticles();
    initParticleSystem();
    if (stadiumCleanupFunc[0] != NULL) {
        stadiumCleanupFunc[0]();
        stadiumCleanupFunc[0] = NULL;
    }
    if (g_d_GameSettings.minigamesEnabled) {
        clearExtraShadowCallback();
        if (stadiumObjectCollision.drawOrder != NULL) {
            freeMemoryBlock(stadiumObjectCollision.drawOrder);
        }
        if (stadiumObjectCollision.hazardBoxes != NULL) {
            freeMemoryBlock(stadiumObjectCollision.hazardBoxes);
        }
        if (stadiumObjectCollision.savedObjects != NULL) {
            freeMemoryBlock(stadiumObjectCollision.savedObjects);
        }
        if (stadiumObjectCollision.objects != NULL) {
            freeMemoryBlock(stadiumObjectCollision.objects);
        }
        if (STADIUM_ACTOR_TABLE != NULL) {
            for (n = stadiumObjectCollision.propCount; n != 0; n--) {
                ACTFree(STADIUM_ACTOR_TABLE->entries[n - 1].actor);
            }
            freeMemoryBlock(STADIUM_ACTOR_TABLE);
            STADIUM_ACTOR_TABLE = NULL;
        }
        if (stadiumObjectCollision.fileEntryIndices != NULL) {
            freeMemoryBlock(stadiumObjectCollision.fileEntryIndices);
        }
        for (n = STADIUM_LIGHT_COUNT; n != 0; n--) {
            if (stadiumObjectCollision.lights[n - 1] != NULL) {
                freeMemoryBlock(stadiumObjectCollision.lights[n - 1]);
            }
        }
        if (stadiumObjectCollision.stadiumData != NULL) {
            freeMemoryBlock(stadiumObjectCollision.stadiumData);
        }
        hugeAnimStruct.stadiumLoaded = 0;
        castleLightning_stop();
        scoreboardDigits_stop();
        clearCameraShakeCallback();
        clearStadiumDrawHooks();
        indirectTexBufferInUse = 0;
        memset(&stadiumObjectCollision, 0, sizeof(stadiumObjectCollision));
        stadiumCleanedUp = 1;
    }
}

// .text:0x000B9534 size:0xB8 mapped:0x806F85C8
void* acquireIndirectTexBuffer(int width, int height, GXTexObj* texture) {
    if (indirectTexBufferInUse != 0 || texture == NULL) {
        return NULL;
    }
    indirectTexBufferInUse = 1;
    GXInitTexObj(texture, indirectTexBuffer, width, height, GX_TF_IA8, GX_REPEAT, GX_REPEAT, GX_FALSE);
    GXInitTexObjLOD(texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    return indirectTexBuffer;
}

// .text:0x000B9524 size:0x10 mapped:0x806F85B8
void releaseIndirectTexBuffer(void) {
    indirectTexBufferInUse = 0;
}

// .text:0x000B9510 size:0x14 mapped:0x806F85A4
void markIndirectTevStage(s32 stage) {
    indirectTevStages[stage] = 1;
}

// .text:0x000B950C size:0x4 mapped:0x806F85A0
void fn_3_B950C(void) {
    return;
}

// .text:0x000B93CC size:0x140 mapped:0x806F8460
void updateStadiumObjects(void) {
    int i;

    if (g_d_GameSettings.matchUnloaded != 0) {
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
        stadiumObjectCollision.rngState = rand();
    }
    if (!HAZARDS_ANIMATE) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            if (stadiumObjectCollision.updateFunc != NULL) {
                stadiumObjectCollision.updateFunc();
            }
        }
    } else {
        if (stadiumObjectCollision.preUpdateFunc != NULL) {
            stadiumObjectCollision.preUpdateFunc();
        }
        if (stadiumObjectCollision.updateFunc != NULL) {
            stadiumObjectCollision.updateFunc();
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT) {
            resetAllFielderSplashes();
        }
        for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
            StadiumObject* obj = &stadiumObjectCollision.objects[i];
            if (obj->update != NULL) {
                obj->update(obj);
            }
        }
    }
}

// .text:0x000B93C8 size:0x4 mapped:0x806F845C
void fn_3_B93C8(int arg) {
    return;
}

// .text:0x000B93C4 size:0x4 mapped:0x806F8458
void fn_3_B93C4(void) {
    return;
}

// .text:0x000B939C size:0x28 mapped:0x806F8430
void updateGameStatusFlag(void) {
    stadiumObjectCollision.gameStatusIsLiveBall = g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL;
}

// .text:0x000B91C8 size:0x1D4 mapped:0x806F825C
TriangleGroup* getStadiumHazardTriangles(int stadiumId, int objIdx, Mtx mtx) {
    if (stadiumId == STADIUM_ID_BOWSERS_CASTLE) {
        return bowserCastle_getHazardTriangles(objIdx, mtx);
    } else if (stadiumId == STADIUM_ID_WARIO_PALACE) {
        if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
            return NULL;
        }
        CTRLBuildMatrix((Control*)&stadiumObjectCollision.objects[objIdx], mtx);
        return stadiumObjectCollision.objects[objIdx].triangles;
    } else if (stadiumId == STADIUM_ID_YOHSI_PARK) {
        if ((g_Ball.currentStarSwing2 == 11) | (g_Ball.currentStarSwing2 == 12)) {
            return NULL;
        }
        return yoshiPark_getHazardTriangles(objIdx, mtx);
    } else if (stadiumId == STADIUM_ID_PEACH_GARDEN) {
        if ((g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) | (g_Ball.currentStarSwing2 == 11) |
            (g_Ball.currentStarSwing2 == 12)) {
            return NULL;
        }
        CTRLBuildMatrix((Control*)&stadiumObjectCollision.objects[objIdx], mtx);
        return stadiumObjectCollision.objects[objIdx].triangles;
    } else if (stadiumId == STADIUM_ID_DK_JUNGLE) {
        if (g_Ball.AtBat_ContactResult >= BALL_RESULT_TYPE_FIELDED) {
            return NULL;
        }
        return dkJungle_getHazardTriangles(objIdx, mtx);
    } else if (stadiumId == STADIUM_ID_TOY_FIELD) {
        return toyField_getHazardTriangles(objIdx, mtx);
    } else {
        CTRLBuildMatrix((Control*)&stadiumObjectCollision.objects[objIdx], mtx);
        return stadiumObjectCollision.objects[objIdx].triangles;
    }
}

// .text:0x000B916C size:0x5C mapped:0x806F8200
void callStadiumObjectHitFunc(int stadiumId, int objIdx, int collisionType, void* hit) {
    if (objIdx < stadiumObjectCollision.objectCount) {
        if (stadiumObjectCollision.objects[objIdx].onHit != NULL) {
            stadiumObjectCollision.objects[objIdx].onHit(objIdx, collisionType, hit);
        }
    }
}

// .text:0x000B9124 size:0x48 mapped:0x806F81B8
void saveStadiumObjectsForReplay(void) {
    memcpy(stadiumObjectCollision.savedObjects, stadiumObjectCollision.objects,
           stadiumObjectCollision.objectCount * sizeof(StadiumObject));
    stadiumObjectCollision.savedRngState = stadiumObjectCollision.rngState;
}

// .text:0x000B908C size:0x98 mapped:0x806F8120
void loadStadiumObjectsForReplay(void) {
    if (stadiumObjBackup == NULL) {
        stadiumObjBackup =
            _OSAllocFromHeap(0x20, stadiumObjectCollision.objectCount * sizeof(StadiumObject));
        memcpy(stadiumObjBackup, stadiumObjectCollision.objects,
               stadiumObjectCollision.objectCount * sizeof(StadiumObject));
    }
    memcpy(stadiumObjectCollision.objects, stadiumObjectCollision.savedObjects,
           stadiumObjectCollision.objectCount * sizeof(StadiumObject));
    stadiumObjectCollision.rngState = stadiumObjectCollision.savedRngState;
}

// .text:0x000B902C size:0x60 mapped:0x806F80C0
void restoreStadiumObjectsAfterReplay(void) {
    if (stadiumObjBackup != NULL) {
        memcpy(stadiumObjectCollision.objects, stadiumObjBackup,
               stadiumObjectCollision.objectCount * sizeof(StadiumObject));
        freeMemoryBlock(stadiumObjBackup);
        stadiumObjBackup = NULL;
    }
}

// .text:0x000B8C08 size:0x424 mapped:0x806F7C9C
void prepareStadiumObjectDraw(Mtx view) {
    Mtx local;
    Mtx world;
    StadiumObject* obj;
    StadiumDrawOrder* entry;
    int i;
    f32 nearZ;

    if (stadiumObjectCollision.stadiumData == NULL) {
        return;
    }
    queueStadiumObjectDraw(drawStadiumObjectModels);
    setStadiumDrawHook(drawStadiumObjectModels);
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        obj = &stadiumObjectCollision.objects[i];
        if (obj->isVisible && obj->model != NULL) {
            Actor* actor = obj->model->actor;
            ACTSetRootMotionBones(obj->model->actor, obj->model->rootMotionStartBone, obj->model->rootMotionEndBone);
            ACTCancelRootMotion(actor);
            ACTBuildMatrices(actor);
            CTRLBuildMatrix((Control*)obj, local);
            PSMTXCopy(local, obj->worldMtx);
            PSMTXConcat(view, obj->worldMtx, world);
            if (obj->facesCamera != 0) {
                if (obj->cameraBone == -1) {
                    makeBillboardMtx(obj->worldMtx, view, obj->worldMtx);
                } else {
                    billboardModelBone((StadiumModel*)obj->model, world, obj->cameraBone);
                }
            }
#if VERSION >= VERSION_EU
            obj->nodeDrawFlags = (obj->nodeDrawFlags & (u8)~ACT_DRAW_VISIBILITY_MASK) | getStadiumObjectVisibility(obj, world);
            if (obj->shadowEnabled != 0 && (obj->nodeDrawFlags & STADIUM_DRAW_CASTS_SHADOW)) {
#else
            obj->nodeDrawFlags = (obj->nodeDrawFlags & (u8)~ACT_DRAW_VISIBILITY_MASK) | ACTGetVisibility(0, obj->model->actor, world);
            if (obj->shadowEnabled != 0) {
#endif
                Vec origin = {0.0f, 0.0f, 0.0f};
                PSMTXMultVec(local, &origin, &origin);
                addShadowBoundsPoint(origin);
            }
            if (obj->effect != NULL && HAZARDS_ANIMATE && obj->nodeDrawFlags != 0) {
                advanceMorphTrack(&obj->effect->ctl);
                applyMorphTrack(obj->model, obj->effect->file, &obj->effect->ctl, -1);
            }
        }
    }
    if (g_d_GameSettings.StadiumID == STADIUM_ID_WARIO_PALACE &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        palace_sortObjectsByDepth(view, stadiumObjectCollision.drawOrder);
    } else if (g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE &&
               g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        dkJungle_sortObjects(view, stadiumObjectCollision.drawOrder);
    } else if (g_d_GameSettings.StadiumID == STADIUM_ID_TOY_FIELD) {
        toyField_orderObjects(view, stadiumObjectCollision.drawOrder);
    } else {
        stadium_sortObjectsByDepth(view, stadiumObjectCollision.drawOrder);
        if (stadiumObjectCollision.gameStatusIsLiveBall) {
            Vec ballPos;
            if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
                farObjectFade = 0.25f;
            } else {
                farObjectFade = 0.0f;
            }
            memcpy(&ballPos, &g_Ball, sizeof(Vec));
            PSMTXMultVec(view, &ballPos, &ballPos);
            for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
                entry = &stadiumObjectCollision.drawOrder[i];
                if (stadiumObjectCollision.objects[entry->index].isVisible) {
                    nearZ = 2.0f + ballPos.z;
                    if (entry->depth < nearZ) {
                        entry->depth = 1.0f;
                    } else if (entry->depth > 22.0f + ballPos.z) {
                        entry->depth = 1.0 - (1.0f - farObjectFade);
                    } else {
                        entry->depth = 1.0 - (1.0f - farObjectFade) * ((entry->depth - nearZ) / 20.0f);
                    }
                }
            }
        } else {
            for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
                stadiumObjectCollision.drawOrder[i].depth = 1.0f;
            }
        }
    }
}

#if VERSION >= VERSION_EU
// ACTGetVisibility for a stadium object, which also finds the objects that are off screen but whose
// shadow is on it. Returns STADIUM_DRAW_ON_SCREEN and STADIUM_DRAW_SHADOW_VISIBLE.
u8 getStadiumObjectVisibility(StadiumObject* obj, Mtx camera) {
    Actor* actor = obj->model->actor;
    struct DODisplayObj* dispObj;
    sBone* bone = (sBone*)actor->drawPriorityList.Head;
    u8 result = 0;
    Vec pos = {0.0f, 0.0f, 0.0f};
    Vec box[8];
    Mtx m;
    Mtx view;
    Mtx world;

    if (obj->shadowEnabled) {
        PSMTXCopy(getCameraByMode(0)->view, view);
        CTRLBuildMatrix((Control*)obj, world);
    }

    if (actor->skinObject != NULL) {
        ACTGetBoneMtx(actor, actor->boundsBone, m);
        PSMTXMultVec(m, &pos, &pos);
        PSMTXConcat(camera, m, m);
        box[0].x = 1.2f * actor->skinObject->maxX;
        box[0].y = actor->skinObject->maxY - pos.y;
        box[0].z = 1.2f * actor->skinObject->minZ;
        box[1].x = 1.2f * actor->skinObject->minX;
        box[1].y = box[0].y;
        box[1].z = box[0].z;
        box[2].x = box[1].x;
        box[2].y = box[0].y;
        box[2].z = 1.2f * actor->skinObject->maxZ;
        box[3].x = box[0].x;
        box[3].y = box[0].y;
        box[3].z = box[2].z;
        box[4].x = box[0].x;
        box[4].y = actor->skinObject->minY - pos.y;
        box[4].z = box[0].z;
        box[5].x = box[1].x;
        box[5].y = box[4].y;
        box[5].z = box[0].z;
        box[6].x = box[1].x;
        box[6].y = box[4].y;
        box[6].z = box[2].z;
        box[7].x = box[0].x;
        box[7].y = box[4].y;
        box[7].z = box[2].z;
        if (checkObjectVisibility(0, box, m)) {
            if (actor->drawFlags & ACT_DRAW_ANY_VIEW(STADIUM_DRAW_CASTS_SHADOW)) {
                addShadowBoundsPoint(pos);
            }
            return STADIUM_DRAW_ON_SCREEN | STADIUM_DRAW_SHADOW_VISIBLE;
        }
        if (obj->shadowEnabled) {
            ACTGetBoneMtx(actor, actor->boundsBone, m);
            PSMTXConcat(world, m, m);
            if (isBoxShadowVisible(0, box, m, view)) {
                result = STADIUM_DRAW_SHADOW_VISIBLE;
            }
        }
    }

    for (; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
        dispObj = bone->dispObj;
        if (dispObj != NULL) {
            box[0].x = dispObj->maxX;
            box[0].y = dispObj->maxY;
            box[0].z = dispObj->minZ;
            box[1].x = dispObj->minX;
            box[1].y = dispObj->maxY;
            box[1].z = dispObj->minZ;
            box[2].x = dispObj->minX;
            box[2].y = dispObj->maxY;
            box[2].z = dispObj->maxZ;
            box[3].x = dispObj->maxX;
            box[3].y = dispObj->maxY;
            box[3].z = dispObj->maxZ;
            box[4].x = dispObj->maxX;
            box[4].y = dispObj->minY;
            box[4].z = dispObj->minZ;
            box[5].x = dispObj->minX;
            box[5].y = dispObj->minY;
            box[5].z = dispObj->minZ;
            box[6].x = dispObj->minX;
            box[6].y = dispObj->minY;
            box[6].z = dispObj->maxZ;
            box[7].x = dispObj->maxX;
            box[7].y = dispObj->minY;
            box[7].z = dispObj->maxZ;
            PSMTXConcat(camera, dispObj->worldMatrix, m);
            if (checkObjectVisibility(0, box, m)) {
                if (obj->nodeDrawFlags & ACT_DRAW_ANY_VIEW(STADIUM_DRAW_CASTS_SHADOW)) {
                    PSMTXMultVec(dispObj->worldMatrix, &pos, &pos);
                    addShadowBoundsPoint(pos);
                }
                return STADIUM_DRAW_ON_SCREEN | STADIUM_DRAW_SHADOW_VISIBLE;
            }
            if (obj->shadowEnabled) {
                PSMTXConcat(world, dispObj->worldMatrix, m);
                if (isBoxShadowVisible(0, box, m, view)) {
                    result |= STADIUM_DRAW_SHADOW_VISIBLE;
                }
            }
        }
    }

    if (result && (obj->nodeDrawFlags & STADIUM_DRAW_CASTS_SHADOW)) {
        addShadowBoundsPoint(pos);
    }
    return result;
}

// Whether the shadow of a bounding box is on screen. Each corner is moved along the light's direction
// to the ground.
u8 isBoxShadowVisible(s32 slot, Vec* box, Mtx worldMtx, Mtx view) {
    Vec lightDir;
    Vec ground[8];
    u32 i;
    f32 t;

    getShadowLightDir(&lightDir, 0);
    lightDir.x *= -1.0f;
    lightDir.y *= -1.0f;
    lightDir.z *= -1.0f;
    for (i = 0; i < 8; i++) {
        PSMTXMultVec(worldMtx, &box[i], &ground[i]);
        t = -(ground[i].y / lightDir.y);
        ground[i].x += t * lightDir.x;
        ground[i].y += t * lightDir.y;
        ground[i].z += t * lightDir.z;
    }
    return checkObjectVisibility(0, ground, view);
}
#endif

// .text:0x000B8828 size:0x3E0 mapped:0x806F78BC
void drawStadiumObjectModels(Mtx view, int flag, u32 pass) {
    StadiumLightBlock lightCopy;
    Mtx local;
    Mtx world;
    Vec dir;
    GXColor ambient;
    GXColor restore;
    GXColor lightColor;
    int i;
    int j;
    f32 mag;
    StadiumObject* obj;
    StadiumLightInput* light;

    ambient = inputParams[g_d_GameSettings.stadiumLightsRow].ambient;
    restore = ambient;
    light = sceneLights;
    if (hugeAnimStruct.stadiumLoaded) {
        GXSetCullMode(GX_CULL_BACK);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        for (i = 0; i < STADIUM_LIGHT_COUNT; i++) {
            if (stadiumObjectCollision.lights[i] != NULL) {
                LITInitAttn(stadiumObjectCollision.lights[i], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
                LITInitPos(stadiumObjectCollision.lights[i], light[i].pos.x, light[i].pos.y, light[i].pos.z);
                lightColor = light[i].color;
                LITInitColor(stadiumObjectCollision.lights[i], lightColor);
                dir.x = light[i].pos.x;
                dir.y = light[i].pos.y;
                dir.z = light[i].pos.z;
                mag = PSVECMag(&dir);
                if (mag) {
                    PSVECNormalize(&dir, &dir);
                    LITInitDir(stadiumObjectCollision.lights[i], dir.x, dir.y, dir.z);
                }
            }
        }
        GXSetProjection(getCameraByMode(getCurrentDrawView())->proj, GX_PERSPECTIVE);
        for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
            obj = &stadiumObjectCollision.objects[stadiumObjectCollision.drawOrder[i].index];
            if (obj->isVisible && obj->model != NULL && pass == obj->drawPass) {
                if (pass == 1 && flag != obj->fadeByDepth) {
                    continue;
                }
                PSMTXConcat(view, obj->worldMtx, world);
                if (obj->fadeByDepth) {
                    ambient.a = (u8)(obj->alpha * stadiumObjectCollision.drawOrder[i].depth);
                } else {
                    ambient.a = obj->alpha;
                }
                LITSetAmbientOverride(1, ambient);
                for (j = 0; j < STADIUM_LIGHT_COUNT; j++) {
                    LITXForm(stadiumObjectCollision.lights[j], view);
                }
                CTRLBuildMatrix((Control*)obj, local);
                PSMTXInverse(local, local);
                lightCopy = *stadiumObjectCollision.lights[0];
                PSMTXMultVecSR(local, &lightCopy.dir, &lightCopy.dir);
                setLITLightPtr(&lightCopy);
                obj->model->actor->drawFlags = obj->nodeDrawFlags;
                if (obj->customZMode) {
                    GXSetZMode(obj->zCompare, obj->zAlways ? GX_ALWAYS : GX_LEQUAL, obj->zUpdate);
                } else if (flag != 0) {
                    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
                } else {
                    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_FALSE);
                }
                if (obj->preDraw != NULL) {
                    obj->preDraw(obj);
                }
                drawActorObjectEntry(obj->model, world);
                for (j = 0; j < INDIRECT_TEV_STAGE_COUNT; j++) {
                    if (indirectTevStages[j] != 0) {
                        GXSetTevDirect((GXTevStageID)j);
                        indirectTevStages[j] = 0;
                    }
                }
                LITSetAmbientOverride(1, restore);
                if (obj->postDraw != NULL) {
                    obj->postDraw(obj);
                }
            }
        }
        setLITLightPtr(stadiumObjectCollision.lights[0]);
    }
}

// .text:0x000B867C size:0x1AC mapped:0x806F7710
void stadium_sortObjectsByDepth(Mtx view, StadiumDrawOrder* order) {
    Vec pos;
    StadiumDrawOrder* entry;
    StadiumDrawOrder* sorted;
    int firstFading;
    StadiumObject* obj;
    int i;
    int notFadingCount;

    if (stadiumObjectCollision.gameStatusIsLiveBall) {
        notFadingCount = 0;
        entry = order;
        obj = &stadiumObjectCollision.objects[stadiumObjectCollision.objectCount - 1];
        i = stadiumObjectCollision.objectCount - 1;
        do {
            if (!obj->isVisible) {
                entry->depth = -512.0f;
                notFadingCount++;
                entry->index = i;
                entry++;
            }
            obj--;
        } while (i-- != 0);

        firstFading = stadiumObjectCollision.objectCount;
        i = stadiumObjectCollision.objectCount - 1;
        obj = &stadiumObjectCollision.objects[i];
        do {
            if (obj->isVisible) {
                if (obj->fadeByDepth) {
                    CTRLGetTranslation((Control*)obj, &pos.x, &pos.y, &pos.z);
                    PSMTXMultVec(view, &pos, &pos);
                    firstFading--;
                    order[firstFading].depth = pos.z;
                    order[firstFading].index = i;
                } else {
                    order[notFadingCount].depth = -512.0f;
                    order[notFadingCount].index = i;
                    notFadingCount++;
                }
            }
            obj--;
        } while (i-- != 0);

        sorted = allocateAlignedMemoryBlock(32, (stadiumObjectCollision.objectCount - firstFading) * sizeof(StadiumDrawOrder));
        mergeSort(order + firstFading, sorted, stadiumObjectCollision.objectCount - firstFading, sizeof(StadiumDrawOrder),
                    (SortCompareFn)stadium_compareDrawDepth);
        freeAlignedMemoryBlock(sorted);
    } else {
        entry = order;
        for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
            entry->index = i;
            entry++;
        }
    }
}

// .text:0x000B8658 size:0x24 mapped:0x806F76EC
s32 stadium_compareDrawDepth(const f32* a, const f32* b) {
    f32 x = *a;
    f32 y = *b;
    if (x < y) {
        return -1;
    }
    return x > y;
}

// .text:0x000B85DC size:0x7C mapped:0x806F7670
void getHazardBoundingBox(int box, Vec* outMin, Vec* outMax) {
    // hazardBoxes[box].src and .dst give different code, so the boxes are read as a flat Vec array.
    memcpy(outMin, &((Vec*)stadiumObjectCollision.hazardBoxes)[box * 2], sizeof(Vec));
    memcpy(outMax, &((Vec*)stadiumObjectCollision.hazardBoxes)[box * 2 + 1], sizeof(Vec));
}

// .text:0x000B85A8 size:0x34 mapped:0x806F763C
s32 getHazardBoxObjects(s32 box, void** outObjects) {
    *outObjects = &stadiumObjectCollision.boxObjectIndices[stadiumObjectCollision.boxObjectStarts[box]];
    return stadiumObjectCollision.boxObjectCounts[box];
}

// .text:0x000B8574 size:0x34 mapped:0x806F7608
void initBoundingBoxLimits(void) {
    meshBounds.min.x = 10000.0f;
    meshBounds.min.y = 10000.0f;
    meshBounds.min.z = 10000.0f;
    meshBounds.max.x = -10000.0f;
    meshBounds.max.y = -10000.0f;
    meshBounds.max.z = -10000.0f;
}

// .text:0x000B8464 size:0x110 mapped:0x806F74F8
void transformVectorsUpdateBoundingBox(Mtx m, StadiumMeshData* mesh) {
    int count;
    StadiumVertexGroup* group = mesh->groups;
    Vec pos;
    u32 n;

    while (TRUE) {
        n = group->vertexCount;
        if (n == 0) {
            break;
        }
        if (group->isTriangleStrip != 0) {
            count = n + 2;
        } else {
            count = n * 3;
        }
        group = (StadiumVertexGroup*)group->vertices;
        do {
            PSMTXMultVec(m, (Vec*)group, &pos);
            group = (StadiumVertexGroup*)((StadiumVertex*)group + 1);
            if (meshBounds.min.x > pos.x) {
                meshBounds.min.x = pos.x;
            }
            if (meshBounds.min.y > pos.y) {
                meshBounds.min.y = pos.y;
            }
            if (meshBounds.min.z > pos.z) {
                meshBounds.min.z = pos.z;
            }
            if (meshBounds.max.x < pos.x) {
                meshBounds.max.x = pos.x;
            }
            if (meshBounds.max.y < pos.y) {
                meshBounds.max.y = pos.y;
            }
            if (meshBounds.max.z < pos.z) {
                meshBounds.max.z = pos.z;
            }
        } while (--count != 0);
    }
}

// .text:0x000B8414 size:0x50 mapped:0x806F74A8
void storeBoundingBoxCoordinates(Vec* outMin, Vec* outMax) {
    memcpy(outMin, &meshBounds.min, sizeof(Vec));
    memcpy(outMax, &meshBounds.max, sizeof(Vec));
}

// .text:0x000B8298 size:0x17C mapped:0x806F732C
void drawStadiumObjectShadows(void) {
    Mtx local;
    Mtx world;
    u32 i;
    Actor* actor;
    sBone* bone;
    ActorObjectEntry* model;
    MtxPtr view;
    StadiumObject* obj;
    ShadowState* shadow;

    switch (g_d_GameSettings.StadiumID) {
    case STADIUM_ID_YOHSI_PARK:
        setFlatDrawStateCallback(setTextureAlphaShadowTev);
        break;
    }
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        obj = &stadiumObjectCollision.objects[i];
        if (obj->isVisible && obj->model != NULL && obj->shadowEnabled != 0
#if VERSION >= VERSION_EU
            && (obj->nodeDrawFlags & ACT_DRAW_ANY_VIEW(STADIUM_DRAW_CASTS_SHADOW))
            && (obj->nodeDrawFlags & ACT_DRAW_ANY_VIEW(STADIUM_DRAW_SHADOW_VISIBLE))
#endif
        ) {
            shadowedObject = (s32)obj;
            shadow = getShadowState();
            model = obj->model;
            view = shadow->camera->viewMtx;
            CTRLBuildMatrix((Control*)shadowedObject, local);
            if (local[1][3] > 0.0f && g_d_GameSettings.StadiumID == STADIUM_ID_BOWSERS_CASTLE) {
                continue;
            }
            PSMTXConcat(view, local, world);
            actor = model->actor;
            bone = (sBone*)actor->drawPriorityList.Head;
            if (actor->skinObject != NULL) {
                if (actor->skHeader != NULL) {
                    drawDisplayObjectFlat(actor->skinObject, world, 1);
                } else {
                    DOVARenderSkin(actor->skinObject, world, actor->skinMtxArray, actor->skinInvTransposeMtxArray, 0,
                                   NULL);
                }
            }
            for (; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
                if (bone->dispObj != NULL) {
                    DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
                    drawDisplayObjectFlat(bone->dispObj, world, 0);
                }
            }
        }
    }
    setFlatDrawStateCallback(NULL);
}

// .text:0x000B828C size:0xC mapped:0x806F7320
void setShadowedObject(s32 value) {
    shadowedObject = value;
}

// .text:0x000B827C size:0x10 mapped:0x806F7310
s32 getShadowedObject(void) {
    return shadowedObject;
}

// .text:0x000B8184 size:0xF8 mapped:0x806F7218
void drawShadowedObjectModel(StadiumModel* model, Mtx m) {
    Mtx world;
    Mtx local;
    Actor* actor;
    sBone* bone;

    CTRLBuildMatrix((Control*)shadowedObject, local);
    if (local[1][3] > 0.0f && g_d_GameSettings.StadiumID == STADIUM_ID_BOWSERS_CASTLE) {
        return;
    }
    PSMTXConcat(m, local, world);
    actor = ((ActorObjectEntry*)model)->actor;
    bone = (sBone*)actor->drawPriorityList.Head;
    if (actor->skinObject != NULL) {
        if (actor->skHeader != NULL) {
            drawDisplayObjectFlat(actor->skinObject, world, 1);
        } else {
            DOVARenderSkin(actor->skinObject, world, actor->skinMtxArray, actor->skinInvTransposeMtxArray, 0,
                           NULL);
        }
    }
    for (; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
        if (bone->dispObj != NULL) {
            DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            drawDisplayObjectFlat(bone->dispObj, world, 0);
        }
    }
}

// .text:0x000B80D0 size:0xB4 mapped:0x806F7164
void setTextureAlphaShadowTev(void) {
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

// .text:0x000B7FC8 size:0x108 mapped:0x806F705C
int playStadiumSoundAtRandomAngle(int soundId, int arg) {
    Vec pos = {0.0f, 0.0f, 37.0f};
    f32 angle = 0.017453292f * randomSoundAngles[rand() % 5];

    pos.x = 100.0f * (f32)cos(angle) + pos.x;
    pos.y += -30.0f;
    pos.z = 100.0f * (f32)sin(angle) + pos.z;
    return initializeStadiumObjectEmitter(soundId, &pos, NULL, arg);
}

// .text:0x000B7F70 size:0x58
s16 rng(s16 max) {
    if (max < 0) {
        max *= -1;
    }
    stadiumObjectCollision.rngState = (stadiumObjectCollision.rngState * 5 + 1) % 32768;
    return stadiumObjectCollision.rngState % max;
}

void CrossProduct(VecXYZ* out, VecXYZ* a, VecXYZ* b);

// .text:0x000B7F18 size:0x58
void CrossProduct(VecXYZ* out, VecXYZ* a, VecXYZ* b) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

// .text:0x000B7EF0 size:0x28
f32 vecDotProduct(VecXYZ* a, VecXYZ* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}
