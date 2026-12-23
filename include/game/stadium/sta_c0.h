#ifndef __GAME_STADIUM_STA_C0_H_
#define __GAME_STADIUM_STA_C0_H_

#include "mssbTypes.h"

struct _StadiumObject;

void marioStadium_updateSoundEmitters(void);
void marioStadium_updateCrowdForCamera(void);
void marioStadium_updatePalmTree(struct _StadiumObject* obj);
void marioStadium_updateBoat(struct _StadiumObject* obj);
void marioStadium_setupSeaTev(struct _StadiumObject* obj);
void marioStadium_updateSea(struct _StadiumObject* obj);
void marioStadium_initSeaNoise(void);
void loadMarioStadium(void** files);

#endif // !__GAME_STADIUM_STA_C0_H_
