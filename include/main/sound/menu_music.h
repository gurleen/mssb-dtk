#ifndef __SOUND_MENU_MUSIC_H_
#define __SOUND_MENU_MUSIC_H_

#include "mssbTypes.h"

void resetMenuMusic(void);
void stopMenuMusic(void);

/* ---- menu music (0x803C6714) -------------------------------------------
 * startMenuMusic is a drawing-script function main_menu inserts (priority
 * 0x1000) while menuMusic.playing == 0. It reads audioFileDescriptors[0x398]
 * (enableMusic), starts sfx 484 (0x1E4) as a looping FX voice at
 * menuMusicStartVolume through sndFXStartEx, keeps the voice handle here and
 * sets playing = 1. Setting fade (0x803C671A) is the STOP path: it
 * sndFXCtrl's the volume down, sndFXKeyOff's the voice and removes itself.
 * Traced while writing Project Rio's Gecko codes that replace the menu
 * music. */
typedef struct MenuMusicState {
    /* 0x00 */ u32 handle;      // sndFXStartEx result for sfx 484
    /* 0x04 */ u8 playing;      // the "already playing" guard (0x803C6718)
    /* 0x05 */ u8 stopping;
    /* 0x06 */ u8 fade;         // set to fade out and stop (0x803C671A)
    /* 0x07 */ u8 fadeStep;
    /* 0x08 */ u32 handle2;     // SFX_DICTIONARY_MUSIC, run by dictionaryMusicTask
    /* 0x0C */ u8 playing2;
    /* 0x0D */ u8 stopping2;
    /* 0x0E */ u8 unkE[0x2];
} MenuMusicState; // size 0x10

extern MenuMusicState menuMusic;
extern u8 menuMusicStartVolume;   // 0x803CB888 (.sdata)
extern u8 menuVoice2Volume;           // start volume of the second voice

void startMenuMusic(void);

void dictionaryMusicTask(void);

#endif // !__SOUND_MENU_MUSIC_H_
