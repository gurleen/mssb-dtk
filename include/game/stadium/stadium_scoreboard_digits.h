#ifndef __GAME_STADIUM_STADIUM_SCOREBOARD_DIGITS_H_
#define __GAME_STADIUM_STADIUM_SCOREBOARD_DIGITS_H_

#include "mssbTypes.h"

struct DrawCallbackNode;

void scoreboardDigits_drawDigit(int digit, f32 x, f32 y);
void scoreboardDigits_setupGX(void);
void scoreboardDigits_drawNumber(u8 position);
void scoreboardDigits_draw(struct DrawCallbackNode* node);
void scoreboardDigits_updateValues(void);
void scoreboardDigits_update(void);
void scoreboardDigits_setTexture(void* texture, int subTexture);
void scoreboardDigits_stop(void);
#if VERSION >= VERSION_US
void scoreboardDigits_start(void* texture, int subTexture);
#else
void scoreboardDigits_start(void);
#endif

#endif // !__GAME_STADIUM_STADIUM_SCOREBOARD_DIGITS_H_
