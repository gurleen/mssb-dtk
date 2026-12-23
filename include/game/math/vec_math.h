#ifndef __GAME_MATH_VEC_MATH_H_
#define __GAME_MATH_VEC_MATH_H_

// Vector and trigonometry macros.

#include "mssbTypes.h"

#include "math.h"

#define SINF(x) ((f32)sin(x))
#define COSF(x) ((f32)cos(x))
#define ATAN2F(y, x) ((f32)atan2((y), (x)))
#define ABS(x) ((x) < 0 ? -(x) : (x))

#define VEC_ADD(dst, a, b)  \
(dst)->x = (a)->x + (b)->x; \
(dst)->y = (a)->y + (b)->y; \
(dst)->z = (a)->z + (b)->z

#define VEC_SUB(dst, a, b)  \
(dst)->x = (a)->x - (b)->x; \
(dst)->y = (a)->y - (b)->y; \
(dst)->z = (a)->z - (b)->z

#define VEC_SCALE(dst, src, scale) \
(dst)->x = (src)->x * (scale); \
(dst)->y = (src)->y * (scale); \
(dst)->z = (src)->z * (scale)

#define VEC_MULT(dst, a, b) \
(dst)->x = (a)->x * (b)->x; \
(dst)->y = (a)->y * (b)->y; \
(dst)->z = (a)->z * (b)->z

#define VEC_COPY(dst, src) \
(dst)->x = (src)->x; \
(dst)->y = (src)->y; \
(dst)->z = (src)->z

#define VEC_DISTANCE(a, b) \
dolsqrtf2(                 \
    SQ((a)->x - (b)->x) +  \
    SQ((a)->y - (b)->y) +  \
    SQ((a)->z - (b)->z))

#define VEC_DISTANCE_XZ(a, b) \
dolsqrtf2(                 \
    SQ((a)->x - (b)->x) +  \
    SQ((a)->z - (b)->z))

#define VEC_LENGTH(a) \
dolsqrtf2(                 \
    SQ((a)->x) +  \
    SQ((a)->y) +  \
    SQ((a)->z))

#define VEC_LENGTH_XZ(a) \
dolsqrtf2(                 \
    SQ((a)->x) +  \
    SQ((a)->z))

#define ANG4K_DEG(v) (s16)((v) * (360.f / 4096.f))
#define ANG4K_RAD(v) (s16)((v) * ((2.f * PI) / 4096.f))

#endif // !__GAME_MATH_VEC_MATH_H_
