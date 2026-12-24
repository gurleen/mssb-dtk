#ifndef __MCARD_SAVE_H_
#define __MCARD_SAVE_H_

#include "game/challenge/challenge_state.h"

#define SAVE_CHALLENGE_SLOTS 3
/* A slot index that means every Challenge slot, not one (applyLoadedSaveData, storeSaveSlots). */
#define SAVE_SLOT_ALL SAVE_CHALLENGE_SLOTS
#define SAVE_CHALLENGE_DIFFICULTIES 4 // rows of the flagsRequired table, and the difficulty values a valid slot can hold
#define SAVE_MAX_COINS 1000           // the save check rejects coins above this
/* blockMask bits of the card tasks and mode of applyLoadedSaveData. Value 2 is the Challenge slot block. */
#define SAVE_BLOCK_OPTIONS 1 // the options block (bit 0 of checkSaveDataCrc)
#define SAVE_BLOCK_CHALLENGE 2
#define SAVE_BLOCK_ALL 7
/* checkSaveDataCrc bits: options (bit 0) and the three Challenge slots (bits 1-3). */
#define SAVE_BLOCK_MASK_ALL 0xF
#define SAVE_ICON_BYTES 0x2380   // the save file icon data
#define SAVE_BANNER_BYTES 0xE60  // the save file banner data: colour-indexed (96 x 32 pixels, 0x200-byte palette)
#define SAVE_IMAGE_BYTES US_JP_DEMO(0x10000, 0x10000, 0xD600) // the size of the save image

// Block header written in front of each checksummed block of the save image.
typedef struct SaveBlockHeader {
    /* 0x0 */ u16 crc;
    /* 0x2 */ u16 size;
} SaveBlockHeader;

// Options and unlock block of the save image.
typedef struct SaveOptions {
    /* 0x000 */ E(u8, BOOL) wasMvp[NUM_CHOOSABLE_CHARACTERS]; // one byte per character tracker (characterStaticIndexes trackerIdx)
    /* 0x036 */ u8 practiceLevelCompleted[0x10];
    /* 0x046 */ u8 challengeSlotUsed[SAVE_CHALLENGE_SLOTS];
    /* 0x049 */ u8 _049[3];
    /* 0x04C */ u8 soundMode;
    /* 0x04D */ u8 enableMusic;
    /* 0x04E */ u8 rumble;
    /* 0x04F */ u8 superstarUnlocked[0xF7];
    /* 0x146 */ u8 _146[2];
    /* 0x148 */ u8 minigameRecords[0x454];
    /* 0x59C */ u8 minigameUnlockLevel;
    /* 0x59D */ u8 minigameUnlockedDifficulty[6];
    /* 0x5A3 */ u8 characterUnlocked[6];
    /* 0x5A9 */ u8 _5A9[3];
    /* 0x5AC */ u32 loadingTipsShown;
} SaveOptions; // size: 0x5B0

typedef struct SaveChallengeSlot {
#if VERSION >= VERSION_JP // the demos save no size or CRC per block
    /* 0x0 */ SaveBlockHeader header;
#endif
    /* 0x4 */ ChallengeState state;
} SaveChallengeSlot; // size: 0x450C

// Memory card save image (the 0x10000-byte card I/O buffer).
typedef struct SaveImage {
#if VERSION >= VERSION_JP // the demos have another order, below
    /* 0x000 */ u8 _000[0x44];
    /* 0x044 */ SaveBlockHeader header;
    /* 0x048 */ SaveOptions options;
    /* 0x5F8 */ SaveChallengeSlot challenge[SAVE_CHALLENGE_SLOTS];
    /* 0xD51C */ u8 padding[SAVE_IMAGE_BYTES - 0xD51C];
#else // the demos put the Challenge slots before the options and have no block headers
    /* 0x0000 */ u8 _000[0x44];
    /* 0x0044 */ SaveChallengeSlot challenge[SAVE_CHALLENGE_SLOTS];
    /* 0xCF5C */ SaveOptions options;
    /* 0xD50C */ u32 dataBytes;  // offset of padding
    /* 0xD510 */ u8 systemByte1E; // copy of g_System._1E; purpose unknown
    /* 0xD511 */ u8 _D511[3];
    /* 0xD514 */ u8 padding[SAVE_IMAGE_BYTES - 0xD514];
#endif
} SaveImage; // size: 0x10000

// In-memory copy of the save's Challenge slots and option tables.
typedef struct SaveMirror {
    /* 0x0000 */ ChallengeState challenge[SAVE_CHALLENGE_SLOTS];
    /* 0xCF18 */ E(u8, BOOL) wasMvp[NUM_CHOOSABLE_CHARACTERS]; // same bytes as SaveOptions.wasMvp
    /* 0xCF4E */ u8 practiceLevelCompleted[0x10];
    /* 0xCF5E */ u8 challengeSlotUsed[SAVE_CHALLENGE_SLOTS];
    /* 0xCF61 */ u8 _CF61[3];
} SaveMirror; // size: 0xCF64

extern SaveImage g_SaveImage;

// The card holds the save big-endian, and the checksums run over it in that form. Both work in place.
#ifdef LITTLE_ENDIAN_CPU
void saveToCard(SaveImage* save); // platform/common/save_swap.c
void saveToHost(SaveImage* save);
#define SAVE_TO_CARD(buffer) saveToCard((SaveImage*)(buffer))
#define SAVE_TO_HOST(buffer) saveToHost((SaveImage*)(buffer))
#else
#define SAVE_TO_CARD(buffer)
#define SAVE_TO_HOST(buffer)
#endif

// Owner of g_SaveMirror. Other modules also declare it with their own view type.
extern SaveMirror g_SaveMirror;

// The Challenge slots that the save select screen shows. The demos keep a copy of them for it in g_TeamManagement
// (main/team_management/team_state.h).
#if VERSION >= VERSION_JP
#define SAVE_SELECT_SLOTS g_SaveMirror.challenge
#define SAVE_SELECT_SLOT_USED g_SaveMirror.challengeSlotUsed
#else
#define SAVE_SELECT_SLOTS g_TeamManagement.saveSlots
#define SAVE_SELECT_SLOT_USED g_TeamManagement.saveSlotUsed
#endif

u32 stampSaveDataCrc(void* buffer, s32 size, u32 arg);
u32 checkSaveDataCrc(void* buffer, s32 size, u32 arg);
void applyLoadedSaveData(u8 mode, u8 slotIdx);
BOOL validateChallengeSave(void);
BOOL tickMemoryCardTimer(void);
#if VERSION < VERSION_JP // only the demos have this function
u16 getMemoryCardTimer(void);
#endif
void setMemoryCardTimer(u16 frames);
extern u32 saveFileBlocks;
extern u32 saveBannerSize;
extern u32 saveIconSize;

void calcSaveFileSize(void);
extern u8 g_MinigameRecords[0x454] ATTRIBUTE_ALIGN(4); // a MinigameRecords (minigame_framework.c)

#endif // !__MCARD_SAVE_H_
