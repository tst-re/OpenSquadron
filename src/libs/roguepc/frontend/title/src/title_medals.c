/**
 * @file title_medals.c
 * @brief Faithful 1:1 port of the title module's medal-compute helpers
 *        (pure 2D / math; C5).
 *
 * Covers the per-mission medal evaluation math used by the tally screen:
 *   - title_CalcStatPercent_43E1ED   (accuracy percent)
 *   - title_CheckMedalRequirements_43E29F (per-tier criteria mask)
 *   - title_ComputeMedalTier_43E22D  (highest satisfied tier)
 *   - title_ComputeMedalProgress_43E346 (coarse overall progress index)
 *   - title_SetUnlockFlagsForLevel_43BF5A (per-level unlock bits)
 *   - title_UpdateMedalFlags_43D2F8  (campaign/bonus medal-band flags)
 *   - title_FormatUnlockMessage_43BF96 (localised "newly unlocked" text)
 *   - title_RecordHighScore_43B55F   (high-score table insert / sort / rank)
 *
 * These read the loadsave achievement-flags word + per-level medal-count
 * array (game.lib globals). The medal tier-threshold table comes from
 * medals_GetRequirement_43E124 (medals.c, ported here).
 *
 * Original source file: title.c (binary).
 */

#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "title_internal.h"
#include "data/data.h"  /* data_LoadRawDataDefault_469116 (resolved at the final exe link) */
#include "gsys/log.h"    /* gsys_ReportFatalAssert */

/* Original _assert(msg, file, line); it can return, so execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  medals lib home (medals.c): the MEDAL_INFO requirement table.      */
/* ------------------------------------------------------------------ */

/* MEDAL_INFO_5F12E8: the raw-resource name (binary .rdata). */
static const char MEDAL_INFO_5F12E8[] = "medal_info";

/* Assertion message / source-file strings of medals.c (binary .rdata). */
static const char RAW_REQUIREMENTS_5F1324[] = "RawRequirements";
static const char MEDAL_TYPE_GTEQ_1_AND_MEDAL_TYPE_LTEQ_3_5F1364[] = "medal_type >= 1 && medal_type <= 3";
static const char LEVEL_LT_MAX_LEVELS_5F13B8[] = "level < MAX_LEVELS";
static const char MEDALS_C_5F12F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\medals.c";
static const char MEDALS_C_5F1334[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\medals.c";
static const char MEDALS_C_5F1388[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\medals.c";


/* _ftol: truncating double -> int (standard CRT). */

/* medal_requirement (typelib 1334) -- the packed per-tier requirement record
 * as stored in the MEDAL_INFO resource (12 bytes: float + four int16). */
struct medal_requirement {
    float   time;             /**< +0x00 -- completion time in minutes. */
    int16_t enemiesDestroyed; /**< +0x04. */
    int16_t accuracyPercent;  /**< +0x06. */
    int16_t friendlySaves;    /**< +0x08. */
    int16_t bonusesCollected; /**< +0x0A. */
};
_Static_assert(sizeof(struct medal_requirement) == 12, "medal_requirement must be 12 bytes");

/* medals module globals (medals.c .data/.bss). */
struct medal_requirement_decoded  medals_DecodedRequirement_647CE8;
struct medal_requirement         *medals_RawRequirements_647CF4;

/** @brief Load the medal-requirement table from the MEDAL_INFO raw resource.
 *  Original: medals.c */
void medals_LoadRequirements_43E0F0(void)
{
    medals_RawRequirements_647CF4 = data_LoadRawDataDefault_469116(MEDAL_INFO_5F12E8);
    if ( !medals_RawRequirements_647CF4 )
        _assert(RAW_REQUIREMENTS_5F1324, MEDALS_C_5F12F4, 53);
}

/** @brief Decode the medal requirement for a given level and medal tier.
 *  Original: medals.c */
struct medal_requirement_decoded *medals_GetRequirement_43E124(uint8_t level, uint8_t medalType)
{
    struct medal_requirement *v3;

    if ( !medalType || medalType > 3u )
        _assert(MEDAL_TYPE_GTEQ_1_AND_MEDAL_TYPE_LTEQ_3_5F1364, MEDALS_C_5F1334, 65);
    if ( level >= 19u )
        _assert(LEVEL_LT_MAX_LEVELS_5F13B8, MEDALS_C_5F1388, 66);
    v3 = &medals_RawRequirements_647CF4[3 * level - 1 + medalType];
    medals_DecodedRequirement_647CE8.completionTimeSec = (int32_t)(v3->time * 60.0);
    medals_DecodedRequirement_647CE8.enemiesDestroyed = v3->enemiesDestroyed;
    medals_DecodedRequirement_647CE8.accuracyPercent = (uint8_t)v3->accuracyPercent;
    medals_DecodedRequirement_647CE8.friendlySaves = (uint8_t)v3->friendlySaves;
    medals_DecodedRequirement_647CE8.bonusesCollected = (uint8_t)v3->bonusesCollected;
    return &medals_DecodedRequirement_647CE8;
}

/* loadsave medal-flag enum (verbatim from Rogue Squadron.EXE_types.h). */
#define LSF_BONUS_ALL_BRONZE    0x40000
#define LSF_BONUS_ALL_SILVER    0x80000
#define LSF_BONUS_ALL_GOLD      0x100000
#define LSF_CAMPAIGN_ALL_BRONZE 0x200000
#define LSF_CAMPAIGN_ALL_SILVER 0x400000
#define LSF_CAMPAIGN_ALL_GOLD   0x800000

/* game_level_id values referenced by the medal math. */
#define GAME_LV_GERRARD_V      4
#define GAME_LV_KESSEL_PRISONS 9
#define GAME_LV_BEGGARS_CANYON 16

/** @brief Map a just-completed level to its unlock-notification bits.
 *  Original: title.c */
void title_SetUnlockFlagsForLevel_43BF5A(uint8_t level)
{
    int v1;
    int v2;

    if (level == GAME_LV_GERRARD_V) {
        v1 = (int)loadsave_Flags_70423C[0];
        *((uint8_t *)&v1 + 1) = (uint8_t)(*((uint8_t *)&loadsave_Flags_70423C[0] + 1) | 0x20);
        loadsave_Flags_70423C[0] = (uint32_t)v1;
    }
    if (level == GAME_LV_KESSEL_PRISONS) {
        v2 = (int)loadsave_Flags_70423C[0];
        *((uint8_t *)&v2 + 1) = (uint8_t)(*((uint8_t *)&loadsave_Flags_70423C[0] + 1) | 8);
        loadsave_Flags_70423C[0] = (uint32_t)v2;
    }
}

/** @brief Build the localised "newly unlocked" notification text.
 *  Original: title.c */
char *title_FormatUnlockMessage_43BF96(char a)
{
    char *v1;
    char *v2;
    char *v3;
    char *v4;
    char *v5;
    char *v6;
    char *String_48CD2A;
    char *v9;
    char *v10;
    char *v11;
    char *v12;
    char *v13;
    char *v14;
    int   v15;
    int   v16;
    char *string;

    v16 = ~loadsave_UnlockFlagsAtLevelStart_704948 & (int)loadsave_Flags_70423C[0] & 0xFFFC00;
    v15 = (a == 4 || a == 9);
    string = text_GetString_48CD2A(214 - !v15);
    if ((v16 & 0x400) != 0) {
        String_48CD2A = text_GetString_48CD2A(77);
        v1 = text_GetString_48CD2A(75);
        sprintf(game_MessageBuf_647C50, "%s %s%s", string, v1, String_48CD2A);
    }
    if ((v16 & 0x800) != 0) {
        v9 = text_GetString_48CD2A(80);
        v2 = text_GetString_48CD2A(75);
        sprintf(game_MessageBuf_647C50, "%s %s%s", string, v2, v9);
    }
    if ((v16 & 0x1000) != 0) {
        v10 = text_GetString_48CD2A(81);
        sprintf(game_MessageBuf_647C50, "%s %s", string, v10);
    }
    if ((v16 & 0x2000) != 0) {
        v11 = text_GetString_48CD2A(83);
        v3 = text_GetString_48CD2A(75);
        sprintf(game_MessageBuf_647C50, "%s %s%s", string, v3, v11);
    }
    if ((v16 & 0x4000) != 0) {
        v4 = text_GetString_48CD2A(85);
        sprintf(game_MessageBuf_647C50, "%s %s", string, v4);
    }
    if ((v16 & 0x8000) != 0) {
        v12 = text_GetString_48CD2A(86);
        sprintf(game_MessageBuf_647C50, "%s %s", string, v12);
    }
    if ((v16 & 0x10000) != 0) {
        v13 = text_GetString_48CD2A(82);
        v5 = text_GetString_48CD2A(75);
        sprintf(game_MessageBuf_647C50, "%s %s%s", string, v5, v13);
    }
    if ((v16 & 0x20000) != 0) {
        v14 = text_GetString_48CD2A(76);
        v6 = text_GetString_48CD2A(75);
        sprintf(game_MessageBuf_647C50, "%s %s%s", string, v6, v14);
    }
    return v16 != 0 ? game_MessageBuf_647C50 : (char *)0;
}

/** @brief Recompute global medal-tier achievement flags from the per-level medal-count array.
 *  Original: title.c */
void title_UpdateMedalFlags_43D2F8(uint8_t *medalCounts)
{
    char    v1;
    char    v2;
    uint8_t i;
    uint8_t j;
    char    v5;
    char    v6;
    char    v7;
    char    v8;
    char    v9;

    v5 = 0;
    v6 = 1;
    v1 = 1;
    v8 = 1;
    for (i = 0; i <= 0xF; ++i) {
        if (medalCounts[i] < 3)
            v8 = 0;
        if (medalCounts[i] < 2)
            v1 = 0;
        if (!medalCounts[i])
            v6 = 0;
    }
    if (v6 == 1) {
        if (((int)loadsave_Flags_70423C[0] & LSF_CAMPAIGN_ALL_BRONZE) == 0)
            v5 = 1;
        loadsave_Flags_70423C[0] |= LSF_CAMPAIGN_ALL_BRONZE;
    }
    if (v1 == 1) {
        if (((int)loadsave_Flags_70423C[0] & LSF_CAMPAIGN_ALL_SILVER) == 0)
            v5 = 1;
        loadsave_Flags_70423C[0] |= LSF_CAMPAIGN_ALL_SILVER;
    }
    if (v8 == 1) {
        if (((int)loadsave_Flags_70423C[0] & LSF_CAMPAIGN_ALL_GOLD) == 0)
            v5 = 1;
        loadsave_Flags_70423C[0] |= LSF_CAMPAIGN_ALL_GOLD;
    }
    title_CampaignMedalTierReached_704965 = v5;
    v7 = 1;
    v2 = 1;
    v9 = 1;
    for (j = 16; j <= 0x12; ++j) {
        if (medalCounts[j] < 3)
            v9 = 0;
        if (medalCounts[j] < 2)
            v2 = 0;
        if (!medalCounts[j])
            v7 = 0;
    }
    if (v7 == 1)
        loadsave_Flags_70423C[0] |= LSF_BONUS_ALL_BRONZE;
    if (v2 == 1)
        loadsave_Flags_70423C[0] |= LSF_BONUS_ALL_SILVER;
    if (v9 == 1)
        loadsave_Flags_70423C[0] |= LSF_BONUS_ALL_GOLD;
}

/** @brief Compute the player's accuracy percentage for a completed run.
 *  Original: title.c */
uint8_t title_CalcStatPercent_43E1ED(struct mission_run_stats *stats)
{
    uint8_t percent;

    if (!stats->shotsFired)
        return 0;
    percent = (uint8_t)(((uint32_t)stats->shotsHit * 100u) / (uint32_t)stats->shotsFired);
    if (percent > 0x64)
        percent = 100;
    return percent;
}

/** @brief Determine the medal tier earned for a level from the stats.
 *  Original: title.c */
char title_ComputeMedalTier_43E22D(uint8_t level, struct mission_run_stats *missionStats)
{
    struct medal_requirement_decoded *requirement;
    int i;

    if (level == GAME_LV_BEGGARS_CANYON)
        return (char)missionStats->friendlySaves;
    for (i = 3; i >= 1; --i) {
        requirement = medals_GetRequirement_43E124(level, (uint8_t)i);
        if (title_CheckMedalRequirements_43E29F(requirement, missionStats) == 31)
            break;
    }
    return (char)i;
}

/** @brief Test a completed run's stats against one medal tier's requirement.
 *  Original: title.c */
char title_CheckMedalRequirements_43E29F(struct medal_requirement_decoded *requirement,
                                         struct mission_run_stats *missionStats)
{
    unsigned int v3;
    char v4;

    v3 = title_CalcStatPercent_43E1ED(missionStats);
    v4 = 31;
    /* Unsigned time compare (`jbe` at 0x43E2C7); both counts below are
     * zero-extended words (`movzx`). */
    if ((uint32_t)missionStats->completionTime > (uint32_t)requirement->completionTimeSec)
        v4 &= 0xFE;
    if (missionStats->enemiesDestroyed < (uint16_t)requirement->enemiesDestroyed)
        v4 &= ~2;
    if (v3 < requirement->accuracyPercent)
        v4 &= ~4;
    if (missionStats->friendlySaves < requirement->friendlySaves)
        v4 &= ~8;
    if (missionStats->bonusesCollected < requirement->bonusesCollected)
        return v4 & 0xEF;
    return v4;
}

/** @brief Compute a coarse overall medal-progress index.
 *  Original: title.c */
uint8_t title_ComputeMedalProgress_43E346(uint8_t *medalCounts)
{
    uint8_t i;
    uint8_t v3;
    uint8_t v4;

    v3 = 0;
    for (i = 0; i < 19; ++i) {
        if (medalCounts[i])
            v3 += (uint8_t)(1 << (medalCounts[i] - 1));
    }
    v4 = v3 >> 2;
    if (v4 >= 0x10)
        return 15;
    return v4;
}

/** @brief Enter the current profile's medal totals into the high-score table, re-sort the table, record
 *  the profile's rank and save highscores.dat.
 *  Original: load_save.c */
void title_RecordHighScore_43B55F(uint8_t level)
{
    uint8_t medalHistogram[4];
    struct game_high_score swapEntry;
    int scoreKey;
    int existingRow;
    int rowValue;
    int i;
    int j;

    game_PlayerHighScoreRank_704254[0] = 0;
    medalHistogram[3] = 0;
    medalHistogram[2] = medalHistogram[3];
    medalHistogram[1] = medalHistogram[2];
    medalHistogram[0] = 0;
    for (i = 0; i < 19; ++i) {
        if (title_medalCounts_70494C[i] > 0)
            ++medalHistogram[title_medalCounts_70494C[i]];
    }
    scoreKey = medalHistogram[1] | (medalHistogram[2] << 5) | (medalHistogram[3] << 10);
    existingRow = -1;
    for (i = 0; i < 10; ++i) {
        if (game_SavedSettings_6477F0.highScores[i].marker == loadsave_ProfileId_704964) {
            existingRow = i;
            break;
        }
    }
    if (existingRow != -1) {
        game_SetHighScoreEntry_43B88D((uint8_t)existingRow,
                                      (int16_t)(medalHistogram[1] | (medalHistogram[2] << 5)
                                                | (medalHistogram[3] << 10)),
                                      level);
    } else {
        for (i = 0; i < 10; ++i) {
            rowValue = game_GetHighScoreValue_43B820((uint8_t)i);
            if (scoreKey >= rowValue) {
                for (j = 8; j >= i; --j)
                    memcpy(&game_SavedSettings_6477F0.highScores[j + 1],
                           &game_SavedSettings_6477F0.highScores[j], sizeof(struct game_high_score));
                game_SetHighScoreEntry_43B88D((uint8_t)i,
                                              (int16_t)(medalHistogram[1] | (medalHistogram[2] << 5)
                                                        | (medalHistogram[3] << 10)),
                                              level);
                break;
            }
        }
    }
    for (i = 0; i < 10; ++i) {
        for (j = i + 1; j < 10; ++j) {
            if (game_GetHighScoreValue_43B820((uint8_t)i) < game_GetHighScoreValue_43B820((uint8_t)j)) {
                memcpy(&swapEntry, &game_SavedSettings_6477F0.highScores[i], sizeof(struct game_high_score));
                memcpy(&game_SavedSettings_6477F0.highScores[i],
                       &game_SavedSettings_6477F0.highScores[j], sizeof(struct game_high_score));
                memcpy(&game_SavedSettings_6477F0.highScores[j], &swapEntry, sizeof(struct game_high_score));
            }
        }
    }
    game_PlayerHighScoreRank_704254[0] = 0;
    for (i = 0; i < 10; ++i) {
        if (game_SavedSettings_6477F0.highScores[i].marker == loadsave_ProfileId_704964) {
            game_PlayerHighScoreRank_704254[0] = (uint8_t)(i + 1);
            break;
        }
    }
    game_SaveHighScores_4DBA0B();
}
