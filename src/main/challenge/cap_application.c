#include "main/challenge/cap_application.h"
#include "main/team_management/roster_data.h"
#include "game/challenge/challenge_state.h"
#include "main/challenge/challenge_progress.h"
#include "main/team_management/orderchange.h"

// The most a Challenge bonus raises a stat or chemistry byte to.
#define STAT_CAP 100
// 100 percent, the scale of a stat with no bonus.
#define PERCENT_FULL 100.0f
// The fastball and curveball speed caps, and the bonus added to each in Challenge.
#define PITCH_SPEED_MAX 200
#define PITCH_SPEED_CHALLENGE_BONUS 10
// Chemistry added per game played.
#define CHEM_GAIN_PER_GAME 5

static inline u8 scaleStat(f32 scale, u8 value) {
    s32 scaled = scale * (f32)value;
    return scaled > STAT_CAP ? STAT_CAP : scaled;
}

void capApplicationFunction(void) {
    s32 team;
    s32 player;
    s32 k;
    E(s8, CHARACTER_VARIANT_CLASSIFICATION) variant;
    u8 mode = 0;
    s32 bonus = 0;
    f32 scale;
    CharacterStats* row;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            row = &inMemRoster[team][player];
            if (team == 0) {
                scale = (PERCENT_FULL + intermediateStatBuffForCompletedMissions(row->stats.CharID)) / PERCENT_FULL;
            } else {
                scale = (PERCENT_FULL + intermediateStatBuffForScoutFlags()) / PERCENT_FULL;
            }

            row->stats.SlapContactSize = scaleStat(scale, row->stats.SlapContactSize);
            row->stats.ChargeContactSize = scaleStat(scale, row->stats.ChargeContactSize);
            row->stats.SlapHitPower = scaleStat(scale, row->stats.SlapHitPower);
            row->stats.ChargeHitPower = scaleStat(scale, row->stats.ChargeHitPower);
            row->stats.BuntingContactSize = scaleStat(scale, row->stats.BuntingContactSize);
            row->stats.Speed = scaleStat(scale, row->stats.Speed);
            row->stats.ThrowingArm = scaleStat(scale, row->stats.ThrowingArm);

            row->stats.CurveBallSpeed += PITCH_SPEED_CHALLENGE_BONUS;
            if (row->stats.CurveBallSpeed > PITCH_SPEED_MAX) {
                row->stats.CurveBallSpeed = PITCH_SPEED_MAX;
            }
            row->stats.FastBallSpeed += PITCH_SPEED_CHALLENGE_BONUS;
            if (row->stats.FastBallSpeed > PITCH_SPEED_MAX) {
                row->stats.FastBallSpeed = PITCH_SPEED_MAX;
            }

            row->stats.Curve = scaleStat(scale, row->stats.Curve);
            row->stats.curveControl = scaleStat(scale, row->stats.curveControl);

            if (team == 0) {
                mode = g_Challenge.gamesPlayed;
                // Every chemistry entry, read as a byte array: ChemistryTable
                // directly follows the packed StatTable in the row.
                for (k = 0; k < NUM_CHOOSABLE_CHARACTERS; k++) {
                    ((u8*)row + sizeof(StatTable))[k] += mode * CHEM_GAIN_PER_GAME;
                    if (((u8*)row + sizeof(StatTable))[k] > STAT_CAP) {
                        ((u8*)row + sizeof(StatTable))[k] = STAT_CAP;
                    }
                }
            }

            switch (mode) {
                case 0:
                    bonus = -1;
                    break;
                case 1:
                    bonus = 0;
                    break;
                case 2:
                    bonus = 1;
                    break;
                case 3:
                    variant = g_Challenge.characters[row->stats.CharID].variantClassification;
                    if (variant == CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_CAPTAIN || variant == CHARACTER_VARIANT_CLASSIFICATION_SECONDARY_CAPTAIN) {
                        bonus = 2;
                    } else {
                        bonus = 1;
                    }
                    break;
                case 4:
                    variant = g_Challenge.characters[row->stats.CharID].variantClassification;
                    if (variant == CHARACTER_VARIANT_CLASSIFICATION_PRIMARY_CAPTAIN) {
                        bonus = 3;
                    } else if (variant == CHARACTER_VARIANT_CLASSIFICATION_SECONDARY_CAPTAIN) {
                        bonus = 2;
                    } else {
                        bonus = 1;
                    }
                    break;
            }

            row->stats.BattingStatBar += bonus;
            if (row->stats.BattingStatBar > STAT_BAR_MAX) {
                row->stats.BattingStatBar = STAT_BAR_MAX;
            }
            row->stats.PitchingStatBar += bonus;
            if (row->stats.PitchingStatBar > STAT_BAR_MAX) {
                row->stats.PitchingStatBar = STAT_BAR_MAX;
            }
            row->stats.RunningStatBar += bonus;
            if (row->stats.RunningStatBar > STAT_BAR_MAX) {
                row->stats.RunningStatBar = STAT_BAR_MAX;
            }
            row->stats.FieldingStatBar += bonus;
            if (row->stats.FieldingStatBar > STAT_BAR_MAX) {
                row->stats.FieldingStatBar = STAT_BAR_MAX;
            }
        }
    }
}
