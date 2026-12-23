#define REP_HEADER_DATA_FN getRepHeaderData_rep0610
#define DRAWING_PRIORITY_U16
#include "debug/character_viewer.h"
#include "debug/debug_menu.h"
#define SQRT2_LINKAGE static
#include "game/math/vectors.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/system/memory_stack.h"
#include "main/model/model.h"
#include "C3/actor/act.h"
#include "C3/geoPalette/DisplayObject.h"
#include "main/system/sub.h"
#include "main/model/actor_object.h"
#include "C3/geoPalette/geoPalette.h"
#include "C3/actor/actorAnim.h"
#include "main/graphics/camera_projection.h"
#include "main/graphics/look_at.h"
#include "main/graphics/screen_capture.h"
#include "C3/skinning.h"
#include "main/graphics/texture_header.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXPixel.h"
#include "Dolphin/GX/GXTev.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/mtx.h"
#include "Dolphin/OS/OSUtil.h"
#include "C3/control.h"
#include "C3/anim.h"
#include "C3/actor.h"
#include "stl/mem.h"
#include "main/file/assets.h"
#include "main/ui/ui_records.h"
#include "main/system/system_state.h"
#include "main/graphics/graphic.h"
#include "C3/control/frustum.h"
#include "main/effects/particle_effects.h"
#include "main/model/actor_array.h"
#include "main/model/objinit.h"
#include "main/model/actor_draw_table.h"
#include "main/model/hand_items.h"
#include "main/effects/dust.h"
#include "main/graphics/screen_size.h"
#include "main/model/morph_tracks.h"
#include "game/animation/anim_object.h"
#include "game/animation/character_anims.h"
#include "game/stadium/stadium_hazards.h"
#include "main/effects/hand_foot_effects.h"
#include "main/effects/terrain_effects.h"
#include "main/model/body_physics.h"
#include "main/model/bone_callbacks.h"
#include "main/model/bone_look_at.h"
#include "main/system/main.h"
#include "C3/light/light.h"


/* selectMorphTrack sets s08 to 1; the memset of an unused track leaves it 0. The viewer read it as a
 * u16. */
#define TRACK_IN_USE(state) (*(u16 *)&(state)->s08 != 0)

/* It takes no arguments and does nothing, but the viewer still passes some. */
// Cast: fn_80026130 is declared with no arguments; this call passes three.
#ifdef __MWERKS__
#define CALL_80026130(a, p, f) ((void (*)(s32, void *, f32))fn_80026130)(a, p, f)
#else
#define CALL_80026130(a, p, f) fn_80026130()
#endif


static u8 gap_69EC[4];
static HandPart gHandPoseState[1];
static MotionSelection gMotionSelection[1];
static CharViewScene gCharViewScene;
static CharViewCamera gCharViewCamera;
static void *gHandAnims[HAND_TRACK_COUNT];
static MorphTrackState *gHandTracks[HAND_TRACK_COUNT];
static u32 lbl_1_bss_62B8[HAND_TRACK_COUNT][0x40]; // unread; the size of one gSequenceHandKeys row
static MorphEffect gHandActs[HAND_TRACK_COUNT];
static u32 gCharacterTask; // a task or 0; nothing reads it
static TextureHeader *gGroundTexture;
static ActorObjectTable *gAttachModels;
static void *gAttachModelData;
static u8 gap_60DB;
static u8 gap_60DA;
static u8 gHasHandFiles[NUM_CHOOSABLE_CHARACTERS];
static u32 *gHandFiles[1]; // offsets made pointers: 4 layout and geometry pairs, 4 anims, 4 tracks
static u8 lbl_1_bss_5F88[0x118];
static u8 gap_5F84[4];
static void *lbl_1_bss_5F80;
static ActorObjectTable *gHandModels;
static u8 gap_5F7B;
static u8 gap_5F7A;
static u8 gap_5F79;
static u8 gOverrideHighlightSize;
static f32 gHighlightSize;
static u8 gCharViewSlot;
/* gCharViewCameraMode, read by charView_updateCamera and set by the camera page's MODE row. */
enum CHAR_VIEW_CAMERA_MODE {
    CHAR_VIEW_CAMERA_MODE_FREE,
    CHAR_VIEW_CAMERA_MODE_FOLLOW,
    CHAR_VIEW_CAMERA_MODE_COUNT,
};

static u8 gCharViewCameraMode;
static u8 gCharViewPage;
static s8 gCharViewLightIndex;
static u32 gSelectedBone;
static u8 gap_5F6B;
static u8 gap_5F6A;
static u8 gLeftHanded;
static u8 gMotionPaused;
static f32 gMotionStep;
static u8 gap_5F63;
static s8 gGroundTextureIndex;
static u16 gGroundTextureRepeat;
static s32 gMotionChangeState;
static s32 gMotionLength;
static MorphKey gSequenceHandKeys[MOTION_SEQUENCE_STEPS][HAND_TRACK_COUNT][0x40];
static MorphTrackState gSequenceHandTracks[MOTION_SEQUENCE_STEPS][HAND_TRACK_COUNT];
static MotionSequenceStep gMotionSequence[MOTION_SEQUENCE_STEPS];
static u8 gap_3217;
static u8 gMotionEffectMode;
static u8 gMotionAdvancing;
static u8 gMotionEffectLoop;
static RigidBody gRodBody;
static BOOL gRodTestActive;
static u8 gap_30BB;
static u8 gap_30BA;
static u8 gap_30B9;
static u8 gStopCharacterTask;
static u8 gSequenceColumn;
static u8 gSequenceRow;
static s16 gTrackedBodyStartFrame;
/* gTrackedBodyPageState. The states from TRACKED_BODY_PLAYING on count frames of the body's play. */
enum TRACKED_BODY_STATE {
    TRACKED_BODY_SETUP,
    TRACKED_BODY_CHOOSE_FRAME,
    TRACKED_BODY_PLAYING,
};

static u32 gTrackedBodyPageState;
static u8 gap_30AC[4];
static s32 gFirePresetIndex;
static u8 gap_30A7;
static u8 gap_30A6;
static u16 gMovingEffectId;
static s32 gFireworkColorIndex;
static s32 gFireworkShapeIndex;
static u32 gStarTexture;
static u32 *gStarFile;
static u8 gap_3093;
static u8 gap_3092;
static u8 gap_3091;
static u8 gBoneBlinkTimer;
static BOOL gDumpBones;
static s32 gBoneListTop;
static BOOL gModelSetupDone;
static u8 gap_3083;
static u8 gap_3082;
static u8 gLookAtCamera;
static u8 gHideModel;
static s32 gCharViewCursor;
static u8 gap_307B;
static u8 gap_307A;
static u8 gap_3079;
static u8 gShowSpotlight;
static u32 gMotionFileSetOffset;
static u8 gap_3073;
static u8 gap_3072;
static u8 gap_3071;
static u8 gLoadHandPoses;

/* The mirror tables of main/model/model.c, and its ballModelFileSets. Only the common pairs and the
 * shy guys' are used here. */
static u16 gMirrorPartPairs[][2] = {
    {0x16, 0x10}, {0x17, 0x11}, {0x18, 0x12}, {0x19, 0x13}, {0x1A, 0x14},
    {0x1B, 0x15}, {0x20, 0x1C}, {0x21, 0x1D}, {0x22, 0x1E}, {0x23, 0x1F},
    {0x26, 0x25}, {0x28, 0x27}, {0x3D, 0x3C}, {SHORT_TABLE_END, 0},
};

static u16 gParatroopaMirrorPartPairs[][2] = {
    {0x4A, 0x4B}, {SHORT_TABLE_END, 0},
};

static u16 gParagoombaMirrorPartPairs[][2] = {
    {0x2F, 0x34}, {0x30, 0x35}, {0x31, 0x36}, {0x32, 0x37}, {0x33, 0x38},
    {SHORT_TABLE_END, 0},
};

static u16 gShyGuyMirrorPartPairs[][2] = {
    {0x41, 0x47}, {0x42, 0x48}, {0x43, 0x49}, {0x44, 0x4A}, {0x45, 0x4B},
    {0x46, 0x4C}, {SHORT_TABLE_END, 0},
};

static u16 gBirdoMirrorPartPairs[][2] = {
    {0x2F, 0x34}, {SHORT_TABLE_END, 0},
};

static u16 gFullMirrorPartMap[70] = {
    0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8, 0x9, 0xE, 0xF, 0xD, 0xC,
    0xB, 0xA, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15,
    0x20, 0x21, 0x22, 0x23, 0x1C, 0x1D, 0x1E, 0x1F, 0x24, 0x26, 0x25, 0x28, 0x27, 0x29,
    0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,
    0x38, 0x39, 0x3A, 0x3B, 0x3D, 0x3C, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
};

static u8 gBallModelFileSets[82] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0,
    1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1,
};

static u8 gShowCaptureCube = TRUE;
static const char *gCharacterNames[] = {
    "MARIO     ", "LUIJI     ", "DONKI     ", "DIDI      ",
    "PEACH     ", "DAISY     ", "YOSSI     ", "B_MARIO   ",
    "B_LUIJI   ", "KUPPA     ", "WARIO     ", "WALUIJI   ",
    "NOKONOKO  ", "KINOPIO   ", "TERESA    ", "KINOPIKO  ",
    "HEIHO     ", "KYASARIN  ", "CHOROPOO  ", "KOOPA_JR  ",
    "PATAPATA  ", "MONTE_BLUE", "MONTE_RED ", "MONTE_YELL",
    "MARE_BLUE ", "MARE_RED  ", "MARE_GREEN", "H BROS.   ",
    "KINO G    ", "KINOPIO B ", "KINOPIO Y ", "KINOPIO G ",
    "KINOPIO P ", "KAMECK B  ", "KAMECK R  ", "KAMECK G  ",
    "KAMECK Y  ", "KINGTERESA", "BOSS PACKN", "DICSY     ",
    "KURIBO    ", "PATAKURIBO", "NOKONOKO R", "PATAPATA G",
    "HEIHO B   ", "HEIHO Y   ", "HEIHO G   ", "HEIHO K   ",
    "KARON W   ", "KARON G   ", "KARON R   ", "KARON B   ",
    "F BROS.   ", "B BROS.   ",
};
CHECK_ROWS(gCharacterNames, NUM_CHOOSABLE_CHARACTERS);
static char gFieldPositionNames[14][0x40] = {
    "PITCHER", "CATCHER", "1B     ", "2B     ",
    "3B     ", "SS     ", "LEFT   ", "CENTER ",
    "RIGHT  ", "BATTER ", "RUNNER1", "RUNNER2",
    "RUNNER3", "",
};
static const char *gMotionCategoryNames[MOTION_CATEGORY_COUNT] = {
    "Batter", "Runner", "Fielder", "Pitcher",
    "Catcher", "Dir", "Other",
};

static u8 gMotionCategoryEnabled[8] = {
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
};

static DbgFileEnt CharacterMotionFiles_debug[] = {
#if VERSION >= VERSION_JP // the demos list only the second set
    {"char/nin00/model0.dat", 0x4001E0CC, 0x0, 0x12DE4}, {"char/nin00/model1.dat", 0x4000D740, 0x0, 0x9230},
    {"char/nin00/motb.dat", 0x400EA74C, 0x0, 0x8FEF4}, {"char/nin00/motr.dat", 0x400696D4, 0x0, 0x40DAC},
    {"char/nin00/motf.dat", 0x400ECCFC, 0x0, 0x892A8}, {"char/nin00/motp.dat", 0x4009DD04, 0x0, 0x656A0},
    {"char/nin00/motc.dat", 0x4000FC7C, 0x0, 0x87A0}, {"char/nin00/mote.dat", 0x400C2230, 0x0, 0x72BB4},
    {"char/nin00/moto.dat", 0x40060268, 0x0, 0x39908}, {"char/nin00/motbs.dat", 0x4008D6F4, 0x0, 0x53DF0},
    {"char/nin00/motbt.dat", 0x400BADCC, 0x0, 0x704B4}, {"char/nin00/motrt.dat", 0x40041A00, 0x0, 0x27948},
    {"char/nin00/motrm.dat", 0x4001BC38, 0x0, 0xE598}, {"char/nin00/motfm.dat", 0x40093038, 0x0, 0x51784},
    {"char/nin00/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin00/motes.dat", 0x4002CAC0, 0x0, 0x18C18},
    {"char/nin00/motem.dat", 0x4008BA3C, 0x0, 0x4FE44}, {"char/nin00/motec.dat", 0x400301D4, 0x0, 0x1C0F0},
    {"char/nin00/motpm.dat", 0x400828E4, 0x0, 0x53C38}, {"char/nin01/model0.dat", 0x40025734, 0x0, 0x1803C},
    {"char/nin01/model1.dat", 0x40010340, 0x0, 0xB790}, {"char/nin01/motb.dat", 0x40100160, 0x0, 0x9D384},
    {"char/nin01/motr.dat", 0x40069784, 0x0, 0x409A8}, {"char/nin01/motf.dat", 0x400E8B28, 0x0, 0x87AB4},
    {"char/nin01/motp.dat", 0x40089BBC, 0x0, 0x566C8}, {"char/nin01/motc.dat", 0x4000FC7C, 0x0, 0x8570},
    {"char/nin01/mote.dat", 0x400B302C, 0x0, 0x66244}, {"char/nin01/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin01/motbs.dat", 0x4009DA84, 0x0, 0x5D858}, {"char/nin01/motbt.dat", 0x400C460C, 0x0, 0x767C0},
    {"char/nin01/motrt.dat", 0x40042F70, 0x0, 0x28638}, {"char/nin01/motrm.dat", 0x400204E8, 0x0, 0x11D9C},
    {"char/nin01/motfm.dat", 0x4008CF48, 0x0, 0x4E724}, {"char/nin01/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin01/motes.dat", 0x40027438, 0x0, 0x14B1C}, {"char/nin01/motem.dat", 0x400863B4, 0x0, 0x4C15C},
    {"char/nin01/motec.dat", 0x400277A8, 0x0, 0x14E10}, {"char/nin01/motpm.dat", 0x4007AFC0, 0x0, 0x4C7B8},
    {"char/nin02/model0.dat", 0x4001D3B8, 0x0, 0x15034}, {"char/nin02/model1.dat", 0x4000EDE0, 0x0, 0xAD10},
    {"char/nin02/motb.dat", 0x400F472C, 0x0, 0x95260}, {"char/nin02/motr.dat", 0x40069908, 0x0, 0x3F9B0},
    {"char/nin02/motf.dat", 0x400E570C, 0x0, 0x879FC}, {"char/nin02/motp.dat", 0x40096B74, 0x0, 0x5E200},
    {"char/nin02/motc.dat", 0x4000FF1C, 0x0, 0x882C}, {"char/nin02/mote.dat", 0x4009C3E8, 0x0, 0x5DC00},
    {"char/nin02/moto.dat", 0x40033688, 0x0, 0x1FBB8}, {"char/nin02/motbs.dat", 0x4009347C, 0x0, 0x558C8},
    {"char/nin02/motbt.dat", 0x400C845C, 0x0, 0x7A080}, {"char/nin02/motrt.dat", 0x4004A9F0, 0x0, 0x2BACC},
    {"char/nin02/motrm.dat", 0x40021EB4, 0x0, 0x118F0}, {"char/nin02/motfm.dat", 0x40082C64, 0x0, 0x484F4},
    {"char/nin02/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin02/motes.dat", 0x400237BC, 0x0, 0x13898},
    {"char/nin02/motem.dat", 0x40062D70, 0x0, 0x373DC}, {"char/nin02/motec.dat", 0x40032BD8, 0x0, 0x20010},
    {"char/nin02/motpm.dat", 0x40078EE0, 0x0, 0x49DD4}, {"char/nin03/model0.dat", 0x40021A44, 0x0, 0x15E08},
    {"char/nin03/model1.dat", 0x40013E80, 0x0, 0xC09C}, {"char/nin03/motb.dat", 0x40111BC8, 0x0, 0xAE460},
    {"char/nin03/motr.dat", 0x40087BCC, 0x0, 0x51D60}, {"char/nin03/motf.dat", 0x40131100, 0x0, 0xB959C},
    {"char/nin03/motp.dat", 0x400A6764, 0x0, 0x68C0C}, {"char/nin03/motc.dat", 0x40012FBC, 0x0, 0xB8B4},
    {"char/nin03/mote.dat", 0x400D8264, 0x0, 0x7FB2C}, {"char/nin03/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin03/motbs.dat", 0x40097B24, 0x0, 0x5BFD4}, {"char/nin03/motbt.dat", 0x400DB6D8, 0x0, 0x8A5A8},
    {"char/nin03/motrt.dat", 0x4005C2A8, 0x0, 0x37D20}, {"char/nin03/motrm.dat", 0x40028810, 0x0, 0x166D8},
    {"char/nin03/motfm.dat", 0x400B49C8, 0x0, 0x6945C}, {"char/nin03/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin03/motes.dat", 0x40033FDC, 0x0, 0x1CBB8}, {"char/nin03/motem.dat", 0x400B0014, 0x0, 0x6799C},
    {"char/nin03/motec.dat", 0x4001FD7C, 0x0, 0x10980}, {"char/nin03/motpm.dat", 0x4007D1FC, 0x0, 0x4E52C},
    {"char/nin04/model0.dat", 0x4001DA50, 0x0, 0x14788}, {"char/nin04/model1.dat", 0x40012940, 0x0, 0xC298},
    {"char/nin04/motb.dat", 0x4013237C, 0x0, 0xB23F4}, {"char/nin04/motr.dat", 0x40081A98, 0x0, 0x4CB58},
    {"char/nin04/motf.dat", 0x40111B24, 0x0, 0x960A8}, {"char/nin04/motp.dat", 0x400A2B98, 0x0, 0x5F0C8},
    {"char/nin04/motc.dat", 0x40012EA4, 0x0, 0x9728}, {"char/nin04/mote.dat", 0x400E90EC, 0x0, 0x7A0E0},
    {"char/nin04/moto.dat", 0x40041E74, 0x0, 0x28DE4}, {"char/nin04/motbs.dat", 0x400C3950, 0x0, 0x6D9C4},
    {"char/nin04/motbt.dat", 0x400E86C4, 0x0, 0x85C5C}, {"char/nin04/motrt.dat", 0x400533EC, 0x0, 0x31060},
    {"char/nin04/motrm.dat", 0x40025F4C, 0x0, 0x13D14}, {"char/nin04/motfm.dat", 0x400B0F20, 0x0, 0x5D338},
    {"char/nin04/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin04/motes.dat", 0x40031884, 0x0, 0x16B50},
    {"char/nin04/motem.dat", 0x4008C71C, 0x0, 0x43DC0}, {"char/nin04/motec.dat", 0x400549C4, 0x0, 0x2FF4C},
    {"char/nin04/motpm.dat", 0x400809E8, 0x0, 0x4A090}, {"char/nin05/model0.dat", 0x40022118, 0x0, 0x187C0},
    {"char/nin05/model1.dat", 0x400123C0, 0x0, 0xBFF0}, {"char/nin05/motb.dat", 0x401105D8, 0x0, 0x9DEE4},
    {"char/nin05/motr.dat", 0x4007C9BC, 0x0, 0x4BF30}, {"char/nin05/motf.dat", 0x400E14AC, 0x0, 0x80610},
    {"char/nin05/motp.dat", 0x400998D8, 0x0, 0x5BACC}, {"char/nin05/motc.dat", 0x400106DC, 0x0, 0x8198},
    {"char/nin05/mote.dat", 0x4009FA28, 0x0, 0x539A0}, {"char/nin05/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin05/motbs.dat", 0x400A8E34, 0x0, 0x6014C}, {"char/nin05/motbt.dat", 0x400D54C0, 0x0, 0x7955C},
    {"char/nin05/motrt.dat", 0x400515E0, 0x0, 0x313A8}, {"char/nin05/motrm.dat", 0x400222F4, 0x0, 0x11BC4},
    {"char/nin05/motfm.dat", 0x4008C8EC, 0x0, 0x4B990}, {"char/nin05/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin05/motes.dat", 0x40027FD0, 0x0, 0x16A28}, {"char/nin05/motem.dat", 0x4007C894, 0x0, 0x41110},
    {"char/nin05/motec.dat", 0x400215A8, 0x0, 0xF608}, {"char/nin05/motpm.dat", 0x40078314, 0x0, 0x47044},
    {"char/nin06/model0.dat", 0x40018A20, 0x0, 0x12304}, {"char/nin06/model1.dat", 0x4000F780, 0x0, 0xAB70},
    {"char/nin06/motb.dat", 0x4013CF18, 0x0, 0xB1C0C}, {"char/nin06/motr.dat", 0x4007C0F4, 0x0, 0x43FEC},
    {"char/nin06/motf.dat", 0x40168A8E, 0x0, 0xC7B48}, {"char/nin06/motp.dat", 0x400CB844, 0x0, 0x70960},
    {"char/nin06/motc.dat", 0x400148AC, 0x0, 0xA648}, {"char/nin06/mote.dat", 0x400EE648, 0x0, 0x7AE00},
    {"char/nin06/moto.dat", 0x40047D12, 0x0, 0x2EC54}, {"char/nin06/motbs.dat", 0x400C2BF0, 0x0, 0x6A444},
    {"char/nin06/motbt.dat", 0x40101FDC, 0x0, 0x91AE8}, {"char/nin06/motrt.dat", 0x400539F4, 0x0, 0x2D7C0},
    {"char/nin06/motrm.dat", 0x40020FAC, 0x0, 0xFF98}, {"char/nin06/motfm.dat", 0x400C0E98, 0x0, 0x69510},
    {"char/nin06/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin06/motes.dat", 0x4002E910, 0x0, 0x16C4C},
    {"char/nin06/motem.dat", 0x4008244C, 0x0, 0x42898}, {"char/nin06/motec.dat", 0x40068A10, 0x0, 0x349DC},
    {"char/nin06/motpm.dat", 0x400A0264, 0x0, 0x59150}, {"char/nin07/model0.dat", 0x4001C328, 0x0, 0x1365C},
    {"char/nin07/model1.dat", 0x4000EAE0, 0x0, 0x8F28}, {"char/nin07/motb.dat", 0x4010FA88, 0x0, 0xA27D4},
    {"char/nin07/motr.dat", 0x40066668, 0x0, 0x3D364}, {"char/nin07/motf.dat", 0x400E652C, 0x0, 0x86F50},
    {"char/nin07/motp.dat", 0x4009AC90, 0x0, 0x59FFC}, {"char/nin07/motc.dat", 0x4000E7B8, 0x0, 0x6DB8},
    {"char/nin07/mote.dat", 0x4008726C, 0x0, 0x46644}, {"char/nin07/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin07/motbs.dat", 0x400A53A0, 0x0, 0x630CC}, {"char/nin07/motbt.dat", 0x400D6FAC, 0x0, 0x7DF0C},
    {"char/nin07/motrt.dat", 0x40044700, 0x0, 0x29814}, {"char/nin07/motrm.dat", 0x4001C324, 0x0, 0xF15C},
    {"char/nin07/motfm.dat", 0x400886A4, 0x0, 0x4B898}, {"char/nin07/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin07/motes.dat", 0x40022B8C, 0x0, 0x12974}, {"char/nin07/motem.dat", 0x40063D64, 0x0, 0x34018},
    {"char/nin07/motec.dat", 0x4001C110, 0x0, 0xC51C}, {"char/nin07/motpm.dat", 0x40076714, 0x0, 0x4493C},
    {"char/nin08/model0.dat", 0x4001D77C, 0x0, 0x14104}, {"char/nin08/model1.dat", 0x400103C0, 0x0, 0x9A1C},
    {"char/nin08/motb.dat", 0x40117B00, 0x0, 0xA6F84}, {"char/nin08/motr.dat", 0x4006BCEC, 0x0, 0x40324},
    {"char/nin08/motf.dat", 0x400D98F8, 0x0, 0x7FB74}, {"char/nin08/motp.dat", 0x40093A58, 0x0, 0x58A8C},
    {"char/nin08/motc.dat", 0x4000E7B8, 0x0, 0x6DB8}, {"char/nin08/mote.dat", 0x4007CFC8, 0x0, 0x40EC8},
    {"char/nin08/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin08/motbs.dat", 0x400AB488, 0x0, 0x661EC},
    {"char/nin08/motbt.dat", 0x400E19AC, 0x0, 0x845D0}, {"char/nin08/motrt.dat", 0x4003FADC, 0x0, 0x26A5C},
    {"char/nin08/motrm.dat", 0x4001999C, 0x0, 0xDA24}, {"char/nin08/motfm.dat", 0x4007BA70, 0x0, 0x44304},
    {"char/nin08/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin08/motes.dat", 0x40016644, 0x0, 0xA0DC},
    {"char/nin08/motem.dat", 0x4005C0D0, 0x0, 0x2FB84}, {"char/nin08/motec.dat", 0x4001F4FC, 0x0, 0xE1F0},
    {"char/nin08/motpm.dat", 0x400709A4, 0x0, 0x44690}, {"char/nin09/model0.dat", 0x40018B54, 0x0, 0x12A70},
    {"char/nin09/model1.dat", 0x4000D540, 0x0, 0x9CC0}, {"char/nin09/motb.dat", 0x40107C04, 0x0, 0x9D8F4},
    {"char/nin09/motr.dat", 0x400B8928, 0x0, 0x74F60}, {"char/nin09/motf.dat", 0x40151EC8, 0x0, 0xC9210},
    {"char/nin09/motp.dat", 0x400A1FFC, 0x0, 0x62E00}, {"char/nin09/motc.dat", 0x400168E4, 0x0, 0xAF00},
    {"char/nin09/mote.dat", 0x400DD0B8, 0x0, 0x78630}, {"char/nin09/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin09/motbs.dat", 0x400A4474, 0x0, 0x5F184}, {"char/nin09/motbt.dat", 0x400D4484, 0x0, 0x7D28C},
    {"char/nin09/motrt.dat", 0x4008874C, 0x0, 0x57EDC}, {"char/nin09/motrm.dat", 0x4002F2D8, 0x0, 0x1BCEC},
    {"char/nin09/motfm.dat", 0x400CCDA4, 0x0, 0x71998}, {"char/nin09/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin09/motes.dat", 0x4003275C, 0x0, 0x1A2A0}, {"char/nin09/motem.dat", 0x40089B0C, 0x0, 0x497A4},
    {"char/nin09/motec.dat", 0x4004B5A0, 0x0, 0x285D0}, {"char/nin09/motpm.dat", 0x400853B4, 0x0, 0x5016C},
    {"char/nin10/model0.dat", 0x40020F10, 0x0, 0x147E0}, {"char/nin10/model1.dat", 0x400124A0, 0x0, 0xC3F4},
    {"char/nin10/motb.dat", 0x400F9290, 0x0, 0x96FD0}, {"char/nin10/motr.dat", 0x4006B574, 0x0, 0x3CF38},
    {"char/nin10/motf.dat", 0x400EE1BC, 0x0, 0x87D8C}, {"char/nin10/motp.dat", 0x400AB2C4, 0x0, 0x68094},
    {"char/nin10/motc.dat", 0x40010A54, 0x0, 0x7F68}, {"char/nin10/mote.dat", 0x400E1784, 0x0, 0x7F724},
    {"char/nin10/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin10/motbs.dat", 0x40091F94, 0x0, 0x56A60},
    {"char/nin10/motbt.dat", 0x400BE518, 0x0, 0x73388}, {"char/nin10/motrt.dat", 0x40047DD8, 0x0, 0x29650},
    {"char/nin10/motrm.dat", 0x4001C698, 0x0, 0xE3C8}, {"char/nin10/motfm.dat", 0x40086AF0, 0x0, 0x47900},
    {"char/nin10/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin10/motes.dat", 0x400308B8, 0x0, 0x1A5FC},
    {"char/nin10/motem.dat", 0x40076A98, 0x0, 0x3FAD4}, {"char/nin10/motec.dat", 0x40056B08, 0x0, 0x305E4},
    {"char/nin10/motpm.dat", 0x4007A8D4, 0x0, 0x499BC}, {"char/nin11/model0.dat", 0x4001F64C, 0x0, 0x17088},
    {"char/nin11/model1.dat", 0x40012BE0, 0x0, 0xCC14}, {"char/nin11/motb.dat", 0x400E6588, 0x0, 0x8F334},
    {"char/nin11/motr.dat", 0x40067440, 0x0, 0x3F104}, {"char/nin11/motf.dat", 0x400DE890, 0x0, 0x84AB0},
    {"char/nin11/motp.dat", 0x40092E84, 0x0, 0x5A534}, {"char/nin11/motc.dat", 0x4000FC7C, 0x0, 0x8638},
    {"char/nin11/mote.dat", 0x400BE42C, 0x0, 0x6D45C}, {"char/nin11/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin11/motbs.dat", 0x4008E150, 0x0, 0x578B0}, {"char/nin11/motbt.dat", 0x400BA6DC, 0x0, 0x7140C},
    {"char/nin11/motrt.dat", 0x400454DC, 0x0, 0x29F28}, {"char/nin11/motrm.dat", 0x40020BD4, 0x0, 0x12240},
    {"char/nin11/motfm.dat", 0x40088D90, 0x0, 0x4D564}, {"char/nin11/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin11/motes.dat", 0x40035530, 0x0, 0x1D674}, {"char/nin11/motem.dat", 0x40093360, 0x0, 0x538BC},
    {"char/nin11/motec.dat", 0x40024AAC, 0x0, 0x13A1C}, {"char/nin11/motpm.dat", 0x40073F90, 0x0, 0x45BD0},
    {"char/nin12/model0.dat", 0x40020FDC, 0x0, 0x17938}, {"char/nin12/model1.dat", 0x4000DFC0, 0x0, 0xA1FC},
    {"char/nin12/motb.dat", 0x40104EE0, 0x0, 0x9854C}, {"char/nin12/motr.dat", 0x4009AEF8, 0x0, 0x5A6AC},
    {"char/nin12/motf.dat", 0x40119934, 0x0, 0x9E218}, {"char/nin12/motp.dat", 0x400A1054, 0x0, 0x5F8A4},
    {"char/nin12/motc.dat", 0x400134A4, 0x0, 0x9148}, {"char/nin12/mote.dat", 0x40093E94, 0x0, 0x48400},
    {"char/nin12/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin12/motbs.dat", 0x400A18B4, 0x0, 0x5CD34},
    {"char/nin12/motbt.dat", 0x400C7D2C, 0x0, 0x70F4C}, {"char/nin12/motrt.dat", 0x4007BD40, 0x0, 0x495C0},
    {"char/nin12/motrm.dat", 0x400454C4, 0x0, 0x23B4C}, {"char/nin12/motfm.dat", 0x400B3964, 0x0, 0x6004C},
    {"char/nin12/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin12/motes.dat", 0x40024D38, 0x0, 0x1112C},
    {"char/nin12/motem.dat", 0x40067F14, 0x0, 0x32FC0}, {"char/nin12/motec.dat", 0x40026204, 0x0, 0x113EC},
    {"char/nin12/motpm.dat", 0x4008892C, 0x0, 0x514F0}, {"char/nin13/model0.dat", 0x400195B0, 0x0, 0xF888},
    {"char/nin13/model1.dat", 0x4000E380, 0x0, 0x9378}, {"char/nin13/motb.dat", 0x400EF6F4, 0x0, 0x87E20},
    {"char/nin13/motr.dat", 0x40072704, 0x0, 0x451F4}, {"char/nin13/motf.dat", 0x400EBFF4, 0x0, 0x87764},
    {"char/nin13/motp.dat", 0x40089EA0, 0x0, 0x52F04}, {"char/nin13/motc.dat", 0x400141B4, 0x0, 0xA2C8},
    {"char/nin13/mote.dat", 0x40094FF8, 0x0, 0x4F18C}, {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs.dat", 0x4009616C, 0x0, 0x52220}, {"char/nin13/motbt.dat", 0x400C5080, 0x0, 0x6ED60},
    {"char/nin13/motrt.dat", 0x4005176C, 0x0, 0x30F20}, {"char/nin13/motrm.dat", 0x4001DED8, 0x0, 0xF9A0},
    {"char/nin13/motfm.dat", 0x40098430, 0x0, 0x52CC8}, {"char/nin13/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin13/motes.dat", 0x40024050, 0x0, 0x12908}, {"char/nin13/motem.dat", 0x4006A1CC, 0x0, 0x38C18},
    {"char/nin13/motec.dat", 0x40026AA8, 0x0, 0x11794}, {"char/nin13/motpm.dat", 0x40070630, 0x0, 0x434F4},
    {"char/nin14/model0.dat", 0x40015CE0, 0x0, 0xE0D0}, {"char/nin14/model1.dat", 0x40010700, 0x0, 0x9E1C},
    {"char/nin14/motb.dat", 0x40154778, 0x0, 0x8BE88}, {"char/nin14/motr.dat", 0x4007F278, 0x0, 0x35D84},
    {"char/nin14/motf.dat", 0x4012CA1C, 0x0, 0x861DC}, {"char/nin14/motp.dat", 0x400A8F9C, 0x0, 0x4CE10},
    {"char/nin14/motc.dat", 0x40019014, 0x0, 0xAF08}, {"char/nin14/mote.dat", 0x400BBE68, 0x0, 0x4AB50},
    {"char/nin14/moto.dat", 0x400338F0, 0x0, 0x1FCB0}, {"char/nin14/motbs.dat", 0x400C4404, 0x0, 0x4C890},
    {"char/nin14/motbt.dat", 0x401286C4, 0x0, 0x78574}, {"char/nin14/motrt.dat", 0x4007973C, 0x0, 0x3346C},
    {"char/nin14/motrm.dat", 0x40031838, 0x0, 0x141E8}, {"char/nin14/motfm.dat", 0x400C2CC0, 0x0, 0x536A8},
    {"char/nin14/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin14/motes.dat", 0x40034FAC, 0x0, 0x14150},
    {"char/nin14/motem.dat", 0x400943AC, 0x0, 0x3BBA8}, {"char/nin14/motec.dat", 0x400224C0, 0x0, 0xCC9C},
    {"char/nin14/motpm.dat", 0x400A5C48, 0x0, 0x4B294}, {"char/nin15/model0.dat", 0x40019EF0, 0x0, 0x10BDC},
    {"char/nin15/model1.dat", 0x400118C0, 0x0, 0xA8D8}, {"char/nin15/motb.dat", 0x40126028, 0x0, 0xAD834},
    {"char/nin15/motr.dat", 0x4008C048, 0x0, 0x52820}, {"char/nin15/motf.dat", 0x4013496C, 0x0, 0xB4438},
    {"char/nin15/motp.dat", 0x400AB858, 0x0, 0x691C4}, {"char/nin15/motc.dat", 0x400190E8, 0x0, 0xE258},
    {"char/nin15/mote.dat", 0x400A9A90, 0x0, 0x5FFE0}, {"char/nin15/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin15/motbs.dat", 0x400B5FB8, 0x0, 0x6A600}, {"char/nin15/motbt.dat", 0x400F0C14, 0x0, 0x8C2A0},
    {"char/nin15/motrt.dat", 0x400622F8, 0x0, 0x3919C}, {"char/nin15/motrm.dat", 0x400267BC, 0x0, 0x14688},
    {"char/nin15/motfm.dat", 0x400B9E90, 0x0, 0x67DE4}, {"char/nin15/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin15/motes.dat", 0x40028F0C, 0x0, 0x17220}, {"char/nin15/motem.dat", 0x40078D24, 0x0, 0x44850},
    {"char/nin15/motec.dat", 0x40027374, 0x0, 0x12BB8}, {"char/nin15/motpm.dat", 0x4008B838, 0x0, 0x552E4},
    {"char/nin16/model0.dat", 0x40016320, 0x0, 0xE1B8}, {"char/nin16/model1.dat", 0x40012C40, 0x0, 0xB6EC},
    {"char/nin16/motb.dat", 0x400FF80C, 0x0, 0x8E938}, {"char/nin16/motr.dat", 0x40070840, 0x0, 0x3FCE8},
    {"char/nin16/motf.dat", 0x4010B5D0, 0x0, 0x90E6C}, {"char/nin16/motp.dat", 0x400997A4, 0x0, 0x53410},
    {"char/nin16/motc.dat", 0x400166A4, 0x0, 0xA878}, {"char/nin16/mote.dat", 0x4008C894, 0x0, 0x44A10},
    {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin16/motbs.dat", 0x400A2460, 0x0, 0x56EEC},
    {"char/nin16/motbt.dat", 0x400CCDD4, 0x0, 0x71018}, {"char/nin16/motrt.dat", 0x4004E51C, 0x0, 0x2BC28},
    {"char/nin16/motrm.dat", 0x40023648, 0x0, 0x12090}, {"char/nin16/motfm.dat", 0x400A5574, 0x0, 0x547BC},
    {"char/nin16/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin16/motes.dat", 0x40025C04, 0x0, 0x11890},
    {"char/nin16/motem.dat", 0x40060CEC, 0x0, 0x2FA5C}, {"char/nin16/motec.dat", 0x40023608, 0x0, 0xEFA0},
    {"char/nin16/motpm.dat", 0x4007F2C4, 0x0, 0x44BE0}, {"char/nin17/model0.dat", 0x4001D724, 0x0, 0x12518},
    {"char/nin17/model1.dat", 0x40012F00, 0x0, 0xAB08}, {"char/nin17/motb.dat", 0x40116F08, 0x0, 0xAD338},
    {"char/nin17/motr.dat", 0x40084C24, 0x0, 0x53D9C}, {"char/nin17/motf.dat", 0x40135798, 0x0, 0xB8394},
    {"char/nin17/motp.dat", 0x400AADDC, 0x0, 0x6CCDC}, {"char/nin17/motc.dat", 0x4001C178, 0x0, 0xF070},
    {"char/nin17/mote.dat", 0x4009FD44, 0x0, 0x59D14}, {"char/nin17/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin17/motbs.dat", 0x400A7920, 0x0, 0x65C10}, {"char/nin17/motbt.dat", 0x400E9BD8, 0x0, 0x8FE10},
    {"char/nin17/motrt.dat", 0x40060FF0, 0x0, 0x3D40C}, {"char/nin17/motrm.dat", 0x40021838, 0x0, 0x124B0},
    {"char/nin17/motfm.dat", 0x400AB3E4, 0x0, 0x61F70}, {"char/nin17/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin17/motes.dat", 0x4002D7C4, 0x0, 0x18638}, {"char/nin17/motem.dat", 0x40074AAC, 0x0, 0x41518},
    {"char/nin17/motec.dat", 0x40024294, 0x0, 0x11B30}, {"char/nin17/motpm.dat", 0x4008A608, 0x0, 0x585B8},
    {"char/nin18/model0.dat", 0x40017DE0, 0x0, 0x10298}, {"char/nin18/model1.dat", 0x4000F020, 0x0, 0x8B10},
    {"char/nin18/motb.dat", 0x400DAAA8, 0x0, 0x7AA20}, {"char/nin18/motr.dat", 0x40061E2C, 0x0, 0x3B288},
    {"char/nin18/motf.dat", 0x400F2DE8, 0x0, 0x9193C}, {"char/nin18/motp.dat", 0x4008BA4C, 0x0, 0x4EDD0},
    {"char/nin18/motc.dat", 0x4001759C, 0x0, 0xCE34}, {"char/nin18/mote.dat", 0x400902F4, 0x0, 0x48998},
    {"char/nin18/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin18/motbs.dat", 0x40083B34, 0x0, 0x4AA34},
    {"char/nin18/motbt.dat", 0x400B496C, 0x0, 0x65A40}, {"char/nin18/motrt.dat", 0x40044404, 0x0, 0x29CC4},
    {"char/nin18/motrm.dat", 0x4001BFB0, 0x0, 0xF618}, {"char/nin18/motfm.dat", 0x40090A20, 0x0, 0x51B98},
    {"char/nin18/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin18/motes.dat", 0x4002B970, 0x0, 0x15D70},
    {"char/nin18/motem.dat", 0x4006C460, 0x0, 0x36D80}, {"char/nin18/motec.dat", 0x4001D874, 0x0, 0xC284},
    {"char/nin18/motpm.dat", 0x40071AF0, 0x0, 0x40218}, {"char/nin19/model0.dat", 0x4001ABB8, 0x0, 0x1390C},
    {"char/nin19/model1.dat", 0x4000D5C0, 0x0, 0x8CF0}, {"char/nin19/motb.dat", 0x40101EE8, 0x0, 0x961F4},
    {"char/nin19/motr.dat", 0x40079200, 0x0, 0x48440}, {"char/nin19/motf.dat", 0x400E8CEC, 0x0, 0x8A344},
    {"char/nin19/motp.dat", 0x4009BE4C, 0x0, 0x5D480}, {"char/nin19/motc.dat", 0x4000D450, 0x0, 0x74AC},
    {"char/nin19/mote.dat", 0x40076AB0, 0x0, 0x3CB84}, {"char/nin19/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin19/motbs.dat", 0x400950D0, 0x0, 0x55BA4}, {"char/nin19/motbt.dat", 0x400D9190, 0x0, 0x7EA58},
    {"char/nin19/motrt.dat", 0x4004C4EC, 0x0, 0x2D318}, {"char/nin19/motrm.dat", 0x4001D8DC, 0x0, 0xFA14},
    {"char/nin19/motfm.dat", 0x400865F0, 0x0, 0x4B7A8}, {"char/nin19/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin19/motes.dat", 0x40024D68, 0x0, 0x12400}, {"char/nin19/motem.dat", 0x4004F114, 0x0, 0x27734},
    {"char/nin19/motec.dat", 0x4001E6D4, 0x0, 0xDF94}, {"char/nin19/motpm.dat", 0x4007E95C, 0x0, 0x4B314},
    {"char/nin20/model0.dat", 0x40022D3C, 0x0, 0x19184}, {"char/nin20/model1.dat", 0x4000FD40, 0x0, 0xB93C},
    {"char/nin20/motb.dat", 0x4010D3F0, 0x0, 0x96260}, {"char/nin20/motr.dat", 0x40070C74, 0x0, 0x40B74},
    {"char/nin20/motf.dat", 0x4010A880, 0x0, 0x8BDC4}, {"char/nin20/motp.dat", 0x4008BAF0, 0x0, 0x4FA1C},
    {"char/nin20/motc.dat", 0x4001396C, 0x0, 0x9320}, {"char/nin20/mote.dat", 0x4008AF98, 0x0, 0x421C4},
    {"char/nin20/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin20/motbs.dat", 0x4008CB38, 0x0, 0x4AE80},
    {"char/nin20/motbt.dat", 0x400E3B50, 0x0, 0x7ECDC}, {"char/nin20/motrt.dat", 0x4004EE38, 0x0, 0x2CF3C},
    {"char/nin20/motrm.dat", 0x40021FD0, 0x0, 0x1206C}, {"char/nin20/motfm.dat", 0x400A16DC, 0x0, 0x501F8},
    {"char/nin20/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin20/motes.dat", 0x4002324C, 0x0, 0xFFB0},
    {"char/nin20/motem.dat", 0x400670B8, 0x0, 0x30B0C}, {"char/nin20/motec.dat", 0x40020080, 0x0, 0xDC28},
    {"char/nin20/motpm.dat", 0x40072C38, 0x0, 0x4023C}, {"char/nin21/model0.dat", 0x4001881C, 0x0, 0x10B50},
    {"char/nin21/model1.dat", 0x4000F500, 0x0, 0x9DA8}, {"char/nin21/motb.dat", 0x4012453C, 0x0, 0xA4390},
    {"char/nin21/motr.dat", 0x40082A20, 0x0, 0x450B4}, {"char/nin21/motf.dat", 0x40110178, 0x0, 0x931C8},
    {"char/nin21/motp.dat", 0x400A61F8, 0x0, 0x5ABAC}, {"char/nin21/motc.dat", 0x40014210, 0x0, 0x9180},
    {"char/nin21/mote.dat", 0x400BE25C, 0x0, 0x631D8}, {"char/nin21/moto.dat", 0x4004F674, 0x0, 0x2E878},
    {"char/nin21/motbs.dat", 0x400B3CE8, 0x0, 0x61BE4}, {"char/nin21/motbt.dat", 0x400DFDF0, 0x0, 0x7AF30},
    {"char/nin21/motrt.dat", 0x40058578, 0x0, 0x2E368}, {"char/nin21/motrm.dat", 0x40023878, 0x0, 0x11438},
    {"char/nin21/motfm.dat", 0x4009152C, 0x0, 0x48EC4}, {"char/nin21/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin21/motes.dat", 0x4002D680, 0x0, 0x171F0}, {"char/nin21/motem.dat", 0x400937B4, 0x0, 0x4E564},
    {"char/nin21/motec.dat", 0x40027844, 0x0, 0x11304}, {"char/nin21/motpm.dat", 0x40084428, 0x0, 0x48514},
    {"char/nin22/model0.dat", 0x400176FC, 0x0, 0xFEA4}, {"char/nin22/model1.dat", 0x4000F500, 0x0, 0x9D94},
    {"char/nin21/motb.dat", 0x4012453C, 0x0, 0xA4390}, {"char/nin21/motr.dat", 0x40082A20, 0x0, 0x450B4},
    {"char/nin21/motf.dat", 0x40110178, 0x0, 0x931C8}, {"char/nin21/motp.dat", 0x400A61F8, 0x0, 0x5ABAC},
    {"char/nin21/motc.dat", 0x40014210, 0x0, 0x9180}, {"char/nin21/mote.dat", 0x400BE25C, 0x0, 0x631D8},
    {"char/nin21/moto.dat", 0x4004F674, 0x0, 0x2E878}, {"char/nin21/motbs.dat", 0x400B3CE8, 0x0, 0x61BE4},
    {"char/nin21/motbt.dat", 0x400DFDF0, 0x0, 0x7AF30}, {"char/nin21/motrt.dat", 0x40058578, 0x0, 0x2E368},
    {"char/nin21/motrm.dat", 0x40023878, 0x0, 0x11438}, {"char/nin21/motfm.dat", 0x4009152C, 0x0, 0x48EC4},
    {"char/nin21/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin21/motes.dat", 0x4002D680, 0x0, 0x171F0},
    {"char/nin21/motem.dat", 0x400937B4, 0x0, 0x4E564}, {"char/nin21/motec.dat", 0x40027844, 0x0, 0x11304},
    {"char/nin21/motpm.dat", 0x40084428, 0x0, 0x48514}, {"char/nin23/model0.dat", 0x400176FC, 0x0, 0xFEA4},
    {"char/nin23/model1.dat", 0x4000F500, 0x0, 0x9D90}, {"char/nin21/motb.dat", 0x4012453C, 0x0, 0xA4390},
    {"char/nin21/motr.dat", 0x40082A20, 0x0, 0x450B4}, {"char/nin21/motf.dat", 0x40110178, 0x0, 0x931C8},
    {"char/nin21/motp.dat", 0x400A61F8, 0x0, 0x5ABAC}, {"char/nin21/motc.dat", 0x40014210, 0x0, 0x9180},
    {"char/nin21/mote.dat", 0x400BE25C, 0x0, 0x631D8}, {"char/nin21/moto.dat", 0x4004F674, 0x0, 0x2E878},
    {"char/nin21/motbs.dat", 0x400B3CE8, 0x0, 0x61BE4}, {"char/nin21/motbt.dat", 0x400DFDF0, 0x0, 0x7AF30},
    {"char/nin21/motrt.dat", 0x40058578, 0x0, 0x2E368}, {"char/nin21/motrm.dat", 0x40023878, 0x0, 0x11438},
    {"char/nin21/motfm.dat", 0x4009152C, 0x0, 0x48EC4}, {"char/nin21/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin21/motes.dat", 0x4002D680, 0x0, 0x171F0}, {"char/nin21/motem.dat", 0x400937B4, 0x0, 0x4E564},
    {"char/nin21/motec.dat", 0x40027844, 0x0, 0x11304}, {"char/nin21/motpm.dat", 0x40084428, 0x0, 0x48514},
    {"char/nin24/model0.dat", 0x40011810, 0x0, 0xBAFC}, {"char/nin24/model1.dat", 0x4000BC80, 0x0, 0x7764},
    {"char/nin24/motb.dat", 0x4011C51C, 0x0, 0xA1BA4}, {"char/nin24/motr.dat", 0x400732B8, 0x0, 0x432D8},
    {"char/nin24/motf.dat", 0x400ECA2C, 0x0, 0x83E64}, {"char/nin24/motp.dat", 0x4009A664, 0x0, 0x57A54},
    {"char/nin24/motc.dat", 0x4000DEF8, 0x0, 0x66DC}, {"char/nin24/mote.dat", 0x400956A8, 0x0, 0x4AAD8},
    {"char/nin24/moto.dat", 0x4009C7A4, 0x0, 0x5C22C}, {"char/nin24/motbs.dat", 0x400AE2B0, 0x0, 0x609E0},
    {"char/nin24/motbt.dat", 0x400D85CC, 0x0, 0x79608}, {"char/nin24/motrt.dat", 0x4004BE48, 0x0, 0x2BA30},
    {"char/nin24/motrm.dat", 0x4001A5AC, 0x0, 0xD794}, {"char/nin24/motfm.dat", 0x40090514, 0x0, 0x4AA8C},
    {"char/nin24/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin24/motes.dat", 0x400240C4, 0x0, 0x11A08},
    {"char/nin24/motem.dat", 0x400735D8, 0x0, 0x3972C}, {"char/nin24/motec.dat", 0x400201E4, 0x0, 0xE91C},
    {"char/nin24/motpm.dat", 0x40075470, 0x0, 0x42EC8}, {"char/nin25/model0.dat", 0x40011810, 0x0, 0xBB1C},
    {"char/nin25/model1.dat", 0x4000BC80, 0x0, 0x7784}, {"char/nin24/motb.dat", 0x4011C51C, 0x0, 0xA1BA4},
    {"char/nin24/motr.dat", 0x400732B8, 0x0, 0x432D8}, {"char/nin24/motf.dat", 0x400ECA2C, 0x0, 0x83E64},
    {"char/nin24/motp.dat", 0x4009A664, 0x0, 0x57A54}, {"char/nin24/motc.dat", 0x4000DEF8, 0x0, 0x66DC},
    {"char/nin24/mote.dat", 0x400956A8, 0x0, 0x4AAD8}, {"char/nin24/moto.dat", 0x4009C7A4, 0x0, 0x5C22C},
    {"char/nin24/motbs.dat", 0x400AE2B0, 0x0, 0x609E0}, {"char/nin24/motbt.dat", 0x400D85CC, 0x0, 0x79608},
    {"char/nin24/motrt.dat", 0x4004BE48, 0x0, 0x2BA30}, {"char/nin24/motrm.dat", 0x4001A5AC, 0x0, 0xD794},
    {"char/nin24/motfm.dat", 0x40090514, 0x0, 0x4AA8C}, {"char/nin24/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin24/motes.dat", 0x400240C4, 0x0, 0x11A08}, {"char/nin24/motem.dat", 0x400735D8, 0x0, 0x3972C},
    {"char/nin24/motec.dat", 0x400201E4, 0x0, 0xE91C}, {"char/nin24/motpm.dat", 0x40075470, 0x0, 0x42EC8},
    {"char/nin26/model0.dat", 0x40011810, 0x0, 0xBB48}, {"char/nin26/model1.dat", 0x4000BC80, 0x0, 0x77B0},
    {"char/nin24/motb.dat", 0x4011C51C, 0x0, 0xA1BA4}, {"char/nin24/motr.dat", 0x400732B8, 0x0, 0x432D8},
    {"char/nin24/motf.dat", 0x400ECA2C, 0x0, 0x83E64}, {"char/nin24/motp.dat", 0x4009A664, 0x0, 0x57A54},
    {"char/nin24/motc.dat", 0x4000DEF8, 0x0, 0x66DC}, {"char/nin24/mote.dat", 0x400956A8, 0x0, 0x4AAD8},
    {"char/nin24/moto.dat", 0x4009C7A4, 0x0, 0x5C22C}, {"char/nin24/motbs.dat", 0x400AE2B0, 0x0, 0x609E0},
    {"char/nin24/motbt.dat", 0x400D85CC, 0x0, 0x79608}, {"char/nin24/motrt.dat", 0x4004BE48, 0x0, 0x2BA30},
    {"char/nin24/motrm.dat", 0x4001A5AC, 0x0, 0xD794}, {"char/nin24/motfm.dat", 0x40090514, 0x0, 0x4AA8C},
    {"char/nin24/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin24/motes.dat", 0x400240C4, 0x0, 0x11A08},
    {"char/nin24/motem.dat", 0x400735D8, 0x0, 0x3972C}, {"char/nin24/motec.dat", 0x400201E4, 0x0, 0xE91C},
    {"char/nin24/motpm.dat", 0x40075470, 0x0, 0x42EC8}, {"char/nin27/model0.dat", 0x4001A71C, 0x0, 0x1128C},
    {"char/nin27/model1.dat", 0x4000F8E0, 0x0, 0x98E4}, {"char/nin27/motb.dat", 0x400D9004, 0x0, 0x7DC34},
    {"char/nin27/motr.dat", 0x4005828C, 0x0, 0x318E8}, {"char/nin27/motf.dat", 0x400E77C8, 0x0, 0x84D44},
    {"char/nin27/motp.dat", 0x40071294, 0x0, 0x3E188}, {"char/nin27/motc.dat", 0x40011370, 0x0, 0x8FA8},
    {"char/nin27/mote.dat", 0x40077E54, 0x0, 0x3C340}, {"char/nin27/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin27/motbs.dat", 0x40089DEC, 0x0, 0x4C700}, {"char/nin27/motbt.dat", 0x400B74D8, 0x0, 0x69C9C},
    {"char/nin27/motrt.dat", 0x4003EDC8, 0x0, 0x21E78}, {"char/nin27/motrm.dat", 0x4001D924, 0x0, 0xE02C},
    {"char/nin27/motfm.dat", 0x40084518, 0x0, 0x4750C}, {"char/nin27/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin27/motes.dat", 0x40020AD0, 0x0, 0xF47C}, {"char/nin27/motem.dat", 0x4005013C, 0x0, 0x274E4},
    {"char/nin27/motec.dat", 0x40021F9C, 0x0, 0xFB58}, {"char/nin27/motpm.dat", 0x4005E514, 0x0, 0x33954},
    {"char/nin28/model0.dat", 0x4001CE58, 0x0, 0x132DC}, {"char/nin28/model1.dat", 0x4000FE80, 0x0, 0xA0FC},
    {"char/nin28/motb.dat", 0x400F38AC, 0x0, 0x848BC}, {"char/nin28/motr.dat", 0x4006DC14, 0x0, 0x3DA58},
    {"char/nin28/motf.dat", 0x401076B0, 0x0, 0x97430}, {"char/nin28/motp.dat", 0x40089EA0, 0x0, 0x4D280},
    {"char/nin28/motc.dat", 0x400141B4, 0x0, 0x9724}, {"char/nin28/mote.dat", 0x4009A9F4, 0x0, 0x4C6B4},
    {"char/nin28/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin28/motbs.dat", 0x400A0788, 0x0, 0x56398},
    {"char/nin28/motbt.dat", 0x400C9238, 0x0, 0x6CF14}, {"char/nin28/motrt.dat", 0x40055184, 0x0, 0x303B4},
    {"char/nin28/motrm.dat", 0x40027E0C, 0x0, 0x144D4}, {"char/nin28/motfm.dat", 0x4009E0C0, 0x0, 0x55EF0},
    {"char/nin28/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin28/motes.dat", 0x4002CAC0, 0x0, 0x15C1C},
    {"char/nin28/motem.dat", 0x4006D92C, 0x0, 0x35D1C}, {"char/nin28/motec.dat", 0x40026AA8, 0x0, 0x10FC8},
    {"char/nin28/motpm.dat", 0x40070630, 0x0, 0x3F0AC}, {"char/nin29/model0.dat", 0x400195B0, 0x0, 0xF9DC},
    {"char/nin29/model1.dat", 0x4000E380, 0x0, 0x961C}, {"char/nin13/motb.dat", 0x400EF6F4, 0x0, 0x87E20},
    {"char/nin13/motr.dat", 0x40072704, 0x0, 0x451F4}, {"char/nin13/motf.dat", 0x400EBFF4, 0x0, 0x87764},
    {"char/nin13/motp.dat", 0x40089EA0, 0x0, 0x52F04}, {"char/nin13/motc.dat", 0x400141B4, 0x0, 0xA2C8},
    {"char/nin13/mote.dat", 0x40094FF8, 0x0, 0x4F18C}, {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs.dat", 0x4009616C, 0x0, 0x52220}, {"char/nin13/motbt.dat", 0x400C5080, 0x0, 0x6ED60},
    {"char/nin13/motrt.dat", 0x4005176C, 0x0, 0x30F20}, {"char/nin13/motrm.dat", 0x4001DED8, 0x0, 0xF9A0},
    {"char/nin13/motfm.dat", 0x40098430, 0x0, 0x52CC8}, {"char/nin13/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin13/motes.dat", 0x40024050, 0x0, 0x12908}, {"char/nin13/motem.dat", 0x4006A1CC, 0x0, 0x38C18},
    {"char/nin13/motec.dat", 0x40026AA8, 0x0, 0x11794}, {"char/nin13/motpm.dat", 0x40070630, 0x0, 0x434F4},
    {"char/nin30/model0.dat", 0x400195B0, 0x0, 0xF9BC}, {"char/nin30/model1.dat", 0x4000E380, 0x0, 0x9368},
    {"char/nin13/motb.dat", 0x400EF6F4, 0x0, 0x87E20}, {"char/nin13/motr.dat", 0x40072704, 0x0, 0x451F4},
    {"char/nin13/motf.dat", 0x400EBFF4, 0x0, 0x87764}, {"char/nin13/motp.dat", 0x40089EA0, 0x0, 0x52F04},
    {"char/nin13/motc.dat", 0x400141B4, 0x0, 0xA2C8}, {"char/nin13/mote.dat", 0x40094FF8, 0x0, 0x4F18C},
    {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin13/motbs.dat", 0x4009616C, 0x0, 0x52220},
    {"char/nin13/motbt.dat", 0x400C5080, 0x0, 0x6ED60}, {"char/nin13/motrt.dat", 0x4005176C, 0x0, 0x30F20},
    {"char/nin13/motrm.dat", 0x4001DED8, 0x0, 0xF9A0}, {"char/nin13/motfm.dat", 0x40098430, 0x0, 0x52CC8},
    {"char/nin13/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin13/motes.dat", 0x40024050, 0x0, 0x12908},
    {"char/nin13/motem.dat", 0x4006A1CC, 0x0, 0x38C18}, {"char/nin13/motec.dat", 0x40026AA8, 0x0, 0x11794},
    {"char/nin13/motpm.dat", 0x40070630, 0x0, 0x434F4}, {"char/nin31/model0.dat", 0x400195B0, 0x0, 0xF8B0},
    {"char/nin31/model1.dat", 0x4000E380, 0x0, 0x926C}, {"char/nin13/motb.dat", 0x400EF6F4, 0x0, 0x87E20},
    {"char/nin13/motr.dat", 0x40072704, 0x0, 0x451F4}, {"char/nin13/motf.dat", 0x400EBFF4, 0x0, 0x87764},
    {"char/nin13/motp.dat", 0x40089EA0, 0x0, 0x52F04}, {"char/nin13/motc.dat", 0x400141B4, 0x0, 0xA2C8},
    {"char/nin13/mote.dat", 0x40094FF8, 0x0, 0x4F18C}, {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs.dat", 0x4009616C, 0x0, 0x52220}, {"char/nin13/motbt.dat", 0x400C5080, 0x0, 0x6ED60},
    {"char/nin13/motrt.dat", 0x4005176C, 0x0, 0x30F20}, {"char/nin13/motrm.dat", 0x4001DED8, 0x0, 0xF9A0},
    {"char/nin13/motfm.dat", 0x40098430, 0x0, 0x52CC8}, {"char/nin13/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin13/motes.dat", 0x40024050, 0x0, 0x12908}, {"char/nin13/motem.dat", 0x4006A1CC, 0x0, 0x38C18},
    {"char/nin13/motec.dat", 0x40026AA8, 0x0, 0x11794}, {"char/nin13/motpm.dat", 0x40070630, 0x0, 0x434F4},
    {"char/nin32/model0.dat", 0x400195B0, 0x0, 0xF8B0}, {"char/nin32/model1.dat", 0x4000E380, 0x0, 0x9278},
    {"char/nin13/motb.dat", 0x400EF6F4, 0x0, 0x87E20}, {"char/nin13/motr.dat", 0x40072704, 0x0, 0x451F4},
    {"char/nin13/motf.dat", 0x400EBFF4, 0x0, 0x87764}, {"char/nin13/motp.dat", 0x40089EA0, 0x0, 0x52F04},
    {"char/nin13/motc.dat", 0x400141B4, 0x0, 0xA2C8}, {"char/nin13/mote.dat", 0x40094FF8, 0x0, 0x4F18C},
    {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin13/motbs.dat", 0x4009616C, 0x0, 0x52220},
    {"char/nin13/motbt.dat", 0x400C5080, 0x0, 0x6ED60}, {"char/nin13/motrt.dat", 0x4005176C, 0x0, 0x30F20},
    {"char/nin13/motrm.dat", 0x4001DED8, 0x0, 0xF9A0}, {"char/nin13/motfm.dat", 0x40098430, 0x0, 0x52CC8},
    {"char/nin13/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin13/motes.dat", 0x40024050, 0x0, 0x12908},
    {"char/nin13/motem.dat", 0x4006A1CC, 0x0, 0x38C18}, {"char/nin13/motec.dat", 0x40026AA8, 0x0, 0x11794},
    {"char/nin13/motpm.dat", 0x40070630, 0x0, 0x434F4}, {"char/nin33/model0.dat", 0x400150EC, 0x0, 0xDD9C},
    {"char/nin33/model1.dat", 0x4000F000, 0x0, 0x9BF8}, {"char/nin33/motb.dat", 0x400EFFB8, 0x0, 0x8D04C},
    {"char/nin33/motr.dat", 0x4006C0A4, 0x0, 0x4229C}, {"char/nin33/motf.dat", 0x401017BC, 0x0, 0x9B64C},
    {"char/nin33/motp.dat", 0x40090558, 0x0, 0x58584}, {"char/nin33/motc.dat", 0x4000FC10, 0x0, 0x8628},
    {"char/nin33/mote.dat", 0x400A5928, 0x0, 0x5A998}, {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin33/motbs.dat", 0x40091AB4, 0x0, 0x547C8}, {"char/nin33/motbt.dat", 0x400C424C, 0x0, 0x72464},
    {"char/nin33/motrt.dat", 0x4004C1F0, 0x0, 0x2ED08}, {"char/nin33/motrm.dat", 0x40021FE8, 0x0, 0x12E2C},
    {"char/nin33/motfm.dat", 0x400A2334, 0x0, 0x5C0D0}, {"char/nin33/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin33/motes.dat", 0x4002E9C8, 0x0, 0x19388}, {"char/nin33/motem.dat", 0x40077034, 0x0, 0x4100C},
    {"char/nin33/motec.dat", 0x400278B8, 0x0, 0x12EBC}, {"char/nin33/motpm.dat", 0x40075074, 0x0, 0x467B0},
    {"char/nin34/model0.dat", 0x400150EC, 0x0, 0xDD6C}, {"char/nin34/model1.dat", 0x4000F000, 0x0, 0x9BCC},
    {"char/nin33/motb.dat", 0x400EFFB8, 0x0, 0x8D04C}, {"char/nin33/motr.dat", 0x4006C0A4, 0x0, 0x4229C},
    {"char/nin33/motf.dat", 0x401017BC, 0x0, 0x9B64C}, {"char/nin33/motp.dat", 0x40090558, 0x0, 0x58584},
    {"char/nin33/motc.dat", 0x4000FC10, 0x0, 0x8628}, {"char/nin33/mote.dat", 0x400A5928, 0x0, 0x5A998},
    {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin33/motbs.dat", 0x40091AB4, 0x0, 0x547C8},
    {"char/nin33/motbt.dat", 0x400C424C, 0x0, 0x72464}, {"char/nin33/motrt.dat", 0x4004C1F0, 0x0, 0x2ED08},
    {"char/nin33/motrm.dat", 0x40021FE8, 0x0, 0x12E2C}, {"char/nin33/motfm.dat", 0x400A2334, 0x0, 0x5C0D0},
    {"char/nin33/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin33/motes.dat", 0x4002E9C8, 0x0, 0x19388},
    {"char/nin33/motem.dat", 0x40077034, 0x0, 0x4100C}, {"char/nin33/motec.dat", 0x400278B8, 0x0, 0x12EBC},
    {"char/nin33/motpm.dat", 0x40075074, 0x0, 0x467B0}, {"char/nin35/model0.dat", 0x400150EC, 0x0, 0xDD50},
    {"char/nin35/model1.dat", 0x4000F000, 0x0, 0x9BAC}, {"char/nin33/motb.dat", 0x400EFFB8, 0x0, 0x8D04C},
    {"char/nin33/motr.dat", 0x4006C0A4, 0x0, 0x4229C}, {"char/nin33/motf.dat", 0x401017BC, 0x0, 0x9B64C},
    {"char/nin33/motp.dat", 0x40090558, 0x0, 0x58584}, {"char/nin33/motc.dat", 0x4000FC10, 0x0, 0x8628},
    {"char/nin33/mote.dat", 0x400A5928, 0x0, 0x5A998}, {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin33/motbs.dat", 0x40091AB4, 0x0, 0x547C8}, {"char/nin33/motbt.dat", 0x400C424C, 0x0, 0x72464},
    {"char/nin33/motrt.dat", 0x4004C1F0, 0x0, 0x2ED08}, {"char/nin33/motrm.dat", 0x40021FE8, 0x0, 0x12E2C},
    {"char/nin33/motfm.dat", 0x400A2334, 0x0, 0x5C0D0}, {"char/nin33/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin33/motes.dat", 0x4002E9C8, 0x0, 0x19388}, {"char/nin33/motem.dat", 0x40077034, 0x0, 0x4100C},
    {"char/nin33/motec.dat", 0x400278B8, 0x0, 0x12EBC}, {"char/nin33/motpm.dat", 0x40075074, 0x0, 0x467B0},
    {"char/nin36/model0.dat", 0x400150EC, 0x0, 0xDE80}, {"char/nin36/model1.dat", 0x4000F000, 0x0, 0x9CDC},
    {"char/nin33/motb.dat", 0x400EFFB8, 0x0, 0x8D04C}, {"char/nin33/motr.dat", 0x4006C0A4, 0x0, 0x4229C},
    {"char/nin33/motf.dat", 0x401017BC, 0x0, 0x9B64C}, {"char/nin33/motp.dat", 0x40090558, 0x0, 0x58584},
    {"char/nin33/motc.dat", 0x4000FC10, 0x0, 0x8628}, {"char/nin33/mote.dat", 0x400A5928, 0x0, 0x5A998},
    {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin33/motbs.dat", 0x40091AB4, 0x0, 0x547C8},
    {"char/nin33/motbt.dat", 0x400C424C, 0x0, 0x72464}, {"char/nin33/motrt.dat", 0x4004C1F0, 0x0, 0x2ED08},
    {"char/nin33/motrm.dat", 0x40021FE8, 0x0, 0x12E2C}, {"char/nin33/motfm.dat", 0x400A2334, 0x0, 0x5C0D0},
    {"char/nin33/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin33/motes.dat", 0x4002E9C8, 0x0, 0x19388},
    {"char/nin33/motem.dat", 0x40077034, 0x0, 0x4100C}, {"char/nin33/motec.dat", 0x400278B8, 0x0, 0x12EBC},
    {"char/nin33/motpm.dat", 0x40075074, 0x0, 0x467B0}, {"char/nin37/model0.dat", 0x40017300, 0x0, 0xF260},
    {"char/nin37/model1.dat", 0x40011D40, 0x0, 0xAED0}, {"char/nin37/motb.dat", 0x4016C2F8, 0x0, 0x9905C},
    {"char/nin37/motr.dat", 0x4009E950, 0x0, 0x44F2C}, {"char/nin37/motf.dat", 0x40132D08, 0x0, 0x896B4},
    {"char/nin37/motp.dat", 0x400B28B8, 0x0, 0x51A74}, {"char/nin37/motc.dat", 0x40019014, 0x0, 0xAF08},
    {"char/nin37/mote.dat", 0x400B1238, 0x0, 0x46194}, {"char/nin37/moto.dat", 0x4009C9B8, 0x0, 0x5C2D0},
    {"char/nin37/motbs.dat", 0x400DBF84, 0x0, 0x59B44}, {"char/nin37/motbt.dat", 0x401286C4, 0x0, 0x78570},
    {"char/nin37/motrt.dat", 0x4007973C, 0x0, 0x3346C}, {"char/nin37/motrm.dat", 0x40031838, 0x0, 0x141E8},
    {"char/nin37/motfm.dat", 0x400C2CC0, 0x0, 0x536A8}, {"char/nin37/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin37/motes.dat", 0x40034FAC, 0x0, 0x14150}, {"char/nin37/motem.dat", 0x400943AC, 0x0, 0x3BBA8},
    {"char/nin37/motec.dat", 0x40017890, 0x0, 0x812C}, {"char/nin37/motpm.dat", 0x400AE4E8, 0x0, 0x4F564},
    {"char/nin38/model0.dat", 0x400196C0, 0x0, 0x126C0}, {"char/nin38/model1.dat", 0x40010B60, 0x0, 0xB3F4},
    {"char/nin38/motb.dat", 0x401469B0, 0x0, 0xB5088}, {"char/nin38/motr.dat", 0x400A7004, 0x0, 0x5C5E4},
    {"char/nin38/motf.dat", 0x4012F150, 0x0, 0xA76AC}, {"char/nin38/motp.dat", 0x400CD6A4, 0x0, 0x77B20},
    {"char/nin38/motc.dat", 0x400159C8, 0x0, 0x8A78}, {"char/nin38/mote.dat", 0x400C3D8C, 0x0, 0x63808},
    {"char/nin38/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin38/motbs.dat", 0x400CD4AC, 0x0, 0x6EFF0},
    {"char/nin38/motbt.dat", 0x400FC938, 0x0, 0x89CE4}, {"char/nin38/motrt.dat", 0x40076214, 0x0, 0x414C8},
    {"char/nin38/motrm.dat", 0x40023D98, 0x0, 0x12730}, {"char/nin38/motfm.dat", 0x400B5CE8, 0x0, 0x5F11C},
    {"char/nin38/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin38/motes.dat", 0x4002B1B0, 0x0, 0x17084},
    {"char/nin38/motem.dat", 0x40096400, 0x0, 0x4CF34}, {"char/nin38/motec.dat", 0x40028124, 0x0, 0x11734},
    {"char/nin38/motpm.dat", 0x4009A71C, 0x0, 0x5935C}, {"char/nin39/model0.dat", 0x4001F27C, 0x0, 0x154D0},
    {"char/nin39/model1.dat", 0x40012B00, 0x0, 0xC0A4}, {"char/nin39/motb.dat", 0x401041C0, 0x0, 0xA9E48},
    {"char/nin39/motr.dat", 0x4006D470, 0x0, 0x44114}, {"char/nin39/motf.dat", 0x4010B85C, 0x0, 0xA4514},
    {"char/nin39/motp.dat", 0x4009F540, 0x0, 0x6531C}, {"char/nin39/motc.dat", 0x40011B3C, 0x0, 0x98E8},
    {"char/nin39/mote.dat", 0x400A65DC, 0x0, 0x66AD4}, {"char/nin39/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin39/motbs.dat", 0x400A0A34, 0x0, 0x67B98}, {"char/nin39/motbt.dat", 0x400D7318, 0x0, 0x8B49C},
    {"char/nin39/motrt.dat", 0x4004E644, 0x0, 0x2F990}, {"char/nin39/motrm.dat", 0x40023494, 0x0, 0x13660},
    {"char/nin39/motfm.dat", 0x400967E0, 0x0, 0x56794}, {"char/nin39/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin39/motes.dat", 0x4002CADC, 0x0, 0x18AF8}, {"char/nin39/motem.dat", 0x4007BB38, 0x0, 0x4AE10},
    {"char/nin39/motec.dat", 0x40022A98, 0x0, 0x13AA4}, {"char/nin39/motpm.dat", 0x40081590, 0x0, 0x51810},
    {"char/nin40/model0.dat", 0x400118C8, 0x0, 0xD7B8}, {"char/nin40/model1.dat", 0x40007C20, 0x0, 0x52E8},
    {"char/nin40/motb.dat", 0x4010B7D8, 0x0, 0x87980}, {"char/nin40/motr.dat", 0x40074414, 0x0, 0x3C1CC},
    {"char/nin40/motf.dat", 0x40120094, 0x0, 0x9206C}, {"char/nin40/motp.dat", 0x400A5EBC, 0x0, 0x53990},
    {"char/nin40/motc.dat", 0x40010618, 0x0, 0x7A0C}, {"char/nin40/mote.dat", 0x400A163D, 0x0, 0x4B0B8},
    {"char/nin40/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin40/motbs.dat", 0x400A4308, 0x0, 0x51EFC},
    {"char/nin40/motbt.dat", 0x400D5F64, 0x0, 0x6BD0C}, {"char/nin40/motrt.dat", 0x40054A7C, 0x0, 0x2BA10},
    {"char/nin40/motrm.dat", 0x400224B8, 0x0, 0x109F4}, {"char/nin40/motfm.dat", 0x400C11B0, 0x0, 0x5E198},
    {"char/nin40/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin40/motes.dat", 0x4002F914, 0x0, 0x15D64},
    {"char/nin40/motem.dat", 0x40074258, 0x0, 0x3581C}, {"char/nin40/motec.dat", 0x40024291, 0x0, 0xF6F4},
    {"char/nin40/motpm.dat", 0x40084644, 0x0, 0x41AB0}, {"char/nin41/model0.dat", 0x40018028, 0x0, 0x12FD0},
    {"char/nin41/model1.dat", 0x4000A1E0, 0x0, 0x6CCC}, {"char/nin41/motb.dat", 0x4011D304, 0x0, 0x9DFAC},
    {"char/nin41/motr.dat", 0x4008971C, 0x0, 0x4FFB8}, {"char/nin41/motf.dat", 0x40126484, 0x0, 0xA5438},
    {"char/nin41/motp.dat", 0x400A5EC0, 0x0, 0x5C6F4}, {"char/nin41/motc.dat", 0x40010618, 0x0, 0x832C},
    {"char/nin41/mote.dat", 0x400C4011, 0x0, 0x5EA3C}, {"char/nin41/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin41/motbs.dat", 0x400B0F10, 0x0, 0x5EE14}, {"char/nin41/motbt.dat", 0x400E50F0, 0x0, 0x7EC0C},
    {"char/nin41/motrt.dat", 0x4006141C, 0x0, 0x3792C}, {"char/nin41/motrm.dat", 0x40024608, 0x0, 0x13E28},
    {"char/nin41/motfm.dat", 0x400C5024, 0x0, 0x6A138}, {"char/nin41/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin41/motes.dat", 0x40037600, 0x0, 0x19A98}, {"char/nin41/motem.dat", 0x400918E4, 0x0, 0x45684},
    {"char/nin41/motec.dat", 0x400295D9, 0x0, 0x12568}, {"char/nin41/motpm.dat", 0x40086FE8, 0x0, 0x4B62C},
    {"char/nin42/model0.dat", 0x40020FDC, 0x0, 0x17934}, {"char/nin42/model1.dat", 0x4000DFC0, 0x0, 0xA1F4},
    {"char/nin12/motb.dat", 0x40104EE0, 0x0, 0x9854C}, {"char/nin12/motr.dat", 0x4009AEF8, 0x0, 0x5A6AC},
    {"char/nin12/motf.dat", 0x40119934, 0x0, 0x9E218}, {"char/nin12/motp.dat", 0x400A1054, 0x0, 0x5F8A4},
    {"char/nin12/motc.dat", 0x400134A4, 0x0, 0x9148}, {"char/nin12/mote.dat", 0x40093E94, 0x0, 0x48400},
    {"char/nin12/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin12/motbs.dat", 0x400A18B4, 0x0, 0x5CD34},
    {"char/nin12/motbt.dat", 0x400C7D2C, 0x0, 0x70F4C}, {"char/nin12/motrt.dat", 0x4007BD40, 0x0, 0x495C0},
    {"char/nin12/motrm.dat", 0x400454C4, 0x0, 0x23B4C}, {"char/nin12/motfm.dat", 0x400B3964, 0x0, 0x6004C},
    {"char/nin12/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin12/motes.dat", 0x40024D38, 0x0, 0x1112C},
    {"char/nin12/motem.dat", 0x40067F14, 0x0, 0x32FC0}, {"char/nin12/motec.dat", 0x40026204, 0x0, 0x113EC},
    {"char/nin12/motpm.dat", 0x4008892C, 0x0, 0x514F0}, {"char/nin43/model0.dat", 0x40022D3C, 0x0, 0x191A4},
    {"char/nin43/model1.dat", 0x4000FD40, 0x0, 0xB958}, {"char/nin20/motb.dat", 0x4010D3F0, 0x0, 0x96260},
    {"char/nin20/motr.dat", 0x40070C74, 0x0, 0x40B74}, {"char/nin20/motf.dat", 0x4010A880, 0x0, 0x8BDC4},
    {"char/nin20/motp.dat", 0x4008BAF0, 0x0, 0x4FA1C}, {"char/nin20/motc.dat", 0x4001396C, 0x0, 0x9320},
    {"char/nin20/mote.dat", 0x4008AF98, 0x0, 0x421C4}, {"char/nin20/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin20/motbs.dat", 0x4008CB38, 0x0, 0x4AE80}, {"char/nin20/motbt.dat", 0x400E3B50, 0x0, 0x7ECDC},
    {"char/nin20/motrt.dat", 0x4004EE38, 0x0, 0x2CF3C}, {"char/nin20/motrm.dat", 0x40021FD0, 0x0, 0x1206C},
    {"char/nin20/motfm.dat", 0x400A16DC, 0x0, 0x501F8}, {"char/nin20/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin20/motes.dat", 0x4002324C, 0x0, 0xFFB0}, {"char/nin20/motem.dat", 0x400670B8, 0x0, 0x30B0C},
    {"char/nin20/motec.dat", 0x40020080, 0x0, 0xDC28}, {"char/nin20/motpm.dat", 0x40072C38, 0x0, 0x4023C},
    {"char/nin44/model0.dat", 0x40016320, 0x0, 0xE1BC}, {"char/nin44/model1.dat", 0x40012C40, 0x0, 0xB6F0},
    {"char/nin16/motb.dat", 0x400FF80C, 0x0, 0x8E938}, {"char/nin16/motr.dat", 0x40070840, 0x0, 0x3FCE8},
    {"char/nin16/motf.dat", 0x4010B5D0, 0x0, 0x90E6C}, {"char/nin16/motp.dat", 0x400997A4, 0x0, 0x53410},
    {"char/nin16/motc.dat", 0x400166A4, 0x0, 0xA878}, {"char/nin16/mote.dat", 0x4008C894, 0x0, 0x44A10},
    {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin16/motbs.dat", 0x400A2460, 0x0, 0x56EEC},
    {"char/nin16/motbt.dat", 0x400CCDD4, 0x0, 0x71018}, {"char/nin16/motrt.dat", 0x4004E51C, 0x0, 0x2BC28},
    {"char/nin16/motrm.dat", 0x40023648, 0x0, 0x12090}, {"char/nin16/motfm.dat", 0x400A5574, 0x0, 0x547BC},
    {"char/nin16/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin16/motes.dat", 0x40025C04, 0x0, 0x11890},
    {"char/nin16/motem.dat", 0x40060CEC, 0x0, 0x2FA5C}, {"char/nin16/motec.dat", 0x40023608, 0x0, 0xEFA0},
    {"char/nin16/motpm.dat", 0x4007F2C4, 0x0, 0x44BE0}, {"char/nin45/model0.dat", 0x40016320, 0x0, 0xE198},
    {"char/nin45/model1.dat", 0x40012C40, 0x0, 0xB6CC}, {"char/nin16/motb.dat", 0x400FF80C, 0x0, 0x8E938},
    {"char/nin16/motr.dat", 0x40070840, 0x0, 0x3FCE8}, {"char/nin16/motf.dat", 0x4010B5D0, 0x0, 0x90E6C},
    {"char/nin16/motp.dat", 0x400997A4, 0x0, 0x53410}, {"char/nin16/motc.dat", 0x400166A4, 0x0, 0xA878},
    {"char/nin16/mote.dat", 0x4008C894, 0x0, 0x44A10}, {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs.dat", 0x400A2460, 0x0, 0x56EEC}, {"char/nin16/motbt.dat", 0x400CCDD4, 0x0, 0x71018},
    {"char/nin16/motrt.dat", 0x4004E51C, 0x0, 0x2BC28}, {"char/nin16/motrm.dat", 0x40023648, 0x0, 0x12090},
    {"char/nin16/motfm.dat", 0x400A5574, 0x0, 0x547BC}, {"char/nin16/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin16/motes.dat", 0x40025C04, 0x0, 0x11890}, {"char/nin16/motem.dat", 0x40060CEC, 0x0, 0x2FA5C},
    {"char/nin16/motec.dat", 0x40023608, 0x0, 0xEFA0}, {"char/nin16/motpm.dat", 0x4007F2C4, 0x0, 0x44BE0},
    {"char/nin46/model0.dat", 0x40016320, 0x0, 0xE1C4}, {"char/nin46/model1.dat", 0x40012C40, 0x0, 0xB6F8},
    {"char/nin16/motb.dat", 0x400FF80C, 0x0, 0x8E938}, {"char/nin16/motr.dat", 0x40070840, 0x0, 0x3FCE8},
    {"char/nin16/motf.dat", 0x4010B5D0, 0x0, 0x90E6C}, {"char/nin16/motp.dat", 0x400997A4, 0x0, 0x53410},
    {"char/nin16/motc.dat", 0x400166A4, 0x0, 0xA878}, {"char/nin16/mote.dat", 0x4008C894, 0x0, 0x44A10},
    {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin16/motbs.dat", 0x400A2460, 0x0, 0x56EEC},
    {"char/nin16/motbt.dat", 0x400CCDD4, 0x0, 0x71018}, {"char/nin16/motrt.dat", 0x4004E51C, 0x0, 0x2BC28},
    {"char/nin16/motrm.dat", 0x40023648, 0x0, 0x12090}, {"char/nin16/motfm.dat", 0x400A5574, 0x0, 0x547BC},
    {"char/nin16/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin16/motes.dat", 0x40025C04, 0x0, 0x11890},
    {"char/nin16/motem.dat", 0x40060CEC, 0x0, 0x2FA5C}, {"char/nin16/motec.dat", 0x40023608, 0x0, 0xEFA0},
    {"char/nin16/motpm.dat", 0x4007F2C4, 0x0, 0x44BE0}, {"char/nin47/model0.dat", 0x40016320, 0x0, 0xE0FC},
    {"char/nin47/model1.dat", 0x40012C40, 0x0, 0xB630}, {"char/nin16/motb.dat", 0x400FF80C, 0x0, 0x8E938},
    {"char/nin16/motr.dat", 0x40070840, 0x0, 0x3FCE8}, {"char/nin16/motf.dat", 0x4010B5D0, 0x0, 0x90E6C},
    {"char/nin16/motp.dat", 0x400997A4, 0x0, 0x53410}, {"char/nin16/motc.dat", 0x400166A4, 0x0, 0xA878},
    {"char/nin16/mote.dat", 0x4008C894, 0x0, 0x44A10}, {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs.dat", 0x400A2460, 0x0, 0x56EEC}, {"char/nin16/motbt.dat", 0x400CCDD4, 0x0, 0x71018},
    {"char/nin16/motrt.dat", 0x4004E51C, 0x0, 0x2BC28}, {"char/nin16/motrm.dat", 0x40023648, 0x0, 0x12090},
    {"char/nin16/motfm.dat", 0x400A5574, 0x0, 0x547BC}, {"char/nin16/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin16/motes.dat", 0x40025C04, 0x0, 0x11890}, {"char/nin16/motem.dat", 0x40060CEC, 0x0, 0x2FA5C},
    {"char/nin16/motec.dat", 0x40023608, 0x0, 0xEFA0}, {"char/nin16/motpm.dat", 0x4007F2C4, 0x0, 0x44BE0},
    {"char/nin48/model0.dat", 0x40012910, 0x0, 0xCF04}, {"char/nin48/model1.dat", 0x4000D4C0, 0x0, 0x89BC},
    {"char/nin48/motb.dat", 0x40106D94, 0x0, 0x924E8}, {"char/nin48/motr.dat", 0x40074128, 0x0, 0x42BDC},
    {"char/nin48/motf.dat", 0x40114C60, 0x0, 0xA0C5C}, {"char/nin48/motp.dat", 0x4009AB80, 0x0, 0x583A8},
    {"char/nin48/motc.dat", 0x400168E4, 0x0, 0x9DF0}, {"char/nin48/mote.dat", 0x400AE6A9, 0x0, 0x5270C},
    {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358}, {"char/nin48/motbs.dat", 0x400A7AD0, 0x0, 0x5BAD0},
    {"char/nin48/motbt.dat", 0x400D7814, 0x0, 0x78FA8}, {"char/nin48/motrt.dat", 0x400552FC, 0x0, 0x31338},
    {"char/nin48/motrm.dat", 0x40026710, 0x0, 0x13EAC}, {"char/nin48/motfm.dat", 0x400A77B8, 0x0, 0x5C8E0},
    {"char/nin48/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin48/motes.dat", 0x4002A408, 0x0, 0x141AC},
    {"char/nin48/motem.dat", 0x4007E20C, 0x0, 0x3BAA4}, {"char/nin48/motec.dat", 0x40028491, 0x0, 0x1175C},
    {"char/nin48/motpm.dat", 0x4007DF38, 0x0, 0x47EFC}, {"char/nin49/model0.dat", 0x40012910, 0x0, 0xCEDC},
    {"char/nin49/model1.dat", 0x4000D4C0, 0x0, 0x8994}, {"char/nin48/motb.dat", 0x40106D94, 0x0, 0x924E8},
    {"char/nin48/motr.dat", 0x40074128, 0x0, 0x42BDC}, {"char/nin48/motf.dat", 0x40114C60, 0x0, 0xA0C5C},
    {"char/nin48/motp.dat", 0x4009AB80, 0x0, 0x583A8}, {"char/nin48/motc.dat", 0x400168E4, 0x0, 0x9DF0},
    {"char/nin48/mote.dat", 0x400AE6A9, 0x0, 0x5270C}, {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358},
    {"char/nin48/motbs.dat", 0x400A7AD0, 0x0, 0x5BAD0}, {"char/nin48/motbt.dat", 0x400D7814, 0x0, 0x78FA8},
    {"char/nin48/motrt.dat", 0x400552FC, 0x0, 0x31338}, {"char/nin48/motrm.dat", 0x40026710, 0x0, 0x13EAC},
    {"char/nin48/motfm.dat", 0x400A77B8, 0x0, 0x5C8E0}, {"char/nin48/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin48/motes.dat", 0x4002A408, 0x0, 0x141AC}, {"char/nin48/motem.dat", 0x4007E20C, 0x0, 0x3BAA4},
    {"char/nin48/motec.dat", 0x40028491, 0x0, 0x1175C}, {"char/nin48/motpm.dat", 0x4007DF38, 0x0, 0x47EFC},
    {"char/nin50/model0.dat", 0x40013AD4, 0x0, 0xDDC8}, {"char/nin50/model1.dat", 0x4000D7E0, 0x0, 0x8C38},
    {"char/nin48/motb.dat", 0x40106D94, 0x0, 0x924E8}, {"char/nin48/motr.dat", 0x40074128, 0x0, 0x42BDC},
    {"char/nin48/motf.dat", 0x40114C60, 0x0, 0xA0C5C}, {"char/nin48/motp.dat", 0x4009AB80, 0x0, 0x583A8},
    {"char/nin48/motc.dat", 0x400168E4, 0x0, 0x9DF0}, {"char/nin48/mote.dat", 0x400AE6A9, 0x0, 0x5270C},
    {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358}, {"char/nin48/motbs.dat", 0x400A7AD0, 0x0, 0x5BAD0},
    {"char/nin48/motbt.dat", 0x400D7814, 0x0, 0x78FA8}, {"char/nin48/motrt.dat", 0x400552FC, 0x0, 0x31338},
    {"char/nin48/motrm.dat", 0x40026710, 0x0, 0x13EAC}, {"char/nin48/motfm.dat", 0x400A77B8, 0x0, 0x5C8E0},
    {"char/nin48/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin48/motes.dat", 0x4002A408, 0x0, 0x141AC},
    {"char/nin48/motem.dat", 0x4007E20C, 0x0, 0x3BAA4}, {"char/nin48/motec.dat", 0x40028491, 0x0, 0x1175C},
    {"char/nin48/motpm.dat", 0x4007DF38, 0x0, 0x47EFC}, {"char/nin51/model0.dat", 0x40012910, 0x0, 0xCEB0},
    {"char/nin51/model1.dat", 0x4000D4C0, 0x0, 0x8968}, {"char/nin48/motb.dat", 0x40106D94, 0x0, 0x924E8},
    {"char/nin48/motr.dat", 0x40074128, 0x0, 0x42BDC}, {"char/nin48/motf.dat", 0x40114C60, 0x0, 0xA0C5C},
    {"char/nin48/motp.dat", 0x4009AB80, 0x0, 0x583A8}, {"char/nin48/motc.dat", 0x400168E4, 0x0, 0x9DF0},
    {"char/nin48/mote.dat", 0x400AE6A9, 0x0, 0x5270C}, {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358},
    {"char/nin48/motbs.dat", 0x400A7AD0, 0x0, 0x5BAD0}, {"char/nin48/motbt.dat", 0x400D7814, 0x0, 0x78FA8},
    {"char/nin48/motrt.dat", 0x400552FC, 0x0, 0x31338}, {"char/nin48/motrm.dat", 0x40026710, 0x0, 0x13EAC},
    {"char/nin48/motfm.dat", 0x400A77B8, 0x0, 0x5C8E0}, {"char/nin48/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin48/motes.dat", 0x4002A408, 0x0, 0x141AC}, {"char/nin48/motem.dat", 0x4007E20C, 0x0, 0x3BAA4},
    {"char/nin48/motec.dat", 0x40028491, 0x0, 0x1175C}, {"char/nin48/motpm.dat", 0x4007DF38, 0x0, 0x47EFC},
    {"char/nin52/model0.dat", 0x4001AE1C, 0x0, 0x1157C}, {"char/nin52/model1.dat", 0x4000FFE0, 0x0, 0x9BD8},
    {"char/nin27/motb.dat", 0x400D9004, 0x0, 0x7DC34}, {"char/nin27/motr.dat", 0x4005828C, 0x0, 0x318E8},
    {"char/nin27/motf.dat", 0x400E77C8, 0x0, 0x84D44}, {"char/nin27/motp.dat", 0x40071294, 0x0, 0x3E188},
    {"char/nin27/motc.dat", 0x40011370, 0x0, 0x8FA8}, {"char/nin27/mote.dat", 0x40077E54, 0x0, 0x3C340},
    {"char/nin27/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin27/motbs.dat", 0x40089DEC, 0x0, 0x4C700},
    {"char/nin27/motbt.dat", 0x400B74D8, 0x0, 0x69C9C}, {"char/nin27/motrt.dat", 0x4003EDC8, 0x0, 0x21E78},
    {"char/nin27/motrm.dat", 0x4001D924, 0x0, 0xE02C}, {"char/nin27/motfm.dat", 0x40084518, 0x0, 0x4750C},
    {"char/nin27/motrtoy.dat", 0x40008818, 0x0, 0x20E4}, {"char/nin27/motes.dat", 0x40020AD0, 0x0, 0xF47C},
    {"char/nin27/motem.dat", 0x4005013C, 0x0, 0x274E4}, {"char/nin27/motec.dat", 0x40021F9C, 0x0, 0xFB58},
    {"char/nin27/motpm.dat", 0x4005E514, 0x0, 0x33954}, {"char/nin53/model0.dat", 0x4001A71C, 0x0, 0x112D0},
    {"char/nin53/model1.dat", 0x4000F8E0, 0x0, 0x9924}, {"char/nin27/motb.dat", 0x400D9004, 0x0, 0x7DC34},
    {"char/nin27/motr.dat", 0x4005828C, 0x0, 0x318E8}, {"char/nin27/motf.dat", 0x400E77C8, 0x0, 0x84D44},
    {"char/nin27/motp.dat", 0x40071294, 0x0, 0x3E188}, {"char/nin27/motc.dat", 0x40011370, 0x0, 0x8FA8},
    {"char/nin27/mote.dat", 0x40077E54, 0x0, 0x3C340}, {"char/nin27/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin27/motbs.dat", 0x40089DEC, 0x0, 0x4C700}, {"char/nin27/motbt.dat", 0x400B74D8, 0x0, 0x69C9C},
    {"char/nin27/motrt.dat", 0x4003EDC8, 0x0, 0x21E78}, {"char/nin27/motrm.dat", 0x4001D924, 0x0, 0xE02C},
    {"char/nin27/motfm.dat", 0x40084518, 0x0, 0x4750C}, {"char/nin27/motrtoy.dat", 0x40008818, 0x0, 0x20E4},
    {"char/nin27/motes.dat", 0x40020AD0, 0x0, 0xF47C}, {"char/nin27/motem.dat", 0x4005013C, 0x0, 0x274E4},
    {"char/nin27/motec.dat", 0x40021F9C, 0x0, 0xFB58}, {"char/nin27/motpm.dat", 0x4005E514, 0x0, 0x33954},
#endif
    {"char/nin00/model0.dat", 0x4001E0CC, 0x0, 0x12DE4}, {"char/nin00/model1.dat", 0x4000D740, 0x0, 0x9230},
    {"char/nin00/motb2.dat", 0x4006B68A, 0x0, 0x482D0}, {"char/nin00/motr2.dat", 0x4003530A, 0x0, 0x22FBC},
    {"char/nin00/motf2.dat", 0x4006C460, 0x0, 0x461C4}, {"char/nin00/motp2.dat", 0x400463F6, 0x0, 0x2F958},
    {"char/nin00/motc2.dat", 0x40004F52, 0x0, 0x32A0},
    {"char/nin00/mote2.dat", DEMO_VALUE(0x4003EFCC, 0x4004134C), 0x0, DEMO_VALUE(0x29DE8, 0x2B6C4)},
    {"char/nin00/moto.dat", 0x40060268, 0x0, 0x39908}, {"char/nin00/motbs2.dat", 0x4003EF10, 0x0, 0x28C6C},
    {"char/nin00/motbt2.dat", 0x40053C78, 0x0, 0x379C4}, {"char/nin00/motrt2.dat", 0x4002151A, 0x0, 0x14F54},
    {"char/nin00/motrm2.dat", 0x4000E51E, 0x0, 0x8184}, {"char/nin00/motfm2.dat", 0x4003FA2A, 0x0, 0x26DB4},
    {"char/nin00/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin00/motes2.dat", 0x4000EFCE, 0x0, 0x8CDC},
    {"char/nin00/motem2.dat", 0x4002A1AE, 0x0, 0x1BA08},
    {"char/nin00/motec2.dat", DEMO_VALUE(0x400128F8, 0x40014CC8), 0x0, DEMO_VALUE(0xB9C8, 0xD1DC)},
    {"char/nin00/motpm2.dat", 0x40039BD8, 0x0, 0x26FD4}, {"char/nin01/model0.dat", 0x40025734, 0x0, 0x1803C},
    {"char/nin01/model1.dat", 0x40010340, 0x0, 0xB790}, {"char/nin01/motb2.dat", 0x40071B74, 0x0, 0x4CBE0},
    {"char/nin01/motr2.dat", 0x400330EA, 0x0, 0x21CB8}, {"char/nin01/motf2.dat", 0x4006E90E, 0x0, 0x4798C},
    {"char/nin01/motp2.dat", 0x4003E156, 0x0, 0x2A490}, {"char/nin01/motc2.dat", 0x400051F6, 0x0, 0x356C},
    {"char/nin01/mote2.dat", 0x400381B0, 0x0, 0x25678}, {"char/nin01/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin01/motbs2.dat", 0x40042B48, 0x0, 0x2B5FC}, {"char/nin01/motbt2.dat", 0x40057066, 0x0, 0x3A394},
    {"char/nin01/motrt2.dat", 0x40020BB4, 0x0, 0x150B8}, {"char/nin01/motrm2.dat", 0x40010964, 0x0, 0x9CE8},
    {"char/nin01/motfm2.dat", 0x4003F8D8, 0x0, 0x2706C}, {"char/nin01/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin01/motes2.dat", 0x4000E896, 0x0, 0x8ADC}, {"char/nin01/motem2.dat", 0x40029E6C, 0x0, 0x1B9A4},
    {"char/nin01/motec2.dat", 0x4000FB9C, 0x0, 0x9A00}, {"char/nin01/motpm2.dat", 0x40036258, 0x0, 0x24C3C},
    {"char/nin02/model0.dat", 0x4001D3B8, 0x0, 0x15034}, {"char/nin02/model1.dat", 0x4000EDE0, 0x0, 0xAD10},
    {"char/nin02/motb2.dat", 0x4004F750, 0x0, 0x330FC}, {"char/nin02/motr2.dat", 0x40026116, 0x0, 0x176E8},
    {"char/nin02/motf2.dat", 0x400512CA, 0x0, 0x314FC}, {"char/nin02/motp2.dat", 0x40030326, 0x0, 0x1F2F4},
    {"char/nin02/motc2.dat", 0x40003DFA, 0x0, 0x259C},
    {"char/nin02/mote2.dat", DEMO_VALUE(0x4002759A, 0x4002AE18), 0x0, DEMO_VALUE(0x18C44, 0x1B4AC)},
    {"char/nin02/moto.dat", 0x40033688, 0x0, 0x1FBB8}, {"char/nin02/motbs2.dat", 0x4002D4E4, 0x0, 0x1BC0C},
    {"char/nin02/motbt2.dat", 0x40041982, 0x0, 0x29C54}, {"char/nin02/motrt2.dat", 0x40019D7C, 0x0, 0xEFDC},
    {"char/nin02/motrm2.dat", 0x4000C01A, 0x0, 0x626C}, {"char/nin02/motfm2.dat", 0x4002D21A, 0x0, 0x19420},
    {"char/nin02/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin02/motes2.dat", 0x4000A1B0, 0x0, 0x5930},
    {"char/nin02/motem2.dat", 0x40015A48, 0x0, 0xCFC0},
    {"char/nin02/motec2.dat", DEMO_VALUE(0x40011BB4, 0x4001545A), 0x0, DEMO_VALUE(0xB260, 0xDCEC)},
    {"char/nin02/motpm2.dat", 0x40024B20, 0x0, 0x17880}, {"char/nin03/model0.dat", 0x40021A44, 0x0, 0x15E08},
    {"char/nin03/model1.dat", 0x40013E80, 0x0, 0xC09C}, {"char/nin03/motb2.dat", 0x4005B674, 0x0, 0x3B850},
    {"char/nin03/motr2.dat", 0x4002A888, 0x0, 0x1AD54}, {"char/nin03/motf2.dat", 0x40066E30, 0x0, 0x3FDB0},
    {"char/nin03/motp2.dat", 0x40034D20, 0x0, 0x229F8}, {"char/nin03/motc2.dat", 0x40004FA6, 0x0, 0x325C},
    {"char/nin03/mote2.dat", 0x4002A838, 0x0, 0x1AF58}, {"char/nin03/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin03/motbs2.dat", 0x400326BC, 0x0, 0x1ED5C}, {"char/nin03/motbt2.dat", 0x40049FB6, 0x0, 0x2F7F4},
    {"char/nin03/motrt2.dat", 0x4001DBE2, 0x0, 0x11EB0}, {"char/nin03/motrm2.dat", 0x4000D434, 0x0, 0x7404},
    {"char/nin03/motfm2.dat", 0x40037CB2, 0x0, 0x20D5C}, {"char/nin03/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin03/motes2.dat", 0x4000D3E4, 0x0, 0x7AC8}, {"char/nin03/motem2.dat", 0x400241E0, 0x0, 0x17754},
    {"char/nin03/motec2.dat", 0x400074FA, 0x0, 0x3B58}, {"char/nin03/motpm2.dat", 0x400296F0, 0x0, 0x1B180},
    {"char/nin04/model0.dat", 0x4001DA50, 0x0, 0x14788}, {"char/nin04/model1.dat", 0x40012940, 0x0, 0xC298},
    {"char/nin04/motb2.dat", 0x4006A3E0, 0x0, 0x433F4}, {"char/nin04/motr2.dat", 0x40027CE6, 0x0, 0x19288},
    {"char/nin04/motf2.dat", 0x4004CB76, 0x0, 0x2E608}, {"char/nin04/motp2.dat", 0x4002CE6E, 0x0, 0x1CD24},
    {"char/nin04/motc2.dat", 0x400036F6, 0x0, 0x21D4},
    {"char/nin04/mote2.dat", DEMO_VALUE(0x40038B6C, 0x4003C714), 0x0, DEMO_VALUE(0x23DF8, 0x26594)},
    {"char/nin04/moto.dat", 0x40041E74, 0x0, 0x28DE4}, {"char/nin04/motbs2.dat", 0x400419F0, 0x0, 0x27E8C},
    {"char/nin04/motbt2.dat", 0x4005062C, 0x0, 0x32064}, {"char/nin04/motrt2.dat", 0x4001A68E, 0x0, 0x10100},
    {"char/nin04/motrm2.dat", 0x4000BD0C, 0x0, 0x6490}, {"char/nin04/motfm2.dat", 0x4002BA3A, 0x0, 0x18890},
    {"char/nin04/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin04/motes2.dat", 0x4000C5B2, 0x0, 0x6B28},
    {"char/nin04/motem2.dat", 0x40020164, 0x0, 0x136F8},
    {"char/nin04/motec2.dat", DEMO_VALUE(0x40018FAC, 0x4001CBB4), 0x0, DEMO_VALUE(0xFB14, 0x12298)},
    {"char/nin04/motpm2.dat", 0x400226E4, 0x0, 0x15C94}, {"char/nin05/model0.dat", 0x40022118, 0x0, 0x187C0},
    {"char/nin05/model1.dat", 0x400123C0, 0x0, 0xBFF0}, {"char/nin05/motb2.dat", 0x40050AD6, 0x0, 0x33BC0},
    {"char/nin05/motr2.dat", 0x4002B29A, 0x0, 0x1B754}, {"char/nin05/motf2.dat", 0x4004A654, 0x0, 0x2D3CC},
    {"char/nin05/motp2.dat", 0x4002BEC8, 0x0, 0x1C92C}, {"char/nin05/motc2.dat", 0x40003118, 0x0, 0x1D60},
    {"char/nin05/mote2.dat", 0x400247BA, 0x0, 0x1667C}, {"char/nin05/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin05/motbs2.dat", 0x4003179A, 0x0, 0x1E794}, {"char/nin05/motbt2.dat", 0x4003E9CA, 0x0, 0x277FC},
    {"char/nin05/motrt2.dat", 0x4001C9AC, 0x0, 0x1160C}, {"char/nin05/motrm2.dat", 0x4000C6AE, 0x0, 0x6854},
    {"char/nin05/motfm2.dat", 0x4002C2A0, 0x0, 0x18E60}, {"char/nin05/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin05/motes2.dat", 0x4000AEE6, 0x0, 0x6214}, {"char/nin05/motem2.dat", 0x40018F00, 0x0, 0xF6DC},
    {"char/nin05/motec2.dat", 0x4000BBFC, 0x0, 0x5C28}, {"char/nin05/motpm2.dat", 0x40022828, 0x0, 0x160CC},
    {"char/nin06/model0.dat", 0x40018A20, 0x0, 0x12304}, {"char/nin06/model1.dat", 0x4000F780, 0x0, 0xAB70},
    {"char/nin06/motb2.dat", 0x4005A288, 0x0, DEMO_VALUE(0x39AC8, 0x39AEC)},
    {"char/nin06/motr2.dat", 0x400243C0, 0x0, 0x15F24},
    {"char/nin06/motf2.dat", 0x400646EE, 0x0, 0x3CCEC}, {"char/nin06/motp2.dat", 0x400367C6, 0x0, 0x23434},
    {"char/nin06/motc2.dat", 0x40004876, 0x0, 0x29F8},
    {"char/nin06/mote2.dat", DEMO_VALUE(0x400308B2, 0x40034CBA), 0x0, DEMO_VALUE(0x1E910, 0x21AD0)},
    {"char/nin06/moto.dat", 0x40047D12, 0x0, 0x2EC54},
    {"char/nin06/motbs2.dat", 0x400365E6, 0x0, DEMO_VALUE(0x21308, 0x212F8)},
    {"char/nin06/motbt2.dat", 0x4004AC40, 0x0, DEMO_VALUE(0x2F534, 0x2F514)},
    {"char/nin06/motrt2.dat", 0x400194C0, 0x0, 0xEB48},
    {"char/nin06/motrm2.dat", 0x4000B016, 0x0, 0x5714}, {"char/nin06/motfm2.dat", 0x40034024, 0x0, 0x1DD38},
    {"char/nin06/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin06/motes2.dat", 0x4000BDA2, 0x0, 0x6620},
    {"char/nin06/motem2.dat", 0x4001AD8C, 0x0, 0xFC34},
    {"char/nin06/motec2.dat", DEMO_VALUE(0x40015CAC, 0x4001A11C), 0x0, DEMO_VALUE(0xDCE4, 0x10ADC)},
    {"char/nin06/motpm2.dat", 0x40029CE2, 0x0, 0x1B300}, {"char/nin07/model0.dat", 0x4001C328, 0x0, 0x1365C},
    {"char/nin07/model1.dat", 0x4000EAE0, 0x0, 0x8F28},
    {"char/nin07/motb2.dat", DEMO_VALUE(0x4005B46E, 0x4005B686), 0x0, DEMO_VALUE(0x3A8DC, 0x3AB30)},
    {"char/nin07/motr2.dat", 0x40024D32, 0x0, 0x17034}, {"char/nin07/motf2.dat", 0x40052E02, 0x0, 0x32730},
    {"char/nin07/motp2.dat", 0x400300AE, 0x0, 0x1E3C8}, {"char/nin07/motc2.dat", 0x40003006, 0x0, 0x1AD4},
    {"char/nin07/mote2.dat", 0x400238FE, 0x0, 0x14504}, {"char/nin07/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin07/motbs2.dat", 0x400368F4, 0x0, 0x21C08},
    {"char/nin07/motbt2.dat", DEMO_VALUE(0x40048038, 0x40048258), 0x0, DEMO_VALUE(0x2D240, 0x2D55C)},
    {"char/nin07/motrt2.dat", 0x4001A49A, 0x0, 0x10014}, {"char/nin07/motrm2.dat", 0x4000B5B2, 0x0, 0x5FE4},
    {"char/nin07/motfm2.dat", 0x4002E658, 0x0, 0x1A45C}, {"char/nin07/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin07/motes2.dat", 0x4000B8F8, 0x0, 0x6478}, {"char/nin07/motem2.dat", 0x40019758, 0x0, 0xECA0},
    {"char/nin07/motec2.dat", 0x4000A088, 0x0, 0x4AC4}, {"char/nin07/motpm2.dat", 0x40025B00, 0x0, 0x17934},
    {"char/nin08/model0.dat", 0x4001D77C, 0x0, 0x14104}, {"char/nin08/model1.dat", 0x400103C0, 0x0, 0x9A1C},
    {"char/nin08/motb2.dat", 0x4005EEA8, 0x0, 0x3D418}, {"char/nin08/motr2.dat", 0x40025B5E, 0x0, 0x17480},
    {"char/nin08/motf2.dat", 0x40051204, 0x0, 0x316C0}, {"char/nin08/motp2.dat", 0x4002F91C, 0x0, 0x1E5D4},
    {"char/nin08/motc2.dat", 0x40003006, 0x0, 0x1AD4}, {"char/nin08/mote2.dat", 0x40020EC0, 0x0, 0x13524},
    {"char/nin08/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin08/motbs2.dat", 0x40039F6C, 0x0, 0x246BC},
    {"char/nin08/motbt2.dat", 0x4004CB3A, 0x0, 0x30AF0}, {"char/nin08/motrt2.dat", 0x400190BA, 0x0, 0xF270},
    {"char/nin08/motrm2.dat", 0x4000AB5A, 0x0, 0x5938}, {"char/nin08/motfm2.dat", 0x4002CB32, 0x0, 0x19510},
    {"char/nin08/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin08/motes2.dat", 0x400072FA, 0x0, 0x3440},
    {"char/nin08/motem2.dat", 0x40016576, 0x0, 0xD6B0}, {"char/nin08/motec2.dat", 0x4000B434, 0x0, 0x56CC},
    {"char/nin08/motpm2.dat", 0x400239BA, 0x0, 0x169B0}, {"char/nin09/model0.dat", 0x40018B54, 0x0, 0x12A70},
    {"char/nin09/model1.dat", 0x4000D540, 0x0, 0x9CC0}, {"char/nin09/motb2.dat", 0x4004D7E4, 0x0, 0x31D7C},
    {"char/nin09/motr2.dat", 0x40037FC6, 0x0, 0x22C80}, {"char/nin09/motf2.dat", 0x4005EBEE, 0x0, 0x387F4},
    {"char/nin09/motp2.dat", 0x4002CF56, 0x0, 0x1D058}, {"char/nin09/motc2.dat", 0x40002F1A, 0x0, 0x18FC},
    {"char/nin09/mote2.dat", DEMO_VALUE(0x40025F8C, 0x40028434), 0x0, DEMO_VALUE(0x17324, 0x18E74)},
    {"char/nin09/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin09/motbs2.dat", 0x4002E0C0, 0x0, 0x1C780}, {"char/nin09/motbt2.dat", 0x4003E236, 0x0, 0x273D0},
    {"char/nin09/motrt2.dat", 0x4002CCB6, 0x0, 0x1B1AC}, {"char/nin09/motrm2.dat", 0x4000FE7E, 0x0, 0x9080},
    {"char/nin09/motfm2.dat", 0x40033542, 0x0, 0x1CBAC}, {"char/nin09/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin09/motes2.dat", 0x4000AC66, 0x0, 0x5A5C}, {"char/nin09/motem2.dat", 0x40016AC0, 0x0, 0xD1FC},
    {"char/nin09/motec2.dat", DEMO_VALUE(0x4000FF04, 0x400123B4), 0x0, DEMO_VALUE(0x9814, 0xB4DC)},
    {"char/nin09/motpm2.dat", 0x40024998, 0x0, 0x176D0},
    {"char/nin10/model0.dat", 0x40020F10, 0x0, 0x147E0}, {"char/nin10/model1.dat", 0x400124A0, 0x0, 0xC3F4},
    {"char/nin10/motb2.dat", DEMO_VALUE(0x40078184, 0x400781B0), 0x0, DEMO_VALUE(0x50594, 0x503D0)},
    {"char/nin10/motr2.dat", 0x40031DC0, 0x0, 0x20478},
    {"char/nin10/motf2.dat", 0x4006F6A4, 0x0, 0x474BC},
    {"char/nin10/motp2.dat", DEMO_VALUE(0x4004CC9C, 0x4004A76A), 0x0, DEMO_VALUE(0x33DBC, 0x323A0)},
    {"char/nin10/motc2.dat", 0x400045B8, 0x0, 0x2A84},
    {"char/nin10/mote2.dat", DEMO_VALUE(0x40050D24, 0x40053C9C), 0x0, DEMO_VALUE(0x33E7C, 0x36ED4)},
    {"char/nin10/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin10/motbs2.dat", DEMO_VALUE(0x40045258, 0x40045274), 0x0, DEMO_VALUE(0x2CA30, 0x2CA68)},
    {"char/nin10/motbt2.dat", DEMO_VALUE(0x4005D616, 0x4005D642), 0x0, DEMO_VALUE(0x3DFDC, 0x3E028)},
    {"char/nin10/motrt2.dat", 0x40022E6C, 0x0, 0x165FC},
    {"char/nin10/motrm2.dat", 0x4000D904, 0x0, 0x7970}, {"char/nin10/motfm2.dat", 0x4003A402, 0x0, 0x22C60},
    {"char/nin10/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin10/motes2.dat", DEMO_VALUE(0x4000F5C4, 0x40012FA4), 0x0, DEMO_VALUE(0x8DB8, 0xB900)},
    {"char/nin10/motem2.dat", DEMO_VALUE(0x400316C4, 0x4002EF92), 0x0, DEMO_VALUE(0x1EACC, 0x1E018)},
    {"char/nin10/motec2.dat", DEMO_VALUE(0x4001D0F0, 0x4001F4E2), 0x0, DEMO_VALUE(0x1296C, 0x141D0)},
    {"char/nin10/motpm2.dat", 0x400343CA, 0x0, 0x22780}, {"char/nin11/model0.dat", 0x4001F64C, 0x0, 0x17088},
    {"char/nin11/model1.dat", 0x40012BE0, 0x0, 0xCC14},
    {"char/nin11/motb2.dat", DEMO_VALUE(0x40068560, 0x40068578), 0x0, DEMO_VALUE(0x46AEC, 0x46BB4)},
    {"char/nin11/motr2.dat", 0x40031280, 0x0, 0x2089C}, {"char/nin11/motf2.dat", 0x40069882, 0x0, 0x445B0},
    {"char/nin11/motp2.dat", 0x4003D6AA, 0x0, 0x29480}, {"char/nin11/motc2.dat", 0x40004B94, 0x0, 0x3224},
    {"char/nin11/mote2.dat", 0x4003BBE2, 0x0, 0x282E0}, {"char/nin11/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin11/motbs2.dat", DEMO_VALUE(0x40040558, 0x40040560), 0x0, DEMO_VALUE(0x2A610, 0x2A4A0)},
    {"char/nin11/motbt2.dat", DEMO_VALUE(0x40051970, 0x40051990), 0x0, DEMO_VALUE(0x369A4, 0x369E4)},
    {"char/nin11/motrt2.dat", 0x400203A2, 0x0, 0x14828}, {"char/nin11/motrm2.dat", 0x400101B6, 0x0, 0x9564},
    {"char/nin11/motfm2.dat", 0x4003F2A8, 0x0, 0x26994}, {"char/nin11/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin11/motes2.dat", 0x40014482, 0x0, 0xCC6C}, {"char/nin11/motem2.dat", 0x4002A7F4, 0x0, 0x1BFE4},
    {"char/nin11/motec2.dat", 0x4000E6B8, 0x0, 0x8B44}, {"char/nin11/motpm2.dat", 0x4002EA98, 0x0, 0x1EEC8},
    {"char/nin12/model0.dat", 0x40020FDC, 0x0, 0x17938}, {"char/nin12/model1.dat", 0x4000DFC0, 0x0, 0xA1FC},
    {"char/nin12/motb2.dat", DEMO_VALUE(0x400491DC, 0x40049138), 0x0, DEMO_VALUE(0x2F218, 0x2F164)},
    {"char/nin12/motr2.dat", DEMO_VALUE(0x4003E78C, 0x40031382), 0x0, DEMO_VALUE(0x27734, 0x1F8DC)},
    {"char/nin12/motf2.dat", DEMO_VALUE(0x400594E6, 0x4005105A), 0x0, DEMO_VALUE(0x366D0, 0x30DEC)},
    {"char/nin12/motp2.dat", DEMO_VALUE(0x4003BACE, 0x4002C1C6), 0x0, DEMO_VALUE(0x26448, 0x1CC24)},
    {"char/nin12/motc2.dat", 0x40002E32, 0x0, 0x1974}, {"char/nin12/mote2.dat", 0x4001E428, 0x0, 0x10C08},
    {"char/nin12/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin12/motbs2.dat", DEMO_VALUE(0x4002E5CE, 0x4002E522), 0x0, DEMO_VALUE(0x1CDC4, 0x1CD78)},
    {"char/nin12/motbt2.dat", DEMO_VALUE(0x40034F96, 0x40034EF2), 0x0, DEMO_VALUE(0x21264, 0x21214)},
    {"char/nin12/motrt2.dat", DEMO_VALUE(0x4003617C, 0x40028D72), 0x0, DEMO_VALUE(0x22188, 0x1A2BC)},
    {"char/nin12/motrm2.dat", DEMO_VALUE(0x4001ADC0, 0x40010670), 0x0, DEMO_VALUE(0xF458, 0x94DC)},
    {"char/nin12/motfm2.dat", DEMO_VALUE(0x40036AE8, 0x4002E65C), 0x0, DEMO_VALUE(0x1FD14, 0x1A2F0)},
    {"char/nin12/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin12/motes2.dat", 0x400094FC, 0x0, 0x4898},
    {"char/nin12/motem2.dat", 0x4001327A, 0x0, 0xAE18}, {"char/nin12/motec2.dat", 0x4000C15C, 0x0, 0x5F60},
    {"char/nin12/motpm2.dat", DEMO_VALUE(0x4003593C, 0x40026034), 0x0, DEMO_VALUE(0x22738, 0x18D34)},
    {"char/nin13/model0.dat", 0x400195B0, 0x0, 0xF888},
    {"char/nin13/model1.dat", 0x4000E380, 0x0, 0x9378},
    {"char/nin13/motb2.dat", DEMO_VALUE(0x40067C5C, 0x40040FD2), 0x0, DEMO_VALUE(0x43A78, 0x288D0)},
    {"char/nin13/motr2.dat", 0x40028B14, 0x0, 0x18898}, {"char/nin13/motf2.dat", 0x4004970A, 0x0, 0x2BF80},
    {"char/nin13/motp2.dat", 0x40027110, 0x0, 0x19234}, {"char/nin13/motc2.dat", 0x40003240, 0x0, 0x1D98},
    {"char/nin13/mote2.dat", 0x40021204, 0x0, 0x126C4}, {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs2.dat", DEMO_VALUE(0x4003FA14, 0x400287E0), 0x0, DEMO_VALUE(0x28400, 0x185F8)},
    {"char/nin13/motbt2.dat", DEMO_VALUE(0x40055182, 0x40034F7C), 0x0, DEMO_VALUE(0x371C8, 0x208EC)},
    {"char/nin13/motrt2.dat", 0x4001C13E, 0x0, 0x103B4}, {"char/nin13/motrm2.dat", 0x4000A8D6, 0x0, 0x53E4},
    {"char/nin13/motfm2.dat", 0x4002C7BC, 0x0, 0x18900}, {"char/nin13/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin13/motes2.dat", 0x4000A956, 0x0, 0x58FC}, {"char/nin13/motem2.dat", 0x400153CE, 0x0, 0xBDEC},
    {"char/nin13/motec2.dat", 0x4000C1D4, 0x0, 0x6160}, {"char/nin13/motpm2.dat", 0x4001F8E2, 0x0, 0x13EC8},
    {"char/nin14/model0.dat", 0x40015CE0, 0x0, 0xE0D0}, {"char/nin14/model1.dat", 0x40010700, 0x0, 0x9E1C},
    {"char/nin14/motb2.dat", 0x400263BC, 0x0, 0x17774}, {"char/nin14/motr2.dat", 0x40011560, 0x0, 0x9CA8},
    {"char/nin14/motf2.dat", 0x4002BEEE, 0x0, 0x182D8}, {"char/nin14/motp2.dat", 0x40018D02, 0x0, 0xFEC8},
    {"char/nin14/motc2.dat", 0x40003542, 0x0, 0x2188},
    {"char/nin14/mote2.dat", DEMO_VALUE(0x4001CD70, 0x400111D2), 0x0, DEMO_VALUE(0x10C1C, 0x9B94)},
    {"char/nin14/moto.dat", 0x400338F0, 0x0, 0x1FCB0}, {"char/nin14/motbs2.dat", 0x40017428, 0x0, 0xC900},
    {"char/nin14/motbt2.dat", 0x4002243A, 0x0, 0x147AC}, {"char/nin14/motrt2.dat", 0x40010B90, 0x0, 0x92D8},
    {"char/nin14/motrm2.dat", 0x40008F30, 0x0, 0x453C}, {"char/nin14/motfm2.dat", 0x4001D1D0, 0x0, 0xEAF8},
    {"char/nin14/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin14/motes2.dat", 0x40007FCC, 0x0, 0x3DD4},
    {"char/nin14/motem2.dat", DEMO_VALUE(0x40014B94, 0x4000F10A), 0x0, DEMO_VALUE(0xC22C, 0x88EC)},
    {"char/nin14/motec2.dat", DEMO_VALUE(0x4000ACF6, 0x40006260), 0x0, DEMO_VALUE(0x4F34, 0x29C8)},
    {"char/nin14/motpm2.dat", 0x40018028, 0x0, 0xF504}, {"char/nin15/model0.dat", 0x40019EF0, 0x0, 0x10BDC},
    {"char/nin15/model1.dat", 0x400118C0, 0x0, 0xA8D8}, {"char/nin15/motb2.dat", 0x40057EF6, 0x0, 0x37E90},
    {"char/nin15/motr2.dat", 0x4002D4BA, 0x0, 0x1B2E8}, {"char/nin15/motf2.dat", 0x4005F900, 0x0, 0x39650},
    {"char/nin15/motp2.dat", 0x4003328A, 0x0, 0x20D0C}, {"char/nin15/motc2.dat", 0x4000445C, 0x0, 0x2914},
    {"char/nin15/mote2.dat", 0x4002BB78, 0x0, 0x198BC}, {"char/nin15/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin15/motbs2.dat", 0x400367B0, 0x0, 0x215C8}, {"char/nin15/motbt2.dat", 0x40046816, 0x0, 0x2C1C0},
    {"char/nin15/motrt2.dat", 0x40020532, 0x0, 0x13118}, {"char/nin15/motrm2.dat", 0x4000D9C4, 0x0, 0x71A8},
    {"char/nin15/motfm2.dat", 0x400348B2, 0x0, 0x1DC44}, {"char/nin15/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin15/motes2.dat", 0x4000CEF0, 0x0, 0x7364}, {"char/nin15/motem2.dat", 0x4001BA58, 0x0, 0x10264},
    {"char/nin15/motec2.dat", 0x4000D9EA, 0x0, 0x6DA0}, {"char/nin15/motpm2.dat", 0x4002A708, 0x0, 0x1B308},
    {"char/nin16/model0.dat", 0x40016320, 0x0, 0xE1B8}, {"char/nin16/model1.dat", 0x40012C40, 0x0, 0xB6EC},
    {"char/nin16/motb2.dat", DEMO_VALUE(0x40045C62, 0x400458E4), 0x0, DEMO_VALUE(0x2A1A0, 0x2A024)},
    {"char/nin16/motr2.dat", 0x40020E66, 0x0, 0x12FA0},
    {"char/nin16/motf2.dat", 0x4004D5C8, 0x0, 0x2C2FC}, {"char/nin16/motp2.dat", 0x40027776, 0x0, 0x171A4},
    {"char/nin16/motc2.dat", 0x400032EC, 0x0, 0x1EDC}, {"char/nin16/mote2.dat", 0x4001F090, 0x0, 0x107BC},
    {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs2.dat", DEMO_VALUE(0x4002A602, 0x4002A278), 0x0, DEMO_VALUE(0x182C4, 0x180AC)},
    {"char/nin16/motbt2.dat", DEMO_VALUE(0x4003643C, 0x400360EE), 0x0, DEMO_VALUE(0x20434, 0x2033C)},
    {"char/nin16/motrt2.dat", 0x4001768C, 0x0, 0xD18C},
    {"char/nin16/motrm2.dat", 0x4000BB46, 0x0, 0x5F20}, {"char/nin16/motfm2.dat", 0x4002C576, 0x0, 0x17A08},
    {"char/nin16/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin16/motes2.dat", 0x4000A4DC, 0x0, 0x5138},
    {"char/nin16/motem2.dat", 0x4001464C, 0x0, 0xB2AC}, {"char/nin16/motec2.dat", 0x4000A8BE, 0x0, 0x4E84},
    {"char/nin16/motpm2.dat", 0x40020A94, 0x0, 0x128C4}, {"char/nin17/model0.dat", 0x4001D724, 0x0, 0x12518},
    {"char/nin17/model1.dat", 0x40012F00, 0x0, 0xAB08}, {"char/nin17/motb2.dat", 0x4005D366, 0x0, 0x3C424},
    {"char/nin17/motr2.dat", 0x4002DF2C, 0x0, 0x1C508}, {"char/nin17/motf2.dat", 0x40060B9A, 0x0, 0x3A5D4},
    {"char/nin17/motp2.dat", 0x400380CE, 0x0, 0x246B0}, {"char/nin17/motc2.dat", 0x40004A8E, 0x0, 0x30B4},
    {"char/nin17/mote2.dat", 0x400298A0, 0x0, 0x19DFC}, {"char/nin17/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin17/motbs2.dat", 0x40036B26, 0x0, 0x21F44}, {"char/nin17/motbt2.dat", 0x4004DA60, 0x0, 0x31808},
    {"char/nin17/motrt2.dat", 0x40021438, 0x0, 0x139F8}, {"char/nin17/motrm2.dat", 0x4000CF50, 0x0, 0x6E08},
    {"char/nin17/motfm2.dat", 0x40033E76, 0x0, 0x1DDE8}, {"char/nin17/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin17/motes2.dat", 0x4000C0B2, 0x0, 0x6B48}, {"char/nin17/motem2.dat", 0x4001AFF8, 0x0, 0x10BD8},
    {"char/nin17/motec2.dat", 0x4000C984, 0x0, 0x66D0}, {"char/nin17/motpm2.dat", 0x4002D3D6, 0x0, 0x1D1DC},
    {"char/nin18/model0.dat", 0x40017DE0, 0x0, 0x10298}, {"char/nin18/model1.dat", 0x4000F020, 0x0, 0x8B10},
    {"char/nin18/motb2.dat", 0x4003CBF8, 0x0, 0x26744}, {"char/nin18/motr2.dat", 0x40021AE4, 0x0, 0x14CF8},
    {"char/nin18/motf2.dat", 0x40053E92, 0x0, 0x335AC}, {"char/nin18/motp2.dat", 0x400283FA, 0x0, 0x198E0},
    {"char/nin18/motc2.dat", 0x4000487E, 0x0, 0x2F20}, {"char/nin18/mote2.dat", 0x4001D696, 0x0, 0x11754},
    {"char/nin18/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin18/motbs2.dat", 0x4002596A, 0x0, 0x16CB4},
    {"char/nin18/motbt2.dat", 0x40032728, 0x0, 0x1F8E4}, {"char/nin18/motrt2.dat", 0x4001969E, 0x0, 0xF278},
    {"char/nin18/motrm2.dat", 0x4000BB26, 0x0, 0x63F8}, {"char/nin18/motfm2.dat", 0x40030CB0, 0x0, 0x1C030},
    {"char/nin18/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin18/motes2.dat", 0x4000BCBA, 0x0, 0x6588},
    {"char/nin18/motem2.dat", 0x40015AB0, 0x0, 0xCE94}, {"char/nin18/motec2.dat", 0x40006E06, 0x0, 0x3464},
    {"char/nin18/motpm2.dat", 0x40021344, 0x0, 0x14A5C}, {"char/nin19/model0.dat", 0x4001ABB8, 0x0, 0x1390C},
    {"char/nin19/model1.dat", 0x4000D5C0, 0x0, 0x8CF0}, {"char/nin19/motb2.dat", 0x400511C0, 0x0, 0x33070},
    {"char/nin19/motr2.dat", 0x40029DF6, 0x0, 0x1A77C}, {"char/nin19/motf2.dat", 0x40056008, 0x0, 0x356FC},
    {"char/nin19/motp2.dat", 0x40031126, 0x0, 0x20050}, {"char/nin19/motc2.dat", 0x40003046, 0x0, 0x1CF4},
    {"char/nin19/mote2.dat", 0x4001E068, 0x0, 0x11720}, {"char/nin19/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin19/motbs2.dat", 0x4002C38C, 0x0, 0x1A994}, {"char/nin19/motbt2.dat", 0x40045058, 0x0, 0x2B49C},
    {"char/nin19/motrt2.dat", 0x4001D1F8, 0x0, 0x11ED0}, {"char/nin19/motrm2.dat", 0x4000BB9E, 0x0, 0x6454},
    {"char/nin19/motfm2.dat", 0x4002FF30, 0x0, 0x1B748}, {"char/nin19/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin19/motes2.dat", 0x4000A028, 0x0, 0x5460}, {"char/nin19/motem2.dat", 0x40012554, 0x0, 0xAEBC},
    {"char/nin19/motec2.dat", 0x4000B274, 0x0, 0x5774}, {"char/nin19/motpm2.dat", 0x40026860, 0x0, 0x19188},
    {"char/nin20/model0.dat", 0x40022D3C, 0x0, 0x19184}, {"char/nin20/model1.dat", 0x4000FD40, 0x0, 0xB93C},
    {"char/nin20/motb2.dat", DEMO_VALUE(0x4004FA7A, 0x4003B996), 0x0, DEMO_VALUE(0x318CC, 0x25900)},
    {"char/nin20/motr2.dat", 0x400229E2, 0x0, 0x147AC},
    {"char/nin20/motf2.dat", 0x4003FFC8, 0x0, 0x257DC},
    {"char/nin20/motp2.dat", DEMO_VALUE(0x40027A04, 0x4002C386), 0x0, DEMO_VALUE(0x1911C, 0x1C328)},
    {"char/nin20/motc2.dat", 0x40002F9A, 0x0, 0x1A28}, {"char/nin20/mote2.dat", 0x400182F0, 0x0, 0xCC9C},
    {"char/nin20/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin20/motbs2.dat", 0x400213EE, 0x0, 0x13540},
    {"char/nin20/motbt2.dat", DEMO_VALUE(0x40045FAE, 0x40031ECA), 0x0, DEMO_VALUE(0x2B330, 0x1F04C)},
    {"char/nin20/motrt2.dat", 0x40018A28, 0x0, 0xE00C},
    {"char/nin20/motrm2.dat", 0x4000BDEA, 0x0, 0x61F8}, {"char/nin20/motfm2.dat", 0x40024616, 0x0, 0x130CC},
    {"char/nin20/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin20/motes2.dat", 0x40007B86, 0x0, 0x39A8},
    {"char/nin20/motem2.dat", 0x4000F814, 0x0, 0x831C}, {"char/nin20/motec2.dat", 0x4000A68C, 0x0, 0x4D44},
    {"char/nin20/motpm2.dat", DEMO_VALUE(0x4001FD24, 0x400246A6), 0x0, DEMO_VALUE(0x13CF4, 0x17314)},
    {"char/nin21/model0.dat", DEMO_VALUE(0x400176FC, 0x4001881C), 0x0, DEMO_VALUE(0xFEBC, 0x10B50)},
    {"char/nin21/model1.dat", 0x4000F500, 0x0, 0x9DA8}, {"char/nin21/motb2.dat", 0x4005781C, 0x0, 0x37718},
    {"char/nin21/motr2.dat", 0x400275C6, 0x0, 0x17994}, {"char/nin21/motf2.dat", 0x400537C0, 0x0, 0x3152C},
    {"char/nin21/motp2.dat", 0x4002D706, 0x0, 0x1C6C4}, {"char/nin21/motc2.dat", 0x400033A0, 0x0, 0x1CF4},
    {"char/nin21/mote2.dat", 0x40027F1A, 0x0, 0x18568}, {"char/nin21/moto.dat", 0x4004F674, 0x0, 0x2E878},
    {"char/nin21/motbs2.dat", 0x4003316A, 0x0, 0x1EF94}, {"char/nin21/motbt2.dat", 0x40044332, 0x0, 0x2A1E0},
    {"char/nin21/motrt2.dat", 0x40019734, 0x0, 0xEEC4}, {"char/nin21/motrm2.dat", 0x4000BA08, 0x0, 0x610C},
    {"char/nin21/motfm2.dat", 0x4002BD48, 0x0, 0x17EE0}, {"char/nin21/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin21/motes2.dat", 0x4000D3D6, 0x0, 0x7510}, {"char/nin21/motem2.dat", 0x4002146A, 0x0, 0x147E0},
    {"char/nin21/motec2.dat", 0x40009344, 0x0, 0x4C7C}, {"char/nin21/motpm2.dat", 0x40024B40, 0x0, 0x170B8},
    {"char/nin22/model0.dat", 0x400176FC, 0x0, 0xFEA4}, {"char/nin22/model1.dat", 0x4000F500, 0x0, 0x9D94},
    {"char/nin21/motb2.dat", 0x4005781C, 0x0, 0x37718}, {"char/nin21/motr2.dat", 0x400275C6, 0x0, 0x17994},
    {"char/nin21/motf2.dat", 0x400537C0, 0x0, 0x3152C}, {"char/nin21/motp2.dat", 0x4002D706, 0x0, 0x1C6C4},
    {"char/nin21/motc2.dat", 0x400033A0, 0x0, 0x1CF4}, {"char/nin21/mote2.dat", 0x40027F1A, 0x0, 0x18568},
    {"char/nin21/moto.dat", 0x4004F674, 0x0, 0x2E878}, {"char/nin21/motbs2.dat", 0x4003316A, 0x0, 0x1EF94},
    {"char/nin21/motbt2.dat", 0x40044332, 0x0, 0x2A1E0}, {"char/nin21/motrt2.dat", 0x40019734, 0x0, 0xEEC4},
    {"char/nin21/motrm2.dat", 0x4000BA08, 0x0, 0x610C}, {"char/nin21/motfm2.dat", 0x4002BD48, 0x0, 0x17EE0},
    {"char/nin21/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin21/motes2.dat", 0x4000D3D6, 0x0, 0x7510},
    {"char/nin21/motem2.dat", 0x4002146A, 0x0, 0x147E0}, {"char/nin21/motec2.dat", 0x40009344, 0x0, 0x4C7C},
    {"char/nin21/motpm2.dat", 0x40024B40, 0x0, 0x170B8}, {"char/nin23/model0.dat", 0x400176FC, 0x0, 0xFEA4},
    {"char/nin23/model1.dat", 0x4000F500, 0x0, 0x9D90}, {"char/nin21/motb2.dat", 0x4005781C, 0x0, 0x37718},
    {"char/nin21/motr2.dat", 0x400275C6, 0x0, 0x17994}, {"char/nin21/motf2.dat", 0x400537C0, 0x0, 0x3152C},
    {"char/nin21/motp2.dat", 0x4002D706, 0x0, 0x1C6C4}, {"char/nin21/motc2.dat", 0x400033A0, 0x0, 0x1CF4},
    {"char/nin21/mote2.dat", 0x40027F1A, 0x0, 0x18568}, {"char/nin21/moto.dat", 0x4004F674, 0x0, 0x2E878},
    {"char/nin21/motbs2.dat", 0x4003316A, 0x0, 0x1EF94}, {"char/nin21/motbt2.dat", 0x40044332, 0x0, 0x2A1E0},
    {"char/nin21/motrt2.dat", 0x40019734, 0x0, 0xEEC4}, {"char/nin21/motrm2.dat", 0x4000BA08, 0x0, 0x610C},
    {"char/nin21/motfm2.dat", 0x4002BD48, 0x0, 0x17EE0}, {"char/nin21/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin21/motes2.dat", 0x4000D3D6, 0x0, 0x7510}, {"char/nin21/motem2.dat", 0x4002146A, 0x0, 0x147E0},
    {"char/nin21/motec2.dat", 0x40009344, 0x0, 0x4C7C}, {"char/nin21/motpm2.dat", 0x40024B40, 0x0, 0x170B8},
    {"char/nin24/model0.dat", 0x40011810, 0x0, 0xBAFC}, {"char/nin24/model1.dat", 0x4000BC80, 0x0, 0x7764},
    {"char/nin24/motb2.dat", DEMO_VALUE(0x40061546, 0x4004A62A), 0x0, DEMO_VALUE(0x3E444, 0x2FAF0)},
    {"char/nin24/motr2.dat", 0x40026690, 0x0, 0x1806C},
    {"char/nin24/motf2.dat", 0x4005235C, 0x0, 0x32A10}, {"char/nin24/motp2.dat", 0x4002B7DC, 0x0, 0x1BC18},
    {"char/nin24/motc2.dat", 0x40002620, 0x0, 0x1438}, {"char/nin24/mote2.dat", 0x4001E502, 0x0, 0x11E68},
    {"char/nin24/moto.dat", 0x4009C7A4, 0x0, 0x5C22C},
    {"char/nin24/motbs2.dat", DEMO_VALUE(0x4004568A, 0x4002E758), 0x0, DEMO_VALUE(0x2AEB8, 0x1C634)},
    {"char/nin24/motbt2.dat", 0x4003AD24, 0x0, 0x25248}, {"char/nin24/motrt2.dat", 0x40019A3C, 0x0, 0xF4A0},
    {"char/nin24/motrm2.dat", 0x4000A1D0, 0x0, 0x51CC}, {"char/nin24/motfm2.dat", 0x4002D9DC, 0x0, 0x19D60},
    {"char/nin24/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin24/motes2.dat", 0x400094DA, 0x0, 0x4DC0},
    {"char/nin24/motem2.dat", 0x400141EC, 0x0, 0xC3D4}, {"char/nin24/motec2.dat", 0x4000BBA0, 0x0, 0x5C40},
    {"char/nin24/motpm2.dat", 0x40021A5E, 0x0, 0x153A4}, {"char/nin25/model0.dat", 0x40011810, 0x0, 0xBB1C},
    {"char/nin25/model1.dat", 0x4000BC80, 0x0, 0x7784},
    {"char/nin24/motb2.dat", DEMO_VALUE(0x40061546, 0x4004A62A), 0x0, DEMO_VALUE(0x3E444, 0x2FAF0)},
    {"char/nin24/motr2.dat", 0x40026690, 0x0, 0x1806C}, {"char/nin24/motf2.dat", 0x4005235C, 0x0, 0x32A10},
    {"char/nin24/motp2.dat", 0x4002B7DC, 0x0, 0x1BC18}, {"char/nin24/motc2.dat", 0x40002620, 0x0, 0x1438},
    {"char/nin24/mote2.dat", 0x4001E502, 0x0, 0x11E68}, {"char/nin24/moto.dat", 0x4009C7A4, 0x0, 0x5C22C},
    {"char/nin24/motbs2.dat", DEMO_VALUE(0x4004568A, 0x4002E758), 0x0, DEMO_VALUE(0x2AEB8, 0x1C634)},
    {"char/nin24/motbt2.dat", 0x4003AD24, 0x0, 0x25248},
    {"char/nin24/motrt2.dat", 0x40019A3C, 0x0, 0xF4A0}, {"char/nin24/motrm2.dat", 0x4000A1D0, 0x0, 0x51CC},
    {"char/nin24/motfm2.dat", 0x4002D9DC, 0x0, 0x19D60}, {"char/nin24/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin24/motes2.dat", 0x400094DA, 0x0, 0x4DC0}, {"char/nin24/motem2.dat", 0x400141EC, 0x0, 0xC3D4},
    {"char/nin24/motec2.dat", 0x4000BBA0, 0x0, 0x5C40}, {"char/nin24/motpm2.dat", 0x40021A5E, 0x0, 0x153A4},
    {"char/nin26/model0.dat", 0x40011810, 0x0, 0xBB48}, {"char/nin26/model1.dat", 0x4000BC80, 0x0, 0x77B0},
    {"char/nin24/motb2.dat", DEMO_VALUE(0x40061546, 0x4004A62A), 0x0, DEMO_VALUE(0x3E444, 0x2FAF0)},
    {"char/nin24/motr2.dat", 0x40026690, 0x0, 0x1806C},
    {"char/nin24/motf2.dat", 0x4005235C, 0x0, 0x32A10}, {"char/nin24/motp2.dat", 0x4002B7DC, 0x0, 0x1BC18},
    {"char/nin24/motc2.dat", 0x40002620, 0x0, 0x1438}, {"char/nin24/mote2.dat", 0x4001E502, 0x0, 0x11E68},
    {"char/nin24/moto.dat", 0x4009C7A4, 0x0, 0x5C22C},
    {"char/nin24/motbs2.dat", DEMO_VALUE(0x4004568A, 0x4002E758), 0x0, DEMO_VALUE(0x2AEB8, 0x1C634)},
    {"char/nin24/motbt2.dat", 0x4003AD24, 0x0, 0x25248}, {"char/nin24/motrt2.dat", 0x40019A3C, 0x0, 0xF4A0},
    {"char/nin24/motrm2.dat", 0x4000A1D0, 0x0, 0x51CC}, {"char/nin24/motfm2.dat", 0x4002D9DC, 0x0, 0x19D60},
    {"char/nin24/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin24/motes2.dat", 0x400094DA, 0x0, 0x4DC0},
    {"char/nin24/motem2.dat", 0x400141EC, 0x0, 0xC3D4}, {"char/nin24/motec2.dat", 0x4000BBA0, 0x0, 0x5C40},
    {"char/nin24/motpm2.dat", 0x40021A5E, 0x0, 0x153A4}, {"char/nin27/model0.dat", 0x4001A71C, 0x0, 0x1128C},
    {"char/nin27/model1.dat", 0x4000F8E0, 0x0, 0x98E4},
    {"char/nin27/motb2.dat", DEMO_VALUE(0x4003EC76, 0x4003D09E), 0x0, DEMO_VALUE(0x2815C, 0x26BD8)},
    {"char/nin27/motr2.dat", 0x4001CB5C, 0x0, 0x11928}, {"char/nin27/motf2.dat", 0x4004BA56, 0x0, 0x2DB30},
    {"char/nin27/motp2.dat", 0x4001D9BA, 0x0, 0x1275C}, {"char/nin27/motc2.dat", 0x400034E6, 0x0, 0x1EF0},
    {"char/nin27/mote2.dat", 0x4001B818, 0x0, 0xF9C8}, {"char/nin27/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin27/motbs2.dat", 0x40024AC6, 0x0, 0x161B0},
    {"char/nin27/motbt2.dat", DEMO_VALUE(0x40035000, 0x40033428), 0x0, DEMO_VALUE(0x2152C, 0x1FF84)},
    {"char/nin27/motrt2.dat", 0x40013EBC, 0x0, 0xB978}, {"char/nin27/motrm2.dat", 0x4000A3F0, 0x0, 0x51B4},
    {"char/nin27/motfm2.dat", 0x40029748, 0x0, 0x17464}, {"char/nin27/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin27/motes2.dat", 0x40008E8E, 0x0, 0x4890}, {"char/nin27/motem2.dat", 0x40010250, 0x0, 0x9470},
    {"char/nin27/motec2.dat", 0x4000C09C, 0x0, 0x613C}, {"char/nin27/motpm2.dat", 0x40018694, 0x0, 0xF23C},
    {"char/nin28/model0.dat", 0x4001CE58, 0x0, 0x132DC}, {"char/nin28/model1.dat", 0x4000FE80, 0x0, 0xA0FC},
    {"char/nin28/motb2.dat", 0x4003EA32, 0x0, 0x26D14}, {"char/nin28/motr2.dat", 0x4001ED2C, 0x0, 0x1206C},
    {"char/nin28/motf2.dat", 0x4004EA54, 0x0, 0x2EE10}, {"char/nin28/motp2.dat", 0x4002275A, 0x0, 0x15F34},
    {"char/nin28/motc2.dat", 0x40002CD0, 0x0, 0x1A20}, {"char/nin28/mote2.dat", 0x4001B8A4, 0x0, 0xF6B0},
    {"char/nin28/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin28/motbs2.dat", 0x40028976, 0x0, 0x1830C},
    {"char/nin28/motbt2.dat", 0x40034E38, 0x0, 0x20530}, {"char/nin28/motrt2.dat", 0x4001A288, 0x0, 0xF210},
    {"char/nin28/motrm2.dat", 0x4000C7EC, 0x0, 0x690C}, {"char/nin28/motfm2.dat", 0x4002C5BA, 0x0, 0x18BD0},
    {"char/nin28/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin28/motes2.dat", 0x4000A3F8, 0x0, 0x55E4},
    {"char/nin28/motem2.dat", 0x40011862, 0x0, 0xA168}, {"char/nin28/motec2.dat", 0x4000A984, 0x0, 0x4FF8},
    {"char/nin28/motpm2.dat", 0x4001E0E0, 0x0, 0x12E10}, {"char/nin29/model0.dat", 0x400195B0, 0x0, 0xF9DC},
    {"char/nin29/model1.dat", 0x4000E380, 0x0, 0x961C},
    {"char/nin13/motb2.dat", DEMO_VALUE(0x40067C5C, 0x40040FD2), 0x0, DEMO_VALUE(0x43A78, 0x288D0)},
    {"char/nin13/motr2.dat", 0x40028B14, 0x0, 0x18898}, {"char/nin13/motf2.dat", 0x4004970A, 0x0, 0x2BF80},
    {"char/nin13/motp2.dat", 0x40027110, 0x0, 0x19234}, {"char/nin13/motc2.dat", 0x40003240, 0x0, 0x1D98},
    {"char/nin13/mote2.dat", 0x40021204, 0x0, 0x126C4}, {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs2.dat", DEMO_VALUE(0x4003FA14, 0x400287E0), 0x0, DEMO_VALUE(0x28400, 0x185F8)},
    {"char/nin13/motbt2.dat", DEMO_VALUE(0x40055182, 0x40034F7C), 0x0, DEMO_VALUE(0x371C8, 0x208EC)},
    {"char/nin13/motrt2.dat", 0x4001C13E, 0x0, 0x103B4}, {"char/nin13/motrm2.dat", 0x4000A8D6, 0x0, 0x53E4},
    {"char/nin13/motfm2.dat", 0x4002C7BC, 0x0, 0x18900}, {"char/nin13/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin13/motes2.dat", 0x4000A956, 0x0, 0x58FC}, {"char/nin13/motem2.dat", 0x400153CE, 0x0, 0xBDEC},
    {"char/nin13/motec2.dat", 0x4000C1D4, 0x0, 0x6160}, {"char/nin13/motpm2.dat", 0x4001F8E2, 0x0, 0x13EC8},
    {"char/nin30/model0.dat", 0x400195B0, 0x0, 0xF9BC}, {"char/nin30/model1.dat", 0x4000E380, 0x0, 0x9368},
    {"char/nin13/motb2.dat", DEMO_VALUE(0x40067C5C, 0x40040FD2), 0x0, DEMO_VALUE(0x43A78, 0x288D0)},
    {"char/nin13/motr2.dat", 0x40028B14, 0x0, 0x18898},
    {"char/nin13/motf2.dat", 0x4004970A, 0x0, 0x2BF80}, {"char/nin13/motp2.dat", 0x40027110, 0x0, 0x19234},
    {"char/nin13/motc2.dat", 0x40003240, 0x0, 0x1D98}, {"char/nin13/mote2.dat", 0x40021204, 0x0, 0x126C4},
    {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs2.dat", DEMO_VALUE(0x4003FA14, 0x400287E0), 0x0, DEMO_VALUE(0x28400, 0x185F8)},
    {"char/nin13/motbt2.dat", DEMO_VALUE(0x40055182, 0x40034F7C), 0x0, DEMO_VALUE(0x371C8, 0x208EC)},
    {"char/nin13/motrt2.dat", 0x4001C13E, 0x0, 0x103B4},
    {"char/nin13/motrm2.dat", 0x4000A8D6, 0x0, 0x53E4}, {"char/nin13/motfm2.dat", 0x4002C7BC, 0x0, 0x18900},
    {"char/nin13/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin13/motes2.dat", 0x4000A956, 0x0, 0x58FC},
    {"char/nin13/motem2.dat", 0x400153CE, 0x0, 0xBDEC}, {"char/nin13/motec2.dat", 0x4000C1D4, 0x0, 0x6160},
    {"char/nin13/motpm2.dat", 0x4001F8E2, 0x0, 0x13EC8}, {"char/nin31/model0.dat", 0x400195B0, 0x0, 0xF8B0},
    {"char/nin31/model1.dat", 0x4000E380, 0x0, 0x926C},
    {"char/nin13/motb2.dat", DEMO_VALUE(0x40067C5C, 0x40040FD2), 0x0, DEMO_VALUE(0x43A78, 0x288D0)},
    {"char/nin13/motr2.dat", 0x40028B14, 0x0, 0x18898}, {"char/nin13/motf2.dat", 0x4004970A, 0x0, 0x2BF80},
    {"char/nin13/motp2.dat", 0x40027110, 0x0, 0x19234}, {"char/nin13/motc2.dat", 0x40003240, 0x0, 0x1D98},
    {"char/nin13/mote2.dat", 0x40021204, 0x0, 0x126C4}, {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs2.dat", DEMO_VALUE(0x4003FA14, 0x400287E0), 0x0, DEMO_VALUE(0x28400, 0x185F8)},
    {"char/nin13/motbt2.dat", DEMO_VALUE(0x40055182, 0x40034F7C), 0x0, DEMO_VALUE(0x371C8, 0x208EC)},
    {"char/nin13/motrt2.dat", 0x4001C13E, 0x0, 0x103B4}, {"char/nin13/motrm2.dat", 0x4000A8D6, 0x0, 0x53E4},
    {"char/nin13/motfm2.dat", 0x4002C7BC, 0x0, 0x18900}, {"char/nin13/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin13/motes2.dat", 0x4000A956, 0x0, 0x58FC}, {"char/nin13/motem2.dat", 0x400153CE, 0x0, 0xBDEC},
    {"char/nin13/motec2.dat", 0x4000C1D4, 0x0, 0x6160}, {"char/nin13/motpm2.dat", 0x4001F8E2, 0x0, 0x13EC8},
    {"char/nin32/model0.dat", 0x400195B0, 0x0, 0xF8B0}, {"char/nin32/model1.dat", 0x4000E380, 0x0, 0x9278},
    {"char/nin13/motb2.dat", DEMO_VALUE(0x40067C5C, 0x40040FD2), 0x0, DEMO_VALUE(0x43A78, 0x288D0)},
    {"char/nin13/motr2.dat", 0x40028B14, 0x0, 0x18898},
    {"char/nin13/motf2.dat", 0x4004970A, 0x0, 0x2BF80}, {"char/nin13/motp2.dat", 0x40027110, 0x0, 0x19234},
    {"char/nin13/motc2.dat", 0x40003240, 0x0, 0x1D98}, {"char/nin13/mote2.dat", 0x40021204, 0x0, 0x126C4},
    {"char/nin13/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin13/motbs2.dat", DEMO_VALUE(0x4003FA14, 0x400287E0), 0x0, DEMO_VALUE(0x28400, 0x185F8)},
    {"char/nin13/motbt2.dat", DEMO_VALUE(0x40055182, 0x40034F7C), 0x0, DEMO_VALUE(0x371C8, 0x208EC)},
    {"char/nin13/motrt2.dat", 0x4001C13E, 0x0, 0x103B4},
    {"char/nin13/motrm2.dat", 0x4000A8D6, 0x0, 0x53E4}, {"char/nin13/motfm2.dat", 0x4002C7BC, 0x0, 0x18900},
    {"char/nin13/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin13/motes2.dat", 0x4000A956, 0x0, 0x58FC},
    {"char/nin13/motem2.dat", 0x400153CE, 0x0, 0xBDEC}, {"char/nin13/motec2.dat", 0x4000C1D4, 0x0, 0x6160},
    {"char/nin13/motpm2.dat", 0x4001F8E2, 0x0, 0x13EC8}, {"char/nin33/model0.dat", 0x400150EC, 0x0, 0xDD9C},
    {"char/nin33/model1.dat", 0x4000F000, 0x0, 0x9BF8}, {"char/nin33/motb2.dat", 0x40049E14, 0x0, 0x2EB64},
    {"char/nin33/motr2.dat", 0x40027298, 0x0, 0x1892C}, {"char/nin33/motf2.dat", 0x40054A5E, 0x0, 0x33308},
    {"char/nin33/motp2.dat", 0x4002A87C, 0x0, 0x1B6D8}, {"char/nin33/motc2.dat", 0x40002DC4, 0x0, 0x1B18},
    {"char/nin33/mote2.dat", 0x40023C14, 0x0, 0x15948}, {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin33/motbs2.dat", 0x4002DC16, 0x0, 0x1BB68}, {"char/nin33/motbt2.dat", 0x4003BDA4, 0x0, 0x2535C},
    {"char/nin33/motrt2.dat", 0x4001D84C, 0x0, 0x11AE4}, {"char/nin33/motrm2.dat", 0x4000E09A, 0x0, 0x7BB0},
    {"char/nin33/motfm2.dat", 0x40031D66, 0x0, 0x1C7FC}, {"char/nin33/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin33/motes2.dat", 0x4000B4A4, 0x0, 0x64C4}, {"char/nin33/motem2.dat", 0x40018C14, 0x0, 0xF6E0},
    {"char/nin33/motec2.dat", 0x4000B88E, 0x0, 0x5B3C}, {"char/nin33/motpm2.dat", 0x40022658, 0x0, 0x15F24},
    {"char/nin34/model0.dat", 0x400150EC, 0x0, 0xDD6C}, {"char/nin34/model1.dat", 0x4000F000, 0x0, 0x9BCC},
    {"char/nin33/motb2.dat", 0x40049E14, 0x0, 0x2EB64}, {"char/nin33/motr2.dat", 0x40027298, 0x0, 0x1892C},
    {"char/nin33/motf2.dat", 0x40054A5E, 0x0, 0x33308}, {"char/nin33/motp2.dat", 0x4002A87C, 0x0, 0x1B6D8},
    {"char/nin33/motc2.dat", 0x40002DC4, 0x0, 0x1B18}, {"char/nin33/mote2.dat", 0x40023C14, 0x0, 0x15948},
    {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin33/motbs2.dat", 0x4002DC16, 0x0, 0x1BB68},
    {"char/nin33/motbt2.dat", 0x4003BDA4, 0x0, 0x2535C}, {"char/nin33/motrt2.dat", 0x4001D84C, 0x0, 0x11AE4},
    {"char/nin33/motrm2.dat", 0x4000E09A, 0x0, 0x7BB0}, {"char/nin33/motfm2.dat", 0x40031D66, 0x0, 0x1C7FC},
    {"char/nin33/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin33/motes2.dat", 0x4000B4A4, 0x0, 0x64C4},
    {"char/nin33/motem2.dat", 0x40018C14, 0x0, 0xF6E0}, {"char/nin33/motec2.dat", 0x4000B88E, 0x0, 0x5B3C},
    {"char/nin33/motpm2.dat", 0x40022658, 0x0, 0x15F24}, {"char/nin35/model0.dat", 0x400150EC, 0x0, 0xDD50},
    {"char/nin35/model1.dat", 0x4000F000, 0x0, 0x9BAC}, {"char/nin33/motb2.dat", 0x40049E14, 0x0, 0x2EB64},
    {"char/nin33/motr2.dat", 0x40027298, 0x0, 0x1892C}, {"char/nin33/motf2.dat", 0x40054A5E, 0x0, 0x33308},
    {"char/nin33/motp2.dat", 0x4002A87C, 0x0, 0x1B6D8}, {"char/nin33/motc2.dat", 0x40002DC4, 0x0, 0x1B18},
    {"char/nin33/mote2.dat", 0x40023C14, 0x0, 0x15948}, {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin33/motbs2.dat", 0x4002DC16, 0x0, 0x1BB68}, {"char/nin33/motbt2.dat", 0x4003BDA4, 0x0, 0x2535C},
    {"char/nin33/motrt2.dat", 0x4001D84C, 0x0, 0x11AE4}, {"char/nin33/motrm2.dat", 0x4000E09A, 0x0, 0x7BB0},
    {"char/nin33/motfm2.dat", 0x40031D66, 0x0, 0x1C7FC}, {"char/nin33/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin33/motes2.dat", 0x4000B4A4, 0x0, 0x64C4}, {"char/nin33/motem2.dat", 0x40018C14, 0x0, 0xF6E0},
    {"char/nin33/motec2.dat", 0x4000B88E, 0x0, 0x5B3C}, {"char/nin33/motpm2.dat", 0x40022658, 0x0, 0x15F24},
    {"char/nin36/model0.dat", 0x400150EC, 0x0, 0xDE80}, {"char/nin36/model1.dat", 0x4000F000, 0x0, 0x9CDC},
    {"char/nin33/motb2.dat", 0x40049E14, 0x0, 0x2EB64}, {"char/nin33/motr2.dat", 0x40027298, 0x0, 0x1892C},
    {"char/nin33/motf2.dat", 0x40054A5E, 0x0, 0x33308}, {"char/nin33/motp2.dat", 0x4002A87C, 0x0, 0x1B6D8},
    {"char/nin33/motc2.dat", 0x40002DC4, 0x0, 0x1B18}, {"char/nin33/mote2.dat", 0x40023C14, 0x0, 0x15948},
    {"char/nin33/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin33/motbs2.dat", 0x4002DC16, 0x0, 0x1BB68},
    {"char/nin33/motbt2.dat", 0x4003BDA4, 0x0, 0x2535C}, {"char/nin33/motrt2.dat", 0x4001D84C, 0x0, 0x11AE4},
    {"char/nin33/motrm2.dat", 0x4000E09A, 0x0, 0x7BB0}, {"char/nin33/motfm2.dat", 0x40031D66, 0x0, 0x1C7FC},
    {"char/nin33/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin33/motes2.dat", 0x4000B4A4, 0x0, 0x64C4},
    {"char/nin33/motem2.dat", 0x40018C14, 0x0, 0xF6E0}, {"char/nin33/motec2.dat", 0x4000B88E, 0x0, 0x5B3C},
    {"char/nin33/motpm2.dat", 0x40022658, 0x0, 0x15F24}, {"char/nin37/model0.dat", 0x40017300, 0x0, 0xF260},
    {"char/nin37/model1.dat", 0x40011D40, 0x0, 0xAED0}, {"char/nin37/motb2.dat", 0x4002D4D6, 0x0, 0x1C5A4},
    {"char/nin37/motr2.dat", 0x40015DEE, 0x0, 0xCFE0}, {"char/nin37/motf2.dat", 0x4002DB4C, 0x0, 0x18E78},
    {"char/nin37/motp2.dat", 0x40019FE2, 0x0, 0x10C58}, {"char/nin37/motc2.dat", 0x40003542, 0x0, 0x2188},
    {"char/nin37/mote2.dat", 0x400108C2, 0x0, 0x9730}, {"char/nin37/moto.dat", 0x4009C9B8, 0x0, 0x5C2D0},
    {"char/nin37/motbs2.dat", 0x4001E53A, 0x0, 0x116C8}, {"char/nin37/motbt2.dat", 0x4002241E, 0x0, 0x147A4},
    {"char/nin37/motrt2.dat", 0x40010B90, 0x0, 0x92D8}, {"char/nin37/motrm2.dat", 0x40008F30, 0x0, 0x453C},
    {"char/nin37/motfm2.dat", 0x4001D1D0, 0x0, 0xEAF8}, {"char/nin37/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin37/motes2.dat", 0x40007FCC, 0x0, 0x3DD4}, {"char/nin37/motem2.dat", 0x4000F10A, 0x0, 0x88EC},
    {"char/nin37/motec2.dat", 0x40004D48, 0x0, 0x1A78}, {"char/nin37/motpm2.dat", 0x400188F6, 0x0, 0xFBD8},
    {"char/nin38/model0.dat", 0x400196C0, 0x0, 0x126C0}, {"char/nin38/model1.dat", 0x40010B60, 0x0, 0xB3F4},
    {"char/nin38/motb2.dat", 0x4005DC16, 0x0, 0x38DAC},
    {"char/nin38/motr2.dat", DEMO_VALUE(0x40036ECC, 0x40034C00), 0x0, DEMO_VALUE(0x1FE14, 0x1E9A4)},
    {"char/nin38/motf2.dat", 0x4005E28A, 0x0, 0x34A04}, {"char/nin38/motp2.dat", 0x4003DFD2, 0x0, 0x25B94},
    {"char/nin38/motc2.dat", 0x40002920, 0x0, 0x15AC}, {"char/nin38/mote2.dat", 0x4002B206, 0x0, 0x18DDC},
    {"char/nin38/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC}, {"char/nin38/motbs2.dat", 0x4003AFA0, 0x0, 0x22830},
    {"char/nin38/motbt2.dat", 0x4004973E, 0x0, 0x2BE60},
    {"char/nin38/motrt2.dat", DEMO_VALUE(0x400290E0, 0x40026E14), 0x0, DEMO_VALUE(0x1789C, 0x16560)},
    {"char/nin38/motrm2.dat", 0x4000CAC8, 0x0, 0x66B4}, {"char/nin38/motfm2.dat", 0x4003594A, 0x0, 0x1C83C},
    {"char/nin38/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin38/motes2.dat", 0x4000DD92, 0x0, 0x7374},
    {"char/nin38/motem2.dat", 0x4001D630, 0x0, 0x111C0}, {"char/nin38/motec2.dat", 0x4000C4E0, 0x0, 0x5BBC},
    {"char/nin38/motpm2.dat", 0x40030736, 0x0, 0x1CAEC}, {"char/nin39/model0.dat", 0x4001F27C, 0x0, 0x154D0},
    {"char/nin39/model1.dat", 0x40012B00, 0x0, 0xC0A4}, {"char/nin39/motb2.dat", 0x4005DE26, 0x0, 0x3CDD8},
    {"char/nin39/motr2.dat", 0x4002C266, 0x0, 0x1B364}, {"char/nin39/motf2.dat", 0x40063F5E, 0x0, 0x3CA20},
    {"char/nin39/motp2.dat", 0x4003797E, 0x0, 0x2449C}, {"char/nin39/motc2.dat", 0x40004BAC, 0x0, 0x2FE0},
    {"char/nin39/mote2.dat", 0x4002A402, 0x0, 0x19B20}, {"char/nin39/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin39/motbs2.dat", 0x4003A81A, 0x0, 0x24E1C}, {"char/nin39/motbt2.dat", 0x4004C49A, 0x0, 0x30B2C},
    {"char/nin39/motrt2.dat", 0x4001FD10, 0x0, 0x12AC0}, {"char/nin39/motrm2.dat", 0x4000ECCE, 0x0, 0x80A8},
    {"char/nin39/motfm2.dat", 0x400358B2, 0x0, 0x1E9D4}, {"char/nin39/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin39/motes2.dat", 0x4000D5B0, 0x0, 0x7A18}, {"char/nin39/motem2.dat", 0x4002085C, 0x0, 0x143AC},
    {"char/nin39/motec2.dat", 0x400093AE, 0x0, 0x474C}, {"char/nin39/motpm2.dat", 0x4002CE76, 0x0, 0x1D144},
    {"char/nin40/model0.dat", 0x400118C8, 0x0, 0xD7B8}, {"char/nin40/model1.dat", 0x40007C20, 0x0, 0x52E8},
    {"char/nin40/motb2.dat", DEMO_VALUE(0x40041EE4, 0x40041B10), 0x0, DEMO_VALUE(0x28AE0, 0x28878)},
    {"char/nin40/motr2.dat", 0x4001D6F4, 0x0, 0x11378},
    {"char/nin40/motf2.dat", 0x40047664, 0x0, 0x2A50C}, {"char/nin40/motp2.dat", 0x40021F52, 0x0, 0x156BC},
    {"char/nin40/motc2.dat", 0x400030E2, 0x0, 0x1C34}, {"char/nin40/mote2.dat", 0x4001F04E, 0x0, 0x10888},
    {"char/nin40/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin40/motbs2.dat", DEMO_VALUE(0x40029F08, 0x400296AC), 0x0, DEMO_VALUE(0x18E30, 0x18924)},
    {"char/nin40/motbt2.dat", DEMO_VALUE(0x40034FFC, 0x400347F4), 0x0, DEMO_VALUE(0x20260, 0x1FD6C)},
    {"char/nin40/motrt2.dat", 0x40016ED4, 0x0, 0xD008},
    {"char/nin40/motrm2.dat", 0x4000AA58, 0x0, 0x5630}, {"char/nin40/motfm2.dat", 0x4002F530, 0x0, 0x1A5B8},
    {"char/nin40/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin40/motes2.dat", 0x4000AA9C, 0x0, 0x5AE0},
    {"char/nin40/motem2.dat", 0x40014292, 0x0, 0xAD54}, {"char/nin40/motec2.dat", 0x4000B870, 0x0, 0x5714},
    {"char/nin40/motpm2.dat", 0x4001AE56, 0x0, 0x10988}, {"char/nin41/model0.dat", 0x40018028, 0x0, 0x12FD0},
    {"char/nin41/model1.dat", 0x4000A1E0, 0x0, 0x6CCC}, {"char/nin41/motb2.dat", 0x4004F4A8, 0x0, 0x2FAF4},
    {"char/nin41/motr2.dat", DEMO_VALUE(0x4002C2E4, 0x4002BCF0), 0x0, DEMO_VALUE(0x1971C, 0x192D4)},
    {"char/nin41/motf2.dat", 0x40059A24, 0x0, 0x3356C},
    {"char/nin41/motp2.dat", 0x4002CCBE, 0x0, 0x1AE14}, {"char/nin41/motc2.dat", 0x40004272, 0x0, 0x2470},
    {"char/nin41/mote2.dat", 0x4002BD44, 0x0, 0x17730}, {"char/nin41/moto.dat", 0x4009C7A8, 0x0, 0x5C1DC},
    {"char/nin41/motbs2.dat", 0x4002FBC0, 0x0, 0x1B5F0}, {"char/nin41/motbt2.dat", 0x40040DCE, 0x0, 0x269B0},
    {"char/nin41/motrt2.dat", 0x40020A8A, 0x0, 0x123B4}, {"char/nin41/motrm2.dat", 0x4000D5C8, 0x0, 0x7070},
    {"char/nin41/motfm2.dat", 0x4003A152, 0x0, 0x20228}, {"char/nin41/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin41/motes2.dat", 0x4000E134, 0x0, 0x7100}, {"char/nin41/motem2.dat", 0x4001EFB4, 0x0, 0x10D88},
    {"char/nin41/motec2.dat", 0x4000D24C, 0x0, 0x6478}, {"char/nin41/motpm2.dat", 0x4002656A, 0x0, 0x17164},
    {"char/nin42/model0.dat", 0x40020FDC, 0x0, 0x17934}, {"char/nin42/model1.dat", 0x4000DFC0, 0x0, 0xA1F4},
    {"char/nin12/motb2.dat", DEMO_VALUE(0x400491DC, 0x40049138), 0x0, DEMO_VALUE(0x2F218, 0x2F164)},
    {"char/nin12/motr2.dat", DEMO_VALUE(0x4003E78C, 0x40031382), 0x0, DEMO_VALUE(0x27734, 0x1F8DC)},
    {"char/nin12/motf2.dat", DEMO_VALUE(0x400594E6, 0x4005105A), 0x0, DEMO_VALUE(0x366D0, 0x30DEC)},
    {"char/nin12/motp2.dat", DEMO_VALUE(0x4003BACE, 0x4002C1C6), 0x0, DEMO_VALUE(0x26448, 0x1CC24)},
    {"char/nin12/motc2.dat", 0x40002E32, 0x0, 0x1974}, {"char/nin12/mote2.dat", 0x4001E428, 0x0, 0x10C08},
    {"char/nin12/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin12/motbs2.dat", DEMO_VALUE(0x4002E5CE, 0x4002E522), 0x0, DEMO_VALUE(0x1CDC4, 0x1CD78)},
    {"char/nin12/motbt2.dat", DEMO_VALUE(0x40034F96, 0x40034EF2), 0x0, DEMO_VALUE(0x21264, 0x21214)},
    {"char/nin12/motrt2.dat", DEMO_VALUE(0x4003617C, 0x40028D72), 0x0, DEMO_VALUE(0x22188, 0x1A2BC)},
    {"char/nin12/motrm2.dat", DEMO_VALUE(0x4001ADC0, 0x40010670), 0x0, DEMO_VALUE(0xF458, 0x94DC)},
    {"char/nin12/motfm2.dat", DEMO_VALUE(0x40036AE8, 0x4002E65C), 0x0, DEMO_VALUE(0x1FD14, 0x1A2F0)},
    {"char/nin12/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin12/motes2.dat", 0x400094FC, 0x0, 0x4898},
    {"char/nin12/motem2.dat", 0x4001327A, 0x0, 0xAE18}, {"char/nin12/motec2.dat", 0x4000C15C, 0x0, 0x5F60},
    {"char/nin12/motpm2.dat", DEMO_VALUE(0x4003593C, 0x40026034), 0x0, DEMO_VALUE(0x22738, 0x18D34)},
    {"char/nin43/model0.dat", 0x40022D3C, 0x0, 0x191A4},
    {"char/nin43/model1.dat", 0x4000FD40, 0x0, 0xB958},
    {"char/nin20/motb2.dat", DEMO_VALUE(0x4004FA7A, 0x4003B996), 0x0, DEMO_VALUE(0x318CC, 0x25900)},
    {"char/nin20/motr2.dat", 0x400229E2, 0x0, 0x147AC}, {"char/nin20/motf2.dat", 0x4003FFC8, 0x0, 0x257DC},
    {"char/nin20/motp2.dat", DEMO_VALUE(0x40027A04, 0x4002C386), 0x0, DEMO_VALUE(0x1911C, 0x1C328)},
    {"char/nin20/motc2.dat", 0x40002F9A, 0x0, 0x1A28},
    {"char/nin20/mote2.dat", 0x400182F0, 0x0, 0xCC9C}, {"char/nin20/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin20/motbs2.dat", 0x400213EE, 0x0, 0x13540},
    {"char/nin20/motbt2.dat", DEMO_VALUE(0x40045FAE, 0x40031ECA), 0x0, DEMO_VALUE(0x2B330, 0x1F04C)},
    {"char/nin20/motrt2.dat", 0x40018A28, 0x0, 0xE00C}, {"char/nin20/motrm2.dat", 0x4000BDEA, 0x0, 0x61F8},
    {"char/nin20/motfm2.dat", 0x40024616, 0x0, 0x130CC}, {"char/nin20/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin20/motes2.dat", 0x40007B86, 0x0, 0x39A8}, {"char/nin20/motem2.dat", 0x4000F814, 0x0, 0x831C},
    {"char/nin20/motec2.dat", 0x4000A68C, 0x0, 0x4D44},
    {"char/nin20/motpm2.dat", DEMO_VALUE(0x4001FD24, 0x400246A6), 0x0, DEMO_VALUE(0x13CF4, 0x17314)},
    {"char/nin44/model0.dat", 0x40016320, 0x0, 0xE1BC}, {"char/nin44/model1.dat", 0x40012C40, 0x0, 0xB6F0},
    {"char/nin16/motb2.dat", DEMO_VALUE(0x40045C62, 0x400458E4), 0x0, DEMO_VALUE(0x2A1A0, 0x2A024)},
    {"char/nin16/motr2.dat", 0x40020E66, 0x0, 0x12FA0},
    {"char/nin16/motf2.dat", 0x4004D5C8, 0x0, 0x2C2FC}, {"char/nin16/motp2.dat", 0x40027776, 0x0, 0x171A4},
    {"char/nin16/motc2.dat", 0x400032EC, 0x0, 0x1EDC}, {"char/nin16/mote2.dat", 0x4001F090, 0x0, 0x107BC},
    {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs2.dat", DEMO_VALUE(0x4002A602, 0x4002A278), 0x0, DEMO_VALUE(0x182C4, 0x180AC)},
    {"char/nin16/motbt2.dat", DEMO_VALUE(0x4003643C, 0x400360EE), 0x0, DEMO_VALUE(0x20434, 0x2033C)},
    {"char/nin16/motrt2.dat", 0x4001768C, 0x0, 0xD18C},
    {"char/nin16/motrm2.dat", 0x4000BB46, 0x0, 0x5F20}, {"char/nin16/motfm2.dat", 0x4002C576, 0x0, 0x17A08},
    {"char/nin16/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin16/motes2.dat", 0x4000A4DC, 0x0, 0x5138},
    {"char/nin16/motem2.dat", 0x4001464C, 0x0, 0xB2AC}, {"char/nin16/motec2.dat", 0x4000A8BE, 0x0, 0x4E84},
    {"char/nin16/motpm2.dat", 0x40020A94, 0x0, 0x128C4}, {"char/nin45/model0.dat", 0x40016320, 0x0, 0xE198},
    {"char/nin45/model1.dat", 0x40012C40, 0x0, 0xB6CC},
    {"char/nin16/motb2.dat", DEMO_VALUE(0x40045C62, 0x400458E4), 0x0, DEMO_VALUE(0x2A1A0, 0x2A024)},
    {"char/nin16/motr2.dat", 0x40020E66, 0x0, 0x12FA0}, {"char/nin16/motf2.dat", 0x4004D5C8, 0x0, 0x2C2FC},
    {"char/nin16/motp2.dat", 0x40027776, 0x0, 0x171A4}, {"char/nin16/motc2.dat", 0x400032EC, 0x0, 0x1EDC},
    {"char/nin16/mote2.dat", 0x4001F090, 0x0, 0x107BC}, {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs2.dat", DEMO_VALUE(0x4002A602, 0x4002A278), 0x0, DEMO_VALUE(0x182C4, 0x180AC)},
    {"char/nin16/motbt2.dat", DEMO_VALUE(0x4003643C, 0x400360EE), 0x0, DEMO_VALUE(0x20434, 0x2033C)},
    {"char/nin16/motrt2.dat", 0x4001768C, 0x0, 0xD18C}, {"char/nin16/motrm2.dat", 0x4000BB46, 0x0, 0x5F20},
    {"char/nin16/motfm2.dat", 0x4002C576, 0x0, 0x17A08}, {"char/nin16/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin16/motes2.dat", 0x4000A4DC, 0x0, 0x5138}, {"char/nin16/motem2.dat", 0x4001464C, 0x0, 0xB2AC},
    {"char/nin16/motec2.dat", 0x4000A8BE, 0x0, 0x4E84}, {"char/nin16/motpm2.dat", 0x40020A94, 0x0, 0x128C4},
    {"char/nin46/model0.dat", 0x40016320, 0x0, 0xE1C4}, {"char/nin46/model1.dat", 0x40012C40, 0x0, 0xB6F8},
    {"char/nin16/motb2.dat", DEMO_VALUE(0x40045C62, 0x400458E4), 0x0, DEMO_VALUE(0x2A1A0, 0x2A024)},
    {"char/nin16/motr2.dat", 0x40020E66, 0x0, 0x12FA0},
    {"char/nin16/motf2.dat", 0x4004D5C8, 0x0, 0x2C2FC}, {"char/nin16/motp2.dat", 0x40027776, 0x0, 0x171A4},
    {"char/nin16/motc2.dat", 0x400032EC, 0x0, 0x1EDC}, {"char/nin16/mote2.dat", 0x4001F090, 0x0, 0x107BC},
    {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs2.dat", DEMO_VALUE(0x4002A602, 0x4002A278), 0x0, DEMO_VALUE(0x182C4, 0x180AC)},
    {"char/nin16/motbt2.dat", DEMO_VALUE(0x4003643C, 0x400360EE), 0x0, DEMO_VALUE(0x20434, 0x2033C)},
    {"char/nin16/motrt2.dat", 0x4001768C, 0x0, 0xD18C},
    {"char/nin16/motrm2.dat", 0x4000BB46, 0x0, 0x5F20}, {"char/nin16/motfm2.dat", 0x4002C576, 0x0, 0x17A08},
    {"char/nin16/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin16/motes2.dat", 0x4000A4DC, 0x0, 0x5138},
    {"char/nin16/motem2.dat", 0x4001464C, 0x0, 0xB2AC}, {"char/nin16/motec2.dat", 0x4000A8BE, 0x0, 0x4E84},
    {"char/nin16/motpm2.dat", 0x40020A94, 0x0, 0x128C4}, {"char/nin47/model0.dat", 0x40016320, 0x0, 0xE0FC},
    {"char/nin47/model1.dat", 0x40012C40, 0x0, 0xB630},
    {"char/nin16/motb2.dat", DEMO_VALUE(0x40045C62, 0x400458E4), 0x0, DEMO_VALUE(0x2A1A0, 0x2A024)},
    {"char/nin16/motr2.dat", 0x40020E66, 0x0, 0x12FA0}, {"char/nin16/motf2.dat", 0x4004D5C8, 0x0, 0x2C2FC},
    {"char/nin16/motp2.dat", 0x40027776, 0x0, 0x171A4}, {"char/nin16/motc2.dat", 0x400032EC, 0x0, 0x1EDC},
    {"char/nin16/mote2.dat", 0x4001F090, 0x0, 0x107BC}, {"char/nin16/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin16/motbs2.dat", DEMO_VALUE(0x4002A602, 0x4002A278), 0x0, DEMO_VALUE(0x182C4, 0x180AC)},
    {"char/nin16/motbt2.dat", DEMO_VALUE(0x4003643C, 0x400360EE), 0x0, DEMO_VALUE(0x20434, 0x2033C)},
    {"char/nin16/motrt2.dat", 0x4001768C, 0x0, 0xD18C}, {"char/nin16/motrm2.dat", 0x4000BB46, 0x0, 0x5F20},
    {"char/nin16/motfm2.dat", 0x4002C576, 0x0, 0x17A08}, {"char/nin16/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin16/motes2.dat", 0x4000A4DC, 0x0, 0x5138}, {"char/nin16/motem2.dat", 0x4001464C, 0x0, 0xB2AC},
    {"char/nin16/motec2.dat", 0x4000A8BE, 0x0, 0x4E84}, {"char/nin16/motpm2.dat", 0x40020A94, 0x0, 0x128C4},
    {"char/nin48/model0.dat", 0x40012910, 0x0, 0xCF04}, {"char/nin48/model1.dat", 0x4000D4C0, 0x0, 0x89BC},
    {"char/nin48/motb2.dat", 0x4004692A, 0x0, 0x2BDA0}, {"char/nin48/motr2.dat", 0x40022760, 0x0, 0x14394},
    {"char/nin48/motf2.dat", 0x40058C62, 0x0, 0x35348}, {"char/nin48/motp2.dat", 0x4002A978, 0x0, 0x1AF6C},
    {"char/nin48/motc2.dat", 0x40002E50, 0x0, 0x1A40}, {"char/nin48/mote2.dat", 0x400219D2, 0x0, 0x12A88},
    {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358}, {"char/nin48/motbs2.dat", 0x4002CEBA, 0x0, 0x1AC10},
    {"char/nin48/motbt2.dat", 0x4003BFE6, 0x0, 0x24E48}, {"char/nin48/motrt2.dat", 0x4001A25C, 0x0, 0xEC58},
    {"char/nin48/motrm2.dat", 0x4000BEC4, 0x0, 0x616C}, {"char/nin48/motfm2.dat", 0x40033CDA, 0x0, 0x1D2AC},
    {"char/nin48/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin48/motes2.dat", 0x4000B02E, 0x0, 0x5BDC},
    {"char/nin48/motem2.dat", 0x400168E2, 0x0, 0xCD08}, {"char/nin48/motec2.dat", 0x4000C4EC, 0x0, 0x5E34},
    {"char/nin48/motpm2.dat", 0x4002346C, 0x0, 0x16348}, {"char/nin49/model0.dat", 0x40012910, 0x0, 0xCEDC},
    {"char/nin49/model1.dat", 0x4000D4C0, 0x0, 0x8994}, {"char/nin48/motb2.dat", 0x4004692A, 0x0, 0x2BDA0},
    {"char/nin48/motr2.dat", 0x40022760, 0x0, 0x14394}, {"char/nin48/motf2.dat", 0x40058C62, 0x0, 0x35348},
    {"char/nin48/motp2.dat", 0x4002A978, 0x0, 0x1AF6C}, {"char/nin48/motc2.dat", 0x40002E50, 0x0, 0x1A40},
    {"char/nin48/mote2.dat", 0x400219D2, 0x0, 0x12A88}, {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358},
    {"char/nin48/motbs2.dat", 0x4002CEBA, 0x0, 0x1AC10}, {"char/nin48/motbt2.dat", 0x4003BFE6, 0x0, 0x24E48},
    {"char/nin48/motrt2.dat", 0x4001A25C, 0x0, 0xEC58}, {"char/nin48/motrm2.dat", 0x4000BEC4, 0x0, 0x616C},
    {"char/nin48/motfm2.dat", 0x40033CDA, 0x0, 0x1D2AC}, {"char/nin48/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin48/motes2.dat", 0x4000B02E, 0x0, 0x5BDC}, {"char/nin48/motem2.dat", 0x400168E2, 0x0, 0xCD08},
    {"char/nin48/motec2.dat", 0x4000C4EC, 0x0, 0x5E34}, {"char/nin48/motpm2.dat", 0x4002346C, 0x0, 0x16348},
    {"char/nin50/model0.dat", 0x40013AD4, 0x0, 0xDDC8}, {"char/nin50/model1.dat", 0x4000D7E0, 0x0, 0x8C38},
    {"char/nin48/motb2.dat", 0x4004692A, 0x0, 0x2BDA0}, {"char/nin48/motr2.dat", 0x40022760, 0x0, 0x14394},
    {"char/nin48/motf2.dat", 0x40058C62, 0x0, 0x35348}, {"char/nin48/motp2.dat", 0x4002A978, 0x0, 0x1AF6C},
    {"char/nin48/motc2.dat", 0x40002E50, 0x0, 0x1A40}, {"char/nin48/mote2.dat", 0x400219D2, 0x0, 0x12A88},
    {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358}, {"char/nin48/motbs2.dat", 0x4002CEBA, 0x0, 0x1AC10},
    {"char/nin48/motbt2.dat", 0x4003BFE6, 0x0, 0x24E48}, {"char/nin48/motrt2.dat", 0x4001A25C, 0x0, 0xEC58},
    {"char/nin48/motrm2.dat", 0x4000BEC4, 0x0, 0x616C}, {"char/nin48/motfm2.dat", 0x40033CDA, 0x0, 0x1D2AC},
    {"char/nin48/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin48/motes2.dat", 0x4000B02E, 0x0, 0x5BDC},
    {"char/nin48/motem2.dat", 0x400168E2, 0x0, 0xCD08}, {"char/nin48/motec2.dat", 0x4000C4EC, 0x0, 0x5E34},
    {"char/nin48/motpm2.dat", 0x4002346C, 0x0, 0x16348}, {"char/nin51/model0.dat", 0x40012910, 0x0, 0xCEB0},
    {"char/nin51/model1.dat", 0x4000D4C0, 0x0, 0x8968}, {"char/nin48/motb2.dat", 0x4004692A, 0x0, 0x2BDA0},
    {"char/nin48/motr2.dat", 0x40022760, 0x0, 0x14394}, {"char/nin48/motf2.dat", 0x40058C62, 0x0, 0x35348},
    {"char/nin48/motp2.dat", 0x4002A978, 0x0, 0x1AF6C}, {"char/nin48/motc2.dat", 0x40002E50, 0x0, 0x1A40},
    {"char/nin48/mote2.dat", 0x400219D2, 0x0, 0x12A88}, {"char/nin48/moto.dat", 0x4004E820, 0x0, 0x2E358},
    {"char/nin48/motbs2.dat", 0x4002CEBA, 0x0, 0x1AC10}, {"char/nin48/motbt2.dat", 0x4003BFE6, 0x0, 0x24E48},
    {"char/nin48/motrt2.dat", 0x4001A25C, 0x0, 0xEC58}, {"char/nin48/motrm2.dat", 0x4000BEC4, 0x0, 0x616C},
    {"char/nin48/motfm2.dat", 0x40033CDA, 0x0, 0x1D2AC}, {"char/nin48/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin48/motes2.dat", 0x4000B02E, 0x0, 0x5BDC}, {"char/nin48/motem2.dat", 0x400168E2, 0x0, 0xCD08},
    {"char/nin48/motec2.dat", 0x4000C4EC, 0x0, 0x5E34}, {"char/nin48/motpm2.dat", 0x4002346C, 0x0, 0x16348},
    {"char/nin52/model0.dat", 0x4001AE1C, 0x0, 0x1157C}, {"char/nin52/model1.dat", 0x4000FFE0, 0x0, 0x9BD8},
    {"char/nin27/motb2.dat", DEMO_VALUE(0x4003EC76, 0x4003D09E), 0x0, DEMO_VALUE(0x2815C, 0x26BD8)},
    {"char/nin27/motr2.dat", 0x4001CB5C, 0x0, 0x11928},
    {"char/nin27/motf2.dat", 0x4004BA56, 0x0, 0x2DB30}, {"char/nin27/motp2.dat", 0x4001D9BA, 0x0, 0x1275C},
    {"char/nin27/motc2.dat", 0x400034E6, 0x0, 0x1EF0}, {"char/nin27/mote2.dat", 0x4001B818, 0x0, 0xF9C8},
    {"char/nin27/moto.dat", 0x400336E0, 0x0, 0x1FB54}, {"char/nin27/motbs2.dat", 0x40024AC6, 0x0, 0x161B0},
    {"char/nin27/motbt2.dat", DEMO_VALUE(0x40035000, 0x40033428), 0x0, DEMO_VALUE(0x2152C, 0x1FF84)},
    {"char/nin27/motrt2.dat", 0x40013EBC, 0x0, 0xB978},
    {"char/nin27/motrm2.dat", 0x4000A3F0, 0x0, 0x51B4}, {"char/nin27/motfm2.dat", 0x40029748, 0x0, 0x17464},
    {"char/nin27/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8}, {"char/nin27/motes2.dat", 0x40008E8E, 0x0, 0x4890},
    {"char/nin27/motem2.dat", 0x40010250, 0x0, 0x9470}, {"char/nin27/motec2.dat", 0x4000C09C, 0x0, 0x613C},
    {"char/nin27/motpm2.dat", 0x40018694, 0x0, 0xF23C}, {"char/nin53/model0.dat", 0x4001A71C, 0x0, 0x112D0},
    {"char/nin53/model1.dat", 0x4000F8E0, 0x0, 0x9924},
    {"char/nin27/motb2.dat", DEMO_VALUE(0x4003EC76, 0x4003D09E), 0x0, DEMO_VALUE(0x2815C, 0x26BD8)},
    {"char/nin27/motr2.dat", 0x4001CB5C, 0x0, 0x11928}, {"char/nin27/motf2.dat", 0x4004BA56, 0x0, 0x2DB30},
    {"char/nin27/motp2.dat", 0x4001D9BA, 0x0, 0x1275C}, {"char/nin27/motc2.dat", 0x400034E6, 0x0, 0x1EF0},
    {"char/nin27/mote2.dat", 0x4001B818, 0x0, 0xF9C8}, {"char/nin27/moto.dat", 0x400336E0, 0x0, 0x1FB54},
    {"char/nin27/motbs2.dat", 0x40024AC6, 0x0, 0x161B0},
    {"char/nin27/motbt2.dat", DEMO_VALUE(0x40035000, 0x40033428), 0x0, DEMO_VALUE(0x2152C, 0x1FF84)},
    {"char/nin27/motrt2.dat", 0x40013EBC, 0x0, 0xB978}, {"char/nin27/motrm2.dat", 0x4000A3F0, 0x0, 0x51B4},
    {"char/nin27/motfm2.dat", 0x40029748, 0x0, 0x17464}, {"char/nin27/motrtoy2.dat", 0x40003D7E, 0x0, 0xAE8},
    {"char/nin27/motes2.dat", 0x40008E8E, 0x0, 0x4890}, {"char/nin27/motem2.dat", 0x40010250, 0x0, 0x9470},
    {"char/nin27/motec2.dat", 0x4000C09C, 0x0, 0x613C}, {"char/nin27/motpm2.dat", 0x40018694, 0x0, 0xF23C},
};
CHECK_ROWS(CharacterMotionFiles_debug, DEMO_VALUE(1, 2) * NUM_CHOOSABLE_CHARACTERS * CHARACTER_FILE_COUNT);

static u32 DebugBallFiles[8] = {
    ASSET_PROP_BALL,
    ASSET_PROP_TOY_BALL,
};

static u32 HandPoseEventSetFiles_debug[120] = {
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_00,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_01,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_02,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_03,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_04,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_05,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_06,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_07,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_08,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_09,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_10,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_11,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_12,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_13,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_14,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_15,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_16,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_17,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_18,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_19,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_20,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_21,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_22,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_23,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_24,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_25,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_26,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_27,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_28,
    ASSET_CHAR_SHARED_HANDPOSE_EVENT_SET_29,
};

#define DEBUG_HAND_FILES_PER_CHARACTER 4 // hand models per character in DebugCharacterHandFiles
#if VERSION >= VERSION_JP
static u32 DebugCharacterHandFiles[] = {
    ASSET_HAND_DEBUG_VIEWER_MARIO,
    ASSET_HAND_DEBUG_VIEWER_LUIGI,
    ASSET_HAND_DEBUG_VIEWER_DONKEY_KONG,
    ASSET_HAND_DEBUG_VIEWER_DIDDY_KONG,
    ASSET_HAND_DEBUG_VIEWER_PEACH,
    ASSET_HAND_DEBUG_VIEWER_DAISY,
    ASSET_HAND_DEBUG_VIEWER_YOSHI,
    ASSET_HAND_DEBUG_VIEWER_BABY_MARIO,
    ASSET_HAND_DEBUG_VIEWER_BABY_LUIGI,
    ASSET_HAND_DEBUG_VIEWER_BOWSER,
    ASSET_HAND_DEBUG_VIEWER_WARIO,
    ASSET_HAND_DEBUG_VIEWER_WALUIGI,
    ASSET_HAND_DEBUG_VIEWER_KOOPA_TROOPA_GREEN,
    ASSET_HAND_DEBUG_VIEWER_TOAD_RED,
    ASSET_HAND_DEBUG_VIEWER_BOO,
    ASSET_HAND_DEBUG_VIEWER_TOADETTE,
    ASSET_HAND_DEBUG_VIEWER_SHY_GUY_RED,
    ASSET_HAND_DEBUG_VIEWER_BIRDO,
    ASSET_HAND_DEBUG_VIEWER_MONTY_MOLE,
    ASSET_HAND_DEBUG_VIEWER_BOWSER_JR,
    ASSET_HAND_DEBUG_VIEWER_PARATROOPA_RED,
    ASSET_HAND_DEBUG_VIEWER_PIANTA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_PIANTA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_PIANTA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_NOKI_BLUE,
    ASSET_HAND_DEBUG_VIEWER_NOKI_BLUE,
    ASSET_HAND_DEBUG_VIEWER_NOKI_BLUE,
    ASSET_HAND_DEBUG_VIEWER_HAMMER_BRO,
    ASSET_HAND_DEBUG_VIEWER_TOADSWORTH,
    ASSET_HAND_DEBUG_VIEWER_TOAD_RED,
    ASSET_HAND_DEBUG_VIEWER_TOAD_RED,
    ASSET_HAND_DEBUG_VIEWER_TOAD_RED,
    ASSET_HAND_DEBUG_VIEWER_TOAD_RED,
    ASSET_HAND_DEBUG_VIEWER_MAGIKOOPA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_MAGIKOOPA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_MAGIKOOPA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_MAGIKOOPA_BLUE,
    ASSET_HAND_DEBUG_VIEWER_KING_BOO,
    ASSET_HAND_DEBUG_VIEWER_PETEY_PIRANHA,
    ASSET_HAND_DEBUG_VIEWER_DIXIE_KONG,
    ASSET_HAND_DEBUG_VIEWER_GOOMBA,
    ASSET_HAND_DEBUG_VIEWER_PARAGOOMBA,
    ASSET_HAND_DEBUG_VIEWER_KOOPA_TROOPA_GREEN,
    ASSET_HAND_DEBUG_VIEWER_PARATROOPA_RED,
    ASSET_HAND_DEBUG_VIEWER_SHY_GUY_RED,
    ASSET_HAND_DEBUG_VIEWER_SHY_GUY_RED,
    ASSET_HAND_DEBUG_VIEWER_SHY_GUY_RED,
    ASSET_HAND_DEBUG_VIEWER_SHY_GUY_RED,
    ASSET_HAND_DEBUG_VIEWER_DRY_BONES_GRAY,
    ASSET_HAND_DEBUG_VIEWER_DRY_BONES_GRAY,
    ASSET_HAND_DEBUG_VIEWER_DRY_BONES_GRAY,
    ASSET_HAND_DEBUG_VIEWER_DRY_BONES_GRAY,
    ASSET_HAND_DEBUG_VIEWER_FIRE_BRO,
    ASSET_HAND_DEBUG_VIEWER_BOOMERANG_BRO,
};
CHECK_ROWS(DebugCharacterHandFiles, NUM_CHOOSABLE_CHARACTERS * DEBUG_HAND_FILES_PER_CHARACTER);
#else // the demos have no hand models here
static u32 DebugCharacterHandFiles[4] = {0};
#endif

/* The first animation of each MOTION_CATEGORY. */
static u8 gMotionCategoryBaseIds[8] = {
    CHARACTER_ANIM_BATTER_STANCE,
    CHARACTER_ANIM_BASERUN,
    CHARACTER_ANIM_FIELD_STANCE,
    CHARACTER_ANIM_PITCHER_STANCE,
    CHARACTER_ANIM_CATCHER_STANCE,
    CHARACTER_ANIM_MENU_IDLE,
};

static u32 gGroundTextureFile[4] = {0x0, DEMO_VALUE(0x0, 0x200), DEMO_VALUE(0x0, EU_US_JP(0x18C61000, 0x18AAF800, 0x18AA0800)), DEMO_VALUE(0x0, 0x15450)};

static u32 gAttachModelFile[4] = {ASSET_PROP_MUSHROOM_CUP};
static u8 lbl_1_data_A960[16] = {3, 3};
static const char *gHandModelNames[2] = {"HAND", "GLOVE"};

static s16 gCharViewCharacterIds[] = {
    0, 1, 2, 3, 4, 5, 6, 7,
    8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23,
    24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53,
};
CHECK_ROWS(gCharViewCharacterIds, NUM_CHOOSABLE_CHARACTERS);

static DbgDrawRow gCaptureCubeDraw[2] = {
    {0, charView_drawCaptureCube},
    {0, charView_drawCaptureCube},
};

static DbgDrawRow gGroundDraw[2] = {
    {2, charView_drawGround},
    {2, charView_drawGround},
};

static DbgDrawRow gBoneDraw[2] = {
    {2, charView_drawBones},
    {2, charView_drawBones},
};

static DbgDrawRow gSpotlightDraw[2] = {
    {2, charView_drawSpotlight},
    {2, charView_drawSpotlight},
};

static f32 gMotionSpeed = 0.5f;

static u8 gHideBones = TRUE;

static const char *gGroundNames[2] = {"MARIO CRAY", "MARIO GRASS"};

static void (*gCharViewPages[CHAR_VIEW_PAGE_COUNT])(void) = {
    charView_topPage, charView_mainPage, charView_editLights, charView_cameraPage, charView_motionPage, charView_bonePage, charView_highlightPage, charView_sequencePage, charView_trackedBodyPage,
    charView_lookAtPage, charView_effectMenuPage, charView_bouncingParticlesPage, charView_fireworkPage, charView_burstEffectPage, charView_movingEffectPage, charView_flareEffectPage, charView_fireEffectPage, charView_rotatingParticlesPage,
};

static char gCameraPageTitle[0x40] = "CAMERA";

static char gModelPageTitle[0x40] = "MODEL";

// The draw list passes the node, which charView_setNearProjection does not take.
#ifdef __MWERKS__
#define NEAR_PROJECTION_DRAW ((void (*)(DrawCallbackNode*))charView_setNearProjection)
#else
static void charView_nearProjectionDraw(DrawCallbackNode* node) {
    charView_setNearProjection();
}
#define NEAR_PROJECTION_DRAW charView_nearProjectionDraw
#endif
static DrawCallbackNode gNearProjectionDraw[2] = {
    {2, NEAR_PROJECTION_DRAW},
    {2, NEAR_PROJECTION_DRAW},
};

static f32 lbl_1_data_AC8C = -2.0f;

#define ATTACH_MODEL_COUNT 5 // entries in gAttachModels
static s8 gAttachModelIndex = -1; // entry in gAttachModels, -1 = none
static u8 lbl_1_data_AC91 = 0xA;

static const char *gModelVariantNames[2] = {"raw", "reduct"}; // model0.dat, model1.dat

static DbgDrawRow gModelDraw[2] = {
    {2, charView_drawModel},
    {2, charView_drawModel},
};

static Vec gModelRotation = {0.0f, 0.0f, 0.0f};

static Vec gFlyCamUp = {0.0f, 1.0f, 0.0f};

static Vec gOrbitCamUp = {0.0f, 1.0f, 0.0f};

static Vec gCubeVertices[8] = {
    {-2.5f, -1.0f, 9.5f},
    {-2.5f, -1.0f, 10.5f},
    {-1.5f, -1.0f, 10.5f},
    {-1.5f, -1.0f, 9.5f},
    {-2.5f, 0.0f, 9.5f},
    {-2.5f, 0.0f, 10.5f},
    {-1.5f, 0.0f, 10.5f},
    {-1.5f, 0.0f, 9.5f},
};

static u8 gCubeFaces[6][4] = {
    0x00, 0x03, 0x02, 0x01,
    0x04, 0x05, 0x06, 0x07,
    0x00, 0x04, 0x07, 0x03,
    0x03, 0x07, 0x06, 0x02,
    0x02, 0x06, 0x05, 0x01,
    0x01, 0x05, 0x04, 0x00,
};

static u32 gCubeFaceColors[6] = {
    0xFF0000FF, 0xFF00FF, 0xFFFF, 0xFFFF00FF, 0xFF00FFFF, 0xFFFFFF,
};

static f32 lbl_1_data_ADC0 = -1.0f;

static u32 lbl_1_data_ADC4[7] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
};

static u32 teamStarModelFileDescriptorDebug[4] = {
    ASSET_PROP_TEAM_STAR,
};

static u32 gBouncingColor = 0xFF000080;
static s32 gBouncingCount = 0x400;
static f32 gBouncingSpeed = 1.0f;
static u32 gBouncingSpawnFrames = 0x3C;
static f32 gBouncingSize = 0.08f;
static Vec gBouncingPos = {0.0f, 0.0f, 10.0f};
static s16 gBouncingPitch = ANGLE4K(45);
static s16 gBouncingYaw = 0xBF8;
static Vec gBouncingDir = {0.0f, -1.0f, 0.0f};

/* Firework shapes, as in game/animation/scene_effects.c. Nothing in debug.rel reads them. */
static FireworkPoint gFireworkPoints0[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0x0000},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint gFireworkPoints1[81] = {
    {0x8050, 0x8000, 0x8000, 0x8000}, {0, 0x5DAB, 0x5319, 0x3E5A}, {0, 0x8000, 0x386E, 0x3E5A}, {0, 0x5772, 0x28ED, 0x3E5A},
    {0, 0x48CC, 0x0000, 0x3E5A}, {0, 0x2D7F, 0x21DA, 0x3E5A}, {0, 0x0223, 0x2335, 0x3E5A}, {0, 0x19CA, 0x47A8, 0x3E5A},
    {0, 0x0DAC, 0x7165, 0x3E5A}, {0, 0x3791, 0x6618, 0x3E5A}, {0, 0x5B76, 0x7E83, 0x3E5A}, {0, 0x17D1, 0x2287, 0x3E5A},
    {0, 0x0DF6, 0x356D, 0x3E5A}, {0, 0x5021, 0x1475, 0x3E5A}, {0, 0x3B26, 0x10EB, 0x3E5A}, {0, 0x6ED5, 0x45C2, 0x3E5A},
    {0, 0x6BBA, 0x30AE, 0x3E5A}, {0, 0x4982, 0x724E, 0x3E5A}, {0, 0x5C92, 0x68CD, 0x3E5A}, {0, 0x13BA, 0x5C86, 0x3E5A},
    {0, 0x229E, 0x6BBD, 0x3E5A}, {0, 0x22AA, 0x222F, 0x3E5A}, {0, 0x0CFC, 0x22DD, 0x3E5A}, {0, 0x13E1, 0x3E8A, 0x3E5A},
    {0, 0x080C, 0x2C52, 0x3E5A}, {0, 0x53C9, 0x1EB1, 0x3E5A}, {0, 0x4C75, 0x0A3C, 0x3E5A}, {0, 0x3451, 0x1964, 0x3E5A},
    {0, 0x41F7, 0x0875, 0x3E5A}, {0, 0x6640, 0x4C6F, 0x3E5A}, {0, 0x776A, 0x3F18, 0x3E5A}, {0, 0x6198, 0x2CCC, 0x3E5A},
    {0, 0x75DD, 0x348C, 0x3E5A}, {0, 0x4089, 0x6C31, 0x3E5A}, {0, 0x527A, 0x7867, 0x3E5A}, {0, 0x5D1D, 0x5DF4, 0x3E5A},
    {0, 0x5C04, 0x73A8, 0x3E5A}, {0, 0x10B3, 0x66F6, 0x3E5A}, {0, 0x16C4, 0x5217, 0x3E5A}, {0, 0x2D16, 0x68E9, 0x3E5A},
    {0, 0x1826, 0x6E91, 0x3E5A}, {1, 0x50ED, 0x4C34, 0x3E5A}, {1, 0x65A1, 0x3C1F, 0x3E5A}, {1, 0x4D2D, 0x32C3, 0x3E5A},
    {1, 0x4457, 0x1A14, 0x3E5A}, {1, 0x33DF, 0x2E81, 0x3E5A}, {1, 0x19B7, 0x2F51, 0x3E5A}, {1, 0x27FC, 0x454E, 0x3E5A},
    {1, 0x20AD, 0x5E7A, 0x3E5A}, {1, 0x39F0, 0x57A8, 0x3E5A}, {1, 0x4F98, 0x6665, 0x3E5A}, {1, 0x26CC, 0x2EE8, 0x3E5A},
    {1, 0x20DB, 0x3A4E, 0x3E5A}, {1, 0x48C1, 0x266C, 0x3E5A}, {1, 0x3C1A, 0x244B, 0x3E5A}, {1, 0x5B48, 0x4429, 0x3E5A},
    {1, 0x5966, 0x3771, 0x3E5A}, {1, 0x44C3, 0x5F05, 0x3E5A}, {1, 0x5043, 0x594C, 0x3E5A}, {1, 0x2453, 0x51E4, 0x3E5A},
    {1, 0x2D4F, 0x5B12, 0x3E5A}, {1, 0x2D54, 0x2EB4, 0x3E5A}, {1, 0x2042, 0x2F1D, 0x3E5A}, {1, 0x246A, 0x3FCE, 0x3E5A},
    {1, 0x1D49, 0x34D1, 0x3E5A}, {1, 0x4AF8, 0x2C99, 0x3E5A}, {1, 0x468C, 0x2042, 0x3E5A}, {1, 0x37FC, 0x2965, 0x3E5A},
    {1, 0x4037, 0x1F2E, 0x3E5A}, {1, 0x561B, 0x4830, 0x3E5A}, {1, 0x6073, 0x4023, 0x3E5A}, {1, 0x534A, 0x351A, 0x3E5A},
    {1, 0x5F85, 0x39C8, 0x3E5A}, {1, 0x3F59, 0x5B57, 0x3E5A}, {1, 0x4A2F, 0x62B6, 0x3E5A}, {1, 0x5098, 0x52C1, 0x3E5A},
    {1, 0x4FED, 0x5FD7, 0x3E5A}, {1, 0x227F, 0x5830, 0x3E5A}, {1, 0x2628, 0x4B97, 0x3E5A}, {1, 0x33A1, 0x595D, 0x3E5A},
    {1, 0x26FD, 0x5CC8, 0x3E5A},
};

static FireworkPoint gFireworkPoints2[81] = {
    {0x8050, 0x8000, 0x8000, 0x8000}, {0, 0x6120, 0x3828, 0x3C7E}, {0, 0x69EF, 0x0F41, 0x3C7E}, {0, 0x4273, 0x1CE8, 0x3C7E},
    {0, 0x1E50, 0x07CA, 0x3C7E}, {0, 0x1F20, 0x31A5, 0x3C7E}, {0, 0x0000, 0x4D7A, 0x3C7E}, {0, 0x27FC, 0x59B8, 0x3C7E},
    {0, 0x38E2, 0x7FFF, 0x3C7E}, {0, 0x50C6, 0x5DBE, 0x3C7E}, {0, 0x7A5A, 0x598A, 0x3C7E}, {0, 0x0F90, 0x3F91, 0x3C7E},
    {0, 0x13FE, 0x539A, 0x3C7E}, {0, 0x3060, 0x1259, 0x3C7E}, {0, 0x1EB8, 0x1CB9, 0x3C7E}, {0, 0x6589, 0x23B4, 0x3C7E},
    {0, 0x562F, 0x1613, 0x3C7E}, {0, 0x6591, 0x5BA4, 0x3C7E}, {0, 0x6DBF, 0x48DA, 0x3C7E}, {0, 0x306E, 0x6CDC, 0x3C7E},
    {0, 0x44D4, 0x6EDD, 0x3C7E}, {0, 0x1758, 0x389B, 0x3C7E}, {0, 0x07C8, 0x4684, 0x3C7E}, {0, 0x1DFC, 0x56A8, 0x3C7E},
    {0, 0x09FD, 0x508A, 0x3C7E}, {0, 0x3968, 0x17A2, 0x3C7E}, {0, 0x2758, 0x0D13, 0x3C7E}, {0, 0x1EEC, 0x272F, 0x3C7E},
    {0, 0x1E84, 0x1240, 0x3C7E}, {0, 0x6353, 0x2DEE, 0x3C7E}, {0, 0x67BC, 0x197A, 0x3C7E}, {0, 0x4C50, 0x197D, 0x3C7E},
    {0, 0x600F, 0x12AB, 0x3C7E}, {0, 0x5B2C, 0x5CB0, 0x3C7E}, {0, 0x6FF7, 0x5A98, 0x3C7E}, {0, 0x6770, 0x4081, 0x3C7E},
    {0, 0x740E, 0x5131, 0x3C7E}, {0, 0x34A8, 0x766F, 0x3C7E}, {0, 0x2C36, 0x634B, 0x3C7E}, {0, 0x4ACC, 0x664E, 0x3C7E},
    {0, 0x3EDA, 0x7770, 0x3C7E}, {1, 0x5377, 0x3AF4, 0x3C7E}, {1, 0x58C7, 0x2249, 0x3C7E}, {1, 0x40F4, 0x2A87, 0x3C7E},
    {1, 0x2B2B, 0x1DCB, 0x3C7E}, {1, 0x2BA8, 0x3709, 0x3C7E}, {1, 0x18DF, 0x47D1, 0x3C7E}, {1, 0x30FF, 0x4F34, 0x3C7E},
    {1, 0x3B30, 0x664B, 0x3C7E}, {1, 0x499A, 0x51A1, 0x3C7E}, {1, 0x62AD, 0x4F19, 0x3C7E}, {1, 0x2244, 0x3F6D, 0x3C7E},
    {1, 0x24EF, 0x4B83, 0x3C7E}, {1, 0x360E, 0x2427, 0x3C7E}, {1, 0x2B69, 0x2A69, 0x3C7E}, {1, 0x561F, 0x2EA0, 0x3C7E},
    {1, 0x4CDE, 0x2668, 0x3C7E}, {1, 0x5625, 0x505B, 0x3C7E}, {1, 0x5B13, 0x4508, 0x3C7E}, {1, 0x3619, 0x5ABE, 0x3C7E},
    {1, 0x4265, 0x5BF6, 0x3C7E}, {1, 0x26F6, 0x3B3B, 0x3C7E}, {1, 0x1D91, 0x439F, 0x3C7E}, {1, 0x2AF7, 0x4D5B, 0x3C7E},
    {1, 0x1EE7, 0x49AA, 0x3C7E}, {1, 0x3B82, 0x2756, 0x3C7E}, {1, 0x309C, 0x20F9, 0x3C7E}, {1, 0x2B88, 0x30B8, 0x3C7E},
    {1, 0x2B49, 0x241A, 0x3C7E}, {1, 0x54C9, 0x34C9, 0x3C7E}, {1, 0x5772, 0x2874, 0x3C7E}, {1, 0x46E9, 0x2877, 0x3C7E},
    {1, 0x52D3, 0x2458, 0x3C7E}, {1, 0x4FDE, 0x50FF, 0x3C7E}, {1, 0x5C69, 0x4FBA, 0x3C7E}, {1, 0x5743, 0x3FFE, 0x3C7E},
    {1, 0x5EE0, 0x4A0F, 0x3C7E}, {1, 0x38A3, 0x6085, 0x3C7E}, {1, 0x338C, 0x54FB, 0x3C7E}, {1, 0x45FE, 0x56CB, 0x3C7E},
    {1, 0x3EC9, 0x6120, 0x3C7E},
};

static FireworkPoint gFireworkPoints3[81] = {
    {0x8050, 0x8000, 0x8000, 0x8000}, {0, 0x5C78, 0x29EB, 0x3AC7}, {0, 0x56B2, 0x0000, 0x3AC7}, {0, 0x35E3, 0x1AA4, 0x3AC7},
    {0, 0x0C40, 0x1313, 0x3AC7}, {0, 0x1B81, 0x3A90, 0x3AC7}, {0, 0x078B, 0x5FC6, 0x3AC7}, {0, 0x31C6, 0x5D95, 0x3AC7},
    {0, 0x4F13, 0x7C1D, 0x3AC7}, {0, 0x59EF, 0x534B, 0x3AC7}, {0, 0x8000, 0x40EC, 0x3AC7}, {0, 0x1185, 0x4D2C, 0x3AC7},
    {0, 0x1CA9, 0x5EAF, 0x3AC7}, {0, 0x2110, 0x16DA, 0x3AC7}, {0, 0x13DF, 0x26D1, 0x3AC7}, {0, 0x5994, 0x14F6, 0x3AC7},
    {0, 0x4649, 0x0D52, 0x3AC7}, {0, 0x6CF7, 0x4A1C, 0x3AC7}, {0, 0x6E3B, 0x356D, 0x3AC7}, {0, 0x406D, 0x6CD9, 0x3AC7},
    {0, 0x5481, 0x67B5, 0x3AC7}, {0, 0x1682, 0x43DE, 0x3AC7}, {0, 0x0C88, 0x567B, 0x3AC7}, {0, 0x2738, 0x5E22, 0x3AC7},
    {0, 0x121A, 0x5F39, 0x3AC7}, {0, 0x2B7B, 0x18BE, 0x3AC7}, {0, 0x16A8, 0x14F6, 0x3AC7}, {0, 0x17AF, 0x30B2, 0x3AC7},
    {0, 0x1010, 0x1CF1, 0x3AC7}, {0, 0x5B06, 0x1F72, 0x3AC7}, {0, 0x5824, 0x0A7B, 0x3AC7}, {0, 0x3E18, 0x13FB, 0x3AC7},
    {0, 0x4E7E, 0x06A9, 0x3AC7}, {0, 0x6372, 0x4EB2, 0x3AC7}, {0, 0x767A, 0x4582, 0x3AC7}, {0, 0x655B, 0x2FAC, 0x3AC7},
    {0, 0x771D, 0x3B2B, 0x3AC7}, {0, 0x47C1, 0x747B, 0x3AC7}, {0, 0x391B, 0x6537, 0x3AC7}, {0, 0x5737, 0x5D7F, 0x3AC7},
    {0, 0x51C9, 0x71E9, 0x3AC7}, {1, 0x5075, 0x3150, 0x3AC7}, {1, 0x4CF8, 0x1807, 0x3AC7}, {1, 0x392E, 0x2818, 0x3AC7},
    {1, 0x2012, 0x2387, 0x3AC7}, {1, 0x2945, 0x3B5A, 0x3AC7}, {1, 0x1D3B, 0x51CB, 0x3AC7}, {1, 0x36B5, 0x5077, 0x3AC7},
    {1, 0x485F, 0x62E2, 0x3AC7}, {1, 0x4EEC, 0x4A45, 0x3AC7}, {1, 0x65E2, 0x3F2F, 0x3AC7}, {1, 0x233F, 0x4691, 0x3AC7},
    {1, 0x29F8, 0x5123, 0x3AC7}, {1, 0x2CA0, 0x25D0, 0x3AC7}, {1, 0x24AB, 0x2F6F, 0x3AC7}, {1, 0x4EB8, 0x24AB, 0x3AC7},
    {1, 0x4315, 0x200F, 0x3AC7}, {1, 0x5A66, 0x44B9, 0x3AC7}, {1, 0x5B2A, 0x383E, 0x3AC7}, {1, 0x3F8A, 0x59AD, 0x3AC7},
    {1, 0x4BA7, 0x5694, 0x3AC7}, {1, 0x2642, 0x40F7, 0x3AC7}, {1, 0x203C, 0x4C2E, 0x3AC7}, {1, 0x3057, 0x50CD, 0x3AC7},
    {1, 0x239A, 0x5176, 0x3AC7}, {1, 0x32E9, 0x26F3, 0x3AC7}, {1, 0x2658, 0x24AB, 0x3AC7}, {1, 0x26F8, 0x3564, 0x3AC7},
    {1, 0x225F, 0x297C, 0x3AC7}, {1, 0x4F95, 0x2AFC, 0x3AC7}, {1, 0x4DD8, 0x1E58, 0x3AC7}, {1, 0x3E20, 0x2413, 0x3AC7},
    {1, 0x4806, 0x1C0B, 0x3AC7}, {1, 0x54AA, 0x477F, 0x3AC7}, {1, 0x6024, 0x41F5, 0x3AC7}, {1, 0x55CF, 0x34C7, 0x3AC7},
    {1, 0x6088, 0x3BB8, 0x3AC7}, {1, 0x43F4, 0x5E49, 0x3AC7}, {1, 0x3B20, 0x5513, 0x3AC7}, {1, 0x4D48, 0x506C, 0x3AC7},
    {1, 0x4A03, 0x5CBB, 0x3AC7},
};

static FireworkPoint gFireworkPoints4[67] = {
    {0x8042, 0x8000, 0x8000, 0x8000}, {0, 0x4154, 0x3EAB, 0x0104}, {0, 0x78D3, 0x5C74, 0x4000}, {0, 0x5F1D, 0x072C, 0x4000},
    {0, 0x09D5, 0x20E2, 0x4000}, {0, 0x238B, 0x762A, 0x4000}, {0, 0x4154, 0x3EAB, 0x7EFB}, {0, 0x5691, 0x4A11, 0x05CF},
    {0, 0x6892, 0x53BB, 0x1376}, {0, 0x7499, 0x5A30, 0x27E5}, {0, 0x4CBA, 0x296E, 0x05CF}, {0, 0x5664, 0x176D, 0x1376},
    {0, 0x5CD9, 0x0B66, 0x27E5}, {0, 0x2C17, 0x3345, 0x05CF}, {0, 0x1A16, 0x299B, 0x1376}, {0, 0x0E0E, 0x2326, 0x27E5},
    {0, 0x35EE, 0x53E8, 0x05CF}, {0, 0x2C44, 0x65E9, 0x1376}, {0, 0x25CF, 0x71F1, 0x27E5}, {0, 0x5691, 0x4A11, 0x7A30},
    {0, 0x6892, 0x53BB, 0x6C89}, {0, 0x7499, 0x5A30, 0x581A}, {0, 0x4CBA, 0x296E, 0x7A30}, {0, 0x5664, 0x176D, 0x6C89},
    {0, 0x5CD9, 0x0B66, 0x581A}, {0, 0x2C17, 0x3345, 0x7A30}, {0, 0x1A16, 0x299B, 0x6C89}, {0, 0x0E0E, 0x2326, 0x581A},
    {0, 0x35EE, 0x53E8, 0x7A30}, {0, 0x2C44, 0x65E9, 0x6C89}, {0, 0x25CF, 0x71F1, 0x581A}, {0, 0x8000, 0x44F3, 0x4000},
    {0, 0x7DA2, 0x2C7D, 0x4000}, {0, 0x7216, 0x16CC, 0x4000}, {0, 0x479C, 0x0000, 0x4000}, {0, 0x2F26, 0x025D, 0x4000},
    {0, 0x1974, 0x0DE9, 0x4000}, {0, 0x02A8, 0x3863, 0x4000}, {0, 0x0506, 0x50D9, 0x4000}, {0, 0x1092, 0x668B, 0x4000},
    {0, 0x3B0C, 0x7D57, 0x4000}, {0, 0x5382, 0x7AF9, 0x4000}, {0, 0x6933, 0x6F6D, 0x4000}, {0, 0x6425, 0x342C, 0x0C92},
    {0, 0x782D, 0x3D99, 0x210E}, {0, 0x6FA1, 0x213F, 0x210E}, {0, 0x36D5, 0x1BDA, 0x0C92}, {0, 0x4042, 0x07D2, 0x210E},
    {0, 0x23E8, 0x105E, 0x210E}, {0, 0x1E83, 0x492A, 0x0C92}, {0, 0x0A7B, 0x3FBD, 0x210E}, {0, 0x1307, 0x5C17, 0x210E},
    {0, 0x4BD3, 0x617C, 0x0C92}, {0, 0x4266, 0x7584, 0x210E}, {0, 0x5EC0, 0x6CF8, 0x210E}, {0, 0x6425, 0x342C, 0x736D},
    {0, 0x6FA1, 0x213F, 0x5EF1}, {0, 0x782D, 0x3D99, 0x5EF1}, {0, 0x36D5, 0x1BDA, 0x736D}, {0, 0x23E8, 0x105E, 0x5EF1},
    {0, 0x4042, 0x07D2, 0x5EF1}, {0, 0x1E83, 0x492A, 0x736D}, {0, 0x1307, 0x5C17, 0x5EF1}, {0, 0x0A7B, 0x3FBD, 0x5EF1},
    {0, 0x4BD3, 0x617C, 0x736D}, {0, 0x5EC0, 0x6CF8, 0x5EF1}, {0, 0x4266, 0x7584, 0x5EF1},
};

static FireworkPoint gFireworkPoints5[43] = {
    {0x802A, 0x8000, 0x8000, 0x8000}, {0, 0x4066, 0x3F99, 0x00B9}, {0, 0x6033, 0x0C25, 0x53F9}, {0, 0x0CF3, 0x2BF1, 0x2085},
    {0, 0x73DA, 0x2BF1, 0x2085}, {0, 0x209A, 0x0C25, 0x53F9}, {0, 0x209A, 0x730C, 0x53F9}, {0, 0x73DA, 0x5340, 0x2085},
    {0, 0x0CF3, 0x5340, 0x2085}, {0, 0x6033, 0x730C, 0x53F9}, {0, 0x2CBF, 0x5F65, 0x73C5}, {0, 0x8000, 0x3F99, 0x4052},
    {0, 0x2CBF, 0x1FCC, 0x73C5}, {0, 0x4066, 0x0000, 0x4052}, {0, 0x0CF3, 0x5340, 0x601E}, {0, 0x2CBF, 0x1FCC, 0x0CDE},
    {0, 0x2CBF, 0x5F65, 0x0CDE}, {0, 0x6033, 0x0C25, 0x2CAB}, {0, 0x6033, 0x730C, 0x2CAB}, {0, 0x73DA, 0x5340, 0x601E},
    {0, 0x209A, 0x730C, 0x2CAB}, {0, 0x4066, 0x3F99, 0x7FEB}, {0, 0x0CF3, 0x2BF1, 0x601E}, {0, 0x73DA, 0x2BF1, 0x601E},
    {0, 0x209A, 0x0C25, 0x2CAB}, {0, 0x540E, 0x1FCC, 0x0CDE}, {0, 0x00CD, 0x3F99, 0x4052}, {0, 0x540E, 0x5F65, 0x0CDE},
    {0, 0x4066, 0x7F32, 0x4052}, {0, 0x540E, 0x5F65, 0x73C5}, {0, 0x540E, 0x1FCC, 0x73C5}, {0, 0x4066, 0x2327, 0x2EBE},
    {0, 0x4066, 0x5C0A, 0x2EBE}, {0, 0x51FA, 0x3F99, 0x5CC3}, {0, 0x23F5, 0x2E05, 0x4052}, {0, 0x51FA, 0x3F99, 0x23E1},
    {0, 0x4066, 0x5C0A, 0x51E6}, {0, 0x4066, 0x2327, 0x51E6}, {0, 0x2ED2, 0x3F99, 0x23E1}, {0, 0x5CD8, 0x512D, 0x4052},
    {0, 0x2ED2, 0x3F99, 0x5CC3}, {0, 0x5CD8, 0x2E05, 0x4052}, {0, 0x23F5, 0x512D, 0x4052},
};

static FireworkPoint gFireworkPoints6[43] = {
    {0x802A, 0x8000, 0x8000, 0x8000}, {0, 0x4316, 0x3D0E, 0x0354}, {0, 0x5BC9, 0x6E74, 0x2576}, {0, 0x79B3, 0x34D5, 0x2576},
    {0, 0x4C24, 0x0693, 0x2576}, {0, 0x1212, 0x239C, 0x2576}, {0, 0x1BBD, 0x63D0, 0x2576}, {0, 0x741A, 0x5681, 0x5CB1},
    {0, 0x6A6F, 0x164D, 0x5CB1}, {0, 0x2A63, 0x0BA9, 0x5CB1}, {0, 0x0C79, 0x4548, 0x5CB1}, {0, 0x3A08, 0x738A, 0x5CB1},
    {0, 0x4316, 0x3D0E, 0x7ED3}, {0, 0x519B, 0x5A18, 0x0C8D}, {0, 0x6330, 0x3839, 0x0C8D}, {0, 0x4868, 0x1D09, 0x0C8D},
    {0, 0x2646, 0x2E1A, 0x0C8D}, {0, 0x2BF5, 0x53D6, 0x0C8D}, {0, 0x71B4, 0x5542, 0x209D}, {0, 0x6882, 0x1833, 0x209D},
    {0, 0x2B99, 0x0E14, 0x209D}, {0, 0x0F26, 0x44E1, 0x209D}, {0, 0x3A7A, 0x70DF, 0x209D}, {0, 0x6E6A, 0x690C, 0x4114},
    {0, 0x7A50, 0x2171, 0x4114}, {0, 0x39E4, 0x0000, 0x4114}, {0, 0x062D, 0x32EF, 0x4114}, {0, 0x26A3, 0x73DC, 0x4114},
    {0, 0x4C48, 0x7A1D, 0x4114}, {0, 0x8000, 0x472E, 0x4114}, {0, 0x5F89, 0x0641, 0x4114}, {0, 0x17C2, 0x1111, 0x4114},
    {0, 0x0BDC, 0x58AC, 0x4114}, {0, 0x7707, 0x353C, 0x618A}, {0, 0x4BB2, 0x093E, 0x618A}, {0, 0x1478, 0x24DB, 0x618A},
    {0, 0x1DAA, 0x61EA, 0x618A}, {0, 0x5A94, 0x6C09, 0x618A}, {0, 0x5FE6, 0x4C03, 0x759A}, {0, 0x5A37, 0x2647, 0x759A},
    {0, 0x3492, 0x2005, 0x759A}, {0, 0x22FC, 0x41E4, 0x759A}, {0, 0x3DC4, 0x5D14, 0x759A},
};

static FireworkPoint gFireworkPoints7[93] = {
    {0x805C, 0x8000, 0x8000, 0x8000}, {0, 0x4205, 0x3DD3, 0x0108}, {0, 0x7A46, 0x3DD3, 0x23CC}, {0, 0x5367, 0x0853, 0x23CC},
    {0, 0x1483, 0x1CC2, 0x23CC}, {0, 0x1483, 0x5EE3, 0x23CC}, {0, 0x5367, 0x7352, 0x23CC}, {0, 0x6F88, 0x1CC2, 0x5C0C},
    {0, 0x30A3, 0x0853, 0x5C0C}, {0, 0x09C5, 0x3DD3, 0x5C0C}, {0, 0x30A3, 0x7352, 0x5C0C}, {0, 0x6F88, 0x5EE3, 0x5C0C},
    {0, 0x4205, 0x3DD3, 0x7ED0}, {0, 0x58B5, 0x3DD3, 0x0544}, {0, 0x6C57, 0x3DD3, 0x1166}, {0, 0x4908, 0x283F, 0x0544},
    {0, 0x4F19, 0x1593, 0x1166}, {0, 0x2FAB, 0x307D, 0x0544}, {0, 0x1FC9, 0x24F3, 0x1166}, {0, 0x2FAB, 0x4B28, 0x0544},
    {0, 0x1FC9, 0x56B2, 0x1166}, {0, 0x4908, 0x5366, 0x0544}, {0, 0x4F19, 0x6612, 0x1166}, {0, 0x735A, 0x283F, 0x1F6B},
    {0, 0x65C9, 0x1593, 0x1F6B}, {0, 0x3CBE, 0x083D, 0x1F6B}, {0, 0x26CB, 0x0F5F, 0x1F6B}, {0, 0x0D6E, 0x3249, 0x1F6B},
    {0, 0x0D6E, 0x495D, 0x1F6B}, {0, 0x26CB, 0x6C46, 0x1F6B}, {0, 0x3CBE, 0x7368, 0x1F6B}, {0, 0x65C9, 0x6612, 0x1F6B},
    {0, 0x735A, 0x5366, 0x1F6B}, {0, 0x7EB2, 0x307D, 0x361B}, {0, 0x7AF2, 0x24F3, 0x49BD}, {0, 0x4816, 0x0000, 0x361B},
    {0, 0x3BF4, 0x0000, 0x49BD}, {0, 0x0919, 0x24F3, 0x361B}, {0, 0x0559, 0x307D, 0x49BD}, {0, 0x18C6, 0x6C46, 0x361B},
    {0, 0x2297, 0x7368, 0x49BD}, {0, 0x6174, 0x7368, 0x361B}, {0, 0x6B45, 0x6C46, 0x49BD}, {0, 0x7EB2, 0x4B28, 0x361B},
    {0, 0x7AF2, 0x56B2, 0x49BD}, {0, 0x6174, 0x083D, 0x361B}, {0, 0x6B45, 0x0F5F, 0x49BD}, {0, 0x18C6, 0x0F5F, 0x361B},
    {0, 0x2297, 0x083D, 0x49BD}, {0, 0x0919, 0x56B2, 0x361B}, {0, 0x0559, 0x4B28, 0x49BD}, {0, 0x4816, 0x7BA6, 0x361B},
    {0, 0x3BF4, 0x7BA6, 0x49BD}, {0, 0x5D3F, 0x0F5F, 0x606D}, {0, 0x474C, 0x083D, 0x606D}, {0, 0x1E42, 0x1593, 0x606D},
    {0, 0x10B1, 0x283F, 0x606D}, {0, 0x10B1, 0x5366, 0x606D}, {0, 0x1E42, 0x6612, 0x606D}, {0, 0x474C, 0x7368, 0x606D},
    {0, 0x5D3F, 0x6C46, 0x606D}, {0, 0x769D, 0x495D, 0x606D}, {0, 0x769D, 0x3248, 0x606D}, {0, 0x5460, 0x307D, 0x7A94},
    {0, 0x6442, 0x24F3, 0x6E72}, {0, 0x3B03, 0x283F, 0x7A94}, {0, 0x34F1, 0x1593, 0x6E72}, {0, 0x2B55, 0x3DD3, 0x7A94},
    {0, 0x17B4, 0x3DD3, 0x6E72}, {0, 0x3B03, 0x5366, 0x7A94}, {0, 0x34F1, 0x6612, 0x6E72}, {0, 0x5460, 0x4B28, 0x7A94},
    {0, 0x6442, 0x56B2, 0x6E72}, {0, 0x602D, 0x27E9, 0x0D44}, {0, 0x3680, 0x1A5F, 0x0D44}, {0, 0x1CBF, 0x3DD3, 0x0D44},
    {0, 0x3680, 0x6146, 0x0D44}, {0, 0x602D, 0x53BC, 0x0D44}, {0, 0x8000, 0x3DD3, 0x4A9C}, {0, 0x552C, 0x02E1, 0x4A9C},
    {0, 0x0FE1, 0x1965, 0x4A9C}, {0, 0x0FE1, 0x6240, 0x4A9C}, {0, 0x552C, 0x78C4, 0x4A9C}, {0, 0x7429, 0x1965, 0x353C},
    {0, 0x2EDE, 0x02E1, 0x353C}, {0, 0x040B, 0x3DD3, 0x353C}, {0, 0x2EDE, 0x78C4, 0x353C}, {0, 0x7429, 0x6240, 0x353C},
    {0, 0x4D8A, 0x1A5F, 0x7294}, {0, 0x23DD, 0x27E9, 0x7294}, {0, 0x23DD, 0x53BC, 0x7294}, {0, 0x4D8A, 0x6146, 0x7294},
    {0, 0x674C, 0x3DD3, 0x7294},
};

static FireworkPoint gFireworkPoints8[135] = {
    {0x8086, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x144B}, {0, 0x6717, 0x4000, 0x2C74}, {0, 0x4C14, 0x1AD2, 0x2C74},
    {0, 0x2060, 0x2906, 0x2C74}, {0, 0x2060, 0x56F9, 0x2C74}, {0, 0x4C14, 0x652D, 0x2C74}, {0, 0x5F9F, 0x2906, 0x538B},
    {0, 0x33EB, 0x1AD2, 0x538B}, {0, 0x18E8, 0x4000, 0x538B}, {0, 0x33EB, 0x652D, 0x538B}, {0, 0x5F9F, 0x56F9, 0x538B},
    {0, 0x4000, 0x4000, 0x6BB4}, {0, 0x56F9, 0x4000, 0x1AD2}, {0, 0x4719, 0x2A25, 0x1AD2}, {0, 0x2D69, 0x327E, 0x1AD2},
    {0, 0x2D69, 0x4D81, 0x1AD2}, {0, 0x4719, 0x55DA, 0x1AD2}, {0, 0x5E13, 0x2A25, 0x2906}, {0, 0x3483, 0x1CA4, 0x2906},
    {0, 0x1AD2, 0x4000, 0x2906}, {0, 0x3483, 0x635B, 0x2906}, {0, 0x5E13, 0x55DA, 0x2906}, {0, 0x6990, 0x327E, 0x4000},
    {0, 0x4000, 0x144B, 0x4000}, {0, 0x166F, 0x327E, 0x4000}, {0, 0x264F, 0x635B, 0x4000}, {0, 0x59B0, 0x635B, 0x4000},
    {0, 0x6990, 0x4D81, 0x4000}, {0, 0x59B0, 0x1CA4, 0x4000}, {0, 0x264F, 0x1CA4, 0x4000}, {0, 0x166F, 0x4D81, 0x4000},
    {0, 0x4000, 0x6BB4, 0x4000}, {0, 0x4B7C, 0x1CA4, 0x56F9}, {0, 0x21EC, 0x2A25, 0x56F9}, {0, 0x21EC, 0x55DA, 0x56F9},
    {0, 0x4B7C, 0x635B, 0x56F9}, {0, 0x652D, 0x4000, 0x56F9}, {0, 0x5296, 0x327E, 0x652D}, {0, 0x38E6, 0x2A25, 0x652D},
    {0, 0x2906, 0x4000, 0x652D}, {0, 0x38E6, 0x55DA, 0x652D}, {0, 0x5296, 0x4D81, 0x652D}, {1, 0x4000, 0x4000, 0x0000},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C},
};

static FireworkPoint gFireworkPoints9[135] = {
    {0x8086, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x144B}, {0, 0x6717, 0x4000, 0x2C74}, {0, 0x4C14, 0x1AD2, 0x2C74},
    {0, 0x2060, 0x2906, 0x2C74}, {0, 0x2060, 0x56F9, 0x2C74}, {0, 0x4C14, 0x652D, 0x2C74}, {0, 0x5F9F, 0x2906, 0x538B},
    {0, 0x33EB, 0x1AD2, 0x538B}, {0, 0x18E8, 0x4000, 0x538B}, {0, 0x33EB, 0x652D, 0x538B}, {0, 0x5F9F, 0x56F9, 0x538B},
    {0, 0x4000, 0x4000, 0x6BB4}, {0, 0x56F9, 0x4000, 0x1AD2}, {0, 0x4719, 0x2A25, 0x1AD2}, {0, 0x2D69, 0x327E, 0x1AD2},
    {0, 0x2D69, 0x4D81, 0x1AD2}, {0, 0x4719, 0x55DA, 0x1AD2}, {0, 0x5E13, 0x2A25, 0x2906}, {0, 0x3483, 0x1CA4, 0x2906},
    {0, 0x1AD2, 0x4000, 0x2906}, {0, 0x3483, 0x635B, 0x2906}, {0, 0x5E13, 0x55DA, 0x2906}, {0, 0x6990, 0x327E, 0x4000},
    {0, 0x4000, 0x144B, 0x4000}, {0, 0x166F, 0x327E, 0x4000}, {0, 0x264F, 0x635B, 0x4000}, {0, 0x59B0, 0x635B, 0x4000},
    {0, 0x6990, 0x4D81, 0x4000}, {0, 0x59B0, 0x1CA4, 0x4000}, {0, 0x264F, 0x1CA4, 0x4000}, {0, 0x166F, 0x4D81, 0x4000},
    {0, 0x4000, 0x6BB4, 0x4000}, {0, 0x4B7C, 0x1CA4, 0x56F9}, {0, 0x21EC, 0x2A25, 0x56F9}, {0, 0x21EC, 0x55DA, 0x56F9},
    {0, 0x4B7C, 0x635B, 0x56F9}, {0, 0x652D, 0x4000, 0x56F9}, {0, 0x5296, 0x327E, 0x652D}, {0, 0x38E6, 0x2A25, 0x652D},
    {0, 0x2906, 0x4000, 0x652D}, {0, 0x38E6, 0x55DA, 0x652D}, {0, 0x5296, 0x4D81, 0x652D}, {1, 0x4000, 0x4000, 0x0000},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C},
};

static FireworkPoint gFireworkPoints10[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0x0000},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint gFireworkPoints11[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0x0000},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint gFireworkPoints12[147] = {
    {0x8092, 0x8000, 0x8000, 0x8000}, {0, 0x4000, 0x4000, 0x0D62}, {0, 0x6D45, 0x4000, 0x295D}, {0, 0x4DFD, 0x14F1, 0x295D},
    {0, 0x1B60, 0x2564, 0x295D}, {0, 0x1B60, 0x5A9B, 0x295D}, {0, 0x4DFD, 0x6B0E, 0x295D}, {0, 0x649F, 0x2564, 0x56A2},
    {0, 0x3202, 0x14F1, 0x56A2}, {0, 0x12BA, 0x4000, 0x56A2}, {0, 0x3202, 0x6B0E, 0x56A2}, {0, 0x649F, 0x5A9B, 0x56A2},
    {0, 0x4000, 0x4000, 0x729D}, {0, 0x5A9B, 0x4000, 0x14F1}, {0, 0x4839, 0x26B1, 0x14F1}, {0, 0x2A78, 0x305C, 0x14F1},
    {0, 0x2A78, 0x4FA3, 0x14F1}, {0, 0x4839, 0x594E, 0x14F1}, {0, 0x62D5, 0x26B1, 0x2564}, {0, 0x32B2, 0x170D, 0x2564},
    {0, 0x14F1, 0x4000, 0x2564}, {0, 0x32B2, 0x68F2, 0x2564}, {0, 0x62D5, 0x594E, 0x2564}, {0, 0x7023, 0x305C, 0x4000},
    {0, 0x4000, 0x0D62, 0x4000}, {0, 0x0FDC, 0x305C, 0x4000}, {0, 0x223F, 0x68F2, 0x4000}, {0, 0x5DC0, 0x68F2, 0x4000},
    {0, 0x7023, 0x4FA3, 0x4000}, {0, 0x5DC0, 0x170D, 0x4000}, {0, 0x223F, 0x170D, 0x4000}, {0, 0x0FDC, 0x4FA3, 0x4000},
    {0, 0x4000, 0x729D, 0x4000}, {0, 0x4D4D, 0x170D, 0x5A9B}, {0, 0x1D2A, 0x26B1, 0x5A9B}, {0, 0x1D2A, 0x594E, 0x5A9B},
    {0, 0x4D4D, 0x68F2, 0x5A9B}, {0, 0x6B0E, 0x4000, 0x5A9B}, {0, 0x5587, 0x305C, 0x6B0E}, {0, 0x37C6, 0x26B1, 0x6B0E},
    {0, 0x2564, 0x4000, 0x6B0E}, {0, 0x37C6, 0x594E, 0x6B0E}, {0, 0x5587, 0x4FA3, 0x6B0E}, {1, 0x4000, 0x4000, 0x0000},
    {1, 0x793E, 0x4000, 0x2360}, {1, 0x51B0, 0x098E, 0x2360}, {1, 0x11B0, 0x1E5A, 0x2360}, {1, 0x11B0, 0x61A5, 0x2360},
    {1, 0x51B0, 0x7671, 0x2360}, {1, 0x6E4F, 0x1E5A, 0x5C9F}, {1, 0x2E4F, 0x098E, 0x5C9F}, {1, 0x06C1, 0x4000, 0x5C9F},
    {1, 0x2E4F, 0x7671, 0x5C9F}, {1, 0x6E4F, 0x61A5, 0x5C9F}, {1, 0x4000, 0x4000, 0x8000}, {1, 0x5716, 0x4000, 0x044F},
    {1, 0x6B10, 0x4000, 0x10A7}, {1, 0x4722, 0x2A0B, 0x044F}, {1, 0x4D4E, 0x170B, 0x10A7}, {1, 0x2D52, 0x326E, 0x044F},
    {1, 0x1D28, 0x26AF, 0x10A7}, {1, 0x2D52, 0x4D91, 0x044F}, {1, 0x1D28, 0x5950, 0x10A7}, {1, 0x4722, 0x55F4, 0x044F},
    {1, 0x4D4E, 0x68F4, 0x10A7}, {1, 0x7232, 0x2A0B, 0x1EEC}, {1, 0x6464, 0x170B, 0x1EEC}, {1, 0x3AA1, 0x0979, 0x1EEC},
    {1, 0x244B, 0x10BB, 0x1EEC}, {1, 0x0A7B, 0x3441, 0x1EEC}, {1, 0x0A7B, 0x4BBE, 0x1EEC}, {1, 0x244B, 0x6F44, 0x1EEC},
    {1, 0x3AA1, 0x7686, 0x1EEC}, {1, 0x6464, 0x68F4, 0x1EEC}, {1, 0x7232, 0x55F4, 0x1EEC}, {1, 0x7DBD, 0x326E, 0x3602},
    {1, 0x79ED, 0x26AF, 0x49FD}, {1, 0x462C, 0x0116, 0x3602}, {1, 0x39D3, 0x0116, 0x49FD}, {1, 0x0612, 0x26AF, 0x3602},
    {1, 0x0242, 0x326E, 0x49FD}, {1, 0x1606, 0x6F44, 0x3602}, {1, 0x2003, 0x7686, 0x49FD}, {1, 0x5FFC, 0x7686, 0x3602},
    {1, 0x69F9, 0x6F44, 0x49FD}, {1, 0x7DBD, 0x4D91, 0x3602}, {1, 0x79ED, 0x5950, 0x49FD}, {1, 0x5FFC, 0x0979, 0x3602},
    {1, 0x69F9, 0x10BB, 0x49FD}, {1, 0x1606, 0x10BB, 0x3602}, {1, 0x2003, 0x0979, 0x49FD}, {1, 0x0612, 0x5950, 0x3602},
    {1, 0x0242, 0x4D91, 0x49FD}, {1, 0x462C, 0x7EE9, 0x3602}, {1, 0x39D3, 0x7EE9, 0x49FD}, {1, 0x5BB4, 0x10BB, 0x6113},
    {1, 0x455E, 0x0979, 0x6113}, {1, 0x1B9B, 0x170B, 0x6113}, {1, 0x0DCD, 0x2A0B, 0x6113}, {1, 0x0DCD, 0x55F4, 0x6113},
    {1, 0x1B9B, 0x68F4, 0x6113}, {1, 0x455E, 0x7686, 0x6113}, {1, 0x5BB4, 0x6F44, 0x6113}, {1, 0x7584, 0x4BBE, 0x6113},
    {1, 0x7584, 0x3441, 0x6113}, {1, 0x52AD, 0x326E, 0x7BB0}, {1, 0x62D7, 0x26AF, 0x6F58}, {1, 0x38DD, 0x2A0B, 0x7BB0},
    {1, 0x32B1, 0x170B, 0x6F58}, {1, 0x28E9, 0x4000, 0x7BB0}, {1, 0x14EF, 0x4000, 0x6F58}, {1, 0x38DD, 0x55F4, 0x7BB0},
    {1, 0x32B1, 0x68F4, 0x6F58}, {1, 0x52AD, 0x4D91, 0x7BB0}, {1, 0x62D7, 0x5950, 0x6F58}, {1, 0x5EB0, 0x29B4, 0x0C73},
    {1, 0x3447, 0x1BEC, 0x0C73}, {1, 0x1A11, 0x4000, 0x0C73}, {1, 0x3447, 0x6413, 0x0C73}, {1, 0x5EB0, 0x564B, 0x0C73},
    {1, 0x7F11, 0x4000, 0x4AE0}, {1, 0x537D, 0x0404, 0x4AE0}, {1, 0x0CF9, 0x1AED, 0x4AE0}, {1, 0x0CF9, 0x6512, 0x4AE0},
    {1, 0x537D, 0x7BFB, 0x4AE0}, {1, 0x7306, 0x1AED, 0x351F}, {1, 0x2C82, 0x0404, 0x351F}, {1, 0x00EE, 0x4000, 0x351F},
    {1, 0x2C82, 0x7BFB, 0x351F}, {1, 0x7306, 0x6512, 0x351F}, {1, 0x4BB8, 0x1BEC, 0x738C}, {1, 0x214F, 0x29B4, 0x738C},
    {1, 0x214F, 0x564B, 0x738C}, {1, 0x4BB8, 0x6413, 0x738C}, {1, 0x65EE, 0x4000, 0x738C}, {2, 0x4000, 0x4000, 0x186A},
    {2, 0x6367, 0x4000, 0x2E4C}, {2, 0x4AF0, 0x1E53, 0x2E4C}, {2, 0x235B, 0x2B30, 0x2E4C}, {2, 0x235B, 0x54CF, 0x2E4C},
    {2, 0x4AF0, 0x61AC, 0x2E4C}, {2, 0x5CA4, 0x2B30, 0x51B3}, {2, 0x350F, 0x1E53, 0x51B3}, {2, 0x1C98, 0x4000, 0x51B3},
    {2, 0x350F, 0x61AC, 0x51B3}, {2, 0x5CA4, 0x54CF, 0x51B3}, {2, 0x4000, 0x4000, 0x6795},
};

static FireworkPoint gFireworkPoints13[743] = {
    {0x82E6, 0x8000, 0x8000, 0x8000}, {0, 0x3FB7, 0x3F6D, 0x26E7}, {0, 0x563B, 0x3F6D, 0x34D2}, {0, 0x46AC, 0x2A04, 0x34D2},
    {0, 0x2D80, 0x3231, 0x34D2}, {0, 0x2D80, 0x4CA9, 0x34D2}, {0, 0x46AC, 0x54D7, 0x34D2}, {0, 0x51EE, 0x3231, 0x4B55},
    {0, 0x38C2, 0x2A04, 0x4B55}, {0, 0x2933, 0x3F6D, 0x4B55}, {0, 0x38C2, 0x54D7, 0x4B55}, {0, 0x51EE, 0x4CA9, 0x4B55},
    {0, 0x3FB7, 0x3F6D, 0x5940}, {1, 0x3FB7, 0x3F6D, 0x26E7}, {1, 0x563B, 0x3F6D, 0x34D2}, {1, 0x46AC, 0x2A04, 0x34D2},
    {1, 0x2D80, 0x3231, 0x34D2}, {1, 0x2D80, 0x4CA9, 0x34D2}, {1, 0x46AC, 0x54D7, 0x34D2}, {1, 0x51EE, 0x3231, 0x4B55},
    {1, 0x38C2, 0x2A04, 0x4B55}, {1, 0x2933, 0x3F6D, 0x4B55}, {1, 0x38C2, 0x54D7, 0x4B55}, {1, 0x51EE, 0x4CA9, 0x4B55},
    {1, 0x3FB7, 0x3F6D, 0x5940}, {1, 0x48CC, 0x3F6D, 0x2899}, {1, 0x50A7, 0x3F6D, 0x2D74}, {1, 0x4285, 0x36CA, 0x2899},
    {1, 0x44F3, 0x2F51, 0x2D74}, {1, 0x385E, 0x3A17, 0x2899}, {1, 0x3203, 0x3579, 0x2D74}, {1, 0x385E, 0x44C4, 0x2899},
    {1, 0x3203, 0x4962, 0x2D74}, {1, 0x4285, 0x4810, 0x2899}, {1, 0x44F3, 0x4F89, 0x2D74}, {1, 0x5376, 0x36CA, 0x3311},
    {1, 0x4E08, 0x2F51, 0x3311}, {1, 0x3D9A, 0x29FB, 0x3311}, {1, 0x34D1, 0x2CD6, 0x3311}, {1, 0x2AAA, 0x3ACF, 0x3311},
    {1, 0x2AAA, 0x440C, 0x3311}, {1, 0x34D1, 0x5205, 0x3311}, {1, 0x3D9A, 0x54E0, 0x3311}, {1, 0x4E08, 0x4F89, 0x3311},
    {1, 0x5376, 0x4810, 0x3311}, {1, 0x5800, 0x3A17, 0x3C26}, {1, 0x5680, 0x3579, 0x4401}, {1, 0x4225, 0x26AE, 0x3C26},
    {1, 0x3D49, 0x26AE, 0x4401}, {1, 0x28EE, 0x3579, 0x3C26}, {1, 0x276E, 0x3A17, 0x4401}, {1, 0x2F35, 0x5205, 0x3C26},
    {1, 0x3322, 0x54E0, 0x4401}, {1, 0x4C4C, 0x54E0, 0x3C26}, {1, 0x5039, 0x5205, 0x4401}, {1, 0x5800, 0x44C4, 0x3C26},
    {1, 0x5680, 0x4962, 0x4401}, {1, 0x4C4C, 0x29FB, 0x3C26}, {1, 0x5039, 0x2CD6, 0x4401}, {1, 0x2F35, 0x2CD6, 0x3C26},
    {1, 0x3322, 0x29FB, 0x4401}, {1, 0x28EE, 0x4962, 0x3C26}, {1, 0x276E, 0x44C4, 0x4401}, {1, 0x4225, 0x582C, 0x3C26},
    {1, 0x3D49, 0x582C, 0x4401}, {1, 0x4A9D, 0x2CD6, 0x4D16}, {1, 0x41D4, 0x29FB, 0x4D16}, {1, 0x3166, 0x2F51, 0x4D16},
    {1, 0x2BF8, 0x36CA, 0x4D16}, {1, 0x2BF8, 0x4810, 0x4D16}, {1, 0x3166, 0x4F89, 0x4D16}, {1, 0x41D4, 0x54E0, 0x4D16},
    {1, 0x4A9D, 0x5205, 0x4D16}, {1, 0x54C4, 0x440C, 0x4D16}, {1, 0x54C4, 0x3ACF, 0x4D16}, {1, 0x4710, 0x3A17, 0x578E},
    {1, 0x4D6B, 0x3579, 0x52B3}, {1, 0x3CE9, 0x36CA, 0x578E}, {1, 0x3A7B, 0x2F51, 0x52B3}, {1, 0x36A2, 0x3F6D, 0x578E},
    {1, 0x2EC7, 0x3F6D, 0x52B3}, {1, 0x3CE9, 0x4810, 0x578E}, {1, 0x3A7B, 0x4F89, 0x52B3}, {1, 0x4710, 0x44C4, 0x578E},
    {1, 0x4D6B, 0x4962, 0x52B3}, {1, 0x4BC9, 0x36A8, 0x2BCD}, {1, 0x3B1B, 0x313D, 0x2BCD}, {1, 0x30CB, 0x3F6D, 0x2BCD},
    {1, 0x3B1B, 0x4D9E, 0x2BCD}, {1, 0x4BC9, 0x4832, 0x2BCD}, {1, 0x5885, 0x3F6D, 0x445B}, {1, 0x4761, 0x27D6, 0x445B},
    {1, 0x2BA5, 0x30D9, 0x445B}, {1, 0x2BA5, 0x4E02, 0x445B}, {1, 0x4761, 0x5705, 0x445B}, {1, 0x53C9, 0x30D9, 0x3BCC},
    {1, 0x380D, 0x27D6, 0x3BCC}, {1, 0x26E9, 0x3F6D, 0x3BCC}, {1, 0x380D, 0x5705, 0x3BCC}, {1, 0x53C9, 0x4E02, 0x3BCC},
    {1, 0x4453, 0x313D, 0x545A}, {1, 0x33A5, 0x36A8, 0x545A}, {1, 0x33A5, 0x4832, 0x545A}, {1, 0x4453, 0x4D9E, 0x545A},
    {1, 0x4EA2, 0x3F6D, 0x545A}, {2, 0x4011, 0x3F26, 0x1D8A}, {2, 0x5EF5, 0x3F26, 0x30A1}, {2, 0x499D, 0x21C5, 0x30A1},
    {2, 0x2713, 0x2CFE, 0x30A1}, {2, 0x2713, 0x514E, 0x30A1}, {2, 0x499D, 0x5C87, 0x30A1}, {2, 0x590F, 0x2CFE, 0x4F86},
    {2, 0x3685, 0x21C5, 0x4F86}, {2, 0x212D, 0x3F26, 0x4F86}, {2, 0x3685, 0x5C87, 0x4F86}, {2, 0x590F, 0x514E, 0x4F86},
    {2, 0x4011, 0x3F26, 0x629D}, {2, 0x5239, 0x3F26, 0x22B2}, {2, 0x45AD, 0x2DE1, 0x22B2}, {2, 0x3160, 0x347A, 0x22B2},
    {2, 0x3160, 0x49D2, 0x22B2}, {2, 0x45AD, 0x506B, 0x22B2}, {2, 0x57D6, 0x2DE1, 0x2DEB}, {2, 0x36FD, 0x2335, 0x2DEB},
    {2, 0x22B0, 0x3F26, 0x2DEB}, {2, 0x36FD, 0x5B17, 0x2DEB}, {2, 0x57D6, 0x506B, 0x2DEB}, {2, 0x60EA, 0x347A, 0x4013},
    {2, 0x4011, 0x1C9C, 0x4013}, {2, 0x1F38, 0x347A, 0x4013}, {2, 0x2BC4, 0x5B17, 0x4013}, {2, 0x545E, 0x5B17, 0x4013},
    {2, 0x60EA, 0x49D2, 0x4013}, {2, 0x545E, 0x2335, 0x4013}, {2, 0x2BC4, 0x2335, 0x4013}, {2, 0x1F38, 0x49D2, 0x4013},
    {2, 0x4011, 0x61B0, 0x4013}, {2, 0x4925, 0x2335, 0x523C}, {2, 0x284C, 0x2DE1, 0x523C}, {2, 0x284C, 0x506B, 0x523C},
    {2, 0x4925, 0x5B17, 0x523C}, {2, 0x5D72, 0x3F26, 0x523C}, {2, 0x4EC2, 0x347A, 0x5D75}, {2, 0x3A75, 0x2DE1, 0x5D75},
    {2, 0x2DE9, 0x3F26, 0x5D75}, {2, 0x3A75, 0x506B, 0x5D75}, {2, 0x4EC2, 0x49D2, 0x5D75}, {3, 0x4585, 0x4E5B, 0x1483},
    {3, 0x6B7E, 0x453E, 0x31C9}, {3, 0x4FDB, 0x2075, 0x2180}, {3, 0x2180, 0x2FB3, 0x208B}, {3, 0x207D, 0x5DE6, 0x303D},
    {3, 0x4E38, 0x6B37, 0x3AE5}, {3, 0x5EF1, 0x20F4, 0x4FE9}, {3, 0x3136, 0x13A4, 0x4542}, {3, 0x13F0, 0x399D, 0x4E5E},
    {3, 0x2F93, 0x5E65, 0x5EA7}, {3, 0x5DEE, 0x4F28, 0x5F9B}, {3, 0x39E9, 0x3080, 0x6BA4}, {3, 0x55BD, 0x4D00, 0x198A},
    {3, 0x62FD, 0x49D2, 0x23C1}, {3, 0x4A97, 0x3E2B, 0x12F8}, {3, 0x4E33, 0x2E26, 0x1781}, {3, 0x37E6, 0x4450, 0x1296},
    {3, 0x2B53, 0x399D, 0x16C9}, {3, 0x377D, 0x56F2, 0x18EA}, {3, 0x2A90, 0x5C5F, 0x2298}, {3, 0x49EE, 0x5C51, 0x1D36},
    {3, 0x4CF7, 0x6663, 0x2A9C}, {3, 0x6729, 0x3750, 0x28FE}, {3, 0x5D83, 0x2A79, 0x234F}, {3, 0x3FAC, 0x21C9, 0x1C5B},
    {3, 0x2F7F, 0x271B, 0x1C06}, {3, 0x1C64, 0x3FE2, 0x21F8}, {3, 0x1C0A, 0x5002, 0x2772}, {3, 0x2E12, 0x6803, 0x3213},
    {3, 0x3E08, 0x6CA8, 0x35CB}, {3, 0x5C48, 0x62B7, 0x366A}, {3, 0x667F, 0x5576, 0x333C}, {3, 0x6D3E, 0x3783, 0x3BB6},
    {3, 0x68DD, 0x2AD9, 0x463A}, {3, 0x4602, 0x1678, 0x2B2A}, {3, 0x3B50, 0x11FF, 0x37A4}, {3, 0x1754, 0x3140, 0x2E1E},
    {3, 0x1299, 0x34B6, 0x3E1C}, {3, 0x21B7, 0x62D7, 0x407F}, {3, 0x26FA, 0x6304, 0x50B1}, {3, 0x56D0, 0x66B6, 0x48E5},
    {3, 0x5C4B, 0x5CEB, 0x55B5}, {3, 0x6CD5, 0x4A25, 0x420B}, {3, 0x681A, 0x4D9B, 0x5209}, {3, 0x5874, 0x1BD7, 0x2F76},
    {3, 0x5DB7, 0x1C03, 0x3FA8}, {3, 0x2323, 0x21EF, 0x2A72}, {3, 0x289E, 0x1824, 0x3742}, {3, 0x1691, 0x5402, 0x39ED},
    {3, 0x1230, 0x4758, 0x4471}, {3, 0x441E, 0x6CDC, 0x4883}, {3, 0x396C, 0x6862, 0x54FD}, {3, 0x515C, 0x16D8, 0x4E14},
    {3, 0x4166, 0x1232, 0x4A5C}, {3, 0x2326, 0x1C24, 0x49BD}, {3, 0x18EF, 0x2965, 0x4CEB}, {3, 0x1845, 0x478B, 0x5729},
    {3, 0x21EB, 0x5461, 0x5CD8}, {3, 0x3FC2, 0x5D11, 0x63CC}, {3, 0x4FEF, 0x57C0, 0x6421}, {3, 0x630A, 0x3EF8, 0x5E2F},
    {3, 0x6364, 0x2ED8, 0x58B5}, {3, 0x47F1, 0x27E8, 0x673D}, {3, 0x54DE, 0x227B, 0x5D8F}, {3, 0x3580, 0x228A, 0x62F1},
    {3, 0x3277, 0x1877, 0x558B}, {3, 0x29B1, 0x31DA, 0x669D}, {3, 0x1C71, 0x3508, 0x5C66}, {3, 0x34D7, 0x40B0, 0x6D2F},
    {3, 0x313B, 0x50B4, 0x68A6}, {3, 0x4788, 0x3A8A, 0x6D91}, {3, 0x541B, 0x453D, 0x695E}, {3, 0x5ACE, 0x3BAE, 0x1A92},
    {3, 0x3C80, 0x32DB, 0x1383}, {3, 0x291A, 0x4C05, 0x198C}, {3, 0x3B6A, 0x6465, 0x2457}, {3, 0x5A22, 0x5A4C, 0x24F9},
    {3, 0x6C1A, 0x3BF1, 0x4D33}, {3, 0x4DA7, 0x136A, 0x3B42}, {3, 0x1A94, 0x2435, 0x3A34}, {3, 0x1977, 0x571C, 0x4B7F},
    {3, 0x4BD9, 0x65C7, 0x573D}, {3, 0x65F7, 0x27BF, 0x34A8}, {3, 0x3395, 0x1913, 0x28EA}, {3, 0x1354, 0x42EA, 0x32F4},
    {3, 0x31C7, 0x6B70, 0x44E5}, {3, 0x64DA, 0x5AA6, 0x45F2}, {3, 0x4404, 0x1A76, 0x5BD0}, {3, 0x254C, 0x248F, 0x5B2E},
    {3, 0x24A0, 0x432C, 0x6595}, {3, 0x42EE, 0x4BFF, 0x6CA4}, {3, 0x5654, 0x32D5, 0x669B}, {4, 0x4962, 0x52A9, 0x0C16},
    {4, 0x7557, 0x46A3, 0x31BD}, {4, 0x54A5, 0x1AB5, 0x1B7A}, {4, 0x1CC6, 0x2DA4, 0x17AA}, {4, 0x1AF1, 0x6545, 0x2B92},
    {4, 0x51AD, 0x74B8, 0x3BAF}, {4, 0x63E5, 0x1A2F, 0x5495}, {4, 0x2D29, 0x0ABD, 0x4478}, {4, 0x0980, 0x38D2, 0x4E6A},
    {4, 0x2A32, 0x64C0, 0x64AD}, {4, 0x6210, 0x51D1, 0x687D}, {4, 0x3574, 0x2CCC, 0x7411}, {4, 0x5549, 0x51D1, 0x0F8B},
    {4, 0x601F, 0x5016, 0x155F}, {4, 0x695B, 0x4D8F, 0x1D49}, {4, 0x708C, 0x4A5B, 0x26E6}, {4, 0x4D42, 0x4707, 0x0A14},
    {4, 0x5075, 0x3B0A, 0x0AB5}, {4, 0x52D2, 0x2F48, 0x0DF1}, {4, 0x543E, 0x2453, 0x139F}, {4, 0x3F8A, 0x4BAE, 0x0924},
    {4, 0x35B0, 0x441D, 0x08E1}, {4, 0x2C50, 0x3C55, 0x0B50}, {4, 0x23DF, 0x34B8, 0x1052}, {4, 0x3F17, 0x5956, 0x0E08},
    {4, 0x34CF, 0x5EC4, 0x126B}, {4, 0x2B0D, 0x62AD, 0x1908}, {4, 0x2249, 0x64E1, 0x218E}, {4, 0x4C87, 0x5D21, 0x11FD},
    {4, 0x4F09, 0x662A, 0x1A23}, {4, 0x50C7, 0x6D53, 0x2424}, {4, 0x51AC, 0x7241, 0x2F82}, {4, 0x7350, 0x3C9E, 0x2AAD},
    {4, 0x6EC1, 0x32C1, 0x24A8}, {4, 0x67E1, 0x2985, 0x1FFB}, {4, 0x5F09, 0x215F, 0x1CDE}, {4, 0x4949, 0x1B3C, 0x1677},
    {4, 0x3D73, 0x1D8C, 0x137C}, {4, 0x31B5, 0x2186, 0x12AF}, {4, 0x26A3, 0x26FB, 0x141A}, {4, 0x1878, 0x394A, 0x180D},
    {4, 0x1610, 0x4540, 0x1A65}, {4, 0x15AE, 0x50F1, 0x1E94}, {4, 0x1755, 0x5BCA, 0x2466}, {4, 0x2452, 0x6D3E, 0x2D3E},
    {4, 0x2F06, 0x72FE, 0x2FD6}, {4, 0x3A87, 0x763D, 0x3339}, {4, 0x4645, 0x76D3, 0x373D}, {4, 0x5C77, 0x6F4D, 0x38C1},
    {4, 0x65D6, 0x6790, 0x362E}, {4, 0x6D55, 0x5DE1, 0x3417}, {4, 0x7295, 0x52B8, 0x3296}, {4, 0x770F, 0x3C7D, 0x38B3},
    {4, 0x760F, 0x3281, 0x4005}, {4, 0x7265, 0x2929, 0x4757}, {4, 0x6C3D, 0x20EC, 0x4E4F}, {4, 0x4D4F, 0x12AA, 0x2177},
    {4, 0x454D, 0x0CD3, 0x28F4}, {4, 0x3D01, 0x0978, 0x3191}, {4, 0x34D3, 0x08C3, 0x3AE4}, {4, 0x142F, 0x2E60, 0x209C},
    {4, 0x0DB5, 0x2FF4, 0x2B17}, {4, 0x09A8, 0x324D, 0x3699}, {4, 0x083B, 0x354F, 0x4291}, {4, 0x1AA0, 0x6953, 0x374F},
    {4, 0x1C1B, 0x6B58, 0x437A}, {4, 0x1F50, 0x6B3B, 0x4F7B}, {4, 0x2416, 0x6900, 0x5ABB}, {4, 0x57BC, 0x720C, 0x4633},
    {4, 0x5C9A, 0x6CEB, 0x5069}, {4, 0x600C, 0x6595, 0x59D4}, {4, 0x61E5, 0x5C66, 0x61FD}, {4, 0x769B, 0x4A26, 0x3D96},
    {4, 0x752E, 0x4D28, 0x498E}, {4, 0x7121, 0x4F81, 0x5510}, {4, 0x6AA7, 0x5115, 0x5F8B}, {4, 0x5AC0, 0x1675, 0x256C},
    {4, 0x5F86, 0x1439, 0x30AC}, {4, 0x62BB, 0x141D, 0x3CAD}, {4, 0x6436, 0x1622, 0x48D8}, {4, 0x1CF1, 0x230F, 0x1E2A},
    {4, 0x1ECB, 0x19E0, 0x2653}, {4, 0x223C, 0x128A, 0x2FBE}, {4, 0x271B, 0x0D69, 0x39F4}, {4, 0x1299, 0x5E89, 0x31D8},
    {4, 0x0C71, 0x564C, 0x38CF}, {4, 0x08C7, 0x4CF4, 0x4022}, {4, 0x07C8, 0x42F7, 0x4774}, {4, 0x4A04, 0x76B2, 0x4543},
    {4, 0x41D6, 0x75FD, 0x4E96}, {4, 0x3989, 0x72A2, 0x5733}, {4, 0x3187, 0x6CCB, 0x5EB0}, {4, 0x5A84, 0x1237, 0x52E9},
    {4, 0x4FD0, 0x0C77, 0x5051}, {4, 0x444F, 0x0937, 0x4CEE}, {4, 0x3891, 0x08A2, 0x48EA}, {4, 0x225F, 0x1028, 0x4766},
    {4, 0x1900, 0x17E5, 0x49F9}, {4, 0x1181, 0x2194, 0x4C10}, {4, 0x0C41, 0x2CBD, 0x4D91}, {4, 0x0B86, 0x42D7, 0x557A},
    {4, 0x1016, 0x4CB4, 0x5B7F}, {4, 0x16F5, 0x55F0, 0x602C}, {4, 0x1FCE, 0x5E15, 0x6349}, {4, 0x358D, 0x6439, 0x69B0},
    {4, 0x4163, 0x61E9, 0x6CAB}, {4, 0x4D21, 0x5DEE, 0x6D78}, {4, 0x5833, 0x587A, 0x6C0D}, {4, 0x665F, 0x462B, 0x681A},
    {4, 0x68C6, 0x3A35, 0x65C2}, {4, 0x6929, 0x2E84, 0x6193}, {4, 0x6782, 0x23AA, 0x5BC1}, {4, 0x3FC0, 0x261E, 0x721F},
    {4, 0x4A07, 0x20B1, 0x6DBC}, {4, 0x53C9, 0x1CC8, 0x671F}, {4, 0x5C8D, 0x1A93, 0x5E99}, {4, 0x324F, 0x2253, 0x6E2A},
    {4, 0x2FCE, 0x194B, 0x6604}, {4, 0x2E0F, 0x1222, 0x5C03}, {4, 0x2D2A, 0x0D34, 0x50A5}, {4, 0x298D, 0x2DA4, 0x709C},
    {4, 0x1EB8, 0x2F5F, 0x6AC8}, {4, 0x157B, 0x31E6, 0x62DE}, {4, 0x0E4A, 0x3519, 0x5941}, {4, 0x3195, 0x386D, 0x7613},
    {4, 0x2E62, 0x446A, 0x7572}, {4, 0x2C04, 0x502D, 0x7236}, {4, 0x2A99, 0x5B21, 0x6C88}, {4, 0x3F4C, 0x33C7, 0x7703},
    {4, 0x4926, 0x3B58, 0x7746}, {4, 0x5286, 0x4320, 0x74D7}, {4, 0x5AF7, 0x4ABD, 0x6FD5}, {4, 0x591E, 0x45C2, 0x0E70},
    {4, 0x63E9, 0x437D, 0x1579}, {4, 0x5C3E, 0x392F, 0x1041}, {4, 0x6CE3, 0x405A, 0x1F04}, {4, 0x66B3, 0x364F, 0x18F9},
    {4, 0x5E54, 0x2CCB, 0x151B}, {4, 0x4332, 0x3F92, 0x07FC}, {4, 0x4621, 0x32F2, 0x09BE}, {4, 0x3907, 0x3762, 0x08D9},
    {4, 0x482F, 0x268B, 0x0E96}, {4, 0x3BA4, 0x2A28, 0x0C4C}, {4, 0x2F4F, 0x2EF9, 0x0CE3}, {4, 0x34E9, 0x5207, 0x0BF8},
    {4, 0x2A9E, 0x4A01, 0x0CDE}, {4, 0x2A30, 0x570C, 0x1189}, {4, 0x20E2, 0x419E, 0x10E9}, {4, 0x1F97, 0x4E68, 0x141F},
    {4, 0x2011, 0x5A63, 0x19C6}, {4, 0x4201, 0x639F, 0x14E2}, {4, 0x3766, 0x68CC, 0x1A87}, {4, 0x443C, 0x6C6B, 0x1E4F},
    {4, 0x2D4B, 0x6C28, 0x22C8}, {4, 0x394F, 0x70F7, 0x25A2}, {4, 0x45AA, 0x7309, 0x29F5}, {4, 0x5862, 0x5C0A, 0x1669},
    {4, 0x5ACE, 0x64C5, 0x1FD9}, {4, 0x632B, 0x59F6, 0x1D84}, {4, 0x5C44, 0x6B60, 0x2B80}, {4, 0x6542, 0x6212, 0x28A2},
    {4, 0x6C25, 0x56DB, 0x2712}, {4, 0x776D, 0x3FD5, 0x44F2}, {4, 0x74CE, 0x42A3, 0x5173}, {4, 0x753C, 0x3597, 0x4CC8},
    {4, 0x6F15, 0x44C5, 0x5D75}, {4, 0x70DD, 0x382D, 0x59BD}, {4, 0x6FE6, 0x2C00, 0x5498}, {4, 0x530B, 0x0EF3, 0x2C2C},
    {4, 0x5759, 0x0D6F, 0x386E}, {4, 0x4A83, 0x09D0, 0x34A7}, {4, 0x59E8, 0x0E73, 0x459F}, {4, 0x4E21, 0x0981, 0x4216},
    {4, 0x4189, 0x0793, 0x3E72}, {4, 0x14E1, 0x2405, 0x27EE}, {4, 0x1771, 0x1B1F, 0x312B}, {4, 0x0F14, 0x25ED, 0x3380},
    {4, 0x1BF4, 0x144F, 0x3BE1}, {4, 0x12C6, 0x1D9F, 0x3E09}, {4, 0x0C13, 0x28D4, 0x404F}, {4, 0x12D6, 0x61EC, 0x3E14},
    {4, 0x0D67, 0x58C7, 0x45B2}, {4, 0x1512, 0x6315, 0x4AEB}, {4, 0x0AD8, 0x4E3F, 0x4DB3}, {4, 0x10D4, 0x58B9, 0x532F},
    {4, 0x1966, 0x61CF, 0x579C}, {4, 0x4FBF, 0x731C, 0x5003}, {4, 0x471B, 0x7133, 0x59A6}, {4, 0x5435, 0x6CC3, 0x5A8B},
    {4, 0x3E38, 0x6C33, 0x6274}, {4, 0x4AFA, 0x6922, 0x644F}, {4, 0x5718, 0x63C4, 0x6426}, {4, 0x6C00, 0x1D89, 0x4213},
    {4, 0x69C4, 0x1C60, 0x353C}, {4, 0x716F, 0x26AD, 0x3A75}, {4, 0x6570, 0x1DA6, 0x288B}, {4, 0x6E03, 0x26BC, 0x2CF7},
    {4, 0x73FF, 0x3136, 0x3274}, {4, 0x2F18, 0x0C59, 0x3024}, {4, 0x2AA1, 0x12B2, 0x259C}, {4, 0x37BB, 0x0E41, 0x2681},
    {4, 0x27BE, 0x1BB1, 0x1C01}, {4, 0x33DC, 0x1653, 0x1BD8}, {4, 0x409E, 0x1342, 0x1DB3}, {4, 0x0769, 0x3FA0, 0x3B35},
    {4, 0x099A, 0x49DE, 0x335F}, {4, 0x0A08, 0x3CD2, 0x2EB4}, {4, 0x0EF0, 0x5375, 0x2B8F}, {4, 0x0DF9, 0x4748, 0x266A},
    {4, 0x0FC1, 0x3AB0, 0x22B2}, {4, 0x2BCB, 0x7081, 0x53FB}, {4, 0x3453, 0x75A5, 0x4B80}, {4, 0x277D, 0x7206, 0x47B8},
    {4, 0x3D4D, 0x77E2, 0x41B5}, {4, 0x30B5, 0x75F4, 0x3E10}, {4, 0x24EE, 0x7102, 0x3A88}, {4, 0x69F6, 0x5B70, 0x5839},
    {4, 0x6FC2, 0x5988, 0x4CA7}, {4, 0x6765, 0x6456, 0x4EFC}, {4, 0x72C3, 0x56A1, 0x3FD8}, {4, 0x6C10, 0x61D6, 0x421D},
    {4, 0x62E2, 0x6B26, 0x4446}, {4, 0x3CD5, 0x1BD6, 0x6B45}, {4, 0x3A9A, 0x130A, 0x61D8}, {4, 0x4770, 0x16A9, 0x65A0},
    {4, 0x392C, 0x0C6C, 0x5632}, {4, 0x4587, 0x0E7E, 0x5A85}, {4, 0x518B, 0x134D, 0x5D5F}, {4, 0x2675, 0x236B, 0x69BE},
    {4, 0x1BAB, 0x257F, 0x62A3}, {4, 0x2408, 0x1AB0, 0x604E}, {4, 0x12B1, 0x289A, 0x5915}, {4, 0x1995, 0x1D63, 0x5785},
    {4, 0x2292, 0x1415, 0x54A7}, {4, 0x25B9, 0x39B3, 0x71B7}, {4, 0x2298, 0x4645, 0x6FE6}, {4, 0x1AEE, 0x3BF8, 0x6AAE},
    {4, 0x2082, 0x52AA, 0x6B0C}, {4, 0x1823, 0x4926, 0x672E}, {4, 0x11F3, 0x3F1B, 0x6123}, {4, 0x3BA5, 0x3FE3, 0x782B},
    {4, 0x45D0, 0x4812, 0x774E}, {4, 0x38B6, 0x4C83, 0x7669}, {4, 0x4F87, 0x507C, 0x7344}, {4, 0x4332, 0x554C, 0x73DB},
    {4, 0x36A7, 0x58EA, 0x7191}, {4, 0x49ED, 0x2D6E, 0x742F}, {4, 0x54A6, 0x2869, 0x6E9E}, {4, 0x5438, 0x3574, 0x7349},
    {4, 0x5EC5, 0x2512, 0x6661}, {4, 0x5F3F, 0x310C, 0x6C08}, {4, 0x5DF4, 0x3DD7, 0x6F3E}, {5, 0x3FFD, 0x3F87, 0x0027},
    {5, 0x7929, 0x3F87, 0x237D}, {5, 0x51A8, 0x0927, 0x237D}, {5, 0x11BC, 0x1DEC, 0x237D}, {5, 0x11BC, 0x6122, 0x237D},
    {5, 0x51A8, 0x75E7, 0x237D}, {5, 0x6E3E, 0x1DEC, 0x5CAA}, {5, 0x2E52, 0x0927, 0x5CAA}, {5, 0x06D0, 0x3F87, 0x5CAA},
    {5, 0x2E52, 0x75E7, 0x5CAA}, {5, 0x6E3E, 0x6122, 0x5CAA}, {5, 0x3FFD, 0x3F87, 0x8000}, {5, 0x4E07, 0x3F87, 0x01B7},
    {5, 0x5B61, 0x3F87, 0x0652}, {5, 0x6765, 0x3F87, 0x0DBF}, {5, 0x717D, 0x3F87, 0x17A1}, {5, 0x4453, 0x322D, 0x01B7},
    {5, 0x4874, 0x257A, 0x0652}, {5, 0x4C2A, 0x1A0D, 0x0DBF}, {5, 0x4F49, 0x1074, 0x17A1}, {5, 0x34A1, 0x3747, 0x01B7},
    {5, 0x29D4, 0x2F6E, 0x0652}, {5, 0x201B, 0x285E, 0x0DBF}, {5, 0x17F1, 0x226F, 0x17A1}, {5, 0x34A1, 0x47C8, 0x01B7},
    {5, 0x29D4, 0x4FA1, 0x0652}, {5, 0x201B, 0x56B1, 0x0DBF}, {5, 0x17F1, 0x5CA0, 0x17A1}, {5, 0x4453, 0x4CE1, 0x01B7},
    {5, 0x4874, 0x5995, 0x0652}, {5, 0x4C2A, 0x6502, 0x0DBF}, {5, 0x4F49, 0x6E9B, 0x17A1}, {5, 0x75D3, 0x322D, 0x204F},
    {5, 0x6FDC, 0x257A, 0x1EAD}, {5, 0x678F, 0x1A0D, 0x1EAD}, {5, 0x5D53, 0x1074, 0x204F}, {5, 0x43ED, 0x0833, 0x204F},
    {5, 0x3601, 0x09F3, 0x1EAD}, {5, 0x2892, 0x0E50, 0x1EAD}, {5, 0x1C48, 0x1515, 0x204F}, {5, 0x0C96, 0x2AB0, 0x204F},
    {5, 0x09F2, 0x3877, 0x1EAD}, {5, 0x09F2, 0x4697, 0x1EAD}, {5, 0x0C96, 0x545F, 0x204F}, {5, 0x1C48, 0x69FA, 0x204F},
    {5, 0x2892, 0x70BE, 0x1EAD}, {5, 0x3601, 0x751C, 0x1EAD}, {5, 0x43ED, 0x76DB, 0x204F}, {5, 0x5D53, 0x6E9B, 0x204F},
    {5, 0x678F, 0x6502, 0x1EAD}, {5, 0x6FDC, 0x5995, 0x1EAD}, {5, 0x75D3, 0x4CE1, 0x204F}, {5, 0x7CD8, 0x3747, 0x2E59},
    {5, 0x7D8E, 0x2F6E, 0x3A11}, {5, 0x7B43, 0x285E, 0x4615}, {5, 0x7613, 0x226F, 0x51CE}, {5, 0x4AF2, 0x031A, 0x2E59},
    {5, 0x43B3, 0x0000, 0x3A11}, {5, 0x3C46, 0x0000, 0x4615}, {5, 0x3508, 0x031A, 0x51CE}, {5, 0x09E7, 0x226F, 0x2E59},
    {5, 0x04B7, 0x285E, 0x3A11}, {5, 0x026B, 0x2F6E, 0x4615}, {5, 0x0321, 0x3747, 0x51CE}, {5, 0x139B, 0x69FA, 0x2E59},
    {5, 0x17A4, 0x70BE, 0x3A11}, {5, 0x1DA6, 0x751C, 0x4615}, {5, 0x2555, 0x76DB, 0x51CE}, {5, 0x5AA4, 0x76DB, 0x2E59},
    {5, 0x6254, 0x751C, 0x3A11}, {5, 0x6856, 0x70BE, 0x4615}, {5, 0x6C5F, 0x69FA, 0x51CE}, {5, 0x7CD8, 0x47C8, 0x2E59},
    {5, 0x7D8E, 0x4FA1, 0x3A11}, {5, 0x7B43, 0x56B1, 0x4615}, {5, 0x7613, 0x5CA0, 0x51CE}, {5, 0x5AA4, 0x0833, 0x2E59},
    {5, 0x6254, 0x09F3, 0x3A11}, {5, 0x6856, 0x0E50, 0x4615}, {5, 0x6C5F, 0x1515, 0x51CE}, {5, 0x139B, 0x1515, 0x2E59},
    {5, 0x17A4, 0x0E50, 0x3A11}, {5, 0x1DA6, 0x09F3, 0x4615}, {5, 0x2555, 0x0833, 0x51CE}, {5, 0x09E7, 0x5CA0, 0x2E59},
    {5, 0x04B7, 0x56B1, 0x3A11}, {5, 0x026B, 0x4FA1, 0x4615}, {5, 0x0321, 0x47C8, 0x51CE}, {5, 0x4AF2, 0x7BF5, 0x2E59},
    {5, 0x43B3, 0x7F0F, 0x3A11}, {5, 0x3C46, 0x7F0F, 0x4615}, {5, 0x3508, 0x7BF5, 0x51CE}, {5, 0x63B2, 0x1515, 0x5FD8},
    {5, 0x5768, 0x0E50, 0x617A}, {5, 0x49F9, 0x09F3, 0x617A}, {5, 0x3C0D, 0x0833, 0x5FD8}, {5, 0x22A7, 0x1074, 0x5FD8},
    {5, 0x186B, 0x1A0D, 0x617A}, {5, 0x101D, 0x257A, 0x617A}, {5, 0x0A26, 0x322D, 0x5FD8}, {5, 0x0A26, 0x4CE1, 0x5FD8},
    {5, 0x101D, 0x5995, 0x617A}, {5, 0x186B, 0x6502, 0x617A}, {5, 0x22A7, 0x6E9B, 0x5FD8}, {5, 0x3C0D, 0x76DB, 0x5FD8},
    {5, 0x49F9, 0x751C, 0x617A}, {5, 0x5768, 0x70BE, 0x617A}, {5, 0x63B2, 0x69FA, 0x5FD8}, {5, 0x7364, 0x545F, 0x5FD8},
    {5, 0x7608, 0x4697, 0x617A}, {5, 0x7608, 0x3877, 0x617A}, {5, 0x7364, 0x2AB0, 0x5FD8}, {5, 0x4B58, 0x3747, 0x7E70},
    {5, 0x5626, 0x2F6E, 0x79D5}, {5, 0x5FDF, 0x285E, 0x7268}, {5, 0x6809, 0x226F, 0x6886}, {5, 0x3BA6, 0x322D, 0x7E70},
    {5, 0x3786, 0x257A, 0x79D5}, {5, 0x33CF, 0x1A0D, 0x7268}, {5, 0x30B1, 0x1074, 0x6886}, {5, 0x31F3, 0x3F87, 0x7E70},
    {5, 0x2498, 0x3F87, 0x79D5}, {5, 0x1894, 0x3F87, 0x7268}, {5, 0x0E7D, 0x3F87, 0x6886}, {5, 0x3BA6, 0x4CE1, 0x7E70},
    {5, 0x3786, 0x5995, 0x79D5}, {5, 0x33CF, 0x6502, 0x7268}, {5, 0x30B1, 0x6E9B, 0x6886}, {5, 0x4B58, 0x47C8, 0x7E70},
    {5, 0x5626, 0x4FA1, 0x79D5}, {5, 0x5FDF, 0x56B1, 0x7268}, {5, 0x6809, 0x5CA0, 0x6886}, {5, 0x5283, 0x3212, 0x0465},
    {5, 0x6015, 0x31F4, 0x0A7D}, {5, 0x56D1, 0x2533, 0x0A7D}, {5, 0x6C28, 0x31EF, 0x13EA}, {5, 0x6460, 0x2518, 0x12A7},
    {5, 0x5A91, 0x19B9, 0x13EA}, {5, 0x38E9, 0x29C0, 0x0465}, {5, 0x3CFE, 0x1CCF, 0x0A7D}, {5, 0x2E01, 0x21AE, 0x0A7D},
    {5, 0x40B5, 0x1152, 0x13EA}, {5, 0x3217, 0x14C1, 0x12A7}, {5, 0x243F, 0x1A91, 0x13EA}, {5, 0x2917, 0x3F87, 0x0465},
    {5, 0x1E0B, 0x37A6, 0x0A7D}, {5, 0x1E0B, 0x4769, 0x0A7D}, {5, 0x1443, 0x3091, 0x13EA}, {5, 0x1303, 0x3F87, 0x12A7},
    {5, 0x1443, 0x4E7E, 0x13EA}, {5, 0x38E9, 0x554F, 0x0465}, {5, 0x2E01, 0x5D61, 0x0A7D}, {5, 0x3CFE, 0x6240, 0x0A7D},
    {5, 0x243F, 0x647D, 0x13EA}, {5, 0x3217, 0x6A4D, 0x12A7}, {5, 0x40B5, 0x6DBD, 0x13EA}, {5, 0x5283, 0x4CFD, 0x0465},
    {5, 0x56D1, 0x59DB, 0x0A7D}, {5, 0x6015, 0x4D1B, 0x0A7D}, {5, 0x5A91, 0x6556, 0x13EA}, {5, 0x6460, 0x59F7, 0x12A7},
    {5, 0x6C28, 0x4D20, 0x13EA}, {5, 0x7F9C, 0x3F87, 0x39DE}, {5, 0x7F19, 0x4769, 0x4679}, {5, 0x7F19, 0x37A6, 0x4679},
    {5, 0x7B0B, 0x4E7E, 0x536F}, {5, 0x7CBB, 0x3F87, 0x53FD}, {5, 0x7B0B, 0x3091, 0x536F}, {5, 0x53A6, 0x0306, 0x39DE},
    {5, 0x5AFC, 0x05F1, 0x4679}, {5, 0x4BFF, 0x0112, 0x4679}, {5, 0x6078, 0x0BFD, 0x536F}, {5, 0x52C2, 0x05C3, 0x53FD},
    {5, 0x4401, 0x02BE, 0x536F}, {5, 0x0C85, 0x1A22, 0x39DE}, {5, 0x1190, 0x140F, 0x4679}, {5, 0x084C, 0x20CF, 0x4679},
    {5, 0x1902, 0x10B6, 0x536F}, {5, 0x0ED9, 0x1BD3, 0x53FD}, {5, 0x076B, 0x28EC, 0x536F}, {5, 0x0C85, 0x64EC, 0x39DE},
    {5, 0x084C, 0x5E40, 0x4679}, {5, 0x1190, 0x6B00, 0x4679}, {5, 0x076B, 0x5622, 0x536F}, {5, 0x0ED9, 0x633B, 0x53FD},
    {5, 0x1902, 0x6E58, 0x536F}, {5, 0x53A6, 0x7C09, 0x39DE}, {5, 0x4BFF, 0x7DFC, 0x4679}, {5, 0x5AFC, 0x791E, 0x4679},
    {5, 0x4401, 0x7C51, 0x536F}, {5, 0x52C2, 0x794C, 0x53FD}, {5, 0x6078, 0x7311, 0x536F}, {5, 0x7375, 0x1A22, 0x4649},
    {5, 0x6E6A, 0x140F, 0x39AE}, {5, 0x77AE, 0x20CF, 0x39AE}, {5, 0x66F8, 0x10B6, 0x2CB7}, {5, 0x7121, 0x1BD3, 0x2C2A},
    {5, 0x788F, 0x28EC, 0x2CB7}, {5, 0x2C54, 0x0306, 0x4649}, {5, 0x24FD, 0x05F1, 0x39AE}, {5, 0x33FB, 0x0112, 0x39AE},
    {5, 0x1F82, 0x0BFD, 0x2CB7}, {5, 0x2D38, 0x05C3, 0x2C2A}, {5, 0x3BF8, 0x02BE, 0x2CB7}, {5, 0x005E, 0x3F87, 0x4649},
    {5, 0x00E0, 0x4769, 0x39AE}, {5, 0x00E0, 0x37A6, 0x39AE}, {5, 0x04EF, 0x4E7E, 0x2CB7}, {5, 0x033F, 0x3F87, 0x2C2A},
    {5, 0x04EF, 0x3091, 0x2CB7}, {5, 0x2C54, 0x7C09, 0x4649}, {5, 0x33FB, 0x7DFC, 0x39AE}, {5, 0x24FD, 0x791E, 0x39AE},
    {5, 0x3BF8, 0x7C51, 0x2CB7}, {5, 0x2D38, 0x794C, 0x2C2A}, {5, 0x1F82, 0x7311, 0x2CB7}, {5, 0x7375, 0x64EC, 0x4649},
    {5, 0x77AE, 0x5E40, 0x39AE}, {5, 0x6E6A, 0x6B00, 0x39AE}, {5, 0x788F, 0x5622, 0x2CB7}, {5, 0x7121, 0x633B, 0x2C2A},
    {5, 0x66F8, 0x6E58, 0x2CB7}, {5, 0x4710, 0x29C0, 0x7BC1}, {5, 0x42FB, 0x1CCF, 0x75AA}, {5, 0x51F9, 0x21AE, 0x75AA},
    {5, 0x3F45, 0x1152, 0x6C3D}, {5, 0x4DE3, 0x14C1, 0x6D80}, {5, 0x5BBB, 0x1A91, 0x6C3D}, {5, 0x2D76, 0x3212, 0x7BC1},
    {5, 0x1FE5, 0x31F4, 0x75AA}, {5, 0x2928, 0x2533, 0x75AA}, {5, 0x13D1, 0x31EF, 0x6C3D}, {5, 0x1B9A, 0x2518, 0x6D80},
    {5, 0x2569, 0x19B9, 0x6C3D}, {5, 0x2D76, 0x4CFD, 0x7BC1}, {5, 0x2928, 0x59DB, 0x75AA}, {5, 0x1FE5, 0x4D1B, 0x75AA},
    {5, 0x2569, 0x6556, 0x6C3D}, {5, 0x1B9A, 0x59F7, 0x6D80}, {5, 0x13D1, 0x4D20, 0x6C3D}, {5, 0x4710, 0x554F, 0x7BC1},
    {5, 0x51F9, 0x5D61, 0x75AA}, {5, 0x42FB, 0x6240, 0x75AA}, {5, 0x5BBB, 0x647D, 0x6C3D}, {5, 0x4DE3, 0x6A4D, 0x6D80},
    {5, 0x3F45, 0x6DBD, 0x6C3D}, {5, 0x56E3, 0x3F87, 0x7BC1}, {5, 0x61EF, 0x37A6, 0x75AA}, {5, 0x61EF, 0x4769, 0x75AA},
    {5, 0x6BB6, 0x3091, 0x6C3D}, {5, 0x6CF6, 0x3F87, 0x6D80}, {5, 0x6BB6, 0x4E7E, 0x6C3D},
};

#define FIREWORK_SHAPE_COUNT 14
static FireworkPoint *gFireworkShapes[FIREWORK_SHAPE_COUNT] = {
    gFireworkPoints0, gFireworkPoints1, gFireworkPoints2, gFireworkPoints3,
    gFireworkPoints4, gFireworkPoints5, gFireworkPoints6, gFireworkPoints7,
    gFireworkPoints8, gFireworkPoints9, gFireworkPoints10, gFireworkPoints11,
    gFireworkPoints12, gFireworkPoints13,
};

/* Speed of each shape. The game keeps the same numbers scaled by 10000 / 3. */
static s32 gFireworkSpeedScales[FIREWORK_SHAPE_COUNT] = {
    42, 21, 33, 42, 30, 33, 36, 39, 39, 39, 36, 42, 39, 54,
};

static u32 lbl_1_data_EFE0[3] = {
    0x8F5C0AFF, 0xFF0000FF, 0xF1DA95FF,
};

/* A shape's own colours, or NULL for a part of gFireworkColors. */
static u32 *gFireworkShapeColors[FIREWORK_SHAPE_COUNT] = {NULL};

static u32 gFireworkColors[24] = {
    0xFF4040FF, 0x40FF40FF, 0x4040FFFF, 0xFFFF40FF, 0xFF40FFFF, 0x40FFFFFF,
    0xFF6060FF, 0x60FF60FF, 0x6060FFFF, 0xFFFF60FF, 0xFF60FFFF, 0x60FFFFFF,
    0xF5FFFAFF, 0x60FFFFFF, 0xFFD700FF, 0xFF60FFFF, 0xFFFF60FF, 0x98FB98FF,
    0x6060FFFF, 0x7FFFD4FF, 0x60FF60FF, 0xAFEEEEFF, 0x40FFFFFF, 0xFF6060FF,
};

static s32 lbl_1_data_F084 = 0x100;
static s32 lbl_1_data_F088 = 2;
static f32 lbl_1_data_F08C = 0.0003f;
static f32 lbl_1_data_F090 = 0.0004f;
static f32 lbl_1_data_F094 = 0.005f;
static f32 lbl_1_data_F098 = 0.003f;
static Vec gFireworkPos = {0.0f, -20.0f, 10.0f};

/* Words of an effect's parameters. 1-16 are the fields of ParticleBurstParams, by the
 * labels of debug/particle_editor.c; 18-22 are a SkidMarkParams. */
enum EFFECT_PARAM {
    EFFECT_PARAM_TEX_INDEX = 1,
    EFFECT_PARAM_NUM,
    EFFECT_PARAM_SIZE,
    EFFECT_PARAM_SPEED,
    EFFECT_PARAM_SLOWDOWN,
    EFFECT_PARAM_LIFE,
    EFFECT_PARAM_LIFE_TURN,
    EFFECT_PARAM_SCALE_UP,
    EFFECT_PARAM_SCALE_DOWN,
    EFFECT_PARAM_ADDITIVE,
    EFFECT_PARAM_MAX_ALPHA,
    EFFECT_PARAM_SP_ANGLE,
    EFFECT_PARAM_H_ANG_MAX,
    EFFECT_PARAM_V_ANG_MIN,
    EFFECT_PARAM_V_ANG_MAX,
    EFFECT_PARAM_COLOR,
    EFFECT_PARAM_SKID_WIDTH = 20,
    EFFECT_PARAM_SKID_ALPHA,
    EFFECT_PARAM_SKID_LIFE,
    EFFECT_PARAM_VELOCITY,
    EFFECT_PARAM_ACCELERATION,
};

static u8 gEffectParamMap[20] = {
    EFFECT_PARAM_TEX_INDEX, EFFECT_PARAM_NUM, EFFECT_PARAM_SIZE,
    EFFECT_PARAM_SPEED, EFFECT_PARAM_SLOWDOWN, EFFECT_PARAM_LIFE,
    EFFECT_PARAM_LIFE_TURN, EFFECT_PARAM_SCALE_UP, EFFECT_PARAM_SCALE_DOWN,
    EFFECT_PARAM_ADDITIVE, EFFECT_PARAM_MAX_ALPHA, EFFECT_PARAM_SP_ANGLE,
    EFFECT_PARAM_H_ANG_MAX, EFFECT_PARAM_SKID_WIDTH, EFFECT_PARAM_SKID_ALPHA,
    EFFECT_PARAM_SKID_LIFE, EFFECT_PARAM_VELOCITY, EFFECT_PARAM_ACCELERATION,
};

static s32 gBurstEffectParams[20] = {
    0x0, 0x4, 0x14, 0x13880, 0x7530, 0x130B0, 0x3C, 0xA,
    0x1A9C8, 0x18A88, 0x0, 0x28, 0xC35000, 0x0, 0x0, 0x0,
    -256, 0x0, 0x124F8, 0x0,
};

/* From word 18 on the values sit one word later than the code reads them: main's skidMarkParams has a
 * width of 40000, an alpha of 128 and a life of 64. */
static s32 gMovingEffectParams[26] = {
    0x0, 0x4, 0x2, 0x13880, 0x7530, 0x130B0, 0x32, 0x5,
    0x1A9C8, 0x18A88, 0x0, 0x28, 0xC35000, 0x7A1200, 0x0, 0x0,
    -256, 0x0, 0x0, 0x0, 0x0, 0x9C40, 0x80, 0x40,
    0xC350, -1000,
};

static s32 *gFootEffectParams[2] = {&gMovingEffectParams[18], (s32 *)&flareParams};

static u16 gFlareEffectPartIds[6] = {
    0x0007, 0x0008, 0x0004, 0x0005, 0x0006, 0xFFFF,
};

static s32 gFirePreset[20] = {
    0x0, 0x7, 0x3, 0x186A0, 0x7530, 0x2710, 0xC, 0x8,
    0x1ADB0, 0xC350, 0x0, 0x3C, 0x44AA20, 0x1312D00, 0x0, 0x1E8480,
    -256, 0x0, 0x124F8, 0x0,
};

static s32 gSubFirePreset[20] = {
    0x0, 0x7, 0xA, 0x4650, 0x4E20, 0xEA60, 0xC, 0x6,
    0x1A9C8, 0x18A88, 0x0, 0x3C, 0x44AA20, 0x8F6EC0, -1000000, 0x44AA20,
    -256, 0x0, 0x124F8, 0x0,
};

static s32 gSmokePreset[20] = {
    0x0, 0x4, 0x1, 0xEA60, 0x2710, 0xC350, 0x1E, 0x8,
    0x19640, 0x19E0F, 0x0, 0x5A, 0xC35000, 0x989680, 0xF4240, 0x5B8D80,
    0x3C3C3C00, 0x0, 0x124F8, 0x0,
};

#define FIRE_PRESET_COUNT 3
static s32 *gFirePresets[FIRE_PRESET_COUNT] = {gFirePreset, gSubFirePreset, gSmokePreset};

static MotionSetList gMotionSetList;

// .text:0x00017D90 size:0x16C
void charView_init(void) {
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    currentDrawingItem->state = 0;
    currentDrawingItem->func = charView_initSlots;
    charView_applyMotionSet(0);
    while ((s8)gMotionSetList.sets[gMotionSetList.count].name[0] != 0) {
        gMotionSetList.count++;
    }
}

// .text:0x00017B5C size:0x234
void charView_initSlots(void) {
    s32 i;
    s32 first;
    gGroundTextureIndex = -1;
    gGroundTextureRepeat = 4;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        gHasHandFiles[i] = gCharViewCharacterIds[i] != -1;
    }
    for (i = 0; i < 1; i++) {
        for (first = 0; first < MOTION_CATEGORY_COUNT; first++) {
            if (gMotionCategoryEnabled[i * MOTION_CATEGORY_COUNT + first] != 0) {
                break;
            }
        }
        gCharViewScene.characters[i] = CHAR_ID_MARIO;
        gMotionSelection[i].category = first;
        gMotionSelection[i].motion = 0;
        gMotionSelection[i].reducedModel = 0;
    }
    gMotionChangeState = MOTION_CHANGE_NONE;
    currentDrawingItem->func = charView_selectCharacterTask;
    initCameras();
}

static inline void dbgSetFrame(ActorObjectEntry *obj, f32 frame) {
    obj->frame = frame;
    obj->framePending = TRUE;
}

static inline void dbgSetSpeed(ActorObjectEntry *obj, f32 speed) {
    obj->speed = speed;
    obj->speedPending = TRUE;
}

static inline void dbgSetAnim(ActorObjectEntry *obj, void *anim, u16 frame) {
    obj->anim = anim;
    obj->seqNum = frame;
    obj->frame = 0.0f;
    obj->animPending = TRUE;
    obj->framePending = anim != NULL;
    obj->speedPending = anim != NULL;
    obj->blendTime = 0.0f;
}

static inline void dbgMoveActor(void) {
    PadInput *pad = &g_PadInput[0];
    CharacterModel *a = &hugeAnimStruct.poolObjects[gCharViewSlot];
    f32 z, y, x;
    x = a->pos.x;
    y = a->pos.y;
    z = a->pos.z;
    x += pad->stickX / 768.0f;
    z += pad->stickY / 768.0f;
    y += pad->triggerR / 768.0f;
    y -= pad->triggerL / 768.0f;
    gModelRotation.y -= pad->substickX / 512.0f;
    gModelRotation.x -= pad->substickY / 512.0f;
    a->pos.x = x;
    a->pos.y = y;
    a->pos.z = z;
    a->rotation.x = gModelRotation.x;
    a->rotation.y = gModelRotation.y;
    a->rotation.z = gModelRotation.z;
}

// .text:0x000179CC size:0x190
void charView_updateCamera(void) {
    switch (gCharViewCameraMode) {
    case CHAR_VIEW_CAMERA_MODE_FREE:
        charView_freeCamera(&gCharViewCamera);
        break;
    case CHAR_VIEW_CAMERA_MODE_FOLLOW:
        charView_followCamera();
        break;
    }
}

// .text:0x00017954 size:0x78
void charView_setNearProjection(void) {
    Mtx44 m;
    C_MTXFrustum(m, -0.000175f, 0.000175f, 0.00025f, -0.00025f, 0.001f, 512.0f);
    GXSetProjection(m, GX_PERSPECTIVE);
}

// .text:0x0001770C size:0x248
void charView_update(void) {
    BOOL f;
    gCharViewPages[gCharViewPage]();
    f = FALSE;
    if (gCharViewPage != CHAR_VIEW_PAGE_TOP) {
        if (gMotionPaused == 0 || gMotionStep != 0.0f) {
            f = TRUE;
        }
    }
    gMotionAdvancing = f;
    if (gMotionChangeState == MOTION_CHANGE_REQUESTED) {
        insertSceneTask(charView_applyMotionTask, 0xFF);
        gMotionChangeState = MOTION_CHANGE_STARTED;
    }
    charView_updateCamera();
    PSMTXCopy(gCharViewCamera.view, gCharViewScene.view);
    charView_updateModels();
    PSMTXCopy(gCharViewScene.view, gBoneDraw[drawBufferIndex].mtx);
    addDrawCallback(7, (DrawCallbackNode *)&gBoneDraw[drawBufferIndex]);
    if (gShowSpotlight != 0) {
        addDrawCallback(7, (DrawCallbackNode *)&gSpotlightDraw[drawBufferIndex]);
    }
    PSMTXCopy(gCharViewScene.view, gGroundDraw[drawBufferIndex].mtx);
    addDrawCallback(7, (DrawCallbackNode *)&gGroundDraw[drawBufferIndex]);
    if (gShowCaptureCube != 0) {
        PSMTXCopy(gCharViewScene.view, gCaptureCubeDraw[drawBufferIndex].mtx);
        addDrawCallback(9, (DrawCallbackNode *)&gCaptureCubeDraw[drawBufferIndex]);
    }
    screenBlurState.flags = UI_BLUR_CAPTURE_ONCE;
    screenBlurState.scale = 1.0f;
    screenBlurState.f4 = 1.0f;
    screenBlurState.alpha = 0xFF;
    screenBlurState.jitterX = 0.0f;
    screenBlurState.jitterY = 0.0f;
    screenBlurState.textureHeight = GAME_SCREEN_HEIGHT;
    startScreenCaptureTask();
    addDrawCallback(0, &gNearProjectionDraw[drawBufferIndex]);
}

// .text:0x000176EC size:0x20
void charView_selectCharacterTask(void) {
    charView_selectCharacter();
}

/* States of charView_loadStarModel. */
enum STAR_MODEL_STATE {
    STAR_MODEL_LOAD_FILE,
    STAR_MODEL_WAIT_FILE,
    STAR_MODEL_WAIT_GROUND_TEXTURE,
};

/* States of charView_loadCharacter. Nothing leads to LOAD_BALL or its two followers. */
enum LOAD_STATE {
    LOAD_STAR_TEXTURE,
    LOAD_WAIT_STAR_TEXTURE,
    LOAD_FIRST_SLOT,
    LOAD_NEXT_SLOT,
    LOAD_MODEL,
    LOAD_WAIT_MODEL,
    LOAD_BATTER,
    LOAD_WAIT_BATTER,
    LOAD_RUNNER,
    LOAD_WAIT_RUNNER,
    LOAD_FIELDER,
    LOAD_WAIT_FIELDER,
    LOAD_PITCHER,
    LOAD_WAIT_PITCHER,
    LOAD_CATCHER,
    LOAD_WAIT_CATCHER,
    LOAD_DIR,
    LOAD_WAIT_DIR,
    LOAD_OTHER,
    LOAD_WAIT_OTHER,
    LOAD_HAND_POSES,
    LOAD_WAIT_HAND_POSES,
    LOAD_HAND_FILES,
    LOAD_WAIT_HAND_FILES,
    LOAD_BALL,
    LOAD_WAIT_BALL,
    LOAD_BALL_POINTERS,
    LOAD_ATTACH_MODELS,
    LOAD_WAIT_ATTACH_MODELS,
    LOAD_DONE,
};

// .text:0x00016978 size:0xD74
void charView_loadCharacter(void) {
    s32 i;
    switch (currentDrawingItem->state) {
    case LOAD_STAR_TEXTURE: {
        DbgScene *d;
        gStarTexture = 0;
        d = (DbgScene *)insertSceneTask(charView_loadStarModel, 11);
        d->state = STAR_MODEL_LOAD_FILE;
        currentDrawingItem->state++;
        break;
    }
    case LOAD_WAIT_STAR_TEXTURE:
        if (gStarTexture != 0) {
            setEffectTexture((void *)gStarTexture);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_FIRST_SLOT:
        gCharViewSlot = 0;
        currentDrawingItem->state = LOAD_MODEL;
        break;
    case LOAD_NEXT_SLOT:
        gCharViewSlot++;
        if (gCharViewSlot == 1) {
            currentDrawingItem->state = LOAD_ATTACH_MODELS;
        } else {
            currentDrawingItem->state = LOAD_MODEL;
        }
        break;
    case LOAD_MODEL:
        i = gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + gMotionSelection[gCharViewSlot].reducedModel;
        hugeAnimStruct.poolObjects[gCharViewSlot].modelData =
            ARAMTransfer(&CharacterMotionFiles_debug[gMotionFileSetOffset + i], 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->state++;
        break;
    case LOAD_WAIT_MODEL:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            currentDrawingItem->state = LOAD_BATTER;
        }
        break;
    case LOAD_BATTER:
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_BATTER] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_BATTER] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_BATTER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_BATTER] = NULL;
            currentDrawingItem->state = LOAD_RUNNER;
        }
        break;
    case LOAD_WAIT_BATTER:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_BATTER]);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_RUNNER:
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_RUNNER] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_RUNNER] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_RUNNER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_RUNNER] = NULL;
            currentDrawingItem->state = LOAD_FIELDER;
        }
        break;
    case LOAD_WAIT_RUNNER:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_RUNNER]);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_FIELDER:
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_FIELDER] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_FIELDER] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_FIELDER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_FIELDER] = NULL;
            currentDrawingItem->state = LOAD_PITCHER;
        }
        break;
    case LOAD_WAIT_FIELDER:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_FIELDER]);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_PITCHER:
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_PITCHER] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_PITCHER] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_PITCHER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_PITCHER] = NULL;
            currentDrawingItem->state = LOAD_CATCHER;
        }
        break;
    case LOAD_WAIT_PITCHER:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_PITCHER]);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_CATCHER:
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_CATCHER] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_CATCHER] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_CATCHER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_CATCHER] = NULL;
            currentDrawingItem->state = LOAD_OTHER; // BUG: skips LOAD_DIR
        }
        break;
    case LOAD_WAIT_CATCHER:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_CATCHER]);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_DIR:
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_EVENT] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_EVENT] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_EVENT], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_EVENT] = NULL;
            currentDrawingItem->state = LOAD_OTHER;
        }
        break;
    case LOAD_WAIT_DIR:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_EVENT]);
            currentDrawingItem->state++;
        }
        break;
    case LOAD_OTHER:
        /* MOTION_CATEGORY_OTHER (6) is one past CharacterModel.banks, which has 6 entries. The original
         * writes banks[6] here, at +0x28, and gMotionCategoryBaseIds[6] is 0. Kept as it is. */
        if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_OTHER] != 0) {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_OTHER] = ARAMTransfer(
                &CharacterMotionFiles_debug[gMotionFileSetOffset + gCharViewScene.characters[gCharViewSlot] * CHARACTER_FILE_COUNT + CHARACTER_FILE_MOTIONS + MOTION_CATEGORY_OTHER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_OTHER] = NULL;
            currentDrawingItem->state = currentDrawingItem->state + 1;
        }
        break;
    case LOAD_WAIT_OTHER:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            if (gMotionCategoryEnabled[gCharViewSlot * MOTION_CATEGORY_COUNT + MOTION_CATEGORY_OTHER] != 0) {
                ANIMGet((ANIMBank *)hugeAnimStruct.poolObjects[gCharViewSlot].banks[MOTION_CATEGORY_OTHER]);
            }
            currentDrawingItem->state++;
        }
        break;
    case LOAD_HAND_POSES:
        if (gLoadHandPoses == 0 || ((CharacterModelFile *)hugeAnimStruct.poolObjects[gCharViewSlot].modelData)->handAnims == 0) {
            currentDrawingItem->state = LOAD_HAND_FILES;
        } else {
            hugeAnimStruct.poolObjects[gCharViewSlot].handPose = &gHandPoseState[gCharViewSlot];
            switch (gCharViewScene.characters[gCharViewSlot]) {
            case CHAR_ID_MARIO:
                hugeAnimStruct.poolObjects[gCharViewSlot].handPose->loaded = ARAMTransfer(HandPoseEventSetFiles_debug, 0, DISK_LOAD_DECOMPRESS, 0);
                currentDrawingItem->state++;
                break;
            default:
                gLoadHandPoses = 0;
                currentDrawingItem->state = LOAD_HAND_FILES;
                break;
            }
        }
        break;
    case LOAD_WAIT_HAND_POSES:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            currentDrawingItem->state++;
        }
        break;
    case LOAD_HAND_FILES: {
        s16 v = gCharViewCharacterIds[gCharViewScene.characters[gCharViewSlot]];
        if (v >= 0) {
            gHandFiles[gCharViewSlot] = ARAMTransfer(&DebugCharacterHandFiles[v * DEBUG_HAND_FILES_PER_CHARACTER], 0, DISK_LOAD_DECOMPRESS, 0);
            currentDrawingItem->state++;
        } else {
            currentDrawingItem->state = LOAD_NEXT_SLOT;
        }
        break;
    }
    case LOAD_WAIT_HAND_FILES:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            currentDrawingItem->state = LOAD_NEXT_SLOT;
        }
        break;
    case LOAD_BALL:
        hugeAnimStruct.actLayout = ARAMTransfer(DebugBallFiles, 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->state++;
        break;
    case LOAD_WAIT_BALL:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            currentDrawingItem->state++;
        }
        break;
    case LOAD_BALL_POINTERS: {
        u32 base = (u32)hugeAnimStruct.actLayout;
        charView_applyMotionSet(0);
        for (i = 0; i < 0x50; i++) {
            ((u32 *)hugeAnimStruct.actLayout)[i] = base + ((u32 *)base)[i];
        }
        currentDrawingItem->state = LOAD_ATTACH_MODELS;
        break;
    }
    case LOAD_ATTACH_MODELS:
        gAttachModelData = ARAMTransfer(gAttachModelFile, 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->state = LOAD_WAIT_ATTACH_MODELS;
        break;
    case LOAD_WAIT_ATTACH_MODELS:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            void *geo;
            void *layout;
            gAttachModels = ActorObjectInitTable(ATTACH_MODEL_COUNT);
            for (i = 0; i < ATTACH_MODEL_COUNT * 3; i++) {
                if (((u32 *)gAttachModelData)[i] != 0) {
                    void *tex;
                    ((u32 *)gAttachModelData)[i] += (u32)gAttachModelData;
                    switch (i) {
                    case 0:
                    case 3:
                    case 6:
                    case 9:
                    case 12:
                        layout = (void *)((u32 *)gAttachModelData)[i];
                        LoadActorLayout(layout);
                        break;
                    case 1:
                    case 4:
                    case 7:
                    case 10:
                    case 13:
                        geo = (void *)((u32 *)gAttachModelData)[i];
                        convertGeometryAndSknHeader(geo, NULL);
                        haveActLayoutPointToGeoHeader(layout, geo);
                        break;
                    case 2:
                    case 5:
                    case 8:
                    case 11:
                    case 14:
                        tex = (void *)((u32 *)gAttachModelData)[i];
                        convertTextureHeader(tex);
                        UpdateTexturePalettePointers(geo, tex);
                        initActorObjectEntry(gAttachModels, i / 3, i / 3, layout, 0, 0);
                        break;
                    }
                }
            }
            currentDrawingItem->state = LOAD_DONE;
        }
        break;
    case LOAD_DONE:
        gCharViewSlot = 0;
        currentDrawingItem->state = 0;
        currentDrawingItem->func = charView_finishLoad;
        break;
    }
}

// .text:0x000168C8 size:0xB0
void charView_finishLoad(void) {
    DbgScene *s = (DbgScene *)currentDrawingItem;
    if (!gModelSetupDone) {
        gModelSetupDone = TRUE;
        s->tick = OSGetTick();
        charView_setupModel();
        s->tick = OSGetTick() - s->tick;
    } else {
        gModelSetupDone = FALSE;
        s->state = 0;
        if (((CharacterModelFile *)hugeAnimStruct.poolObjects[0].modelData)->handAnims != 0) {
            currentDrawingItem->func = charView_update;
        } else {
            currentDrawingItem->func = charView_update;
        }
    }
}

enum LIGHT_ROW {
    LIGHT_ROW_LIGHT,
    LIGHT_ROW_RED,
    LIGHT_ROW_GREEN,
    LIGHT_ROW_BLUE,
    LIGHT_ROW_POSITION_X,
    LIGHT_ROW_POSITION_Y,
    LIGHT_ROW_POSITION_Z,
    LIGHT_ROW_DIRECTION_X,
    LIGHT_ROW_DIRECTION_Y,
    LIGHT_ROW_DIRECTION_Z,
    LIGHT_ROW_COUNT,
};

#define CHAR_VIEW_EDIT_LIGHT_COUNT 3 // lights the light page cycles through, of HUGE_ANIM_LIGHT_COUNT

// .text:0x000165E0 size:0x2E8
void charView_editLights(void) {
    Light *light = hugeAnimStruct.lights[gCharViewLightIndex];
    s16 step = 0;
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_LEFT) {
        step = -1;
    } else if (b & INPUT_BUTTON_RIGHT) {
        step = 1;
    } else if (b & INPUT_BUTTON_UP) {
        if (--gCharViewCursor < 0) {
            gCharViewCursor = LIGHT_ROW_COUNT - 1;
        }
    } else if (b & INPUT_BUTTON_DOWN) {
        if (++gCharViewCursor >= LIGHT_ROW_COUNT) {
            gCharViewCursor = 0;
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        gCharViewLightIndex = 0;
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_MAIN;
    }
    if (g_PadInput[0].hold & INPUT_BUTTON_X) {
        step *= 10;
    }
    switch (gCharViewCursor) {
    case LIGHT_ROW_LIGHT:
        gCharViewLightIndex += step;
        if (gCharViewLightIndex < 0) {
            gCharViewLightIndex = CHAR_VIEW_EDIT_LIGHT_COUNT - 1;
        } else if (gCharViewLightIndex >= CHAR_VIEW_EDIT_LIGHT_COUNT) {
            gCharViewLightIndex = 0;
        }
        break;
    case LIGHT_ROW_RED:
        light->color.r += step;
        if (light->color.r > 0xFF) {
            light->color.r = 0;
        }
        break;
    case LIGHT_ROW_GREEN:
        light->color.g += step;
        if (light->color.g > 0xFF) {
            light->color.g = 0;
        }
        break;
    case LIGHT_ROW_BLUE:
        light->color.b += step;
        if (light->color.b > 0xFF) {
            light->color.b = 0;
        }
        break;
    case LIGHT_ROW_POSITION_X:
        light->position.x += step;
        break;
    case LIGHT_ROW_POSITION_Y:
        light->position.y += step;
        break;
    case LIGHT_ROW_POSITION_Z:
        light->position.z += step;
        break;
    case LIGHT_ROW_DIRECTION_X:
        light->direction.x += step;
        break;
    case LIGHT_ROW_DIRECTION_Y:
        light->direction.y += step;
        break;
    case LIGHT_ROW_DIRECTION_Z:
        light->direction.z += step;
        break;
    }
}

static inline ANIMSequences *dbgGetMotion(s32 anim, s32 track) {
    return &hugeAnimStruct.poolObjects[gCharViewSlot].banks[anim]->animSequences[track];
}

// .text:0x00016590 size:0x50
char *charView_getSelectedMotionName(void) {
    return charView_getMotionName(gMotionSelection[gCharViewSlot].category, gMotionSelection[gCharViewSlot].motion);
}

// .text:0x00016558 size:0x38
char *charView_getMotionName(s32 a, s32 b) {
    return dbgGetMotion(a, b)->sequenceName;
}

// .text:0x00001644C
void charView_toggleHandedness(void) {
    CharacterModel *act = hugeAnimStruct.objectPtrs[gCharViewSlot];
    s32 i;
    gLeftHanded ^= 1;
    if (act != NULL) {
        ActorObjectEntry *e = &hugeAnimStruct.actorTables[0]->entries[gCharViewSlot];
        if (gLeftHanded == 0) {
            e->mirrorBones = 0;
        } else {
            e->mirrorBones = (u32)(act->mirrorBones);
        }
        charView_attachHands(gCharViewSlot, gMotionSelection[gCharViewSlot].category, gLeftHanded);
        for (i = 0; i < 4; i++) {
            if (gHandTracks[i] != NULL) {
                gHandTracks[i]->newKeyBuffers = 3;
            }
        }
    }
}


// .text:0x00016400 size:0x4C
void charView_stepSelectedBone(s8 delta) {
    u32 n = DEBUG_MODEL_ACTOR(&hugeAnimStruct.poolObjects[gCharViewSlot])->totalBones;
    gSelectedBone = (gSelectedBone + n + delta) % n;
}

// .text:0x000163FC size:0x4
void fn_1_163FC(void) {
}

// .text:0x0001620C size:0x1F0
void charView_resetView(void) {
    s32 i = 0;
    do {
        hugeAnimStruct.poolObjects[i].pos.x = 0.0f;
        hugeAnimStruct.poolObjects[i].pos.y = 0.0f;
        hugeAnimStruct.poolObjects[i].pos.z = 10.0f;
        hugeAnimStruct.poolObjects[i].rotation.x = 0.0f;
        hugeAnimStruct.poolObjects[i].rotation.y = 0.0f;
        hugeAnimStruct.poolObjects[i].rotation.z = 0.0f;
        CTRLSetTranslation(&hugeAnimStruct.actorTables[0]->entries[i].control, 0.0f, 0.0f, 0.0f);
        CTRLSetRotation(&hugeAnimStruct.actorTables[0]->entries[i].control, 0.0f, 0.0f, 0.0f);
        i++;
    } while (i < 1);
    charView_resetCamera();
}

// .text:0x000161D0 size:0x3C
void charView_toggleHighlightSize(void) {
    gOverrideHighlightSize ^= 1;
    DOOverrideHighlightSize((void *)gOverrideHighlightSize, gHighlightSize);
}

// .text:0x000160F8 size:0xD8
void charView_stepHighlightSize(s32 dir) {
    f32 step = 0.01f;
    if (g_PadInput[0].hold & INPUT_BUTTON_X) {
        step *= 10.0f;
    }
    step *= dir;
    gHighlightSize += step;
    if (gHighlightSize > 1.0f) {
        gHighlightSize = 0.0f;
    }
    if (gHighlightSize < 0.0f) {
        gHighlightSize = 1.0f;
    }
    DOOverrideHighlightSize((void *)gOverrideHighlightSize, gHighlightSize);
}

// .text:0x000160D8 size:0x20
s32 charView_getRowColor(s8 row, s8 cursor) {
    if (row == cursor) {
        return ROW_COLOR_SELECTED;
    }
    return ROW_COLOR_NORMAL;
}

enum CAMERA_ROW {
    CAMERA_ROW_MODE,
    CAMERA_ROW_RESET_VIEW,
    CAMERA_ROW_USE_CAMERA_LIGHT,
    CAMERA_ROW_CAPTURE_CUBE,
    CAMERA_ROW_GROUND_TEXTURE,
    CAMERA_ROW_GROUND_REPEAT,
    CAMERA_ROW_COUNT,
};

// .text:0x00015CE0 size:0x3F8
void charView_cameraPage(void) {
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_UP) {
        if (--gCharViewCursor < 0) {
            gCharViewCursor = CAMERA_ROW_COUNT - 1;
        }
    } else if (b & INPUT_BUTTON_DOWN) {
        if (++gCharViewCursor >= CAMERA_ROW_COUNT) {
            gCharViewCursor = 0;
        }
    } else if (b & INPUT_BUTTON_LEFT) {
        switch (gCharViewCursor) {
        case CAMERA_ROW_MODE:
            gCharViewCameraMode--;
            if (gCharViewCameraMode >= CHAR_VIEW_CAMERA_MODE_COUNT) {
                gCharViewCameraMode = CHAR_VIEW_CAMERA_MODE_FOLLOW;
            }
            break;
        case CAMERA_ROW_USE_CAMERA_LIGHT:
            gCharViewCamera.useCameraLight ^= 1;
            break;
        case CAMERA_ROW_CAPTURE_CUBE:
            gShowCaptureCube ^= 1;
            break;
        case CAMERA_ROW_GROUND_TEXTURE:
            if (gGroundTextureIndex >= 0) {
                gGroundTextureIndex--;
            }
            break;
        case CAMERA_ROW_GROUND_REPEAT:
            if (gGroundTextureRepeat > 1) {
                gGroundTextureRepeat--;
            }
            break;
        }
    } else if (b & INPUT_BUTTON_RIGHT) {
        switch (gCharViewCursor) {
        case CAMERA_ROW_MODE:
            gCharViewCameraMode++;
            if (gCharViewCameraMode >= CHAR_VIEW_CAMERA_MODE_COUNT) {
                gCharViewCameraMode = CHAR_VIEW_CAMERA_MODE_FREE;
            }
            break;
        case CAMERA_ROW_USE_CAMERA_LIGHT:
            gCharViewCamera.useCameraLight ^= 1;
            break;
        case CAMERA_ROW_CAPTURE_CUBE:
            gShowCaptureCube ^= 1;
            break;
        case CAMERA_ROW_GROUND_TEXTURE:
            if (gGroundTextureIndex < 1) {
                gGroundTextureIndex++;
            }
            break;
        case CAMERA_ROW_GROUND_REPEAT:
            if (gGroundTextureRepeat < 16) {
                gGroundTextureRepeat++;
            }
            break;
        }
    } else if (b & INPUT_BUTTON_A) {
        switch (gCharViewCursor) {
        case CAMERA_ROW_RESET_VIEW:
            charView_resetView();
            break;
        }
    } else if (b & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_MAIN;
    }
}

enum MOTION_ROW {
    MOTION_ROW_CATEGORY,
    MOTION_ROW_MOTION,
    MOTION_ROW_SPEED,
    MOTION_ROW_LEFT_HANDED,
    MOTION_ROW_LOOK_AT_CAMERA,
    MOTION_ROW_EFFECT_MODE,
    MOTION_ROW_PLAYBACK, // pause, or step a frame while paused
    MOTION_ROW_7, // does nothing
    MOTION_ROW_COUNT,
};

// .text:0x00015760 size:0x580
void charView_motionPage(void) {
    s32 i;
    i = gCharViewSlot = 0;
    if (gMotionChangeState == MOTION_CHANGE_NONE) {
        u16 b = g_PadInput[0].rep;
        if (b & INPUT_BUTTON_UP) {
            if (--gCharViewCursor < 0) {
                gCharViewCursor = MOTION_ROW_COUNT - 1;
            }
        } else if (b & INPUT_BUTTON_DOWN) {
            if (++gCharViewCursor >= MOTION_ROW_COUNT) {
                gCharViewCursor = 0;
            }
        } else if (b & INPUT_BUTTON_LEFT) {
            switch (gCharViewCursor) {
            case MOTION_ROW_CATEGORY: {
                s32 old = gMotionSelection[0].category;
                u8 k = gMotionSelection[0].category;
                do {
                    if (k == 0) {
                        k = MOTION_CATEGORY_COUNT - 1;
                    } else {
                        k--;
                    }
                } while (gMotionCategoryEnabled[k] == 0);
                gMotionSelection[0].category = k;
                if (old != k) {
                    gMotionSelection[0].motion = 0;
                    gMotionChangeState = MOTION_CHANGE_REQUESTED;
                }
                break;
            }
            case MOTION_ROW_MOTION: {
                u16 n = hugeAnimStruct.poolObjects[0].banks[gMotionSelection[0].category]->numSequences;
                s32 old = gMotionSelection[0].motion;
                if (gMotionSelection[0].motion != 0) {
                    gMotionSelection[0].motion = old - 1;
                } else {
                    gMotionSelection[0].motion = n - 1;
                }
                if (old != gMotionSelection[0].motion) {
                    gMotionChangeState = MOTION_CHANGE_REQUESTED;
                }
                break;
            }
            case MOTION_ROW_SPEED:
                gMotionSpeed = gMotionSpeed - 0.01f;
                if (gMotionSpeed < 0.0f) {
                    gMotionSpeed = 0.0f;
                }
                break;
            case MOTION_ROW_LEFT_HANDED:
                charView_toggleHandedness();
                break;
            case MOTION_ROW_LOOK_AT_CAMERA:
                gLookAtCamera ^= 1;
                break;
            case MOTION_ROW_PLAYBACK:
                gMotionPaused ^= 1;
                if (gMotionPaused != 0) {
                    dbgSetFrame(hugeAnimStruct.actorTables[0]->entries, 0.0f);
                }
                break;
            case MOTION_ROW_EFFECT_MODE:
                if (gMotionEffectMode == MOTION_EFFECT_OFF) {
                    gMotionEffectMode = MOTION_EFFECT_MODE_COUNT;
                }
                gMotionEffectMode--;
                break;
            }
        } else if (b & INPUT_BUTTON_RIGHT) {
            switch (gCharViewCursor) {
            case MOTION_ROW_CATEGORY: {
                u8 k;
                s32 old;
                MotionSelection *sel = &gMotionSelection[0];
                old = sel->category;
                k = old;
                do {
                    k++;
                    if (k == MOTION_CATEGORY_COUNT) {
                        k = i; // i is 0 here; stands in for an unknown use that splits i's live range
                    }
                } while (gMotionCategoryEnabled[k] == 0);
                sel->category = k;
                if (old != k) {
                    gMotionSelection[0].motion = 0;
                    gMotionChangeState = MOTION_CHANGE_REQUESTED;
                }
                break;
            }
            case MOTION_ROW_MOTION: {
                s32 old = gMotionSelection[0].motion;
                u16 n = hugeAnimStruct.poolObjects[0].banks[gMotionSelection[0].category]->numSequences;
                gMotionSelection[0].motion = old + 1;
                if (n == gMotionSelection[0].motion) {
                    gMotionSelection[0].motion = 0;
                }
                if (old != gMotionSelection[0].motion) {
                    gMotionChangeState = MOTION_CHANGE_REQUESTED;
                }
                break;
            }
            case MOTION_ROW_SPEED:
                gMotionSpeed += 0.01f;
                break;
            case MOTION_ROW_LEFT_HANDED:
                charView_toggleHandedness();
                break;
            case MOTION_ROW_LOOK_AT_CAMERA:
                gLookAtCamera ^= 1;
                break;
            case MOTION_ROW_PLAYBACK:
                gMotionPaused ^= 1;
                if (gMotionPaused != 0) {
                    dbgSetFrame(hugeAnimStruct.actorTables[0]->entries, 0.0f);
                    for (i = 0; i < HAND_TRACK_COUNT; i++) {
                        if (gHandTracks[i] != NULL) {
                            handTrack_reset(gHandTracks[i]);
                        }
                    }
                }
                break;
            case MOTION_ROW_EFFECT_MODE:
                gMotionEffectMode++;
                if (gMotionEffectMode == MOTION_EFFECT_MODE_COUNT) {
                    gMotionEffectMode = MOTION_EFFECT_OFF;
                }
                break;
            }
        } else if (b & INPUT_BUTTON_START) {
            charView_startRodTest();
        } else if (b & INPUT_BUTTON_X) {
            switch (gCharViewCursor) {
            case MOTION_ROW_PLAYBACK:
                if ((b & INPUT_BUTTON_X) && gMotionPaused != 0) {
                    gMotionStep = gMotionSpeed;
                }
                break;
            }
        } else if (b & INPUT_BUTTON_Y) {
            switch (gCharViewCursor) {
            case MOTION_ROW_PLAYBACK:
                if ((b & INPUT_BUTTON_Y) && gMotionPaused != 0) {
                    gMotionStep = -gMotionSpeed;
                }
                break;
            }
        } else if (b & INPUT_BUTTON_A) {
            switch (gCharViewCursor) {
            case MOTION_ROW_PLAYBACK:
                if ((b & INPUT_BUTTON_A) && gMotionPaused != 0) {
                    gMotionStep = 1.0f;
                }
                break;
            case MOTION_ROW_EFFECT_MODE:
                if (b & INPUT_BUTTON_A) {
                    gMotionEffectLoop = 1;
                }
                break;
            }
        } else if (b & INPUT_BUTTON_B) {
            gCharViewCursor = 0;
            gCharViewPage = CHAR_VIEW_PAGE_MAIN;
        }
    }
    // charView_getMotionFrame(gCharViewSlot) written out with this function's i (result unused); the call form colours differently
    {
        Actor *m = hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor;
        u16 n = m->totalBones;
        for (i = 0; i < n; i++) {
            struct ANIMPipe *d = m->boneArray[i]->animPipe;
            if (d != NULL && d->currentTrack != NULL) {
                break;
            }
        }
    }
}

enum BONE_ROW {
    BONE_ROW_HIDE_MODEL,
    BONE_ROW_HIDE_BONES,
    BONE_ROW_SELECTED_BONE,
    BONE_ROW_3, // does nothing
    BONE_ROW_ATTACH_MODEL,
    BONE_ROW_LEFT_HANDED,
    BONE_ROW_COUNT,
};

// .text:0x0001540C size:0x354
void charView_bonePage(void) {
    s32 top;
    s32 span = 0x14;
    s32 base = gSelectedBone;
    char buf[32];
    u16 b;
    if (gBoneListTop > base) {
        gBoneListTop = base;
    } else if (gBoneListTop < base - 0x13) {
        gBoneListTop = base - 0x13;
    }
    top = gBoneListTop;
    charView_formatBoneTree(hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor->boneArray[0], buf, 0, 0x13, 4, &base, &top, &span);
    b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_UP) {
        if (--gCharViewCursor < 0) {
            gCharViewCursor = BONE_ROW_COUNT - 1;
        }
    } else if (b & INPUT_BUTTON_DOWN) {
        if (++gCharViewCursor >= BONE_ROW_COUNT) {
            gCharViewCursor = 0;
        }
    } else if (b & INPUT_BUTTON_LEFT) {
        switch (gCharViewCursor) {
        case BONE_ROW_HIDE_MODEL:
            gHideModel ^= 1;
            break;
        case BONE_ROW_HIDE_BONES:
            gHideBones ^= 1;
            break;
        case BONE_ROW_SELECTED_BONE: {
            u32 n = DEBUG_MODEL_ACTOR(&hugeAnimStruct.poolObjects[gCharViewSlot])->totalBones;
            gSelectedBone = (gSelectedBone + n - 1) % n;
            break;
        }
        case BONE_ROW_3:
            break;
        case BONE_ROW_ATTACH_MODEL:
            if (gAttachModelIndex >= 0) {
                gAttachModelIndex--;
            }
            break;
        case BONE_ROW_LEFT_HANDED:
            charView_toggleHandedness();
            break;
        }
    } else if (b & INPUT_BUTTON_RIGHT) {
        switch (gCharViewCursor) {
        case BONE_ROW_HIDE_MODEL:
            gHideModel ^= 1;
            break;
        case BONE_ROW_HIDE_BONES:
            gHideBones ^= 1;
            break;
        case BONE_ROW_SELECTED_BONE: {
            u32 n = DEBUG_MODEL_ACTOR(&hugeAnimStruct.poolObjects[gCharViewSlot])->totalBones;
            gSelectedBone = (gSelectedBone + n + 1) % n;
            break;
        }
        case BONE_ROW_3:
            break;
        case BONE_ROW_ATTACH_MODEL:
            if (gAttachModelIndex < ATTACH_MODEL_COUNT - 1) {
                gAttachModelIndex++;
            }
            break;
        case BONE_ROW_LEFT_HANDED:
            charView_toggleHandedness();
            break;
        }
    } else if (b & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_MAIN;
    }
    {
        u16 id = hugeAnimStruct.poolObjects[0].partBones[36];
        if (id != 0xFFFF) {
            if (gAttachModelIndex >= 0) {
                Actor *m = gAttachModels->entries[gAttachModelIndex].actor;
                s32 j;
                for (j = 0; j < m->totalBones; j++) {
                    if (m->boneArray[j]->dispObj != NULL) {
                        ACTShareBoneDisplayObject(hugeAnimStruct.actorTables[0]->entries[0].actor, id, m, j);
                    }
                }
            } else {
                ACTShareBoneDisplayObject(hugeAnimStruct.actorTables[0]->entries[0].actor, id, 0, 0);
            }
        }
    }
}

enum HIGHLIGHT_ROW {
    HIGHLIGHT_ROW_OVERRIDE_SIZE, // charView_toggleHighlightSize
    HIGHLIGHT_ROW_SIZE, // charView_stepHighlightSize
    HIGHLIGHT_ROW_COUNT,
};

// .text:0x000151F8 size:0x214
void charView_highlightPage(void) {
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_UP) {
        if (--gCharViewCursor < 0) {
            gCharViewCursor = HIGHLIGHT_ROW_COUNT - 1;
        }
    } else if (b & INPUT_BUTTON_DOWN) {
        if (++gCharViewCursor >= HIGHLIGHT_ROW_COUNT) {
            gCharViewCursor = 0;
        }
    } else if (b & INPUT_BUTTON_LEFT) {
        switch (gCharViewCursor) {
        case HIGHLIGHT_ROW_OVERRIDE_SIZE:
            charView_toggleHighlightSize();
            break;
        case HIGHLIGHT_ROW_SIZE:
            charView_stepHighlightSize(-1);
            break;
        }
    } else if (b & INPUT_BUTTON_RIGHT) {
        switch (gCharViewCursor) {
        case HIGHLIGHT_ROW_OVERRIDE_SIZE:
            charView_toggleHighlightSize();
            break;
        case HIGHLIGHT_ROW_SIZE:
            charView_stepHighlightSize(1);
            break;
        }
    } else if (b & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_MAIN;
    }
}

// .text:0x00015170 size:0x88
void charView_topPage(void) {
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_B) {
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        currentDrawingItem->state = 0;
        currentDrawingItem->func = charView_selectCharacterTask;
        gStopCharacterTask = TRUE;
    } else if (b & INPUT_BUTTON_A) {
        gCharViewPage = CHAR_VIEW_PAGE_MAIN;
    }
}

enum MAIN_ROW {
    MAIN_ROW_CAMERA,
    MAIN_ROW_MOTION,
    MAIN_ROW_BONES,
    MAIN_ROW_HIGHLIGHT, // opens CHAR_VIEW_PAGE_HIGHLIGHT
    MAIN_ROW_LIGHTS,
    MAIN_ROW_TRACKED_BODY,
    MAIN_ROW_SEQUENCE,
    MAIN_ROW_LOOK_AT,
    MAIN_ROW_EFFECT_MENU,
    MAIN_ROW_COUNT,
};

// .text:0x00014FB8 size:0x1B8
void charView_mainPage(void) {
    CharViewTask *s = (CharViewTask *)currentDrawingItem;
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_UP) {
        if (s->cursor != 0) {
            s->cursor--;
        } else {
            s->cursor = MAIN_ROW_COUNT - 1;
        }
    } else if (b & INPUT_BUTTON_DOWN) {
        s->cursor++;
        if (s->cursor == MAIN_ROW_COUNT) {
            s->cursor = 0;
        }
    } else if (g_PadInput[0].hold & INPUT_BUTTON_A) {
        switch (s->cursor) {
        case MAIN_ROW_CAMERA:
            if (b & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_CAMERA;
            }
            break;
        case MAIN_ROW_MOTION:
            if (b & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_MOTION;
            }
            break;
        case MAIN_ROW_BONES:
            if (b & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_BONES;
            }
            break;
        case MAIN_ROW_HIGHLIGHT:
            if (b & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_HIGHLIGHT;
            }
            break;
        case MAIN_ROW_LIGHTS:
            if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_LIGHTS;
            }
            break;
        case MAIN_ROW_TRACKED_BODY:
            if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_TRACKED_BODY;
            }
            break;
        case MAIN_ROW_SEQUENCE:
            if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_SEQUENCE;
            }
            break;
        case MAIN_ROW_LOOK_AT:
            if (b & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_LOOK_AT;
            }
            break;
        case MAIN_ROW_EFFECT_MENU:
            if (b & INPUT_BUTTON_A) {
                gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
            }
            break;
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        gCharViewPage = CHAR_VIEW_PAGE_TOP;
        resetParticleSystem();
    }
}

// .text:0x0001496C size:0x64C
void charView_selectCharacter(void) {
    CharViewTask *s = (CharViewTask *)currentDrawingItem;
    u16 b;
    // volatile read: the target keeps this dead load (only volatile accesses survive regalloc's dead-def deletion)
    // The exact spelling (u64 index) is a guess; it reproduces the target's evaluation order of base and offset.
    ((volatile u8 *)gMotionSelection)[(u64)(gCharViewSlot * sizeof(MotionSelection) + 0x46)];
    b = g_PadInput[0].rep;
    gCharViewSlot = 0;
    if (b & INPUT_BUTTON_LEFT) {
        if (gCharViewScene.characters[gCharViewSlot] != 0) {
            do {
                gCharViewScene.characters[gCharViewSlot]--;
                gCharViewSlot++;
            } while (gCharViewSlot < 1);
        } else {
            do {
                gCharViewScene.characters[gCharViewSlot] = CHAR_ID_MAX;
                gCharViewSlot++;
            } while (gCharViewSlot < 1);
        }
    } else if (b & INPUT_BUTTON_RIGHT) {
        do {
            gCharViewScene.characters[gCharViewSlot]++;
            if (gCharViewScene.characters[gCharViewSlot] == NUM_CHOOSABLE_CHARACTERS) {
                gCharViewScene.characters[gCharViewSlot] = CHAR_ID_MIN;
            }
            gCharViewSlot++;
        } while (gCharViewSlot < 1);
    } else {
        u16 p = g_PadInput[0].trg;
        if (p & INPUT_BUTTON_X) {
            do {
                gMotionSelection[gCharViewSlot].reducedModel ^= 1;
                gCharViewSlot++;
            } while (gCharViewSlot < 1);
        } else if (p & INPUT_BUTTON_Y) {
            gMotionFileSetOffset = NUM_CHOOSABLE_CHARACTERS * CHARACTER_FILE_COUNT - gMotionFileSetOffset;
        } else if (p & INPUT_TRIGGER_L) {
            gLoadHandPoses = 1;
        } else if (p & INPUT_TRIGGER_R) {
            gLoadHandPoses = 0;
        }
    }
    if (g_PadInput[0].trg & INPUT_BUTTON_A) {
        s32 k;
        CharacterModel *a0 = hugeAnimStruct.poolObjects;
        memset(a0, 0, HUGE_ANIM_OBJECT_COUNT * HUGE_ANIM_OBJECT_SIZE);
        for (k = 0; k < HUGE_ANIM_OBJECT_COUNT; k++) {
            hugeAnimStruct.objectPtrs[k] = a0;
        }
        hugeAnimStruct.objectPtrs[0]->actorSlot = 0;
        hugeAnimStruct.objectPtrs[0]->objIndex = 0;
        charView_resetCamera();
        charView_initLights();
        s->cursor = 0;
        currentDrawingItem->state = 0;
        currentDrawingItem->func = charView_loadCharacter;
        currentDrawingItem->state = 0;
        gMotionPaused = 0;
        gMotionStep = 0.0f;
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        memset(&hugeAnimStruct, 0, DEMO_VALUE(0x3120, 0x3154));
        gLoadHandPoses = 0;
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
    }
}

// .text:0x00014928 size:0x44
void charView_exit(void) {
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
}

// .text:0x000148CC size:0x5C
void charView_returnToSelect(void) {
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    currentDrawingItem->state = 0;
    currentDrawingItem->func = charView_selectCharacterTask;
    gStopCharacterTask = TRUE;
}

// .text:0x00014888 size:0x44
void charView_setActorLight(ActorObjectEntry *entry) {
    if (gCharViewCamera.useCameraLight != 0) {
        setLITLightPtr(&gCharViewCamera.light);
    } else {
        setLITLightPtr((void *)entry->drawArgs[0]);
    }
}

// .text:0x00014710 size:0x178
#define MIRROR_BONE(model, i) (*(u16 *)&(model)->mirrorBones[(i) * 2])

static inline void dbgSwapPair(CharacterModel *o, u16 first, u16 second) {
    u16 b;
    u16 a;

    a = o->partBones[first];
    b = o->partBones[second];
    if (a != SHORT_TABLE_END && b != SHORT_TABLE_END) {
        MIRROR_BONE(o, a) = b;
        MIRROR_BONE(o, b) = a;
    }
}

static inline void dbgSwapPairs(CharacterModel *o, u16 (*pairs)[2]) {
    for (; (*pairs)[0] != SHORT_TABLE_END; pairs++) {
        dbgSwapPair(o, (*pairs)[0], (*pairs)[1]);
    }
}

static inline void dbgSwapPairsNonEmpty(CharacterModel *o, u16 (*pairs)[2]) {
    s32 i;
    u16(*p)[2];

    p = pairs;
    i = 0;
    do {
        dbgSwapPair(o, (*p)[0], (*p)[1]);
        p++;
    } while (pairs[++i][0] != SHORT_TABLE_END);
}

void charView_buildMirrorPartTable(CharacterModel *o) {
    s32 i;
    u16(*pairs)[2];

    for (i = 0; i < SHORT_TABLE_COUNT; i++) {
        MIRROR_BONE(o, i) = i;
    }

    dbgSwapPairsNonEmpty(o, gMirrorPartPairs);

    switch (gCharViewScene.characters[gCharViewSlot]) {
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_SHYGUY_BLACK:
        pairs = gShyGuyMirrorPartPairs;
        break;
    default:
        pairs = NULL;
        break;
    }

    if (pairs != NULL) {
        dbgSwapPairs(o, pairs);
    }
}

// .text:0x000135C0 size:0x1150
void charView_setupModel(void) {
    s32 j;
    HugeAnimStruct *h;
    s32 i;
    void *tex;
    void *anim;
    void *geo;
    void *layout;
    ActorObjectEntry *entry0;
    void *geoExtra;
    CharacterModel *s0;
    u16 n;
    s32 id;
    initActorArray(13);
    hugeAnimStruct.actorTables[0] = ActorObjectInitTable(1);
    lbl_1_bss_5F80 = ActorObjectInitTable(1);
    gHandModels = ActorObjectInitTable(5);
    j = 0;
    memset(lbl_1_bss_5F88, 0, 0x118);
    h = &hugeAnimStruct;
    s0 = &h->poolObjects[0];
    s0->charId = gCharViewScene.characters[0];
    if (j < 1) {
        {
            u32 *p = (u32 *)hugeAnimStruct.poolObjects[j].modelData;
            for (i = 0; i < 5; i++) {
                if (p[i] != 0) {
                    ((u32 *)hugeAnimStruct.poolObjects[j].modelData)[i] = (u32)p + p[i];
                }
            }
        }
        if (gCharViewCharacterIds[gCharViewScene.characters[0]] >= 0) {
            for (i = 0; i < 16; i++) {
                gHandFiles[j][i] += (u32)gHandFiles[j];
            }
        }
        {
            u32 *p = (u32 *)hugeAnimStruct.poolObjects[j].modelData;
            tex = (void *)p[0];
            layout = (void *)p[1];
            geo = (void *)p[2];
            geoExtra = (void *)p[3];
            convertTextureHeader(tex);
            LoadActorLayout(layout);
            convertGeometryAndSknHeader(geo, geoExtra);
            haveActLayoutPointToGeoHeader(layout, geo);
            UpdateTexturePalettePointers(geo, tex);
        }
        if (gCharViewCharacterIds[gCharViewScene.characters[0]] >= 0) {
            for (i = 0; i <= 7; i += 2) {
                void *l2 = (void *)gHandFiles[j][i];
                void *g2 = (void *)gHandFiles[j][i + 1];
                LoadActorLayout(l2);
                convertGeometryAndSknHeader(g2, NULL);
                haveActLayoutPointToGeoHeader(l2, g2);
                UpdateTexturePalettePointers(g2, tex);
                initActorObjectEntry(gHandModels, (u16)i / 2, (u16)i / 2, l2, 0, 0);
            }
            for (i = 0; i < gHandModels->count; i++) {
                gHandModels->entries[i].applyControl = TRUE;
                CTRLSetTranslation(&gHandModels->entries[i].control, (f32)i, 0.0f, 0.0f);
                CTRLSetRotation(&gHandModels->entries[i].control, 0.0f, 0.0f, 0.0f);
            }
        }
    }
    if (j < 1) {
        if (hugeAnimStruct.poolObjects[j].banks[gMotionSelection[gCharViewSlot].category] == NULL) {
            gMotionSelection[gCharViewSlot].category = 0;
            while (gMotionSelection[gCharViewSlot].category < MOTION_CATEGORY_COUNT) {
                if (hugeAnimStruct.poolObjects[j].banks[gMotionSelection[gCharViewSlot].category] != NULL) {
                    break;
                }
                gMotionSelection[gCharViewSlot].category++;
            }
        }
        anim = hugeAnimStruct.poolObjects[j].banks[gMotionSelection[gCharViewSlot].category];
        if (gMotionSelection[gCharViewSlot].motion >= ((ANIMBank *)anim)->numSequences) {
            gMotionSelection[gCharViewSlot].motion = 0;
        }
    }
    initCharacterActorEntry(&hugeAnimStruct.actorTables[0]->entries[0], 0, 0, layout, anim, (int)geoExtra);
    dbgSetAnim(&hugeAnimStruct.actorTables[0]->entries[gCharViewSlot], hugeAnimStruct.poolObjects[gCharViewSlot].banks[gMotionSelection[gCharViewSlot].category], gMotionSelection[gCharViewSlot].motion);
    gHandAnims[0] = (void *)((CharacterModelFile *)hugeAnimStruct.poolObjects[0].modelData)->handAnims;
    if (gHandAnims[0] != NULL && gMotionSelection[gCharViewSlot].reducedModel == 0) {
        relocateMorphFile(gHandAnims[0]);
        bindMorphTracksToActor(gHandAnims[0], &hugeAnimStruct.actorTables[0]->entries[0]);
        if (gCharViewCharacterIds[gCharViewScene.characters[0]] >= 0) {
            for (i = 0; i < 4; i++) {
                gHandAnims[i + 1] = (void *)gHandFiles[0][8 + i];
                relocateMorphFile(gHandAnims[i + 1]);
                bindMorphTracksToActor(gHandAnims[i + 1], &gHandModels->entries[i]);
                if (i + 1 == 4) {
                    gHandActs[i + 1].header = (MorphFileHeader *)gHandFiles[0][15];
                } else {
                    gHandActs[i + 1].header = (MorphFileHeader *)gHandFiles[0][i + 13];
                    bindMorphFile(gHandAnims[i + 1], &gHandActs[i + 1]);
                    selectMorphTrack(&gHandActs[i + 1], 0, 0);
                }
                gHandTracks[i + 1] = &gHandActs[i + 1].ctl;
            }
            charView_linkHands(s0);
        }
        if (gLoadHandPoses != 0) {
            gHandActs[0].header = (MorphFileHeader *)gHandFiles[0][12];
            bindMorphFile(gHandAnims[0], &gHandActs[0]);
            selectMorphTrack(&gHandActs[0], 0, 0);
            gHandTracks[0] = &gHandActs[0].ctl;
        }
    } else {
        gHandTracks[0] = NULL;
    }
    {
        Actor *mdl = hugeAnimStruct.actorTables[0]->entries[0].actor;
        n = mdl->totalBones;
        memset(h->poolObjects[0].partBones, 0xFF, sizeof(h->poolObjects[0].partBones));
        for (i = 0; i < n; i++) {
            u16 id = hugeAnimStruct.actorTables[0]->entries[0].actor->boneArray[i]->boneID;
            if (id != 0xFFFF) {
                hugeAnimStruct.poolObjects[0].partBones[id] = i;
            }
        }
    }
    storeActorDrawArgs(&hugeAnimStruct.actorTables[0]->entries[0], 3, hugeAnimStruct.lights[0], hugeAnimStruct.lights[1], hugeAnimStruct.lights[2], hugeAnimStruct.lights[3]);
    hugeAnimStruct.poolObjects[0].pos.x = hugeAnimStruct.poolObjects[0].pos.y = hugeAnimStruct.poolObjects[0].pos.z = 0.0f;
    hugeAnimStruct.poolObjects[0].rotation.x = hugeAnimStruct.poolObjects[0].rotation.y = hugeAnimStruct.poolObjects[0].rotation.z = 0.0f;
    CTRLSetTranslation(&hugeAnimStruct.actorTables[0]->entries[0].control, 0.0f, 0.0f, 0.0f);
    CTRLSetRotation(&hugeAnimStruct.actorTables[0]->entries[0].control, 0.0f, 0.0f, 0.0f);
    dbgSetSpeed(&hugeAnimStruct.actorTables[0]->entries[0], ANIMATION_STEP);
    {
        id = s0->partBones[3];
        entry0 = &hugeAnimStruct.actorTables[0]->entries[0];
        if (id != 0xFFFF) {
            ACTShareBoneDisplayObject(entry0->actor, id, 0, 0);
            entry0->actor->boneArray[(u16)id]->holdTranslation = 1;
        }
        id = s0->partBones[2];
        if (id != 0xFFFF) {
            ACTShareBoneDisplayObject(entry0->actor, id, 0, 0);
            entry0->actor->boneArray[(u16)id]->holdTranslation = 1;
        }
        id = s0->partBones[1];
        if (id != 0xFFFF) {
            ACTShareBoneDisplayObject(entry0->actor, id, 0, 0);
            entry0->actor->boneArray[(u16)id]->holdTranslation = 1;
        }
        id = s0->partBones[36];
        if (id != 0xFFFF) {
            ACTShareBoneDisplayObject(entry0->actor, id, 0, 0);
        }
        id = s0->partBones[46];
        if (id != 0xFFFF) {
            ACTShareBoneDisplayObject(entry0->actor, id, 0, 0);
            entry0->actor->boneArray[(u16)id]->holdTranslation = 1;
        }
    }
    ACTSetBoundsBone((void *)hugeAnimStruct.actorTables[0]->entries[0].actor, 4);
    initMirrorBoneMap((MirrorBoneOwner *)hugeAnimStruct.objectPtrs[j]);
    DEBUG_MODEL_ACTOR(s0) = hugeAnimStruct.actorTables[0]->entries[0].actor;
    s0->pos.x = 0.0f;
    s0->pos.y = 0.0f;
    s0->pos.z = 10.0f;
    s0->speed = ANIMATION_STEP;
    s0->drawMode = DRAW_MODE_NORMAL;
    s0->charId = gCharViewScene.characters[0];
    s0->active = TRUE;
    s0->alpha = 0xFF;
    hugeAnimStruct.actorTables[0]->entries[0].callback = charView_setActorLight;
    if (gHasHandFiles[gCharViewScene.characters[0]] != 0) {
        ACTAppendToDrawList((void *)hugeAnimStruct.actorTables[0]->entries[0].actor, s0->partBones[PART_LEFT_HAND]);
        ACTAppendToDrawList((void *)hugeAnimStruct.actorTables[0]->entries[0].actor, s0->partBones[PART_RIGHT_HAND]);
        charView_attachHands(gCharViewSlot, 0, 0);
        ACTAppendToDrawList((void *)hugeAnimStruct.actorTables[0]->entries[0].actor, s0->partBones[36]);
    }
    switch (s0->charId) {
    case CHAR_ID_MAGIKOOPA_BLUE:
    case CHAR_ID_MAGIKOOPA_RED:
    case CHAR_ID_MAGIKOOPA_GREEN:
    case CHAR_ID_MAGIKOOPA_YELLOW:
        setMagikoopaMirrorCallback(s0, (Actor**)entry0);
        break;
    case CHAR_ID_DK:
        gCharacterTask = setDonkeyKongMirrorCallback(s0, (Actor**)&hugeAnimStruct.actorTables[0]->entries[s0->actorSlot]);
        break;
    case CHAR_ID_BOWSERJR:
        gCharacterTask = hideBowserJrSpareHandPart(s0, &hugeAnimStruct.actorTables[0]->entries[s0->actorSlot]);
        break;
    case CHAR_ID_PARATROOPA_RED:
    case CHAR_ID_PARATROOPA_GREEN:
        gCharacterTask = setParatroopaMirrorCallback(s0, (Actor**)&hugeAnimStruct.actorTables[0]->entries[s0->actorSlot]);
        break;
    case CHAR_ID_PETEY:
        hugeAnimStruct.actorTables[0]->entries[s0->actorSlot].actor->blendScale = 1;
        charView_startExtraHandTask();
        charView_linkHands(s0);
        break;
    case CHAR_ID_PARAGOOMBA:
        gCharacterTask = setParagoombaMirrorCallback(s0, (Actor**)&hugeAnimStruct.actorTables[0]->entries[s0->actorSlot]);
        /* fallthrough */
    case CHAR_ID_MONTY:
    case CHAR_ID_GOOMBA:
        charView_startExtraHandTask();
        charView_linkHands(s0);
        break;
    case CHAR_ID_BOO:
    case CHAR_ID_KINGBOO:
        gCharacterTask = (u32)startActorFadeTask(s0, &hugeAnimStruct.actorTables[0]->entries[s0->actorSlot]);
        break;
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_SHYGUY_BLACK:
        gCharacterTask = setShyGuyMirrorBones(s0, (Actor**)&hugeAnimStruct.actorTables[0]->entries[s0->actorSlot]);
        break;
    default:
        gCharacterTask = 0;
        break;
    }
}

// .text:0x0001347C size:0x144
void charView_resetCamera(void) {
    Mtx44 m;
    gCharViewCamera.eye.x = 0.0f;
    gCharViewCamera.eye.y = -0.8f;
    gCharViewCamera.eye.z = 0.0f;
    gCharViewCamera.target.x = 0.0f;
    gCharViewCamera.target.y = 0.0f;
    gCharViewCamera.target.z = 10.0f;
    C_MTXFrustum(m, -0.000175f, 0.000175f, 0.00025f, -0.00025f, 0.001f, 512.0f);
    GXSetProjection(m, GX_PERSPECTIVE);
    setCullFrustum(0, UI_VIEW_BOTTOM, UI_VIEW_TOP, -320.0f, 320.0f, -512.0f, -0.001f, 1280.0f);
    gCharViewCamera.orbit = CHAR_VIEW_CAMERA_FLY;
    gCharViewCamera.forward = 0.0f;
    gCharViewCamera.pitch = 0;
    gCharViewCamera.yaw = 0;
}

// .text:0x000131E4 size:0x298
void charView_initLights(void) {
    GXColor white = {0xFF, 0xFF, 0xFF, 0xFF};
    GXColor blue = {0x00, 0x00, 0xFF, 0xFF};
    GXColor red = {0xFF, 0x00, 0x00, 0xFF};
    LITAlloc(&hugeAnimStruct.lights[0]);
    LITAlloc(&hugeAnimStruct.lights[1]);
    LITAlloc(&hugeAnimStruct.lights[2]);
    LITAlloc(&hugeAnimStruct.lights[3]);
    LITInitAttn(hugeAnimStruct.lights[0], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[0], 5.0f, -10.0f, 5.0f);
    LITInitDir(hugeAnimStruct.lights[0], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[0], white);
    LITInitDir(hugeAnimStruct.lights[0], -5.0f, 0.0f, -5.0f);
    LITInitAttn(hugeAnimStruct.lights[1], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[1], -5.0f, -10.0f, 0.0f);
    LITInitDir(hugeAnimStruct.lights[1], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[1], white);
    LITInitAttn(hugeAnimStruct.lights[2], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[2], 0.0f, -10.0f, 5.0f);
    LITInitDir(hugeAnimStruct.lights[2], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[2], white);
    LITInitAttn(hugeAnimStruct.lights[3], 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    LITInitPos(hugeAnimStruct.lights[3], 0.0f, -10.0f, -5.0f);
    LITInitDir(hugeAnimStruct.lights[3], 0.0f, 0.0f, 0.0f);
    LITInitColor(hugeAnimStruct.lights[3], white);
}

// .text:0x00012F8C size:0x258
void charView_applyAnimation(ActorObjectTable *objs, Mtx cam) {
    u16 i;
    for (i = 0; i < objs->count; i++) {
        ActorObjectEntry *o = &objs->entries[i];
        if (o->actor != NULL) {
            Actor *model;
            Mtx t;
            s32 r;
            if (o->animPending != 0) {
                ACTSetAnimation((Actor *)o->actor, o->anim, NULL, o->seqNum, 0.0f, o->blendTime);
            }
            if (o->framePending != 0) {
                setActorAnimFrame(o->actor, o->frame);
            }
            if (o->speedPending != 0) {
                ACTSetSpeed((Actor *)o->actor, o->speed);
            }
            if (o->loopAnim & 2) {
                ACTSetLoop(o->actor, (o->loopAnim & 1) != 0);
            }
            ACTSetMirrorBoneMap((void *)o->actor, o->mirrorBones);
            if (objs->entries[i].applyControl != 0) {
                applyActorControl(o);
                if (gLookAtCamera != 0) {
                    Vec v;
                    v.x = gCharViewCamera.eye.x - hugeAnimStruct.poolObjects[i].pos.x;
                    v.y = gCharViewCamera.eye.y - hugeAnimStruct.poolObjects[i].pos.y;
                    v.z = gCharViewCamera.eye.z - hugeAnimStruct.poolObjects[i].pos.z;
                    aimBoneAtTarget(0, &v);
                    CALL_80026130(0, lbl_1_data_ADC4, lbl_1_data_ADC0);
                }
                if (gDumpBones) {
                    gDumpBones = FALSE;
                    for (i = 0; i < o->actor->totalBones; i++) {
                        sBone *p = o->actor->boneArray[i];
                        OSReport("#%3d %f %f %f\n", p->boneID, p->animationCtrl.controlParams.srt.s.x, p->animationCtrl.controlParams.srt.s.y, p->animationCtrl.controlParams.srt.s.z);
                    }
                }
            }
            PSMTXTrans(t, hugeAnimStruct.poolObjects[i].pos.x, hugeAnimStruct.poolObjects[i].pos.y, hugeAnimStruct.poolObjects[i].pos.z);
            PSMTXConcat(cam, t, t);
            model = o->actor;
            r = ACTGetVisibility(0, (void *)model, t);
            model->drawFlags = (model->drawFlags & (u8)~ACT_DRAW_VISIBILITY_MASK) | r;
            objs->entries[i].animPending = FALSE;
            objs->entries[i].framePending = FALSE;
            objs->entries[i].speedPending = FALSE;
            objs->entries[i].loopAnim &= 1;
        }
    }
}

// .text:0x00012F18 size:0x74
void charView_drawModel(DbgDrawRow *s) {
    charView_drawActors(hugeAnimStruct.actorTables[0], s->mtx);
    if (gCharViewCharacterIds[gCharViewScene.characters[0]] >= 0) {
        drawActorObjectTable(gHandModels, s->mtx);
    }
}

static inline void dbgSetPlaySpeed(ActorObjectEntry *obj, f32 speed) {
    dbgSetSpeed(obj, speed);
    if (gHandTracks[0] != NULL) {
        gHandTracks[0]->speed = speed;
    }
}

static inline void dbgFeet(HugeAnimStruct *h) {
    CharacterModel *a = h->poolObjects;
    if (a != NULL) {
        VecXYZ p;
        a->footFlags = (s32)a->footFlags >> 1;
        a->footFlags = (a->footFlags & 0x1F) << 3;
        getCharacterPartPosition(0, PART_LEFT_FOOT, &p);
        if (a->pos.y - p.y < 0.3f) {
            a->footFlags |= FOOT_FLAG_1E_ON_GROUND;
        }
        getCharacterPartPosition(0, PART_RIGHT_FOOT, &p);
        if (a->pos.y - p.y < 0.3f) {
            a->footFlags |= FOOT_FLAG_22_ON_GROUND;
        }
    }
    h->objectPtrs[0]->footFlags |= FOOT_FLAG_DASHING;
}

// FLAGGED: duplicates charView_transformLights's loop on a caller-supplied base; 11C98 cannot share it without changing its own code.
static inline void dbgLights(HugeAnimStruct *h) {
    s32 i;
    for (i = 0; i < 3; i++) {
        LITXForm(h->lights[i], gCharViewScene.view);
    }
}

static inline CharacterModel *dbgUpdate(void) {
    HugeAnimStruct *h = &hugeAnimStruct;
    dbgFeet(h);
    dbgLights(h);
    return h->poolObjects;
}

// FLAGGED: guessed shape -- charView_playMotionEffect's body with the recording flag passed in; D590 keeps its own copy for its early returns.
static inline void dbgRecordFrame(BOOL on, s32 a, s32 b, f32 v) {
    if (!on || gMotionEffectMode == MOTION_EFFECT_OFF) {
        return;
    }
    if (gMotionEffectMode == MOTION_EFFECT_NEXT_LOOP) {
        if ((s32)v == 0) {
            gMotionEffectLoop += (gMotionEffectLoop != 0);
        }
        if (gMotionEffectLoop == 3) {
            gMotionEffectLoop = 0;
        }
        if (gMotionEffectLoop != 2) {
            return;
        }
    }
    runAnimEffect((CharacterModel*)a, b, gGroundTextureIndex < 0 ? 0 : gGroundTextureIndex, v);
}

// .text:0x000129D0 size:0x548
void charView_updateModels(void) {
    ActorObjectEntry *obj0;
    CharacterModel *s;
    f32 speed;
    f32 val;
    s32 k;
    s32 idx;
    s32 on;
    s = dbgUpdate();
    obj0 = &hugeAnimStruct.actorTables[0]->entries[0];
    for (k = 0; k < 1; k++) {
        CTRLSetTranslation(&obj0->control, 0.0f, 0.0f, 0.0f);
        CTRLSetRotation(&obj0->control, 57.295776f * s->rotation.x, 57.295776f * s->rotation.y, 57.295776f * s->rotation.z);
        if (gMotionPaused == 0) {
            speed = gMotionSpeed;
            dbgSetPlaySpeed(obj0, speed);
        } else {
            speed = gMotionStep;
            dbgSetPlaySpeed(obj0, speed);
        }
        if (speed) {
            on = charView_isMotionAdvancing();
            if (on) {
                val = charView_getMotionFrame(0);
                idx = gMotionCategoryBaseIds[gMotionSelection[gCharViewSlot].category] + gMotionSelection[gCharViewSlot].motion;
                dbgRecordFrame(on, (s32)s, idx, val);
            }
        }
    }
    gMotionStep = 0.0f;
    if (gMotionChangeState == MOTION_CHANGE_NONE) {
        for (k = 0; k < 4; k++) {
            if (gHandAnims[k] != NULL && gHandTracks[k] != NULL) {
                void *mdl;
                gHandTracks[k]->speed = speed;
                if (advanceMorphTrack(gHandTracks[k]) != 0 && gHandTracks[k] != NULL) {
                    gHandTracks[k]->newKeyBuffers = 3;
                }
                if (k == 0) {
                    mdl = &hugeAnimStruct.actorTables[0]->entries[0];
                } else if (k == 3) {
                    mdl = &gHandModels->entries[k];
                } else {
                    mdl = &gHandModels->entries[(k - 1)];
                }
                if (k == 0 || gLeftHanded == 0) {
                    applyMorphTrack(mdl, gHandAnims[k], gHandTracks[k], -1);
                } else if (k == 2) {
                    applyMorphTrack(mdl, gHandAnims[k - 1], gHandTracks[k], -1);
                } else {
                    applyMorphTrack(mdl, gHandAnims[k + 1], gHandTracks[k], -1);
                }
            }
        }
        if (gHandTracks[0] != NULL) {
            memcpy(&hugeAnimStruct.poolObjects[gCharViewSlot].handPose->effect.ctl, gHandTracks[0], sizeof(MorphTrackState));
        }
    }
    PSMTXCopy(gCharViewScene.view, gModelDraw[drawBufferIndex].mtx);
    addDrawCallback(7, (DrawCallbackNode *)&gModelDraw[drawBufferIndex]);
    if (gCharViewCharacterIds[gCharViewScene.characters[0]] >= 0) {
        updateActorObjectTable(gHandModels, gCharViewScene.view);
    }
    hugeAnimStruct.actorTables[0]->entries[0].applyControl = TRUE;
    charView_applyAnimation(hugeAnimStruct.actorTables[0], gCharViewScene.view);
    hugeAnimStruct.actorTables[0]->entries[0].applyControl = (gHideModel == 0) & (gCharViewSlot == 0);
    if (hugeAnimStruct.charViewTrackedBodyOn != 0) {
        startTrackedBody(&hugeAnimStruct.poolObjects[hugeAnimStruct.charViewTrackedSlot], &hugeAnimStruct.actorTables[0]->entries[hugeAnimStruct.charViewTrackedSlot], 0);
    }
    setParticleViewMtx(gCharViewCamera.view);
}

// .text:0x00012820 size:0x1B0
void charView_drawActors(ActorObjectTable *objs, Mtx cam) {
    Mtx t;
    Mtx44 proj;
    GXColor col = {0x64, 0x72, 0x6C, 0xFF};
    u16 i;
    CharacterModel *a;
    ActorObjectEntry *o;
    u8 lastLevel = 0xFF;
    C_MTXFrustum(proj, -0.000175f, 0.000175f, 0.00025f, -0.00025f, 0.001f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
    for (i = 0; i < objs->count; i++) {
        a = &hugeAnimStruct.poolObjects[i];
        o = &objs->entries[i];
        if (o->actor != NULL) {
            o->actor->drawFlags = 0xFF;
            if (objs->entries[i].applyControl != 0) {
                u8 level = a->alpha;
                if (lastLevel != level) {
                    lastLevel = level;
                    if (0xFF - level != 0) {
                        col.a = level;
                        if (level == 0) {
                            continue;
                        }
                        LITSetAmbientOverride(1, col);
                    } else {
                        col.a = 0xFF;
                        LITSetAmbientOverride(0, col);
                    }
                }
                PSMTXTrans(t, hugeAnimStruct.poolObjects[i].pos.x, hugeAnimStruct.poolObjects[i].pos.y, hugeAnimStruct.poolObjects[i].pos.z);
                PSMTXConcat(cam, t, t);
                drawActorObjectEntry(&o->actor, t);
            }
        }
    }
}

// .text:0x000126CC size:0x154
void charView_followCamera(void) {
    dbgMoveActor();
}

// .text:0x000121D4 size:0x4F8
void charView_freeCamera(CharViewCamera *p) {
    switch (p->orbit) {
    case CHAR_VIEW_CAMERA_FLY:
        charView_flyCamera(p);
        break;
    case CHAR_VIEW_CAMERA_ORBIT:
        charView_orbitCamera(p);
        break;
    }
    applyYScale14Over15(p, p);
    PSVECSubtract(&p->eye, &p->target, &p->light.direction);
    PSVECNormalize(&p->light.direction, &p->light.direction);
    updateCameraMatrices();
}

// .text:0x00011F08 size:0x2CC
void charView_flyCamera(CharViewCamera *p) {
    Vec a;
    Vec v = {0.0f, 0.0f, 100.0f};
    Mtx m1;
    Mtx m2;
    Mtx m3;
    camera_803c639c_s *cam;
    f32 c;
    f32 s;
    PadInput *pad = &g_PadInput[0];
    if (!(g_PadInput[0].hold & INPUT_TRIGGER_Z)) {
        p->pitch -= pad->substickY * 4;
        p->yaw += pad->substickX * 4;
        p->strafe = pad->stickX / -256.0f;
        p->forward = pad->stickY / 256.0f;
        p->eye.y += pad->triggerR / 1024.0f;
        p->eye.y -= pad->triggerL / 1024.0f;
    }
    a.x = (u16)p->pitch;
    a.y = (u16)p->yaw;
    a.z = 0.0f;
    PSVECScale(&a, 0.0000958738f, &a);
    PSMTXRotRad(m1, 'X', a.x);
    PSMTXRotRad(m2, 'Y', a.y);
    s = m2[0][2];
    c = m2[0][0];
    PSMTXConcat(m2, m1, m3);
    PSMTXMultVec(m3, &v, &p->target);
    p->eye.x = p->eye.x + (p->forward * s - p->strafe * c);
    p->eye.z = p->eye.z + (p->forward * c + p->strafe * s);
    p->target.x = p->target.x + p->eye.x;
    p->target.y = p->target.y + p->eye.y;
    p->target.z = p->target.z + p->eye.z;
    makeLookAtMatrix(p->view, &p->eye, &gFlyCamUp, &p->target);
    cam = getCameraByMode(0);
    memcpy(&cam->eye, &p->eye, sizeof(Vec));
    memcpy(&cam->target, &p->target, sizeof(Vec));
}

// .text:0x00011D00 size:0x208
void charView_orbitCamera(CharViewCamera *p) {
    Vec a;
    Vec v = {0.0f, 0.0f, 100.0f};
    Mtx m1;
    Mtx m2;
    Mtx m3;
    PadInput *pad = &g_PadInput[0];
    if (!(g_PadInput[0].hold & INPUT_TRIGGER_Z)) {
        p->pitch -= pad->substickY * 4;
        p->yaw += pad->substickX * 4;
        p->forward += pad->stickY / 256.0f;
        p->target.y += pad->triggerR / 1024.0f;
        p->target.y -= pad->triggerL / 1024.0f;
    }
    a.x = (u16)p->pitch;
    a.y = (u16)p->yaw;
    a.z = 0.0f;
    PSVECScale(&a, 0.0000958738f, &a);
    PSMTXRotRad(m1, 'X', a.x);
    PSMTXRotRad(m2, 'Y', a.y);
    PSMTXConcat(m1, m2, m3);
    v.z = -p->forward;
    PSMTXMultVec(m3, &v, &v);
    PSVECAdd(&v, &p->target, &p->eye);
    PSMTXMultVec(m3, &gOrbitCamUp, &v);
    makeLookAtMatrix(p->view, &p->eye, &v, &p->target);
}

// .text:0x00011C98 size:0x68
void charView_transformLights(void) {
    s32 i;
    for (i = 0; i < 3; i++) {
        LITXForm(hugeAnimStruct.lights[i], gCharViewScene.view);
    }
}

// .text:0x00011714 size:0x584
void charView_drawCaptureCube(DbgDrawRow *blob) {
    Mtx44 proj2;
    f32 scr[8][2];
    Mtx44 proj;
    s32 n;
    s32 f;
    C_MTXFrustum(proj, -0.000175f, 0.000175f, 0.00025f, -0.00025f, 0.001f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    GXLoadPosMtxImm(blob->mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetColorUpdate(GX_TRUE);
    C_MTXFrustum(proj2, -0.000175f, 0.000175f, 0.00025f, -0.00025f, 0.001f, 512.0f);
    projectPointsToScreen((camera_803c639c_s *)proj2, gCharViewScene.view, gCubeVertices, &scr[0][0], 8, 1);
    SetDisplayStateTexture(getUITextureObj(), 0, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXBegin(GX_QUADS, GX_VTXFMT0, 24);
    for (n = 0; n < 24; n++) {
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[n / 4][n % 4]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[n / 4][n % 4]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[n / 4][n % 4]].z;
        GXColor1u32(gCubeFaceColors[n / 4]);
        GXTexCoord2f32(scr[gCubeFaces[n / 4][n % 4]][0], scr[gCubeFaces[n / 4][n % 4]][1]);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetNumTexGens(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    for (f = 0; f < 6; f++) {
        GXBegin(GX_LINESTRIP, GX_VTXFMT0, 6);
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][0]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][0]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][0]].z;
        GXColor1u32(0xFFFFFFFF);
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][1]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][1]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][1]].z;
        GXColor1u32(0xFFFFFFFF);
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][2]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][2]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][2]].z;
        GXColor1u32(0xFFFFFFFF);
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][3]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][3]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][3]].z;
        GXColor1u32(0xFFFFFFFF);
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][0]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][0]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][0]].z;
        GXColor1u32(0xFFFFFFFF);
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][2]].x;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][2]].y;
        GXWGFifo.f32 = gCubeVertices[gCubeFaces[f][2]].z;
        GXColor1u32(0xFFFFFFFF);
    }
}

// .text:0x000116EC size:0x28
void charView_setTexture(void *tex) {
    SetDisplayStateTexture(tex, 0, 0);
}

// .text:0x0001125C size:0x490
void charView_drawGround(DbgDrawRow *blob) {
    Mtx44 proj;
    s32 i;
    GXColor white = {0xFF, 0xFF, 0xFF, 0xFF};
    C_MTXFrustum(proj, -0.000175f, 0.000175f, 0.00025f, -0.00025f, 0.001f, 512.0f);
    GXSetProjection(proj, GX_PERSPECTIVE);
    GXLoadPosMtxImm(blob->mtx, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetColorUpdate(GX_TRUE);
    if (gGroundTextureIndex < 0) {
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
            f32 f = i;
            GXBegin(GX_LINES, GX_VTXFMT0, 4);
            GXPosition3f32(-24.0f, 0.0f, f);
            GXColor4u8(0, 255, 0, 200);
            GXPosition3f32(24.0f, 0.0f, f);
            GXColor4u8(0, 255, 0, 200);
            GXPosition3f32(f, 0.0f, -24.0f);
            GXColor4u8(0, 255, 0, 200);
            GXPosition3f32(f, 0.0f, 24.0f);
            GXColor4u8(0, 255, 0, 200);
        }
    } else {
        SetDisplayStateTexture((TextureBody *)&gGroundTexture->records[gGroundTextureIndex], 0, 0);
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 0);
        GXSetNumTevStages(1);
        GXSetNumChans(1);
        GXSetNumTexGens(1);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        GXPosition3f32(-24.0f, 0.0f, -24.0f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(0, 0);
        GXPosition3f32(-24.0f, 0.0f, 24.0f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(0, gGroundTextureRepeat);
        GXPosition3f32(24.0f, 0.0f, 24.0f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(gGroundTextureRepeat, gGroundTextureRepeat);
        GXPosition3f32(24.0f, 0.0f, -24.0f);
        GXColor1u32(0xFFFFFFFF);
        GXTexCoord2u16(gGroundTextureRepeat, 0);
    }
}

static inline void dbgVertex(const f32 x, const f32 y, const f32 z, const u32 c) {
    GXPosition3f32(x, y, z);
    GXColor1u32(c);
}

// .text:0x00010E2C size:0x430
void charView_drawBoneAxes(Mtx m, Mtx cam, u32 c0, u32 c1, u32 c2) {
    GXCullMode cull;
    Mtx cat;
    GXGetCullMode(&cull);
    PSMTXConcat(cam, m, cat);
    GXLoadPosMtxImm(cat, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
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
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetLineWidth(7, GX_TO_ZERO);
    GXBegin(GX_LINES, GX_VTXFMT0, 22);
    dbgVertex(-0.01f, 0.0f, 0.0f, c0);
    dbgVertex(0.2f, 0.0f, 0.0f, c0);
    dbgVertex(0.0f, 0.0f, 0.01f, c0);
    dbgVertex(0.2f, 0.0f, 0.0f, c0);
    dbgVertex(0.0f, 0.0f, -0.01f, c0);
    dbgVertex(0.2f, 0.0f, 0.0f, c0);
    dbgVertex(-0.01f, 0.0f, 0.0f, c0);
    dbgVertex(0.0f, 0.0f, 0.01f, c0);
    dbgVertex(-0.01f, 0.0f, 0.0f, c0);
    dbgVertex(0.0f, 0.0f, -0.01f, c0);
    dbgVertex(0.0f, 0.0f, 0.0f, c1);
    dbgVertex(0.0f, 0.05f, 0.0f, c1);
    dbgVertex(-0.005f, 0.0f, 0.0f, c1);
    dbgVertex(0.0f, 0.05f, 0.0f, c1);
    dbgVertex(0.005f, 0.0f, 0.0f, c1);
    dbgVertex(0.0f, 0.05f, 0.0f, c1);
    dbgVertex(0.0f, 0.0f, 0.0f, c2);
    dbgVertex(0.0f, 0.0f, 0.05f, c2);
    dbgVertex(-0.005f, 0.0f, 0.0f, c2);
    dbgVertex(0.0f, 0.0f, 0.05f, c2);
    dbgVertex(0.005f, 0.0f, 0.0f, c2);
    dbgVertex(0.0f, 0.0f, 0.05f, c2);

    GXSetLineWidth(6, GX_TO_ZERO);
    GXSetCullMode(cull);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}

// .text:0x00010CEC size:0x140
void charView_drawBones(DbgDrawRow *blob) {
    if (gHideBones == 0) {
        Mtx buf;
        Mtx m;
        s32 i;
        PSMTXTrans(m, hugeAnimStruct.poolObjects[gCharViewSlot].pos.x, hugeAnimStruct.poolObjects[gCharViewSlot].pos.y, hugeAnimStruct.poolObjects[gCharViewSlot].pos.z);
        PSMTXConcat(blob->mtx, m, m);
        for (i = 0; i < hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor->totalBones; i++) {
            u32 c0, c1, c2;
            if (i != gSelectedBone) {
                c0 = 0x80008080;
                c1 = 0x80800080;
                c2 = 0x00808080;
            } else {
                u8 t = gBoneBlinkTimer++;
                if (t & 0x20) {
                    c0 = 0xFF8080FF;
                    c1 = 0x80FF80FF;
                    c2 = 0x8080FFFF;
                } else {
                    c0 = 0xFFFFFFFF;
                    c1 = 0xFFFFFFFF;
                    c2 = 0xFFFFFFFF;
                }
            }
            ACTGetBoneMtx(hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor, i, buf);
            charView_drawBoneAxes(buf, m, c0, c1, c2);
        }
    }
}

// .text:0x00010ACC size:0x220
void charView_drawDiagonalLine(Mtx m, Vec *p, s32 unused, GXColor *c, f32 size) {
    GXCullMode cull;
    GXGetCullMode(&cull);
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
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
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetLineWidth(10, GX_TO_ZERO);
    GXBegin(GX_LINES, GX_VTXFMT0, 2);
    GXPosition3f32(p->x, p->y, p->z);
    GXColor4u8(c->r, c->g, c->b, c->a);
    GXPosition3f32(p->x + size, p->y + size, p->z + size);
    GXColor4u8(c->r, c->g, c->b, c->a);
    GXSetLineWidth(6, GX_TO_ZERO);
    GXSetCullMode(cull);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}

// .text:0x00010AA4 size:0x28
void charView_setPlaySpeed(ActorObjectEntry *entry, f32 v) {
    entry->speed = v;
    entry->speedPending = TRUE;
    if (gHandTracks[0] != NULL) {
        gHandTracks[0]->speed = v;
    }
}

// .text:0x000107B8 size:0x2EC
void charView_applyMotionTask(void) {
    hugeAnimStruct.poolObjects[gCharViewSlot].isBatter = gMotionSelection[gCharViewSlot].category == MOTION_CATEGORY_BATTER;
    switch (gMotionSelection[gCharViewSlot].category) {
    case MOTION_CATEGORY_BATTER:
        hugeAnimStruct.poolObjects[gCharViewSlot].objIndex = ACTOR_SLOT_BATTER;
        break;
    case MOTION_CATEGORY_RUNNER:
        hugeAnimStruct.poolObjects[gCharViewSlot].objIndex = ACTOR_SLOT_FIRST_RUNNER;
        break;
    case MOTION_CATEGORY_FIELDER:
        hugeAnimStruct.poolObjects[gCharViewSlot].objIndex = FIELDING_POSITION_FIRST_BASE;
        break;
    case MOTION_CATEGORY_PITCHER:
        hugeAnimStruct.poolObjects[gCharViewSlot].objIndex = FIELDING_POSITION_PITCHER;
        break;
    case MOTION_CATEGORY_CATCHER:
        hugeAnimStruct.poolObjects[gCharViewSlot].objIndex = FIELDING_POSITION_CATCHER;
        break;
    default:
        hugeAnimStruct.poolObjects[gCharViewSlot].objIndex = ACTOR_SLOT_BATTER;
        break;
    }
    hugeAnimStruct.poolObjects[gCharViewSlot].animId = gMotionCategoryBaseIds[gMotionSelection[gCharViewSlot].category] + gMotionSelection[gCharViewSlot].motion;
    dbgSetAnim(&hugeAnimStruct.actorTables[0]->entries[gCharViewSlot], hugeAnimStruct.poolObjects[gCharViewSlot].banks[gMotionSelection[gCharViewSlot].category], gMotionSelection[gCharViewSlot].motion);
    charView_attachHands(gCharViewSlot, gMotionSelection[gCharViewSlot].category, gLeftHanded);
    gMotionChangeState = MOTION_CHANGE_NONE;
    charView_linkHands(&hugeAnimStruct.poolObjects[gCharViewSlot]);
    removeCurrentDrawingItem();
}

// .text:0x0001073C size:0x7C
void charView_aimAtCamera(CharacterModel *a) {
    Vec v;
    v.x = gCharViewCamera.eye.x - a->pos.x;
    v.y = gCharViewCamera.eye.y - a->pos.y;
    v.z = gCharViewCamera.eye.z - a->pos.z;
    aimBoneAtTarget(0, &v);
    CALL_80026130(0, lbl_1_data_ADC4, lbl_1_data_ADC0);
}

// .text:0x000106C4 size:0x78
void charView_lookAtPage(void) {
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_UP) {
        return;
    }
    if (b & INPUT_BUTTON_DOWN) {
        return;
    }
    if (b & INPUT_BUTTON_LEFT) {
        gLookAtCamera ^= 1;
        return;
    }
    if (b & INPUT_BUTTON_RIGHT) {
        gLookAtCamera ^= 1;
        return;
    }
    if (b & INPUT_BUTTON_A) {
        return;
    }
    if (!(b & INPUT_BUTTON_B)) {
        return;
    }
    gCharViewCursor = 0;
    gCharViewPage = CHAR_VIEW_PAGE_MAIN;
}

// .text:0x000106B4 size:0x10
void charView_clearStarTexture(void) {
    gStarTexture = 0;
}

// .text:0x000106A4 size:0x10
u32 charView_getStarTexture(void) {
    return gStarTexture;
}

// .text:0x00010670 size:0x34
void charView_startStarLoad(void) {
    DbgScene *d = (DbgScene *)insertSceneTask(charView_loadStarModel, 11);
    d->state = STAR_MODEL_LOAD_FILE;
}

// .text:0x00010560 size:0x110
void charView_loadStarModel(void) {
    switch (currentDrawingItem->state) {
    case STAR_MODEL_LOAD_FILE:
        gStarFile = ARAMTransfer(teamStarModelFileDescriptorDebug, 0, DISK_LOAD_DECOMPRESS, 0);
        currentDrawingItem->state = STAR_MODEL_WAIT_FILE;
        break;
    case STAR_MODEL_WAIT_FILE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            gStarTexture = (u32)gStarFile + *gStarFile;
            convertTextureHeader((void *)gStarTexture);
            gGroundTexture = ARAMTransfer(gGroundTextureFile, 0, DISK_LOAD_RAW, 0);
            currentDrawingItem->state = STAR_MODEL_WAIT_GROUND_TEXTURE;
        }
        break;
    case STAR_MODEL_WAIT_GROUND_TEXTURE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            convertTextureHeader(gGroundTexture);
            removeCurrentDrawingItem();
        }
        break;
    }
}

/* Rows of the effect menu. Each row opens the page of its effect, the one after
 * CHAR_VIEW_PAGE_EFFECT_MENU in CHAR_VIEW_PAGE order. */
enum EFFECT_MENU_ROW {
    EFFECT_MENU_ROW_BOUNCING_PARTICLES,
    EFFECT_MENU_ROW_FIREWORK,
    EFFECT_MENU_ROW_BURST_EFFECT,
    EFFECT_MENU_ROW_MOVING_EFFECT,
    EFFECT_MENU_ROW_FLARE_EFFECT,
    EFFECT_MENU_ROW_FIRE_EFFECT,
    EFFECT_MENU_ROW_ROTATING_PARTICLES,
    EFFECT_MENU_ROW_COUNT,
};

// .text:0x00010458 size:0x108
void charView_effectMenuPage(void) {
    if (gStarTexture == 0) {
        if (gStarFile == NULL) {
            DbgScene *d = (DbgScene *)insertSceneTask(charView_loadStarModel, 11);
            d->state = STAR_MODEL_LOAD_FILE;
        }
    } else {
        u16 b = g_PadInput[0].rep;
        if (b & INPUT_BUTTON_UP) {
            if (gCharViewCursor != 0) {
                gCharViewCursor--;
            } else {
                gCharViewCursor = EFFECT_MENU_ROW_COUNT - 1;
            }
        } else if (b & INPUT_BUTTON_DOWN) {
            gCharViewCursor++;
            if (gCharViewCursor == EFFECT_MENU_ROW_COUNT) {
                gCharViewCursor = 0;
            }
        } else if (!(b & INPUT_BUTTON_LEFT) && !(b & INPUT_BUTTON_RIGHT)) {
            if (b & INPUT_BUTTON_A) {
                gCharViewPage += gCharViewCursor + CHAR_VIEW_PAGE_BOUNCING_PARTICLES - CHAR_VIEW_PAGE_EFFECT_MENU;
                gCharViewCursor = 0;
            } else if (b & INPUT_BUTTON_B) {
                gCharViewCursor = 0;
                gCharViewPage = CHAR_VIEW_PAGE_MAIN;
            }
        }
    }
}

enum BOUNCING_ROW {
    BOUNCING_ROW_PARTICLES,
    BOUNCING_ROW_1, // does nothing
    BOUNCING_ROW_SPEED,
    BOUNCING_ROW_PITCH,
    BOUNCING_ROW_YAW,
    BOUNCING_ROW_COUNT,
};

// .text:0x00010044 size:0x414
void charView_bouncingParticlesPage(void) {
    u16 rep = g_PadInput[0].rep;
    s32 step;
    if (rep & INPUT_BUTTON_UP) {
        if (gCharViewCursor != 0) {
            gCharViewCursor--;
        } else {
            gCharViewCursor = BOUNCING_ROW_COUNT - 1;
        }
    } else if (rep & INPUT_BUTTON_DOWN) {
        gCharViewCursor++;
        if (gCharViewCursor == BOUNCING_ROW_COUNT) {
            gCharViewCursor = 0;
        }
    } else if (rep & INPUT_BUTTON_LEFT) {
        u16 held = g_PadInput[0].hold;
        if (held & INPUT_BUTTON_X) {
            step = 10;
        } else if (held & INPUT_BUTTON_Y) {
            step = 100;
        } else {
            step = 1;
        }
        switch (gCharViewCursor) {
        case BOUNCING_ROW_PARTICLES:
            gBouncingCount -= step;
            if (gBouncingCount < 0) {
                gBouncingCount = 0;
            }
            break;
        case BOUNCING_ROW_SPEED:
            gBouncingSpeed -= 0.001f * step;
            if (gBouncingSpeed < 0.001f) {
                gBouncingSpeed = 0.001f;
            }
            break;
        case BOUNCING_ROW_PITCH:
            gBouncingPitch -= step;
            if (gBouncingPitch < 1) {
                gBouncingPitch = 1;
            }
            break;
        case BOUNCING_ROW_YAW:
            gBouncingYaw = (gBouncingYaw - step) & 0xFFF;
            break;
        }
    } else if (rep & INPUT_BUTTON_RIGHT) {
        u16 held = g_PadInput[0].hold;
        if (held & INPUT_BUTTON_X) {
            step = 10;
        } else if (held & INPUT_BUTTON_Y) {
            step = 100;
        } else {
            step = 1;
        }
        switch (gCharViewCursor) {
        case BOUNCING_ROW_PARTICLES:
            gBouncingCount += step;
            if (gBouncingCount >= 0x1400) {
                gBouncingCount = 0x1400;
            }
            break;
        case BOUNCING_ROW_SPEED:
            gBouncingSpeed += 0.001f * step;
            if (gBouncingSpeed > 10.0f) {
                gBouncingSpeed = 10.0f;
            }
            break;
        case BOUNCING_ROW_PITCH:
            gBouncingPitch += step;
            if (gBouncingPitch > ANGLE4K(45)) {
                gBouncingPitch = ANGLE4K(45);
            }
            break;
        case BOUNCING_ROW_YAW:
            gBouncingYaw = (gBouncingYaw + step) & 0xFFF;
            break;
        }
    } else if (g_PadInput[0].hold & INPUT_BUTTON_A) {
        if (g_PadInput[0].trg & INPUT_BUTTON_A) {
            Mtx m1;
            Mtx m2;
            gBouncingDir.x = 0.0f;
            gBouncingDir.y = -1.0f;
            gBouncingDir.z = 0.0f;
            PSMTXRotRad(m1, 'x', 0.01745329238474369 * (360.0 * gBouncingPitch / 4096.0));
            PSMTXRotRad(m2, 'y', 0.01745329238474369 * (360.0 * gBouncingYaw / 4096.0));
            PSMTXConcat(m2, m1, m1);
            PSMTXMultVec(m1, &gBouncingDir, &gBouncingDir);
            spawnBouncingParticles(gBouncingCount, gBouncingColor, &gBouncingPos, &gBouncingDir,
                        gBouncingSpeed, gBouncingSpawnFrames, gBouncingSize, 0);
        }
    } else if (rep & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

enum FIREWORK_ROW {
    FIREWORK_ROW_SHAPE,
    FIREWORK_ROW_POS_Y,
    FIREWORK_ROW_2,
    FIREWORK_ROW_3,
    FIREWORK_ROW_4,
    FIREWORK_ROW_5,
    FIREWORK_ROW_6,
    FIREWORK_ROW_7,
    FIREWORK_ROW_COUNT,
};

// .text:0x0000FB98 size:0x4AC
void charView_fireworkPage(void) {
    u16 rep = g_PadInput[0].rep;
    s32 step;
    if (rep & INPUT_BUTTON_UP) {
        if (gCharViewCursor != 0) {
            gCharViewCursor--;
        } else {
            gCharViewCursor = FIREWORK_ROW_COUNT - 1;
        }
    } else if (rep & INPUT_BUTTON_DOWN) {
        gCharViewCursor++;
        if (gCharViewCursor == FIREWORK_ROW_COUNT) {
            gCharViewCursor = 0;
        }
    } else if (rep & INPUT_BUTTON_LEFT) {
        u16 held = g_PadInput[0].hold;
        if (held & INPUT_BUTTON_X) {
            step = 10;
        } else if (held & INPUT_BUTTON_Y) {
            step = 100;
        } else {
            step = 1;
        }
        switch (gCharViewCursor) {
        case FIREWORK_ROW_SHAPE:
            if (--gFireworkShapeIndex < 0) {
                gFireworkShapeIndex = FIREWORK_SHAPE_COUNT - 1;
            }
            break;
        case FIREWORK_ROW_POS_Y:
            gFireworkPos.y -= 0.1 * step;
            break;
        case FIREWORK_ROW_2:
            lbl_1_data_F08C -= 0.0001 * step;
            break;
        case FIREWORK_ROW_3:
            lbl_1_data_F090 -= 0.0001 * step;
            break;
        case FIREWORK_ROW_4:
            lbl_1_data_F094 -= 0.0001 * step;
            break;
        case FIREWORK_ROW_5:
            lbl_1_data_F098 -= 0.0001 * step;
            break;
        case FIREWORK_ROW_6:
            lbl_1_data_F084 -= step;
            if (lbl_1_data_F084 < 1) {
                lbl_1_data_F084 = 1;
            }
            break;
        case FIREWORK_ROW_7:
            lbl_1_data_F088 -= step;
            if (lbl_1_data_F088 < 0) {
                lbl_1_data_F088 = 0;
            }
            break;
        }
    } else if (rep & INPUT_BUTTON_RIGHT) {
        u16 held = g_PadInput[0].hold;
        if (held & INPUT_BUTTON_X) {
            step = 10;
        } else if (held & INPUT_BUTTON_Y) {
            step = 100;
        } else {
            step = 1;
        }
        switch (gCharViewCursor) {
        case FIREWORK_ROW_SHAPE:
            if (++gFireworkShapeIndex >= FIREWORK_SHAPE_COUNT) {
                gFireworkShapeIndex = 0;
            }
            break;
        case FIREWORK_ROW_POS_Y:
            gFireworkPos.y += 0.1 * step;
            break;
        case FIREWORK_ROW_2:
            lbl_1_data_F08C += 0.0001 * step;
            break;
        case FIREWORK_ROW_3:
            lbl_1_data_F090 += 0.0001 * step;
            break;
        case FIREWORK_ROW_4:
            lbl_1_data_F094 += 0.0001 * step;
            break;
        case FIREWORK_ROW_5:
            lbl_1_data_F098 += 0.0001 * step;
            break;
        case FIREWORK_ROW_6:
            lbl_1_data_F084 += step;
            break;
        case FIREWORK_ROW_7:
            lbl_1_data_F088 += step;
            if (lbl_1_data_F088 > 0xFF) {
                lbl_1_data_F088 = 0xFF;
            }
            break;
        }
    } else if (g_PadInput[0].hold & INPUT_BUTTON_A) {
        if (g_PadInput[0].trg & INPUT_BUTTON_A) {
            gFireworkColorIndex = (gFireworkColorIndex + 1) % 16;
        }
    } else if (g_PadInput[0].rep & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

// .text:0x0000F798 size:0x400
void charView_editEffectParam(s32 *vals, u8 *map, s32 n) {
    s32 small, medium, large;
    u16 held = g_PadInput[0].hold;
    u16 rep;
    u8 v;
    if (held & INPUT_BUTTON_X) {
        small = 10;
        medium = 100;
        large = 10000;
    } else if (held & INPUT_BUTTON_Y) {
        small = 20;
        medium = 10000;
        large = 1000000;
    } else {
        small = 1;
        medium = 1000;
        large = 100000;
    }
    rep = g_PadInput[0].rep;
    if (rep & INPUT_BUTTON_UP) {
        if (gCharViewCursor != 0) {
            gCharViewCursor--;
        } else {
            gCharViewCursor = n - 1;
        }
        return;
    }
    if (rep & INPUT_BUTTON_DOWN) {
        gCharViewCursor++;
        if (gCharViewCursor == n) {
            gCharViewCursor = 0;
        }
        return;
    }
    if (rep & INPUT_BUTTON_LEFT) {
        v = map[gCharViewCursor];
        switch (v) {
        case EFFECT_PARAM_TEX_INDEX:
            vals[v] = (vals[v] + 0x29) % 0x2A;
            break;
        case EFFECT_PARAM_NUM:
            vals[EFFECT_PARAM_NUM] -= small;
            if (vals[EFFECT_PARAM_NUM] < 1) {
                vals[EFFECT_PARAM_NUM] = 1;
            }
            break;
        case EFFECT_PARAM_SIZE:
        case EFFECT_PARAM_SPEED:
        case EFFECT_PARAM_SLOWDOWN:
        case EFFECT_PARAM_SCALE_UP:
        case EFFECT_PARAM_SCALE_DOWN:
        case EFFECT_PARAM_SKID_WIDTH:
            if (vals[v] - medium > 0) {
                vals[v] -= medium;
            }
            break;
        case EFFECT_PARAM_LIFE:
            vals[EFFECT_PARAM_LIFE] -= small;
            if (vals[EFFECT_PARAM_LIFE] < 1) {
                vals[EFFECT_PARAM_LIFE] = 1;
                if (vals[EFFECT_PARAM_LIFE_TURN] > vals[EFFECT_PARAM_LIFE]) {
                    vals[EFFECT_PARAM_LIFE_TURN] = vals[EFFECT_PARAM_LIFE];
                }
            }
            break;
        case EFFECT_PARAM_LIFE_TURN:
        case EFFECT_PARAM_MAX_ALPHA:
        case EFFECT_PARAM_SKID_ALPHA:
        case EFFECT_PARAM_SKID_LIFE:
            vals[v] -= small;
            if (vals[map[gCharViewCursor]] < 0) {
                vals[map[gCharViewCursor]] = 0;
            }
            break;
        case EFFECT_PARAM_ADDITIVE:
            vals[v] ^= 1;
            break;
        case EFFECT_PARAM_SP_ANGLE:
        case EFFECT_PARAM_H_ANG_MAX:
            vals[v] -= large;
            if (vals[map[gCharViewCursor]] < 0) {
                vals[map[gCharViewCursor]] = 0;
            }
            break;
        case EFFECT_PARAM_VELOCITY:
        case EFFECT_PARAM_ACCELERATION:
            vals[v] -= medium;
            break;
        case EFFECT_PARAM_V_ANG_MIN:
        case EFFECT_PARAM_V_ANG_MAX:
            vals[v] -= large;
            // BUG: no break, so lowering either angle also darkens the colour
        case EFFECT_PARAM_COLOR: {
            s32 c = (vals[EFFECT_PARAM_COLOR] >> 8) & 0xFF;
            c -= small;
            if (c < 0) {
                c = 0;
            }
            vals[EFFECT_PARAM_COLOR] = c * 0x1010100;
            break;
        }
        }
    } else if (rep & INPUT_BUTTON_RIGHT) {
        v = map[gCharViewCursor];
        switch (v) {
        case EFFECT_PARAM_TEX_INDEX:
            vals[v] = (vals[v] + 1) % 0x2A;
            break;
        case EFFECT_PARAM_NUM:
            vals[EFFECT_PARAM_NUM] += small;
            break;
        case EFFECT_PARAM_SIZE:
        case EFFECT_PARAM_SPEED:
        case EFFECT_PARAM_SLOWDOWN:
        case EFFECT_PARAM_SCALE_UP:
        case EFFECT_PARAM_SCALE_DOWN:
        case EFFECT_PARAM_SKID_WIDTH:
            vals[v] += medium;
            break;
        case EFFECT_PARAM_LIFE:
            vals[EFFECT_PARAM_LIFE] += small;
            break;
        case EFFECT_PARAM_LIFE_TURN:
            vals[EFFECT_PARAM_LIFE_TURN] += small;
            if (vals[EFFECT_PARAM_LIFE_TURN] > vals[EFFECT_PARAM_LIFE]) {
                vals[EFFECT_PARAM_LIFE_TURN] = vals[EFFECT_PARAM_LIFE];
            }
            break;
        case EFFECT_PARAM_MAX_ALPHA:
        case EFFECT_PARAM_SKID_ALPHA:
            vals[v] += small;
            if (vals[map[gCharViewCursor]] > 0xFF) {
                vals[map[gCharViewCursor]] = 0xFF;
            }
            break;
        case EFFECT_PARAM_SKID_LIFE:
            vals[v] += small;
            break;
        case EFFECT_PARAM_ADDITIVE:
            vals[v] ^= 1;
            break;
        case EFFECT_PARAM_SP_ANGLE:
        case EFFECT_PARAM_H_ANG_MAX:
            vals[v] += large;
            break;
        case EFFECT_PARAM_VELOCITY:
        case EFFECT_PARAM_ACCELERATION:
            vals[v] += medium;
            break;
        case EFFECT_PARAM_V_ANG_MIN:
        case EFFECT_PARAM_V_ANG_MAX:
            vals[v] += large;
            break;
        case EFFECT_PARAM_COLOR: {
            s32 c = (vals[EFFECT_PARAM_COLOR] >> 8) & 0xFF;
            c += small;
            if (c > 0xFF) {
                c = 0xFF;
            }
            vals[EFFECT_PARAM_COLOR] = c * 0x1010100;
            break;
        }
        }
    }
}

// .text:0x0000F6E4 size:0xB4
void charView_burstEffectPage(void) {
    s32 *p = gBurstEffectParams;
    Vec v = {0.0f, 0.0f, 10.0f};
    charView_editEffectParam(p, gEffectParamMap, 12);
    if (g_PadInput[0].rep & INPUT_BUTTON_A) {
        p[0] = gStarTexture;
        spawnParticleRing(&v, (ParticleBurstParams *)p);
    } else if (g_PadInput[0].rep & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

static struct {
    u8 map[16];
    const char *names[3];
} gFireParamMap = {
    {EFFECT_PARAM_TEX_INDEX, EFFECT_PARAM_NUM, EFFECT_PARAM_SIZE, EFFECT_PARAM_SPEED,
     EFFECT_PARAM_SLOWDOWN, EFFECT_PARAM_LIFE, EFFECT_PARAM_LIFE_TURN, EFFECT_PARAM_SCALE_UP,
     EFFECT_PARAM_SCALE_DOWN, EFFECT_PARAM_ADDITIVE, EFFECT_PARAM_MAX_ALPHA, EFFECT_PARAM_SP_ANGLE,
     EFFECT_PARAM_H_ANG_MAX, EFFECT_PARAM_V_ANG_MIN, EFFECT_PARAM_V_ANG_MAX, EFFECT_PARAM_COLOR},
    {"Fire", "Sub Fire", "Smoke"},
};

static RotatingParticleParams gRotatingParticleParams = {
    NULL, 25, 100, {40, 60}, {18000, 20000}, {-2000000, 2000000}, {80000, 100000}, 200,
    0xFFFFFFFF, 0, 0, TRUE, {0, 0}, {0, 0}, FALSE,
};

static MotionSet gMotionSetRows[6] = {
    {"TEST", {
        {1, 0x37, MOTION_CATEGORY_BATTER, 27, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
    }},
    {"TEST", {
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x08, MOTION_CATEGORY_BATTER, 2, MOTION_SET_FULL_LENGTH},
        {1, 0x09, MOTION_CATEGORY_BATTER, 5, MOTION_SET_FULL_LENGTH},
        {1, 0x15, MOTION_CATEGORY_BATTER, 3, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
    }},
    {"TEST", {
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 1, MOTION_SET_FULL_LENGTH},
        {1, 0x28, MOTION_CATEGORY_BATTER, 10, MOTION_SET_FULL_LENGTH},
        {1, 0x09, MOTION_CATEGORY_BATTER, 8, MOTION_SET_FULL_LENGTH},
        {1, 0x11, MOTION_CATEGORY_BATTER, 9, MOTION_SET_FULL_LENGTH},
        {1, 0x0A, MOTION_CATEGORY_BATTER, 4, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
    }},
    {"TEST", {
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x05, MOTION_CATEGORY_BATTER, 11, MOTION_SET_FULL_LENGTH},
        {1, 0x28, MOTION_CATEGORY_BATTER, 12, MOTION_SET_FULL_LENGTH},
        {1, 0x0F, MOTION_CATEGORY_BATTER, 13, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
    }},
    {"TEST", {
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
        {1, 0x1A, MOTION_CATEGORY_BATTER, 7, MOTION_SET_FULL_LENGTH},
        {1, 0x1E, MOTION_CATEGORY_BATTER, 0, MOTION_SET_FULL_LENGTH},
    }},
    {""},
};

static MotionSetList gMotionSetList = {0, 0, gMotionSetRows};

// .text:0x0000F50C size:0x1D8
void charView_movingEffectTask(void) {
    MovingEffectTask *s = (MovingEffectTask *)currentDrawingItem;
    CharacterModel *a = &hugeAnimStruct.poolObjects[gCharViewSlot];
    Vec p;
    if (a != NULL) {
        a->pos.x = s->pos.x;
        a->pos.y = s->pos.y;
        a->pos.z = s->pos.z;
    }
    spawnParticleBurst(&s->pos, &s->vel, (ParticleBurstParams *)gMovingEffectParams, 5);
    if (s->first != 0) {
        s->first = FALSE;
        if (s->atFeet != 0) {
            getCharacterPartPosition(0, PART_LEFT_FOOT, (VecXYZ *)&p);
            p.y = 0.0f;
            spawnSkidMark(&p, s->effectId, (SkidMarkParams *)gFootEffectParams[0]);
            getCharacterPartPosition(0, PART_RIGHT_FOOT, (VecXYZ *)&p);
            p.y = 0.0f;
            spawnSkidMark(&p, s->effectId + 1, (SkidMarkParams *)gFootEffectParams[0]);
        } else {
            spawnSkidMark(&s->pos, s->effectId, (SkidMarkParams *)gFootEffectParams[0]);
        }
    } else {
        if (s->atFeet != 0) {
            getCharacterPartPosition(0, PART_LEFT_FOOT, (VecXYZ *)&p);
            p.y = 0.0f;
            extendSkidMark(&p, s->effectId);
            getCharacterPartPosition(0, PART_RIGHT_FOOT, (VecXYZ *)&p);
            p.y = 0.0f;
            extendSkidMark(&p, s->effectId + 1);
        } else {
            extendSkidMark(&s->pos, s->effectId);
        }
    }
    PSVECAdd(&s->vel, &s->acc, &s->vel);
    PSVECAdd(&s->vel, &s->pos, &s->pos);
    s->framesLeft--;
    if (s->framesLeft == 0) {
        removeCurrentDrawingItem();
    }
}

// .text:0x0000F37C size:0x190
void charView_movingEffectPage(void) {
    charView_editEffectParam(gMovingEffectParams, gEffectParamMap, 18);
    if (g_PadInput[0].rep & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        MovingEffectTask *d;
        u32 v = gStarTexture;
        gMovingEffectParams[0] = v;
        gFootEffectParams[0][0] = v;
        gFootEffectParams[0][1] = 5;
        d = (MovingEffectTask *)insertSceneTask(charView_movingEffectTask, (u16)(currentDrawingItem->priority + 1));
        d->pos.y = 0.0f;
        d->pos.x = 0.0f;
        d->pos.z = 10.0f;
        d->vel.x = 0.0f;
        d->vel.y = 0.0f;
        d->vel.z = (s32)gMovingEffectParams[EFFECT_PARAM_VELOCITY] / 100000.0f;
        d->acc.x = 0.0f;
        d->acc.y = 0.0f;
        d->acc.z = (s32)gMovingEffectParams[EFFECT_PARAM_ACCELERATION] / 100000.0f;
        d->framesLeft = 0x20;
        d->first = TRUE;
        d->effectId = gMovingEffectId;
        gMovingEffectId += 2;
        d->atFeet = (g_PadInput[0].rep & INPUT_BUTTON_START) != 0;
    } else if (g_PadInput[0].rep & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

// .text:0x0000F2F8 size:0x84
void charView_flareEffectPage(void) {
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_A) {
        flareBurstParams.texture = (void *)gStarTexture;
        spawnFlareBurstAtBone(gFlareEffectPartIds[0], 0, -1, &flareBurstParams);
    } else if (b & INPUT_BUTTON_B) {
        flareBurstParams.texture = NULL;
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

// .text:0x0000F1D8 size:0x120
void charView_fireEffectTask(void) {
    FireEffectTask *s = (FireEffectTask *)currentDrawingItem;
    CharacterModel *a = hugeAnimStruct.objectPtrs[gCharViewSlot];
    Vec p;
    Control ctl;
    Mtx m;
    Vec v;
    getCharacterPartPosition(0, s->partId, (VecXYZ *)&p);
    ctl.type = 0;
    CTRLSetRotation(&ctl, a->rotation.x, a->rotation.y, a->rotation.z);
    CTRLBuildMatrix(&ctl, m);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 1.0f;
    PSMTXMultVec(m, &v, &v);
    spawnParticleBurst(&p, &v, (ParticleBurstParams *)gFirePresets[0], 5);
    spawnParticleBurst(&p, &v, (ParticleBurstParams *)gFirePresets[1], 5);
    spawnParticleBurst(&p, &v, (ParticleBurstParams *)gFirePresets[2], 5);
    if (--s->framesLeft == 0) {
        removeCurrentDrawingItem();
    }
}

// .text:0x0000F0D0 size:0x108
void charView_fireEffectPage(void) {
    charView_editEffectParam(gFirePresets[gFirePresetIndex], gFireParamMap.map, 16);
    if (g_PadInput[0].rep & INPUT_BUTTON_START) {
        gFirePresetIndex = (gFirePresetIndex + 1) % FIRE_PRESET_COUNT;
    } else if (g_PadInput[0].hold & INPUT_BUTTON_A) {
        if (g_PadInput[0].trg & INPUT_BUTTON_A) {
            u32 v = gStarTexture;
            FireEffectTask *d;
            gFirePresets[2][0] = v;
            gFirePresets[1][0] = v;
            gFirePresets[0][0] = v;
            d = (FireEffectTask *)insertSceneTask(charView_fireEffectTask, 0);
            d->framesLeft = 0xF0;
            d->partId = 4;
        }
    } else if (g_PadInput[0].rep & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

// .text:0x0000F040 size:0x90
void charView_rotatingParticlesPage(void) {
    Vec v = {0.0f, -5.0f, 0.0f};
    u16 b = g_PadInput[0].rep;
    if (b & INPUT_BUTTON_A) {
        gRotatingParticleParams.texture = (void *)gStarTexture;
        spawnRotatingParticles(&v, NULL, &gRotatingParticleParams);
    } else if (b & INPUT_BUTTON_B) {
        gCharViewCursor = 0;
        gCharViewPage = CHAR_VIEW_PAGE_EFFECT_MENU;
    }
}

static const char *gMotionEffectModeNames[3] = {"OFF", "ON", "NEXT LOOP"};

static u16 gExtraHandParts[8] = {
    0x0014, 0x001A, 0x003C, 0x003D, 0x003C, 0x003D, 0x004A, 0x004B,
};

static DbgDrawRow gRodDraw[2] = {
    {0, charView_drawRod},
    {0, charView_drawRod},
};

static f32 gRodDrag = 0.5f;

static u16 gRodPartLeftHanded = 0x14;

static u16 gRodPartRightHanded = 0x1A;

static f32 gRodVectorScale = 1.0f;
static u32 gSpotlightShade = 0x80;
static f32 gSpotlightFarPlane = 16777216.0f;
static f32 gSpotlightDepth = 16777215.0f;
static u32 gSpotlightColors[2] = {0xFFFF00C0, 0xFFFF0000};

// .text:0x0000ECF8 size:0x348
void charView_attachHands(s32 idx, s32 kind, s32 flag) {
    s32 a, b;
    u16 fa, fb;
    s32 i;
    /* The casts of actorTables[0] below change the register allocation. */
    if (gHasHandFiles[gCharViewScene.characters[idx]] != 0) {
        fa = hugeAnimStruct.poolObjects[idx].partBones[PART_LEFT_HAND];
        fb = hugeAnimStruct.poolObjects[idx].partBones[PART_RIGHT_HAND];
        switch (kind) {
        case MOTION_CATEGORY_BATTER:
        case MOTION_CATEGORY_RUNNER:
        case MOTION_CATEGORY_EVENT:
        case MOTION_CATEGORY_OTHER:
            a = 1;
            b = 2;
            break;
        default:
            if (flag != 0) {
                a = 1;
                b = 4;
            } else {
                a = 3;
                b = 2;
            }
            break;
        }
        {
            for (i = 0; i < gHandModels->entries[a - 1].actor->totalBones; i++) {
                if (gHandModels->entries[a - 1].actor->boneArray[i]->dispObj != NULL) {
                    ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[idx].actor, fa, gHandModels->entries[a - 1].actor, i);
                    break;
                }
            }
        }
        {
            for (i = 0; i < gHandModels->entries[b - 1].actor->totalBones; i++) {
                if (gHandModels->entries[b - 1].actor->boneArray[i]->dispObj != NULL) {
                    ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[idx].actor, fb, gHandModels->entries[b - 1].actor, i);
                    break;
                }
            }
        }
        charView_linkHands(&hugeAnimStruct.poolObjects[gCharViewSlot]);
    }
}

// .text:0x0000EA20 size:0x2D8
void charView_trackedBodyPage(void) {
    switch (gTrackedBodyPageState) {
    case TRACKED_BODY_SETUP: {
        s32 anim;
        s32 frame;
        s32 i;
        gMotionPaused = 1;
        gMotionStep = 0.0f;
        dbgSetFrame(&hugeAnimStruct.actorTables[0]->entries[gCharViewSlot], 0.0f);
        gTrackedBodyPageState = TRACKED_BODY_CHOOSE_FRAME;
        gMotionLength = 0;
        anim = gMotionSelection[gCharViewSlot].category;
        frame = gMotionSelection[gCharViewSlot].motion;
        for (i = 0; i < dbgGetMotion(anim, frame)->totalTracks; i++) {
            f32 f = dbgGetMotion(anim, frame)->trackArray[i].animTime;
            if ((f32)gMotionLength < f) {
                gMotionLength = (s32)f;
            }
        }
        break;
    }
    case TRACKED_BODY_CHOOSE_FRAME:
        if (g_PadInput[0].trg & INPUT_BUTTON_B) {
            gTrackedBodyPageState = TRACKED_BODY_SETUP;
            gCharViewPage = CHAR_VIEW_PAGE_MAIN;
        } else if (g_PadInput[0].rep & INPUT_BUTTON_LEFT) {
            gTrackedBodyStartFrame--;
            if (gTrackedBodyStartFrame < 0) {
                gTrackedBodyStartFrame = gMotionLength - 2;
            }
        } else if (g_PadInput[0].rep & INPUT_BUTTON_RIGHT) {
            gTrackedBodyStartFrame++;
            if (gTrackedBodyStartFrame > gMotionLength - 2) {
                gTrackedBodyStartFrame = 0;
            }
        } else if (g_PadInput[0].rep & INPUT_BUTTON_A) {
            gMotionPaused = 0;
            trackedBodyStop();
            hugeAnimStruct.charViewTrackedSlot = gCharViewSlot;
            hugeAnimStruct.objectPtrs[gCharViewSlot] = &hugeAnimStruct.poolObjects[gCharViewSlot];
            gTrackedBodyPageState = TRACKED_BODY_PLAYING;
        }
        break;
    default:
        if (gTrackedBodyPageState - TRACKED_BODY_PLAYING == gTrackedBodyStartFrame * 2) {
            hugeAnimStruct.charViewTrackedBodyOn = 1;
        }
        gTrackedBodyPageState++;
        if (g_PadInput[0].trg & INPUT_BUTTON_B) {
            gTrackedBodyPageState = TRACKED_BODY_SETUP;
            hugeAnimStruct.charViewTrackedBodyOn = 0;
        } else if (g_PadInput[0].trg & INPUT_BUTTON_A) {
            dbgSetFrame(&hugeAnimStruct.actorTables[0]->entries[gCharViewSlot], 0.0f);
            trackedBodyStop();
            hugeAnimStruct.charViewTrackedSlot = gCharViewSlot;
            hugeAnimStruct.objectPtrs[gCharViewSlot] = &hugeAnimStruct.poolObjects[gCharViewSlot];
            gTrackedBodyPageState = TRACKED_BODY_PLAYING;
        }
        break;
    }
}

// .text:0x0000E9F8 size:0x28
void fn_1_E9F8(Actor *m, s32 start, s32 count) {
    s32 i;
    for (i = 0; i < count; i++) {
        start++;
        if (start == m->totalBones) {
            start = 0;
        }
    }
}

// .text:0x0000E8D4 size:0x124
void charView_initMotionSets(void) {
    charView_applyMotionSet(0);
    while ((s8)gMotionSetList.sets[gMotionSetList.count].name[0] != 0) {
        gMotionSetList.count++;
    }
}

/* CharViewTask.phase of a sequence playing task (charView_startSequence). A loader task
 * stores its step index in the same field. */
enum SEQUENCE_START_PHASE {
    SEQUENCE_START_FIND_STEP,
    SEQUENCE_START_WAIT_LOAD,
};

enum SEQUENCE_ROW {
    SEQUENCE_ROW_SET = MOTION_SEQUENCE_STEPS, // the rows before it are the steps
    SEQUENCE_ROW_LOAD,
    SEQUENCE_ROW_PLAY,
    SEQUENCE_ROW_COUNT,
};

enum SEQUENCE_COLUMN {
    SEQUENCE_COLUMN_END_FRAME,
    SEQUENCE_COLUMN_CATEGORY,
    SEQUENCE_COLUMN_MOTION,
    SEQUENCE_COLUMN_KEEP_FRAME,
    SEQUENCE_COLUMN_COUNT,
};

// .text:0x0000E098 size:0x83C
void charView_sequencePage(void) {
    s32 i;
    for (i = 0; i < SEQUENCE_ROW_COUNT; i++) {
        switch (i) {
        case SEQUENCE_ROW_SET:
            if (i == gSequenceRow) {
                s16 prev = gMotionSetList.sel;
                u16 rep = g_PadInput[0].rep;
                if (rep & INPUT_BUTTON_LEFT) {
                    if (prev == 0) {
                        gMotionSetList.sel = gMotionSetList.count;
                    }
                    gMotionSetList.sel--;
                } else if (rep & INPUT_BUTTON_RIGHT) {
                    gMotionSetList.sel = prev + 1;
                    if (gMotionSetList.sel == gMotionSetList.count) {
                        gMotionSetList.sel = 0;
                    }
                }
                if (prev != gMotionSetList.sel) {
                    charView_applyMotionSet(gMotionSetList.sel);
                }
            }
            break;
        case SEQUENCE_ROW_LOAD:
            if (i == gSequenceRow) {
                if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                    CharViewTask *s = (CharViewTask *)currentDrawingItem;
                    s->func = charView_startSequence;
                    s->phase = SEQUENCE_START_FIND_STEP;
                    s->step = MOTION_SEQUENCE_STEPS;
                }
            }
            break;
        case SEQUENCE_ROW_PLAY:
            if (i == gSequenceRow) {
                if (g_PadInput[0].trg & INPUT_BUTTON_A) {
                    CharViewTask *s = (CharViewTask *)currentDrawingItem;
                    s32 k;
                    currentDrawingItem->func = charView_startSequence;
                    s->step = 0;
                    gMotionSelection[gCharViewSlot].category = gMotionSequence[(s8)s->step].category;
                    gMotionSelection[gCharViewSlot].motion = gMotionSequence[(s8)s->step].motion;
                    dbgSetAnim(&hugeAnimStruct.actorTables[0]->entries[gCharViewSlot], hugeAnimStruct.poolObjects[gCharViewSlot].banks[gMotionSelection[gCharViewSlot].category], gMotionSelection[gCharViewSlot].motion);
                    k = HAND_TRACK_COUNT;
                    while (k-- != 0) {
                        if (TRACK_IN_USE(&gSequenceHandTracks[(s8)s->step][k])) {
                            gHandTracks[k] = &gSequenceHandTracks[(s8)s->step][i]; // BUG: i is 10 here, k is meant
                            gHandTracks[k]->time = 0.0f;
                        } else {
                            gHandTracks[k] = NULL;
                        }
                    }
                    charView_linkHands(&hugeAnimStruct.poolObjects[gCharViewSlot]);
                }
            }
            break;
        default: {
            u16 rep;
            s32 row;
            s32 m;
            ANIMBank *tbl;
            ANIMSequences *p;
            if (gMotionSequence[i].category >= 0) {
                tbl = hugeAnimStruct.poolObjects[gCharViewSlot].banks[gMotionSequence[i].category];
                p = &tbl->animSequences[gMotionSequence[i].motion];
            } else {
                tbl = NULL;
                p = NULL;
            }
            rep = g_PadInput[0].rep;
            row = gSequenceRow;
            for (m = 0; m < SEQUENCE_COLUMN_COUNT; m++) {
                u32 act;
                if (i != row || m != gSequenceColumn) {
                    act = ROW_COLOR_NORMAL;
                } else if (g_PadInput[0].hold & INPUT_BUTTON_A) {
                    act = ROW_COLOR_EDIT;
                } else {
                    act = ROW_COLOR_SELECTED;
                }
                switch (m) {
                case SEQUENCE_COLUMN_END_FRAME:
                    if ((u16)act == ROW_COLOR_EDIT && tbl != NULL) {
                        if (rep & INPUT_BUTTON_LEFT) {
                            if (gMotionSequence[i].endFrame >= 0) {
                                gMotionSequence[i].endFrame--;
                            }
                        } else if (rep & INPUT_BUTTON_RIGHT) {
                            if (gMotionSequence[i].endFrame < (s16)(s32)p->trackArray->animTime) {
                                gMotionSequence[i].endFrame++;
                            }
                        }
                    }
                    break;
                case SEQUENCE_COLUMN_CATEGORY:
                    if ((u16)act == ROW_COLOR_EDIT) {
                        s16 c = gMotionSequence[i].category;
                        if (rep & INPUT_BUTTON_LEFT) {
                            if (c >= 0) {
                                gMotionSequence[i].category = c - 1;
                            }
                        } else if (rep & INPUT_BUTTON_RIGHT) {
                            if (c < MOTION_CATEGORY_COUNT - 1) {
                                gMotionSequence[i].category = c + 1;
                            }
                        }
                        if (c != gMotionSequence[i].category) {
                            gMotionSequence[i].motion = 0;
                        }
                    }
                    break;
                case SEQUENCE_COLUMN_MOTION:
                    if ((u16)act == ROW_COLOR_EDIT && tbl != NULL) {
                        if (rep & INPUT_BUTTON_LEFT) {
                            if (gMotionSequence[i].motion > 0) {
                                gMotionSequence[i].motion--;
                            }
                        } else if (rep & INPUT_BUTTON_RIGHT) {
                            if (gMotionSequence[i].motion < tbl->numSequences - 1) {
                                gMotionSequence[i].motion++;
                            }
                        }
                    }
                    break;
                case SEQUENCE_COLUMN_KEEP_FRAME:
                    if ((u16)act == ROW_COLOR_EDIT && tbl != NULL && (rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT))) {
                        gMotionSequence[i].keepFrame = gMotionSequence[i].keepFrame == 0;
                    }
                    break;
                }
            }
            break;
        }
        }
    }
    if (!(g_PadInput[0].hold & INPUT_BUTTON_A)) {
        u16 rep = g_PadInput[0].rep;
        if (rep & INPUT_BUTTON_UP) {
            if (gSequenceRow == 0) {
                gSequenceRow = SEQUENCE_ROW_COUNT;
            }
            gSequenceRow--;
        } else if (rep & INPUT_BUTTON_DOWN) {
            gSequenceRow++;
            if (gSequenceRow == SEQUENCE_ROW_COUNT) {
                gSequenceRow = 0;
            }
        } else if (rep & INPUT_BUTTON_LEFT) {
            if (gSequenceColumn == 0) {
                gSequenceColumn = SEQUENCE_COLUMN_COUNT;
            }
            gSequenceColumn--;
        } else if (rep & INPUT_BUTTON_RIGHT) {
            gSequenceColumn++;
            if (gSequenceColumn == SEQUENCE_COLUMN_COUNT) {
                gSequenceColumn = 0;
            }
        } else if (rep & INPUT_BUTTON_B) {
            gCharViewPage = CHAR_VIEW_PAGE_MAIN;
        }
    }
}

/* States of charView_loadSequenceMotion. */
enum SEQUENCE_LOAD_STATE {
    SEQUENCE_LOAD_START_MOTION,
    SEQUENCE_LOAD_WAIT_MOTION,
};

// .text:0x0000DF14 size:0x184
void charView_loadSequenceMotion(void) {
    CharViewTask *s = (CharViewTask *)currentDrawingItem;
    s32 row = s->phase;
    switch (s->state) {
    case SEQUENCE_LOAD_START_MOTION:
        gMotionSelection[gCharViewSlot].category = gMotionSequence[row].category;
        gMotionSelection[gCharViewSlot].motion = gMotionSequence[row].motion;
        insertSceneTask(charView_applyMotionTask, 0xFF);
        gMotionChangeState = MOTION_CHANGE_STARTED;
        currentDrawingItem->state++;
        break;
    case SEQUENCE_LOAD_WAIT_MOTION:
        if (gMotionChangeState == MOTION_CHANGE_NONE) {
            s32 k = HAND_TRACK_COUNT;
            while (k-- != 0) {
                if (gHandTracks[k] != NULL) {
                    memcpy(&gSequenceHandTracks[row][k], gHandTracks[k], sizeof(MorphTrackState));
                    gSequenceHandTracks[row][k].track.keys = gSequenceHandKeys[row][k];
                    memcpy(gSequenceHandKeys[row][k], gHandTracks[k]->track.keys,
                           gHandTracks[k]->track.keyCount * sizeof(MorphKey));
                } else {
                    memset(&gSequenceHandTracks[row][k], 0, sizeof(MorphTrackState));
                }
            }
            currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
            removeCurrentDrawingItem();
        }
        break;
    }
}

// .text:0x0000DE1C size:0xF8
void charView_startSequence(void) {
    CharViewTask *s = (CharViewTask *)currentDrawingItem;
    switch (s->phase) {
    case SEQUENCE_START_FIND_STEP:
        if ((s8)s->step == 0) {
            s->func = charView_playSequence;
        } else {
            while ((s8)s->step-- != 0) {
                if (gMotionSequence[(s8)s->step].category >= 0) {
                    CharViewTask *d = (CharViewTask *)insertSceneTask(charView_loadSequenceMotion, (u16)(currentDrawingItem->priority + 1));
                    d->state = SEQUENCE_LOAD_START_MOTION;
                    d->phase = s->step;
                    s->state = 0;
                    s->phase++;
                    break;
                }
            }
        }
        break;
    case SEQUENCE_START_WAIT_LOAD:
        if (s->state != 0) {
            s->phase = SEQUENCE_START_FIND_STEP;
        }
        break;
    }
    charView_drawSequence();
}

// .text:0x0000D9B8 size:0x464
void charView_playSequence(void) {
    s32 k;
    Actor *m = hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor;
    CharViewTask *s = (CharViewTask *)currentDrawingItem;
    u16 n = m->totalBones;
    s32 i;
    s32 fr;
    s16 f4;
    for (i = 0; i < n; i++) {
        struct ANIMPipe *d = m->boneArray[i]->animPipe;
        if (d != NULL && d->currentTrack != NULL) {
            break;
        }
    }
    if (i < n) {
        fr = (s32)m->boneArray[i]->animPipe->time;
    }
    f4 = gMotionSequence[(s8)s->step].endFrame;
    if ((f4 < 0 && (g_PadInput[0].trg & INPUT_BUTTON_A)) || (f4 >= 0 && fr >= f4)) {
        f32 f2;
        do {
            s->step++;
            if (s->step == MOTION_SEQUENCE_STEPS) {
                s->step = 0;
            }
        } while (gMotionSequence[(s8)s->step].category < 0);
        gMotionSelection[gCharViewSlot].category = gMotionSequence[(s8)s->step].category;
        gMotionSelection[gCharViewSlot].motion = gMotionSequence[(s8)s->step].motion;
        dbgSetAnim(&hugeAnimStruct.actorTables[0]->entries[gCharViewSlot], hugeAnimStruct.poolObjects[gCharViewSlot].banks[gMotionSelection[gCharViewSlot].category], gMotionSelection[gCharViewSlot].motion);
        k = HAND_TRACK_COUNT;
        f2 = gHandTracks[0]->time;
        while (k-- != 0) {
            MorphTrackState *p = &gSequenceHandTracks[(s8)s->step][k];
            if (TRACK_IN_USE(p)) {
                u16 h = gHandTracks[0]->keyIndex;
                gHandTracks[k] = p;
                if (gMotionSequence[(s8)s->step].keepFrame != 0 && (f32)gHandTracks[k]->track.duration < f2) {
                    gHandTracks[k]->time = f2;
                    gHandTracks[k]->keyIndex = h;
                } else {
                    gHandTracks[k]->time = 0.0f;
                    gHandTracks[k]->keyIndex = 0;
                }
            } else {
                gHandTracks[k] = NULL;
            }
        }
        charView_linkHands(&hugeAnimStruct.poolObjects[gCharViewSlot]);
    }
    if (g_PadInput[0].rep & INPUT_BUTTON_B) {
        currentDrawingItem->func = charView_update;
    }
    charView_drawSequence();
}

// .text:0x0000D8A0 size:0x118
void charView_drawSequence(void) {
    charView_setNearProjection();
    charView_updateCamera();
    PSMTXCopy(gCharViewCamera.view, gCharViewScene.view);
    addDrawCallback(7, (DrawCallbackNode *)&gGroundDraw[drawBufferIndex]);
    if (gShowSpotlight != 0) {
        addDrawCallback(7, (DrawCallbackNode *)&gSpotlightDraw[drawBufferIndex]);
    }
    addDrawCallback(7, (DrawCallbackNode *)&gBoneDraw[drawBufferIndex]);
    charView_updateModels();
}

// .text:0x0000D7A4 size:0xFC
void charView_applyMotionSet(s32 row) {
    u8 idx = gCharViewSlot;
    MotionSet *r = &gMotionSetList.sets[row];
    ANIMBank *tb;
    s32 i;
    i = MOTION_SEQUENCE_STEPS;
    while (i-- != 0) {
        MotionSetStep *s = &r->steps[i];
        MotionSequenceStep *e = &gMotionSequence[i];
        if ((s8)s->used != 0) {
            s16 a = s->category;
            s16 b;
            e->category = a;
            tb = hugeAnimStruct.poolObjects[idx].banks[a];
            b = s->motion;
            e->motion = b;
            e->keepFrame = (s8)s->keepFrame;
            if (s->endFrame == MOTION_SET_FULL_LENGTH) {
                if (tb != NULL) {
                    e->endFrame = tb->animSequences[b].trackArray->animTime;
                } else {
                    e->endFrame = 0;
                }
            } else {
                e->endFrame = s->endFrame;
            }
        } else {
            e->category = -1;
            e->keepFrame = 0;
            e->endFrame = 0;
        }
    }
}

// .text:0x0000D71C size:0x88
f32 charView_getMotionFrame(s32 idx) {
    s32 i;
    Actor *m = hugeAnimStruct.actorTables[0]->entries[idx].actor;
    u16 n = m->totalBones;
    for (i = 0; i < n; i++) {
        struct ANIMPipe *d = m->boneArray[i]->animPipe;
        if (d != NULL && d->currentTrack != NULL) {
            break;
        }
    }
    if (i < n) {
        return m->boneArray[i]->animPipe->time;
    }
    return 0.0f;
}

const char *charView_getMotionEffectModeName(void) {
    s32 i = gMotionEffectMode;
    switch (i) {
    case MOTION_EFFECT_OFF:
    case MOTION_EFFECT_ON:
    case MOTION_EFFECT_NEXT_LOOP:
        return gMotionEffectModeNames[(u8)i];
    default:
        return NULL;
    }
}

// .text:0x0000D6B4 size:0x30
void charView_prevMotionEffectMode(void) {
    if (gMotionEffectMode == MOTION_EFFECT_OFF) {
        gMotionEffectMode = MOTION_EFFECT_MODE_COUNT;
    }
    gMotionEffectMode--;
}

// .text:0x0000D688 size:0x2C
void charView_nextMotionEffectMode(void) {
    gMotionEffectMode++;
    if (gMotionEffectMode == MOTION_EFFECT_MODE_COUNT) {
        gMotionEffectMode = MOTION_EFFECT_OFF;
    }
}

// .text:0x0000D67C size:0xC
void charView_setMotionAdvancing(u8 value) {
    gMotionAdvancing = value;
}

// .text:0x0000D660 size:0x1C
BOOL charView_isMotionAdvancing(void) {
    return gMotionAdvancing ? TRUE : FALSE;
}

// .text:0x0000D650 size:0x10
void charView_requestMotionEffect(void) {
    gMotionEffectLoop = TRUE;
}

// .text:0x0000D638 size:0x18
u8 charView_takeMotionEffectRequest(void) {
    u8 v = gMotionEffectLoop;
    gMotionEffectLoop = FALSE;
    return v;
}

// .text:0x0000D590 size:0xA8
void charView_playMotionEffect(s32 a, s32 b, f32 v) {
    if (gMotionAdvancing == 0 || gMotionEffectMode == MOTION_EFFECT_OFF) {
        return;
    }
    if (gMotionEffectMode == MOTION_EFFECT_NEXT_LOOP) {
        if ((s32)v == 0) {
            gMotionEffectLoop += (gMotionEffectLoop != 0);
        }
        if (gMotionEffectLoop == 3) {
            gMotionEffectLoop = 0;
        }
        if (gMotionEffectLoop != 2) {
            return;
        }
    }
    runAnimEffect((CharacterModel*)a, b, gGroundTextureIndex < 0 ? 0 : gGroundTextureIndex, v);
}

// .text:0x0000D4BC size:0xD4
void charView_updateFeetFlags(void) {
    HugeAnimStruct *h = &hugeAnimStruct;
    dbgFeet(h);
}

// .text:0x0000D300 size:0x1BC
CharacterModel *charView_linkHands(CharacterModel *src) {
    s32 a, b;
    CharacterModel *act;
    switch (gMotionSelection[gCharViewSlot].category) {
    case MOTION_CATEGORY_BATTER:
    case MOTION_CATEGORY_RUNNER:
        a = 1;
        b = 2;
        break;
    case MOTION_CATEGORY_FIELDER:
    case MOTION_CATEGORY_PITCHER:
    default:
        if (gLeftHanded != 0) {
            a = 1;
            b = 4;
        } else {
            a = 3;
            b = 2;
        }
        break;
    }
    hugeAnimStruct.objectPtrs[gCharViewSlot]->handItems = &hugeAnimStruct.recordObjects[gCharViewSlot];
    memcpy(&hugeAnimStruct.objectPtrs[gCharViewSlot]->handItems->blocks[0].effect, &gHandActs[a], sizeof(MorphEffect));
    memcpy(&hugeAnimStruct.objectPtrs[gCharViewSlot]->handItems->blocks[1].effect, &gHandActs[b], sizeof(MorphEffect));
    hugeAnimStruct.objectPtrs[(u8)gCharViewSlot]->handItems->blocks[0].slot = gCharViewSlot;
    hugeAnimStruct.objectPtrs[(u8)gCharViewSlot]->handItems->blocks[1].slot = gCharViewSlot;
    hugeAnimStruct.objectPtrs[gCharViewSlot]->handItems->fieldingArm = src->fieldingArm;
    hugeAnimStruct.objectPtrs[gCharViewSlot]->handItems->battingStance = src->battingStance;
    hugeAnimStruct.objectPtrs[(u8)gCharViewSlot]->handItems->charId = gCharViewSlot;
    hugeAnimStruct.objectPtrs[(u8)gCharViewSlot]->handItems->objIndex = gCharViewSlot;
    (act = hugeAnimStruct.objectPtrs[gCharViewSlot])->actor = hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor;
    return act;
}

// .text:0x0000D2F0 size:0x10
void charView_stopCharacterTask(void) {
    gStopCharacterTask = TRUE;
}

// .text:0x0000D13C size:0x1B4
void charView_startExtraHandTask(void) {
    CharacterModel *act = &hugeAnimStruct.poolObjects[gCharViewSlot];
    DbgScene *d;
    s32 k;
    u16 ids[2];
    s32 i;
    d = (DbgScene *)insertSceneTask(charView_extraHandTask, currentDrawingItem->priority + 1);
    gCharacterTask = (u32)d;
    d->state = gMotionSelection[gCharViewSlot].category;
    switch (gCharViewScene.characters[gCharViewSlot]) {
    case CHAR_ID_PETEY:
        k = 0;
        break;
    case CHAR_ID_MONTY:
        k = 3;
        break;
    case CHAR_ID_GOOMBA:
        k = 1;
        break;
    case CHAR_ID_PARAGOOMBA:
        k = 2;
        break;
    }
    act->fieldingArm = ((gMotionSelection[gCharViewSlot].category < MOTION_CATEGORY_FIELDER) - (gLeftHanded == 0)) == 0;
    ids[act->fieldingArm] = hugeAnimStruct.poolObjects[gCharViewSlot].partBones[gExtraHandParts[k * 2]];
    ids[act->fieldingArm == 0] = hugeAnimStruct.poolObjects[gCharViewSlot].partBones[gExtraHandParts[k * 2 + 1]];
    for (i = 0; i < 2; i++) {
        ACTAppendToDrawList((void *)hugeAnimStruct.actorTables[0]->entries[gCharViewSlot].actor, ids[i]);
    }
}

// .text:0x0000CDC8 size:0x374
void charView_extraHandTask(void) {
    CharacterModel *act;
    u16 fa, fb;
    s32 kind;
    s32 i;
    s32 flag;
    s32 j;
    u16 ids[2];
    void *ptrsB[2];
    void *ptrsA[2];
    if (gStopCharacterTask != 0) {
        gStopCharacterTask = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    fb = hugeAnimStruct.poolObjects[gCharViewSlot].partBones[PART_RIGHT_HAND];
    fa = hugeAnimStruct.poolObjects[gCharViewSlot].partBones[PART_LEFT_HAND];
    act = &hugeAnimStruct.poolObjects[gCharViewSlot];
    /* The casts of actorTables[0] below change the register allocation. */
    ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[gCharViewSlot].actor, fa, 0, 0);
    ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[gCharViewSlot].actor, fb, 0, 0);
    switch (gCharViewScene.characters[gCharViewSlot]) {
    case CHAR_ID_PETEY:
        i = 0;
        break;
    case CHAR_ID_MONTY:
        i = 3;
        break;
    case CHAR_ID_GOOMBA:
        i = 1;
        break;
    case CHAR_ID_PARAGOOMBA:
        i = 2;
        break;
    }
    act->fieldingArm = ((gMotionSelection[gCharViewSlot].category < MOTION_CATEGORY_FIELDER) - (gLeftHanded == 0)) == 0;
    ids[0] = hugeAnimStruct.poolObjects[gCharViewSlot].partBones[gExtraHandParts[i * 2 + 1]];
    ids[1] = hugeAnimStruct.poolObjects[gCharViewSlot].partBones[gExtraHandParts[i * 2]];
    ptrsA[gLeftHanded] = gHandTracks[2];
    ptrsA[gLeftHanded == 0] = gHandTracks[1];
    ptrsB[0] = &gHandModels->entries[1];
    ptrsB[1] = &gHandModels->entries[0];
    i = 0;
    kind = gMotionSelection[gCharViewSlot].category;
    switch (kind) {
    case MOTION_CATEGORY_BATTER:
    case MOTION_CATEGORY_RUNNER:
    case MOTION_CATEGORY_EVENT:
    case MOTION_CATEGORY_OTHER:
        flag = 1;
        break;
    case MOTION_CATEGORY_FIELDER:
    case MOTION_CATEGORY_PITCHER:
    case MOTION_CATEGORY_CATCHER:
        flag = 0;
        break;
    }
    do {
        if (ptrsA[i] != NULL) {
            if (getHandTrackFlags(ptrsA[i]) & 0x20000000) {
                Actor *m = *(Actor **)ptrsB[i];
                for (j = 0; j < m->totalBones; j++) {
                    if (m->boneArray[j]->dispObj != NULL) {
                        ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[gCharViewSlot].actor, ids[i], m, j);
                        break;
                    }
                }
            } else {
                ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[gCharViewSlot].actor, ids[i], 0, 0);
            }
        }
        i++;
    } while ((flag != 0 || gCharViewScene.characters[gCharViewSlot] == CHAR_ID_PETEY) && i < 2);
    if (i == 1) {
        Actor *m;
        if (gLeftHanded != 0) {
            ptrsB[0] = &gHandModels->entries[2];
        } else {
            ptrsB[0] = &gHandModels->entries[2];
        }
        m = *(Actor **)ptrsB[0];
        for (j = 0; j < m->totalBones; j++) {
            if ((*(Actor **)ptrsB[0])->boneArray[j]->dispObj != NULL) {
                ACTShareBoneDisplayObject(((ActorObjectTable *)hugeAnimStruct.actorTables[0])->entries[gCharViewSlot].actor, ids[i], m, j);
                break;
            }
        }
    }
}

// .text:0x0000CCC8 size:0x100
void charView_waitRodRelease(void) {
    DbgScene *s = (DbgScene *)currentDrawingItem;
    f32 *fp = s->data;
    if (fp != NULL && fp[0] < fp[1]) {
        if (gLeftHanded != 0) {
            rodInitY(&gRodBody, 1.0f, 0.5f, 0.1f, 1.0f);
        } else {
            rodInitY(&gRodBody, -1.0f, 0.5f, 0.1f, 1.0f);
        }
        gRodBody.drag = gRodDrag;
        startBodyHoldTask(&gRodBody, 0, charView_rodDrawCallback, s->count, s->data);
        removeCurrentDrawingItem();
    }
}

// .text:0x0000CC24 size:0xA4
void charView_startRodTest(void) {
    if (!gRodTestActive) {
        DbgScene *d;
        gRodTestActive = TRUE;
        d = (DbgScene *)insertSceneTask(charView_waitRodRelease, (u16)(currentDrawingItem->priority + 1));
        if (gLeftHanded != 0) {
            d->data = gHandTracks[1];
            d->count = gRodPartLeftHanded;
        } else {
            d->data = gHandTracks[2];
            d->count = gRodPartRightHanded;
        }
    }
}

// .text:0x0000CB9C size:0x88
void charView_rodDrawCallback(BOOL flag) {
    if (flag) {
        gRodTestActive = FALSE;
    } else {
        PSMTXCopy(gRodBody.mtx, gRodDraw[drawBufferIndex].mtx);
        addDrawCallback(8, (DrawCallbackNode *)&gRodDraw[drawBufferIndex]);
    }
}

// .text:0x0000C9E0 size:0x1BC
void charView_drawRod(DbgDrawRow *blob) {
    Mtx m;
    Vec v;
    debugSetupVtxFormat(4, 0, 0);
    PSMTXConcat(gCharViewScene.view, blob->mtx, m);
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXBegin(GX_LINES, GX_VTXFMT0, 6);
    GXPosition3f32(gRodBody.endB.x, gRodBody.endB.y, gRodBody.endB.z);
    GXColor1u32(0xFF0000FF);
    GXPosition3f32(gRodBody.endA.x, gRodBody.endA.y, gRodBody.endA.z);
    GXColor1u32(0x00FF00FF);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor1u32(0xFF);
    PSVECScale(&gRodBody.localVel, gRodVectorScale, &v);
    GXPosition3f32(v.x, v.y, v.z);
    GXColor1u32(0xFF);
    GXPosition3f32(0.0f, 0.0f, 0.0f);
    GXColor1u32(0xFFFFFFFF);
    PSVECScale(&gRodBody.localSpin, gRodVectorScale, &v);
    GXPosition3f32(v.x, v.y, v.z);
    GXColor1u32(0xFFFFFFFF);
}

// .text:0x0000C5AC size:0x434
void charView_drawSpotlight(void) {
    Mtx44 proj;
    Mtx ident = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    C_MTXOrtho(proj, 0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, 0.0f, gSpotlightFarPlane);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    GXLoadPosMtxImm(ident, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    debugSetupVtxFormat(4, 0, 0);
    GXSetColorUpdate(GX_FALSE);
    GXSetAlphaUpdate(GX_FALSE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(0.0f, 0.0f, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(640.0f, 0.0f, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(640.0f, (f32)GAME_SCREEN_HEIGHT, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(0.0f, (f32)GAME_SCREEN_HEIGHT, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(330.0f, 0.0f, -1.0f);
    GXColor1u32(gSpotlightColors[0]);
    GXPosition3f32(310.0f, 0.0f, -1.0f);
    GXColor1u32(gSpotlightColors[0]);
    GXPosition3f32(220.0f, (f32)(GAME_SCREEN_HEIGHT * 3 / 4), -1.0f);
    GXColor1u32(gSpotlightColors[1]);
    GXPosition3f32(420.0f, (f32)(GAME_SCREEN_HEIGHT * 3 / 4), -1.0f);
    GXColor1u32(gSpotlightColors[1]);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(0.0f, 0.0f, -2.0f);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(640.0f, 0.0f, -2.0f);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(640.0f, (f32)GAME_SCREEN_HEIGHT, -2.0f);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(0.0f, (f32)GAME_SCREEN_HEIGHT, -2.0f);
    GXColor1u32(gSpotlightShade);
    GXSetColorUpdate(GX_FALSE);
    GXSetAlphaUpdate(GX_FALSE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(0.0f, 0.0f, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(640.0f, 0.0f, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(640.0f, (f32)GAME_SCREEN_HEIGHT, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXPosition3f32(0.0f, (f32)GAME_SCREEN_HEIGHT, -gSpotlightDepth);
    GXColor1u32(gSpotlightShade);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
}

// .text:0x0000C5A8
void fn_1_C5A8(void) {
}

// .text:0x0000C2DC size:0x2CC
s32 charView_formatBoneTree(sBone *n, char *buf, s32 pos, s32 w, s32 ret, s32 *rows, s32 *skip, s32 *left) {
    if (*skip == 0) {
        buf[pos] = '+';
        buf[pos + 1] = '\0';
        (*left)--;
        if (*left == 0) {
            return ret;
        }
    } else {
        (*skip)--;
    }
    (*rows)--;
    if (n->branch.Children != NULL) {
        if (n->branch.Next != NULL) {
            buf[pos] = '|';
        } else {
            buf[pos] = ' ';
        }
        ret = charView_formatBoneTree((sBone *)n->branch.Children, buf, pos + 1, w, ret, rows, skip, left);
        if (*left == 0) {
            return ret;
        }
    }
    if (n->branch.Next != NULL) {
        ret = charView_formatBoneTree((sBone *)n->branch.Next, buf, pos, w, ret, rows, skip, left);
        if (*left == 0) {
            return ret;
        }
    }
    return ret;
}

