#include "menus/challenge/challenge_map_actors.h"
#include "menus/character_select/character_select_overlay.h"
#include "menus/system/menu_work_buffer.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_rep_0B08
#include "header_rep_data.h"
#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "stl/math.h"
#include "PowerPC_EABI_Support/Runtime/__mem.h"
#include "C3/light/light.h"
#include "main/model/stadium_lights.h"
#include "main/system/controller.h"
#include "menus/challenge/challenge_map_models.h"
#define HUGE_ANIM_OBJECT_T CharacterModel
#include "HugeAnimStruct.h"
#include "menus/challenge/challenge_map_objects.h"
#include "menus/challenge/challenge_map_object_states.h"
#include "menus/challenge/challenge_tables.h"
#include "menus/challenge/challenge_work.h"
#include "main/sound/menu_sound.h"
#include "menus/challenge/challenge_common.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"

// menuWork->talkFacing: which way a host faces while it talks to the player.
typedef enum TalkFacing {
    TALK_FACING_HOST_TOWARD = 0, // the host faces the player
    TALK_FACING_OTHER = 1, // the partner is not a patrolling host
    TALK_FACING_HOST_AWAY = 2, // the host faces away
} TalkFacing;

// Degrees to radians.
#define DEGREES(angle) (3.1415927f * (angle) / 180.0f)
#define IS_HOST(actor) ((actor) >= MAP_ACTOR_HOST_FIRST && (actor) <= MAP_ACTOR_HOST_LAST)

// The cast through u8 * is needed for a match: plain challengeState gives other code.
#define MAP ((ChallengeState *)(u8 *)challengeState)
#define ACTOR(idx) (&MAP->mapActors[idx])
// Same array as MAP->mapActors, but indexed from its own address. Some functions only match this way.
#define ACTORS ((MapActor *)MAP->mapActors)

MapActorFn mapActorWalkSlowSteps[3] = {
    mapActor_walkSlow_start, mapActor_walkSlow_walk, mapActor_walkSlow_stop,
};

MapActorFn mapActorWalkToNodeSteps[3] = {
    mapActor_walkToNode_start, mapActor_walkToNode_walk, mapActor_walkToNode_stop,
};

// mapActor_stand_idle moves on to step 2, past the end of this table.
#ifdef __MWERKS__
MapActorFn mapActorStandSteps[2] = {
    mapActor_stand_start, mapActor_stand_idle,
};
#else // the next table follows it on the console
MapActorFn mapActorStandSteps[3] = {
    mapActor_stand_start, mapActor_stand_idle, mapActor_standCheckContact_start,
};
#endif

MapActorFn mapActorStandCheckContactSteps[2] = {
    mapActor_standCheckContact_start, mapActor_standCheckContact_update,
};

MapActorFn mapActorWaitForPlayerSteps[4] = {
    mapActor_waitForPlayer_start, mapActor_waitForPlayer_wait, mapActor_waitForPlayer_turnToPlayer, mapActor_waitForPlayer_untilPlayerLeaves,
};

MapActorFn mapActorWanderSteps[5] = {
    mapActor_wander_pickNode, mapActor_wander_walk, mapActor_wander_pause, mapActor_wander_facePlayer,
    mapActor_wander_done,
};

MapActorFn mapActorPatrolSteps[5] = {
    mapActor_patrol_pickNode, mapActor_patrol_walk, mapActor_patrol_pause, mapActor_patrol_turnToPlayer,
    mapActor_patrol_waitTalkEnd,
};

MapActorFn mapActorStandFacingFrontSteps[2] = {
    mapActor_standFacingFront_start, mapActor_standFacingFront_idle,
};

MapActorFn mapActorWinSteps[3] = {
    mapActor_win_start, mapActor_win_waitAnim, mapActor_win_loop,
};

MapActorFn mapActorLoseSteps[3] = {
    mapActor_lose_start, mapActor_lose_waitAnim, mapActor_lose_loop,
};

MapActorFn mapActorTieSteps[3] = {
    mapActor_tie_start, mapActor_tie_waitAnim, mapActor_tie_loop,
};

MapActorFn mapActorWalkBackSteps[3] = {
    mapActor_walkBack_start, mapActor_walkBack_walk, mapActor_walkBack_stop,
};

MapActorFn mapActorAppearByPlayerSteps[3] = {
    mapActor_appearByPlayer_start, mapActor_appearByPlayer_idle, mapActor_appearByPlayer_idle2,
};

MapActorFn mapActorRunAwaySteps[DEMO_VALUE(3, 4)] = {
    mapActor_runAway_start,
#if VERSION >= VERSION_JP // in the demos he runs one leg
    mapActor_runAway_firstLeg,
#endif
    mapActor_runAway_lastLeg, mapActor_runAway_end,
};

MapActorFn mapActorGreetPlayerSteps[4] = {
    mapActor_greetPlayer_start, mapActor_greetPlayer_waitForPlayer, mapActor_greetPlayer_turnToPlayer, mapActor_greetPlayer_untilPlayerLeaves,
};

MapActorFn mapActorFadeInSteps[3] = {
    mapActor_fadeIn_start, mapActor_fadeIn_update, mapActor_fadeIn_done,
};

MapActorFn mapActorFadeInOnMenuSteps[3] = {
    mapActor_fadeInOnMenu_start, mapActor_fadeInOnMenu_update, mapActor_fadeInOnMenu_done,
};

MapActorFn mapActorFadeOutSteps[4] = {
    mapActor_fadeOut_start, mapActor_fadeOut_update, mapActor_fadeOut_hidden, mapActor_fadeOut_resetLighting,
};

MapActorFn mapActorJumpIntoWarpSteps[3] = {
    mapActor_jumpIntoWarp_start, mapActor_jumpIntoWarp_move, mapActor_jumpIntoWarp_land,
};

MapActorFn mapActorJumpOutOfWarpSteps[3] = {
    mapActor_jumpOutOfWarp_start, mapActor_jumpOutOfWarp_move, mapActor_jumpOutOfWarp_land,
};

MapActorFn mapActorStateFns[21] = {
    (MapActorFn)mapActor_hide, (MapActorFn)mapActor_walkSlow, mapActor_walkToNode, mapActor_stand,
    mapActor_standCheckContact, mapActor_waitForPlayer, mapActor_wander, mapActor_patrol,
    mapActor_standFacingFront, mapActor_win, mapActor_lose, mapActor_tie,
    mapActor_walkBack, mapActor_appearByPlayer, mapActor_runAway, mapActor_greetPlayer,
    mapActor_fadeIn, mapActor_fadeInOnMenu, mapActor_fadeOut, mapActor_jumpIntoWarp,
    mapActor_jumpOutOfWarp,
};


Vec mapActorDebugPrevPos = { 0.0f, 0.0f, 0.0f };
static u8 lbl_2_bss_A174[0x6CC]; // never used
static f32 mapActorDebugHeading;


static inline void setState(s32 idx, u8 state) {
    MapActor *actor = ACTOR(idx);
    actor->state = state;
    actor->step = 0;
}

// Heading, in radians, that faces from one point to another.
static inline f32 headingTo(Vec *from, Vec *to) {
    return atan2(-(to->x - from->x), -(to->z - from->z));
}

// Plays a footstep on the two cue frames of the player's walk.
static inline void playFootsteps(MapActor *actor) {
    u8 captain = MAP->captain;
    s32 length = challengeCaptainStepCues[captain][0] * 2;
    s32 cueA = length - challengeCaptainStepCues[captain][2] * 2;
    s32 cueB = length - challengeCaptainStepCues[captain][1] * 2;
    if (actor->index == MAP_ACTOR_PLAYER) {
        CharacterModel *model = &hugeAnimStruct.poolObjects[0];
        if (model != NULL && (model->animFrame == cueA || model->animFrame == cueB)) {
            if (captain == CHALLENGE_CAPTAIN_BOWSER) {
                playChallengeSound(CHALLENGE_SOUND_FOOTSTEP_BOWSER);
            } else {
                playChallengeSound(CHALLENGE_SOUND_FOOTSTEP);
            }
        }
    }
}

// Sets work buffer 0x1978F1: 0 when a patrolling host faces the player, 2 when it faces away,
// 1 for everyone else.
// The caller's steps 0 and 1 are its own steps (START and WALK, or START and UPDATE).
static inline void updateTalkFacing(MapActor *actor, s32 idx) {
    MapActor *other = ACTOR((s8)actor->talkPartner);
    MapActor *self = ACTOR(idx);
    f32 heading = headingTo(&other->pos, &self->pos);
    f32 diff = wrapAngleRad(other->heading) - heading;
    if (other->state == MAP_ACTOR_STATE_PATROL && (actor->step == 0 || actor->step == 1)) {
        if ((f32)fabs(diff) < DEGREES(90.0f)) {
            menuWork->talkFacing = TALK_FACING_HOST_TOWARD;
        } else {
            menuWork->talkFacing = TALK_FACING_HOST_AWAY;
        }
    } else {
        menuWork->talkFacing = TALK_FACING_OTHER;
    }
}

// Radians to turn this frame, given the angle still to go (absolute value).
static inline f32 getTurnStep(f32 angle) {
    f32 step UNSET(DEGREES(0.2f)); // not set for exactly one degree
    if (angle > DEGREES(130.0f)) {
        step = DEGREES(90.0f);
    } else if (angle > DEGREES(90.0f)) {
        step = DEGREES(40.0f);
    } else if (angle > DEGREES(40.0f)) {
        step = DEGREES(20.0f);
    } else if (angle > DEGREES(20.0f)) {
        step = DEGREES(10.0f);
    } else if (angle > DEGREES(10.0f)) {
        step = DEGREES(5.0f);
    } else if (angle > DEGREES(5.0f)) {
        step = DEGREES(2.0f);
    } else if (angle > DEGREES(2.0f)) {
        step = DEGREES(1.0f);
    } else if (angle > DEGREES(1.0f)) {
        step = DEGREES(0.5f);
    } else if (angle < DEGREES(1.0f)) {
        step = DEGREES(0.2f);
    }
    return step;
}

// Steps of each state. actor->step indexes the state's step table (mapActor*Steps), so a value means one thing only inside its state.
typedef enum MapActorWalkSlowStep {
    WALK_SLOW_STEP_START,
    WALK_SLOW_STEP_WALK,
    WALK_SLOW_STEP_STOP,
} MapActorWalkSlowStep;

typedef enum MapActorWalkToNodeStep {
    WALK_TO_NODE_STEP_START,
    WALK_TO_NODE_STEP_WALK,
    WALK_TO_NODE_STEP_STOP,
} MapActorWalkToNodeStep;

typedef enum MapActorStandStep {
    STAND_STEP_START,
    STAND_STEP_IDLE,
} MapActorStandStep;

typedef enum MapActorStandCheckContactStep {
    STAND_CHECK_CONTACT_STEP_START,
    STAND_CHECK_CONTACT_STEP_UPDATE,
} MapActorStandCheckContactStep;

typedef enum MapActorWaitForPlayerStep {
    WAIT_FOR_PLAYER_STEP_START,
    WAIT_FOR_PLAYER_STEP_WAIT,
    WAIT_FOR_PLAYER_STEP_TURN_TO_PLAYER,
    WAIT_FOR_PLAYER_STEP_UNTIL_PLAYER_LEAVES,
} MapActorWaitForPlayerStep;

typedef enum MapActorWanderStep {
    WANDER_STEP_PICK_NODE,
    WANDER_STEP_WALK,
    WANDER_STEP_PAUSE,
    WANDER_STEP_FACE_PLAYER,
    WANDER_STEP_DONE,
} MapActorWanderStep;

typedef enum MapActorPatrolStep {
    PATROL_STEP_PICK_NODE,
    PATROL_STEP_WALK,
    PATROL_STEP_PAUSE,
    PATROL_STEP_TURN_TO_PLAYER,
    PATROL_STEP_WAIT_TALK_END,
} MapActorPatrolStep;

typedef enum MapActorStandFacingFrontStep {
    STAND_FACING_FRONT_STEP_START,
    STAND_FACING_FRONT_STEP_IDLE,
} MapActorStandFacingFrontStep;

// Win, lose and tie have the same three steps.
typedef enum MapActorResultPoseStep {
    RESULT_POSE_STEP_START,
    RESULT_POSE_STEP_WAIT_ANIM,
    RESULT_POSE_STEP_LOOP,
} MapActorResultPoseStep;

typedef enum MapActorWalkBackStep {
    WALK_BACK_STEP_START,
    WALK_BACK_STEP_WALK,
    WALK_BACK_STEP_STOP,
} MapActorWalkBackStep;

typedef enum MapActorAppearByPlayerStep {
    APPEAR_BY_PLAYER_STEP_START,
    APPEAR_BY_PLAYER_STEP_IDLE,
    APPEAR_BY_PLAYER_STEP_IDLE2,
} MapActorAppearByPlayerStep;

typedef enum MapActorRunAwayStep {
    RUN_AWAY_STEP_START,
#if VERSION >= VERSION_JP // the demos have one leg only
    RUN_AWAY_STEP_FIRST_LEG,
#endif
    RUN_AWAY_STEP_LAST_LEG,
    RUN_AWAY_STEP_END,
} MapActorRunAwayStep;

typedef enum MapActorGreetPlayerStep {
    GREET_PLAYER_STEP_START,
    GREET_PLAYER_STEP_WAIT_FOR_PLAYER,
    GREET_PLAYER_STEP_TURN_TO_PLAYER,
    GREET_PLAYER_STEP_UNTIL_PLAYER_LEAVES,
} MapActorGreetPlayerStep;

// Fade in and fade in on the menu have the same three steps.
typedef enum MapActorFadeInStep {
    FADE_IN_STEP_START,
    FADE_IN_STEP_UPDATE,
    FADE_IN_STEP_DONE,
} MapActorFadeInStep;

typedef enum MapActorFadeOutStep {
    FADE_OUT_STEP_START,
    FADE_OUT_STEP_UPDATE,
    FADE_OUT_STEP_HIDDEN,
    FADE_OUT_STEP_RESET_LIGHTING,
} MapActorFadeOutStep;

// Jump into and jump out of a warp have the same three steps.
typedef enum MapActorJumpWarpStep {
    JUMP_WARP_STEP_START,
    JUMP_WARP_STEP_MOVE,
    JUMP_WARP_STEP_LAND,
} MapActorJumpWarpStep;

static inline void meetPlayer(MapActor *actor, s32 idx, s16 nextStep) {
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_STAND);
    actor->result = MAP_ACTOR_RESULT_MET;
    actor->touchedActor = MAP_ACTOR_PLAYER;
    actor->step = nextStep;
}

static inline void startPatrolPause(MapActor *actor, s32 idx) {
    actor->timerFrames = 120;
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_STAND);
    actor->moveMode = MAP_ACTOR_MOVE_STOP_NOW;
    actor->targetDistance = 0.0f;
    actor->speed = 0.0f;
}

// Turns 3 degrees per frame towards the player, then moves on to nextStep.
static inline void turnToPlayer(MapActor *actor, s16 nextStep) {
    MapActor *player = ACTOR(MAP_ACTOR_PLAYER);
    f32 angle;
    actor->heading = headingTo(&actor->pos, &player->pos);
    angle = wrapAngleRad(actor->facing - actor->heading);
    if ((angle < 0.02 && angle > 0.0f) || (angle > -0.02 && angle < 0.0f)) {
        actor->step = nextStep;
    } else if (angle < 0.0f) {
        actor->facing += DEGREES(3.0f);
    } else {
        actor->facing = actor->facing - DEGREES(3.0f);
    }
    actor->heading = actor->facing;
}

static inline void stopAtNearestNode(MapActor *actor, s32 idx) {
    actor->moveMode = MAP_ACTOR_MOVE_STOP;
    actor->result = MAP_ACTOR_RESULT_ARRIVED;
    actor->currentNode = mapActor_getNearestNode(MAP_ACTOR_PLAYER);
    setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
}

// .text:0x00071C6C size:0x258 mapped:0x806B0D00
void mapActor_walkSlow_start(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_setVisible(actor->index, 1);
    memcpy(&actor->nodePos, &challengeMapNodePositions[MAP->mapActors[MAP_ACTOR_PLAYER].targetNode], sizeof(Vec));
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    actor->moveMode = MAP_ACTOR_MOVE_SPEED_012;
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
    actor->step = WALK_SLOW_STEP_WALK;
}

// .text:0x00071B80 size:0xEC mapped:0x806B0C14
void mapActor_walkSlow_walk(MapActor *actor) {
    mapActor_updateMovement(actor->index);
    playFootsteps(actor);
    if (actor->targetDistance <= 0.0f) {
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
        actor->step = WALK_SLOW_STEP_STOP;
    }
}

// .text:0x00071A70 size:0x110 mapped:0x806B0B04
void mapActor_walkSlow_stop(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_updateMovement(idx);
    playFootsteps(actor);
    if (actor->speed <= 0.0f) {
        actor->facing = actor->heading;
        setState(idx, MAP_ACTOR_STATE_STAND);
    }
}

// .text:0x00071A38 size:0x38 mapped:0x806B0ACC
void mapActor_walkToNode(MapActor *actor) {
    mapActorWalkToNodeSteps[actor->step](actor);
}

// .text:0x00071098 size:0x9A0 mapped:0x806B012C
void mapActor_walkToNode_start(MapActor *actor) {
    s32 idx = actor->index;
    BOOL flag = FALSE;
    s32 i;
    mapActor_setVisible(actor->index, 1);
    memcpy(&actor->nodePos, &challengeMapNodePositions[MAP->mapActors[MAP_ACTOR_PLAYER].targetNode], sizeof(Vec));
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    actor->moveMode = MAP_ACTOR_MOVE_WALK;
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        if (mapActor_isTouching(idx, i)) {
            actor->touchedActor = i;
            break;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    if (IS_HOST(actor->touchedActor)) {
        mapActor_angleToActor(idx, actor->touchedActor);
        flag = mapActor_isActorTowardNode(idx, actor->touchedActor, MAP->mapActors[MAP_ACTOR_PLAYER].targetNode);
    }
    if (flag == 0) {
        mapActor_updateMovement(idx);
    } else {
        mapActor_turnToTarget(idx);
    }
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        s32 nearby = mapActor_isTouching(idx, i);
        if (nearby && i == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            actor->result = MAP_ACTOR_RESULT_MET;
            actor->touchedActor = (u8)i;
            setState(idx, MAP_ACTOR_STATE_STAND);
            return;
        }
        if (nearby && IS_HOST(i)) {
            actor->moveMode = MAP_ACTOR_MOVE_STOP;
            actor->result = MAP_ACTOR_RESULT_ARRIVED;
            actor->currentNode = mapActor_getNearestNode(MAP_ACTOR_PLAYER);
            setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
            return;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
        actor->step = WALK_TO_NODE_STEP_WALK;
    }
    if (actor->isTalking == 1) {
        updateTalkFacing(actor, idx);
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
        actor->currentNode = mapActor_getNearestNode(MAP_ACTOR_PLAYER);
        setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
    }
    if (!(actor->targetDistance <= 0.0f)) {
        return;
    }
    actor->moveMode = MAP_ACTOR_MOVE_STOP_NOW;
    actor->result = MAP_ACTOR_RESULT_ARRIVED;
    if (menuWork->isWalkingBack == 0) { // not walking back
        MAP->mapActors[MAP_ACTOR_PLAYER].currentNode = MAP->mapActors[MAP_ACTOR_PLAYER].targetNode;
    } else {
        MAP->mapActors[MAP_ACTOR_PLAYER].currentNode = MAP->mapActors[MAP_ACTOR_PLAYER].previousNode;
    }
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_STAND);
    actor->result = MAP_ACTOR_RESULT_ARRIVED;
    actor->currentNode = mapActor_getNearestNode(MAP_ACTOR_PLAYER);
    setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
}

// .text:0x000709A0 size:0x6F8 mapped:0x806AFA34
void mapActor_walkToNode_walk(MapActor *actor) {
    s32 idx = actor->index;
    BOOL flag = FALSE;
    s32 i;
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        if (mapActor_isTouching(idx, i)) {
            actor->touchedActor = i;
            break;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    if (IS_HOST(actor->touchedActor)) {
        mapActor_angleToActor(idx, actor->touchedActor);
        flag = mapActor_isActorTowardNode(idx, actor->touchedActor, MAP->mapActors[MAP_ACTOR_PLAYER].targetNode);
    }
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        BOOL hit = mapActor_isTouching(idx, i);
        if (hit && i == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            actor->result = MAP_ACTOR_RESULT_MET;
            actor->touchedActor = i;
            setState(idx, MAP_ACTOR_STATE_STAND);
            return;
        }
        if (hit && IS_HOST(i)) {
            stopAtNearestNode(actor, idx);
            return;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    if (flag == FALSE) {
        mapActor_updateMovement(idx);
    } else {
        mapActor_turnToTarget(idx);
    }
    playFootsteps(actor);
    if (actor->targetDistance <= 0.0f) {
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
        if (menuWork->isWalkingBack == 0) { // not walking back
            MAP->mapActors[MAP_ACTOR_PLAYER].currentNode = MAP->mapActors[MAP_ACTOR_PLAYER].targetNode;
        } else {
            MAP->mapActors[MAP_ACTOR_PLAYER].currentNode = MAP->mapActors[MAP_ACTOR_PLAYER].previousNode;
        }
        actor->step = WALK_TO_NODE_STEP_STOP;
        return;
    }
    if (actor->isTalking == 1) {
        updateTalkFacing(actor, idx);
        stopAtNearestNode(actor, idx);
    }
}

// .text:0x000705C0 size:0x3E0 mapped:0x806AF654
void mapActor_walkToNode_stop(MapActor *actor) {
    s32 idx = actor->index;
    s32 i;
    mapActor_updateMovement(idx);
    playFootsteps(actor);
    if (actor->speed <= 0.0f) {
        actor->facing = actor->heading;
        setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
    }
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        if (mapActor_isTouching(idx, i) && i == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            actor->result = MAP_ACTOR_RESULT_MET;
            actor->touchedActor = i;
            setState(idx, MAP_ACTOR_STATE_STAND);
            return;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    if (actor->isTalking == 1) {
        updateTalkFacing(actor, idx);
        stopAtNearestNode(actor, idx);
    }
}

// .text:0x00070588 size:0x38 mapped:0x806AF61C
void mapActor_stand(MapActor *actor) {
    mapActorStandSteps[actor->step](actor);
}

// .text:0x000704AC size:0xDC mapped:0x806AF540
void mapActor_stand_start(MapActor *actor) {
    MAP->mapActors[actor->index].isVisible = TRUE;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    actor->step = STAND_STEP_IDLE;
}

// .text:0x000704A0 size:0xC mapped:0x806AF534
// Step 2 is past the end of mapActorStandSteps. The original does this too.
void mapActor_stand_idle(MapActor *actor) {
    actor->step = 2;
}

// .text:0x00070494 size:0xC mapped:0x806AF528
void mapActor_stand_idleUnused(MapActor *actor) {
    actor->step = 2;
}

// .text:0x0007045C size:0x38 mapped:0x806AF4F0
void mapActor_standCheckContact(MapActor *actor) {
    mapActorStandCheckContactSteps[actor->step](actor);
}

// .text:0x00070110 size:0x34C mapped:0x806AF1A4
void mapActor_standCheckContact_start(MapActor *actor) {
    s32 idx = actor->index;
    s32 i;
    mapActor_setVisible(actor->index, 1);
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    if (actor->isTalking == 1) {
        updateTalkFacing(actor, idx);
    }
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        BOOL hit = mapActor_isTouching(idx, i);
        if (hit && i == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            actor->result = MAP_ACTOR_RESULT_MET;
            actor->touchedActor = i;
            setState(idx, MAP_ACTOR_STATE_STAND);
            return;
        }
        if (hit && IS_HOST(i)) {
            actor->touchedActor = i;
            setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
            return;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    actor->step = STAND_CHECK_CONTACT_STEP_UPDATE;
}

// .text:0x0006FE6C size:0x2A4 mapped:0x806AEF00
void mapActor_standCheckContact_update(MapActor *actor) {
    s32 idx = actor->index;
    s32 i;
    if (actor->isTalking == 1) {
        updateTalkFacing(actor, idx);
    }
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        BOOL hit = mapActor_isTouching(idx, i);
        if (hit && i == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            actor->result = MAP_ACTOR_RESULT_MET;
            actor->touchedActor = i;
            setState(idx, MAP_ACTOR_STATE_STAND);
            return;
        }
        if (hit && IS_HOST(i)) {
            actor->touchedActor = i;
            setState(idx, MAP_ACTOR_STATE_STAND_CHECK_CONTACT);
            return;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
    }
}

// .text:0x0006FE34 size:0x38 mapped:0x806AEEC8
void mapActor_waitForPlayer(MapActor *actor) {
    mapActorWaitForPlayerSteps[actor->step](actor);
}

// .text:0x0006FB0C size:0x328 mapped:0x806AEBA0
void mapActor_waitForPlayer_start(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    mapActor_setVisible(actor->index, 1);
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    actor->facing = actor->heading;
    if (IS_HOST(idx)) {
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (mapActor_isTalking(MAP_ACTOR_PLAYER) == 1 && host == idx) {
            meetPlayer(actor, idx, WAIT_FOR_PLAYER_STEP_TURN_TO_PLAYER);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR) {
            meetPlayer(actor, idx, WAIT_FOR_PLAYER_STEP_TURN_TO_PLAYER);
            return;
        }
        if (IS_HOST(idx)) {
            actor->touchedActor = MAP_ACTOR_PLAYER;
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    actor->step = WAIT_FOR_PLAYER_STEP_WAIT;
}

// .text:0x0006F88C size:0x280 mapped:0x806AE920
void mapActor_waitForPlayer_wait(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    if (IS_HOST(idx)) {
        s32 isTalking = mapActor_isTalking(MAP_ACTOR_PLAYER);
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (isTalking == 1 && host == idx) {
            meetPlayer(actor, idx, WAIT_FOR_PLAYER_STEP_TURN_TO_PLAYER);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR) {
            meetPlayer(actor, idx, WAIT_FOR_PLAYER_STEP_TURN_TO_PLAYER);
        } else if (IS_HOST(idx)) {
            actor->touchedActor = MAP_ACTOR_PLAYER;
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
    }
}

// .text:0x0006F78C size:0x100 mapped:0x806AE820
void mapActor_waitForPlayer_turnToPlayer(MapActor *actor) {
    turnToPlayer(actor, WAIT_FOR_PLAYER_STEP_UNTIL_PLAYER_LEAVES);
}

// .text:0x0006F72C size:0x60 mapped:0x806AE7C0
void mapActor_waitForPlayer_untilPlayerLeaves(MapActor *actor) {
    f32 dist = (f32)fabs(PSVECDistance(&ACTOR(MAP_ACTOR_PLAYER)->pos, &actor->pos));
    if (dist > 1.6f) {
        actor->step = WAIT_FOR_PLAYER_STEP_WAIT;
    }
}

// .text:0x0006F6F4 size:0x38 mapped:0x806AE788
void mapActor_wander(MapActor *actor) {
    mapActorWanderSteps[actor->step](actor);
}

// .text:0x0006F104 size:0x5F0 mapped:0x806AE198
void mapActor_wander_pickNode(MapActor *actor) {
    s16 candidates[4];
    s32 count = 0;
    s32 idx;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    s32 j;
    s16 id;
    s16 pick;

    candidates[0] = candidates[1] = candidates[2] = candidates[3] = 0;
    idx = actor->index;
    mapActor_setVisible(actor->index, 1);
    for (j = 0; j < 4; j++) {
        id = challengeMapNodeLinks[MAP->mapActors[idx].currentNode][j];
        if (id != -1 && MAP->mapNodes[id].isBlocked == 0 &&
            MAP->mapNodes[id].eventKind != CHALLENGE_NODE_WARP_7 && MAP->mapNodes[id].eventKind != CHALLENGE_NODE_WARP_8) {
            candidates[count] = id;
            count++;
        }
    }
    pick = rand() % count;
    ACTORS[idx].targetNode = candidates[pick];
    memcpy(&actor->nodePos, &challengeMapNodePositions[ACTORS[idx].targetNode], sizeof(Vec));
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    actor->moveMode = MAP_ACTOR_MOVE_SPEED_012;
    mapActor_updateMovement(idx);
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
    if (IS_HOST(idx)) {
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (mapActor_isTalking(MAP_ACTOR_PLAYER) == 1 && host == idx) {
            meetPlayer(actor, idx, WANDER_STEP_FACE_PLAYER);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            meetPlayer(actor, idx, WANDER_STEP_FACE_PLAYER);
            return;
        }
        if (IS_HOST(idx)) {
            actor->touchedActor = MAP_ACTOR_PLAYER;
            return;
        }
        actor->touchedActor = MAP_ACTOR_NONE;
        actor->step = WANDER_STEP_WALK;
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
        actor->step = WANDER_STEP_WALK;
    }
}

// .text:0x0006ED30 size:0x3D4 mapped:0x806ADDC4
void mapActor_wander_walk(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    mapActor_updateMovement(idx);
    if (IS_HOST(idx)) {
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (mapActor_isTalking(MAP_ACTOR_PLAYER) == 1 && host == idx) {
            meetPlayer(actor, idx, WANDER_STEP_FACE_PLAYER);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            meetPlayer(actor, idx, WANDER_STEP_FACE_PLAYER);
            return;
        }
        if (IS_HOST(idx)) {
            actor->touchedActor = MAP_ACTOR_PLAYER;
        } else {
            actor->touchedActor = MAP_ACTOR_NONE;
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    if (actor->targetDistance <= 0.0f) {
        actor->previousNode = actor->currentNode;
        actor->currentNode = actor->targetNode;
        if (rand() % 100 < 10) {
            mapActor_setAnim(idx, MAP_ACTOR_ANIM_STAND);
            actor->timerFrames = rand() % 180 + 60;
            actor->step = WANDER_STEP_PAUSE;
        } else {
            actor->step = WANDER_STEP_PICK_NODE;
        }
    }
}

// .text:0x0006EA74 size:0x2BC mapped:0x806ADB08
void mapActor_wander_pause(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    s16 cd;
    if (IS_HOST(idx)) {
        s32 isTalking = mapActor_isTalking(MAP_ACTOR_PLAYER);
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (isTalking == 1 && host == idx) {
            meetPlayer(actor, idx, WANDER_STEP_FACE_PLAYER);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR && MAP->eventActive == 0) {
            meetPlayer(actor, idx, WANDER_STEP_FACE_PLAYER);
            return;
        }
        if (IS_HOST(idx)) {
            actor->touchedActor = MAP_ACTOR_PLAYER;
        } else {
            actor->touchedActor = MAP_ACTOR_NONE;
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    cd = actor->timerFrames;
    actor->timerFrames = cd - 1;
    if (cd == 0) {
        actor->step = WANDER_STEP_PICK_NODE;
    }
}

// .text:0x0006E88C size:0x1E8 mapped:0x806AD920
void mapActor_wander_facePlayer(MapActor *actor) {
    MapActor *b = ACTOR(MAP_ACTOR_PLAYER);
    f32 r;
    f32 t;
    f32 step;
    actor->heading = headingTo(&actor->pos, &b->pos);
    r = wrapAngleRad(actor->facing - actor->heading);
    t = (f32)fabs(r);
    step = getTurnStep(t);
    if (!((r < 0.02 && r > 0.0f) || (r > -0.02 && r < 0.0f))) {
        if (r < 0.0f) {
            actor->facing += step;
        } else {
            actor->facing -= step;
        }
    }
    actor->heading = actor->facing;
}

// .text:0x0006E880 size:0xC mapped:0x806AD914
void mapActor_wander_done(MapActor *actor) {
    actor->step = WANDER_STEP_DONE;
}

// .text:0x0006E848 size:0x38 mapped:0x806AD8DC
void mapActor_patrol(MapActor *actor) {
    mapActorPatrolSteps[actor->step](actor);
}

// .text:0x0006E1D0 size:0x678 mapped:0x806AD264
void mapActor_patrol_pickNode(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    s16 count;
    s16 pick;
    s16 chosen;
    s16 *row;

    mapActor_setVisible(actor->index, 1);
    count = challengeOpponentPatrolLengths[idx - 2];
    row = challengeOpponentPatrolNodes[idx - 2];
    pick = rand() % count;
    if (actor->patrolStep == -1) {
        actor->patrolStep = 0;
        pick = 0;
    } else {
        chosen = row[pick];
        if (chosen == actor->currentNode) {
            pick ^= 1;
        }
    }
    chosen = row[pick];
    ACTORS[idx].targetNode = chosen;
    memcpy(&actor->nodePos, &challengeMapNodePositions[ACTORS[idx].targetNode], sizeof(Vec));
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    actor->moveMode = MAP_ACTOR_MOVE_SPEED_012;
    mapActor_updateMovement(idx);
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
    if (IS_HOST(idx)) {
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (mapActor_isTalking(MAP_ACTOR_PLAYER) == 1 && host == idx) {
            meetPlayer(actor, idx, PATROL_STEP_WAIT_TALK_END);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR) {
            meetPlayer(actor, idx, PATROL_STEP_TURN_TO_PLAYER);
            return;
        }
        if (IS_HOST(idx)) {
            ChallengeState **map = (ChallengeState **)&challengeState;

            if (((*map)->mapActors[idx].currentNode == chosen && (*map)->mapActors[idx].targetNode == chosen) ||
                ((*map)->mapActors[idx].currentNode == challengeMapOpponentNodes[idx - 2] && (*map)->mapActors[idx].targetNode == challengeMapOpponentNodes[idx - 2])) {
                if (actor->targetDistance <= DEMO_VALUE(0.0f, 0.01f)) {
                    actor->timerFrames = 120;
                    mapActor_setAnim(idx, MAP_ACTOR_ANIM_STAND);
                    actor->moveMode = MAP_ACTOR_MOVE_STOP_NOW;
                    actor->targetDistance = 0.0f;
                    actor->speed = 0.0f;
#if VERSION < VERSION_JP // the demos put him exactly on the node
                    memcpy(&actor->pos, &actor->target, sizeof(Vec));
#endif
                    actor->patrolStep = 0;
                    actor->step = PATROL_STEP_PAUSE;
                    return;
                }
            }
            actor->touchedActor = MAP_ACTOR_PLAYER;
            actor->patrolStep = -1;
            actor->step = PATROL_STEP_PICK_NODE;
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
        actor->step = PATROL_STEP_WALK;
    }
}

// .text:0x0006DE54 size:0x37C mapped:0x806ACEE8
void mapActor_patrol_walk(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    mapActor_updateMovement(idx);
    if (IS_HOST(idx)) {
        s32 host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (mapActor_isTalking(MAP_ACTOR_PLAYER) == 1 && host == idx) {
            meetPlayer(actor, idx, PATROL_STEP_WAIT_TALK_END);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR) {
            meetPlayer(actor, idx, PATROL_STEP_TURN_TO_PLAYER);
            return;
        }
        if (IS_HOST(idx)) {
            actor->touchedActor = MAP_ACTOR_PLAYER;
            actor->patrolStep = -1;
            actor->step = PATROL_STEP_PICK_NODE;
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    if (actor->targetDistance <= 0.0f) {
        actor->previousNode = actor->currentNode;
        actor->currentNode = actor->targetNode;
        startPatrolPause(actor, idx);
#if VERSION < VERSION_JP // the demos put him exactly on the node
        memcpy(&actor->pos, &actor->target, sizeof(Vec));
#endif
        actor->step = PATROL_STEP_PAUSE;
    }
}

// .text:0x0006DB30 size:0x324 mapped:0x806ACBC4
void mapActor_patrol_pause(MapActor *actor) {
    s32 idx = actor->index;
    s32 other = MAP->mapActors[MAP_ACTOR_PLAYER].index;
    s16 timer;
    mapActor_updateMovement(idx);
    if (IS_HOST(idx)) {
        s32 host;
        // A no-op, but present in the original code.
        if (idx == 2) {
            idx = 2;
        }
        host = mapActor_getNearbyHost(MAP_ACTOR_PLAYER);
        if (mapActor_isTalking(MAP_ACTOR_PLAYER) == 1 && host == idx) {
            meetPlayer(actor, idx, PATROL_STEP_WAIT_TALK_END);
            return;
        }
    }
    if (mapActor_isTouching(idx, other)) {
        if (idx == MAP_ACTOR_BOWSER_JR) {
            meetPlayer(actor, idx, PATROL_STEP_WAIT_TALK_END);
            return;
        }
        if (IS_HOST(idx)) {
            if (ACTORS[idx].currentNode == *challengeOpponentPatrolNodes[idx - 2]) {
                actor->touchedActor = MAP_ACTOR_PLAYER;
                actor->timerFrames = 120;
                actor->patrolStep = 0;
            } else {
                actor->touchedActor = MAP_ACTOR_PLAYER;
                actor->patrolStep = -1;
                actor->step = PATROL_STEP_PICK_NODE;
            }
        }
    } else {
        actor->touchedActor = MAP_ACTOR_NONE;
    }
    timer = actor->timerFrames;
    actor->timerFrames = timer - 1;
    if (timer == 0) {
        actor->step = PATROL_STEP_PICK_NODE;
    }
}

// .text:0x0006D968 size:0x1C8 mapped:0x806AC9FC
void mapActor_patrol_turnToPlayer(MapActor *actor) {
    s32 idx = actor->index;
    turnToPlayer(actor, PATROL_STEP_WAIT_TALK_END);
    if (MAP->mapActors[MAP_ACTOR_PLAYER].isTalking == 0) {
        startPatrolPause(actor, idx);
        actor->step = PATROL_STEP_PAUSE;
    }
}

// .text:0x0006D878 size:0xF0 mapped:0x806AC90C
void mapActor_patrol_waitTalkEnd(MapActor *actor) {
    s32 idx = actor->index;
    if (MAP->mapActors[MAP_ACTOR_PLAYER].isTalking == 0) {
        startPatrolPause(actor, idx);
        actor->step = PATROL_STEP_PAUSE;
    }
}

// .text:0x0006D840 size:0x38 mapped:0x806AC8D4
void mapActor_standFacingFront(MapActor *actor) {
    mapActorStandFacingFrontSteps[actor->step](actor);
}

// .text:0x0006D754 size:0xEC mapped:0x806AC7E8
void mapActor_standFacingFront_start(MapActor *actor) {
    MAP->mapActors[actor->index].isVisible = TRUE;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    actor->heading = 0.0f;
    actor->facing = 0.0f;
    actor->step = STAND_FACING_FRONT_STEP_IDLE;
}

// .text:0x0006D748 size:0xC mapped:0x806AC7DC
void mapActor_standFacingFront_idle(MapActor *actor) {
    actor->step = STAND_FACING_FRONT_STEP_IDLE;
}

// .text:0x0006D710 size:0x38 mapped:0x806AC7A4
void mapActor_win(MapActor *actor) {
    mapActorWinSteps[actor->step](actor);
}

// .text:0x0006D5D4 size:0x13C mapped:0x806AC668
void mapActor_win_start(MapActor *actor) {
    s32 n = actor->index;
    MAP->mapActors[n].isVisible = TRUE;
    if (actor->modelIndex == 0) {
        playChallengeSound(challengeCaptainWinVoices[MAP->captain]);
    } else if (actor->modelIndex == MAP_ACTOR_BOWSER_JR) {
        playChallengeSound(challengeCaptainWinVoices[CHALLENGE_MAP_CAPTAIN_BOWSER_JR]);
    }
    actor->facing = 0.0f;
    actor->heading = 0.0f;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_WIN);
    actor->step = RESULT_POSE_STEP_WAIT_ANIM;
}

// .text:0x0006D4F8 size:0xDC mapped:0x806AC58C
void mapActor_win_waitAnim(MapActor *actor) {
    if (mapModels_isActorAnimAtStart(actor->modelIndex)) {
#if VERSION >= VERSION_JP // the demos have no loops for the three result poses
        mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_WIN_LOOP);
#endif
        actor->timerFrames = 0x1E;
        actor->step = RESULT_POSE_STEP_LOOP;
    }
}

// .text:0x0006D4E8 size:0x10 mapped:0x806AC57C
void mapActor_win_loop(MapActor *actor) {
    actor->timerFrames -= 1;
}

// .text:0x0006D4B0 size:0x38 mapped:0x806AC544
void mapActor_lose(MapActor *actor) {
    mapActorLoseSteps[actor->step](actor);
}

// .text:0x0006D374 size:0x13C mapped:0x806AC408
void mapActor_lose_start(MapActor *actor) {
    s32 n = actor->index;
    MAP->mapActors[n].isVisible = TRUE;
    if (actor->modelIndex == 0) {
        playChallengeSound(challengeCaptainLossVoices[MAP->captain]);
    } else if (actor->modelIndex == MAP_ACTOR_BOWSER_JR) {
        playChallengeSound(challengeCaptainLossVoices[CHALLENGE_MAP_CAPTAIN_BOWSER_JR]);
    }
    actor->facing = 0.0f;
    actor->heading = 0.0f;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_LOSE);
    actor->step = RESULT_POSE_STEP_WAIT_ANIM;
}

// .text:0x0006D298 size:0xDC mapped:0x806AC32C
void mapActor_lose_waitAnim(MapActor *actor) {
    if (mapModels_isActorAnimAtStart(actor->modelIndex)) {
#if VERSION >= VERSION_JP // the demos have no looping pose
        mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_LOSE_LOOP);
#endif
        actor->timerFrames = 0x1E;
        actor->step = RESULT_POSE_STEP_LOOP;
    }
}

// .text:0x0006D288 size:0x10 mapped:0x806AC31C
void mapActor_lose_loop(MapActor *actor) {
    actor->timerFrames -= 1;
}

// .text:0x0006D250 size:0x38 mapped:0x806AC2E4
void mapActor_tie(MapActor *actor) {
    mapActorTieSteps[actor->step](actor);
}

// .text:0x0006D164 size:0xEC mapped:0x806AC1F8
void mapActor_tie_start(MapActor *actor) {
    MAP->mapActors[actor->index].isVisible = TRUE;
    actor->facing = 0.0f;
    actor->heading = 0.0f;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_TIE);
    actor->step = RESULT_POSE_STEP_WAIT_ANIM;
}

// .text:0x0006D088 size:0xDC mapped:0x806AC11C
void mapActor_tie_waitAnim(MapActor *actor) {
    if (mapModels_isActorAnimAtStart(actor->modelIndex)) {
#if VERSION >= VERSION_JP // the demos have no looping pose
        mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_TIE_LOOP);
#endif
        actor->timerFrames = 0x1E;
        actor->step = RESULT_POSE_STEP_LOOP;
    }
}

// .text:0x0006D078 size:0x10 mapped:0x806AC10C
void mapActor_tie_loop(MapActor *actor) {
    actor->timerFrames -= 1;
}

// .text:0x0006D040 size:0x38 mapped:0x806AC0D4
void mapActor_walkBack(MapActor *actor) {
    mapActorWalkBackSteps[actor->step](actor);
}

// .text:0x0006CDD4 size:0x26C mapped:0x806ABE68
void mapActor_walkBack_start(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_setVisible(actor->index, 1);
    memcpy(&actor->nodePos, &challengeMapNodePositions[MAP->mapActors[MAP_ACTOR_PLAYER].targetNode], sizeof(Vec));
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    actor->moveMode = MAP_ACTOR_MOVE_WALK;
    mapActor_updateMovement(idx);
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
    actor->step = WALK_BACK_STEP_WALK;
}

// .text:0x0006CCB8 size:0x11C mapped:0x806ABD4C
void mapActor_walkBack_walk(MapActor *actor) {
    s32 i;
    mapActor_updateMovement(actor->index);
    if (actor->targetDistance <= 0.0f) {
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
        for (i = 0; i < 4; i++) {
            if (MAP->mapActors[MAP_ACTOR_PLAYER].targetNode == challengeMapNodeLinks[MAP->mapActors[MAP_ACTOR_PLAYER].currentNode][i]) {
                MAP->walkDirection = i;
            }
        }
        MAP->mapActors[MAP_ACTOR_PLAYER].currentNode = MAP->mapActors[MAP_ACTOR_PLAYER].targetNode;
        actor->step = WALK_BACK_STEP_STOP;
    }
}

// .text:0x0006CBB0 size:0x108 mapped:0x806ABC44
void mapActor_walkBack_stop(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_updateMovement(idx);
    playFootsteps(actor);
    if (actor->speed <= 0.0f) {
        setState(idx, MAP_ACTOR_STATE_STAND);
    }
}

// .text:0x0006CB78 size:0x38 mapped:0x806ABC0C
void mapActor_appearByPlayer(MapActor *actor) {
    mapActorAppearByPlayerSteps[actor->step](actor);
}

// .text:0x0006C988 size:0x1F0 mapped:0x806ABA1C
void mapActor_appearByPlayer_start(MapActor *actor) {
    s32 idx = actor->index;
    Vec tmp;
    Vec v;
    Mtx mtx;
    f32 r;
    ChallengeState *map;
    mapActor_setVisible(idx, 1);
    map = MAP;
    PSVECSubtract(&challengeMapNodePositions[map->mapActors[MAP_ACTOR_PLAYER].targetNode],
                  &challengeMapNodePositions[map->mapActors[MAP_ACTOR_PLAYER].previousNode],
                  &tmp);
    PSVECScale(&tmp, 0.5f, &tmp);
    PSMTXRotRad(mtx, 'Y', map->mapActors[MAP_ACTOR_PLAYER].heading);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = -1.2f;
    PSMTXMultVec(mtx, &v, &v);
    PSVECAdd(&tmp, &v, &tmp);
    memcpy(&actor->pos, &challengeMapNodePositions[MAP->mapActors[MAP_ACTOR_PLAYER].previousNode], sizeof(Vec));
    PSVECAdd(&actor->pos, &tmp, &actor->pos);
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    r = (f32)atan2(-(map->mapActors[MAP_ACTOR_PLAYER].pos.x - actor->pos.x),
                   -(map->mapActors[MAP_ACTOR_PLAYER].pos.z - actor->pos.z));
    actor->heading = r;
    challengeMap_spawnActorBurst(actor->index, 0);
    actor->step = APPEAR_BY_PLAYER_STEP_IDLE;
}

// .text:0x0006C97C size:0xC mapped:0x806ABA10
void mapActor_appearByPlayer_idle(MapActor *actor) {
    actor->step = APPEAR_BY_PLAYER_STEP_IDLE2;
}

// .text:0x0006C970 size:0xC mapped:0x806ABA04
void mapActor_appearByPlayer_idle2(MapActor *actor) {
    actor->step = APPEAR_BY_PLAYER_STEP_IDLE2;
}

// .text:0x0006C938 size:0x38 mapped:0x806AB9CC
void mapActor_runAway(MapActor *actor) {
    mapActorRunAwaySteps[actor->step](actor);
}

// .text:0x0006C5E0 size:0x358 mapped:0x806AB674
void mapActor_runAway_start(MapActor *actor) {
    s32 idx = actor->index;
    Vec tmp;
#if VERSION >= VERSION_JP // set if he stops at node 40 first
    s32 flag;
#endif
    mapActor_setVisible(actor->index, 1);
    actor->moveMode = MAP_ACTOR_MOVE_SPEED_120;
#if VERSION >= VERSION_JP // in the demos he always runs to node 40, and stops there
    if (MAP->barrierStands == 1) {
        memcpy(&actor->nodePos, &challengeMapNodePositions[40], sizeof(Vec));
        flag = 1;
    } else if (actor->pos.x > challengeMapNodePositions[40].x &&
               actor->pos.z > challengeMapNodePositions[40].z) {
        memcpy(&actor->nodePos, &challengeMapNodePositions[CHALLENGE_MAP_NODE_BOWSER_CAPTAIN], sizeof(Vec));
        flag = 0;
    } else {
        memcpy(&actor->nodePos, &challengeMapNodePositions[40], sizeof(Vec));
        flag = 1;
    }
#else
    memcpy(&actor->nodePos, &challengeMapNodePositions[40], sizeof(Vec));
#endif
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
    if (menuWork->eventResult == CHALLENGE_RESULT_WIN) {
        tmp.x = 2.0f * actor->pos.x;
        tmp.y = 2.0f * (0.3f + actor->pos.y);
        tmp.z = 2.0f * actor->pos.z;
        mapObject_placeAt(MAP_OBJECT_COINS, &tmp, 0.0f);
        mapObject_setState(MAP_OBJECT_COINS, MAP_OBJECT_STATE_GIVE_COINS);
        mapObject_setCoinsDropped(MAP_OBJECT_COINS, 1);
    }
#if VERSION >= VERSION_JP // the demos have one leg only
    if (flag == 1) {
        actor->step = RUN_AWAY_STEP_FIRST_LEG;
    } else
#endif
    {
        actor->step = RUN_AWAY_STEP_LAST_LEG;
    }
}

// .text:0x0006C348 size:0x298 mapped:0x806AB3DC
#if VERSION >= VERSION_JP // the demos have no second leg
void mapActor_runAway_firstLeg(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_updateMovement(idx);
    if (actor->targetDistance <= 0.0f) {
        if (MAP->barrierStands == 1) {
            actor->moveMode = MAP_ACTOR_MOVE_STOP;
            actor->result = MAP_ACTOR_RESULT_ARRIVED;
            actor->step = RUN_AWAY_STEP_END;
        } else {
            memcpy(&actor->nodePos, &challengeMapNodePositions[CHALLENGE_MAP_NODE_BOWSER_CAPTAIN], sizeof(Vec));
            mapActor_setTarget(idx, 0.2f + actor->nodePos.x, 0.5f + actor->nodePos.z);
            mapActor_setAnim(idx, MAP_ACTOR_ANIM_WALK);
            actor->step = RUN_AWAY_STEP_LAST_LEG;
        }
    }
}
#endif

// .text:0x0006C2E8 size:0x60 mapped:0x806AB37C
void mapActor_runAway_lastLeg(MapActor *actor) {
    mapActor_updateMovement(actor->index);
    if (actor->targetDistance <= 0.0f) {
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
        actor->step = RUN_AWAY_STEP_END;
    }
}

// .text:0x0006C2C4 size:0x24 mapped:0x806AB358
void mapActor_runAway_end(MapActor *actor) {
    MAP->bowserJrOnMap = FALSE;
    setState(MAP_ACTOR_BOWSER_JR, MAP_ACTOR_STATE_HIDDEN);
}

// .text:0x0006C28C size:0x38 mapped:0x806AB320
void mapActor_greetPlayer(MapActor *actor) {
    mapActorGreetPlayerSteps[actor->step](actor);
}

// .text:0x0006C190 size:0xFC mapped:0x806AB224
void mapActor_greetPlayer_start(MapActor *actor) {
    MAP->mapActors[actor->index].isVisible = TRUE;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    actor->facing = actor->heading;
    challengeMap_spawnActorBurst(MAP->opponentCaptain, 0);
    actor->step = GREET_PLAYER_STEP_WAIT_FOR_PLAYER;
}

// .text:0x0006C120 size:0x70 mapped:0x806AB1B4
void mapActor_greetPlayer_waitForPlayer(MapActor *actor) {
    f32 dist = (f32)fabs(PSVECDistance(&ACTOR(MAP_ACTOR_PLAYER)->pos, &actor->pos));
    if (dist < 1.6f && dist != 0.0f) {
        actor->step = GREET_PLAYER_STEP_TURN_TO_PLAYER;
    }
}

// .text:0x0006C020 size:0x100 mapped:0x806AB0B4
void mapActor_greetPlayer_turnToPlayer(MapActor *actor) {
    turnToPlayer(actor, GREET_PLAYER_STEP_UNTIL_PLAYER_LEAVES);
}

// .text:0x0006BFC0 size:0x60 mapped:0x806AB054
void mapActor_greetPlayer_untilPlayerLeaves(MapActor *actor) {
    f32 dist = (f32)fabs(PSVECDistance(&ACTOR(MAP_ACTOR_PLAYER)->pos, &actor->pos));
    if (dist > 1.6f) {
        actor->step = GREET_PLAYER_STEP_WAIT_FOR_PLAYER;
    }
}

// .text:0x0006BF88 size:0x38 mapped:0x806AB01C
void mapActor_fadeIn(MapActor *actor) {
    mapActorFadeInSteps[actor->step](actor);
}

// .text:0x0006BE80 size:0x108 mapped:0x806AAF14
void mapActor_fadeIn_start(MapActor *actor) {
    MAP->mapActors[actor->index].isVisible = FALSE;
    mapActor_setAnim(actor->index, MAP_ACTOR_ANIM_STAND);
    MAP->mapActors[actor->index].alpha = 0xFF;
    actor->opacity = 0.0f;
    actor->step = FADE_IN_STEP_UPDATE;
}

// .text:0x0006BDE0 size:0xA0 mapped:0x806AAE74
void mapActor_fadeIn_update(MapActor *actor) {
    s32 v;
    MAP->mapActors[actor->index].isVisible = TRUE;
    actor->opacity += 0.1;
    v = (s32)(256.0f * actor->opacity);
    if (v < 0xFF) {
        MAP->mapActors[actor->index].alpha = v;
    } else {
        MAP->mapActors[actor->index].alpha = 0xFF;
        actor->step = FADE_IN_STEP_DONE;
    }
}

// .text:0x0006BDD4 size:0xC mapped:0x806AAE68
void mapActor_fadeIn_done(MapActor *actor) {
    actor->step = FADE_IN_STEP_DONE;
}

// .text:0x0006BD9C size:0x38 mapped:0x806AAE30
void mapActor_fadeInOnMenu(MapActor *actor) {
    mapActorFadeInOnMenuSteps[actor->step](actor);
}

// .text:0x0006BCAC size:0xF0 mapped:0x806AAD40
void mapActor_fadeInOnMenu_start(MapActor *actor) {
    mapActor_setVisible(actor->index, 0);
    mapActor_restartAnim(actor->index, MAP_ACTOR_ANIM_MENU);
    actor->heading = 0.0f;
    actor->facing = 0.0f;
    mapActor_setAlpha(actor->index, 0xFF);
    actor->opacity = 0.0f;
    actor->step = FADE_IN_STEP_UPDATE;
}

// .text:0x0006BC0C size:0xA0 mapped:0x806AACA0
void mapActor_fadeInOnMenu_update(MapActor *actor) {
    s32 v;
    MAP->mapActors[actor->index].isVisible = TRUE;
    actor->opacity += 0.1;
    v = (s32)(256.0f * actor->opacity);
    if (v < 0xFF) {
        MAP->mapActors[actor->index].alpha = v;
    } else {
        MAP->mapActors[actor->index].alpha = 0xFF;
        actor->step = FADE_IN_STEP_DONE;
    }
}

// .text:0x0006BC00 size:0xC mapped:0x806AAC94
void mapActor_fadeInOnMenu_done(MapActor *actor) {
    actor->step = FADE_IN_STEP_DONE;
}

// .text:0x0006BBC8 size:0x38 mapped:0x806AAC5C
void mapActor_fadeOut(MapActor *actor) {
    mapActorFadeOutSteps[actor->step](actor);
}

// .text:0x0006BB7C size:0x4C mapped:0x806AAC10
void mapActor_fadeOut_start(MapActor *actor) {
    MAP->mapActors[actor->index].isVisible = TRUE;
    MAP->mapActors[actor->index].alpha = 0xFF;
    actor->opacity = 1.0f;
    actor->step = FADE_OUT_STEP_UPDATE;
}

// .text:0x0006BAD8 size:0xA4 mapped:0x806AAB6C
void mapActor_fadeOut_update(MapActor *actor) {
    s32 v;
    actor->opacity = (f32)(actor->opacity - 0.1);
    v = (s32)(255.0f * actor->opacity);
    if (v > 1) {
        MAP->mapActors[actor->index].alpha = v;
    } else {
        MAP->mapActors[actor->index].alpha = 0;
        MAP->mapActors[actor->index].isVisible = FALSE;
        actor->step = FADE_OUT_STEP_HIDDEN;
    }
}

// .text:0x0006BAAC size:0x2C mapped:0x806AAB40
void mapActor_fadeOut_hidden(MapActor *actor) {
    s32 idx = actor->index;
    MAP->mapActors[idx].alpha = 0xFF;
    actor->step = FADE_OUT_STEP_RESET_LIGHTING;
}

// .text:0x0006BA50 size:0x5C mapped:0x806AAAE4
void mapActor_fadeOut_resetLighting(MapActor *actor) {
    GXColor color = inputParams[0].ambient;
    color.a = 0xFF;
    LITSetAmbientOverride(0, color);
    actor->step = FADE_OUT_STEP_HIDDEN;
}

// .text:0x0006BA18 size:0x38 mapped:0x806AAAAC
void mapActor_jumpIntoWarp(MapActor *actor) {
    mapActorJumpIntoWarpSteps[actor->step](actor);
}

// .text:0x0006B744 size:0x2D4 mapped:0x806AA7D8
void mapActor_jumpIntoWarp_start(MapActor *actor) {
    s32 idx = actor->index;
    Vec tmp;
    mapActor_setVisible(idx, 1);
    actor->moveMode = MAP_ACTOR_MOVE_WALK;
    actor->isJumping = TRUE;
    actor->jumpPhase = 0.0f;
    actor->pos.y = 0.0f;
    if (ACTORS[idx].targetNode == 48) {
        memcpy(&tmp, &challengeMapObjectPlacements[MAP_OBJECT_WARP_A].pos, sizeof(Vec));
        PSVECScale(&tmp, 0.5f, &tmp);
        memcpy(&actor->nodePos, &tmp, sizeof(Vec));
    } else {
        memcpy(&tmp, &challengeMapObjectPlacements[MAP_OBJECT_WARP_B].pos, sizeof(Vec));
        PSVECScale(&tmp, 0.5f, &tmp);
        memcpy(&actor->nodePos, &tmp, sizeof(Vec));
    }
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_JUMP);
    actor->step = JUMP_WARP_STEP_MOVE;
}

// .text:0x0006B620 size:0x124 mapped:0x806AA6B4
void mapActor_jumpIntoWarp_move(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_updateMovement(idx);
    mapActor_updateJump(idx, 1.5f);
    if (actor->targetDistance <= 0.0f) {
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
        actor->step = JUMP_WARP_STEP_LAND;
    }
}

// .text:0x0006B4FC size:0x124 mapped:0x806AA590
void mapActor_jumpIntoWarp_land(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_updateJump(idx, 1.5f);
    if (actor->isJumping == 0) {
        setState(idx, MAP_ACTOR_STATE_HIDDEN);
    }
}

// .text:0x0006B4C4 size:0x38 mapped:0x806AA558
void mapActor_jumpOutOfWarp(MapActor *actor) {
    mapActorJumpOutOfWarpSteps[actor->step](actor);
}

// .text:0x0006B238 size:0x28C mapped:0x806AA2CC
void mapActor_jumpOutOfWarp_start(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_setVisible(idx, 1);
    actor->moveMode = MAP_ACTOR_MOVE_SPEED_025;
    actor->isJumping = TRUE;
    actor->jumpPhase = 0.0f;
    actor->pos.y = 0.0f;
    if (ACTORS[idx].targetNode == 48) {
        memcpy(&actor->nodePos, &challengeMapNodePositions[50], sizeof(Vec));
    } else {
        memcpy(&actor->nodePos, &challengeMapNodePositions[18], sizeof(Vec));
    }
    mapActor_setTarget(idx, actor->nodePos.x, actor->nodePos.z);
    mapActor_setAnim(idx, MAP_ACTOR_ANIM_JUMP);
    actor->step = JUMP_WARP_STEP_MOVE;
}

// .text:0x0006B120 size:0x118 mapped:0x806AA1B4
void mapActor_jumpOutOfWarp_move(MapActor *actor) {
    s32 idx = actor->index;
    mapActor_updateMovement(idx);
    mapActor_updateJump(idx, 0.0f);
    if (actor->targetDistance <= 0.0f) {
        actor->moveMode = MAP_ACTOR_MOVE_STOP;
        actor->step = JUMP_WARP_STEP_LAND;
    }
}

// .text:0x0006B024 size:0xFC mapped:0x806AA0B8
void mapActor_jumpOutOfWarp_land(MapActor *actor) {
    mapActor_updateJump(actor->index, 0.0f);
    if (actor->isJumping == 0) {
        actor->result = MAP_ACTOR_RESULT_ARRIVED;
    }
}

// .text:0x0006AFD4 size:0x50 mapped:0x806AA068
s32 mapActor_takeResult(s32 idx) {
    MapActor *actor = ACTOR(idx);
    if (actor->result == MAP_ACTOR_RESULT_ARRIVED) {
        actor->result = MAP_ACTOR_RESULT_NONE;
        return 1;
    }
    if (actor->result == MAP_ACTOR_RESULT_MET) {
        actor->result = MAP_ACTOR_RESULT_NONE;
        return 2;
    }
    return 0;
}

// .text:0x0006AF9C size:0x38 mapped:0x806AA030
BOOL mapActor_hasLanded(s32 idx) {
    MapActor *actor = ACTOR(idx);
    if (actor->isJumping == 0) {
        actor->isJumping = FALSE;
        return TRUE;
    }
    return FALSE;
}

// .text:0x0006AF80 size:0x1C mapped:0x806AA014
void mapActor_setResult(s32 idx, u8 result) {
    MAP->mapActors[idx].result = result;
}

// .text:0x0006AE08 size:0x178 mapped:0x806A9E9C
void mapActors_init(void) {
    MapActor *actor;
    s32 i;
    for (i = 0; i < 8; i++) {
        actor = ACTOR(i);
        memset(actor, 0, 0xD8);
        actor->index = i;
        actor->modelIndex = i;
        actor->opacity = 0.0f;
        actor->speedStat = 10;
        actor->maxSpeed = 0.0003f * (f32)actor->speedStat + 0.1f;
        actor->_B8 = 10;
        actor->accelerationFrames = 15;
        actor->acceleration = actor->maxSpeed / (f32)actor->accelerationFrames;
        actor->hasTarget = FALSE;
        actor->isVisible = FALSE;
        actor->_96 = i;
        actor->_98 = -1;
        actor->isStanding = TRUE;
        actor->state = MAP_ACTOR_STATE_HIDDEN;
        actor->step = 0;
        actor->_C6 = -1;
        actor->result = MAP_ACTOR_RESULT_NONE;
        actor->_C5 = 0;
        actor->_88 = 0.0f;
        actor->_C1 = 0;
        actor->moveMode = MAP_ACTOR_MOVE_WALK;
        actor->_AC = 0;
        actor->alpha = 0xFF;
        actor->touchedActor = MAP_ACTOR_NONE;
        actor->nearbyHost = MAP_ACTOR_NONE;
    }
}

// .text:0x0006ACF4 size:0x114 mapped:0x806A9D88
void mapActors_reset(void) {
    MapActor *actor;
    s32 i;
    for (i = 0; i < 8; i++) {
        actor = ACTOR(i);
        actor->index = i;
        actor->modelIndex = i;
        actor->opacity = 0.0f;
        actor->speedStat = 10;
        actor->maxSpeed = 0.0003f * (f32)actor->speedStat + 0.1f;
        actor->_B8 = 10;
        actor->accelerationFrames = 15;
        actor->acceleration = actor->maxSpeed / (f32)actor->accelerationFrames;
        actor->hasTarget = FALSE;
        actor->isVisible = FALSE;
        actor->_96 = i;
        actor->_98 = -1;
        actor->isStanding = TRUE;
        actor->state = MAP_ACTOR_STATE_HIDDEN;
        actor->step = 0;
        actor->_C6 = -1;
        actor->result = MAP_ACTOR_RESULT_NONE;
        actor->_C5 = 0;
        actor->_88 = 0.0f;
        actor->_C1 = 0;
        actor->_AC = 0;
        actor->alpha = 0xFF;
        actor->touchedActor = MAP_ACTOR_NONE;
        actor->nearbyHost = MAP_ACTOR_NONE;
    }
}

// .text:0x0006ACF0 size:0x4 mapped:0x806A9D84
void mapActors_emptyStub(void) {
    return;
}

// .text:0x0006ABFC size:0xF4 mapped:0x806A9C90
void mapActor_placeAtNode(s32 idx, s32 node) {
    MapActor *actor = ACTOR(idx);
    if (idx < 2) {
        memcpy(&actor->pos, &challengeMapNodePositions[node], sizeof(Vec));
    } else if (IS_HOST(idx)) {
        memcpy(&actor->pos, &challengeMapNodePositions[node], sizeof(Vec));
    } else {
        memcpy(&actor->pos, &challengeMapExtraActorPositions[idx - MAP_ACTOR_CAMERA_TARGET_FIRST], sizeof(Vec));
    }
    actor->target.x = 0.0f;
    actor->target.y = 0.0f;
    actor->target.z = 0.0f;
    actor->velocity.x = 0.0f;
    actor->velocity.y = 0.0f;
    actor->velocity.z = 0.0f;
    actor->startX = actor->pos.x;
    actor->startZ = actor->pos.z;
    actor->speed = 0.0f;
    actor->hasTarget = FALSE;
    {
        f32 v = actor->heading;
        actor->facing = v;
        actor->startHeading = v;
    }
}

// .text:0x0006AB3C size:0xC0 mapped:0x806A9BD0
void mapActor_placeFacingCenter(s32 idx, const void *src, f32 angle) {
    MapActor *actor = ACTOR(idx);
    memcpy(&actor->pos, src, sizeof(Vec));
    actor->target.x = 0.0f;
    actor->target.y = 0.0f;
    actor->target.z = 0.0f;
    actor->velocity.x = 0.0f;
    actor->velocity.y = 0.0f;
    actor->velocity.z = 0.0f;
    actor->startHeading = angle;
    actor->startX = actor->pos.x;
    actor->startZ = actor->pos.z;
    actor->speed = 0.0f;
    actor->hasTarget = FALSE;
    {
        f32 nx = -actor->pos.x;
        f32 nz = -actor->pos.z;
        f32 heading = atan2(-nx, -nz);
        actor->facing = heading;
        actor->startHeading = heading;
    }
}

// .text:0x0006AABC size:0x80 mapped:0x806A9B50
void mapActor_placeAt(s32 idx, const void *src) {
    MapActor *actor = ACTOR(idx);
    memcpy(&actor->pos, src, sizeof(Vec));
    actor->target.x = 0.0f;
    actor->target.y = 0.0f;
    actor->target.z = 0.0f;
    actor->velocity.x = 0.0f;
    actor->velocity.y = 0.0f;
    actor->velocity.z = 0.0f;
    actor->startX = actor->pos.x;
    actor->startZ = actor->pos.z;
    actor->speed = 0.0f;
    actor->hasTarget = FALSE;
}

// .text:0x0006AAB8 size:0x4 mapped:0x806A9B4C
void mapActors_emptyStub2(void) {
    return;
}

// .text:0x0006A87C size:0x23C mapped:0x806A9910
void mapActor_debugUpdatePlayer(void) {
    MAP->mapActors[MAP_ACTOR_PLAYER].hasTarget = FALSE;
    mapActor_debugMovePlayerWithStick();
    mapActor_applyPlayerSpeed();
}

// .text:0x0006A708 size:0x174 mapped:0x806A979C
void mapActor_debugMovePlayerWithStick(void) {
    MapActor *actor = ACTOR(MAP_ACTOR_PLAYER);
    Vec tmp;
    Vec v;
    memcpy(&tmp, &actor->pos, sizeof(Vec));
    PSVECSubtract(&tmp, &mapActorDebugPrevPos, &v);
    v.x *= -1.0f;
    v.z *= -1.0f;
    tmp.x += g_PadInput[menuWork->activePort].stickX / 768.0f;
    tmp.z += g_PadInput[menuWork->activePort].stickY / 768.0f;
    if (v.x != 0.0f || v.z != 0.0f) {
        mapActorDebugHeading = atan2Safe(v.z, v.x);
    }
    memcpy(&mapActorDebugPrevPos, &actor->pos, sizeof(Vec));
    actor->pos.x = tmp.x;
    actor->pos.y = tmp.y;
    actor->pos.z = tmp.z;
    actor->heading = mapActorDebugHeading;
}

// .text:0x0006A628 size:0xE0 mapped:0x806A96BC
void mapActor_applyPlayerSpeed(void) {
    ChallengeState *map = MAP;
    Mtx mtx;
    Vec vec;
    if (!(map->mapActors[MAP_ACTOR_PLAYER].speed <= 0.0f)) {
        PSMTXRotRad(mtx, 'Y', map->mapActors[MAP_ACTOR_PLAYER].heading);
        vec.x = 0.0f;
        vec.y = 0.0f;
        vec.z = -map->mapActors[MAP_ACTOR_PLAYER].speed;
        PSMTXMultVec(mtx, &vec, &vec);
        map->mapActors[MAP_ACTOR_PLAYER].velocity.x = vec.x;
        map->mapActors[MAP_ACTOR_PLAYER].velocity.z = vec.z;
        map->mapActors[MAP_ACTOR_PLAYER].pos.x += map->mapActors[MAP_ACTOR_PLAYER].velocity.x;
        map->mapActors[MAP_ACTOR_PLAYER].pos.z += map->mapActors[MAP_ACTOR_PLAYER].velocity.z;
    }
    map->mapActors[MAP_ACTOR_PLAYER].target.x = map->mapActors[MAP_ACTOR_PLAYER].pos.x;
    map->mapActors[MAP_ACTOR_PLAYER].target.z = map->mapActors[MAP_ACTOR_PLAYER].pos.z;
    if (map->mapActors[MAP_ACTOR_PLAYER].speed == 0.0f) {
        map->mapActors[MAP_ACTOR_PLAYER].direction.x = 0.0f;
        map->mapActors[MAP_ACTOR_PLAYER].direction.z = 0.0f;
    }
}

// .text:0x0006A5A8 size:0x80 mapped:0x806A963C
void mapActor_stopHere(s32 idx) {
    ACTORS[idx].target.x = ACTORS[idx].pos.x;
    ACTORS[idx].target.y = ACTORS[idx].pos.y;
    ACTORS[idx].target.z = ACTORS[idx].pos.z;
    ACTORS[idx].velocity.x = 0.0f;
    ACTORS[idx].velocity.y = 0.0f;
    ACTORS[idx].velocity.z = 0.0f;
    ACTORS[idx].speed = 0.0f;
    ACTORS[idx].targetDistance = 0.0f;
}

// .text:0x0006A450 size:0x158 mapped:0x806A94E4
void mapActor_setTarget(s32 idx, f32 x, f32 z) {
    MapActor *actor = ACTOR(idx);
    f32 dx;
    f32 dz;
    actor->target.x = x;
    actor->target.z = z;
    dx = x - actor->pos.x;
    dz = z - actor->pos.z;
    if (dx == 0.0f && dz == 0.0f) {
        actor->speed = 0.0f;
        actor->targetDistance = 0.0f;
    } else {
        actor->targetDistance = dolsqrtf2(dx * dx + dz * dz);
    }
    actor->hasTarget = TRUE;
}

// .text:0x00069E1C size:0x634 mapped:0x806A8EB0
void mapActor_updateMovement(s32 idx) {
    MapActor *actor = ACTOR(idx);
    Mtx mtx;
    Vec v;
    f32 r;
    f32 a;
    f32 step;
    f32 dx;
    f32 dz;
    f32 len;
    s16 ang1;
    s16 ang2;
    u8 kind;
    if (actor->targetDistance > 0.0f) {
        ang1 = radToSAng(actor->heading);
        ang2 = radToSAng(actor->_54);
        sAngDistance(ang1, ang2);
        actor->isStanding = FALSE;
        actor->blocksStanding = 0;
        if (actor->walkFrames < 0x7FFE) {
            actor->walkFrames = actor->walkFrames + 1;
        } else {
            actor->walkFrames = 0x7FFF;
        }
    } else {
        actor->isStanding = TRUE;
        if (actor->walkFrames > EU_VALUE(24, 45)) {
            actor->walkFrames = EU_VALUE(24, 45);
        }
        if (actor->walkFrames != 0) {
            actor->walkFrames--;
        }
    }
    switch (actor->moveMode) {
    case MAP_ACTOR_MOVE_ACCELERATE:
        mapActor_accelerate(idx);
        break;
    case MAP_ACTOR_MOVE_BRAKE_0005:
    case 5:
        actor->speed = actor->speed - 0.0005f;
        break;
    case MAP_ACTOR_MOVE_BRAKE_001:
    case 6:
        actor->speed = actor->speed - 0.001f;
        break;
    case MAP_ACTOR_MOVE_BRAKE_002:
    case 7:
        actor->speed = actor->speed - 0.002f;
        break;
    case MAP_ACTOR_MOVE_STOP:
    case 8:
        actor->moveMode += 0x14;
        break;
    case MAP_ACTOR_MOVE_STOPPING:
    case 28:
        actor->speed = actor->speed - 0.005f;
        break;
    case MAP_ACTOR_MOVE_STOP_NOW:
        actor->speed = 0.0f;
        break;
    case MAP_ACTOR_MOVE_SPEED_080:
        actor->speed = 0.08f;
        break;
    case MAP_ACTOR_MOVE_SPEED_120:
        actor->speed = 0.12f;
        break;
    case MAP_ACTOR_MOVE_WALK:
#if VERSION >= VERSION_JP // in the demos every captain walks at the same speed
        if (idx == MAP_ACTOR_PLAYER) {
            kind = MAP->captain;
            actor->speed = challengeCaptainWalkSpeeds[kind];
        } else
#endif
        {
            actor->speed = 0.04f;
        }
        break;
    case MAP_ACTOR_MOVE_SPEED_012:
        actor->speed = 0.012f;
        break;
    case MAP_ACTOR_MOVE_SPEED_025:
        actor->speed = 0.025f;
        break;
    default:
        break;
    }
    if (actor->speed <= 0.0f) {
        actor->speed = 0.0f;
    }
    actor->targetDistance = actor->targetDistance - actor->speed;
    dx = actor->pos.x - actor->target.x;
    dz = actor->pos.z - actor->target.z;
    {
        f32 squaredX = dx * dx;
        f32 squaredZ = dz * dz;
        len = dolsqrtf2(squaredX + squaredZ);
    }
    if (len < actor->speed) {
        actor->targetDistance = -1.0f;
    }
    if (!(actor->speed <= 0.0f)) {
        if (actor->moveMode != MAP_ACTOR_MOVE_STOP && actor->moveMode != MAP_ACTOR_MOVE_STOPPING && actor->targetDistance > 0.0f) {
            actor->heading = atan2(-(actor->target.x - actor->pos.x),
                                         -(actor->target.z - actor->pos.z));
        }
        PSMTXRotRad(mtx, 'Y', actor->facing);
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = -actor->speed;
        PSMTXMultVec(mtx, &v, &v);
        actor->velocity.x = v.x;
        actor->velocity.z = v.z;
        actor->pos.x = actor->pos.x + actor->velocity.x;
        actor->pos.z = actor->pos.z + actor->velocity.z;
        if (actor->moveMode != MAP_ACTOR_MOVE_STOP && actor->moveMode != MAP_ACTOR_MOVE_STOPPING && actor->targetDistance > 0.0f) {
            actor->heading = atan2(-(actor->target.x - actor->pos.x),
                                         -(actor->target.z - actor->pos.z));
            r = wrapAngleRad(actor->facing - actor->heading);
            a = fabs(r);
            step = getTurnStep(a);
            if (!((r < 0.02 && r > 0.0f) || (r > -0.02 && r < 0.0f))) {
                if (r < 0.0f) {
                    actor->facing = actor->facing + step;
                } else {
                    actor->facing = actor->facing - step;
                }
            }
            actor->heading = actor->facing;
        }
    }
    if (actor->speed == 0.0f && actor->blocksStanding == 0) {
        actor->isStanding = TRUE;
    }
}

// .text:0x000699D4 size:0x448 mapped:0x806A8A68
void mapActor_turnToTarget(s32 idx) {
    MapActor *actor = ACTOR(idx);
    Mtx mtx;
    Vec v;
    f32 r;
    f32 a;
    f32 step;
    f32 dx;
    f32 dz;
    f32 len;
    if (actor->speed <= 0.0f) {
        actor->speed = 0.0f;
    }
    actor->targetDistance = actor->targetDistance - actor->speed;
    dx = actor->pos.x - actor->target.x;
    dz = actor->pos.z - actor->target.z;
    {
        f32 squaredX = dx * dx;
        f32 squaredZ = dz * dz;
        len = dolsqrtf2(squaredX + squaredZ);
    }
    if (len < actor->speed) {
        actor->targetDistance = -1.0f;
    }
    if (actor->moveMode != MAP_ACTOR_MOVE_STOP && actor->moveMode != MAP_ACTOR_MOVE_STOPPING && actor->targetDistance > 0.0f) {
        actor->heading = atan2(-(actor->target.x - actor->pos.x),
                                     -(actor->target.z - actor->pos.z));
    }
    PSMTXRotRad(mtx, 'Y', actor->facing);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 0.0f;
    PSMTXMultVec(mtx, &v, &v);
    actor->velocity.x = v.x;
    actor->velocity.z = v.z;
    actor->pos.x = actor->pos.x + actor->velocity.x;
    actor->pos.z = actor->pos.z + actor->velocity.z;
    if (actor->moveMode != MAP_ACTOR_MOVE_STOP && actor->moveMode != MAP_ACTOR_MOVE_STOPPING && actor->targetDistance > 0.0f) {
        actor->heading = atan2(-(actor->target.x - actor->pos.x),
                                     -(actor->target.z - actor->pos.z));
        r = wrapAngleRad(actor->facing - actor->heading);
        a = fabs(r);
        step = getTurnStep(a);
        if (!((r < 0.02 && r > 0.0f) || (r > -0.02 && r < 0.0f))) {
            if (r < 0.0f) {
                actor->facing = actor->facing + step;
            } else {
                actor->facing = actor->facing - step;
            }
        }
        actor->heading = actor->facing;
    }
    if (actor->speed == 0.0f && actor->blocksStanding == 0) {
        actor->isStanding = TRUE;
    }
}

// .text:0x000698EC size:0xE8 mapped:0x806A8980
void mapActor_updateJump(s32 idx, f32 groundY) {
    MapActor *actor = ACTOR(idx);
    if (actor->isJumping != 0) {
        f32 s = (f32)sin(actor->jumpPhase);
        f32 out = 1.6f * -s;
        actor->jumpPhase += 0.07f;
        if (actor->pos.y > groundY) {
            actor->jumpPhase = 0.0f;
            out = 0.0f;
            actor->isJumping = FALSE;
            if (actor->state == MAP_ACTOR_STATE_JUMP_INTO_WARP) {
                mapActor_setVisible(actor->index, 0);
            }
        }
        actor->pos.y = out;
    } else {
        actor->pos.y = 0.0f;
    }
}

// .text:0x00069710 size:0x1DC mapped:0x806A87A4
void mapActor_accelerate(s32 idx) {
    MapActor *actor = ACTOR(idx);
    if (actor->framesSinceStartedMoving == 0) {
        s16 a1 = radToSAng(actor->heading);
        s16 a2 = radToSAng(actor->startHeading);
        s16 d = wrapAngleS16((s16)(a1 - a2));
        if (d < ANGLE4K(45)) {
            actor->turnKind = 0;
        } else if (d < ANGLE4K(135)) {
            actor->turnKind = 3;
        } else if (d < ANGLE4K(225)) {
            actor->turnKind = 1;
        } else if (d < ANGLE4K(315)) {
            actor->turnKind = 2;
        } else {
            actor->turnKind = 0;
        }
        if (actor->isStanding != 1) {
            if (actor->turnKind == 1) {
                actor->turnKind = 5;
            } else {
                actor->turnKind = 4;
            }
        }
    }
    if (actor->turnKind == 4 || actor->turnKind == 5) {
        actor->speed = 0.5f * actor->acceleration + actor->speed;
    } else {
        actor->speed = actor->speed + actor->acceleration;
    }
    if (actor->_C1 == 0 && actor->_C2 != 0 && actor->boostFrames == 0) {
        actor->boostFrames = 30;
    }
    if (actor->_C1 != 0) {
        if (actor->speed > actor->maxSpeed) {
            actor->speed = actor->maxSpeed;
        }
        actor->boostFrames = 0;
    } else if (actor->boostFrames != 0) {
        if (actor->speed >= actor->maxSpeed) {
            actor->speed = actor->maxSpeed;
        } else {
            actor->boostFrames = 0;
        }
    } else {
        if (actor->speed > 0.12f) {
            actor->speed = 0.12f;
        }
    }
}

// .text:0x000696D4 size:0x3C mapped:0x806A8768
void mapActor_resetSpeed(s32 idx) {
    MapActor *actor = ACTOR(idx);
    if (actor->boostFrames != 0) {
        actor->speed = actor->savedSpeed;
    } else {
        actor->speed = 0.0f;
    }
}

// .text:0x00069554 size:0x180 mapped:0x806A85E8
s32 mapActor_framesToReach(s32 idx, f32 x, f32 z) {
    MapActor *actor = ACTOR(idx);
    f32 div;
    f32 t;
    s32 half;
    if (x == actor->pos.x && z == actor->pos.z) {
        return 1;
    }
    x -= actor->pos.x;
    z -= actor->pos.z;
    {
        f32 squaredX = x * x;
        f32 squaredZ = z * z;
        t = dolsqrtf2(squaredX + squaredZ);
    }
    half = actor->accelerationFrames / 2U;
    if (actor->maxSpeed == 0.0f) {
        div = 1.0f;
    } else {
        div = actor->maxSpeed;
    }
    return half + (s32)(t / div);
}

// .text:0x000692D0 size:0x284 mapped:0x806A8364
void mapActor_predictPosition(s32 idx, s32 n, f32 x, f32 z, f32 *outX, f32 *outZ, f32 *outT) {
    MapActor *actor = ACTOR(idx);
    f32 t = 0.0f;
    f32 acc = actor->speed;
    f32 len;
    f32 nx;
    f32 nz;
    s16 ang;
    s32 cnt;
    s32 i;
    if (x == 0.0f && z == 0.0f) {
        *outX = actor->pos.x;
        *outZ = actor->pos.z;
        *outT = 0.0f;
        return;
    }
    len = dolsqrtf2(x * x + z * z);
    nx = x / len;
    nz = z / len;
    ang = atan2ToSAng(nx, nz);
    if (!(actor->speed < 0.05f) && actor->moveSAngle >= 0 &&
        sAngDistance(ang, actor->moveSAngle) > 0x2A8) {
        acc = 0.0f;
    }
    cnt = actor->accelerationFrames;
    for (i = 0; i <= cnt; i++) {
        acc += actor->acceleration;
        if (acc > actor->maxSpeed) {
            t += actor->maxSpeed;
            break;
        }
        t += acc;
    }
    n -= i + 1;
    t += actor->maxSpeed * (f32)n;
    *outT = t;
    *outX = nx * t + actor->pos.x;
    *outZ = nz * t + actor->pos.z;
}

// .text:0x00069070 size:0x260 mapped:0x806A8104
f32 mapActor_distanceFromPath(s32 idx, f32 x, f32 z) {
    MapActor *actor = ACTOR(idx);
    f32 dx;
    f32 dz;
    f32 proj;
    f32 disc;
    if (actor->speed < 0.01f) {
        x = actor->pos.x - x;
        z = actor->pos.z - z;
        {
            f32 squaredX = x * x;
            f32 squaredZ = z * z;
            return dolsqrtf2(squaredX + squaredZ);
        }
    }
    dz = z - actor->pos.z;
    dx = x - actor->pos.x;
    proj = actor->direction.x * dx + actor->direction.z * dz;
    disc = dx * dx + dz * dz - proj * proj;
    if (disc < 0.0f) {
        return 0.0f;
    }
    return dolsqrtf2(disc);
}

// menuWork->actorAnims holds the animation each actor is playing.
// .text:0x00068FBC size:0xB4 mapped:0x806A8050
void mapActor_setAnim(s32 idx, s32 anim) {
    MapActor *actor = ACTOR(idx);
    ChallengeMapAnim *ent = &challengeMapAnims[anim];
    if (menuWork->actorAnims[actor->index] != anim) {
        mapModels_startActorAnim(actor->index, ent->anim, ent->arg2, 1, ent->arg4, 0, 0);
        menuWork->actorAnims[actor->index] = anim;
    }
}

// .text:0x00068F24 size:0x98 mapped:0x806A7FB8
void mapActor_restartAnim(s32 idx, s32 anim) {
    MapActor *actor = ACTOR(idx);
    ChallengeMapAnim *ent = &challengeMapAnims[anim];
    mapModels_startActorAnim(actor->index, ent->anim, ent->arg2, 1, ent->arg4, 0, 0);
    menuWork->actorAnims[actor->index] = anim;
}

// .text:0x00068F08 size:0x1C mapped:0x806A7F9C
void mapActor_setVisible(s32 idx, u8 visible) {
    MAP->mapActors[idx].isVisible = visible;
}

// .text:0x00068E68 size:0xA0 mapped:0x806A7EFC
void mapActors_updateModels(void) {
    MapActor *actor;
    CharacterModel *model;
    s32 i;
    for (i = 0; i < menuWork->actorCount; i++) {
        model = &hugeAnimStruct.poolObjects[i];
        actor = ACTOR(i);
        memcpy(&model->pos, &actor->pos, sizeof(Vec));
        model->rotation.y = actor->heading;
        model->drawMode = actor->isVisible;
        model->alpha = actor->alpha;
    }
}

// .text:0x00068DE8 size:0x80 mapped:0x806A7E7C
void mapActor_getWorldPos(s32 idx, void *dst) {
    if (idx != -1) {
        memcpy(dst, &ACTOR(idx)->pos, sizeof(Vec));
        PSVECScale(dst, 2.0f, dst);
    } else {
        ((Vec *)dst)->z = 0.0f;
        ((Vec *)dst)->y = 0.0f;
        ((Vec *)dst)->x = 0.0f;
    }
}

// .text:0x00068DAC size:0x3C mapped:0x806A7E40
void mapActor_getPos(s32 idx, void *dst) {
    memcpy(dst, &ACTOR(idx)->pos, sizeof(Vec));
}

// .text:0x00068D90 size:0x1C mapped:0x806A7E24
void mapActor_setAlpha(s32 idx, u8 alpha) {
    MAP->mapActors[idx].alpha = alpha;
}

// .text:0x00068C80 size:0x110 mapped:0x806A7D14
u8 mapActor_isTouching(s32 idx, s32 otherIdx) {
    MapActor *actor = ACTOR(idx);
    MapActor *other = ACTOR(otherIdx);
    f32 distance = PSVECDistance(&actor->pos, &other->pos);
    f32 lhs;
    f32 rhs;
    if (idx == MAP_ACTOR_PLAYER) {
        lhs = challengeCaptainRadii[MAP->captain];
        rhs = challengeMapActorRadii[otherIdx];
    } else {
        lhs = challengeMapActorRadii[idx];
        rhs = challengeCaptainRadii[MAP->captain];
    }
    if (distance < lhs + rhs && actor->isVisible != 0 && other->isVisible != 0) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x00068B54 size:0x12C mapped:0x806A7BE8
u8 mapActor_isNear(s32 idx, s32 otherIdx) {
    MapActor *actor = ACTOR(idx);
    MapActor *other = ACTOR(otherIdx);
    f32 distance = PSVECDistance(&actor->pos, &other->pos);
    f32 lhs;
    f32 rhs;
    if (idx == MAP_ACTOR_PLAYER) {
        lhs = challengeCaptainRadii[MAP->captain] + challengeCaptainExtraRadii[MAP->captain];
        rhs = challengeMapActorRadii[otherIdx];
    } else {
        lhs = challengeMapActorRadii[idx];
        rhs = challengeCaptainRadii[MAP->captain] + challengeCaptainExtraRadii[MAP->captain];
    }
    if (distance < lhs + rhs && actor->isVisible != 0 && other->isVisible != 0) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x00068A88 size:0xCC mapped:0x806A7B1C
BOOL mapActor_isTouchingObject(s32 idx, s32 object) {
    MapActor *actor = ACTOR(idx);
    Vec *rec = &MAP->mapObjects[object].pos;
    Vec tmp;
    f32 dist;
    f32 lhs;
    f32 rhs;
    tmp.x = rec->x / 2.0f;
    tmp.y = rec->y / 2.0f;
    tmp.z = rec->z / 2.0f;
    dist = PSVECDistance(&actor->pos, &tmp);
    lhs = challengeCaptainRadii[MAP->captain];
    rhs = challengeMapObjectRadius;
    if (dist < lhs + rhs && actor->isVisible != 0) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000689CC size:0xBC mapped:0x806A7A60
s16 mapActor_getNearestNode(s32 idx) {
    Vec a;
    Vec b;
    f32 best = 10000.0f;
    s32 i;
    s32 bestIdx = 0;
    memcpy(&a, &ACTOR(idx)->pos, sizeof(Vec));
    for (i = 0; i < CHALLENGE_MAP_NODE_COUNT; i++) {
        f32 dist;
        memcpy(&b, &challengeMapNodePositions[i], sizeof(Vec));
        dist = PSVECDistance(&a, &b);
        if (dist < best) {
            best = dist;
            bestIdx = i;
        }
    }
    return (s16)bestIdx;
}

// .text:0x00068940 size:0x8C mapped:0x806A79D4
f32 mapActor_angleToActor(s32 idxA, s32 idxB) {
    MapActor *a = ACTOR(idxA);
    MapActor *b = ACTOR(idxB);
    return wrapAngleRad(a->heading) -
           headingTo(&a->pos, &b->pos);
}

// .text:0x000688A4 size:0x9C mapped:0x806A7938
f32 mapActor_angleToNode(s32 idx, s32 node) {
    Vec tmp;
    MapActor *a = ACTOR(idx);
    memcpy(&tmp, &challengeMapNodePositions[node], sizeof(Vec));
    return wrapAngleRad(a->heading) -
           (f32)atan2(-(tmp.x - a->pos.x),
                      -(tmp.z - a->pos.z));
}

// .text:0x000687A4 size:0x100 mapped:0x806A7838
u8 mapActor_isActorTowardNode(s32 idxA, s32 idxB, s32 node) {
    MapActor *a = ACTOR(idxA);
    MapActor *b = ACTOR(idxB);
    Vec tmp;
    f32 angleB;
    f32 angleTmp;
    angleB = (f32)atan2(-(b->pos.x - a->pos.x),
                        -(b->pos.z - a->pos.z));
    memcpy(&tmp, &challengeMapNodePositions[node], sizeof(Vec));
    angleTmp = (f32)atan2(-(tmp.x - a->pos.x),
                          -(tmp.z - a->pos.z));
    angleB -= angleTmp;
    if (angleB < DEGREES(70.0f) && angleB > -DEGREES(70.0f)) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000686EC size:0xB8 mapped:0x806A7780
BOOL mapActor_isFacingActor(s32 idxA, s32 idxB) {
    MapActor *a = ACTOR(idxA);
    MapActor *b = ACTOR(idxB);
    f32 diff;
    diff = wrapAngleRad(a->heading) -
           headingTo(&a->pos, &b->pos);
    if (diff < DEGREES(70.0f) && diff > -DEGREES(70.0f)) {
        return TRUE;
    }
    return FALSE;
}

// .text:0x000686D0 size:0x1C mapped:0x806A7764
void mapActor_setPatrolStep(s32 idx, u8 step) {
    MAP->mapActors[idx].patrolStep = step;
}

// .text:0x000686B0 size:0x20 mapped:0x806A7744
s32 mapActor_getTouchedActor(s32 idx) {
    return MAP->mapActors[idx].touchedActor;
}

// .text:0x00068690 size:0x20 mapped:0x806A7724
s32 mapActor_getNearbyHost(s32 idx) {
    return MAP->mapActors[idx].nearbyHost;
}

// .text:0x00068670 size:0x20 mapped:0x806A7704
s32 mapActor_isTalking(s32 idx) {
    return MAP->mapActors[idx].isTalking;
}

// .text:0x00068654 size:0x1C mapped:0x806A76E8
void mapActor_setTalking(s32 idx, u8 talking) {
    MAP->mapActors[idx].isTalking = talking;
}

// .text:0x00068638 size:0x1C mapped:0x806A76CC
void mapActor_setTalkPartner(s32 idx, s32 partner) {
    MAP->mapActors[idx].talkPartner = partner;
}

// .text:0x000684D0 size:0x168 mapped:0x806A7564
s32 mapActor_findNearbyHost(s32 idx) {
    MapActor *actor = ACTOR(idx);
    s32 i;
    actor->nearbyHost = MAP_ACTOR_NONE;
    for (i = MAP_ACTOR_BOWSER_JR; i < MAP_ACTOR_CAMERA_TARGET_FIRST; i++) {
        if (mapActor_isNear(idx, i) && IS_HOST(i)) {
            actor->nearbyHost = i;
            break;
        }
        actor->nearbyHost = MAP_ACTOR_NONE;
    }
    return actor->nearbyHost;
}

// .text:0x000683EC size:0xE4 mapped:0x806A7480
void mapActor_debugPlaceBowserJrAtPlayer(void) {
    ChallengeState *map = MAP;
    map->mapActors[MAP_ACTOR_BOWSER_JR].pos.x = map->mapActors[MAP_ACTOR_PLAYER].pos.x;
    map->mapActors[MAP_ACTOR_BOWSER_JR].pos.y = map->mapActors[MAP_ACTOR_PLAYER].pos.y;
    map->mapActors[MAP_ACTOR_BOWSER_JR].pos.z = map->mapActors[MAP_ACTOR_PLAYER].pos.z;
    mapActor_placeAtNode(MAP_ACTOR_BOWSER_JR, MAP->mapActors[MAP_ACTOR_PLAYER].currentNode);
    MAP->mapActors[MAP_ACTOR_BOWSER_JR].currentNode = MAP->mapActors[MAP_ACTOR_PLAYER].currentNode;
    setState(MAP_ACTOR_BOWSER_JR, MAP_ACTOR_STATE_WANDER);
    MAP->bowserJrOnMap = TRUE;
}

// .text:0x0006832C size:0xC0 mapped:0x806A73C0
void mapActor_debugPlaceBowserJrAtNode5(void) {
    mapActor_placeAtNode(MAP_ACTOR_BOWSER_JR, 5);
    MAP->mapActors[MAP_ACTOR_BOWSER_JR].currentNode = 5;
    setState(MAP_ACTOR_BOWSER_JR, MAP_ACTOR_STATE_WANDER);
    MAP->bowserJrOnMap = TRUE;
}
