#ifndef _TYPES_H
#define _TYPES_H

#include "BuildSettings.h"

typedef int BOOL;
#ifndef __cplusplus
typedef unsigned char bool;
#endif
typedef unsigned int uint;

typedef signed char s8;
typedef signed short s16;
#ifdef __MWERKS__
typedef signed long s32;
typedef unsigned long u32;
#else
// long has 64 bits on most 64-bit targets.
typedef signed int s32;
typedef unsigned int u32;
#endif
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef long double f128;
typedef volatile f32 vf32;
typedef volatile f64 vf64;
typedef volatile f128 vf128;

#ifdef __MWERKS__
typedef u32 size_t;
#else
typedef __SIZE_TYPE__ size_t;
#endif
typedef u32 unknown;

typedef char* Ptr;

#ifndef __cplusplus
typedef u16 wchar_t;
#endif

// An integer that holds a pointer, for address arithmetic. The same as u32 on the console.
#ifdef __MWERKS__
typedef u32 uptr;
#else
typedef __UINTPTR_TYPE__ uptr;
#endif

// Basic defines to allow newer-like C++ code to be written
#define TRUE  1
#define FALSE 0
#define NULL  ((void*)0)
#define nullptr 0

// Sets specific flag to 1
#define SET_FLAG(x, val) (x |= (val))

// Resets specific flag from (val) back to 0
#define RESET_FLAG(x, val) (x &= ~(val))

// Return 1 if flag is set, 0 if flag is not set
#define IS_FLAG(x, val) (x & val)

// Array size define
#define ARRAY_SIZE(o) (sizeof((o)) / sizeof(*(o)))

// Align X to the previous N bytes (N must be power of two)
#define ALIGN_PREV(X, N) ((X) & ~((N)-1))

// Align X to the next N bytes (N must be power of two)
#define ALIGN_NEXT(X, N) ALIGN_PREV(((X) + (N)-1), N)

// True if X is aligned to N bytes, else false
#define IS_ALIGNED(X, N) ((X & ((N)-1)) == 0)

// True if X is not aligned to N bytes, else false
#define IS_NOT_ALIGNED(X, N) (((X) & ((N)-1)) != 0)

// Align object to num bytes (num should be power of two)
#define ATTRIBUTE_ALIGN(num) __attribute__((aligned(num)))

// Checks if a flag is set in a bitfield
#define IS_FLAG_SET(flags, bitsFromLSB) (((flags) >> (bitsFromLSB)&1))

// For functions that return 0 on a success and -1 on failure
#define EXIT_SUCCESS 0
#define EXIT_FAILURE -1

#define ASSERT_HANG(cond) \
	if (!(cond)) {        \
		while (true) { }  \
	}

// Get the maximum of two values
#define MAX(a, b) (((a) > (b)) ? (a) : (b))

// Get the minimum of two values
#define MIN(a, b) (((a) < (b)) ? (a) : (b))

// Rounds a float to a u8
#define ROUND_F32_TO_U8(a) a >= 0.0f ? a + 0.5f : a - 0.5f

#define ROUND_UP(x, align) (((x) + (align)-1) & (-(align)))
#define ROUND_DOWN(x, align) ((x) & -(align))

// Number of bytes in a kilobyte
#define KILOBYTE_BYTECOUNT 1024

#ifdef __MWERKS__
#define WEAKFUNC        __declspec(weak)
#define DECL_SECT(name) __declspec(section name)
#define ASM             asm
// A return the original function lacks. MWCC leaves whatever is in r3.
#define MISSING_RETURN(value)
// A local the original function can read before it sets it. MWCC leaves whatever is in its register or stack slot.
#define UNSET(value)
// Declared extern before its users and defined static after them, which only MWCC accepts.
#define LATE_STATIC static
// Several units define this variable and the linker keeps one. MWCC needs -common on (docs/common_bss.md).
#define COMMON
// A word or halfword whose bytes are also read one by one: the value that puts the first byte at the top.
#define BE16(value) (value)
#define BE32(value) (value)
// The byte of an RGBA word that holds a channel (0 red to 3 alpha).
#define RGBA_CHANNEL(channel) (channel)
// a * b + c and a * b - c in one step, rounded once, where a result depends on it. MWCC emits fmadds and fmsubs.
#define MUL_ADD(a, b, c) ((a) * (b) + (c))
#define MUL_SUB(a, b, c) ((a) * (b) - (c))
#else
#define WEAKFUNC
#define DECL_SECT(name)
#define ASM
#define MISSING_RETURN(value) return value
#define UNSET(value) = value
#define LATE_STATIC
#define COMMON __attribute__((weak))
// Set where the first bitfield or byte of a word is its lowest one. MWCC and the console are the other way round.
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define LITTLE_ENDIAN_CPU
#define BE16(value) __builtin_bswap16(value)
#define BE32(value) __builtin_bswap32(value)
#define RGBA_CHANNEL(channel) (3 - (channel))
#else
#define BE16(value) (value)
#define BE32(value) (value)
#define RGBA_CHANNEL(channel) (channel)
#endif
#define MUL_ADD(a, b, c) ((f32)((f64)(a) * (b) + (f32)(c)))
#define MUL_SUB(a, b, c) ((f32)((f64)(a) * (b) - (f32)(c)))
// MWCC intrinsics
#define __memcpy __builtin_memcpy
static inline int __abs(int n) {
    return n < 0 ? -n : n;
}
#endif

#endif // _TYPES_H
