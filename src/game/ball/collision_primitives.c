#include "game/ball/collision_primitives.h"
#define REP_HEADER_DATA_FN getRepHeaderData_collision_primitives
#include "header_rep_data.h"
#include "Dolphin/stl.h"
#define SQRT2_LINKAGE static
#include "game/math/vec_math.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "game/stadium/stadium_framework.h"
#include "main/graphics/look_at.h"

Vec upVec = {0.f, 1.f, 0.f};
Vec Zneg = {0.f, 0.f, 0.f};
Vec UpVec = {0.f, 1.f, 0.f};
Vec hitPointInRaySpace = {0.f, 0.f, 0.f};

#define SAME_SIDE(a, b, c, d) \
    ((((*(u32*)&(a)) & (*(u32*)&(b))) | ((*(u32*)&(c)) & (*(u32*)&(d)))) & 0x80000000)

BALL_COLLISION_TYPE checkStadiumBoundingBoxCollision(VecSrcDst* inVec, CollisionStruct* outCollision);

// .text:0x000010E0 size:0x3C4 mapped:0x80640174
BOOL checkTriangleCollisions(TriangleCollisionStruct* collisionData, TriangleGroup* _triangleGroup) {
#define O_GROUP ((TriangleGroup*)_triangleGroup)
#define O_TRI ((CollisionTriangle*)_triangleGroup)

    Vec tri[3];
    Vec dist[3];
    u32 remainingTriangles;
    u32 didVecPassTriangle;
    u32 isBackwardsTriangle;

    BOOL ret = FALSE;
    f32 d;
    while (true) {
        bool isList;
        remainingTriangles = O_GROUP->count;
        if (remainingTriangles == 0)
            break;

        isList = O_GROUP->isTriangleList;
        // this should be reassigned to r24? but they're different types?
        // i hope it's not a union
        _triangleGroup = (TriangleGroup*)O_GROUP->tris;
        if (!isList) {
            // grou of 3 verts to make up a triangle
            do {
                MTXMultVec(collisionData->mtx1, &O_TRI[0].trianglePoint, &tri[00]);
                MTXMultVec(collisionData->mtx1, &O_TRI[1].trianglePoint, &tri[01]);
                MTXMultVec(collisionData->mtx1, &O_TRI[2].trianglePoint, &tri[02]);
                didVecPassTriangle = tri[00].x * tri[01].y - tri[01].x * tri[00].y >= 0;
                didVecPassTriangle &= tri[01].x * tri[02].y - tri[02].x * tri[01].y >= 0;
                didVecPassTriangle &= tri[02].x * tri[00].y - tri[00].x * tri[02].y >= 0;
                if (didVecPassTriangle) {
                    VECSubtract(&tri[01], &tri[00], &dist[0]);
                    VECSubtract(&tri[02], &tri[01], &dist[1]);
                    VECCrossProduct(&dist[0], &dist[1], &dist[2]);
                    d = -VECDotProduct(&dist[2], &tri[00]) / dist[2].z;
                    if (d >= 0.f && collisionData->collisionDistance > d) {
                        collisionData->collisionDistance = d;
                        ret = TRUE;
                        collisionData->collisionType = O_TRI[2].collisionType;
                        collisionData->normal = dist[2];
                    }
                }
                _triangleGroup = (TriangleGroup*)(O_TRI + 3);
            } while (--remainingTriangles);
        } else {
            // the first 3 verts describe a triangle, after that each new vert replaces the oldest vert to make a
            // triangle fan
            isBackwardsTriangle = false;
            MTXMultVec(collisionData->mtx1, &O_TRI[0].trianglePoint, &tri[00]);
            MTXMultVec(collisionData->mtx1, &O_TRI[1].trianglePoint, &tri[01]);
            _triangleGroup = (TriangleGroup*)(O_TRI + 2);
            do {
                MTXMultVec(collisionData->mtx1, &O_TRI->trianglePoint, &tri[02]);
                dist[0].x = tri[00].x * tri[01].y - tri[01].x * tri[00].y;
                dist[0].y = tri[01].x * tri[02].y - tri[02].x * tri[01].y;
                dist[0].z = tri[02].x * tri[00].y - tri[00].x * tri[02].y;

                if (isBackwardsTriangle) {
                    didVecPassTriangle = dist[0].x <= 0.f & dist[0].y <= 0.f & dist[0].z <= 0.f;
                } else {
                    didVecPassTriangle = dist[0].x >= 0.f & dist[0].y >= 0.f & dist[0].z >= 0.f;
                }

                if (didVecPassTriangle) {
                    VECSubtract(&tri[01], &tri[00], &dist[0]);
                    VECSubtract(&tri[02], &tri[01], &dist[1]);
                    VECCrossProduct(&dist[0], &dist[1], &dist[2]);
                    d = -VECDotProduct(&dist[2], &tri[00]) / dist[2].z;
                    if (d >= 0.f && collisionData->collisionDistance > d) {
                        collisionData->collisionDistance = d;
                        collisionData->collisionType = O_TRI[0].collisionType;
                        if (!isBackwardsTriangle) {
                            collisionData->normal = dist[2];
                        } else {
                            collisionData->normal.x = -dist[2].x;
                            collisionData->normal.y = -dist[2].y;
                            collisionData->normal.z = -dist[2].z;
                        }
                        ret = TRUE;
                    }
                }
                tri[00] = tri[01];
                tri[01] = *&tri[02];
                isBackwardsTriangle ^= 1;
                _triangleGroup = (TriangleGroup*)(O_TRI + 1);
            } while (--remainingTriangles);
        }
    }

    return ret;
}

// .text:0x00000DF0 size:0x2F0 mapped:0x8063FE84
BALL_COLLISION_TYPE didCollideWithBoundingBoxes(VecSrcDst* inVec, CollisionStruct* outCollision, CollisionBox* boxes,
                                                s16 boxCount) {
    TriangleCollisionStruct collisionData;
    Vec diff[4];
    Mtx inverse;
    u8 flags[256];
    TriangleGroup** group;
    int count = boxCount;
    int i;
    u32 allOutside;
    AABB_Box* bounds = boxes->boundingBox;
    u8* flag;
    f32 length;

    memset(flags, 1, count);
    i = count;
    flag = flags;
    allOutside = TRUE;
    do {
        VECSubtract(&inVec->src, &bounds->a, &diff[0]);
        VECSubtract(&bounds->b, &inVec->src, &diff[1]);
        VECSubtract(&inVec->dst, &bounds->a, &diff[2]);
        VECSubtract(&bounds->b, &inVec->dst, &diff[3]);
        if (!SAME_SIDE(diff[0].x, diff[2].x, diff[1].x, diff[3].x) &&
            !SAME_SIDE(diff[0].y, diff[2].y, diff[1].y, diff[3].y) &&
            !SAME_SIDE(diff[0].z, diff[2].z, diff[1].z, diff[3].z)) {
            *flag = FALSE;
            allOutside = FALSE;
        }
        bounds++;
        flag++;
    } while (--i);
    if (allOutside) return BALL_COLLISION_TYPE_NONE;

    makeLookAtMatrix(collisionData.mtx1, &inVec->src, &upVec, &inVec->dst);
    length = dolsqrtf2(VECSquareDistance(&inVec->dst, &inVec->src));
    collisionData.distance = length;
    collisionData.collisionDistance = length;
    collisionData.collisionType = BALL_COLLISION_TYPE_NONE;
    flag = flags;
    group = boxes->triangleGroups;
    do {
        if (*flag++ == FALSE) {
            checkTriangleCollisions(&collisionData, *group);
        }
        group++;
    } while (--count);
    if (collisionData.collisionType != BALL_COLLISION_TYPE_NONE) {
        PSMTXInverse(collisionData.mtx1, inverse);
        Zneg.z = -collisionData.collisionDistance;
        MTXMultVec(inverse, &Zneg, &outCollision->position);
        PSMTXTranspose(collisionData.mtx1, inverse);
        MTXMultVec(inverse, &collisionData.normal, &outCollision->normal);
        VECNormalize(&outCollision->normal, &outCollision->normal);
        return collisionData.collisionType;
    }
    return BALL_COLLISION_TYPE_NONE;
}

// .text:0x00000A6C size:0x384 mapped:0x8063FB00
BALL_COLLISION_TYPE checkStatiumHazardCollisions(VecSrcDst* inVec, CollisionStruct* outCollision, int* hitObject) {
    TriangleCollisionStruct collisionData;
    Vec diff[4];
    Mtx inverse;
    Mtx lookAt;
    Vec boxMin, boxMax;
    u8 flags[256];
    int count = stadiumObjectCollision.boundingBoxCount;
    u32 area;
    u32 allOutside;
    u8* flag;
    u32 i, j;
    void* hazardData;
    TriangleGroup* group;
    f32 length;

    memset(flags, 1, count);
    area = stadiumObjectCollision.boundingBoxCount;
    flag = flags;
    allOutside = TRUE;
    while (area--) {
        getHazardBoundingBox(area, &boxMin, &boxMax);
        VECSubtract(&inVec->src, &boxMin, &diff[0]);
        VECSubtract(&boxMax, &inVec->src, &diff[1]);
        VECSubtract(&inVec->dst, &boxMin, &diff[2]);
        VECSubtract(&boxMax, &inVec->dst, &diff[3]);
        if (!SAME_SIDE(diff[0].x, diff[2].x, diff[1].x, diff[3].x) &&
            !SAME_SIDE(diff[0].y, diff[2].y, diff[1].y, diff[3].y) &&
            !SAME_SIDE(diff[0].z, diff[2].z, diff[1].z, diff[3].z)) {
            *flag = FALSE;
            allOutside = FALSE;
        }
        flag++;
    }
    if (allOutside) return BALL_COLLISION_TYPE_NONE;

    makeLookAtMatrix(lookAt, &inVec->src, &UpVec, &inVec->dst);
    length = dolsqrtf2(VECSquareDistance(&inVec->dst, &inVec->src));
    collisionData.distance = length;
    collisionData.collisionDistance = length;
    collisionData.collisionType = BALL_COLLISION_TYPE_NONE;

    i = stadiumObjectCollision.boundingBoxCount;
    flag = flags;
    while (i--) {
        if (*flag++ != FALSE) continue;
        j = getHazardBoxObjects(i, &hazardData);
        while (j--) {
            group = getStadiumHazardTriangles(g_d_GameSettings.StadiumID, ((int*)hazardData)[j],
                                              collisionData.mtx1);
            if (group != NULL) {
                PSMTXConcat(lookAt, collisionData.mtx1, collisionData.mtx1);
                if (checkTriangleCollisions(&collisionData, *(TriangleGroup**)((u8*)group + 8))) {
                    *hitObject = ((int*)hazardData)[j];
                }
            }
        }
    }
    if (collisionData.collisionType != BALL_COLLISION_TYPE_NONE) {
        PSMTXCopy(lookAt, collisionData.mtx1);
        PSMTXInverse(collisionData.mtx1, inverse);
        hitPointInRaySpace.z = -collisionData.collisionDistance;
        MTXMultVec(inverse, &hitPointInRaySpace, &outCollision->position);
        PSMTXTranspose(collisionData.mtx1, inverse);
        MTXMultVec(inverse, &collisionData.normal, &outCollision->normal);
        VECNormalize(&outCollision->normal, &outCollision->normal);
        return collisionData.collisionType;
    }
    return BALL_COLLISION_TYPE_NONE;
}

// .text:0x00000914 size:0x158 mapped:0x8063F9A8
BALL_COLLISION_TYPE checkCollision(VecSrcDst* inVec, CollisionStruct* outCollision, int collisionCheckType,
                                   BOOL useBallCoords) {
    VecSrcDst p;
    int objectIndex;
    BALL_COLLISION_TYPE ret = 0;
    do {
        if (collisionCheckType) {
            if (useBallCoords && (g_d_GameSettings.StadiumID == STADIUM_ID_WARIO_PALACE ||
                                  g_d_GameSettings.StadiumID == STADIUM_ID_YOHSI_PARK ||
                                  g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE)) {
                memcpy(&p.dst, &g_Ball.ballPosition, sizeof(p.dst));
                memcpy(&p.src, &g_Ball.pastCoordinates[4], sizeof(p.src));
                p.src.y *= -1.f;
                p.dst.y *= -1.f;
            } else {
                memcpy(&p, inVec, sizeof(p));
            }
            ret = checkStatiumHazardCollisions(&p, outCollision, &objectIndex);
            if (ret) {
                if (collisionCheckType == COLLISION_CHECK_HAZARDS_AND_BOXES_IGNORE_FOUL && (ret & BALL_COLLISION_TYPE_FOUL)) {
                    ret = BALL_COLLISION_TYPE_NONE;
                } else {
                    callStadiumObjectHitFunc(g_d_GameSettings.StadiumID, objectIndex, ret, outCollision);
                    break;
                }
            }
        }
        if (collisionCheckType != COLLISION_CHECK_HAZARDS_ONLY) {
            ret = didCollideWithBoundingBoxes(inVec, outCollision, g_StadiumDetails.pCollisionBoxes,
                                              g_StadiumDetails.numCollisionBoxes);
        }
    } while (0);
    return ret;
}

// .text:0x000008D4 size:0x40 mapped:0x8063F968
BALL_COLLISION_TYPE checkStadiumBoundingBoxCollision(VecSrcDst* inVec, CollisionStruct* outCollision) {
    if (g_StadiumDetails.pCollisionBoxes_778 != NULL) {
        return didCollideWithBoundingBoxes(inVec, outCollision, g_StadiumDetails.pCollisionBoxes_778,
                                           g_StadiumDetails.numCollisionBoxes_77C);
    }
    return BALL_COLLISION_TYPE_NONE;
}
