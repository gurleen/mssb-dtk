#ifndef __GAME_MATCH_SETUP_CHARACTER_CONSTANTS_H_
#define __GAME_MATCH_SETUP_CHARACTER_CONSTANTS_H_

#include "mssbTypes.h"
#include "main/system/video_rate.h"
#include "main/ui/ui_records.h"

typedef struct _BatterReachStruct {
    /*0x000*/ f32 HorizontalRangeNear;
    /*0x004*/ f32 HorizontalRangeFar;
    /*0x008*/ f32 VerticalRangeFront;
    /*0x00C*/ f32 VerticalRangeBack;
    /*0x010*/ f32 batOffsetFromBatterX;
    /*0x014*/ f32 batOffsetFromBatterZ;
    /*0x018*/ f32 BoxMoveSpeed;
    /*0x01C*/ f32 PitchingHeight;
    /*0x020*/ f32 TrimmedBat;
} BatterReachStruct; // size: 0x24

// Defined in character_constants.c.
/* Per character, in cm; roster_init.c copies them (x0.01, size-scaled) into InMemFielder.hitbox[].
 * Names are Ghidra's HitboxConsts, kept where the hitbox[] slot they feed agrees. */
typedef struct _FielderHitboxConstsEntry {
    /*0x00*/ s16 airOrFastRadius;    // -> hitbox[0]
    /*0x02*/ s16 groundRadius;       // -> hitbox[1]
    /*0x04*/ s16 centredCatchRadius; // -> hitbox[2]
    /*0x06*/ s16 height;             // -> hitbox[3]
    /*0x08*/ s16 diveCatchDistance;  // not copied; Ghidra: reachingUpLowerbound
    /*0x0A*/ s16 runnerCheckHeight;  // -> hitbox[6]: a runner decision (runner.c) asks if the ball is below it
    /*0x0C*/ s16 diveRange;          // -> hitbox[7]
    /*0x0E*/ s16 infieldDiveHeight;  // -> hitbox[8]
} FielderHitboxConstsEntry;

extern BatterReachStruct BatterHitbox[]; // [NUM_CHOOSABLE_CHARACTERS]
extern u8 ChargePowerConstants[][2]; // charge frames: {fully charged, power starts to drop}

extern u8 fielderHiddenAtBat[0x10];
extern UIRecordDescriptor flameSpriteRecords[0x520 / sizeof(UIRecordDescriptor)];
extern u8 runnerHiddenAtBat[8];
extern u8 hitByPitchHitboxes[0x60];
extern u8 batterRunDelayFrames[VIDEO_RATES];
extern s16 runnerAnimFrames[][3]; // [NUM_CHOOSABLE_CHARACTERS]
extern FielderHitboxConstsEntry FielderHitboxConsts[]; // [NUM_CHOOSABLE_CHARACTERS + 1]
extern u8 throwWindupReleaseFrames[0x110];
extern u8 bodyCheckAnimFrames[][4]; // [NUM_CHOOSABLE_CHARACTERS]
#if VERSION >= VERSION_JP
extern u8 wallJumpAnimLeadFrames[VIDEO_RATES];
#define WALL_JUMP_ANIM_LEAD_FRAMES(charID) wallJumpAnimLeadFrames[VIDEO_RATE]
#else // the demos have one value for each character
extern u8 wallJumpAnimLeadFrames[NUM_CHOOSABLE_CHARACTERS];
#define WALL_JUMP_ANIM_LEAD_FRAMES(charID) wallJumpAnimLeadFrames[charID]
#endif
extern s16 characterHeightsCm[]; // [NUM_CHOOSABLE_CHARACTERS]
// See celebrationVoiceFrames for the columns.
#if VERSION >= VERSION_JP
extern s16 celebrationVoiceFrames[0x82];
#define CELEBRATION_VOICE_FRAME(row, column) celebrationVoiceFrames[(row) * 4 + (column)]
#else // the demos have no championship column, and use bytes
extern u8 celebrationVoiceFrames[0x60];
#define CELEBRATION_VOICE_FRAME(row, column) celebrationVoiceFrames[(row) * 3 + (column)]
#endif

#endif // !__GAME_MATCH_SETUP_CHARACTER_CONSTANTS_H_
