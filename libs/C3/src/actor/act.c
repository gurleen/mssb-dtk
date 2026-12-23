#include "Dolphin/os.h"
#include "C3/actor/act.h"
#include "C3/skinning/SKNControl.h"
#include "C3/skinning/GQRSetup.h"
#include "C3/geoPalette.h"
#include "C3/geoPalette/DisplayObject.h"
#include "main/graphics/shadow_map.h"
#include "C3/skinning.h"
#include "C3/actor.h"
#include "C3/anim.h"
#include "C3/control.h"
#include "C3/actor/actorAnim.h"
#include "C3/control/frustum.h"
#include "main/system/memory_stack.h"
#include "Dolphin/gx.h"
#include "stl/math.h"

Mtx rotateY180Mtx = {
    {-1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, -1.0f, 0.0f},
};

void ProcessActorBonesForShadows(ActorLayoutFile* layout) {
    int i;
    DODisplayData* pal = (DODisplayData*)layout->header.geoPaletteName;
    struct DODisplayObj* obj;

    for (i = 0; i < layout->header.totalBones; i++) {
        if ((layout->bones[i].drawFlags & ACT_BONE_SHADOW_MASK) && layout->bones[i].geoFileID != 0xFFFF) {
            obj = (struct DODisplayObj*)pal->descriptorArray[layout->bones[i].geoFileID].layout;
            DOSetShadowTexObj(obj, getShadowState()->texObjs);
        }
    }
}

void ACTSetBlendStep(Actor* actor, f32 step) {
    actor->blendStep = step;
}

void ACTSetBoneBlendFlags(Actor* actor, u16 index, u8 flags) {
    actor->boneArray[index]->blendFlags = flags;
}

void ACTSetMirrorBoneMap(Actor* actor, s32 map) {
    actor->mirrorBoneMap = (u16*)map;
}

void ACTAppendToDrawList(Actor* actor, u16 index) {
    DSInsertListObject(&actor->drawPriorityList, actor->drawPriorityList.Tail, (Ptr)actor->boneArray[index]);
}

struct DODisplayObj* ACTShareBoneDisplayObject(Actor* actor, u16 bone, Actor* src, u16 srcBone) {
    sBone* dst = actor->boneArray[bone];
    struct DODisplayObj* prev = dst->dispObj;

    if (src != NULL) {
        dst->dispObj = src->boneArray[srcBone]->dispObj;
    } else {
        dst->dispObj = NULL;
    }
    return prev;
}

void ACTRestoreBoneDisplayObject(Actor* actor, u16 bone) {
    sBone* b = actor->boneArray[bone];

    b->dispObj = b->ownDispObj;
}

void ACTSetRootMotionBones(Actor* actor, u16 startBone, u16 endBone) {
    actor->rootMotionStartBone = startBone;
    actor->rootMotionEndBone = endBone;
}

void ACTSetBoundsBone(Actor* actor, u16 bone) {
    actor->boundsBone = bone;
}

void ACTTransformByBoneMtx(Actor* actor, u16 bone, Vec* vec) {
    PSMTXMultVec(((Mtx*)actor->forwardMtxArray)[bone], vec, vec);
}

/* MSSB's actor is larger than the SDK's `Actor` in C3/actor.h; the
 * per-bone forward matrix array sits at 0x60 here. */
typedef struct {
    /* 0x00 */ u8 _00[0x60];
    /* 0x60 */ Mtx* forwardMtxArray;
} ActorBoneMtxView;

void ACTGetBonePosition(void* actor, u16 boneIndex, Vec* out) {
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    PSMTXMultVec(((ActorBoneMtxView*)actor)->forwardMtxArray[boneIndex], out, out);
}

void ACTGetBoneMtx(Actor* actor, u16 bone, Mtx out) {
    PSMTXCopy(((Mtx*)actor->forwardMtxArray)[bone], out);
}

void ACTSort(Actor* actor) {
    u16 i;
    Ptr cursor;

    actor->drawPriorityList.Head = NULL;
    actor->drawPriorityList.Tail = NULL;
    for (i = 0; i < actor->totalBones; i++) {
        if (actor->boneArray[i]->dispObj != NULL) {
            cursor = actor->drawPriorityList.Head;
            while (cursor != NULL) {
                if (((sBone*)cursor)->drawingPriority > actor->boneArray[i]->drawingPriority) {
                    break;
                }
                cursor = ((sBone*)cursor)->drawPriorityLink.Next;
            }
            DSInsertListObject(&actor->drawPriorityList, cursor, (Ptr)actor->boneArray[i]);
        }
    }
}

void ACTApplySkinning(Actor* actor) {
    GQRSetup5(8, 4, 8, 4);
    if (actor->skinObject->positionData->quantizeInfo == 0x40) {
        SKNIt(actor->boneArray, actor->skHeader, actor->skinObject->positionData->positionArray);
    } else {
        SKNItS16(actor->boneArray, actor->skHeader, actor->skinObject->positionData->positionArray);
    }
}

void ACTBuildBoneMatrices(Actor* actor, void* node) {
    Control blend;
    Mtx parentMtx;
    Mtx local;
    Mtx tmp;
    Mtx rot;
    sBone* parentBone;
    sBone* child;
    sBone* parent;
    sBone* bone = node;
    f32 weight;
    u16 flags;
    u16 i;

    flags = ((sBone*)node)->blendFlags;
    weight = actor->blendWeight;
    switch (flags & BONE_BLEND_CURVE_MASK) {
    case BONE_BLEND_NONE:
        weight = 1.0f;
        break;
    case BONE_BLEND_LINEAR:
        weight = weight;
        break;
    case BONE_BLEND_QUADRATIC:
        weight *= weight;
        break;
    default:
        weight = 1.0f;
        break;
    }

    if (flags & BONE_BLEND_SNAP_ACTIVE) {
        if (flags & BONE_BLEND_SNAP_X) {
            bone->blendFromCtrl.controlParams.srt.t.x = bone->animationCtrl.controlParams.srt.t.x;
        }
        if (bone->blendFlags & BONE_BLEND_SNAP_Y) {
            bone->blendFromCtrl.controlParams.srt.t.y = bone->animationCtrl.controlParams.srt.t.y;
        }
        if (bone->blendFlags & BONE_BLEND_SNAP_Z) {
            bone->blendFromCtrl.controlParams.srt.t.z = bone->animationCtrl.controlParams.srt.t.z;
        }
    }

    if (bone->animationCtrl.type != 0) {
        if (actor->mirrorBoneMap == NULL) {
            CTRLBlend(&bone->animationCtrl, &bone->blendFromCtrl, &bone->animationCtrl, weight);
            CTRLBuildMatrix(&bone->animationCtrl, local);
        } else if (actor->mirrorBoneCallback == NULL || actor->mirrorBoneCallback(bone, actor->boneArray[actor->mirrorBoneMap[0]], local, weight) == 0) {
            for (i = 0; i < actor->totalBones; i++) {
                if (bone->boneID == actor->boneArray[i]->boneID) {
                    parentBone = actor->boneArray[actor->mirrorBoneMap[i]];
                    break;
                }
            }
            CTRLBlend(&parentBone->animationCtrl, &parentBone->blendFromCtrl, &parentBone->animationCtrl, weight);
            if (bone->branch.Parent != NULL) {
                CTRLBuildMatrix_FlipY(&parentBone->animationCtrl, local);
            } else {
                CTRLBuildMatrix_FlipX(&parentBone->animationCtrl, local);
            }
            switch (bone->mirrorTurnAxis) {
            case BONE_MIRROR_TURN_X:
                PSMTXRotRad(rot, 'X', PI);
                PSMTXConcat(local, rot, local);
                break;
            case BONE_MIRROR_TURN_Y:
                PSMTXRotRad(rot, 'Y', PI);
                PSMTXConcat(local, rot, local);
                break;
            case BONE_MIRROR_TURN_Z:
                PSMTXRotRad(rot, 'Z', PI);
                PSMTXConcat(local, rot, local);
                break;
            }
        }
        if (bone->animPipe->replaceHierarchyCtrl == 0) {
            CTRLBuildMatrix(&bone->orientationCtrl, tmp);
            PSMTXConcat(tmp, local, local);
        }
    } else {
        CTRLBlend(&blend, &bone->blendFromCtrl, &bone->orientationCtrl, weight);
        CTRLBuildMatrix(&blend, local);
    }

    parent = (sBone*)bone->branch.Parent;
    if (bone->inheritanceFlag == 1 && parent != NULL) {
        PSMTXConcat(parent->forwardMtx, local, bone->forwardMtx);
    } else {
        PSMTXConcat(parentMtx, local, bone->forwardMtx);
    }

    if (bone->dispObj != NULL) {
        DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
    }

    if (actor->skinObject != NULL) {
        PSMTXConcat(bone->forwardMtx, bone->orientationInvMtx, bone->skinMtx);
        if (actor->skinObject->lightingData != NULL) {
            PSMTXInverse(bone->skinMtx, local);
            PSMTXTranspose(local, bone->skinInvTransposeMtx);
        }
    }

    for (child = (sBone*)bone->branch.Children; child != NULL; child = (sBone*)child->branch.Next) {
        ACTBuildBoneMatrices(actor, child);
    }
}

void ACTBuildMatrices(Actor* actor) {
    Control blend;
    Mtx worldMtx;
    Mtx local;
    Mtx tmp;
    Mtx rot;
    sBone* bone;
    sBone* parentBone;
    sBone* parent;
    f32 weight;
    u16 i;

    ctrlBlendScale = actor->blendScale;
    CTRLBuildMatrix(&actor->worldControl, worldMtx);
    if (actor->mirrorBoneMap != NULL) {
        PSMTXConcat(worldMtx, rotateY180Mtx, worldMtx);
    }

    for (i = 0; i < actor->totalBones; i++) {
        bone = actor->boneArray[i];
        weight = actor->blendWeight;
        switch (bone->blendFlags & BONE_BLEND_CURVE_MASK) {
        case BONE_BLEND_NONE:
            weight = 1.0f;
            break;
        case BONE_BLEND_LINEAR:
            weight = weight;
            break;
        case BONE_BLEND_QUADRATIC:
            weight *= weight;
            break;
        default:
            weight = 1.0f;
            break;
        }

        if (bone->blendFlags & BONE_BLEND_SNAP_ACTIVE) {
            if (bone->blendFlags & BONE_BLEND_SNAP_X) {
                bone->blendFromCtrl.controlParams.srt.t.x = bone->animationCtrl.controlParams.srt.t.x;
            }
            if (bone->blendFlags & BONE_BLEND_SNAP_Y) {
                bone->blendFromCtrl.controlParams.srt.t.y = bone->animationCtrl.controlParams.srt.t.y;
            }
            if (bone->blendFlags & BONE_BLEND_SNAP_Z) {
                bone->blendFromCtrl.controlParams.srt.t.z = bone->animationCtrl.controlParams.srt.t.z;
            }
        }

        if (bone->animationCtrl.type != 0) {
            if (actor->mirrorBoneMap == NULL) {
                CTRLBlend(&bone->animationCtrl, &bone->blendFromCtrl, &bone->animationCtrl, weight);
                CTRLBuildMatrix(&bone->animationCtrl, local);
            } else if (actor->mirrorBoneCallback == NULL || actor->mirrorBoneCallback(bone, actor->boneArray[actor->mirrorBoneMap[i]], local, weight) == 0) {
                parentBone = actor->boneArray[actor->mirrorBoneMap[i]];
                CTRLBlend(&parentBone->animationCtrl, &parentBone->blendFromCtrl, &parentBone->animationCtrl, weight);
                if (bone->branch.Parent != NULL) {
                    CTRLBuildMatrix_FlipY(&parentBone->animationCtrl, local);
                } else {
                    CTRLBuildMatrix_FlipX(&parentBone->animationCtrl, local);
                }
                switch (bone->mirrorTurnAxis) {
                case BONE_MIRROR_TURN_X:
                    PSMTXRotRad(rot, 'X', PI);
                    PSMTXConcat(local, rot, local);
                    break;
                case BONE_MIRROR_TURN_Y:
                    PSMTXRotRad(rot, 'Y', PI);
                    PSMTXConcat(local, rot, local);
                    break;
                case BONE_MIRROR_TURN_Z:
                    PSMTXRotRad(rot, 'Z', PI);
                    PSMTXConcat(local, rot, local);
                    break;
                }
            }
            if (bone->animPipe->replaceHierarchyCtrl == 0) {
                CTRLBuildMatrix(&bone->orientationCtrl, tmp);
                PSMTXConcat(tmp, local, local);
            }
        } else {
            CTRLBlend(&blend, &bone->blendFromCtrl, &bone->orientationCtrl, weight);
            CTRLBuildMatrix(&blend, local);
        }

        parent = (sBone*)bone->branch.Parent;
        if (bone->inheritanceFlag == 1 && parent != NULL) {
            PSMTXConcat(parent->forwardMtx, local, bone->forwardMtx);
        } else {
            PSMTXConcat(worldMtx, local, bone->forwardMtx);
        }

        if (bone->dispObj != NULL) {
            DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
        }

        if (actor->skinObject != NULL) {
            PSMTXConcat(bone->forwardMtx, bone->orientationInvMtx, bone->skinMtx);
            if (actor->skinObject->lightingData != NULL) {
                PSMTXInverse(bone->skinMtx, local);
                PSMTXTranspose(local, bone->skinInvTransposeMtx);
            }
        }
    }
}

void ACTBuildBoneChainMatrices(void* obj, void* node, void* mtx) {
    Mtx local;
    Mtx tmp;
    Mtx rot;
    sBone* parent;
    sBone* parentBone;
    f32 weight;
    u16 index;
    MtxPtr parentMtx = mtx;
    sBone* bone = node;
    Actor* actor = obj;

    weight = actor->blendWeight;
    switch (bone->blendFlags & BONE_BLEND_CURVE_MASK) {
    case BONE_BLEND_NONE:
        weight = 1.0f;
        break;
    case BONE_BLEND_LINEAR:
        weight = weight;
        break;
    case BONE_BLEND_QUADRATIC:
        weight *= weight;
        break;
    default:
        weight = 1.0f;
        break;
    }

    index = 0;
    while (index < actor->totalBones && bone->boneID != actor->boneArray[index]->boneID) {
        index++;
    }

    parent = (sBone*)bone->branch.Parent;
    if (parent != NULL) {
        ACTBuildBoneChainMatrices(actor, parent, parentMtx);
    }

    if (bone->blendFlags & BONE_BLEND_SNAP_ACTIVE) {
        if (bone->blendFlags & BONE_BLEND_SNAP_X) {
            bone->blendFromCtrl.controlParams.srt.t.x = bone->animationCtrl.controlParams.srt.t.x;
        }
        if (bone->blendFlags & BONE_BLEND_SNAP_Y) {
            bone->blendFromCtrl.controlParams.srt.t.y = bone->animationCtrl.controlParams.srt.t.y;
        }
        if (bone->blendFlags & BONE_BLEND_SNAP_Z) {
            bone->blendFromCtrl.controlParams.srt.t.z = bone->animationCtrl.controlParams.srt.t.z;
        }
    }

    if (bone->animationCtrl.type != 0) {
        if (actor->mirrorBoneMap == NULL) {
            CTRLBlend(&bone->animationCtrl, &bone->blendFromCtrl, &bone->animationCtrl, weight);
            CTRLBuildMatrix(&bone->animationCtrl, local);
        } else if (actor->mirrorBoneCallback == NULL || actor->mirrorBoneCallback(bone, actor->boneArray[actor->mirrorBoneMap[index]], local, weight) == 0) {
            parentBone = actor->boneArray[actor->mirrorBoneMap[index]];
            CTRLBlend(&parentBone->animationCtrl, &parentBone->blendFromCtrl, &parentBone->animationCtrl, weight);
            if (bone->branch.Parent != NULL) {
                CTRLBuildMatrix_FlipY(&parentBone->animationCtrl, local);
            } else {
                CTRLBuildMatrix_FlipX(&parentBone->animationCtrl, local);
            }
            switch (bone->mirrorTurnAxis) {
            case BONE_MIRROR_TURN_X:
                PSMTXRotRad(rot, 'X', PI);
                PSMTXConcat(local, rot, local);
                break;
            case BONE_MIRROR_TURN_Y:
                PSMTXRotRad(rot, 'Y', PI);
                PSMTXConcat(local, rot, local);
                break;
            case BONE_MIRROR_TURN_Z:
                PSMTXRotRad(rot, 'Z', PI);
                PSMTXConcat(local, rot, local);
                break;
            }
        }
        if (bone->animPipe->replaceHierarchyCtrl == 0) {
            CTRLBuildMatrix(&bone->orientationCtrl, tmp);
            PSMTXConcat(tmp, local, local);
        }
    } else {
        CTRLBuildMatrix(&bone->orientationCtrl, local);
    }

    if (bone->inheritanceFlag == 1 && parent != NULL) {
        PSMTXConcat(parent->forwardMtx, local, bone->forwardMtx);
    } else {
        PSMTXConcat(parentMtx, local, bone->forwardMtx);
    }
}

void f_BuildBoneSkinOrientationMatrix(sBone* root, MtxPtr out) {
    Mtx local;
    Mtx world;

    for (; root != NULL; root = (sBone*)root->branch.Next) {
        if (root->inheritanceFlag == 1) {
            CTRLBuildMatrix(&root->orientationCtrl, local);
            PSMTXConcat(out, local, world);
            PSMTXInverse(world, root->orientationInvMtx);
        } else {
            CTRLBuildInverseMatrix(&root->orientationCtrl, root->orientationInvMtx);
        }
        if (root->branch.Children != NULL) {
            f_BuildBoneSkinOrientationMatrix((sBone*)root->branch.Children, world);
        }
    }
}

void ACTRender(Actor* actor, MtxPtr camera, u8 numLights, ...) {
    va_list list;
    sBone* bone;

    if (actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_ON_SCREEN)) {
        if (actor->skinObject != NULL) {
            ACTApplySkinning(actor);
            GXInvalidateVtxCache();
            va_start(list, numLights);
            if (actor->skHeader != NULL) {
                DOVARender(actor->skinObject, camera, numLights, &list);
            } else {
                DOVARenderSkin(actor->skinObject, camera, actor->skinMtxArray, actor->skinInvTransposeMtxArray, numLights, &list);
            }
            va_end(list);
        }

        for (bone = (sBone*)actor->drawPriorityList.Head; bone != NULL; bone = (sBone*)bone->drawPriorityLink.Next) {
            if (bone->dispObj != NULL) {
                DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            }
            va_start(list, numLights);
            DOVARender(bone->dispObj, camera, numLights, &list);
            va_end(list);
        }
    }
}

int ACTGetVisibility(s32 slot, Actor* actor, Mtx camera) {
    struct DODisplayObj* dispObj;
    sBone* bone = (sBone*)actor->drawPriorityList.Head;
    int result = 0;
    Vec pos = {0.0f, 0.0f, 0.0f};
    Vec box[8];
    Mtx m;

    if (actor->skinObject != NULL) {
        PSMTXCopy(((Mtx*)actor->forwardMtxArray)[actor->boundsBone], m);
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
        if (checkObjectVisibility(slot, box, m)) {
            if (actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_CASTS_SHADOW)) {
                addShadowBoundsPoint(pos);
            }
            return ACT_DRAW_ON_SCREEN | ACT_DRAW_SHADOW_VISIBLE;
        }
        box[0].x = -2.0f;
        box[0].z = 2.0f;
        box[1].x = 2.0f;
        box[1].z = 2.0f;
        box[2].x = 2.0f;
        box[2].z = -2.0f;
        box[3].x = -2.0f;
        box[3].z = -2.0f;
        box[4].x = -2.0f;
        box[4].z = 2.0f;
        box[5].x = 2.0f;
        box[5].z = 2.0f;
        box[6].x = 2.0f;
        box[6].z = -2.0f;
        box[7].x = -2.0f;
        box[7].z = -2.0f;
        if (checkObjectVisibility(slot, box, m)) {
            result = ACT_DRAW_SHADOW_VISIBLE;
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
            if (checkObjectVisibility(slot, box, m)) {
                if (actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_CASTS_SHADOW)) {
                    PSMTXMultVec(dispObj->worldMatrix, &pos, &pos);
                    addShadowBoundsPoint(pos);
                }
                return ACT_DRAW_ON_SCREEN | ACT_DRAW_SHADOW_VISIBLE;
            }
        }
    }

    if ((u8)result && (actor->drawFlags & ACT_DRAW_CASTS_SHADOW)) {
        addShadowBoundsPoint(pos);
    }
    return result;
}

void ACTCancelRootMotion(Actor* actor) {
    Mtx worldMtx;
    Vec b;
    Vec a;

    if (actor->rootMotionStartBone != actor->rootMotionEndBone) {
        CTRLBuildMatrix(&actor->worldControl, worldMtx);
        if (actor->mirrorBoneMap != NULL) {
            PSMTXConcat(worldMtx, rotateY180Mtx, worldMtx);
        }
        ACTBuildBoneChainMatrices(actor, actor->boneArray[actor->rootMotionStartBone], worldMtx);
        ACTBuildBoneChainMatrices(actor, actor->boneArray[actor->rootMotionEndBone], worldMtx);
        ACTGetBonePosition(actor, actor->rootMotionEndBone, &a);
        ACTGetBonePosition(actor, actor->rootMotionStartBone, &b);
        b.x = b.x - (a.x - b.x);
        b.z = b.z - (a.z - b.z);
        CTRLSetTranslation(&actor->worldControl, b.x, b.y, b.z);
    }
}

BOOL ACTCreateWithID(Actor** actor, ActorLayout* layout, u16 actorID) {
    layout->actorID = actorID;
    *actor = ACTCreate(layout);
    return TRUE;
}

void InitBone(sBone* parent, ActorBone* node, Actor* actor, u16* index, sBone* bones) {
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
            DOGet(&bone->dispObj, actor->pal, node->geoFileID);
        }
        bone->ownDispObj = bone->dispObj;
        bone->animPipe = NULL;
        bone->animationCtrl.type = 0;
        bone->blendFromCtrl.type = 0;
        bone->blendFlags = BONE_BLEND_LINEAR;
        bone->holdTranslation = 0;
        bone->mirrorTurnAxis = BONE_MIRROR_TURN_NONE;

        bone->forwardMtx = ((Mtx*)actor->forwardMtxArray)[*index];
        PSMTXIdentity(bone->forwardMtx);
        if (actor->skinObject != NULL) {
            bone->skinMtx = ((Mtx*)actor->skinMtxArray)[*index];
            PSMTXIdentity(bone->skinMtx);
            bone->orientationInvMtx = ((Mtx*)actor->orientationInvMtxArray)[*index];
            PSMTXIdentity(bone->orientationInvMtx);
            if (actor->skinObject->lightingData != NULL) {
                bone->skinInvTransposeMtx = ((Mtx*)actor->skinInvTransposeMtxArray)[*index];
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
            InitBone(bone, (ActorBone*)node->branch.Children, actor, index, bones);
        }
        node = (ActorBone*)node->branch.Next;
    }
}

static inline void ReleaseDisplayObj(struct DODisplayObj* dispObj) {
    if (dispObj->displayData != NULL) {
        freeMemoryBlock(dispObj->displayData);
    }
    if (dispObj->lightingData != NULL) {
        freeMemoryBlock(dispObj->lightingData);
    }
    if (dispObj->textureData != NULL) {
        freeMemoryBlock(dispObj->textureData);
    }
    if (dispObj->colorData != NULL) {
        freeMemoryBlock(dispObj->colorData);
    }
    if (dispObj->positionData != NULL) {
        freeMemoryBlock(dispObj->positionData);
    }
    freeMemoryBlock(dispObj);
}

void ACTFree(void* obj) {
    struct DODisplayObj* dispObj;
    s32 i;
    struct DODisplayObj* skin;
    Actor* actor;

    actor = obj;
    skin = actor->skinObject;

    ACTFreeAnimPipes(actor);
    for (i = actor->totalBones - 1; i >= 0; i--) {
        dispObj = actor->boneArray[i]->dispObj;
        if (dispObj != NULL) {
            ReleaseDisplayObj(dispObj);
        }
    }
    freeMemoryBlock(actor);
    if (skin != NULL) {
        ReleaseDisplayObj(actor->skinObject);
    }
}

static inline u16 GetCompSize(u8 type) {
    switch (type) {
    case 0:
    case 1:
        return 1;
    case 2:
    case 3:
        return 2;
    case 4:
        return 4;
    default:
        return 0;
    }
}

Actor* ACTCreate(ActorLayout* layout) {
    Actor* actor;
    u32 boneArraySize;
    u32 bonesSize;
    u32 mtxSize;
    u32 skinMtxSize = 0;
    u32 orientationInvSize = 0;
    u32 skinInvTransposeSize = 0;
    u32 positionSize = 0;
    PositionData* positionData;
    s32 normalOffset;
    u16 boneCount = 0;
    Mtx worldMtx;
    Actor temp; // only skinObject is used
    sBone* bones;

    boneArraySize = OSRoundUp32B(layout->totalBones * sizeof(sBone*));
    mtxSize = OSRoundUp32B(layout->totalBones * sizeof(Mtx));
    if (layout->skinFileID != 0xFFFF) {
        DOGet(&temp.skinObject, (DODisplayDataPtr)layout->geoPaletteName, layout->skinFileID);
        skinMtxSize = OSRoundUp32B(layout->totalBones * sizeof(Mtx));
        orientationInvSize = OSRoundUp32B(layout->totalBones * sizeof(Mtx));
        if (temp.skinObject->lightingData != NULL) {
            skinInvTransposeSize = OSRoundUp32B(layout->totalBones * sizeof(Mtx));
        }
        positionData = temp.skinObject->positionData;
        positionSize = OSRoundUp32B(positionData->numPositions * (positionData->compCount * GetCompSize(positionData->quantizeInfo >> 4)));
    }

    bonesSize = OSRoundUp32B(layout->totalBones * sizeof(sBone));
    actor = _OSAllocFromHeap(0x20, sizeof(Actor) + boneArraySize + mtxSize + skinMtxSize + orientationInvSize + positionSize + skinInvTransposeSize + bonesSize);
    actor->boneArray = (sBone**)(actor + 1);
    actor->forwardMtxArray = (MtxPtr)((u8*)actor->boneArray + boneArraySize);
    actor->skinObject = temp.skinObject;
    actor->skHeader = NULL;
    PSMTXIdentity(worldMtx);
    actor->actorID = layout->actorID;
    actor->layout = layout;
    actor->totalBones = layout->totalBones;
    DSInitTree(&actor->hierarchy, NULL, &((sBone*)NULL)->branch);
    DSInitList(&actor->drawPriorityList, NULL, &((sBone*)NULL)->drawPriorityLink);
    actor->pal = NULL;
    if (layout->geoPaletteName != NULL) {
        actor->pal = (DODisplayDataPtr)layout->geoPaletteName;
    }

    if (layout->skinFileID != 0xFFFF) {
        DOSetWorldMatrix(actor->skinObject, worldMtx);
        actor->skinMtxArray = (MtxPtr)((u8*)actor->forwardMtxArray + mtxSize);
        actor->orientationInvMtxArray = (MtxPtr)((u8*)actor->skinMtxArray + skinMtxSize);
        normalOffset = actor->skinObject->lightingData->normalArray - actor->skinObject->positionData->positionArray;
        actor->skinObject->positionData->positionArray = (char*)actor->orientationInvMtxArray + orientationInvSize;
        actor->skinObject->lightingData->normalArray = actor->skinObject->positionData->positionArray + normalOffset;
        if (actor->skinObject->lightingData != NULL) {
            actor->skinInvTransposeMtxArray = (MtxPtr)(actor->skinObject->positionData->positionArray + positionSize);
        } else {
            actor->skinInvTransposeMtxArray = NULL;
        }
    } else {
        actor->skinObject = NULL;
        actor->skinMtxArray = NULL;
        actor->orientationInvMtxArray = NULL;
        actor->skinInvTransposeMtxArray = NULL;
    }

    bones = (sBone*)((u8*)actor->forwardMtxArray + mtxSize + skinMtxSize + orientationInvSize + positionSize + skinInvTransposeSize);
    actor->worldControl.type = 0;
    if (layout->hierarchy.Root != NULL) {
        InitBone(NULL, (ActorBone*)layout->hierarchy.Root, actor, &boneCount, bones);
    }
    if (boneCount != actor->totalBones) {
        OSPanic("act.c", 496, "Incorrect number of bones in actor");
    }
    if (actor->skinObject != NULL) {
        f_BuildBoneSkinOrientationMatrix((sBone*)actor->hierarchy.Root, worldMtx);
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

void ACTSetSkinHeader(Actor* actor, int value) {
    actor->skHeader = (sHdr*)value;
}

void ACTDrawLayout(ACTLayoutDrawNode* node) {
    Vec box[8];
    Mtx m;
    MtxPtr worldMtx = node->worldMtx;
    MtxPtr camera = node->camera;
    s32 i;
    ActorLayoutFile* layout = node->layout;
    struct DODisplayObj* dispObj;
    DODisplayDataPtr pal = (DODisplayDataPtr)layout->header.geoPaletteName;

    for (i = 0; i < layout->header.totalBones; i++) {
        if (layout->bones[i].geoFileID != 0xFFFF) {
            dispObj = (struct DODisplayObj*)pal->descriptorArray[layout->bones[i].geoFileID].layout;
            CTRLBuildMatrix(layout->bones[i].orientationCtrl, dispObj->worldMatrix);
            PSMTXConcat(worldMtx, dispObj->worldMatrix, dispObj->worldMatrix);
            PSMTXConcat(camera, dispObj->worldMatrix, m);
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
            if (checkObjectVisibility(0, box, m)) {
                if (layout->bones[i].drawFlags & ACT_BONE_Z_ALWAYS) {
                    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
                } else {
                    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
                }
                switch (layout->bones[i].drawFlags & ACT_BONE_BLEND_MASK) {
                case ACT_BONE_BLEND_ADD:
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
                    break;
                case ACT_BONE_BLEND_MULTIPLY:
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCOL, GX_BL_ZERO, GX_LO_CLEAR);
                    break;
                default:
                    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
                    break;
                }
                DOVARender(dispObj, camera, 0, NULL);
            }
        }
    }
}

void haveActLayoutPointToGeoHeader(void* layout, void* geo) {
    ((ActorLayout*)layout)->geoPaletteName = geo;
}

void LoadActorLayout(void* data) {
    ActorLayoutFile* layout = data;
    ActorBone* bones;
    u32 i;

    if (layout->header.userDataSize && layout->header.userData) {
        layout->header.userData = (char*)((uptr)layout->header.userData + (uptr)layout);
    }
    if (layout->header.hierarchy.Root) {
        layout->header.hierarchy.Root = (Ptr)((uptr)layout->header.hierarchy.Root + (uptr)layout);
    }
    if (layout->header.geoPaletteName) {
        layout->header.geoPaletteName = (char*)((uptr)layout->header.geoPaletteName + (uptr)layout);
    }
    bones = (ActorBone*)((uptr)layout + sizeof(ActorLayout));
    for (i = 0; i < layout->header.totalBones; i++) {
        if (bones[i].orientationCtrl) {
            bones[i].orientationCtrl = (Control*)((uptr)layout + (uptr)bones[i].orientationCtrl);
        }
        if (bones[i].branch.Prev) {
            bones[i].branch.Prev = (Ptr)((uptr)layout + (uptr)bones[i].branch.Prev);
        }
        if (bones[i].branch.Next) {
            bones[i].branch.Next = (Ptr)((uptr)layout + (uptr)bones[i].branch.Next);
        }
        if (bones[i].branch.Parent) {
            bones[i].branch.Parent = (Ptr)((uptr)layout + (uptr)bones[i].branch.Parent);
        }
        if (bones[i].branch.Children) {
            bones[i].branch.Children = (Ptr)((uptr)layout + (uptr)bones[i].branch.Children);
        }
    }
}

void AdjustActorPointers(void* data) {
    ActorLayoutFile* layout = data;
    int i;

    layout->header.hierarchy.Offset = (u32)layout + layout->header.hierarchy.Offset;
    layout->header.hierarchy.Root = (Ptr)((uptr)layout + (uptr)layout->header.hierarchy.Root);
    layout->header.geoPaletteName = (char*)((uptr)layout + (uptr)layout->header.geoPaletteName);
    layout->header.userData = (char*)((uptr)layout + (uptr)layout->header.userData);
    for (i = 0; i < layout->header.totalBones; i++) {
        layout->bones[i].orientationCtrl = (Control*)((uptr)layout + (uptr)layout->bones[i].orientationCtrl);
    }
}
