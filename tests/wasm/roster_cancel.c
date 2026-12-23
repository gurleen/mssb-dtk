// Provide the shared state normally supplied by the DOL and other menu units.
#include "../../src/menus/character_select/character_select.c"

__typeof__(g_d_GameSettings) g_d_GameSettings;
__typeof__(Static_Stats_Tables) Static_Stats_Tables;
__typeof__(cursorPositions) cursorPositions;
__typeof__(gameSetUpStep) gameSetUpStep;
__typeof__(cssWork) cssWork;
__typeof__(capSelectState) capSelectState;
__typeof__(captainLoadFlags) captainLoadFlags;
__typeof__(menuFxVolumes) menuFxVolumes;
__typeof__(variantPairs) variantPairs;
__typeof__(g_MatchInfo) g_MatchInfo;
MenuControl scene;
MenuControl* menuControlVariables = &scene;
