/* The two estimate instructions of the console's CPU, and a fused multiply-add. WebAssembly has none of them. A port to
 * a CPU with a fused multiply-add uses its own.
 * The estimates are tables with a straight line between the entries. Newton steps follow each use in the game, but the
 * last bit of the result still depends on the estimate. */
#include "platform.h"
#include "math.h"

#pragma STDC FP_CONTRACT OFF

#define MANTISSA_BITS 52
#define EXPONENT_ONE  (1ull << MANTISSA_BITS)
#define EXPONENT_MASK (0x7FFull << MANTISSA_BITS)
#define SIGN_BIT      (1ull << 63)

typedef union Bits {
    f64 value;
    u64 bits;
} Bits;

typedef struct Line {
    u32 start, slope;
} Line;

/* The first half is for odd powers of two, the second half for even ones. */
static const Line rootLines[32] = {
    {0x3FFA000, 0x7A4}, {0x3C29000, 0x700}, {0x38AA000, 0x670}, {0x3572000, 0x5F2}, {0x3279000, 0x584}, {0x2FB7000, 0x524},
    {0x2D26000, 0x4CC}, {0x2AC0000, 0x47E}, {0x2881000, 0x43A}, {0x2665000, 0x3FA}, {0x2468000, 0x3C2}, {0x2287000, 0x38E},
    {0x20C1000, 0x35E}, {0x1F12000, 0x332}, {0x1D79000, 0x30A}, {0x1BF4000, 0x2E6}, {0x1A7E800, 0x568}, {0x17CB800, 0x4F3},
    {0x1552800, 0x48D}, {0x130C000, 0x435}, {0x10F2000, 0x3E7}, {0x0EFF000, 0x3A2}, {0x0D2E000, 0x365}, {0x0B7C000, 0x32E},
    {0x09E5000, 0x2FC}, {0x0867000, 0x2D0}, {0x06FF000, 0x2A8}, {0x05AB800, 0x283}, {0x046A000, 0x261}, {0x0339800, 0x243},
    {0x0218800, 0x226}, {0x0105800, 0x20B},
};

static const Line reciprocalLines[32] = {
    {0x7FF800, 0x3E1}, {0x783800, 0x3A7}, {0x70EA00, 0x371}, {0x6A0800, 0x340}, {0x638800, 0x313}, {0x5D6200, 0x2EA},
    {0x579000, 0x2C4}, {0x520800, 0x2A0}, {0x4CC800, 0x27F}, {0x47CA00, 0x261}, {0x430800, 0x245}, {0x3E8000, 0x22A},
    {0x3A2C00, 0x212}, {0x360800, 0x1FB}, {0x321400, 0x1E5}, {0x2E4A00, 0x1D1}, {0x2AA800, 0x1BE}, {0x272C00, 0x1AC},
    {0x23D600, 0x19B}, {0x209E00, 0x18B}, {0x1D8800, 0x17C}, {0x1A9000, 0x16E}, {0x17AE00, 0x15B}, {0x14F800, 0x15B},
    {0x124400, 0x143}, {0x0FBE00, 0x143}, {0x0D3800, 0x12D}, {0x0ADE00, 0x12D}, {0x088400, 0x11A}, {0x065000, 0x11A},
    {0x041C00, 0x108}, {0x020C00, 0x106},
};

/* frsqrte: about 1 / sqrt(x). */
f64 __frsqrte(f64 x) {
    Bits in = {x}, out;
    u64 mantissa = in.bits & (EXPONENT_ONE - 1);
    s64 exponent = in.bits & EXPONENT_MASK;
    const Line* line;
    u32 at;

    if (exponent == EXPONENT_MASK || x == 0.0 || x < 0.0) {
        return 1.0 / __builtin_sqrt(x); /* infinity, zero or NaN */
    }
    if (exponent == 0) {
        do {
            exponent -= EXPONENT_ONE;
            mantissa <<= 1;
        } while (!(mantissa & EXPONENT_ONE));
        mantissa &= EXPONENT_ONE - 1;
        exponent += EXPONENT_ONE;
    }
    line = &rootLines[(exponent & EXPONENT_ONE) ? 0 : 16];
    at = mantissa >> 37;
    line += at / 2048;
    out.bits = ((0x3FFull << MANTISSA_BITS) - (exponent - (s64)(0x3FEull << MANTISSA_BITS)) / 2) & EXPONENT_MASK;
    out.bits |= (u64)(line->start - line->slope * (at % 2048)) << 26;
    return out.value;
}

/* fres: about 1 / x. */
f32 __fres(f32 x) {
    Bits in = {x}, out;
    u32 at = in.bits >> 37 & 0x7FFF;
    s64 exponent = in.bits & EXPONENT_MASK;
    const Line* line = &reciprocalLines[at / 1024];

    if (x == 0.0f || exponent == EXPONENT_MASK) {
        return 1.0f / x;
    }
    if (exponent < (s64)(895ull << MANTISSA_BITS)) {
        return x < 0.0f ? -3.4028234663852886e+38f : 3.4028234663852886e+38f;
    }
    if (exponent >= (s64)(1149ull << MANTISSA_BITS)) {
        return x < 0.0f ? -0.0f : 0.0f;
    }
    out.bits = (in.bits & SIGN_BIT) | ((0x7FDull << MANTISSA_BITS) - exponent);
    out.bits |= (u64)(line->start - (line->slope * (at % 1024) + 1) / 2) << 29;
    return out.value;
}

/* a + b rounded, and what the rounding lost. */
static inline f64 addExactly(f64 a, f64 b, f64* lost) {
    f64 sum = a + b, part = sum - a;

    *lost = (a - (sum - part)) + (b - part);
    return sum;
}

/* a * b + c with one rounding. The sum of the two small parts is rounded to odd, so that the last addition rounds
 * the exact value (Boldo and Melquiond). Products near the ends of the range of f64 fall back to two roundings. */
f64 platformFusedMultiplyAdd(f64 a, f64 b, f64 c) {
    f64 product = a * b, size = __builtin_fabs(product);
    f64 aHigh, aLow, bHigh, bLow, productLost, low, lowLost, high, highLost;
    Bits odd;

    if (!(size < 1e290) || !(__builtin_fabs(a) < 1e290) || !(__builtin_fabs(b) < 1e290) || !(__builtin_fabs(c) < 1e290) || size < 1e-250) {
        return product + c;
    }
    aHigh = a * 134217729.0;
    aHigh = aHigh - (aHigh - a);
    aLow = a - aHigh;
    bHigh = b * 134217729.0;
    bHigh = bHigh - (bHigh - b);
    bLow = b - bHigh;
    productLost = ((aHigh * bHigh - product) + aHigh * bLow + aLow * bHigh) + aLow * bLow;

    low = addExactly(c, productLost, &lowLost);
    high = addExactly(product, low, &highLost);
    odd.value = addExactly(lowLost, highLost, &low);
    if (low != 0.0 && !(odd.bits & 1)) {
        odd.bits += (low > 0.0) == (odd.value > 0.0) ? 1 : -1;
    }
    return high + odd.value;
}

/* The product of two f32 is exact in f64. The sum is rounded to odd before it becomes an f32. */
f32 platformMultiplyAdd(f32 a, f32 b, f32 c) {
    f64 lost;
    Bits sum = {addExactly((f64)a * b, c, &lost)};

    if (lost != 0.0 && !(sum.bits & 1) && __builtin_isfinite(sum.value)) {
        sum.bits += (lost > 0.0) == (sum.value > 0.0) ? 1 : -1;
    }
    return (f32)sum.value;
}
