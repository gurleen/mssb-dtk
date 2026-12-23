#include "main/ui/ui_keyframe.h"
#include "main/ui/bezier.h"
#include "main/ui/ui_draw.h"
#include "Dolphin/mtx.h"


/* Blends two record values, with inv and t from the enclosing function. */
#define BLEND(a, b) ((f32)(a) * inv + (f32)(b) * t)

static inline void getPathPoints(InterpPoint* pts, UIKeyframe* from, UIKeyframe* to) {
    Vec2s* toPoints;
    Vec2s* fromPoints;

    if (from->mode == UI_KEYFRAME_DISC) {
        fromPoints = from->u.disc.pathPoints;
        toPoints = to->u.disc.pathPoints;
    } else {
        fromPoints = from->u.sprite.pathPoints;
        toPoints = to->u.sprite.pathPoints;
    }

    pts[0].x = from->pos.x;
    pts[0].y = from->pos.y;
    pts[1].x = fromPoints[1].x;
    pts[1].y = fromPoints[1].y;
    pts[2].x = toPoints[0].x;
    pts[2].y = toPoints[0].y;
    pts[3].x = to->pos.x;
    pts[3].y = to->pos.y;
}

/* The point a fraction t along the path from one keyframe to the next. */
void uiPathPointAt(Vec2f* out, f32 t, UIKeyframe* from, UIKeyframe* to) {
    InterpPoint pts[4];

    getPathPoints(pts, from, to);
    BezierInterpolate(out, (Vec2f*)&pts[0], (Vec2f*)&pts[1], (Vec2f*)&pts[2], (Vec2f*)&pts[3], t);
}

/* A point on the smooth path through four records: mode 0 is between p0 and p1, 1 between p1 and p2,
 * and any other between p2 and p3. */
void interpolatePointsBezier_Vec2s(Vec2f* out, UIAnimRecord* p0, UIAnimRecord* p1, UIAnimRecord* p2, UIAnimRecord* p3, u32 mode, f32 t) {
    InterpPoint pts[10];

    pts[0].x = p0->pos.x;
    pts[0].y = p0->pos.y;
    pts[3].x = p1->pos.x;
    pts[3].y = p1->pos.y;
    pts[6].x = p2->pos.x;
    pts[6].y = p2->pos.y;
    pts[9].x = p3->pos.x;
    pts[9].y = p3->pos.y;

    if (mode == BEZIER_SEGMENT_FIRST) {
        computeBezierControlPoints(3, pts, TRUE, FALSE);
        BezierInterpolate(out, (Vec2f*)&pts[0], (Vec2f*)&pts[1], (Vec2f*)&pts[2], (Vec2f*)&pts[3], t);
    } else if (mode == BEZIER_SEGMENT_MIDDLE) {
        computeBezierControlPoints(3, pts, TRUE, FALSE);
        computeBezierControlPoints(6, pts, FALSE, TRUE);
        BezierInterpolate(out, (Vec2f*)&pts[3], (Vec2f*)&pts[4], (Vec2f*)&pts[5], (Vec2f*)&pts[6], t);
    } else {
        computeBezierControlPoints(6, pts, FALSE, TRUE);
        BezierInterpolate(out, (Vec2f*)&pts[6], (Vec2f*)&pts[7], (Vec2f*)&pts[8], (Vec2f*)&pts[9], t);
    }
}

static inline void blendColor(UIColor* out, UIColor* from, UIColor* to, f32 inv, f32 t) {
    out->channels[0] = inv * (f32)from->channels[0] + t * (f32)to->channels[0];
    out->channels[1] = inv * (f32)from->channels[1] + t * (f32)to->channels[1];
    out->channels[2] = inv * (f32)from->channels[2] + t * (f32)to->channels[2];
    out->channels[3] = inv * (f32)from->channels[3] + t * (f32)to->channels[3];
}

/* Blends two keyframes into a matrix and a draw block. Returns TRUE if the result is rotated. */
u32 blendUIKeyframes(Mtx dest, UIDrawBlock* out, UIKeyframe* from, UIKeyframe* to, Vec2f* pathPos, f32 t, f32 z) {
    Mtx trans;
    Mtx scale;
    Mtx rot;
    UIColor color;
    f32 inv = 1.0f - t;
    f32 pivotX = 0.0f;
    f32 pivotY = 0.0f;
    s32 colorStep;
    u8* blended;
    u8* fromColor;
    u8* toColor;
    u8* fromRow;
    u8* toRow;
    int i;
    int k;
    s16* fromRot;
    s16* toRot;
    u32 rotated;
    f32 angle;

    if (from->mode == UI_KEYFRAME_DISC) {
        // BUG: compares _1C, not the radius, with the second record's radius.
        out->discRadius = (from->u.disc._1C != to->u.disc.radius) ? BLEND(from->u.disc.radius, to->u.disc.radius)
                                                                    : (f32)from->u.disc.radius;
        out->discSegments = (from->u.disc.segments != to->u.disc.segments)
                                ? BLEND(from->u.disc.segments, to->u.disc.segments)
                                : (f32)from->u.disc.segments;
        out->discArcSegments = (from->u.disc.arcSegments != to->u.disc.arcSegments)
                                   ? BLEND(from->u.disc.arcSegments, to->u.disc.arcSegments)
                                   : (f32)from->u.disc.arcSegments;
        if (from->u.disc.colors[0].rgba != to->u.disc.colors[0].rgba) {
            blendColor(&out->colors[0], &from->u.disc.colors[0], &to->u.disc.colors[0], inv, t);
        } else {
            out->colors[0].rgba = from->u.disc.colors[0].rgba;
        }
        if (from->u.disc.colors[1].rgba != to->u.disc.colors[1].rgba) {
            blendColor(&out->colors[1], &from->u.disc.colors[1], &to->u.disc.colors[1], inv, t);
        } else {
            out->colors[1].rgba = from->u.disc.colors[1].rgba;
        }
        fromRot = from->u.disc.rot;
        toRot = to->u.disc.rot;
    } else {
        for (i = 0; i < 8; i++) {
            ((s32*)out->corners)[i] = BLEND(from->u.sprite.rect[i], to->u.sprite.rect[i]);
        }
        // Each corner's colour, or the first one four times when neither record has cornerColors.
        fromRow = (u8*)from;
        toRow = (u8*)to;
        blended = color.channels;
        colorStep = (from->cornerColors | to->cornerColors) * sizeof(UIColor);
        for (i = 0; i < 4; i++) {
            fromColor = ((UIKeyframe*)fromRow)->u.sprite.colors[0].channels;
            toColor = ((UIKeyframe*)toRow)->u.sprite.colors[0].channels;
            for (k = 3; k >= 0; k--) {
                if (fromColor[RGBA_CHANNEL(k)] != toColor[RGBA_CHANNEL(k)]) {
                    blended[RGBA_CHANNEL(k)] = inv * (f32)fromColor[RGBA_CHANNEL(k)] + t * (f32)toColor[RGBA_CHANNEL(k)];
                } else {
                    blended[RGBA_CHANNEL(k)] = fromColor[RGBA_CHANNEL(k)];
                }
                /* Subtract mode ignores alpha when drawn, so the colour is multiplied by alpha here. */
                if (from->renderMode == UI_RENDER_SUBTRACT && k <= 2) {
                    blended[RGBA_CHANNEL(k)] = color.channels[RGBA_CHANNEL(3)] * blended[RGBA_CHANNEL(k)] / 255;
                }
            }
            out->colors[i].rgba = color.rgba;
            fromRow += colorStep;
            toRow += colorStep;
        }
        fromRot = from->u.sprite.rot;
        toRot = to->u.sprite.rot;
    }

    if ((from->pivot.x ^ to->pivot.x) != 0) {
        pivotX = BLEND(from->pivot.x, to->pivot.x);
    } else if (from->pivot.x != 0) {
        pivotX = from->pivot.x;
    }
    if ((from->pivot.y ^ to->pivot.y) != 0) {
        pivotY = BLEND(from->pivot.y, to->pivot.y);
    } else if (from->pivot.y != 0) {
        pivotY = from->pivot.y;
    }

    PSMTXTrans(trans, -pivotX, -pivotY, 0.0f);
    PSMTXScale(scale, BLEND(from->scale.x / UI_SCALE_ONE, to->scale.x / UI_SCALE_ONE),
               BLEND(from->scale.y / UI_SCALE_ONE, to->scale.y / UI_SCALE_ONE), 1.0f);
    PSMTXConcat(scale, trans, scale);

    rotated = FALSE;
    i = 3;
    while (i-- != 0) {
        angle = inv * (fromRot[i] / UI_ANGLE_FULL_TURN) + t * (toRot[i] / UI_ANGLE_FULL_TURN);
        rotated |= !!angle;
        if (angle) {
            angle *= 6.2831855f;
            switch (i) {
            case 0:
                PSMTXRotRad(rot, 'X', angle);
                break;
            case 1:
                PSMTXRotRad(rot, 'Y', angle);
                break;
            case 2:
                PSMTXRotRad(rot, 'Z', angle);
                break;
            }
            PSMTXConcat(rot, scale, scale);
        }
    }

    PSMTXTrans(trans, pivotX, pivotY, 0.0f);
    if (from->onPath) {
        trans[0][3] += pathPos->x;
        trans[1][3] += pathPos->y;
    } else {
        trans[0][3] += BLEND(from->pos.x, to->pos.x);
        trans[1][3] += BLEND(from->pos.y, to->pos.y);
    }
    trans[2][3] = z;
    PSMTXConcat(trans, scale, dest);
    return rotated;
}

/* blendUIKeyframes for the UIAnimRecord layouts. */
u32 blendUIAnimKeyframes(Mtx dest, UIDrawBlock* out, UIAnimRecord* from, UIAnimRecord* to, UIColorTable* colorTable, Vec2f* pathPos, f32 t) {
    Mtx trans;
    Mtx scale;
    Mtx rot;
    f32 sinCos[4];
    Quaternion quat;
    UIColor color;
    f32 inv = 1.0f - t;
    f32 angle;
    f32 pivotX = 0.0f;
    f32 pivotY = 0.0f;
    f32 fromAxis;
    f32 toAxis;
    s32 i;
    Vec2s* fromCorner;
    Vec2s* toCorner;
    Vec2l* corner;

    if ((from->pivot.x ^ to->pivot.x) != 0) {
        pivotX = BLEND(from->pivot.x, to->pivot.x);
    } else if (from->pivot.x != 0) {
        pivotX = from->pivot.x;
    }
    if ((from->pivot.y ^ to->pivot.y) != 0) {
        pivotY = BLEND(from->pivot.y, to->pivot.y);
    } else if (from->pivot.y != 0) {
        pivotY = from->pivot.y;
    }

    PSMTXIdentity(scale);
    scale[0][0] = BLEND(from->scale.x / UI_SCALE_ONE, to->scale.x / UI_SCALE_ONE);
    scale[1][1] = BLEND(from->scale.y / UI_SCALE_ONE, to->scale.y / UI_SCALE_ONE);
    scale[0][3] = scale[0][0] * -pivotX;
    scale[1][3] = scale[1][1] * -pivotY;

    if (from->rot != to->rot) {
        angle = BLEND(from->rot / UI_ANGLE_FULL_TURN, to->rot / UI_ANGLE_FULL_TURN);
    } else {
        angle = from->rot / UI_ANGLE_FULL_TURN;
    }
    if (angle) {
        angle *= 360.0f;
        if (from->turnsAboutY != to->turnsAboutY) {
            // The axis turns between Y and Z as t goes from 0 to 1.
            angle *= 0.5f;
            getSinCos(1.5707964f * t, sinCos);
            fromAxis = sinCos[from->turnsAboutY];
            toAxis = sinCos[to->turnsAboutY];
            getSinCos(MTXDegToRad(angle), sinCos);
            quat.x = 0.0f;
            quat.y = fromAxis * sinCos[0];
            quat.z = toAxis * sinCos[0];
            quat.w = sinCos[1];
            PSMTXQuat(rot, &quat);
        } else if (from->turnsAboutY) {
            PSMTXRotRad(rot, 'Y', MTXDegToRad(angle));
        } else {
            PSMTXRotRad(rot, 'Z', MTXDegToRad(angle));
        }
        PSMTXConcat(rot, scale, scale);
    }

    PSMTXTrans(trans, pivotX, pivotY, 0.0f);
    if (from->onPath) {
        trans[0][3] += pathPos->x;
        trans[1][3] += pathPos->y;
    } else if (from->pos.x != to->pos.x || from->pos.y != to->pos.y) {
        trans[0][3] += BLEND(from->pos.x, to->pos.x);
        trans[1][3] += BLEND(from->pos.y, to->pos.y);
    } else {
        trans[0][3] += from->pos.x;
        trans[1][3] += from->pos.y;
    }
    PSMTXConcat(trans, scale, dest);

    corner = out->corners;
    fromCorner = from->u.corners;
    toCorner = to->u.corners;
    for (i = 0; i < 4; i++) {
        if (*(u32*)fromCorner != *(u32*)toCorner) {
            corner->x = BLEND(fromCorner->x, toCorner->x);
            corner->y = BLEND(fromCorner->y, toCorner->y);
        } else {
            corner->x = fromCorner->x;
            corner->y = fromCorner->y;
        }
        fromCorner++;
        toCorner++;
        corner++;
    }

    if (from->drawOp == UI_DRAW_DISC) {
        out->discRadius = (from->u.disc.radius != to->u.disc.radius) ? BLEND(from->u.disc.radius, to->u.disc.radius)
                                                                     : (f32)from->u.disc.radius;
        out->discSegments = (from->u.disc.segments != to->u.disc.segments)
                                ? BLEND(from->u.disc.segments, to->u.disc.segments)
                                : (f32)from->u.disc.segments;
        out->discArcSegments = (from->u.disc.arcSegments != to->u.disc.arcSegments)
                                   ? BLEND(from->u.disc.arcSegments, to->u.disc.arcSegments)
                                   : (f32)from->u.disc.arcSegments;
        // These blend each colour as one number, not by channel.
        out->colors[0].rgba = (from->u.disc.colors[0] != to->u.disc.colors[0])
                                  ? BLEND(from->u.disc.colors[0], to->u.disc.colors[0])
                                  : (f32)from->u.disc.colors[0];
        out->colors[1].rgba = (from->u.disc.colors[1] != to->u.disc.colors[1])
                                  ? BLEND(from->u.disc.colors[1], to->u.disc.colors[1])
                                  : (f32)from->u.disc.colors[1];
    } else if (from->drawOp != UI_DRAW_QUAD_CORNER_COLORS) {
        if (from->color.rgba != to->color.rgba) {
            blendColor(&color, &from->color, &to->color, inv, t);
            out->colors[0].rgba = out->colors[1].rgba = out->colors[2].rgba = out->colors[3].rgba = color.rgba;
        } else {
            out->colors[0].rgba = out->colors[1].rgba = out->colors[2].rgba = out->colors[3].rgba = from->color.rgba;
        }
    } else {
        for (i = 0; i < 4; i++) {
            if (colorTable->rows[from->index][i].rgba != colorTable->rows[to->index][i].rgba) {
                blendColor(&color, &colorTable->rows[from->index][i], &colorTable->rows[to->index][i], inv, t);
                out->colors[i].rgba = color.rgba;
            } else {
                out->colors[i].rgba = colorTable->rows[from->index][i].rgba;
            }
        }
    }

    return !!angle;
}

/* Turns the file offsets in a loaded UI layout into pointers, in place: the
 * element table, the colour table (when the layout has one), every element in the
 * table and every part of each element. */
void relocateUILayout(UILayout *layout) {
    u32 *p;
    u32 *q;
    u32 n;
    u32 m;
    u32 *group;
    u32 *table;

    layout->elementTable += (u32)layout;
    if (layout->format == UI_LAYOUT_ANIM_RECORDS) {
        layout->colorTable = (UIColorTable*)((u8*)layout->colorTable + (uptr)layout);
    }

    table = (u32 *)layout->elementTable;
    n = table[0];
    p = table;
    do {
        p[2] += (u32)table;
        group = (u32 *)p[2];
        m = group[0] & 0x7FFFFFFF;
        q = group;
        do {
            q[2] += (u32)group;
            q++;
        } while (--m);
        p++;
    } while (--n);
}
