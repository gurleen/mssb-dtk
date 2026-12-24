// 0x80040FE0-0x8004207C: the functions after mcard/mcard_scene, with the .sbss
// word that only tickMemoryCardTimer/setMemoryCardTimer use (docs/splits.md, round 4).
#include "main/sound/sound_setup.h"
#include "main/challenge/unlocks.h"
#include "main/team_management/team_management.h"
#include "main/mcard/mcard_message_box.h"
#include "main/frontend/mb_subfunc.h"
#include "game/math/vec_math.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/mcard/save.h"
#include "string.h"
#include "main/system/system_state.h"
#include "main/mcard/mcard.h"
#include "main/team_management/team_state.h"

#define ROSTER_SLOT_EMPTY DEMO_VALUE(-1, 0x36)


u16 memoryCardTimer;

// Common .bss owned by this TU (0x803C50E8). It is the first common after
// shadow_blob.c's and its slot is its own size, so it is the only common of
// its object. mcard_scene.c reads it more, but -common on there would also
// make g_SaveImage, which this file reads, common.
COMMON MessageBoxOwner cardCheck;

#if VERSION >= VERSION_JP // the demos write no CRC
// Memory card write callback: stamps the CRC of the options block and of every
// Challenge slot into the image before it is written.
u32 stampSaveDataCrc(void* buffer, s32 size, u32 arg) {
    SaveImage* save = buffer;
    SaveOptions* options = &save->options;
    SaveChallengeSlot* slot;
    s32 i;

    SAVE_TO_CARD(save);
    for (i = 0; i < 1 + SAVE_CHALLENGE_SLOTS; i++) {
        if (i == 0) {
            save->header.crc = BE16(mcardCrc16((u8*)options, sizeof(SaveOptions)));
        } else {
            slot = &save->challenge[i - 1];
            slot->header.crc = BE16(mcardCrc16((u8*)&slot->state, sizeof(ChallengeState)));
        }
    }
    SAVE_TO_HOST(save);
    return MCARD_STATUS_READY;
}

// Memory card read callback: checks the CRC of each block selected in `arg`
// (bit 0 options, bit n Challenge slot n - 1) and records the bad ones in
// cardCheck. A bad options block ends the check.
u32 checkSaveDataCrc(void* buffer, s32 size, u32 arg) {
    SaveImage* save = buffer;
    SaveOptions* options = &save->options;
    u32 bit;
    SaveChallengeSlot* slot;
    u16 crc;
    s32 i;

    SAVE_TO_CARD(save);
    cardCheck.badBlocks = 0;
    for (i = 0; i < 1 + SAVE_CHALLENGE_SLOTS; i++) {
        bit = 1 << i;
        if (arg & bit) {
            if (i == 0) {
                crc = mcardCrc16((u8*)options, sizeof(SaveOptions));
                if (crc != BE16(save->header.crc)) {
                    cardCheck.badBlocks = bit;
                    break;
                }
            } else {
                slot = &save->challenge[i - 1];
                crc = mcardCrc16((u8*)&slot->state, sizeof(ChallengeState));
                if (crc != BE16(slot->header.crc)) {
                    cardCheck.badBlocks |= bit;
                }
            }
        }
    }
    SAVE_TO_HOST(save);
    if (cardCheck.badBlocks != 0) {
        return MCARD_STATUS_BAD_DATA;
    }
    return MCARD_STATUS_READY;
}

// Copies the loaded save image into the live globals. `mode` bits 0 and 2 load
// the options, bit 1 the Challenge slot `slotIdx` (SAVE_SLOT_ALL loads
// all three into the mirror without resuming one).
void applyLoadedSaveData(u8 mode, u8 slotIdx) {
    SaveImage* save = &g_SaveImage;
    SaveChallengeSlot* slot = save->challenge;
    u8* slotUsed = save->options.challengeSlotUsed;
    u8* table0 = save->options.wasMvp;
    u8* table1 = save->options.practiceLevelCompleted;
    ChallengeState* dst;
    s32 i;

    if (mode & (SAVE_BLOCK_OPTIONS | 4)) {
        restoreSoundOutputMode(save->options.soundMode);
        audioFileDescriptors.enableMusic = save->options.enableMusic;
        g_System.rumbleOn = save->options.rumble;
        memcpy(superstarUnlocked, save->options.superstarUnlocked, sizeof(save->options.superstarUnlocked));
        memcpy(g_MinigameRecords, save->options.minigameRecords, sizeof(save->options.minigameRecords));
        g_d_GameSettings.minigameUnlockLevel = save->options.minigameUnlockLevel;
        memcpy(g_d_GameSettings.minigameUnlockedDifficulty, save->options.minigameUnlockedDifficulty, sizeof(g_d_GameSettings.minigameUnlockedDifficulty));
        memcpy(g_d_GameSettings.characterUnlocked, save->options.characterUnlocked,
               sizeof(g_d_GameSettings.characterUnlocked));
        g_d_GameSettings.loadingTipsShown = save->options.loadingTipsShown;
        memcpy(g_SaveMirror.wasMvp, table0, sizeof(g_SaveMirror.wasMvp));
        memcpy(g_SaveMirror.practiceLevelCompleted, table1, sizeof(g_SaveMirror.practiceLevelCompleted));
    }
    if (mode & SAVE_BLOCK_CHALLENGE) {
        if (slotIdx != SAVE_SLOT_ALL) {
            dst = &g_SaveMirror.challenge[slotIdx];
            memcpy(dst, &slot[slotIdx].state, sizeof(ChallengeState));
            memcpy(&g_Challenge, dst, sizeof(ChallengeState));
        } else {
            for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
                memcpy(&g_SaveMirror.challenge[i], &slot[i].state, sizeof(ChallengeState));
            }
            memcpy(g_SaveMirror.challengeSlotUsed, slotUsed, sizeof(g_SaveMirror.challengeSlotUsed));
            memcpy(g_SaveMirror.wasMvp, table0, sizeof(g_SaveMirror.wasMvp));
            memcpy(g_SaveMirror.practiceLevelCompleted, table1, sizeof(g_SaveMirror.practiceLevelCompleted));
        }
    }
}
#else // the demos keep a second copy of the slots for the save select, and start a cleared slot over from here (mode 8)
static inline void restoreOptions(SaveImage* save) {
    SaveOptions* options = &save->options;

    restoreSoundOutputMode(options->soundMode);
    audioFileDescriptors.enableMusic = options->enableMusic;
    g_System.rumbleOn = options->rumble;
    memcpy(superstarUnlocked, options->superstarUnlocked, sizeof(options->superstarUnlocked));
    memcpy(g_MinigameRecords, options->minigameRecords, sizeof(options->minigameRecords));
    g_d_GameSettings.minigameUnlockLevel = options->minigameUnlockLevel;
    memcpy(g_d_GameSettings.minigameUnlockedDifficulty, options->minigameUnlockedDifficulty, sizeof(g_d_GameSettings.minigameUnlockedDifficulty));
    memcpy(g_d_GameSettings.characterUnlocked, options->characterUnlocked,
           sizeof(g_d_GameSettings.characterUnlocked));
    g_d_GameSettings.loadingTipsShown = options->loadingTipsShown;
}

void applyLoadedSaveData(u8 mode, u8 slotIdx) {
    u8 carried[0xB10]; // carriedCharacters through fileCleared

    g_System._1E |= g_SaveImage.systemByte1E;
    if (mode & SAVE_BLOCK_OPTIONS) {
        restoreOptions(&g_SaveImage);
    }
    if (mode & SAVE_BLOCK_CHALLENGE) {
        if (slotIdx != SAVE_SLOT_ALL) {
            memcpy(&g_SaveMirror.challenge[slotIdx], &g_SaveImage.challenge[slotIdx].state, sizeof(ChallengeState));
            memcpy(&g_Challenge, &g_SaveMirror.challenge[slotIdx], sizeof(ChallengeState));
        } else {
            // The slots and the first tables of the options lie in the same order in both.
            memcpy(&g_SaveMirror, g_SaveImage.challenge, sizeof(g_SaveMirror));
            // BUG: the size of the whole mirror, so this also writes over the fields after saveSlots.
            memcpy(g_TeamManagement.saveSlots, g_SaveImage.challenge, sizeof(g_SaveMirror));
            memcpy(g_TeamManagement.saveSlotUsed, g_SaveImage.options.challengeSlotUsed, sizeof(g_TeamManagement.saveSlotUsed));
        }
    }
    if (mode & 4) {
        memcpy(g_SaveMirror.wasMvp, g_SaveImage.options.wasMvp, sizeof(g_SaveMirror.wasMvp));
        memcpy(g_SaveMirror.practiceLevelCompleted, g_SaveImage.options.practiceLevelCompleted, sizeof(g_SaveMirror.practiceLevelCompleted));
    }
    if (mode & 8) {
        memcpy(carried, g_SaveImage.challenge[slotIdx].state.carriedCharacters, sizeof(carried));
        memset(&g_SaveMirror.challenge[slotIdx], 0, sizeof(ChallengeState));
        memcpy(&g_SaveImage.challenge[slotIdx].state, &g_SaveMirror.challenge[slotIdx], sizeof(ChallengeState));
        g_SaveMirror.challengeSlotUsed[slotIdx] = 1;
        memcpy(g_SaveImage.options.challengeSlotUsed, g_SaveMirror.challengeSlotUsed, 4);
        if (!(mode & 8)) { // never true here
            memcpy(&g_TeamManagement.saveSlots[slotIdx], &g_SaveImage.challenge[slotIdx].state, sizeof(ChallengeState));
            memcpy(&g_TeamManagement.saveSlotUsed[slotIdx], &g_SaveImage.options.challengeSlotUsed[slotIdx], sizeof(g_TeamManagement.saveSlotUsed));
        }
        g_SaveImage.dataBytes = OFFSET_OF(SaveImage, padding);
        memset(&g_SaveMirror.challenge[slotIdx], 0, sizeof(ChallengeState));
        memcpy(g_SaveMirror.challenge[slotIdx].carriedCharacters, carried, sizeof(carried));
        memcpy(&g_Challenge, &g_SaveMirror.challenge[slotIdx], sizeof(ChallengeState));
    }
}
#endif

// Sanity check of the loaded Challenge state: no character twice in the saved
// lineup, a valid difficulty, coins within 0..1000 and, in the second form, a
// valid captain.
BOOL validateChallengeSave(void) {
    BOOL ok = TRUE;
    s32 i;
    s32 j;

    if (g_Challenge.fileCleared != 0 && g_Challenge.inProgress == 0) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (g_Challenge.savedLineup[i].charID == g_Challenge.savedLineup[j].charID && i != j) {
                    ok = FALSE;
                }
            }
        }
        if (g_Challenge.difficulty >= SAVE_CHALLENGE_DIFFICULTIES) {
            ok = FALSE;
        }
        if (g_Challenge.coins < 0 || g_Challenge.coins > SAVE_MAX_COINS) {
            ok = FALSE;
        }
        return ok;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            if (g_Challenge.savedLineup[i].charID == g_Challenge.savedLineup[j].charID && i != j) {
                ok = FALSE;
            }
        }
    }
    if (g_Challenge.difficulty >= SAVE_CHALLENGE_DIFFICULTIES) {
        ok = FALSE;
    }
    if (g_Challenge.coins < 0 || g_Challenge.coins > SAVE_MAX_COINS) {
        ok = FALSE;
    }
    if (g_Challenge.captain >= CHALLENGE_CAPTAIN_BOWSER + 1) {
        ok = FALSE;
    }
    return ok;
}

// Icon and banner sizes of the save file, and the card blocks it needs.
void calcSaveFileSize(void) {
    saveIconSize = SAVE_ICON_BYTES;
    saveBannerSize = SAVE_BANNER_BYTES;
    // The block count is worked out for an RGB banner (MCARD_BANNER_RGB, 0x1800 bytes),
    // although the save banner is colour-indexed.
    saveFileBlocks = mcardCalcBlocks(MCARD_BANNER_RGB, SAVE_ICON_BYTES, SAVE_IMAGE_BYTES);
}

#if VERSION < VERSION_JP // only the demos have this function; mcard_message_box.c calls it there
u16 getMemoryCardTimer(void) {
    return memoryCardTimer;
}
#endif

// Frame countdown used by the memory card scene: TRUE while it is still running.
BOOL tickMemoryCardTimer(void) {
    if (memoryCardTimer != 0) {
        memoryCardTimer--;
        return TRUE;
    }
    return FALSE;
}

void setMemoryCardTimer(u16 frames) {
    memoryCardTimer = frames;
}

static inline void copyCharacterStats(CharacterStats* dst, CharacterStats* src) {
    memcpy(dst, src, 0x1E);
    dst->stats.CharID = src->stats.CharID;
    dst->stats.FieldingArm = src->stats.FieldingArm;
    dst->stats.BattingStance = src->stats.BattingStance;
    memcpy(&dst->stats.SlapContactSize, &src->stats.SlapContactSize, 2);
    memcpy(&dst->stats.SlapHitPower, &src->stats.SlapHitPower, 2);
    dst->stats.BuntingContactSize = src->stats.BuntingContactSize;
    dst->stats.HitTrajectoryPushPull = src->stats.HitTrajectoryPushPull;
    dst->stats.HitTrajectoryHighLow = src->stats.HitTrajectoryHighLow;
    dst->stats.Speed = src->stats.Speed;
    dst->stats.ThrowingArm = src->stats.ThrowingArm;
    dst->stats.CharacterClass = src->stats.CharacterClass;
    dst->stats.Weight = src->stats.Weight;
    dst->stats.Captain = src->stats.Captain;
    dst->stats.CaptainStarHitPitch = src->stats.CaptainStarHitPitch;
    memcpy(&dst->stats.NonCaptainStarSwing, &src->stats.NonCaptainStarSwing, 2);
    dst->stats.FieldingStats = src->stats.FieldingStats;
    memcpy(&dst->stats.BattingStatBar, &src->stats.BattingStatBar, 4);
    memcpy(&dst->chemistry, &src->chemistry, sizeof(ChemistryTable));
    dst->BytesAfterChemistry[0] = src->BytesAfterChemistry[0];
    dst->UnusedShorts[0] = src->UnusedShorts[0];
    dst->UnusedShorts[1] = src->UnusedShorts[1];
    dst->UnusedShorts[2] = src->UnusedShorts[2];
    dst->UnusedShorts[3] = src->UnusedShorts[3];
    dst->UnusedShorts[4] = src->UnusedShorts[4];
    dst->UnusedShorts[5] = src->UnusedShorts[5];
    dst->UnusedShorts[6] = src->UnusedShorts[6];
    dst->UnusedShorts[7] = src->UnusedShorts[7];
    dst->UnusedShorts[8] = src->UnusedShorts[8];
    dst->UnusedShorts[9] = src->UnusedShorts[9];
    dst->UnusedShorts[10] = src->UnusedShorts[10];
    dst->UnusedShorts[11] = src->UnusedShorts[11];
    dst->UnusedShorts[12] = src->UnusedShorts[12];
    dst->UnusedShorts[13] = src->UnusedShorts[13];
    dst->UnusedShorts[14] = src->UnusedShorts[14];
    dst->UnusedShorts[15] = src->UnusedShorts[15];
    dst->UnusedShorts[16] = src->UnusedShorts[16];
    dst->UnusedShorts[17] = src->UnusedShorts[17];
    dst->UnusedShorts[18] = src->UnusedShorts[18];
    dst->UnusedShorts[19] = src->UnusedShorts[19];
    dst->UnusedShorts[20] = src->UnusedShorts[20];
}

static inline BOOL rosterHasEmptySlot(void) {
    s32 i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[1][i] == ROSTER_SLOT_EMPTY) {
            return TRUE;
        }
    }
    return FALSE;
}

// Fills the empty slots of the Challenge opponent's roster (team 1): first with
// variants of characters already on it, then with characters marked
// CHALLENGE_RECRUITMENT_CD_ON_BJ_TEAM, then with recruited characters, then with
// further variants. Finally copies the roster's stats into inMemRoster[1].
void fillChallengeOpponentRoster(void) {
    s32 i;
    s32 j;
    s32 k;
    s32 tableIdx;
    s16 col = 0;
    s16 charID;
    u8 count;
    u8 hasEmpty UNSET(FALSE);
    u8 start;

    start = 0;
    count = 0;
    // hasEmpty is never cleared, so a full roster tests whatever the flag
    // already held, as the game does.
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[1][i] == ROSTER_SLOT_EMPTY) {
            hasEmpty = TRUE;
        }
    }
    if (hasEmpty) {

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            for (col = 1; col < 5; col++) {
                charID = getCharacterVariant(cursorPositions.roster.rosterCharID[1][i], col);
                if (charID == -1) {
                    break;
                }
                for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                    if (cursorPositions.roster.rosterCharID[1][j] == ROSTER_SLOT_EMPTY && charID != -1) {
                        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                            if (cursorPositions.roster.rosterCharID[1][k] == charID) {
                                count++;
                            }
                        }
                        if (count < 2) {
                            cursorPositions.roster.rosterCharID[1][j] = charID;
                            Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
                        }
                        count = 0;
                        break;
                    }
                }
            }
        }
        if (rosterHasEmptySlot()) {
        retry_on_team: // goto: jumped to from inside a nested loop
            col = 1;
            for (i = start; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                if ((s32)g_Challenge.characters[i].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_ON_BJ_TEAM) {
                    charID = getCharacterVariant(i, col);
                    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                        if (charID == cursorPositions.roster.rosterCharID[1][j]) {
                            col++;
                            if (col > 5) {
                                col = 1;
                                goto next_char;
                            }
                            charID = getCharacterVariant(i, col);
                        }
                    }
                    if (charID != -1) {
                        for (k = 0; k < 9; k++) {
                            if (charID == variantPairs[k][0]) {
                                charID = -1;
                            }
                        }
                    }
                    start = i;
                    if (charID != -1) {
                        break;
                    }
                }
            next_char:; // goto: leaves the j loop
            }
            if (i == NUM_CHOOSABLE_CHARACTERS) {
                start = 0;
            } else {
                for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                    if (cursorPositions.roster.rosterCharID[1][j] == ROSTER_SLOT_EMPTY) {
                        cursorPositions.roster.rosterCharID[1][j] = charID;
                        Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
                        goto retry_on_team;
                    }
                }
                if (!rosterHasEmptySlot()) {
                    goto copy_roster;
                }
            }

        retry_recruited: // goto: jumped to from inside a nested loop
            for (i = start; i < NUM_CHOOSABLE_CHARACTERS; i++) {
                if ((s32)g_Challenge.characters[i].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_RECRUITED &&
                    !Static_Stats_Tables.charOnCharacterGridSelected[i]) {
                    for (tableIdx = 0; tableIdx < 10; tableIdx++) {
                        if (i == recruitVariantGroups[tableIdx][0]) {
                            if (tableIdx < 7) {
                                if (!Static_Stats_Tables.charOnCharacterGridSelected[recruitVariantGroups[tableIdx][0]]) {
                                    charID = getCharacterVariant(i, 0);
                                } else {
                                    charID = -1;
                                }
                            } else {
                                charID = i;
                            }
                            break;
                        }
                    }
                    if (tableIdx == 10) {
                        charID = -1;
                    }
                    if (charID != -1) {
                        start = i;
                        break;
                    }
                }
            }
            if (i != NUM_CHOOSABLE_CHARACTERS) {
                for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                    if (cursorPositions.roster.rosterCharID[1][j] == ROSTER_SLOT_EMPTY) {
                        cursorPositions.roster.rosterCharID[1][j] = charID;
                        Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
                        goto retry_recruited;
                    }
                }
                if (!rosterHasEmptySlot()) {
                    goto copy_roster;
                }
            }

            count = 0;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                for (col = 1; col < 5; col++) {
                    charID = getCharacterVariant(cursorPositions.roster.rosterCharID[1][i], col);
                    if (charID == -1) {
                        break;
                    }
                    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                        if (cursorPositions.roster.rosterCharID[1][j] == ROSTER_SLOT_EMPTY && charID != -1) {
                            for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                                if (cursorPositions.roster.rosterCharID[1][k] == charID) {
                                    count++;
                                }
                            }
                            if (count < 4) {
                                cursorPositions.roster.rosterCharID[1][j] = charID;
                                Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
                            }
                            count = 0;
                            break;
                        }
                    }
                }
            }
        }
    }

copy_roster: // goto: skips the rest of the function
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        charID = cursorPositions.roster.rosterCharID[1][i];
        copyCharacterStats(&inMemRoster[1][i], &Static_Stats_Tables.characterStats[charID / CHAR_STATS_PER_ROW][charID % CHAR_STATS_PER_ROW]);
    }
}
