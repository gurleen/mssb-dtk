#include "game/match_setup/match_loading.h"
#include "game/hud/match_hud_state.h"
#include "main/file/dvd_cancel.h"
#include "game/animation/defence_animation.h"
#include "game/sound/m_sound.h"
#include "main/model/model.h"
#include "game/practice/practice_menu.h"
#include "game/practice/practice_model_load.h"
#include "game/camera/camera_script.h"
#include "game/minigame/minigame_models.h"
#include "main/ui/match_transition.h"
#define REP_HEADER_DATA_FN getRepHeaderData_matchLoading
#include "header_rep_data.h"
#include "game/match_setup/loading_state.h"
#include "game/match_setup/match_main.h"
#include "game/baserunning/runner.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/text/text.h"
#include "main/system/scene_task_list.h"
#include "main/ui/spani_default.h"
#include "main/file/dvdsys.h"
#include "game/stadium/stadium_draw.h"
#include "main/frontend/mb_subfunc.h"
#include "HugeAnimStruct.h"
#include "game/animation/anim_object.h"
#include "main/file/assets.h"
#include "main/model/character_model.h"
#include "game/animation/scene_fx.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/sound_bank_loading.h"
#include "main/file/character_files.h"
#include "main/file/hand_item_queue.h"
#include "main/frontend/boot_scenes.h"
#include "main/sound/sound_setup.h"
#include "main/ui/scene_transition.h"
#include "game/animation/scene_effects.h"

#define ANIM_PLAYER(i) ((AnimObject*)hugeAnimStruct.pool[i])


MatchFileDescriptor sequencedSongsFileDescriptor[1] = { { ASSET_AUDIO_SEQUENCED_SONGS } };

MatchFileDescriptor sequencedSongsPracticeFileDescriptor = { ASSET_AUDIO_SEQUENCED_SONGS_PRACTICE };

MatchFileDescriptor CommonUIFiles_inGame[0x3E] = {
    { ASSET_TEX_IN_GAME_HUD_TEXT_COUNTS_TEAM_NAMES_RESULTS },
    { ASSET_TEX_HUD_FRAMES },
    { ASSET_TEX_CONTROLS_SCREEN },
    { ASSET_TEX_RESULTS_AND_RANKING_SCREENS },
    { ASSET_TEX_PLAY_CALL_TEXT_DOUBLE_LIGHTNING },
    { ASSET_TEX_MENU_BARS_AND_CURSORS },
    { ASSET_TEX_HELP_SCREENS_BATTING_MARIO },
    { ASSET_TEX_HELP_SCREENS_PITCHING_BOWSER },
    { ASSET_TEX_HELP_SCREENS_3 },
    { ASSET_TEX_HELP_SCREENS_4 },
    { ASSET_TEX_HELP_SCREENS_5 },
    { ASSET_TEX_HELP_SCREENS_6 },
    { ASSET_TEX_HELP_SCREENS_7 },
    { ASSET_TEX_HELP_SCREENS_8 },
    { ASSET_TEX_PRACTICE_ICONS_BALL_BAT_GOOD_JOB },
    { ASSET_TEX_TEXT_GLYPH_SHEETS },
    { ASSET_TEX_TEAM_NAME_LOGOS_ALL_CAPTAINS },
    { ASSET_TEX_TEAM_NAME_LOGOS_MARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_LUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_PEACH },
    { ASSET_TEX_TEAM_NAME_LOGOS_DAISY },
    { ASSET_TEX_TEAM_NAME_LOGOS_YOSHI },
    { ASSET_TEX_TEAM_NAME_LOGOS_BIRDO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WARIO },
    { ASSET_TEX_TEAM_NAME_LOGOS_WALUIGI },
    { ASSET_TEX_TEAM_NAME_LOGOS_DONKEY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_DIDDY_KONG },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER },
    { ASSET_TEX_TEAM_NAME_LOGOS_BOWSER_JR },
    { ASSET_TEX_HELP_TEXT_PAGES },
    { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS },
    { ASSET_TEX_RECORDS_BOOK },
    { ASSET_STADIUM_PREVIEWS },
    { ASSET_TEX_OPTIONS_SCREEN_TEXT },
    { ASSET_TEX_TITLE_SCREEN_LOGO_AND_ARTWORK },
    { ASSET_TEX_TITLE_SCREEN_MARIO_AND_DK_ARTWORK },
    { ASSET_TEX_MENU_SCREEN_BACKGROUNDS_TEAM_SETUP },
    { ASSET_TEX_CHARACTER_PORTRAITS_DOTTED },
    { ASSET_TEX_BLANK_TEXTURE_1 },
    { ASSET_TEX_BLANK_TEXTURE_2 },
    { ASSET_TEX_BLANK_TEXTURE_3 },
    { ASSET_TEX_BLANK_TEXTURE_4 },
    { ASSET_TEX_BLANK_TEXTURE_5 },
    { ASSET_TEX_BLANK_TEXTURE_6 },
    { ASSET_TEX_BLANK_TEXTURE_7 },
    { ASSET_TEX_LOADING_TIP_WELCOME_TO_MARIO_SUPERSTAR_BASEBALL },
    { ASSET_TEX_LOADING_TIP_WHAT_S_A_STAR_CHANCE },
    { ASSET_TEX_LOADING_TIP_STAR_CHANCE },
    { ASSET_TEX_LOADING_TIP_WHAT_S_CHEMISTRY },
    { ASSET_TEX_LOADING_TIP_WATCH_YOUR_STAMINA },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_BLOCKS },
    { ASSET_TEX_LOADING_TIP_WATCH_OUT_FOR_BARRELS },
    { ASSET_TEX_LOADING_TIP_CAREFUL_WHEN_YOU_CROSS_THE_RIVER },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_A_KLAPTRAP },
    { ASSET_TEX_LOADING_TIP_STAY_AWAY_FROM_CHAIN_CHOMPS },
    { ASSET_TEX_LOADING_TIP_FORECAST_SANDSTORMS },
    { ASSET_TEX_LOADING_TIP_TEAM_STARS_ARE_HIDDEN_IN_THE_SAND },
    { ASSET_TEX_LOADING_TIP_PIRANHA_PLANT_INFESTATION },
    { ASSET_TEX_LOADING_TIP_HIT_THE_BALL_ONTO_THE_STAR_PIRANHA_PLANT },
    { ASSET_TEX_LOADING_TIP_THWOMPS_CAN_BE_A_PAIN },
    { ASSET_TEX_LOADING_TIP_DON_T_GET_BURNT },
    { ASSET_TEX_LOADING_TIP_AIM_FOR_THE_STAR_PANEL },
};

static MatchFileDescriptor MinigameCommonFiles_matchLoading[5] = {
    { ASSET_PROP_COIN },
    { ASSET_PROP_BALL_SHADOW },
    { ASSET_TEXT_MATCH },
    { ASSET_TEXT_PRACTICE },
    { ASSET_PROP_PITCHING_MACHINE },
};

// Number of slots in g_HudEventQueue.queue.
#define HUD_EVENT_QUEUE_SIZE 5

static inline s16 getRosterSlotCharID(u8 slot) {
    return inMemRoster[slot / PLAYERS_PER_TEAM][slot % PLAYERS_PER_TEAM].stats.CharID;
}

// Steps of loadMatchFiles (g_SimulationControl.loadStep).
typedef enum _MATCH_LOAD_STEP {
    MATCH_LOAD_STEP_PICK_LOADING_TIP = 0,
    MATCH_LOAD_STEP_LOAD_TRANSITION_TEXTURE = 1,
    MATCH_LOAD_STEP_START_SOUND_GROUPS = 2,
    MATCH_LOAD_STEP_WAIT_FOR_SOUND_GROUPS = 3,
    MATCH_LOAD_STEP_START_CHARACTER_BANK = 4,
    MATCH_LOAD_STEP_WAIT_FOR_CHARACTER_BANK = 5,
    MATCH_LOAD_STEP_START_STADIUM_BANK = 6,
    MATCH_LOAD_STEP_WAIT_FOR_STADIUM_BANK = 7,
    MATCH_LOAD_STEP_START_STADIUM_LOADING = 8,
    MATCH_LOAD_STEP_WAIT_FOR_STADIUM_LOADING = 9,
    MATCH_LOAD_STEP_LOAD_COMMON_UI = 10,
    MATCH_LOAD_STEP_LOAD_LOGO_UI_TEAM_0 = 11,
    MATCH_LOAD_STEP_LOAD_LOGO_UI_TEAM_1 = 12,
    MATCH_LOAD_STEP_LOAD_TITLE_SCREEN = 13,
    MATCH_LOAD_STEP_SETUP_LIGHTS_AND_MODELS = 14,
    MATCH_LOAD_STEP_START_SEQUENCED_SONGS = 17,
    MATCH_LOAD_STEP_WAIT_FOR_SONG_TABLES = 18,
} MATCH_LOAD_STEP;

// Steps of loadMinigameFiles (g_SimulationControl.loadStep). Toy field loads UI 4 (step 16) and minigames skip it.
typedef enum _MINIGAME_LOAD_STEP {
    MINIGAME_LOAD_STEP_RESET = 0,
    MINIGAME_LOAD_STEP_START_STADIUM_SOUND_GROUP = 1,
    MINIGAME_LOAD_STEP_WAIT_FOR_STADIUM_SOUND_GROUP = 2,
    MINIGAME_LOAD_STEP_START_SEQUENCED_SONGS = 3,
    MINIGAME_LOAD_STEP_WAIT_FOR_SEQUENCED_SONGS = 4,
    MINIGAME_LOAD_STEP_START_MODEL_INIT = 5,
    MINIGAME_LOAD_STEP_WAIT_FOR_MODEL_INIT = 6,
    MINIGAME_LOAD_STEP_REQUEST_SCENE_EFFECTS = 7,
    MINIGAME_LOAD_STEP_WAIT_FOR_SCENE_EFFECTS = 8,
    MINIGAME_LOAD_STEP_WAIT_FOR_COMMON_ARCHIVE = 9,
    MINIGAME_LOAD_STEP_LOAD_CAMERA_MOTION = 10,
    MINIGAME_LOAD_STEP_ALLOC_CAMERA_BUFFERS = 11,
    MINIGAME_LOAD_STEP_LOAD_TEXT_BANK = 12,
    MINIGAME_LOAD_STEP_RELOCATE_TEXT_BANK = 13,
    MINIGAME_LOAD_STEP_LOAD_UI_0 = 14,
    MINIGAME_LOAD_STEP_LOAD_UI_3 = 15,
    MINIGAME_LOAD_STEP_LOAD_UI_4_TOY_FIELD = 16,
    MINIGAME_LOAD_STEP_LOAD_UI_5 = 17,
    MINIGAME_LOAD_STEP_START_SIMULATION = 18,
} MINIGAME_LOAD_STEP;

// Steps of loadPracticeFiles (g_SimulationControl.loadStep). Any later step starts the simulation.
typedef enum _PRACTICE_LOAD_STEP {
    PRACTICE_LOAD_STEP_START_PRACTICE_SOUND_GROUPS = 0,
    PRACTICE_LOAD_STEP_WAIT_FOR_PRACTICE_SOUND_GROUPS = 1,
    PRACTICE_LOAD_STEP_START_STADIUM_SOUND_GROUP = 2,
    PRACTICE_LOAD_STEP_WAIT_FOR_STADIUM_SOUND_GROUP = 3,
    PRACTICE_LOAD_STEP_START_LOADING_STATE = 4,
    PRACTICE_LOAD_STEP_WAIT_FOR_LOADING_STATE = 5,
    PRACTICE_LOAD_STEP_LOAD_UI_0 = 6,
    PRACTICE_LOAD_STEP_LOAD_UI_14 = 7,
    PRACTICE_LOAD_STEP_LOAD_UI_29 = 8,
    PRACTICE_LOAD_STEP_START_SEQUENCED_SONGS = 9,
    PRACTICE_LOAD_STEP_WAIT_FOR_SEQUENCED_SONGS = 10,
    PRACTICE_LOAD_STEP_WAIT_FOR_MENU_SOUND_GROUP = 11,
    PRACTICE_LOAD_STEP_START_MODEL_INIT = 12,
    PRACTICE_LOAD_STEP_WAIT_FOR_MODEL_INIT = 13,
    PRACTICE_LOAD_STEP_WAIT_FOR_PRACTICE_MODEL = 14,
    PRACTICE_LOAD_STEP_LOAD_CAMERA_MOTION = 15,
    PRACTICE_LOAD_STEP_ALLOC_CAMERA_BUFFERS = 16,
} PRACTICE_LOAD_STEP;


// .text:0x0005A28C size:0x3F8 mapped:0x80699320
void loadMatchFiles(void) {
    DrawingSceneStruct* item = currentDrawingItem;

    switch (g_SimulationControl.loadStep) {
    case MATCH_LOAD_STEP_PICK_LOADING_TIP:
        sceneTransition.textureFileLast = pickLoadingTip();
        g_SimulationControl.loadStep++;
        // fallthrough
    case MATCH_LOAD_STEP_LOAD_TRANSITION_TEXTURE:
        g_MatchHudState[MATCH_HUD_TRANSITION_TEXTURE_LOADED] = 0;
#if VERSION >= VERSION_JP // the demos have no loading tip
        if (isLoadingTransitionActive()) {
            if (loadSceneTransitionTexture(sceneTransition.textureFileLast)) {
                g_MatchHudState[MATCH_HUD_TRANSITION_TEXTURE_LOADED] = 1;
                g_SimulationControl.loadStep++;
            }
        } else {
            g_SimulationControl.loadStep++;
        }
#else
        g_SimulationControl.loadStep++;
#endif
        break;
    case MATCH_LOAD_STEP_START_SOUND_GROUPS:
        item->state = 0;
        startAudioFileLoaderTask(SOUND_FILE_MATCH, soundBank_pushMatchGroups);
        g_SimulationControl.loadStep++;
        break;
    case MATCH_LOAD_STEP_WAIT_FOR_SOUND_GROUPS:
        if (item->state != 0) {
            item->state = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case MATCH_LOAD_STEP_START_CHARACTER_BANK: {
        s16 charID = findCharacterID(getRosterSlotCharID(audioFileDescriptors.voiceRosterSlot));
        startAudioFileLoaderTask(charID + SOUND_FILE_VOICE_BASE, soundBank_pushCharacterGroup);
        g_SimulationControl.loadStep++;
        break;
    }
    case MATCH_LOAD_STEP_WAIT_FOR_CHARACTER_BANK:
        if (item->state != 0) {
            if (audioFileDescriptors.voiceRosterSlot != 0x11) {
                audioFileDescriptors.voiceRosterSlot++;
                g_SimulationControl.loadStep = MATCH_LOAD_STEP_START_CHARACTER_BANK;
            } else {
                audioFileDescriptors.voiceRosterSlot = 0;
                item->state = 0;
                g_SimulationControl.loadStep++;
            }
        }
        break;
    case MATCH_LOAD_STEP_START_STADIUM_BANK:
        startAudioFileLoaderTask(g_d_GameSettings.StadiumID + SOUND_FILE_STADIUM_BASE, soundBank_pushStadiumGroup);
        g_SimulationControl.loadStep++;
        break;
    case MATCH_LOAD_STEP_WAIT_FOR_STADIUM_BANK:
        if (item->state != 0) {
            item->state = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case MATCH_LOAD_STEP_START_STADIUM_LOADING:
        FrameCountOfEntireGame.loadingDone = FALSE;
        insertSceneTask(manageLoadingState, 0);
        g_SimulationControl.loadStep++;
        break;
    case MATCH_LOAD_STEP_WAIT_FOR_STADIUM_LOADING:
        if (FrameCountOfEntireGame.loadingDone != 0) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MATCH_LOAD_STEP_LOAD_COMMON_UI:
        if (loadUIContainer(&CommonUIFiles_inGame[0], MATCH_UI_TAG_TEXT)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MATCH_LOAD_STEP_LOAD_LOGO_UI_TEAM_0:
        if (loadUIContainer(&CommonUIFiles_inGame[g_GameLogic.logo[0].ID / 4 + 0x11], MATCH_UI_TAG_LOGO_TEAM_0)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MATCH_LOAD_STEP_LOAD_LOGO_UI_TEAM_1:
        if (loadUIContainer(&CommonUIFiles_inGame[g_GameLogic.logo[1].ID / 4 + 0x11], MATCH_UI_TAG_LOGO_TEAM_1)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MATCH_LOAD_STEP_LOAD_TITLE_SCREEN:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO) {
            if (loadTitleScreenTextures() == 0) {
                break;
            }
        }
        g_SimulationControl.loadStep++;
        // fallthrough
    case MATCH_LOAD_STEP_SETUP_LIGHTS_AND_MODELS:
        setupStadiumAndPropLights();
        initMatchModelMemory(MODEL_MEMORY_MATCH);
        g_SimulationControl.loadStep = MATCH_LOAD_STEP_START_SEQUENCED_SONGS;
        break;
    case MATCH_LOAD_STEP_START_SEQUENCED_SONGS:
        sound_crowd_EffectsStruct.seqDataBase = (u32)ARAMTransfer(sequencedSongsFileDescriptor, 0, 0, 0);
        g_SimulationControl.loadStep++;
        break;
    case MATCH_LOAD_STEP_WAIT_FOR_SONG_TABLES:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            sound_relocateSoundTables();
            g_SimulationControl.loadStep++;
        }
        break;
    default:
        item->func = initMatchAndStartSimulation;
        break;
    }
}

// .text:0x00059F40 size:0x34C mapped:0x80698FD4
void loadMinigameFiles(void) {
    DrawingSceneStruct* item = currentDrawingItem;

    switch (g_SimulationControl.loadStep) {
    case MINIGAME_LOAD_STEP_RESET:
        item->state = 0;
        g_MatchHudState[MATCH_HUD_BYTE(0xD8)] = 0;
        g_SimulationControl.loadStep++;
        break;
    case MINIGAME_LOAD_STEP_START_STADIUM_SOUND_GROUP:
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            startAudioFileLoaderTask(SOUND_FILE_STADIUM_BASE + STADIUM_ID_TOY_FIELD, soundBank_pushStadiumGroup);
        } else {
            startAudioFileLoaderTask(SOUND_FILE_MINIGAME, soundBank_pushMinigameGroup);
        }
        g_SimulationControl.loadStep++;
        break;
    case MINIGAME_LOAD_STEP_WAIT_FOR_STADIUM_SOUND_GROUP:
        if (item->state != 0) {
            item->state = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_START_SEQUENCED_SONGS:
        sound_crowd_EffectsStruct.seqDataBase = (u32)ARAMTransfer(sequencedSongsFileDescriptor, 0, 0, 0);
        g_SimulationControl.loadStep++;
        break;
    case MINIGAME_LOAD_STEP_WAIT_FOR_SEQUENCED_SONGS:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            sound_relocateSoundTables();
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_START_MODEL_INIT:
        setupStadiumAndPropLights();
        hugeAnimStruct.modelInitDone = 0;
        startMinigameModelInit();
        g_SimulationControl.loadStep++;
        break;
    case MINIGAME_LOAD_STEP_WAIT_FOR_MODEL_INIT:
        if (hugeAnimStruct.modelInitDone != 0) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_REQUEST_SCENE_EFFECTS:
        if (sceneFx_requestEffectFile()) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_WAIT_FOR_SCENE_EFFECTS:
        if (g_SceneEffects.hudLoaded == 0) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_WAIT_FOR_COMMON_ARCHIVE:
        if (mm_LoadCommonArchiveStep()) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_LOAD_CAMERA_MOTION:
        camScript_loadMotionFile();
        g_SimulationControl.loadStep++;
        break;
    case MINIGAME_LOAD_STEP_ALLOC_CAMERA_BUFFERS:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            camScript_allocMotionBuffers();
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_LOAD_TEXT_BANK:
        screenTextArray.textBanks[TEXT_BANK_MATCH] = (TextBank*)ARAMTransfer(&MinigameCommonFiles_matchLoading[2], 0, 1, 0);
        g_SimulationControl.loadStep++;
        break;
    case MINIGAME_LOAD_STEP_RELOCATE_TEXT_BANK:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            relocateTextBank(screenTextArray.textBanks[TEXT_BANK_MATCH]);
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_LOAD_UI_0:
        if (loadUIContainer(&CommonUIFiles_inGame[0], MATCH_UI_TAG_TEXT)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_LOAD_UI_3:
        if (loadUIContainer(&CommonUIFiles_inGame[3], 3)) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                g_SimulationControl.loadStep = MINIGAME_LOAD_STEP_LOAD_UI_4_TOY_FIELD;
            } else {
                g_SimulationControl.loadStep = MINIGAME_LOAD_STEP_LOAD_UI_5;
            }
        }
        break;
    case MINIGAME_LOAD_STEP_LOAD_UI_4_TOY_FIELD:
        if (loadUIContainer(&CommonUIFiles_inGame[4], 0xE)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_LOAD_UI_5:
        if (loadUIContainer(&CommonUIFiles_inGame[5], 0x14)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case MINIGAME_LOAD_STEP_START_SIMULATION:
        item->func = initMatchAndStartSimulation;
        break;
    }
}

// .text:0x00059C2C size:0x314 mapped:0x80698CC0
void loadPracticeFiles(void) {
    DrawingSceneStruct* item = currentDrawingItem;

    switch (g_SimulationControl.loadStep) {
    case PRACTICE_LOAD_STEP_START_PRACTICE_SOUND_GROUPS:
        item->state = 0;
        startAudioFileLoaderTask(SOUND_FILE_PRACTICE, soundBank_pushPracticeGroups);
        g_SimulationControl.loadStep++;
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_PRACTICE_SOUND_GROUPS:
        if (item->state != 0) {
            item->state = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_START_STADIUM_SOUND_GROUP:
        startAudioFileLoaderTask(g_d_GameSettings.StadiumID + SOUND_FILE_STADIUM_BASE, soundBank_pushStadiumGroup);
        g_SimulationControl.loadStep++;
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_STADIUM_SOUND_GROUP:
        if (item->state != 0) {
            item->state = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_START_LOADING_STATE:
        FrameCountOfEntireGame.loadingDone = FALSE;
        insertSceneTask(manageLoadingState, 0);
        g_SimulationControl.loadStep++;
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_LOADING_STATE:
        if (FrameCountOfEntireGame.loadingDone == TRUE) {
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_LOAD_UI_0:
        if (loadUIContainer(&CommonUIFiles_inGame[0], MATCH_UI_TAG_TEXT)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_LOAD_UI_14:
        if (loadUIContainer(&CommonUIFiles_inGame[14], 0xB)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_LOAD_UI_29:
        if (loadUIContainer(&CommonUIFiles_inGame[29], 9)) {
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_START_SEQUENCED_SONGS:
        sound_crowd_EffectsStruct.seqDataBase = (u32)ARAMTransfer(&sequencedSongsPracticeFileDescriptor, 0, 0, 0);
        g_SimulationControl.loadStep++;
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_SEQUENCED_SONGS:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            sound_relocateSoundTables();
            sound_crowd_EffectsStruct.characterBankLoadStep = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_MENU_SOUND_GROUP:
        if (soundBank_loadCharacterSelectGroupStep()) {
            sound_crowd_EffectsStruct.characterBankLoadStep = 0;
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_START_MODEL_INIT:
        setupStadiumAndPropLights();
        practice_loadCharacterData();
        initMatchModelMemory(MODEL_MEMORY_PRACTICE);
        hugeAnimStruct.modelInitDone = 0;
        startMatchModelInit();
        g_SimulationControl.loadStep++;
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_MODEL_INIT:
        if (hugeAnimStruct.modelInitDone != 0) {
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_WAIT_FOR_PRACTICE_MODEL:
        if (practiceModel_loadStep()) {
            g_SimulationControl.loadStep++;
        }
        break;
    case PRACTICE_LOAD_STEP_LOAD_CAMERA_MOTION:
        camScript_loadMotionFile();
        g_SimulationControl.loadStep++;
        break;
    case PRACTICE_LOAD_STEP_ALLOC_CAMERA_BUFFERS:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            camScript_allocMotionBuffers();
            g_SimulationControl.loadStep++;
        }
        break;
    default:
        item->func = initMatchAndStartSimulation;
        break;
    }
}

// .text:0x00059BCC size:0x60 mapped:0x80698C60
int reloadFieldModelsStep(int frame) {
    DrawingSceneStruct* item = currentDrawingItem;

    if (frame < 1) {
        return 0;
    }
    if (frame == 1) {
        startLineupModelLoad();
    }
    if (item->state != 0) {
        fn_3_6AEC0();
        return 1;
    }
    return 0;
}

// .text:0x00059B20 size:0xAC mapped:0x80698BB4
void loadToyFieldCharacterFiles(void) {
    int i;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        for (i = 0; i < MINIGAME_PLAYER_COUNT; i++) {
            AnimObject* player = ANIM_PLAYER(i);
            queueFileLoad(&CharacterFiles[player->charId * CHARACTER_FILE_COUNT + CHAR_FILE_MODEL_LOD], (void*)(u32)player->secondaryModelData, 0, 0, (HandItemCallback)toyFieldCharacterFile_onLoaded, (u32)player);
        }
    }
}

// .text:0x00059AE4 size:0x3C mapped:0x80698B78
int updateToyFieldCharacterLoad(void) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        return updateFileLoadQueue();
    }
    return 1;
}

// .text:0x00059AC0 size:0x24 mapped:0x80698B54
void toyFieldCharacterFile_onLoaded(int file, int dest, int player) {
    setupToyFieldSecondaryModel((CharacterModel*)player);
}

// .text:0x00059A90 size:0x30 mapped:0x80698B24
void clearHudPopupQueue(void) {
    int i;

    for (i = 0; i < HUD_EVENT_QUEUE_SIZE; i++) {
        g_HudEventQueue.queue[i] = 0;
    }
    g_HudEventQueue.framesInCurrentEvent = 0;
    g_HudEventQueue.currentEvent = 0;
    g_HudEventQueue.hudPopupCode = HUD_POPUP_CODE_NONE;
}

// .text:0x00059918 size:0x178 mapped:0x806989AC
void QueueTextToDisplay(int banner, int unused) {
    int i;

    if (g_Stats.replayInd != 0) {
        return;
    }
    if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY && g_Ball.deadBallReason != DEAD_BALL_REASON_FOUL_BALL) {
        return;
    }
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
        (g_Practice.practiceLevel == 7 || g_Practice.practiceLevel == 6)) {
        if (banner == HUD_BANNER_SIDE_OVER) {
            return;
        }
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.frames_sincePracticeCompleted != 0) {
        return;
    }
#if VERSION >= VERSION_JP // the demos do not stop a second side over banner in the toy field
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD && banner == HUD_BANNER_SIDE_OVER) {
        if (g_MatchHudState[MATCH_HUD_TOY_FIELD_SIDE_OVER_QUEUED] != 0) {
            return;
        }
        g_MatchHudState[MATCH_HUD_TOY_FIELD_SIDE_OVER_QUEUED] = 1;
    }
#endif
    if (g_GameLogic.playOver != 0) {
        return;
    }
    if (g_Scores.gameEndBannerQueued != 0) {
        return;
    }
    if (banner == HUD_BANNER_FAIR) {
        if (g_Scores.fairBallCallQueued != 0) {
            return;
        }
        g_Scores.fairBallCallQueued = 1;
    }
    if (banner == HUD_BANNER_GAME_END || banner == HUD_BANNER_MERCY_END) {
        if (g_Scores.gameEndBannerQueued != 0) {
            return;
        }
        g_Scores.gameEndBannerQueued = 1;
        g_GameLogic.gameOverInd = 1;
    }
    for (i = 0; i < HUD_EVENT_QUEUE_SIZE; i++) {
        if (g_HudEventQueue.queue[i] == 0) {
            g_HudEventQueue.queue[i] = banner;
            return;
        }
    }
}
