/* The parts of the C library that the repository has only as assembly or as empty functions. The rest (the maths
 * functions, rand) is compiled from libs/PowerPC_EABI_Support, so that results equal the console's. */
#include "platform.h"
#include "string.h"
#undef memcpy
#undef memset
#include "math.h"

void* memcpy(void* destination, const void* source, size_t size) {
    __asm__("local.get %0\nlocal.get %1\nlocal.get %2\nmemory.copy 0, 0" : : "r"(destination), "r"(source), "r"(size));
    return destination;
}

void* memmove(void* destination, const void* source, size_t size) { return memcpy(destination, source, size); }

void* memset(void* destination, int value, size_t size) {
    __asm__("local.get %0\nlocal.get %1\nlocal.get %2\nmemory.fill 0" : : "r"(destination), "r"(value), "r"(size));
    return destination;
}

int memcmp(const void* a, const void* b, size_t size) {
    const u8 *x = a, *y = b;

    for (; size != 0; size--, x++, y++) {
        if (*x != *y) {
            return *x < *y ? -1 : 1;
        }
    }
    return 0;
}

size_t strlen(const char* text) {
    size_t length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

int strncmp(const char* a, const char* b, size_t size) {
    for (; size != 0; size--, a++, b++) {
        if (*a != *b || *a == '\0') {
            return (u8)*a - (u8)*b;
        }
    }
    return 0;
}

int strcmp(const char* a, const char* b) { return strncmp(a, b, ~(size_t)0); }

char* strncpy(char* destination, const char* source, size_t size) {
    char* out = destination;

    for (; size != 0; size--) {
        *out++ = *source;
        if (*source != '\0') {
            source++;
        }
    }
    return destination;
}

f64 fabs(f64 x) { return __builtin_fabs(x); }
f32 fabsf(f32 x) { return __builtin_fabsf(x); }
f32 sinf(f32 x) { return (f32)sin(x); }
f32 cosf(f32 x) { return (f32)cos(x); }
f32 tanf(f32 x) { return (f32)tan(x); }
f32 acosf(f32 x) { return (f32)acos(x); }
/* The console's is written out bit by bit (e_sqrt.c). Both round correctly. */
f64 sqrt(f64 x) { return __builtin_sqrt(x); }
f64 pow(f64 x, f64 y) { return __ieee754_pow(x, y); }
f64 atan2(f64 y, f64 x) { return __ieee754_atan2(y, x); }
f64 scalbn(f64 x, int y) { return ldexp(x, y); }

/* The other C libraries keep it per thread. */
int errno;
