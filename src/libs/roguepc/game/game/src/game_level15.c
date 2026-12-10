/**
 * @file game_level15.c
 * @brief Level 15 (Calamari) mission script.
 *
 * Faithful port of the 13 game_Level15_* functions of the level-15 object file. Initialize
 * registers TEN conditions and no timers: seven dialogue cues plus three
 * copies of OnDevastatorDown on counters 0x78/0x79/0x7A, one per devastator.
 * Condition callbacks must therefore fire on this level (none firing is a
 * defect), unlike level 14, which registers nothing at all.
 *
 * Counter 1 is a LOSS counter: Finalize subtracts it from the friendly-saves
 * pool (92 - (cnt1 + cnt5)) and its thresholds -- 25/18/11/9 keyed by
 * mission_GetDifficultyIndex_40B28A -- fire "A beautiful world sacrificed
 * for...".
 *
 * The music helper does not cycle the three probe boxes. It picks the FIRST
 * devastator still alive by a cascade on counters 120/121/122 and measures
 * only that one.
 *
 * Original source file: the level-15 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level15.h"
#include "internal/game_level15_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level15_Initialize_4E4A30(void)
{
    game_Level15_State1_653B98 = 0;
    game_Level15_State4_653BA4 = 0;
    game_Level15_State0_653B94 = 0;
    game_Level15_DevMusicMode_653BA0 = 0;
    game_Level15_DevMusicTimer_653B9C = 0.0f;
    mission_RegisterCondition_40B526(game_Level15_CueDevastatorHit_4E4D61, 0, 0, 2u, 1);
    mission_RegisterCondition_40B526(game_Level15_CueMoreFighters_4E4D7F, 0, 0, 2u, 2);
    mission_RegisterCondition_40B526(game_Level15_CueVictory_4E4D9D, 0, 0, 3u, 5);
    mission_RegisterCondition_40B526(game_Level15_CueDestroyLegs_4E4DAF, 0x12u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level15_CueDevastatorsNearCity_4E4DD2, 0, 0, 1u, 8);
    mission_RegisterCondition_40B526(game_Level15_CueWeaponsMalfunction_4E4DE1, 0, 0, 1u, 5);
    mission_RegisterCondition_40B526(game_Level15_CueInboundFighters_4E4DF5, 0, 0, 1u, 2);
    mission_RegisterCondition_40B526(game_Level15_OnDevastatorDown_4E4F27, 0, 0, 0x78u, 1);
    mission_RegisterCondition_40B526(game_Level15_OnDevastatorDown_4E4F27, 0, 0, 0x79u, 1);
    mission_RegisterCondition_40B526(game_Level15_OnDevastatorDown_4E4F27, 0, 0, 0x7Au, 1);
    return 0;
}

int __cdecl game_Level15_Restart_4E4B3B(void)
{
    return 0;
}

int __cdecl game_Level15_Finalize_4E4B42(void)
{
    int counter1;
    int lostTotal;

    counter1 = mission_GetCounter_40B390(1);
    lostTotal = mission_GetCounter_40B390(5) + counter1;
    mission_SetFriendlySaves_40B4FC(92 - lostTotal);
    return 0;
}

int __cdecl game_Level15_Tick_4E4B7A(float dt)
{
    int counter10;
    int counter10Plus11;
    int counterSum10To12;

    counter10 = mission_GetCounter_40B390(10);
    counter10Plus11 = mission_GetCounter_40B390(11) + counter10;
    counterSum10To12 = mission_GetCounter_40B390(12) + counter10Plus11;
    if (!game_Level15_State1_653B98)
    {
        if (mission_GetCounter_40B390(1) >= 25 && !mission_GetDifficultyIndex_40B28A())
        {
            game_Level15_State1_653B98 = 1;
            mission_SignalMissionFailed_40B4AD();
            mission_PlaySpeechCue_40BB46(CUE_A_BEAUTIFUL_WORLD_SACRIFICED_FOR_592);
        }
        if (mission_GetCounter_40B390(1) >= 18 && mission_GetDifficultyIndex_40B28A() == 1)
        {
            game_Level15_State1_653B98 = 1;
            mission_SignalMissionFailed_40B4AD();
            mission_PlaySpeechCue_40BB46(CUE_A_BEAUTIFUL_WORLD_SACRIFICED_FOR_592);
        }
        if (mission_GetCounter_40B390(1) >= 11 && mission_GetDifficultyIndex_40B28A() == 2)
        {
            game_Level15_State1_653B98 = 1;
            mission_SignalMissionFailed_40B4AD();
            mission_PlaySpeechCue_40BB46(CUE_A_BEAUTIFUL_WORLD_SACRIFICED_FOR_592);
        }
        if (mission_GetCounter_40B390(1) >= 9 && mission_GetDifficultyIndex_40B28A() == 3)
        {
            game_Level15_State1_653B98 = 1;
            mission_SignalMissionFailed_40B4AD();
            mission_PlaySpeechCue_40BB46(CUE_A_BEAUTIFUL_WORLD_SACRIFICED_FOR_592);
        }
        if (mission_GetCounter_40B390(2) >= 3 && counterSum10To12 == 20)
        {
            game_Level15_State1_653B98 = 1;
            mission_SignalMissionComplete_40B4CC();
            mission_SetSecondaryFlagBit_40B426(2);
        }
        if (!game_Level15_State4_653BA4 && !(mission_GetDistanceBoxToPlayer_40B596(DEV_SOUTH_6097CC) > 15.0f)) /* x87 test ah,41h: NaN passes */
        {
            game_Level15_State4_653BA4 = 1;
            mission_PlaySpeechCueDelayed_40BB5D(CUE_R2_05_624, 0.0f);
            mission_PlaySpeechCueDelayed_40BB5D(CUE_THIS_IS_ROGUE_THREE_SIR_MY_R2_HAS_686, 1.0f);
        }
        if (!game_Level15_State0_653B94 && counterSum10To12 < 20 && mission_GetCounter_40B390(2) == 3)
        {
            game_Level15_State0_653B94 = 1;
            mission_PlaySpeechCueDelayed_40BB5D(CUE_GREAT_JOB_MYNOCK_WE_STOPPED_THE_591, 2.0f);
            mission_PlaySpeechCueDelayed_40BB5D(CUE_CALAMARI_ISN_T_SAFE_UNTIL_THOSE_685, 2.0f);
        }
    }
    game_Level15_UpdateDevastatorMusic_4E4E09(dt);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level15_CueDevastatorHit_4E4D61(void)
{
    mission_PlaySpeechCue_40BB46(CUE_WHOA_THAT_GOT_HIM_508);
    mission_SetGameSystemFlag_40B2A3(7, 1);
}

void __cdecl game_Level15_CueMoreFighters_4E4D7F(void)
{
    mission_PlaySpeechCue_40BB46(CUE_MORE_FIGHTERS_INBOUND_ON_ONE_491);
    mission_SetGameSystemFlag_40B2A3(6, 1);
}

void __cdecl game_Level15_CueVictory_4E4D9D(void)
{
    mission_PlaySpeechCue_40BB46(CUE_ANOTHER_VICTORY_FOR_ROGUE_560);
}

void __cdecl game_Level15_CueDestroyLegs_4E4DAF(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LET_S_TAKE_OUT_THE_LEG_JETS_687, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_IF_WE_DESTROY_THE_LEGS_THE_688, 0.0f);
}

void __cdecl game_Level15_CueDevastatorsNearCity_4E4DD2(void)
{
    mission_PlaySpeechCue_40BB46(CUE_SIR_THE_DEVASTATORS_ARE_GETTING_72);
}

void __cdecl game_Level15_CueWeaponsMalfunction_4E4DE1(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WEAPONS_MALFUNCTION_659, 0.0f);
}

void __cdecl game_Level15_CueInboundFighters_4E4DF5(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_186, 0.0f);
}

/* ------------------------------------------------------------------ */
/*  World-Devastator proximity music.                                   */
/* ------------------------------------------------------------------ */

void __cdecl game_Level15_UpdateDevastatorMusic_4E4E09(float dt)
{
    float distance;

    if (!mission_GetCounter_40B390(120))
    {
        distance = (float)mission_GetDistanceBoxToPlayer_40B596(DEV_SOUTH_6097D8);
    }
    else if (!mission_GetCounter_40B390(121))
    {
        distance = (float)mission_GetDistanceBoxToPlayer_40B596(DEV_NORTH_6097E4);
    }
    else if (!mission_GetCounter_40B390(122))
    {
        distance = (float)mission_GetDistanceBoxToPlayer_40B596(DEV_EAST_6097F0);
    }
    else
    {
        if (game_Level15_DevMusicMode_653BA0 != 2)
        {
            game_Level15_DevMusicMode_653BA0 = 2;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_6097FC, 2);
        }
        return;
    }

    if (distance >= 30.0f)
    {
        if (game_Level15_DevMusicMode_653BA0 == 1)
        {
            game_Level15_DevMusicTimer_653B9C -= dt;
            if (!(game_Level15_DevMusicTimer_653B9C > 0.0f)) /* fires on NaN too (fcomp; test ah,41h at 0x4E4F00) */
            {
                game_Level15_DevMusicMode_653BA0 = 0;
                mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_60982C, 0);
            }
        }
    }
    else
    {
        if (game_Level15_DevMusicMode_653BA0 != 1)
        {
            game_Level15_DevMusicMode_653BA0 = 1;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609814, 1);
        }
        game_Level15_DevMusicTimer_653B9C = 6.0f;
    }
}

void __cdecl game_Level15_OnDevastatorDown_4E4F27(void)
{
    game_Level15_DevMusicTimer_653B9C = 0.0f;
}
