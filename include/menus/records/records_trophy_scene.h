#ifndef __MENUS_RECORDS_RECORDS_TROPHY_SCENE_H_
#define __MENUS_RECORDS_RECORDS_TROPHY_SCENE_H_

#include "mssbTypes.h"
#include "Dolphin/mtx.h"
#include "main/model/actor_object.h"
#include "HugeAnimStruct.h"
#include "menus/system/menu_actor.h"
#include "menus/records/records_flags.h"

struct DrawCallbackNode;

/* The trophy room's layout of menuCamera. It has no field of view, so target and eye sit four
 * bytes below where menu_camera.c keeps them. Nothing calls this file, so the two never meet. */
typedef struct TrophyCamera {
    /* 0x00 */ Mtx view;
    /* 0x30 */ u16 pitch;
    /* 0x32 */ u16 yaw;
    /* 0x34 */ f32 strafeSpeed;
    /* 0x38 */ f32 distance;    // orbit distance, or forward speed in free look
    /* 0x3C */ Vec target;
    /* 0x48 */ Vec eye;
    /* 0x54 */ s32 _54;         // cleared on reset, never read
    /* 0x58 */ s32 _pad58;
} TrophyCamera; // size 0x5C

// trophyCameraMode. Nothing sets it to a debug mode.
enum {
    TROPHY_CAMERA_FIXED = 0,
    TROPHY_CAMERA_DEBUG_FREE_LOOK = 1,
    TROPHY_CAMERA_DEBUG_ORBIT = 2,
};

// Where the fixed camera stands and what it looks at, one per trophyModelLayout.
typedef struct TrophyCameraPose {
    /* 0x00 */ Vec eye;
    /* 0x0C */ Vec target;
} TrophyCameraPose; // size 0x18

extern Vec trophyFirstModelPrevPos;
extern f32 trophyFirstModelHeading;
extern f32 trophyFirstModelRotation[];
extern TrophyCameraPose trophyCameraPoses[];
extern Vec lastTrophyModelPos;
extern f32 trophyModelRotation[];
extern f32 lastTrophyModelHeading;
extern u8 lbl_2_bss_B2A4;
extern u8 trophyCameraMode;

void recordsTrophy_updateFixedCamera(TrophyCamera *camera);
void recordsTrophy_updateDebugOrbit(TrophyCamera *camera);
void recordsTrophy_updateDebugFreeLook(TrophyCamera *camera);
void recordsTrophy_updateCamera(TrophyCamera *camera);
void recordsTrophy_updateModels(void);
void recordsTrophy_updateFirstModelHeading(void);
void recordsTrophy_resetPositions(void);
void recordsTrophy_transformLights(void);
void recordsTrophy_initLights(void);
void recordsTrophy_resetCamera(void);
void recordsTrophy_drawModels(struct DrawCallbackNode* node);
void recordsTrophy_drawScene(void);
void recordsTrophy_setSceneActive(f32 active);
void fn_2_87114(void);
void recordsTrophy_allocModels(void);
void recordsTrophy_initScene(void);
void recordsTrophy_createModels(void *unused, s32 start, s32 count, int animation, int skin);

#endif // !__MENUS_RECORDS_RECORDS_TROPHY_SCENE_H_
