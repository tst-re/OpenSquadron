/**
 * @file game_level1.c
 * @brief Level 1 (Barkhesh) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 1 of the level
 * table aiSys_LevelFunctions_5E8738) plus seven one-shot condition
 * callbacks registered by game_Level1_Initialize_4DF460: the convoy-escort
 * dialogue cues and the CONVOYSTART music trigger. The Tick resolves the
 * mission (convoy losses -> failed, flag 6 -> complete).
 *
 * Original source: the Level1 object file of the game module (its source file name is not known).
 */

#include "game/game_level1.h"
#include "internal/game_level1_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level1_Initialize_4DF460(void)
{
    game_Level1_ResultLatch_653A74 = 0;
    game_Level1_State1_653A78 = 0;
    game_Level1_IntroCuesPlayed_653A7C = 0;
    if (!game_Level1_IntroCuesPlayed_653A7C)
    {
        game_Level1_IntroCuesPlayed_653A7C = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_WE_VE_ALREADY_GOT_TROUBLE_47, 2.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_PICK_YOUR_TARGETS_AND_GO_256, 0.0f);
    }
    mission_RegisterCondition_40B526(game_Level1_CueWheresOurCover_4DF60D, 0, 0, 0xDu, 2);
    mission_RegisterCondition_40B526(game_Level1_CueConvoyFailing_4DF692, 0, 0, 0xDu, 3);
    mission_RegisterCondition_40B526(game_Level1_CueConvoyDepart_4DF61E, 7u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level1_CueGoodShooting_4DF650, 0, 0, 0xAu, 1);
    mission_RegisterCondition_40B526(game_Level1_CueStayWithConvoy_4DF667, 0, 0, 0x32u, 1);
    mission_RegisterCondition_40B526(game_Level1_CueWatchForFighters_4DF67B, 5u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level1_CueRallyStayWithConvoy_4DF6A9, 0xEu, 1, 0, 0);
    game_Level1_ResultLatch_653A74 = 0;
    game_Level1_State1_653A78 = 0;
    return 0;
}

int __cdecl game_Level1_Restart_4DF55D(void)
{
    return 0;
}

int __cdecl game_Level1_Finalize_4DF564(void)
{
    int counter40;
    int partialTotal;
    int lossTotal;

    counter40 = mission_GetCounter_40B390(40);
    partialTotal = mission_GetCounter_40B390(13) + counter40;
    lossTotal = mission_GetCounter_40B390(41) + partialTotal;
    mission_SetFriendlySaves_40B4FC(19 - lossTotal);
    return 0;
}

int __cdecl game_Level1_Tick_4DF5A8(float dt)
{
    (void)dt;
    if (!game_Level1_ResultLatch_653A74)
    {
        if (mission_GetCounter_40B390(13) >= 5)
        {
            mission_SignalMissionFailed_40B4AD();
            mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_GROUP_THE_CONVOY_HAS_BEEN_80, 1.0f);
            game_Level1_ResultLatch_653A74 = 1;
        }
        if (mission_GetGameSystemFlag_40B312(6) == 1)
        {
            game_Level1_ResultLatch_653A74 = 1;
            mission_SignalMissionComplete_40B4CC();
            mission_SetSecondaryFlagBit_40B426(1);
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Convoy-escort dialogue.                                            */
/* ------------------------------------------------------------------ */

void __cdecl game_Level1_CueWheresOurCover_4DF60D(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 0.0f);
}

void __cdecl game_Level1_CueConvoyDepart_4DF61E(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ALL_RIGHT_ROGUE_GROUP_THE_SUPPLY_76, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_SMALLER_CRAFT_ARE_THE_COMBAT_668, 3.0f);
    mission_TriggerMusicEnter_40BB80(MUSICRNG_CONVOYSTART_609258, 0);
}

void __cdecl game_Level1_CueGoodShooting_4DF650(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_SHOOTING_540, 1.0f);
}

void __cdecl game_Level1_CueStayWithConvoy_4DF667(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_COMMANDER_THIS_IS_RIEEKAN_IT_S_77, 0.5f);
}

void __cdecl game_Level1_CueWatchForFighters_4DF67B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WATCH_FOR_ENEMY_FIGHTERS_504, 0.3f);
}

void __cdecl game_Level1_CueConvoyFailing_4DF692(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_CONVOY_S_NOT_GONNA_LAST_MUCH_556, 0.5f);
}

void __cdecl game_Level1_CueRallyStayWithConvoy_4DF6A9(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_SHOOTING_540, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_COMMANDER_THIS_IS_RIEEKAN_IT_S_77, 2.0f);
}
