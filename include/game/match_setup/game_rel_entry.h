#ifndef __GAME_MATCH_SETUP_GAME_REL_ENTRY_H_
#define __GAME_MATCH_SETUP_GAME_REL_ENTRY_H_

#include "mssbTypes.h"

void _prolog(void);
void _epilog(void);
void debugStadiumPicker(void);
void debugLoadRosters(void);

void sceneFx_queueClearPaused(void);
BOOL rebalanceUIPassSizes(s32* src, s32* dst);
void setSpriteLayerSizes(void* arg0);
void resetEffectState(void);

#endif // !__GAME_MATCH_SETUP_GAME_REL_ENTRY_H_
