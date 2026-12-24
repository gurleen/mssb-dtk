/* Memory cards. The host keeps the bytes of each card, in the format of a real one, so a card that it stores in a file works in an
 * emulator too. tests/headless/cards.py does the same for the original program: keep the two alike.
 *
 * The rules are those of libs/Dolphin/src/card. A function that only looks at the card has its result at once. The others keep the
 * card busy for a number of retraces, and platformCardRetrace ends them: it copies what CARDReadAsync and CARDWriteAsync were given,
 * sets the result and calls the callback, before the game's own retrace callbacks and on the game's thread. */
#include "platform.h"
#include "Dolphin/card.h"
#include "Dolphin/os.h"

enum {
    SLOTS = 2,
    BLOCK = CARD_SYSTEM_BLOCK_SIZE, /* 0x2000 bytes, also the size of a sector */
    BLOCKS_PER_MEGABIT = 0x20000 / BLOCK,
    SYSTEM = CARD_NUM_SYSTEM_BLOCK,
    LAST_BLOCK = 0xFFFF,
    TICKS_PER_SECOND = 40500000,
    MOUNT_RETRACES = SYSTEM, /* one for each block, as for a file */
};

/* Offsets. The numbers on a card are big-endian, so no structure of card.h fits. */
enum {
    ID_DEVICE = 0x20, ID_SIZE = 0x22, ID_ENCODING = 0x24, ID_SUM = 0x1FC,
    DIR_ENTRY = 0x40, DIR_CODE = 0x1FFA, DIR_SUM = 0x1FFC,
    ENTRY_BANNER = 0x07, ENTRY_NAME = 0x08, ENTRY_TIME = 0x28, ENTRY_ICON = 0x2C, ENTRY_ICON_FORMAT = 0x30, ENTRY_ICON_SPEED = 0x32,
    ENTRY_PERMISSION = 0x34, ENTRY_COPIES = 0x35, ENTRY_START = 0x36, ENTRY_LENGTH = 0x38, ENTRY_COMMENT = 0x3C,
    FAT_SUM = 0, FAT_CODE = 4, FAT_FREE = 6, FAT_LAST = 8,
};

static const u8 gameID[6] = {'G', 'Y', 'Q', 'E', '0', '1'};

static struct CardSlot {
    BOOL attached;
    s32 result;
    s32 transferred;
    CARDCallback detached;
    /* What keeps the card busy. */
    u32 retraces;
    s32 outcome;
    CARDCallback callback;
    s32 toTransfer;
    /* A read or a write: carried out at the end. */
    enum { NO_COPY, READ, WRITE } copy;
    void* buffer;
    s32 file, offset, length;
} slots[SLOTS];

static u8 blocks[SYSTEM][BLOCK]; /* the first blocks of the card in use: the header, two directories, two allocation tables */

/* ---- The card's own data ---- */

static u16 get16(const u8* at) { return at[0] << 8 | at[1]; }
static u32 get32(const u8* at) { return (u32)get16(at) << 16 | get16(at + 2); }

static void put16(u8* at, u32 value) {
    at[0] = value >> 8;
    at[1] = value;
}

static void put32(u8* at, u32 value) {
    put16(at, value >> 16);
    put16(at + 2, value);
}

/* Writes the sum and its inverse, or tests them. */
static BOOL checksum(const u8* data, u32 size, u8* sums, BOOL set) {
    u16 sum = 0, inverse = 0;

    for (u32 i = 0; i < size; i += 2) {
        sum += get16(data + i);
        inverse += ~get16(data + i);
    }
    sum = sum == 0xFFFF ? 0 : sum;
    inverse = inverse == 0xFFFF ? 0 : inverse;
    if (set) {
        put16(sums, sum);
        put16(sums + 2, inverse);
    }
    return get16(sums) == sum && get16(sums + 2) == inverse;
}

static u32 blockCount(s32 channel) { return hostCardSize(channel) / BLOCK; }
static BOOL isFileBlock(s32 channel, u32 block) { return block >= SYSTEM && block < blockCount(channel); }
static void readBlocks(s32 channel) { hostReadCard(channel, 0, blocks, sizeof(blocks)); }

static BOOL dirIsGood(const u8* dir) { return checksum(dir, DIR_SUM, (u8*)dir + DIR_SUM, FALSE); }

static BOOL fatIsGood(s32 channel, const u8* fat) {
    u32 free = 0;

    for (u32 i = SYSTEM; i < blockCount(channel); i++) {
        free += get16(fat + 2 * i) == 0;
    }
    return checksum(fat + FAT_CODE, BLOCK - 4, (u8*)fat + FAT_SUM, FALSE) && free == get16(fat + FAT_FREE);
}

/* Each table is on the card twice. The one with the higher code counts, and a change goes over the other. */
static u32 newest(u32 first, u32 code, BOOL firstIsGood, BOOL secondIsGood) {
    if (firstIsGood != secondIsGood) {
        return first + secondIsGood;
    }
    return first + ((s16)get16(blocks[first] + code) - (s16)get16(blocks[first + 1] + code) < 0);
}

static u8* currentDir(void) { return blocks[newest(1, DIR_CODE, dirIsGood(blocks[1]), dirIsGood(blocks[2]))]; }
static u8* currentFat(s32 channel) { return blocks[newest(3, FAT_CODE, fatIsGood(channel, blocks[3]), fatIsGood(channel, blocks[4]))]; }

static void store(s32 channel, u8* table, u32 first) {
    u32 other = table == blocks[first] ? first + 1 : first;

    hostWriteCard(channel, other * BLOCK, table, BLOCK);
}

static void storeDir(s32 channel, u8* dir) {
    put16(dir + DIR_CODE, get16(dir + DIR_CODE) + 1);
    checksum(dir, DIR_SUM, dir + DIR_SUM, TRUE);
    store(channel, dir, 1);
}

static void storeFat(s32 channel, u8* fat) {
    put16(fat + FAT_CODE, get16(fat + FAT_CODE) + 1);
    checksum(fat + FAT_CODE, BLOCK - 4, fat + FAT_SUM, TRUE);
    store(channel, fat, 3);
}

static s32 verifyHeader(s32 channel) {
    const u8* id = blocks[0];

    /* A real card also has a number of its own, which has to fit the one in the header. */
    if (get16(id + ID_DEVICE) != 0 || get16(id + ID_SIZE) * BLOCKS_PER_MEGABIT != blockCount(channel) || !checksum(id, ID_SUM, (u8*)id + ID_SUM, FALSE)) {
        return CARD_RESULT_BROKEN;
    }
    return get16(id + ID_ENCODING) == CARD_ENCODE_ANSI ? CARD_RESULT_READY : CARD_RESULT_ENCODING;
}

/* ---- Directory entries ---- */

static u8* entryOf(u8* dir, s32 file) { return dir + DIR_ENTRY * file; }

static BOOL sameName(const u8* entry, const char* name) {
    for (int i = 0; i < CARD_FILENAME_MAX; i++) {
        if (entry[ENTRY_NAME + i] != (u8)name[i]) {
            return FALSE;
        }
        if (name[i] == '\0') {
            return TRUE;
        }
    }
    return name[CARD_FILENAME_MAX] == '\0';
}

static s32 access(const u8* entry) {
    if (entry[0] == 0xFF) {
        return CARD_RESULT_NOFILE;
    }
    return __builtin_memcmp(entry, gameID, sizeof(gameID)) == 0 ? CARD_RESULT_READY : CARD_RESULT_NOPERM;
}

static s32 readAccess(const u8* entry) {
    s32 result = access(entry);

    return result == CARD_RESULT_NOPERM && (entry[ENTRY_PERMISSION] & CARD_ATTR_PUBLIC) ? CARD_RESULT_READY : result;
}

static s32 findFile(u8* dir, const char* name) {
    for (s32 i = 0; i < CARD_MAX_FILE; i++) {
        if (access(entryOf(dir, i)) == CARD_RESULT_READY && sameName(entryOf(dir, i), name)) {
            return i;
        }
    }
    return CARD_RESULT_NOFILE;
}

static void setTime(u8* entry) { put32(entry + ENTRY_TIME, OSGetTime() / TICKS_PER_SECOND); }

/* ---- Operations ---- */

/* Whether the card can take a call. */
static s32 begin(s32 channel) {
    if (channel < 0 || channel >= SLOTS) {
        return CARD_RESULT_FATAL_ERROR;
    }
    if (!slots[channel].attached) {
        return CARD_RESULT_NOCARD;
    }
    if (slots[channel].result == CARD_RESULT_BUSY) {
        return CARD_RESULT_BUSY;
    }
    readBlocks(channel);
    return CARD_RESULT_READY;
}

static s32 finish(s32 channel, s32 result) {
    slots[channel].result = result;
    return result;
}

static s32 start(s32 channel, u32 retraces, s32 outcome, CARDCallback callback) {
    struct CardSlot* slot = &slots[channel];

    slot->result = CARD_RESULT_BUSY;
    slot->retraces = retraces;
    slot->outcome = outcome;
    slot->callback = callback;
    slot->toTransfer = 0;
    slot->copy = NO_COPY;
    return CARD_RESULT_READY;
}

/* Copies a part of a file. Returns a result. */
static s32 copyFile(s32 channel, struct CardSlot* slot) {
    u8 *dir, *fat, *entry;
    u32 block;

    readBlocks(channel);
    dir = currentDir();
    fat = currentFat(channel);
    entry = entryOf(dir, slot->file);
    block = get16(entry + ENTRY_START);
    for (s32 at = 0; at < slot->offset + slot->length; at += BLOCK, block = get16(fat + 2 * block)) {
        s32 from = at > slot->offset ? at : slot->offset;
        s32 to = at + BLOCK < slot->offset + slot->length ? at + BLOCK : slot->offset + slot->length;

        if (!isFileBlock(channel, block)) {
            return CARD_RESULT_BROKEN;
        }
        if (from < to) {
            (slot->copy == READ ? hostReadCard : hostWriteCard)(channel, block * BLOCK + from - at, (u8*)slot->buffer + from - slot->offset, to - from);
        }
    }
    if (slot->copy == WRITE) {
        setTime(entry);
        storeDir(channel, dir);
    }
    return slot->outcome;
}

static void complete(s32 channel) {
    struct CardSlot* slot = &slots[channel];
    CARDCallback callback = slot->callback;
    s32 result = slot->copy == NO_COPY ? slot->outcome : copyFile(channel, slot);

    slot->transferred += slot->toTransfer;
    slot->toTransfer = 0;
    slot->retraces = 0;
    slot->callback = NULL;
    slot->result = result;
    if (callback != NULL) {
        callback(channel, result);
    }
}

/* The functions that wait do not let a retrace pass. */
static s32 waitFor(s32 channel, s32 result) {
    if (result < 0) {
        return result;
    }
    if (slots[channel].result == CARD_RESULT_BUSY) {
        complete(channel);
    }
    return slots[channel].result;
}

void platformCardRetrace(void) {
    for (s32 channel = 0; channel < SLOTS; channel++) {
        struct CardSlot* slot = &slots[channel];

        if (slot->attached && hostCardSize(channel) == 0) { /* pulled out */
            CARDCallback callback = slot->result == CARD_RESULT_BUSY ? slot->callback : NULL;

            slot->attached = FALSE;
            slot->retraces = 0;
            slot->callback = NULL;
            slot->result = CARD_RESULT_NOCARD;
            if (callback != NULL) {
                callback(channel, CARD_RESULT_NOCARD);
            }
            if (slot->detached != NULL) {
                slot->detached(channel, CARD_RESULT_NOCARD);
            }
        } else if (slot->retraces != 0) {
            s32 part = slot->toTransfer < BLOCK ? slot->toTransfer : BLOCK;

            slot->transferred += part;
            slot->toTransfer -= part;
            if (--slot->retraces == 0) {
                complete(channel);
            }
        }
    }
}

/* ---- The library's functions ---- */

void CARDInit() {
    slots[0].result = CARD_RESULT_NOCARD;
    slots[1].result = CARD_RESULT_NOCARD;
}

s32 CARDProbeEx(s32 channel, s32* size, s32* sectorSize) {
    if (channel < 0 || channel >= SLOTS) {
        return CARD_RESULT_FATAL_ERROR;
    }
    if (hostCardSize(channel) == 0) {
        return CARD_RESULT_NOCARD;
    }
    if (size != NULL) {
        *size = blockCount(channel) / BLOCKS_PER_MEGABIT;
    }
    if (sectorSize != NULL) {
        *sectorSize = BLOCK;
    }
    return CARD_RESULT_READY;
}

s32 CARDMountAsync(s32 channel, CARDMemoryCard* work, CARDCallback detach, CARDCallback attach) {
    s32 result;

    if (channel < 0 || channel >= SLOTS) {
        return CARD_RESULT_FATAL_ERROR;
    }
    if (slots[channel].result == CARD_RESULT_BUSY) {
        return CARD_RESULT_BUSY;
    }
    if (hostCardSize(channel) == 0) {
        return finish(channel, CARD_RESULT_NOCARD);
    }
    slots[channel].attached = TRUE;
    slots[channel].detached = detach;
    readBlocks(channel);
    result = verifyHeader(channel);
    if (result == CARD_RESULT_READY && !(dirIsGood(blocks[1]) && dirIsGood(blocks[2]) && fatIsGood(channel, blocks[3]) && fatIsGood(channel, blocks[4]))) {
        result = CARD_RESULT_BROKEN;
    }
    return start(channel, MOUNT_RETRACES, result, attach);
}

s32 CARDMount(s32 channel, CARDMemoryCard* work, CARDCallback detach) {
    return waitFor(channel, CARDMountAsync(channel, work, detach, NULL));
}

s32 CARDUnmount(s32 channel) {
    s32 result = begin(channel);

    if (result < 0) {
        return result;
    }
    slots[channel].attached = FALSE;
    slots[channel].result = CARD_RESULT_NOCARD;
    return CARD_RESULT_READY;
}

/* Tests every table, and repairs what it can. */
s32 CARDCheckAsync(s32 channel, CARDCallback callback) {
    static u8 users[4096];
    s32 result = begin(channel);
    u8 *dir, *fat;
    BOOL dirsAreGood, fatsAreGood, changed = FALSE;
    u32 free = 0;

    if (result < 0) {
        return result;
    }
    result = verifyHeader(channel);
    if (result < 0) {
        return finish(channel, result);
    }
    if (dirIsGood(blocks[1]) + dirIsGood(blocks[2]) + fatIsGood(channel, blocks[3]) + fatIsGood(channel, blocks[4]) < 3) {
        return finish(channel, CARD_RESULT_BROKEN);
    }
    dirsAreGood = dirIsGood(blocks[1]) && dirIsGood(blocks[2]);
    fatsAreGood = fatIsGood(channel, blocks[3]) && fatIsGood(channel, blocks[4]);
    dir = currentDir();
    fat = currentFat(channel);

    __builtin_memset(users, 0, sizeof(users));
    for (s32 i = 0; i < CARD_MAX_FILE; i++) {
        const u8* entry = entryOf(dir, i);
        u32 block = get16(entry + ENTRY_START), length = get16(entry + ENTRY_LENGTH), count = 0;

        if (entry[0] == 0xFF) {
            continue;
        }
        for (; block != LAST_BLOCK && count < length; block = get16(fat + 2 * block), count++) {
            if (!isFileBlock(channel, block) || ++users[block] > 1) {
                return finish(channel, CARD_RESULT_BROKEN);
            }
        }
        if (count != length || block != LAST_BLOCK) {
            return finish(channel, CARD_RESULT_BROKEN);
        }
    }
    for (u32 i = SYSTEM; i < blockCount(channel); i++) {
        u32 next = get16(fat + 2 * i);

        if (users[i] == 0) {
            if (next != 0) { /* a block that no file has */
                put16(fat + 2 * i, 0);
                changed = TRUE;
            }
            free++;
        } else if (!isFileBlock(channel, next) && next != LAST_BLOCK) {
            return finish(channel, CARD_RESULT_BROKEN);
        }
    }
    put16(fat + FAT_FREE, free);
    if (!dirsAreGood) {
        storeDir(channel, dir);
    } else if (!fatsAreGood || changed) {
        storeFat(channel, fat);
    } else {
        finish(channel, CARD_RESULT_READY);
        if (callback != NULL) {
            callback(channel, CARD_RESULT_READY);
        }
        return CARD_RESULT_READY;
    }
    return start(channel, 1, CARD_RESULT_READY, callback);
}

s32 CARDCheck(s32 channel) {
    return waitFor(channel, CARDCheckAsync(channel, NULL));
}

s32 CARDFormatAsync(s32 channel, CARDCallback callback) {
    s32 result = begin(channel);
    u8* id = blocks[0];
    OSTime time = OSGetTime(), random = time;

    if (result < 0) {
        return result;
    }
    __builtin_memset(id, 0xFF, BLOCK);
    for (int i = 0; i < 12; i++) { /* the card's own number is 0 */
        random = (OSTime)((u64)random * 1103515245 + 12345) >> 16;
        id[i] = random;
        random = (OSTime)((u64)random * 1103515245 + 12345) >> 16 & 0x7FFF;
    }
    put32(id + 12, time >> 32);
    put32(id + 16, time);
    __builtin_memset(id + 20, 0, 12); /* the clock's setting, the language, the video mode */
    put16(id + ID_DEVICE, 0);
    put16(id + ID_SIZE, blockCount(channel) / BLOCKS_PER_MEGABIT);
    put16(id + ID_ENCODING, CARD_ENCODE_ANSI);
    checksum(id, ID_SUM, id + ID_SUM, TRUE);
    for (int i = 0; i < 2; i++) {
        u8 *dir = blocks[1 + i], *fat = blocks[3 + i];

        __builtin_memset(dir, 0xFF, BLOCK);
        put16(dir + DIR_CODE, i);
        checksum(dir, DIR_SUM, dir + DIR_SUM, TRUE);
        __builtin_memset(fat, 0, BLOCK);
        put16(fat + FAT_CODE, i);
        put16(fat + FAT_FREE, blockCount(channel) - SYSTEM);
        put16(fat + FAT_LAST, SYSTEM - 1);
        checksum(fat + FAT_CODE, BLOCK - 4, fat + FAT_SUM, TRUE);
    }
    hostWriteCard(channel, 0, blocks, sizeof(blocks));
    return start(channel, 2 * SYSTEM, CARD_RESULT_READY, callback);
}

s32 CARDFormat(s32 channel) {
    return waitFor(channel, CARDFormatAsync(channel, NULL));
}

s32 CARDOpen(s32 channel, char* name, CARDFileInfo* file) {
    s32 result = begin(channel);
    s32 number;
    u32 block;

    file->chan = -1;
    if (result < 0) {
        return result;
    }
    number = findFile(currentDir(), name);
    if (number < 0) {
        return finish(channel, number);
    }
    block = get16(entryOf(currentDir(), number) + ENTRY_START);
    if (!isFileBlock(channel, block)) {
        return finish(channel, CARD_RESULT_BROKEN);
    }
    file->chan = channel;
    file->fileNo = number;
    file->offset = 0;
    file->iBlock = block;
    return finish(channel, CARD_RESULT_READY);
}

s32 CARDClose(CARDFileInfo* file) {
    s32 result = begin(file->chan);

    if (result < 0) {
        return result;
    }
    finish(file->chan, CARD_RESULT_READY);
    file->chan = -1;
    return CARD_RESULT_READY;
}

s32 CARDCreateAsync(s32 channel, char* name, u32 size, CARDFileInfo* file, CARDCallback callback) {
    s32 result, number = -1;
    u8 *dir, *fat, *entry;
    u32 block, first = LAST_BLOCK, last = 0;

    if (__builtin_strlen(name) > CARD_FILENAME_MAX) {
        return CARD_RESULT_NAMETOOLONG;
    }
    result = begin(channel);
    if (result < 0) {
        return result;
    }
    if (size == 0 || size % BLOCK != 0) {
        return CARD_RESULT_FATAL_ERROR; /* the library stays busy here. The game never does this. */
    }
    dir = currentDir();
    fat = currentFat(channel);
    if (findFile(dir, name) >= 0) {
        return finish(channel, CARD_RESULT_EXIST);
    }
    for (s32 i = CARD_MAX_FILE - 1; i >= 0; i--) {
        number = entryOf(dir, i)[0] == 0xFF ? i : number;
    }
    if (number < 0) {
        return finish(channel, CARD_RESULT_NOENT);
    }
    if (get16(fat + FAT_FREE) * BLOCK < size) {
        return finish(channel, CARD_RESULT_INSSPACE);
    }

    block = get16(fat + FAT_LAST);
    for (u32 left = size / BLOCK; left != 0;) {
        block = isFileBlock(channel, block + 1) ? block + 1 : SYSTEM;
        if (get16(fat + 2 * block) == 0) {
            if (first == LAST_BLOCK) {
                first = block;
            } else {
                put16(fat + 2 * last, block);
            }
            last = block;
            put16(fat + 2 * block, LAST_BLOCK);
            left--;
        }
    }
    put16(fat + FAT_LAST, block);
    put16(fat + FAT_FREE, get16(fat + FAT_FREE) - size / BLOCK);
    storeFat(channel, fat);

    entry = entryOf(dir, number);
    __builtin_memcpy(entry, gameID, sizeof(gameID));
    entry[ENTRY_BANNER] = CARD_STAT_BANNER_NONE;
    __builtin_memset(entry + ENTRY_NAME, 0, CARD_FILENAME_MAX);
    __builtin_memcpy(entry + ENTRY_NAME, name, __builtin_strlen(name));
    setTime(entry);
    put32(entry + ENTRY_ICON, 0xFFFFFFFF);
    put16(entry + ENTRY_ICON_FORMAT, CARD_STAT_ICON_NONE);
    put16(entry + ENTRY_ICON_SPEED, CARD_STAT_SPEED_FAST);
    entry[ENTRY_PERMISSION] = CARD_ATTR_PUBLIC;
    entry[ENTRY_COPIES] = 0;
    put16(entry + ENTRY_START, first);
    put16(entry + ENTRY_LENGTH, size / BLOCK);
    put32(entry + ENTRY_COMMENT, 0xFFFFFFFF);
    storeDir(channel, dir);

    file->chan = channel;
    file->fileNo = number;
    file->offset = 0;
    file->iBlock = first;
    return start(channel, 2, CARD_RESULT_READY, callback);
}

s32 CARDCreate(s32 channel, char* name, u32 size, CARDFileInfo* file) {
    return waitFor(channel, CARDCreateAsync(channel, name, size, file, NULL));
}

s32 CARDDeleteAsync(s32 channel, const char* name, CARDCallback callback) {
    s32 result = begin(channel);
    s32 number;
    u8 *dir, *fat;
    u32 block;

    if (result < 0) {
        return result;
    }
    dir = currentDir();
    fat = currentFat(channel);
    number = findFile(dir, name);
    if (number < 0) {
        return finish(channel, number);
    }
    block = get16(entryOf(dir, number) + ENTRY_START);
    __builtin_memset(entryOf(dir, number), 0xFF, DIR_ENTRY);
    storeDir(channel, dir);
    while (block != LAST_BLOCK) {
        u32 next = get16(fat + 2 * block);

        if (!isFileBlock(channel, block)) {
            return start(channel, 1, CARD_RESULT_BROKEN, callback);
        }
        put16(fat + 2 * block, 0);
        put16(fat + FAT_FREE, get16(fat + FAT_FREE) + 1);
        block = next;
    }
    storeFat(channel, fat);
    return start(channel, 2, CARD_RESULT_READY, callback);
}

s32 CARDDelete(s32 channel, char* name) {
    return waitFor(channel, CARDDeleteAsync(channel, name, NULL));
}

static s32 startCopy(CARDFileInfo* file, void* buffer, s32 length, s32 offset, CARDCallback callback, BOOL writing) {
    s32 result, size;
    const u8* entry;
    u32 unit = writing ? BLOCK : CARD_READ_SIZE;
    struct CardSlot* slot;

    if (!writing && (offset % unit != 0 || length % unit != 0)) {
        return CARD_RESULT_FATAL_ERROR;
    }
    result = begin(file->chan);
    if (result < 0) {
        return result;
    }
    if (!isFileBlock(file->chan, file->iBlock)) {
        return finish(file->chan, CARD_RESULT_FATAL_ERROR);
    }
    entry = entryOf(currentDir(), file->fileNo);
    size = get16(entry + ENTRY_LENGTH) * BLOCK;
    if (offset >= size || offset + length > size) {
        return finish(file->chan, CARD_RESULT_LIMIT);
    }
    if (offset % unit != 0 || length % unit != 0) {
        return finish(file->chan, CARD_RESULT_FATAL_ERROR);
    }
    result = writing ? access(entry) : readAccess(entry);
    if (result < 0) {
        return finish(file->chan, result);
    }
    slot = &slots[file->chan];
    start(file->chan, (length + BLOCK - 1) / BLOCK + writing, CARD_RESULT_READY, callback);
    slot->copy = writing ? WRITE : READ;
    slot->buffer = buffer;
    slot->file = file->fileNo;
    slot->offset = offset;
    slot->length = length;
    slot->toTransfer = length;
    return CARD_RESULT_READY;
}

s32 CARDReadAsync(CARDFileInfo* file, void* data, s32 length, s32 offset, CARDCallback callback) {
    return startCopy(file, data, length, offset, callback, FALSE);
}

s32 CARDRead(CARDFileInfo* file, void* data, s32 length, s32 offset) {
    return waitFor(file->chan, CARDReadAsync(file, data, length, offset, NULL));
}

s32 CARDWriteAsync(CARDFileInfo* file, void* data, s32 length, s32 offset, CARDCallback callback) {
    return startCopy(file, data, length, offset, callback, TRUE);
}

s32 CARDWrite(CARDFileInfo* file, void* data, s32 length, s32 offset) {
    return waitFor(file->chan, CARDWriteAsync(file, data, length, offset, NULL));
}

/* Where the parts of a file's head are: banner, icons and their colours, then the data. */
static void setOffsets(CARDStat* status) {
    u32 offset = status->iconAddr;
    BOOL icons = FALSE;

    if (offset == 0xFFFFFFFF) {
        status->bannerFormat = 0;
        status->iconFormat = 0;
        status->iconSpeed = 0;
        offset = 0;
    }
    status->offsetBanner = status->offsetBannerTlut = status->offsetIconTlut = 0xFFFFFFFF;
    switch (CARDGetBannerFormat(status)) {
    case CARD_STAT_BANNER_C8:
        status->offsetBanner = offset;
        status->offsetBannerTlut = offset + CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT;
        offset = status->offsetBannerTlut + 2 * 256;
        break;
    case CARD_STAT_BANNER_RGB5A3:
        status->offsetBanner = offset;
        offset += 2 * CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT;
        break;
    }
    for (int i = 0; i < CARD_ICON_MAX; i++) {
        u32 format = CARDGetIconFormat(status, i);

        status->offsetIcon[i] = 0xFFFFFFFF;
        if (format == CARD_STAT_ICON_C8 || format == CARD_STAT_ICON_RGB5A3) {
            status->offsetIcon[i] = offset;
            offset += CARD_ICON_WIDTH * CARD_ICON_HEIGHT * format;
            icons |= format == CARD_STAT_ICON_C8;
        }
    }
    if (icons) {
        status->offsetIconTlut = offset;
        offset += 2 * 256;
    }
    status->offsetData = offset;
}

s32 CARDGetStatus(s32 channel, s32 file, CARDStat* status) {
    s32 result;
    const u8* entry;

    if (file < 0 || file >= CARD_MAX_FILE) {
        return CARD_RESULT_FATAL_ERROR;
    }
    result = begin(channel);
    if (result < 0) {
        return result;
    }
    entry = entryOf(currentDir(), file);
    result = readAccess(entry);
    if (result >= 0) {
        __builtin_memcpy(status->gameName, entry, sizeof(status->gameName));
        __builtin_memcpy(status->company, entry + sizeof(status->gameName), sizeof(status->company));
        status->length = get16(entry + ENTRY_LENGTH) * BLOCK;
        __builtin_memcpy(status->fileName, entry + ENTRY_NAME, CARD_FILENAME_MAX);
        status->time = get32(entry + ENTRY_TIME);
        status->bannerFormat = entry[ENTRY_BANNER];
        status->iconAddr = get32(entry + ENTRY_ICON);
        status->iconFormat = get16(entry + ENTRY_ICON_FORMAT);
        status->iconSpeed = get16(entry + ENTRY_ICON_SPEED);
        status->commentAddr = get32(entry + ENTRY_COMMENT);
        setOffsets(status);
    }
    return finish(channel, result);
}

s32 CARDSetStatusAsync(s32 channel, s32 file, CARDStat* status, CARDCallback callback) {
    s32 result;
    u8 *dir, *entry;

    if (file < 0 || file >= CARD_MAX_FILE || (status->iconAddr != 0xFFFFFFFF && status->iconAddr >= CARD_READ_SIZE) ||
        (status->commentAddr != 0xFFFFFFFF && status->commentAddr % BLOCK > BLOCK - CARD_COMMENT_SIZE)) {
        return CARD_RESULT_FATAL_ERROR;
    }
    result = begin(channel);
    if (result < 0) {
        return result;
    }
    dir = currentDir();
    entry = entryOf(dir, file);
    result = access(entry);
    if (result < 0) {
        return finish(channel, result);
    }
    entry[ENTRY_BANNER] = status->bannerFormat;
    put32(entry + ENTRY_ICON, status->iconAddr);
    put16(entry + ENTRY_ICON_FORMAT, status->iconFormat);
    put16(entry + ENTRY_ICON_SPEED, status->iconAddr == 0xFFFFFFFF ? (status->iconSpeed & ~CARD_STAT_SPEED_MASK) | CARD_STAT_SPEED_FAST : status->iconSpeed);
    put32(entry + ENTRY_COMMENT, status->commentAddr);
    setOffsets(status);
    setTime(entry);
    storeDir(channel, dir);
    return start(channel, 1, CARD_RESULT_READY, callback);
}

s32 CARDSetStatus(s32 channel, s32 file, CARDStat* status) {
    return waitFor(channel, CARDSetStatusAsync(channel, file, status, NULL));
}

/* Files for any game or any game of the company are not supported: this game has none. */
s32 CARDSetAttributesAsync(s32 channel, s32 file, u8 attributes, CARDCallback callback) {
    s32 result;
    u8 *dir, *entry;

    if (attributes & ~(CARD_ATTR_PUBLIC | CARD_ATTR_NO_COPY | CARD_ATTR_NO_MOVE)) {
        return CARD_RESULT_NOPERM;
    }
    if (file < 0 || file >= CARD_MAX_FILE) {
        return CARD_RESULT_FATAL_ERROR;
    }
    result = begin(channel);
    if (result < 0) {
        return result;
    }
    dir = currentDir();
    entry = entryOf(dir, file);
    result = access(entry);
    if (result < 0) {
        return finish(channel, result);
    }
    entry[ENTRY_PERMISSION] = attributes;
    storeDir(channel, dir);
    return start(channel, 1, CARD_RESULT_READY, callback);
}

s32 CARDSetAttributes(s32 channel, s32 file, u8 attributes) {
    return waitFor(channel, CARDSetAttributesAsync(channel, file, attributes, NULL));
}

s32 CARDFreeBlocks(s32 channel, s32* bytes, s32* files) {
    s32 result = begin(channel);

    if (result < 0) {
        return result;
    }
    if (bytes != NULL) {
        *bytes = get16(currentFat(channel) + FAT_FREE) * BLOCK;
    }
    if (files != NULL) {
        *files = 0;
        for (s32 i = 0; i < CARD_MAX_FILE; i++) {
            *files += entryOf(currentDir(), i)[ENTRY_NAME] == 0xFF;
        }
    }
    return finish(channel, CARD_RESULT_READY);
}

s32 CARDGetSerialNo(s32 channel, u64* serial) {
    s32 result = begin(channel);

    if (result < 0) {
        return result;
    }
    *serial = 0;
    for (int i = 0; i < 0x20; i += 8) {
        *serial ^= (u64)get32(blocks[0] + i) << 32 | get32(blocks[0] + i + 4);
    }
    return finish(channel, CARD_RESULT_READY);
}

s32 CARDGetResultCode(s32 channel) {
    return channel < 0 || channel >= SLOTS ? CARD_RESULT_FATAL_ERROR : slots[channel].result;
}

s32 CARDGetXferredBytes(s32 channel) { return slots[channel].transferred; }
