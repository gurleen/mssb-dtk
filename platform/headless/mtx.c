/* The matrix library. The console's PS functions are assembly. These do the same sums in the same order with the same
 * roundings, so the results are equal bit for bit. The C_ functions are the ones of libs/Dolphin/src/mtx. */
#pragma STDC FP_CONTRACT OFF
#include "platform.h"
#include "Dolphin/mtx.h"
#include "Dolphin/mtxext.h"
#include "math.h"

/* The console turns single-precision results this small into 0. */
static inline f32 flush(f32 x) { return x < 1.17549435e-38f && x > -1.17549435e-38f ? 0.0f * x : x; }
static inline f32 madd(f32 a, f32 b, f32 c) { return flush(platformMultiplyAdd(a, b, c)); }
static inline f32 msub(f32 a, f32 b, f32 c) { return platformMultiplyAdd(a, b, -c); }
static inline f32 nmsub(f32 a, f32 b, f32 c) { return -platformMultiplyAdd(a, b, -c); }
static inline f32 nmadd(f32 a, f32 b, f32 c) { return -platformMultiplyAdd(a, b, c); }

/* A single-precision multiplication uses only 25 bits of its second factor. Only an estimate has more. */
static inline f64 cut(f64 value) {
    union {
        f64 value;
        u64 bits;
    } x = {value};

    x.bits = (x.bits & 0xFFFFFFFFF8000000) + (x.bits & 0x8000000);
    return x.value;
}

/* 1 / sqrt(square), one Newton step after the estimate. */
static f32 reciprocalRoot(f32 square) {
    f64 estimate = __frsqrte(square);
    f32 estimateSquare = (f32)(estimate * cut(estimate));
    f32 half = (f32)(estimate * 0.5);

    return nmsub(estimateSquare, square, 3.0f) * half;
}

/* ---- Vectors ---- */

void PSVECAdd(const Vec* a, const Vec* b, Vec* out) {
    *out = (Vec){a->x + b->x, a->y + b->y, a->z + b->z};
}

void PSVECSubtract(const Vec* a, const Vec* b, Vec* out) {
    *out = (Vec){a->x - b->x, a->y - b->y, a->z - b->z};
}

void PSVECScale(const Vec* in, f32 scale, Vec* out) {
    *out = (Vec){flush(in->x * scale), flush(in->y * scale), flush(in->z * scale)};
}

void PSVECNormalize(const Vec* in, Vec* out) {
    PSVECScale(in, reciprocalRoot(madd(in->z, in->z, in->x * in->x) + in->y * in->y), out);
}

f32 PSVECMag(const Vec* v) {
    f32 square = madd(v->z, v->z, flush(v->x * v->x)) + flush(v->y * v->y);

    return square == 0.0f ? square : square * reciprocalRoot(square);
}

f32 PSVECDotProduct(const Vec* a, const Vec* b) {
    return madd(a->x, b->x, flush(a->y * b->y)) + flush(a->z * b->z);
}

void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* out) {
    *out = (Vec){
        msub(a->y, b->z, b->y * a->z),
        -msub(a->x, b->z, b->x * a->z),
        -msub(a->y, b->x, b->y * a->x),
    };
}

f32 PSVECSquareDistance(const Vec* a, const Vec* b) {
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;

    return madd(x, x, flush(y * y)) + flush(z * z);
}

f32 PSVECDistance(const Vec* a, const Vec* b) {
    f32 square = PSVECSquareDistance(a, b);

    return square == 0.0f ? square : square * reciprocalRoot(square);
}

/* ---- 3x4 matrices ---- */

void PSMTXIdentity(Mtx m) { PSMTXScale(m, 1.0f, 1.0f, 1.0f); }
void PSMTXCopy(const Mtx in, Mtx out) { __builtin_memmove(out, in, sizeof(Mtx)); }

void PSMTXConcat(const Mtx a, const Mtx b, Mtx out) {
    Mtx product;

    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 4; column++) {
            f32 sum = b[0][column] * a[row][0];

            sum = madd(b[1][column], a[row][1], sum);
            sum = madd(b[2][column], a[row][2], sum);
            if (column >= 2) {
                sum = madd(column == 3 ? 1.0f : 0.0f, a[row][3], sum);
            }
            product[row][column] = sum;
        }
    }
    PSMTXCopy(product, out);
}

void PSMTXTranspose(const Mtx in, Mtx out) {
    Mtx m;

    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            m[row][column] = in[column][row];
        }
        m[row][3] = 0.0f;
    }
    PSMTXCopy(m, out);
}

u32 PSMTXInverse(const Mtx in, Mtx out) {
    const f32(*m)[4] = in;
    Mtx r;
    f32 determinant, scale;

    r[0][0] = msub(m[1][1], m[2][2], m[2][1] * m[1][2]);
    r[1][0] = msub(m[1][2], m[2][0], m[2][2] * m[1][0]);
    r[2][0] = msub(m[1][0], m[2][1], m[1][1] * m[2][0]);
    r[0][1] = msub(m[2][1], m[0][2], m[0][1] * m[2][2]);
    r[1][1] = msub(m[2][2], m[0][0], m[0][2] * m[2][0]);
    r[2][1] = msub(m[0][1], m[2][0], m[0][0] * m[2][1]);
    r[0][2] = msub(m[0][1], m[1][2], m[1][1] * m[0][2]);
    r[1][2] = msub(m[0][2], m[1][0], m[1][2] * m[0][0]);
    r[2][2] = msub(m[0][0], m[1][1], m[0][1] * m[1][0]);

    determinant = madd(m[2][0], r[0][2], madd(m[1][0], r[0][1], m[0][0] * r[0][0]));
    if (determinant == 0.0f) {
        return FALSE;
    }
    scale = __fres(determinant);
    scale = nmsub(determinant, scale * scale, scale + scale);
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            r[row][column] *= scale;
        }
        r[row][3] = nmadd(r[row][2], m[2][3], madd(r[row][1], m[1][3], r[row][0] * m[0][3]));
    }
    PSMTXCopy(r, out);
    return TRUE;
}

void PSMTXTrans(Mtx m, f32 x, f32 y, f32 z) {
    PSMTXIdentity(m);
    m[0][3] = x;
    m[1][3] = y;
    m[2][3] = z;
}

void PSMTXTransApply(const Mtx in, Mtx out, f32 x, f32 y, f32 z) {
    PSMTXCopy(in, out);
    out[0][3] = x + out[0][3];
    out[1][3] = y + out[1][3];
    out[2][3] = z + out[2][3];
}

void PSMTXScale(Mtx m, f32 x, f32 y, f32 z) {
    __builtin_memset(m, 0, sizeof(Mtx));
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
}

void PSMTXScaleApply(const Mtx in, Mtx out, f32 x, f32 y, f32 z) {
    for (int column = 0; column < 4; column++) {
        out[0][column] = in[0][column] * x;
        out[1][column] = in[1][column] * y;
        out[2][column] = in[2][column] * z;
    }
}

/* Rotates in the plane of the two axes that are not `axis`. */
static void rotation(f32* m, int columns, char axis, f32 s, f32 c) {
    int first, second;

    switch (axis | 0x20) {
    case 'x': first = 1; second = 2; break;
    case 'y': first = 2; second = 0; break;
    case 'z': first = 0; second = 1; break;
    default: return;
    }
    m[first * columns + first] = m[second * columns + second] = c;
    m[second * columns + first] = s;
    m[first * columns + second] = -s;
}

void PSMTXRotTrig(Mtx m, char axis, f32 s, f32 c) {
    if ((axis | 0x20) >= 'x' && (axis | 0x20) <= 'z') {
        PSMTXIdentity(m);
        rotation(m[0], 4, axis, s, c);
    }
}

void PSMTXRotRad(Mtx m, char axis, f32 angle) { PSMTXRotTrig(m, axis, sinf(angle), cosf(angle)); }

void PSMTXRotAxisRad(Mtx m, const Vec* axis, f32 angle) {
    f32 s = sinf(angle), c = cosf(angle), rest = 1.0f - c;
    f32 xs, ys, xt, yt, zt;
    Vec v;

    PSVECNormalize(axis, &v);
    xt = v.x * rest;
    yt = v.y * rest;
    zt = v.z * rest;
    xs = v.x * s;
    ys = v.y * s;
    m[0][0] = xt * v.x + c;
    m[0][1] = nmsub(v.z, s, xt * v.y);
    m[0][2] = xt * v.z + ys;
    m[0][3] = 0.0f;
    m[1][0] = madd(v.z, s, xt * v.y);
    m[1][1] = c + yt * v.y;
    m[1][2] = -xs + yt * v.z;
    m[1][3] = 0.0f;
    m[2][0] = xt * v.z + -ys;
    m[2][1] = xs + yt * v.z;
    m[2][2] = zt * v.z + c;
    m[2][3] = 0.0f;
}

void PSMTXQuat(Mtx m, const Quaternion* q) {
    f32 x = q->x, y = q->y, z = q->z, w = q->w;
    f32 xx = x * x, yy = y * y, zz = z * z, zw = z * w, yw = y * w, xw = x * w;
    f32 zzxx = madd(z, z, xx);
    f32 norm = zzxx + madd(w, w, yy);
    f32 scale = __fres(norm);
    f32 xzyw, yzxw;

    scale = scale * nmsub(norm, scale, 2.0f) * 2.0f;
    xzyw = madd(x, z, yw);
    yzxw = madd(y, z, xw);
    m[0][0] = nmsub(zz + yy, scale, 1.0f);
    m[0][1] = msub(x, y, zw) * scale;
    m[0][2] = xzyw * scale;
    m[0][3] = 0.0f;
    m[1][0] = madd(x, y, zw) * scale;
    m[1][1] = nmsub(zzxx, scale, 1.0f);
    m[1][2] = nmsub(xw, 2.0f, yzxw) * scale;
    m[1][3] = 0.0f;
    m[2][0] = nmsub(yw, 2.0f, xzyw) * scale;
    m[2][1] = yzxw * scale;
    m[2][2] = nmsub(xx + yy, scale, 1.0f);
    m[2][3] = 0.0f;
}

void PSMTXReorder(const Mtx34 in, Mtx43 out) {
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 4; column++) {
            out[column][row] = in[row][column];
        }
    }
}

static f32 transform(const f32* row, const Vec* v) {
    return madd(row[2], v->z, row[0] * v->x) + (row[3] + row[1] * v->y);
}

void PSMTXMultVec(const Mtx m, const Vec* in, Vec* out) {
    *out = (Vec){transform(m[0], in), transform(m[1], in), transform(m[2], in)};
}

/* The first two rows add in another order than PSMTXMultVec, and can differ from it in the last bit. */
void PSMTXMultVecArray(const Mtx m, const Vec* in, const Vec* out, u32 count) {
    for (Vec* to = (Vec*)out; count != 0; count--, in++, to++) {
        *to = (Vec){
            madd(m[0][2], in->z, madd(m[0][1], in->y, madd(m[0][0], in->x, m[0][3]))),
            madd(m[1][2], in->z, madd(m[1][1], in->y, madd(m[1][0], in->x, m[1][3]))),
            transform(m[2], in),
        };
    }
}

void PSMTXMultVecSR(const Mtx m, const Vec* in, Vec* out) {
    f32 result[3];

    for (int row = 0; row < 3; row++) {
        result[row] = madd(m[row][2], in->z, m[row][0] * in->x + m[row][1] * in->y);
    }
    *out = (Vec){result[0], result[1], result[2]};
}

/* ---- 4x4 matrices ---- */

void PSMTX44Identity(Mtx44 m) {
    __builtin_memset(m, 0, sizeof(Mtx44));
    m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
}

void PSMTX44Copy(const Mtx44 in, Mtx44 out) { __builtin_memmove(out, in, sizeof(Mtx44)); }

void PSMTX44Concat(const Mtx44 a, const Mtx44 b, Mtx44 out) {
    Mtx44 product;

    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++) {
            f32 sum = b[0][column] * a[row][0];

            sum = madd(b[1][column], a[row][1], sum);
            sum = madd(b[2][column], a[row][2], sum);
            product[row][column] = madd(b[3][column], a[row][3], sum);
        }
    }
    PSMTX44Copy(product, out);
}

void PSMTX44RotRad(Mtx44 m, char axis, f32 angle) {
    if ((axis | 0x20) >= 'x' && (axis | 0x20) <= 'z') {
        PSMTX44Identity(m);
        rotation(m[0], 4, axis, sinf(angle), cosf(angle));
    }
}

void PSMTX44MultVec(const Mtx44 m, const Vec* in, Vec* out) {
    f32 scale = 1.0f / transform(m[3], in);

    *out = (Vec){transform(m[0], in) * scale, transform(m[1], in) * scale, transform(m[2], in) * scale};
}

void PSMTX44MultVecArray(const Mtx44 m, const Vec* in, Vec* out, u32 count) {
    for (; count != 0; count--) {
        PSMTX44MultVec(m, in++, out++);
    }
}

/* ---- Quaternions ---- */

void PSQUATAdd(const Quaternion* a, const Quaternion* b, Quaternion* out) {
    *out = (Quaternion){a->x + b->x, a->y + b->y, a->z + b->z, a->w + b->w};
}

void PSQUATScale(const Quaternion* in, const f32 scale, Quaternion* out) {
    *out = (Quaternion){flush(in->x * scale), flush(in->y * scale), flush(in->z * scale), in->w * scale};
}

void PSQUATMultiply(const Quaternion* a, const Quaternion* b, Quaternion* out) {
    *out = (Quaternion){
        madd(a->y, b->z, a->w * b->x) + madd(a->x, b->w, -a->z * b->y),
        madd(-a->x, b->z, a->z * b->x) + madd(a->y, b->w, a->w * b->y),
        madd(a->w, b->z, -a->y * b->x) - madd(-a->z, b->w, -a->x * b->y),
        madd(-a->z, b->z, -a->x * b->x) - madd(-a->w, b->w, a->y * b->y),
    };
}

f32 PSQUATDotProduct(const Quaternion* a, const Quaternion* b) {
    return madd(a->z, b->z, a->x * b->x) + madd(a->w, b->w, a->y * b->y);
}

/* The Newton step is in double precision here. */
void PSQUATNormalize(const Quaternion* in, Quaternion* out) {
    f32 square = madd(in->z, in->z, in->x * in->x) + madd(in->w, in->w, in->y * in->y);
    f64 scale = 0.0;

    if (square - 0.00001f >= 0.0f) {
        scale = __frsqrte(square);
        scale = -platformFusedMultiplyAdd(scale * scale, square, -3.0) * (scale * 0.5);
    }
    scale = cut(scale);
    *out = (Quaternion){flush(in->x * scale), flush(in->y * scale), flush(in->z * scale), in->w * scale};
}

void C_QUATRotAxisRad(Quaternion* q, const Vec* axis, f32 angle) {
    f32 half = angle * 0.5f, s;
    Vec v;

    PSVECNormalize(axis, &v);
    s = sinf(half);
    *q = (Quaternion){s * v.x, s * v.y, s * v.z, cosf(half)};
}

void C_QUATMtx(Quaternion* q, const Mtx m) {
    static const u8 next[3] = {1, 2, 0};
    f32 trace = m[0][0] + m[1][1] + m[2][2], s;

    if (trace > 0.0f) {
        s = dolsqrtf(trace + 1.0f);
        q->w = s * 0.5f;
        s = 0.5f / s;
        q->x = (m[2][1] - m[1][2]) * s;
        q->y = (m[0][2] - m[2][0]) * s;
        q->z = (m[1][0] - m[0][1]) * s;
    } else {
        f32 v[3];
        int i = 0, j, k;

        if (m[1][1] > m[0][0]) {
            i = 1;
        }
        if (m[2][2] > m[i][i]) {
            i = 2;
        }
        j = next[i];
        k = next[j];
        s = dolsqrtf((m[i][i] - (m[j][j] + m[k][k])) + 1.0f);
        v[i] = s * 0.5f;
        if (s != 0.0f) {
            s = 0.5f / s;
        }
        q->w = (m[k][j] - m[j][k]) * s;
        v[j] = (m[i][j] + m[j][i]) * s;
        v[k] = (m[i][k] + m[k][i]) * s;
        q->x = v[0];
        q->y = v[1];
        q->z = v[2];
    }
}

void C_QUATSlerp(const Quaternion* p, const Quaternion* q, Quaternion* out, f32 t) {
    f32 cosine = p->x * q->x + p->y * q->y + p->z * q->z + p->w * q->w, sign = 1.0f, a, b;

    if (cosine < 0.0f) {
        cosine = -cosine;
        sign = -sign;
    }
    if (cosine <= 0.99999f) {
        f32 angle = acosf(cosine), sine = sinf(angle);

        a = sinf((1.0f - t) * angle) / sine;
        b = sign * (sinf(t * angle) / sine);
    } else {
        a = 1.0f - t;
        b = sign * t;
    }
    *out = (Quaternion){a * p->x + b * q->x, a * p->y + b * q->y, a * p->z + b * q->z, a * p->w + b * q->w};
}

/* ---- Cameras and projections ---- */

void C_MTXLookAt(Mtx m, const Vec* eye, const Vec* up, const Vec* target) {
    Vec axes[3];

    PSVECSubtract(eye, target, &axes[2]);
    PSVECNormalize(&axes[2], &axes[2]);
    PSVECCrossProduct(up, &axes[2], &axes[0]);
    PSVECNormalize(&axes[0], &axes[0]);
    PSVECCrossProduct(&axes[2], &axes[0], &axes[1]);
    for (int row = 0; row < 3; row++) {
        m[row][0] = axes[row].x;
        m[row][1] = axes[row].y;
        m[row][2] = axes[row].z;
        m[row][3] = -(eye->x * axes[row].x + eye->y * axes[row].y + eye->z * axes[row].z);
    }
}

void C_MTXLightOrtho(Mtx m, f32 top, f32 bottom, f32 left, f32 right, f32 scaleS, f32 scaleT, f32 transS, f32 transT) {
    f32 width = 1.0f / (right - left), height = 1.0f / (top - bottom);

    __builtin_memset(m, 0, sizeof(Mtx));
    m[0][0] = 2.0f * width * scaleS;
    m[0][3] = -(right + left) * width * scaleS + transS;
    m[1][1] = 2.0f * height * scaleT;
    m[1][3] = -(top + bottom) * height * scaleT + transT;
    m[2][3] = 1.0f;
}

void C_MTXFrustum(Mtx44 m, f32 top, f32 bottom, f32 left, f32 right, f32 near, f32 far) {
    f32 width = 1.0f / (right - left), height = 1.0f / (top - bottom), depth = 1.0f / (far - near);

    __builtin_memset(m, 0, sizeof(Mtx44));
    m[0][0] = 2 * near * width;
    m[0][2] = (right + left) * width;
    m[1][1] = 2 * near * height;
    m[1][2] = (top + bottom) * height;
    m[2][2] = -near * depth;
    m[2][3] = -(far * near) * depth;
    m[3][2] = -1.0f;
}

void C_MTXOrtho(Mtx44 m, f32 top, f32 bottom, f32 left, f32 right, f32 near, f32 far) {
    f32 width = 1.0f / (right - left), height = 1.0f / (top - bottom), depth = 1.0f / (far - near);

    __builtin_memset(m, 0, sizeof(Mtx44));
    m[0][0] = 2.0f * width;
    m[0][3] = -(right + left) * width;
    m[1][1] = 2.0f * height;
    m[1][3] = -(top + bottom) * height;
    m[2][2] = -1.0f * depth;
    m[2][3] = -far * depth;
    m[3][3] = 1.0f;
}

u32 C_MTX44Inverse(const Mtx44 in, Mtx44 out) {
    Mtx44 m;

    PSMTX44Copy(in, m);
    PSMTX44Identity(out);
    for (int i = 0; i < 4; i++) {
        f32 largest = 0.0f, scale;
        int pivot = i;

        for (int row = i; row < 4; row++) {
            f32 size = __builtin_fabsf(m[row][i]);

            if (size > largest) {
                largest = size;
                pivot = row;
            }
        }
        if (largest == 0.0f) {
            return FALSE;
        }
        for (int column = 0; pivot != i && column < 4; column++) {
            f32 value = m[i][column];
            m[i][column] = m[pivot][column];
            m[pivot][column] = value;
            value = out[i][column];
            out[i][column] = out[pivot][column];
            out[pivot][column] = value;
        }
        scale = 1.0f / m[i][i];
        for (int column = 0; column < 4; column++) {
            m[i][column] *= scale;
            out[i][column] *= scale;
        }
        for (int row = 0; row < 4; row++) {
            if (row == i) {
                continue;
            }
            scale = m[row][i];
            for (int column = 0; column < 4; column++) {
                m[row][column] -= m[i][column] * scale;
                out[row][column] -= out[i][column] * scale;
            }
        }
    }
    return TRUE;
}
