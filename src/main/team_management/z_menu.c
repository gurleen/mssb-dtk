#define SQRT2_LINKAGE extern // this file's data starts with dolsqrtf2's constants
#include "main/team_management/z_menu.h"
#include "game/math/vec_math.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_state.h"
#include "game/challenge/challenge_state.h"
#include "main/text/text.h"
#include "main/ui/ui_records.h"
#include "main/team_management/team_management_screens.h"
#include "main/frontend/mb_subfunc.h"

// The rows of teamManagementInGameUIRecords (menu_layouts.c), used by the in-game pages.
enum {
    REC_INGAME_MAIN_PAGE = 281,          // parent of the main page; plays forward on load
    REC_INGAME_CHAR_PORTRAIT = 291,      // frame: the character ID
    REC_INGAME_PUSH_PULL_NEUTRAL = 283,  // the centre push/pull icon; the other two are 284 and 285
    REC_INGAME_HIT_LEVEL = 286,          // the high/low icons: level, high, low
    REC_INGAME_HIT_HIGH = 287,
    REC_INGAME_HIT_LOW = 288,
    REC_INGAME_STAR_PAGE = 303,          // parent of the star moves page
    REC_INGAME_STAR_SWING_ICON = DEMO_VALUE(306, 305), // elementIndex: the swing star
    REC_INGAME_STAR_PITCH_ICON = DEMO_VALUE(307, 306), // elementIndex: the pitch star
};

// The rows of teamManagementUIRecords (menu_layouts.c). portRecord adds the port, so port 1 uses the next row.
enum {
    REC_TEAM_MAIN_PAGE = 0x19C,          // parent of the main page; plays forward on load
    REC_TEAM_STAR_PAGE = 0x1C8,          // parent of the star moves page
    REC_TEAM_CHAR_PORTRAIT = 0x1B0,      // frame: the character ID
    REC_TEAM_PUSH_PULL_NEUTRAL = 0x1A0,  // the centre push/pull icon; the other two are 0x1A2 and 0x1A4
    REC_TEAM_HIT_LEVEL = 0x1A6,          // the high/low icons: level, high, low
    REC_TEAM_HIT_HIGH = 0x1A8,
    REC_TEAM_HIT_LOW = 0x1AA,
    REC_TEAM_STAR_SWING_ICON = DEMO_VALUE(0x1CE, 0x1CC), // elementIndex: the swing star
    REC_TEAM_STAR_PITCH_ICON = DEMO_VALUE(0x1D0, 0x1CE), // elementIndex: the pitch star
};

void zMenuLoadStarMovesPageInGame(MenuScene* scene) {
    u8* loadedFlags;
    u8 pw;
    E(s32, CHAR_ID) charID;
    int swing;
    int pitch;
    E(u8, CAPTAIN_STAR_TYPE) star;
    s32 swingIcon;
    s32 pitchIcon;
    s32 starIndex;
    s8 group;
    s8 member;
    s32 slot;

    loadedFlags = g_TeamManagement.zMenuPageLoaded;
    if (loadedFlags[g_TeamManagement.playerWhoPaused] != 0) {
        return;
    }

    UI_RECORD(scene, 302)->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, 302)->playMode = UI_PLAY_STOP;
    UI_RECORD(scene, REC_INGAME_MAIN_PAGE)->playMode = UI_PLAY_BACKWARD;
    UI_RECORD(scene, 289)->playMode = UI_PLAY_BACKWARD;
    pw = g_TeamManagement.playerWhoPaused;
    slot = g_TeamManagement.teamManagement_cursorPos[pw] - 1;
    charID = inMemRoster[pw][slot].stats.CharID;
    group = charID / CHAR_STATS_PER_ROW;
    member = charID % CHAR_STATS_PER_ROW;
    star = Static_Stats_Tables.characterStats[group][member].stats.CaptainStarHitPitch;
#if VERSION < VERSION_JP // the demos also show the character's portrait on this page
    UI_RECORD(scene, 304)->frame = 0;
    UI_RECORD(scene, 308)->frame = UI_FRAME(charID);
#endif
    if (star == CAPTAIN_STAR_TYPE_NONE) {
        swing = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarSwing);
        pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarPitch);
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        swing = (star - 1) & 0xFF;
        pitch = swing;
    } else {
        starIndex = translateStarPitchHitIndex(star - 1);
        if ((s8)starIndex != -1 && g_Challenge.itemOwned[(s8)starIndex] == 0) {
            swing = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarSwing);
            pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarPitch);
        } else {
            swing = (star - 1) & 0xFF;
            pitch = ((u8)star - 1) & 0xFF;
        }
    }
    swingIcon = translateStarSwing(swing);
    pitchIcon = translateStarPitch(pitch);
    UI_RECORD(scene, REC_INGAME_STAR_SWING_ICON)->elementIndex = swingIcon;
    UI_RECORD(scene, REC_INGAME_STAR_SWING_ICON)->frame = 0;
    UI_RECORD(scene, REC_INGAME_STAR_SWING_ICON)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, REC_INGAME_STAR_PITCH_ICON)->elementIndex = pitchIcon;
    UI_RECORD(scene, REC_INGAME_STAR_PITCH_ICON)->frame = 0;
    UI_RECORD(scene, REC_INGAME_STAR_PITCH_ICON)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, DEMO_VALUE(309, 307))->flags |= UI_FLAG_VISIBLE;
    UI_RECORD(scene, DEMO_VALUE(309, 307))->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, REC_INGAME_STAR_PAGE)->playMode = UI_PLAY_FORWARD;
#if VERSION < VERSION_JP // the demos have one more record on this page
    UI_RECORD(scene, 304)->playMode = UI_PLAY_FORWARD;
#endif
    loadedFlags[g_TeamManagement.playerWhoPaused] = TRUE;
}

static inline UIRecord* portRecord(MenuScene* scene, s32 port, s32 index) {
    return (UIRecord*)graphicsRelatedArray[index + scene->firstHandle + port].object;
}

void zMenuLoadMainPageInGame(MenuScene* scene) {
    u8* loadedFlags;
    u8 pw;
    E(s32, CHAR_ID) charID;
    u32 abilities;
    u8 pushPull;
    u8 highLow;
    E(u8, BATTING_HAND) stance;
    s32 slot;

    loadedFlags = g_TeamManagement.zMenuPageLoaded;
    pw = g_TeamManagement.playerWhoPaused;
    if (loadedFlags[pw] != 0) {
        return;
    }

    slot = g_TeamManagement.teamManagement_cursorPos[pw] - 1;
    charID = inMemRoster[pw][slot].stats.CharID;
    abilities = inMemRoster[pw][slot].stats.FieldingStats;
    pushPull = inMemRoster[pw][slot].stats.HitTrajectoryPushPull;
    highLow = inMemRoster[pw][slot].stats.HitTrajectoryHighLow;
    stance = inMemRoster[pw][slot].stats.BattingStance;
    UI_RECORD(scene, REC_INGAME_CHAR_PORTRAIT)->frame = UI_FRAME(charID);
    UI_RECORD(scene, 292)->frame = UI_FRAME(zMenu_getIconFrame(charID));
    UI_RECORD(scene, 301)->frame = UI_FRAME(charID);
    zMenu_setAbilityIcons(scene, g_TeamManagement.playerWhoPaused, abilities);
    UI_RECORD(scene, 295)->frame = 0;
    UI_RECORD(scene, 296)->frame = UI_FRAME(1);
    UI_RECORD(scene, 297)->frame = UI_FRAME(2);
    UI_RECORD(scene, 298)->frame = UI_FRAME(3);
    UI_RECORD(scene, 299)->frame = UI_FRAME(4);
    UI_RECORD(scene, 300)->frame = UI_FRAME(5);
    UI_RECORD(scene, REC_INGAME_PUSH_PULL_NEUTRAL)->frame = 0;
    UI_RECORD(scene, 284)->frame = 0;
    UI_RECORD(scene, 285)->frame = 0;
    UI_RECORD(scene, REC_INGAME_HIT_LEVEL)->frame = 0;
    UI_RECORD(scene, REC_INGAME_HIT_HIGH)->frame = 0;
    UI_RECORD(scene, REC_INGAME_HIT_LOW)->frame = 0;
    switch (pushPull) {
    case TRAJ_PUSH_PULL_NEUTRAL:
        UI_RECORD(scene, REC_INGAME_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, 284)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, 285)->playMode = UI_PLAY_STOP;
        break;
    case TRAJ_PUSH_PULL_PULL:
        if (stance == BATTING_HAND_RIGHT) {
            UI_RECORD(scene, REC_INGAME_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 284)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 285)->playMode = UI_PLAY_STOP;
        } else {
            UI_RECORD(scene, REC_INGAME_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 284)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 285)->playMode = UI_PLAY_FORWARD;
        }
        break;
    case TRAJ_PUSH_PULL_PUSH:
        if (stance == BATTING_HAND_RIGHT) {
            UI_RECORD(scene, REC_INGAME_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 284)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 285)->playMode = UI_PLAY_FORWARD;
        } else {
            UI_RECORD(scene, REC_INGAME_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            UI_RECORD(scene, 284)->playMode = UI_PLAY_FORWARD;
            UI_RECORD(scene, 285)->playMode = UI_PLAY_STOP;
        }
        break;
    }
    switch (highLow) {
    case TRAJ_HIGH_LOW_LEVEL:
        UI_RECORD(scene, REC_INGAME_HIT_LEVEL)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, REC_INGAME_HIT_HIGH)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_INGAME_HIT_LOW)->playMode = UI_PLAY_STOP;
        break;
    case TRAJ_HIGH_LOW_HIGH:
        UI_RECORD(scene, REC_INGAME_HIT_LEVEL)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_INGAME_HIT_HIGH)->playMode = UI_PLAY_FORWARD;
        UI_RECORD(scene, REC_INGAME_HIT_LOW)->playMode = UI_PLAY_STOP;
        break;
    case TRAJ_HIGH_LOW_LOW:
        UI_RECORD(scene, REC_INGAME_HIT_LEVEL)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_INGAME_HIT_HIGH)->playMode = UI_PLAY_STOP;
        UI_RECORD(scene, REC_INGAME_HIT_LOW)->playMode = UI_PLAY_FORWARD;
        break;
    }
    UI_RECORD(scene, 302)->flags |= UI_FLAG_VISIBLE;
    UI_RECORD(scene, 302)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, REC_INGAME_MAIN_PAGE)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos do not restart this animation
    UI_RECORD(scene, 289)->frame = 0;
#endif
    UI_RECORD(scene, 289)->playMode = UI_PLAY_FORWARD;
    UI_RECORD(scene, DEMO_VALUE(309, 307))->flags &= ~UI_FLAG_VISIBLE;
    UI_RECORD(scene, DEMO_VALUE(309, 307))->playMode = UI_PLAY_STOP;
    UI_RECORD(scene, REC_INGAME_STAR_PAGE)->playMode = UI_PLAY_BACKWARD;
#if VERSION < VERSION_JP // the demos have one more record on this page
    UI_RECORD(scene, 304)->playMode = UI_PLAY_BACKWARD;
#endif
    loadedFlags[g_TeamManagement.playerWhoPaused] = TRUE;
}

void zMenuLoadStarMovesPage(MenuScene* scene, u8 port) {
    E(s32, CHAR_ID) charID;
    int swing;
    int pitch;
    E(u8, CAPTAIN_STAR_TYPE) star;
    s32 swingIcon;
    s32 pitchIcon;
    s32 starIndex;
    s8 group;
    s8 member;
    s32 slot;

    if (g_TeamManagement.zMenuPageLoaded[port] != 0) {
        return;
    }

    portRecord(scene, port, 0x1C6)->flags &= ~UI_FLAG_VISIBLE;
    portRecord(scene, port, 0x1C6)->playMode = UI_PLAY_STOP;
    portRecord(scene, port, REC_TEAM_MAIN_PAGE)->playMode = UI_PLAY_BACKWARD;
    portRecord(scene, port, 0x1AC)->playMode = UI_PLAY_BACKWARD;
    slot = g_TeamManagement.teamManagement_cursorPos[port] - 1;
    charID = inMemRoster[port][slot].stats.CharID;
    group = charID / CHAR_STATS_PER_ROW;
    member = charID % CHAR_STATS_PER_ROW;
    star = Static_Stats_Tables.characterStats[group][member].stats.CaptainStarHitPitch;
#if VERSION < VERSION_JP // the demos also show the character's portrait on this page
    portRecord(scene, port, 0x1CA)->frame = 0;
    portRecord(scene, port, 0x1D2)->frame = UI_FRAME(charID);
#endif
    if (star == CAPTAIN_STAR_TYPE_NONE) {
        swing = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarSwing);
        pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarPitch);
    } else if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        swing = (star - 1) & 0xFF;
        pitch = swing;
    } else {
        starIndex = translateStarPitchHitIndex(star - 1);
        if ((s8)starIndex != -1 && g_Challenge.itemOwned[(s8)starIndex] == 0) {
            swing = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarSwing);
            pitch = regularStarIconIndex(Static_Stats_Tables.characterStats[group][member].stats.NonCaptainStarPitch);
        } else {
            swing = (star - 1) & 0xFF;
            pitch = ((u8)star - 1) & 0xFF;
        }
    }
    swingIcon = translateStarSwing(swing);
    pitchIcon = translateStarPitch(pitch);
    portRecord(scene, port, REC_TEAM_STAR_SWING_ICON)->elementIndex = swingIcon;
    portRecord(scene, port, REC_TEAM_STAR_SWING_ICON)->frame = 0;
    portRecord(scene, port, REC_TEAM_STAR_SWING_ICON)->playMode = UI_PLAY_FORWARD;
    portRecord(scene, port, REC_TEAM_STAR_PITCH_ICON)->elementIndex = pitchIcon;
    portRecord(scene, port, REC_TEAM_STAR_PITCH_ICON)->frame = 0;
    portRecord(scene, port, REC_TEAM_STAR_PITCH_ICON)->playMode = UI_PLAY_FORWARD;
    portRecord(scene, port, DEMO_VALUE(0x1D4, 0x1D0))->flags |= UI_FLAG_VISIBLE;
    portRecord(scene, port, DEMO_VALUE(0x1D4, 0x1D0))->playMode = UI_PLAY_FORWARD;
    portRecord(scene, port, REC_TEAM_STAR_PAGE)->playMode = UI_PLAY_FORWARD;
#if VERSION < VERSION_JP // the demos have one more record on this page
    portRecord(scene, port, 0x1CA)->playMode = UI_PLAY_FORWARD;
#endif
    g_TeamManagement.zMenuPageLoaded[port] = TRUE;
}

void zMenuLoadMainPage(MenuScene* scene, u8 port) {
    E(s32, CHAR_ID) charID;
    u8 pushPull;
    u8 highLow;
    u32 abilities;
    E(u8, BATTING_HAND) stance;
    s32 slot;
    s32 iconFrame;

    if (g_TeamManagement.zMenuPageLoaded[port] != 0) {
        return;
    }

    slot = g_TeamManagement.teamManagement_cursorPos[port] - 1;
    charID = inMemRoster[port][slot].stats.CharID;
    abilities = inMemRoster[port][slot].stats.FieldingStats;
    pushPull = inMemRoster[port][slot].stats.HitTrajectoryPushPull;
    highLow = inMemRoster[port][slot].stats.HitTrajectoryHighLow;
    stance = inMemRoster[port][slot].stats.BattingStance;
#if VERSION < VERSION_JP // the demos start this animation again
    portRecord(scene, port, 0x19A)->frame = 0;
#endif
    portRecord(scene, port, 0x19A)->playMode = UI_PLAY_FORWARD;
    portRecord(scene, port, REC_TEAM_CHAR_PORTRAIT)->frame = UI_FRAME(charID);
    iconFrame = zMenu_getIconFrame(charID);
    portRecord(scene, port, 0x1B2)->frame = UI_FRAME(iconFrame);
    portRecord(scene, port, 0x1AC)->frame = 0;
    portRecord(scene, port, 0x1C4)->frame = UI_FRAME(charID);
    zMenu_setAbilityIcons(scene, port, abilities);
    portRecord(scene, port, 0x1B8)->frame = 0;
    portRecord(scene, port, 0x1BA)->frame = UI_FRAME(1);
    portRecord(scene, port, 0x1BC)->frame = UI_FRAME(2);
    portRecord(scene, port, 0x1BE)->frame = UI_FRAME(3);
    portRecord(scene, port, 0x1C0)->frame = UI_FRAME(4);
    portRecord(scene, port, 0x1C2)->frame = UI_FRAME(5);
    portRecord(scene, port, REC_TEAM_PUSH_PULL_NEUTRAL)->frame = 0;
    portRecord(scene, port, 0x1A2)->frame = 0;
    portRecord(scene, port, 0x1A4)->frame = 0;
    portRecord(scene, port, REC_TEAM_HIT_LEVEL)->frame = 0;
    portRecord(scene, port, REC_TEAM_HIT_HIGH)->frame = 0;
    portRecord(scene, port, REC_TEAM_HIT_LOW)->frame = 0;
    switch (pushPull) {
    case TRAJ_PUSH_PULL_NEUTRAL:
        portRecord(scene, port, REC_TEAM_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_FORWARD;
        portRecord(scene, port, 0x1A2)->playMode = UI_PLAY_STOP;
        portRecord(scene, port, 0x1A4)->playMode = UI_PLAY_STOP;
        break;
    case TRAJ_PUSH_PULL_PULL:
        if (stance == BATTING_HAND_RIGHT) {
            portRecord(scene, port, REC_TEAM_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            portRecord(scene, port, 0x1A2)->playMode = UI_PLAY_FORWARD;
            portRecord(scene, port, 0x1A4)->playMode = UI_PLAY_STOP;
        } else {
            portRecord(scene, port, REC_TEAM_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            portRecord(scene, port, 0x1A2)->playMode = UI_PLAY_STOP;
            portRecord(scene, port, 0x1A4)->playMode = UI_PLAY_FORWARD;
        }
        break;
    case TRAJ_PUSH_PULL_PUSH:
        if (stance == BATTING_HAND_RIGHT) {
            portRecord(scene, port, REC_TEAM_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            portRecord(scene, port, 0x1A2)->playMode = UI_PLAY_STOP;
            portRecord(scene, port, 0x1A4)->playMode = UI_PLAY_FORWARD;
        } else {
            portRecord(scene, port, REC_TEAM_PUSH_PULL_NEUTRAL)->playMode = UI_PLAY_STOP;
            portRecord(scene, port, 0x1A2)->playMode = UI_PLAY_FORWARD;
            portRecord(scene, port, 0x1A4)->playMode = UI_PLAY_STOP;
        }
        break;
    }
    switch (highLow) {
    case TRAJ_HIGH_LOW_LEVEL:
        portRecord(scene, port, REC_TEAM_HIT_LEVEL)->playMode = UI_PLAY_FORWARD;
        portRecord(scene, port, REC_TEAM_HIT_HIGH)->playMode = UI_PLAY_STOP;
        portRecord(scene, port, REC_TEAM_HIT_LOW)->playMode = UI_PLAY_STOP;
        break;
    case TRAJ_HIGH_LOW_HIGH:
        portRecord(scene, port, REC_TEAM_HIT_LEVEL)->playMode = UI_PLAY_STOP;
        portRecord(scene, port, REC_TEAM_HIT_HIGH)->playMode = UI_PLAY_FORWARD;
        portRecord(scene, port, REC_TEAM_HIT_LOW)->playMode = UI_PLAY_STOP;
        break;
    case TRAJ_HIGH_LOW_LOW:
        portRecord(scene, port, REC_TEAM_HIT_LEVEL)->playMode = UI_PLAY_STOP;
        portRecord(scene, port, REC_TEAM_HIT_HIGH)->playMode = UI_PLAY_STOP;
        portRecord(scene, port, REC_TEAM_HIT_LOW)->playMode = UI_PLAY_FORWARD;
        break;
    }
    portRecord(scene, port, 0x1C6)->flags |= UI_FLAG_VISIBLE;
    portRecord(scene, port, 0x1C6)->playMode = UI_PLAY_FORWARD;
    portRecord(scene, port, REC_TEAM_MAIN_PAGE)->playMode = UI_PLAY_FORWARD;
#if VERSION >= VERSION_JP // the demos do not restart this animation
    portRecord(scene, port, 0x1AC)->frame = 0;
#endif
    portRecord(scene, port, 0x1AC)->playMode = UI_PLAY_FORWARD;
    portRecord(scene, port, DEMO_VALUE(0x1D4, 0x1D0))->flags &= ~UI_FLAG_VISIBLE;
    portRecord(scene, port, DEMO_VALUE(0x1D4, 0x1D0))->playMode = UI_PLAY_STOP;
    portRecord(scene, port, REC_TEAM_STAR_PAGE)->playMode = UI_PLAY_BACKWARD;
#if VERSION < VERSION_JP // the demos have one more record on this page
    portRecord(scene, port, 0x1CA)->playMode = UI_PLAY_BACKWARD;
#endif
    g_TeamManagement.zMenuPageLoaded[port] = TRUE;
}
