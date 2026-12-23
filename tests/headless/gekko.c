/* Native helper of reference.py. Unicorn runs the integer and scalar floating-point code. This file carries out what
 * Unicorn lacks or rounds differently from the console's CPU (Gekko): paired singles, frsqrte, fres, fctiwz, and
 * single-precision fused multiply-adds. It also unpacks files.
 *
 * Unicorn stops with an exception at an instruction it does not know. reference.py replaces some that it does know
 * with unused opcodes, so that it stops there too (see the T_ values). run() then goes on from that instruction in
 * step(), which knows enough of the CPU to finish a matrix function, and gives the rest back to Unicorn. */
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
typedef uint64_t u64;
typedef double f64;

enum { T_HOST = 1, T_FRSQRTE = 2, T_FRES = 5, T_FCTIWZ = 6, T_MADDS = 9, T_MTGQR = 22 };
enum { RUN_HOST, RUN_ERROR, RUN_INTERRUPTED };

/* Set by reference.py: Unicorn's functions and register numbers. */
struct Unicorn {
    int (*start)(void*, u64, u64, u64, size_t);
    int (*stop)(void*);
    int (*readRegisters)(void*, int*, void**, int);
    int (*writeRegisters)(void*, int*, void**, int);
    void* engine;
    int gpr0, fpr0, cr, lr, ctr, pc;
} unicorn;
u8* ram;             /* 0x80000000 */
u32 ramSize;
u8* lockedCache;     /* 0xE0000000, 16 KB */
void (*onWrite)(u32 pc, u32 address, u32 size);
u32 watchStart, watchEnd;
u32 errorPc, errorWord;
int lastError;
u64 stops, steps;
static volatile sig_atomic_t interrupted;

static u32 gpr[32], cr, lr, ctr, pc, gqr[8];
static f64 fpr[32], second[32];

static u64 bits(f64 x) { u64 b; memcpy(&b, &x, 8); return b; }
static f64 fromBits(u64 b) { f64 x; memcpy(&x, &b, 8); return x; }

/* ---- Memory ---- */

static u8* at(u32 address, u32 size) {
    if (address - 0x80000000u <= ramSize - size) return ram + (address - 0x80000000u);
    if (address - 0xE0000000u <= 0x4000u - size) return lockedCache + (address - 0xE0000000u);
    if (address >> 16 == 0xCC00) { /* the graphics FIFO: nobody reads it */
        static u8 nowhere[8];
        return nowhere;
    }
    return NULL;
}
static u8* writable(u32 address, u32 size) {
    if (address < watchEnd && address + size > watchStart) onWrite(pc, address, size);
    return at(address, size);
}
static u32 load(const u8* p, int size) {
    u32 v = 0;
    for (int i = 0; i < size; i++) v = v << 8 | p[i];
    return v;
}
static void store(u8* p, int size, u32 v) {
    for (int i = size - 1; i >= 0; i--, v >>= 8) p[i] = v;
}
static f64 loadSingle(const u8* p) { u32 v = load(p, 4); float f; memcpy(&f, &v, 4); return f; }
static void storeSingle(u8* p, f64 x) { float f = (float)x; u32 v; memcpy(&v, &f, 4); store(p, 4, v); }

/* ---- Arithmetic ---- */

/* The estimate tables of the CPU: a start value and a slope for each of 32 parts of the range. */
static const u32 sqrtLines[32][2] = {
    {0x3FFA000, 0x7A4}, {0x3C29000, 0x700}, {0x38AA000, 0x670}, {0x3572000, 0x5F2}, {0x3279000, 0x584}, {0x2FB7000, 0x524},
    {0x2D26000, 0x4CC}, {0x2AC0000, 0x47E}, {0x2881000, 0x43A}, {0x2665000, 0x3FA}, {0x2468000, 0x3C2}, {0x2287000, 0x38E},
    {0x20C1000, 0x35E}, {0x1F12000, 0x332}, {0x1D79000, 0x30A}, {0x1BF4000, 0x2E6}, {0x1A7E800, 0x568}, {0x17CB800, 0x4F3},
    {0x1552800, 0x48D}, {0x130C000, 0x435}, {0x10F2000, 0x3E7}, {0x0EFF000, 0x3A2}, {0x0D2E000, 0x365}, {0x0B7C000, 0x32E},
    {0x09E5000, 0x2FC}, {0x0867000, 0x2D0}, {0x06FF000, 0x2A8}, {0x05AB800, 0x283}, {0x046A000, 0x261}, {0x0339800, 0x243},
    {0x0218800, 0x226}, {0x0105800, 0x20B}};
static const u32 reciprocalLines[32][2] = {
    {0x7FF800, 0x3E1}, {0x783800, 0x3A7}, {0x70EA00, 0x371}, {0x6A0800, 0x340}, {0x638800, 0x313}, {0x5D6200, 0x2EA},
    {0x579000, 0x2C4}, {0x520800, 0x2A0}, {0x4CC800, 0x27F}, {0x47CA00, 0x261}, {0x430800, 0x245}, {0x3E8000, 0x22A},
    {0x3A2C00, 0x212}, {0x360800, 0x1FB}, {0x321400, 0x1E5}, {0x2E4A00, 0x1D1}, {0x2AA800, 0x1BE}, {0x272C00, 0x1AC},
    {0x23D600, 0x19B}, {0x209E00, 0x18B}, {0x1D8800, 0x17C}, {0x1A9000, 0x16E}, {0x17AE00, 0x15B}, {0x14F800, 0x15B},
    {0x124400, 0x143}, {0x0FBE00, 0x143}, {0x0D3800, 0x12D}, {0x0ADE00, 0x12D}, {0x088400, 0x11A}, {0x065000, 0x11A},
    {0x041C00, 0x108}, {0x020C00, 0x106}};
#define FRACTION ((1ull << 52) - 1)

f64 estimateSqrt(f64 x) {
    if (x == 0) return copysign(INFINITY, x);
    if (isnan(x) || x < 0) return isnan(x) ? x : fromBits(0x7FF8000000000000);
    if (isinf(x)) return 0;
    u64 b = bits(x), fraction = b & FRACTION;
    int exponent = b >> 52;
    if (exponent == 0) {
        do {
            exponent--;
            fraction <<= 1;
        } while (!(fraction >> 52));
        fraction &= FRACTION;
        exponent++;
    }
    u32 i = fraction >> 37, half = exponent & 1 ? 0 : 16;
    const u32* line = sqrtLines[i / 2048 + half];
    u64 result = (u64)(0x3FF - ((exponent - 0x3FE + 1) >> 1)) << 52;
    return fromBits(result | (u64)(line[0] - line[1] * (i % 2048)) << 26);
}

f64 estimateReciprocal(f64 x) {
    if (x == 0) return copysign(INFINITY, x);
    if (isnan(x)) return x;
    if (isinf(x)) return copysign(0, x);
    u64 b = bits(x);
    u32 exponent = b >> 52 & 0x7FF, i = b >> 37 & 0x7FFF;
    if (exponent < 895) return copysign(3.4028234663852886e+38, x);
    if (exponent >= 1149) return copysign(0, x);
    const u32* line = reciprocalLines[i / 1024];
    return fromBits((b & 1ull << 63) | (u64)(0x7FD - exponent) << 52 | (u64)(line[0] - (line[1] * (i % 1024) + 1) / 2) << 29);
}

/* The second factor of a single-precision product keeps 25 bits. */
static f64 cut(f64 x) { return fromBits((bits(x) & 0xFFFFFFFFF8000000) + (bits(x) & 0x8000000)); }

/* Rounds to single precision. OSInit sets FPSCR[NI], so a result below the smallest normal number becomes zero. */
static f64 single(f64 x) {
    f64 r = (float)x;
    return fabs(r) < 0x1p-126 ? copysign(0, r) : r;
}

/* a * c + b with one rounding to single precision. Rounding to double first goes wrong when that lands on a tie. */
static f64 maddSingle(f64 a, f64 c, f64 b) {
    f64 r = fma(a, c, b);
    if ((bits(r) & 0x1FFFFFFF) == 0x10000000 && isfinite(r)) {
        f64 product = a * c, productError = fma(a, c, -product);
        f64 sum = product + b, part = sum - product;
        f64 sumError = (product - (sum - part)) + (b - part);
        f64 rest = (sum - r) + (sumError + productError);
        if (rest != 0) r = fromBits(bits(r) + ((rest > 0) == (r > 0) ? 1 : -1));
    }
    return single(r);
}

static f64 convertToInt(f64 x) {
    s32 value = isnan(x) ? INT32_MIN : x >= 2147483647.0 ? INT32_MAX : x <= -2147483648.0 ? INT32_MIN : (s32)x;
    return fromBits(0xFFF8000000000000 | (u32)value);
}

/* ---- One instruction ---- */

static void setField(u32 field, u32 value) {
    u32 shift = 28 - 4 * field;
    cr = (cr & ~(15u << shift)) | value << shift;
}
static void compareInts(u32 field, int isSigned, u32 a, u32 b) {
    setField(field, a == b ? 2 : (isSigned ? (s32)a < (s32)b : a < b) ? 8 : 4);
}
static void compareFloats(u32 field, f64 a, f64 b) { setField(field, a < b ? 8 : a > b ? 4 : a == b ? 2 : 1); }

static void put(u32 d, f64 x, f64 y) { fpr[d] = x; second[d] = y; }

static f64 dequantise(const u8* p, u32 type, int scale) {
    s32 v = type == 4 ? p[0] : type == 5 ? load(p, 2) : type == 6 ? (int8_t)p[0] : (int16_t)load(p, 2);
    return (float)ldexp(v, -scale);
}
static void quantise(u8* p, u32 type, int scale, f64 x) {
    static const f64 low[] = {0, 0, -128, -32768}, high[] = {255, 65535, 127, 32767};
    x = ldexp((float)x, scale);
    x = !(x > low[type - 4]) ? low[type - 4] : x > high[type - 4] ? high[type - 4] : x;
    store(p, type & 1 ? 2 : 1, (u32)(s32)x);
}

static int pairedMemory(int isStore, u32 d, u32 address, int one, u32 quantiser) {
    u32 q = isStore ? gqr[quantiser] : gqr[quantiser] >> 16, type = q & 7;
    int scale = q >> 8 & 63, count = one ? 1 : 2, size = type == 0 ? 4 : type & 1 ? 2 : 1;
    if (type >= 1 && type <= 3) return 0;
    if (scale > 31) scale -= 64;
    u8* p = (isStore ? writable : at)(address, size * count);
    if (p == NULL) return 0;
    f64 values[2] = {fpr[d], second[d]};
    for (int i = 0; i < count; i++) {
        if (isStore && type == 0) storeSingle(p + 4 * i, values[i]);
        else if (isStore) quantise(p + size * i, type, scale, values[i]);
        else values[i] = type == 0 ? loadSingle(p + 4 * i) : dequantise(p + size * i, type, scale);
    }
    if (!isStore) put(d, values[0], one ? 1.0 : values[1]);
    return 1;
}

static int paired(u32 w, u32 d, u32 a, u32 b, u32 c) {
    f64 a0 = fpr[a], a1 = second[a], b0 = fpr[b], b1 = second[b], c0 = fpr[c], c1 = second[c];
    u32 index = a ? gpr[a] : 0;
    switch (w >> 1 & 63) { /* indexed loads and stores */
    case 6: return pairedMemory(0, d, index + gpr[b], w >> 10 & 1, w >> 7 & 7);
    case 7: return pairedMemory(1, d, index + gpr[b], w >> 10 & 1, w >> 7 & 7);
    case 38: case 39:
        if (!pairedMemory(w >> 1 & 1, d, index + gpr[b], w >> 10 & 1, w >> 7 & 7)) return 0;
        gpr[a] = index + gpr[b];
        return 1;
    }
    switch (w >> 1 & 31) {
    case 10: put(d, single(a0 + b1), c1); return 1;
    case 11: put(d, c0, single(a0 + b1)); return 1;
    case 12: put(d, single(a0 * cut(c0)), single(a1 * cut(c0))); return 1;
    case 13: put(d, single(a0 * cut(c1)), single(a1 * cut(c1))); return 1;
    case 14: put(d, maddSingle(a0, cut(c0), b0), maddSingle(a1, cut(c0), b1)); return 1;
    case 15: put(d, maddSingle(a0, cut(c1), b0), maddSingle(a1, cut(c1), b1)); return 1;
    case 18: put(d, single(a0 / b0), single(a1 / b1)); return 1;
    case 20: put(d, single(a0 - b0), single(a1 - b1)); return 1;
    case 21: put(d, single(a0 + b0), single(a1 + b1)); return 1;
    case 23: put(d, a0 >= 0 ? c0 : b0, a1 >= 0 ? c1 : b1); return 1;
    case 24: put(d, estimateReciprocal(b0), estimateReciprocal(b1)); return 1;
    case 25: put(d, single(a0 * cut(c0)), single(a1 * cut(c1))); return 1;
    case 26: put(d, (float)estimateSqrt(b0), (float)estimateSqrt(b1)); return 1;
    case 28: put(d, maddSingle(a0, cut(c0), -b0), maddSingle(a1, cut(c1), -b1)); return 1;
    case 29: put(d, maddSingle(a0, cut(c0), b0), maddSingle(a1, cut(c1), b1)); return 1;
    case 30: put(d, -maddSingle(a0, cut(c0), -b0), -maddSingle(a1, cut(c1), -b1)); return 1;
    case 31: put(d, -maddSingle(a0, cut(c0), b0), -maddSingle(a1, cut(c1), b1)); return 1;
    }
    switch (w >> 1 & 0x3FF) {
    case 0: case 32: compareFloats(d >> 2, a0, b0); return 1;
    case 64: case 96: compareFloats(d >> 2, a1, b1); return 1;
    case 40: put(d, -b0, -b1); return 1;
    case 72: put(d, b0, b1); return 1;
    case 136: put(d, -fabs(b0), -fabs(b1)); return 1;
    case 264: put(d, fabs(b0), fabs(b1)); return 1;
    case 528: put(d, a0, b0); return 1;
    case 560: put(d, a0, b1); return 1;
    case 592: put(d, a1, b0); return 1;
    case 624: put(d, a1, b1); return 1;
    }
    return 0;
}

static int scalar(u32 w, int isSingle, u32 d, u32 a, u32 b, u32 c) {
    f64 x = fpr[a], y = fpr[b], z = fpr[c], r;
    if (isSingle) {
        switch (w >> 1 & 31) {
        case 18: r = single(x / y); break;
        case 20: r = single(x - y); break;
        case 21: r = single(x + y); break;
        case 24: r = estimateReciprocal(y); break;
        case 25: r = single(x * cut(z)); break;
        case 28: r = maddSingle(x, cut(z), -y); break;
        case 29: r = maddSingle(x, cut(z), y); break;
        case 30: r = -maddSingle(x, cut(z), -y); break;
        case 31: r = -maddSingle(x, cut(z), y); break;
        default: return 0;
        }
        put(d, r, r);
        return 1;
    }
    switch (w >> 1 & 31) { /* these leave the second half alone */
    case 18: fpr[d] = x / y; return 1;
    case 20: fpr[d] = x - y; return 1;
    case 21: fpr[d] = x + y; return 1;
    case 23: fpr[d] = x >= 0 ? z : y; return 1;
    case 25: fpr[d] = x * z; return 1;
    case 26: fpr[d] = estimateSqrt(y); return 1;
    case 28: fpr[d] = fma(x, z, -y); return 1;
    case 29: fpr[d] = fma(x, z, y); return 1;
    case 30: fpr[d] = -fma(x, z, -y); return 1;
    case 31: fpr[d] = -fma(x, z, y); return 1;
    }
    switch (w >> 1 & 0x3FF) {
    case 0: case 32: compareFloats(d >> 2, x, y); return 1;
    case 12: r = single(y); put(d, r, r); return 1;
    case 15: fpr[d] = convertToInt(y); return 1;
    case 40: fpr[d] = -y; return 1;
    case 72: fpr[d] = y; return 1;
    case 136: fpr[d] = -fabs(y); return 1;
    case 264: fpr[d] = fabs(y); return 1;
    }
    return 0;
}

/* Undoes the replacement of reference.py. */
static u32 originalWord(u32 w) {
    u32 rest = w & 0x03FFFFFF;
    switch (w >> 26) {
    case T_FRSQRTE: case T_FCTIWZ: return rest | 63u << 26;
    case T_FRES: case T_MADDS: return rest | 59u << 26;
    case T_MTGQR: return rest | 31u << 26;
    }
    return w;
}

enum { STEP_OK, STEP_UNKNOWN, STEP_LEFT };

/* Carries out the instruction at pc. STEP_LEFT: it was a call or a return. */
static int step(u32 w) {
    u32 op = w >> 26, d = w >> 21 & 31, a = w >> 16 & 31, b = w >> 11 & 31, c = w >> 6 & 31;
    u32 offset = (u32)(int16_t)w, base = a ? gpr[a] : 0, next = pc + 4;
    u8* p;

    switch (op) {
    case 4: if (w & 1 || !paired(w, d, a, b, c)) return STEP_UNKNOWN; break;
    case 59: case 63: if (w & 1 || !scalar(w, op == 59, d, a, b, c)) return STEP_UNKNOWN; break;
    case 56: case 57: case 60: case 61: {
        u32 address = base + ((w & 0xFFF) ^ 0x800) - 0x800;
        if (!pairedMemory(op >= 60, d, address, w >> 15 & 1, w >> 12 & 7)) return STEP_UNKNOWN;
        if (op & 1) gpr[a] = address;
        break;
    }
    case 7: gpr[d] = gpr[a] * offset; break;
    case 10: compareInts(d >> 2, 0, gpr[a], w & 0xFFFF); break;
    case 11: compareInts(d >> 2, 1, gpr[a], offset); break;
    case 14: gpr[d] = base + offset; break;
    case 15: gpr[d] = base + (w << 16); break;
    case 24: gpr[a] = gpr[d] | (w & 0xFFFF); break;
    case 25: gpr[a] = gpr[d] | w << 16; break;
    case 21: {
        u32 s = gpr[d], first = c, last = w >> 1 & 31, mask;
        if (w & 1) return STEP_UNKNOWN;
        s = b ? s << b | s >> (32 - b) : s;
        mask = (0xFFFFFFFFu >> first) ^ (last == 31 ? 0 : 0xFFFFFFFFu >> (last + 1));
        gpr[a] = s & (first <= last ? mask : ~mask);
        break;
    }
    case 16: case 18: case 19: {
        u32 target;
        if (op == 18) {
            target = (w & 0x03FFFFFC) - (w & 0x02000000) * 2;
        } else {
            if (op == 19 && (w >> 1 & 0x3FF) != 16 && (w >> 1 & 0x3FF) != 528) return STEP_UNKNOWN;
            int taken = 1;
            if (!(d & 4)) {
                ctr--;
                taken = (ctr != 0) ^ (d >> 1 & 1);
            }
            if (!(d & 16)) taken &= (cr >> (31 - a) & 1) == (d >> 3 & 1);
            if (!taken) {
                if (w & 1) lr = next;
                break;
            }
            target = op == 16 ? (u32)(int16_t)(w & 0xFFFC) : (w >> 1 & 0x3FF) == 16 ? lr & ~3u : ctr & ~3u;
        }
        if (op != 19 && !(w & 2)) target += pc;
        if (w & 1) lr = next;
        pc = target;
        return w & 1 || op == 19 ? STEP_LEFT : STEP_OK;
    }
    case 31:
        if (w & 1) return STEP_UNKNOWN;
        switch (w >> 1 & 0x3FF) {
        case 0: compareInts(d >> 2, 1, gpr[a], gpr[b]); break;
        case 32: compareInts(d >> 2, 0, gpr[a], gpr[b]); break;
        case 40: gpr[d] = gpr[b] - gpr[a]; break;
        case 235: gpr[d] = gpr[a] * gpr[b]; break;
        case 266: gpr[d] = gpr[a] + gpr[b]; break;
        case 28: gpr[a] = gpr[d] & gpr[b]; break;
        case 444: gpr[a] = gpr[d] | gpr[b]; break;
        case 54: case 86: case 246: case 278: case 470: case 598: case 982: break; /* caches and sync */
        case 467: case 339: {
            u32 spr = a | b << 5;
            if ((w >> 1 & 0x3FF) == 467) {
                if (spr == 8) lr = gpr[d];
                else if (spr == 9) ctr = gpr[d];
                else if (spr >= 912 && spr < 920) gqr[spr - 912] = gpr[d];
                else return STEP_UNKNOWN;
            } else {
                if (spr == 8) gpr[d] = lr;
                else if (spr == 9) gpr[d] = ctr;
                else return STEP_UNKNOWN;
            }
            break;
        }
        default: return STEP_UNKNOWN;
        }
        break;
    case 32: case 33: if (!(p = at(base + offset, 4))) return STEP_UNKNOWN; gpr[d] = load(p, 4); goto update;
    case 34: case 35: if (!(p = at(base + offset, 1))) return STEP_UNKNOWN; gpr[d] = *p; goto update;
    case 40: case 41: if (!(p = at(base + offset, 2))) return STEP_UNKNOWN; gpr[d] = load(p, 2); goto update;
    case 42: case 43: if (!(p = at(base + offset, 2))) return STEP_UNKNOWN; gpr[d] = (int16_t)load(p, 2); goto update;
    case 36: case 37: if (!(p = writable(base + offset, 4))) return STEP_UNKNOWN; store(p, 4, gpr[d]); goto update;
    case 38: case 39: if (!(p = writable(base + offset, 1))) return STEP_UNKNOWN; store(p, 1, gpr[d]); goto update;
    case 44: case 45: if (!(p = writable(base + offset, 2))) return STEP_UNKNOWN; store(p, 2, gpr[d]); goto update;
    case 48: case 49: if (!(p = at(base + offset, 4))) return STEP_UNKNOWN; put(d, loadSingle(p), loadSingle(p)); goto update;
    case 52: case 53: if (!(p = writable(base + offset, 4))) return STEP_UNKNOWN; storeSingle(p, fpr[d]); goto update;
    case 50: case 51:
        if (!(p = at(base + offset, 8))) return STEP_UNKNOWN;
        fpr[d] = fromBits((u64)load(p, 4) << 32 | load(p + 4, 4));
        goto update;
    case 54: case 55:
        if (!(p = writable(base + offset, 8))) return STEP_UNKNOWN;
        store(p, 4, bits(fpr[d]) >> 32);
        store(p + 4, 4, bits(fpr[d]));
    update:
        if (op & 1) gpr[a] = base + offset;
        break;
    default: return STEP_UNKNOWN;
    }
    pc = next;
    return STEP_OK;
}

/* ---- Running ---- */

static int numbers[68];
static void* places[68];

static void useRegisters(int write) {
    if (numbers[67] == 0) {
        for (int i = 0; i < 32; i++) {
            numbers[i] = unicorn.gpr0 + i;
            places[i] = &gpr[i];
            numbers[32 + i] = unicorn.fpr0 + i;
            places[32 + i] = &fpr[i];
        }
        numbers[64] = unicorn.cr, places[64] = &cr;
        numbers[65] = unicorn.lr, places[65] = &lr;
        numbers[66] = unicorn.ctr, places[66] = &ctr;
        numbers[67] = unicorn.pc, places[67] = &pc;
    }
    (write ? unicorn.writeRegisters : unicorn.readRegisters)(unicorn.engine, numbers, places, write ? 67 : 68);
}

static void fast(u32 word) { /* fctiwz alone needs two registers */
    u32 d = word >> 21 & 31, b = word >> 11 & 31;
    f64 value;
    int number = unicorn.fpr0 + b;
    void* place = &value;
    unicorn.readRegisters(unicorn.engine, &number, &place, 1);
    value = convertToInt(value);
    number = unicorn.fpr0 + d;
    unicorn.writeRegisters(unicorn.engine, &number, &place, 1);
}

static void onSignal(int number) {
    (void)number;
    interrupted = 1;
    unicorn.stop(unicorn.engine);
}
void catchSignals(void) {
    signal(SIGINT, onSignal);
    signal(SIGALRM, onSignal);
}

/* Runs until a T_HOST instruction and returns RUN_HOST with its number in *number. pc is then that instruction. */
int run(u32 start, u32* number, u32* stoppedAt) {
    for (;;) {
        int pcNumber = unicorn.pc;
        void* pcPlace = &pc;
        lastError = unicorn.start(unicorn.engine, start, 0, 0, 0);
        unicorn.readRegisters(unicorn.engine, &pcNumber, &pcPlace, 1);
        if (interrupted) {
            interrupted = 0;
            *stoppedAt = pc;
            return RUN_INTERRUPTED;
        }
        stops++;
        start = pc -= 4; /* Unicorn has gone past the instruction */
        u8* code = at(pc, 4);
        u32 word = code ? load(code, 4) : 0;
        if (word >> 26 == T_HOST) {
            *number = word & 0x03FFFFFF;
            *stoppedAt = pc;
            return RUN_HOST;
        }
        if (word >> 26 == T_FCTIWZ) {
            fast(word);
            start = pc + 4;
            continue;
        }
        useRegisters(0);
        pc = start;
        /* Unicorn has no second halves. Before the first paired single of a function only scalar loads and results matter,
           which set both halves. From there to its end the function runs here, and its caller expects no second half. */
        for (int i = 0; i < 32; i++) second[i] = fpr[i];
        /* An estimate or a multiply-add stands in scalar code: only its neighbours of the same kind are worth taking. */
        int scalarCode = word >> 26 == T_FRSQRTE || word >> 26 == T_FRES || word >> 26 == T_MADDS;
        int result = STEP_OK, count = 0;
        while (result == STEP_OK) {
            word = originalWord(load(at(pc, 4), 4));
            if (scalarCode && word >> 26 != 59 && word >> 26 != 63) break;
            result = step(word);
            count += result != STEP_UNKNOWN;
        }
        steps += count;
        if (count == 0 || (result == STEP_UNKNOWN && !scalarCode)) {
            errorPc = *stoppedAt = pc;
            errorWord = word;
            return RUN_ERROR;
        }
        start = pc;
        useRegisters(1);
    }
}

/* ---- The game's LZSS format ---- */

/* Big-endian words, read from the low bit up. A value that crosses into the next word has its high part first. */
int unpack(const u8* in, u32 inSize, u8* out, u32 outSize, u32 distanceBits, u32 lengthBits) {
    u32 buffer = 0, left = 0, position = 0;
    const u8* end = in + inSize;
#define READ(result, wanted) do { \
        u32 count = (wanted), value = 0; \
        if (left < count) { \
            if (in + 4 > end) return 0; \
            count -= left; \
            value = buffer << count; \
            buffer = load(in, 4); \
            in += 4; \
            left = 32; \
        } \
        value |= buffer & ((1u << count) - 1); \
        buffer >>= count; \
        left -= count; \
        result = value; \
    } while (0)
    while (position < outSize) {
        u32 literal, distance, length;
        READ(literal, 1);
        if (literal) {
            READ(literal, 8);
            out[position++] = literal;
            continue;
        }
        READ(distance, distanceBits);
        READ(length, lengthBits);
        distance += 1;
        length += 2;
        if (distance > position || length > outSize - position) return 0;
        for (; length != 0; length--, position++) out[position] = out[position - distance];
    }
    return 1;
}

/* ---- The state of all variables: see state.py ---- */

typedef struct { u32 address, size, runs, runCount, old, hash, known; } Variable;
enum { POINTER = 100, BIT_FIELD = 101, ANY = 102 };

/* Write a variable's bytes in the form that state.mjs makes of the C build's too. out needs size rounded up to 4. */
void commonForm(const Variable* v, const u32* runs, u8* out) {
    const u8* in = ram + (v->address - 0x80000000u);

    memset(out, 0, (v->size + 3) & ~3u);
    for (const u32* run = runs + 3 * v->runs; run < runs + 3 * (v->runs + v->runCount); run += 3) {
        u32 offset = run[1], count = run[2];
        if (run[0] == POINTER) {
            for (u32 i = 0; i < count; i++) out[offset + 4 * i + 3] = load(in + offset + 4 * i, 4) != 0;
        } else if (run[0] == BIT_FIELD) {
            for (u32 bit = offset; bit < offset + count; bit++) out[bit / 8] |= in[bit / 8] & 0x80 >> bit % 8;
        } else {
            memcpy(out + offset, in + offset, (run[0] == ANY ? 4 : run[0]) * count); /* ANY: compare.py looks at both sides */
        }
    }
}

/* Write " number:hash" for each variable from first to last whose hash is new. Words of kind ANY are not in the hash: a changed
 * one is written as " number+offset=word". */
void hashState(Variable* table, u32 first, u32 last, const u32* runs, u8* old, char* text) {
    static u32 common[0x200000 / 4];

    for (u32 i = first; i < last; i++) {
        Variable* v = &table[i];
        const u8* now = ram + (v->address - 0x80000000u);
        if (v->known && memcmp(now, old + v->old, v->size) == 0) continue;
        commonForm(v, runs, (u8*)common);
        for (const u32* run = runs + 3 * v->runs; run < runs + 3 * (v->runs + v->runCount); run += 3) {
            if (run[0] != ANY) continue;
            for (u32 offset = run[1]; offset < run[1] + 4 * run[2]; offset += 4) {
                if (!v->known || memcmp(now + offset, old + v->old + offset, 4) != 0) {
                    text += sprintf(text, " %x+%x=%x", i, offset, load(now + offset, 4));
                }
                memset((u8*)common + offset, 0, 4);
            }
        }
        memcpy(old + v->old, now, v->size);
        u32 hash = v->size;
        for (u32 word = 0; word < (v->size + 3) / 4; word++) {
            hash = (hash ^ common[word]) * 0x9E3779B1u;
            hash ^= hash >> 15;
        }
        if (v->known && hash == v->hash) continue;
        v->hash = hash;
        v->known = 1;
        text += sprintf(text, " %x:%08x", i, hash);
    }
    *text = 0;
}
