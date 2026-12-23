#ifndef __DEBUG_SOUND_TEST_H_
#define __DEBUG_SOUND_TEST_H_

#include "mssbTypes.h"

typedef enum ScrollDir {
    SCROLL_UP,
    SCROLL_DOWN,
    SCROLL_PAGE_UP,
    SCROLL_PAGE_DOWN
} ScrollDir;

typedef struct ScrollListEntry {
    /*0x00*/ const char *text;
    /*0x04*/ u8 pad04[0xC];
} ScrollListEntry; // size 0x10

typedef struct ScrollList {
    /*0x00*/ ScrollListEntry *items;
    /*0x04*/ s32 cursor;
    /*0x08*/ s32 top;
    /*0x0C*/ s32 visible;
    /*0x10*/ s32 total;
} ScrollList; // size 0x14

void sndTestStartAudioLoad(s32 fileIndex, s32 (*pushCallback)(u8 *step));
void sndTestAudioLoaderTask(void);
void scrollListScroll(ScrollList *list, ScrollDir dir);
void scrollListDraw(ScrollList *list);
void scrollListInit(ScrollList *list, ScrollListEntry *items, s32 total, s32 visible);
char *getFileNameFromPath(char *path);
void sndTestInit(void);
void sndTestExit(void);
void sndTestStart(void);
void sndTestTopScreen(void);
void sndTestTrainingSeScreen(void);
void sndTestLoadTrainingSe(void);
void fn_1_A714(void);
s32 sndTestPopGroups(void);
s32 sndTestPushChallengeGroup(u8 *step);
s32 sndTestPushMinigameGroup(u8 *step);
s32 sndTestPushSurroundGroup(u8 *step);
s32 sndTestPushTrainingSeGroups(u8 *step);
s32 sndTestPushSeGroup(u8 *step);
s32 sndTestPushVoice2Group(u8 *step);
s32 sndTestPushVoiceGroup(u8 *step);
void sndTestSurroundScreen(void);
void sndTestLoadSurround(void);
void sndTestSeScreen(void);
void sndTestLoadSe(void);
void sndTestVoice2Screen(void);
void sndTestLoadVoice2(void);
void sndTestStopFx(s16 voice);
s32 sndTestStartFx(s16 fxid);
void sndTestVoiceScreen(void);
void sndTestLoadVoice(void);

#endif // !__DEBUG_SOUND_TEST_H_
