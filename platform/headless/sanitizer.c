/* What Clang's undefined behaviour sanitizer calls in a --debug build. Each place is reported once and the game goes on. */
#include "Dolphin/os.h"
#include "platform.h"

typedef struct Place {
    const char* file;
    u32 line, column;
} Place;

__attribute__((no_sanitize("undefined"))) static void report(Place* place, const char* what, u32 value) {
    if (place->line != 0xFFFFFFFF) {
        OSReport("%s:%d: %s (%x)\n", place->file, place->line, what, value);
        place->line = 0xFFFFFFFF; /* the sanitizer's own mark for a reported place */
    }
}

/* The data of every check begins with its place. */
void __ubsan_handle_out_of_bounds(void* data, u32 index) { report(data, "index out of bounds", index); }
void __ubsan_handle_type_mismatch_v1(void* data, u32 pointer) { report(data, "null pointer or too small an object", pointer); }
void __ubsan_handle_pointer_overflow(void* data, u32 base, u32 result) { report(data, "address outside the object", base); }
void __ubsan_handle_divrem_overflow(void* data, u32 a, u32 b) { report(data, "division", a); }
void __ubsan_handle_float_cast_overflow(void* data, u32 value) { report(data, "float too large for the integer", value); }
void __ubsan_handle_load_invalid_value(void* data, u32 value) { report(data, "impossible value", value); }
void __ubsan_handle_builtin_unreachable(void* data) { report(data, "unreachable code", 0); }
void __ubsan_handle_missing_return(void* data) { report(data, "missing return", 0); }
void __ubsan_handle_nonnull_arg(void* data) { report(data, "null argument", 0); }
