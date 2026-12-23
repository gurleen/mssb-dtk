#define SQRT2_LINKAGE static
#include <string.h>
#include "main/ui/spani_default.h"
#include "main/system/memory_stack.h"
#include "main/frontend/character_select.h"
#include "main/text/text.h"
#include "main/ui/ui_draw.h"
#include "main/ui/ui_keyframe.h"
#include "main/ui/bezier.h"
#include "main/graphics/camera_projection.h"
#include "main/graphics/screen_size.h"
#include "main/graphics/sprt.h"
#include "main/text/text_draw_conditional.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "Dolphin/os.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/graphics/texture_header.h"
#include "main/model/model.h"

/* One part of an element and its frames, as getUIPartRecord fills them in. */
typedef struct UIPart {
    /* 0x0 */ u16 count;
    /* 0x2 */ u16 subSize;
    /* 0x4 */ LayoutFrameInfo frames[1];
} UIPart;

#define ELEMENT_TABLE(slot) ((UIPointerTable*)((UILayout*)textureContainerSlots[slot].layout)->elementTable)

/* The sprite system takes one size per pass. rebalanceUIPassSizes keeps the passes at SPRITE_PASS_BUDGET
 * in total, and falls back to SPRITE_PASS_FALLBACK_SIZE per pass. */
#define SPRITE_PASS_COUNT 0x17
#define SPRITE_BUFFER_SIZE 0x45000
// Half the sprite buffer, the total the passes may take.
#define SPRITE_PASS_BUDGET (SPRITE_BUFFER_SIZE / 2)
// The budget split evenly over the passes.
#define SPRITE_PASS_FALLBACK_SIZE (SPRITE_PASS_BUDGET / SPRITE_PASS_COUNT)

static inline void* getTableEntry(UIPointerTable* table, int i) {
    void* entry = &table->entries[i];

    entry = *(void**)entry;
    return entry;
}

extern Mtx44 uiWorldProjection;
extern Mtx44 uiProjection;
extern u8 spriteBufferMemory[SPRITE_BUFFER_SIZE];

// The width the UI is laid out in.
#define UI_DESIGN_WIDTH 1280.0f
/* 2D projection matrices: identity, then x/y/z scaled by n / UI_DESIGN_WIDTH and z offset by -n, for n = 511, 2 and 256.5. */
static Mtx uiProjIdentity = {
    { 1.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 1.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 1.0f, 0.0f },
};
static Mtx uiProj511 = {
    { 511.0f / UI_DESIGN_WIDTH, 0.0f, 0.0f, 0.0f },
    { 0.0f, 511.0f / UI_DESIGN_WIDTH, 0.0f, 0.0f },
    { 0.0f, 0.0f, 511.0f / UI_DESIGN_WIDTH, -511.0f },
};
static Mtx uiProj2 = {
    { 2.0f / UI_DESIGN_WIDTH, 0.0f, 0.0f, 0.0f },
    { 0.0f, 2.0f / UI_DESIGN_WIDTH, 0.0f, 0.0f },
    { 0.0f, 0.0f, 2.0f / UI_DESIGN_WIDTH, -2.0f },
};
static Mtx uiProj256 = {
    { 256.5f / UI_DESIGN_WIDTH, 0.0f, 0.0f, 0.0f },
    { 0.0f, 256.5f / UI_DESIGN_WIDTH, 0.0f, 0.0f },
    { 0.0f, 0.0f, 256.5f / UI_DESIGN_WIDTH, -256.5f },
};

s32 loadingContainerTag = -1;
u32 uiDrawLoopEnd = TEXTURE_TAG_COUNT;

UIRecord* currentUIRecord;
u32 uiDrawLoopStart;
void* loadingContainerFile;
u8 loadingContainerSlot;
u8 uiContainerLoadStep;
// uiContainerLoadStep: loadUIContainer runs the three steps one per call, then starts over.
enum {
    UI_CONTAINER_LOAD_START = 0,   // find a slot, start the ARAM transfer
    UI_CONTAINER_LOAD_WAIT_FILE = 1, // wait for the disk load, then convert and relocate the layout
    UI_CONTAINER_LOAD_DONE = 2,      // the next call clears this and starts over
};


int attachUIChildren(UISprite* sprite, Mtx mtx) {
    UIRecord* child;

    for (child = currentUIRecord->firstChild; child != NULL; child = child->next) {
        if (child->parent->elementIndex == sprite->attachPath[0] && child->anchorSub == sprite->attachPath[1]) {
            PSMTXCopy(*sprite->attachMtx, child->anchor);
            child->drawColor.channels[0] = sprite->attachColor.channels[0] * ((u8*)&child->rgba)[0] / 255;
            child->drawColor.channels[1] = sprite->attachColor.channels[1] * ((u8*)&child->rgba)[1] / 255;
            child->drawColor.channels[2] = sprite->attachColor.channels[2] * ((u8*)&child->rgba)[2] / 255;
            child->drawColor.channels[3] = sprite->attachColor.channels[3] * ((u8*)&child->rgba)[3] / 255;
            child->attachedThisFrame = TRUE;
        }
    }
    return 0;
}

void removeGraphicsElementFromScene(DrawingSceneStruct* node) {
    MenuScene* scene = (MenuScene*)node;
    UIRecord* rec;
    int first = scene->firstHandle;
    int i;
    int j;

    for (i = 0; i < scene->handleCount; i++) {
        rec = (UIRecord*)graphicsRelatedArray[first + i].object;
        if (rec != NULL) {
            rec->flags = 0;
        }
    }
    i += first;
    for (j = first; i < UI_RECORD_COUNT; i++, j++) {
        graphicsRelatedArray[j].object = graphicsRelatedArray[i].object;
        graphicsRelatedArray[j].scene = graphicsRelatedArray[i].scene;
        if (graphicsRelatedArray[j].scene != 0) {
            ((MenuScene*)graphicsRelatedArray[j].scene)->firstHandle = j;
        }
    }
    for (; j < UI_RECORD_COUNT; j++) {
        graphicsRelatedArray[j].object = NULL;
        graphicsRelatedArray[j].scene = 0;
    }
}

void addGraphicsElementToScene(DrawingSceneStruct* node, UIRecordDescriptor* descriptors) {
    MenuScene* scene = (MenuScene*)node;
    GraphicsArrayEntry* first;
    int count = 0;
    UIRecordDescriptor* desc;
    int i;
    s32 j;

    for (i = 0; i < UI_RECORD_COUNT; i++) {
        if (graphicsRelatedArray[i].object == NULL) {
            scene->firstHandle = i;
            first = &graphicsRelatedArray[i];
            first->scene = (u32)node;
            break;
        }
    }
    desc = descriptors;
    while (1) {
        int handle = count + i;
        UIRecord* rec;
        int parent;

        if (desc->type == UI_DESC_END) break;
        graphicsRelatedArray[handle].object = (TextGraphicsObject*)allocateGraphicsSlot(desc);
        parent = desc->parent;
        rec = (UIRecord*)graphicsRelatedArray[handle].object;
        if (parent == UI_NO_PARENT || count == 0) {
            rec->parent = NULL;
        } else {
            rec->parent = (UIRecord*)first[parent].object;
            rec->next = rec->parent->firstChild;
            rec->parent->firstChild = rec;
        }
        for (j = 0; j < UI_OVERRIDE_COUNT; j++) {
            rec->textureOverride[j] = UI_NO_OVERRIDE;
        }
        desc++;
        count++;
    }
    scene->handleCount = count;
}


UIRecord* allocateGraphicsSlot(UIRecordDescriptor* desc) {
    UIRecord* rec;
    s32 i;
    s32 slot;

    for (i = 0; i < UI_RECORD_COUNT; i++) {
        if (menuGraphicsStructures[i].flags == 0) {
            for (slot = 0; slot < TEXTURE_TAG_COUNT; slot++) {
                if (desc->tag == textureContainerTags[slot]) {
                    break;
                }
            }

            rec = &menuGraphicsStructures[i];
            rec->flags = 1;
            if (desc->type == UI_DESC_TEXT) {
                rec->flags |= UI_FLAG_TEXT;
            }

            rec->rgba = desc->rgba;
            rec->drawColor.rgba = desc->rgba;
            rec->elementIndex = desc->elementIndex;
            rec->layer = desc->layer;
            rec->textureSlot = slot;
            rec->pos.x = desc->pos.x;
            rec->pos.y = desc->pos.y;
            rec->pos.z = 0.0f;
            rec->worldScale = desc->worldScale;
            rec->worldSpace = desc->worldSpace;
            rec->next = NULL;
            rec->firstChild = NULL;
            rec->anchorSub = desc->anchorSub;
            rec->zPreset = desc->zPreset;

            if (desc->mode == 2) {
                rec->playMode = UI_PLAY_STOP;
            } else if (desc->mode == 3) {
                rec->playMode = UI_PLAY_FORWARD;
            } else {
                rec->playMode = desc->mode;
                rec->flags |= UI_FLAG_VISIBLE;
            }

            rec->frame = 0;
            rec->rate = 0x10000;
            rec->attachedThisFrame = FALSE;
            PSMTXIdentity(rec->localMtx);

            return rec;
        }
    }

    return NULL;
}


void updateAndDrawUIRecords(void) {
    UIRecord* rec;
    s32 i;
    s32 j;
    s32 k;
    u16 held;
    Mtx mtxB;
    u32 rgba;
    u8 result;
    LayoutFrameInfo* frame;
    Mtx* baseMtx;
    f32 scale;
    u32 arg6;
    Mtx mtxA;
    UIPart* part;

    if (g_PadInput[0].hold & INPUT_BUTTON_START) {
        held = g_PadInput[3].rep;
        if (held & INPUT_BUTTON_LEFT) {
            if ((s32)uiDrawLoopEnd > (s32)uiDrawLoopStart) {
                uiDrawLoopEnd--;
            }
        } else if (held & INPUT_BUTTON_RIGHT) {
            if ((s32)uiDrawLoopEnd < TEXTURE_TAG_COUNT) {
                uiDrawLoopEnd++;
            }
        }
        if (held & INPUT_BUTTON_DOWN) {
            if ((s32)uiDrawLoopStart > 0) {
                uiDrawLoopStart--;
            }
        } else if (held & INPUT_BUTTON_UP) {
            if ((s32)uiDrawLoopStart < (s32)uiDrawLoopEnd) {
                uiDrawLoopStart++;
            }
        }
    }

    setUIAttachCallback(attachUIChildren);

    rec = &menuGraphicsStructures[uiDrawLoopStart];
    i = (s32)uiDrawLoopStart;

    for (; i < (s32)uiDrawLoopEnd; rec++, i++) {
        if (rec->flags == 0) {
            continue;
        }
        if (!(rec->flags & UI_FLAG_VISIBLE)) {
            if (rec->flags & UI_FLAG_TEXT) {
                updateTextBlockFromRecord((TextGraphicsObject*)rec, 0);
            }
            continue;
        }
        if (rec->parent != NULL && !rec->attachedThisFrame) {
            if (rec->flags & UI_FLAG_TEXT) {
                updateTextBlockFromRecord((TextGraphicsObject*)rec, 0);
            }
            continue;
        }

        selectSpriteRenderState(rec->layer);

        if (rec->worldSpace != 0) {
            setCurrentSpriteProjection(uiWorldProjection, 0);
            baseMtx = &uiProjIdentity;
            setSpriteZPreset(rec->zPreset);
        } else {
            setCurrentSpriteProjection(uiProjection, 0);
            if (rec->layer == 0x15) {
                baseMtx = &uiProj256;
                uiPlaneDistance = 256.5f;
                setSpriteZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
            } else {
                if (rec->layer >= 0xf && rec->layer <= 0x16) {
                    uiPlaneDistance = 511.0f;
                    baseMtx = &uiProj511;
                } else {
                    uiPlaneDistance = 2.0f;
                    baseMtx = &uiProj2;
                }
                setSpriteZPreset(rec->zPreset);
            }
        }

        rec->trans.x = rec->pos.x;
        rec->trans.y = rec->pos.y;
        rec->trans.z = rec->pos.z;

        if (rec->worldSpace != 0) {
            scale = rec->worldScale;
            PSMTXScale(rec->localMtx, -scale, scale, 1.0f);
            PSMTXInverse(getDrawCamera(0)->view, mtxB);
            mtxB[2][3] = 0.0f;
            mtxB[1][3] = 0.0f;
            mtxB[0][3] = 0.0f;
            PSMTXConcat(mtxB, rec->localMtx, rec->localMtx);
            PSMTXTrans(mtxB, rec->trans.x, rec->trans.y, rec->trans.z);
            PSMTXConcat(mtxB, rec->localMtx, rec->localMtx);
            PSMTXConcat(getDrawCamera(0)->view, rec->localMtx, rec->localMtx);
            rec->drawColor.rgba = rec->rgba;
        } else {
            if (rec->parent == NULL) {
                rec->trans.x = rec->trans.x - (f32)(s32)((u32)((UILayout*)textureContainerSlots[rec->textureSlot].layout)->width >> 1);
                rec->trans.y = rec->trans.y - (f32)(s32)((u32)((UILayout*)textureContainerSlots[rec->textureSlot].layout)->height >> 1);
                rec->drawColor.rgba = rec->rgba;
                PSMTXIdentity(rec->anchor);
            }
            rec->trans.z = 0.0f;
            PSMTXTrans(rec->localMtx, rec->trans.x, rec->trans.y, 0.0f);
            PSMTXConcat(rec->anchor, rec->localMtx, rec->localMtx);
        }

        uiDrawingWorldSpace = rec->worldSpace;
        rgba = rec->drawColor.rgba;

        for (j = 0; j < UI_OVERRIDE_COUNT; j++) {
            if (rec->textureOverride[j] != UI_NO_OVERRIDE) {
                part = getTableEntry(getTableEntry(ELEMENT_TABLE(rec->textureSlot), rec->elementIndex), j);
                frame = part->frames;
                setUIPartField(textureContainerSlots[rec->textureSlot].layout, (u8*)part, &rec->textureOverride[j],
                            (uptr)&frame->textureIndex - (uptr)frame, sizeof(u16));
            }
        }

        if (rec->parent == NULL) {
            PSMTXConcat(*baseMtx, rec->localMtx, mtxA);
        } else {
            PSMTXCopy(rec->localMtx, mtxA);
        }

        currentUIRecord = rec;
        if (!(rec->flags & UI_FLAG_TEXT)) {
            result = drawUIElement(&rec->frame, textureContainerSlots[rec->textureSlot].layout, rec->elementIndex, mtxA, 0, rgba, &arg6,
                                    textureContainerSlots[rec->textureSlot].textures);
            rec->animResult = result;
        }

        rec->attachedThisFrame = FALSE;
        if (rec->playMode == UI_PLAY_FORWARD) {
            switch (rec->animResult) {
            case UI_ANIM_PLAYING:
                rec->frame += rec->rate;
                break;
            case UI_ANIM_RESTARTED:
                rec->frame = 0;
                break;
            case UI_ANIM_ENDED:
            case UI_ANIM_LOOPED:
                break;
            default:
                rec->frame += rec->rate;
                break;
            }
        } else if (rec->playMode == UI_PLAY_BACKWARD) {
            if (rec->frame > rec->rate) {
                rec->frame -= rec->rate;
            } else {
                rec->frame = 0;
            }
        }

        if (rec->flags & UI_FLAG_TEXT) {
            updateTextBlockFromRecord((TextGraphicsObject*)rec, 1);
        }
    }

    k = 1;
    do {
        selectSpriteRenderState(k);
        setSpriteZPreset(0);
        drawTextGroup(k);
        k++;
    } while (k < 9);
    selectSpriteRenderState(2);
}


void resetUIRecords(void) {
    int i;

    for (i = 0; i < UI_RECORD_COUNT; i++) {
        menuGraphicsStructures[i].parent = NULL;
        menuGraphicsStructures[i].next = NULL;
        menuGraphicsStructures[i].firstChild = NULL;
        menuGraphicsStructures[i].flags = 0;
        PSMTXIdentity(menuGraphicsStructures[i].localMtx);
        graphicsRelatedArray[i].object = NULL;
        graphicsRelatedArray[i].scene = 0;
    }
    resetScreenTextBlocks();
    messageBox.isOpen = 0;
}

static inline s8 findEmptyTextureContainerSlot(void) {
    u8 i;

    i = 0;
    while (1) {
        if (textureContainerSlots[i].buffer == NULL) {
            return i;
        }
        i++;
        if (i >= TEXTURE_SLOT_COUNT) {
            return -1;
        }
    }
}

void registerUIContainer(void* buffer, TextureHeader* textures, s32 id) {
    int slot = findEmptyTextureContainerSlot();

    if (slot == -1) {
        // BUG: prints the slot (always -1), not the id.
        OSReport(" SabNo = %d not to add  \n", slot);
        OSPanic("spani_default.c", EU_VALUE(0x4A1, DEMO_VALUE(0x49D, 0x49C)), "gasSpani No Empty \n");
    }
    textureContainerTags[slot] = id;
    textureContainerSlots[slot].buffer = buffer;
    textureContainerSlots[slot].textures = textures;
    textureContainerSlots[slot].layout = buffer;
    convertTextureHeader(textureContainerSlots[slot].textures);
    relocateUILayout(textureContainerSlots[slot].layout);
}

s32 loadUIContainer(void *arg0, s32 arg1) {
    u8 loaded = 0;

    if (uiContainerLoadStep == UI_CONTAINER_LOAD_DONE) {
        uiContainerLoadStep = UI_CONTAINER_LOAD_START;
        loadingContainerFile = NULL;
        loadingContainerTag = -1;
    }

    switch (uiContainerLoadStep) {
    case UI_CONTAINER_LOAD_START:
        loadingContainerSlot = findEmptyTextureContainerSlot();
        // BUG: loadingContainerSlot is a u8, so a full table (255) is never caught.
        if (loadingContainerSlot == -1) {
            OSReport(" SabNo = %d not to add  \n", loadingContainerSlot);
            OSPanic("spani_default.c", EU_VALUE(0x45F, DEMO_VALUE(0x45B, 0x45A)), "gasSpani No Empty \n");
        }
        textureContainerTags[loadingContainerSlot] = (u8)arg1;
        textureContainerSlots[loadingContainerSlot].buffer = ARAMTransfer(arg0, 0, 0, 0);
        loadingContainerFile = arg0;
        loadingContainerTag = (u8)arg1;
        uiContainerLoadStep += 1;
        break;
    case UI_CONTAINER_LOAD_WAIT_FILE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            TextureContainerSlot *cur = textureContainerSlots;
            u8 *buf;
            void **layout;

            cur += loadingContainerSlot;
            buf = cur->buffer;
            layout = &cur->layout;
            cur->textures = (TextureHeader *)(buf + *(u32 *)buf);
            *layout = buf + *((u32 *)buf + 1);
            convertTextureHeader(cur->textures);
            relocateUILayout(*layout);
            loaded = 1;
            uiContainerLoadStep = uiContainerLoadStep + 1;
        }
        break;
    }

    return loaded;
}

static inline int findTextureContainerSlot(int id) {
    int i;

    /* Scans every tag, well past TEXTURE_SLOT_COUNT. */
    for (i = 0; i < TEXTURE_TAG_COUNT; i++) {
        if (id == textureContainerTags[i]) {
            return i;
        }
    }
    return -1;
}

void unregisterTransientUIContainers(void) {
    int id;
    int slot;

    for (id = 0; id < DEMO_VALUE(0x1A, 0x19); id++) {
        if ((u32)id > 1) {
            slot = findTextureContainerSlot(id);
            if (slot != -1) {
                textureContainerTags[slot] = -1;
                textureContainerSlots[slot].buffer = NULL;
                textureContainerSlots[slot].textures = NULL;
                textureContainerSlots[slot].layout = NULL;
                PSMTXIdentity(textureContainerSlots[slot].mtx);
            }
        }
    }
}

void freeUIContainer(int id) {
    int slot = findTextureContainerSlot(id);

    if (slot != -1) {
        textureContainerTags[slot] = -1;
        freeMemoryBlock(textureContainerSlots[slot].buffer);
        textureContainerSlots[slot].buffer = NULL;
        textureContainerSlots[slot].textures = NULL;
        textureContainerSlots[slot].layout = NULL;
        PSMTXIdentity(textureContainerSlots[slot].mtx);
    }
}

void unregisterUIContainer(int id) {
    int slot = findTextureContainerSlot(id);

    if (slot != -1) {
        textureContainerTags[slot] = -1;
        textureContainerSlots[slot].buffer = NULL;
        textureContainerSlots[slot].textures = NULL;
        textureContainerSlots[slot].layout = NULL;
        PSMTXIdentity(textureContainerSlots[slot].mtx);
    }
}

int getUIContainerSlot(int id) {
    int i;

    for (i = 0; i < TEXTURE_TAG_COUNT; i++) {
        if (id == textureContainerTags[i]) {
            return i;
        }
    }
    return -1;
}

void clearUIRecordFlags(int handle) {
    menuGraphicsStructures[handle].flags = 0;
}

void clampUIRecordFrame(int frame, int handle) {
    if (menuGraphicsStructures[handle].frame > (u32)UI_FRAME(frame)) {
        menuGraphicsStructures[handle].frame = UI_FRAME(frame);
        menuGraphicsStructures[handle].playMode = UI_PLAY_STOP;
    }
}

LayoutFrameInfo* getUIPartFrame(int id, int handle, u16 index, s16 partSel) {
    int slot = findTextureContainerSlot(id);
    u32 n;
    UIPart** partPtr;
    LayoutFrameInfo* frame;
    UIPointerTable* element;
    UIPart* part;
    s32 count;

    if (slot == -1) {
        OSPanic("spani_default.c", EU_VALUE(0x321, DEMO_VALUE(0x31D, 0x31C)), "It is a number not registered. \n");
    }
    n = menuGraphicsStructures[handle].elementIndex;
    element = ELEMENT_TABLE(slot)->entries[n];
    n = element->count;
    n--;
    partPtr = (UIPart**)&element->entries[n];
    if (partSel == -1) {
        UIPart* lastPart = *partPtr;
        s32 left = lastPart->count;

        frame = &lastPart->frames[left];
        do {
            frame--;
        } while (--left != 0);
        return &frame[index];
    }
    do {
        part = *partPtr;
        partPtr--;
        count = part->count;
        frame = &part->frames[count];
        do {
            if (n == partSel) {
                goto found;
            }
            frame--;
        } while (--count != 0);
    } while (--n != 0);
found: // breaking out of both loops does not match
    if (count != 0) {
        do {
            frame--;
        } while (--count != 0);
    }
    return frame;
}

void moveUIRecordToPart(void* scene, int handle, u32 part, int handle2) {
    LayoutFrameInfo info;
    UIRecord* rec = UI_RECORD((MenuScene*)scene, handle);

    getUIPartRecord(textureContainerSlots[rec->textureSlot].layout, rec->elementIndex, part, UI_FRAME_NUMBER(rec->frame), &info);
    {
        s16 x = info.x;
        s16 y = info.y;
        UI_RECORD((MenuScene*)scene, handle2)->pos.x = x;
        UI_RECORD((MenuScene*)scene, handle2)->pos.y = y;
    }
}

u32 getUIPartColor(void* scene, int handle, u32 part, int frame) {
    LayoutFrameInfo info;
    UIRecord* rec = UI_RECORD((MenuScene*)scene, handle);

    getUIPartRecord(textureContainerSlots[rec->textureSlot].layout, rec->elementIndex, part, frame, &info);
    return info.color;
}

void getUIPartPosition(void* scene, int handle, u32 part, int frame, s16* outX, s16* outY) {
    LayoutFrameInfo info;
    UIRecord* rec = UI_RECORD((MenuScene*)scene, handle);

    getUIPartRecord(textureContainerSlots[rec->textureSlot].layout, rec->elementIndex, part, frame, &info);
    *outX = info.x;
    *outY = info.y;
}

void clearUITextureOverrides(void* scene, int handle) {
    s32 i;

    for (i = 0; i < UI_OVERRIDE_COUNT; i++) {
        UI_RECORD((MenuScene*)scene, handle)->textureOverride[i] = UI_NO_OVERRIDE;
    }
}

static inline u16 getFrameTexture(int slot, int element, int frame) {
    LayoutFrameInfo info;

    if (getUIPartRecord(textureContainerSlots[slot].layout, element, 0, frame, &info)) {
        return info.textureIndex;
    }
    return 0;
}

void overrideUIPartTexture(void* scene, int handle, u32 part, u32 element, int frame) {
    u16 texture;
    u16* overrides;

    if (part < UI_OVERRIDE_COUNT) {
        texture = getFrameTexture(UI_RECORD((MenuScene*)scene, handle)->textureSlot, element, frame);
        overrides = UI_RECORD((MenuScene*)scene, handle)->textureOverride;
        overrides[part] = texture;
    }
}

static inline u32 getFrameColor(int slot, int element, int frame) {
    LayoutFrameInfo info;

    if (getUIPartRecord(textureContainerSlots[slot].layout, element, 0, frame, &info)) {
        return info.color;
    }
    return 0;
}

void setUIPartTextureFromElement(DrawingSceneStruct* node, int slot, int handle, int elementBase, int state) {
    UIRecord* record;
    UIPart* part;
    u16 texture;
    int textureSlot;
    u16 element;
    LayoutFrameInfo* frame;

    record = UI_RECORD((MenuScene*)node, slot);
    element = record->elementIndex;
    textureSlot = record->textureSlot;
    texture = getFrameTexture(textureSlot, elementBase, state);
    part = getTableEntry(getTableEntry(ELEMENT_TABLE(textureSlot), element), handle);
    frame = part->frames;
    setUIPartField(textureContainerSlots[textureSlot].layout, (u8*)part, &texture, (uptr)&frame->textureIndex - (uptr)frame,
                sizeof(texture));
}

void setUIPartColorFromElement(DrawingSceneStruct* node, int slot, int handle, int elementBase, int state) {
    UIRecord* record;
    UIPart* part;
    u32 color;
    void* layout;
    int textureSlot;
    u16 element;
    LayoutFrameInfo* frame;

    record = UI_RECORD((MenuScene*)node, slot);
    element = record->elementIndex;
    textureSlot = record->textureSlot;
    layout = textureContainerSlots[textureSlot].layout;
    color = getFrameColor(textureSlot, elementBase, state);
    part = getTableEntry(getTableEntry(ELEMENT_TABLE(textureSlot), element), handle);
    frame = part->frames;
    setUIPartField(layout, (u8*)part, &color, (uptr)&frame->color - (uptr)frame, sizeof(color));
}

void setUIPartTexture(int id, int handle, u16 value, s32 partSel) {
    LayoutFrameInfo* frame;
    u32 n;
    int slot = findTextureContainerSlot(id);
    UIPart** partPtr;
    UIPart* part;
    s32 count;
    UIPointerTable* element;

    if (slot == -1) {
        OSPanic("spani_default.c", EU_VALUE(0x163, 0x15E), "It is a number not registered. \n");
    }
    n = menuGraphicsStructures[handle].elementIndex;
    element = ELEMENT_TABLE(slot)->entries[n];
    n = element->count;
    n--;
    partPtr = (UIPart**)&element->entries[n];
    do {
        part = *partPtr;
        partPtr--;
        count = part->count;
        frame = &part->frames[count];
        do {
            count--;
            frame--;
            if (frame->mode != UI_KEYFRAME_NONE && n == partSel) {
                frame->textureIndex = value;
            }
        } while (count != 0);
    } while (--n != 0);
}

u16 getUIElementFrameTexture(int id, int handle, u16 index) {
    int slot = findTextureContainerSlot(id);
    s32 n;
    UIPart** partPtr;
    LayoutFrameInfo* frame;
    UIPointerTable* element;
    UIPart* part;
    s32 count;

    if (slot == -1) {
        OSPanic("spani_default.c", EU_VALUE(0x12F, 0x12A), "It is a number not registered. \n");
    }
    element = ELEMENT_TABLE(slot)->entries[handle];
    n = element->count;
    n--;
    partPtr = (UIPart**)&element->entries[n];
    do {
        part = *partPtr;
        partPtr--;
        count = part->count;
        frame = &part->frames[count];
        do {
            count--;
            frame--;
            if (count == index) {
                return frame->textureIndex;
            }
        } while (count != 0);
    } while (--n != 0);
    return 0;
}

/* .bss of this unit; defined here so MWCC emits them in address order. */
Mtx44 uiWorldProjection;
Mtx44 uiProjection;
u8 spriteBufferMemory[SPRITE_BUFFER_SIZE];
s16 textureContainerTags[TEXTURE_TAG_COUNT];

void setUIFrustumScale(f32 scale) {
    f32 inv;

    if (0.0f != scale) {
        inv = 1.0f / scale;
        C_MTXFrustum((f32(*)[4])uiWorldProjection, -FRUSTUM_HALF_HEIGHT * inv, FRUSTUM_HALF_HEIGHT * inv, 0.25f * inv, -0.25f * inv, 1.0f, 512.0f);
    }
}


void initUISystem(void) {
    s32 arr[SPRITE_PASS_COUNT];
    s32 i;

    C_MTXFrustum((f32(*)[4])uiProjection, -0.175f, 0.175f, -0.25f, 0.25f, 1.0f, 512.0f);
    for (i = 0; i < SPRITE_PASS_COUNT; i++) {
        switch (i) {
        case 12:
            arr[i] = 9;
            break;
        case 11:
            arr[i] = 0xA;
            break;
        case 10:
        case 13:
        case 14:
            arr[i] = 0xB;
            break;
        case 0:
            arr[i] = 0xD;
            break;
        default:
            arr[i] = 0xC;
            break;
        }
    }
    initSpriteSystem(spriteBufferMemory, SPRITE_BUFFER_SIZE, uiProjection, 0, SPRITE_PASS_COUNT, (u32*)arr, (u32*)0);
    setSpriteTexCoordShift(10);
    for (i = 0xD; i < SPRITE_PASS_COUNT; i++) {
        setSpriteLayerMode(i, 2);
    }
    for (i = 0; i < UI_RECORD_COUNT; i++) {
        textureContainerTags[i] = -1;
    }
    uiDrawingWorldSpace = 0;
    uiPlaneDistance = 2.0f;
    uiDesignDistance = 1280.0f;
    memset(menuGraphicsStructures, 0, sizeof(menuGraphicsStructures));
    uiSprite.drawCallback = NULL;
    uiSprite.attachCallback = NULL;
#if VERSION >= VERSION_EU
    setSpriteScissor(0, 0, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT);
#endif
}

/* Copies the SPRITE_PASS_COUNT per-pass sizes from src to dst and rebalances dst so the passes
 * total SPRITE_PASS_BUDGET. Over budget: shrinks the smallest non-zero passes first, falling
 * back to SPRITE_PASS_FALLBACK_SIZE per pass, and returns TRUE. Under budget: spreads the spare space
 * in multiples of 32, with the remainder going to pass 0. */
BOOL rebalanceUIPassSizes(s32* src, s32* dst) {
    s32 i;
    s32 sum;
    s32 diff;
    s32 over;
    s32 minVal;
    s32 minIdx;
    s32 take;

    memcpy(dst, src, SPRITE_PASS_COUNT * sizeof(s32));
    sum = 0;
    for (i = 0; i < SPRITE_PASS_COUNT; i++) {
        sum += src[i];
    }
    diff = SPRITE_PASS_BUDGET - sum;
    if (diff < 0) {
        over = -diff;
        do {
            minVal = 0x7FFFFFFF;
            for (i = 0; i < SPRITE_PASS_COUNT; i++) {
                if (dst[i] != 0 && minVal >= dst[i]) {
                    minIdx = i;
                    minVal = dst[i];
                }
            }
            take = dst[minIdx];
            if (over <= take) {
                take = over;
            }
            dst[minIdx] -= take;
            over -= take;
            if (over <= 0) {
                break;
            }
        } while (take != 0);
        if (over != 0) {
            for (i = 0; i < SPRITE_PASS_COUNT; i++) {
                dst[i] = SPRITE_PASS_FALLBACK_SIZE;
            }
        }
        return TRUE;
    }
    if (diff != 0) {
        sum = diff / SPRITE_PASS_COUNT / 32 * 32;
        for (i = 0; i < SPRITE_PASS_COUNT; i++) {
            dst[i] += sum;
        }
        diff -= sum * SPRITE_PASS_COUNT;
        dst[0] += diff;
    }
    return FALSE;
}
