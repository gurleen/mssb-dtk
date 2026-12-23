#ifndef __MAIN_SYSTEM_MAIN_H_
#define __MAIN_SYSTEM_MAIN_H_

#include "mssbTypes.h"

void PostRetraceCallback(u32 retraceCount);

void main(void);
extern u8 drawBufferIndex;
extern s32 s32ProgId; // disc entry numbers of aaaa.dat and ZZZZ.dat
extern s32 s32DataId;

void setBlackScreenCallback(void (*callback)(s32));
void enableReset(void);
void* setActiveDecoder(void* p);
u8 isDiscErrorActive(void);
void registerBaseSceneTasks(void);
void PrepFilesToBeLoaded(void);
#if VERSION < VERSION_JP // after a match the demos go to the title screen, and to the menus only if this was set to 1
void setReturnToMenuAfterMatch(int value);
#endif

extern u8 challengeSelectState[8];
#if VERSION < VERSION_JP // only the demos go back to the title screen after a match
extern s32 returnToMenuAfterMatch;
#endif

#endif // !__MAIN_SYSTEM_MAIN_H_
