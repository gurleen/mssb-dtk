#include "game/stats/stat_lookups.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/fielding/fielder_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"


// .text:0x0006D658 size:0x7C mapped:0x806AC6EC
int calculateChemistry(int team, E(int, CHAR_ID) charIdA, E(int, CHAR_ID) charIdB) {
    CharacterStats* stats = (CharacterStats*)Static_Stats_Tables.characterStats;
    int chem = stats[charIdA].chemistryByCharacter[charIdB];

    if (g_d_GameSettings.exhibitionMatchInd == 0 && g_d_GameSettings.humanTeamNumber == team &&
        g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_BUDDY_EMBLEM] != 0) {
        chem += (int)shopItemStatBoosts[10];
    }
    if (chem > 100) {
        chem = 100;
    }
    return chem;
}

// .text:0x0006D604 size:0x54 mapped:0x806AC698
BOOL checkFieldingStat(int team, int rosterID, E(int, FIELDING_ABILITY) ability) {
    if (g_d_GameSettings.minigamesEnabled) {
        team = 0;
    }
#ifndef __MWERKS__
    // BUG: in practice, roster locations up to 45 read the first Challenge save here. Without one it is all 0.
    if (team * PLAYERS_PER_TEAM + rosterID >= TEAMS_PER_GAME * PLAYERS_PER_TEAM) {
        return FALSE;
    }
#endif
    if ((1 << ability) & inMemRoster[team][rosterID].stats.FieldingStats) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x0006D564 size:0xA0 mapped:0x806AC5F8
int getAdjustedPitcherStamina(int team, int rosterID, int amount) {
#if VERSION < VERSION_JP // in the demos stamina never goes down
    if (amount < 0) {
        amount = 0;
    }
#endif
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME ||
        g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        if (amount < 0 && PitcherStats_P1_P2[team][rosterID].stamina < -amount) {
            PitcherStats_P1_P2[team][rosterID].stamina = 0;
        } else {
            PitcherStats_P1_P2[team][rosterID].stamina += amount;
        }
    }
    return PitcherStats_P1_P2[team][rosterID].stamina;
}
