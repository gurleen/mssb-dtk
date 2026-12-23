#include "main/model/objinit.h"
#include "main/model/actor_array.h"
#include "C3/anim.h"
#include "C3/geoPalette.h"
#include "C3/skinning.h"
#include "main/system/memory_stack.h"
#include "Dolphin/OS/OSError.h"
#include "string.h"
#include "C3/actor/act.h"

/* Size of each actor buffer in handItemActorBuffers (cf. ACTOR_BUFFER_SIZE for actorBuffers). */
#define OBJ_BUFFER_SIZE 0x1BC0

u8* actorBuffers[20];
u8* handItemActorBuffers[28];
u32 actorSize;
u32 lbl_803CBC58;

u8* f_InitDisplayObj(struct DODisplayObj* dispObj, DODisplayLayout* layout, u8* cursor);

#define OBJ_ALIGN32(size) (((size) + 0x1F) & ~0x1F)

static inline void* objAlloc(u8** cursor, u32 size) {
    void* block = *cursor;
    *cursor += size;
    return block;
}

static inline u8* getDisplayObj(struct DODisplayObj** obj, DODisplayDataPtr pal, u16 id, u8* cursor) {
    u8* next = cursor;
    u8** heap = &next;
    DODisplayLayout* layout;

    if (id >= pal->numDescriptors) {
        OSReport("Display object id %d is greater than number of objects %d", id, pal->numDescriptors);
        *obj = NULL;
        return cursor;
    }
    layout = pal->descriptorArray[id].layout;
    *obj = (struct DODisplayObj*)cursor;
    *heap += OBJ_ALIGN32(sizeof(struct DODisplayObj));
    *heap = f_InitDisplayObj(*obj, layout, *heap);
    return *heap;
}

u8* f_InitBone(sBone* parent, ActorBone* node, Actor* actor, u16* index, sBone* bones, u8* cursor) {
    sBone* bone;

    while (node != NULL) {
        bone = &bones[*index];
        bone->branch.Children = NULL;
        DSInsertBranchBelow(&actor->hierarchy, (Ptr)parent, (Ptr)bone);
        actor->boneArray[*index] = bone;

        bone->boneID = node->boneID;
        bone->inheritanceFlag = node->inheritanceFlag;
        bone->drawingPriority = node->drawingPriority;
        bone->orientationCtrl.type = 0;
        if (node->orientationCtrl != NULL) {
            bone->orientationCtrl = *node->orientationCtrl;
        }

        bone->dispObj = NULL;
        if (node->geoFileID != 0xFFFF) {
            cursor = getDisplayObj(&bone->dispObj, actor->pal, node->geoFileID, cursor);
        }

        bone->ownDispObj = bone->dispObj;
        bone->animPipe = NULL;
        bone->animationCtrl.type = 0;
        bone->blendFromCtrl.type = 0;
        bone->animPipe = (struct ANIMPipe*)cursor;
        cursor += 0x20;
        bone->animPipe->time = 0.0f;
        bone->animPipe->unk04 = 0.0f;
        bone->animPipe->speed = 1.0f;
        bone->animPipe->currentTrack = NULL;
        bone->animPipe->control = NULL;
        bone->animPipe->replaceHierarchyCtrl = 0;
        bone->animPipe->playForward = 1;
        bone->animPipe->loop = 1;
        bone->animPipe->cachedFrame = 0;

        bone->blendFlags = BONE_BLEND_LINEAR;
        bone->holdTranslation = 0;
        bone->mirrorTurnAxis = BONE_MIRROR_TURN_NONE;

        bone->forwardMtx = (MtxPtr)((u8*)actor->forwardMtxArray + *index * sizeof(Mtx));
        PSMTXIdentity(bone->forwardMtx);
        if (actor->skinObject != NULL) {
            bone->skinMtx = (MtxPtr)((u8*)actor->skinMtxArray + *index * sizeof(Mtx));
            PSMTXIdentity(bone->skinMtx);
            bone->orientationInvMtx = (MtxPtr)((u8*)actor->orientationInvMtxArray + *index * sizeof(Mtx));
            PSMTXIdentity(bone->orientationInvMtx);
            if (actor->skinObject->lightingData != NULL) {
                bone->skinInvTransposeMtx = (MtxPtr)((u8*)actor->skinInvTransposeMtxArray + *index * sizeof(Mtx));
                PSMTXIdentity(bone->skinInvTransposeMtx);
            } else {
                bone->skinInvTransposeMtx = NULL;
            }
        } else {
            bone->skinMtx = NULL;
            bone->orientationInvMtx = NULL;
            bone->skinInvTransposeMtx = NULL;
        }

        (*index)++;
        if (node->branch.Children != NULL) {
            cursor = f_InitBone(bone, (ActorBone*)node->branch.Children, actor, index, bones, cursor);
        }
        node = (ActorBone*)node->branch.Next;
    }
    return cursor;
}

u8* f_InitDisplayObj(struct DODisplayObj* dispObj, DODisplayLayout* layout, u8* cursor) {
    u8** heap = &cursor;
    u16 i;
    u32 count;

    if (layout->positionData != NULL) {
        dispObj->positionData = objAlloc(heap, OBJ_ALIGN32(sizeof(PositionData)));
        *dispObj->positionData = *layout->positionData;
    } else {
        dispObj->positionData = NULL;
    }
    if (layout->colorData != NULL) {
        dispObj->colorData = objAlloc(heap, OBJ_ALIGN32(sizeof(ColorData)));
        *dispObj->colorData = *layout->colorData;
    } else {
        dispObj->colorData = NULL;
    }
    if (layout->textureData != NULL && layout->numTextureChannels != 0) {
        dispObj->textureData = (TextureData*)*heap;
        count = layout->numTextureChannels;
        dispObj->numTextureChannels = count;
        *heap += OBJ_ALIGN32(count * sizeof(TextureData));
        for (i = 0; i < layout->numTextureChannels; i++) {
            dispObj->textureData[i] = layout->textureData[i];
        }
    } else {
        dispObj->textureData = NULL;
        dispObj->numTextureChannels = 0;
    }
    if (layout->lightingData != NULL) {
        dispObj->lightingData = objAlloc(heap, OBJ_ALIGN32(sizeof(LightingData)));
        *dispObj->lightingData = *layout->lightingData;
    } else {
        dispObj->lightingData = NULL;
    }
    if (layout->displayData != NULL) {
        dispObj->displayData = objAlloc(heap, OBJ_ALIGN32(sizeof(DisplayData)));
        *dispObj->displayData = *layout->displayData;
    } else {
        dispObj->displayData = NULL;
    }
    dispObj->visibility = TRUE;
    PSMTXIdentity(dispObj->worldMatrix);
    dispObj->sphereMapTexObj = NULL;
    dispObj->shadowTexObj = NULL;
    dispObj->sphereMapIntensity = layout->sphereMapIntensity;
    memcpy(&dispObj->maxX, layout->maxX, 4);
    memcpy(&dispObj->minX, layout->minX, 4);
    memcpy(&dispObj->maxY, layout->maxY, 4);
    memcpy(&dispObj->minY, layout->minY, 4);
    memcpy(&dispObj->maxZ, layout->maxZ, 4);
    memcpy(&dispObj->minZ, layout->minZ, 4);
    return cursor;
}

Actor* f_InitActorWithLayout(ActorLayout* layout, void* mem) {
    Actor* actor;
    u32 boneArraySize;
    u32 forwardSize;
    u32 skinSize;
    u32 orientationInvSize;
    u32 skinInvTransposeSize;
    u16 boneCount;
    u32 size;
    sBone* bones;
    Actor header;
    Mtx worldMtx;
    struct DODisplayObj** skin = &header.skinObject;

    boneCount = 0;
    skinSize = 0;
    orientationInvSize = 0;
    skinInvTransposeSize = 0;
    boneArraySize = OBJ_ALIGN32(layout->totalBones * sizeof(sBone*));
    forwardSize = OBJ_ALIGN32(layout->totalBones * sizeof(Mtx));

    if (layout->skinFileID != 0xFFFF) {
        mem = getDisplayObj(skin, (DODisplayDataPtr)layout->geoPaletteName, layout->skinFileID, mem);
        size = OBJ_ALIGN32(layout->totalBones * sizeof(Mtx));
        skinSize = size;
        orientationInvSize = size;
        if ((*skin)->lightingData != NULL) {
            skinInvTransposeSize = size;
        }
    }

    actor = (Actor*)mem;
    size = OBJ_ALIGN32(layout->totalBones * sizeof(sBone));
    mem = (u8*)mem + OBJ_ALIGN32(sizeof(Actor) + boneArraySize + forwardSize + skinSize + orientationInvSize +
                                skinInvTransposeSize + size);
    actor->boneArray = (sBone**)(actor + 1);
    actor->forwardMtxArray = (MtxPtr)((u8*)actor->boneArray + boneArraySize);
    actor->skinObject = *skin;
    actor->skHeader = NULL;
    PSMTXIdentity(worldMtx);
    actor->actorID = layout->actorID;
    actor->layout = layout;
    actor->totalBones = layout->totalBones;
    DSInitTree(&actor->hierarchy, NULL, (DSBranchPtr)4);
    DSInitList(&actor->drawPriorityList, NULL, (DSLinkPtr)0xFC);
    actor->pal = NULL;
    if (layout->geoPaletteName != NULL) {
        actor->pal = (DODisplayDataPtr)layout->geoPaletteName;
    }

    if (layout->skinFileID != 0xFFFF) {
        DOSetWorldMatrix(actor->skinObject, worldMtx);
        actor->skinMtxArray = (MtxPtr)((u8*)actor->forwardMtxArray + forwardSize);
        actor->orientationInvMtxArray = (MtxPtr)((u8*)actor->skinMtxArray + skinSize);

        {
            PositionData* pos = actor->skinObject->positionData;
            DODisplayDataPtr pal = (DODisplayDataPtr)layout->geoPaletteName;
            DODescriptor* desc = pal->descriptorArray;
            s32 normalOffset = (uptr)actor->skinObject->lightingData->normalArray - (uptr)pos->positionArray;
            u32 i;

            for (i = 0; i < pal->numDescriptors; i++, desc++) {
                PositionData* p = desc->layout->positionData;
                if (p->compCount == 6) {
                    char* array = p->positionArray;
                    pos->positionArray = array;
                    actor->skinObject->lightingData->normalArray = array + normalOffset;
                    break;
                }
            }
        }
        if (actor->skinObject->lightingData != NULL) {
            actor->skinInvTransposeMtxArray = (MtxPtr)((u8*)actor->orientationInvMtxArray + orientationInvSize);
        } else {
            actor->skinInvTransposeMtxArray = NULL;
        }
    } else {
        actor->skinObject = NULL;
        actor->skinMtxArray = NULL;
        actor->orientationInvMtxArray = NULL;
        actor->skinInvTransposeMtxArray = NULL;
    }

    bones = (sBone*)((u8*)actor->forwardMtxArray + forwardSize + skinSize + orientationInvSize + skinInvTransposeSize);
    actor->worldControl.type = 0;
    if (layout->hierarchy.Root != NULL) {
        f_InitBone(NULL, (ActorBone*)layout->hierarchy.Root, actor, &boneCount, bones, mem);
    }
    if (boneCount != actor->totalBones) {
        OSPanic("objinit.c", 521, "Incorrect number of bones in actor");
    }
    if (actor->skinObject != NULL) {
        BuildBoneSkinOrientationMatrix((sBone*)actor->hierarchy.Root, worldMtx);
    }

    ACTSort(actor);
    actor->rootMotionStartBone = 0;
    actor->rootMotionEndBone = 0;
    actor->boundsBone = 0;
    actor->mirrorBoneMap = NULL;
    actor->blendWeight = 1.0f;
    actor->blendStep = 0.0f;
    actor->blendScale = 0;
    actor->drawFlags = 0;
    actor->mirrorBoneCallback = NULL;
    return actor;
}

void BuildBoneSkinOrientationMatrix(sBone* node, MtxPtr out) {
    Mtx local;
    Mtx world;

    while (node != NULL) {
        if (node->inheritanceFlag == 1) {
            CTRLBuildMatrix(&node->orientationCtrl, local);
            PSMTXConcat(out, local, world);
            PSMTXInverse(world, node->orientationInvMtx);
        } else {
            CTRLBuildInverseMatrix(&node->orientationCtrl, node->orientationInvMtx);
        }
        if (node->branch.Children != NULL) {
            BuildBoneSkinOrientationMatrix((sBone*)node->branch.Children, world);
        }
        node = (sBone*)node->branch.Next;
    }
}

void initHandItemActorEntry(ActorObjectTable* table, u16 index, u16 slot, ActorLayout* layout) {
    memset(handItemActorBuffers[index], 0, lbl_803CBC58);
    layout->actorID = slot;
    table->entries[index].actor = f_InitActorWithLayout(layout, handItemActorBuffers[index]);
    table->entries[index].seqNum = 0;
    table->entries[index].speed = 1.0f;
    table->entries[index].rootMotionStartBone = 0;
    table->entries[index].rootMotionEndBone = 0;
    table->entries[index].mirrorBones = 0;
    table->entries[index].drawArgCount = 0;
    table->entries[index].drawArgs[0] = 0;
    table->entries[index].drawArgs[1] = 0;
    table->entries[index].drawArgs[2] = 0;
    table->entries[index].drawArgs[3] = 0;
    table->entries[index].drawArgs[4] = 0;
    table->entries[index].drawArgs[5] = 0;
    table->entries[index].drawArgs[6] = 0;
    table->entries[index].drawArgs[7] = 0;
    table->entries[index].slot = slot;
    table->entries[index].applyControl = 1;
    table->entries[index].callback = NULL;
}

void initCharacterActorEntry(ActorObjectEntry* entry, u16 buffer, u16 slot, ActorLayout* layout, void* anim,
                                    int arg5) {
    memset(actorBuffers[buffer], 0, actorSize);
    layout->actorID = slot;
    entry->actor = f_InitActorWithLayout(layout, actorBuffers[(u16)buffer]);
    ACTSetSkinHeader(entry->actor, arg5);
    entry->seqNum = 0;
    entry->speed = 1.0f;
    entry->rootMotionStartBone = 0;
    entry->rootMotionEndBone = 0;
    entry->mirrorBones = 0;
    entry->drawArgCount = 0;
    entry->drawArgs[0] = 0;
    entry->drawArgs[1] = 0;
    entry->drawArgs[2] = 0;
    entry->drawArgs[3] = 0;
    entry->drawArgs[4] = 0;
    entry->drawArgs[5] = 0;
    entry->drawArgs[6] = 0;
    entry->drawArgs[7] = 0;
    entry->slot = slot;
    entry->applyControl = TRUE;
    if (anim != NULL) {
        entry->anim = anim;
        entry->animPending = TRUE;
        entry->speedPending = TRUE;
        entry->framePending = TRUE;
        entry->blendTime = 0.0f;
        if (entry->actor != NULL) {
            entry->actor->blendScale = 0;
        }
    }
    entry->callback = NULL;
}

void* initHandItemActorBuffers(void) {
    u32 i;

    handItemActorBuffers[0] = _OSAllocFromHeap(0x20, ARRAY_COUNT(handItemActorBuffers) * OBJ_BUFFER_SIZE);
    i = 1;
    do {
        handItemActorBuffers[i] = handItemActorBuffers[i - 1] + OBJ_BUFFER_SIZE;
    } while (++i < ARRAY_COUNT(handItemActorBuffers));
    return ActorObjectInitTable(ARRAY_COUNT(handItemActorBuffers));
}
