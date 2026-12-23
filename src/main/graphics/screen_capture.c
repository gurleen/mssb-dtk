#include "main/graphics/screen_capture.h"
#include "main/system/scene_task_list.h"
#include "main/graphics/graphic.h"
#include "main/graphics/sprt.h"
#include "main/system/video_rate.h"
#include "Dolphin/GX/GXFrameBuffer.h"
#include "Dolphin/GX/GXMisc.h"
#include "Dolphin/OS/OSThread.h"
#include "main/text/text.h"
#include <string.h>
#include "main/system/main.h"
#include "Dolphin/GX/GXFifo.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"

// 0x80039AA8-0x8003A37C: one translation unit (docs/splits.md, 2026-11-21):
// the UI screen-capture texture (a 640x480 copy of the frame buffer) and the
// full-screen blur/echo overlay drawn from it.

typedef struct UITextureObj {
    /* 0x00 */ void* data;
    /* 0x04 */ u32 _04;
    /* 0x08 */ u16 height;
    /* 0x0A */ u16 width;
    /* 0x0C */ u32 _0C;
    /* 0x10 */ u32 _10;
    /* 0x14 */ u32 format;
    /* 0x18 */ u32 _18;
    /* 0x1C */ u32 _1C;
} UITextureObj; // size 0x20

typedef struct CaptureNode {
    /* 0x00 */ DrawCallbackNode node;
    /* 0x08 */ UIBlurState state;
} CaptureNode; // size 0x28


// The screen that menus and text are laid out on.
#define UI_SCREEN_HEIGHT 448
// The height that is captured. The European release reads it from a table, as the height it uses for the 3D view and
// text differs between 50 and 60 Hz.
#if VERSION >= VERSION_EU
#define CAPTURE_HEIGHT screenHeights[videoIs50Hz][0]
#else
#define CAPTURE_HEIGHT GAME_SCREEN_HEIGHT
#endif

/* The UI capture: a copy of the frame buffer, 640 x 480 (528 in Europe), 2 bytes a texel (RGB565). */
#define UI_CAPTURE_TEXTURE_SIZE (640 * EU_VALUE(528, 480) * 2)
static u8 UITexture[UI_CAPTURE_TEXTURE_SIZE] __attribute__((aligned(32)));
UIBlurState screenBlurState;
void captureFrameCallback(DrawCallbackNode* node);

UITextureObj uiTextureObj = {UITexture, 0, GAME_SCREEN_HEIGHT, GAME_SCREEN_WIDTH, 0x101, 0, GX_TF_RGB565, 0, 0};

struct {
    CaptureNode nodes[2];
    u8 _50[0x10];
} captureCallbackNodes = {
    {
        {{0, captureFrameCallback}},
        {{0, captureFrameCallback}},
    },
};

static inline void captureFrame(u16 width, u16 height) {
    GXSetTexCopySrc(0, 0, GAME_SCREEN_WIDTH, CAPTURE_HEIGHT);
    GXSetTexCopyDst(width, height, GX_TF_RGB565, width != GAME_SCREEN_WIDTH);
    GXCopyTex(UITexture, GX_FALSE);
    GXPixModeSync();
    uiTextureObj.width = width;
    uiTextureObj.height = height;
}

void* GetUITexture(void) {
    return UITexture;
}

void* getUITextureObj(void) {
    return &uiTextureObj;
}

void drawBlurOverlay(void) {
    SpriteVertex quad[4];
    f32 grid[9][9][2];
    s32 r;
    s32 mode;
    s32 c;
    u32 color;
    s32 i;
    s32 j;
    u16 x1;
    u16 y0;
    u16 x0;
    u16 y1;

    if (screenBlurState.flags & UI_BLUR_TINT) {
        color = (BE32(*(u32*)&screenBlurState.red) & 0xFFFFFF00) | screenBlurState.alpha;
    } else {
        color = 0xFFFFFF00;
    }
    selectSpriteRenderState(0xB);
    setSpriteZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    mode = SPRITE_BLEND_ALPHA;
    if (screenBlurState.textMode != 0) {
        mode = SPRITE_BLEND_DST_ALPHA;
    }
    setTextRenderingMode(mode);

    if (screenBlurState.flags & UI_BLUR_JITTER) {
        for (i = 0; i <= 8; i++) {
            for (j = 0; j <= 8; j++) {
                f32* pt = grid[i][j];
                f32 w;
                f32 h;
                f32 rnd;

                w = (640.0f * screenBlurState.scale) / 1280.0f;
                pt[0] = -w / 2.0f + w * (f32)j / 8.0f;
                h = (448.0f * screenBlurState.scale) / 1280.0f;
                pt[1] = -h / 2.0f + h * (f32)i / 8.0f;
                rnd = (f32)(rand() & 0xFF) / 255.0f;
                pt[0] += screenBlurState.scale * (screenBlurState.jitterX / 2.0f - screenBlurState.jitterX * rnd) / 1280.0f;
                if ((j == 0 && pt[0] > 0.0f) || (8 - j == 0 && pt[0] < 0.0f)) {
                    pt[0] *= -1.0f;
                }
                rnd = (f32)(rand() & 0xFF) / 255.0f;
                pt[1] += screenBlurState.scale * (screenBlurState.jitterY / 2.0f - screenBlurState.jitterY * rnd) / 1280.0f;
                if ((i == 0 && pt[1] > 0.0f) || (8 - i == 0 && pt[1] < 0.0f)) {
                    pt[1] *= -1.0f;
                }
            }
        }
        y1 = 0;
        for (r = 0; r < 8; r++) {
            y0 = y1;
            y1 = y0 + 0x80;
            x1 = 0;
            for (c = 0; c < 8; c++) {
                x0 = x1;
                x1 = x0 + 0x80;
                quad[0].pos.x = grid[r][c][0];
                quad[0].pos.y = grid[r][c][1];
                quad[0].pos.z = -screenBlurState.scale;
                quad[0].color = color;
                quad[0].s = x0;
                quad[0].t = y0;
                quad[1].pos.x = grid[r + 1][c][0];
                quad[1].pos.y = grid[r + 1][c][1];
                quad[1].pos.z = -screenBlurState.scale;
                quad[1].color = color;
                quad[1].s = x0;
                quad[1].t = y1;
                quad[2].pos.x = grid[r + 1][c + 1][0];
                quad[2].pos.y = grid[r + 1][c + 1][1];
                quad[2].pos.z = -screenBlurState.scale;
                quad[2].color = color;
                quad[2].s = x1;
                quad[2].t = y1;
                quad[3].pos.x = grid[r][c + 1][0];
                quad[3].pos.y = grid[r][c + 1][1];
                quad[3].pos.z = -screenBlurState.scale;
                quad[3].color = color;
                quad[3].s = x1;
                quad[3].t = y0;
                do {
                    DrawSprite_TexObj(quad, &uiTextureObj);
                    screenBlurState.repeat -= (screenBlurState.repeat != 0);
                } while (screenBlurState.repeat != 0);
            }
            if (y1 >= (screenBlurState.textureHeight << 10) / CAPTURE_HEIGHT) {
                break;
            }
        }
    } else {
        f32 w = (640.0f * screenBlurState.scale) / 1280.0f;
        f32 h = (448.0f * screenBlurState.scale) / 1280.0f;
        f32 halfW;
        f32 halfH;

        halfW = w / 2.0f;
        halfH = -h / 2.0f;
        quad[0].pos.x = -w / 2.0f;
        quad[0].pos.y = halfH;
        quad[0].pos.z = -screenBlurState.scale;
        quad[0].color = color;
        quad[0].s = 0;
        quad[0].t = 0;
        quad[1].pos.x = -w / 2.0f;
        quad[1].pos.y = halfH + (f32)screenBlurState.textureHeight * screenBlurState.scale / 1280.0f;
        quad[1].pos.z = -screenBlurState.scale;
        quad[1].color = color;
        quad[1].s = 0;
        quad[1].t = (screenBlurState.textureHeight << 10) / UI_SCREEN_HEIGHT;
        quad[2].pos.x = halfW;
        quad[2].pos.y = quad[1].pos.y;
        quad[2].pos.z = -screenBlurState.scale;
        quad[2].color = color;
        quad[2].s = 0x400;
        quad[2].t = (screenBlurState.textureHeight << 10) / UI_SCREEN_HEIGHT;
        quad[3].pos.x = halfW;
        quad[3].pos.y = halfH;
        quad[3].pos.z = -screenBlurState.scale;
        quad[3].color = color;
        quad[3].s = 0x400;
        quad[3].t = 0;
        do {
            DrawSprite_TexObj(quad, &uiTextureObj);
            screenBlurState.repeat -= (screenBlurState.repeat != 0);
        } while (screenBlurState.repeat != 0);
    }
}

void captureFrameCallback(DrawCallbackNode* node) {
    u8* n = (u8*)node;

    if (n[0x25] & 1) {
        captureFrame(*(u16*)(n + 0x18), *(u16*)(n + 0x1A));
    }
}

void captureBlurFrame(void) {
    OSThread* thread = OSGetCurrentThread();

    if (GXGetCurrentGXThread() == thread && (screenBlurState.flags & (UI_BLUR_CAPTURE_ONCE | UI_BLUR_CAPTURE_EVERY_FRAME))) {
        captureFrame(screenBlurState.width, screenBlurState.height);
    }
}

void captureFullFrame(void) {
    OSThread* thread = OSGetCurrentThread();

    if (GXGetCurrentGXThread() == thread) {
        captureFrame(GAME_SCREEN_WIDTH, CAPTURE_HEIGHT);
    }
}

void blurOverlayTask(void) {
    if (screenBlurState.flags & UI_BLUR_HALF_RES) {
        screenBlurState.width = (GAME_SCREEN_WIDTH / 2);
        screenBlurState.height = (CAPTURE_HEIGHT / 2);
        uiTextureObj.width = (GAME_SCREEN_WIDTH / 2);
        uiTextureObj.height = (CAPTURE_HEIGHT / 2);
    } else {
        screenBlurState.width = GAME_SCREEN_WIDTH;
        screenBlurState.height = CAPTURE_HEIGHT;
        uiTextureObj.width = GAME_SCREEN_WIDTH;
        uiTextureObj.height = CAPTURE_HEIGHT;
    }
    if ((screenBlurState.flags & (UI_BLUR_CAPTURE_ONCE | UI_BLUR_CAPTURE_EVERY_FRAME)) == UI_BLUR_CAPTURE_ONCE) {
        captureCallbackNodes.nodes[drawBufferIndex].state = screenBlurState;
        addDrawCallback(8, &captureCallbackNodes.nodes[drawBufferIndex].node);
    }
    drawBlurOverlay();
    removeCurrentDrawingItem();
}

void startScreenCaptureTask(void) {
    insertSceneTask(blurOverlayTask, 0x6001);
}

void initScreenBlur(void) {
    screenBlurState.flags = UI_BLUR_CAPTURE_ONCE;
    screenBlurState.alpha = 0x60;
    screenBlurState.scale = 30.0f;
    screenBlurState.jitterX = 1.0f;
    screenBlurState.jitterY = screenBlurState.jitterX;
    screenBlurState.width = (GAME_SCREEN_WIDTH / 2);
    screenBlurState.height = (CAPTURE_HEIGHT / 2);
    memset(UITexture, 0, UI_CAPTURE_TEXTURE_SIZE);
    screenBlurState.textureHeight = UI_SCREEN_HEIGHT;
    screenBlurState.red = 0xFF;
    screenBlurState.green = 0xFF;
    screenBlurState.blue = 0xFF;
}
