#include "HVQM4/hvqm4dec.h"

// 0x800DFDD4-0x800E6330: the HVQM4 ("HVQM4 1.3") movie decoder, the last code in
// the link, called only from movie/movie.c (docs/splits.md, 2026-11-21).
// Hudson's HVQM4 video decoder: HVQM4InitDecoder / InitSeqObj / BuffSize / SetBuffer /
// DecodeIpic / DecodePpic / DecodeBpic (the entry points below are named by role).

#define HVQM4_CLAMP_COUNT 512
#define HVQM4_RECIP_COUNT 512

typedef struct HVQM4Cell {
    u8 base;
    u8 mode;
} HVQM4Cell;

// One image plane of the decoder's work buffer (0x38 bytes, three of them at +0).
typedef struct HVQM4Plane {
    /* 0x00 */ u8* base;     // start of the plane's cell buffer (guard border included)
    /* 0x04 */ u8* data;     // first visible cell (base and mode)
    /* 0x08 */ u16 cols;     // blocks per row
    /* 0x0A */ u16 rows;     // block rows
    /* 0x0C */ u16 stride;   // cols + 2 (guard cells)
    /* 0x0E */ u16 rowCount; // rows + 2
    /* 0x10 */ u16 blockIndex[4];  // cell index of each block of a macroblock: 0, stride, stride + 1, 1
    /* 0x18 */ s32 blockOffset[4]; // pixel offset of each block of a macroblock
    /* 0x28 */ u16 width;
    /* 0x2A */ u16 height;
    /* 0x2C */ s32 pixels;
    /* 0x30 */ u8 hShift;
    /* 0x31 */ u8 vShift;
    /* 0x32 */ u8 hScale;
    /* 0x33 */ u8 vScale;
    /* 0x34 */ u8 scale;
    /* 0x35 */ u8 _35[3];
} HVQM4Plane; // size 0x38

// Canonical Huffman tree as read from the stream: node counter, then the left and right
// child tables (entries below 0x100 are leaves).
typedef struct HVQM4Tree {
    /* 0x000 */ s32 count;
    /* 0x004 */ s32 root;
    /* 0x008 */ s16 left[0x200];
    /* 0x408 */ s16 right[0x200];
} HVQM4Tree;

// A byte stream cut out of the picture data (ptr is the read position).
typedef struct HVQM4Stream {
    /* 0x00 */ u8* ptr;
    /* 0x04 */ u8* start;
    /* 0x08 */ u32 size;
    /* 0x0C */ u8 _0C;
    /* 0x0D */ u8 mask;
    /* 0x0E */ u8 _0E[2];
} HVQM4Stream; // size 0x10

// MSB-first bit reader over the compressed stream plus its Huffman tree.
typedef struct HVQM4Reader {
    /* 0x00 */ u8* ptr;
    /* 0x04 */ u8* start;
    /* 0x08 */ u32 size;
    /* 0x0C */ u8 cur;
    /* 0x0D */ u8 mask;
    /* 0x0E */ u8 _0E[2];
    /* 0x10 */ HVQM4Tree* tree;
} HVQM4Reader; // size 0x14

// The decoder work buffer: three planes at +0, the stream readers at +0x30D8.
struct HVQM4Work {
    /* 0x0000 */ HVQM4Plane plane[3];
    /* 0x00A8 */ HVQM4Tree trees[6];   // 0x808 bytes each, shared by groups of readers
    /* 0x30D8 */ HVQM4Reader dcReader[3];     // per-plane escape-coded DC sums (also the contrast term in fn_800E3860)
    /* 0x3114 */ HVQM4Reader dcRunReader[3];  // per-plane zero-run lengths of the DC planes
    /* 0x3150 */ HVQM4Reader weightReader[3]; // per-plane block weights (GetAotBasis / GetMCAotBasis)
    /* 0x318C */ HVQM4Reader valueReader[2];  // flat-plane / block-tag values: luma, chroma
    /* 0x31B4 */ HVQM4Reader runReader[2];    // zero-run lengths for valueReader: luma, chroma
    /* 0x31DC */ HVQM4Stream stream[3]; // raw byte streams for the block codes
    /* 0x320C */ HVQM4Reader mvReader[2]; // motion vector x / y streams
    /* 0x3234 */ HVQM4Reader tagReader[2]; // block-tag mode / run streams
    /* 0x325C */ u16 blockW;
    /* 0x325E */ u16 blockH;
    /* 0x3260 */ u8 landscape; // width >= height
    /* 0x3261 */ u8 block[0x3CC6 - 0x3261];
    /* 0x3CC6 */ s16 escapeLow;
    /* 0x3CC8 */ s16 escapeHigh;
    /* 0x3CCA */ u8 shift; // fixed-point shift of the weighted block sums
    /* 0x3CCB */ u8 shift2;
    /* 0x3CCC */ u8 mvShiftX[2];
    /* 0x3CCE */ u8 mvShiftY[2];
};

extern s16 decodeHuff(HVQM4Reader* reader);

// Per-block decode state shared by IpicBlockDec / IpicLineDec / fn_800E2AB0.
typedef struct HVQM4BlockCtx {
    /* 0x00 */ s32 k;        // stream index
    /* 0x04 */ u8* upper;    // 2 bytes per block: reference row above
    /* 0x08 */ u8* code;     // 2-byte block codes
    /* 0x0C */ u8* lower;    // reference row below
    /* 0x10 */ u8 nextBase;
    /* 0x11 */ u8 nextMode;
    /* 0x12 */ u8 base;
    /* 0x13 */ u8 mode;
    /* 0x14 */ u8 last;
} HVQM4BlockCtx;

// Per-plane cursor set up by initMCHandler (0x34 bytes, one per plane).
typedef struct HVQM4PlaneCursor {
    /* 0x00 */ s32 run;      // remaining zero-run length while decoding block tags
    /* 0x04 */ s32 dc;       // running DC predictor
    /* 0x08 */ u8* data;
    /* 0x0C */ u8* data2;
    /* 0x10 */ u8* outY;
    /* 0x14 */ u8* dstBuf;   // destination picture for this plane
    /* 0x18 */ u8* ref;      // reference picture for this plane
    /* 0x1C */ u8* outU;
    /* 0x20 */ u8* outV;
    /* 0x24 */ u16 blockStep;
    /* 0x26 */ u8 _26[2];
    /* 0x28 */ s32 rowStep;
    /* 0x2C */ s32 hScale;
    /* 0x30 */ s32 vStride;
} HVQM4PlaneCursor;

extern void fn_800E2C18(u8* dst, s32 dstStride, u8* src, s32 srcStride, s32 xFrac, s32 yFrac);
extern void fn_800E3860(HVQM4Work* w, u8* dst, u8* ref, s32 stride, s32 count, u8* base, s32 blockStride, s32 k, s32 xFrac, s32 yFrac);
// Next macroblock type when a type run ends, indexed [bit][type].
const s32 lbl_800E82D8[2][3] = {
    { 1, 2, 0 },
    { 2, 0, 1 },
};

s32 lbl_803CC3FC; // leaf value shift
s32 lbl_803CC3F8; // sign-extend leaf values

// Decoder-wide lookup tables, filled by init_global_constants. Declared from the highest address down.
s32 lbl_80328FE0[HVQM4_RECIP_COUNT]; // 0x1000 / n
s32 lbl_80328FA0[16];                // (0x1000 / (n * 16)) << 4
u8 lbl_80328DA0[HVQM4_CLAMP_COUNT];  // saturate (i - 128) to 0..255

// IMA ADPCM tables (HVQM4 stores its audio as 4-bit IMA ADPCM): step index adjustment and the
// 89-entry step size table.
s32 lbl_80117FE0[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
s32 lbl_80118020[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,
    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,
    107,   118,   130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,
    408,   449,   494,   544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,
    1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
    5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767,
};

// Decodes `count` IMA ADPCM frames for `channels` channels into `dst` (a ring buffer);
// mode 1 first reads the per-channel initial sample / step index header.
void fn_800DFDD4(u8* src, s16* dst, s32 channels, u32 mode, u32 count, HVQM4AudioState* state) {
    s32 diff[2];
    s32 step[2];
    s32 sample[2];
    s32 index[2];
    s32 high;
    s32 i;

    if (src != NULL) {
        if (mode == 1) {
            for (i = 0; i < channels; i++) {
                u8 hi = *src++;
                u8 lo = *src++;

                state[i].sample = (u16)(hi << 8) | (u8)(lo & ~0x7F);
                state[i].index = lo & 0x7F;
            }
            for (i = channels - 1; i >= 0; i--) {
                *dst++ = state[i].sample;
                if (state[i].ringEnd != NULL && dst > state[i].ringEnd) {
                    dst = state[i].ringStart;
                }
            }
            count--;
        }
        high = 1;
    } else {
        return;
    }
    for (i = 0; i < channels; i++) {
        sample[i] = state[i].sample;
        index[i] = state[i].index;
    }
    while (count != 0) {
        for (i = 0; i < channels; i++) {
            s32 nibble;

            if (high != 0) {
                nibble = *src >> 4;
            } else {
                nibble = *src++ & 0xF;
            }
            step[i] = lbl_80118020[index[i]];
            diff[i] = step[i] >> 3;
            if (nibble & 1) {
                diff[i] += step[i] >> 2;
            }
            if (nibble & 2) {
                diff[i] += step[i] >> 1;
            }
            if (nibble & 4) {
                diff[i] += step[i];
            }
            if (nibble & 8) {
                diff[i] = -diff[i];
            }
            sample[i] += diff[i];
            if (sample[i] > 0x7FFF) {
                sample[i] = 0x7FFF;
            } else if (sample[i] < -0x8000) {
                sample[i] = -0x8000;
            }
            index[i] += lbl_80117FE0[nibble];
            if (index[i] < 0) {
                index[i] = 0;
            } else if (index[i] > 0x58) {
                index[i] = 0x58;
            }
            high ^= 1;
        }
        for (i = channels - 1; i >= 0; i--) {
            if (channels == 2) {
                *dst++ = sample[i];
            } else {
                dst[0] = sample[i];
                dst[1] = sample[i];
                dst += 2;
            }
            if (state[i].ringEnd != NULL && dst >= state[i].ringEnd) {
                dst = state[i].ringStart;
            }
        }
        for (i = 0; i < channels; i++) {
            state[i].src = src;
            state[i].phase = high;
            state[i].dst = dst;
            state[i].sample = sample[i];
            state[i].index = index[i];
        }
        count--;
    }
}

// Builds the saturation and reciprocal lookup tables.
void init_global_constants(void) {
    int i;
    int v;

    for (i = 0, v = -128; i < HVQM4_CLAMP_COUNT; i++, v++) {
        lbl_80328DA0[i] = (v < 0) ? 0 : (v > 255) ? 255 : v;
    }
    lbl_80328FA0[0] = 0;
    for (i = 1; i < 16; i++) {
        lbl_80328FA0[i] = (0x1000 / (i * 16)) << 4;
    }
    lbl_80328FE0[0] = 0;
    for (i = 1; i < HVQM4_RECIP_COUNT; i++) {
        lbl_80328FE0[i] = 0x1000 / i;
    }
}

// Initialises plane `index` for a stream of the given sampling factors.
void setHVQPlaneDesc(HVQM4Seq* seq, s32 index, u8 hSampling, u8 vSampling) {
    HVQM4Plane* plane = &seq->work->plane[index];

    plane->hShift = (hSampling == 2) ? 1 : 0;
    plane->width = seq->width >> plane->hShift;
    plane->vShift = (vSampling == 2) ? 1 : 0;
    plane->height = seq->height >> plane->vShift;
    plane->pixels = plane->width * plane->height;
    plane->hScale = 2 >> plane->hShift;
    plane->vScale = 2 >> plane->vShift;
    plane->scale = plane->hScale * plane->vScale;
    plane->cols = seq->width / (hSampling * 4);
    plane->rows = seq->height / (vSampling * 4);
    plane->stride = plane->cols + 2;
    plane->rowCount = plane->rows + 2;
    plane->blockIndex[0] = 0;
    plane->blockIndex[3] = 1;
    plane->blockIndex[2] = (plane->blockIndex[1] = plane->stride) + 1;
    plane->blockOffset[0] = 0;
    plane->blockOffset[3] = 4;
    plane->blockOffset[2] = (plane->blockOffset[1] = plane->width << 2) + 4;
}

// Returns the next bit (MSB first) still in its place in the byte: nonzero for a 1 bit.
static inline u8 getBit(HVQM4Reader* reader) {
    u8 bit;

    if (reader->mask == 0) {
        u8 next = *reader->ptr++;

        reader->cur = next;
        reader->mask = 0x80;
    }
    bit = reader->cur & reader->mask;
    reader->mask >>= 1;
    return bit;
}

// Reads eight bits, MSB first, into `out`.
#define READ_BYTE(reader, out)              \
    do {                                    \
        s16 _byte;                          \
        _byte = getBit(reader) ? 0x80 : 0;  \
        _byte |= getBit(reader) ? 0x40 : 0; \
        _byte |= getBit(reader) ? 0x20 : 0; \
        _byte |= getBit(reader) ? 0x10 : 0; \
        _byte |= getBit(reader) ? 0x08 : 0; \
        _byte |= getBit(reader) ? 0x04 : 0; \
        _byte |= getBit(reader) ? 0x02 : 0; \
        _byte |= getBit(reader) ? 0x01 : 0; \
        (out) = _byte;                      \
    } while (0)

// Reads a Huffman tree from the stream (recursively); returns the node index or leaf byte.
s16 _readTree(HVQM4Tree* tree, HVQM4Reader* reader) {
    s32 node;
    s16 value;
    s16 leaf;

    if (getBit(reader)) {
        node = tree->count++;
        tree->left[node] = _readTree(tree, reader);
        tree->right[node] = _readTree(tree, reader);
        return node;
    }
    READ_BYTE(reader, value);
    leaf = value;
    if (lbl_803CC3F8 != 0 && value > 0x7F) {
        leaf -= 0x100;
    }
    tree->left[value] = leaf << lbl_803CC3FC;
    return value;
}

static inline s16 decodeSymbol(HVQM4Reader* source) {
    HVQM4Tree* tree = source->tree;
    HVQM4Reader* reader = source;
    s16 node = (s16)tree->root;

    while (node >= 0x100) {
        if (getBit(reader)) {
            node = tree->right[node];
        } else {
            node = tree->left[node];
        }
    }
    return tree->left[node];
}

// Decodes one symbol from the reader's Huffman tree.
s16 decodeHuff(HVQM4Reader* reader) {
    HVQM4Tree* tree = reader->tree;
    HVQM4Reader* stream = reader;
    s16 node = (s16)tree->root;
    s16 value;

    while (node >= 0x100) {
        u8 bit = getBit(stream);

        if (bit) {
            node = tree->right[node];
        } else {
            node = tree->left[node];
        }
    }
    value = tree->left[node];
    return value;
}

// Decodes run-length coded block modes for luma and packed chroma.
void Ipic_BasisNumDec(HVQM4Work* w) {
    s32 run;
    HVQM4Cell* out;
    s32 rows;
    s32 cols;
    HVQM4Reader* valueReader;
    HVQM4Reader* runReader;
    s32 i;
    s16 v;

    valueReader = &w->valueReader[0];
    runReader = &w->runReader[0];
    run = 0;
    out = (HVQM4Cell*)w->plane[0].data;
    cols = w->plane[0].cols;
    rows = w->plane[0].rows;
    while (rows > 0) {
        for (i = 0; i < cols; i++) {
            if (run == 0) {
                v = decodeHuff(valueReader);
                if (v == 0) {
                    run = decodeHuff(runReader);
                }
                out++->mode = v;
            } else {
                out++->mode = 0;
                run--;
            }
        }
        out += 2;
        rows--;
    }
    {
        s32 cols2;
        HVQM4Reader* valueReader2;
        HVQM4Reader* runReader2;
        s32 run2;
        s32 rows2;
        HVQM4Cell* outU;
        HVQM4Cell* outV;

        outU = (HVQM4Cell*)w->plane[1].data;
        valueReader2 = &w->valueReader[1];
        outV = (HVQM4Cell*)w->plane[2].data;
        runReader2 = &w->runReader[1];
        cols2 = w->plane[1].cols;
        rows2 = w->plane[1].rows;
        run2 = 0;
        while (rows2 > 0) {
            for (i = 0; i < cols2; i++) {
                if (run2 == 0) {
                    v = decodeHuff(valueReader2);
                    if (v == 0) {
                        run2 = decodeHuff(runReader2);
                    }
                    outU++->mode = v & 0xF;
                    outV++->mode = (v >> 4) & 0xF;
                } else {
                    outU++->mode = 0;
                    run2--;
                    outV++->mode = 0;
                }
            }
            outU += 2;
            outV += 2;
            rows2--;
        }
    }
}

// Reads one escape-coded value: Huffman symbols are summed while they hit the escape bounds.
static inline s32 readEscaped(HVQM4Work* w, HVQM4Reader* reader) {
    s16 lo = w->escapeLow;
    s16 hi = w->escapeHigh;
    s16 v;
    s32 sum = 0;

    do {
        v = decodeHuff(reader);
        sum += v;
    } while (hi >= v || v >= lo);
    return sum;
}

// Returns the next DC delta of plane k; zero deltas are run-length coded.
static inline s32 getDeltaDC(HVQM4Work* w, s32 k, s32* run) {
    if (*run == 0) {
        s16 delta = readEscaped(w, &w->dcReader[k]);

        if (delta == 0) {
            *run = decodeHuff(&w->dcRunReader[k]);
        }
        return delta;
    }
    --*run;
    return 0;
}

// Decodes the three DC planes: each cell is the previous row's neighbour plus a Huffman
// delta (with escape sums), zero deltas run-length coded.
void fn_800E10B4(HVQM4Work* w) {
    u8* dst;
    s32 k;

    for (k = 0; k < 3; k++) {
        s32 stride;
        u8* prev;
        s32 run;
        int pred;
        int cols;
        int n;
        int rows;
        HVQM4Plane* plane = &w->plane[k];

        cols = plane->cols;
        dst = plane->data;
        rows = plane->rows;
        stride = plane->stride;
        run = 0;

        while (rows > 0) {
            prev = dst;
            prev -= stride * 2;
            pred = *prev;
            n = cols;

            while (n > 0) {
                int val = pred + getDeltaDC(w, k, &run);
                s32 neighbor = *(prev += 2);

                pred = (neighbor + (u8)val + 1) >> 1;
                *dst = val;
                n--;
                dst += 2;
            }
            dst += 4;
            rows--;
        }
    }
}

// Fetches a blockW x blockH block of plane 0 at (x, y) into w->block (4-bit samples),
// mirroring past the right/bottom edge and zero padding beyond that.
void MakeNest(HVQM4Work* w, s32 x, s32 y) {
    HVQM4Plane* plane = &w->plane[0];
    s32 stride = plane->stride;
    u8* src = plane->data + (x + y * stride) * 2;
    int cols = plane->cols;
    int rows = plane->rows;
    int copyW;
    s32 mirrorH;
    u8* prev;
    s32 i;
    s32 padH;
    s32 copyH;
    u8* dst;
    s32 mirrorW;
    s32 padW;
    s32 j;

    if (cols < w->blockW) {
        copyW = cols;
        mirrorW = w->blockW - cols;
        if (mirrorW > cols) {
            mirrorW = cols;
        }
        padW = w->blockW - (cols + mirrorW);
    } else {
        copyW = w->blockW;
        padW = 0;
        mirrorW = 0;
    }
    if (rows < w->blockH) {
        copyH = rows;
        mirrorH = w->blockH - rows;
        if (mirrorH > rows) {
            mirrorH = rows;
        }
        padH = w->blockH - (rows + mirrorH);
    } else {
        copyH = w->blockH;
        padH = 0;
        mirrorH = 0;
    }

    dst = w->block;
    for (j = copyH; j > 0; j--) {
        u8* s = src;

        for (i = copyW; i > 0; i--) {
            *dst++ = (*s >> 4) & 0xF;
            s += 2;
        }
        for (i = mirrorW; i > 0; i--) {
            s -= 2;
            *dst++ = (*s >> 4) & 0xF;
        }
        for (i = padW; i > 0; i--) {
            *dst++ = 0;
        }
        src += stride * 2;
    }
    prev = dst - w->blockW;
    for (j = mirrorH; j > 0; j--) {
        u8* r = prev;

        for (i = w->blockW; i > 0; i--) {
            *dst++ = *r++;
        }
        prev -= w->blockW;
    }
    for (j = padH; j > 0; j--) {
        for (i = w->blockW; i > 0; i--) {
            *dst++ = 0;
        }
    }
}

// Writes a 4x4 block from a base level and four edge samples: each pixel is the base plus a
// vertical (up/down) and a horizontal (left/right) ramp, rounded and saturated through the
// clamp table.
void WeightImBlock(u8* dst, s32 stride, u8 base, u8 up, u8 down, u8 left, u8 right) {
    s32 dv = up - down;
    s32 dh = left - right;
    s32 sum = dv + dh;
    s32 diff = dv - dh;
    s32 base2 = base * 2;
    s32 mid = (base + 0x80) * 8 + 4;
    s32 ul = up + left - base2;
    s32 ur = up + right - base2;
    s32 dr = down + right - base2;
    s32 dl = left + down - base2;
    s32 uml = up - left;
    s32 umr = up - right;
    s32 dmr = down - right;
    s32 dml = down - left;

    dst[0] = lbl_80328DA0[(mid + sum + ul) >> 3];
    dst[1] = lbl_80328DA0[(mid + sum + uml) >> 3];
    dst[2] = lbl_80328DA0[(mid + diff + umr) >> 3];
    dst[3] = lbl_80328DA0[(mid + diff + ur) >> 3];
    dst += stride;
    dst[0] = lbl_80328DA0[(mid + sum - uml) >> 3];
    dst[1] = lbl_80328DA0[(mid - dr) >> 3];
    dst[2] = lbl_80328DA0[(mid - dl) >> 3];
    dst[3] = lbl_80328DA0[(mid + diff - umr) >> 3];
    dst += stride;
    dst[0] = lbl_80328DA0[(mid - diff - dml) >> 3];
    dst[1] = lbl_80328DA0[(mid - ur) >> 3];
    dst[2] = lbl_80328DA0[(mid - ul) >> 3];
    dst[3] = lbl_80328DA0[(mid - sum - dmr) >> 3];
    dst += stride;
    dst[0] = lbl_80328DA0[(mid - diff + dl) >> 3];
    dst[1] = lbl_80328DA0[(mid - diff + dml) >> 3];
    dst[2] = lbl_80328DA0[(mid - sum + dmr) >> 3];
    dst[3] = lbl_80328DA0[(mid - sum + dr) >> 3];
}

// Decodes one 4x4 motion-compensated block: reads a 16-bit block code, fetches the 16
// reference pixels it addresses into `out`, and returns the scaled residual weight.
// One pixel of a 4x4 motion block: store it and widen the block's min / max.
#define MINMAX_PIX(n, val)           \
    if ((out[n] = (val)) > max) {    \
        max = out[n];                \
    }                                \
    if (out[n] < min) {              \
        min = out[n];                \
    }

s32 GetAotBasis(HVQM4Work* w, u8* out, s32* acc, u8* base, s32 stride, s32 k) {
    u16 code;
    s32 colStep;
    s32 rowStep;
    u8 min;
    u8 max;
    u8* src;
    s16 v;

    code = *w->stream[k].ptr++ << 8;
    code |= *w->stream[k].ptr++;
    if (w->landscape != 0) {
        src = &base[((code >> 6) & 0x1F) * stride + (code & 0x3F)];
        colStep = 1 << ((code >> 11) & 1);
        rowStep = stride << ((code >> 12) & 1);
    } else {
        src = &base[(code & 0x3F) * stride + ((code >> 6) & 0x1F)];
        colStep = 1 << ((code >> 12) & 1);
        rowStep = stride << ((code >> 11) & 1);
    }
    {
        u8* p;

        min = max = out[0] = *src;
        MINMAX_PIX(1, *(p = src + colStep))
        MINMAX_PIX(2, *(p += colStep))
        MINMAX_PIX(3, *(p += colStep))
        src += rowStep;
        MINMAX_PIX(4, *src)
        MINMAX_PIX(5, *(p = src + colStep))
        MINMAX_PIX(6, *(p += colStep))
        MINMAX_PIX(7, *(p += colStep))
        src += rowStep;
        MINMAX_PIX(8, *src)
        MINMAX_PIX(9, *(p = src + colStep))
        MINMAX_PIX(10, *(p += colStep))
        MINMAX_PIX(11, *(p += colStep))
        src += rowStep;
        MINMAX_PIX(12, *src)
        MINMAX_PIX(13, *(p = src + colStep))
        MINMAX_PIX(14, *(p += colStep))
        MINMAX_PIX(15, *(p += colStep))
    }
    v = decodeSymbol(&w->weightReader[k]);
    *acc += v;
    if (code & 0x8000) {
        return (*acc + ((code >> 13) & 3)) * -lbl_80328FA0[max - min];
    }
    return (*acc + ((code >> 13) & 3)) * lbl_80328FA0[max - min];
}

// Chroma variant of GetAotBasis: the reference samples are the high nibble of each byte.
s32 GetMCAotBasis(HVQM4Work* w, u8* out, s32* acc, u8* base, s32 stride, s32 k) {
    u16 code;
    s32 colStep;
    s32 rowStep;
    u8 min;
    u8 max;
    u8* src;
    s16 v;

    code = *w->stream[k].ptr++ << 8;
    code |= *w->stream[k].ptr++;
    if (w->landscape != 0) {
        src = &base[((code >> 6) & 0x1F) * stride + (code & 0x3F)];
        colStep = 1 << ((code >> 11) & 1);
        rowStep = stride << ((code >> 12) & 1);
    } else {
        src = &base[(code & 0x3F) * stride + ((code >> 6) & 0x1F)];
        colStep = 1 << ((code >> 12) & 1);
        rowStep = stride << ((code >> 11) & 1);
    }
    {
        u8* p;

        min = max = out[0] = (*src >> 4) & 0xF;
        MINMAX_PIX(1, (*(p = src + colStep) >> 4) & 0xF)
        MINMAX_PIX(2, (*(p += colStep) >> 4) & 0xF)
        MINMAX_PIX(3, (*(p += colStep) >> 4) & 0xF)
        src += rowStep;
        MINMAX_PIX(4, (*src >> 4) & 0xF)
        MINMAX_PIX(5, (*(p = src + colStep) >> 4) & 0xF)
        MINMAX_PIX(6, (*(p += colStep) >> 4) & 0xF)
        MINMAX_PIX(7, (*(p += colStep) >> 4) & 0xF)
        src += rowStep;
        MINMAX_PIX(8, (*src >> 4) & 0xF)
        MINMAX_PIX(9, (*(p = src + colStep) >> 4) & 0xF)
        MINMAX_PIX(10, (*(p += colStep) >> 4) & 0xF)
        MINMAX_PIX(11, (*(p += colStep) >> 4) & 0xF)
        src += rowStep;
        MINMAX_PIX(12, (*src >> 4) & 0xF)
        MINMAX_PIX(13, (*(p = src + colStep) >> 4) & 0xF)
        MINMAX_PIX(14, (*(p += colStep) >> 4) & 0xF)
        MINMAX_PIX(15, (*(p += colStep) >> 4) & 0xF)
    }
    v = decodeSymbol(&w->weightReader[k]);
    *acc += v;
    if (code & 0x8000) {
        return (*acc + ((code >> 13) & 3)) * -lbl_80328FA0[max - min];
    }
    return (*acc + ((code >> 13) & 3)) * lbl_80328FA0[max - min];
}

// Mean of the 16 accumulated block sums.
static inline s32 blockMean(s32* out) {
    s32 sum = out[0] + out[1] + out[2] + out[3] + out[4] + out[5] + out[6] + out[7] + out[8] + out[9] + out[10] +
              out[11] + out[12] + out[13] + out[14] + out[15];

    return sum >> 4;
}

// Accumulates `count` weighted 4x4 blocks (luma) into out[16]; returns the sum / 16.
s32 GetAotSum(HVQM4Work* w, s32* out, u8 count, u8* base, s32 stride, s32 k) {
    s32 weight;
    s32 acc = 0;
    u8 block[16];

    out[0] = out[1] = out[2] = out[3] = out[4] = out[5] = out[6] = out[7] = out[8] = out[9] = out[10] = out[11] =
        out[12] = out[13] = out[14] = out[15] = 0;
    while (count-- != 0) {
        weight = GetAotBasis(w, block, &acc, base, stride, k);

        out[0] += weight * block[0];
        out[1] += weight * block[1];
        out[2] += weight * block[2];
        out[3] += weight * block[3];
        out[4] += weight * block[4];
        out[5] += weight * block[5];
        out[6] += weight * block[6];
        out[7] += weight * block[7];
        out[8] += weight * block[8];
        out[9] += weight * block[9];
        out[10] += weight * block[10];
        out[11] += weight * block[11];
        out[12] += weight * block[12];
        out[13] += weight * block[13];
        out[14] += weight * block[14];
        out[15] += weight * block[15];
    }
    return blockMean(out);
}

// Accumulates `count` weighted 4x4 blocks (chroma) into out[16]; returns the sum / 16.
s32 GetMCAotSum(HVQM4Work* w, s32* out, u8 count, u8* base, s32 stride, s32 k) {
    s32 weight;
    s32 acc = 0;
    u8 block[16];

    out[0] = out[1] = out[2] = out[3] = out[4] = out[5] = out[6] = out[7] = out[8] = out[9] = out[10] = out[11] =
        out[12] = out[13] = out[14] = out[15] = 0;
    while (count-- != 0) {
        weight = GetMCAotBasis(w, block, &acc, base, stride, k);

        out[0] += weight * block[0];
        out[1] += weight * block[1];
        out[2] += weight * block[2];
        out[3] += weight * block[3];
        out[4] += weight * block[4];
        out[5] += weight * block[5];
        out[6] += weight * block[6];
        out[7] += weight * block[7];
        out[8] += weight * block[8];
        out[9] += weight * block[9];
        out[10] += weight * block[10];
        out[11] += weight * block[11];
        out[12] += weight * block[12];
        out[13] += weight * block[13];
        out[14] += weight * block[14];
        out[15] += weight * block[15];
    }
    return blockMean(out);
}

// Mode 6 copies a raw 4x4 block from the stream. Other modes rescale the weighted
// block sums around `base` and saturate them through the clamp table.
void IntraAotBlock(HVQM4Work* w, u8* dst, s32 stride, u8 base, u8 mode, s32 k) {
    s32 sums[16];
    u8* clamp = lbl_80328DA0;

    if (mode == 6) {
        HVQM4Stream* stream = &w->stream[k];
        u8* row = dst;
        s32 rows;

        for (rows = 4; rows > 0; rows--) {
            row[0] = *stream->ptr++;
            row[1] = *stream->ptr++;
            row[2] = *stream->ptr++;
            row[3] = *stream->ptr++;
            row += stride;
        }
    } else {
        u8 shift = w->shift;
        s32 bias = GetAotSum(w, sums, mode, w->block, w->blockW, k);

        bias = ((base + 0x80) << shift) - bias;
        dst[0] = clamp[(sums[0] + bias) >> shift];
        dst[1] = clamp[(sums[1] + bias) >> shift];
        dst[2] = clamp[(sums[2] + bias) >> shift];
        dst[3] = clamp[(sums[3] + bias) >> shift];
        dst += stride;
        dst[0] = clamp[(sums[4] + bias) >> shift];
        dst[1] = clamp[(sums[5] + bias) >> shift];
        dst[2] = clamp[(sums[6] + bias) >> shift];
        dst[3] = clamp[(sums[7] + bias) >> shift];
        dst += stride;
        dst[0] = clamp[(sums[8] + bias) >> shift];
        dst[1] = clamp[(sums[9] + bias) >> shift];
        dst[2] = clamp[(sums[10] + bias) >> shift];
        dst[3] = clamp[(sums[11] + bias) >> shift];
        dst += stride;
        dst[0] = clamp[(sums[12] + bias) >> shift];
        dst[1] = clamp[(sums[13] + bias) >> shift];
        dst[2] = clamp[(sums[14] + bias) >> shift];
        dst[3] = clamp[(sums[15] + bias) >> shift];
    }
}

// Reconstructs one 4x4 block of a plane according to its mode code.
void IpicBlockDec(HVQM4Work* w, u8* dst, s32 stride, HVQM4BlockCtx* ctx) {
    u8 base;

    if (ctx->mode == 0) {
        u8* upper = ctx->upper;
        u8 a;
        u8 b;
        u8 c;

        base = ctx->base;
        a = ((upper[1] & 0x77) != 0) ? base : upper[0];
        b = ((ctx->lower[1] & 0x77) != 0) ? base : ctx->lower[0];
        c = ((ctx->nextMode & 0x77) != 0) ? base : ctx->nextBase;
        WeightImBlock(dst, stride, base, a, b, ctx->last, c);
        ctx->last = base;
    } else if (ctx->mode == 8) {
        u8 fill = ctx->base;
        u8* row = dst + stride;

        dst[3] = fill;
        dst[2] = fill;
        dst[1] = fill;
        dst[0] = fill;
        row[3] = fill;
        row[2] = fill;
        row[1] = fill;
        row[0] = fill;
        row += stride;
        row[3] = fill;
        row[2] = fill;
        row[1] = fill;
        row[0] = fill;
        row += stride;
        row[3] = fill;
        row[2] = fill;
        row[1] = fill;
        row[0] = fill;
        ctx->last = fill;
    } else {
        IntraAotBlock(w, dst, stride, ctx->base, ctx->mode, ctx->k);
        ctx->last = ctx->nextBase;
    }
    ctx->upper += 2;
    ctx->lower += 2;
}

// Decodes one row of blocks.
void IpicLineDec(HVQM4Work* w, u8* dst, s32 stride, HVQM4BlockCtx* ctx, s32 count) {
    s32 n = count - 1;

    *(u16*)&ctx->nextBase = *(u16*)ctx->code;
    ctx->last = *ctx->code;
    while (n > 0) {
        *(u16*)&ctx->base = *(u16*)&ctx->nextBase;
        *(u16*)&ctx->nextBase = *(u16*)(ctx->code += 2);
        IpicBlockDec(w, dst, stride, ctx);
        dst += 4;
        n--;
    }
    *(u16*)&ctx->base = *(u16*)&ctx->nextBase;
    ctx->code += 6;
    IpicBlockDec(w, dst, stride, ctx);
    ctx->upper += 4;
    ctx->lower += 4;
}

// Decodes a whole plane of blocks into `dst`.
void fn_800E2AB0(HVQM4Work* w, s32 index, u8* dst) {
    int stride = w->plane[index].width;
    s32 cols = w->plane[index].cols;
    s32 skip = w->plane[index].stride * 2;
    s32 step = w->plane[index].width << 2;
    HVQM4BlockCtx ctx;
    s32 rows;

    ctx.k = index;
    ctx.lower = (ctx.code = ctx.upper = w->plane[index].data) + skip;
    IpicLineDec(w, dst, stride, &ctx, cols);
    dst += step;
    ctx.upper = w->plane[index].data;
    for (rows = w->plane[index].rows - 2; rows > 0; rows--) {
        IpicLineDec(w, dst, stride, &ctx, cols);
        dst += step;
    }
    ctx.lower = ctx.code;
    IpicLineDec(w, dst, stride, &ctx, cols);
}

// Sets up the three per-plane cursors.
void initMCHandler(HVQM4Work* w, HVQM4PlaneCursor* cursor, u8* outY, u8* outU, u8* outV) {
    s32 i;

    for (i = 0; i < 3; i++) {
        HVQM4Plane* plane = &w->plane[i];

        cursor->run = 0;
        cursor->dc = 0x7F;
        cursor->outY = outY;
        cursor->outU = outU;
        cursor->outV = outV;
        cursor->data2 = cursor->data = plane->data;
        cursor->blockStep = 8 >> plane->hShift;
        cursor->rowStep = (8 >> plane->vShift) * plane->width;
        cursor->hScale = plane->hScale;
        cursor->vStride = plane->stride * plane->vScale;
        cursor++;
        outY += plane->pixels;
        outU += plane->pixels;
        outV += plane->pixels;
    }
}

// Points every plane back at the start of its picture and its first row of cells.
static inline void resetMCHandler(HVQM4Work* w, HVQM4PlaneCursor* cursor, u8* out) {
    s32 i;
    HVQM4PlaneCursor* c;

    for (i = 0; i < 3; i++) {
        c = &cursor[i];
        c->outY = out;
        c->data2 = c->data = w->plane[i].data;
        out += w->plane[i].pixels;
    }
}

// Starts a macroblock row.
static inline void setMCTop(HVQM4PlaneCursor* cursor) {
    s32 i;
    HVQM4PlaneCursor* c;

    for (i = 0; i < 3; i++) {
        c = &cursor[i];
        c->dstBuf = c->outY;
    }
}

// Advances one macroblock to the right.
static inline void setMCNextBlk(HVQM4PlaneCursor* cursor) {
    s32 i;
    HVQM4PlaneCursor* c;

    for (i = 0; i < 3; i++) {
        c = &cursor[i];
        c->dstBuf += c->blockStep;
        c->data += c->hScale * 2;
    }
}

// Moves down to the next macroblock row.
static inline void setMCDownBlk(HVQM4PlaneCursor* cursor) {
    s32 i;
    HVQM4PlaneCursor* c;

    for (i = 0; i < 3; i++) {
        c = &cursor[i];
        c->outY += c->rowStep;
        c->data = c->data2 += c->vStride * 2;
    }
}

// Selects the reference picture of every plane: 0 = outU, 1 = outV.
static inline void setMCTarget(HVQM4PlaneCursor* cursor, s32 which) {
    if (which == 0) {
        cursor[0].ref = cursor[0].outU;
        cursor[1].ref = cursor[1].outU;
        cursor[2].ref = cursor[2].outU;
    } else {
        cursor[0].ref = cursor[0].outV;
        cursor[1].ref = cursor[1].outV;
        cursor[2].ref = cursor[2].outV;
    }
}

// Half-pel motion compensation of a 4x4 block: copy, horizontal, vertical or bilinear average.
void fn_800E2C18(u8* dst, s32 dstStride, u8* src, s32 srcStride, s32 xFrac, s32 yFrac) {
    u8* s0;
    u8* s1;

    if (xFrac == 0 && yFrac == 0) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
        s0 = src + srcStride;
        dst += dstStride;
        dst[0] = s0[0];
        dst[1] = s0[1];
        dst[2] = s0[2];
        dst[3] = s0[3];
        s0 += srcStride;
        dst += dstStride;
        dst[0] = s0[0];
        dst[1] = s0[1];
        dst[2] = s0[2];
        dst[3] = s0[3];
        s0 += srcStride;
        dst += dstStride;
        dst[0] = s0[0];
        dst[1] = s0[1];
        dst[2] = s0[2];
        dst[3] = s0[3];
    } else if (xFrac != 0 && yFrac == 0) {
        dst[0] = (src[0] + src[1] + 1) >> 1;
        dst[1] = (src[1] + src[2] + 1) >> 1;
        dst[2] = (src[2] + src[3] + 1) >> 1;
        dst[3] = (src[3] + src[4] + 1) >> 1;
        s0 = src + srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s0[1] + 1) >> 1;
        dst[1] = (s0[1] + s0[2] + 1) >> 1;
        dst[2] = (s0[2] + s0[3] + 1) >> 1;
        dst[3] = (s0[3] + s0[4] + 1) >> 1;
        s0 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s0[1] + 1) >> 1;
        dst[1] = (s0[1] + s0[2] + 1) >> 1;
        dst[2] = (s0[2] + s0[3] + 1) >> 1;
        dst[3] = (s0[3] + s0[4] + 1) >> 1;
        s0 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s0[1] + 1) >> 1;
        dst[1] = (s0[1] + s0[2] + 1) >> 1;
        dst[2] = (s0[2] + s0[3] + 1) >> 1;
        dst[3] = (s0[3] + s0[4] + 1) >> 1;
    } else if (xFrac == 0 && yFrac != 0) {
        s1 = src + srcStride;
        dst[0] = (src[0] + s1[0] + 1) >> 1;
        dst[1] = (src[1] + s1[1] + 1) >> 1;
        dst[2] = (src[2] + s1[2] + 1) >> 1;
        dst[3] = (src[3] + s1[3] + 1) >> 1;
        s0 = s1;
        s1 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s1[0] + 1) >> 1;
        dst[1] = (s0[1] + s1[1] + 1) >> 1;
        dst[2] = (s0[2] + s1[2] + 1) >> 1;
        dst[3] = (s0[3] + s1[3] + 1) >> 1;
        s0 += srcStride;
        s1 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s1[0] + 1) >> 1;
        dst[1] = (s0[1] + s1[1] + 1) >> 1;
        dst[2] = (s0[2] + s1[2] + 1) >> 1;
        dst[3] = (s0[3] + s1[3] + 1) >> 1;
        s0 += srcStride;
        s1 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s1[0] + 1) >> 1;
        dst[1] = (s0[1] + s1[1] + 1) >> 1;
        dst[2] = (s0[2] + s1[2] + 1) >> 1;
        dst[3] = (s0[3] + s1[3] + 1) >> 1;
    } else if (xFrac != 0 && yFrac != 0) {
        s1 = src + srcStride;
        dst[0] = (src[0] + src[1] + s1[0] + s1[1] + 2) >> 2;
        dst[1] = (src[1] + src[2] + s1[1] + s1[2] + 2) >> 2;
        dst[2] = (src[2] + src[3] + s1[2] + s1[3] + 2) >> 2;
        dst[3] = (src[3] + src[4] + s1[3] + s1[4] + 2) >> 2;
        s0 = s1;
        s1 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s0[1] + s1[0] + s1[1] + 2) >> 2;
        dst[1] = (s0[1] + s0[2] + s1[1] + s1[2] + 2) >> 2;
        dst[2] = (s0[2] + s0[3] + s1[2] + s1[3] + 2) >> 2;
        dst[3] = (s0[3] + s0[4] + s1[3] + s1[4] + 2) >> 2;
        s0 += srcStride;
        s1 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s0[1] + s1[0] + s1[1] + 2) >> 2;
        dst[1] = (s0[1] + s0[2] + s1[1] + s1[2] + 2) >> 2;
        dst[2] = (s0[2] + s0[3] + s1[2] + s1[3] + 2) >> 2;
        dst[3] = (s0[3] + s0[4] + s1[3] + s1[4] + 2) >> 2;
        s0 += srcStride;
        s1 += srcStride;
        dst += dstStride;
        dst[0] = (s0[0] + s0[1] + s1[0] + s1[1] + 2) >> 2;
        dst[1] = (s0[1] + s0[2] + s1[1] + s1[2] + 2) >> 2;
        dst[2] = (s0[2] + s0[3] + s1[2] + s1[3] + 2) >> 2;
        dst[3] = (s0[3] + s0[4] + s1[3] + s1[4] + 2) >> 2;
    }
}

// Motion-compensates the blocks of one macroblock position (x, y) in all three planes.
void fn_800E32E8(HVQM4Work* w, HVQM4PlaneCursor* cursor, s32 x, s32 y) {
    s32 i, j;

    for (i = 0; i < 3; i++) {
        HVQM4PlaneCursor* c = &cursor[i];
        s32* offset = w->plane[i].blockOffset;
        s32 dx = x >> (w->plane[i].hShift + 1);
        u8* src = c->ref + (dx + (y >> (w->plane[i].vShift + 1)) * w->plane[i].width);
        s32 scale = w->plane[i].scale;

        for (j = 0; j < scale; j++) {
            s32 off = *offset++;
            s32 width = w->plane[i].width;
            u8* dst = c->dstBuf + off;
            u8* pred = src + off;

            fn_800E2C18(dst, width, pred, width, x & 1, y & 1);
        }
    }
}

// Tag the blocks of one macroblock. Mode 1 uses a constant tag. Other modes
// include a Huffman-coded value for luma and packed chroma.
void decode_PB_cc(HVQM4Work* w, HVQM4PlaneCursor* cursor, s32 mode, s32 flag) {
    HVQM4Cell* data;
    u16* index;
    s32 i;
    u8 tag;
    s32 j;

    tag = (flag << 5) | (mode << 4);

    if (mode == 1) {
        for (i = 0; i < 3; i++) {
            s32 scale;

            data = (HVQM4Cell*)cursor[i].data;
            index = w->plane[i].blockIndex;
            scale = w->plane[i].scale;

            for (j = 0; j < scale; j++) {
                data[*index++].mode = tag;
            }
        }
    } else {
        HVQM4Cell* dataY;
        HVQM4Reader* valueReader;
        HVQM4Reader* runReader;
        s16 v;
        s32 scale;

        valueReader = &w->valueReader[0];
        runReader = &w->runReader[0];
        dataY = (HVQM4Cell*)cursor[0].data;
        index = w->plane[0].blockIndex;
        scale = w->plane[0].scale;

        for (j = 0; j < scale; j++) {
            s32 idx = *index++;

            if (cursor[0].run == 0) {
                v = decodeHuff(valueReader);
                if (v == 0) {
                    dataY[idx].mode = tag;
                    cursor[0].run = decodeSymbol(runReader);
                } else {
                    dataY[idx].mode = tag | v;
                }
            } else {
                dataY[idx].mode = tag;
                cursor[0].run--;
            }
        }
        {
            HVQM4Cell* dataU;
            HVQM4Plane* plane1;
            HVQM4Cell* dataV;
            s32 scale2;

            plane1 = &w->plane[1];
            valueReader = &w->valueReader[1];
            runReader = &w->runReader[1];
            dataU = (HVQM4Cell*)cursor[1].data;
            dataV = (HVQM4Cell*)cursor[2].data;
            index = plane1->blockIndex;
            scale2 = plane1->scale;

            for (j = 0; j < scale2; j++) {
                s32 idx = *index++;

                if (cursor[1].run == 0) {
                    v = decodeHuff(valueReader);
                    if (v == 0) {
                        dataU[idx].mode = tag;
                        dataV[idx].mode = tag;
                        cursor[1].run = decodeSymbol(runReader);
                    } else {
                        dataU[idx].mode = tag | (v & 0xF);
                        dataV[idx].mode = tag | ((v >> 4) & 0xF);
                    }
                } else {
                    dataU[idx].mode = tag;
                    dataV[idx].mode = tag;
                    cursor[1].run--;
                }
            }
        }
    }
}

// Reconstructs a predicted 4x4 luma block: motion-compensated reference plus two Huffman-coded
// corrections (a DC offset and a contrast-scaled pattern from the weighted neighbour sum).
void fn_800E3860(HVQM4Work* w, u8* dst, u8* ref, s32 stride, s32 count, u8* base, s32 blockStride,
                 s32 k, s32 xFrac, s32 yFrac) {
    s32 acc[16];
    u8 pred[16];
    s32 diff[16];
    HVQM4Reader* reader;
    u8* tbl = lbl_80328DA0;
    s32 weighted;
    s32 max;
    s32 min;
    s32 dc;
    s32 contrast;
    u8 shift;
    s32 row;
    u32 i;
    s32 mean;

    weighted = GetMCAotSum(w, acc, count - 1, base, blockStride, k);
    fn_800E2C18(pred, 4, ref, stride, xFrac, yFrac);
    mean = (pred[0] + pred[1] + pred[2] + pred[3] + pred[4] + pred[5] + pred[6] + pred[7] + pred[8] + pred[9] +
            pred[10] + pred[11] + pred[12] + pred[13] + pred[14] + pred[15] + 8) >> 4;
    max = min = diff[0] = pred[0] - mean;
    if ((diff[1] = pred[1] - mean) < min) {
        min = diff[1];
    }
    if (diff[1] > max) {
        max = diff[1];
    }
    if ((diff[2] = pred[2] - mean) < min) {
        min = diff[2];
    }
    if (diff[2] > max) {
        max = diff[2];
    }
    if ((diff[3] = pred[3] - mean) < min) {
        min = diff[3];
    }
    if (diff[3] > max) {
        max = diff[3];
    }
    if ((diff[4] = pred[4] - mean) < min) {
        min = diff[4];
    }
    if (diff[4] > max) {
        max = diff[4];
    }
    if ((diff[5] = pred[5] - mean) < min) {
        min = diff[5];
    }
    if (diff[5] > max) {
        max = diff[5];
    }
    if ((diff[6] = pred[6] - mean) < min) {
        min = diff[6];
    }
    if (diff[6] > max) {
        max = diff[6];
    }
    if ((diff[7] = pred[7] - mean) < min) {
        min = diff[7];
    }
    if (diff[7] > max) {
        max = diff[7];
    }
    if ((diff[8] = pred[8] - mean) < min) {
        min = diff[8];
    }
    if (diff[8] > max) {
        max = diff[8];
    }
    if ((diff[9] = pred[9] - mean) < min) {
        min = diff[9];
    }
    if (diff[9] > max) {
        max = diff[9];
    }
    if ((diff[10] = pred[10] - mean) < min) {
        min = diff[10];
    }
    if (diff[10] > max) {
        max = diff[10];
    }
    if ((diff[11] = pred[11] - mean) < min) {
        min = diff[11];
    }
    if (diff[11] > max) {
        max = diff[11];
    }
    if ((diff[12] = pred[12] - mean) < min) {
        min = diff[12];
    }
    if (diff[12] > max) {
        max = diff[12];
    }
    if ((diff[13] = pred[13] - mean) < min) {
        min = diff[13];
    }
    if (diff[13] > max) {
        max = diff[13];
    }
    if ((diff[14] = pred[14] - mean) < min) {
        min = diff[14];
    }
    if (diff[14] > max) {
        max = diff[14];
    }
    if ((diff[15] = pred[15] - mean) < min) {
        min = diff[15];
    }
    if (diff[15] > max) {
        max = diff[15];
    }
    reader = &w->dcReader[k];
    shift = w->shift;
    dc = ((readEscaped(w, reader) >> w->shift2) << shift) - weighted;
#ifdef __MWERKS__
    contrast = ((s32*)(tbl + 0x240))[max - min] * (readEscaped(w, reader) >> w->shift2);
#else
    // The original reaches lbl_80328FE0 from lbl_80328DA0, which lies 0x240 bytes below it.
    contrast = lbl_80328FE0[max - min] * (readEscaped(w, reader) >> w->shift2);
#endif
    for (i = 0; i < 16; i++) {
        acc[i] = dc + contrast * diff[i] + acc[i];
    }
    i = 0;
    for (row = 0; row < 4; row++) {
        dst[0] = tbl[pred[i] + (acc[i] >> shift) + 0x80];
        i++;
        dst[1] = tbl[pred[i] + (acc[i] >> shift) + 0x80];
        i++;
        dst[2] = tbl[pred[i] + (acc[i] >> shift) + 0x80];
        i++;
        dst[3] = tbl[pred[i] + (acc[i] >> shift) + 0x80];
        i++;
        dst += stride;
    }
}

// Copies a raw 4x4 block from the byte stream.
static inline void copyRaw(u8* dst, s32 stride, HVQM4Stream* stream) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            dst[j] = *stream->ptr++;
        }
        dst += stride;
    }
}

// Predicted-picture block decode: for each block of the macroblock at (x, y) either copy raw
// bytes (mode 6), motion-compensate (mode 0) or run the full residual path (fn_800E3860).
void fn_800E3E3C(HVQM4Work* w, HVQM4PlaneCursor* cursor, s32 x, s32 y) {
    u8* lumaBase = cursor->ref + ((x >> 1) - 0x20) + ((y >> 1) - 0x10) * w->plane[0].width;
    s32 i, j;

    for (i = 0; i < 3; i++) {
        HVQM4PlaneCursor* c = &cursor[i];
        u8* src = c->ref + ((x >> (w->plane[i].hShift + 1)) + (y >> (w->plane[i].vShift + 1)) * w->plane[i].width);
        u16* index = w->plane[i].blockIndex;
        s32* offset = w->plane[i].blockOffset;
        s32 scale = w->plane[i].scale;

        for (j = 0; j < scale; j++) {
            s32 idx = *index++;
            s32 off = *offset++;
            u8 mode = c->data[idx * 2 + 1] & 0xF;
            u8* dst = c->dstBuf + off;

            if (mode == 6) {
                HVQM4Stream* stream = &w->stream[i];

                copyRaw(dst, w->plane[i].width, stream);
            } else {
                u8* ref = src + off;

                if (mode == 0) {
                    fn_800E2C18(dst, w->plane[i].width, ref, w->plane[i].width, x & 1, y & 1);
                } else {
                    fn_800E3860(w, dst, ref, w->plane[i].width, mode, lumaBase, w->plane[0].width, i, x & 1, y & 1);
                }
            }
        }
    }
}

static inline u8 neighborBase(const HVQM4Cell* cell, u8 base) {
    return (cell->mode & 0x77) ? base : cell->base;
}

// Reconstructs the intra blocks of every plane from their codes.
void MCBlockDecDCNest(HVQM4Work* work, HVQM4PlaneCursor* cursors) {
    s32 i;
    HVQM4Cell* data;
    s32 width;
    s32 stride;
    u16* index;
    s32* offset;
    s32 scale;
    s32 j;
    HVQM4Work* w;
    HVQM4PlaneCursor* cursor = cursors;
    HVQM4Plane* plane = (w = work)->plane;

    for (i = 0; i < 3; i++) {
        data = (HVQM4Cell*)cursor->data;
        width = plane->width;
        stride = plane->stride;
        index = plane->blockIndex;
        offset = plane->blockOffset;
        scale = plane->scale;

        for (j = 0; j < scale; j++) {
            s32 idx = *index++;
            HVQM4Cell* code = &data[idx];
            u8 base = code->base;
            u8* dst = cursor->dstBuf + *offset++;
            u8 mode = code->mode & 0xF;

            if (mode == 0) {
                u8 upV = neighborBase(&data[idx - stride], base);
                u8 leftV = neighborBase(&code[-1], base);
                u8 rightV = neighborBase(&code[1], base);
                u8 downV = neighborBase(&data[idx + stride], base);

                WeightImBlock(dst, width, base, upV, downV, leftV, rightV);
            } else {
                IntraAotBlock(w, dst, width, base, mode, i);
            }
        }
        cursor++;
        plane++;
    }
}

// Run-length decoder of a macroblock tag: the current value and how many more macroblocks have it.
typedef struct HVQM4RunDecoder {
    int status;
    int run;
} HVQM4RunDecoder;

// Reads one run length: Huffman symbols are summed while they are 0xFF or more.
static inline s32 decodeUOvfSym(HVQM4Reader* reader) {
    s32 sum = 0;
    s32 v;

    do {
        v = decodeHuff(reader);
        sum += v;
    } while (v >= 0xFF);
    return sum;
}

// Reads the first macroblock mode and its run length.
static inline void initMCBproc(HVQM4Reader* reader, HVQM4RunDecoder* proc) {
    if (reader->ptr != NULL) {
        proc->status = getBit(reader) ? 1 : 0;
        proc->run = decodeUOvfSym(reader);
    }
}

// Returns the next predicted macroblock's mode (0 = coded blocks, 1 = motion compensation only), which
// flips when a run ends.
static inline s32 getMCBproc(HVQM4Reader* reader, HVQM4RunDecoder* proc) {
    if (proc->run == 0) {
        proc->status ^= 1;
        proc->run = decodeUOvfSym(reader);
    }
    proc->run--;
    return proc->status;
}

// Reads the first macroblock type and its run length.
static inline void initMCBtype(HVQM4Reader* reader, HVQM4RunDecoder* type) {
    if (reader->ptr != NULL) {
        s32 value = getBit(reader) ? 2 : 0;

        value |= getBit(reader) ? 1 : 0;
        type->status = value;
        type->run = decodeUOvfSym(reader);
    }
}

// Returns the next macroblock's type (0 = intra, 1 or 2 = predicted from outU or outV). When a run ends,
// one bit picks which of the other two types follows.
static inline s32 getMCBtype(HVQM4Reader* reader, HVQM4RunDecoder* type) {
    if (type->run == 0) {
        type->status = lbl_800E82D8[getBit(reader) ? 1 : 0][type->status];
        type->run = decodeUOvfSym(reader);
    }
    type->run--;
    return type->status;
}

// Resets each plane's running DC.
static inline void reset_PB_dc(HVQM4PlaneCursor* cursor) {
    s32 i;
    HVQM4PlaneCursor* c;

    for (i = 0; i < 3; i++) {
        c = &cursor[i];
        c->dc = 0x7F;
    }
}

// Adds the next escape-coded delta to each plane's running DC and stores it in the macroblock's cells.
static inline void decode_PB_dc(HVQM4Work* w, HVQM4PlaneCursor* cursor) {
    s32 i;
    s32 j;

    for (i = 0; i < 3; i++) {
        HVQM4PlaneCursor* c = &cursor[i];
        u16* index = w->plane[i].blockIndex;
        s32 scale = w->plane[i].scale;

        for (j = 0; j < scale; j++) {
            s32 idx = *index++;

            ((HVQM4Cell*)c->data)[idx].base = c->dc += readEscaped(w, &w->dcReader[i]);
        }
    }
}

// Decode reference choices, block tags and intra DC values for a predicted picture.
void fn_800E423C(HVQM4Seq* seq, HVQM4PlaneCursor* cursor) {
    HVQM4Work* w = seq->work;
    HVQM4RunDecoder proc;
    HVQM4RunDecoder type;
    s32 x;
    s32 y;

    initMCBproc(&w->tagReader[0], &proc);
    initMCBtype(&w->tagReader[1], &type);
    for (y = 0; y < seq->height; y += 8) {
        setMCTop(cursor);
        for (x = 0; x < seq->width; x += 8) {
            getMCBtype(&w->tagReader[1], &type);
            if (type.status == 0) {
                decode_PB_dc(w, cursor);
                decode_PB_cc(w, cursor, 0, type.status);
            } else {
                reset_PB_dc(cursor);
                decode_PB_cc(w, cursor, getMCBproc(&w->tagReader[0], &proc), type.status);
            }
            setMCNextBlk(cursor);
        }
        setMCDownBlk(cursor);
    }
}

// Reads one motion-vector component delta (a Huffman-coded high part plus `shift` raw low bits), adds it to
// `mv` and wraps the sum into -range .. range - 1.
static inline void getMVector(s32* mv, HVQM4Reader* reader, s32 shift) {
    s32 range = 1 << (shift + 5);
    s32 val = decodeHuff(reader) << shift;
    s32 i;
    u8 bit;

    for (i = shift - 1; i >= 0; i--) {
        bit = getBit(reader);
        val += (bit == 0 ? 0 : 1) << i;
    }
    *mv += val;
    if (*mv >= range) {
        *mv -= range * 2;
    } else if (*mv < -range) {
        *mv += range * 2;
    }
}

// Decodes a predicted picture into the three planes starting at outY / outU / outV.
void fn_800E46D4(HVQM4Seq* seq, u8* outY, u8* outU, u8* outV) {
    HVQM4Work* w = seq->work;
    HVQM4RunDecoder proc;
    HVQM4RunDecoder type;
    HVQM4PlaneCursor cursor[3];
    s32 mvx, mvy;
    s32 refSet;
    s32 x, y;
    u8 tag;

    initMCHandler(w, cursor, outY, outU, outV);
    fn_800E423C(seq, cursor);
    resetMCHandler(w, cursor, outY);
    refSet = -1;
    for (y = 0; y < seq->height; y += 8) {
        setMCTop(cursor);
        for (x = 0; x < seq->width; x += 8) {
            tag = ((HVQM4Cell*)cursor[0].data)->mode;
            // The type and mode that fn_800E423C stored in the macroblock's cells.
            type.status = (tag >> 5) & 3;
            if (type.status == 0) {
                MCBlockDecDCNest(w, cursor);
            } else {
                s32 which = type.status - 1;

                if (which != refSet) {
                    refSet = which;
                    setMCTarget(cursor, refSet);
                    mvx = mvy = 0;
                }
                getMVector(&mvx, &w->mvReader[0], w->mvShiftX[refSet]);
                getMVector(&mvy, &w->mvReader[1], w->mvShiftY[refSet]);
                proc.status = (tag >> 4) & 1;
                if (proc.status == 0) {
                    fn_800E3E3C(w, cursor, (x << 1) + mvx, (y << 1) + mvy);
                } else {
                    fn_800E32E8(w, cursor, (x << 1) + mvx, (y << 1) + mvy);
                }
            }
            setMCNextBlk(cursor);
        }
        setMCDownBlk(cursor);
    }
}

// HVQM4InitDecoder: builds the global lookup tables.
void HVQM4InitDecoder(void) {
    init_global_constants();
}

// HVQM4InitSeqObj: reads width, height and sampling factors from the 6-byte stream header.
void HVQM4InitSeqObj(HVQM4Seq* seq, u8* header) {
    seq->width = (header[0] << 8) | header[1];
    seq->height = (header[2] << 8) | header[3];
    seq->hSampling = header[4];
    seq->vSampling = header[5];
}

// HVQM4BuffSize: bytes of work buffer the sequence needs.
u32 HVQM4BuffSize(HVQM4Seq* seq) {
    s32 w4;
    s32 h4;
    s32 cw;
    s32 ch;

    w4 = seq->width / 4;
    cw = (seq->hSampling == 2) ? w4 >> 1 : w4;
    h4 = seq->height / 4;
    ch = (seq->vSampling == 2) ? h4 >> 1 : h4;

    return (((w4 + 2) * (h4 + 2) + (cw + 2) * (ch + 2) * 2) * 2) + 0x3CD0;
}

// HVQM4SetBuffer: lays the work buffer out (planes, Huffman trees, guard borders).
void HVQM4SetBuffer(HVQM4Seq* seq, HVQM4Work* buf) {
    u8* p;
    s32 i;
    s32 j;

    seq->work = buf;
    setHVQPlaneDesc(seq, 0, 1, 1);
    setHVQPlaneDesc(seq, 1, seq->hSampling, seq->vSampling);
    setHVQPlaneDesc(seq, 2, seq->hSampling, seq->vSampling);
    if ((buf->landscape = seq->width >= seq->height) != 0) {
        buf->blockW = 0x46;
        buf->blockH = 0x26;
    } else {
        buf->blockW = 0x26;
        buf->blockH = 0x46;
    }
    buf->valueReader[0].tree = buf->valueReader[1].tree = &buf->trees[3];
    buf->runReader[0].tree = buf->runReader[1].tree = &buf->trees[1];
    buf->dcReader[0].tree = buf->dcReader[1].tree = buf->dcReader[2].tree = &buf->trees[0];
    buf->dcRunReader[0].tree = buf->dcRunReader[1].tree = buf->dcRunReader[2].tree = &buf->trees[1];
    buf->weightReader[0].tree = buf->weightReader[1].tree = buf->weightReader[2].tree = &buf->trees[2];
    buf->mvReader[0].tree = buf->mvReader[1].tree = &buf->trees[4];
    buf->tagReader[0].tree = buf->tagReader[1].tree = &buf->trees[5];

    p = (u8*)buf + sizeof(HVQM4Work);
    for (i = 0; i < 3; i++) {
        HVQM4Plane* plane = &buf->plane[i];
        u8* row;

        plane->base = p;
        plane->data = p + plane->stride * 2 + 2;
        p += plane->stride * plane->rowCount * 2;
        row = plane->base;
        for (j = plane->stride; j > 0; j--) {
            row[0] = 0x7F;
            row[1] = 0xFF;
            row += 2;
        }
        row = p;
        for (j = plane->stride; j > 0; j--) {
            row[-2] = 0x7F;
            row[-1] = 0xFF;
            row -= 2;
        }
        row = plane->base + plane->stride * 2;
        for (j = plane->rowCount - 2; j > 0; j--) {
            row[0] = 0x7F;
            row[1] = 0xFF;
            row += plane->stride * 2;
        }
        row = plane->base + plane->stride * 4 - 2;
        for (j = plane->rowCount - 2; j > 0; j--) {
            row[0] = 0x7F;
            row[1] = 0xFF;
            row += plane->stride * 2;
        }
    }
}

// Big-endian 32-bit read from the picture header.
#define READ_BE32(p) (((p)[0] << 24) | ((p)[1] << 16) | ((p)[2] << 8) | (p)[3])

// Points `stream` at the data block stored at the given picture offset (size 0 = absent).
#define SETUP_STREAM(stream, data, blocks, index)                          \
    do {                                                                    \
        u8* _block = (blocks);                                              \
        _block += READ_BE32((data) + 8 + (index) * 4);                      \
        (stream)->size = READ_BE32(_block);                                 \
        if ((stream)->size == 0) {                                          \
            (stream)->ptr = (stream)->start = NULL;                         \
        } else {                                                            \
            (stream)->ptr = (stream)->start = _block + 4;                   \
        }                                                                   \
        (stream)->mask = 0;                                                 \
    } while (0)

// Reads the Huffman tree of `reader` (empty when the stream is absent).
static inline void readTree(HVQM4Reader* reader, BOOL signExtend, s32 shiftBits) {
    HVQM4Tree* tree = reader->tree;
    HVQM4Reader* stream = reader;

    lbl_803CC3F8 = signExtend;
    lbl_803CC3FC = shiftBits;
    tree->count = 0x100;
    if (stream->size != 0) {
        tree->root = (s16)_readTree(tree, stream);
    } else {
        tree->root = 0;
    }
}

// HVQM4DecodeIpic: decodes an intra picture into `out` (Y, U, V planes back to back).
void HVQM4DecodeIpic(HVQM4Seq* seq, u8* data, u8* out) {
    u8* blocks = data + 0x48;
    HVQM4Work* w = seq->work;
    s32 i;

    w->shift = data[1];
    SETUP_STREAM(&w->valueReader[0], data, blocks, 0);
    SETUP_STREAM(&w->runReader[0], data, blocks, 1);
    SETUP_STREAM(&w->valueReader[1], data, blocks, 2);
    SETUP_STREAM(&w->runReader[1], data, blocks, 3);
    SETUP_STREAM(&w->dcReader[0], data, blocks, 4);
    SETUP_STREAM(&w->weightReader[0], data, blocks, 5);
    SETUP_STREAM(&w->stream[0], data, blocks, 6);
    SETUP_STREAM(&w->dcReader[1], data, blocks, 7);
    SETUP_STREAM(&w->weightReader[1], data, blocks, 8);
    SETUP_STREAM(&w->stream[1], data, blocks, 9);
    SETUP_STREAM(&w->dcReader[2], data, blocks, 10);
    SETUP_STREAM(&w->weightReader[2], data, blocks, 11);
    SETUP_STREAM(&w->stream[2], data, blocks, 12);
    SETUP_STREAM(&w->dcRunReader[0], data, blocks, 13);
    SETUP_STREAM(&w->dcRunReader[1], data, blocks, 14);
    SETUP_STREAM(&w->dcRunReader[2], data, blocks, 15);
    readTree(&w->valueReader[0], FALSE, 0);
    readTree(&w->runReader[0], FALSE, 0);
    readTree(&w->dcReader[0], TRUE, data[0]);
    readTree(&w->weightReader[0], FALSE, 2);
    w->escapeLow = 0x7F << data[0];
    w->escapeHigh = -0x80 << data[0];
    Ipic_BasisNumDec(w);
    fn_800E10B4(w);
    MakeNest(w, (data[4] << 8) | data[5], (data[6] << 8) | data[7]);
    for (i = 0; i < 3; i++) {
        fn_800E2AB0(w, i, out);
        out += w->plane[i].pixels;
    }
}

extern void HVQM4DecodeBpic(HVQM4Seq* seq, u8* data, u8* a, u8* b, u8* c);

// HVQM4DecodePpic: a predicted picture is a B picture decode with the same reference twice.
void HVQM4DecodePpic(HVQM4Seq* seq, u8* data, u8* ref, u8* out) {
    HVQM4DecodeBpic(seq, data, ref, out, ref);
}

// HVQM4DecodeBpic: decodes a bidirectionally predicted picture from two references.
void HVQM4DecodeBpic(HVQM4Seq* seq, u8* data, u8* outY, u8* outU, u8* outV) {
    u8* blocks = data + 0x4C;
    HVQM4Work* w = seq->work;

    w->shift = data[1];
    w->shift2 = data[0];
    w->mvShiftX[0] = data[2];
    w->mvShiftY[0] = data[3];
    w->mvShiftX[1] = data[4];
    w->mvShiftY[1] = data[5];
    SETUP_STREAM(&w->valueReader[0], data, blocks, 0);
    SETUP_STREAM(&w->runReader[0], data, blocks, 1);
    SETUP_STREAM(&w->valueReader[1], data, blocks, 2);
    SETUP_STREAM(&w->runReader[1], data, blocks, 3);
    SETUP_STREAM(&w->dcReader[0], data, blocks, 4);
    SETUP_STREAM(&w->weightReader[0], data, blocks, 5);
    SETUP_STREAM(&w->stream[0], data, blocks, 6);
    SETUP_STREAM(&w->dcReader[1], data, blocks, 7);
    SETUP_STREAM(&w->weightReader[1], data, blocks, 8);
    SETUP_STREAM(&w->stream[1], data, blocks, 9);
    SETUP_STREAM(&w->dcReader[2], data, blocks, 10);
    SETUP_STREAM(&w->weightReader[2], data, blocks, 11);
    SETUP_STREAM(&w->stream[2], data, blocks, 12);
    SETUP_STREAM(&w->mvReader[0], data, blocks, 13);
    SETUP_STREAM(&w->mvReader[1], data, blocks, 14);
    SETUP_STREAM(&w->tagReader[1], data, blocks, 15);
    SETUP_STREAM(&w->tagReader[0], data, blocks, 16);
    readTree(&w->valueReader[0], FALSE, 0);
    readTree(&w->runReader[0], FALSE, 0);
    readTree(&w->dcReader[0], TRUE, data[0]);
    readTree(&w->weightReader[0], FALSE, 2);
    readTree(&w->mvReader[0], TRUE, 0);
    readTree(&w->tagReader[1], FALSE, 0);
    w->escapeLow = 0x7F << data[0];
    w->escapeHigh = -0x80 << data[0];
    fn_800E46D4(seq, outY, outU, outV);
}
