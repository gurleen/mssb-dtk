#ifndef __GAME_MATCH_SETUP_TABLE_SHAPES_H_
#define __GAME_MATCH_SETUP_TABLE_SHAPES_H_

// Types and sizes shared by gameplay_tables.c and gameplay_tables.h, for tables whose shape differs between versions.

#include "mssbTypes.h"

#if VERSION >= VERSION_EU
typedef s16 ThrowSpeed; // the 50 Hz speeds don't fit in a u8
#else
typedef u8 ThrowSpeed;
#endif

// Columns of pitchSpeedScaler: the speed divisor, the slowdown per frame, and the part of a Peach or Daisy star
// pitch, {Peach, Daisy} from and to, in which its effect plays.
typedef enum _PITCH_SPEED_SCALER {
    PITCH_SPEED_SCALER_DIVISOR = 0,
    PITCH_SPEED_SCALER_DECELERATION = 1,
#if VERSION >= VERSION_EU
    PITCH_SPEED_SCALER_EFFECT_FROM = 2,
#else
    PITCH_SPEED_SCALER_EFFECT_FROM = 8, // [2] to [7] aren't used
#endif
    PITCH_SPEED_SCALER_EFFECT_TO = PITCH_SPEED_SCALER_EFFECT_FROM + 2,
    PITCH_SPEED_SCALER_COUNT = PITCH_SPEED_SCALER_EFFECT_TO + 2,
} PITCH_SPEED_SCALER;

#endif // !__GAME_MATCH_SETUP_TABLE_SHAPES_H_
