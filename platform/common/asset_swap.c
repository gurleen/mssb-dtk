/* Byte order of the files on the disc. docs/asset_formats.md describes the formats. */
#include "asset_swap.h"
#include "C3/control.h"
#include "Dolphin/GX/GXEnum.h"
#include "Dolphin/os.h"
#include "string.h"

#ifndef LITTLE_ENDIAN_CPU

void assetToHost(void* data, u32 size, u32 diskOffset, const char* disk) { }

#else

/* ---- What each file is ---- */

typedef enum AssetKind {
    ASSET_RAW,
    ASSET_TEXTURES, /* tex/: a texture file, or a table of textures and UI layout */
    ASSET_TEXTURES_ONLY_KNOWN, /* a table whose layout has an older format that the game does not read */
    ASSET_FONT_PAGES,
    ASSET_TEXTURE_FILE,
    ASSET_ANIMATION,
    ASSET_MORPH,
    ASSET_TEXT,
    ASSET_CAMERA,
    ASSET_STATS,
    ASSET_SOUND_GROUP,
    ASSET_SONGS,
    ASSET_CHARACTER_MODEL,
    ASSET_HAND_ITEM,
    ASSET_MAP_MODEL,
    ASSET_SKIN_TEST,
    ASSET_DEBUG_HANDS,
    ASSET_STADIUM,
    ASSET_CHALLENGE_GROUND,
    ASSET_BALL_MODELS,
    ASSET_COMMON_MODELS,
    ASSET_MODEL_TRIPLE,
    ASSET_CUPS,
    ASSET_PITCHING_MACHINE,
    ASSET_TEAM_STAR,
    ASSET_CONTACT_WORDS,
    ASSET_CHAIN,
    ASSET_PROPS_MARIO_STADIUM,
    ASSET_PROPS_BOWSERS_CASTLE,
    ASSET_PROPS_WARIO_PALACE,
    ASSET_PROPS_YOSHI_PARK,
    ASSET_PROPS_PEACH_GARDEN,
    ASSET_PROPS_DK_JUNGLE,
    ASSET_PROPS_TOY_FIELD,
} AssetKind;

/* Files that start with a table of offsets. One letter for each entry:
 * x textures, a actor layout, g geometry, s skin of the last geometry that has skinned vertices, n animation bank, m morph or track file,
 * c collision, u UI layout, r a part that stays as it is. */
#define X4(s)  s s s s
#define X8(s)  X4(s) X4(s)
#define X16(s) X8(s) X8(s)

static const char* const containerParts[] = {
    [ASSET_TEXTURES] = "xu",
    [ASSET_TEXTURES_ONLY_KNOWN] = "xr",
    [ASSET_FONT_PAGES] = "xxxx",
    [ASSET_SONGS] = X16("r") X4("r"),
    [ASSET_CHARACTER_MODEL] = "xagsm",
    [ASSET_HAND_ITEM] = "agmm",
    [ASSET_MAP_MODEL] = "xagsnagagmmmmmm",
    [ASSET_SKIN_TEST] = "xgasn",
    [ASSET_DEBUG_HANDS] = X4("ag") X16("m"),
    [ASSET_STADIUM] = "aacggxaaggxcx",
    [ASSET_CHALLENGE_GROUND] = X16("agx") "agxagxagx" X16("n"),
    [ASSET_BALL_MODELS] = X16("agx") X8("agx") "nnxxmmmm",
    [ASSET_COMMON_MODELS] = X16("agx") X8("agx") "agxagxagx" "mmsnnnxxx",
    [ASSET_MODEL_TRIPLE] = "agx",
    [ASSET_CUPS] = X4("agx"),
    [ASSET_PITCHING_MACHINE] = "agxmm",
    [ASSET_TEAM_STAR] = "xuxxagx",
    [ASSET_CONTACT_WORDS] = "xagnmmmm" "xagnmmmmmm" "xagnmm" "xagnmm" "xagnmm" "xagnmmmm",
    [ASSET_CHAIN] = "ag",
    /* The lists in src/game/stadium/sta_c0.c to sta_c6.c. */
    [ASSET_PROPS_MARIO_STADIUM] = "x" "ag" X4("agn") "ag" "mm",
    [ASSET_PROPS_BOWSERS_CASTLE] = "x" X4("ag") "agag" "ccc" "mmmm" "xu",
    [ASSET_PROPS_WARIO_PALACE] = "x" "agag" "agn" X4("ag") "agn" X4("ag") "cc" "mmmmmmmmm" "xu",
    [ASSET_PROPS_YOSHI_PARK] = "x" "ags" "agn" "c" X8("n") "nn",
    [ASSET_PROPS_PEACH_GARDEN] = "x" "ag" "agn" X4("ag") "agag" "cccc" "mm" "xu",
    [ASSET_PROPS_DK_JUNGLE] = "x" "agn" "agn" "ag" "ags" X4("ag") "ccc" "mmmm" "nn",
    [ASSET_PROPS_TOY_FIELD] = "x" X16("ag") X4("agn") "agnagnagn" "agag" "agn" "agag" "agnagn" X16("c"),
};

typedef struct AssetType {
    u32 diskOffset;
    AssetKind kind;
} AssetType;

/* Written by tools/gen_asset_types.py, in the order of the offsets. */
static const AssetType assetTypes[] = {
#include "asset_types.inc"
};

/* ---- Single values ---- */

#define MAX_FILE_SIZE 0x480000

static struct {
    u8* data;
    u32 size, diskOffset;
    /* One bit for each byte that is done. Files share parts: many animation keys point at the same values. */
    u32 done[MAX_FILE_SIZE / 32];
} asset;

static void fail(const char* why, u32 at) {
    OSPanic("asset_swap.c", __LINE__, "%s at %x of the file at %x\n", why, at, asset.diskOffset);
    __builtin_trap();
}

/* Marks a value as done. Returns whether it was done before. */
static BOOL claim(u32 at, u32 bytes) {
    u32 before = 0;
    u32 i;

    if (at > asset.size || bytes > asset.size - at) {
        fail("Offset outside the file", at);
    }
    for (i = at; i < at + bytes; i++) {
        before += asset.done[i / 32] >> i % 32 & 1;
        asset.done[i / 32] |= 1u << i % 32;
    }
    if (before != 0 && before != bytes) {
        fail("Two kinds of value", at);
    }
    return before != 0;
}

/* Convert the value on the first call. Return it in host order on every call. */
static u32 word(u32 at) {
    BOOL done = claim(at, 4);
    u32 value;

    memcpy(&value, asset.data + at, 4);
    if (!done) {
        value = BE32(value);
        memcpy(asset.data + at, &value, 4);
    }
    return value;
}

static u16 half(u32 at) {
    BOOL done = claim(at, 2);
    u16 value;

    memcpy(&value, asset.data + at, 2);
    if (!done) {
        value = BE16(value);
        memcpy(asset.data + at, &value, 2);
    }
    return value;
}

static u8 byte(u32 at) {
    if (at >= asset.size) {
        fail("Offset outside the file", at);
    }
    return asset.data[at];
}

static void words(u32 at, u32 count) {
    for (; count != 0; count--, at += 4) {
        word(at);
    }
}

static void halves(u32 at, u32 count) {
    for (; count != 0; count--, at += 2) {
        half(at);
    }
}

/* An array of components of a GXCompType. */
static void components(u32 at, u32 type, u32 count) {
    switch (type) {
    case GX_U8:
    case GX_S8:
        break;
    case GX_U16:
    case GX_S16:
        halves(at, count);
        break;
    case GX_F32:
        words(at, count);
        break;
    default:
        fail("Unknown component type", at);
    }
}

/*
 * Bit-fields within a byte. `widths` lists them from the top bit down, as the console has them, one hex digit each,
 * the first in the highest digit. Clang counts from the bottom bit, so the fields change their order. Only name access
 * works on both. The exception is the type word of a UI record, which the game also reads as a u16: it stays a plain
 * u16, and UIRecordFlags in src/main/ui/ui_draw.c has to find `chained` in its top bit.
 */
static void assetBits(u32 at, u32 widths) {
    u32 value = byte(at);
    u32 out = 0, from = 8, to = 0;
    int shift;

    if (claim(at, 1)) {
        return;
    }
    for (shift = 28; shift >= 0; shift -= 4) {
        u32 width = widths >> shift & 0xF;
        from -= width;
        out |= (value >> from & ((1u << width) - 1)) << to;
        to += width;
    }
    asset.data[at] = out;
}

#define BITS_FLAGS    0x11111111 /* eight flags */
#define BITS_FLAG     0x17       /* a flag and the rest */
#define BITS_NIBBLES  0x44

/* ---- Textures ---- */

static void swapTextures(u32 at) {
    u32 count = half(at);
    u32 i;

    for (i = 0; i < count; i++, at += 0x20) {
        halves(at, 2); /* index (the count in the first record), unk2 */
        words(at + 4, 2); /* pixels, tlut */
        halves(at + 0xC, 2); /* height, width */
        word(at + 0x14); /* lodBias */
        half(at + 0x1C); /* tlutEntries */
    }
}

/* ---- Character Pipeline ---- */

static void swapActorLayout(u32 base) {
    u32 count, bone, i;

    word(base); /* version */
    half(base + 4);
    count = half(base + 6);
    words(base + 8, 3); /* hierarchy, geoPaletteName */
    halves(base + 0x14, 2);
    words(base + 0x18, 2); /* userDataSize (always 0), userData */
    for (i = 0; i < count; i++) {
        u32 control;

        bone = base + 0x20 + i * 0x1C;
        control = word(bone);
        words(bone + 4, 4); /* branch */
        halves(bone + 0x14, 2);
        half(bone + 0x1A);
        if (control != 0) {
            half(base + control + 2);
            words(base + control + 4, byte(base + control) & CTRL_SCALE_QUAT ? 14 : 12);
        }
    }
}

/* Array, number of elements, component type and components of a vertex attribute. */
static void swapVertexArray(u32 layout, u32 at, BOOL isNormal) {
    u32 array = word(at);
    u32 count = half(at + 4);
    u32 perElement = byte(at + 7);

    count *= perElement;
    if (isNormal && perElement == 6 && count != 0) {
        count -= 3; /* this array starts at the first normal, among the positions of a skinned model */
    }
    if (array != 0) {
        components(layout + array, byte(at + 6) >> 4, count);
    }
}

/* Sets skinType, the component type of the skinned vertices, if it has any. */
static void swapGeometry(u32 base, s32* skinType) {
    u32 count, descriptors, i, j;

    words(base, 3);
    count = word(base + 0xC);
    descriptors = base + word(base + 0x10);
    for (i = 0; i < count; i++) {
        u32 layout = base + word(descriptors + i * 8);
        u32 positions = word(layout);
        u32 colors = word(layout + 4);
        u32 textures = word(layout + 8);
        u32 lighting = word(layout + 0xC);
        u32 display = word(layout + 0x10);

        word(descriptors + i * 8 + 4); /* name */
        half(layout + 0x16);
        words(layout + 0x18, 7); /* unk18 and the box. The code copies the box as floats */
        if (positions != 0) {
            positions += layout;
            swapVertexArray(layout, positions, FALSE);
            if (byte(positions + 7) == 6) {
                *skinType = byte(positions + 6) >> 4;
            }
        }
        if (colors != 0) {
            u32 array, elements;

            colors += layout;
            array = word(colors);
            elements = half(colors + 4);
            switch (byte(colors + 6) >> 4) {
            case GX_RGB565:
            case GX_RGBA4:
                halves(layout + array, elements);
                break;
            }
        }
        for (j = 0; textures != 0 && j < byte(layout + 0x14); j++) {
            swapVertexArray(layout, layout + textures + j * 0x10, FALSE);
            words(layout + textures + j * 0x10 + 8, 2); /* name, palette */
        }
        if (lighting != 0) {
            swapVertexArray(layout, layout + lighting, TRUE);
            word(layout + lighting + 8); /* ambientPercentage */
        }
        if (display != 0) {
            u32 states, stateCount;

            display += layout;
            word(display); /* primitiveBank */
            states = layout + word(display + 4);
            stateCount = half(display + 8);
            half(display + 0xA);
            for (j = 0; j < stateCount; j++, states += 0x10) {
                half(states + 2);
                words(states + 4, 3); /* setting, primitiveList, listSize. The list itself stays */
            }
        }
    }
}

/* Vertex runs of 6 components: a position and a normal. */
static void swapSkin(u32 base, s32 type) {
    u32 oneBone, twoBones, moreBones, counts[3];
    u32 i, at;

    if (type < 0) {
        fail("Skin without a skinned model", base);
    }
    for (i = 0; i < 3; i++) {
        counts[i] = half(base + i * 2);
    }
    oneBone = base + word(base + 8);
    twoBones = base + word(base + 0xC);
    moreBones = base + word(base + 0x10);
    words(base + 0x14, 2); /* skBzeroBase, skBzeroSize */
    at = word(base + 0x1C);
    halves(base + at, word(base + 0x20)); /* flushIndices */

    for (i = 0; i < counts[0]; i++, oneBone += 0x40) {
        words(oneBone, 14); /* matrix, vertSrc, vertDst */
        halves(oneBone + 0x38, 2);
        half(oneBone + 0x3E);
        components(base + word(oneBone + 0x30) + byte(oneBone + 0x3C), type, half(oneBone + 0x3A) * 6);
    }
    for (i = 0; i < counts[1]; i++, twoBones += 0x74) {
        words(twoBones, 27); /* two matrices, vertSrc, weights (bytes), vertDst */
        halves(twoBones + 0x6C, 3);
        components(base + word(twoBones + 0x60) + byte(twoBones + 0x72), type, half(twoBones + 0x70) * 6);
    }
    for (i = 0; i < counts[2]; i++, moreBones += 0x44) {
        words(moreBones, 16); /* matrix, vertSrc, vertIndices, vertDst, weights (bytes) */
        halves(moreBones + 0x40, 2);
        components(base + word(moreBones + 0x30), type, half(moreBones + 0x42) * 6);
        halves(base + word(moreBones + 0x34), half(moreBones + 0x42));
    }
}

/* Values of ANIMAnimTrack.animType and interpolationType, from libs/C3/src/anim/animPipe.c. */
enum { TRACK_TRANSLATION = 1, TRACK_SCALE = 2, TRACK_EULER = 4, TRACK_QUATERNION = 8, TRACK_SCALE_QUATERNION = 0x20 };
enum { KEY_BEZIER = 2, KEY_HERMITE = 3, KEY_SQUAD = 4, KEY_SQUAD_EASE = 5 };

/* The interpolation data of one vector: the control points before and after the key, and two s16 to ease with. */
static u32 swapControlPoints(u32 at, u32 mode, u32 type, u32 componentSize) {
    if (mode == KEY_BEZIER || mode == KEY_HERMITE) {
        components(at, type, 6);
        at += 6 * componentSize;
    }
    if (mode == KEY_HERMITE) {
        halves(at, 2);
        at += 4;
    }
    return at;
}

static void swapAnimation(u32 base) {
    static const u8 sizes[] = { [GX_U8] = 1, [GX_S8] = 1, [GX_U16] = 2, [GX_S16] = 2, [GX_F32] = 4 };
    u32 sequenceCount, trackCount, keyCount, at, track, i, j;

    words(base, 2);
    half(base + 8);
    sequenceCount = half(base + 0xA);
    trackCount = half(base + 0xC);
    keyCount = half(base + 0xE);
    words(base + 0x10, 2);
    /* The loader takes the three tables to follow each other, too. */
    at = base + 0x18;
    for (i = 0; i < sequenceCount; i++, at += 0xC) {
        words(at, 2);
        halves(at + 8, 2);
    }
    track = at;
    words(track + trackCount * 0x10, keyCount * 3);
    for (i = 0; i < trackCount; i++, track += 0x10) {
        u32 keys = base + word(track + 4);
        u32 frames = half(track + 8);
        u32 type = byte(track + 0xC) >> 4;
        u32 has = byte(track + 0xD);
        u32 modes = byte(track + 0xE);
        u32 size;

        word(track);
        half(track + 0xA);
        if (type >= sizeof(sizes)) {
            fail("Unknown component type", track);
        }
        size = sizes[type];
        for (j = 0; j < frames; j++, keys += 0xC) {
            u32 setting = base + word(keys + 4);
            u32 extra = word(keys + 8);

            if (has & TRACK_SCALE) {
                u32 count = has & TRACK_SCALE_QUATERNION ? 7 : 3;
                components(setting, type, count);
                setting += count * size;
            }
            if (has & TRACK_EULER) {
                components(setting, type, 3);
                setting += 3 * size;
            }
            if (has & TRACK_QUATERNION) {
                halves(setting, 4);
                setting += 8;
            }
            if (has & TRACK_TRANSLATION) {
                components(setting, type, 3);
            }
            if (extra != 0) {
                u32 rotation = modes >> 4 & 7;

                extra += base;
                if (has & TRACK_SCALE) {
                    extra = swapControlPoints(extra, modes >> 2 & 3, type, size);
                }
                if (has & TRACK_QUATERNION) {
                    u32 count = rotation == KEY_SQUAD ? 8 : rotation == KEY_SQUAD_EASE ? 10 : 0;
                    halves(extra, count);
                    extra += count * 2;
                } else if (has & TRACK_EULER) {
                    extra = swapControlPoints(extra, rotation, type, size);
                }
                if (has & TRACK_TRANSLATION) {
                    swapControlPoints(extra, modes & 3, type, size);
                }
            }
        }
    }
}

/* ---- Morphs ---- */

static void swapTrackFile(u32 base) {
    u32 trackCount = word(base);
    u32 tracks = base + word(base + 4);
    u32 categories = base + word(base + 8);
    u32 categoryCount = word(base + 0xC);
    u32 i, j;

    words(base + 0x10, categoryCount); /* the lengths of the lists. Nothing reads them */
    words(categories, categoryCount); /* each a list of s8 */
    for (i = 0; i < trackCount; i++) {
        u32 track = base + word(tracks + i * 4);
        u32 keyCount = half(track + 2);

        half(track);
        for (j = 0; j < keyCount; j++) {
            /* MorphKey: four flags and a time of 12 bits, then two bytes. */
            u32 at = track + 4 + j * 4;
            u16 value = byte(at) << 8 | byte(at + 1);

            if (!claim(at, 2)) {
                value = value >> 15 | (value >> 14 & 1) << 1 | (value >> 13 & 1) << 2 | (value >> 12 & 1) << 3 | value << 4;
                memcpy(asset.data + at, &value, 2);
            }
        }
    }
}

/* `end` is where the file ends. */
static void swapMorphFile(u32 base, u32 end) {
    u32 groupCount, entryCount, groups, entries, i, j, k;

    half(base);
    groupCount = half(base + 2);
    entryCount = half(base + 4);
    half(base + 6);
    groups = word(base + 8);
    entries = word(base + 0xC);
    word(base + 0x10); /* set at run time */
    for (i = 0; entries != 0 && i < entryCount; i++) {
        u32 entry = base + entries + i * 0x10;

        half(entry);
        assetBits(entry + 2, BITS_FLAG); /* select, kind */
        assetBits(entry + 3, BITS_NIBBLES); /* comps, compSize */
        words(entry + 4, 3); /* current, buf */
    }
    /* buf[1] is a copy of the vertex array for the second draw buffer. The number of elements is in the model, but the
     * copies are the last thing in the file, and all have components of 2 bytes. */
    for (i = 0; entries != 0 && i < entryCount; i++) {
        u32 from = word(base + entries + i * 0x10 + 0xC);
        u32 to = end - base;

        if (byte(base + entries + i * 0x10 + 3) >> 4 != 2) { /* compSize has moved up */
            fail("Unknown component size", base + entries + i * 0x10);
        }
        for (j = 0; j < entryCount; j++) {
            u32 other = word(base + entries + j * 0x10 + 0xC);
            if (other > from && other < to) {
                to = other;
            }
        }
        halves(base + from, (to - from) / 2);
    }
    for (i = 0; groups != 0 && i < groupCount; i++) {
        u32 group = base + groups + i * 0xC;
        u32 slotCount = half(group);
        u32 recordCount = half(group + 2);
        u32 stride = word(group + 4);
        u32 record = base + word(group + 8);

        if (slotCount == 0) {
            continue;
        }
        for (j = 0; j < recordCount; j++, record += stride) {
            u32 bytes = byte(record + 6) * byte(record + 7);
            u32 span = base + word(record + 8);
            u32 elements = 0;
            u32 kind = byte(record + 5);
            BOOL isColor;

            /* The byte has moved if two groups share the record. */
            if (asset.done[(record + 5) / 32] >> (record + 5) % 32 & 1) {
                kind = kind >> 1;
            } else {
                kind = kind & 0x7F;
            }
            isColor = kind == 3; /* RGBA4: a u16, but 2 components of 1 byte */
            assetBits(record + 5, BITS_FLAG); /* gated, kind */
            do {
                half(span);
                elements += half(span + 2);
                span += 4;
            } while (half(span - 2) != 0);
            for (k = 0; k < slotCount; k++) {
                u32 keyData = base + word(record + 0xC + k * 4);

                if (isColor || byte(record + 7) == 2) {
                    halves(keyData, elements * bytes / 2);
                } else if (byte(record + 7) == 4) {
                    words(keyData, elements * bytes / 4);
                }
            }
        }
    }
}

/* ---- User interface ---- */

/* The type of the value at an offset of a UIKeyframe: 0 one byte, 1 bit-fields, 2 or 4 bytes. */
static u32 keyframeField(u32 offset, BOOL isDisc) {
    if (offset < 4 || (offset >= 6 && offset < 8) || (offset >= 0xC && offset < 0x1C)) {
        return 2; /* type, time; textureIndex; scale to discZ */
    }
    if (offset == 8 || offset == 9) {
        return 1;
    }
    if (offset < 0x1C) {
        return 0;
    }
    if (offset < 0x20) {
        return isDisc ? 2 : 4;
    }
    if (offset < 0x28) {
        return 4; /* colors */
    }
    if (offset < 0x2C) {
        return !isDisc ? 4 : offset == 0x29 ? 1 : 0;
    }
    if (offset < 0x32 || (offset >= 0x34 && offset < 0x3C) || (offset >= 0x40 && offset < 0x50)) {
        return 2; /* rot, pathPoints, rect */
    }
    return 0;
}

/* Bytes `from` to `to` of a UIKeyframe, which are stored at `at`. */
static void swapKeyframe(u32 at, u32 from, u32 to, BOOL isDisc) {
    while (from < to) {
        u32 size = 1;

        switch (keyframeField(from, isDisc)) {
        case 1:
            assetBits(at, from == 8 ? BITS_FLAGS : BITS_FLAG);
            break;
        case 2:
            half(at);
            size = 2;
            break;
        case 4:
            word(at);
            size = 4;
            break;
        }
        at += size;
        from += size;
    }
    if (from != to) {
        fail("Part of a value", at);
    }
}

#define KEYFRAME_MODE 4
#define UI_MODE_DISC  2

/* The records of a part. Types 2 and 3 hold only what differs from the first record. A changed word gets the bytes
 * that the field has in memory, so the game's own code puts the record together. The first pass looks for a disc,
 * whose fields differ from the ones of a sprite, and the second one swaps. */
static void swapKeyframes(u32 part, u32 fullSize) {
    u32 count = half(part);
    u32 baseSize = half(part + 2);
    BOOL isDisc = FALSE;
    u32 pass, i, j;

    for (pass = 0; pass < 2; pass++) {
        u32 record = part + 4;

        for (i = 0; i < count; i++) {
            u32 step, changes, value;

            switch (half(record) & 0x7FFF) {
            case 0:
                step = baseSize & ~3;
                goto whole;
            case 1:
                step = fullSize;
            whole:
                if (pass != 0) {
                    swapKeyframe(record, 0, step, isDisc);
                } else if (byte(record + KEYFRAME_MODE) == UI_MODE_DISC) {
                    isDisc = TRUE;
                }
                break;
            case 2: /* numbers of words, counted from offset 4, and the words at the end */
                half(record + 2);
                changes = half(record + 4);
                step = half(record + 6) * 4;
                value = record + step - changes * 4;
                for (j = 0; j < changes; j++, value += 4) {
                    u32 field = half(record + 8 + j * 2) * 4 + 4;

                    if (pass != 0) {
                        swapKeyframe(value, field, field + 4, isDisc);
                    } else if (field == KEYFRAME_MODE && byte(value) == UI_MODE_DISC) {
                        isDisc = TRUE;
                    }
                }
                break;
            case 3: /* offsets and lengths, counted from offset 4, then the bytes */
                half(record + 2);
                changes = half(record + 4);
                step = half(record + 6) * 4;
                value = record + 8 + changes * 4;
                for (j = 0; j < changes; j++) {
                    u32 field = half(record + 8 + j * 4) + 4;
                    u32 length = half(record + 0xA + j * 4);

                    if (pass != 0) {
                        swapKeyframe(value, field, field + length, isDisc);
                    } else if (field == KEYFRAME_MODE && length != 0 && byte(value) == UI_MODE_DISC) {
                        isDisc = TRUE;
                    }
                    value += length;
                }
                break;
            default:
                fail("Unknown UI record", record);
                return;
            }
            record += step;
        }
    }
}

#define UI_DRAW_OP_DISC 3

static void swapAnimRecords(u32 part) {
    u32 count = half(part);
    u32 record = part + 4;

    half(part + 2);
    for (; count != 0; count--, record += 0x28) {
        BOOL isDisc = (byte(record) & 0xF) == UI_DRAW_OP_DISC;

        assetBits(record, BITS_NIBBLES); /* renderMode, drawOp */
        assetBits(record + 1, BITS_FLAGS);
        halves(record + 2, 3); /* index, pos */
        word(record + 8); /* color */
        halves(record + 0xC, 6); /* time, rot, scale, pivot */
        if (isDisc) {
            halves(record + 0x18, 2);
            words(record + 0x1C, 2);
            assetBits(record + 0x25, BITS_FLAG);
        } else {
            halves(record + 0x18, 8);
        }
    }
}

static void swapUILayout(u32 base) {
    u32 fullSize = byte(base + 5) * 4;
    u32 format, table, elementCount, colorTable, rows = 0, i, j;

    halves(base, 2);
    format = half(base + 6);
    table = base + word(base + 8);
    colorTable = word(base + 0xC);
    elementCount = word(table);
    word(table + 4);
    for (i = 0; i < elementCount; i++) {
        u32 element = table + word(table + 8 + i * 4);
        u32 partCount = word(element) & 0x7FFFFFFF;
        u32 timeline = element + word(element + 8);

        word(element + 4);
        for (j = half(timeline); j != 0; j--) {
            halves(timeline + 4 + (j - 1) * 0xC, 6); /* time, endAction, payload */
        }
        half(timeline + 2);
        for (j = 1; j < partCount; j++) {
            u32 part = element + word(element + 8 + j * 4);

            if (format == 0) {
                u32 count = half(part);
                u32 record = part + 4;
                u32 k;

                swapAnimRecords(part);
                for (k = 0; k < count; k++, record += 0x28) {
                    if (byte(record) >> 4 == 2 && half(record + 2) >= rows) { /* drawOp has moved up */
                        rows = half(record + 2) + 1;
                    }
                }
            } else {
                swapKeyframes(part, fullSize);
            }
        }
    }
    if (format == 0) { /* the table's size is only known from its use. 4 colours in a row */
        word(base + colorTable);
        words(base + colorTable + 4, rows * 4);
    }
}

/* ---- Others ---- */

static void swapTextBank(u32 base) {
    u32 count = half(base);
    u32 at = base + 4 + count * 4;

    half(base + 2);
    words(base + 4, count);
    halves(at, (asset.size - at) / 2); /* only strings of u16 follow */
}

static void swapCollision(u32 base) {
    u32 count = half(base);
    u32 i;

    half(base + 2);
    words(base + word(base + 4), count * 6); /* boxes */
    for (i = 0; i < count; i++) {
        u32 group = base + word(base + 8 + i * 4);

        /* The 0 at the end may also be the start of the next part, so it is not claimed. */
        while ((byte(group + 2) | byte(group + 3)) != 0) {
            u32 triangles = half(group + 2);
            u32 vertices = byte(group + 1) != 0 ? triangles + 2 : triangles * 3;

            for (group += 4; vertices != 0; vertices--, group += 0x10) {
                words(group, 3);
                halves(group + 0xC, 2);
            }
        }
    }
}

/* The game copies a motion before it relocates it, so this must run on the file and not on the copy. */
static void swapCameraMotions(void) {
    static const u8 keySizes[] = { 0x34, 0x38, 0x30 };
    u32 entry, motion;

    for (entry = 0; (motion = word(entry)) != 0; entry += 4) {
        u32 trackCount, stream, i;

        half(motion + 4);
        trackCount = half(motion + 6);
        stream = motion + word(motion + 8);
        half(stream + 2);
        halves(stream + 4, half(stream) * 2);
        for (i = 0; i < trackCount; i++) {
            u32 channel = motion + word(motion + 0xC + i * 4);
            u32 keys = half(channel + 4);
            u32 type = byte(channel + 6);
            u32 key = channel + 0xC;

            halves(channel, 2);
            word(channel + 8);
            if (type >= sizeof(keySizes)) {
                fail("Unknown camera channel", channel);
            }
            for (; keys != 0; keys--, key += keySizes[type]) {
                halves(key, 2);
                words(key + 4, keySizes[type] / 4 - 1);
            }
        }
    }
}

#define STATS_CHARACTERS 54

static void swapStats(void) {
    u32 i;

    for (i = 0; i < STATS_CHARACTERS; i++) {
        word(i * 0xA0 + 0x20); /* FieldingStats */
        half(i * 0xA0 + 0x24); /* CharID */
        halves(i * 0xA0 + 0x74, 22); /* UnusedShorts */
    }
}

static void swapPart(char part, u32 at, u32 end, s32* skinType) {
    switch (part) {
    case 'x':
        swapTextures(at);
        break;
    case 'a':
        swapActorLayout(at);
        break;
    case 'g':
        swapGeometry(at, skinType);
        break;
    case 's':
        swapSkin(at, *skinType);
        break;
    case 'n':
        swapAnimation(at);
        break;
    case 'm': {
        /* The two files always travel together. The last word of the header is the number of categories, at most 6,
         * or an offset. */
        u32 last = byte(at + 0xC) << 24 | byte(at + 0xD) << 16 | byte(at + 0xE) << 8 | byte(at + 0xF);

        if (last != 0 && last < 0x10) {
            swapTrackFile(at);
        } else {
            swapMorphFile(at, end);
        }
        break;
    }
    case 'c':
        swapCollision(at);
        break;
    case 'u':
        swapUILayout(at);
        break;
    }
}

static void swapContainer(AssetKind kind) {
    const char* parts = containerParts[kind];
    u32 tableEnd = asset.size; /* the first part */
    s32 skinType = -1;
    u32 count, i, j;

    for (count = 0; parts[count] != '\0' && count * 4 < tableEnd; count++) {
        u32 offset = word(count * 4);

        if (offset != 0 && offset < tableEnd) {
            tableEnd = offset;
        }
    }
    for (i = 0; i < count; i++) {
        u32 end = asset.size;
        u32 offset = word(i * 4);

        if (offset == 0) {
            if (kind == ASSET_CHARACTER_MODEL) {
                break;
            }
            continue;
        }
        for (j = 0; j < count; j++) {
            if (word(j * 4) > offset && word(j * 4) < end) {
                end = word(j * 4);
            }
        }
        swapPart(parts[i], offset, end, &skinType);
    }
}

static AssetKind assetKind(u32 diskOffset) {
    u32 low = 0;
    u32 high = ARRAY_SIZE(assetTypes);

    while (low < high) {
        u32 middle = (low + high) / 2;

        if (assetTypes[middle].diskOffset < diskOffset) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (low == ARRAY_SIZE(assetTypes) || assetTypes[low].diskOffset != diskOffset) {
        fail("Unknown file", 0);
    }
    return assetTypes[low].kind;
}

void assetToHost(void* data, u32 size, u32 diskOffset, const char* disk) {
    AssetKind kind;
    s32 skinType = -1;

    if (disk[0] != 'Z') {
        return; /* aaaa.dat holds only code */
    }
    asset.data = data;
    asset.size = size;
    asset.diskOffset = diskOffset;
    kind = assetKind(diskOffset);
    if (kind == ASSET_RAW) {
        return;
    }
    if (size > MAX_FILE_SIZE) {
        fail("File too large", size);
    }
    memset(asset.done, 0, (size + 31) / 32 * 4);

    switch (kind) {
    case ASSET_TEXTURES:
        /* The table's first part follows its 0x20 bytes. A texture file starts with a count that is not 0. */
        if (byte(0) != 0 || byte(1) != 0) {
            swapTextures(0);
        } else {
            swapContainer(kind);
        }
        break;
    case ASSET_TEXTURE_FILE:
        swapTextures(0);
        break;
    case ASSET_ANIMATION:
        swapAnimation(0);
        break;
    case ASSET_MORPH:
        swapPart('m', 0, size, &skinType);
        break;
    case ASSET_TEXT:
        swapTextBank(0);
        break;
    case ASSET_CAMERA:
        swapCameraMotions();
        break;
    case ASSET_STATS:
        swapStats();
        break;
    case ASSET_SOUND_GROUP:
        words(0, 8);
        break;
    default:
        swapContainer(kind);
        break;
    }
}

#endif
