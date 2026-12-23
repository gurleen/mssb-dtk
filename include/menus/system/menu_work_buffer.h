#ifndef __MENUS_SYSTEM_MENU_WORK_BUFFER_H_
#define __MENUS_SYSTEM_MENU_WORK_BUFFER_H_

#include "main/frontend/menu_header.h"
#include "main/frontend/menu_numbers.h"
#include "mssbTypes.h"
#include "Dolphin/vec.h"
#include "main/frontend/menu_header.h"
#include "menus/challenge/challenge_common.h"
#include "menus/challenge/challenge_map_actors.h"

#define ENDING_TEAM_SLOT_COUNT 5 // endingFlyers and endingLargeCharacters each hold this many

/*
 * Menu entries. Every UI record of a menu has one entry, and entries are kept in groups. The
 * screen asks a whole group to do something by setting table->flags[request][group] for one
 * frame. Each entry's update function reads the request with *_getRequestedState, goes to the
 * matching state and then steps itself.
 */

// Rows of the tables' request flags. The rows left out have no named use.
enum {
    MENU_REQUEST_INIT = 0,
    MENU_REQUEST_SHOW = 1,
    MENU_REQUEST_RELOAD = 3,  // the shown page or list entry changed
    MENU_REQUEST_REFRESH = 6, // a value inside the page changed
    MENU_REQUEST_DECREASE = 7, // a shown value goes down: coins spent, held item used
    MENU_REQUEST_HIDE = 8,
    MENU_REQUEST_PAGE_LEFT = 11,  // L trigger
    MENU_REQUEST_PAGE_RIGHT = 12, // R trigger
    MENU_REQUEST_COUNT = 13
};

// Entry states. A request puts an entry in the state of the same name; the numbers after it are
// that request's later steps. Many switches also list 1 and 0x24 with nothing to do.
// Nothing sets 1.
enum {
    ENTRY_STATE_NONE = -1,
    ENTRY_STATE_INIT = 0,
    ENTRY_STATE_INIT_UNUSED = 1, // a no-op in every switch; nothing sets it
    ENTRY_STATE_SHOW = 2,
    ENTRY_STATE_SHOWING = 3,
    ENTRY_STATE_SHOWING_END = 4, // the last step of showing, in the few entries that have one
    ENTRY_STATE_HIDE = 5,
    ENTRY_STATE_HIDING = 6,
    ENTRY_STATE_HIDDEN = 7,
    ENTRY_STATE_RELOAD = 0x08,
    ENTRY_STATE_RELOADING = 0x09,
    ENTRY_STATE_REFRESH = 0x11,
    ENTRY_STATE_DECREASE = 0x14,
    ENTRY_STATE_PAGE_LEFT = 0x1E,
    ENTRY_STATE_PAGE_LEFT_OUT = 0x1F, // the old page leaves
    ENTRY_STATE_PAGE_LEFT_IN = 0x20,  // the new page comes in
    ENTRY_STATE_PAGE_RIGHT = 0x21,
    ENTRY_STATE_PAGE_RIGHT_OUT = 0x22,
    ENTRY_STATE_PAGE_RIGHT_IN = 0x23,
    ENTRY_STATE_SHOWN = 0x25,
    ENTRY_STATE_IDLE = 0x26
};

// Scene node of a menu's UI records: entry->handle counts from firstHandle.
typedef struct TextScene {
    /* 0x00 */ u8 unk0[0x14];
    /* 0x14 */ u16 firstHandle;
} TextScene;

struct MenuEntry;

typedef void (*MenuEntryUpdate)(TextScene *scene, struct MenuEntry *entry);

typedef struct MenuEntry {
    /* 0x00 */ MenuEntryUpdate update;
    /* 0x04 */ s16 state;
    /* 0x06 */ s16 timer;
    /* 0x08 */ s16 slot;        // index inside the group
    /* 0x0A */ s16 row;         // which one of several entries sharing an update function
    /* 0x0C */ s16 group;
    /* 0x0E */ s16 handle;      // UI record, counted from the scene's first
    /* 0x10 */ s16 index;       // second number for the update function: grid cell, digit, text line
    /* 0x12 */ s16 alpha;       // fade level of a text entry
    /* 0x14 */ s16 textChannel; // from text_initializeNewChannel
    /* 0x16 */ u8 _pad16[2];
} MenuEntry;

// One row of the tables that *_addEntries copies into the entries.
typedef struct MenuEntryDef {
    /* 0x00 */ MenuEntryUpdate update;
    /* 0x04 */ s16 slot;
    /* 0x06 */ s16 row;
    /* 0x08 */ s16 group;
    /* 0x0A */ s16 handle;
    /* 0x0C */ s16 index;
    /* 0x0E */ s16 _0E;
} MenuEntryDef;

enum {
    SMALL_MENU_GROUPS = 10,
    LARGE_MENU_GROUPS = 70,
    MENU_GROUP_CAPACITY = 0x360
};

typedef struct SmallMenuTable {
    /* 0x00000 */ MenuEntry entries[SMALL_MENU_GROUPS][MENU_GROUP_CAPACITY];
    /* 0x32A00 */ s16 timer;
    /* 0x32A02 */ u8 _32A02[2];
    /* 0x32A04 */ u8 flags[MENU_REQUEST_COUNT][SMALL_MENU_GROUPS];
    /* 0x32A86 */ E(u8, BOOL) closeRequested;
} SmallMenuTable;

typedef struct LargeMenuTable {
    /* 0x000000 */ MenuEntry entries[LARGE_MENU_GROUPS][MENU_GROUP_CAPACITY];
    /* 0x162600 */ s16 timer; // frames until the screen's next step
    /* 0x162602 */ u8 _162602[2];
    /* 0x162604 */ u8 flags[MENU_REQUEST_COUNT][LARGE_MENU_GROUPS];
    /* 0x162992 */ E(u8, BOOL) closeRequested;
} LargeMenuTable;

// Saved minigame records. minigame_framework.c writes them as MinigameResultEntry and
// MiniGrandPrixScoreInput.
typedef struct RecordScore {
    /* 0x0 */ s32 score;
    /* 0x4 */ s16 count;                 // Bob-omb Derby's hit power, 0 for the others
    /* 0x6 */ E(s16, CHAR_ID) charID;
} RecordScore;

typedef struct RecordRankings {
    /* 0x00 */ RecordScore toyField[5];
    /* 0x28 */ RecordScore minigames[7][5]; // the Grand Prix is last
} RecordRankings; // size: 0x140

typedef struct GrandPrixRecord {
    /* 0x00 */ s16 minigameScores[6];
    /* 0x0C */ u8 minigameOrder[6];
    /* 0x12 */ u8 place;
    /* 0x13 */ u8 points;
    /* 0x14 */ E(u8, CHAR_ID) charID;
    /* 0x15 */ u8 _pad15;
} GrandPrixRecord; // size: 0x16

// menuWork->cameraMode
enum {
    MENU_CAM_MODE_PRESET = 0,
    MENU_CAM_MODE_DEBUG_FREE_LOOK = 1
};

// menuWork->cameraFollowSlot
enum { MENU_CAM_FOLLOW_NONE = -1 };

// menuWork->debugCameraKind: which camera or debug update runs while debugCameraActive is set (updateMenuSceneCamera).
typedef enum _DEBUG_CAMERA_KIND {
    DEBUG_CAMERA_KIND_CAMERA = 0,     // menuCamera_update, the menu camera in debug free look
    DEBUG_CAMERA_KIND_MAP_PLAYER = 1, // mapActor_debugUpdatePlayer: moves the map player with the stick
    DEBUG_CAMERA_KIND_MAP_OBJECT = 2, // mapObject_debugUpdate
} DEBUG_CAMERA_KIND;

typedef struct MenuWorkBuffer {
    /* 0x000000 */ LargeMenuTable large;
    /* 0x162994 */ u8 _162994[4];
    /* 0x162998 */ SmallMenuTable small;
    /* 0x195420 */ u8 _195420[4];
    /* 0x195424 */ u32 memoryLow;
    /* 0x195428 */ u32 memoryHigh;
    /* 0x19542C */ u16 *numberFonts[15]; // the glyph strings each number font draws with (initNumberFonts)
    /* 0x195468 */ u8 _195468[0x1954AC - 0x195468];
    /* 0x1954AC */ u16 *glyphStrings[2]; // glyph strings, one per message window
    /* 0x1954B4 */ u8 _1954B4[0x196F1C - 0x1954B4];
    /* 0x196F1C */ s32 *messagePc; // message script: next instruction
    /* 0x196F20 */ s32 messageSavedOpcode; // opcode that a WAIT opcode replaced
    /* 0x196F24 */ s32 messageDelay;
    /* 0x196F28 */ s32 messageWaitCounter;
    /* 0x196F2C */ u8 _196F2C[0x196F30 - 0x196F2C];
    /* 0x196F30 */ s32 _196F30;
    /* 0x196F34 */ s32 _196F34;
    /* 0x196F38 */ s32 messageVariables[0x20];
    /* 0x196FB8 */ s32 windowTextIDs[2]; // text shown in each message window
    /* 0x196FC0 */ s16 activeWindow;
    /* 0x196FC2 */ u8 _196FC2[0x196FCA - 0x196FC2];
    /* 0x196FCA */ s16 _196FCA[2];
    /* 0x196FCE */ u8 _196FCE[0x196FD2 - 0x196FCE];
    /* 0x196FD2 */ s16 _196FD2;
    /* 0x196FD4 */ s16 _196FD4;
    /* 0x196FD6 */ s16 messageScriptID; // menuMessageScriptTable index
    /* 0x196FD8 */ u8 _196FD8[0x196FE0 - 0x196FD8];
    /* 0x196FE0 */ s16 _196FE0;
    /* 0x196FE2 */ u8 _196FE2[0x196FE4 - 0x196FE2];
    /* 0x196FE4 */ s16 _196FE4;
    /* 0x196FE6 */ u8 _196FE6[0x196FE8 - 0x196FE6];
    /* 0x196FE8 */ s16 _196FE8[0xA8];
    /* 0x197138 */ u8 _197138[0x197294 - 0x197138];
    /* 0x197294 */ s16 glyphCounts[2];
    /* 0x197298 */ s16 nextPageArrowShown[2]; // per message window
    /* 0x19729C */ s16 enableWindow[2]; // windows that menuMessage_openWindowsTask opens
    /* 0x1972A0 */ s16 textHandles[2];
    /* 0x1972A4 */ s16 bubbleShown[2]; // per message window
    /* 0x1972A8 */ u8 _1972A8[0x1972AA - 0x1972A8];
    /* 0x1972AA */ s16 portrait; // icon beside window 0
    /* 0x1972AC */ s16 bubbleKind[2]; // per message window: 0 round, 1 cloud, 2 spiky, 3 spiky with burst marks
    /* 0x1972B0 */ s16 choice; // line picked in a choice list
    /* 0x1972B2 */ s16 choosing;
    /* 0x1972B4 */ s16 yesNoStyle;
    /* 0x1972B6 */ u8 yesNoKind; // which of the three yes/no windows: yesNoPromptKinds[yesNoStyle]
    /* 0x1972B7 */ u8 yesNoFirstAnswer;
    /* 0x1972B8 */ u8 textBank;
    /* 0x1972B9 */ u8 windowVisible[2];
    /* 0x1972BB */ u8 _1972BB;
    /* 0x1972BC */ E(u8, BOOL) slotTaskExit; // set on leaving a menu; the character slot task ends itself
    /* 0x1972BD */ u8 _pad1972BD[0x1972BE - 0x1972BD];
    /* 0x1972BE */ s16 debugMapObject; // map object picked in the debug menus, 0-28
    /* 0x1972C0 */ E(u8, BOOL) mapTaskExit; // set with slotTaskExit on leaving Challenge and Records
    /* 0x1972C1 */ u8 _pad1972C1[0x1972C4 - 0x1972C1];
    /* 0x1972C4 */ RecordRankings rankings;
    /* 0x197404 */ GrandPrixRecord grandPrixRecord; // shown order
    /* 0x19741A */ GrandPrixRecord originalGrandPrixRecord; // saved order
    /* 0x197430 */ s16 grandPrixScores[8]; // shown order: six minigames, place, points
    /* 0x197440 */ s16 originalGrandPrixScores[8];
    /* 0x197450 */ SortEntry sortEntries[NUM_CHOOSABLE_CHARACTERS + 1]; // entry 0 is the insertion sort scratch slot
    /* 0x197608 */ Vec cameraEye;
    /* 0x197614 */ Vec cameraTarget;
    /* 0x197620 */ Vec cameraEyePrev;
    /* 0x19762C */ Vec cameraEyeSpring;
    /* 0x197638 */ Vec cameraTargetPrev;
    /* 0x197644 */ Vec cameraTargetSpring;
    /* 0x197650 */ Vec cameraClampedEye;
    /* 0x19765C */ Vec cameraInBoundsTarget;
    /* 0x197668 */ f32 cameraEyeSpringK;
    /* 0x19766C */ f32 cameraEyeSpringDamp;
    /* 0x197670 */ f32 cameraEyeSpringRest;
    /* 0x197674 */ f32 cameraTargetSpringK;
    /* 0x197678 */ f32 cameraTargetSpringDamp;
    /* 0x19767C */ f32 cameraTargetSpringRest;
    /* 0x197680 */ f32 _197680;
    /* 0x197684 */ s32 *eventPc; // Challenge event script: next instruction
    /* 0x197688 */ s32 eventSavedOpcode;
    /* 0x19768C */ s32 eventDelay;
    /* 0x197690 */ s32 _197690;
    /* 0x197694 */ BOOL eventFinished;
    /* 0x197698 */ s32 _197698;
    /* 0x19769C */ s32 previewSlot; // hugeAnimStruct.poolObjects index of the previewed character
    /* 0x1976A0 */ s32 debugMenuCursor;
    /* 0x1976A4 */ s32 debugSubMenuCursor;
    /* 0x1976A8 */ s32 playingSound; // voice id from playChallengeSound
    /* 0x1976AC */ u8 _1976AC[0x1976B0 - 0x1976AC];
    /* 0x1976B0 */ s32 movieFrame;
#if VERSION >= VERSION_JP // the demos do not count ticks
    /* 0x1976B4 */ u32 movieTicks;
#endif
    /* 0x1976B8 */ u32 movieCueIndex;
    /* 0x1976BC */ BOOL movieCueActive;
    /* 0x1976C0 */ s32 challengeFrames;
    /* 0x1976C4 */ s16 _1976C4;
    /* 0x1976C6 */ s16 _1976C6;
    /* 0x1976C8 */ s16 _1976C8;
    /* 0x1976CA */ s16 _1976CA;
    /* 0x1976CC */ s16 _1976CC;
    /* 0x1976CE */ s16 _1976CE;
    /* 0x1976D0 */ s16 _1976D0;
    /* 0x1976D2 */ s16 _1976D2;
    /* 0x1976D4 */ s16 _1976D4;
    /* 0x1976D6 */ s16 _1976D6;
    /* 0x1976D8 */ s16 boardMenuCursor; // 0-3
    /* 0x1976DA */ s16 saveAnswer; // cursor of the save question, 0 or 1
    /* 0x1976DC */ s16 textPromptAnswer; // challenge_textPromptTask, uncalled
    /* 0x1976DE */ s16 yesNoAnswer; // 0 yes, 1 no
    /* 0x1976E0 */ s16 textPromptAnswer2; // challenge_textPrompt2Task, uncalled
    /* 0x1976E2 */ s16 _1976E2;
    /* 0x1976E4 */ s16 eventTimer;
    /* 0x1976E6 */ s16 _1976E6;
    /* 0x1976E8 */ s16 _1976E8;
    /* 0x1976EA */ s16 _1976EA;
    /* 0x1976EC */ s16 _1976EC;
    /* 0x1976EE */ s16 _1976EE;
    /* 0x1976F0 */ s16 _1976F0;
    /* 0x1976F2 */ s16 waitTimer;
    /* 0x1976F4 */ s16 dictionaryCategory;
    /* 0x1976F6 */ s16 prevDictionaryCategory;
    /* 0x1976F8 */ s16 _1976F8;
    /* 0x1976FA */ s16 listCursorRow; // Records: selected minigame tab
    /* 0x1976FC */ s16 prevListCursorRow;
    /* 0x1976FE */ s16 listFirstEntry; // Records: selected menu option
    /* 0x197700 */ s16 prevListFirstEntry;
    /* 0x197702 */ s16 _197702;
    /* 0x197704 */ s16 _197704;
    /* 0x197706 */ s16 gridCharacter; // records character number under the grid cursor
    /* 0x197708 */ s16 gridColumn;
    /* 0x19770A */ s16 gridRow;
    /* 0x19770C */ s16 starColumn; // star mission list cursor
    /* 0x19770E */ s16 starRow;
    /* 0x197710 */ s16 starIndex;
    /* 0x197712 */ s16 previousStarIndex;
    /* 0x197714 */ s16 starMenuSize; // starMenuLastCells index
    /* 0x197716 */ E(s16, CHAR_ID) debugCharacter; // debug editors for scout flags and star missions
    /* 0x197718 */ s16 debugMission;
    /* 0x19771A */ s16 debugCharacterRow;
    /* 0x19771C */ s16 debugCharacterScroll;
    /* 0x19771E */ s16 debugCharacterCount;
    /* 0x197720 */ s16 debugMissionRow;
    /* 0x197722 */ s16 debugMissionScroll;
    /* 0x197724 */ s16 debugMissionCount;
    /* 0x197726 */ E(s16, CHALLENGE_SHOP_ITEM) shopSelected;
    /* 0x197728 */ s16 shopCursorRow;
    /* 0x19772A */ s16 shopScroll;
    /* 0x19772C */ s16 shopItemCount;
    /* 0x19772E */ s16 listEntryCount;
    /* 0x197730 */ s16 page; // page shown by Records and Player Growth
    /* 0x197732 */ s16 _197732;
    /* 0x197734 */ s16 coinCounterTarget; // where the HUD coin counter stops
    /* 0x197736 */ s16 coinCounterShown;  // number on screen
    /* 0x197738 */ s16 coinCounterMidpoint; // the counter slows down from here
    /* 0x19773A */ s16 coinCounterStep;
    /* 0x19773C */ s16 coinCounterStart;
    /* 0x19773E */ E(s16, BOOL) coinCounterRunning;
    /* 0x197740 */ E(s16, BOOL) coinCounterDone; // event scripts wait for it
    /* 0x197742 */ s16 _197742;
    /* 0x197744 */ u8 _pad197744[0x197746 - 0x197744];
    /* 0x197746 */ s16 actorCount;
    /* 0x197748 */ s16 _197748;
    /* 0x19774A */ s16 cameraFollowSlot; // -1 for none
    /* 0x19774C */ s16 captionText; // text shown by menu groups 4 and 5
    /* 0x19774E */ s16 groupAnimFrame;
    /* 0x197750 */ s16 _197750;
    /* 0x197752 */ s16 _197752;
    /* 0x197754 */ s16 _197754;
    /* 0x197756 */ s16 actorAnims[8]; // animation each map actor plays
    /* 0x197766 */ s16 resultCoinLines[3]; // 10000 hides a line
    /* 0x19776C */ s16 resultCoinTotal;
    /* 0x19776E */ s16 coinDeltaMatchWin1; // three parts, all set to 0
    /* 0x197770 */ s16 coinDeltaMatchLoss1; // two parts, both set to 0
    /* 0x197772 */ s16 coinDeltaMatchWin2;
    /* 0x197774 */ s16 coinDeltaMatchLoss2;
    /* 0x197776 */ s16 coinDeltaMatchWin3;
    /* 0x197778 */ s16 coinDeltaBowserJrWin;
    /* 0x19777A */ s16 coinDeltaBowserJrLoss;
    /* 0x19777C */ s16 coinDeltaMinigameWin;
    /* 0x19777E */ s16 coinDeltaMinigameScore;
    /* 0x197780 */ s16 coinDeltaMinigameWinSum; // win + score
    /* 0x197782 */ s16 coinDeltaMinigameLoss;
    /* 0x197784 */ s16 _197784[7];
    /* 0x197792 */ s16 coinDeltaToyFieldWin;
    /* 0x197794 */ s16 coinDeltaToyFieldLoss;
    /* 0x197796 */ s16 coinDeltaDraw;
    /* 0x197798 */ s16 coinDeltaTotal;
    /* 0x19779A */ s16 debugNodeCount; // debug menu only, counts A presses
    /* 0x19779C */ s16 debugCoinsToAdd;
    /* 0x19779E */ s16 debugCoinsToSubtract;
    /* 0x1977A0 */ s16 cancelScriptID;
    /* 0x1977A2 */ E(s16, CHAR_ID) endingRecruits[NUM_CHOOSABLE_CHARACTERS]; // characters on the ending screen
    /* 0x19780E */ E(s16, CHAR_ID) endingFlyers[ENDING_TEAM_SLOT_COUNT];
    /* 0x197818 */ E(s16, CHAR_ID) endingLargeCharacters[ENDING_TEAM_SLOT_COUNT];
    /* 0x197822 */ s8 dictionaryPage;
    /* 0x197823 */ u8 _197823;
    /* 0x197824 */ u8 _197824;
    /* 0x197825 */ u8 _197825;
    /* 0x197826 */ u8 _197826;
    /* 0x197827 */ u8 _197827;
    /* 0x197828 */ u8 _197828;
    /* 0x197829 */ u8 _197829;
    /* 0x19782A */ E(u8, BOOL) playerOnMap; // the next flags are set when the map scene starts; nothing acts on them
    /* 0x19782B */ E(u8, BOOL) bowserJrOnMap;
    /* 0x19782C */ u8 _19782C;
    /* 0x19782D */ E(u8, BOOL) opponentOnMap[5];
    /* 0x197832 */ u8 _197832;
    /* 0x197833 */ u8 _197833;
    /* 0x197834 */ u8 _197834;
    /* 0x197835 */ u8 _197835;
    /* 0x197836 */ u8 _197836;
    /* 0x197837 */ u8 _197837;
    /* 0x197838 */ u8 _197838;
    /* 0x197839 */ u8 _197839;
    /* 0x19783A */ u8 _19783A;
    /* 0x19783B */ u8 _19783B;
    /* 0x19783C */ u8 _19783C;
    /* 0x19783D */ E(u8, BOOL) isWalkingBack; // the player walks back to the node he came from
    /* 0x19783E */ E(u8, BOOL) aPressed; // set by challenge_waitForATask
    /* 0x19783F */ E(u8, BOOL) skipEvent; // Start was pressed: every running task ends
    /* 0x197840 */ E(u8, BOOL) messageCancelled;
    /* 0x197841 */ u8 _197841;
    /* 0x197842 */ E(u8, BOOL) messageCanCancel;
    /* 0x197843 */ E(s8, ChallengeResult) eventResult; // 0 won, 1 lost, 2 drawn, -1 none
    /* 0x197844 */ u8 _197844;
    /* 0x197845 */ u8 cameraMode; // MENU_CAM_MODE_*
    /* 0x197846 */ E(u8, DEBUG_CAMERA_KIND) debugCameraKind;
    /* 0x197847 */ u8 debugCameraToggle;
    /* 0x197848 */ u8 cameraUnbounded;
    /* 0x197849 */ u8 cameraPreset; // index into menuCameraPresets
    /* 0x19784A */ E(u8, BOOL) debugCameraActive;
    /* 0x19784B */ u8 _19784B[6];
    /* 0x197851 */ E(s8, CHALLENGE_CAPTAIN) nextArea; // -1 if none
    /* 0x197852 */ u8 _197852[2];
    /* 0x197854 */ E(s8, CHALLENGE_CAPTAIN) beatenCaptain; // whose map marker is appearing
    /* 0x197855 */ E(u8, BOOL) cameraSpringEnabled;
    /* 0x197856 */ E(u8, BOOL) cameraEyeFollowsSlot;
    /* 0x197857 */ s8 groupAnim; // animation menu group 1 plays
    /* 0x197858 */ u8 _197858;
    /* 0x197859 */ E(u8, BOOL) groupAnimDone;
    /* 0x19785A */ u8 _19785A;
    /* 0x19785B */ E(u8, ChallengeResultKind) resultKind;
    /* 0x19785C */ u8 _19785C[2];
    /* 0x19785E */ s8 _19785E;
    /* 0x19785F */ u8 _pad19785F[0x197862 - 0x19785F];
    /* 0x197862 */ E(s8, BOOL) showSampleRecords;
    /* 0x197863 */ s8 activePort; // controller port driving the menus
    /* 0x197864 */ u8 skipHeapRestore; // set for the ending: leaving it must not restore the heap marks
    /* 0x197865 */ u8 _197865;
    /* 0x197866 */ s8 newSuperstarCount;
    /* 0x197867 */ s8 newSuperstarSelected;
    /* 0x197868 */ E(s8, CHAR_ID) newSuperstars[NUM_CHOOSABLE_CHARACTERS];
    /* 0x19789E */ E(u8, BOOL) secretMapBought;
    /* 0x19789F */ s8 shopSlots[20]; // ShopSlotState
    /* 0x1978B3 */ s8 itemList[20];
    /* 0x1978C7 */ s8 previousItemOwned[20]; // challengeState->itemOwned before the shop visit
    /* 0x1978DB */ s8 newStarItems[20];
    /* 0x1978EF */ s8 newStarItemCount;
    /* 0x1978F0 */ s8 newStarItemIndex;
    /* 0x1978F1 */ u8 talkFacing; // 0: the host faces the player, 2: faces away, 1: otherwise
    /* 0x1978F2 */ u8 _1978F2;
    /* 0x1978F3 */ E(u8, BOOL) mapModelsLoaded;
    /* 0x1978F4 */ E(u8, BOOL) boughtShopItem;
    /* 0x1978F5 */ s8 lastBoughtItem;
    /* 0x1978F6 */ u8 growthPage;
    /* 0x1978F7 */ u8 growthKind; // 0 match, 1 minigame or other, 2 event quit
    /* 0x1978F8 */ E(u8, BOOL) someoneJoined;
    /* 0x1978F9 */ E(u8, BOOL) someoneEarnedStar;
    /* 0x1978FA */ E(s8, BOOL) windowSoundOff; // open the next windows without a sound
    /* 0x1978FB */ E(u8, BOOL) mapHudShown; // group 64
} MenuWorkBuffer; // size: 0x1978FC

// What messageBox_handleInput returns.
typedef enum MessageBoxInput {
    MESSAGE_BOX_NO_INPUT = 0,
    MESSAGE_BOX_CONFIRMED = 1,   // A on the first choice; the box still has to close
    MESSAGE_BOX_DECLINED = 2,    // B, or A on the second choice
    MESSAGE_BOX_CLOSED_YES = 3,
    MESSAGE_BOX_CLOSED_NO = 4
} MessageBoxInput;

typedef struct TeamStarTexture {
    u8 _0[4];
    void *texture;
    u32 *file;
    u8 _0C[0x510 - 0xC]; // Common group remainder. Only the first 0xC bytes have known users.
} TeamStarTexture;

extern TeamStarTexture teamStarTexture;
extern MenuWorkBuffer menuWorkBuffer;


extern MenuWorkBuffer *menuWork;       // &menuWorkBuffer
extern LargeMenuTable *largeMenuTable; // &menuWorkBuffer.large
extern SmallMenuTable *smallMenuTable; // &menuWorkBuffer.small

// superstarUnlocked (main/challenge/unlocks.h), the unlock flags kept in the save options.
typedef struct UnlockFlags {
    /* 0x00 */ E(u8, BOOL) starUnlocked[NUM_CHOOSABLE_CHARACTERS]; // by CHAR_ID
    /* 0x36 */ u8 _36[0xC6 - 0x36];
    /* 0xC6 */ E(u8, BOOL) challengeCleared[6][4]; // [captain][difficulty]; the Records trophies
    /* 0xDE */ u8 clearsByCaptain[6];
    /* 0xE4 */ E(u8, BOOL) clearedDifficulty[4];
    /* 0xE8 */ E(u8, BOOL) clearedCaptain[6];
    /* 0xEE */ u8 _EE[0xF4 - 0xEE];
    /* 0xF4 */ E(u8, BOOL) bowserUnlocked; // as a Challenge captain
    /* 0xF5 */ E(u8, BOOL) bowsersCastleUnlocked;
    /* 0xF6 */ u8 challengeFile; // Challenge save file last used
    /* 0xF7 */ u8 _F7;
} UnlockFlags; // size: 0xF8

extern UnlockFlags *superstarFlagsPtr;

extern MapActor *mapActorsPtr;

#endif // !__MENUS_SYSTEM_MENU_WORK_BUFFER_H_
