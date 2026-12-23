#define SQRT2_LINKAGE static
#include "game/stadium/stadium_scoreboard_digits.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "main/graphics/camera_projection.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/gx.h"
#include "Dolphin/stl.h"
#include "game/stadium/stadium_framework.h"
#define REP_HEADER_DATA_FN getRepHeaderData_stadiumScoreboardDigits
#include "header_rep_data.h"
#include "HugeAnimStruct.h"
#include "main/graphics/graphic.h"
#include "main/effects/particle_effects.h"
#include "main/system/main.h"

// Index into scoreboardDigitValues.
typedef enum _SCOREBOARD_VALUE {
    SCOREBOARD_SCORE_TEAM_1 = 0,
    SCOREBOARD_SCORE_TEAM_0 = 1,
    SCOREBOARD_INNING = 2,
    SCOREBOARD_STRIKES = 3,
    SCOREBOARD_BALLS = 4,
    SCOREBOARD_OUTS = 5,
    SCOREBOARD_VALUE_COUNT = 6,
} SCOREBOARD_VALUE;

// Screen slot for the position argument of scoreboardDigits_drawNumber. The top row is the two scores and the inning.
typedef enum _SCOREBOARD_POSITION {
    SCOREBOARD_POSITION_TEAM_1_SCORE = 0,
    SCOREBOARD_POSITION_INNING = 1,
    SCOREBOARD_POSITION_TEAM_0_SCORE = 2,
    SCOREBOARD_POSITION_BALLS = 3,
    SCOREBOARD_POSITION_STRIKES = 4,
    SCOREBOARD_POSITION_OUTS = 5,
} SCOREBOARD_POSITION;

// The texture holds the digits side by side.
#define DIGIT_TEXTURE_STEP 50.0f
#define DIGIT_TEXTURE_WIDTH 512.0f
#define DIGIT_WIDTH 1.8f

f32 scoreboardDigitCorners[4][3] = {
    {0.0f, 0.0f, 101.785f},
    {1.8f, 0.0f, 101.785f},
    {1.8f, 2.28f, 101.785f},
    {0.0f, 2.28f, 101.785f},
};
f32 scoreboardDigitTexCoords[4][2] = {
    {0.0f, 0.0f},
    {0.09765625f, 0.0f},
    {0.09765625f, 1.0f},
    {0.0f, 1.0f},
};
DrawCallbackNode scoreboardDigitDraws[2] = {
    { 0, scoreboardDigits_draw },
    { 0, scoreboardDigits_draw },
};

static s32 scoreboardDigitValues[DEMO_VALUE(3, 9)]; // the demos don't use it
static u8 scoreboardDigitsStopRequested;
static s32 scoreboardTextureIndex;
static void* scoreboardTexture;
static u8 lbl_3_bss_D6E0;

// .text:0x0016E338 size:0x6C mapped:0x807AD3CC
#if VERSION >= VERSION_US
void scoreboardDigits_start(void* texture, int subTexture) {
    if (texture != NULL && (int)*(u16*)texture - 1 >= subTexture) {
        scoreboardTexture = texture;
        scoreboardTextureIndex = subTexture;
        scoreboardDigitsStopRequested = FALSE;
        memset(scoreboardDigitValues, 0, SCOREBOARD_VALUE_COUNT * sizeof(s32));
        insertSceneTask(scoreboardDigits_update, 5);
    }
}
#else
void scoreboardDigits_start(void) {
    scoreboardDigitsStopRequested = FALSE;
#if VERSION >= VERSION_JP // the demos draw the current score and count, without a stored copy
    memset(scoreboardDigitValues, 0, SCOREBOARD_VALUE_COUNT * sizeof(s32));
#endif
    insertSceneTask(scoreboardDigits_update, 5);
}
#endif

// .text:0x0016E328 size:0x10 mapped:0x807AD3BC
void scoreboardDigits_stop(void) {
    scoreboardDigitsStopRequested = TRUE;
}

// .text:0x0016E2FC size:0x2C mapped:0x807AD390
void scoreboardDigits_setTexture(void* texture, int subTexture) {
    if (texture == NULL) {
        return;
    }
    if ((int)*(u16*)texture - 1 < subTexture) {
        return;
    }
    scoreboardTexture = texture;
    scoreboardTextureIndex = subTexture;
}

// .text:0x0016E1EC size:0x110 mapped:0x807AD280
void scoreboardDigits_update(void) {
    if (scoreboardDigitsStopRequested | (hugeAnimStruct.stadiumLoaded == FALSE) | (*(u32*)&scoreboardTexture == 0)) {
        scoreboardTexture = NULL;
        scoreboardTextureIndex = -1;
        scoreboardDigitsStopRequested = FALSE;
        removeCurrentDrawingItem();
    }
#if VERSION >= VERSION_JP // the demos have no stored copy to hold still during a home run
    if ((g_GameLogic.gameStatus != GAME_STATUS_HOMERUN_END) &
        (g_GameLogic.gameStatus != GAME_STATUS_HOMERUN_LAP)) {
        scoreboardDigits_updateValues();
    }
#endif
    addDrawCallback(1, &scoreboardDigitDraws[drawBufferIndex]);
}

#if VERSION >= VERSION_JP // the demos draw the live numbers and keep no copy
// .text:0x0016E1A0 size:0x4C mapped:0x807AD234
void scoreboardDigits_updateValues(void) {
    scoreboardDigitValues[SCOREBOARD_SCORE_TEAM_1] = g_Scores.scores[1].total;
    scoreboardDigitValues[SCOREBOARD_SCORE_TEAM_0] = g_Scores.scores[0].total;
    scoreboardDigitValues[SCOREBOARD_INNING] = g_Scores.Inning;
    scoreboardDigitValues[SCOREBOARD_STRIKES] = g_BallsStrikesOuts.strikes;
    scoreboardDigitValues[SCOREBOARD_BALLS] = g_BallsStrikesOuts.balls;
    scoreboardDigitValues[SCOREBOARD_OUTS] = g_BallsStrikesOuts.outs;
}
#endif

// .text:0x0016DFC4 size:0x1DC mapped:0x807AD058
void scoreboardDigits_draw(DrawCallbackNode* node) {
    u32 i;
    scoreboardDigits_setupGX();
    for (i = 0; i < SCOREBOARD_VALUE_COUNT; i++) {
        scoreboardDigits_drawNumber(i);
    }
}

// .text:0x0016DB6C size:0x458 mapped:0x807ACC00
// Draws one of the six numbers: score, inning, score on top and balls, strikes, outs below.
void scoreboardDigits_drawNumber(u8 position) {
    f32 x;
    f32 y;
    int value;
    int tens;

    switch (position) {
    case SCOREBOARD_POSITION_TEAM_1_SCORE:
        x = -15.438f;
        y = -12.96f;
        value = DEMO_VALUE(g_Scores.scores[1].total, scoreboardDigitValues[SCOREBOARD_SCORE_TEAM_1]);
        break;
    case SCOREBOARD_POSITION_INNING:
        x = -10.878f;
        y = -12.96f;
        value = DEMO_VALUE(g_Scores.Inning, scoreboardDigitValues[SCOREBOARD_INNING]);
        break;
    case SCOREBOARD_POSITION_TEAM_0_SCORE:
        x = -6.318f;
        y = -12.96f;
        value = DEMO_VALUE(g_Scores.scores[0].total, scoreboardDigitValues[SCOREBOARD_SCORE_TEAM_0]);
        break;
    case SCOREBOARD_POSITION_BALLS:
        x = -15.438f;
        y = -9.0f;
        value = DEMO_VALUE(g_BallsStrikesOuts.balls, scoreboardDigitValues[SCOREBOARD_BALLS]);
        break;
    case SCOREBOARD_POSITION_STRIKES:
        x = -10.878f;
        y = -9.0f;
        value = DEMO_VALUE(g_BallsStrikesOuts.strikes, scoreboardDigitValues[SCOREBOARD_STRIKES]);
        break;
    case SCOREBOARD_POSITION_OUTS:
        x = -6.318f;
        y = -9.0f;
        value = DEMO_VALUE(g_BallsStrikesOuts.outs, scoreboardDigitValues[SCOREBOARD_OUTS]);
        break;
    default:
        return;
    }
    tens = (value % 100) / 10;
    if (tens != 0) {
        scoreboardDigits_drawDigit(tens, x, y);
    }
    x += DIGIT_WIDTH;
    scoreboardDigits_drawDigit(value % 10, x, y);
}

// .text:0x0016D9B0 size:0x1BC mapped:0x807ACA44
void scoreboardDigits_setupGX(void) {
    GXSetZMode(GX_ENABLE, GX_LEQUAL, GX_DISABLE);
    GXSetCullMode(GX_CULL_NONE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_DISABLE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_DISABLE, GX_TEVPREV);
    GXLoadPosMtxImm(getCameraByMode(getCurrentDrawView())->view, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXSetProjection(getCameraByMode(getCurrentDrawView())->proj, GX_PERSPECTIVE);
    loadParticleTexture(scoreboardTexture, scoreboardTextureIndex, 0, 0);
}

// .text:0x0016D810 size:0x1A0 mapped:0x807AC8A4
void scoreboardDigits_drawDigit(int digit, f32 x, f32 y) {
    GXColor color = { 0xFF, 0xFF, 0xFF, 0xFF };
    f32 u = DIGIT_TEXTURE_STEP * digit / DIGIT_TEXTURE_WIDTH;
    int i;

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (i = 0; i < 4; i++) {
        GXPosition3f32(x + scoreboardDigitCorners[i][0], y + scoreboardDigitCorners[i][1], scoreboardDigitCorners[i][2]);
        GXColor1u32(BE32(*(u32*)&color));
        GXTexCoord2f32(u + scoreboardDigitTexCoords[i][0], scoreboardDigitTexCoords[i][1]);
    }
    GXEnd();
}
