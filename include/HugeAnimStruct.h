#ifndef __HUGE_ANIM_STRUCT_H_
#define __HUGE_ANIM_STRUCT_H_

#include "mssbTypes.h"

/*
 * hugeAnimStruct (DOL .bss 0x8036E548, size 0x3154): the actor / model /
 * animation bookkeeping block shared by the DOL and every REL.
 *
 * This is the one definition. Do not declare a per-file view of it: include
 * this header and name the member. Offsets and sizes are cross-checked against
 * symbols.txt and Ghidra's layout; a member only has a real name where a use
 * in the tree supports one, otherwise it keeps its offset.
 *
 * Several members are deliberately untyped (`void*`, `u8[]`) because the files
 * that use them still each have a private struct for what they point at. The
 * big one is the 0x27C-byte animation object behind `pool` / `objects`. Until
 * those are unified in their own right, a file casts at the point of use,
 * normally through one local accessor macro, e.g.
 *
 *     #define ANIM_OBJ(i) (((AnimObject**)hugeAnimStruct.objects)[i])
 *
 * Cast the member's address or array, as above, not the value loaded from it:
 * casting the value changes codegen. The embedded arrays cannot be cast at all
 * without changing codegen, so a file that needs typed access to them defines
 * HUGE_ANIM_OBJECT_T (and HUGE_ANIM_RECORD_T) to its own 0x27C / 0xD4 struct
 * before including this header and uses `poolObjects` / `objectPtrs` / `recordObjects`.
 */

#define HUGE_ANIM_OBJECT_COUNT 13
// Slots among those objects: 0 to 8 are the fielders, by FIELDING_POSITION.
#define ACTOR_SLOT_PITCHER      0 // the pitcher is fielder slot 0: loadCharacterAnimation puts the pitching bank in objectPtrs[0]
#define ACTOR_SLOT_BATTER       9 // the batter's slot; the fielders are below it
#define HUGE_ANIM_FIELDER_COUNT 9 // slots 0 to 8, one per fielder
#define ACTOR_SLOT_OFFENCE_FIRST ACTOR_SLOT_BATTER // the four batting-side slots, 9 to 12
#define ACTOR_SLOT_FIRST_RUNNER 10 // the runners take three slots
#if VERSION >= VERSION_JP // the demos have no forced frame and no Ball Dash flag
#define HUGE_ANIM_OBJECT_SIZE 0x27C
#else
#define HUGE_ANIM_OBJECT_SIZE 0x278
#endif
#define HUGE_ANIM_RECORD_SIZE 0xD4
#define HUGE_ANIM_ACTOR_TABLE_COUNT 7
#define HUGE_ANIM_LIGHT_COUNT 4
#define HUGE_ANIM_BANK_COUNT 16
#define HUGE_ANIM_RUNNER_COUNT 4 // runner index 0 is the batter (slot ACTOR_SLOT_BATTER), 1 to 3 are the runners
#define HUGE_ANIM_LOAD_SLOT_COUNT 3
#define HUGE_ANIM_MODEL_SOURCE_COUNT 60

/* hugeAnimStruct.loadState: where the load of one character is. CHAR_LOAD_DONE
 * is never set in model.c; the tests against it are kept. Other files reset it to 0 (CHAR_LOAD_IDLE). */
enum CHAR_LOAD_STATE {
    CHAR_LOAD_IDLE,
    CHAR_LOAD_MODEL_PENDING, // requestCharacterModel has queued the model task
    CHAR_LOAD_MODEL_READY,   // the model task finished, or requestCharacterModel reused a loaded model (it
                             // returns TRUE then, and only the batter slot goes to this state); the next load call claims the slot
    CHAR_LOAD_ANIM_BANK,
    CHAR_LOAD_HAND_POSE,     // loadSlotEffect runs in this state and binds the hand pose effect
    CHAR_LOAD_HAND_ITEMS,
    CHAR_LOAD_DONE,
};

/* hugeAnimStruct.drawMode: what drawScene3D draws. */
typedef enum _HUGE_ANIM_DRAW_MODE {
    HUGE_ANIM_DRAW_OFF = 0,                // no scene, only particles (and the stadium when stadiumLoaded and stadiumVisible are set)
    HUGE_ANIM_DRAW_SCENE = 1,              // the whole scene of a match: stadium, characters, objects and particles
    HUGE_ANIM_DRAW_CHARACTERS = 2,         // the characters only
    HUGE_ANIM_DRAW_OBJECTS = 3,            // stadium or map objects with the overlay and particles, no characters
    HUGE_ANIM_DRAW_CHARACTERS_OVERLAY = 4, // the characters, the overlay and particles
    HUGE_ANIM_DRAW_OFF_CENTER = 5,         // the characters drawn off centre, on the character select screens
} HUGE_ANIM_DRAW_MODE;

/* One of the three load requests at +0x2D3C: [0] secondary model, [1] batting
 * bank, [2] batter model. `index` is -1 when nothing is requested. */
typedef struct HugeAnimLoadSlot {
    /*0x0*/ void* dest;
    /*0x4*/ u32 size;
    /*0x8*/ s16 index;
    /*0xA*/ u8 state;
    /*0xB*/ u8 _B;
} HugeAnimLoadSlot; // size: 0xC

/* One record of the loaded-file table at +0x2DA0. */
typedef struct HugeAnimModelSource {
    /*0x0*/ void* layout;
    /*0x4*/ void* geometry;
    /*0x8*/ void* texture;
} HugeAnimModelSource; // size: 0xC

#if VERSION >= VERSION_JP // one byte in front of it is not in the demos
#define HUGE_ANIM_BANK_CHAR_INDEX (0x2D7F - 0x2D6A) // lineupBankCharId counted from slotOwner
#else
#define HUGE_ANIM_BANK_CHAR_INDEX (0x2D7F - 0x2D6A - 1)
#endif

typedef struct HugeAnimStruct {
    /*0x0000*/ s32 _0000;
    /*0x0004*/ void* stadiumFileHeader;
    /*0x0008*/ void* stadiumObjectLoading;
    /*0x000C*/ s32 _000C[21];
    /* Actor object tables, one per category of thing drawn. [0] holds the
     * characters, [2] the minigame / practice models, [3] the stadium objects. */
    /*0x0060*/ struct ActorObjectTable* actorTables[HUGE_ANIM_ACTOR_TABLE_COUNT];
    /*0x007C*/ u8 _007C[0xAC - 0x7C];
    /*0x00AC*/ void* lights[HUGE_ANIM_LIGHT_COUNT];
    /*0x00BC*/ s32 _00BC[21];
    /*0x0110*/ s32 _0110;
    /*0x0114*/ u8 _0114[0x13C - 0x114];
    /*0x013C*/ union {
        void* handItemActors; // an ActorObjectTable, from initHandItemActorBuffers
        struct HandModelEntry* modelEntries;
    };
    /* One 0xD4-byte record per animation object. */
    /*0x0140*/ union {
        u8 records[HUGE_ANIM_OBJECT_COUNT][HUGE_ANIM_RECORD_SIZE];
#ifdef HUGE_ANIM_RECORD_T
        HUGE_ANIM_RECORD_T recordObjects[HUGE_ANIM_OBJECT_COUNT];
#endif
    };
    /* The animation objects themselves, and a pointer to each. */
    /*0x0C04*/ union {
        u8 pool[HUGE_ANIM_OBJECT_COUNT][HUGE_ANIM_OBJECT_SIZE];
#ifdef HUGE_ANIM_OBJECT_T
        HUGE_ANIM_OBJECT_T poolObjects[HUGE_ANIM_OBJECT_COUNT];
#endif
    };
    /*0x2C50*/ union {
        void* objects[HUGE_ANIM_OBJECT_COUNT];
#ifdef HUGE_ANIM_OBJECT_T
        HUGE_ANIM_OBJECT_T* objectPtrs[HUGE_ANIM_OBJECT_COUNT];
#endif
    };
    /* +0x2C84 .. +0x2D67, also addressable as plain words: the reset code clears
     * this whole run with word indices. */
    /*0x2C84*/ union {
        struct {
            /*0x2C84*/ void* actLayout;
            /*0x2C88*/ void* animBank;
            /*0x2C8C*/ void* modelData;
            /*0x2C90*/ u32 _2C90;
            /*0x2C94*/ s32 _2C94[6];
            /*0x2CAC*/ union {
                struct ANIMBank* animBanks[HUGE_ANIM_BANK_COUNT];
                struct {
                    /*0x2CAC*/ struct ANIMBank* battingAnimBank; // the current batter's
                    /*0x2CB0*/ struct ANIMBank* runnerBanks[HUGE_ANIM_RUNNER_COUNT];
                };
            };
            /*0x2CEC*/ s32 slotAnimBanks[20]; // [slot * 5 + SLOT_BANK_*]; minigames, Toy Field and Challenge
            /*0x2D3C*/ HugeAnimLoadSlot loadSlots[HUGE_ANIM_LOAD_SLOT_COUNT];
            /*0x2D60*/ s32 animBankAllocSize;
            /*0x2D64*/ u32 _2D64;
        };
        s32 words2C84[(0x2D68 - 0x2C84) / 4];
    };
    /*0x2D68*/ s16 _2D68;
    /* Byte flags at +0x2D6A .. +0x2D8F. */
    /*0x2D6A*/ union {
        u8 flags[0x2D90 - 0x2D6A];
        struct {
            /*0x2D6A*/ s8 slotOwner[HUGE_ANIM_OBJECT_COUNT];
            /*0x2D77*/ E(u8, CHAR_LOAD_STATE) loadState;
#if VERSION >= VERSION_JP // the demos do not keep this result
            /*0x2D78*/ u8 modelAlreadyLoaded;
#endif
            /*0x2D79*/ u8 currentSlot;
            /*0x2D7A*/ u8 runnerLoadIndex;    // the runner being loaded, 0 to NUM_BASES
            /*0x2D7B*/ u8 lineupLoadStep;     // 0 to 8 load that fielder's model, then the banks and hands
            /*0x2D7C*/ u8 endOfGameLineup;    // load the end-of-game banks, not the fielding ones
            /*0x2D7D*/ u8 modelInitDone;      // the model init task has finished
            /*0x2D7E*/ u8 _2D7E;
            /*0x2D7F*/ E(s8, CHAR_ID) lineupBankCharId[9]; // the character of each lineup bank
            /*0x2D88*/ s8 bankObject;         // the object whose animation bank is being loaded, -1 before the first
            /*0x2D89*/ E(s8, CHAR_ID) runnerCharId[HUGE_ANIM_RUNNER_COUNT];
            /*0x2D8D*/ u8 bankLoadStep;
            /*0x2D8E*/ u8 bankLoopStep;       // 0 start, 1 find the next object, 2 load its bank
        };
    };
    /*0x2D90*/ void* ballModels;
    /*0x2D94*/ void* actorEntries;
    /*0x2D98*/ s32 _2D98;
    /*0x2D9C*/ u32* archive;
    /*0x2DA0*/ union {
        HugeAnimModelSource sources[HUGE_ANIM_MODEL_SOURCE_COUNT];
        u32 sourceWords[HUGE_ANIM_MODEL_SOURCE_COUNT * 3];
    };
    /*0x3070*/ void (*hookA)(f32 (*view)[4]);
    /*0x3074*/ void (*hookB)(f32 (*view)[4]);
    /*0x3078*/ u16 actorCount;
    /*0x307A*/ E(u8, HUGE_ANIM_DRAW_MODE) drawMode;
    /*0x307B*/ u8 ballModelsLoading;
    /*0x307C*/ u8 modelsReady;
    /*0x307D*/ u8 pitchOnlyMode; // pitching practice: no batter, and no play after the pitch
    /*0x307E*/ u8 stadiumVisible;
    /*0x307F*/ u8 _307F;
    /*0x3080*/ u8 _3080;
    /*0x3081*/ u8 _3081;
    /*0x3082*/ u8 lineupLoadStopped; // set when the demo is exited while the lineup reloads; the load then waits
    /*0x3083*/ u8 charViewTrackedBodyOn; // debug character viewer
    /*0x3084*/ u8 charViewTrackedSlot; // debug character viewer
    /*0x3085*/ u8 stadiumLightsActive; // 0 or 4; the lights are set up each frame while not 0
    /*0x3086*/ u8 shadowsOn;
    /*0x3087*/ u8 shadowMapOn;
    /*0x3088*/ u8 stadiumLoaded;
    /*0x3089*/ u8 _3089[3];
    /*0x308C*/ s32 extraShadowCallback; // a function, called in the shadow pass
    /*0x3090*/ u8 _3090[0x3154 - 0x3090];
} HugeAnimStruct; // size: 0x3154

extern HugeAnimStruct hugeAnimStruct;

/* Raw byte view, for the few places that still reach into a region with no
 * known structure (the insides of `pool`, the records below +0x140). New code
 * should name a member instead; give the region a member if it lacks one. */
#define HUGE_ANIM_BYTES ((u8*)&hugeAnimStruct)

#endif // __HUGE_ANIM_STRUCT_H_
