"""A second description of the files on the disc, to test platform/common/asset_swap.c against.

view(name, data) walks a file in the console's byte order and notes the type of every value. It is written on its own, in
other terms than the C code: it knows nothing of the host's order, only where each value is and how wide. View.expected
then gives the file that a little-endian host needs. docs/asset_formats.md describes the formats.
"""

from array import array
import re
import struct

BYTE_FLAGS = bytes(int(f"{value:08b}"[::-1], 2) for value in range(256))  # eight flags
BYTE_FLAG_AND_7 = bytes(value >> 7 | (value & 0x7F) << 1 for value in range(256))
BYTE_NIBBLES = bytes(value >> 4 | (value & 15) << 4 for value in range(256))
SIZES = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4}  # GXCompType
RAW, BITS = 9, 10
PATTERNS = {1: b"\x01", 2: b"\x02\x03", 4: b"\x04\x05\x06\x07"}
BLOCKS = {0: (8, 8, 4), 1: (8, 4, 8), 2: (8, 4, 8), 3: (4, 4, 16), 4: (4, 4, 16), 5: (4, 4, 16), 6: (4, 4, 32),
          8: (8, 8, 4), 9: (8, 4, 8), 10: (4, 4, 16), 14: (8, 8, 4)}  # width, height, bits of a texel


class Mismatch(Exception):
    pass


def swapped(data, size):
    values = array({2: "H", 4: "I"}[size], bytes(data))
    values.byteswap()
    return values.tobytes()


class View:
    def __init__(self, data):
        self.data = data
        self.expected = bytearray(data)
        self.types = bytearray(len(data))
        self.names = []
        self.arrays = set()  # (components, elements) of the vertex arrays
        self.other_model = 0  # copies that fit none of the file's models
        self.copies = []  # of vertex arrays, for morphs

    def mark(self, at, pattern):
        old = self.types[at:at + len(pattern)]
        if at < 0 or len(old) != len(pattern):
            raise Mismatch(f"outside the file: {at:#x}")
        if old.count(0) != len(old) and old != pattern and any(a and a != b for a, b in zip(old, pattern)):
            raise Mismatch(f"two types at {at:#x}")
        self.types[at:at + len(pattern)] = pattern

    def values(self, at, size, count):
        """Note `count` values of `size` bytes and return them."""
        if count == 0:
            return ()
        self.mark(at, PATTERNS[size] * count)
        data = self.data[at:at + size * count]
        if size > 1:
            self.expected[at:at + size * count] = swapped(data, size)
        return struct.unpack(f">{count}{'?BH?I'[size]}", data)

    def fields(self, at, layout):
        """Note a struct, for example "I2HBx": B, H, I and f as in the struct module."""
        out = []
        for count, code in re.findall(r"(\d*)([BHI])", layout):
            size, count = {"B": 1, "H": 2, "I": 4}[code], int(count or 1)
            out += self.values(at, size, count)
            at += size * count
        return out

    def u32(self, at):
        return self.values(at, 4, 1)[0]

    def u16(self, at):
        return self.values(at, 2, 1)[0]

    def u8(self, at):
        return self.values(at, 1, 1)[0]

    def raw(self, at, size):
        self.mark(at, bytes([RAW]) * size)

    def bits(self, at, table):
        self.mark(at, bytes([BITS]))
        self.expected[at] = table[self.data[at]]
        return self.data[at]

    def text(self, at):
        self.names.append(at)

    def unexplained(self):
        """Yield the places of bytes that are not 0 and have no type."""
        for at in self.names:  # some names were cut off when the files were packed: another part starts in their place
            while at < len(self.data) and self.types[at] in (0, RAW) and self.data[at]:
                self.types[at] = RAW
                at += 1
        for match in re.finditer(rb"\0+", self.types):
            data = self.data[match.start():match.end()]
            if data.count(0) != len(data):
                stripped = data.lstrip(b"\0")
                yield match.start() + len(data) - len(stripped), len(stripped.rstrip(b"\0"))


def textures(v, at):
    count = v.u16(at)
    for i in range(count):
        record = at + i * 0x20
        _, _, pixels, palette, height, width, *_ = v.fields(record, "2H2I2H4BI")
        entries, *rest = v.fields(record + 0x18, "4BH2B")[4:]
        form, mips = v.data[record + 0x1B], v.data[record + 0x1A]
        block_width, block_height, bits = BLOCKS[form]
        if palette:
            v.raw(at + palette, entries * 2)
        if pixels:
            for level in range(mips + 1):
                w, h = max(1, width >> level), max(1, height >> level)
                size = -(-w // block_width) * -(-h // block_height) * block_width * block_height * bits // 8
                v.raw(at + pixels, size)
                pixels += size


def actor(v, at):
    _, _, count, _, _, name, *_ = v.fields(at, "I2H3I2H2I")
    if name:
        v.text(at + name)
    for i in range(count):
        bone = v.fields(at + 0x20 + i * 0x1C, "5I2H2BH")
        if bone[0]:
            v.fields(at + bone[0], "2BH14I" if v.data[at + bone[0]] & 0x20 else "2BH12I")


def vertex_array(v, layout, at):
    array_at, count, _, components = v.fields(at, "IH2B")
    kind = v.data[at + 6] >> 4
    return layout + array_at if array_at else None, count, kind, components


def geometry(v, at):
    """Returns the component type of the skinned vertices."""
    _, user_size, user, count, descriptors = v.fields(at, "5I")
    if user_size:
        v.raw(at + user, user_size)
    skinned = None
    for i in range(count):
        layout, name = v.values(at + descriptors + 8 * i, 4, 2)
        layout += at
        v.text(at + name)
        positions, colors, coordinates, lighting, display, channels, *_ = v.fields(layout, "5I2BH7I")
        if positions:
            array_at, count_, kind, components = vertex_array(v, layout, layout + positions)
            v.values(array_at, SIZES[kind], count_ * components)
            v.arrays.add((components, count_))
            if components == 6:
                skinned = kind
        if colors:
            array_at, count_, kind, _ = vertex_array(v, layout, layout + colors)
            v.arrays.add((1, count_))
            v.values(array_at, {0: 2, 1: 1, 2: 1, 3: 2, 5: 1}[kind], count_ * {0: 1, 1: 3, 2: 4, 3: 1, 5: 4}[kind])
        for j in range(channels):
            channel = layout + coordinates + 0x10 * j
            array_at, count_, kind, components = vertex_array(v, layout, channel)
            v.values(array_at, SIZES[kind], count_ * components)
            v.arrays.add((components, count_))
            name, _ = v.values(channel + 8, 4, 2)
            if name:
                v.text(layout + name)
        if lighting:
            array_at, count_, kind, components = vertex_array(v, layout, layout + lighting)
            v.u32(layout + lighting + 8)
            v.arrays.add((components, count_))
            if array_at:
                for normal in range(count_) if components == 6 else ():
                    v.values(array_at + normal * 6 * SIZES[kind], SIZES[kind], 3)
                if components != 6:
                    v.values(array_at, SIZES[kind], count_ * components)
        if display:
            _, states, state_count, _ = v.fields(layout + display, "2I2H")
            for j in range(state_count):
                *_, primitives, size = v.fields(layout + states + 0x10 * j, "2BH3I")
                if primitives:
                    v.raw(layout + primitives, size)
    return skinned


def skin(v, at, kind):
    size = SIZES[kind]
    one, two, more, _, _, ones, twos, mores, _, _, flush, flush_count = v.fields(at, "3H2B7I")
    v.values(at + flush, 2, flush_count)
    for i in range(one):
        *_, source, _, _, count, shift, _, _ = v.fields(at + ones + i * 0x40, "14I2H2BH")
        v.values(at + source + shift, size, count * 6)
    for i in range(two):
        *_, source, weights, _, _, _, count, shift, _ = v.fields(at + twos + i * 0x74, "27I3H2B")
        v.values(at + source + shift, size, count * 6)
        v.values(at + weights, 1, count * 2)
    for i in range(more):
        *_, source, indices, _, weights, _, count = v.fields(at + mores + i * 0x44, "16I2H")
        v.values(at + source, size, count * 6)
        v.arrays.add((6, count))
        v.values(at + indices, 2, count)
        v.values(at + weights, 1, count)


def control_points(mode, components):
    """The sizes of one vector's interpolation data."""
    return {2: [(components, 6)], 3: [(components, 6), (2, 2)]}.get(mode, [])


def animation(v, at):
    _, sequences, _, sequence_count, track_count, key_count, user_size, _ = v.fields(at, "2I4H2I")
    if user_size:
        raise Mismatch("user data")
    for i in range(sequence_count):
        name = v.fields(at + sequences + i * 12, "2I2H")[0]
        v.text(at + name)
    tracks = at + sequences + sequence_count * 12
    keys = v.values(tracks + track_count * 16, 4, key_count * 3)
    keys_at = tracks + track_count * 16 - at
    seen = set()
    for i in range(track_count):
        _, first, count, _, quantize, has, modes, _ = v.fields(tracks + i * 16, "2I2H4B")
        size = SIZES[quantize >> 4]
        setting, extra = [], []
        if has & 2:
            setting.append((size, 7 if has & 0x20 else 3))
            extra += control_points(modes >> 2 & 3, size)
        if has & 4:
            setting.append((size, 3))
        if has & 8:
            setting.append((2, 4))
            extra += {4: [(2, 8)], 5: [(2, 10)]}.get(modes >> 4 & 7, [])
        elif has & 4:
            extra += control_points(modes >> 4 & 7, size)
        if has & 1:
            setting.append((size, 3))
            extra += control_points(modes & 3, size)
        start = (first - keys_at) // 4
        for parts, places in ((setting, keys[start + 1:start + count * 3:3]), (extra, keys[start + 2:start + count * 3:3])):
            shape = tuple(parts)
            for place in set(places):
                if place and (place, shape) not in seen:
                    seen.add((place, shape))
                    place += at
                    for part_size, part_count in shape:
                        v.values(place, part_size, part_count)
                        place += part_size * part_count


def morph_buffer(v, at, kind, components):
    """A copy of a vertex array. Its size is that of an array in one of the models, up to the next part's alignment."""
    end = at
    while end < len(v.data) and v.types[end] == 0:
        end += 1
    if kind == 3:
        components = 1  # 16-bit colours
    sizes = [2 * count * elements for count, elements in v.arrays if count == components]
    sizes = [size for size in sizes if at + size <= end and not any(v.data[at + size:end]) and end - at - size < 32]
    v.values(at, 2, max(sizes, default=end - at) // 2)
    v.other_model += not sizes


def morph(v, at):
    _, group_count, entry_count, _, groups, entries, _ = v.fields(at, "4H3I")
    for i in range(entry_count if entries else 0):
        v.u16(at + entries + i * 16)
        v.bits(at + entries + i * 16 + 2, BYTE_FLAG_AND_7)
        components = v.bits(at + entries + i * 16 + 3, BYTE_NIBBLES) >> 4
        copy = v.values(at + entries + i * 16 + 4, 4, 3)[2]
        v.copies.append((at + copy, v.data[at + entries + i * 16 + 2] & 0x7F, components))
    for i in range(group_count if groups else 0):
        slots, records, stride, first = v.fields(at + groups + i * 12, "2H2I")
        for j in range(records if slots else 0):
            record = at + first + j * stride
            v.values(record, 1, 5)
            kind = v.bits(record + 5, BYTE_FLAG_AND_7) & 0x7F
            components, size = v.values(record + 6, 1, 2)
            spans, *targets = v.values(record + 8, 4, 1 + slots)
            spans += at
            total = 0
            while count := v.u16(spans + 2):
                total += count
                v.u16(spans)
                spans += 4
            v.u16(spans)
            for target in targets:
                if kind == 3:  # 16-bit colours
                    v.values(at + target, 2, total)
                else:
                    v.values(at + target, size, total * components)


def tracks(v, at):
    count, table, categories, category_count = v.fields(at, "4I")
    lengths = v.values(at + 0x10, 4, category_count)
    for track in v.values(at + table, 4, count):
        _, keys = v.values(at + track, 2, 2)
        for key in range(at + track + 4, at + track + 4 + keys * 4, 4):
            v.mark(key, bytes([BITS] * 2))
            word = struct.unpack_from(">H", v.data, key)[0]
            flags = int(f"{word >> 12:04b}"[::-1], 2)
            struct.pack_into("<H", v.expected, key, (word & 0xFFF) << 4 | flags)
            v.values(key + 2, 1, 2)
    for category, length in zip(v.values(at + categories, 4, category_count), lengths):
        v.values(at + category, 1, length)


def keyframe(data):
    """A whole UIKeyframe for a little-endian host. Shorter ones hold its first fields."""
    v = View(data.ljust(0x50, b"\0"))
    v.fields(0, "2H2BH")
    v.bits(8, BYTE_FLAGS)
    v.bits(9, BYTE_FLAG_AND_7)
    v.fields(10, "2B8H")
    if data[4] == 2:  # a disc
        v.fields(0x1C, "2H2I")
        v.bits(0x29, BYTE_FLAG_AND_7)
        v.fields(0x2C, "3H2B4H")
    else:
        v.fields(0x1C, "4I3H2B4H4B8H")
    return v.expected


def keyframes(v, at, full_size):
    count, base_size = v.values(at, 2, 2)
    base = v.data[at + 4:at + 4 + base_size]
    record = at + 4

    def write(place, data):
        v.mark(place, bytes([RAW]) * len(data))
        v.expected[place:place + len(data)] = data

    for _ in range(count):
        kind = struct.unpack_from(">H", v.data, record)[0] & 0x7FFF
        if kind < 2:
            step = full_size if kind else base_size & ~3
            write(record, keyframe(v.data[record:record + step])[:step])
        else:
            _, _, changes, words = v.values(record, 2, 4)
            step = words * 4
            if kind == 2:
                fields = [(index * 4, 4) for index in v.values(record + 8, 2, changes)]
                place = record + step - changes * 4
            else:
                numbers = v.values(record + 8, 2, changes * 2)
                fields = list(zip(numbers[::2], numbers[1::2]))
                place = record + 8 + changes * 4
            # What the game has after it copied the changes over the first record has to be the same record, swapped.
            whole = bytearray(base.ljust(0x50, b"\0"))
            source = place
            for offset, length in fields:
                whole[4 + offset:4 + offset + length] = v.data[source:source + length]
                source += length
            host = keyframe(bytes(whole))
            patched = keyframe(base)
            for offset, length in fields:
                write(place, host[4 + offset:4 + offset + length])
                patched[4 + offset:4 + offset + length] = v.expected[place:place + length]
                place += length
            if patched[4:] != host[4:]:
                raise Mismatch(f"UI record {record:#x} cannot be swapped in place")
        record += step


def layout(v, at):
    _, _, _, words, form, elements, colors = v.fields(at, "2H2BH2I")
    table = at + elements
    count, _ = v.values(table, 4, 2)
    rows = 0
    for element in v.values(table + 8, 4, count):
        element += table
        parts, _ = v.values(element, 4, 2)
        timeline, *parts = v.values(element + 8, 4, parts & 0x7FFFFFFF)
        keys, _ = v.values(element + timeline, 2, 2)
        for i in range(keys):
            v.values(element + timeline + 4 + i * 12, 2, 6)
        for part in parts:
            part += element
            if form:
                keyframes(v, part, words * 4)
                continue
            records, _ = v.values(part, 2, 2)
            for record in range(part + 4, part + 4 + records * 0x28, 0x28):
                draw = v.bits(record, BYTE_NIBBLES) & 15
                v.bits(record + 1, BYTE_FLAGS)
                index = v.fields(record + 2, "3HI6H")[0]
                if draw == 2:
                    rows = max(rows, index + 1)
                if draw == 3:
                    v.fields(record + 0x18, "2H2IB")
                    v.bits(record + 0x25, BYTE_FLAG_AND_7)
                    v.values(record + 0x26, 1, 2)
                else:
                    v.values(record + 0x18, 2, 8)
    if not form:
        v.u32(at + colors)
        v.values(at + colors + 4, 4, rows * 4)


def collision(v, at):
    count, _ = v.values(at, 2, 2)
    boxes, *groups = v.values(at + 4, 4, count + 1)
    v.values(at + boxes, 4, count * 6)
    for group in groups:
        group += at
        while True:
            if v.data[group:group + 4] == bytes(4):  # may also be the start of the next part
                break
            _, strip, triangles = v.fields(group, "2BH")
            group += 4
            for _ in range(triangles + 2 if strip else triangles * 3):
                v.fields(group, "3I2H")
                group += 16


def text_bank(v):
    count, _ = v.values(0, 2, 2)
    v.values(4, 4, count)
    v.values(4 + count * 4, 2, (len(v.data) - 4 - count * 4) // 2)


def camera(v):
    table = 0
    while motion := v.u32(table):
        table += 4
        *_, count, times = v.fields(motion, "4B2HI")
        steps, _ = v.values(motion + times, 2, 2)
        v.values(motion + times + 4, 2, steps * 2)
        for channel in v.values(motion + 12, 4, count):
            channel += motion
            _, _, keys, kind, _, _ = v.fields(channel, "3H2BI")
            floats = (12, 13, 11)[kind]
            for i in range(keys):
                v.fields(channel + 12 + i * (4 + floats * 4), f"2H{floats}I")


def character_stats(v):
    for row in range(0, 54 * 0xA0, 0xA0):
        v.fields(row, "32BIH78B22H"[:-3])
        v.values(row + 0x74, 2, 22)
    v.raw(54 * 0xA0, len(v.data) - 54 * 0xA0)


def sound(v, words):
    offsets = v.values(0, 4, words)
    start = min(offset for offset in offsets if offset)
    v.raw(start, len(v.data) - start)


PROPS = {  # x textures, a and g a model, s its skin, n animation, m morph, t tracks, c collision, u layout
    "mario_stadium": "x ag agn agn agn agn ag m t", "bowsers_castle": "x ag ag ag ag ag ag c c c m t m t x u",
    "wario_palace": "x ag ag agn ag ag ag ag agn ag ag ag ag c c m m t m t m m m t x u",
    "yoshi_park": "x ags agn c" + " n" * 10, "peach_garden": "x ag agn ag ag ag ag ag ag c c c c m t x u",
    "dk_jungle": "x agn agn ag ags ag ag ag ag c c c m t m t n n",
    "toy_field": "x" + " ag" * 16 + " agn" * 7 + " ag ag agn ag ag agn agn" + " c" * 16,
}


def container(v, parts):
    """A table of offsets. It ends where the first part starts."""
    parts = parts.replace(" ", "")
    end = len(v.data)
    skinned = None
    for i, part in enumerate(parts):
        if i * 4 >= end:
            break
        at = v.u32(i * 4)
        if at == 0:
            continue
        end = min(end, at)
        if part == "x":
            textures(v, at)
        elif part == "g":
            skinned = geometry(v, at) or skinned  # GX_S16 or GX_F32
        elif part == "s":
            skin(v, at, skinned)
        elif part == "?":
            (tracks if 0 < struct.unpack_from(">I", v.data, at + 12)[0] < 16 else morph)(v, at)
        else:
            {"a": actor, "n": animation, "m": morph, "t": tracks, "c": collision, "u": layout}[part](v, at)


def view(name, data):
    v = View(data)
    folder, _, base = name.removesuffix(".dat").rpartition("/")
    if folder == "movie" or base == "handpose_event_set_29":
        v.raw(0, len(data))
    elif base.startswith("handpose_") or (folder, base) == ("aram/char/monty_mole", "glove_r"):
        tracks(v, 0)
    elif "char/" in folder + "/":
        if base.startswith("model"):
            container(v, "xagsm")
        elif base.startswith("anim_"):
            animation(v, 0)
        elif base == "textures":
            textures(v, 0)
        else:
            container(v, "agmt")
    elif folder == "text":
        text_bank(v)
    elif folder == "audio":
        sound(v, 8 if "songs" not in base else 1 if "practice" in base else 20)
    elif base == "menu_font_pages":
        container(v, "xxxx")
    elif base == "debug_menu_icons_5":
        container(v, "x")
        v.raw(v.u32(4), len(data) - v.u32(4))
    elif folder == "tex" or name == "stadium/previews.dat":
        if data[:4] == b"\0\0\0\x20":
            container(v, "xu")
        else:
            textures(v, 0)
    elif folder == "stadium/props":
        container(v, PROPS[base])
    elif folder == "stadium":
        container(v, "aacggxaaggxcx")
    elif folder == "hand/debug_viewer":
        container(v, "agagagag" + "?" * 60)
    elif folder == "prop/skin_test":
        container(v, "xgasn")
    elif folder in ("prop/captain_select", "prop/challenge_map") and base != "ground":
        container(v, "xagsnagagmmtt??")
    elif base in ("ball", "toy_ball"):
        container(v, "agx" * 24 + "nnxxmtmt")
    elif base == "camera_data_sets":
        camera(v)
    elif base == "character_stats_and_lineups":
        character_stats(v)
    else:
        container(v, {
            "ground": "agx" * 19 + "n" * 16, "ball_shadow": "agx" * 27 + "mtsnnnxxx", "coin": "agx", "mushroom_cup": "agx" * 4,
            "pitching_machine": "agxmt", "team_star": "xuxxagx", "chain": "ag",
            "contact_words": "xagnmmtt xagnmmmttt xagnmt xagnmt xagnmt xagnmmtt",
        }[base])
    for copy in sorted(v.copies, reverse=True):
        morph_buffer(v, *copy)
    return v
