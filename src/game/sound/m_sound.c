#include "game/sound/m_sound.h"
#include "game/ball/collision_primitives.h"
#include "game/animation/character_anims.h"
#include "game/challenge/scout_state.h"
#include "game/hud/match_hud_state.h"
#define REP_HEADER_DATA_FN getRepHeaderData_mSound
#include "header_rep_data.h"
#include "musyx/musyx.h"
#include "musyx/seq.h"
#include "main/graphics/camera_projection.h"
#include "main/system/scene_task_list.h"
#include "game/math/vec_math.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_flow.h"
#include "game/minigame/minigame_types.h"
#include "game/pitching/pitcher_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/stadium/stadium_framework.h"
#include "game/camera/camera_script.h"
#include "Dolphin/mtx.h"
#include "game/camera/camera.h"
#include "game/ball/foul_detection.h"
#include "main/sound/sound_setup.h"
#include "main/sound/menu_music.h"
#include "main/sound/jukebox.h"
#include "game/match_setup/pause_menu.h"
#include "HugeAnimStruct.h"
#include "game/animation/animation_init.h"
#include "game/camera/cutscene_state.h"
#include "game/match_setup/match_main.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"

#if VERSION >= VERSION_JP // the demos have no queue of stream commands
extern void processStreamCommandQueue(void);
#endif

#define SOUND_EMITTER_COUNT 100
#define SOUND_EMITTER_TYPE_NONE 0xFF
// Pan values for sndFXStartEx: 0 is left, 127 is right.
#define SOUND_PAN_RIGHT 0x7F

// Composite listener/emitter object used by the stadium 3D sound code:
// a listener, an array of emitters, an active-flag byte per emitter, and
// two regions whose contents are unknown.
typedef struct SoundEmitterState {
    SND_LISTENER listener;                          // 0x0000, size 0x90
    SND_EMITTER emitters[SOUND_EMITTER_COUNT];      // 0x0090, stride 0x50
    u8 emitterType[SOUND_EMITTER_COUNT];            // 0x1FD0, index into stadiumEmitterDefs
    E(u8, BOOL) emitterActive[SOUND_EMITTER_COUNT]; // 0x2034
    u8 unk_2098[0x68];                              // 0x2098, [100] per emitter + [0x64], [0x65]
} SoundEmitterState; // size 0x2100 (0x2138 in the symbol map: mwld's common-size inflation)

// Common .bss owned by this TU (0x32B20-0x34C90), defined last-to-first since
// MWCC emits common symbols in reverse order. mwld inflates the first one
// (sndEmitter, real size 0x2100) to the whole group's size (0x2138).
struct SoundCrowdEffects sound_crowd_EffectsStruct;
SoundEmitterState sndEmitter;


// Per-sound volume/reverb mix table, indexed by soundNumber - SOUND_EFFECT_MIX_FIRST_ID.
typedef struct SoundEffectMix {
    u8 volume;
    u8 reverb;
} SoundEffectMix;

#define SOUND_EFFECT_MIX_FIRST_ID SOUND_ID(0x151)
#define SOUND_EFFECT_MIX_COUNT 102

typedef struct SeqPlayEntry {
    u16 sgid;
    u16 sid;
    u16 _04;
} SeqPlayEntry;


// MWCC lays out this TU's .bss statics in reverse declaration order, so these
// are declared from the highest address down.
static s32 lbl_3_bss_1780[US_JP_DEMO(0x78, 0x78, 0x74) / sizeof(s32)]; // purpose unknown
static SND_VOICEID starPitchVoice;
static SND_VOICEID starSwingVoice;
static s32 sequenceTable;
static u8 musicFadeOutStepLeft;
static u8 musicFadeOutStepRight;
static f32 musicFadeInStep;
#if VERSION >= VERSION_JP // the demos have no queue of stream commands
static struct StreamCommandQueue* streamCommandQueue;
#endif
static f32 musicFadeInVolume;
static u8 musicFadeOutActive;
static u8 peachSwingFallSoundPlayed;

// What processStreamCommandQueue does with a queued command.
typedef enum STREAM_COMMAND {
    STREAM_COMMAND_SET_VOLUME_AND_START = 0,
    STREAM_COMMAND_LOAD = 1, // the queue moves a record from 0 to 1 to 2 by itself
    STREAM_COMMAND_PLAY = 2,
    STREAM_COMMAND_PAUSE = 3,
    STREAM_COMMAND_STOP = 4
} STREAM_COMMAND;

// sound_crowd_EffectsStruct.musicFadeState. The field is declared in m_sound.h as u8.
// Pause menu and match_flow, among others, set MUSIC_FADE_OUT and MUSIC_FADE_IN; the fade-in ends at MUSIC_FADE_NONE.
typedef enum MUSIC_FADE_STATE {
    MUSIC_FADE_NONE = 0,
    MUSIC_FADE_OUT = 1,
    MUSIC_FADE_IN = 2
} MUSIC_FADE_STATE;

// sound_crowd_EffectsStruct.scoutMissionMusicState: which scout mission track has started.
// SCOUT_MUSIC_STAR_CHANCE_VS is set on a star chance, not at an at-bat.
typedef enum SCOUT_MUSIC_STATE {
    SCOUT_MUSIC_NONE = 0,
    SCOUT_MUSIC_STAR_CHANCE_VS = 1,
    SCOUT_MUSIC_AT_BAT = 2
} SCOUT_MUSIC_STATE;

// The stream tags queueSceneMusic picks, named by the path of streamDescriptors[] in
// src/main/team_management/character_tables.c. Tags 0 to 5 are the stadium streams (StadiumID).
typedef enum STREAM_ID {
    STREAM_ID_REPLAY = 6,            // replay_h.adp
    STREAM_ID_RESULT = 7,            // result_h.adp, for two game statuses
    STREAM_ID_CHALLENGE_VICTORY = 8, // cha_victry_h.adp, the championship status
    STREAM_ID_TOY_FIELD = 9,         // toy_h.adp
    STREAM_ID_HOME_IN = DEMO_VALUE(0xD, 0xE) // home_in_h.adp, the home run ending
} STREAM_ID;

// A DrawingSceneStruct whose scratch region (0x14..0x40) is used by this
// file's callback as a 14-entry circular queue of 3-byte stream commands.
typedef struct StreamCommandRecord {
    u8 streamId;
    u8 command; // STREAM_COMMAND
    s8 volume;
} StreamCommandRecord;

typedef struct StreamCommandQueue {
    u8 nodeHeader[0x14];
    u8 head;
    u8 tail;
    StreamCommandRecord entries[14];
} StreamCommandQueue; // overlays DrawingSceneStruct, size 0x40

#define STREAM_COMMAND_QUEUE_CAPACITY \
    ((int)(sizeof(((StreamCommandQueue*)0)->entries) / sizeof(StreamCommandRecord)))

// Fades both music sequence slots to silence over `frames` and stops them.
#define FADE_OUT_MUSIC(frames)                                                          \
    do {                                                                                \
        if (sndSeqGetValid(sound_crowd_EffectsStruct.musicSeq)) {                            \
            sndSeqVolume(0, (frames), sound_crowd_EffectsStruct.musicSeq, SND_SEQVOL_STOP);  \
        }                                                                               \
        if (sndSeqGetValid(sound_crowd_EffectsStruct.crowdSeq)) {                            \
            sndSeqVolume(0, (frames), sound_crowd_EffectsStruct.crowdSeq, SND_SEQVOL_STOP);  \
        }                                                                               \
    } while (0)

#if VERSION >= VERSION_JP // the demos have no queue: they give their commands to the stream themselves
// The queue push that every caller expands in place; the out-of-line
// queueStreamCommand below has the same body but is never called.
#define QUEUE_STREAM_COMMAND(cmd, stream, vol)                                                      \
    do {                                                                                      \
        if (streamCommandQueue != NULL) {                                                         \
            u8 head_ = streamCommandQueue->head;                                                  \
            u8 next_;                                                                         \
            if (streamCommandQueue->tail != (next_ = (head_ + 1) % STREAM_COMMAND_QUEUE_CAPACITY)) { \
                streamCommandQueue->head = next_;                                                 \
                streamCommandQueue->entries[head_].streamId = (stream);                                \
                streamCommandQueue->entries[head_].command = (cmd);                                \
                streamCommandQueue->entries[head_].volume = (vol);                                \
            }                                                                                 \
        }                                                                                     \
    } while (0)
#define STOP_STREAM() QUEUE_STREAM_COMMAND(STREAM_COMMAND_STOP, 0, 0)
#define PAUSE_STREAM() QUEUE_STREAM_COMMAND(STREAM_COMMAND_PAUSE, 0, 0)
#else
#define STOP_STREAM()                              \
    do {                                           \
        jukeboxCmd(JUKEBOX_CMD_STOP);              \
        jukeboxRemoveTrack(jukeboxGetCurrent());   \
    } while (0)
#define PAUSE_STREAM() jukeboxCmd(JUKEBOX_CMD_PAUSE)
#endif


typedef struct StadiumEmitterDef {
    s32 pos[3];
    s32 maxDis;
    s32 comp;
    s32 maxVol;
    s32 minVol;
    s32 flags[7];
    s32 _38;
} StadiumEmitterDef; // size 0x3C

// .data tables of this unit, in address order.
u8 characterSoundGroupIds[] = {
    SOUND_GROUP_VOICE_MARIO, SOUND_GROUP_VOICE_LUIGI, SOUND_GROUP_VOICE_DK, SOUND_GROUP_VOICE_DIDDY,
    SOUND_GROUP_VOICE_PEACH, SOUND_GROUP_VOICE_DAISY, SOUND_GROUP_VOICE_YOSHI, SOUND_GROUP_VOICE_BABYMARIO,
    SOUND_GROUP_VOICE_BABYLUIGI, SOUND_GROUP_VOICE_BOWSER, SOUND_GROUP_VOICE_WARIO, SOUND_GROUP_VOICE_WALUIGI,
    SOUND_GROUP_VOICE_KOOPA, SOUND_GROUP_VOICE_TOAD, SOUND_GROUP_VOICE_BOO, SOUND_GROUP_VOICE_TOADETTE,
    SOUND_GROUP_VOICE_SHYGUY, SOUND_GROUP_VOICE_BIRDO, SOUND_GROUP_VOICE_MONTY, SOUND_GROUP_VOICE_BOWSERJR,
    SOUND_GROUP_VOICE_PARATROOPA, SOUND_GROUP_VOICE_PIANTA, SOUND_GROUP_VOICE_NOKI, SOUND_GROUP_VOICE_BRO,
    SOUND_GROUP_VOICE_TOADSWORTH, SOUND_GROUP_VOICE_MAGIKOOPA, SOUND_GROUP_VOICE_KINGBOO, SOUND_GROUP_VOICE_PETEY,
    SOUND_GROUP_VOICE_DIXIE, SOUND_GROUP_VOICE_GOOMBA, SOUND_GROUP_VOICE_PARAGOOMBA, SOUND_GROUP_VOICE_DRYBONES,
};
CHECK_ROWS(characterSoundGroupIds, NUM_BASE_CHARACTERS);

u16 characterSoundIDBases[] = {
    VOICE_ID_BASE(324), VOICE_ID_BASE(311), VOICE_ID_BASE(298), VOICE_ID_BASE(285), VOICE_ID_BASE(272), VOICE_ID_BASE(259), VOICE_ID_BASE(246), VOICE_ID_BASE(233), VOICE_ID_BASE(220),
    VOICE_ID_BASE(207), VOICE_ID_BASE(194), VOICE_ID_BASE(181), VOICE_ID_BASE(168), VOICE_ID_BASE(155), VOICE_ID_BASE(142), VOICE_ID_BASE(129), VOICE_ID_BASE(116), VOICE_ID_BASE(103),
    VOICE_ID_BASE(513), VOICE_ID_BASE(64), VOICE_ID_BASE(90), VOICE_ID_BASE(487), VOICE_ID_BASE(487), VOICE_ID_BASE(487), VOICE_ID_BASE(500), VOICE_ID_BASE(500), VOICE_ID_BASE(500),
    VOICE_ID_BASE(77), VOICE_ID_BASE(631), VOICE_ID_BASE(155), VOICE_ID_BASE(155), VOICE_ID_BASE(155), VOICE_ID_BASE(155), VOICE_ID_BASE(605), VOICE_ID_BASE(605), VOICE_ID_BASE(605),
    VOICE_ID_BASE(605), VOICE_ID_BASE(565), VOICE_ID_BASE(618), VOICE_ID_BASE(713), VOICE_ID_BASE(539), VOICE_ID_BASE(526), VOICE_ID_BASE(168), VOICE_ID_BASE(90), VOICE_ID_BASE(116),
    VOICE_ID_BASE(116), VOICE_ID_BASE(116), VOICE_ID_BASE(116), VOICE_ID_BASE(552), VOICE_ID_BASE(552), VOICE_ID_BASE(552), VOICE_ID_BASE(552), VOICE_ID_BASE(77), VOICE_ID_BASE(77),
};
CHECK_ROWS(characterSoundIDBases, NUM_CHOOSABLE_CHARACTERS);

u8 stadiumSoundGroupIds[8] = {
    SOUND_GROUP_STADIUM_MARIO, SOUND_GROUP_STADIUM_CASTLE, SOUND_GROUP_STADIUM_PALACE, SOUND_GROUP_STADIUM_YOSHI,
    SOUND_GROUP_STADIUM_PEACH, SOUND_GROUP_STADIUM_DK, SOUND_GROUP_STADIUM_TOY_FIELD, 0,
};

u16 stadiumHazardSoundIDBases[16] = {
    SOUND_ID(584), SOUND_ID(586), SOUND_ID(594), SOUND_ID(783), SOUND_ID(16), SOUND_ID(1), SOUND_ID(34), 0,
    SOUND_ID(585), SOUND_ID(593), SOUND_ID(600), SOUND_ID(15), SOUND_ID(23), SOUND_ID(15), SOUND_ID(63), 0,
};

u16 minigameSoundIDs[MINIGAME_SOUND_ID_COUNT + 1] = {
    SFX_MINI_BOBOMB_LAUNCH, SFX_MINI_FIREWORK_SMALL, SFX_MINI_FIREWORK_BIG, SFX_MINI_FIREWORK_KING_BOMB,
    SFX_MINI_WALL_BALL_WALL_HIT, SFX_MINI_WALL_BALL_NORMAL_BREAK, SFX_MINI_BARREL_EXPLODE, SFX_MINI_BARREL_LAND,
    SFX_MINI_BARREL_LAND_ON_BARREL, SFX_MINI_BARREL_MACHINE_WINDUP, SFX_MINI_GEM, SFX_MINI_CHAIN_CHOMP_HOP_PEAK,
    SFX_MINI_CHAIN_CHOMP_LAND, SFX_MINI_CHAIN_CHOMP_LAUNCH, SFX_MINI_PIRANHA_SPIT, SFX_MINI_PIRANHA_CROUCH,
    SFX_MINI_PIRANHA_BALL_HIT, SFX_MINI_STAR_DASH_STUN, SFX_MINI_STAR_DASH_COINS_SCATTER,
    SFX_MINI_STAR_DASH_COIN_COLLECT, SFX_MINI_BIG_GEM, SFX_MINI_NOTE_BLOCK_HIT, SFX_MINI_NOTE_BLOCK_BREAK,
    SFX_MINI_STAR_HELD_MUSIC, SFX_MINI_GOAL_REACHED, SOUND_ID(751), SOUND_ID(752), SOUND_ID(753),
    SFX_MINI_BOBOMB_ROULETTE_SPIN, SFX_MINI_BOBOMB_ROULETTE_STOP, SFX_MINI_WALL_BALL_WALL_DROP,
    SFX_MINI_POWERUP_SLOW_DOWN, SFX_MINI_POWERUP_SPEED_UP, SFX_MINI_THWOMP_LAND, SFX_MINI_NEW_ROUND,
    SFX_MINI_GRAND_PRIX_ROULETTE_SPIN, SFX_MINI_GRAND_PRIX_ROULETTE_STOP, SFX_MINI_GRAND_PRIX_TALLY,
    SFX_MINI_CHARGE_METER_PULSE, SFX_MINI_TEN_SECONDS_LEFT, SFX_MINI_COUNTDOWN_TICK,
    SFX_MINI_WALL_BALL_BOWSER_BREAK, SFX_MINI_WALL_BALL_BOWSER_HIT, SFX_MINI_DIFFICULTY_UNLOCKED, SOUND_ID(770),
    SFX_MINI_THWOMP_AFTER_LAND, SOUND_ID(772), SFX_MINI_RESULTS_TICK, SFX_MINI_RESULTS_TOTAL, SFX_MINI_RESULTS_RANK,
    SFX_MINI_BOMB_THROW, SFX_MINI_BOMB_EXPLODE, SFX_MINI_COIN_BAG_OPEN, SFX_MINI_ITEM_SPAWN,
    SFX_MINI_GRAND_PRIX_TALLY_FINAL, SFX_MINI_THWOMP_HIT_PLAYER, SFX_MINI_BARREL_MACHINE_SPARKS, 0,
};

u8 toyFieldHazardSoundReverb[8] = {0, 0, 0, 0, 0, 0, 1, 0};

#define TOY_FIELD_VOICE_REVERB DEMO_VALUE(100, 120)
#define TOY_FIELD_EFFECT_REVERB DEMO_VALUE(120, 127)

u8 toyFieldCharSoundReverb[12] = {
    TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB,
    TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB,
    TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB, TOY_FIELD_VOICE_REVERB,
};

u8 toyFieldSoundEffectReverb[136] = {
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, 0, 0, TOY_FIELD_EFFECT_REVERB, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, TOY_FIELD_EFFECT_REVERB, 0, 0, 0, 0, 0, 0, 0, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB,
    TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, TOY_FIELD_EFFECT_REVERB, 0, 0, 0, 0, 0, 0, 0,
};

u8 sequenceMix[44] = {
    75, 40, 75, 40, 85, 40, 85, 40, 85, 40, DEMO_VALUE(100, 85), 40,
    85, 40, DEMO_VALUE(100, 85), 40, 85, 40, 90, 40, 85, 40, 85, 40,
    DEMO_VALUE(100, 85), 40, DEMO_VALUE(100, 85), 40, DEMO_VALUE(100, 85), 40, DEMO_VALUE(100, 85), 40, 90, 40, 95, 40,
    DEMO_VALUE(100, 105), 40, 0, 0, 85, 40, 0, 0,
};

SoundEffectMix soundEffectMixes[SOUND_EFFECT_MIX_COUNT] = {
    {127, 0}, {127, 0}, {127, 0}, {70, 0}, {75, 0}, {85, 0}, {90, 0}, {90, 0},
    {100, 0}, {127, 0}, {100, 0}, {120, 0}, {100, 0}, {127, 0}, {100, 0}, {100, 0},
    {100, 0}, {100, 0}, {100, 0}, {100, 0}, {100, 0}, {100, 0}, {100, 0}, {100, 0},
    {127, 0}, {100, 0}, {110, 0}, {127, 0}, {117, 0}, {117, 0}, {100, 0}, {100, 0},
    {87, 0}, {100, 0}, {100, 0}, {87, 0}, {100, 0}, {100, 0}, {100, 0}, {127, 0},
    {127, 0}, {117, 0}, {84, 0}, {100, 0}, {100, 0}, {80, 0}, {90, 0}, {127, 0},
    {127, 0}, {127, 0}, {127, 0}, {127, 0}, {127, 0}, {100, 0}, {100, 0}, {100, 0},
    {117, 0}, {107, 0}, {100, 0}, {115, 0}, {127, 0}, {127, 0}, {127, 0}, {127, 0},
    {127, 0}, {127, 0}, {127, 0}, {127, 0}, {127, 0}, {107, 0}, {85, 0}, {107, 0},
    {107, 0}, {127, 0}, {127, 0}, {117, 0}, {102, 0}, {117, 0}, {127, 0}, {85, 0},
    {100, 0}, {100, 0}, {100, 0}, {100, 0}, {100, 0}, {110, 0}, {100, 0}, {100, 0},
    {115, 0}, {110, 0}, {90, 0}, {110, 0}, {127, 0}, {127, 0}, {107, 0}, {127, 0},
    {117, 0}, {127, 0}, {127, 0}, {115, 0}, {127, 0}, {127, 0},
};

// One row per stadium except Toy Field, which has none: NUM_STADIUMS - 1 rows.
u8 stadiumHazardSoundMix[] = {
    60, 0, 90, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 127, 0, 127, 0, 127, 0,
    105, 0, 127, 0, 127, 0, 127, 0, 127, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    127, 0, 127, 0, 127, 0, 127, 0, 127, 0, 127, 0,
    127, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 127, 0, 127, 0, 127, 0,
    100, 0, 127, 0, 65, 0, 70, 0, 70, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    127, 0, 127, 0, 127, 0, 50, 0, 77, 0, 77, 0,
    87, 0, 87, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 127, 0, 100, 0, 100, 0,
    100, 0, 127, 0, 127, 0, 60, 0, 60, 0, 105, 0,
    127, 0, 110, 0, 127, 0, 110, 0, 127, 0, 127, 0,
};
CHECK_ROWS(stadiumHazardSoundMix, (NUM_STADIUMS - 1) * HAZARD_SOUND_MIX_PER_STADIUM);

u8 toyFieldHazardSoundMix[60] = {
    127, 0, 107, 0, 100, 0, 95, 0, 117, 0, 112, 0,
    107, 0, 127, 0, 107, 0, 127, 0, 127, 0, 127, 0,
    75, 0, 127, 0, 127, 0, 127, 0, 100, 0, 100, 0,
    105, 0, 117, 0, 105, 0, 95, 0, 95, 0, 105, 0,
    100, 0, 110, 0, 120, 0, 110, 0, 110, 0, 127, 0,
};

u8 minigameSoundVolumes[60] = {
    107, 127, 127, 127, 127, 127, 127, 77, 77, 127, 97, 107,
    97, 97, 127, 107, 95, 105, 67, 55, 127, 127, 127, 105,
    127, 97, 117, 117, 100, 95, 127, 100, 100, 127, 105, 90,
    100, 107, 127, 127, 90, 127, 127, 117, 127, 127, 115, 100,
    115, 110, 110, 127, 115, 115, 127, 127, 120, 0, 0, 0,
};

// Bytes 0x000..0x17F are per-sound volumes and 0x180..0x2FF per-sound reverb.
u8 charSoundMix[768] = {
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

f32 scaledCharSoundFactor = 0.6f;

f32 lbl_3_data_8834[24] = {
    50.0f, 0.0f, 127.0f, 10.0f, 50.0f, 0.0f, 127.0f, 10.0f, 50.0f, 0.0f, 127.0f, 10.0f,
    50.0f, 0.0f, 127.0f, 10.0f, 100.0f, 0.0f, 127.0f, 10.0f, 100.0f, 0.0f, 127.0f, 10.0f,
};

u32 lbl_3_data_8894[6] = {1, 1, 1, 1, 97, 97};

f32 soundListenerParams[3] = {50.0f, 50.0f, 1.0f};

s16 ballInAirSoundParams[18] = {
    8192, 15104, 3, 45, 70, 0,
    8192, 16383, 1, 60, 127, 0,
    8192, 16383, 20, 165, 127, 0,
};

u8 coinSoundCooldownFrames[4] = {3, 3, 0, 0};

// Sound group and song. The songs are in another group in the demos, after three others.
#define CROWD_SEQUENCE(song) DEMO_VALUE(25, 29), DEMO_VALUE((song) + 3, song)

u16 crowdSequenceTable[58] = {
    CROWD_SEQUENCE(0), 0, CROWD_SEQUENCE(1), 1, CROWD_SEQUENCE(2), 2,
    CROWD_SEQUENCE(3), 3, CROWD_SEQUENCE(4), 4, CROWD_SEQUENCE(6), 5,
    CROWD_SEQUENCE(5), 6, CROWD_SEQUENCE(7), 7, CROWD_SEQUENCE(8), 8,
    CROWD_SEQUENCE(9), 9, CROWD_SEQUENCE(10), 10, CROWD_SEQUENCE(11), 11,
    CROWD_SEQUENCE(12), 12, CROWD_SEQUENCE(13), 13, CROWD_SEQUENCE(14), 14,
    CROWD_SEQUENCE(15), 15, CROWD_SEQUENCE(16), 16, CROWD_SEQUENCE(17), 17,
    CROWD_SEQUENCE(18), 18, 0,
};

u16 practiceSequenceTable[16] = {
    DEMO_VALUE(0, 54), DEMO_VALUE(0, 21), 0, 0, 5655, 6426, 7454, 7968,
    8739, 9258, 11052, 11566, 12081, 12851, 13365, 0,
};

StadiumEmitterDef stadiumEmitterDefs[17] = {
    {{-5000000, -4000000, 23000000}, 30000000, 0, 110, 30, {1, 0, 0, 0, 0, 0, 0}, 1},
    {{-5000000, 0, 19000000}, 40000000, 0, 127, 50, {1, 0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 6000000}, 8000000, 0, 90, 30, {1, 0, 0, 0, 0, 0, 0}, 16},
    {{0, 0, 0}, 20000000, 0, 90, 30, {1, 0, 0, 0, 0, 0, 64}, 32},
    {{-5000000, -1000000, 5000000}, 30000000, 0, 70, 10, {1, 0, 0, 0, 0, 0, 64}, 32},
    {{0, 0, 5000000}, 20000000, 0, 50, 15, {1, 0, 0, 0, 0, 0, 64}, 32},
    {{-5000000, 0, 19000000}, 40000000, 0, 90, 35, {1, 0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0}, 20000000, 0, 60, 40, {1, 0, 0, 0, 0, 0, 64}, 8},
    {{0, 0, 0}, 20000000, 0, 110, 90, {1, 0, 0, 0, 0, 0, 64}, 2},
    {{0, 0, 0}, 20000000, 0, 127, 100, {1, 0, 0, 0, 0, 0, 64}, 2},
    {{0, 0, 0}, 20000000, 0, 127, 100, {1, 0, 0, 0, 0, 0, 64}, 4},
    {{0, 0, 0}, 20000000, 0, 127, 100, {1, 0, 0, 0, 0, 0, 64}, 4},
    {{0, 0, 0}, 20000000, 0, 127, 100, {1, 0, 0, 0, 0, 0, 64}, 4},
    {{0, 0, 0}, 20000000, 0, 127, 100, {1, 0, 0, 0, 0, 0, 64}, 4},
    {{0, 0, 0}, 20000000, 0, 127, 100, {1, 0, 0, 0, 0, 0, 64}, 4},
    {{0, 0, 0}, 20000000, 0, 127, 0, {1, 0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0}, 20000000, 0, 127, 0, {1, 0, 0, 0, 0, 0, 0}, 1},
};

SND_FVECTOR listenerUpVector = {0.0f, -1.0f, 0.0f};

SND_FVECTOR emitterDefaultVelocity = {0.0f, 0.0f, 0.0f};


static inline int getPanFromWorldPos(f32 x, f32 y, f32 z) {
    int screenX;
    int screenY;
    int pan = SOUND_PAN_CENTER;

    if (audioFileDescriptors.soundMode == SND_OUTPUTMODE_STEREO) {
        projectWorldToScreen(&screenX, &screenY, TRUE, x, -y, z);
        if (screenX < 0) {
            pan = 0;
        } else if (screenX > 640) {
            pan = SOUND_PAN_RIGHT;
        } else {
            pan = 127.0f * ((f32)screenX / 640.0f);
        }
    }
    return pan;
}

static inline void playStadiumHazardSound(int sfx, int slot) {
    int stadiumID = g_d_GameSettings.StadiumID;
    SND_VOICEID voice = sndFXStartEx(stadiumHazardSoundIDBases[stadiumID] + sfx,
                                     g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                                         ? toyFieldHazardSoundMix[slot]
                                         : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + slot],
                                     SOUND_PAN_CENTER, 0);
    sndFXCtrl(voice, SND_MIDICTRL_REVERB,
              g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD
                  ? toyFieldHazardSoundMix[slot + 1]
                  : stadiumHazardSoundMix[stadiumID * HAZARD_SOUND_MIX_PER_STADIUM + slot + 1]);
}

// The reverb bytes for a character's sound codes live 0x180 bytes after
// charSoundMix in .data, in an otherwise unnamed foreign table.
#define CHAR_SOUND_REVERB_OFFSET 0x180

// .text:0x000906FC size:0x58 mapped:0x806CF790
void sound_relocateSoundTables(void) {
    s32* p;
    s32 base;
    s32 i;

    base = sound_crowd_EffectsStruct.seqDataBase;
    p = (s32*)base;

    for (i = 0; i < (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE ? 1 : 0x14); i++) {
        *p += base;
        p++;
    }

    sequenceTable = base;
}

// .text:0x00090674 size:0x88 mapped:0x806CF708
void sound_playSequence(int index) {
    SeqPlayEntry* entry = &((SeqPlayEntry*)crowdSequenceTable)[index];
    void** arrTable = (void**)sequenceTable;

    sound_crowd_EffectsStruct.musicSeq = sndSeqPlayEx(entry->sgid, entry->sid, arrTable[index], NULL, 0);
    sndSeqVolume(sequenceMix[index * 2], 0, sound_crowd_EffectsStruct.musicSeq, SND_SEQVOL_CONTINUE);
}

// .text:0x0009056C size:0x108
BOOL sound_playCrowdSequence(int index) {
    SeqPlayEntry* entry;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        entry = (SeqPlayEntry*)crowdSequenceTable + index;
    } else {
        entry = (SeqPlayEntry*)practiceSequenceTable + index;
    }

    if (sndSeqGetValid(sound_crowd_EffectsStruct.crowdSeq)) {
        sndSeqVolume(0, 0, sound_crowd_EffectsStruct.crowdSeq, SND_SEQVOL_STOP);
        return FALSE;
    }

    sound_crowd_EffectsStruct.crowdSeq =
        sndSeqPlayEx(entry->sgid, entry->sid, ((void**)sequenceTable)[index], NULL, 0);
    audioFileDescriptors.musicVolume = sequenceMix[index * 2];
    sndSeqVolume(sequenceMix[index * 2], 0, sound_crowd_EffectsStruct.crowdSeq, SND_SEQVOL_CONTINUE);
    return TRUE;
}

// .text:0x00090434 size:0x138
void sound_stopAllForExit(void) {
    int i;
    u32* slot;

    jukeboxCmd(JUKEBOX_CMD_STOP);
    jukeboxRemoveTrack(jukeboxGetCurrent());
    FADE_OUT_MUSIC(0);

    slot = (u32*)&sound_crowd_EffectsStruct;
    for (i = 0; i < 3; i++) {
        if (slot[i + 3] != -1) {
            sndFXKeyOff(slot[i + 3]);
            slot[i + 3] = -1;
        }
    }

    sound_removeEmittersAndListener();
}

// .text:0x000903B8 size:0x7C mapped:0x806CF44C
void sound_fadeOutMusic(void) {
    FADE_OUT_MUSIC(0xa0);
}

// .text:0x00090328 size:0x90 mapped:0x806CF3BC
void fadeOutMusicOverFrames(long frames) {
    if (frames < 0) {
        frames = 3000;
    }

    FADE_OUT_MUSIC(frames);
}

// .text:0x000902FC size:0x2C mapped:0x806CF390
void sound_resetVolume(void) {
    sndVolume(0, 10, 0xff);
}

// .text:0x00090294 size:0x68 mapped:0x806CF328
SND_VOICEID playSoundEffect(int soundNumber) {
    SND_VOICEID vid;

    vid = sndFXStartEx(soundNumber, soundEffectMixes[soundNumber - SOUND_EFFECT_MIX_FIRST_ID].volume, SOUND_PAN_CENTER, 0);
    sndFXCtrl(vid, SND_MIDICTRL_REVERB, soundEffectMixes[soundNumber - SOUND_EFFECT_MIX_FIRST_ID].reverb);
    return vid;
}

// .text:0x00090220 size:0x74 mapped:0x806CF2B4
SND_VOICEID playCharacterSound(int charID, int soundCode) {
    SND_VOICEID vid;
    u16 fid = soundCode + characterSoundIDBases[charID];
    u32 vol = charSoundMix[soundCode];
    u8 reverb = charSoundMix[CHAR_SOUND_REVERB_OFFSET + soundCode];

    vid = sndFXStartEx(fid, vol, SOUND_PAN_CENTER, 0);
    sndFXCtrl(vid, SND_MIDICTRL_REVERB, reverb);
    return vid;
}

static inline int applyCharSoundScale(int level) {
    level = level * scaledCharSoundFactor;
    return level;
}

// .text:0x00090150 size:0xD0 mapped:0x806CF1E4
SND_VOICEID playCharacterSoundScaled(int charID, int soundCode) {
    SND_VOICEID vid;
    u16 fid = soundCode + characterSoundIDBases[charID];
    int vol = applyCharSoundScale(charSoundMix[soundCode]);
    int reverb = applyCharSoundScale(charSoundMix[CHAR_SOUND_REVERB_OFFSET + soundCode]);

    vid = sndFXStartEx(fid, vol, SOUND_PAN_CENTER, 0);
    sndFXCtrl(vid, SND_MIDICTRL_REVERB, reverb);
    return vid;
}

// .text:0x00090064 size:0xEC mapped:0x806CF0F8
SND_VOICEID callSfx(int soundId) {
    int i;

    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        OSPanic("m_sound.c", DEMO_VALUE(0x41C, 0x402), "no mini game");
    }

    for (i = 0; i < MINIGAME_SOUND_ID_COUNT; i++) {
        if (soundId == minigameSoundIDs[i]) {
            break;
        }
    }

    if (i == MINIGAME_SOUND_ID_COUNT) {
        OSPanic("m_sound.c", DEMO_VALUE(0x427, 0x40D), "no entry mini_se_no");
    }

    return sndFXStartEx((u16)soundId, minigameSoundVolumes[i], SOUND_PAN_CENTER, 0);
}

// .text:0x0008FF5C size:0x108 mapped:0x806CEFF0
SND_VOICEID playSoundEffectAtPosition(int soundNumber, f32 x, f32 y, f32 z) {
    SND_VOICEID vid;
    int screenX;
    int screenY;
    int pan = SOUND_PAN_CENTER;

    if (audioFileDescriptors.soundMode == SND_OUTPUTMODE_STEREO) {
        projectWorldToScreen(&screenX, &screenY, TRUE, x, -y, z);
        if (screenX < 0) {
            pan = 0;
        } else if (screenX > 640) {
            pan = SOUND_PAN_RIGHT;
        } else {
            pan = 127.0f * ((f32)screenX / 640.0f);
        }
    }

    vid = sndFXStartEx(soundNumber, soundEffectMixes[soundNumber - SOUND_EFFECT_MIX_FIRST_ID].volume, pan, 0);
    sndFXCtrl(vid, SND_MIDICTRL_REVERB, soundEffectMixes[soundNumber - SOUND_EFFECT_MIX_FIRST_ID].reverb);
    return vid;
}

// .text:0x0008FF18 size:0x44 mapped:0x806CEFAC
void initializeSounds(void) {
    sound_crowd_EffectsStruct._0C = -1;
    lbl_3_bss_1780[0] = -1;
    sound_crowd_EffectsStruct.crowdBuildUpVoice = -1;
    sound_crowd_EffectsStruct.crowdCheerVoice = -1;
    sound_crowd_EffectsStruct.ballInAirVoice = -1;
    sound_crowd_EffectsStruct.batterChargeVoice = -1;
    sound_crowd_EffectsStruct.musicStoppingInd = 0;
    sound_crowd_EffectsStruct.musicSeq = -1;
    sound_crowd_EffectsStruct.crowdSeq = -1;
    sound_crowd_EffectsStruct.fadeInStarted = FALSE;
#if VERSION >= VERSION_JP // the demos never count down to the stadium music
    sound_crowd_EffectsStruct.stadiumMusicResumeFrames = 0;
#endif
}

// .text:0x0008FC80 size:0x298 mapped:0x806CED14
void adjustBallSoundEffectBasedOnHeight(void) {
    SND_VOICEID vid;
    int height;
    int clamped;
    int pitch;
    f32 ratio;
    u8 mode = g_GameLogic.secondaryGameMode;

    if (!((mode != SECONDARY_GAME_MODE_NONE && (u8)(mode - SECONDARY_GAME_MODE_PRACTICE_PITCHING) > 4 && mode != SECONDARY_GAME_MODE_FREE_FIELDING) ||
        (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE &&
         (g_Practice.pauseMenuActive != 0 || g_Practice.tutorialState == TUTORIAL_STATE_LOADING)) ||
        g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL ||
        !(g_Ball.ballPosition.y > 3.0f) || !(g_Ball.maxYOfHit > 8.0f) ||
        (g_Ball.ballPosition.y < 6.0f && g_Ball.physicsSubstruct.velocity.y < 0.0f) ||
        g_Ball.wallHitCount != 0 || g_Ball.ballCughtByPlantInd != 0 || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE ||
        (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED || (u16)(g_Ball.AtBat_ContactResult - BALL_RESULT_TYPE_FIELDED) <= 1))) {
        if (sound_crowd_EffectsStruct.ballInAirVoice == -1) {
            vid = playSoundEffect(SFX_BALL_IN_AIR);
            sound_crowd_EffectsStruct.ballInAirVoice = vid;
            sndFXCtrl(vid, SND_MIDICTRL_VOLUME, (u8)ballInAirSoundParams[4]);
        }
        height = (int)g_Ball.ballPosition.y;
        clamped = height;
        if (height > ballInAirSoundParams[3]) {
            clamped = ballInAirSoundParams[3];
        }
        clamped -= ballInAirSoundParams[2];
        ratio = (f32)clamped / (f32)(ballInAirSoundParams[3] - ballInAirSoundParams[2]);
        pitch = ballInAirSoundParams[0] + (int)(ratio * (f32)(ballInAirSoundParams[1] - ballInAirSoundParams[0]));
        sndFXCtrl14(sound_crowd_EffectsStruct.ballInAirVoice, SND_MIDICTRL_PITCHBEND, (u16)pitch);
    } else {
        if (sound_crowd_EffectsStruct.ballInAirVoice != -1) {
            sndFXKeyOff(sound_crowd_EffectsStruct.ballInAirVoice);
            sound_crowd_EffectsStruct.ballInAirVoice = -1;
        }
    }
}

// .text:0x0008FC0C size:0x74 mapped:0x806CECA0
void stopCrowdReactionSounds(void) {
    sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_QUIET;

    if (sound_crowd_EffectsStruct.crowdBuildUpVoice != -1) {
        sndFXKeyOff(sound_crowd_EffectsStruct.crowdBuildUpVoice);
        sound_crowd_EffectsStruct.crowdBuildUpVoice = -1;
    }

    if (sound_crowd_EffectsStruct.crowdCheerVoice != -1) {
        sndFXKeyOff(sound_crowd_EffectsStruct.crowdCheerVoice);
        sound_crowd_EffectsStruct.crowdCheerVoice = -1;
    }
}

// .text:0x0008F21C size:0x9F0 mapped:0x806CE2B0
void updateCrowdSounds(void) {
    BOOL stopVoices = FALSE;
    BOOL crowdStadium;
    BOOL playHit;
    u8 lastState;
    int i;
    u32* slot;
    s16 result;

    crowdStadium = (g_d_GameSettings.StadiumID == STADIUM_ID_BOWSERS_CASTLE ||
                    g_d_GameSettings.StadiumID == STADIUM_ID_WARIO_PALACE ||
                    g_d_GameSettings.StadiumID == STADIUM_ID_YOHSI_PARK ||
                    g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE)
                       ? TRUE
                       : FALSE;

    if (crowdStadium) {
        if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
            for (i = 1; i < 4; i++) {
                if (sound_crowd_EffectsStruct.crowdReactionStage <= CROWD_REACTION_BUILD_UP &&
                    g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                    stopVoices = TRUE;
                    goto checkStop;
                }
            }
        }

        if (g_Ball.framesSinceHit <= 0) {
            return;
        }

        if ((g_Ball.ballInitialHitDoneInd != 0 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED &&
             g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && sound_crowd_EffectsStruct.crowdReactionStage < CROWD_REACTION_CHEER) ||
            (g_Runners[0].runnerStatus == RUNNER_STATUS_ON_FIELD &&
             g_Runners[0].currentBase != 0 && g_Runners[0].forceOutCd == 0 &&
             (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED ||
              g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED) &&
             g_BallsStrikesOuts.outs == g_BallsStrikesOuts.storedOuts)) {
            sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_CHEER;
            if (sound_crowd_EffectsStruct.crowdCheerVoice == -1) {
                sound_crowd_EffectsStruct.crowdCheerVoice = sndFXStartEx(SFX_CROWD_CHEER, 0, SOUND_PAN_CENTER, 0);
                if (g_Stats.replayInd == 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
                    playSoundEffect(SFX_CROWD_CHEER_EXTRA);
                }
            }
        }
        return;
    }

    if (g_GameLogic.gameStatus == GAME_STATUS_INNING_TRANSITION) {
        stopVoices = TRUE;
    } else if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
        if (g_Ball.pitchHangtimeCounter == 10) {
            for (i = 1; i < 4; i++) {
                if (g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                    g_Runners[i].steal_forcedBaseToGoToOnWalk != STEAL_FORCED_BASE_NONE) {
                    if (sound_crowd_EffectsStruct.crowdBuildUpVoice == -1) {
                        sound_crowd_EffectsStruct.crowdBuildUpVoice = playSoundEffect(SFX_CROWD_BUILD_UP);
                    }
                    break;
                }
            }
        }
    } else if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
        for (i = 1; i < 4; i++) {
            lastState = sound_crowd_EffectsStruct.crowdReactionStage;
            if (lastState == CROWD_REACTION_QUIET &&
                ((g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD &&
                  g_Runners[i].baseStandingOn > i) ||
                 g_Runners[i].runnerStatus == RUNNER_STATUS_SCORED_DURING_PLAY)) {
                sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_BUILD_UP;
                if (sound_crowd_EffectsStruct.crowdBuildUpVoice == -1) {
                    sound_crowd_EffectsStruct.crowdBuildUpVoice = playSoundEffect(SFX_CROWD_BUILD_UP);
                }
            } else if (lastState <= CROWD_REACTION_BUILD_UP &&
                       g_Runners[i].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY) {
                sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_CHEER;
                playSoundEffect(SFX_CROWD_RUNNER_OUT);
                stopVoices = TRUE;
                break;
            }
        }
    } else if (g_Ball.framesSinceHit > 0) {
        if (g_Ball.framesSinceHit > 20 && sound_crowd_EffectsStruct.crowdReactionStage == CROWD_REACTION_QUIET) {
            sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_BUILD_UP;
            if (g_Batter.isBunting != 0) {
                if (g_RunningLogic.runnersAtStartOfPlayMask == 1 || (g_RunningLogic.runnersAtStartOfPlayMask & 0x1000)) {
                    if (sound_crowd_EffectsStruct.crowdBuildUpVoice == -1) {
                        sound_crowd_EffectsStruct.crowdBuildUpVoice = playSoundEffect(SFX_CROWD_BUILD_UP);
                    }
                }
            } else if (g_Ball.Hit_HorizontalPower > 0x96 &&
                       (g_Ball.Hit_VerticalAngle > 0xF80 || g_Ball.Hit_VerticalAngle < 0x200) &&
                       g_Ball.Hit_HorizontalAngle > 0x80 && g_Ball.Hit_HorizontalAngle < 0x780) {
                if (sound_crowd_EffectsStruct.crowdBuildUpVoice == -1) {
                    sound_crowd_EffectsStruct.crowdBuildUpVoice = playSoundEffect(SFX_CROWD_BUILD_UP);
                }
            }
        }

        if ((g_Ball.ballInitialHitDoneInd != 0 && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED &&
             g_Ball.ballZoneAwayFromHome >= BALL_ZONE_OF_MID && sound_crowd_EffectsStruct.crowdReactionStage < CROWD_REACTION_CHEER) ||
            (g_Runners[0].runnerStatus == RUNNER_STATUS_ON_FIELD &&
             g_Runners[0].currentBase != 0 && g_Runners[0].forceOutCd == 0 &&
             (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED ||
              g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FIELDED) &&
             g_BallsStrikesOuts.outs == g_BallsStrikesOuts.storedOuts)) {
            sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_CHEER;
            if (sound_crowd_EffectsStruct.crowdCheerVoice == -1) {
                sound_crowd_EffectsStruct.crowdCheerVoice = playSoundEffect(SFX_CROWD_CHEER);
                if (g_Stats.replayInd == 0 && g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
                    playSoundEffect(SFX_CROWD_CHEER_EXTRA);
                }
            }
        }

        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && sound_crowd_EffectsStruct.crowdReactionStage < CROWD_REACTION_HOME_RUN_OR_FOUL) {
            sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_HOME_RUN_OR_FOUL;
            if (sound_crowd_EffectsStruct.crowdCheerVoice == -1) {
                sound_crowd_EffectsStruct.crowdCheerVoice = playSoundEffect(SFX_CROWD_CHEER);
            }
        }

        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL && sound_crowd_EffectsStruct.crowdReactionStage < CROWD_REACTION_HOME_RUN_OR_FOUL) {
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_FOUL_BALL) {
                if (g_Ball.matchFramesAndBallAngle.ballOverWallFrames == 30) {
                    sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_HOME_RUN_OR_FOUL;
                    stopVoices = TRUE;
                    if (foul_isBallWithin3mFair(g_Ball.deadballLastLoc.x, g_Ball.deadballLastLoc.z)) {
                        playSoundEffect(SFX_CROWD_RUNNER_OUT);
                    }
                }
            } else if (g_Ball.framesSinceBallHitGroundOrWasCaught == 30) {
                sound_crowd_EffectsStruct.crowdReactionStage = CROWD_REACTION_HOME_RUN_OR_FOUL;
                stopVoices = TRUE;
                if (foul_isBallWithin3mFair(g_Ball.landingSpotLocation.x, g_Ball.landingSpotLocation.z)) {
                    if (g_Ball.ballZoneAwayFromHome == BALL_ZONE_OF_DEEP ||
                        (g_Ball.Hit_HorizontalPower > 0x96 &&
                         (g_Ball.Hit_VerticalAngle > 0xFC0 || g_Ball.Hit_VerticalAngle < 0x200))) {
                        playSoundEffect(SFX_CROWD_BATTER_OUT);
                    }
                }
            }
        }

        if (g_Runners[0].runnerStatus == RUNNER_STATUS_OUT_DURING_PLAY &&
            g_Runners[0].framesSinceOut == 20 && g_Scores.runsScoredThisPlay == 0 &&
            !(g_Runners[3].runnerStatus == RUNNER_STATUS_ON_FIELD &&
              g_Runners[3].fractionalBasesRan > 3.5f)) {
            playHit = FALSE;
            result = storedInningInfo.abResultTemporary;
            if (result == DETAILED_RESULT_GROUND_OUT || result == DETAILED_RESULT_GROUND_BALL_DOUBLE_PLAY || result == DETAILED_RESULT_GROUND_BALL_TRIPLE_PLAY) {
                playHit = TRUE;
            }
            if (result == DETAILED_RESULT_FLY_OUT) {
                if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT || foul_checkIfFoul(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
                    playHit = TRUE;
                }
            }
            if (storedInningInfo.abResultTemporary == DETAILED_RESULT_LINE_OUT) {
                if (g_Ball.ballZoneAwayFromHome <= BALL_ZONE_IF_DIRT && g_Ball.Hit_HorizontalPower > 0xB4) {
                    playHit = TRUE;
                }
            }
            if (playHit) {
                stopVoices = TRUE;
                playSoundEffect(SFX_CROWD_BATTER_OUT);
            }
        }
    }

// The jump leaves the loop over the runners and skips the return after it.
checkStop:
    if (stopVoices) {
        if (sound_crowd_EffectsStruct.crowdBuildUpVoice != -1) {
            sndFXKeyOff(sound_crowd_EffectsStruct.crowdBuildUpVoice);
            sound_crowd_EffectsStruct.crowdBuildUpVoice = -1;
        }
        if (sound_crowd_EffectsStruct.crowdCheerVoice != -1) {
            sndFXKeyOff(sound_crowd_EffectsStruct.crowdCheerVoice);
            sound_crowd_EffectsStruct.crowdCheerVoice = -1;
        }
    }

    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        slot = (u32*)&sound_crowd_EffectsStruct;
        for (i = 0; i < 3; i++) {
            if (slot[i + 3] != -1) {
                sndFXKeyOff(slot[i + 3]);
                slot[i + 3] = -1;
            }
        }
    }
}

// .text:0x0008F1C8 size:0x54 mapped:0x806CE25C
void sound_initMatchSound(void) {
    sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_NONE;
    sound_crowd_EffectsStruct.prevTrack = MUSIC_TRACK_NONE;
    sound_crowd_EffectsStruct._29 = 0;
    sound_crowd_EffectsStruct.musicFadeState = MUSIC_FADE_NONE;
#if VERSION >= VERSION_JP // the demos have no queue of stream commands
    streamCommandQueue = (StreamCommandQueue*)insertSceneTask(processStreamCommandQueue, 0);
#endif
}

// .text:0x0008DA80 size:0x1748 mapped:0x806CCB14

void soundControl(void) {
    int track = MUSIC_TRACK_NONE;
    BOOL hold = FALSE;
    BOOL paused;
    u8 result;
    s16 trackId;
    u8 status;
    u8 replay;
    u8 pauseState;
    s8 roster;
    u8 minigamesEnabled;

    switch (g_d_GameSettings.GameModeSelected) {
    case GAME_TYPE_PRACTICE:
#if VERSION >= VERSION_JP // the demos wait for the game start movie in practice too
        if (g_Practice.tutorialState == TUTORIAL_STATE_LOADING && g_Practice.practiceState == 0) {
            setStadiumSoundReverb(g_d_GameSettings.StadiumID);
        }
        break;
#else
        if (g_Practice.tutorialState != TUTORIAL_STATE_LOADING || g_Practice.practiceState != 0) {
            break;
        }
        /* fall through */
#endif
    default:
        if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE &&
            g_GameLogic.framesInGameStatus == 1) {
            setStadiumSoundReverb(g_d_GameSettings.StadiumID);
        }
        break;
    }

    if (g_GameLogic.framesOfExitingToMenu != 0) {
        return;
    }
    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_CHAMPIONSHIP) {
        return;
    }
    if (status == GAME_STATUS_MVP_END_GAME && !g_d_GameSettings.minigamesEnabled) {
        return;
    }

#if VERSION >= VERSION_JP // the demos never count down to the stadium music
    if (sound_crowd_EffectsStruct.stadiumMusicResumeFrames != 0 && status == GAME_STATUS_DEFAULT) {
        sound_crowd_EffectsStruct.stadiumMusicResumeFrames--;
    }
#endif
    sound_updateFrame();

    if (audioFileDescriptors.enableMusic == 0) {
        if (sound_crowd_EffectsStruct.musicSeq != -1) {
            if (sndSeqGetValid(sound_crowd_EffectsStruct.musicSeq)) {
                sndSeqVolume(0, 0, sound_crowd_EffectsStruct.musicSeq, SND_SEQVOL_STOP);
            }
            sound_crowd_EffectsStruct.musicSeq = -1;
        }
        return;
    }

    sound_crowd_EffectsStruct.prevTrack = sound_crowd_EffectsStruct.currentTrack;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        status = g_GameLogic.secondaryGameMode;
        if (status == SECONDARY_GAME_MODE_PRACTICE_MENU ||
            status == SECONDARY_GAME_MODE_RETURN_TO_MENU ||
            status == SECONDARY_GAME_MODE_LOAD_PRACTICE_SCREEN) {
            track = MUSIC_TRACK_NONE;
            goto pick;
        }
        if (g_Practice.tutorialState == TUTORIAL_STATE_LOADING) {
            track = MUSIC_TRACK_NONE;
            goto pick;
        }
        if (g_Practice.pauseMenuActive != 0) {
            pauseState = pauseControl.state;
            // States 6 to 9: the practice menu and the character select, with their fades (no music).
            if (pauseState == PRACTICE_PAUSE_STATE_PRACTICE_MENU_FADE || (u8)(pauseState - PRACTICE_PAUSE_STATE_PRACTICE_MENU) <= 1 ||
                pauseState == PRACTICE_PAUSE_STATE_CHARACTER_SELECT) {
                track = MUSIC_TRACK_NONE;
                goto pick;
            }
        }
        if (g_Practice.completionMenuActive != 0) {
            pauseState = pauseControl.state;
            if (pauseState == PRACTICE_COMPLETION_STATE_PRACTICE_MENU_FADE || pauseState == PRACTICE_COMPLETION_STATE_PRACTICE_MENU) {
                track = MUSIC_TRACK_NONE;
                goto pick;
            }
        }
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_FREEPLAY) {
            if (g_GameLogic.gameStatus != GAME_STATUS_GAME_START_MOVIE) {
                goto common;
            }
            return;
        }
        track = MUSIC_TRACK_STADIUM;
        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && status != SECONDARY_GAME_MODE_PRACTICE_PITCHING) {
            track = MUSIC_TRACK_GAME_START;
            goto common;
        }
        goto pick;
    }

    minigamesEnabled = g_d_GameSettings.minigamesEnabled;
    if (minigamesEnabled != 0 && g_GameLogic.gameStatus == GAME_STATUS_MINIGAME_READY) {
        track = MUSIC_TRACK_NONE;
        goto pick;
    }

    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_0x27 || status == GAME_STATUS_0x24 || status == GAME_STATUS_MINIGAME_POST_MENU) {
        roster = g_Minigame.soloPlayerSlot;
        if (roster >= 0 && g_Minigame.grandPrixInd != 0) {
            if (status == GAME_STATUS_MINIGAME_POST_MENU) {
                return;
            }
            if (status == GAME_STATUS_0x24) {
                if (g_GameLogic.framesInGameStatus != 1) {
                    return;
                }
                queueSceneMusic(-1);
                return;
            }
            if (g_Minigame.playerSlots.rank[roster] == 1 && g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
                track = MUSIC_TRACK_CHALLENGE_MINIGAME_WON;
            } else {
                track = MUSIC_TRACK_CHALLENGE_MINIGAME_LOST;
            }
            goto pick;
        }
    }

    if (minigamesEnabled != 0 &&
        (status == GAME_STATUS_MVP_END_GAME || status == GAME_STATUS_0x24 ||
         g_GameLogic.gameStatusStep == 8 || status == GAME_STATUS_MINIGAME_POST_MENU ||
         status == GAME_STATUS_0x27 || status == GAME_STATUS_0x26)) {
        if (status == GAME_STATUS_MVP_END_GAME || status == GAME_STATUS_0x24 ||
            status == GAME_STATUS_MINIGAME_POST_MENU || status == GAME_STATUS_0x26 ||
            status == GAME_STATUS_0x27) {
            if (status == GAME_STATUS_MINIGAME_POST_MENU) {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                    pauseState = pauseControl.state;
                    if (pauseState == POST_TOY_FIELD_STATE_QUIT || pauseState == POST_TOY_FIELD_STATE_LEAVE_FADE || pauseState == POST_TOY_FIELD_STATE_LEAVE) {
                        goto fadeOutShort;
                    }
                } else {
                    pauseState = pauseControl.state;
                    if (pauseState == POST_MINIGAME_STATE_QUIT || (u8)(pauseState - POST_MINIGAME_STATE_LEAVE_FADE) <= 1) {
                        goto fadeOutShort;
                    }
                }
            }
#if VERSION >= VERSION_JP // the demos stop the music in two steps of this status and pick a track in the others
            if (status == GAME_STATUS_0x26) {
                return;
            }
#else
            if (status == GAME_STATUS_0x26) {
                if (g_GameLogic.gameStatusStep == 6 || g_GameLogic.gameStatusStep == 7) {
                    goto fadeOutShort;
                }
            }
#endif
            if (!g_d_GameSettings.exhibitionMatchInd) {
#if VERSION >= VERSION_US
                if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY ||
                    g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BARREL_BATTER) {
                    if (g_Minigame.winLossResult == 1) {
                        track = MUSIC_TRACK_CHALLENGE_MINIGAME_WON;
                    } else {
                        track = MUSIC_TRACK_CHALLENGE_MINIGAME_LOST;
                    }
                } else
#endif
                {
                    roster = g_Minigame.soloPlayerSlot;
                    if (g_Minigame.playerSlots.rank[roster] == 1 &&
                        g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
                        track = MUSIC_TRACK_CHALLENGE_MINIGAME_WON;
                    } else {
                        track = MUSIC_TRACK_CHALLENGE_MINIGAME_LOST;
                    }
                }
            } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
                roster = g_Minigame.soloPlayerSlot;
                if (roster >= 0) {
                    if (g_Minigame.playerSlots.rank[roster] == 1 &&
                        g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
                        track = MUSIC_TRACK_MINIGAME_WON;
                    } else {
                        track = MUSIC_TRACK_MINIGAME_LOST;
                    }
                } else {
                    track = MUSIC_TRACK_MINIGAME_WON;
                }
#if VERSION >= VERSION_JP // the demos make no difference between one player and several
            } else if (g_Minigame.multiPlayerInd != 0) {
                if (g_Minigame.grandPrixInd != 0 && g_Minigame.humanPlayerCount == 1) {
                    roster = g_Minigame.soloPlayerSlot;
                    if (g_Minigame.playerSlots.rank[roster] == 1 &&
                        g_Minigame.challenge_minigame_haven_tWonYetIndicator == 0) {
                        track = MUSIC_TRACK_MINIGAME_WON;
                    } else {
                        track = MUSIC_TRACK_MINIGAME_LOST;
                    }
                } else if (g_Minigame.challenge_minigame_haven_tWonYetIndicator != 0) {
                    track = MUSIC_TRACK_MINIGAME_LOST;
                } else {
                    track = MUSIC_TRACK_MINIGAME_WON;
                }
#endif
            } else if (g_Minigame.soloMinigameDifficulty == MINIGAME_DIFFICULTY_SOLO_NON_CHALLENGE
#if VERSION >= VERSION_JP // the demos do not check for a grand prix
                       && g_Minigame.grandPrixInd == 0
#endif
            ) {
                if (g_GameLogic.framesInGameStatus == 0) {
                    return;
                }
                if (g_Minigame.newRecordRank == 1) {
                    track = MUSIC_TRACK_NEW_RECORD_FIRST_PLACE;
                } else if (g_Minigame.newRecordRank != 0) {
                    track = MUSIC_TRACK_NEW_RECORD;
                } else {
                    track = MUSIC_TRACK_MINIGAME_LOST;
                }
#if VERSION >= VERSION_JP // in the demos only Bob-omb Derby and Barrel Batter can end with the music for a loss
            } else if (g_Minigame.winLossResult == 1) {
                track = MUSIC_TRACK_MINIGAME_WON;
            } else {
                track = MUSIC_TRACK_MINIGAME_LOST;
            }
#else
            } else {
                switch (g_Minigame.GameMode_MiniGame) {
                case MINI_GAME_ID_BOBOMB_DERBY:
                case MINI_GAME_ID_BARREL_BATTER:
                    if (g_Minigame.winLossResult == 0) {
                        track = MUSIC_TRACK_MINIGAME_LOST;
                    } else {
                        track = MUSIC_TRACK_MINIGAME_WON;
                    }
                    break;
                case MINI_GAME_ID_WALLBALL:
                case MINI_GAME_ID_CHAINCHOMP_SPRINT:
                case MINI_GAME_ID_PIRANHA_PANIC:
                case MINI_GAME_ID_STAR_DASH:
                    track = MUSIC_TRACK_MINIGAME_WON;
                    break;
                }
            }
#endif
            goto pick;
        }
        if (g_GameLogic.gameStatusStep == 8) {
            sndSeqLoop(sound_crowd_EffectsStruct.crowdSeq, 0);
        }
    } else if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        if (status >= GAME_STATUS_0x1B) {
            track = MUSIC_TRACK_NONE;
        } else if (status == GAME_STATUS_GAME_START_MOVIE) {
            track = MUSIC_TRACK_MINIGAME_START;
        } else {
            // BUG: track is still MUSIC_TRACK_NONE here, so this reads the byte two before sequenceMix.
#ifdef __MWERKS__
            sndSeqVolume(sequenceMix[track * 2], 0xF, sound_crowd_EffectsStruct.musicSeq, SND_SEQVOL_CONTINUE);
#else
            // The byte there is near the end of toyFieldSoundEffectReverb, and it is 0.
            sndSeqVolume(0, 0xF, sound_crowd_EffectsStruct.musicSeq, SND_SEQVOL_CONTINUE);
#endif
            if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_STAR_DASH) {
                if ((s8)g_Minigame.starDashStarHolder >= 0) {
                    hold = TRUE;
                    if (g_Minigame.pauseInd != 0) {
                        sndFXKeyOff(sound_crowd_EffectsStruct.musicSeq);
                    } else if (sound_crowd_EffectsStruct.currentTrack == MUSIC_TRACK_STAR_DASH_STAR_HELD) {
                        if (sndFXCheck(sound_crowd_EffectsStruct.musicSeq) == -1) {
                            sound_crowd_EffectsStruct.musicSeq = callSfx(SFX_MINI_STAR_HELD_MUSIC);
                        }
                    }
                    track = MUSIC_TRACK_STAR_DASH_STAR_HELD;
                } else {
                    if (sndFXCheck(sound_crowd_EffectsStruct.musicSeq) != -1) {
                        sndFXKeyOff(sound_crowd_EffectsStruct.musicSeq);
                    }
                    track = MUSIC_TRACK_STADIUM;
                }
            } else {
                track = MUSIC_TRACK_STADIUM;
            }
            if (g_Minigame.pauseInd != 0) {
                pauseState = pauseControl.state;
                if (pauseState == MINIGAME_PAUSE_STATE_EXIT || pauseState == MINIGAME_PAUSE_STATE_QUIT) {
                    track = MUSIC_TRACK_NONE;
                } else {
                    jukeboxSetVolume(streamVolumes[g_d_GameSettings.StadiumID * 2 + 1], streamVolumes[g_d_GameSettings.StadiumID * 2 + 1]);
                }
            } else {
                jukeboxSetVolume(streamVolumes[g_d_GameSettings.StadiumID * 2], streamVolumes[g_d_GameSettings.StadiumID * 2]);
            }
        }
        goto pick;
    } else if (minigamesEnabled != 0) {
        if (status == GAME_STATUS_MINIGAME_POST_MENU || status == GAME_STATUS_PAUSED ||
            status == GAME_STATUS_HOW_TO_PLAY_SCREEN || g_Minigame.toyField_allPanelsBonusState != 0) {
            if (sound_crowd_EffectsStruct.prevTrack != MUSIC_TRACK_NONE) {
                jukeboxSetVolume(streamVolumes[STREAM_ID_TOY_FIELD * 2 + 1], streamVolumes[STREAM_ID_TOY_FIELD * 2 + 1]);
            }
            sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_NONE;
            return;
        }
        jukeboxSetVolume(streamVolumes[STREAM_ID_TOY_FIELD * 2], streamVolumes[STREAM_ID_TOY_FIELD * 2]);
        if (g_GameLogic.gameStatus >= GAME_STATUS_0x1B) {
            return;
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_GAME_START_MOVIE) {
            track = MUSIC_TRACK_GAME_START;
        } else {
            track = MUSIC_TRACK_STADIUM;
        }
        goto pick;
    }

    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_GAME_START_MOVIE && g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE) {
        track = MUSIC_TRACK_GAME_START;
        goto pick;
    }
    if (status == GAME_STATUS_END_OF_GAME) {
        track = MUSIC_TRACK_GAME_END;
        goto pick;
    }
    if (status == GAME_STATUS_INNING_TRANSITION) {
        track = MUSIC_TRACK_INNING_CHANGE;
        goto pick;
    }
    if (status == GAME_STATUS_TRANSITION) {
        track = MUSIC_TRACK_NONE;
        hold = TRUE;
        if (g_BallsStrikesOuts.outs != OUTS_PER_HALF_INNING && g_Stats.replayPending == REPLAY_PENDING_NONE) {
            if (g_Pitcher.walkedInRunInd != 0) {
                playSoundEffect(SFX_RUN_SCORED);
            } else if (g_GameLogic.EventTriggers_EndOfGame == 0) {
                playSoundEffect(SFX_NEXT_BATTER);
            }
        }
        goto pick;
    }

common: // goto from the practice branch: skips the minigame branches
    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        if (pauseControl.screen == PAUSE_SCREEN_LOADING) {
            goto pick;
        }
        if (sound_crowd_EffectsStruct.currentTrack != MUSIC_TRACK_STADIUM) {
            sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_STADIUM;
            sound_crowd_EffectsStruct.prevTrack = MUSIC_TRACK_STADIUM;
            queueSceneMusic(0);
        }
    }

    replay = g_Stats.replayInd;
    if (replay != 0) {
        track = MUSIC_TRACK_REPLAY;
        if (g_Stats.replayPending == REPLAY_PENDING_SKIP_FADE_OUT) {
            track = MUSIC_TRACK_NONE;
            hold = TRUE;
        }
        if (g_Stats.playFrameCounter > g_Stats.recordedFrames - DEMO_VALUE(12, 30)) {
            track = MUSIC_TRACK_NONE;
            hold = TRUE;
        }
        goto pick;
    }

    status = g_GameLogic.gameStatus;
    if (status == GAME_STATUS_HOMERUN_END) {
        track = MUSIC_TRACK_HOME_RUN_END;
        goto pick;
    }
    if (status == GAME_STATUS_TRANSITION_PREPARE_NEXT_PLAY || status == GAME_STATUS_DEFAULT) {
        return;
    }
    if (hugeAnimStruct.loadSlots[0].state != 0) {
        return;
    }
    if (hugeAnimStruct.loadSlots[1].state != 0) {
        return;
    }

    if (!g_d_GameSettings.exhibitionMatchInd && scoutState.scoutMissionID != SCOUT_MISSION_NONE) {
        if (status == GAME_STATUS_STAR_CHANCE_VS) {
            if (g_GameLogic.pausesThisAtBat[g_GameLogic.teamFielding] == 0) {
                sound_crowd_EffectsStruct.scoutMissionMusicState = SCOUT_MUSIC_STAR_CHANCE_VS;
                track = MUSIC_TRACK_SCOUT_MISSION_VS;
                goto pick;
            }
        }
        if (sound_crowd_EffectsStruct.scoutMissionMusicState == SCOUT_MUSIC_NONE) {
            if (status == GAME_STATUS_AT_BAT && g_GameLogic.pausesThisAtBat[g_GameLogic.teamFielding] == 0) {
                sound_crowd_EffectsStruct.scoutMissionMusicState = SCOUT_MUSIC_AT_BAT;
                track = MUSIC_TRACK_SCOUT_MISSION_AT_BAT;
                goto pick;
            }
        } else if (sound_crowd_EffectsStruct.scoutMissionMusicState == SCOUT_MUSIC_AT_BAT) {
            if (g_MatchHudState[MATCH_HUD_SCOUT_MISSION] != 0) {
                sound_crowd_EffectsStruct.scoutMissionMusicState = SCOUT_MUSIC_AT_BAT;
                track = MUSIC_TRACK_SCOUT_MISSION_AT_BAT;
                goto pick;
            }
        }
        if ((status == GAME_STATUS_AT_BAT || status == GAME_STATUS_LIVE_BALL) && replay == 0) {
            if (scoutState.scoutResult == SCOUT_RESULT_FAILED) {
                if (g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
                    track = MUSIC_TRACK_SCOUT_MISSION_FAILED;
#if VERSION >= VERSION_JP // the demos never count down to the stadium music
                    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
                        sound_crowd_EffectsStruct.stadiumMusicResumeFrames = 2;
                    }
#endif
                    goto pick;
                }
            } else if (scoutState.scoutResult == SCOUT_RESULT_SUCCEEDED) {
                if (g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN) {
                    track = MUSIC_TRACK_SCOUT_MISSION_WON;
#if VERSION >= VERSION_JP // the demos never count down to the stadium music
                    if (g_FieldingLogic.liveBallReason != PICKOFF_STEAL_CODE_NONE) {
                        sound_crowd_EffectsStruct.stadiumMusicResumeFrames = 2;
                    }
#endif
                    goto pick;
                }
            }
        }
    }

    if (status == GAME_STATUS_STAR_CHANCE_VS && g_GameLogic.playOverInd != 0) {
        track = MUSIC_TRACK_STAR_CHANCE_VS;
    } else if (status == GAME_STATUS_BATTER_CELEBRATION) {
        track = MUSIC_TRACK_BATTER_CELEBRATION;
    } else if (status == GAME_STATUS_STAR_CHANCE_VS && g_CamScriptContext.script->sceneId == CAM_SCENE_STAR_CHANCE_MATCHUP_SPLIT &&
        g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        g_CamScriptContext.script->sceneId = CAM_SCENE_UNUSED0;
        sound_crowd_EffectsStruct.keepVsScreenTrack = 1;
        track = MUSIC_TRACK_STAR_CHANCE_CUTSCENE;
    } else if (sound_crowd_EffectsStruct.keepVsScreenTrack != 0) {
        if (sound_crowd_EffectsStruct.musicStopDelay == 0) {
            sound_crowd_EffectsStruct.keepVsScreenTrack = 0;
        }
        track = MUSIC_TRACK_STAR_CHANCE_CUTSCENE;
    } else if (cutsceneStateStorage.activeInd != 0 && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN &&
        g_CamScriptContext.script->sceneId != CAM_SCENE_UNUSED0) {
        track = MUSIC_TRACK_CUTSCENE;
    } else {
        if (status == GAME_STATUS_HOMERUN_END) {
            return;
        }

        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN) {
            if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
                track = MUSIC_TRACK_GAME_START;
            } else {
                track = MUSIC_TRACK_HOME_RUN;
                goto pick;
            }
        }

        if (sound_crowd_EffectsStruct.musicFadeState == MUSIC_FADE_OUT && sound_crowd_EffectsStruct.musicFadeFrames != 0) {
#if VERSION >= VERSION_JP // the demos lower the volume in the last frame too
            sound_crowd_EffectsStruct.musicFadeFrames--;
            if (sound_crowd_EffectsStruct.musicFadeFrames == 0) {
                PAUSE_STREAM();
            } else {
                fadeOutMusicStep(sound_crowd_EffectsStruct.musicFadeFrames, 0);
            }
#else
            fadeOutMusicStep(sound_crowd_EffectsStruct.musicFadeFrames, 0);
            sound_crowd_EffectsStruct.musicFadeFrames--;
            if (sound_crowd_EffectsStruct.musicFadeFrames == 0) {
                PAUSE_STREAM();
            }
#endif
        }

        if (sound_crowd_EffectsStruct.musicFadeState == MUSIC_FADE_IN) {
#if VERSION >= VERSION_JP // the demos never count down to the stadium music
            if (sound_crowd_EffectsStruct.stadiumMusicResumeFrames != 0) {
                sound_crowd_EffectsStruct.stadiumMusicResumeFrames = 0;
                sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_STADIUM;
            }
#endif
            if (sound_crowd_EffectsStruct.musicFadeFrames == 0x78) {
#if VERSION >= VERSION_JP // the demos go on with the track that is loaded
                queueSceneMusic(0);
#else
                jukeboxCmd(JUKEBOX_CMD_PLAY);
#endif
            }
            paused = FALSE;
            if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
                paused = TRUE;
            }
            result = fadeInMusicStep(sound_crowd_EffectsStruct.musicFadeFrames, paused);
            if (!result) {
                sound_crowd_EffectsStruct.musicFadeState = MUSIC_FADE_NONE;
            }
            sound_crowd_EffectsStruct.musicFadeFrames--;
        }

        if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
            goto pick;
        }
        status = g_GameLogic.gameStatus;
        if (status == GAME_STATUS_LIVE_BALL) {
            if (sound_crowd_EffectsStruct._29 != 0) {
                sound_crowd_EffectsStruct._29--;
            }
#if VERSION < VERSION_JP // the demos start the stadium music again as soon as a cutscene's music has ended
            if (g_Batter.predictedHitOutcome == PREDICTED_HIT_OUTCOME_FOUL) {
                return;
            }
            if (!sndSeqGetValid(sound_crowd_EffectsStruct.crowdSeq)) {
                jukeboxCmd(JUKEBOX_CMD_PLAY);
            }
            if (sound_crowd_EffectsStruct.prevTrack == MUSIC_TRACK_CUTSCENE) {
                goto stopMusic;
            }
#endif
            return;
        }
        if (sound_crowd_EffectsStruct.musicFadeState != 0) {
            return;
        }
#if VERSION < VERSION_JP // the demos also play the stadium music when runners could turn a late or low-scoring game
        if (g_RunningLogic.runnersInScoringPosition != 0) {
            if ((g_Scores.inningLimit == 1 && g_Scores.Inning >= 2) ||
                (g_Scores.inningLimit == 3 && g_Scores.Inning >= 3) ||
                (g_Scores.inningLimit == 5 && g_Scores.Inning >= 5) ||
                (g_Scores.inningLimit == 7 && g_Scores.Inning >= 5) ||
                (g_Scores.inningLimit == 9 && g_Scores.Inning >= 7)) {
                if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total <=
                    g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
                    int runners = 0;

                    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_THIRD) {
                        runners = 1;
                    }
                    if (g_RunningLogic.runnersAtStartOfPlayMask & RUNNER_BIT_ON_SECOND) {
                        runners++;
                    }
                    if (g_Scores.scores[g_GameLogic.battingTeamIsHome].total + runners >=
                        g_Scores.scores[g_GameLogic.fieldingTeamIsHome].total) {
                        track = MUSIC_TRACK_STADIUM;
                        goto pick;
                    }
                }
            }
            if (g_Scores.scoreDifference <= 5) {
                track = MUSIC_TRACK_STADIUM;
                goto pick;
            }
        }
#endif
        if (status == GAME_STATUS_PAUSED) {
            return;
        }
#if VERSION >= VERSION_JP // the demos never count down to the stadium music
        if (sound_crowd_EffectsStruct.stadiumMusicResumeFrames != 0) {
            track = MUSIC_TRACK_STADIUM;
        } else
#endif
        if (g_BallsStrikesOuts.storedOuts == 0) {
            track = MUSIC_TRACK_STADIUM;
        } else if (storedInningInfo.consecutiveHits == 0) {
            goto stopMusic;
        } else {
            track = MUSIC_TRACK_STADIUM;
        }
    }

// Every branch above that chooses a track jumps here. Several of them sit at different depths and
// two (common, notMinigame) enter the match part in the middle, so an if/else chain does not cover it.
pick:
    if (sound_crowd_EffectsStruct.prevTrack == track) {
        return;
    }
    if (sound_crowd_EffectsStruct.currentTrack == MUSIC_TRACK_STAR_CHANCE_CUTSCENE) {
        if (sndSeqGetValid(sound_crowd_EffectsStruct.crowdSeq)) {
            return;
        }
    }

    if (sound_crowd_EffectsStruct.musicStoppingInd == 0) {
        sound_crowd_EffectsStruct.musicStoppingInd = 1;
        sound_crowd_EffectsStruct.musicStopDelay = 0x14;
        sound_fadeOutMusic();
    } else if (sound_crowd_EffectsStruct.musicStopDelay != 0) {
        sound_crowd_EffectsStruct.musicStopDelay--;
    }

    if (sound_crowd_EffectsStruct.musicStopDelay != 0 && !hold) {
        return;
    }

    if (sound_crowd_EffectsStruct.musicSeq != -1) {
        if (sndSeqGetValid(sound_crowd_EffectsStruct.musicSeq)) {
            sndSeqVolume(0, 0, sound_crowd_EffectsStruct.musicSeq, SND_SEQVOL_STOP);
        }
        sound_crowd_EffectsStruct.musicSeq = -1;
        return;
    }

    sound_crowd_EffectsStruct.musicStoppingInd = 0;
    sound_crowd_EffectsStruct.currentTrack = track;
    trackId = track;

    if (trackId != MUSIC_TRACK_NONE) {
        if (trackId != MUSIC_TRACK_STADIUM && track != MUSIC_TRACK_REPLAY && track != MUSIC_TRACK_HOME_RUN_END) {
            sound_playCrowdSequence(trackId);
            if ((track == MUSIC_TRACK_CUTSCENE || track == MUSIC_TRACK_GAME_START) ? FALSE : TRUE) {
                STOP_STREAM();
            }
            return;
        }
        if ((u16)(trackId - MUSIC_TRACK_STADIUM) <= 1 || trackId == MUSIC_TRACK_HOME_RUN_END) {
            if (trackId == sound_crowd_EffectsStruct.prevTrack) {
                return;
            }
#if VERSION < VERSION_JP // the demos stop the stadium music before a replay
            if (trackId == MUSIC_TRACK_REPLAY) {
                jukeboxCmd(JUKEBOX_CMD_STOP);
            }
#endif
            queueSceneMusic(-1);
            return;
        }
        STOP_STREAM();
        sound_playSequence(sound_crowd_EffectsStruct.currentTrack);
        return;
    }

    if (hold) {
        PAUSE_STREAM();
    } else {
        STOP_STREAM();
    }
    return;

// These two tails were placed after the function's end: written at their jumps, the code differs.
stopMusic:
    fadeOutMusicOverFrames(-1);
    sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_NONE;
    return;

fadeOutShort:
    fadeOutMusicOverFrames(0xC);
    sound_crowd_EffectsStruct.currentTrack = MUSIC_TRACK_NONE;
}

// .text:0x0008D9C0 size:0xC0 mapped:0x806CCA54
void sound_updateFrame(void) {
    camera_803c639c_s* cam;
    Vec pos;
    Vec dir;
    Vec lookDir;
    f32 mag;

    handleGameSound();
    cam = getDrawCamera(0);

    pos.x = cam->eye.x;
    pos.y = cam->eye.y;
    pos.z = cam->eye.z;

    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = 0.0f;

    PSVECSubtract(&cam->target, &cam->eye, &lookDir);
    mag = PSVECMag(&lookDir);
    if (mag) {
        PSVECNormalize(&lookDir, &lookDir);
    }

    if (sndEmitter.listener.flags != 0) {
        sndUpdateListener(&sndEmitter.listener, (SND_FVECTOR*)&pos, (SND_FVECTOR*)&dir,
                           (SND_FVECTOR*)&lookDir, &listenerUpVector, 0x7f, NULL);
    }
}

// .text:0x0008CD74 size:0xC4C mapped:0x806CBE08
void handleGameSound(void) {
    u8 status = g_GameLogic.gameStatus;
    AnimObject* actor;
    s8 actorIndex;

#if VERSION >= VERSION_JP // the demos go on with sounds while paused
    if (status == GAME_STATUS_PAUSED || g_Minigame.pauseInd != 0) {
        return;
    }
#endif

    if (status == GAME_STATUS_AT_BAT) {
        if (g_Pitcher.windupCountdownUntilBallReleased == 0 && g_Ball.pitchHangtimeCounter == 0) {
#if VERSION >= VERSION_JP // the demos do not note that the sound of this pitch has played
            if (sound_crowd_EffectsStruct.pitchSoundPlayed == 0)
#endif
            {
                if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE && g_Practice.practiceLevel == 4) {
                    playSoundEffect(SFX_PITCHING_MACHINE_FIRE);
                } else if (g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BOBOMB_DERBY &&
                           g_Minigame.GameMode_MiniGame != MINI_GAME_ID_BARREL_BATTER) {
                    if (g_GameLogic.PauseSimulationFrameCount == 5) {
                        playCharacterSound(g_Pitcher.charID, VOICE_RELEASE_G_FAST);
                    } else if (g_Pitcher.ChargePitchType == CHARGE_PITCH_TYPE_PERFECT) {
                        playSoundEffect(SFX_PITCH_PERFECT);
                        playCharacterSound(g_Pitcher.charID, VOICE_RELEASE_G_FAST);
                    } else if (g_Pitcher.ChargePitchType != CHARGE_PITCH_TYPE_NONE) {
                        if (g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_NONE) {
                            playCharacterSound(g_Pitcher.charID, VOICE_RELEASE_FAST);
                        }
                        playSoundEffect(SFX_PITCH_CHARGED);
                    } else if (g_Pitcher.TypeOfPitch == PITCH_TYPE_CHANGE_UP) {
                        playSoundEffect(SFX_PITCH_CHANGEUP);
                    } else {
                        playSoundEffect(SFX_PITCH_NORMAL);
                    }
                }
            }
#if VERSION >= VERSION_JP // the demos do not note that the sound of this pitch has played
            sound_crowd_EffectsStruct.pitchSoundPlayed = 1;
#endif
        }

        if (g_Minigame.GameMode_MiniGame == MINI_GAME_ID_BOBOMB_DERBY && g_Ball.pitchHangtimeCounter == 1 &&
            g_Pitcher.starPitchInd != 0) {
            playSoundEffect(SFX_STAR_ACTIVATE);
            starPitchVoice = playSoundEffect(SFX_STAR_PITCH_MARIO_LUIGI);
        }

        if (g_GameLogic.PauseSimulationFrameCount == 1 && g_Pitcher.starPitchType != CAPTAIN_STAR_TYPE_NONE) {
            playSoundEffect(SFX_STAR_ACTIVATE);
            switch (g_Pitcher.starPitchType) {
            case CAPTAIN_STAR_TYPE_MARIO:
            case CAPTAIN_STAR_TYPE_LUIGI:
                starPitchVoice = playSoundEffect(SFX_STAR_PITCH_MARIO_LUIGI);
                break;
            case CAPTAIN_STAR_TYPE_WARIO:
            case CAPTAIN_STAR_TYPE_WALUIGI:
                starPitchVoice = playSoundEffect(SFX_STAR_PITCH_WARIO_WALUIGI);
                break;
            case CAPTAIN_STAR_TYPE_DK:
            case CAPTAIN_STAR_TYPE_DIDDY:
                starPitchVoice = playSoundEffect(SFX_STAR_PITCH_DK_DIDDY);
                break;
            case CAPTAIN_STAR_TYPE_BOWSER:
            case CAPTAIN_STAR_TYPE_BOWSERJR:
                starPitchVoice = playSoundEffect(SFX_STAR_PITCH_BOWSER);
                break;
            case CAPTAIN_STAR_TYPE_YOSHI:
            case CAPTAIN_STAR_TYPE_BIRDO:
                starPitchVoice = playSoundEffect(SFX_STAR_PITCH_YOSHI_BIRDO);
                break;
            case CAPTAIN_STAR_TYPE_PEACH:
            case CAPTAIN_STAR_TYPE_DAISY:
                starPitchVoice = playSoundEffect(SFX_STAR_PITCH_PEACH_DAISY);
                break;
            }
        }

        if (g_Ball.pitchHangtimeCounter > 0 && g_Pitcher.framesUntilUnhittable < 30 &&
            hugeAnimStruct.pitchOnlyMode == 0) {
            actor = (AnimObject*)hugeAnimStruct.objects[9];
            if (g_d_GameSettings.minigamesEnabled) {
                actorIndex = g_Minigame.minigameControlStruct[0].characterIndex[g_Minigame.rosterID];
                actor = (AnimObject*)hugeAnimStruct.pool[actorIndex];
            }
            if (actor != NULL && actor->animId == CHARACTER_ANIM_STRUCK_OUT_CHARGE && actor->frame == 5) {
                playCharacterSound(g_Batter.charID, VOICE_SWING_WIDE);
            }
        }
    }

    if (hugeAnimStruct.pitchOnlyMode == 0) {
        if (sound_crowd_EffectsStruct.hitSoundPending != 0 && g_Ball.framesSinceHit == 2) {
            sound_crowd_EffectsStruct.hitSoundPending = 0;
            sndFXKeyOff(starPitchVoice);
            if (g_Batter.isBunting != 0) {
                playSoundEffect(SFX_BUNT);
            } else if (g_Batter.captainStarSwingActivated != CAPTAIN_STAR_TYPE_NONE) {
                switch (g_Batter.captainStarSwingActivated) {
                case CAPTAIN_STAR_TYPE_MARIO:
                case CAPTAIN_STAR_TYPE_LUIGI:
                    starSwingVoice = playSoundEffect(SFX_STAR_SWING_MARIO_LUIGI);
                    break;
                case CAPTAIN_STAR_TYPE_WARIO:
                case CAPTAIN_STAR_TYPE_WALUIGI:
                    starSwingVoice = playSoundEffect(SFX_STAR_SWING_WARIO_WALUIGI);
                    break;
                case CAPTAIN_STAR_TYPE_DK:
                case CAPTAIN_STAR_TYPE_DIDDY:
                    starSwingVoice = playSoundEffect(SFX_STAR_SWING_DK_DIDDY);
                    break;
                case CAPTAIN_STAR_TYPE_BOWSER:
                case CAPTAIN_STAR_TYPE_BOWSERJR:
                    starSwingVoice = playSoundEffect(SFX_STAR_SWING_BOWSER);
                    break;
                case CAPTAIN_STAR_TYPE_YOSHI:
                case CAPTAIN_STAR_TYPE_BIRDO:
                    starSwingVoice = playSoundEffect(SFX_STAR_SWING_YOSHI_BIRDO);
                    break;
                case CAPTAIN_STAR_TYPE_PEACH:
                case CAPTAIN_STAR_TYPE_DAISY:
                    starSwingVoice = playSoundEffect(SFX_STAR_SWING_PEACH_DAISY);
                    peachSwingFallSoundPlayed = 0;
                    break;
                }
                playSoundEffect(SFX_BAT_CONTACT_NICE);
                playSoundEffect(SFX_BAT_CONTACT_DEAD_CENTER);
                playCharacterSound(g_Batter.charID, VOICE_HAPPY);
            } else if (g_Batter.charID == CHAR_ID_DK) {
                playSoundEffect(SFX_BAT_CONTACT_DK);
            } else if (g_Batter.charID == CHAR_ID_PETEY) {
                playSoundEffect(SFX_BAT_CONTACT_PETEY);
            } else if (g_Batter.deadCenterContactInd != 0) {
                playSoundEffect(SFX_BAT_CONTACT_NICE);
                playSoundEffect(SFX_BAT_CONTACT_DEAD_CENTER);
            } else if (g_Batter.contactType == HIT_CONTACT_TYPE_PERFECT) {
                playSoundEffect(SFX_BAT_CONTACT_NICE);
                playCharacterSound(g_Batter.charID, VOICE_HAPPY);
            } else if (g_Batter.contactType >= HIT_CONTACT_TYPE_RIGHT_NICE && g_Batter.contactType <= HIT_CONTACT_TYPE_LEFT_NICE) {
                playCharacterSound(g_Batter.charID, VOICE_HAPPY);
                playSoundEffect(SFX_BAT_CONTACT_NICE);
            } else {
                playSoundEffect(SFX_BAT_CONTACT);
            }
        }

        if (g_Batter.chargeStatus == CHARGE_SWING_STAGE_CHARGEUP &&
#if VERSION >= VERSION_JP // the demos also play the shout outside the at-bat
            g_GameLogic.gameStatus == GAME_STATUS_AT_BAT &&
#endif
            g_Batter.chargeFrames < g_Batter.frameChargeDownBegins && g_Batter.chargeFrames == 1) {
            sound_crowd_EffectsStruct.batterChargeVoice = playCharacterSound(g_Batter.charID, VOICE_POWER_UP_BATTER);
        }
    }

    // BUG: tests Peach twice, so Daisy's star swing never plays the falling sound.
    if ((g_Batter.captainStarSwingActivated == CAPTAIN_STAR_TYPE_PEACH ||
         g_Batter.captainStarSwingActivated == CAPTAIN_STAR_TYPE_PEACH) &&
        peachSwingFallSoundPlayed == 0 &&
        g_Ball.physicsSubstruct.velocity.y <= -0.09 && g_Ball.physicsSubstruct.velocity.y >= -0.1) {
        sndFXKeyOff(starPitchVoice);
        starSwingVoice = playSoundEffect(SFX_STAR_SWING_PEACH_FALL);
        peachSwingFallSoundPlayed = 1;
    }

    if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT && g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL &&
        starPitchVoice != 0) {
        sndFXKeyOff(starPitchVoice);
    }
    if (g_Ball.ballPosition.z < -3.0f && starPitchVoice != 0) {
        sndFXKeyOff(starPitchVoice);
    }
    // The demos end the sound of the star pitch after every at-bat, not only when the batter was hit.
    if (DEMO_VALUE(g_Pitcher.framesSinceAtBatEnded != 0, g_Pitcher.strikeOutOrWalk == AT_BAT_END_HIT_BY_PITCH)) {
        sndFXKeyOff(starPitchVoice);
    }
    if (starSwingVoice != 0) {
        if (g_Ball.currentStarSwing == 0 || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            sndFXKeyOff(starSwingVoice);
        }
    }
}

// .text:0x0008C5C8 size:0x7AC mapped:0x806CB65C
void makeSoundOfBallBouncing(void) {
    int code = g_Ball.collisionCode & BALL_COLLISION_KIND_MASK;

    if (!(g_Ball.ballVelocity < 0.2f) && g_d_GameSettings.GameModeSelected != GAME_TYPE_MINIGAMES) {
        if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
            playStadiumHazardSound(TOY_FIELD_SOUND_BALL_BOUNCE, TOY_FIELD_SOUND_BALL_BOUNCE * 2);
            return;
        }

        if (g_d_GameSettings.StadiumID == STADIUM_ID_BOWSERS_CASTLE) {
            if (code == BALL_COLLISION_TYPE_PIT) {
                playSoundEffectAtPosition(SFX_BALL_SPLASH, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
            } else {
                playSoundEffectAtPosition(SFX_BALL_HIT_STONE, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
            }
            return;
        }
        if (g_d_GameSettings.StadiumID == STADIUM_ID_YOHSI_PARK) {
            if (code == BALL_COLLISION_TYPE_GRASS) {
                playSoundEffectAtPosition(SFX_BOUNCE_YOSHI_GRASS, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
                return;
            }
        } else if (g_d_GameSettings.StadiumID == STADIUM_ID_PEACH_GARDEN) {
            if (code == BALL_COLLISION_TYPE_DIRT) {
                playSoundEffectAtPosition(SFX_BALL_HIT_STONE, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
                return;
            } else if (code == BALL_COLLISION_TYPE_WATER) {
                playSoundEffectAtPosition(SFX_BALL_SPLASH, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
                return;
            } else if (code == BALL_COLLISION_TYPE_ROUGH_TERRAIN) {
                playSoundEffectAtPosition(SFX_BOUNCE_ROUGH_TERRAIN, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
                return;
            }
        } else if (g_d_GameSettings.StadiumID == STADIUM_ID_DK_JUNGLE) {
            if (code == BALL_COLLISION_TYPE_WATER) {
                playSoundEffectAtPosition(SFX_BALL_SPLASH, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                                  g_Ball.ballPosition.z);
                return;
            }
        }

        playSoundEffectAtPosition(SFX_BALL_BOUNCE, g_Ball.ballPosition.x, g_Ball.ballPosition.y,
                          g_Ball.ballPosition.z);
    }
}

// .text:0x0008C4F0 size:0xD8 mapped:0x806CB584
BOOL fadeOutMusicStep(u32 framesLeft, u8 targetVolume) {
    u32 packed;
    u32 hi;
    u32 lo;
    int diff;

    packed = jukeboxGetVolume();
    hi = (u8)(packed >> 8);
    lo = (u8)packed;

    sound_crowd_EffectsStruct.fadeInStarted = FALSE;

    if (musicFadeOutActive == 0) {
        musicFadeOutActive = 1;
        musicFadeOutStepLeft = (u8)(hi / framesLeft);
        musicFadeOutStepRight = (u8)(lo / framesLeft);
    }

    diff = hi - musicFadeOutStepLeft;

    if ((s16)diff <= (s16)targetVolume || framesLeft == 1) {
        musicFadeOutActive = 0;
        jukeboxSetVolume(targetVolume, targetVolume);
        return FALSE;
    }

    jukeboxSetVolume((u8)diff, (u8)(lo - musicFadeOutStepRight));
    return TRUE;
}

// .text:0x0008C2DC size:0x214 mapped:0x806CB370
BOOL fadeInMusicStep(u32 framesLeft, u8 volume) {
    u16 packed = jukeboxGetVolume();
    f32 hi;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        volume = streamVolumes[volume + STREAM_ID_TOY_FIELD * 2];
    } else if (sound_crowd_EffectsStruct.currentTrack == MUSIC_TRACK_REPLAY) {
        volume = streamVolumes[volume + STREAM_ID_REPLAY * 2];
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {
        volume = streamVolumes[volume + STREAM_ID_RESULT * 2];
    } else if (g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP) {
        volume = streamVolumes[volume + STREAM_ID_CHALLENGE_VICTORY * 2];
    } else {
        volume = streamVolumes[(g_d_GameSettings.StadiumID << 1) + volume];
    }

    hi = (f32)((packed >> 8) & 0xFF);
    if (hi > musicFadeInVolume) {
        musicFadeInVolume = hi;
    }

    if (!sound_crowd_EffectsStruct.fadeInStarted) {
        musicFadeInStep = (f32)volume / (f32)framesLeft;
        sound_crowd_EffectsStruct.fadeInStarted = TRUE;
        musicFadeInVolume = hi;
    }

    musicFadeInVolume += musicFadeInStep;
    jukeboxSetVolume(musicFadeInVolume, musicFadeInVolume);

    if (musicFadeInVolume >= (f32)volume) {
        sound_crowd_EffectsStruct.fadeInStarted = FALSE;
        return FALSE;
    }
    return TRUE;
}

// .text:0x0008C104 size:0x1D8 mapped:0x806CB198
void queueSceneMusic(int volume) {
    int tag;
    int idx = 0;
    u8 value;

#if VERSION >= VERSION_JP // the demos leave this check to the caller
    if (audioFileDescriptors.enableMusic == 0) {
        return;
    }
#endif

    if (volume == -2) {
        idx = 1;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        tag = STREAM_ID_TOY_FIELD;
        value = streamVolumes[idx + STREAM_ID_TOY_FIELD * 2];
    } else if (g_GameLogic.gameStatus == GAME_STATUS_0x24) {
        tag = STREAM_ID_RESULT;
        value = streamVolumes[idx + STREAM_ID_RESULT * 2];
    } else if (sound_crowd_EffectsStruct.currentTrack == MUSIC_TRACK_REPLAY) {
        tag = STREAM_ID_REPLAY;
        value = streamVolumes[idx + STREAM_ID_REPLAY * 2];
    } else if (sound_crowd_EffectsStruct.currentTrack == MUSIC_TRACK_HOME_RUN_END) {
        tag = STREAM_ID_HOME_IN;
        value = streamVolumes[idx + STREAM_ID_HOME_IN * 2];
    } else if (g_GameLogic.gameStatus == GAME_STATUS_MVP_END_GAME) {
        tag = STREAM_ID_RESULT;
        value = streamVolumes[idx + STREAM_ID_RESULT * 2];
    } else if (g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP) {
        tag = STREAM_ID_CHALLENGE_VICTORY;
        value = streamVolumes[idx + STREAM_ID_CHALLENGE_VICTORY * 2];
    } else {
        tag = g_d_GameSettings.StadiumID;
        value = streamVolumes[(tag << 1) + idx];
    }

    if (volume >= 0) {
        value = volume;
    }

#if VERSION >= VERSION_JP // the demos put the track in the stream's list and skip to it
    QUEUE_STREAM_COMMAND(STREAM_COMMAND_SET_VOLUME_AND_START, tag, value);

    if (value == 0) {
        jukeboxSetVolume(value, value);
    }
#else
    jukeboxSetVolume(value, value);
    jukeboxSetMode(JUKEBOX_MODE_REPEAT_TRACK);
    jukeboxQueueTrackUnchecked((char**)&streamDescriptors[tag], &jukeboxWork[tag], 0, NULL);

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_MINIGAMES) {
        jukeboxNext();
    } else if ((tag == STREAM_ID_REPLAY || tag == STREAM_ID_HOME_IN || tag == STREAM_ID_RESULT ||
                tag == STREAM_ID_CHALLENGE_VICTORY) ? TRUE : FALSE) {
        jukeboxNext();
    } else if (Static_Stats_Tables.menuMusicStopRequested != 0) {
        Static_Stats_Tables.menuMusicStopRequested = 0;
        jukeboxNext();
    }
    jukeboxCmd(JUKEBOX_CMD_PLAY);
#endif
}

// .text:0x0008C07C size:0x88 mapped:0x806CB110
void stopStreamedMusic(void) {
    STOP_STREAM();
}

// .text:0x0008BE8C size:0x1F0 mapped:0x806CAF20
void initializeSoundEmitters(void) {
    SND_FVECTOR pos = {0.0f, 0.0f, 0.0f};
    s32 i = 0;

    for (; i < SOUND_EMITTER_COUNT; i++) {
        sndEmitter.emitterType[i] = SOUND_EMITTER_TYPE_NONE;
        sndEmitter.emitterActive[i] = FALSE;
        sndEmitter.unk_2098[i] = 0;
    }
    sndEmitter.unk_2098[0x64] = 0xFF;
    sndEmitter.unk_2098[0x65] = 0;

    sound_addListener(&pos);
    sound_removeAllEmitters();
}

// .text:0x0008BDF4 size:0x98 mapped:0x806CAE88
void sound_removeEmittersAndListener(void) {
    sound_removeAllEmitters();
    sound_removeListener();
}

// .text:0x0008BBC4 size:0x230 mapped:0x806CAC58
int initializeStadiumObjectEmitter(int soundId, Vec* pos, Vec* vel, int emitterType) {
    SND_FVECTOR localPos;
    StadiumEmitterDef* def;
    int i;

    for (i = 0; i < SOUND_EMITTER_COUNT; i++) {
        if (!sndEmitter.emitterActive[i] || !sndCheckEmitter(&sndEmitter.emitters[i])) {
            sndEmitter.emitterType[i] = emitterType;
            sndEmitter.emitterActive[i] = TRUE;
            sndEmitter.unk_2098[i] = 0;
            if (pos == NULL) {
                localPos.x = (f32)stadiumEmitterDefs[emitterType].pos[0] / 100000.0f;
                localPos.y = (f32)stadiumEmitterDefs[emitterType].pos[1] / 100000.0f;
                localPos.z = (f32)stadiumEmitterDefs[emitterType].pos[2] / 100000.0f;
                pos = (Vec*)&localPos;
            }
            if (vel == NULL) {
                vel = (Vec*)&emitterDefaultVelocity;
            }
            def = &stadiumEmitterDefs[emitterType];
            sndAddEmitter(&sndEmitter.emitters[i], (SND_FVECTOR*)pos, (SND_FVECTOR*)vel,
                          (f32)def->maxDis / 100000.0f, (f32)def->comp / 100000.0f,
                          def->flags[0] | def->flags[1] | def->flags[2] | def->flags[3] | def->flags[4] |
                              def->flags[5] | def->flags[6],
                          (u16)soundId, (u8)def->maxVol, (u8)def->minVol, NULL);
            return i;
        }
    }
    if (i == SOUND_EMITTER_COUNT) {
        OSPanic("m_sound.c", US_JP_DEMO(0xE4C, 0xE3B, 0xE2B), "No Empty Emitter");
    }
    return -1;
}

// .text:0x0008BA60 size:0x164 mapped:0x806CAAF4
void updateOrRemoveEmitter(int emitterID, Vec* pos, Vec* vel) {
    SND_EMITTER* em;
    SND_FVECTOR localPos;
    int type;

    if (emitterID < 0 || emitterID >= SOUND_EMITTER_COUNT || !sndEmitter.emitterActive[emitterID]) {
        return;
    }

    em = &sndEmitter.emitters[emitterID];
    if (!sndCheckEmitter(em)) {
        sndEmitter.emitterActive[emitterID] = FALSE;
    } else {
        type = sndEmitter.emitterType[emitterID];
        if (pos == NULL) {
            localPos.x = (f32)stadiumEmitterDefs[type].pos[0] / 100000.0f;
            localPos.y = (f32)stadiumEmitterDefs[type].pos[1] / 100000.0f;
            localPos.z = (f32)stadiumEmitterDefs[type].pos[2] / 100000.0f;
            pos = (Vec*)&localPos;
        }
        if (vel == NULL) {
            vel = (Vec*)&emitterDefaultVelocity;
        }
        sndUpdateEmitter(em, (SND_FVECTOR*)pos, (SND_FVECTOR*)vel,
                         (u8)stadiumEmitterDefs[type].maxVol, NULL);
    }
}

// .text:0x0008B9BC size:0xA4 mapped:0x806CAA50
void sound_addListener(SND_FVECTOR* pos) {
    SND_FVECTOR heading;
    SND_FVECTOR dir;

    heading.x = 0.0f;
    heading.y = 0.0f;
    heading.z = -1.0f;
    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = 0.0f;

    sndRemoveListener(&sndEmitter.listener);
    sndAddListener(&sndEmitter.listener, pos, &dir, &heading, &listenerUpVector, soundListenerParams[0],
                   soundListenerParams[0], soundListenerParams[0], SND_LISTENER_DOPPLERFX, 0x7f, NULL);
}

// .text:0x0008B964 size:0x58 mapped:0x806CA9F8
void sound_updateListener(SND_FVECTOR* pos, SND_FVECTOR* dir, SND_FVECTOR* heading) {
    if (sndEmitter.listener.flags != 0) {
        sndUpdateListener(&sndEmitter.listener, pos, dir, heading, &listenerUpVector, 0x7f, NULL);
    }
}

// .text:0x0008B890 size:0xD4 mapped:0x806CA924
void updateAndRemoveStadiumEmitter(int emitterID) {
    static const SND_FVECTOR emitterPosX = {0.0f, 0.0f, 0.0f};
    static const SND_FVECTOR emitterDirX = {0.0f, 0.0f, 1.0f};
    SND_EMITTER* em;
    SND_FVECTOR pos;
    SND_FVECTOR dir;

    if (emitterID < 0 || emitterID >= SOUND_EMITTER_COUNT || !sndEmitter.emitterActive[emitterID]) {
        return;
    }

    em = &sndEmitter.emitters[emitterID];
    if (sndCheckEmitter(em)) {
        pos = emitterPosX;
        dir = emitterDirX;
        sndUpdateEmitter(em, &pos, &dir, 0, NULL);
        sndRemoveEmitter(em);
    }
}

// .text:0x0008B804 size:0x8C mapped:0x806CA898
void sound_removeAllEmitters(void) {
    int i;

    for (i = 0; i < SOUND_EMITTER_COUNT; i++) {
        if (sndEmitter.emitterActive[i]) {
            if (sndCheckEmitter(&sndEmitter.emitters[i])) {
                sndRemoveEmitter(&sndEmitter.emitters[i]);
            }
            sndEmitter.emitterActive[i] = FALSE;
        }
    }
}

// .text:0x0008B7DC size:0x28 mapped:0x806CA870
void sound_removeListener(void) {
    sndRemoveListener(&sndEmitter.listener);
}

// .text:0x0008B718 size:0xC4 mapped:0x806CA7AC
void sound_getCameraListenerVectors(Vec* pos, Vec* dir, Vec* lookDir) {
    camera_803c639c_s* cam = getDrawCamera(0);

    if (pos != NULL) {
        pos->x = cam->eye.x;
        pos->y = cam->eye.y;
        pos->z = cam->eye.z;
    }

    if (dir != NULL) {
        dir->x = 0.0f;
        dir->y = 0.0f;
        dir->z = 0.0f;
    }

    if (lookDir != NULL) {
        f32 mag;

        PSVECSubtract(&cam->target, &cam->eye, lookDir);
        mag = PSVECMag(lookDir);
        if (mag) {
            PSVECNormalize(lookDir, lookDir);
        }
    }
}

// .text:0x0008B318 size:0x400
void setStadiumSoundReverb(int stadiumID) {
    s32 i;
    u32 k;

    if (stadiumID == -1) {
        for (i = 0; i < 12; i++) {
            charSoundMix[CHAR_SOUND_REVERB_OFFSET + i] = toyFieldCharSoundReverb[i];
        }
        return;
    }
    if (stadiumID == STADIUM_ID_TOY_FIELD) {
        for (i = 0; i < 7; i++) {
            toyFieldHazardSoundMix[i * 2 + 1] = toyFieldHazardSoundReverb[i];
        }
        for (i = 0; i < 12; i++) {
            charSoundMix[CHAR_SOUND_REVERB_OFFSET + i] = toyFieldCharSoundReverb[i];
        }
        for (k = 0; k < SOUND_EFFECT_MIX_COUNT; k++) {
            soundEffectMixes[k].reverb = toyFieldSoundEffectReverb[k];
        }
        return;
    }
    for (i = 0; i < 7; i++) {
        toyFieldHazardSoundMix[i * 2 + 1] = 0;
    }
    for (i = 0; i < 12; i++) {
        charSoundMix[CHAR_SOUND_REVERB_OFFSET + i] = 0;
    }
    for (k = 0; k < SOUND_EFFECT_MIX_COUNT; k++) {
        soundEffectMixes[k].reverb = 0;
    }
}

#if VERSION >= VERSION_JP // the demos have no queue of stream commands
// .text:0x0008B2E4 size:0x34 mapped:0x806CA378
void sound_startStreamCommandQueue(void) {
    streamCommandQueue = (StreamCommandQueue*)insertSceneTask(processStreamCommandQueue, 0);
}

// .text:0x0008B258 size:0x8C mapped:0x806CA2EC
BOOL queueStreamCommand(u8 command, u8 streamId, u8 volume) {
    u8 head;
    u8 next;

    if (streamCommandQueue == NULL || streamCommandQueue->tail == (next = ((head = streamCommandQueue->head) + 1) % STREAM_COMMAND_QUEUE_CAPACITY)) {
        return FALSE;
    }

    streamCommandQueue->head = next;
    streamCommandQueue->entries[head].streamId = streamId;
    streamCommandQueue->entries[head].command = command;
    streamCommandQueue->entries[head].volume = volume;
    return TRUE;
}

// .text:0x0008B094 size:0x1C4
void processStreamCommandQueue(void) {
    StreamCommandQueue* queue = (StreamCommandQueue*)currentDrawingItem;
    u8* bytes = (u8*)currentDrawingItem;
    u8 tail;
    u8 streamId;
    u8 nextTail;
    int vol;
    int cmdIdx;

    if (queue->head == queue->tail) {
        return;
    }
    if (jukeboxGetState() == 3) {
        return;
    }
    tail = queue->tail;
    nextTail = (tail + 1) % STREAM_COMMAND_QUEUE_CAPACITY;
    vol = queue->entries[tail].volume;
    streamId = queue->entries[tail].streamId;
    switch ((s8)bytes[cmdIdx = tail * 3 + 0x17]) {
    case STREAM_COMMAND_SET_VOLUME_AND_START:
        jukeboxSetVolume(vol, vol);
        if (&jukeboxWork[(s8)streamId] == jukeboxGetCurrent()) {
            bytes[cmdIdx] = STREAM_COMMAND_PLAY;
        } else {
            jukeboxClearQueue(0);
            bytes[cmdIdx]++;
        }
        return;
    case STREAM_COMMAND_LOAD:
        jukeboxSetMode(JUKEBOX_MODE_REPEAT_TRACK);
        jukeboxQueueTrack((char**)&streamDescriptors[(s8)streamId], &jukeboxWork[(s8)streamId], 0, 0, 1);
        bytes[cmdIdx]++;
        /* fall through */
    case STREAM_COMMAND_PLAY:
        if (jukeboxTryCmd(JUKEBOX_CMD_PLAY)) {
            queue->tail = nextTail;
        }
        return;
    case STREAM_COMMAND_PAUSE:
        if (jukeboxGetMode() == JUKEBOX_MODE_STOP_AT_END || jukeboxTryCmd(JUKEBOX_CMD_PAUSE)) {
            queue->tail = nextTail;
        }
        return;
    case STREAM_COMMAND_STOP:
        if (jukeboxTryCmd(JUKEBOX_CMD_STOP)) {
            queue->tail = nextTail;
        }
        return;
    default:
        return;
    }
}
#endif
