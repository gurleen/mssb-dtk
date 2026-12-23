#include "menus/challenge/challenge_tables.h"
#include "main/sound/sound_ids.h"
#include "menus/system/menu_camera.h"
#include "game/minigame/minigame_types.h"
#define REP_HEADER_DATA_FN getRepHeaderData_menus_challenge_tables
#include "header_rep_data.h"

/* The Challenge mode's tuning tables: map nodes and positions, shop prices,
 * minigame coins, movie cues and camera presets. Only other files read them.
 * The unreferenced ones carry the type their neighbours and values suggest. */

u8 challengeBowserJrCounterStart[CHALLENGE_DIFFICULTY_COUNT] = { 5, 3, 2, 1 };
s16 challengeRandomEncounterChances[CHALLENGE_DIFFICULTY_COUNT][4] = {
    { 0, 0, 0, 1 },
    { 20, 20, 10, 1 },
    { 30, 20, 10, 1 },
    { 50, 20, 10, 1 },
};
E(u8, MINI_GAME_ID) challengeMinigameIds[CHALLENGE_MINIGAME_OPPONENT_COUNT] = {
    MINI_GAME_ID_BOBOMB_DERBY, MINI_GAME_ID_WALLBALL, MINI_GAME_ID_CHAINCHOMP_SPRINT,
    MINI_GAME_ID_BARREL_BATTER, MINI_GAME_ID_PIRANHA_PANIC,
};
s16 barrierBreakEventTimers[CHALLENGE_DIFFICULTY_COUNT] = { 80, 100, 120, 150 };
s16 lbl_2_data_2E74[6] = { 14, 14, 14, 14, 14, 20 }; // unreferenced
s16 challengeCaptainStepCues[CHALLENGE_CAPTAIN_COUNT][3] = {
    { 16, 7, 15 }, { 22, 8, 19 }, { 17, 8, 17 },
    { 20, 9, 19 }, { 14, 7, 14 }, { 36, 13, 31 },
};
// Three nodes and one object of the map lie somewhere else in the demos.
Vec challengeMapNodePositions[CHALLENGE_MAP_NODE_COUNT] = {
    { -4.331f, 0.0f, -5.65f }, { -4.056f, 0.0f, -4.13f }, { -5.567f, 0.0f, -3.839f },
    { -7.37f, 0.0f, -3.48f }, { -5.352f, 0.0f, -2.462f }, { -5.007f, 0.0f, -1.103f },
    { -5.571f, 0.0f, -0.885f }, { -4.665f, 0.0f, 0.173f }, { -6.349f, 0.0f, 0.677f },
    { -7.38f, 0.0f, 1.3f }, { -4.688f, 0.0f, 1.332f }, { -4.93f, 0.0f, 1.896f },
    { -1.96f, 0.0f, -4.5f }, { -1.31f, 0.0f, -4.44f }, { 0.5f, 0.0f, -6.42f },
    { 0.348f, 0.0f, -4.369f }, { -3.836f, 0.0f, -2.923f }, { -3.405f, 0.0f, -1.548f },
    { -3.073f, 0.0f, -0.285f }, { -2.101f, 0.0f, -0.276f }, { -0.681f, 0.0f, -0.204f },
    { 1.376f, 0.0f, -0.214f }, { DEMO_VALUE(-3.827f, -3.6f), 0.0f, DEMO_VALUE(1.559f, 2.0f) }, { DEMO_VALUE(-2.464f, -2.59f), 0.0f, DEMO_VALUE(1.727f, 2.11f) },
    { DEMO_VALUE(-0.248f, -0.81f), 0.0f, DEMO_VALUE(1.784f, 1.95f) }, { 0.764f, 0.0f, 1.706f }, { 0.354f, 0.0f, 2.577f },
    { 1.56f, 0.0f, 2.0f }, { 1.35f, 0.0f, 3.51f }, { 2.437f, 0.0f, -0.823f },
    { 3.578f, 0.0f, -1.647f }, { 3.878f, 0.0f, -2.361f }, { 4.257f, 0.0f, -3.175f },
    { 4.459f, 0.0f, -4.542f }, { 4.49f, 0.0f, -5.736f }, { 4.96f, 0.0f, -2.977f },
    { 5.718f, 0.0f, -2.848f }, { 6.013f, 0.0f, -3.712f }, { 4.464f, 0.0f, -1.51f },
    { 5.393f, 0.0f, -1.484f }, { 5.393f, 0.0f, -0.565f }, { 6.459f, 0.0f, 1.049f },
    { 6.845f, 0.0f, 2.242f }, { -6.27f, 0.0f, -3.58f }, { -0.47f, 0.0f, -5.54f },
    { 1.66f, 0.0f, 2.59f }, { -3.1f, 0.0f, -4.31f }, { 1.18f, 0.0f, 0.79f },
    { -2.98f, 0.0f, 0.11f }, { -0.56f, 0.0f, -13.19f }, { -0.45f, 0.0f, -13.19f },
};
Vec lbl_2_data_3108[6] = { // unreferenced
    { -6.75f, 0.0f, -2.5f }, { -7.4f, 0.0f, 1.3f }, { 4.5f, 0.0f, -5.8f },
    { 0.9f, 0.0f, 3.95f }, { -0.25f, 0.0f, -4.4f }, { 5.79f, 0.0f, -0.37f },
};
Vec challengeMapExtraActorPositions[6] = {
    { -4.83f, 0.0f, -5.43f }, { -5.93f, 0.0f, 3.55f }, { 7.2f, 0.0f, -4.56f },
    { -1.25f, 0.0f, 3.66f }, { 1.26f, 0.0f, -3.38f }, { 6.49f, 0.0f, 2.6f },
};
ChallengeMapObjectPlacement challengeMapObjectPlacements[42] = {
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { -9.94f, 0.0f, -13.66f }, 0.4f, 1 },
    { { -12.0f, 0.0f, 7.0f }, -0.6f, 1 }, { { 14.6f, 0.0f, -10.02f }, 0.5f, 1 },
    { { -1.35f, 0.0f, 7.98f }, -0.0f, 1 }, { { 2.62f, 0.0f, -8.31f }, 0.8f, 1 },
    { { 15.05f, 0.0f, 7.84f }, 0.3f, 1 }, { { 14.6f, 0.0f, -10.02f }, 0.5f, 1 },
    { { 12.04f, 0.0f, 0.93f }, 0.4f, 1 }, { { 12.04f, 0.0f, 0.93f }, 0.4f, 1 },
    { { -9.98f, 0.4f, -14.31f }, 0.0f, 1 }, { { -11.04f, -1.0f, 3.95f }, -0.0f, 1 },
    { { 12.53f, -2.05f, -10.65f }, 0.0f, 1 }, { { -2.0f, -0.5f, 6.25f }, 0.0f, 1 },
    { { 3.02f, -1.35f, -11.38f }, 0.0f, 1 }, { { 12.98f, -1.2f, 6.35f }, 0.0f, 1 },
    { { -9.98f, 0.4f, -14.31f }, 0.0f, 0 }, { { -11.04f, -1.0f, 3.95f }, -0.0f, 0 },
    { { 12.53f, -2.05f, -10.65f }, 0.0f, 0 }, { { -2.0f, -0.5f, 6.25f }, 0.0f, 0 },
    { { 3.02f, -1.35f, -11.38f }, 0.0f, 0 }, { { 12.98f, -1.2f, 6.35f }, 0.0f, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 1 }, { { -12.96f, 0.0f, -0.8f }, -0.8f, 0 },
    { { -1.0f, 0.0f, -2.63f }, 0.0f, 1 }, { { -5.74f, 0.0f, DEMO_VALUE(1.58f, 1.54f) }, 0.0f, 1 },
    { { -3.02f, 0.0f, -26.57f }, 0.0f, 1 }, { { 2.5f, 0.0f, -25.4f }, 0.0f, 1 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 1 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 1 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 },
    { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 }, { { 0.0f, 0.0f, 0.0f }, 0.0f, 0 },
};
MovieCue challengeMovieCues[2][8] = {
    {
        { 50, US_JP(120, 100), US_JP(921, 925) }, { 130, US_JP(240, 200), US_JP(922, 926) }, { 250, US_JP(320, 300), US_JP(923, 927) }, { 330, US_JP(430, 400), US_JP(924, 928) },
        { 440, 500, US_JP(925, 929) }, { -1, -1, 0 }, { -1, -1, 0 }, { -1, -1, 0 },
    },
    {
        { 50, US_JP(120, 100), US_JP(931, 935) }, { 130, US_JP(240, 200), US_JP(932, 936) }, { 250, US_JP(320, 300), US_JP(933, 937) }, { 330, US_JP(430, 400), US_JP(934, 938) },
        { 440, 500, US_JP(935, 939) }, { -1, -1, 0 }, { -1, -1, 0 }, { -1, -1, 0 },
    },
};
s32 recordsCharacterCameraPresets[] = {
    2, 2, 8, 0, 3, 3, 3, 0, 0, 6, 4, 7, 2, 0, 2, 0,
    0, 2, 1, 2, 3, 8, 0, 2, 0, 2, 4, 5, 0, 1, 1, 2,
};
CHECK_ROWS(recordsCharacterCameraPresets, NUM_BASE_CHARACTERS);
/* Unreferenced. Each row of lbl_2_data_3624 splits the first lbl_2_data_3620[row]
 * entries into equal groups. */
u8 lbl_2_data_3620[4] = { 20, 24, 25, 30 };
u8 lbl_2_data_3624[4][30] = {
    { 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4 },
};
ChallengeMapObjectPlacement recordsMapObjectPlacements[4] = {
    { { 2.49f, 0.15f, -1.0f }, -0.2f, 0 }, { { 3.09f, 0.15f, -1.0f }, -0.0f, 0 },
    { { 3.72f, 0.15f, -1.0f }, 0.0f, 0 }, { { 4.38f, 0.2f, -0.64f }, 0.2f, 0 },
};
s16 challengeShopItemIsStarItem[CHALLENGE_SHOP_ITEM_COUNT] = {
    0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0,
};
/* The character each star item belongs to; the other items hold 0. */
E(s16, CHAR_ID) challengeShopItemCharacters[CHALLENGE_SHOP_ITEM_COUNT] = {
    CHAR_ID_MARIO, CHAR_ID_MARIO, CHAR_ID_MARIO, CHAR_ID_MARIO,
    CHAR_ID_MARIO, CHAR_ID_MARIO, CHAR_ID_MARIO, CHAR_ID_LUIGI,
    CHAR_ID_PEACH, CHAR_ID_DAISY, CHAR_ID_WARIO, CHAR_ID_WALUIGI,
    CHAR_ID_YOSHI, CHAR_ID_BIRDO, CHAR_ID_DK, CHAR_ID_DIDDY,
    CHAR_ID_BOWSER, CHAR_ID_BOWSERJR, CHAR_ID_MARIO, CHAR_ID_MARIO,
};
s16 challengeShopItemIsEquippable[CHALLENGE_SHOP_ITEM_COUNT] = {
    1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
};
s16 challengeShopItemPrices[CHALLENGE_SHOP_ITEM_COUNT][CHALLENGE_DIFFICULTY_COUNT] = {
    { 100, 150, 180, 200 }, // CHALLENGE_SHOP_ITEM_NICE_BAT
    { 100, 150, 180, 200 }, // CHALLENGE_SHOP_ITEM_POWER_BAT
    { 100, 150, 180, 200 }, // CHALLENGE_SHOP_ITEM_SUPER_BALL
    { 100, 150, 180, 200 }, // CHALLENGE_SHOP_ITEM_LUCKY_GLOVE
    { 100, 150, 180, 200 }, // CHALLENGE_SHOP_ITEM_DASH_SPIKES
    { 100, 150, 180, 200 }, // CHALLENGE_SHOP_ITEM_BUDDY_EMBLEM
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_RED_FIREBALL
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_GREEN_FIREBALL
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_LOVELY_HEART
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_PRETTY_FLOWERS
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_GNARLY_GARLIC
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_WHISKERED_EGGPLANT
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_EGG
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_PINK_EGG
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_KING_BANANA
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_CHIMP_BANANA
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_BULLET_BILL
    { 200, 200, 200, 200 }, // CHALLENGE_SHOP_ITEM_JR_MASK
    { 500, 500, 500, 500 }, // CHALLENGE_SHOP_ITEM_SECRET_MAP
    { 600, 700, 800, 900 }, // CHALLENGE_SHOP_ITEM_SUPERSTAR
};
f32 challengeMinigameScoreCoins[CHALLENGE_MINIGAME_OPPONENT_COUNT][3] = {
    { 0.1f, 0.1f, 0.1f }, { 0.3f, 0.5f, 1.0f }, { 3.0f, 5.0f, 7.0f },
    { 0.1f, 0.1f, 0.1f }, { 1.0f, 1.5f, 2.0f },
};
s32 challengeMinigameWinCoins[CHALLENGE_MINIGAME_OPPONENT_COUNT][3] = {
    { 100, 150, 200 }, { 100, 150, 200 }, { 100, 150, 200 },
    { 100, 150, 200 }, { 100, 150, 200 },
};
s32 challengeMinigameLossCoins[CHALLENGE_MINIGAME_OPPONENT_COUNT][3] = {
    { -50, -100, -150 }, { -50, -100, -150 }, { -50, -100, -150 },
    { -50, -100, -150 }, { -50, -100, -150 },
};
s32 challengeToyFieldLossCoins = -100;
s32 challengeMapObjectCoins = 100;
E(s16, CHAR_ID) challengeUnlockedCharacters[CHALLENGE_CAPTAIN_COUNT] = {
    CHAR_ID_MONTY, CHAR_ID_TOADETTE, CHAR_ID_PETEY,
    CHAR_ID_DIXIE, CHAR_ID_BABYLUIGI, CHAR_ID_BRO_HAMMER,
};
#if VERSION >= VERSION_US
s16 yesNoPromptKinds[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
#endif

CamPreset menuCameraPresets[20] = {
    { { -0.730432f, -0.705668f, -9.87143f }, { -0.47468f, -0.79242f, -8.908588f }, 906.0f, 2708.0f, 1.0f },
    { { 3.395215f, -0.1973047f, -6.424299f }, { 3.396461f, -0.1760224f, -5.424527f }, 65314.0f, 0.0f, 1.0f },
    { { US_JP(1.952406f, 1.530796f), -1.27543f, US_JP(-12.41054f, -12.425465f) }, { US_JP(1.917041f, 1.495431f), US_JP(-1.291824f, -1.291823f), US_JP(-11.4113f, -11.426225f) }, 171.0f, 65167.0f, 1.0f },
    { { US_JP(2.369277f, 1.904462f), -1.208047f, US_JP(-17.374329f, -17.378525f) }, { US_JP(2.358071f, 1.893256f), US_JP(-1.251752f, -1.251751f), US_JP(-16.374329f, -16.379543f) }, 456.0f, 65419.0f, 1.0f },
    { { US_JP(1.690731f, 1.284507f), -1.132852f, US_JP(-12.603273f, -12.607829f) }, { US_JP(1.679518f, 1.273294f), -1.158735f, US_JP(-11.603671f, -11.608227f) }, 270.0f, 65419.0f, 1.0f },
    { { US_JP(1.807158f, 1.439994f), -1.073281f, US_JP(-12.883222f, -12.88734f) }, { US_JP(1.795947f, 1.428783f), -1.104052f, US_JP(-11.883758f, -11.887876f) }, 321.0f, 65419.0f, 1.0f },
    { { US_JP(1.681485f, 1.298697f), -0.96f, US_JP(-11.779107f, -11.783401f) }, { US_JP(1.670277f, 1.287488f), -0.998244f, US_JP(-10.779902f, -10.784196f) }, 399.0f, 65419.0f, 1.0f },
    { { US_JP(4.063792f, 3.299305f), -1.052774f, US_JP(-21.944992f, -21.986742f) }, { US_JP(4.009405f, 3.244918f), -1.123852f, US_JP(-20.949005f, -20.990755f) }, 742.0f, 64967.0f, 1.0f },
    { { US_JP(2.823607f, 2.375064f), -0.674844f, US_JP(-16.09472f, -16.119345f) }, { US_JP(2.768934f, 2.32039f), -0.745922f, US_JP(-15.098749f, -15.123373f) }, 742.0f, 64964.0f, 1.0f },
    { { US_JP(2.154075f, 1.704708f), -1.307656f, US_JP(-16.29751f, -16.286938f) }, { US_JP(2.142866f, 1.693499f), US_JP(-1.3459f, -1.345901f), US_JP(-15.298305f, -15.287732f) }, 399.0f, 65419.0f, 1.0f },
    { { US_JP(1.91661f, 1.46742f), -1.14457f, US_JP(-14.170815f, -14.175852f) }, { US_JP(1.905402f, 1.456211f), -1.182814f, US_JP(-13.17161f, -13.176646f) }, 399.0f, 65419.0f, 1.0f },
    { { 0.0f, -20.5f, -28.5f }, { 0.0f, -20.0f, -28.0f }, 59449.0f, 0.0f, 1.0f },
    { { 3.12677f, -70.07641f, -154.09785f }, { 3.107514f, -69.64202f, -153.19734f }, 60849.0f, 65313.0f, 1.0f },
    { { 0.0f, -20.5f, -28.5f }, { 0.0f, -20.0f, -28.0f }, 59449.0f, 0.0f, 1.2f },
    { { -9.216555f, -27.851788f, -50.533867f }, { -9.216555f, -27.28859f, -49.707546f }, 59296.0f, 0.0f, 1.0f },
    { { -11.228273f, -27.851788f, -34.756523f }, { -11.228273f, -27.28859f, -33.930202f }, 59296.0f, 0.0f, 1.0f },
    { { 12.525633f, -27.851788f, -49.13543f }, { 12.525633f, -27.28859f, -48.30911f }, 59296.0f, 0.0f, 1.0f },
    { { -0.747805f, -27.851788f, -34.233086f }, { -0.747805f, -27.28859f, -34.406765f }, 59296.0f, 0.0f, 1.0f },
    { { 1.916258f, -27.851788f, -47.1159f }, { 1.916258f, -27.28859f, -46.289577f }, 59296.0f, 0.0f, 1.0f },
    { { 11.974852f, -27.851788f, -36.096367f }, { 11.974852f, -27.28859f, -35.270046f }, 59296.0f, 0.0f, 1.0f },
};

CamSpringParams menuCameraSpringParams[3] = {
    { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 8.0f, 2.0f, 0.001f, 8.0f, 2.0f, 0.001f },
    { 14.0f, 8.0f, 0.001f, 14.0f, 8.0f, 0.001f },
};

/* Unreferenced: two rows of two map nodes, their lengths and pointers to them. */
s16 lbl_2_data_3BF8[2] = { 4, 7 };
s16 lbl_2_data_3BFC[2] = { 30, 31 };
s16 lbl_2_data_3C00[2] = { 2, 2 };
s16 *lbl_2_data_3C04[2] = { lbl_2_data_3BF8, lbl_2_data_3BFC };

s16 challengeOpponentPatrolNodes0[2] = { 3, 43 };
s16 challengeOpponentPatrolNodes1[2] = { 9, 8 };
s16 challengeOpponentPatrolNodes2[2] = { 34, 33 };
s16 challengeOpponentPatrolNodes3[2] = { 28, 45 };
s16 challengeOpponentPatrolNodes4[2] = { 14, 44 };
s16 challengeOpponentPatrolLengths[CHALLENGE_MINIGAME_OPPONENT_COUNT] = { 2, 2, 2, 2, 2 };
s16 *challengeOpponentPatrolNodes[CHALLENGE_MINIGAME_OPPONENT_COUNT] = {
    challengeOpponentPatrolNodes0, challengeOpponentPatrolNodes1, challengeOpponentPatrolNodes2, challengeOpponentPatrolNodes3, challengeOpponentPatrolNodes4,
};
s32 challengeCaptainWinVoices[CHALLENGE_MAP_CAPTAIN_COUNT] = {
    CHALLENGE_SOUND_WIN_MARIO,
    CHALLENGE_SOUND_WIN_PEACH,
    CHALLENGE_SOUND_WIN_WARIO,
    CHALLENGE_SOUND_WIN_DK,
    CHALLENGE_SOUND_WIN_YOSHI,
    CHALLENGE_SOUND_WIN_BOWSER,
    CHALLENGE_SOUND_WIN_BOWSERJR,
};
s32 challengeCaptainLossVoices[CHALLENGE_MAP_CAPTAIN_COUNT] = {
    CHALLENGE_SOUND_LOSS_MARIO,
    CHALLENGE_SOUND_LOSS_PEACH,
    CHALLENGE_SOUND_LOSS_WARIO,
    CHALLENGE_SOUND_LOSS_DK,
    CHALLENGE_SOUND_LOSS_YOSHI,
    CHALLENGE_SOUND_LOSS_BOWSER,
    CHALLENGE_SOUND_LOSS_BOWSERJR,
};
s16 lbl_2_data_3C78[6] = { 0, 1, 4, 3, 2, 5 }; // unreferenced
ChallengeMapAnim challengeMapAnims[10] = {
    { 0, 0, 1 }, { 1, 0, 1 }, { 2, 0, 0 }, { 3, 0, 0 }, { 4, 0, 0 },
    { 5, 0, 1 }, { 6, 0, 1 }, { 7, 0, 1 }, { 8, 0, 0 }, { 9, 0, 1 },
};
E(u8, STADIUM_ID) challengeCaptainStadiums[CHALLENGE_MAP_CAPTAIN_COUNT] = {
    STADIUM_ID_MARIO_STADIUM, STADIUM_ID_PEACH_GARDEN, STADIUM_ID_WARIO_PALACE, STADIUM_ID_DK_JUNGLE,
    STADIUM_ID_YOHSI_PARK, STADIUM_ID_BOWSERS_CASTLE, STADIUM_ID_TOY_FIELD,
};
u8 challengeCaptainUnlockIndex[CHALLENGE_CAPTAIN_COUNT] = { 0, 1, 2, 4, 3, 5 };
E(u8, CHAR_ID) challengeMapActorCharacters[13] = {
    CHAR_ID_MARIO, CHAR_ID_BOWSERJR, CHAR_ID_PIANTA_BLUE, CHAR_ID_TOAD_RED,
    CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_KOOPA_GREEN, CHAR_ID_SHYGUY_RED,
};
u8 challengeCaptainPortraits[CHALLENGE_CAPTAIN_COUNT] = { 0, 1, 4, 3, 2, 5 };
/* The captain whose area opens at each stage. */
E(s16, CHALLENGE_CAPTAIN) challengeAreaOrder[CHALLENGE_CAPTAIN_COUNT][6] = {
    {
        CHALLENGE_CAPTAIN_MARIO, CHALLENGE_CAPTAIN_PEACH, CHALLENGE_CAPTAIN_YOSHI,
        CHALLENGE_CAPTAIN_DK, CHALLENGE_CAPTAIN_WARIO, CHALLENGE_CAPTAIN_BOWSER,
    },
    {
        CHALLENGE_CAPTAIN_PEACH, CHALLENGE_CAPTAIN_MARIO, CHALLENGE_CAPTAIN_DK,
        CHALLENGE_CAPTAIN_WARIO, CHALLENGE_CAPTAIN_YOSHI, CHALLENGE_CAPTAIN_BOWSER,
    },
    {
        CHALLENGE_CAPTAIN_WARIO, CHALLENGE_CAPTAIN_DK, CHALLENGE_CAPTAIN_PEACH,
        CHALLENGE_CAPTAIN_YOSHI, CHALLENGE_CAPTAIN_MARIO, CHALLENGE_CAPTAIN_BOWSER,
    },
    {
        CHALLENGE_CAPTAIN_DK, CHALLENGE_CAPTAIN_YOSHI, CHALLENGE_CAPTAIN_WARIO,
        CHALLENGE_CAPTAIN_MARIO, CHALLENGE_CAPTAIN_PEACH, CHALLENGE_CAPTAIN_BOWSER,
    },
    {
        CHALLENGE_CAPTAIN_YOSHI, CHALLENGE_CAPTAIN_WARIO, CHALLENGE_CAPTAIN_MARIO,
        CHALLENGE_CAPTAIN_PEACH, CHALLENGE_CAPTAIN_DK, CHALLENGE_CAPTAIN_BOWSER,
    },
    {
        CHALLENGE_CAPTAIN_BOWSER, CHALLENGE_CAPTAIN_WARIO, CHALLENGE_CAPTAIN_YOSHI,
        CHALLENGE_CAPTAIN_DK, CHALLENGE_CAPTAIN_PEACH, CHALLENGE_CAPTAIN_MARIO,
    },
};
/* Node reached with up, down, left and right; -1 where there is none. */
s16 challengeMapNodeLinks[CHALLENGE_MAP_NODE_COUNT][4] = {
    { 1, -1, -1, -1 }, { 16, 0, 2, 46 }, { 4, -1, 43, 1 }, { -1, -1, -1, 43 }, { 5, 2, -1, -1 },
    { 7, 4, 6, -1 }, { -1, -1, -1, 5 }, { 10, 5, 8, 18 }, { -1, -1, 9, 7 }, { -1, -1, -1, 8 },
    { 11, 7, -1, 22 }, { -1, 10, -1, -1 }, { -1, -1, 46, 13 }, { -1, 44, 12, 15 }, { 44, -1, 44, -1 },
    { -1, -1, 13, -1 }, { 17, 1, -1, -1 }, { 18, 16, -1, -1 }, { 48, 17, 7, 19 }, { -1, -1, 18, 20 },
    { -1, -1, 19, 21 }, { 47, -1, 20, 29 }, { -1, -1, 10, 23 }, { -1, -1, 22, 24 }, { -1, -1, 23, 25 },
    { 26, 47, 24, 27 }, { -1, 25, -1, -1 }, { 45, -1, 25, -1 }, { -1, 45, -1, -1 }, { 21, 30, 21, 30 },
    { 29, 31, 29, 38 }, { 30, 32, -1, -1 }, { 31, 33, -1, 35 }, { 32, 34, -1, -1 }, { 33, -1, -1, -1 },
    { -1, -1, 32, 36 }, { 39, 37, 35, -1 }, { 36, -1, -1, -1 }, { -1, -1, 30, 39 }, { 40, 36, 38, -1 },
    { 41, 39, -1, 41 }, { 42, 40, -1, -1 }, { -1, 41, -1, -1 }, { -1, -1, 3, 2 }, { 13, 14, 13, 14 },
    { 28, 27, -1, -1 }, { -1, -1, 1, 12 }, { 25, 21, -1, -1 }, { -1, -1, -1, -1 }, { -1, -1, -1, -1 },
    { -1, -1, 49, -1 },
};
s16 challengeMapStartNodes[CHALLENGE_CAPTAIN_COUNT] = { 0, 11, 37, 26, 15, 42 };
s16 challengeMapOpponentNodes[CHALLENGE_MINIGAME_OPPONENT_COUNT] = { 3, 9, 34, 28, 14 };
s16 challengeOpponentSideNodes[CHALLENGE_MINIGAME_OPPONENT_COUNT] = { 43, 8, 33, 45, 44 };
s16 bowserJrStartNodesEast[2] = { 4, 7 };
s16 bowserJrStartNodesWest[2] = { 30, 31 };
f32 challengeCaptainRadii[CHALLENGE_CAPTAIN_COUNT] = { 0.4f, 0.4f, 0.4f, 0.5f, 0.4f, 0.5f };
f32 challengeMapActorRadii[8] = { 0.35f, 0.35f, 0.35f, 0.35f, 0.35f, 0.35f, 0.35f, 0.35f };
f32 challengeCaptainExtraRadii[CHALLENGE_CAPTAIN_COUNT] = { 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f };
#if VERSION >= VERSION_JP // in the demos every captain walks at the same speed
f32 challengeCaptainWalkSpeeds[CHALLENGE_CAPTAIN_COUNT] = { 0.04f, 0.04f, 0.04f, 0.04f, 0.04f, 0.024f };
#endif
f32 challengeMapObjectRadius = 0.35f;
u8 challengeStartingOpenAreas[CHALLENGE_CAPTAIN_COUNT][9] = {
    { 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    { 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    { 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    { 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    { 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    { 1, 1, 1, 1, 1, 1, 1, 1, 1 },
};

#define NONE 0xFF
#define MARIO CHALLENGE_CAPTAIN_MARIO
#define PEACH CHALLENGE_CAPTAIN_PEACH
#define WARIO CHALLENGE_CAPTAIN_WARIO
#define DK CHALLENGE_CAPTAIN_DK
#define YOSHI CHALLENGE_CAPTAIN_YOSHI
#define BOWSER CHALLENGE_CAPTAIN_BOWSER

/* The map starts out the same for every captain, except for nodes 40 and 41
 * when Bowser is the captain. */
#define NODE_CAPTAIN CHALLENGE_NODE_CAPTAIN
#define NODE_EMPTY CHALLENGE_NODE_EMPTY
#define NODE_TOY_FIELD CHALLENGE_NODE_TOY_FIELD
#define NODE_SHOP CHALLENGE_NODE_SHOP
#define NODE_WARP_7 CHALLENGE_NODE_WARP_7
#define NODE_WARP_8 CHALLENGE_NODE_WARP_8
#define MAP_NODES(node40Kind, node41IsBlocked) \
    { \
        { 0, MARIO, 0, NODE_CAPTAIN, MARIO, 0, NONE }, { 1, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 2, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 3, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 4, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 5, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 6, PEACH, 0, NODE_SHOP, NONE, 0, NONE }, { 7, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, { 8, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 9, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, { 10, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, { 11, PEACH, 0, NODE_CAPTAIN, PEACH, 0, NONE }, \
        { 12, YOSHI, 0, NODE_EMPTY, NONE, 0, NONE }, { 13, YOSHI, 0, NODE_EMPTY, NONE, 0, NONE }, { 14, YOSHI, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 15, YOSHI, 0, NODE_CAPTAIN, YOSHI, 0, NONE }, { 16, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 17, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 18, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, { 19, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, { 20, DK, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 21, DK, 0, NODE_EMPTY, NONE, 0, NONE }, { 22, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, { 23, PEACH, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 24, DK, 0, NODE_EMPTY, NONE, 0, NONE }, { 25, DK, 0, NODE_EMPTY, NONE, 0, NONE }, { 26, DK, 0, NODE_CAPTAIN, DK, 0, NONE }, \
        { 27, DK, 0, NODE_EMPTY, NONE, 0, NONE }, { 28, DK, 0, NODE_EMPTY, NONE, 0, NONE }, { 29, DK, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 30, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 31, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 32, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 33, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 34, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 35, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 36, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 37, WARIO, 0, NODE_CAPTAIN, WARIO, 0, NONE }, { 38, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 39, WARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 40, BOWSER, 0, node40Kind, NONE, 0, NONE }, { 41, BOWSER, 0, NODE_EMPTY, NONE, node41IsBlocked, NONE }, \
        { 42, BOWSER, 0, NODE_CAPTAIN, BOWSER, 0, NONE }, { 43, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 44, YOSHI, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 45, DK, 0, NODE_EMPTY, NONE, 0, NONE }, { 46, MARIO, 0, NODE_EMPTY, NONE, 0, NONE }, { 47, DK, 0, NODE_EMPTY, NONE, 0, NONE }, \
        { 48, PEACH, 0, NODE_WARP_7, NONE, 0, NONE }, { 49, PEACH, 0, NODE_WARP_8, NONE, 0, NONE }, { 50, PEACH, 0, NODE_TOY_FIELD, NONE, 0, NONE } \
    }

ChallengeMapNode challengeMapNodes[CHALLENGE_CAPTAIN_COUNT][CHALLENGE_MAP_NODE_COUNT] = {
    MAP_NODES(CHALLENGE_NODE_BARRIER, TRUE),
    MAP_NODES(CHALLENGE_NODE_BARRIER, TRUE),
    MAP_NODES(CHALLENGE_NODE_BARRIER, TRUE),
    MAP_NODES(CHALLENGE_NODE_BARRIER, TRUE),
    MAP_NODES(CHALLENGE_NODE_BARRIER, TRUE),
    MAP_NODES(CHALLENGE_NODE_EMPTY, FALSE),
};
