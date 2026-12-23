#ifndef __GAME_STADIUM_STADIUM_DRAW_H_
#define __GAME_STADIUM_STADIUM_DRAW_H_

#include "mssbTypes.h"
#include "Dolphin/gx.h"

// First .data object of this unit (0x14 bytes, zero-initialised).
typedef struct {
    /* 0x00 */ u32 frameCount;     // simulated frames; not advanced while the simulation is paused
    /* 0x04 */ u32 unused_totalFrameCount; // advanced every frame of a match, even while the simulation is paused; never read
    /* 0x08 */ u32 ballRandomInt1; // copies of g_Ball.StaticRandomInt1/2, taken each frame
    /* 0x0C */ u32 ballRandomInt2;
    /* 0x10 */ E(u8, BOOL) loadingDone; // set by the loading-state draw items when they finish
    /* 0x11 */ u8 _11[3];
} GameFrameCounters;

extern GameFrameCounters FrameCountOfEntireGame;

void drawStadiumAtlasText(s16 x, s16 y, int textIndex, const GXColor* foreground,
                  const GXColor* background, u8 alternate);
void drawStadiumTextureRectFixed(void* textureRecord, s16 left, s16 top, s16 right, s16 bottom,
                  s16 textureX, s16 textureY, s16 textureWidth, s16 textureHeight);
void drawStadiumTextureRect(void* textureRecord, s16 left, s16 top, s16 right, s16 bottom,
                  s16 textureX, s16 textureY, s16 textureWidth, s16 textureHeight);
void drawStadiumGlyph(GXTexObj* texture, s16 left, s16 top, s16 right, s16 bottom,
                  s16 textureX, s16 textureY, s16 textureWidth, s16 textureHeight,
                  GXColor foreground, GXColor background, u8 alternate);
void setScoreboardOrtho(void);
void drawInningScores(u8 stadium);
void drawStadiumScoreDigits(GXTexObj* texture, s16 x, s16 y, s16 value, u8 digitSlots,
                  GXColor foreground, GXColor background, u8 outline);
void decodeStadiumAtlasGlyph(const u16* encoded, s16* column, s16* row, s16* width, s16* height, s16* page);
void updateStadiumScoreboardTexture(void);
void drawStadiumObjects(void);
void drawStadium(void);
void setStadiumViewProjection(void* context);
void setStadiumFog(void* node);
void updateStadiumCrowdTextures(void* context);
void* getCrowdTextureSwapFunc(void);
void drawStadiumLayout(void* object);
void setStadiumCopyClear(void);
void drawQueuedStadiumObjects(void* node);
void freeStadiumFile(void);
s16 rebaseStadiumPointerTable(void* base, void*** tableOut);
void loadStadiumFile_unused(void);
void initStadiumFile(void* file);

#endif // !__GAME_STADIUM_STADIUM_DRAW_H_
