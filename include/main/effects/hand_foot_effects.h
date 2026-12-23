#ifndef __EFFECTS_HAND_FOOT_EFFECTS_H_
#define __EFFECTS_HAND_FOOT_EFFECTS_H_

#include "mssbTypes.h"
#include "main/model/character_model.h"

void pitcherTakesMoundEffect(CharacterModel* obj, int arg1, int arg2, f32 frame);

/* Ground under an effect: picks its dust colour and whether grass flies up. Ground is
 * everything that is not grass or water. */
enum {
    SURFACE_MARIO_GROUND = 0,
    SURFACE_MARIO_GRASS = 1,
    SURFACE_PEACH_GROUND = 2,
    SURFACE_PEACH_GRASS = 3,
    SURFACE_PEACH_WATER = 4,
    SURFACE_CASTLE = 5,
    SURFACE_YOSHI_GROUND = 6,
    SURFACE_YOSHI_GRASS = 7,
    SURFACE_DK_GROUND = 8,
    SURFACE_DK_WATER = 9,
    SURFACE_WARIO_GROUND = 10,
    SURFACE_WARIO_GRASS = 11,
    SURFACE_TOY_FIELD = 12,
    SURFACE_COUNT
};

int getStadiumSurface(STADIUM_ID stadiumID, int collisionType);

void setAnimEffectsEnabled(BOOL value);
s32 getMarioHandFireStarted(void);
BOOL marioHandOnFire_endFireAnimation(BOOL clear);

extern s16 baseSlideDustStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 baseSlideDustEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 bodyCheckSlideDustStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 bodyCheckSlideDustEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 homeOrBackSlideDustStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 homeOrBackSlideDustEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 slidingCatchThrowDustStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 slidingCatchThrowDustEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 slidingCatchDustStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 slidingCatchDustEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 skidDustStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 skidDustEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 onFireStartFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 onFireEndFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s16 hitByPitchFallFrames[]; // [NUM_CHOOSABLE_CHARACTERS]
extern s32 lbl_803CB850[];
s32 takeDryBonesHitByPitch(BOOL clear);
s32 takePeteyHitByPitch(BOOL clear);
void updateKnockbackDust(s32 index);
void startKnockbackDust(s32 index);
void setEffectTexture(void* texture);
void runAnimEffectOfType(s32 type, CharacterModel* obj, s32 b, s32 c, f32 frame);
void runAnimEffect(CharacterModel* obj, s32 index, s32 surface, f32 frame);

#endif // !__EFFECTS_HAND_FOOT_EFFECTS_H_
