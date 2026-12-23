#define REP_HEADER_DATA_FN getRepHeaderData_menus_rep_01A0
#include "menus/system/menu_music.h"
#include "header_rep_data.h"
#include "menus/system/yd_step.h"
#include "main/system/scene_task_list.h"
#include "musyx/musyx.h"
#include "musyx/seq.h"


static u8 menuSoundEffectFadeActive;
static f32 menuSoundEffectVolume;
MenuSongEntry menuSongTable[] = {
    { DEMO_VALUE(0x17, 0x1F), DEMO_VALUE(1, 0x13), 0 },
    { DEMO_VALUE(0x17, 0x1F), DEMO_VALUE(2, 0x14), 1 },
};
SND_VOICEID currentMenuSoundEffectVoice = SND_ID_ERROR;
void **menuMusicGroupData;
u32 menuMusicSequenceIds[MENU_MUSIC_SLOT_COUNT];
s16 menuMusicCurrentSong[MENU_MUSIC_SLOT_COUNT];

// NOTE: -inline deferred makes MWCC emit functions in REVERSE source order,
// so definitions below are written in reverse of their final .text addresses.

// .text:0x000010AC size:0x50 mapped:0x80640140
void initMenuMusic(void **arg0) {
    arg0[0] = (void *)((uptr)arg0[0] + (uptr)arg0);
    arg0[1] = (void *)((uptr)arg0[1] + (uptr)arg0);
    menuMusicSequenceIds[0] = SND_SEQ_ERROR_ID;
    menuMusicCurrentSong[0] = -1;
    menuMusicSequenceIds[1] = SND_SEQ_ERROR_ID;
    menuMusicCurrentSong[1] = -1;
    menuMusicSequenceIds[2] = SND_SEQ_ERROR_ID;
    menuMusicCurrentSong[2] = -1;
    menuMusicSequenceIds[3] = SND_SEQ_ERROR_ID;
    menuMusicCurrentSong[3] = -1;
    menuMusicGroupData = arg0;
}

// .text:0x00001018 size:0x94 mapped:0x806400AC
void stopMenuMusicSlot(u16 slot) {
    if (menuMusicSequenceIds[slot] != SND_SEQ_ERROR_ID) {
        if (sndSeqGetValid(menuMusicSequenceIds[slot])) {
            sndSeqVolume(0, 0, menuMusicSequenceIds[slot], SND_SEQVOL_STOP);
            sndSeqStop(menuMusicSequenceIds[slot]);
        }
        menuMusicSequenceIds[slot] = SND_SEQ_ERROR_ID;
        menuMusicCurrentSong[slot] = -1;
    }
}

// .text:0x00000F64 size:0xB4 mapped:0x8063FFF8
void stopAllMenuMusic(void) {
    u16 i;

    for (i = 0; i < MENU_MUSIC_SLOT_COUNT; i++) {
        stopMenuMusicSlot(i);
    }
}

// .text:0x00000E84 size:0xE0 mapped:0x8063FF18
void playMenuMusic(u16 slot, s16 song) {
    MenuSongEntry *entry = &menuSongTable[song];

    stopMenuMusicSlot(slot);
    menuMusicSequenceIds[slot] = sndSeqPlayEx(entry->sgid, entry->sid,
                                        menuMusicGroupData[entry->arr], NULL, 0);
    menuMusicCurrentSong[slot] = song;
}

// .text:0x00000D88 size:0xFC mapped:0x8063FE1C
void playMenuMusicIfChanged(u16 slot, s16 song) {
    if (song == menuMusicCurrentSong[slot] && sndSeqGetValid(menuMusicSequenceIds[slot])) {
        return;
    }
    playMenuMusic(slot, song);
}

// .text:0x00000D08 size:0x80 mapped:0x8063FD9C
void setMenuMusicSlotVolume(u16 slot, u16 time, u8 mode) {
    if (menuMusicSequenceIds[slot] != SND_SEQ_ERROR_ID) {
        if (sndSeqGetValid(menuMusicSequenceIds[slot])) {
            sndSeqVolume(0, time, menuMusicSequenceIds[slot], mode);
        }
    }
}

// .text:0x00000C74 size:0x94 mapped:0x8063FD08
void setMenuSoundEffectVolume(u8 volume) {
    if (currentMenuSoundEffectVoice != SND_ID_ERROR && sndFXCheck(currentMenuSoundEffectVoice) == currentMenuSoundEffectVoice) {
        sndFXCtrl(currentMenuSoundEffectVoice, SND_MIDICTRL_VOLUME, volume);
    } else {
        menuSoundEffectVolume = volume;
    }
}

// .text:0x00000C18 size:0x5C mapped:0x8063FCAC
void stopMenuSoundEffect(void) {
    if (currentMenuSoundEffectVoice != SND_ID_ERROR && sndFXCheck(currentMenuSoundEffectVoice) == currentMenuSoundEffectVoice) {
        sndFXKeyOff(currentMenuSoundEffectVoice);
        currentMenuSoundEffectVoice = SND_ID_ERROR;
    }
}

// .text:0x00000B38 size:0xE0 mapped:0x8063FBCC
void menuSoundEffectFadeStep(void) {
    menuSoundEffectVolume += currentDrawingItem->unk_14;
    if (menuSoundEffectVolume < 0.0f) {
        menuSoundEffectVolume = 0.0f;
    }
    sndFXCtrl(currentMenuSoundEffectVoice, SND_MIDICTRL_VOLUME, menuSoundEffectVolume);
    if (menuSoundEffectVolume == 0.0f) {
        menuSoundEffectFadeActive = FALSE;
        stopMenuSoundEffect();
        removeCurrentDrawingItem();
    }
}

// .text:0x00000A70 size:0xC8 mapped:0x8063FB04
void startMenuSoundEffectFadeOut(u16 frames) {
    DrawingSceneStruct *item;

    if (menuSoundEffectFadeActive == FALSE && currentMenuSoundEffectVoice != SND_ID_ERROR &&
        sndFXCheck(currentMenuSoundEffectVoice) == currentMenuSoundEffectVoice) {
        item = insertSceneTask(menuSoundEffectFadeStep, 0x8000);
        if (frames == 0) {
            frames = 1;
        }
        item->unk_14 = -menuSoundEffectVolume / frames;
        menuSoundEffectFadeActive = TRUE;
    }
}
