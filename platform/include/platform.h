#ifndef PLATFORM_H
#define PLATFORM_H

#include "types.h"

/* What the platform layer asks of its host (tests/headless/run.mjs). */
#define HOST(name) __attribute__((import_module("host"), import_name(#name))) extern

HOST(report) void hostReport(const char* text, u32 length);
/* Ends the run. */
HOST(panic) _Noreturn void hostPanic(const char* text, u32 length);
/* Copies a part of a file on the disc into memory. Returns the bytes copied. */
HOST(readFile) u32 hostReadFile(s32 entry, u32 offset, void* destination, u32 size);
/* Fills in the ports that have a controller, as they are before PADClamp, and sets their err to PAD_ERR_NONE.
 * status points to four PADStatus of 12 bytes. Returns PADRead's result: the top bit for port 0, the next for port 1, and so on. */
HOST(readPads) u32 hostReadPads(void* status);
/* The bytes of the memory card in a slot, 0 or 1. Its size is 0 if the slot is empty, else a multiple of 0x80000, the smallest card. */
HOST(cardSize) u32 hostCardSize(s32 slot);
HOST(readCard) void hostReadCard(s32 slot, u32 offset, void* destination, u32 size);
HOST(writeCard) void hostWriteCard(s32 slot, u32 offset, void* source, u32 size);
/* A retrace has passed. The host ends the run here by throwing. */
HOST(retrace) void hostRetrace(u32 count);
/* simulate1FrameOfTheGame has returned. */
HOST(simulated) void hostSimulated(void);

/* Files on the disc. The numbers stand for DVD entry numbers. */
enum { DISC_FILE_PROGRAMS = 1 /* aaaa.dat */, DISC_FILE_DATA = 2 /* ZZZZ.dat */, DISC_FILE_OTHER = 3 };

/* ar.c */
void* aramPointer(u32 address, u32 size);

/* os.c */
_Noreturn void platformPanic(const char* format, ...);
int platformFormat(char* out, u32 size, const char* format, __builtin_va_list arguments);

/* vi.c: lets one retrace pass. */
void platformRetrace(void);

/* estimate.c: a * b + c with one rounding. tools/multiply_add.py puts calls of both into the game's code. */
f64 platformFusedMultiplyAdd(f64 a, f64 b, f64 c);
f32 platformMultiplyAdd(f32 a, f32 b, f32 c);

/* card.c: called at each retrace, before the game's callbacks. */
void platformCardRetrace(void);

/* frame.c: called before each retrace. */
void platformSkipOpening(void);
void platformReportProgress(u32 retrace);

/* modules.c: the REL that ARAMTransfer has just read. */
void platformPrepareModule(void* image);

#endif
