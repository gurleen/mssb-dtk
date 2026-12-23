#ifndef __MENUS_CHARACTER_SELECT_CSS_GLOBALS_H_
#define __MENUS_CHARACTER_SELECT_CSS_GLOBALS_H_

#include "game/character_stats.h"
#include "main/team_management/roster_data.h"
#include "menus/character_select/css_work.h"

/* The team-select globals, defined here without extern. Every file that
 * includes this header must be built with -common on. Each gets its own
 * tentative definitions, and mwld keeps the first copy, character_select.c's.
 * The other copies still count toward the size mwld gives their object's
 * first common: cssWork (0x68) takes 0xC4C bytes because stadium_select.c
 * includes this header (docs/common_bss.md). Files that must not define them
 * declare what they use as extern. */

COMMON MenuCursors menuCursors;
COMMON u8 lbl_2_bss_F40C[4]; // unreferenced
COMMON CharacterStats savedInMemRoster[TEAMS_PER_GAME][PLAYERS_PER_TEAM]; // saved inMemRoster (css_restoreRosterStats)
COMMON LineUpInfo savedLineUpInfo[TEAMS_PER_GAME][PLAYERS_PER_TEAM];     // saved lineUpInfoStruct

#endif // !__MENUS_CHARACTER_SELECT_CSS_GLOBALS_H_
