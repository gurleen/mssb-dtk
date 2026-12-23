#include "main/mcard/save.h"
#include "main/challenge/unlocks.h"

ChallengeState g_Challenge;
u8 challengeRecruitMask[NUM_CHOOSABLE_CHARACTERS];
u8 superstarUnlocked[0xF8];
u8 g_MinigameRecords[0x454] ATTRIBUTE_ALIGN(4);
SaveMirror g_SaveMirror;
