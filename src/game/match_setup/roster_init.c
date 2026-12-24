#define REP_HEADER_DATA_FN getRepHeaderData_rosterInit
#include "game/match_setup/roster_init.h"
#include "main/system/sub.h"
#include "main/system/video_rate.h"
#include "header_rep_data.h"

#include "game/baserunning/runner_tables.h"
#include "game/baserunning/runner_types.h"
#include "game/challenge/challenge_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/minigame/minigame_types.h"
#include "game/practice/batting_practice.h"
#include "game/practice/practice_types.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/character_constants.h"
#include "game/minigame/toy_field.h"
#include "main/team_management/team_management.h"


// Fielder speed and modifiedThrowingArm are capped at SPEED_AND_ARM_MAX here.
#define SPEED_AND_ARM_MAX 200
// Row NUM_CHOOSABLE_CHARACTERS of FielderHitboxConsts (character_constants.c) is not a character. It holds the
// smallest value each hitbox size may take. The floor checks in fielder setup below read columns 0, 1, 3, 4 and 5
// for hitboxes 0, 3, 6, 7 and 8, as in the original.
#define FIELDER_HITBOX_FLOOR_ROW NUM_CHOOSABLE_CHARACTERS
// The speed tables are indexed by speed / SPEED_TABLE_STEP, one entry per 10 points.
#define SPEED_TABLE_STEP 10

static inline u32 getFieldingAbilities(int rosterLoc) {
    int team = g_GameLogic.teamFielding;

    if (g_d_GameSettings.minigamesEnabled) {
        team = 0;
    }
#ifndef __MWERKS__
    if (team * PLAYERS_PER_TEAM + rosterLoc >= TEAMS_PER_GAME * PLAYERS_PER_TEAM) { // BUG: see checkFieldingStat
        return 0;
    }
#endif
    return inMemRoster[team][rosterLoc].stats.FieldingStats;
}

#define HUMAN_ROSTER_STATS(i) (inMemRoster[g_d_GameSettings.humanTeamNumber][(i)].stats)

// .text:0x0006EF1C size:0x5CC mapped:0x806ADFB0
void initRosterForMatch(void) {
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        int t = team ^ g_GameLogic.homeTeamInd;

        g_GameLogic.battingOrderAndPositionMapping[t][0][1] = 0;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (lineUpInfoStruct[team][i].battingOrder == LINEUP_POSITION_DH) {
                g_GameLogic.battingOrderAndPositionMapping[t][0][0] = lineUpInfoStruct[team][i].rosterSlot;
            } else {
                int pos = lineUpInfoStruct[team][i].battingOrder;

                g_GameLogic.battingOrderAndPositionMapping[t][pos + 1][0] = lineUpInfoStruct[team][i].rosterSlot;
                g_GameLogic.battingOrderAndPositionMapping[t][pos + 1][1] = lineUpInfoStruct[team][i].fieldingPosition;
                if (lineUpInfoStruct[team][i].fieldingPosition == 0) {
                    g_GameLogic.battingOrderAndPositionMapping[t][0][0] = lineUpInfoStruct[team][i].rosterSlot;
                }
            }
        }
    }

    g_GameLogic.Team_CaptainRosterLoc[0] = Static_Stats_Tables.capLocationInOrder[0];
    g_GameLogic.Team_CaptainRosterLoc[1] = Static_Stats_Tables.capLocationInOrder[1];

    if (!g_d_GameSettings.exhibitionMatchInd) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_NICE_BAT] != 0 || g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPERSTAR] != 0) {
                HUMAN_ROSTER_STATS(i).SlapContactSize *= shopItemStatBoosts[0];
                HUMAN_ROSTER_STATS(i).ChargeContactSize *= shopItemStatBoosts[0];
            }
            if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_POWER_BAT] != 0 || g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPERSTAR] != 0) {
                HUMAN_ROSTER_STATS(i).SlapHitPower *= shopItemStatBoosts[2];
                HUMAN_ROSTER_STATS(i).ChargeHitPower *= shopItemStatBoosts[2];
            }
            if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPER_BALL] != 0 ||
                g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPER_BALL] != 0) {
                HUMAN_ROSTER_STATS(i).CurveBallSpeed += (u8)shopItemStatBoosts[4];
                HUMAN_ROSTER_STATS(i).FastBallSpeed += (u8)shopItemStatBoosts[4];
                HUMAN_ROSTER_STATS(i).Curve *= shopItemStatBoosts[5];
            }
            if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_LUCKY_GLOVE] != 0 || g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPERSTAR] != 0) {
                HUMAN_ROSTER_STATS(i).ThrowingArm *= shopItemStatBoosts[7];
            }
            if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_DASH_SPIKES] != 0 || g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_SUPERSTAR] != 0) {
                HUMAN_ROSTER_STATS(i).Speed *= shopItemStatBoosts[8];
            }

            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_MARIO) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_RED_FIREBALL] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_MARIO;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_LUIGI) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_GREEN_FIREBALL] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_LUIGI;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_DK) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_KING_BANANA] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_DK;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_DIDDY) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_CHIMP_BANANA] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_DIDDY;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_PEACH) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_LOVELY_HEART] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_PEACH;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_DAISY) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_PRETTY_FLOWERS] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_DAISY;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_YOSHI) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_EGG] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_YOSHI;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_BIRDO) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_PINK_EGG] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_BIRDO;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_WARIO) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_GNARLY_GARLIC] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_WARIO;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_WALUIGI) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_WHISKERED_EGGPLANT] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_WALUIGI;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_BOWSER) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_BULLET_BILL] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_BOWSER;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
            if (HUMAN_ROSTER_STATS(i).CharID == CHAR_ID_BOWSERJR) {
                if (g_d_GameSettings.challengeShopItemActive[CHALLENGE_SHOP_ITEM_JR_MASK] != 0) {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_BOWSERJR;
                } else {
                    HUMAN_ROSTER_STATS(i).CaptainStarHitPitch = CAPTAIN_STAR_TYPE_NONE;
                }
            }
        }
    }
}

// .text:0x0006EBB4 size:0x368 mapped:0x806ADC48
void setPitcherStatsToInMemPitcher(int rosterIdx) {
    CharacterStats* char_stats = &inMemRoster[g_GameLogic.teamFielding][rosterIdx];
    ChallengeTrackingStruct* starMissions = g_Challenge.characters;
    int index;
    int idx = rosterIdx;

    if (rosterIdx < 0) {
        g_Pitcher.rosterID = 0;
        g_Pitcher.charID = 0;
        g_Pitcher.handedness = 0;
        g_Pitcher.curveBallSpeed = defaultPitcherStats[0];
        g_Pitcher.fastBallSpeed = defaultPitcherStats[1];
        g_Pitcher.cursedBallStat = defaultPitcherStats[2];
        g_Pitcher.curveControlStat = defaultPitcherStats[3];
        g_Pitcher.curveStat = defaultPitcherStats[4];
        g_Pitcher.captainStarPitch = defaultPitcherStats[5];
        return;
    }

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING || g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING ||
            g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            char_stats = &inMemRoster[g_GameLogic.teamFielding][(s8)g_Minigame.minigamePlayerSelectedOrder];
            idx = 0;
        }
    } else if (g_d_GameSettings.minigamesEnabled) {
        idx = g_Minigame.minigameControlStruct[0].characterIndex[(s8)g_Minigame.minigamePlayerSelectedOrder];
        char_stats = &inMemRoster[0][idx];
    }

    g_Pitcher.rosterID = idx;
    g_Pitcher.charID = (u8)char_stats->stats.CharID;
    g_Pitcher.handedness = char_stats->stats.FieldingArm;
    g_Pitcher.curveBallSpeed = char_stats->stats.CurveBallSpeed;
    g_Pitcher.fastBallSpeed = char_stats->stats.FastBallSpeed;
    g_Pitcher.cursedBallStat = char_stats->stats.cursedBall;
    g_Pitcher.curveControlStat = char_stats->stats.curveControl;
    g_Pitcher.curveStat = char_stats->stats.Curve;
    g_Pitcher.charClass = char_stats->stats.CharacterClass;
    g_Pitcher.aiLevel = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome];

    if (!g_d_GameSettings.exhibitionMatchInd) {
        g_Pitcher.charIDForScoutFlagMission = -1;
        for (index = 0; index < NUM_CHOOSABLE_CHARACTERS; index++) {
            if ((g_Pitcher.charID == index) &&
                (starMissions[index].variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT)) {
                g_Pitcher.charIDForScoutFlagMission = index;
                break;
            }
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        s8 idx2;

        g_Pitcher.captainStarPitch = 0;
        g_Pitcher.nonCaptainStarPitch = 0;

        if (g_Minigame.battingHandedness[idx] <= 1) {
            g_Pitcher.handedness = 0;
        } else {
            g_Pitcher.handedness = 1;
        }

        idx2 = g_Minigame.minigameControlStruct[0].characterIndex[idx];

        if (g_Minigame.minigameControlStruct[0].aiControlledInd[idx2] != 0) {
            g_Pitcher.aiLevel = aILevel[g_Minigame.minigameControlStruct[0].aIStrength[idx2]];
        }
    } else {
        g_Pitcher.captainStarPitch = char_stats->stats.CaptainStarHitPitch;
        g_Pitcher.nonCaptainStarPitch = char_stats->stats.NonCaptainStarPitch;
    }
}

// .text:0x0006E24C size:0x968 mapped:0x806AD2E0
void setFielderValues(int rosterID, int fielderIndex) {
    InMemFielder* fielder = &g_Fielders[fielderIndex];
    CharacterStats* charStats = &inMemRoster[g_GameLogic.teamFielding][rosterID];
    ChallengeTrackingStruct* starMissions = g_Challenge.characters;
    GameControlsStruct* gameLogic = &g_GameLogic;
    s16 charID;
    int index;
    int lower;
    int upper;
    f32 width;
    f32 offset;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING || g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING ||
            g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            charStats = &inMemRoster[g_GameLogic.teamFielding][fielderIndex];
        }
    } else if (g_d_GameSettings.minigamesEnabled) {
        charStats = &inMemRoster[0][g_Minigame.minigameControlStruct[0].characterIndex[rosterID]];
    }

    fielder->rosterLocation = rosterID;
    fielder->CharID = charID = charStats->stats.CharID;
    fielder->throwingHandedness = charStats->stats.FieldingArm;
    fielder->Weight = charStats->stats.Weight;
    fielder->AILevel3Weak0Powerful =
        g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome];

    if ((getFieldingAbilities(fielder->rosterLocation) >> 7) & 1) {
        fielder->ModifiedWeightForMag = 5;
    } else {
        fielder->ModifiedWeightForMag = fielder->Weight;
    }

    if (!g_d_GameSettings.exhibitionMatchInd) {
        fielder->unused_scoutFlagCharIndex = CHAR_ID_NONE;
        for (index = 0; index < NUM_CHOOSABLE_CHARACTERS; index++) {
            if ((fielder->CharID == index) &&
                (starMissions[index].variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT)) {
                fielder->unused_scoutFlagCharIndex = index;
                break;
            }
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        s8 idx = g_Minigame.minigameControlStruct[0].characterIndex[rosterID];
        if (g_Minigame.minigameControlStruct[0].aiControlledInd[idx] != 0) {
            fielder->AILevel3Weak0Powerful = aILevel[g_Minigame.minigameControlStruct[0].aIStrength[idx]];
        }
    }

    if (gameLogic->Team_CaptainRosterLoc[gameLogic->teamFielding] == fielder->rosterLocation) {
        fielder->rosterLocSkippingCap = 0;
    } else {
        fielder->rosterLocSkippingCap = ++gameLogic->rosterLoc_skippingCap;
    }

    if (g_d_GameSettings.minigamesEnabled) {
        if (g_Minigame.battingHandedness[rosterID] <= 1) {
            fielder->throwingHandedness = 0;
        } else {
            fielder->throwingHandedness = 1;
        }
    }

    fielder->speed = charStats->stats.Speed;
    if (fielder->speed > SPEED_AND_ARM_MAX) {
        fielder->speed = SPEED_AND_ARM_MAX;
    }

    lower = fielder->speed / SPEED_TABLE_STEP * SPEED_TABLE_STEP;
    upper = lower + SPEED_TABLE_STEP;
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_TOY_FIELD) {
        fielder->joggingSpeed = LinearInterpolateToNewRange(fielder->speed, lower, upper,
                                                            fielderJoggingSpeeds[VIDEO_RATE][1][lower / SPEED_TABLE_STEP],
                                                            fielderJoggingSpeeds[VIDEO_RATE][1][upper / SPEED_TABLE_STEP]);
    } else {
        fielder->joggingSpeed = LinearInterpolateToNewRange(fielder->speed, lower, upper,
                                                            fielderJoggingSpeeds[VIDEO_RATE][0][lower / SPEED_TABLE_STEP],
                                                            fielderJoggingSpeeds[VIDEO_RATE][0][upper / SPEED_TABLE_STEP]);
    }
    fielder->runningAccelerationFactor = fielder->joggingSpeed / fielder->maxAccLength_ConstF;

    fielder->throwingArm = charStats->stats.ThrowingArm;
    fielder->modifiedThrowingArm = getThrowSpeedBasedOnArmStrengthStat(fielder->throwingArm);
    if (fielder->modifiedThrowingArm > SPEED_AND_ARM_MAX) {
        fielder->modifiedThrowingArm = SPEED_AND_ARM_MAX;
    }

    fielder->characterClass = charStats->stats.CharacterClass;
    fielder->wallActionAbility = WALL_ACTION_ABILITY_NONE;
    if (getFieldingAbilities(fielder->rosterLocation) & FIELDING_ABILITIES_WALL_SPLAT) {
        fielder->wallActionAbility = WALL_ACTION_ABILITY_SPLAT;
    } else if ((getFieldingAbilities(fielder->rosterLocation) >> 1) & 1) {
        fielder->wallActionAbility = WALL_ACTION_ABILITY_JUMP;
    } else if (getFieldingAbilities(fielder->rosterLocation) & FIELDING_ABILITIES_CLAMBER) {
        fielder->wallActionAbility = WALL_ACTION_ABILITY_CLAMBER;
    }

    fielder->hasSuperJump = 0;
    if (getFieldingAbilities(fielder->rosterLocation) & FIELDING_ABILITIES_SUPER_JUMP) {
        fielder->hasSuperJump = 1;
    }

    fielder->hitbox[0] = 0.01f * FielderHitboxConsts[charID].airOrFastRadius * charSizeMultipliers[charID][0];
    fielder->hitbox[1] = 0.01f * FielderHitboxConsts[charID].groundRadius * charSizeMultipliers[charID][0];
    fielder->hitbox[2] = 0.01f * FielderHitboxConsts[charID].centredCatchRadius * charSizeMultipliers[charID][0];
    fielder->hitbox[3] = 0.01f * FielderHitboxConsts[charID].height * charSizeMultipliers[charID][0];
    fielder->hitbox[6] = 0.01f * FielderHitboxConsts[charID].runnerCheckHeight * charSizeMultipliers[charID][0];
    fielder->hitbox[7] = 0.01f * FielderHitboxConsts[charID].diveRange * charSizeMultipliers[charID][0];
    fielder->hitbox[8] = 0.01f * FielderHitboxConsts[charID].infieldDiveHeight * charSizeMultipliers[charID][0];
    width = 0.01f * FielderHitboxConsts[charID].centredCatchRadius * charSizeMultipliers[charID][0];
    offset = width / 3.0f;
    fielder->hitbox[4] = width + offset;
    fielder->hitbox[5] = width - offset;

    if (fielder->hitbox[0] < 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].airOrFastRadius) {
        fielder->hitbox[0] = 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].airOrFastRadius;
    }
    if (fielder->hitbox[3] < 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].groundRadius) {
        fielder->hitbox[3] = 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].groundRadius;
    }
    if (fielder->hitbox[6] < 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].height) {
        fielder->hitbox[6] = 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].height;
    }
    if (fielder->hitbox[7] < 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].diveCatchDistance) {
        fielder->hitbox[7] = 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].diveCatchDistance;
    }
    if (fielder->hitbox[8] < 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].runnerCheckHeight) {
        fielder->hitbox[8] = 0.01f * FielderHitboxConsts[FIELDER_HITBOX_FLOOR_ROW].runnerCheckHeight;
    }

    fielder->height =
        0.01f * characterHeightsCm[charID] * charSizeMultipliers[charID][0];
}

// .text:0x0006E1D4 size:0x78 mapped:0x806AD268
u8 getThrowSpeedBasedOnArmStrengthStat(u8 armStrength) {
    int lower = armStrength / SPEED_TABLE_STEP * SPEED_TABLE_STEP;
    return LERPToNewRange_Float(armStrength, lower, lower + SPEED_TABLE_STEP, throwSpeedArray[VIDEO_RATE][lower / SPEED_TABLE_STEP],
                                 throwSpeedArray[VIDEO_RATE][(lower + SPEED_TABLE_STEP) / SPEED_TABLE_STEP]);
}

// .text:0x0006DE60 size:0x374 mapped:0x806ACEF4
void setInMemBatterConstants(int rosterID) {
    int battingOrderCounter;
    int index;
    int batterID;

    CharacterStats* char_stats = &inMemRoster[g_GameLogic.teamBatting][rosterID];
    ChallengeTrackingStruct* starMissions = g_Challenge.characters;
    g_Batter.easyBatting = 0;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING || g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING ||
            g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            char_stats = inMemRoster[g_GameLogic.teamBatting];
        }
    } else if (g_d_GameSettings.minigamesEnabled) {
        rosterID = g_Minigame.minigameControlStruct[0].characterIndex[g_Minigame.rosterID];
        char_stats = &inMemRoster[0][rosterID];
    } else {
        g_Batter.easyBatting =
            inningSetting.controlOptions[g_d_GameSettings.PlayerPorts[g_GameLogic.teamBatting] % PAD_MAX_CONTROLLERS].easyBatting;
    }

    g_Batter.rosterID = rosterID;
    g_Batter.charID = char_stats->stats.CharID;
    g_Batter.contactSize_raw[BAT_CONTACT_TYPE_SLAP] = char_stats->stats.SlapContactSize;
    g_Batter.contactSize_raw[BAT_CONTACT_TYPE_CHARGE] = char_stats->stats.ChargeContactSize;
    g_Batter.hitPower_raw[BAT_CONTACT_TYPE_SLAP] = char_stats->stats.SlapHitPower;
    g_Batter.hitPower_raw[BAT_CONTACT_TYPE_CHARGE] = char_stats->stats.ChargeHitPower;
    g_Batter.buntingContactSize = char_stats->stats.BuntingContactSize;
    g_Batter.trajectoryPushPull = char_stats->stats.HitTrajectoryPushPull;
    g_Batter.trajectoryHighLow = char_stats->stats.HitTrajectoryHighLow;
    g_Batter.batterHand = char_stats->stats.BattingStance;
    g_Batter.characterClass = char_stats->stats.CharacterClass;
    g_Batter.trimmedBat = BatterHitbox[g_Batter.charID].TrimmedBat;
    g_Batter.chemLinksOnBase = 0;
    g_Batter.aiLevel = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome];

    if (g_d_GameSettings.minigamesEnabled) {
        g_Batter.captainStarHitPitch = 0;
        g_Batter.noncaptainStarSwing = 0;
    } else {
        g_Batter.captainStarHitPitch = (char_stats->stats).CaptainStarHitPitch;
        g_Batter.noncaptainStarSwing = (char_stats->stats).NonCaptainStarSwing;
    }

    if (!g_d_GameSettings.exhibitionMatchInd) {
        g_Batter.charIDForScoutFlagMission = -1;
        for (index = 0; index < NUM_CHOOSABLE_CHARACTERS; index++) {
            if ((g_Batter.charID == index) &&
                (starMissions[index].variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT)) {
                g_Batter.charIDForScoutFlagMission = index;
                break;
            }
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        s8 controlSlot;
        if (g_Minigame.battingHandedness[rosterID] & 1) {
            g_Batter.batterHand = BATTING_HAND_LEFT;
        } else {
            g_Batter.batterHand = 0;
        }

        controlSlot = g_Minigame.minigameControlStruct[0].characterIndex[rosterID];

        if (g_Minigame.minigameControlStruct[0].aiControlledInd[controlSlot] != 0) {
            g_Pitcher.aiLevel = aILevel[g_Minigame.minigameControlStruct[0].aIStrength[controlSlot]];
        }
    }
}

// .text:0x0006D964 size:0x4FC mapped:0x806AC9F8
void initializeInMemRunner(int rosterID, int runnerIdx) {
    CharacterStats* charStats = &inMemRoster[g_GameLogic.teamBatting][rosterID];
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    ChallengeTrackingStruct* starMissions = g_Challenge.characters;
    int index;

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_PRACTICE) {
        if (g_Practice.selectedPracticeType == PRACTICE_TYPE_PITCHING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BATTING ||
            g_Practice.selectedPracticeType == PRACTICE_TYPE_FIELDING || g_Practice.selectedPracticeType == PRACTICE_TYPE_BASERUNNING) {
            charStats = &inMemRoster[g_GameLogic.teamBatting][rosterID];
        }
    } else if (g_d_GameSettings.minigamesEnabled) {
        charStats = &inMemRoster[0][rosterID];
    }

    runner->rosterID = rosterID;
    runner->charID = charStats->stats.CharID;
    runner->speed = charStats->stats.Speed;
    runner->weight = charStats->stats.Weight;
    runner->delayBeforeStartingToRun = batterRunDelayFrames[0];
    runner->aIStrength0Special3Weak =
        g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome];
    runner->characterClass = charStats->stats.CharacterClass;

    if (runner->speed > SPEED_AND_ARM_MAX) {
        runner->speed = SPEED_AND_ARM_MAX;
    }

    if (!g_d_GameSettings.exhibitionMatchInd) {
        runner->unused_starMissionCharID = -1;
        for (index = 0; index < NUM_CHOOSABLE_CHARACTERS; index++) {
            if ((runner->charID == index) &&
                (starMissions[index].variantClassification <= CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_VARIANT)) {
                runner->unused_starMissionCharID = index;
                break;
            }
        }
    }

    if (g_d_GameSettings.minigamesEnabled) {
        s8 idx = g_Minigame.minigameControlStruct[0].characterIndex[rosterID];
        if (g_Minigame.minigameControlStruct[0].aiControlledInd[idx] != 0) {
            runner->aIStrength0Special3Weak = aILevel[g_Minigame.minigameControlStruct[0].aIStrength[idx]];
        }
    }

    setRunnerSpeedConstants(runnerIdx);
}

// .text:0x0006D6D4 size:0x290 mapped:0x806AC768
void setRunnerSpeedConstants(int runnerIdx) {
    InMemRunnerType* runner = &g_Runners[runnerIdx];
    int lower = runner->speed / SPEED_TABLE_STEP * SPEED_TABLE_STEP;
    int upper = lower + SPEED_TABLE_STEP;

    runner->maximumBaseVelocity = LinearInterpolateToNewRange(
        runner->speed, lower, upper, runnerVelocityLookup[VIDEO_RATE][lower / SPEED_TABLE_STEP], runnerVelocityLookup[VIDEO_RATE][upper / SPEED_TABLE_STEP]);
    runner->baseAcceleration = LinearInterpolateToNewRange(
        runner->speed, 0.0f, 100.0f, runnerSpeedScaling[VIDEO_RATE].accel.atSpeed0, runnerSpeedScaling[VIDEO_RATE].accel.atSpeed100);
    runner->baseAccelerationWhileChangingDirection = LinearInterpolateToNewRange(
        runner->speed, 0.0f, 100.0f, runnerSpeedScaling[VIDEO_RATE].turnAccel.atSpeed0, runnerSpeedScaling[VIDEO_RATE].turnAccel.atSpeed100);
    runner->maxMashVeloAdjustment = LinearInterpolateToNewRange(
        runner->speed, 0.0f, 100.0f, runnerSpeedScaling[VIDEO_RATE].maxMashBonus.atSpeed0, runnerSpeedScaling[VIDEO_RATE].maxMashBonus.atSpeed100);
    runner->percentAddedPerMash =
        1.0f / LinearInterpolateToNewRange(runner->speed, 0.0f, 100.0f,
                                                         runnerSpeedScaling[VIDEO_RATE].pressesToFillMash.atSpeed0, runnerSpeedScaling[VIDEO_RATE].pressesToFillMash.atSpeed100);
    runner->mashDecayPerFrame =
        1.0f / LinearInterpolateToNewRange(runner->speed, 0.0f, 100.0f,
                                                         runnerSpeedScaling[VIDEO_RATE].mashDecayFrames.atSpeed0, runnerSpeedScaling[VIDEO_RATE].mashDecayFrames.atSpeed100);
    runner->mashHoldFrames = runnerTimingConsts[VIDEO_RATE].mashHoldFrames;
}
