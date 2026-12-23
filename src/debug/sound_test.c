#define REP_HEADER_DATA_FN getRepHeaderData_rep02A8
#define SQRT2_LINKAGE static
#include "debug/sound_test.h"
#include "debug/viewer_state.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "main/sound/sound_setup.h"
#include "main/system/memory_stack.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/os.h"
#include "main/file/assets.h"
#include "main/sound/menu_sound.h"
#include "musyx/musyx.h"

// Common .bss owned by this TU (0x47698-0x4BC30), emitted in reverse
// definition order. mwld inflates the first one, lbl_1_common_bss_47698, to
// 0x22D8 = 0x18 + 0x10 + 0x14 + 0xE4 + 0x21B8, so the five are one object's;
// this unit reads the four after it (viewer_2d.c reads the first).
SoundTestSelection gSndTestSelection;
SndTestState gSndTest;
SndTestEmitterParams gSndTestEmitterParams;
SndTestListenerParams gSndTestListenerParams;
ViewerResetState lbl_1_common_bss_47698;


/* gListenerItem, index of gListenerParamNames */
enum LISTENER_PARAM {
    LISTENER_POS_X,
    LISTENER_POS_Y,
    LISTENER_POS_Z,
    LISTENER_DIR_X,
    LISTENER_DIR_Y,
    LISTENER_DIR_Z,
    LISTENER_HEAD_X,
    LISTENER_HEAD_Y,
    LISTENER_HEAD_Z,
    LISTENER_UP_X,
    LISTENER_UP_Y,
    LISTENER_UP_Z,
    LISTENER_VOL,
    LISTENER_PARAM_COUNT,
};

/* gEmitterItem, index of gEmitterParamNames */
enum EMITTER_PARAM {
    EMITTER_POS_X,
    EMITTER_POS_Y,
    EMITTER_POS_Z,
    EMITTER_DIR_X,
    EMITTER_DIR_Y,
    EMITTER_DIR_Z,
    EMITTER_VOL,
    EMITTER_PARAM_COUNT,
};

/* gSeColumn: the four lists of the SE screen */
enum SE_COLUMN {
    SE_COLUMN_FX_ID, // any id from SE_FX_FIRST to SE_FX_LAST
    SE_COLUMN_SURROUND, // gSurroundFxIds
    SE_COLUMN_2, // gSeColumn2FxIds
    SE_COLUMN_CHALLENGE, // playChallengeSound
    SE_COLUMN_COUNT,
};

/* AudioLoaderTask.state */
enum AUDIO_LOAD_STATE {
    AUDIO_LOAD_READ,
    AUDIO_LOAD_WAIT,
    AUDIO_LOAD_PUSH,
};

/* Entries of audioFileTable_debug. */
enum AUDIO_FILE {
    AUDIO_FILE_MATCH = 1,
    AUDIO_FILE_PRACTICE = 3,
    AUDIO_FILE_VOICES = 5, // the files of gVoiceGroupIds
    AUDIO_FILE_CHALLENGE = 41,
    AUDIO_FILE_SURROUND = 42, // the files of gSurroundGroupIds
    AUDIO_FILE_MINIGAME = 49,
};

#define SE_FX_FIRST SOUND_ID(0x151)
#define SE_FX_LAST SFX_MARIO_HAND_FIRE
#define TRAINING_SE_FX_FIRST SFX_PRACTICE_COMPLETE
#define VOICES_PER_CHARACTER 13
#define CHALLENGE_SOUND_LAST 0x44

typedef struct AudioLoaderTask {
    /*0x00*/ u8 pad00[0x0C];
    /*0x0C*/ DrawingSceneStruct *parent;
    /*0x10*/ u8 pad10[4];
    /*0x14*/ s32 (*pushCallback)(u8 *step);
    /*0x18*/ u8 state;
    /*0x19*/ u8 fileIndex;
    /*0x1A*/ u8 callbackState;
} AudioLoaderTask;


static struct {
    u16 tbl[0x3CC];
    const char *menuNames[19];
} lbl_1_data_FC0 = {
    {
#if VERSION >= VERSION_JP
        0x1B1A, 0x1918, 0x1716, 0x1514, 0x1312, 0x1110, 0x0F0E, 0x0D0C,
        0x0B0A, 0x2307, 0x0921, 0x2208, 0x302E, 0x272F, 0x3225, 0x2426,
        0x0144, 0x0137, 0x012A, 0x011D, 0x0110, 0x0103, 0x00F6, 0x00E9,
        0x00DC, 0x00CF, 0x00C2, 0x00B5, 0x00A8, 0x009B, 0x008E, 0x0081,
        0x0074, 0x0067, 0x0201, 0x0040, 0x005A, 0x01E7, 0x01E7, 0x01E7,
        0x01F4, 0x01F4, 0x01F4, 0x004D, 0x0277, 0x009B, 0x009B, 0x009B,
        0x009B, 0x025D, 0x025D, 0x025D, 0x025D, 0x0235, 0x026A, 0x02C9,
        0x021B, 0x020E, 0x00A8, 0x005A, 0x0074, 0x0074, 0x0074, 0x0074,
        0x0228, 0x0228, 0x0228, 0x0228, 0x004D, 0x004D, 0x2A2B, 0x2C34,
        0x0201, 0x0600, 0x0248, 0x024A, 0x0252, 0x030F, 0x0010, 0x0001,
        0x0022, 0x0000, 0x0249, 0x0251, 0x0258, 0x000F, 0x0017, 0x000F,
        0x003F, 0x0000, 0x02D6, 0x02D7, 0x02D8, 0x02D9, 0x02E1, 0x02E2,
        0x02E3, 0x02E4, 0x02E5, 0x02E6, 0x02DD, 0x02DE, 0x02DF, 0x02E0,
        0x02DA, 0x02DB, 0x02DC, 0x02E7, 0x02E8, 0x02E9, 0x02EA, 0x02EB,
        0x02EC, 0x02ED, 0x02EE, 0x02EF, 0x02F0, 0x02F1, 0x02F2, 0x02F3,
        0x02F4, 0x02F5, 0x02F6, 0x02F7, 0x02F8, 0x02F9, 0x02FA, 0x02FB,
        0x02FC, 0x02FD, 0x02FE, 0x02FF, 0x0300, 0x0301, 0x0302, 0x0303,
        0x0304, 0x0305, 0x0306, 0x0307, 0x0308, 0x0309, 0x030A, 0x030B,
        0x030C, 0x030D, 0x030E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0100,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x0000, 0x7F00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x7F00, 0x0000, 0x0000, 0x0000, 0x7F7F, 0x7F7F, 0x7F00, 0x0000,
        0x0000, 0x0000, 0x4B28, 0x4B28, 0x5528, 0x5528, 0x5528, 0x5528,
        0x5528, 0x5528, 0x5528, 0x5A28, 0x5528, 0x5528, 0x5528, 0x5528,
        0x5528, 0x5528, 0x5A28, 0x5F28, 0x6928, 0x0000, 0x5528, 0x0000,
#else // the demos have other groups, sounds and volumes
        0x1B1C, 0x1D1E, 0x1F20, 0x2122, 0x2324, 0x2526, 0x2728, 0x292A,
        0x2B2C, 0x132F, 0x2D15, 0x142E, 0x0608, 0x0F07, 0x0411, 0x1210,
        0x01C8, 0x01D5, 0x01E2, 0x01EF, 0x01FC, 0x0209, 0x0216, 0x0223,
        0x0230, 0x023D, 0x024A, 0x0257, 0x0264, 0x0271, 0x027E, 0x028B,
        0x0298, 0x02A5, 0x010B, 0x02CC, 0x02B2, 0x0125, 0x0125, 0x0125,
        0x0118, 0x0118, 0x0118, 0x02BF, 0x0095, 0x0271, 0x0271, 0x0271,
        0x0271, 0x00AF, 0x00AF, 0x00AF, 0x00AF, 0x00D7, 0x00A2, 0x0043,
        0x00F1, 0x00FE, 0x0264, 0x02B2, 0x0298, 0x0298, 0x0298, 0x0298,
        0x00E4, 0x00E4, 0x00E4, 0x00E4, 0x02BF, 0x02BF, 0x0C0B, 0x0A02,
        0x3435, 0x3000, 0x00CF, 0x00C7, 0x00C0, 0x0002, 0x0301, 0x0309,
        0x02D9, 0x0000, 0x00D0, 0x00CE, 0x00C6, 0x0317, 0x0308, 0x0317,
        0x02F6, 0x0000, 0x000A, 0x000B, 0x000C, 0x000D, 0x0015, 0x0016,
        0x0017, 0x0018, 0x0019, 0x001A, 0x0011, 0x0012, 0x0013, 0x0014,
        0x000E, 0x000F, 0x0010, 0x001B, 0x001C, 0x001D, 0x001E, 0x001F,
        0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,
        0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
        0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,
        0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
        0x0040, 0x0041, 0x0042, 0x0000, 0x0000, 0x0000, 0x0000, 0x0100,
        0x6464, 0x6464, 0x6464, 0x6464, 0x6464, 0x6464, 0x7878, 0x7878,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878,
        0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878, 0x7878,
        0x7878, 0x0000, 0x7800, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x7800, 0x0000, 0x0000, 0x0000, 0x7878, 0x7878, 0x7800, 0x0000,
        0x0000, 0x0000, 0x4B28, 0x4B28, 0x5528, 0x5528, 0x5528, 0x6428,
        0x5528, 0x6428, 0x5528, 0x5A28, 0x5528, 0x5528, 0x6428, 0x6428,
        0x6428, 0x6428, 0x5A28, 0x5F28, 0x6428, 0x0000, 0x5528, 0x0000,
#endif
        0x7F00, 0x7F00, 0x7F00, 0x4600, 0x4B00, 0x5500, 0x5A00, 0x5A00,
        0x6400, 0x7F00, 0x6400, 0x7800, 0x6400, 0x7F00, 0x6400, 0x6400,
        0x6400, 0x6400, 0x6400, 0x6400, 0x6400, 0x6400, 0x6400, 0x6400,
        0x7F00, 0x6400, 0x6E00, 0x7F00, 0x7500, 0x7500, 0x6400, 0x6400,
        0x5700, 0x6400, 0x6400, 0x5700, 0x6400, 0x6400, 0x6400, 0x7F00,
        0x7F00, 0x7500, 0x5400, 0x6400, 0x6400, 0x5000, 0x5A00, 0x7F00,
        0x7F00, 0x7F00, 0x7F00, 0x7F00, 0x7F00, 0x6400, 0x6400, 0x6400,
        0x7500, 0x6B00, 0x6400, 0x7300, 0x7F00, 0x7F00, 0x7F00, 0x7F00,
        0x7F00, 0x7F00, 0x7F00, 0x7F00, 0x7F00, 0x6B00, 0x5500, 0x6B00,
        0x6B00, 0x7F00, 0x7F00, 0x7500, 0x6600, 0x7500, 0x7F00, 0x5500,
        0x6400, 0x6400, 0x6400, 0x6400, 0x6400, 0x6E00, 0x6400, 0x6400,
        0x7300, 0x6E00, 0x5A00, 0x6E00, 0x7F00, 0x7F00, 0x6B00, 0x7F00,
        0x7500, 0x7F00, 0x7F00, 0x7300, 0x7F00, 0x7F00, 0x3C00, 0x5A00,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7F00, 0x7F00, 0x7F00,
        0x6900, 0x7F00, 0x7F00, 0x7F00, 0x7F00, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x7F00, 0x7F00, 0x7F00, 0x7F00,
        0x7F00, 0x7F00, 0x7F00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x7F00, 0x7F00, 0x7F00, 0x6400, 0x7F00,
        0x4100, 0x4600, 0x4600, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x7F00, 0x7F00, 0x7F00, 0x3200, 0x4D00, 0x4D00,
        0x5700, 0x5700, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x7F00, 0x6400, 0x6400, 0x6400, 0x7F00, 0x7F00, 0x3C00,
        0x3C00, 0x6900, 0x7F00, 0x6E00, 0x7F00, 0x6E00, 0x7F00, 0x7F00,
        0x7F00, 0x6B00, 0x6400, 0x5F00, 0x7500, 0x7000, 0x6B00, 0x7F00,
        0x6B00, 0x7F00, 0x7F00, 0x7F00, 0x4B00, 0x7F00, 0x7F00, 0x7F00,
        0x6400, 0x6400, 0x6900, 0x7500, 0x6900, 0x5F00, 0x5F00, 0x6900,
        0x6400, 0x6E00, 0x7800, 0x6E00, 0x6E00, 0x7F00, 0x6B7F, 0x7F7F,
        0x7F7F, 0x7F4D, 0x4D7F, 0x616B, 0x6161, 0x7F6B, 0x5F69, 0x4337,
        0x7F7F, 0x7F69, 0x7F61, 0x7575, 0x645F, 0x7F64, 0x647F, 0x695A,
        0x646B, 0x7F7F, 0x5A7F, 0x7F75, 0x7F7F, 0x7364, 0x736E, 0x6E7F,
        0x7373, 0x7F7F, 0x7800, 0x0000, 0x6464, 0x6464, 0x6464, 0x6464,
        0x6464, 0x6464, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F,
        0x7F7F, 0x7F7F, 0x7F7F, 0x7F7F, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x3F19, 0x999A, 0x4248, 0x0000,
        0x0000, 0x0000, 0x42FE, 0x0000, 0x4120, 0x0000, 0x4248, 0x0000,
        0x0000, 0x0000, 0x42FE, 0x0000, 0x4120, 0x0000, 0x4248, 0x0000,
        0x0000, 0x0000, 0x42FE, 0x0000, 0x4120, 0x0000, 0x4248, 0x0000,
        0x0000, 0x0000, 0x42FE, 0x0000, 0x4120, 0x0000, 0x42C8, 0x0000,
        0x0000, 0x0000, 0x42FE, 0x0000, 0x4120, 0x0000, 0x42C8, 0x0000,
        0x0000, 0x0000, 0x42FE, 0x0000, 0x4120, 0x0000, 0x0000, 0x0001,
        0x0000, 0x0001, 0x0000, 0x0001, 0x0000, 0x0001, 0x0000, 0x0061,
        0x0000, 0x0061, 0x4248, 0x0000, 0x4248, 0x0000, 0x3F80, 0x0000,
        0x2000, 0x3B00, 0x0003, 0x002D, 0x0046, 0x0000, 0x2000, 0x3FFF,
        0x0001, 0x003C, 0x007F, 0x0000, 0x2000, 0x3FFF, 0x0014, 0x00A5,
        0x007F, 0x0000, 0x0303, 0x0000,
    },
    {
        "Voice Test",
        "Voice Test2",
        "Training Se Test",
        "SE Test",
        "Surround Test",
        "VOICE NO ",
        "HAPPY",
        "POWER_UP_P",
        "POWER_UP_B",
        "SWING_WIDE",
        "STRUCK_OUT",
        "RELEASE FAST",
        "RELEASE G_FAST",
        "NO 1",
        "MAX SWING OUT",
        "LOSE",
        "DEAD BALL",
        "FIRE BALL",
        "end",
    },
};

static u8 gVoiceGroupIds[0x20] = {
    SOUND_GROUP_VOICE_MARIO, SOUND_GROUP_VOICE_LUIGI, SOUND_GROUP_VOICE_DK, SOUND_GROUP_VOICE_DIDDY,
    SOUND_GROUP_VOICE_PEACH, SOUND_GROUP_VOICE_DAISY, SOUND_GROUP_VOICE_YOSHI, SOUND_GROUP_VOICE_BABYMARIO,
    SOUND_GROUP_VOICE_BABYLUIGI, SOUND_GROUP_VOICE_BOWSER, SOUND_GROUP_VOICE_WARIO, SOUND_GROUP_VOICE_WALUIGI,
    SOUND_GROUP_VOICE_KOOPA, SOUND_GROUP_VOICE_TOAD, SOUND_GROUP_VOICE_BOO, SOUND_GROUP_VOICE_TOADETTE,
    SOUND_GROUP_VOICE_SHYGUY, SOUND_GROUP_VOICE_BIRDO, SOUND_GROUP_VOICE_MONTY, SOUND_GROUP_VOICE_BOWSERJR,
    SOUND_GROUP_VOICE_PARATROOPA, SOUND_GROUP_VOICE_BRO, SOUND_GROUP_VOICE_GOOMBA, SOUND_GROUP_VOICE_PARAGOOMBA,
    SOUND_GROUP_VOICE_DRYBONES, SOUND_GROUP_VOICE_PIANTA, SOUND_GROUP_VOICE_NOKI, SOUND_GROUP_VOICE_MAGIKOOPA,
    SOUND_GROUP_VOICE_KINGBOO, SOUND_GROUP_VOICE_PETEY, SOUND_GROUP_VOICE_TOADSWORTH, SOUND_GROUP_VOICE_DIXIE,
};

static u16 gVoiceFxIds[18] = {
    VOICE_ID_BASE(0x0144), VOICE_ID_BASE(0x0137), VOICE_ID_BASE(0x012A), VOICE_ID_BASE(0x011D),
    VOICE_ID_BASE(0x0110), VOICE_ID_BASE(0x0103), VOICE_ID_BASE(0x00F6), VOICE_ID_BASE(0x00E9),
    VOICE_ID_BASE(0x00DC), VOICE_ID_BASE(0x00CF), VOICE_ID_BASE(0x00C2), VOICE_ID_BASE(0x00B5),
    VOICE_ID_BASE(0x00A8), VOICE_ID_BASE(0x009B), VOICE_ID_BASE(0x008E), VOICE_ID_BASE(0x0081),
    VOICE_ID_BASE(0x0074), VOICE_ID_BASE(0x0067),
};

static struct {
    u16 ids[14];
    const char *charNames[32];
} gVoice2Tables = {
    {
        VOICE_ID_BASE(0x0201), VOICE_ID_BASE(0x0040), VOICE_ID_BASE(0x005A), VOICE_ID_BASE(0x004D),
        VOICE_ID_BASE(0x021B), VOICE_ID_BASE(0x020E), VOICE_ID_BASE(0x0228), VOICE_ID_BASE(0x01E7),
        VOICE_ID_BASE(0x01F4), VOICE_ID_BASE(0x025D), VOICE_ID_BASE(0x0235), VOICE_ID_BASE(0x026A),
        VOICE_ID_BASE(0x0277), VOICE_ID_BASE(0x02C9),
    },
    {
        "MARIO      ",
        "LUIGI      ",
        "DONKEY     ",
        "DIDDY      ",
        "PEACH      ",
        "DAISY      ",
        "YOSHI      ",
        "BABYMARIO  ",
        "BABYLUIGI  ",
        "KOOPA      ",
        "WARIO      ",
        "WALUIGI    ",
        "NOKONOKO   ",
        "KINOPIO    ",
        "TERESA     ",
        "KINOPIKO   ",
        "HEIHO R    ",
        "CATHERINE  ",
        "CHOROPU    ",
        "KOOPA JR.  ",
        "PATA_P     ",
        "HAMM BROS  ",
        "KURIBO     ",
        "PATA_K     ",
        "KARON      ",
        "MONTE      ",
        "MARE       ",
        "KAMEKKU    ",
        "KING TERESA",
        "BOSS PAKKUN",
        "KINOJI     ",
        "DIXY       ",
    },
};

static u8 gSurroundGroupIds[8] = {
    SOUND_GROUP_STADIUM_MARIO, SOUND_GROUP_STADIUM_CASTLE, SOUND_GROUP_STADIUM_PALACE, SOUND_GROUP_STADIUM_YOSHI,
    SOUND_GROUP_STADIUM_PEACH, SOUND_GROUP_STADIUM_DK, SOUND_GROUP_STADIUM_TOY_FIELD, 0x00,
};

static u16 gSurroundFxIds[48] = {
    SOUND_ID(0x0248), SOUND_ID(0x0249), SOUND_ID(0x024A), SOUND_ID(0x024B),
    SOUND_ID(0x024C), SOUND_ID(0x024D), SOUND_ID(0x024E), SOUND_ID(0x024F),
    SOUND_ID(0x0250), SOUND_ID(0x0252), SOUND_ID(0x0253), SOUND_ID(0x0254),
    SOUND_ID(0x0255), SOUND_ID(0x0256), SOUND_ID(0x0257), SOUND_ID(0x030F),
    SOUND_ID(0x0310), SOUND_ID(0x0311), SOUND_ID(0x0312), SOUND_ID(0x0313),
    SOUND_ID(0x0314), SOUND_ID(0x0315), SOUND_ID(0x0316), SOUND_ID(0x0010),
    SOUND_ID(0x0011), SOUND_ID(0x0012), SOUND_ID(0x0013), SOUND_ID(0x0001),
    SOUND_ID(0x0002), SOUND_ID(0x0003), SOUND_ID(0x0004), SOUND_ID(0x0005),
    SOUND_ID(0x0006), SOUND_ID(0x0007), SOUND_ID(0x0008), SOUND_ID(0x0022),
    SOUND_ID(0x0023), SOUND_ID(0x0024), SOUND_ID(0x0025), SOUND_ID(0x0026),
    SOUND_ID(0x0027), SOUND_ID(0x0028), SOUND_ID(0x0029), SOUND_ID(0x002A),
    SOUND_ID(0x002B), SOUND_ID(0x002C), SOUND_ID(0x002D), 0x002F,
};

static u16 gSeColumn2FxIds[24] = {
    SOUND_ID(0x02D6), SOUND_ID(0x02D7), SOUND_ID(0x02D8), SOUND_ID(0x02D9),
    SOUND_ID(0x02DA), SOUND_ID(0x02DB), SOUND_ID(0x02DC), SOUND_ID(0x02DD),
    SOUND_ID(0x02DE), SOUND_ID(0x02DF), SOUND_ID(0x02E0), SOUND_ID(0x02E1),
    SOUND_ID(0x02E2), SOUND_ID(0x02E3), SOUND_ID(0x02E4), SOUND_ID(0x02E5),
    SOUND_ID(0x02E6), SOUND_ID(0x02E7), SOUND_ID(0x02E8), SOUND_ID(0x02E9),
    SOUND_ID(0x02EA), SOUND_ID(0x02EB), SOUND_ID(0x02EC), 0x0017,
};

static const char *gListenerParamNames[LISTENER_PARAM_COUNT] = {
    "POS_X", "POS_Y", "POS_Z", "DIR_X", "DIR_Y", "DIR_Z", "HEAD_X",
    "HEAD_Y", "HEAD_Z", "UP_X", "UP_Y", "UP_Z", "VOL",
};

static const char *gEmitterParamNames[EMITTER_PARAM_COUNT] = {
    "POS_X", "POS_Y", "POS_Z", "DIR_X", "DIR_Y", "DIR_Z", "VOL",
};

#if VERSION >= VERSION_JP
u32 audioFileTable_debug[0xC8] = {
    ASSET_AUDIO_GROUP_30,
    ASSET_AUDIO_GROUP_28,
    ASSET_AUDIO_GROUP_31,
    ASSET_AUDIO_GROUP_28_PRACTICE,
    ASSET_AUDIO_GROUP_00,
    ASSET_AUDIO_GROUP_27,
    ASSET_AUDIO_GROUP_26,
    ASSET_AUDIO_GROUP_25,
    ASSET_AUDIO_GROUP_24,
    ASSET_AUDIO_GROUP_23,
    ASSET_AUDIO_GROUP_22,
    ASSET_AUDIO_GROUP_21,
    ASSET_AUDIO_GROUP_20,
    ASSET_AUDIO_GROUP_19,
    ASSET_AUDIO_GROUP_18,
    ASSET_AUDIO_GROUP_17,
    ASSET_AUDIO_GROUP_16,
    ASSET_AUDIO_GROUP_15,
    ASSET_AUDIO_GROUP_14,
    ASSET_AUDIO_GROUP_13,
    ASSET_AUDIO_GROUP_12,
    ASSET_AUDIO_GROUP_11,
    ASSET_AUDIO_GROUP_10,
    ASSET_AUDIO_GROUP_35,
    ASSET_AUDIO_GROUP_07,
    ASSET_AUDIO_GROUP_09,
    ASSET_AUDIO_GROUP_08,
    ASSET_AUDIO_GROUP_37,
    ASSET_AUDIO_GROUP_36,
    ASSET_AUDIO_GROUP_38,
    ASSET_AUDIO_GROUP_33,
    ASSET_AUDIO_GROUP_34,
    ASSET_AUDIO_GROUP_46,
    ASSET_AUDIO_GROUP_39,
    ASSET_AUDIO_GROUP_47,
    ASSET_AUDIO_GROUP_48,
    ASSET_AUDIO_GROUP_50,
    ASSET_AUDIO_GROUP_37,
    ASSET_AUDIO_GROUP_36,
    ASSET_AUDIO_GROUP_38,
    ASSET_AUDIO_GROUP_32,
    ASSET_AUDIO_GROUP_49,
    ASSET_AUDIO_GROUP_42,
    ASSET_AUDIO_GROUP_43,
    ASSET_AUDIO_GROUP_44,
    ASSET_AUDIO_GROUP_52,
    ASSET_AUDIO_GROUP_02,
    ASSET_AUDIO_GROUP_01,
    ASSET_AUDIO_GROUP_06,
    ASSET_AUDIO_GROUP_51,
};
#else // the demos have no sound files for this test
u32 audioFileTable_debug[4] = {0};
#endif

static void (*gSndTestLoaders[5])(void) = {sndTestLoadVoice, sndTestLoadVoice2, sndTestLoadTrainingSe, sndTestLoadSe, sndTestLoadSurround};
static u8 gVoice2Group = 0x12;
static s16 gSeFxId = SE_FX_FIRST;
static s16 gTrainingSeFxId = SE_FX_FIRST;
static s32 gTrainingSeVoice = SE_FX_FIRST;

static u8 gUnused3058[0x18];
static s16 gVoiceIndex;
static s16 gVoice2Index;
static u32 gSeVoice3;
static u32 gSeVoice2;
static u32 gSeVoice1;
static u32 gSeVoice0;
static u8 gUnused3040[4];
static f32 gListenerValues[LISTENER_PARAM_COUNT];
static f32 gEmitterValues[EMITTER_PARAM_COUNT];
static u8 gTrainingState;
static s8 gEmitterItem;
static s8 gListenerItem;
static s16 gSurroundFxSel;
static u8 gSurroundState;
static s16 gSeIdxC;
static s16 gSeIdxB;
static s16 gSeIdxA;
static u8 gSeColumn;
static u8 gSeMode;
static u8 gSeState;
static u8 gVoice2State;
static u8 gVoiceState;
static u8 gUnused2FDC;
static u8 gAudioFileIndex;
static u8 gTopState;
static u8 gVoiceGroup;
static u8 gUnused2FD8;

/* States of the sndTestLoadVoice, sndTestLoadVoice2, sndTestLoadSurround and sndTestLoadTrainingSe loaders. */
enum SND_TEST_LOAD_STATE {
    SND_TEST_LOAD_START,
    SND_TEST_LOAD_WAIT,
    SND_TEST_LOAD_OPEN_SCREEN,
};

// .text:0x0000C2A4 size:0x38
void sndTestExit(void) {
    currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
    removeCurrentDrawingItem();
}

// .text:0x0000C188 size:0x11C
void sndTestLoadVoice(void) {
    DrawingSceneStruct *cur = currentDrawingItem;

    switch (gVoiceState) {
    case SND_TEST_LOAD_START: {
        AudioLoaderTask *task;
        s32 group;

        cur->state = 0;
        group = gVoiceGroup + AUDIO_FILE_VOICES;
        task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);
        task->state = AUDIO_LOAD_READ;
        task->fileIndex = group;
        task->pushCallback = sndTestPushVoiceGroup;
        currentDrawingItem->state = 0;
        gVoiceState++;
        break;
    }
    case SND_TEST_LOAD_WAIT:
        if (cur->state != 0) {
            if (gVoiceGroup != (s32)ARRAY_COUNT(gVoiceFxIds) - 1) {
                gVoiceGroup++;
                gVoiceState = SND_TEST_LOAD_START;
            } else {
                cur->state = 0;
                gVoiceState++;
            }
        }
        break;
    case SND_TEST_LOAD_OPEN_SCREEN:
        cur->func = sndTestVoiceScreen;
        gVoiceState = SND_TEST_LOAD_START;
        break;
    }
}

// .text:0x0000BFB0 size:0x1D8
void sndTestVoiceScreen(void) {
    E(u16, INPUT_BUTTON) pressed = g_PadInput[0].trg;
    E(u16, INPUT_BUTTON) repeat = g_PadInput[0].rep;

    if (pressed & INPUT_BUTTON_A) {
        u16 id = gVoiceFxIds[gVoiceIndex / VOICES_PER_CHARACTER] + gVoiceIndex % VOICES_PER_CHARACTER;

        sndTestStartFx(id);
    } else if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        sndTestPopGroups();
        currentDrawingItem->func = sndTestTopScreen;
    } else if (repeat & INPUT_BUTTON_LEFT) {
        if (repeat & INPUT_BUTTON_Y) {
            gVoiceIndex -= 10;
        } else {
            gVoiceIndex -= 1;
        }
        if (gVoiceIndex < 0) {
            gVoiceIndex = (s32)ARRAY_COUNT(gVoiceFxIds) * VOICES_PER_CHARACTER - 1;
        }
    } else if (repeat & INPUT_BUTTON_RIGHT) {
        s16 next = gVoiceIndex + 1;

        if (repeat & INPUT_BUTTON_Y) {
            next = gVoiceIndex + 10;
        }
        gVoiceIndex = next;
        if (gVoiceIndex > (s32)ARRAY_COUNT(gVoiceFxIds) * VOICES_PER_CHARACTER - 1) {
            gVoiceIndex = 0;
        }
    }
}

// .text:0x0000BF34 size:0x7C
s32 sndTestStartFx(s16 fxid) {
    SND_VOICEID voice = sndFXStartEx(fxid, 0x7F, SOUND_PAN_CENTER, 0);

    OSReport("sndFXReverb was %s.\n", sndFXCtrl(voice, SND_MIDICTRL_REVERB, getFxReverbLevel()) ? "succeed" : "failed");
    return voice;
}

// .text:0x0000BEF4 size:0x40
void sndTestStopFx(s16 voice) {
    sndFXKeyOff(voice);
    sndFXCtrl(voice, SND_MIDICTRL_VOLUME, 0);
}

// .text:0x0000BDD8 size:0x11C
void sndTestLoadVoice2(void) {
    DrawingSceneStruct *cur = currentDrawingItem;

    switch (gVoice2State) {
    case SND_TEST_LOAD_START: {
        AudioLoaderTask *task;
        s32 group;

        cur->state = 0;
        group = gVoice2Group + AUDIO_FILE_VOICES;
        task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);
        task->state = AUDIO_LOAD_READ;
        task->fileIndex = group;
        task->pushCallback = sndTestPushVoice2Group;
        currentDrawingItem->state = 0;
        gVoice2State++;
        break;
    }
    case SND_TEST_LOAD_WAIT:
        if (cur->state != 0) {
            if (gVoice2Group != (s32)ARRAY_COUNT(gVoiceGroupIds) - 1) {
                gVoice2Group++;
                gVoice2State = SND_TEST_LOAD_START;
            } else {
                cur->state = 0;
                gVoice2State++;
            }
        }
        break;
    case SND_TEST_LOAD_OPEN_SCREEN:
        cur->func = sndTestVoice2Screen;
        gVoice2State = SND_TEST_LOAD_START;
        break;
    }
}

// .text:0x0000BC00 size:0x1D8
void sndTestVoice2Screen(void) {
    E(u16, INPUT_BUTTON) pressed = g_PadInput[0].trg;
    E(u16, INPUT_BUTTON) repeat = g_PadInput[0].rep;

    if (pressed & INPUT_BUTTON_A) {
        u16 id = gVoice2Tables.ids[gVoice2Index / VOICES_PER_CHARACTER] + gVoice2Index % VOICES_PER_CHARACTER;

        sndTestStartFx(id);
    } else if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        sndTestPopGroups();
        currentDrawingItem->func = sndTestTopScreen;
    } else if (repeat & INPUT_BUTTON_LEFT) {
        if (repeat & INPUT_BUTTON_Y) {
            gVoice2Index -= 10;
        } else {
            gVoice2Index -= 1;
        }
        if (gVoice2Index < 0) {
            gVoice2Index = (s32)ARRAY_COUNT(gVoice2Tables.ids) * VOICES_PER_CHARACTER - 1;
        }
    } else if (repeat & INPUT_BUTTON_RIGHT) {
        s16 next = gVoice2Index + 1;

        if (repeat & INPUT_BUTTON_Y) {
            next = gVoice2Index + 10;
        }
        gVoice2Index = next;
        if (gVoice2Index > (s32)ARRAY_COUNT(gVoice2Tables.ids) * VOICES_PER_CHARACTER - 1) {
            gVoice2Index = 0;
        }
    }
}

/* States of sndTestLoadSe. Steps 2 and 3 also set cur->state to 0. Steps 2 to 5 have no name: they only count up. */
enum SND_TEST_SE_LOAD_STATE {
    SND_TEST_SE_LOAD_START_GROUP_28,
    SND_TEST_SE_LOAD_WAIT_GROUP_28 = 1,
    SND_TEST_SE_LOAD_START_GROUP_49 = 6,
    SND_TEST_SE_LOAD_WAIT_GROUP_49,
    SND_TEST_SE_LOAD_OPEN_SCREEN,
};

// .text:0x0000BA64 size:0x19C
void sndTestLoadSe(void) {
    DrawingSceneStruct *cur = currentDrawingItem;

    switch (gSeState) {
    case SND_TEST_SE_LOAD_START_GROUP_28: {
        AudioLoaderTask *task;

        cur->state = 0;
        task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);
        task->state = AUDIO_LOAD_READ;
        task->fileIndex = AUDIO_FILE_MATCH;
        task->pushCallback = sndTestPushSeGroup;
        currentDrawingItem->state = 0;
        gSeState++;
        break;
    }
    case SND_TEST_SE_LOAD_WAIT_GROUP_28:
        if (cur->state != 0) {
            cur->state = 0;
            gSeState++;
        }
        break;
    case 2:
        cur->state = 0;
        gSeState++;
        break;
    case 3:
        cur->state = 0;
        gSeState++;
        break;
    case 4:
        gSeState++;
        break;
    case 5:
        gSeState++;
        break;
    case SND_TEST_SE_LOAD_START_GROUP_49: {
        AudioLoaderTask *task;

        cur->state = 0;
        task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);
        task->state = AUDIO_LOAD_READ;
        task->fileIndex = AUDIO_FILE_CHALLENGE;
        task->pushCallback = sndTestPushChallengeGroup;
        currentDrawingItem->state = 0;
        gSeState++;
        break;
    }
    case SND_TEST_SE_LOAD_WAIT_GROUP_49:
        if (cur->state != 0) {
            cur->state = 0;
            gSeState++;
        }
        break;
    case SND_TEST_SE_LOAD_OPEN_SCREEN:
        cur->func = sndTestSeScreen;
        gSeState = SND_TEST_SE_LOAD_START_GROUP_28;
        break;
    }
}

// .text:0x0000B5B8 size:0x4AC
void sndTestSeScreen(void) {
    E(u16, INPUT_BUTTON) repeat = g_PadInput[0].rep;
    E(u16, INPUT_BUTTON) pressed = g_PadInput[0].trg;
    s32 fast = repeat & INPUT_BUTTON_Y;

    if (fast) {
        gSeMode = 0;
    } else if (repeat & INPUT_BUTTON_X) {
        gSeMode = 1;
    } else if (gSeMode == 0) {
        if (pressed & INPUT_BUTTON_A) {
            if (gSeColumn == SE_COLUMN_FX_ID) {
                sndTestStopFx(gSeVoice3);
                gSeVoice3 = sndTestStartFx(gSeFxId);
            } else if (gSeColumn == SE_COLUMN_SURROUND) {
                u16 id = gSurroundFxIds[gSeIdxA];

                sndTestStopFx(gSeVoice2);
                gSeVoice2 = sndTestStartFx(id);
            } else if (gSeColumn == SE_COLUMN_2) {
                u16 id = gSeColumn2FxIds[gSeIdxB];

                sndTestStopFx(gSeVoice1);
                gSeVoice1 = sndTestStartFx(id);
            } else if (gSeColumn == SE_COLUMN_CHALLENGE) {
                gSeVoice0 = playChallengeSound(gSeIdxC);
            }
        } else if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
            sndTestPopGroups();
            freeMemoryBlock(audioFileDescriptors.files[AUDIO_FILE_CHALLENGE]);
            freeMemoryBlock(audioFileDescriptors.files[AUDIO_FILE_MATCH]);
            currentDrawingItem->func = sndTestTopScreen;
        } else if (repeat & INPUT_BUTTON_LEFT) {
            if (gSeColumn == SE_COLUMN_FX_ID) {
                if (fast) {
                    gSeFxId -= 10;
                } else {
                    gSeFxId -= 1;
                }
                if (gSeFxId < SE_FX_FIRST) {
                    gSeFxId = SE_FX_LAST;
                }
            } else if (gSeColumn == SE_COLUMN_SURROUND) {
                gSeIdxA--;
                if (gSeIdxA < 0) {
                    gSeIdxA = (s32)ARRAY_COUNT(gSurroundFxIds) - 1;
                }
            } else if (gSeColumn == SE_COLUMN_2) {
                gSeIdxB--;
                if (gSeIdxB < 0) {
                    gSeIdxB = (s32)ARRAY_COUNT(gSeColumn2FxIds) - 1;
                }
            } else if (gSeColumn == SE_COLUMN_CHALLENGE) {
                gSeIdxC--;
                if (gSeIdxC < 0) {
                    gSeIdxC = CHALLENGE_SOUND_LAST;
                }
            }
        } else if (repeat & INPUT_BUTTON_RIGHT) {
            if (gSeColumn == SE_COLUMN_FX_ID) {
                s16 next = gSeFxId + 1;

                if (fast) {
                    next = gSeFxId + 10;
                }
                gSeFxId = next;
                if (gSeFxId > SE_FX_LAST) {
                    gSeFxId = SE_FX_FIRST;
                }
            } else if (gSeColumn == SE_COLUMN_SURROUND) {
                gSeIdxA++;
                if (gSeIdxA > (s32)ARRAY_COUNT(gSurroundFxIds) - 1) {
                    gSeIdxA = 0;
                }
            } else if (gSeColumn == SE_COLUMN_2) {
                gSeIdxB++;
                if (gSeIdxB > (s32)ARRAY_COUNT(gSeColumn2FxIds) - 1) {
                    gSeIdxB = 0;
                }
            } else if (gSeColumn == SE_COLUMN_CHALLENGE) {
                gSeIdxC++;
                if (gSeIdxC > CHALLENGE_SOUND_LAST) {
                    gSeIdxC = 0;
                }
            }
        } else if (repeat & INPUT_BUTTON_UP) {
            gSeColumn--;
        } else if (repeat & INPUT_BUTTON_DOWN) {
            gSeColumn++;
            if (gSeColumn > SE_COLUMN_COUNT - 1) {
                gSeColumn = 0;
            }
        }
    }
}

// .text:0x0000B4A4 size:0x114
void sndTestLoadSurround(void) {
    DrawingSceneStruct *cur = currentDrawingItem;

    switch (gSurroundState) {
    case SND_TEST_LOAD_START: {
        AudioLoaderTask *task;

        cur->state = 0;
        task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);
        task->state = AUDIO_LOAD_READ;
        task->fileIndex = AUDIO_FILE_SURROUND;
        task->pushCallback = sndTestPushSurroundGroup;
        currentDrawingItem->state = 0;
        gSurroundState++;
        break;
    }
    case SND_TEST_LOAD_WAIT:
        if (cur->state != 0) {
            audioFileDescriptors.soundMode = SND_OUTPUTMODE_SURROUND;
            sndOutputMode(SND_OUTPUTMODE_SURROUND);
            cur->state = 0;
            gSurroundState++;
        }
        break;
    case SND_TEST_LOAD_OPEN_SCREEN:
        cur->func = sndTestSurroundScreen;
        gSndTest.active = FALSE;
        gSurroundState = SND_TEST_LOAD_START;
        break;
    }
}

// .text:0x0000A95C size:0xB48
void sndTestSurroundScreen(void) {
    E(u16, INPUT_BUTTON) pressed = g_PadInput[0].trg;
    E(u16, INPUT_BUTTON) held = g_PadInput[0].hold;
    E(u16, INPUT_BUTTON) repeat = g_PadInput[0].rep;
    s32 i;

    if (pressed & INPUT_BUTTON_A) {
        u16 fxid = gSurroundFxIds[gSurroundFxSel];

        if (gSndTest.active != FALSE) {
            sndRemoveListener(&gSndTest.listener);
            sndRemoveEmitter(&gSndTest.emitter);
        }
        gSndTestEmitterParams.fxid = fxid;
        gSndTestEmitterParams.maxVol = 127.0f;
        gSndTestEmitterParams.minVol = 0.0f;
        gSndTestEmitterParams.comp = 0.0f;
        gSndTestEmitterParams.maxDis = 100.0f;
        sndAddEmitter(&gSndTest.emitter, &gSndTest.emitter.pos, &gSndTest.emitter.dir, gSndTestEmitterParams.maxDis,
                      gSndTestEmitterParams.comp, SND_EMITTER_CONTINUOUS, fxid,
                      (u8)gSndTestEmitterParams.maxVol, (u8)gSndTestEmitterParams.minVol, NULL);
        gSndTestListenerParams.frontSurround = 100.0f;
        gSndTestListenerParams.backSurround = 10.0f;
        gSndTestListenerParams.volume = 0x7F;
        gSndTestListenerParams.soundSpeed = 1.0f;
        gSndTest.listener.heading.x = 0.0f;
        gSndTest.listener.heading.y = 0.0f;
        gSndTest.listener.heading.z = -1.0f;
        gSndTest.listener.up.x = 0.0f;
        gSndTest.listener.up.y = 1.0f;
        gSndTest.listener.up.z = 0.0f;
        sndAddListener(&gSndTest.listener, &gSndTest.listener.pos, &gSndTest.listener.dir, &gSndTest.listener.heading, &gSndTest.listener.up,
                       gSndTestListenerParams.frontSurround, gSndTestListenerParams.backSurround,
                       gSndTestListenerParams.soundSpeed, SND_LISTENER_DEFAULT, 0x7F, NULL);
        gSndTest.active = TRUE;
    } else if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        gSndTest.active = FALSE;
        sndTestPopGroups();
        currentDrawingItem->func = sndTestTopScreen;
    } else if (held & INPUT_BUTTON_Y) {
        if (repeat & INPUT_BUTTON_LEFT) {
            switch (gListenerItem) {
            case LISTENER_POS_X: gSndTest.listener.pos.x -= 0.1; break;
            case LISTENER_POS_Y: gSndTest.listener.pos.y -= 0.1; break;
            case LISTENER_POS_Z: gSndTest.listener.pos.z -= 0.1; break;
            case LISTENER_DIR_X: gSndTest.listener.dir.y -= 0.1; break; // BUG: y, not x
            case LISTENER_DIR_Y: gSndTest.listener.dir.y -= 0.1; break;
            case LISTENER_DIR_Z: gSndTest.listener.dir.z -= 0.1; break;
            case LISTENER_HEAD_X: gSndTest.listener.heading.x -= 0.1; break;
            case LISTENER_HEAD_Y: gSndTest.listener.heading.y -= 0.1; break;
            case LISTENER_HEAD_Z: gSndTest.listener.heading.z -= 0.1; break;
            case LISTENER_UP_X: gSndTest.listener.up.x -= 0.1; break;
            case LISTENER_UP_Y: gSndTest.listener.up.y -= 0.1; break;
            case LISTENER_UP_Z: gSndTest.listener.up.z -= 0.1; break;
            case LISTENER_VOL: gSndTest.listener.vol -= 10.0; break;
            }
        } else if (repeat & INPUT_BUTTON_RIGHT) {
            switch (gListenerItem) {
            case LISTENER_POS_X: gSndTest.listener.pos.x += 0.1; break;
            case LISTENER_POS_Y: gSndTest.listener.pos.y += 0.1; break;
            case LISTENER_POS_Z: gSndTest.listener.pos.z += 0.1; break;
            case LISTENER_DIR_X: gSndTest.listener.dir.y += 0.1; break; // BUG: y, not x
            case LISTENER_DIR_Y: gSndTest.listener.dir.y += 0.1; break;
            case LISTENER_DIR_Z: gSndTest.listener.dir.z += 0.1; break;
            case LISTENER_HEAD_X: gSndTest.listener.heading.x += 0.1; break;
            case LISTENER_HEAD_Y: gSndTest.listener.heading.y += 0.1; break;
            case LISTENER_HEAD_Z: gSndTest.listener.heading.z += 0.1; break;
            case LISTENER_UP_X: gSndTest.listener.up.x += 0.1; break;
            case LISTENER_UP_Y: gSndTest.listener.up.y += 0.1; break;
            case LISTENER_UP_Z: gSndTest.listener.up.z += 0.1; break;
            case LISTENER_VOL: gSndTest.listener.vol += 10.0; break;
            }
        } else if (repeat & INPUT_BUTTON_UP) {
            gListenerItem--;
            if (gListenerItem < 0) {
                gListenerItem = LISTENER_PARAM_COUNT - 1;
            }
        } else if (repeat & INPUT_BUTTON_DOWN) {
            gListenerItem++;
            if (gListenerItem == LISTENER_PARAM_COUNT) {
                gListenerItem = 0;
            }
        }
    } else if (held & INPUT_BUTTON_X) {
        if (repeat & INPUT_BUTTON_LEFT) {
            switch (gEmitterItem) {
            case EMITTER_POS_X: gSndTest.emitter.pos.x -= 0.1; break;
            case EMITTER_POS_Y: gSndTest.emitter.pos.y -= 0.1; break;
            case EMITTER_POS_Z: gSndTest.emitter.pos.z -= 0.1; break;
            case EMITTER_DIR_X: gSndTest.emitter.dir.y -= 0.1; break; // BUG: y, not x
            case EMITTER_DIR_Y: gSndTest.emitter.dir.y -= 0.1; break;
            case EMITTER_DIR_Z: gSndTest.emitter.dir.z -= 0.1; break;
            case EMITTER_VOL: gSndTest.emitter.maxVol -= 10.0; break;
            }
        } else if (repeat & INPUT_BUTTON_RIGHT) {
            switch (gEmitterItem) {
            case EMITTER_POS_X: gSndTest.emitter.pos.x += 0.1; break;
            case EMITTER_POS_Y: gSndTest.emitter.pos.y += 0.1; break;
            case EMITTER_POS_Z: gSndTest.emitter.pos.z += 0.1; break;
            case EMITTER_DIR_X: gSndTest.emitter.dir.y += 0.1; break; // BUG: y, not x
            case EMITTER_DIR_Y: gSndTest.emitter.dir.y += 0.1; break;
            case EMITTER_DIR_Z: gSndTest.emitter.dir.z += 0.1; break;
            case EMITTER_VOL: gSndTest.emitter.maxVol += 10.0; break;
            }
        } else if (repeat & INPUT_BUTTON_UP) {
            gEmitterItem--;
            if (gEmitterItem < 0) {
                gEmitterItem = EMITTER_PARAM_COUNT - 1;
            }
        } else if (repeat & INPUT_BUTTON_DOWN) {
            gEmitterItem++;
            if (gEmitterItem == EMITTER_PARAM_COUNT) {
                gEmitterItem = 0;
            }
        }
    } else {
        if (repeat & INPUT_BUTTON_LEFT) {
            if (--gSurroundFxSel < 0) {
                gSurroundFxSel = 1; // BUG: 2, the last one below
            }
        } else if (repeat & INPUT_BUTTON_RIGHT) {
            gSurroundFxSel++;
            if (gSurroundFxSel > 2) {
                gSurroundFxSel = 0;
            }
        }
    }

    if (gSndTest.active != FALSE) {
        sndUpdateListener(&gSndTest.listener, &gSndTest.listener.pos, &gSndTest.listener.dir, &gSndTest.listener.heading, &gSndTest.listener.up, 0x80, NULL);
        sndUpdateEmitter(&gSndTest.emitter, &gSndTest.emitter.pos, &gSndTest.emitter.dir, 0x80, NULL);
    }

    for (i = 0; i < LISTENER_PARAM_COUNT; i++) {
        switch (gListenerItem) {
        case LISTENER_POS_X: gListenerValues[LISTENER_POS_X] = gSndTest.listener.pos.x; break;
        case LISTENER_POS_Y: gListenerValues[LISTENER_POS_Y] = gSndTest.listener.pos.y; break;
        case LISTENER_POS_Z: gListenerValues[LISTENER_POS_Z] = gSndTest.listener.pos.z; break;
        case LISTENER_DIR_X: gListenerValues[LISTENER_DIR_X] = gSndTest.listener.dir.y; break; // BUG: y, not x
        case LISTENER_DIR_Y: gListenerValues[LISTENER_DIR_Y] = gSndTest.listener.dir.y; break;
        case LISTENER_DIR_Z: gListenerValues[LISTENER_DIR_Z] = gSndTest.listener.dir.z; break;
        case LISTENER_HEAD_X: gListenerValues[LISTENER_HEAD_X] = gSndTest.listener.heading.x; break;
        case LISTENER_HEAD_Y: gListenerValues[LISTENER_HEAD_Y] = gSndTest.listener.heading.y; break;
        case LISTENER_HEAD_Z: gListenerValues[LISTENER_HEAD_Z] = gSndTest.listener.heading.z; break;
        case LISTENER_UP_X: gListenerValues[LISTENER_UP_X] = gSndTest.listener.up.x; break;
        case LISTENER_UP_Y: gListenerValues[LISTENER_UP_Y] = gSndTest.listener.up.y; break;
        case LISTENER_UP_Z: gListenerValues[LISTENER_UP_Z] = gSndTest.listener.up.z; break;
        case LISTENER_VOL: gListenerValues[LISTENER_VOL] = gSndTest.listener.vol; break;
        }
    }

    for (i = 0; i < EMITTER_PARAM_COUNT; i++) {
        switch (gEmitterItem) {
        case EMITTER_POS_X: gEmitterValues[EMITTER_POS_X] = gSndTest.emitter.pos.x; break;
        case EMITTER_POS_Y: gEmitterValues[EMITTER_POS_Y] = gSndTest.emitter.pos.y; break;
        case EMITTER_POS_Z: gEmitterValues[EMITTER_POS_Z] = gSndTest.emitter.pos.z; break;
        case EMITTER_DIR_X: gEmitterValues[EMITTER_DIR_X] = gSndTest.emitter.dir.y; break; // BUG: y, not x
        case EMITTER_DIR_Y: gEmitterValues[EMITTER_DIR_Y] = gSndTest.emitter.dir.y; break;
        case EMITTER_DIR_Z: gEmitterValues[EMITTER_DIR_Z] = gSndTest.emitter.dir.z; break;
        case EMITTER_VOL: gEmitterValues[EMITTER_VOL] = gSndTest.emitter.maxVol; break;
        }
    }
}

// .text:0x0000A908 size:0x54
s32 sndTestPushVoiceGroup(u8 *step) {
    s32 slot = gVoiceGroup + AUDIO_FILE_VOICES;

    pushSoundGroup(gVoiceGroupIds[gVoiceGroup], audioFileDescriptors.files[slot]);
    return 0;
}

// .text:0x0000A8B4 size:0x54
s32 sndTestPushVoice2Group(u8 *step) {
    s32 slot = gVoice2Group + AUDIO_FILE_VOICES;

    pushSoundGroup(gVoiceGroupIds[gVoice2Group], audioFileDescriptors.files[slot]);
    return 0;
}

// .text:0x0000A880 size:0x34
s32 sndTestPushSeGroup(u8 *step) {
    pushSoundGroup(SOUND_GROUP_MATCH, audioFileDescriptors.files[AUDIO_FILE_MATCH]);
    return 0;
}

// .text:0x0000A838 size:0x48
s32 sndTestPushTrainingSeGroups(u8 *step) {
    pushSoundGroup(SOUND_GROUP_MATCH, audioFileDescriptors.files[AUDIO_FILE_PRACTICE]);
    pushSoundGroup(SOUND_GROUP_PRACTICE_SONGS, audioFileDescriptors.files[AUDIO_FILE_PRACTICE]);
    return 0;
}

// .text:0x0000A7E4 size:0x54
s32 sndTestPushSurroundGroup(u8 *step) {
    s32 slot = gAudioFileIndex + AUDIO_FILE_SURROUND;

    pushSoundGroup(gSurroundGroupIds[gAudioFileIndex], audioFileDescriptors.files[slot]);
    return 0;
}

// .text:0x0000A7B0 size:0x34
s32 sndTestPushMinigameGroup(u8 *step) {
    pushSoundGroup(SOUND_GROUP_MINIGAME, audioFileDescriptors.files[AUDIO_FILE_MINIGAME]);
    return 0;
}

// .text:0x0000A77C size:0x34
s32 sndTestPushChallengeGroup(u8 *step) {
    pushSoundGroup(SOUND_GROUP_CHALLENGE, audioFileDescriptors.files[AUDIO_FILE_CHALLENGE]);
    return 0;
}

// .text:0x0000A718 size:0x64
s32 sndTestPopGroups(void) {
    s8 i;

    for (i = (s8)audioFileDescriptors.pushedGroupCount - 1; i > 0; i--) {
        if (popSoundGroupChecked() == 0) {
            return FALSE;
        }
    }
    return TRUE;
}

// .text:0x0000A714 size:0x4
void fn_1_A714(void) {
}

// .text:0x0000A634 size:0xE0
void sndTestLoadTrainingSe(void) {
    DrawingSceneStruct *cur = currentDrawingItem;

    switch (gTrainingState) {
    case SND_TEST_LOAD_START: {
        AudioLoaderTask *task;

        cur->state = 0;
        task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);
        task->state = AUDIO_LOAD_READ;
        task->fileIndex = AUDIO_FILE_PRACTICE;
        task->pushCallback = sndTestPushTrainingSeGroups;
        currentDrawingItem->state = 0;
        gTrainingState++;
        break;
    }
    case SND_TEST_LOAD_WAIT:
        if (cur->state != 0) {
            cur->state = 0;
            gTrainingState++;
        }
        break;
    case SND_TEST_LOAD_OPEN_SCREEN:
        cur->func = sndTestTrainingSeScreen;
        gTrainingState = SND_TEST_LOAD_START;
        break;
    }
}

// .text:0x0000A464 size:0x1D0
void sndTestTrainingSeScreen(void) {
    E(u16, INPUT_BUTTON) pressed = g_PadInput[0].trg;
    E(u16, INPUT_BUTTON) repeat = g_PadInput[0].rep;

    if (pressed & INPUT_BUTTON_A) {
        sndTestStopFx(gTrainingSeVoice);
        gTrainingSeVoice = sndTestStartFx(gTrainingSeFxId);
    } else if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        sndTestPopGroups();
        freeMemoryBlock(audioFileDescriptors.files[AUDIO_FILE_PRACTICE]);
        currentDrawingItem->func = sndTestTopScreen;
    } else if (repeat & INPUT_BUTTON_LEFT) {
        if (repeat & INPUT_BUTTON_Y) {
            gTrainingSeFxId -= 10;
        } else {
            gTrainingSeFxId -= 1;
        }
        if (gTrainingSeFxId < TRAINING_SE_FX_FIRST) {
            gTrainingSeFxId = SE_FX_LAST;
        }
    } else if (repeat & INPUT_BUTTON_RIGHT) {
        s16 next = gTrainingSeFxId + 1;

        if (repeat & INPUT_BUTTON_Y) {
            next = gTrainingSeFxId + 10;
        }
        gTrainingSeFxId = next;
        if (gTrainingSeFxId > SE_FX_LAST) {
            gTrainingSeFxId = SE_FX_FIRST; // BUG: below the lower limit used above
        }
    }
}

// .text:0x0000A348 size:0x11C
void sndTestTopScreen(void) {
    E(u16, INPUT_BUTTON) repeat = g_PadInput[0].rep;
    E(u16, INPUT_BUTTON) pressed = g_PadInput[0].trg;

    if (repeat & INPUT_BUTTON_UP) {
        gSndTestSelection.fields.loader = (gSndTestSelection.fields.loader + 4) % (s32)ARRAY_COUNT(gSndTestLoaders);
    } else if (repeat & INPUT_BUTTON_DOWN) {
        gSndTestSelection.fields.loader = (gSndTestSelection.fields.loader + 6) % (s32)ARRAY_COUNT(gSndTestLoaders);
    } else if (pressed & INPUT_BUTTON_A) {
        currentDrawingItem->func = gSndTestLoaders[gSndTestSelection.fields.loader];
        gSndTestSelection.fields.unk1 = 0;
    } else if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        gTopState = 0;
        gVoiceGroup = 0;
        currentDrawingItem->func = sndTestExit;
    }
}

// .text:0x0000A2E4 size:0x64
void sndTestStart(void) {
    switch (gTopState) {
    case 0:
        gTopState++;
        break;
    case 1:
        gTopState++;
        break;
    case 2:
        currentDrawingItem->func = sndTestInit;
        break;
    }
}

// .text:0x0000A250 size:0x94
void sndTestInit(void) {
    s32 i;

    for (i = 0; i < 11; i++) {
        gSndTestSelection.fields.slots[i] = -1;
    }
    gSndTestSelection.fields.unkC = -1;
    currentDrawingItem->func = sndTestTopScreen;
}

// .text:0x0000A210 size:0x40
char *getFileNameFromPath(char *path) {
    char c;
    char *name = path;

    if (path == NULL) {
        return NULL;
    }
    while ((c = *path++) != 0) {
        if (c == '/') {
            name = path;
        }
    }
    return name;
}

// .text:0x0000A1F4 size:0x1C
void scrollListInit(ScrollList *list, ScrollListEntry *items, s32 total, s32 visible) {
    list->items = items;
    list->total = total;
    list->visible = visible;
    list->top = 0;
    list->cursor = 0;
}

static inline s32 textLength(const char *s) {
    s32 n = 0;

    if (s != NULL) {
        while (*s++ != '\0') {
            n++;
        }
    }
    return n;
}

// .text:0x0000A184 size:0x70
void scrollListDraw(ScrollList *list) {
    s32 visible;
    s32 total;
    s32 top;
    s32 page;
    ScrollListEntry *entry;
    s32 i;

    top = list->top;
    visible = list->visible;
    total = list->total;

    if (top + visible < total) {
        page = visible;
    } else if (total < visible) {
        page = total;
    } else {
        page = total - top;
    }
    entry = &list->items[top];
    for (i = 0; i < page; i++, entry++) {
        textLength(entry->text);
    }
}

// .text:0x0000A024 size:0x160
void scrollListScroll(ScrollList *list, ScrollDir dir) {
    s32 top = list->top;
    s32 visible = list->visible;
    s32 total = list->total;
    s32 cursor = list->cursor;
    s32 row = cursor - top;
    s32 page;

    if (top + visible < total) {
        page = visible;
    } else if (total < visible) {
        page = total;
    } else {
        page = total - top;
    }

    switch (dir) {
    case SCROLL_UP:
        if (row != 0) {
            list->cursor--;
        } else if (top != 0) {
            list->top--;
            list->cursor--;
        }
        break;
    case SCROLL_DOWN:
        if (row + 1 == page) {
            if (cursor + 1 < total) {
                list->top++;
                list->cursor++;
            }
        } else {
            list->cursor++;
        }
        break;
    case SCROLL_PAGE_UP:
        if (top < visible) {
            list->top = 0;
            list->cursor = 0;
        } else {
            list->top -= visible;
            list->cursor -= list->visible;
        }
        break;
    case SCROLL_PAGE_DOWN:
        if (cursor + page >= total) {
            list->top = total - page;
            list->cursor = list->total - 1;
        } else {
            list->top += visible;
            list->cursor += list->visible;
        }
        break;
    }
}

// .text:0x00009F04 size:0x120
void sndTestAudioLoaderTask(void) {
    AudioLoaderTask *task = (AudioLoaderTask *)currentDrawingItem;

    switch (task->state) {
    case AUDIO_LOAD_READ:
        audioFileDescriptors.files[task->fileIndex] =
            ARAMTransfer(&audioFileTable_debug[task->fileIndex * 4], 0, DISK_LOAD_RAW, 0);
        task->state = AUDIO_LOAD_WAIT;
        break;
    case AUDIO_LOAD_WAIT:
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }
        relocateAudioGroupHeader(audioFileDescriptors.files[task->fileIndex]);
        task->state = AUDIO_LOAD_PUSH;
        task->callbackState = 0;
    case AUDIO_LOAD_PUSH:
        if (task->pushCallback(&task->callbackState) == 0) {
            trimAudioGroupToSamples((AudioGroupHeader**)&audioFileDescriptors.files[task->fileIndex]);
            task->parent->state = SCENE_STATE_DONE;
            removeCurrentDrawingItem();
        }
        break;
    }
}

// .text:0x00009EA0 size:0x64
void sndTestStartAudioLoad(s32 fileIndex, s32 (*pushCallback)(u8 *step)) {
    AudioLoaderTask *task = (AudioLoaderTask *)insertSceneTask(sndTestAudioLoaderTask, 1);

    task->state = AUDIO_LOAD_READ;
    task->fileIndex = fileIndex;
    task->pushCallback = pushCallback;
    currentDrawingItem->state = 0;
}
