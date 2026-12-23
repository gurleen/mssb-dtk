/* Threads, memory arena, reports. There is one thread: starting another one does nothing. */
#include "platform.h"
#include "Dolphin/os.h"
#include "Dolphin/PPCArch.h"
#include "main/graphics/graphic_state.h"
#include "main/movie/movie.h"

u32 __OSBusClock = 162000000;
u32 __OSCoreClock = 486000000;

/* ---- Reports ---- */

static int putNumber(char* out, u32 value, int isSigned, u32 base, int upper, int width, char pad) {
    char digits[12];
    int count = 0, length = 0, negative = isSigned && (s32)value < 0;

    if (negative) {
        value = -value;
    }
    do {
        u32 digit = value % base;
        digits[count++] = digit < 10 ? '0' + digit : (upper ? 'A' : 'a') + digit - 10;
        value /= base;
    } while (value != 0);
    if (negative && pad == '0') {
        out[length++] = '-';
    }
    for (width -= count + negative; width > 0; width--) {
        out[length++] = pad;
    }
    if (negative && pad != '0') {
        out[length++] = '-';
    }
    while (count > 0) {
        out[length++] = digits[--count];
    }
    return length;
}

/* The conversions the game uses: d i u x X c s f p, with a width and zero padding. */
int platformFormat(char* out, u32 size, const char* format, __builtin_va_list arguments) {
    char part[64];
    u32 used = 0;

    while (*format != '\0' && used + sizeof(part) < size) {
        const char* text = part;
        int length = 0, width = 0;
        char pad = ' ';

        if (*format != '%') {
            out[used++] = *format++;
            continue;
        }
        format++;
        if (*format == '0') {
            pad = '0';
        }
        while (*format == '-' || *format == '.' || *format == 'l' || *format == 'h' || (*format >= '0' && *format <= '9')) {
            if (*format >= '0' && *format <= '9' && width < 4) {
                width = width * 10 + *format - '0';
            }
            format++;
        }
        switch (*format) {
        case 'd':
        case 'i':
            length = putNumber(part, __builtin_va_arg(arguments, int), TRUE, 10, FALSE, width, pad);
            break;
        case 'u':
            length = putNumber(part, __builtin_va_arg(arguments, u32), FALSE, 10, FALSE, width, pad);
            break;
        case 'x':
        case 'X':
        case 'p':
            length = putNumber(part, __builtin_va_arg(arguments, u32), FALSE, 16, *format == 'X', width, pad);
            break;
        case 'c':
            part[length++] = __builtin_va_arg(arguments, int);
            break;
        case 'f': {
            f64 value = __builtin_va_arg(arguments, f64);
            if (value < 0) {
                part[length++] = '-';
                value = -value;
            }
            if (!(value < 4e9)) {
                part[length++] = '?';
                break;
            }
            length += putNumber(part + length, (u32)value, FALSE, 10, FALSE, 0, ' ');
            part[length++] = '.';
            length += putNumber(part + length, (u32)((value - (u32)value) * 10000), FALSE, 10, FALSE, 4, '0');
            break;
        }
        case 's':
            text = __builtin_va_arg(arguments, const char*);
            while (text[length] != '\0') {
                length++;
            }
            break;
        default:
            part[length++] = *format;
            break;
        }
        if (*format != '\0') {
            format++;
        }
        for (int i = 0; i < length && used + 1 < size; i++) {
            out[used++] = text[i];
        }
    }
    out[used] = '\0';
    return used;
}

static char message[1024];

void OSReport(const char* format, ...) {
    __builtin_va_list arguments;

    __builtin_va_start(arguments, format);
    hostReport(message, platformFormat(message, sizeof(message), format, arguments));
    __builtin_va_end(arguments);
}

void OSPanic(const char* file, int line, const char* format, ...) {
    __builtin_va_list arguments;

    OSReport("OSPanic in %s:%d\n", file, line);
    __builtin_va_start(arguments, format);
    hostPanic(message, platformFormat(message, sizeof(message), format, arguments));
}

void platformPanic(const char* format, ...) {
    __builtin_va_list arguments;

    __builtin_va_start(arguments, format);
    hostPanic(message, platformFormat(message, sizeof(message), format, arguments));
}

/* ---- Memory ---- */

#define ARENA_SIZE 0x1800000

static u8 arena[ARENA_SIZE] ATTRIBUTE_ALIGN(32);
static void* arenaLo = arena;

void* OSGetArenaLo(void) { return arenaLo; }
void* OSGetArenaHi(void) { return arena + ARENA_SIZE; }
void OSSetArenaLo(void* address) { arenaLo = address; }

/* ---- Threads ---- */

static OSThread mainThread;
static OSThreadQueue* wokenQueue;

OSThread* OSGetCurrentThread() { return &mainThread; }
BOOL OSCreateThread(OSThread* thread, OSThreadStartFunction start, void* param, void* stack, u32 stackSize, OSPriority priority, u16 attributes) {
    return TRUE;
}
s32 OSResumeThread(OSThread* thread) { return 1; }
s32 OSSuspendThread(OSThread* thread) { return 0; }
void OSCancelThread(OSThread* thread) { }
BOOL OSIsThreadSuspended(OSThread* thread) { return FALSE; }

void OSInitThreadQueue(OSThreadQueue* queue) { queue->head = queue->tail = NULL; }
void OSWakeupThread(OSThreadQueue* queue) { wokenQueue = queue; }

/* The main thread only sleeps for a retrace. */
void OSSleepThread(OSThreadQueue* queue) {
    if (queue != &g_Graphic.retraceQueue) {
        platformPanic("OSSleepThread: nothing can wake this queue");
    }
    wokenQueue = NULL;
    while (wokenQueue != queue) {
        platformRetrace();
    }
}

void OSInitSemaphore(OSSemaphore* semaphore, s32 count) { semaphore->num = count; }
/* The threads that would signal do not run, so waiting always succeeds. */
s32 OSWaitSemaphore(OSSemaphore volatile* semaphore) { return 1; }
s32 OSSignalSemaphore(OSSemaphore* semaphore) { return 0; }

void OSInitMessageQueue(OSMessageQueue* queue, OSMessage* messages, s32 count) {
    OSInitThreadQueue(&queue->queueSend);
    OSInitThreadQueue(&queue->queueReceive);
    queue->msgArray = messages;
    queue->msgCount = count;
    queue->firstIndex = 0;
    queue->usedCount = 0;
}

/* Only the movies have a queue. This does the work of their two threads, with movies that end as soon as they start.
 * tests/headless/reference.py does the same. The video has the smallest size that the player can divide by. */
BOOL OSSendMessage(OSMessageQueue* queue, OSMessage value, s32 flags) {
    switch ((s32)value) {
    case MOVIE_MSG_OPEN:
        currentMovie->video.width = currentMovie->video.height = 16;
        currentMovie->video.hSampling = currentMovie->video.vSampling = 2;
        movieOpened = TRUE;
        break;
    case MOVIE_MSG_PLAY:
    case MOVIE_MSG_STOP:
        if (currentMovie != NULL) {
            currentMovie->flags = MOVIE_STOPPED;
            currentMovie = NULL;
        }
        break;
    case MOVIE_MSG_CLOSE:
        movieOpened = FALSE;
        break;
    case MOVIE_MSG_QUIT:
        movieInitialized = FALSE;
        break;
    }
    return FALSE;
}
BOOL OSReceiveMessage(OSMessageQueue* queue, OSMessage* value, s32 flags) { return FALSE; }

BOOL OSDisableInterrupts() { return TRUE; }
BOOL OSEnableInterrupts() { return TRUE; }
BOOL OSRestoreInterrupts(BOOL level) { return TRUE; }

/* ---- Console ---- */

u32 OSGetResetCode() { return 0; }
BOOL OSGetResetButtonState() { return FALSE; }
void OSResetSystem(int reset, u32 code, BOOL forceMenu) { platformPanic("OSResetSystem(%d, %x)", reset, code); }
u32 OSGetSoundMode() { return OS_SOUND_MODE_STEREO; }
void OSSetSoundMode(u32 mode) { }
u32 OSGetProgressiveMode() { return OS_PROGRESSIVE_MODE_OFF; }
void OSSetProgressiveMode(u32 on) { }

/* ---- Caches ---- */

void DCFlushRange(void* address, u32 size) { }
void DCFlushRangeNoSync(void* address, u32 size) { }
void DCInvalidateRange(void* address, u32 size) { }
void DCStoreRange(void* address, u32 size) { }
void DCStoreRangeNoSync(void* address, u32 size) { }
void ICInvalidateRange(void* address, u32 size) { }
void PPCSync() { }
u32 PPCMfhid2() { return 0; }

/* An ordinary array stands in for the locked cache, so these copy at once. 0 blocks means 128. */
void LCEnable() { }
void LCQueueWait(u32 length) { }
void LCLoadBlocks(void* destination, void* source, u32 blocks) { __memcpy(destination, source, (blocks != 0 ? blocks : 128) * 32); }
void LCStoreBlocks(void* destination, void* source, u32 blocks) { __memcpy(destination, source, (blocks != 0 ? blocks : 128) * 32); }

u32 LCLoadData(void* destination, void* source, u32 size) {
    __memcpy(destination, source, ALIGN_NEXT(size, 32));
    return (ALIGN_NEXT(size, 32) / 32 + 127) / 128;
}

u32 LCStoreData(void* destination, void* source, u32 size) {
    return LCLoadData(destination, source, size);
}
