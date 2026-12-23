#ifndef __FRONTEND_MB_SUBFUNC_H_
#define __FRONTEND_MB_SUBFUNC_H_

#include "mssbTypes.h"
#include "main/frontend/css_variants.h"

struct AudioGroupRequest;

/* ---- cursorPositions (0x803C6724, 0x5C bytes) ------------------------------
 * Two per-port cursor bytes, then the drafted rosters. */
typedef struct {
    /* 0x00 */ E(s8, CHAR_ID) rosterCharID[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    /* 0x12 */ union {
        u8 positionSwapMapping[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
        E(s8, FIELDING_POSITION) signedPositionSwapMapping[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    };
    /* 0x24 */ u8 chemWCaptain[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    /* 0x36 */ u8 unused[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    /* 0x48 */ u8 rosterSpotFilledInd[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
} structCharSelect; // size: 0x5A

typedef struct {
    /* 0x00 */ u8 cursor[2];
    /* 0x02 */ structCharSelect roster;   // rosterCharID[p][0] (0x803C6726 / 0x803C672F) is player p's captain
} CursorPositions_s; // size: 0x5C

extern CursorPositions_s cursorPositions;

/* Captain icons occupy indices 0 to 11. Regular moves start at 1. */
static inline int regularStarIconIndex(u8 move) {
    return (move + 11) & 0xFF;
}

int translateStarPitchHitIndex(u8 starHitType);
int translateStarPitch(int starPitch);
int translateStarSwing(int starSwing);
int zMenu_getIconFrame(s16 charID);
void setPortOfEachPlayer(void);
void setDemoMatchSettings(void);
void assignFieldingPositions(u8 team);
void assignBattingOrder(u8 team);
void buildHighChemTeammates(u8 team);
void calcStartingChemStars(u8 arg0);
void selectRandomStadium(void);
u8 teamClassTypeLogos(int team, int captain);
u8 teamCompositionLogos(int team, int captain);
void teamLogoDetermination(int team);
s16 getCharacterVariant(s16 charID, s8 col);
u8 setVariantsSelected(u8 port, u8 charID, u8 flag);
void sortCharactersByCaptainChemistry(u8 team);
void draftRandomDemoTeam(u8 team);
void pickRandomDemoCaptains(void);
BOOL fadeInStream(u32 frames, u8 target);
BOOL fadeOutStream(u32 frames, u8 target);
void stopMenuStream(u8 index);
void playStream(u8 streamId);
void setupChallengeTeams(void);
BOOL loadTestTextFile(void);
void setCaptainLocInRoster(void);
int findCharacterID(int charID);
void pushTitleSoundGroup(struct AudioGroupRequest* request);
extern E(s16, CHAR_ID) variantPairs[CSS_VARIANT_GROUPS][CSS_VARIANTS_PER_GROUP];
extern E(s8, CHAR_ID) recruitVariantGroups[10][5];
extern u16 characterSelectedSounds[]; // [NUM_BASE_CHARACTERS + 1], the last row is the Birdo alt voice
extern u16 challengeSoundIDs[69];

#if VERSION >= VERSION_EU
// Whether the reset code said that the boot screens can be skipped.
extern u8 healthWarningShown;
extern u8 healthWarningShown; // in boot_scenes.c
s32 isHealthWarningShown(void);
void setHealthWarningShown(s32 shown);
#endif

// Small state of loadTestTextFile and of the character select screens.
typedef struct {
    /*0x0*/ u16 loadTestTextStep;
    /*0x2*/ u8 randomFillMode;
    /*0x3*/ u8 prevRandomFillMode;
    /*0x4*/ u8 startMatchConfirmPort;
    /*0x5*/ u8 _5[3];
} MbSubfuncWork; // size: 0x8

extern MbSubfuncWork mbSubfuncWork;
#ifdef __MWERKS__
#define AI_DIFFICULTY_OPTION_COUNT 3
#else
#define AI_DIFFICULTY_OPTION_COUNT 4 // the last one is 0
#endif
extern u8 aiDifficultyOptions[AI_DIFFICULTY_OPTION_COUNT];
extern u8 mainCharArray[]; // [NUM_BASE_CHARACTERS + 1]
extern u8 captainIDOrderedOnCapSS[]; // [NUM_CAPTAINS]
extern u8 captainIDMappings[]; // [NUM_CAPTAINS]
extern E(u8, CHAR_ID) marioOpponentCharIDs[10];

#endif // !__FRONTEND_MB_SUBFUNC_H_
