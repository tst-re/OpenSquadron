/**
 * @file score_init.c
 * @brief Score module init + notify helpers + owned data globals.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "internal/score_internal.h"

/* ------------------------------------------------------------------ */
/*  Owned module data globals                                          */
/* ------------------------------------------------------------------ */

char *score_OverlayCraftPaths_5FA190[9] =
{
    "ov/ov_xwing",
    "ov/ov_ywing",
    "ov/ov_awing",
    "ov/ov_vwing",
    "ov/ov_spdr",
    "ov/ov_falcon",
    "ov/ov_intercept",
    "ov/ov_t16",
    "ov/ov_koelsch"
};

char *score_OverlaySecondaryWeaponPaths_5FA1B8[4] = { "missl", "clust", "torp", "bomb" };

struct score_hud_element_color score_SecondaryWeaponVariantColors_5FA1C8[4] =
{
    { 35u, 186u, 31u, 255u },
    { 209u, 184u, 7u, 255u },
    { 243u, 32u, 1u, 255u },
    { 0u, 0u, 0u, 0u }
};

struct score_hud_element_color score_SecondaryWeaponGroupColors_5FA1D8[4] =
{
    { 60u, 222u, 31u, 255u },
    { 255u, 255u, 74u, 255u },
    { 254u, 71u, 61u, 255u },
    { 0u, 0u, 0u, 0u }
};

/* 6 rows x {fill, outline}; row r blends toward row r+1. */
struct score_hud_element_color score_HealthColorKeyframes_5FA1E8[6][2] =
{
    { { 80u, 90u, 254u, 255u }, { 80u, 90u, 254u, 255u } },
    { { 79u, 217u, 38u, 255u }, { 79u, 217u, 38u, 255u } },
    { { 255u, 255u, 0u, 255u }, { 79u, 217u, 38u, 255u } },
    { { 255u, 128u, 0u, 255u }, { 255u, 255u, 0u, 255u } },
    { { 234u, 0u, 0u, 255u }, { 255u, 128u, 0u, 255u } },
    { { 234u, 0u, 0u, 255u }, { 234u, 0u, 0u, 255u } }
};

/* Per-level objective text ids (OBJ_*), 0 = no objective in that slot. */
uint8_t score_LevelObjectiveTextIds_5FA218[20][4] =
{
    { 67u, 68u, 69u, 70u },
    { 71u, 0u, 0u, 0u },
    { 72u, 73u, 0u, 0u },
    { 74u, 75u, 76u, 77u },
    { 78u, 79u, 80u, 0u },
    { 81u, 82u, 83u, 0u },
    { 84u, 85u, 86u, 0u },
    { 87u, 88u, 89u, 0u },
    { 90u, 91u, 0u, 0u },
    { 92u, 93u, 0u, 0u },
    { 94u, 95u, 0u, 0u },
    { 96u, 97u, 98u, 99u },
    { 100u, 101u, 0u, 0u },
    { 103u, 102u, 0u, 0u },
    { 104u, 105u, 106u, 107u },
    { 108u, 109u, 0u, 0u },
    { 110u, 0u, 0u, 0u },
    { 111u, 112u, 0u, 0u },
    { 114u, 115u, 116u, 0u },
    { 0u, 0u, 0u, 0u }
};

/* Per-level goal narration cues (+704 = speech cue), 0xFF = none. */
uint8_t score_LevelSpeechCueTable_5FA268[22][4] =
{
    { 0u, 1u, 2u, 3u },
    { 4u, 255u, 255u, 255u },
    { 5u, 6u, 255u, 255u },
    { 7u, 8u, 9u, 10u },
    { 11u, 12u, 13u, 255u },
    { 14u, 15u, 16u, 255u },
    { 17u, 18u, 19u, 255u },
    { 20u, 21u, 22u, 255u },
    { 23u, 24u, 255u, 255u },
    { 25u, 26u, 255u, 255u },
    { 27u, 28u, 255u, 255u },
    { 29u, 30u, 31u, 32u },
    { 33u, 34u, 255u, 255u },
    { 36u, 35u, 255u, 255u },
    { 37u, 38u, 39u, 40u },
    { 41u, 42u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 255u, 255u, 255u, 255u },
    { 0u, 0u, 0u, 0u }
};

uint16_t score_HandlerMsgId_64BA60;
/* score_LevelObjectiveCount_704947: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */
struct score_hud_element_color score_WipeColor_704CBC;
float    score_FadeAlpha_704CC0;


/* ------------------------------------------------------------------ */
/*  Init + notify helpers                                              */
/* ------------------------------------------------------------------ */

void __cdecl score_Init_47EECC(void)
{
    uint8_t objectiveCount; // [esp+0h] [ebp-8h]
    int i;                  // [esp+4h] [ebp-4h]

    objectiveCount = 0;
    for ( i = 0; i < 4; ++i )
    {
        if ( score_LevelObjectiveTextIds_5FA218[game_levelId_704264][i] )
            ++objectiveCount;
    }
    score_LevelObjectiveCount_704947 = objectiveCount;
    score_HandlerMsgId_64BA60 = message_NewObject_46DB96(score_HandleMessage_47A6B5, 0, MSG_OMEM_SKIP, 0x64u);
}

void score_NotifyRespawn_47EF36(void)
{
    message_PingTarget_46D80A(score_HandlerMsgId_64BA60, MSG_EVENT_RESPAWN, 0);
    radar_OnRespawn_4778B0();
}

void __cdecl score_StartScreenWipe_47EF53(const struct score_hud_element_color *color, float rate)
{
    score_WipeColor_704CBC = *color;
    message_PingTarget_46D80A(score_HandlerMsgId_64BA60, MSG_EVENT_HIT, &rate);
}
