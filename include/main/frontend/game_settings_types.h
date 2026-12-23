#ifndef __MAIN_FRONTEND_GAME_SETTINGS_TYPES_H_
#define __MAIN_FRONTEND_GAME_SETTINGS_TYPES_H_

// The settings of the next game: GameInitVariables (g_d_GameSettings) and InningSettings.

#include "mssbTypes.h"
#include "game/challenge/challenge_items.h"
#include "main/system/rel_loader.h"

typedef enum _P2_CPU_CODE {
    /* 0 */ P2_CPU_CODE_1_PLAYER_GAME,   // team 1 (P2 side) is the CPU
    /* 1 */ P2_CPU_CODE_2_PLAYER_GAME,   // both sides human
    /* 2 */ P2_CPU_CODE_CPU_VS_CPU,      // both teams AI; transitions auto-advance like the demo
    /* 3 */ P2_CPU_CODE_CPU_VS_1_PLAYER, // team 0 (P1 side) is the CPU, the human plays team 1
} P2_CPU_CODE;

typedef struct _GameInitVariables {
    /*0x00*/ u32 loadingTipsShown; // bit i: loading tip i has been shown
    /*0x04*/ u16 FrameCountWhileNotAtMainMenu;
    /*0x06*/ E(u8, ACTIVE_REL) activeRel;
    /*0x07*/ E(u8, GAME_TYPE) GameModeSelected;
    /*0x08*/ bool exhibitionMatchInd;
    /*0x09*/ E(u8, STADIUM_ID) StadiumID;
    /*0x0A*/ u8 miniGameStadiumIndicator;
    /*0x0B*/ u8 _0B;
    /*0x0C*/ u8 challengeCaptains[2]; // the player's and the opponent's. Only challenge_fillTestMatchStats sets them; otherwise 0 and 1
    /*0x0E*/ u8 home_AwaySetting;   // "bats first" setting (0x800E870A)
    /*0x0F*/ u8 _0F;
    /*0x10*/ E(u8, P2_CPU_CODE) p2_CPU_match_code;
    /*0x11*/ bool minigamesEnabled;
    /*0x12*/ u8 minigameUnlockLevel; // 0 none, 1 Star Dash, 2 also the Grand Prix
    /*0x13*/ u8 quitFromPause;
    /*0x14*/ u8 minigameUnlockedDifficulty[6]; // [MINI_GAME_ID - 1]: the highest difficulty open
    /*0x1A*/ u8 characterUnlocked[6]; // indexed like unlockableCharacter_noDupeNoGapCharID
    /*0x20*/ s16 minigameResults[4][2]; // [player slot]: points, then rank
    /*0x30*/ s16 challengeMinigame_baseCoinsEarned;
    /*0x32*/ s8 bJMatchRelated;
    /*0x33*/ u8 minigameID;
    /*0x34*/ u8 humanTeamNumber;
    /*0x35*/ u8 humanMinigameSlot;
    /*0x36*/ u8 humanMinigameCharID;
    /*0x37*/ u8 challengeDifficulty; // unsure
    /*0x38*/ u8 minigameResultRank; // 1 won, 0 a draw or no win, else the rank
    /*0x39*/ u8 bJMatchInd;
    /*0x3A*/ u8 minigameDifficulty;
    /*0x3B*/ u8 someChallengeModeFlag;
    /*0x3C*/ E(s8, BOOL) challengeShopItemActive[CHALLENGE_SHOP_ITEM_COUNT];
    /*0x50*/ u8 PlayerPorts[2];
    /*0x52*/ u8 _52;
    /*0x53*/ u8 _53;
    /*0x54*/ u8 stadiumLightsRow; // StadiumID, plus 7 for minigames
    /*0x55*/ u8 matchUnloaded; // the match has been torn down
    /*0x56*/ u8 _56;
    /*0x57*/ u8 _57;
} GameInitVariables; // size: 0x58

// The object immediately after g_d_GameSettings, .data:0x800E8754 size:0x28.
// Offsets are anchored on memory, from the old Ghidra export's recorded
// addresses (see ProjectRio-ASM docs/rename_map.md): 0x800E8758 -> +0x04,
// 0x800E8759 -> +0x05.
typedef struct _GameControlOptions {
    /*0x000*/ bool autoBatting;
    /*0x001*/ bool autoPitching;
    /*0x002*/ bool autoRunning;
    /*0x003*/ bool autoFielding;
    /*0x004*/ bool dropSpot;
    /*0x005*/ bool _5;
    /*0x006*/ bool easyBatting;
} GameControlOptions; // size: 0x7

typedef struct _InningSettings {
    /*0x00*/ u8 inningCount;
    u8 _pad_1[0x2];
    /*0x03*/ u8 aiDifficulty;
    /*0x04*/ u8 starSkillsSetting;
    /*0x05*/ u8 runsNeededForMercy;
    u8 _pad_6[0x1];
    /*0x07*/ GameControlOptions controlOptions[4];
    u8 _pad_23[0x5];
} InningSettings; // size: 0x28

// The control options of a team's player.
#if VERSION >= VERSION_JP // the demos store the options by controller port too, but read them by team
#define TEAM_CONTROL_OPTIONS(team) inningSetting.controlOptions[g_GameLogic.teamPort[team]]
#else
#define TEAM_CONTROL_OPTIONS(team) inningSetting.controlOptions[team]
#endif

#endif // !__MAIN_FRONTEND_GAME_SETTINGS_TYPES_H_
