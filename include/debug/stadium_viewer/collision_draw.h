#ifndef __DEBUG_STADIUM_VIEWER_COLLISION_DRAW_H_
#define __DEBUG_STADIUM_VIEWER_COLLISION_DRAW_H_

#include "mssbTypes.h"
#include "Dolphin/gd.h"
#include "Dolphin/mtx.h"
#include "debug/stadium_viewer/stadium_viewer.h"

struct DrawCallbackNode;

typedef struct PickState {
    /*0x00*/ Mtx mtx;
    /*0x30*/ u8 pad30[0x30];
    /*0x60*/ Vec normal;
    /*0x6C*/ f32 length; // of the ray
    /*0x70*/ f32 dist;
    /*0x74*/ u16 hit;
} PickState;

extern Vec gCollisionRay[2]; // start, end

void collisionView_queueDraw(void);
void collisionView_draw(struct DrawCallbackNode* node);
void collisionView_drawBox(StadiumPartBox *boxes, s32 idx);
void collisionView_drawBoxFace(s32 a, s32 b, s32 c, s32 d, s32 e);
void collisionView_drawPrims(DlPrim *p);
void collisionView_writeKeyedVertex(Vec *p, u32 key);
void collisionView_writeVertex(Vec *p);
void collisionView_drawSegment(Vec *ends);
u32 collisionView_raycast(Vec *ray, Vec *out);
void collisionView_raycastPrims(PickState *st, DlPrim *p);
void stadiumView_relocateCollision(DbgOffsetTable *table);

#endif // !__DEBUG_STADIUM_VIEWER_COLLISION_DRAW_H_
