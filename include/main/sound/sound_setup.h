#ifndef __MAIN_SOUND_SOUND_SETUP_H_
#define __MAIN_SOUND_SOUND_SETUP_H_

#include "mssbTypes.h"
#include "main/sound/sound_ids.h"
#include "main/system/scene_task_list.h"
#include "musyx/musyx.h"

void initSoundHooksAndEffects(void);
/* Header of a loaded audio group file: four offsets (relocated to pointers once loaded)
 * that sndPushGroup takes. */
typedef struct AudioGroupHeader {
    /* 0x00 */ void* projectData;
    /* 0x04 */ u32 _04;
    /* 0x08 */ void* sampleDir;
    /* 0x0C */ u32 _0C;
    /* 0x10 */ void* pool;
    /* 0x14 */ u32 _14;
    /* 0x18 */ void* samples;
} AudioGroupHeader;

/* Request handed to queueFileLoad (the ARAM load queue) for one audio group file. */
typedef struct AudioGroupRequest {
    /* 0x00 */ u32 fileIndex;
    /* 0x04 */ void (*onLoaded)(struct AudioGroupRequest*);
    /* 0x08 */ DrawingSceneStruct* task; // its state is set to 1 when the file is ready
} AudioGroupRequest;

BOOL pushSoundGroup(u16 groupId, AudioGroupHeader* header);
BOOL pushCommonSoundGroup(u8* step);
BOOL popSoundGroupChecked(void);
void requestAudioGroupLoad(AudioGroupRequest* request);
void startAudioFileLoaderTask(u8 fileIndex, int (*callback)(u8* step));
void freeAudioFile(s32 index);
void trimAudioGroupToSamples(AudioGroupHeader** slot);
void relocateAudioGroupHeader(AudioGroupHeader* header);
void setSoundOutputMode(u8 mode);
void restoreSoundOutputMode(u8 mode);
void saveSoundSettings(void);
u8 getFxReverbLevel(void);

typedef struct {
    /* 0x000 */ u8 _000[4];
    /* 0x004 */ void* files[48]; // one per audioFileTable entry
    /* 0x0C4 */ SND_AUX_REVERBHI reverb;
    /* 0x2A4 */ SND_AUX_CHORUS chorus;
    /* 0x340 */ u8 pushedGroupIds[0x390 - 0x340];
    /* 0x390 */ u8 pushedGroupCount;
    /* 0x391 */ u8 musicVolume; // sndVolume level for SND_MUSIC_VOLGROUPS
    /* 0x392 */ u8 fxVolume;    // sndVolume level for SND_FX_VOLGROUPS
    /* 0x393 */ u8 _393[0x396 - 0x393];
    /* 0x396 */ u8 soundMode;   // OSGetSoundMode() at boot
    /* 0x397 */ u8 soundModeSetting; // the saved choice, never mono; soundMode is what plays
    /* 0x398 */ E(u8, BOOL) enableMusic; // 0 stops menu music and crowd sequences
    /* 0x399 */ u8 _399;            // never written. Nonzero would send audio file 1 to a fixed ARAM address
    /* 0x39A */ u8 voiceRosterSlot; // match loading: the roster slot (0-17, both teams) whose voices load next
    /* 0x39B */ u8 _39B;
} AudioFileDescriptors; // size: 0x39C

extern AudioFileDescriptors audioFileDescriptors;

BOOL popAllButCommonSoundGroup(void);
extern u8 menuFxVolumes[DEMO_VALUE(0x11, 0x10)];
// An entry from 6 on: the demos have five more before them, all at full volume.
#define MENU_FX_VOLUME(index) menuFxVolumes[DEMO_VALUE((index) + 5, index)]

void f_initSound(void);

#endif // !__MAIN_SOUND_SOUND_SETUP_H_
