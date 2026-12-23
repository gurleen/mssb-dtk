#include <string.h>
#include "main/sound/sound_ids.h"
#include "mssbTypes.h"
#include "game/match_setup/match_loading.h"
#include "Dolphin/pad.h"
#include "Dolphin/vi.h"
#include "main/ui/spani_default.h"
#include "main/graphics/screen_size.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "musyx/musyx.h"
#include "main/text/text.h"
#include "main/system/sub.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXLight.h"
#include "Dolphin/GX/GXTev.h"
#include "Dolphin/GX/GXFrameBuffer.h"
#include "Dolphin/GX/GXTransform.h"
#include "Dolphin/GX/GXPixel.h"
#include "main/file/dvd_cancel.h"
#include "main/movie/movie.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/file/hand_item_queue.h"
#include "main/graphics/texture_header.h"
#include "main/system/main.h"
#include "main/system/memory_stack.h"
#include "main/sound/sound_setup.h"
#include "main/file/dvdsys.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/end_demo.h"
#include "main/frontend/boot_scenes.h"
#include "main/system/video_rate.h"
#include "main/graphics/graphic.h"
#include "main/system/controller.h"

// .text 0x80069B68-0x8006C0D0: one translation unit by its literal pool (docs/splits.md,
// 2026-11-20). The title / boot-sequence scenes.


#if VERSION >= VERSION_EU
/* The 50 and 60 Hz render modes. No code uses them. */
struct _GXRenderModeObj videoMode50Hz = {
    VI_TVMODE_PAL_INT, 608, 448, 528, 27, 23, 666, 528, VI_XFBMODE_DF, GX_FALSE, GX_FALSE,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    8, 8, 10, 12, 10, 8, 8,
};

struct _GXRenderModeObj videoMode60Hz = {
    VI_TVMODE_EURGB60_INT, 608, 448, 480, 27, 0, 666, 480, VI_XFBMODE_DF, GX_FALSE, GX_FALSE,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    0, 0, 21, 22, 21, 0, 0,
};
#else
/* 608x448 render modes: interlaced double-field and progressive. */
struct _GXRenderModeObj videoModeInterlaced = {
    VI_TVMODE_NTSC_INT, 608, 448, 448, 27, 16, 666, 448, VI_XFBMODE_DF, GX_FALSE, GX_FALSE,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    8, 8, 10, 12, 10, 8, 8,
};

struct _GXRenderModeObj videoModeProgressive = {
    VI_TVMODE_NTSC_PROG, 608, 448, 448, 27, 16, 666, 448, VI_XFBMODE_SF, GX_FALSE, GX_FALSE,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    0, 0, 21, 22, 21, 0, 0,
};
#endif

#if VERSION >= VERSION_JP // the demos show the artwork screen in place of the opening movie: this record stays empty
MatchFileDescriptor BootSequenceFiles[1] = {
    { ASSET_MOVIE_MOVIE1 },
};
#else
static MatchFileDescriptor BootSequenceFiles[1];
#endif

/* The logo texture file (loaded by bootScenes_load). */
MatchFileDescriptor bootScreensFileDescriptor = { ASSET_TEX_BOOT_SCREENS_HEALTH_WARNING_NINTENDO_LOGO };

MatchFileDescriptor titleScreenTexturesFileDescriptor = { ASSET_TEX_TITLE_SCREEN_LOGO_AND_ARTWORK };
#if VERSION < VERSION_JP // only the demos have the artwork screen
MatchFileDescriptor artworkTexturesFileDescriptor = { ASSET_TEX_TITLE_SCREEN_MARIO_AND_DK_ARTWORK };
#endif

UIRecordDescriptor titleScreenUIRecords[4] = {
#if VERSION < VERSION_JP // in the demos no record has a parent, and the first two sprites are the other way round
    UI_DESC(0, UI_DESC_HIDDEN_PLAYING, 20, UI_NO_PARENT, 22, 0),
    UI_DESC(1, UI_DESC_HIDDEN_PLAYING, 20, UI_NO_PARENT, 22, 0),
    UI_DESC(2, UI_DESC_HIDDEN_PLAYING, 2, UI_NO_PARENT, 22, 0),
#else
    UI_DESC(1, UI_DESC_HIDDEN, 20, UI_NO_PARENT, 22, 0),
    UI_DESC(0, UI_DESC_HIDDEN_PLAYING, 20, 0, 22, 1),
    UI_DESC(2, UI_DESC_HIDDEN_PLAYING, 2, 0, 22, 1),
#endif
    { UI_DESC_END },
};

UIRecordDescriptor demoOverlayUIRecords[2] = {
    { 0, 3, { 0.0f, 0.0f }, 0xFFFFFFFF, UI_DESC_HIDDEN_PLAYING, 1, UI_NO_PARENT, 22, 0.0f, FALSE, 0, 0 },
    { UI_DESC_END },
};

#if VERSION < VERSION_JP // only the demos have the artwork screen
UIRecordDescriptor artworkUIRecords[2] = {
    UI_DESC(3, UI_DESC_HIDDEN_PLAYING, 20, UI_NO_PARENT, 25, 0),
    { UI_DESC_END },
};
#endif

AudioGroupRequest titleSoundGroupRequest = { 0x2F, pushTitleSoundGroup, NULL };

#if VERSION >= VERSION_JP // the demos do not play a demo match from the title screen
s32 attractPlaysDemoNext = TRUE;
#else
GXColor unused_bootColor = { 0, 0, 0, 0 };
#endif
GXColor bootClearColor = { 0, 0, 0, 0 };

const struct _GXRenderModeObj* currentVideoMode;
DrawingSceneStruct* demoOverlayScene;
#if VERSION >= VERSION_EU
u8 healthWarningShown; // see isHealthWarningShown
#endif

void titleScreenUITask(void);
void bootScenes_draw(DrawCallbackNode* item);
void bootScenes_drawHealthWarning(TextureRecord* textures, u32 index, f32 alpha, u32 promptIndex, f32 promptAlpha);

void bootScenes_drawLastLogo(TextureRecord* textures, u32 index, f32 alpha);
void bootScenes_drawCenteredLogo(TextureRecord* textures, u32 index, f32 alpha);
void bootScenes_drawRedLogo(TextureRecord* textures, u32 index, f32 alpha);
void bootScenes_updateTitleScreen(void);
void initBootSequence(void);
void bootScenes_updateLogos(void);
#if VERSION < VERSION_JP // only the demos have the artwork screen
void bootScenes_updateArtwork(void);
#endif
void bootScenes_updateHealthWarning(void);
void setBootVideoMode(BOOL progressive);

/* DrawItem.mode */
typedef enum _BOOT_DRAW {
    BOOT_DRAW_HEALTH_WARNING = 0,
    BOOT_DRAW_RED_LOGO = 1,
    BOOT_DRAW_CENTERED_LOGO = 2,
    BOOT_DRAW_LAST_LOGO = 3,
    BOOT_DRAW_FADE_TO_BLACK = 4,
} BOOT_DRAW;

// One queued draw for bootScenes_draw, which picks the routine by mode.
typedef struct BootDrawItem {
    /* 0x00 */ DrawCallbackNode node;      // node.func is called with the item
    /* 0x08 */ s32 mode;
    /* 0x0C */ TextureRecord* textures;
    /* 0x10 */ u32 textureIndex;
    /* 0x14 */ u32 promptTextureIndex;     // the "press a button" line of the health warning
    /* 0x18 */ f32 alpha;                  // 0 to 1; for the fade to black, a frame count
    /* 0x1C */ f32 promptAlpha;
} BootDrawItem;

/* BootScene.result, read by the title screen in menus.rel */
typedef enum _BOOT_RESULT {
    BOOT_RESULT_RUNNING = 0,
    BOOT_RESULT_REPLAY_MOVIE = 1,
    BOOT_RESULT_START_PRESSED = 2,
    BOOT_RESULT_DEMO_MATCH = 3,
} BOOT_RESULT;

/* BootScene.step in initBootSequence: the movie before the title screen. */
typedef enum _BOOT_MOVIE_STEP {
    BOOT_MOVIE_STEP_INIT = 0,
    BOOT_MOVIE_STEP_OPEN = 1,
    BOOT_MOVIE_STEP_START = 2,
    BOOT_MOVIE_STEP_PLAYING = 3,
    BOOT_MOVIE_STEP_WAIT_STOP = 4,
    BOOT_MOVIE_STEP_FADE_OUT = 5,
} BOOT_MOVIE_STEP;

/* BootScene.step in the title screen functions (titleScreenUITask, bootScenes_updateTitleScreen). */
typedef enum _TITLE_STEP {
    TITLE_STEP_SETUP = 0,
    TITLE_STEP_INTRO = 1,
    TITLE_STEP_LOGO = 2,
    TITLE_STEP_PRESS = 3,
    TITLE_STEP_START = 4,
    TITLE_STEP_REPLAY = 5,
    TITLE_STEP_DEMO = 6,
} TITLE_STEP;

/* Records of titleScreenUIRecords. */
enum {
    REC_TITLE_FADE = DEMO_VALUE(1, 0),
    REC_TITLE_ARTWORK = DEMO_VALUE(0, 1),
    REC_TITLE_LOGO = 2,
};

#if VERSION < VERSION_JP // the demos show a screen with artwork and a jingle first
/* BootScene.step in bootScenes_updateArtwork and artworkUITask. */
typedef enum _BOOT_ARTWORK_STEP {
    BOOT_ARTWORK_SETUP = 0,
    BOOT_ARTWORK_SHOW = 1,
    BOOT_ARTWORK_ANIMATE = 2,
    BOOT_ARTWORK_HOLD = 3,
    BOOT_ARTWORK_FADE_OUT = 4,
    BOOT_ARTWORK_DONE = 5,
} BOOT_ARTWORK_STEP;
#endif

/* BootScene.step in bootScenes_updateLogos: red logo, centered logo, last logo, each fades in, holds, fades out. */
typedef enum _BOOT_LOGO_STEP {
    BOOT_LOGO_RED_IN = 0,
    BOOT_LOGO_RED_HOLD = 1,
    BOOT_LOGO_RED_OUT = 2,
    BOOT_LOGO_CENTER_IN = 3,
    BOOT_LOGO_CENTER_HOLD = 4,
    BOOT_LOGO_CENTER_OUT = 5,
    BOOT_LOGO_LAST_IN = 6,
    BOOT_LOGO_LAST_HOLD = 7,
    BOOT_LOGO_LAST_OUT = 8,  // also waits for the disk load to finish
    BOOT_LOGO_DONE = 9,
} BOOT_LOGO_STEP;

/* BootScene.step in bootScenes_updateHealthWarning. */
typedef enum _BOOT_HEALTH_STEP {
    BOOT_HEALTH_FADE_IN = 0,
    BOOT_HEALTH_WAIT = 1,
    BOOT_HEALTH_PROMPT_IN = 2,
    BOOT_HEALTH_PROMPT_OUT = 3,
    BOOT_HEALTH_FADE_OUT = 4,
} BOOT_HEALTH_STEP;

/* BootScene.step in bootScenes_load. */
typedef enum _BOOT_LOAD_STEP {
    BOOT_LOAD_START = 0,
    BOOT_LOAD_WAIT_TITLE = 1,
#if VERSION < VERSION_JP // only the demos have the artwork screen
    BOOT_LOAD_WAIT_ARTWORK,
#endif
    BOOT_LOAD_WAIT_BOOT,
} BOOT_LOAD_STEP;

/* A loaded texture file: offsets on disk, addresses once relocated. */
typedef struct BootTextureFile {
    /* 0x0 */ TextureRecord* textures;
    /* 0x4 */ void* layout;                // title file only
} BootTextureFile;

/* The boot scenes' view of their DrawingSceneStruct. */
typedef struct BootScene {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ DrawingSceneStruct* prev;
    /* 0x08 */ DrawingSceneStruct* next;
    /* 0x0C */ DrawingSceneStruct* parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
    /* 0x14 */ BootTextureFile* bootTextures;
    /* 0x18 */ BootDrawItem* drawItems;    // one per drawBufferIndex
    /* 0x1C */ MovieDecoder* movie;
    /* 0x20 */ u8* movieStreamBuffer;
    /* 0x24 */ u8* movieWorkBuffer;
    /* 0x28 */ BootTextureFile* titleTextures;
#if VERSION >= VERSION_JP // only the demos have the artwork screen
    /* 0x2C */ u8 _2C[4];
#else
    /* 0x2C */ BootTextureFile* artworkTextures;
#endif
    /* 0x30 */ SND_VOICEID titleVoice;
    /* 0x34 */ s16 step;
    /* 0x36 */ u16 timer;
    /* 0x38 */ u8 fade;                    // 0 to BOOT_FADE_FRAMES
    /* 0x39 */ u8 promptFade;
    /* 0x3A */ u8 fadeInRequested;         // the screen was covered when the scene started
    /* 0x3B */ u8 result;
    /* 0x3C */ s8 voiceFade;               // frames left of the title sound's fade out, -1 once stopped
} BootScene;

#define BOOT_FPS EU_VALUE(framesPerSecond, 60)
#define BOOT_MOVIE_FADE_FRAMES 30
#define BOOT_FADE_FRAMES (BOOT_FPS / 2)
#define BOOT_HEALTH_HOLD_FRAMES (BOOT_FPS * 3 / 2)
#define BOOT_HEALTH_TIMEOUT (BOOT_FPS * 60)

#define DRAW_ITEM(scene) ((scene)->drawItems + drawBufferIndex)

#define BOOT_ORTHO(t, b, l, r, n, f)       \
    do {                                   \
        Mtx ident;                         \
        Mtx44 proj;                        \
        PSMTXIdentity(ident);              \
        C_MTXOrtho(proj, t, b, l, r, n, f); \
        GXSetProjection(proj, 1);          \
        GXLoadPosMtxImm(ident, 0);         \
        GXSetCurrentMtx(0);                \
    } while (0)

#define QUEUE_LOGO(m, texture)                                               \
    do {                                                                     \
        DRAW_ITEM(scene)->mode = (m);                                        \
        DRAW_ITEM(scene)->textures = scene->bootTextures->textures;                 \
        DRAW_ITEM(scene)->textureIndex = (texture);                          \
        DRAW_ITEM(scene)->alpha = (f32)scene->fade / (f32)BOOT_FADE_FRAMES;  \
        DRAW_ITEM(scene)->node.link = 0;                                          \
        DRAW_ITEM(scene)->node.func = bootScenes_draw;                            \
        addDrawCallback(0, &DRAW_ITEM(scene)->node);                                \
    } while (0)

BOOL loadTitleScreenTextures(void) {
    if (loadUIContainer(&titleScreenTexturesFileDescriptor, 0x16)) {
        demoOverlayScene = insertSceneTask(demoOverlay_showWhenRunning, currentDrawingItem->priority);
        addGraphicsElementToScene(demoOverlayScene, demoOverlayUIRecords);
        g_System.demoState = DEMO_STATE_NONE;
        return TRUE;
    }
    return FALSE;
}

void bootScenes_drawHealthWarning(TextureRecord* textures, u32 index, f32 alpha, u32 promptIndex, f32 promptAlpha) {
#if VERSION < VERSION_EU
    GXRenderModeObj* rm = &videoModeInterlaced;
#endif
    f32 c;
    f32 promptC;

#if VERSION < VERSION_EU
    GXSetDispCopySrc(0, 0, rm->fbWidth, rm->efbHeight);
    GXSetDispCopyDst(rm->fbWidth, rm->efbHeight);
    GXSetDispCopyYScale((f32)rm->xfbHeight / (f32)rm->efbHeight);
    GXSetScissor(0, 0, 0x260, 0x1C0);
    GXSetViewport(0.0f, 0.0f, 608.0f, 448.0f, -1.0f, 1.0f);
#endif
    SetDisplayStateTexture((TextureBody*)&textures[index].pixels, 0, 0);
    SetDisplayStateTexture((TextureBody*)&textures[promptIndex].pixels, 1, 1);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_U16, 0);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_CLR1, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(2);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR1A1);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVREG0);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVREG0);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_C0, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
    GXSetNumTevStages(2);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    c = 255.0f * alpha;
    GXPosition3s16(0, 0, 0);
    GXColor1u32(0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(0, 0);
    GXPosition3s16(0x260, 0, 0);
    GXColor1u32(0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(1, 0);
    GXPosition3s16(0x260, 0x1C0, 0);
    GXColor1u32(0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(1, 1);
    GXPosition3s16(0, 0x1C0, 0);
    GXColor1u32(0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(0, 1);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR1A1);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    promptC = 255.0f * promptAlpha;
    GXPosition3s16(0, 0x167, 0);
    GXColor1u32(0);
    GXColor4u8(promptC, promptC, promptC, 0xFF);
    GXTexCoord2s8(0, 0);
    GXPosition3s16(0x260, 0x167, 0);
    GXColor1u32(0);
    GXColor4u8(promptC, promptC, promptC, 0xFF);
    GXTexCoord2s8(1, 0);
    GXPosition3s16(0x260, 0x197, 0);
    GXColor1u32(0);
    GXColor4u8(promptC, promptC, promptC, 0xFF);
    GXTexCoord2s8(1, 1);
    GXPosition3s16(0, 0x197, 0);
    GXColor1u32(0);
    GXColor4u8(promptC, promptC, promptC, 0xFF);
    GXTexCoord2s8(0, 1);
}

void bootScenes_drawLastLogo(TextureRecord* textures, u32 index, f32 alpha) {
#if VERSION < VERSION_EU
    GXRenderModeObj* rm = &videoModeInterlaced;
#endif
    f32 c;

#if VERSION < VERSION_EU
    GXSetDispCopySrc(0, 0, rm->fbWidth, rm->efbHeight);
    GXSetDispCopyDst(rm->fbWidth, rm->efbHeight);
    GXSetDispCopyYScale((f32)rm->xfbHeight / (f32)rm->efbHeight);
    GXSetScissor(0, 0, 0x260, 0x1C0);
    GXSetViewport(0.0f, 0.0f, 608.0f, 448.0f, -1.0f, 1.0f);
#endif
    SetDisplayStateTexture((TextureBody*)&textures[index].pixels, 0, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_U16, 0);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
    GXSetNumTevStages(1);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    c = 255.0f * alpha;
    GXPosition3s16(0xBD, 0x96, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(0, 0);
    GXPosition3s16(0x1A5, 0x96, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(1, 0);
    GXPosition3s16(0x1A5, 0x106, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(1, 1);
    GXPosition3s16(0xBD, 0x106, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(0, 1);
}

void bootScenes_drawCenteredLogo(TextureRecord* textures, u32 index, f32 alpha) {
#if VERSION < VERSION_EU
    GXRenderModeObj* rm = &videoModeInterlaced;
#endif
    s32 halfW;
    s32 halfH;
    f32 c;

#if VERSION < VERSION_EU
    GXSetDispCopySrc(0, 0, rm->fbWidth, rm->efbHeight);
    GXSetDispCopyDst(rm->fbWidth, rm->efbHeight);
    GXSetDispCopyYScale((f32)rm->xfbHeight / (f32)rm->efbHeight);
    GXSetScissor(0, 0, 0x260, 0x1C0);
    GXSetViewport(0.0f, 0.0f, 608.0f, 448.0f, -1.0f, 1.0f);
#endif
    SetDisplayStateTexture((TextureBody*)&textures[index].pixels, 0, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_U16, 0);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetNumTevStages(1);
    halfW = (u32)textures[index].width >> 1;
    halfH = (u32)textures[index].height >> 1;
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    c = 255.0f * alpha;
    GXPosition3s16(0x130 - halfW, 0xE0 - halfH, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(0, 0);
    GXPosition3s16(0x130 + halfW, 0xE0 - halfH, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(1, 0);
    GXPosition3s16(0x130 + halfW, 0xE0 + halfH, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(1, 1);
    GXPosition3s16(0x130 - halfW, 0xE0 + halfH, 0);
    GXColor4u8(c, c, c, 0xFF);
    GXTexCoord2s8(0, 1);
}

void bootScenes_drawRedLogo(TextureRecord* textures, u32 index, f32 alpha) {
#if VERSION < VERSION_EU
    GXRenderModeObj* rm = &videoModeInterlaced;
#endif
#if !REGION_JP
    f32 c;
#else
    f32 green;
    f32 blue;
#endif

#if VERSION < VERSION_EU
    GXSetDispCopySrc(0, 0, rm->fbWidth, rm->efbHeight);
    GXSetDispCopyDst(rm->fbWidth, rm->efbHeight);
    GXSetDispCopyYScale((f32)rm->xfbHeight / (f32)rm->efbHeight);
    GXSetScissor(0, 0, 0x260, 0x1C0);
    GXSetViewport(0.0f, 0.0f, 608.0f, 448.0f, -1.0f, 1.0f);
#endif
    SetDisplayStateTexture((TextureBody*)&textures[index].pixels, 0, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_U16, 0);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_CLR1, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(2);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR1A1);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVREG0);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVREG0);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_C0, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_TEXA, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
    GXSetNumTevStages(2);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
#if !REGION_JP
    c = 220.0f * alpha;
#define LOGO_COLOR c, 0, 0, 0xFF
#else
    green = 70.0f * alpha;
    blue = 255.0f * alpha;
#define LOGO_COLOR 0, green, blue, 0xFF
#endif
    GXPosition3s16(0x75, 0x9A, 0);
    GXColor1u32(0);
    GXColor4u8(LOGO_COLOR);
    GXTexCoord2s8(0, 0);
    GXPosition3s16(0x1ED, 0x9A, 0);
    GXColor1u32(0);
    GXColor4u8(LOGO_COLOR);
    GXTexCoord2s8(1, 0);
    GXPosition3s16(0x1ED, 0x102, 0);
    GXColor1u32(0);
    GXColor4u8(LOGO_COLOR);
    GXTexCoord2s8(1, 1);
    GXPosition3s16(0x75, 0x101, 0);
    GXColor1u32(0);
    GXColor4u8(LOGO_COLOR);
    GXTexCoord2s8(0, 1);
}

void bootScenes_draw(DrawCallbackNode* itemArg) {
    BootDrawItem* item = (BootDrawItem*)itemArg;

    switch (item->mode) {
    case BOOT_DRAW_HEALTH_WARNING:
        BOOT_ORTHO(-23.0f, 448.0f, 0.0f, 608.0f, -100.0f, 100.0f);
        bootScenes_drawHealthWarning(item->textures, item->textureIndex, item->alpha, item->promptTextureIndex, item->promptAlpha);
        break;
    case BOOT_DRAW_RED_LOGO:
        BOOT_ORTHO(-23.0f, 448.0f, 0.0f, 608.0f, -100.0f, 100.0f);
        bootScenes_drawRedLogo(item->textures, item->textureIndex, item->alpha);
        break;
    case BOOT_DRAW_CENTERED_LOGO:
        BOOT_ORTHO(0.0f, 448.0f, 0.0f, 608.0f, -100.0f, 100.0f);
        bootScenes_drawCenteredLogo(item->textures, item->textureIndex, item->alpha);
        break;
    case BOOT_DRAW_LAST_LOGO:
        BOOT_ORTHO(0.0f, 448.0f, 0.0f, 608.0f, -100.0f, 100.0f);
        bootScenes_drawLastLogo(item->textures, item->textureIndex, item->alpha);
        break;
    case BOOT_DRAW_FADE_TO_BLACK:
        BOOT_ORTHO(0.0f, (f32)GAME_SCREEN_HEIGHT, 0.0f, 640.0f, 0.0f, 1.0f);
        gOz_GXSetTexture(4, 0, 0);
        GXBegin(GX_QUADS, GX_VTXFMT0, 4);
        GXPosition3f32(0.0f, 0.0f, -0.5f);
        GXColor4u8(0, 0, 0, (u8)(255.0f * item->alpha / BOOT_MOVIE_FADE_FRAMES));
        GXPosition3f32(640.0f, 0.0f, -0.5f);
        GXColor4u8(0, 0, 0, (u8)(255.0f * item->alpha / BOOT_MOVIE_FADE_FRAMES));
        GXPosition3f32(640.0f, (f32)GAME_SCREEN_HEIGHT, -0.5f);
        GXColor4u8(0, 0, 0, (u8)(255.0f * item->alpha / BOOT_MOVIE_FADE_FRAMES));
        GXPosition3f32(0.0f, (f32)GAME_SCREEN_HEIGHT, -0.5f);
        GXColor4u8(0, 0, 0, (u8)(255.0f * item->alpha / BOOT_MOVIE_FADE_FRAMES));
        break;
    }
}

void bootScenes_removeWhenResultRead(void) {
    if (((BootScene*)currentDrawingItem)->result == BOOT_RESULT_RUNNING) {
        removeCurrentDrawingItem();
    }
}

void initBootSequence(void) {
    BootScene* scene = (BootScene*)currentDrawingItem;
    s16 state = scene->step;

    switch (state) {
    case BOOT_MOVIE_STEP_INIT:
        scene->fade = 0;
        scene->timer = 0;
        scene->movie = _OSAllocFromHeap(0x20, sizeof(MovieDecoder));
        memset(scene->movie, 0, sizeof(MovieDecoder));
        scene->movieStreamBuffer = _OSAllocFromHeap(0x20, 0x400000);
        movie_init(scene->movieStreamBuffer, 0x400000);
        scene->step++;
        break;
    case BOOT_MOVIE_STEP_OPEN:
        if (movie_open((AssetLoadInstructions*)BootSequenceFiles, scene->movie, MOVIE_FORMAT_RGB565, 0)) {
#if VERSION >= VERSION_JP // the demos have no active decoder
            setActiveDecoder(scene->movie);
#endif
            scene->step++;
        }
        break;
    case BOOT_MOVIE_STEP_START:
        if (movie_isOpen()) {
            u32 size = movie_getWorkSize(scene->movie);
            scene->movieWorkBuffer = _OSAllocFromHeap(0x20, size);
            movie_setWorkBuffer(scene->movie, scene->movieWorkBuffer);
            movie_play(scene->movie, 1);
            scene->step++;
        }
        break;
    case BOOT_MOVIE_STEP_PLAYING:
        if (g_PadInput[0].rep & PAD_BUTTON_START) {
            scene->step = BOOT_MOVIE_STEP_FADE_OUT;
            break;
        }
    case BOOT_MOVIE_STEP_WAIT_STOP:
        if (movie_isStopped(scene->movie)) {
#if VERSION >= VERSION_JP // the demos keep no active decoder
            setActiveDecoder(NULL);
#endif
            movie_close(scene->movie);
            movie_quit();
            freeMemoryBlock(scene->movieWorkBuffer);
            freeMemoryBlock(scene->movieStreamBuffer);
            freeMemoryBlock(scene->movie);
            scene->step = TITLE_STEP_SETUP;
            ((BootScene*)currentDrawingItem)->result = BOOT_RESULT_RUNNING;
            currentDrawingItem->func = bootScenes_updateTitleScreen;
            return;
        }
        break;
    case BOOT_MOVIE_STEP_FADE_OUT:
        if (++scene->fade == BOOT_MOVIE_FADE_FRAMES) {
            movie_stop(scene->movie);
            scene->step = BOOT_MOVIE_STEP_WAIT_STOP;
        }
        break;
    }

    if (scene->step >= BOOT_MOVIE_STEP_PLAYING) {
        movie_update();
    }
    if (scene->fade != 0) {
        DRAW_ITEM(scene)->mode = BOOT_DRAW_FADE_TO_BLACK;
        DRAW_ITEM(scene)->alpha = (f32)scene->fade;
        DRAW_ITEM(scene)->node.link = 0;
        DRAW_ITEM(scene)->node.func = bootScenes_draw;
        addDrawCallback(0xE, &DRAW_ITEM(scene)->node);
    }
}

#if VERSION < VERSION_JP // only the demos have the artwork screen
void artworkUITask(void) {
    DrawingSceneStruct* item = currentDrawingItem;
    BootScene* scene = (BootScene*)item->currentDrawingItem;

    switch (scene->step) {
    case BOOT_ARTWORK_SHOW:
        UI_RECORD((MenuScene*)item, 0)->frame = 0;
        UI_RECORD((MenuScene*)item, 0)->flags |= UI_FLAG_VISIBLE;
        scene->voiceFade = 0x6E;
        scene->titleVoice = sndFXStartEx(SFX_TITLE_ARTWORK, 0x6E, 0xFF, 0);
        scene->step++;
        scene->timer = 3;
        break;
    case BOOT_ARTWORK_ANIMATE:
        if (UI_FRAME_NUMBER(UI_RECORD((MenuScene*)item, 0)->frame) == 0xF4) {
            if (scene->timer-- == 0) {
                scene->timer = 600;
                scene->step++;
            }
        }
        break;
    case BOOT_ARTWORK_HOLD:
        if (sndFXCheck(scene->titleVoice) == SND_ID_ERROR) {
            if (--scene->timer == 0 || (g_PadInput[0].rep & (PAD_BUTTON_START | PAD_BUTTON_A))) {
                scene->step++;
            }
        }
        break;
    case BOOT_ARTWORK_FADE_OUT:
        if (++scene->fade == BOOT_MOVIE_FADE_FRAMES) {
            UI_RECORD((MenuScene*)item, 0)->playMode = UI_PLAY_STOP;
            removeGraphicsElementFromScene(item);
            removeCurrentDrawingItem();
            scene->step++;
            scene->fade = 0;
        }
        break;
    }

    if (scene->fade != 0) {
        DRAW_ITEM(scene)->mode = BOOT_DRAW_FADE_TO_BLACK;
        DRAW_ITEM(scene)->alpha = (f32)scene->fade;
        DRAW_ITEM(scene)->node.link = 0;
        DRAW_ITEM(scene)->node.func = bootScenes_draw;
        addDrawCallback(0xE, &DRAW_ITEM(scene)->node);
    }
}

void bootScenes_updateArtwork(void) {
    BootScene* scene = (BootScene*)currentDrawingItem;
    DrawingSceneStruct* node;

    switch (scene->step) {
    case BOOT_ARTWORK_SETUP:
        if (updateFileLoadQueue() && scene->state != 0) {
            node = insertSceneTask(artworkUITask, currentDrawingItem->priority);
            addGraphicsElementToScene(node, artworkUIRecords);
            scene->step++;
            scene->fade = 0;
        }
        break;
    case BOOT_ARTWORK_DONE:
        scene->result = BOOT_RESULT_RUNNING;
        scene->step = TITLE_STEP_SETUP;
        scene->fade = 0;
        scene->promptFade = 0;
        currentDrawingItem->func = bootScenes_updateTitleScreen;
        break;
    }
}
#endif

void titleScreenUITask(void) {
    MenuScene* item = (MenuScene*)currentDrawingItem;
    BootScene* scene = (BootScene*)currentDrawingItem->currentDrawingItem;
    s32 i;
#if VERSION < VERSION_JP // the demos take the artwork's colour from the fading record
    u32 color;
#endif

    switch (scene->step) {
    case TITLE_STEP_INTRO:
        if (scene->timer != 0) {
            scene->timer = 0;
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
#if VERSION >= VERSION_JP // the demos take the artwork's colour from the fading record
            UI_RECORD(item, REC_TITLE_FADE)->flags |= UI_FLAG_VISIBLE;
#endif
            UI_RECORD(item, REC_TITLE_ARTWORK)->frame = 0;
            UI_RECORD(item, REC_TITLE_LOGO)->frame = 0;
            UI_RECORD(item, REC_TITLE_ARTWORK)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(item, REC_TITLE_LOGO)->flags |= UI_FLAG_VISIBLE;
            UI_RECORD(item, REC_TITLE_ARTWORK)->playMode = UI_PLAY_STOP;
            UI_RECORD(item, REC_TITLE_LOGO)->playMode = UI_PLAY_STOP;
        } else if (sceneTransition.done != 0) {
            UI_RECORD(item, REC_TITLE_ARTWORK)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(item, REC_TITLE_LOGO)->playMode = UI_PLAY_FORWARD;
            scene->voiceFade = 8;
            scene->titleVoice = sndFXStartEx(SFX_TITLE, 0x6E, 0xFF, 0);
            scene->timer = 0x12C;
            scene->step++;
        }
        break;
    case TITLE_STEP_LOGO:
        if (UI_FRAME_NUMBER(UI_RECORD(item, REC_TITLE_LOGO)->frame) == 0x64) {
            scene->step++;
        }
        break;
    case TITLE_STEP_PRESS:
        if (g_PadInput[0].trg & (PAD_BUTTON_START | PAD_BUTTON_A)) {
            for (i = 0; i < 4; i++) {
                if (g_PadInput[i].trg & DEMO_VALUE(PAD_BUTTON_START, (PAD_BUTTON_START | PAD_BUTTON_A))) {
                    g_System.titlePort = i;
                    break;
                }
            }
            scene->step = TITLE_STEP_START;
            sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        } else if (sndFXCheck(scene->titleVoice) == SND_ID_ERROR) {
#if VERSION >= VERSION_JP
            if (attractPlaysDemoNext != 0) {
                scene->step = TITLE_STEP_DEMO;
            } else {
                scene->step = TITLE_STEP_REPLAY;
            }
            attractPlaysDemoNext = attractPlaysDemoNext ^ 1;
#else // the demos stay on the title screen and start the sound again
            scene->voiceFade = 8;
            scene->titleVoice = sndFXStartEx(SFX_TITLE, 0x6E, 0xFF, 0);
#endif
        }
        if (scene->step != TITLE_STEP_PRESS) {
            UI_RECORD(item, REC_TITLE_ARTWORK)->playMode = UI_PLAY_STOP;
            UI_RECORD(item, REC_TITLE_LOGO)->playMode = UI_PLAY_STOP;
            UI_RECORD(item, REC_TITLE_FADE)->frame = 0;
#if VERSION >= VERSION_JP // the demos take the artwork's colour from the fading record
            UI_RECORD(item, REC_TITLE_FADE)->playMode = UI_PLAY_FORWARD;
#else
            UI_RECORD(item, REC_TITLE_FADE)->flags |= UI_FLAG_VISIBLE;
#endif
        }
        break;
    case TITLE_STEP_START:
    case TITLE_STEP_REPLAY:
    case TITLE_STEP_DEMO:
#if VERSION < VERSION_JP // in the demos the other two records take their colour from the fading one
        color = getUIPartColor(item, REC_TITLE_FADE, 0, UI_FRAME_NUMBER(UI_RECORD(item, REC_TITLE_FADE)->frame));
        UI_RECORD(item, REC_TITLE_ARTWORK)->rgba = color;
        UI_RECORD(item, REC_TITLE_LOGO)->rgba = color;
#endif
        if (sndFXCheck(scene->titleVoice) != SND_ID_ERROR) {
            if (scene->voiceFade > 0) {
                if (sndFXCtrl(scene->titleVoice, 7, (u8)((--scene->voiceFade * 0x6E) / 8)) != 0) {
                    break;
                }
            }
            if (scene->voiceFade >= 0) {
                scene->voiceFade = -1;
                sndFXKeyOff(scene->titleVoice);
            }
        }
        if (UI_FRAME_NUMBER(UI_RECORD(item, REC_TITLE_FADE)->frame) == 0x14) {
            removeGraphicsElementFromScene((DrawingSceneStruct*)item);
            switch (scene->step) {
            case TITLE_STEP_START:
                popSoundGroupChecked();
                freeAudioFile(0x2F);
                freeAlignedMemoryBlock(scene->bootTextures);
#if VERSION < VERSION_JP // the demos also free the artwork screen's data
                unregisterUIContainer(0x19);
                freeAlignedMemoryBlock(scene->artworkTextures);
#endif
                unregisterUIContainer(0x16);
                freeAlignedMemoryBlock(scene->titleTextures);
                freeAlignedMemoryBlock(scene->drawItems);
                scene->result = BOOT_RESULT_START_PRESSED;
                break;
            case TITLE_STEP_REPLAY:
                scene->result = BOOT_RESULT_REPLAY_MOVIE;
                break;
            case TITLE_STEP_DEMO:
                popSoundGroupChecked();
                freeAudioFile(0x2F);
                popSoundGroupChecked();
                freeAudioFile(0x25);
                freeAlignedMemoryBlock(scene->bootTextures);
#if VERSION < VERSION_JP // the demos also free the artwork screen's data
                unregisterUIContainer(0x19);
                freeAlignedMemoryBlock(scene->artworkTextures);
#endif
                unregisterUIContainer(0x16);
                freeAlignedMemoryBlock(scene->titleTextures);
                freeAlignedMemoryBlock(scene->drawItems);
                scene->result = BOOT_RESULT_DEMO_MATCH;
                break;
            }
            removeCurrentDrawingItem();
        }
        break;
    }
}

void bootScenes_updateTitleScreen(void) {
    BootScene* scene = (BootScene*)currentDrawingItem;
    DrawingSceneStruct* node;

    if (g_FileLoader.aramCachePending == 0 && scene->step != TITLE_STEP_DEMO) {
        updateFileLoadQueue();
    }

    switch (scene->step) {
    case TITLE_STEP_SETUP:
        if (scene->state != 0) {
            node = insertSceneTask(titleScreenUITask, currentDrawingItem->priority);
            addGraphicsElementToScene(node, titleScreenUIRecords);
            changeScene(SCENE_TRANSITION_FADE_OUT, 0);
            scene->fade = 0;
            scene->timer = 1;
            scene->step++;
        }
        break;
    case TITLE_STEP_REPLAY:
        if (((BootScene*)currentDrawingItem)->result != BOOT_RESULT_RUNNING) {
            scene->step = BOOT_MOVIE_STEP_INIT;
            currentDrawingItem->func = initBootSequence;
        }
        break;
    case TITLE_STEP_START:
#if VERSION < VERSION_JP // in the demos this switches on the reset after a minute without input
        g_System._24 = 1;
#endif
    case TITLE_STEP_DEMO:
        if (((BootScene*)currentDrawingItem)->result != BOOT_RESULT_RUNNING) {
            scene->step = 0;
            currentDrawingItem->func = bootScenes_removeWhenResultRead;
        }
        break;
    }
}

void bootScenes_updateLogos(void) {
    BootScene* scene = (BootScene*)currentDrawingItem;
    s16 state = scene->step;
    BOOL updateLoads = TRUE;

    switch (state) {
    case BOOT_LOGO_RED_IN:
#if VERSION >= VERSION_US
        enableReset();
        g_System.resetAllowed = 1;
#endif
    case BOOT_LOGO_CENTER_IN:
    case BOOT_LOGO_LAST_IN:
        if (++scene->fade == BOOT_FADE_FRAMES) {
            scene->timer = BOOT_FPS;
            scene->step++;
        }
        break;
    case BOOT_LOGO_RED_HOLD:
    case BOOT_LOGO_CENTER_HOLD:
    case BOOT_LOGO_LAST_HOLD:
        if (scene->timer != 0) {
            scene->timer--;
        } else {
            scene->step++;
        }
        break;
    case BOOT_LOGO_LAST_OUT:
        updateLoads = FALSE;
    case BOOT_LOGO_RED_OUT:
    case BOOT_LOGO_CENTER_OUT:
        if (scene->fade != 0) {
            scene->fade--;
            updateLoads = TRUE;
        } else if (state != BOOT_LOGO_LAST_OUT || g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            scene->step++;
        }
        break;
    }

    if (updateLoads) {
        updateFileLoadQueue();
    }
    if (scene->step == BOOT_LOGO_DONE) {
        scene->timer = 0;
        scene->step = BOOT_MOVIE_STEP_INIT;
#if VERSION < VERSION_EU
        setBlackScreenCallback(applyRenderMode);
#endif
        currentDrawingItem->func = DEMO_VALUE(bootScenes_updateTitleScreen, initBootSequence); // the demos skip the movie
    } else {
        switch (scene->step) {
        case BOOT_LOGO_LAST_IN:
        case BOOT_LOGO_LAST_HOLD:
        case BOOT_LOGO_LAST_OUT:
            QUEUE_LOGO(BOOT_DRAW_LAST_LOGO, 0);
            break;
        case BOOT_LOGO_CENTER_IN:
        case BOOT_LOGO_CENTER_HOLD:
        case BOOT_LOGO_CENTER_OUT:
            QUEUE_LOGO(BOOT_DRAW_CENTERED_LOGO, 2);
            break;
        case BOOT_LOGO_RED_IN:
        case BOOT_LOGO_RED_HOLD:
        case BOOT_LOGO_RED_OUT:
            QUEUE_LOGO(BOOT_DRAW_RED_LOGO, 1);
            break;
        }
    }
}

#if VERSION >= VERSION_JP // the demos have no health warning
void bootScenes_updateHealthWarning(void) {
    BootScene* scene = (BootScene*)currentDrawingItem;

    updateFileLoadQueue();
    switch (scene->step) {
    case BOOT_HEALTH_FADE_IN:
        if (++scene->fade == BOOT_FADE_FRAMES) {
            scene->timer = BOOT_HEALTH_HOLD_FRAMES;
            scene->step++;
        }
        break;
    case BOOT_HEALTH_WAIT:
        if (scene->timer-- == 0) {
#if VERSION >= VERSION_EU
            healthWarningShown = TRUE;
#endif
#if VERSION >= VERSION_US
            enableReset();
            g_System.resetAllowed = 1;
#endif
            scene->timer = BOOT_HEALTH_TIMEOUT - (US_JP(BOOT_FADE_FRAMES, 0) + BOOT_HEALTH_HOLD_FRAMES);
            scene->step++;
        }
        break;
    case BOOT_HEALTH_PROMPT_IN:
    case BOOT_HEALTH_PROMPT_OUT:
        if (scene->step == BOOT_HEALTH_PROMPT_IN && ++scene->promptFade == BOOT_FADE_FRAMES) {
            scene->step = BOOT_HEALTH_PROMPT_OUT;
        } else if (scene->step == BOOT_HEALTH_PROMPT_OUT && --scene->promptFade == 0) {
            scene->step = BOOT_HEALTH_PROMPT_IN;
        }
        if (--scene->timer == 0 || g_PadInput[0].hold != 0) {
            scene->step = BOOT_HEALTH_FADE_OUT;
        }
        break;
    case BOOT_HEALTH_FADE_OUT:
        if (--scene->fade == 0) {
            scene->step = BOOT_LOGO_RED_IN;
            currentDrawingItem->func = bootScenes_updateLogos;
        }
        break;
    }

    DRAW_ITEM(scene)->mode = BOOT_DRAW_HEALTH_WARNING;
    DRAW_ITEM(scene)->textures = scene->bootTextures->textures;
    DRAW_ITEM(scene)->textureIndex = EU_US_JP(4, 6, 4);
    DRAW_ITEM(scene)->alpha = (f32)scene->fade / (f32)BOOT_FADE_FRAMES;
    DRAW_ITEM(scene)->promptTextureIndex = EU_US_JP(5, 7, 5);
    DRAW_ITEM(scene)->promptAlpha = ((f32)scene->promptFade / (f32)BOOT_FADE_FRAMES) * (f32)scene->fade / (f32)BOOT_FADE_FRAMES;
    DRAW_ITEM(scene)->node.link = 0;
    DRAW_ITEM(scene)->node.func = bootScenes_draw;
    addDrawCallback(0, &DRAW_ITEM(scene)->node);
}
#endif

void bootScenes_load(void) {
    BootScene* scene = (BootScene*)currentDrawingItem;
    BootTextureFile* file;

    switch (scene->step) {
    case BOOT_LOAD_START:
        if ((scene->fadeInRequested = sceneTransition.covered) != 0) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
        }
        GXSetCopyClear(bootClearColor, 0xFFFFFF);
        scene->timer = 0;
        scene->drawItems = allocateAlignedMemoryBlock(0x20, sizeof(BootDrawItem) * 2);
        scene->titleTextures = allocateAlignedMemoryBlock(0x20, titleScreenTexturesFileDescriptor.flagsAndSize & 0x0FFFFFFF);
        ARAMTransfer(&titleScreenTexturesFileDescriptor, (s32)scene->titleTextures, 0, 0);
        scene->step++;
    case BOOT_LOAD_WAIT_TITLE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            file = scene->titleTextures;
            file->textures = (TextureRecord*)((uptr)file->textures + (uptr)file);
            file = scene->titleTextures;
            file->layout = (void*)((uptr)file->layout + (uptr)file);
            registerUIContainer(scene->titleTextures->layout, (TextureHeader*)scene->titleTextures->textures, 0x16);
#if VERSION < VERSION_JP // only the demos have the artwork screen
            scene->artworkTextures = allocateAlignedMemoryBlock(0x20, artworkTexturesFileDescriptor.flagsAndSize & 0x0FFFFFFF);
            ARAMTransfer(&artworkTexturesFileDescriptor, (s32)scene->artworkTextures, 0, 0);
            scene->step++;
        }
        break;
    case BOOT_LOAD_WAIT_ARTWORK:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            file = scene->artworkTextures;
            file->textures = (TextureRecord*)((uptr)file->textures + (uptr)file);
            file = scene->artworkTextures;
            file->layout = (void*)((uptr)file->layout + (uptr)file);
            registerUIContainer(scene->artworkTextures->layout, (TextureHeader*)scene->artworkTextures->textures, 0x19);
#endif
            scene->bootTextures = allocateAlignedMemoryBlock(0x20, bootScreensFileDescriptor.flagsAndSize & 0x0FFFFFFF);
            ARAMTransfer(&bootScreensFileDescriptor, (s32)scene->bootTextures, 0, 0);
            scene->step++;
        }
        break;
    case BOOT_LOAD_WAIT_BOOT:
        if (scene->timer != 0) {
            scene->timer--;
            break;
        }
        if (scene->fadeInRequested != 0 && sceneTransition.done == 0) {
            break;
        }
        if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
            break;
        }
#if VERSION < VERSION_EU
        if (g_System.bootEntry == BOOT_ENTRY_COLD || g_System.bootEntry == BOOT_ENTRY_RESET) {
            setBlackScreenCallback((void (*)(s32))setBootVideoMode);
        }
#endif
        titleSoundGroupRequest.task = currentDrawingItem;
        requestAudioGroupLoad(&titleSoundGroupRequest);
        file = scene->bootTextures;
        file->textures = (TextureRecord*)((uptr)file->textures + (uptr)file);
        convertTextureHeader(scene->bootTextures->textures);
        scene->step = 0;
        scene->fade = 0;
        scene->promptFade = 0;
        switch (g_System.bootEntry) {
        case BOOT_ENTRY_COLD:
#if VERSION >= VERSION_JP // the demos have no health warning
            currentDrawingItem->func = bootScenes_updateHealthWarning;
            break;
#endif
        case BOOT_ENTRY_RESET:
            currentDrawingItem->func = bootScenes_updateLogos;
            break;
        case BOOT_ENTRY_TITLE:
            currentDrawingItem->func = bootScenes_updateTitleScreen;
            break;
#if VERSION < VERSION_JP // only the demos have the artwork screen
        case BOOT_ENTRY_ARTWORK:
            currentDrawingItem->func = bootScenes_updateArtwork;
            break;
#endif
        }
        break;
    }
}

#if VERSION < VERSION_EU
void setBootVideoMode(BOOL progressive) {
    if (progressive) {
        currentVideoMode = &videoModeProgressive;
    } else {
        currentVideoMode = &videoModeInterlaced;
    }
    VIConfigure(currentVideoMode);
    VIFlush();
    VIWaitForRetrace();
    VIWaitForRetrace();
}
#endif

DrawingSceneStruct* startBootScenes(void) {
    return insertSceneTask(bootScenes_load, currentDrawingItem->priority);
}
