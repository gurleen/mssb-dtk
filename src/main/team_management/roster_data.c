#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "game/math/vec_math.h"
#include "main/team_management/roster_data.h"

COMMON LineUpInfo lineUpInfoStruct[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
COMMON CharacterStats inMemRoster[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
LineUpInfoUnsignedSlot lbl_80353B98[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
StatsScreenScoresStruct StatsScreenScores;
StatisticsBatter BatterStats_P1_P2[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
StatisticsPitcher PitcherStats_P1_P2[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
PlateAppearanceRecord plateAppearanceLog[TEAMS_PER_GAME][100];
PlayerAppearance playerAppearances[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
Static_MSSB_Data Static_Stats_Tables;
