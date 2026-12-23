#ifndef __MENUS_CHALLENGE_CHALLENGE_WORK_H_
#define __MENUS_CHALLENGE_CHALLENGE_WORK_H_

#include "mssbTypes.h"
#include "game/challenge/challenge_items.h"
#include "main/system/scene_task_list.h"
#include "static/menu_control.h"
#include "game/challenge/challenge_state.h"
#include "menus/challenge/challenge_common.h"
#include "menus/system/menu_work_buffer.h"

// Shared by the Challenge mode menu files: the task node and the menu group flags.

// Result of a match or minigame (MenuWorkBuffer.eventResult).
typedef enum ChallengeResult {
    CHALLENGE_RESULT_NONE = -1,
    CHALLENGE_RESULT_WIN = 0,
    CHALLENGE_RESULT_LOSS = 1,
    CHALLENGE_RESULT_DRAW = 2
} ChallengeResult;

// Which event ended and how (MenuWorkBuffer.resultKind).
typedef enum ChallengeResultKind {
    CHALLENGE_RESULT_KIND_MATCH_WIN = 0,
    CHALLENGE_RESULT_KIND_MATCH_LOSS = 1,
    CHALLENGE_RESULT_KIND_MATCH_DRAW = 2,
    CHALLENGE_RESULT_KIND_MINIGAME_WIN = 3,
    CHALLENGE_RESULT_KIND_MINIGAME_LOSS = 4,
    CHALLENGE_RESULT_KIND_MINIGAME_DRAW = 5,
    CHALLENGE_RESULT_KIND_BOWSERJR_WIN = 6,
    CHALLENGE_RESULT_KIND_BOWSERJR_LOSS = 7,
    CHALLENGE_RESULT_KIND_BOWSERJR_DRAW = 8,
    CHALLENGE_RESULT_KIND_TOY_FIELD_WIN = 9,
    CHALLENGE_RESULT_KIND_TOY_FIELD_LOSS = 10,
    CHALLENGE_RESULT_KIND_TOY_FIELD_DRAW = 11
} ChallengeResultKind;
#define CHALLENGE_RESULT_KIND_COUNT 12
#define CHALLENGE_BOWSER_JR_COUNTER_MAX 5 // bowserJrCounter runs from 0 to 5
#define CHARACTER_SIZE_CLASS_LARGEST 4 // ScoutFlagTable.sizeClass: 0 smallest to 4 largest
#define MINIGAME_OPPONENT_BIT(opponent) (1 << (opponent)) // one bit per minigame opponent

// MenuControl.sceneMode in Challenge mode: the event the game went to or returns from.
typedef enum ChallengeSceneMode {
    CHALLENGE_SCENE_NEW = 0,
    CHALLENGE_SCENE_CONTINUE = 1, // a loaded save file
    CHALLENGE_SCENE_MATCH = 3,
    CHALLENGE_SCENE_BOWSERJR = 4,
    CHALLENGE_SCENE_MINIGAME = 5,
    CHALLENGE_SCENE_TOY_FIELD = 6,
    CHALLENGE_SCENE_SAVE = 8,             // save select from the pause menu, then back to the map
    CHALLENGE_SCENE_SAVE_AND_QUIT = 9,    // also set when quitting to the main menu without saving
    CHALLENGE_SCENE_SAVE_AFTER_ENDING = 10
} ChallengeSceneMode;

// Which pages challenge_showPostGameGrowthTask shows (MenuWorkBuffer.growthKind).
typedef enum ChallengeGrowthKind {
    CHALLENGE_GROWTH_JOINED_AND_STARS = 0,
    CHALLENGE_GROWTH_STARS = 1,
    CHALLENGE_GROWTH_NONE = 2 // the player quit the event
} ChallengeGrowthKind;

// menuWork->bubbleKind[window]: the shape of a message window's bubble.
typedef enum MessageBubbleKind {
    MESSAGE_BUBBLE_ROUND = 0,
    MESSAGE_BUBBLE_CLOUD = 1,
    MESSAGE_BUBBLE_SPIKY = 2,
    MESSAGE_BUBBLE_SPIKY_BURST = 3, // spiky, with burst marks drawn around it
} MessageBubbleKind;

#define SHOW_GROUP(group) (largeMenuTable->flags[MENU_REQUEST_SHOW][group])
#define HIDE_GROUP(group) (largeMenuTable->flags[MENU_REQUEST_HIDE][group])
#define CHALLENGE_MAX_COINS 999 // coins are capped at 999; the coin counter shows three digits
#define CHALLENGE_HARDEST_DIFFICULTY 3 // the top of the four difficulties, 0 to 3
// One bit per minigame opponent, set when that opponent is beaten (five opponents).
#define CHALLENGE_ALL_MINIGAME_OPPONENTS 0x1F

// Menu groups of the Challenge map screen. GYQJ01 has one yes/no group fewer, so the numbers after it are one lower.
typedef enum ChallengeMapGroup {
    MAP_GROUP_WINDOW_0 = 2,
    MAP_GROUP_WINDOW_0_ARROW = 3,
    MAP_GROUP_WINDOW_0_PORTRAIT = 4,
    MAP_GROUP_WINDOW_0_BUBBLE_0 = 5,
    MAP_GROUP_WINDOW_0_BUBBLE_1 = 6,
    MAP_GROUP_WINDOW_0_BUBBLE_2 = 7,
    MAP_GROUP_WINDOW_1 = 8,
    MAP_GROUP_WINDOW_1_ARROW = 9,
    MAP_GROUP_WINDOW_1_BUBBLE_0 = 10,
    MAP_GROUP_WINDOW_1_BUBBLE_1 = 11,
    MAP_GROUP_WINDOW_1_BUBBLE_2 = 12,
    MAP_GROUP_HUD_PORTRAIT = 13,
    MAP_GROUP_CHOICES = 14,
    MAP_GROUP_PAUSE_MENU = 22,
    MAP_GROUP_YES_NO_0 = 36,
    MAP_GROUP_YES_NO_1 = US_JP(37, 36),
    MAP_GROUP_YES_NO_2 = US_JP(38, 37),
    MAP_GROUP_NEW_SUPERSTAR = US_JP(42, 41),
    MAP_GROUP_SHOP = US_JP(43, 42),
    MAP_GROUP_HUD_44 = US_JP(44, 43),
    MAP_GROUP_HUD_COINS = US_JP(45, 44),
    MAP_GROUP_HUD_HELD_ITEM = US_JP(46, 45),
    MAP_GROUP_PLAYER_GROWTH = US_JP(50, 49),
    MAP_GROUP_ITEM_HISTORY = US_JP(51, 50),
    MAP_GROUP_GROWTH_PAGE_ARROWS = US_JP(52, 51),
    MAP_GROUP_STAR_LIST = US_JP(53, 52),
    MAP_GROUP_NEW_STARS_NOTICE = US_JP(54, 53),
    MAP_GROUP_NEW_STAR_ITEM = US_JP(60, 59),
    MAP_GROUP_WINDOW_0_TEXT = US_JP(61, 60),
    MAP_GROUP_WINDOW_1_TEXT = US_JP(62, 61),
    MAP_GROUP_TEXT_CHOICE_CURSOR = US_JP(63, 62),
    MAP_GROUP_CALL_LAKITU_PROMPT = US_JP(64, 63) // shown with the map HUD
} ChallengeMapGroup;

// Menu groups of the ending screen (ChallengeState.isEndingScene is set). The message window groups are
// the same as on the map, except where these replace them.
typedef enum ChallengeEndingGroup {
    ENDING_GROUP_HARDEST_CLEAR_NOTICE = 1,
    ENDING_GROUP_FIRST_CLEAR_NOTICE = 2,
    ENDING_GROUP_CAPTAIN_UNLOCKED = 3,
    ENDING_GROUP_NEW_SUPERSTAR = 4,
    ENDING_GROUP_DIFFICULTY_UNLOCKED = 5,
    ENDING_GROUP_TEAM = 6,
    ENDING_GROUP_STAR_LIST = 7
} ChallengeEndingGroup;

// Menu groups of the opening screen (challenge_openingTask).
typedef enum ChallengeOpeningGroup {
    OPENING_GROUP_ANIM = 1,
    OPENING_GROUP_TEXT_0 = 4,
    OPENING_GROUP_TEXT_1 = 5
} ChallengeOpeningGroup;

// A scene task as the Challenge tasks use it: DrawingSceneStruct with its spare words named.
typedef enum ChallengeTimedPhase {
    TIMED_PHASE_START = 0,
    TIMED_PHASE_WAIT = 1,
    TIMED_PHASE_FINISH = 2,
} ChallengeTimedPhase;

typedef enum ChallengePromptPhase {
    PROMPT_PHASE_SETUP = 0,
    PROMPT_PHASE_OPEN_WAIT = 1,
    PROMPT_PHASE_INPUT = 2,
    PROMPT_PHASE_CLOSE = 3,
    PROMPT_PHASE_FINISH = 4,
} ChallengePromptPhase;

// Phases of a notice that waits for a button press to close, not a question with an answer.
typedef enum ChallengeDialogPhase {
    DIALOG_PHASE_SETUP = 0,
    DIALOG_PHASE_OPEN_WAIT = 1,
    DIALOG_PHASE_INPUT = 2,
    DIALOG_PHASE_CLOSE = 3,
    DIALOG_PHASE_FINISH = 4,
} ChallengeDialogPhase;

typedef struct ChallengeTask {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ struct ChallengeTask *prev;
    /* 0x08 */ struct ChallengeTask *next;
    /* 0x0C */ struct ChallengeTask *parent;
    /* 0x10 */ s16 childResult; // 0 while a child task runs, then the value the child left
    /* 0x12 */ u16 priority;
    /* 0x14 */ s16 timer;
    /* 0x16 */ s16 arg;
    /* 0x18 */ s16 bubbleStart[2]; // menuMessage_showBubblesTask: windows whose bubble starts
    /* 0x1C */ u8 _1C[0x28 - 0x1C];
    /* 0x28 */ s8 phase;
} ChallengeTask;

extern ChallengeState *challengeState; // &g_Challenge
extern MenuControl *menuControlPtr;    // &g_MenuControl

#endif // !__MENUS_CHALLENGE_CHALLENGE_WORK_H_
