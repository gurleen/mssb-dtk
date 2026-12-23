#ifndef __CHALLENGE_CHALLENGE_PROGRESS_H_
#define __CHALLENGE_CHALLENGE_PROGRESS_H_

#include "mssbTypes.h"

void challengeDrawStarsOnMissionMenu(void);
BOOL challenge_hasRecruitedEnoughNonBowserCharacters(void);
int challenge_countRecruitedCharacters(void);
BOOL challenge_isCharRecruited(int charID);
void challenge_leftoverTeammatesJoinBowserJr(void);
void challenge_checkRecruitment(void);
f32 intermediateStatBuffForScoutFlags(void);
f32 intermediateStatBuffForCompletedMissions(int charID);
#if VERSION >= VERSION_JP
int challenge_getStarRank(int charID);
#else // the demos have only getStarRank, which returns the same
#define challenge_getStarRank(charID) getStarRank(charID)
#endif
int getStarRank(int charID);
int countStarMissionsCompleted(int charID);

extern u8 challengeCaptainCharIDs[CHALLENGE_CAPTAIN_COUNT];

#endif // !__CHALLENGE_CHALLENGE_PROGRESS_H_
