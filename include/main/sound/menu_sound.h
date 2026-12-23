#ifndef __SOUND_MENU_SOUND_H_
#define __SOUND_MENU_SOUND_H_

#include "mssbTypes.h"
#include "main/sound/sound_ids.h"
#include "musyx/musyx.h"

SND_VOICEID playPlayerSelectedSound(int charID);

SND_VOICEID playChallengeSound(int index);
BOOL isSoundPlaying(SND_VOICEID voice);
void requestMenuSoundGroupLoad(void* item);
int pushCharacterSelectSoundGroup(u8* step);
int pushChallengeSoundGroup(u8* step);
int pushDictionaryAudioGroup(u8* step);
void stopMenuVoice2(void);

#endif // !__SOUND_MENU_SOUND_H_
