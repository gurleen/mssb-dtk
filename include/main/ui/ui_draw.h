#ifndef __UI_UI_DRAW_H_
#define __UI_UI_DRAW_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "main/ui/ui_records.h"
#include "main/ui/bezier.h"
#include "main/graphics/sprt.h"

struct UIKeyframe;

/* A layout's element table lists its elements, and each element lists its parts, in the same form.
 * relocateUILayout turns the entries from offsets into pointers. */
typedef struct UIPointerTable {
    /* 0x0 */ u32 count; // bit 31 in an element: run its attach callbacks, do not draw it
    /* 0x4 */ u32 _4;
    /* 0x8 */ void* entries[1];
} UIPointerTable;

/* The layout a TextureContainerSlot points at (+0x38). */
#define UI_LAYOUT_ANIM_RECORDS 0 // UIAnimRecord records

typedef struct UILayout {
    /* 0x0 */ u16 width;       // top-level records are centred by half of these
    /* 0x2 */ u16 height;
    /* 0x4 */ u8 _4;
    /* 0x5 */ u8 recordWords;  // size of a full UIKeyframe record
    /* 0x6 */ u16 format;      // UI_LAYOUT_ANIM_RECORDS, else UIKeyframe records
    /* 0x8 */ u8* elementTable; // a UIPointerTable; typing it changes the address code
    /* 0xC */ struct UIColorTable* colorTable; // the corner colours of drawUIAnimElement's records
} UILayout;

/* The sprite handed to the draw callback, which returns whether to draw it as well. */
typedef struct UISprite {
    /* 0x00 */ union {
        SpriteVertex verts[4];
        struct {
            /* 0x00 */ Mtx mtx;
            /* 0x30 */ u8 _30[0x10];
            /* 0x40 */ f32 edgeRadius;
            /* 0x44 */ f32 radius;
            /* 0x48 */ u32 colors[2];
            /* 0x50 */ s16 pivotX;
            /* 0x52 */ s16 pivotY;
            /* 0x54 */ u8 segments;
            /* 0x55 */ u8 arcSegments;
        } disc;
    } u;
    /* 0x58 */ u8 _58[0xC];
    /* 0x64 */ Mtx* attachMtx; // with attachColor and attachPath, for attachCallback
    /* 0x68 */ UIColor attachColor;
    /* 0x6C */ s16* attachPath; // {element index, part index}
    /* 0x70 */ TextureHeader* textures; // NULL for a disc
    /* 0x74 */ u8 _74[0x4];
    /* 0x78 */ struct UIAnimRecord* animRecord; // set by the UIAnimRecord layouts only
    /* 0x7C */ u16 flags;
    /* 0x7E */ u8 isDisc;
    /* 0x7F */ u8 _7F;
    /* 0x80 */ u8 _80[0x4];
    /* 0x84 */ u32 (*drawCallback)(struct UISprite* sprite); // nothing sets it
    /* 0x88 */ UIAttachCallback attachCallback;
    /* 0x8C */ u8 _8C[0x4];
} UISprite; // size 0x90

extern UISprite uiSprite;

int runUIElementAttachCallbacks(u32* frame, struct UILayout* layout, int elementIndex, Mtx mtx, u32 flagBits, u32 tint, u32* keyPayload, s16* path);
s32 drawUIKeyframeElement(u32* frame, struct UILayout* layout, int elementIndex, Mtx mtx, u32 flagBits, u32 tint, u32* keyPayload, TextureHeader* textures);
s32 drawUIAnimElement(u32* frame, struct UILayout* layout, int elementIndex, Mtx mtx, u32 flagBits, u32 tint, u32* keyPayload, TextureHeader* textures);
s32 drawUIElement(u32* frame, UILayout* layout, int elementIndex, Mtx mtx, u32 flagBits, u32 tint, u32* keyPayload,
                    TextureHeader* textures);
void setUIPartField(UILayout* layout, u8* part, const void* data, u32 offset, u32 size);
void SetSpriteRect(struct UIKeyframe* key, TextureHeader* textures, Mtx mtx, s32* corners, u32 flagBits);
void AddVec2iToQuad(f32* quad, Mtx mtx, s32* vec2i);

// What getUIPartRecord fills in for one frame of a layout element. The callers' stack frames put the
// size between 0x4C and 0x54 bytes; test_scenes spriteView_update's frame pins it at 0x50.
typedef struct LayoutFrameInfo {
    /* 0x00 */ u8 _00[0x4];
    /* 0x04 */ u8 mode; // UIKeyframe.mode, 0 draws nothing
    /* 0x05 */ u8 _05;
    /* 0x06 */ u16 textureIndex;
    /* 0x08 */ u8 _08[0xC];
    /* 0x14 */ s16 x;
    /* 0x16 */ s16 y;
    /* 0x18 */ u8 _18[0x4];
    /* 0x1C */ u32 color;
    /* 0x20 */ u8 _20[0x30];
} LayoutFrameInfo;

u32 getUIPartRecord(void* layout, u32 element, u32 part, int frame, LayoutFrameInfo* out);

extern u8 uiDrawingWorldSpace;
extern f32 uiPlaneDistance;
extern f32 uiDesignDistance;
void getSinCos(f32 angle, f32* out);

#endif // !__UI_UI_DRAW_H_
