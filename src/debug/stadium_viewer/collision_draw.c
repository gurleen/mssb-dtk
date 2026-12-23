#define REP_HEADER_DATA_FN getRepHeaderData_rep00B0
#include "debug/stadium_viewer/collision_draw.h"
#include "header_rep_data.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "Dolphin/os.h"
#include "Dolphin/OS/OSCache.h"
#include "stl/math.h"
#include "main/graphics/look_at.h"
#include <string.h>
#include "main/graphics/graphic.h"
#include "main/system/main.h"


Vec gCollisionRay[2] = {{0.21f, -3.f, 17.26f}, {0.21f, 3.f, 17.26f}}; // start, end
static Vec gRayUp = {0.f, 1.f, 0.f};
static Vec gRayHitLocal = {0.f, 0.f, 0.f};
/* Entries of gCollisionColors. The first twelve are the surface colours (see surfaceColor). */
enum {
    COLLISION_COLOR_BOX = 12, // one per face
    COLLISION_COLOR_EDGE = 18,
    COLLISION_COLOR_SEGMENT_START,
    COLLISION_COLOR_SEGMENT_END,
    COLLISION_COLOR_COUNT,
};

static GXColor gCollisionColors[COLLISION_COLOR_COUNT] ATTRIBUTE_ALIGN(32) = {
    {0x00, 0xC0, 0x00, 0xFF},
    {0x00, 0x70, 0x00, 0xFF},
    {0x00, 0x00, 0xC0, 0xFF},
    {0x00, 0x00, 0x70, 0xFF},
    {0xC0, 0x00, 0x00, 0xFF},
    {0x70, 0x00, 0x00, 0xFF},
    {0xC0, 0xC0, 0x00, 0xFF},
    {0x70, 0x70, 0x00, 0xFF},
    {0x00, 0xC0, 0xC0, 0xFF},
    {0x00, 0x70, 0x70, 0xFF},
    {0xC0, 0x00, 0xC0, 0xFF},
    {0x70, 0x00, 0x70, 0xFF},
    {0xFF, 0x00, 0x00, 0x40},
    {0x00, 0xFF, 0x00, 0x40},
    {0xFF, 0xFF, 0x00, 0x40},
    {0x00, 0x00, 0xFF, 0x40},
    {0xFF, 0x00, 0xFF, 0x40},
    {0x00, 0xFF, 0xFF, 0x40},
    {0xC0, 0xC0, 0x20, 0xFF},
    {0xFF, 0xFF, 0xFF, 0xFF},
    {0x3A, 0x6E, 0xA5, 0xFF},
};
static GXColor gCollisionClearColor = {0x00, 0x00, 0x00, 0x00};


DrawCallbackNode gCollisionDraw[2] = {{0, collisionView_draw}, {0, collisionView_draw}};

#define FBITS(f) (*(u32 *)&(f))
#define FLOAT_SIGN_MASK 0x80000000
#define DL_BUFFER_SIZE 0x80000
/* DlPrim.type: 0 is a triangle list, any other value is a strip. */
#define DL_PRIM_TRIANGLES 0
/* Per-box flags in collisionView_raycast: a box the ray misses is RAY_BOX_MISS. */
#define RAY_BOX_CANDIDATE 0
#define RAY_BOX_MISS 1

static Vec gBoxCorners[8] ATTRIBUTE_ALIGN(32);

static inline void dlWriteU8(u8 v) {
    GDOverflowCheck(1);
    __GDWrite(v);
}

static inline void dlWriteU16(u16 v) {
    GDOverflowCheck(2);
    __GDWrite((v >> 8) & 0xFF);
    __GDWrite(v & 0xFF);
}

static inline void dlWriteBits(u32 bits) {
    __GDWrite(bits >> 24);
    __GDWrite((bits >> 16) & 0xFF);
    __GDWrite((bits >> 8) & 0xFF);
    __GDWrite(bits & 0xFF);
}

static inline void dlWriteF32(f32 v) {
    GDOverflowCheck(4);
    dlWriteBits(FBITS(v));
}

static inline void dlPos(f32 x, f32 y, f32 z) {
    dlWriteF32(x);
    dlWriteF32(y);
    dlWriteF32(z);
}

static inline void dlVertex(const Vec *p, u8 idx) {
    dlPos(p->x, p->y, p->z);
    dlWriteU8(idx);
}

// The low 7 bits are the surface, from 1; the bits above pick the darker shade.
static inline u32 surfaceColor(u32 key) {
    return (key >> 7) + ((key & 0x7F) - 1) * 2;
}

static inline void dlVertexKey(const Vec *p, u32 key) {
    dlPos(p->x, p->y, p->z);
    GDOverflowCheck(1);
    __GDWrite(surfaceColor(key));
}

static inline void dlWriteByte(u32 v) {
    GDOverflowCheck(1);
    __GDWrite(v);
}

static inline void dlVertexOf(const DlVertex *v) {
    dlPos(v->pos.x, v->pos.y, v->pos.z);
    dlWriteByte(surfaceColor(v->key));
}

static inline void copyVec(Vec *dst, const Vec *src) {
    *dst = *src;
}

// .text:0x00004DD8 size:0xC0
void stadiumView_relocateCollision(DbgOffsetTable *table) {
    u32 *p;
    s32 i;

    gStadiumView.boxCount = table->count;
    gStadiumView.collision = (CollisionList *)table->offsets;
    p = table->offsets;
    for (i = (s16)table->count; i >= 0; i--) {
        *p++ += (u32)table;
    }
}

// .text:0x00004A24 size:0x3B4
void collisionView_raycastPrims(PickState *st, DlPrim *prim) {
    Vec t[3];
    Vec e[3];
    u32 cnt;
    u32 flip;
    u8 type;
    DlVertex *v = (DlVertex *)prim; // also walks from one list to the next

    while (TRUE) {
        cnt = ((DlPrim *)v)->count;
        if (cnt == 0) {
            break;
        }
        type = ((DlPrim *)v)->type;
        v = ((DlPrim *)v)->verts;
        if (type == DL_PRIM_TRIANGLES) {
            do {
                f32 hitT;
                BOOL in;
                PSMTXMultVec(st->mtx, &v[0].pos, &t[0]);
                PSMTXMultVec(st->mtx, &v[1].pos, &t[1]);
                PSMTXMultVec(st->mtx, &v[2].pos, &t[2]);
                in = t[0].x * t[1].y - t[1].x * t[0].y >= 0.0f;
                in &= t[1].x * t[2].y - t[2].x * t[1].y >= 0.0f;
                in &= t[2].x * t[0].y - t[0].x * t[2].y >= 0.0f;
                if (in) {
                    PSVECSubtract(&t[1], &t[0], &e[0]);
                    PSVECSubtract(&t[2], &t[1], &e[1]);
                    PSVECCrossProduct(&e[0], &e[1], &e[2]);
                    hitT = -PSVECDotProduct(&e[2], &t[0]) / e[2].z;
                    if (hitT >= 0.0f && st->dist > hitT) {
                        st->dist = hitT;
                        st->hit = v[2].key;
                        copyVec(&st->normal, &e[2]);
                    }
                }
                v += 3;
            } while (--cnt != 0);
        } else {
            flip = 0;
            PSMTXMultVec(st->mtx, &v[0].pos, &t[0]);
            PSMTXMultVec(st->mtx, &v[1].pos, &t[1]);
            v += 2;
            do {
                u32 inside;
                PSMTXMultVec(st->mtx, &v->pos, &t[2]);
                e[0].x = t[0].x * t[1].y - t[1].x * t[0].y;
                e[0].y = t[1].x * t[2].y - t[2].x * t[1].y;
                e[0].z = t[2].x * t[0].y - t[0].x * t[2].y;
                if (flip != 0) {
                    inside = (e[0].x <= 0.0f) & (e[0].y <= 0.0f) & (e[0].z <= 0.0f);
                } else {
                    inside = (e[0].x >= 0.0f) & (e[0].y >= 0.0f) & (e[0].z >= 0.0f);
                }
                if (inside) {
                    f32 hitT;
                    PSVECSubtract(&t[1], &t[0], &e[0]);
                    PSVECSubtract(&t[2], &t[1], &e[1]);
                    PSVECCrossProduct(&e[0], &e[1], &e[2]);
                    hitT = -PSVECDotProduct(&e[2], &t[0]) / e[2].z;
                    if (hitT >= 0.0f && st->dist > hitT) {
                        st->dist = hitT;
                        st->hit = v->key;
                        if (flip == 0) {
                            copyVec(&st->normal, &e[2]);
                        } else {
                            st->normal.x = -e[2].x;
                            st->normal.y = -e[2].y;
                            st->normal.z = -e[2].z;
                        }
                    }
                }
                copyVec(&t[0], &t[1]);
                copyVec(&t[1], &t[2]);
                flip ^= 1;
                v++;
            } while (--cnt != 0);
        }
    }
}

// .text:0x00004728 size:0x2FC
u32 collisionView_raycast(Vec *ray, Vec *out) {
    u8 flags[260];
    PickState st;
    Vec d[4];
    Mtx inv;
    s32 i;
    u32 allOut;
    StadiumPartBox *box;
    DlPrim **item;
    u8 *flag;
    f32 dist;

    box = gStadiumView.collision->boxes;
    memset(flags, RAY_BOX_MISS, gStadiumView.boxCount);
    allOut = TRUE;
    flag = flags;
    i = gStadiumView.boxCount;
    do {
        PSVECSubtract(&ray[0], &box->min, &d[0]);
        PSVECSubtract(&box->max, &ray[0], &d[1]);
        PSVECSubtract(&ray[1], &box->min, &d[2]);
        PSVECSubtract(&box->max, &ray[1], &d[3]);
        if (!(((FBITS(d[0].x) & FBITS(d[2].x)) | (FBITS(d[1].x) & FBITS(d[3].x))) & FLOAT_SIGN_MASK) &&
            !(((FBITS(d[0].y) & FBITS(d[2].y)) | (FBITS(d[1].y) & FBITS(d[3].y))) & FLOAT_SIGN_MASK) &&
            !(((FBITS(d[0].z) & FBITS(d[2].z)) | (FBITS(d[1].z) & FBITS(d[3].z))) & FLOAT_SIGN_MASK)) {
            *flag = RAY_BOX_CANDIDATE;
            allOut = FALSE;
        }
        box++;
        flag++;
    } while (--i != 0);
    if (allOut) {
        return 0;
    }
    makeLookAtMatrix(st.mtx, &ray[0], &gRayUp, &ray[1]);
    dist = dolsqrtf2(PSVECSquareDistance(&ray[1], &ray[0]));
    flag = flags;
    i = gStadiumView.boxCount;
    item = gStadiumView.collision->prims;
    st.length = dist;
    st.dist = dist;
    st.hit = 0;
    do {
        if (*flag++ == RAY_BOX_CANDIDATE) {
            collisionView_raycastPrims(&st, *item);
        }
        item++;
    } while (--i != 0);
    if (st.hit != 0) {
        PSMTXInverse(st.mtx, inv);
        gRayHitLocal.z = -st.dist;
        PSMTXMultVec(inv, &gRayHitLocal, &out[0]);
        PSMTXTranspose(st.mtx, inv);
        PSMTXMultVec(inv, &st.normal, &out[1]);
        PSVECNormalize(&out[1], &out[1]);
        return st.hit;
    }
    return 0;
}

// .text:0x00004290 size:0x498
void collisionView_drawSegment(Vec *ends) {
    dlWriteU8(GX_LINES);
    dlWriteU16(2);
    dlVertex(&ends[0], COLLISION_COLOR_SEGMENT_START);
    dlVertex(&ends[1], COLLISION_COLOR_SEGMENT_END);
}

// .text:0x00004074 size:0x21C
void collisionView_writeVertex(Vec *p) {
    dlVertex(p, COLLISION_COLOR_EDGE);
}

// .text:0x00003E38 size:0x23C
void collisionView_writeKeyedVertex(Vec *p, u32 key) {
    dlVertexKey(p, key);
}

// .text:0x000025BC size:0x187C
void collisionView_drawPrims(DlPrim *prim) {
    u32 left;
    DlVertex *vi;
    DlVertex *v;
    u32 key;
    u32 i;
    u32 cnt;
    u32 n;
    DlPrim *p = prim;
    DlVertex *v2;
    u32 prev;

    do {
        n = p->count;
        if (p->type == DL_PRIM_TRIANGLES) {
            v2 = p->verts;
            i = n * 3;
            dlWriteU8(GX_TRIANGLES);
            dlWriteU16(i);
            for (; i != 0; i--) {
                dlVertexOf(v2);
                v2++;
            }
            v = p->verts;
            for (i = n; i != 0; i--) {
                DlVertex *start;
                dlWriteU8(GX_LINESTRIP);
                dlWriteU16(4);
                start = v;
                dlVertex(&v++->pos, COLLISION_COLOR_EDGE);
                dlVertex(&v++->pos, COLLISION_COLOR_EDGE);
                dlVertex(&v++->pos, COLLISION_COLOR_EDGE);
                dlVertex(&start->pos, COLLISION_COLOR_EDGE);
            }
        } else {
            cnt = 0;
            left = n + 2;
            v = p->verts;
            prev = p->verts[0].key;
            for (; left != 0; v++, left--) {
                cnt++;
                if (prev != v->key) {
                    prev = v->key;
                    cnt += 2;
                }
            }
            v = p->verts;
            prev = v->key;
            dlWriteU8(GX_TRIANGLESTRIP);
            dlWriteU16(cnt);
            for (i = n + 2; i != 0; v++, i--) {
                key = v->key;
                if (prev != key) {
                    u8 idx;
                    prev = key;
                    dlVertexKey(&v[-2].pos, key);
                    idx = surfaceColor(key);
                    dlVertex(&v[-1].pos, idx);
                }
                dlVertexKey(&v->pos, key);
            }
            i = n + 2;
            vi = p->verts;
            dlWriteU8(GX_LINESTRIP);
            dlWriteU16(i);
            for (; i != 0; i--) {
                dlVertex(&vi++->pos, COLLISION_COLOR_EDGE);
            }
            vi = p->verts;
            i = (n + 3) >> 1;
            dlWriteU8(GX_LINESTRIP);
            dlWriteU16(i);
            for (; i != 0; i--) {
                dlVertex(&vi->pos, COLLISION_COLOR_EDGE);
                vi += 2;
            }
            vi = &p->verts[1];
            i = (n + 2) >> 1;
            dlWriteU8(GX_LINESTRIP);
            dlWriteU16(i);
            for (; i != 0; i--) {
                dlVertex(&vi->pos, COLLISION_COLOR_EDGE);
                vi += 2;
            }
        }
        p = (DlPrim *)v;
    } while (*(u32 *)p != 0);
}

// .text:0x00001DBC size:0x800
void collisionView_drawBoxFace(s32 a, s32 b, s32 c, s32 d, s32 e) {
    u8 idx;
    dlVertex(&gBoxCorners[a], e);
    idx = e;
    dlVertex(&gBoxCorners[b], idx);
    dlVertex(&gBoxCorners[c], idx);
    dlVertex(&gBoxCorners[d], idx);
}

// .text:0x00001BF8 size:0x1C4
void collisionView_drawBox(StadiumPartBox *boxes, s32 idx) {
    StadiumPartBox *b = &boxes[idx];

    gBoxCorners[0].x = b->min.x;
    gBoxCorners[0].y = b->min.y;
    gBoxCorners[0].z = b->max.z;
    gBoxCorners[1].x = b->max.x;
    gBoxCorners[1].y = b->min.y;
    gBoxCorners[1].z = b->max.z;
    gBoxCorners[2].x = b->max.x;
    gBoxCorners[2].y = b->min.y;
    gBoxCorners[2].z = b->min.z;
    gBoxCorners[3].x = b->min.x;
    gBoxCorners[3].y = b->min.y;
    gBoxCorners[3].z = b->min.z;
    gBoxCorners[4].x = b->min.x;
    gBoxCorners[4].y = b->max.y;
    gBoxCorners[4].z = b->max.z;
    gBoxCorners[5].x = b->max.x;
    gBoxCorners[5].y = b->max.y;
    gBoxCorners[5].z = b->max.z;
    gBoxCorners[6].x = b->max.x;
    gBoxCorners[6].y = b->max.y;
    gBoxCorners[6].z = b->min.z;
    gBoxCorners[7].x = b->min.x;
    gBoxCorners[7].y = b->max.y;
    gBoxCorners[7].z = b->min.z;
    dlWriteU8(GX_QUADS);
    dlWriteU16(24);
    collisionView_drawBoxFace(7, 6, 2, 3, COLLISION_COLOR_BOX);
    collisionView_drawBoxFace(5, 4, 0, 1, COLLISION_COLOR_BOX + 1);
    collisionView_drawBoxFace(3, 2, 1, 0, COLLISION_COLOR_BOX + 2);
    collisionView_drawBoxFace(4, 5, 6, 7, COLLISION_COLOR_BOX + 3);
    collisionView_drawBoxFace(4, 7, 3, 0, COLLISION_COLOR_BOX + 4);
    collisionView_drawBoxFace(6, 5, 1, 2, COLLISION_COLOR_BOX + 5);
}

// .text:0x000019AC size:0x24C
void collisionView_draw(DrawCallbackNode* node) {
    u32 size;
    u32 i;
    DlPrim **item;
    Vec hit[2]; // the point, then the end of its normal

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCopyClear(gCollisionClearColor, 0xFFFFFF);
    GXSetCullMode(GX_CULL_FRONT);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_INDEX8);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetArray(GX_VA_CLR0, gCollisionColors, 4);
    GXSetLineWidth(0x12, GX_TO_ONE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXLoadPosMtxImm(gStadiumView.view, GX_PNMTX0);
    item = gStadiumView.collision->prims;
    GDInitGDLObj(&gStadiumView.gdl, gStadiumView.dlBuf, DL_BUFFER_SIZE);
    __GDCurrentDL = &gStadiumView.gdl;
    if (gStadiumView.selected < 0) {
        for (i = 0; i < gStadiumView.boxCount; i++) {
            collisionView_drawPrims(*item++);
        }
        collisionView_drawSegment(gCollisionRay);
    } else {
        collisionView_drawPrims(item[gStadiumView.selected]);
        collisionView_drawSegment(gCollisionRay);
        if (gStadiumView.showBoxes != 0) {
            collisionView_drawBox(gStadiumView.collision->boxes, gStadiumView.selected);
        }
    }
    if (collisionView_raycast(gCollisionRay, hit) != 0) {
        PSVECAdd(&hit[0], &hit[1], &hit[1]);
        collisionView_drawSegment(hit);
    }
    GDPadCurr32();
    size = gStadiumView.gdl.pDisplayListData - gStadiumView.gdl.begin;
    DCFlushRangeNoSync(gStadiumView.dlBuf, size);
    gStadiumView.dlSize = size;
    if (size > DL_BUFFER_SIZE) {
        OSReport("Gd Buffer overflow:%d\n", size);
        for (;;) {
        }
    }
    GXCallDisplayList(gStadiumView.dlBuf, size);
}

// .text:0x0000196C size:0x40
void collisionView_queueDraw(void) {
    addDrawCallback(0, &gCollisionDraw[drawBufferIndex]);
}
