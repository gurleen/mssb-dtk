#include "C3/control/frustum.h"
#include "Dolphin/mtxext.h"

u8 cullBoxEdges[12][2] = {
    {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
    {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7},
};

u8 cullBoxFaces[6][4] = {
    {0, 3, 7, 4}, {2, 1, 5, 6}, {0, 1, 2, 3}, {7, 6, 5, 4}, {3, 2, 6, 7}, {0, 4, 5, 1},
};

Frustum cullFrustums[4];

// Tests the six faces of each box against the other's corners (frustum faces
// against the object box, then the box's faces against the frustum).
static inline s32 testFaces(u8* table, Vec* frustumCorners, Vec* worldBox, Vec* face) {
    u8* worldIdx;
    s32 hit;
    s32 j;
    u8* frustumIdx;
    s32 result;

    j = 6;
    frustumIdx = table;
    hit = 0;
    for (; j != 0; j--) {
        face[0] = frustumCorners[frustumIdx[0]];
        face[1] = frustumCorners[frustumIdx[1]];
        face[2] = frustumCorners[frustumIdx[2]];
        face[3] = frustumCorners[frustumIdx[3]];
        frustumIdx += 4;
        result = checkPlaneIntersection(face, worldBox);
        if (result > 0) {
            return 1;
        }
        hit |= result;
    }
    if (hit == 0) {
        return 2;
    }

    j = 6;
    worldIdx = cullBoxFaces[0];
    hit = 0;
    for (; j != 0; j--) {
        face[0] = worldBox[worldIdx[0]];
        face[1] = worldBox[worldIdx[1]];
        face[2] = worldBox[worldIdx[2]];
        face[3] = worldBox[worldIdx[3]];
        worldIdx += 4;
        result = checkPlaneIntersection(face, frustumCorners);
        if (result > 0) {
            return 1;
        }
        hit |= result;
    }
    if (hit == 0) {
        return 2;
    }
    return 0;
}

s32 checkObjectVisibility(s32 slot, Vec* box, MtxPtr mtx) {
    Vec face[4];
    Vec worldBox[8];
    Vec clipBox[8];
    s32 i;
    u8 f;
    u8 andFlags;
    u8 orFlags;

    PSMTXMultVecArray(mtx, box, worldBox, 8);
    PSMTX44MultVecArray(cullFrustums[slot].proj, worldBox, clipBox, 8);

    andFlags = 0x3F;
    orFlags = 0;
    i = 0;
    do {
        f = (clipBox[i].x < -1.0f) | ((clipBox[i].x > 1.0f) << 1);
        f |= (clipBox[i].y < -1.0f) << 2;
        f |= (clipBox[i].y > 1.0f) << 3;
        f |= (worldBox[i].z < cullFrustums[slot].minZ) << 4;
        f |= (worldBox[i].z > cullFrustums[slot].maxZ) << 5;
        if (f == 0) {
            return 1;
        }
        andFlags &= f;
        orFlags |= f;
    } while (++i < 8);

    if ((andFlags & 0x30U) == 0x10U || (andFlags & 0x30U) == 0x20U) {
        return 0;
    }
    if (!(orFlags & 0x20)) {
        if ((andFlags & 3U) == 1U || (andFlags & 3U) == 2U) {
            return 0;
        }
        if ((andFlags & 0xCU) == 4U || (andFlags & 0xCU) == 8U) {
            return 0;
        }
    }

    return testFaces(cullBoxFaces[0], cullFrustums[slot].corners, worldBox, face);
}

void setCullFrustum(s32 slot, f32 bottom, f32 top, f32 left, f32 right, f32 minZ, f32 maxZ, f32 dist) {
    f32 invDist;
    f32 r;
    f32 l;
    f32 t;
    f32 b;

    cullFrustums[slot].minZ = minZ;
    cullFrustums[slot].maxZ = maxZ;

    cullFrustums[slot].proj[0][0] = (2.0f * dist) / (right - left);
    cullFrustums[slot].proj[0][1] = 0.0f;
    cullFrustums[slot].proj[0][2] = 0.0f;
    cullFrustums[slot].proj[0][3] = 0.0f;
    cullFrustums[slot].proj[1][0] = 0.0f;
    cullFrustums[slot].proj[1][1] = (2.0f * dist) / (top - bottom);
    cullFrustums[slot].proj[1][2] = 0.0f;
    cullFrustums[slot].proj[1][3] = 0.0f;
    cullFrustums[slot].proj[2][0] = 0.0f;
    cullFrustums[slot].proj[2][1] = 0.0f;
    cullFrustums[slot].proj[2][2] = (maxZ + minZ) / (maxZ - minZ);
    cullFrustums[slot].proj[2][3] = -2.0f * (maxZ * minZ) / (maxZ - minZ);
    cullFrustums[slot].proj[3][0] = 0.0f;
    cullFrustums[slot].proj[3][1] = 0.0f;
    cullFrustums[slot].proj[3][2] = 1.0f;
    cullFrustums[slot].proj[3][3] = 0.0f;

    invDist = 1.0f / dist;
    b = bottom * invDist;
    t = top * invDist;
    l = left * invDist;
    r = right * invDist;

    cullFrustums[slot].corners[0].x = cullFrustums[slot].corners[4].x = l * maxZ;
    cullFrustums[slot].corners[3].x = cullFrustums[slot].corners[7].x = l * minZ;
    cullFrustums[slot].corners[1].x = cullFrustums[slot].corners[5].x = r * maxZ;
    cullFrustums[slot].corners[2].x = cullFrustums[slot].corners[6].x = r * minZ;
    cullFrustums[slot].corners[0].y = cullFrustums[slot].corners[1].y = b * maxZ;
    cullFrustums[slot].corners[2].y = cullFrustums[slot].corners[3].y = b * minZ;
    cullFrustums[slot].corners[4].y = cullFrustums[slot].corners[5].y = t * maxZ;
    cullFrustums[slot].corners[6].y = cullFrustums[slot].corners[7].y = t * minZ;
    cullFrustums[slot].corners[0].z = cullFrustums[slot].corners[1].z = cullFrustums[slot].corners[4].z = cullFrustums[slot].corners[5].z = maxZ;
    cullFrustums[slot].corners[2].z = cullFrustums[slot].corners[3].z = cullFrustums[slot].corners[6].z = cullFrustums[slot].corners[7].z = minZ;
}

s32 checkPlaneIntersection(Vec* face, Vec* pts) {
    s32 i;
    u8 sides[8];
    Vec hit;
    f32 dists[8];
    Vec v[4];
    Vec cross[4];
    f32 planeD;
    f32 dist;
    f32 denom;
    f32 t;
    s32 anyNeg;
    s32 k;
    s32 a;
    s32 b;
    u8* edge;
    Vec* p;

    PSVECSubtract(&face[1], &face[0], &v[0]);
    PSVECSubtract(&face[2], &face[1], &v[1]);
    PSVECCrossProduct(&v[0], &v[1], &v[2]);
    planeD = PSVECDotProduct(&v[2], &face[0]);

    anyNeg = 0;
    p = pts;
    for (i = 0; i < 8; i++) {
        dist = PSVECDotProduct(&v[2], p) - planeD;
        dists[i] = dist;
        sides[i] = ((dist < 0.0f) << 3) | ((dist > 0.0f) << 2);
        anyNeg |= dist < 0.0f;
        p++;
    }
    if (anyNeg == 0) {
        return 0;
    }

    edge = cullBoxEdges[0];
    i = 0;
    do {
        a = edge[0];
        b = edge[1];
        edge += 2;
        if ((sides[a] | sides[b]) != 0xC) {
            continue;
        }
        denom = dists[a] - dists[b];
        if (denom) {
            t = dists[a] / denom;
            hit.x = t * (pts[b].x - pts[a].x) + pts[a].x;
            hit.y = t * (pts[b].y - pts[a].y) + pts[a].y;
            hit.z = t * (pts[b].z - pts[a].z) + pts[a].z;

            PSVECSubtract(&face[0], &hit, &v[0]);
            PSVECSubtract(&face[1], &hit, &v[1]);
            PSVECSubtract(&face[2], &hit, &v[2]);
            PSVECSubtract(&face[3], &hit, &v[3]);
            PSVECCrossProduct(&v[0], &v[1], &cross[0]);
            PSVECCrossProduct(&v[1], &v[2], &cross[1]);
            PSVECCrossProduct(&v[2], &v[3], &cross[2]);
            PSVECCrossProduct(&v[3], &v[0], &cross[3]);

            for (k = 0; k < 4; k++) {
                if (PSVECDotProduct(&cross[k], &cross[(k + 1) & 3]) < 0.0f) {
                    goto next;
                }
            }
            return 1;
        }
    next:;
    } while (++i < 12);
    return -1;
}
