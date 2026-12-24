"""Memory cards for reference.py: the bytes that a script asks for, and the CARD functions of the original program.
cards.mjs makes the same bytes for run.mjs, and platform/headless/card.c has the same functions: keep them alike. See README.md."""

import binascii
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
BLOCK, SYSTEM, LAST_BLOCK = 0x2000, 5, 0xFFFF
MEGABIT = 0x20000
FILES, ENTRY = 127, 0x40
GAME = b"GYQE01"
TICKS_PER_SECOND = 40500000
READY, BUSY, NOCARD, NOFILE, BROKEN, EXIST, NOENT, INSSPACE, NOPERM, LIMIT, NAMETOOLONG, ENCODING, FATAL_ERROR = (
    0, -1, -3, -4, -6, -7, -8, -9, -10, -11, -12, -13, -128)
PUBLIC = 4
FORMATTED = 0x8000012345678  # when the cards made here were formatted, which gives the serial number. 0 would give 0, which the game takes for no card.
SAVE, SLOTS, SLOT = 0x3000, 0x5F8, 0x450C  # the SaveImage in the file, and the Challenge slots in it: main/mcard/save.h
SCOUT_FLAG_TABLES = range(0x801094E4, 0x801094E4 + 0x604)


def get16(data, at):
    return data[at] << 8 | data[at + 1]


def put16(data, at, value):
    struct.pack_into(">H", data, at, value & 0xFFFF)


def checksum(data, start, size, place, store=False):
    """Write the sum and its inverse of size bytes at start, or test them."""
    numbers = struct.unpack_from(f">{size // 2}H", data, start)
    total = sum(numbers)
    found = struct.pack(">2H", *(0 if value == 0xFFFF else value for value in (total & 0xFFFF, (len(numbers) * 0xFFFF - total) & 0xFFFF)))
    if store:
        data[place:place + 4] = found
    return data[place:place + 4] == found


def formatted(size, time):
    """The first blocks of a card that is empty. The time also makes the card's serial number."""
    data = bytearray(b"\xFF" * SYSTEM * BLOCK)
    random, signed = time, lambda value: (value + (1 << 63)) % (1 << 64) - (1 << 63)
    for i in range(12):  # the card's own number is 0
        random = signed(random * 1103515245 + 12345) >> 16
        data[i] = random & 0xFF
        random = signed(random * 1103515245 + 12345) >> 16 & 0x7FFF
    struct.pack_into(">Q12x3H", data, 12, time, 0, size // MEGABIT, 0)
    checksum(data, 0, 0x1FC, 0x1FC, True)
    for i in range(2):
        store_dir(data, 1 + i, i)
        fat = BLOCK * (3 + i)
        data[fat:fat + BLOCK] = bytes(BLOCK)
        struct.pack_into(">3H", data, fat + 4, i, size // BLOCK - SYSTEM, SYSTEM - 1)
        checksum(data, fat + 4, BLOCK - 4, fat, True)
    return data


def store_dir(data, block, code):
    put16(data, block * BLOCK + 0x1FFA, code)
    checksum(data, block * BLOCK, 0x1FFC, block * BLOCK + 0x1FFC, True)


NOTHING = 0xFFFFFFFF
SMALL = 4 * MEGABIT  # 59 blocks
MADE = ("empty", "other", "unformatted", "full", "crowded")  # other: another serial number


def with_files(size, lengths, time=FORMATTED):
    """A card with files of another game."""
    data = formatted(size, time) + b"\xFF" * (size - SYSTEM * BLOCK)
    for copy in range(2):
        start = SYSTEM
        for i, length in enumerate(lengths):
            entry = struct.pack(">6sBB32s2L2H2B2H2xL", b"XXXX00", 0xFF, 0, b"file %d" % i, 0, NOTHING, 0, 1, PUBLIC, 0, start, length, NOTHING)
            data[BLOCK * (1 + copy) + ENTRY * i:BLOCK * (1 + copy) + ENTRY * (i + 1)] = entry
            for block in range(start, start + length):
                put16(data, BLOCK * (3 + copy) + 2 * block, block + 1 if block + 1 < start + length else LAST_BLOCK)
            start += length
        store_dir(data, 1 + copy, copy)
        fat = BLOCK * (3 + copy)
        struct.pack_into(">2H", data, fat + 6, size // BLOCK - start, start - 1)
        checksum(data, fat + 4, BLOCK - 4, fat, True)
    return data


def crc(data):
    return binascii.crc_hqx(bytes(data), 0xFFFF) ^ 0xFFFF  # mcardCrc16


def changed_bytes(expected, actual, layout):
    """Compare the cards that the original and the C build leave. Returns lines, none if a console can use both alike.

    Only the save's pointers to functions may differ, but not whether they are NULL, and the checksums, which must fit each card."""
    if len(expected) != len(actual):
        return [f"the cards have {len(expected)} and {len(actual)} bytes"]
    if expected == actual:
        return []
    free, found = set(), []
    tables = Tables(expected)
    saves = [get16(expected, tables.entry(i) + 0x36) * BLOCK + SAVE for i in range(FILES) if expected[tables.entry(i):][:6] == GAME]
    if saves:
        save, variable = saves[0], layout.by_key["main:g_SaveImage"]
        for kind, offset, count in variable["runs"]:
            for at in range(save + offset, save + offset + 4 * count, 4) if kind in ("p", "x") else ():  # x: of changing use
                pair = [int.from_bytes(card[at:at + 4], "big") for card in (expected, actual)]
                if all(0x80000000 <= value < 0x81C00000 and value not in SCOUT_FLAG_TABLES for value in pair):
                    free.update(range(at, at + 4))
        for place in range(SLOTS, SLOTS + 3 * SLOT, SLOT):
            good = [get16(card, save + place) == crc(card[save + place + 4:save + place + SLOT]) for card in (expected, actual)]
            if all(good):
                free.update((save + place, save + place + 1))
            elif any(good):
                found.append(f"the checksum at 0x{place:X} of the save is right on {'the first' if good[0] else 'the second'} card only")
    places = [i for i in range(len(expected)) if expected[i] != actual[i] and i not in free]
    found += [f"0x{i:X}{f' (save + 0x{i - saves[0]:X})' if saves and i >= saves[0] else ''}: expected {expected[i]:02X}, got {actual[i]:02X}" for i in places[:16]]
    return found + ([f"and {len(places) - 16} more bytes"] if len(places) > 16 else [])


def card_bytes(source, damaged=()):
    """The card that a script's "card 0 SOURCE" line names, or nothing. damaged: offsets of bytes, and the bits to invert there."""
    if source is None:
        return bytearray()
    data = (bytearray(b"\xFF" * SMALL) if source == "unformatted"
            else with_files(SMALL, []) if source == "empty"
            else with_files(SMALL, [], FORMATTED + 1) if source == "other"
            else with_files(SMALL, [SMALL // BLOCK - SYSTEM]) if source == "full"
            else with_files(4 * SMALL, [1] * FILES) if source == "crowded"
            else bytearray((ROOT / source).read_bytes()))
    if len(data) < SMALL or len(data) % SMALL:
        raise SystemExit(f"{source} is not a memory card: it has {len(data)} bytes")
    for offset, bits in damaged:
        data[offset] ^= bits
    return data


class Tables:
    """The directory and the allocation table that count, found as the library does."""

    def __init__(self, card):
        self.card, self.blocks = card, len(card) // BLOCK
        self.dirs = [checksum(card, BLOCK * i, 0x1FFC, BLOCK * i + 0x1FFC) for i in (1, 2)]
        self.fats = [checksum(card, BLOCK * i + 4, BLOCK - 4, BLOCK * i) and get16(card, BLOCK * i + 6) == self.free(i) for i in (3, 4)]
        self.dir, self.fat = self.newest(1, 0x1FFA, self.dirs), self.newest(3, 4, self.fats)

    def free(self, block):
        return sum(value == 0 for value in struct.unpack_from(f">{self.blocks - SYSTEM}H", self.card, BLOCK * block + 2 * SYSTEM))

    def newest(self, first, code, good):
        """Each table is on the card twice. The one with the higher code counts, and a change goes over the other."""
        if good[0] != good[1]:
            return BLOCK * (first + good[1])
        codes = [struct.unpack_from(">h", self.card, BLOCK * (first + i) + code)[0] for i in range(2)]
        return BLOCK * (first + (codes[0] - codes[1] < 0))

    def header(self):
        if get16(self.card, 0x20) != 0 or get16(self.card, 0x22) * MEGABIT != len(self.card) or not checksum(self.card, 0, 0x1FC, 0x1FC):
            return BROKEN
        return READY if get16(self.card, 0x24) == 0 else ENCODING

    def entry(self, number):
        return self.dir + ENTRY * number

    def is_file_block(self, block):
        return SYSTEM <= block < self.blocks

    def next(self, block):
        return get16(self.card, self.fat + 2 * block)

    def change_dir(self, entry=None, data=b"", at=0):
        """Write the directory over its older copy, with new bytes in one of the entries (an offset on the card)."""
        table = bytearray(self.card[self.dir:self.dir + BLOCK])
        if entry is not None:
            table[entry - self.dir + at:entry - self.dir + at + len(data)] = data
        store_dir(table, 0, get16(table, 0x1FFA) + 1)
        self.dir = BLOCK * 3 - self.dir
        self.card[self.dir:self.dir + BLOCK] = table

    def change_fat(self, changes, free, last=None):
        table = bytearray(self.card[self.fat:self.fat + BLOCK])
        for block, value in changes.items():
            put16(table, 2 * block, value)
        put16(table, 4, get16(table, 4) + 1)
        put16(table, 6, free)
        if last is not None:
            put16(table, 8, last)
        checksum(table, 4, BLOCK - 4, 0, True)
        self.fat = BLOCK * 7 - self.fat
        self.card[self.fat:self.fat + BLOCK] = table

    def access(self, entry):
        return NOFILE if self.card[entry] == 0xFF else READY if self.card[entry:entry + 6] == GAME else NOPERM

    def read_access(self, entry):
        result = self.access(entry)
        return READY if result == NOPERM and self.card[entry + 0x34] & PUBLIC else result

    def find(self, name):
        for i in range(FILES):
            entry = self.entry(i)
            if self.access(entry) == READY and bytes(self.card[entry + 8:entry + 40]).split(b"\0")[0] == name:
                return i
        return NOFILE


class Slot:
    attached, result, transferred, detached = False, NOCARD, 0, 0
    retraces, outcome, callback, left, copy = 0, READY, 0, 0, None


def offsets(banner, address, formats, speeds):
    """Where the parts of a file's head are, as CARDGetStatus reports it. Returns the four numbers and the members of CARDStat from offsetBanner on."""
    offset = address
    if address == NOTHING:
        offset = banner = formats = speeds = 0
    pictures, tlut, icons = NOTHING, NOTHING, []
    if banner & 3 in (1, 2):
        pictures = offset
        offset += 96 * 32 * (banner & 3)
        if banner & 3 == 1:
            tlut = offset
            offset += 512
    for i in range(8):
        kind = formats >> 2 * i & 3
        icons.append(offset if kind in (1, 2) else NOTHING)
        offset += 32 * 32 * kind if kind in (1, 2) else 0
    icon_tlut = NOTHING
    if any(formats >> 2 * i & 3 == 1 for i in range(8)):
        icon_tlut = offset
        offset += 512
    return (banner, address, formats, speeds), struct.pack(">12L", pictures, tlut, *icons, icon_tlut, offset)


class Library:
    """The CARD functions, on the memory of a reference.Console. Arguments are unsigned numbers from the registers."""

    def __init__(self, console, source=None, script=None):
        self.console, self.slots = console, (Slot(), Slot())
        self.bytes = [card_bytes(source, script.damaged if script else ()), bytearray()]
        self.early = 0  # 1 while a retrace begins: run.mjs only counts it at its end
        self.away = script.away if script else []  # the retraces in which the card is out of the slot
        self.swaps = [(retrace, card_bytes(name)) for retrace, name in script.swaps] if script else []  # and in which another one replaces it

    def card(self, slot):
        now = self.console.retraces - self.early
        while slot == 0 and self.swaps and self.swaps[0][0] <= now:
            self.bytes[0] = self.swaps.pop(0)[1]
        return bytearray() if slot == 0 and any(first <= now <= last for first, last in self.away) else self.bytes[slot]

    def functions(self):
        return {name: (getattr(self, name), getattr(self, name).__code__.co_argcount - 1) for name in dir(self) if name.startswith("CARD")}

    def put(self, address, data):
        self.console.written(address, len(data))
        start = address & 0x1FFFFFF
        self.console.ram[start:start + len(data)] = data

    def memory(self, address, size):
        start = address & 0x1FFFFFF
        return self.console.ram[start:start + size]

    def name(self, address):
        return bytes(self.memory(address, 64)).split(b"\0")[0]

    # ---- Operations

    def begin(self, channel):
        """Whether the card can take a call."""
        if channel >= 2:
            return FATAL_ERROR
        if not self.slots[channel].attached:
            return NOCARD
        return BUSY if self.slots[channel].result == BUSY else READY

    def finish(self, channel, result):
        self.slots[channel].result = result
        return result

    def start(self, channel, retraces, outcome, callback, left=0, copy=None):
        slot = self.slots[channel]
        slot.result, slot.retraces, slot.outcome, slot.callback, slot.left, slot.copy = BUSY, retraces, outcome, callback, left, copy
        return READY

    def complete(self, channel):
        slot = self.slots[channel]
        callback, result = slot.callback, slot.copy() if slot.copy else slot.outcome
        slot.transferred += slot.left
        slot.left = slot.retraces = slot.callback = 0
        slot.result = result
        if callback:
            self.console.call(callback, channel, result & NOTHING)

    def wait_for(self, channel, result):
        """The functions that wait do not let a retrace pass."""
        if result < 0:
            return result
        if self.slots[channel].result == BUSY:
            self.complete(channel)
        return self.slots[channel].result

    def retrace(self):
        self.early = 1
        for channel, slot in enumerate(self.slots):
            if slot.attached and not self.card(channel):  # pulled out
                callback = slot.callback if slot.result == BUSY else 0
                slot.attached, slot.retraces, slot.callback, slot.result = False, 0, 0, NOCARD
                for function in (callback, slot.detached):
                    if function:
                        self.console.call(function, channel, NOCARD & NOTHING)
            elif slot.retraces:
                part = min(slot.left, BLOCK)
                slot.transferred += part
                slot.left -= part
                slot.retraces -= 1
                if slot.retraces == 0:
                    self.complete(channel)
        self.early = 0

    def time(self):
        return struct.pack(">L", self.console.clock // TICKS_PER_SECOND & NOTHING)

    # ---- The library's functions

    def CARDInit(self):
        for slot in self.slots:
            slot.result = NOCARD

    def CARDProbeEx(self, channel, size, sector):
        if channel >= 2:
            return FATAL_ERROR
        if not self.card(channel):
            return NOCARD
        for address, value in ((size, len(self.card(channel)) // MEGABIT), (sector, BLOCK)):
            if address:
                self.put(address, struct.pack(">L", value))
        return READY

    def CARDMountAsync(self, channel, work, detach, attach):
        if channel >= 2:
            return FATAL_ERROR
        slot = self.slots[channel]
        if slot.result == BUSY:
            return BUSY
        if not self.card(channel):
            return self.finish(channel, NOCARD)
        slot.attached, slot.detached = True, detach
        tables = Tables(self.card(channel))
        result = tables.header()
        if result == READY and not all(tables.dirs + tables.fats):
            result = BROKEN
        return self.start(channel, SYSTEM, result, attach)

    def CARDMount(self, channel, work, detach):
        return self.wait_for(channel, self.CARDMountAsync(channel, work, detach, 0))

    def CARDUnmount(self, channel):
        result = self.begin(channel)
        if result == READY:
            self.slots[channel].attached = False
            self.slots[channel].result = NOCARD
        return result

    def CARDCheckAsync(self, channel, callback):
        """Test every table, and repair what it can."""
        result = self.begin(channel)
        if result < 0:
            return result
        card = self.card(channel)
        tables = Tables(card)
        result = tables.header()
        if result < 0:
            return self.finish(channel, result)
        if sum(tables.dirs + tables.fats) < 3:
            return self.finish(channel, BROKEN)
        used = set()
        for i in range(FILES):
            entry = tables.entry(i)
            if card[entry] == 0xFF:
                continue
            block, length, count = get16(card, entry + 0x36), get16(card, entry + 0x38), 0
            while block != LAST_BLOCK and count < length:
                if not tables.is_file_block(block) or block in used:
                    return self.finish(channel, BROKEN)
                used.add(block)
                block = tables.next(block)
                count += 1
            if count != length or block != LAST_BLOCK:
                return self.finish(channel, BROKEN)
        orphans = {}
        for block in range(SYSTEM, tables.blocks):
            following = tables.next(block)
            if block not in used:
                if following:
                    orphans[block] = 0
            elif not tables.is_file_block(following) and following != LAST_BLOCK:
                return self.finish(channel, BROKEN)
        if not all(tables.dirs):
            tables.change_dir()
        elif not all(tables.fats) or orphans:
            tables.change_fat(orphans, tables.blocks - SYSTEM - len(used))
        else:
            self.finish(channel, READY)
            if callback:
                self.console.call(callback, channel, READY)
            return READY
        return self.start(channel, 1, READY, callback)

    def CARDCheck(self, channel):
        return self.wait_for(channel, self.CARDCheckAsync(channel, 0))

    def CARDFormatAsync(self, channel, callback):
        result = self.begin(channel)
        if result < 0:
            return result
        card = self.card(channel)
        card[:SYSTEM * BLOCK] = formatted(len(card), self.console.clock)
        return self.start(channel, 2 * SYSTEM, READY, callback)

    def CARDFormat(self, channel):
        return self.wait_for(channel, self.CARDFormatAsync(channel, 0))

    def CARDOpen(self, channel, name, file):
        result = self.begin(channel)
        self.put(file, b"\xFF" * 4)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        number = tables.find(self.name(name))
        if number < 0:
            return self.finish(channel, number)
        block = get16(tables.card, tables.entry(number) + 0x36)
        if not tables.is_file_block(block):
            return self.finish(channel, BROKEN)
        self.put_file(file, channel, number, block)
        return self.finish(channel, READY)

    def put_file(self, file, channel, number, block):
        self.put(file, struct.pack(">3L", channel, number, 0))
        self.put(file + 16, struct.pack(">H", block))

    def CARDClose(self, file):
        channel, = struct.unpack(">L", self.memory(file, 4))
        result = self.begin(channel)
        if result == READY:
            self.finish(channel, READY)
            self.put(file, b"\xFF" * 4)
        return result

    def CARDCreateAsync(self, channel, name, size, file, callback):
        name = self.name(name)
        if len(name) > 32:
            return NAMETOOLONG
        result = self.begin(channel)
        if result < 0:
            return result
        if size == 0 or size % BLOCK:
            return FATAL_ERROR
        card = self.card(channel)
        tables = Tables(card)
        if tables.find(name) >= 0:
            return self.finish(channel, EXIST)
        number = next((i for i in range(FILES) if card[tables.entry(i)] == 0xFF), None)
        if number is None:
            return self.finish(channel, NOENT)
        free = get16(card, tables.fat + 6)
        if free * BLOCK < size:
            return self.finish(channel, INSSPACE)
        block, chain = get16(card, tables.fat + 8), []
        while len(chain) < size // BLOCK:
            block = block + 1 if tables.is_file_block(block + 1) else SYSTEM
            if tables.next(block) == 0:
                chain.append(block)
        tables.change_fat(dict(zip(chain, chain[1:] + [LAST_BLOCK])), free - len(chain), block)
        entry = tables.entry(number)
        tables.change_dir(entry, struct.pack(">6s2B32s4sL2H2B2H2sL", GAME, card[entry + 6], 0, name, self.time(), NOTHING, 0, 1, PUBLIC, 0,
                                             chain[0], len(chain), bytes(card[entry + 0x3A:entry + 0x3C]), NOTHING))
        self.put_file(file, channel, number, chain[0])
        return self.start(channel, 2, READY, callback)

    def CARDCreate(self, channel, name, size, file):
        return self.wait_for(channel, self.CARDCreateAsync(channel, name, size, file, 0))

    def CARDDeleteAsync(self, channel, name, callback):
        result = self.begin(channel)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        number = tables.find(self.name(name))
        if number < 0:
            return self.finish(channel, number)
        block, chain = get16(tables.card, tables.entry(number) + 0x36), {}
        tables.change_dir(tables.entry(number), b"\xFF" * ENTRY)
        while block != LAST_BLOCK:
            if not tables.is_file_block(block):
                return self.start(channel, 1, BROKEN, callback)
            following = 0 if block in chain else tables.next(block)
            chain[block] = 0
            block = following
        tables.change_fat(chain, get16(tables.card, tables.fat + 6) + len(chain))
        return self.start(channel, 2, READY, callback)

    def CARDDelete(self, channel, name):
        return self.wait_for(channel, self.CARDDeleteAsync(channel, name, 0))

    def transfer(self, file, buffer, length, offset, callback, writing):
        unit = BLOCK if writing else 512
        aligned = offset % unit == 0 and length % unit == 0
        if not writing and not aligned:
            return FATAL_ERROR
        channel, number = struct.unpack(">2L", self.memory(file, 8))
        first, = struct.unpack(">H", self.memory(file + 16, 2))
        result = self.begin(channel)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        if not tables.is_file_block(first):
            return self.finish(channel, FATAL_ERROR)
        entry = tables.entry(number)
        size = get16(tables.card, entry + 0x38) * BLOCK
        length, offset = (value - (value >> 31 << 32) for value in (length, offset))
        if offset >= size or offset + length > size:
            return self.finish(channel, LIMIT)
        if not aligned:
            return self.finish(channel, FATAL_ERROR)
        result = tables.access(entry) if writing else tables.read_access(entry)
        if result < 0:
            return self.finish(channel, result)
        return self.start(channel, (length + BLOCK - 1) // BLOCK + writing, READY, callback, length,
                          lambda: self.copy(channel, number, buffer, length, offset, writing))

    def copy(self, channel, number, buffer, length, offset, writing):
        tables = Tables(self.card(channel))
        entry = tables.entry(number)
        block = get16(tables.card, entry + 0x36)
        for at in range(0, offset + length, BLOCK):
            if not tables.is_file_block(block):
                return BROKEN
            start, end = max(at, offset), min(at + BLOCK, offset + length)
            if start < end:
                place = block * BLOCK - at
                if writing:
                    tables.card[place + start:place + end] = self.memory(buffer + start - offset, end - start)
                else:
                    self.put(buffer + start - offset, bytes(tables.card[place + start:place + end]))
            block = tables.next(block)
        if writing:
            tables.change_dir(entry, self.time(), 0x28)
        return READY

    def CARDReadAsync(self, file, buffer, length, offset, callback):
        return self.transfer(file, buffer, length, offset, callback, False)

    def CARDRead(self, file, buffer, length, offset):
        return self.wait_for(self.console.read32(file), self.CARDReadAsync(file, buffer, length, offset, 0))

    def CARDWriteAsync(self, file, buffer, length, offset, callback):
        return self.transfer(file, buffer, length, offset, callback, True)

    def CARDWrite(self, file, buffer, length, offset):
        return self.wait_for(self.console.read32(file), self.CARDWriteAsync(file, buffer, length, offset, 0))

    def CARDGetStatus(self, channel, number, status):
        if number >= FILES:
            return FATAL_ERROR
        result = self.begin(channel)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        entry = tables.entry(number)
        result = tables.read_access(entry)
        if result >= 0:
            card = tables.card
            address, formats, speeds = struct.unpack_from(">L2H", card, entry + 0x2C)
            (banner, address, formats, speeds), places = offsets(card[entry + 7], address, formats, speeds)
            self.put(status, bytes(card[entry + 8:entry + 40]) + struct.pack(">L", get16(card, entry + 0x38) * BLOCK)
                     + bytes(card[entry + 0x28:entry + 0x2C]) + bytes(card[entry:entry + 6]) + bytes([banner]))
            self.put(status + 0x30, struct.pack(">L2H", address, formats, speeds) + bytes(card[entry + 0x3C:entry + 0x40]) + places)
        return self.finish(channel, result)

    def CARDSetStatusAsync(self, channel, number, status, callback):
        banner = self.memory(status + 0x2E, 1)[0]
        address, formats, speeds, comment = struct.unpack(">L2HL", self.memory(status + 0x30, 12))
        if number >= FILES or (address != NOTHING and address >= 512) or (comment != NOTHING and comment % BLOCK > BLOCK - 64):
            return FATAL_ERROR
        result = self.begin(channel)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        entry = tables.entry(number)
        result = tables.access(entry)
        if result < 0:
            return self.finish(channel, result)
        (shown, _, *kinds), places = offsets(banner, address, formats, speeds)
        self.put(status + 0x2E, bytes([shown]))
        self.put(status + 0x34, struct.pack(">2H", *kinds))
        self.put(status + 0x3C, places)
        data = bytearray(tables.card[entry:entry + ENTRY])
        data[7] = banner
        data[0x28:0x2C] = self.time()
        struct.pack_into(">L2H", data, 0x2C, address, formats, speeds & ~3 | 1 if address == NOTHING else speeds)
        struct.pack_into(">L", data, 0x3C, comment)
        tables.change_dir(entry, data)
        return self.start(channel, 1, READY, callback)

    def CARDSetStatus(self, channel, number, status):
        return self.wait_for(channel, self.CARDSetStatusAsync(channel, number, status, 0))

    def CARDSetAttributesAsync(self, channel, number, attributes, callback):
        attributes &= 0xFF
        if attributes & ~0x1C:
            return NOPERM
        if number >= FILES:
            return FATAL_ERROR
        result = self.begin(channel)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        result = tables.access(tables.entry(number))
        if result < 0:
            return self.finish(channel, result)
        tables.change_dir(tables.entry(number), bytes([attributes]), 0x34)
        return self.start(channel, 1, READY, callback)

    def CARDSetAttributes(self, channel, number, attributes):
        return self.wait_for(channel, self.CARDSetAttributesAsync(channel, number, attributes, 0))

    def CARDFreeBlocks(self, channel, size, files):
        result = self.begin(channel)
        if result < 0:
            return result
        tables = Tables(self.card(channel))
        if size:
            self.put(size, struct.pack(">L", get16(tables.card, tables.fat + 6) * BLOCK))
        if files:
            self.put(files, struct.pack(">L", sum(tables.card[tables.entry(i) + 8] == 0xFF for i in range(FILES))))
        return self.finish(channel, READY)

    def CARDGetSerialNo(self, channel, serial):
        result = self.begin(channel)
        if result < 0:
            return result
        a, b, c, d = struct.unpack_from(">4Q", self.card(channel))
        self.put(serial, struct.pack(">Q", a ^ b ^ c ^ d))
        return self.finish(channel, READY)

    def CARDGetResultCode(self, channel):
        return self.slots[channel].result if channel < 2 else FATAL_ERROR

    def CARDGetXferredBytes(self, channel):
        return self.slots[channel].transferred
