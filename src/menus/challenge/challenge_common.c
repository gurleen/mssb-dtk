#define SQRT2_LINKAGE static
#define REP_HEADER_DATA_FN getRepHeaderData_menus_challenge_common
#include "menus/challenge/challenge_common.h"
#include "main/sound/sound_ids.h"
#include "main/text/text.h"
#include "Dolphin/pad.h"
#include "Dolphin/OS/OSUtil.h"
#include "game/math/game_math.h"
#include "main/model/actor_array.h"
#include "Dolphin/mtx.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/GX/GXEnum.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXPixel.h"
#include "Dolphin/GX/GXTev.h"
#include "C3/light/light.h"
#include "main/frontend/game_settings_types.h"
#include "main/system/controller.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/file/disk_read.h"
#include "game/challenge/challenge_state.h"
#include "menus/challenge/challenge_board.h"
#include "menus/challenge/challenge_map_models.h"
#include "main/model/actor_object.h"
#include "C3/actor/act.h"
#include "C3/actor/actorAnim.h"
#include "static/menu_control.h"
#include "menus/system/menu_camera.h"
#include "main/graphics/graphic.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/challenge/challenge_work.h"
#include "game/stats/result_stats.h"
#include "stl/string.h"
#include "menus/challenge/challenge_tables.h"
#include "main/challenge/challenge_progress.h"
#include "main/effects/dust.h"
#include "main/graphics/camera_projection.h"
#include "main/model/actor_draw_table.h"
#include "main/model/model.h"
#include "main/model/objinit.h"
#include "main/sound/menu_sound.h"
#include "main/sound/sound_setup.h"
#include "main/system/main.h"
#include "main/system/memory_stack.h"
#include "main/system/scene_task_list.h"
#include "menus/challenge/challenge_save_select.h"
#include "Dolphin/stl.h"
#include "musyx/musyx.h"
#include "stl/math.h"
#include "main/challenge/unlocks.h"
#include "menus/challenge/challenge_map_actors.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"
#include "game/challenge/star_mission_data.h"
#include "game/match_setup/match_loading.h"
#include "main/file/assets.h"
#include "main/file/character_files.h"
#include "main/mcard/mcard_scene.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "header_rep_data.h"
#define HUGE_ANIM_OBJECT_T CharacterModel
#include "HugeAnimStruct.h"

// The call here widens its u16 to s32. The function takes an int, which MWCC treats as another type.
#define DRAW_CAMERA ((camera_803c639c_s *(*)(s32))getDrawCamera)


// menu_camera.c gives it a Mtx parameter, which no caller passes.
void menuCamera_snapToPreset(void);

static u16 numberGlyphs[16];
static u16 numberSeparator;
static u16 numberMinus;
static u16 numberSpace;

// Steps of menuPreview_loadCharacterTask.
typedef enum MenuPreviewLoadStep {
    PREVIEW_LOAD_SETUP = 0,
    PREVIEW_LOAD_CHARACTER = 1,
} MenuPreviewLoadStep;

static u8 previewLoadState;
static f32 stickMoveFacing;
static f32 previewFacing;

// Glyph codes in a glyph string: 0x4000 ends the string, 0x4002 and 0x4003 are the half and full width spaces.
#define GLYPH_STRING_END (TEXT_CONTROL_FLAG | TEXT_CODE_END)
#define GLYPH_HALF_SPACE (TEXT_CONTROL_FLAG | TEXT_CODE_HALF_SPACE)
#define GLYPH_FULL_SPACE (TEXT_CONTROL_FLAG | TEXT_CODE_SPACE)
// Descriptors per character in CharacterCaptainSelectModelFiles_challengeCommon.
#define CAPTAIN_SELECT_MODEL_FILES_PER_CHARACTER 19

Vec menuActorScale = {0.8f, 0.8f, 0.8f};
Vec menuActorScaleUnbounded = {0.8f, 0.8f, 0.8f};

/*
 * A partial copy of CharacterCaptainSelectModelFiles (captain_model_load.c),
 * indexed by CHAR_ID: slots 24-26, 29-47 and 52-53 hold Mario's model, and the
 * four Dry Bones slots share the gray one. menuPreview_loadCharacterTask reads it.
 */
MatchFileDescriptor CharacterCaptainSelectModelFiles_challengeCommon[] = {
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_LUIGI},
    {ASSET_PROP_CAPTAIN_SELECT_DONKEY_KONG},
    {ASSET_PROP_CAPTAIN_SELECT_DIDDY_KONG},
    {ASSET_PROP_CAPTAIN_SELECT_PEACH},
    {ASSET_PROP_CAPTAIN_SELECT_DAISY},
    {ASSET_PROP_CAPTAIN_SELECT_YOSHI},
    {ASSET_PROP_CAPTAIN_SELECT_BABY_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_BABY_LUIGI},
    {ASSET_PROP_CAPTAIN_SELECT_BOWSER},
    {ASSET_PROP_CAPTAIN_SELECT_WARIO},
    {ASSET_PROP_CAPTAIN_SELECT_WALUIGI},
    {ASSET_PROP_CAPTAIN_SELECT_KOOPA_TROOPA_GREEN},
    {ASSET_PROP_CAPTAIN_SELECT_TOAD_RED},
    {ASSET_PROP_CAPTAIN_SELECT_BOO},
    {ASSET_PROP_CAPTAIN_SELECT_TOADETTE},
    {ASSET_PROP_CAPTAIN_SELECT_SHY_GUY_RED},
    {ASSET_PROP_CAPTAIN_SELECT_BIRDO},
    {ASSET_PROP_CAPTAIN_SELECT_MONTY_MOLE},
    {ASSET_PROP_CAPTAIN_SELECT_BOWSER_JR},
    {ASSET_PROP_CAPTAIN_SELECT_PARATROOPA_RED},
    {ASSET_PROP_CAPTAIN_SELECT_PIANTA_BLUE},
    {ASSET_PROP_CAPTAIN_SELECT_PIANTA_RED},
    {ASSET_PROP_CAPTAIN_SELECT_PIANTA_YELLOW},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_HAMMER_BRO},
    {ASSET_PROP_CAPTAIN_SELECT_TOADSWORTH},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_GRAY},
    {ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_GRAY},
    {ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_GRAY},
    {ASSET_PROP_CAPTAIN_SELECT_DRY_BONES_GRAY},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
    {ASSET_PROP_CAPTAIN_SELECT_MARIO},
};
CHECK_ROWS(CharacterCaptainSelectModelFiles_challengeCommon, NUM_CHOOSABLE_CHARACTERS);

/* Unreferenced; model.c and challenge_map_models.c have the same pair of pointers. */
void *characterHandFiles_challengeCommon = CharacterHandFiles;
void *handPoseFiles_challengeCommon = HandPoseEventSetFiles;

DrawCallbackNode menuDebugGridCallbacks[2] = {{2, drawMenuDebugGrid}, {2, drawMenuDebugGrid}};
u16 fontGlyphWidths[2] = {22, 11};

MatchFileDescriptor challengeMapTexturesFileDescriptorChallengeScript =
    {ASSET_TEX_CHALLENGE_MODE_MAP_AND_SPEECH_BUBBLES};

MatchFileDescriptor menuBarsFileDescriptor =
    {ASSET_TEX_MENU_BARS_AND_CURSORS};

MatchFileDescriptor stadiumPreviewsFileDescriptor =
    {ASSET_STADIUM_PREVIEWS};

MatchFileDescriptor ChallengeTexFiles[7] = {
    {ASSET_TEX_CHALLENGE_MODE_BACKGROUNDS_STADIUM_BOWSER_FLAG},
    {ASSET_TEX_CAPTAIN_ARTWORK_MARIO},
    {ASSET_TEX_CAPTAIN_ARTWORK_PEACH},
    {ASSET_TEX_CAPTAIN_ARTWORK_WARIO},
    {ASSET_TEX_CAPTAIN_ARTWORK_DONKEY_KONG},
    {ASSET_TEX_CAPTAIN_ARTWORK_YOSHI},
    {ASSET_TEX_CAPTAIN_ARTWORK_BOWSER},
};

MatchFileDescriptor menuFontFileDescriptor =
    {ASSET_TEX_MENU_FONT_NINTENDO_LOGO_AND_FRAMES};


Vec menuPreviewRotation = {0.0f, 0.0f, 0.0f};
Vec menuPreviewPrevPos = {0.0f, 0.0f, 0.0f};
Vec menuPreviewStickRotation = {0.0f, 0.0f, 0.0f};
Vec menuPreviewStickPrevPos = {0.0f, 0.0f, 0.0f};
DrawCallbackNode menuActorTableDrawCallback = {2, drawMenuActorTable};
ParticleBurstParams challengeParticleBurstParams = {
    NULL, 4, 20, 80000, 30000,
    78000, 60, 10, 109000, 101000, 0, 60, 0xC35000, 0, 0, 0,
    0xFFFFFF00, 0, 75000, 0
};
ParticleBurstParams *challengeParticleBurst = &challengeParticleBurstParams;

// .text:0x0004EB64 size:0x38 mapped:0x8068DBF8
BOOL loadChallengeMapTextures(void) {
    return loadUIContainer(&challengeMapTexturesFileDescriptorChallengeScript, 0x8) != 0;
}

// .text:0x0004EB2C size:0x38 mapped:0x8068DBC0
BOOL loadMenuBars(void) {
    return loadUIContainer(&menuBarsFileDescriptor, 0x15) != 0;
}

// .text:0x0004EAF4 size:0x38 mapped:0x8068DB88
BOOL loadStadiumPreviews(void) {
    return loadUIContainer(&stadiumPreviewsFileDescriptor, 0xC) != 0;
}

// .text:0x0004EABC size:0x38 mapped:0x8068DB50
BOOL loadChallengeTextures(void) {
    return loadUIContainer(ChallengeTexFiles, 0x17) != 0;
}

// .text:0x0004E9A8 size:0x114 mapped:0x8068DA3C
// ChallengeTexFiles[1 + captain], the captain's artwork. The code reaches the table from menuActorScale, 0x3C4 bytes
// before it in the same data section; using the table's own name gives other code.
#ifdef __MWERKS__
#define ARTWORK_FILE(captain) (scale + (0x3C4 + sizeof(MatchFileDescriptor) * (1 + (captain))))
#else
#define ARTWORK_FILE(captain) (&ChallengeTexFiles[1 + (captain)])
#endif
BOOL loadChallengeCaptainFiles(void) {
    u8 *scale = (u8 *)&menuActorScale;

    switch (challengeState->captain) {
        case CHALLENGE_CAPTAIN_MARIO:
            if (loadUIContainer(ARTWORK_FILE(CHALLENGE_CAPTAIN_MARIO), 0x18) == 0) {
                return FALSE;
            }
            break;
        case CHALLENGE_CAPTAIN_PEACH:
            if (loadUIContainer(ARTWORK_FILE(CHALLENGE_CAPTAIN_PEACH), 0x18) == 0) {
                return FALSE;
            }
            break;
        case CHALLENGE_CAPTAIN_WARIO:
            if (loadUIContainer(ARTWORK_FILE(CHALLENGE_CAPTAIN_WARIO), 0x18) == 0) {
                return FALSE;
            }
            break;
        case CHALLENGE_CAPTAIN_DK:
            if (loadUIContainer(ARTWORK_FILE(CHALLENGE_CAPTAIN_DK), 0x18) == 0) {
                return FALSE;
            }
            break;
        case CHALLENGE_CAPTAIN_YOSHI:
            if (loadUIContainer(ARTWORK_FILE(CHALLENGE_CAPTAIN_YOSHI), 0x18) == 0) {
                return FALSE;
            }
            break;
        case CHALLENGE_CAPTAIN_BOWSER:
            if (loadUIContainer(ARTWORK_FILE(CHALLENGE_CAPTAIN_BOWSER), 0x18) == 0) {
                return FALSE;
            }
            break;
        default:
            break;
    }
    return TRUE;
}

// .text:0x0004E970 size:0x38 mapped:0x8068DA04
BOOL loadMenuFont(void) {
    return loadUIContainer(&menuFontFileDescriptor, 0x17) != 0;
}

// .text:0x0004E94C size:0x24 mapped:0x8068D9E0
void freeChallengeMapTextures(void) {
    freeUIContainer(0x8);
}

// .text:0x0004E928 size:0x24 mapped:0x8068D9BC
void freeMenuBars(void) {
    freeUIContainer(0x15);
}

// .text:0x0004E904 size:0x24 mapped:0x8068D998
void freeStadiumPreviews(void) {
    freeUIContainer(0xC);
}

// .text:0x0004E8E0 size:0x24 mapped:0x8068D974
void freeChallengeTextures(void) {
    freeUIContainer(0x17);
}

// .text:0x0004E8BC size:0x24 mapped:0x8068D950
void freeChallengeCaptainFiles(void) {
    freeUIContainer(0x18);
}

// .text:0x0004E898 size:0x24 mapped:0x8068D92C
void freeMenuFont(void) {
    freeUIContainer(0x17);
}

// .text:0x0004E878 size:0x20 mapped:0x8068D90C
void addSceneElements(void *node, const void *descriptors) {
    addGraphicsElementToScene(node, (UIRecordDescriptor*)descriptors);
}

// .text:0x0004E858 size:0x20 mapped:0x8068D8EC
void removeSceneElements(void *node) {
    removeGraphicsElementFromScene(node);
}

// .text:0x0004E824 size:0x34 mapped:0x8068D8B8
void saveMenuHeapMarks(void) {
    menuWork->memoryLow = (u32)g_MemoryStack.lo;
    menuWork->memoryHigh = (u32)g_MemoryStack.hi;
}

// .text:0x0004E7EC size:0x38 mapped:0x8068D880
void restoreMenuHeapMarks(void) {
    setMemoryStackRange(menuWork->memoryLow, menuWork->memoryHigh);
}

// .text:0x0004E7A4 size:0x48 mapped:0x8068D838
void startSaveOptionsCardTask(void) {
    startMemoryCardTask(0, 0, 0, 1, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 3, MCARD_DIALOG_SAVE);
}

// .text:0x0004E1C0 size:0x5E4 mapped:0x8068D254
void challenge_prepareCaptainMatch(void) {
    if (challengeState->finalBowserMatch == 0) {
        menuWork->eventResult = CHALLENGE_RESULT_NONE;
        challengeState->opponentCaptain =
            challengeState->mapNodes[challengeState->currentNode].captain;
        challengeState->opponentCaptainCharID =
            challengeCaptainCharIDs[challengeState->opponentCaptain];
        challenge_buildRecruitMask();
        challengeState->itemEquipped = 0;
        challenge_backupScoutFlags();
        challenge_backupStarMissions();
    } else {
        menuWork->eventResult = CHALLENGE_RESULT_NONE;
        challengeState->opponentCaptain = CHALLENGE_CAPTAIN_MARIO;
        challengeState->opponentCaptainCharID = CHAR_ID_MARIO;
        challenge_buildRecruitMask();
        challengeState->itemEquipped = 0;
        challenge_backupScoutFlags();
        challenge_backupStarMissions();
    }
}

// .text:0x0004DEE8 size:0x2D8 mapped:0x8068CF7C
void challenge_prepareBowserJrMatch(void) {
    menuWork->eventResult = CHALLENGE_RESULT_NONE;
    challengeState->opponentCaptain = CHALLENGE_CAPTAIN_PEACH;
    challengeState->opponentCaptainCharID = CHAR_ID_BOWSERJR;
    challengeState->itemEquipped = 0;
    challenge_backupScoutFlags();
    challenge_backupStarMissions();
}

// .text:0x0004DC24 size:0x2C4 mapped:0x8068CCB8
void challenge_prepareUnusedMatchA(void) {
    menuWork->eventResult = CHALLENGE_RESULT_NONE;
    challengeState->opponentCaptain = CHALLENGE_CAPTAIN_PEACH;
    challenge_backupScoutFlags();
    challenge_backupStarMissions();
}

// .text:0x0004D960 size:0x2C4 mapped:0x8068C9F4
void challenge_prepareUnusedMatchB(void) {
    menuWork->eventResult = CHALLENGE_RESULT_NONE;
    challengeState->opponentCaptain = CHALLENGE_CAPTAIN_PEACH;
    challenge_backupScoutFlags();
    challenge_backupStarMissions();
}

// .text:0x0004D67C size:0x2E4 mapped:0x8068C710
void challenge_prepareMinigame(void) {
    s32 pick;

    menuWork->eventResult = CHALLENGE_RESULT_NONE;

    pick = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
    // Here opponentCaptain holds a map host actor (MAP_ACTOR_HOST_FIRST to MAP_ACTOR_HOST_LAST), not a captain.
    challengeState->opponentCaptain = pick;
    challengeState->minigameOpponent = pick - MAP_ACTOR_HOST_FIRST;

    challenge_backupScoutFlags();
    challenge_backupStarMissions();
}

// .text:0x0004D378 size:0x304 mapped:0x8068C40C
void challenge_prepareToyField(void) {
    menuWork->eventResult = CHALLENGE_RESULT_NONE;

    challengeState->opponentCaptain = challengeState->mapNodes[challengeState->currentNode].captain;
    challengeState->opponentCaptainCharID = challengeCaptainCharIDs[challengeState->opponentCaptain];

    challenge_buildRecruitMask();

    challenge_backupScoutFlags();
    challenge_backupStarMissions();
}

// .text:0x0004D194 size:0x1E4 mapped:0x8068C228
void challenge_setCaptainMatchSettings(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    ChallengeState *challenge = challengeState;

    settings->exhibitionMatchInd = FALSE;
    settings->bJMatchInd = FALSE;
    settings->miniGameStadiumIndicator = 0;
    settings->challengeDifficulty = challenge->difficulty;

    if (challenge->finalBowserMatch == 1) {
        settings->home_AwaySetting = 0;
        settings->StadiumID = STADIUM_ID_BOWSERS_CASTLE;
    } else {
        settings->StadiumID = challengeCaptainStadiums[challenge->opponentCaptain];
        settings->home_AwaySetting = 0;
    }

    settings->bJMatchRelated = challengeState->bowserJrCounter;

    challenge_activateShopItems();
}

// .text:0x0004CEE0 size:0x2B4 mapped:0x8068BF74
void challenge_setBowserJrMatchSettings(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    s32 r;
    s32 sign;
    u8 a;

    settings->exhibitionMatchInd = FALSE;
    settings->bJMatchInd = TRUE;

    r = rand();
    sign = (u32)r >> 31;
    settings->home_AwaySetting = ((r & 1) ^ sign) - sign;

    settings->bJMatchRelated = challengeState->bowserJrCounter;
    settings->challengeDifficulty = challengeState->difficulty;

    challenge_activateShopItems();

    a = challengeState->mapNodes[challengeState->currentNode].area;
    if (a >= 6) {
        // BUG: a is 6 or more here but is compared with 0-3, so only each last branch is reachable.
        if (challengeState->targetNode == 3) {
            if (a == 0) {
                settings->StadiumID = STADIUM_ID_MARIO_STADIUM;
                settings->miniGameStadiumIndicator = 0;
            } else if (a == 1) {
                settings->StadiumID = STADIUM_ID_BOWSERS_CASTLE;
                settings->miniGameStadiumIndicator = 0;
            } else {
                settings->StadiumID = STADIUM_ID_PEACH_GARDEN;
                settings->miniGameStadiumIndicator = 0;
            }
        } else if (a == 2) {
            settings->StadiumID = STADIUM_ID_WARIO_PALACE;
            settings->miniGameStadiumIndicator = 0;
        } else if (a == 3) {
            settings->StadiumID = STADIUM_ID_YOHSI_PARK;
            settings->miniGameStadiumIndicator = 0;
        } else {
            settings->StadiumID = STADIUM_ID_DK_JUNGLE;
            settings->miniGameStadiumIndicator = 0;
        }
    } else {
        settings->StadiumID = challengeCaptainStadiums[a];
        settings->miniGameStadiumIndicator = 0;
    }
}

// .text:0x0004CD30 size:0x1B0 mapped:0x8068BDC4
void challenge_setBowserJrMinigameSettings(void) {
    GameInitVariables *settings = &g_d_GameSettings;

    settings->GameModeSelected = GAME_TYPE_MINIGAMES;
    settings->exhibitionMatchInd = FALSE;
    settings->minigameID = 6;
    settings->humanMinigameSlot = 0;
    settings->humanMinigameCharID = challengeState->captainCharID;
    settings->challengeDifficulty = challengeState->difficulty;
    settings->bJMatchInd = TRUE;
    settings->bJMatchRelated = challengeState->bowserJrCounter;

    challenge_activateShopItems();
}

// .text:0x0004CB94 size:0x19C mapped:0x8068BC28
void challenge_setBowserJrToyFieldSettings(void) {
    GameInitVariables *settings = &g_d_GameSettings;

    settings->GameModeSelected = GAME_TYPE_TOY_FIELD;
    settings->exhibitionMatchInd = FALSE;
    settings->humanMinigameCharID = challengeState->captainCharID;
    settings->bJMatchInd = TRUE;
    settings->bJMatchRelated = challengeState->bowserJrCounter;

    challenge_activateShopItems();
}

// .text:0x0004C9C4 size:0x1D0 mapped:0x8068BA58
void challenge_setMinigameSettings(void) {
    ChallengeState *challenge = challengeState;

    g_d_GameSettings.GameModeSelected = GAME_TYPE_MINIGAMES;
    g_d_GameSettings.exhibitionMatchInd = FALSE;
    g_d_GameSettings.minigameID = challengeMinigameIds[challenge->minigameOpponent];
    g_d_GameSettings.humanMinigameSlot = 0;
    g_d_GameSettings.humanMinigameCharID = challenge->captainCharID;
    g_d_GameSettings.challengeDifficulty = challenge->difficulty;
    g_d_GameSettings.bJMatchRelated = challenge->bowserJrCounter;
    g_d_GameSettings.minigameDifficulty = menuWork->talkFacing;

    challenge_activateShopItems();
}

// .text:0x0004C81C size:0x1A8 mapped:0x8068B8B0
void challenge_setToyFieldSettings(void) {
    GameInitVariables *settings = &g_d_GameSettings;

    settings->GameModeSelected = GAME_TYPE_TOY_FIELD;
    settings->exhibitionMatchInd = FALSE;
    settings->humanMinigameCharID = challengeState->captainCharID;
    settings->bJMatchInd = FALSE;
    settings->home_AwaySetting = 0;
    settings->challengeDifficulty = challengeState->difficulty;
    settings->bJMatchRelated = challengeState->bowserJrCounter;

    challenge_activateShopItems();
}

// .text:0x0004C6A8 size:0x174 mapped:0x8068B73C
void challenge_activateShopItems(void) {
    s32 item;
    GameInitVariables *settings = &g_d_GameSettings;

    for (item = 0; item < CHALLENGE_SHOP_ITEM_COUNT; item++) {
        settings->challengeShopItemActive[item] = FALSE;
    }
    for (item = 0; item < CHALLENGE_SHOP_ITEM_COUNT; item++) {
        if (challengeShopItemIsEquippable[item] == 0 && challengeState->itemOwned[item] != 0) {
            settings->challengeShopItemActive[item] = TRUE;
        }
    }
    if (challengeState->currentShopItem != CHALLENGE_SHOP_ITEM_NONE) {
        settings->challengeShopItemActive[challengeState->currentShopItem] = TRUE;
    }
}

// .text:0x0004C3EC size:0x2BC mapped:0x8068B480
// Longer than the 30 statements the compiler allows in a function it inlines, so its callers call it.
void challenge_buildRecruitMask(void) {
    BOOL rosterUsed[6];
    u8 *recruits = challengeRecruitMask;
    ChallengeTrackingStruct *record;
    s32 team;
    s32 slot;
    s32 charID;
    s32 i;

    for (team = 0; team < 6; team++) {
        rosterUsed[team] = FALSE;
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        recruits[i] = 0;
    }

    for (team = 0; team < 6; team++) {
        if (rosterUsed[team]) {
            for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                charID = Static_Stats_Tables.challengeRosters[team].charID[slot];
                recruits[charID] = 1;
            }
        }
    }

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        record = &challengeState->characters[i];
        if (record->variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT &&
            (s8)record->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
            recruits[i] = 1;
        }
    }
}

// .text:0x0004C3D8 size:0x14 mapped:0x8068B46C
s16 challenge_getStartNode(s32 index) {
    return challengeMapStartNodes[index];
}

// .text:0x0004C3C4 size:0x14 mapped:0x8068B458
s16 challenge_getOpponentNode(s32 index) {
    return challengeMapOpponentNodes[index];
}

// .text:0x0004C36C size:0x58 mapped:0x8068B400
void challenge_markCleared(void) {
    s32 captain;
    s32 difficulty;

    challengeState->_4424 = TRUE;
    challengeState->_4425 = TRUE;
    challengeState->inProgress = FALSE;

    captain = challengeState->captain;
    difficulty = challengeState->difficulty;
    superstarFlagsPtr->challengeCleared[captain][difficulty] = TRUE;

    challengeState->fileCleared = TRUE;
}

// .text:0x0004C314 size:0x58 mapped:0x8068B3A8
void challenge_updateBowserUnlocked(void) {
    BOOL allSet = TRUE;
    s32 captain;
    s32 difficulty;

    for (captain = 0; captain < CHALLENGE_CAPTAIN_BOWSER; captain++) {
        for (difficulty = 0; difficulty < CHALLENGE_HARDEST_DIFFICULTY; difficulty++) {
            if (superstarFlagsPtr->challengeCleared[captain][difficulty] == 0) {
                allSet = FALSE;
            }
        }
    }
    superstarFlagsPtr->bowserUnlocked = allSet;
}

// .text:0x0004B2D0 size:0x1044 mapped:0x8068A364
void challenge_readEventResult(void) {
    u8 result;
    s16 kind;
    u8 homeAway;
    u8 winner;
    GameInitVariables *settings = &g_d_GameSettings;

    menuWork->eventResult = CHALLENGE_RESULT_LOSS;
    homeAway = settings->home_AwaySetting;
    winner = StatsScreenScores.winnerSlot;
    challengeState->bowserJrCounter = settings->bJMatchRelated;
    if (homeAway == 0 && winner == 0) {
        result = CHALLENGE_RESULT_WIN;
    } else if (homeAway == 1 && winner == 0) {
        result = CHALLENGE_RESULT_WIN;
    } else if (homeAway == 0 && winner == 1) {
        result = CHALLENGE_RESULT_LOSS;
    } else if (homeAway == 1 && winner == 1) {
        result = CHALLENGE_RESULT_LOSS;
    } else {
        result = CHALLENGE_RESULT_DRAW;
    }
    kind = menuControlPtr->sceneMode;
    if (kind == CHALLENGE_SCENE_MATCH) {
        if (settings->quitFromPause != 0) {
            menuWork->eventResult = CHALLENGE_RESULT_LOSS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_MATCH_LOSS;
            menuWork->growthKind = CHALLENGE_GROWTH_NONE;
            challenge_restoreScoutFlags();
            challenge_restoreStarMissions();
        } else {
            if (result == CHALLENGE_RESULT_WIN) {
                menuWork->eventResult = CHALLENGE_RESULT_WIN;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MATCH_WIN;
                menuWork->growthKind = CHALLENGE_GROWTH_JOINED_AND_STARS;
            } else if (result == CHALLENGE_RESULT_LOSS) {
                menuWork->eventResult = CHALLENGE_RESULT_LOSS;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MATCH_LOSS;
                menuWork->growthKind = CHALLENGE_GROWTH_JOINED_AND_STARS;
            } else {
                menuWork->eventResult = CHALLENGE_RESULT_DRAW;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MATCH_DRAW;
                menuWork->growthKind = CHALLENGE_GROWTH_JOINED_AND_STARS;
            }
            challengeState->gamesPlayed++;
        }
    } else if (kind == CHALLENGE_SCENE_MINIGAME) {
        if (settings->quitFromPause != 0) {
            menuWork->eventResult = CHALLENGE_RESULT_LOSS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_MINIGAME_LOSS;
            challenge_restoreScoutFlags();
            challenge_restoreStarMissions();
            menuWork->growthKind = CHALLENGE_GROWTH_NONE;
        } else if (challengeState->minigameOpponent == 0 || challengeState->minigameOpponent == 3) {
            if (settings->minigameResultRank == 1) {
                menuWork->eventResult = CHALLENGE_RESULT_WIN;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MINIGAME_WIN;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            } else {
                menuWork->eventResult = CHALLENGE_RESULT_LOSS;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MINIGAME_LOSS;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            }
        } else {
            if (settings->minigameResultRank == 1) {
                menuWork->eventResult = CHALLENGE_RESULT_WIN;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MINIGAME_WIN;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            } else if (settings->minigameResultRank == 0) {
                menuWork->eventResult = CHALLENGE_RESULT_DRAW;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MINIGAME_DRAW;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            } else {
                menuWork->eventResult = CHALLENGE_RESULT_LOSS;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_MINIGAME_LOSS;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            }
        }
    } else if (kind == CHALLENGE_SCENE_BOWSERJR) {
        if (settings->quitFromPause != 0) {
            menuWork->eventResult = CHALLENGE_RESULT_LOSS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_BOWSERJR_LOSS;
            challenge_restoreScoutFlags();
            challenge_restoreStarMissions();
            menuWork->growthKind = CHALLENGE_GROWTH_NONE;
        } else {
            if (result == CHALLENGE_RESULT_WIN) {
                menuWork->eventResult = CHALLENGE_RESULT_WIN;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_BOWSERJR_WIN;
                menuWork->growthKind = CHALLENGE_GROWTH_JOINED_AND_STARS;
            } else if (result == CHALLENGE_RESULT_LOSS) {
                menuWork->eventResult = CHALLENGE_RESULT_LOSS;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_BOWSERJR_LOSS;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            } else if (result == CHALLENGE_RESULT_DRAW) {
                menuWork->eventResult = CHALLENGE_RESULT_DRAW;
                menuWork->resultKind = CHALLENGE_RESULT_KIND_BOWSERJR_DRAW;
                menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            }
            challengeState->gamesPlayed++;
        }
    } else {
        if (settings->quitFromPause != 0) {
            menuWork->eventResult = CHALLENGE_RESULT_LOSS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_TOY_FIELD_LOSS;
            challenge_restoreScoutFlags();
            challenge_restoreStarMissions();
            menuWork->growthKind = CHALLENGE_GROWTH_NONE;
        } else if (settings->minigameResultRank == 1) {
            menuWork->eventResult = CHALLENGE_RESULT_WIN;
            menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_TOY_FIELD_WIN;
        } else if (settings->minigameResultRank == 0) {
            menuWork->eventResult = CHALLENGE_RESULT_DRAW;
            menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_TOY_FIELD_DRAW;
        } else {
            menuWork->eventResult = CHALLENGE_RESULT_LOSS;
            menuWork->growthKind = CHALLENGE_GROWTH_STARS;
            menuWork->resultKind = CHALLENGE_RESULT_KIND_TOY_FIELD_LOSS;
        }
    }
    if (menuWork->eventResult == CHALLENGE_RESULT_LOSS || menuWork->eventResult == CHALLENGE_RESULT_DRAW) {
        challengeState->lostOrDrew = TRUE;
    }
}

// .text:0x0004B1AC size:0x124 mapped:0x8068A240
void challenge_applyBowserJrResult(void) {
    s32 delta;

    challenge_readEventResult();
    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        menuWork->coinDeltaBowserJrWin = 0;
        menuWork->coinDeltaTotal = 0;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
        if (challengeState->coins == 1) {
            delta = -1;
        } else {
            delta = -challengeState->coins / 2;
        }
        challenge_addCoins(delta);
        menuWork->coinDeltaBowserJrLoss = delta;
        menuWork->coinDeltaTotal = delta;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_DRAW) {
        menuWork->coinDeltaDraw = 0;
        menuWork->coinDeltaTotal = 0;
    }

    challenge_leftoverTeammatesJoinBowserJr();
}

// .text:0x0004AEE4 size:0x2C8 mapped:0x80689F78
void challenge_applyOpponentMinigameResult(void) {
    GameInitVariables *gs = &g_d_GameSettings;
    s32 delta;

    challenge_readEventResult();
    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        menuWork->coinDeltaMinigameWin =
            challengeMinigameWinCoins[challengeState->minigameOpponent][gs->minigameDifficulty];
        menuWork->coinDeltaMinigameScore =
            (f32)gs->minigameResults[gs->humanMinigameSlot][0] *
            challengeMinigameScoreCoins[challengeState->minigameOpponent][gs->minigameDifficulty];
        delta = menuWork->coinDeltaMinigameWin + menuWork->coinDeltaMinigameScore;
        challenge_addCoins(delta);
        menuWork->coinDeltaMinigameWinSum = delta;
        menuWork->coinDeltaTotal = delta;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
        delta = challengeMinigameLossCoins[challengeState->minigameOpponent][gs->minigameDifficulty];
        challenge_addCoins(delta);
        menuWork->coinDeltaMinigameLoss = delta;
        menuWork->coinDeltaTotal = delta;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_DRAW) {
        menuWork->coinDeltaDraw = 0;
        menuWork->coinDeltaTotal = 0;
    }

    if (challengeState->minigameLinesLeft[challengeState->minigameOpponent] > 0) {
        challengeState->minigameLinesLeft[challengeState->minigameOpponent]--;
    }
    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(challengeState->minigameOpponent)) == 0) {
            challengeState->minigameOpponentsBeatenCount++;
            challengeState->minigameOpponentsBeatenBits |= MINIGAME_OPPONENT_BIT(challengeState->minigameOpponent);
        }
    }
}

// .text:0x0004ACF8 size:0x1EC mapped:0x80689D8C
void challenge_applyToyFieldResult(void) {
    GameInitVariables *gs = &g_d_GameSettings;

    challenge_readEventResult();
    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        challenge_addCoins(gs->challengeMinigame_baseCoinsEarned);
        menuWork->coinDeltaToyFieldWin = gs->challengeMinigame_baseCoinsEarned;
        menuWork->coinDeltaTotal = gs->challengeMinigame_baseCoinsEarned;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
        challenge_addCoins(challengeToyFieldLossCoins);
        menuWork->coinDeltaToyFieldLoss = (s16)challengeToyFieldLossCoins;
        menuWork->coinDeltaTotal = (s16)challengeToyFieldLossCoins;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_DRAW) {
        menuWork->coinDeltaDraw = 0;
        menuWork->coinDeltaTotal = 0;
    }

    if (challengeState->toyFieldLinesLeft > 0) {
        challengeState->toyFieldLinesLeft--;
    }
    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        if (challengeState->toyFieldWon == 0) {
            challengeState->toyFieldWon = 1;
        }
    }
}

// .text:0x0004AB1C size:0x1DC mapped:0x80689BB0
void challenge_applyCaptainMatchResult(void) {
    s32 score[2];
    int i;

    challenge_readEventResult();
    score[1] = StatsScreenScores.scores[0].total;
    score[0] = StatsScreenScores.scores[1].total;
    if (score[1] < 0) {
        score[1] = 0;
    }
    if (score[1] > 99) {
        score[1] = 99;
    }
    if (score[0] > 99) {
        score[0] = 99;
    }

    for (i = 0; i < TEAMS_PER_GAME; i++) {
        score[i] = (score[i] == 99);
    }

    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        menuWork->coinDeltaMatchWin1 = 0;
        menuWork->coinDeltaMatchWin2 = 0;
        menuWork->coinDeltaMatchWin3 = 0;
        menuWork->coinDeltaTotal = menuWork->coinDeltaMatchWin1 +
                                   menuWork->coinDeltaMatchWin2 +
                                   menuWork->coinDeltaMatchWin3;
    } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
        menuWork->coinDeltaMatchLoss1 = 0;
        menuWork->coinDeltaMatchLoss2 = 0;
        menuWork->coinDeltaTotal = menuWork->coinDeltaMatchLoss1 +
                                   menuWork->coinDeltaMatchLoss2;
        } else if (menuWork->eventResult == CHALLENGE_RESULT_DRAW) {
        menuWork->coinDeltaDraw = 0;
        menuWork->coinDeltaTotal = 0;
    }

    if (!(challengeState->captain == CHALLENGE_CAPTAIN_BOWSER && challengeState->finalBowserMatch == 1)) {
        if ((challengeState->captainsMetBits & (1 << challengeState->opponentCaptain)) == 0) {
            challengeState->captainsMetBits |= 1 << challengeState->opponentCaptain;
        }
    }

    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        if (challengeState->captain == CHALLENGE_CAPTAIN_BOWSER && challengeState->finalBowserMatch == 1) {
            challengeState->stage++;
        } else if ((challengeState->captainsBeatenBits & (1 << challengeState->opponentCaptain)) == 0) {
            challengeState->stage++;
            challengeState->captainsBeatenBits |= 1 << challengeState->opponentCaptain;
        }
    }
    challenge_leftoverTeammatesJoinBowserJr();
}

// .text:0x0004A6E8 size:0x434 mapped:0x8068977C
void challenge_setCoinResultLines(void) {
    s32 kind = menuControlPtr->sceneMode;

    if (kind == CHALLENGE_SCENE_MATCH) {
        if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaMatchWin1;
            menuWork->resultCoinLines[1] = menuWork->coinDeltaMatchWin2;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
        } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaMatchLoss1;
            menuWork->resultCoinLines[1] = menuWork->coinDeltaMatchLoss2;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
        } else {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaDraw;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
        }
    } else if (kind == CHALLENGE_SCENE_MINIGAME) {
        if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaMinigameWin;
            menuWork->resultCoinLines[1] = menuWork->coinDeltaMinigameScore;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_RESULT_WIN);
        } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaMinigameLoss;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_RESULT_LOSS);
        } else {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaDraw;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_RESULT_LOSS);
        }
    } else if (kind == CHALLENGE_SCENE_BOWSERJR) {
        if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaBowserJrWin;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
        } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaBowserJrLoss;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
        } else {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaDraw;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
        }
    } else {
        if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaToyFieldWin;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_RESULT_WIN);
        } else if (menuWork->eventResult == CHALLENGE_RESULT_LOSS) {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaToyFieldLoss;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_RESULT_LOSS);
        } else {
            menuWork->resultCoinLines[0] = menuWork->coinDeltaDraw;
            menuWork->resultCoinLines[1] = COIN_LINE_HIDDEN;
            menuWork->resultCoinLines[2] = COIN_LINE_HIDDEN;
            menuWork->resultCoinTotal = menuWork->coinDeltaTotal;
            menuWork->playingSound = playChallengeSound(CHALLENGE_SOUND_RESULT_LOSS);
        }
    }
}

// .text:0x0004A340 size:0x3A8 mapped:0x806893D4
void challenge_fillTestMatchStats(void) {
    s32 i;
    s32 team;
    s32 other;
    s32 j;

    g_d_GameSettings.maybeHomeAway[0] = challengeState->captain;
    team = g_d_GameSettings.home_AwaySetting;
    other = team ^ 1;
    g_d_GameSettings.maybeHomeAway[1] = challengeState->mapNodes[challengeState->currentNode].captain;
    StatsScreenScores.inning = INNINGS_PER_GAME;

    StatsScreenScores.scores[0].total = 0;
    StatsScreenScores.scores[0].byInning[0] = 4;
    StatsScreenScores.scores[0].byInning[1] = 0;
    StatsScreenScores.scores[0].byInning[2] = 2;
    StatsScreenScores.scores[0].byInning[3] = 0;
    StatsScreenScores.scores[0].byInning[4] = 10;
    StatsScreenScores.scores[0].byInning[5] = 0;
    StatsScreenScores.scores[0].byInning[6] = 0;
    StatsScreenScores.scores[0].byInning[7] = 0;
    StatsScreenScores.scores[0].byInning[8] = 0;
    StatsScreenScores.scores[team].byInning[9] = 0;
    StatsScreenScores.scores[1].total = 0;
    StatsScreenScores.scores[1].byInning[0] = 0;
    StatsScreenScores.scores[1].byInning[1] = 0;
    StatsScreenScores.scores[1].byInning[2] = 0;
    StatsScreenScores.scores[1].byInning[3] = 0;
    StatsScreenScores.scores[1].byInning[4] = 0;
    StatsScreenScores.scores[1].byInning[5] = 0;
    StatsScreenScores.scores[1].byInning[6] = 0;
    StatsScreenScores.scores[1].byInning[7] = 0;
    StatsScreenScores.scores[1].byInning[8] = 0;
    StatsScreenScores.scores[1].byInning[9] = 0;
    StatsScreenScores.scores[1].byInning[10] = 0;
    StatsScreenScores.hits[team].total = 0;
    StatsScreenScores.hits[other].total = 0;
    StatsScreenScores.hits[0].total = 0;
    StatsScreenScores.hits[0].byInning[0] = 0;
    StatsScreenScores.hits[0].byInning[1] = 1;
    StatsScreenScores.hits[0].byInning[2] = 2;
    StatsScreenScores.hits[0].byInning[3] = 0;
    StatsScreenScores.hits[0].byInning[4] = 0;
    StatsScreenScores.hits[0].byInning[5] = 0;
    StatsScreenScores.hits[0].byInning[6] = 3;
    StatsScreenScores.hits[0].byInning[7] = 0;
    StatsScreenScores.hits[0].byInning[8] = 0;
    StatsScreenScores.hits[0].byInning[9] = 0;
    StatsScreenScores.hits[0].byInning[10] = 0;
    StatsScreenScores.hits[1].total = 1;
    StatsScreenScores.hits[1].byInning[0] = 0;
    StatsScreenScores.hits[1].byInning[1] = 0;
    StatsScreenScores.hits[1].byInning[2] = 3;
    StatsScreenScores.hits[1].byInning[3] = 0;
    StatsScreenScores.hits[1].byInning[4] = 0;
    StatsScreenScores.hits[1].byInning[5] = 0;
    StatsScreenScores.hits[1].byInning[6] = 0;
    StatsScreenScores.hits[1].byInning[7] = 0;
    StatsScreenScores.hits[1].byInning[8] = 12;
    StatsScreenScores.hits[1].byInning[9] = 0;
    StatsScreenScores.hits[1].byInning[10] = 0;
    StatsScreenScores.stealsAgainst[team] = 1;
    StatsScreenScores.stealsAgainst[other] = 1;

    for (i = 1; i <= StatsScreenScores.inning; i++) {
        StatsScreenScores.scores[0].total += StatsScreenScores.scores[0].byInning[i - 1];
        StatsScreenScores.scores[1].total += StatsScreenScores.scores[1].byInning[i - 1];
        StatsScreenScores.hits[0].total += StatsScreenScores.hits[0].byInning[i - 1];
        StatsScreenScores.hits[1].total += StatsScreenScores.hits[1].byInning[i - 1];
    }

    if (StatsScreenScores.scores[0].total > StatsScreenScores.scores[1].total) {
        StatsScreenScores.winnerSlot = 0;
    } else if (StatsScreenScores.scores[0].total < StatsScreenScores.scores[1].total) {
        StatsScreenScores.winnerSlot = 1;
    } else {
        StatsScreenScores.winnerSlot = WINNER_SLOT_TIE;
    }

    for (i = 0; i < 30; i++) {
        StatsScreenScores.homeRunHitters[i] = -1;
    }

    for (i = 0; i < 3; i++) {
        plateAppearanceLog[0][i].rosterID = 0;
        plateAppearanceLog[0][i].rbis = 1;
        plateAppearanceLog[0][i].result = 10;
        StatsScreenScores.homeRunHitters[i] = i;
    }

    for (i = 0; i < TEAMS_PER_GAME; i++) {
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            BatterStats_P1_P2[i][j].AtBats = (1 - i) * 12 + i * j;
            BatterStats_P1_P2[i][j].Hits = i + j;
            BatterStats_P1_P2[i][j].HR_W_RISP = j;
            BatterStats_P1_P2[i][j].RBI = j * 2;
            BatterStats_P1_P2[i][j].BasesStolen = i + 1;
            PitcherStats_P1_P2[i][j].outsAsPitcher = i * 10 + j * 3;
            PitcherStats_P1_P2[i][j].strikeouts = 2;
            PitcherStats_P1_P2[i][j].hitsAllowed = i + j + 2;
            PitcherStats_P1_P2[i][j].runsAllowed = 3;
        }
    }
}

// .text:0x0004A310 size:0x30 mapped:0x806893A4
s16 sAngDistance(s16 a, s16 b) {
    s32 d = a - b;
    s32 sign = d >> 31;
    s16 diff = (sign ^ d) - sign;
    if (diff > SANG_ANG_180) {
        diff = SANG_ANG_360 - diff;
    }
    return diff;
}

// .text:0x0004A2C4 size:0x4C mapped:0x80689358
s32 radToSAng(f32 angle) {
    if (angle < 0.0f) {
        angle = 6.2831855f + angle;
    }
    return (s32)(SANG_ANG_180 * angle / 3.1415927f);
}

// .text:0x0004A234 size:0x90 mapped:0x806892C8
s16 atan2ToSAng(f32 x, f32 y) {
    s16 angle;
    if (0.0f == x) {
        if (y >= 0.0f) {
            return SANG_ANG_90;
        }
        return SANG_ANG_270;
    }
    angle = 2048.0f * (f32)atan2(y, x) / 3.1415927f;
    if (angle < 0) {
        angle += SANG_ANG_360;
    }
    return angle;
}

// .text:0x0004A1E8 size:0x4C mapped:0x8068927C
f32 atan2Safe(f32 x, f32 y) {
    if (x == 0.0f && y == 0.0f) {
        return 0.0f;
    }
    return (f32)atan2(y, x);
}

// .text:0x0004A18C size:0x5C mapped:0x80689220
f32 wrapAngleRad(f32 angle) {
    if (angle >= 3.1415927f) {
        while (angle >= 3.1415927f) {
            angle -= 6.2831855f;
        }
    }
    if (angle < -3.1415927f) {
        while (angle < -3.1415927f) {
            angle = 6.2831855f + angle;
        }
    }
    return angle;
}

// .text:0x0004A150 size:0x3C mapped:0x806891E4
s16 wrapAngleS16(s16 angle) {
    if (angle < 0) {
        while (angle < 0) {
            angle += SANG_ANG_360;
        }
    }
    if (angle >= SANG_ANG_360) {
        while (angle >= SANG_ANG_360) {
            angle -= SANG_ANG_360;
        }
    }
    return angle;
}

// .text:0x0004A0C4 size:0x8C mapped:0x80689158
s32 glyphStrcmp(u16 *a, u16 *b) {
    for (;;) {
        u16 ca = *a;
        u16 cb;
        s32 diff;
        if ((ca & 0xC000) == 0xC000) {
            return -1;
        }
        cb = *b;
        if ((cb & 0xC000) == 0xC000) {
            return 1;
        }
        if (ca != GLYPH_STRING_END || cb != GLYPH_STRING_END) {
            if (ca == GLYPH_STRING_END) {
                return -1;
            }
            if (cb == GLYPH_STRING_END) {
                return 1;
            }
            diff = ca - cb;
            if (diff != 0) {
                return diff;
            }
            a++;
            b++;
            continue;
        }
        return 0;
    }
}

// .text:0x0004A094 size:0x30 mapped:0x80689128
u16 *glyphStrcpy(u16 *dst, u16 *src) {
    u16 *start = dst;
    while (*src != GLYPH_STRING_END) {
        *dst++ = *src++;
    }
    *dst = *src;
    return start;
}

// .text:0x0004A068 size:0x2C mapped:0x806890FC
s32 glyphStrlen(u16 *str) {
    u16 *p = str;
    while (*p != GLYPH_STRING_END) {
        p++;
    }
    return p - str;
}

// .text:0x00049F7C size:0xEC mapped:0x80689010
u16 *glyphStrInsert(u16 *str, s32 capacity, u16 ch, s32 pos) {
    s32 len = glyphStrlen(str);
    if (len < pos || ch == GLYPH_STRING_END || len + 2 > capacity) {
        return NULL;
    }
    for (; len >= pos; len--) {
        str[len + 1] = str[len];
    }
    str[pos] = ch;
    return str;
}

// .text:0x00049EFC size:0x80 mapped:0x80688F90
s32 glyphStringPixelWidth(u16 *str, u16 idx) {
    u16 c;
    s32 total = 0;
    while ((c = *str) != GLYPH_STRING_END) {
        if (c == GLYPH_FULL_SPACE) {
            total += fontGlyphWidths[idx];
        } else if (c == GLYPH_HALF_SPACE) {
            total += (u32)fontGlyphWidths[idx] >> 1;
        } else if (!(c & TEXT_CONTROL_FLAG)) {
            if (c & 0x8000) {
                total += fontGlyphWidths[idx];
            } else {
                total += (u32)fontGlyphWidths[idx] >> 1;
            }
        }
        str++;
    }
    return total;
}

// .text:0x00049E5C size:0xA0 mapped:0x80688EF0
void fn_2_49E5C(s32 p1, s32 p2, s32 p3, s32 p4, s32 p5, s32 p6, s32 p7, s32 p8, s32 p9) {
    void *tmp = _OSAllocFromHeap(0x10, 0x40);
    formatNumberGlyphs(tmp, p3, p4, p5, p6);
    fn_2_513E0(tmp, p1, p2, 0, p6, p7, p8, p9);
    if (tmp != NULL) {
        freeMemoryBlock(tmp);
    }
}

// .text:0x00049DB8 size:0xA4 mapped:0x80688E4C
void fn_2_49DB8(s32 p1, s32 p2, s32 p3, s32 p4, s32 p5, s32 p6, s32 p7, s32 p8, s32 p9, s32 p10) {
    void *tmp = _OSAllocFromHeap(0x10, 0x40);
    formatNumberGlyphs(tmp, p3, p4, p6, p7);
    fn_2_513E0(tmp, p1, p2, p5, p7, p8, p9, p10);
    if (tmp != NULL) {
        freeMemoryBlock(tmp);
    }
}

enum { NUMBER_FONTS = 15 };

enum {
    NUMBER_FULL_WIDTH = 1,
    NUMBER_PAD = 2,
    NUMBER_ZERO_PAD = 4,
    NUMBER_HEX = 8,
    NUMBER_ALT_FONT = 0x10,
    NUMBER_TWO_DECIMALS = 0x20,
    NUMBER_THREE_DECIMALS = 0x40,
    NUMBER_ONE_DECIMAL = 0x80
};

// .text:0x0004917C size:0xC3C mapped:0x80688210
u16 *formatNumberGlyphs(void *output, s32 value, s32 flags, s32 width, s32 unused) {
    char digits[12];
    char *start;
    s32 count = 0;
    s32 i;
    s32 j;
    s32 digit;
    s32 hexValue;
    s32 decimalValue;

    if (flags & NUMBER_TWO_DECIMALS) {
        flags |= NUMBER_ZERO_PAD;
        /* Both signs reserve three columns for two decimal places. */
        if (value < 0) {
            width = 3;
        } else {
            width = 3;
        }
    } else if (flags & NUMBER_THREE_DECIMALS) {
        flags |= NUMBER_ZERO_PAD;
        width = 4;
    } else if (flags & NUMBER_ONE_DECIMAL) {
        flags |= NUMBER_ZERO_PAD;
        width = 2;
    }

    if (flags & NUMBER_HEX) {
        if (value == 0) {
            digits[0] = ' ';
            digits[1] = ' ';
            digits[2] = ' ';
            digits[3] = ' ';
            digits[4] = ' ';
            digits[5] = ' ';
            digits[6] = ' ';
            digits[7] = '0';
            digits[8] = 0;
        } else {
            digits[8] = 0;
            hexValue = value;
            i = 7;
            start = &digits[7];
            while (hexValue != 0) {
                digit = hexValue % 16;
                if (digit < 10) {
                    *start = digit + '0';
                } else {
                    *start = digit + 'a' - 10;
                }
                hexValue /= 16;
                start--;
                i--;
            }
            for (; i >= 0; i--) {
                digits[i] = ' ';
            }
        }
    } else if (value == 0) {
        for (i = 0; i < 9; i++) {
            digits[i] = ' ';
        }
        digits[9] = '0';
        digits[10] = 0;
    } else {
        j = (value < -999999999) + 10;
        digits[j] = 0;
        j--;
        decimalValue = value;
        if (decimalValue < 0) {
            decimalValue *= -1;
        }
        start = &digits[j];
        while (decimalValue != 0) {
            *start = decimalValue % 10 + '0';
            decimalValue /= 10;
            j--;
            start--;
        }
        if (value < 0) {
            if ((flags & NUMBER_TWO_DECIMALS) || (flags & NUMBER_THREE_DECIMALS) || (flags & NUMBER_ONE_DECIMAL)) {
                digits[j] = ' ';
            } else {
                digits[j] = '-';
            }
            j--;
        }
        for (; j >= 0; j--) {
            digits[j] = ' ';
        }
    }

    if (!(flags & (NUMBER_PAD | NUMBER_ZERO_PAD))) {
        width = 0;
    }
    start = digits + strlen(digits) - width;
    while (start != digits && start[-1] != ' ') {
        start--;
    }

    if ((flags & NUMBER_ZERO_PAD) && (flags & NUMBER_FULL_WIDTH)) {
        numberSeparator = *menuWork->numberFonts[8];
    } else if ((flags & NUMBER_ZERO_PAD) && (flags & NUMBER_ALT_FONT)) {
        numberSeparator = *menuWork->numberFonts[14];
    } else if (flags & NUMBER_ZERO_PAD) {
        numberSeparator = *menuWork->numberFonts[13];
    } else if (flags & NUMBER_FULL_WIDTH) {
        numberSeparator = GLYPH_FULL_SPACE;
    } else {
        numberSeparator = GLYPH_HALF_SPACE;
    }
    numberSpace = (flags & NUMBER_FULL_WIDTH) + GLYPH_HALF_SPACE;

    while (*start != 0) {
        if (*start == ' ') {
            numberGlyphs[count] = numberSeparator;
        } else if (*start == '-') {
            if (flags & NUMBER_ALT_FONT) {
                numberGlyphs[count] = *menuWork->numberFonts[12];
            } else if (flags & NUMBER_FULL_WIDTH) {
                numberGlyphs[count] = *menuWork->numberFonts[11];
            } else {
                numberGlyphs[count] = *menuWork->numberFonts[12];
            }
        } else if (*start >= '0' && *start <= '9') {
            if (flags & NUMBER_ALT_FONT) {
                numberGlyphs[count] = menuWork->numberFonts[14][*start - '0'];
            } else if (flags & NUMBER_FULL_WIDTH) {
                numberGlyphs[count] = menuWork->numberFonts[8][*start - '0'];
            } else {
                numberGlyphs[count] = menuWork->numberFonts[13][*start - '0'];
            }
        } else {
            if (flags & NUMBER_ALT_FONT) {
                numberGlyphs[count] = menuWork->numberFonts[14][*start - 'a' + 12];
            } else if (flags & NUMBER_FULL_WIDTH) {
                numberGlyphs[count] = menuWork->numberFonts[6][*start - 'a'];
            } else {
                numberGlyphs[count] = menuWork->numberFonts[9][*start - 'a'];
            }
        }
        count++;
        start++;
    }
    numberGlyphs[count] = GLYPH_STRING_END;

    if (flags & NUMBER_ALT_FONT) {
        numberSeparator = menuWork->numberFonts[14][10];
    } else if (flags & NUMBER_FULL_WIDTH) {
        numberSeparator = menuWork->numberFonts[13][10];
    } else {
        numberSeparator = menuWork->numberFonts[13][10];
    }
    if (flags & NUMBER_ALT_FONT) {
        numberMinus = *menuWork->numberFonts[12];
    } else if (flags & NUMBER_FULL_WIDTH) {
        numberMinus = *menuWork->numberFonts[11];
    } else {
        numberMinus = *menuWork->numberFonts[12];
    }

    if (flags & NUMBER_TWO_DECIMALS) {
        glyphStrInsert(numberGlyphs, 16, numberSeparator, count - 2);
        if (value < 0) {
            glyphStrInsert(numberGlyphs, 16, numberMinus, count - 4);
        }
    } else if (flags & NUMBER_THREE_DECIMALS) {
        glyphStrInsert(numberGlyphs, 16, numberSeparator, count - 3);
        if (value < 0) {
            glyphStrInsert(numberGlyphs, 16, numberMinus, count - 5);
        }
    } else if (flags & NUMBER_ONE_DECIMAL) {
        glyphStrInsert(numberGlyphs, 16, numberSeparator, count - 1);
        if (value < 0) {
            glyphStrInsert(numberGlyphs, 16, numberMinus, count - 3);
        }
    }
    if (output != NULL) {
        glyphStrcpy(output, numberGlyphs);
    }
    return numberGlyphs;
}

// .text:0x0004906C size:0x110 mapped:0x80688100
void initNumberFonts(void) {
    s32 i;

    for (i = 0; i < NUMBER_FONTS; i++) {
        TextBank *bank = screenTextArray.textBanks[menuWork->textBank];
        s32 offset = i * (s32)sizeof(*bank->strings);

        menuWork->numberFonts[i] = *(u16 **)((u8 *)bank->strings + offset);
    }
}

// .text:0x00048DB4 size:0x2B8 mapped:0x80687E48
void initMenuModelLights(void) {
    GXColor color2 = { 0xFF, 0xFF, 0xFF, 0xFF };
    GXColor color1 = { 0xFF, 0xFF, 0xFF, 0xFF };
    GXColor color0 = { 0xFF, 0xFF, 0xFF, 0xFF };
    GXColor color3 = { 0xFF, 0xFF, 0xFF, 0xFF }; // The fourth light reuses color2.

    LITAlloc(&hugeAnimStruct.lights[0]);
    LITAlloc(&hugeAnimStruct.lights[1]);
    LITAlloc(&hugeAnimStruct.lights[2]);
    LITAlloc(&hugeAnimStruct.lights[3]);

    LITInitAttn(hugeAnimStruct.lights[0], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[0], 5.0f, -40.0f, -35.0f);
    LITInitDir(hugeAnimStruct.lights[0], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[0], color0);
    LITInitDir(hugeAnimStruct.lights[0], -5.0f, -40.0f, -35.0f);

    LITInitAttn(hugeAnimStruct.lights[1], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[1], -5.0f, -45.0f, -30.0f);
    LITInitDir(hugeAnimStruct.lights[1], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[1], color1);

    LITInitAttn(hugeAnimStruct.lights[2], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[2], 0.0f, -40.0f, -35.0f);
    LITInitDir(hugeAnimStruct.lights[2], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[2], color2);

    LITInitAttn(hugeAnimStruct.lights[3], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[3], 0.0f, -40.0f, -35.0f);
    LITInitDir(hugeAnimStruct.lights[3], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[3], color2);
}

// .text:0x00048D54 size:0x60 mapped:0x80687DE8
void transformMenuModelLights(void) {
    s32 i;
    for (i = 0; i < 4; i++) {
        LITXForm(hugeAnimStruct.lights[i], getCameraByMode(0)->view);
    }
}

// .text:0x00048D08 size:0x4C mapped:0x80687D9C
void menuPreview_resetTransform(void) {
    CharacterModel *player = &hugeAnimStruct.poolObjects[menuWork->previewSlot];

    player->pos.x = 0.0f;
    player->pos.y = 0.0f;
    player->pos.z = 0.0f;
    player->rotation.x = 0.0f;
    player->rotation.y = 0.0f;
    player->rotation.z = 0.0f;
}

// .text:0x00048BE0 size:0x128 mapped:0x80687C74
void menuPreview_updateFacing(void) {
    Vec pos;
    Vec delta;
    CharacterModel *player = &hugeAnimStruct.poolObjects[menuWork->previewSlot];

    memcpy(&pos, &player->pos, sizeof(Vec));
    PSVECSubtract(&pos, &menuPreviewPrevPos, &delta);
    delta.x *= -1.0f;
    delta.z *= -1.0f;
    if (0.0f != delta.x || 0.0f != delta.z) {
        previewFacing = atan2Safe(delta.z, delta.x);
    }
    memcpy(&menuPreviewPrevPos, &player->pos, sizeof(Vec));
    player->pos.x = pos.x;
    player->pos.y = pos.y;
    player->pos.z = pos.z;
    player->rotation.x = menuPreviewRotation.x;
    player->rotation.y = previewFacing;
    player->rotation.z = menuPreviewRotation.z;
}

// .text:0x00048A1C size:0x1C4 mapped:0x80687AB0
void menuPreview_moveWithStick(void) {
    Vec pos;
    Vec delta;
    CharacterModel *player = &hugeAnimStruct.poolObjects[menuWork->previewSlot];

    memcpy(&pos, &player->pos, sizeof(Vec));
    PSVECSubtract(&pos, &menuPreviewStickPrevPos, &delta);
    delta.x *= -1.0f;
    delta.z *= -1.0f;
    pos.x += g_PadInput[menuWork->activePort].stickX / 768.0f;
    pos.z += g_PadInput[menuWork->activePort].stickY / 768.0f;
    if (0.0f != delta.x || 0.0f != delta.z) {
        stickMoveFacing = atan2Safe(delta.z, delta.x);
    }
    memcpy(&menuPreviewStickPrevPos, &player->pos, sizeof(Vec));
    player->pos.x = pos.x;
    player->pos.y = pos.y;
    player->pos.z = pos.z;
    player->rotation.x = menuPreviewStickRotation.x;
    player->rotation.y = stickMoveFacing;
    player->rotation.z = menuPreviewStickRotation.z;
}

// .text:0x000489DC size:0x40 mapped:0x80687A70
void addMenuDebugGridDrawCallback(void) {
    addDrawCallback(12, &menuDebugGridCallbacks[drawBufferIndex]);
}

// .text:0x000487A0 size:0x23C mapped:0x80687834
void drawMenuDebugGrid(DrawCallbackNode* node) {
    s32 i;
    f32 f;

    GXLoadPosMtxImm(getCameraByMode(0)->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetColorUpdate(GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    for (i = -24; i < 25; i++) {
        f = i;
        GXBegin(GX_LINES, GX_VTXFMT0, 4);
        GXPosition3f32(-24.0f, 0.0f, f);
        GXColor4u8(0, 0xFF, 0, 0xC8);
        GXPosition3f32(24.0f, 0.0f, f);
        GXColor4u8(0, 0xFF, 0, 0xC8);
        GXPosition3f32(f, 0.0f, -24.0f);
        GXColor4u8(0, 0xFF, 0, 0xC8);
        GXPosition3f32(f, 0.0f, 24.0f);
        GXColor4u8(0, 0xFF, 0, 0xC8);
        GXEnd();
    }
}

static inline void resetSelectionSlots(void) {
    hugeAnimStruct.runnerCharId[0] = -1;
    hugeAnimStruct.runnerCharId[1] = -1;
    hugeAnimStruct.runnerCharId[2] = -1;
    hugeAnimStruct.runnerCharId[3] = -1;
    hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
    hugeAnimStruct.lineupLoadStep = 0;
    hugeAnimStruct.endOfGameLineup = 0;
}

// .text:0x000481F4 size:0x5AC mapped:0x80687288
void menuPreview_loadCharacterTask(void) {
    ChallengeTask *task = (ChallengeTask *)currentDrawingItem;
    E(u8, CHAR_ID) character = challengeState->captainCharID;

    switch (previewLoadState) {
    case PREVIEW_LOAD_SETUP:
        menuWork->memoryLow = (u32)g_MemoryStack.lo;
        menuWork->memoryHigh = (u32)g_MemoryStack.hi;

        initMenuModelLights();
        menuCamera_snapToPreset();
        initMenuPreviewSlots();
        hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
        previewLoadState = PREVIEW_LOAD_CHARACTER;
        break;
    case PREVIEW_LOAD_CHARACTER:
        if (loadPoolCharacter(character, task->arg) != 0) {
            menuWork->previewSlot = task->arg;
            menuPreview_resetTransform();
            previewLoadState = PREVIEW_LOAD_SETUP;
            hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
            currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
            removeCurrentDrawingItem();
        }
        break;
    }
}

// .text:0x000481B8 size:0x3C mapped:0x8068724C
void drawMenuActorTable(DrawCallbackNode* node) {
    drawActorObjectTable(hugeAnimStruct.actorTables[0], getCameraByMode(0)->view);
}

// .text:0x00047FF8 size:0x1C0 mapped:0x8068708C
void updateMenuSceneCamera(void) {
    Mtx44 proj;
    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    transformMenuModelLights();
    if (menuWork->debugCameraActive != 0) {
        if (menuWork->debugCameraKind == DEBUG_CAMERA_KIND_MAP_PLAYER) {
            if (menuWork->debugCameraToggle == 0) {
                mapActor_debugUpdatePlayer();
            } else {
                mapActor_debugUpdatePlayer();
                menuCamera_update(menuCamera.view);
            }
        } else if (menuWork->debugCameraKind == DEBUG_CAMERA_KIND_MAP_OBJECT) {
            mapObject_debugUpdate();
        } else {
            menuCamera_update(menuCamera.view);
        }
    } else {
        menuCamera_update(menuCamera.view);
    }
    memcpy(&getCameraByMode(0)->eye, &menuCamera.eye, sizeof(Vec));
    memcpy(&getCameraByMode(0)->target, &menuCamera.target, sizeof(Vec));
    getCameraByMode(0)->zoom = menuCamera.fov;
    PSMTXCopy(menuCamera.view, getCameraByMode(0)->view);
    updateCameraMatrices();
}

// .text:0x00047CFC size:0x2FC mapped:0x80686D90
static inline void updateHandAnim(MorphEffect *hand, ActorObjectEntry *model) {
    MorphTrackState *control = &hand->ctl;

    if (control != NULL) {
        control->speed = 0.5f;
    }
    if (control != NULL) {
        control->active = TRUE;
    }
    advanceMorphTrack(control);
    applyMorphTrack(model, hand->file, &hand->ctl, -1);
}

void updateMenuSceneActors(void) {
    Mtx44 proj;
    Vec scale;
    ActorObjectEntry *entry;
    CharacterModel *model;
    s32 i;
    f32 speed;
    f32 toDegrees;

    C_MTXFrustum(proj, -0.175f, 0.175f, 0.25f, -0.25f, 1.0f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    mapModels_updateActorAnims();

    toDegrees = 57.295776f;
    speed = 0.5f;
    for (i = 0; i < menuWork->actorCount; i++) {
        model = &hugeAnimStruct.poolObjects[i];
        entry = &hugeAnimStruct.actorTables[0]->entries[i];
        entry->applyControl = model->drawMode & 1;
        CTRLSetTranslation(&entry->control, model->pos.x, model->pos.y, model->pos.z);
        CTRLSetRotation(&entry->control, toDegrees * model->rotation.x, toDegrees * model->rotation.y,
                        toDegrees * model->rotation.z);

        if (menuWork->cameraUnbounded == 0) {
            memcpy(&scale, &menuActorScale, sizeof(Vec));
            if (challengeState->captain == CHALLENGE_CAPTAIN_BOWSER && i == 0) {
                PSVECScale(&scale, 0.8f, &scale);
                CTRLSetScale(&entry->control, scale.x, scale.y, scale.z);
            } else {
                CTRLSetScale(&entry->control, scale.x, scale.y, scale.z);
            }
        } else {
            memcpy(&scale, &menuActorScaleUnbounded, sizeof(Vec));
            CTRLSetScale(&entry->control, scale.x, scale.y, scale.z);
        }
        entry->speed = speed;
        entry->speedPending = TRUE;

        if (model->handItems != NULL && model->handItems->blocks[0].effect.header != NULL &&
            model->handItems->blocks[1].effect.header != NULL && model->handItems->ready) {
#if VERSION >= VERSION_JP // the demos show the first frame of the hands' animation all the time
            updateHandAnim(&model->handItems->blocks[0].effect,
                           &((ActorObjectTable *)hugeAnimStruct.handItemActors)->entries[model->handItems->blocks[0].slot]);
            updateHandAnim(&model->handItems->blocks[1].effect,
                           &((ActorObjectTable *)hugeAnimStruct.handItemActors)->entries[model->handItems->blocks[1].slot]);
#else
            applyMorphTrack(&((ActorObjectTable *)hugeAnimStruct.handItemActors)->entries[model->handItems->blocks[0].slot],
                            model->handItems->blocks[0].effect.file, &model->handItems->blocks[0].effect.ctl, -1);
            applyMorphTrack(&((ActorObjectTable *)hugeAnimStruct.handItemActors)->entries[model->handItems->blocks[1].slot],
                            model->handItems->blocks[1].effect.file, &model->handItems->blocks[1].effect.ctl, -1);
#endif
        }
    }
    updateMenuActorModels(hugeAnimStruct.actorTables[0]);
}

// .text:0x00047B24 size:0x1D8 mapped:0x80686BB8
void updateMenuActorModels(ActorObjectTable *table) {
    MtxPtr view;
    Actor *actor;
    u16 i;
    u16 k;
    Mtx mtx;
    ActorObjectEntry *entry;
    CharacterModel *model;
    u8 boneFlag;

    if (hugeAnimStructPtr->drawMode == HUGE_ANIM_DRAW_OBJECTS) {
        return;
    }
    for (i = 0; i < table->count; i++) {
        model = hugeAnimStruct.objectPtrs[i];
        if (model != NULL && model->drawMode) {
            entry = getAnimObjectActor(model);
            if (entry->actor != NULL) {
                if (entry->animPending) {
                    ACTSetAnimation(entry->actor, entry->anim, NULL, entry->seqNum, 0.0f, entry->blendTime);
                }
                if (entry->framePending) {
                    setActorAnimFrame(entry->actor, entry->frame);
                }
                if (entry->speedPending) {
                    ACTSetSpeed(entry->actor, entry->speed);
                }
                if (entry->loopAnim & 2) {
                    boneFlag = entry->loopAnim & 1;
                    ACTSetLoop(entry->actor, boneFlag);
                }
                ACTSetMirrorBoneMap(entry->actor, entry->mirrorBones);
                if (entry->applyControl) {
                    applyActorControl(entry);
                }
                for (k = 0; k < getScissorMode(); k++) {
                    view = DRAW_CAMERA(k)->view;
                    PSMTXTrans(mtx, model->pos.x, model->pos.y, model->pos.z);
                    PSMTXConcat(view, mtx, mtx);
                    actor = entry->actor;
                    // Two draw bits for each view.
                    actor->drawFlags = (actor->drawFlags & (u8)~(ACT_DRAW_VISIBILITY_MASK << (k * 3))) | ((u8)ACTGetVisibility(k, actor, (MtxPtr)mtx) << (k * 3));
                }
                entry->animPending = FALSE;
                entry->framePending = FALSE;
                entry->speedPending = FALSE;
                entry->loopAnim &= 1;
            }
        }
    }
}

// .text:0x00047AFC size:0x28 mapped:0x80686B90
void fn_2_47AFC(void) {
    s32 i;
    for (i = 0; i < 13; i++) {
    }
}

// .text:0x000478F4 size:0x208 mapped:0x80686988
void initMenuPreviewSlots(void) {
    s32 i;

    allocMenuModelData();
    allocMenuAnimBank();
    initActorArray(HUGE_ANIM_OBJECT_COUNT);
    allocHandItemSets(4);
    hugeAnimStruct.handItemActors = initHandItemActorBuffers();
    for (i = 0; i < 4; i++) {
        hugeAnimStruct.poolObjects[i].actorSlot = i;
        hugeAnimStruct.objectPtrs[i] = NULL;
        hugeAnimStruct.slotOwner[i] = -1;
        hugeAnimStruct.poolObjects[i].player = -1;
    }
    for (i = 0; i < 9; i++) {
        hugeAnimStruct.lineupBankCharId[i] = -1;
    }
    resetSelectionSlots();
}

// .text:0x000477C0 size:0x134 mapped:0x80686854
void allocMenuModelData(void) {
    u32 maxSize = 0;
    u32 size;
    s32 index;
    s32 i;
    u8 *pool;
    u8 *next;

    /* Retail advances 19 descriptors per character, past the end of the local descriptor list. */
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        index = i * CAPTAIN_SELECT_MODEL_FILES_PER_CHARACTER;
        size = CharacterCaptainSelectModelFiles_challengeCommon[index].flagsAndSize & 0x0FFFFFFF;
        if (maxSize < size) {
            maxSize = size;
        }
    }
    maxSize = OSRoundUp32B(maxSize);
    pool = _OSAllocFromHeap(0x20, maxSize * 4);
    hugeAnimStruct.modelData = pool;
    next = pool;
    for (i = 0; i < 4; i++) {
        hugeAnimStruct.poolObjects[i].modelData = next;
        next += maxSize;
    }
}

// .text:0x0004777C size:0x44 mapped:0x80686810
void freeMenuModelData(void) {
    void *obj = hugeAnimStruct.modelData;
    if (obj != NULL) {
        freeMemoryBlock(obj);
        hugeAnimStruct.modelData = NULL;
    }
}

// .text:0x00047540 size:0x23C mapped:0x806865D4
void allocMenuAnimBank(void) {
    u32 max2;
    u32 max1;
    u32 max3;
    u32 max0;
    s32 i;
    u32 size;
    u8 *buf;

    max1 = 0;
    max0 = 0;
    max3 = 0;
    max2 = 0;

    for (i = 0; i < 4; i++) {
        size = CharacterCaptainSelectModelFiles_challengeCommon[i * CAPTAIN_SELECT_MODEL_FILES_PER_CHARACTER + 4].flagsAndSize & 0x0FFFFFFF;
        if (max2 < size) {
            max2 = size;
        }
        size = CharacterCaptainSelectModelFiles_challengeCommon[i * CAPTAIN_SELECT_MODEL_FILES_PER_CHARACTER + 3].flagsAndSize & 0x0FFFFFFF;
        if (max1 < size) {
            max1 = size;
        }
        size = CharacterCaptainSelectModelFiles_challengeCommon[i * CAPTAIN_SELECT_MODEL_FILES_PER_CHARACTER + 5].flagsAndSize & 0x0FFFFFFF;
        if (max3 < size) {
            max3 = size;
        }
        size = CharacterCaptainSelectModelFiles_challengeCommon[i * CAPTAIN_SELECT_MODEL_FILES_PER_CHARACTER + 2].flagsAndSize & 0x0FFFFFFF;
        if (max0 < size) {
            max0 = size;
        }
    }

    hugeAnimStruct._2C94[1] = max2 = OSRoundUp32B(max2);
    hugeAnimStruct._2C94[0] = max1 = OSRoundUp32B(max1);
    hugeAnimStruct._2C94[2] = max3 = OSRoundUp32B(max3);
    hugeAnimStruct._2C90 = max0 = OSRoundUp32B(max0);
    buf = _OSAllocFromHeap(0x20, (max2 + max1 + max3 + max0) * 4);
    hugeAnimStruct.animBank = buf;
    for (i = 0; i < 4; i++) {
        hugeAnimStruct.slotAnimBanks[i * 5] = (s32)buf;
        buf += max2;
        hugeAnimStruct.slotAnimBanks[i * 5 + 1] = (s32)buf;
        buf += max1;
        hugeAnimStruct.slotAnimBanks[i * 5 + 2] = (s32)buf;
        buf += max3;
        hugeAnimStruct.slotAnimBanks[i * 5 + 3] = (s32)buf;
        buf += max0;
        hugeAnimStruct.poolObjects[i].banks[0] = 0;
        hugeAnimStruct.poolObjects[i].banks[3] = 0;
        hugeAnimStruct.poolObjects[i].banks[4] = 0;
        hugeAnimStruct.poolObjects[i].banks[1] = 0;
        hugeAnimStruct.poolObjects[i].banks[2] = 0;
    }
}

// .text:0x000474FC size:0x44 mapped:0x80686590
void freeMenuAnimBank(void) {
    void *obj = hugeAnimStruct.animBank;
    if (obj != NULL) {
        freeMemoryBlock(obj);
        hugeAnimStruct.animBank = NULL;
    }
}

// .text:0x000474F8 size:0x4 mapped:0x8068658C
void fn_2_474F8(void) {
    return;
}

enum {
    CURSOR_WRAP = 1,
    PAGE_WRAP = 2,
    PAGE_ALLOW_PARTIAL = 4,
    PAGE_LOCKED = 8,
    CURSOR_SILENT = 0x10
};

// .text:0x000472C4 size:0x234 mapped:0x80686358
void menuList_movePage(s16 *cursor, s16 *page, s16 count, s16 pageSize, s16 flags) {
    s16 lastPage;
    s16 lastPageSize;
    s16 step;
    int offset;

    if (count == 0) {
        return;
    }
    if ((pageSize == 0) | (count < pageSize)) {
        pageSize = count;
    }
    if (count % pageSize != 0) {
        lastPageSize = count % pageSize;
    } else {
        lastPageSize = pageSize;
    }
    if (flags & PAGE_ALLOW_PARTIAL) {
        lastPage = count - lastPageSize;
    } else {
        lastPage = count - pageSize;
    }
    switch (g_PadInput[menuWork->activePort].rep) {
    case PAD_TRIGGER_R:
    case PAD_BUTTON_DOWN:
        if (!(flags & PAGE_LOCKED) && page != NULL && count > pageSize) {
            step = pageSize - *page % pageSize;
            offset = *page;
            if (offset == lastPage) {
                if (flags & PAGE_WRAP) {
                    *page = 0;
                } else {
                    *page = lastPage;
                    return;
                }
            } else {
                offset = (s16)(offset + step);
                *page = offset;
                if (offset > lastPage) {
                    *page = lastPage;
                }
            }
            *cursor = 0;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        }
        break;
    case PAD_TRIGGER_L:
    case PAD_BUTTON_UP:
        if (!(flags & PAGE_LOCKED) && page != NULL && count > pageSize) {
            step = *page % pageSize;
            if (step == 0) {
                step = pageSize;
            }
            if (*page <= 0) {
                if (flags & PAGE_WRAP) {
                    *page = lastPage;
                    *cursor = 0;
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                }
            } else {
                *page -= step;
                *cursor = 0;
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            }
        }
        break;
    }
}

// .text:0x00046D94 size:0x530 mapped:0x80685E28
void menuList_moveCursor(s16 *cursor, s16 *page, s16 count, s16 pageSize, u32 flags) {
    s16 lastPage;
    s16 lastPageSize;
    s16 step;

    if (count == 0) {
        return;
    }
    if ((pageSize == 0) | (count < pageSize)) {
        pageSize = count;
    }
    if (count % pageSize != 0) {
        lastPageSize = count % pageSize;
    } else {
        lastPageSize = pageSize;
    }
    if (flags & PAGE_ALLOW_PARTIAL) {
        lastPage = count - lastPageSize;
    } else {
        lastPage = count - pageSize;
    }
    switch (g_PadInput[menuWork->activePort].rep) {
    case PAD_BUTTON_UP:
        if (page != NULL) {
            if (--*cursor < 0) {
                if (*page != 0) {
                    (*page)--;
                    if (!(flags & CURSOR_SILENT)) {
                        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                    }
                } else if (flags & CURSOR_WRAP) {
                    if (flags & PAGE_ALLOW_PARTIAL) {
                        *cursor = lastPageSize - 1;
                    } else {
                        *cursor = pageSize - 1;
                    }
                    *page = lastPage;
                    if (!(flags & CURSOR_SILENT)) {
                        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                    }
                    break;
                }
                (*cursor)++;
            } else if (!(flags & CURSOR_SILENT)) {
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        } else {
            if (--*cursor < 0) {
                if (flags & CURSOR_WRAP) {
                    *cursor = count - 1;
                    if (!(flags & CURSOR_SILENT)) {
                        sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                    }
                } else {
                    (*cursor)++;
                }
            } else if (!(flags & CURSOR_SILENT)) {
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        }
        break;
    case PAD_BUTTON_DOWN:
        if (page != NULL) {
            if (*cursor + *page >= count - 1) {
                if (*page < lastPage) {
                    (*page)++;
                    (*cursor)--;
                } else if (flags & CURSOR_WRAP) {
                    *cursor = 0;
                    *page = 0;
                } else {
                    break;
                }
                if (!(flags & CURSOR_SILENT)) {
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                }
            } else if (*cursor >= pageSize - 1) {
                if (*page < lastPage) {
                    (*page)++;
                } else if (flags & CURSOR_WRAP) {
                    *cursor = 0;
                    *page = 0;
                } else {
                    break;
                }
                if (!(flags & CURSOR_SILENT)) {
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                }
            } else {
                (*cursor)++;
                if (!(flags & CURSOR_SILENT)) {
                    sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
                }
            }
        } else {
            if (++*cursor >= count) {
                if (flags & CURSOR_WRAP) {
                    *cursor = 0;
                } else {
                    (*cursor)--;
                    break;
                }
            }
            if (!(flags & CURSOR_SILENT)) {
                sndFXStartEx(MENU_SFX_CURSOR, menuFxVolumes[0], SOUND_PAN_CENTER, 0);
            }
        }
        break;
    case PAD_TRIGGER_R:
        if (!(flags & PAGE_LOCKED) && page != NULL && count > pageSize) {
            int offset = *page;

            step = pageSize - offset % pageSize;
            if (offset == lastPage) {
                if (flags & PAGE_WRAP) {
                    *page = 0;
                } else {
                    *page = lastPage;
                    return;
                }
            } else {
                offset = (s16)(offset + step);
                *page = offset;
                if (offset > lastPage) {
                    *page = lastPage;
                }
            }
            *cursor = 0;
            if (!(flags & CURSOR_SILENT)) {
                sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
            }
        }
        break;
    case PAD_TRIGGER_L:
        if (!(flags & PAGE_LOCKED) && page != NULL && count > pageSize) {
            step = *page % pageSize;
            if (step == 0) {
                step = pageSize;
            }
            if (*page <= 0) {
                if (flags & PAGE_WRAP) {
                    *page = lastPage;
                    *cursor = 0;
                    if (!(flags & CURSOR_SILENT)) {
                        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                    }
                }
            } else {
                *page -= step;
                *cursor = 0;
                if (!(flags & CURSOR_SILENT)) {
                    sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
                }
            }
        }
        break;
    }
}

// .text:0x00046D34 size:0x60 mapped:0x80685DC8
void challenge_addCoins(s32 delta) {
    challengeState->previousCoins = challengeState->coins;
    challengeState->coins += delta;
    if (challengeState->coins > CHALLENGE_MAX_COINS) {
        challengeState->coins = CHALLENGE_MAX_COINS;
    }
    if (challengeState->coins < 0) {
        challengeState->coins = 0;
    }
}

// .text:0x00046D00 size:0x34 mapped:0x80685D94
BOOL challenge_isBowserCampaignComplete(void) {
    if (challengeState->captain == CHALLENGE_CAPTAIN_BOWSER && challengeState->stage >= 6) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x00046C88 size:0x78 mapped:0x80685D1C
void challengeMap_spawnActorBurst(s32 actor, s32 unused) {
    Vec v;
    mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
    mapActor_getPos(actor, &v);
    PSVECScale(&v, 2.0f, &v);
    challengeParticleBurst->texture = effectTexture;
    spawnParticleRing(&v, challengeParticleBurst);
}

// .text:0x00046C2C size:0x5C mapped:0x80685CC0
void challenge_spawnParticleBurst(s32 unused, Vec *pos) {
    Vec v;
    v.x = pos->x;
    v.y = pos->y;
    v.z = pos->z;
    challengeParticleBurst->texture = effectTexture;
    spawnParticleRing(&v, challengeParticleBurst);
}

// .text:0x00046C24 size:0x8 mapped:0x80685CB8
BOOL fn_2_46C24(void) {
    return FALSE;
}

// .text:0x00046ADC size:0x148 mapped:0x80685B70
void challenge_initCharacterTrackers(void) {
    s32 i;
    s32 k;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        ScoutFlagTable *table = &scoutFlagTables[i];
        c->scoutFlagPointer = table;
        c->challengeCaptain = c->scoutFlagPointer->challengeCaptain;
        c->variantClassification = c->scoutFlagPointer->variantClassification;
        c->savedScoutFlagsAchieved = 0;
        c->scoutFlagsAchieved = 0;
        c->minigamesWonBits = 0;
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++) {
            c->inGameMissionTracker[k].starMissionStatus =
                c->saveFileMissionTracker[k].starMissionStatus = STAR_MISSION_TRACKING_NOT_COMPLETED;
            c->inGameMissionTracker[k].shownOnPauseMenu =
                c->saveFileMissionTracker[k].shownOnPauseMenu = FALSE;
        }
        if ((s8)c->challengeCaptain == challengeState->captain &&
            (s8)c->variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT) {
            c->recruitmentStatus = CHALLENGE_RECRUITMENT_CD_RECRUITED;
        } else {
            c->recruitmentStatus = CHALLENGE_RECRUITMENT_CD_NOT_RECRUITED;
        }
    }
}

// .text:0x000468DC size:0x200 mapped:0x80685970
void challenge_linkScoutFlagTables(void) {
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        ScoutFlagTable *table = &scoutFlagTables[i];
        c->scoutFlagPointer = table;
        c->challengeCaptain = c->scoutFlagPointer->challengeCaptain;
        c->variantClassification = c->scoutFlagPointer->variantClassification;
    }
}

// .text:0x000467FC size:0xE0 mapped:0x80685890
void challenge_resetRecruits(void) {
    ChallengeTrackingStruct *c;
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        c = &challengeState->characters[i];
        if ((s8)c->challengeCaptain == challengeState->captain &&
            (s8)c->variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT) {
            c->recruitmentStatus = CHALLENGE_RECRUITMENT_CD_RECRUITED;
        } else {
            c->recruitmentStatus = CHALLENGE_RECRUITMENT_CD_NOT_RECRUITED;
        }
    }
}

// .text:0x000466AC size:0x150 mapped:0x80685740
void challenge_initShownMissions(void) {
    int i;
    s32 k;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++) {
            u8 row = characterStaticIndexes[i].requirementRow;
            s32 requirementType = starMissionRequirementsTable[row][k].type;
            StarMissionDisplayRule *rule = &starMissionDisplayRules[row][k];
            s32 mode = rule->mode;
            s32 minStars = rule->minStars;
            s32 minScoutRow = rule->minScoutRow;
            starMissionTrackingPair *pair = &c->inGameMissionTracker[k];

            if (mode == STAR_MISSION_SHOW_ALWAYS) {
                pair->shownOnPauseMenu = TRUE;
            }
            if (mode == STAR_MISSION_SHOW_STAR_COUNT) {
                if (countStarMissionsCompleted(i) >= minStars && challengeState->difficulty >= minScoutRow) {
                    pair->shownOnPauseMenu = TRUE;
                } else {
                    pair->shownOnPauseMenu = FALSE;
                }
            }
            if (mode == STAR_MISSION_SHOW_CAPTAIN) {
                if (challengeState->captain == minStars && challengeState->difficulty >= minScoutRow) {
                    pair->shownOnPauseMenu = TRUE;
                }
            }
            if (requirementType != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(pair->starMissionStatus)) {
                pair->shownOnPauseMenu = TRUE;
            }
        }
    }
}

// .text:0x0004668C size:0x20 mapped:0x80685720
void challenge_setRecruited(s32 charID) {
    ChallengeTrackingStruct *c = &challengeState->characters[charID];
    c->recruitmentStatus = CHALLENGE_RECRUITMENT_CD_RECRUITED;
}

// .text:0x00046418 size:0x274 mapped:0x806854AC
void challenge_restoreCarryOver(void) {
    s32 i;
    memcpy(challengeState, &challengeState->carriedCharacters,
           sizeof(challengeState->characters));
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        challengeState->characters[i].savedScoutFlagsAchieved = 0;
        challengeState->characters[i].scoutFlagsAchieved = 0;
        challengeState->characters[i].minigamesWonBits = 0;
        challengeState->characters[i].recruitmentStatus = CHALLENGE_RECRUITMENT_CD_NOT_RECRUITED;
    }
    challengeState->secretMapUsed = challengeState->carriedSecretMapUsed;
}

// .text:0x000460F8 size:0x320 mapped:0x8068518C
void challenge_saveCarryOver(void) {
    s32 i;
    s32 k;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        challengeState->characters[i].savedScoutFlagsAchieved = 0;
        challengeState->characters[i].scoutFlagsAchieved = 0;
        challengeState->characters[i].minigamesWonBits = 0;
        challengeState->characters[i].recruitmentStatus = CHALLENGE_RECRUITMENT_CD_NOT_RECRUITED;
    }
    memcpy(&challengeState->carriedCharacters, challengeState,
           sizeof(challengeState->characters));
    challengeState->carriedSecretMapUsed = challengeState->secretMapUsed;
    for (k = 0; k < (s32)sizeof(challengeState->itemOwned); k++) {
        if (challengeState->carriedItems[k] == 0) {
            challengeState->carriedItems[k] = challengeState->itemOwned[k];
        }
    }
}

// .text:0x000460F4 size:0x4 mapped:0x80685188
void fn_2_460F4(void) {
    return;
}

// .text:0x000460F0 size:0x4 mapped:0x80685184
void fn_2_460F0(void) {
    return;
}

// .text:0x000460EC size:0x4 mapped:0x80685180
void fn_2_460EC(s32 team) {
    return;
}

// .text:0x00045FDC size:0x110 mapped:0x80685070
void challenge_backupScoutFlags(void) {
    ChallengeTrackingStruct *c;
    s32 i;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        c = &challengeState->characters[i];
        c->savedScoutFlagsAchieved = c->scoutFlagsAchieved;
    }
}

// .text:0x00045E48 size:0x194 mapped:0x80684EDC
void challenge_backupStarMissions(void) {
    s32 k;
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++) {
            c->saveFileMissionTracker[k].starMissionStatus = c->inGameMissionTracker[k].starMissionStatus;
            c->saveFileMissionTracker[k].shownOnPauseMenu = c->inGameMissionTracker[k].shownOnPauseMenu;
        }
    }
}

// .text:0x00045D38 size:0x110 mapped:0x80684DCC
void challenge_restoreScoutFlags(void) {
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        c->scoutFlagsAchieved = c->savedScoutFlagsAchieved;
    }
}

// .text:0x00045BA4 size:0x194 mapped:0x80684C38
void challenge_restoreStarMissions(void) {
    s32 k;
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++) {
            c->inGameMissionTracker[k].starMissionStatus = c->saveFileMissionTracker[k].starMissionStatus;
            c->inGameMissionTracker[k].shownOnPauseMenu = c->saveFileMissionTracker[k].shownOnPauseMenu;
        }
    }
}

// .text:0x00045A84 size:0x120 mapped:0x80684B18
BOOL challenge_findNewlyEarnedStars(void) {
    s32 i;
    s32 k;
    BOOL found = FALSE;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++) {
            if (!STAR_MISSION_IS_COMPLETED(c->saveFileMissionTracker[k].starMissionStatus) &&
                STAR_MISSION_IS_COMPLETED(c->inGameMissionTracker[k].starMissionStatus)) {
                found = TRUE;
                challengeState->starEarned[i] = TRUE;
            }
        }
    }
    return found == TRUE;
}

// .text:0x00045978 size:0x10C mapped:0x80684A0C
void challenge_commitCharacterProgress(void) {
    s32 i;
    s32 k;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        ChallengeTrackingStruct *c = &challengeState->characters[i];
        c->savedScoutFlagsAchieved = c->scoutFlagsAchieved;
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++) {
            c->saveFileMissionTracker[k].starMissionStatus = c->inGameMissionTracker[k].starMissionStatus;
            c->saveFileMissionTracker[k].shownOnPauseMenu = c->inGameMissionTracker[k].shownOnPauseMenu;
        }
        challengeState->recruitedChar[i] = FALSE;
        challengeState->newSuperstar[i] = FALSE;
        challengeState->starEarned[i] = FALSE;
    }
}

// .text:0x00045938 size:0x40 mapped:0x806849CC
BOOL challenge_isMapCaptainUnrecruited(s32 node) {
    ChallengeState *state = challengeState;
    u8 captain = state->mapNodes[node].captain;
    ChallengeTrackingStruct *c = &state->characters[challengeCaptainCharIDs[captain]];
    return (s8)c->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_NOT_RECRUITED;
}

// .text:0x00045810 size:0x128 mapped:0x806848A4
void challenge_clearSuperstars(void) {
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        challengeState->charIsSuperstar[i] = FALSE;
    }
}

static inline s32 countCharacterMissions(s32 charID) {
    CharStaticIndex *entry = &characterStaticIndexes[charID];
    if (entry->hasOwnStarMissions == TRUE) {
        u8 row = entry->requirementRow;
        StarMissionRequirement *req = starMissionRequirementsTable[row];
        s32 count = 0;
        s32 k;
        for (k = 0; k < STAR_MISSIONS_PER_CHARACTER; k++, req++) {
            if (req->type != STAR_MISSION_TYPE_NONE) {
                count++;
            }
        }
        entry->requirementRow = row;
        return count;
    }
    return 0;
}

// .text:0x000454E8 size:0x328 mapped:0x8068457C
void challenge_updateSuperstars(void) {
    s32 i;
    s32 n;
    challenge_clearSuperstars();
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        s32 earned = countStarMissionsCompleted(i);
        s32 count = countCharacterMissions(i);
        if (earned == count && count != 0) {
            challengeState->charIsSuperstar[i] = TRUE;
            for (n = 0; n < NUM_CHOOSABLE_CHARACTERS; n++) {
                CharStaticIndex *entry = &characterStaticIndexes[n];
                if (entry->trackerIdx == i) {
                    challengeState->charIsSuperstar[n] = TRUE;
                }
            }
        }
    }
}

// .text:0x00045354 size:0x194 mapped:0x806843E8
void challenge_listNewSuperstars(void) {
    s32 i;
    menuWork->newSuperstarCount = 0;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        menuWork->newSuperstars[i] = CHAR_ID_NONE;
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if ((s8)challengeState->newSuperstar[i] == TRUE) {
            menuWork->newSuperstars[menuWork->newSuperstarCount] = i;
            menuWork->newSuperstarCount++;
        }
    }
}

// .text:0x00045204 size:0x150 mapped:0x80684298
void challenge_findNewSuperstars(void) {
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        s32 earned = countStarMissionsCompleted(i);
        s32 count = countCharacterMissions(i);
        if (earned == count && count != 0 && !challengeState->charIsSuperstar[i]) {
            challengeState->newSuperstar[i] = TRUE;
        }
    }
}

// .text:0x000450E4 size:0x120 mapped:0x80684178
void challenge_applyNewSuperstars(void) {
    s32 charID;
    s32 i;
    s32 n;
    for (i = 0; i < menuWork->newSuperstarCount; i++) {
        charID = menuWork->newSuperstars[i];
        challengeState->charIsSuperstar[charID] = TRUE;
        for (n = 0; n < NUM_CHOOSABLE_CHARACTERS; n++) {
            s32 base = characterStaticIndexes[n].trackerIdx;
            if (base == charID) {
                challengeState->charIsSuperstar[n] = TRUE;
            }
        }
    }
}

// .text:0x00044F64 size:0x180 mapped:0x80683FF8
void challenge_unlockSuperstars(void) {
    s32 i;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        superstarFlagsPtr->starUnlocked[i] |= challengeState->charIsSuperstar[i];
    }
}

// .text:0x00044F34 size:0x30 mapped:0x80683FC8
BOOL challenge_isPrimaryVariant(s32 charID) {
    ChallengeTrackingStruct *c = &challengeState->characters[charID];
    return c->variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT;
}

// .text:0x00044F14 size:0x20 mapped:0x80683FA8
s32 challenge_getVariantClass(s32 charID) {
    ChallengeTrackingStruct *c = &challengeState->characters[charID];
    return c->variantClassification;
}

// Number of saved lineup slots whose charID equals the argument.
static inline s32 savedLineupCountOf(s32 charID) {
    s32 count = 0;
    s32 k;
    for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
        if (challengeState->savedLineup[k].charID == charID) {
            count++;
        }
    }
    return count;
}

#define STAR_SCRATCH_SENTINEL 0x2710
// The slot of endingLargeCharacters that Petey always takes.
#define ENDING_PETEY_SLOT 2

int countCharacterStarMissions(int charIdx) {
    CharStaticIndex *cs = &characterStaticIndexes[charIdx];
    if (cs->hasOwnStarMissions == TRUE) {
        u8 row;
        u8 *rowPtr = &cs->requirementRow;
        StarMissionRequirement *req;
        s32 count = 0;
        s32 j;

        row = *rowPtr;
        req = starMissionRequirementsTable[row];
        for (j = 0; j < STAR_MISSIONS_PER_CHARACTER; j++, req++) {
            if (req->type != STAR_MISSION_TYPE_NONE) {
                count++;
            }
        }
        *rowPtr = row; /* the original writes the row back unchanged */
        return count;
    }
    return 0;
}

void challenge_buildEndingTeamLists(void) {
    s16 charID;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 n;
    s32 appended;
    ChallengeTrackingStruct *character;

    // endingRecruits: every candidate character, STAR_SCRATCH_SENTINEL for an empty slot.
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        menuWork->endingRecruits[i] = STAR_SCRATCH_SENTINEL;
    }
    for (i = 0; i < ENDING_TEAM_SLOT_COUNT; i++) {
        menuWork->endingFlyers[i] = CHAR_ID_NONE;
        menuWork->endingLargeCharacters[i] = CHAR_ID_NONE;
    }
    // Recruited characters other than the captain's character.
    n = challenge_countRecruitedCharacters();
    k = 0;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        character = &challengeState->characters[i];
        if ((s32)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED &&
            i != challengeCaptainCharIDs[challengeState->captain]) {
            menuWork->endingRecruits[k] = i;
            k++;
        }
    }
    // Saved lineup characters that are secondary variants, while there is room.
    appended = 0;
    for (j = 0; j < (s32)ARRAY_COUNT(challengeState->savedLineup); j++) {
        if (n + appended < 0x20) {
            charID = challengeState->savedLineup[j].charID;
            character = &challengeState->characters[charID];
            if (character->variantClassification == CHARACTER_VARIANT_CLASSIFICATION_SECONDARY_VARIANT) {
                menuWork->endingRecruits[k] = charID;
                k++;
                appended++;
            }
        }
    }
    // The largest characters (CHARACTER_SIZE_CLASS_LARGEST) move to endingLargeCharacters.
    m = 0;
    for (i = 0; i < k; i++) {
        if (menuWork->endingRecruits[i] != STAR_SCRATCH_SENTINEL && (s32)challengeState->characters[menuWork->endingRecruits[i]].scoutFlagPointer->sizeClass == CHARACTER_SIZE_CLASS_LARGEST) {
            menuWork->endingLargeCharacters[m] = menuWork->endingRecruits[i];
            m++;
            menuWork->endingRecruits[i] = STAR_SCRATCH_SENTINEL;
        }
    }
    // With at least 10 recruits, the flying characters move to endingFlyers.
    if (n >= 10) {
        m = 0;
        for (i = 0; i < k; i++) {
            if (menuWork->endingRecruits[i] != STAR_SCRATCH_SENTINEL && (s32)challengeState->characters[menuWork->endingRecruits[i]].scoutFlagPointer->flies == 1) {
                menuWork->endingFlyers[m] = menuWork->endingRecruits[i];
                m++;
                menuWork->endingRecruits[i] = STAR_SCRATCH_SENTINEL;
            }
        }
    }
    // Sort pairs (sizeClass, charID); slot 0 is the insertion sort's scratch slot.
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS + 1; i++) {
        menuWork->sortEntries[i].key = STAR_SCRATCH_SENTINEL;
        menuWork->sortEntries[i].value = STAR_SCRATCH_SENTINEL;
    }
    for (i = 0; i < k + 1; i++) {
        if (menuWork->endingRecruits[i] != STAR_SCRATCH_SENTINEL) {
            menuWork->sortEntries[i + 1].key = (s8)challengeState->characters[menuWork->endingRecruits[i]].scoutFlagPointer->sizeClass;
            menuWork->sortEntries[i + 1].value = menuWork->endingRecruits[i];
        } else {
            menuWork->sortEntries[i + 1].key = STAR_SCRATCH_SENTINEL;
            menuWork->sortEntries[i + 1].value = STAR_SCRATCH_SENTINEL;
        }
    }
    sortEntriesByKey(menuWork->sortEntries);
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        menuWork->endingRecruits[i] = CHAR_ID_NONE;
    }
    // endingRecruits = the sorted characters.
    k = 0;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (menuWork->sortEntries[i + 1].value != STAR_SCRATCH_SENTINEL) {
            menuWork->endingRecruits[k] = menuWork->sortEntries[i + 1].value;
            k++;
        }
    }
    // Petey always takes ENDING_PETEY_SLOT of endingLargeCharacters.
    for (i = 0; i < ENDING_TEAM_SLOT_COUNT; i++) {
        if (menuWork->endingLargeCharacters[i] == CHAR_ID_PETEY) {
            s16 tmp = menuWork->endingLargeCharacters[ENDING_PETEY_SLOT];
            menuWork->endingLargeCharacters[ENDING_PETEY_SLOT] = menuWork->endingLargeCharacters[i];
            menuWork->endingLargeCharacters[i] = tmp;
        }
    }
}

void sortEntriesByKey(SortEntry *entries) {
    s32 i;
    for (i = 1; i <= NUM_CHOOSABLE_CHARACTERS; i++) {
        SortEntry tmp = entries[i];
        s32 j = i - 1;
        entries[0] = tmp;
        while (tmp.key < entries[j].key) {
            entries[j + 1] = entries[j];
            j--;
        }
        entries[j + 1] = tmp;
    }
}

BOOL challenge_lineupHasFiveToads(void) {
    s32 count = 0;
    s32 k;
    for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
        s32 id = challengeState->savedLineup[k].charID;
        if (id == CHAR_ID_TOAD_RED || (u32)(id - CHAR_ID_TOAD_BLUE) <= CHAR_ID_TOAD_GREEN - CHAR_ID_TOAD_BLUE || id == CHAR_ID_TOAD_PURPLE) {
            count++;
        }
    }
    return (count >= 5) ? TRUE : FALSE;
}

BOOL challenge_lineupHasMarioAndLuigi(void) {
    s32 k;
    s32 count = 0;

    for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
        s32 id = challengeState->savedLineup[k].charID;
        if (id == CHAR_ID_MARIO || id == CHAR_ID_LUIGI) {
            count++;
        }
    }
    return (count == 2) ? TRUE : FALSE;
}

BOOL challenge_isInSavedLineup(int charID) {
    return (savedLineupCountOf(charID) != 0) ? TRUE : FALSE;
}

void challenge_checkPlayedWithoutKoopaGreen(void) {
    s32 count = 0;
    s32 k;
    for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
        if (challengeState->savedLineup[k].charID == CHAR_ID_KOOPA_GREEN) {
            count++;
        }
    }
    if (count == 0) {
        challengeState->playedWithoutKoopaGreen = 1;
    }
}

void challenge_checkStarItemMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s16, STAR_MISSION_TYPE) type;
    s16 entry;
    s16 minLevel;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    entry = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].target;
                    minLevel = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    if (type != STAR_MISSION_TYPE_NONE &&
                        character->inGameMissionTracker[mission].starMissionStatus == STAR_MISSION_TRACKING_NOT_COMPLETED &&
                        type == STAR_MISSION_TYPE_GET_STAR_ITEM && challengeState->itemOwned[entry] == TRUE &&
                        challengeState->difficulty >= minLevel) {
                        character->inGameMissionTracker[mission].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_SAVED;
                    }
                }
            }
        }
    }
}

void challenge_checkShopPurchaseMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s16, STAR_MISSION_TYPE) type;
    s16 minLevel;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    minLevel = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    if (type != STAR_MISSION_TYPE_NONE &&
                        character->inGameMissionTracker[mission].starMissionStatus == STAR_MISSION_TRACKING_NOT_COMPLETED &&
                        type == STAR_MISSION_TYPE_SHOP_PURCHASE && menuWork->boughtShopItem == TRUE &&
                        challengeState->difficulty >= minLevel) {
                        character->inGameMissionTracker[mission].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_SAVED;
                    }
                }
            }
        }
    }
    menuWork->boughtShopItem = FALSE;
}

void challenge_checkClearMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s32, STAR_MISSION_TYPE) type;
    s32 target;
    E(s32, CHALLENGE_CAPTAIN) requiredCaptain;
    s32 minLevel;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    target = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].target;
                    requiredCaptain = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].flags;
                    minLevel = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    if (type == STAR_MISSION_TYPE_NONE ||
                        character->inGameMissionTracker[mission].starMissionStatus != STAR_MISSION_TRACKING_NOT_COMPLETED) {
                        continue;
                    }
                    switch (type) {
                    case STAR_MISSION_TYPE_CLEAR_WITH_CAPTAIN:
                        if (challengeState->captain == requiredCaptain && challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_CHALLENGE:
                        if (challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_CHALLENGE_2:
                        if (challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_ALWAYS_USE_KOOPA_GREEN:
                        if ((s8)challengeState->playedWithoutKoopaGreen == 0) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_WITH_FIVE_TOADS:
                        if (challenge_lineupHasFiveToads() == TRUE && challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_WITHOUT_LOSS:
                        if (challengeState->captain == target && (s8)challengeState->lostOrDrew == 0 &&
                            challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_WITH_MARIO_AND_LUIGI:
                        if (challenge_lineupHasMarioAndLuigi() == TRUE && challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_IN_LINEUP:
                        if (challenge_isInSavedLineup(charID) == TRUE && challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    case STAR_MISSION_TYPE_CLEAR_IN_LINEUP_2:
                        if (challenge_isInSavedLineup(charID) == TRUE && challengeState->difficulty >= minLevel) {
                            character->inGameMissionTracker[mission].starMissionStatus =
                                STAR_MISSION_TRACKING_COMPLETED_SAVED;
                        }
                        break;
                    }
                }
            }
        }
    }
}

void challenge_checkEventResultMissions(void) {
    GameInitVariables *settings = &g_d_GameSettings;
    ChallengeTrackingStruct *character;
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s32, STAR_MISSION_TYPE) type;
    s32 k;
    s32 target;
    s32 count;
    s32 minLevel;
    E(s32, CHAR_ID) player;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    target = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].target;
                    minLevel = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    if (type == STAR_MISSION_TYPE_NONE ||
                        character->inGameMissionTracker[mission].starMissionStatus != STAR_MISSION_TRACKING_NOT_COMPLETED) {
                        continue;
                    }
                    if (menuControlPtr->sceneMode == CHALLENGE_SCENE_MATCH) {
                        switch (type) {
                        case STAR_MISSION_TYPE_BEAT_CAPTAIN:
                            if (menuWork->eventResult == CHALLENGE_RESULT_WIN && challengeState->opponentCaptain == target &&
                                challengeState->difficulty >= minLevel) {
                                count = 0;
                                for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
                                    if (challengeState->savedLineup[k].charID == charID) {
                                        count++;
                                    }
                                }
                                if (count > 0) {
                                    character->inGameMissionTracker[mission].starMissionStatus =
                                        STAR_MISSION_TRACKING_COMPLETED_SAVED;
                                }
                            }
                            break;
                        case STAR_MISSION_TYPE_ALWAYS_USE_KOOPA_GREEN:
                            count = 0;
                            for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
                                if (challengeState->savedLineup[k].charID == CHAR_ID_KOOPA_GREEN &&
                                    challengeState->difficulty >= minLevel) {
                                    count++;
                                }
                            }
                            if (count == 0) {
                                challengeState->playedWithoutKoopaGreen = TRUE;
                            }
                            break;
                        }
                    } else if (menuControlPtr->sceneMode == CHALLENGE_SCENE_MINIGAME) {
                        player = settings->humanMinigameCharID;
                        if (type == STAR_MISSION_TYPE_WIN_ALL_MINIGAMES && menuWork->eventResult == CHALLENGE_RESULT_WIN && player == charID &&
                            challengeState->difficulty >= minLevel) {
                            if (!(character->minigamesWonBits & (1 << challengeState->minigameOpponent))) {
                                character->minigamesWonBits |= 1 << challengeState->minigameOpponent;
                            }
                            if (character->minigamesWonBits == CHALLENGE_ALL_MINIGAME_OPPONENTS) {
                                character->inGameMissionTracker[mission].starMissionStatus =
                                    STAR_MISSION_TRACKING_COMPLETED_SAVED;
                            }
                        }
                    } else if (menuControlPtr->sceneMode == CHALLENGE_SCENE_BOWSERJR) {
                        if (type == STAR_MISSION_TYPE_BEAT_BOWSERJR && menuWork->eventResult == CHALLENGE_RESULT_WIN &&
                            challengeState->difficulty >= minLevel &&
                            challenge_isCharRecruited(CHAR_ID_BOWSERJR) == FALSE) {
                            count = 0;
                            for (k = 0; k < (s32)ARRAY_COUNT(challengeState->savedLineup); k++) {
                                if (challengeState->savedLineup[k].charID == charID) {
                                    count++;
                                }
                            }
                            if (count > 0) {
                                character->inGameMissionTracker[mission].starMissionStatus =
                                    STAR_MISSION_TRACKING_COMPLETED_SAVED;
                            }
                        }
                    }
                    if (type == STAR_MISSION_TYPE_RECRUIT_CHARACTERS && challenge_hasRecruitedEnoughNonBowserCharacters() == TRUE &&
                        challengeState->difficulty >= minLevel &&
                        target == challengeState->captain) {
                        character->inGameMissionTracker[mission].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_SAVED;
                    }
                }
            }
        }
    }
}

void challenge_checkCoinMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s32, STAR_MISSION_TYPE) type;
    s32 target;
    s32 minLevel;
    s32 coins;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    target = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].target;
                    minLevel = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    coins = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].coinHundreds;
                    if (type != STAR_MISSION_TYPE_NONE &&
                        character->inGameMissionTracker[mission].starMissionStatus == STAR_MISSION_TRACKING_NOT_COMPLETED &&
                        type == STAR_MISSION_TYPE_COLLECT_COINS && challengeState->captain == target &&
                        challengeState->coins >= coins * 100 && challengeState->difficulty >= minLevel) {
                        character->inGameMissionTracker[mission].starMissionStatus = STAR_MISSION_TRACKING_COMPLETED_SAVED;
                    }
                }
            }
        }
    }
}

void challenge_showMissionsByStarCount(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s32, STAR_MISSION_TYPE) type;
    s32 mode;
    s32 minStars;
    s32 minLevel;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    mode = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].mode;
                    minStars = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minStars;
                    minLevel = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minScoutRow;
                    if (type != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[mission].starMissionStatus)) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                    if (mode == STAR_MISSION_SHOW_STAR_COUNT && countStarMissionsCompleted(charID) >= minStars && challengeState->difficulty >= minLevel) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                }
            }
        }
    }
}

static inline StarMissionRequirement *missionRequirementsForRow(u8 row) {
    return starMissionRequirementsTable[row];
}

static inline StarMissionDisplayRule *missionDisplayRule(E(int, CHAR_ID) charID, s32 mission) {
    return &starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission];
}

void challenge_showDifficultyAndLineupMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    E(s16, STAR_MISSION_TYPE) type;
    s16 mode;
    s16 minStars;
    s16 minLevel;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    StarMissionDisplayRule *rule;

                    type = missionRequirementsForRow(characterStaticIndexes[charID].requirementRow)[mission].type;
                    rule = missionDisplayRule(charID, mission);
                    minStars = rule->minStars;
                    minLevel = rule->minScoutRow;
                    mode = rule->mode;
                    if (mode != STAR_MISSION_SHOW_UNUSED && (s8)character->inGameMissionTracker[mission].shownOnPauseMenu == FALSE) {
                        switch (mode) {
                        case STAR_MISSION_SHOW_DIFFICULTY:
                            if (challengeState->difficulty >= minStars) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_IN_LINEUP:
                            if (challenge_isInSavedLineup(minStars) == TRUE && challengeState->difficulty >= minLevel) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        }
                    }
                    if (type != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[mission].starMissionStatus)) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                }
            }
        }
    }
}

// Same rule as challenge_showMissionsByStarCount; only missions not shown yet are tested.
void challenge_showMissionsByStarCountSkipShown(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    s16 mode;
    E(s16, STAR_MISSION_TYPE) type;
    s16 minStars;
    s16 minLevel;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    mode = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].mode;
                    minStars = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minStars;
                    minLevel = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minScoutRow;
                    if (mode != STAR_MISSION_SHOW_UNUSED && (s8)character->inGameMissionTracker[mission].shownOnPauseMenu == FALSE &&
                        mode == STAR_MISSION_SHOW_STAR_COUNT && countStarMissionsCompleted(charID) >= minStars && challengeState->difficulty >= minLevel) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                    if (type != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[mission].starMissionStatus)) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                }
            }
        }
    }
}

void challenge_showSecretMapMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    s32 minStars;
    E(s32, STAR_MISSION_TYPE) type;
    s32 mode;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    mode = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].mode;
                    minStars = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minStars;
                    if (mode != STAR_MISSION_SHOW_UNUSED && (s8)character->inGameMissionTracker[mission].shownOnPauseMenu == FALSE &&
                        mode == STAR_MISSION_SHOW_SECRET_MAP && challengeState->difficulty >= minStars &&
                        challengeState->secretMapUsed == TRUE) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                    if (type != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[mission].starMissionStatus)) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                }
            }
        }
    }
}

void challenge_showRecruitAndCaptainMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    s16 mode;
    E(s16, STAR_MISSION_TYPE) type;
    s16 minStars;
    s16 minLevel;
    s16 difficulty;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    mode = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].mode;
                    minStars = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minStars;
                    minLevel = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minScoutRow;
                    difficulty = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    if (mode != STAR_MISSION_SHOW_UNUSED && (s8)character->inGameMissionTracker[mission].shownOnPauseMenu == FALSE) {
                        switch (mode) {
                        case STAR_MISSION_SHOW_STAR_COUNT:
                            if (countStarMissionsCompleted(charID) >= minStars && challengeState->difficulty >= minLevel) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_RECRUITED:
                            if (challenge_isCharRecruited(minStars) == TRUE && challengeState->difficulty >= minLevel) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_ANY_CAPTAIN_BEATEN:
                            if (challengeState->captainsBeatenBits != 0 && challengeState->captain == minStars &&
                                challengeState->difficulty >= minLevel) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_CAPTAIN_BEATEN:
                            if ((challengeState->captainsBeatenBits & (1 << minLevel)) &&
                                challengeState->captain == minStars &&
                                challengeState->difficulty >= difficulty) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_IN_LINEUP_VS_CAPTAIN:
                            if (challenge_isInSavedLineup(minStars) == TRUE && challengeState->opponentCaptain == minLevel &&
                                challengeState->difficulty >= difficulty) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        }
                    }
                    if (type != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[mission].starMissionStatus)) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                }
            }
        }
    }
}

// .text:0x00042708 size:0x4E0 mapped:0x8068179C
void challenge_showMinigameAndCoinMissions(void) {
    E(int, CHAR_ID) charID;
    s32 mission;
    BOOL recruited;
    s16 mode;
    E(s16, STAR_MISSION_TYPE) type;
    s16 minStars;
    s16 minScoutRow;
    s16 difficulty;
    ChallengeTrackingStruct *character;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        if (characterStaticIndexes[charID].hasOwnStarMissions == TRUE) {
            character = &challengeState->characters[charID];
            if ((s8)character->recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED) {
                for (mission = 0; mission < STAR_MISSIONS_PER_CHARACTER; mission++) {
                    type = starMissionRequirementsTable[characterStaticIndexes[charID].requirementRow][mission].type;
                    mode = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].mode;
                    minStars = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minStars;
                    minScoutRow = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minScoutRow;
                    difficulty = starMissionDisplayRules[characterStaticIndexes[charID].requirementRow][mission].minDifficulty;
                    if (mode != STAR_MISSION_SHOW_UNUSED && (s8)character->inGameMissionTracker[mission].shownOnPauseMenu == FALSE) {
                        switch (mode) {
                        case STAR_MISSION_SHOW_STAR_COUNT:
                            if (countStarMissionsCompleted(charID) >= minStars &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_0:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(0)) && challengeState->difficulty >= minStars) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_1:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(1)) && challengeState->difficulty >= minStars) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_2:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(2)) && challengeState->difficulty >= minStars) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_3:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(3)) && challengeState->difficulty >= minStars) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_4:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(4)) && challengeState->difficulty >= minStars) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_0_WITH_CAPTAIN:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(0)) && challengeState->captain == minStars &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_1_WITH_CAPTAIN:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(1)) && challengeState->captain == minStars &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_2_WITH_CAPTAIN:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(2)) && challengeState->captain == minStars &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_3_WITH_CAPTAIN:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(3)) && challengeState->captain == minStars &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_4_WITH_CAPTAIN:
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(4)) && challengeState->captain == minStars &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_0_RECRUITED:
                            recruited = challenge_isCharRecruited(charID);
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(0)) && recruited == TRUE &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_1_RECRUITED:
                            recruited = challenge_isCharRecruited(charID);
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(1)) && recruited == TRUE &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_2_RECRUITED:
                            recruited = challenge_isCharRecruited(charID);
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(2)) && recruited == TRUE &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_3_RECRUITED:
                            recruited = challenge_isCharRecruited(charID);
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(3)) && recruited == TRUE &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_MINIGAME_4_RECRUITED:
                            recruited = challenge_isCharRecruited(charID);
                            if ((challengeState->minigameOpponentsBeatenBits & MINIGAME_OPPONENT_BIT(4)) && recruited == TRUE &&
                                challengeState->difficulty >= minScoutRow) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        case STAR_MISSION_SHOW_COINS_WITH_CAPTAIN:
                            if (challengeState->captain == minStars && challengeState->coins >= minScoutRow &&
                                challengeState->difficulty >= difficulty) {
                                character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                            }
                            break;
                        }
                    }
                    if (type != STAR_MISSION_TYPE_NONE && STAR_MISSION_IS_COMPLETED(character->inGameMissionTracker[mission].starMissionStatus)) {
                        character->inGameMissionTracker[mission].shownOnPauseMenu = TRUE;
                    }
                }
            }
        }
    }
}
