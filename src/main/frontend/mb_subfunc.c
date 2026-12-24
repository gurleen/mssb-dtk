#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/frontend/mb_subfunc.h"
#include "main/challenge/unlocks.h"
#include "main/team_management/orderchange.h"
#include "game/math/vec_math.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/roster_data.h"
#include "Dolphin/os.h"
#include "Dolphin/stl.h"
#include "main/sound/sound_setup.h"
#include "main/sound/menu_music.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/text/text.h"
#include "main/file/assets.h"
#include "main/sound/jukebox.h"
#include "main/team_management/team_management.h"
#include "main/frontend/character_select.h"
#include "main/model/model.h"
#include "main/team_management/character_tables.h"
#ifndef __MWERKS__
#include "main/mcard/save.h"
#endif

// Chemistry is 0-100. High-chemistry teammates start at CHEM_HIGH_MIN, and CHEM_PERFECT is left out of the list.
#define CHEM_HIGH_MIN 90
#define CHEM_PERFECT 100
// Average chemistry with the other players sets the starting chemistry stars: 5 from 70, 4 from 55, 3 from 35, 2 from 15, 1 above 0.
#define CHEM_STARS_5_MIN 70
#define CHEM_STARS_4_MIN 55
#define CHEM_STARS_3_MIN 35
#define CHEM_STARS_2_MIN 15

// Each character class has five lineup choices, best first.
#define LINEUP_CHOICES_PER_CLASS 5
// The four character classes in CHARACTER_CLASS.
#define CHARACTER_CLASS_COUNT 4
// A team logo is made of four characters (teamLogoCharacterSets rows).
#define TEAM_LOGO_CHARACTERS 4
// secondaryCharacterArray entries.
#define SECONDARY_CHARACTER_COUNT 22
// Birdo's slot in mainCharArray, and the second Birdo entry after NUM_BASE_CHARACTERS (her alternate voice, US builds).
#define CHAR_INDEX_BIRDO 17
#define CHAR_INDEX_BIRDO_ALT_VOICE NUM_BASE_CHARACTERS


static JukeboxTrack unqueuedStreamTracks[16];
CursorPositions_s cursorPositions;

/* .sbss, declared from the highest address down. */
MbSubfuncWork mbSubfuncWork;
#if VERSION < VERSION_JP // the demos fade each channel by a fixed step a frame
u8 streamFadeOutRateLeft;
u8 streamFadeOutRateRight;
#else
u8 streamFadeOutRate;
#endif
u8 streamFadeInVolume;
u8 streamFadeInRate;
#if VERSION >= VERSION_JP // the demos change the volume by a fixed step in each frame
u8 streamFadeInFrame;
#endif
u8 streamFadeInActive;
#if VERSION >= VERSION_JP // the demos change the volume by a fixed step in each frame
u16 lbl_803CBD1A;
u8 streamFadeOutFrame;
#endif
u8 streamFadeOutActive;


// aiDifficulty for each option of the difficulty menu, top to bottom.
// BUG: the menu has four options. The fourth reads the padding after this array, which is 0.
u8 aiDifficultyOptions[AI_DIFFICULTY_OPTION_COUNT] = { 3, 2, 1 };

u8 mainCharArray[] = {
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_DK, CHAR_ID_DIDDY,
    CHAR_ID_PEACH, CHAR_ID_DAISY, CHAR_ID_YOSHI, CHAR_ID_BABYMARIO,
    CHAR_ID_BABYLUIGI, CHAR_ID_BOWSER, CHAR_ID_WARIO, CHAR_ID_WALUIGI,
    CHAR_ID_KOOPA_GREEN, CHAR_ID_TOAD_RED, CHAR_ID_BOO, CHAR_ID_TOADETTE,
    CHAR_ID_SHYGUY_RED, CHAR_ID_BIRDO, CHAR_ID_MONTY, CHAR_ID_BOWSERJR,
    CHAR_ID_PARATROOPA_RED, CHAR_ID_PIANTA_BLUE, CHAR_ID_NOKI_BLUE, CHAR_ID_BRO_HAMMER,
    CHAR_ID_TOADSWORTH, CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_KINGBOO, CHAR_ID_PETEY,
    CHAR_ID_DIXIE, CHAR_ID_GOOMBA, CHAR_ID_PARAGOOMBA, CHAR_ID_DRYBONES_GRAY,
    CHAR_ID_BIRDO,
};
CHECK_ROWS(mainCharArray, NUM_BASE_CHARACTERS + 1);

u8 secondaryCharacterArray[SECONDARY_CHARACTER_COUNT] = {
    CHAR_ID_PIANTA_RED, CHAR_ID_PIANTA_YELLOW, CHAR_ID_NOKI_RED, CHAR_ID_NOKI_GREEN,
    CHAR_ID_TOAD_BLUE, CHAR_ID_TOAD_YELLOW, CHAR_ID_TOAD_GREEN, CHAR_ID_TOAD_PURPLE,
    CHAR_ID_MAGIKOOPA_RED, CHAR_ID_MAGIKOOPA_GREEN, CHAR_ID_MAGIKOOPA_YELLOW, CHAR_ID_KOOPA_RED,
    CHAR_ID_PARATROOPA_GREEN, CHAR_ID_SHYGUY_BLUE, CHAR_ID_SHYGUY_YELLOW, CHAR_ID_SHYGUY_GREEN,
    CHAR_ID_SHYGUY_BLACK, CHAR_ID_DRYBONES_GREEN, CHAR_ID_DRYBONES_RED, CHAR_ID_DRYBONES_BLUE,
    CHAR_ID_BRO_FIRE, CHAR_ID_BRO_BOOMERANG,
};

u16 characterSelectedSounds[] = {
    SFX_SELECTED_MARIO, SFX_SELECTED_LUIGI, SFX_SELECTED_DK, SFX_SELECTED_DIDDY, SFX_SELECTED_PEACH,
    SFX_SELECTED_DAISY, SFX_SELECTED_YOSHI, SFX_SELECTED_BABYMARIO, SFX_SELECTED_BABYLUIGI, SFX_SELECTED_BOWSER,
    SFX_SELECTED_WARIO, SFX_SELECTED_WALUIGI, SFX_SELECTED_KOOPA_GREEN, SFX_SELECTED_TOAD_RED, SFX_SELECTED_BOO,
    SFX_SELECTED_TOADETTE, SFX_SELECTED_SHYGUY_RED, SFX_SELECTED_BIRDO, SFX_SELECTED_MONTY, SFX_SELECTED_BOWSERJR,
    SFX_SELECTED_PARATROOPA_RED, SFX_SELECTED_PIANTA_BLUE, SFX_SELECTED_NOKI_BLUE, SFX_SELECTED_BRO_HAMMER,
    SFX_SELECTED_TOADSWORTH, SFX_SELECTED_MAGIKOOPA_BLUE, SFX_SELECTED_KINGBOO, SFX_SELECTED_PETEY,
    SFX_SELECTED_DIXIE, SFX_SELECTED_GOOMBA, SFX_SELECTED_PARAGOOMBA, SFX_SELECTED_DRYBONES_GRAY,
    SFX_SELECTED_BIRDO_ALT,
};
CHECK_ROWS(characterSelectedSounds, (NUM_BASE_CHARACTERS + 1));

u16 challengeSoundIDs[69] = {
    SOUND_ID(0x0284), SOUND_ID(0x0285), SOUND_ID(0x0286), SOUND_ID(0x0287), SOUND_ID(0x0288), SOUND_ID(0x0289), SOUND_ID(0x028A), SOUND_ID(0x028B), SOUND_ID(0x028C), SOUND_ID(0x028D),
    SOUND_ID(0x028E), SOUND_ID(0x028F), SOUND_ID(0x0290), SOUND_ID(0x0291), SOUND_ID(0x0292), SOUND_ID(0x0293), SOUND_ID(0x0294), SOUND_ID(0x0295), SOUND_ID(0x0296), SOUND_ID(0x0297),
    SOUND_ID(0x0298), SOUND_ID(0x0299), SOUND_ID(0x029A), SOUND_ID(0x029B), SOUND_ID(0x029C), SOUND_ID(0x029D), SOUND_ID(0x029E), SOUND_ID(0x029F), SOUND_ID(0x02A0), SOUND_ID(0x02A1),
    SOUND_ID(0x02A2), SOUND_ID(0x02A3), SOUND_ID(0x02A4), SOUND_ID(0x02A5), SOUND_ID(0x02A6), SOUND_ID(0x02A7), SOUND_ID(0x02A8), SOUND_ID(0x02A9), SOUND_ID(0x02AA), SOUND_ID(0x02AB),
    SOUND_ID(0x02AC), SOUND_ID(0x02AD), SOUND_ID(0x02AE), SOUND_ID(0x02AF), SOUND_ID(0x02B0), SOUND_ID(0x02B1), SOUND_ID(0x02B2), SOUND_ID(0x02B3), SOUND_ID(0x02B4), SOUND_ID(0x02B5),
    SOUND_ID(0x02B6), SOUND_ID(0x02B7), SOUND_ID(0x02B8), SOUND_ID(0x02B9), SOUND_ID(0x02BA), SOUND_ID(0x02BB), SOUND_ID(0x02BC), SOUND_ID(0x02BD), SOUND_ID(0x02BE), SOUND_ID(0x02BF),
    SOUND_ID(0x02C0), SOUND_ID(0x02C1), SOUND_ID(0x02C2), SOUND_ID(0x02C3), SOUND_ID(0x02C4), SOUND_ID(0x02C5), SOUND_ID(0x02C6), SOUND_ID(0x02C7), SOUND_ID(0x02C8),
};

u8 captainIDOrderedOnCapSS[] = {
    CHAR_ID_MARIO, CHAR_ID_PEACH, CHAR_ID_WARIO, CHAR_ID_DK,
    CHAR_ID_YOSHI, CHAR_ID_BOWSER, CHAR_ID_LUIGI, CHAR_ID_DAISY,
    CHAR_ID_WALUIGI, CHAR_ID_DIDDY, CHAR_ID_BIRDO, CHAR_ID_BOWSERJR,
};
CHECK_ROWS(captainIDOrderedOnCapSS, NUM_CAPTAINS);

u8 captainIDMappings[] = {
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_PEACH, CHAR_ID_DAISY,
    CHAR_ID_YOSHI, CHAR_ID_BIRDO, CHAR_ID_WARIO, CHAR_ID_WALUIGI,
    CHAR_ID_DK, CHAR_ID_DIDDY, CHAR_ID_BOWSER, CHAR_ID_BOWSERJR,
};
CHECK_ROWS(captainIDMappings, NUM_CAPTAINS);

E(s16, CHAR_ID) variantPairs[CSS_VARIANT_GROUPS][CSS_VARIANTS_PER_GROUP] = {
    { CHAR_ID_KOOPA_GREEN, CHAR_ID_KOOPA_RED, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_TOAD_RED, CHAR_ID_TOAD_BLUE, CHAR_ID_TOAD_YELLOW, CHAR_ID_TOAD_GREEN, CHAR_ID_TOAD_PURPLE },
    { CHAR_ID_PARATROOPA_RED, CHAR_ID_PARATROOPA_GREEN, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_SHYGUY_RED, CHAR_ID_SHYGUY_BLUE, CHAR_ID_SHYGUY_YELLOW, CHAR_ID_SHYGUY_GREEN, CHAR_ID_SHYGUY_BLACK },
    { CHAR_ID_PIANTA_BLUE, CHAR_ID_PIANTA_RED, CHAR_ID_PIANTA_YELLOW, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_NOKI_BLUE, CHAR_ID_NOKI_RED, CHAR_ID_NOKI_GREEN, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_MAGIKOOPA_RED, CHAR_ID_MAGIKOOPA_GREEN, CHAR_ID_MAGIKOOPA_YELLOW, CHAR_ID_NONE },
    { CHAR_ID_DRYBONES_GRAY, CHAR_ID_DRYBONES_GREEN, CHAR_ID_DRYBONES_RED, CHAR_ID_DRYBONES_BLUE, CHAR_ID_NONE },
    { CHAR_ID_BRO_HAMMER, CHAR_ID_BRO_FIRE, CHAR_ID_BRO_BOOMERANG, CHAR_ID_NONE, CHAR_ID_NONE },
};

static u16 teamLogoCharacterSets[][TEAM_LOGO_CHARACTERS] = {
    { CHAR_ID_LUIGI, CHAR_ID_MONTY, CHAR_ID_PIANTA_BLUE, CHAR_ID_NOKI_BLUE },
    { CHAR_ID_PEACH, CHAR_ID_YOSHI, CHAR_ID_BOWSER, CHAR_ID_DK },
    { CHAR_ID_DAISY, CHAR_ID_DIDDY, CHAR_ID_WALUIGI, CHAR_ID_BABYLUIGI },
    { CHAR_ID_BOWSER, CHAR_ID_TOAD_RED, CHAR_ID_BOO, CHAR_ID_KINGBOO },
    { CHAR_ID_DAISY, CHAR_ID_TOAD_RED, CHAR_ID_TOADETTE, CHAR_ID_TOADSWORTH },
    { CHAR_ID_MARIO, CHAR_ID_BABYMARIO, CHAR_ID_BOWSER, CHAR_ID_BOWSERJR },
    { CHAR_ID_PEACH, CHAR_ID_TOADETTE, CHAR_ID_NOKI_BLUE, CHAR_ID_DIXIE },
    { CHAR_ID_WARIO, CHAR_ID_BIRDO, CHAR_ID_PETEY, CHAR_ID_DIXIE },
    { CHAR_ID_BIRDO, CHAR_ID_SHYGUY_RED, CHAR_ID_BABYMARIO, CHAR_ID_BABYLUIGI },
    { CHAR_ID_BOO, CHAR_ID_KINGBOO, CHAR_ID_PARATROOPA_RED, CHAR_ID_PARAGOOMBA },
    { CHAR_ID_YOSHI, CHAR_ID_SHYGUY_RED, CHAR_ID_KOOPA_GREEN, CHAR_ID_GOOMBA },
    { CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_PEACH, CHAR_ID_TOAD_RED },
    { CHAR_ID_WALUIGI, CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_KINGBOO, CHAR_ID_PETEY },
    { CHAR_ID_BOWSER, CHAR_ID_DK, CHAR_ID_BOWSERJR, CHAR_ID_BRO_HAMMER },
    { CHAR_ID_WARIO, CHAR_ID_KINGBOO, CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_DRYBONES_GRAY },
    { CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_WARIO, CHAR_ID_TOADSWORTH },
    { CHAR_ID_DIDDY, CHAR_ID_DIXIE, CHAR_ID_GOOMBA, CHAR_ID_KOOPA_GREEN },
    { CHAR_ID_YOSHI, CHAR_ID_BOWSER, CHAR_ID_PETEY, CHAR_ID_MONTY },
    { CHAR_ID_DIXIE, CHAR_ID_YOSHI, CHAR_ID_BIRDO, CHAR_ID_BOO },
    { CHAR_ID_MARIO, CHAR_ID_BIRDO, CHAR_ID_BABYMARIO, CHAR_ID_TOADETTE },
    { CHAR_ID_BOWSERJR, CHAR_ID_DRYBONES_GRAY, CHAR_ID_BRO_HAMMER, CHAR_ID_BRO_HAMMER },
    { CHAR_ID_WARIO, CHAR_ID_WALUIGI, CHAR_ID_BRO_HAMMER, CHAR_ID_PETEY },
    { CHAR_ID_DIDDY, CHAR_ID_GOOMBA, CHAR_ID_SHYGUY_RED, CHAR_ID_BOO },
    { CHAR_ID_DIDDY, CHAR_ID_DIXIE, CHAR_ID_BABYMARIO, CHAR_ID_BABYLUIGI },
};
CHECK_ROWS(teamLogoCharacterSets, NUM_CAPTAINS * 2);

E(s8, CHAR_ID) recruitVariantGroups[10][5] = {
    { CHAR_ID_PIANTA_BLUE, CHAR_ID_PIANTA_RED, CHAR_ID_PIANTA_YELLOW, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_NOKI_BLUE, CHAR_ID_NOKI_RED, CHAR_ID_NOKI_GREEN, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_TOAD_RED, CHAR_ID_TOAD_BLUE, CHAR_ID_TOAD_YELLOW, CHAR_ID_TOAD_GREEN, CHAR_ID_TOAD_PURPLE },
    { CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_MAGIKOOPA_RED, CHAR_ID_MAGIKOOPA_GREEN, CHAR_ID_MAGIKOOPA_YELLOW, CHAR_ID_NONE },
    { CHAR_ID_KOOPA_GREEN, CHAR_ID_KOOPA_RED, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_PARATROOPA_RED, CHAR_ID_PARATROOPA_GREEN, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_SHYGUY_RED, CHAR_ID_SHYGUY_BLUE, CHAR_ID_SHYGUY_YELLOW, CHAR_ID_SHYGUY_GREEN, CHAR_ID_SHYGUY_BLACK },
    { CHAR_ID_BOO, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_GOOMBA, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
    { CHAR_ID_PARAGOOMBA, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE, CHAR_ID_NONE },
};

E(u8, CHARACTER_CLASS) captainFavoredClasses[] = {
    CHARACTER_CLASS_BALANCED, CHARACTER_CLASS_BALANCED, CHARACTER_CLASS_TECHNIQUE, CHARACTER_CLASS_BALANCED,
    CHARACTER_CLASS_SPEED, CHARACTER_CLASS_BALANCED, CHARACTER_CLASS_POWER, CHARACTER_CLASS_TECHNIQUE,
    CHARACTER_CLASS_POWER, CHARACTER_CLASS_SPEED, CHARACTER_CLASS_POWER, CHARACTER_CLASS_POWER,
};
CHECK_ROWS(captainFavoredClasses, NUM_CAPTAINS);

// css_loadMarioOpponentRoster picks the computer team from these.
E(u8, CHAR_ID) marioOpponentCharIDs[10] = {
    CHAR_ID_LUIGI, CHAR_ID_DK, CHAR_ID_DIDDY,
    CHAR_ID_PEACH, CHAR_ID_DAISY, CHAR_ID_YOSHI,
    CHAR_ID_WARIO, CHAR_ID_WALUIGI, CHAR_ID_BIRDO, CHAR_ID_MARIO,
};

u32 testTextFileDescriptor[4] = { ASSET_TEXT_TEST };

// Five choices per character class, best first: [0] batting order slots, [1] fielding positions.
u8 classPreferredLineupSpots[2][CHARACTER_CLASS_COUNT][LINEUP_CHOICES_PER_CLASS] = {
    {
        { 0x02, 0x05, 0x04, 0x03, 0x08 },
        { 0x03, 0x04, 0x05, 0x02, 0x06 },
        { 0x00, 0x01, 0x08, 0x06, 0x07 },
        { 0x01, 0x02, 0x00, 0x07, 0x04 },
    },
    {
        { 0x04, 0x03, 0x01, 0x02, 0x05 },
        { 0x01, 0x02, 0x04, 0x06, 0x08 },
        { 0x07, 0x06, 0x08, 0x05, 0x03 },
        { 0x03, 0x05, 0x07, 0x04, 0x06 },
    },
};


void pushTitleSoundGroup(struct AudioGroupRequest* request) {
    pushSoundGroup(SOUND_GROUP_TITLE, audioFileDescriptors.files[SOUND_FILE_TITLE]);
}

#if VERSION >= VERSION_EU
void setHealthWarningShown(s32 shown) {
    healthWarningShown = shown != 0;
}

s32 isHealthWarningShown(void) {
    return healthWarningShown;
}
#endif

int findCharacterID(int charID) {
    int i;

    for (i = 0; i < NUM_BASE_CHARACTERS; i++) {
        if (mainCharArray[i] == charID) {
#if VERSION >= VERSION_US
            if (i == CHAR_INDEX_BIRDO && Static_Stats_Tables.useAltVoiceIndex) {
                i = CHAR_INDEX_BIRDO_ALT_VOICE;
            }
            Static_Stats_Tables.useAltVoiceIndex = 0;
#endif
            return i;
        }
    }

    if (i == NUM_BASE_CHARACTERS) {
        for (i = 0; i < SECONDARY_CHARACTER_COUNT; i++) {
            if (secondaryCharacterArray[i] == charID) {
                switch (i) {
                case 0:
                case 1:
                    charID = CHAR_ID_PIANTA_BLUE;
                    break;
                case 2:
                case 3:
                    charID = CHAR_ID_PIANTA_RED;
                    break;
                case 4:
                case 5:
                case 6:
                case 7:
                    charID = CHAR_ID_TOAD_RED;
                    break;
                case 8:
                case 9:
                case 10:
                    charID = CHAR_ID_NOKI_RED;
                    break;
                case 11:
                    charID = CHAR_ID_KOOPA_GREEN;
                    break;
                case 12:
                    charID = CHAR_ID_PARATROOPA_RED;
                    break;
                case 13:
                case 14:
                case 15:
                case 16:
                    charID = CHAR_ID_SHYGUY_RED;
                    break;
                case 17:
                case 18:
                case 19:
                    charID = CHAR_ID_TOAD_GREEN;
                    break;
                case 20:
                case 21:
                    charID = CHAR_ID_PIANTA_YELLOW;
                    break;
                }
#if VERSION >= VERSION_US
                Static_Stats_Tables.useAltVoiceIndex = 0;
#endif
                return charID;
            }
        }
        if (i == SECONDARY_CHARACTER_COUNT) {
            OSPanic("mb_subfunc.c", EU_US_JP(150, 149, 143), "The character doesn't exist");
        }
    }
    /* Shift-JIS: "//OZ modorichi ga arimasen" (no return value) */
    OSPanic("mb_subfunc.c", EU_US_JP(154, 153, 146), "//OZ \x96\xdf\x82\xe8\x92\x6c\x82\xaa\x82\xa0\x82\xe8\x82\xdc\x82\xb9\x82\xf1\n");
    return 0;
}

void setCaptainLocInRoster(void) {
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (Static_Stats_Tables.captainSelectedID[team] == inMemRoster[team][i].stats.CharID) {
                Static_Stats_Tables.capLocationInOrder[team] = i;
            }
        }
    }
}

// mbSubfuncWork.loadTestTextStep
enum {
    TEST_TEXT_LOAD_START = 0,
    TEST_TEXT_LOAD_WAIT = 1,
};

BOOL loadTestTextFile(void) {
    switch (mbSubfuncWork.loadTestTextStep) {
    case TEST_TEXT_LOAD_START:
        screenTextArray.textBanks[TEXT_BANK_TEST] = ARAMTransfer(testTextFileDescriptor, 0, 1, 0);
        mbSubfuncWork.loadTestTextStep++;
        break;
    case TEST_TEXT_LOAD_WAIT:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            relocateTextBank(screenTextArray.textBanks[TEXT_BANK_TEST]);
            mbSubfuncWork.loadTestTextStep = TEST_TEXT_LOAD_START;
            return FALSE;
        }
        break;
    }
    return TRUE;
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

static inline void sortHighChemTeammates(int team, CharacterStats* roster) {
    u8* chemRow;
    int j;
    int i;
    int k;
    s8 list[10];
    s8 tmp;

    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        chemRow = roster[j].chemistryByCharacter;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (chemRow[inMemRoster[team][i].stats.CharID] < CHEM_HIGH_MIN ||
                chemRow[inMemRoster[team][i].stats.CharID] == CHEM_PERFECT) {
                list[i] = CHAR_ID_NONE;
            } else {
                list[i] = inMemRoster[team][i].stats.CharID;
            }
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            for (k = 0; k < 10; k++) {
                if (list[i] > list[k]) {
                    tmp = list[i];
                    list[i] = list[k];
                    list[k] = tmp;
                }
            }
        }
        memcpy(Static_Stats_Tables.highChemTeammates[team][j], list, PLAYERS_PER_TEAM);
    }
}


#if VERSION >= VERSION_JP // the demos have no helper for this
static inline void tryAddRecruit(s8* avail, u8* count, s32 i) {
    int row;

    if ((int)g_Challenge.characters[i].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_ON_BJ_TEAM) {
        if (setVariantsSelected(0, i, 1)) {
            s16 (*pair)[CSS_VARIANTS_PER_GROUP] = variantPairs;

            for (row = 0; row < CSS_VARIANT_GROUPS; row++, pair++) {
                if (i == (*pair)[0]) {
                    break;
                }
            }
            if (row == CSS_VARIANT_GROUPS) {
                return;
            }
        }
        avail[(*count)++] = i;
    }
}
#endif

void setupChallengeTeams(void) {
    s8 avail[NUM_CHOOSABLE_CHARACTERS];
    u8 count;
    s32 i;
    s32 team;
    u8 statCol;
    u8 n;
    u8 statRow;
    s32 slot;
    u8 index;
    int k;
    int m;
    s8 tmp;
    s16 charID;
    u8 captainIndex;
#if VERSION >= VERSION_JP // the demos don't save who bats or throws left-handed
    int handedness;
#else
    int side;
    int player;
    int a;
    int b;
    int swap;
    u8* chemRow;
    s8 list[10];
#endif

    count = 0;
    memset(avail, CHAR_ID_NONE, sizeof(avail));
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
#if VERSION >= VERSION_JP // the demos have no helper for this
        tryAddRecruit(avail, &count, i);
#else
        if ((int)g_Challenge.characters[i].recruitmentStatus == CHALLENGE_RECRUITMENT_CD_ON_BJ_TEAM) {
            if (setVariantsSelected(0, i, 1)) {
                for (k = 0; k < CSS_VARIANT_GROUPS; k++) {
                    if (i == variantPairs[k][0]) {
                        break;
                    }
                }
                if (k == CSS_VARIANT_GROUPS) {
                    continue;
                }
            }
            avail[count++] = i;
        }
#endif
    }
    Static_Stats_Tables.captainSelectedID[1] = CHAR_ID_BOWSERJR;
    if (g_Challenge.resumeSavedTeams) {
        for (i = 0; i < NUM_CAPTAINS; i++) {
            if (g_Challenge.captainCharID == captainIDOrderedOnCapSS[i]) {
                captainIndex = i;
                break;
            }
        }
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                if (team == 0) {
                    charID = Static_Stats_Tables.challengeRosters[captainIndex].charID[slot];
                } else {
                    charID = Static_Stats_Tables.challengeRosters[11].charID[slot];
                }
                statRow = charID / CHAR_STATS_PER_ROW;
                statCol = charID % CHAR_STATS_PER_ROW;
                copyCharacterStats(&inMemRoster[team][slot], &Static_Stats_Tables.characterStats[statRow][statCol]);
                cursorPositions.roster.rosterCharID[team][slot] = charID;
            }
        }
        sortCharactersByCaptainChemistry(0);
        sortCharactersByCaptainChemistry(1);
#if VERSION >= VERSION_JP // the demos also place the player's own team again
        assignFieldingPositions(1);
        assignBattingOrder(1);
#else
        assignFieldingPositions(0);
        assignFieldingPositions(1);
        assignBattingOrder(0);
        assignBattingOrder(1);
#endif
        for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
            g_Challenge.savedLineup[slot].charID = inMemRoster[0][slot].stats.CharID;
            g_Challenge.savedLineup[slot].battingOrder = lineUpInfoStruct[0][slot].battingOrder;
            g_Challenge.savedLineup[slot].DEMO_VALUE(signedFieldingPosition, fieldingPosition) = lineUpInfoStruct[0][slot].fieldingPosition;
#if VERSION >= VERSION_JP // the demos do not save which hand a player uses
            g_Challenge.savedLineup[slot].handedness = inMemRoster[0][slot].stats.BattingStance + inMemRoster[0][slot].stats.FieldingArm * 2;
#endif
        }
    } else {
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
                if (team == 0) {
                    charID = g_Challenge.savedLineup[slot].charID;
#if VERSION < VERSION_JP // the demos set the player's own team here
                    lineUpInfoStruct[team][slot].rosterSlot = slot;
                    lineUpInfoStruct[team][slot].battingOrder = g_Challenge.savedLineup[slot].battingOrder;
                    lineUpInfoStruct[team][slot].fieldingPosition = g_Challenge.savedLineup[slot].signedFieldingPosition;
#endif
                } else {
                    charID = Static_Stats_Tables.challengeRosters[11].charID[slot];
                    if (charID != CHAR_ID_BOWSERJR && (n = count) != 0) {
                        do {
                            index = randRangeInclusive(0, n - 1);
                            charID = avail[index];
                        } while (charID == CHAR_ID_NONE);
                        avail[index] = CHAR_ID_NONE;
                        Static_Stats_Tables.charOnCharacterGridSelected[charID] = 1;
                        for (k = 0; k < n - 1; k++) {
                            for (m = k + 1; m < n; m++) {
                                if (avail[k] == CHAR_ID_NONE) {
                                    tmp = avail[k];
                                    avail[k] = avail[m];
                                    avail[m] = tmp;
                                }
                            }
                        }
                        count--;
                    }
                }
                statRow = charID / CHAR_STATS_PER_ROW;
                statCol = charID % CHAR_STATS_PER_ROW;
                copyCharacterStats(&inMemRoster[team][slot], &Static_Stats_Tables.characterStats[statRow][statCol]);
#if VERSION >= VERSION_JP // the demos don't save who bats or throws left-handed
                if (team == 0) {
                    handedness = g_Challenge.savedLineup[slot].handedness;
                    lineUpInfoStruct[team][slot].rosterSlot = slot;
                    lineUpInfoStruct[team][slot].battingOrder = g_Challenge.savedLineup[slot].battingOrder;
                    lineUpInfoStruct[team][slot].fieldingPosition = g_Challenge.savedLineup[slot].signedFieldingPosition;
                    inMemRoster[team][slot].stats.FieldingArm = handedness / 2U;
                    inMemRoster[team][slot].stats.BattingStance = handedness % 2;
                }
#endif
                cursorPositions.roster.rosterCharID[team][slot] = charID;
            }
            if (team != 0) {
#if VERSION < VERSION_JP // the demos sort only the other team
                sortCharactersByCaptainChemistry(1);
#endif
                assignFieldingPositions(1);
                assignBattingOrder(1);
            }
        }
#if VERSION >= VERSION_JP // the demos sort only the other team
        sortCharactersByCaptainChemistry(0);
        sortCharactersByCaptainChemistry(1);
#endif
    }
#if VERSION >= VERSION_JP // the demos sort the good teammates here
    sortHighChemTeammates(0, (CharacterStats*)inMemRoster);
    setCaptainLocInRoster();
#else
    setCaptainLocInRoster();
    // The demos do both teams, and also copy the character numbers for the cursors.
    for (side = 0; side < TEAMS_PER_GAME; side++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            chemRow = inMemRoster[side][player].chemistryByCharacter;
            for (a = 0; a < PLAYERS_PER_TEAM; a++) {
                if (chemRow[inMemRoster[side][a].stats.CharID] < CHEM_HIGH_MIN ||
                    chemRow[inMemRoster[side][a].stats.CharID] == CHEM_PERFECT) {
                    list[a] = CHAR_ID_NONE;
                } else {
                    list[a] = inMemRoster[side][a].stats.CharID;
                }
            }
            for (a = 0; a < PLAYERS_PER_TEAM; a++) {
                for (b = 0; b < 10; b++) {
                    if (list[a] > list[b]) {
                        swap = list[side]; // BUG: should be list[a] (original code)
                        list[a] = list[b];
                        list[b] = swap;
                    }
                }
            }
            memcpy(Static_Stats_Tables.highChemTeammates[side][player], list, PLAYERS_PER_TEAM);
            cursorPositions.roster.rosterCharID[side][player] = inMemRoster[side][player].stats.CharID;
        }
    }
#endif
    setPortOfEachPlayer();
    setCaptainLocInRoster();
    teamLogoDetermination(0);
    teamLogoDetermination(1);
}

void playStream(u8 streamId) {
    u8 id;

    if (audioFileDescriptors.enableMusic) {
        id = streamId;
        jukeboxSetVolume(((u8 (*)[2])streamVolumes)[id][0], ((u8 (*)[2])streamVolumes)[id][0]);
        if (id == 12) {
            jukeboxSetMode(JUKEBOX_MODE_STOP_AT_END);
        } else {
            jukeboxSetMode(JUKEBOX_MODE_REPEAT_TRACK);
        }
        jukeboxQueueTrackUnchecked((char**)&streamDescriptors[id], &jukeboxWork[id], 0, NULL);
        jukeboxCmd(JUKEBOX_CMD_NEXT);
        jukeboxCmd(JUKEBOX_CMD_PLAY);
    }
}

void stopMenuStream(u8 index) {
    if (audioFileDescriptors.enableMusic) {
        jukeboxCmd(JUKEBOX_CMD_STOP);
        // Likely a bug: nothing in this unit queues a track from this array.
        jukeboxRemoveTrack(&unqueuedStreamTracks[index]);
    }
}

#if VERSION >= VERSION_JP // the demos change the volume by a fixed step in each frame
BOOL fadeOutStream(u32 frames, u8 target) {
    u8 volume = jukeboxGetVolume() >> 8;

    if (streamFadeOutActive == 0) {
        streamFadeOutRate = volume / (frames / 60);
        if (streamFadeOutRate > 60) {
            streamFadeOutRate = 60;
        }
        streamFadeOutActive = 1;
    }
    if (streamFadeOutFrame % (60 / streamFadeOutRate) == 0) {
        volume--;
        streamFadeOutFrame = 0;
    }
    if (volume <= target || frames == 1) {
        streamFadeOutFrame = 0;
        lbl_803CBD1A = 0;
        streamFadeOutRate = 0;
        streamFadeOutActive = 0;
        return FALSE;
    }
    jukeboxSetVolume(volume, volume);
    streamFadeOutFrame++;
    return TRUE;
}

BOOL fadeInStream(u32 frames, u8 target) {
    u8 volume = jukeboxGetVolume() >> 8;

    streamFadeInVolume = volume;
    if (volume >= target) {
        streamFadeInVolume = target;
        return FALSE;
    }
    if (streamFadeInActive == 0) {
        streamFadeInRate = target / (frames / 60);
        if (streamFadeInRate > 60) {
            streamFadeInRate = 60;
        }
        streamFadeInActive = 1;
    }
    if (streamFadeInFrame % (60 / streamFadeInRate) == 0) {
        streamFadeInFrame = 0;
        streamFadeInVolume++;
    }
    if (streamFadeInVolume >= target) {
        streamFadeInFrame = 0;
        streamFadeInRate = 0;
        streamFadeInActive = 0;
        jukeboxSetVolume(target, target);
        return FALSE;
    }
    jukeboxSetVolume(streamFadeInVolume, streamFadeInVolume);
    streamFadeInFrame++;
    return TRUE;
}
#else
BOOL fadeOutStream(u32 frames, u8 target) {
    u16 volume = jukeboxGetVolume();
    u8 left = volume >> 8;
    u8 right = volume & 0xFF;
    s16 newLeft = left;

    if (streamFadeOutActive == 0) {
        streamFadeOutActive = 1;
        streamFadeOutRateLeft = left / frames;
        streamFadeOutRateRight = right / frames;
    }
    newLeft -= streamFadeOutRateLeft;
    if (newLeft <= target || frames == 1) {
        streamFadeOutActive = 0;
        return FALSE;
    }
    jukeboxSetVolume(newLeft, right - streamFadeOutRateRight);
    return TRUE;
}

BOOL fadeInStream(u32 frames, u8 target) {
    u8 volume = jukeboxGetVolume() >> 8;

    streamFadeInVolume = volume;
    if (volume == target) {
        return FALSE;
    }
    if (streamFadeInActive == 0) {
        streamFadeInRate = target / frames;
        streamFadeInActive = 1;
    }
    streamFadeInVolume += streamFadeInRate;
    jukeboxSetVolume(streamFadeInVolume, streamFadeInVolume);
    if (streamFadeInVolume >= target) {
        streamFadeInVolume = target;
        return FALSE;
    }
    return TRUE;
}
#endif

// BUG: the range is inclusive, so 12 reads one entry past the 12 captains.
#ifdef __MWERKS__
#define RANDOM_DEMO_CAPTAIN() captainIDOrderedOnCapSS[randRangeInclusive(0, 12)]
#else // captainIDMappings follows the table
static int randomDemoCaptain(void) {
    int i = randRangeInclusive(0, 12);
    return i < 12 ? captainIDOrderedOnCapSS[i] : captainIDMappings[0];
}
#define RANDOM_DEMO_CAPTAIN() randomDemoCaptain()
#endif

void pickRandomDemoCaptains(void) {
    int* ids = Static_Stats_Tables.captainSelectedID;

    ids[0] = RANDOM_DEMO_CAPTAIN();
    do {
        ids[1] = RANDOM_DEMO_CAPTAIN();
    } while (ids[0] == ids[1]);
}

void draftRandomDemoTeam(u8 team) {
    s8 avail[NUM_CHOOSABLE_CHARACTERS];
    s8 tmp;
    int i;
    int j;
    s32 slot;
    s8 index;
    s8 pick;
    int row;
    int col;
    int k;
    s16 variant;
    int captain;

    captain = Static_Stats_Tables.captainSelectedID[team];
    cursorPositions.roster.rosterCharID[team][0] = captain;
    sortCharactersByCaptainChemistry(team);
    memset(avail, -1, sizeof(avail));
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainChemistryOrder[team][i]] == 0) {
            avail[i] = Static_Stats_Tables.captainChemistryOrder[team][i];
        }
    }
    for (slot = 1; slot < PLAYERS_PER_TEAM; slot++) {
        for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
            for (j = i; j < NUM_CHOOSABLE_CHARACTERS; j++) {
                if (avail[i] == -1 && avail[j] != -1) {
                    tmp = avail[i];
                    avail[i] = avail[j];
                    avail[j] = tmp;
                    break;
                }
            }
        }
        do {
            index = randRangeInclusive(0, 19);
            pick = avail[index];
        } while (pick == -1);
        avail[index] = -1;
        Static_Stats_Tables.charOnCharacterGridSelected[pick] = 1;
        setVariantsSelected(team, pick, 1);
        for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
            for (col = 0; col < CSS_VARIANTS_PER_GROUP; col++) {
                if (pick == variantPairs[row][col]) {
                    pick = variantPairs[row][0];
                    for (k = 0; k < CSS_VARIANTS_PER_GROUP; k++) {
                        variant = variantPairs[row][k];
                        if (variant != -1) {
                            for (j = 0; j < NUM_CHOOSABLE_CHARACTERS; j++) {
                                if (avail[j] == variant) {
                                    avail[j] = -1;
                                }
                            }
                        }
                    }
                    goto found;
                }
            }
        }
    found: // goto: leaves two loops. A search helper does not match.
        cursorPositions.roster.rosterCharID[team][slot] = pick;
        cursorPositions.roster.chemWCaptain[team][slot] =
            Static_Stats_Tables.characterStats[pick / CHAR_STATS_PER_ROW][pick % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
    }
    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        lineUpInfoStruct[team][slot].rosterSlot = lineUpInfoStruct[team][slot].battingOrder = lineUpInfoStruct[team][slot].fieldingPosition = slot;
    }
    calcStartingChemStars(team);
}

void sortCharactersByCaptainChemistry(u8 team) {
    u8 ids[NUM_CHOOSABLE_CHARACTERS];
    u8 chem[NUM_CHOOSABLE_CHARACTERS];
    int captain;
    int row;
    int col;
    s32 i;
    int k;
    u8 best;
    u8 tmpID;
    u8 tmpChem;

    captain = Static_Stats_Tables.captainSelectedID[team];
    col = captain % CHAR_STATS_PER_ROW;
    row = captain / CHAR_STATS_PER_ROW;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        chem[i] = Static_Stats_Tables.characterStats[row][col].chemistryByCharacter[i];
        ids[i] = i;
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        best = chem[i];
        for (k = i + 1; k < NUM_CHOOSABLE_CHARACTERS; k++) {
            if (best < chem[k]) {
                tmpChem = chem[i];
                best = chem[k];
                tmpID = ids[i];
                chem[i] = chem[k];
                ids[i] = ids[k];
                chem[k] = tmpChem;
                ids[k] = tmpID;
            }
        }
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        Static_Stats_Tables.captainChemistryOrder[team][i] = ids[i];
    }
}

u8 setVariantsSelected(u8 port, u8 charID, u8 flag) {
    int row;
    int i;
    int k;

#if VERSION >= VERSION_JP // the demos don't check for an empty slot
    if (charID == -1) {
        return FALSE;
    }
#endif
    for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
        for (i = 0; i < CSS_VARIANTS_PER_GROUP; i++) {
            if (charID == variantPairs[row][i]) {
                for (k = 0; k < CSS_VARIANTS_PER_GROUP; k++) {
                    if (variantPairs[row][k] != -1 && flag != 2) {
                        Static_Stats_Tables.charOnCharacterGridSelected[variantPairs[row][k]] = flag;
                    }
                }
                return TRUE;
            }
        }
    }
    return FALSE;
}

s16 getCharacterVariant(s16 charID, s8 col) {
    int row;
    int i;

    for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
        for (i = 0; i < CSS_VARIANTS_PER_GROUP; i++) {
            if (charID == variantPairs[row][i]) {
                if (col == -1) {
                    return charID;
                }
                // The Challenge opponent scan can request column 5, the start of the next row.
                return *(s16*)((u8*)&variantPairs + row * sizeof(variantPairs[0]) + col * sizeof(s16));
            }
            if (variantPairs[row][i] == -1) {
                break;
            }
        }
    }
    return -1;
}

void teamLogoDetermination(int team) {
    int captain;
    int i;
    s8 group = -1;
    u8 logo;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        if (team == 0) {
            captain = Static_Stats_Tables.captainSelectedID[team] = g_Challenge.captainCharID;
        } else {
            captain = Static_Stats_Tables.captainSelectedID[team] = (s8)g_Challenge.opponentCaptainCharID;
        }
    } else {
        captain = Static_Stats_Tables.captainSelectedID[team];
    }
    for (i = 0; i < NUM_CAPTAINS; i++) {
        if (captain == captainIDMappings[i]) {
            group = i;
            break;
        }
    }
    logo = teamCompositionLogos(team, captain);
    if (logo == 0) {
        logo = teamClassTypeLogos(team, captain);
        if (logo != 0) {
            Static_Stats_Tables.teamName[team] = logo - 1 + group * 4;
        } else {
            Static_Stats_Tables.teamName[team] = (group + 1) * 4 - 1;
        }
    } else {
        Static_Stats_Tables.teamName[team] = logo - 1 + group * 4;
    }
#if VERSION < VERSION_JP // in the trial every team keeps its captain's first name
    switch (captain) {
    case CHAR_ID_MARIO:
        Static_Stats_Tables.teamName[team] = 3;
        break;
    case CHAR_ID_LUIGI:
        Static_Stats_Tables.teamName[team] = 7;
        break;
    case CHAR_ID_PEACH:
        Static_Stats_Tables.teamName[team] = 11;
        break;
    case CHAR_ID_DAISY:
        Static_Stats_Tables.teamName[team] = 15;
        break;
    case CHAR_ID_YOSHI:
        Static_Stats_Tables.teamName[team] = 19;
        break;
    case CHAR_ID_BIRDO:
        Static_Stats_Tables.teamName[team] = 23;
        break;
    case CHAR_ID_WARIO:
        Static_Stats_Tables.teamName[team] = 27;
        break;
    case CHAR_ID_WALUIGI:
        Static_Stats_Tables.teamName[team] = 31;
        break;
    case CHAR_ID_DK:
        Static_Stats_Tables.teamName[team] = 35;
        break;
    case CHAR_ID_DIDDY:
        Static_Stats_Tables.teamName[team] = 39;
        break;
    case CHAR_ID_BOWSER:
        Static_Stats_Tables.teamName[team] = 43;
        break;
    case CHAR_ID_BOWSERJR:
        Static_Stats_Tables.teamName[team] = 47;
        break;
    }
#endif
}

static inline int findVariantRow(int charID) {
    int row;
    int col;

    for (row = 0; row < CSS_VARIANT_GROUPS; row++) {
        for (col = 0; col < CSS_VARIANTS_PER_GROUP; col++) {
            if (charID == variantPairs[row][col]) {
                return row;
            }
        }
    }
    return -1;
}

u8 teamCompositionLogos(int team, int captain) {
    BOOL found[TEAM_LOGO_CHARACTERS];
    int m;
    int i;
    int set;
    int group;
    int v;
    int count;
    int row;
    int k;

    group = -1;
    count = 0;
    for (i = 0; i < TEAM_LOGO_CHARACTERS; i++) {
        found[i] = FALSE;
    }
    for (i = 0; i < NUM_CAPTAINS; i++) {
        if (captain == captainIDMappings[i]) {
            group = i;
            break;
        }
    }
    for (set = 0; set < 2; set++) {
        for (m = 0; m < TEAM_LOGO_CHARACTERS; m++) {
            for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                if (cursorPositions.roster.rosterCharID[team][k] == teamLogoCharacterSets[group * 2 + set][m]) {
                    found[m] = TRUE;
                    count++;
                }
            }
            /* redundant self-store; present in the original code */
            teamLogoCharacterSets[group * 2 + set][m] = teamLogoCharacterSets[group * 2 + set][m];
        }
        if (count == TEAM_LOGO_CHARACTERS) {
            return set + 1;
        }
        for (m = 0; m < TEAM_LOGO_CHARACTERS; m++) {
            if (found[m] != TRUE) {
                row = findVariantRow(teamLogoCharacterSets[group * 2 + set][m]);
                if (row != -1) {
                    for (v = 1; v < CSS_VARIANTS_PER_GROUP; v++) {
                        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                            if (cursorPositions.roster.rosterCharID[team][k] == variantPairs[row][v]) {
                                count++;
                                found[m] = TRUE;
                                if (count == TEAM_LOGO_CHARACTERS) {
                                    return set + 1;
                                }
                                goto next;
                            }
                        }
                    }
                }
            }
        next:; // goto: leaves two loops. A search helper does not match.
        }
        for (i = 0; i < TEAM_LOGO_CHARACTERS; i++) {
            found[i] = FALSE;
        }
        count = 0;
    }
    return 0;
}

u8 teamClassTypeLogos(int team, int captain) {
    int classCount[CHARACTER_CLASS_COUNT];
    int classes[2][PLAYERS_PER_TEAM];
    int i;
    s32 j;
    int k;
    int favored;
    u8 charClass;

    for (i = 0; i < CHARACTER_CLASS_COUNT; i++) {
        classCount[i] = 0;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        classes[team][i] = 0;
        /* flat signed view of rosterCharID[team][i] */
        charClass = Static_Stats_Tables.characterStats
                        [((s8*)&cursorPositions)[team * PLAYERS_PER_TEAM + i + (int)sizeof(cursorPositions.cursor)] / CHAR_STATS_PER_ROW]
                        [((s8*)&cursorPositions)[team * PLAYERS_PER_TEAM + i + (int)sizeof(cursorPositions.cursor)] % CHAR_STATS_PER_ROW]
                            .stats.CharacterClass;
        classes[team][i] = charClass;
    }
    for (i = 0; i < NUM_CAPTAINS; i++) {
        if (captain == captainIDMappings[i]) {
            favored = captainFavoredClasses[i];
            break;
        }
    }
    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        classCount[classes[team][j]]++;
    }
    for (k = 0; k < CHARACTER_CLASS_COUNT; k++) {
        if (classCount[favored] <= classCount[k] && k != favored) {
            return 0;
        }
    }
    for (k = 0; k < CHARACTER_CLASS_COUNT; k++) {
        if (classCount[k] >= 3 && k == favored) {
            return 3;
        }
    }
    return 0;
}

#if VERSION >= VERSION_JP
void selectRandomStadium(void) {
    u8 stadium;

    if (superstarUnlocked[0xF5]) {
        stadium = randRangeInclusive(STADIUM_ID_MARIO_STADIUM, STADIUM_ID_DK_JUNGLE);
    } else {
        do {
            stadium = randRangeInclusive(STADIUM_ID_MARIO_STADIUM, STADIUM_ID_DK_JUNGLE);
        } while (stadium == STADIUM_ID_BOWSERS_CASTLE);
    }
    g_d_GameSettings.StadiumID = stadium;
}
#else // the trial picks between Mario Stadium and Peach Garden
void selectRandomStadium(void) {
    u32 side = nextRandSeed() & 1;
    u8 stadium;

    if (side == 0) {
        stadium = STADIUM_ID_MARIO_STADIUM;
    } else if (side == 1) {
        stadium = STADIUM_ID_PEACH_GARDEN;
    } else {
        stadium = STADIUM_ID_DK_JUNGLE;
    }
    g_d_GameSettings.StadiumID = stadium;
}
#endif

void calcStartingChemStars(u8 team) {
    int i;
    int sum = 0;
    int average = 0;
    int count = 0;
    u8 stars = 0;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.chemWCaptain[team][i] != 0 &&
            cursorPositions.roster.rosterCharID[team][i] != Static_Stats_Tables.captainSelectedID[team]) {
            sum += cursorPositions.roster.chemWCaptain[team][i];
            count++;
        }
    }
    if (count != 0) {
        average = sum / count;
    }
    // Each band starts at its CHEM_STARS_x_MIN and stops at one below the band above it. MAX_TEAM_STARS is the top band.
    if (average >= CHEM_STARS_5_MIN) {
        stars = MAX_TEAM_STARS;
    } else if (average <= CHEM_STARS_5_MIN - 1 && average >= CHEM_STARS_4_MIN) {
        stars = 4;
    } else if (average <= CHEM_STARS_4_MIN - 1 && average >= CHEM_STARS_3_MIN) {
        stars = 3;
    } else if (average <= CHEM_STARS_3_MIN - 1 && average >= CHEM_STARS_2_MIN) {
        stars = 2;
    } else if (average <= CHEM_STARS_2_MIN - 1 && average > 0) {
        stars = 1;
    }
    Static_Stats_Tables.startingChemStars[team] = stars;
}

static inline void buildHighChemLists(int team, CharacterStats* player, int j) {
    s8 list[10];
    s8 tmp;
    int i;
    int k;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (player->chemistryByCharacter[inMemRoster[team][i].stats.CharID] < CHEM_HIGH_MIN ||
            player->chemistryByCharacter[inMemRoster[team][i].stats.CharID] == CHEM_PERFECT) {
            list[i] = CHAR_ID_NONE;
        } else {
            list[i] = inMemRoster[team][i].stats.CharID;
        }
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (k = 0; k < 10; k++) {
            if (list[i] > list[k]) {
                tmp = list[i];
                list[i] = list[k];
                list[k] = tmp;
            }
        }
    }
    memcpy(Static_Stats_Tables.highChemTeammates[team][j], list, PLAYERS_PER_TEAM);
}

void buildHighChemTeammates(u8 team) {
    int j;

    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        buildHighChemLists(team, &inMemRoster[team][j], j);
    }
}

// BUG: assignBattingOrder uses the character id of a captain as a roster slot. Team 0's slots 9 to 17 are the other team.
#ifdef __MWERKS__
#define CHAR_ID_OF_CAPTAIN_SLOT(team, captain) inMemRoster[team][captain].stats.CharID
#else // lineUpInfoStruct and g_SaveMirror follow the rosters. All bytes read there are single u8 or s8 members.
static s16 charIDOfCaptainSlot(int team, int captain) {
    int slot = team * PLAYERS_PER_TEAM + captain;
    int offset = (slot - TEAMS_PER_GAME * PLAYERS_PER_TEAM) * (int)sizeof(CharacterStats) + OFFSET_OF(CharacterStats, stats.CharID);
    const u8 *at;

    if (slot < TEAMS_PER_GAME * PLAYERS_PER_TEAM) {
        return inMemRoster[slot / PLAYERS_PER_TEAM][slot % PLAYERS_PER_TEAM].stats.CharID;
    }
    if (offset < (int)sizeof(lineUpInfoStruct)) {
        at = (const u8 *)lineUpInfoStruct + offset;
    } else {
        at = (const u8 *)&g_SaveMirror + (offset - (int)sizeof(lineUpInfoStruct));
    }
    return (s16)(at[0] << 8 | at[1]);
}
#define CHAR_ID_OF_CAPTAIN_SLOT(team, captain) charIDOfCaptainSlot(team, captain)
#endif

void assignBattingOrder(u8 team) {
    s16 ids[PLAYERS_PER_TEAM];
    s8 order[PLAYERS_PER_TEAM];
    s8 captains[PLAYERS_PER_TEAM];
    s16 charID;
    u8 position;
    s32 i;
    int j;
    int k;
    int r;
    u8 count;
    u8 otherCount;
    u8 slot;
    // Challenge's team screens call this before captainChemistryOrder is set, so no rank is found. The console compares
    // the old values of two registers there, &g_DiskLoader and &g_Graphic: below every rank, and the first is lower.
    int rankA UNSET(-1);
    int rankB UNSET(-1);
    int tmp;
    u8 statRow;
    u8 statCol;
    u8 charClass;
    u8 isCaptain;
    s8 others[PLAYERS_PER_TEAM];
    s8 key;
    int captainKey;
    s8 other;
    u8 positions[PLAYERS_PER_TEAM];

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        others[i] = CHAR_ID_NONE;
        captains[i] = CHAR_ID_NONE;
        order[i] = CHAR_ID_NONE;
        ids[i] = inMemRoster[team][i].stats.CharID;
        positions[i] = cursorPositions.roster.positionSwapMapping[team][i];
    }
    order[classPreferredLineupSpots[0][inMemRoster[team][0].stats.CharacterClass][0]] = inMemRoster[team][0].stats.CharID;
    count = 0;
    for (j = 1; j < PLAYERS_PER_TEAM; j++) {
        for (k = 0; k < NUM_CAPTAINS; k++) {
            if (captainIDOrderedOnCapSS[k] == inMemRoster[team][j].stats.CharID) {
                captains[count++] = inMemRoster[team][j].stats.CharID;
            }
        }
    }
    if (captains[0] != CHAR_ID_NONE) {
        if (captains[1] == CHAR_ID_NONE) {
            statRow = captains[0] / CHAR_STATS_PER_ROW;
            statCol = captains[0] % CHAR_STATS_PER_ROW;
            charClass = Static_Stats_Tables.characterStats[statRow][statCol].stats.CharacterClass;
            for (k = 0; k < LINEUP_CHOICES_PER_CLASS; k++) {
                position = classPreferredLineupSpots[0][charClass][k];
                if (order[position] == CHAR_ID_NONE) {
                    order[position] = captains[0];
                    break;
                }
            }
            if (k == LINEUP_CHOICES_PER_CLASS) {
                do {
                    slot = randRangeInclusive(0, PLAYERS_PER_TEAM - 1);
                } while (order[slot] != CHAR_ID_NONE);
                order[slot] = captains[0];
            }
        } else {
            for (j = 0; j < 8; j++) {
                if (captains[j] == CHAR_ID_NONE) {
                    break;
                }
                captainKey = CHAR_ID_OF_CAPTAIN_SLOT(team, captains[j]);
                for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
                    if (Static_Stats_Tables.captainChemistryOrder[team][r] == captainKey) {
                        rankA = r;
                        break;
                    }
                }
                for (k = j + 1; k < PLAYERS_PER_TEAM; k++) {
                    if ((other = captains[k]) == CHAR_ID_NONE) {
                        break;
                    }
                    for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
                        if (Static_Stats_Tables.captainChemistryOrder[team][r] == other) {
                            rankB = r;
                            break;
                        }
                    }
                    if (rankA > rankB) {
                        tmp = other;
                        captains[k] = captains[j];
                        captains[j] = tmp;
                    }
                }
            }
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (captains[j] == CHAR_ID_NONE) {
                    break;
                }
                statRow = captains[j] / CHAR_STATS_PER_ROW;
                statCol = captains[j] % CHAR_STATS_PER_ROW;
                charClass = Static_Stats_Tables.characterStats[statRow][statCol].stats.CharacterClass;
                for (k = 0; k < LINEUP_CHOICES_PER_CLASS; k++) {
                    position = classPreferredLineupSpots[0][charClass][k];
                    if (order[position] == CHAR_ID_NONE) {
                        order[position] = captains[j];
                        break;
                    }
                }
                if (k == LINEUP_CHOICES_PER_CLASS) {
                    do {
                        slot = randRangeInclusive(0, PLAYERS_PER_TEAM - 1);
                    } while (order[slot] != CHAR_ID_NONE);
                    order[slot] = captains[j];
                }
            }
        }
    }
    otherCount = 0;
    for (j = 1; j < PLAYERS_PER_TEAM; j++) {
        isCaptain = FALSE;
        for (k = 0; k < NUM_CAPTAINS; k++) {
            if (captainIDOrderedOnCapSS[k] == inMemRoster[team][j].stats.CharID) {
                isCaptain = TRUE;
            }
        }
        /* redundant self-store; present in the original code */
        inMemRoster[team][j].stats.CharID = inMemRoster[team][j].stats.CharID;
        if (!isCaptain) {
            others[otherCount++] = inMemRoster[team][j].stats.CharID;
        }
    }
    for (j = 0; j < 8; j++) {
        if ((key = others[j]) == CHAR_ID_NONE) {
            break;
        }
        for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
            if (Static_Stats_Tables.captainChemistryOrder[team][r] == key) {
                rankA = r;
                break;
            }
        }
        for (k = j + 1; k < PLAYERS_PER_TEAM; k++) {
            if ((other = others[k]) == CHAR_ID_NONE) {
                break;
            }
            for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
                if (Static_Stats_Tables.captainChemistryOrder[team][r] == other) {
                    rankB = r;
                    break;
                }
            }
            if (rankA > rankB) {
                tmp = other;
                others[k] = others[j];
                others[j] = tmp;
            }
        }
    }
    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        if (others[j] == CHAR_ID_NONE) {
            break;
        }
        charClass = Static_Stats_Tables.characterStats[others[j] / CHAR_STATS_PER_ROW][others[j] % CHAR_STATS_PER_ROW].stats.CharacterClass;
        for (k = 0; k < LINEUP_CHOICES_PER_CLASS; k++) {
            position = classPreferredLineupSpots[0][charClass][k];
            if (order[position] == CHAR_ID_NONE) {
                order[position] = others[j];
                break;
            }
        }
        if (k == LINEUP_CHOICES_PER_CLASS) {
            do {
                slot = randRangeInclusive(0, PLAYERS_PER_TEAM - 1);
            } while (order[slot] != CHAR_ID_NONE);
            order[slot] = others[j];
        }
    }
    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        copyCharacterStats(&inMemRoster[team][j], &Static_Stats_Tables.characterStats[order[j] / CHAR_STATS_PER_ROW][order[j] % CHAR_STATS_PER_ROW]);
        sortHighChemTeammates(team, inMemRoster[team]);
        lineUpInfoStruct[team][j].rosterSlot = j;
        lineUpInfoStruct[team][j].battingOrder = j;
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            if (order[j] == ids[k] && ids[k] != CHAR_ID_NONE) {
                ids[k] = CHAR_ID_NONE;
                break;
            }
        }
        lineUpInfoStruct[team][j].fieldingPosition = positions[k];
    }
}

void assignFieldingPositions(u8 team) {
    s8 positions[PLAYERS_PER_TEAM];
    s8 captains[PLAYERS_PER_TEAM];
    s8 others[PLAYERS_PER_TEAM];
    s32 i;
    s32 t;
    u8 otherCount;
    int m;
    s32 s;
    int tmp;
    int r;
    s32 j;
    int k;
    u8 ok = FALSE;
    u8 okOther;
    u8 isCaptain;
    u8 position;
    u8 randomPosition;
    u8 statRow;
    u8 statCol;
    u8 charClass;
    s8 key;
    s8 other;
    u8 count;
    // As in assignBattingOrder no rank is found in Challenge. Here the first of the two addresses is the higher one.
    int rankA UNSET(-1);
    int captain;
    int rankB UNSET(-2);
    int captainKey;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        others[i] = CHAR_ID_NONE;
        captains[i] = CHAR_ID_NONE;
        positions[i] = FIELDING_POSITION_NONE;
    }
    captain = Static_Stats_Tables.captainSelectedID[team];
    position = FIELDING_POSITION_PITCHER;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cursorPositions.roster.rosterCharID[team][i] == captain) {
            positions[i] = position;
        }
    }
    count = 0;
    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        for (k = 0; k < NUM_CAPTAINS; k++) {
            if (cursorPositions.roster.rosterCharID[team][j] == captainIDOrderedOnCapSS[k] &&
                captain != cursorPositions.roster.rosterCharID[team][j]) {
                captains[count++] = cursorPositions.roster.rosterCharID[team][j];
            }
        }
    }
    if (captains[0] != CHAR_ID_NONE) {
        if (captains[1] == CHAR_ID_NONE) {
            statRow = captains[0] / CHAR_STATS_PER_ROW;
            statCol = captains[0] % CHAR_STATS_PER_ROW;
            charClass = Static_Stats_Tables.characterStats[statRow][statCol].stats.CharacterClass;
            for (j = 0; j < LINEUP_CHOICES_PER_CLASS; j++) {
                position = classPreferredLineupSpots[1][charClass][j];
                for (m = 0; m < PLAYERS_PER_TEAM; m++) {
                    if (positions[m] == position) {
                        break;
                    }
                }
                if (m == PLAYERS_PER_TEAM) {
                    for (s = 0; s < PLAYERS_PER_TEAM; s++) {
                        if (captains[0] == cursorPositions.roster.rosterCharID[team][s] && positions[s] == FIELDING_POSITION_NONE) {
                            positions[s] = position;
                            goto placedCaptain;
                        }
                    }
                }
            }
            if (j == LINEUP_CHOICES_PER_CLASS) {
                do {
                    randomPosition = randRangeInclusive(FIELDING_POSITION_PITCHER, FIELDING_POSITION_RIGHT_FIELD);
                    for (m = 0; m < PLAYERS_PER_TEAM; m++) {
                        if (positions[m] == randomPosition) {
                            ok = FALSE;
                            break;
                        }
                    }
                    if (m == PLAYERS_PER_TEAM) {
                        ok = TRUE;
                    }
                } while (!ok);
                for (s = 0; s < PLAYERS_PER_TEAM; s++) {
                    if (captains[0] == cursorPositions.roster.rosterCharID[team][s]) {
                        positions[s] = randomPosition;
                        goto placedCaptain;
                    }
                }
            }
        } else {
            for (j = 0; j < 8; j++) {
                if (captains[j] == CHAR_ID_NONE) {
                    break;
                }
                // BUG: ranks roster slot j where the swap below moves captains[j]; the
                // same sort of the other characters reads its own list.
                captainKey = cursorPositions.roster.rosterCharID[team][j];
                for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
                    if (Static_Stats_Tables.captainChemistryOrder[team][r] == captainKey) {
                        rankA = r;
                        break;
                    }
                }
                for (t = j + 1; t < PLAYERS_PER_TEAM; t++) {
                    if ((other = captains[t]) == CHAR_ID_NONE) {
                        break;
                    }
                    for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
                        if (Static_Stats_Tables.captainChemistryOrder[team][r] == other) {
                            rankB = r;
                            break;
                        }
                    }
                    if (rankA > rankB) {
                        tmp = other;
                        captains[t] = captains[j];
                        captains[j] = tmp;
                    }
                }
            }
            for (j = 0; j < PLAYERS_PER_TEAM; j++) {
                if (captains[j] == CHAR_ID_NONE) {
                    break;
                }
                statRow = captains[j] / CHAR_STATS_PER_ROW;
                statCol = captains[j] % CHAR_STATS_PER_ROW;
                charClass = Static_Stats_Tables.characterStats[statRow][statCol].stats.CharacterClass;
                for (k = 0; k < LINEUP_CHOICES_PER_CLASS; k++) {
                    position = classPreferredLineupSpots[1][charClass][k];
                    for (m = 0; m < PLAYERS_PER_TEAM; m++) {
                        if (positions[m] == position) {
                            break;
                        }
                    }
                    if (m == PLAYERS_PER_TEAM) {
                        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                            if (captains[j] == cursorPositions.roster.rosterCharID[team][i] && positions[i] == FIELDING_POSITION_NONE) {
                                positions[i] = position;
                                goto placedCaptain;
                            }
                        }
                    }
                }
                if (k == LINEUP_CHOICES_PER_CLASS) {
                    do {
                        randomPosition = randRangeInclusive(FIELDING_POSITION_PITCHER, FIELDING_POSITION_RIGHT_FIELD);
                        for (m = 0; m < PLAYERS_PER_TEAM; m++) {
                            if (positions[m] == randomPosition) {
                                ok = FALSE;
                                break;
                            }
                        }
                        if (m == PLAYERS_PER_TEAM) {
                            ok = TRUE;
                        }
                    } while (!ok);
                    for (s = 0; s < PLAYERS_PER_TEAM; s++) {
                        if (captains[j] == cursorPositions.roster.rosterCharID[team][s]) {
                            positions[s] = randomPosition;
                            break;
                        }
                    }
                }
            placedCaptain:; // goto: leaves the lineup and slot loops.
            }
        }
    }
    otherCount = 0;
    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        isCaptain = FALSE;
        for (k = 0; k < NUM_CAPTAINS; k++) {
            if (cursorPositions.roster.rosterCharID[team][j] == captainIDOrderedOnCapSS[k]) {
                isCaptain = TRUE;
            }
        }
        /* redundant self-store; present in the original code */
        cursorPositions.roster.rosterCharID[team][j] = cursorPositions.roster.rosterCharID[team][j];
        if (!isCaptain) {
            others[otherCount++] = cursorPositions.roster.rosterCharID[team][j];
        }
    }
    for (j = 0; j < 8; j++) {
        if ((key = others[j]) == CHAR_ID_NONE) {
            break;
        }
        for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
            if (Static_Stats_Tables.captainChemistryOrder[team][r] == key) {
                rankA = r;
                break;
            }
        }
        for (t = j + 1; t < PLAYERS_PER_TEAM; t++) {
            if ((other = others[t]) == CHAR_ID_NONE) {
                break;
            }
            for (r = 0; r < NUM_CHOOSABLE_CHARACTERS; r++) {
                if (Static_Stats_Tables.captainChemistryOrder[team][r] == other) {
                    rankB = r;
                    break;
                }
            }
            if (rankA > rankB) {
                tmp = other;
                others[t] = others[j];
                others[j] = tmp;
            }
        }
    }
    for (j = 0; j < PLAYERS_PER_TEAM; j++) {
        if (others[j] == CHAR_ID_NONE) {
            break;
        }
        charClass = Static_Stats_Tables.characterStats[others[j] / CHAR_STATS_PER_ROW][others[j] % CHAR_STATS_PER_ROW].stats.CharacterClass;
        for (k = 0; k < LINEUP_CHOICES_PER_CLASS; k++) {
            position = classPreferredLineupSpots[1][charClass][k];
            for (m = 0; m < PLAYERS_PER_TEAM; m++) {
                if (positions[m] == position) {
                    break;
                }
            }
            if (m == PLAYERS_PER_TEAM) {
                for (s = 0; s < PLAYERS_PER_TEAM; s++) {
                    if (others[j] == cursorPositions.roster.rosterCharID[team][s] && positions[s] == FIELDING_POSITION_NONE) {
                        positions[s] = position;
                        goto placedOther;
                    }
                }
            }
        }
        if (k == LINEUP_CHOICES_PER_CLASS) {
            do {
                randomPosition = randRangeInclusive(FIELDING_POSITION_PITCHER, FIELDING_POSITION_RIGHT_FIELD);
                okOther = TRUE;
                for (m = 0; m < PLAYERS_PER_TEAM; m++) {
                    if (positions[m] == randomPosition) {
                        okOther = FALSE;
                        break;
                    }
                }
            } while (!okOther);
            for (t = 0; t < PLAYERS_PER_TEAM; t++) {
                if (others[j] == cursorPositions.roster.rosterCharID[team][t] && positions[t] == FIELDING_POSITION_NONE) {
                    positions[t] = randomPosition;
                    break;
                }
            }
        }
    placedOther:; // goto: leaves the lineup and slot loops. A helper for the spot does not match.
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        cursorPositions.roster.positionSwapMapping[team][i] = positions[i];
    }
}

void setDemoMatchSettings(void) {
    g_d_GameSettings.home_AwaySetting = randRangeInclusive(0, 1);
    inningSetting.inningCount = 3;
    inningSetting.aiDifficulty = aiDifficultyOptions[0];
}

void setPortOfEachPlayer(void) {
    g_d_GameSettings.PlayerPorts[0] = Static_Stats_Tables.playerNumberByPort[0];
    if (g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        if (g_d_GameSettings.PlayerPorts[0] == 0) {
            g_d_GameSettings.PlayerPorts[1] = 5;
        } else {
            g_d_GameSettings.PlayerPorts[1] = 4;
        }
    } else {
        g_d_GameSettings.PlayerPorts[1] = Static_Stats_Tables.playerNumberByPort[1];
    }
}

int zMenu_getIconFrame(s16 charID) {
    switch (charID) {
    case CHAR_ID_MARIO:
    case CHAR_ID_LUIGI:
        return 4;
    case CHAR_ID_PEACH:
    case CHAR_ID_DAISY:
    case CHAR_ID_WALUIGI:
    case CHAR_ID_BOO:
        return 1;
    case CHAR_ID_DIDDY:
    case CHAR_ID_TOADSWORTH:
    case CHAR_ID_MAGIKOOPA_BLUE:
    case CHAR_ID_MAGIKOOPA_RED:
    case CHAR_ID_MAGIKOOPA_GREEN:
    case CHAR_ID_MAGIKOOPA_YELLOW:
    case CHAR_ID_DIXIE:
    case CHAR_ID_SHYGUY_BLACK:
        return 2;
    case CHAR_ID_KOOPA_GREEN:
    case CHAR_ID_SHYGUY_RED:
    case CHAR_ID_TOAD_PURPLE:
    case CHAR_ID_GOOMBA:
    case CHAR_ID_SHYGUY_BLUE:
    case CHAR_ID_SHYGUY_YELLOW:
    case CHAR_ID_SHYGUY_GREEN:
    case CHAR_ID_DRYBONES_GRAY:
    case CHAR_ID_DRYBONES_BLUE:
        return 5;
    case CHAR_ID_YOSHI:
    case CHAR_ID_BABYMARIO:
    case CHAR_ID_BABYLUIGI:
    case CHAR_ID_TOAD_RED:
    case CHAR_ID_TOADETTE:
    case CHAR_ID_MONTY:
    case CHAR_ID_PARATROOPA_RED:
    case CHAR_ID_NOKI_BLUE:
    case CHAR_ID_NOKI_RED:
    case CHAR_ID_NOKI_GREEN:
    case CHAR_ID_TOAD_BLUE:
    case CHAR_ID_TOAD_YELLOW:
    case CHAR_ID_TOAD_GREEN:
    case CHAR_ID_PARAGOOMBA:
    case CHAR_ID_PARATROOPA_GREEN:
        return 3;
    default:
        return 0;
    }
}

// These numbers are one lower in the demos.
#define STAR_MOVE_EFFECT(id) ((id) - DEMO_VALUE(1, 0))

int translateStarSwing(int starSwing) {
    switch ((u8)starSwing) {
    case 0:
        return STAR_MOVE_EFFECT(0x84);
    case 1:
        return STAR_MOVE_EFFECT(0x86);
    case 2:
        return STAR_MOVE_EFFECT(0x90);
    case 3:
        return STAR_MOVE_EFFECT(0x92);
    case 4:
        return STAR_MOVE_EFFECT(0x98);
    case 5:
        return STAR_MOVE_EFFECT(0x9A);
    case 6:
        return STAR_MOVE_EFFECT(0x8C);
    case 7:
        return STAR_MOVE_EFFECT(0x8E);
    case 8:
        return STAR_MOVE_EFFECT(0x88);
    case 9:
        return STAR_MOVE_EFFECT(0x8A);
    case 10:
        return STAR_MOVE_EFFECT(0x94);
    case 11:
        return STAR_MOVE_EFFECT(0x96);
    case 12:
        return STAR_MOVE_EFFECT(0x9D);
    case 13:
        return STAR_MOVE_EFFECT(0x9E);
    case 14:
        return STAR_MOVE_EFFECT(0x9F);
    }
    return starSwing;
}

int translateStarPitch(int starPitch) {
    switch ((u8)starPitch) {
    case 0:
        return STAR_MOVE_EFFECT(0x85);
    case 1:
        return STAR_MOVE_EFFECT(0x87);
    case 2:
        return STAR_MOVE_EFFECT(0x91);
    case 3:
        return STAR_MOVE_EFFECT(0x93);
    case 4:
        return STAR_MOVE_EFFECT(0x99);
    case 5:
        return STAR_MOVE_EFFECT(0x9B);
    case 6:
        return STAR_MOVE_EFFECT(0x8D);
    case 7:
        return STAR_MOVE_EFFECT(0x8F);
    case 8:
        return STAR_MOVE_EFFECT(0x89);
    case 9:
        return STAR_MOVE_EFFECT(0x8B);
    case 10:
        return STAR_MOVE_EFFECT(0x95);
    case 11:
        return STAR_MOVE_EFFECT(0x97);
    case 12:
        return STAR_MOVE_EFFECT(0xA1);
    case 13:
        return STAR_MOVE_EFFECT(0xA0);
    case 14:
        return STAR_MOVE_EFFECT(0xA2);
    }
    return starPitch;
}

int translateStarPitchHitIndex(u8 starHitType) {
    switch (starHitType) {
    case 0:
        return 6;
    case 1:
        return 7;
    case 2:
        return 10;
    case 3:
        return 11;
    case 4:
        return 14;
    case 5:
        return 15;
    case 6:
        return 16;
    case 7:
        return 17;
    case 8:
        return 12;
    case 9:
        return 13;
    case 10:
        return 8;
    case 11:
        return 9;
    default:
        return -1;
    }
}
